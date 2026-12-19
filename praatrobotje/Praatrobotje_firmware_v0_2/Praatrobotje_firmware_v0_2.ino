// Praatrobotje firmware v0.2 (17-12-2026; 19-12: getest op het bordje, achtergrondlicht 4000 Hz, 4 nieuwe gezichtsstijlen + 21 symboolschermen via /api/symbool, KAIROS-oog, Knight Rider, grote ogen).
// Nieuw in 0.2 (voor het praatrobot-brein op de pc, zelfde opzet als SAM v2):
//   - ogen ademen (instelling ademen=0/1) en plaatjes over de ogen (hart, ader, zweet, duizelig, blos, denken, wereld;
//     vanzelf bij sommige uitdrukkingen, of /api/uitdrukking?n=..&v=hart&vms=3000)
//   - microfoonstroom: TCP-poort 81 geeft ruwe PCM (16 kHz, 16 bit, mono) aan EEN luisteraar (het pc-brein)
//   - /api/speel (POST, ruwe PCM 16 kHz 16 bit mono, max 12 s): het robotje spreekt het uit; de mond volgt het stemvolume
//   - /api/kijk kent ook pan= en kantel= in graden (zoals SAM), naast x= en y=
// Bord: Waveshare ESP32-S3-LCD-1.85 (SKU 28511, zonder touch). Arduino-core "esp32" van Espressif 4.0.0
//   (dezelfde als SAM), bord "ESP32S3 Dev Module", PSRAM = OPI PSRAM, Flash = 16MB,
//   Partition = "16M Flash (3MB APP/9.9MB FATFS)", USB CDC On Boot = Enabled.
//   Bibliotheek: Adafruit GFX Library.
//
// Overgenomen uit SAM firmware v1.1 (zie ../overdracht-van-SAM): wifi zelf instellen (captive portal),
// draadloos updaten via /update, de http-API, microfoon-opname als WAV, geluidjes in een eigen taak,
// de ogen-motor. Anders dan bij SAM: rond kleurenscherm (scherm.h), PCM5101 voor geluid op I2S-poort 0,
// I2S-microfoon (32 bit, rechts) op poort 1, geen servo's en geen camera: de ogen kijken zelf rond.
//
// Serial (115200, Newline): ? hulp | e <naam> | t toon | p piep | z slapen | l leven | s stijl | g thema | i info | f wifi vergeten

#include <Wire.h>
#include <ESP_I2S.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <HTTPUpdateServer.h>   // updaten via http://praatrobotje.local/update (geen firewall-regel nodig)
#include <Preferences.h>
#include "typen.h"
#include "bord.h"
#include "scherm.h"
#include "gezicht.h"
#include "pagina.h"
#include "updatebeveiliging.h"   // /update alleen met zelfgekozen wachtwoord

#define PR_VERSIE "0.2"
#define PR_NAAM "praatrobotje"

// ---- geluid ----
const int GELUID_RATE = 16000;
const int VOLUME_MAX_AMP = 22900;               // 70 % van 32767: voorzichtig tot de speaker (8 ohm 2 W) gemeten is
const float KIJK_X_MAX = 14.0f, KIJK_Y_MAX = 7.0f;   // oog-eenheden

RondScherm rond;
Ogen ogen(rond);
I2SClass i2s(I2S_NUM_0), mic(I2S_NUM_1);       // zoals de Waveshare-demo: luidspreker poort 0, microfoon poort 1
WebServer server(80);
DNSServer dns;
Preferences prefs;
HTTPUpdateServer webUpdate;

bool schermOk = false, i2sOk = false, micOk = false;
bool instelModus = false;
String ipTekst = "";

bool leven = true, slapen = false, geluidAan = true, micReageren = true;
int volume = 30, helder = 80;
float kijkDoelX = 0, kijkDoelY = 0;
uint32_t volgendeBlik = 0, volgendeKnip = 0, terugNaarRust = 0, laatsteBediening = 0;
volatile uint32_t speeltTot = 0;                 // robotje maakt zelf geluid: microfoon negeren

// ---------------------------------------------------------------- geluid uit (eigen taak)
QueueHandle_t geluidRij;

static void speelSweep(float f1, float f2, int ms, float vorm = 1.0f) {
  int amp = VOLUME_MAX_AMP * volume / 100;
  if (amp <= 0 || !i2sOk) return;
  speeltTot = millis() + ms + 250;
  int16_t buf[512];                              // 256 frames links + rechts
  long totaal = (long)GELUID_RATE * ms / 1000, i = 0;
  float fase = 0;
  while (i < totaal) {
    int n = 0;
    for (; n < 256 && i < totaal; n++, i++) {
      float t = (float)i / totaal;
      float f = f1 + (f2 - f1) * powf(t, vorm);
      float env = 1.0f;
      if (i < 240) env = i / 240.0f;
      if (totaal - i < 240) env = (totaal - i) / 240.0f;
      int16_t s = (int16_t)(amp * env * sinf(fase));
      buf[2 * n] = s; buf[2 * n + 1] = s;
      fase += 2 * PI * f / GELUID_RATE; if (fase > 2 * PI) fase -= 2 * PI;
    }
    i2s.write((uint8_t *)buf, n * 2 * sizeof(int16_t));
  }
}
static void stilte(int ms) {
  int16_t buf[320] = {0};
  long totaal = (long)GELUID_RATE * ms / 1000;
  while (totaal > 0) { int n = min(160L, totaal); i2s.write((uint8_t *)buf, n * 4); totaal -= n; }
}
// spraak van het pc-brein (ruwe PCM in PSRAM); de mond gaat open en dicht op het volume
int16_t *spraakBuf = nullptr;
volatile size_t spraakLen = 0;
size_t spraakOntvangen = 0;
const size_t SPRAAK_MAX = 16000 * 12;          // 12 s
static void speelSpraak() {
  if (!spraakBuf || !spraakLen || !i2sOk) return;
  size_t len = spraakLen;
  speeltTot = millis() + len / 16 + 400;
  float g = volume / 100.0f * (VOLUME_MAX_AMP / 32767.0f);
  static int16_t blok[512];                      // 256 frames links + rechts (16 ms)
  float omhulsel = 0;
  for (size_t i = 0; i < len; i += 256) {
    size_t n = min((size_t)256, len - i);
    double som = 0;
    for (size_t k = 0; k < n; k++) {
      int16_t v = spraakBuf[i + k];
      som += (double)v * v;
      int16_t u = (int16_t)(v * g);
      blok[2 * k] = u; blok[2 * k + 1] = u;
    }
    float niveau = constrain((sqrtf(som / n) - 300.0f) / 4000.0f, 0.0f, 1.0f);   // stemvolume -> mondopening
    omhulsel = niveau > omhulsel ? niveau : omhulsel * 0.8f + niveau * 0.2f;      // snel open, rustig dicht
    ogen.praatNiveau = omhulsel;
    speeltTot = millis() + 400;
    i2s.write((uint8_t *)blok, n * 4);
  }
  ogen.praatNiveau = -1;
  spraakLen = 0;
}
void geluidTaak(void *) {
  Geluid g;
  for (;;) {
    if (xQueueReceive(geluidRij, &g, portMAX_DELAY) != pdTRUE) continue;
    switch (g) {
      case G_PIEP:       speelSweep(1400, 1900, 90); break;
      case G_BLIJ:       speelSweep(900, 1300, 90); stilte(30); speelSweep(1200, 1800, 120); break;
      case G_VRAAG:      speelSweep(800, 1500, 220, 2.0f); break;
      case G_VERDRIETIG: speelSweep(900, 500, 380, 0.6f); break;
      case G_HALLO:      speelSweep(700, 1100, 110); stilte(40); speelSweep(1100, 900, 90); stilte(30); speelSweep(1000, 1600, 140); break;
      case G_VERRAST:    speelSweep(600, 2000, 160, 0.5f); break;
      case G_TOON:       speelSweep(440, 440, 700); break;
      case G_SPRAAK:     speelSpraak(); break;
    }
    stilte(20);
  }
}
void speel(Geluid g) { if (geluidAan && i2sOk) { speeltTot = millis() + 1500; xQueueSend(geluidRij, &g, 0); } }
bool speelNaam(const String &n) {
  if (n == "piep") speel(G_PIEP); else if (n == "blij") speel(G_BLIJ); else if (n == "vraag") speel(G_VRAAG);
  else if (n == "verdrietig") speel(G_VERDRIETIG); else if (n == "hallo") speel(G_HALLO);
  else if (n == "verrast") speel(G_VERRAST); else if (n == "toon") speel(G_TOON); else return false;
  return true;
}

// ---------------------------------------------------------------- microfoonstroom naar het pc-brein (poort 81, zoals SAM v2)
#include <freertos/stream_buffer.h>
StreamBufferHandle_t micStroom = nullptr;
volatile bool micLuisteraar = false;
WiFiServer micServer(81);
void micStroomTaak(void *) {
  static uint8_t blok[1024];
  for (;;) {
    WiFiClient c = micServer.accept();
    if (!c) { vTaskDelay(pdMS_TO_TICKS(100)); continue; }
    c.setNoDelay(true);
    xStreamBufferReset(micStroom);
    micLuisteraar = true;
    while (c.connected()) {
      size_t n = xStreamBufferReceive(micStroom, blok, sizeof(blok), pdMS_TO_TICKS(200));
      if (n && c.write(blok, n) != n) break;
    }
    micLuisteraar = false;
    c.stop();
  }
}

// ---------------------------------------------------------------- microfoon (eigen taak)
volatile float micNiveau = 0, micVloer = 200;
volatile bool micKnal = false, micPraat = false;
int16_t *opBuf = nullptr;
volatile size_t opLen = 0, opMax = 0;
volatile bool opBezig = false;
void micTaak(void *) {
  static int32_t ruw[512];                       // 32 ms bij 16 kHz, 32 bit per monster
  static int16_t buf[512];
  uint32_t luidSinds = 0;
  for (;;) {
    size_t n = mic.readBytes((char *)ruw, sizeof(ruw)) / 4;
    if (n < 64) { vTaskDelay(5); continue; }
    for (size_t i = 0; i < n; i++) {             // zoals de demo: >> 14, dan begrenzen op 16 bit
      int32_t v = ruw[i] >> 14;
      buf[i] = (int16_t)(v > 32767 ? 32767 : (v < -32768 ? -32768 : v));
    }
    if (micLuisteraar && micStroom) xStreamBufferSend(micStroom, buf, n * 2, 0);   // vol = blokje overslaan
    double som = 0, gem = 0;
    for (size_t i = 0; i < n; i++) gem += buf[i];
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
    uint32_t nu = millis();
    if (nu < speeltTot) { luidSinds = 0; continue; }
    if (rms < micVloer * 1.8f) micVloer = micVloer * 0.995f + rms * 0.005f;
    else micVloer = micVloer * 0.9995f + rms * 0.0005f;
    if (micVloer < 30) micVloer = 30;
    if (rms > micVloer * 10 && rms > 1500) micKnal = true;
    if (rms > micVloer * 2.5f) { if (!luidSinds) luidSinds = nu; if (nu - luidSinds > 350) micPraat = true; }
    else luidSinds = 0;
  }
}

// ---------------------------------------------------------------- uitdrukking, kijken, slapen
bool bekendeUitdrukking(const String &e) {
  for (int i = 0; i < AANTAL_UITDRUKKINGEN; i++) if (e == UITDRUKKINGEN[i]) return true;
  return false;
}
void zetUitdrukking(const String &e, uint32_t duurMs = 0) {
  if (!bekendeUitdrukking(e)) return;
  ogen.zet(e);
  terugNaarRust = duurMs ? millis() + duurMs : 0;
}
void kijkNaar(float x, float y) {                // -1..1
  kijkDoelX = constrain(x, -1.0f, 1.0f) * KIJK_X_MAX;
  kijkDoelY = constrain(y, -1.0f, 1.0f) * KIJK_Y_MAX;
}
void gaSlapen(bool aan) {
  slapen = aan;
  if (aan) {
    zetUitdrukking("slapen"); ogen.zzz = true;
    kijkNaar(0, 0.5f);
    rond.helderheid(helder / 5);
  } else {
    ogen.zzz = false;
    rond.helderheid(helder);
    zetUitdrukking("verrast", 600);
    kijkNaar(0, 0);
    speel(G_HALLO);
  }
}

// ---------------------------------------------------------------- leven (zonder servo's: alleen de ogen bewegen)
void leef(uint32_t nu) {
  if (nu >= volgendeKnip) {
    if (!slapen) ogen.knipper();
    volgendeKnip = nu + random(2200, 6500);
    if (!slapen && random(100) < 15) volgendeKnip = nu + 260;
  }
  if (terugNaarRust && nu >= terugNaarRust) { terugNaarRust = 0; if (!slapen) ogen.zet("rust"); }

  if (micKnal) {
    micKnal = false;
    if (micReageren) {
      if (slapen) gaSlapen(false);
      else if (nu - laatsteBediening > 3000) { zetUitdrukking("verrast", 1200); kijkNaar(kijkDoelX / KIJK_X_MAX, -0.6f); ogen.knipper(); }
      volgendeBlik = nu + 2500;
    }
  }
  if (micPraat) {
    micPraat = false;
    if (micReageren && !slapen && nu - laatsteBediening > 3000) {
      if (ogen.uitdrukking != "luisteren") zetUitdrukking("luisteren", 1500); else terugNaarRust = nu + 1500;
      kijkNaar(0, 0);
      volgendeBlik = nu + 2500;
    }
  }
  if (slapen || !leven || nu - laatsteBediening < 20000) return;
  if (nu >= volgendeBlik) {
    int r = random(100);
    if (r < 55)      kijkNaar(random(-100, 101) / 100.0f, random(-80, 71) / 100.0f);
    else if (r < 80) kijkNaar(0, 0);
    else             kijkNaar(kijkDoelX / KIJK_X_MAX + random(-20, 21) / 100.0f, kijkDoelY / KIJK_Y_MAX + random(-20, 21) / 100.0f);
    if (random(100) < 12) zetUitdrukking("nieuwsgierig", 1800);
    volgendeBlik = nu + random(1800, 6000);
  }
}

// ---------------------------------------------------------------- web
String jb(bool b) { return b ? "true" : "false"; }
String statusJson() {
  char id[12]; snprintf(id, sizeof(id), "%08lX", (unsigned long)rond.paneelId);
  String s = "{";
  s += "\"versie\":\"" PR_VERSIE "\",";
  s += "\"uitdrukking\":\"" + ogen.uitdrukking + "\",";
  s += "\"kijkX\":" + String(kijkDoelX / KIJK_X_MAX, 2) + ",\"kijkY\":" + String(kijkDoelY / KIJK_Y_MAX, 2) + ",";
  s += "\"leven\":" + jb(leven) + ",\"slapen\":" + jb(slapen) + ",\"geluid\":" + jb(geluidAan) + ",\"volume\":" + String(volume) + ",";
  s += "\"helder\":" + String(helder) + ",\"micReageren\":" + jb(micReageren) + ",";
  s += "\"mond\":" + jb(ogen.mond) + ",\"glans\":" + jb(ogen.glans) + ",\"ademen\":" + jb(ogen.ademen) + ",";
  s += "\"thema\":" + String(ogen.thema) + ",\"themas\":[";
  for (int i = 0; i < AANTAL_THEMAS; i++) { if (i) s += ","; s += "\""; s += THEMAS[i].naam; s += "\""; }
  s += "],\"stijl\":" + String(ogen.stijl) + ",\"stijlen\":[";
  for (int i = 0; i <= AANTAL_STIJLEN; i++) { if (i) s += ","; s += "\""; s += Ogen::stijlNaam(i); s += "\""; }
  s += "],\"symbool\":\"" + String(ogen.symbool >= 0 ? SYMBOOL_NAAM[ogen.symbool] : "") + "\",\"symbolen\":[";
  for (int i = 0; i < AANTAL_SYMBOLEN; i++) { if (i) s += ","; s += "\""; s += SYMBOOL_NAAM[i]; s += "\""; }
  s += "],";
  s += "\"scherm\":" + jb(schermOk) + ",\"paneel\":\"" + String(id) + "\",\"i2s\":" + jb(i2sOk) + ",\"mic\":" + jb(micOk) + ",\"psram\":" + jb(psramFound()) + ",";
  s += "\"micNiveau\":" + String((int)micNiveau) + ",\"micVloer\":" + String((int)micVloer) + ",";
  s += "\"wifi\":\"" + WiFi.SSID() + "\",\"ip\":\"" + ipTekst + "\",\"rssi\":" + String(WiFi.RSSI()) + ",";
  s += "\"uitdrukkingen\":[";
  for (int i = 0; i < AANTAL_UITDRUKKINGEN; i++) { if (i) s += ","; s += "\""; s += UITDRUKKINGEN[i]; s += "\""; }
  s += "]}";
  return s;
}
void ok() { server.send(200, "application/json", statusJson()); }
void bediend() { laatsteBediening = millis(); }

void stuurOpname() {
  if (!micOk) { server.send(503, "text/plain", "geen microfoon"); return; }
  int sec = constrain(server.hasArg("s") ? server.arg("s").toInt() : 4, 1, 8);
  size_t maxS = (size_t)16000 * sec;
  if (!opBuf) opBuf = (int16_t *)ps_malloc(16000 * 8 * 2);
  if (!opBuf) { server.send(500, "text/plain", "geen geheugen"); return; }
  bediend();
  zetUitdrukking("luisteren");
  opLen = 0; opMax = maxS; opBezig = true;
  uint32_t t0 = millis();
  while (opBezig && millis() - t0 < (uint32_t)sec * 1000 + 1500) delay(20);
  opBezig = false;
  zetUitdrukking("rust");
  size_t n = opLen;
  int piek = 1;
  for (size_t i = 0; i < n; i++) piek = max(piek, abs((int)opBuf[i]));
  float g = min(40.0f, 23000.0f / piek);
  for (size_t i = 0; i < n; i++) opBuf[i] = (int16_t)constrain(opBuf[i] * g, -32767.0f, 32767.0f);
  uint8_t h[44];
  uint32_t data = n * 2, rate = 16000, byteRate = 32000;
  memcpy(h, "RIFF", 4); uint32_t riff = 36 + data; memcpy(h + 4, &riff, 4); memcpy(h + 8, "WAVEfmt ", 8);
  uint32_t fmtLen = 16; uint16_t pcm = 1, ch = 1, align = 2, bits = 16;
  memcpy(h + 16, &fmtLen, 4); memcpy(h + 20, &pcm, 2); memcpy(h + 22, &ch, 2); memcpy(h + 24, &rate, 4);
  memcpy(h + 28, &byteRate, 4); memcpy(h + 32, &align, 2); memcpy(h + 34, &bits, 2); memcpy(h + 36, "data", 4); memcpy(h + 40, &data, 4);
  WiFiClient c = server.client();
  c.print("HTTP/1.1 200 OK\r\nContent-Type: audio/wav\r\nCache-Control: no-store\r\nContent-Length: ");
  c.print(44 + data); c.print("\r\nConnection: close\r\n\r\n");
  c.write(h, 44);
  const uint8_t *p = (const uint8_t *)opBuf; size_t over = data;
  while (over) { size_t k = min((size_t)4096, over); c.write(p, k); p += k; over -= k; }
  c.stop();
}

void webRoutes() {
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", instelModus ? INSTEL_HTML : BEDIENING_HTML); });
  server.on("/api/status", HTTP_GET, ok);
  server.on("/test", HTTP_GET, []() { server.send_P(200, "text/html", TEST_HTML); });
  server.on("/opname.wav", HTTP_GET, stuurOpname);
  server.on("/api/uitdrukking", HTTP_GET, []() {
    bediend(); String n = server.arg("n");
    if (slapen && n != "slapen") gaSlapen(false);
    zetUitdrukking(n, server.hasArg("ms") ? server.arg("ms").toInt() : 0);
    if (server.hasArg("v")) ogen.zetVersiering(server.arg("v"), server.hasArg("vms") ? server.arg("vms").toInt() : 3000);   // 0.2
    ok();
  });
  server.on("/api/symbool", HTTP_GET, []() {      // 19-12: n=<naam> (hart, laden, praten ...) of n=uit; ms=0 = blijft staan
    bediend();
    String n = server.arg("n");
    int i = Ogen::symboolNr(n);
    if (i < 0 && n != "uit" && n.length()) { server.send(400, "text/plain", "onbekend symbool"); return; }
    ogen.zetSymbool(i, server.hasArg("ms") ? server.arg("ms").toInt() : 4000);
    ok();
  });
  server.on("/api/kijk", HTTP_GET, []() {         // x en y van -1 tot 1, of pan/kantel in graden (zoals SAM)
    bediend(); if (slapen) gaSlapen(false);
    if (server.hasArg("pan") || server.hasArg("kantel"))
      kijkNaar(server.arg("pan").toFloat() / 45.0f, -server.arg("kantel").toFloat() / 25.0f);   // kantel + = omhoog
    else kijkNaar(server.arg("x").toFloat(), server.arg("y").toFloat());
    ok();
  });
  server.on("/api/speel", HTTP_POST, []() {
    if (!i2sOk || !spraakBuf) { server.send(503, "text/plain", "geen geluid"); return; }
    Geluid g = G_SPRAAK; xQueueSend(geluidRij, &g, 0);
    server.send(200, "text/plain", String(spraakOntvangen));
  }, []() {
    HTTPRaw &r = server.raw();
    if (r.status == RAW_START) spraakOntvangen = 0;
    else if (r.status == RAW_WRITE && spraakBuf) {
      size_t past = min(r.currentSize, SPRAAK_MAX * 2 - spraakOntvangen);
      memcpy((uint8_t *)spraakBuf + spraakOntvangen, r.buf, past); spraakOntvangen += past;
    } else if (r.status == RAW_END) spraakLen = spraakOntvangen / 2;
  });
  server.on("/api/praat", HTTP_GET, []() {        // mondopening 0..1 van het pc-brein, -1 = vanzelf
    ogen.praatNiveau = server.hasArg("n") ? server.arg("n").toFloat() : -1; ok();
  });
  server.on("/api/geluid", HTTP_GET, []() { bediend(); speelNaam(server.arg("n")); ok(); });
  server.on("/api/knipper", HTTP_GET, []() { bediend(); ogen.knipper(); ok(); });
  server.on("/api/instelling", HTTP_GET, []() {
    auto b = [](const char *k, bool &v) { if (server.hasArg(k)) { v = server.arg(k) == "1"; prefs.putBool(k, v); } };
    b("leven", leven); b("geluid", geluidAan); b("micReageren", micReageren);
    if (server.hasArg("mond")) { ogen.mond = server.arg("mond") == "1"; prefs.putBool("mond", ogen.mond); }
    if (server.hasArg("ademen")) { ogen.ademen = server.arg("ademen") == "1"; prefs.putBool("ademen", ogen.ademen); }
    if (server.hasArg("glans")) { ogen.glans = server.arg("glans") == "1"; prefs.putBool("glans", ogen.glans); }
    if (server.hasArg("stijl")) { ogen.zetStijl(server.arg("stijl").toInt()); prefs.putInt("stijl", ogen.stijl); }
    if (server.hasArg("thema")) { ogen.zetThema(server.arg("thema").toInt()); prefs.putInt("thema", ogen.thema); ogen.knipper(); }
    if (server.hasArg("volume")) { volume = constrain(server.arg("volume").toInt(), 0, 100); prefs.putInt("volume", volume); }
    if (server.hasArg("helder")) { helder = constrain(server.arg("helder").toInt(), 5, 100); prefs.putInt("helder", helder); if (!slapen) rond.helderheid(helder); }
    if (server.hasArg("slapen")) gaSlapen(server.arg("slapen") == "1");
    ok();
  });
  server.on("/api/wifi", HTTP_POST, []() {
    String ssid = server.arg("ssid"), pw = server.arg("pw");
    if (ssid.length() == 0) { server.send(400, "text/plain", "geen wifi-naam"); return; }
    prefs.putString("ssid", ssid); prefs.putString("pw", pw);
    server.send(200, "text/html; charset=utf-8",
                "<meta name=viewport content='width=device-width'><body style='font-family:sans-serif;background:#111;color:#eee;padding:20px'>"
                "<h2>Opgeslagen</h2><p>Het robotje start opnieuw en verbindt met <b>" + ssid + "</b>.<br>"
                "Verbind je telefoon weer met je eigen wifi en ga naar <b>http://" PR_NAAM ".local</b><br>"
                "(of het IP-adres dat op het scherm staat).</p></body>");
    delay(1500); ESP.restart();
  });
  server.on("/api/wifi-vergeten", HTTP_GET, []() {
    prefs.remove("ssid"); prefs.remove("pw");
    server.send(200, "text/plain", "wifi vergeten, het robotje start opnieuw in instelmodus");
    delay(800); ESP.restart();
  });
  server.onNotFound([]() {
    if (instelModus) { server.sendHeader("Location", "http://192.168.4.1/"); server.send(302); }
    else server.send(404, "text/plain", "niet gevonden");
  });
}

// tekst midden op het ronde scherm
void toonOpScherm(const String &r1, const String &r2, const String &r3 = "") {
  if (!schermOk) return;
  Doek &d = *rond.doek;
  d.fillScreen(rgb(0x14, 0x12, 0x1c));
  d.setTextWrap(false);
  auto midden = [&d](const String &t, int y, int maat, uint16_t kleur) {
    d.setTextSize(maat); d.setTextColor(kleur);
    d.setCursor(180 - (int)t.length() * 3 * maat, y); d.print(t);
  };
  midden(r1, 120, 3, rgb(0xe8, 0xb6, 0x4c));
  midden(r2, 175, 2, rgb(0xee, 0xee, 0xee));
  midden(r3, 210, 2, rgb(0xaa, 0xaa, 0xaa));
  rond.toon();
}

void startWifi() {
  String ssid = prefs.getString("ssid", ""), pw = prefs.getString("pw", "");
  WiFi.setHostname(PR_NAAM);
  if (ssid.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), pw.c_str());
    toonOpScherm("Praatrobotje", "wifi: " + ssid, "verbinden...");
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);
  }
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setSleep(false);
    ipTekst = WiFi.localIP().toString();
    MDNS.begin(PR_NAAM);
    MDNS.addService("http", "tcp", 80);
    Serial.printf("wifi OK: %s  ->  http://" PR_NAAM ".local  of  http://%s\n", ssid.c_str(), ipTekst.c_str());
    toonOpScherm("Praatrobotje", PR_NAAM ".local", ipTekst);
    delay(2500);
  } else {
    instelModus = true;
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);
    WiFi.softAP("Praatrobotje-instellen");
    delay(200);
    dns.start(53, "*", WiFi.softAPIP());
    ipTekst = WiFi.softAPIP().toString();
    Serial.println("geen wifi: instelmodus, verbind met 'Praatrobotje-instellen' en ga naar http://192.168.4.1");
    toonOpScherm("Instellen", "wifi: Praatrobotje-", "instellen, 192.168.4.1");
    delay(4000);
  }
  webRoutes();
  if (!instelModus) beveiligUpdate(server, webUpdate, prefs);
  server.begin();
}

// ---------------------------------------------------------------- BOOT-knop: kort = blij, 5 s = wifi vergeten
void knop(uint32_t nu) {
  static uint32_t neer = 0;
  bool in = digitalRead(PIN_BOOT) == LOW;
  if (in && !neer) neer = nu;
  if (!in && neer) {
    uint32_t duur = nu - neer; neer = 0;
    if (duur > 40 && duur < 1500) { bediend(); if (slapen) gaSlapen(false); else { zetUitdrukking("blij", 1500); speel(G_BLIJ); } }
  }
  if (in && neer && nu - neer > 5000) {
    toonOpScherm("Wifi vergeten", "start opnieuw", "");
    prefs.remove("ssid"); prefs.remove("pw"); delay(800); ESP.restart();
  }
}

// ---------------------------------------------------------------- serial
void hulp() {
  Serial.println(F("\n--- Praatrobotje firmware v" PR_VERSIE " ---"));
  Serial.println(F("e <naam> | t toon | p piep | z slapen | l leven | s stijl | g thema | i info | f wifi vergeten"));
  Serial.println(statusJson());
}
void serieel() {
  if (!Serial.available()) return;
  String r = Serial.readStringUntil('\n'); r.trim();
  if (!r.length()) return;
  char c = r[0];
  bediend();
  if (c == 'e' && r.length() > 2) { String n = r.substring(2); if (bekendeUitdrukking(n)) zetUitdrukking(n); else Serial.println("onbekend: " + n); }
  else if (c == 't') speel(G_TOON);
  else if (c == 'p') speel(G_PIEP);
  else if (c == 'z') gaSlapen(!slapen);
  else if (c == 'l') { leven = !leven; Serial.printf("leven %s\n", leven ? "aan" : "uit"); }
  else if (c == 's') { ogen.zetStijl((ogen.stijl + 1) % (AANTAL_STIJLEN + 1)); Serial.printf("stijl %s\n", Ogen::stijlNaam(ogen.stijl)); }
  else if (c == 'g') { ogen.zetThema((ogen.thema + 1) % AANTAL_THEMAS); Serial.printf("thema %s\n", THEMAS[ogen.thema].naam); }
  else if (c == 'f') { prefs.remove("ssid"); prefs.remove("pw"); Serial.println("wifi vergeten"); delay(300); ESP.restart(); }
  else hulp();
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  delay(300);
  randomSeed(esp_random());
  pinMode(PIN_BOOT, INPUT_PULLUP);
  prefs.begin(PR_NAAM, false);
  volume = prefs.getInt("volume", 30);
  helder = prefs.getInt("helder", 80);
  geluidAan = prefs.getBool("geluid", true);
  leven = prefs.getBool("leven", true);
  micReageren = prefs.getBool("micReageren", true);
  ogen.mond = prefs.getBool("mond", true);
  ogen.glans = prefs.getBool("glans", true);
  ogen.ademen = prefs.getBool("ademen", true);
  ogen.zetThema(prefs.getInt("thema", 0));
  ogen.zetStijl(prefs.getInt("stijl", 0));

  schermOk = rond.begin();
  if (schermOk) rond.helderheid(helder);

  // luidspreker (PCM5101) op poort 0, stereo: elk monster links en rechts
  i2s.setPins(PIN_SPK_BCLK, PIN_SPK_LRCK, PIN_SPK_DOUT);
  i2sOk = i2s.begin(I2S_MODE_STD, GELUID_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO);
  // microfoon op poort 1: 32 bit, mono, rechter kanaal (zoals de demo)
  mic.setPins(PIN_MIC_SCK, PIN_MIC_WS, -1, PIN_MIC_SD);
  micOk = mic.begin(I2S_MODE_STD, 16000, I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO, I2S_STD_SLOT_RIGHT);
  geluidRij = xQueueCreate(6, sizeof(Geluid));
  spraakBuf = (int16_t *)ps_malloc(SPRAAK_MAX * 2);
  micStroom = xStreamBufferCreate(16000 * 2, 1024);   // 1 s buffer
  xTaskCreatePinnedToCore(geluidTaak, "geluid", 4096, nullptr, 3, nullptr, 0);
  if (micOk) xTaskCreatePinnedToCore(micTaak, "mic", 4096, nullptr, 2, nullptr, 0);

  Serial.printf("Praatrobotje v%s  SCHERM %s (paneel %08lX%s)  I2S %s  MIC %s  PSRAM %s\n", PR_VERSIE,
                schermOk ? "OK" : "NIET", (unsigned long)rond.paneelId, rond.nieuweTabelPast() ? "" : ", ANDER ID: init-tabel controleren",
                i2sOk ? "OK" : "NIET", micOk ? "OK" : "NIET", psramFound() ? "OK" : "NIET");
  startWifi();
  if (!instelModus) { micServer.begin(); xTaskCreatePinnedToCore(micStroomTaak, "micstroom", 4096, nullptr, 1, nullptr, 0); }

  ogen.zet("verrast"); terugNaarRust = millis() + 900;
  speel(G_HALLO);
  volgendeKnip = millis() + 1500; volgendeBlik = millis() + 3000;
}

void loop() {
  static uint32_t vorigeTik = millis();
  uint32_t nu = millis();

  server.handleClient();
  if (instelModus) dns.processNextRequest();
  serieel();
  knop(nu);

  if (nu - vorigeTik >= 33) {                    // ~30 keer per seconde: ogen bijwerken en tekenen
    vorigeTik = nu;
    leef(nu);
    ogen.kijkX += (kijkDoelX - ogen.kijkX) * 0.18f;
    ogen.kijkY += (kijkDoelY - ogen.kijkY) * 0.18f;
    if (schermOk) { ogen.teken(); rond.toon(); }
  }
  delay(1);
}
