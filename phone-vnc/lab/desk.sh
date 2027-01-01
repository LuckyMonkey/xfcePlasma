#!/bin/bash
# desk.sh COMPOSITING(true|false): virtual display, window manager, panel with a task list, three windows.
export DISPLAY=:1 XDG_RUNTIME_DIR=/tmp/run HOME=/tmp/home NO_AT_BRIDGE=1 GTK_A11Y=none; mkdir -p $HOME $XDG_RUNTIME_DIR; chmod 700 $XDG_RUNTIME_DIR
cd /lab
Xorg :1 -config /lab/xorg.conf -noreset -nolisten tcp -logfile /tmp/xorg.log vt99 -novtswitch -sharevts >/tmp/xorg.out 2>&1 &
for i in $(seq 50); do xdpyinfo >/dev/null 2>&1 && break; sleep .2; done
export PATH=/lab/shim:$PATH; xrandr --output default --mode 1366x768
eval "$(dbus-launch --sh-syntax)"; export DBUS_SESSION_BUS_ADDRESS
declare -px PATH DISPLAY XDG_RUNTIME_DIR HOME NO_AT_BRIDGE DBUS_SESSION_BUS_ADDRESS > /tmp/env
c() { xfconf-query -c "$1" -p "$2" -n -t "$3" -s "$4"; }
c xfwm4 /general/use_compositing bool $1; c xfwm4 /general/workspace_count int 1; c xfwm4 /general/borderless_maximize bool true
c xfwm4 /general/placement_mode string center
xfconf-query -c xfce4-panel -p /panels -n -a -t int -s 1
c xfce4-panel /panels/panel-1/position string "p=8;x=683;y=768"; c xfce4-panel /panels/panel-1/length uint 100
c xfce4-panel /panels/panel-1/size uint 44; c xfce4-panel /panels/panel-1/position-locked bool true; c xfce4-panel /panels/panel-1/length-adjust bool true
xfconf-query -c xfce4-panel -p /panels/panel-1/plugin-ids -n -a -t int -s 1 -t int -s 2
c xfce4-panel /plugins/plugin-1 string applicationsmenu; c xfce4-panel /plugins/plugin-2 string tasklist
c xfce4-panel /plugins/plugin-2/grouping uint 0; c xfce4-panel /plugins/plugin-2/include-all-monitors bool true
xsetroot -solid '#224466'
xfwm4 >/tmp/wm.log 2>&1 & sleep 1
xfce4-panel --disable-wm-check >/tmp/panel.log 2>&1 & sleep 3
python3 windows.py one 60 60 900 560 ffe0c0 & sleep .7
python3 windows.py two 300 120 1000 600 c0ffd0 & sleep .7
python3 windows.py slow 160 90 1000 580 c0d8ff & sleep 3
wmctrl -lG; xrandr --query | head -3
