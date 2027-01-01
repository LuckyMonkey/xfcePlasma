#!/bin/sh
# The stills of frames/make.sh as a wallpaper that changes slowly. Xfce's own slideshow does the work; nothing extra runs.
#   slideshow.sh FOLDER [MINUTES]     start        slideshow.sh --off     the picture you had before
set -eu
K="$HOME/.local/share/xfce-plasma/look-backup"; mkdir -p "$K"; X="xfconf-query -c xfce4-desktop"
if [ "${1:-}" = --off ]; then
  while read -r p v; do $X -p "$p/backdrop-cycle-enable" -n -t bool -s false; $X -p "$p/last-image" -s "$v"; done < "$K/wallpaper"; exit 0
fi
dir=$(cd "$1" && pwd); min=${2:-20}; first=$(ls "$dir"/*.jpg | shuf -n 1)
m=$(xrandr --query | awk '/ connected/ {print $1; exit}')
p="/backdrop/screen0/monitor$m/workspace0"
[ -e "$K/wallpaper" ] || echo "$p $($X -p "$p/last-image")" > "$K/wallpaper"
$X -p "$p/image-style" -n -t int -s 5
$X -p "$p/backdrop-cycle-period" -n -t int -s 1          # minutes
$X -p "$p/backdrop-cycle-timer" -n -t uint -s "$min"
$X -p "$p/backdrop-cycle-random-order" -n -t bool -s true
$X -p "$p/last-image" -n -t string -s "$first"
$X -p "$p/backdrop-cycle-enable" -n -t bool -s true
echo "A new picture every $min minutes. Back: $0 --off"
