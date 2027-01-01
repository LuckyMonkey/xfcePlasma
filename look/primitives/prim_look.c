#include "prim_look.h"
#include <stdio.h>

static const struct { const char *name; uint32_t rgb; } table[LOOK_COLOURS] = {
    { "surface", 0x141416 }, { "control", 0x0c0c0e }, { "raised", 0x24242a }, { "line", 0x3a3a42 },
    { "text", 0xf2f2f5 },    { "quiet", 0xb8b8c0 },   { "faint", 0x8e8e98 },  { "off", 0x6a6a74 },
    { "meter", 0xdddddd },   { "brand", 0x8a6cff },   { "focus", 0xb9a6ff },  { "typing", 0x5ac8fa },
    { "danger", 0xe5484d },  { "danger-hot", 0xff5c61 },
};
static const struct { const char *name; int n; const char *unit; } sizes[] = {
    { "font-small", LOOK_FONT_SMALL, "px" }, { "font", LOOK_FONT, "px" }, { "font-strong", LOOK_FONT_STRONG, "px" },
    { "font-head", LOOK_FONT_HEAD, "px" }, { "weight", LOOK_WEIGHT, "" }, { "round", LOOK_ROUND, "px" },
    { "pill", LOOK_PILL, "px" }, { "pill-least", LOOK_PILL_LEAST, "px" }, { "touch", LOOK_TOUCH, "px" },
    { "icon", LOOK_ICON, "px" }, { "panel-radius", LOOK_PANEL_RADIUS, "px" }, { "row-radius", LOOK_ROW_RADIUS, "px" },
    { "step", LOOK_STEP, "px" }, { "ring", LOOK_RING, "px" }, { "answer", LOOK_MS_ANSWER, "ms" },
};

static int known(LookColour c) { return (unsigned)c < LOOK_COLOURS; }
uint32_t prim_look_colour(LookColour c) { return table[known(c) ? c : LOOK_TEXT].rgb; }
const char *prim_look_name(LookColour c) { return table[known(c) ? c : LOOK_TEXT].name; }

size_t prim_look_css(char *out, size_t size, int web)
{
    size_t n = 0, k;
    char name[32];
#define PUT(...) n += (size_t)snprintf(n < size ? out + n : NULL, n < size ? size - n : 0, __VA_ARGS__)
    if (size) out[0] = 0;
    if (web) PUT(":root{");
    for (k = 0; k < LOOK_COLOURS; k++) {
        size_t i;
        for (i = 0; table[k].name[i] && i + 1 < sizeof name; i++)
            name[i] = !web && table[k].name[i] == '-' ? '_' : table[k].name[i];
        name[i] = 0;
        if (web) PUT("--look-%s:#%06x;", name, (unsigned)table[k].rgb);
        else PUT("@define-color look_%s #%06x;\n", name, (unsigned)table[k].rgb);
    }
    if (web) {
        for (k = 0; k < sizeof sizes / sizeof *sizes; k++) PUT("--look-%s:%d%s;", sizes[k].name, sizes[k].n, sizes[k].unit);
        PUT("}\n");
    }
#undef PUT
    return n;
}
