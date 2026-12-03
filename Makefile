CC = clang
PYTHON ?= python3
BUILD ?= build
CFLAGS ?= -std=c17 -O2 -g -Wall -Wextra -Wpedantic -Werror
CPPFLAGS = -Iinclude
LDFLAGS ?=

.PHONY: all debug test asan ubsan coverage demo clean
all: $(BUILD)/arena-demo

$(BUILD):
	mkdir -p $@

$(BUILD)/arena-demo: src/main.c src/arena.c include/arena.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) src/main.c src/arena.c $(LDFLAGS) -o $@

$(BUILD)/arena_faults.o: src/arena.c include/arena.h tests/faults.h | $(BUILD)
	$(CC) $(CPPFLAGS) $(CFLAGS) -DP100_FAULT_WRAP -include tests/faults.h -c src/arena.c -o $@

$(BUILD)/test_arena: tests/test_arena.c tests/faults.c tests/faults.h $(BUILD)/arena_faults.o
	$(CC) $(CPPFLAGS) $(CFLAGS) tests/test_arena.c tests/faults.c $(BUILD)/arena_faults.o $(LDFLAGS) -o $@

debug:
	$(MAKE) BUILD=build/debug CFLAGS='-std=c17 -O0 -g3 -Wall -Wextra -Wpedantic -Werror' all

test: $(BUILD)/arena-demo $(BUILD)/test_arena
	$(PYTHON) -c 'import subprocess; subprocess.run(["$(BUILD)/test_arena"], check=True, timeout=30)'
	ARENA_BIN=$(abspath $(BUILD)/arena-demo) $(PYTHON) -m unittest discover -s tests -p 'test_integration.py' -v

asan:
	$(MAKE) BUILD=build/asan CFLAGS='-std=c17 -O1 -g -Wall -Wextra -Wpedantic -Werror -fno-omit-frame-pointer -fsanitize=address' LDFLAGS=-fsanitize=address test

ubsan:
	$(MAKE) BUILD=build/ubsan CFLAGS='-std=c17 -O1 -g -Wall -Wextra -Wpedantic -Werror -fno-omit-frame-pointer -fsanitize=undefined -fno-sanitize-recover=all' LDFLAGS=-fsanitize=undefined test

coverage:
	$(PYTHON) scripts/coverage.py

demo: all
	$(BUILD)/arena-demo --demo

clean:
	rm -rf build
