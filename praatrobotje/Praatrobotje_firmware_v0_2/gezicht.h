// Praatrobotje - gezicht. De ogen-motor van SAM (ogen.h, firmware v1.1): dezelfde vormen per uitdrukking,
// vloeiend mengen in 220 ms, knipperen, kijkrichting. Nieuw voor het ronde kleurenscherm:
//   - tekent in kleur op een doek van 360x360, met zachte randen (vier hoekpunten per pixel)
//   - thema's: "poppetje" (kleuren van de goedgekeurde gezichtjes_v1) en "robot" (zwart met lichtblauw)
//   - mondje met eigen vorm per uitdrukking, praatmond die meebeweegt (praatNiveau van buiten, of vanzelf)
//   - glans: wit lichtpuntje in elk oog
//   - stijl 0 = dit vloeiende SAM-gezicht; stijl 1..12 = de getekende stijlen van SAM (Studio + anime),
//     zoals op SAM: een nieuw beeld verschijnt achter een knipper
#pragma once
#include "scherm.h"
#include "ogen_rond.h"   // de 12 getekende oogstijlen van SAM (gereedschap/maak_ogen_rond.py)
#include "gezichtjes_nieuw.h"   // 19-12: 4 nieuwe stijlen met mondje + 21 symboolschermen (gereedschap/maak_gezichtjes_nieuw.py)
static const int AANTAL_EXTRA_STIJLEN = 4;   // 19-12: KAIROS-oog, Knight Rider, twee grote ogen; 20-12: vuuroog (getekend, hele scherm)
static const char *EXTRA_STIJL_NAAM[] = {"KAIROS", "Knight Rider", "Grote ogen", "Vuuroog"};
static const int EERSTE_EXTRA = AANTAL_BEELDSTIJLEN + AANTAL_NIEUWE_STIJLEN + 1;   // stijlnummer van KAIROS
static const int AANTAL_STIJLEN = AANTAL_BEELDSTIJLEN + AANTAL_NIEUWE_STIJLEN + AANTAL_EXTRA_STIJLEN;   // zonder stijl 0 (SAM)

// ---------------------------------------------------------------- vormen (ongewijzigd uit SAM)
struct OogVorm { float w, h, r, y, slope, lid, smile, heart; };
struct Gezicht { OogVorm a, b; };   // a = links (van voren gezien), b = rechts

static const OogVorm BASIS = {34, 27, 9, 0, 0, 0, 0, 0};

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
  return Gezicht{a, b};
}

static OogVorm mengOog(const OogVorm &p, const OogVorm &q, float t) {
  auto m = [t](float x, float y) { return x + (y - x) * t; };
  return OogVorm{m(p.w, q.w), m(p.h, q.h), m(p.r, q.r), m(p.y, q.y), m(p.slope, q.slope), m(p.lid, q.lid), m(p.smile, q.smile), m(p.heart, q.heart)};
}

static bool inOog(const OogVorm &s, float lx, float ly) {
  if (s.heart > .8f) {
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
  if (qx > 0 && qy > 0 && qx * qx + qy * qy > r * r) return false;
  if (s.smile > .01f) {
    float cy = s.h * (1.15f - .62f * s.smile), rx = s.w * .68f, ry = s.h * .47f;
    float ex = lx / rx, ey = (ly - cy) / ry;
    if (ex * ex + ey * ey <= 1) return false;
  }
  if (s.lid > .01f) {
    float yl = -s.h / 2 + s.h * s.lid + s.slope * lx;
    if (ly < yl) return false;
  }
  return true;
}

// ---------------------------------------------------------------- kleuren
constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
static inline uint16_t meng(uint16_t a, uint16_t b, int t) {     // t = 0..256
  int ar = a >> 11, ag = (a >> 5) & 63, ab = a & 31, br = b >> 11, bg = (b >> 5) & 63, bb = b & 31;
  return ((ar + (((br - ar) * t) >> 8)) << 11) | ((ag + (((bg - ag) * t) >> 8)) << 5) | (ab + (((bb - ab) * t) >> 8));
}

struct Thema { const char *naam; uint16_t binnen, buiten, oog, hart, mond, tong, wang, glans; bool wangen; };
static const Thema THEMAS[] = {
  // poppetje: kleuren van gezichtjes_v1 (goedgekeurd 14-12): huid #ffe9dc -> #f6cdb8, ogen #2b2340, mond #5a2a3a, tong #ff8fa3
  {"poppetje", rgb(0xff, 0xe9, 0xdc), rgb(0xf6, 0xcd, 0xb8), rgb(0x2b, 0x23, 0x40), rgb(0xe8, 0x4a, 0x6a),
   rgb(0x5a, 0x2a, 0x3a), rgb(0xff, 0x8f, 0xa3), rgb(0xff, 0x9e, 0xa8), rgb(0xff, 0xff, 0xff), true},
  // robot: zwart vizier met lichtblauwe ogen (zoals de voorbeeldbotjes)
  {"robot", rgb(0x12, 0x16, 0x24), rgb(0x02, 0x03, 0x06), rgb(0x6f, 0xf3, 0xff), rgb(0xff, 0x6f, 0xa8),
   rgb(0x6f, 0xf3, 0xff), rgb(0x2a, 0x8a, 0xa0), 0, rgb(0xff, 0xff, 0xff), false},
};
static const int AANTAL_THEMAS = sizeof(THEMAS) / sizeof(THEMAS[0]);

// ---------------------------------------------------------------- de motor
class Ogen {
 public:
  explicit Ogen(RondScherm &s) : scherm(s) {}
  String uitdrukking = "rust";
  float kijkX = 0, kijkY = 0;      // in oog-eenheden (zoals SAM), + = rechts / omlaag
  float grootte = 1.0f;
  bool zzz = false, mond = true, glans = true;
  int thema = 0;
  int stijl = 0;                   // 0 = SAM (vloeiend), 1..AANTAL_BEELDSTIJLEN = getekende stijl
  float praatNiveau = -1;          // 0..1 van buiten (geluid), < 0 = mond beweegt vanzelf
  bool ademen = true;              // v0.2: ogen gaan heel licht op en neer (StackChan 'breath', via SAM 2.1)
  String versiering = "";          // v0.2: plaatje over de ogen: hart, ader, zweet, duizelig, blos, denken, wereld
  uint32_t versieringTot = 0;
  void zetVersiering(const String &v, uint32_t ms) { versiering = v; versieringTot = ms ? millis() + ms : 0; }

  void zet(const String &e) {
    if (e == uitdrukking) return;
    van = huidige(); naar = vormVan(e); morphStart = millis(); uitdrukking = e;
    if (stijl > 0) knipper();        // bij de getekende stijlen wisselt het beeld achter een knipper
  }
  void zetStijl(int s) { s = constrain(s, 0, AANTAL_STIJLEN); if (s != stijl) { stijl = s; knipper(); } }
  static const char *stijlNaam(int s) { return s == 0 ? "SAM" : s <= AANTAL_BEELDSTIJLEN ? BEELDSTIJL_NAAM[s - 1] : s < EERSTE_EXTRA ? NIEUWE_STIJL_NAAM[s - 1 - AANTAL_BEELDSTIJLEN] : EXTRA_STIJL_NAAM[s - EERSTE_EXTRA]; }
  // 19-12: symboolscherm (hart, laden, praten, luisteren ...) in plaats van het gezicht; ms = 0: blijft staan
  int symbool = -1;
  uint32_t symboolTot = 0, symboolStart = 0;
  static int symboolNr(const String &n) { for (int i = 0; i < AANTAL_SYMBOLEN; i++) if (n == SYMBOOL_NAAM[i]) return i; return -1; }
  void zetSymbool(int i, uint32_t ms) { symbool = i; symboolStart = millis(); symboolTot = (i >= 0 && ms) ? millis() + ms : 0; }
  void knipper() { if (knipStart == 0) knipStart = millis(); }
  void zetThema(int t) { t = constrain(t, 0, AANTAL_THEMAS - 1); if (t != thema) { thema = t; achtergrondThema = -1; } }

  void teken() {
    if (!scherm.ok) return;
    uint32_t nu = millis();
    float blink = 0;
    if (knipStart) {
      uint32_t t = nu - knipStart;
      if (t < 60) blink = t / 60.0f; else if (t < 150) blink = 1 - (t - 60) / 90.0f; else knipStart = 0;
    }
    if (versieringTot && nu >= versieringTot) { versiering = ""; versieringTot = 0; }
    adem = ademen && !zzz ? 0.9f * sinf(nu * (2 * PI / 4200.0f)) : 0;
    maakAchtergrond();
    Doek &d = *scherm.doek;
    memcpy(d.buf, achtergrond, SCHERM_B * SCHERM_H * 2);
    const Thema &th = THEMAS[thema];
    if (symboolTot && nu >= symboolTot) { symbool = -1; symboolTot = 0; }
    if (symbool >= 0) { tekenSymbool(nu); return; }
    if (stijl >= EERSTE_EXTRA) {
      int x = stijl - EERSTE_EXTRA;
      if (x == 0) tekenKairos(blink, nu); else if (x == 1) tekenKitt(nu); else if (x == 3) tekenVuur(blink, nu); else { tekenGroot(blink, nu, th); tekenZzz(nu, th); }
      return;
    }
    if (stijl > 0) { tekenStijl(blink, nu, th); tekenVersiering(nu, th); tekenZzz(nu, th); return; }
    Gezicht g = huidige();
    float puls = uitdrukking == "praten" ? 1.0f + 0.05f * sinf(nu * 0.025f) : 1.0f;
    float sc = SCHAAL * grootte * puls;
    float cx = 180 + kijkX * SCHAAL, cy = OOG_Y + (kijkY + adem) * SCHAAL;
    tekenOog(g.a, cx - 26 * sc, cy, sc, blink, g.a.heart > .8f ? th.hart : th.oog);
    tekenOog(g.b, cx + 26 * sc, cy, sc, blink, g.b.heart > .8f ? th.hart : th.oog);
    if (glans && blink < .5f) { glansOp(g.a, cx - 26 * sc, cy, sc, th.glans); glansOp(g.b, cx + 26 * sc, cy, sc, th.glans); }
    if (mond) tekenMond(nu, th);
    tekenVersiering(nu, th);
    tekenZzz(nu, th);
  }

 private:
  RondScherm &scherm;
  float adem = 0;

  // v0.2: plaatjes over de ogen, overgenomen van SAM 2.1/2.2 (idee StackChan-decorators) en vergroot naar het ronde scherm.
  // Coordinaten in SAM-eenheden (128x64), omgerekend met SCHAAL rond het midden van de ogen.
  int PX(float x) const { return (int)lroundf(180 + (x - 64) * SCHAAL); }
  int PY(float y) const { return (int)lroundf(OOG_Y + (y - 32) * SCHAAL); }
  void tekenVersiering(uint32_t nu, const Thema &th) {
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
    Doek &d = *scherm.doek;
    const float S = SCHAAL;
    const uint16_t ROOD = 0xE8E4, BLAUW = 0x5D7F, GEEL = 0xFEA0, WIT = 0xFFFF, ROZE = 0xFB56;
    if (v == "hart") {                                   // klopt: groter en kleiner, rechtsboven
      float k = 1.0f + 0.18f * sinf(nu * 0.012f);
      int x = PX(108), y = PY(10), rr = (int)lroundf(3 * k * S);
      d.fillCircle(x - rr, y, rr, th.hart); d.fillCircle(x + rr, y, rr, th.hart);
      d.fillTriangle(x - 2 * rr - 2, y + 3, x + 2 * rr + 2, y + 3, x, y + (int)lroundf(4.5f * k * S) + rr, th.hart);
    } else if (v == "ader") {                            // boze ader: vier dikke boogjes, rechtsboven, klopt
      int x = PX(108), y = PY(10), dd = (int)(((nu / 250) % 2) * S);
      for (int i = 0; i < 4; i++) {
        int sx = (i & 1) ? 1 : -1, sy = (i & 2) ? 1 : -1;
        for (int w = -2; w <= 2; w++) {
          d.drawLine(x + sx * (int)(2 * S) + w, y + sy * (int)(6 * S + dd), x + sx * (int)(2 * S) + w, y + sy * (int)(2 * S), ROOD);
          d.drawLine(x + sx * (int)(2 * S), y + sy * (int)(2 * S) + w, x + sx * (int)(6 * S + dd), y + sy * (int)(2 * S) + w, ROOD);
        }
      }
    } else if (v == "zweet") {                           // druppel die langs de linkerkant zakt
      int y = PY(4 + (int)((nu / 60) % 16)), x = PX(18);
      d.fillCircle(x, y + (int)(4 * S), (int)(3 * S), BLAUW);
      d.fillTriangle(x - (int)(3 * S), y + (int)(3 * S), x + (int)(3 * S), y + (int)(3 * S), x, y - (int)(3 * S), BLAUW);
    } else if (v == "duizelig") {                        // draaiende sterretjes boven de ogen
      for (int i = 0; i < 3; i++) {
        float h = nu * 0.004f + i * 2.094f;
        int x = PX(64 + 30 * cosf(h)), y = PY(6 + 4 * sinf(h)), k = (int)(2.5f * S);
        for (int w = -1; w <= 1; w++) { d.drawFastHLine(x - k, y + w, 2 * k + 1, GEEL); d.drawFastVLine(x + w, y - k, 2 * k + 1, GEEL); }
      }
    } else if (v == "denken") {                          // denkwolkje rechtsboven, drie puntjes lichten om de beurt op
      int x = PX(106), y = PY(9), a = (nu / 300) % 4;
      d.fillRoundRect(x - (int)(13 * S), y - (int)(6 * S), (int)(27 * S), (int)(12 * S), (int)(6 * S), WIT);
      d.fillCircle(x - (int)(14 * S), y + (int)(9 * S), (int)(1.5f * S), WIT);
      d.fillCircle(x - (int)(17 * S), y + (int)(12 * S), (int)(S), WIT);
      for (int i = 0; i < 3; i++) {
        int px = x + (int)((i - 1) * 6 * S);
        if (i < a) d.fillCircle(px, y, (int)(2 * S), th.binnen); else d.drawCircle(px, y, (int)(2 * S), th.binnen);
      }
    } else if (v == "wereld") {                          // draaiende wereldbol rechtsboven (iets opzoeken op internet)
      int x = PX(108), y = PY(11), rr = (int)(9 * S);
      d.fillCircle(x, y, rr, BLAUW); d.drawCircle(x, y, rr, WIT);
      d.drawFastHLine(x - rr, y, 2 * rr, WIT);
      float f = fmodf(nu * 0.002f, 1.0f);
      int b = (int)lroundf(rr * fabsf(cosf(f * PI)));
      for (int i = 0; i < 80; i++) { float h = i * (2 * PI / 80); d.drawPixel(x + (int)lroundf(b * cosf(h)), y + (int)lroundf(rr * sinf(h)), WIT); }
    } else if (v == "blos") {                            // streepjes op de wangen
      int y = PY(46 + kijkY * .3f);
      for (int z = 0; z < 2; z++) {
        int x = PX((z ? 92 : 22) + kijkX * .5f);
        for (int i = 0; i < 3; i++)
          for (int w = -1; w <= 1; w++) d.drawLine(x + (int)(i * 4 * S) + w, y + (int)(3 * S), x + (int)((i * 4 + 3) * S) + w, y, ROZE);
      }
    }
  }
  static constexpr float SCHAAL = 2.6f;   // SAM-eenheden (scherm 128x64) naar pixels op 360x360
  static constexpr float OOG_Y = 158, MOND_Y = 252;
  uint16_t *achtergrond = nullptr;
  int achtergrondThema = -1;
  Gezicht van = vormVan("rust"), naar = vormVan("rust");
  uint32_t morphStart = 0, knipStart = 0;
  int beeldIndex = 0;              // welk getekend beeld nu getoond wordt

  void tekenZzz(uint32_t nu, const Thema &th) {
    if (!zzz) return;
    Doek &d = *scherm.doek;
    int f = (nu / 600) % 3;
    d.setTextColor(th.oog); d.setTextSize(3);
    d.setCursor(250, 90 - f * 6); d.print("z");
    if (f > 0) { d.setTextSize(2); d.setCursor(276, 66 - f * 3); d.print("z"); }
  }

  // ---- getekende stijlen (zoals SAM: stijlIndex, tekenStijl, tekenMond met beeldjes)
  static int stijlIndex(const String &e) {
    String n = e;
    if (n == "rust" || n == "praten") n = "rustig";
    else if (n == "luisteren") n = "nieuwsgierig";
    else if (n == "denken") n = "geconcentreerd";
    else if (n == "slapen") n = "slapend";
    else if (n == "offline") n = "slaperig";
    for (int i = 0; i < AANTAL_STIJL_UITDR; i++) if (n == STIJL_UITDR[i]) return i;
    return 0;
  }
  static void pakRij(const uint8_t *p, uint8_t *uit, int n) {     // runs: (dekking << 6) | (lengte - 1)
    int x = 0;
    while (x < n) { uint8_t v = *p++; int k = (v & 63) + 1; uint8_t a = v >> 6; while (k-- && x < n) uit[x++] = a; }
  }
  // beeld (b x h, runs) met midden op (cx, cy), verticaal samengedrukt met f (knipperen), vergroot met sc
  void plak(const uint8_t *data, const uint16_t *rijen, int b, int h, float cx, float cy, float sc, float f, uint16_t kleur) {
    Doek &d = *scherm.doek;
    static uint8_t lijn[OOG_BEELD_B];
    int y0 = max(0, (int)(cy - h / 2 * sc * f) - 1), y1 = min(SCHERM_H - 1, (int)(cy + h / 2 * sc * f) + 1);
    int x0 = max(0, (int)(cx - b / 2 * sc) - 1), x1 = min(SCHERM_B - 1, (int)(cx + b / 2 * sc) + 1);
    int vorige = -1;
    for (int y = y0; y <= y1; y++) {
      int sy = (int)floorf(h / 2.0f + (y + .5f - cy) / (sc * f));
      if (sy < 0 || sy >= h) continue;
      if (sy != vorige) { pakRij(data + rijen[sy], lijn, b); vorige = sy; }
      uint16_t *rij = d.buf + y * SCHERM_B;
      for (int x = x0; x <= x1; x++) {
        int sx = (int)floorf(b / 2.0f + (x + .5f - cx) / sc);
        if (sx < 0 || sx >= b) continue;
        uint8_t a = lijn[sx];
        if (a == 3) rij[x] = kleur; else if (a) rij[x] = meng(rij[x], kleur, a * 85);
      }
    }
  }
  void tekenStijl(float blink, uint32_t nu, const Thema &th) {
    int doel = stijlIndex(uitdrukking);
    if (doel != beeldIndex && (blink > .7f || knipStart == 0)) beeldIndex = doel;   // pas wisselen als de ogen dicht zijn
    int s = stijl - 1;
    float f = fmaxf(.06f, 1 - blink);
    if (s >= AANTAL_BEELDSTIJLEN) {                       // 19-12: nieuwe stijl: heel gezicht met mondje, kleur per uitdrukking
      int n = s - AANTAL_BEELDSTIJLEN, b = beeldIndex;
      if (uitdrukking == "praten" && mond) {
        bool open = praatNiveau >= 0 ? praatNiveau > .3f : (nu / 130) % 3 != 0;
        if (open) b = NIEUW_PRAAT;
      }
      plak(NIEUW_RLE + NIEUW_BEGIN[n][b], NIEUW_RIJ[n * (AANTAL_STIJL_UITDR + 1) + b], OOG_BEELD_B, OOG_BEELD_H,
           180 + kijkX * SCHAAL, OOG_Y + (kijkY + adem) * SCHAAL, grootte, f, NIEUW_KLEUR[beeldIndex]);
      return;
    }
    float sc = grootte * (uitdrukking == "praten" ? 1.0f + 0.05f * sinf(nu * 0.025f) : 1.0f);
    plak(OOG_RLE + OOG_BEGIN[s][beeldIndex], OOG_RIJ[s * AANTAL_STIJL_UITDR + beeldIndex], OOG_BEELD_B, OOG_BEELD_H,
         180 + kijkX * SCHAAL, OOG_Y + (kijkY + adem) * SCHAAL, sc, f, th.oog);
    if (mond && !BEELDSTIJL_EIGEN_MOND[s]) {               // kaomoji heeft een eigen mondje
      int m = stijlIndex(uitdrukking);
      if (uitdrukking == "praten") {
        bool open = praatNiveau >= 0 ? praatNiveau > .3f : (nu / 130) % 3 != 0;   // mondje gaat open en dicht
        m = open ? MOND_PRAAT : stijlIndex("rust");
      }
      plak(MOND_RLE + MOND_BEGIN[m], MOND_RIJ[m], MOND_BEELD_B, MOND_BEELD_H, 180 + kijkX * SCHAAL * .6f, MOND_Y + kijkY * SCHAAL * .6f, 1.2f, 1.0f, th.mond);
    }
  }

  // 19-12: symboolscherm, 8 beeldjes per seconde, met lichtring langs de rand bij laden / praten / luisteren
  void tekenSymbool(uint32_t nu) {
    int i = symbool, a = SYMBOOL_AANTAL[i];
    int fr = SYMBOOL_EERSTE[i] + (int)(((nu - symboolStart) / 125) % a);
    uint16_t k = SYMBOOL_KLEUR[i];
    plak(NIEUW_RLE + SYMBOOL_BEGIN[fr], SYMBOOL_RIJ[fr], OOG_BEELD_B, OOG_BEELD_H, 180, 175, 1.0f, 1.0f, k);
    int r = SYMBOOL_RAND[i];
    if (r == 1) ring(-90 + ((nu - symboolStart) / 125 % 18) * 20.0f, 108, k);
    else if (r == 2) ring(-90, 108 + 252 * (praatNiveau >= 0 ? constrain(praatNiveau, 0.0f, 1.0f) : .5f + .4f * sinf(nu * .006f)), k);
    else if (r == 3) ring(-90, 360, k);
  }
  void ring(float start, float graden, uint16_t k) {      // boog langs de rand, 7 px dik
    uint16_t *buf = scherm.doek->buf;
    for (float g = 0; g < graden; g += .25f) {
      float h = (start + g) * PI / 180, c = cosf(h), sn = sinf(h);
      for (float rr = 164; rr <= 171; rr += .7f) {
        int x = (int)(180 + rr * c), y = (int)(180 + rr * sn);
        if (x >= 0 && x < SCHERM_B && y >= 0 && y < SCHERM_H) buf[y * SCHERM_B + x] = k;
      }
    }
  }

  // ---- 19-12: drie getekende stijlen voor het hele ronde scherm ----
  uint16_t *kairosGloed = nullptr;
  uint32_t kairosSleutel = 0xFFFFFFFF;
  float nx() const { return constrain(kijkX / 14.0f, -1.0f, 1.0f); }   // kijkrichting -1..1 (kijkX tot 14, kijkY tot 7 eenheden)
  float ny() const { return constrain(kijkY / 7.0f, -1.0f, 1.0f); }
  float praatWaarde(uint32_t nu) const { return praatNiveau >= 0 ? constrain(praatNiveau, 0.0f, 1.0f) : .5f + .45f * sinf(nu * .021f) * sinf(nu * .0067f); }
  void vul(uint16_t k) { uint16_t *b = scherm.doek->buf; for (int i = 0; i < SCHERM_B * SCHERM_H; i++) b[i] = k; }
  // gevulde ellips met zachte zijkanten; dekking 0..256
  void schijf(float cx, float cy, float rx, float ry, uint16_t k, int dekking = 256) {
    if (rx < .5f || ry < .5f) return;
    uint16_t *buf = scherm.doek->buf;
    int y0 = max(0, (int)(cy - ry - 1)), y1 = min(SCHERM_H - 1, (int)(cy + ry + 1));
    for (int y = y0; y <= y1; y++) {
      float dy = (y + .5f - cy) / ry;
      if (fabsf(dy) >= 1) continue;
      float hw = rx * sqrtf(1 - dy * dy), xa = cx - hw, xb = cx + hw;
      int x0 = max(0, (int)floorf(xa)), x1 = min(SCHERM_B - 1, (int)ceilf(xb));
      uint16_t *rij = buf + y * SCHERM_B;
      for (int x = x0; x <= x1; x++) {
        float c = fminf(fminf(x + 1 - xa, xb - x), 1.0f);
        if (c <= 0) continue;
        int a = (int)(c * dekking);
        rij[x] = a >= 256 ? k : meng(rij[x], k, a);
      }
    }
  }
  // boog langs een cirkel (graden, 0 = rechts, met de klok mee); streep = om de zoveel graden een gat
  void boogLijn(float cx, float cy, float r, float dikte, uint16_t k, float van, float graden, float streep = 0, int dekking = 256) {
    uint16_t *buf = scherm.doek->buf;
    float stap = 40.0f / r;
    for (float g = 0; g < graden; g += stap) {
      if (streep > 0 && ((int)(g / streep) & 1)) continue;
      float h = (van + g) * PI / 180, c = cosf(h), sn = sinf(h);
      for (float rr = r - dikte / 2; rr <= r + dikte / 2; rr += .7f) {
        int x = (int)(cx + rr * c), y = (int)(cy + rr * sn);
        if (x < 0 || x >= SCHERM_B || y < 0 || y >= SCHERM_H) continue;
        uint16_t &p = buf[y * SCHERM_B + x];
        p = dekking >= 256 ? k : meng(p, k, dekking);
      }
    }
  }
  void straal(float cx, float cy, float hoek, float r0, float r1, float dikte, uint16_t k, int dekking = 256) {
    float h = hoek * PI / 180, c = cosf(h), sn = sinf(h);
    uint16_t *buf = scherm.doek->buf;
    for (float r = r0; r <= r1; r += .7f)
      for (float d = -dikte / 2; d <= dikte / 2; d += .7f) {
        int x = (int)(cx + r * c - d * sn), y = (int)(cy + r * sn + d * c);
        if (x < 0 || x >= SCHERM_B || y < 0 || y >= SCHERM_H) continue;
        uint16_t &p = buf[y * SCHERM_B + x];
        p = dekking >= 256 ? k : meng(p, k, dekking);
      }
  }

  // KAIROS-oog (zoals in het KAIROS-dashboard): gloed, draaiende ringen met streepjes, donkere lens, lamellen, pupil
  void tekenKairos(float blink, uint32_t nu) {
    String e = uitdrukking;
    bool boos = e == "boos", lief = e == "liefdevol", slaap = zzz || e == "slapen" || e == "slapend";
    uint16_t blauw = boos ? rgb(0xff, 0x50, 0x46) : lief ? rgb(0xff, 0x6a, 0xa8) : rgb(0x50, 0xa8, 0xde);
    uint16_t licht = boos ? rgb(0xff, 0xb4, 0xa8) : lief ? rgb(0xff, 0xc8, 0xe0) : rgb(0xbf, 0xe8, 0xff);
    float cx = 180 + nx() * 14, cy = 180 + ny() * 10 + adem * 3;
    int fel = slaap ? 90 : 256;
    uint32_t sleutel = ((uint32_t)blauw << 1) | (slaap ? 1 : 0);                                // gloed: een keer uitrekenen per kleur
    if (!kairosGloed) kairosGloed = (uint16_t *)heap_caps_malloc(SCHERM_B * SCHERM_H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (kairosGloed && kairosSleutel != sleutel) {
      vul(0);
      for (int r = 175; r > 50; r -= 5) schijf(180, 180, r, r, blauw, slaap ? 3 : 6);
      memcpy(kairosGloed, scherm.doek->buf, SCHERM_B * SCHERM_H * 2);
      kairosSleutel = sleutel;
    }
    if (kairosGloed) memcpy(scherm.doek->buf, kairosGloed, SCHERM_B * SCHERM_H * 2); else vul(0);
    float snel = e == "luisteren" ? 3.0f : (e == "denken" || e == "geconcentreerd") ? 2.2f : boos ? 2.5f : 1.0f;
    float t = nu / 1000.0f * snel;
    boogLijn(cx, cy, 160, 1.6f, blauw, 0, 360, 0, fel * 3 / 4);                               // buitenring
    for (int i = 0; i < 72; i++) straal(cx, cy, i * 5 + t * 6, i % 6 ? 151 : 145, 156, i % 6 ? 1.2f : 2.2f, blauw, fel * 3 / 4);
    boogLijn(cx, cy, 128, 2.2f, blauw, -t * 15, 360, 7, fel * 7 / 8);                          // middelste ring, gestreept
    boogLijn(cx, cy, 98, 3.4f, licht, t * 28, 250, 0, fel);                                    // binnenste boog
    boogLijn(cx, cy, 98, 3.4f, blauw, t * 28 + 250, 110, 0, fel / 3);
    float puls = e == "praten" ? 1 + .1f * praatWaarde(nu) : 1;
    float lens = 60 * puls, f = fmaxf(.08f, 1 - blink);
    schijf(cx, cy, lens + 4, (lens + 4) * f, blauw, fel);                                      // lensrand
    schijf(cx, cy, lens, lens * f, rgb(0x02, 0x05, 0x0a));
    schijf(cx, cy, lens * .72f, lens * .72f * f, rgb(0x0b, 0x1a, 0x26));
    if (f > .5f) {
      for (int i = 0; i < 6; i++) straal(cx, cy, i * 60 + t * 22, 14, lens * .88f, 1.6f, blauw, fel / 3);   // lamellen
      float p = (e == "verrast" ? 14 : e == "luisteren" ? 12 : 9) * puls;
      schijf(cx, cy, p + 3, p + 3, blauw, fel / 2);
      schijf(cx, cy, p, p, licht, fel);                                                         // pupil
    }
  }

  // Knight Rider: rode scanner die heen en weer loopt; tijdens praten de drie stemkolommen
  void tekenKitt(uint32_t nu) {
    vul(0);
    String e = uitdrukking;
    Doek &d = *scherm.doek;
    uint16_t rood = rgb(255, 24, 12), donker = rgb(46, 4, 2);
    if (e == "praten") {
      float n = praatWaarde(nu);
      const int kx[3] = {112, 180, 248};
      const float kh[3] = {.65f, 1.0f, .65f};
      for (int k = 0; k < 3; k++) {
        int aan = (int)(n * kh[k] * 7 + .5f);
        for (int s = -7; s <= 7; s++) {
          int y = 180 + s * 15;
          d.fillRect(kx[k] - 22, y - 5, 44, 10, abs(s) <= aan ? rood : donker);
        }
      }
      return;
    }
    bool slaap = zzz || e == "slapen" || e == "slapend";
    float per = (e == "luisteren" || e == "denken" || e == "geconcentreerd") ? 900 : e == "boos" ? 650 : slaap ? 4000 : 1500;
    float p = fmodf(nu / per, 2.0f), pos = (p < 1 ? p : 2 - p) * 7;
    int y = 180 + (int)(ny() * 12 + adem * 3);
    d.fillRoundRect(22, y - 26, 316, 52, 10, rgb(14, 14, 16));
    for (int i = 0; i < 8; i++) {
      float af = fabsf(pos - i), h = expf(-af * af * .9f) + .55f * expf(-af * 1.1f);
      if (slaap) h *= .35f;
      uint16_t k = meng(donker, rood, (int)(constrain(h, 0.0f, 1.0f) * 256));
      d.fillRoundRect(30 + i * 38, y - 18, 34, 36, 4, k);
    }
  }

  // 20-12: vuuroog: amandelvormig oog van vuur met een smalle, rechtopstaande pupil en flakkerende vlammen
  uint16_t *vuurBeeld = nullptr;
  uint32_t vuurSleutel = 0xFFFFFFFF;
  uint8_t vuurRand[72];                                   // afstand midden-lensrand per 5 graden
  static uint16_t vuurKleur(float q, float s, int soort) {   // q 0 (midden) .. 1 (rand); soort 0 gewoon, 1 boos, 2 lief
    static const float st[5] = {0, .22f, .5f, .8f, 1.0f};
    static const uint8_t ck[5][3] = {{255, 246, 200}, {255, 214, 90}, {255, 130, 16}, {205, 36, 0}, {110, 10, 0}};
    int i = 0; while (i < 3 && q > st[i + 1]) i++;
    float t = constrain((q - st[i]) / (st[i + 1] - st[i]), 0.0f, 1.0f);
    float c[3];
    for (int k = 0; k < 3; k++) c[k] = (ck[i][k] + (ck[i + 1][k] - ck[i][k]) * t) * s;
    if (soort == 1) { c[1] *= .55f; c[2] *= .55f; }                     // boos: roder
    if (soort == 2) { c[2] = fminf(255, c[2] + c[0] * .55f); c[1] *= .8f; }   // lief: roze gloed
    return rgb((uint8_t)fminf(255, c[0]), (uint8_t)fminf(255, c[1]), (uint8_t)fminf(255, c[2]));
  }
  void tekenVuur(float blink, uint32_t nu) {
    const float LX = 150, LY = 80;
    String e = uitdrukking;
    bool boos = e == "boos", lief = e == "liefdevol", slaap = zzz || e == "slapen" || e == "slapend";
    int soort = boos ? 1 : lief ? 2 : 0;
    uint32_t sleutel = (uint32_t)soort;
    if (!vuurBeeld) vuurBeeld = (uint16_t *)heap_caps_malloc(SCHERM_B * SCHERM_H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (vuurBeeld && vuurSleutel != sleutel) {             // het oog zelf: een keer uitrekenen per kleur
      for (int y = 0; y < SCHERM_H; y++)
        for (int x = 0; x < SCHERM_B; x++) {
          float dx = x + .5f - 180, dy = y + .5f - 180, xp = dx / LX, yp = dy / LY, h = 1 - xp * xp;
          uint16_t k = 0;
          if (dx * dx + dy * dy < 179.0f * 179.0f) {
            if (h > 0 && fabsf(yp) < h) {
              float t = fabsf(yp) / h, q = fminf(1.0f, sqrtf(xp * xp * .8f + t * t * .9f));
              k = vuurKleur(q, .84f + .16f * sinf(atan2f(dy, dx) * 46 + q * 9), soort);
            } else {
              float d = h > 0 ? (fabsf(yp) - h) * LY : (fabsf(xp) - 1) * LX + fabsf(yp) * LY;
              float g = expf(-d / 22) * .75f;
              k = soort == 2 ? rgb(200 * g, 30 * g, 120 * g) : rgb(200 * g, (boos ? 10 : 28) * g, 0);
            }
          }
          vuurBeeld[y * SCHERM_B + x] = k;
        }
      for (int i = 0; i < 72; i++) {
        float c = cosf(i * 5 * PI / 180), sn = sinf(i * 5 * PI / 180);
        int r = 0;
        while (r < 175) { float xp = r * c / LX, yp = r * sn / LY; if (!(1 - xp * xp > 0 && fabsf(yp) < 1 - xp * xp)) break; r++; }
        vuurRand[i] = r;
      }
      vuurSleutel = sleutel;
    }
    if (vuurBeeld) memcpy(scherm.doek->buf, vuurBeeld, SCHERM_B * SCHERM_H * 2); else vul(0);
    float praat = e == "praten" ? praatWaarde(nu) : 0;
    float snel = boos ? 1.8f : (e == "luisteren" || e == "denken") ? 1.4f : slaap ? .4f : 1.0f;
    uint16_t vlam = soort == 2 ? rgb(255, 110, 190) : rgb(255, boos ? 70 : 120, 10), vlamRood = rgb(220, 30, 0);
    int fel = slaap ? 70 : 256;
    for (int i = 0; i < 72; i++) {                         // flakkerende vlammen langs de rand
      float fl = .5f + .5f * sinf(nu * .011f * snel + i * 2.3f) * sinf(nu * .0043f * snel + i * 1.7f);
      float r0 = vuurRand[i], L = (slaap ? 4 : 8) + 22 * fl + 18 * praat + (boos ? 8 : 0);
      straal(180, 180, i * 5, r0 - 2, r0 + L * .55f, 4.5f, vlam, fel * 128 / 256);
      straal(180, 180, i * 5, r0 + L * .45f, r0 + L, 3.0f, vlamRood, fel * 90 / 256);
    }
    float pw = boos ? 5 : (e == "verrast" || e == "luisteren") ? 12 : e == "nieuwsgierig" ? 9 : 7;
    pw *= 1 + .35f * praat;
    float px = 180 + nx() * 58, py = 180 + ny() * 20 + adem * 3;
    schijf(px, py, pw + 9, 70, soort == 2 ? rgb(255, 80, 170) : rgb(255, 90, 0), fel * 140 / 256);   // gloed rond de pupil
    schijf(px, py, pw, 62, rgb(6, 0, 0));                                                              // pupil
    float f = slaap ? .18f : fmaxf(.06f, 1 - blink);
    if (f < .98f) {                                        // knipperen: oogleden van boven en onder
      Doek &d = *scherm.doek;
      int bo = 180 - (int)(86 * f), on = 180 + (int)(86 * f);
      d.fillRect(0, 0, SCHERM_B, max(0, bo), 0);
      d.fillRect(0, on, SCHERM_B, SCHERM_H - on, 0);
    }
  }

  // twee grote ogen, bijna het hele scherm: wit oog, gekleurde iris, zwarte pupil, glans, oogleden per stemming
  void hartVorm(float cx, float cy, float r, uint16_t k) {
    schijf(cx - r * .5f, cy - r * .25f, r * .55f, r * .55f, k); schijf(cx + r * .5f, cy - r * .25f, r * .55f, r * .55f, k);
    scherm.doek->fillTriangle(cx - r * 1.02f, cy - r * .1f, cx + r * 1.02f, cy - r * .1f, cx, cy + r, k);
  }
  void tekenGroot(float blink, uint32_t nu, const Thema &th) {
    String e = uitdrukking;
    Doek &d = *scherm.doek;
    uint16_t lid = meng(th.binnen, th.buiten, 90), wit = rgb(250, 250, 250);
    float f = fmaxf(.05f, 1 - blink);
    float cx = 180 + nx() * 8, cy = 166 + ny() * 6 + adem * 3;
    for (int k = -1; k <= 1; k += 2) {
      float ox = cx + k * 80, rx = 72, ry = 96;
      if (e == "blij" || e == "verlegen" || (e == "knipoog" && k > 0)) { boogLijn(ox, cy + 44, 62, 18, th.oog, 205, 130); continue; }
      if (e == "slapen" || e == "slapend" || zzz) { boogLijn(ox, cy - 40, 62, 14, th.oog, 25, 130); continue; }
      if (e == "liefdevol") { hartVorm(ox, cy, 70, th.hart); continue; }
      if (e == "verrast") { rx *= 1.06f; ry *= 1.06f; }
      schijf(ox, cy, rx, ry * f, wit);
      if (f > .35f) {
        float ir = e == "verrast" ? 34 : 40, pr = e == "verrast" ? 13 : e == "luisteren" ? 24 : 20;
        float ix = ox + nx() * (rx - ir - 6), iy = cy + ny() * (ry - ir - 10) * f;   // iris blijft binnen het wit
        schijf(ix, iy, ir, ir * f, th.oog);
        schijf(ix, iy, pr, pr * f, rgb(8, 10, 14));
        schijf(ix - 13, iy - 15 * f, 9, 9 * f, wit);
        schijf(ix + 12, iy + 12 * f, 4, 4 * f, wit);
      }
      float top = cy - ry - 4;                                                    // oogleden in de achtergrondkleur
      if (e == "boos") d.fillTriangle(ox - rx - 4, top, ox + rx + 4, top, k < 0 ? ox + rx + 4 : ox - rx - 4, cy - ry * .15f, lid);
      else if (e == "verdrietig" || e == "bezorgd") d.fillTriangle(ox - rx - 4, top, ox + rx + 4, top, k < 0 ? ox - rx - 4 : ox + rx + 4, cy - ry * (e == "verdrietig" ? .2f : .45f), lid);
      else if (e == "slaperig" || e == "teleurgesteld" || e == "geconcentreerd" || (e == "sceptisch" && k > 0)) {
        float deel = e == "slaperig" ? .95f : e == "teleurgesteld" ? .7f : .5f;
        d.fillRect(ox - rx - 4, top, 2 * rx + 8, ry * 2 * deel * .6f + 4, lid);
      }
    }
    if (e == "praten" && mond) {
      float n = praatWaarde(nu);
      schijf(180 + nx() * 8, 300, 26, 3 + 16 * n, rgb(8, 10, 14));
    }
  }

  Gezicht huidige() {
    float t = (millis() - morphStart) / 220.0f;
    if (t >= 1) return naar;
    t = t * t * (3 - 2 * t);
    return Gezicht{mengOog(van.a, naar.a, t), mengOog(van.b, naar.b, t)};
  }

  // achtergrond: ronde kleurverloop (+ wangetjes bij het poppetje), een keer per thema uitrekenen
  void maakAchtergrond() {
    if (!achtergrond) achtergrond = (uint16_t *)heap_caps_malloc(SCHERM_B * SCHERM_H * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!achtergrond || achtergrondThema == thema) return;
    const Thema &th = THEMAS[thema];
    for (int y = 0; y < SCHERM_H; y++)
      for (int x = 0; x < SCHERM_B; x++) {
        float dx = x - 180.0f, dy = y - 165.0f;
        float r = sqrtf(dx * dx + dy * dy) / 190.0f;
        uint16_t c = meng(th.binnen, th.buiten, (int)(constrain(r, 0.0f, 1.0f) * 256));
        if (th.wangen) {
          for (int s = -1; s <= 1; s += 2) {
            float ex = (x - (180 + s * 96)) / 34.0f, ey = (y - 222) / 20.0f;
            float e = ex * ex + ey * ey;
            if (e < 1) c = meng(c, th.wang, (int)((1 - e) * (1 - e) * 120));
          }
        }
        achtergrond[y * SCHERM_B + x] = c;
      }
    achtergrondThema = thema;
  }

  // oog met zachte rand: elk pixel kijkt naar zijn vier hoekpunten
  void tekenOog(const OogVorm &s, float ox, float oy, float sc, float blink, uint16_t kleur) {
    Doek &d = *scherm.doek;
    float f = fmaxf(.06f, 1 - blink);
    float oyy = oy + s.y * sc;
    int x0 = (int)floorf(ox - (s.w / 2 + 2) * sc), x1 = (int)ceilf(ox + (s.w / 2 + 2) * sc);
    int y0 = (int)floorf(oyy - (s.h / 2 + 2) * sc * f), y1 = (int)ceilf(oyy + (s.h / 2 + 2) * sc * f);
    if (s.heart > .8f) { y0 = (int)floorf(oyy - s.w * sc); y1 = (int)ceilf(oyy + s.w * sc); }
    x0 = max(0, x0); y0 = max(0, y0); x1 = min(SCHERM_B - 2, x1); y1 = min(SCHERM_H - 2, y1);
    int nx = x1 - x0 + 2;
    if (nx <= 1 || y1 < y0 || nx > 400) return;
    static uint8_t rijA[400], rijB[400];
    auto in = [&](int px, int py) -> uint8_t { return inOog(s, (px - ox) / sc, (py - oyy) / (sc * f)) ? 1 : 0; };
    for (int i = 0; i < nx; i++) rijA[i] = in(x0 + i, y0);
    for (int py = y0; py <= y1; py++) {
      for (int i = 0; i < nx; i++) rijB[i] = in(x0 + i, py + 1);
      uint16_t *rij = d.buf + py * SCHERM_B;
      for (int i = 0; i < nx - 1; i++) {
        int dekking = rijA[i] + rijA[i + 1] + rijB[i] + rijB[i + 1];
        if (dekking == 4) rij[x0 + i] = kleur;
        else if (dekking) rij[x0 + i] = meng(rij[x0 + i], kleur, dekking * 64);
      }
      memcpy(rijA, rijB, nx);
    }
  }

  void glansOp(const OogVorm &s, float ox, float oy, float sc, uint16_t kleur) {
    if (s.heart > .8f || s.h < 14 || s.lid > .01f) return;   // geen glans bij hartjes, dichte ogen of een ooglid
    float lx = s.w * .2f, ly = -s.h * .2f;
    if (!inOog(s, lx, ly)) return;
    float r = fminf(s.w, s.h) * .13f * sc;
    scherm.doek->fillCircle((int)(ox + lx * sc), (int)(oy + (s.y + ly) * sc), (int)r, kleur);
    scherm.doek->fillCircle((int)(ox + lx * sc - r * 1.6f), (int)(oy + (s.y + ly) * sc + r * 1.4f), max(2, (int)(r * .45f)), kleur);
  }

  // gevulde ellips, eventueel alleen binnen een tweede ellips (voor de tong in de mond)
  void vulEllips(float cx, float cy, float rx, float ry, uint16_t k, float kcx = 0, float kcy = 0, float krx = 0, float kry = 0) {
    Doek &d = *scherm.doek;
    for (int y = (int)(cy - ry); y <= (int)(cy + ry); y++) {
      float t = (y - cy) / ry; if (t * t > 1) continue;
      float hw = rx * sqrtf(1 - t * t), a = cx - hw, b = cx + hw;
      if (krx > 0) {
        float u = (y - kcy) / kry; if (u * u > 1) continue;
        float khw = krx * sqrtf(1 - u * u);
        a = fmaxf(a, kcx - khw); b = fminf(b, kcx + khw);
      }
      if (b > a) d.drawFastHLine((int)a, y, (int)(b - a) + 1, k);
    }
  }
  // gebogen streepje: k > 0 = lach (midden lager), k < 0 = pruillip
  void boog(float mx, float my, float b, float k, float dik, uint16_t kleur) {
    for (int i = 0; i <= 40; i++) {
      float x = -b + 2 * b * i / 40.0f, u = x / b;
      scherm.doek->fillCircle((int)(mx + x), (int)(my + k * (1 - u * u) - k * .5f), (int)(dik / 2), kleur);
    }
  }
  void tekenMond(uint32_t nu, const Thema &th) {
    float mx = 180 + kijkX * SCHAAL * .6f, my = MOND_Y + kijkY * SCHAAL * .6f;
    const String &e = uitdrukking;
    if (e == "praten") {
      float open = praatNiveau >= 0 ? constrain(praatNiveau, 0.0f, 1.0f)
                                     : (0.5f + 0.5f * sinf(nu * 0.018f)) * (0.6f + 0.4f * sinf(nu * 0.0047f));
      float rx = 28 + 6 * open, ry = 4 + 18 * open;
      vulEllips(mx, my, rx, ry, th.mond);
      if (ry > 10) vulEllips(mx, my + ry * .55f, rx * .62f, ry * .55f, th.tong, mx, my, rx, ry);
    } else if (e == "blij" || e == "enthousiast" || e == "liefdevol") {
      boog(mx, my, 34, 16, 9, th.mond);
    } else if (e == "verrast") {
      vulEllips(mx, my + 2, 11, 14, th.mond);
    } else if (e == "verdrietig" || e == "teleurgesteld" || e == "bezorgd") {
      boog(mx, my + 6, 22, -9, 7, th.mond);
    } else if (e == "boos") {
      boog(mx, my + 6, 20, -6, 8, th.mond);
    } else if (e == "denken" || e == "geconcentreerd" || e == "sceptisch" || e == "verward") {
      boog(mx + 6, my, 14, 0, 7, th.mond);
    } else if (e == "slapen" || e == "slaperig" || e == "offline") {
      boog(mx, my, 10, 2, 6, th.mond);
    } else {
      boog(mx, my, 22, 8, 7, th.mond);           // rust, luisteren, nieuwsgierig, knipoog, verlegen
    }
  }
};
