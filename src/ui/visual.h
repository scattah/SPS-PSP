#ifndef SPS_VISUAL_H
#define SPS_VISUAL_H
enum { VIS_CARPET = 0, VIS_GRID, VIS_DISC, VIS_SCOPE, VIS_WARP, VIS_TUNNEL, VIS_WALL, VIS_HEAT, VIS_COUNT };
const char *vis_name(int i);
void vis_open(App *a);
void vis_draw(App *a, Surf *s);
void vis_input(App *a, In *in);
void vis_backdrop(App *a, Surf *s, int x, int y, int w, int h);
/* 1.3, the Glass theme: the moving rug behind something, dark (0) at its left to `right` (of 256) at its right; 0 = there is no rug */
int vis_rug(App *a, Surf *s, int x, int y, int w, int h, int left, int right);
/* the live visuals on a plate of glass, over what goes on under it: `under` = up to 5 colours, blurred, from x `ux`, `uw` wide */
void vis_glass(App *a, Surf *s, int x, int y, int w, int h, const uint32_t *under, int n, int ux, int uw);
#endif
