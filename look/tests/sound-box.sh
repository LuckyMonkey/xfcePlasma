#!/bin/bash
# In a container: the real Xfce panel with the real volume plugin, a stand-in BlueZ, and a picture of each state.
set -u; cd /src/look; make -s B=/tmp/b PANEL= /tmp/b/libfrostsound.so || exit 1
P=$(dirname $(find /usr/lib -name libpulseaudio-plugin.so)); cp /tmp/b/libfrostsound.so $P/; cp frost-sound.desktop /usr/share/xfce4/panel/plugins/frostsound.desktop
cat > /tmp/inner.sh <<'I'
export DBUS_SYSTEM_BUS_ADDRESS=$(dbus-daemon --session --fork --print-address)
cat > /tmp/bz.py <<'Y'
import dbus,dbusmock,dbus.mainloop.glib
from gi.repository import GLib
dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
b=dbus.bus.BusConnection(__import__('os').environ['DBUS_SYSTEM_BUS_ADDRESS']); n=dbus.service.BusName('org.bluez',b)
m=dbusmock.DBusMockObject(n,'/','org.freedesktop.DBus.ObjectManager',{}); m._set_up_object_manager() if hasattr(m,'_set_up_object_manager') else None
for k,i in (('a','audio-headphones'),('b','input-mouse')):
    m.AddObject('/org/bluez/hci0/dev_'+k,'org.bluez.Device1',{'Connected':dbus.Boolean(False),'Icon':dbus.String(i)},[])
GLib.MainLoop().run()
Y
python3 /tmp/bz.py > /tmp/bz.log 2>&1 & sleep 2
pulseaudio --start --exit-idle-time=-1 2>/dev/null; pactl load-module module-null-sink >/dev/null; 
X="xfconf-query -c xfce4-panel -n"; $X -p /configver -t int -s 2; $X -p /panels -a -t int -s 0; $X -p /panels/panel-0/position -t string -s 'p=6;x=0;y=0'; $X -p /panels/panel-0/size -t int -s 40; $X -p /panels/panel-0/length -t int -s 100; $X -p /panels/panel-0/plugin-ids -a -t int -s 9 ; $X -p /plugins/plugin-9 -t string -s frostsound
$X -p /panels/panel-0/background-style -t int -s 1; xfconf-query -c xfce4-panel -n -p /panels/panel-0/background-rgba -a -t double -s 0.1 -t double -s 0.1 -t double -s 0.14 -t double -s 1
xfce4-panel > /tmp/panel.log 2>&1 & sleep 6
con(){ dbus-send --bus=$DBUS_SYSTEM_BUS_ADDRESS --print-reply --dest=org.bluez /org/bluez/hci0/dev_$1 org.freedesktop.DBus.Mock.UpdateProperties string:org.bluez.Device1 dict:string:variant:Connected,$2 >/dev/null 2>&1 || python3 - $1 $2 <<'Q'
import sys,dbus,os
b=dbus.bus.BusConnection(os.environ['DBUS_SYSTEM_BUS_ADDRESS'])
dbus.Interface(b.get_object('org.bluez','/org/bluez/hci0/dev_'+sys.argv[1]),'org.freedesktop.DBus.Mock').UpdateProperties('org.bluez.Device1',{'Connected':dbus.Boolean(sys.argv[2]=='boolean:true')})
Q
sleep 1.5; }
pic(){ import -window root -crop 160x40+0+0 +repage /out/$1.png; }
pic 1-speaker; con b boolean:true; pic 2-mouse; con a boolean:true; pic 3-headphones; pactl set-sink-mute @DEFAULT_SINK@ 1; sleep 1; pic 4-muted; pactl set-sink-mute @DEFAULT_SINK@ 0; sleep 1
xdotool mousemove 12 20 click 1; sleep 1.5; import -window root -crop 420x260+0+0 +repage /out/5-menu.png; xdotool key Escape; sleep .5; con a boolean:false; pic 6-speaker
pgrep -af wrapper-2.0 | cut -c1-140; cat /tmp/panel.log | tail -5; tail -3 /tmp/bz.log
I
xvfb-run -a -s "-screen 0 1000x300x24" dbus-run-session bash /tmp/inner.sh
cd /out; cmp -s 1-speaker.png 2-mouse.png && echo "ok mouse changes nothing" || echo "FAIL mouse"; cmp -s 1-speaker.png 3-headphones.png && echo "FAIL headphones not shown" || echo "ok headphones shown"
cmp -s 3-headphones.png 4-muted.png && echo "FAIL muted" || echo "ok muted differs"; cmp -s 1-speaker.png 6-speaker.png && echo "ok back to the speaker" || echo "FAIL back"
