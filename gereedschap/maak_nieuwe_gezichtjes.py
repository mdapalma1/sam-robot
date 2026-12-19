# Voorstel nieuwe gezichtjes (19-12-2026): 4 nieuwe gezichtsstijlen met mondje + symboolschermen,
# voor SAM (128x64, 1 bit) en als ronde kleurvariant (360x360, Praatrobotje).
# Eigen tekeningen (algemene motieven: hart, laden, uitroepteken, brief ...), niets overgenomen.
# Gebruik: python maak_nieuwe_gezichtjes.py  -> voorstel_gezichtjes_SAM.png, voorstel_gezichtjes_rond.png, voorstel_rond.gif
import math, os
from PIL import Image, ImageDraw, ImageFont

HIER = os.path.dirname(os.path.abspath(__file__))
EXPS = ['rustig', 'blij', 'enthousiast', 'nieuwsgierig', 'verrast', 'geconcentreerd', 'sceptisch', 'verward', 'boos',
        'verdrietig', 'teleurgesteld', 'bezorgd', 'verlegen', 'liefdevol', 'knipoog', 'slaperig', 'slapend']
KLEUR = {'rustig': (90, 220, 255), 'blij': (90, 230, 255), 'enthousiast': (120, 255, 200), 'nieuwsgierig': (150, 210, 255),
         'verrast': (255, 230, 120), 'geconcentreerd': (140, 200, 255), 'sceptisch': (200, 200, 255), 'verward': (200, 160, 255),
         'boos': (255, 80, 70), 'verdrietig': (90, 140, 255), 'teleurgesteld': (130, 150, 220), 'bezorgd': (255, 200, 110),
         'verlegen': (255, 150, 190), 'liefdevol': (255, 90, 150), 'knipoog': (110, 240, 230), 'slaperig': (150, 160, 230),
         'slapend': (110, 120, 200)}


class Doek:
    """Tekenen in SAM-coordinaten (128x64); schaal/verschuiving/kleur bepalen of het SAM of rond wordt."""
    def __init__(s, w, h, schaal, ox, oy, kleur=255, mode='L'):
        s.im = Image.new(mode, (w, h), 0); s.d = ImageDraw.Draw(s.im)
        s.k, s.ox, s.oy, s.kl = schaal, ox, oy, kleur
        s.zwart = 0 if mode == 'L' else (0, 0, 0)
    def P(s, x, y): return (s.ox + x * s.k, s.oy + y * s.k)
    def c(s, k): return s.zwart if k == 0 else (s.kl if k is None else k)
    def ellips(s, cx, cy, rx, ry, k=None):
        s.d.ellipse([*s.P(cx - rx, cy - ry), *s.P(cx + rx, cy + ry)], fill=s.c(k))
    def ring(s, cx, cy, rx, ry, dikte, k=None):
        s.d.ellipse([*s.P(cx - rx, cy - ry), *s.P(cx + rx, cy + ry)], outline=s.c(k), width=max(1, int(dikte * s.k)))
    def rechthoek(s, x0, y0, x1, y1, r=0, k=None):
        s.d.rounded_rectangle([*s.P(x0, y0), *s.P(x1, y1)], radius=r * s.k, fill=s.c(k))
    def veelhoek(s, pts, k=None): s.d.polygon([s.P(x, y) for x, y in pts], fill=s.c(k))
    def lijn(s, pts, dikte=2, k=None): s.d.line([s.P(x, y) for x, y in pts], fill=s.c(k), width=max(1, int(dikte * s.k)), joint='curve')
    def boog(s, cx, cy, w, h, omhoog=True, dikte=2, k=None):
        n = 16
        pts = [(cx - w / 2 + w * i / n, cy + (-1 if omhoog else 1) * h * math.sin(math.pi * i / n)) for i in range(n + 1)]
        s.lijn(pts, dikte, k)
    def hart(s, cx, cy, r, k=None):
        s.ellips(cx - r * .5, cy - r * .25, r * .55, r * .55, k); s.ellips(cx + r * .5, cy - r * .25, r * .55, r * .55, k)
        s.veelhoek([(cx - r * 1.02, cy - r * .1), (cx + r * 1.02, cy - r * .1), (cx, cy + r * 1.0)], k)
    def tekst(s, x, y, t, grootte, k=None):
        try:
            f = ImageFont.truetype('arialbd.ttf', int(grootte * s.k))
        except OSError:
            f = ImageFont.load_default()
        s.d.text(s.P(x, y), t, fill=s.c(k), font=f, anchor='mm')


# ---------------------------------------------------------------- mondjes (gedeeld)
def mond(t, e, cx=64, cy=48, schaal=1.0):
    w = 14 * schaal
    if e in ('rustig', 'knipoog'): t.boog(cx, cy - 2, w, 4 * schaal, omhoog=False)
    elif e in ('blij', 'enthousiast'):
        hh = (8 if e == 'blij' else 11) * schaal; ww = w * (1.2 if e == 'blij' else 1.5)
        t.veelhoek([(cx - ww / 2, cy - 4)] + [(cx - ww / 2 + ww * i / 14, cy - 4 + hh * math.sin(math.pi * i / 14)) for i in range(15)])
        if e == 'enthousiast': t.ellips(cx, cy + hh * .45 - 2, ww * .22, hh * .22, 0)
    elif e in ('nieuwsgierig', 'slaperig'): t.ring(cx, cy, 2.8 * schaal, 2.8 * schaal, 1.6)
    elif e == 'verrast': t.ring(cx, cy, 4.5 * schaal, 5.5 * schaal, 2)
    elif e == 'geconcentreerd': t.lijn([(cx - 5, cy), (cx + 5, cy)], 2)
    elif e == 'sceptisch': t.lijn([(cx - 6, cy + 1.5), (cx + 7, cy - 2)], 2)
    elif e in ('verward', 'bezorgd'): t.lijn([(cx - w / 2 + w * i / 16, cy + 1.8 * math.sin(i * math.pi / 4)) for i in range(17)], 1.6)
    elif e == 'boos':
        t.lijn([(cx - 8, cy + 2), (cx - 4, cy - 1), (cx, cy + 2), (cx + 4, cy - 1), (cx + 8, cy + 2)], 2)
    elif e in ('verdrietig', 'teleurgesteld'): t.boog(cx, cy + 3, w * (1 if e == 'verdrietig' else .7), 4 if e == 'verdrietig' else 2.5, omhoog=True)
    elif e == 'verlegen': t.boog(cx, cy - 1, 7, 2.5, omhoog=False)
    elif e == 'liefdevol':
        t.boog(cx - 3.5, cy - 1, 7, 3, omhoog=False, dikte=1.8); t.boog(cx + 3.5, cy - 1, 7, 3, omhoog=False, dikte=1.8)
    elif e == 'slapend': t.ellips(cx, cy, 1.6, 1.6)


def blosjes(t, y=44, af=40, k=None):
    for x in (64 - af, 64 + af):
        for d in (-4, 0, 4): t.lijn([(x + d - 1.5, y + 1.5), (x + d + 1.5, y - 1.5)], 1.2, k)


def zweet(t, x=100, y=14, r=3):
    t.ellips(x, y + r * .4, r * .8, r * .9); t.veelhoek([(x - r * .7, y + r * .2), (x + r * .7, y + r * .2), (x, y - r * 1.3)])


def zzz(t, x=104, y=10, n=3):
    for i in range(n): t.tekst(x + i * 7, y + 6 - i * 6, 'z', 7 + i * 2)


# ---------------------------------------------------------------- generiek gezicht met oogvorm per stijl
def oogleden(t, cx, cy, rx, ry, e, kant):
    """Zwart wegsnijden voor de stemming. kant = -1 links oog, +1 rechts oog."""
    top = cy - ry - 2
    if e == 'boos':
        t.veelhoek([(cx - rx - 3, top), (cx + rx + 3, top), (cx + rx + 3, cy - ry * (0.0 if kant < 0 else 0.9) + (ry * .9 if kant < 0 else 0)),
                    (cx - rx - 3, cy - ry * (0.9 if kant < 0 else 0.0) + (0 if kant < 0 else ry * .9))], 0)
    elif e in ('verdrietig', 'bezorgd'):
        hoog = ry * (.7 if e == 'verdrietig' else .5)
        a, b = (cy - ry + hoog, cy - ry - 2) if kant < 0 else (cy - ry - 2, cy - ry + hoog)
        t.veelhoek([(cx - rx - 3, top), (cx + rx + 3, top), (cx + rx + 3, b), (cx - rx - 3, a)], 0)
    elif e in ('geconcentreerd', 'teleurgesteld', 'slaperig'):
        f = {'geconcentreerd': .45, 'teleurgesteld': .6, 'slaperig': .9}[e]
        t.rechthoek(cx - rx - 3, top, cx + rx + 3, cy - ry + 2 * ry * f, 0, 0)
    elif e == 'sceptisch' and kant > 0:
        t.rechthoek(cx - rx - 3, top, cx + rx + 3, cy - ry * .1, 0, 0)


def gezicht(t, stijl, e, kijk=(0, 0)):
    L, R, Y = 64 - 26, 64 + 26, 26
    dx, dy = kijk
    blij_boog = e in ('blij', 'verlegen')
    for i, cx in enumerate((L, R)):
        kant = -1 if i == 0 else 1
        x, y = cx + dx, Y + dy
        if blij_boog or (e == 'knipoog' and kant > 0):
            t.boog(x, y + 4, 22 if stijl != 'bril' else 14, 8, omhoog=True, dikte=3.4)
            continue
        if e == 'slapend':
            t.boog(x, y + 2, 22 if stijl != 'bril' else 14, 6, omhoog=False, dikte=2.8); continue
        if e == 'liefdevol':
            t.hart(x, y, 13 if stijl != 'bril' else 8); continue
        if e == 'verward' and kant > 0:
            t.lijn([(x + (.5 + a * .7) * math.cos(a), y + (.5 + a * .7) * math.sin(a)) for a in [k * .25 for k in range(52)]], 1.6); continue
        groot = 1.25 if (e == 'verrast' or (e == 'nieuwsgierig' and kant > 0) or e == 'enthousiast') else 1.0
        if stijl == 'scherm':                  # chatbot-scherm: staande ovale ogen
            rx, ry = 9 * groot, 14 * groot
            t.ellips(x, y, rx, ry)
            if e == 'enthousiast': t.ellips(x + 2, y - 4, 2.2, 2.2, 0)
        elif stijl == 'glimmer':               # grote ronde ogen met twee glansplekjes
            rx = ry = 14.5 * groot
            t.ellips(x, y, rx, ry); t.ellips(x - 5, y - 5, 4.4, 4.4, 0); t.ellips(x + 5.5, y + 5, 2, 2, 0)
        elif stijl == 'pixelbot':              # blokjes van 4x4
            b = 5 * groot; rx, ry = 1.5 * b, 2 * b
            for gx in range(-1, 2):
                for gy in range(-2, 2):
                    t.rechthoek(x - b / 2 + gx * b, y + gy * b, x + b / 2 + gx * b - .8, y + (gy + 1) * b - .8)
        else:                                  # bril: kleine pupil achter een ronde bril
            rx, ry = 5 * groot, 5 * groot
            t.ellips(x + dx * .3, y, rx, ry)
        oogleden(t, x, y, rx, ry, e, kant)
        if e == 'verdrietig' and kant < 0: zweet(t, x - 6, y + 14, 2.4)
    if stijl == 'bril':                        # het montuur valt niet weg onder de oogleden
        for cx in (L, R): t.ring(cx, Y, 15, 14, 2.2)
        t.lijn([(L + 15, Y - 2), (R - 15, Y - 2)], 2)
        t.lijn([(L - 15, Y - 3), (L - 22, Y - 6)], 2); t.lijn([(R + 15, Y - 3), (R + 22, Y - 6)], 2)
    if e == 'boos' and stijl != 'bril':
        t.lijn([(L - 9, Y - 16), (L + 9, Y - 10)], 2.4); t.lijn([(R + 9, Y - 16), (R - 9, Y - 10)], 2.4)
    if e == 'bezorgd': zweet(t, 104, 10, 3)
    if e in ('verlegen', 'liefdevol', 'blij'): blosjes(t, 44, 42)
    if e == 'slapend': zzz(t)
    mond(t, e, 64, 49)


STIJLEN = [('scherm', 'Scherm'), ('glimmer', 'Glimmer'), ('pixelbot', 'Pixelbot'), ('bril', 'Bril')]


# ---------------------------------------------------------------- symboolschermen (met animatie: f = 0..7)
def symbool(t, naam, f=0):
    cx, cy = 64, 32
    if naam == 'hart':
        r = 17 + (2.5 if f % 4 in (1, 2) else 0); t.hart(cx, cy - 2, r)
    elif naam == 'laden':
        for i in range(10):
            a = 2 * math.pi * i / 10 - math.pi / 2; helder = (i - f * 10 / 8) % 10
            t.ellips(cx + 20 * math.cos(a), cy + 20 * math.sin(a), 1.2 + helder * .28, 1.2 + helder * .28)
    elif naam == 'uitroep':
        t.rechthoek(cx - 4, 8, cx + 4, 40, 3); t.ellips(cx, 50, 4.5, 4.5)
    elif naam == 'let_op':
        t.veelhoek([(cx, 6), (cx + 26, 56), (cx - 26, 56)]); t.rechthoek(cx - 2.5, 22, cx + 2.5, 42, 2, 0); t.ellips(cx, 49, 3, 3, 0)
    elif naam == 'bericht':
        t.rechthoek(cx - 26, 14, cx + 26, 50, 4); t.rechthoek(cx - 23, 17, cx + 23, 47, 3, 0)
        t.lijn([(cx - 23, 18), (cx, 36), (cx + 23, 18)], 2.4)
    elif naam == 'batterij':
        t.rechthoek(cx - 26, 18, cx + 22, 46, 4); t.rechthoek(cx - 23, 21, cx + 19, 43, 2, 0); t.rechthoek(cx + 23, 26, cx + 28, 38, 2)
        n = f % 5
        for i in range(n): t.rechthoek(cx - 20 + i * 8, 24, cx - 14 + i * 8, 40, 1)
    elif naam == 'praten':                     # geluidsgolf, bewegt mee met de stem
        for i in range(15):
            h = 4 + 20 * abs(math.sin(i * .9 + f * .8)) * (1 - abs(i - 7) / 9)
            t.rechthoek(cx - 42 + i * 6, cy - h, cx - 38 + i * 6, cy + h, 2)
    elif naam == 'luisteren':
        for i in range(3):
            r = 8 + ((i * 10 + f * 3) % 30)
            t.ring(cx, cy, r, r, 2)
        t.ellips(cx, cy, 5, 5)
    elif naam == 'denken':
        for i in range(3): t.ellips(cx - 14 + i * 14, cy, 4 + (2 if f % 3 == i else 0), 4 + (2 if f % 3 == i else 0))
    elif naam == 'vraag':
        t.tekst(cx, cy + 2, '?', 46)
    elif naam == 'muziek':
        o = 3 if f % 2 else 0
        for x, y in ((cx - 14, cy + 12 - o), (cx + 10, cy + 8 + o)): t.ellips(x, y, 6, 4.5)
        t.lijn([(cx - 8.5, cy + 12 - o), (cx - 8.5, 10 - o)], 2.6); t.lijn([(cx + 15.5, cy + 8 + o), (cx + 15.5, 6 + o)], 2.6)
        t.veelhoek([(cx - 9.5, 9 - o), (cx + 16.5, 5 + o), (cx + 16.5, 11 + o), (cx - 9.5, 15 - o)])
    elif naam == 'idee':
        t.ellips(cx, cy - 6, 14, 14); t.rechthoek(cx - 7, cy + 6, cx + 7, cy + 16, 2); t.lijn([(cx - 6, cy + 19), (cx + 6, cy + 19)], 2)
        if f % 2:
            for a in range(0, 360, 45):
                r = math.radians(a); t.lijn([(cx + 18 * math.cos(r), cy - 6 + 18 * math.sin(r)), (cx + 23 * math.cos(r), cy - 6 + 23 * math.sin(r))], 2)
    elif naam == 'wifi':
        for i, r in enumerate((26, 18, 10)):
            if i <= f % 4: t.boog(cx, 40 - 0, 2 * r, r * .75, omhoog=True, dikte=3)
        t.ellips(cx, 46, 3.5, 3.5)
    elif naam == 'zon':
        t.ellips(cx, cy, 11, 11)
        for a in range(0, 360, 45):
            r = math.radians(a + f * 6); t.lijn([(cx + 15 * math.cos(r), cy + 15 * math.sin(r)), (cx + 22 * math.cos(r), cy + 22 * math.sin(r))], 3)
    elif naam == 'regen':
        t.ellips(cx - 10, cy - 6, 11, 9); t.ellips(cx + 6, cy - 9, 13, 11); t.ellips(cx + 18, cy - 3, 9, 7); t.rechthoek(cx - 20, cy - 4, cx + 26, cy + 4, 4)
        for i in range(4):
            x = cx - 14 + i * 11; y = cy + 10 + ((f * 3 + i * 4) % 12)
            t.lijn([(x, y), (x - 2, y + 5)], 2)
    elif naam == 'klok':
        t.ring(cx, cy, 24, 24, 3); a = math.radians(f * 45 - 90)
        t.lijn([(cx, cy), (cx + 16 * math.cos(a), cy + 16 * math.sin(a))], 2.6); t.lijn([(cx, cy), (cx, cy - 11)], 3.2); t.ellips(cx, cy, 2.5, 2.5)
    elif naam == 'duizelig':
        for i in range(5):
            a = 2 * math.pi * i / 5 + f * .4
            x, y = cx + 26 * math.cos(a), cy - 4 + 9 * math.sin(a)
            t.veelhoek([(x + 4 * math.cos(math.radians(90 + k * 36)) * (1 if k % 2 == 0 else .45),
                         y - 4 * math.sin(math.radians(90 + k * 36)) * (1 if k % 2 == 0 else .45)) for k in range(10)])
        for x in (cx - 18, cx + 18):
            t.lijn([(x - 5, cy + 4), (x + 5, cy + 14)], 2.6); t.lijn([(x + 5, cy + 4), (x - 5, cy + 14)], 2.6)
    elif naam == 'zonnebril':
        for x in (cx - 18, cx + 18): t.rechthoek(x - 15, cy - 10, x + 15, cy + 8, 6)
        t.lijn([(cx - 4, cy - 6), (cx + 4, cy - 6)], 3); t.lijn([(cx - 33, cy - 7), (cx - 40, cy - 10)], 2.5); t.lijn([(cx + 33, cy - 7), (cx + 40, cy - 10)], 2.5)
        for x in (cx - 24, cx + 12): t.lijn([(x, cy - 5), (x + 5, cy - 8)], 1.4, 0)
        t.boog(cx, cy + 16, 14, 4, omhoog=False)
    elif naam == 'flits':
        t.veelhoek([(cx + 4, 4), (cx - 14, 36), (cx - 1, 36), (cx - 6, 60), (cx + 15, 26), (cx + 2, 26), (cx + 10, 4)])
    elif naam == 'duim':
        t.rechthoek(cx - 22, cy - 4, cx - 12, cy + 20, 2); t.rechthoek(cx - 9, cy - 4, cx + 18, cy + 20, 5)
        t.veelhoek([(cx - 9, cy - 2), (cx - 2, cy - 22), (cx + 5, cy - 20), (cx + 3, cy - 4)])
    elif naam == 'downloaden':
        y = 6 + (f % 4) * 2
        t.rechthoek(cx - 3, y, cx + 3, y + 22, 1); t.veelhoek([(cx - 11, y + 18), (cx + 11, y + 18), (cx, y + 30)]); t.rechthoek(cx - 18, 52, cx + 18, 56, 2)


SYMBOLEN = ['hart', 'laden', 'praten', 'luisteren', 'denken', 'vraag', 'uitroep', 'let_op', 'bericht', 'batterij', 'muziek',
            'idee', 'wifi', 'zon', 'regen', 'klok', 'duizelig', 'zonnebril', 'flits', 'duim', 'downloaden']
SYM_KLEUR = {'hart': (255, 80, 120), 'laden': (90, 230, 120), 'praten': (90, 230, 120), 'luisteren': (90, 220, 255), 'denken': (180, 160, 255),
             'vraag': (255, 210, 90), 'uitroep': (120, 255, 120), 'let_op': (255, 80, 70), 'bericht': (90, 220, 255), 'batterij': (255, 90, 80),
             'muziek': (255, 140, 220), 'idee': (255, 230, 100), 'wifi': (90, 220, 255), 'zon': (255, 210, 60), 'regen': (120, 170, 255),
             'klok': (200, 220, 255), 'duizelig': (255, 230, 100), 'zonnebril': (255, 180, 60), 'flits': (255, 230, 60), 'duim': (120, 230, 150),
             'downloaden': (90, 220, 255)}


# ---------------------------------------------------------------- tekenen naar SAM (1 bit) en rond (kleur)
def sam_beeld(teken):
    t = Doek(128 * 4, 64 * 4, 4, 0, 0)
    teken(t)
    klein = t.im.resize((128, 64), Image.BOX).point(lambda v: 255 if v > 110 else 0)
    return klein


def rond_beeld(teken, kleur, rand=None):
    N = 360; S = 2  # tekenen op 2x
    Z = 2.6
    t = Doek(N * S, N * S, Z * S, (N - 128 * Z) / 2 * S, (N - 64 * Z) / 2 * S + 6 * S, kleur, 'RGB')
    t.d.ellipse([0, 0, N * S - 1, N * S - 1], fill=(14, 18, 26))
    zw = t.zwart; t.zwart = (14, 18, 26)
    if rand: rand(t, N * S)
    teken(t)
    t.zwart = zw
    im = t.im.resize((N, N), Image.LANCZOS)
    masker = Image.new('L', (N, N), 0); ImageDraw.Draw(masker).ellipse([0, 0, N - 1, N - 1], fill=255)
    uit = Image.new('RGB', (N, N), (40, 40, 40)); uit.paste(im, (0, 0), masker)
    return uit


def rand_ring(kleur, deel=1.0, f=0):
    """Ronde extra: lichtring langs de rand (laden / volume / luisteren)."""
    def r(t, n):
        m = n * .035
        t.d.arc([m, m, n - m, n - m], -90 + f * 20, -90 + f * 20 + 360 * deel, fill=kleur, width=int(n * .02))
    return r


def zet_op_blad(beelden, kolommen, labels, cel, titel, schaal=1, rij_labels=None):
    w, h = cel
    links = 110 if rij_labels else 10
    rijen = math.ceil(len(beelden) / kolommen)
    blad = Image.new('RGB', (links + kolommen * (w * schaal + 10), 50 + rijen * (h * schaal + 28)), (30, 30, 34))
    d = ImageDraw.Draw(blad)
    try:
        f = ImageFont.truetype('arial.ttf', 14); fb = ImageFont.truetype('arialbd.ttf', 20)
    except OSError:
        f = fb = ImageFont.load_default()
    d.text((10, 12), titel, fill=(232, 182, 76), font=fb)
    for i, b in enumerate(beelden):
        r, k = divmod(i, kolommen)
        x, y = links + k * (w * schaal + 10), 50 + r * (h * schaal + 28)
        if b.mode != 'RGB':
            kl = Image.new('RGB', b.size, (8, 10, 14)); kl.paste((200, 230, 255), (0, 0), b); b = kl
        blad.paste(b.resize((w * schaal, h * schaal), Image.NEAREST), (x, y))
        d.text((x, y + h * schaal + 4), labels[i], fill=(200, 200, 200), font=f)
        if rij_labels and k == 0:
            d.text((10, y + h * schaal // 2 - 8), rij_labels[r], fill=(232, 182, 76), font=fb)
    return blad


if __name__ == '__main__':
    # 1. SAM: 4 nieuwe stijlen x 17 uitdrukkingen
    beelden, labels = [], []
    for s, naam in STIJLEN:
        for e in EXPS:
            beelden.append(sam_beeld(lambda t, s=s, e=e: gezicht(t, s, e))); labels.append(e)
    blad = zet_op_blad(beelden, 17, labels, (128, 64), 'SAM (128x64): 4 nieuwe gezichtsstijlen met mondje', 2, [n for _, n in STIJLEN])
    # 2. SAM: symboolschermen
    sb = [sam_beeld(lambda t, n=n: symbool(t, n, 2)) for n in SYMBOLEN]
    blad2 = zet_op_blad(sb, 7, SYMBOLEN, (128, 64), 'SAM (128x64): symboolschermen (de meeste bewegen)', 2)
    tot = Image.new('RGB', (max(blad.width, blad2.width), blad.height + blad2.height), (30, 30, 34))
    tot.paste(blad, (0, 0)); tot.paste(blad2, (0, blad.height))
    tot.save(os.path.join(HIER, 'voorstel_gezichtjes_SAM.png'))

    # 3. Rond: elke stijl met een paar uitdrukkingen in kleur + symbolen met ring
    keus = ['rustig', 'blij', 'verrast', 'boos', 'verdrietig', 'liefdevol', 'knipoog', 'slapend']
    rb, rl = [], []
    for s, naam in STIJLEN:
        for e in keus:
            rb.append(rond_beeld(lambda t, s=s, e=e: gezicht(t, s, e), KLEUR[e])); rl.append(f'{naam}: {e}')
    blad3 = zet_op_blad(rb, 8, rl, (360, 360), 'Rond (360x360, Praatrobotje): de nieuwe stijlen in kleur', 1)
    rs = []
    for n in SYMBOLEN:
        rand = None
        if n == 'laden': rand = rand_ring(SYM_KLEUR[n], .3, 2)
        elif n == 'praten': rand = rand_ring(SYM_KLEUR[n], .65, 0)
        elif n == 'luisteren': rand = rand_ring(SYM_KLEUR[n], 1.0, 0)
        rs.append(rond_beeld(lambda t, n=n: symbool(t, n, 2), SYM_KLEUR[n], rand))
    blad4 = zet_op_blad(rs, 7, SYMBOLEN, (360, 360), 'Rond: symboolschermen (laden, praten en luisteren met lichtring langs de rand)', 1)
    tot = Image.new('RGB', (max(blad3.width, blad4.width), blad3.height + blad4.height), (30, 30, 34))
    tot.paste(blad3, (0, 0)); tot.paste(blad4, (0, blad3.height))
    tot = tot.resize((tot.width // 2, tot.height // 2), Image.LANCZOS)
    tot.save(os.path.join(HIER, 'voorstel_gezichtjes_rond.png'))

    # 4. bewegend voorbeeld (rond + SAM naast elkaar): praten, laden, hart, regen
    frames = []
    for n in ('praten', 'laden', 'hart', 'regen', 'luisteren', 'denken'):
        for f in range(8):
            rand = rand_ring(SYM_KLEUR[n], .3, f) if n == 'laden' else (rand_ring(SYM_KLEUR[n], .3 + .5 * abs(math.sin(f)), 0) if n == 'praten' else None)
            r = rond_beeld(lambda t, n=n, f=f: symbool(t, n, f), SYM_KLEUR[n], rand).resize((240, 240), Image.LANCZOS)
            s = sam_beeld(lambda t, n=n, f=f: symbool(t, n, f))
            kl = Image.new('RGB', s.size, (8, 10, 14)); kl.paste((200, 230, 255), (0, 0), s)
            fr = Image.new('RGB', (540, 260), (30, 30, 34)); fr.paste(r, (10, 10)); fr.paste(kl.resize((256, 128), Image.NEAREST), (270, 66))
            frames.append(fr)
    frames[0].save(os.path.join(HIER, 'voorstel_bewegend.gif'), save_all=True, append_images=frames[1:], duration=160, loop=0)
    print('klaar')
