#ifndef SPS_Y2K_H
#define SPS_Y2K_H
/* SPS Y2K look: glossy chrome bars, neon-crimson pads, chrome knobs.
   Everything here is drawn in "raw" colours (bit 15 clear), which the theme passes through untouched,
   so the gloss and glow look the same whatever the theme maps the rest of the screen to.
   On only with the Scattah theme (skin_set turns it on and off). */
#include <stdint.h>
#include "gfx.h"

extern int g_y2k;

/* 1.3, the Glass theme: the Mac app's look. On top of the above: every pattern, track and channel has a neon colour of its
   own on coloured glass, and the frames have a rim that runs through the whole spectrum. */
extern int g_glass;
uint32_t gl_vivid(int i);                       /* neighbours are far apart, so a list reads as a list */
uint32_t gl_rainbow(int t256);                  /* the rim's colours, 0..256 along it */
void gl_line(Surf *s, int x, int y, int w);     /* a rainbow line */
void gl_rim(Surf *s, int x, int y, int w, int h, int k256); /* round a box, corners off; k: how bright */
/* a plate of coloured glass: dark in the middle, its edge lit; `strip`: a bright bar down its left side */
void gl_plate(Surf *s, int x, int y, int w, int h, uint32_t rgb, int lit256, int strip);
void gl_panel(Surf *s, int x, int y, int w, int h, uint32_t top, uint32_t bot); /* a clear plate with a white rim */

#define Y2K_RED 0xE8203F
#define Y2K_HOT 0xFF4D6D

/* the neon: -1 = crimson as drawn, 0..359 = every crimson becomes this hue, -2 = every crimson becomes silver */
void y2k_set_hue(int hue);
uint32_t y2k_tint(uint32_t rgb);
/* rgb888 -> raw colour, in the theme's neon */
Col y2k_c(uint32_t rgb);
uint32_t y2k_mix(uint32_t a, uint32_t b, int t256);
uint32_t y2k_scale(uint32_t a, int k256);

/* a vertical gradient, raw */
void y2k_grad(Surf *s, int x, int y, int w, int h, uint32_t top, uint32_t bot);
/* a glossy pad: rounded corners, dark edge, top-to-bottom gradient, a specular band over the top
   ~40% and a bright 1px rim on top. */
void y2k_pad(Surf *s, int x, int y, int w, int h, uint32_t top, uint32_t bot, uint32_t edge, int gloss);
/* a soft halo just outside a rectangle (blends into whatever is there) */
void y2k_glow(Surf *s, int x, int y, int w, int h, uint32_t rgb, int a16);
/* chrome bar (toolbar, title bars, hint bar) with a neon line on the top or bottom edge */
void y2k_bar(Surf *s, int x, int y, int w, int h, int neonBottom);
/* chrome knob with a neon value arc */
void y2k_knob(Surf *s, int cx, int cy, int r, int val, int min, int max, int bipolar, int focus);
/* neon LED; rgb is the final (theme-mapped) colour */
void y2k_led(Surf *s, int cx, int cy, int on, uint32_t rgb);

#endif
