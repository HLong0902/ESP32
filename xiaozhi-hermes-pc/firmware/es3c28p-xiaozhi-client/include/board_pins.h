#pragma once

// ES3C28P (2.8" ESP32-S3R8 N16R8 IPS Touch Display + ES8311 Audio)

// LCD ILI9341V (SPI)
#define LCD_WIDTH           240
#define LCD_HEIGHT          320
#define LCD_PIN_CS          10
#define LCD_PIN_MOSI        11
#define LCD_PIN_SCK         12
#define LCD_PIN_MISO        13
#define LCD_PIN_DC          46
#define LCD_PIN_BL          45

// Shared I2C Bus (FT6336G 0x38 + ES8311 0x18)
#define BOARD_I2C_SDA       16
#define BOARD_I2C_SCL       15

// FT6336G Capacitive Touch
#define TOUCH_I2C_ADDR      0x38
#define TOUCH_PIN_INT       17
#define TOUCH_PIN_RST       18

// ES8311 Audio Codec + FM8002E Amplifier
#define AUDIO_I2C_ADDR      0x18
#define AUDIO_PIN_PA_EN     1    // Active LOW: LOW enables speaker amp, HIGH mutes
#define AUDIO_PIN_MCLK      4
#define AUDIO_PIN_BCLK      5
#define AUDIO_PIN_DIN       6    // Onboard Mic (ADC -> ESP32)
#define AUDIO_PIN_LRCK      7
#define AUDIO_PIN_DOUT      8    // Speaker (ESP32 -> DAC)

// MicroSD (4-bit SDIO)
#define SD_PIN_CLK          38
#define SD_PIN_CMD          40
#define SD_PIN_D0           39
#define SD_PIN_D1           41
#define SD_PIN_D2           48
#define SD_PIN_D3           47

// Misc Onboard Peripherals
#define RGB_LED_PIN         42
#define BAT_ADC_PIN         9
#define BOOT_BTN_PIN        0
