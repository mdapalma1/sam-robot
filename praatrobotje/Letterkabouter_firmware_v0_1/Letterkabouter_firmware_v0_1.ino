// Letterkabouter firmware v0.1 (16-12-2026; 17-12: wachtwoord op /update, rand ademt en golft op de stem) - ALLEEN VOOR GEBRUIK ONDER TOEZICHT VAN EEN VOLWASSENE.
// Nog niet getest op het bordje.
// Bord: Waveshare ESP32-S3-LCD-1.85 (zonder touch), in de buik van de letterkabouter.
// Arduino-core esp32 4.0.0, "ESP32S3 Dev Module", PSRAM = OPI, Flash = 16MB,
// Partition = "16M Flash (3MB APP/9.9MB FATFS)", USB CDC On Boot = Enabled. Bibliotheek: Adafruit GFX.
//
// Werking: tik op de buik (bewegingssensor) of druk op BOOT -> de kabouter luistert -> de opname gaat naar het
// pc-brein (Praatrobotje/pc-brein/brein.py) -> het brein verstaat de zin op de pc en kijkt in de checklist van de
// ouder wat mag -> de kabouter speelt het gesproken antwoord af en toont een plaatje op de buik.
// Het randje van de buik toont de stand van de checklist: groen 1, geel 2, oranje 3.
// Overgenomen uit het praatrobotje: scherm (scherm.h), pinnen (bord.h), wifi instellen, /update, microfoon, geluid.
//
// Serial (115200, Newline): ? hulp | l luister | z slapen | i info | f wifi vergeten

#include <Wire.h>
#include <ESP_I2S.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <HTTPUpdateServer.h>
#include <Preferences.h>
#include "bord.h"
#include "scherm.h"
#include "beweging.h"
#include "pagina.h"
#include "updatebeveiliging.h"   // /update alleen met zelfgekozen wachtwoord

#define KB_VERSIE "0.1"
#define KB_NAAM "kabouter"

const int RATE = 16000;
const int VOLUME_MAX_AMP = 22900;                // zoals het praatrobotje: 70 % tot de speaker gemeten is
const int OPNAME_MAX_S = 6;

RondScherm rond;
Beweging beweging;
I2SClass i2s(I2S_NUM_0), mic(I2S_NUM_1);
WebServer server(80);
DNSServer dns;
Preferences prefs;
HTTPUpdateServer webUpdate;

bool schermOk = false, i2sOk = false, micOk = false, instelModus = false, slapen = false;
bool breinOk = false;
int volume = 40, helder = 80, stand = 1;
String brein = "", ipTekst = "", laatstVerstaan = "", laatstZeg = "";
volatile bool luisterGevraagd = false;
volatile uint32_t speeltTot = 0;
uint32_t terugNaarRust = 0;
// 17-12: de rand van de buik ademt in rust en golft mee met de stem (idee Reachy Mini / StackChan, via het SAM-rapport)
SemaphoreHandle_t schermSlot = nullptr;           // buik() en de randtaak tekenen nooit tegelijk
volatile float stemNiveau = -1;                   // 0..1 tijdens het praten, -1 = stil
volatile bool rustBeeld = false;
volatile uint16_t huidigeRand = 0;

// ---------------------------------------------------------------- kleuren en tekenen op de buik
static constexpr uint16_t k565(uint8_t r, uint8_t g, uint8_t b) { return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3); }
const uint16_t ACHTER = k565(0xff, 0xf8, 0xec), INKT = k565(0x2b, 0x23, 0x40), WIT = 0xFFFF;
const uint16_t ROOD = k565(0xe5, 0x39, 0x35), GEEL = k565(0xff, 0xd6, 0x00), BLAUW = k565(0x29, 0xb6, 0xf6);
const uint16_t GROEN = k565(0x7c, 0xb3, 0x42), PAARS = k565(0x8e, 0x44, 0xad), ORANJE = k565(0xff, 0x8c, 0x00);
uint16_t standKleur() { return stand == 3 ? ORANJE : stand == 2 ? GEEL : GROEN; }

void achtergrond(uint16_t rand) {
  Doek &d = *rond.doek;
  d.fillScreen(rand);
  d.fillCircle(180, 180, 166, ACHTER);
}
void tekstMidden(const String &t, int y, int maat, uint16_t kleur) {
  Doek &d = *rond.doek;
  d.setTextWrap(false); d.setTextSize(maat); d.setTextColor(kleur);
  d.setCursor(180 - (int)t.length() * 3 * maat, y); d.print(t);
}
// zin over hoogstens 3 regels van ~20 tekens, onder het plaatje
void zinOnder(const String &zin, int y = 248) {
  String rest = zin, regel;
  for (int r = 0; r < 3 && rest.length(); r++) {
    int knip = rest.length() <= 20 ? rest.length() : rest.lastIndexOf(' ', 20);
    if (knip <= 0) knip = min((int)rest.length(), 20);
    regel = rest.substring(0, knip); rest = rest.substring(knip); rest.trim();
    tekstMidden(regel, y + r * 24, 2, INKT);
  }
}
void plaatje(const String &b) {
  Doek &d = *rond.doek;
  const int cx = 180, cy = 140;
  if (b == "kleurboek" || b == "nieuwe_platen") {
    d.fillCircle(cx, cy, 70, k565(0xf5, 0xcb, 0xa7)); d.fillCircle(cx + 30, cy + 34, 16, ACHTER);
    const uint16_t k[5] = {ROOD, GEEL, BLAUW, GROEN, PAARS};
    for (int i = 0; i < 5; i++) { float a = -2.6f + i * 0.75f; d.fillCircle(cx + cosf(a) * 42, cy + sinf(a) * 42, 13, k[i]); }
  } else if (b == "boekje") {
    d.fillRoundRect(cx - 78, cy - 48, 76, 100, 8, BLAUW); d.fillRoundRect(cx + 2, cy - 48, 76, 100, 8, ROOD);
    d.fillRect(cx - 70, cy - 40, 64, 84, WIT); d.fillRect(cx + 6, cy - 40, 64, 84, WIT);
    d.setTextSize(5); d.setTextColor(ROOD); d.setCursor(cx - 52, cy - 18); d.print("A");
    d.setTextColor(BLAUW); d.setCursor(cx + 24, cy - 18); d.print("B");
  } else if (b == "liedjes") {
    d.fillCircle(cx - 30, cy + 40, 24, PAARS); d.fillCircle(cx + 40, cy + 24, 24, PAARS);
    d.fillRect(cx - 10, cy - 60, 10, 100, PAARS); d.fillRect(cx + 60, cy - 76, 10, 100, PAARS);
    for (int i = 0; i < 16; i++) d.drawLine(cx - 10, cy - 60 + i, cx + 70, cy - 76 + i, PAARS);
  } else if (b == "tellen") {
    d.setTextSize(9); d.setTextColor(ROOD); d.setCursor(cx - 81, cy - 32); d.print("1");
    d.setTextColor(GROEN); d.setCursor(cx - 27, cy - 32); d.print("2");
    d.setTextColor(BLAUW); d.setCursor(cx + 27, cy - 32); d.print("3");
  } else if (b == "youtube" || b == "youtube_kids") {
    d.fillRoundRect(cx - 70, cy - 48, 140, 96, 26, ROOD);
    d.fillTriangle(cx - 20, cy - 26, cx - 20, cy + 26, cx + 28, cy, WIT);
  } else if (b == "slapen") {
    d.fillCircle(cx, cy, 60, GEEL); d.fillCircle(cx + 28, cy - 20, 54, ACHTER);
  } else if (b == "nee") {
    d.fillCircle(cx, cy, 62, ROOD); d.fillRoundRect(cx - 40, cy - 10, 80, 20, 8, WIT);
  } else if (b == "websites") {
    d.fillCircle(cx, cy, 62, BLAUW); d.drawCircle(cx, cy, 62, INKT);
    for (int i = -1; i <= 1; i++) d.drawFastHLine(cx - 60, cy + i * 28, 120, WIT);
    d.drawLine(cx, cy - 62, cx, cy + 62, WIT);
  } else if (b == "programmas") {
    d.fillRoundRect(cx - 70, cy - 50, 140, 100, 10, BLAUW); d.fillRect(cx - 62, cy - 30, 124, 72, WIT);
  } else if (b == "luister") {
    for (int r = 70; r > 0; r -= 20) d.fillCircle(cx, cy, r, r % 40 == 30 ? BLAUW : ACHTER);
    d.fillCircle(cx, cy, 18, BLAUW);
  } else if (b == "denk") {
    for (int i = -1; i <= 1; i++) d.fillCircle(cx + i * 46, cy, 16, INKT);
  } else if (b == "vraag" || b == "geenbrein") {
    d.setTextSize(14); d.setTextColor(b == "vraag" ? PAARS : ORANJE); d.setCursor(cx - 42, cy - 52); d.print("?");
  } else {                                        // rust: kabouterneusje en een lach
    d.fillEllipse(cx, cy - 10, 58, 40, k565(0xff, 0xb0, 0x90)); d.drawEllipse(cx, cy - 10, 58, 40, INKT);
    for (int i = 0; i < 6; i++) d.drawCircleHelper(cx, cy + 22, 30 + i / 2, 12, INKT);
    d.fillCircle(cx, cy + 48, 6, ROOD);
  }
}
void buik(const String &beeld, const String &zin, uint16_t rand) {
  if (!schermOk) return;
  if (schermSlot) xSemaphoreTake(schermSlot, portMAX_DELAY);
  achtergrond(rand);
  plaatje(beeld);
  zinOnder(zin);
  rond.toon();
  huidigeRand = rand;
  rustBeeld = beeld == "rust";
  if (schermSlot) xSemaphoreGive(schermSlot);
}
// binnenrand (straal 150..165) dikker en dunner: langzaam ademen in rust, meegolven op het stemvolume
void randTaak(void *) {
  int vorige = -1;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(70));
    if (!schermOk || slapen) { vorige = -1; continue; }
    float lvl;
    if (stemNiveau >= 0) lvl = stemNiveau;
    else if (rustBeeld) lvl = 0.35f + 0.35f * sinf(millis() * (2 * PI / 4200.0f));
    else { vorige = -1; continue; }
    int dik = (int)lroundf(constrain(lvl, 0.0f, 1.0f) * 15);
    if (dik == vorige) continue;
    if (xSemaphoreTake(schermSlot, 0) != pdTRUE) continue;   // buik() is bezig: deze keer overslaan
    Doek &d = *rond.doek;
    for (int rr = 150; rr <= 165; rr++) {
      d.drawCircle(180, 180, rr, rr > 165 - dik ? (uint16_t)huidigeRand : ACHTER);
      d.drawCircle(180, 181, rr, rr > 165 - dik ? (uint16_t)huidigeRand : ACHTER);   // geen gaatjes tussen de cirkels
    }
    rond.toon();
    vorige = dik;
    xSemaphoreGive(schermSlot);
  }
}
void buikRust() {
  if (slapen) { buik("slapen", "Zzz...", INKT); return; }
  if (!breinOk && !instelModus) buik("geenbrein", brein.length() ? "Geen brein op " + brein : "Stel het brein in: " KB_NAAM ".local", ORANJE);
  else buik("rust", "Tik op mijn buik!", standKleur());
}

// ---------------------------------------------------------------- geluid
void stereoSchrijf(const int16_t *mono, size_t n) {
  static int16_t st[1024];
  const int32_t schaal = (int32_t)VOLUME_MAX_AMP * volume / 100;   // * monster / 32768
  while (n) {
    size_t k = min(n, (size_t)512);
    for (size_t i = 0; i < k; i++) { int16_t v = (int16_t)(((int32_t)mono[i] * schaal) >> 15); st[2 * i] = v; st[2 * i + 1] = v; }
    i2s.write((uint8_t *)st, k * 4);
    mono += k; n -= k;
  }
}
void piep(float f1, float f2, int ms) {
  if (!i2sOk) return;
  static int16_t buf[256];
  long totaal = (long)RATE * ms / 1000, i = 0; float fase = 0;
  speeltTot = millis() + ms + 300;
  while (i < totaal) {
    int n = 0;
    for (; n < 256 && i < totaal; n++, i++) {
      float t = (float)i / totaal, f = f1 + (f2 - f1) * t;
      float env = min(1.0f, min(i / 200.0f, (totaal - i) / 200.0f));
      buf[n] = (int16_t)(20000 * env * sinf(fase)); fase += 2 * PI * f / RATE; if (fase > 2 * PI) fase -= 2 * PI;
    }
    stereoSchrijf(buf, n);
  }
}

// ---------------------------------------------------------------- microfoon (eigen taak, zoals het praatrobotje)
volatile float micNiveau = 0, micVloer = 200;
uint8_t *wavBuf = nullptr;                       // 44 bytes kop + opname
int16_t *opBuf = nullptr;
volatile size_t opLen = 0, opMax = 0;
volatile bool opBezig = false;
void micTaak(void *) {
  static int32_t ruw[512];
  static int16_t buf[512];
  for (;;) {
    size_t n = mic.readBytes((char *)ruw, sizeof(ruw)) / 4;
    if (n < 64) { vTaskDelay(5); continue; }
    double gem = 0, som = 0;
    for (size_t i = 0; i < n; i++) { int32_t v = ruw[i] >> 14; buf[i] = (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v)); gem += buf[i]; }
    gem /= n;
    for (size_t i = 0; i < n; i++) { double v = buf[i] - gem; som += v * v; }
    float rms = sqrtf(som / n);
    micNiveau = rms;
    if (opBezig && opBuf) {
      size_t k = min(n, opMax - opLen);
      for (size_t i = 0; i < k; i++) opBuf[opLen + i] = buf[i] - (int16_t)gem;
      opLen += k;
      if (opLen >= opMax) opBezig = false;
    }
    if (millis() < speeltTot || opBezig) continue;
    if (rms < micVloer * 1.8f) micVloer = micVloer * 0.99f + rms * 0.01f;
    if (micVloer < 30) micVloer = 30;
  }
}

// ---------------------------------------------------------------- het brein op de pc
String breinUrl(const String &pad) {
  String h = brein, poort = "8765";
  int d = h.indexOf(':');
  if (d > 0) { poort = h.substring(d + 1); h = h.substring(0, d); }
  if (h.endsWith(".local")) {                      // pc-naam.local zelf opzoeken via mDNS
    static String vorige; static IPAddress ip;
    if (vorige != h || ip == IPAddress()) { ip = MDNS.queryHost(h.substring(0, h.length() - 6), 2000); vorige = h; }
    if (ip != IPAddress()) h = ip.toString();
  }
  return "http://" + h + ":" + poort + pad;
}
// eenvoudige JSON-lezer voor de paar velden die het brein stuurt
String jsonTekst(const String &j, const char *veld) {
  String sleutel = "\"" + String(veld) + "\":";
  int p = j.indexOf(sleutel); if (p < 0) return "";
  p += sleutel.length(); while (p < (int)j.length() && j[p] == ' ') p++;
  if (p >= (int)j.length()) return "";
  if (j[p] != '"') { int e = p; while (e < (int)j.length() && j[e] != ',' && j[e] != '}') e++; return j.substring(p, e); }
  String uit; p++;
  while (p < (int)j.length() && j[p] != '"') {
    if (j[p] == '\\' && p + 1 < (int)j.length()) {
      p++;
      if (j[p] == 'u' && p + 4 < (int)j.length()) {   // ë e.d.: accent weglaten (het schermlettertype kent ze niet)
        long c = strtol(j.substring(p + 1, p + 5).c_str(), nullptr, 16); p += 4;
        const char *a = "aaaaaaeceeeeiiiidnooooo/ouuuuyby"; uit += (c >= 0xe0 && c <= 0xff) ? a[c - 0xe0] : '?';
      } else uit += j[p];
    } else uit += j[p];
    p++;
  }
  return uit;
}
bool hallo() {
  if (!brein.length() || WiFi.status() != WL_CONNECTED) { breinOk = false; return false; }
  HTTPClient h; h.setTimeout(8000);
  if (!h.begin(breinUrl("/api/hallo"))) { breinOk = false; return false; }
  int code = h.GET(); String j = code == 200 ? h.getString() : ""; h.end();
  breinOk = code == 200;
  if (breinOk) { stand = constrain(jsonTekst(j, "stand").toInt(), 1, 3); String g = jsonTekst(j, "geluid"); if (g.length()) speelWav(g); }
  return breinOk;
}
// wav van het brein ophalen en meteen afspelen (16 kHz mono 16 bit)
bool speelWav(const String &pad) {
  if (!i2sOk || !pad.length()) return false;
  HTTPClient h; h.setTimeout(10000);
  if (!h.begin(breinUrl(pad))) return false;
  if (h.GET() != 200) { h.end(); return false; }
  WiFiClient *s = h.getStreamPtr();
  int over = h.getSize();
  auto leesVol = [&](uint8_t *b, size_t n) -> bool {
    size_t g = 0; uint32_t t0 = millis();
    while (g < n && millis() - t0 < 3000) { int k = s->read(b + g, n - g); if (k > 0) { g += k; t0 = millis(); } else delay(2); }
    over -= g; return g == n;
  };
  uint8_t kop[12]; if (!leesVol(kop, 12) || memcmp(kop, "RIFF", 4) || memcmp(kop + 8, "WAVE", 4)) { h.end(); return false; }
  uint32_t dataLen = 0;
  for (int stuk = 0; stuk < 10; stuk++) {          // stukken doorlopen tot "data"
    uint8_t c[8]; if (!leesVol(c, 8)) { h.end(); return false; }
    uint32_t len; memcpy(&len, c + 4, 4);
    if (!memcmp(c, "data", 4)) { dataLen = len; break; }
    static uint8_t weg[64];
    while (len) { size_t k = min((uint32_t)sizeof(weg), len); if (!leesVol(weg, k)) { h.end(); return false; } len -= k; }
  }
  static int16_t blok[1024];
  while (dataLen >= 2) {
    size_t k = min((uint32_t)sizeof(blok), dataLen) & ~1u;
    if (!leesVol((uint8_t *)blok, k)) break;
    speeltTot = millis() + 400;
    double som = 0;                                 // stemvolume voor de golvende rand
    for (size_t i = 0; i < k / 2; i++) som += (double)blok[i] * blok[i];
    float niveau = constrain((sqrtf(som / (k / 2)) - 300.0f) / 5000.0f, 0.0f, 1.0f);
    stemNiveau = niveau > stemNiveau ? niveau : stemNiveau * 0.85f + niveau * 0.15f;
    stereoSchrijf(blok, k / 2);
    dataLen -= k;
  }
  h.end();
  stemNiveau = -1;
  speeltTot = millis() + 400;
  return true;
}

// ---------------------------------------------------------------- luisteren en antwoorden
void zetWavKop(size_t monsters) {
  uint32_t data = monsters * 2, riff = 36 + data, rate = RATE, byteRate = RATE * 2, fmtLen = 16;
  uint16_t pcm = 1, ch = 1, align = 2, bits = 16;
  uint8_t *h = wavBuf;
  memcpy(h, "RIFF", 4); memcpy(h + 4, &riff, 4); memcpy(h + 8, "WAVEfmt ", 8); memcpy(h + 16, &fmtLen, 4);
  memcpy(h + 20, &pcm, 2); memcpy(h + 22, &ch, 2); memcpy(h + 24, &rate, 4); memcpy(h + 28, &byteRate, 4);
  memcpy(h + 32, &align, 2); memcpy(h + 34, &bits, 2); memcpy(h + 36, "data", 4); memcpy(h + 40, &data, 4);
}
void gaSlapen(bool aan) {
  slapen = aan;
  if (schermOk) rond.helderheid(aan ? max(5, helder / 6) : helder);
  buikRust();
}
void gesprek() {
  if (slapen) { gaSlapen(false); return; }          // een tik maakt hem wakker
  if (!micOk || !wavBuf) { buik("vraag", "Mijn oortje doet het niet", ROOD); terugNaarRust = millis() + 4000; return; }
  if (!breinOk && !hallo()) { buikRust(); piep(700, 400, 250); return; }
  buik("luister", "Ik luister...", standKleur());
  piep(900, 1400, 120);
  delay(150);                                       // napiep niet mee opnemen
  opLen = 0; opMax = (size_t)RATE * OPNAME_MAX_S; opBezig = true;
  uint32_t t0 = millis(), spraakSinds = 0, stilSinds = 0;
  while (opBezig) {
    uint32_t nu = millis();
    bool luid = micNiveau > max(300.0f, micVloer * 2.5f);
    if (luid) { if (!spraakSinds) spraakSinds = nu; stilSinds = 0; }
    else if (spraakSinds && !stilSinds) stilSinds = nu;
    if (spraakSinds && stilSinds && nu - stilSinds > 900) break;     // klaar met praten
    if (!spraakSinds && nu - t0 > 4000) break;                        // niemand zegt iets
    server.handleClient();
    delay(10);
  }
  opBezig = false;
  size_t n = opLen;
  if (!spraakSinds || n < RATE / 2) { buik("vraag", "Ik hoorde niets", standKleur()); piep(700, 500, 200); terugNaarRust = millis() + 3000; return; }
  int piek = 1;
  for (size_t i = 0; i < n; i++) piek = max(piek, abs((int)opBuf[i]));
  float g = min(30.0f, 23000.0f / piek);
  for (size_t i = 0; i < n; i++) opBuf[i] = (int16_t)constrain(opBuf[i] * g, -32767.0f, 32767.0f);
  zetWavKop(n);

  buik("denk", "Even denken...", standKleur());
  HTTPClient h; h.setTimeout(25000);
  String j; int code = -1;
  if (h.begin(breinUrl("/api/spraak"))) {
    h.addHeader("Content-Type", "audio/wav");
    code = h.POST(wavBuf, 44 + n * 2);
    if (code == 200) j = h.getString();
    h.end();
  }
  if (code != 200) { breinOk = false; buik("geenbrein", "Ik kan het brein niet vinden", ORANJE); piep(700, 400, 250); terugNaarRust = millis() + 5000; return; }
  laatstVerstaan = jsonTekst(j, "verstaan"); laatstZeg = jsonTekst(j, "zeg");
  stand = constrain(jsonTekst(j, "stand").toInt(), 1, 3);
  bool mag = jsonTekst(j, "mag") == "true";
  Serial.printf("verstaan: %s  ->  %s\n", laatstVerstaan.c_str(), laatstZeg.c_str());
  buik(jsonTekst(j, "beeld"), laatstZeg, mag ? standKleur() : ROOD);
  speelWav(jsonTekst(j, "geluid"));
  if (jsonTekst(j, "kabouter") == "slapen") { delay(600); gaSlapen(true); return; }
  terugNaarRust = millis() + 5000;
}

// ---------------------------------------------------------------- web
String esc(const String &s) { String u; for (char c : s) { if (c == '"' || c == '\\') u += '\\'; if ((uint8_t)c >= 32) u += c; } return u; }
String statusJson() {
  String s = "{\"versie\":\"" KB_VERSIE "\",\"brein\":\"" + esc(brein) + "\",\"breinOk\":" + String(breinOk ? "true" : "false");
  s += ",\"stand\":" + String(stand) + ",\"slapen\":" + String(slapen ? "true" : "false");
  s += ",\"verstaan\":\"" + esc(laatstVerstaan) + "\",\"zeg\":\"" + esc(laatstZeg) + "\"";
  s += ",\"volume\":" + String(volume) + ",\"helder\":" + String(helder);
  s += ",\"tikDrempel\":" + String(beweging.drempel, 2) + ",\"schok\":" + String(beweging.laatsteSchok, 2);
  s += ",\"beweging\":" + String(beweging.ok ? "true" : "false") + ",\"scherm\":" + String(schermOk ? "true" : "false");
  s += ",\"i2s\":" + String(i2sOk ? "true" : "false") + ",\"mic\":" + String(micOk ? "true" : "false");
  s += ",\"micNiveau\":" + String((int)micNiveau) + ",\"micVloer\":" + String((int)micVloer);
  s += ",\"wifi\":\"" + esc(WiFi.SSID()) + "\",\"ip\":\"" + ipTekst + "\",\"rssi\":" + String(WiFi.RSSI()) + "}";
  return s;
}
void ok() { server.send(200, "application/json", statusJson()); }
void webRoutes() {
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", instelModus ? INSTEL_HTML : BEDIENING_HTML); });
  server.on("/api/status", HTTP_GET, ok);
  server.on("/api/luister", HTTP_GET, []() { luisterGevraagd = true; ok(); });
  server.on("/api/hallo", HTTP_GET, []() { hallo(); buikRust(); ok(); });
  server.on("/api/instelling", HTTP_GET, []() {
    if (server.hasArg("brein")) { brein = server.arg("brein"); brein.trim(); brein.replace("http://", ""); if (brein.endsWith("/")) brein.remove(brein.length() - 1);
                                  prefs.putString("brein", brein); breinOk = false; }
    if (server.hasArg("volume")) { volume = constrain(server.arg("volume").toInt(), 0, 100); prefs.putInt("volume", volume); }
    if (server.hasArg("helder")) { helder = constrain(server.arg("helder").toInt(), 5, 100); prefs.putInt("helder", helder); if (!slapen && schermOk) rond.helderheid(helder); }
    if (server.hasArg("tik")) { beweging.drempel = constrain(server.arg("tik").toInt(), 20, 150) / 100.0f; prefs.putFloat("tik", beweging.drempel); }
    if (server.hasArg("slapen")) gaSlapen(server.arg("slapen") == "1");
    ok();
  });
  server.on("/api/wifi", HTTP_POST, []() {
    String ssid = server.arg("ssid"), pw = server.arg("pw");
    if (!ssid.length()) { server.send(400, "text/plain", "geen wifi-naam"); return; }
    prefs.putString("ssid", ssid); prefs.putString("pw", pw);
    server.send(200, "text/html; charset=utf-8", "<meta name=viewport content='width=device-width'><body style='font-family:sans-serif;padding:20px'>"
                "<h2>Opgeslagen</h2><p>De kabouter start opnieuw. Ga daarna naar <b>http://" KB_NAAM ".local</b>.</p></body>");
    delay(1500); ESP.restart();
  });
  server.on("/api/wifi-vergeten", HTTP_GET, []() { prefs.remove("ssid"); prefs.remove("pw"); server.send(200, "text/plain", "wifi vergeten"); delay(800); ESP.restart(); });
  server.onNotFound([]() {
    if (instelModus) { server.sendHeader("Location", "http://192.168.4.1/"); server.send(302); }
    else server.send(404, "text/plain", "niet gevonden");
  });
}
void startWifi() {
  String ssid = prefs.getString("ssid", ""), pw = prefs.getString("pw", "");
  WiFi.setHostname(KB_NAAM);
  if (ssid.length()) {
    WiFi.mode(WIFI_STA); WiFi.begin(ssid.c_str(), pw.c_str());
    buik("denk", "Wifi zoeken...", standKleur());
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);
  }
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setSleep(false);
    ipTekst = WiFi.localIP().toString();
    MDNS.begin(KB_NAAM); MDNS.addService("http", "tcp", 80);
    Serial.printf("wifi OK -> http://" KB_NAAM ".local  of  http://%s\n", ipTekst.c_str());
  } else {
    instelModus = true;
    WiFi.disconnect(true); WiFi.mode(WIFI_AP); WiFi.softAP("Kabouter-instellen"); delay(200);
    dns.start(53, "*", WiFi.softAPIP());
    ipTekst = WiFi.softAPIP().toString();
    buik("vraag", "Wifi: Kabouter-instellen", ORANJE);
  }
  webRoutes();
  if (!instelModus) beveiligUpdate(server, webUpdate, prefs);
  server.begin();
}

// ---------------------------------------------------------------- BOOT-knop: kort = luisteren, 5 s = wifi vergeten
void knop(uint32_t nu) {
  static uint32_t neer = 0;
  bool in = digitalRead(PIN_BOOT) == LOW;
  if (in && !neer) neer = nu;
  if (!in && neer) { uint32_t duur = nu - neer; neer = 0; if (duur > 40 && duur < 1500) luisterGevraagd = true; }
  if (in && neer && nu - neer > 5000) { buik("vraag", "Wifi vergeten", ORANJE); prefs.remove("ssid"); prefs.remove("pw"); delay(800); ESP.restart(); }
}
void serieel() {
  if (!Serial.available()) return;
  String r = Serial.readStringUntil('\n'); r.trim();
  if (!r.length()) return;
  char c = r[0];
  if (c == 'l') luisterGevraagd = true;
  else if (c == 'z') gaSlapen(!slapen);
  else if (c == 'f') { prefs.remove("ssid"); prefs.remove("pw"); delay(300); ESP.restart(); }
  else { Serial.println(F("\n--- Letterkabouter v" KB_VERSIE " ---\nl luister | z slapen | i info | f wifi vergeten")); Serial.println(statusJson()); }
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  delay(300);
  pinMode(PIN_BOOT, INPUT_PULLUP);
  prefs.begin(KB_NAAM, false);
  volume = prefs.getInt("volume", 40);
  helder = prefs.getInt("helder", 80);
  brein = prefs.getString("brein", "");
  beweging.drempel = prefs.getFloat("tik", 0.55f);

  schermSlot = xSemaphoreCreateMutex();
  schermOk = rond.begin();                         // start ook Wire (I2C) voor de bewegingssensor
  if (schermOk) xTaskCreatePinnedToCore(randTaak, "rand", 4096, nullptr, 1, nullptr, 0);
  if (schermOk) rond.helderheid(helder);
  beweging.begin();

  i2s.setPins(PIN_SPK_BCLK, PIN_SPK_LRCK, PIN_SPK_DOUT);
  i2sOk = i2s.begin(I2S_MODE_STD, RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  mic.setPins(PIN_MIC_SCK, PIN_MIC_WS, -1, PIN_MIC_SD);
  micOk = mic.begin(I2S_MODE_STD, RATE, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_RIGHT);
  wavBuf = (uint8_t *)ps_malloc(44 + (size_t)RATE * OPNAME_MAX_S * 2);
  opBuf = wavBuf ? (int16_t *)(wavBuf + 44) : nullptr;
  if (micOk) xTaskCreatePinnedToCore(micTaak, "mic", 4096, nullptr, 2, nullptr, 0);

  Serial.printf("Letterkabouter v%s  SCHERM %s  BEWEGING %s  I2S %s  MIC %s  PSRAM %s\n", KB_VERSIE, schermOk ? "OK" : "NIET",
                beweging.ok ? "OK" : "NIET", i2sOk ? "OK" : "NIET", micOk ? "OK" : "NIET", psramFound() ? "OK" : "NIET");
  startWifi();
  if (!instelModus) hallo();
  buikRust();
}

void loop() {
  uint32_t nu = millis();
  server.handleClient();
  if (instelModus) dns.processNextRequest();
  serieel();
  knop(nu);
  if (beweging.tik(nu < speeltTot)) luisterGevraagd = true;
  if (luisterGevraagd && !instelModus) { luisterGevraagd = false; gesprek(); }
  if (terugNaarRust && millis() > terugNaarRust) { terugNaarRust = 0; buikRust(); }
  static uint32_t vorigeHallo = 0;                 // brein kwijt? elke 30 s opnieuw proberen (stil, zonder groet)
  if (!breinOk && !instelModus && brein.length() && nu - vorigeHallo > 30000) {
    vorigeHallo = nu;
    HTTPClient h; h.setTimeout(3000);
    if (h.begin(breinUrl("/"))) { breinOk = h.GET() == 200; h.end(); if (breinOk) buikRust(); }
  }
  delay(2);
}
