# make            engine library and all examples
# make run        start an example: make run GAME=islands
# make check      all tests
# Every examples/NAME.c becomes the program build/NAME.
CC      ?= cc
CFLAGS  ?= -O3 -march=native -g
GAME    ?= islands
B       ?= build
ALL     := -std=c11 -Wall -Wextra -MMD -MP -Iinclude $(CFLAGS) $(shell pkg-config --cflags sdl3 gl)
LIBS    := $(shell pkg-config --libs sdl3 gl) -lm

OBJ   := $(patsubst src/%.c,$(B)/obj/%.o,$(wildcard src/*.c))
GAMES := $(patsubst examples/%.c,$(B)/%,$(wildcard examples/*.c))

all: $(B)/libiso.a $(GAMES)

$(B)/libiso.a: $(OBJ)
	rm -f $@
	$(AR) rcs $@ $^

$(B)/obj/%.o: src/%.c
	@mkdir -p $(@D)
	$(CC) $(ALL) -c -o $@ $<

$(B)/%: examples/%.c $(B)/libiso.a
	$(CC) $(ALL) -o $@ $< $(B)/libiso.a $(LDFLAGS) $(LIBS)

$(B)/test_%: tests/test_%.c $(B)/libiso.a
	$(CC) $(ALL) -Isrc -o $@ $< $(B)/libiso.a $(LDFLAGS) $(LIBS)

run: $(B)/$(GAME)
	./$(B)/$(GAME)

SEEDS := check-1 check-2 check-3 check-4
.PHONY: all run check check-engine $(SEEDS) clean
check:
	@$(MAKE) --no-print-directory -j4 $(SEEDS) check-engine

$(SEEDS): check-%: $(B)/test_world
	./$(B)/test_world $*

check-engine: $(B)/test_engine
	ISO_FRAMES=100000 ./$(B)/test_engine $(B)

clean:
	rm -rf build iso_world

-include $(wildcard $(B)/*.d $(B)/obj/*.d)
