#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WebSocketsClient.h>
#include <functional>
#include "config/device_config.h"

enum class NetState {
    OFFLINE,
    CONNECTING_WIFI,
    AP_SETUP,
    WIFI_READY,
    WS_CONNECTING,
    WS_CONNECTED
};

class XiaoZhiNetClient {
public:
    using TextCallback = std::function<void(const String& text)>;
    using AudioCallback = std::function<void(const int16_t* pcm, size_t samples)>;

    void begin(DeviceConfig& cfg, DeviceConfigStore& store);
    void loop();

    void setCallbacks(TextCallback onText, AudioCallback onAudio);
    void startSetupAP();
    void connectWiFi();
    void connectWebSocket();
    void disconnectWebSocket();

    bool sendListenStart();
    bool sendListenStop();
    bool sendTextCommand(const String& text);
    bool sendAudioFrame(const int16_t* pcm, size_t samples);

    bool isWsConnected() const { return _state == NetState::WS_CONNECTED; }
    NetState state() const { return _state; }
    String statusText() const;
    String ipText() const;
    String lastMessage() const { return _lastMessage; }

private:
    DeviceConfig* _cfg = nullptr;
    DeviceConfigStore* _store = nullptr;
    DNSServer _dns;
    WebServer _web{80};
    WebSocketsClient _ws;
    TextCallback _onText;
    AudioCallback _onAudio;
    bool _routesRegistered = false;
    bool _webStarted = false;
    bool _dnsStarted = false;
    bool _wsConfigured = false;
    NetState _state = NetState::OFFLINE;
    unsigned long _lastWsRetry = 0;
    String _lastMessage = "Ready (Phase 2 server not set)";

    void setupWebRoutes();
    void onWsEvent(WStype_t type, uint8_t* payload, size_t length);
    static String extractJsonString(const String& json, const char* key);
    static bool parseWsUrl(const String& url, String& host, uint16_t& port, String& path, bool& ssl);
};
