/* Coloured pills: one palette, readable text on every colour, sharing a row fairly, and the "54-202 · 1029" text.
 * A primitive: plain C11, no toolkit, no allocation. This folder is the one source; see README.md. */
#ifndef PRIM_PILL_H
#define PRIM_PILL_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Light enough that near-black text passes WCAG AA (4.5:1) on every one. */
typedef enum {
    PRIM_VIOLET, PRIM_CORAL, PRIM_SKY, PRIM_ICE, PRIM_AMBER, PRIM_SILVER, PRIM_GREEN, PRIM_PERIWINKLE, PRIM_PINK,
    PRIM_ORANGE, PRIM_TEAL, PRIM_COLOURS
} PrimColour;

#define PRIM_PILL_INK 0x111111u              /* the text on a pill */

uint32_t prim_colour(PrimColour c);          /* 0xRRGGBB; silver for anything unknown */
const char *prim_colour_name(PrimColour c);
PrimColour prim_colour_named(const char *name);

double prim_contrast(uint32_t a, uint32_t b);                        /* WCAG 2 contrast ratio, 1 to 21 */
uint32_t prim_mix(uint32_t a, uint32_t b, double share_of_b);
/* A pill that is not the chosen one: the same colour taken toward what lies behind it, but only as far as `ink`
 * stays readable on it at `min` contrast. */
uint32_t prim_pill_rest(uint32_t fill, uint32_t behind, uint32_t ink, double min);

/* Pills share a row: the widest one may be this wide so that all n fit into `room`. Short ones keep their size, long
 * ones give way first. Never below lo nor above hi, so with too many pills the row is still wider than the room. */
double prim_fit_cap(const double *natural, size_t n, double room, double lo, double hi);

/* The lines in view and how many there are: "54-202 · 1029" (first counts from 1). With everything in view, only
 * the total. Writes at most size bytes with the final 0; returns the length it wanted. */
size_t prim_range_text(char *out, size_t size, size_t first, size_t last, size_t total);

#ifdef __cplusplus
}
#endif
#endif
