#!/usr/bin/env python3
"""Builds SPS's instrument banks: rompler/Scattah Synths (synthesized here) and rompler/Scattah Acoustic (VCSL, CC0).
Sustained sounds are additive: every partial makes a whole number of cycles in the loop, so the loops are seamless.
Run: python3 tools/sounds/make_banks.py [path to a VCSL checkout for the acoustic bank]"""
import os, sys, wave, shutil, re, glob
import numpy as np

SR = 22050
ROM = os.path.join(os.path.dirname(__file__), "..", "..", "data", "SPS", "rompler")
rng = np.random.default_rng(5)


def hz(m): return 440.0 * 2 ** ((m - 69) / 12)


def write(path, x):
    pcm = (np.clip(x, -1, 1) * 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())


def norm(x, p=0.9):
    m = np.max(np.abs(x)) or 1
    return x / m * p


# ---- sustained: additive with whole-cycle partials -----------------------------------------------------------------

def periodic(root, partials, loop_sec=0.5, attack_sec=0.08):
    """partials: list of (frequency in Hz, amplitude). Returns samples and the loop (start, end)."""
    f0 = hz(root)
    k = max(1, round(f0 * loop_sec))
    L = int(round(k * SR / f0))            # the loop holds k whole cycles of the root
    A = int(attack_sec * SR)
    n = np.arange(A + L)
    x = np.zeros(A + L)
    for f, a in partials:
        if f <= 0 or f >= SR * 0.45: continue
        c = max(1, round(f * L / SR))      # whole cycles in the loop
        x += a * np.sin(2 * np.pi * c * n / L + rng.uniform(0, 2 * np.pi))
    x = norm(x, 0.85)
    x[:64] *= np.linspace(0, 1, 64)
    return x, A, A + L


def saw_partials(f, cutoff, amp=1.0, slope=1.0):
    out = []
    h = 1
    while f * h < min(SR * 0.45, cutoff * 4):
        lp = 1 / (1 + (f * h / cutoff) ** (2 * slope))
        out.append((f * h, amp * lp / h))
        h += 1
    return out


def square_partials(f, cutoff, amp=1.0):
    return [(f * h, amp / h / (1 + (f * h / cutoff) ** 2)) for h in range(1, 60, 2) if f * h < SR * 0.45]


def detuned(fn, f, cents, voices, **kw):
    out = []
    for v in range(voices):
        d = 0 if voices == 1 else (v / (voices - 1) * 2 - 1) * cents
        out += fn(f * 2 ** (d / 1200), amp=1 / voices ** 0.5, **kw)
    return out


SUSTAINED = {
    "Reese Bass": dict(group="Bass", env=(0, 127, 120, 30), roots=range(24, 61, 6), loop=0.8,
                       partials=lambda f: detuned(saw_partials, f, 18, 3, cutoff=900) + [(f / 2, 0.5)]),
    "Sub Bass": dict(group="Bass", env=(0, 127, 127, 25), roots=range(24, 61, 6), loop=0.5,
                     partials=lambda f: [(f, 1.0), (2 * f, 0.18), (3 * f, 0.05)]),
    "Supersaw": dict(group="Lead", env=(0, 127, 115, 60), roots=range(42, 91, 6), loop=0.8,
                     partials=lambda f: detuned(saw_partials, f, 34, 9, cutoff=10000) + [(fr, am * 0.6) for fr, am in detuned(saw_partials, f / 2, 20, 3, cutoff=3000)]),
    "Square Lead": dict(group="Lead", env=(0, 127, 120, 45), roots=range(48, 97, 6), loop=0.5,
                        partials=lambda f: square_partials(f, 4000)),
    "Warm Pad": dict(group="Pad", env=(60, 127, 110, 110), roots=range(36, 91, 6), loop=0.8,
                     partials=lambda f: detuned(saw_partials, f, 12, 4, cutoff=1400, slope=1.5) + [(f * 2, 0.15)]),
    "Glass Pad": dict(group="Pad", env=(70, 127, 115, 115), roots=range(48, 97, 6), loop=0.8,
                      partials=lambda f: [(f, 1.0), (f * 2.0, 0.35), (f * 3.0, 0.12), (f * 4.0, 0.2), (f * 1.003, 0.6), (f * 2.004, 0.3)]),
    "Strings": dict(group="Strings", env=(45, 127, 118, 100), roots=range(36, 97, 6), loop=0.8,
                    partials=lambda f: detuned(saw_partials, f, 9, 5, cutoff=3000, slope=1.2)),
    "Organ": dict(group="Organ", env=(2, 127, 127, 30), roots=range(36, 97, 6), loop=0.5,
                  partials=lambda f: [(f * r, a) for r, a in ((0.5, 0.6), (1, 1.0), (1.5, 0.45), (2, 0.6), (3, 0.3), (4, 0.25), (6, 0.12), (8, 0.1))]),
    "Choir Aah": dict(group="Vocal", env=(50, 127, 118, 100), roots=range(45, 85, 6), loop=0.8,
                      partials=lambda f: [(f * h * (1 + c / 3000), formant(f * h) / h ** 0.3 / 3) for c in (-6, 0, 6)
                                          for h in range(1, 40) if f * h < 5000]),
    "Flute": dict(group="Wind", env=(25, 127, 120, 60), roots=range(60, 97, 6), loop=0.5,
                  partials=lambda f: [(f, 1.0), (2 * f, 0.22), (3 * f, 0.08), (4 * f, 0.03)]),
}


def formant(fr):
    """the 'ah' vowel: peaks at 700, 1220 and 2600 Hz"""
    return sum(a / (1 + ((fr - c) / bw) ** 2) for c, bw, a in ((700, 130, 1.0), (1220, 140, 0.55), (2600, 200, 0.25))) + 0.02


# ---- decaying one-shots ------------------------------------------------------------------------------------------------

def t_of(sec): return np.arange(int(sec * SR)) / SR


def onepole(x, fc):
    a = np.exp(-2 * np.pi * fc / SR); y = np.empty_like(x); s = 0.0
    for i, v in enumerate(x): s = (1 - a) * v + a * s; y[i] = s
    return y


def one_808(f):
    t = t_of(2.2)
    ph = 2 * np.pi * np.cumsum(f * (1 + 0.5 * np.exp(-t * 40))) / SR
    return norm(np.tanh(2.2 * np.sin(ph)) * np.exp(-t * 1.3) * np.minimum(1, t / 0.002))


def one_pluck(f):
    t = t_of(1.4)
    x = sum(np.sin(2 * np.pi * f * h * t) / h * np.exp(-t * (3 + h * 1.6)) for h in range(1, 30) if f * h < SR * 0.45)
    return norm(x * np.minimum(1, t / 0.002))


def one_bell(f):
    t = t_of(2.5)
    mod = np.sin(2 * np.pi * f * 3.5 * t) * 2.4 * np.exp(-t * 2.5)
    return norm(np.sin(2 * np.pi * f * t + mod) * np.exp(-t * 1.6) * np.minimum(1, t / 0.002))


def one_keys(f):
    t = t_of(2.4)
    mod = np.sin(2 * np.pi * f * t) * 1.4 * np.exp(-t * 5)
    x = np.sin(2 * np.pi * f * t + mod) * np.exp(-t * 1.1) + 0.15 * np.sin(2 * np.pi * f * 14 * t) * np.exp(-t * 30)
    return norm(x * np.minimum(1, t / 0.003))


def one_musicbox(f):
    t = t_of(2.0)
    x = np.sin(2 * np.pi * f * t) * np.exp(-t * 2.2) + 0.4 * np.sin(2 * np.pi * f * 4.02 * t) * np.exp(-t * 5)
    return norm(x * np.minimum(1, t / 0.001))


def one_stab(f):
    t = t_of(0.9)
    x = sum(np.sin(2 * np.pi * f * h * t) / h * np.exp(-t * (4 + h * 0.4)) for h in range(1, 40) if f * h < SR * 0.45)
    x += sum(np.sin(2 * np.pi * f * h * 1.006 * t) / h * np.exp(-t * (4 + h * 0.4)) for h in range(1, 40) if f * h < SR * 0.45)
    return norm(x)


ONESHOT = {
    "808 Bass": dict(group="Bass", env=(0, 127, 0, 70), roots=range(24, 61, 6), fn=one_808),
    "Pluck": dict(group="Pluck", env=(0, 127, 0, 60), roots=range(48, 97, 6), fn=one_pluck),
    "Bell": dict(group="Mallet", env=(0, 127, 0, 110), roots=range(60, 103, 6), fn=one_bell),
    "FM Keys": dict(group="Piano", env=(0, 127, 0, 85), roots=range(36, 97, 6), fn=one_keys),
    "Music Box": dict(group="Mallet", env=(0, 127, 0, 100), roots=range(66, 109, 6), fn=one_musicbox),
    "Brass Stab": dict(group="Brass", env=(0, 127, 0, 50), roots=range(42, 85, 6), fn=one_stab),
}


# ---- Scattah Synths 2 ------------------------------------------------------------------------------------------------

def vowel(fr, peaks):
    return sum(a / (1 + ((fr - c) / bw) ** 2) for c, bw, a in peaks) + 0.02


OOH = ((300, 90, 1.0), (870, 120, 0.35), (2240, 200, 0.12))
EEH = ((280, 80, 1.0), (2250, 160, 0.5), (3000, 220, 0.3))

SUSTAINED2 = {
    "Saw Bass": dict(group="Bass", env=(0, 127, 118, 30), roots=range(24, 61, 6), loop=0.5,
                     partials=lambda f: detuned(saw_partials, f, 14, 3, cutoff=2600) + [(f / 2, 0.55), (f, 0.25)]),
    "Square Bass": dict(group="Bass", env=(0, 127, 120, 30), roots=range(24, 61, 6), loop=0.5,
                        partials=lambda f: square_partials(f, 1400) + [(f / 2, 0.35)]),
    "Vocal Ooh": dict(group="Vocal", env=(45, 127, 118, 100), roots=range(45, 85, 6), loop=0.8,
                      partials=lambda f: [(f * h * (1 + c / 3000), vowel(f * h, OOH) / h ** 0.3 / 3) for c in (-5, 0, 5)
                                          for h in range(1, 40) if f * h < 5000]),
    "Vocal Eeh": dict(group="Vocal", env=(45, 127, 118, 100), roots=range(48, 88, 6), loop=0.8,
                      partials=lambda f: [(f * h * (1 + c / 3000), vowel(f * h, EEH) / h ** 0.3 / 3) for c in (-5, 0, 5)
                                          for h in range(1, 40) if f * h < 6000]),
    "Hollow Pad": dict(group="Pad", env=(70, 127, 112, 115), roots=range(36, 91, 6), loop=0.8,
                       partials=lambda f: [(f * h * (1 + c / 2500), 1 / h) for c in (-7, 0, 7) for h in (1, 3, 5, 7, 9) if f * h < 8000]),
    "Brass Pad": dict(group="Brass", env=(35, 127, 115, 80), roots=range(42, 85, 6), loop=0.8,
                      partials=lambda f: detuned(saw_partials, f, 8, 3, cutoff=2200, slope=1.1)),
    "Sine Lead": dict(group="Lead", env=(2, 127, 124, 40), roots=range(54, 103, 6), loop=0.5,
                      partials=lambda f: [(f, 1.0), (2 * f, 0.08)]),
    "Accordion": dict(group="Organ", env=(12, 127, 122, 40), roots=range(48, 91, 6), loop=0.8,
                      partials=lambda f: square_partials(f, 3500, 0.6) + square_partials(f * 1.004, 3500, 0.6)),
}


def karplus(f, sec, damp=0.996, bright=0.5, buzz=0.0):
    n = int(SR * sec); p = max(2, int(round(SR / f)))
    buf = list(rng_k.uniform(-1, 1, p)); out = np.empty(n); last = 0.0
    for i in range(n):
        j = i % p
        v = buf[j]; out[i] = v
        nv = damp * (bright * v + (1 - bright) * 0.5 * (v + last))
        if buzz and abs(nv) > 0.25: nv = np.sign(nv) * (0.25 + (abs(nv) - 0.25) * (1 - buzz))
        last = v; buf[j] = nv
    return out


rng_k = np.random.default_rng(27)


def one_rhodes(f):
    t = t_of(2.6)
    mod = np.sin(2 * np.pi * f * t) * 0.9 * np.exp(-t * 3)
    tine = 0.25 * np.sin(2 * np.pi * f * 7.0 * t) * np.exp(-t * 18)
    x = np.sin(2 * np.pi * f * t + mod) * np.exp(-t * 0.9) * (1 + 0.15 * np.sin(2 * np.pi * 4.5 * t)) + tine
    return norm(x * np.minimum(1, t / 0.003))


def one_acid(f):
    t = t_of(0.8)
    env = np.exp(-t * 7)
    x = sum(np.sin(2 * np.pi * f * h * t) / h * (1 / (1 + ((f * h) / (300 + 4000 * np.exp(-t * 9))) ** 2))
            * (1 + 3.0 / (1 + (((f * h) - (300 + 4000 * np.exp(-t * 9))) / 120) ** 2)) for h in range(1, 40) if f * h < SR * 0.45)
    return norm(np.tanh(1.8 * x) * env * np.minimum(1, t / 0.002))


def one_guitar(f): return norm(karplus(f, 2.0, 0.997, 0.55) * np.minimum(1, t_of(2.0) / 0.001))
def one_sitar(f): return norm(karplus(f, 2.4, 0.998, 0.7, 0.6))


def one_steel(f):
    t = t_of(1.8)
    x = sum(a * np.sin(2 * np.pi * f * r * t) * np.exp(-t * d) for r, a, d in ((1, 1, 2.2), (2, 0.5, 3), (3.0, 0.35, 4), (4.2, 0.2, 6), (5.4, 0.1, 9)))
    return norm(x * np.minimum(1, t / 0.002))


def one_logdrum(f):
    """the amapiano log drum: a pitched, rubbery thump"""
    t = t_of(1.2)
    ph = 2 * np.pi * np.cumsum(f * (1 + 1.2 * np.exp(-t * 35))) / SR
    x = np.sin(ph) + 0.35 * np.sin(2 * ph) * np.exp(-t * 6) + 0.12 * np.sin(3 * ph) * np.exp(-t * 10)
    return norm(np.tanh(1.6 * x) * np.exp(-t * 3.2) * np.minimum(1, t / 0.0015))


ONESHOT2 = {
    "Rhodes": dict(group="Piano", env=(0, 127, 0, 90), roots=range(36, 97, 6), fn=one_rhodes),
    "Acid Pluck": dict(group="Bass", env=(0, 127, 0, 50), roots=range(30, 73, 6), fn=one_acid),
    "Guitar Pluck": dict(group="Guitar", env=(0, 127, 0, 80), roots=range(40, 89, 6), fn=one_guitar),
    "Sitar": dict(group="Guitar", env=(0, 127, 0, 95), roots=range(48, 89, 6), fn=one_sitar),
    "Steel Drum": dict(group="Mallet", env=(0, 127, 0, 90), roots=range(54, 97, 6), fn=one_steel),
    "Log Drum": dict(group="Bass", env=(0, 127, 0, 70), roots=range(30, 67, 6), fn=one_logdrum),
}


def zones_for(roots):
    roots = list(roots)
    out = []
    for i, r in enumerate(roots):
        lo = 0 if i == 0 else (roots[i - 1] + r) // 2 + 1
        hi = 127 if i == len(roots) - 1 else (r + roots[i + 1]) // 2
        out.append((r, lo, hi))
    return out


def bank_synths(name="Scattah Synths", sustained=None, oneshot=None):
    sustained = SUSTAINED if sustained is None else sustained
    oneshot = ONESHOT if oneshot is None else oneshot
    bank = os.path.join(ROM, name)
    shutil.rmtree(bank, ignore_errors=True); os.makedirs(bank)
    lines = [f"# SPS bank: {name} (made by tools/sounds/make_banks.py, free to use and share)",
             "# folder|group|attack|decay|sustain|release|tone"]
    items = [(k, v, True) for k, v in sustained.items()] + [(k, v, False) for k, v in oneshot.items()]
    items.sort(key=lambda kv: (kv[1]["group"], kv[0]))
    for i, (name, spec, sus) in enumerate(items, 1):
        folder = f"{i:03d} {name}"
        d = os.path.join(bank, folder); os.makedirs(d)
        zl = [f"# file root lo hi loopStart loopEnd  (SPS {name}: {folder})"]
        for z, (root, lo, hi) in enumerate(zones_for(spec["roots"]), 1):
            if sus:
                x, ls, le = periodic(root, spec["partials"](hz(root)), spec["loop"])
            else:
                x = spec["fn"](hz(root)); ls = le = 0
                x[-200:] *= np.linspace(1, 0, 200)
            write(os.path.join(d, f"z{z}.wav"), x)
            zl.append(f"z{z}.wav {root} {lo} {hi} {ls} {le}")
        open(os.path.join(d, "zones.txt"), "w", newline="\r\n").write("\n".join(zl) + "\n")
        a, dc, s, r = spec["env"]
        lines.append(f"{folder}|{spec['group']}|{a}|{dc}|{s}|{r}|127")
        print("  ", folder)
    open(os.path.join(bank, "bank.txt"), "w", newline="\r\n").write("\n".join(lines) + "\n")


# ---- the acoustic bank (VCSL, CC0) --------------------------------------------------------------------------------------

NOTE = {"C": 0, "D": 2, "E": 4, "F": 5, "G": 7, "A": 9, "B": 11}


def note_of(name):
    m = re.search(r"(?<![A-Za-z])([A-G])(#|b)?(-?\d)(?!\d)", name)
    if not m: return None
    v = NOTE[m.group(1)] + (1 if m.group(2) == "#" else -1 if m.group(2) == "b" else 0)
    return v + 12 * (int(m.group(3)) + 1)


ACOUSTIC = [  # (VCSL folder, bank name, group, env, seconds kept, file filter)
    ("Chordophones/Zithers/Upright Piano, Yamaha", "Upright Piano", "Piano", (0, 127, 0, 95), 3.0, r"Upright1_Sus_|_Main_|vl3|f_"),
    ("Idiophones/Struck Idiophones/Vibraphone", "Vibraphone", "Mallet", (0, 127, 0, 120), 3.0, r""),
    ("Idiophones/Struck Idiophones/Marimba", "Marimba", "Mallet", (0, 127, 0, 90), 1.8, r""),
    ("Idiophones/Plucked Idiophones/Kalimba, Tanzania", "Kalimba", "Mallet", (0, 127, 0, 100), 2.0, r""),
    ("Idiophones/Struck Idiophones/Glockenspiel", "Glockenspiel", "Mallet", (0, 127, 0, 120), 2.5, r""),
    ("Idiophones/Struck Idiophones/Xylophone", "Xylophone", "Mallet", (0, 127, 0, 80), 1.4, r""),
    ("Idiophones/Struck Idiophones/Tubular Bells 1", "Tubular Bells", "Mallet", (0, 127, 0, 127), 3.5, r""),
    ("Chordophones/Composite Chordophones/Concert Harp", "Concert Harp", "Strings", (0, 127, 0, 110), 3.0, r""),
    ("Chordophones/Zithers/Harpsichord, Flemish", "Harpsichord", "Piano", (0, 127, 0, 70), 2.5, r""),
    ("Idiophones/Struck Idiophones/Balafon", "Balafon", "Mallet", (0, 127, 0, 80), 1.5, r""),
    ("Chordophones/Zithers/Dan Tranh", "Zither", "Strings", (0, 127, 0, 100), 2.5, r""),
    ("Idiophones/Plucked Idiophones/Mbira dzaVadzimu Nyamaropa, Zimbabwe, Low B", "Mbira", "Mallet", (0, 127, 0, 100), 2.0, r""),
]


def load_any(path):
    import soundfile as sf
    x, sr = sf.read(path, always_2d=True)
    x = x.mean(axis=1)
    if sr != SR:
        from scipy.signal import resample_poly
        from math import gcd
        g = gcd(int(sr), SR); x = resample_poly(x, SR // g, int(sr) // g)
    return x


def pick_files(folder, filt):
    files = [f for f in glob.glob(os.path.join(folder, "**", "*"), recursive=True) if f.lower().endswith((".wav", ".flac"))]
    files = [f for f in files if "release" not in f.lower() and "rel_" not in os.path.basename(f).lower() and "legacy" not in f.lower()]
    by = {}
    for f in files:
        b = os.path.basename(f)
        k = note_of(b)
        if k is None: continue
        # the loudest velocity layer and the first round robin
        vel = 0
        m = re.search(r"vl(\d+)", b) or re.search(r"_v(\d+)", b)
        if m: vel = int(m.group(1))
        m2 = re.search(r"_k?\d*_?(\d+)_(\d+)_rr", b)
        if m2: vel = int(m2.group(2))
        rr = 1
        m3 = re.search(r"rr(\d+)", b)
        if m3: rr = int(m3.group(1))
        pref = (bool(filt) and bool(re.search(filt, b)), vel, -rr)
        if k not in by or pref > by[k][0]: by[k] = (pref, f)
    return {k: v[1] for k, v in sorted(by.items())}


def bank_acoustic(vcsl):
    bank = os.path.join(ROM, "Scattah Acoustic")
    shutil.rmtree(bank, ignore_errors=True); os.makedirs(bank)
    lines = ["# SPS bank: Scattah Acoustic - recorded instruments from VCSL (Versilian Community Sample Library), CC0",
             "# folder|group|attack|decay|sustain|release|tone"]
    i = 0
    for src, name, group, env, secs, filt in ACOUSTIC:
        files = pick_files(os.path.join(vcsl, src), filt)
        if not files:
            print("  (missing)", name); continue
        keys = sorted(files)
        # keep up to 10 zones, spread over the range
        if len(keys) > 10:
            idx = np.linspace(0, len(keys) - 1, 10).round().astype(int)
            keys = sorted(set(keys[j] for j in idx))
        i += 1
        folder = f"{i:03d} {name}"
        d = os.path.join(bank, folder); os.makedirs(d)
        zl = [f"# file root lo hi loopStart loopEnd  (SPS Scattah Acoustic: {name}, from VCSL, CC0)"]
        for z, (root, lo, hi) in enumerate(zones_for(keys), 1):
            x = load_any(files[root])
            # trim the silence before the hit, keep `secs`, fade out
            on = np.argmax(np.abs(x) > 0.02 * np.max(np.abs(x)))
            x = x[max(0, on - 40): max(0, on - 40) + int(secs * 0.7 * SR)]
            fl = min(len(x), int(0.25 * SR)); x[-fl:] *= np.linspace(1, 0, fl)
            write(os.path.join(d, f"z{z}.wav"), norm(x, 0.9))
            zl.append(f"z{z}.wav {root} {lo} {hi} 0 0")
        open(os.path.join(d, "zones.txt"), "w", newline="\r\n").write("\n".join(zl) + "\n")
        a, dc, s, r = env
        lines.append(f"{folder}|{group}|{a}|{dc}|{s}|{r}|127")
        print("  ", folder, len(keys), "zones")
    open(os.path.join(bank, "bank.txt"), "w", newline="\r\n").write("\n".join(lines) + "\n")


if __name__ == "__main__":
    print("Scattah Synths"); bank_synths()
    print("Scattah Synths 2"); bank_synths("Scattah Synths 2", SUSTAINED2, ONESHOT2)
    if len(sys.argv) > 1:
        print("Scattah Acoustic"); bank_acoustic(sys.argv[1])


# ---- a live percussion kit (VCSL, CC0) ---------------------------------------------------------------------------------

PERC = [  # (kit slot, channel name, VCSL folder, file filter)
    ("Kick", "Cajon Bass", "Idiophones/Struck Idiophones/Cajon", r"(?i)bass|low|kick"),
    ("Snare", "Cajon Slap", "Idiophones/Struck Idiophones/Cajon", r"(?i)slap|snare|high|tip"),
    ("Clap", "Frame Drum", "Membranophones/Struck Membranophones/Frame Drum", r""),
    ("Hat", "Shaker", "Idiophones/Struck Idiophones/Shaker, Small", r""),
    ("OpenHat", "Tambourine", "Idiophones/Struck Idiophones/Tambourine 1", r""),
    ("Perc", "Conga", "Membranophones/Struck Membranophones/Conga", r"(?i)open|tone"),
    ("Crash", "Gong", "Idiophones/Struck Idiophones/Gong 1", r""),
    ("Perc2", "Bongo", "Membranophones/Struck Membranophones/Bongos", r""),
    ("Perc3", "Darbuka", "Membranophones/Struck Membranophones/Darbuka", r"(?i)doum|dum|bass"),
    ("Perc4", "Cowbell", "Idiophones/Struck Idiophones/Cowbells", r""),
    ("Perc5", "Claves", "Idiophones/Struck Idiophones/Claves", r""),
    ("Perc6", "Woodblock", "Idiophones/Struck Idiophones/Woodblock", r""),
    ("Perc7", "Triangle", "Idiophones/Struck Idiophones/Triangles", r""),
    ("Perc8", "Guiro", "Idiophones/Struck Idiophones/Guiro", r""),
    ("Perc9", "Agogo", "Idiophones/Struck Idiophones/Agogo Bells", r""),
    ("Timpani", "Timpani", "Membranophones/Struck Membranophones/Timpani 1", r""),
]


def kit_percussion(vcsl):
    kd = os.path.join(ROM, "..", "kits", "Scattah Vol 4 - World Percussion")
    shutil.rmtree(kd, ignore_errors=True); os.makedirs(kd)
    lines = ["# SPS kit: file|channel name|root key (0 = none). Load kit fills the rack with the first 8.",
             "# Recorded percussion from VCSL (Versilian Community Sample Library), CC0."]
    used = set()
    for i, (slot, name, src, filt) in enumerate(PERC, 1):
        files = sorted(f for f in glob.glob(os.path.join(vcsl, src, "**", "*"), recursive=True) if f.lower().endswith((".wav", ".flac")))
        files = [f for f in files if f not in used]
        if not files: print("  (missing)", name); continue
        pref = [f for f in files if filt and re.search(filt, os.path.basename(f))] or files
        # the loudest take of the preferred ones
        best, peak = None, -1
        for f in pref[:24]:
            x = load_any(f); p = float(np.max(np.abs(x)))
            if p > peak: best, peak, bx = f, p, x
        used.add(best)
        on = np.argmax(np.abs(bx) > 0.02 * peak)
        x = bx[max(0, on - 20): max(0, on - 20) + int((2.5 if slot in ("Crash", "Timpani") else 1.0) * SR)]
        fl = min(len(x), int(0.08 * SR)); x[-fl:] *= np.linspace(1, 0, fl)
        fname = f"{i:02d} {slot} - {name}.wav"
        write(os.path.join(kd, fname), norm(x, 0.92))
        lines.append(f"{fname}|{slot}|0")
        print("  ", fname, "<-", os.path.basename(best))
    open(os.path.join(kd, "kit.txt"), "w", newline="\r\n").write("\n".join(lines) + "\n")


if __name__ == "__main__" and len(sys.argv) > 1:
    print("Scattah Vol 4 - World Percussion"); kit_percussion(sys.argv[1])
