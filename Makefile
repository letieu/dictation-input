APP     := dictation-overlay
SRC     := overlay.c
CC      := gcc

CFLAGS  := -Wall -Wextra -O2
CFLAGS  += $(shell pkg-config --cflags gtk+-3.0 gtk-layer-shell-0)
LDFLAGS := $(shell pkg-config --libs gtk+-3.0 gtk-layer-shell-0) -lm

.PHONY: all debug clean install uninstall

all: release

release:
	$(CC) $(SRC) -o $(APP) $(CFLAGS) $(LDFLAGS)

debug:
	$(CC) $(SRC) -o $(APP) \
		-Wall -Wextra -g -O0 \
		$(shell pkg-config --cflags gtk+-3.0 gtk-layer-shell-0) \
		$(shell pkg-config --libs gtk+-3.0 gtk-layer-shell-0) -lm

install:
	install -Dm755 $(APP) $(DESTDIR)/usr/local/bin/$(APP)

uninstall:
	rm -f $(DESTDIR)/usr/local/bin/$(APP)

clean:
	rm -f $(APP)
