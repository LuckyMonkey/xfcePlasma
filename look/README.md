# The look, without the backgrounds

Small pieces of the desktop that work alone, for machines that should stay cool. No renderer, no services, no shaders.

| Piece | What it does |
|---|---|
| `frost-toast` | Volume (and brightness) as one small bevel in the lower right. It rises in and is pulled off the edge; it never fades. Started by the keys, gone after five quiet minutes |
| `frost-pills` | The panel's window list as coloured pills. Each app keeps one colour, picked from its icon |
| `notifyd/gtk.css` | The same bevel for notifications (xfce4-notifyd) |
| `vol-key` | What the volume keys run |

`make -C look && look/install.sh` (add `--panel` for the pills). `primitives/` are copies from the Frown browser, where
the shapes, colours and movement are kept; change them there, copy them here, and renew `primitives.sha256`.
