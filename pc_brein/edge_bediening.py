"""SAM-brein: eigen Edge-venster dat het brein rechtstreeks kan bedienen (16-12).

Waarom: met losse toetsen opende elk filmpje een nieuw tabblad (twee nummers tegelijk), en 'volgende'
en 'Overslaan' hingen af van welk venster vooraan stond. Nu start het brein één eigen Edge-venster
(apart profiel in de map edge_profiel_sam, debugpoort alleen op 127.0.0.1) en stuurt het dat direct aan:
- hetzelfde tabblad naar een nieuw filmpje sturen,
- volgende / vorige / pauze via de YouTube-speler zelf,
- de knop 'Overslaan' bij reclame aanklikken zodra hij in de pagina staat (geen schermlezen nodig).
Alleen standaardbibliotheek (eigen mini-websocket)."""
import base64
import json
import os
import socket
import struct
import subprocess
import threading
import time
import urllib.request

POORT = 9333
MAP = os.path.dirname(os.path.abspath(__file__))
PROFIEL = os.path.join(MAP, "edge_profiel_sam")
EDGE = next((p for p in (r"C:\Program Files (x86)\Microsoft\Edge\Application\msedge.exe",
                         r"C:\Program Files\Microsoft\Edge\Application\msedge.exe") if os.path.exists(p)), None)


def _json(pad):
    with urllib.request.urlopen(f"http://127.0.0.1:{POORT}{pad}", timeout=2) as r:
        return json.loads(r.read())


def draait():
    try:
        _json("/json/version")
        return True
    except Exception:
        return False


def _tabblad():
    paginas = [t for t in _json("/json") if t.get("type") == "page"]
    yt = [t for t in paginas if "youtube.com" in t.get("url", "")]
    return (yt or paginas or [None])[0]


class _WS:
    """Heel kleine websocket-client, genoeg voor het debugprotocol."""
    def __init__(self, url):
        rest = url.split("://", 1)[1]
        host, pad = rest.split("/", 1)
        h, p = host.split(":")
        self.s = socket.create_connection((h, int(p)), timeout=5)
        sleutel = base64.b64encode(os.urandom(16)).decode()
        self.s.sendall((f"GET /{pad} HTTP/1.1\r\nHost: {host}\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                        f"Sec-WebSocket-Key: {sleutel}\r\nSec-WebSocket-Version: 13\r\n\r\n").encode())
        kop = b""
        while b"\r\n\r\n" not in kop:
            kop += self.s.recv(1024)
        if b" 101 " not in kop.split(b"\r\n")[0]:
            raise IOError("websocket geweigerd: " + kop.split(b"\r\n")[0].decode(errors="replace"))
        self.rest = kop.split(b"\r\n\r\n", 1)[1]

    def stuur(self, tekst):
        d = tekst.encode()
        m = os.urandom(4)
        n = len(d)
        kop = bytes([0x81]) + (bytes([0x80 | n]) if n < 126 else bytes([0x80 | 126]) + struct.pack(">H", n) if n < 65536
                               else bytes([0x80 | 127]) + struct.pack(">Q", n))
        self.s.sendall(kop + m + bytes(b ^ m[i % 4] for i, b in enumerate(d)))

    def _lees(self, n):
        while len(self.rest) < n:
            stuk = self.s.recv(65536)
            if not stuk:
                raise IOError("verbinding dicht")
            self.rest += stuk
        d, self.rest = self.rest[:n], self.rest[n:]
        return d

    def ontvang(self):
        b1, b2 = self._lees(2)
        n = b2 & 0x7F
        if n == 126:
            n = struct.unpack(">H", self._lees(2))[0]
        elif n == 127:
            n = struct.unpack(">Q", self._lees(8))[0]
        return self._lees(n).decode(errors="replace")

    def sluit(self):
        try:
            self.s.close()
        except Exception:
            pass


def _cdp(methode, params=None):
    t = _tabblad()
    if not t:
        return None
    ws = _WS(t["webSocketDebuggerUrl"])
    try:
        ws.stuur(json.dumps({"id": 1, "method": methode, "params": params or {}}))
        eind = time.time() + 5
        while time.time() < eind:
            a = json.loads(ws.ontvang())
            if a.get("id") == 1:
                return a.get("result")
    finally:
        ws.sluit()


def js(code):
    """Voert JavaScript uit in het YouTube-tabblad en geeft de waarde terug (of None)."""
    r = _cdp("Runtime.evaluate", {"expression": code, "returnByValue": True})
    return (r or {}).get("result", {}).get("value")


def open_url(url):
    """Opent url in het eigen SAM-venster: hetzelfde tabblad als het er al is, anders een nieuw venster."""
    if draait() and _tabblad():
        _cdp("Page.navigate", {"url": url})
        try:
            _json("/json/activate/" + _tabblad()["id"])
        except Exception:
            pass
        return True
    if not EDGE:
        return False
    subprocess.Popen([EDGE, f"--remote-debugging-port={POORT}", "--remote-debugging-address=127.0.0.1",
                      f"--user-data-dir={PROFIEL}", "--no-first-run", "--no-default-browser-check",
                      "--autoplay-policy=no-user-gesture-required", "--new-window", url])
    for _ in range(40):
        if draait():
            break
        time.sleep(.25)
    return True


SPELER = "document.getElementById('movie_player')"


def volgende():
    return js(f"(p=>p&&p.nextVideo?(p.nextVideo(),true):false)({SPELER})")


def vorige():
    return js(f"(p=>p&&p.previousVideo?(p.previousVideo(),true):false)({SPELER})")


def pauze():
    """Wisselt tussen pauze en spelen."""
    return js(f"(p=>{{if(!p||!p.getPlayerState)return false;p.getPlayerState()==1?p.pauseVideo():p.playVideo();return true}})({SPELER})")


# Waar staat de knop 'Overslaan'? (alleen als er reclame loopt en de knop echt zichtbaar is)
KNOP_OVERSLAAN = ("(()=>{const p=document.getElementById('movie_player');if(!p||!p.classList.contains('ad-showing'))return null;"
                  "const b=document.querySelector('.ytp-skip-ad-button, .ytp-ad-skip-button, .ytp-ad-skip-button-modern');"
                  "if(!b)return null;const r=b.getBoundingClientRect(),s=getComputedStyle(b);"
                  "if(r.width<5||s.display=='none'||s.visibility=='hidden'||+s.opacity<0.5)return null;"
                  "return [r.left+r.width/2,r.top+r.height/2]})()")


def sla_reclame_over():
    """Klikt de knop 'Overslaan' met een echte muisklik in de pagina (een nagebootste .click() negeert YouTube).
    True als er geklikt is."""
    plek = js(KNOP_OVERSLAAN)
    if not plek:
        return False
    x, y = plek
    for soort in ("mouseMoved", "mousePressed", "mouseReleased"):
        _cdp("Input.dispatchMouseEvent", {"type": soort, "x": x, "y": y, "button": "left", "clickCount": 1})
    return True


def _reclame_lus():
    while True:
        try:
            if draait() and sla_reclame_over():
                print("  (reclame overgeslagen)")
                time.sleep(3)
        except Exception:
            pass
        time.sleep(1)


_lus = None


def start_reclame_wachter():
    """Blijft op de achtergrond elke seconde kijken of er een knop 'Overslaan' is, zolang het brein draait."""
    global _lus
    if _lus is None:
        _lus = threading.Thread(target=_reclame_lus, daemon=True)
        _lus.start()
