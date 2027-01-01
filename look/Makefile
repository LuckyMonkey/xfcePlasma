# The desktop's look without the animated backgrounds: a volume toast, coloured window pills, matching notifications.
# Needs: GTK 3; for the pills also libxfce4panel-2.0-dev and libwnck-3-dev. Nothing here starts a renderer.
CC ?= cc
CFLAGS ?= -O2
CFLAGS += -std=gnu11 -Wall -Wextra -Werror
B := ../build/look
GTK = $(shell pkg-config --cflags --libs gtk+-3.0)
PANEL ?= $(shell pkg-config --cflags --libs libxfce4panel-2.0 libwnck-3.0)

all: $(B)/frost-toast $(B)/libfrostpills.so $(B)/libfrostbits.so $(B)/libfrostsound.so
$(B):
	mkdir -p $@
$(B)/frost-toast: frost-toast.c primitives/prim_ghost.c primitives/prim_toast.c | $(B)
	$(CC) $(CFLAGS) -Iprimitives $^ -o $@ $(GTK) -lm
$(B)/libfrostpills.so: frost-pills.c primitives/prim_pill.c | $(B)
	$(CC) $(CFLAGS) -fPIC -shared -Iprimitives $^ -o $@ $(GTK) $(PANEL) -lm
$(B)/frost-pills: frost-pills.c primitives/prim_pill.c | $(B)   # the same list in a plain window, to try it in
	$(CC) $(CFLAGS) -DFROST_PILLS_WINDOW -Iprimitives $^ -o $@ $(GTK) $(PANEL) -lm
$(B)/libfrostbits.so: frost-bits.c primitives/prim_look.c | $(B)
	$(CC) $(CFLAGS) -fPIC -shared -Iprimitives $^ -o $@ $(GTK) $(PANEL) -lm
$(B)/frost-bits: frost-bits.c primitives/prim_look.c | $(B)     # the same in a plain window, to try it in
	$(CC) $(CFLAGS) -DFROST_BITS_WINDOW -Iprimitives $^ -o $@ $(GTK) -lm
$(B)/libfrostsound.so: frost-sound.c primitives/prim_look.c | $(B)    # stands in front of xfce4-pulseaudio-plugin
	$(CC) $(CFLAGS) -fPIC -shared -Iprimitives $^ -o $@ $(GTK) $(shell pkg-config --cflags --libs gmodule-2.0) -ldl
check:
	sha256sum --quiet -c primitives.sha256
	sh -n install.sh vol-key && bash -n wifi-qr
.PHONY: all check
