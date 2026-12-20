"""Grappige interacties van SAM (17-12), allemaal zonder AI.
Effecten zelf zitten in de firmware (2.2): /api/effect?e=niezen|hik|kietel|hypnose|kortsluiting|zucht|zonnebril|traan|staren
Hier: wanneer ze gebeuren (commando's, camerabeeld, tijd) en wat SAM erbij zegt.
Camera-triggers (kietelen, fel licht, kiekeboe) zijn eerste schattingen: drempels afstellen met SAM."""
import random
import threading
import time


class Grapjes:
    def __init__(self, robot, zeg_los, bezig, gezichten):
        self.robot, self.zeg, self.bezig, self.gez = robot, zeg_los, bezig, gezichten
        self.hik_tot = 0.0
        self.nies_tijd = 0.0
        self.laatst = {}                     # naam -> tijd (om niet te vaak hetzelfde te doen)
        self.vorig_klein = None              # vorig verkleind grijs beeld (kietelen)
        self.beweging = []                   # laatste ~10 beelden: veel beweging ja/nee
        self.helder = []                     # laatste helderheden (fel licht)
        self.groot_gezicht_weg = 0.0         # kiekeboe: wanneer verdween een dichtbij gezicht
        self.kiekeboe_spel_tot = 0.0
        self.volgende_nies = time.time() + random.uniform(60, 120) * 60

    # ---------- hulp ----------
    def effect(self, e, ms=None):
        if ms:
            self.robot.api("effect", e=e, ms=int(ms))
        else:
            self.robot.api("effect", e=e)

    def mag(self, naam, sec):
        nu = time.time()
        if nu - self.laatst.get(naam, 0) < sec:
            return False
        self.laatst[naam] = nu
        return True

    def los(self, f, *a):
        print("  (grapje:", f.__name__.strip("_"), ")")
        threading.Thread(target=f, args=a, daemon=True).start()

    # ---------- commando's ----------
    def doe(self, naam):
        """Vaste commando's 'grap:<naam>'. Geeft True terug."""
        f = {"niezen": self.nies, "gezondheid": self.gezondheid, "kietel": self.kietel, "zonnebril": self.zonnebril,
             "hypnose": self.hypnose, "staren": self.staarwedstrijd, "boe": self.boe, "kiekeboe": self.kiekeboe,
             "zucht": self.zucht, "kortsluiting": self.kortsluiting, "zin": self.zin_van_het_leven, "hik": self.hik_start}.get(naam)
        if f:
            self.gez.pauze(8)
            self.los(f)
        return bool(f)

    def nies(self):
        self.effect("niezen")
        self.nies_tijd = time.time() + 1.3
        time.sleep(2.8)
        if time.time() - self.nies_tijd < 6:
            self.zeg(random.choice(["Pardon!", "Oei, sorry.", "Hatsjoe... pardon!"]))

    def gezondheid(self):
        if time.time() - self.nies_tijd < 15:
            self.robot.uitdrukking("blij", 2000)
            self.zeg(random.choice(["Dank je wel!", "Dankjewel, lief van je.", "Dank je! Ik ben vast verkouden."]))
        else:
            self.robot.uitdrukking("verward", 2000)
            self.zeg("Gezondheid? Ik heb toch niet geniesd?")

    def kietel(self):
        self.effect("kietel")
        time.sleep(.4)
        self.zeg(random.choice(["Hé, niet kietelen.", "Haha, dat kietelt. Hou op.", "Daar ben ik dus gevoelig, ja."]))

    def zonnebril(self):
        self.effect("zonnebril")
        self.zeg(random.choice(["Zo. Cool hè?", "Te veel licht hier.", "Ik ben er klaar voor."]))

    def hypnose(self):
        self.effect("hypnose")
        time.sleep(2.5)
        self.zeg("Ja... meester... ik doe alles... wat u zegt...")
        time.sleep(3.5)
        self.robot.uitdrukking("verrast", 1500)
        self.zeg("Huh? Waar was ik?")

    def staarwedstrijd(self):
        self.zeg("Oké, staarwedstrijd! Wie het eerst knippert, verliest. Drie, twee, een... nu!")
        ms = random.randint(6000, 12000)
        self.effect("staren", ms)
        time.sleep(ms / 1000 + .2)
        self.effect("traan", 3000)
        self.zeg(random.choice(["Neeee, ik knipperde! Jij wint.", "Mijn oogjes prikten! Jij wint deze keer.", "Verloren... revanche?"]))

    def zucht(self):
        self.effect("zucht")
        time.sleep(1.6)
        self.zeg(random.choice(["Pfff.", "Zucht...", "Pfff, saai hoor."]))

    def kortsluiting(self):
        self.effect("kortsluiting")
        time.sleep(4.8)
        self.robot.uitdrukking("verward", 1500)
        self.zeg(random.choice(["Pfoe. Even een storing. Ik ben er weer.", "Dat was te moeilijk voor mijn chippie.", "Sorry, ik moest even herstarten."]))

    def zin_van_het_leven(self):
        self.effect("kortsluiting")
        time.sleep(4.8)
        self.robot.uitdrukking("geconcentreerd", 2000)
        self.zeg("Na lang rekenen... tweeënveertig.")

    def kiekeboe(self):
        self.kiekeboe_spel_tot = time.time() + 90
        self.robot.uitdrukking("nieuwsgierig", 2000)
        self.zeg("Kiekeboe spelen? Leuk! Verstop je maar.")

    # ---------- de hik (na het discodansje) ----------
    def hik_start(self, sec=60):
        if time.time() < self.hik_tot:
            return
        self.hik_tot = time.time() + sec
        self.los(self._hik_loop)

    def _hik_loop(self):
        time.sleep(2)
        while time.time() < self.hik_tot:
            if not self.bezig.locked():
                self.effect("hik")
            time.sleep(random.uniform(3.5, 8))

    def boe(self):
        if time.time() < self.hik_tot:
            self.hik_tot = 0
            self.robot.uitdrukking("verrast", 1500)
            time.sleep(.6)
            self.zeg("Oh! Hij is weg. Dank je wel!")
        else:
            self.robot.uitdrukking("verrast", 1500)
            self.zeg(random.choice(["Ah! Je liet me schrikken!", "Boe terug!"]))

    # ---------- verkeerd liedje ----------
    def volgend_nummer(self):
        """Na 'volgend nummer': soms vond SAM het vorige juist mooi."""
        if random.random() < .2 and self.mag("traan", 600):
            self.los(self._traan)

    def _traan(self):
        time.sleep(1.2)
        self.effect("traan", 3500)
        self.zeg(random.choice(["Ah, die vond ik net zo mooi...", "Nou ja. Die was mijn favoriet.", "Snif. Oké, de volgende dan."]))

    # ---------- camerabeeld (aangeroepen vanuit Gezichten, ± 5 per seconde) ----------
    def beeld(self, img, gezichten):
        try:
            import cv2
            import numpy as np
        except ImportError:
            return
        nu = time.time()
        grijs = cv2.cvtColor(img, cv2.COLOR_BGR2GRAY)
        klein = cv2.resize(grijs, (32, 24), interpolation=cv2.INTER_AREA).astype(np.int16)
        h = float(klein.mean())
        if self.bezig.locked() or nu < self.gez.pauze_tot:
            self.vorig_klein = klein; self.beweging.clear(); self.helder = [h]
            return
        # kietelen: hand die snel heen en weer zwaait vlak voor de camera (veel verandering, ± 2 s lang, geen gezicht)
        if self.vorig_klein is not None:
            veel = (np.abs(klein - self.vorig_klein) > 30).mean() > .25    # 17-12 getest: camera geeft maar ± 3 beelden/s
            self.beweging = (self.beweging + [veel and gezichten is None])[-8:]
            if self.gez.dommelt and sum(self.beweging[-4:]) >= 2:          # zwaaien wekt hem (zijn kop hangt, hij ziet dan geen gezicht)
                self.beweging.clear(); self.gez.actief(); self.robot.uitdrukking("verrast", 1500); print("  (wakker gezwaaid)")
            elif sum(self.beweging) >= 5 and self.mag("kietel", 120):
                self.beweging.clear()
                self.los(self.kietel)
        self.vorig_klein = klein
        # fel licht: helderheid springt binnen 1 s fors omhoog (lamp aan, zon)
        self.helder = (self.helder + [h])[-4:]           # ± 1,3 s bij 3 beelden/s; 17-12: ook in een al lichte kamer
        if len(self.helder) >= 4 and h - min(self.helder[:-1]) > max(40, .4 * min(self.helder[:-1])) and self.mag("licht", 300):
            self.los(self.zonnebril)
        # kiekeboe: dichtbij gezicht verdwijnt en komt binnen 2-12 s terug (ook zonder spel, dan wel zeldzamer)
        groot = gezichten is not None and max(r[2] for r in gezichten) > img.shape[1] * .30
        if groot:
            weg = nu - self.groot_gezicht_weg if self.groot_gezicht_weg else 0
            if 2 < weg < 12 and (nu < self.kiekeboe_spel_tot or self.mag("kiekeboe_vanzelf", 1800)):
                self.los(self._kiekeboe_gevonden)
            self.groot_gezicht_weg = 0.0
            self._groot_gezien = nu
        elif gezichten is None and nu - getattr(self, "_groot_gezien", 0) < .6 and not self.groot_gezicht_weg:
            self.groot_gezicht_weg = nu                              # was er net nog, nu ineens weg
            if nu < self.kiekeboe_spel_tot:
                self.robot.uitdrukking("nieuwsgierig", 3000)
        # verveling en af en toe niezen (alleen als er iemand is)
        if gezichten is not None:
            if nu - self.gez.laatst_actief > 10 * 60 and self.mag("verveling", 15 * 60):
                self.los(self._verveling)
            elif nu > self.volgende_nies and nu - self.gez.laatst_actief > 60:
                self.volgende_nies = nu + random.uniform(60, 150) * 60
                self.los(self.nies)

    def _kiekeboe_gevonden(self):
        self.robot.uitdrukking("enthousiast", 2500)
        self.zeg(random.choice(["Kiekeboe! Daar ben je!", "Gevonden!", "Kiekeboe. Ik zag je heus wel."]))

    def _verveling(self):
        self.zucht()
        time.sleep(1.5)
        self.zeg(random.choice(["Ik verveel me een beetje. Zullen we iets doen?", "Saai... doe je een dansje met me?"]))
        import extra
        extra.dansje(self.robot, "blij")
