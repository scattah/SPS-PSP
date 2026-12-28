#include <math.h>
#include "y2k.h"

int g_y2k;

Col y2k_c(uint32_t h) { return (Col)(HEXC(h) & 0x7FFF); }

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

void y2k_grad(Surf *s, int x, int y, int w, int h, uint32_t top, uint32_t bot)
{
    for (int j = 0; j < h; j++) {
        Col c = y2k_c(y2k_mix(top, bot, h > 1 ? j * 256 / (h - 1) : 0));
        for (int i = 0; i < w; i++) put(s, x + i, y + j, c);
    }
}

void y2k_pad(Surf *s, int x, int y, int w, int h, uint32_t top, uint32_t bot, uint32_t edge, int gloss)
{
    if (w < 3 || h < 3) { y2k_grad(s, x, y, w, h, top, bot); return; }
    int band = h * 2 / 5;
    for (int j = 0; j < h; j++) {
        uint32_t c = y2k_mix(top, bot, j * 256 / (h - 1));
        if (gloss && j > 0 && j <= band) c = y2k_mix(c, 0xFFFFFF, gloss * (band - j + 1) / (band + 1));
        Col cc = y2k_c(c), ce = y2k_c(edge);
        for (int i = 0; i < w; i++) {
            int corner = (j == 0 || j == h - 1) && (i == 0 || i == w - 1);
            if (corner) continue;
            int rim = j == 0 || j == h - 1 || i == 0 || i == w - 1;
            put(s, x + i, y + j, rim ? ce : cc);
        }
    }
    if (gloss) {   /* bright rim on the top edge */
        Col hi = y2k_c(y2k_mix(top, 0xFFFFFF, 90 + gloss / 2));
        for (int i = 2; i < w - 2; i++) put(s, x + i, y + 1, hi);
    }
}

void y2k_glow(Surf *s, int x, int y, int w, int h, uint32_t rgb, int a16)
{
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
