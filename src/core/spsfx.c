#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "spsfx.h"
#include "engine.h"

#define TRACKS (DSFL_MIX_INSERTS + 1)
#define DMAX_SEC 0.5f
#define DLONG_SEC 1.0f      /* the tempo-synced ones hold up to a second */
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
    int ix[12];                  /* reverb: where each comb and allpass is in its own piece of buf */
    uint8_t type;
} St;

static St s_st[TRACKS][FX_SLOTS];

static const char *const k_name[FXT_COUNT] = { "Off", "Filter", "Drive", "Lo-Fi", "Chorus", "Phaser", "Compressor", "Widener", "Tremolo",
    "Delay", "Flanger", "Limiter", "Exciter", "Tone EQ", "Reverb", "Tape Echo", "Reverse", "Pump", "Step Gate", "Noise Gate",
    "Auto Wah", "Ring Mod", "Resonator", "Rotary", "Vinyl", "Radio", "Wavefolder", "Sub Boost", "Punch" };

const char *spsfx_name(int t) { return t >= 0 && t < FXT_COUNT ? k_name[t] : "?"; }

int spsfx_params(int t, const char **la, const char **lb, const char **lc)
{
    static const char *const L[FXT_COUNT][3] = {
        { 0, 0, 0 }, { "CUT", "RES", "MODE" }, { "DRIVE", "TONE", "OUT" }, { "BITS", "RATE", 0 }, { "SPEED", "DEPTH", 0 },
        { "SPEED", "DEPTH", "FDBK" }, { "THRES", "RATIO", "GAIN" }, { "WIDTH", 0, 0 }, { "SPEED", "DEPTH", "PAN" },
        { "TIME", "FDBK", "PING" }, { "SPEED", "DEPTH", "FDBK" }, { "GAIN", "CEIL", "REL" }, { "AMT", "FREQ", "AIR" },
        { "LOW", "MID", "HIGH" },
        { "SIZE", "DAMP", "WIDTH" }, { "TIME", "FDBK", "DIRT" }, { "SIZE", "FADE", 0 }, { "RATE", "DEPTH", "CURVE" },
        { "RATE", "DEPTH", "LENGTH" }, { "THRES", "REL", 0 }, { "SENS", "RES", "RANGE" }, { "FREQ", "SPREAD", 0 },
        { "NOTE", "DECAY", "BRIGHT" }, { "SPEED", "DEPTH", "HORN" }, { "DUST", "WOW", "TONE" }, { "LOW", "HIGH", "DIRT" },
        { "FOLD", "BIAS", "TONE" }, { "AMT", "FREQ", "DRIVE" }, { "ATTACK", "BODY", "OUT" } };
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
static const struct { const char *n; float beats; } k_div[9] = { { "1/2", 2 }, { "1/4.", 1.5f }, { "1/4", 1 }, { "1/8.", 0.75f }, { "1/8", 0.5f },
    { "1/8T", 1.0f / 3 }, { "1/16", 0.25f }, { "1/16T", 1.0f / 6 }, { "1/32", 0.125f } };
static int f_div(int v) { return v * 9 / 128; }
static float f_ring(int v) { return 20.0f * powf(2.0f, v * 7.7f / 127.0f); }      /* 20 Hz .. 4 kHz */
static int f_note(int v) { return 24 + v * 60 / 127; }                            /* C1 .. C6 */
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
    case FXT_TAPE * 4 + 0: case FXT_REVERSE * 4 + 0: case FXT_PUMP * 4 + 0: case FXT_GATE * 4 + 0: snprintf(o, n, "%s", k_div[f_div(v)].n); return;
    case FXT_NGATE * 4 + 0: snprintf(o, n, "%ddB", -70 + v * 60 / 127); return;
    case FXT_NGATE * 4 + 1: snprintf(o, n, "%dms", 10 + v * 490 / 127); return;
    case FXT_RING * 4 + 0: hz = f_ring(v); if (hz >= 1000) snprintf(o, n, "%.1fk", hz / 1000); else snprintf(o, n, "%dHz", (int)hz); return;
    case FXT_RESON * 4 + 0: {
        static const char *const nn[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        snprintf(o, n, "%s%d", nn[f_note(v) % 12], f_note(v) / 12 - 1);
        return;
    }
    case FXT_ROTARY * 4 + 0: snprintf(o, n, "%.1fHz", 0.5f + v * 7.5f / 127); return;
    case FXT_RADIO * 4 + 0: snprintf(o, n, "%dHz", 80 + v * 920 / 127); return;
    case FXT_RADIO * 4 + 1: snprintf(o, n, "%.1fk", 1.0f + v * 7.0f / 127); return;
    case FXT_SUB * 4 + 1: snprintf(o, n, "%dHz", 60 + v * 140 / 127); return;
    case FXT_PUNCH * 4 + 0: case FXT_PUNCH * 4 + 1: case FXT_PUNCH * 4 + 2: snprintf(o, n, "%+d%%", (v - 64) * 100 / 63); return;
    }
    snprintf(o, n, "%d%%", v * 100 / 127);
}

void spsfx_defaults(FxSlot *f, int t)
{
    static const uint8_t D[FXT_COUNT][4] = {
        { 0, 0, 0, 0 }, { 127, 80, 30, 0 }, { 127, 50, 90, 70 }, { 127, 70, 40, 0 }, { 64, 40, 60, 0 }, { 80, 50, 80, 60 },
        { 127, 60, 50, 30 }, { 127, 90, 0, 0 }, { 127, 70, 60, 0 }, { 50, 50, 50, 60 }, { 70, 30, 70, 70 },
        { 127, 42, 124, 30 }, { 127, 40, 70, 40 }, { 127, 70, 62, 70 },
        { 45, 80, 60, 110 }, { 55, 50, 60, 40 }, { 127, 60, 40, 0 }, { 127, 30, 100, 50 }, { 127, 88, 120, 60 }, { 127, 40, 30, 0 },
        { 110, 80, 70, 80 }, { 80, 70, 20, 0 }, { 80, 50, 90, 80 }, { 127, 90, 70, 60 }, { 127, 50, 40, 80 }, { 127, 40, 50, 50 },
        { 100, 50, 0, 90 }, { 127, 70, 40, 40 }, { 127, 100, 64, 64 } };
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

static double s_beat;
static float s_bps;
void spsfx_clock(double beat, float bps) { s_beat = beat, s_bps = bps; }

int spsfx_has_tail(int t)
{
    switch (t) {
    case FXT_DELAY: case FXT_CHORUS: case FXT_FLANGER: case FXT_PHASER: case FXT_REVERB: case FXT_TAPE: case FXT_REVERSE:
    case FXT_RESON: case FXT_ROTARY: case FXT_VINYL: return 1;
    }
    return 0;
}

/* one-press chains: three slots of { type, mix, a, b, c } */
static const struct { const char *name; uint8_t s[3][5]; } k_chain[] = {
    { "Lo-Fi Tape", { { FXT_LOFI, 90, 45, 18, 0 }, { FXT_VINYL, 127, 55, 60, 55 }, { FXT_TONE, 127, 74, 66, 44 } } },
    { "808 Grit", { { FXT_SUB, 127, 60, 30, 60 }, { FXT_DRIVE, 90, 55, 70, 80 }, { FXT_LIMIT, 127, 0, 118, 30 } } },
    { "Drum Punch", { { FXT_PUNCH, 127, 96, 54, 56 }, { FXT_TONE, 127, 72, 60, 72 }, { FXT_LIMIT, 127, 6, 120, 20 } } },
    { "Big Hall", { { FXT_REVERB, 62, 120, 45, 127 }, { FXT_FILTER, 127, 100, 0, 0 }, { FXT_WIDE, 127, 76, 0, 0 } } },
    { "Dub Echo", { { FXT_TAPE, 80, 48, 90, 70 }, { FXT_REVERB, 34, 80, 90, 110 }, { FXT_FILTER, 127, 96, 20, 0 } } },
    { "Dream Pad", { { FXT_CHORUS, 80, 30, 80, 0 }, { FXT_REVERB, 55, 115, 60, 127 }, { FXT_WIDE, 127, 82, 0, 0 } } },
    { "Club Pump", { { FXT_PUMP, 127, 30, 115, 50 }, { FXT_TONE, 127, 74, 60, 72 }, { FXT_LIMIT, 127, 30, 122, 25 } } },
    { "Trance Chop", { { FXT_GATE, 127, 88, 127, 55 }, { FXT_TAPE, 50, 48, 60, 20 }, { FXT_WIDE, 127, 95, 0, 0 } } },
    { "Phonk", { { FXT_DRIVE, 127, 85, 80, 70 }, { FXT_LOFI, 70, 50, 14, 0 }, { FXT_LIMIT, 127, 0, 90, 20 } } },
    { "Phone Call", { { FXT_RADIO, 127, 45, 30, 70 }, { FXT_COMP, 127, 70, 60, 40 }, { FXT_REVERB, 14, 30, 90, 40 } } },
    { "Underwater", { { FXT_FILTER, 127, 48, 40, 0 }, { FXT_PHASER, 90, 25, 100, 70 }, { FXT_REVERB, 45, 90, 110, 120 } } },
    { "Robot", { { FXT_RING, 90, 55, 10, 0 }, { FXT_RESON, 50, 50, 70, 70 }, { FXT_COMP, 127, 50, 40, 30 } } },
    { "Funky Wah", { { FXT_WAH, 120, 90, 85, 90 }, { FXT_COMP, 127, 45, 35, 24 }, { FXT_CHORUS, 40, 40, 40, 0 } } },
    { "Ghost", { { FXT_REVERSE, 100, 46, 60, 0 }, { FXT_REVERB, 60, 110, 60, 120 }, { FXT_FILTER, 127, 92, 10, 0 } } },
    { "Church Organ", { { FXT_ROTARY, 127, 105, 80, 80 }, { FXT_DRIVE, 60, 30, 90, 90 }, { FXT_REVERB, 50, 100, 50, 110 } } },
    { "Bright Vocal", { { FXT_NGATE, 127, 30, 40, 0 }, { FXT_COMP, 127, 55, 35, 34 }, { FXT_EXCITE, 127, 50, 60, 55 } } },
};
int spsfx_chain_count(void) { return (int)(sizeof(k_chain) / sizeof(k_chain[0])); }
const char *spsfx_chain_name(int i) { return i >= 0 && i < spsfx_chain_count() ? k_chain[i].name : "none"; }
int spsfx_chain_of(const FxSlot *f)
{
    for (int i = 0; i < spsfx_chain_count(); i++)
        if (f[0].type == k_chain[i].s[0][0] && f[1].type == k_chain[i].s[1][0] && f[2].type == k_chain[i].s[2][0]) return i;
    return -1;
}
void spsfx_chain_apply(FxSlot *f, int i)
{
    if (i < 0 || i >= spsfx_chain_count()) { memset(f, 0, sizeof(FxSlot) * FX_SLOTS); return; }
    for (int s = 0; s < FX_SLOTS; s++) {
        const uint8_t *d = k_chain[i].s[s];
        f[s].type = d[0], f[s].mix = d[1], f[s].a = d[2], f[s].b = d[3], f[s].c = d[4];
    }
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

static int need_buf(St *st, uint32_t rate, float sec)
{
    int want = (int)(rate * sec) + 4;
    if (st->buf && st->blen >= want) return 1;
    free(st->buf);
    st->w = 0;
    st->blen = want;
    st->buf = (float *)calloc((size_t)st->blen * 2, sizeof(float));
    if (!st->buf) st->blen = 0;
    return st->buf != NULL;
}

static float rd(const St *st, int ch, float back)
{
    float p = (float)st->w - back;
    while (p < 0) p += st->blen;
    int i0 = (int)p;
    float fr = p - i0;
    if (i0 >= st->blen) i0 = 0;     /* a hair under 0 rounds up to blen exactly */
    int i1 = i0 + 1 >= st->blen ? 0 : i0 + 1;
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

/* a slot's tempo division in samples, halved until it fits */
static int div_len(int v, float sr, int max)
{
    float len = s_bps > 0 ? k_div[f_div(v)].beats / s_bps : k_div[f_div(v)].beats * 0.4286f * sr;
    while (len > max) len *= 0.5f;
    return len < 32 ? 32 : (int)len;
}

static uint32_t s_rnd = 0x9E3779B9u;
static inline float frnd(void) { s_rnd ^= s_rnd << 13, s_rnd ^= s_rnd >> 17, s_rnd ^= s_rnd << 5; return (int32_t)s_rnd * (1.0f / 2147483648.0f); }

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
        if (!need_buf(st, rate, DMAX_SEC)) break;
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
    case FXT_REVERB: {
        /* Schroeder: 4 damped combs and 2 allpasses a side, the right side's lengths a little longer */
        if (!need_buf(st, rate, DMAX_SEC)) break;
        static const short cl[4] = { 1116, 1277, 1422, 1617 }, al[2] = { 556, 225 };
        float sz = 0.55f + A * 1.05f, k44 = sr / 44100.0f, fb = 0.70f + A * 0.265f, dmp = 0.05f + B * 0.75f, wd = C, lc = 1 - expf(-TWO_PI * 220.0f / sr);
        int len[12], off[12], o = 0;
        for (int i = 0; i < 12; i++) {
            int right = i >= 6, j = i % 6;
            len[i] = (int)((j < 4 ? cl[j] * sz : al[j - 4]) * k44) + (right ? 23 : 0);
            off[i] = o, o += len[i];
            if (st->ix[i] >= len[i]) st->ix[i] = 0;
        }
        if (o > st->blen * 2) break;
        for (uint32_t i = 0; i < n; i++) {
            float x[2] = { io[0][i] * (1.0f / 32768), io[1][i] * (1.0f / 32768) }, in = (x[0] + x[1]) * 0.11f + 1e-18f, y[2];
            st->env += (in - st->env) * lc;
            in -= st->env;                              /* keep the bass out of the room, or kicks turn to mud */
            for (int ch = 0; ch < 2; ch++) {
                float sum = 0;
                for (int j = 0; j < 4; j++) {
                    int q = ch * 6 + j;
                    float *p = st->buf + off[q] + st->ix[q], v = *p;
                    sum += v;
                    st->ap[ch][j] += (v - st->ap[ch][j]) * (1 - dmp);
                    *p = in + st->ap[ch][j] * fb;
                    if (++st->ix[q] >= len[q]) st->ix[q] = 0;
                }
                for (int j = 4; j < 6; j++) {
                    int q = ch * 6 + j;
                    float *p = st->buf + off[q] + st->ix[q], v = *p;
                    *p = sum + v * 0.5f;
                    sum = v - sum;
                    if (++st->ix[q] >= len[q]) st->ix[q] = 0;
                }
                y[ch] = sum;
            }
            float mid = (y[0] + y[1]) * 0.5f, sd = (y[0] - y[1]) * wd;
            io[0][i] = (int32_t)((x[0] * (1 - wet * 0.5f) + (mid + sd) * wet) * 32768);
            io[1][i] = (int32_t)((x[1] * (1 - wet * 0.5f) + (mid - sd) * wet) * 32768);
        }
        break;
    }
    case FXT_TAPE: {
        /* a tempo-synced echo that gets darker, dirtier and a little wobbly each time round */
        if (!need_buf(st, rate, DLONG_SEC)) break;
        float len = (float)div_len(f->a, sr, st->blen - 200), fb = B * 0.95f, g = 1 + C * 4, lp = 1 - expf(-TWO_PI * (6500 - 4500 * C) / sr);
        float inc = 0.7f / sr, wob = (0.2f + C) * 0.0008f * sr;
        if (st->env <= 0) st->env = len;
        for (uint32_t i = 0; i < n; i++) {
            if (!(i & 15)) st->hold[0] = wob * (1 + sinf(TWO_PI * st->ph));
            st->ph += inc;
            if (st->ph >= 1) st->ph -= 1;
            st->env += (len - st->env) * 0.0004f;       /* changing TIME slides the pitch, like tape */
            for (int ch = 0; ch < 2; ch++) {
                float x = io[ch][i] * (1.0f / 32768), y = rd(st, ch, st->env + st->hold[0] * (ch ? 0.8f : 1.0f));
                st->s1[ch] += (y - st->s1[ch]) * lp;
                st->s2[ch] += (st->s1[ch] - st->s2[ch]) * 0.008f;                     /* and loses its lows, so it never builds up mud */
                float w = st->s1[ch] - st->s2[ch];
                st->buf[st->w * 2 + ch] = sat((x + w * fb) * g) / g + 1e-18f;
                io[ch][i] = (int32_t)((x + w * wet) * 32768);
            }
            if (++st->w >= st->blen) st->w = 0;
        }
        break;
    }
    case FXT_REVERSE: {
        /* plays the last slice of time backwards, slice after slice, on the beat */
        if (!need_buf(st, rate, DLONG_SEC)) break;
        int N = div_len(f->a, sr, st->blen / 2 - 8), fade = 32 + (int)(B * N * 0.45f);
        float bt = k_div[f_div(f->a)].beats;
        double ph = s_bps > 0 ? s_beat / bt : 0;
        int p = s_bps > 0 ? (int)((ph - floor(ph)) * N) : (int)st->env;
        for (uint32_t i = 0; i < n; i++) {
            if (p >= N) p = 0;
            int q = st->w - 2 * p - 1;
            while (q < 0) q += st->blen;
            float e = p < fade ? (float)p / fade : p > N - fade ? (float)(N - p) / fade : 1.0f;
            for (int ch = 0; ch < 2; ch++) {
                float x = io[ch][i] * (1.0f / 32768);
                float y = st->buf[q * 2 + ch] * e;
                st->buf[st->w * 2 + ch] = x;
                io[ch][i] = (int32_t)((x * dry + y * wet) * 32768);
            }
            if (++st->w >= st->blen) st->w = 0;
            p++;
        }
        st->env = (float)p;
        break;
    }
    case FXT_PUMP: case FXT_GATE: {
        /* PUMP: the side-chain breathing without a side chain. GATE: chops into even steps. Both follow the song. */
        double ph = s_beat / k_div[f_div(f->a)].beats;
        float x = (float)(ph - floor(ph)), inc = (s_bps > 0 ? s_bps : 2.33f / sr) / k_div[f_div(f->a)].beats, g = st->env, tgt = 1;
        float co = 1 - expf(-1.0f / (0.0015f * sr)), len = 0.1f + 0.85f * C, pw = 0.5f + 3.5f * C;
        if (s_bps <= 0) x = st->ph;
        for (uint32_t i = 0; i < n; i++) {
            if (!(i & 7)) tgt = f->type == FXT_GATE ? (x < len ? 1.0f : 1.0f - B) : 1.0f - B * powf(1.0f - x, pw);
            g += (tgt - g) * co;
            x += inc;
            if (x >= 1) x -= 1;
            float k = dry + g * wet;
            io[0][i] = (int32_t)(io[0][i] * k), io[1][i] = (int32_t)(io[1][i] * k);
        }
        st->env = g, st->ph = x;
        break;
    }
    case FXT_NGATE: {
        float thr = powf(10.0f, (-70 + f->a * 60.0f / 127) / 20.0f), rel = expf(-1.0f / ((0.010f + B * 0.49f) * sr));
        float e = st->env, g = st->hold[0], fall = expf(-1.0f / (0.02f * sr));
        for (uint32_t i = 0; i < n; i++) {
            float pk = fabsf(io[0][i] * (1.0f / 32768)), pr = fabsf(io[1][i] * (1.0f / 32768));
            if (pr > pk) pk = pr;
            e = pk > e ? pk : e * fall;
            g = e > thr ? g + (1 - g) * 0.02f : g * rel;
            float k = dry + g * wet;
            io[0][i] = (int32_t)(io[0][i] * k), io[1][i] = (int32_t)(io[1][i] * k);
        }
        st->env = e + 1e-18f, st->hold[0] = g + 1e-18f;
        break;
    }
    case FXT_WAH: {
        float at = 1 - expf(-1.0f / (0.004f * sr)), re = 1 - expf(-1.0f / (0.12f * sr)), kq = 1.4f - 1.25f * B, e = st->env;
        float a1 = 0, a2 = 0, a3 = 0, sens = 1 + A * 9;
        for (uint32_t i = 0; i < n; i++) {
            float xl = io[0][i] * (1.0f / 32768), xr = io[1][i] * (1.0f / 32768), pk = fabsf(xl) > fabsf(xr) ? fabsf(xl) : fabsf(xr);
            e += (pk - e) * (pk > e ? at : re);
            if (!(i & 15)) {
                float fc = 260.0f * powf(2.0f, clampf(e * sens, 0, 1) * (1 + C * 3.2f)), g = tanf(3.14159265f * clampf(fc, 40, sr * 0.4f) / sr);
                a1 = 1.0f / (1.0f + g * (g + kq)), a2 = g * a1, a3 = g * a2;
            }
            for (int ch = 0; ch < 2; ch++) {
                float x = ch ? xr : xl, v3 = x - st->s2[ch], v1 = a1 * st->s1[ch] + a2 * v3, v2 = st->s2[ch] + a2 * st->s1[ch] + a3 * v3;
                st->s1[ch] = 2 * v1 - st->s1[ch] + 1e-18f, st->s2[ch] = 2 * v2 - st->s2[ch] + 1e-18f;
                io[ch][i] = (int32_t)((x * dry + (v1 * 1.4f + v2 * 0.35f) * wet) * 32768);
            }
        }
        st->env = e + 1e-18f;
        break;
    }
    case FXT_RING: {
        for (int ch = 0; ch < 2; ch++) {
            float w = TWO_PI * f_ring(f->a) * (ch ? 1 + B * 0.06f : 1) / sr, cw = cosf(w), sw = sinf(w), c = st->ap[ch][0], s = st->ap[ch][1];
            if (c * c + s * s < 0.5f) c = 1, s = 0;
            for (uint32_t i = 0; i < n; i++) {
                float t = c * cw - s * sw;
                s = s * cw + c * sw, c = t;
                io[ch][i] = (int32_t)(io[ch][i] * (dry + s * wet));
            }
            float m = 1.5f - 0.5f * (c * c + s * s);
            st->ap[ch][0] = c * m, st->ap[ch][1] = s * m;
        }
        break;
    }
    case FXT_RESON: {
        /* a tuned string: whatever goes in rings at NOTE */
        if (!need_buf(st, rate, DMAX_SEC)) break;
        float len = sr / (440.0f * powf(2.0f, (f_note(f->a) - 69) / 12.0f)), fb = 0.80f + B * 0.195f, br = 0.15f + C * 0.8f;
        for (uint32_t i = 0; i < n; i++) {
            for (int ch = 0; ch < 2; ch++) {
                float x = io[ch][i] * (1.0f / 32768), y = rd(st, ch, clampf(len * (ch ? 1.003f : 1.0f), 4, st->blen - 4));
                st->s1[ch] += (y - st->s1[ch]) * br;
                st->buf[st->w * 2 + ch] = x * 0.35f + st->s1[ch] * fb + 1e-18f;
                io[ch][i] = (int32_t)((x * dry + sat(y) * wet) * 32768);
            }
            if (++st->w >= st->blen) st->w = 0;
        }
        break;
    }
    case FXT_ROTARY: {
        /* a spinning speaker: the pitch bends as it comes and goes, the sides take turns */
        if (!need_buf(st, rate, DMAX_SEC)) break;
        float inc = (0.5f + A * 7.5f) / sr, dep = B * 0.0011f * sr, am = C * 0.55f, s = st->hold[0], c = st->hold[1];
        for (uint32_t i = 0; i < n; i++) {
            if (!(i & 15)) s = sinf(TWO_PI * st->ph), c = cosf(TWO_PI * st->ph);
            st->ph += inc;
            if (st->ph >= 1) st->ph -= 1;
            for (int ch = 0; ch < 2; ch++) {
                float x = io[ch][i] * (1.0f / 32768), sg = ch ? -1.0f : 1.0f;
                st->s1[ch] += (s * sg - st->s1[ch]) * 0.08f;
                st->s2[ch] += (c * sg - st->s2[ch]) * 0.08f;
                float y = rd(st, ch, 4 + dep * (1 + st->s1[ch])) * (1 - am * (0.5f + 0.5f * st->s2[ch]));
                st->buf[st->w * 2 + ch] = x;
                io[ch][i] = (int32_t)((x * dry + y * wet) * 32768);
            }
            if (++st->w >= st->blen) st->w = 0;
        }
        break;
    }
    case FXT_VINYL: {
        if (!need_buf(st, rate, DMAX_SEC)) break;
        float inc = 0.556f / sr, dep = B * B * 0.004f * sr, lp = 1 - expf(-TWO_PI * (1500.0f + C * 14000.0f) / sr), hiss = A * 0.0025f, pop = 0.00002f + A * 0.00025f;
        for (uint32_t i = 0; i < n; i++) {
            if (!(i & 15)) st->hold[0] = 1 + sinf(TWO_PI * st->ph) * 0.8f + sinf(TWO_PI * st->ph * 7) * 0.05f;
            st->ph += inc;
            if (st->ph >= 1) st->ph -= 1;
            st->env += (st->hold[0] - st->env) * 0.01f;
            float r1 = frnd();
            if (fabsf(frnd()) < pop) st->hold[1] = r1 * (0.05f + 0.25f * A);
            st->hold[1] *= 0.86f;
            float nz = r1 * hiss + st->hold[1];
            for (int ch = 0; ch < 2; ch++) {
                float x = io[ch][i] * (1.0f / 32768);
                st->buf[st->w * 2 + ch] = x;
                st->s1[ch] += (rd(st, ch, 3 + dep * st->env) - st->s1[ch]) * lp;
                io[ch][i] = (int32_t)((x * dry + (st->s1[ch] + nz) * wet) * 32768);
            }
            if (++st->w >= st->blen) st->w = 0;
        }
        break;
    }
    case FXT_RADIO: {
        float hp = 1 - expf(-TWO_PI * (80.0f + A * 920.0f) / sr), lp = 1 - expf(-TWO_PI * (1000.0f + B * 7000.0f) / sr), g = 1 + C * 11, out = 1.0f / (0.45f + 0.55f * sqrtf(g));
        for (int ch = 0; ch < 2; ch++) {
            float h1 = st->s1[ch], h2 = st->s2[ch], l1 = st->ap[ch][0], l2 = st->ap[ch][1];
            for (uint32_t i = 0; i < n; i++) {
                float x = io[ch][i] * (1.0f / 32768), y = x;
                h1 += (y - h1) * hp, y -= h1;
                h2 += (y - h2) * hp, y -= h2;
                y = sat(y * g) * out;
                l1 += (y - l1) * lp, l2 += (l1 - l2) * lp;
                io[ch][i] = (int32_t)((x * dry + l2 * 1.3f * wet) * 32768);
            }
            st->s1[ch] = h1 + 1e-18f, st->s2[ch] = h2 + 1e-18f, st->ap[ch][0] = l1 + 1e-18f, st->ap[ch][1] = l2 + 1e-18f;
        }
        break;
    }
    case FXT_FOLD: {
        float g = 1 + A * A * 11, bias = B * 0.6f, lp = 1 - expf(-TWO_PI * (900.0f + C * 16000.0f) / sr);
        for (int ch = 0; ch < 2; ch++) {
            float z = st->s1[ch], d = st->s2[ch];
            for (uint32_t i = 0; i < n; i++) {
                float x = io[ch][i] * (1.0f / 32768), v = (x * g + bias) * 0.25f + 0.25f;
                v -= floorf(v);
                v = v < 0.5f ? 4 * v - 1 : 3 - 4 * v;               /* a triangle: past the top it folds back down */
                z += (v - z) * lp;
                d += (z - d) * 0.0008f;                             /* the bias leaves DC behind: take it out */
                io[ch][i] = (int32_t)((x * dry + (z - d) * 0.5f * wet) * 32768);
            }
            st->s1[ch] = z + 1e-18f, st->s2[ch] = d + 1e-18f;
        }
        break;
    }
    case FXT_SUB: {
        /* a new note an octave under the bass: the low end flips a switch every other cycle, then gets rounded off */
        float lp = 1 - expf(-TWO_PI * (60.0f + B * 140.0f) / sr), g = 1 + C * 5, ev = 1 - expf(-1.0f / (0.03f * sr)), e = st->env;
        for (uint32_t i = 0; i < n; i++) {
            float xl = io[0][i] * (1.0f / 32768), xr = io[1][i] * (1.0f / 32768), m = (xl + xr) * 0.5f;
            st->s1[0] += (m - st->s1[0]) * lp, st->s2[0] += (st->s1[0] - st->s2[0]) * lp;
            float low = st->s2[0];
            if (st->holdN <= 0 && low > 0.002f) { st->holdN = 1; st->hold[0] = st->hold[0] > 0 ? -1.0f : 1.0f; }
            else if (st->holdN > 0 && low < -0.002f) st->holdN = 0;
            e += (fabsf(low) - e) * ev;
            float sq = st->hold[0] * e * 1.6f;
            st->s1[1] += (sq - st->s1[1]) * lp * 0.7f, st->s2[1] += (st->s1[1] - st->s2[1]) * lp * 0.7f;
            float y = sat((st->s2[1] * 1.8f + low * 0.5f) * g) / (0.5f + 0.5f * g) * A * 1.5f * wet;
            io[0][i] = (int32_t)((xl + y) * 32768), io[1][i] = (int32_t)((xr + y) * 32768);
        }
        st->env = e + 1e-18f, st->s1[0] += 1e-18f, st->s1[1] += 1e-18f;
        break;
    }
    case FXT_PUNCH: {
        /* transient shaper: how far a fast envelope is ahead of a slow one is the hit, how far behind is the body */
        float af = 1 - expf(-1.0f / (0.001f * sr)), as = 1 - expf(-1.0f / (0.025f * sr)), rf = 1 - expf(-1.0f / (0.05f * sr)), rs = 1 - expf(-1.0f / (0.25f * sr));
        float at = (f->a - 64) / 63.0f, su = (f->b - 64) / 63.0f, og = powf(10.0f, (f->c - 64) * 12.0f / 63 / 20), e1 = st->env, e2 = st->hold[0], g = st->hold[1] > 0 ? st->hold[1] : 1, tgt = g;
        for (uint32_t i = 0; i < n; i++) {
            float xl = io[0][i] * (1.0f / 32768), xr = io[1][i] * (1.0f / 32768), pk = fabsf(xl) > fabsf(xr) ? fabsf(xl) : fabsf(xr);
            e1 += (pk - e1) * (pk > e1 ? af : rf), e2 += (pk - e2) * (pk > e2 ? as : rs);
            if (!(i & 7)) {
                float r = (e1 + 1e-4f) / (e2 + 1e-4f), db = r > 1 ? at * clampf((r - 1) * 9, 0, 12) : su * clampf((1 / r - 1) * 9, 0, 12);
                tgt = powf(10.0f, db / 20.0f) * og;
            }
            g += (tgt - g) * 0.05f;
            float k = dry + g * wet;
            io[0][i] = (int32_t)(xl * k * 32768), io[1][i] = (int32_t)(xr * k * 32768);
        }
        st->env = e1 + 1e-18f, st->hold[0] = e2 + 1e-18f, st->hold[1] = g;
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
