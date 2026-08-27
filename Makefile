CC ?= cc
CPPFLAGS ?=
CFLAGS ?= -std=c17 -O2 -g
WARNINGS = -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror
LDFLAGS ?=
PREFIX ?= /usr/local
DESTDIR ?=
BUILD_DIR = build
BIN = $(BUILD_DIR)/ioburst
COVERAGE_DIR = $(BUILD_DIR)/coverage

.PHONY: all test sanitize coverage install

all: $(BIN)

$(BIN): src/ioburst.c | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(WARNINGS) $< $(LDFLAGS) -o $@

$(BUILD_DIR):
	mkdir -p $@

test: $(BIN)
	python3 tests/test_ioburst.py $(BIN)

sanitize: | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) -std=c17 -g3 -O1 $(WARNINGS) -fsanitize=address,undefined -fno-omit-frame-pointer src/ioburst.c $(LDFLAGS) -o $(BUILD_DIR)/ioburst-sanitize
	ASAN_OPTIONS=detect_leaks=0 python3 tests/test_ioburst.py $(BUILD_DIR)/ioburst-sanitize

coverage:
	mkdir -p $(COVERAGE_DIR)
	$(CC) $(CPPFLAGS) -std=c17 -O0 -g $(WARNINGS) --coverage src/ioburst.c $(LDFLAGS) -o $(COVERAGE_DIR)/ioburst
	python3 tests/test_ioburst.py $(COVERAGE_DIR)/ioburst
	cd $(COVERAGE_DIR) && gcov --json-format -b -o . ../../src/ioburst.c
	python3 scripts/check_coverage.py $(COVERAGE_DIR)/ioburst.gcov.json.gz --line-threshold 85 --branch-threshold 60

install: $(BIN)
	install -Dm755 $(BIN) $(DESTDIR)$(PREFIX)/bin/ioburst
