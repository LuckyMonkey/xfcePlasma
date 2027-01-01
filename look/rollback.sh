#!/bin/sh
# FROSTBYTE ROLLBACK: puts the desktop and the login screen back as they were before 31 December 2026.
#
# From the initramfs prompt:        mkdir -p /m; mount /dev/sda2 /m; sh /m/rollback.sh
# From a text console or recovery:  sudo sh /rollback.sh
#
# It only copies saved files back. It deletes nothing of yours and never touches the kernel, GRUB or the startup image.
R=$(cd "$(dirname "$0")" && pwd); [ "$R" = / ] && R=
S=$R/rollback-files; H=$R/home/frostbyte; bad=0
[ -d "$S" ] || { echo "No saved files at $S"; exit 1; }
mount -o remount,rw "${R:-/}" || echo "(carrying on: the write test below decides)"
touch "$R/.rollback-test" && rm -f "$R/.rollback-test" || { echo "The disk is read-only. Check it first:  umount /m; fsck -y /dev/sda2   then mount and run this again."; exit 1; }
back() {  # back <saved name> <where it goes>: onto the same file, so its owner and rights stay
  if [ -f "$S/$1" ] && cat "$S/$1" > "$R$2"; then echo "back: $2"; else echo "FAILED: $2"; bad=1; fi
}
back lightdm-gtk-greeter.conf /etc/lightdm/lightdm-gtk-greeter.conf
X=/home/frostbyte/.config/xfce4/xfconf/xfce-perchannel-xml
back xfce4-panel.xml    $X/xfce4-panel.xml
back xfce4-notifyd.xml  $X/xfce4-notifyd.xml
back picom.conf         /home/frostbyte/.config/picom/picom.conf
back vol-key            /home/frostbyte/.local/bin/vol-key
back gtk3-settings.ini  /home/frostbyte/.config/gtk-3.0/settings.ini
back gtk4-settings.ini  /home/frostbyte/.config/gtk-4.0/settings.ini
# The window pills step aside (renamed, not deleted).
for f in /usr/lib/x86_64-linux-gnu/xfce4/panel/plugins/libfrostpills.so /usr/share/xfce4/panel/plugins/frostpills.desktop; do
  [ -f "$R$f" ] && mv "$R$f" "$R$f.off" && echo "off: $f"
done
sync
[ $bad = 0 ] && echo "ALL BACK. Now type:  reboot -f" || echo "Some files could not be put back, see above."
exit $bad
