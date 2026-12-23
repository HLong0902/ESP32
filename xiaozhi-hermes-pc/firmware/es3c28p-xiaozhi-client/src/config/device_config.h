#pragma once

#include <Arduino.h>

struct DeviceConfig {
    String wifiSsid;
    String wifiPass;
    String wsUrl;       // e.g. ws://192.168.1.50:8000/xiaozhi/v1/
    String hermesUrl;   // e.g. http://192.168.1.50:8642/v1
    uint8_t brightness = 85;
    uint8_t volume = 75;
};

class DeviceConfigStore {
public:
    void load(DeviceConfig& cfg);
    void save(const DeviceConfig& cfg);
    void clear();
};
