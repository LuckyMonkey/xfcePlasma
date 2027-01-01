# The look, without the backgrounds

Small pieces of the desktop that work alone, for machines that should stay cool. No renderer, no services, no shaders.

| Piece | What it does |
|---|---|
| `frost-toast` | Volume (and brightness) as one small bevel in the lower right. It rises in and is pulled off the edge; it never fades. Started by the keys, gone after five quiet minutes |
| `frost-pills` | The panel's window list as coloured pills. Each app keeps one colour, picked from its icon |
| `frost-bits` | Bluetooth, walk mode and the battery with its number inside, drawn in one style. A click switches Bluetooth, which connects to your own devices by itself; the walking figure opens a menu, with the Wi-Fi you are on as a QR code (`wifi-qr`). Turning the volume on Bluetooth headphones shows the same toast as the keys. Nothing polls |
| `still-key` | The old wallpaper keys for the stills, all with Ctrl+Alt+Shift: Left and Right change the picture, Up and Down how often, F12 holds it, S opens the settings |
| `frames/` | One still picture out of each moving background, for a slow slideshow that Xfce itself turns. Made on a machine with time to spare |
| `notifyd/gtk.css` | The same bevel for notifications (xfce4-notifyd) |
| `vol-key` | What the volume keys run |

`make -C look && look/install.sh` (add `--panel` for the pills). `primitives/` are copies from the Frown browser, where
the shapes, colours and movement are kept; change them there, copy them here, and renew `primitives.sha256`.

The rules behind the look (what a pill is for, which grey, how things come and go) are in Frown's `docs/LOOK.md`.

## If the desktop will not start

`rollback.sh` copies saved settings back and sets the window pills aside. It needs only what a startup rescue prompt has.
On Frostbyte it is at the top of the disk, next to `/rollback-files`:

    mkdir -p /m; mount /dev/sda2 /m; sh /m/rollback.sh      # at the (initramfs) prompt
    sudo sh /rollback.sh                                     # from a text console or recovery mode

It names this laptop's user and disk; change both before using it on another computer.
