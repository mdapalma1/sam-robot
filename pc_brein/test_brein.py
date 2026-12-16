"""Test het brein zonder SAM: de Windows-stem zegt zinnen, Vosk verstaat ze (zelfde woordenlijst als het brein),
en we kijken welk vast commando eruit komt. Gebruik:  python test_brein.py   (x64-Python, zoals Start SAM-brein.bat)
Geen AI, geen SAM, geen geluid uit de luidspreker. Duurt ± 1 minuut."""
import json
import os
import sys

HIER = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HIER)
os.chdir(HIER)
import sam_brein as b  # noqa: E402
from vosk import KaldiRecognizer, Model, SetLogLevel  # noqa: E402

PROEVEN = [  # (wat de stem zegt, verwacht commando of None)
    ("Sam, kijk naar links.", "kijk naar links"), ("Sam, kijk rechts.", "kijk naar rechts"),
    ("Sam, kijk naar boven.", "kijk naar boven"), ("Sam, hoe laat is het?", None),
    ("Sam, volgend nummer.", "volgend nummer"), ("Sam, vorige nummer.", "vorige nummer"),
    ("Sam, geluid harder.", "geluid harder"), ("Sam, zachter.", "zachter"), ("Sam, pauze.", "pauze"),
    ("Sam, sla de reclame over.", "sla de reclame over"), ("Sam, onthoud mijn gezicht.", "onthoud mijn gezicht"),
    ("Sam, ken je mij?", "ken je mij"), ("Sam, doe de robot dans.", "doe de robot dans"), ("Sam, paniek!", "paniek"), ("Sam, boem!", "boem"), ("Sam, pats!", "pats"), ("Sam, nies eens.", "nies eens"), ("Gezondheid!", "gezondheid"), ("Sam, kijk me diep in de ogen.", "kijk me diep in de ogen"), ("Sam, wie het eerst knippert.", "wie het eerst knippert"), ("Sam, boe!", "boe"), ("Sam, kiekeboe!", "kiekeboe"), ("Sam, zet je zonnebril op.", "zet je zonnebril op"), ("Sam, deel door nul.", "deel door nul"), ("Sam, wat is de zin van het leven?", "wat is de zin van het leven"), ("Sam, ik ga je kietelen.", "ik ga je kietelen"), ("Sam, wees eens grappig.", "wees eens grappig"), ("Sam, wees een piraat.", "wees een piraat"), ("Sam, doe weer gewoon.", "doe weer gewoon"),
    ("Sam, open notities.", "open notities"), ("Sam, open kladblok.", None), ("Sam, open de rekenmachine.", "open de rekenmachine"), ("Sam, vertel een grap.", None), ("Sam, ga slapen.", None),
]


def main():
    SetLogLevel(-1)
    m = Model(b.lees_instellingen()["model"])
    goed = 0
    for zin, verwacht in PROEVEN:
        pcm = b.naar_pcm16k(b.maak_spraak(zin, "Microsoft Frank"))
        r = KaldiRecognizer(m, b.RATE, json.dumps(b.GRAMMATICA, ensure_ascii=False))
        delen = []
        for i in range(0, len(pcm), 4000):
            if r.AcceptWaveform(pcm[i:i + 4000]):
                delen.append(json.loads(r.Result())["text"])
        delen.append(json.loads(r.FinalResult())["text"])
        gehoord = " ".join(d for d in delen if d).replace("[unk]", "").split()
        if gehoord and gehoord[0] == "sam":
            gehoord = gehoord[1:]
        tekst = " ".join(gehoord)
        cmd = b.zoek_commando(tekst)
        ok = (cmd == verwacht) if verwacht else True
        goed += ok
        print(f"{'OK ' if ok else 'FOUT'} {zin:32} gehoord: {tekst:28} -> {cmd}")
    print(f"\n{goed}/{len(PROEVEN)} goed (zinnen zonder verwachting tellen altijd als goed; die gaan via speciaal() of de AI)")


if __name__ == "__main__":
    main()
