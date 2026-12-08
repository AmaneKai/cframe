CC     ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Werror=incompatible-pointer-types -Werror=int-conversion -g -fsanitize=address,undefined
SRCS   := $(wildcard src/*.h src/*.c) tools/amalgamate.py LICENSE

.PHONY: all test fuzz clean

FUZZ_ROUNDS ?= 100000

all: df.h

df.h: $(SRCS)
	python3 tools/amalgamate.py

test: df.h tests/test_main.c
	$(CC) $(CFLAGS) -I. tests/test_main.c -o build_test
	./build_test

fuzz: df.h tests/fuzz.c
	$(CC) $(CFLAGS) -O1 -I. tests/fuzz.c -o build_fuzz
	./build_fuzz $(FUZZ_ROUNDS)

clean:
	rm -rf build_test build_test.dSYM build_fuzz build_fuzz.dSYM
