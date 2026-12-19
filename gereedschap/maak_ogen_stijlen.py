# Maakt ogen_stijlen.h voor SAM: de 7 vaste stijlen uit SAM Studio + eigen anime-stijlen.
# Gebruik: python maak_ogen_stijlen.py  (schrijft ../SAM_firmware_v1_1/ogen_stijlen.h en ogen_stijlen_overzicht.png)
# Studio-beelden: studio_ogen_frames.json (door eyes.js zelf getekend). Boos en verdrietig staan daar verwisseld: hier rechtgezet.
import json, base64, math, os, sys
from PIL import Image, ImageDraw

HIER = os.path.dirname(os.path.abspath(__file__))
UIT_H = os.path.join(HIER, '..', 'SAM_firmware_v2', 'ogen_stijlen.h')   # 19-12: v2 (v1_1 is oud)
UIT_SYM = os.path.join(HIER, '..', 'SAM_firmware_v2', 'symbolen.h')
UIT_PNG = os.path.join(HIER, 'ogen_stijlen_overzicht.png')
K = 4                      # tekenen op 4x, daarna verkleinen
W, H = 128, 64

d = json.load(open(os.path.join(HIER, 'studio_ogen_frames.json')))
EXPS = d['exps']           # 17 uitdrukkingen, vaste volgorde
NAMEN = {'round': 'Rond', 'pill': 'Capsule', 'pixel': 'Pixel', 'ring': 'Ringen', 'arc': 'Bogen', 'cat': 'Kat', 'visor': 'Vizier'}

def studio(stijl):
    fr = [base64.b64decode(b) for b in d['data'][stijl]]
    ib, iv = EXPS.index('boos'), EXPS.index('verdrietig')
    fr[ib], fr[iv] = fr[iv], fr[ib]
    return fr

# ---------------------------------------------------------------- tekenhulp (coordinaten in 128x64-pixels)
class T:
    def __init__(s):
        s.im = Image.new('L', (W * K, H * K), 0); s.d = ImageDraw.Draw(s.im)
    def P(s, x, y): return (x * K, y * K)
    def ellips(s, cx, cy, rx, ry, kleur=255):
        s.d.ellipse([(cx - rx) * K, (cy - ry) * K, (cx + rx) * K, (cy + ry) * K], fill=kleur)
    def ring(s, cx, cy, rx, ry, dikte, kleur=255):
        s.d.ellipse([(cx - rx) * K, (cy - ry) * K, (cx + rx) * K, (cy + ry) * K], outline=kleur, width=int(dikte * K))
    def veelhoek(s, pts, kleur=255): s.d.polygon([s.P(x, y) for x, y in pts], fill=kleur)
    def lijn(s, pts, dikte=2, kleur=255):
        s.d.line([s.P(x, y) for x, y in pts], fill=kleur, width=int(dikte * K), joint='curve')
        for x, y in (pts[0], pts[-1]): s.ellips(x, y, dikte / 2, dikte / 2, kleur)
    def boog(s, cx, cy, w, h, omhoog=True, dikte=3, kleur=255):
        pts = [(cx - w / 2 + w * t / 20, cy - (h if omhoog else -h) * math.sin(math.pi * t / 20)) for t in range(21)]
        s.lijn(pts, dikte, kleur)
    def ster(s, cx, cy, r, kleur=255):
        pts = []
        for i in range(8):
            a = math.pi / 4 * i - math.pi / 2; rr = r if i % 2 == 0 else r * 0.32
            pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
        s.veelhoek(pts, kleur)
    def hart(s, cx, cy, r, kleur=255):
        s.ellips(cx - r * .5, cy - r * .25, r * .55, r * .55, kleur); s.ellips(cx + r * .5, cy - r * .25, r * .55, r * .55, kleur)
        s.veelhoek([(cx - r * 1.02, cy - .05 * r), (cx + r * 1.02, cy - .05 * r), (cx, cy + r * 1.05)], kleur)
    def bytes(s, zoom=1.0):
        im = s.im
        if zoom != 1.0:   # inzoomen rond het midden (voor de kleine kaomoji-snoetjes)
            bw, bh = W * K / zoom, H * K / zoom
            im = im.crop((int(W * K / 2 - bw / 2), int(H * K / 2 - bh / 2), int(W * K / 2 + bw / 2), int(H * K / 2 + bh / 2)))
        k = im.resize((W, H), Image.BOX)
        px = k.load(); b = bytearray(1024)
        for y in range(H):
            for x in range(W):
                if px[x, y] > 110: b[(y >> 3) * W + x] |= 1 << (y & 7)
        return bytes(b)

def lid(t, cx, cy, w, h, deel, schuin, binnen, rand=True):
    """Zwart ooglid van boven tot de lijn op 'deel' van de hoogte; schuin > 0 = binnenhoek lager (boos).
    Met rand: een lichte ooglidlijn langs de snede, zodat de vorm leesbaar blijft."""
    y0 = cy - h / 2 + h * deel
    yl = lambda x: y0 + schuin * binnen * (x - cx)          # binnen = richting midden
    t.veelhoek([(cx - w, cy - h * 1.5), (cx + w, cy - h * 1.5), (cx + w, yl(cx + w)), (cx - w, yl(cx - w))], 0)
    if rand:
        pts = []
        for k in range(41):
            x = cx - w / 2 + w * k / 40; y = yl(x)
            if ((x - cx) / (w / 2)) ** 2 + ((y - cy) / (h / 2)) ** 2 <= 1.0: pts.append((x, y))
        if len(pts) > 1: t.lijn(pts, 2.2)

def wenkbrauw(t, cx, top, w, binnen, schuin, dikte=2):
    # schuin > 0: binnenkant omlaag (boos), < 0: binnenkant omhoog (verdrietig)
    xi, xo = cx + binnen * w * .45, cx - binnen * w * .45
    t.lijn([(xo, top - schuin * 3), (xi, top + schuin * 3)], dikte)

# ---------------------------------------------------------------- anime-stijlen
def anime_oog(t, cx, cy, binnen, e, soort, i):
    """soort: 'anime' (hoog ovaal, wimper), 'kawaii' (zwarte glansogen, blosjes), 'sterren' (sterren-glans)."""
    w, h = (30, 42) if soort == 'anime' else (32, 34)
    if soort == 'sterren': w, h = 32, 38
    kijkY = 0
    if e == 'nieuwsgierig': f = 1.12 if i == 1 else .92; w *= f; h *= f
    if e == 'verrast': h *= 1.06
    if e in ('verlegen', 'teleurgesteld'): kijkY = 5
    top = cy - h / 2
    # gesloten vormen
    if e == 'slapend':
        t.boog(cx, cy + 4, w * .8, 5, omhoog=False, dikte=3); return
    if e == 'blij' or (e == 'knipoog' and i == 1):
        t.boog(cx, cy + 4, w * .8, 9, omhoog=True, dikte=4); return
    if e == 'liefdevol':
        t.hart(cx, cy, w * .5); return
    if e == 'teleurgesteld' and False: pass
    # open oog
    if soort == 'kawaii':
        t.ellips(cx, cy, w / 2, h / 2)              # licht
        t.ellips(cx, cy + kijkY * .3, w / 2 - 3, h / 2 - 3, 0)  # zwarte glansbol met lichte rand
    else:
        t.ellips(cx, cy, w / 2, h / 2)
        pr = .62 if e != 'verrast' else .36
        if e in ('geconcentreerd', 'sceptisch', 'slaperig', 'teleurgesteld'): pr = .45
        if e == 'bezorgd': pr = .5
        t.ellips(cx + binnen * 1.5, cy + 3 + kijkY, w / 2 * pr + 1, h / 2 * pr + 3, 0)   # pupil
    # glans
    px, py = cx - binnen * 0 - w * .18, cy - h * .2 + kijkY
    if e == 'enthousiast' or soort == 'sterren':
        t.ster(cx - w * .12, cy - h * .1 + kijkY, 7 if e == 'enthousiast' else 6)
        t.ellips(cx + w * .17, cy + h * .2 + kijkY, 2, 2)
    elif e == 'verward':
        pts = [(cx + (1 + a * .9) * math.cos(a) , cy + 2 + (1 + a * .9) * math.sin(a)) for a in [x * .25 for x in range(40)]]
        t.lijn(pts, 1.6)
    else:
        t.ellips(px, py, 4.5 if soort != 'kawaii' else 5.5, 4.5 if soort != 'kawaii' else 5.5)
        t.ellips(cx + w * .16, cy + h * .18 + kijkY, 2.2, 2.2)
    # oogleden
    if e == 'geconcentreerd': lid(t, cx, cy, w, h, .3, .08, binnen)
    if e == 'sceptisch' and i == 0: lid(t, cx, cy, w, h, .45, 0, binnen)
    if e == 'boos': lid(t, cx, cy, w, h, .3, .35, binnen)
    if e == 'verdrietig': lid(t, cx, cy, w, h, .3, -.3, binnen)
    if e == 'bezorgd': lid(t, cx, cy, w, h, .12, -.18, binnen)
    if e in ('slaperig',): lid(t, cx, cy, w, h, .55, 0, binnen)
    if e == 'teleurgesteld': lid(t, cx, cy, w, h, .45, -.1, binnen)
    if e == 'verlegen': lid(t, cx, cy, w, h, .25, -.08, binnen)
    # wimper (anime): dikke lijn langs de bovenrand met een krulletje buiten
    if soort == 'anime' and e not in ('slaperig', 'teleurgesteld', 'geconcentreerd', 'boos', 'verdrietig', 'sceptisch'):
        pts = [(cx + (w / 2 + 1) * math.cos(a), cy - (h / 2 + 1) * math.sin(a)) for a in [math.pi * (0.12 + 0.76 * k / 20) for k in range(21)]]
        t.lijn(pts, 2.2)
        uit = cx - binnen * (w / 2)
        t.lijn([(uit, cy - h * .18), (uit - binnen * 5, cy - h * .34)], 2)
    # wenkbrauwen
    if e == 'boos': wenkbrauw(t, cx, top - 5, w, binnen, 1.3)
    if e == 'verdrietig': wenkbrauw(t, cx, top - 3, w, binnen, -1.1)
    if e == 'bezorgd': wenkbrauw(t, cx, top - 4, w, binnen, -.7)
    if e == 'sceptisch' and i == 1: t.boog(cx, top - 4, w * .8, 3, True, 2)
    if e == 'nieuwsgierig' and i == 1: t.boog(cx, top - 4, w * .8, 3, True, 2)
    if e == 'verdrietig' and i == 0 and soort == 'kawaii':     # traantje (alleen kawaii, elders loopt hij in het oog over)
        t.hart  # (geen hart) -> druppel
        tx, ty = cx - binnen * w * .42, cy + h * .38
        t.veelhoek([(tx, ty - 5), (tx - 3, ty + 1), (tx + 3, ty + 1)]); t.ellips(tx, ty + 1.5, 3, 3)

def anime(soort):
    fr = []
    for e in EXPS:
        t = T()
        for i, cx in enumerate((64 - 27, 64 + 27)):
            binnen = 1 if i == 0 else -1        # richting naar het midden
            anime_oog(t, cx, 32, binnen, e, soort, i)
        if soort == 'kawaii' or e == 'verlegen':  # blosjes
            for bx in (64 - 46, 64 + 46):
                for k in (-4, 0, 4): t.lijn([(bx + k + 1.5, 50), (bx + k - 1.5, 55)], 1.5)
        fr.append(t.bytes())
    return fr

# ---------------------------------------------------------------- extra tekentjes (eigen tekeningen)
def woedeteken(t, x, y, r=5):
    for a in range(4):
        hoek = math.pi / 2 * a + math.pi / 4
        mx, my = x + r * .55 * math.cos(hoek), y + r * .55 * math.sin(hoek)
        pts = [(mx + r * .5 * math.cos(hoek + math.pi / 2 + b), my + r * .5 * math.sin(hoek + math.pi / 2 + b)) for b in [k * .3 - .9 for k in range(7)]]
        t.lijn(pts, 1.6)
def druppel(t, x, y, r=3):
    t.veelhoek([(x, y - r * 2.2), (x - r * .95, y - r * .2), (x + r * .95, y - r * .2)]); t.ellips(x, y, r, r)
def blosjes(t, y=50, afstand=46):
    for bx in (64 - afstand, 64 + afstand):
        for k in (-4, 0, 4): t.lijn([(bx + k + 1.5, y), (bx + k - 1.5, y + 5)], 1.5)

# ---------------------------------------------------------------- stijl 'Wimpers': getekende ogen, glanzende iris, wimpers
def wimper_oog(t, cx, cy, binnen, e, i):
    rx, ry, ir = 13, 12, 8.5
    kijkY = 4 if e in ('verlegen', 'teleurgesteld') else 0
    if e == 'nieuwsgierig': f = 1.15 if i == 1 else .9; rx *= f; ry *= f; ir *= f
    if e == 'verrast': ry *= 1.15; ir = 5
    uit = -binnen
    def wimpers(yb):
        for k, (dx, dy) in enumerate([(4, -2), (5, 1), (4, 4)]):
            x0 = cx + uit * (rx - 2); y0 = yb + k * 2.2
            t.lijn([(x0, y0), (x0 + uit * dx, y0 - 3 + dy * .4)], 1.5)
    if e == 'slapend':
        t.boog(cx, cy + 2, rx * 1.9, 6, omhoog=False, dikte=2.6)
        for k in (-6, 0, 6): t.lijn([(cx + k, cy + 7), (cx + k * 1.2, cy + 10)], 1.3)
        return
    if e == 'blij' or (e == 'knipoog' and i == 1):
        t.boog(cx, cy + 4, rx * 1.9, 9, omhoog=True, dikte=2.8); wimpers(cy - 2); return
    # oogomtrek: dikke bovenlijn, dunne onderlijn
    t.ring(cx, cy, rx, ry, 1.3)
    t.d.arc([(cx - rx) * K, (cy - ry) * K, (cx + rx) * K, (cy + ry) * K], 190, 350, fill=255, width=int(3.2 * K))
    if e == 'verward':
        pts = [(cx + (.6 + a * .62) * math.cos(a), cy + 1 + (.6 + a * .62) * math.sin(a)) for a in [x * .25 for x in range(52)]]
        t.lijn(pts, 1.4)
    elif e == 'liefdevol':
        t.hart(cx, cy + 1.5, ir * .95)
        t.ellips(cx - 3, cy - 1.5, 1.6, 1.6, 0)
    else:
        ix, iy = cx + binnen * .8, cy + 1.5 + kijkY
        t.ellips(ix, iy, ir, ir)
        if e == 'enthousiast': t.ster(ix - 1, iy - 1, 5.5, 0)
        else:
            t.ellips(ix - ir * .38, iy - ir * .38, ir * .34, ir * .34, 0)
            t.ellips(ix + ir * .4, iy + ir * .4, ir * .17, ir * .17, 0)
    # oogleden
    if e == 'boos': lid(t, cx, cy, rx * 2, ry * 2, .32, .35, binnen)
    if e == 'verdrietig': lid(t, cx, cy, rx * 2, ry * 2, .3, -.3, binnen)
    if e == 'geconcentreerd': lid(t, cx, cy, rx * 2, ry * 2, .42, .06, binnen)
    if e == 'sceptisch' and i == 0: lid(t, cx, cy, rx * 2, ry * 2, .5, 0, binnen)
    if e == 'slaperig': lid(t, cx, cy, rx * 2, ry * 2, .55, 0, binnen)
    if e == 'teleurgesteld': lid(t, cx, cy, rx * 2, ry * 2, .45, -.12, binnen)
    if e not in ('boos', 'verdrietig', 'geconcentreerd', 'slaperig', 'teleurgesteld', 'sceptisch'): wimpers(cy - ry + 3)
    # wenkbrauwen
    top = cy - ry - 6
    if e == 'boos': wenkbrauw(t, cx, top + 1, rx * 2, binnen, 1.2)
    elif e in ('verdrietig', 'bezorgd'): wenkbrauw(t, cx, top, rx * 2, binnen, -1.0)
    elif e in ('verrast', 'enthousiast') or (e in ('nieuwsgierig', 'sceptisch') and i == 1): t.boog(cx, top - 2, rx * 1.6, 3, True, 1.6)
    else: t.boog(cx, top, rx * 1.5, 2, True, 1.4)

def wimpers_stijl():
    fr = []
    for e in EXPS:
        t = T()
        for i, cx in enumerate((64 - 27, 64 + 27)): wimper_oog(t, cx, 33, 1 if i == 0 else -1, e, i)
        if e == 'boos': woedeteken(t, 114, 9)
        if e == 'bezorgd': druppel(t, 112, 14)
        if e == 'verdrietig': druppel(t, 64 - 27 - 9, 52, 2.3)
        if e in ('verlegen', 'liefdevol'): blosjes(t, 51, 47)
        fr.append(t.bytes())
    return fr

# ---------------------------------------------------------------- stijl 'Kaomoji': kleine snoetjes met mondje
def kaomoji_stijl():
    fr = []
    for e in EXPS:
        t = T(); L, R, y, my = 64 - 22, 64 + 22, 27, 45
        def stip(x, r=4.5): t.ellips(x, y, r, r); t.ellips(x - 1.5, y - 1.5, 1.2, 1.2, 0)
        def streep(x, w=12): t.lijn([(x - w / 2, y), (x + w / 2, y)], 2.4)
        def dak(x, op=True): t.boog(x, y + (3 if op else -3), 13, 6, omhoog=op, dikte=2.4)
        def punt(x, naarbinnen):  # > of <
            d = 1 if naarbinnen else -1
            t.lijn([(x - d * 5, y - 5), (x + d * 4, y), (x - d * 5, y + 5)], 2.4)
        def mond_lach(w=10, h=4): t.boog(64, my - 2, w, h, omhoog=False, dikte=2)
        def mond_open(w=12, h=7):
            t.veelhoek([(64 - w / 2, my - 3)] + [(64 - w / 2 + w * k / 12, my - 3 + h * math.sin(math.pi * k / 12)) for k in range(13)])
        def mond_o(r=3.5): t.ring(64, my, r, r, 1.6)
        def mond_plat(w=10): t.lijn([(64 - w / 2, my), (64 + w / 2, my)], 2)
        def mond_golf(w=14):
            t.lijn([(64 - w / 2 + w * k / 16, my + 1.6 * math.sin(k * math.pi / 4)) for k in range(17)], 1.6)
        def mond_frons(w=10, h=3): t.boog(64, my + 2, w, h, omhoog=True, dikte=2)
        def mond_kat():  # ω
            t.boog(64 - 3.5, my - 1, 7, 3, omhoog=False, dikte=1.8); t.boog(64 + 3.5, my - 1, 7, 3, omhoog=False, dikte=1.8)
        if e == 'rustig': stip(L); stip(R); mond_lach(8, 3)
        elif e == 'blij': dak(L); dak(R); mond_open(); blosjes(t, 36, 36)
        elif e == 'enthousiast': punt(L, True); punt(R, False); mond_open(14, 8)
        elif e == 'nieuwsgierig': t.ring(L, y, 4, 4, 1.8); stip(R, 6); mond_o(2.5)
        elif e == 'verrast': t.ring(L, y, 6.5, 6.5, 2); t.ring(R, y, 6.5, 6.5, 2); t.ellips(L, y, 2, 2); t.ellips(R, y, 2, 2); mond_o(4.5)
        elif e == 'geconcentreerd': streep(L); streep(R); t.lijn([(L - 6, y - 8), (L + 6, y - 5)], 1.6); t.lijn([(R + 6, y - 8), (R - 6, y - 5)], 1.6); mond_plat(8)
        elif e == 'sceptisch': streep(L); stip(R); t.lijn([(R - 6, y - 10), (R + 6, y - 12)], 1.6); t.lijn([(64 - 2, my), (64 + 7, my - 2)], 2)
        elif e == 'verward':
            for x in (L, R): t.lijn([(x + (.5 + a * .55) * math.cos(a), y + (.5 + a * .55) * math.sin(a)) for a in [k * .25 for k in range(48)]], 1.4)
            mond_golf()
        elif e == 'boos':
            t.lijn([(L - 6, y - 4), (L + 6, y + 2)], 2.6); t.lijn([(R + 6, y - 4), (R - 6, y + 2)], 2.6); stip(L - 1, 3); stip(R + 1, 3)
            t.ring(64, my, 7, 3.5, 1.6); t.lijn([(64 - 6, my), (64 + 6, my)], 1.2); woedeteken(t, 96, 14, 4)
        elif e == 'verdrietig':
            stip(L, 3.5); stip(R, 3.5); t.lijn([(L - 6, y - 7), (L + 5, y - 10)], 1.6); t.lijn([(R + 6, y - 7), (R - 5, y - 10)], 1.6)
            for x in (L, R): t.lijn([(x, y + 5), (x, y + 15)], 1.6)
            mond_frons()
        elif e == 'teleurgesteld': streep(L, 10); streep(R, 10); mond_frons(8, 2)
        elif e == 'bezorgd': stip(L, 3.5); stip(R, 3.5); t.lijn([(L - 6, y - 7), (L + 5, y - 10)], 1.6); t.lijn([(R + 6, y - 7), (R - 5, y - 10)], 1.6); mond_golf(12); druppel(t, 96, 20, 2.2)
        elif e == 'verlegen': dak(L); dak(R); mond_lach(6, 2); blosjes(t, 36, 36)
        elif e == 'liefdevol': t.hart(L, y, 6); t.hart(R, y, 6); mond_kat(); blosjes(t, 38, 36)
        elif e == 'knipoog': stip(L); dak(R); mond_lach(10, 4)
        elif e == 'slaperig': streep(L); streep(R); mond_o(2); t.d.text((100 * K, 6 * K), '', fill=255)
        elif e == 'slapend': t.boog(L, y + 1, 12, 4, omhoog=False, dikte=2.2); t.boog(R, y + 1, 12, 4, omhoog=False, dikte=2.2); mond_o(2)
        fr.append(t.bytes(zoom=1.45))
    return fr

STIJLEN = [('round', NAMEN['round'], studio('round'))]
STIJLEN = [(s, NAMEN[s], studio(s)) for s in d['styles']]
STIJLEN += [('anime', 'Anime', anime('anime')), ('kawaii', 'Kawaii', anime('kawaii')), ('sterren', 'Sterretjes', anime('sterren')),
            ('wimpers', 'Wimpers', wimpers_stijl()), ('kaomoji', 'Kaomoji', kaomoji_stijl())]

# 19-12: vier nieuwe stijlen met eigen mondje + symboolschermen (maak_nieuwe_gezichtjes.py, Marco: "alles erin")
import maak_nieuwe_gezichtjes as NG
def pagina(im):
    px = im.load(); b = bytearray(1024)
    for y in range(H):
        for x in range(W):
            if px[x, y] > 110: b[(y >> 3) * W + x] |= 1 << (y & 7)
    return bytes(b)
for _s, _n in NG.STIJLEN:
    STIJLEN.append((_s, _n, [pagina(NG.sam_beeld(lambda t, e=e: NG.gezicht(t, _s, e))) for e in EXPS]))
EIGEN_MOND = ['kaomoji'] + [_s for _s, _ in NG.STIJLEN]
SYM_FRAMES = {'hart': 4, 'laden': 8, 'praten': 8, 'luisteren': 10, 'denken': 3, 'batterij': 5, 'muziek': 2, 'idee': 2, 'wifi': 4,
              'zon': 8, 'regen': 4, 'klok': 8, 'duizelig': 8, 'downloaden': 4}
SYM = [(n, [pagina(NG.sam_beeld(lambda t, n=n, f=f: NG.symbool(t, n, f))) for f in range(SYM_FRAMES.get(n, 1))]) for n in NG.SYMBOLEN]
SL = ['// SAM - symboolschermen (hart, laden, praten ...). Gemaakt met gereedschap/maak_ogen_stijlen.py + maak_nieuwe_gezichtjes.py.',
      '#pragma once', '#include <stdint.h>', '#include <pgmspace.h>',
      'static const int AANTAL_SYMBOLEN = %d;' % len(SYM),
      'static const char *SYMBOOL_NAAM[] = {%s};' % ', '.join('"%s"' % n for n, _ in SYM)]
start, st = [], 0
for n, fr in SYM: start.append(st); st += len(fr)
SL.append('static const uint16_t SYMBOOL_START[] = {%s};' % ', '.join(map(str, start)))
SL.append('static const uint8_t SYMBOOL_AANTAL[] = {%s};' % ', '.join(str(len(fr)) for _, fr in SYM))
SL.append('static const uint8_t SYMBOOL_BEELD[%d][1024] PROGMEM = {' % st)
for _, fr in SYM:
    for b in fr: SL.append('  {' + ','.join(str(x) for x in b) + '},')
SL.append('};')
open(UIT_SYM, 'w').write(chr(10).join(SL) + chr(10))

# ---------------------------------------------------------------- mondjes (losse laag, 40 x 14, voor elke stijl behalve kaomoji)
MW, MH = 40, 14
def mondjes():
    uit = []
    vormen = EXPS + ['praat_open']
    for e in vormen:
        im = Image.new('L', (MW * K, MH * K), 0); t = T(); t.im = im; t.d = ImageDraw.Draw(im)
        cx, cy = MW / 2, MH / 2
        def lach(w, h, d=2): t.boog(cx, cy - h / 2 + 1, w, h, omhoog=False, dikte=d)
        def frons(w, h, d=2): t.boog(cx, cy + h / 2, w, h, omhoog=True, dikte=d)
        def open_(w, h): t.veelhoek([(cx - w / 2, cy - h / 2)] + [(cx - w / 2 + w * k / 14, cy - h / 2 + h * math.sin(math.pi * k / 14)) for k in range(15)])
        def golf(w): t.lijn([(cx - w / 2 + w * k / 16, cy + 1.6 * math.sin(k * math.pi / 4)) for k in range(17)], 1.6)
        if e == 'rustig': lach(10, 3)
        elif e == 'blij': open_(14, 7)
        elif e == 'enthousiast': open_(18, 9)
        elif e == 'nieuwsgierig': t.ring(cx, cy, 2.8, 2.8, 1.6)
        elif e == 'verrast': t.ring(cx, cy, 4.2, 5, 1.8)
        elif e == 'geconcentreerd': t.lijn([(cx - 4, cy), (cx + 4, cy)], 2)
        elif e == 'sceptisch': t.lijn([(cx - 5, cy + 1), (cx + 6, cy - 1.5)], 2)
        elif e == 'verward': golf(14)
        elif e == 'boos': t.ring(cx, cy, 7, 3.5, 1.6); t.lijn([(cx - 6, cy), (cx + 6, cy)], 1.2)
        elif e == 'verdrietig': frons(12, 4)
        elif e == 'teleurgesteld': frons(8, 2)
        elif e == 'bezorgd': golf(12)
        elif e == 'verlegen': lach(6, 2)
        elif e == 'liefdevol': t.boog(cx - 3.5, cy - 1, 7, 3, omhoog=False, dikte=1.8); t.boog(cx + 3.5, cy - 1, 7, 3, omhoog=False, dikte=1.8)
        elif e == 'knipoog': t.lijn([(cx - 6 + 12 * k / 10, cy - 1 + 3 * math.sin(math.pi * k / 10) - k * .15) for k in range(11)], 2)
        elif e == 'slaperig': t.ring(cx, cy, 2, 2, 1.4)
        elif e == 'slapend': t.ellips(cx, cy, 1.5, 1.5)
        elif e == 'praat_open': t.ellips(cx, cy, 5, 4); t.ellips(cx, cy + 1.5, 3, 2, 0)
        k2 = im.resize((MW, MH), Image.BOX).load(); b = bytearray(MW // 8 * MH)
        for y in range(MH):
            for x in range(MW):
                if k2[x, y] > 110: b[y * (MW // 8) + x // 8] |= 0x80 >> (x & 7)
        uit.append(bytes(b))
    return uit
MONDEN = mondjes()

# ---------------------------------------------------------------- header
L = ['// SAM - oogstijlen: 7 uit SAM Studio (eyes.js, door de Studio zelf getekend; boos/verdrietig rechtgezet) + eigen anime-stijlen.',
     '// Gemaakt met gereedschap/maak_ogen_stijlen.py. Niet met de hand aanpassen. 128x64, 1 bit, SSD1306-paginavolgorde.',
     '#pragma once', '#include <stdint.h>', '#include <pgmspace.h>',
     'static const int AANTAL_STIJL_UITDR = %d;' % len(EXPS),
     'static const char *STIJL_UITDR[] = {%s};' % ', '.join('"%s"' % e for e in EXPS),
     'static const char *STIJL_ID[] = {"soft", %s};' % ', '.join('"%s"' % s for s, _, _ in STIJLEN),
     'static const char *STIJL_NAAM[] = {"SAM", %s};' % ', '.join('"%s"' % n for _, n, _ in STIJLEN),
     'static const int AANTAL_STIJLEN = %d;' % (len(STIJLEN) + 1),
     'static const bool STIJL_EIGEN_MOND[] = {false, %s};' % ', '.join('true' if s in EIGEN_MOND else 'false' for s, _, _ in STIJLEN)]
for s, _, fr in STIJLEN:
    L.append('static const uint8_t STIJL_%s[%d][1024] PROGMEM = {' % (s.upper(), len(fr)))
    for b in fr: L.append('  {' + ','.join(str(x) for x in b) + '},')
    L.append('};')
L.append('static const int MOND_B = %d, MOND_H = %d, MOND_PRAAT = %d;  // mondjes: rijen van links naar rechts, bit 7 = links' % (MW, MH, len(EXPS)))
L.append('static const uint8_t MOND[%d][%d] PROGMEM = {' % (len(MONDEN), MW // 8 * MH))
for b in MONDEN: L.append('  {' + ','.join(str(x) for x in b) + '},')
L.append('};')
L.append('static const uint8_t (*STIJL_BEELD[])[1024] = {nullptr, %s};' % ', '.join('STIJL_%s' % s.upper() for s, _, _ in STIJLEN))
open(UIT_H, 'w').write('\n'.join(L) + '\n')

# ---------------------------------------------------------------- overzicht (3x vergroot, rij per stijl)
S = 2
ov = Image.new('RGB', ((W * S + 6) * len(EXPS) + 90, (H * S + 6) * len(STIJLEN) + 20), (40, 40, 40))
dr = ImageDraw.Draw(ov)
for k, e in enumerate(EXPS): dr.text((90 + k * (W * S + 6), 4), e, fill=(220, 180, 80))
for r, (s, n, fr) in enumerate(STIJLEN):
    dr.text((4, 20 + r * (H * S + 6) + H), n, fill=(220, 180, 80))
    for k, b in enumerate(fr):
        im = Image.new('RGB', (W, H)); px = im.load()
        for y in range(H):
            for x in range(W):
                if b[(y >> 3) * W + x] & (1 << (y & 7)): px[x, y] = (200, 230, 255)
        ov.paste(im.resize((W * S, H * S), Image.NEAREST), (90 + k * (W * S + 6), 20 + r * (H * S + 6)))
ov.save(UIT_PNG)
print('klaar:', len(STIJLEN) + 1, 'stijlen,', len(EXPS), 'uitdrukkingen')
