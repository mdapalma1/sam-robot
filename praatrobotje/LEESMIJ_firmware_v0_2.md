# Praatrobotje firmware v0.2 (17-12-2026)

Firmware v0.2 hoort bij het **praatrobot-brein** (`..\praatrobot-brein`). Versie 0.1 staat er ongewijzigd naast.
**Op het bordje is nog niets getest.**

## Nieuw ten opzichte van 0.1
- **Microfoonstroom**: TCP-poort 81 geeft ruwe PCM (16 kHz, 16 bit, mono) aan één luisteraar, het brein. Dit werkt zoals bij SAM v2.
- **`/api/speel`** (POST, ruwe PCM, max 12 s): het robotje spreekt het antwoord van het brein zelf uit.
- **De mond volgt het stemvolume**: de mond gaat open en dicht op de luidheid van de stem, in plaats van op een vast ritme (idee: Reachy Mini).
- **`/api/kijk`** kent nu ook `pan=` en `kantel=` in graden, zoals SAM. Daardoor werkt het brein zonder aanpassing.
- **Ademen**: de ogen gaan heel licht op en neer. Aan of uit met de knop "ademen" op de bedieningspagina.
- **Plaatjes over de ogen** (van SAM 2.1 en 2.2, idee StackChan):
  - vanzelf: hart bij liefdevol, boze ader bij boos, zweetdruppel bij bezorgd, sterretjes bij verward, blosjes bij verlegen, denkwolkje bij denken;
  - een draaiende wereldbol bij opzoeken op internet;
  - zelf aanroepen kan ook: `/api/uitdrukking?n=blij&v=hart&vms=3000`.
- **Wachtwoord op `/update`**: `/update` staat dicht tot je zelf een wachtwoord kiest op `http://praatrobotje.local/beveiliging` (knop op de bedieningspagina). Daarna geldt gebruiker `beheer` met dat wachtwoord. Via USB kan altijd.

## Compileren
- Microfoonstroom, `/api/speel`, mond en kijken: **gecompileerd** op 17-12 (1,58 MB, 50 %). Het .bin-bestand staat in `bouw_praatrobotje_v0_2`.
- Ademen, plaatjes over de ogen en het wachtwoord: **NIET gecompileerd**. Slim app-beheer van Windows blokkeert sinds 17-12 `arduino-cli`, net als eerder bij SAM. Die beveiliging zetten we niet uit.
  - **Het .bin-bestand in `bouw_praatrobotje_v0_2` is dus van vóór deze drie wijzigingen.**
  - **Sinds 17-12 bouwt GitHub de firmware** (besluit Marco). Het gebeurt in de bestaande repo `mdapalma1/sam-robot` (**openbaar**), in een eigen map `praatrobotje/`, met een eigen workflow die bij elke push bouwt. De SAM-build blijft zoals hij was.
  - De bestanden staan onder Releases, bij **praatrobotje-firmware-nieuwste**: `*.ino.bin` voor `/update`, en `*_eerste_keer_via_usb.bin` voor de eerste keer via een webflasher.
  - Werkwijze: aanpassen in deze werkmap, dan de bronbestanden kopiëren naar `Downloads\SAM\SAM_actueel\software\praatrobotje\` en pushen.

## Nieuwe gezichtjes (19/20-12, op het bordje gezet)
- Stijlen 13-16: **Scherm, Glimmer, Pixelbot, Bril** (ontwerp SAM, heel gezicht met mondje, kleur per uitdrukking). Gemaakt met `gereedschap\maak_gezichtjes_nieuw.py` -> `gezichtjes_nieuw.h`.
- Stijlen 17-20, in de firmware getekend over het hele scherm: **KAIROS** (oog uit het KAIROS-dashboard), **Knight Rider** (scanner; bij praten drie stemkolommen), **Grote ogen**, **Vuuroog** (vlammen als in een haard over het hele scherm, met een iris en smalle pupil erin; roder als hij boos is, roze bij liefdevol, laag smeulend als hij slaapt, hoger vuur als hij praat).
- **Plaatjes**: `/api/symbool?n=<naam>&ms=<ms>` (ms=0 blijft staan, n=uit = weg); 21 stuks, zie `symbolen` in `/api/status`. Knoppen op de bedieningspagina onder "Plaatjes".
- Na een eerste keer via USB: alleen het programma flashen op 0x10000 (`*.ino.bin`), dan blijven wifi en instellingen bewaard. Het `_eerste_keer_via_usb.bin` wist alles.
