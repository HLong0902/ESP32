#include "display_ili9341.h"
#include "board_pins.h"

void DisplayILI9341::writeCmd(uint8_t cmd) {
    digitalWrite(LCD_PIN_DC, LOW);
    digitalWrite(LCD_PIN_CS, LOW);
    _spi.transfer(cmd);
    digitalWrite(LCD_PIN_CS, HIGH);
}

void DisplayILI9341::writeData(uint8_t data) {
    digitalWrite(LCD_PIN_DC, HIGH);
    digitalWrite(LCD_PIN_CS, LOW);
    _spi.transfer(data);
    digitalWrite(LCD_PIN_CS, HIGH);
}

bool DisplayILI9341::begin() {
    pinMode(LCD_PIN_DC, OUTPUT);
    pinMode(LCD_PIN_CS, OUTPUT);
    digitalWrite(LCD_PIN_CS, HIGH);

    ledcAttach(LCD_PIN_BL, 5000, 8);
    setBrightness(85);

    _spi.begin(LCD_PIN_SCK, LCD_PIN_MISO, LCD_PIN_MOSI, LCD_PIN_CS);
    _spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));

    writeCmd(0x01); // SWRESET
    delay(120);
    writeCmd(0x11); // SLPOUT
    delay(120);

    writeCmd(0x3A);
    writeData(0x55); // RGB565

    writeCmd(0x36);
    writeData(0x40); // Portrait, MX=1, RGB order (BGR=0)

    writeCmd(0x21); // INVON required by ES3C28P IPS panel
    writeCmd(0x29); // DISPON
    delay(20);
    _spi.endTransaction();
    return true;
}

void DisplayILI9341::setBrightness(uint8_t percent) {
    if (percent > 100) percent = 100;
    uint32_t duty = (uint32_t)percent * 255 / 100;
    ledcWrite(LCD_PIN_BL, duty);
}

void DisplayILI9341::setWindow(int16_t x1, int16_t y1, int16_t x2, int16_t y2) {
    writeCmd(0x2A);
    uint8_t col[4] = {
        (uint8_t)(x1 >> 8), (uint8_t)(x1 & 0xFF),
        (uint8_t)(x2 >> 8), (uint8_t)(x2 & 0xFF)
    };
    digitalWrite(LCD_PIN_DC, HIGH);
    digitalWrite(LCD_PIN_CS, LOW);
    _spi.writeBytes(col, 4);
    digitalWrite(LCD_PIN_CS, HIGH);

    writeCmd(0x2B);
    uint8_t row[4] = {
        (uint8_t)(y1 >> 8), (uint8_t)(y1 & 0xFF),
        (uint8_t)(y2 >> 8), (uint8_t)(y2 & 0xFF)
    };
    digitalWrite(LCD_PIN_DC, HIGH);
    digitalWrite(LCD_PIN_CS, LOW);
    _spi.writeBytes(row, 4);
    digitalWrite(LCD_PIN_CS, HIGH);

    writeCmd(0x2C);
}

void DisplayILI9341::pushPixels(int16_t x1, int16_t y1, int16_t x2, int16_t y2, const uint16_t* pixels) {
    size_t count = (size_t)(x2 - x1 + 1) * (size_t)(y2 - y1 + 1);
    _spi.beginTransaction(SPISettings(40000000, MSBFIRST, SPI_MODE0));
    setWindow(x1, y1, x2, y2);
    digitalWrite(LCD_PIN_DC, HIGH);
    digitalWrite(LCD_PIN_CS, LOW);
    _spi.writeBytes((const uint8_t*)pixels, count * 2);
    digitalWrite(LCD_PIN_CS, HIGH);
    _spi.endTransaction();
}
