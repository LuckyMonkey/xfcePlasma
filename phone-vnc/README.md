# The desktop on a phone, over VNC

> **In use since 1 January 2027, in a simpler form.** There is one address, port 5900, and no second server. `phone-screen-watch` (a user
> service, `phone-screen-watch.service`) sees when the phone connects and gives the picture its shape. A touch on the laptop's own keyboard,
> touchpad or mouse puts the normal screen back at once; using the phone again brings the shape back. It looks only at which device was used,
> never at which key. Set the phone's Tailscale name with `PHONE_NAME`. Switch off: `systemctl --user disable --now phone-screen-watch`.
> What follows describes the first form, with a server of its own on port 5901.


An ordinary VNC viewer on a phone gets an upright screen, and windows show up when they are tapped in the task list.

| File | What it does |
|---|---|
| `phone-screen` | Gives the running Xfce desktop a phone's shape while a viewer is connected, and puts screen and windows back afterwards |
| `phone-vnc.service` | A second x11vnc on port 5901, on the Tailscale address only, that calls `phone-screen` |
| `lab/` | A container with a virtual display, a window manager, a panel, x11vnc and a small VNC client that measures all this |

## Windows that do not draw

After 60 quiet seconds x11vnc looks at the screen only now and then. A tap then shows its result seconds later. One option
cures it: `-sb 86400` (wait a day, not a minute, before dozing). `-nonap` cures it too, at more processor time.

Seconds between the real screen being right and the viewer's picture being right, in the lab, with a tap on the task list:

| x11vnc options | Middle | Worst | Processor, quiet |
|---|---|---|---|
| `-noxdamage`, busy | 0.0 | 0.2 | 0.6 % |
| `-noxdamage`, after 75 quiet seconds | 3.8 | 4.0 | 0.4 % |
| the same with `-nonap -sb 86400` | 0.0 | 0.1 | 1.8 % |
| `-noxdamage`, 75 quiet seconds, window raised without a tap | 2.3 to 3.8 | 4.3 | 0.4 % |
| with X DAMAGE on | 2.8 | 4.2 | 0.7 % |
| with `-nonap` only | 0.0 | 0.0 | 2.4 % |
| with `-sb 86400` only | 0.1 | 0.2 | 0.9 % |

Once awake, nothing else mattered by more than about 0.3 s: X DAMAGE, `-nowf`, `-noscr`, `-nowcr`, `-noshm`, `-threads`,
`-pointer_mode 1`, a pointer that moves before the tap. `-ncache 10` adds ten screens of leftovers below the picture: keep it off.

Run the lab with `lab/run.sh` (Docker, about 7 minutes, no network and no open ports).

## Put it in

    install -m 755 phone-vnc/phone-screen ~/.local/bin/
    install -m 644 phone-vnc/phone-vnc.service ~/.config/systemd/user/
    systemctl --user daemon-reload && systemctl --user start phone-vnc

It needs x11vnc, xrandr, wmctrl, xdotool, xprop, xwininfo and ss. Connect the viewer to the machine's Tailscale address,
port 5901. Another size: `phone-screen on 560x1214`, also while a viewer is looking.

There is no password: whoever is in your Tailscale network can use the desktop. Set one with `x11vnc -storepasswd` and
replace `-nopw` by `-rfbauth FILE` if you share that network with others.

## Undo

    systemctl --user stop phone-vnc; ~/.local/bin/phone-screen off; rm ~/.local/bin/phone-screen ~/.config/systemd/user/phone-vnc.service

If the screen ever stays narrow: `phone-screen off`, or `xrandr --output NAME --scale 1x1`, or sign out and in.

## How windows are treated

- Maximized windows are left to the window manager, which fits them again and remembers their earlier size.
- Normal and minimized ones are maximized for the phone and get their exact place, size and state back.
- Windows opened while the phone looks are fitted too. Dialogs and full screen windows are left alone.
- Two phones may look at once: the last one to leave puts things back.
- A phone that vanishes is noticed after about a minute without an answer. After 12 hours everything goes back anyway.

## Other ways, and why not

- A second desktop only for the phone (Xvnc): about 51 MB before any program, and the real screen never changes. But it does
  not show the programs that are already open, and a program that allows one copy opens on the real screen or not at all.
- `x11vnc -clip 354x768+506+0`: upright, but only a quarter of the screen, and windows are cut off.
- `x11vnc -scale`: the whole wide screen, only smaller. Nothing is laid out for the phone.

## What the lab cannot show

Its virtual display changes its mode where a real panel scales its picture (`xrandr --scale-from`). Programs and x11vnc see
the same change of size, but whether a graphics driver scales well, and how a phone's viewer behaves, only the real ones tell.
