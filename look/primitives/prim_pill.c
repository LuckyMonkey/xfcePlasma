#include "prim_pill.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const struct { const char *name; uint32_t rgb; } PALETTE[PRIM_COLOURS] = {
    { "violet", 0xb49bff }, { "coral", 0xff7a70 }, { "sky", 0x5ac8fa },        { "ice", 0xa6defa },
    { "amber", 0xffb340 },  { "silver", 0xc7c7cc }, { "green", 0x5ed872 },     { "periwinkle", 0x9fb0ff },
    { "pink", 0xff8cc6 },   { "orange", 0xff9f5c }, { "teal", 0x4fd6cf },
};

static int known(PrimColour c) { return (int)c >= 0 && c < PRIM_COLOURS; }
uint32_t prim_colour(PrimColour c) { return PALETTE[known(c) ? c : PRIM_SILVER].rgb; }
const char *prim_colour_name(PrimColour c) { return PALETTE[known(c) ? c : PRIM_SILVER].name; }

PrimColour prim_colour_named(const char *name)
{
    int i;
    for (i = 0; name != NULL && i < PRIM_COLOURS; i++)
        if (strcmp(PALETTE[i].name, name) == 0) return (PrimColour)i;
    return PRIM_SILVER;
}

static double channel(uint32_t c)
{
    double v = (double)(c & 0xff) / 255.0;
    return v <= 0.04045 ? v / 12.92 : pow((v + 0.055) / 1.055, 2.4);
}

static double luminance(uint32_t rgb) { return 0.2126 * channel(rgb >> 16) + 0.7152 * channel(rgb >> 8) + 0.0722 * channel(rgb); }

double prim_contrast(uint32_t a, uint32_t b)
{
    double la = luminance(a), lb = luminance(b);
    return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}

uint32_t prim_mix(uint32_t a, uint32_t b, double t)
{
    uint32_t out = 0;
    int shift;
    if (!(t > 0)) t = 0;
    if (t > 1) t = 1;
    for (shift = 16; shift >= 0; shift -= 8) {
        double x = (double)((a >> shift) & 0xff), y = (double)((b >> shift) & 0xff);
        out |= (uint32_t)(x + (y - x) * t + 0.5) << shift;
    }
    return out;
}

uint32_t prim_pill_rest(uint32_t fill, uint32_t behind, uint32_t ink, double min)
{
    double t;
    for (t = 0.45; t > 0; t -= 0.03) {
        uint32_t c = prim_mix(fill, behind, t);
        if (prim_contrast(c, ink) >= min) return c;
    }
    return fill;
}

double prim_fit_cap(const double *natural, size_t n, double room, double lo, double hi)
{
    double cap = hi;
    size_t pass, i;
    /* Water filling: what the short ones leave over is shared by the rest. Each pass settles at least one pill. */
    for (pass = 0; pass <= n; pass++) {
        double left = room, next;
        size_t longer = 0;
        for (i = 0; i < n; i++) {
            if (natural[i] < cap) left -= natural[i];
            else longer++;
        }
        if (longer == 0) return cap;
        next = left / (double)longer;
        if (next >= cap) return cap;
        if (next <= lo) return lo;
        cap = next;
    }
    return cap;
}

size_t prim_range_text(char *out, size_t size, size_t first, size_t last, size_t total)
{
    int n;
    if (last > total) last = total;
    if (first < 1) first = 1;
    if (first > last) first = last;
    if (total == 0 || (first <= 1 && last == total)) n = snprintf(out, size, "%zu", total);
    else n = snprintf(out, size, "%zu-%zu \xc2\xb7 %zu", first, last, total);
    return n < 0 ? 0 : (size_t)n;
}
