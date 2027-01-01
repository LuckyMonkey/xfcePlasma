/* The look's numbers: one table of colours by what they are for, and of sizes and times. Frown, Fide and xfcePlasma's
 * `look/` read them from here (as C, as GTK style text, or as CSS variables) instead of typing them again.
 * docs/LOOK.md says when to use which.
 *
 * A primitive: plain C11, no toolkit, no allocation. This folder is the one source; see README.md. */
#ifndef PRIM_LOOK_H
#define PRIM_LOOK_H
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    LOOK_SURFACE,      /* a solid panel, where there is nothing worth seeing through to */
    LOOK_CONTROL,      /* a round button at rest, on glass */
    LOOK_RAISED,       /* the same under the pointer; a field */
    LOOK_LINE,         /* a border, a divider */
    LOOK_TEXT,         /* words and icons you act on */
    LOOK_QUIET,        /* second words: a description, a time */
    LOOK_FAINT,        /* third words: a count, a section name. The palest that may carry meaning */
    LOOK_OFF,          /* switched off; never the only sign of it */
    LOOK_METER,        /* the filled part of a meter */
    LOOK_BRAND,        /* Frown violet: the app's own mark, a few px, never text */
    LOOK_FOCUS,        /* the ring around what the keyboard is on */
    LOOK_TYPING,       /* the caret and the field being typed in */
    LOOK_DANGER,       /* close, delete */
    LOOK_DANGER_HOT,   /* the same under the pointer */
    LOOK_COLOURS
} LookColour;

uint32_t prim_look_colour(LookColour c);        /* 0xRRGGBB */
const char *prim_look_name(LookColour c);       /* "surface" */

/* px. Words: nothing anybody must read is under LOOK_FONT_SMALL. */
#define LOOK_FONT_SMALL   12
#define LOOK_FONT         13
#define LOOK_FONT_STRONG  14    /* pills and buttons; semibold */
#define LOOK_FONT_HEAD    18
#define LOOK_WEIGHT       600
/* px. Things you press: a circle or a capsule, never a square with soft corners. */
#define LOOK_ROUND        30    /* every round button */
#define LOOK_PILL         32    /* a pill with room */
#define LOOK_PILL_LEAST   22    /* a pill in a full row */
#define LOOK_TOUCH        44    /* the least area a finger gets, whatever is drawn */
#define LOOK_ICON         16
/* px. Corners: capsule (half the height), ghost (PRIM_GHOST_RADIUS), panel, row. */
#define LOOK_PANEL_RADIUS 16
#define LOOK_ROW_RADIUS   11
#define LOOK_STEP          4    /* gaps are 4, 8, 12, 16, 24 */
#define LOOK_RING          2
/* ms */
#define LOOK_MS_ANSWER   160    /* a colour answers the pointer */

/* All of it as text for a style sheet. web 0: "@define-color look_text #f2f2f5;" for GTK. web 1: ":root{--look-text:#f2f2f5;
 * ... --look-font:13px; ...}". Writes at most size bytes with the final 0; returns the length it wanted. */
size_t prim_look_css(char *out, size_t size, int web);

#ifdef __cplusplus
}
#endif
#endif
