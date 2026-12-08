FOUNDATION ?= foundationc
FOUNDATION_SELFHOST ?= foundationc-selfhost
CLANG ?= clang
OBJCOPY ?= llvm-objcopy
BUILD_DIR ?= build
PREFIX ?= /usr/local

daemon_sdk = $(BUILD_DIR)/daemon-sdk
client_sdk = $(BUILD_DIR)/client-sdk
firmware_sdk = $(BUILD_DIR)/firmware-sdk
daemon_archive = $(daemon_sdk)/lib/libsinty_matrix_daemon.a
client_archive = $(client_sdk)/lib/libsinty_matrix_ctl.a
firmware_archive = $(firmware_sdk)/lib/libsinty_matrix_firmware.a
board = uno-q

protocol_sources = proto/foundation.package proto/foundation.lock $(wildcard proto/src/*.fn)
daemon_sources = daemon/foundation.package daemon/foundation.lock \
	$(wildcard daemon/src/*.fn daemon/native/*.c daemon/native/*.h)
client_sources = ctl/foundation.package ctl/foundation.lock $(wildcard ctl/src/*.fn)
firmware_sources = $(board)/foundation.package $(board)/foundation.freestanding.lock $(wildcard $(board)/src/*.fn)
board_sources = $(wildcard $(board)/native/*.c $(board)/native/*.h) $(board)/link.ld $(board)/build-image.sh

.PHONY: all install firmware test

all: $(BUILD_DIR)/sinty-matrixd $(BUILD_DIR)/sinty-matrixctl $(BUILD_DIR)/uno-q.bin

firmware: $(BUILD_DIR)/uno-q.bin

$(BUILD_DIR):
	mkdir -p "$@"

$(daemon_archive) $(daemon_sdk)/include/sinty_matrix_daemon.h &: $(daemon_sources) $(protocol_sources) | $(BUILD_DIR)
	FOUNDATION_C_COMPILER="$(CC)" FOUNDATION_ARCHIVER="$(AR)" \
		"$(FOUNDATION_SELFHOST)" build-library "$(abspath daemon)" -o "$(daemon_sdk)" --kind static --backend c

$(client_archive) $(client_sdk)/include/sinty_matrix_ctl.h &: $(client_sources) $(protocol_sources) | $(BUILD_DIR)
	FOUNDATION_C_COMPILER="$(CC)" FOUNDATION_ARCHIVER="$(AR)" \
		"$(FOUNDATION_SELFHOST)" build-library "$(abspath ctl)" -o "$(client_sdk)" --kind static --backend c

$(firmware_archive) $(firmware_sdk)/include/sinty_matrix_firmware.h &: $(firmware_sources) $(protocol_sources) Makefile | $(BUILD_DIR)
	set -e; work=$$(mktemp -d "$(abspath $(BUILD_DIR))/firmware-project.XXXXXX"); \
	trap 'rm -r -- "$$work"' EXIT; \
	mkdir -p "$$work/uno-q/src" "$$work/proto/src"; \
	cp $(board)/foundation.package "$$work/uno-q/"; \
	cp $(board)/foundation.freestanding.lock "$$work/uno-q/foundation.lock"; \
	cp $(board)/src/*.fn "$$work/uno-q/src/"; \
	cp proto/foundation.package proto/foundation.lock "$$work/proto/"; \
	cp proto/src/*.fn "$$work/proto/src/"; \
	"$(FOUNDATION)" build-library "$$work/uno-q" -o "$(firmware_sdk)" --kind static \
		--target freestanding --triple thumbv8m.main-none-eabi --cpu cortex-m33 --cc "$(CLANG)" --backend c

$(BUILD_DIR)/sinty-matrixd: daemon/native/main.c $(daemon_archive) $(daemon_sdk)/include/sinty_matrix_daemon.h $(board)/native/version.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 -I"$(daemon_sdk)/include" $(LDFLAGS) \
		-o "$@" "$<" "$(daemon_archive)" $(LDLIBS)

$(BUILD_DIR)/sinty-matrixctl: ctl/native/client.c $(client_archive) $(client_sdk)/include/sinty_matrix_ctl.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -std=c11 -I"$(client_sdk)/include" $(LDFLAGS) \
		-o "$@" "$<" "$(client_archive)" $(LDLIBS)

$(BUILD_DIR)/uno-q.bin: $(firmware_archive) $(firmware_sdk)/include/sinty_matrix_firmware.h $(board_sources)
	CLANG="$(CLANG)" OBJCOPY="$(OBJCOPY)" sh "$(board)/build-image.sh" "$(firmware_archive)" "$@"

install: all
	install -D -m 0755 "$(BUILD_DIR)/sinty-matrixd" "$(DESTDIR)$(PREFIX)/libexec/sinty-matrixd"
	install -D -m 0755 "$(BUILD_DIR)/sinty-matrixctl" "$(DESTDIR)$(PREFIX)/bin/sinty-matrixctl"
	install -D -m 0644 "$(BUILD_DIR)/uno-q.bin" "$(DESTDIR)$(PREFIX)/share/sinty-matrix/uno-q.bin"

test: $(BUILD_DIR)/test-daemon $(BUILD_DIR)/test-gpio $(BUILD_DIR)/test-simulator
	"$(BUILD_DIR)/test-daemon"
	"$(BUILD_DIR)/test-gpio"
	"$(BUILD_DIR)/test-simulator"

$(BUILD_DIR)/test-gpio: tests/native/gpio.c $(daemon_archive) $(daemon_sdk)/include/sinty_matrix_daemon.h daemon/native/swd.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG -std=c11 -I"$(daemon_sdk)/include" -Idaemon/native $(LDFLAGS) \
		-Wl,--wrap=ioctl -o "$@" "$<" "$(daemon_archive)" $(LDLIBS)

$(BUILD_DIR)/test-%: tests/native/%.c $(daemon_archive) $(daemon_sdk)/include/sinty_matrix_daemon.h daemon/native/swd.h
	$(CC) $(CPPFLAGS) $(CFLAGS) -UNDEBUG -std=c11 -I"$(daemon_sdk)/include" -Idaemon/native $(LDFLAGS) \
		-o "$@" "$<" "$(daemon_archive)" $(LDLIBS)
