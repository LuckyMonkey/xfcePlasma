/* The corner toast; see prim_toast.h. */
#include "prim_toast.h"
#include <math.h>

static double share (double ms, double whole) { double p = ms / whole; return !(p > 0) ? 0 : p > 1 ? 1 : p; }

PrimToast prim_toast_in (double ms, double height)
{
  const double k = 1.70158;                        /* ease-out-back: rises, overshoots a hair, settles */
  double p = share (ms, PRIM_TOAST_IN_MS), q = p - 1, e = 1 + (k + 1) * q * q * q + k * q * q;
  PrimToast t = { 0, 0, 1, 1 };
  if (p >= 1) return t;
  t.dy = (1 - e) * height;
  t.alpha = p * 2.5 > 1 ? 1 : p * 2.5;
  t.done = 0;
  return t;
}

PrimToast prim_toast_out (double ms, double out)
{
  double p = share (ms, PRIM_TOAST_OUT_MS), q;
  PrimToast t = { 0, 0, 1, 0 };
  if (p < 0.2) {                                   /* the lift before the pull */
    t.dx = 6 * sin (p / 0.2 * 1.57079632679489662);
    return t;
  }
  q = (p - 0.2) / 0.8;
  t.dx = 6 - (out + 6) * q * q * q;                /* ease-in: the hook accelerates */
  t.alpha = q > 0.85 ? 1 - (q - 0.85) / 0.15 : 1;  /* solid until it is nearly off the edge */
  if (p >= 1) { t.alpha = 0; t.done = 1; }
  return t;
}
