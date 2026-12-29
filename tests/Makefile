# Test Makefile for Astonia Client
# Compiles and runs unit tests without external test frameworks

# Detect platform
UNAME_S := $(shell uname -s 2>/dev/null)
ifeq ($(UNAME_S),Linux)
    PLATFORM := linux
else ifeq ($(UNAME_S),Darwin)
    PLATFORM := macos
else
    PLATFORM := windows
endif

CC = clang
CFLAGS = -O2 -g -Wall -Wextra -Wpedantic -Wno-unused-parameter -Wno-unused-function
CFLAGS += -DUNIT_TEST -DDEVELOPER
CFLAGS += -I../src -I../include
CFLAGS += $(shell pkg-config --cflags sdl3)

# Platform-specific SDL linking
ifeq ($(PLATFORM),windows)
    LDFLAGS = -lmingw32 -lSDL3 -lSDL3_mixer -lz -lpng -lzip -lmimalloc
else
    LDFLAGS = $(shell pkg-config --libs sdl3)
    LDFLAGS += -lSDL3_mixer -lz -lpng -lzip -lm -lmimalloc
endif

# SDL source files needed for testing
# Note: We use REAL I/O (sdl_image.c included) and only stub GPU operations
SDL_SRCS = ../src/sdl/sdl_test.c \
           ../src/sdl/sdl_core.c \
           ../src/sdl/sdl_texture.c \
           ../src/sdl/sdl_image.c \
           ../src/sdl/sdl_effects.c \
           ../src/sdl/sdl_draw.c

# Helper source files
HELPER_SRCS = ../src/game/memory.c \
              ../src/helper/helper.c \
              test_stubs.c

# Platform-specific memory implementation
ifeq ($(PLATFORM),linux)
    HELPER_SRCS += ../src/game/memory_linux.c
else ifeq ($(PLATFORM),macos)
    HELPER_SRCS += ../src/game/memory_macos.c
else
    HELPER_SRCS += ../src/game/memory_windows.c
endif

ALL_SRCS = $(SDL_SRCS) $(HELPER_SRCS)

# Output directory
BIN_DIR = ../bin

# Test executables
TEST_SERIALIZED = $(BIN_DIR)/test_serialized
TEST_CONCURRENT = $(BIN_DIR)/test_concurrent
TEST_HASH_DIAG = $(BIN_DIR)/test_hash_distribution
TEST_RENDER_PRIMS = $(BIN_DIR)/test_render_primitives
TEST_SPRITE_CONFIG = $(BIN_DIR)/test_sprite_config
TEST_WASD = $(BIN_DIR)/test_wasd
TEST_ACTIONBAR = $(BIN_DIR)/test_actionbar
TEST_INTENT = $(BIN_DIR)/test_intent

TEST_HITCHANCE = $(BIN_DIR)/test_hitchance

TEST_ITEMIMPACT = $(BIN_DIR)/test_itemimpact

TEST_AREACHANGE = $(BIN_DIR)/test_areachange

TEST_MODEL3D = $(BIN_DIR)/test_model3d
TEST_PRECONNECT = $(BIN_DIR)/test_preconnect

all: $(TEST_SERIALIZED) $(TEST_CONCURRENT) $(TEST_HASH_DIAG) $(TEST_RENDER_PRIMS) $(TEST_SPRITE_CONFIG) $(TEST_WASD) $(TEST_ACTIONBAR) $(TEST_INTENT) $(TEST_HITCHANCE) $(TEST_ITEMIMPACT) $(TEST_AREACHANGE) $(TEST_MODEL3D) $(TEST_PRECONNECT)
test: run

$(TEST_SERIALIZED): test_texture_cache.c $(ALL_SRCS)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_CONCURRENT): test_texture_workers.c $(ALL_SRCS)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_HASH_DIAG): test_hash_distribution.c $(ALL_SRCS)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TEST_RENDER_PRIMS): test_render_primitives.c $(ALL_SRCS)
	@mkdir -p $(BIN_DIR)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

# Sprite config test (no SDL dependencies, self-contained stubs)
SPRITE_CONFIG_SRCS = ../src/game/sprite_config.c ../src/lib/cjson/cJSON.c

$(TEST_SPRITE_CONFIG): test_sprite_config.c $(SPRITE_CONFIG_SRCS)
	@mkdir -p $(BIN_DIR)
	$(CC) -O2 -g -Wall -Wextra -Wpedantic -Wno-unused-parameter -DUNIT_TEST -I../src $^ -o $@

# WASD movement logic (no SDL)
$(TEST_WASD): test_wasd.c ../src/gui/wasd.c
	@mkdir -p $(BIN_DIR)
	$(CC) -O2 -g -Wall -Wextra -Wpedantic -I../src $^ -o $@

test_wasd: $(TEST_WASD)
	cd .. && ./bin/test_wasd

# Action bar model (no SDL)
$(TEST_ACTIONBAR): test_actionbar.c ../src/gui/actionbar.c
	@mkdir -p $(BIN_DIR)
	$(CC) -O2 -g -Wall -Wextra -Wpedantic -I../src $^ -o $@

test_actionbar: $(TEST_ACTIONBAR)
	cd .. && ./bin/test_actionbar

# Enemy intent list (no SDL)
$(TEST_INTENT): test_intent.c ../src/client/intent.c
	@mkdir -p $(BIN_DIR)
	$(CC) -O2 -g -Wall -Wextra -Wpedantic -I../src $^ -o $@

test_intent: $(TEST_INTENT)
	cd .. && ./bin/test_intent

# Hit chance label (no SDL)
$(TEST_HITCHANCE): test_hitchance.c ../src/gui/hitchance.c
	@mkdir -p $(BIN_DIR)
	$(CC) -O2 -g -Wall -Wextra -Wpedantic -I../src $^ -o $@

test_hitchance: $(TEST_HITCHANCE)
	cd .. && ./bin/test_hitchance

# Item-impact tooltip block (no SDL)
$(TEST_ITEMIMPACT): test_itemimpact.c ../src/gui/itemimpact.c
	@mkdir -p $(BIN_DIR)
	$(CC) -O2 -g -Wall -Wextra -Wpedantic -I../src $^ -o $@

test_itemimpact: $(TEST_ITEMIMPACT)
	cd .. && ./bin/test_itemimpact

# Smooth area transitions (no SDL)
$(TEST_AREACHANGE): test_areachange.c ../src/client/areachange.c
	@mkdir -p $(BIN_DIR)
	$(CC) -O2 -g -Wall -Wextra -Wpedantic -I../src $^ -o $@

test_areachange: $(TEST_AREACHANGE)
	cd .. && ./bin/test_areachange

# 3D model core: format, skinning, projection, facing (no SDL)
$(TEST_MODEL3D): test_model3d.c ../src/game/model3d.c
	@mkdir -p $(BIN_DIR)
	$(CC) -O2 -g -Wall -Wextra -Wpedantic -I../src $^ -o $@ -lm

test_model3d: $(TEST_MODEL3D)
	cd .. && ./bin/test_model3d
# Area pre-connect: messages, view stream, take-over decision (no SDL)
$(TEST_PRECONNECT): test_preconnect.c ../src/client/preconnect_view.c
	@mkdir -p $(BIN_DIR)
	$(CC) -O2 -g -Wall -Wextra -Wpedantic -I../src $^ -o $@

test_preconnect: $(TEST_PRECONNECT)
	cd .. && ./bin/test_preconnect

# Run serialized tests (single-threaded cache tests)
test_serialized: $(TEST_SERIALIZED)
	@echo ""
	@echo "==============================================="
	@echo "Running serialized tests (single-threaded)..."
	@echo "==============================================="
	cd .. && ./bin/test_serialized

# Run concurrent tests (multi-threaded worker tests)
test_concurrent: $(TEST_CONCURRENT)
	@echo ""
	@echo "==============================================="
	@echo "Running concurrent tests (multi-threaded)..."
	@echo "==============================================="
	cd .. && ./bin/test_concurrent

# Run hash distribution diagnostic (separate from main test suite)
test_hash_diag: $(TEST_HASH_DIAG)
	@echo ""
	@echo "==============================================="
	@echo "Running hash distribution diagnostics..."
	@echo "==============================================="
	cd .. && ./bin/test_hash_distribution

# Run render primitives tests
test_render_prims: $(TEST_RENDER_PRIMS)
	@echo ""
	@echo "==============================================="
	@echo "Running render primitives tests..."
	@echo "==============================================="
	cd .. && ./bin/test_render_primitives

# Run sprite config tests
test_sprite_config: $(TEST_SPRITE_CONFIG)
	@echo ""
	@echo "==============================================="
	@echo "Running sprite config tests..."
	@echo "==============================================="
	cd .. && ./bin/test_sprite_config

# Run all tests in sequence
run: test_serialized test_concurrent test_hash_diag test_render_prims test_sprite_config test_wasd test_actionbar test_intent test_hitchance test_itemimpact test_areachange test_model3d test_preconnect
	@echo ""
	@echo "==============================================="
	@echo "All tests passed!"
	@echo "==============================================="

clean:
	rm -f $(TEST_SERIALIZED) $(TEST_CONCURRENT) $(TEST_HASH_DIAG) $(TEST_RENDER_PRIMS) $(TEST_SPRITE_CONFIG) *.o

.PHONY: all clean run test_serialized test_concurrent test_render_prims test_sprite_config
