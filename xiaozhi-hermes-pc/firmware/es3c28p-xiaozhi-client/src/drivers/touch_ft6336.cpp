#include "touch_ft6336.h"
#include "board_pins.h"

bool TouchFT6336::readRegs(uint8_t startReg, uint8_t* buf, size_t len) {
    _wire->beginTransmission(TOUCH_I2C_ADDR);
    _wire->write(startReg);
    if (_wire->endTransmission(false) != 0) return false;
    size_t got = _wire->requestFrom((int)TOUCH_I2C_ADDR, (int)len);
    if (got != len) return false;
    for (size_t i = 0; i < len; i++) {
        buf[i] = _wire->read();
    }
    return true;
}

bool TouchFT6336::begin(TwoWire& wire) {
    _wire = &wire;
    pinMode(TOUCH_PIN_INT, INPUT_PULLUP);
    pinMode(TOUCH_PIN_RST, OUTPUT);
    digitalWrite(TOUCH_PIN_RST, LOW);
    delay(15);
    digitalWrite(TOUCH_PIN_RST, HIGH);
    delay(100);

    uint8_t id = 0;
    if (!readRegs(0xA3, &id, 1)) {
        return false;
    }
    _chipId = id;
    return true;
}

TouchPoint TouchFT6336::read() {
    TouchPoint pt{false, 0, 0};
    uint8_t buf[5] = {0};
    if (!readRegs(0x02, buf, sizeof(buf))) {
        return pt;
    }
    uint8_t touches = buf[0] & 0x0F;
    if (touches == 0 || touches > 2) {
        return pt;
    }
    uint16_t rawX = ((uint16_t)(buf[1] & 0x0F) << 8) | buf[2];
    uint16_t rawY = ((uint16_t)(buf[3] & 0x0F) << 8) | buf[4];

    // MADCTL=0x40 already matches FT6336G native X/Y orientation
    if (rawX >= LCD_WIDTH) rawX = LCD_WIDTH - 1;
    if (rawY >= LCD_HEIGHT) rawY = LCD_HEIGHT - 1;
    pt.x = rawX;
    pt.y = rawY;
    pt.touched = true;
    return pt;
}
