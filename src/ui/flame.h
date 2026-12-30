#ifndef SPS_FLAME_H
#define SPS_FLAME_H
/* The burning playhead (1.3): two thin strands of flame twisting round each other, lit all the way down. Where it touches a
   note the paper catches: the flames leap up, the clip chars behind the line with a glowing edge, sparks lift off, and it
   heals. The Mac app's src/ui/FirePlayhead.cpp, made light enough for the PSP. */
typedef struct {
    int16_t x, y;                 /* where it was touched */
    int16_t x0, y0, x1, y1;       /* the paper: nothing chars outside it */
    uint8_t power;                /* how hard, 0..255 */
    uint32_t at;                  /* the frame */
} FlameTouch;
enum { FLAME_LIST = 0, FLAME_ROLL, FLAME_LISTS };
void flame_touch(int list, int x, int y, int x0, int y0, int x1, int y1, int power, uint32_t frame);
void flame_clear(int list);
void flame_draw(Surf *s, int list, int x, int y0, int y1, int clipL, int clipR, uint32_t frame);
#endif
