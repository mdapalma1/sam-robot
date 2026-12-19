// SAM v1 - ogen. Zelfde vorm als SAM Studio 0.2 (Rocky_Control/web/eyes.js, stijl 'soft'):
// per oog breedte w, hoogte h, hoekstraal r, hoogte y, ooglid lid + schuinte slope, lachje smile, hartje heart.
// Uitdrukkingen gaan vloeiend in elkaar over (morph), knipperen = oog verticaal samendrukken.
#pragma once
#include <Adafruit_SSD1306.h>
#include "ogen_stijlen.h"
#include "symbolen.h"      // 2.4: symboolschermen (hart, laden, praten, zon ...)

struct OogVorm { float w, h, r, y, slope, lid, smile, heart; };
struct Gezicht { OogVorm a, b; };   // a = links (van voren gezien), b = rechts

static const OogVorm BASIS = {34, 27, 9, 0, 0, 0, 0, 0};

// Namen: de 17 van SAM Studio + de 7 standen van het praatrobotje (rust, luisteren, denken, praten, blij, slapen, offline).
static const char *UITDRUKKINGEN[] = {
  "rust", "luisteren", "denken", "praten", "blij", "slapen", "offline",
  "enthousiast", "nieuwsgierig", "verrast", "geconcentreerd", "sceptisch", "verward", "boos",
  "verdrietig", "bezorgd", "verlegen", "liefdevol", "knipoog", "slaperig", "teleurgesteld"};
static const int AANTAL_UITDRUKKINGEN = sizeof(UITDRUKKINGEN) / sizeof(UITDRUKKINGEN[0]);

inline OogVorm V(float w, float h, float r, float y, float slope = 0, float lid = 0, float smile = 0, float heart = 0) {
  return OogVorm{w, h, r, y, slope, lid, smile, heart};
}

Gezicht vormVan(const String &e) {
  OogVorm a = BASIS, b = BASIS;
  if (e == "blij")                { a = V(34, 23, 9, 0, 0, 0, 1); b = a; }
  else if (e == "enthousiast")    { a = V(37, 30, 9, -2, 0, 0, 1); b = a; }
  else if (e == "nieuwsgierig")   { a = V(29, 23, 9, 2); b = V(37, 32, 11, -2); }
  else if (e == "luisteren")      { a = V(36, 31, 11, -2); b = a; }
  else if (e == "verrast")        { a = V(35, 38, 13, -1); b = a; }
  else if (e == "geconcentreerd" || e == "denken") { a = V(37, 15, 5, 0); b = a; }
  else if (e == "sceptisch")      { a = V(35, 12, 4, 3); b = V(34, 28, 9, -2); }
  else if (e == "verward")        { a = V(29, 20, 9, 4); b = V(35, 31, 9, -3); }
  else if (e == "boos")           { a = V(36, 23, 6, 0, .32, .35); b = a; b.slope = -.32; }
  else if (e == "verdrietig")     { a = V(33, 22, 9, 3, -.25, .3); b = a; b.slope = .25; }
  else if (e == "bezorgd")        { a = V(25, 32, 11, -2, -.12, .14); b = V(29, 27, 11, 2, .12, .14); }
  else if (e == "verlegen")       { a = V(27, 20, 9, 5, 0, 0, .7); b = a; }
  else if (e == "liefdevol")      { a = V(29, 29, 11, 0, 0, 0, 0, 1); b = a; }
  else if (e == "knipoog")        { b = V(34, 4, 2, 3); }
  else if (e == "slaperig" || e == "offline") { a = V(34, 9, 4, 5); b = a; }
  else if (e == "teleurgesteld")  { a = V(32, 3, 1, 19); b = a; }
  else if (e == "slapen")         { a = V(33, 3, 1.5, 5); b = a; }
  // rust, praten en onbekend: basis
  return Gezicht{a, b};
}

static OogVorm mengOog(const OogVorm &p, const OogVorm &q, float t) {
  auto m = [t](float x, float y) { return x + (y - x) * t; };
  return OogVorm{m(p.w, q.w), m(p.h, q.h), m(p.r, q.r), m(p.y, q.y), m(p.slope, q.slope), m(p.lid, q.lid), m(p.smile, q.smile), m(p.heart, q.heart)};
}

// Ligt punt (lx,ly) (oogcoordinaten, y omlaag, onvervormd) in het oog?
static bool inOog(const OogVorm &s, float lx, float ly) {
  if (s.heart > .8f) {                      // hartje: twee rondjes + punt naar beneden
    float k = s.w / 4.0f;
    float dx1 = lx + k, dx2 = lx - k, dy = ly + k * 0.5f;
    if (dx1 * dx1 + dy * dy <= k * k * 1.1f || dx2 * dx2 + dy * dy <= k * k * 1.1f) return true;
    if (ly >= -k * 0.5f && ly <= s.w / 2.0f) { float half = (s.w / 2.0f - ly) * 0.95f; return fabsf(lx) <= half; }
    return false;
  }
  float hw = s.w / 2, hh = s.h / 2;
  if (fabsf(lx) > hw || fabsf(ly) > hh) return false;
  float r = fminf(s.r, fminf(hw, hh));
  float qx = fabsf(lx) - (hw - r), qy = fabsf(ly) - (hh - r);
  if (qx > 0 && qy > 0 && qx * qx + qy * qy > r * r) return false;      // afgeronde hoek
  if (s.smile > .01f) {                                                  // lachje: zwarte ellips onderin
    float cy = s.h * (1.15f - .62f * s.smile), rx = s.w * .68f, ry = s.h * .47f;
    float ex = lx / rx, ey = (ly - cy) / ry;
    if (ex * ex + ey * ey <= 1) return false;
  }
  if (s.lid > .01f) {                                                    // ooglid: alles boven de schuine lijn zwart
    float yl = -s.h / 2 + s.h * s.lid + s.slope * lx;
    if (ly < yl) return false;
  }
  return true;
}

class Ogen {
 public:
  explicit Ogen(Adafruit_SSD1306 &d) : scherm(d) {}
  String uitdrukking = "rust";
  float kijkX = 0, kijkY = 0;      // pixels, + = naar rechts / omlaag (van voren gezien)
  float grootte = 1.0f;
  bool zzz = false;
  int stijl = 0;
  bool mond = false;
  bool glans = false;              // zwarte pupil in elk oog (alleen gevulde stijlen), beweegt mee met de kijkrichting
  String versiering = "";          // plaatje over de ogen: hart, ader, zweet, duizelig, blos (zoals StackChan-decorators)
  uint32_t versieringTot = 0;
  bool nieuwsgierig = true;        // 2.2: oog aan de kant waar hij heen kijkt wordt iets groter (idee RoboEyes 'curiosity', zelf gebouwd)
  bool ademen = true;              // ogen gaan heel licht op en neer (StackChan 'breath')
  float pupilX = 0, pupilY = 0;    // -1..1, gezet vanuit de kijkrichting van SAM               // mondje als losse laag (niet bij kaomoji: die heeft er zelf een)                   // 0 = SAM (vloeiend), 1..7 = stijlen uit SAM Studio (vooraf getekend)

  void zet(const String &e) {
    if (e == uitdrukking) return;
    van = huidige(); naar = vormVan(e); morphStart = millis(); uitdrukking = e;
    if (stijl > 0) knipper();        // bij de vaste stijlen wisselt het beeld achter een knipper
  }
  void knipper() { if (knipStart == 0) knipStart = millis(); }

  // 2.2: EFFECTEN — grappige korte acts: niezen, hik, kietel, hypnose, kortsluiting, zonnebril, traan, staren, zucht
  String effect = "";
  uint32_t effectStart = 0, effectTot = 0;
  void startEffect(const String &e, uint32_t ms) { effect = e; effectStart = millis(); effectTot = effectStart + ms; }
  bool effectBezig() { return effect.length() && millis() < effectTot; }
  bool geenKnipper() { return effectBezig() && (effect == "staren" || effect == "hypnose" || effect == "kortsluiting"); }
  // past knipperen en kijkrichting aan tijdens een effect (alleen de vloeiende SAM-stijl)
  void effectOgen(uint32_t nu, float &blink, float &dx, float &dy) {
    if (!effectBezig()) return;
    uint32_t t = nu - effectStart;
    if (effect == "niezen") {
      if (t < 900) blink = fmaxf(blink, .55f * t / 900.0f);            // "ha... ha..."
      else if (t < 1250) { blink = 1; dy += 4; }                        // "TSJOE!"
    } else if (effect == "hik") {
      if (t < 160) dy -= 5;
    } else if (effect == "zucht") {                                     // met de ogen rollen
      if (t > 300 && t < 1700) { float h = (t - 300) / 1400.0f * 2 * PI - PI / 2; dx += 12 * cosf(h); dy += -5 + 6 * sinf(h); }
    } else if (effect == "kietel") {
      blink = fmaxf(blink, .35f + .15f * sinf(t * .03f)); dx += 3 * sinf(t * .05f);
    } else if (effect == "staren") {
      if (effectTot - nu < 900) blink = fmaxf(blink, 1 - (effectTot - nu) / 900.0f);   // aan het eind: dramatisch langzaam dicht
    }
  }
  // volledig eigen beeld (in plaats van de ogen)? dan true
  bool tekenEffectVol(uint32_t nu) {
    if (!effectBezig()) return false;
    uint32_t t = nu - effectStart;
    const uint16_t W = SSD1306_WHITE;
    if (effect == "hypnose") {                                          // twee draaiende spiralen
      scherm.clearDisplay();
      for (int o = 0; o < 2; o++) {
        int ox = o ? 90 : 38, oy = 30;
        float draai = t * .006f * (o ? -1 : 1);
        float px = ox, py = oy;
        for (int i = 1; i < 140; i++) {
          float h = i * .16f + draai, r = i * .16f;
          float x = ox + r * cosf(h), y = oy + r * sinf(h) * .9f;
          scherm.drawLine((int)px, (int)py, (int)x, (int)y, W); px = x; py = y;
        }
      }
      return true;
    }
    if (effect == "kortsluiting" && t >= 1500) {                        // ogen uit, laadrondje, rookwolkjes
      scherm.clearDisplay();
      int stap = (t / 110) % 8;
      for (int i = 0; i < 8; i++) {
        float h = i * PI / 4;
        int x = 64 + (int)lroundf(12 * cosf(h)), y = 34 + (int)lroundf(12 * sinf(h));
        if (i == stap) scherm.fillCircle(x, y, 3, W); else if ((i + 1) % 8 == stap) scherm.fillCircle(x, y, 2, W); else scherm.drawPixel(x, y, W);
      }
      for (int i = 0; i < 3; i++) {
        uint32_t f = (t + i * 700) % 2100;
        int y = 18 - (int)(f / 110), x = 100 + i * 6 + (int)lroundf(3 * sinf(f * .006f));
        if (y > -6) scherm.drawCircle(x, y, 2 + f / 700, W);
      }
      return true;
    }
    return false;
  }
  // plaatje over de ogen heen
  void tekenEffectOver(uint32_t nu) {
    if (!effectBezig()) { if (effect.length()) effect = ""; return; }
    uint32_t t = nu - effectStart;
    const uint16_t W = SSD1306_WHITE, Z = SSD1306_BLACK;
    if (effect == "kortsluiting") {                                     // storingsstrepen
      for (int i = 0; i < 6; i++) {
        int y = random(0, 64), h = random(1, 4), x = random(-20, 40);
        scherm.fillRect(x, y, random(30, 110), h, SSD1306_INVERSE);
      }
      if ((t / 90) % 3 == 0) scherm.drawLine(random(128), 0, random(128), 63, W);
    } else if (effect == "niezen" && t >= 1250) {                       // snotbel onder het rechteroog
      uint32_t b = t - 1250;
      int r = b < 2200 ? 2 + (int)(b / 280) + (int)lroundf(sinf(b * .012f)) : 0;
      if (r > 0) { scherm.fillCircle(84, 52, r + 1, Z); scherm.drawCircle(84, 52, r, W); scherm.drawPixel(84 - r / 2, 52 - r / 2, W); }
      else if (b < 2600) for (int i = 0; i < 6; i++) { float h = i * PI / 3; scherm.drawPixel(84 + (int)(9 * cosf(h)), 52 + (int)(6 * sinf(h)), W); }   // plop
      if (b < 700) { scherm.setTextSize(1); scherm.setTextColor(W); scherm.setCursor(2, 2); scherm.print("TSJOE!"); }
    } else if (effect == "niezen") {
      scherm.setTextSize(1); scherm.setTextColor(W); scherm.setCursor(2, 2); scherm.print(t < 450 ? "ha..." : "ha... ha...");
    } else if (effect == "hik" && t < 450) {
      scherm.fillRect(100, 0, 28, 10, Z); scherm.setTextSize(1); scherm.setTextColor(W); scherm.setCursor(102, 1); scherm.print("hik");
    } else if (effect == "kietel") {
      scherm.setTextSize(1); scherm.setTextColor(W);
      scherm.setCursor(4 + (int)(3 * sinf(t * .02f)), 2); scherm.print("hihi");
      scherm.setCursor(98, 54 + (int)(2 * sinf(t * .025f))); scherm.print("haha");
    } else if (effect == "zonnebril") {                                 // zonnebril over beide ogen
      int y = 18 + (int)lroundf(kijkY * .6f), dx = (int)lroundf(kijkX);
      for (int o = 0; o < 2; o++) {
        int x = (o ? 70 : 14) + dx;
        scherm.fillRoundRect(x, y, 44, 24, 8, W);
        for (int s = 0; s < 3; s++) scherm.drawLine(x + 8 + s * 4, y + 18, x + 18 + s * 4, y + 4, Z);   // glimstreepjes
      }
      scherm.fillRect(56 + dx, y + 5, 16, 3, W);                        // brugje
      scherm.drawLine(14 + dx, y + 6, 2 + dx, y + 2, W); scherm.drawLine(114 + dx, y + 6, 126 + dx, y + 2, W);
    } else if (effect == "traan") {                                     // traan die langs de wang loopt
      int y = 40 + (int)((t / 45) % 24);
      scherm.fillCircle(40, y + 4, 3, W); scherm.fillTriangle(37, y + 3, 43, y + 3, 40, y - 4, W);
    } else if (effect == "zucht" && t > 1500 && t < 2600) {
      scherm.setTextSize(1); scherm.setTextColor(W); scherm.setCursor(100, 55); scherm.print("pfff");
    }
  }
  // 2.2: KLAP — hij krijgt een knal: flits, barsten in het glas, één oog dik, daarna een pleister
  uint32_t klapStart = 0;
  int8_t klapX = 0, klapY = 0, klapKant = 0;      // inslagpunt en welk oog dik wordt (-1 links, 1 rechts)
  uint8_t barstN = 0;
  int8_t barst[44][4];                            // lijnstukjes x0,y0,x1,y1
  static const uint32_t KLAP_BARST = 6000, KLAP_EIND = 14000;   // 6 s barsten, daarna 8 s pleister
  void startKlap() {
    klapStart = millis(); if (!klapStart) klapStart = 1;
    klapKant = random(2) ? 1 : -1;
    klapX = 64 + klapKant * random(14, 40); klapY = random(14, 46);
    barstN = 0;
    int stralen = random(5, 8);
    for (int s = 0; s < stralen && barstN < 40; s++) {
      float h = s * (2 * PI / stralen) + random(-30, 31) / 100.0f;
      float x = klapX, y = klapY;
      int stukken = random(3, 6);
      for (int i = 0; i < stukken && barstN < 44; i++) {
        h += random(-45, 46) / 100.0f;
        float l = random(6, 15);
        float nx = x + cosf(h) * l, ny = y + sinf(h) * l * .8f;
        barst[barstN][0] = constrain((int)x, 0, 127); barst[barstN][1] = constrain((int)y, 0, 63);
        barst[barstN][2] = constrain((int)nx, 0, 127); barst[barstN][3] = constrain((int)ny, 0, 63);
        barstN++;
        if (i == 1 && barstN < 44 && random(2)) {         // zijtakje
          float th = h + (random(2) ? .9f : -.9f), tl = random(5, 10);
          barst[barstN][0] = constrain((int)nx, 0, 127); barst[barstN][1] = constrain((int)ny, 0, 63);
          barst[barstN][2] = constrain((int)(nx + cosf(th) * tl), 0, 127); barst[barstN][3] = constrain((int)(ny + sinf(th) * tl * .8f), 0, 63);
          barstN++;
        }
        x = nx; y = ny;
      }
    }
  }
  bool klapBezig() { return klapStart && millis() - klapStart < KLAP_EIND; }
  // 2.2c: OPGEZWOLLEN OOG na een klap (voor elke oogstijl hetzelfde): dikke bult met een blauwe plek (stippels),
  // zwaar hangend ooglid, het oog zelf nog maar een spleetje open, en zwellingsstreepjes ernaast.
  void tekenDikOog(uint32_t nu, float ox, float oy) {
    float d = klapDik(nu);
    if (d <= .03f) return;
    float k = fminf(1.0f, d / .22f);                       // 0..1: hoe dik
    const uint16_t W = SSD1306_WHITE, Z = SSD1306_BLACK;
    int ex = (int)lroundf(ox), ey = (int)lroundf(oy);
    scherm.fillRect(klapKant < 0 ? 0 : 64, 0, 64, 64, Z);  // het gewone oog aan die kant weg
    float rx = 16 + 8 * k, ry = 13 + 7 * k;                // de bult
    for (int y = ey - (int)ry - 1; y <= ey + (int)ry + 1; y++)
      for (int x = ex - (int)rx - 1; x <= ex + (int)rx + 1; x++) {
        float e = ((x - ex) / rx) * ((x - ex) / rx) + ((y - ey) / ry) * ((y - ey) / ry);
        if (e > 1.0f) continue;
        if (e > .84f) scherm.drawPixel(x, y, W);                             // rand van de zwelling
        else if (e > .40f && ((x + 2 * y) % 4 == 0)) scherm.drawPixel(x, y, W); // blauwe plek (stippels)
      }
    // het oog: amandel, maar boven afgedekt door het ooglid -> alleen een smal spleetje zichtbaar
    float hw = 12 + 2 * k, hh = 8;
    int oogY = ey + 3, lid = oogY + (int)lroundf(hh * (.05f + .35f * k));     // hoe dikker, hoe verder dicht
    for (int y = oogY - (int)hh; y <= oogY + (int)hh; y++)
      for (int x = ex - (int)hw; x <= ex + (int)hw; x++) {
        float e = ((x - ex) / hw) * ((x - ex) / hw) + ((y - oogY) / hh) * ((y - oogY) / hh);
        if (e <= 1.0f) scherm.drawPixel(x, y, y >= lid ? W : Z);
      }
    for (int x = ex - (int)hw - 2; x <= ex + (int)hw + 2; x++) {                // dik, hangend ooglid (3 px, gebogen)
      float t = (x - ex) / (hw + 2);
      int y = lid - 2 - (int)lroundf((1 - t * t) * 3);
      scherm.drawPixel(x, y, W); scherm.drawPixel(x, y - 1, W); scherm.drawPixel(x, y - 2, W);
      scherm.drawPixel(x, y + 1, Z);
    }
    int sx = ex + klapKant * ((int)rx + 3), sy = ey - (int)ry + 2;            // zwellingsstreepjes buitenom
    for (int i = 0; i < 3; i++) scherm.drawLine(sx + klapKant * i * 2, sy + i * 5, sx + klapKant * (i * 2 + 4), sy + i * 5 - 2, W);
  }
  float klapDik(uint32_t nu) {                    // hoeveel groter het dikke oog is (zwelt op, zakt langzaam terug)
    if (!klapBezig()) return 0;
    uint32_t t = nu - klapStart;
    if (t < 300) return .22f * t / 300.0f;
    if (t < 10000) return .22f;
    return .22f * (1 - (t - 10000) / 4000.0f);
  }
  void tekenKlap(uint32_t nu) {
    if (!klapStart) return;
    uint32_t t = nu - klapStart;
    if (t >= KLAP_EIND) { klapStart = 0; return; }
    if (t < 120) { scherm.fillScreen(SSD1306_WHITE); return; }      // flits
    if (t < KLAP_BARST) {
      for (int i = 0; i < barstN; i++) scherm.drawLine(barst[i][0], barst[i][1], barst[i][2], barst[i][3], SSD1306_INVERSE);
      scherm.fillCircle(klapX, klapY, 2, SSD1306_INVERSE);          // het inslagpuntje
    } else {                                                         // pleister op de plek van de inslag
      // 2.2b: grote pleister (± 46x20), schuin geplakt: twee lagen, gaatjes en een wit kussentje in het midden
      int x = klapKant < 0 ? 37 : 91, y = 10;                       // 2.2c: op het voorhoofd boven het dikke oog, zodat dat zichtbaar blijft
      const uint16_t W = SSD1306_WHITE, Z = SSD1306_BLACK;
      for (int i = -23; i <= 23; i++) {                           // schuine band: elke kolom een stukje omlaag
        int yy = y + i / 6;
        scherm.drawFastVLine(x + i, yy - 10, 21, Z);
        scherm.drawPixel(x + i, yy - 10, W); scherm.drawPixel(x + i, yy + 10, W);
      }
      scherm.drawLine(x - 23, y - 14, x - 23, y + 6, W); scherm.drawLine(x + 23, y - 6, x + 23, y + 14, W);
      for (int i = -20; i <= 20; i += 4) for (int j = -6; j <= 6; j += 4)
        if (abs(i) > 9) scherm.drawPixel(x + i, y + i / 6 + j, W);   // gaatjes
      scherm.fillRoundRect(x - 8, y - 6, 17, 13, 2, W);              // kussentje
      scherm.drawFastHLine(x - 5, y, 11, Z); scherm.drawFastVLine(x, y - 3, 7, Z);   // kruisje erop
    }
  }
  String tekst = "";               // 2.2: korte tekst in plaats van de ogen
  uint32_t tekstTot = 0;
  void zetTekst(const String &t, uint32_t ms) { tekst = t.substring(0, 40); tekstTot = millis() + constrain(ms, 300u, 15000u); }
  int symbool = -1;                 // 2.4: symboolscherm in plaats van de ogen (-1 = geen)
  uint32_t symboolTot = 0, symboolStart = 0;
  bool zetSymbool(const String &n, uint32_t ms) {
    for (int i = 0; i < AANTAL_SYMBOLEN; i++)
      if (n == SYMBOOL_NAAM[i]) { symbool = i; symboolStart = millis(); symboolTot = ms ? millis() + ms : 0; return true; }
    symbool = -1; return n == "uit" || n == "";
  }
  void tekenSymbool(uint32_t nu) {
    int f = ((nu - symboolStart) / 125) % SYMBOOL_AANTAL[symbool];       // 8 beeldjes per seconde
    const uint8_t *b = SYMBOOL_BEELD[SYMBOOL_START[symbool] + f];
    scherm.clearDisplay();
    for (int y = 0; y < 64; y++)
      for (int x = 0; x < 128; x++)
        if (pgm_read_byte(&b[(y >> 3) * 128 + x]) & (1 << (y & 7))) scherm.drawPixel(x, y, SSD1306_WHITE);
  }
  void zetVersiering(const String &v, uint32_t ms) { versiering = v; versieringTot = ms ? millis() + ms : 0; }
  void teken(bool tonen = true) {
    uint32_t nu = millis();
    if (versieringTot && nu >= versieringTot) { versiering = ""; versieringTot = 0; }
    adem = ademen ? 0.9f * sinf(nu * (2 * PI / 4200.0f)) : 0;
    if (tekst.length() && nu < tekstTot) { tekenTekst(); if (tonen) scherm.display(); return; }
    if (tekst.length()) tekst = "";
    if (symbool >= 0 && symboolTot && nu >= symboolTot) symbool = -1;
    if (symbool >= 0) { tekenSymbool(nu); if (tonen) scherm.display(); return; }
    if (tekenEffectVol(nu)) { tekenKlap(nu); if (tonen) scherm.display(); return; }
    float blink = 0;
    if (knipStart) {                         // 60 ms dicht, 90 ms open
      uint32_t t = nu - knipStart;
      if (t < 60) blink = t / 60.0f; else if (t < 150) blink = 1 - (t - 60) / 90.0f; else knipStart = 0;
    }
    if (stijl > 0 && stijl < AANTAL_STIJLEN) { tekenStijl(blink, nu); if (tonen) scherm.display(); return; }
    Gezicht g = huidige();
    float puls = 1.0f;
    if (uitdrukking == "praten") puls = 1.0f + 0.05f * sinf(nu * 0.025f);
    scherm.clearDisplay();
    bool mondAan = mondActief();
    float edx = 0, edy = 0;
    effectOgen(nu, blink, edx, edy);
    float cx = 64 + kijkX + edx, cy = 32 + kijkY + edy + adem - (mondAan ? 7 : 0), sc = grootte * puls * (mondAan ? .8f : 1.0f);
    float nl = 1, nr = 1;
    if (nieuwsgierig) {
      nl += 0.18f * fmaxf(0, fminf(1, -kijkX / 16.0f));
      nr += 0.18f * fmaxf(0, fminf(1, kijkX / 16.0f));
    }
    float dik = klapDik(nu);                     // 2.2: dik oog na een klap (het andere knijpt half dicht)
    float bl = blink, br = blink;
    if (dik > 0) {                               // het gezonde oog knijpt half dicht van de pijn
      if (klapKant < 0) br = fmaxf(blink, .45f); else bl = fmaxf(blink, .45f);
    }
    tekenOog(g.a, cx - 26 * sc, cy, sc * nl, bl);
    tekenOog(g.b, cx + 26 * sc, cy, sc * nr, br);
    if (glans && blink < .5f) tekenGlans();
    tekenDikOog(nu, cx + klapKant * 26 * sc, cy);
    if (mondAan) tekenMond(nu);
    tekenVersiering(nu);
    if (zzz) {
      int f = (nu / 600) % 3;
      scherm.setTextSize(1); scherm.setTextColor(SSD1306_WHITE);
      scherm.setCursor(108, 10 - f * 3); scherm.print("z");
      if (f > 0) { scherm.setCursor(116, 4 - f); scherm.print("z"); }
    }
    tekenEffectOver(nu);
    tekenKlap(nu);
    if (tonen) scherm.display();
  }

 private:
  Adafruit_SSD1306 &scherm;
  float adem = 0;

  void tekenTekst() {
    // grote letters als het past (max 10 tekens per regel), anders klein; gecentreerd, max 2 regels groot / 5 regels klein
    scherm.clearDisplay(); scherm.setTextColor(SSD1306_WHITE); scherm.setTextWrap(false);
    int grootte = tekst.length() <= 20 ? 2 : 1, per = grootte == 2 ? 10 : 21, h = grootte == 2 ? 16 : 9;
    String regels[5]; int n = 0; String rest = tekst;
    while (rest.length() && n < (grootte == 2 ? 2 : 5)) {
      int knip = rest.length() <= per ? rest.length() : rest.lastIndexOf(' ', per);
      if (knip <= 0) knip = min((int)rest.length(), per);
      regels[n++] = rest.substring(0, knip); rest = rest.substring(knip); rest.trim();
    }
    scherm.setTextSize(grootte);
    int y0 = 32 - n * h / 2;
    for (int i = 0; i < n; i++) {
      int w = regels[i].length() * 6 * grootte;
      scherm.setCursor(max(0, 64 - w / 2), y0 + i * h); scherm.print(regels[i]);
    }
  }

  // ---- plaatjes over de ogen (eigen tekeningen, idee uit StackChan avatar/decorators) ----
  void tekenVersiering(uint32_t nu) {
    String v = versiering;
    if (v == "") {                                       // vanzelf bij sommige uitdrukkingen
      if (uitdrukking == "liefdevol") v = "hart";
      else if (uitdrukking == "boos") v = "ader";
      else if (uitdrukking == "bezorgd") v = "zweet";
      else if (uitdrukking == "verward") v = "duizelig";
      else if (uitdrukking == "verlegen") v = "blos";
      else if (uitdrukking == "denken") v = "denken";
    }
    if (v == "") return;
    const uint16_t W = SSD1306_WHITE, Z = SSD1306_BLACK;
    if (v == "hart") {                                   // klopt: groter en kleiner, rechtsboven
      float k = 1.0f + 0.18f * sinf(nu * 0.012f);
      int x = 112, y = 10, r = (int)lroundf(3 * k);
      scherm.fillCircle(x - r, y, r, W); scherm.fillCircle(x + r, y, r, W);
      scherm.fillTriangle(x - 2 * r - 1, y + 1, x + 2 * r + 1, y + 1, x, y + (int)lroundf(4.5f * k) + r, W);
    } else if (v == "ader") {                            // boze ader (kruisje van vier boogjes), rechtsboven
      int x = 113, y = 9, d = (nu / 250) % 2;
      scherm.fillRect(x - 8, y - 8 - d, 17, 17 + d, Z);
      for (int i = 0; i < 4; i++) {
        int sx = (i & 1) ? 1 : -1, sy = (i & 2) ? 1 : -1;
        scherm.drawLine(x + sx * 2, y + sy * (6 + d), x + sx * 2, y + sy * 2, W);
        scherm.drawLine(x + sx * 2, y + sy * 2, x + sx * (6 + d), y + sy * 2, W);
      }
    } else if (v == "zweet") {                           // druppel die langs de linkerkant zakt
      int y = 4 + (int)((nu / 60) % 16);
      scherm.fillCircle(14, y + 4, 3, W); scherm.fillTriangle(11, y + 3, 17, y + 3, 14, y - 3, W);
    } else if (v == "duizelig") {                        // draaiende sterretjes boven de ogen
      for (int i = 0; i < 3; i++) {
        float h = nu * 0.004f + i * 2.094f;
        int x = 64 + (int)lroundf(30 * cosf(h)), y = 6 + (int)lroundf(4 * sinf(h));
        scherm.drawPixel(x, y, W); scherm.drawPixel(x - 1, y, W); scherm.drawPixel(x + 1, y, W);
        scherm.drawPixel(x, y - 1, W); scherm.drawPixel(x, y + 1, W);
      }
    } else if (v == "denken") {                          // 2.2: denkwolkje rechtsboven met drie puntjes die om de beurt oplichten (idee maxheadbox)
      int x = 110, y = 9, a = (nu / 300) % 4;
      scherm.fillRoundRect(x - 13, y - 6, 27, 12, 6, Z); scherm.drawRoundRect(x - 13, y - 6, 27, 12, 6, W);
      scherm.fillCircle(x - 14, y + 9, 1, W); scherm.drawPixel(x - 17, y + 12, W);
      for (int i = 0; i < 3; i++) {
        if (i < a) scherm.fillCircle(x - 6 + i * 6, y, 2, W); else scherm.drawPixel(x - 6 + i * 6, y, W);
      }
    } else if (v == "wereld") {                          // 2.2: draaiende wereldbol rechtsboven (iets opzoeken op internet)
      int x = 113, y = 11, r = 9;
      scherm.fillCircle(x, y, r + 1, Z); scherm.drawCircle(x, y, r, W);
      scherm.drawLine(x - r, y, x + r, y, W);
      scherm.drawLine(x - r + 2, y - 5, x + r - 2, y - 5, W); scherm.drawLine(x - r + 2, y + 5, x + r - 2, y + 5, W);
      float f = fmodf(nu * 0.002f, 1.0f);                // meridiaan schuift van links naar rechts
      int b = (int)lroundf(r * fabsf(cosf(f * PI)));
      for (int i = 0; i < 40; i++) {                    // eigen ellips (Adafruit GFX heeft er geen)
        float h = i * (2 * PI / 40);
        scherm.drawPixel(x + (int)lroundf(b * cosf(h)), y + (int)lroundf(r * sinf(h)), W);
      }
    } else if (v == "blos") {                            // streepjes op de wangen
      int y = 46 + (int)lroundf(kijkY * .3f);
      for (int z = 0; z < 2; z++) {
        int x = (z ? 92 : 20) + (int)lroundf(kijkX * .5f);
        for (int i = 0; i < 3; i++) scherm.drawLine(x + i * 4, y + 3, x + i * 4 + 3, y, W);
      }
    }
  }
  int beeldIndex = 0;              // welk vooraf getekend beeld nu getoond wordt

  void tekenGlans() {
    // per helft van het scherm: zoek het oog (verlichte pixels) en zet de pupil erin, verschoven naar de kijkrichting
    const char *id = (stijl > 0 && stijl < AANTAL_STIJLEN) ? STIJL_ID[stijl] : "soft";
    static const char *GEVULD[] = {"soft", "round", "pill", "pixel", "cat", "visor"};
    bool gevuld = false;
    for (auto g : GEVULD) if (strcmp(id, g) == 0) gevuld = true;
    if (!gevuld) return;
    bool vierkant = strcmp(id, "pixel") == 0;
    for (int helft = 0; helft < 2; helft++) {
      int xa = helft ? 64 : 0, xb = helft ? 127 : 63, x0 = 999, x1 = -1, y0 = 999, y1 = -1;
      for (int y = 0; y < 50; y++)                       // onderste rij (mondje, blosjes) niet meetellen
        for (int x = xa; x <= xb; x++)
          if (scherm.getPixel(x, y)) { x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y); }
      int w = x1 - x0, h = y1 - y0;
      if (x1 < 0 || w < 10 || h < 10) continue;          // gesloten of te klein oog: geen puntje
      float r = fmaxf(2.0f, fminf(w, h) * .16f);
      float px = constrain(pupilX, -1.0f, 1.0f), py = constrain(pupilY, -1.0f, 1.0f);
      float cx = (x0 + x1) / 2.0f + px * (w / 2.0f - r - 1.5f), cy = (y0 + y1) / 2.0f + py * (h / 2.0f - r - 1.5f);
      for (int y = (int)(cy - r); y <= (int)(cy + r) + 1; y++)
        for (int x = (int)(cx - r); x <= (int)(cx + r) + 1; x++) {
          float dx = x + .5f - cx, dy = y + .5f - cy;
          bool binnen = vierkant ? (fabsf(dx) <= r && fabsf(dy) <= r) : (dx * dx + dy * dy <= r * r);
          if (binnen && x >= 0 && x < 128 && y >= 0 && y < 64 && scherm.getPixel(x, y)) scherm.drawPixel(x, y, SSD1306_BLACK);
        }
    }
  }
  bool mondActief() { return mond && !(stijl > 0 && stijl < AANTAL_STIJLEN && STIJL_EIGEN_MOND[stijl]); }   // 2.4: stijlen met eigen mondje
  void tekenMond(uint32_t nu) {
    int m = stijlIndex(uitdrukking);
    if (uitdrukking == "praten") m = ((nu / 130) % 3 == 0) ? stijlIndex("rust") : MOND_PRAAT;   // mondje gaat open en dicht
    const uint8_t *b = MOND[m];
    int x0 = 64 - MOND_B / 2 + (int)lroundf(kijkX * .5f), y0 = 63 - MOND_H;
    for (int y = 0; y < MOND_H; y++)
      for (int x = 0; x < MOND_B; x++)
        if (pgm_read_byte(&b[y * (MOND_B / 8) + x / 8]) & (0x80 >> (x & 7))) scherm.drawPixel(x0 + x, y0 + y, SSD1306_WHITE);
  }
  static int stijlIndex(const String &e) {
    String n = e;
    if (n == "rust" || n == "praten") n = "rustig";
    else if (n == "luisteren") n = "nieuwsgierig";
    else if (n == "denken") n = "geconcentreerd";
    else if (n == "slapen") n = "slapend";
    else if (n == "offline") n = "slaperig";
    // (boos/verdrietig uit SAM Studio zijn in ogen_stijlen.h al rechtgezet)
    for (int i = 0; i < AANTAL_STIJL_UITDR; i++) if (n == STIJL_UITDR[i]) return i;
    return 0;
  }
  void tekenStijl(float blink, uint32_t nu) {
    // het nieuwe beeld pas tonen als de ogen dicht zijn (of meteen als er niet geknipperd wordt)
    int doel = stijlIndex(uitdrukking);
    if (doel != beeldIndex && (blink > .7f || knipStart == 0)) beeldIndex = doel;
    const uint8_t *b = STIJL_BEELD[stijl][beeldIndex];
    float f = fmaxf(.06f, 1 - blink);
    bool mondAan = mondActief();
    float sc = grootte * (uitdrukking == "praten" ? 1.0f + 0.05f * sinf(nu * 0.025f) : 1.0f) * (mondAan ? .8f : 1.0f);
    int dx = (int)lroundf(kijkX), dy = (int)lroundf(kijkY + adem) - (mondAan ? 7 : 0);
    scherm.clearDisplay();
    float dik = klapDik(nu);
    for (int y = 0; y < 64; y++) {
      float sy = 32 + (y - 32 - dy) / (sc * f);
      int iy = (int)floorf(sy);
      if (iy < 0 || iy > 63) continue;
      for (int x = 0; x < 128; x++) {
        int ix = (int)floorf(64 + (x - 64 - dx) / sc);
        if (ix < 0 || ix > 127) continue;
        if (pgm_read_byte(&b[(iy >> 3) * 128 + ix]) & (1 << (iy & 7))) scherm.drawPixel(x, y, SSD1306_WHITE);
      }
    }
    if (glans && blink < .5f) tekenGlans();
    if (dik > 0) tekenDikOog(nu, (klapKant < 0 ? 37 : 91) + dx, 32 + dy);   // 2.2c: opgezwollen oog, ook bij de getekende stijlen
    if (mondAan) tekenMond(nu);
    tekenVersiering(nu);
    if (zzz) {
      int fz = (nu / 600) % 3;
      scherm.setTextSize(1); scherm.setTextColor(SSD1306_WHITE);
      scherm.setCursor(108, 10 - fz * 3); scherm.print("z");
      if (fz > 0) { scherm.setCursor(116, 4 - fz); scherm.print("z"); }
    }
    tekenEffectOver(nu);
    tekenKlap(nu);
  }
  Gezicht van = vormVan("rust"), naar = vormVan("rust");
  uint32_t morphStart = 0, knipStart = 0;

  Gezicht huidige() {
    float t = (millis() - morphStart) / 220.0f;
    if (t >= 1) return naar;
    t = t * t * (3 - 2 * t);                 // zacht in en uit
    return Gezicht{mengOog(van.a, naar.a, t), mengOog(van.b, naar.b, t)};
  }
  void tekenOog(const OogVorm &s, float ox, float oy, float sc, float blink) {
    float f = fmaxf(.06f, 1 - blink);          // knipperen: verticaal samendrukken
    float oyy = oy + s.y * sc;
    int x0 = (int)floorf(ox - (s.w / 2 + 2) * sc), x1 = (int)ceilf(ox + (s.w / 2 + 2) * sc);
    int y0 = (int)floorf(oyy - (s.h / 2 + 2) * sc * f), y1 = (int)ceilf(oyy + (s.h / 2 + 2) * sc * f);
    if (s.heart > .8f) { y0 = (int)floorf(oyy - s.w * sc); y1 = (int)ceilf(oyy + s.w * sc); }
    for (int py = max(0, y0); py <= min(63, y1); py++)
      for (int px = max(0, x0); px <= min(127, x1); px++) {
        float lx = (px + .5f - ox) / sc, ly = (py + .5f - oyy) / (sc * f);
        if (inOog(s, lx, ly)) scherm.drawPixel(px, py, SSD1306_WHITE);
      }
  }
};
