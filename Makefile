CC      ?= cc
CFLAGS  ?= -O3 -march=native -g
CFLAGS  += -std=c11 -Wall -Wextra -MMD -MP $(shell pkg-config --cflags sdl3 gl)
LDLIBS  += $(shell pkg-config --libs sdl3 gl) -lm

OBJ := $(patsubst src/%.c,build/%.o,$(wildcard src/*.c))

iso_world: $(OBJ)
	$(CC) $(CFLAGS) $(LDFLAGS) -o $@ $^ $(LDLIBS)

build/%.o: src/%.c | build
	$(CC) $(CFLAGS) -c -o $@ $<

build/test_world: tests/test_world.c build/world.o | build
	$(CC) $(CFLAGS) -Isrc -o $@ $^ -lm

build:
	mkdir -p $@

.PHONY: run check clean
run: iso_world
	./iso_world

check: build/test_world
	printf '%s\n' 1 2 3 4 | xargs -P 4 -n 1 ./build/test_world

clean:
	rm -rf build iso_world

-include $(wildcard build/*.d)
