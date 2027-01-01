#!/bin/sh
# Installs the look for this user: the toast, the volume keys' script, the notification theme. No backgrounds, no services.
#   ./install.sh            the parts that need no password
#   ./install.sh --panel    also the window pills (two files in the system's panel folders, with sudo)
# Everything it replaces is kept in ~/.local/share/xfce-plasma/look-backup.
set -eu
cd "$(dirname "$0")"; B=../build/look; K="$HOME/.local/share/xfce-plasma/look-backup"; mkdir -p "$K" "$HOME/.local/bin" "$HOME/.themes/Frown-Ghost/xfce-notify-4.0"
[ -e "$HOME/.local/bin/vol-key" ] && [ ! -e "$K/vol-key" ] && cp "$HOME/.local/bin/vol-key" "$K/"
install -m755 "$B/frost-toast" vol-key "$HOME/.local/bin/"
install -m644 notifyd/gtk.css "$HOME/.themes/Frown-Ghost/xfce-notify-4.0/gtk.css"
xfconf-query -c xfce4-notifyd -p /theme -n -t string -s Frown-Ghost
xfconf-query -c xfce4-notifyd -p /do-fadeout -n -t bool -s false
xfconf-query -c xfce4-notifyd -p /do-slideout -n -t bool -s true
for k in Raise:up Lower:down Mute:mute; do
  n=${k%%:*}; [ "$n" = Mute ] && key=XF86AudioMute || key=XF86Audio${n}Volume
  xfconf-query -c xfce4-keyboard-shortcuts -p "/commands/custom/$key" -n -t string -s "$HOME/.local/bin/vol-key ${k##*:}"
done
# The panel's own volume bubble would be a second one.
for p in $(xfconf-query -c xfce4-panel -lv | awk '$2 == "pulseaudio" {print $1}'); do
  xfconf-query -c xfce4-panel -p "$p/show-notifications" -n -t bool -s false
done
if [ "${1:-}" = --panel ]; then
  sudo install -m644 "$B/libfrostpills.so" "$(dirname "$(find /usr/lib -path '*xfce4/panel/plugins/libtasklist.so' | head -1)")/"
  sudo install -m644 frost-pills.desktop /usr/share/xfce4/panel/plugins/frostpills.desktop
  sudo install -m644 "$B/libfrostbits.so" "$(dirname "$(find /usr/lib -path '*xfce4/panel/plugins/libtasklist.so' | head -1)")/"
  sudo install -m644 frost-bits.desktop /usr/share/xfce4/panel/plugins/frostbits.desktop
  echo "Now: Panel > Add New Items > Window Pills, and Frost Bits"
fi
