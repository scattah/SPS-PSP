#include <string.h>
#include "melody.h"

#define TPS DSFL_TICKS_PER_STEP

static const char *const k_key[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
static const char *const k_scale[MS_COUNT] = { "Minor", "Major", "Harm. minor", "Dorian", "Phrygian", "Pent. minor", "Pent. major", "Blues" };
static const int8_t k_iv[MS_COUNT][8] = {
    { 0, 2, 3, 5, 7, 8, 10, -1 }, { 0, 2, 4, 5, 7, 9, 11, -1 }, { 0, 2, 3, 5, 7, 8, 11, -1 }, { 0, 2, 3, 5, 7, 9, 10, -1 },
    { 0, 1, 3, 5, 7, 8, 10, -1 }, { 0, 3, 5, 7, 10, -1 }, { 0, 2, 4, 7, 9, -1 }, { 0, 3, 5, 6, 7, 10, -1 } };

const char *melody_key_name(int r) { return k_key[((r % 12) + 12) % 12]; }
const char *melody_scale_name(int s) { return k_scale[s < 0 || s >= MS_COUNT ? 0 : s]; }

static int nsteps(int sc)
{
    int n = 0;
    while (n < 8 && k_iv[sc][n] >= 0) n++;
    return n;
}

int melody_in_scale(int key, int root, int sc)
{
    int pc = ((key - root) % 12 + 12) % 12;
    for (int i = 0; i < nsteps(sc); i++)
        if (k_iv[sc][i] == pc) return 1;
    return 0;
}

/* the 7-note scale chords are built from (pentatonic and blues borrow their parent scale) */
static int parent(int sc) { return sc == MS_PENTMIN || sc == MS_BLUES ? MS_MINOR : sc == MS_PENTMAJ ? MS_MAJOR : sc; }
static int minorish(int sc) { return sc != MS_MAJOR && sc != MS_PENTMAJ; }

/* pitch of scale degree d (0-based, may run past the octave) above base */
static int degree(int base, int sc, int d)
{
    int n = nsteps(sc), o = d >= 0 ? d / n : -((-d + n - 1) / n), i = d - o * n;
    return base + o * 12 + k_iv[sc][i];
}

static unsigned rnd(unsigned *s)
{
    *s = *s * 1103515245u + 12345u;
    return (*s >> 16) & 0x7FFF;
}

static void clear(Project *p, int pat, int ch)
{
    for (int i = p->noteCount - 1; i >= 0; i--)
        if (p->notes[i].pat == pat && p->notes[i].ch == ch) engine_note_remove(p, i);
}

static int add(Project *p, int pat, int ch, int start, int len, int key, int vel)
{
    if (key < 0 || key > 127 || len < 1) return 0;
    Note n;
    memset(&n, 0, sizeof(n));
    n.pat = (uint8_t)pat, n.ch = (uint8_t)ch, n.start = (uint16_t)start, n.len = (uint16_t)len, n.key = (uint8_t)key;
    n.vel = (uint8_t)(vel < 1 ? 1 : vel > 127 ? 127 : vel);
    return engine_note_add(p, &n) >= 0;
}

/* pitch classes of notes on the other channels sounding at tick t (bit mask), and the lowest one */
static unsigned harmony_at(const Project *p, int pat, int ch, int t, int *low)
{
    unsigned m = 0;
    int lo = 999;
    for (int i = 0; i < p->noteCount; i++) {
        const Note *n = &p->notes[i];
        if (n->pat != pat || n->ch == ch || t < n->start || t >= n->start + n->len) continue;
        m |= 1u << (n->key % 12);
        if (n->key < lo) lo = n->key;
    }
    if (low) *low = lo;
    return m;
}

/* ---- write a melody ------------------------------------------------------------------------------------------------ */

static const char *const k_cells[] = { "x---", "x-x-", "--x-", "x--x", "xx-x", "x-xx", "-x-x", "x---", "x-x-", "xxx-", "-xx-" };
#define NCELLS (int)(sizeof(k_cells) / sizeof(k_cells[0]))

static void rhythm(unsigned *s, char *bar)
{
    int hits;
    do {
        hits = 0;
        for (int b = 0; b < 4; b++) {
            const char *c = k_cells[rnd(s) % NCELLS];
            for (int i = 0; i < 4; i++) {
                bar[b * 4 + i] = c[i];
                hits += c[i] == 'x';
            }
        }
    } while (hits < 4 || hits > 10 || bar[0] != 'x');
}

int melody_write(Project *p, int pat, int ch, int lenSteps, int root, int sc, unsigned seed)
{
    if (lenSteps < 16) lenSteps = 16;
    int bars = (lenSteps + 15) / 16, base = 72 + root;
    if (root > 6) base -= 12;
    unsigned s = seed * 2654435761u + 7;
    char A[16], B[16];
    rhythm(&s, A);
    rhythm(&s, B);
    clear(p, pat, ch);
    int n = nsteps(sc), deg = (rnd(&s) % 3) * 2, made = 0;   /* start on the root, third or fifth */
    for (int bar = 0; bar < bars; bar++) {
        /* phrase shape: A A' B A' over four bars, A A' over two */
        const char *r = (bars >= 4 && bar % 4 == 2) ? B : A;
        int last = bar == bars - 1;
        for (int st = 0; st < 16; st++) {
            if (r[st] != 'x') continue;
            int t = (bar * 16 + st) * TPS;
            if (t >= lenSteps * TPS) break;
            int next = st + 1;
            while (next < 16 && r[next] != 'x') next++;
            int len = (next - st) * TPS;
            if (len > 4 * TPS) len = 4 * TPS;
            /* move by step most of the time, sometimes leap */
            int mv = (int)(rnd(&s) % 10);
            int d = mv < 3 ? 1 : mv < 6 ? -1 : mv < 7 ? 2 : mv < 8 ? -2 : mv < 9 ? 0 : (rnd(&s) & 1 ? 3 : -3);
            /* the A' bars answer A: same rhythm, the melody moves the other way */
            if (bar % 2 == 1) d = -d;
            deg += d;
            if (deg < -n) deg = -n + 1;
            if (deg > 2 * n) deg = 2 * n - 1;
            int key = degree(base, sc, deg);
            /* strong beats land on a chord tone when there are chords in the pattern */
            int low;
            unsigned h = harmony_at(p, pat, ch, t, &low);
            if (h && st % 4 == 0) {
                int best = key, bd = 99;
                for (int k = key - 5; k <= key + 5; k++)
                    if ((h >> (k % 12)) & 1 && melody_in_scale(k, root, sc) && (k > key ? k - key : key - k) < bd) best = k, bd = k > key ? k - key : key - k;
                if (bd < 99) key = best;
            } else if (!h && st % 8 == 0) {
                /* no chords: lean on the root, third and fifth on the downbeats */
                int dd = ((deg % n) + n) % n;
                if (dd != 0 && dd != 2 && dd != 4) deg += (dd == 1 || dd == 3 || dd == 5) ? -1 : 1, key = degree(base, sc, deg);
            }
            /* the very last note goes home to the root and rings */
            int isLast = last;
            for (int k = st + 1; k < 16 && isLast; k++)
                if (r[k] == 'x' && (bar * 16 + k) < lenSteps) isLast = 0;
            if (isLast) {
                int o = deg >= 0 ? deg / n : -((-deg + n - 1) / n);
                key = degree(base, sc, o * n);
                len = (16 - st) * TPS;
            }
            int vel = st % 4 == 0 ? 108 : 86 + (int)(rnd(&s) % 14);
            made += add(p, pat, ch, t, len - 2, key, vel);
        }
    }
    return made;
}

/* ---- chord progressions --------------------------------------------------------------------------------------------- */

static const struct {
    const char *name;
    int8_t deg[4];
} k_minProg[] = { { "i - VI - III - VII", { 0, 5, 2, 6 } }, { "i - iv - VI - V", { 0, 3, 5, 4 } }, { "i - VII - VI - VII", { 0, 6, 5, 6 } },
    { "i - v - VI - iv", { 0, 4, 5, 3 } }, { "VI - VII - i - i", { 5, 6, 0, 0 } }, { "i - iv - i - V", { 0, 3, 0, 4 } } },
  k_majProg[] = { { "I - V - vi - IV", { 0, 4, 5, 3 } }, { "vi - IV - I - V", { 5, 3, 0, 4 } }, { "I - vi - IV - V", { 0, 5, 3, 4 } },
    { "ii - V - I - I", { 1, 4, 0, 0 } }, { "I - IV - vi - V", { 0, 3, 5, 4 } }, { "IV - I - V - vi", { 3, 0, 4, 5 } } };

int melody_progression(Project *p, int pat, int ch, int lenSteps, int root, int sc, int variant, const char **name)
{
    int ps = parent(sc), mi = minorish(sc), np = 6;
    int v = ((variant % np) + np) % np;
    const int8_t *deg = mi ? k_minProg[v].deg : k_majProg[v].deg;
    if (name) *name = mi ? k_minProg[v].name : k_majProg[v].name;
    if (lenSteps < 16) lenSteps = 16;
    int span = lenSteps * TPS / 4, made = 0;
    clear(p, pat, ch);
    int prev[3] = { 60, 64, 67 };
    for (int c = 0; c < 4; c++) {
        int tones[3];
        for (int i = 0; i < 3; i++) {
            int k = degree(48 + root, ps, deg[c] + i * 2), pc = k % 12;
            /* voice each tone as close as possible to the last chord, inside 55..72 */
            int best = 0, bd = 99;
            for (int o = 4; o <= 6; o++) {
                int cand = o * 12 + pc;
                if (cand < 55 || cand > 72) continue;
                int dd = cand > prev[i] ? cand - prev[i] : prev[i] - cand;
                if (dd < bd) bd = dd, best = cand;
            }
            tones[i] = best ? best : 60 + pc;
        }
        for (int i = 0; i < 3; i++) {
            made += add(p, pat, ch, c * span, span - 4, tones[i], 96);
            prev[i] = tones[i];
        }
        /* the root an octave down for weight */
        int pc0 = degree(48 + root, ps, deg[c]) % 12, lo = tones[0] < tones[1] ? (tones[0] < tones[2] ? tones[0] : tones[2]) : (tones[1] < tones[2] ? tones[1] : tones[2]);
        int rk = 36 + pc0;
        while (rk + 12 < lo - 7) rk += 12;
        made += add(p, pat, ch, c * span, span - 4, rk, 90);
    }
    return made;
}

/* ---- bass from chords ------------------------------------------------------------------------------------------------ */

int melody_bass(Project *p, int pat, int ch, int lenSteps, int root, int sc, unsigned seed)
{
    if (lenSteps < 16) lenSteps = 16;
    unsigned s = seed * 40503u + 3;
    static const char *const k_bp[] = { "x-------x-x-----", "x-----x---x-----", "x--x--x-----x---", "x-------x-----x-", "x-x-----x-------" };
    const char *pat16 = k_bp[rnd(&s) % 5];
    int ps = parent(sc), made = 0;
    static const int8_t fallback[4] = { 0, 5, 2, 6 };
    clear(p, pat, ch);
    for (int st = 0; st < lenSteps; st++) {
        if (pat16[st % 16] != 'x') continue;
        int t = st * TPS, low = 999;
        harmony_at(p, pat, ch, t, &low);
        int pc;
        if (low < 999) pc = low % 12;
        else pc = degree(root, ps, fallback[(st * 4 / lenSteps) & 3]) % 12;
        int next = st + 1;
        while (next < lenSteps && pat16[next % 16] != 'x') next++;
        int len = (next - st) * TPS;
        made += add(p, pat, ch, t, len - 2, 36 + pc, st % 16 == 0 ? 120 : 104);
    }
    return made;
}

/* ---- arpeggiate this channel's chords --------------------------------------------------------------------------------- */

int melody_arp(Project *p, int pat, int ch, int lenSteps)
{
    (void)lenSteps;
    static Note grp[DSFL_MAX_NOTES];
    int ng = 0;
    for (int i = 0; i < p->noteCount; i++)
        if (p->notes[i].pat == pat && p->notes[i].ch == ch) grp[ng++] = p->notes[i];
    if (!ng) return 0;
    clear(p, pat, ch);
    int made = 0;
    static uint8_t used[DSFL_MAX_NOTES];
    memset(used, 0, (size_t)ng);
    for (int i = 0; i < ng; i++) {
        if (used[i]) continue;
        int keys[8], nk = 0, start = grp[i].start, end = grp[i].start + grp[i].len, vel = grp[i].vel;
        for (int j = i; j < ng; j++)
            if (!used[j] && grp[j].start == start && nk < 8) {
                used[j] = 1;
                int dup = 0;
                for (int q = 0; q < nk; q++) dup |= keys[q] == grp[j].key;
                if (!dup) keys[nk++] = grp[j].key;
                if (grp[j].start + grp[j].len > end) end = grp[j].start + grp[j].len;
            }
        for (int a = 0; a < nk; a++)   /* low to high */
            for (int b = a + 1; b < nk; b++)
                if (keys[b] < keys[a]) { int t = keys[a]; keys[a] = keys[b]; keys[b] = t; }
        if (nk == 1) { made += add(p, pat, ch, start, end - start, keys[0], vel); continue; }
        /* up through the chord, the top an octave up, then back down: 1-3-5-8-5-3 */
        int seq[16], ns = 0;
        for (int a = 0; a < nk; a++) seq[ns++] = keys[a];
        seq[ns++] = keys[0] + 12;
        for (int a = nk - 1; a > 0; a--) seq[ns++] = keys[a];
        for (int t = start, k = 0; t < end; t += TPS, k++)
            made += add(p, pat, ch, t, TPS - 4, seq[k % ns], k % 4 == 0 ? vel : vel * 85 / 100);
    }
    return made;
}

/* ---- snap to key, humanize --------------------------------------------------------------------------------------------- */

int melody_snap(Project *p, int pat, int ch, int root, int sc)
{
    int moved = 0;
    for (int i = 0; i < p->noteCount; i++) {
        Note *n = &p->notes[i];
        if (n->pat != pat || n->ch != ch || melody_in_scale(n->key, root, sc)) continue;
        int k = n->key;
        if (k > 0 && melody_in_scale(k - 1, root, sc)) k--;
        else if (k < 127 && melody_in_scale(k + 1, root, sc)) k++;
        else if (k > 1 && melody_in_scale(k - 2, root, sc)) k -= 2;
        n->key = (uint8_t)k;
        moved++;
    }
    return moved;
}

int melody_humanize(Project *p, int pat, int ch, unsigned seed)
{
    unsigned s = seed * 69069u + 1;
    int made = 0;
    for (int i = 0; i < p->noteCount; i++) {
        Note *n = &p->notes[i];
        if (n->pat != pat || n->ch != ch) continue;
        int v = n->vel + (int)(rnd(&s) % 29) - 14;
        n->vel = (uint8_t)(v < 40 ? 40 : v > 127 ? 127 : v);
        int dt = (int)(rnd(&s) % 7) - 3;
        if (n->start > 3) n->start = (uint16_t)(n->start + dt);
        made++;
    }
    return made;
}
