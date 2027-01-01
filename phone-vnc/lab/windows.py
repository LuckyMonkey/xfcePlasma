"""windows.py NAME X Y W H COLOUR: a plain window full of text. "slow" paints 1.5 s late, like a browser on an old machine."""
import gi, random, sys
gi.require_version('Gtk', '3.0')
from gi.repository import Gtk, GLib, Gdk
kind, x, y, w, h, col = sys.argv[1], *map(int, sys.argv[2:6]), sys.argv[6]
random.seed(kind)
css = Gtk.CssProvider(); css.load_from_data(f'textview text {{background:#{col}; color:#111; font: 13px "DejaVu Sans"}}'.encode())
Gtk.StyleContext.add_provider_for_screen(Gdk.Screen.get_default(), css, 800)
win = Gtk.Window(title=kind); win.set_default_size(w, h); win.move(x, y)
view = Gtk.TextView(cursor_visible=False, editable=False, wrap_mode=Gtk.WrapMode.NONE); box = Gtk.ScrolledWindow(); box.add(view); win.add(box)
page = '\n'.join(kind + ' ' + ''.join(random.choice('abcdefghij klmnop') for _ in range(170)) for _ in range(90))
put = lambda t: view.get_buffer().set_text(t)
def slow():
    put(''); GLib.timeout_add(1500, lambda: put(page) and False)
def changed(_, e):
    if e.changed_mask & e.new_window_state.ICONIFIED and not e.new_window_state & e.new_window_state.ICONIFIED: slow()
slow() if kind == 'slow' else put(page)
if kind == 'slow': win.connect('window-state-event', changed)
win.connect('destroy', Gtk.main_quit); win.show_all(); Gtk.main()
