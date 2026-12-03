"""Synthesize the FOOTie stadium sounds as 16-bit WAV files (standard library only).

Usage: python make_sounds.py <output folder>

Writes S_Crowd (seamless loop), S_Roar, S_Ooh, S_Boo, S_Whistle, S_WhistleLong,
S_WhistleEnd, S_Kick, S_KickHard, S_Net and S_Post. Import them into
/Game/Footie/Audio; AFootieMatch loads them from there by default. Same idea as the
web game's Web Audio synth (../soccer/src/audio.js): no recorded or licensed audio.
"""
import math
import os
import random
import struct
import sys
import wave

SR = 44100
rng = random.Random(26)


def noise(n):
    return [rng.uniform(-1.0, 1.0) for _ in range(n)]


def pink(n):
    # Paul Kellet's economy pink filter
    out, b0, b1, b2 = [], 0.0, 0.0, 0.0
    for _ in range(n):
        w = rng.uniform(-1.0, 1.0)
        b0 = 0.99765 * b0 + w * 0.0990460
        b1 = 0.96300 * b1 + w * 0.2965164
        b2 = 0.57000 * b2 + w * 1.0526913
        out.append((b0 + b1 + b2 + w * 0.1848) * 0.18)
    return out


def biquad(x, kind, f, q=0.707):
    """RBJ cookbook biquad; f may be a number or a per-sample list."""
    y, x1, x2, y1, y2 = [], 0.0, 0.0, 0.0, 0.0
    fixed = not isinstance(f, list)
    coefs = None
    for i, s in enumerate(x):
        if coefs is None or not fixed:
            fc = f if fixed else f[i]
            w0 = 2 * math.pi * max(20.0, min(fc, SR * 0.45)) / SR
            a = math.sin(w0) / (2 * q)
            c = math.cos(w0)
            if kind == "lp":
                b = ((1 - c) / 2, 1 - c, (1 - c) / 2)
            elif kind == "hp":
                b = ((1 + c) / 2, -(1 + c), (1 + c) / 2)
            else:  # band-pass, 0 dB peak
                b = (a, 0.0, -a)
            a0 = 1 + a
            coefs = (b[0] / a0, b[1] / a0, b[2] / a0, -2 * c / a0, (1 - a) / a0)
        b0, b1, b2, a1, a2 = coefs
        o = b0 * s + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, s, y1, o
        y.append(o)
    return y


def env(n, attack, release, sustain_level=1.0):
    a, r = int(attack * SR), int(release * SR)
    e = []
    for i in range(n):
        if i < a:
            v = i / max(1, a)
        elif i > n - r:
            v = sustain_level * max(0.0, (n - i) / max(1, r))
        else:
            v = sustain_level
        e.append(v)
    return e


def mix(*tracks):
    n = max(len(t) for t in tracks)
    return [sum(t[i] for t in tracks if i < len(t)) for i in range(n)]


def gain(x, g):
    return [s * g for s in x]


def mul(x, e):
    return [a * b for a, b in zip(x, e)]


def normalize(x, peak=0.89):
    m = max(1e-9, max(abs(s) for s in x))
    return [s * peak / m for s in x]


def write(folder, name, left, right=None):
    right = right if right is not None else left
    path = os.path.join(folder, name + ".wav")
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        frames = bytearray()
        for l, r in zip(left, right):
            frames += struct.pack("<hh", int(max(-1, min(1, l)) * 32767), int(max(-1, min(1, r)) * 32767))
        w.writeframes(bytes(frames))
    print("wrote", path, "%.2fs" % (len(left) / SR))


def crowd_bed(secs, centre, swell_hz, depth):
    n = int(secs * SR)
    chans = []
    for ch in range(2):
        x = pink(n)
        x = biquad(x, "bp", centre, 0.6)
        x = biquad(x, "lp", 2400)
        # slow random swells (murmur rising and falling)
        ph = rng.uniform(0, 6.28)
        x = [s * (1 - depth + depth * (0.5 + 0.5 * math.sin(2 * math.pi * swell_hz * i / SR + ph))) for i, s in enumerate(x)]
        chans.append(x)
    return chans


def seamless(chans, fade):
    """Crossfade the tail into the head so the loop has no click."""
    f = int(fade * SR)
    out = []
    for x in chans:
        body = x[:-f]
        for i in range(f):
            t = i / f
            body[i] = body[i] * t + x[len(x) - f + i] * (1 - t)
        out.append(body)
    return out


def vocal(secs, f1, f2, attack, release, glide=0.0):
    """Crowd vowel ('ooh', 'boo'): noise through two formant band-passes."""
    n = int(secs * SR)
    chans = []
    for _ in range(2):
        x = pink(n)
        fa = [f1 * (1 + glide * i / n) for i in range(n)]
        fb = [f2 * (1 + glide * i / n) for i in range(n)]
        v = mix(biquad(x, "bp", fa, 5.0), gain(biquad(x, "bp", fb, 6.0), 0.5))
        chans.append(mul(v, env(n, attack, release)))
    return chans


def whistle(secs, trill=True):
    n = int(secs * SR)
    out, ph = [], 0.0
    for i in range(n):
        t = i / SR
        f = 2950 + (90 * math.sin(2 * math.pi * 28 * t) if trill else 0)  # pea rattle
        ph += 2 * math.pi * f / SR
        am = 0.75 + 0.25 * math.sin(2 * math.pi * 28 * t) if trill else 1.0
        out.append(math.sin(ph) * am + 0.15 * math.sin(2 * ph))
    breath = biquad(noise(n), "bp", 3000, 2.0)
    out = mix(gain(out, 0.6), gain(breath, 0.25))
    return mul(out, env(n, 0.015, 0.05))


def kick(hard):
    n = int((0.32 if hard else 0.25) * SR)
    out, ph = [], 0.0
    for i in range(n):
        t = i / SR
        f = 70 + 90 * math.exp(-t * 40)
        ph += 2 * math.pi * f / SR
        out.append(math.sin(ph) * math.exp(-t * (16 if hard else 22)))
    click = mul(biquad(noise(n), "bp", 1800 if hard else 1400, 1.2), [math.exp(-i / SR * 120) for i in range(n)])
    return normalize(mix(out, gain(click, 0.9 if hard else 0.6)), 0.95 if hard else 0.7)


def net():
    n = int(0.7 * SR)
    x = biquad(noise(n), "hp", 1500)
    x = biquad(x, "lp", 7000)
    e = [min(1.0, i / (0.02 * SR)) * math.exp(-i / SR * 5.5) for i in range(n)]
    return normalize(mul(x, e), 0.6)


def post():
    n = int(1.4 * SR)
    partials = [(523, 1.0, 3.5), (1360, 0.6, 5.0), (2410, 0.4, 7.0), (3780, 0.25, 9.0)]
    out = [sum(a * math.sin(2 * math.pi * f * i / SR) * math.exp(-i / SR * d) for f, a, d in partials) for i in range(n)]
    hit = mul(noise(n), [math.exp(-i / SR * 200) for i in range(n)])
    return normalize(mix(out, gain(hit, 0.6)), 0.85)


def main(folder):
    os.makedirs(folder, exist_ok=True)
    l, r = seamless(crowd_bed(10.5, 650, 0.13, 0.35), 0.5)
    write(folder, "S_Crowd", normalize(l, 0.5), normalize(r, 0.5))

    l, r = crowd_bed(4.0, 900, 0.0, 0.0)
    n = len(l)
    e = [min(1.0, i / (0.25 * SR)) * (1.0 if i < 1.6 * SR else max(0.0, 1 - (i - 1.6 * SR) / (2.4 * SR))) for i in range(n)]
    write(folder, "S_Roar", normalize(mul(l, e), 0.95), normalize(mul(r, e), 0.95))

    l, r = vocal(1.6, 420, 820, 0.25, 0.9, glide=-0.15)
    write(folder, "S_Ooh", normalize(l, 0.8), normalize(r, 0.8))
    l, r = vocal(1.8, 270, 560, 0.2, 0.8)
    write(folder, "S_Boo", normalize(l, 0.7), normalize(r, 0.7))

    write(folder, "S_Whistle", whistle(0.38))
    write(folder, "S_WhistleLong", whistle(1.1))
    gap = [0.0] * int(0.16 * SR)
    write(folder, "S_WhistleEnd", whistle(0.32) + gap + whistle(0.32) + gap + whistle(1.0))

    write(folder, "S_Kick", kick(False))
    write(folder, "S_KickHard", kick(True))
    write(folder, "S_Net", net())
    write(folder, "S_Post", post())


if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "Audio")
