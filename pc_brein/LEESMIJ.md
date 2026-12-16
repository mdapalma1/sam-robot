# SAM pc-brein v2.0 (gratis, zonder AI)

*16-12-2026. Gekozen door Marco: eerst gratis zonder AI, met de AI later erbij. Het praatrobotje gebruikt later hetzelfde brein.*

## Wat het doet
1. Het brein luistert via de **microfoon van SAM**. Firmware v2.0 stuurt het geluid via poort 81 naar de pc.
2. Op de pc herkent het **"Hé Sam"** en een vaste lijst commando's, offline met Vosk (Nederlands). Er gaat niets naar internet.
3. SAM laat zien wat hij doet:
   - na "Hé Sam" kijkt hij *luisterend*;
   - daarna *denkt* hij;
   - en dan *praat* hij.
4. Hij antwoordt met de Nederlandse Windows-stem **Microsoft Frank**. Zonder versterker komt het geluid uit de laptop. Met een werkende versterker komt het uit SAM zelf (`/api/speel`).

## Commando's (na "Hé Sam", of in één adem: "Hé Sam, hoe laat is het")
- hoe laat is het · welke dag is het
- kijk naar links / rechts / omhoog / omlaag / naar mij
- knik · schud · knipoog
- ga slapen · word wakker
- hoe gaat het · wie ben jij · ben je blij / boos / verdrietig
- vertel een grap · andere ogen · dankjewel · stop

Kernwoorden zijn genoeg: "kijk rechts" = "kijk naar rechts", "hoe laat" = "hoe laat is het". Kent SAM een zin niet, dan kijkt hij verward en zegt dat eerlijk. Daar komt later de AI (`antwoord_vrij()` in `sam_brein.py`). Een commando toevoegen doe je in de lijst `COMMANDO` bovenin.

## Eenmalig installeren
1. **Gedaan op 16-12.** Vosk bestaat niet voor ARM-Windows (Snapdragon). Daarom staat er een **tweede Python (x64)** in `%LOCALAPPDATA%\Programs\Python\Python312-x64`, met `vosk` en `sounddevice`. Die zit niet in PATH; je gewone Python blijft zoals hij was.
2. **Gedaan op 16-12.** Het spraakmodel **vosk-model-small-nl-0.22** (± 40 MB) staat uitgepakt in deze map.
3. Zet **SAM firmware v2.0** op SAM (via `/update`).

## Starten
- Dubbelklik op **Start SAM-brein.bat**.
- Zonder SAM testen: dubbelklik **Test met laptop-microfoon.bat**.
- Het IP-adres van SAM staat in `instellingen.json`. Dat bestand wordt bij de eerste start gemaakt.

## Getest op 16-12 (03:44) met SAM v2.0
- De microfoonstroom komt binnen op 16 kHz. Het ruwe signaal van SAM is wel erg zacht, met een gelijkspanning erop. Het brein filtert dat eruit en versterkt het 20× (`"versterking"` in `instellingen.json`).
- Ik heb via de laptop-speaker afgespeeld: "Hé Sam, kijk naar links". SAM herkende het en draaide naar links. "Hé Sam, hoe laat is het" gaf: "Het is 3 uur 44".
- Nog niet getest met een echte menselijke stem op een paar meter afstand. Is hij dan te doof, verhoog dan `versterking`. Reageert hij op ruis, verlaag die dan.

## Nieuw op 16-12 (middag)
- **Gezichten volgen** (`extra.py`, gratis en offline): het brein haalt ±6 camerabeelden per seconde op en zoekt een gezicht met YuNet (`modellen\`). Ziet het iemand, dan kijkt SAM die persoon aan (`/api/gezicht`, firmware v2.0) en wordt even blij. Zijn eigen rondkijken en het volgen van beweging pauzeren zolang hij een gezicht ziet.
- **Groeten**: heeft hij je meer dan 30 minuten niet gezien, dan zegt hij "Goedemorgen!", "Hé, daar ben je weer!" en dergelijke.
- **Nieuwe commando's**:
  - timer: "zet een timer van vijf minuten", "timer dertig seconden", "hoe lang nog", "stop de timer";
  - wekker: "wekker om zeven uur", "maak me wakker om half acht" (altijd 's ochtends), "zet de wekker uit";
  - weer: "wat is het weer". Dit gebruikt open-meteo.com, gratis en zonder account. Zet je eigen plaats in `instellingen.json` (`breedtegraad`, `lengtegraad`); standaard is het midden van Nederland;
  - "zing een liedje", "doe een dansje", "zie je mij";
  - "open youtube", "open google", "open spotify", "open netflix", "open het nieuws", "open buienradar", "open de radio" (opent in je browser).
- **AI (Gemini), optioneel**: zie `ai.py`. Alleen zinnen die SAM niet kent, gaan als geluid naar Gemini. Dat kost ongeveer $0,0005 per vraag, met een harde maandlimiet `ai_maandlimiet_usd` (standaard $2) in `instellingen.json`. De kosten staan in `ai_kosten.json`.
  - **Aanzetten**: maak een Gemini API-sleutel aan op aistudio.google.com, met je eigen account. Maak in deze map het bestand `gemini_sleutel.txt` en zet daar alleen de sleutel in. Herstart het brein. Het venster toont dan "AI: aan".
  - Zonder dat bestand blijft de AI uit en zegt SAM eerlijk dat hij het niet snapt.
  - Getest 16-12 met Marco's gratis sleutel: vragen werken (2 tot 8 s); zoekopdrachten worden goed uitgeschreven ("Ed Sheeran", "kattenfilmpjes").
- **Zoeken op YouTube**: zeg "Sam, zoek op YouTube". SAM vraagt "Wat moet ik zoeken?" en luistert dan één zin vrij. Die zoekopdracht opent hij in de browser.
  - Gratis werkt dit met het kleine model. Gewone Nederlandse woorden gaan goed ("grappige honden", "recept voor pannenkoeken"), namen en Engels vaak niet ("Ed Sheeran" werd "het iran").
  - Met de Gemini-sleutel schrijft Gemini de zoekopdracht uit. Dat kost ongeveer $0,0003 per keer.
- **Afspelen op YouTube** (`youtube.py`):
  - "Sam, speel op YouTube": SAM vraagt wat, en speelt meteen het eerste filmpje af.
  - Na "zoek op YouTube" kun je zeggen "speel nummer twee" of "speel de derde".
  - Werkt zonder account: het brein leest de gewone zoekpagina. Bouwt YouTube die pagina om, dan laat hij alleen de zoekresultaten zien.
- **De AI kan ook dingen doen** (16-12): staat de sleutel erin, dan mag Gemini een actie kiezen. Bijvoorbeeld een filmpje afspelen ("speel Human Nature van Michael Jackson"), nummer N uit de zoekresultaten, een vast commando ("kun je even naar links kijken?") of een timer. Vaste commando's tellen alleen nog als bijna alle gehoorde woorden erbij passen; anders gaat de zin naar de AI.
- **Reclame overslaan** (`overslaan.ps1`): na het starten van een filmpje kijkt het brein 2 minuten lang elke 1,5 s naar het scherm, met de tekstherkenning van Windows (offline). Ziet hij "Overslaan" of "Skip", dan klikt hij één keer en zet de muis terug. Zeg je "Sam, sla de reclame over", dan let hij nog 20 s op.
  - Getest op een nagemaakt beeld; met een echte YouTube-reclame nog niet getest.
  - De knop moet zichtbaar zijn op het hoofdscherm, en YouTube moet het actieve venster zijn (veiligheid: zo klikt hij nooit op "overslaan" in een ander programma).
  - 16-12 hersteld: bij 200 % beeldschaal zag het script maar een kwart van het scherm. Het is nu DPI-bewust. Controleren kan met `overslaan.ps1 -Toon` (laat zien wat hij leest).
- **Geluid en media op de pc**: "harder", "zachter", "veel harder", "geluid uit/aan", "pauze", "ga verder", "volgende filmpje". Dit gebruikt de gewone mediatoetsen van Windows, dus het werkt ook voor YouTube in de browser.
- **Volgend nummer** (16-12): een filmpje start nu als een tijdelijke YouTube-afspeellijst (`watch_videos`) met de volgende 9 zoekresultaten erachter. "Volgend nummer" of "vorige nummer" gaat dus met de mediatoets in **hetzelfde tabblad** verder. Dezelfde opdracht binnen 60 s opent niet nog een keer. Daarvoor opende hij bij elke "volgende" hetzelfde filmpje in een nieuw venster.
- **Volgende/vorige/pauze** (16-12, getest in Edge): de mediatoets van Windows deed niets in Edge. Nu zet het brein het YouTube-venster vooraan en drukt het Esc + YouTube-sneltoets: Shift+N = volgende, Shift+P = vorige, k = pauze. Esc is nodig, anders komt de toets in de adresbalk of het menu terecht. Gebruik geen Alt-truc om het venster vooraan te zetten: dat zet het Edge-menu aan.
- **Eigen Edge-venster** (`edge_bediening.py`, 16-12): YouTube opent nu in één eigen Edge-venster, met een apart profiel in `edge_profiel_sam` en een debugpoort die alleen op 127.0.0.1 luistert. Het brein stuurt dat venster rechtstreeks aan:
  - een nieuw filmpje komt in **hetzelfde tabblad** (er spelen nooit twee tegelijk);
  - volgende, vorige en pauze gaan via de YouTube-speler zelf;
  - de knop "Overslaan" wordt aangeklikt zodra hij in de pagina staat (elke seconde gecontroleerd), dus zonder schermlezen.
  - Getest: nummer 2 in hetzelfde tabblad, volgende en vorige. Overslaan nog niet bij echte reclame.
  - Lukt het eigen venster niet, dan valt het brein terug op de gewone browser, de toetsen en `overslaan.ps1`.
  - Het profiel is apart: daar ben je niet ingelogd op YouTube. Een melding over cookies klik je zelf één keer weg.
- **16-12, ronde 2:**
  - **Volume** gaat nu rechtstreeks via Windows Core Audio (`volume.ps1`). De volumetoetsen deden niets. "Harder" is +10%, "veel harder" +20%; het nieuwe volume staat in het venster.
  - **Overslaan:** een nagebootste `.click()` negeert YouTube, en de onzichtbare knop gaf steeds "overgeslagen". Nu klikt het brein alleen als er echt reclame loopt (`ad-showing`) en de knop zichtbaar is, met een echte muisklik via het debugprotocol (`Input.dispatchMouseEvent`). Nog niet getest bij echte reclame.

## 16-12 avond: wat van StackChan en Xiaozhi is overgenomen (ideeën, eigen code)
**Brein (werkt nu, getest met Gemini):**
- **Meerdere acties in één zin** ("zet het volume op 30 procent en speel Adele"). `acties` is een lijst in het antwoord van de AI.
- **"Sam, wat zie je?"**: foto van `/foto.jpg` gaat naar Gemini, en die beschrijft hem (`ai.kijk`).
- **Opzoeken op internet**: Google-zoeken in Gemini voor actuele vragen (`ai.zoek_internet`).
- **Herinneringen met tekst**: zetten, opnoemen, wissen. Bewaard in `herinneringen.json`, dus ook na een herstart.
- **Kop naar een hoek** (AI kiest pan/kantel), **volume op een percentage**, **oogstijl met de stem**, **helderheid** (werkt pas met firmware 2.1).
- **Toestand** gaat mee naar de AI: oogstijl, kopstand, wifi, pc-volume, welk YouTube-nummer speelt, timer, wekker, herinneringen. Zo kan hij antwoorden op "hoe heet dit nummer?" en "hoe lang nog?".
- Gesprek onthouden: dat deed het al (laatste 6 regels).

**Firmware 2.1 (OP SAM sinds 16-12 20:55):**
- ademen (ogen licht op en neer);
- plaatjes over de ogen (hart, boze ader, zweetdruppel, duizelig, blosjes), vanzelf bij liefdevol, boos, bezorgd, verward en verlegen, of via `/api/uitdrukking?v=hart&vms=3000`;
- tijdens het praten kleine knikjes en daarna terug naar de oude stand;
- kopje op bij luisteren (alleen als het brein "Sam" hoort, `&kop=1`);
- snel opzij kijken en terug als vierde levensbeweging;
- helderheid (`/api/instelling?helder=0..100`) en ademen aan/uit (`ademen=0/1`).
- Versie 2.0 staat in `../vervallen/SAM_firmware_v2_0_backup_16-12`.
- Lokaal compileren lukt niet meer: Slim app-beheer blokkeert `arduino-cli.exe` (NIET uitzetten). Bouwen gebeurt nu op GitHub: github.com/mdapalma1/sam-robot. Elke push bouwt de firmware; het nieuwste .bin staat onder Releases "firmware-nieuwste". 16-12 20:55: 2.1 via OTA op SAM gezet, status OK.

## 16-12 nacht: beter luisteren (`luisteren.py`)
- **Spraakmeter** (Silero VAD, `modellen/silero_vad.onnx`, MIT, 2 MB, via onnxruntime). Herkent Vosk iets terwijl er minder dan 0,16 s echte stem in zat, dan negeert het brein dat ("genegeerd, geen stem gehoord"). Dat helpt tegen muziek en geruis. Naar Gemini gaat alleen het gesproken deel (stilte ervoor en erna eraf, dus goedkoper).
  - Getest: stilte 0,04, ruis 0,11, computerstem 1,00; 80x sneller dan echt.
  - NIET getest met SAM's eigen microfoon (SAM stond uit). Hoort hij je niet meer? Zet `"spraakmeter": false` in `instellingen.json`.
  - Downloaden: https://github.com/snakers4/silero-vad/raw/master/src/silero_vad/data/silero_vad.onnx naar `modellen/`.
- **Fuzzy commando's** (rapidfuzz): "kijk links" → "kijk naar links", "geluid wat harder" → "geluid harder", andere woordvolgorde mag. Drempel 86/100.
- **Niet gelukt, geblokkeerd door Slim app-beheer** (ongetekende DLL's, beveiliging NIET uitzetten):
  - ruisfilter RNNoise (`pyrnnoise`);
  - openWakeWord (heeft scikit-learn nodig). Een eigen "Sam"-model moet daarnaast getraind worden (Colab-notebook van openWakeWord). Wekwoord blijft dus Vosk.
- Geïnstalleerd in de x64-Python: rapidfuzz, onnxruntime, openwakeword, pyrnnoise (de laatste twee werken niet, zie hierboven).

## 17-12 nacht (zonder SAM gebouwd, nog niet met SAM getest)
- **Gezichten herkennen** (SFace, `modellen/face_recognition_sface_2021dec.onnx`, Apache-2.0, 37 MB, uit opencv_zoo):
  - "Sam, onthoud mijn gezicht": 3-4 s recht in de camera kijken. Naam uit `instellingen.json` → `"naam"` (standaard Marco).
  - "Sam, ken je mij?" / "wie ben ik?", en "Sam, vergeet mijn gezicht".
  - Groet met naam ("Hé Marco, daar ben je weer!"). Een onbekende: "Jou ken ik nog niet. Wie ben jij?"
  - De AI weet wie de camera ziet.
  - Kenmerken staan ALLEEN lokaal in `gezichten.json` (staat in .gitignore, gaat nooit naar GitHub of Google).
  - Getest: het model laadt (0,07 s per gezicht), en leren/herkennen werkt technisch. Met een echt gezicht nog niet getest.
- **Bevestigen bij twijfel** (zonder AI, of als het AI-budget op is): lijkt wat je zei half op een commando (65-85/100), dan vraagt SAM "Bedoel je: ...?". Antwoord binnen 10 s "ja" of "nee", zonder "Sam".
- Nieuwe commando's: "kijk naar boven", "kijk naar beneden".
- **`test_brein.py`**: test zonder SAM (Windows-stem → Vosk → commando). 17-12: 14/14 goed.

## 17-12: dansjes, programma's, firmware 2.2
- **Dansjes** (StackChan dance.h): blij, robot, paniek, rondkijken, disco. "Sam, doe de robot dans", "Sam, paniek!", "Sam, kijk eens rond", "Sam, doe een disco dansje". De AI kan ook kiezen (actie `dans`).
- **Programma's openen** (Xiaozhi "PC desktop operation"), alleen een vaste lijst: notities (Kladblok), rekenmachine, verkenner, paint, instellingen, downloads, agenda, camera, klok, mail. "Sam, open notities". Andere programma's weigert hij.
- **Fuzzy strenger**: "open" alleen werd eerst "open youtube". Nu telt ook de woordvolgorde mee.
- Alle woorden in de commando's bestaan in het Vosk-model. "kladblok", "robotdans" en "taakbeheer" bestaan niet en zijn vervangen. `test_brein.py`: 19/19.
- **Firmware 2.2** (via GitHub gebouwd, NOG NIET op SAM, want SAM staat uit):
  - de ogen dwalen af en toe een beetje af, zonder dat de kop beweegt (StackChan idle_expression);
  - `/api/tekst?t=...&ms=...`: tekst op het scherm. Het brein gebruikt dit om de laatste 10 s van de timer af te tellen, en bij "hoe lang nog" (mm:ss).

## 17-12 nacht, ronde 2 (ideeën uit 9 andere open-source projecten; nog niet met SAM getest)
- **Blijvend geheugen** (Reachy Mini `memory.py`): "Sam, onthoud dat ik van Céline Dion houd" → de AI bewaart het feit (max 60) in `geheugen.json` (alleen lokaal, staat in .gitignore) en krijgt het bij elke vraag mee. "Sam, vergeet dat van Céline Dion" wist het.
- **Stemfilter** (Open-LLM-VTuber `tts_preprocessor`): sterretjes, links en emoji worden niet meer voorgelezen.
- **Doorluisteren na een vraag** (wire-pod `newVoiceRequest`): eindigt SAM met een vraag, dan mag je 8 s antwoorden zonder "Sam", ook met de AI.
- **Dommelen** (Reachy Mini): 20 min niemand gezien of gehoord → SAM valt zelf in slaap. Een gezicht of "Sam" wekt hem. Instellen met `"dommelen_na_minuten"` in instellingen.json (0 = nooit). "Ga slapen" blijft slapen tot "word wakker".
- **Firmware 2.2**, nog een stap: het oog aan de kant waar hij heen kijkt wordt tot 18 % groter (idee RoboEyes "curiosity", zelf gebouwd, GPL-code niet gebruikt). Uitzetten: `/instelling?nieuwsgierig=0`.
- Lijst van alle projecten en wat ze hebben: `Downloads\SAM\documenten\opensource_functies_ronde2_17-12.md`.

## 17-12 nacht, ronde 3 (nog niet met SAM getest)
- **Karakters** (Reachy Mini profiles): "Sam, wees eens grappig" / "wees eens rustig" / "wees een butler" / "wees een piraat" / "praat als voor een kind" / "doe weer gewoon". De keuze blijft bewaard in `karakter.txt` (lokaal), en de AI past zijn toon aan. Vaste commando's blijven hetzelfde.
- **Firmware 2.2**: een denkwolkje met drie puntjes tijdens het nadenken, en een draaiende wereldbol rechtsboven tijdens het opzoeken op internet (idee maxheadbox, zelf getekend).
- `test_brein.py`: 22/22.

## 17-12: KLAP (nog niet met SAM getest)
- Een **harde knal** in de kamer, of **"Sam, boem!"** / "pats" / "kaboem" / "bam":
  - een witte flits;
  - **barsten in het glas** vanuit een inslagpunt;
  - **één oog wordt dik**, het andere knijpt half dicht;
  - de kop klapt weg;
  - draaiende sterretjes;
  - na 6,5 s gaan de barsten weg en zit er een **pleister** op die plek;
  - na 10 s is hij hersteld.
  Bij "boem" zegt het brein er iets bij ("Au! Wat was dat?").
- Firmware: `/api/klap`. In de status staat `klappen` (aantal).
- De drempel voor "harde knal" (30× achtergrond en > 6000) is een gok en moet met SAM worden afgesteld. Hoogstens 1 klap per 15 s. Uit met micReageren.

## 17-12: grapjes (`grapjes.py` + firmware 2.2 `/api/effect`), zonder AI, nog niet met SAM getest
| Zeg / doe | Wat SAM doet |
|---|---|
| "Sam, nies eens" (en soms vanzelf, ± elke 1-2,5 uur als hij je ziet) | "ha... ha..." TSJOE!, snotbel, "Pardon!". Zeg binnen 15 s "gezondheid" (zonder Sam) → "Dank je wel!" |
| Discodansje | 50 % kans op de hik (een minuut lang). "Boe!" (zonder Sam) jaagt hem weg |
| Hand snel heen en weer voor de camera, of "Sam, ik ga je kietelen" | ogen dichtgeknepen, kop wiebelt, "hihi"/"haha", blosjes |
| "Sam, kiekeboe" (spel, 90 s), of vanzelf als je dichtbij bent en je gezicht even weg is | "Kiekeboe! Daar ben je!" |
| "Sam, wie het eerst knippert" | staart zonder knipperen, verliest expres, met een traan |
| Lamp ineens aan (fel licht) of "Sam, zet je zonnebril op" | zonnebril op zijn ogen |
| "Sam, kijk me diep in de ogen" / "hypnose" | spiraalogen, kop deint, "Ja... meester..." |
| "Sam, deel door nul" / "wat is de zin van het leven" | kortsluiting: storingsstrepen, kop zakt, laadrondje, rookwolkjes ("...tweeënveertig") |
| "Volgend nummer" | 20 % kans: traan, "Ah, die vond ik net zo mooi..." |
| 10 min niemand praat tegen hem terwijl hij je ziet | zucht, rolt met zijn ogen, "Ik verveel me", dansje |

Met de AI (geen extra kosten, zit in dezelfde vraag): bij een onzinnige of te moeilijke vraag kan de AI zelf "kortsluiting" kiezen, en op verzoek een grapje doen.
Camera-grapjes uitzetten: `"grapjes": false` in instellingen.json. De drempels (kietelen, licht, kiekeboe) zijn met testbeelden gecontroleerd, maar moeten met SAM worden afgesteld. `test_brein.py`: 34/34.

## 17-12: snellere stem en ogen-simulator
- **Stem ± 1 s sneller**: de Windows-stem draait nu in één PowerShell die blijft openstaan. Gemeten: 0,03 s per zin in plaats van 1,1 s. Alleen de eerste zin na het starten duurt nog 1,4 s, en die wordt bij de start al opgewarmd. Lukt het niet, dan gaat het vanzelf op de oude manier.
- "Zin voor zin praten" is NIET gebouwd. Het maken van de stem duurt even lang voor 4 als voor 190 tekens (± 1,1 s, het opstarten van PowerShell), dus opknippen levert niets op. De blijvende stem lost het echte probleem op.
- **Ogen-simulator** (`simulator/`): GitHub tekent met de echte `ogen.h` alle uitdrukkingen, stijlen, effecten en de klap als plaatjes en GIF's. Te downloaden: release "ogen-voorbeeld" op github.com/mdapalma1/sam-robot (ogen-voorbeeld.zip). Lokaal staat een kopie in `Downloads\SAM\documenten\ogen-voorbeeld`. Na de eerste blik aangepast: grotere traan, kleiner dik oog, "pfff" niet meer over het oog.
