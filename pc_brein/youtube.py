"""YouTube voor het SAM-brein (16-12-2026): zoeken en een filmpje meteen afspelen.

Geen account en geen sleutel nodig: het brein leest de gewone zoekpagina van YouTube en haalt daar de eerste
filmpjes uit (id + titel). Daarna opent het watch?v=<id> in je browser; YouTube speelt het dan zelf af.
Kwetsbaar punt: als YouTube zijn pagina ombouwt, vindt dit niets meer. Dan valt het terug op de zoekpagina.
"""
import json
import re
import urllib.parse
import urllib.request
import webbrowser

_VIDEO = re.compile(r'"videoRenderer":\{"videoId":"([\w-]{11})"')
_TITEL = re.compile(r'"title":\{"runs":\[\{"text":"((?:[^"\\]|\\.)*)"')

laatste = []        # [(id, titel), ...] van de laatste zoekopdracht


def zoek(opdracht, aantal=5):
    req = urllib.request.Request(
        "https://www.youtube.com/results?search_query=" + urllib.parse.quote_plus(opdracht),
        headers={"User-Agent": "Mozilla/5.0", "Accept-Language": "nl-NL,nl;q=0.9"})
    html = urllib.request.urlopen(req, timeout=8).read().decode("utf-8", "replace")
    uit = []
    for m in _VIDEO.finditer(html):
        vid = m.group(1)
        if vid in [u[0] for u in uit]:
            continue
        t = _TITEL.search(html, m.end(), m.end() + 3000)
        titel = json.loads('"' + t.group(1) + '"') if t else ""
        uit.append((vid, titel))
        if len(uit) >= aantal:
            break
    return uit


_wachter = None


def reclame_wachter(seconden=120):
    """Start (opnieuw) het kijken naar de knop 'Overslaan' (overslaan.ps1, Windows-tekstherkenning, klikt één keer)."""
    global _wachter
    import os
    import subprocess
    if _wachter and _wachter.poll() is None:
        _wachter.kill()
    ps = os.path.join(os.path.dirname(os.path.abspath(__file__)), "overslaan.ps1")
    _wachter = subprocess.Popen(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", ps, "-Seconden", str(seconden)],
                                creationflags=0x08000000)   # geen extra venster


def _open(url):
    """In het eigen SAM-venster (zelfde tabblad), anders de gewone browser."""
    import edge_bediening
    try:
        if edge_bediening.open_url(url):
            edge_bediening.start_reclame_wachter()
            return
    except Exception as e:
        print("  (eigen venster lukt niet:", e, ")")
    webbrowser.open(url)
    reclame_wachter(120)


def open_zoekpagina(opdracht):
    _open("https://www.youtube.com/results?search_query=" + urllib.parse.quote_plus(opdracht))


_vorige = {"opdracht": None, "tijd": 0.0}


def speel(opdracht=None, nummer=1):
    """Speelt filmpje 'nummer' (1 = eerste) van de zoekopdracht, of van de vorige zoekopdracht als opdracht None is.
    Opent een tijdelijke YouTube-afspeellijst (watch_videos) met dat filmpje en de rest erachter, zodat
    'volgende' (mediatoets) in hetzelfde tabblad naar het volgende nummer gaat. Geeft de titel terug, of None."""
    import time
    global laatste
    if opdracht:
        if opdracht.lower() == (_vorige["opdracht"] or "").lower() and time.time() - _vorige["tijd"] < 60:
            return None if not laatste else laatste[0][1]        # zelfde opdracht vlak na elkaar: niet nog eens openen
        _vorige.update(opdracht=opdracht, tijd=time.time())
        try:
            laatste = zoek(opdracht, 10)
        except Exception as e:
            print("  (YouTube zoeken mislukt:", e, ")")
            laatste = []
    if not laatste or nummer > len(laatste):
        if opdracht:
            open_zoekpagina(opdracht)
        return None
    ids = [v for v, _ in laatste[nummer - 1:]]
    _open("https://www.youtube.com/watch_videos?video_ids=" + ",".join(ids))
    return laatste[nummer - 1][1] or "het filmpje"


if __name__ == "__main__":
    for q in ("Ed Sheeran", "grappige honden"):
        print(q, zoek(q))
