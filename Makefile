CC ?= cc
CFLAGS ?= -std=c99 -O2 -Wall -Wextra
FLEX = flex
BISON = bison
PYTHON = python3
SOURCES = main.c common.c lex.yy.c y.tab.c semantics.c llvm.c
HEADERS = uc.h y.tab.h

.PHONY: all clean test sanitize package check-packages
all: uccompiler

uccompiler: $(SOURCES) $(HEADERS)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(SOURCES) $(LDFLAGS) -o $@

lex.yy.c: uccompiler.l
	$(FLEX) $<

y.tab.c: uccompiler.y
	$(BISON) -y -d $<

y.tab.h: y.tab.c
	@test -f $@ || $(BISON) -y -d uccompiler.y

test: uccompiler
	$(PYTHON) tests/run.py

sanitize: $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CC) -std=c99 -g -O1 -fno-omit-frame-pointer -fsanitize=address,undefined $(SOURCES) -o build/uc-sanitize
	UBSAN_OPTIONS=halt_on_error=1 $(PYTHON) tests/run.py build/uc-sanitize

package:
	$(PYTHON) tools/package.py

check-packages: package uccompiler
	$(PYTHON) tests/packages.py

clean:
	rm -f uccompiler lex.yy.c y.tab.c y.tab.h y.output build/uc-sanitize
