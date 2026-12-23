CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra
FLEX = flex
BISON = bison
PYTHON = python3
GENERATED = build/lex.yy.c build/y.tab.c build/y.tab.h
SOURCES = src/main.c src/common.c src/semantics.c src/llvm.c $(filter %.c,$(GENERATED))
HEADERS = src/uc.h build/y.tab.h

.PHONY: all clean test sanitize package check-packages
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

test: uccompiler
	$(PYTHON) tests/run.py

sanitize: $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) -Isrc -std=c99 -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined $(SOURCES) $(LDFLAGS) -o build/uc-sanitize
	UBSAN_OPTIONS=halt_on_error=1 $(PYTHON) tests/run.py build/uc-sanitize

package:
	$(PYTHON) tools/package.py

check-packages: package uccompiler
	$(PYTHON) tests/packages.py

clean:
	rm -f uccompiler $(GENERATED) build/uc-sanitize
	rm -rf build/uc-sanitize.dSYM
