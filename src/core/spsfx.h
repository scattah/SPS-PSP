#ifndef SPS_FX_H
#define SPS_FX_H
/* SPS insert effects: two slots on every mixer insert, after the EQ and before the sends. */
#include <stdint.h>

enum {
    FXT_OFF = 0, FXT_FILTER, FXT_DRIVE, FXT_LOFI, FXT_CHORUS, FXT_PHASER, FXT_COMP, FXT_WIDE, FXT_TREM,
    FXT_DELAY, FXT_FLANGER, FXT_LIMIT, FXT_EXCITE, FXT_TONE,
    /* 1.1: added at the end, so songs saved by 1.0 keep their effects */
    FXT_REVERB, FXT_TAPE, FXT_REVERSE, FXT_PUMP, FXT_GATE, FXT_NGATE, FXT_WAH, FXT_RING, FXT_RESON, FXT_ROTARY,
    FXT_VINYL, FXT_RADIO, FXT_FOLD, FXT_SUB, FXT_PUNCH, FXT_COUNT
};
#define FX_SLOTS 3

typedef struct {
    uint8_t type, mix, a, b, c;
} FxSlot;

const char *spsfx_name(int type);
/* how many of a, b, c this type uses, and their labels */
int spsfx_params(int type, const char **la, const char **lb, const char **lc);
/* a value as text, e.g. "1.2kHz" */
void spsfx_value(int type, int which, int v, char *out, int n);
/* set a slot to its type's defaults */
void spsfx_defaults(FxSlot *f, int type);
/* process one slot of insert k, in place, on the track's int32 buffers (32768 = full scale) */
void spsfx_process(const FxSlot *f, int k, int slot, int32_t *l, int32_t *r, uint32_t n, uint32_t rate);
/* one press mastering on the master: Tone EQ, glue Compressor, Limiter */
void spsfx_master_chain(FxSlot *slots);
/* where the song is, once per audio block: the beat at its first sample and beats per sample (tempo-synced effects) */
void spsfx_clock(double beat, float beatsPerSample);
/* does this effect go on sounding after its input stops? */
int spsfx_has_tail(int type);
/* one-press chains: each fills all three slots */
int spsfx_chain_count(void);
const char *spsfx_chain_name(int i);
int spsfx_chain_of(const FxSlot *slots);      /* which chain these three effects are, -1 = none */
void spsfx_chain_apply(FxSlot *slots, int i);
/* forget all effect state (on stop, song load) */
void spsfx_reset(void);

#endif
