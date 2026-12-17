"""Maakt van de .bin-beeldjes van sim.cpp GIF-filmpjes en overzichtsplaatjes (OLED-kleur, 4x vergroot)."""
import glob
import os
import sys

from PIL import Image, ImageDraw

MAP = sys.argv[1] if len(sys.argv) > 1 else "beelden"
UIT = sys.argv[2] if len(sys.argv) > 2 else "voorbeeld"
os.makedirs(UIT, exist_ok=True)
KLEUR = (120, 220, 255)


def beelden(pad):
    b = open(pad, "rb").read()
    for i in range(0, len(b) - 8191, 8192):
        im = Image.frombytes("L", (128, 64), bytes(255 if x else 0 for x in b[i:i + 8192]))
        rgb = Image.new("RGB", (128, 64))
        rgb.paste(KLEUR, mask=im)
        yield rgb.resize((512, 256), Image.NEAREST)


def blad(lijst, namen, pad, kol=4):
    w, h = 512 // 2, 256 // 2 + 18
    vel = Image.new("RGB", (kol * w, ((len(lijst) + kol - 1) // kol) * h), (40, 40, 40))
    d = ImageDraw.Draw(vel)
    for i, (im, n) in enumerate(zip(lijst, namen)):
        x, y = (i % kol) * w, (i // kol) * h
        vel.paste(im.resize((w - 6, h - 24)), (x + 3, y + 3))
        d.text((x + 6, y + h - 18), n, fill=(255, 255, 255))
    vel.save(pad)


NAMEN = {
    "uitdrukkingen": ["rust", "luisteren", "denken", "praten", "blij", "slapen", "offline", "enthousiast", "nieuwsgierig", "verrast",
                      "geconcentreerd", "sceptisch", "verward", "boos", "verdrietig", "bezorgd", "verlegen", "liefdevol", "knipoog",
                      "slaperig", "teleurgesteld"],
    "klap_stijlen": ["SAM", "Rond", "Capsule", "Pixel", "Ringen", "Bogen", "Kat", "Vizier", "Anime", "Kawaii", "Sterretjes", "Wimpers", "Kaomoji"],
    "stijlen": ["SAM", "Rond", "Capsule", "Pixel", "Ringen", "Bogen", "Kat", "Vizier", "Anime", "Kawaii", "Sterretjes", "Wimpers", "Kaomoji"],
}
for pad in sorted(glob.glob(os.path.join(MAP, "*.bin"))):
    naam = os.path.basename(pad)[:-4]
    lijst = list(beelden(pad))
    if naam in NAMEN:
        blad(lijst, NAMEN[naam], os.path.join(UIT, naam + ".png"))
    else:
        lijst[0].save(os.path.join(UIT, naam + ".gif"), save_all=True, append_images=lijst[1:], duration=80 if naam != "klap" else 100, loop=0)
        stap = max(1, len(lijst) // 12)
        blad(lijst[::stap][:12], [f"{naam} {i * stap}" for i in range(len(lijst[::stap][:12]))], os.path.join(UIT, naam + "_strook.png"))
print("gemaakt:", len(os.listdir(UIT)))
