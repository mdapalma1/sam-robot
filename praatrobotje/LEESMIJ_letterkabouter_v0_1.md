# Letterkabouter firmware v0.1

**Alleen voor gebruik onder toezicht van een volwassene.**

**Stand (16-12-2026):**
- Compileert zonder fouten of waarschuwingen: 1,30 MB, 41 % van de ruimte.
- Het brein heb ik getest zoals de kabouter het aanspreekt, via het netwerkadres van de pc: begroeting, verstaan, antwoord en de stem als wav.
- **Op het bordje is nog niets getest.**
- Het kant-en-klare bestand staat in `bouw_letterkabouter_v0_1/Letterkabouter_firmware_v0_1.ino.bin`.

## Hoe het werkt
1. **Tik op de buik** (de bewegingssensor op het bordje voelt het) of druk op de BOOT-knop.
2. De kabouter piept en luistert. Hij stopt vanzelf als je 0,9 s stil bent, of na 6 s.
3. De opname gaat naar het **brein op de pc** (`pc-brein/brein.py`). Het brein verstaat de zin op de pc zelf en kijkt in de checklist van de ouder wat mag.
4. De kabouter spreekt het antwoord uit met de Nederlandse Windows-stem en toont een plaatje op de buik.
5. Het **randje van de buik** toont de stand: groen 1, geel 2, oranje 3. Als iets niet mag, wordt het randje rood.
6. "Welterusten" laat hem slapen: de buik wordt donker. Een tik maakt hem weer wakker.

## Wat er van het praatrobotje is overgenomen
- `bord.h` en `scherm.h`: kopieën, het origineel is niet veranderd.
- Wifi instellen, draadloos updaten via `/update`, de microfoon en het geluid.

Nieuw:
- `beweging.h`: tik-herkenning met de QMI8658.
- Het praten met het brein.
- De buikplaatjes.

## Eerste test op het bordje
1. Zet de firmware erop via USB (Arduino IDE of arduino-cli, instellingen zoals bij het praatrobotje).
2. Verbind je telefoon met de wifi **Kabouter-instellen** en kies je eigen wifi.
3. Start op de pc het brein: `pc-brein\.venv\Scripts\python.exe brein.py`.
   - Windows vraagt de eerste keer of Python op het netwerk mag. **Dat moet jij zelf toestaan**, anders kan de kabouter het brein niet bereiken.
4. Ga naar `http://kabouter.local` en vul bij "Brein op de pc" het adres van de pc in, bijvoorbeeld `192.168.178.36:8765`. Druk op **Verbinding testen**: de kabouter zegt hallo.
5. **Tik-gevoeligheid afstellen.** Op de pagina zie je "grootste schok nu":
   - Tik op de buik en kijk welk getal je ziet.
   - Zet de schuif net onder dat getal, maar boven wat je ziet als je hem gewoon oppakt.
   - De begininstelling is 0,55 g.
6. Zeg na een tik bijvoorbeeld "open het kleurboek". Op de pc moet het kleurboek opengaan.

## Wachtwoord op /update (17-12)
- `/update` staat **dicht** tot je zelf een wachtwoord kiest op `http://kabouter.local/beveiliging` (minstens 8 tekens).
- Daarna vraagt de browser bij `/update` om gebruiker `beheer` en dat wachtwoord. Via USB kan altijd.
- Het wachtwoord gaat zonder versleuteling over het thuisnetwerk, net als de rest van de pagina's.
- **Nog niet gecompileerd.** Slim app-beheer blokkeert sinds 17-12 `arduino-cli` op deze laptop. Het .bin-bestand in `bouw_letterkabouter_v0_1` is van vóór deze wijziging.

## Open punten
- De tik-drempel, het microfoonniveau en het volume zijn nog niet gemeten. Het volume begint op 40 %.
- `naam-van-pc.local` werkt alleen als de pc op mDNS antwoordt. Werkt dat niet, gebruik dan het IP-adres.
- De lettertekst op de buik kent geen accenten: "Zoë" wordt "Zoe".
- Nog niet gebouwd:
  - menu op de buik met kantelen;
  - ABC-plaatjes en toverkleuren op de buik;
  - het meelezen van liedjes;
  - het prentenboek en tellen op de pc.
