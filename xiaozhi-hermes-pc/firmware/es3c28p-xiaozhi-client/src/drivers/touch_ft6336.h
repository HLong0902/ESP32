#pragma once

#include <Arduino.h>
#include <Wire.h>

struct TouchPoint {
    bool touched;
    uint16_t x;
    uint16_t y;
};

class TouchFT6336 {
public:
    bool begin(TwoWire& wire = Wire);
    TouchPoint read();
    uint8_t chipId() const { return _chipId; }

private:
    TwoWire* _wire = &Wire;
    uint8_t _chipId = 0;
    bool readRegs(uint8_t startReg, uint8_t* buf, size_t len);
};
