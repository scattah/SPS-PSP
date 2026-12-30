#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "pfl.h"
#include "skin.h"
#include "y2k.h"
#include "flame.h"

#define HALF 20
#define ROWS 200
#define TOUCHES 24
#define LIFE 60 /* frames a burn lasts */

static uint8_t s_noise[64 * 64];
static float s_exp[128];                    /* e^-(r*r*.9) for r = i / 32 */
static uint16_t s_flame[256];               /* heat to colour (raw 555) */
static uint8_t s_alpha[256];                /* ... and how much it covers, 0..16 */
static int s_ready;
static FlameTouch s_t[FLAME_LISTS][TOUCHES];
static int s_next[FLAME_LISTS];

static void init(void)
{
    uint32_t r = 1977;
    for (int i = 0; i < 64 * 64; i++) r = r * 1103515245u + 12345u, s_noise[i] = (uint8_t)(r >> 16);
    for (int i = 0; i < 128; i++) { float v = i / 32.0f; s_exp[i] = expf(-v * v * 0.9f); }
    static const struct { uint8_t at; uint32_t c; uint8_t a; } st[] = { { 0, 0x500400, 0 }, { 30, 0x780A04, 3 }, { 72, 0xC81E06, 9 }, { 118, 0xFF5A0C, 14 }, { 168, 0xFF9C1E, 16 },
        { 214, 0xFFD24A, 16 }, { 255, 0xFFF0B4, 16 } };
    for (int i = 0, k = 0; i < 256; i++) {
        while (k < 5 && i > st[k + 1].at) k++;
        int f = (i - st[k].at) * 256 / (st[k + 1].at - st[k].at);
        f = f < 0 ? 0 : f > 256 ? 256 : f;
        s_flame[i] = (uint16_t)(HEXC(y2k_mix(st[k].c, st[k + 1].c, f)) & 0x7FFF);
        s_alpha[i] = (uint8_t)(st[k].a + ((st[k + 1].a - st[k].a) * f >> 8));
    }
    s_ready = 1;
}

/* smooth noise 0..1, repeating every 64; x and y are positive */
static inline float noise(float x, float y)
{
    int fx = (int)(x * 256), fy = (int)(y * 256), ix = (fx >> 8) & 63, iy = (fy >> 8) & 63, u = fx & 255, v = fy & 255, jx = (ix + 1) & 63, jy = (iy + 1) & 63;
    const uint8_t *a = s_noise + iy * 64, *b = s_noise + jy * 64;
    int t = a[ix] * 256 + (a[jx] - a[ix]) * u, l = b[ix] * 256 + (b[jx] - b[ix]) * u;
    return (float)(t + ((l - t) >> 8) * v) * (1.0f / 65280);
}

static inline void over(Surf *s, int x, int y, Col c, int a)
{
    Col *p = s->px + y * GW + x, d = skin_map(*p);
    if (a >= 16) { *p = c; return; }
    int r = d & 31, g = (d >> 5) & 31, b = (d >> 10) & 31;
    r += (((c & 31) - r) * a) >> 4, g += ((((c >> 5) & 31) - g) * a) >> 4, b += ((((c >> 10) & 31) - b) * a) >> 4;
    *p = (Col)(r | g << 5 | b << 10);
}

void flame_touch(int l, int x, int y, int x0, int y0, int x1, int y1, int power, uint32_t frame)
{
    for (int i = 0; i < TOUCHES; i++) { /* one place burns once */
        FlameTouch *t = &s_t[l][i];
        if (t->power && frame - t->at < 10 && abs(t->x - x) < 5 && abs(t->y - y) < 5) return;
    }
    FlameTouch *t = &s_t[l][s_next[l]];
    s_next[l] = (s_next[l] + 1) % TOUCHES;
    t->x = (int16_t)x, t->y = (int16_t)y, t->x0 = (int16_t)x0, t->y0 = (int16_t)y0, t->x1 = (int16_t)x1, t->y1 = (int16_t)y1;
    t->power = (uint8_t)(power < 40 ? 40 : power > 255 ? 255 : power), t->at = frame;
}
void flame_clear(int l) { memset(s_t[l], 0, sizeof(s_t[l])); }

/* the paper round a touched note, burnt away */
static void burn(Surf *s, const FlameTouch *t, int line, int L, int R, int Y0, int Y1, uint32_t frame)
{
    float age = (float)(frame - t->at) / LIFE, pw = t->power / 255.0f;
    float size = (3.0f + 6.0f * pw) * sqrtf(age * 2.4f + 0.12f > 1 ? 1 : age * 2.4f + 0.12f) * (age > 0.6f ? (1 - age) / 0.4f : 1);
    int rad = (int)(size * 1.6f) + 3;
    for (int y = t->y - rad; y <= t->y + rad; y++) {
        if (y < t->y0 || y > t->y1 || y < Y0 || y > Y1) continue;
        for (int x = t->x - rad; x <= t->x + rad; x++) {
            if (x < t->x0 || x > t->x1 || x < L || x > R || x > line) continue;
            float rag = noise(x * 0.31f + 20, y * 0.31f + 20) * 1.3f - 0.65f, dx = (float)(x - t->x), dy = (float)(y - t->y) * 1.1f;
            float in = size * (1 + rag) - sqrtf(dx * dx + dy * dy);
            if (in > 1.3f) over(s, x, y, (Col)(HEXC(0x0E0A08) & 0x7FFF), (int)(14 * (1 - age * age)));
            else if (in > -0.2f) { /* the ember along the edge */
                int h = (int)((190 + 65 * noise(x * 0.7f + frame * 0.05f, y * 0.7f + 9)) * (1 - age * 0.8f));
                over(s, x, y, s_flame[h], s_alpha[h]);
            } else if (in > -3) over(s, x, y, (Col)(HEXC(0x4A1C08) & 0x7FFF), (int)(6 * (1 - age)));
        }
    }
}

void flame_draw(Surf *s, int l, int cx, int y0, int y1, int L, int R, uint32_t frame)
{
    static uint8_t heat[FLAME_LISTS][ROWS][HALF * 2 + 1];
    static uint32_t made[FLAME_LISTS];
    if (!s_ready) init();
    if (y1 - y0 >= ROWS) y1 = y0 + ROWS - 1;
    FlameTouch *T = s_t[l];
    for (int i = 0; i < TOUCHES; i++) {
        if (T[i].power && frame - T[i].at >= LIFE) T[i].power = 0;
        if (T[i].power && abs(T[i].x - cx) < 60) burn(s, &T[i], cx, L, R, y0, y1, frame);
    }
    /* the light it throws on what is round it */
    for (int y = y0; y <= y1; y++)
        for (int d = -7; d <= 7; d++) {
            int x = cx + d, a = 3 - abs(d) / 3;
            if (x >= L && x <= R && a > 0) over(s, x, y, (Col)(HEXC(0xE04410) & 0x7FFF), a);
        }

    if (frame - made[l] > 1 || !made[l]) { /* thirty pictures a second */
        made[l] = frame ? frame : 1;
        float t = (float)(frame % 36000) / 60.0f;
        for (int y = y0; y <= y1; y++) {
            uint8_t *row = heat[l][y - y0];
            float fire = 0.36f;
            for (int i = 0; i < TOUCHES; i++) {
                if (!T[i].power) continue;
                float age = (float)(frame - T[i].at) / 60, pw = T[i].power / 255.0f, up = (float)(T[i].y - y), tall = (12 + 26 * pw) * (0.4f + age * 6 > 1 ? 1 : 0.4f + age * 6);
                float f = up >= 0 ? 1 - up / tall : 1 + up / 9;
                if (f <= 0 || age > 0.7f) continue;
                f *= (0.6f + 0.4f * pw) * (age > 0.3f ? (0.7f - age) / 0.4f : 1);
                if (f > fire) fire = f;
            }
            float at[2], wd[2], hot[2], sw = 3.4f + 1.6f * fire;
            for (int k = 0; k < 2; k++) {
                float turn = y * 0.082f + t * 3.0f + k * 3.14159f, c = cosf(turn), depth = 0.5f + 0.5f * c;
                float feed = noise(y * 0.11f + t * 5.2f, 31 + 11.0f * k), wav = noise(y * 0.07f + t * 3.4f, 7 + 19.0f * k) - 0.5f;
                at[k] = sinf(turn) * sw + wav * (0.8f + 4.5f * fire);
                wd[k] = 1.0f / (0.62f + 0.42f * depth + 1.7f * fire * (0.45f + 0.8f * feed) * (0.55f + 0.45f * depth));
                hot[k] = (0.50f + 0.42f * depth) * (0.78f + 0.4f * feed) + 0.42f * fire;
            }
            int far = 6 + (int)(13 * fire);
            memset(row, 0, HALF * 2 + 1);
            float fade = 1 / (1.6f + 5.0f * fire);
            for (int i = -far; i <= far; i++) {
                float h = 0, sh = noise(i * 0.24f + 30, y * 0.085f + t * 7.5f) * 0.6f + noise(i * 0.6f + 40, y * 0.19f + t * 13) * 0.4f;
                sh = (sh - 0.60f + 0.36f * fire) * 3.2f, sh = sh < 0 ? 0 : sh > 1 ? 1 : sh;
                for (int k = 0; k < 2; k++) {
                    float d = fabsf(i - at[k]), r = d * wd[k], v = r < 3.9f ? s_exp[(int)(r * 32)] * hot[k] : 0;
                    float lick = 1 - d * fade * 0.55f;
                    if (lick > 0) { lick = lick * lick * sh * (0.34f + 0.85f * fire); v = v > lick ? v + 0.2f * lick : lick + 0.2f * v; }
                    if (v > h) h = v;
                }
                row[HALF + i] = (uint8_t)(h > 1 ? 255 : (int)(h * 255));
            }
        }
    }
    for (int y = y0; y <= y1; y++) {
        const uint8_t *row = heat[l][y - y0];
        for (int i = 0; i < HALF * 2 + 1; i++) {
            int a = s_alpha[row[i]], x = cx - HALF + i;
            if (a && x >= L && x <= R) over(s, x, y, s_flame[row[i]], a);
        }
    }
    /* the sparks */
    for (int i = 0; i < TOUCHES; i++) {
        if (!T[i].power) continue;
        for (int k = 0; k < 5; k++) {
            uint32_t r = (uint32_t)(T[i].at * 31 + i * 77 + k * 7919) * 2654435761u;
            float life = (float)(frame - T[i].at) / (18 + (r >> 27)), out = 1 - (1 - life) * (1 - life);
            if (life >= 1) continue;
            int x = T[i].x + (int)(((int)((r >> 8) & 63) - 32) * out), y = T[i].y - (int)((8 + ((r >> 16) & 31)) * out);
            if (x >= L && x <= R && y >= y0 && y <= y1) over(s, x, y, s_flame[(int)(250 - 130 * life)], (int)(16 * (1 - life * life)));
        }
    }
}
