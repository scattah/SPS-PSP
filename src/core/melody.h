#ifndef SPS_MELODY_H
#define SPS_MELODY_H
/* SPS melody tools: write melodies, progressions, basslines and arps in a key, on one channel of a pattern.
   Every tool works on Project notes only, so undo and saving work as for hand-drawn notes. */
#include "engine.h"

enum { MS_MINOR = 0, MS_MAJOR, MS_HARMINOR, MS_DORIAN, MS_PHRYGIAN, MS_PENTMIN, MS_PENTMAJ, MS_BLUES, MS_COUNT };

const char *melody_key_name(int root);      /* "C", "C#"... */
const char *melody_scale_name(int scale);
int melody_in_scale(int key, int root, int scale);

/* each returns how many notes it wrote or changed; seed / variant pick a different idea each time */
int melody_write(Project *p, int pat, int ch, int lenSteps, int root, int scale, unsigned seed);
int melody_progression(Project *p, int pat, int ch, int lenSteps, int root, int scale, int variant, const char **name);
int melody_bass(Project *p, int pat, int ch, int lenSteps, int root, int scale, unsigned seed);
int melody_arp(Project *p, int pat, int ch, int lenSteps);
int melody_snap(Project *p, int pat, int ch, int root, int scale);
int melody_humanize(Project *p, int pat, int ch, unsigned seed);

#endif
