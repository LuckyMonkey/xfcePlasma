#!/bin/sh
# Puts the desktop back as it was before the look. Works from a text console too (Ctrl+Alt+F3, sign in, run this).
# It only touches this user's own files and settings. Running it twice does no harm.
K="$HOME/.local/share/xfce-plasma/look-backup"
[ -n "${DBUS_SESSION_BUS_ADDRESS:-}" ] || export DBUS_SESSION_BUS_ADDRESS="unix:path=/run/user/$(id -u)/bus"
export DISPLAY="${DISPLAY:-:0}"
[ -e "$K/vol-key" ] && cp "$K/vol-key" "$HOME/.local/bin/vol-key"
[ -e "$K/picom.conf" ] && cp "$K/picom.conf" "$HOME/.config/picom/picom.conf"
for v in 3 4; do [ -e "$K/gtk$v-settings.ini" ] && cp "$K/gtk$v-settings.ini" "$HOME/.config/gtk-$v.0/settings.ini"; done
for p in /theme /do-fadeout /do-slideout; do xfconf-query -c xfce4-notifyd -p $p -r 2>/dev/null; done
# The window list: wherever Window Pills stands, the ordinary one comes back in its place, with its old settings.
X="xfconf-query -c xfce4-panel"
for p in $($X -l | grep -E '^/plugins/plugin-[0-9]+$'); do
  [ "$($X -p "$p")" = frostpills ] && $X -p "$p" -s tasklist && $X -p "$p/flat-buttons" -n -t bool -s true && $X -p "$p/show-handle" -n -t bool -s false && $X -p "$p/include-all-monitors" -n -t bool -s false
done
xfce4-panel -r >/dev/null 2>&1 &
sleep 2; echo "The old look is back."
