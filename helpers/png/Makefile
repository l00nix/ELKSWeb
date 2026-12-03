CC ?= cc
CFLAGS ?= -O2 -std=c89 -pedantic -Wall -Wextra -Werror
ELKS_CC ?= ia16-elf-gcc
all: pngdecode
pngdecode: pngdecode.c
	$(CC) $(CFLAGS) -o $@ $<
elks: pngdecode.elks
pngdecode.elks: pngdecode.c
	$(ELKS_CC) -melks -march=i8086 -Os -o $@ $<
.PHONY: all elks
