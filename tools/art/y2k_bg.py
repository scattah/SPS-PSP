#!/usr/bin/env python3
"""SPS Y2K music background: midnight-to-crimson sky, a neon grid floor, glossy equalizer bars,
chrome sound-wave ribbons, translucent orbs, sparkles and chrome music notes.
bg(w, h, seed) returns a PIL RGB image at any size (everything scales with the height)."""
import math, random
import cairocffi as cairo
from PIL import Image

RED = (0.910, 0.125, 0.247)


def _to_pil(s):
    w, h = s.get_width(), s.get_height()
    buf = bytes(s.get_data())
    return Image.frombuffer("RGBA", (w, h), buf, "raw", "BGRA", s.get_stride(), 1).convert("RGB")


def _sparkle(c, x, y, r, a=1.0):
    g = cairo.RadialGradient(x, y, 0, x, y, r * 0.6)
    g.add_color_stop_rgba(0, 1, 1, 1, 0.8 * a); g.add_color_stop_rgba(1, 1, 1, 1, 0)
    c.set_source(g); c.arc(x, y, r * 0.6, 0, 2 * math.pi); c.fill()
    c.set_source_rgba(1, 1, 1, a)
    for ang in (0, math.pi / 2):
        ca, sa = math.cos(ang), math.sin(ang); cb, sb = -sa, ca
        c.move_to(x + ca * r, y + sa * r); c.line_to(x + cb * r * 0.1, y + sb * r * 0.1)
        c.line_to(x - ca * r, y - sa * r); c.line_to(x - cb * r * 0.1, y - sb * r * 0.1); c.close_path(); c.fill()


def _chrome(c, x0, y0, x1, y1, tint=(1, 1, 1), a=1.0):
    g = cairo.LinearGradient(x0, y0, x1, y1)
    t = tint
    for p, v in ((0, 1.0), (0.4, 0.78), (0.5, 0.3), (0.58, 0.6), (0.85, 0.95), (1, 0.7)):
        g.add_color_stop_rgba(p, v * t[0], v * t[1], v * t[2], a)
    return g


def _note(c, x, y, s, a):
    """Chrome beamed eighth notes."""
    c.save(); c.translate(x, y); c.rotate(-0.12)
    c.set_source(_chrome(c, 0, -s * 2.2, 0, s * 0.4, (1, 0.93, 0.96), a))
    for dx in (0, s * 1.6):
        c.save(); c.translate(dx, 0); c.scale(1, 0.72); c.arc(0, 0, s * 0.42, 0, 2 * math.pi); c.restore(); c.fill()
        c.rectangle(dx + s * 0.32, -s * 2.0, s * 0.12, s * 2.0); c.fill()
    c.move_to(s * 0.32, -s * 2.0); c.line_to(s * 1.6 + s * 0.44, -s * 2.25)
    c.line_to(s * 1.6 + s * 0.44, -s * 1.9); c.line_to(s * 0.32, -s * 1.65); c.close_path(); c.fill()
    c.restore()


def bg(w, h, seed=7, horizon=0.66, waves=0.85, t=None):
    """t: loop phase 0..1 for the animated website background (None = the still art)"""
    T = 0.0 if t is None else t
    TAU = 2 * math.pi
    rnd = random.Random(seed)
    u = h / 272.0
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h)
    c = cairo.Context(s)
    hz = h * horizon

    # sky: midnight indigo -> deep crimson at the horizon
    g = cairo.LinearGradient(0, 0, 0, hz)
    g.add_color_stop_rgb(0, 0.03, 0.02, 0.07); g.add_color_stop_rgb(0.6, 0.09, 0.02, 0.10)
    g.add_color_stop_rgb(1, 0.30, 0.03, 0.10)
    c.set_source(g); c.rectangle(0, 0, w, hz); c.fill()
    # floor
    g = cairo.LinearGradient(0, hz, 0, h)
    g.add_color_stop_rgb(0, 0.12, 0.01, 0.05); g.add_color_stop_rgb(1, 0.02, 0.01, 0.02)
    c.set_source(g); c.rectangle(0, hz, w, h - hz); c.fill()

    # horizon sun glow
    g = cairo.RadialGradient(w * 0.5, hz, 0, w * 0.5, hz, w * 0.55)
    g.add_color_stop_rgba(0, 1.0, 0.25, 0.35, 0.55); g.add_color_stop_rgba(0.35, *RED, 0.18); g.add_color_stop_rgba(1, *RED, 0)
    c.set_source(g); c.paint()

    # stars
    for _ in range(int(w * h / 900)):
        x, y = rnd.random() * w, rnd.random() * hz * 0.9
        tw = 1.0 if t is None else 0.55 + 0.45 * math.sin(TAU * (T * rnd.randint(1, 3)) + x)
        c.set_source_rgba(1, 0.9, 0.95, rnd.random() * 0.5 * (1 - y / hz) * tw)
        c.arc(x, y, rnd.random() * 0.9 * u + 0.2, 0, 2 * math.pi); c.fill()

    # equalizer skyline on the horizon, mirrored into the floor
    n = 44; bw = w / n
    lv = []
    for i in range(n):
        x = (i + 0.5) / n
        env = 0.35 + 0.65 * math.exp(-((x - 0.5) / 0.32) ** 2)
        bounce = 1.0 if t is None else 0.55 + 0.45 * abs(math.sin(TAU * T * (2 + i % 3) + i * 0.7))
        lv.append(env * (0.35 + 0.65 * abs(math.sin(i * 0.9 + 1.3) * math.cos(i * 0.37))) * h * 0.24 * bounce)
    for i, bh in enumerate(lv):
        x = i * bw + bw * 0.16
        g = cairo.LinearGradient(0, hz - bh, 0, hz)
        g.add_color_stop_rgba(0, 1.0, 0.55, 0.62, 0.55); g.add_color_stop_rgba(0.15, *RED, 0.45); g.add_color_stop_rgba(1, 0.35, 0.02, 0.10, 0.25)
        c.set_source(g); c.rectangle(x, hz - bh, bw * 0.68, bh); c.fill()
        c.set_source_rgba(1, 0.85, 0.9, 0.7); c.rectangle(x, hz - bh, bw * 0.68, max(1, 1.2 * u)); c.fill()
        g = cairo.LinearGradient(0, hz, 0, hz + bh * 0.5)
        g.add_color_stop_rgba(0, *RED, 0.22); g.add_color_stop_rgba(1, *RED, 0)
        c.set_source(g); c.rectangle(x, hz, bw * 0.68, bh * 0.5); c.fill()

    # neon perspective grid floor
    c.set_line_width(max(0.6, 0.8 * u))
    for k in range(0, 14):
        kk = k + (0 if t is None else T)
        if kk < 0.6: continue
        gt = (kk / 13.0) ** 2.1
        if gt > 1: continue
        y = hz + (h - hz) * gt
        c.set_source_rgba(1, 0.2, 0.35, 0.15 + 0.4 * gt); c.move_to(0, y); c.line_to(w, y); c.stroke()
    for k in range(-24, 25):
        x0 = w * 0.5 + k * w * 0.012; x1 = w * 0.5 + k * w * 0.11
        c.set_source_rgba(1, 0.2, 0.35, 0.32); c.move_to(x0, hz); c.line_to(x1, h); c.stroke()
    c.set_source_rgba(1, 0.6, 0.68, 0.9); c.set_line_width(max(1, 1.4 * u)); c.move_to(0, hz); c.line_to(w, hz); c.stroke()

    # chrome sound-wave ribbons
    def wave(x, ph, amp, f):
        e = math.sin(math.pi * x / w) ** 0.6
        return amp * e * (math.sin(x / w * f * 2 * math.pi + ph) * 0.7 + math.sin(x / w * f * 5.3 * math.pi + ph * 1.7) * 0.3)
    ribbons = [(h * waves, 0.0, h * 0.05, 1.3, h * 0.030, (1, 1, 1), 0.85),
               (h * (waves + 0.03), 1.9, h * 0.045, 1.0, h * 0.018, (1, 0.45, 0.58), 0.85),
               (h * (waves - 0.03), 3.4, h * 0.04, 1.7, h * 0.010, (0.7, 0.85, 1), 0.75)]
    for base, ph, amp, f, th, tint, a in ribbons:
        ph += TAU * T
        steps = 160
        top = [(i * w / steps, base + wave(i * w / steps, ph, amp, f)) for i in range(steps + 1)]
        c.move_to(*top[0])
        for p in top[1:]: c.line_to(*p)
        for x, y in reversed(top): c.line_to(x, y + th * (0.4 + 0.6 * math.sin(math.pi * x / w)))
        c.close_path()
        c.set_source(_chrome(c, 0, base - amp, 0, base + amp + th, tint, a)); c.fill()
        c.set_line_width(max(0.6, 0.7 * u)); c.set_source_rgba(1, 1, 1, a * 0.9)
        c.move_to(*top[0])
        for p in top[1:]: c.line_to(*p)
        c.stroke()
    # thin waveform lines
    for j in range(6):
        c.set_line_width(max(0.5, 0.6 * u)); c.set_source_rgba(1, 0.4, 0.5, 0.18)
        for i in range(161):
            x = i * w / 160; y = h * waves + wave(x, 0.6 * j + TAU * T, h * (0.03 + 0.01 * j), 1.2 + 0.1 * j)
            (c.move_to if i == 0 else c.line_to)(x, y)
        c.stroke()

    # translucent Y2K orbs
    for _ in range(9):
        r = (rnd.random() * 14 + 5) * u; x = rnd.random() * w; y = rnd.random() * hz * 0.85
        if abs(x - w / 2) < w * 0.38 and h * 0.2 < y < h * 0.62: x = (x * 0.24 if x < w / 2 else w - (w - x) * 0.24)
        if t is not None: y += math.sin(TAU * T + x * 0.01) * 12 * u; x += math.cos(TAU * T + y * 0.01) * 6 * u
        g = cairo.RadialGradient(x - r * 0.35, y - r * 0.35, r * 0.05, x, y, r)
        g.add_color_stop_rgba(0, 1, 1, 1, 0.55); g.add_color_stop_rgba(0.35, 1, 0.5, 0.6, 0.12)
        g.add_color_stop_rgba(0.85, *RED, 0.10); g.add_color_stop_rgba(1, 1, 0.7, 0.75, 0.35)
        c.set_source(g); c.arc(x, y, r, 0, 2 * math.pi); c.fill()

    # chrome notes
    for x, y, sz, a in ((0.08, 0.22, 7, 0.7), (0.9, 0.16, 6, 0.6), (0.82, 0.58, 5, 0.5), (0.15, 0.6, 4.5, 0.45)):
        _note(c, x * w, y * h + (0 if t is None else math.sin(TAU * T * 2 + x * 9) * 6 * u), sz * u, a)

    # sparkles
    for x, y, r in ((0.2, 0.12, 9), (0.72, 0.08, 7), (0.95, 0.4, 6), (0.05, 0.45, 5), (0.6, 0.26, 4)):
        _sparkle(c, x * w, y * h, r * u * (1 if t is None else 0.6 + 0.4 * abs(math.sin(TAU * T * 2 + x * 7))), 0.85)

    # soft vignette
    g = cairo.RadialGradient(w / 2, h / 2, h * 0.35, w / 2, h / 2, max(w, h) * 0.75)
    g.add_color_stop_rgba(0, 0, 0, 0, 0); g.add_color_stop_rgba(1, 0, 0, 0, 0.6)
    c.set_source(g); c.paint()
    s.flush()
    return _to_pil(s)


if __name__ == "__main__":
    import sys
    bg(int(sys.argv[1]), int(sys.argv[2])).save(sys.argv[3])
