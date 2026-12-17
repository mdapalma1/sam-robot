// Letterkabouter - bewegingssensor QMI8658 (op het bordje, I2C 0x6B): een tik op de buik herkennen.
// Registers volgens het QMI8658-gegevensblad en de Waveshare-demo. Nog niet getest op het bordje:
// de drempel (TIK_DREMPEL_G) moet bij de eerste test worden afgesteld, zie /api/status -> "beweging".
#pragma once
#include <Arduino.h>
#include <Wire.h>

class Beweging {
 public:
  bool ok = false;
  float drempel = 0.55f;          // g, plotselinge verandering die als tik telt
  float laatsteSchok = 0;         // voor afstellen: grootste schok van de laatste seconde

  bool begin() {
    if (lees(0x00) != 0x05) return false;              // WHO_AM_I
    schrijf(0x60, 0xB0); delay(20);                     // zachte herstart
    schrijf(0x02, 0x40);                                // CTRL1: adres telt vanzelf op, little-endian
    schrijf(0x03, 0x15);                                // CTRL2: versnelling +-4 g, ~250 Hz
    schrijf(0x08, 0x01);                                // CTRL7: alleen versnelling aan
    delay(30);
    ok = true;
    return true;
  }

  // ongeveer elke 4-5 ms aanroepen; geeft true bij een tik (niet vaker dan eens per 700 ms)
  bool tik(bool negeren) {
    if (!ok) return false;
    uint32_t nu = millis();
    if (nu - vorigeMeting < 4) return false;
    vorigeMeting = nu;
    float g;
    if (!grootte(g)) return false;
    if (!gestart) { gem = g; gestart = true; }
    float schok = fabsf(g - gem);
    gem = gem * 0.92f + g * 0.08f;                      // trage gemiddelde (zwaartekracht + rustig bewegen)
    if (schok > laatsteSchok || nu - schokTijd > 1000) { laatsteSchok = schok; schokTijd = nu; }
    if (negeren) { rustTot = nu + 300; return false; }  // tijdens eigen geluid trilt de buik mee
    if (nu < rustTot) return false;
    if (schok > drempel) { rustTot = nu + 700; return true; }
    return false;
  }

 private:
  uint32_t vorigeMeting = 0, rustTot = 0, schokTijd = 0;
  float gem = 1.0f;
  bool gestart = false;

  static uint8_t lees(uint8_t r) {
    Wire.beginTransmission(0x6B); Wire.write(r);
    if (Wire.endTransmission(false) != 0) return 0xFF;
    if (Wire.requestFrom((int)0x6B, 1) != 1) return 0xFF;
    return Wire.read();
  }
  static void schrijf(uint8_t r, uint8_t v) { Wire.beginTransmission(0x6B); Wire.write(r); Wire.write(v); Wire.endTransmission(); }
  bool grootte(float &g) {
    Wire.beginTransmission(0x6B); Wire.write(0x35);
    if (Wire.endTransmission(false) != 0) return false;
    if (Wire.requestFrom((int)0x6B, 6) != 6) return false;
    int16_t a[3];
    for (int i = 0; i < 3; i++) { uint8_t lo = Wire.read(), hi = Wire.read(); a[i] = (int16_t)(lo | (hi << 8)); }
    float x = a[0] / 8192.0f, y = a[1] / 8192.0f, z = a[2] / 8192.0f;   // +-4 g: 8192 per g
    g = sqrtf(x * x + y * y + z * z);
    return true;
  }
};
