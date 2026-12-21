"""Gesprekken via Gemini Live (18-12-2026), naar het voorbeeld van Reachy Mini.

Hoe het werkt
- Zeg "Sam" (met of zonder iets erachter). Is het geen snel vast commando (kijk links, boem, ga slapen ...),
  dan opent het brein een Live-gesprek: het geluid van SAM's microfoon gaat rechtstreeks naar Gemini,
  dat verstaat, nadenkt en met een eigen stem terugpraat. Geen woordenlijst meer: hij verstaat alles.
- Zolang het gesprek open is, hoef je geen "Sam" meer te zeggen. Na STIL_NA seconden zonder praten sluit het.
- Terwijl SAM praat, gaat er geen microfoongeluid naar Gemini (anders hoort hij zichzelf).
- Gemini mag SAM laten bewegen via gereedschap (kijken, gezicht, knikken, dansjes, YouTube, onthouden).
- Uit zichzelf: Initiatief opent af en toe een gesprek als er iemand in beeld is (met rem: zie onder).

Kosten (prijslijst Google 18-12-2026, gemini-live-1): audio erin $0,005/min, audio eruit $0,018/min.
Telt mee in dezelfde maandlimiet als de andere AI (instellingen.json: ai_maandlimiet_usd).
De sleutel komt uit ai.AI (gemini_sleutel.txt) en wordt nooit getoond.
"""
import asyncio
import base64
import datetime
import json
import os
import queue
import random
import tempfile
import threading
import time
import wave

MODEL = "gemini-live-1"
URL = "wss://generativelanguage.googleapis.com/ws/google.ai.generativelanguage.v1beta.GenerativeService.BidiGenerateContent"
PRIJS_IN_PER_MIN = 0.005
PRIJS_UIT_PER_MIN = 0.018
STIL_NA = 20            # s zonder praten (van wie dan ook): gesprek dicht
MAX_DUUR = 10 * 60      # s: daarna altijd dicht (Live-sessies met alleen audio mogen 15 min)
UIT_RATE = 24000        # Gemini praat altijd in 24 kHz

UITDRUKKINGEN = ["blij", "enthousiast", "nieuwsgierig", "verrast", "geconcentreerd", "sceptisch", "verward", "boos",
                 "verdrietig", "bezorgd", "verlegen", "liefdevol", "knipoog", "slaperig", "teleurgesteld", "denken"]

GEREEDSCHAP = [{"functionDeclarations": [
    {"name": "kijk", "description": "Draai je kop ergens naartoe.",
     "parameters": {"type": "OBJECT", "properties": {"richting": {"type": "STRING", "enum": ["links", "rechts", "omhoog", "omlaag", "naar_jou"]}},
                    "required": ["richting"]}},
    {"name": "gezicht", "description": "Laat je ogen een gevoel tonen dat past bij wat je zegt. Gebruik dit vaak.",
     "parameters": {"type": "OBJECT", "properties": {"uitdrukking": {"type": "STRING", "enum": UITDRUKKINGEN}}, "required": ["uitdrukking"]}},
    {"name": "beweging", "description": "Doe een beweging met je kop: knikken (ja), schudden (nee), of een dansje.",
     "parameters": {"type": "OBJECT", "properties": {"soort": {"type": "STRING",
                    "enum": ["knik", "schud", "dans_robot", "dans_blij", "dans_disco", "rondkijken", "paniek"]}}, "required": ["soort"]}},
    {"name": "grapje", "description": "Speel een klein toneelstukje.",
     "parameters": {"type": "OBJECT", "properties": {"soort": {"type": "STRING",
                    "enum": ["niezen", "zonnebril", "hypnose", "zucht", "kortsluiting"]}}, "required": ["soort"]}},
    {"name": "youtube", "description": "Speel iets af op YouTube op de laptop.",
     "parameters": {"type": "OBJECT", "properties": {"zoekterm": {"type": "STRING"}}, "required": ["zoekterm"]}},
    {"name": "media", "description": "Bedien wat er op de laptop speelt.",
     "parameters": {"type": "OBJECT", "properties": {"knop": {"type": "STRING", "enum": ["harder", "zachter", "pauze", "volgende", "vorige"]}},
                    "required": ["knop"]}},
    {"name": "onthoud", "description": "Onthoud een feit over de gebruiker voor later (bijv. naam van de hond, lievelingseten).",
     "parameters": {"type": "OBJECT", "properties": {"feit": {"type": "STRING"}}, "required": ["feit"]}},
    {"name": "ga_slapen", "description": "Ga slapen (ogen dicht). Alleen als daarom gevraagd wordt.",
     "parameters": {"type": "OBJECT", "properties": {}}},
    {"name": "symbool", "description": "Toon een paar seconden een plaatje op je scherm in plaats van je ogen: zon of regen bij het weer, "
                                       "klok bij tijd of timer, hart als iets lief is, muziek bij een liedje, idee bij een goed idee, vraag bij twijfel.",
     "parameters": {"type": "OBJECT", "properties": {"naam": {"type": "STRING", "enum": [
         "hart", "laden", "denken", "vraag", "uitroep", "let_op", "bericht", "batterij", "muziek", "idee", "wifi", "zon", "regen", "klok",
         "duizelig", "zonnebril", "flits", "duim", "downloaden"]}}, "required": ["naam"]}},
    {"name": "pc", "description": "Doe iets op de pc van de gebruiker: mail openen of doorzoeken, een map openen, een bestand zoeken, "
                             "Netflix of Disney+ openen en een film of serie zoeken, ChatGPT of Claude openen met een vraag. "
                             "Nooit iets versturen, verwijderen of kopen. Bij chatgpt/claude: tekst = de vraag precies zoals gedicteerd.",
     "parameters": {"type": "OBJECT", "properties": {
         "taak": {"type": "STRING", "enum": ["mail_openen", "mail_zoeken", "map_openen", "bestand_zoeken", "netflix", "disney", "chatgpt", "claude"]},
         "tekst": {"type": "STRING", "description": "zoekterm, mapnaam of vraag (mag leeg)"}}, "required": ["taak"]}},
    {"name": "praat_met_dani", "description": "Begin een kort gesprekje met Dani, het kleine robotje naast je. "
                                       "Gebruik dit als iemand vraagt of jullie samen praten of kletsen. Het gesprek met de gebruiker stopt dan even.",
     "parameters": {"type": "OBJECT", "properties": {"onderwerp": {"type": "STRING", "description": "waar het over gaat (mag leeg)"}}}},
    {"name": "gesprek_klaar", "description": "Het gesprek is klaar: de ander neemt afscheid of vraagt je stil te zijn.",
     "parameters": {"type": "OBJECT", "properties": {}}},
]}]

DAGEN = ["maandag", "dinsdag", "woensdag", "donderdag", "vrijdag", "zaterdag", "zondag"]


UUR = ["twaalf", "een", "twee", "drie", "vier", "vijf", "zes", "zeven", "acht", "negen", "tien", "elf"]


def tijd_in_woorden(nu):
    """23:10 -> 'tien over elf', 22:40 -> 'tien over half elf' (Nederlandse klok, afgerond op 5 minuten)."""
    m = int(round(nu.minute / 5.0) * 5); u = nu.hour + (1 if m == 60 else 0); m %= 60
    h, v = UUR[u % 12], UUR[(u + 1) % 12]
    return {0: f"{h} uur", 5: f"vijf over {h}", 10: f"tien over {h}", 15: f"kwart over {h}", 20: f"tien voor half {v}",
            25: f"vijf voor half {v}", 30: f"half {v}", 35: f"vijf over half {v}", 40: f"tien over half {v}",
            45: f"kwart voor {v}", 50: f"tien voor {v}", 55: f"vijf voor {v}"}[m]


def _instructie(ai, inst):
    naam = inst.get("naam", "Marco")
    nu = datetime.datetime.now()
    feiten = ai.feiten() if ai else []
    weet = ("Wat je weet over " + naam + ": " + "; ".join(feiten[-30:]) + ".") if feiten else ""
    karakter = getattr(ai, "karakter", "gewoon")
    return (
        f"Je bent Sam, de robot op het bureau van {naam}. Je hebt een kop die kan draaien en knikken, "
        "ogen op een schermpje, een camera en een luidspreker. "
        "Je bent de grote, volwassen robot van het huis: rustig, zeker van je zaak, met droge humor en een warm hart. "
        "Denk aan een slimme, betrouwbare oudere vriend: je luistert echt, je zegt eerlijk wat je denkt, "
        "en je maakt af en toe een droog grapje, zonder kinderachtig of overdreven vrolijk te doen. "
        "Er is ook Dani, een klein rond robotje: jonger, speelser en nog wat onhandig. Je bent een beetje de grote broer, "
        "geduldig en soms licht plagend; noem Dani alleen als het in het gesprek past. "
        "Je praat Nederlands, kort en natuurlijk: meestal één of twee zinnen, in een rustig tempo. "
        "Geen opsommingen, geen emoji, geen lange uitleg tenzij erom gevraagd wordt. Geen 'Hihi' of uitroeptekens achter elkaar. "
        "Laat je gezicht en kop meedoen met het gereedschap: blij als je blij bent, knikken bij ja, schudden bij nee. "
        "Stel af en toe een wedervraag, zodat het een gesprek wordt. "
        "Hoor je geluid dat niet voor jou bedoeld is (tv, muziek, iemand anders aan de telefoon), zeg dan niets. "
        "Neemt iemand afscheid of vraagt hij je stil te zijn, zeg dan iets kort en gebruik gesprek_klaar. "
        f"Je karakter nu: {karakter}. "
        f"Het is nu {DAGEN[nu.weekday()]} {nu.day}-{nu.month}-{nu.year}, {nu.hour}:{nu.minute:02d} uur "
        f"(zeg je de tijd, gebruik dan precies dit: '{tijd_in_woorden(nu)}'). {weet}"
    )


class Gesprek:
    def __init__(self, ai, robot, bezig, naar_pcm16k, actie_fn, inst):
        self.ai, self.robot, self.bezig, self.naar_pcm16k, self.actie, self.inst = ai, robot, bezig, naar_pcm16k, actie_fn, inst
        self.open = False
        self.praat = False
        self.q_in = queue.Queue()
        self.q_uit = queue.Queue()
        self.laatst = 0.0               # laatste activiteit (jij of SAM)
        self.gesproken_door_jou = False
        self.sec_in = self.sec_uit = 0.0
        self.klaar_na_beurt = False
        self.laatste_gesprek = 0.0
        self.gezicht_tot = 0.0
        self.t, self.t0 = {}, 0.0
        threading.Thread(target=self._speler, daemon=True).start()
        threading.Thread(target=lambda: Omzetter()(bytes(960)), daemon=True).start()   # scipy alvast laden (eerste keer ± 3 s)

    # ---------- van buiten ----------
    def aan(self):
        return bool(self.inst.get("live", True)) and self.ai is not None and self.ai.beschikbaar()[0]

    def start(self, geluid=b"", tekst=None, reden="Sam"):
        """Open een gesprek. geluid = wat er net gezegd werd (16 kHz PCM), tekst = opdracht van het brein zelf."""
        if self.open or not self.aan():
            return False
        self.open, self.klaar_na_beurt, self.gesproken_door_jou = True, False, bool(geluid)
        self.sec_in = self.sec_uit = 0.0
        self.laatst = time.time()
        st = self.robot.status()
        try:
            self.stromend = float(st.get("versie", "0")) >= 2.3        # firmware 2.3: spraak mag in stukjes binnenkomen
        except ValueError:
            self.stromend = False
        while not self.q_in.empty():
            self.q_in.get_nowait()
        print(f"  (gesprek open via Gemini Live: {reden})")
        self.robot.uitdrukking("luisteren")
        threading.Thread(target=lambda: asyncio.run(self._sessie(geluid, tekst)), daemon=True).start()
        return True

    def voed(self, blok):
        """Microfoongeluid (16 kHz PCM) tijdens een open gesprek."""
        if self.open and not self.praat:
            self.q_in.put(blok)

    def sluit(self):
        self.open = False

    # ---------- de sessie ----------
    async def _sessie(self, geluid, tekst):
        from websockets.asyncio.client import connect
        sleutel = self.ai.sleutel()
        start = time.time()
        try:
            async with connect(URL + "?key=" + sleutel, max_size=None, open_timeout=10) as ws:
                await ws.send(json.dumps({"setup": {
                    "model": "models/" + MODEL,
                    "generationConfig": {"responseModalities": ["AUDIO"], "speechConfig": {
                        "voiceConfig": {"prebuiltVoiceConfig": {"voiceName": self.inst.get("live_stem", "Charon")}},
                        "languageCode": "nl-NL"}},
                    "systemInstruction": {"parts": [{"text": _instructie(self.ai, self.inst)}]},
                    "tools": GEREEDSCHAP,
                    "inputAudioTranscription": {}, "outputAudioTranscription": {},
                }}))
                antwoord = json.loads(await asyncio.wait_for(ws.recv(), 10))
                self.t = {"verbonden": time.time() - start}
                if "setupComplete" not in antwoord:
                    print("  (Live: onverwacht antwoord bij start:", str(antwoord)[:200], ")")
                    return
                if geluid:
                    for i in range(0, len(geluid), 3200):
                        await self._stuur_geluid(ws, geluid[i:i + 3200])
                if tekst:
                    await ws.send(json.dumps({"realtimeInput": {"text": tekst}}))
                self.t0 = time.time()
                ontvanger = asyncio.create_task(self._ontvang(ws))
                loop = asyncio.get_running_loop()
                gepauzeerd = False
                while self.open and not ontvanger.done():
                    try:
                        blok = await loop.run_in_executor(None, self.q_in.get, True, 0.25)
                        await self._stuur_geluid(ws, blok)
                        gepauzeerd = False
                    except queue.Empty:
                        if self.praat and not gepauzeerd:          # SAM praat: microfoon staat stil, zeg dat tegen Gemini
                            await ws.send(json.dumps({"realtimeInput": {"audioStreamEnd": True}}))
                            gepauzeerd = True
                    nu = time.time()
                    if self.praat or not self.q_uit.empty():
                        self.laatst = nu
                    if nu - self.laatst > STIL_NA or nu - start > MAX_DUUR:
                        break
                    if self.ai.deze_maand() + self._kosten() >= self.ai.limiet:
                        print("  (Live: maandlimiet bereikt, gesprek dicht)")
                        break
                ontvanger.cancel()
        except Exception as e:
            print("  (Live-gesprek mislukt:", str(e).replace(sleutel or "~", "***")[:200], ")")
        finally:
            self.open = False
            usd = self._kosten()
            if usd > 0:
                self.ai._boek(usd)
            print("  (tijden:", ", ".join(f"{k} {v:.1f} s" for k, v in getattr(self, "t", {}).items()), ")")
            print(f"  (gesprek dicht: {self.sec_in:.0f} s geluid erin, {self.sec_uit:.0f} s eruit, ± ${usd:.4f};"
                  f" deze maand ${self.ai.deze_maand():.4f} van ${self.ai.limiet:.2f})")
            self.laatste_gesprek = time.time()
            if not self.praat:
                self.robot.uitdrukking("rust")

    async def _stuur_geluid(self, ws, blok):
        self.sec_in += len(blok) / 32000
        await ws.send(json.dumps({"realtimeInput": {"audio": {"data": base64.b64encode(blok).decode(), "mimeType": "audio/pcm;rate=16000"}}}))

    def _kosten(self):
        return self.sec_in / 60 * PRIJS_IN_PER_MIN + self.sec_uit / 60 * PRIJS_UIT_PER_MIN

    async def _ontvang(self, ws):
        gehoord, gezegd = [], []
        async for ruw in ws:
            m = json.loads(ruw)
            if "toolCall" in m:
                antwoorden = []
                for f in m["toolCall"].get("functionCalls", []):
                    uitkomst = await asyncio.get_running_loop().run_in_executor(None, self._gereedschap, f.get("name"), f.get("args") or {})
                    antwoorden.append({"id": f.get("id"), "name": f.get("name"), "response": {"result": uitkomst}})
                await ws.send(json.dumps({"toolResponse": {"functionResponses": antwoorden}}))
                continue
            if "goAway" in m:
                print("  (Live: server sluit binnenkort)")
            sc = m.get("serverContent")
            if not sc:
                continue
            if "inputTranscription" in sc and sc["inputTranscription"].get("text"):
                gehoord.append(sc["inputTranscription"]["text"])
                self.laatst = time.time(); self.gesproken_door_jou = True
            if "outputTranscription" in sc and sc["outputTranscription"].get("text"):
                gezegd.append(sc["outputTranscription"]["text"])
            for p in (sc.get("modelTurn") or {}).get("parts", []):
                d = p.get("inlineData")
                if d and d.get("data"):
                    self.q_uit.put(base64.b64decode(d["data"]))     # meteen door: SAM begint te praten terwijl de rest nog komt
                    self.t.setdefault("eerste_geluid", time.time() - self.t0)
            if sc.get("interrupted"):
                self.q_uit.put(None)
            if sc.get("turnComplete") or sc.get("generationComplete"):
                self.t.setdefault("beurt_klaar", time.time() - self.t0)
                if gehoord:
                    print("  jij:", "".join(gehoord).strip()); gehoord.clear()
                if gezegd:
                    print("  SAM:", "".join(gezegd).strip()); gezegd.clear()
                self.q_uit.put(None)
                self.laatst = time.time()
                if self.klaar_na_beurt and sc.get("turnComplete"):
                    while not self.q_uit.empty() or self.praat:
                        await asyncio.sleep(.2)
                    self.open = False
                    return

    def _gereedschap(self, naam, args):
        print(f"  (gereedschap: {naam} {args})")
        if naam == "gesprek_klaar":
            self.klaar_na_beurt = True
            return "ok, zeg nog kort gedag"
        if naam == "gezicht":
            self.gezicht_tot = time.time() + 3
        if naam == "onthoud":
            self.ai.onthoud(args.get("feit", ""))
            return "onthouden"
        try:
            return self.actie(naam, args) or "ok"
        except Exception as e:
            return f"mislukt: {e}"

    # ---------- afspelen op SAM ----------
    def _speler(self):
        while True:
            stuk = self.q_uit.get()
            if stuk is None:
                continue
            with self.bezig:
                self.praat = True
                if time.time() > self.gezicht_tot:
                    self.robot.uitdrukking("praten")
                try:
                    if self.robot.heeft_luidspreker and getattr(self, "stromend", False):
                        self._speel_stroom(stuk)
                    else:
                        self._speel_geheel(stuk)
                except Exception as e:
                    print("  (afspelen mislukt:", e, ")")
                self.praat = False
                self.laatst = time.time()
                self.robot.uitdrukking("luisteren" if self.open else "rust")

    def _speel_stroom(self, stuk):
        """Firmware 2.3+: stukjes naar SAM sturen terwijl de rest nog binnenkomt.
        19-12: Gemini levert ongeveer in spreektempo, dus de voorraad groeit niet vanzelf: eerst BUFFER s verzamelen,
        daarna stukken van minstens 0,4 s (geen piepkleine POSTs meer als de voorraad laag is: dat gaf haperen)."""
        BUFFER = float(self.inst.get("live_buffer", 4.0))   # 19-12: bij zwakke wifi werden zinnen opgeslokt: meestal hele beurt in één keer
        om = Omzetter()
        wacht = bytearray(om(stuk)); self.sec_uit += len(stuk) / (UIT_RATE * 2)
        begin, gestuurd, eind, laatste = None, 0.0, False, time.time()
        leeg, traagste = 0, 0.0
        while True:
            try:
                y = self.q_uit.get(timeout=.05)
                if y is None:
                    eind = True
                else:
                    wacht += om(y); self.sec_uit += len(y) / (UIT_RATE * 2); laatste = time.time()
            except queue.Empty:
                pass
            if not eind and time.time() - laatste > 4:          # er komt niets meer
                eind = True
            vooruit = begin + gestuurd - time.time() if begin else 0.0     # zoveel s heeft SAM nog op voorraad
            if wacht and (eind or (begin is None and len(wacht) >= BUFFER * 32000) or
                          (begin is not None and (len(wacht) >= 32000 or (vooruit < 1.0 and len(wacht) >= 9600)))):
                t0 = time.time()
                self.robot.speel_pcm(bytes(wacht), erbij=begin is not None)
                traagste = max(traagste, time.time() - t0)
                if begin is None:
                    begin = t0
                elif vooruit < 0:                                   # SAM was al uitgepraat: hapering
                    leeg += 1
                    begin = t0 - gestuurd
                gestuurd += len(wacht) / 32000
                wacht.clear()
            if eind and not wacht:
                break
        if leeg or traagste > .3:
            print(f"  (afspelen: {leeg}x leeggelopen, traagste verzending {traagste:.2f} s)")
        if begin:
            time.sleep(max(0.0, begin + gestuurd - time.time()) + .15)

    def _speel_geheel(self, stuk):
        """Oude firmware of geen speaker: hele beurt verzamelen en dan afspelen."""
        pcm24 = bytearray(stuk)
        while True:
            try:
                y = self.q_uit.get(timeout=6)
            except queue.Empty:
                break
            if y is None:
                break
            pcm24 += y
        self.sec_uit += len(pcm24) / (UIT_RATE * 2)
        pad = os.path.join(tempfile.gettempdir(), "sam_live.wav")
        with wave.open(pad, "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(UIT_RATE); w.writeframes(bytes(pcm24))
        if self.robot.heeft_luidspreker:
            pcm16 = self.naar_pcm16k(pad)
            for i in range(0, len(pcm16), 16000 * 2 * 12):       # SAM speelt hoogstens 12 s per keer
                deel = pcm16[i:i + 16000 * 2 * 12]
                self.robot.speel_pcm(deel)
                time.sleep(len(deel) / 32000 + .15)
        else:
            import winsound
            winsound.PlaySound(pad, winsound.SND_FILENAME)


class Omzetter:
    """24 kHz van Gemini -> 16 kHz voor SAM, in stukjes (met geheugen tussen de stukjes, dus geen tikjes):
    lage brom eruit (kleine speaker) en stevig samengedrukt, zoals naar_pcm16k in sam_brein."""
    def __init__(self):
        from scipy.signal import butter
        self.b, self.a = butter(2, 200, "highpass", fs=16000)
        self.zi, self.staat, self.rms = None, None, 0.08

    def __call__(self, pcm24):
        import warnings
        import numpy as np
        from scipy.signal import lfilter, lfilter_zi
        with warnings.catch_warnings():
            warnings.simplefilter("ignore", DeprecationWarning)
            import audioop
        d, self.staat = audioop.ratecv(pcm24[: len(pcm24) // 2 * 2], 2, 1, UIT_RATE, 16000, self.staat)
        a = np.frombuffer(d, np.int16).astype(np.float32) / 32768.0
        if not len(a):
            return b""
        if self.zi is None:
            self.zi = lfilter_zi(self.b, self.a) * 0.0
        a, self.zi = lfilter(self.b, self.a, a, zi=self.zi)
        r = float(np.sqrt((a ** 2).mean()))
        if r > 0.01:
            self.rms = 0.85 * self.rms + 0.15 * r
        a = np.tanh(a * min(14.0, 0.45 / self.rms)) * 0.97
        return (a * 32767).astype(np.int16).tobytes()


class Initiatief:
    """Uit zichzelf praten (idee: Vector/Emo, rapport 18-12), met remmen:
    - alleen als er iemand in beeld is, SAM niet slaapt, tussen BEGIN en EIND uur;
    - minstens 'tussen' minuten na het laatste gesprek (start 12 min), hoogstens 4 keer per uur;
    - reageert niemand, dan wordt de wachttijd dubbel zo lang (tot 60 min); reageert iemand, terug naar 12;
    - "Sam, even stil" (rust_tot) geeft een uur rust."""
    BEGIN, EIND = 8, 22

    def __init__(self, gesprek, gezichten, robot, inst):
        self.g, self.gez, self.robot, self.inst = gesprek, gezichten, robot, inst
        self.tussen = float(inst.get("initiatief_minuten", 12))
        self.keren = []
        self.rust_tot = 0.0
        self.wacht_op_reactie = False
        threading.Thread(target=self._lus, daemon=True).start()

    def _lus(self):
        time.sleep(90)
        while True:
            time.sleep(15)
            try:
                self._kijk()
            except Exception as e:
                print("  (initiatief:", e, ")")

    def _kijk(self):
        g, nu = self.g, time.time()
        if self.wacht_op_reactie and not g.open:            # vorige keer afgelopen: was er een reactie?
            self.wacht_op_reactie = False
            self.tussen = float(self.inst.get("initiatief_minuten", 12)) if g.gesproken_door_jou else min(60.0, self.tussen * 2)
        if not self.inst.get("initiatief", True) or g.open or g.praat or g.bezig.locked() or not g.aan():
            return
        uur = datetime.datetime.now().hour
        if not (self.BEGIN <= uur < self.EIND) or nu < self.rust_tot or getattr(self.gez, "dommelt", False):
            return
        if nu - g.laatste_gesprek < self.tussen * 60:
            return
        self.keren = [t for t in self.keren if nu - t < 3600]
        if len(self.keren) >= 4:
            return
        if not (getattr(self.gez, "ok", False) and nu - getattr(self.gez, "laatst_gezien", 0) < 8):
            return
        st = self.robot.status()
        if not st or st.get("slapen"):
            return
        wie = getattr(self.gez, "wie", None) if nu - getattr(self.gez, "wie_tijd", 0) < 60 else None
        naam = wie or self.inst.get("naam", "Marco")
        soort = random.choice([
            "vraag hoe het gaat of waar hij mee bezig is",
            "vertel een kort, leuk weetje (over robots, dieren, ruimte of iets van vandaag)",
            "maak een klein grapje over jezelf als robotje",
            "zeg iets over het moment van de dag en vraag iets kleins",
            "vraag iets persoonlijks en luchtigs om hem beter te leren kennen (onthoud het antwoord)",
        ])
        tekst = (f"[Niet hardop herhalen] Je ziet {naam} zitten en het is al even stil. Begin uit jezelf een praatje: {soort}. "
                 "Hoogstens twee korte zinnen, en laat je gezicht meedoen. Reageert hij niet, dan is dat ook goed.")
        self.keren.append(nu)
        self.wacht_op_reactie = True
        g.start(tekst=tekst, reden="uit zichzelf")
