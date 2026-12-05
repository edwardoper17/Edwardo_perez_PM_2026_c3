CC ?= gcc
NCURSES_PREFIX ?= C:/msys64/mingw64
CFLAGS ?= -std=c11 -O2 -Wall -Wextra
CPPFLAGS = -DNCURSES_STATIC -I$(NCURSES_PREFIX)/include/ncursesw
LDFLAGS = -static -L$(NCURSES_PREFIX)/lib
LDLIBS = -lncursesw

all: pong.exe

pong.exe: src/main.c
	$(CC) $(CFLAGS) $(CPPFLAGS) $< $(LDFLAGS) $(LDLIBS) -o $@

clean:
	rm -f pong.exe

.PHONY: all clean
