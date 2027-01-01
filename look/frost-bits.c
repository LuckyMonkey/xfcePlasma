/* frost-bits: Bluetooth, walk mode and the battery in the Xfce panel, drawn in one style.
 *
 * Bluetooth  click: on or off. Turning it on looks for your own paired devices and connects to the first that answers,
 *            never to a strange one. Right click: the manager, for pairing something new.
 *            Headphones that change the volume with their own buttons press no key here, so their change is shown from here.
 * Walk       either click: a small menu. Walk mode on or off (a systemd user unit), the Wi-Fi you are on as a QR code
 *            for your phone, and find Wi-Fi now. Never a switch by itself:
 *            it keeps the laptop awake, so a stray click must not start it.
 * Battery    filled as far as it is charged, with the number inside. A bolt beside it: on the cable. Click: power settings.
 *
 * Nothing here polls: BlueZ, systemd and UPower say when something changes. Settings, all optional, in
 * ~/.config/frost-bits.ini:   [walk] unit=... find=... qr=...   (without a unit there is no walking figure; qr is look/wifi-qr --cells)
 *                              [sound] toast=...              (run as: toast volume 42)
 * Built as an Xfce panel plugin, or with -DFROST_BITS_WINDOW as a plain window to try it in. */
#include <gtk/gtk.h>
#include <math.h>
#include <string.h>
#include "prim_look.h"
#ifndef FROST_BITS_WINDOW
#include <libxfce4panel/libxfce4panel.h>
#endif

#define ICON 22
#define CELL_W 31              /* the battery with its number, and the bolt beside it */
#define CELL_H 16
#define BOLT_W 11
#define CELL 5                 /* one square of the QR code */
#define SEEK_S 25              /* how long it looks for your devices after a click */

enum { BLUE, WALK, BATTERY, BITS };
typedef struct {
  GtkWidget *box, *button[BITS], *icon[BITS];
  GDBusObjectManager *bluez;
  GDBusConnection *user;
  GDBusProxy *power;
  GCancellable *stop;
  char *unit, *unit_path, *find, *qr, *toast;
  GQueue *to_try;              /* paired devices not asked yet, after a click */
  guint seek_timer;
  GDBusProxy *trying;          /* the device being asked right now */
  gboolean powered, connected, seeking, leaving, walking, charging, asking;
  int loud;                    /* the headphones' volume as last seen, in percent; -1: none yet */      /* leaving: told to go off, not off yet */
  double level;
} Bits;

/* ---- drawing: a 24 x 24 grid, 2 px round strokes ---- */

static void
blue_path (cairo_t *c)
{
  cairo_move_to (c, 6.5, 7.5); cairo_line_to (c, 17, 16.5); cairo_line_to (c, 12, 21); cairo_line_to (c, 12, 3);
  cairo_line_to (c, 17, 7.5); cairo_line_to (c, 6.5, 16.5);
}

static void
walker_path (cairo_t *c)           /* the figure on a crossing light: mid step, leaning a little */
{
  cairo_move_to (c, 12.6, 8.2); cairo_line_to (c, 11.4, 13.8);                                          /* body */
  cairo_move_to (c, 11.4, 13.8); cairo_line_to (c, 14.2, 16.8); cairo_line_to (c, 15.4, 21.4);          /* front leg */
  cairo_move_to (c, 11.4, 13.8); cairo_line_to (c, 10.2, 17.6); cairo_line_to (c, 7.2, 21.2);           /* back leg */
  cairo_move_to (c, 12.4, 8.6); cairo_line_to (c, 8.8, 10.2); cairo_line_to (c, 7.8, 13.2);             /* back arm */
  cairo_move_to (c, 12.6, 8.6); cairo_line_to (c, 14.6, 11.4); cairo_line_to (c, 17.4, 12.4);           /* front arm */
}

static void
ink (cairo_t *c, int name)
{
  uint32_t rgb = prim_look_colour (name);
  cairo_set_source_rgb (c, (rgb >> 16) / 255.0, (rgb >> 8 & 255) / 255.0, (rgb & 255) / 255.0);
}

static void
round_box (cairo_t *c, double x, double y, double w, double h, double r)
{
  cairo_new_sub_path (c);
  cairo_arc (c, x + w - r, y + r, r, -G_PI / 2, 0);
  cairo_arc (c, x + w - r, y + h - r, r, 0, G_PI / 2);
  cairo_arc (c, x + r, y + h - r, r, G_PI / 2, G_PI);
  cairo_arc (c, x + r, y + r, r, G_PI, 1.5 * G_PI);
  cairo_close_path (c);
}

/* The number is light on the empty part and dark on the filled part, so it reads at every level. */
static gboolean
draw_battery (GtkWidget *w, cairo_t *c, gpointer data)
{
  Bits *b = data;
  double h = gtk_widget_get_allocated_height (w), y = floor ((h - CELL_H) / 2), body = CELL_W - 3, full = body * CLAMP (b->level, 0, 100) / 100;
  int fill = !b->charging && b->level <= 15 ? LOOK_DANGER_HOT : LOOK_TEXT;
  g_autofree char *n = g_strdup_printf ("%.0f", b->level);
  g_autoptr (PangoLayout) l = gtk_widget_create_pango_layout (w, n);
  g_autoptr (PangoFontDescription) f = pango_font_description_from_string ("Sans Bold");
  PangoRectangle in;
  pango_font_description_set_absolute_size (f, (strlen (n) > 2 ? 11 : 12) * PANGO_SCALE);
  pango_layout_set_font_description (l, f);
  pango_layout_get_pixel_extents (l, &in, NULL);
  double tx = round ((body - in.width) / 2) - in.x, ty = y + round ((CELL_H - in.height) / 2.0) - in.y;

  round_box (c, body + 1, y + 5, 2, CELL_H - 10, 1);                         /* the knob */
  ink (c, LOOK_FAINT);
  cairo_fill (c);
  round_box (c, 0, y, body, CELL_H, 4.5);
  cairo_clip (c);
  uint32_t t = prim_look_colour (LOOK_TEXT);
  cairo_set_source_rgba (c, (t >> 16) / 255.0, (t >> 8 & 255) / 255.0, (t & 255) / 255.0, 0.24);
  cairo_paint (c);
  for (int lit = 0; lit < 2; lit++) {
    cairo_save (c);
    cairo_rectangle (c, lit ? 0 : full, y, lit ? full : body - full, CELL_H);
    cairo_clip (c);
    if (lit) {
      ink (c, fill);
      cairo_paint (c);
      cairo_set_source_rgb (c, 0.07, 0.07, 0.09);
    } else
      ink (c, LOOK_TEXT);
    cairo_move_to (c, tx, ty);
    pango_cairo_show_layout (c, l);
    cairo_restore (c);
  }
  cairo_reset_clip (c);
  if (b->charging) {                                                         /* the bolt: on the cable */
    cairo_translate (c, CELL_W + 2, y + 1);
    cairo_move_to (c, 5.6, 0); cairo_line_to (c, 0.6, 8); cairo_line_to (c, 4.2, 8); cairo_line_to (c, 3.0, 14);
    cairo_line_to (c, 8.4, 5.6); cairo_line_to (c, 4.8, 5.6); cairo_close_path (c);
    ink (c, LOOK_TEXT);
    cairo_fill (c);
  }
  return FALSE;
}

static gboolean
draw (GtkWidget *w, cairo_t *c, gpointer data)
{
  Bits *b = data;
  int which = w == b->icon[BLUE] ? BLUE : WALK;
  gboolean on = which == BLUE ? b->powered : b->walking;
  double s = MIN (gtk_widget_get_allocated_width (w), gtk_widget_get_allocated_height (w)) / 24.0;
  cairo_scale (c, s, s);
  ink (c, on ? LOOK_TEXT : LOOK_FAINT);
  cairo_set_line_width (c, 2);
  cairo_set_line_cap (c, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_join (c, CAIRO_LINE_JOIN_ROUND);
  if (which == BLUE) {
    blue_path (c);
    cairo_stroke (c);
    if (b->connected || b->seeking)      /* dots at the sides: joined. One dot: still looking */
      for (int k = 0; k < (b->connected ? 2 : 1); k++) { cairo_arc (c, k ? 3.2 : 20.8, 12, 1.5, 0, 2 * G_PI); cairo_fill (c); }
  } else if (which == WALK) {
    cairo_arc (c, 13.4, 4.2, 2.1, 0, 2 * G_PI);
    cairo_fill (c);
    walker_path (c);
    cairo_stroke (c);
  }
  return FALSE;
}

static void
say (GtkWidget *w, const char *text)
{
  gtk_widget_set_tooltip_text (w, text);
  atk_object_set_name (gtk_widget_get_accessible (w), text);
}

static void
show (Bits *b)
{
  g_autofree char *t = g_strdup_printf ("Battery %.0f%%%s", b->level, b->charging ? ", plugged in" : "");
  gtk_widget_set_size_request (b->icon[BATTERY], CELL_W + (b->charging ? BOLT_W : 0), ICON);
  say (b->button[BATTERY], t);
  say (b->button[BLUE], !b->powered ? "Bluetooth is off. Click to turn it on and connect"
       : b->connected ? "Bluetooth is on and connected. Click to turn it off"
       : b->seeking ? "Bluetooth is on, looking for your devices" : "Bluetooth is on. Click to turn it off");
  say (b->button[WALK], b->walking ? "Walk mode is on. Click for the menu" : "Walk mode is off. Click for the menu");
  for (int k = 0; k < BITS; k++) {          /* on: a lit pill around it, so a paler drawing is not the only sign */
    GtkStyleContext *c = gtk_widget_get_style_context (b->button[k]);
    if (k == BLUE ? b->powered : k == WALK && b->walking)
      gtk_style_context_add_class (c, "on");
    else
      gtk_style_context_remove_class (c, "on");
    gtk_widget_queue_draw (b->icon[k]);
  }
}

static void
run (const char *command)
{
  g_autoptr (GError) e = NULL;
  if (command && *command && !g_spawn_command_line_async (command, &e))
    g_warning ("frost-bits: %s", e->message);
}

/* ---- Bluetooth ---- */

static gboolean
yes (GDBusProxy *p, const char *name)
{
  g_autoptr (GVariant) v = p ? g_dbus_proxy_get_cached_property (p, name) : NULL;
  return v && g_variant_is_of_type (v, G_VARIANT_TYPE_BOOLEAN) && g_variant_get_boolean (v);
}

static GDBusProxy *
adapter (Bits *b)
{
  GDBusProxy *found = NULL;
  GList *all = b->bluez ? g_dbus_object_manager_get_objects (b->bluez) : NULL;
  for (GList *l = all; l && !found; l = l->next)
    found = (GDBusProxy *) g_dbus_object_get_interface (l->data, "org.bluez.Adapter1");
  g_list_free_full (all, g_object_unref);
  return found;
}

static void
blue_look (Bits *b)
{
  g_autoptr (GDBusProxy) a = adapter (b);
  GList *all = b->bluez ? g_dbus_object_manager_get_objects (b->bluez) : NULL;
  if (!yes (a, "Powered"))
    b->leaving = FALSE;
  b->powered = yes (a, "Powered") && !b->leaving;
  b->connected = FALSE;
  for (GList *l = all; l; l = l->next) {
    g_autoptr (GDBusInterface) d = g_dbus_object_get_interface (l->data, "org.bluez.Device1");
    b->connected |= d && yes (G_DBUS_PROXY (d), "Connected");
  }
  g_list_free_full (all, g_object_unref);
  gtk_widget_set_visible (b->button[BLUE], a != NULL);
  show (b);
}

static void
seek_end (Bits *b)
{
  g_autoptr (GDBusProxy) a = adapter (b);
  if (!b->seeking)
    return;
  b->seeking = FALSE;
  g_clear_object (&b->trying);
  if (b->seek_timer)
    g_source_remove (b->seek_timer);
  b->seek_timer = 0;
  g_queue_clear_full (b->to_try, g_object_unref);
  if (a)
    g_dbus_proxy_call (a, "StopDiscovery", NULL, 0, 5000, NULL, NULL, NULL);
  blue_look (b);
}

static gboolean
seek_timeout (gpointer data)
{
  ((Bits *) data)->seek_timer = 0;
  seek_end (data);
  return G_SOURCE_REMOVE;
}

static void try_next (Bits *b);

static void
on_connect (GObject *o, GAsyncResult *r, gpointer data)
{
  g_autoptr (GError) e = NULL;
  g_autoptr (GVariant) v = g_dbus_proxy_call_finish (G_DBUS_PROXY (o), r, &e);
  if (g_error_matches (e, G_IO_ERROR, G_IO_ERROR_CANCELLED))
    return;
  if (v)
    seek_end (data);
  else
    try_next (data);
}

static void
try_next (Bits *b)
{
  g_autoptr (GDBusProxy) d = b->seeking ? g_queue_pop_head (b->to_try) : NULL;
  g_set_object (&b->trying, d);
  if (d)
    g_dbus_proxy_call (d, "Connect", NULL, 0, 12000, b->stop, on_connect, b);
}

static void
on_powered (GObject *o, GAsyncResult *r, gpointer data)
{
  g_autoptr (GError) e = NULL;
  g_autoptr (GVariant) v = g_dbus_proxy_call_finish (G_DBUS_PROXY (o), r, &e);
  Bits *b = data;
  if (g_error_matches (e, G_IO_ERROR, G_IO_ERROR_CANCELLED))
    return;
  if (!v) {
    g_warning ("frost-bits: %s", e->message);
    b->leaving = FALSE;
    seek_end (b);
    blue_look (b);
    return;
  }
  if (!b->seeking)
    return;
  GList *all = g_dbus_object_manager_get_objects (b->bluez);
  for (GList *l = all; l; l = l->next) {
    GDBusInterface *d = g_dbus_object_get_interface (l->data, "org.bluez.Device1");
    if (d && yes (G_DBUS_PROXY (d), "Paired") && !yes (G_DBUS_PROXY (d), "Blocked"))
      g_queue_push_tail (b->to_try, d);
    else
      g_clear_object (&d);
  }
  g_list_free_full (all, g_object_unref);
  g_dbus_proxy_call (G_DBUS_PROXY (o), "StartDiscovery", NULL, 0, 5000, NULL, NULL, NULL);
  try_next (b);
}

static void
on_blue (GtkButton *w, gpointer data)
{
  Bits *b = data;
  g_autoptr (GDBusProxy) a = adapter (b);
  gboolean on = !b->powered;
  (void) w;
  if (!a)
    return;
  if (!on && b->trying)                  /* or BlueZ waits for it to answer before it goes off */
    g_dbus_proxy_call (b->trying, "Disconnect", NULL, 0, 4000, NULL, NULL, NULL);
  b->leaving = !on;
  seek_end (b);
  blue_look (b);
  if (on) {
    b->seeking = TRUE;
    b->seek_timer = g_timeout_add_seconds (SEEK_S, seek_timeout, b);
  }
  g_dbus_proxy_call (a, "org.freedesktop.DBus.Properties.Set",
                     g_variant_new ("(ssv)", "org.bluez.Adapter1", "Powered", g_variant_new_boolean (on)), 0, 8000, b->stop, on_powered, b);
}

/* Headphones and computer share one volume. Theirs arrives as a changed property of the sound link, in 127 steps. */
static void
on_bluez_changed (GDBusObjectManagerClient *m, GDBusObjectProxy *o, GDBusProxy *p, GVariant *changed, const char *const *gone, gpointer data)
{
  Bits *b = data;
  guint16 v;
  (void) m; (void) o; (void) gone;
  if (!g_str_equal (g_dbus_proxy_get_interface_name (p), "org.bluez.MediaTransport1") || !g_variant_lookup (changed, "Volume", "q", &v)) {
    blue_look (b);
    return;
  }
  int now = (MIN (v, 127) * 100 + 63) / 127;
  if (now != b->loud && b->toast) {
    g_autofree char *c = g_strdup_printf ("%s volume %d", b->toast, now);
    run (c);
  }
  b->loud = now;
}

static void
on_bluez (GObject *o, GAsyncResult *r, gpointer data)
{
  g_autoptr (GError) e = NULL;
  GDBusObjectManager *m = g_dbus_object_manager_client_new_for_bus_finish (r, &e);
  Bits *b = data;
  (void) o;
  if (!m) {
    if (!g_error_matches (e, G_IO_ERROR, G_IO_ERROR_CANCELLED))
      g_warning ("frost-bits: %s", e->message);
    return;
  }
  b->bluez = m;
  g_signal_connect (m, "interface-proxy-properties-changed", G_CALLBACK (on_bluez_changed), b);
  g_signal_connect_swapped (m, "object-added", G_CALLBACK (blue_look), b);
  g_signal_connect_swapped (m, "object-removed", G_CALLBACK (blue_look), b);
  blue_look (b);
}

/* ---- walk mode: one systemd user unit ---- */

#define SYSTEMD "org.freedesktop.systemd1"

static void
on_state (GObject *o, GAsyncResult *r, gpointer data)
{
  g_autoptr (GVariant) v = g_dbus_connection_call_finish (G_DBUS_CONNECTION (o), r, NULL), s = NULL;
  Bits *b = data;
  if (!v)
    return;
  g_variant_get (v, "(v)", &s);
  b->walking = g_str_has_prefix (g_variant_get_string (s, NULL), "activ");     /* active, activating */
  show (b);
}

static void
walk_look (Bits *b)
{
  g_dbus_connection_call (b->user, SYSTEMD, b->unit_path, "org.freedesktop.DBus.Properties", "Get",
                          g_variant_new ("(ss)", SYSTEMD ".Unit", "ActiveState"), G_VARIANT_TYPE ("(v)"), 0, 4000, b->stop, on_state, b);
}

static void
on_unit_changed (GDBusConnection *c, const char *s, const char *p, const char *i, const char *n, GVariant *v, gpointer data)
{
  (void) c; (void) s; (void) p; (void) i; (void) n; (void) v;
  walk_look (data);
}

static void
on_unit (GObject *o, GAsyncResult *r, gpointer data)
{
  g_autoptr (GError) e = NULL;
  g_autoptr (GVariant) v = g_dbus_connection_call_finish (G_DBUS_CONNECTION (o), r, &e);
  Bits *b = data;
  if (!v)
    return;                                   /* no such unit: no walking figure */
  g_variant_get (v, "(o)", &b->unit_path);
  g_dbus_connection_signal_subscribe (b->user, SYSTEMD, "org.freedesktop.DBus.Properties", "PropertiesChanged", b->unit_path, NULL, 0, on_unit_changed, b, NULL);
  gtk_widget_show (b->button[WALK]);
  walk_look (b);
}

static void
on_user_bus (GObject *o, GAsyncResult *r, gpointer data)
{
  GDBusConnection *c = g_bus_get_finish (r, NULL);
  Bits *b = data;
  (void) o;
  if (!c)
    return;
  b->user = c;
  g_dbus_connection_call (c, SYSTEMD, "/org/freedesktop/systemd1", SYSTEMD ".Manager", "Subscribe", NULL, NULL, 0, 4000, NULL, NULL, NULL);
  g_dbus_connection_call (c, SYSTEMD, "/org/freedesktop/systemd1", SYSTEMD ".Manager", "LoadUnit", g_variant_new ("(s)", b->unit),
                          G_VARIANT_TYPE ("(o)"), 0, 4000, b->stop, on_unit, b);
}

static void
on_walk_switch (GtkMenuItem *w, gpointer data)
{
  Bits *b = data;
  (void) w;
  if (b->user)
    g_dbus_connection_call (b->user, SYSTEMD, "/org/freedesktop/systemd1", SYSTEMD ".Manager", b->walking ? "StopUnit" : "StartUnit",
                            g_variant_new ("(ss)", b->unit, "replace"), NULL, 0, 8000, NULL, NULL, NULL);
}

static void
on_find (GtkMenuItem *w, gpointer data)
{
  (void) w;
  run (((Bits *) data)->find);
}

static GtkWidget *
item (GtkWidget *menu, const char *text, GCallback chosen, Bits *b)
{
  GtkWidget *i = text ? gtk_menu_item_new_with_label (text) : gtk_separator_menu_item_new ();
  if (chosen)
    g_signal_connect (i, "activate", chosen, b);
  else
    gtk_widget_set_sensitive (i, FALSE);
  gtk_menu_shell_append (GTK_MENU_SHELL (menu), i);
  return i;
}

typedef struct {
  Bits *b;
  GCancellable *stop;
  GtkWidget *menu, *sign, *code;
  GdkEvent *click;
  guint late;                  /* the menu opens without a code when this runs out */
  char **rows;                 /* ## is dark, two characters a square */
  int n;
} Ask;

static gboolean
draw_code (GtkWidget *w, cairo_t *c, gpointer data)
{
  Ask *a = data;
  double left = floor ((gtk_widget_get_allocated_width (w) - a->n * CELL) / 2.0);
  cairo_set_antialias (c, CAIRO_ANTIALIAS_NONE);
  cairo_set_source_rgb (c, 1, 1, 1);                       /* black on white with its white edge, whatever the theme: cameras want that */
  cairo_rectangle (c, left, 0, a->n * CELL, a->n * CELL);
  cairo_fill (c);
  cairo_set_source_rgb (c, 0, 0, 0);
  for (int y = 0; y < a->n; y++)
    for (int x = 0; x < a->n; x++)
      if (a->rows[y][2 * x] == '#')
        cairo_rectangle (c, left + x * CELL, y * CELL, CELL, CELL);
  cairo_fill (c);
  return TRUE;
}

static void
ask_free (gpointer data, GClosure *closure)
{
  Ask *a = data;
  (void) closure;
  if (a->late)
    g_source_remove (a->late);
  g_cancellable_cancel (a->stop);
  g_object_unref (a->stop);
  if (a->click)
    gdk_event_free (a->click);
  g_strfreev (a->rows);
  g_free (a);
}

static void
pop (GtkWidget *menu, GtkWidget *over, const GdkEvent *click)
{
  gtk_widget_show_all (menu);
  gtk_menu_popup_at_widget (GTK_MENU (menu), over, GDK_GRAVITY_SOUTH_WEST, GDK_GRAVITY_NORTH_WEST, click);
}

static void
ask_pop (Ask *a)
{
  a->b->asking = FALSE;
  if (a->late)
    g_source_remove (a->late);
  a->late = 0;
  pop (a->menu, a->b->button[WALK], a->click);
}

static gboolean
on_late (gpointer data)
{
  Ask *a = data;
  a->late = 0;
  g_cancellable_cancel (a->stop);
  gtk_menu_item_set_label (GTK_MENU_ITEM (a->sign), "No QR code: the network service did not answer");
  ask_pop (a);
  return G_SOURCE_REMOVE;
}

static void
on_code (GObject *o, GAsyncResult *r, gpointer data)
{
  g_autofree char *out = NULL, *err = NULL, *text = NULL;
  g_autoptr (GError) e = NULL;
  if (!g_subprocess_communicate_utf8_finish (G_SUBPROCESS (o), r, &out, &err, &e)) {
    if (g_error_matches (e, G_IO_ERROR, G_IO_ERROR_CANCELLED))
      return;                                              /* the menu is gone, and data with it */
  }
  Ask *a = data;
  g_auto (GStrv) lines = g_strsplit (out ? out : "", "\n", 2);
  gboolean good = g_subprocess_get_successful (G_SUBPROCESS (o)) && g_strv_length (lines) == 2;
  if (good) {
    g_auto (GStrv) got = g_strsplit (lines[1], "\n", 200);
    int have = g_strv_length (got);
    a->n = have ? strlen (got[0]) / 2 : 0;                 /* as wide as it is high, its blank edge included */
    good = a->n >= 21 && a->n < 200 && have >= a->n;
    if (good) {
      a->rows = g_new0 (char *, a->n + 1);
      for (int y = 0; y < a->n; y++)
        a->rows[y] = g_strdup_printf ("%-*.*s", a->n * 2, a->n * 2, got[y]);
    }
  }
  text = good ? g_strdup_printf ("Join %s with your phone", lines[0]) : g_strdup (err && *err ? g_strchomp (err) : "No QR code for this Wi-Fi");
  gtk_menu_item_set_label (GTK_MENU_ITEM (a->sign), text);
  if (good) {
    GtkWidget *area = gtk_drawing_area_new ();
    gtk_widget_set_size_request (area, a->n * CELL, a->n * CELL);
    atk_object_set_name (gtk_widget_get_accessible (area), "QR code for this Wi-Fi");
    g_signal_connect (area, "draw", G_CALLBACK (draw_code), a);
    gtk_container_add (GTK_CONTAINER (a->code), area);
    gtk_widget_show (area);
    gtk_widget_show (a->code);
  }
  ask_pop (a);
}

/* The network the computer is on, for the phone's camera. Asked for at the click, before the menu opens (an open menu does
 * not grow), and forgotten when it closes. FALSE: no code to wait for. */
static gboolean
add_code (GtkWidget *menu, Bits *b)
{
  g_auto (GStrv) argv = NULL;
  g_autoptr (GSubprocess) p = NULL;
  if (!b->qr || !g_shell_parse_argv (b->qr, NULL, &argv, NULL))
    return FALSE;
  p = g_subprocess_newv ((const char *const *) argv, G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_PIPE, NULL);
  if (!p)
    return FALSE;
  Ask *a = g_new0 (Ask, 1);
  a->b = b;
  a->menu = menu;
  a->click = gtk_get_current_event ();
  a->late = g_timeout_add (1500, on_late, a);
  b->asking = TRUE;
  a->stop = g_cancellable_new ();
  item (menu, NULL, NULL, b);
  a->sign = item (menu, "", NULL, b);
  a->code = gtk_menu_item_new ();
  gtk_widget_set_no_show_all (a->code, TRUE);
  gtk_menu_shell_append (GTK_MENU_SHELL (menu), a->code);
  g_signal_connect_data (menu, "destroy", G_CALLBACK (gtk_false), a, ask_free, 0);      /* lives as long as the menu */
  g_subprocess_communicate_utf8_async (p, NULL, a->stop, on_code, a);
  return TRUE;
}

static void
on_walk (GtkButton *w, gpointer data)
{
  Bits *b = data;
  if (b->asking)
    return;
  GtkWidget *menu = gtk_menu_new ();
  item (menu, b->walking ? "Walk mode is on" : "Walk mode is off", NULL, b);
  item (menu, b->walking ? "Stop walk mode" : "Start walk mode: stay awake, look for Wi-Fi", G_CALLBACK (on_walk_switch), b);
  if (b->find && *b->find) {
    item (menu, NULL, NULL, b);
    item (menu, "Find Wi-Fi now", G_CALLBACK (on_find), b);
  }
  gtk_menu_attach_to_widget (GTK_MENU (menu), GTK_WIDGET (w), NULL);       /* goes with the button */
  g_signal_connect (menu, "selection-done", G_CALLBACK (gtk_widget_destroy), NULL);
  if (!add_code (menu, b))
    pop (menu, GTK_WIDGET (w), NULL);
}

/* ---- battery ---- */

static void
power_look (Bits *b)
{
  g_autoptr (GVariant) l = g_dbus_proxy_get_cached_property (b->power, "Percentage"), s = g_dbus_proxy_get_cached_property (b->power, "State"),
                       t = g_dbus_proxy_get_cached_property (b->power, "Type");
  guint state = s ? g_variant_get_uint32 (s) : 0;
  b->level = l ? g_variant_get_double (l) : 0;
  b->charging = state == 1 || state == 4 || state == 5;          /* charging, full, waiting to charge: on the cable */
  gtk_widget_set_visible (b->button[BATTERY], t && g_variant_get_uint32 (t) == 2);
#ifdef FROST_BITS_WINDOW
  if (g_getenv ("FROST_BITS_LEVEL")) {                 /* to try the drawing: "42" or "42+" on the cable */
    b->level = atof (g_getenv ("FROST_BITS_LEVEL"));
    b->charging = strchr (g_getenv ("FROST_BITS_LEVEL"), '+') != NULL;
  }
#endif
  show (b);
}

static void
on_power (GObject *o, GAsyncResult *r, gpointer data)
{
  GDBusProxy *p = g_dbus_proxy_new_for_bus_finish (r, NULL);
  Bits *b = data;
  (void) o;
  if (!p)
    return;
  b->power = p;
  g_signal_connect_swapped (p, "g-properties-changed", G_CALLBACK (power_look), b);
  power_look (b);
}

static void
on_battery (GtkButton *w, gpointer data)
{
  (void) w; (void) data;
  run ("xfce4-power-manager-settings");
}

/* ---- the row ---- */

static gboolean
on_press (GtkWidget *w, GdkEventButton *e, gpointer data)
{
  Bits *b = data;
  if (e->button != 3 || e->type != GDK_BUTTON_PRESS || w == b->button[BATTERY])
    return FALSE;
  if (w == b->button[WALK])
    on_walk (GTK_BUTTON (w), b);
  else
    run ("blueman-manager");
  return TRUE;
}

static void
bits_free (gpointer data)
{
  Bits *b = data;
  g_cancellable_cancel (b->stop);
  if (b->seek_timer)
    g_source_remove (b->seek_timer);
  if (b->bluez)
    g_signal_handlers_disconnect_by_data (b->bluez, b);
  if (b->power)
    g_signal_handlers_disconnect_by_data (b->power, b);
  g_clear_object (&b->trying);
  g_clear_object (&b->bluez);
  g_clear_object (&b->power);
  g_clear_object (&b->user);
  g_clear_object (&b->stop);
  g_queue_free_full (b->to_try, g_object_unref);
  g_free (b->unit); g_free (b->unit_path); g_free (b->find); g_free (b->qr); g_free (b->toast);
  g_free (b);
}

static GtkWidget *
bits_new (void)
{
  static const char css[] =
    "button.frost-bit { background: none; border: none; box-shadow: none; padding: 0 6px; margin: 6px 2px; min-width: 0; min-height: 0; border-radius: 999px; }"
    "button.frost-bit.on { background: rgba(255,255,255,0.20); }"
    "button.frost-bit:hover { background: rgba(255,255,255,0.12); }"
    "button.frost-bit.on:hover { background: rgba(255,255,255,0.30); }"
    "button.frost-bit:focus { outline: 2px solid #b9a6ff; outline-offset: -2px; }";
  static const GCallback clicked[BITS] = { G_CALLBACK (on_blue), G_CALLBACK (on_walk), G_CALLBACK (on_battery) };
  g_autoptr (GtkCssProvider) p = gtk_css_provider_new ();
  g_autoptr (GKeyFile) k = g_key_file_new ();
  g_autofree char *ini = g_build_filename (g_get_user_config_dir (), "frost-bits.ini", NULL);
  Bits *b = g_new0 (Bits, 1);

  gtk_css_provider_load_from_data (p, css, -1, NULL);
  gtk_style_context_add_provider_for_screen (gdk_screen_get_default (), GTK_STYLE_PROVIDER (p), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION + 1);
  b->loud = -1;
  b->stop = g_cancellable_new ();
  b->to_try = g_queue_new ();
  b->box = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
  for (int n = 0; n < BITS; n++) {
    GtkWidget *in = gtk_box_new (GTK_ORIENTATION_HORIZONTAL, 0);
    b->icon[n] = gtk_drawing_area_new ();
    gtk_widget_set_size_request (b->icon[n], ICON, ICON);
    gtk_widget_set_valign (b->icon[n], GTK_ALIGN_CENTER);
    g_signal_connect (b->icon[n], "draw", G_CALLBACK (n == BATTERY ? draw_battery : draw), b);
    gtk_box_pack_start (GTK_BOX (in), b->icon[n], FALSE, FALSE, 0);
    b->button[n] = gtk_button_new ();
    gtk_style_context_add_class (gtk_widget_get_style_context (b->button[n]), "frost-bit");
    gtk_widget_set_focus_on_click (b->button[n], FALSE);
    gtk_container_add (GTK_CONTAINER (b->button[n]), in);
    gtk_widget_show_all (in);
    gtk_widget_set_no_show_all (b->button[n], TRUE);            /* each appears when its service has answered */
    g_signal_connect (b->button[n], "clicked", clicked[n], b);
    g_signal_connect (b->button[n], "button-press-event", G_CALLBACK (on_press), b);
    gtk_box_pack_start (GTK_BOX (b->box), b->button[n], FALSE, FALSE, 0);
  }
  show (b);
  g_dbus_object_manager_client_new_for_bus (G_BUS_TYPE_SYSTEM, G_DBUS_OBJECT_MANAGER_CLIENT_FLAGS_DO_NOT_AUTO_START, "org.bluez", "/", NULL, NULL, NULL, b->stop, on_bluez, b);
  g_dbus_proxy_new_for_bus (G_BUS_TYPE_SYSTEM, 0, NULL, "org.freedesktop.UPower", "/org/freedesktop/UPower/devices/DisplayDevice",
                            "org.freedesktop.UPower.Device", b->stop, on_power, b);
  if (g_key_file_load_from_file (k, ini, 0, NULL)) {
    b->unit = g_key_file_get_string (k, "walk", "unit", NULL);
    b->find = g_key_file_get_string (k, "walk", "find", NULL);
    b->qr = g_key_file_get_string (k, "walk", "qr", NULL);
    b->toast = g_key_file_get_string (k, "sound", "toast", NULL);
  }
  if (b->unit)
    g_bus_get (G_BUS_TYPE_SESSION, b->stop, on_user_bus, b);
  g_object_set_data_full (G_OBJECT (b->box), "bits", b, bits_free);
  return b->box;
}

#ifdef FROST_BITS_WINDOW
int
main (int argc, char **argv)
{
  gtk_init (&argc, &argv);
  GtkWidget *w = gtk_window_new (GTK_WINDOW_TOPLEVEL);
  gtk_container_add (GTK_CONTAINER (w), bits_new ());
  gtk_window_set_default_size (GTK_WINDOW (w), 220, 44);
  g_signal_connect (w, "destroy", G_CALLBACK (gtk_main_quit), NULL);
  gtk_widget_show_all (w);
  gtk_main ();
  return 0;
}
#else
static gboolean
on_size (XfcePanelPlugin *plugin, int size, gpointer data)
{
  (void) data;
  gtk_widget_set_size_request (GTK_WIDGET (plugin), -1, size);
  return TRUE;
}

static void
construct (XfcePanelPlugin *plugin)
{
  GtkWidget *row = bits_new ();
  gtk_container_add (GTK_CONTAINER (plugin), row);
  xfce_panel_plugin_add_action_widget (plugin, row);
  g_signal_connect (plugin, "size-changed", G_CALLBACK (on_size), NULL);
  gtk_widget_show_all (GTK_WIDGET (plugin));
}
XFCE_PANEL_PLUGIN_REGISTER (construct)
#endif
