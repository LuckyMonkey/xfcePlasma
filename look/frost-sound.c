/* frost-sound: Xfce's own volume button, which shows over-ear headphones while yours are connected by Bluetooth.
 *
 * The button, its slider, its menu and its keys stay those of xfce4-pulseaudio-plugin: this loads that plugin as it is
 * and only draws another picture over its icon. Crossed out: muted. No headphones, no Bluetooth service, or a newer
 * plugin built in another way: the usual speaker.
 * Nothing here polls: BlueZ says when a device comes or goes. */
#define _GNU_SOURCE
#include <dlfcn.h>
#include <gmodule.h>
#include <gtk/gtk.h>
#include <string.h>
#include "prim_look.h"

#ifndef STOCK
#define STOCK "libpulseaudio-plugin.so"        /* it lies beside this file */
#endif

static GDBusObjectManager *bluez;
static GtkWidget *icon;
static gboolean worn;

static void
headphones (cairo_t *c, gboolean muted)        /* a 24 x 24 grid, seen from the front */
{
  cairo_set_line_cap (c, CAIRO_LINE_CAP_ROUND);
  cairo_set_line_join (c, CAIRO_LINE_JOIN_ROUND);
  cairo_set_line_width (c, 2.4);
  cairo_move_to (c, 4.4, 14);                  /* the band over the head */
  cairo_line_to (c, 4.4, 11.6);
  cairo_arc (c, 12, 11.6, 7.6, G_PI, 2 * G_PI);
  cairo_line_to (c, 19.6, 14);
  cairo_stroke (c);
  for (int right = 0; right < 2; right++) {    /* the cups, full and over the ear */
    double x = right ? 15.6 : 3, y = 12.6, w = 5.4, h = 8.6, r = 2.2;
    cairo_new_sub_path (c);
    cairo_arc (c, x + w - r, y + r, r, -G_PI / 2, 0);
    cairo_arc (c, x + w - r, y + h - r, r, 0, G_PI / 2);
    cairo_arc (c, x + r, y + h - r, r, G_PI / 2, G_PI);
    cairo_arc (c, x + r, y + r, r, G_PI, 1.5 * G_PI);
    cairo_close_path (c);
    cairo_fill (c);
  }
  if (!muted)
    return;
  cairo_set_operator (c, CAIRO_OPERATOR_CLEAR);        /* a gap, so the stroke reads over the cups */
  cairo_set_line_width (c, 6);
  cairo_move_to (c, 3.5, 3); cairo_line_to (c, 20.5, 21); cairo_stroke (c);
  cairo_set_operator (c, CAIRO_OPERATOR_OVER);
  cairo_set_line_width (c, 2.4);
  cairo_move_to (c, 3.5, 3); cairo_line_to (c, 20.5, 21); cairo_stroke (c);
}

static gboolean
draw (GtkWidget *w, cairo_t *c, gpointer data)
{
  const char *name = NULL;
  uint32_t rgb = prim_look_colour (LOOK_TEXT);
  double wide = gtk_widget_get_allocated_width (w), high = gtk_widget_get_allocated_height (w);
  GtkRequisition own;
  (void) data;
  if (!worn)
    return FALSE;                              /* the speaker, as always */
  gtk_image_get_icon_name (GTK_IMAGE (w), &name, NULL);
  gtk_widget_get_preferred_size (w, NULL, &own);
  double side = MIN (MIN (wide, high), MAX (22, MAX (own.width, own.height)));
  cairo_push_group (c);
  cairo_translate (c, (wide - side) / 2, (high - side) / 2);
  cairo_scale (c, side / 24, side / 24);
  cairo_set_source_rgb (c, (rgb >> 16) / 255.0, (rgb >> 8 & 255) / 255.0, (rgb & 255) / 255.0);
  headphones (c, name && strstr (name, "muted"));
  cairo_pop_group_to_source (c);
  cairo_paint (c);
  return TRUE;
}

/* ---- are headphones connected ---- */

static void
look (void)
{
  GList *all = g_dbus_object_manager_get_objects (bluez);
  gboolean now = FALSE;
  for (GList *l = all; l; l = l->next) {
    g_autoptr (GDBusInterface) d = g_dbus_object_get_interface (l->data, "org.bluez.Device1");
    g_autoptr (GVariant) on = d ? g_dbus_proxy_get_cached_property (G_DBUS_PROXY (d), "Connected") : NULL;
    g_autoptr (GVariant) kind = d ? g_dbus_proxy_get_cached_property (G_DBUS_PROXY (d), "Icon") : NULL;
    if (on && kind && g_variant_is_of_type (on, G_VARIANT_TYPE_BOOLEAN) && g_variant_is_of_type (kind, G_VARIANT_TYPE_STRING)
        && g_variant_get_boolean (on) && g_str_has_prefix (g_variant_get_string (kind, NULL), "audio-head"))
      now = TRUE;                              /* audio-headphones and audio-headset; a loudspeaker is audio-card */
  }
  g_list_free_full (all, g_object_unref);
  if (now == worn)
    return;
  worn = now;
  if (icon)
    gtk_widget_queue_draw (icon);
}

static void
on_changed (GDBusObjectManagerClient *m, GDBusObjectProxy *o, GDBusProxy *p, GVariant *changed, const char *const *gone, gpointer data)
{
  (void) m; (void) o; (void) changed; (void) gone; (void) data;
  if (g_str_equal (g_dbus_proxy_get_interface_name (p), "org.bluez.Device1"))
    look ();
}

static void
on_bluez (GObject *o, GAsyncResult *r, gpointer data)
{
  g_autoptr (GError) e = NULL;
  (void) o; (void) data;
  bluez = g_dbus_object_manager_client_new_for_bus_finish (r, &e);
  if (!bluez) {
    g_message ("frost-sound: %s", e->message);
    return;
  }
  g_signal_connect (bluez, "interface-proxy-properties-changed", G_CALLBACK (on_changed), NULL);
  g_signal_connect (bluez, "object-added", G_CALLBACK (look), NULL);
  g_signal_connect (bluez, "object-removed", G_CALLBACK (look), NULL);
  look ();
}

/* ---- the plugin it stands in front of ---- */

static gboolean
on_map (GSignalInvocationHint *hint, guint n, const GValue *v, gpointer data)      /* until the button's picture appears */
{
  GtkWidget *w = g_value_get_object (v);
  (void) hint; (void) n; (void) data;
  if (!GTK_IS_IMAGE (w))
    return TRUE;
  for (GtkWidget *up = gtk_widget_get_parent (w); up; up = gtk_widget_get_parent (up))
    if (g_str_equal (G_OBJECT_TYPE_NAME (up), "PulseaudioButton")) {
      icon = w;
      g_object_add_weak_pointer (G_OBJECT (w), (gpointer *) &icon);
      g_signal_connect (w, "draw", G_CALLBACK (draw), NULL);
      g_dbus_object_manager_client_new_for_bus (G_BUS_TYPE_SYSTEM, G_DBUS_OBJECT_MANAGER_CLIENT_FLAGS_DO_NOT_AUTO_START,
                                                "org.bluez", "/", NULL, NULL, NULL, NULL, on_bluez, NULL);
      return FALSE;
    }
  return TRUE;
}

G_MODULE_EXPORT GType
xfce_panel_module_init (GTypeModule *module, gboolean *make_resident)
{
  GType (*stock) (GTypeModule *, gboolean *) = NULL;
  Dl_info me;
  g_autofree char *dir = dladdr ((void *) xfce_panel_module_init, &me) && me.dli_fname ? g_path_get_dirname (me.dli_fname) : g_strdup (".");
  g_autofree char *file = g_build_filename (dir, STOCK, NULL);
  GModule *m = g_module_open (file, G_MODULE_BIND_LOCAL);
  if (!m || !g_module_symbol (m, "xfce_panel_module_init", (gpointer *) &stock)) {
    g_warning ("frost-sound: %s", g_module_error ());
    return G_TYPE_NONE;
  }
  g_module_make_resident (m);
  if (make_resident)
    *make_resident = TRUE;
  g_type_class_unref (g_type_class_ref (GTK_TYPE_IMAGE));
  g_signal_add_emission_hook (g_signal_lookup ("map", GTK_TYPE_WIDGET), 0, on_map, NULL, NULL);
  return stock (module, make_resident);
}
