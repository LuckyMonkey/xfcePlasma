/* The ghost bevel: one see-through, near-black shape that grows out of a window edge. Flat where it meets the edge,
 * rounded where it floats, with concave fillets at the sides so it flares out of the edge instead of sitting on it.
 * Each group of buttons gets its own; the content fills the window underneath, scrolls under them, and is clickable
 * everywhere between them.
 *
 * A primitive: plain C11, no toolkit, no allocation. It says where the outline goes and what is painted in which order;
 * the app paints (cairo, a GTK snapshot, SVG). This folder is the one source; see README.md. */
#ifndef PRIM_GHOST_H
#define PRIM_GHOST_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PRIM_GHOST_FILLET 12.0  /* width of the flare on each side, px */
#define PRIM_GHOST_SHADOW 6.0   /* room beyond the shape for its soft shadow, px */
#define PRIM_GHOST_RADIUS 18.0  /* the round corners where it floats, px (less on a low ghost) */
#define PRIM_GHOST_SEGS   10

typedef struct { char op; double x[6]; } PrimSeg;           /* 'M' x,y   'L' x,y   'C' x1,y1,x2,y2,x,y   'Z' */
typedef struct { double r, g, b, a; } PrimRgba;

/* The outline: the edge is y = 0, the flares reach it at x = 0 and x = width, the shape ends at y = height. A ghost on
 * the bottom edge is the same one drawn upside down. Fills at most PRIM_GHOST_SEGS, returns how many. */
size_t prim_ghost_outline(double width, double height, double fillet, double radius, PrimSeg *out);
/* The same as an SVG path ("M0 0C..."). Writes at most size bytes with the final 0; returns the length it wanted. */
size_t prim_ghost_svg(double width, double height, double fillet, double radius, char *out, size_t size);
double prim_ghost_radius(double height);                    /* the radius for a ghost this high */

/* What to paint, in this order: the outline moved down 2 px and stroked with each shadow width; filled with the glass;
 * filled with the sheen (stops from the edge to the far side); the rim stroked 2 px wide, clipped to the shape (so 1 px
 * shows); the line stroked 1 px wide. */
#define PRIM_GHOST_SHADOWS 6
double prim_ghost_shadow_width(int k);                      /* k = 0 .. PRIM_GHOST_SHADOWS - 1, widest first */
extern const PrimRgba prim_ghost_shadow, prim_ghost_glass, prim_ghost_rim, prim_ghost_line;
extern const struct PrimStop { double at; PrimRgba c; } prim_ghost_sheen[3];

#ifdef __cplusplus
}
#endif
#endif
