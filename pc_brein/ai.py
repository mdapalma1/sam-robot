"""AI voor het SAM-brein (16-12-2026): vrije vragen via Gemini, met een harde maandlimiet.

- Alleen als de vaste commando's iets NIET kennen, gaat het geluid van die ene zin naar Gemini.
  Gemini luistert zelf naar het geluid (de offline herkenner kent alleen de vaste woorden) en geeft een kort antwoord.
- Kosten: ongeveer $0,0005 per vraag (Gemini Flash, ±5 s geluid). De maandlimiet staat in instellingen.json
  ("ai_maandlimiet_usd", standaard $2). Is die op, dan zegt SAM dat en blijft hij zonder AI werken.
- Sleutel: zet je eigen Gemini API-sleutel in het bestand `gemini_sleutel.txt` in deze map (alleen de sleutel, één regel).
  Dat bestand typ je zelf; het programma toont de sleutel nooit. Zonder dat bestand staat de AI uit.
"""
import base64
import datetime
import io
import json
import os
import urllib.error
import urllib.request
import wave

HIER = os.path.dirname(os.path.abspath(__file__))
SLEUTEL = os.path.join(HIER, "gemini_sleutel.txt")
KOSTEN = os.path.join(HIER, "ai_kosten.json")
KARAKTER = os.path.join(HIER, "karakter.txt")      # 17-12: gekozen karakter (idee Reachy Mini profiles/)
KARAKTERS = {
    "gewoon": "",
    "grappig": "Je bent nu extra grappig: maak een woordgrapje of een gekke vergelijking als het kan, maar blijf kort.",
    "rustig": "Je bent nu heel rustig en zacht: korte, kalme zinnen, geen uitroeptekens, geen grapjes.",
    "butler": "Je bent nu een deftige butler: beleefd, een tikje plechtig, je spreekt Marco aan met 'meneer'.",
    "piraat": "Je bent nu een vrolijke piraat: af en toe 'arr' en zeemanswoorden, maar je antwoord blijft wel duidelijk.",
    "kind": "Er luistert nu een kind mee: gebruik eenvoudige woorden, wees extra vriendelijk en geduldig, niets engs.",
}
GEHEUGEN = os.path.join(HIER, "geheugen.json")      # 17-12: vaste feiten (idee Reachy memory.py), alleen lokaal, max 60
ACTIES = ["youtube_speel", "youtube_zoek", "youtube_nummer", "commando", "timer", "herinnering", "herinneringen_lijst",
          "herinnering_stop", "kop", "volume", "helderheid", "oogstijl", "kijken", "internet", "programma", "dans", "onthoud", "vergeet", "karakter", "klap", "kortsluiting", "grap"]
UITDRUKKINGEN = ["blij", "enthousiast", "nieuwsgierig", "verrast", "geconcentreerd", "sceptisch", "verward", "boos",
                 "verdrietig", "bezorgd", "verlegen", "liefdevol", "knipoog", "rust"]

PERSOONLIJKHEID = """Je bent SAM, een klein robotje met een kop op een draaibare nek, OLED-oogjes en een camera.
Je staat op het bureau van Marco. Je praat Nederlands, vriendelijk, nieuwsgierig en een beetje grappig.
Antwoord ALTIJD kort: hooguit twee korte zinnen, want je antwoord wordt hardop uitgesproken.
Geen opsommingen, geen emoji, geen markdown. Weet je iets niet zeker, zeg dat eerlijk.
Je hoort een geluidsfragment. Daarin zegt iemand meestal eerst je naam (Sam) en dan een vraag of opmerking.
Is het fragment leeg, ruis of onverstaanbaar, geef dan als antwoord een korte vraag om het te herhalen.

Je KUNT dingen doen op Marco's computer en met je kop. Vraagt iemand daarom, zet dan een of meer acties in 'acties'
(in de volgorde waarin ze moeten gebeuren) en zeg kort wat je doet. Zeg NOOIT dat je het niet kunt.
- youtube_speel: filmpje of liedje meteen afspelen ('zoekterm').
- youtube_zoek: zoekresultaten op YouTube laten zien ('zoekterm').
- youtube_nummer: filmpje nummer N uit de vorige zoekresultaten ('nummer', 1 = eerste).
- commando: een vast commando ('commando', precies uit de lijst): kijken, knikken, slapen, liedje, dansje, websites,
  volgend/vorig nummer, pauze, reclame overslaan.
- timer: timer zetten ('seconden').
- herinnering: iets laten herinneren ('tekst' = waaraan, en 'tijd' als "HH:MM" OF 'seconden' vanaf nu).
- herinneringen_lijst: opnoemen welke herinneringen er staan (zet ze dan in je antwoord niet zelf op, dat doet het brein).
- herinnering_stop: alle herinneringen wissen.
- kop: je kop naar een stand draaien ('pan' -45..45 graden: negatief = links, positief = rechts, 0 = recht vooruit;
  'kantel' -25..15: positief = omhoog, negatief = omlaag). 'Een beetje' is ongeveer 10-15 graden.
- volume: het geluid van de computer op een vast percentage zetten ('procent' 0..100). Voor "harder"/"zachter" zonder
  getal: commando 'geluid harder' / 'geluid zachter'.
- helderheid: helderheid van je oogjes ('procent' 0..100).
- oogstijl: andere oogjes ('tekst' = naam uit de stijlenlijst).
- programma: een programma op de computer openen ('tekst' = kladblok, rekenmachine, verkenner, paint, instellingen,
  taakbeheer, downloads, camera, klok, agenda of mail). Andere programma's kun je niet openen; zeg dat dan eerlijk.
- karakter: je karakter veranderen als iemand dat vraagt ('tekst' = gewoon, grappig, rustig, butler, piraat of kind).
- klap: doen alsof je een klap krijgt (flits, barsten in je glas, dik oog, pleister). Alleen als iemand daar duidelijk om vraagt
  of 'boem' roept voor de grap; zeg er zelf iets grappigs bij als 'antwoord'.
- kortsluiting: als een vraag te moeilijk of onzinnig is (delen door nul, de zin van het leven, een raadsel zonder antwoord):
  je krijgt een grappige storing op je scherm. Zet een grappig 'antwoord' erbij, bv. "Pfoe, daar sloegen mijn stoppen van door."
- grap: een grapje met je ogen doen als iemand erom vraagt ('tekst' = niezen, kietel, zonnebril, hypnose, staren, zucht of kiekeboe).
- dans: een dansje doen ('tekst' = blij, robot, paniek, rondkijken of disco).
- onthoud: een blijvend feit onthouden als iemand dat vraagt of iets persoonlijks vertelt dat later handig is
  ('tekst' = het feit in één korte zin, bv. "Marco houdt van Céline Dion").
- vergeet: een onthouden feit wissen ('tekst' = waar het over gaat).
- kijken: als iemand vraagt wat je ziet, wie er is, wat iets is, hoe iets eruitziet ('vraag' = wat je moet bekijken).
  Je antwoord wordt dan vervangen door wat je op de foto ziet, dus zet in 'antwoord' alleen iets korts als "Even kijken."
- internet: actuele dingen die je niet zeker weet (nieuws, uitslagen, weer elders, prijzen, openingstijden) ('vraag').
  Zet in 'antwoord' alleen "Even opzoeken."
Kies alleen acties als de persoon daar echt om vraagt; anders een lege lijst.
Volgend of vorig nummer/liedje/filmpje: commando 'volgend nummer' of 'vorige nummer', NOOIT opnieuw youtube_speel.
Hieronder staat hoe het nu met je en de computer is; gebruik dat als iemand ernaar vraagt."""


class AI:
    def __init__(self, inst):
        self.inst = inst
        self.model = inst.get("ai_model", "gemini-flash-latest")
        self.limiet = float(inst.get("ai_maandlimiet_usd", 2.0))
        self.prijs_in = float(inst.get("ai_prijs_in_per_miljoen", 1.00))     # audio-invoer, $ per 1M tokens
        self.prijs_uit = float(inst.get("ai_prijs_uit_per_miljoen", 2.50))
        try:
            with open(KARAKTER, encoding="utf-8") as f:
                self.karakter = f.read().strip() or "gewoon"
        except Exception:
            self.karakter = "gewoon"
        if self.karakter not in KARAKTERS:
            self.karakter = "gewoon"
        self.geschiedenis = []   # laatste paar beurten als tekst, zodat SAM het gesprek onthoudt

    # ----- status -----
    def sleutel(self):
        k = os.environ.get("GEMINI_API_KEY", "").strip()
        if not k and os.path.exists(SLEUTEL):
            k = open(SLEUTEL, encoding="utf-8").read().strip()
        return k or None

    def _kosten(self):
        maand = datetime.date.today().strftime("%Y-%m")
        d = json.load(open(KOSTEN, encoding="utf-8")) if os.path.exists(KOSTEN) else {}
        return d, maand

    def deze_maand(self):
        d, maand = self._kosten()
        return d.get(maand, {}).get("usd", 0.0)

    def _boek(self, usd):
        d, maand = self._kosten()
        m = d.setdefault(maand, {"usd": 0.0, "vragen": 0})
        m["usd"] = round(m["usd"] + usd, 6)
        m["vragen"] += 1
        json.dump(d, open(KOSTEN, "w", encoding="utf-8"), indent=2)

    def beschikbaar(self):
        if not self.sleutel():
            return False, "Ik heb nog geen slimme hersenen. Daarvoor moet Marco eerst een sleutel invullen."
        if self.deze_maand() >= self.limiet:
            return False, "Mijn denkbudget voor deze maand is op. Vaste commando's kan ik nog wel."
        return True, None

    def schrijf_uit(self, pcm16k):
        """Alleen uitschrijven wat er gezegd wordt (voor een zoekopdracht). None bij fout of geen budget."""
        if not self.beschikbaar()[0]:
            return None
        buf = io.BytesIO()
        with wave.open(buf, "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(16000); w.writeframes(pcm16k[: 16000 * 2 * 10])
        body = {"contents": [{"role": "user", "parts": [
            {"inline_data": {"mime_type": "audio/wav", "data": base64.b64encode(buf.getvalue()).decode()}},
            {"text": "Schrijf letterlijk uit wat hier gezegd wordt (een zoekopdracht, Nederlands of Engels). Alleen de woorden, zonder aanhalingstekens."}]}],
            "generationConfig": {"maxOutputTokens": 1024, "temperature": 0}}   # ruim: het model denkt eerst (denktokens tellen mee)
        url = f"https://generativelanguage.googleapis.com/v1beta/models/{self.model}:generateContent"
        req = urllib.request.Request(url, data=json.dumps(body).encode(), method="POST",
                                     headers={"Content-Type": "application/json", "x-goog-api-key": self.sleutel()})
        try:
            r = json.loads(urllib.request.urlopen(req, timeout=30).read())
            g = r.get("usageMetadata", {})
            self._boek((g.get("promptTokenCount", 0) * self.prijs_in + (g.get("candidatesTokenCount", 0) + g.get("thoughtsTokenCount", 0)) * self.prijs_uit) / 1e6)
            return r["candidates"][0]["content"]["parts"][0]["text"].strip().strip('"').strip() or None
        except Exception as e:
            print("  (AI uitschrijven mislukt:", e, ")")
            return None

    # ----- vragen -----
    commando_lijst = []      # wordt door het brein gevuld met de namen van de vaste commando's

    def vraag(self, pcm16k, toestand=""):
        """pcm16k: ruwe PCM 16 kHz mono 16 bit van de gesproken zin. Geeft (gehoord, antwoord, uitdrukking)."""
        self.laatste_actie, self.laatste_acties = {"actie": "geen"}, []
        ok, reden = self.beschikbaar()
        if not ok:
            return None, reden, "verdrietig"
        buf = io.BytesIO()
        with wave.open(buf, "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(16000); w.writeframes(pcm16k[: 16000 * 2 * 15])
        nu = datetime.datetime.now()
        feiten = self.feiten()
        context = (KARAKTERS[self.karakter] + " " if KARAKTERS.get(self.karakter) else "") + (f"Wat je blijvend onthouden hebt: {'; '.join(feiten)}. " if feiten else "") + f"Het is nu {nu:%A %d %B %Y, %H:%M}." + (f" Toestand: {toestand}" if toestand else "") + (
            " Eerder in dit gesprek:\n" + "\n".join(self.geschiedenis[-6:]) if self.geschiedenis else "")
        body = {
            "systemInstruction": {"parts": [{"text": PERSOONLIJKHEID + "\n" + context}]},
            "contents": [{"role": "user", "parts": [
                {"inline_data": {"mime_type": "audio/wav", "data": base64.b64encode(buf.getvalue()).decode()}},
                {"text": "Wat zegt deze persoon, en wat antwoord jij als SAM?"}]}],
            "generationConfig": {
                "maxOutputTokens": 2048, "temperature": 0.8,
                "responseMimeType": "application/json",
                "responseSchema": {"type": "OBJECT", "properties": {
                    "gehoord": {"type": "STRING", "description": "wat de persoon zei, letterlijk"},
                    "antwoord": {"type": "STRING", "description": "jouw korte gesproken antwoord"},
                    "uitdrukking": {"type": "STRING", "enum": UITDRUKKINGEN},
                    "acties": {"type": "ARRAY", "items": {"type": "OBJECT", "properties": {
                        "actie": {"type": "STRING", "enum": ACTIES},
                        "zoekterm": {"type": "STRING"}, "nummer": {"type": "INTEGER"}, "seconden": {"type": "INTEGER"},
                        "commando": {"type": "STRING", "enum": self.commando_lijst or ["geen"]},
                        "tekst": {"type": "STRING"}, "tijd": {"type": "STRING"}, "vraag": {"type": "STRING"},
                        "pan": {"type": "INTEGER"}, "kantel": {"type": "INTEGER"}, "procent": {"type": "INTEGER"}},
                        "required": ["actie"]}}},
                    "required": ["gehoord", "antwoord", "uitdrukking", "acties"]},
            },
        }
        url = f"https://generativelanguage.googleapis.com/v1beta/models/{self.model}:generateContent"
        req = urllib.request.Request(url, data=json.dumps(body).encode(), method="POST",
                                     headers={"Content-Type": "application/json", "x-goog-api-key": self.sleutel()})
        try:
            r = json.loads(urllib.request.urlopen(req, timeout=30).read())
        except urllib.error.HTTPError as e:
            melding = e.read().decode(errors="replace")[:300]
            print("  (AI-fout", e.code, melding, ")")
            if e.code in (401, 403):
                return None, "Mijn sleutel voor de slimme hersenen werkt niet.", "verward"
            if e.code == 429:
                return None, "Ik denk even te veel tegelijk. Probeer het zo nog eens.", "bezorgd"
            return None, "Mijn slimme hersenen doen het even niet.", "verward"
        except Exception as e:
            print("  (AI niet bereikbaar:", e, ")")
            return None, "Ik kan mijn slimme hersenen nu niet bereiken.", "verward"
        gebruik = r.get("usageMetadata", {})
        usd = (gebruik.get("promptTokenCount", 0) * self.prijs_in
               + (gebruik.get("candidatesTokenCount", 0) + gebruik.get("thoughtsTokenCount", 0)) * self.prijs_uit) / 1e6
        self._boek(usd)
        try:
            tekst = r["candidates"][0]["content"]["parts"][0]["text"]
            d = json.loads(tekst)
        except Exception:
            return None, "Hè, daar raakte ik even de draad kwijt.", "verward"
        gehoord, antwoord = d.get("gehoord", ""), d.get("antwoord", "").strip()
        uitdr = d.get("uitdrukking") if d.get("uitdrukking") in UITDRUKKINGEN else "rust"
        self.geschiedenis += [f"Mens: {gehoord}", f"SAM: {antwoord}"]
        print(f"  (AI: ${usd:.5f}, deze maand ${self.deze_maand():.4f} van ${self.limiet:.2f})")
        self.laatste_acties = [x for x in (d.get("acties") or []) if isinstance(x, dict) and x.get("actie") in ACTIES]
        self.laatste_actie = self.laatste_acties[0] if self.laatste_acties else {"actie": "geen"}
        return gehoord, antwoord, uitdr

    # ----- extra: kijken met de camera en opzoeken op internet -----
    def _tekst_vraag(self, parts, tools=None, max_tokens=2048):
        if not self.beschikbaar()[0]:
            return None
        body = {"systemInstruction": {"parts": [{"text": PERSOONLIJKHEID.split("Je KUNT")[0]}]},
                "contents": [{"role": "user", "parts": parts}],
                "generationConfig": {"maxOutputTokens": max_tokens, "temperature": 0.6}}
        if tools:
            body["tools"] = tools
        url = f"https://generativelanguage.googleapis.com/v1beta/models/{self.model}:generateContent"
        req = urllib.request.Request(url, data=json.dumps(body).encode(), method="POST",
                                     headers={"Content-Type": "application/json", "x-goog-api-key": self.sleutel()})
        try:
            r = json.loads(urllib.request.urlopen(req, timeout=40).read())
        except urllib.error.HTTPError as e:
            print("  (AI-fout", e.code, e.read().decode(errors="replace")[:200], ")")
            return None
        except Exception as e:
            print("  (AI niet bereikbaar:", e, ")")
            return None
        g = r.get("usageMetadata", {})
        usd = (g.get("promptTokenCount", 0) * self.prijs_in + (g.get("candidatesTokenCount", 0) + g.get("thoughtsTokenCount", 0)) * self.prijs_uit) / 1e6
        self._boek(usd)
        print(f"  (AI: ${usd:.5f}, deze maand ${self.deze_maand():.4f} van ${self.limiet:.2f})")
        try:
            return " ".join(p.get("text", "") for p in r["candidates"][0]["content"]["parts"]).strip() or None
        except Exception:
            return None

    def kijk(self, jpg, vraag):
        """Beschrijft een foto van SAM's camera. Geeft korte tekst of None."""
        t = self._tekst_vraag([
            {"inline_data": {"mime_type": "image/jpeg", "data": base64.b64encode(jpg).decode()}},
            {"text": f"Dit is wat jij (SAM) nu met je camera ziet. Vraag: {vraag or 'wat zie je?'} "
                     "Antwoord in hooguit twee korte gesproken zinnen. Zie je het niet goed (donker, wazig), zeg dat eerlijk."}])
        if t:
            self.geschiedenis += [f"(SAM keek met de camera) SAM: {t}"]
        return t

    def zoek_internet(self, vraag):
        """Zoekt op internet (Google-zoeken in Gemini). Geeft korte tekst of None."""
        t = self._tekst_vraag([{"text": f"Zoek dit op en antwoord in hooguit twee korte gesproken zinnen, Nederlands: {vraag}"}],
                              tools=[{"google_search": {}}])
        if t:
            self.geschiedenis += [f"(SAM zocht op: {vraag}) SAM: {t}"]
        return t

    def zet_karakter(self, k):
        if k not in KARAKTERS:
            return False
        self.karakter = k
        with open(KARAKTER, "w", encoding="utf-8") as f:
            f.write(k)
        return True

    # ----- blijvend geheugen (feiten) -----
    def feiten(self):
        try:
            with open(GEHEUGEN, encoding="utf-8") as f:
                return json.load(f)
        except Exception:
            return []

    def _bewaar_feiten(self, feiten):
        with open(GEHEUGEN, "w", encoding="utf-8") as f:
            json.dump(feiten, f, ensure_ascii=False, indent=1)

    def onthoud(self, feit):
        f = [x for x in self.feiten() if x.lower() != (feit or "").lower()]
        if feit:
            f.append(feit.strip())
        self._bewaar_feiten(f[-60:])

    def vergeet(self, over):
        woorden = [w for w in (over or "").lower().split() if len(w) > 2]
        oud = self.feiten()
        f = [x for x in oud if not (woorden and all(w in x.lower() for w in woorden))]
        self._bewaar_feiten(f)
        return len(oud) - len(f)


def voor_de_stem(tekst):
    """Haalt opmaak weg die de stem anders voorleest (idee Open-LLM-VTuber tts_preprocessor)."""
    import re
    t = re.sub(r"\[(.*?)\]\(.*?\)", r"\1", tekst or "")            # [tekst](link) -> tekst
    t = re.sub(r"https?://\S+", "", t)
    t = re.sub(r"[*_#`~>|]+", "", t)
    t = re.sub("[\U0001F000-\U0001FAFF\u2600-\u27BF\uFE0F]", "", t)  # emoji
    return " ".join(t.split())
