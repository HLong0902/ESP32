#include <Arduino.h>
#include <Wire.h>
#include "board_pins.h"
#include "config/device_config.h"
#include "drivers/display_ili9341.h"
#include "drivers/touch_ft6336.h"
#include "drivers/audio_es8311.h"
#include "net/xiaozhi_client.h"
#include "ui/app_ui.h"

static DeviceConfigStore g_cfgStore;
static DeviceConfig g_cfg;
static DisplayILI9341 g_display;
static TouchFT6336 g_touch;
static AudioES8311 g_audio;
static XiaoZhiNetClient g_net;
static AppUI g_ui;

static void printHelp() {
    Serial.println("ES3C28P Service Console Commands:");
    Serial.println("  help                     - Show commands");
    Serial.println("  status                   - Print hardware, memory & network status");
    Serial.println("  wifi <ssid> <pass>       - Save Wi-Fi credentials and connect");
    Serial.println("  server <ws_url>          - Save XiaoZhi WebSocket URL (e.g. ws://192.168.1.50:8000/xiaozhi/v1/)");
    Serial.println("  ap                       - Start Setup AP (ES3C28P-Setup / 192.168.4.1)");
    Serial.println("  beep                     - Play test chime on ES8311 speaker");
    Serial.println("  mic                      - Sample onboard mic RMS level");
    Serial.println("  loopback                 - Record 3s from mic and play back");
    Serial.println("  led <r> <g> <b>          - Set WS2812 RGB LED (0..255)");
    Serial.println("  bright <10..100>         - Set LCD backlight brightness");
    Serial.println("  vol <0..100>             - Set speaker volume");
    Serial.println("  reset_cfg                - Clear saved NVS config");
    Serial.println("  reboot                   - Restart ESP32-S3");
}

static void handleConsoleLine(String line) {
    line.trim();
    if (line.length() == 0) return;

    if (line == "help") {
        printHelp();
    } else if (line == "status") {
        Serial.printf("Chip: %s | Flash: %lu MB | Free PSRAM: %lu bytes\n",
                      ESP.getChipModel(),
                      (unsigned long)(ESP.getFlashChipSize() / (1024 * 1024)),
                      (unsigned long)ESP.getFreePsram());
        Serial.printf("Touch FT6336G ChipID=0x%02X | Audio ES8311=%s\n",
                      g_touch.chipId(),
                      g_audio.isReady() ? "OK" : "ERR");
        Serial.printf("Net: %s | IP: %s | WS: %s\n",
                      g_net.statusText().c_str(),
                      g_net.ipText().c_str(),
                      g_cfg.wsUrl.length() ? g_cfg.wsUrl.c_str() : "(unset)");
    } else if (line.startsWith("wifi ")) {
        int s1 = line.indexOf(' ', 5);
        if (s1 > 5) {
            g_cfg.wifiSsid = line.substring(5, s1);
            g_cfg.wifiPass = line.substring(s1 + 1);
            g_cfgStore.save(g_cfg);
            g_net.connectWiFi();
            Serial.printf("Saved Wi-Fi SSID '%s', connecting...\n", g_cfg.wifiSsid.c_str());
        } else {
            Serial.println("Usage: wifi <ssid> <pass>");
        }
    } else if (line.startsWith("server ")) {
        g_cfg.wsUrl = line.substring(7);
        g_cfg.wsUrl.trim();
        g_cfgStore.save(g_cfg);
        Serial.printf("Saved WS URL: %s\n", g_cfg.wsUrl.c_str());
        g_net.connectWebSocket();
    } else if (line == "ap") {
        g_net.startSetupAP();
        Serial.println("Setup AP active: SSID=ES3C28P-Setup, IP=192.168.4.1");
    } else if (line == "beep") {
        g_audio.playChime();
        Serial.println("Speaker chime played.");
    } else if (line == "mic") {
        uint8_t lvl = g_audio.measureMicLevelPercent(256);
        Serial.printf("Mic level: %u%%\n", lvl);
    } else if (line == "loopback") {
        Serial.println("Recording 3s and playing back...");
        bool ok = g_audio.recordAndReplay(3000);
        Serial.printf("Loopback %s\n", ok ? "OK" : "FAILED");
    } else if (line.startsWith("led ")) {
        int r = 0, g = 0, b = 0;
        if (sscanf(line.c_str() + 4, "%d %d %d", &r, &g, &b) == 3) {
            rgbLedWrite(RGB_LED_PIN, (uint8_t)r, (uint8_t)g, (uint8_t)b);
            Serial.printf("RGB LED set to (%d, %d, %d)\n", r, g, b);
        }
    } else if (line.startsWith("bright ")) {
        int b = line.substring(7).toInt();
        g_cfg.brightness = (uint8_t)constrain(b, 10, 100);
        g_cfgStore.save(g_cfg);
        g_display.setBrightness(g_cfg.brightness);
        Serial.printf("Brightness = %u%%\n", g_cfg.brightness);
    } else if (line.startsWith("vol ")) {
        int v = line.substring(4).toInt();
        g_cfg.volume = (uint8_t)constrain(v, 0, 100);
        g_cfgStore.save(g_cfg);
        g_audio.setVolume(g_cfg.volume);
        Serial.printf("Volume = %u%%\n", g_cfg.volume);
    } else if (line == "reset_cfg") {
        g_cfgStore.clear();
        Serial.println("NVS cleared.");
    } else if (line == "reboot") {
        ESP.restart();
    } else {
        Serial.printf("Unknown command '%s'. Type 'help'.\n", line.c_str());
    }
}

void setup() {
    Serial.begin(115200);
    unsigned long t0 = millis();
    while (!Serial && (millis() - t0 < 2000)) delay(50);

    pinMode(BOOT_BTN_PIN, INPUT_PULLUP);
    analogReadResolution(12);

    Serial.println("[1] Loading config & I2C...");
    g_cfgStore.load(g_cfg);

    Wire.begin(BOARD_I2C_SDA, BOARD_I2C_SCL, 100000);

    Serial.println("[2] Init Display & Touch...");
    bool dispOk = g_display.begin();
    g_display.setBrightness(g_cfg.brightness);
    bool touchOk = g_touch.begin(Wire);

    Serial.println("[3] Init ES8311 Audio...");
    bool audioOk = g_audio.begin(Wire, 16000);
    g_audio.setVolume(g_cfg.volume);

    Serial.println("[4] Init LVGL UI...");
    bool uiOk = g_ui.begin(g_display, g_touch, g_audio, g_cfg, g_cfgStore, g_net);
    g_ui.setTalkCallback([](bool talking) {
        if (talking) {
            g_audio.playTone(784, 50);
            if (!g_net.sendListenStart()) {
                g_ui.setAssistantReply("Listening locally (WS server not connected).");
            }
        } else {
            g_net.sendListenStop();
            g_ui.setAssistantReply("Stopped listening.");
        }
    });
    lv_timer_handler();

    Serial.println("[5] Init Wi-Fi / WebSocket...");
    g_net.setCallbacks(
        [](const String& text) { g_ui.setAssistantReply(text); },
        [](const int16_t* pcm, size_t samples) { g_audio.playPcmChunk(pcm, samples); }
    );
    g_net.begin(g_cfg, g_cfgStore);

    rgbLedWrite(RGB_LED_PIN, 0, 16, 0);

    Serial.println("==========================================");
    Serial.println("  ES3C28P XiaoZhi Client Setup Ready");
    Serial.println("==========================================");
    Serial.printf("Display=%s | Touch(FT6336G)=%s (0x%02X) | Audio(ES8311)=%s | UI=%s\n",
                  dispOk ? "OK" : "ERR",
                  touchOk ? "OK" : "ERR",
                  g_touch.chipId(),
                  audioOk ? "OK" : "ERR",
                  uiOk ? "OK" : "ERR");
    printHelp();

    if (audioOk) {
        g_audio.playChime();
    }
}

static bool lastBootPressed = false;
static int16_t g_micStreamBuf[320]; // 20ms frame @ 16kHz

void loop() {
    if (Serial.available()) {
        handleConsoleLine(Serial.readStringUntil('\n'));
    }

    bool bootPressed = (digitalRead(BOOT_BTN_PIN) == LOW);
    if (bootPressed && !lastBootPressed) {
        g_ui.setTalkState(true);
        g_audio.playTone(784, 50);
        if (!g_net.sendListenStart()) {
            g_ui.setAssistantReply("Listening locally (WS server not connected).");
        }
    } else if (!bootPressed && lastBootPressed) {
        g_ui.setTalkState(false);
        g_net.sendListenStop();
    }
    lastBootPressed = bootPressed;

    if (g_ui.isTalking() && g_net.isWsConnected()) {
        int got = g_audio.readMicSamples(g_micStreamBuf, 320, 10);
        if (got > 0) {
            g_net.sendAudioFrame(g_micStreamBuf, (size_t)got);
        }
    }

    g_audio.updateSpeakerIdleMute();
    g_net.loop();
    g_ui.tick();
    delay(2);
}
