// SAM-simulator: tekent de ogen (SAM_firmware_v2/ogen.h) zonder robot, en schrijft beeldjes weg
// voor maak_gifs.py. Draait op GitHub (workflow "ogen-voorbeeld"), want lokaal is er geen compiler.
#include "Adafruit_SSD1306.h"
uint32_t SIM_MS = 1000;
#include "../SAM_firmware_v2/ogen.h"
#include <cstdio>

Adafruit_SSD1306 scherm(128, 64, nullptr, -1);
Ogen ogen(scherm);

static void bewaar(FILE *f) { for (int y = 0; y < 64; y++) fwrite(scherm.px[y], 1, 128, f); }

// een filmpje: 'duur' ms lang elke 'stap' ms een beeld
static void film(const char *naam, uint32_t duur, uint32_t stap = 80) {
  char pad[128]; snprintf(pad, sizeof pad, "beelden/%s.bin", naam);
  FILE *f = fopen(pad, "wb");
  for (uint32_t t = 0; t <= duur; t += stap) { SIM_MS += stap; ogen.teken(true); bewaar(f); }
  fclose(f);
}
static void begin(const char *uitdr) {   // alles terug naar rust, dan de gevraagde uitdrukking
  ogen.effect = ""; ogen.klapStart = 0; ogen.versiering = ""; ogen.tekst = ""; ogen.kijkX = ogen.kijkY = 0;
  ogen.stijl = 0; ogen.zet(uitdr); SIM_MS += 600;
}

int main() {
  srand(7);
  // 1. alle uitdrukkingen (stilstaand beeld)
  {
    FILE *f = fopen("beelden/uitdrukkingen.bin", "wb");
    for (int i = 0; i < AANTAL_UITDRUKKINGEN; i++) { begin(UITDRUKKINGEN[i]); ogen.teken(true); bewaar(f); }
    fclose(f);
  }
  // 2. alle stijlen bij "rust"
  {
    FILE *f = fopen("beelden/stijlen.bin", "wb");
    for (int s = 0; s < AANTAL_STIJLEN; s++) { begin("rust"); ogen.stijl = s; ogen.zet("blij"); ogen.zet("rust"); SIM_MS += 600; ogen.teken(true); bewaar(f); }
    fclose(f);
  }
  // 3. effecten (met de uitdrukking die de firmware erbij zet)
  struct { const char *e, *u; uint32_t ms; } E[] = {
    {"niezen", "rust", 4000}, {"hik", "rust", 700}, {"kietel", "blij", 2200}, {"hypnose", "rust", 7000},
    {"kortsluiting", "verward", 5000}, {"zucht", "sceptisch", 2800}, {"zonnebril", "blij", 3000},
    {"traan", "verdrietig", 3000}, {"staren", "luisteren", 4000}};
  for (auto &x : E) {
    begin(x.u);
    if (!strcmp(x.e, "kietel")) ogen.zetVersiering("blos", x.ms);
    ogen.startEffect(x.e, x.ms);
    film(x.e, x.ms + 200);
  }
  // 4. klap
  begin("verward"); ogen.startKlap(); film("klap", 14300, 100);
  begin("verward"); ogen.stijl = 10; ogen.startKlap(); film("klap_sterretjes", 14300, 100);
  {
    FILE *f = fopen("beelden/klap_stijlen.bin", "wb");     // dik oog in elke stijl, 3 s na de klap (pleister nog niet)
    for (int s = 0; s < AANTAL_STIJLEN; s++) {
      begin("verward"); ogen.stijl = s; ogen.zet("rust"); ogen.zet("verward"); SIM_MS += 600;
      ogen.startKlap(); SIM_MS += 7000; ogen.teken(true); bewaar(f);
    }
    fclose(f);
  }
  // 5. versieringen
  const char *V[] = {"hart", "ader", "zweet", "duizelig", "blos", "denken", "wereld"};
  for (auto v : V) { begin("rust"); ogen.zetVersiering(v, 3000); char n[40]; snprintf(n, sizeof n, "versiering_%s", v); film(n, 2000); }
  // 6. tekst en nieuwsgierig opzij kijken
  begin("rust"); ogen.zetTekst("1:30", 2000); film("tekst_timer", 600);
  begin("rust"); ogen.zetTekst("Goedemorgen Marco!", 2000); film("tekst_lang", 600);
  {
    begin("rust");
    FILE *f = fopen("beelden/nieuwsgierig.bin", "wb");
    for (int i = 0; i <= 40; i++) { ogen.kijkX = 18 * sinf(i * PI / 20); SIM_MS += 80; ogen.teken(true); bewaar(f); }
    fclose(f);
  }
  printf("klaar\n");
  return 0;
}
