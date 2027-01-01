/* frost-toast: the desktop's own small toast, drawn like Frown. One ghost grows out of the bottom edge of the work area,
 * in the lower right, rises in, and is pulled off by the right edge (owner, 2026-12-31: "on the right side"). It never fades and never takes a click.
 *
 *   frost-toast volume 45          frost-toast muted 45          frost-toast light 60
 *
 * The first call stays for a few minutes, so the next key press shows at once; later calls hand it their numbers over
 * the session bus. Shape and movement come from primitives/ (see its README). GTK 3, no settings, no files. */
#include <gtk/gtk.h>
#include <string.h>
#include "prim_ghost.h"
#include "prim_toast.h"

#define STAY_MS  1400
#define IDLE_S   300
#define BODY_W   214.0
#define BODY_H   38.0
#define RIGHT    24     /* px between it and the right edge */
#define CELLS    20

typedef enum { VOLUME, MUTED, LIGHT } Kind;

static struct {
  GtkWidget *win;
  Kind       kind;
  gint       value;
  gint       phase;    /* 0 away, 1 coming or here, 2 going */
  gint64     t0;
  guint      tick, stay, idle;
  PrimToast  at;
} T;

static void
ink (cairo_t *cr, PrimRgba c)
{
  cairo_set_source_rgba (cr, c.r, c.g, c.b, c.a);
}

static void
outline (cairo_t *cr)
{
  PrimSeg s[PRIM_GHOST_SEGS];
  size_t n = prim_ghost_outline (BODY_W, BODY_H, PRIM_GHOST_FILLET, prim_ghost_radius (BODY_H), s);
  cairo_new_path (cr);
  for (size_t i = 0; i < n; i++) {
    const double *x = s[i].x;
    if (s[i].op == 'M')
      cairo_move_to (cr, x[0], x[1]);
    else if (s[i].op == 'L')
      cairo_line_to (cr, x[0], x[1]);
    else if (s[i].op == 'C')
      cairo_curve_to (cr, x[0], x[1], x[2], x[3], x[4], x[5]);
    else
      cairo_close_path (cr);
  }
}

static void
ghost (cairo_t *cr)
{
  cairo_save (cr);
  cairo_translate (cr, 0, 2);
  for (int k = 0; k < PRIM_GHOST_SHADOWS; k++) {
    outline (cr);
    ink (cr, prim_ghost_shadow);
    cairo_set_line_width (cr, prim_ghost_shadow_width (k));
    cairo_stroke (cr);
  }
  cairo_restore (cr);
  outline (cr);
  ink (cr, prim_ghost_glass);
  cairo_fill (cr);
  cairo_pattern_t *g = cairo_pattern_create_linear (0, 0, 0, BODY_H);
  for (guint i = 0; i < G_N_ELEMENTS (prim_ghost_sheen); i++) {
    PrimRgba c = prim_ghost_sheen[i].c;
    cairo_pattern_add_color_stop_rgba (g, prim_ghost_sheen[i].at, c.r, c.g, c.b, c.a);
  }
  outline (cr);
  cairo_set_source (cr, g);
  cairo_fill (cr);
  cairo_pattern_destroy (g);
  cairo_save (cr);
  outline (cr);
  cairo_clip (cr);
  outline (cr);
  ink (cr, prim_ghost_rim);
  cairo_set_line_width (cr, 2);
  cairo_stroke (cr);
  cairo_restore (cr);
  outline (cr);
  ink (cr, prim_ghost_line);
  cairo_set_line_width (cr, 1);
  cairo_stroke (cr);
}

/* 16 x 16 at 0,0 */
static void
glyph (cairo_t *cr)
{
  cairo_set_source_rgb (cr, 0.93, 0.93, 0.94);
  cairo_set_line_width (cr, 1.6);
  cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
  if (T.kind == LIGHT) {
    cairo_arc (cr, 8, 8, 3, 0, 2 * G_PI);
    cairo_fill (cr);
    for (int i = 0; i < 8; i++) {
      cairo_save (cr);
      cairo_translate (cr, 8, 8);
      cairo_rotate (cr, i * G_PI / 4);
      cairo_move_to (cr, 5.4, 0);
      cairo_line_to (cr, 7.2, 0);
      cairo_restore (cr);
      cairo_stroke (cr);
    }
    return;
  }
  cairo_move_to (cr, 1, 5.5);
  cairo_line_to (cr, 4, 5.5);
  cairo_line_to (cr, 8, 2);
  cairo_line_to (cr, 8, 14);
  cairo_line_to (cr, 4, 10.5);
  cairo_line_to (cr, 1, 10.5);
  cairo_close_path (cr);
  cairo_fill (cr);
  if (T.kind == MUTED) {
    cairo_move_to (cr, 10.5, 5.8);
    cairo_line_to (cr, 15, 10.3);
    cairo_move_to (cr, 15, 5.8);
    cairo_line_to (cr, 10.5, 10.3);
    cairo_stroke (cr);
    return;
  }
  for (int i = 0; i < 2; i++)
    if (T.value > i * 50) {
      cairo_new_sub_path (cr);
      cairo_arc (cr, 8, 8, 3.4 + 3 * i, -0.85, 0.85);
      cairo_stroke (cr);
    }
}

/* Whole pixels in a sunken well, like Frown's loading meter. */
static void
meter (cairo_t *cr, double x, double y)
{
  cairo_set_antialias (cr, CAIRO_ANTIALIAS_NONE);
  cairo_set_source_rgb (cr, 0.03, 0.03, 0.04);
  cairo_rectangle (cr, x, y, CELLS * 5 + 3, 10);
  cairo_fill (cr);
  cairo_set_source_rgb (cr, 0.30, 0.30, 0.33);
  cairo_rectangle (cr, x, y + 9, CELLS * 5 + 3, 1);
  cairo_rectangle (cr, x + CELLS * 5 + 2, y, 1, 10);
  cairo_fill (cr);
  int lit = (CLAMP (T.value, 0, 100) * CELLS + 99) / 100;
  double on = T.kind == MUTED ? 0.42 : 0.87;
  for (int i = 0; i < CELLS; i++) {
    double c = i < lit ? on : 0.14;
    cairo_set_source_rgb (cr, c, c, c);
    cairo_rectangle (cr, x + 2 + i * 5, y + 2, 4, 6);
    cairo_fill (cr);
    if (i < lit) {
      cairo_set_source_rgb (cr, MIN (1, c + 0.1), MIN (1, c + 0.1), MIN (1, c + 0.1));
      cairo_rectangle (cr, x + 2 + i * 5, y + 2, 4, 2);
      cairo_fill (cr);
    }
  }
  cairo_set_antialias (cr, CAIRO_ANTIALIAS_DEFAULT);
}

static gboolean
on_draw (GtkWidget *w, cairo_t *cr, gpointer data)
{
  (void) data;
  cairo_set_operator (cr, CAIRO_OPERATOR_SOURCE);
  cairo_set_source_rgba (cr, 0, 0, 0, 0);
  cairo_paint (cr);
  cairo_set_operator (cr, CAIRO_OPERATOR_OVER);
  if (T.phase == 0)
    return TRUE;
  double h = gtk_widget_get_allocated_height (w);
  /* prim_toast moves to the left; here the same movement is mirrored */
  cairo_translate (cr, gtk_widget_get_allocated_width (w) - RIGHT - BODY_W - T.at.dx, T.at.dy);
  cairo_save (cr);
  cairo_translate (cr, 0, h);       /* the same ghost, grown up from the bottom edge */
  cairo_scale (cr, 1, -1);
  ghost (cr);
  cairo_restore (cr);
  double top = h - BODY_H;
  cairo_save (cr);
  cairo_translate (cr, PRIM_GHOST_FILLET + 12, top + 11);
  glyph (cr);
  cairo_restore (cr);
  meter (cr, PRIM_GHOST_FILLET + 38, top + 14);
  g_autofree gchar *text = T.kind == MUTED ? g_strdup ("off") : g_strdup_printf ("%d", T.value);
  g_autoptr (PangoLayout) l = gtk_widget_create_pango_layout (w, text);
  g_autoptr (PangoFontDescription) f = pango_font_description_from_string ("Noto Sans Semi-Bold 10.5");
  pango_layout_set_font_description (l, f);
  int tw, th;
  pango_layout_get_pixel_size (l, &tw, &th);
  cairo_set_source_rgb (cr, 0.93, 0.93, 0.94);
  cairo_move_to (cr, BODY_W - PRIM_GHOST_FILLET - 12 - tw, top + (BODY_H - th) / 2);
  pango_cairo_show_layout (cr, l);
  return TRUE;
}

static gboolean
on_tick (GtkWidget *w, GdkFrameClock *clock, gpointer data)
{
  (void) data;
  double ms = (gdk_frame_clock_get_frame_time (clock) - T.t0) / 1000.0;
  T.at = T.phase == 1 ? prim_toast_in (ms, BODY_H + PRIM_GHOST_SHADOW) : prim_toast_out (ms, RIGHT + BODY_W + PRIM_GHOST_SHADOW);
  gtk_widget_queue_draw (w);
  if (!T.at.done)
    return G_SOURCE_CONTINUE;
  T.tick = 0;
  if (T.phase == 2) {
    T.phase = 0;
    gtk_widget_hide (w);
  }
  return G_SOURCE_REMOVE;
}

static void
move (gint phase)
{
  T.phase = phase;
  T.t0 = g_get_monotonic_time ();
  if (T.tick == 0)
    T.tick = gtk_widget_add_tick_callback (T.win, on_tick, NULL, NULL);
}

static gboolean
go (gpointer data)
{
  (void) data;
  T.stay = 0;
  move (2);
  return G_SOURCE_REMOVE;
}

static gboolean
leave (gpointer app)
{
  T.idle = 0;
  g_application_quit (app);
  return G_SOURCE_REMOVE;
}

static void
place (void)
{
  GdkDisplay *d = gdk_display_get_default ();
  GdkMonitor *m = gdk_display_get_primary_monitor (d);
  GdkRectangle a;
  gdk_monitor_get_workarea (m ? m : gdk_display_get_monitor (d, 0), &a);
  int w = RIGHT + (int) BODY_W + 16, h = (int) (BODY_H + PRIM_GHOST_SHADOW) + 6;
  gtk_window_resize (GTK_WINDOW (T.win), w, h);
  gtk_window_move (GTK_WINDOW (T.win), a.x + a.width - w, a.y + a.height - h);
}

static void
build (GtkApplication *app)
{
  T.win = gtk_window_new (GTK_WINDOW_POPUP);
  gtk_window_set_application (GTK_WINDOW (T.win), app);
  gtk_window_set_type_hint (GTK_WINDOW (T.win), GDK_WINDOW_TYPE_HINT_NOTIFICATION);
  gtk_widget_set_app_paintable (T.win, TRUE);
  GdkVisual *v = gdk_screen_get_rgba_visual (gtk_widget_get_screen (T.win));
  if (v)
    gtk_widget_set_visual (T.win, v);
  g_signal_connect (T.win, "draw", G_CALLBACK (on_draw), NULL);
  gtk_widget_realize (T.win);
  cairo_region_t *none = cairo_region_create ();   /* clicks go to whatever is underneath */
  gdk_window_input_shape_combine_region (gtk_widget_get_window (T.win), none, 0, 0);
  cairo_region_destroy (none);
}

static int
on_command_line (GApplication *app, GApplicationCommandLine *cl, gpointer data)
{
  (void) data;
  int n;
  g_auto (GStrv) a = g_application_command_line_get_arguments (cl, &n);
  const char *names[] = { "volume", "muted", "light" };
  int kind = -1;
  for (int i = 0; n == 3 && i < 3; i++)
    if (strcmp (a[1], names[i]) == 0)
      kind = i;
  if (kind < 0) {
    g_application_command_line_printerr (cl, "usage: frost-toast volume|muted|light 0-100\n");
    return 2;
  }
  T.kind = (Kind) kind;
  T.value = CLAMP (atoi (a[2]), 0, 999);
  if (T.win == NULL)
    build (GTK_APPLICATION (app));
  place ();
  gtk_widget_show (T.win);
  if (T.phase != 1)
    move (1);
  gtk_widget_queue_draw (T.win);
  g_clear_handle_id (&T.stay, g_source_remove);
  T.stay = g_timeout_add (STAY_MS, go, NULL);
  g_clear_handle_id (&T.idle, g_source_remove);
  T.idle = g_timeout_add_seconds (IDLE_S, leave, app);
  return 0;
}

int
main (int argc, char **argv)
{
  g_set_prgname ("frost-toast");
  g_autoptr (GtkApplication) app = gtk_application_new ("run.fridge.FrostToast", G_APPLICATION_HANDLES_COMMAND_LINE);
  g_signal_connect (app, "command-line", G_CALLBACK (on_command_line), NULL);
  return g_application_run (G_APPLICATION (app), argc, argv);
}
