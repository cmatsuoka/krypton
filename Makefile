# Makefile for the Krypton library
#
# Targets:
#   all     build libkrypton.a
#   test    build the krypton_test harness
#   check   build and run the unit checks
#   clean   remove the build products
#
# The archive is libkrypton.a (-lkrypton) and the public API prefix is
# krypton_; the internal implementation uses kr55_. See README.md.

CC      ?= cc
AR      ?= ar
RANLIB  ?= ranlib
OPT     ?= -Os
HOT_OPT ?= -O2

CSTD     := -std=c99
WARN     := -Wall -Wextra -Werror
INCLUDES := -Iinclude -Isrc
CFLAGS   ?=

# The library must not use floating point anywhere. Ask the compiler to prove
# it where the warnings are available.
FLOAT_WARN := $(shell $(CC) -Wfloat-conversion -Wdouble-promotion -Werror \
	-E -x c /dev/null >/dev/null 2>&1 && echo "-Wfloat-conversion -Wdouble-promotion")

# The library is plain C with no exceptions or backtraces. Drop the unwind
# tables unless the compiler does not know the flags.
NO_UNWIND := $(shell $(CC) -fno-asynchronous-unwind-tables -fno-unwind-tables \
	-Werror -E -x c /dev/null >/dev/null 2>&1 && \
	echo "-fno-asynchronous-unwind-tables -fno-unwind-tables")

BASE_CFLAGS      := $(CSTD) $(WARN) $(OPT) $(FLOAT_WARN) $(NO_UNWIND) $(INCLUDES) $(CFLAGS) -MMD -MP
BASE_TEST_CFLAGS := $(CSTD) $(WARN) $(OPT) $(NO_UNWIND) $(INCLUDES) $(CFLAGS) -MMD -MP

LIB_CFLAGS  := $(BASE_CFLAGS)
TEST_CFLAGS := $(BASE_TEST_CFLAGS)

BUILD := build

LIB_SRCS  := $(wildcard src/*.c)
TEST_SRCS := $(wildcard test/*.c)
LIB_OBJS  := $(patsubst src/%.c,$(BUILD)/src/%.o,$(LIB_SRCS))
TEST_OBJS := $(patsubst test/%.c,$(BUILD)/test/%.o,$(TEST_SRCS))

# Per-sample audio path: build these at -O2 regardless of the size-first
# default. Later phases add the voice and engine sources here.
HOT_SRCS := src/kr55.c src/kr55_dsp.c src/kr55_buses.c src/kr55_voice.c src/kr55_engines.c src/kr55_mixer.c src/kr55_pattern.c
HOT_OBJS := $(patsubst src/%.c,$(BUILD)/src/%.o,$(HOT_SRCS))

$(HOT_OBJS): EXTRA_OPT := $(HOT_OPT)

LIB  := libkrypton.a
TEST := krypton_test

.PHONY: all test check clean

all: $(LIB)

test: $(TEST)

$(LIB): $(LIB_OBJS)
	$(AR) rcs $@ $^
	$(RANLIB) $@

$(TEST): $(TEST_OBJS) $(LIB)
	$(CC) $(TEST_CFLAGS) -o $@ $(TEST_OBJS) -L. -lkrypton -lm

$(BUILD)/src/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(CC) $(LIB_CFLAGS) $(EXTRA_OPT) -c -o $@ $<

$(BUILD)/test/%.o: test/%.c
	@mkdir -p $(dir $@)
	$(CC) $(TEST_CFLAGS) -c -o $@ $<

check: $(TEST)
	@mkdir -p $(BUILD)
	./$(TEST) --init
	./$(TEST) --sine
	./$(TEST) --gain
	./$(TEST) --ring
	./$(TEST) --cowbell-src
	./$(TEST) --noise
	./$(TEST) --shaper
	./$(TEST) --env
	./$(TEST) --gate
	./$(TEST) --body
	./$(TEST) --instruments $(BUILD)
	./$(TEST) --hats
	./$(TEST) --mixer
	./$(TEST) --silence $(BUILD)/silence.wav
	./$(TEST) --rhythm $(BUILD)/rumba.wav
	./$(TEST) --intro-fill $(BUILD)/rumba-intro-fill.wav
	./$(TEST) --panel
	./$(TEST) --rhythms

clean:
	rm -rf $(BUILD) $(LIB) $(TEST)

-include $(LIB_OBJS:.o=.d) $(TEST_OBJS:.o=.d)
