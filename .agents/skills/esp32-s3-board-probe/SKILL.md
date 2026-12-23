---
name: esp32-s3-board-probe
description: >-
  Hardware bring-up and diagnostic probe workflow for unknown or unconfirmed
  ESP32-S3R8 2.8-inch touch LCD boards over COM9. Use when verifying flash/PSRAM,
  scanning I2C buses across candidate GPIO pairs to identify touch ICs (CST328,
  CST3530, FT6336G, GT911), audio codecs (ES8311), IMU/RTC, testing SPI LCD and
  I2S audio/mic, or updating BOARD_INFO.md with verified pinouts.
---

# ESP32-S3 Board Probe

Use this skill to confirm the exact hardware, IC revisions, and GPIO pinout of an
ESP32-S3 board before building full application firmware such as `xiaozhi-esp32`.

## Verified Board Context (`BOARD_INFO.md`)

- **Confirmed board**: **ES3C28P** (2.8" 240x320 IPS, ESP32-S3R8 N16R8, onboard mic + speaker).
- **Verified I2C bus (`SDA=16, SCL=15`)**: `0x18` (`ES8311` audio codec) and `0x38` (`FT6336G` capacitive touch, `RST=18`, `INT=17`).
- **Expected SPI LCD (`ILI9341V`)**: `CS=10, MOSI=11, SCK=12, MISO=13, DC=46, BL=45`.
- **Expected Audio I2S (`ES8311`)**: `MCLK=4, BCLK=5, DIN=6, LRCK=7, DOUT=8, PA_EN=1`.

## Prerequisites

- Check `BOARD_INFO.md` for known USB/COM port, flash size, PSRAM mode, and
  candidate pins.
- Confirm `python -m esptool --version` and `pio --version` (or `idf.py --version`)
  before flashing.
- If the existing flash has not been backed up yet, dump a backup before erasing
  or overwriting:
  ```powershell
  python -m esptool --port COM9 --baud 921600 read-flash 0 0x400000 backup_4mb.bin
  ```

## Probe Procedure

1. **Chip & Memory Verification**: Verify `psramFound()` and `ESP.getPsramSize()`
   report ~8 MB OPI PSRAM (`N16R8`) and `ESP.getFlashChipSize()` reports 16 MB.
2. **Multi-Pin I2C Scan**:
   - Avoid reserved USB (`19`, `20`), Flash/PSRAM (`26..37`), and strapping pins
     unless explicitly wired on the board.
   - Scan candidate touch/sensor/audio pairs (e.g., Waveshare `1/3`, `11/10`;
     ES3C28P `16/15`; common devkits `8/9`, `4/5`, `6/7`, `17/18`, `41/42`, `47/48`).
   - Match discovered 7-bit addresses:
     - `0x15` / `0x1A`: CST816 / CST328 / CST3530 capacitive touch
     - `0x38`: FT6336G / FT6236 capacitive touch
     - `0x14` / `0x5D`: GT911 capacitive touch
     - `0x18` / `0x19`: ES8311 audio codec
     - `0x6A` / `0x6B`: QMI8658 IMU
     - `0x51`: PCF85063 RTC
3. **Display & Audio/Mic Check**:
   - Probe SPI LCD (`ST7789` / `ILI9341`) with solid RGB color bars after confirming
     backlight GPIO.
   - Test I2S speaker output and onboard microphone signal (I2S / PDM / codec ADC).
4. **Record Verified Hardware**:
   - Update `BOARD_INFO.md` immediately with exact confirmed IC names, I2C
     addresses, and GPIO mappings. Never guess unverified pins.
