#!/usr/bin/env python3
"""Synthesizes SPS's drum kits from scratch (no samples from anywhere): data/SPS/kit and data/SPS/kits/Scattah *.
Every sound is made here by code, so the kits are free to share under SPS's license. Run: python3 tools/sounds/make_kits.py"""
import os, wave, shutil
import numpy as np

SR = 22050
OUT = os.path.join(os.path.dirname(__file__), "..", "..", "data", "PSPFL")


def t_of(sec): return np.arange(int(sec * SR)) / SR


def norm(x, peak=0.95):
    m = np.max(np.abs(x)) or 1.0
    return x / m * peak


def fade(x, ms=4):
    n = min(len(x), int(ms / 1000 * SR))
    x = x.copy(); x[-n:] *= np.linspace(1, 0, n)
    return x


def onepole_lp(x, fc):
    a = np.exp(-2 * np.pi * fc / SR); y = np.empty_like(x); s = 0.0
    for i, v in enumerate(x): s = (1 - a) * v + a * s; y[i] = s
    return y


def hp(x, fc): return x - onepole_lp(x, fc)


def bp(x, lo, hi): return onepole_lp(hp(x, lo), hi)


def drive(x, k): return np.tanh(x * k) / np.tanh(k)


rng = np.random.default_rng(2027)


def noise(n): return rng.standard_normal(n)


# --- voices -------------------------------------------------------------------------------------------------------------

def kick(f0=50, f1=170, sweep=30, decay=7, click=0.25, sec=0.5, dr=1.6):
    t = t_of(sec)
    f = f0 + (f1 - f0) * np.exp(-t * sweep)
    x = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t * decay)
    x += click * hp(noise(len(t)), 2000) * np.exp(-t * 400)
    return fade(norm(drive(x, dr)))


def eight08(f=65.41, sec=1.8, decay=1.7, punch=0.7, dr=2.0, glide=0.0):
    """tuned to C (root key 60 in kit.txt)"""
    t = t_of(sec)
    fr = f * (1 + punch * np.exp(-t * 45)) * (1 + glide * (1 - np.exp(-t * 3)))
    x = np.sin(2 * np.pi * np.cumsum(fr) / SR) * np.exp(-t * decay) * np.minimum(1, t / 0.002)
    return fade(norm(drive(x, dr)), 30)


def snare(tone=190, sec=0.35, ndecay=18, tdecay=28, lo=1200, hi=9000, mix=0.65, crack=0.0):
    t = t_of(sec)
    body = np.sin(2 * np.pi * tone * t * (1 + 0.3 * np.exp(-t * 60))) * np.exp(-t * tdecay)
    n = bp(noise(len(t)), lo, hi) * np.exp(-t * ndecay)
    x = (1 - mix) * body + mix * n * 2.2 + crack * hp(noise(len(t)), 4000) * np.exp(-t * 200)
    return fade(norm(drive(x, 1.3)))


def clap(sec=0.4, bursts=(0, 0.009, 0.019, 0.03), decay=16, lo=900, hi=6000):
    t = t_of(sec); n = bp(noise(len(t)), lo, hi); e = np.zeros(len(t))
    for i, o in enumerate(bursts):
        k = int(o * SR); last = i == len(bursts) - 1
        e[k:] += np.exp(-(t[: len(t) - k]) * (decay if last else 180))
    return fade(norm(n * e))


def metallic(n):
    t = np.arange(n) / SR
    fs = [205.3, 304.4, 369.6, 522.7, 540.0, 800.0]  # the 808's six square waves
    return sum(np.sign(np.sin(2 * np.pi * f * 1.75 * t)) for f in fs) / 6


def hat(sec=0.07, decay=60, lo=7000, metal=0.6):
    t = t_of(sec); n = len(t)
    x = (metal * metallic(n) + (1 - metal) * noise(n))
    x = hp(hp(x, lo), lo) * np.exp(-t * decay)
    return fade(norm(x, 0.8))


def openhat(sec=0.5, decay=6, lo=6500): return hat(sec, decay, lo, 0.7)


def crash(sec=1.6, decay=2.2):
    t = t_of(sec); n = len(t)
    x = hp(0.5 * metallic(n) + noise(n), 4000) * np.exp(-t * decay) * np.minimum(1, t / 0.004)
    return fade(norm(x, 0.8), 50)


def rim(sec=0.12):
    t = t_of(sec)
    x = np.sin(2 * np.pi * 1700 * t) * np.exp(-t * 90) + 0.6 * bp(noise(len(t)), 2000, 8000) * np.exp(-t * 160)
    return fade(norm(x))


def conga(f=320, sec=0.35):
    t = t_of(sec)
    x = np.sin(2 * np.pi * np.cumsum(f * (1 + 0.25 * np.exp(-t * 40))) / SR) * np.exp(-t * 11)
    return fade(norm(x))


def cowbell(sec=0.45):
    t = t_of(sec)
    x = (np.sign(np.sin(2 * np.pi * 562 * t)) + np.sign(np.sin(2 * np.pi * 845 * t))) * 0.5
    x = bp(x, 400, 3500) * (0.65 * np.exp(-t * 30) + 0.35 * np.exp(-t * 6))
    return fade(norm(x))


def shaker(sec=0.16):
    t = t_of(sec); env = np.minimum(1, t / 0.03) * np.exp(-t * 28)
    return fade(norm(hp(noise(len(t)), 5000) * env, 0.75))


def snap(sec=0.15):
    t = t_of(sec)
    x = bp(noise(len(t)), 1800, 7000) * np.exp(-t * 55) + 0.4 * np.sin(2 * np.pi * 2200 * t) * np.exp(-t * 120)
    return fade(norm(x))


def riser(sec=1.6):
    t = t_of(sec); n = len(t); x = noise(n); y = np.empty(n); s = 0.0
    for i in range(n):
        fc = 300 + 7000 * (i / n) ** 2; a = np.exp(-2 * np.pi * fc / SR); s = (1 - a) * x[i] + a * s; y[i] = s
    y += 0.3 * np.sin(2 * np.pi * np.cumsum(200 + 1200 * (t / sec) ** 2) / SR)
    return fade(norm(y * (t / sec) ** 1.5, 0.85), 20)


def impact(sec=1.4):
    t = t_of(sec)
    x = np.sin(2 * np.pi * np.cumsum(38 + 90 * np.exp(-t * 9)) / SR) * np.exp(-t * 2.8)
    x += 0.5 * onepole_lp(noise(len(t)), 1800) * np.exp(-t * 5)
    return fade(norm(drive(x, 1.6)), 40)


def laser(sec=0.35):
    t = t_of(sec)
    x = np.sin(2 * np.pi * np.cumsum(2400 * np.exp(-t * 14) + 120) / SR) * np.exp(-t * 9)
    return fade(norm(x, 0.8))


# --- writing ------------------------------------------------------------------------------------------------------------

def tom(f=140, sec=0.5, decay=7):
    t = t_of(sec)
    ph = 2 * np.pi * np.cumsum(f * (1 + 0.6 * np.exp(-t * 30))) / SR
    return norm(np.sin(ph) * np.exp(-t * decay) + 0.15 * bp(noise(len(t)), 800, 4000) * np.exp(-t * 40))


def woodblock(f=900, sec=0.18):
    t = t_of(sec)
    return norm((np.sin(2 * np.pi * f * t) + 0.5 * np.sin(2 * np.pi * f * 2.7 * t)) * np.exp(-t * 38))


def squeak(sec=0.22):
    """the jersey-club bed squeak: a fast falling-rising chirp with grit"""
    t = t_of(sec)
    f = 1400 + 900 * np.sin(np.pi * t / sec) ** 2
    x = np.sign(np.sin(2 * np.pi * np.cumsum(f) / SR)) * 0.5 + 0.5 * np.sin(2 * np.pi * np.cumsum(f * 1.5) / SR)
    return norm(bp(x, 900, 5000) * np.sin(np.pi * t / sec) ** 0.5)


def vox(peaks, f0=180, sec=0.32, glide=-0.25):
    """a synthetic vocal chant ('hey', 'ah'): a buzz through vowel formants"""
    t = t_of(sec)
    f = f0 * (1 + glide * t / sec)
    ph = np.cumsum(f) / SR
    x = 2 * (ph % 1) - 1
    y = np.zeros_like(x)
    for c, bw, a in peaks:
        lp = onepole_lp(hp(x, c - bw), c + bw)
        y += a * lp
    env = np.minimum(1, t / 0.01) * np.exp(-t * 6)
    return norm(np.tanh(2.0 * y) * env + 0.08 * hp(noise(len(t)), 4000) * np.exp(-t * 40))


def vinyl(sec=1.5):
    t = t_of(sec)
    n = noise(len(t))
    pops = (rng.random(len(t)) > 0.9993) * rng.uniform(-1, 1, len(t)) * 6
    return norm(onepole_lp(hp(n * 0.15 + pops, 800), 6000) * np.minimum(1, t / 0.05) * np.minimum(1, (sec - t) / 0.2))


def logdrum(f=98, sec=0.9):
    t = t_of(sec)
    ph = 2 * np.pi * np.cumsum(f * (1 + 1.2 * np.exp(-t * 35))) / SR
    return norm(np.tanh(1.6 * (np.sin(ph) + 0.35 * np.sin(2 * ph) * np.exp(-t * 6))) * np.exp(-t * 3.2))


HEY = ((700, 160, 1.0), (1700, 200, 0.6), (2600, 250, 0.3))
AH = ((750, 140, 1.0), (1200, 160, 0.5), (2600, 220, 0.25))
OH = ((450, 110, 1.0), (800, 130, 0.45), (2500, 200, 0.15))


def write(path, x):
    pcm = (np.clip(x, -1, 1) * 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes(pcm.tobytes())


def demo(path, sounds, pattern, bpm):
    """a 2-bar loop with the kit: pattern = {name: 32-step string}"""
    step = int(SR * 60 / bpm / 4); n = step * 32 + SR
    out = np.zeros(n)
    for name, steps in pattern.items():
        s = sounds[name]
        for i, c in enumerate(steps):
            if c in "xX":
                g = 1.0 if c == "X" else 0.75
                out[i * step: i * step + len(s)] += s[: n - i * step] * g * (0.55 if "Hat" in name else 0.8)
    write(path, norm(drive(out[: step * 32], 1.2), 0.9))


KITS = {
    "Scattah Vol 1 - Trap": dict(bpm=140, sounds=[
        ("Kick", "Kick", lambda: kick(48, 180, 28, 6.5, 0.3, 0.55, 1.8)),
        ("808", "808", lambda: eight08(65.41, 2.0, 1.4, 0.8, 2.2)),
        ("Snare", "Snare", lambda: snare(200, 0.3, 20, 30, 1500, 9000, 0.7, 0.2)),
        ("Clap", "Clap", lambda: clap()),
        ("Hat", "Hat", lambda: hat(0.06, 70)),
        ("OpenHat", "Open Hat", lambda: openhat()),
        ("Perc", "Rim", lambda: rim()),
        ("Crash", "Crash", lambda: crash()),
        ("Kick2", "Punch Kick", lambda: kick(55, 220, 40, 9, 0.45, 0.35, 2.4)),
        ("808 2", "Glide 808", lambda: eight08(65.41, 2.2, 1.1, 0.5, 3.0, 0.0)),
        ("Snare2", "Crack Snare", lambda: snare(230, 0.25, 26, 40, 2500, 10000, 0.8, 0.5)),
        ("Clap2", "Wide Clap", lambda: clap(0.55, (0, 0.012, 0.024, 0.04), 10)),
        ("Hat2", "Tight Hat", lambda: hat(0.04, 110, 8000)),
        ("OpenHt2", "Sizzle Hat", lambda: openhat(0.8, 3.5, 7500)),
        ("Riser", "Riser", lambda: riser()),
        ("Impact", "Impact", lambda: impact()),
    ], demo={"Kick": "x-------x-x-----x-----x---x--x--", "808": "x-------x-x-----x-----x---x-----",
             "Clap": "--------x---------------x-------", "Hat": "x-x-x-x-x-x-xxx-x-x-x-x-x-x-xxxx"}),
    "Scattah Vol 2 - Drill": dict(bpm=142, sounds=[
        ("Kick", "Kick", lambda: kick(52, 200, 36, 9, 0.35, 0.4, 2.0)),
        ("808", "808", lambda: eight08(65.41, 2.4, 1.0, 0.6, 2.6, 0.0)),
        ("Snare", "Snare", lambda: snare(185, 0.3, 17, 26, 1100, 8000, 0.6, 0.3)),
        ("Clap", "Clap", lambda: clap(0.35, (0, 0.007, 0.015, 0.024), 18)),
        ("Hat", "Hat", lambda: hat(0.05, 90, 7500, 0.75)),
        ("OpenHat", "Open Hat", lambda: openhat(0.45, 7, 7000)),
        ("Perc", "Perc", lambda: conga(420)),
        ("Crash", "Crash", lambda: crash(1.8, 1.8)),
        ("Kick2", "Thud Kick", lambda: kick(45, 150, 22, 6, 0.15, 0.6, 1.5)),
        ("808 2", "Dark 808", lambda: eight08(65.41, 2.6, 0.9, 0.4, 4.0)),
        ("Snare2", "Rim Snare", lambda: snare(320, 0.18, 30, 50, 3000, 9000, 0.5, 0.6)),
        ("Clap2", "Snap", lambda: snap()),
        ("Hat2", "Metal Hat", lambda: hat(0.07, 60, 6000, 0.95)),
        ("OpenHt2", "Long Hat", lambda: openhat(0.9, 3.0, 6500)),
        ("Laser", "Laser", lambda: laser()),
        ("Impact", "Impact", lambda: impact(1.6)),
    ], demo={"Kick": "x------x--x-------x----x--------", "808": "x------x--x-------x----x--------",
             "Snare": "--------x-------------x-----x---", "Hat": "x--x--x-x--x--x-x--x--x-x-x-xxx-"}),
    "Scattah Vol 3 - Boom Bap": dict(bpm=90, sounds=[
        ("Kick", "Kick", lambda: kick(55, 140, 20, 10, 0.5, 0.35, 2.6)),
        ("808", "Sub", lambda: eight08(65.41, 1.2, 2.6, 0.3, 1.4)),
        ("Snare", "Snare", lambda: snare(175, 0.32, 14, 22, 800, 6000, 0.7, 0.15)),
        ("Clap", "Clap", lambda: clap(0.3, (0, 0.01, 0.02), 22, 700, 4500)),
        ("Hat", "Hat", lambda: hat(0.08, 45, 5500, 0.4)),
        ("OpenHat", "Open Hat", lambda: openhat(0.35, 9, 5000)),
        ("Perc", "Cowbell", lambda: cowbell()),
        ("Crash", "Ride", lambda: crash(1.2, 3.0)),
        ("Kick2", "Dusty Kick", lambda: onepole_lp(kick(58, 130, 18, 9, 0.6, 0.4, 3.0), 2500)),
        ("808 2", "Bass Hit", lambda: eight08(65.41, 0.8, 4.0, 0.9, 2.5)),
        ("Snare2", "Fat Snare", lambda: onepole_lp(snare(160, 0.4, 10, 16, 600, 5000, 0.75), 6000)),
        ("Clap2", "Snap", lambda: snap(0.12)),
        ("Hat2", "Shaker", lambda: shaker()),
        ("OpenHt2", "Tambourine", lambda: hp(openhat(0.3, 12, 6000) * 0.9, 3000)),
        ("Conga", "Conga", lambda: conga(260)),
        ("Impact", "Impact", lambda: impact(1.0)),
    ], demo={"Kick": "x-------x-x-----x---------x-----", "Snare": "----x-------x-------x-------x---",
             "Hat": "x-x-x-x-x-x-x-x-x-x-x-x-x-x-x-x-", "Perc": "------------x---------------x---"}),
    "Scattah Vol 5 - Jersey Club": dict(bpm=140, sounds=[
        ("Kick", "Kick", lambda: kick(52, 210, 38, 8, 0.4, 0.35, 2.2)),
        ("808", "808", lambda: eight08(65.41, 1.4, 2.0, 0.7, 2.4)),
        ("Snare", "Snare", lambda: snare(210, 0.25, 22, 36, 1800, 9000, 0.7, 0.4)),
        ("Clap", "Clap", lambda: clap(0.3, (0, 0.008, 0.016, 0.025), 20)),
        ("Hat", "Hat", lambda: hat(0.05, 90, 7500)),
        ("OpenHat", "Open Hat", lambda: openhat(0.35, 8, 7000)),
        ("Perc", "Squeak", lambda: squeak()),
        ("Crash", "Crash", lambda: crash(1.4, 2.4)),
        ("Kick2", "Club Kick", lambda: kick(56, 240, 45, 10, 0.5, 0.28, 2.6)),
        ("Vox", "Hey", lambda: vox(HEY, 200, 0.28)),
        ("Vox2", "Ah", lambda: vox(AH, 170, 0.35, -0.1)),
        ("Clap2", "Snap", lambda: snap(0.12)),
        ("Hat2", "Tight Hat", lambda: hat(0.035, 120, 8500)),
        ("Squeak2", "Bed Squeak", lambda: squeak(0.3)),
        ("Laser", "Laser", lambda: laser()),
        ("Riser", "Riser", lambda: riser(1.2)),
    ], demo={"Kick": "x--x--x-x---x-x-x--x--x-x---x-x-", "Clap": "----x-------x-------x-------x---",
             "Perc": "--x-----------x---x-----------x-", "Hat": "x-x-x-x-x-x-x-x-x-x-x-x-x-x-x-x-"}),
    "Scattah Vol 6 - Afrobeats": dict(bpm=106, sounds=[
        ("Kick", "Kick", lambda: kick(50, 160, 24, 8, 0.35, 0.4, 2.0)),
        ("808", "Log Drum", lambda: logdrum(65.41)),
        ("Snare", "Rim Snare", lambda: snare(330, 0.16, 32, 50, 2500, 9000, 0.5, 0.6)),
        ("Clap", "Clap", lambda: clap(0.35, (0, 0.01, 0.02), 18, 900, 5000)),
        ("Hat", "Shaker", lambda: shaker()),
        ("OpenHat", "Open Hat", lambda: openhat(0.3, 10, 6500)),
        ("Perc", "Woodblock", lambda: woodblock()),
        ("Crash", "Ride", lambda: crash(1.2, 3.2)),
        ("Conga", "Conga Hi", lambda: conga(380)),
        ("Conga2", "Conga Lo", lambda: conga(250)),
        ("Tom", "Talking Tom", lambda: tom(180, 0.4, 6)),
        ("Bell", "Cowbell", lambda: cowbell()),
        ("Rim", "Rim", lambda: rim()),
        ("Block2", "Low Block", lambda: woodblock(600)),
        ("Vox", "Oh", lambda: vox(OH, 160, 0.4, 0.05)),
        ("Impact", "Impact", lambda: impact(1.0)),
    ], demo={"Kick": "x-------x-------x-------x-------", "808": "x-----x---x-x-----x-----x-x-----",
             "Snare": "---x--x----x--x----x--x----x--x-", "Hat": "x-xxx-xxx-xxx-xxx-xxx-xxx-xxx-xx"}),
    "Scattah Vol 7 - R&B": dict(bpm=76, sounds=[
        ("Kick", "Soft Kick", lambda: onepole_lp(kick(50, 130, 18, 7, 0.2, 0.5, 1.4), 3000)),
        ("808", "808", lambda: eight08(65.41, 2.2, 1.2, 0.4, 1.6)),
        ("Snare", "Snare", lambda: snare(190, 0.35, 12, 20, 900, 7000, 0.6, 0.1)),
        ("Clap", "Snap", lambda: snap(0.18)),
        ("Hat", "Hat", lambda: hat(0.07, 55, 6500, 0.5)),
        ("OpenHat", "Open Hat", lambda: openhat(0.4, 7, 6000)),
        ("Perc", "Rim", lambda: rim()),
        ("Crash", "Crash", lambda: crash(1.8, 1.8)),
        ("Kick2", "Deep Kick", lambda: kick(42, 110, 16, 5, 0.1, 0.7, 1.3)),
        ("Clap2", "Finger Snap", lambda: snap(0.1)),
        ("Hat2", "Shaker", lambda: shaker(0.2)),
        ("Tom", "Tom", lambda: tom(120, 0.5, 6)),
        ("Vox", "Ooh", lambda: vox(OH, 220, 0.5, 0.0)),
        ("Vinyl", "Vinyl", lambda: vinyl(1.5)),
        ("Riser", "Riser", lambda: riser(2.0)),
        ("Impact", "Impact", lambda: impact(1.6)),
    ], demo={"Kick": "x---------x-x-----x-------x-----", "Snare": "--------x---------------x-------",
             "Clap": "--------x---------------x-------", "Hat": "x-x-x-x-x-x-x-x-x-x-x-x-x-x-xxx-"}),
    "Scattah Vol 8 - House": dict(bpm=124, sounds=[
        ("Kick", "Kick", lambda: kick(50, 150, 26, 6, 0.3, 0.5, 1.8)),
        ("808", "Sub", lambda: eight08(65.41, 1.0, 3.0, 0.3, 1.3)),
        ("Snare", "Snare", lambda: snare(200, 0.25, 20, 30, 1500, 9000, 0.6, 0.2)),
        ("Clap", "Clap", lambda: clap(0.45, (0, 0.011, 0.022, 0.034), 12)),
        ("Hat", "Closed Hat", lambda: hat(0.05, 80, 8000, 0.7)),
        ("OpenHat", "Open Hat", lambda: openhat(0.45, 6.5, 7500)),
        ("Perc", "Rim", lambda: rim()),
        ("Crash", "Ride", lambda: crash(1.6, 2.6)),
        ("Kick2", "Big Kick", lambda: kick(48, 170, 30, 5, 0.35, 0.6, 2.2)),
        ("Tom", "Tom Hi", lambda: tom(200, 0.35, 8)),
        ("Tom2", "Tom Lo", lambda: tom(130, 0.45, 7)),
        ("Clap2", "Big Clap", lambda: clap(0.6, (0, 0.013, 0.026, 0.04, 0.05), 9)),
        ("Hat2", "Shaker", lambda: shaker()),
        ("Bell", "Cowbell", lambda: cowbell()),
        ("Vox", "Hey", lambda: vox(HEY, 190, 0.3)),
        ("Riser", "Riser", lambda: riser(2.0)),
    ], demo={"Kick": "x---x---x---x---x---x---x---x---", "Clap": "----x-------x-------x-------x---",
             "OpenHat": "--x---x---x---x---x---x---x---x-", "Hat": "x-xxx-xxx-xxx-xxx-xxx-xxx-xxx-xx"}),
    "Scattah Vol 9 - Lo-Fi": dict(bpm=82, sounds=[
        ("Kick", "Dusty Kick", lambda: onepole_lp(kick(55, 120, 18, 9, 0.5, 0.35, 2.8), 2200)),
        ("808", "Warm Sub", lambda: onepole_lp(eight08(65.41, 1.0, 2.6, 0.3, 1.3), 900)),
        ("Snare", "Tape Snare", lambda: onepole_lp(snare(170, 0.35, 12, 20, 700, 5000, 0.7, 0.1), 4500)),
        ("Clap", "Soft Clap", lambda: onepole_lp(clap(0.3, (0, 0.01, 0.02), 20, 700, 4000), 4000)),
        ("Hat", "Soft Hat", lambda: onepole_lp(hat(0.07, 50, 5000, 0.4), 7000)),
        ("OpenHat", "Open Hat", lambda: onepole_lp(openhat(0.3, 10, 5000), 7000)),
        ("Perc", "Rim", lambda: onepole_lp(rim(), 5000)),
        ("Crash", "Vinyl", lambda: vinyl(2.0)),
        ("Kick2", "Thump", lambda: onepole_lp(kick(48, 110, 14, 7, 0.2, 0.5, 2.0), 1600)),
        ("Snare2", "Brush", lambda: onepole_lp(hp(noise(int(0.3 * SR)) * np.exp(-t_of(0.3) * 12), 1500), 5000) * 0.8),
        ("Clap2", "Snap", lambda: onepole_lp(snap(0.12), 5000)),
        ("Hat2", "Shaker", lambda: onepole_lp(shaker(), 6000)),
        ("Block", "Woodblock", lambda: woodblock(800)),
        ("Conga", "Conga", lambda: conga(280)),
        ("Vox", "Ah", lambda: onepole_lp(vox(AH, 160, 0.45, -0.05), 3500)),
        ("Impact", "Tape Stop", lambda: onepole_lp(impact(0.8), 2000)),
    ], demo={"Kick": "x-------x-x-------x-----x-------", "Snare": "--------x---------------x-------",
             "Hat": "x-x-x-x-x-x-x-x-x-x-x-x-x-x-x-x-", "Crash": "x-------------------------------"}),
}


def main():
    kits_dir = os.path.join(OUT, "kits")
    os.makedirs(kits_dir, exist_ok=True)
    for kit, spec in KITS.items():
        d = os.path.join(kits_dir, kit)
        shutil.rmtree(d, ignore_errors=True); os.makedirs(d)
        made = {}
        lines = ["# SPS kit: file|channel name|root key (0 = none). Load kit fills the rack with the first 8.",
                 "# Synthesized by tools/sounds/make_kits.py: free to use and share."]
        for i, (slot, name, fn) in enumerate(spec["sounds"], 1):
            x = fn(); made[slot] = x
            fname = f"{i:02d} {slot} - {name}.wav"
            write(os.path.join(d, fname), x)
            root = 60 if slot.startswith("808") else 0
            lines.append(f"{fname}|{slot}|{root}")
        with open(os.path.join(d, "kit.txt"), "w", newline="\r\n") as f:
            f.write("\n".join(lines) + "\n")
        demo(os.path.join(d, "demo.wav"), made, spec["demo"], spec["bpm"])
        print(kit, len(spec["sounds"]), "sounds")
    # the default kit
    k = os.path.join(OUT, "kit")
    shutil.rmtree(k, ignore_errors=True); os.makedirs(k)
    for fname, fn in (("kick.wav", lambda: kick(48, 180, 28, 6.5, 0.3, 0.55, 1.8)), ("808.wav", lambda: eight08(65.41, 2.0, 1.4, 0.8, 2.2)),
                      ("snare.wav", lambda: snare(200, 0.3, 20, 30, 1500, 9000, 0.7, 0.2)), ("clap.wav", clap),
                      ("hihat.wav", lambda: hat(0.06, 70)), ("perc.wav", rim)):
        write(os.path.join(k, fname), fn())
    print("default kit")


if __name__ == "__main__":
    main()
