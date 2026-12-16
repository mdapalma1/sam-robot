"""Beter luisteren (16-12, ideeën uit Pipecat/Reachy/Rhasspy):
- Spraakmeter (Silero VAD, modellen/silero_vad.onnx, MIT): zegt per stukje geluid of er een mens praat.
  Gebruikt om ruis en muziek die Vosk voor een woord aanziet te negeren, en om alleen het gesproken deel naar de AI te sturen.
- Ruisfilter (RNNoise via pyrnnoise), alleen als het pakket werkt; anders gewoon doorgeven.
- Fuzzy vergelijken (rapidfuzz) voor vaste commando's.
Alles valt stil terug op het oude gedrag als een pakket of model ontbreekt."""
import os

HIER = os.path.dirname(os.path.abspath(__file__))
RATE = 16000


class Spraakmeter:
    STUK = 512                       # 32 ms bij 16 kHz

    def __init__(self):
        self.ok = False
        try:
            import numpy as np
            import onnxruntime as ort
            o = ort.SessionOptions(); o.inter_op_num_threads = 1; o.intra_op_num_threads = 1
            self.s = ort.InferenceSession(os.path.join(HIER, "modellen", "silero_vad.onnx"), sess_options=o,
                                          providers=["CPUExecutionProvider"])
            self.np = np
            self.reset()
            self.ok = True
        except Exception as e:
            print("  (spraakmeter uit:", e, ")")

    def reset(self):
        if hasattr(self, "np"):
            self.state = self.np.zeros((2, 1, 128), dtype=self.np.float32)
            self.ctx = self.np.zeros((1, 64), dtype=self.np.float32)
        self.rest = b""

    def kansen(self, pcm):
        """Geeft voor elk volledig stuk van 32 ms de kans (0..1) dat er gesproken wordt."""
        if not self.ok:
            return []
        np = self.np
        d = self.rest + pcm
        n = len(d) // (self.STUK * 2) * self.STUK * 2
        self.rest = d[n:]
        uit = []
        for i in range(0, n, self.STUK * 2):
            x = np.frombuffer(d[i:i + self.STUK * 2], dtype=np.int16).astype(np.float32)[None, :] / 32768.0
            inp = np.concatenate([self.ctx, x], axis=1)
            p, self.state = self.s.run(None, {"input": inp, "state": self.state, "sr": np.array(RATE, dtype=np.int64)})
            self.ctx = inp[:, -64:]
            uit.append(float(p[0][0]))
        return uit


def alleen_spraak(pcm, meter, rand=0.25):
    """Knipt stilte/ruis voor en na de spraak weg (scheelt AI-kosten). Zonder meter: ongewijzigd."""
    if not meter or not meter.ok or not pcm:
        return pcm
    meter.reset()
    k = meter.kansen(pcm)
    spraak = [i for i, p in enumerate(k) if p > 0.5]
    if not spraak:
        return pcm
    b = int(rand * RATE / meter.STUK)
    a, z = max(0, spraak[0] - b), min(len(k), spraak[-1] + 1 + b)
    return pcm[a * meter.STUK * 2: z * meter.STUK * 2]


class Ruisfilter:
    def __init__(self):
        self.ok = False
        try:
            import numpy as np
            from pyrnnoise import RNNoise
            self.np = np
            self.f = RNNoise(sample_rate=RATE)
            self.ok = True
        except Exception as e:
            print("  (ruisfilter uit:", e, ")")

    def __call__(self, pcm):
        if not self.ok:
            return pcm
        try:
            np = self.np
            x = np.frombuffer(pcm, dtype=np.int16)
            uit = [f for _, f in self.f.denoise_chunk(x[None, :])]
            return np.concatenate(uit, axis=-1).astype(np.int16).tobytes() if uit else b""
        except Exception as e:
            print("  (ruisfilter fout, nu uit:", e, ")")
            self.ok = False
            return pcm


def lijkt_op(tekst, zinnen, drempel=86):
    """Fuzzy: het commando dat het meest op 'tekst' lijkt, als het lijkt genoeg. None zonder rapidfuzz."""
    try:
        from rapidfuzz import fuzz, process
    except Exception:
        return None
    r = process.extractOne(tekst, list(zinnen), scorer=_score)
    return r[0] if r and r[1] >= drempel else None


def _score(a, b, **_):
    """token_set alleen is te los ('open' = 'open youtube' = 100); daarom ook de volgorde-score meewegen."""
    from rapidfuzz import fuzz
    return min(fuzz.token_set_ratio(a, b), fuzz.token_sort_ratio(a, b) + 10)


def beste_met_score(tekst, zinnen):
    """(zin, score 0..100) van het meest gelijkende commando, of (None, 0)."""
    try:
        from rapidfuzz import fuzz, process
    except Exception:
        return None, 0
    r = process.extractOne(tekst, list(zinnen), scorer=_score)
    return (r[0], r[1]) if r else (None, 0)
