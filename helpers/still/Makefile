CC ?= cc
CFLAGS ?= -O2 -Wall -Wextra -pedantic -std=c89
ELKS_CC ?= ia16-elf-gcc
all: stilldecode
stilldecode: stilldecode.c rgbi.c rgbi.h
	$(CC) $(CFLAGS) -o $@ stilldecode.c rgbi.c
elks: stilldecode.elks
stilldecode.elks: stilldecode.c rgbi.c rgbi.h
	$(ELKS_CC) -melks -march=i8086 -Os -o $@ stilldecode.c rgbi.c
test: stilldecode
	python3 check.py ./stilldecode
.PHONY: all elks test
