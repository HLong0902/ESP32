#include "xiaozhi_client.h"

bool XiaoZhiNetClient::parseWsUrl(const String& url, String& host, uint16_t& port, String& path, bool& ssl) {
    String u = url;
    u.trim();
    if (u.startsWith("wss://")) {
        ssl = true;
        u.remove(0, 6);
        port = 443;
    } else if (u.startsWith("ws://")) {
        ssl = false;
        u.remove(0, 5);
        port = 80;
    } else {
        return false;
    }

    int slashIdx = u.indexOf('/');
    String hostPort = (slashIdx >= 0) ? u.substring(0, slashIdx) : u;
    path = (slashIdx >= 0) ? u.substring(slashIdx) : "/";

    int colonIdx = hostPort.indexOf(':');
    if (colonIdx >= 0) {
        host = hostPort.substring(0, colonIdx);
        port = (uint16_t)hostPort.substring(colonIdx + 1).toInt();
    } else {
        host = hostPort;
    }
    return host.length() > 0 && port > 0;
}

void XiaoZhiNetClient::begin(DeviceConfig& cfg, DeviceConfigStore& store) {
    _cfg = &cfg;
    _store = &store;

    if (_cfg->wifiSsid.length() > 0) {
        connectWiFi();
    } else {
        startSetupAP();
    }
}

void XiaoZhiNetClient::setupWebRoutes() {
    if (!_routesRegistered) {
        auto sendPortal = [this]() {
            String html = "<!DOCTYPE html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
                          "<title>ES3C28P XiaoZhi Setup</title>"
                          "<style>body{font-family:sans-serif;max-width:420px;margin:24px auto;padding:0 16px;background:#0f172a;color:#e2e8f0}"
                          "input,button{width:100%;padding:10px;margin:6px 0;box-sizing:border-box;border-radius:6px;border:1px solid #334155}"
                          "input{background:#1e293b;color:#fff}button{background:#2563eb;color:#fff;border:0;font-weight:bold;cursor:pointer}</style></head><body>"
                          "<h2>ES3C28P XiaoZhi + Hermes Setup</h2>"
                          "<form method='POST' action='/save'>"
                          "<label>Wi-Fi SSID</label><input name='ssid' value='" + _cfg->wifiSsid + "' required>"
                          "<label>Wi-Fi Password</label><input name='pass' type='password' value='" + _cfg->wifiPass + "'>"
                          "<label>XiaoZhi WebSocket URL (Phase 2)</label><input name='ws' placeholder='ws://192.168.1.50:8000/xiaozhi/v1/' value='" + _cfg->wsUrl + "'>"
                          "<label>Hermes HTTP URL (Phase 2)</label><input name='hermes' placeholder='http://192.168.1.50:8642/v1' value='" + _cfg->hermesUrl + "'>"
                          "<button type='submit'>Save & Connect</button></form></body></html>";
            _web.send(200, "text/html", html);
        };

        _web.on("/", HTTP_GET, sendPortal);
        _web.on("/generate_204", HTTP_GET, sendPortal);
        _web.on("/hotspot-detect.html", HTTP_GET, sendPortal);
        _web.on("/connecttest.txt", HTTP_GET, sendPortal);
        _web.onNotFound([sendPortal]() { sendPortal(); });

        _web.on("/save", HTTP_POST, [this]() {
            if (_web.hasArg("ssid")) _cfg->wifiSsid = _web.arg("ssid");
            if (_web.hasArg("pass")) _cfg->wifiPass = _web.arg("pass");
            if (_web.hasArg("ws")) _cfg->wsUrl = _web.arg("ws");
            if (_web.hasArg("hermes")) _cfg->hermesUrl = _web.arg("hermes");
            _store->save(*_cfg);
            _web.send(200, "text/html", "<html><body><h3>Saved to NVS! Connecting Wi-Fi...</h3></body></html>");
            delay(400);
            connectWiFi();
        });
        _routesRegistered = true;
    }

    if (!_webStarted) {
        _web.begin();
        _webStarted = true;
    }
}

void XiaoZhiNetClient::startSetupAP() {
    disconnectWebSocket();
    WiFi.disconnect(true);
    delay(100);
    WiFi.mode(WIFI_AP);
    IPAddress apIp(192, 168, 4, 1);
    WiFi.softAPConfig(apIp, apIp, IPAddress(255, 255, 255, 0));
    bool apOk = WiFi.softAP("ES3C28P-Setup", "12345678", 1, 0, 4);
    setupWebRoutes();
    _dns.setErrorReplyCode(DNSReplyCode::NoError);
    _dnsStarted = _dns.start(53, "*", apIp);
    _state = NetState::AP_SETUP;
    _lastMessage = apOk ? "AP: ES3C28P-Setup (192.168.4.1)" : "AP start failed!";
    Serial.printf("[AP] startSetupAP ok=%d ip=%s dns=%d\n", apOk ? 1 : 0, WiFi.softAPIP().toString().c_str(), _dnsStarted ? 1 : 0);
}

void XiaoZhiNetClient::connectWiFi() {
    if (_cfg->wifiSsid.length() == 0) {
        startSetupAP();
        return;
    }
    if (_dnsStarted) {
        _dns.stop();
        _dnsStarted = false;
    }
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.begin(_cfg->wifiSsid.c_str(), _cfg->wifiPass.c_str());
    setupWebRoutes();
    _state = NetState::CONNECTING_WIFI;
    _lastMessage = "Connecting Wi-Fi: " + _cfg->wifiSsid;
}

void XiaoZhiNetClient::connectWebSocket() {
    if (WiFi.status() != WL_CONNECTED || _cfg->wsUrl.length() == 0) return;

    String host, path;
    uint16_t port = 0;
    bool ssl = false;
    if (!parseWsUrl(_cfg->wsUrl, host, port, path, ssl)) {
        _lastMessage = "Invalid WS URL: " + _cfg->wsUrl;
        return;
    }

    _ws.onEvent([this](WStype_t type, uint8_t* payload, size_t len) {
        onWsEvent(type, payload, len);
    });
    if (ssl) {
        _ws.beginSSL(host.c_str(), port, path.c_str());
    } else {
        _ws.begin(host.c_str(), port, path.c_str());
    }
    _ws.setReconnectInterval(8000);
    _wsConfigured = true;
    _state = NetState::WS_CONNECTING;
    _lastMessage = "Connecting WS: " + host + ":" + String(port);
}

void XiaoZhiNetClient::disconnectWebSocket() {
    if (_wsConfigured) {
        _ws.disconnect();
        _wsConfigured = false;
    }
}

void XiaoZhiNetClient::setCallbacks(TextCallback onText, AudioCallback onAudio) {
    _onText = onText;
    _onAudio = onAudio;
}

String XiaoZhiNetClient::extractJsonString(const String& json, const char* key) {
    String pat = String("\"") + key + "\"";
    int kIdx = json.indexOf(pat);
    if (kIdx < 0) return "";
    int colon = json.indexOf(':', kIdx + pat.length());
    if (colon < 0) return "";
    int q1 = json.indexOf('"', colon + 1);
    if (q1 < 0) return "";

    String out;
    for (int i = q1 + 1; i < (int)json.length(); i++) {
        char c = json[i];
        if (c == '\\' && i + 1 < (int)json.length()) {
            char nxt = json[++i];
            if (nxt == 'n') out += '\n';
            else out += nxt;
        } else if (c == '"') {
            break;
        } else {
            out += c;
        }
    }
    return out;
}

void XiaoZhiNetClient::onWsEvent(WStype_t type, uint8_t* payload, size_t length) {
    switch (type) {
        case WStype_CONNECTED: {
            _state = NetState::WS_CONNECTED;
            _lastMessage = "XiaoZhi WS connected";
            String hello = "{\"type\":\"hello\",\"version\":1,\"transport\":\"websocket\","
                           "\"audio_params\":{\"format\":\"pcm\",\"sample_rate\":16000,\"channels\":1,\"frame_duration\":20}}";
            _ws.sendTXT(hello);
            if (_onText) _onText("Connected to XiaoZhi Server.");
            break;
        }
        case WStype_DISCONNECTED:
            _state = (WiFi.status() == WL_CONNECTED) ? NetState::WIFI_READY : NetState::OFFLINE;
            _lastMessage = "WS disconnected (waiting for server)";
            if (_onText) _onText("Server disconnected.");
            break;
        case WStype_TEXT: {
            String msg;
            msg.reserve(length + 1);
            for (size_t i = 0; i < length; i++) msg += (char)payload[i];
            String extracted = extractJsonString(msg, "text");
            String display = extracted.length() > 0 ? extracted : msg.substring(0, 140);
            _lastMessage = display;
            if (_onText && display.length() > 0) {
                _onText(display);
            }
            break;
        }
        case WStype_BIN: {
            if (_onAudio && payload && length >= 2) {
                _onAudio((const int16_t*)payload, length / sizeof(int16_t));
            }
            break;
        }
        default:
            break;
    }
}

bool XiaoZhiNetClient::sendListenStart() {
    if (_state != NetState::WS_CONNECTED) return false;
    return _ws.sendTXT("{\"type\":\"listen\",\"state\":\"start\",\"mode\":\"manual\"}");
}

bool XiaoZhiNetClient::sendListenStop() {
    if (_state != NetState::WS_CONNECTED) return false;
    return _ws.sendTXT("{\"type\":\"listen\",\"state\":\"stop\"}");
}

bool XiaoZhiNetClient::sendTextCommand(const String& text) {
    if (_state != NetState::WS_CONNECTED) return false;
    String json = "{\"type\":\"listen\",\"state\":\"detect\",\"text\":\"" + text + "\"}";
    return _ws.sendTXT(json);
}

bool XiaoZhiNetClient::sendAudioFrame(const int16_t* pcm, size_t samples) {
    if (_state != NetState::WS_CONNECTED || !pcm || samples == 0) return false;
    return _ws.sendBIN((const uint8_t*)pcm, samples * sizeof(int16_t));
}

void XiaoZhiNetClient::loop() {
    if (_dnsStarted) _dns.processNextRequest();
    if (_webStarted) _web.handleClient();

    if (_state == NetState::CONNECTING_WIFI && WiFi.status() == WL_CONNECTED) {
        _state = NetState::WIFI_READY;
        _lastMessage = "Wi-Fi IP: " + WiFi.localIP().toString();
        if (_cfg->wsUrl.length() > 0) {
            connectWebSocket();
        }
    }

    if (_wsConfigured && WiFi.status() == WL_CONNECTED) {
        _ws.loop();
    } else if (_state == NetState::WIFI_READY && _cfg->wsUrl.length() > 0) {
        if (millis() - _lastWsRetry > 10000) {
            _lastWsRetry = millis();
            connectWebSocket();
        }
    }
}

String XiaoZhiNetClient::statusText() const {
    switch (_state) {
        case NetState::OFFLINE: return "Offline (Board Mode)";
        case NetState::CONNECTING_WIFI: return "Wi-Fi Connecting...";
        case NetState::AP_SETUP: return "Setup AP Active";
        case NetState::WIFI_READY: return (_cfg->wsUrl.length() > 0) ? "Wi-Fi OK (WS Wait)" : "Wi-Fi OK (No Server)";
        case NetState::WS_CONNECTING: return "WS Connecting...";
        case NetState::WS_CONNECTED: return "XiaoZhi Connected";
        default: return "Unknown";
    }
}

String XiaoZhiNetClient::ipText() const {
    if (_state == NetState::AP_SETUP) return WiFi.softAPIP().toString();
    if (WiFi.status() == WL_CONNECTED) return WiFi.localIP().toString();
    return "0.0.0.0";
}
