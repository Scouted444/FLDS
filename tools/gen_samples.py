#!/usr/bin/env python3
"""Synthesizes every FL DS instrument from scratch (no third-party samples)
and writes source/samples.c. Run: python3 tools/gen_samples.py"""
import math, random, os

random.seed(1234)
OUT = os.path.join(os.path.dirname(__file__), "..", "source", "samples.c")

def env_exp(t, tau):
    return math.exp(-t / tau)

class LP:  # one-pole low-pass
    def __init__(self): self.y = 0.0
    def run(self, x, fc, sr):
        a = 1 - math.exp(-2 * math.pi * fc / sr)
        self.y += a * (x - self.y)
        return self.y

class SVF:  # state-variable filter (Chamberlin)
    def __init__(self): self.l = self.b = 0.0
    def run(self, x, fc, q, sr):
        f = 2 * math.sin(math.pi * min(fc, sr / 6) / sr)
        h = x - self.l - q * self.b
        self.b += f * h
        self.l += f * self.b
        return self.l, self.b, h

def saw(ph):  # naive saw, -1..1
    return 2.0 * (ph - math.floor(ph + 0.5))

def polyblep_saw(ph, dt):
    t = ph % 1.0
    v = 2 * t - 1
    if t < dt:
        x = t / dt; v -= x + x - x * x - 1
    elif t > 1 - dt:
        x = (t - 1) / dt; v -= x * x + x + x + 1
    return v

def kick(sr):
    n = int(sr * 0.42); out = []; ph = 0
    for i in range(n):
        t = i / sr
        f = 46 + 140 * env_exp(t, 0.035)
        ph += f / sr
        v = math.sin(2 * math.pi * ph) * env_exp(t, 0.16)
        if i < sr * 0.004:
            v += (random.random() * 2 - 1) * 0.5 * (1 - i / (sr * 0.004))
        out.append(math.tanh(v * 1.6))
    return out

def clap(sr):
    n = int(sr * 0.32); out = []; f = SVF()
    for i in range(n):
        t = i / sr
        e = 0
        for off in (0, 0.011, 0.022):
            if t >= off: e = max(e, env_exp(t - off, 0.006 if off < 0.02 else 0.07))
        x = random.random() * 2 - 1
        _, bp, _ = f.run(x, 1300, 0.6, sr)
        out.append(bp * e * 2.4)
    return out

def hat(sr, length, tau):
    n = int(sr * length); out = []; f = SVF()
    for i in range(n):
        t = i / sr
        x = random.random() * 2 - 1
        _, _, hp = f.run(x, 7000, 0.7, sr)
        out.append(hp * env_exp(t, tau) * 0.8)
    return out

def snare(sr):
    n = int(sr * 0.3); out = []; f = SVF(); ph = 0
    for i in range(n):
        t = i / sr
        ph += (185 + 60 * env_exp(t, 0.02)) / sr
        tone = math.sin(2 * math.pi * ph) * env_exp(t, 0.07) * 0.7
        _, bp, hp = f.run(random.random() * 2 - 1, 3500, 0.8, sr)
        noise = (bp * 0.8 + hp * 0.5) * env_exp(t, 0.09)
        out.append(math.tanh((tone + noise) * 1.3))
    return out

def bass(sr, base):
    n = int(sr * 1.1); out = []; ph = ph2 = 0; flt = SVF()
    for i in range(n):
        t = i / sr
        ph += base / sr; ph2 += base * 1.005 / sr
        x = polyblep_saw(ph, base / sr) * 0.6 + polyblep_saw(ph2, base / sr) * 0.4
        fc = 180 + 1400 * env_exp(t, 0.09)
        lp, _, _ = flt.run(x, fc, 0.5, sr)
        sub = math.sin(2 * math.pi * ph) * 0.6
        a = min(1, t / 0.004) * (0.75 + 0.25 * env_exp(t, 0.25)) * (1 - max(0, t - 0.95) / 0.15)
        out.append(math.tanh((lp + sub) * 1.2) * a)
    return out

def pluck(sr, base):
    n = int(sr * 1.0); out = []; flt = SVF()
    det = (-0.12, -0.05, 0.0, 0.06, 0.13)
    phs = [random.random() for _ in det]
    for i in range(n):
        t = i / sr; x = 0
        for k, d in enumerate(det):
            fr = base * 2 ** (d / 12)
            phs[k] += fr / sr
            x += polyblep_saw(phs[k], fr / sr)
        x /= len(det) * 0.6
        fc = 600 + 5200 * env_exp(t, 0.06)
        lp, _, _ = flt.run(x, fc, 0.7, sr)
        a = min(1, t / 0.002) * env_exp(t, 0.28)
        out.append(lp * a)
    return out

def lead(sr, base):
    n = int(sr * 1.2); out = []; flt = SVF(); ph = [0, 0.3, 0.6]
    for i in range(n):
        t = i / sr
        vib = 1 + 0.004 * math.sin(2 * math.pi * 5.5 * t) * min(1, t / 0.3)
        frs = (base * vib * 0.997, base * vib * 1.003, base * vib * 2)
        x = 0
        for k, fr in enumerate(frs):
            ph[k] += fr / sr
            s = polyblep_saw(ph[k], fr / sr)
            x += s * (0.45 if k < 2 else 0.2)
        lp, _, _ = flt.run(x, 3200 + 1200 * env_exp(t, 0.15), 0.6, sr)
        a = min(1, t / 0.008) * (0.7 + 0.3 * env_exp(t, 0.3)) * (1 - max(0, t - 1.05) / 0.15)
        out.append(lp * a)
    return out

def norm(s, peak=0.92):
    m = max(abs(v) for v in s) or 1
    return [v / m * peak for v in s]

def c_array(name, s):
    if len(s) % 2: s = s + [0.0]           # keep byte size a multiple of 4
    vals = [max(-32768, min(32767, int(round(v * 32767)))) for v in s]
    lines = []
    for i in range(0, len(vals), 16):
        lines.append("  " + ",".join(str(v) for v in vals[i:i + 16]))
    return f"static const s16 {name}[{len(vals)}] __attribute__((aligned(4))) = {{\n" + ",\n".join(lines) + "\n};\n", len(vals)

DR = 22050   # drum sample rate
TR = 16384   # tonal sample rate
def midi_hz(k): return 440 * 2 ** ((k - 69) / 12)

insts = [
    # name, color, samples, rate, baseKey, tonal
    ("Kick",    norm(kick(DR)),        DR, 60, 0),
    ("Clap",    norm(clap(DR), 0.8),   DR, 60, 0),
    ("Hat",     norm(hat(DR, 0.12, 0.03), 0.55), DR, 60, 0),
    ("Open Hat",norm(hat(DR, 0.45, 0.14), 0.5),  DR, 60, 0),
    ("Snare",   norm(snare(DR), 0.85), DR, 60, 0),
    ("Bass",    norm(bass(TR, midi_hz(36)), 0.9), TR, 36, 1),
    ("Pluck",   norm(pluck(TR, midi_hz(60)), 0.8), TR, 60, 1),
    ("Lead",    norm(lead(TR, midi_hz(60)), 0.7), TR, 60, 1),
]

with open(OUT, "w") as f:
    f.write("// Generated by tools/gen_samples.py - all sounds synthesized from scratch.\n")
    f.write('#include "flds.h"\n\n')
    for i, (nm, s, sr, bk, tonal) in enumerate(insts):
        code, n = c_array(f"smp{i}", s)
        f.write(code + "\n")
    f.write("const Inst INSTS[NINST] = {\n")
    for i, (nm, s, sr, bk, tonal) in enumerate(insts):
        n = len(s) + (len(s) % 2)
        f.write(f'  {{ "{nm}", smp{i}, {n}, {sr}, {bk}, {tonal}, 0 }},\n')
    f.write("};\n")

# ---------------------------------------------------------------- Elixir wavetables
# 16 frames x 256 samples each, band-limited to 28 harmonics.
import numpy as np
N, FR, HMAX = 256, 16, 28
def from_harm(amps, phases=None):
    t = np.arange(N) / N
    w = np.zeros(N)
    for n, a in enumerate(amps, 1):
        if n > HMAX or a == 0: continue
        ph = 0 if phases is None else phases[n - 1]
        w += a * np.sin(2 * np.pi * n * t + ph)
    return w
def bandlimit(w):
    F = np.fft.rfft(w); F[HMAX + 1:] = 0; F[0] = 0
    return np.fft.irfft(F, N)
def spec(kind):
    n = np.arange(1, HMAX + 1)
    if kind == "sine": return np.where(n == 1, 1.0, 0.0)
    if kind == "tri": return np.where(n % 2 == 1, (-1.0) ** ((n - 1) // 2) / n ** 2, 0)
    if kind == "saw": return 1.0 / n
    if kind == "square": return np.where(n % 2 == 1, 1.0 / n, 0)
tables = []
# 0 Basic Shapes: sine -> triangle -> saw -> square (spectral morph)
anchors = [spec("sine"), spec("tri"), spec("saw"), spec("square")]
fr = []
for f in range(FR):
    x = f / (FR - 1) * 3; i = min(int(x), 2); a = x - i
    fr.append(from_harm((1 - a) * anchors[i] + a * anchors[i + 1]))
tables.append(("Basic Shapes", fr))
# 1 Harmonix: brightening additive stack
tables.append(("Harmonix", [from_harm([1 / np.sqrt(n) if n <= 1 + f * 2 else 0 for n in range(1, HMAX + 1)]) for f in range(FR)]))
# 2 PWM: pulse width 50% -> 5%
def pulse(d): return from_harm([2 / (n * np.pi) * np.sin(n * np.pi * d) for n in range(1, HMAX + 1)], [np.pi / 2] * HMAX)
tables.append(("PWM", [pulse(0.5 - 0.45 * f / (FR - 1)) for f in range(FR)]))
# 3 Vowel: a formant peak sweeping up the harmonics
def vowel(c): return from_harm([np.exp(-((n - c) / 1.6) ** 2) + 0.35 / n for n in range(1, HMAX + 1)])
tables.append(("Vowel", [vowel(1.5 + 11 * f / (FR - 1)) for f in range(FR)]))
# 4 Fold: wave-folded sine
t = np.arange(N) / N
tables.append(("Fold", [bandlimit(np.sin(np.sin(2 * np.pi * t) * (1 + 4 * f / (FR - 1)) * np.pi / 2)) for f in range(FR)]))
# 5 Sync: hard-synced saw, ratio 1 -> 4
def sync(r): return bandlimit(2 * ((t * r) % 1.0) - 1)
tables.append(("Sync", [sync(1 + 3 * f / (FR - 1)) for f in range(FR)]))

with open(OUT, "a") as f:
    f.write("\n// Elixir wavetables (generated)\n")
    f.write(f"const s16 WAVETABLES[NWT][{FR}][{N}] = {{\n")
    for name, frames in tables:
        f.write("  {\n")
        for w in frames:
            w = w / (np.max(np.abs(w)) or 1) * 0.95
            f.write("    {" + ",".join(str(int(round(v * 32767))) for v in w) + "},\n")
        f.write("  },\n")
    f.write("};\n")
    f.write("const char* const WT_NAMES[NWT] = {" + ",".join('"%s"' % n for n, _ in tables) + "};\n")
print("wrote", OUT, "with", len(tables), "wavetables")
