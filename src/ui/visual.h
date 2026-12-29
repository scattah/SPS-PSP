#ifndef SPS_VISUAL_H
#define SPS_VISUAL_H
enum { VIS_CARPET = 0, VIS_GRID, VIS_DISC, VIS_SCOPE, VIS_WARP, VIS_TUNNEL, VIS_WALL, VIS_COUNT };
const char *vis_name(int i);
void vis_open(App *a);
void vis_draw(App *a, Surf *s);
void vis_input(App *a, In *in);
void vis_backdrop(App *a, Surf *s, int x, int y, int w, int h);
#endif
