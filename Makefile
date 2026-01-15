APP1    := dictation-overlay
APP2    := transcribe-overlay
SRC1    := overlay.c
SRC2    := transcribe_overlay.c
CC      := gcc

CFLAGS  := -Wall -Wextra -O2
# Add libpulse-simple and libpulse for the main overlay
CFLAGS  += $(shell pkg-config --cflags gtk+-3.0 gtk-layer-shell-0 libpulse-simple)
LDFLAGS := $(shell pkg-config --libs gtk+-3.0 gtk-layer-shell-0 libpulse-simple) -lm

.PHONY: all debug clean install uninstall

all: $(APP1) $(APP2)

$(APP1): $(SRC1)
	$(CC) $(SRC1) -o $(APP1) $(CFLAGS) $(LDFLAGS)

$(APP2): $(SRC2)
	$(CC) $(SRC2) -o $(APP2) $(CFLAGS) $(LDFLAGS)

debug:
	$(CC) $(SRC1) -o $(APP1) -Wall -Wextra -g -O0 $(CFLAGS) $(LDFLAGS)
	$(CC) $(SRC2) -o $(APP2) -Wall -Wextra -g -O0 $(CFLAGS) $(LDFLAGS)

clean:
	rm -f $(APP1) $(APP2)
