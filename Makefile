CC     ?= cc
CFLAGS := -std=c11 -Wall -Wextra -Wpedantic -Wshadow -Werror=incompatible-pointer-types -Werror=int-conversion -g -fsanitize=address,undefined
SRCS   := $(wildcard src/*.h src/*.c) tools/amalgamate.py LICENSE

.PHONY: all test test-threads fuzz docs-check site clean


FUZZ_ROUNDS ?= 100000

all: df.h

df.h: $(SRCS)
	python3 tools/amalgamate.py

test: df.h tests/test_main.c tests/test_exit.c
	$(CC) $(CFLAGS) -I. tests/test_main.c -o build_test
	./build_test
	$(CC) $(CFLAGS) -I. tests/test_exit.c -o build_exit
	./build_exit

test-threads: df.h tests/test_threads.c
	$(CC) $(CFLAGS) -pthread -I. tests/test_threads.c -o build_threads
	./build_threads

fuzz: df.h tests/fuzz.c
	$(CC) $(CFLAGS) -O1 -I. tests/fuzz.c -o build_fuzz
	./build_fuzz $(FUZZ_ROUNDS)

docs-check: df.h
	python3 site/check_examples.py
	python3 site/check_wording.py

# Preview the website at http://127.0.0.1:3000/ ; it reloads when a page changes.
site: docs-check
	mdbook serve site -p 3000 --open

clean:
	rm -rf build_exit build_exit.dSYM build_test build_test.dSYM build_fuzz build_fuzz.dSYM build_threads build_threads.dSYM
