#!/usr/bin/env python3
"""SPS art: ICON0.PNG (144x80, the game-menu icon), PIC1.PNG (480x272, the game-menu background) and the start-up
splash (480x272 -> src/ui/splash_img.c). Uses assets/brand/disc.png and assets/brand/wallpaper.jpg.
Run: python3 tools/art/make_sps_art.py"""
import math, os, subprocess
import cairocffi as cairo
from PIL import Image, ImageEnhance, ImageFilter
import sys; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from y2k_bg import bg as y2k

ROOT = os.path.join(os.path.dirname(__file__), "..", "..")
BRAND = os.path.join(ROOT, "assets", "brand")
RED = (0.910, 0.125, 0.247)
INK = (0.984, 0.937, 0.941)
DIM = (0.851, 0.737, 0.757)


def wallpaper(w, h, dark=0.5):
    im = Image.open(os.path.join(BRAND, "wallpaper.jpg")).convert("RGB")
    W0, H0 = im.size
    s = max(w / W0, h / H0) * 1.15
    im = im.resize((int(W0 * s) + 1, int(H0 * s) + 1), Image.LANCZOS)
    x0 = int((im.width - w) * 0.65); y0 = int((im.height - h) * 0.4)
    im = im.crop((x0, y0, x0 + w, y0 + h)).filter(ImageFilter.GaussianBlur(1.2))
    return ImageEnhance.Brightness(im).enhance(dark)


def surface_from(img):
    img = img.convert("RGBA")
    w, h = img.size
    data = bytearray()
    for r, g, b, a in (img.get_flattened_data() if hasattr(img, 'get_flattened_data') else img.getdata()): data += bytes((b, g, r, a))
    return cairo.ImageSurface.create_for_data(data, cairo.FORMAT_ARGB32, w, h), data


def disc(c, cx, cy, size, glow=True):
    if glow:
        g = cairo.RadialGradient(cx, cy, size * 0.25, cx, cy, size * 0.9)
        g.add_color_stop_rgba(0, *RED, 0.55); g.add_color_stop_rgba(1, *RED, 0)
        c.set_source(g); c.arc(cx, cy, size * 0.9, 0, 2 * math.pi); c.fill()
    img = Image.open(os.path.join(BRAND, "disc.png")).convert("RGBA").resize((int(size), int(size)), Image.LANCZOS)
    surf, keep = surface_from(img)
    c.set_source_surface(surf, cx - size / 2, cy - size / 2); c.paint()
    return keep


def text(c, s, x, y, family, size, rgb, alpha=1.0, bold=False, spacing=0.0, align="left"):
    c.select_font_face(family, cairo.FONT_SLANT_NORMAL, cairo.FONT_WEIGHT_BOLD if bold else cairo.FONT_WEIGHT_NORMAL)
    c.set_font_size(size)
    w = sum(c.text_extents(ch)[4] for ch in s) + spacing * (len(s) - 1)
    if align == "center": x -= w / 2
    c.set_source_rgba(*rgb, alpha)
    for ch in s:
        c.move_to(x, y); c.show_text(ch); x += c.text_extents(ch)[4] + spacing
    return w


def shade(c, w, h, top, mid, bot):
    g = cairo.LinearGradient(0, 0, 0, h)
    g.add_color_stop_rgba(0, 0.04, 0.02, 0.03, top); g.add_color_stop_rgba(0.55, 0.04, 0.02, 0.03, mid); g.add_color_stop_rgba(1, 0.04, 0.02, 0.03, bot)
    c.set_source(g); c.paint()


def canvas(w, h, dark):
    bg = y2k(w, h)
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, w, h)
    c = cairo.Context(s)
    bs, keep = surface_from(bg)
    c.set_source_surface(bs, 0, 0); c.paint()
    return s, c, keep


def save(s, path, mode="RGB"):
    s.write_to_png(path)
    Image.open(path).convert(mode).save(path)


def scrim(base, cx, cy, rx, ry, a=0.55):
    """A soft dark oval behind the logo, so the busy background never fights the lettering."""
    from PIL import ImageDraw
    m = Image.new("L", base.size, 0)
    ImageDraw.Draw(m).ellipse((cx - rx, cy - ry, cx + rx, cy + ry), fill=int(255 * a))
    m = m.filter(ImageFilter.GaussianBlur(ry * 0.45))
    base.paste(Image.new("RGBA", base.size, (8, 3, 6, 255)), (0, 0), m)


PROMPT = "PRESS START TO COOK UP ON THE GO"


def prompt_img(width):
    """The title prompt: wide Saira Italic caps, white-to-pink chrome with a crimson glow (RGBA)."""
    from PIL import ImageFont, ImageDraw
    import numpy as np
    S = 4
    f = ImageFont.truetype(os.path.join(BRAND, "fonts", "Saira-Italic.ttf"), 15 * S)
    f.set_variation_by_axes([700, 125])
    m = Image.new("L", (width * S * 2, 30 * S), 0); d = ImageDraw.Draw(m); x = 8 * S
    for ch in PROMPT:
        d.text((x, 4 * S), ch, font=f, fill=255); x += d.textlength(ch, font=f) + 1.6 * S
    m = m.crop(m.getbbox())
    m = m.resize((width, max(1, round(m.height * width / m.width))), Image.LANCZOS)
    pad = 6; W, H = m.width + pad * 2, m.height + pad * 2
    mm = Image.new("L", (W, H), 0); mm.paste(m, (pad, pad))
    glow = mm.filter(ImageFilter.GaussianBlur(3)).point(lambda v: int(v * 0.9))
    y = np.linspace(0, 1, H)[:, None]
    top = np.array([255, 255, 255]); mid = np.array([255, 170, 182]); bot = np.array([255, 235, 238])
    col = np.where(y < 0.55, top + (mid - top) * (y / 0.55), mid + (bot - mid) * ((y - 0.55) / 0.45))
    chrome = Image.fromarray(np.repeat(col[:, None, :] if col.ndim == 2 else col, W, 1).reshape(H, W, 3).astype("uint8"), "RGB")
    out = Image.new("RGBA", (W, H), (232, 32, 63, 0)); out.putalpha(glow)
    t = Image.new("RGBA", (W, H)); t.paste(chrome, (0, 0)); t.putalpha(mm)
    out.alpha_composite(t)
    return out


def prompt_to_c(img, path):
    """RGB555 pixels + 8-bit alpha, blended over the splash by main.c's title screen."""
    import numpy as np
    a = np.asarray(img).astype(np.uint32)
    r, g, b, al = (a[..., i] for i in range(4))
    px = ((r >> 3) | ((g >> 3) << 5) | ((b >> 3) << 10) | 0x8000).ravel()
    with open(path, "w") as f:
        f.write("/* Generated by tools/art/make_sps_art.py: the title-screen prompt. */\n#include <stdint.h>\n")
        f.write("const int g_promptW = %d, g_promptH = %d;\n" % (img.width, img.height))
        f.write("const uint16_t g_promptPx[] = {\n" + ",".join("0x%04X" % v for v in px) + "\n};\n")
        f.write("const uint8_t g_promptA[] = {\n" + ",".join(str(v) for v in al.ravel()) + "\n};\n")


def logo_on(path, name, width, cx, top, mode="RGB"):
    """Composite the main logo (tools/art/make_logo.py) onto an image already saved at path."""
    base = Image.open(path).convert("RGBA")
    lg = Image.open(os.path.join(BRAND, name)).convert("RGBA")
    lg = lg.resize((width, round(lg.height * width / lg.width)), Image.LANCZOS)
    scrim(base, cx, top + lg.height * 0.5, width * 0.5, lg.height * 0.5)
    base.alpha_composite(lg, (round(cx - width / 2), top))
    base.convert(mode).save(path)


def big_screen(path, splash):
    s, c, k = canvas(480, 272, 0.5)
    keep = disc(c, 240, 34, 44, glow=False)
    if splash:
        c.set_source_rgba(*RED, 0.9); c.rectangle(0, 268, 480, 4); c.fill()
    else:
        text(c, "Made by SK@H", 240, 258, "Inter", 10, DIM, 0.75, align="center")
    save(s, path)
    logo_on(path, "sps-logo-flat.png", 420, 240, 58)
    pr = prompt_img(300)
    if splash:
        prompt_to_c(pr, os.path.join(ROOT, "src", "ui", "splash_prompt.c"))
    else:
        base = Image.open(path).convert("RGBA"); base.alpha_composite(pr, (240 - pr.width // 2, 214 - pr.height // 2)); base.convert("RGB").save(path)


def icon(path):
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, 144, 80)
    c = cairo.Context(s)
    r = 12
    c.new_sub_path(); c.arc(144 - r, r, r, -math.pi / 2, 0); c.arc(144 - r, 80 - r, r, 0, math.pi / 2)
    c.arc(r, 80 - r, r, math.pi / 2, math.pi); c.arc(r, r, r, math.pi, 1.5 * math.pi); c.close_path()
    c.save(); c.clip()
    bs, k = surface_from(y2k(144, 80, horizon=0.72, waves=0.9)); c.set_source_surface(bs, 0, 0); c.paint()
    shade(c, 144, 80, 0.35, 0.2, 0.2)
    c.restore()
    c.set_source_rgba(*RED, 0.9); c.set_line_width(2)
    c.new_sub_path(); c.arc(144 - r, r, r - 1, -math.pi / 2, 0); c.arc(144 - r, 80 - r, r - 1, 0, math.pi / 2)
    c.arc(r, 80 - r, r - 1, math.pi / 2, math.pi); c.arc(r, r, r - 1, math.pi, 1.5 * math.pi); c.close_path(); c.stroke()
    save(s, path, "RGBA")
    logo_on(path, "sps-logo-flat.png", 140, 72, 18, "RGBA")


def indexed(img, path):
    """The Vita wants 8-bit palette PNGs: pngquant keeps the chrome gradients clean."""
    img.convert("RGB").save(path)
    subprocess.run(["pngquant", "--force", "--speed", "1", "--output", path, "256", path], check=True)


def vita_art(sce):
    """Vita LiveArea: icon0 (128x128 bubble), startup gate (280x158) and background (840x500)."""
    d = Image.open(os.path.join(BRAND, "sps-disc.png")).convert("RGBA")
    ic = Image.new("RGBA", (128, 128), (11, 5, 7, 255))
    ic.alpha_composite(d.resize((128, 128), Image.LANCZOS))
    indexed(ic, os.path.join(sce, "icon0.png"))
    lg = Image.open(os.path.join(BRAND, "sps-logo-flat.png")).convert("RGBA")
    for (w, h, dsz, dx, lw, name) in ((280, 158, 112, 76, 168, "startup.png"), (840, 500, 360, 230, 440, "bg.png")):
        base = y2k(w, h, horizon=0.68, waves=0.88).convert("RGBA")
        base.alpha_composite(d.resize((dsz, dsz), Image.LANCZOS), (dx - dsz // 2, (h - dsz) // 2))
        l2 = lg.resize((lw, round(lg.height * lw / lg.width)), Image.LANCZOS)
        rx = dx + dsz // 2 + (w - dx - dsz // 2 - lw) // 2
        scrim(base, rx + lw / 2, h / 2, lw * 0.55, l2.height * 0.55)
        base.alpha_composite(l2, (rx, (h - l2.height) // 2))
        indexed(base, os.path.join(sce, "livearea", "contents", name))


if __name__ == "__main__":
    subprocess.run(["python3", os.path.join(ROOT, "tools", "art", "make_logo.py")], check=True)
    a = os.path.join(ROOT, "assets")
    icon(os.path.join(a, "ICON0.PNG"))
    big_screen(os.path.join(a, "PIC1.PNG"), False)
    sp = os.path.join(a, "splash.png")
    big_screen(sp, True)
    subprocess.run(["python3", os.path.join(ROOT, "tools", "art", "splash_to_c.py"), sp, os.path.join(ROOT, "src", "ui", "splash_img.c")], check=True)
    vita_art(os.path.join(ROOT, "vita", "sce_sys"))
    print("art done")
