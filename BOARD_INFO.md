# Thông tin mạch ESP32

> Đọc bằng `esptool v5.7.0` (`esptool --port COM9 flash-id`) ngày 2026-12-22.

## Kết nối

| Mục | Giá trị |
|---|---|
| Cổng serial | `COM9` |
| Tên trong Windows | USB Serial Device (COM9) |
| USB VID / PID | `303A` / `1001` (Espressif, USB-Serial/JTAG tích hợp) |
| Chip chuyển đổi USB-UART | Không có (USB nối thẳng vào chip) |
| Baud log khởi động | `115200` |

## Chip

| Mục | Giá trị |
|---|---|
| Chip | **ESP32-S3** (QFN56), revision v0.2 |
| ROM | `esp32s3-20210327` |
| CPU | Xtensa LX7 2 nhân @ 240 MHz + nhân LP |
| Không dây | Wi-Fi 2.4 GHz, Bluetooth 5 (LE) |
| Thạch anh | 40 MHz |
| MAC | `1c:29:04:2f:0f:8c` |

## Bộ nhớ

| Mục | Giá trị |
|---|---|
| Flash | **16 MB**, Quad (4 data lines), 3.3V |
| Flash ID | Manufacturer `0x5E`, Device `0x4018` |
| PSRAM | **8 MB**, tích hợp trong chip (AP_3v3), Octal |

**Xác nhận qua eFuse** (`espefuse summary`):

| eFuse | Giá trị | Ý nghĩa |
|---|---|---|
| `PSRAM_CAP` / `PSRAM_VENDOR` | 8M / AP_3v3 | Chip có PSRAM 8 MB nằm trong vỏ → silicon là **ESP32-S3R8** |
| `FLASH_CAP` / `FLASH_VENDOR` | None / None | Flash **không** nằm trong chip → flash 16 MB là IC rời (trên module hoặc trên bo) |
| `PKG_VERSION` | 0 | Vỏ QFN56 |

→ Tổ hợp **ESP32-S3R8 + flash 16 MB rời** = cấu hình **N16R8**. Tên module/bo cụ thể không lưu trong chip, cần xem chữ khắc trên vỏ module / mặt sau PCB.

**Chữ khắc trên chip:** `ESP32-S3` / `282026` / `R8` / `MWF793000` / `FC00MDG077` → chip **trần ESP32-S3R8** hàn thẳng lên PCB (không phải module WROOM có nắp kim loại).

**Màn hình:** LCD 2.8 inch, 240x320, cảm ứng điện dung.

**Model bo mạch (ĐÃ xác nhận qua I2C probe & tài liệu hãng ngày 2026-12-22):** **Freenove ESP32-S3 Display 2.8" (`FNK0104B` / `ES3C28P`)** — tài liệu chính hãng: https://github.com/Freenove/Freenove_ESP32_S3_Display (tích hợp mic analog **LMA2718B381-OA7** marking `L514 A7J1`, codec **ES8311**, khuếch đại loa **FM8002E**, cảm ứng **FT6336G**).

### Ngoại vi đã xác thực thực tế qua `COM9` (`xiaozhi-hermes-pc/firmware/board-probe` & `es3c28p-xiaozhi-client`)

- **PSRAM & Flash runtime:** `Flash Size = 16777216 bytes (16.00 MB)`, `PSRAM Found = YES`, `PSRAM Size = 8388608 bytes (8.00 MB)`.
- **Bus I2C chung (`SDA = GPIO 16`, `SCL = GPIO 15`):**
  - `0x18`: **ES8311** Audio Codec (`ID1=0x83`, `ID2=0x11`, `Ver=0x01`) — điều khiển cả mic hàn sẵn (`LMA2718B381-OA7` / `L514 A7J1`) và loa qua **FM8002E**.
  - `0x38`: **FT6336G** Capacitive Touch (`ChipID=0x36`, `VendorID=0x05`).
- *Lý do firmware cũ báo `touch ic error!`*: Firmware demo cũ cấu hình sai chân/IC cảm ứng (không phải `FT6336G` trên `SDA=16, SCL=15`).

### Sơ đồ chân FNK0104B / ES3C28P

| Chức năng | GPIO | Trạng thái xác minh |
|---|---|---|
| I2C chung (FT6336G `0x38` + ES8311 `0x18`): SDA / SCL | `16` / `15` | **Đã xác thực phần cứng** |
| Touch FT6336G: INT / RST | `17` / `18` | **Đã xác thực phần cứng** (tọa độ X/Y native khớp `MADCTL=0x40`) |
| LCD ILI9341V SPI: CS / MOSI / SCK / MISO / DC / BL | `10` / `11` / `12` / `13` / `46` / `45` | **Đã xác thực phần cứng** (`240×320`, IPS cần `INVON` `0x21` / `invert_colors = true` và `RGB` order `MADCTL=0x40` / `LCD_RGB_ELEMENT_ORDER_RGB`) |
| Audio I2S (ES8311 + FM8002E): MCLK / BCLK / DIN(Mic) / LRCK / DOUT(Loa) / PA_EN | `4` / `5` / `6` / `7` / `8` / `1` | **Khớp 100% tài liệu Freenove (`FNK0104AB`, `PA_EN` active-low)** |
| SD (4-bit SDIO): CLK / CMD / D0 / D1 / D2 / D3 | `38` / `40` / `39` / `41` / `48` / `47` | **Khớp 100% tài liệu Freenove (`FNK0104AB`)** |
| RGB LED (WS2812B) / Battery ADC (`×2.0`) / BOOT | `42` / `9` / `0` | **Khớp 100% tài liệu Freenove (`FNK0104AB`)** |

**Firmware hiện chạy trên board:** `xiaozhi-hermes-pc/firmware/es3c28p-xiaozhi-client` (PlatformIO / Arduino-ESP32 `4.0.0` + LVGL `8.4.0` + `WebSockets 2.7.3`): màn hình chính `XiaoZhi` + drawer `Setup` kéo từ trên xuống (Wi-Fi Scan + bàn phím ảo, Auto-AP `ES3C28P-Setup` tại `192.168.4.1`, WS URL, Vol/Bri, NVS), driver `ES8311` + `ESP_I2S` stream PCM 16 kHz 2 chiều, sẵn sàng nối sang server Phase 2.

**Firmware gốc trong flash** (đã backup 4 MB đầu): Arduino-ESP32 3.2.0, build 12/06/2025, board `ESP32S3_DEV`, partition `huge_app`, `PSRAM=disabled`, `USBMode=hwcdc`.

## Cấu hình khuyến nghị

### Arduino IDE

| Tùy chọn | Giá trị |
|---|---|
| Board | `ESP32S3 Dev Module` |
| Flash Size | `16MB (128Mb)` |
| PSRAM | `OPI PSRAM` |
| USB CDC On Boot | `Enabled` (để `Serial` in qua COM9) |
| USB Mode | `Hardware CDC and JTAG` |
| Upload Speed | `921600` |

### PlatformIO (`platformio.ini`)

```ini
[env:esp32s3]
platform = espressif32
board = esp32-s3-devkitc-1
framework = arduino
upload_port = COM9
monitor_port = COM9
monitor_speed = 115200
board_build.flash_size = 16MB
board_upload.flash_size = 16MB
board_build.partitions = default_16MB.csv
board_build.arduino.memory_type = qio_opi
build_flags =
    -DBOARD_HAS_PSRAM
    -DARDUINO_USB_CDC_ON_BOOT=1
```

### ESP-IDF

```bash
idf.py set-target esp32s3
idf.py menuconfig
#   Serial flasher config  -> Flash size = 16 MB
#   Component config -> ESP PSRAM -> Support for external, SPI-connected RAM = y
#                                 -> SPI RAM config -> Mode = Octal Mode PSRAM
#   Component config -> ESP System Settings -> Channel for console output = USB Serial/JTAG
idf.py -p COM9 flash monitor
```

## Lệnh hữu ích

```bash
esptool --port COM9 chip-id        # Thông tin chip
esptool --port COM9 flash-id       # Thông tin flash
esptool --port COM9 read-mac       # Địa chỉ MAC
esptool --port COM9 erase-flash    # Xóa toàn bộ flash (cẩn thận!)
```

## Ghi chú

- Mở cổng COM9 có thể làm chip tự reset (đặc tính của USB-Serial/JTAG).
- Nếu không nạp được: giữ nút **BOOT**, nhấn **RESET**, thả **BOOT** để vào chế độ download.
- Firmware hiện có trong flash khởi động bình thường (`SPI_FAST_FLASH_BOOT`) nhưng không in log sau bootloader.
