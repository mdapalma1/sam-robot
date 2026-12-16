# SAM — open-source bureaurobotje

SAM is een klein robotje met een kop op een draaibare nek, OLED-oogjes, een camera en een microfoon (Seeed XIAO ESP32S3 Sense).
Een pc-brein laat hem luisteren, praten en dingen doen.

- `SAM_firmware_v2/`: firmware (Arduino, ESP32 core 4.0.0). Wordt bij elke wijziging automatisch gebouwd in GitHub Actions; het `.bin`-bestand staat bij de run onder "Artifacts". Uploaden via `http://sam.local/update`.
- `SAM_firmware_v1_1/`: vorige firmware (ogen en leven, nog zonder praten).
- `pc_brein/`: brein voor Windows (Python): Vosk (offline Nederlands), Windows-stem, gezichtsherkenning (YuNet), optioneel Gemini, YouTube-bediening. Zie `pc_brein/LEESMIJ.md`.
- `gereedschap/`: hulpscripts (oogstijlen maken).

Ideeën overgenomen uit (eigen code, geen kopie): [StackChan](https://github.com/m5stack/StackChan) en [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) (beide MIT).

Licentie: MIT (zie LICENSE). Gemaakt door Marco, Sadaja Books.
