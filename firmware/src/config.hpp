#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <Preferences.h>

namespace cw {
constexpr const char* firmwareVersion="2.2.1";
constexpr int maxNetworks = 10;
constexpr int maxDevices = 10;
struct Computer { String id, name, key, host; };
struct SoundSettings {
    uint8_t volume=50;
    bool touch=true, notifications=true, vibration=true, silent=false;
};
extern SoundSettings sound;
extern Computer devices[maxDevices];
extern int deviceCount;
extern int active; // -1 if no target. Deleting a target never selects another.

void beginConfig(Preferences &prefs);
bool saveUsb(const String &rawJson);
bool saveUsbComputer(const String &rawJson);
bool selectDevice(int index);
bool hasWifi();
bool takeWifiSaved();
void networkTick();
void retryWifiOnInput();

bool startPortal();
bool portalTick();
void stopPortal();
void reportPortal(bool freshReply);
void reportStation();
const char *portalHtml();

// Portal reads a redacted list; credential lookup stays in config.cpp.
namespace settings {
int networkCount();
const char *ssid(int index);
bool validSSID(const char *text);
const char *apply(JsonObjectConst request); // nullptr on success
void pauseStation();
void resumeStation();
}
} // namespace cw
