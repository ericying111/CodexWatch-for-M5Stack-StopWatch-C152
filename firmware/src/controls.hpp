#pragma once
#include <stdint.h>

namespace cw {
// A nonzero title token means the PC has already rendered a real name.
// Never flash an identifier during the normal request / retry interval.
struct TitleWait {
    uint64_t token=0;
    uint32_t started=0;
    bool expired=false;
    bool update(uint64_t next,bool loaded,uint32_t now) {
        if(next!=token || loaded) {
            started=now; token=next; expired=false;
        }
        if(!token || loaded || expired || now-started<2000U) return false;
        expired=true;
        return true;
    }
    bool allowNumber() const {return !token || expired;}
};
enum class KeyAction { None, Down, ShortA, ShortB, Cancel, Devices, Portal };
constexpr uint32_t holdMs=1000;
constexpr float sweepFor(uint32_t ms) { return ms>=holdMs ? 360.f : ms*360.f/holdMs; }
// The PC sends whole seconds. Keep the fractional part between polls so
// normal network jitter cannot make the sweep jump in either direction.
struct RunningClock {
    uint32_t start=0;
    uint32_t elapsedMs(uint32_t now) const { return now-start; }
    void sync(uint32_t now,uint32_t seconds,bool continuing) {
        const uint32_t reported=seconds*1000U;
        const uint32_t local=elapsedMs(now);
        if (!continuing || local+1000U<reported || local>=reported+2000U)
            start=now-reported;
    }
    float angle(uint32_t now) const {
        return (elapsedMs(now)%60000U)*360.f/60000.f;
    }
};
constexpr bool canSelect(bool authorised,bool online,bool moving,bool busy) {
    return authorised && online && !moving && !busy;
}
// Both QR symbols share the same outer edges. Round each module boundary
// independently so the different grids stay sharp without image scaling.
constexpr int qrSide=246;
constexpr int qrLabelY=414;
constexpr int qrEdge(int column,int modules) {
    return (column*qrSide+modules/2)/modules;
}
// The screen shows only the Wi-Fi QR until a client has a local IPv4
// address. Ignore a momentary loss of association when changing screens.
struct SetupQr {
    bool browser=false;
    uint32_t lastReady=0;
    bool update(bool associated,bool hasAddress,uint32_t now) {
        if (associated && hasAddress) {
            lastReady=now;
            if (!browser) { browser=true; return true; }
        } else if (browser && now-lastReady>=1000) {
            browser=false;
            return true;
        }
        return false;
    }
};
struct Hold {
    int key=0; // 1 = yellow A, 2 = blue B
    uint32_t start=0;
    bool consumed=false;
    float progressAngle(uint32_t now) const {return sweepFor(now-start);}
    KeyAction update(bool a,bool b,uint32_t now) {
        const int down=(a?1:0)|(b?2:0);
        if (!down) {
            KeyAction result=KeyAction::None;
            if (key && !consumed) {
                if (now-start<holdMs) result=key==1 ? KeyAction::ShortA : KeyAction::ShortB;
                else result=key==1 ? KeyAction::Devices : KeyAction::Portal;
            }
            key=0; consumed=false;
            return result;
        }
        if (consumed) return KeyAction::None;
        if (down==3 || (key && key!=down)) {
            consumed=true; key=0;
            return KeyAction::Cancel; // ignore both releases until all keys are up
        }
        if (!key) {key=down;start=now;return KeyAction::Down;}
        if (now-start<holdMs) return KeyAction::None;
        consumed=true;
        return key==1 ? KeyAction::Devices : KeyAction::Portal;
    }
};
static_assert(sweepFor(0)==0 && sweepFor(250)==90 && sweepFor(500)==180 &&
              sweepFor(750)==270 && sweepFor(1000)==360,"fixed twelve o'clock sweep");
static_assert(!canSelect(true,false,false,false) && !canSelect(true,true,true,false),"no offline or in-flight switches");
}
