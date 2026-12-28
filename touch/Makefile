CC ?= aarch64-linux-gnu-gcc
CFLAGS ?= -O2 -Wall -Wextra

all: psyche-fts-touch

psyche-fts-touch: psyche-fts-touch.c
	$(CC) $(CFLAGS) -o $@ $<

clean:
	rm -f psyche-fts-touch

.PHONY: all clean
