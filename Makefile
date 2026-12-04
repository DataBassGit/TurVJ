# TurVJ build. Native build on the device (aarch64 Debian) or any Linux host.
#
#   make            build build/turvj
#   make test       build and run the unit tests (pure C, no GPU needed)
#   make lint       cppcheck + clang-format check (if installed)
#   make check      test + lint + a warning-free build: what CI runs
#   make install    install binary, launcher, shaders and desktop icon (device)
#   make clean

CC      ?= cc
PKGS     = sdl2 glesv2 libavformat libavcodec libavdevice libavutil libswscale freetype2 alsa
CSTD     = -std=c11 -D_POSIX_C_SOURCE=200809L -D_DEFAULT_SOURCE
WARN     = -Wall -Wextra -Wshadow -Wconversion -Wno-sign-conversion -Wstrict-prototypes -Wmissing-prototypes
OPT     ?= -O2 -g
CFLAGS  += $(CSTD) $(WARN) $(OPT) $(WERROR)
APP_CFLAGS = $(CFLAGS) $(shell pkg-config --cflags $(PKGS))
APP_LIBS   = $(shell pkg-config --libs $(PKGS)) -lpthread -lm

CORE_SRC = $(wildcard src/core/*.c)
APP_SRC  = src/main.c $(wildcard src/app/*.c) $(wildcard src/gfx/*.c) $(wildcard src/video/*.c)
TEST_SRC = $(wildcard tests/test_*.c)

CORE_OBJ = $(CORE_SRC:%.c=build/%.o)
APP_OBJ  = $(APP_SRC:%.c=build/%.o)
TEST_BIN = $(TEST_SRC:tests/%.c=build/tests/%)

all: build/turvj

build/turvj: $(CORE_OBJ) $(APP_OBJ)
	$(CC) -o $@ $^ $(APP_LIBS)

# Core objects are compiled without any library flags: they must stay pure C.
build/src/core/%.o: src/core/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

build/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(APP_CFLAGS) -MMD -MP -c $< -o $@

build/tests/%: tests/%.c $(CORE_OBJ)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -Isrc -o $@ $^ -lm

test: $(TEST_BIN)
	@fail=0; for t in $(TEST_BIN); do echo "== $$t"; $$t || fail=1; done; exit $$fail

lint:
	@if command -v cppcheck >/dev/null; then \
	  cppcheck --quiet --error-exitcode=1 --enable=warning,performance,portability \
	    --inline-suppr --suppress=missingIncludeSystem --suppress=normalCheckLevelMaxBranches \
	    -Isrc src tests; \
	else echo "cppcheck not installed, skipped"; fi
	@if command -v clang-format >/dev/null; then \
	  clang-format --dry-run --Werror $(wildcard src/*.c src/*/*.c src/*/*.h tests/*.c tests/*.h); \
	else echo "clang-format not installed, skipped"; fi

format:
	clang-format -i $(wildcard src/*.c src/*/*.c src/*/*.h tests/*.c tests/*.h)

# Sequential on purpose: 'clean' must not race the build under -j.
check:
	$(MAKE) clean
	$(MAKE) WERROR=-Werror all test
	$(MAKE) lint

# Device only. Adds files, replaces nothing that TurVJ did not install itself.
install: build/turvj
	sudo install -d /opt/turvj
	sudo install -m755 build/turvj /opt/turvj/turvj
	sudo install -m755 tools/device/turvj /usr/local/bin/turvj
	sudo install -m440 tools/device/turvj-wifi.sudoers /etc/sudoers.d/turvj-wifi
	[ -e /usr/local/bin/gamepad-direct ] || sudo install -m755 tools/device/gamepad-direct /usr/local/bin/gamepad-direct
	[ -e /usr/local/bin/gamepad-volume ] || sudo install -m755 tools/device/gamepad-volume /usr/local/bin/gamepad-volume
	sudo install -d /opt/turvj/shaders/sources /opt/turvj/shaders/effects
	sudo install -m644 shaders/sources/*.frag /opt/turvj/shaders/sources/
	sudo install -m644 shaders/effects/*.frag /opt/turvj/shaders/effects/
	sudo install -d /opt/turvj/web
	sudo install -m644 web/index.html /opt/turvj/web/index.html
	sudo install -m644 tools/device/turvj-icon.png /opt/turvj/turvj-icon.png
	install -d $(HOME)/Desktop $(HOME)/TurVJ/clips
	install -m644 tools/device/TurVJ.desktop $(HOME)/Desktop/TurVJ.desktop

clean:
	rm -rf build

-include $(CORE_OBJ:.o=.d) $(APP_OBJ:.o=.d)

.PHONY: all test lint format check install clean
