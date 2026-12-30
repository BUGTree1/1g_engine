SRC_DIR := ./src
ASSETS_DIR := ./assets
SHADERS_DIR := ./shaders
DEST_DIR := ./out
FILENAME := 1g_engine

CC := gcc
CFLAGS := -Wall -Wextra -O3
LIBS := -lm -lSDL3 -lvulkan

SRCS := $(wildcard $(SRC_DIR)/*.c)
OBJS := $(patsubst $(SRC_DIR)/%.c,$(DEST_DIR)/%.o,$(SRCS))
ASSETS := $(wildcard $(ASSETS_DIR)/*)
ASSETS_OBJS := $(patsubst $(ASSETS_DIR)/%,$(DEST_DIR)/asset_%.o,$(ASSETS))
SHADERS := $(wildcard $(SHADERS_DIR)/*.glsl)
SHADERS_SPIRVS := $(patsubst $(SHADERS_DIR)/%.glsl,$(DEST_DIR)/%.glsl,$(SHADERS))
SHADERS_OBJS := $(patsubst $(SHADERS_DIR)/%.glsl,$(DEST_DIR)/shader_%.o,$(SHADERS))

.PHONY: run build clean

run: build
	$(DEST_DIR)/$(FILENAME)

build: $(DEST_DIR) $(DEST_DIR)/$(FILENAME)

clean:
	rm -rf $(DEST_DIR)

$(DEST_DIR):
	mkdir -p $@

$(DEST_DIR)/$(FILENAME): $(OBJS) $(ASSETS_OBJS) $(SHADERS_SPIRVS) $(SHADERS_OBJS)
	$(CC) $(CFLAGS) $(OBJS) $(ASSETS_OBJS) $(SHADERS_OBJS) -o $@ $(LIBS)

$(DEST_DIR)/%.o: $(SRC_DIR)/%.c
	$(CC) -c $(CFLAGS) $< -o $@

$(DEST_DIR)/asset_%.o: $(ASSETS_DIR)/%
	ld -r -b binary -o $@ $<

$(DEST_DIR)/%.glsl: $(SHADERS_DIR)/%.glsl
	glslangValidator -V -o $@ $<

$(DEST_DIR)/shader_%.o: $(DEST_DIR)/%.glsl
	cd $(DEST_DIR) && ld -r -b binary -o $(notdir $@) $(notdir $<)
