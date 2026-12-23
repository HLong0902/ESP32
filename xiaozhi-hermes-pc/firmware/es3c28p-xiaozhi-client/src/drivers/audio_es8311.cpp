#include "audio_es8311.h"
#include "board_pins.h"
#include <math.h>

bool AudioES8311::writeReg(uint8_t reg, uint8_t val) {
    _wire->beginTransmission(AUDIO_I2C_ADDR);
    _wire->write(reg);
    _wire->write(val);
    return _wire->endTransmission(true) == 0;
}

bool AudioES8311::readReg(uint8_t reg, uint8_t& val) {
    _wire->beginTransmission(AUDIO_I2C_ADDR);
    _wire->write(reg);
    if (_wire->endTransmission(false) != 0) return false;
    if (_wire->requestFrom((int)AUDIO_I2C_ADDR, 1) != 1) return false;
    val = _wire->read();
    return true;
}

bool AudioES8311::initCodecRegisters() {
    uint8_t id1 = 0, id2 = 0;
    if (!readReg(0xFD, id1) || !readReg(0xFE, id2)) return false;
    if (id1 != 0x83 || id2 != 0x11) return false;

    // Exact Espressif / Freenove FNK0104B ES8311 init sequence for 16 kHz (MCLK = 4.096 MHz)
    writeReg(0x00, 0x1F); // Reset all registers
    delay(20);
    writeReg(0x00, 0x00); // Release reset
    writeReg(0x00, 0x80); // CSM_ON = 1 (Power on state machine)

    writeReg(0x01, 0x3F); // Enable all clocks from MCLK pin
    writeReg(0x02, 0x00); // pre_div = 1, pre_multi = 1x
    writeReg(0x03, 0x10); // single speed, adc_osr = 0x10
    writeReg(0x04, 0x10); // dac_osr = 0x10
    writeReg(0x05, 0x00); // adc_div = 1, dac_div = 1
    writeReg(0x06, 0x03); // bclk_div = 4 (reg = 4 - 1)
    writeReg(0x07, 0x00); // lrck_h
    writeReg(0x08, 0xFF); // lrck_l (256 * Fs)

    // Slave mode, standard I2S 16-bit (3 << 2 = 0x0C) for DAC (0x09) and ADC (0x0A)
    writeReg(0x09, 0x0C);
    writeReg(0x0A, 0x0C);

    // Power up analog, PGA, ADC modulator, DAC, and HP drive
    writeReg(0x0D, 0x01);
    writeReg(0x0E, 0x02);
    writeReg(0x12, 0x00);
    writeReg(0x13, 0x10);
    writeReg(0x1C, 0x6A); // ADC EQ bypass + DC offset cancel
    writeReg(0x37, 0x08); // DAC EQ bypass

    // Analog mic (LMA2718B381-OA7) PGA + ADC volume
    writeReg(0x14, 0x1A);
    writeReg(0x16, 0x24);
    writeReg(0x17, 0xC8);

    // DAC unmute & volume
    writeReg(0x31, 0x00);
    setVolume(_volumePercent);
    return true;
}

bool AudioES8311::begin(TwoWire& wire, uint32_t sampleRate) {
    _wire = &wire;
    _sampleRate = sampleRate;

    // Keep FM8002E muted during I2S/codec setup (Active LOW enable)
    pinMode(AUDIO_PIN_PA_EN, OUTPUT);
    setSpeakerEnabled(false);

    _i2s.setPins(AUDIO_PIN_BCLK, AUDIO_PIN_LRCK, AUDIO_PIN_DOUT, AUDIO_PIN_DIN, AUDIO_PIN_MCLK);
    if (!_i2s.begin(I2S_MODE_STD, _sampleRate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_LEFT)) {
        return false;
    }
    delay(20);

    _ready = initCodecRegisters();
    return _ready;
}

void AudioES8311::setSpeakerEnabled(bool enabled) {
    // ES3C28P FM8002E shutdown pin is active-high shutdown (LOW = enabled)
    digitalWrite(AUDIO_PIN_PA_EN, enabled ? LOW : HIGH);
}

void AudioES8311::setVolume(uint8_t percent) {
    if (percent > 100) percent = 100;
    _volumePercent = percent;
    uint8_t regVal = (percent == 0) ? 0x00 : (uint8_t)(((uint16_t)percent * 256 / 100) - 1);
    writeReg(0x32, regVal);
}

void AudioES8311::playTone(uint16_t freqHz, uint16_t durationMs) {
    if (!_ready) return;
    setSpeakerEnabled(true);
    delay(15);

    const size_t totalSamples = ((size_t)_sampleRate * durationMs) / 1000;
    int16_t monoChunk[256];
    size_t idx = 0;

    while (idx < totalSamples) {
        size_t n = min((size_t)256, totalSamples - idx);
        for (size_t i = 0; i < n; i++) {
            float t = (float)(idx + i) / (float)_sampleRate;
            float env = 1.0f;
            if (idx + i < 160) env = (float)(idx + i) / 160.0f;
            if (totalSamples - (idx + i) < 160) env = (float)(totalSamples - (idx + i)) / 160.0f;
            monoChunk[i] = (int16_t)(sinf(2.0f * PI * freqHz * t) * 12000.0f * env);
        }
        _i2s.write((const uint8_t*)monoChunk, n * sizeof(int16_t));
        idx += n;
    }

    memset(monoChunk, 0, 128 * sizeof(int16_t));
    _i2s.write((const uint8_t*)monoChunk, 128 * sizeof(int16_t));
    setSpeakerEnabled(false);
}

void AudioES8311::playChime() {
    playTone(880, 90);
    delay(20);
    playTone(1175, 130);
}

int AudioES8311::readMicSamples(int16_t* monoOut, size_t maxSamples, uint32_t timeoutMs) {
    if (!_ready || maxSamples == 0 || !_i2s.rxChan()) return 0;
    size_t bytesGot = 0;
    esp_err_t err = i2s_channel_read(_i2s.rxChan(), monoOut, maxSamples * sizeof(int16_t), &bytesGot, timeoutMs);
    if (err != ESP_OK && err != ESP_ERR_TIMEOUT) return 0;
    return (int)(bytesGot / sizeof(int16_t));
}

void AudioES8311::playPcmChunk(const int16_t* monoPcm, size_t sampleCount) {
    if (!_ready || !monoPcm || sampleCount == 0 || !_i2s.txChan()) return;
    if (!_streamingTxActive) {
        setSpeakerEnabled(true);
        delay(12);
        _streamingTxActive = true;
    }
    size_t bytesWritten = 0;
    i2s_channel_write(_i2s.txChan(), monoPcm, sampleCount * sizeof(int16_t), &bytesWritten, 60);
    _lastTxMs = millis();
}

void AudioES8311::updateSpeakerIdleMute() {
    if (_streamingTxActive && (millis() - _lastTxMs > 350)) {
        int16_t silence[64] = {0};
        size_t written = 0;
        if (_i2s.txChan()) {
            i2s_channel_write(_i2s.txChan(), silence, sizeof(silence), &written, 20);
        }
        setSpeakerEnabled(false);
        _streamingTxActive = false;
    }
}

uint8_t AudioES8311::computeRmsPercent(const int16_t* samples, size_t count) {
    if (!samples || count == 0) return 0;
    int64_t mean = 0;
    for (size_t i = 0; i < count; i++) mean += samples[i];
    mean /= (int64_t)count;

    uint64_t sumSq = 0;
    for (size_t i = 0; i < count; i++) {
        int32_t d = (int32_t)samples[i] - (int32_t)mean;
        sumSq += (uint64_t)(d * d);
    }
    float rms = sqrtf((float)sumSq / (float)count);
    int pct = (int)((rms / 3000.0f) * 100.0f);
    if (pct > 100) pct = 100;
    return (uint8_t)pct;
}

uint8_t AudioES8311::measureMicLevelPercent(size_t sampleCount) {
    int16_t buf[256];
    size_t n = min(sampleCount, (size_t)256);
    int got = readMicSamples(buf, n, 12);
    if (got <= 0) return 0;
    return computeRmsPercent(buf, (size_t)got);
}

bool AudioES8311::recordAndReplay(uint16_t durationMs) {
    if (!_ready) return false;
    size_t totalSamples = ((size_t)_sampleRate * durationMs) / 1000;
    int16_t* pcm = (int16_t*)ps_malloc(totalSamples * sizeof(int16_t));
    if (!pcm) return false;

    size_t offset = 0;
    while (offset < totalSamples) {
        int got = readMicSamples(pcm + offset, min((size_t)512, totalSamples - offset));
        if (got <= 0) break;
        offset += (size_t)got;
    }

    setSpeakerEnabled(true);
    delay(15);
    int16_t outChunk[256];
    size_t outIdx = 0;
    while (outIdx < offset) {
        size_t n = min((size_t)256, offset - outIdx);
        for (size_t i = 0; i < n; i++) {
            int32_t amp = (int32_t)pcm[outIdx + i] * 2;
            if (amp > 32767) amp = 32767;
            if (amp < -32768) amp = -32768;
            outChunk[i] = (int16_t)amp;
        }
        _i2s.write((const uint8_t*)outChunk, n * sizeof(int16_t));
        outIdx += n;
    }
    memset(outChunk, 0, 128 * sizeof(int16_t));
    _i2s.write((const uint8_t*)outChunk, 128 * sizeof(int16_t));
    setSpeakerEnabled(false);

    free(pcm);
    return offset > 0;
}
