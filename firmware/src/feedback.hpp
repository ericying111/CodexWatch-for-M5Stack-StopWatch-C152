#pragma once
#include <stdint.h>
#include "tones.hpp"

namespace cw {
// A burst starts with its sound. No delays or queue of historical pulses.
struct Pulses {
    unsigned count, width, power, spacing;
    constexpr Pulses(unsigned n, unsigned ms, unsigned strength, unsigned interval)
        : count(n), width(ms), power(strength), spacing(interval) {}
    unsigned duration() const {
        return count ? (count-1)*spacing+width : 0;
    }
    bool enabledAt(uint32_t age) const {
        return age < duration() && age % spacing < width;
    }
};
inline Pulses pattern(Cue cue) {
    switch (cue) {
    case Cue::Tap: return {1,28,80,260};
    case Cue::Swipe: case Cue::Button: return {1,42,95,260};
    case Cue::Hold: return {1,57,118,260};
    case Cue::Wifi: case Cue::Switch: return {1,84,135,260};
    case Cue::Waiting: return {2,85,255,190};
    case Cue::Done: return {1,140,255,260};
    case Cue::Error: return {3,155,255,260};
    default: return {0,0,0,1};
    }
}
inline bool notification(Cue cue) {
    return cue>=Cue::Waiting && cue<=Cue::Offline;
}
inline bool audible(Cue cue, unsigned volume, bool silent, bool touch, bool notifications) {
    return !silent && volume && (notification(cue) ? notifications : touch);
}
inline bool important(Cue cue) {
    return cue==Cue::Waiting || cue==Cue::Done || cue==Cue::Error;
}
constexpr unsigned sampleRate=22050;
inline unsigned audioDuration(Cue cue) {
    return (sounds[unsigned(cue)].samples*1000U+sampleRate-1)/sampleRate;
}

// Guard sound and vibration independently, including silent gaps between pulses.
// A newer alert takes precedence. Ordinary input is never queued for replay.
struct AlertGuard {
    uint32_t start=0, duration=0;
    void tick(uint32_t now) {
        if (now-start>=duration) duration=0;
    }
    bool accept(Cue cue, uint32_t now, unsigned length) {
        tick(now);
        if (!length) return false;
        if (!important(cue)) return !duration;
        start=now;
        duration=length;
        return true;
    }
};

// Set a baseline on startup, portal exit and successful device change.
// An unstable transport must not replay the offline cue on each retry.
struct Announcements {
    bool baseline=true, offlineLatched=false, connected=false;
    uint32_t connectedSince=0;
    void reset() { baseline=true; connected=false; offlineLatched=false; }
    bool lost() {
        connected=false;
        if (baseline || offlineLatched) return false;
        offlineLatched=true;
        return true;
    }
    void received(uint32_t now) {
        if (!connected) { connectedSince=now; connected=true; }
        if (now-connectedSince>=30000) offlineLatched=false;
        baseline=false;
    }
    bool newAlert(bool freshId) const { return !baseline && freshId; }
};
}
