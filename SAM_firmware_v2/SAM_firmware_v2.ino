// SAM firmware v2.0 - v1.1 + koppeling met het pc-brein (praten):
//   - microfoonstroom: TCP-poort 81 geeft ruwe PCM (16 kHz, 16 bit, mono) aan EEN luisteraar (het pc-brein)
//   - /api/speel (POST, ruwe PCM 16 kHz 16 bit mono, max 12 s): SAM spreekt het uit via zijn eigen speaker
//   - het brein stuurt de ogen met de bestaande /api/uitdrukking, /api/kijk enz.
// (v1.1-beschrijving hieronder)
// SAM firmware v1.1 - v1 (ogen, leven, wifi, OTA) + camera en microfoon.
// Bord: Seeed XIAO ESP32S3 Sense, PSRAM = OPI aan.
//   PCA9685 0x40 op D4/D5 en OLED 0x3C op D6/D7 delen EEN I2C-poort (pinnen worden omgeschakeld),
//   zodat de tweede poort vrij is voor de camera (SCCB op GPIO 39/40).
//   I2S-versterker: LRC D0, BCLK D1, DIN D2.  Microfoon (Sense, PDM): CLK GPIO42, DATA GPIO41.
//
// Nieuw in 1.1:
//   - Camera: live beeld op de webpagina; SAM kijkt naar beweging (als hij zelf stil staat).
//   - Microfoon: hard geluid -> schrikt en kijkt op; praten -> stand "luisteren" en kijkt vooruit.
//   - Webpagina: camerabeeld, geluidsmeter, camera spiegelen/omkeren.
//
// Serial (115200, Newline): ? hulp | e <naam> | a/d pan | w/x kantel | m midden | t toon | p piep
//                           z slapen | l leven | c camera volgen aan/uit | i info | f wifi vergeten

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Adafruit_PWMServoDriver.h>
#include <ESP_I2S.h>
#include "driver/gpio.h"
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <HTTPUpdateServer.h>   // updaten via http://sam.local/update (geen firewall-regel nodig)
#include <Preferences.h>
#include "esp_camera.h"
#include "img_converters.h"
#include "typen.h"
#include "ogen.h"
#include "pagina.h"

#define SAM_VERSIE "2.5"

// ---- pinnen ----
const int PIN_PCA_SDA = D4, PIN_PCA_SCL = D5;
const int PIN_OLED_SDA = D6, PIN_OLED_SCL = D7;
const int PIN_I2S_LRC = D0, PIN_I2S_BCLK = D1, PIN_I2S_DIN = D2;
const int PIN_MIC_CLK = 42, PIN_MIC_DATA = 41;

// ---- servo's ----
const uint8_t KANAAL_PAN = 0, KANAAL_KANTEL = 1;
const float US_PER_GRAAD = 10.0f;
const float PAN_MIN = -45, PAN_MAX = 45;
const float KANTEL_MIN = -20, KANTEL_MAX = 30;   // logisch: + = omhoog
const float KANTEL_TEKEN = -1.0f;              // 2.2i: kantelservo zit gespiegeld (servo - = kop omhoog); servo blijft binnen -30..20
const float MAX_SNELHEID = 90.0f;               // graden per seconde
const float KIJK_TEKEN = 1.0f;

// ---- camera ----
const float CAM_HOEK_H = 66.0f, CAM_HOEK_V = 50.0f;  // beeldhoek OV2640/OV3660 ongeveer

// ---- geluid ----
const int GELUID_RATE = 16000;
const int VOLUME_MAX_AMP = 27850;               // 85 % van 32767 (X3: zekering)
const bool VERSTERKER_UIT = false;              // 17-12: nieuwe versterker aangesloten (15-12: oude was defect)

Adafruit_SSD1306 oled(128, 64, &Wire, -1);
Adafruit_PWMServoDriver pca(0x40, Wire);
I2SClass i2s(I2S_NUM_1), mic(I2S_NUM_0);   // PDM-microfoon kan alleen op poort 0; versterker dus vast op poort 1
Ogen ogen(oled);
WebServer server(80);
DNSServer dns;
Preferences prefs;
HTTPUpdateServer webUpdate;

bool oledOk = false, pcaOk = false, i2sOk = false, camOk = false, micOk = false;
bool instelModus = false;
String ipTekst = "";

float pan = 0, kantel = 0, doelPan = 0, doelKantel = 0, trimPan = 0, trimKantel = 0;
bool servosAan = false, leven = true, slapen = false, geluidAan = true;
bool kalibreren = false, piepjes = false;     // 18-12: kalibreerstand (stil in het midden, ook na opstarten); piepjes standaard uit (SAM praat)
bool camVolgen = true, micReageren = true, camSpiegel = false, camOmkeren = false;
int volume = 30;
uint32_t oogDriftTijd = 0;                 // 2.2: ogen dwalen af en toe een beetje af zonder dat de kop beweegt
float oogDriftX = 0, oogDriftY = 0, oogDriftDoelX = 0, oogDriftDoelY = 0;
uint32_t praatKnik = 0, blikTerug = 0;      // 2.1: bewegen tijdens praten, snel opzij kijken en terug
float praatPan = 0, praatKantel = 0, blikPan = 0, blikKantel = 0;
int helder = 100;                          // 2.1: helderheid oogjes in %
void zetHelder(int p);
uint32_t volgendeBlik = 0, volgendeKnip = 0, volgendePiep = 0, terugNaarRust = 0, laatsteBediening = 0;
volatile uint32_t laatsteBeweging = 0;          // servo's bewogen: camera en microfoon even negeren
volatile uint32_t speeltTot = 0;                 // SAM maakt zelf geluid: microfoon negeren

// ---------------------------------------------------------------- I2C: een poort, twee pinparen

Bus huidigeBus = BUS_GEEN;
void bus(Bus b) {
  if (b == huidigeBus) return;
  if (huidigeBus != BUS_GEEN) Wire.end();
  if (b == BUS_PCA) Wire.begin(PIN_PCA_SDA, PIN_PCA_SCL, 400000);
  else Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL, 400000);
  huidigeBus = b;
}
bool aanwezig(uint8_t a) { Wire.beginTransmission(a); return Wire.endTransmission() == 0; }
void scherm() { if (oledOk) { bus(BUS_OLED); oled.display(); } }

// ---------------------------------------------------------------- geluid uit (eigen taak)

QueueHandle_t geluidRij;

static void speelSweep(float f1, float f2, int ms, float vorm = 1.0f) {
  int amp = VOLUME_MAX_AMP * volume / 100;
  if (amp <= 0 || !i2sOk) return;
  speeltTot = millis() + ms + 250;
  int16_t buf[256];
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
      buf[n] = (int16_t)(amp * env * sinf(fase));
      fase += 2 * PI * f / GELUID_RATE; if (fase > 2 * PI) fase -= 2 * PI;
    }
    i2s.write((uint8_t *)buf, n * sizeof(int16_t));
  }
}
static void stilte(int ms) {
  int16_t buf[160] = {0};
  long totaal = (long)GELUID_RATE * ms / 1000;
  while (totaal > 0) { int n = min(160L, totaal); i2s.write((uint8_t *)buf, n * 2); totaal -= n; }
}
// spraak van het pc-brein (ruwe PCM 16 kHz in PSRAM)
// 2.3: ringbuffer van 12 s. /api/speel begint opnieuw, /api/speel?erbij=1 vult aan terwijl hij al praat
// (Gemini Live stuurt het antwoord in stukjes: zo begint SAM meteen te praten in plaats van na de hele zin).
const size_t SPRAAK_BYTES = 16000 * 12 * 2;
uint8_t *spraakBuf = nullptr;
volatile size_t spraakSchrijf = 0, spraakLees = 0;
volatile bool spraakBezig = false;                     // afspelen loopt al (of staat in de rij): niet nog eens in de rij zetten      // oplopende tellers in bytes; plek in de ring = teller % SPRAAK_BYTES
static void speelSpraak() {
  if (!spraakBuf || !i2sOk) return;
  float g = volume / 100.0f * (VOLUME_MAX_AMP / 32767.0f);
  static int16_t blok[256];
  uint32_t leegSinds = 0;
  for (;;) {
    size_t klaar = (spraakSchrijf & ~(size_t)1) - spraakLees;
    if (klaar == 0) {                                  // even niets: kort wachten op het volgende stukje, dan stoppen
      if (!leegSinds) leegSinds = millis();
      if (millis() - leegSinds > 350) break;
      stilte(10);
      continue;
    }
    leegSinds = 0;
    size_t n = min((size_t)512, klaar);
    for (size_t k = 0; k < n / 2; k++) {
      size_t p = (spraakLees + k * 2) % SPRAAK_BYTES;
      int16_t v = (int16_t)(spraakBuf[p] | (spraakBuf[(p + 1) % SPRAAK_BYTES] << 8));
      blok[k] = (int16_t)(v * g);
    }
    spraakLees += n;
    speeltTot = millis() + klaar / 32 + 400;
    i2s.write((uint8_t *)blok, n);
  }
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
      case G_SPRAAK:
        do { speelSpraak(); spraakBezig = false; }
        while ((spraakSchrijf & ~(size_t)1) != spraakLees && (spraakBezig = true));   // net nog een stukje binnengekomen
        break;
    }
    stilte(20);
  }
}
void speelAltijd(Geluid g) { if (geluidAan && i2sOk) { speeltTot = millis() + 1500; xQueueSend(geluidRij, &g, 0); } }
void speel(Geluid g) { if (piepjes || g == G_SPRAAK) speelAltijd(g); }   // 18-12: piepjes alleen als ze aan staan
bool speelNaam(const String &n) {
  if (n == "piep") speelAltijd(G_PIEP); else if (n == "blij") speelAltijd(G_BLIJ); else if (n == "vraag") speelAltijd(G_VRAAG);
  else if (n == "verdrietig") speelAltijd(G_VERDRIETIG); else if (n == "hallo") speelAltijd(G_HALLO);
  else if (n == "verrast") speelAltijd(G_VERRAST); else if (n == "toon") speelAltijd(G_TOON); else return false;
  return true;
}

// ---------------------------------------------------------------- microfoon (eigen taak)
volatile float micNiveau = 0, micVloer = 200, micPiek = 0;   // RMS van het laatste blokje en het achtergrondniveau
volatile bool micKnal = false, micPraat = false, micDreun = false;
uint32_t klapTerug = 0, klapLaatst = 0; int klappen = 0;
// microfoonstroom naar het pc-brein (poort 81)
#include <freertos/stream_buffer.h>
StreamBufferHandle_t micStroom = nullptr;
volatile bool micLuisteraar = false;
WiFiServer micServer(81);
void micStroomTaak(void *) {
  static uint8_t blok[1024];
  for (;;) {
    WiFiClient c = micServer.available();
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

// opname voor de testpagina: de mic-taak schrijft mee in dit buffer (PSRAM)
int16_t *opBuf = nullptr;
volatile size_t opLen = 0, opMax = 0;
volatile bool opBezig = false;
void micTaak(void *) {
  static int16_t buf[512];                       // 32 ms bij 16 kHz
  uint32_t luidSinds = 0;
  for (;;) {
    size_t n = mic.readBytes((char *)buf, sizeof(buf)) / 2;
    if (n < 64) { vTaskDelay(5); continue; }
    double som = 0, gem = 0;
    for (size_t i = 0; i < n; i++) gem += buf[i];
    gem /= n;                                    // DC eraf
    for (size_t i = 0; i < n; i++) { double v = buf[i] - gem; som += v * v; }
    float rms = sqrtf(som / n);
    micNiveau = rms;
    if (rms > micPiek) micPiek = rms;            // 2.2: hoogste niveau sinds de laatste status (om drempels af te stellen)
    if (micLuisteraar && micStroom) xStreamBufferSend(micStroom, buf, n * 2, 0);   // vol = blokje overslaan
    if (opBezig && opBuf) {
      size_t k = min(n, opMax - opLen);
      for (size_t i = 0; i < k; i++) opBuf[opLen + i] = buf[i] - (int16_t)gem;
      opLen += k;
      if (opLen >= opMax) opBezig = false;
    }
    uint32_t nu = millis();
    bool doof = nu < speeltTot || nu - laatsteBeweging < 400;   // eigen geluid of servogeluid
    if (doof) { luidSinds = 0; continue; }
    if (rms < micVloer * 1.8f) micVloer = micVloer * 0.995f + rms * 0.005f;   // achtergrond langzaam volgen
    else micVloer = micVloer * 0.9995f + rms * 0.0005f;
    if (micVloer < 30) micVloer = 30;
    if (rms > micVloer * 15 && rms > 600) micKnal = true;                      // klap, deur (gemeten 17-12: praten <= 405, klappen 750-1150)
    if (rms > micVloer * 30 && rms > 1100) micDreun = true;                    // 2.2: harde knal -> meteen een klap (17-12: klappen 750-2001)
    if (rms > micVloer * 2.5f) { if (!luidSinds) luidSinds = nu; if (nu - luidSinds > 350) micPraat = true; }
    else luidSinds = 0;
  }
}

// ---------------------------------------------------------------- camera (eigen taak: beweging zoeken)
volatile bool camBeweging = false;
uint32_t laatsteGezicht = 0;                      // pc-brein zag een gezicht (v2: /api/gezicht)
volatile float camDx = 0, camDy = 0;            // -1..1, plek van de beweging in beeld
volatile int camBlokken = 0;
SemaphoreHandle_t camSlot;

bool startCamera() {
  camera_config_t c = {};
  c.ledc_channel = LEDC_CHANNEL_0; c.ledc_timer = LEDC_TIMER_0;
  c.pin_d0 = 15; c.pin_d1 = 17; c.pin_d2 = 18; c.pin_d3 = 16; c.pin_d4 = 14; c.pin_d5 = 12; c.pin_d6 = 11; c.pin_d7 = 48;
  c.pin_xclk = 10; c.pin_pclk = 13; c.pin_vsync = 38; c.pin_href = 47;
  c.pin_sccb_sda = 40; c.pin_sccb_scl = 39; c.sccb_i2c_port = 1;
  c.pin_pwdn = -1; c.pin_reset = -1;
  c.xclk_freq_hz = 20000000;
  c.pixel_format = PIXFORMAT_GRAYSCALE;
  c.frame_size = FRAMESIZE_QVGA;               // 320 x 240
  c.fb_count = 2;
  c.fb_location = psramFound() ? CAMERA_FB_IN_PSRAM : CAMERA_FB_IN_DRAM;
  c.grab_mode = CAMERA_GRAB_LATEST;
  if (!psramFound()) c.fb_count = 1;
  if (esp_camera_init(&c) != ESP_OK) return false;
  sensor_t *s = esp_camera_sensor_get();
  if (s) { s->set_hmirror(s, camSpiegel); s->set_vflip(s, camOmkeren); }
  return true;
}
void camTaak(void *) {
  const int BW = 32, BH = 24;                    // 10 x 10 pixels per blok
  static uint8_t vorig[BW * BH], nu8[BW * BH];
  bool heeftVorig = false;
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(120));
    if (!camOk) continue;
    if (xSemaphoreTake(camSlot, pdMS_TO_TICKS(200)) != pdTRUE) continue;
    camera_fb_t *fb = esp_camera_fb_get();
    if (!fb) { xSemaphoreGive(camSlot); continue; }
    if (fb->width == 320 && fb->height == 240) {
      for (int by = 0; by < BH; by++)
        for (int bx = 0; bx < BW; bx++) {
          uint32_t s = 0;
          for (int y = 0; y < 10; y += 2) { const uint8_t *r = fb->buf + (by * 10 + y) * 320 + bx * 10; for (int x = 0; x < 10; x += 2) s += r[x]; }
          nu8[by * BW + bx] = s / 25;
        }
    }
    esp_camera_fb_return(fb);
    xSemaphoreGive(camSlot);
    uint32_t t = millis();
    bool stil = t - laatsteBeweging > 450;       // eigen kop bewoog: heel het beeld verschuift
    if (heeftVorig && stil) {
      int teller = 0; float sx = 0, sy = 0;
      for (int i = 0; i < BW * BH; i++) {
        if (abs((int)nu8[i] - (int)vorig[i]) > 18) { teller++; sx += i % BW; sy += i / BW; }
      }
      camBlokken = teller;
      if (teller >= 4 && teller < BW * BH / 3) {   // te veel = licht aan/uit, negeren
        camDx = (sx / teller + 0.5f) / BW * 2 - 1;
        camDy = (sy / teller + 0.5f) / BH * 2 - 1;
        camBeweging = true;
      }
    }
    memcpy(vorig, nu8, sizeof(vorig));
    heeftVorig = true;
  }
}

// ---------------------------------------------------------------- servo's
void schrijfServo(uint8_t k, float graden) {
  if (!pcaOk) return;
  bus(BUS_PCA);
  pca.writeMicroseconds(k, (uint16_t)(1500 + graden * US_PER_GRAAD));
}
void servosLos() {
  if (!pcaOk) return;
  bus(BUS_PCA);
  pca.setPWM(KANAAL_PAN, 0, 4096);
  pca.setPWM(KANAAL_KANTEL, 0, 4096);
  servosAan = false;
}
void kijkNaar(float p, float k) {
  doelPan = constrain(p, PAN_MIN, PAN_MAX);
  doelKantel = constrain(k, KANTEL_MIN, KANTEL_MAX);
  servosAan = true;
}
void werkServosBij(float dt) {
  if (!servosAan || !pcaOk) return;
  float stap = MAX_SNELHEID * dt;
  auto naar = [stap](float nu, float doel) {
    float d = doel - nu;
    if (fabsf(d) < 0.3f) return doel;
    float v = d * 0.25f;
    if (fabsf(v) > stap) v = copysignf(stap, d);
    return nu + v;
  };
  float p0 = pan, k0 = kantel;
  pan = naar(pan, doelPan);
  kantel = naar(kantel, doelKantel);
  if (fabsf(pan - p0) > 0.05f || fabsf(kantel - k0) > 0.05f) laatsteBeweging = millis();
  schrijfServo(KANAAL_PAN, pan + trimPan);
  schrijfServo(KANAAL_KANTEL, KANTEL_TEKEN * (kantel + trimKantel));
}

// ---------------------------------------------------------------- uitdrukking, slapen
bool bekendeUitdrukking(const String &e) {
  for (int i = 0; i < AANTAL_UITDRUKKINGEN; i++) if (e == UITDRUKKINGEN[i]) return true;
  return false;
}
void zetHelder(int p) {
  helder = p;
  if (!oledOk) return;
  bus(BUS_OLED);
  oled.ssd1306_command(SSD1306_SETCONTRAST);
  oled.ssd1306_command((uint8_t)map(p, 0, 100, 1, 255));
}
void zetUitdrukking(const String &e, uint32_t duurMs = 0) {
  if (!bekendeUitdrukking(e)) return;
  if (e == "praten" && ogen.uitdrukking != "praten") { praatPan = doelPan; praatKantel = doelKantel; praatKnik = millis() + 250; }
  if (e != "praten" && ogen.uitdrukking == "praten") kijkNaar(praatPan, praatKantel);      // na het praten terug naar de stand van ervoor
  ogen.zet(e);
  terugNaarRust = duurMs ? millis() + duurMs : 0;
}
// 2.2: effecten met kopbewegingen (tijd ms na start, pan- en kantelverschuiving)
struct Sleutel { uint16_t t; int8_t p, k; };
static const Sleutel S_NIEZEN[] = {{0, 0, 6}, {700, 0, 10}, {900, 0, -14}, {1250, 0, 0}};
static const Sleutel S_HIK[] = {{0, 0, 7}, {160, 0, 0}};
static const Sleutel S_KIETEL[] = {{0, -9, 0}, {140, 9, 2}, {280, -9, 0}, {420, 9, 2}, {560, -9, 0}, {700, 9, 2}, {840, -7, 0}, {980, 7, 2},
                                   {1120, -7, 0}, {1260, 7, 2}, {1400, -5, 0}, {1540, 5, 0}, {1700, 0, 0}};
static const Sleutel S_HYPNOSE[] = {{0, -10, 0}, {1100, 10, 0}, {2200, -10, 0}, {3300, 10, 0}, {4400, -10, 0}, {5500, 10, 0}, {6600, 0, 0}};
static const Sleutel S_KORTSLUITING[] = {{0, 4, 3}, {90, -4, -3}, {180, 4, 3}, {270, -4, -3}, {360, 3, 2}, {450, 0, 0}, {1500, 0, -22}, {4600, 0, 0}};
static const Sleutel S_ZUCHT[] = {{0, 0, 8}, {1500, 0, -8}, {2600, 0, 0}};
static const Sleutel S_ZONNEBRIL[] = {{250, 0, -6}, {550, 0, 0}};
static const Sleutel S_TRAAN[] = {{0, 0, -10}};
const Sleutel *effectSleutels = nullptr; int effectAantal = 0, effectStap = 0; float effectPan0 = 0, effectKantel0 = 0;
void startEffect(const String &e, uint32_t ms) {
  struct { const char *n; const Sleutel *s; int a; const char *u; uint32_t ms; } L[] = {
    {"niezen", S_NIEZEN, 4, "rust", 4000}, {"hik", S_HIK, 2, "", 600}, {"kietel", S_KIETEL, 13, "blij", 2200},
    {"hypnose", S_HYPNOSE, 7, "rust", 7000}, {"kortsluiting", S_KORTSLUITING, 8, "verward", 5000},
    {"zucht", S_ZUCHT, 3, "sceptisch", 2800}, {"zonnebril", S_ZONNEBRIL, 2, "blij", 6000}, {"traan", S_TRAAN, 1, "verdrietig", 4000},
    {"staren", nullptr, 0, "luisteren", 8000}};
  for (auto &x : L) if (e == x.n) {
    uint32_t duur = ms ? ms : x.ms;
    ogen.startEffect(e, duur);
    if (strlen(x.u)) zetUitdrukking(x.u, duur);
    if (e == "kietel") ogen.zetVersiering("blos", duur);
    effectSleutels = x.s; effectAantal = x.a; effectStap = 0; effectPan0 = doelPan; effectKantel0 = doelKantel;
    volgendeBlik = millis() + duur + 1500;
    return;
  }
}
void werkEffectBij(uint32_t nu) {
  if (!effectSleutels || !ogen.effectBezig()) { effectSleutels = nullptr; return; }
  uint32_t t = nu - ogen.effectStart;
  while (effectStap < effectAantal && t >= effectSleutels[effectStap].t) {
    kijkNaar(effectPan0 + effectSleutels[effectStap].p, effectKantel0 + effectSleutels[effectStap].k);
    effectStap++;
  }
}
void krijgKlap() {                               // 2.2: flits, barsten, dik oog, kop klapt weg, duizelig; daarna 3,5 s een pleister
  klapLaatst = millis(); klappen++;
  ogen.startKlap();
  zetUitdrukking("verward", 6500);               // geeft vanzelf de draaiende sterretjes
  kijkNaar(pan - ogen.klapKant * 22, KANTEL_MAX);
  klapTerug = millis() + 450;
  volgendeBlik = millis() + 9000;
}
void gaSlapen(bool aan) {
  slapen = aan;
  if (aan) {
    zetUitdrukking("slapen"); ogen.zzz = true;
    kijkNaar(0, KANTEL_MIN * 0.6f);
    if (oledOk) { bus(BUS_OLED); oled.dim(true); }
  } else {
    ogen.zzz = false;
    if (oledOk) { bus(BUS_OLED); oled.dim(false); }
    zetUitdrukking("verrast", 600);
    kijkNaar(0, 0);
    speel(G_HALLO);
  }
}

// ---------------------------------------------------------------- leven
void leef(uint32_t nu) {
  if (nu >= volgendeKnip) {
    if (!slapen && !ogen.geenKnipper()) ogen.knipper();
    volgendeKnip = nu + random(2200, 6500);
    if (!slapen && random(100) < 15) volgendeKnip = nu + 260;
  }
  if (terugNaarRust && nu >= terugNaarRust) { terugNaarRust = 0; if (!slapen) ogen.zet("rust"); }

  // microfoon
  if (micDreun) {                                // 2.2: harde knal = hij "krijgt een klap"
    micDreun = false; micKnal = false;
    if (micReageren && !slapen && nu - klapLaatst > 15000) krijgKlap();
  }
  if (klapTerug && nu >= klapTerug) { klapTerug = 0; kijkNaar(pan * .4f, -4); }
  if (micKnal) {
    micKnal = false;
    if (micReageren) {
      if (slapen) gaSlapen(false);
      else if (nu - laatsteBediening > 3000) { zetUitdrukking("verrast", 1200); kijkNaar(pan, min(kantel + 8, KANTEL_MAX)); ogen.knipper(); }
      volgendeBlik = nu + 2500;
    }
  }
  if (micPraat) {
    micPraat = false;
    if (micReageren && !slapen && nu - laatsteBediening > 3000) {
      if (ogen.uitdrukking != "luisteren") zetUitdrukking("luisteren", 1500); else terugNaarRust = nu + 1500;
      volgendeBlik = nu + 2500;                  // blijft aandachtig kijken zolang er gepraat wordt
    }
  }

  if (ogen.effectBezig()) { werkEffectBij(nu); return; }   // 2.2: tijdens een effect geen rondkijken
  if (slapen) {
    camBeweging = false;
    if (servosAan && fabsf(pan - doelPan) < 0.5f && fabsf(kantel - doelKantel) < 0.5f) servosLos();
    return;
  }
  // 2.1: tijdens het praten kleine knikjes en draaitjes rond de stand van voor het praten (StackChan 'speaking')
  if (ogen.uitdrukking == "praten") {
    if (nu >= praatKnik) {
      kijkNaar(praatPan + random(-5, 6), praatKantel + random(-2, 5));
      praatKnik = nu + random(350, 900);
    }
    return;
  }
  bool bediendKortGeleden = nu - laatsteBediening < 20000 || (laatsteGezicht && nu - laatsteGezicht < 4000);

  // camera: naar beweging kijken
  if (camBeweging) {
    camBeweging = false;
    if (camVolgen && leven && !bediendKortGeleden) {
      float dp = -camDx * CAM_HOEK_H / 2 * 0.7f * KIJK_TEKEN;
      float dk = -camDy * CAM_HOEK_V / 2 * 0.7f;
      if (fabsf(dp) > 3 || fabsf(dk) > 3) {
        kijkNaar(pan + dp, kantel + dk);
        if (random(100) < 25) zetUitdrukking("nieuwsgierig", 1200);
      }
      volgendeBlik = nu + random(3000, 7000);   // even blijven kijken
    }
  }

  if (!leven || bediendKortGeleden) return;
  if (blikTerug && nu >= blikTerug) { blikTerug = 0; kijkNaar(blikPan, blikKantel); }
  if (nu >= volgendeBlik) {
    int r = random(100);
    if (r < 45)      kijkNaar(random(-35, 36), random(-12, 9));                 // rustig rondkijken
    else if (r < 65) kijkNaar(0, kantel);                                     // terug naar het midden
    else if (r < 85) kijkNaar(pan + random(-8, 9), kantel + random(-4, 5));   // klein observeerbewegingje
    else {                                                                    // snel even opzij kijken en terug
      blikPan = pan; blikKantel = kantel;
      kijkNaar(pan + (random(2) ? 1 : -1) * random(18, 30), kantel + random(-3, 6));
      blikTerug = nu + random(700, 1200);
    }
    if (random(100) < 12) zetUitdrukking("nieuwsgierig", 1800);
    volgendeBlik = nu + random(1800, 6000);
  }
  if (nu >= volgendePiep) {
    if (volgendePiep) { speel(random(100) < 70 ? G_PIEP : G_VRAAG); zetUitdrukking(random(2) ? "blij" : "nieuwsgierig", 1200); }
    volgendePiep = nu + random(40000, 120000);
  }
}

// ---------------------------------------------------------------- web
String jb(bool b) { return b ? "true" : "false"; }
String statusJson() {
  String s = "{";
  s += "\"versie\":\"" SAM_VERSIE "\",";
  s += "\"uitdrukking\":\"" + ogen.uitdrukking + "\",";
  s += "\"pan\":" + String((int)doelPan) + ",\"kantel\":" + String((int)doelKantel) + ",";
  s += "\"kalibreren\":" + jb(kalibreren) + ",\"piepjes\":" + jb(piepjes) + ",";
  s += "\"leven\":" + jb(leven) + ",\"slapen\":" + jb(slapen) + ",\"geluid\":" + jb(geluidAan) + ",\"volume\":" + String(volume) + ",";
  s += "\"gezichtMs\":" + String(laatsteGezicht ? millis() - laatsteGezicht : 999999) + ",";
  s += "\"camVolgen\":" + jb(camVolgen) + ",\"micReageren\":" + jb(micReageren) + ",\"camSpiegel\":" + jb(camSpiegel) + ",\"camOmkeren\":" + jb(camOmkeren) + ",";
  s += "\"helder\":" + String(helder) + ",\"ademen\":" + jb(ogen.ademen) + ",\"nieuwsgierig\":" + jb(ogen.nieuwsgierig) + ",\"klappen\":" + String(klappen) + ",";
  s += "\"mond\":" + jb(ogen.mond) + ",\"glans\":" + jb(ogen.glans) + ",";
  s += "\"stijl\":" + String(ogen.stijl) + ",\"stijlen\":[";
  for (int i = 0; i < AANTAL_STIJLEN; i++) { if (i) s += ","; s += "\""; s += STIJL_NAAM[i]; s += "\""; }
  s += "],\"symbolen\":[";
  for (int i = 0; i < AANTAL_SYMBOLEN; i++) { if (i) s += ","; s += "\""; s += SYMBOOL_NAAM[i]; s += "\""; }
  s += "],";
  s += "\"trimPan\":" + String((int)trimPan) + ",\"trimKantel\":" + String((int)trimKantel) + ",";
  s += "\"oled\":" + jb(oledOk) + ",\"pca\":" + jb(pcaOk) + ",\"i2s\":" + jb(i2sOk) + ",\"cam\":" + jb(camOk) + ",\"mic\":" + jb(micOk) + ",";
  s += "\"micNiveau\":" + String((int)micNiveau) + ",\"micPiek\":" + String((int)micPiek) + ",\"micVloer\":" + String((int)micVloer) + ",\"camBlokken\":" + String(camBlokken) + ",";
  micPiek = 0;
  s += "\"wifi\":\"" + WiFi.SSID() + "\",\"ip\":\"" + ipTekst + "\",\"rssi\":" + String(WiFi.RSSI()) + ",";
  s += "\"uitdrukkingen\":[";
  for (int i = 0; i < AANTAL_UITDRUKKINGEN; i++) { if (i) s += ","; s += "\""; s += UITDRUKKINGEN[i]; s += "\""; }
  s += "]}";
  return s;
}
void ok() { server.send(200, "application/json", statusJson()); }
void bediend() { laatsteBediening = millis(); }

void stuurFoto() {
  if (!camOk) { server.send(503, "text/plain", "geen camera"); return; }
  if (xSemaphoreTake(camSlot, pdMS_TO_TICKS(500)) != pdTRUE) { server.send(503, "text/plain", "bezig"); return; }
  camera_fb_t *fb = esp_camera_fb_get();
  uint8_t *jpg = nullptr; size_t len = 0;
  bool gelukt = fb && frame2jpg(fb, 60, &jpg, &len);
  if (fb) esp_camera_fb_return(fb);
  xSemaphoreGive(camSlot);
  if (!gelukt) { server.send(500, "text/plain", "foto mislukt"); return; }
  server.sendHeader("Cache-Control", "no-store");
  server.send_P(200, "image/jpeg", (const char *)jpg, len);
  free(jpg);
}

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
  while (opBezig && millis() - t0 < (uint32_t)sec * 1000 + 1500) { delay(20); werkServosBij(0.02f); }
  opBezig = false;
  zetUitdrukking("rust");
  size_t n = opLen;
  int piek = 1;                                  // versterken tot de luidste piek op ~70 %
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

size_t spraakOntvangen = 0;
static void spraakOntvang(bool erbij) {
  HTTPRaw &r = server.raw();
  if (r.status == RAW_START) {
    spraakOntvangen = 0;
    if (!spraakBuf) spraakBuf = (uint8_t *)ps_malloc(SPRAAK_BYTES);
    if (!erbij) spraakLees = spraakSchrijf & ~(size_t)1;   // nieuw verhaal: oude rest overslaan
  } else if (r.status == RAW_WRITE && spraakBuf) {
    for (size_t i = 0; i < r.currentSize; i++) {
      if (spraakSchrijf - spraakLees >= SPRAAK_BYTES - 2) break;     // ring vol: rest weggooien
      spraakBuf[spraakSchrijf % SPRAAK_BYTES] = r.buf[i];
      spraakSchrijf++;
      spraakOntvangen++;
    }
  }
}
static void spraakNieuw() { spraakOntvang(false); }
static void spraakErbij() { spraakOntvang(true); }
void webRoutes() {
  server.on("/", HTTP_GET, []() { server.send_P(200, "text/html", instelModus ? INSTEL_HTML : BEDIENING_HTML); });
  server.on("/api/status", HTTP_GET, ok);
  server.on("/foto.jpg", HTTP_GET, stuurFoto);
  server.on("/test", HTTP_GET, []() { server.send_P(200, "text/html", TEST_HTML); });
  server.on("/opname.wav", HTTP_GET, stuurOpname);
  // 2.5: "erbij" heeft een eigen adres. De webserver leest ?erbij=1 pas NA het geluid, dus bij RAW_START zag hij het niet
  // en gooide hij bij elk stukje het nog niet gespeelde deel weg (Marco hoorde "het ... aalf").
  for (int erbij = 0; erbij < 2; erbij++) {
    server.on(erbij ? "/api/speel_erbij" : "/api/speel", HTTP_POST, []() {
      if (!i2sOk) { server.send(503, "text/plain", "geen versterker"); return; }
      if (!spraakBezig) { spraakBezig = true; xQueueSend(geluidRij, (const void *)&(const Geluid &)G_SPRAAK, 0); }
      server.send(200, "text/plain", String(spraakOntvangen));
    }, erbij ? spraakErbij : spraakNieuw);
  }
  server.on("/api/uitdrukking", HTTP_GET, []() {
    bediend(); String n = server.arg("n");
    if (slapen && n != "slapen") gaSlapen(false);
    if (n == "luisteren" && ogen.uitdrukking != "luisteren" && server.hasArg("kop"))   // brein hoorde "Sam": kopje op
      kijkNaar(pan, min(kantel + 5, KANTEL_MAX));
    zetUitdrukking(n, server.hasArg("ms") ? server.arg("ms").toInt() : 0);
    if (server.hasArg("v")) ogen.zetVersiering(server.arg("v"), server.hasArg("vms") ? server.arg("vms").toInt() : 3000);
    ok();
  });
  server.on("/api/kijk", HTTP_GET, []() {
    bediend(); if (slapen) gaSlapen(false);
    kijkNaar(server.arg("pan").toFloat(), server.arg("kantel").toFloat()); ok();
  });
  server.on("/api/geluid", HTTP_GET, []() { bediend(); speelNaam(server.arg("n")); ok(); });
  server.on("/api/gezicht", HTTP_GET, []() {
    // dx, dy: -1..1, plek van het gezicht in /foto.jpg (zelfde beeld als de bewegingsvolger, dus zelfde tekens)
    if (kalibreren) { ok(); return; }
    float dx = constrain(server.arg("dx").toFloat(), -1.0f, 1.0f), dy = constrain(server.arg("dy").toFloat(), -1.0f, 1.0f);
    bool nieuw = !laatsteGezicht || millis() - laatsteGezicht > 10000;
    laatsteGezicht = millis();
    float dp = -dx * CAM_HOEK_H / 2 * 0.6f * KIJK_TEKEN, dk = -dy * CAM_HOEK_V / 2 * 0.6f;
    if (fabsf(dp) > 2 || fabsf(dk) > 2) kijkNaar(pan + dp, kantel + dk);
    if (nieuw) zetUitdrukking("blij", 1200);
    ok();
  });
  server.on("/api/effect", HTTP_GET, []() {         // 2.2: niezen, hik, kietel, hypnose, kortsluiting, zucht, zonnebril, traan, staren
    bediend(); if (slapen) gaSlapen(false);
    startEffect(server.arg("e"), server.hasArg("ms") ? server.arg("ms").toInt() : 0); ok();
  });
  server.on("/api/klap", HTTP_GET, []() { krijgKlap(); ok(); });   // 2.2: zelfde als een harde knal
  server.on("/api/tekst", HTTP_GET, []() {         // 2.2: korte tekst op het scherm (timer, wat hij verstond ...)
    ogen.zetTekst(server.arg("t"), server.hasArg("ms") ? server.arg("ms").toInt() : 3000); ok();
  });
  server.on("/api/symbool", HTTP_GET, []() {       // 2.4: symboolscherm (n=hart|laden|praten|...|uit, ms=0 = blijft staan)
    bediend();
    if (!ogen.zetSymbool(server.arg("n"), server.hasArg("ms") ? server.arg("ms").toInt() : 3000)) { server.send(404, "text/plain", "onbekend symbool"); return; }
    ok();
  });
  server.on("/api/knipper", HTTP_GET, []() { bediend(); ogen.knipper(); ok(); });
  server.on("/api/instelling", HTTP_GET, []() {
    auto b = [](const char *k, bool &v) { if (server.hasArg(k)) { v = server.arg(k) == "1"; prefs.putBool(k, v); } };
    b("leven", leven); b("geluid", geluidAan); b("kalibreren", kalibreren); b("piepjes", piepjes); b("camVolgen", camVolgen); b("micReageren", micReageren);
    bool camWas = camSpiegel != camOmkeren;
    b("camSpiegel", camSpiegel); b("camOmkeren", camOmkeren);
    if (camOk && (server.hasArg("camSpiegel") || server.hasArg("camOmkeren"))) {
      sensor_t *s = esp_camera_sensor_get();
      if (s) { s->set_hmirror(s, camSpiegel); s->set_vflip(s, camOmkeren); }
    }
    (void)camWas;
    if (server.hasArg("glans")) { ogen.glans = server.arg("glans") == "1"; prefs.putBool("glans", ogen.glans); }
    if (server.hasArg("mond")) { ogen.mond = server.arg("mond") == "1"; prefs.putBool("mond", ogen.mond); }
    if (server.hasArg("stijl")) { ogen.stijl = constrain(server.arg("stijl").toInt(), 0, AANTAL_STIJLEN - 1); prefs.putInt("stijl", ogen.stijl); ogen.knipper(); }
    if (server.hasArg("helder")) { zetHelder(constrain(server.arg("helder").toInt(), 0, 100)); prefs.putInt("helder", helder); }
    if (server.hasArg("ademen")) { ogen.ademen = server.arg("ademen") == "1"; prefs.putBool("ademen", ogen.ademen); }
    if (server.hasArg("nieuwsgierig")) { ogen.nieuwsgierig = server.arg("nieuwsgierig") == "1"; prefs.putBool("nieuwsg", ogen.nieuwsgierig); }
    if (server.hasArg("volume")) { volume = constrain(server.arg("volume").toInt(), 0, 100); prefs.putInt("volume", volume); }
    if (server.hasArg("slapen")) gaSlapen(server.arg("slapen") == "1");
    if (server.hasArg("trimPan")) { trimPan = constrain(server.arg("trimPan").toFloat(), -20, 20); prefs.putFloat("trimPan", trimPan); }
    if (server.hasArg("trimKantel")) { trimKantel = constrain(server.arg("trimKantel").toFloat(), -20, 20); prefs.putFloat("trimKantel", trimKantel); }
    if (server.hasArg("trimPan") || server.hasArg("trimKantel")) { bediend(); kijkNaar(0, 0); }
    ok();
  });
  server.on("/api/wifi", HTTP_POST, []() {
    String ssid = server.arg("ssid"), pw = server.arg("pw");
    if (ssid.length() == 0) { server.send(400, "text/plain", "geen wifi-naam"); return; }
    prefs.putString("ssid", ssid); prefs.putString("pw", pw);
    server.send(200, "text/html; charset=utf-8",
                "<meta name=viewport content='width=device-width'><body style='font-family:sans-serif;background:#111;color:#eee;padding:20px'>"
                "<h2>Opgeslagen</h2><p>SAM start opnieuw en verbindt met <b>" + ssid + "</b>.<br>"
                "Verbind je telefoon weer met je eigen wifi en ga naar <b>http://sam.local</b><br>"
                "(of het IP-adres dat op het scherm van SAM staat).</p></body>");
    delay(1500); ESP.restart();
  });
  server.on("/api/wifi-vergeten", HTTP_GET, []() {
    prefs.remove("ssid"); prefs.remove("pw");
    server.send(200, "text/plain", "wifi vergeten, SAM start opnieuw in instelmodus");
    delay(800); ESP.restart();
  });
  server.onNotFound([]() {
    if (instelModus) { server.sendHeader("Location", "http://192.168.4.1/"); server.send(302); }
    else server.send(404, "text/plain", "niet gevonden");
  });
}

void toonOpScherm(const char *r1, const String &r2, const String &r3 = "") {
  if (!oledOk) return;
  oled.clearDisplay(); oled.setTextColor(SSD1306_WHITE); oled.setTextSize(1);
  oled.setCursor(0, 4); oled.print(r1);
  oled.setCursor(0, 24); oled.print(r2);
  oled.setCursor(0, 40); oled.print(r3);
  scherm();
}

void startWifi() {
  String ssid = prefs.getString("ssid", ""), pw = prefs.getString("pw", "");
  WiFi.setHostname("sam");
  if (ssid.length()) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(ssid.c_str(), pw.c_str());
    toonOpScherm("SAM " SAM_VERSIE, "wifi: " + ssid, "verbinden...");
    uint32_t t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 20000) delay(200);
  }
  if (WiFi.status() == WL_CONNECTED) {
    WiFi.setSleep(false);
    ipTekst = WiFi.localIP().toString();
    MDNS.begin("sam");
    MDNS.addService("http", "tcp", 80);
    ArduinoOTA.setHostname("sam");
    ArduinoOTA.onStart([]() { servosLos(); toonOpScherm("SAM", "nieuwe software", "niet uitzetten..."); });
    ArduinoOTA.onError([](ota_error_t e) { toonOpScherm("SAM", "update mislukt", String((int)e)); });
    ArduinoOTA.begin();
    Serial.printf("wifi OK: %s  ->  http://sam.local  of  http://%s\n", ssid.c_str(), ipTekst.c_str());
    toonOpScherm("SAM " SAM_VERSIE, "http://sam.local", ipTekst);
    delay(2500);
  } else {
    instelModus = true;
    WiFi.disconnect(true);
    WiFi.mode(WIFI_AP);
    WiFi.softAP("SAM-instellen");
    delay(200);
    dns.start(53, "*", WiFi.softAPIP());
    ipTekst = WiFi.softAPIP().toString();
    Serial.println("geen wifi: instelmodus, verbind met 'SAM-instellen' en ga naar http://192.168.4.1");
    toonOpScherm("SAM instellen", "wifi: SAM-instellen", "dan 192.168.4.1");
    delay(4000);
  }
  webRoutes();
  if (!instelModus) { webUpdate.setup(&server, "/update"); micServer.begin(); xTaskCreatePinnedToCore(micStroomTaak, "micstroom", 4096, nullptr, 1, nullptr, 0); }
  server.begin();
}

// ---------------------------------------------------------------- serial
void hulp() {
  Serial.println(F("\n--- SAM firmware v" SAM_VERSIE " ---"));
  Serial.println(F("e <naam> | a/d pan | w/x kantel | m midden | t toon | p piep"));
  Serial.println(F("z slapen | l leven | c camera volgen | i info | f wifi vergeten"));
  Serial.println(statusJson());
}
void serieel() {
  if (!Serial.available()) return;
  String r = Serial.readStringUntil('\n'); r.trim();
  if (!r.length()) return;
  char c = r[0];
  bediend();
  if (c == 'e' && r.length() > 2) { String n = r.substring(2); if (bekendeUitdrukking(n)) zetUitdrukking(n); else Serial.println("onbekend: " + n); }
  else if (c == 'a') kijkNaar(doelPan - 5, doelKantel);
  else if (c == 'd') kijkNaar(doelPan + 5, doelKantel);
  else if (c == 'w') kijkNaar(doelPan, doelKantel + 5);
  else if (c == 'x') kijkNaar(doelPan, doelKantel - 5);
  else if (c == 'm') kijkNaar(0, 0);
  else if (c == 't') speel(G_TOON);
  else if (c == 'p') speel(G_PIEP);
  else if (c == 'z') gaSlapen(!slapen);
  else if (c == 'l') { leven = !leven; Serial.printf("leven %s\n", leven ? "aan" : "uit"); }
  else if (c == 'c') { camVolgen = !camVolgen; Serial.printf("camera volgen %s\n", camVolgen ? "aan" : "uit"); }
  else if (c == 'f') { prefs.remove("ssid"); prefs.remove("pw"); Serial.println("wifi vergeten"); delay(300); ESP.restart(); }
  else hulp();
  if (c == 'a' || c == 'd' || c == 'w' || c == 'x' || c == 'm') Serial.printf("pan %.0f, kantel %.0f\n", doelPan, doelKantel);
}

// ---------------------------------------------------------------- setup / loop
void setup() {
  Serial.begin(115200);
  delay(300);
  randomSeed(esp_random());
  prefs.begin("sam", false);
  volume = prefs.getInt("volume", 30);
  geluidAan = prefs.getBool("geluid", true);
  leven = prefs.getBool("leven", true);
  kalibreren = prefs.getBool("kalibreren", false); piepjes = prefs.getBool("piepjes", false);
  camVolgen = prefs.getBool("camVolgen", true);
  micReageren = prefs.getBool("micReageren", true);
  camSpiegel = prefs.getBool("camSpiegel", false);
  camOmkeren = prefs.getBool("camOmkeren", false);
  trimPan = prefs.getFloat("trimPan", 0);
  ogen.stijl = constrain(prefs.getInt("stijl", 0), 0, AANTAL_STIJLEN - 1);
  ogen.mond = prefs.getBool("mond", false);
  ogen.glans = prefs.getBool("glans", false);
  ogen.ademen = prefs.getBool("ademen", true);
  ogen.nieuwsgierig = prefs.getBool("nieuwsg", true);
  helder = prefs.getInt("helder", 100);
  trimKantel = prefs.getFloat("trimKantel", 0);

  // I2C: servobord
  bus(BUS_PCA);
  pcaOk = aanwezig(0x40);
  if (pcaOk) {
    pca.begin(); pca.setOscillatorFrequency(27000000); pca.setPWMFreq(50); delay(10);
    huidigeBus = BUS_GEEN; bus(BUS_PCA);         // pca.begin() kan Wire opnieuw starten: zeker weten
    kijkNaar(0, 0); schrijfServo(KANAAL_PAN, trimPan); schrijfServo(KANAAL_KANTEL, KANTEL_TEKEN * trimKantel);
  }
  // I2C: scherm
  bus(BUS_OLED);
  uint8_t adres = aanwezig(0x3C) ? 0x3C : (aanwezig(0x3D) ? 0x3D : 0);
  if (adres) oledOk = oled.begin(SSD1306_SWITCHCAPVCC, adres, false, false);
  if (oledOk && helder != 100) zetHelder(helder);

  // microfoon EERST (PDM kan alleen op I2S-poort 0), dan de versterker
  mic.setPinsPdmRx(PIN_MIC_CLK, PIN_MIC_DATA);
  micOk = mic.begin(I2S_MODE_PDM_RX, 16000, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
  i2s.setPins(PIN_I2S_BCLK, PIN_I2S_LRC, PIN_I2S_DIN);
  if (!VERSTERKER_UIT) i2sOk = i2s.begin(I2S_MODE_STD, GELUID_RATE, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO);
  if (i2sOk) {                                    // 18-12: lange dupontdraden naar de versterker galmen na (ruis/gekraak, werkt als je er
    gpio_set_drive_capability((gpio_num_t)PIN_I2S_BCLK, GPIO_DRIVE_CAP_0);   //  een meetpen tegen houdt): zwakste stuurkracht = tragere
    gpio_set_drive_capability((gpio_num_t)PIN_I2S_LRC, GPIO_DRIVE_CAP_0);    //  flanken = geen dubbele klokpulsen
    gpio_set_drive_capability((gpio_num_t)PIN_I2S_DIN, GPIO_DRIVE_CAP_0);
  }
  geluidRij = xQueueCreate(6, sizeof(Geluid));
  xTaskCreatePinnedToCore(geluidTaak, "geluid", 4096, nullptr, 3, nullptr, 0);
  micStroom = xStreamBufferCreate(16000 * 2, 1024);        // 1 s buffer
  if (micOk) xTaskCreatePinnedToCore(micTaak, "mic", 4096, nullptr, 2, nullptr, 0);

  // camera
  camSlot = xSemaphoreCreateMutex();
  camOk = startCamera();
  if (camOk) xTaskCreatePinnedToCore(camTaak, "camera", 4096, nullptr, 1, nullptr, 0);

  Serial.printf("SAM v%s  OLED %s  PCA %s  I2S %s  CAM %s  MIC %s  PSRAM %s\n", SAM_VERSIE,
                oledOk ? "OK" : "NIET", pcaOk ? "OK" : "NIET", i2sOk ? "OK" : "NIET", camOk ? "OK" : "NIET", micOk ? "OK" : "NIET",
                psramFound() ? "OK" : "NIET");
  startWifi();

  ogen.zet("verrast"); terugNaarRust = millis() + 900;
  speel(G_HALLO);
  volgendeKnip = millis() + 1500; volgendeBlik = millis() + 3000; volgendePiep = 0;
}

void loop() {
  static uint32_t vorigeTik = millis();
  uint32_t nu = millis();

  server.handleClient();
  if (instelModus) dns.processNextRequest(); else ArduinoOTA.handle();
  serieel();

  if (nu - vorigeTik >= 33) {                    // ~30 keer per seconde: servo's en daarna het scherm
    float dt = (nu - vorigeTik) / 1000.0f; vorigeTik = nu;
    if (kalibreren) kijkNaar(0, 0); else leef(nu);   // 18-12: kalibreren = stil in het midden, servo's blijven vasthouden
    werkServosBij(dt);
    // ogen: lopen voor op de beweging EN blijven mee verschoven met de stand van de kop
    // (kop naar links gedraaid = ogen links op het scherm, kop omhoog = ogen hoger)
    float vx = ((doelPan - pan) * 0.35f + pan * 0.28f) * KIJK_TEKEN;
    float vy = -(doelKantel - kantel) * 0.35f - kantel * 0.28f;
    // 2.2: micro-uitdrukking (StackChan idle_expression): 70 % even wegkijken met alleen de ogen, anders terug naar het midden
    if (nu >= oogDriftTijd) {
      bool rustig = leven && !slapen && ogen.uitdrukking != "praten" && !servosAan;
      if (rustig && random(100) < 70) { oogDriftDoelX = random(-8, 9); oogDriftDoelY = random(-4, 5); }
      else { oogDriftDoelX = 0; oogDriftDoelY = 0; }
      oogDriftTijd = nu + random(1500, 4500);
    }
    if (servosAan) { oogDriftDoelX = 0; oogDriftDoelY = 0; }
    oogDriftX += (oogDriftDoelX - oogDriftX) * 0.25f;
    oogDriftY += (oogDriftDoelY - oogDriftY) * 0.25f;
    ogen.kijkX += (constrain(vx + oogDriftX, -20.0f, 20.0f) - ogen.kijkX) * 0.35f;
    ogen.kijkY += (constrain(vy + oogDriftY, -9.0f, 9.0f) - ogen.kijkY) * 0.35f;
    // pupil: kijkt alvast naar waar de kop heen gaat, en een beetje mee met de stand van de kop
    float doelPX = (doelPan - pan) / 20.0f * KIJK_TEKEN + pan / 120.0f * KIJK_TEKEN;
    float doelPY = -(doelKantel - kantel) / 12.0f - kantel / 60.0f;
    ogen.pupilX += (constrain(doelPX, -1.0f, 1.0f) - ogen.pupilX) * 0.3f;
    ogen.pupilY += (constrain(doelPY, -1.0f, 1.0f) - ogen.pupilY) * 0.3f;
    if (oledOk) { ogen.teken(false); scherm(); }
  }
  delay(1);
}
