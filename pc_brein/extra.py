"""Extra's voor het SAM-brein (16-12-2026): gezichten volgen, timer, wekker, weer, liedje en uit zichzelf groeten.
Alles gratis. Alleen het weer gaat over internet (open-meteo.com, zonder account, alleen de coördinaten uit instellingen.json).
"""
import datetime
import json
import os
import random
import threading
import time
import urllib.request

HIER = os.path.dirname(os.path.abspath(__file__))

# ---------- getallen in woorden (Vosk geeft woorden, geen cijfers) ----------
_EEN = ["nul", "een", "twee", "drie", "vier", "vijf", "zes", "zeven", "acht", "negen", "tien", "elf", "twaalf",
        "dertien", "veertien", "vijftien", "zestien", "zeventien", "achttien", "negentien"]
_TIEN = {20: "twintig", 30: "dertig", 40: "veertig", 50: "vijftig", 60: "zestig"}


def getal_woord(n):
    if n < 20:
        return _EEN[n]
    t, e = n // 10 * 10, n % 10
    if not e:
        return _TIEN[t]
    verbind = "ën" if _EEN[e].endswith("e") else "en"
    return _EEN[e] + verbind + _TIEN[t]


GETALLEN = {getal_woord(n): n for n in range(0, 61)}
GETALLEN.update({"één": 1, "half": 0.5, "anderhalf": 1.5, "kwartier": 15})


def lees_getal(woorden):
    """Het laatste getal in de zin; 'een' telt alleen als er geen ander getal is ('zet een timer van vijf')."""
    gevonden = [GETALLEN[w] for w in woorden if w in GETALLEN]
    echt = [g for g, w in zip(gevonden, [w for w in woorden if w in GETALLEN]) if w != "een"]
    return (echt or gevonden or [None])[-1]


# woorden die de herkenner extra moet kennen
EXTRA_GRAMMATICA = (
    ["zet een timer van " + getal_woord(n) + " minuten" for n in range(1, 61)]
    + ["timer " + getal_woord(n) + " seconden" for n in (10, 15, 20, 30, 40, 45, 50)]
    + ["timer een kwartier", "timer een minuut", "stop de timer", "hoe lang nog"]
    + ["wekker om " + getal_woord(n) + " uur" for n in range(1, 13)]
    + ["maak me wakker om half " + getal_woord(n) for n in range(1, 13)]
    + ["zet de wekker uit", "wat voor weer is het", "wat is het weer", "wordt het regen", "zing een liedje", "doe een dansje"]
)


# ---------- timer en wekker ----------
class Klok:
    def __init__(self, zeg_fn, robot):
        self.zeg, self.robot = zeg_fn, robot
        self.timer_eind = None
        self.wekker = None
        self.herinneringen = self._lees()          # [(datetime, tekst)], blijft bewaard na herstart
        threading.Thread(target=self._loop, daemon=True).start()

    # ----- herinneringen (zoals StackChan create/get/stop_reminder) -----
    _BESTAND = os.path.join(os.path.dirname(os.path.abspath(__file__)), "herinneringen.json")

    def _lees(self):
        try:
            return [(datetime.datetime.fromisoformat(t), x) for t, x in json.load(open(self._BESTAND, encoding="utf-8"))]
        except Exception:
            return []

    def _bewaar(self):
        json.dump([(t.isoformat(), x) for t, x in self.herinneringen], open(self._BESTAND, "w", encoding="utf-8"), ensure_ascii=False)

    def zet_herinnering(self, tekst, tijd=None, seconden=None):
        nu = datetime.datetime.now()
        if seconden:
            wanneer = nu + datetime.timedelta(seconds=int(seconden))
        else:
            try:
                u, m = (int(x) for x in str(tijd).replace(".", ":").split(":")[:2])
                wanneer = nu.replace(hour=u, minute=m, second=0, microsecond=0)
                if wanneer <= nu:
                    wanneer += datetime.timedelta(days=1)
            except Exception:
                return "Hoe laat moet ik je eraan herinneren?"
        self.herinneringen.append((wanneer, tekst or "iets"))
        self.herinneringen.sort()
        self._bewaar()
        dag = "" if wanneer.date() == nu.date() else " morgen"
        return f"Goed, ik herinner je{dag} om {wanneer.hour} uur {wanneer.minute:02d} aan {tekst}."

    def lijst_herinneringen(self):
        if not self.herinneringen:
            return "Er staan geen herinneringen."
        delen = [f"om {t.hour} uur {t.minute:02d} {x}" for t, x in self.herinneringen[:4]]
        return "Ik heb deze herinneringen: " + ", en ".join(delen) + "."

    def stop_herinneringen(self):
        n = len(self.herinneringen)
        self.herinneringen = []
        self._bewaar()
        return "Alle herinneringen zijn gewist." if n else "Er stonden geen herinneringen."

    def _loop(self):
        while True:
            time.sleep(1)
            nu = time.time()
            if self.timer_eind and 0 < self.timer_eind - nu <= 10:      # laatste 10 seconden aftellen op het scherm
                self.robot.api("tekst", t=str(int(self.timer_eind - nu + .5)), ms=1100)
            if self.timer_eind and nu >= self.timer_eind:
                self.timer_eind = None
                for _ in range(2):
                    self.robot.uitdrukking("verrast", 1500)
                    self.zeg("Tring tring! De timer is klaar!")
                    time.sleep(1.5)
            while self.herinneringen and datetime.datetime.now() >= self.herinneringen[0][0]:
                _, tekst = self.herinneringen.pop(0)
                self._bewaar()
                self.robot.api("instelling", slapen=0)
                self.robot.uitdrukking("verrast", 2500)
                self.zeg(f"Herinnering! {tekst}.")
            if self.wekker and datetime.datetime.now() >= self.wekker:
                self.wekker = None
                self.robot.api("instelling", slapen=0)
                self.robot.uitdrukking("enthousiast", 2500)
                self.zeg("Goedemorgen! Het is tijd om op te staan. " + _tijd_zin())

    def zet_timer(self, tekst):
        w = tekst.split()
        n = lees_getal(w)
        if "kwartier" in w:
            sec = 15 * 60
        elif n is None:
            sec = 60 if "minuut" in w else None
        else:
            sec = n if "seconden" in w else n * 60
        if not sec:
            return "Hoe lang moet de timer duren?"
        self.timer_eind = time.time() + sec
        if sec < 60:
            return f"Timer staat op {int(sec)} seconden."
        m = sec / 60
        return f"Timer staat op {int(m) if m == int(m) else m} minuut." if m == 1 else f"Timer staat op {int(m) if m == int(m) else m} minuten."

    def hoe_lang(self):
        if not self.timer_eind:
            return "Er loopt geen timer."
        r = int(self.timer_eind - time.time())
        m = r // 60
        return (f"Nog {m} {'minuut' if m == 1 else 'minuten'} en {r % 60} seconden.") if r >= 60 else f"Nog {r} seconden."

    def zet_wekker(self, tekst):
        w = tekst.split()
        n = lees_getal([x for x in w if x != "half"])
        if not n:
            return "Hoe laat moet ik je wekken?"
        uur, minuut = (n - 1, 30) if "half" in w else (n, 0)
        nu = datetime.datetime.now()
        kand = nu.replace(hour=uur % 12 if uur != 12 else 12, minute=minuut, second=0, microsecond=0)   # wekker = ochtend
        if kand <= nu:
            kand += datetime.timedelta(days=1)
        self.wekker = kand
        return f"De wekker staat op {self.wekker.hour} uur {self.wekker.minute:02d}." if self.wekker.minute else f"De wekker staat op {self.wekker.hour} uur."


def _tijd_zin():
    nu = datetime.datetime.now()
    return f"Het is {nu.hour} uur {nu.minute:02d}." if nu.minute else f"Het is precies {nu.hour} uur."


# ---------- weer ----------
_CODE = {0: "zonnig", 1: "vooral zonnig", 2: "half bewolkt", 3: "bewolkt", 45: "mistig", 48: "mistig met rijp",
         51: "lichte motregen", 53: "motregen", 55: "flinke motregen", 61: "lichte regen", 63: "regen", 65: "zware regen",
         66: "ijzel", 67: "ijzel", 71: "lichte sneeuw", 73: "sneeuw", 75: "flinke sneeuw", 77: "korrelsneeuw",
         80: "buien", 81: "regenbuien", 82: "zware buien", 85: "sneeuwbuien", 86: "sneeuwbuien", 95: "onweer", 96: "onweer met hagel", 99: "onweer met hagel"}


def weer(inst):
    lat, lon = inst.get("breedtegraad", 52.1), inst.get("lengtegraad", 5.18)
    url = (f"https://api.open-meteo.com/v1/forecast?latitude={lat}&longitude={lon}"
           "&current=temperature_2m,weather_code,wind_speed_10m&daily=temperature_2m_max,precipitation_probability_max&forecast_days=1&timezone=auto")
    try:
        d = json.loads(urllib.request.urlopen(url, timeout=5).read())
    except Exception:
        return "Ik kan het weer nu niet ophalen.", "verward"
    c, dag = d["current"], d["daily"]
    t, code = round(c["temperature_2m"]), int(c["weather_code"])
    regen = dag["precipitation_probability_max"][0]
    zin = f"Het is nu {t} graden en {_CODE.get(code, 'wisselend')}. Vandaag wordt het maximaal {round(dag['temperature_2m_max'][0])} graden"
    zin += f", met {regen} procent kans op regen." if regen else ", en het blijft droog."
    gezicht = "blij" if code <= 2 and t >= 12 else "verdrietig" if code >= 61 else "rust"
    return zin, gezicht


# ---------- liedje en dansje ----------
_LIEDJE = [(523, 300), (587, 300), (659, 300), (523, 300), (523, 300), (587, 300), (659, 300), (523, 300),
           (659, 300), (698, 300), (784, 600), (659, 300), (698, 300), (784, 600)]   # Vader Jacob (volksliedje)


def liedje(robot):
    import winsound
    robot.uitdrukking("blij", 6000)
    for i, (f, ms) in enumerate(_LIEDJE):
        if i % 2 == 0:
            robot.kijk(random.choice((-10, 10)), random.choice((-5, 5)))
        winsound.Beep(f, ms)
    robot.kijk(0, 0)


# Dansjes als reeks standen (pan, kantel, uitdrukking, duur s); idee uit StackChan modifiers/dance.h (Happy/Robot/Panic/Look Around)
HIK = []                 # 17-12: wordt gevuld met Grapjes.hik_start
DANSEN = {
    "blij": [(0, 0, "blij", .5), (-12, 0, "blij", .8), (12, 0, "blij", .8), (-12, 0, "blij", .8), (12, 0, "blij", .8), (0, 0, "blij", .5)],
    "robot": [(0, 0, "geconcentreerd", .5), (40, 0, "geconcentreerd", .4), (40, -15, "geconcentreerd", .4),
              (-40, -15, "geconcentreerd", .6), (-40, 0, "geconcentreerd", .4), (0, 0, "geconcentreerd", .4)],
    "paniek": [(0, 0, "verrast", .1), (18, 8, "verrast", .1), (-18, -8, "verrast", .1), (18, 8, "verrast", .1),
               (-18, -8, "verrast", .1), (18, 8, "verrast", .1), (0, 0, "bezorgd", .6)],
    "rondkijken": [(0, 0, "nieuwsgierig", .5), (-35, 5, "nieuwsgierig", 1.2), (35, 5, "nieuwsgierig", 1.4), (0, 10, "nieuwsgierig", .8),
                   (0, -10, "nieuwsgierig", .8), (0, 0, "rust", .5)],
    "disco": [(-25, 5, "enthousiast", .35), (25, 5, "enthousiast", .35), (-25, -10, "enthousiast", .35), (25, -10, "enthousiast", .35),
              (0, 15, "enthousiast", .35), (0, -15, "enthousiast", .35), (-30, 0, "enthousiast", .35), (30, 0, "enthousiast", .35), (0, 0, "blij", .35)],
}


def dansje(robot, soort=None):
    soort = soort if soort in DANSEN else random.choice(["blij", "disco", "robot"])
    if soort == "disco" and HIK:                   # 17-12: van het discodansje krijgt hij soms de hik ("boe!" helpt)
        if random.random() < .5:
            threading.Timer(4, HIK[0]).start()
    vorige = None
    for p, k, u, t in DANSEN[soort]:
        if u != vorige:
            robot.uitdrukking(u, int(t * 1000) + 1500); vorige = u
        robot.kijk(p, k)
        time.sleep(t)
    return soort


# ---------- gezichten volgen + uit zichzelf groeten ----------
class Gezichten:
    """Haalt ~5x per seconde een camerabeeld van SAM, zoekt het grootste gezicht (YuNet, offline) en stuurt
    /api/gezicht?dx=&dy= zodat SAM je aankijkt. Groet je als hij je een tijd niet gezien heeft."""

    def __init__(self, robot, zeg_fn, bezig):
        self.robot, self.zeg, self.bezig = robot, zeg_fn, bezig
        self.pauze_tot = 0.0
        self.laatst_gezien = 0.0
        self.laatste_groet = 0.0
        self.aantal = 0
        self.op_beeld = None                        # 17-12: grapjes.Grapjes.beeld (kietelen, fel licht, kiekeboe)
        self.dut_na = 20 * 60                       # 17-12: na zoveel s zonder gezicht en zonder praten gaat hij dommelen (0 = nooit)
        self.laatst_actief = time.time()
        self.dommelt = False                        # alleen True als hij ZELF in slaap viel (dan wekt een gezicht hem)
        self.wie, self.wie_tijd = None, 0.0          # 16-12: herkend gezicht (SFace), alleen lokaal bewaard
        self.leren = None                            # (naam, [kenmerken], eindtijd) tijdens "onthoud mijn gezicht"
        self.bekenden = self._lees_bekenden()
        self.ok = False
        try:
            import cv2  # noqa: F401
            self.ok = True
        except ImportError:
            print("(gezichten volgen uit: opencv ontbreekt)")
        if self.ok:
            threading.Thread(target=self._loop, daemon=True).start()

    _BEKENDEN = os.path.join(HIER, "gezichten.json")    # NOOIT delen (staat in .gitignore)

    def _lees_bekenden(self):
        try:
            return json.load(open(self._BEKENDEN, encoding="utf-8"))
        except Exception:
            return {}

    def onthoud(self, naam):
        """Verzamelt 3 s lang kenmerken van het grootste gezicht en bewaart ze onder 'naam'."""
        self.leren = (naam, [], time.time() + 4)

    def vergeet(self, naam):
        self.bekenden.pop(naam, None)
        json.dump(self.bekenden, open(self._BEKENDEN, "w", encoding="utf-8"))

    def wie_zie_ik(self):
        return self.wie if time.time() - self.wie_tijd < 4 else None

    def _herken(self, rec, img, gezicht):
        import numpy as np
        k = rec.feature(rec.alignCrop(img, gezicht)).flatten()
        k = k / (np.linalg.norm(k) + 1e-9)
        if self.leren:
            naam, lijst, eind = self.leren
            lijst.append(k.tolist())
            if time.time() > eind or len(lijst) >= 8:
                self.leren = None
                if len(lijst) >= 3:
                    self.bekenden[naam] = lijst
                    json.dump(self.bekenden, open(self._BEKENDEN, "w", encoding="utf-8"))
                    self.zeg(f"Ik ken je nu, {naam}.")
                else:
                    self.zeg("Ik zag je niet goed genoeg. Kijk me even recht aan en vraag het nog eens.")
            return
        beste, score = None, 0.0
        for naam, lijst in self.bekenden.items():
            sc = max(float(np.dot(k, np.array(v))) for v in lijst)
            if sc > score:
                beste, score = naam, sc
        if beste and score >= 0.40:                      # SFace: cosinus >= 0,363 is dezelfde persoon; iets strenger
            self.wie, self.wie_tijd = beste, time.time()

    @staticmethod
    def _zoek(det, img, w, h):
        """17-12: zoek een gezicht; lukt het niet, dan opgelicht (tegenlicht van een lamp) en daarna iets gedraaid
        (camera van onderaf, hoofd schuin). Gevonden kaders gaan terug naar het gewone beeld."""
        import cv2
        import numpy as np
        det.setInputSize((w, h))
        _, f = det.detect(img)
        if f is not None:
            return f
        licht = cv2.convertScaleAbs(img, alpha=1.6, beta=10)
        _, f = det.detect(licht)
        if f is not None:
            return f
        for hoek in (-40, -30, -20, 20, 30):
            M = cv2.getRotationMatrix2D((w / 2, h / 2), hoek, 1)
            _, f = det.detect(cv2.warpAffine(licht, M, (w, h)))
            if f is not None:
                terug = cv2.invertAffineTransform(M)
                f = f.copy()
                for r in f:
                    mx, my = r[0] + r[2] / 2, r[1] + r[3] / 2
                    ox, oy = terug @ np.array([mx, my, 1.0])
                    r[0], r[1] = ox - r[2] / 2, oy - r[3] / 2
                return f
        return None

    def pauze(self, s=8):
        self.pauze_tot = time.time() + s

    def _loop(self):
        import cv2
        import numpy as np
        det = cv2.FaceDetectorYN.create(os.path.join(HIER, "modellen", "face_detection_yunet_2023mar.onnx"), "", (320, 240), 0.6)
        rec = None
        sf = os.path.join(HIER, "modellen", "face_recognition_sface_2021dec.onnx")
        if os.path.exists(sf):
            try:
                rec = cv2.FaceRecognizerSF.create(sf, "")
            except Exception as e:
                print("(gezichten herkennen uit:", e, ")")
        volgende_herkenning = 0.0
        fouten = 0
        while True:
            try:
                b = urllib.request.urlopen(f"http://{self.robot.adres}/foto.jpg", timeout=2).read()
                fouten = 0
            except Exception:
                fouten += 1
                time.sleep(min(10, fouten))
                continue
            img = cv2.imdecode(np.frombuffer(b, np.uint8), cv2.IMREAD_COLOR)
            if img is None:
                continue
            h, w = img.shape[:2]
            f = self._zoek(det, img, w, h)
            if self.op_beeld:
                try:
                    self.op_beeld(img, f)
                except Exception as e:
                    print("(grapjes:", e, ")")
            if f is None or time.time() < self.pauze_tot:
                self._misschien_dommelen()
                time.sleep(.15)
                continue
            groot = max(f, key=lambda r: r[2] * r[3])
            x, y, fw, fh = groot[:4]
            if rec is not None and (self.leren or time.time() >= volgende_herkenning):
                volgende_herkenning = time.time() + 1.5
                try:
                    self._herken(rec, img, groot)
                except Exception as e:
                    print("(herkennen mislukt:", e, ")")
            dx, dy = (x + fw / 2) / w * 2 - 1, (y + fh / 2) / h * 2 - 1
            nu = time.time()
            weg = nu - self.laatst_gezien
            self.laatst_gezien = nu
            if self.dommelt:                          # iemand komt kijken: wakker worden (idee Reachy Mini: slaap na inactiviteit)
                self.dommelt = False
                self.robot.api("instelling", slapen=0)
            self.aantal = len(f)
            self.robot.api("gezicht", dx=round(dx, 3), dy=round(dy, 3))
            if weg > 30 * 60 and nu - self.laatste_groet > 30 * 60 and not self.bezig.locked():
                self.laatste_groet = nu
                threading.Thread(target=self._groet, args=(weg,), daemon=True).start()
            time.sleep(.1)

    def _groet(self, weg):
        time.sleep(1.6)                                  # even tijd om te herkennen wie het is
        naam = self.wie_zie_ik()
        u = datetime.datetime.now().hour
        dagdeel = "Goedemorgen" if 5 <= u < 12 else "Goedemiddag" if u < 18 else "Goedenavond" if u < 23 else "Hoi"
        if naam:
            zin = f"{dagdeel} {naam}! Fijn je te zien." if weg > 6 * 3600 else random.choice([f"Hé {naam}, daar ben je weer!", f"Hoi {naam}!"])
        elif self.bekenden:
            zin = f"{dagdeel}! Jou ken ik nog niet. Wie ben jij?"
        elif weg > 6 * 3600:
            zin = f"{dagdeel}! Fijn je te zien."
        else:
            zin = random.choice(["Hé, daar ben je weer!", f"{dagdeel}! Ik had je al gemist.", "Hoi! Ik zie je."])
        self.zeg(zin)

    def actief(self):
        """Het brein hoorde iets voor SAM: telt als bezigheid, en wekt hem als hij zelf was gaan dommelen."""
        self.laatst_actief = time.time()
        if self.dommelt:
            self.dommelt = False
            self.robot.api("instelling", slapen=0)

    def _misschien_dommelen(self):
        nu = time.time()
        stil = nu - max(self.laatst_gezien, self.laatst_actief)
        if self.dut_na and not self.dommelt and stil > self.dut_na and not self.bezig.locked():
            self.dommelt = True
            print("  (SAM dommelt in: al", int(stil // 60), "minuten niemand gezien of gehoord)")
            self.robot.api("instelling", slapen=1)

    def ziet_iemand(self):
        return time.time() - self.laatst_gezien < 3


# ---------- geluid en media op de pc (gewone Windows-toetsen, werkt ook voor YouTube in de browser) ----------
_TOETS = {"harder": 0xAF, "zachter": 0xAE, "stil": 0xAD, "pauze": 0xB3, "volgende": 0xB0, "vorige": 0xB1}


def volume(stap=0, stil=False):
    """Zet het pc-volume rechtstreeks (volume.ps1). Geeft het nieuwe volume in % terug (-1 = net op stil gezet)."""
    import subprocess
    ps = os.path.join(os.path.dirname(os.path.abspath(__file__)), "volume.ps1")
    arg = ["-Stil"] if stil else ["-Stap", str(stap)]
    r = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", ps] + arg,
                       capture_output=True, text=True, timeout=20, creationflags=0x08000000)
    try:
        return int(r.stdout.strip().splitlines()[-1])
    except Exception:
        return None


def media(soort, keer=1):
    import ctypes
    if soort in ("harder", "zachter", "stil"):
        v = volume(stil=True) if soort == "stil" else volume((2 if soort == "harder" else -2) * keer)
        if v is not None:
            print("  (volume:", "stil" if v == -1 else f"{v}%", ")")
            return
    k = _TOETS[soort]
    for _ in range(keer):
        ctypes.windll.user32.keybd_event(k, 0, 0, 0)
        ctypes.windll.user32.keybd_event(k, 0, 2, 0)


# ---------- YouTube in de browser bedienen (16-12: mediatoets 'volgende' werkte niet in Edge; Shift+N wel) ----------
def youtube_vooraan():
    """Zet het browservenster met YouTube vooraan. True als gevonden."""
    import ctypes
    from ctypes import wintypes
    u = ctypes.windll.user32
    gevonden = []

    @ctypes.WINFUNCTYPE(wintypes.BOOL, wintypes.HWND, wintypes.LPARAM)
    def zoek(h, _):
        if u.IsWindowVisible(h):
            n = u.GetWindowTextLengthW(h)
            if n:
                b = ctypes.create_unicode_buffer(n + 1)
                u.GetWindowTextW(h, b, n + 1)
                if "YouTube" in b.value:
                    gevonden.append(h)
                    return False
        return True
    u.EnumWindows(zoek, 0)
    if not gevonden:
        return False
    h = gevonden[0]
    if u.IsIconic(h):
        u.ShowWindow(h, 9)
    if u.GetForegroundWindow() != h:
        # een onschuldige toets (F24) geeft een achtergrondprogramma het recht om een venster vooraan te zetten.
        # NIET Alt: die zette in Edge het menu actief, waarna Shift+N niet meer bij YouTube aankwam.
        u.keybd_event(0x87, 0, 0, 0); u.keybd_event(0x87, 0, 2, 0)
        u.SetForegroundWindow(h)
    time.sleep(.3)
    return True


def youtube_toets(soort):
    """volgende = Shift+N, vorige = Shift+P, pauze = k (YouTube-sneltoetsen). False als er geen YouTube-venster is."""
    import ctypes
    u = ctypes.windll.user32
    if not youtube_vooraan():
        return False
    toets = {"volgende": (0x10, 0x4E), "vorige": (0x10, 0x50), "pauze": (None, 0x4B)}[soort]
    shift, k = toets
    u.keybd_event(0x1B, 0, 0, 0); u.keybd_event(0x1B, 0, 2, 0)    # Esc: focus terug naar de pagina (uit menu/adresbalk)
    time.sleep(.15)
    if shift:
        u.keybd_event(shift, 0, 0, 0)
    u.keybd_event(k, 0, 0, 0); u.keybd_event(k, 0, 2, 0)
    if shift:
        u.keybd_event(shift, 0, 2, 0)
    return True


# ---------- programma's op de pc openen (vaste, veilige lijst; idee uit Xiaozhi 'PC desktop operation') ----------
PROGRAMMAS = {
    "kladblok": ["notepad.exe"], "rekenmachine": ["calc.exe"], "verkenner": ["explorer.exe"],
    "paint": ["mspaint.exe"], "instellingen": ["explorer.exe", "ms-settings:"], "taakbeheer": ["taskmgr.exe"],
    "downloads": ["explorer.exe", os.path.join(os.path.expanduser("~"), "Downloads")],
    "camera": ["explorer.exe", "microsoft.windows.camera:"], "klok": ["explorer.exe", "ms-clock:"],
    "agenda": ["explorer.exe", "outlookcal:"], "mail": ["explorer.exe", "mailto:"],
}


def open_programma(naam):
    """Opent alleen programma's uit PROGRAMMAS. Geeft de gebruikte naam terug of None."""
    import subprocess
    naam = (naam or "").lower().strip()
    sleutel = naam if naam in PROGRAMMAS else next((k for k in PROGRAMMAS if k in naam or naam in k), None)
    if not sleutel:
        return None
    subprocess.Popen(PROGRAMMAS[sleutel])
    return sleutel
