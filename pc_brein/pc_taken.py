"""21-12: vaste pc-taken voor SAM (en Dani): mail, mappen, bestanden, Netflix, Disney+, ChatGPT, Claude.

Bewust GEEN schermbediening zoals Skydive: alleen openen en zoeken, nooit versturen, verwijderen of kopen.
- Sites openen in Marco's eigen standaardbrowser (daar is hij ingelogd).
- Waar een zoeklink bestaat (Netflix, ChatGPT, Claude) gaat de zoekterm mee in de link.
- Waar die niet bestaat (Outlook-mail, Disney+) typt hij de zoekterm in, maar ALLEEN als het juiste venster
  vooraan staat (titel gecontroleerd); anders gaat de zoekterm naar het klembord en zegt hij dat.
- Bestanden zoeken via Windows Verkenner (search-ms), alleen in de gebruikersmap.
"""
import ctypes
import os
import subprocess
import time
import urllib.parse

THUIS = os.path.expanduser("~")
MAIL_URL = "https://outlook.live.com/mail/0/"

VASTE_MAPPEN = {
    "downloads": os.path.join(THUIS, "Downloads"), "download": os.path.join(THUIS, "Downloads"),
    "documenten": os.path.join(THUIS, "Documents"), "documents": os.path.join(THUIS, "Documents"),
    "bureaublad": os.path.join(THUIS, "Desktop"), "desktop": os.path.join(THUIS, "Desktop"),
    "afbeeldingen": os.path.join(THUIS, "Pictures"), "foto's": os.path.join(THUIS, "Pictures"), "fotos": os.path.join(THUIS, "Pictures"),
    "muziek": os.path.join(THUIS, "Music"), "video's": os.path.join(THUIS, "Videos"), "videos": os.path.join(THUIS, "Videos"),
    "sam": os.path.join(THUIS, "Downloads", "SAM", "SAM_actueel"),
    "dani": os.path.join(THUIS, "Downloads", "Praatrobotje"), "praatrobotje": os.path.join(THUIS, "Downloads", "Praatrobotje"),
}


# ---------- toetsenbord (alleen na titelcontrole) ----------
user32 = ctypes.windll.user32


def venstertitel():
    h = user32.GetForegroundWindow()
    n = user32.GetWindowTextLengthW(h)
    b = ctypes.create_unicode_buffer(n + 1)
    user32.GetWindowTextW(h, b, n + 1)
    return b.value


def wacht_op_venster(woorden, sec=12):
    t0 = time.time()
    while time.time() - t0 < sec:
        t = venstertitel().lower()
        if any(w in t for w in woorden):
            return True
        time.sleep(.4)
    return False


class _KI(ctypes.Structure):
    _fields_ = [("wVk", ctypes.c_ushort), ("wScan", ctypes.c_ushort), ("dwFlags", ctypes.c_ulong),
                ("time", ctypes.c_ulong), ("dwExtraInfo", ctypes.c_size_t)]


class _IN(ctypes.Structure):
    class _U(ctypes.Union):
        _fields_ = [("ki", _KI), ("pad", ctypes.c_byte * 32)]
    _anonymous_ = ("u",)
    _fields_ = [("type", ctypes.c_ulong), ("u", _U)]


def _stuur(vk=0, scan=0, flags=0):
    i = _IN(type=1); i.ki = _KI(vk, scan, flags, 0, 0)
    user32.SendInput(1, ctypes.byref(i), ctypes.sizeof(i))


def toetsen(*vks):
    """Toetscombinatie, bv. toetsen(0x12, 0x51) = Alt+Q."""
    for v in vks:
        _stuur(v)
    for v in reversed(vks):
        _stuur(v, flags=2)


def typ(tekst):
    for ch in tekst:
        _stuur(scan=ord(ch), flags=4); _stuur(scan=ord(ch), flags=4 | 2)
        time.sleep(.01)


def naar_klembord(tekst):
    subprocess.run(["powershell", "-NoProfile", "-Command", "Set-Clipboard -Value $input"], input=tekst, text=True,
                   creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))


def open_link(url):
    os.startfile(url)


# ---------- de taken ----------
def mail_openen(_=""):
    open_link(MAIL_URL)
    return "mail geopend"


def mail_zoeken(zoek):
    if not zoek:
        return mail_openen()
    open_link(MAIL_URL)
    if wacht_op_venster(["outlook", "mail"]):
        time.sleep(2.5)                              # pagina laten laden
        if any(w in venstertitel().lower() for w in ("outlook", "mail")):
            toetsen(0x12, 0x51)                      # Alt+Q = zoekvak in Outlook op het web
            time.sleep(.4); typ(zoek); time.sleep(.2); toetsen(0x0D)
            return f"mail doorzocht op: {zoek}"
    naar_klembord(zoek)
    return f"mail geopend; de zoekterm '{zoek}' staat op het klembord (plakken met Ctrl+V in het zoekvak)"


def map_openen(naam):
    n = (naam or "").strip().lower()
    pad = VASTE_MAPPEN.get(n)
    if not pad and n:                                # zoek een map met die naam in de gebruikersmap (niet te diep)
        for wortel, mappen, _ in os.walk(THUIS):
            if wortel.count(os.sep) - THUIS.count(os.sep) >= 3:
                mappen[:] = []
                continue
            mappen[:] = [m for m in mappen if not m.startswith((".", "AppData"))]
            for m in mappen:
                if n in m.lower():
                    pad = os.path.join(wortel, m)
                    break
            if pad:
                break
    if not pad or not os.path.isdir(pad):
        return f"geen map gevonden die '{naam}' heet"
    os.startfile(pad)
    return f"map geopend: {os.path.basename(pad)}"


def bestand_zoeken(zoek):
    if not zoek:
        return "geen zoekterm"
    q = urllib.parse.quote(zoek)
    plek = urllib.parse.quote(THUIS)
    subprocess.Popen(["explorer.exe", f"search-ms:displayname=Zoeken naar {q}&crumb=System.Generic.String%3A{q}&crumb=location:{plek}"])
    return f"Verkenner zoekt naar: {zoek}"


def netflix(zoek=""):
    open_link("https://www.netflix.com/search?q=" + urllib.parse.quote(zoek) if zoek else "https://www.netflix.com/browse")
    return f"Netflix geopend{', zoekt naar ' + zoek if zoek else ''}"


def disney(zoek=""):
    if not zoek:
        open_link("https://www.disneyplus.com/home")
        return "Disney+ geopend"
    open_link("https://www.disneyplus.com/search")
    if wacht_op_venster(["disney"]):
        time.sleep(3.5)
        if "disney" in venstertitel().lower():
            typ(zoek)
            return f"Disney+ zoekt naar: {zoek}"
    naar_klembord(zoek)
    return f"Disney+ geopend; '{zoek}' staat op het klembord"


def chatgpt(vraag=""):
    open_link("https://chatgpt.com/?q=" + urllib.parse.quote(vraag) if vraag else "https://chatgpt.com/")
    return "ChatGPT geopend" + (", vraag gesteld" if vraag else "")


def claude(vraag=""):
    open_link("https://claude.ai/new?q=" + urllib.parse.quote(vraag) if vraag else "https://claude.ai/new")
    return "Claude geopend" + (", vraag staat klaar" if vraag else "")


TAKEN = {"mail_openen": mail_openen, "mail_zoeken": mail_zoeken, "map_openen": map_openen, "bestand_zoeken": bestand_zoeken,
         "netflix": netflix, "disney": disney, "chatgpt": chatgpt, "claude": claude}


def doe(taak, tekst=""):
    f = TAKEN.get(taak)
    if not f:
        return "onbekende taak"
    try:
        return f(tekst or "")
    except Exception as e:
        return f"mislukt: {e}"
