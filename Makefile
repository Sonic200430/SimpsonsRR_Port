CC ?= cc
PYTHON ?= python3
CFLAGS ?= -O2 -std=c11 -Wall -Wextra -Werror
CPPFLAGS ?= -Iinclude
BUILD := build

SRC := src/rr_xbe.c src/rr_scan.c src/rr_report.c src/main.c
HDR := include/rr_xbe.h include/rr_scan.h include/rr_report.h

all: host

host: $(BUILD)/rr_boot

$(BUILD)/rr_boot: $(SRC) $(HDR)
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ $(SRC)

$(BUILD)/test_xbe: tests/test_xbe.c src/rr_xbe.c include/rr_xbe.h
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) $(CPPFLAGS) -o $@ tests/test_xbe.c src/rr_xbe.c

asan-test:
	@mkdir -p $(BUILD)
	$(CC) $(CFLAGS) -fsanitize=address,undefined -fno-omit-frame-pointer \
		$(CPPFLAGS) -o $(BUILD)/test_xbe_asan tests/test_xbe.c src/rr_xbe.c
	$(BUILD)/test_xbe_asan

test: $(BUILD)/rr_boot $(BUILD)/test_xbe
	$(BUILD)/test_xbe
	$(PYTHON) tests/test_cli.py
	$(MAKE) asan-test

ps5:
	@test -n "$(PS5_PAYLOAD_SDK)" || (echo "PS5_PAYLOAD_SDK is not set. Run scripts/setup_ps5_sdk.sh first." >&2; exit 2)
	$(MAKE) -f Makefile.ps5 PS5_PAYLOAD_SDK="$(PS5_PAYLOAD_SDK)"

deploy: ps5
	scripts/deploy.sh $(BUILD)/rr_boot.elf "$(PS5_HOST)" "$(PS5_PORT)"

clean:
	rm -rf $(BUILD)

.PHONY: all host test asan-test ps5 deploy clean
