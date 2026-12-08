CC     ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Werror=incompatible-pointer-types -Werror=int-conversion -g -fsanitize=address,undefined
SRCS   := $(wildcard src/*.h src/*.c) tools/amalgamate.py LICENSE

.PHONY: all test clean

all: df.h

df.h: $(SRCS)
	python3 tools/amalgamate.py

test: df.h tests/test_main.c
	$(CC) $(CFLAGS) -I. tests/test_main.c -o build_test
	./build_test

clean:
	rm -rf build_test build_test.dSYM
