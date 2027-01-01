/* The corner toast: one line in the lower left that says where something is (a link, a file). It rises out of the
 * bottom edge with a small overshoot, and leaves by the left edge as if a hook pulled it: a small lift the other way,
 * then an accelerating yank. Frown's hovered link and Fide's file address both move this way.
 *
 * A primitive: plain C11, no toolkit, no allocation, no state of its own. The caller owns the clock and the drawing.
 * This folder is the one source; other apps carry checked copies (see README.md). */
#ifndef PRIM_TOAST_H
#define PRIM_TOAST_H

#ifdef __cplusplus
extern "C" {
#endif

#define PRIM_TOAST_IN_MS  180
#define PRIM_TOAST_OUT_MS 340

typedef struct {
  double dx, dy;   /* px from its place in the corner */
  double alpha;    /* 0 to 1 */
  int    done;     /* the movement is over: in place, or gone */
} PrimToast;

/* ms after it began to come, for a toast this high */
PrimToast prim_toast_in (double ms, double height);

/* ms after it began to go; out: how far left until nothing of it shows (its width, its distance from the edge) */
PrimToast prim_toast_out (double ms, double out);

#ifdef __cplusplus
}
#endif
#endif
