// Letterkabouter (kopie uit Praatrobotje firmware v0.1) - pinnen van de Waveshare ESP32-S3-LCD-1.85 (SKU 28511, zonder touch).
// Bron: waveshareteam/ESP32-S3-LCD-1.85 (examples/esp-idf/ESP32-S3-LCD-1.85-Test) + docs.waveshare.com, gelezen 16-12-2026.
// De touch-versie (ESP32-S3-Touch-LCD-1.85) heeft volgens Waveshare dezelfde printplaat; touch zit hier (nog) niet in.
#pragma once
#include <stdint.h>

// I2C (gedeeld: IO-uitbreider TCA9554 0x20, klok PCF85063 0x51, bewegingssensor QMI8658 0x6B)
const int PIN_I2C_SDA = 11, PIN_I2C_SCL = 10;
const uint8_t TCA9554_ADRES = 0x20;
const uint8_t EXIO_BIT_LCD_RST = 1;   // EXIO2 (Waveshare telt EXIO vanaf 1, dus bit 1)
const uint8_t EXIO_BIT_SD_CS = 2;     // EXIO3

// rond scherm ST77916, 360x360, QSPI
const int PIN_LCD_CS = 21, PIN_LCD_SCK = 40;
const int PIN_LCD_D0 = 46, PIN_LCD_D1 = 45, PIN_LCD_D2 = 42, PIN_LCD_D3 = 41;
const int PIN_LCD_TE = 18;            // niet gebruikt (zoals in de demo)
const int PIN_LCD_BL = 5;             // achtergrondlicht, hoog = aan, PWM
const int SCHERM_B = 360, SCHERM_H = 360;

// geluid uit: PCM5101 op I2S-poort 0 (zoals de demo), geen MCLK, geen versterker-aan-pin
const int PIN_SPK_BCLK = 48, PIN_SPK_LRCK = 38, PIN_SPK_DOUT = 47;

// microfoon: I2S standaard op poort 1, 32 bit, rechter kanaal (pinnen uit de docs-tabel)
const int PIN_MIC_SCK = 15, PIN_MIC_WS = 2, PIN_MIC_SD = 39;

// knoppen
const int PIN_BOOT = 0;               // BOOT-knop, laag = ingedrukt
