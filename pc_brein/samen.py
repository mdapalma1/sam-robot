"""21-12: SAM en Dani praten met elkaar.

Werkwijze (zonder dat ze elkaar via de microfoon hoeven te verstaan, dat gaat mis met echo en wekwoorden):
1. Gemini schrijft een kort gesprekje (4-8 beurten) in het karakter van allebei.
2. Elke zin wordt vooraf in de eigen stem gemaakt: SAM = Gemini-stem Charon, Dani = Dani's eigen stem (Colette + robot-effect).
3. Om de beurt afspelen op de juiste robot, met gezichtjes; SAM kijkt naar Dani als Dani praat.
4. Zolang het duurt staat in PAUZE_BESTAND tot wanneer beide breinen NIET naar hun microfoon mogen luisteren.
"""
import json
import os
import re
import sys
import threading
import time
import urllib.parse
import urllib.request
import wave

PAUZE_BESTAND = os.path.join(os.environ.get("LOCALAPPDATA", os.path.expanduser("~")), "robots", "samen_praten.json")
DANI_MAP = r"C:\Users\mdp_r\Downloads\Praatrobotje\praatrobot-brein"
RATE = 16000


def pauze_tot():
    """Tot wanneer de microfoons stil moeten zijn (0 als er niets loopt)."""
    try:
        with open(PAUZE_BESTAND, encoding="utf-8") as f:
            return float(json.load(f).get("tot", 0))
    except Exception:
        return 0.0


def zet_pauze(sec):
    os.makedirs(os.path.dirname(PAUZE_BESTAND), exist_ok=True)
    with open(PAUZE_BESTAND, "w", encoding="utf-8") as f:
        json.dump({"tot": time.time() + sec, "door": "SAM-brein"}, f)


class Dani:
    """Dani via zijn eigen webadres (zelfde soort bediening als SAM)."""
    def __init__(self):
        try:
            with open(os.path.join(DANI_MAP, "instellingen.json"), encoding="utf-8") as f:
                self.inst = json.load(f)
        except Exception:
            self.inst = {}
        self.adres = self.inst.get("robot", "praatrobotje.local")

    def api(self, pad, **arg):
        q = "&".join(f"{k}={urllib.parse.quote(str(v))}" for k, v in arg.items())
        try:
            with urllib.request.urlopen(f"http://{self.adres}/api/{pad}?{q}", timeout=3) as r:
                return json.loads(r.read() or b"{}")
        except Exception:
            return {}

    def uitdrukking(self, n, ms=0):
        self.api("uitdrukking", n=n, ms=ms)

    def speel_pcm(self, pcm):
        req = urllib.request.Request(f"http://{self.adres}/api/speel", data=pcm, method="POST",
                                     headers={"Content-Type": "application/octet-stream"})
        urllib.request.urlopen(req, timeout=15).read()

    def spraak(self, tekst):
        """Dani's eigen stem (zoals in zijn brein): Colette met robot-effect. Geeft PCM 16 kHz."""
        if DANI_MAP not in sys.path:
            sys.path.append(DANI_MAP)
        import stem_dani
        eff = self.inst.get("robot_effect", {"sterk": 0.25, "kam": 0.25})
        w = stem_dani.online_spraak(tekst, self.inst.get("stem", "nl-NL-ColetteNeural"),
                                    self.inst.get("stem_toon", "+20Hz"), self.inst.get("stem_tempo", "+5%"), eff)
        return wav_naar_pcm16k(w)


def wav_naar_pcm16k(pad):
    import warnings
    with warnings.catch_warnings():
        warnings.simplefilter("ignore", DeprecationWarning)
        import audioop
    with wave.open(pad) as w:
        ch, br, rate, data = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.readframes(w.getnframes())
    if br != 2:
        data = audioop.lin2lin(data, br, 2)
    if ch == 2:
        data = audioop.tomono(data, 2, .5, .5)
    data, _ = audioop.ratecv(data, 2, 1, rate, RATE, None)
    piek = audioop.max(data, 2) or 1
    return audioop.mul(data, 2, min(4.0, 26000 / piek))


VOORBEELD_ONDERWERPEN = ["wat jullie vandaag gezien hebben", "wie de beste robot is", "het weer buiten", "wat Marco aan het doen is",
                         "welk liedje het leukst is", "of robots kunnen dromen", "wat jullie zouden doen met een dag vrij",
                         "de kerst die eraan komt", "wie er beter kan dansen"]


def schrijf_gesprek(ai, onderwerp, naam="Marco"):
    import random
    onderwerp = onderwerp or random.choice(VOORBEELD_ONDERWERPEN)
    vraag = (
        "Schrijf een kort, grappig en natuurlijk gesprekje in het Nederlands tussen twee robotjes op het bureau van "
        f"{naam}, die naast elkaar staan. Onderwerp: {onderwerp}.\n"
        "- Sam: de grote, volwassen robot. Rustig, zeker van zijn zaak, droge humor, warm. Een beetje de grote broer.\n"
        "- Dani: het kleine ronde robotje. Jong, speels, nieuwsgierig, enthousiast, soms wat naïef. Kijkt op tegen Sam. "
        "Mag af en toe 'hihi' zeggen.\n"
        "Regels: 4 tot 7 beurten, om en om, wie begint mag je kiezen. Elke beurt één of twee korte zinnen, zoals mensen echt praten. "
        "Geen emoji, geen toneelaanwijzingen. Laat het grappig of lief eindigen.\n"
        "Geef ALLEEN JSON terug, een lijst zoals: "
        '[{"wie":"dani","tekst":"...","gezicht":"enthousiast"},{"wie":"sam","tekst":"...","gezicht":"sceptisch"}]. '
        "gezicht is een van: blij, enthousiast, nieuwsgierig, verrast, sceptisch, verward, verlegen, liefdevol, knipoog, denken, bezorgd."
    )
    antwoord = ai._tekst_vraag([{"text": vraag}], max_tokens=1500)
    if not antwoord:
        return None, onderwerp
    m = re.search(r"\[.*\]", antwoord, re.S)
    try:
        regels = json.loads(m.group(0)) if m else []
    except Exception:
        return None, onderwerp
    regels = [r for r in regels if isinstance(r, dict) and r.get("wie") in ("sam", "dani") and r.get("tekst")][:8]
    return regels or None, onderwerp


def praat_samen(sam, ai, inst, onderwerp=None, bezig=None):
    """Hele gesprekje: schrijven, stemmen maken, om de beurt afspelen. Geeft een korte uitslag terug."""
    import sam_brein as B
    dani = Dani()
    if not dani.api("status"):
        B.zeg(sam, "Dani is er nu niet. Die slaapt zeker.", inst["stem"])
        return "Dani niet bereikbaar"
    slot = bezig if bezig is not None else threading.Lock()
    with slot:                                       # SAM-brein luistert niet en praat niet tussendoor
        zet_pauze(90)
        try:
            sam.uitdrukking("denken"); dani.uitdrukking("nieuwsgierig")
            regels, onderwerp = schrijf_gesprek(ai, onderwerp, inst.get("naam", "Marco"))
            if not regels:
                return "gesprek schrijven lukte niet"
            print(f"  (samen praten over: {onderwerp}, {len(regels)} beurten)")
            import ai as _ai
            from concurrent.futures import ThreadPoolExecutor

            def maak(r):                              # alle stemmen tegelijk maken (scheelt ± 15 s wachten)
                tekst = _ai.voor_de_stem(r["tekst"])
                if not tekst:
                    return None
                try:
                    if r["wie"] == "sam":
                        pcm = B.naar_pcm16k(B.gemini_spraak(tekst) or B.maak_spraak(tekst, inst["stem"]))
                    else:
                        pcm = dani.spraak(tekst)
                except Exception as e:
                    print("  (stem mislukt:", r["wie"], e, ")")
                    return None
                return (r["wie"], tekst, r.get("gezicht", "blij"), pcm)
            with ThreadPoolExecutor(4) as pool:
                klaar = [k for k in pool.map(maak, regels) if k]
            zet_pauze(sum(len(p) for *_, p in klaar) / (RATE * 2) + 2 * len(klaar) + 10)
            dani_pan = float(inst.get("dani_pan", 35))
            for wie, tekst, gezicht, pcm in klaar:
                duur = len(pcm) / (RATE * 2)
                print(f"  {wie.upper()}: {tekst}")
                try:
                    if wie == "sam":
                        sam.kijk(0, 0); dani.uitdrukking("luisteren")
                        sam.uitdrukking(gezicht, int(duur * 1000) + 300)
                        sam.speel_pcm(pcm)
                    else:
                        sam.kijk(dani_pan, 0); sam.uitdrukking("luisteren")
                        dani.uitdrukking(gezicht, int(duur * 1000) + 300)
                        dani.speel_pcm(pcm)
                except Exception as e:
                    print("  (afspelen mislukt:", wie, e, ")")
                time.sleep(duur + .35)
            sam.kijk(0, 0); sam.uitdrukking("blij", 1500); dani.uitdrukking("blij", 1500)
            return f"gepraat over {onderwerp}"
        finally:
            zet_pauze(1.5)                           # nagalm wegzetten, dan luisteren ze weer
