# Praatrobotje en letterkabouter (firmware)

Deze map staat los van SAM. Het zijn twee figuurtjes op hetzelfde bordje: de **Waveshare ESP32-S3-LCD-1.85** (zonder touch).

| map | wat | brein op de pc |
|---|---|---|
| `Praatrobotje_firmware_v0_2` | praatrobotje: rond scherm met ogen, microfoonstroom naar de pc, spreekt zelf | praatrobot-brein (kopie van het SAM-brein) |
| `Letterkabouter_firmware_v0_1` | letterkabouter voor peuters, **alleen onder toezicht**: tik op de buik, scherm in de buik | kabouterbrein (Whisper op de pc, checklist van de ouder) |

- **Bouwen** gaat vanzelf bij elke push (`.github/workflows/praatrobotje-firmware.yml`). De bestanden staan onder Releases, bij **praatrobotje-firmware-nieuwste**.
- **Uploaden**:
  - De eerste keer via USB met `*_eerste_keer_via_usb.bin` (webflasher, adres 0x0).
  - Daarna draadloos via `/update`, met een wachtwoord dat je zelf kiest op `/beveiliging`.
- Uitleg per versie: `LEESMIJ_firmware_v0_2.md` en `LEESMIJ_letterkabouter_v0_1.md`.
- De werkmap staat op de pc in `Downloads\Praatrobotje`. Deze map is daar een kopie van.
- Licentie van de code in deze map: Apache 2.0, met de vermelding **Sadaja Books** (besluit 14-12-2026).
