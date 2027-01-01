#include "prim_ghost.h"
#include <math.h>
#include <stdio.h>

const PrimRgba prim_ghost_shadow = { 0, 0, 0, 0.045 }, prim_ghost_glass = { 0.015, 0.015, 0.02, 0.84 },
               prim_ghost_rim = { 1, 1, 1, 0.16 }, prim_ghost_line = { 0, 0, 0, 0.55 };
const struct PrimStop prim_ghost_sheen[3] = { { 0.0, { 1, 1, 1, 0.10 } }, { 0.55, { 1, 1, 1, 0.02 } }, { 1.0, { 1, 1, 1, 0.0 } } };

double prim_ghost_shadow_width(int k) { return (PRIM_GHOST_SHADOWS - k) * 1.6; }
double prim_ghost_radius(double height) { return height / 2 < PRIM_GHOST_RADIUS ? height / 2 : PRIM_GHOST_RADIUS; }

/* A quarter circle as one cubic, leaving along (dx, dy) and turning to end at (x, y). */
static PrimSeg quarter(double fx, double fy, int across_first, double x, double y)
{
    const double k = 0.5522847498307936;
    PrimSeg s = { 'C', { fx, fy, x, y, x, y } };
    if (across_first) { s.x[0] = fx + (x - fx) * k; s.x[3] = y - (y - fy) * k; }
    else { s.x[1] = fy + (y - fy) * k; s.x[2] = x - (x - fx) * k; }
    return s;
}

size_t prim_ghost_outline(double width, double height, double fillet, double radius, PrimSeg *out)
{
    double x0 = fillet, x1 = width - fillet, r = radius;
    size_t n = 0;
    if (r > height - fillet) r = height - fillet;
    if (r > (x1 - x0) / 2) r = (x1 - x0) / 2;
    if (!(r > 0)) r = 0;
    out[n++] = (PrimSeg){ 'M', { 0, 0 } };
    out[n++] = quarter(0, 0, 1, x0, fillet);                     /* flare out of the edge */
    out[n++] = (PrimSeg){ 'L', { x0, height - r } };
    out[n++] = quarter(x0, height - r, 0, x0 + r, height);       /* rounded where it floats */
    out[n++] = (PrimSeg){ 'L', { x1 - r, height } };
    out[n++] = quarter(x1 - r, height, 1, x1, height - r);
    out[n++] = (PrimSeg){ 'L', { x1, fillet } };
    out[n++] = quarter(x1, fillet, 0, width, 0);                 /* and back into the edge */
    out[n++] = (PrimSeg){ 'Z', { 0 } };
    return n;
}

size_t prim_ghost_svg(double width, double height, double fillet, double radius, char *out, size_t size)
{
    PrimSeg seg[PRIM_GHOST_SEGS];
    size_t n = prim_ghost_outline(width, height, fillet, radius, seg), i, at = 0;
    if (size) out[0] = '\0';
    for (i = 0; i < n; i++) {
        const double *x = seg[i].x;
        char b[160];
        int len = seg[i].op == 'Z' ? snprintf(b, sizeof b, "Z")
                : seg[i].op == 'C' ? snprintf(b, sizeof b, "C%.2f %.2f %.2f %.2f %.2f %.2f", x[0], x[1], x[2], x[3], x[4], x[5])
                : snprintf(b, sizeof b, "%c%.2f %.2f", seg[i].op, x[0], x[1]);
        if (len < 0) len = 0;
        if (at + (size_t)len < size) snprintf(out + at, size - at, "%s", b);
        at += (size_t)len;
    }
    return at;
}
