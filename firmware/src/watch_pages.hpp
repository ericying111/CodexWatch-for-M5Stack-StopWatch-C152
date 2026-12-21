#pragma once
// Small modal pages share the face's existing canvas and brightness control.
bool touchArmed=false, tapAllowed=false, moved=false;
int touchX=0,touchY=0;
uint32_t touchAt=0;
uint32_t noticeAt=0;
cw::KeyAction actionAfterRing=cw::KeyAction::None;
uint32_t ringCompleteAt=0;
bool holdRingArmed=false;
bool holdRingAllowed() {
    // LINK and OFFLINE mean the PC or Codex is unavailable over working Wi-Fi.
    return page==Page::Face && !portalFailed &&
        (state=="IDLE" || state=="WIFI" || (state=="PAIR" && !cw::hasWifi()));
}
bool showingHold() {
    return holdRingArmed && ((hold.key && !hold.consumed) || actionAfterRing!=cw::KeyAction::None)
        && holdRingAllowed();
}
void returnHome(bool portalStopped=false) {
    if (page==Page::Portal) {
        if (!portalStopped) cw::stopPortal();
        clearLink(); clearTask();
    }
    page=Page::Face; touchArmed=false; transitioningFrom=-1;
    pending=-1; verifyNonce=""; outcome=Result::None;
    polled=millis()-pollMs; wake();
}
void openPage(cw::KeyAction action) {
    if (page==Page::Portal) return;
    touchArmed=false; transitioningFrom=-1; pending=-1;
    outcome=Result::None; verifyNonce=""; portalFailed=false;
    wake();
    if (action==cw::KeyAction::Devices) {
        card=validPC(cw::active)?cw::active:0;
        page=Page::Devices; browseAt=millis()-4000;
    } else {
        clearLink();
        if (cw::startPortal()) {
            page=Page::Portal;
        } else {
            cw::stopPortal(); page=Page::Face;
            portalFailed=true; noticeAt=millis();
        }
    }
}
bool switchChat(int step,uint32_t now) {
    if (offline() || portalFailed || !deck.swipe(step)) return false;
    showTask(now);
    return true;
}
bool chatKeysEnabled() {
    return !portalFailed && !offline() && !(state=="PAIR");
}
void buttons(uint32_t now) {
    static Page pressedPage=Page::Face;
    static bool shortAllowed=false, canPage=false;
    if (actionAfterRing!=cw::KeyAction::None && now-ringCompleteAt>=72) {
        auto action=actionAfterRing;
        actionAfterRing=cw::KeyAction::None;
        openPage(action);
    }
    const auto result=hold.update(M5.BtnA.isPressed(),M5.BtnB.isPressed(),now);
    // A task arriving during the hold must not leave a partial ring on screen.
    if (holdRingArmed && hold.key && !holdRingAllowed()) holdRingArmed=false;
    if (result==cw::KeyAction::Down) {
        // Snapshot before wake() clears both flags. A page may also close
        // automatically between press and release.
        pressedPage=page;
        holdRingArmed=holdRingAllowed();
        shortAllowed=!blanked && !dimmed && actionAfterRing==cw::KeyAction::None &&
            (page!=Page::Face || chatKeysEnabled());
        canPage=deck.pageCount()>1;
        cw::retryWifiOnInput();
        // Keep the current task's motion phase. Pressing a key must not
        // replay a completed checkmark or error shake.
        touchArmed=false; wake(false);
    } else if (result==cw::KeyAction::Cancel) {
        touchArmed=false; wake(false);
    } else if (result==cw::KeyAction::ShortA || result==cw::KeyAction::ShortB) {
        dirty=true; // Restore the live ring even if there is no other page.
        if (!shortAllowed || page!=pressedPage) return;
        if (page!=Page::Face) {feedback(Cue::Back);returnHome();}
        else if (chatKeysEnabled()) {
            const bool yellow=result==cw::KeyAction::ShortA;
            const bool changedPage=canPage && switchChat(yellow ? -1 : 1,now);
            // A single chat still gets its key tone, but only a page change vibrates.
            feedback(Cue::Button,changedPage);
        }
    } else if (result==cw::KeyAction::Devices || result==cw::KeyAction::Portal) {
        if (page==Page::Portal) return;
        feedback(Cue::Hold);
        if (!holdRingArmed || !holdRingAllowed()) {openPage(result);return;}
        actionAfterRing=result; ringCompleteAt=now; dirty=true;
    }
}
void swipe(int step,uint32_t now) {
    if (cw::deviceCount<2 || transitioningFrom>=0 || pending>=0 || outcome==Result::Selected) return;
    outcome=Result::None;
    transitioningFrom=card; direction=step;
    feedback(Cue::Swipe);
    card=(card+step+cw::deviceCount)%cw::deviceCount;
    slideAt=now; dirty=true;
}
void gestures(uint32_t now) {
    if (hold.key || hold.consumed || actionAfterRing!=cw::KeyAction::None || page==Page::Portal) {
        touchArmed=false; return;
    }
    const auto &t=M5.Touch.getDetail();
    if (t.wasPressed()) {
        cw::retryWifiOnInput();
        tapAllowed=!blanked && !dimmed;
        moved=false;
        touchArmed=transitioningFrom<0 && pending<0 && outcome!=Result::Selected;
        touchX=t.x;touchY=t.y;touchAt=now;
        wake();
    }
    if (!touchArmed) return;
    if (t.isPressed() && (abs(int(t.x)-touchX)>18 || abs(int(t.y)-touchY)>18)) moved=true;
    if (!t.wasReleased()) return;
    touchArmed=false;
    const int dx=int(t.x)-touchX,dy=int(t.y)-touchY;
    if (page==Page::Devices && abs(dx)>50 && abs(dx)>abs(dy)) {
        swipe(dx<0?1:-1,now); return;
    }
    if (page==Page::Face && abs(dx)>50 && abs(dx)>abs(dy)) {
        if (tapAllowed && switchChat(dx<0?1:-1,now)) feedback(Cue::Swipe);
        return;
    }
    if (!tapAllowed || moved || abs(dx)>18 || abs(dy)>18 || now-touchAt>600) return;
    if (page==Page::Devices) {
        if (abs(touchX-233)<125 && abs(touchY-233)<128 && validPC(card)) verifyCard(now);
    } else if (!offline() && weekly.present() && fiveHour.present()) {
        showFiveHour=!showFiveHour; dirty=true; feedback(Cue::Tap);
    } else if (page==Page::Face && !offline()) {
        feedback(Cue::Tap);
    }
}

template<class Screen> void deviceCard(Screen &g,int i,int x,float scale,uint32_t now) {
    const bool ok=reachable(i,now), current=i==cw::active;
    const bool selected=outcome==Result::Selected && i==card;
    const bool error=outcome==Result::Failed && i==card;
    const uint16_t muted=g.color565(144,159,180), green=g.color565(82,227,159);
    const uint16_t accent=error ? g.color565(255,102,118) : selected ? green :
        current ? g.color565(81,190,255) : g.color565(214,222,235);
    const int w=int(51*scale),h=int(33*scale), cy=150;
    if (selected || error) {
        const float f=min(1.0f,(now-outcomeAt)/420.f);
        int cx=error ? x+int((1-f)*8*sinf(f*6*PI)) : x;
        g.fillArc(cx,cy,40,36,0,360,accent);
        if (selected) {
            int a=min(15,int(f*45)),b=max(0,int(f*45)-15);
            if (a) g.drawWideLine(cx-22,cy,cx-22+a,cy+a,3.f,accent);
            if (b) g.drawWideLine(cx-7,cy+15,cx-7+b,cy+15-b,3.f,accent);
        } else {
            g.drawWideLine(cx-13,cy-13,cx+13,cy+13,3.f,accent);
            g.drawWideLine(cx+13,cy-13,cx-13,cy+13,3.f,accent);
        }
    } else {
        g.fillRoundRect(x-w,cy-h,w*2,h*2,9,accent);
        g.fillRoundRect(x-w+4,cy-h+4,w*2-8,h*2-12,6,g.color565(10,20,32));
        g.fillRoundRect(x-8,cy+h-1,16,13,2,accent);
        g.fillRoundRect(x-27,cy+h+9,54,4,2,accent);
        g.fillCircle(x,cy+h-4,2,TFT_BLACK);
        if (current) {
            g.drawWideLine(x-14,cy-5,x-4,cy+5,2.5f,accent);
            g.drawWideLine(x-4,cy+5,x+14,cy-13,2.5f,accent);
        }
    }
    g.setFont(&fonts::FreeSansBold18pt7b);
    g.setTextSize(1);
    int textW=g.textWidth(cw::devices[i].name);
    g.setTextSize(scale*min(1.0f,315.f/max(1,textW)));
    g.setTextColor(TFT_WHITE);g.drawString(cw::devices[i].name,x,249);
    g.setTextSize(1);
    g.setFont(&fonts::FreeSans12pt7b);
    g.setTextColor(error || selected ? accent : ok ? green : muted);
    g.drawString(selected ? "Connected" : error ? "Cannot connect" :
        pending==i ? "Verifying..." : ok ? "Online" : "Offline",x,294);
    g.setFont(&fonts::FreeSans9pt7b);
    g.setTextColor(muted);
    const char* hint=selected ? "Now listening" : error ? "No change" :
        pending==i ? "Checking identity" : current ? "Currently selected" :
        ok ? "Tap to select" : "Unavailable";
    g.drawString(hint,x,333);
}
template<class Screen> void drawDevices(Screen &g,uint32_t now) {
    const int x=g.width()/2,y=g.height()/2;
    g.fillScreen(TFT_BLACK);g.setTextDatum(baseline_center);g.setTextSize(1);
    g.setFont(&fonts::FreeSansBold9pt7b);g.setTextColor(TFT_WHITE);
    g.drawString("D E V I C E S",x,76);
    if (!cw::deviceCount) {
        g.setFont(&fonts::FreeSansBold18pt7b);g.drawString("No devices",x,218);
        g.setFont(&fonts::FreeSans12pt7b);g.drawString("Hold blue to pair",x,261);
        return;
    }
    if (transitioningFrom>=0 && now-slideAt>=270) transitioningFrom=-1;
    if (transitioningFrom>=0) {
        float u=(now-slideAt)/270.f;
        u=u*u*(3-2*u);
        // Only one name at a time, including during the transition.
        const float travel=u<.5f ? -2*u : 2*(1-u);
        deviceCard(g,u<.5f?transitioningFrom:card,x+int(direction*395*travel),1.f-.26f*fabsf(travel),now);
    } else {
        deviceCard(g,card,x,1,now);
        if (cw::deviceCount>1 && outcome!=Result::Selected) {
            for(int s : {-1,1}) {
                int cx=x+s*185;
                uint16_t ink=g.color565(170,185,202);
                g.drawWideLine(cx-s*10,y-13,cx,y,2.2f,ink);
                g.drawWideLine(cx-s*10,y+13,cx,y,2.2f,ink);
            }
        }
    }
    for (int i=0;i<cw::deviceCount;i++) {
        int px=x+(2*i-cw::deviceCount+1)*9;
        g.fillCircle(px,383,i==card?5:3,i==card ? TFT_WHITE : g.color565(80,96,117));
    }
}
template<class Screen> void compose(Screen &g,uint32_t now) {
    const bool held=showingHold();
    if (page==Page::Devices) drawDevices(g,now);
    else if (portalFailed) {
        g.fillScreen(TFT_BLACK);g.setTextDatum(middle_center);g.setFont(&fonts::FreeSansBold12pt7b);
        g.setTextColor(TFT_WHITE);g.drawString("Hotspot unavailable",233,233);
    } else drawFace(g,now,held);
    if (held) {
        const bool yellow=actionAfterRing==cw::KeyAction::None ? hold.key==1 : actionAfterRing==cw::KeyAction::Devices;
        const float angle=actionAfterRing!=cw::KeyAction::None ? 360.f : hold.progressAngle(now);
        cw::paintOuter(g,angle,yellow?g.color565(255,194,84):g.color565(81,190,255),buffered,yellow);
    }
}
