CXX ?= g++
PKG_CONFIG ?= pkg-config
CXXFLAGS ?= -O2
# GCC otherwise emits STB_GNU_UNIQUE symbols that can pin a dlopened DSO.
PLUGIN_CXXFLAGS ?= -fno-gnu-unique
WARN := -Wall -Wextra -Wpedantic
GEOMETRY := src/geometry.cpp
TEST_SOURCES := $(GEOMETRY) tests/geometry.cpp
PLUGIN := build/hypr-ultrawide.so
# Treat dependency headers as system headers while enabling warnings in our code.
HYPR_CFLAGS = $(shell $(PKG_CONFIG) --cflags hyprland | sed 's/-I/-isystem /g')

.PHONY: all test sanitize clean
all: $(PLUGIN)

$(PLUGIN): src/plugin.cpp $(GEOMETRY) src/geometry.hpp Makefile | build
	$(PKG_CONFIG) --exact-version=0.57.2 hyprland
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(WARN) $(PLUGIN_CXXFLAGS) -std=c++26 -fPIC -shared -Wl,-z,now $(HYPR_CFLAGS) $(LDFLAGS) src/plugin.cpp $(GEOMETRY) -o $@

build:
	mkdir -p $@

build/geometry-test: $(TEST_SOURCES) src/geometry.hpp Makefile | build
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) $(WARN) -Werror -std=c++20 -Isrc $(TEST_SOURCES) $(LDFLAGS) -o $@

test: build/geometry-test
	./build/geometry-test

build/geometry-sanitize: $(TEST_SOURCES) src/geometry.hpp Makefile | build
	$(CXX) $(CPPFLAGS) -O1 -g $(WARN) -Werror -std=c++20 -Isrc -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer $(TEST_SOURCES) $(LDFLAGS) -o $@

sanitize: build/geometry-sanitize
	./build/geometry-sanitize

clean:
	rm -rf build

# Test client only. The plugin and standalone geometry suite do not use it.
build/virtual-pointer: tests/pointer/client.c tests/pointer/wlr-virtual-pointer-unstable-v1.xml | build
	wayland-scanner client-header $(word 2,$^) build/virtual-pointer.h
	wayland-scanner private-code $(word 2,$^) build/virtual-pointer-protocol.c
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARN) -Werror -Ibuild $< build/virtual-pointer-protocol.c $(shell $(PKG_CONFIG) --cflags --libs wayland-client) -o $@
