#pragma once

#include <Arduino.h>
#include <SPI.h>

class DisplayILI9341 {
public:
    bool begin();
    void setBrightness(uint8_t percent);
    void pushPixels(int16_t x1, int16_t y1, int16_t x2, int16_t y2, const uint16_t* pixels);

private:
    SPIClass _spi{FSPI};
    void writeCmd(uint8_t cmd);
    void writeData(uint8_t data);
    void setWindow(int16_t x1, int16_t y1, int16_t x2, int16_t y2);
};
