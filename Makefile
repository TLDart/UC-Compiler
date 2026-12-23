CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra
FLEX = flex
BISON = bison
PYTHON = python3
GENERATED = build/lex.yy.c build/y.tab.c build/y.tab.h
SOURCES = src/main.c src/common.c src/semantics.c src/llvm.c $(filter %.c,$(GENERATED))
HEADERS = src/uc.h build/y.tab.h
UNIT_SOURCES = tests/unit.c src/common.c src/semantics.c
SANITIZE_FLAGS = -std=c99 -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined
COVERAGE_FLAGS = -std=c99 -O0 -g -fprofile-instr-generate -fcoverage-mapping
CLANG ?= clang

.PHONY: all clean test sanitize coverage package check-packages
all: uccompiler

uccompiler: $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) $(SOURCES) $(LDFLAGS) -o $@

build:
	mkdir -p $@

build/lex.yy.c: src/lexer.l | build
	$(FLEX) -o $@ $<

build/y.tab.c: src/parser.y | build
	$(BISON) -y -d -o $@ $<

build/y.tab.h: build/y.tab.c
	@test -f $@ || $(BISON) -y -d -o build/y.tab.c src/parser.y

build/unit: $(UNIT_SOURCES) src/uc.h | build
	$(CC) $(CPPFLAGS) -Isrc $(CFLAGS) -UNDEBUG -Dcalloc=test_calloc $(UNIT_SOURCES) $(LDFLAGS) -o $@

test: uccompiler build/unit
	$(PYTHON) tests/run.py ./uccompiler build/unit

sanitize: $(SOURCES) $(HEADERS) $(UNIT_SOURCES)
	$(CC) $(CPPFLAGS) -Isrc $(SANITIZE_FLAGS) $(SOURCES) $(LDFLAGS) -o build/uc-sanitize
	$(CC) $(CPPFLAGS) -Isrc $(SANITIZE_FLAGS) -UNDEBUG -Dcalloc=test_calloc $(UNIT_SOURCES) $(LDFLAGS) -o build/unit-sanitize
	UBSAN_OPTIONS=halt_on_error=1 $(PYTHON) tests/run.py build/uc-sanitize build/unit-sanitize

coverage: $(SOURCES) $(HEADERS) $(UNIT_SOURCES)
	mkdir -p build/coverage
	$(CLANG) -Isrc $(COVERAGE_FLAGS) $(SOURCES) -o build/coverage/uccompiler
	$(CLANG) -Isrc $(COVERAGE_FLAGS) -Dcalloc=test_calloc $(UNIT_SOURCES) -o build/coverage/unit
	$(PYTHON) tools/coverage.py

package:
	$(PYTHON) tools/package.py

check-packages: package uccompiler
	$(PYTHON) tests/packages.py

clean:
	rm -f uccompiler $(GENERATED) build/unit build/uc-sanitize build/unit-sanitize
	rm -rf build/uc-sanitize.dSYM build/unit-sanitize.dSYM build/coverage
