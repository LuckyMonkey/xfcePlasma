/* frost-pills: the window list of the Xfce panel as coloured pills, in Frown's palette. Every app has its own colour,
 * taken from its icon, so the same app is always the same colour and two open apps never share one while there are
 * colours left. Bright: the window in front. Quieter: the others. An outline: minimised.
 *
 * Click: to the front, or minimise when it is in front. Right click: the window's menu. Wheel: next or previous window.
 * Hold something you drag over a pill: that window comes forward. Real buttons: Tab, Space and screen readers work.
 *
 * Built as an Xfce panel plugin, or with -DFROST_PILLS_WINDOW as a plain window to try it in. */
#define WNCK_I_KNOW_THIS_IS_UNSTABLE
#include <gtk/gtk.h>
#include <libwnck/libwnck.h>
#include <string.h>
#include "prim_pill.h"
#ifndef FROST_PILLS_WINDOW
#include <libxfce4panel/libxfce4panel.h>
#endif

#define BEHIND 0x3a3d3eu   /* the panel: what a quiet pill is mixed toward */

typedef struct {
  GtkWidget  *row;
  WnckScreen *screen;
  GHashTable *pills;     /* WnckWindow* -> GtkWidget* button */
  GHashTable *colours;   /* app -> colour + 1, kept as long as the panel runs */
} Bar;

/* ---- an app's colour ---- */

static double
hue_of (double r, double g, double b, double *sat)
{
  double hi = MAX (r, MAX (g, b)), lo = MIN (r, MIN (g, b)), d = hi - lo, h;
  *sat = hi > 0 ? d / hi * hi : 0;   /* chroma: a dark brown counts less than a bright orange */
  if (d <= 0)
    return 0;
  h = hi == r ? (g - b) / d : hi == g ? 2 + (b - r) / d : 4 + (r - g) / d;
  return h < 0 ? h + 6 : h;
}

static double
hue_of_rgb (guint32 c, double *sat)
{
  return hue_of ((c >> 16 & 255) / 255.0, (c >> 8 & 255) / 255.0, (c & 255) / 255.0, sat);
}

/* The icon's main hue on a wheel of 6, or -1 for a grey icon. */
static double
icon_hue (GdkPixbuf *p)
{
  double bins[24] = { 0 }, all = 0;
  if (p == NULL || gdk_pixbuf_get_bits_per_sample (p) != 8)
    return -1;
  int w = gdk_pixbuf_get_width (p), h = gdk_pixbuf_get_height (p), ch = gdk_pixbuf_get_n_channels (p);
  const guint8 *px = gdk_pixbuf_read_pixels (p);
  for (int y = 0; y < h; y++)
    for (int x = 0; x < w; x++) {
      const guint8 *q = px + y * gdk_pixbuf_get_rowstride (p) + x * ch;
      if (ch == 4 && q[3] < 128)
        continue;
      double s, hue = hue_of (q[0] / 255.0, q[1] / 255.0, q[2] / 255.0, &s);
      all += 1;
      if (s > 0.2)
        bins[(int) (hue * 4) % 24] += s;
    }
  int best = 0;
  double sum = 0;
  for (int i = 0; i < 24; i++) {
    sum += bins[i];
    if (bins[i] > bins[best])
      best = i;
  }
  return all > 0 && sum / all > 0.06 ? (best + 0.5) / 4 : -1;
}

static gboolean
taken (Bar *b, int colour)
{
  GHashTableIter it;
  gpointer v;
  g_hash_table_iter_init (&it, b->colours);
  while (g_hash_table_iter_next (&it, NULL, &v))
    if (GPOINTER_TO_INT (v) == colour + 1)
      return TRUE;
  return FALSE;
}

static int
colour_for (Bar *b, const char *app, GdkPixbuf *icon)
{
  int c = GPOINTER_TO_INT (g_hash_table_lookup (b->colours, app)) - 1;
  if (c >= 0)
    return c;
  double want = icon_hue (icon), best = 1e9;
  guint start = g_str_hash (app) % PRIM_COLOURS;
  int free_best = -1, any_best = 0;
  double any = 1e9;
  for (guint i = 0; i < PRIM_COLOURS; i++) {
    int k = (int) ((start + i) % PRIM_COLOURS);
    double s, hue = hue_of_rgb (prim_colour ((PrimColour) k), &s), d;
    if (want < 0)
      d = k == PRIM_SILVER ? -1.0 : (double) i;                /* a grey icon: silver, then whatever is free */
    else {
      d = ABS (hue - want);
      d = (d > 3 ? 6 - d : d) + (s < 0.1 ? 4 : 0);   /* silver is nobody's hue */
    }
    if (d < any) {
      any = d;
      any_best = k;
    }
    if (d < best && !taken (b, k)) {
      best = d;
      free_best = k;
    }
  }
  c = free_best >= 0 ? free_best : any_best;
  g_hash_table_insert (b->colours, g_strdup (app), GINT_TO_POINTER (c + 1));
  return c;
}

/* ---- looks ---- */

static void
load_css (void)
{
  GString *o = g_string_new (
    "button.frost-pill { min-height: 28px; min-width: 20px; padding: 0 12px 0 9px; margin: 0 2px; border-radius: 15px;"
    " border: 1px solid transparent; background-image: none; box-shadow: none; text-shadow: none; -gtk-icon-shadow: none;"
    " transition: none; outline-offset: -4px; }"
    "button.frost-pill label { font-size: 14px; font-weight: 600; }"
    "button.frost-pill.calls { border: 2px solid #ffffff; }"
    "button.frost-pill:focus { border-color: #ffffff; }");
  for (int i = 0; i < PRIM_COLOURS; i++) {
    guint32 full = prim_colour ((PrimColour) i);
    guint32 rest = prim_pill_rest (full, BEHIND, PRIM_PILL_INK, 4.6), over = prim_mix (full, 0xffffff, 0.35);
    g_string_append_printf (o,
      "button.frost-pill.c%d { background-color: #%06x; color: #%06x; }"
      "button.frost-pill.c%d.front { background-color: #%06x; border-color: #%06x; }"
      "button.frost-pill.c%d.away { background-color: transparent; border-color: #%06x; color: #%06x; }"
      "button.frost-pill.c%d:hover { background-color: #%06x; color: #%06x; }",
      i, rest, PRIM_PILL_INK, i, full, over, i, rest, full, i, over, PRIM_PILL_INK);
  }
  g_autoptr (GtkCssProvider) p = gtk_css_provider_new ();
  gtk_css_provider_load_from_data (p, o->str, -1, NULL);
  gtk_style_context_add_provider_for_screen (gdk_screen_get_default (), GTK_STYLE_PROVIDER (p),
                                             GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
  g_string_free (o, TRUE);
}

static void
set_class (GtkWidget *w, const char *name, gboolean on)
{
  GtkStyleContext *c = gtk_widget_get_style_context (w);
  if (on)
    gtk_style_context_add_class (c, name);
  else
    gtk_style_context_remove_class (c, name);
}

/* ---- one pill ---- */

static const char *
app_of (WnckWindow *w)
{
  const char *g = wnck_window_get_class_group_name (w);
  return g && *g ? g : wnck_window_get_name (w);
}

/* A panel gives a plugin only what it asks for, so every pill asks: as wide as its title, up to an equal share.
 * When a share is too small for a few letters, the pills are icons only (the title is still the tooltip). */
static void
share_room (Bar *b)
{
  g_autoptr (GList) all = gtk_container_get_children (GTK_CONTAINER (b->row));
  int n = 0;
  for (GList *l = all; l; l = l->next)
    n += gtk_widget_get_visible (l->data);
  if (n == 0)
    return;
  GdkMonitor *m = gdk_display_get_primary_monitor (gdk_display_get_default ());
  GdkRectangle g;
  gdk_monitor_get_geometry (m ? m : gdk_display_get_monitor (gdk_display_get_default (), 0), &g);
  int cap = MIN ((g.width * 66 / 100 / n - 56) / 8, 20);   /* 56: icon and padding, 8: a letter */
  for (GList *l = all; l; l = l->next) {
    GtkLabel *label = g_object_get_data (l->data, "label");
    int want = MIN ((int) g_utf8_strlen (gtk_label_get_text (label), -1) + 1, cap);
    gtk_widget_set_visible (GTK_WIDGET (label), cap >= 4);
    if (cap < 4)
      continue;
    if (gtk_label_get_width_chars (label) != want) {
      gtk_label_set_width_chars (label, want);
      gtk_label_set_max_width_chars (label, want);
    }
  }
}

static gboolean
wanted (Bar *b, WnckWindow *w)
{
  WnckWorkspace *ws = wnck_screen_get_active_workspace (b->screen);
  return !wnck_window_is_skip_tasklist (w) && (ws == NULL || wnck_window_is_on_workspace (w, ws));
}

static void
refresh (Bar *b, WnckWindow *w)
{
  GtkWidget *pill = g_hash_table_lookup (b->pills, w);
  if (pill == NULL)
    return;
  const char *title = wnck_window_get_name (w);
  GtkLabel *label = g_object_get_data (G_OBJECT (pill), "label");
  if (g_strcmp0 (gtk_label_get_text (label), title) != 0) {
    gtk_label_set_text (label, title);
    gtk_widget_set_tooltip_text (pill, title);
    atk_object_set_name (gtk_widget_get_accessible (pill), title);
  }
  set_class (pill, "front", wnck_window_is_active (w));
  set_class (pill, "away", wnck_window_is_minimized (w));
  set_class (pill, "calls", wnck_window_or_transient_needs_attention (w) && !wnck_window_is_active (w));
  gtk_widget_set_visible (pill, wanted (b, w));
  share_room (b);
}

static void
refresh_all (Bar *b)
{
  for (GList *l = wnck_screen_get_windows (b->screen); l; l = l->next)
    refresh (b, l->data);
}

static void
front (WnckWindow *w, guint32 time)
{
  WnckWorkspace *ws = wnck_window_get_workspace (w);
  if (ws != NULL && ws != wnck_screen_get_active_workspace (wnck_window_get_screen (w)))
    wnck_workspace_activate (ws, time);
  wnck_window_activate_transient (w, time);
}

static void
on_clicked (GtkButton *pill, WnckWindow *w)
{
  (void) pill;
  guint32 time = gtk_get_current_event_time ();
  if (wnck_window_is_active (w) || wnck_window_transient_is_most_recently_activated (w))
    wnck_window_minimize (w);
  else
    front (w, time);
}

static gboolean
on_press (GtkWidget *pill, GdkEventButton *e, WnckWindow *w)
{
  if (e->button != 3 || e->type != GDK_BUTTON_PRESS || (e->state & GDK_CONTROL_MASK))
    return FALSE;                                     /* Ctrl + right click stays the panel's own menu */
  GtkWidget *menu = wnck_action_menu_new (w);
  gtk_menu_attach_to_widget (GTK_MENU (menu), pill, NULL);
  g_signal_connect (menu, "selection-done", G_CALLBACK (gtk_widget_destroy), NULL);
  gtk_menu_popup_at_widget (GTK_MENU (menu), pill, GDK_GRAVITY_NORTH_WEST, GDK_GRAVITY_SOUTH_WEST, (GdkEvent *) e);
  return TRUE;
}

static gboolean
on_scroll (GtkWidget *row, GdkEventScroll *e, Bar *b)
{
  (void) row;
  int step = e->direction == GDK_SCROLL_UP ? -1 : e->direction == GDK_SCROLL_DOWN ? 1 : 0;
  g_autoptr (GList) all = gtk_container_get_children (GTK_CONTAINER (b->row));
  g_autoptr (GPtrArray) shown = g_ptr_array_new ();
  int at = -1;
  for (GList *l = all; l; l = l->next) {
    WnckWindow *w = g_object_get_data (l->data, "window");
    if (!gtk_widget_get_visible (l->data) || wnck_window_is_minimized (w))
      continue;
    if (wnck_window_is_active (w))
      at = (int) shown->len;
    g_ptr_array_add (shown, w);
  }
  if (step == 0 || shown->len == 0 || at + step < 0 || at + step >= (int) shown->len)
    return TRUE;
  front (g_ptr_array_index (shown, at + step), e->time);
  return TRUE;
}

static gboolean
drag_wait (gpointer pill)
{
  g_object_set_data (G_OBJECT (pill), "wait", NULL);
  front (g_object_get_data (G_OBJECT (pill), "window"), GDK_CURRENT_TIME);
  return G_SOURCE_REMOVE;
}

static void
drag_off (GtkWidget *pill)
{
  guint id = GPOINTER_TO_UINT (g_object_steal_data (G_OBJECT (pill), "wait"));
  if (id)
    g_source_remove (id);
}

static void
on_drag_leave (GtkWidget *pill, GdkDragContext *c, guint time, gpointer data)
{
  (void) c; (void) time; (void) data;
  drag_off (pill);
}

static gboolean
on_drag_motion (GtkWidget *pill, GdkDragContext *c, gint x, gint y, guint time, gpointer data)
{
  (void) x; (void) y; (void) data;
  if (g_object_get_data (G_OBJECT (pill), "wait") == NULL)
    g_object_set_data (G_OBJECT (pill), "wait", GUINT_TO_POINTER (g_timeout_add (500, drag_wait, pill)));
  gdk_drag_status (c, 0, time);
  return TRUE;
}

static void
set_icon (WnckWindow *w, GtkWidget *image)
{
  GdkPixbuf *p = wnck_window_get_icon (w);
  if (p == NULL)
    return;
  int scale = gtk_widget_get_scale_factor (image);
  g_autoptr (GdkPixbuf) small = gdk_pixbuf_scale_simple (p, 18 * scale, 18 * scale, GDK_INTERP_BILINEAR);
  cairo_surface_t *s = gdk_cairo_surface_create_from_pixbuf (small, scale, NULL);
  gtk_image_set_from_surface (GTK_IMAGE (image), s);
  cairo_surface_destroy (s);
}

static void
on_icon (WnckWindow *w, GtkWidget *image)
{
  set_icon (w, image);
}

static void
on_window (WnckWindow *w, Bar *b)
{
  refresh (b, w);
}

static void
on_state (WnckWindow *w, WnckWindowState changed, WnckWindowState now, Bar *b)
{
  (void) changed; (void) now;
  refresh (b, w);
}

static void
add (Bar *b, WnckWindow *w)
{
  if (g_hash_table_contains (b->pills, w))
    return;
  GtkWidget *pill = gtk_button_new (), *in = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 6);
  GtkWidget *image = gtk_image_new (), *label = gtk_label_new (NULL);
  const char *app = app_of (w);
  g_autofree char *colour = g_strdup_printf ("c%d", colour_for (b, app, wnck_window_get_icon (w)));
  set_icon (w, image);
  gtk_label_set_ellipsize (GTK_LABEL (label), PANGO_ELLIPSIZE_END);
  gtk_label_set_xalign (GTK_LABEL (label), 0);
  gtk_box_pack_start (GTK_BOX (in), image, FALSE, FALSE, 0);
  gtk_box_pack_start (GTK_BOX (in), label, TRUE, TRUE, 0);
  gtk_container_add (GTK_CONTAINER (pill), in);
  gtk_widget_set_valign (pill, GTK_ALIGN_CENTER);
  gtk_button_set_relief (GTK_BUTTON (pill), GTK_RELIEF_NONE);
  gtk_widget_set_focus_on_click (pill, FALSE);
  set_class (pill, "frost-pill", TRUE);
  set_class (pill, colour, TRUE);
  g_object_set_data (G_OBJECT (pill), "label", label);
  g_object_set_data (G_OBJECT (pill), "window", w);
  g_object_set_data_full (G_OBJECT (pill), "app", g_strdup (app), g_free);
  g_signal_connect_object (pill, "clicked", G_CALLBACK (on_clicked), w, 0);
  g_signal_connect_object (pill, "button-press-event", G_CALLBACK (on_press), w, 0);
  gtk_widget_add_events (pill, GDK_SCROLL_MASK);
  g_signal_connect (pill, "scroll-event", G_CALLBACK (on_scroll), b);
  gtk_drag_dest_set (pill, 0, NULL, 0, 0);
  g_signal_connect (pill, "drag-motion", G_CALLBACK (on_drag_motion), NULL);
  g_signal_connect (pill, "drag-leave", G_CALLBACK (on_drag_leave), NULL);
  g_signal_connect (pill, "destroy", G_CALLBACK (drag_off), NULL);
  g_signal_connect_object (w, "icon-changed", G_CALLBACK (on_icon), image, 0);
  g_signal_connect (w, "name-changed", G_CALLBACK (on_window), b);
  g_signal_connect (w, "workspace-changed", G_CALLBACK (on_window), b);
  g_signal_connect (w, "state-changed", G_CALLBACK (on_state), b);

  /* After the last window of the same app, else at the end. */
  g_autoptr (GList) all = gtk_container_get_children (GTK_CONTAINER (b->row));
  int at = 0, to = -1;
  for (GList *l = all; l; l = l->next, at++)
    if (g_strcmp0 (g_object_get_data (l->data, "app"), app) == 0)
      to = at + 1;
  gtk_box_pack_start (GTK_BOX (b->row), pill, FALSE, TRUE, 0);
  gtk_box_reorder_child (GTK_BOX (b->row), pill, to);
  gtk_widget_show_all (in);
  g_hash_table_insert (b->pills, w, pill);
  refresh (b, w);
}

static void
on_opened (WnckScreen *s, WnckWindow *w, Bar *b)
{
  (void) s;
  add (b, w);
}

static void
on_closed (WnckScreen *s, WnckWindow *w, Bar *b)
{
  (void) s;
  GtkWidget *pill = g_hash_table_lookup (b->pills, w);
  g_signal_handlers_disconnect_by_data (w, b);
  g_hash_table_remove (b->pills, w);
  if (pill)
    gtk_widget_destroy (pill);
  share_room (b);
}

static void
on_active (WnckScreen *s, WnckWindow *before, Bar *b)
{
  (void) s;
  if (before)
    refresh (b, before);
  WnckWindow *now = wnck_screen_get_active_window (b->screen);
  if (now)
    refresh (b, now);
}

static void
on_workspace (WnckScreen *s, WnckWorkspace *before, Bar *b)
{
  (void) s; (void) before;
  refresh_all (b);
}

static void
bar_free (GtkWidget *row, Bar *b)
{
  (void) row;
  g_signal_handlers_disconnect_by_data (b->screen, b);
  for (GList *l = wnck_screen_get_windows (b->screen); l; l = l->next)
    g_signal_handlers_disconnect_by_data (l->data, b);
  g_hash_table_unref (b->pills);
  g_hash_table_unref (b->colours);
  g_free (b);
}

static GtkWidget *
bar_new (void)
{
  Bar *b = g_new0 (Bar, 1);
  wnck_set_client_type (WNCK_CLIENT_TYPE_PAGER);
  load_css ();
  b->pills = g_hash_table_new (NULL, NULL);
  b->colours = g_hash_table_new_full (g_str_hash, g_str_equal, g_free, NULL);
  b->row = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  gtk_widget_add_events (b->row, GDK_SCROLL_MASK);
  b->screen = wnck_screen_get_default ();
  wnck_screen_force_update (b->screen);
  for (GList *l = wnck_screen_get_windows (b->screen); l; l = l->next)
    add (b, l->data);
  g_signal_connect (b->screen, "window-opened", G_CALLBACK (on_opened), b);
  g_signal_connect (b->screen, "window-closed", G_CALLBACK (on_closed), b);
  g_signal_connect (b->screen, "active-window-changed", G_CALLBACK (on_active), b);
  g_signal_connect (b->screen, "active-workspace-changed", G_CALLBACK (on_workspace), b);
  g_signal_connect (b->row, "scroll-event", G_CALLBACK (on_scroll), b);
  g_signal_connect (b->row, "destroy", G_CALLBACK (bar_free), b);
  gtk_widget_show (b->row);
  return b->row;
}

#ifdef FROST_PILLS_WINDOW
int
main (int argc, char **argv)
{
  gtk_init (&argc, &argv);
  GtkWidget *w = gtk_window_new (GTK_WINDOW_TOPLEVEL);
  gtk_window_set_type_hint (GTK_WINDOW (w), GDK_WINDOW_TYPE_HINT_DOCK);
  gtk_window_set_default_size (GTK_WINDOW (w), argc > 1 ? atoi (argv[1]) : 900, 44);
  gtk_container_add (GTK_CONTAINER (w), bar_new ());
  gtk_widget_show (w);
  gtk_window_move (GTK_WINDOW (w), 70, 700);
  gtk_main ();
  return 0;
}
#else
static gboolean
on_size (XfcePanelPlugin *plugin, gint size, gpointer data)
{
  (void) data;
  gtk_widget_set_size_request (GTK_WIDGET (plugin), -1, size);
  return TRUE;
}

static void
construct (XfcePanelPlugin *plugin)
{
  gtk_container_add (GTK_CONTAINER (plugin), bar_new ());
  xfce_panel_plugin_set_shrink (plugin, TRUE);
  xfce_panel_plugin_set_small (plugin, FALSE);
  g_signal_connect (plugin, "size-changed", G_CALLBACK (on_size), NULL);
}

XFCE_PANEL_PLUGIN_REGISTER (construct)
#endif
