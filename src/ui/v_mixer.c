#include <stdio.h>
#include <string.h>
#include "pfl.h"
#include "y2k.h"
#include "app.h"
#include "audio_ds.h"

#define MS_X 4
#define MS_W 35
#define FD_Y (IN_Y + 48)
#define FD_H 120
#define FX_X 325
#define FX_W (GW - 3 - FX_X - 2)
#define MS_VIS 8

static int s_off = 1;
static int s_stay;   /* a chain just filled the page: keep the cursor on CHAIN */
static int s_page;   /* insert or master panel: 0 the built-in sections, then FX 1, FX 2, FX 3 */
#define P_CHAIN 99     /* the one-press chains, on every FX page */
#define P_FX 100      /* P_FX + slot * 8 + 0 type, 1 mix, 2 a, 3 b, 4 c */

static void keep_sel(App *a)
{
    if (a->mxSel <= 0) return;
    if (a->mxSel < s_off) s_off = a->mxSel;
    if (a->mxSel > s_off + MS_VIS - 1) s_off = a->mxSel - MS_VIS + 1;
    if (s_off < 1) s_off = 1;
    if (s_off > DSFL_MIX_INSERTS - MS_VIS + 1) s_off = DSFL_MIX_INSERTS - MS_VIS + 1;
}

static int slot_track(int slot) { return slot ? s_off + slot - 1 : 0; }

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

enum { P_VOL = 0, P_PAN, P_LO, P_MID, P_HI, P_DLY, P_REV, P_DSRC, P_DAMT, P_DREL, P_THR, P_POST, P_DTIME, P_DFB, P_RSIZE, P_RDAMP };

static int get(App *a, int id, int *mn, int *mx, int *bip, char *val)
{
    Project *p = &a->proj;
    MixTrack *m = &p->mix[a->mxSel];
    *mn = 0, *mx = 127, *bip = 0;
    switch (id) {
    case P_VOL: sprintf(val, "%d%%", m->vol); return m->vol;
    case P_PAN:
        *mn = -64, *mx = 63, *bip = 1;
        if (m->pan) sprintf(val, "%c%d", m->pan < 0 ? 'L' : 'R', m->pan < 0 ? -m->pan : m->pan);
        else strcpy(val, "C");
        return m->pan;
    case P_LO: case P_MID: case P_HI: *mn = -12, *mx = 12, *bip = 1; sprintf(val, "%+ddB", m->eq[id - P_LO]); return m->eq[id - P_LO];
    case P_DLY: sprintf(val, "%d%%", m->send * 100 / 127); return m->send;
    case P_REV: sprintf(val, "%d%%", m->rev * 100 / 127); return m->rev;
    case P_DSRC: {
        int src = m->duckSrc > p->numChannels ? 0 : m->duckSrc;
        *mx = p->numChannels;
        snprintf(val, 28, "%s", src ? p->ch[src - 1].name : "off");
        return src;
    }
    case P_DAMT: sprintf(val, "%d%%", m->duckAmt * 100 / 127); return m->duckAmt;
    case P_DREL: {
        int rel = m->duckRel ? m->duckRel : 70;
        *mn = 30, *mx = 110;
        int ms = 1 << (rel / 10);
        sprintf(val, "%dms", ms * (10 + rel % 10 * 10 / 14) / 10);
        return rel;
    }
    case P_THR: *mn = 5, *mx = 100; sprintf(val, "%d%%", p->clipThresh); return p->clipThresh;
    case P_POST: *mx = 100; sprintf(val, "%d%%", p->clipPost); return p->clipPost;
    case P_DTIME: *mx = DELAY_TIMES - 1; sprintf(val, "%s", engine_delay_name(p->delayTime)); return p->delayTime;
    case P_DFB: *mx = 90; sprintf(val, "%d%%", p->delayFb); return p->delayFb;
    case P_RSIZE: *mx = 100; sprintf(val, "%d%%", p->revSize); return p->revSize;
    case P_RDAMP: *mx = 100; sprintf(val, "%d%%", p->revDamp); return p->revDamp;
    }
    if (id == P_CHAIN) {
        int c = spsfx_chain_of(p->insFx[a->mxSel]);
        *mx = spsfx_chain_count();
        snprintf(val, 28, "%s", c >= 0 ? spsfx_chain_name(c) : "pick one");
        return c + 1;
    }
    if (id >= P_FX && id < P_FX + 8 * FX_SLOTS) {
        FxSlot *f = &p->insFx[a->mxSel][(id - P_FX) / 8];
        int w = (id - P_FX) % 8;
        if (w == 0) { *mx = FXT_COUNT - 1; sprintf(val, "%s", spsfx_name(f->type)); return f->type; }
        if (w == 1) { sprintf(val, "%d%%", f->mix * 100 / 127); return f->mix; }
        int v = w == 2 ? f->a : w == 3 ? f->b : f->c;
        spsfx_value(f->type, w - 2, v, val, 28);
        return v;
    }
    return 0;
}

static void set(App *a, int id, int v)
{
    Project *p = &a->proj;
    MixTrack *m = &p->mix[a->mxSel];
    app_lock();
    switch (id) {
    case P_VOL: m->vol = (uint8_t)clampi(v, 0, 127); break;
    case P_PAN: m->pan = (int8_t)clampi(v, -64, 63); break;
    case P_LO: case P_MID: case P_HI: m->eq[id - P_LO] = (int8_t)clampi(v, -12, 12); break;
    case P_DLY: m->send = (uint8_t)clampi(v, 0, 127); break;
    case P_REV: m->rev = (uint8_t)clampi(v, 0, 127); break;
    case P_DSRC: m->duckSrc = (uint8_t)clampi(v, 0, p->numChannels); break;
    case P_DAMT: m->duckAmt = (uint8_t)clampi(v, 0, 127); break;
    case P_DREL: m->duckRel = (uint8_t)clampi(v, 30, 110); break;
    case P_THR: p->clipThresh = (uint8_t)clampi(v, 5, 100); break;
    case P_POST: p->clipPost = (uint8_t)clampi(v, 0, 100); break;
    case P_DTIME: p->delayTime = (uint8_t)clampi(v, 0, DELAY_TIMES - 1); break;
    case P_DFB: p->delayFb = (uint8_t)clampi(v, 0, 90); break;
    case P_RSIZE: p->revSize = (uint8_t)clampi(v, 0, 100); break;
    case P_RDAMP: p->revDamp = (uint8_t)clampi(v, 0, 100); break;
    case P_CHAIN:
        spsfx_chain_apply(p->insFx[a->mxSel], clampi(v, 0, spsfx_chain_count()) - 1);
        s_stay = 1;
        break;
    default:
        if (id >= P_FX && id < P_FX + 8 * FX_SLOTS) {
            FxSlot *f = &p->insFx[a->mxSel][(id - P_FX) / 8];
            int w = (id - P_FX) % 8;
            v = clampi(v, 0, w == 0 ? FXT_COUNT - 1 : 127);
            if (w == 0) { if (v != f->type) spsfx_defaults(f, v); }
            else if (w == 1) f->mix = (uint8_t)v;
            else if (w == 2) f->a = (uint8_t)v;
            else if (w == 3) f->b = (uint8_t)v;
            else f->c = (uint8_t)v;
        }
    }
    app_unlock();
    if (id == P_THR || id == P_POST) audio_update_clipper();
}

static const char *k_lab[] = { "VOL", "PAN", "LOW", "MID", "HIGH", "DELAY", "VERB", "BY", "AMT", "REL", "THRES", "POST", "TIME", "FDBK",
    "SIZE", "DAMP" };

typedef struct {
    const char *head;
    int n, ids[3];
} Sect;
static const Sect k_ins[] = { { "EQUALIZER", 3, { P_LO, P_MID, P_HI } }, { "SENDS", 2, { P_DLY, P_REV } }, { "SIDECHAIN DUCK", 3, { P_DSRC, P_DAMT, P_DREL } } };
static const Sect k_mst[] = { { "SOFT CLIPPER", 2, { P_THR, P_POST } }, { "DELAY", 2, { P_DTIME, P_DFB } }, { "REVERB", 2, { P_RSIZE, P_RDAMP } } };

static const char *lab_of(App *a, int id)
{
    if (id == P_CHAIN) return "CHAIN";
    if (id < P_FX) return k_lab[id];
    const FxSlot *f = &a->proj.insFx[a->mxSel][(id - P_FX) / 8];
    int w = (id - P_FX) % 8;
    if (w == 0) return "TYPE";
    if (w == 1) return "MIX";
    const char *la = 0, *lb = 0, *lc = 0;
    spsfx_params(f->type, &la, &lb, &lc);
    return w == 2 ? la : w == 3 ? lb : lc;
}

/* the three sections of the panel; heads go into hb */
static int sects(App *a, Sect *out, char hb[3][28])
{
    if (!s_page) { memcpy(out, a->mxSel ? k_ins : k_mst, sizeof(Sect) * 3); return 3; }
    int sl = s_page - 1, base = P_FX + sl * 8;
    const FxSlot *f = &a->proj.insFx[a->mxSel][sl];
    const char *la = 0, *lb = 0, *lc = 0;
    int np = spsfx_params(f->type, &la, &lb, &lc);
    snprintf(hb[0], 28, "FX %d  -  PLUG-IN", sl + 1);
    out[0].head = hb[0], out[0].n = f->type ? 2 : 1, out[0].ids[0] = base, out[0].ids[1] = base + 1;
    snprintf(hb[1], 28, "%s", f->type ? spsfx_name(f->type) : "turn TYPE to pick an effect");
    for (int i = 0; i < 3; i++) out[1].ids[i] = base + 2 + i;
    out[1].head = hb[1], out[1].n = np;
    snprintf(hb[2], 28, "%s", "ONE-PRESS CHAINS");
    out[2].head = hb[2], out[2].n = 1, out[2].ids[0] = P_CHAIN;
    return 3;
}

#define SECT_Y0 (IN_Y + 20)
#define SECT_H 64

static int panel(App *a, Cell *c)
{
    Sect sc[3];
    char hb[3][28];
    sects(a, sc, hb);
    int n = 0;
    for (int k = 0; k < 3; k++) {
        int w = (FX_W - 8) / 3, x0 = FX_X + 4 + (FX_W - 8 - w * sc[k].n) / 2;
        for (int i = 0; i < sc[k].n; i++) {
            Cell *e = &c[n++];
            memset(e, 0, sizeof(*e));
            e->kind = CK_KNOB;
            e->id = sc[k].ids[i];
            e->label = lab_of(a, e->id);
            if (e->id == P_CHAIN) x0 = FX_X + 4, w = FX_W - 8;
            e->x = (int16_t)(x0 + i * w), e->y = (int16_t)(SECT_Y0 + k * SECT_H + 16), e->w = (int16_t)w, e->h = 41;
            e->v = get(a, e->id, &e->mn, &e->mx, &e->bip, e->val);
        }
    }
    return n;
}

static int peak_pct(uint16_t pk)
{
    int v = pk * 100 / 32767;
    return v > 100 ? 100 : v;
}

static void strip_name(App *a, int t, char *out)
{
    const char *n = a->proj.mix[t].name;
    if (!strncmp(n, "Insert", 6)) snprintf(out, 12, "FX %d", t & 31);
    else snprintf(out, 12, "%.7s", n);
}

void mix_draw(App *a, Surf *s)
{
    Project *p = &a->proj;
    char b[32], nm[12];
    strip_name(a, a->mxSel, nm);
    snprintf(b, sizeof(b), "Mixer - %s", a->mxSel ? nm : "Master");
    ui_window(s, WIN_X, WIN_Y, WIN_W, WIN_H, b, a->clipped ? "CLIPPING" : "");
    keep_sel(a);
    for (int sl = 0; sl <= MS_VIS; sl++) {
        int t = slot_track(sl);
        MixTrack *m = &p->mix[t];
        int x = MS_X + sl * MS_W, sel = t == a->mxSel, cx = x + MS_W / 2;
        uint32_t mv = t ? gl_vivid(t - 1) : 0xE8E4F8;
        if (g_glass) {
            y2k_grad(s, x, IN_Y + 1, MS_W - 2, IN_B - IN_Y - 1, y2k_mix(0x1D1A2D, mv, sel ? 96 : 40), y2k_mix(0x100E19, mv, sel ? 40 : 14));
            if (sel) gl_rim(s, x, IN_Y + 1, MS_W - 2, IN_B - IN_Y - 1, 210);
        } else
        gfx_fill(s, x, IN_Y + 1, MS_W - 2, IN_B - IN_Y - 1, sel ? HEXC(0x4D585F) : HEXC(0x3F494F));
        gfx_vline(s, x + MS_W - 2, IN_Y + 1, IN_B - IN_Y - 1, C_LINE);
        if (sel && !g_glass) gfx_hline(s, x, IN_Y + 1, MS_W - 2, C_ACCENT);
        if (t) snprintf(b, sizeof(b), "%d", t);
        else snprintf(b, sizeof(b), "M");
        if (g_glass) gl_plate(s, x + 4, IN_Y + 4, MS_W - 10, 11, mv, sel ? 256 : 120, 0);
        else gfx_fill(s, x + 4, IN_Y + 4, MS_W - 10, 11, C_LCD);
        audit_inside(x + 4, IN_Y + 4, MS_W - 10, 11, x, IN_Y + 1, MS_W - 2, 16, 3, "strip number");
        ui_text_box(s, F_SMALL, x + 4, IN_Y + 4, MS_W - 10, 11, b, g_glass ? y2k_c(0xFFFFFF) : t ? C_LCD_TXT : C_ACCENT, AL_C);
        strip_name(a, t, nm);
        ui_text_box(s, F_SMALL, x + 1, IN_Y + 17, MS_W - 4, 12, nm, C_TEXT, AL_C);
        if (t) ui_mknob(s, cx - 1, IN_Y + 37, 6, m->pan, -64, 63, 1, sel && a->mxRow == -1);

        int fc = x + (MS_W - 2) / 2;
        gfx_meter(s, fc - 11, FD_Y, 3, FD_H, peak_pct(a->peaks[t][0]));
        gfx_meter(s, fc + 9, FD_Y, 3, FD_H, peak_pct(a->peaks[t][1]));
        for (int k = 0; k <= 4; k++) {
            int ty = FD_Y + k * (FD_H - 1) / 4;
            gfx_hline(s, fc - 6, ty, 3, HEXC(0x66737B));
            gfx_hline(s, fc + 4, ty, 3, HEXC(0x66737B));
        }
        gfx_fill(s, fc - 1, FD_Y, 3, FD_H, HEXC(0x161B1E));
        gfx_vline(s, fc, FD_Y + 1, FD_H - 2, HEXC(0x0E1214));
        int ky = FD_Y + FD_H - 1 - m->vol * (FD_H - 1) / 127;
        int foc = sel && a->mxRow == -2;
        if (g_y2k) {
            if (foc) y2k_glow(s, fc - 6, ky - 4, 13, 9, Y2K_RED, 7);
            y2k_pad(s, fc - 6, ky - 4, 13, 9, foc ? 0xFF8FA4 : 0xE6E2EA, foc ? 0xC0122F : 0x55515C, 0x0A080B, 120);
            y2k_grad(s, fc - 4, ky, 9, 1, foc ? 0xFFFFFF : 0x1A171D, foc ? 0xFFFFFF : 0x1A171D);
        } else {
        gfx_round_aa(s, fc - 6, ky - 4, 13, 9, 2, HEXC(0x14191C));
        gfx_grad(s, fc - 5, ky - 3, 11, 7, foc ? HEXC(0xFFC27A) : HEXC(0xC9D1D6), foc ? HEXC(0xD47E16) : HEXC(0x7A868E));
        }
        gfx_hline(s, fc - 3, ky, 7, foc ? HEXC(0x7A4508) : HEXC(0x3A4449));
        audit_obj(fc - 6, ky - 4, 13, 9, "(fader)");
        snprintf(b, sizeof(b), "%d", m->vol);
        ui_text_box(s, F_SMALL, x + 1, FD_Y + FD_H + 4, MS_W - 4, 12, b, C_TEXT, AL_C);
        if (t) {
            /* Chop Shop on: a second, orange LED sits beside the green one as a centred pair */
            int gbOn = p->insGb[t].on;
            ui_led(s, gbOn ? cx - 7 : cx - 1, IN_B - 9, engine_mix_audible(p, t), m->solo ? C_ACCENT : C_GREEN);
            if (gbOn) ui_led(s, cx + 5, IN_B - 9, 1, HEXC(0xF7A445));
        }
    }

    gfx_fill(s, FX_X, IN_Y + 1, FX_W, IN_B - IN_Y - 1, C_WINBG2);
    gfx_rect(s, FX_X, IN_Y + 1, FX_W, IN_B - IN_Y - 1, C_LINE);
    audit_border(FX_X, IN_Y + 1, FX_W, IN_B - IN_Y - 1, 0, "fx panel");
    strip_name(a, a->mxSel, nm);
    snprintf(b, sizeof(b), a->mxSel ? "Insert %d - %s" : "Master   \x10 Chop Shop", a->mxSel, nm);
    if (g_y2k) y2k_bar(s, FX_X + 1, IN_Y + 2, FX_W - 2, 14, 1);
    else gfx_grad(s, FX_X + 1, IN_Y + 2, FX_W - 2, 14, HEXC(0x4A545A), HEXC(0x40494F));
    if (a->mxSel) {
        int gon = p->insGb[a->mxSel].on;
        ui_text_box(s, F_SMALL, FX_X + 6, IN_Y + 2, FX_W - 62, 14, ui_fit(F_SMALL, b, FX_W - 64), C_TEXT, AL_L);
        ui_text_box(s, F_SMALL, FX_X + FX_W - 56, IN_Y + 2, 50, 14, gon ? "GB on" : "\x12+\x10 GB", gon ? HEXC(0xF7A445) : HEXC(0x9AA6AD), AL_R);
    } else
        ui_text_box(s, F_SMALL, FX_X + 6, IN_Y + 2, FX_W - 12, 14, b, C_TEXT, AL_L);
    Sect sc[3];
    char hb[3][28];
    sects(a, sc, hb);
    for (int k = 0; k < 3; k++) {
        int y = SECT_Y0 + k * SECT_H;
        if (g_y2k) y2k_pad(s, FX_X + 4, y, FX_W - 8, 12, 0x2E2A33, 0x17151A, 0x0A080B, 50);
        else gfx_fill(s, FX_X + 4, y, FX_W - 8, 12, HEXC(0x2B3337));
        ui_text_box(s, F_SMALL, FX_X + 8, y, FX_W - 16, 12, sc[k].head, HEXC(0xAEB9C0), AL_L);
    }
    Cell c[12];
    int n = panel(a, c);
    for (int i = 0; s_stay && i < n; i++)
        if (c[i].id == P_CHAIN) a->mxRow = i;
    s_stay = 0;
    cells_draw(s, c, n, a->mxRow >= 0 ? a->mxRow : -1);
}

void mix_input(App *a, In *in)
{
    Project *p = &a->proj;
    Cell c[12];
    int n = panel(a, c);
    if (a->mxRow >= n) a->mxRow = n - 1;
    if (!in->L && !in->R) {
        if (a->mxRow < 0) {
            if (in->rep & BT_LEFT) a->mxSel = (a->mxSel + MIX_TRACKS - 1) % MIX_TRACKS;
            if (in->rep & BT_RIGHT) a->mxSel = (a->mxSel + 1) % MIX_TRACKS;
            if (in->rep & BT_UP) a->mxRow = (a->mxRow == -2 && a->mxSel) ? -1 : -2;
            if (in->rep & BT_DOWN) {
                if (a->mxRow == -1) a->mxRow = -2;
                else a->mxRow = 0;
            }
            if (!a->mxSel && a->mxRow == -1) a->mxRow = -2;
        } else {
            int topRow = c[a->mxRow].y == c[0].y;
            if ((in->rep & BT_UP) && topRow) a->mxRow = -2;
            else a->mxRow = cells_nav(c, n, a->mxRow, in);
        }
    }
    int id = a->mxRow == -2 ? P_VOL : a->mxRow == -1 ? P_PAN : c[a->mxRow].id;
    int mn, mx, bip;
    char val[28];
    int v = get(a, id, &mn, &mx, &bip, val);
    int d = ui_knob_delta(in, mn, mx);
    if (d) {
        if (in->rep & (BT_UP | BT_DOWN | BT_LEFT | BT_RIGHT)) hist_push(a);
        set(a, id, v + d);
        char b[40];
        get(a, id, &mn, &mx, &bip, val);
        snprintf(b, sizeof(b), "%s %s", lab_of(a, id), val);
        app_status(a, b);
        a->statusT = 40;
    }
    if ((in->down & BT_TRI) && in->R && !in->L) {
        s_page = (s_page + 1) % (FX_SLOTS + 1);
        a->mxRow = 0;
        char b[48];
        if (s_page) snprintf(b, sizeof(b), "FX %d - pick an effect with TYPE", s_page);
        else snprintf(b, sizeof(b), "%s", a->mxSel ? "EQ, sends and duck" : "Clipper, delay and reverb");
        app_status(a, b);
        a->statusT = 50;
        return;
    }
    if (!a->mxSel && (in->down & BT_CRO)) {   /* Master it: one press mastering chain, again takes it off */
        FxSlot *m = p->insFx[0];
        int on = m[0].type == FXT_TONE && m[1].type == FXT_COMP && m[2].type == FXT_LIMIT;
        hist_push(a);
        app_lock();
        if (on) memset(m, 0, sizeof(FxSlot) * FX_SLOTS);
        else spsfx_master_chain(m);
        app_unlock();
        s_page = on ? 0 : 3;
        a->mxRow = 0;
        app_status(a, on ? "Mastering off" : "Mastered: Tone EQ > Compressor > Limiter (-0.3 dB)");
        a->statusT = 120;
        return;
    }
    if (a->mxSel && (in->down & BT_CIR)) {
        hist_push(a);
        p->mix[a->mxSel].mute ^= 1;
    }
    if (a->mxSel && (in->down & BT_CRO)) {
        hist_push(a);
        p->mix[a->mxSel].solo ^= 1;
    }
    if ((in->down & BT_TRI) && (a->mxSel == 0 || in->L)) {
        gb_open_track(a, a->mxSel);
        return;
    }
    if (in->down & BT_TRI) {
        for (int ch = 0; ch < p->numChannels; ch++)
            if (p->ch[ch].mixTrack == a->mxSel) {
                act_select_channel(a, ch);
                a->overlay = OV_CHAN;
                a->chSel = 0;
                break;
            }
    }
}

void mix_touch(App *a, In *in)
{
    if (!(in->tDown || in->tHeld)) return;
    int sl = (in->tsx - MS_X) / MS_W;
    if (in->tsx < MS_X || sl < 0 || sl > MS_VIS) return;
    int t = slot_track(sl);
    if (in->tDown) {
        a->mxSel = t;
        a->mxRow = -2;
    }
    if (in->tsy >= FD_Y - 4 && in->tsy < FD_Y + FD_H + 4) {
        int v = (FD_Y + FD_H - 1 - in->ty) * 127 / (FD_H - 1);
        a->proj.mix[t].vol = (uint8_t)(v < 0 ? 0 : v > 127 ? 127 : v);
    }
}
