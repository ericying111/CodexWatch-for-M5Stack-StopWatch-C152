#pragma once
// A CWQ/CWA pair proves reachability, never changes selection.
struct Endpoint {
    IPAddress ip;
    String proofNonce;
    uint32_t probed=0, seen=0;
};
Endpoint endpoints[cw::maxDevices];
String challenge, verifyNonce;
IPAddress boundIP;
bool bound=false;
cw::Announcements announcements;
uint32_t bindAt=0, browseAt=0;
int pollIndex=-1;
// A CW2 peer can cycle between older waiting and newer terminal cards.
// Remember recent event IDs as well as the NVS startup marker.
String legacySeen[32];
unsigned legacyCursor=0;

cw::AlertGuard audioGuard, vibrationGuard;
struct Haptic {
    uint32_t start=0;
    cw::Pulses burst=cw::pattern(Cue::Back);
    bool on=false;
    void tick(uint32_t now) {
        audioGuard.tick(now);
        vibrationGuard.tick(now);
        const uint32_t age=now-start;
        bool next=cw::sound.vibration && burst.enabledAt(age);
        if (next!=on) M5.Power.setVibration(next?burst.power:0);
        if (age>=burst.duration() || !cw::sound.vibration) burst.count=0;
        on=next;
    }
    void play(Cue cue, uint32_t now) {
        const auto next=cw::pattern(cue);
        if (!cw::sound.vibration || !vibrationGuard.accept(cue,now,next.duration())) return;
        start=now; burst=next;
        M5.Power.setVibration(next.power);on=true;
    }
} haptic;

void feedback(Cue cue,bool vibrate=true) {
    const auto &cfg=cw::sound;
    const uint32_t now=millis();
    if (cw::audible(cue,cfg.volume,cfg.silent,cfg.touch,cfg.notifications) &&
        audioGuard.accept(cue,now,cw::audioDuration(cue))) {
        const SoundSlice &s=sounds[unsigned(cue)];
        if (cw::important(cue)) M5.Speaker.stop(0);
        M5.Speaker.setVolume(uint8_t(255*sqrtf(cfg.volume/100.f)));
        M5.Speaker.playRaw(toneBank+s.offset,s.samples,cw::sampleRate,false,1,cw::notification(cue)?1:0,true);
    }
    if (vibrate) haptic.play(cue,now);
}
void resetMulti();
// Only signal a genuine loss. Repeated WIFI/LINK reports are one outage.
void lostPC(const char* reason) {
    resetMulti();
    if (announcements.lost()) feedback(Cue::Offline);
    setState(reason);
}

bool validPC(int i) { return i>=0 && i<cw::deviceCount; }
bool reachable(int i,uint32_t now) {
    return bound && validPC(i) && endpoints[i].seen && now-endpoints[i].seen<timeoutMs;
}
String nonce() {
    char out[17];
    snprintf(out,sizeof(out),"%08x%08x",unsigned(esp_random()),unsigned(esp_random()));
    return String(out);
}
bool signatureOK(int i,const String &body,const String &proof) {
    if (proof.length()!=64) return false;
    String expected=mac(i,body);
    if (expected.length()!=64) return false;
    unsigned mismatch=0;
    for (int n=0;n<64;++n) mismatch|=expected[n]^proof[n];
    return mismatch==0;
}
void sendSigned(int i,const IPAddress &addr,const String &body) {
    if (!validPC(i) || !uint32_t(addr)) return;
    String signature=mac(i,body);
    if (signature.length()!=64) return;
    String data=body+"|"+signature;
    if (udp.beginPacket(addr,port)) {
        udp.write(reinterpret_cast<const uint8_t*>(data.c_str()),data.length());
        udp.endPacket();
    }
}
void clearLink() {
    resetMulti();
    udp.stop(); bound=false; boundIP=IPAddress();
    for(auto &ep:endpoints) ep=Endpoint{};
    received=0; challenge=""; verifyNonce=""; pollIndex=-1; pending=-1;
    bindAt=millis()-pollMs;
}
void clearTask() {
    resetMulti();
    for(auto &id:legacySeen) id="";
    legacyCursor=0;
    weekly=Quota{}; fiveHour=Quota{}; oldQuota=false;
    elapsed=0; drawnSweep=0; finalSweep=360; completedAt=0; lastEvent="";
    received=0; announcements.reset(); challenge=""; pollIndex=-1;
    setState("LINK");
}
void probe(int i,uint32_t now) {
    Endpoint &ep=endpoints[i];
    ep.proofNonce=nonce(); ep.probed=now;
    String msg="CWQ|"+ep.proofNonce+"|"+cw::devices[i].id;
    IPAddress broadcast(uint32_t(boundIP)|~uint32_t(WiFi.subnetMask()));
    sendSigned(i,broadcast,msg);
    if (uint32_t(ep.ip)) sendSigned(i,ep.ip,msg);
}
#include "multi_link.hpp"
void failSwitch() {
    cancelQuery();
    verifyNonce=""; pending=-1; outcome=Result::Failed; outcomeAt=millis();
    dirty=true; polled=millis()-pollMs;
}
void verifyCard(uint32_t now) {
    if (!cw::canSelect(validPC(card),reachable(card,now),transitioningFrom>=0,
                        pending>=0 || outcome!=Result::None)) {
        if (pending<0 && transitioningFrom<0 && outcome==Result::None) failSwitch();
        return;
    }
    // Suspend polling the active computer during fresh verification.
    pending=card; pendingAt=now; challenge=""; pollIndex=-1;
    verifyNonce=""; dirty=true;
    askMulti(card,now,true);
}
bool applyStatus(int i,const String &wire,bool switching) {
    const String &expected=switching ? verifyNonce : challenge;
    if (!validPC(i) || !expected.length() || !wire.startsWith(expected+"|")) return false;
    int cut=wire.lastIndexOf('|');
    if (cut<0 || wire.length()!=size_t(cut+65)) return false;
    String body=wire.substring(0,cut);
    if (!signatureOK(i,body,wire.substring(cut+1))) return false;
    int pos=expected.length()+1;
    int a=body.indexOf('|',pos),b=body.indexOf('|',a+1),c=body.indexOf('|',b+1);
    if (a<=pos || b<=a+1 || c<=b+1) return false;
    String value=body.substring(pos,a);
    bool alert=value=="DONE" || value=="ERROR" || value=="APPROVAL";
    if (!alert && value!="RUNNING" && value!="IDLE" && value!="OFFLINE") return false;
    for (int k=a+1;k<b;++k) if (!isdigit(body[k])) return false;
    int newAge=body.substring(a+1,b).toInt();
    if (newAge<0 || newAge>359999) return false;
    int d=body.indexOf('|',c+1);
    if (d<=c+1) return false;
    Quota w,h; int stale; char tail;
    if (sscanf(body.c_str()+d+1,"%d|%d|%d|%d|%d%c",&w.pct,&w.seconds,&h.pct,&h.seconds,&stale,&tail)!=5 ||
        w.pct < -1 || w.pct>100 || h.pct < -1 || h.pct>100 ||
        w.seconds < -1 || w.seconds>604920 || h.seconds < -1 || h.seconds>18120 ||
        (stale!=0 && stale!=1)) return false;
    const String event=body.substring(b+1,c);
    const uint32_t now=millis();
    cancelQuery();
    if (switching) {
        if (pending!=i || page!=Page::Devices || now-pendingAt>=2500 || value=="OFFLINE" ||
            !cw::selectDevice(i)) {failSwitch();return false;}
        clearTask();
        showFiveHour=false;
        pending=-1; verifyNonce="";
        outcome=Result::Selected; outcomeAt=now;
        feedback(Cue::Switch); polled=now;
    }
    if (value=="RUNNING")
        runningClock.sync(now,newAge,state=="RUNNING" && newAge>=elapsed);
    weekly=w; fiveHour=h; oldQuota=stale==1; elapsed=newAge;
    received=now; endpoints[i].seen=now; challenge="";
    if (value=="OFFLINE") lostPC("OFFLINE");
    else setState(value,body.substring(c+1,d));
    dirty=true;
    if (alert && event!="-" && event.length()) {
        bool fresh=event!=lastEvent;
        for(const auto &id:legacySeen) if(id==event) {fresh=false;break;}
        bool notify=announcements.newAlert(fresh);
        if (fresh) {
            legacySeen[legacyCursor++%32]=event;
            lastEvent=event;
            prefs.putString("last",lastEvent);
        } else if (!legacyCursor) legacySeen[legacyCursor++]=event;
        if (notify) {
            wake();
            feedback(value=="DONE"?Cue::Done:value=="APPROVAL"?Cue::Waiting:Cue::Error);
        }
    }
    // Do not replay previously reported events after a switch or cold start.
    if (value!="OFFLINE") announcements.received(now);
    return true;
}
void packetReceived(const String &wire,const IPAddress &source,uint32_t now) {
    if (wire.startsWith("CWA|")) {
        for(int i=0;i<cw::deviceCount;i++) {
            Endpoint &ep=endpoints[i];
            if (!ep.proofNonce.length() || now-ep.probed>3000) continue;
            const String expected="CWA|"+ep.proofNonce+"|"+cw::devices[i].id;
            if (!wire.startsWith(expected+"|") || !signatureOK(i,expected,wire.substring(expected.length()+1))) continue;
            ep.proofNonce=""; ep.ip=source; ep.seen=now; dirty=true;
            if (i==cw::active && !received) polled=now-pollMs;
            return;
        }
    } else if (pending>=0) {
        if (source==endpoints[pending].ip) applyStatus(pending,wire,true);
    } else if (validPC(pollIndex) && pollIndex==cw::active && source==endpoints[pollIndex].ip)
        applyStatus(pollIndex,wire,false);
}
void network() {
    cw::networkTick();
    if (cw::takeWifiSaved()) feedback(Cue::Wifi);
    uint32_t now=millis();
    if (pending>=0 && now-pendingAt>=2500) failSwitch();
    if (!cw::hasWifi() || WiFi.status()!=WL_CONNECTED || !uint32_t(WiFi.localIP())) {
        if (pending>=0) failSwitch();
        if (bound) clearLink();
        if (cw::hasWifi()) lostPC("WIFI");
        else setState("PAIR");
        return;
    }
    if (bound && WiFi.localIP()!=boundIP) {
        if (pending>=0) failSwitch();
        clearLink();
    }
    if (!bound) {
        lostPC("LINK");
        if (now-bindAt<pollMs) return;
        bindAt=now; udp.stop();
        if (!udp.begin(port)) return;
        bound=true; boundIP=WiFi.localIP(); polled=now-pollMs; browseAt=now-4000;
        for (int i=0;i<cw::deviceCount;i++) {
            if (cw::devices[i].host.length()) endpoints[i].ip.fromString(cw::devices[i].host);
        }
    }
    if (received && now-received>timeoutMs) {received=0;lostPC("LINK");}
    for (int count=0;count<12;++count) {
        int len=udp.parsePacket();
        if (len<=0) break;
        IPAddress sender=udp.remoteIP();
        static uint8_t buf[1405]; int n=udp.read(buf,sizeof(buf)-1);
        if (len!=n) {udp.flush(); continue;}
        if (n<=0 || udp.remotePort()!=port) continue;
        if (n>=30 && buf[1]=='3' && (buf[0]=='M' || buf[0]=='T')) {
            receiveMulti(buf,n,sender,millis());
        } else if (n<240 && !memchr(buf,0,n)) {
            buf[n]=0; packetReceived(String(reinterpret_cast<char*>(buf)),sender,millis());
        }
    }
    now=millis();
    tickMulti(now);
    if (pending>=0) return;
    if (page==Page::Devices && now-browseAt>=4000) {
        browseAt=now;
        for (int i=0;i<cw::deviceCount;i++) probe(i,now);
    }
    if (!validPC(cw::active)) {setState("PAIR");return;}
    if (now-polled<(deck.ready ? 1000U : pollMs)) return;
    polled=now;
    pollIndex=cw::active;
    Endpoint &ep=endpoints[pollIndex];
    if (!received && (!ep.proofNonce.length() || now-ep.probed>=3000)) probe(pollIndex,now);
    if (!uint32_t(ep.ip)) return;
    challenge="";
    askMulti(pollIndex,now,false);
}
