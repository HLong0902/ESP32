#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>

struct I2CPair {
    int sda;
    int scl;
    const char* label;
};

static const I2CPair CANDIDATE_I2C_PAIRS[] = {
    {16, 15, "ES3C28P Touch/Audio (16/15)"},
    {1, 3, "Waveshare Touch (1/3)"},
    {11, 10, "Waveshare IMU/RTC (11/10)"},
    {4, 5, "Alt (4/5)"},
    {6, 7, "Alt (6/7)"},
    {17, 18, "Alt (17/18)"},
    {13, 14, "Alt (13/14)"},
    {21, 47, "Alt (21/47)"},
    {47, 48, "Alt (47/48)"},
    {38, 39, "Alt (38/39)"},
    {41, 42, "Alt (41/42)"},
    {1, 2, "Alt (1/2)"},
    {4, 15, "Alt (4/15)"},
};

static const int TOUCH_RST_PINS[] = {2, 18, 39, 4, 46, 48};

static const char* identify_i2c_addr(uint8_t addr) {
    switch (addr) {
        case 0x14: return "GT911 (alt) / Touch";
        case 0x15: return "CST816 / CST820 / CST328 (alt)";
        case 0x18: return "ES8311 Audio Codec / LIS3DH";
        case 0x19: return "ES8311 (alt) / LIS3DH";
        case 0x1A: return "CST328 / CST3530 / WM8960";
        case 0x20:
        case 0x21: return "PCA9554 / XL9555 IO Expander";
        case 0x34: return "AXP2101 / AXP192 PMIC";
        case 0x38: return "FT6336G / FT6236 / FT5x06 Touch";
        case 0x3C: return "SSD1306 OLED";
        case 0x48: return "ADS1115 / TMP102";
        case 0x51: return "PCF85063 / PCF8563 RTC";
        case 0x5A: return "CST328 / CST3530 (alt)";
        case 0x5D: return "GT911 Touch";
        case 0x68: return "MPU6050 / DS3231";
        case 0x6A:
        case 0x6B: return "QMI8658 / LSM6DS3 IMU";
        case 0x76:
        case 0x77: return "BME280 / BMP280";
        default: return "Unknown I2C device";
    }
}

static void release_touch_resets() {
    Serial.println("[RST] Pulsing candidate touch reset pins...");
    for (int pin : TOUCH_RST_PINS) {
        pinMode(pin, OUTPUT);
        digitalWrite(pin, LOW);
    }
    delay(15);
    for (int pin : TOUCH_RST_PINS) {
        digitalWrite(pin, HIGH);
    }
    delay(80);
}

static void scan_i2c_pair(int sda, int scl, const char* label) {
    pinMode(sda, INPUT_PULLUP);
    pinMode(scl, INPUT_PULLUP);
    delay(2);

    // Skip lines that are actively pulled low (e.g. strapped/LCD/SD active low)
    if (digitalRead(sda) == LOW || digitalRead(scl) == LOW) {
        pinMode(sda, INPUT);
        pinMode(scl, INPUT);
        return;
    }

    Wire.begin(sda, scl, 100000);
    Wire.setTimeOut(20);

    int found = 0;
    for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
        Wire.beginTransmission(addr);
        uint8_t err = Wire.endTransmission(true);
        if (err == 0) {
            if (found == 0) {
                Serial.printf("  [FOUND] SDA=%d, SCL=%d (%s):\n", sda, scl, label);
            }
            Serial.printf("    -> 0x%02X : %s\n", addr, identify_i2c_addr(addr));
            found++;
        }
    }

    Wire.end();
    pinMode(sda, INPUT);
    pinMode(scl, INPUT);
}

static void print_chip_info() {
    Serial.println("==========================================");
    Serial.println("   ESP32-S3 Board Hardware Probe v1.0");
    Serial.println("==========================================");
    Serial.printf("Chip Model     : %s (rev %d)\n", ESP.getChipModel(), ESP.getChipRevision());
    Serial.printf("CPU Freq       : %lu MHz\n", (unsigned long)ESP.getCpuFreqMHz());
    Serial.printf("Flash Size     : %lu bytes (%.2f MB)\n", (unsigned long)ESP.getFlashChipSize(), ESP.getFlashChipSize() / (1024.0 * 1024.0));
    Serial.printf("PSRAM Found    : %s\n", psramFound() ? "YES" : "NO");
    if (psramFound()) {
        Serial.printf("PSRAM Size     : %lu bytes (%.2f MB)\n", (unsigned long)ESP.getPsramSize(), ESP.getPsramSize() / (1024.0 * 1024.0));
        Serial.printf("Free PSRAM     : %lu bytes\n", (unsigned long)ESP.getFreePsram());
    }
    Serial.printf("Free Heap      : %lu bytes\n", (unsigned long)ESP.getFreeHeap());
    Serial.println("------------------------------------------");
}

static bool i2c_read_reg(uint8_t addr, uint8_t reg, uint8_t& val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)addr, 1) != 1) return false;
    val = Wire.read();
    return true;
}

static void probe_es3c28p_i2c() {
    pinMode(18, OUTPUT);
    digitalWrite(18, LOW);
    delay(15);
    digitalWrite(18, HIGH);
    delay(80);

    Wire.begin(16, 15, 100000);
    Wire.setTimeOut(30);

    uint8_t ft_id = 0, ft_vendor = 0;
    if (i2c_read_reg(0x38, 0xA3, ft_id) && i2c_read_reg(0x38, 0xA8, ft_vendor)) {
        Serial.printf("[FT6336G] ChipID=0x%02X, VendorID=0x%02X (SDA=16, SCL=15)\n", ft_id, ft_vendor);
    } else {
        Serial.println("[FT6336G] Read failed on 0x38 (16/15)");
    }

    uint8_t es_id1 = 0, es_id2 = 0, es_ver = 0;
    if (i2c_read_reg(0x18, 0xFD, es_id1) && i2c_read_reg(0x18, 0xFE, es_id2) && i2c_read_reg(0x18, 0xFF, es_ver)) {
        Serial.printf("[ES8311]  ID1=0x%02X, ID2=0x%02X, Ver=0x%02X (SDA=16, SCL=15)\n", es_id1, es_id2, es_ver);
    } else {
        Serial.println("[ES8311]  Read failed on 0x18 (16/15)");
    }
    Wire.end();
}

static void lcd_cmd(SPIClass& spi, uint8_t cmd) {
    digitalWrite(46, LOW);
    digitalWrite(10, LOW);
    spi.transfer(cmd);
    digitalWrite(10, HIGH);
}

static void lcd_data(SPIClass& spi, uint8_t data) {
    digitalWrite(46, HIGH);
    digitalWrite(10, LOW);
    spi.transfer(data);
    digitalWrite(10, HIGH);
}

static void probe_es3c28p_lcd() {
    Serial.println("[LCD] Testing ES3C28P ILI9341 pins (CS=10, MOSI=11, SCK=12, MISO=13, DC=46, BL=45)...");
    pinMode(45, OUTPUT);
    digitalWrite(45, HIGH); // Backlight ON
    pinMode(46, OUTPUT);
    pinMode(10, OUTPUT);
    digitalWrite(10, HIGH);

    SPIClass lcdSpi(FSPI);
    lcdSpi.begin(12, 13, 11, 10);
    lcdSpi.beginTransaction(SPISettings(20000000, MSBFIRST, SPI_MODE0));

    // Read RDDID (0x04) if MISO=13 is wired
    digitalWrite(46, LOW);
    digitalWrite(10, LOW);
    lcdSpi.transfer(0x04);
    uint8_t d0 = lcdSpi.transfer(0);
    uint8_t d1 = lcdSpi.transfer(0);
    uint8_t d2 = lcdSpi.transfer(0);
    uint8_t d3 = lcdSpi.transfer(0);
    digitalWrite(10, HIGH);
    Serial.printf("[LCD] RDDID(0x04) = %02X %02X %02X %02X\n", d0, d1, d2, d3);

    // Minimal ILI9341 init + fill solid Blue-Green-Red band test
    lcd_cmd(lcdSpi, 0x01); delay(120); // SWRESET
    lcd_cmd(lcdSpi, 0x11); delay(120); // SLPOUT
    lcd_cmd(lcdSpi, 0x3A); lcd_data(lcdSpi, 0x55); // RGB565
    lcd_cmd(lcdSpi, 0x36); lcd_data(lcdSpi, 0x40); // MADCTL: MX=1, RGB order (BGR=0)
    lcd_cmd(lcdSpi, 0x21); // INVON: IPS panel requires display inversion ON
    lcd_cmd(lcdSpi, 0x29); delay(20);  // DISPON

    lcd_cmd(lcdSpi, 0x2A); lcd_data(lcdSpi, 0); lcd_data(lcdSpi, 0); lcd_data(lcdSpi, 0); lcd_data(lcdSpi, 239);
    lcd_cmd(lcdSpi, 0x2B); lcd_data(lcdSpi, 0); lcd_data(lcdSpi, 0); lcd_data(lcdSpi, 0x01); lcd_data(lcdSpi, 0x3F);
    lcd_cmd(lcdSpi, 0x2C);

    digitalWrite(46, HIGH);
    digitalWrite(10, LOW);
    for (int y = 0; y < 320; y++) {
        uint16_t c = (y < 106) ? 0xF800 : (y < 213 ? 0x07E0 : 0x001F);
        uint8_t hi = c >> 8, lo = c & 0xFF;
        for (int x = 0; x < 240; x++) {
            lcdSpi.transfer(hi);
            lcdSpi.transfer(lo);
        }
    }
    digitalWrite(10, HIGH);
    lcdSpi.endTransaction();
    Serial.println("[LCD] Color bars (Red/Green/Blue) drawn on 240x320.");
}

static void run_full_scan() {
    release_touch_resets();
    Serial.println("[I2C] Scanning candidate SDA/SCL pairs...");
    for (const auto& pair : CANDIDATE_I2C_PAIRS) {
        scan_i2c_pair(pair.sda, pair.scl, pair.label);
    }
    Serial.println("[I2C] Scan complete.");
}

// Try basic SPI LCD ST7789/ILI9341 backlight & reset check on Waveshare vs ES3C28P pins
static void probe_backlight_candidates() {
    const int bl_pins[] = {5, 45, 21, 38, 46, 1};
    Serial.println("[BL] Note: Use serial command 'bl <gpio>' to toggle a backlight pin manually.");
    (void)bl_pins;
}

static void handle_serial_command(String cmd) {
    cmd.trim();
    if (cmd.length() == 0) return;

    if (cmd == "help") {
        Serial.println("Commands: info | scan | bl <gpio> <0|1> | read <gpio>");
    } else if (cmd == "info") {
        print_chip_info();
    } else if (cmd == "scan") {
        run_full_scan();
    } else if (cmd.startsWith("bl ")) {
        int sp1 = cmd.indexOf(' ', 3);
        if (sp1 > 0) {
            int pin = cmd.substring(3, sp1).toInt();
            int val = cmd.substring(sp1 + 1).toInt();
            pinMode(pin, OUTPUT);
            digitalWrite(pin, val ? HIGH : LOW);
            Serial.printf("[BL] Set GPIO %d = %d\n", pin, val ? 1 : 0);
        }
    } else if (cmd.startsWith("read ")) {
        int pin = cmd.substring(5).toInt();
        pinMode(pin, INPUT);
        Serial.printf("[GPIO] Read GPIO %d = %d\n", pin, digitalRead(pin));
    } else {
        Serial.printf("Unknown command: %s (type 'help')\n", cmd.c_str());
    }
}

void setup() {
    Serial.begin(115200);
    unsigned long start = millis();
    while (!Serial && (millis() - start < 3000)) {
        delay(50);
    }
    delay(500);

    print_chip_info();
    run_full_scan();
    probe_es3c28p_i2c();
    probe_es3c28p_lcd();
    probe_backlight_candidates();
    Serial.println("[READY] Type 'help' or 'scan' over serial.");
}

static unsigned long last_heartbeat = 0;

void loop() {
    if (Serial.available()) {
        String line = Serial.readStringUntil('\n');
        handle_serial_command(line);
    }
    if (millis() - last_heartbeat > 15000) {
        last_heartbeat = millis();
        Serial.println("[HEARTBEAT] Board probe alive. Type 'info' or 'scan'.");
    }
    delay(20);
}
