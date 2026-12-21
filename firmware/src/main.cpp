#include <M5Unified.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <mbedtls/md.h>
#include <mbedtls/gcm.h>
#include <esp_system.h>
#include "config.hpp"
#include "controls.hpp"
#include "outer_ring.hpp"
#include "taskdeck.hpp"
#include "feedback.hpp"
#include "cadence.hpp"
#include "panel_power.hpp"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

extern const int16_t toneBank[] asm("_binary_web_tones_pcm_start");

extern const char portalAsset[] asm("_binary_web_index_html_start");
const char* cw::portalHtml() { return portalAsset; }

namespace {
constexpr uint16_t port = 18765;
constexpr uint32_t pollMs = 2000;
constexpr uint32_t timeoutMs = 7500;
Preferences prefs;
WiFiUDP udp;
String serialLine, lastEvent;
uint32_t polled = 0, received = 0, changed = 0, lastDraw = 0, lastSweep = 0;
bool dirty = true, dimmed = false, blanked = false;
cw::PanelPower panelPower;
uint32_t loopCount=0, sweepCount=0;
// Sample the panel's TE pin only on a USB diagnostic request. The next
// response reports edges in the preceding sample, independent of drawing.
volatile uint32_t panelEdges=0;
uint32_t sampleStart=0, lastEdges=0;
bool samplingPanel=false;
void IRAM_ATTR onPanelEdge() { ++panelEdges; }
void samplePanel() {
    if (samplingPanel || !(panelPower.flags() & 2)) return;
    panelEdges=0;
    sampleStart=millis();
    samplingPanel=true;
    attachInterrupt(38,onPanelEdge,RISING);
}
SemaphoreHandle_t inputEdge=nullptr;
volatile bool waitingForInput=false;
void IRAM_ATTR onInputEdge() {
    if (!waitingForInput) return;
    BaseType_t woke=pdFALSE;
    xSemaphoreGiveFromISR(inputEdge,&woke);
    if (woke) portYIELD_FROM_ISR();
}
enum class UsbSetup { None, Network, Computer };
UsbSetup armed=UsbSetup::None;
enum class Page { Face, Portal, Devices };
Page page=Page::Face;
cw::Hold hold;
int card=0, transitioningFrom=-1, direction=0, pending=-1;
uint32_t slideAt=0, outcomeAt=0, pendingAt=0;
enum class Result { None, Failed, Selected };
Result outcome=Result::None;
bool portalFailed=false;
uint32_t serialAt = 0;
int elapsed = 0;
cw::RunningClock runningClock;
struct Quota {
    int pct = -1;
    int seconds = -1;
    bool present() const { return pct >= 0 || seconds == 0; }
};
Quota weekly, fiveHour;
bool oldQuota = false;
float drawnSweep = 0, finalSweep = 360;
uint32_t completedAt = 0;
bool startDoneSweep = false;
constexpr uint32_t doneDuration = 600;
uint32_t motionAt = 0, lastIcon = 0;
int iconX=0, iconY=0;
uint16_t iconColor=0;
String state = "PAIR", detail = "-";
M5Canvas canvas(&M5.Display);
bool buffered = false;

// Only a fresh PC response conveys a task. Pairing has its own USB setup view.
bool offline() {
    return state=="WIFI" || state=="LINK" || state=="OFFLINE";
}


String mac(int index,const String &body);
void checkView(const String &line);

// Read-back proof after reboot. Sign only this fixed USB challenge format,
// never return a key, network name or task over the serial port.
void checkComputer(const String &line) {
    if (line.length()!=36 || line[19]!='|') return;
    for (unsigned i=3;i<line.length();++i)
        if (i!=19 && !isxdigit(static_cast<unsigned char>(line[i]))) return;
    const String id=line.substring(3,19);
    for (int i=0;i<cw::deviceCount;++i) {
        if (id!=cw::devices[i].id) continue;
        String flags=cw::active==i ? "1" : "0";
        flags+=cw::hasWifi() ? "1" : "0";
        const String body="CW-PC-CHECK|"+line.substring(3)+"|"+flags+"|"+cw::devices[i].name;
        Serial.println("CW/1 MATCH "+flags+" "+mac(i,body));
        return;
    }
    Serial.println("CW/1 UNKNOWN");
}

void serialSettings() {
    while (Serial.available() > 0) {
        char c = Serial.read();
        if (c == '\r') continue;
        if (c != '\n') {
            if (serialLine.length() < 768) serialLine += c;
            else { serialLine = ""; armed = UsbSetup::None; }
            continue;
        }
        const auto mode=armed;
        armed=UsbSetup::None;
        if (serialLine == "CW?" || (serialLine == "CW+?" && page!=Page::Portal)) {
            armed=serialLine=="CW?" ? UsbSetup::Network : UsbSetup::Computer;
            Serial.println(armed==UsbSetup::Network ? "CW/1 READY" : "CW/1 PC READY");
            serialAt = millis();
        } else if (serialLine=="CWD?") {
            cw::reportPortal(received && millis()-received<=timeoutMs);
        } else if (serialLine=="CWS?") {
            cw::reportStation();
        } else if (serialLine=="CWP?") {
            // Read-only power counters. No identity, network or task data.
            Serial.printf("CW/1 POWER flags=%u dim=%u blank=%u ms=%u loops=%u sweeps=%u te=%u\r\n",
                unsigned(panelPower.flags()),unsigned(dimmed),unsigned(blanked),
                unsigned(millis()),unsigned(loopCount),unsigned(sweepCount),unsigned(lastEdges));
            samplePanel();
        } else if (serialLine.startsWith("CWV|")) {
            checkView(serialLine);
        } else if (serialLine.startsWith("CW@")) {
            checkComputer(serialLine);
        } else if (millis()-serialAt<30000 &&
                   ((mode==UsbSetup::Computer && serialLine.startsWith("CW+")) ||
                    (mode==UsbSetup::Network && serialLine.startsWith("CW!")))) {
            const bool pc=mode==UsbSetup::Computer;
            if (page!=Page::Portal && (pc ? cw::saveUsbComputer(serialLine.substring(3))
                                        : cw::saveUsb(serialLine.substring(3)))) {
                Serial.println(pc ? "CW/1 PAIRED" : "CW/1 SAVED");
                Serial.flush();
                delay(550);
                ESP.restart();
            } else Serial.println("CW/1 INVALID");
        }
        serialLine = "";
    }
}

String mac(int index,const String &body) {
    if (index<0 || index>=cw::deviceCount) return "";
    const String &secret=cw::devices[index].key;
    if (secret.length()!=64) return "";
    uint8_t key[32];
    for (int i=0;i<32;++i) key[i]=strtoul(secret.substring(2*i,2*i+2).c_str(),nullptr,16);
    uint8_t digest[32];
    char signature[65];
    if (mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key, sizeof(key),
        reinterpret_cast<const uint8_t*>(body.c_str()), body.length(), digest)) return "";
    for (int i=0; i<32; ++i) snprintf(signature + 2*i, 3, "%02x", digest[i]);
    return String(signature);
}

void wake(bool restartMotion=true) {
    waitingForInput=false;
    changed = millis();
    if (restartMotion) motionAt = changed;
    dimmed = false;
    blanked = false;
    panelPower.wake();
    dirty = true;
}

void setState(const String& value, const String& reason = "-") {
    if (value != state || detail != reason) {
        if (value == "DONE" && state != "DONE") {
            startDoneSweep = false;
            finalSweep = state == "RUNNING" && !blanked ? drawnSweep : 360;
            completedAt = millis();
        }
        if (value == "RUNNING" && state != "RUNNING") drawnSweep = 0;
        state = value;
        detail = reason;
        wake();
    }
}

bool showFiveHour=false;
#include "watch_link.hpp"

// The inner quota ring remains independent of the buttons.
template<class Screen> void ring(Screen &g, int x, int y, int radius, int halfWidth,
                                  float degrees, uint16_t track, uint16_t ink) {
    g.fillArc(x,y,radius+halfWidth,radius-halfWidth,0,360,track);
    if (degrees<=0) return;
    degrees=min(360.0f,degrees);
    g.fillArc(x,y,radius+halfWidth,radius-halfWidth,270,270+degrees,ink);
    if (degrees<360) {
        const float rad=degrees*DEG_TO_RAD;
        g.fillSmoothCircle(x,y-radius,halfWidth,ink);
        g.fillSmoothCircle(x+lroundf(radius*sinf(rad)),y-lroundf(radius*cosf(rad)),halfWidth,ink);
    }
}

// The previous endpoint is farther back at the slower dimmed cadence.
// Both patch sizes clear the quota circle, even at 45 degrees.
void advanceSweep(uint32_t now) {
    drawnSweep=runningClock.angle(now);
    const float rad=drawnSweep*DEG_TO_RAD;
    const int cx=canvas.width()/2, cy=canvas.height()/2;
    const int margin=cw::tipMargin(dimmed), side=2*margin;
    const int x=cx+lroundf(cw::outerRadius*sinf(rad))-margin, y=cy-lroundf(cw::outerRadius*cosf(rad))-margin;
    canvas.setClipRect(x,y,side,side);
    canvas.fillRect(x,y,side,side,TFT_BLACK);
    cw::paintOuter(canvas,drawnSweep,canvas.color565(81,190,255),buffered);
    canvas.clearClipRect();
    M5.Display.setClipRect(x,y,side,side);
    canvas.pushSprite(0,0);
    M5.Display.clearClipRect();
    lastSweep=now;
}

String countdown(int seconds) {
    if (seconds<0) return "Reset time unknown";
    if (seconds==0) return "Awaiting update";
    const int d=seconds/86400, h=(seconds/3600)%24, m=(seconds/60)%60;
    String out="Resets in ";
    if (d) out+=String(d)+"d ";
    if (d || h) out+=String(h)+"h ";
    return out+(seconds<60 ? String(seconds)+"s" : String(m)+"m");
}

// One quota window at a time so the number, arc and reset always agree.
template<class Screen> void drawQuota(Screen &g,int x,int y,uint32_t now) {
    const bool both=weekly.present() && fiveHour.present();
    const bool week=weekly.present() && (!both || !showFiveHour);
    const Quota &q=week ? weekly : fiveHour;
    const int seconds=q.seconds<0 ? -1 : max(0,q.seconds-int((now-received)/1000));
    const int pct=seconds==0 ? -1 : q.pct;
    const uint16_t muted=g.color565(153,167,187);
    const uint16_t accent=pct>=0 && pct<=10 ? g.color565(255,169,93) : TFT_WHITE;
    ring(g,x,y,193,3,max(0,pct)*3.6f,g.color565(36,38,42),accent);
    if (pct>=0) {
        g.setFont(&fonts::FreeSansBold12pt7b);
        g.setTextSize(0.9f);
        g.setTextColor(accent);
        g.drawString(String(pct)+"% Left",x,y+54);
        g.setTextSize(1);
    } else {
        g.setFont(&fonts::FreeSans9pt7b);
        g.setTextColor(muted);
        g.drawString(q.present() ? (week ? "Weekly quota" : "5h quota") : "Quota unavailable",x,y+52);
    }
    if (q.present()) {
        g.setFont(&fonts::FreeSans9pt7b);
        g.setTextColor(g.color565(145,155,171));
        String reset=countdown(seconds);
        if (both && pct>=0) reset=String(week ? "7d  /  " : "5h  /  ")+reset;
        if (oldQuota && pct>=0) reset="(last)  "+reset;
        g.drawString(reset,x,y+86);
    }
    const int pages=deck.pageCount(), currentPage=deck.position();
    if (pages>1 && currentPage>=0) {
        for(int i=0;i<pages;++i) {
            // Constant pitch and baseline. Changing the selected dot never
            // changes the width of the row, the quota text or the footer.
            const int dx=(2*i+1-pages)*9;
            const bool selected=i==currentPage;
            g.fillSmoothCircle(x+dx,y+112,selected?6.f:4.5f,
                               selected?TFT_WHITE:g.color565(101,119,140));
        }
    }
}

// The 44 x 56 patch contains the entire gesture. No alert or network calls
// belong here: only a new event can trigger a vibration.
template<class Screen> void drawIcon(Screen &g,uint32_t now) {
    const uint32_t t=now-motionAt;
    int cx=iconX, cy=iconY;
    const uint16_t color=iconColor;
    if (state=="RUNNING") {
        for (int i=-2;i<=2;++i) {
            int h=9+int((13-4*abs(i))*(1+sinf((t%960)*TWO_PI/960.0f-i*1.16f)));
            g.fillRoundRect(cx+7*i-2,cy-h/2,5,h,2,color);
        }
    } else if (state=="DONE") {
        int a=min(9,int(t/18)), b=t<=162 ? 0 : min(18,int((t-162)/18));
        if (a>0) g.drawWideLine(cx-13,cy,cx-13+a,cy+a,2.5f,color);
        if (b>0) g.drawWideLine(cx-4,cy+9,cx-4+b,cy+9-b,2.5f,color);
    } else if (state=="APPROVAL") {
        const uint32_t phase=t%1800;
        if (phase<400) cy-=lroundf(11*sinf(phase*PI/400.0f));
        else if (phase<650) cy-=lroundf(4*sinf((phase-400)*PI/250.0f));
        g.fillArc(cx,cy,14,11,0,360,color);
        g.fillRoundRect(cx-2,cy-8,4,10,2,color);
        g.fillCircle(cx,cy+6,2,color);
    } else if (state=="ERROR") {
        if (t<520) cx+=lroundf(5*(1-t/520.0f)*sinf(6*PI*t/520.0f));
        g.fillArc(cx,cy,14,11,0,360,color);
        g.drawWideLine(cx-5,cy-5,cx+5,cy+5,1.8f,color);
        g.drawWideLine(cx-5,cy+5,cx+5,cy-5,1.8f,color);
    } else {
        for (int i=-1;i<=1;++i) {
            int radius=3+lroundf(sinf((t%1500)*TWO_PI/1500.0f-i*1.7f));
            g.fillCircle(cx+i*11,cy,radius,color);
        }
    }
}

template<class Screen> void drawStatus(Screen &g,int x,int cy,const char *label,uint16_t color,uint32_t now) {
    g.setFont(&fonts::FreeSansBold18pt7b);
    // Leave the entire animation patch clear of the inside of the quota arc.
    if (g.textWidth(label)>220) g.setTextSize(0.85f);
    iconX=x-(g.textWidth(label)+12)/2;
    iconY=cy;
    iconColor=color;
    g.setTextColor(color);
    g.drawString(label,x+21,cy+12);
    g.setTextSize(1);
    drawIcon(g,now);
}

template<class Screen> void drawFooter(Screen &g,int x,int y,uint32_t now) {
    static int battery=-1;
    static uint32_t checked=0;
    if (!checked || now-checked>30000) { battery=M5.Power.getBatteryLevel(); checked=now; }
    const uint16_t ink=g.color565(148,161,180);
    const bool valid=battery>=0 && battery<=100;
    const bool wifi=!offline() && WiFi.status()==WL_CONNECTED;
    g.setFont(&fonts::FreeSansBold9pt7b);
    g.setTextColor(ink);
    String label=wifi && validPC(cw::active) ? cw::devices[cw::active].name : "";
    // Anchor the label to the dial, not to the combined width of the icons.
    constexpr int iconOffset=81, iconHalf=15, nameLimit=116;
    static_assert(iconOffset-iconHalf-nameLimit/2>=8,"Keep a gap beside long names");
    if (g.textWidth(label)>nameLimit) {
        while (label.length() && g.textWidth(label+"...")>nameLimit) label.remove(label.length()-1);
        label+="...";
    }
    const bool named=label.length()!=0;
    if (named) g.drawString(label,x,y+6);
    if (wifi) {
        const int left=named ? x-iconOffset : valid ? x-26 : x;
        g.fillArc(left,y+11,21,18,225,315,ink);
        g.fillArc(left,y+11,14,11,225,315,ink);
        g.fillCircle(left,y+7,3,ink);
    }
    if (valid) {
        // The one-pixel gap and three-pixel positive terminal share the slot.
        const int center=named ? x+iconOffset : wifi ? x+26 : x;
        // The same 31 x 19 silhouette on the dial, pairing and offline views.
        constexpr int w=27, h=19;
        const int cy=y-1, bx=center-(w+4)/2, by=cy-h/2;
        g.drawRoundRect(bx,by,w,h,4,ink);
        g.fillRoundRect(bx+w+1,cy-3,3,7,1,ink);
        if (battery>0) g.fillRect(bx+3,by+3,max(1,((w-6)*battery+50)/100),h-6,ink);
    }
}

template<class Screen> void drawOffline(Screen &g,int x,int y,uint32_t now,bool held) {
    // Neutral ticks replace both progress rings. Never show old quota as zero.
    const uint16_t soft=g.color565(154,168,188);
    for (int i=0;!held && i<60;++i) {
        const float angle=i*TWO_PI/60.0f, dx=sinf(angle), dy=-cosf(angle);
        const bool major=i%5==0;
        const int inner=major ? 205 : 213;
        g.drawWideLine(x+lroundf(inner*dx),y+lroundf(inner*dy),
                       x+lroundf(220*dx),y+lroundf(220*dy),major ? 1.55f : 1.05f,
                       major ? g.color565(129,145,168) : g.color565(63,77,95));
    }
    const int cy=y-72;
    if (state=="WIFI") {
        g.fillArc(x,cy+23,48,42,225,315,soft);
        g.fillArc(x,cy+23,32,26,225,315,soft);
        g.fillArc(x,cy+23,17,11,225,315,soft);
        g.fillSmoothCircle(x,cy+22,4,soft);
    } else {
        // A lost PC connection does not imply that Wi-Fi is down.
        g.drawRoundRect(x-32,cy-24,65,43,6,soft);
        g.drawRoundRect(x-31,cy-23,63,41,5,soft);
        g.drawRoundRect(x-30,cy-22,61,39,4,soft);
        g.fillRect(x-2,cy+18,5,8,soft);
        g.fillRoundRect(x-14,cy+24,29,4,2,soft);
    }
    g.drawWideLine(x-30,cy-30,x+30,cy+30,7.0f,uint16_t(TFT_BLACK));
    g.drawWideLine(x-30,cy-30,x+30,cy+30,2.8f,soft);
    g.setFont(&fonts::FreeSansBold24pt7b);
    g.setTextColor(TFT_WHITE);
    g.drawString("Offline",x,y+19);
    g.setFont(&fonts::FreeSans12pt7b);
    g.setTextColor(soft);
    const char *hint=state=="WIFI" ? "Reconnecting to Wi-Fi" :
                     state=="LINK" ? "Looking for PC" : "Check Codex on PC";
    g.drawString(hint,x,y+51);
    iconX=x;
    iconY=y+90;
    iconColor=soft;
    drawIcon(g,now);
}

bool doneFrameDue(uint32_t now) {
    // Force the closing frame even when a slow loop skips the deadline.
    return state=="DONE" && finalSweep<360 &&
        (startDoneSweep || now-completedAt>=doneDuration || now-lastDraw>=32);
}

template<class Screen> void drawFace(Screen &g,uint32_t now,bool held) {
    const int x=g.width()/2, y=g.height()/2;
    const bool active=state=="RUNNING", waiting=state=="APPROVAL";
    const bool idle=state=="IDLE", done=state=="DONE", failed=state=="ERROR";
    const bool connected=active || waiting || done || failed || idle;
    const uint16_t ink=g.color565(245,248,255), faint=g.color565(153,167,187);
    const uint16_t color=active ? g.color565(81,190,255) :
        waiting ? g.color565(255,194,84) : done ? g.color565(82,227,159) :
        failed ? g.color565(255,102,118) : faint;
    // CW2 conveys no application identity, scope, or authenticated decision receipt.
    const char *title=active ? "Running" : waiting ? "Reply on PC" :
        done ? "Done" : failed ? "Error" : idle ? (detail=="stopped" ? "Stopped" : "Idle") :
        !cw::hasWifi() ? "Set up Wi-Fi" : "Pair device";

    g.fillScreen(TFT_BLACK);
    g.setTextDatum(baseline_center);
    g.setTextSize(1);
    g.setTextColor(TFT_WHITE);
    g.setFont(&fonts::FreeSansBold9pt7b);
    if (connected) drawChatTitle(g,x,y);
    drawFooter(g,x,y+145,now);
    if (offline()) {
        drawOffline(g,x,y,now,held);
        return;
    }
    float degrees=0;
    if (active) {
        // No completion percentage is supplied. Only DONE closes the gap.
        drawnSweep=runningClock.angle(now);
        degrees=drawnSweep;
    } else if (done) {
        // Start a newly selected card on its first visible frame. Radio and
        // speaker work between the input event and this draw can take time.
        if (startDoneSweep) {
            completedAt=now;
            startDoneSweep=false;
        }
        const uint32_t age=now-completedAt;
        if (age>=doneDuration) degrees=finalSweep=360;
        else degrees=finalSweep+(360-finalSweep)*(float(age)/doneDuration);
    } else if (waiting || failed) degrees=360;
    if (!held) cw::paintOuter(g,degrees,color,buffered);
    drawStatus(g,x,y-(connected ? 97 : 29),title,color,now);
    if (connected) {
        if (idle) {
            g.setFont(&fonts::FreeSans18pt7b);
            g.setTextColor(ink);
            g.drawString("Connected",x,y-14);
        } else {
            const int age=(active || (waiting && deck.ready)) ? int(runningClock.elapsedMs(now)/1000U) :
                elapsed+(waiting ? int((now-received)/1000) : 0);
            char timer[20];
            if (age>=3600) {
                snprintf(timer,sizeof(timer),"%02d:%02d:%02d",age/3600,(age/60)%60,age%60);
                g.setFont(&fonts::DejaVu56);
            } else {
                snprintf(timer,sizeof(timer),"%02d:%02d",age/60,age%60);
                g.setFont(&fonts::DejaVu72);
                g.setTextSize(1.18f);
            }
            g.setTextColor(ink);
            g.drawString(timer,x,y+(age>=3600 ? -7 : 4));
            g.setTextSize(1);
        }
        drawQuota(g,x,y,now);
    } else {
        g.setFont(&fonts::FreeSans12pt7b);
        g.setTextColor(ink);
        g.drawString(!cw::hasWifi() ? "Hold blue to scan" :
                     cw::deviceCount ? "Hold yellow to select" : "Hold blue or use USB",x,y+36);
    }
}
#include "watch_pages.hpp"

void waitWhileBlanked() {
    // The IRQ only ends this wait. M5.update() still validates the input
    // on the normal task, including debounce and first-tap suppression.
    static unsigned quickSamples=0;
    const uint32_t now=millis();
    const bool urgent=quickSamples || haptic.burst.count || pending>=0 || hold.key;
    if (quickSamples) --quickSamples;
    const bool awaiting=(metaQuery.length() && now-queriedAt<180U) ||
                        (tileWanted && now-tileAt<180U);
    const uint32_t pause=cw::idleWait(urgent,bound && validPC(cw::active),
                               awaiting,now-polled,deck.ready ? 1000U : pollMs);
    if (!inputEdge) { delay(pause<12U ? pause : 12U); return; }
    if (xSemaphoreTake(inputEdge,pdMS_TO_TICKS(pause))==pdTRUE) quickSamples=8;
}
}  // namespace

void setup() {
    auto cfg=M5.config();
    cfg.internal_mic=false;
    cfg.internal_spk=true;
    cfg.internal_imu=false;
    M5.begin(cfg);
    panelPower.begin();
    if (M5.getBoard()==m5::board_t::board_M5StopWatch) {
        inputEdge=xSemaphoreCreateBinary();
        if (inputEdge) {
            // C152 BtnA, BtnB and CST820 touch interrupt. Leave pin modes intact.
            for (int pin : {2,1,13}) attachInterrupt(pin,onInputEdge,FALLING);
        }
    }
    M5.Speaker.begin();
    Serial.begin(115200);
    M5.Power.setVibration(0);
    prefs.begin("codexwatch", false);
    lastEvent = prefs.getString("last","");
    WiFi.persistent(false);
    cw::beginConfig(prefs);
    clearLink();
    canvas.setPsram(true);
    canvas.setColorDepth(16);
    buffered = canvas.createSprite(M5.Display.width(), M5.Display.height()) != nullptr;
    wake();
}

void loop() {
    ++loopCount;
    if (samplingPanel && millis()-sampleStart>=160U) {
        detachInterrupt(38);
        lastEdges=panelEdges;
        samplingPanel=false;
    }
    M5.update();
    serialSettings();
    haptic.tick(millis());
    buttons(millis());
    if (page==Page::Portal) {
        if (!cw::portalTick()) returnHome(true);
        delay(4);
        return;
    }
    network();
    uint32_t now=millis();
    gestures(now);
    now=millis();
    if (outcome==Result::Selected && now-outcomeAt>=920) returnHome();
    if (outcome==Result::Failed && now-outcomeAt>=1450) {outcome=Result::None;dirty=true;}
    if (portalFailed && now-noticeAt>=2000) {portalFailed=false;dirty=true;}
    now=millis();
    const bool busy=state=="RUNNING" || state=="APPROVAL";
    if (!dimmed && now-changed>30000) { M5.Display.setBrightness(32); dimmed=true; }
    const bool blank=now-changed>(busy ? 180000UL : 65000UL);
    if (blank && !blanked) {
        waitingForInput=inputEdge!=nullptr;
        panelPower.sleep();
        blanked=true;
    }
    const bool panelReady=panelPower.ready(millis());
    if (blanked) { waitWhileBlanked(); return; }
    if (!panelReady) { delay(5); return; }
    const bool modal=page==Page::Devices || showingHold() || portalFailed;
    const bool animating=showingHold() || transitioningFrom>=0 || outcome!=Result::None;
    const bool sweeping=!modal && state=="RUNNING";
    const uint32_t interval=animating ? 24UL : modal ? 330UL :
        (sweeping && !buffered ? (dimmed ? cw::sweepInterval(true) : 40UL) : 1000UL);
    // Repaint the digits and reset the entire arc at the minute boundary.
    // A long frame must also repaint the path missed by the small tip patch.
    const bool redrawSweep=sweeping && (now-lastSweep>cw::patchDeadline(dimmed) ||
        runningClock.elapsedMs(now)/1000U!=runningClock.elapsedMs(lastSweep)/1000U);
    const uint32_t motionAge=now-motionAt;
    const bool moving=!modal && ((state=="DONE" || state=="ERROR") ? motionAge<750 :
        state!="APPROVAL" || motionAge%1800<900);
    const bool fastIcon=busy || state=="ERROR" || state=="DONE";
    const uint32_t iconInterval=dimmed ? 140UL : (fastIcon ? 32UL : 100UL);
    if (dirty || redrawSweep || (!modal && doneFrameDue(now)) || now-lastDraw>=interval) {
        if (buffered) {
            compose(canvas,now);
            canvas.pushSprite(0,0);
        } else compose(M5.Display,now);
        dirty=false;
        if (sweeping) ++sweepCount;
        lastDraw=lastIcon=lastSweep=now;
    }
    if (sweeping && buffered && now-lastSweep>=cw::sweepInterval(dimmed)) {
        advanceSweep(now);
        ++sweepCount;
    }
    if (moving && now-lastIcon>=iconInterval) {
        const int x=iconX-22, y=iconY-28;
        if (buffered) {
            canvas.fillRect(x,y,44,56,TFT_BLACK);
            drawIcon(canvas,now);
            M5.Display.setClipRect(x,y,44,56);
            canvas.pushSprite(0,0);
            M5.Display.clearClipRect();
        } else {
            M5.Display.fillRect(x,y,44,56,TFT_BLACK);
            drawIcon(M5.Display,now);
        }
        lastIcon=now;
    }
    delay(animating || (sweeping && !dimmed) ? 5 : 12);
}
