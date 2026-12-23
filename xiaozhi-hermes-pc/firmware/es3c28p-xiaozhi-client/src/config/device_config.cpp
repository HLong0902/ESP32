#include "device_config.h"
#include <Preferences.h>

static const char* NVS_NS = "es3c28p_cfg";

void DeviceConfigStore::load(DeviceConfig& cfg) {
    Preferences prefs;
    prefs.begin(NVS_NS, true);
    cfg.wifiSsid = prefs.getString("ssid", "");
    cfg.wifiPass = prefs.getString("pass", "");
    cfg.wsUrl = prefs.getString("ws_url", "");
    cfg.hermesUrl = prefs.getString("hermes_url", "");
    cfg.brightness = prefs.getUChar("bright", 85);
    cfg.volume = prefs.getUChar("vol", 75);
    prefs.end();
}

void DeviceConfigStore::save(const DeviceConfig& cfg) {
    Preferences prefs;
    prefs.begin(NVS_NS, false);
    prefs.putString("ssid", cfg.wifiSsid);
    prefs.putString("pass", cfg.wifiPass);
    prefs.putString("ws_url", cfg.wsUrl);
    prefs.putString("hermes_url", cfg.hermesUrl);
    prefs.putUChar("bright", cfg.brightness);
    prefs.putUChar("vol", cfg.volume);
    prefs.end();
}

void DeviceConfigStore::clear() {
    Preferences prefs;
    prefs.begin(NVS_NS, false);
    prefs.clear();
    prefs.end();
}
