#!/usr/bin/env python3
"""The 1.1 sounds: kits "Scattah Vol 10" to "Vol 21" and the banks Scattah Synths 3 and Scattah World.
Everything is synthesized here from scratch, like the 1.0 sounds, and is free to share under SPS's license.
A script of its own, so the 1.0 sounds stay exactly as they were. Run: python3 tools/sounds/make_more.py"""
import os
import numpy as np
import make_kits as K
import make_banks as B
from make_kits import (kick, eight08, snare, clap, hat, openhat, crash, rim, conga, cowbell, shaker, snap, riser, impact, laser, tom,
                       woodblock, squeak, vox, vinyl, logdrum, HEY, AH, OH, onepole_lp, hp, bp, drive, norm, fade, t_of, SR)

K.rng = np.random.default_rng(2028); B.rng = np.random.default_rng(2028)
noise = K.noise


# ---- new voices ----------------------------------------------------------------------------------------------------------

def phonk_bell(f=540, sec=0.5, dr=5.0):
    """the drift-phonk cowbell: two squares, driven hard. Tuned: its low square is a C"""
    t = t_of(sec); f = 523.25
    x = np.sign(np.sin(2 * np.pi * f * t)) * 0.6 + np.sign(np.sin(2 * np.pi * f * 1.48 * t)) * 0.4
    return fade(norm(drive(bp(x, 500, 5000) * np.exp(-t * 7), dr)))


def dist808(sec=1.8, decay=1.3, dr=8.0, tone=2500): return norm(onepole_lp(eight08(65.41, sec, decay, 0.7, dr), tone))


def crush(x, hold=4, bits=6):
    q = 2 ** (bits - 1); return norm(np.round(np.repeat(x[::hold], hold)[:len(x)] * q) / q)


def reverse(x): return fade(norm(x[::-1] * np.minimum(1, np.arange(len(x)) / 200)))


def room(x, sec=0.5, amt=0.35, lo=400, hi=6000):
    """the hit in a room: convolved with a burst of decaying noise"""
    t = t_of(sec); ir = bp(noise(len(t)), lo, hi) * np.exp(-t * 6 / sec); n = len(x) + len(ir)
    wet = np.fft.irfft(np.fft.rfft(x, n) * np.fft.rfft(ir, n), n)
    return fade(norm(np.pad(x, (0, len(ir))) + wet / (np.max(np.abs(wet)) or 1) * amt), 20)


def skin(partials, sec, bend=0.0, slap=0.2, lo=1500, dr=1.2):
    """a hand drum: partials = (hz, amplitude, decay), a pitch bend and the slap of the skin"""
    t = t_of(sec); g = 1 + bend * np.exp(-t * 18)
    x = sum(a * np.sin(2 * np.pi * np.cumsum(f * g) / SR) * np.exp(-t * d) for f, a, d in partials)
    return fade(norm(drive(x + slap * hp(noise(len(t)), lo) * np.exp(-t * 130), dr)))


def tabla_na(f=300): return skin([(f, .5, 9), (f * 2, 1, 7), (f * 3, .6, 10), (f * 4, .3, 14), (f * 5, .2, 18)], .55, 0, .35, 2500)
def tabla_tin(f=300): return skin([(f, 1, 4.5), (f * 2, .35, 7), (f * 3, .12, 12)], .8, 0, .12)
def tabla_te(): return skin([(420, .5, 45), (760, .3, 60)], .14, 0, .8, 1200)
def bayan(f=82, sec=.9, bend=.35):
    t = t_of(sec); fr = f * (1 + bend * np.exp(-((t - .16) / .13) ** 2)) * (1 + .5 * np.exp(-t * 60))
    return fade(norm(drive((np.sin(2 * np.pi * np.cumsum(fr) / SR) + .25 * np.sin(4 * np.pi * np.cumsum(fr) / SR)) * np.exp(-t * 4), 1.5)))
def dhol_lo(f=78): return skin([(f, 1, 7), (f * 1.6, .5, 10), (f * 2.3, .25, 14)], .6, .5, .15, 800, 2.2)
def dhol_hi(f=330): return skin([(f, 1, 22), (f * 1.9, .7, 28), (f * 3.1, .5, 35)], .22, .1, .9, 2500, 2.0)
def daf_dum(f=92): return room(skin([(f, 1, 6), (f * 1.59, .45, 9), (f * 2.14, .25, 12)], .6, .25, .1, 600, 1.4), .3, .12)
def daf_ring(sec=.5, decay=9):
    """the daf's iron rings"""
    t = t_of(sec); x = np.zeros(len(t))
    for k in range(26):
        s = int(abs(K.rng.normal(0, .03)) * SR); f = K.rng.uniform(3500, 9500)
        x[s:] += np.sin(2 * np.pi * f * t[:len(t) - s]) * np.exp(-t[:len(t) - s] * K.rng.uniform(12, 30)) * K.rng.uniform(.4, 1)
    return fade(norm(x * np.exp(-t * decay)))
def daf_tak(): return norm(np.pad(skin([(310, .7, 26), (540, .5, 34), (890, .3, 40)], .2, 0, .8, 1500), (0, int(.2 * SR))) + .45 * daf_ring(.4)[:int(.4 * SR)])
def tombak_tom(f=105): return skin([(f, 1, 8), (f * 1.7, .4, 12), (f * 2.9, .15, 18)], .5, .45, .15, 900, 1.5)
def tombak_tak(): return skin([(520, 1, 30), (980, .7, 38), (1650, .4, 50)], .16, 0, .7, 2500)
def roll(fn, hits=6, gap=.045):
    one = fn(); out = np.zeros(int(hits * gap * SR) + len(one))
    for k in range(hits): s = int(k * gap * SR); out[s:s + len(one)] += one * (.45 + .55 * k / (hits - 1))
    return fade(norm(out))
def break_snare(): return norm(drive(room(snare(215, .28, 17, 22, 900, 9500, .62, .35), .18, .4), 2.2))
def rave_stab(f=130.81, sec=.7):
    t = t_of(sec); x = sum(np.sign(np.sin(2 * np.pi * f * 2 ** (n / 12) * d * t)) for n in (0, 3, 7, 10) for d in (1, 1.007))
    return fade(norm(onepole_lp(x, 3200) * np.exp(-t * 5)))
def siren(sec=1.4):
    t = t_of(sec); f = 700 + 380 * np.sin(2 * np.pi * 2.1 * t); return fade(norm(drive(np.sin(2 * np.pi * np.cumsum(f) / SR), 3) * np.minimum(1, (sec - t) * 4)), 30)
def sweep(sec, f0, f1, up=True, dr=1.0):
    t = t_of(sec); f = f0 * (f1 / f0) ** (t / sec); return fade(norm(drive(np.sin(2 * np.pi * np.cumsum(f) / SR) * ((t / sec) ** 1.2 if up else np.exp(-t * 2.2)), dr)), 10)
def noise_fall(sec=1.6): t = t_of(sec); return fade(norm(bp(noise(len(t)), 800, 7000) * np.exp(-t * 2.4)))
def tape_stop(sec=1.0):
    t = t_of(sec); f = 220 * np.maximum(0, 1 - t / sec) ** 1.4 + 8
    return fade(norm(onepole_lp(np.sign(np.sin(2 * np.pi * np.cumsum(f) / SR)) + .5 * np.sign(np.sin(3 * np.pi * np.cumsum(f) / SR)), 1800)))
def air_horn(sec=1.1):
    t = t_of(sec); e = np.minimum(1, t / .02) * np.minimum(1, (sec - t) * 7)
    x = sum(((f * (1 + .02 * np.exp(-t * 14)) * t) % 1 - .5) for f in (466, 554, 698, 470)); return fade(norm(drive(bp(x, 350, 4500) * e, 3)))
def glitch(sec=.35):
    out = []
    while sum(map(len, out)) < sec * SR:
        n = int(K.rng.uniform(.008, .04) * SR); f = K.rng.uniform(200, 4000)
        out.append(np.sign(np.sin(2 * np.pi * f * np.arange(n) / SR)) * K.rng.choice([0, .6, 1]) if K.rng.random() < .7 else noise(n) * .4)
    return fade(norm(crush(np.concatenate(out)[:int(sec * SR)], 3, 5)))
def heart(sec=.9):
    a = kick(42, 70, 20, 12, 0, .3, 1.3); x = np.zeros(int(sec * SR)); x[:len(a)] += a; s = int(.27 * SR); x[s:s + len(a)] += a * .7; return norm(x)
def guira(sec=.12): return norm(bp(noise(int(sec * SR)), 4500, 10000) * np.exp(-t_of(sec) * 26) * (0.6 + 0.4 * np.sign(np.sin(2 * np.pi * 95 * t_of(sec)))))


KITS = {
    "Scattah Vol 10 - Phonk": (145, [
        ("Kick", "Drift Kick", lambda: kick(52, 230, 40, 7, .5, .4, 4.5)), ("808", "Dirty 808", lambda: dist808()), ("Snare", "Snare", lambda: norm(drive(snare(195, .3, 16, 24, 1000, 8000, .7, .4), 3))),
        ("Clap", "Memphis Clap", lambda: crush(clap(.4, (0, .01, .021), 13, 800, 5000), 2, 7)), ("Hat", "Hat", lambda: hat(.05, 85, 7000)), ("OpenHat", "Open Hat", lambda: openhat(.4, 8, 6500)),
        ("Bell", "Phonk Bell", phonk_bell), ("Crash", "Crash", lambda: crash(1.5, 2.4)), ("Kick2", "Blown Kick", lambda: norm(drive(kick(46, 170, 25, 5, .3, .55, 3), 5))),
        ("808 2", "Long 808", lambda: dist808(2.4, .9, 12, 1800)), ("Bell2", "Soft Bell", lambda: phonk_bell(dr=1.6, sec=.35)), ("Vox", "Tape Hey", lambda: crush(vox(HEY, 120, .35, -.3), 3, 7)),
        ("Hat2", "Tight Hat", lambda: hat(.03, 130, 8000)), ("Tape", "Tape Stop", tape_stop), ("Laser", "Laser", laser), ("Impact", "Impact", lambda: impact(1.5))],
        {"Kick": "x-----x---x-----x-----x---x---x-", "808": "x-----x---x-----x-----x---x-----", "Clap": "----x-------x-------x-------x---", "Hat": "x-x-x-x-x-x-xxx-x-x-x-x-x-x-xxxx", "Bell": "x--x--x-x--x--x-x--x--x-xx--x---"}),
    "Scattah Vol 11 - Plugg": (150, [
        ("Kick", "Soft Kick", lambda: kick(50, 150, 26, 9, .15, .35, 1.3)), ("808", "Round 808", lambda: eight08(65.41, 2.2, 1.1, .4, 1.3)), ("Snare", "Snare", lambda: snare(240, .22, 26, 34, 2000, 9000, .6, .3)),
        ("Clap", "Snap Clap", lambda: norm(clap(.3, (0, .008), 20, 1200, 7000) + np.pad(snap(), (0, int(.3 * SR) - len(snap())))[:int(.3 * SR)] * .6)), ("Hat", "Hat", lambda: hat(.045, 100, 8000, .5)),
        ("OpenHat", "Airy Hat", lambda: openhat(.5, 6, 8000)), ("Perc", "Bubble", lambda: sweep(.12, 300, 1200, False)), ("Crash", "Soft Crash", lambda: onepole_lp(crash(1.8, 2), 6000)),
        ("Rim", "Rim", rim), ("808 2", "Punch 808", lambda: eight08(65.41, 1.8, 1.4, 1.0, 2.2)), ("Snap", "Snap", snap), ("Hat2", "Tick", lambda: hat(.02, 200, 9000)),
        ("Vox", "Ooh", lambda: vox(OH, 260, .4, 0)), ("Bell", "Block Bell", lambda: woodblock(1300, .25)), ("Riser", "Riser", lambda: riser(1.4)), ("Impact", "Impact", lambda: impact(1.2))],
        {"Kick": "x-----x-----x---x-----x---x-----", "808": "x-----x-----x---x-----x---x-----", "Snare": "--------x---------------x-------", "Hat": "x-xxx-x-x-xxx-x-x-xxx-x-xxx-x-xx", "Perc": "---x-------x-------x-------x----"}),
    "Scattah Vol 12 - Rage": (156, [
        ("Kick", "Kick", lambda: kick(50, 250, 45, 8, .5, .38, 3.5)), ("808", "Fuzz 808", lambda: dist808(2.0, 1.1, 14, 3500)), ("Snare", "Crack Snare", lambda: snare(250, .22, 24, 38, 2500, 10000, .75, .7)),
        ("Clap", "Clap", lambda: clap(.4, (0, .007, .015, .026), 14, 1200, 8000)), ("Hat", "Hat", lambda: hat(.04, 110, 8500, .8)), ("OpenHat", "Open Hat", lambda: openhat(.55, 5, 7500)),
        ("Perc", "Zap", lambda: laser(.18)), ("Crash", "Crash", lambda: crash(2, 1.6)), ("Kick2", "Stomp", lambda: room(kick(45, 160, 22, 6, .4, .4, 3), .3, .3)),
        ("808 2", "Growl 808", lambda: crush(dist808(1.8, 1.2, 9, 4000), 2, 6)), ("Snare2", "Trash Snare", lambda: crush(snare(210, .28, 16, 30, 1200, 9000, .8, .5), 3, 6)), ("Siren", "Siren", siren),
        ("Vox", "Shout", lambda: norm(drive(vox(HEY, 230, .3, -.1), 3))), ("Glitch", "Glitch", glitch), ("Riser", "Riser", lambda: sweep(1.6, 120, 2400, True, 4)), ("Impact", "Big Impact", lambda: room(impact(1.5), .7, .4, 100, 3000))],
        {"Kick": "x---x---x-x---x-x---x---x-x---x-", "808": "x-------x-x-----x-------x-x-----", "Clap": "----x-------x-------x-------x---", "Hat": "xxxxx-x-x-x-xxxxx-x-x-x-xxx-xxxx", "Perc": "--------------x---------------x-"}),
    "Scattah Vol 13 - UK Garage": (132, [
        ("Kick", "Garage Kick", lambda: kick(54, 190, 38, 11, .45, .3, 2)), ("808", "Organ Sub", lambda: eight08(65.41, .7, 3.5, .1, 1.8)), ("Snare", "Tight Snare", lambda: snare(260, .18, 28, 40, 1800, 9500, .6, .5)),
        ("Clap", "Clap", lambda: room(clap(.25, (0, .009, .018), 22), .25, .3)), ("Hat", "Skippy Hat", lambda: hat(.04, 95, 7800)), ("OpenHat", "Open Hat", lambda: openhat(.28, 11, 7500)),
        ("Perc", "Block", lambda: woodblock(1100, .12)), ("Crash", "Ride", lambda: crash(1.2, 3)), ("Kick2", "Bouncy Kick", lambda: kick(58, 210, 34, 14, .3, .24, 1.8)), ("Rim", "Rim", rim),
        ("Shaker", "Shaker", shaker), ("Stab", "Chord Stab", rave_stab), ("Vox", "Chop Ah", lambda: vox(AH, 320, .18, .15)), ("Vox2", "Chop Eh", lambda: vox(HEY, 380, .16, -.1)),
        ("Sweep", "Sweep", noise_fall), ("Impact", "Impact", lambda: impact(1))],
        {"Kick": "x---------x-----x---------x--x--", "Snare": "----x-------x-------x-------x---", "Hat": "--x-x-xx--x-x-x---x-x-xx--x-xx-x", "OpenHat": "--x-------x-------x-------x-----", "Perc": "-------x------x--------x-----x--", "808": "x--x------x--x--x--x------x-----"}),
    "Scattah Vol 14 - Amapiano": (112, [
        ("Kick", "Kick", lambda: kick(50, 130, 24, 9, .2, .38, 1.4)), ("808", "Log Drum", lambda: logdrum(65.41, 1.0)), ("Snare", "Rim Snare", lambda: snare(340, .15, 34, 50, 2500, 9000, .45, .5)),
        ("Clap", "Clap", lambda: clap(.3, (0, .01), 20, 1000, 6000)), ("Hat", "Shaker", lambda: shaker(.13)), ("OpenHat", "Open Hat", lambda: openhat(.3, 10, 7000)), ("Perc", "Conga", lambda: conga(330)),
        ("Crash", "Ride", lambda: crash(1.3, 2.8)), ("808 2", "Hard Log", lambda: norm(drive(logdrum(65.41, .8), 3))), ("808 3", "Deep Log", lambda: norm(onepole_lp(logdrum(65.41, 1.4), 500))),
        ("Conga2", "Conga Lo", lambda: conga(220)), ("Block", "Woodblock", lambda: woodblock(850)), ("Whistle", "Whistle", lambda: norm(sweep(.45, 1900, 2300, False) * (1 + .5 * np.sin(2 * np.pi * 28 * t_of(.45))))),
        ("Vox", "Yebo", lambda: vox(OH, 150, .35, .2)), ("Tom", "Tom", lambda: tom(150, .4, 7)), ("Sweep", "Sweep", noise_fall)],
        {"Kick": "x---x---x---x---x---x---x---x---", "808": "---x--x---x--x-x---x--x-x---x-x-", "Hat": "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", "Snare": "---x---x---x---x---x---x---x--xx", "Perc": "------x-------xx------x------x--"}),
    "Scattah Vol 15 - Reggaeton": (94, [
        ("Kick", "Dembow Kick", lambda: kick(55, 190, 32, 9, .4, .35, 2.4)), ("808", "808", lambda: eight08(65.41, 1.5, 1.8, .5, 2)), ("Snare", "Dembow Snare", lambda: snare(280, .2, 24, 34, 1800, 9000, .6, .5)),
        ("Clap", "Clap", clap), ("Hat", "Guira", guira), ("OpenHat", "Open Hat", lambda: openhat(.35, 8)), ("Perc", "Timbal", lambda: skin([(430, 1, 11), (760, .6, 14), (1230, .4, 18)], .35, 0, .3)),
        ("Crash", "Crash", crash), ("Snare2", "Rim Snare", lambda: snare(400, .13, 36, 60, 3000, 10000, .4, .7)), ("Conga", "Conga", conga), ("Bongo", "Bongo", lambda: conga(520, .22)), ("Bell", "Cowbell", cowbell),
        ("Vox", "Eh", lambda: vox(HEY, 170, .22)), ("Horn", "Air Horn", air_horn), ("Riser", "Riser", riser), ("Impact", "Impact", impact)],
        {"Kick": "x---x---x---x---x---x---x---x---", "Snare": "---x--x----x--x----x--x----x--x-", "Hat": "x-x-x-x-x-x-x-x-x-x-x-x-x-x-x-x-", "808": "x-----x-x-----x-x-----x-x---x---", "Perc": "--------------x-----------x-x-xx"}),
    "Scattah Vol 16 - Drum & Bass": (174, [
        ("Kick", "Break Kick", lambda: room(kick(62, 180, 30, 13, .6, .22, 2.6), .12, .25)), ("808", "Reese Hit", lambda: norm(drive(onepole_lp(sum(((f * t_of(1.2)) % 1 - .5) for f in (65.41, 66.0, 64.9)), 700) * np.exp(-t_of(1.2) * 1.4), 2.5))),
        ("Snare", "Break Snare", break_snare), ("Clap", "Clap", lambda: clap(.25, (0, .008), 24)), ("Hat", "Hat", lambda: hat(.05, 70, 6000, .8)), ("OpenHat", "Open Hat", lambda: openhat(.3, 9, 6000)),
        ("Ghost", "Ghost Snare", lambda: onepole_lp(break_snare(), 3500) * .45), ("Crash", "Crash", lambda: crash(2, 1.8)), ("Kick2", "Neuro Kick", lambda: kick(50, 300, 60, 11, .5, .26, 4)),
        ("Snare2", "Neuro Snare", lambda: norm(drive(snare(200, .3, 15, 17, 1500, 10000, .6, .6), 3))), ("Ride", "Ride", lambda: crash(.8, 5)), ("Shaker", "Shaker", shaker), ("Stab", "Rave Stab", rave_stab),
        ("Siren", "Siren", siren), ("Riser", "Riser", riser), ("Impact", "Sub Drop", lambda: sweep(1.8, 140, 32, False, 1.5))],
        {"Kick": "x---------x-----x---------x-----", "Snare": "----x-------x-------x-------x---", "Ghost": "-------x-x-----x-------x-x-----x", "Hat": "x-x-x-x-x-x-x-x-x-x-x-x-x-x-x-x-", "808": "x-----x-----x---x-----x---x-----"}),
    "Scattah Vol 17 - Hyperpop": (160, [
        ("Kick", "Clip Kick", lambda: norm(np.clip(kick(55, 320, 55, 8, .5, .32, 3) * 3, -1, 1))), ("808", "Bright 808", lambda: dist808(1.6, 1.3, 20, 6000)), ("Snare", "Pop Snare", lambda: norm(np.clip(snare(300, .22, 22, 30, 2500, 10000, .7, .8) * 2.5, -1, 1))),
        ("Clap", "Wide Clap", lambda: room(clap(.3), .3, .5)), ("Hat", "Digital Hat", lambda: crush(hat(.05, 80, 7000), 2, 4)), ("OpenHat", "Bit Hat", lambda: crush(openhat(.35, 7), 2, 4)), ("Perc", "Bubble", lambda: sweep(.1, 500, 3200, False)),
        ("Crash", "Glass", lambda: norm(sum(np.sin(2 * np.pi * f * t_of(1.2)) * np.exp(-t_of(1.2) * d) for f, d in ((2100, 4), (3170, 6), (4410, 7), (6230, 9), (7890, 12))) + .3 * hp(noise(int(1.2 * SR)), 5000) * np.exp(-t_of(1.2) * 25))),
        ("Coin", "Coin", lambda: norm(np.concatenate([np.sign(np.sin(2 * np.pi * 988 * t_of(.07))), np.sign(np.sin(2 * np.pi * 1319 * t_of(.35))) * np.exp(-t_of(.35) * 9)]))), ("Glitch", "Glitch", glitch),
        ("Glitch2", "Glitch 2", lambda: glitch(.2)), ("Vox", "Chip Ah", lambda: crush(vox(AH, 420, .25, .2), 2, 5)), ("Laser", "Laser", laser), ("Zap", "Zap", lambda: sweep(.2, 5000, 90, False, 3)),
        ("Riser", "Riser", lambda: sweep(1.5, 200, 6000, True, 3)), ("Impact", "Impact", impact)],
        {"Kick": "x---x---x---x-x-x---x---x---x-xx", "Snare": "----x-------x-------x-------x---", "Hat": "x-xxx-xxx-xxx-xxx-xxx-xxx-xxxxxx", "Perc": "--x---x-x-----x---x---x-x---x-x-", "808": "x---x---x---x-x-x---x---x---x-x-", "Coin": "x---------------x---------------"}),
    "Scattah Vol 18 - Dhol & Tabla": (98, [
        ("Kick", "Dhol Low", dhol_lo), ("808", "Bayan Ge", lambda: bayan(65.41)), ("Snare", "Dhol High", dhol_hi), ("Clap", "Clap", clap), ("Hat", "Tabla Te", tabla_te), ("OpenHat", "Ghungroo", lambda: daf_ring(.5, 7)),
        ("Perc", "Tabla Na", tabla_na), ("Crash", "Manjira", lambda: norm(sum(np.sin(2 * np.pi * f * t_of(1.4)) * np.exp(-t_of(1.4) * 3.5) for f in (2790, 2822, 5340, 7410)))), ("Tin", "Tabla Tin", tabla_tin),
        ("Ge", "Bayan Bend", lambda: bayan(75, 1.1, .7)), ("Ka", "Bayan Ka", lambda: skin([(190, 1, 40), (330, .5, 50)], .15, 0, .5, 900)), ("Roll", "Dhol Roll", lambda: roll(dhol_hi)), ("Dholak", "Dholak", lambda: skin([(210, 1, 12), (365, .5, 16)], .35, .35, .3)),
        ("Vox", "Hoi", lambda: vox(OH, 190, .3, .3)), ("Tumbi", "Tumbi Hit", lambda: string(523.25, 1.0, 6, 24, .13, .0008)), ("Impact", "Big Dhol", lambda: room(dhol_lo(62), .6, .4, 100, 3000))],
        {"Kick": "x-----x-x-x-----x-----x-x-x-----", "Snare": "x-xx--x-x-xx--x-x-xx--x-x-xx-xxx", "Perc": "--x---x-----x-x---x---x-----x-x-", "808": "x-------x-------x-------x---x---", "Hat": "---x-x-----x-x-----x-x-----x-x--"}),
    "Scattah Vol 19 - Daf & Tombak": (120, [
        ("Kick", "Daf Dum", daf_dum), ("808", "Low Dum", lambda: norm(drive(skin([(65.41, 1, 3.2), (104, .25, 7)], 1.3, .3, .05, 500), 1.6))), ("Snare", "Tombak Tak", tombak_tak), ("Clap", "Clap", lambda: room(clap(.3), .3, .3)),
        ("Hat", "Finger Snap", lambda: skin([(1250, 1, 60), (2300, .5, 70)], .09, 0, .6, 3000)), ("OpenHat", "Daf Rings", daf_ring), ("Perc", "Daf Tak", daf_tak), ("Crash", "Ring Shake", lambda: roll(lambda: daf_ring(.3, 14), 7, .06)),
        ("Tom", "Tombak Tom", tombak_tom), ("Tom2", "Tombak Deep", lambda: tombak_tom(82)), ("Roll", "Riz Roll", lambda: roll(tombak_tak, 9, .033)), ("Slap", "Daf Slap", lambda: skin([(260, .8, 20), (470, .6, 26), (800, .5, 34)], .25, 0, 1, 1000, 2)),
        ("Dayereh", "Dayereh", lambda: norm(skin([(180, 1, 13), (300, .5, 18)], .4, .2, .3) + .3 * daf_ring(.4, 12))), ("Zang", "Zang", lambda: norm(sum(np.sin(2 * np.pi * f * t_of(.9)) * np.exp(-t_of(.9) * 6) for f in (3120, 4790, 6630)))),
        ("Vox", "Hey", lambda: vox(HEY, 180, .3)), ("Impact", "Big Daf", lambda: room(daf_dum(70), .7, .4, 100, 3000))],
        {"Kick": "x-----x-----x---x-----x-----x---", "Perc": "---x-----x--------xx-----x----x-", "OpenHat": "------x-----------x-----x-------", "Snare": "--x-x---x-x---x---x-x---x-x-x-xx", "Hat": "-x---x-x---x-x-x-x---x-x---x-x-x", "808": "x-----------x---x-----------x---"}),
    "Scattah Vol 20 - Toronto Dark": (132, [
        ("Kick", "Muted Kick", lambda: onepole_lp(kick(47, 140, 24, 7, .2, .5, 1.8), 2500)), ("808", "Night 808", lambda: onepole_lp(eight08(65.41, 2.6, .8, .35, 1.8), 900)), ("Snare", "Late Snare", lambda: room(snare(180, .28, 16, 24, 900, 7000, .6, .2), .5, .35)),
        ("Clap", "Cold Snap", lambda: room(snap(.15), .5, .35)), ("Hat", "Muffled Hat", lambda: onepole_lp(hat(.06, 70, 6000), 7000)), ("OpenHat", "Open Hat", lambda: onepole_lp(openhat(.5, 6), 7000)), ("Perc", "Far Rim", lambda: room(rim(), .6, .5)),
        ("Crash", "Dark Crash", lambda: onepole_lp(crash(2, 1.6), 4500)), ("Kick2", "Heartbeat", heart), ("808 2", "Glide 808", lambda: eight08(65.41, 2.4, .9, .3, 2.6)), ("Snare2", "Underwater Snare", lambda: norm(onepole_lp(snare(170, .35, 12, 18, 600, 5000, .7), 1500))),
        ("Hat2", "Shaker", lambda: onepole_lp(shaker(), 6000)), ("Vox", "Far Ooh", lambda: room(vox(OH, 210, .5, -.05), .8, .7, 200, 2500)), ("Vinyl", "Rain", lambda: norm(onepole_lp(vinyl(2), 5000))), ("Rev", "Reverse Snare", lambda: reverse(room(snare(), .5, .6))), ("Impact", "Deep Impact", lambda: onepole_lp(impact(1.8), 1500))],
        {"Kick": "x---------x-----x-----x---------", "808": "x---------x-----x-----x---------", "Clap": "--------x---------------x-------", "Hat": "x-x-x-x-x-xxx-x-x-x-x-x-x-x-xxx-", "Perc": "------x-------------x---------x-", "Vinyl": "x-------------------------------"}),
    "Scattah Vol 21 - FX & Transitions": (128, [
        ("Riser", "Noise Riser", lambda: riser(2)), ("Riser2", "Tone Riser", lambda: sweep(2, 110, 1760, True, 2)), ("Riser3", "Fast Riser", lambda: sweep(.8, 220, 3520, True, 2)), ("Fall", "Noise Fall", noise_fall),
        ("Drop", "Sub Drop", lambda: sweep(2, 150, 30, False, 1.5)), ("Impact", "Impact", lambda: room(impact(1.5), .8, .5, 80, 4000)), ("Boom", "Deep Boom", lambda: onepole_lp(impact(2), 700)), ("Tape", "Tape Stop", tape_stop),
        ("RevCrsh", "Reverse Crash", lambda: reverse(crash(1.8, 2))), ("RevClap", "Reverse Clap", lambda: reverse(room(clap(), .5, .6))), ("Siren", "Siren", siren), ("Horn", "Air Horn", air_horn), ("Laser", "Laser", laser),
        ("Zap", "Zap", lambda: sweep(.25, 6000, 60, False, 3)), ("Glitch", "Glitch Run", lambda: glitch(.8)), ("Heart", "Heartbeat", heart)],
        {"Riser": "x-------------------------------", "Impact": "----------------x---------------", "Glitch": "------------x-----------x-------", "Zap": "--------x-------------------x---"}),
}


# ---- strings by harmonics: always exactly in tune, unlike a delay line at 22 kHz ------------------------------------------

def string(f, sec, d0=2.0, bright=20, pos=.2, inh=.0002, dh=.35, pairs=0.0, pick=.15):
    """a plucked or struck string: pos = where it is plucked, bright = how many harmonics matter, d0/dh = how fast they die"""
    t = np.arange(int(sec * SR)) / SR; x = np.zeros(len(t))
    for h in range(1, 60):
        fr = f * h * np.sqrt(1 + inh * h * h)
        if fr > SR * .45: break
        a = abs(np.sin(np.pi * h * pos)) / h ** .8 * np.exp(-h / bright); d = d0 * (1 + dh * (h - 1))
        x += a * np.sin(2 * np.pi * fr * t + h) * np.exp(-t * d)
        if pairs: x += .8 * a * np.sin(2 * np.pi * fr * (1 + pairs) * t + 2 * h) * np.exp(-t * d * .9)
    n = B.rng.standard_normal(len(t)); n -= B.onepole(n, 1800)
    x = x / np.max(np.abs(x)) + pick * n * np.exp(-t * 220)
    return norm(x * np.minimum(1, t / .0008))


def body(x, peaks):
    """the wooden body: a few resonances on top"""
    X = np.fft.rfft(x); fr = np.fft.rfftfreq(len(x), 1 / SR)
    return norm(np.fft.irfft(X * (.5 + sum(a / (1 + ((fr - c) / bw) ** 2) for c, bw, a in peaks)), len(x)), .9)


def air(f, lo, hi, amt, n=60): return [(B.rng.uniform(lo, hi), amt * B.rng.uniform(.3, 1)) for _ in range(n)]
def reed(f, peaks, slope=.55, top=6500): return [(f * h, B.vowel(f * h, peaks) / h ** slope) for h in range(1, 50) if f * h < top]
def chorus(p, cents=(-5, 0, 5)): return [(fr * 2 ** (c / 1200), a) for c in cents for fr, a in p]


W_SUS = {
    "Ney": dict(group="Wind", env=(22, 127, 120, 60), roots=range(55, 90, 6), loop=.9, partials=lambda f: [(f, 1), (2 * f, .5), (3 * f, .32), (4 * f, .1), (5 * f, .06)] + air(f, 1200, 5000, .022)),
    "Duduk": dict(group="Wind", env=(26, 127, 120, 70), roots=range(48, 85, 6), loop=.8, partials=lambda f: reed(f, ((480, 220, 1), (1150, 200, .5), (2500, 300, .1)), .7, 4500) + air(f, 900, 3000, .008)),
    "Bansuri": dict(group="Wind", env=(20, 127, 122, 60), roots=range(60, 91, 6), loop=.8, partials=lambda f: [(f, 1), (2 * f, .3), (3 * f, .12), (4 * f, .04)] + air(f, 2000, 6000, .012)),
    "Sarangi": dict(group="Strings", env=(20, 127, 120, 60), roots=range(48, 85, 6), loop=.9, partials=lambda f: chorus(reed(f, ((620, 180, 1), (1350, 220, .9), (2900, 400, .5)), .45), (-4, 0, 3))),
    "Kamancheh": dict(group="Strings", env=(24, 127, 118, 65), roots=range(52, 90, 6), loop=.9, partials=lambda f: chorus(reed(f, ((420, 150, 1), (900, 180, .7), (2200, 350, .6), (3600, 500, .3)), .6), (-3, 2)) + air(f, 2500, 6000, .008)),
    "Harmonium": dict(group="Organ", env=(10, 127, 124, 35), roots=range(43, 86, 6), loop=.9, partials=lambda f: chorus(reed(f, ((700, 500, 1), (1800, 700, .6), (3200, 900, .3)), .75), (-3, 3)) + [(f / 2, .25)]),
    "Tanpura Drone": dict(group="Strings", env=(40, 127, 122, 110), roots=range(36, 67, 6), loop=1.2, partials=lambda f: chorus([(f * h, .9 / h ** .5 * (.4 + .6 * np.cos(h * .9) ** 2)) for h in range(1, 28) if f * h < 6000], (-3, 0, 2)) + [(f * 1.5, .5), (f * 3, .3)]),
    "Throat Drone": dict(group="Vocal", env=(50, 127, 122, 100), roots=range(33, 58, 6), loop=1.0, partials=lambda f: chorus(reed(f, ((420, 90, 1), (1500, 70, 1.3), (2700, 200, .2)), .35, 5000), (-3, 3))),
}
W_ONE = {
    "Santoor": dict(group="Mallet", env=(0, 127, 0, 110), roots=range(48, 97, 6), fn=lambda f: string(f, 2.4, 1.5, 16, .11, .00012, .22, .0022, .25)),
    "Setar": dict(group="Guitar", env=(0, 127, 0, 90), roots=range(43, 86, 6), fn=lambda f: body(string(f, 1.9, 1.9, 26, .08, .0001, .16, .0012, .2), ((500, 200, .8), (1900, 500, .9)))),
    "Tar": dict(group="Guitar", env=(0, 127, 0, 85), roots=range(43, 86, 6), fn=lambda f: body(string(f, 1.6, 2.4, 22, .1, .00015, .2, .0016, .35), ((650, 180, 1.6), (1250, 250, 1.1)))),
    "Oud": dict(group="Guitar", env=(0, 127, 0, 85), roots=range(36, 79, 6), fn=lambda f: body(string(f, 1.7, 2.2, 9, .22, .0001, .4, .001, .15), ((180, 90, 1), (400, 160, .7)))),
    "Rubab": dict(group="Guitar", env=(0, 127, 0, 80), roots=range(43, 80, 6), fn=lambda f: body(string(f, 1.4, 3.2, 15, .14, .0002, .25, 0, .4), ((320, 110, 1.4), (780, 160, 1.2)))),
    "Saz": dict(group="Guitar", env=(0, 127, 0, 90), roots=range(43, 86, 6), fn=lambda f: string(f, 1.8, 1.8, 30, .07, .0001, .15, .003, .25)),
    "Tumbi": dict(group="Pluck", env=(0, 127, 0, 60), roots=range(55, 92, 6), fn=lambda f: string(f, 1.0, 5, 30, .1, .0006, .12, 0, .5)),
    "Kora": dict(group="Strings", env=(0, 127, 0, 100), roots=range(41, 90, 6), fn=lambda f: body(string(f, 2.2, 1.7, 10, .3, .0001, .45, 0, .15), ((260, 120, .7),))),
    "Koto": dict(group="Strings", env=(0, 127, 0, 100), roots=range(43, 92, 6), fn=lambda f: string(f, 2.2, 1.6, 18, .16, .0002, .3, 0, .3)),
}


def one_fmbass(f):
    t = B.t_of(1.3); m = np.sin(2 * np.pi * f * t) * 3.2 * np.exp(-t * 7); return norm(np.tanh(1.5 * np.sin(2 * np.pi * f * t + m)) * np.exp(-t * 2) * np.minimum(1, t / .002))
def one_plugbell(f):
    t = B.t_of(2.2); m = np.sin(2 * np.pi * f * 2 * t) * 1.3 * np.exp(-t * 4)
    return norm((np.sin(2 * np.pi * f * t + m) + .35 * np.sin(2 * np.pi * f * 5.01 * t) * np.exp(-t * 7)) * np.exp(-t * 1.9) * (1 + .12 * np.sin(2 * np.pi * 5.5 * t)) * np.minimum(1, t / .002))
def one_epiano(f):
    t = B.t_of(2.4); m = np.sin(2 * np.pi * f * 14 * t) * .5 * np.exp(-t * 9)
    return norm((np.sin(2 * np.pi * f * t + m) + .5 * np.sin(2 * np.pi * f * 1.003 * t) + .2 * np.sin(4 * np.pi * f * t) * np.exp(-t * 3)) * np.exp(-t * 1.2) * np.minimum(1, t / .003))
def one_orch(f):
    t = B.t_of(1.1); x = sum(np.sin(2 * np.pi * f * r * h * d * t) / h * np.exp(-t * (2.6 + h * .25)) for r in (.5, 1, 2) for d in (.997, 1.004) for h in range(1, 24) if f * r * h < SR * .45)
    n = B.rng.standard_normal(len(t)); return norm(norm(x) + .25 * (n - B.onepole(n, 1500)) * np.exp(-t * 60))
def one_cowbell(f):
    t = B.t_of(.7); x = np.sign(np.sin(2 * np.pi * f * t)) * .6 + np.sign(np.sin(2 * np.pi * f * 1.48 * t)) * .4; return norm(np.tanh(3 * B.onepole(x, 5000)) * np.exp(-t * 6))
def one_piano(f):
    return norm(string(f, 2.6, 1.0 + f / 900, 14 if f < 500 else 8, .12, .0004, .3, .0007, .12))
def one_kick808(f):
    t = B.t_of(1.8); return norm(np.tanh(6 * np.sin(2 * np.pi * np.cumsum(f * (1 + .9 * np.exp(-t * 45))) / SR)) * np.exp(-t * 1.5) * np.minimum(1, t / .002))
def one_harppluck(f):
    t = B.t_of(1.6); x = sum(np.sin(2 * np.pi * f * h * t * d) / h ** 1.4 * np.exp(-t * (2.5 + h)) for h in range(1, 12) for d in (1, 1.005) if f * h < SR * .45); return norm(x * np.minimum(1, t / .002))


S3_SUS = {
    "Rage Lead": dict(group="Lead", env=(0, 127, 120, 45), roots=range(48, 97, 6), loop=.8, partials=lambda f: B.detuned(B.saw_partials, f, 22, 5, cutoff=9000) + [(fr, a * .5) for fr, a in B.square_partials(f * 2, 9000)]),
    "Trance Lead": dict(group="Lead", env=(0, 127, 118, 65), roots=range(48, 97, 6), loop=.8, partials=lambda f: B.detuned(B.saw_partials, f, 45, 11, cutoff=11000)),
    "Whistle Lead": dict(group="Lead", env=(4, 127, 124, 40), roots=range(60, 103, 6), loop=.6, partials=lambda f: [(f, 1), (2 * f, .12), (3 * f, .03)] + air(f, 3000, 7000, .006)),
    "Hyper Saw": dict(group="Lead", env=(0, 127, 120, 40), roots=range(48, 97, 6), loop=.8, partials=lambda f: B.detuned(B.saw_partials, f, 60, 7, cutoff=11000) + [(fr, a * .7) for fr, a in B.detuned(B.saw_partials, f * 2, 30, 3, cutoff=11000)]),
    "Dark Choir": dict(group="Vocal", env=(60, 127, 118, 110), roots=range(40, 77, 6), loop=1.0, partials=lambda f: chorus(reed(f, ((380, 110, 1), (850, 130, .5), (2400, 220, .08)), .4, 4000), (-9, -3, 4, 9))),
    "Air Choir": dict(group="Vocal", env=(55, 127, 118, 110), roots=range(48, 91, 6), loop=1.0, partials=lambda f: chorus(reed(f, ((650, 140, 1), (1100, 150, .5), (2700, 250, .3)), .4, 6000), (-8, 0, 8)) + air(f, 3000, 8000, .012)),
    "Night Pad": dict(group="Pad", env=(75, 127, 116, 120), roots=range(36, 85, 6), loop=1.0, partials=lambda f: B.detuned(B.saw_partials, f, 16, 5, cutoff=700, slope=1.6) + [(f / 2, .4), (f * 1.5, .1)]),
    "Shimmer Pad": dict(group="Pad", env=(80, 127, 114, 122), roots=range(48, 91, 6), loop=1.0, partials=lambda f: chorus([(f, 1), (2 * f, .5), (4 * f, .35), (6 * f, .2), (8 * f, .15)], (-7, 0, 7)) + air(f, 5000, 9000, .008)),
    "Tape Strings": dict(group="Strings", env=(40, 127, 116, 95), roots=range(43, 92, 6), loop=1.0, partials=lambda f: chorus([(fr, a) for fr, a in B.saw_partials(f, 1800, 1, 1.4)], (-14, -5, 4, 12))),
    "Growl Bass": dict(group="Bass", env=(0, 127, 122, 25), roots=range(24, 61, 6), loop=.8, partials=lambda f: chorus(reed(f, ((250, 160, 1), (900, 120, 1.2), (2100, 250, .6)), .3, 6000), (-8, 0, 8)) + [(f, .7)]),
    "Dub Bass": dict(group="Bass", env=(0, 127, 124, 30), roots=range(24, 61, 6), loop=.6, partials=lambda f: [(f, 1), (2 * f, .3), (3 * f, .22), (5 * f, .06)]),
}
S3_ONE = {
    "FM Bass": dict(group="Bass", env=(0, 127, 0, 50), roots=range(24, 67, 6), fn=one_fmbass),
    "Hard 808": dict(group="Bass", env=(0, 127, 0, 70), roots=range(24, 61, 6), fn=one_kick808),
    "Plugg Bell": dict(group="Mallet", env=(0, 127, 0, 105), roots=range(54, 103, 6), fn=one_plugbell),
    "Phonk Cowbell": dict(group="Mallet", env=(0, 127, 0, 60), roots=range(54, 91, 6), fn=one_cowbell),
    "Club EPiano": dict(group="Piano", env=(0, 127, 0, 90), roots=range(36, 97, 6), fn=one_epiano),
    "Felt Piano": dict(group="Piano", env=(0, 127, 0, 90), roots=range(36, 91, 6), fn=one_piano),
    "Orchestra Hit": dict(group="Strings", env=(0, 127, 0, 60), roots=range(42, 79, 6), fn=one_orch),
    "Glow Pluck": dict(group="Pluck", env=(0, 127, 0, 85), roots=range(48, 97, 6), fn=one_harppluck),
}


def clean(fn, vocal):
    def go():
        x = fn()
        return fade(norm(hp(x, 60)) if vocal else x, 12)          # no DC, no click at the end
    return go


if __name__ == "__main__":
    KITS = {k: (b, [(slot, n, clean(fn, slot.startswith("Vox"))) for slot, n, fn in s], d) for k, (b, s, d) in KITS.items()}
    K.KITS = {k: dict(bpm=b, sounds=s, demo=d) for k, (b, s, d) in KITS.items()}
    keep = {f: open(os.path.join(K.OUT, "kit", f), "rb").read() for f in os.listdir(os.path.join(K.OUT, "kit"))}
    K.main()
    for f, b in keep.items(): open(os.path.join(K.OUT, "kit", f), "wb").write(b)       # the default kit stays the 1.0 one
    B.bank_synths("Scattah Synths 3", S3_SUS, S3_ONE)
    B.bank_synths("Scattah World", W_SUS, W_ONE)
