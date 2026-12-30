#include <math.h>
#include <string.h>
#include "y2k.h"

int g_y2k, g_glass;

static int s_hue = -1;
static int s_rbN;               /* rainbow tables worked out so far, for the hue in use */
static Col s_tint[32768];       /* 0 = not worked out yet */
void y2k_set_hue(int hue)
{
    if (hue == s_hue) return;
    s_hue = hue;
    memset(s_tint, 0, sizeof(s_tint));
    s_rbN = 0;
}

/* only the crimsons (hue 322-358) turn, so greens, blues and a pattern somebody coloured red stay what they are */
uint32_t y2k_tint(uint32_t c)
{
    if (s_hue == -1) return c;
    int r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255, mn = g < b ? g : b, d = r - mn;
    if (r <= g || r <= b || d < 5 || b < g) return c;
    int back = (b - g) * 60 / d;                    /* degrees short of 360 */
    if (back < 2 || back > 38) return c;
    if (s_hue == -2) { int v = (r * 5 + mn * 3) / 8; return (uint32_t)(v << 16 | v << 8 | (v + 6 > 255 ? 255 : v + 6)); }
    float h = (float)((s_hue + 9 - back + 360) % 360) / 60.0f, f = h - (int)h;
    int q = r - (int)(d * f), t = mn + (int)(d * f), R, G, B;
    switch ((int)h) {
    case 0: R = r, G = t, B = mn; break;
    case 1: R = q, G = r, B = mn; break;
    case 2: R = mn, G = r, B = t; break;
    case 3: R = mn, G = q, B = r; break;
    case 4: R = t, G = mn, B = r; break;
    default: R = r, G = mn, B = q; break;
    }
    return (uint32_t)(R << 16 | G << 8 | B);
}

Col y2k_c(uint32_t h)
{
    Col c = (Col)(HEXC(h) & 0x7FFF);
    if (s_hue == -1) return c;
    if (!s_tint[c]) s_tint[c] = (Col)((HEXC(y2k_tint(h)) & 0x7FFF) | 0x8000);
    return (Col)(s_tint[c] & 0x7FFF);
}

uint32_t y2k_mix(uint32_t a, uint32_t b, int t)
{
    if (t <= 0) return a;
    if (t >= 256) return b;
    int r = ((a >> 16) & 255) + ((((int)(b >> 16) & 255) - (int)((a >> 16) & 255)) * t >> 8);
    int g = ((a >> 8) & 255) + ((((int)(b >> 8) & 255) - (int)((a >> 8) & 255)) * t >> 8);
    int l = (a & 255) + ((((int)b & 255) - (int)(a & 255)) * t >> 8);
    return (uint32_t)(r << 16 | g << 8 | l);
}

uint32_t y2k_scale(uint32_t a, int k)
{
    int r = ((a >> 16) & 255) * k >> 8, g = ((a >> 8) & 255) * k >> 8, b = (a & 255) * k >> 8;
    return (uint32_t)((r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b));
}

static inline void put(Surf *s, int x, int y, Col c)
{
    if ((unsigned)x < GW && (unsigned)y < GH) s->px[y * GW + x] = c;
}

static void row(Surf *s, int a, int b, int y, Col c) /* a..b-1 */
{
    if ((unsigned)y >= GH) return;
    if (a < 0) a = 0;
    if (b > GW) b = GW;
    for (Col *d = s->px + y * GW + a, *e = s->px + y * GW + b; d < e; d++) *d = c;
}

void y2k_grad(Surf *s, int x, int y, int w, int h, uint32_t top, uint32_t bot)
{
    Col c = y2k_c(top);
    for (int j = 0; j < h; j++) {
        if (top != bot) c = y2k_c(y2k_mix(top, bot, h > 1 ? j * 256 / (h - 1) : 0));
        row(s, x, x + w, y + j, c);
    }
}

void y2k_pad(Surf *s, int x, int y, int w, int h, uint32_t top, uint32_t bot, uint32_t edge, int gloss)
{
    if (w < 3 || h < 3) { y2k_grad(s, x, y, w, h, top, bot); return; }
    int band = h * 2 / 5;
    Col ce = y2k_c(edge);
    row(s, x + 1, x + w - 1, y, ce);
    for (int j = 1; j < h - 1; j++) {
        uint32_t c = y2k_mix(top, bot, j * 256 / (h - 1));
        if (gloss && j <= band) c = y2k_mix(c, 0xFFFFFF, gloss * (band - j + 1) / (band + 1));
        put(s, x, y + j, ce);
        row(s, x + 1, x + w - 1, y + j, y2k_c(c));
        put(s, x + w - 1, y + j, ce);
    }
    row(s, x + 1, x + w - 1, y + h - 1, ce);
    if (gloss) row(s, x + 2, x + w - 2, y + 1, y2k_c(y2k_mix(top, 0xFFFFFF, 90 + gloss / 2)));   /* bright rim on the top edge */
}

void y2k_glow(Surf *s, int x, int y, int w, int h, uint32_t rgb, int a16)
{
    rgb = y2k_tint(rgb);
    int R = (rgb >> 19) & 31, G = (rgb >> 11) & 31, B = (rgb >> 3) & 31;
    for (int ring = 1; ring <= 2; ring++) {
        int a = ring == 1 ? a16 : a16 / 2;
        if (a <= 0) continue;
        for (int j = y - ring; j < y + h + ring; j++)
            for (int i = x - ring; i < x + w + ring; i++) {
                if (i > x - ring && i < x + w + ring - 1 && j > y - ring && j < y + h + ring - 1) continue;
                if ((unsigned)i >= GW || (unsigned)j >= GH) continue;
                Col *p = s->px + j * GW + i, d = *p;
                int r = (d & 31) + (((R - (d & 31)) * a) >> 4);
                int g = ((d >> 5) & 31) + (((G - ((d >> 5) & 31)) * a) >> 4);
                int b = ((d >> 10) & 31) + (((B - ((d >> 10) & 31)) * a) >> 4);
                *p = (Col)((d & 0x8000) | r | g << 5 | b << 10);
            }
    }
}

void y2k_bar(Surf *s, int x, int y, int w, int h, int neonBottom)
{
    if (g_glass) { /* midnight glass, the light on its upper edge, the spectrum along the other */
        y2k_grad(s, x, y, w, h * 45 / 100, 0x2E2A44, 0x1D1A2D);
        y2k_grad(s, x, y + h * 45 / 100, w, h - h * 45 / 100, 0x141221, 0x191628);
        gl_line(s, x, neonBottom ? y + h - 1 : y, w);
        return;
    }
    /* gunmetal chrome: bright top, dark horizon line at 55%, lift at the bottom */
    int mid = h * 55 / 100;
    y2k_grad(s, x, y, w, mid, 0x3C3842, 0x1F1C24);
    y2k_grad(s, x, y + mid, w, h - mid, 0x141217, 0x221E27);
    for (int i = 0; i < w; i++) put(s, x + i, y, y2k_c(0x5C5764));
    if (neonBottom) {
        for (int i = 0; i < w; i++) put(s, x + i, y + h - 1, y2k_c(Y2K_RED));
    } else {
        for (int i = 0; i < w; i++) put(s, x + i, y, y2k_c(Y2K_RED));
        for (int i = 0; i < w; i++) put(s, x + i, y + 1, y2k_c(0x5A1426));
    }
}

static void disc_raw(Surf *s, int cx, int cy, int r, uint32_t top, uint32_t bot)
{
    for (int j = -r; j <= r; j++) {
        Col c = y2k_c(y2k_mix(top, bot, (j + r) * 256 / (2 * r + 1)));
        for (int i = -r; i <= r; i++)
            if (i * i + j * j <= r * r + r / 2) put(s, cx + i, cy + j, c);
    }
}

void y2k_knob(Surf *s, int cx, int cy, int r, int val, int min, int max, int bipolar, int focus)
{
    if (max <= min) max = min + 1;
    float t = (float)(val - min) / (float)(max - min);
    float a0 = -2.36f, a1 = 2.36f, av = a0 + t * (a1 - a0), from = bipolar ? (av < 0 ? av : 0) : a0, to = bipolar ? (av < 0 ? 0 : av) : av;
    /* neon track */
    int R = r + 2;
    for (int k = 0; k <= 48; k++) {
        float a = a0 + (a1 - a0) * k / 48.0f;
        int on = a >= from - 0.001f && a <= to + 0.001f;
        int x = cx + (int)lroundf(sinf(a) * R), y = cy - (int)lroundf(cosf(a) * R);
        put(s, x, y, y2k_c(on ? Y2K_HOT : 0x2A2530));
    }
    /* chrome cap */
    disc_raw(s, cx, cy, r, 0x8E8996, 0x2C2932);
    if (r >= 4) disc_raw(s, cx, cy - 1, r - 2, 0xC9C5D0, 0x4A4652);
    /* pointer */
    for (int k = 0; k <= r - 1; k++) put(s, cx + (int)lroundf(sinf(av) * k), cy - (int)lroundf(cosf(av) * k), y2k_c(k < 2 ? 0x2A2530 : 0xFFFFFF));
    if (focus) gfx_ring(s, cx, cy, r + 4, y2k_c(Y2K_HOT));
}

void y2k_led(Surf *s, int cx, int cy, int on, uint32_t rgb)
{
    disc_raw(s, cx, cy, 4, 0x0C0A0E, 0x0C0A0E);
    if (on) {
        disc_raw(s, cx, cy, 3, y2k_mix(rgb, 0xFFFFFF, 80), y2k_scale(rgb, 190));
        put(s, cx - 1, cy - 1, y2k_c(0xFFFFFF));
        y2k_glow(s, cx - 4, cy - 4, 9, 9, rgb, 4);
    } else disc_raw(s, cx, cy, 3, 0x3A3540, 0x1E1B22);
}

/* ---- 1.3: the Glass theme ---- */
uint32_t gl_vivid(int i)
{
    static const uint32_t neon[16] = { 0xFF2D55, 0x19C8FF, 0xFFB01E, 0xA04BFF, 0x27E07A, 0xFF5A1F, 0x3D7BFF, 0xFF3CC0, 0x14DCC4, 0xFFDF2B, 0x7A5CFF, 0x9BE82F,
        0xFF8FB4, 0x6FD8FF, 0xFFC98A, 0xB9A8FF };
    return neon[i & 15];
}
uint32_t gl_rainbow(int t)
{
    static const uint32_t c[5] = { 0x19D8FF, 0x7A5CFF, 0xFF3CC0, 0xFF4A3D, 0xFFC93C };
    t = t < 0 ? 0 : t > 255 ? 255 : t;
    return y2k_mix(c[t >> 6], c[(t >> 6) + 1], (t & 63) * 4);
}
/* the rainbow at one strength over the dark, worked out once: the rims are drawn in every frame */
static const Col *rainbow(int k)
{
    static Col tab[4][256];
    static int key[4], next;
    for (int i = 0; i < s_rbN; i++)
        if (key[i] == k) return tab[i];
    int at = s_rbN < 4 ? s_rbN++ : (next = (next + 1) & 3);
    key[at] = k;
    for (int t = 0; t < 256; t++) tab[at][t] = y2k_c(y2k_mix(0x14121F, gl_rainbow(t), k));
    return tab[at];
}
void gl_line(Surf *s, int x, int y, int w)
{
    const Col *c = rainbow(256);
    for (int i = 0; i < w; i++) put(s, x + i, y, c[i * 256 / w]);
}
void gl_rim(Surf *s, int x, int y, int w, int h, int k)
{
    if (w < 1 || h < 1) return;
    const Col *c = rainbow(k);
    int step = (256 << 16) / (w + h), u = step; /* (a step, not a division for each dot) */
    for (int i = 1; i < w - 1; i++, u += step) put(s, x + i, y, c[u >> 16]), put(s, x + i, y + h - 1, c[(u + h * step) >> 16]);
    u = step;
    for (int j = 1; j < h - 1; j++, u += step) put(s, x, y + j, c[u >> 16]), put(s, x + w - 1, y + j, c[(u + w * step) >> 16]);
}
void gl_plate(Surf *s, int x, int y, int w, int h, uint32_t rgb, int lit, int strip)
{
    if (w < 1 || h < 3) return;
    uint32_t top = y2k_mix(0x141221, rgb, 120 + lit * 70 / 256), bot = y2k_mix(0x0C0A14, rgb, 62 + lit * 60 / 256), edge = y2k_mix(0x141221, rgb, 190 + lit * 66 / 256);
    y2k_pad(s, x, y, w, h, top, bot, edge, 46 + lit * 40 / 256);
    if (strip && w > 8)
        for (int j = 1; j < h - 1; j++) put(s, x + 1, y + j, y2k_c(rgb)), put(s, x + 2, y + j, y2k_c(rgb));
}
void gl_panel(Surf *s, int x, int y, int w, int h, uint32_t top, uint32_t bot)
{
    y2k_grad(s, x + 1, y + 1, w - 2, h - 2, top, bot);
    for (int i = 2; i < w - 2; i++) {
        put(s, x + i, y, y2k_c(y2k_mix(0xE6E4F0, 0x8E8AA0, i * 256 / w)));
        put(s, x + i, y + h - 1, y2k_c(y2k_mix(0x4A465C, 0xA8A4BA, i * 256 / w)));
    }
    for (int j = 2; j < h - 2; j++) {
        put(s, x, y + j, y2k_c(y2k_mix(0xE6E4F0, 0x4A465C, j * 256 / h)));
        put(s, x + w - 1, y + j, y2k_c(y2k_mix(0x8E8AA0, 0xA8A4BA, j * 256 / h)));
    }
    put(s, x + 1, y + 1, y2k_c(0xD8D6E4)), put(s, x + w - 2, y + 1, y2k_c(0x8E8AA0)), put(s, x + 1, y + h - 2, y2k_c(0x5A566C)), put(s, x + w - 2, y + h - 2, y2k_c(0xA8A4BA));
}
