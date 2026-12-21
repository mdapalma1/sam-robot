r"""SAM pc-brein v2.0 (gratis, zonder AI, offline).

Luistert via de microfoon van SAM (TCP-poort 81, ruwe PCM 16 kHz mono), herkent "Hé Sam" en een vaste
lijst commando's met Vosk (Nederlands, offline), stuurt de ogen/kop van SAM via zijn http-API en
antwoordt met een Nederlandse Windows-stem (Microsoft Frank). Zolang SAM geen werkende versterker
heeft, klinkt het antwoord uit de laptop; daarna uit SAM zelf (/api/speel).

Starten:  dubbelklik Start SAM-brein.bat
          (gebruikt de x64-Python in %LOCALAPPDATA%\Programs\Python\Python312-x64: Vosk bestaat niet voor ARM)
Testen zonder SAM:  python sam_brein.py --pc-mic   (luistert via de microfoon van de laptop)

Later (gekozen 16-12-2026: eerst gratis): de AI-stap komt in antwoord_vrij(); de rest blijft zo.
Gedeeld met het praatrobotje: alleen ROBOT_ADRES en de API-namen verschillen.
"""
import argparse
import datetime
import json
import os
import random
import socket
import subprocess
import sys
import tempfile
import threading
import time
import urllib.request
import wave
import winsound

HIER = os.path.dirname(os.path.abspath(__file__))
INSTELLINGEN = os.path.join(HIER, "instellingen.json")
STANDAARD = {"robot": "192.168.178.28", "model": "vosk-model-small-nl-0.22", "stem": "Microsoft Frank",
             "versterking": 20, "breedtegraad": 52.1, "lengtegraad": 5.18}   # weer: standaard midden NL, zelf aanpassen   # de PDM-microfoon van SAM is zacht en heeft een gelijkspanning: filter + x20

# ---------- woorden die Vosk mag horen (vaste grammatica = veel betrouwbaarder dan vrij herkennen) ----------
WEKWOORDEN = ["hé sam", "hee sam", "hey sam", "hoi sam", "sam"]
COMMANDO = {
    # zin (precies zo in de grammatica): (actie, antwoord)
    "hoe laat is het": ("tijd", None),
    "welke dag is het": ("dag", None),
    "kijk naar links": ("kijk:-35:0", "Ik kijk naar links."),
    "kijk naar rechts": ("kijk:35:0", "Ik kijk naar rechts."),
    "kijk omhoog": ("kijk:0:15", "Ik kijk omhoog."), "kijk naar boven": ("kijk:0:15", "Ik kijk omhoog."),
    "kijk naar beneden": ("kijk:0:-25", "Ik kijk omlaag."),
    "kijk omlaag": ("kijk:0:-25", "Ik kijk omlaag."),
    "kijk naar mij": ("kijk:0:0", "Ik kijk naar je."),
    "ga slapen": ("slapen:1", "Welterusten."),
    "word wakker": ("slapen:0", "Goedemorgen!"),
    "hoe gaat het": ("uitdr:blij", ["Met mij gaat het goed. Mijn ogen knipperen nog.", "Prima! Ik heb net nog rondgekeken."]),
    "wie ben jij": ("uitdr:enthousiast", "Ik ben Sam, een klein robotje."),
    "ben je blij": ("uitdr:blij", "Ja, heel blij!"),
    "ben je boos": ("uitdr:boos", "Grrr. Nee hoor, grapje."),
    "ben je verdrietig": ("uitdr:verdrietig", "Een beetje. Praat nog even met me."),
    "knipoog": ("uitdr:knipoog", "Zo dan."),
    "knik": ("knik", "Ja."),
    "schud": ("schud", "Nee."),
    "vertel een grap": ("uitdr:knipoog", ["Waarom is een robot nooit bang? Hij heeft nerven van staal.",
                                           "Wat zegt een robot tegen een andere robot? Hallo, ik bedoel, één nul één."]),
    "andere ogen": ("stijl:volgende", "Wat vind je hiervan?"),
    "dankjewel": ("uitdr:verlegen", "Graag gedaan."),
    "stop": ("uitdr:rust", None),
}
sys.path.insert(0, HIER)
import extra  # noqa: E402
import luisteren  # noqa: E402  (spraakmeter, fuzzy commando's)  (gezichten, timer, wekker, weer, liedje, groeten)
COMMANDO.update({
    # websites en apps op de pc openen (in je standaardbrowser)
    "open youtube": ("open:https://www.youtube.com", "Ik open YouTube."),
    "open notities": ("app:kladblok", "Ik open Kladblok."), "open het notitieblok": ("app:kladblok", "Ik open Kladblok."), "open de rekenmachine": ("app:rekenmachine", "Ik open de rekenmachine."),
    "open de verkenner": ("app:verkenner", "Ik open de verkenner."), "open paint": ("app:paint", "Ik open Paint."),
    "open de instellingen": ("app:instellingen", "Ik open de instellingen."),
    "open mijn downloads": ("app:downloads", "Ik open je downloads."), "open de agenda": ("app:agenda", "Ik open je agenda."),
    "doe de robot dans": ("dans:robot", None), "dans als een robot": ("dans:robot", None), "doe een blij dansje": ("dans:blij", None), "kijk eens rond": ("dans:rondkijken", None),
    "paniek": ("dans:paniek", "Help help help!"),
    "boem": ("klap:", None),
    "nies eens": ("grap:niezen", None), "gezondheid": ("grap:gezondheid", None), "ik ga je kietelen": ("grap:kietel", None),
    "kietelen": ("grap:kietel", None), "zet je zonnebril op": ("grap:zonnebril", None), "kijk me diep in de ogen": ("grap:hypnose", None),
    "hypnose": ("grap:hypnose", None), "wie het eerst knippert": ("grap:staren", None), "wedstrijd staren": ("grap:staren", None),
    "boe": ("grap:boe", None), "kiekeboe": ("grap:kiekeboe", None), "zucht eens": ("grap:zucht", None),
    "deel door nul": ("grap:kortsluiting", None), "wat is de zin van het leven": ("grap:zin", None), "pats": ("klap:", None), "kaboem": ("klap:", None), "bam": ("klap:", None),
    "wees eens grappig": ("karakter:grappig", "Oké, ik ga grappig doen. Hou je vast!"),
    "wees eens rustig": ("karakter:rustig", "Goed. Ik doe rustig."),
    "wees een butler": ("karakter:butler", "Zeker, meneer. Tot uw dienst."),
    "wees een piraat": ("karakter:piraat", "Arr! Kapitein Sam aan boord!"),
    "praat als voor een kind": ("karakter:kind", "Oké, ik praat makkelijk."),
    "doe weer gewoon": ("karakter:gewoon", "Ik ben weer gewoon mezelf."), "wees weer jezelf": ("karakter:gewoon", "Ik ben weer gewoon mezelf."), "doe een disco dansje": ("dans:disco", None),
    "open google": ("open:https://www.google.nl", "Ik open Google."),
    "open spotify": ("open:https://open.spotify.com", "Ik open Spotify."),
    "open netflix": ("open:https://www.netflix.com", "Ik open Netflix."),
    "open het nieuws": ("open:https://nos.nl", "Ik open het nieuws."),
    "open buienradar": ("open:https://www.buienradar.nl", "Ik open Buienradar."),
    "open de radio": ("open:https://www.nporadio2.nl/live", "Ik zet de radio aan."),
    "zie je mij": ("zien", None),
    "zoek op youtube": ("youtube_zoek", None),
    "onthoud mijn gezicht": ("gezicht_leer", None), "leer mijn gezicht": ("gezicht_leer", None),
    "vergeet mijn gezicht": ("gezicht_vergeet", None), "wie ben ik": ("gezicht_wie", None), "ken je mij": ("gezicht_wie", None),
    "sla de reclame over": ("overslaan", "Ik let op de knop."), "reclame overslaan": ("overslaan", "Ik let op de knop."),
    "geluid harder": ("media:harder:5", None), "harder": ("media:harder:5", None), "veel harder": ("media:harder:10", None),
    "geluid zachter": ("media:zachter:5", None), "zachter": ("media:zachter:5", None), "veel zachter": ("media:zachter:10", None),
    "geluid uit": ("media:stil:1", None), "geluid aan": ("media:stil:1", None),
    "pauze": ("media:pauze:1", None), "ga verder": ("media:pauze:1", None), "volgende filmpje": ("media:volgende:1", None),
    "volgend nummer": ("media:volgende:1", None), "volgende nummer": ("media:volgende:1", None), "volgend liedje": ("media:volgende:1", None),
    "vorige nummer": ("media:vorige:1", None), "vorig liedje": ("media:vorige:1", None),
    "speel op youtube": ("youtube_zoek", None),
    "speel nummer een": ("yt_nr:1", None), "speel nummer twee": ("yt_nr:2", None), "speel nummer drie": ("yt_nr:3", None),
    "speel nummer vier": ("yt_nr:4", None), "speel nummer vijf": ("yt_nr:5", None),
    "speel de eerste": ("yt_nr:1", None), "speel de tweede": ("yt_nr:2", None), "speel de derde": ("yt_nr:3", None),
    "hoeveel mensen zie je": ("zien", None),
    # 18-12: groeten en complimenten zonder AI (Vosk hoorde ze niet: ze stonden niet in de woordenlijst)
    "hallo": ("uitdr:blij", ["Hallo!", "Hoi! Fijn dat je er bent.", "Hé, hallo!"]), "hoi": ("uitdr:blij", ["Hoi!", "Hallo!"]),
    "hallo sam": ("uitdr:blij", ["Hallo!", "Hoi! Fijn dat je er bent."]), "dag sam": ("uitdr:blij", ["Dag!", "Hoi!"]),
    "goedemorgen": ("uitdr:blij", ["Goedemorgen! Goed geslapen?", "Goedemorgen!"]), "goedemiddag": ("uitdr:blij", "Goedemiddag!"),
    "goedenavond": ("uitdr:blij", "Goedenavond!"), "welterusten": ("uitdr:slaperig", "Welterusten. Slaap lekker."),
    "doei": ("uitdr:verdrietig", ["Doei! Kom je straks terug?", "Dag! Tot zo."]), "tot straks": ("uitdr:blij", "Tot straks!"),
    "je bent lief": ("uitdr:verlegen", ["Dank je. Jij bent zelf ook niet verkeerd.", "Hm, daar word ik stil van. Dank je."]),
    "jij bent lief": ("uitdr:verlegen", ["Dank je. Jij bent zelf ook niet verkeerd.", "Hm, daar word ik stil van. Dank je."]),
    "lief": ("uitdr:verlegen", "Dank je, dat hoor ik graag."), "braaf": ("uitdr:blij", "Dank je!"), "goed zo": ("uitdr:blij", "Dank je!"),
    "je bent mooi": ("uitdr:verlegen", "Echt? Ik heb mijn ogen extra gepoetst."), "je bent slim": ("uitdr:enthousiast", "Dank je! Ik leer elke dag."),
    "ik hou van jou": ("uitdr:liefdevol", ["Ik ook van jou!", "Ah. Mijn hart gaat sneller tikken. Of is dat mijn klok?"]),
    "je bent stom": ("uitdr:verdrietig", "Ah. Dat vind ik niet leuk."), "dank je": ("uitdr:verlegen", "Graag gedaan."),
    "even stil": ("uitdr:verlegen", None), "wees stil": ("uitdr:verlegen", None), "hou je mond": ("uitdr:verlegen", None),
})
for _z in ("praat met dani", "praat eens met dani", "praten jullie samen", "kletsen jullie maar", "kletsen jullie eens",
           "zeg eens wat tegen dani", "praat maar met dani", "babbel met dani"):
    COMMANDO[_z] = ("samen:", None)         # 21-12: SAM en Dani praten met elkaar (samen.py)

WEKWOORDEN_ZONDER_SAM = {"hallo", "hoi", "hallo sam", "dag sam", "goedemorgen", "goedemiddag", "goedenavond", "welterusten", "doei",
                         "hoe laat is het", "hoe gaat het", "hoe gaat het met je", "wat zie je", "wat voor weer is het",
                         "wat is het weer", "welke dag is het", "ben je er"}   # 19-12: Vosk mist "Sam" vaak; deze vragen zijn duidelijk genoeg
JA, NEE = ("ja", "ja graag", "ja dat bedoel ik", "precies"), ("nee", "nee dank je", "laat maar")
GRAMMATICA = sorted(set(WEKWOORDEN + list(COMMANDO) + extra.EXTRA_GRAMMATICA + list(JA) + list(NEE) + ["[unk]"]))
X = {}   # klok, gezichten, inst (gezet in main)
LUISTERTIJD = 5.0          # seconden na "Hé Sam" om een commando te zeggen
RATE = 16000


def lees_instellingen():
    s = dict(STANDAARD)
    if os.path.exists(INSTELLINGEN):
        s.update(json.load(open(INSTELLINGEN, encoding="utf-8")))
    else:
        json.dump(s, open(INSTELLINGEN, "w", encoding="utf-8"), indent=2)
    return s


# ---------- SAM aansturen ----------
class Robot:
    def __init__(self, adres):
        self.adres = adres
        self.heeft_luidspreker = False
        self.stijl, self.aantal_stijlen = 0, 1

    def api(self, pad, **arg):
        q = "&".join(f"{k}={urllib.parse.quote(str(v))}" for k, v in arg.items())
        try:
            with urllib.request.urlopen(f"http://{self.adres}/api/{pad}?{q}", timeout=1) as r:
                return json.loads(r.read() or b"{}")
        except Exception as e:
            print("  (SAM antwoordt niet:", e, ")")
            return {}

    def status(self):
        s = self.api("status")
        if s:                                       # 18-12: geen antwoord (SAM even druk) = laatste stand houden, niet naar de pc
            self.heeft_luidspreker = bool(s.get("i2s"))
            self.versie = str(s.get("versie", ""))
        self.stijl = int(s.get("stijl", 0))
        st = s.get("stijlen", 13); self.aantal_stijlen = len(st) if isinstance(st, list) else int(st)
        return s

    def uitdrukking(self, n, ms=0, **extra):
        self.api("uitdrukking", n=n, ms=ms, **extra)

    def kijk(self, pan, kantel):
        self.api("kijk", pan=pan, kantel=kantel)

    def speel_pcm(self, pcm16k, erbij=False):
        pad = "/api/speel_erbij" if erbij and getattr(self, "versie", "") >= "2.5" else "/api/speel" + ("?erbij=1" if erbij else "")
        req = urllib.request.Request(f"http://{self.adres}{pad}", data=pcm16k, method="POST",   # 19-12: 2.5 eigen adres voor erbij
                                     headers={"Content-Type": "application/octet-stream"})
        urllib.request.urlopen(req, timeout=10).read()


import urllib.parse  # noqa: E402


# ---------- stem (Windows, Nederlands, offline) ----------
_PS = r"""
Add-Type -AssemblyName System.Runtime.WindowsRuntime
$null=[Windows.Media.SpeechSynthesis.SpeechSynthesizer,Windows.Media.SpeechSynthesis,ContentType=WindowsRuntime]
$null=[Windows.Storage.Streams.DataReader,Windows.Storage.Streams,ContentType=WindowsRuntime]
function Wacht($op,$t){$m=([System.WindowsRuntimeSystemExtensions].GetMethods()|?{$_.Name -eq 'AsTask' -and $_.GetParameters().Count -eq 1 -and $_.GetParameters()[0].ParameterType.Name -eq 'IAsyncOperation`1'})[0].MakeGenericMethod($t);$x=$m.Invoke($null,@($op));$x.Wait(-1)|Out-Null;$x.Result}
$s=New-Object Windows.Media.SpeechSynthesis.SpeechSynthesizer
$v=[Windows.Media.SpeechSynthesis.SpeechSynthesizer]::AllVoices|?{$_.DisplayName -like "*STEM*"}|select -First 1
if($v){$s.Voice=$v}
$st=Wacht ($s.SynthesizeTextToStreamAsync([IO.File]::ReadAllText($args[0],[Text.Encoding]::UTF8))) ([Windows.Media.SpeechSynthesis.SpeechSynthesisStream])
$r=New-Object Windows.Storage.Streams.DataReader($st.GetInputStreamAt(0))
$n=Wacht ($r.LoadAsync([uint32]$st.Size)) ([uint32])
$b=New-Object byte[] $n;$r.ReadBytes($b);[IO.File]::WriteAllBytes($args[1],$b)
"""


_PS_LUS = _PS.replace("$st=Wacht ($s.SynthesizeTextToStreamAsync([IO.File]::ReadAllText($args[0],[Text.Encoding]::UTF8)))",
                      "while($true){$regel=[Console]::In.ReadLine();if($regel -eq $null){break};$d=$regel.Split([char]9);try{" +
                      "$st=Wacht ($s.SynthesizeTextToStreamAsync([IO.File]::ReadAllText($d[0],[Text.Encoding]::UTF8)))")
_PS_LUS = _PS_LUS.replace("[IO.File]::WriteAllBytes($args[1],$b)", "[IO.File]::WriteAllBytes($d[1],$b);[Console]::Out.WriteLine('OK')}catch{[Console]::Out.WriteLine('FOUT')};[Console]::Out.Flush()}")
_STEMPROCES = {}
_STEMSLOT = threading.Lock()


def _snelle_spraak(tekst, stem):
    """17-12: één PowerShell die blijft draaien (scheelt ± 1 s per zin). None als het niet lukt."""
    with _STEMSLOT:
        p = _STEMPROCES.get(stem)
        if p is None or p.poll() is not None:
            d = tempfile.mkdtemp(prefix="sam_stem_")
            ps = os.path.join(d, "lus.ps1")
            open(ps, "w", encoding="utf-8-sig").write(_PS_LUS.replace("STEM", stem))
            p = subprocess.Popen(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", ps],
                                 stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True,
                                 encoding="utf-8", creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
            _STEMPROCES[stem] = p
        d = tempfile.mkdtemp(prefix="sam_")
        t, w = os.path.join(d, "t.txt"), os.path.join(d, "s.wav")
        open(t, "w", encoding="utf-8").write(tekst)
        try:
            p.stdin.write(t + chr(9) + w + chr(10)); p.stdin.flush()
            antwoord = p.stdout.readline().strip()
        except Exception:
            antwoord = ""
        if antwoord == "OK" and os.path.exists(w):
            return w
        try:
            p.kill()
        except Exception:
            pass
        _STEMPROCES.pop(stem, None)
        return None


STEM_CACHE = os.path.join(HIER, "stem_cache")


def gemini_spraak(tekst):
    """19-12: dezelfde stem als in de Gemini Live-gesprekken (Marco: één stem). Gemaakt met gemini-3.8-flash-lite-tts
    (± $0,0015 per 10 s), en bewaard in stem_cache/: een zin die al eens gezegd is, kost daarna niets en staat meteen klaar.
    None als het niet lukt (dan de Windows-stem)."""
    import hashlib, base64, re
    inst, ai = X.get("inst", {}), X.get("ai")
    if not inst.get("gemini_stem", True) or not ai:
        return None
    naam = inst.get("live_stem", "Charon")   # 20-12: volwassener dan Puck (Dani)
    w = os.path.join(STEM_CACHE, hashlib.md5((naam + "|" + tekst).encode("utf-8")).hexdigest() + ".wav")
    if os.path.exists(w):
        return w
    if not ai.beschikbaar()[0]:
        return None
    model = inst.get("tts_model", "gemini-3.8-flash-lite-tts")
    body = {"contents": [{"parts": [{"text": tekst}]}],
            "generationConfig": {"responseModalities": ["AUDIO"], "speechConfig": {
                "voiceConfig": {"prebuiltVoiceConfig": {"voiceName": naam}}, "languageCode": "nl-NL"}}}
    req = urllib.request.Request(f"https://generativelanguage.googleapis.com/v1beta/models/{model}:generateContent",
                                 data=json.dumps(body).encode(), method="POST",
                                 headers={"Content-Type": "application/json", "x-goog-api-key": ai.sleutel()})
    try:
        with urllib.request.urlopen(req, timeout=15) as r:
            d = json.loads(r.read())
        deel = next(p["inlineData"] for p in d["candidates"][0]["content"]["parts"] if "inlineData" in p)
        pcm = base64.b64decode(deel["data"])
        if pcm[:4] == b"RIFF":                      # 19-12: Google stuurt een heel WAV-bestand: kop eraf, anders klinkt die kop als ruis
            import io
            with wave.open(io.BytesIO(pcm)) as f:
                rate_wav, pcm = f.getframerate(), f.readframes(f.getnframes())
            deel = dict(deel, mimeType=f"audio/pcm;rate={rate_wav}")
        rate = int(re.search(r"rate=(\d+)", deel.get("mimeType", "")).group(1)) if "rate=" in deel.get("mimeType", "") else 24000
    except Exception as e:
        print("  (Gemini-stem mislukt, dan de Windows-stem:", str(e)[:120], ")")
        return None
    os.makedirs(STEM_CACHE, exist_ok=True)
    with wave.open(w, "wb") as f:
        f.setnchannels(1); f.setsampwidth(2); f.setframerate(rate); f.writeframes(pcm)
    ai._boek(len(pcm) / (rate * 2) / 10 * 0.0015)
    return w


def maak_spraak(tekst, stem):
    try:
        w = gemini_spraak(tekst)
        if w:
            return w
    except Exception as e:
        print("  (Gemini-stem mislukt:", e, ")")
    try:
        w = _snelle_spraak(tekst, stem)
        if w:
            return w
    except Exception as e:
        print("  (snelle stem mislukt, gewone manier:", e, ")")
    d = tempfile.mkdtemp(prefix="sam_")
    t, w, ps = (os.path.join(d, n) for n in ("t.txt", "s.wav", "s.ps1"))
    open(t, "w", encoding="utf-8").write(tekst)
    open(ps, "w", encoding="utf-8-sig").write(_PS.replace("STEM", stem))
    subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", ps, t, w],
                   check=True, capture_output=True)
    return w


def naar_pcm16k(wav_pad):
    """WAV (willekeurig tempo, 16 bit) -> ruwe PCM 16 kHz mono, zonder extra pakketten."""
    import warnings
    with warnings.catch_warnings():                 # 18-12: melding "audioop is deprecated" niet tonen (werkt in 3.12 gewoon)
        warnings.simplefilter("ignore", DeprecationWarning)
        import audioop
    with wave.open(wav_pad) as w:
        ch, rate, data = w.getnchannels(), w.getframerate(), w.readframes(w.getnframes())
    if os.path.dirname(os.path.abspath(wav_pad)) == STEM_CACHE and rate == 24000 and ch == 1:
        import gesprek                             # 19-12: Gemini-stem precies zo omzetten als in de Live-gesprekken (zelfde klank)
        return gesprek.Omzetter()(data)
    if ch == 2:
        data = audioop.tomono(data, 2, .5, .5)
    data, _ = audioop.ratecv(data, 2, 1, rate, RATE, None)
    try:                                           # 17-12: luider voor SAM's kleine speaker (Windows-stem piekt maar op ± 50 %)
        import numpy as np
        a = np.frombuffer(data, np.int16).astype(np.float32) / 32768.0
        X_ = np.fft.rfft(a); fr = np.fft.rfftfreq(len(a), 1 / RATE)    # lage brom eruit (kleine speaker kan die niet maken),
        X_ *= np.clip((fr - 180) / 220, 0, 1) * (1 + 0.6 * np.exp(-((fr - 2500) / 1200) ** 2))  # en 2-3 kHz iets naar voren
        a = np.fft.irfft(X_, len(a)).astype(np.float32)
        rms = float(np.sqrt((a ** 2).mean())) + 1e-6
        a = np.tanh(a * min(14.0, 0.45 / rms)) * 0.97   # stevig samengedrukt, pieken zacht afgerond: bijna zo luid als een piepje
        data = (a * 32767).astype(np.int16).tobytes()
    except ImportError:
        pass
    return data


def zeg(robot, tekst, stem):
    import ai as _ai
    tekst = _ai.voor_de_stem(tekst)
    if not tekst:
        return
    G = X.get("gesprek")
    if G and (G.open or G.praat):                  # 19-12: Gemini praat al: niet tegelijk met de oude stem erdoorheen
        print("  (oude stem stil tijdens gesprek:", tekst, ")")
        return
    print("  SAM:", tekst)
    if tekst.rstrip().endswith("?"):
        X["vraag_open_tot"] = time.time() + 2      # SAM stelt een vraag: daarna even luisteren zonder "Sam" (idee wire-pod)
    try:
        w = maak_spraak(tekst, stem)
    except Exception as e:
        print("  (stem mislukt:", e, ")")
        return
    with wave.open(w) as f:
        duur = f.getnframes() / f.getframerate()
    robot.uitdrukking("praten")
    if robot.heeft_luidspreker:
        try:
            robot.speel_pcm(naar_pcm16k(w)[: RATE * 2 * 12])
            time.sleep(duur + .3)
        except Exception as e:
            print("  (afspelen op SAM mislukt, dan via de laptop:", e, ")")
            winsound.PlaySound(w, winsound.SND_FILENAME)
    else:
        winsound.PlaySound(w, winsound.SND_FILENAME)
    robot.uitdrukking("rust")


# ---------- acties ----------
MAANDEN = ["januari", "februari", "maart", "april", "mei", "juni", "juli", "augustus", "september", "oktober", "november", "december"]
DAGEN = ["maandag", "dinsdag", "woensdag", "donderdag", "vrijdag", "zaterdag", "zondag"]


VULWOORDEN = {"naar", "is", "het", "een", "je", "jij", "ben", "de", "eens", "even", "maar", "nou", "sam"}


def speciaal(robot, tekst, stem):
    """Commando's met een getal of een opzoekstap. True als afgehandeld."""
    w = set(tekst.split())
    klok, gez = X["klok"], X["gezichten"]
    antwoord, gezicht = None, None
    if "youtube" in w and ("zoek" in w or "speel" in w):
        speel = "speel" in w
        robot.uitdrukking("nieuwsgierig", 3000)
        zeg(robot, "Wat moet ik afspelen op YouTube?" if speel else "Wat moet ik zoeken op YouTube?", stem)
        X["vrij"] = {"tot": time.time() + 8, "doel": "youtube_speel" if speel else "youtube"}
        return True
    if "timer" in w and ("stop" in w or "uit" in w):
        klok.timer_eind = None; antwoord = "De timer is gestopt."
    elif "timer" in w:
        antwoord = klok.zet_timer(tekst); gezicht = "knipoog"
    elif {"hoe", "lang", "nog"} <= w:
        antwoord = klok.hoe_lang()
        if klok.timer_eind:
            r = int(klok.timer_eind - time.time()); robot.api("tekst", t=f"{r // 60}:{r % 60:02d}", ms=5000)
    elif "wekker" in w and "uit" in w:
        klok.wekker = None; antwoord = "De wekker staat uit."
    elif "wekker" in w or {"wakker", "om"} <= w:
        antwoord = klok.zet_wekker(tekst); gezicht = "knipoog"
    elif "weer" in w or "regen" in w:
        robot.uitdrukking("denken", 1500)
        antwoord, gezicht = extra.weer(X["inst"])
    elif ("liedje" in w or "zing" in w) and not w & {"volgend", "volgende", "vorig", "vorige"}:
        gez.pauze(12); extra.liedje(robot); return True
    elif "dansje" in w or "dans" in w or "paniek" in w:
        soort = next((d for d in extra.DANSEN if d in w), "paniek" if "paniek" in w else None)
        if "robot" in w:
            soort = "robot"
        gez.pauze(10); extra.dansje(robot, soort); return True
    else:
        return False
    if gezicht:
        robot.uitdrukking(gezicht, 2500)
    zeg(robot, antwoord, stem)
    return True


def kort(titel, n=70):
    """Titel om hardop te zeggen: zonder emoji en zonder '[Official Video]'-staarten."""
    import re as _re
    t = _re.sub(r"[\[(|].*$", "", titel).strip() or titel
    t = "".join(ch for ch in t if ord(ch) < 0x2000).strip(" -")
    return t[:n]


def zoek_youtube(robot, tekst, geluid, stem, bezig, doel="youtube"):
    """Zoekopdracht uit vrij verstaan (gratis, klein model) of - als de AI-sleutel er is - door Gemini uitgeschreven.
    doel 'youtube' = zoekpagina openen, 'youtube_speel' = eerste filmpje meteen afspelen."""
    import youtube
    with bezig:
        ai = X.get("ai")
        if ai and ai.beschikbaar()[0]:
            robot.uitdrukking("denken", 4000)
            t = ai.schrijf_uit(geluid)
            if t:
                tekst = t
        print("  zoekopdracht:", tekst or "(niets verstaan)")
        if not tekst:
            robot.uitdrukking("verward", 2000); zeg(robot, "Dat verstond ik niet. Zeg het nog eens.", stem); return
        robot.uitdrukking("enthousiast", 2000)
        if doel == "youtube_speel":
            titel = youtube.speel(tekst)
            zeg(robot, f"Ik speel {kort(titel)}." if titel else f"Ik vond niets om af te spelen, dus ik laat de zoekresultaten zien.", stem)
        else:
            try:
                youtube.laatste = youtube.zoek(tekst)
            except Exception:
                youtube.laatste = []
            youtube.open_zoekpagina(tekst)
            zeg(robot, f"Ik zoek {tekst} op YouTube. Zeg speel nummer één, twee of drie.", stem)


def past_goed(tekst):
    """Vaste commando's alleen als bijna alle gehoorde woorden erbij horen. Anders (en de AI staat aan) mag de AI het doen:
    'twee de youtube blij' is geen 'ben je blij'. Zonder AI: altijd ja (zoals voorheen)."""
    ai = X.get("ai")
    if not (ai and ai.sleutel()):
        return True
    zin = zoek_commando(tekst)
    if not zin:
        return False
    vreemd = [w for w in tekst.split() if w not in VULWOORDEN and w not in zin.split()]
    return len(vreemd) <= 1


def zoek_commando(tekst):
    """Precies, of soepel: alle kernwoorden van een commando zitten in wat je zei ("kijk rechts" = "kijk naar rechts").
    Bij twijfel wint het commando met de meeste kernwoorden."""
    if tekst in COMMANDO:
        return tekst
    gezegd = set(tekst.split())
    beste, score = None, 0
    for zin in COMMANDO:
        kern = set(zin.split()) - VULWOORDEN or set(zin.split())
        if kern <= gezegd and len(kern) > score:
            beste, score = zin, len(kern)
    if not beste:                                   # 16-12: fuzzy (rapidfuzz), bv. andere woordvolgorde
        beste = luisteren.lijkt_op(tekst, COMMANDO)
    return beste


def voer_uit(robot, zin, stem):
    actie, antwoord = COMMANDO[zin]
    print("  commando:", zin)
    if isinstance(antwoord, list):
        antwoord = random.choice(antwoord)
    soort, _, rest = actie.partition(":")
    nu = datetime.datetime.now()
    if soort == "samen":
        start_samen(robot, rest or None)
        return
    if soort == "tijd":
        antwoord = f"Het is {nu.hour} uur {nu.minute:02d}." if nu.minute else f"Het is precies {nu.hour} uur."
    elif soort == "dag":
        antwoord = f"Het is {DAGEN[nu.weekday()]} {nu.day} {MAANDEN[nu.month - 1]}."
    elif soort == "media":
        naam, keer = rest.split(":")
        import edge_bediening
        try:
            via_edge = naam in ("volgende", "vorige", "pauze") and edge_bediening.draait() and \
                {"volgende": edge_bediening.volgende, "vorige": edge_bediening.vorige, "pauze": edge_bediening.pauze}[naam]()
        except Exception as e:
            via_edge = False
            print("  (eigen venster:", e, ")")
        if via_edge:
            print("  (speler:", naam + ")")
        elif naam in ("volgende", "vorige", "pauze") and extra.youtube_toets(naam):
            print("  (YouTube-toets", naam + ")")
        else:
            extra.media(naam, int(keer))
            print("  (mediatoets", naam, "x" + keer + ")")
        robot.uitdrukking("knipoog" if naam != "stil" else "verlegen", 1200)
        if naam == "volgende" and X.get("grapjes"):
            X["grapjes"].volgend_nummer()
    elif soort == "app":
        extra.open_programma(rest)
    elif soort == "grap":                       # 17-12: grapjes.py (niezen, kietelen, hypnose, staarwedstrijd ...)
        X["grapjes"].doe(rest)
    elif soort == "klap":                       # 2.2: hij "krijgt een klap": barsten, dik oog, pleister
        X["gezichten"].pauze(9)
        robot.api("klap")
        time.sleep(1.4)
        zeg(robot, random.choice(["Au! Wat was dat?", "Auw, mijn glas!", "Hé! Wie gooide dat?", "Oei... ik zie sterretjes.",
                                  "Dat ging hard. Heeft iemand een pleister?"]), stem)
    elif soort == "karakter":
        if X.get("ai"):
            X["ai"].zet_karakter(rest)
    elif soort == "dans":
        X["gezichten"].pauze(10)
        extra.dansje(robot, rest)
    elif soort == "gezicht_leer":
        naam = X["inst"].get("naam", "Marco")
        X["gezichten"].onthoud(naam)
        robot.uitdrukking("geconcentreerd", 4000)
        antwoord = "Kijk me even recht aan, dan onthoud ik je gezicht."
    elif soort == "gezicht_vergeet":
        X["gezichten"].vergeet(X["inst"].get("naam", "Marco"))
        antwoord = "Ik ben je gezicht vergeten."
    elif soort == "gezicht_wie":
        w = X["gezichten"].wie_zie_ik()
        antwoord = (f"Jij bent {w}!" if w else "Ik herken je niet. Zeg: Sam, onthoud mijn gezicht."
                    if X["gezichten"].ziet_iemand() else "Ik zie niemand.")
    elif soort == "overslaan":
        import youtube
        import edge_bediening
        if edge_bediening.draait() and edge_bediening.sla_reclame_over():
            antwoord = "Overgeslagen."
        elif edge_bediening.draait():
            antwoord = "Ik zie nog geen knop. Ik klik zodra hij komt."
        else:
            if not extra.youtube_vooraan():
                antwoord = "Ik zie geen YouTube openstaan."
            youtube.reclame_wachter(20)
    elif soort == "yt_nr":
        import youtube
        titel = youtube.speel(None, int(rest))
        antwoord = f"Ik speel {kort(titel)}." if titel else "Zoek eerst iets op YouTube."
    elif soort == "open":
        import webbrowser
        robot.uitdrukking("enthousiast", 1500)
        webbrowser.open(rest)
    elif soort == "zien":
        g = X["gezichten"]
        if not g.ok:
            antwoord = "Mijn ogen voor gezichten staan uit."
        elif g.ziet_iemand():
            antwoord = "Ja, ik zie je!" if g.aantal <= 1 else f"Ik zie {g.aantal} mensen."
            robot.uitdrukking("blij", 2000)
        else:
            antwoord = "Nee, ik zie nu niemand."
            robot.uitdrukking("verdrietig", 2000)
    elif soort == "kijk":
        X["gezichten"].pauze(8)
        p, k = rest.split(":")
        robot.kijk(p, k)
    elif soort == "slapen":
        robot.api("instelling", slapen=rest)
    elif soort == "uitdr":
        robot.uitdrukking(rest, 2500)
    elif soort in ("knik", "schud"):
        X["gezichten"].pauze(4)
    if soort == "knik":
        for k in (-12, 8, -12, 0):
            robot.kijk(0, k); time.sleep(.25)
    elif soort == "schud":
        for p in (-18, 18, -18, 0):
            robot.kijk(p, 0); time.sleep(.25)
    elif soort == "stijl":
        robot.status()
        robot.api("instelling", stijl=(robot.stijl + 1) % max(1, robot.aantal_stijlen))
    if antwoord:
        if soort == "slapen" and rest == "1":
            zeg(robot, antwoord, stem); robot.api("instelling", slapen=1)
        else:
            zeg(robot, antwoord, stem)


LIVE_ACTIES = {
    "kijk": {"links": "kijk:-35:0", "rechts": "kijk:35:0", "omhoog": "kijk:0:15", "omlaag": "kijk:0:-25", "naar_jou": "kijk:0:0"},
    "beweging": {"knik": "knik:", "schud": "schud:", "dans_robot": "dans:robot", "dans_blij": "dans:blij", "dans_disco": "dans:disco",
                 "rondkijken": "dans:rondkijken", "paniek": "dans:paniek"},
    "grapje": {"niezen": "grap:niezen", "zonnebril": "grap:zonnebril", "hypnose": "grap:hypnose", "zucht": "grap:zucht", "kortsluiting": "grap:kortsluiting"},
    "media": {"harder": "media:harder:5", "zachter": "media:zachter:5", "pauze": "media:pauze:1", "volgende": "media:volgende:1", "vorige": "media:vorige:1"},
}


def start_samen(robot, onderwerp=None, na_gesprek=False):
    """21-12: gesprekje met Dani in een eigen draad (wacht vanzelf tot SAM klaar is met praten)."""
    def doe():
        import samen
        G = X.get("gesprek")
        if na_gesprek and G:                       # eerst het Live-gesprek met Marco netjes laten aflopen
            t0 = time.time()
            while (G.open or G.praat) and time.time() - t0 < 30:
                time.sleep(.3)
        print("  uitslag samen praten:", samen.praat_samen(robot, X["ai"], X["inst"], onderwerp, X.get("bezig")))
    threading.Thread(target=doe, daemon=True).start()


def live_actie(robot, naam, args):
    """18-12: gereedschap dat Gemini Live mag gebruiken (zie gesprek.py)."""
    if naam == "gezicht":
        robot.uitdrukking(args.get("uitdrukking", "blij"), 3000)
        return "ok"
    if naam == "symbool":                      # 19-12: symboolscherm (firmware 2.4)
        robot.api("symbool", n=args.get("naam", "hart"), ms=3500)
        return "ok"
    if naam == "pc":                           # 21-12: vaste pc-taken (pc_taken.py), geen schermbediening
        import pc_taken
        taak, tekst = args.get("taak", ""), args.get("tekst", "")
        print(f"  (pc-taak: {taak} {tekst!r})")
        if taak in ("mail_zoeken", "disney") and tekst:    # die wachten op de browser: niet het gesprek ophouden
            threading.Thread(target=lambda: print("  (pc-taak klaar:", pc_taken.doe(taak, tekst), ")"), daemon=True).start()
            return "bezig: het venster gaat open en de zoekterm wordt ingetypt"
        return pc_taken.doe(taak, tekst)
    if naam == "praat_met_dani":               # 21-12
        G = X.get("gesprek")
        if G:
            G.klaar_na_beurt = True
        start_samen(robot, args.get("onderwerp") or None, na_gesprek=True)
        return "ok: zeg heel kort dat je even met Dani gaat praten, daarna begint het gesprekje vanzelf"
    if naam == "ga_slapen":
        robot.api("instelling", slapen=1)
        return "ok, je slaapt nu"
    if naam == "youtube":
        import youtube
        titel = youtube.speel(args.get("zoekterm", ""))
        return f"speelt nu: {titel}" if titel else "niets gevonden"
    keuze = LIVE_ACTIES.get(naam, {}).get(next(iter(args.values()), ""), None) if args else None
    if not keuze:
        return "onbekend"
    COMMANDO["__live__"] = (keuze, None)
    try:
        voer_uit(robot, "__live__", X["inst"]["stem"])
    finally:
        COMMANDO.pop("__live__", None)
    return "ok"


def toestand(robot):
    """Korte stand van zaken voor de AI (zoals Xiaozhi get_device_status)."""
    delen = []
    try:
        s = robot.status()
        st = s.get("stijlen") or []
        delen.append(f"oogstijl {st[s.get('stijl', 0)] if st else s.get('stijl')} (kan: {', '.join(st)})")
        delen.append(f"kop pan {s.get('pan')} kantel {s.get('kantel')}; wifi-signaal {s.get('rssi')} dBm; "
                     f"{'luidspreker werkt' if s.get('i2s') else 'eigen luidspreker kapot, je praat via de laptop'}")
    except Exception:
        delen.append("SAM zelf reageert niet")
    try:
        v = extra.volume(0)
        if v is not None:
            delen.append(f"computervolume {v}%")
    except Exception:
        pass
    try:
        import edge_bediening
        if edge_bediening.draait():
            t = edge_bediening.js("document.title")
            if t:
                delen.append(f"YouTube speelt: {t.replace(' - YouTube', '')}")
    except Exception:
        pass
    k = X.get("klok")
    if k:
        if k.timer_eind:
            delen.append(k.hoe_lang().replace("Nog", "timer nog"))
        if k.wekker:
            delen.append(f"wekker {k.wekker:%H:%M}")
        if k.herinneringen:
            delen.append("herinneringen: " + "; ".join(f"{t:%H:%M} {x}" for t, x in k.herinneringen[:5]))
    g = X.get("gezichten")
    if g:
        w = g.wie_zie_ik()
        delen.append(f"je camera ziet nu {w}" if w else ("je ziet iemand die je niet kent" if g.ziet_iemand() else "je ziet niemand"))
    delen.append(f"brein draait sinds {X.get('start', datetime.datetime.now()):%H:%M}")
    return ". ".join(delen) + "."


def doe_ai_actie(robot, ai, a, antwoord, hoorde, stem, al_gezegd):
    """Voert één door de AI gekozen actie uit. True als SAM daarbij zelf al iets gezegd heeft."""
    actie = a.get("actie")
    zeg_eens = (lambda t: None) if al_gezegd else (lambda t: zeg(robot, t, stem))
    if actie in ("youtube_speel", "youtube_zoek") and any(k in hoorde for k in ("volgend", "next", "vorig", "previous")) \
            and not any(k in hoorde for k in (" van ", " met ")):
        actie, a = "commando", {"commando": "vorige nummer" if any(k in hoorde for k in ("vorig", "previous")) else "volgend nummer"}
        print("  (gecorrigeerd naar:", a["commando"], ")")
    if actie in ("youtube_speel", "youtube_zoek") and a.get("zoekterm"):
        import youtube
        robot.uitdrukking("enthousiast", 2000)
        if actie == "youtube_speel":
            titel = youtube.speel(a["zoekterm"])
            zeg(robot, f"Ik speel {kort(titel)}." if titel else "Ik vond niets om af te spelen, dus ik laat de zoekresultaten zien.", stem)
        else:
            try:
                youtube.laatste = youtube.zoek(a["zoekterm"])
            except Exception:
                youtube.laatste = []
            youtube.open_zoekpagina(a["zoekterm"])
            zeg_eens(antwoord or f"Ik zoek {a['zoekterm']} op YouTube.")
        return True
    if actie == "youtube_nummer" and a.get("nummer"):
        import youtube
        titel = youtube.speel(None, int(a["nummer"]))
        zeg(robot, f"Ik speel {kort(titel)}." if titel else "Zoek eerst iets op YouTube.", stem)
        return True
    if actie == "commando" and a.get("commando") in COMMANDO:
        voer_uit(robot, a["commando"], stem)
        return True
    if actie == "timer" and a.get("seconden"):
        X["klok"].timer_eind = time.time() + int(a["seconden"])
        zeg_eens(antwoord or "De timer loopt.")
        return True
    if actie == "herinnering":
        zeg(robot, X["klok"].zet_herinnering(a.get("tekst"), a.get("tijd"), a.get("seconden")), stem)
        return True
    if actie == "herinneringen_lijst":
        zeg(robot, X["klok"].lijst_herinneringen(), stem)
        return True
    if actie == "herinnering_stop":
        zeg(robot, X["klok"].stop_herinneringen(), stem)
        return True
    if actie == "kop" and (a.get("pan") is not None or a.get("kantel") is not None):
        robot.kijk(max(-45, min(45, int(a.get("pan") or 0))), max(-25, min(15, int(a.get("kantel") or 0))))
        zeg_eens(antwoord)
        return not al_gezegd
    if actie == "volume" and a.get("procent") is not None:
        p = max(0, min(100, int(a["procent"])))
        v = extra.volume(0)
        if v is not None:
            extra.volume(p - v)
            print(f"  (volume: {p}%)")
        zeg_eens(antwoord or f"Het volume staat op {p} procent.")
        return not al_gezegd
    if actie == "helderheid" and a.get("procent") is not None:
        robot.api("instelling", helder=max(0, min(100, int(a["procent"]))))
        zeg_eens(antwoord)
        return not al_gezegd
    if actie == "oogstijl" and a.get("tekst"):
        st = robot.status().get("stijlen") or []
        naam = a["tekst"].lower()
        nr = next((i for i, n in enumerate(st) if n.lower() == naam), next((i for i, n in enumerate(st) if naam in n.lower() or n.lower() in naam), None))
        if nr is None:
            zeg(robot, "Die oogjes ken ik niet. Ik heb: " + ", ".join(st) + ".", stem)
        else:
            robot.api("instelling", stijl=nr)
            zeg_eens(antwoord or f"Kijk, {st[nr]} oogjes.")
        return True
    if actie == "onthoud" and a.get("tekst"):
        ai.onthoud(a["tekst"]); print("  (onthouden:", a["tekst"], ")")
        zeg_eens(antwoord or "Dat onthoud ik.")
        return not al_gezegd
    if actie == "vergeet":
        n = ai.vergeet(a.get("tekst"))
        zeg(robot, "Vergeten." if n else "Dat had ik niet onthouden.", stem)
        return True
    if actie == "programma" and a.get("tekst"):
        n = extra.open_programma(a["tekst"])
        zeg(robot, (antwoord if not al_gezegd and antwoord else f"Ik open {n}.") if n else "Dat programma mag ik niet openen.", stem)
        return True
    if actie == "kortsluiting":                  # 17-12: vraag te moeilijk/onzinnig: storing op het scherm
        X["grapjes"].effect("kortsluiting"); time.sleep(4.8)
        zeg_eens(antwoord or "Pfoe. Even een storing.")
        return True
    if actie == "grap" and (a.get("tekst") or "") in ("niezen", "kietel", "zonnebril", "hypnose", "staren", "zucht", "kiekeboe"):
        if not al_gezegd and antwoord:
            zeg(robot, antwoord, stem)
        X["grapjes"].doe(a["tekst"])
        return True
    if actie == "klap":
        X["gezichten"].pauze(9)
        robot.api("klap"); time.sleep(1.4)
        zeg_eens(antwoord or "Au!")
        return True
    if actie == "karakter":
        ok = ai.zet_karakter((a.get("tekst") or "").lower().strip())
        zeg_eens(antwoord or ("Goed, zo doe ik het." if ok else "Dat karakter ken ik niet."))
        return not al_gezegd
    if actie == "dans":
        if not al_gezegd and antwoord:
            zeg(robot, antwoord, stem)
        if X.get("gezichten"):
            X["gezichten"].pauze(10)
        extra.dansje(robot, (a.get("tekst") or "").lower() or None)
        return True
    if actie == "kijken":
        robot.uitdrukking("nieuwsgierig", 4000)
        if not al_gezegd and antwoord:
            zeg(robot, antwoord, stem)
        try:
            jpg = urllib.request.urlopen(f"http://{robot.adres}/foto.jpg", timeout=5).read()
        except Exception as e:
            print("  (foto mislukt:", e, ")")
            zeg(robot, "Mijn camera doet het even niet.", stem)
            return True
        robot.uitdrukking("denken", 8000)
        t = ai.kijk(jpg, a.get("vraag") or hoorde)
        zeg(robot, t or "Ik kan het niet goed zien.", stem)
        return True
    if actie == "internet":
        if not al_gezegd and antwoord:
            zeg(robot, antwoord, stem)
        robot.uitdrukking("denken", 10000, v="wereld", vms=10000)   # 2.2: wereldbol tijdens het opzoeken
        t = ai.zoek_internet(a.get("vraag") or hoorde)
        zeg(robot, t or "Ik kon het niet opzoeken.", stem)
        return True
    return False


def antwoord_vrij(robot, tekst, stem, geluid=b""):
    """Vaste commando's kennen dit niet: vraag het aan de AI (als die aan staat en er budget is), anders eerlijk zeggen.
    De AI mag ook een actie kiezen (YouTube, vaste commando's, timer)."""
    ai = X.get("ai")
    if ai and ai.sleutel() and len(geluid) > RATE * 2 * 0.4:
        robot.uitdrukking("denken", 8000)
        ai.commando_lijst = sorted(COMMANDO)
        if X.get("knipmeter"):
            geluid = luisteren.alleen_spraak(geluid, X["knipmeter"])
        gehoord, antwoord, uitdr = ai.vraag(geluid, toestand(robot))
        if gehoord:
            print("  AI hoorde:", gehoord)
        acties = list(getattr(ai, "laatste_acties", []) or [])
        if acties:
            print("  AI-acties:", [{k: v for k, v in x.items() if v not in (None, "")} for x in acties])
        hoorde = (gehoord or "").lower()
        gezegd = False
        for a in acties:
            gezegd = doe_ai_actie(robot, ai, a, antwoord, hoorde, stem, gezegd) or gezegd
        if gezegd:
            return
        robot.uitdrukking(uitdr, 3000)
        zeg(robot, antwoord, stem)
        return
    robot.uitdrukking("verward", 2000)
    zeg(robot, random.choice(["Dat snap ik nog niet.", "Hè? Dat ken ik nog niet.", "Sorry, dat begrijp ik niet."]), stem)


# ---------- geluid binnenhalen ----------
class Opschoner:
    """Haalt de gelijkspanning weg (hoogdoorlaat) en versterkt; getest 16-12: x10..x60 werkt, x20 standaard."""
    def __init__(self, versterking):
        self.g, self.y, self.vorig = float(versterking), 0.0, None

    def __call__(self, blok):
        import array
        a = array.array("h"); a.frombytes(blok[: len(blok) // 2 * 2])
        if self.vorig is None and a:
            self.vorig = a[0]
        y, px, g = self.y, self.vorig, self.g
        for i, x in enumerate(a):
            y = 0.995 * (y + x - px); px = x
            a[i] = max(-32767, min(32767, int(y * g)))
        self.y, self.vorig = y, px
        return a.tobytes()


def stroom_van_sam(adres, versterking=20):
    schoon = Opschoner(versterking)
    while True:
        try:
            s = socket.create_connection((adres, 81), timeout=5)
            s.settimeout(5)
            print("Verbonden met de microfoon van SAM.")
            while True:
                b = s.recv(4096)
                if not b:
                    break
                yield schoon(b)
        except Exception as e:
            print("Geen verbinding met SAM (", e, "), opnieuw over 3 s...")
            time.sleep(3)


def stroom_van_pc():
    import sounddevice as sd  # alleen nodig voor --pc-mic
    import queue
    q = queue.Queue()
    with sd.RawInputStream(samplerate=RATE, blocksize=2000, dtype="int16", channels=1, callback=lambda d, *_: q.put(bytes(d))):
        print("Luistert via de microfoon van de laptop.")
        while True:
            yield q.get()


# ---------- hoofdlus ----------
KNAL_WOORDEN = {"boem", "boom", "bam", "pats", "kaboem", "knal", "pang", "paf", "bom", "beng"}


def is_knal(pcm):
    """17-12: zat er in dit stuk geluid een harde knal (klap, deur, tafel)? Dan geen AI raadplegen."""
    try:
        import numpy as np
        a = np.frombuffer(pcm[: len(pcm) // 2 * 2], dtype=np.int16).astype(np.float32)
        n = len(a) // 320
        if n < 5:
            return False
        rms = np.sqrt((a[: n * 320].reshape(n, 320) ** 2).mean(axis=1))
        return float(rms.max()) > 2500 and float(rms.max()) > 12 * float(np.median(rms) + 1)
    except Exception:
        return False


def main():
    print("SAM-brein, versie 18-12 (gesprekken via Gemini Live, uit zichzelf praten, luider op SAM, knal direct, snelle stem, grapjes, klap/boem, karakters, geheugen, camera bij tegenlicht)")
    import socket
    global _SLOT                                   # 17-12: maar één brein tegelijk (twee pakken elkaar de microfoon af)
    _SLOT = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    try:
        _SLOT.bind(("127.0.0.1", 47123))
    except OSError:
        print("Er draait al een SAM-brein. Sluit dat venster eerst; dit venster stopt nu.")
        time.sleep(6)
        return
    ap = argparse.ArgumentParser()
    ap.add_argument("--pc-mic", action="store_true", help="luister via de laptop-microfoon in plaats van SAM")
    a = ap.parse_args()
    inst = lees_instellingen()
    from vosk import Model, KaldiRecognizer, SetLogLevel
    SetLogLevel(-1)
    model_pad = os.path.join(HIER, inst["model"])
    if not os.path.isdir(model_pad):
        sys.exit(f"Spraakmodel niet gevonden: {model_pad}\nZie LEESMIJ.md (stap 2).")
    model = Model(model_pad)
    rec = KaldiRecognizer(model, RATE, json.dumps(GRAMMATICA, ensure_ascii=False))
    rec_wek = KaldiRecognizer(model, RATE, json.dumps(["sam", "hé sam", "hoi sam", "hey sam", "[unk]"], ensure_ascii=False))
    wek_tijd = 0.0                                  # 20-12: eigen herkenner die alleen "Sam" kent (zoals OpenUltron een eigen wekwoord heeft):
                                                    #  de grote woordenlijst maakte van "Sam" vaak "zet" of liet het weg
    rec_vrij = KaldiRecognizer(model, RATE)       # vrij luisteren (zonder woordenlijst), alleen na "zoek op YouTube"
    robot = Robot(inst["robot"])
    bezig = threading.Lock()
    X["bezig"] = bezig                                # 21-12: samen.py houdt dit vast terwijl SAM en Dani praten

    def zeg_los(tekst):                 # voor timer/wekker/groeten: wacht tot SAM klaar is met praten
        with bezig:
            zeg(robot, tekst, inst["stem"])
            rec.Reset()
    import ai as ai_mod
    X["ai"] = ai_mod.AI(inst)
    print("AI:", "aan (limiet $%.2f/maand, deze maand $%.4f)" % (X["ai"].limiet, X["ai"].deze_maand()) if X["ai"].sleutel()
          else "uit (geen gemini_sleutel.txt) - vaste commando's werken gewoon")
    X.update(start=datetime.datetime.now(), inst=inst, klok=extra.Klok(zeg_los, robot), gezichten=extra.Gezichten(robot, zeg_los, bezig))
    X["gezichten"].dut_na = int(inst.get("dommelen_na_minuten", 20)) * 60
    import grapjes
    X["grapjes"] = grapjes.Grapjes(robot, zeg_los, bezig, X["gezichten"])
    if inst.get("grapjes", True):
        X["gezichten"].op_beeld = X["grapjes"].beeld
    extra.HIK.append(X["grapjes"].hik_start)
    import gesprek as gesprek_mod                  # 18-12: gesprekken via Gemini Live (verstaat alles, praat met eigen stem)
    X["gesprek"] = gesprek_mod.Gesprek(X["ai"], robot, bezig, naar_pcm16k, lambda n, a: live_actie(robot, n, a), inst)
    X["initiatief"] = gesprek_mod.Initiatief(X["gesprek"], X["gezichten"], robot, inst)
    print("Gesprekken:", "Gemini Live (" + gesprek_mod.MODEL + "), uit zichzelf praten " + ("aan" if inst.get("initiatief", True) else "uit")
          if X["gesprek"].aan() else "zonder Live (geen sleutel, budget op, of live=false)")
    threading.Thread(target=lambda: maak_spraak("Hoi.", inst["stem"]), daemon=True).start()   # stem alvast opwarmen

    def stem_vooraf():                   # 19-12: vaste antwoorden alvast in de Gemini-stem maken (eenmalig, daarna uit stem_cache)
        import ai as _ai
        zinnen = []
        for _, (_, a) in list(COMMANDO.items()):
            zinnen += a if isinstance(a, list) else ([a] if a else [])
        nieuw = 0
        for z in dict.fromkeys(_ai.voor_de_stem(z) for z in zinnen):
            if z and gemini_spraak(z):
                nieuw += 1
        print(f"  (Gemini-stem: {nieuw} vaste zinnen klaar)")
    threading.Thread(target=stem_vooraf, daemon=True).start()
    print("SAM:", "versie " + str(robot.status().get("versie")) if robot.status() else "niet bereikbaar (geen probleem met --pc-mic)")
    print('Zeg "Hé Sam" en daarna een commando. Stoppen: Ctrl+C.\n')
    wakker_tot = 0.0
    bron = stroom_van_pc() if a.pc_mic else stroom_van_sam(inst["robot"], inst.get("versterking", 20))
    zin_geluid = bytearray()             # het geluid van de zin die nu gezegd wordt (voor de AI)
    meter = luisteren.Spraakmeter() if inst.get("spraakmeter", True) else None
    X["knipmeter"] = luisteren.Spraakmeter() if meter and meter.ok else None
    print("Spraakmeter:", "aan (negeert ruis en muziek zonder stem)" if meter and meter.ok else "uit")
    live_was_open = False
    spraak_stukken = 0                   # hoeveel stukjes van 32 ms in deze zin echt spraak waren
    pauze_check, pauze_tot = 0.0, 0.0
    for blok in bron:
        if time.time() - pauze_check > .5:            # 21-12: SAM en Dani praten samen (samen.py): niet luisteren
            import samen
            pauze_check, pauze_tot = time.time(), samen.pauze_tot()
        if bezig.locked() or time.time() < pauze_tot:
            zin_geluid.clear(); spraak_stukken = 0
            if meter and meter.ok:
                meter.reset()
            continue                      # niet naar onszelf luisteren terwijl SAM praat
        G = X.get("gesprek")
        if G and G.open:                          # 18-12: Live-gesprek open: al het geluid naar Gemini, Vosk even niet
            G.voed(blok)
            zin_geluid.clear(); spraak_stukken = 0; live_was_open = True
            continue
        if live_was_open:
            live_was_open = False; rec.Reset(); rec_wek.Reset(); wakker_tot = 0
            X["gezichten"].actief()
        zin_geluid += blok
        if meter and meter.ok:
            spraak_stukken += sum(p > 0.4 for p in meter.kansen(blok))
        vrij = X.get("vrij")
        if vrij:                                  # één zin vrij verstaan (zoekopdracht)
            if time.time() > vrij["tot"] + 6:
                X["vrij"] = None; rec_vrij.Reset(); zin_geluid.clear(); robot.uitdrukking("rust")
                continue
            if not rec_vrij.AcceptWaveform(blok):
                continue
            vrije_tekst = json.loads(rec_vrij.Result()).get("text", "").strip()
            stuk = bytes(zin_geluid); zin_geluid.clear(); spraak_stukken = 0
            if not vrije_tekst and len(stuk) < RATE * 2 * .6:
                continue
            X["vrij"] = None; rec_vrij.Reset(); rec.Reset()
            threading.Thread(target=lambda t=vrije_tekst, g=stuk, d=vrij["doel"]: zoek_youtube(robot, t, g, inst["stem"], bezig, d), daemon=True).start()
            continue
        if wakker_tot and time.time() > wakker_tot + 2:
            wakker_tot = 0; robot.uitdrukking("rust")   # niets gehoord na "Hé Sam"
        if rec_wek.AcceptWaveform(blok):
            if "sam" in json.loads(rec_wek.Result()).get("text", "").split():
                wek_tijd = time.time()
        if not rec.AcceptWaveform(blok):
            if len(zin_geluid) > RATE * 2 * 20:
                del zin_geluid[: -RATE * 2 * 15]
            continue
        ruw = json.loads(rec.Result()).get("text", "")
        if "sam" in json.loads(rec_wek.FinalResult()).get("text", "").split():   # zelfde stuk geluid ook bij de Sam-herkenner afsluiten
            wek_tijd = time.time()
        stuk = bytes(zin_geluid); zin_geluid.clear()
        was_spraak, spraak_stukken = spraak_stukken, 0
        if meter and meter.ok and ruw.strip() and was_spraak < 5:      # < 0,16 s echte stem: ruis of muziek
            print("  (genegeerd, geen stem gehoord:", ruw, ")")
            continue
        onbekend = "[unk]" in ruw
        if not wakker_tot and time.time() - wek_tijd < 2.5 and "sam" not in ruw.split():
            print("  (wekwoord-herkenner hoorde Sam)")
            ruw = "sam " + ruw; wek_tijd = 0.0
        tekst = " ".join(ruw.replace("[unk]", " ").split())
        if not tekst and not (wakker_tot and onbekend):
            continue
        print("gehoord:", ruw)
        if not wakker_tot and tekst.split()[:1] == ["zet"] and tekst not in COMMANDO:   # 19-12: Vosk maakt van "Sam" vaak "zet"
            tekst = "sam" + tekst[3:]                                                 #  ("zet hoi", "zet een half"): dan toch wakker
        # "hé sam hoe laat is het" in één adem mag ook
        for w in sorted(WEKWOORDEN, key=len, reverse=True):
            if tekst == w or tekst.startswith(w + " "):
                tekst = tekst[len(w):].strip()
                wakker_tot = time.time() + LUISTERTIJD
                X["gezichten"].actief()                    # 17-12: telt als bezigheid, wekt hem als hij zat te dommelen
                robot.uitdrukking("luisteren", kop=1)      # 2.1: kopje op, ik luister
                break
        if not wakker_tot and tekst in WEKWOORDEN_ZONDER_SAM:   # 18-12: een groet mag zonder "Sam" ervoor
            wakker_tot = time.time() + 1
        g = X.get("grapjes")                     # 17-12: "gezondheid" na een nies en "boe" tegen de hik mogen zonder "Sam"
        if g and not wakker_tot and ((tekst == "gezondheid" and time.time() - g.nies_tijd < 15) or (tekst == "boe" and time.time() < g.hik_tot)):
            g.doe("gezondheid" if tekst == "gezondheid" else "boe")
            continue
        tw = X.get("twijfel")
        if tw and time.time() < tw[1] and (tekst in JA or tekst in NEE):
            X["twijfel"] = None
            zin_ok = tw[0] if tekst in JA else None
            def bevestigd(z=zin_ok):
                with bezig:
                    if z:
                        voer_uit(robot, z, inst["stem"])
                    else:
                        zeg(robot, "Oké, laat maar.", inst["stem"])
                    rec.Reset()
                    X["doorluisteren_tot"] = time.time() + 6
            threading.Thread(target=bevestigd, daemon=True).start()
            wakker_tot = 0
            continue
        vervolg = False
        if not wakker_tot and time.time() < X.get("vraag_open_tot", 0):
            X["vraag_open_tot"] = 0
            wakker_tot = time.time() + 1                 # antwoord op SAM's vraag: telt als gewoon gesprek
        elif not wakker_tot and time.time() < X.get("doorluisteren_tot", 0):
            wakker_tot = time.time() + 1                 # vervolgzin zonder "Sam" (alleen vaste commando's, geen AI:
            vervolg = True                               #  anders reageert hij op muziek uit de laptop)
        if not wakker_tot or time.time() > wakker_tot:
            continue
        G = X.get("gesprek")
        if not tekst and not onbekend:
            if G and G.aan() and not vervolg:
                wakker_tot = 0
                G.start(reden="Sam")      # 18-12: alleen de naam: Gemini luistert vanaf nu mee
            continue                      # alleen de naam: blijf luisteren
        wakker_tot = 0
        robot.status()

        if tekst and set(tekst.split()) & KNAL_WOORDEN:      # 17-12: "Sam, boem!" -> meteen, zonder nadenken of AI
            threading.Thread(target=robot.api, args=("klap",), daemon=True).start()
            print("  (knal: meteen)")
            continue
        if is_knal(stuk) and len(tekst.split()) <= 2 and not (tekst and zoek_commando(tekst)):
            print("  (harde knal gehoord: SAM reageert zelf, geen AI)")  # de klap zelf doet SAM op de robot, direct
            continue

        if vervolg and not (t_ok := (tekst and zoek_commando(tekst) and past_goed(tekst))):
            wakker_tot = 0
            continue
        if tekst in ("stil", "even stil", "wees stil", "hou je mond") and X.get("initiatief"):
            X["initiatief"].rust_tot = time.time() + 3600
            robot.uitdrukking("verlegen", 2000)
            print("  (een uur niet uit zichzelf praten)")
            continue
        vast = zoek_commando(tekst) if tekst else None
        vast = vast if vast and past_goed(tekst) else None
        lokaal = (vast and COMMANDO[vast][0].split(":")[0] not in ("uitdr", "tijd", "dag")) or (tekst and set(tekst.split()) & {"timer", "wekker", "youtube", "weer", "regen"})
        if G and G.aan() and not lokaal:          # 18-12: praatje of iets onbekends: Gemini Live neemt het over
            G.start(geluid=stuk, reden=tekst or "onbekende zin")
            continue

        def doe(t=tekst, geluid=stuk, onbekend=onbekend):
            with bezig:
                robot.uitdrukking("denken", 400); time.sleep(.3)
                if t and speciaal(robot, t, inst["stem"]):
                    pass
                elif t and zoek_commando(t) and past_goed(t):
                    voer_uit(robot, zoek_commando(t), inst["stem"])
                else:
                    ai = X.get("ai")
                    zin, score = luisteren.beste_met_score(t, COMMANDO) if t else (None, 0)
                    if zin and 65 <= score < 86 and not (ai and ai.beschikbaar()[0]):
                        X["twijfel"] = (zin, time.time() + 10)      # 16-12: bij twijfel vragen (zonder AI)
                        robot.uitdrukking("nieuwsgierig", 3000)
                        zeg(robot, f"Bedoel je: {zin}?", inst["stem"])
                    else:
                        antwoord_vrij(robot, t, inst["stem"], geluid)
                rec.Reset()
                X["doorluisteren_tot"] = time.time() + 6     # vervolgvraag mag zonder "Sam"
                if X.get("vraag_open_tot", 0) > time.time() - 1:
                    X["vraag_open_tot"] = time.time() + 8      # SAM vroeg iets: antwoord mag ook vrij (met AI)
        threading.Thread(target=doe, daemon=True).start()


if __name__ == "__main__":
    try:
        main()
    except KeyboardInterrupt:
        print("\nTot ziens.")
