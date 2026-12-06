CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra
LDFLAGS = -static

all: chess.exe

chess.exe: src/main.c
	$(CC) $(CFLAGS) $< $(LDFLAGS) -o $@

clean:
	rm -f chess.exe

.PHONY: all clean
