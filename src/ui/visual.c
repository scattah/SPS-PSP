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

static const char *const k_scene[VIS_COUNT] = { "Carpet", "Neon grid", "Spinning disc", "Scope", "Warp", "Shape tunnel", "LED wall" };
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

static void scene(App *a, Surf *s, int k, int x, int y, int w, int h)
{
    static void (*const fn[VIS_COUNT])(uint32_t) = { sc_carpet, sc_grid, sc_disc, sc_scope, sc_warp, sc_tunnel, sc_wall };
    S = s, X0 = x, Y0 = y, X1 = x + w, Y1 = y + h;
    listen(a);
    fn[k < 0 || k >= VIS_COUNT ? 0 : k](a->frame);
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
    uint32_t bg = ui_final(C_WINBG);
    Col half = (Col)((HEXC(bg) & 0x7FFF) >> 2 & 0x1CE7);
    for (int j = 0; j < h; j++) {
        Col *d = s->px + (y + j) * GW + x;
        if (j < 10) {
            for (int i = 0; i < w; i++) {
                int c = (d[i] >> 1) & 0x3DEF, r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31, br = (int)(bg >> 19) & 31, bgn = (int)(bg >> 11) & 31, bb = (int)(bg >> 3) & 31;
                d[i] = (Col)((br + (r - br) * (j + 1) / 11) | (bgn + (g - bgn) * (j + 1) / 11) << 5 | (bb + (b - bb) * (j + 1) / 11) << 10);
            }
        } else for (int i = 0; i < w; i++) d[i] = (Col)(((d[i] >> 1) & 0x3DEF) + half);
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
