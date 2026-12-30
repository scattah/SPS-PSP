/* The visualizer (SELECT > Visualizer) and the moving backdrop under the Channel rack.
   Every scene draws into a clip box in raw colours (bit 15 clear), so themes only change the neon (y2k_c). */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "pfl.h"
#include "app.h"
#include "skin.h"
#include "audio_ds.h"
#include "storage.h"
#include "y2k.h"
#include "visual.h"

static const char *const k_scene[VIS_COUNT] = { "Carpet", "Neon grid", "Spinning disc", "Scope", "Warp", "Shape tunnel", "LED wall", "Heatwave" };
const char *vis_name(int i) { return i >= 0 && i < VIS_COUNT ? k_scene[i] : "Off"; }

/* ---- the clip box ---- */
static Surf *S;
static int X0, Y0, X1, Y1;
static inline void put(int x, int y, Col c) { if (x >= X0 && x < X1 && y >= Y0 && y < Y1) S->px[y * GW + x] = c; }
static void box(int x, int y, int w, int h, Col c)
{
    int xa = x < X0 ? X0 : x, xb = x + w > X1 ? X1 : x + w, ya = y < Y0 ? Y0 : y, yb = y + h > Y1 ? Y1 : y + h;
    for (int j = ya; j < yb; j++)
        for (int i = xa; i < xb; i++) S->px[j * GW + i] = c;
}
static void line(int x0, int y0, int x1, int y1, Col c)
{
    int dx = abs(x1 - x0), dy = -abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (int k = 0; k < 1200; k++) {
        put(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if (e2 >= dy) e += dy, x0 += sx;
        if (e2 <= dx) e += dx, y0 += sy;
    }
}

/* ---- what the music is doing: 16 bands, the bass, a beat flash ---- */
#define NB 16
static float s_band[NB], s_bass, s_hit;
static int16_t s_wave[512];
static int s_playing;
static void listen(App *a)
{
    static uint32_t last = ~0u;
    if (last == a->frame) return;
    last = a->frame;
    if (a->tr.playing) {
        static float co[NB];
        if (co[0] == 0)
            for (int b = 0; b < NB; b++) co[b] = 2 * cosf(6.2831853f * 50.0f * powf(2.0f, b * 0.53f) / 44100.0f);
        audio_scope(s_wave, 512);
        for (int b = 0; b < NB; b++) {
            float c = co[b], s1 = 0, s2 = 0;
            for (int i = b < 6 ? 0 : 256; i < 512; i++) {
                float s0 = s_wave[i] * (1.0f / 32768) + c * s1 - s2;
                s2 = s1, s1 = s0;
            }
            float m = s1 * s1 + s2 * s2 - c * s1 * s2, v = m > 0 ? sqrtf(m) * (b < 6 ? 0.0065f : 0.016f) * (1 + b * 0.24f) : 0;
            if (v > 1) v = 1;
            s_band[b] = v > s_band[b] ? v : s_band[b] * 0.88f;
        }
    } else {
        for (int b = 0; b < NB; b++) s_band[b] *= 0.9f;
        for (int i = 0; i < 512; i++) s_wave[i] = (int16_t)(s_wave[i] * 7 / 8);
    }
    float bs = (s_band[0] + s_band[1] + s_band[2]) / 3;
    if (bs > s_bass + 0.12f) s_hit = 1;
    s_bass = bs, s_hit *= 0.9f;
}

/* ---- pictures from the Memory Stick (visuals folder), loaded the first time they are needed ---- */
static uint8_t *s_carpet;
static uint16_t s_cpal[256];
static int s_cw, s_ch, s_cn, s_cfps, s_ctried;
static uint16_t *s_disc;
static int s_dsz, s_dtried;
static FILE *vis_file(const char *n)
{
    char rel[48], p[DSFL_PATH_MAX + 64];
    snprintf(rel, sizeof(rel), "visuals/%s", n);
    storage_find(p, sizeof(p), rel);
    return fopen(p, "rb");
}
static void load_carpet(void)
{
    if (s_ctried) return;
    s_ctried = 1;
    FILE *f = vis_file("carpet.bin");
    if (!f) return;
    uint8_t h[12];
    if (fread(h, 1, 12, f) == 12 && !memcmp(h, "SPSV", 4)) {
        s_cw = h[4] | h[5] << 8, s_ch = h[6] | h[7] << 8, s_cn = h[8] | h[9] << 8, s_cfps = h[10];
        size_t sz = (size_t)s_cw * s_ch * s_cn;
        if (s_cw > 0 && s_ch > 0 && s_cn > 0 && s_cfps > 0 && sz <= 2u * 1024 * 1024 && fread(s_cpal, 2, 256, f) == 256 && (s_carpet = (uint8_t *)malloc(sz)) &&
            fread(s_carpet, 1, sz, f) != sz) { free(s_carpet); s_carpet = NULL; }
    }
    fclose(f);
}
static void load_disc(void)
{
    if (s_dtried) return;
    s_dtried = 1;
    FILE *f = vis_file("disc.bin");
    if (!f) return;
    uint8_t h[8];
    if (fread(h, 1, 8, f) == 8 && !memcmp(h, "SPSD", 4)) {
        s_dsz = h[4] | h[5] << 8;
        size_t n = (size_t)s_dsz * s_dsz;
        if (s_dsz > 0 && s_dsz <= 256 && (s_disc = (uint16_t *)malloc(n * 2)) && fread(s_disc, 2, n, f) != n) { free(s_disc); s_disc = NULL; }
    }
    fclose(f);
}

/* ---- scenes ---- */
static void stars(uint32_t t, int n, int yMax)
{
    uint32_t r = 12345;
    for (int i = 0; i < n; i++) {
        r = r * 1103515245u + 12345u;
        int x = X0 + (int)((r >> 8) % (unsigned)(X1 - X0)), y = Y0 + (int)((r >> 20) % (unsigned)(yMax > 0 ? yMax : 1));
        int tw = (int)((t / 6 + i * 7) & 31);
        put(x, y, y2k_c(tw < 4 ? 0xFFFFFF : tw < 16 ? 0x7A6E78 : 0x453C46));
    }
}

static void sc_grid(uint32_t t)
{
    int w = X1 - X0, h = Y1 - Y0, hz = Y0 + h * 58 / 100, cx = X0 + w / 2;
    y2k_grad(S, X0, Y0, w, hz - Y0, 0x07040A, 0x3A0A1A);
    y2k_grad(S, X0, hz, w, Y1 - hz, 0x4A0C20, 0x0A0508);
    stars(t, w / 6, h * 40 / 100);
    int bw = w / (NB * 2);
    for (int i = 0; i < NB * 2; i++) {
        int b = i < NB ? NB - 1 - i : i - NB, bh = (int)(s_band[b] * h * 0.46f) + 2, x = X0 + (w - bw * NB * 2) / 2 + i * bw;
        for (int j = 0; j < bh; j++) box(x + 1, hz - 1 - j, bw - 2, 1, y2k_c(y2k_mix(0x8A1026, 0xFF6A85, j * 256 / (h / 2 + 1))));
        box(x + 1, hz - bh - 2, bw - 2, 1, y2k_c(0xFFD2DA));
    }
    box(X0, hz, w, 1, y2k_c(y2k_mix(0xE8203F, 0xFFFFFF, (int)(s_hit * 200))));
    Col ln = y2k_c(y2k_mix(0x9A1830, 0xFF4D6D, (int)(s_bass * 256)));
    for (int i = -14; i <= 14; i++) line(cx + i * w / 34, hz + 1, cx + i * w / 6, Y1, ln);
    float ph = (float)(t % 24) / 24.0f;
    for (int i = 0; i < 9; i++) {
        float z = (i + ph) / 9.0f;
        box(X0, hz + 1 + (int)(z * z * (Y1 - hz)), w, 1, ln);
    }
}

static void sc_disc(uint32_t t)
{
    load_disc();
    int w = X1 - X0, h = Y1 - Y0, cx = X0 + w / 2, cy = Y0 + h / 2, R = (h < w ? h : w) * 31 / 100;
    y2k_grad(S, X0, Y0, w, h / 2, 0x07040A, 0x1C0810);
    y2k_grad(S, X0, Y0 + h / 2, w, h - h / 2, 0x1C0810, 0x07040A);
    stars(t, w / 8, h);
    float rot = t * 0.012f;
    for (int k = 0; k < 64; k++) {
        float an = k * 6.2831853f / 64 + rot * 0.25f, ca = cosf(an), sa = sinf(an), v = s_band[k % 32 < 16 ? k % 16 : 15 - k % 16];
        int r0 = R + 5, len = 2 + (int)(v * R * 0.75f);
        for (int d = 0; d < len; d++) {
            Col c = y2k_c(y2k_mix(0xE8203F, 0xFFD2DA, d * 256 / (len + 1)));
            int px = cx + (int)(ca * (r0 + d)), py = cy + (int)(sa * (r0 + d));
            put(px, py, c), put(px + 1, py, c);
        }
    }
    int gl = 1 + (int)(s_hit * 3);
    for (int k = 0; k < 360; k++) {
        float an = k * 0.0174533f, ca = cosf(an), sa = sinf(an);
        for (int d = 1; d <= gl; d++) put(cx + (int)(ca * (R + d)), cy + (int)(sa * (R + d)), y2k_c(0xFF4D6D));
    }
    int cr = (int)(cosf(rot) * 65536 * (s_disc ? s_dsz : 128) / (2 * R)), sr = (int)(sinf(rot) * 65536 * (s_disc ? s_dsz : 128) / (2 * R));
    for (int y = -R; y <= R; y++)
        for (int x = -R; x <= R; x++) {
            int d2 = x * x + y * y;
            if (d2 > R * R) continue;
            if (s_disc) {
                int u = ((x * cr + y * sr) >> 16) + s_dsz / 2, v = ((y * cr - x * sr) >> 16) + s_dsz / 2;
                if (u >= 0 && v >= 0 && u < s_dsz && v < s_dsz) put(cx + x, cy + y, (Col)(s_disc[v * s_dsz + u] & 0x7FFF));
            } else if (d2 > R * R / 14) put(cx + x, cy + y, y2k_c(((x * cr + y * sr) >> 21) & 1 ? 0x3A3A52 : 0x1C2A48));
        }
}

static void sc_scope(uint32_t t)
{
    int w = X1 - X0, h = Y1 - Y0, my = Y0 + h / 2;
    y2k_grad(S, X0, Y0, w, h, 0x0A0608, 0x160A10);
    for (int i = 1; i < 12; i++) box(X0 + i * w / 12, Y0, 1, h, y2k_c(0x24141A));
    for (int i = 1; i < 6; i++) box(X0, Y0 + i * h / 6, w, 1, y2k_c(0x24141A));
    box(X0, my, w, 1, y2k_c(0x4A1826));
    static const uint32_t cl[3] = { 0x5A1426, 0xB8183A, 0xFFB0BE };
    for (int p = 0; p < 3; p++) {
        int py = my;
        for (int x = 0; x < w; x++) {
            int i = x * 511 / w, v = s_wave[i] * (h * 45 / 100) / 32768 * (p == 0 ? 13 : p == 1 ? 11 : 10) / 10;
            int y = my - v + (p == 0 ? (int)(sinf(x * 0.03f + t * 0.05f) * 5) : 0);
            if (x) {
                line(X0 + x - 1, py, X0 + x, y, y2k_c(cl[p]));
                if (p == 1) line(X0 + x - 1, py + 1, X0 + x, y + 1, y2k_c(cl[p])), line(X0 + x - 1, py - 1, X0 + x, y - 1, y2k_c(cl[p]));
            }
            py = y;
        }
    }
}

static void sc_warp(uint32_t t)
{
    static float x[180], y[180], z[180];
    static uint32_t r, last;
    int w = X1 - X0, h = Y1 - Y0, cx = X0 + w / 2, cy = Y0 + h / 2;
    y2k_grad(S, X0, Y0, w, h, 0x050308, 0x14060C);
    float sp = 0.006f + s_bass * 0.05f;
    for (int i = 0; i < 180; i++) {
        if (z[i] <= 0.03f) {
            r = r * 1103515245u + 12345u + i;
            x[i] = (float)((r >> 8) & 1023) / 512 - 1, y[i] = (float)((r >> 18) & 1023) / 512 - 1;
            z[i] = last ? 1.0f : 0.05f + (float)((r >> 5) & 255) / 270;
        }
        float z0 = z[i];
        z[i] -= sp;
        if (z[i] <= 0.03f) continue;
        int xa = cx + (int)(x[i] / z0 * w * 0.3f), ya = cy + (int)(y[i] / z0 * w * 0.3f), xb = cx + (int)(x[i] / z[i] * w * 0.3f), yb = cy + (int)(y[i] / z[i] * w * 0.3f);
        if (abs(xb - cx) > w || abs(yb - cy) > h * 2) continue;
        int k = (int)((1 - z[i]) * 256);
        Col c = y2k_c(i % 4 ? y2k_mix(0x3A3038, 0xFFFFFF, k) : y2k_mix(0x3A0610, 0xFF4D6D, k));
        line(xa, ya, xb, yb, c);
        if (z[i] < 0.35f) put(xb + 1, yb, c), put(xb, yb + 1, c);
    }
    last = t | 1;
    int R = 6 + (int)(s_hit * 16);
    for (int j = -R; j <= R; j++)
        for (int i = -R; i <= R; i++) {
            int d = i * i + j * j;
            if (d <= R * R) put(cx + i, cy + j, y2k_c(y2k_mix(0xFFE0E6, 0x5A0C1C, d * 256 / (R * R + 1))));
        }
}

static void sc_tunnel(uint32_t t)
{
    /* the button shapes, flying at you: triangle, circle, cross, square */
    static const uint32_t col[4] = { 0x3FC9A6, 0xFF4D6D, 0x7FA8F0, 0xEE8CC6 };
    int w = X1 - X0, h = Y1 - Y0, cx = X0 + w / 2, cy = Y0 + h / 2;
    y2k_grad(S, X0, Y0, w, h, 0x08050A, 0x12080E);
    float ph = t / 26.0f;
    int k0 = (int)ph;
    ph -= k0;
    for (int i = 11; i >= 0; i--) {
        float z = (i + 1 - ph) / 12.0f, r = 26.0f / (z + 0.05f) * (h / 272.0f) * (1 + s_bass * 0.35f), rot = (i + k0) * 0.35f + t * 0.008f;
        int kind = (i + k0) & 3, n = kind == 0 ? 3 : kind == 1 ? 20 : 4;
        Col c = (Col)(HEXC(y2k_mix(0x140A10, col[kind], (int)((1 - z) * 256))) & 0x7FFF);
        int th = z < 0.3f ? 3 : z < 0.6f ? 2 : 1;
        for (int q = 0; q < th; q++) {
            float rr = r - q;
            if (kind == 2) {
                for (int s = 0; s < 2; s++) {
                    float an = rot + 0.785f + s * 1.5708f, px = cosf(an) * rr, py = sinf(an) * rr;
                    line(cx - (int)px + q, cy - (int)py, cx + (int)px + q, cy + (int)py, c);
                }
                continue;
            }
            for (int s = 0; s < n; s++) {
                float a0 = rot + s * 6.2831853f / n, a1 = rot + (s + 1) * 6.2831853f / n;
                line(cx + (int)(cosf(a0) * rr), cy + (int)(sinf(a0) * rr), cx + (int)(cosf(a1) * rr), cy + (int)(sinf(a1) * rr), c);
            }
        }
    }
}

static void sc_wall(uint32_t t)
{
    int w = X1 - X0, h = Y1 - Y0, cw = w / NB, rows = h / 12;
    y2k_grad(S, X0, Y0, w, h, 0x0A0709, 0x0E090C);
    static float pk[NB];
    int ox = X0 + (w - cw * NB) / 2, oy = Y0 + (h - rows * 12) / 2;
    for (int b = 0; b < NB; b++) {
        int lit = (int)(s_band[b] * rows + 0.5f);
        pk[b] = s_band[b] > pk[b] ? s_band[b] : pk[b] - 0.008f;
        int p = (int)(pk[b] * rows);
        for (int j = 0; j < rows; j++) {
            int on = j < lit, wave = ((b * 3 + j * 2 + (int)(t / 5)) & 31) < 3;
            uint32_t c = on ? y2k_mix(0xB8102C, 0xFFB0BE, j * 256 / rows) : j == p && p > 0 ? 0xFFFFFF : wave ? 0x35202A : 0x1E1419;
            box(ox + b * cw + 1, oy + (rows - 1 - j) * 12 + 1, cw - 2, 10, y2k_c(c));
            if (on) box(ox + b * cw + 2, oy + (rows - 1 - j) * 12 + 2, cw - 4, 1, y2k_c(y2k_mix(c, 0xFFFFFF, 110)));
        }
    }
}

int vis_rug(App *a, Surf *s, int x, int y, int w, int h, int left, int right)
{
    static uint16_t (*shade)[256];
    load_carpet();
    if (!s_carpet) return 0;
    if (!shade) { /* the rug's colours in seventeen strengths */
        shade = malloc(17 * 256 * 2);
        if (!shade) return 0;
        for (int k = 0; k < 17; k++)
            for (int i = 0; i < 256; i++) {
                int c = s_cpal[i], r = (c & 31) * k / 16, g = ((c >> 5) & 31) * k / 16, b = ((c >> 10) & 31) * k / 16;
                r = r < 1 ? 1 : r, g = g < 1 ? 1 : g, b = b < 2 ? 2 : b;
                shade[k][i] = (uint16_t)(r | g << 5 | b << 10);
            }
    }
    const uint8_t *f = s_carpet + (size_t)((a->frame / 2) * s_cfps / 60 % s_cn) * s_cw * s_ch;
    int step = s_cw * 65536 / GW;
    const uint8_t *last = NULL;
    for (int j = 0; j < h; j++) {
        const uint8_t *src = f + ((y + j) * step >> 16) % s_ch * s_cw;
        Col *d = s->px + (y + j) * GW + x;
        if (j && src == last) { memcpy(d, d - GW, (size_t)w * sizeof(Col)); continue; }
        last = src;
        for (int x0 = 0; x0 < w; x0 += 16) {
            int k = (left + (right - left) * x0 / w) >> 4;
            const uint16_t *pal = shade[k < 0 ? 0 : k > 16 ? 16 : k];
            int u = (x + x0) * step;
            for (int i = x0; i < w && i < x0 + 16; i++, u += step) d[i] = pal[src[u >> 16]];
        }
    }
    return 1;
}

static void sc_carpet(uint32_t t)
{
    load_carpet();
    if (!s_carpet) { sc_grid(t); return; }
    int w = X1 - X0, h = Y1 - Y0;
    const uint8_t *f = s_carpet + (size_t)(t * s_cfps / 60 % s_cn) * s_cw * s_ch;
    int step = s_cw * 65536 / w, srcH = h * step >> 16, y0 = srcH < s_ch ? (s_ch - srcH) * 6 / 10 : 0;
    for (int y = 0; y < h; y++) {
        int sy = y0 + (y * step >> 16);
        if (sy >= s_ch) sy = s_ch - 1;
        const uint8_t *src = f + sy * s_cw;
        Col *d = S->px + (Y0 + y) * GW + X0;
        if (y && sy == y0 + ((y - 1) * step >> 16)) { memcpy(d, d - GW, w * sizeof(Col)); continue; }
        int u = 0;
        for (int x = 0; x < w; x++, u += step) d[x] = s_cpal[src[u >> 16]];
    }
}

/* ---- the heatwave: what you hear as a thermal camera sees it, the ring scope, the levels and the wave ----
   The same four as the Mac app's live visuals (src/ui/LiveVisuals.cpp there), in Scattah's colours: the heat blue, orange, a
   little yellow, red; the rings purple and cyan; the levels green and yellow; the wave green. */
#define HB 128
#define HN 1024
typedef struct { uint8_t at; uint32_t c; } HStop;
static Col h_heat[256], h_ring[256], h_lev[256], h_wav[256];
static float h_lv[HB], h_warm[HB], h_co[HN / 2], h_si[HN / 2], h_win[HN], h_sin[256], h_pl, h_pr, h_pow;
static int16_t h_mid[HN], h_side[HN];
static int h_ready, h_bpm = 140;
static float h_turn, h_push, h_low;
static int s_onGlass;
static inline Col h_c(uint32_t c) { return (Col)(HEXC(c) & 0x7FFF); } /* these colours are the picture: no theme changes them */
static void h_fill(Col *t, const HStop *s, int n)
{
    for (int i = 0, k = 0; i < 256; i++) {
        while (k < n - 2 && i > s[k + 1].at) k++;
        int f = (i - s[k].at) * 256 / (s[k + 1].at - s[k].at);
        t[i] = h_c(y2k_mix(s[k].c, s[k + 1].c, f < 0 ? 0 : f > 256 ? 256 : f));
    }
}
static void h_init(void)
{
    static const HStop a[] = { { 0, 0x05040C }, { 26, 0x0A1450 }, { 61, 0x1F4DFF }, { 84, 0x3F8DFF }, { 107, 0xFF7418 }, { 148, 0xFF961C }, { 173, 0xFFD83C }, { 196, 0xFF5C1C }, { 230, 0xFF1A30 }, { 255, 0xFF4A5A } };
    static const HStop b[] = { { 0, 0x1A0633 }, { 89, 0x7A1CFF }, { 138, 0xB030FF }, { 168, 0x6A6CFF }, { 194, 0x19C8F0 }, { 255, 0x7FF6FF } };
    static const HStop c[] = { { 0, 0x04240F }, { 56, 0x0F8A3A }, { 140, 0x2EE05A }, { 189, 0xB4EC3A }, { 255, 0xFFE23C } };
    static const HStop d[] = { { 0, 0x03120A }, { 92, 0x17B84F }, { 168, 0x2FF07A }, { 255, 0xD2FFE0 } };
    h_fill(h_heat, a, 10), h_fill(h_ring, b, 6), h_fill(h_lev, c, 5), h_fill(h_wav, d, 4);
    for (int i = 0; i < HN / 2; i++) h_co[i] = cosf(6.2831853f * i / HN), h_si[i] = -sinf(6.2831853f * i / HN);
    for (int i = 0; i < HN; i++) h_win[i] = 0.5f - 0.5f * cosf(6.2831853f * i / HN);
    for (int i = 0; i < 256; i++) h_sin[i] = sinf(6.2831853f * i / 256);
    h_ready = 1;
}
/* 30 times a second: the spectrum (the middle and the side in one transform), its heat, the levels */
static void h_listen(int playing)
{
    static float re[HN], im[HN], p2[HN / 2];
    if (playing) audio_scope(h_mid, HN), audio_scope_side(h_side, HN);
    else for (int i = 0; i < HN; i++) h_mid[i] = (int16_t)(h_mid[i] * 6 / 8), h_side[i] = (int16_t)(h_side[i] * 6 / 8);
    int pl = 0, pr = 0;
    for (int i = 0; i < HN; i++) {
        int m = h_mid[i], s = h_side[i], l = abs(m + s), r = abs(m - s);
        if (l > pl) pl = l;
        if (r > pr) pr = r;
        re[i] = m * h_win[i] * (1.0f / 32768), im[i] = s * h_win[i] * (1.0f / 32768);
    }
    float fl = pl / 32768.0f, fr = pr / 32768.0f;
    h_pl = fl > h_pl ? fl : h_pl * 0.9f, h_pr = fr > h_pr ? fr : h_pr * 0.9f;
    for (int i = 1, j = 0; i < HN; i++) {
        int bit = HN >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) { float t = re[i]; re[i] = re[j], re[j] = t; t = im[i], im[i] = im[j], im[j] = t; }
    }
    for (int len = 2; len <= HN; len <<= 1) {
        int half = len >> 1, st = HN / len;
        for (int k = 0; k < half; k++) {
            float c = h_co[k * st], s = h_si[k * st];
            for (int i = k; i < HN; i += len) {
                int b = i + half;
                float r = re[b] * c - im[b] * s, m = re[b] * s + im[b] * c;
                re[b] = re[i] - r, im[b] = im[i] - m, re[i] += r, im[i] += m;
            }
        }
    }
    float sum = 0;
    for (int k = 1; k < HN / 2; k++) {
        int n = HN - k;
        p2[k] = 0.5f * (re[k] * re[k] + im[k] * im[k] + re[n] * re[n] + im[n] * im[n]);
        sum += k < 2 ? 0 : p2[k];
    }
    p2[0] = p2[1];
    h_pow += (4 * sum / (HN * 0.375f * HN) - h_pow) * 0.09f;
    /* right across: the highs are quieter than the lows in every song, so they get a lift, and while there is sound no
       part of it is left without its blue */
    float all = 0;
    for (int b = 0; b < HB; b++) all += h_lv[b] * (1.0f / HB);
    float least = 0.30f * (all * 2.4f > 1 ? 1 : all * 2.4f);
    float low = 0;
    for (int b = 0; b < HB / 5; b++) if (h_lv[b] > low) low = h_lv[b];
    if (low - h_low > 0.10f && low > 0.35f) h_push = h_push + 0.7f > 1 ? 1 : h_push + 0.7f; /* a kick */
    h_low = low, h_push *= 0.83f;
    if (all > 0.01f) h_turn += (float)h_bpm / 60 / 16 * 6.2831853f / 30 * (0.75f + 1.5f * h_push); /* a turn every four bars */
    if (h_turn > 6.2831853f) h_turn -= 6.2831853f;
    float wide[HB], soft[HB];
    static float hz0[HB + 1];
    if (hz0[0] == 0) for (int b = 0; b <= HB; b++) hz0[b] = 36.0f * powf(16000.0f / 36, (float)b / HB);
    for (int b = 0; b < HB; b++) {
        float at = hz0[b] * HN / 44100, to = hz0[b + 1] * HN / 44100, p = 0;
        if (to - at < 1) { int i = (int)at; p = p2[i] + (p2[i + 1] - p2[i]) * (at - i); }
        else for (int i = (int)at; i <= (int)to && i < HN / 2; i++) if (p2[i] > p) p = p2[i];
        float db = 10 * log10f(p * (16.0f / HN / HN) + 1e-12f) + 2.9f * log2f(hz0[b] / 1000), v = (db + 62) / 58;
        v = v < 0 ? 0 : v > 1 ? 1 : v;
        h_lv[b] += (v - h_lv[b]) * (v > h_lv[b] ? 0.7f : 0.22f);
    }
    for (int b = 0; b < HB; b++) {
        float top = 0;
        for (int k = b < 3 ? 0 : b - 3; k <= b + 3 && k < HB; k++) if (h_lv[k] > top) top = h_lv[k];
        float v = 0.78f * top + 0.22f * h_lv[b];
        v += (sqrtf(v) - v) * 0.5f * b / HB;
        wide[b] = v > least ? v : least;
    }
    for (int pass = 0; pass < 3; pass++) {
        for (int b = 0; b < HB; b++) {
            float s = 0;
            for (int k = -2; k <= 2; k++) s += wide[b + k < 0 ? 0 : b + k >= HB ? HB - 1 : b + k];
            soft[b] = s * 0.2f;
        }
        memcpy(wide, soft, sizeof(wide));
    }
    for (int b = 0; b < HB; b++) h_warm[b] += (0.95f * soft[b] - h_warm[b]) * 0.4f;
}
static inline float h_s(float turns) { return h_sin[(int)(turns * 40.743665f) & 255]; }
/* worked out on a grid of 4 x 4 pixels, then melted together */
static void h_field(int x, int y, int w, int h, float t)
{
    static uint8_t row[2][GW / 4 + 3];
    int cols = w / 4 + 2, rows = h / 4 + 1;
    uint8_t *a = row[0], *b = row[1];
    for (int j = 0; j <= rows; j++) {
        float fy = (float)(j * 4) / h * 246 + 1000, up = 1 - (float)(j * 4) / h;
        for (int i = 0; i < cols; i++) {
            float fx = (float)(i * 4) / w * 470;
            float w1 = h_s(fx * .031f + fy * .043f - t * 2.6f) + .6f * h_s(fx * .071f - fy * .029f + t * 3.4f) + .45f * h_s(fx * .013f + fy * .09f - t * 5.1f);
            float at = (fx + w1 * 7) * ((HB - 1.0f) / 470);
            at = at < 0 ? 0 : at > HB - 1.01f ? HB - 1.01f : at;
            int k = (int)at;
            float body = h_warm[k] + (h_warm[k + 1] - h_warm[k]) * (at - k), v = 0;
            float end = (fx + 4) * (1.0f / 16), e2 = (470 - fx + w1 * 2) * (1.0f / 34); /* it closes in blue at both ends */
            end = end < e2 ? end : e2, end = end < 0 ? 0 : end > 1 ? 1 : end;
            body *= end * (2 - end);
            if (body > 0.004f && body + 0.4f > up) {
                float w2 = h_s(fx * .047f - fy * .061f + t * 2.1f) + .5f * h_s(fx * .11f + fy * .037f - t * 4.2f);
                float q = body * 3, under = body + .035f * w2 * (q < 1 ? q : 1) - up, rim = body * 4;
                rim = .25f * (rim < 1 ? rim : 1);
                if (under > 0) {
                    float c = under / (.10f + .34f * body);
                    c = c > 1 ? 1 : c, c = c * c * (3 - 2 * c);
                    v = c * (.36f + .84f * body + .05f * w2 + .045f * w1);
                    if (v < rim) v = rim;
                } else { v = 1 + under * 4.5f; v = v > 0 ? v * v * rim : 0; }
            }
            v = v < 0 ? 0 : v > 1 ? 1 : v;
            b[i] = (uint8_t)(v * 255);
        }
        if (j)
            for (int s = 0; s < 4; s++) {
                int yy = y + (j - 1) * 4 + s;
                if (yy < Y0 || yy >= Y1 || yy >= y + h) continue;
                Col *d = S->px + yy * GW + x;
                for (int i = 0, px = 0; px < w; i++) {
                    int l = a[i] * (4 - s) + b[i] * s, r = a[i + 1] * (4 - s) + b[i + 1] * s;
                    if (l + r == 0) { px += 4; continue; }
                    for (int u = 0; u < 4 && px < w; u++, px++) { int n = (l * (4 - u) + r * u) >> 4; if (n > (s_onGlass ? 14 : 2)) d[px] = h_heat[n]; }
                }
            }
        uint8_t *z = a; a = b, b = z;
    }
}
static void h_ringdraw(int cx, int cy, int R)
{
    Col g1 = h_c(0x33264A), g0 = h_c(0x211830);
    for (int q = 0; q < 4; q++) { int dx = (int)(R * cosf(q * .7853982f)), dy = (int)(R * sinf(q * .7853982f)); line(cx - dx, cy - dy, cx + dx, cy + dy, g0); }
    for (int q = 1; q <= 4; q++) {
        int r = R * q / 4;
        for (int i = 0, n = r * 6 + 8; i < n; i++) { float a = 6.2831853f * i / n; put(cx + (int)(r * cosf(a)), cy + (int)(r * sinf(a)), q == 4 ? g1 : g0); }
    }
    for (int i = HN - 760; i < HN; i += 2) { /* sideways: the width, and the wave a moment ago, so that a note draws its ring */
        float m = h_mid[i] * (1.0f / 32768), d = h_side[i] * (1.6f / 32768) + h_mid[i - 84] * (0.6f / 32768), f = sqrtf(m * m + d * d);
        if (f < 0.002f) continue;
        float o = sqrtf(f) * 0.98f;
        o = o > 1 ? 1 : o;
        int x = cx + (int)(d / f * o * R), y = cy - (int)(m / f * o * R);
        Col c = h_ring[(int)((.34f + .62f * o) * 255)];
        put(x, y, c);
        if (R > 34) put(x + 1, y, c), put(x, y + 1, c), put(x + 1, y + 1, c);
    }
}
/* the Sk@H disc, turning with the song: its black centre alive with the spectrum in the disc's own rainbow, and the sound as
   dots dancing round it (up: the middle, sideways: the width) */
static Col h_hue(float turns, int val)
{
    int h = (int)(turns * 1536) % 1536, k = h >> 8, f = h & 255, r, g, b;
    if (h < 0) h += 1536, k = h >> 8, f = h & 255;
    switch (k) { case 0: r = 255, g = f, b = 0; break; case 1: r = 255 - f, g = 255, b = 0; break; case 2: r = 0, g = 255, b = f; break;
                 case 3: r = 0, g = 255 - f, b = 255; break; case 4: r = f, g = 0, b = 255; break; default: r = 255, g = 0, b = 255 - f; }
    r = (r + 24) * val >> 8, g = (g + 24) * val >> 8, b = (b + 24) * val >> 8;
    return h_c((uint32_t)((r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b)));
}
static void h_discdraw(int cx, int cy, int R)
{
    load_disc();
    if (!s_disc) { h_ringdraw(cx, cy, R); return; }
    float ca = cosf(h_turn), sa = sinf(h_turn);
    int cr = (int)(ca * 65536 * s_dsz / (2 * R)), sr = (int)(sa * 65536 * s_dsz / (2 * R)), hub = R * 36 / 100, glow = hub + 1 + (int)(R * (0.10f + 0.12f * h_push));
    for (int y = -R; y <= R; y++) {
        int half = (int)sqrtf((float)(R * R - y * y));
        if (cy + y < Y0 || cy + y >= Y1) continue;
        int u = -half * cr + y * sr + (s_dsz << 15), v = y * cr + half * sr + (s_dsz << 15);
        for (int x = -half; x <= half; x++, u += cr, v -= sr) {
            int d2 = x * x + y * y, uu = u >> 16, vv = v >> 16;
            if (d2 < hub * hub) { put(cx + x, cy + y, h_c(0x020204)); continue; }
            if ((unsigned)uu < (unsigned)s_dsz && (unsigned)vv < (unsigned)s_dsz) {
                Col c = (Col)(s_disc[vv * s_dsz + uu] & 0x7FFF);
                if (d2 < glow * glow) { /* the light round the hub */
                    Col k = h_hue((atan2f((float)y, (float)x) + h_turn) * (1 / 6.2831853f) + 1, 256);
                    c = (Col)(((c >> 1) & 0x3DEF) + ((k >> 1) & 0x3DEF));
                }
                put(cx + x, cy + y, c);
            }
        }
    }
    int n = R > 30 ? 60 : R > 18 ? 42 : 30;
    float in = hub * 0.34f, room = hub * 0.62f;
    for (int k = 0; k < n; k++) {
        float u = (float)k / n, p = u * 3 - (int)(u * 3), th = p < 0.5f ? p * 2 : (1 - p) * 2, v = h_lv[(int)((0.04f + 0.80f * th) * HB)] * 1.15f;
        v = v < 0.08f ? 0.08f : v > 1 ? 1 : v;
        float an = u * 6.2831853f + h_turn, wx = cosf(an), wy = sinf(an);
        line(cx + (int)lroundf(wx * in), cy + (int)lroundf(wy * in), cx + (int)lroundf(wx * (in + room * v)), cy + (int)lroundf(wy * (in + room * v)), h_hue(u + h_turn / 3.1415927f, 170 + (int)(86 * v)));
    }
    for (int i = HN - 700; i < HN; i += R > 30 ? 3 : 5) {
        float m = h_mid[i] * (1.0f / 32768), d = h_side[i] * (1.6f / 32768) + h_mid[i - 84] * (0.6f / 32768), f = sqrtf(m * m + d * d);
        if (f < 0.002f) continue;
        float o = sqrtf(f) * 0.98f, r = hub + (o > 1 ? 1 : o) * (R - hub) * 0.96f;
        int x = cx + (int)(d / f * r), y = cy - (int)(m / f * r);
        Col c = h_ring[(int)((.42f + .58f * (o > 1 ? 1 : o)) * 255)];
        put(x, y, c);
        if (R > 30) put(x + 1, y, c), put(x, y + 1, c), put(x + 1, y + 1, c);
    }
}
static float h_share(float v) { v = v > 1e-4f ? (20 * log10f(v) + 50) / 50 : 0; return v < 0 ? 0 : v > 1 ? 1 : v; }
static void h_wavedraw(int x, int w, int cy, int R)
{
    int n = HN * 3 / 4, from = HN - n;
    for (int i = 1; i < HN - n; i++) if (h_mid[i - 1] < 0 && h_mid[i] >= 0) { from = i; break; }
    box(x, cy, w, 1, h_c(0x0C2A18));
    int py = cy;
    for (int i = 0; i < w; i++) {
        int k = from + i * n / w, e = from + (i + 1) * n / w, lo = h_mid[k], hi = lo;
        for (int j = k; j < e && j < HN; j++) { if (h_mid[j] < lo) lo = h_mid[j]; if (h_mid[j] > hi) hi = h_mid[j]; }
        int y = cy - h_mid[k] * R / 32768, a = cy - hi * R / 32768, b = cy - lo * R / 32768;
        for (int s = y < cy ? y : cy; s < (y < cy ? cy : y); s++) { int d = abs(s - cy) * 100 / R; put(x + i, s, h_wav[8 + d * 7 / 10]); }
        if (py < a) a = py;
        if (py > b) b = py;
        int c = 100 + abs(h_mid[k]) * 150 / 32768;
        put(x + i, a - 1, h_wav[62]), put(x + i, b + 1, h_wav[62]);
        for (int s = a; s <= b; s++) put(x + i, s, h_wav[c > 255 ? 255 : c]);
        py = y;
    }
}
static void sc_heat(uint32_t t)
{
    static uint32_t last = ~0u;
    if (!h_ready) h_init();
    if (t - last > 1 || last == ~0u) h_listen(s_playing), last = t;
    int w = X1 - X0, h = Y1 - Y0, big = h > 170;
    float tm = (float)(t % 376991) / 60;
    if (!s_onGlass) {
        if (big) { /* the full screen is one plate of glass over the rug */
            box(X0, Y0, w, h, h_c(0x08070E));
            gl_panel(S, X0 + 2, Y0 + 2, w - 4, h - 4, 0x181624, 0x08070F);
        } else box(X0, Y0, w, h, h_c(0x05040A));
    }
    /* side by side, as on the Mac: the heat, the disc, the levels, the wave */
    int pad = s_onGlass ? 7 : big ? 10 : 3, tall = big ? 196 : h - pad * 2, top = big ? Y0 + (h - tall) / 2 : Y0 + pad, bot = top + tall;
    int R = tall / 2 + (s_onGlass ? 2 : 0), fx = X0 + pad, fw = (w * (big ? 38 : 42) / 100) & ~3, fy = top, fh = tall;
    if (big) R = 72;
    h_field(fx, fy, fw, fh, tm);
    int py = 0;
    for (int i = 0; i < fw; i++) { /* the spectrum's own line over its heat */
        int b = i * (HB - 1) * 16 / fw, k = b >> 4;
        float v = h_lv[k] + (h_lv[k + 1] - h_lv[k]) * (b & 15) / 16;
        int y = fy + fh - 1 - (int)(v * (fh - 2)), c = (int)((v + .2f) * 255);
        if (i && v > 0.01f) line(fx + i - 1, py, fx + i, y, h_heat[c > 255 ? 255 : c]);
        py = y;
    }
    int cy = (top + bot) / 2, rx = fx + fw + (big ? 8 : 7) + R, lx = rx + R + (big ? 10 : 9), lw = big ? 7 : 5, wx = lx + lw * 2 + 10;
    h_discdraw(rx, cy, R);
    for (int c = 0; c < 2; c++) { /* the tip of each is red, wherever it stands */
        int n = (int)(h_share(c ? h_pr : h_pl) * tall), tip = tall * 13 / 100;
        for (int i = 0; i < tall; i++) {
            Col k = i >= n ? h_c(0x14121C) : i > n - tip ? h_c(y2k_mix(0xFFB02A, 0xFF2238, (i - (n - tip)) * 640 / (tip + 1))) : h_lev[56 + i * 180 / tall];
            box(lx + c * (lw + 1), bot - 1 - i, lw, 1, k);
        }
    }
    if (X1 - wx > 24) h_wavedraw(wx, X1 - wx - pad - 2, cy, big ? 84 : tall / 2 - 2);
    if (h > 50) { /* the loudness in dB (LUFS, near enough) on its flag */
        char b[16];
        float l = h_pow > 1e-7f ? 10 * log10f(h_pow) - 0.7f : -70;
        if (l > -69) snprintf(b, sizeof(b), "%d.%d LUFS", (int)l, abs((int)(l * 10)) % 10); else snprintf(b, sizeof(b), "-- LUFS");
        box(wx - 1, top + 1, 56, 11, h_c(0xD6E63A));
        put(wx - 1, top + 1, h_c(0x14121C)), put(wx + 54, top + 1, h_c(0x14121C)), put(wx - 1, top + 11, h_c(0x14121C)), put(wx + 54, top + 11, h_c(0x14121C));
        ui_text_box(S, F_SMALL, wx + 1, top + 1, 52, 11, b, h_c(0x12101A), AL_C);
    }
}

static void scene(App *a, Surf *s, int k, int x, int y, int w, int h)
{
    static void (*const fn[VIS_COUNT])(uint32_t) = { sc_carpet, sc_grid, sc_disc, sc_scope, sc_warp, sc_tunnel, sc_wall, sc_heat };
    S = s, X0 = x, Y0 = y, X1 = x + w, Y1 = y + h;
    s_playing = a->tr.playing, h_bpm = a->proj.bpm;
    listen(a);
    fn[k < 0 || k >= VIS_COUNT ? 0 : k](a->frame);
}

/* the visuals as glass over what goes on under them. Drawn 20 times a second and kept in between. */
void vis_glass(App *a, Surf *s, int x, int y, int w, int h, const uint32_t *under, int n, int ux, int uw)
{
    static Col *keep;
    static int kx, ky, kw, kh;
    static uint32_t kf, ksum;
    if (h < 24 || !g_set.backdrop) return;
    uint32_t sum = (uint32_t)n * 31 + g_set.backdrop;
    for (int i = 0; i < n; i++) sum = sum * 16777619u ^ under[i];
    if (keep && kx == x && ky == y && kw == w && kh == h && ksum == sum && a->frame - kf < 3) {
        for (int j = 0; j < h; j++) memcpy(s->px + (y + j) * GW + x, keep + j * w, w * sizeof(Col));
        return;
    }
    gl_panel(s, x, y, w, h, 0x211E33, 0x0E0C18);
    /* what is under it, blurred: a soft column of the tracks' colours */
    for (int j = 2; n > 0 && j < h - 2; j++) {
        int f = j * n * 256 / h, k = f >> 8, r = f & 255, k2 = k + 1 < n ? k + 1 : k;
        uint32_t c = r < 128 ? under[k] : y2k_mix(under[k], under[k2], (r - 128) * 2), g = y2k_mix(0x211E33, 0x0E0C18, j * 256 / h);
        int dip = r < 128 ? 256 - abs(r - 64) : 150;
        for (int i = -8; i < uw + 8; i++) {
            int e = i < 0 ? 8 + i : i >= uw ? uw + 7 - i : 8, xx = x + ux + i;
            if (xx > x + 1 && xx < x + w - 2 && e > 0) s->px[(y + j) * GW + xx] = (Col)(HEXC(y2k_mix(g, c, e * dip * 9 / 256)) & 0x7FFF);
        }
    }
    s_onGlass = 1;
    if (g_set.backdrop == VIS_HEAT + 1) scene(a, s, VIS_HEAT, x + 2, y + 2, w - 4, h - 4);
    else scene(a, s, g_set.backdrop - 1, x + 4, y + 4, w - 8, h - 8);
    s_onGlass = 0;
    if (!keep) keep = (Col *)malloc(GW * GH * sizeof(Col));
    if (!keep) return;
    for (int j = 0; j < h; j++) memcpy(keep + j * w, s->px + (y + j) * GW + x, w * sizeof(Col));
    kx = x, ky = y, kw = w, kh = h, kf = a->frame, ksum = sum;
}

/* the empty part of a window: the scene at half brightness, its top edge melting into the window */
void vis_backdrop(App *a, Surf *s, int x, int y, int w, int h)
{
    if (!g_set.backdrop || h < 28 || skin_is_light()) return;
    /* drawn 20 times a second and kept in between: the Channel rack stays at 60 */
    static Col *keep;
    static int kx, ky, kw, kh, kid = -1, kt = -1;
    static uint32_t kf;
    int same = keep && kx == x && ky == y && kw == w && kh == h && kid == g_set.backdrop && kt == skin_get() && a->frame - kf < 3;
    if (same) {
        for (int j = 0; j < h; j++) memcpy(s->px + (y + j) * GW + x, keep + j * w, w * sizeof(Col));
        return;
    }
    scene(a, s, g_set.backdrop - 1, x, y, w, h);
    int bright = g_set.backdrop == VIS_HEAT + 1; /* the heatwave keeps its colours: only its top edge melts */
    uint32_t bg = ui_final(C_WINBG);
    Col half = (Col)((HEXC(bg) & 0x7FFF) >> 2 & 0x1CE7);
    for (int j = 0; j < h; j++) {
        Col *d = s->px + (y + j) * GW + x;
        if (j < 10) {
            for (int i = 0; i < w; i++) {
                int c = bright ? d[i] : (d[i] >> 1) & 0x3DEF, r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31, br = (int)(bg >> 19) & 31, bgn = (int)(bg >> 11) & 31, bb = (int)(bg >> 3) & 31;
                d[i] = (Col)((br + (r - br) * (j + 1) / 11) | (bgn + (g - bgn) * (j + 1) / 11) << 5 | (bb + (b - bb) * (j + 1) / 11) << 10);
            }
        } else if (!bright) for (int i = 0; i < w; i++) d[i] = (Col)(((d[i] >> 1) & 0x3DEF) + half);
    }
    if (!keep) keep = (Col *)malloc(GW * GH * sizeof(Col));
    if (!keep) return;
    for (int j = 0; j < h; j++) memcpy(keep + j * w, s->px + (y + j) * GW + x, w * sizeof(Col));
    kx = x, ky = y, kw = w, kh = h, kid = g_set.backdrop, kt = skin_get(), kf = a->frame;
}

/* ---- the full-screen window ---- */
static int s_scene, s_from, s_info;
void vis_open(App *a)
{
    s_from = a->overlay == OV_MENU ? OV_NONE : a->overlay;
    if (g_set.backdrop) s_scene = g_set.backdrop - 1;
    s_info = 200;
    a->overlay = OV_VIS;
}

void vis_draw(App *a, Surf *s)
{
    audit_overlay(0, 0, GW, GH);
    scene(a, s, s_scene, 0, 0, GW, GH);
    if (s_info > 0 || a->statusT > 0) {
        char b[64];
        for (int j = GH - 34; j < GH; j++)
            for (int i = 0; i < GW; i++) { Col *d = s->px + j * GW + i; *d = (Col)((*d >> 2) & 0x1CE7); }
        snprintf(b, sizeof(b), "%s   %d BPM", k_scene[s_scene], a->proj.bpm);
        ui_text_box(s, F_BODY, 12, GH - 33, 320, 16, a->statusT > 0 && a->status[0] ? a->status : b, y2k_c(0xFFFFFF), AL_L);
        char h[96];
        snprintf(h, sizeof(h), "\x12 \x13 scene    \x11 play    \x10 %s    \x0F close", g_set.backdrop == s_scene + 1 ? "backdrop off" : "use as rack backdrop");
        ui_text_box(s, F_SMALL, 12, GH - 17, GW - 24, 14, h, y2k_c(0xF0D7DB), AL_L);
        s_info--;
    }
}

void vis_input(App *a, In *in)
{
    if (in->down) s_info = 200;
    int d = (in->rep & BT_RIGHT) || in->rTap ? 1 : (in->rep & BT_LEFT) || in->lTap ? -1 : 0;
    if (d) s_scene = (s_scene + d + VIS_COUNT) % VIS_COUNT, a->statusT = 0;
    if (in->down & BT_TRI) {
        g_set.backdrop = g_set.backdrop == s_scene + 1 ? 0 : s_scene + 1;
        char b[64];
        snprintf(b, sizeof(b), g_set.backdrop ? "%s now moves under the Channel rack" : "Rack backdrop off", k_scene[s_scene]);
        settings_save();
        app_status(a, b);
    }
    if (in->down & (BT_CIR | BT_CRO)) a->overlay = s_from, a->statusT = 0;
}
