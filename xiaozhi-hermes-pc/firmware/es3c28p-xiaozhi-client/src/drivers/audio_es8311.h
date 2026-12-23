#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <ESP_I2S.h>

class AudioES8311 {
public:
    bool begin(TwoWire& wire = Wire, uint32_t sampleRate = 16000);
    void setSpeakerEnabled(bool enabled);
    void setVolume(uint8_t percent); // 0..100
    void playTone(uint16_t freqHz, uint16_t durationMs);
    void playChime();

    // Streaming helpers for XiaoZhi WebSocket loop
    int readMicSamples(int16_t* monoOut, size_t maxSamples, uint32_t timeoutMs = 20);
    void playPcmChunk(const int16_t* monoPcm, size_t sampleCount);
    void updateSpeakerIdleMute();

    uint8_t measureMicLevelPercent(size_t sampleCount = 256);
    static uint8_t computeRmsPercent(const int16_t* samples, size_t count);

    // Record to PSRAM buffer and play back
    bool recordAndReplay(uint16_t durationMs = 3000);

    bool isReady() const { return _ready; }
    uint32_t sampleRate() const { return _sampleRate; }

private:
    TwoWire* _wire = &Wire;
    I2SClass _i2s;
    bool _ready = false;
    bool _streamingTxActive = false;
    unsigned long _lastTxMs = 0;
    uint32_t _sampleRate = 16000;
    uint8_t _volumePercent = 75;

    bool writeReg(uint8_t reg, uint8_t val);
    bool readReg(uint8_t reg, uint8_t& val);
    bool initCodecRegisters();
};
