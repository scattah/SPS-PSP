#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "spsfx.h"
#include "engine.h"

#define TRACKS (DSFL_MIX_INSERTS + 1)
#define DMAX_SEC 0.5f
#define TWO_PI 6.28318531f

typedef struct {
    float s1[2], s2[2];          /* filter / tone state */
    float hold[2];               /* lo-fi */
    int holdN;
    float ap[2][4], apLast[2];   /* phaser */
    float env;                   /* compressor */
    float ph;                    /* lfo phase 0..1 */
    float *buf;                  /* delay line, stereo interleaved */
    int blen, w;
    uint8_t type;
} St;

static St s_st[TRACKS][FX_SLOTS];

static const char *const k_name[FXT_COUNT] = { "Off", "Filter", "Drive", "Lo-Fi", "Chorus", "Phaser", "Compressor", "Widener", "Tremolo",
    "Delay", "Flanger", "Limiter", "Exciter", "Tone EQ" };

const char *spsfx_name(int t) { return t >= 0 && t < FXT_COUNT ? k_name[t] : "?"; }

int spsfx_params(int t, const char **la, const char **lb, const char **lc)
{
    static const char *const L[FXT_COUNT][3] = {
        { 0, 0, 0 }, { "CUT", "RES", "MODE" }, { "DRIVE", "TONE", "OUT" }, { "BITS", "RATE", 0 }, { "SPEED", "DEPTH", 0 },
        { "SPEED", "DEPTH", "FDBK" }, { "THRES", "RATIO", "GAIN" }, { "WIDTH", 0, 0 }, { "SPEED", "DEPTH", "PAN" },
        { "TIME", "FDBK", "PING" }, { "SPEED", "DEPTH", "FDBK" }, { "GAIN", "CEIL", "REL" }, { "AMT", "FREQ", "AIR" },
        { "LOW", "MID", "HIGH" } };
    if (t <= 0 || t >= FXT_COUNT) return 0;
    *la = L[t][0], *lb = L[t][1], *lc = L[t][2];
    return L[t][2] ? 3 : L[t][1] ? 2 : 1;
}

/* parameter curves, 0..127 in */
static float f_cut(int v) { return 30.0f * powf(2.0f, v * 9.3f / 127.0f); }
static float f_rate(int v) { return 0.05f * powf(2.0f, v * 8.3f / 127.0f); }     /* 0.05 .. 16 Hz */
static float f_ms(int v) { return 10.0f + v * 490.0f / 127.0f; }
static int f_bits(int v) { return 16 - v * 14 / 127; }
static int f_down(int v) { return 1 + v * 39 / 127; }
static float f_thr_db(int v) { return -v * 40.0f / 127.0f; }
static float f_ratio(int v) { return 1.0f + v * 19.0f / 127.0f; }
static int f_mode(int v) { return v < 43 ? 0 : v < 85 ? 1 : 2; }

void spsfx_value(int t, int which, int v, char *o, int n)
{
    float hz;
    switch (t * 4 + which) {
    case FXT_FILTER * 4 + 0: hz = f_cut(v); if (hz >= 1000) snprintf(o, n, "%.1fk", hz / 1000); else snprintf(o, n, "%dHz", (int)hz); return;
    case FXT_FILTER * 4 + 2: snprintf(o, n, "%s", f_mode(v) == 0 ? "Low" : f_mode(v) == 1 ? "Band" : "High"); return;
    case FXT_LOFI * 4 + 0: snprintf(o, n, "%dbit", f_bits(v)); return;
    case FXT_LOFI * 4 + 1: snprintf(o, n, "1/%d", f_down(v)); return;
    case FXT_CHORUS * 4 + 0: case FXT_PHASER * 4 + 0: case FXT_TREM * 4 + 0: case FXT_FLANGER * 4 + 0:
        snprintf(o, n, "%.2fHz", f_rate(v)); return;
    case FXT_COMP * 4 + 0: snprintf(o, n, "%ddB", (int)f_thr_db(v)); return;
    case FXT_COMP * 4 + 1: snprintf(o, n, "%.1f:1", f_ratio(v)); return;
    case FXT_COMP * 4 + 2: snprintf(o, n, "+%ddB", v * 24 / 127); return;
    case FXT_WIDE * 4 + 0: snprintf(o, n, "%d%%", v * 200 / 127); return;
    case FXT_DELAY * 4 + 0: snprintf(o, n, "%dms", (int)f_ms(v)); return;
    case FXT_DELAY * 4 + 1: case FXT_PHASER * 4 + 2: case FXT_FLANGER * 4 + 2: snprintf(o, n, "%d%%", v * 90 / 127); return;
    case FXT_LIMIT * 4 + 0: snprintf(o, n, "+%.1fdB", v * 18.0f / 127); return;
    case FXT_LIMIT * 4 + 1: snprintf(o, n, "%.1fdB", -12.0f + v * 12.0f / 127); return;
    case FXT_LIMIT * 4 + 2: snprintf(o, n, "%dms", 10 + v * 490 / 127); return;
    case FXT_EXCITE * 4 + 1: hz = 1000 + v * 7000.0f / 127; snprintf(o, n, "%.1fk", hz / 1000); return;
    case FXT_TONE * 4 + 0: case FXT_TONE * 4 + 1: case FXT_TONE * 4 + 2: snprintf(o, n, "%+ddB", (v - 64) * 12 / 63); return;
    }
    snprintf(o, n, "%d%%", v * 100 / 127);
}

void spsfx_defaults(FxSlot *f, int t)
{
    static const uint8_t D[FXT_COUNT][4] = {
        { 0, 0, 0, 0 }, { 127, 80, 30, 0 }, { 127, 50, 90, 70 }, { 127, 70, 40, 0 }, { 64, 40, 60, 0 }, { 80, 50, 80, 60 },
        { 127, 60, 50, 30 }, { 127, 90, 0, 0 }, { 127, 70, 60, 0 }, { 50, 50, 50, 60 }, { 70, 30, 70, 70 },
        { 127, 42, 124, 30 }, { 127, 40, 70, 40 }, { 127, 70, 62, 70 } };
    f->type = (uint8_t)(t < 0 || t >= FXT_COUNT ? 0 : t);
    f->mix = D[f->type][0], f->a = D[f->type][1], f->b = D[f->type][2], f->c = D[f->type][3];
}

void spsfx_master_chain(FxSlot *s)
{
    /* Tone EQ: a little low and top, a touch less mid. Compressor: -9 dB, 2:1, +3 dB, a gentle glue.
       Limiter: +6 dB into a -0.3 dB ceiling, 80 ms release. */
    spsfx_defaults(&s[0], FXT_TONE), s[0].a = 74, s[0].b = 60, s[0].c = 72;
    spsfx_defaults(&s[1], FXT_COMP), s[1].mix = 127, s[1].a = 29, s[1].b = 7, s[1].c = 16;
    spsfx_defaults(&s[2], FXT_LIMIT), s[2].a = 42, s[2].b = 124, s[2].c = 18;
}

void spsfx_reset(void)
{
    for (int k = 0; k < TRACKS; k++)
        for (int s = 0; s < FX_SLOTS; s++) {
            St *st = &s_st[k][s];
            float *b = st->buf;
            int bl = st->blen;
            memset(st, 0, sizeof(*st));
            st->buf = b, st->blen = bl;
            if (b) memset(b, 0, (size_t)bl * 2 * sizeof(float));
        }
}

static int need_buf(St *st, uint32_t rate)
{
    if (st->buf) return 1;
    st->blen = (int)(rate * DMAX_SEC) + 4;
    st->buf = (float *)calloc((size_t)st->blen * 2, sizeof(float));
    if (!st->buf) st->blen = 0;
    return st->buf != NULL;
}

static float rd(const St *st, int ch, float back)
{
    float p = (float)st->w - back;
    while (p < 0) p += st->blen;
    int i0 = (int)p, i1 = i0 + 1 >= st->blen ? 0 : i0 + 1;
    float fr = p - i0;
    return st->buf[i0 * 2 + ch] * (1 - fr) + st->buf[i1 * 2 + ch] * fr;
}

/* cheap tanh: exact enough for a saturator, no libm call per sample */
static inline float sat(float x)
{
    if (x > 3) return 1;
    if (x < -3) return -1;
    float x2 = x * x;
    return x * (27 + x2) / (27 + 9 * x2);
}

static inline float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }

void spsfx_process(const FxSlot *f, int k, int slot, int32_t *l, int32_t *r, uint32_t n, uint32_t rate)
{
    if (!f->type || f->type >= FXT_COUNT || k < 0 || k >= TRACKS || slot < 0 || slot >= FX_SLOTS) return;
    St *st = &s_st[k][slot];
    if (st->type != f->type) {   /* new effect in this slot: start from silence */
        float *b = st->buf;
        int bl = st->blen;
        memset(st, 0, sizeof(*st));
        st->buf = b, st->blen = bl, st->type = f->type;
        if (b) memset(b, 0, (size_t)bl * 2 * sizeof(float));
    }
    const float sr = (float)rate, wet = f->mix / 127.0f, dry = 1.0f - wet, A = f->a / 127.0f, B = f->b / 127.0f, C = f->c / 127.0f;
    int32_t *io[2] = { l, r };

    switch (f->type) {
    case FXT_FILTER: {
        float g = tanf(3.14159265f * clampf(f_cut(f->a), 20, sr * 0.45f) / sr), kq = 2.0f - 1.9f * B;
        float a1 = 1.0f / (1.0f + g * (g + kq)), a2 = g * a1, a3 = g * a2;
        int mode = f_mode(f->c);
        for (int ch = 0; ch < 2; ch++) {
            float ic1 = st->s1[ch], ic2 = st->s2[ch];
            for (uint32_t i = 0; i < n; i++) {
                float x = io[ch][i] * (1.0f / 32768);
                float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
                ic1 = 2 * v1 - ic1, ic2 = 2 * v2 - ic2;
                float y = mode == 0 ? v2 : mode == 1 ? v1 : x - kq * v1 - v2;
                io[ch][i] = (int32_t)((x * dry + y * wet) * 32768);
            }
            st->s1[ch] = ic1 + 1e-18f, st->s2[ch] = ic2 + 1e-18f;
        }
        break;
    }
    case FXT_DRIVE: {
        float gain = powf(40.0f, A), out = C * 1.1f, lp = 1.0f - expf(-TWO_PI * (800.0f + B * 17000.0f) / sr);
        float comp = 1.0f / sat(gain < 1 ? 1 : gain);
        for (int ch = 0; ch < 2; ch++) {
            float z = st->s1[ch];
            for (uint32_t i = 0; i < n; i++) {
                float x = io[ch][i] * (1.0f / 32768), y = sat(x * gain) * comp;
                z += (y - z) * lp;
                io[ch][i] = (int32_t)((x * dry + z * out * wet) * 32768);
            }
            st->s1[ch] = z + 1e-18f;
        }
        break;
    }
    case FXT_LOFI: {
        int bits = f_bits(f->a), down = f_down(f->b);
        float q = (float)(1 << (bits - 1));
        for (uint32_t i = 0; i < n; i++) {
            if (st->holdN <= 0) {
                st->holdN = down;
                for (int ch = 0; ch < 2; ch++) st->hold[ch] = floorf(io[ch][i] * (1.0f / 32768) * q + 0.5f) / q;
            }
            st->holdN--;
            for (int ch = 0; ch < 2; ch++) io[ch][i] = (int32_t)((io[ch][i] * (1.0f / 32768) * dry + st->hold[ch] * wet) * 32768);
        }
        break;
    }
    case FXT_CHORUS: case FXT_FLANGER: case FXT_DELAY: {
        if (!need_buf(st, rate)) break;
        int fl = f->type == FXT_FLANGER, de = f->type == FXT_DELAY;
        float inc = f_rate(f->a) / sr, base = (fl ? 0.0015f : 0.015f) * sr, dep = (fl ? 0.003f : 0.008f) * sr * B;
        float fb = de ? f->b * 0.9f / 127.0f : fl ? f->c * 0.9f / 127.0f : 0.0f;
        float dsm = clampf(f_ms(f->a) * 0.001f * sr, 4, st->blen - 4), ping = C;
        for (uint32_t i = 0; i < n; i++) {
            float x[2] = { io[0][i] * (1.0f / 32768), io[1][i] * (1.0f / 32768) }, y[2];
            if (de) {
                float dl = rd(st, 0, dsm), dr = rd(st, 1, dsm);
                y[0] = dl, y[1] = dr;
                /* ping-pong: feed each side into the other by PING */
                float inL = x[0] + (dl * (1 - ping) + dr * ping) * fb, inR = x[1] + (dr * (1 - ping) + dl * ping) * fb;
                st->buf[st->w * 2] = inL, st->buf[st->w * 2 + 1] = inR;
            } else {
                if (!(i & 15)) {
                    st->hold[0] = 0.5f + 0.5f * sinf(TWO_PI * st->ph);
                    st->hold[1] = 0.5f + 0.5f * sinf(TWO_PI * (st->ph + 0.25f));
                }
                for (int ch = 0; ch < 2; ch++) {
                    float m = st->hold[ch];
                    y[ch] = rd(st, ch, base + dep * m + 1);
                    st->buf[st->w * 2 + ch] = x[ch] + y[ch] * fb;
                }
                st->ph += inc;
                if (st->ph >= 1) st->ph -= 1;
            }
            if (++st->w >= st->blen) st->w = 0;
            for (int ch = 0; ch < 2; ch++) io[ch][i] = (int32_t)((x[ch] * (de ? 1.0f : dry) + y[ch] * wet) * 32768);
        }
        break;
    }
    case FXT_PHASER: {
        float inc = f_rate(f->a) / sr, fb = C * 0.85f;
        float co = 0;
        for (uint32_t i = 0; i < n; i++) {
            if (!(i & 15)) {
                float m = 0.5f + 0.5f * sinf(TWO_PI * st->ph);
                float fc = 300.0f + (200.0f + 3000.0f * B) * m, t = tanf(3.14159265f * fc / sr);
                co = (t - 1) / (t + 1);
            }
            st->ph += inc;
            if (st->ph >= 1) st->ph -= 1;
            for (int ch = 0; ch < 2; ch++) {
                float x = io[ch][i] * (1.0f / 32768), v = x + st->apLast[ch] * fb;
                for (int s = 0; s < 4; s++) {
                    float o = co * v + st->ap[ch][s];
                    st->ap[ch][s] = v - co * o + 1e-18f;
                    v = o;
                }
                st->apLast[ch] = v;
                io[ch][i] = (int32_t)((x * dry + (x + v) * 0.5f * wet) * 32768);
            }
        }
        break;
    }
    case FXT_COMP: {
        float thr = powf(10.0f, f_thr_db(f->a) / 20.0f), ratio = f_ratio(f->b), mk = powf(10.0f, (f->c * 24.0f / 127.0f) / 20.0f);
        float at = expf(-1.0f / (0.005f * sr)), re = expf(-1.0f / (0.12f * sr)), e = st->env, g = mk;
        for (uint32_t i = 0; i < n; i++) {
            float xl = io[0][i] * (1.0f / 32768), xr = io[1][i] * (1.0f / 32768), pk = fabsf(xl) > fabsf(xr) ? fabsf(xl) : fabsf(xr);
            e = pk > e ? at * e + (1 - at) * pk : re * e + (1 - re) * pk;
            if (!(i & 15)) g = (e > thr ? powf(e / thr, 1.0f / ratio - 1.0f) : 1.0f) * mk;
            io[0][i] = (int32_t)((xl * dry + xl * g * wet) * 32768);
            io[1][i] = (int32_t)((xr * dry + xr * g * wet) * 32768);
        }
        st->env = e + 1e-18f;
        break;
    }
    case FXT_WIDE: {
        float w = A * 2.0f;
        for (uint32_t i = 0; i < n; i++) {
            float xl = io[0][i], xr = io[1][i], mid = (xl + xr) * 0.5f, side = (xl - xr) * 0.5f * w;
            io[0][i] = (int32_t)(xl * dry + (mid + side) * wet);
            io[1][i] = (int32_t)(xr * dry + (mid - side) * wet);
        }
        break;
    }
    case FXT_LIMIT: {
        /* peak limiter: instant attack (never over the ceiling), smooth release, then a hard safety clip */
        float gain = powf(10.0f, f->a * 18.0f / 127.0f / 20.0f), ceil = powf(10.0f, (-12.0f + f->b * 12.0f / 127.0f) / 20.0f);
        float rel = expf(-1.0f / ((0.010f + f->c * 0.49f / 127.0f) * sr)), g = st->env > 0 ? st->env : 1.0f;
        for (uint32_t i = 0; i < n; i++) {
            float xl = io[0][i] * (1.0f / 32768) * gain, xr = io[1][i] * (1.0f / 32768) * gain;
            float pk = fabsf(xl) > fabsf(xr) ? fabsf(xl) : fabsf(xr), want = pk > ceil ? ceil / pk : 1.0f;
            g = want < g ? want : want + (g - want) * rel;
            float yl = clampf(xl * g, -ceil, ceil), yr = clampf(xr * g, -ceil, ceil);
            io[0][i] = (int32_t)((xl * dry + yl * wet) * 32768);
            io[1][i] = (int32_t)((xr * dry + yr * wet) * 32768);
        }
        st->env = g;
        break;
    }
    case FXT_EXCITE: {
        /* the top end above FREQ, saturated so it grows new harmonics, mixed back in; AIR adds a 12 kHz lift */
        float c1 = 1.0f - expf(-TWO_PI * (1000.0f + B * 7000.0f) / sr), c2 = 1.0f - expf(-TWO_PI * 12000.0f / sr);
        float amt = A * 1.2f, air = C * 0.8f;
        for (int ch = 0; ch < 2; ch++) {
            float z1 = st->s1[ch], z2 = st->s2[ch];
            for (uint32_t i = 0; i < n; i++) {
                float x = io[ch][i] * (1.0f / 32768);
                z1 += (x - z1) * c1;
                z2 += (x - z2) * c2;
                float hi = x - z1, top = x - z2, y = x + sat(hi * 3.0f) * 0.33f * amt + top * air;
                io[ch][i] = (int32_t)((x * dry + y * wet) * 32768);
            }
            st->s1[ch] = z1 + 1e-18f, st->s2[ch] = z2 + 1e-18f;
        }
        break;
    }
    case FXT_TONE: {
        /* low shelf (below 120 Hz), mid band (400 Hz - 3 kHz) and high shelf (above 7 kHz), +/-12 dB each */
        float gl = powf(10.0f, (f->a - 64) * 12.0f / 63.0f / 20.0f) - 1, gm = powf(10.0f, (f->b - 64) * 12.0f / 63.0f / 20.0f) - 1;
        float gh = powf(10.0f, (f->c - 64) * 12.0f / 63.0f / 20.0f) - 1;
        float cl = 1.0f - expf(-TWO_PI * 120.0f / sr), cm1 = 1.0f - expf(-TWO_PI * 400.0f / sr), cm2 = 1.0f - expf(-TWO_PI * 3000.0f / sr);
        float ch7 = 1.0f - expf(-TWO_PI * 7000.0f / sr);
        for (int ch = 0; ch < 2; ch++) {
            float zl = st->s1[ch], za = st->s2[ch], zb = st->ap[ch][0], zh = st->ap[ch][1];
            for (uint32_t i = 0; i < n; i++) {
                float x = io[ch][i] * (1.0f / 32768);
                zl += (x - zl) * cl;
                za += (x - za) * cm1;
                zb += (x - zb) * cm2;
                zh += (x - zh) * ch7;
                float y = x + zl * gl + (zb - za) * gm + (x - zh) * gh;
                io[ch][i] = (int32_t)((x * dry + y * wet) * 32768);
            }
            st->s1[ch] = zl + 1e-18f, st->s2[ch] = za + 1e-18f, st->ap[ch][0] = zb + 1e-18f, st->ap[ch][1] = zh + 1e-18f;
        }
        break;
    }
    case FXT_TREM: {
        float inc = f_rate(f->a) / sr;
        float gl = 1, gr = 1;
        for (uint32_t i = 0; i < n; i++) {
            if (!(i & 15)) {
                float sL = sinf(TWO_PI * st->ph), sR = sinf(TWO_PI * (st->ph + 0.5f * C));
                gl = 1.0f - B * (0.5f - 0.5f * sL), gr = 1.0f - B * (0.5f - 0.5f * sR);
            }
            st->ph += inc;
            if (st->ph >= 1) st->ph -= 1;
            io[0][i] = (int32_t)(io[0][i] * (dry + gl * wet));
            io[1][i] = (int32_t)(io[1][i] * (dry + gr * wet));
        }
        break;
    }
    }
    /* keep the track inside the range the rest of the mixer expects */
    for (int ch = 0; ch < 2; ch++)
        for (uint32_t i = 0; i < n; i++) {
            int32_t v = io[ch][i];
            io[ch][i] = v > 131071 ? 131071 : v < -131071 ? -131071 : v;
        }
}
