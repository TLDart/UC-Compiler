# UC compiler

Build the compiler and run the alphabet example from the 2020/21 University of
Coimbra assignment.

```sh
make
./uccompiler < examples/alphabet.uc > build/alphabet.ll
lli build/alphabet.ll
```

Expected output is `ABCDEFGHIJKLMNOPQRSTUVWXYZ` with no trailing newline.
If you have Clang instead of `lli`, use `clang build/alphabet.ll -o build/alphabet && ./build/alphabet`.

This branch implements all four milestones in C99. UC supports signed
`char`, `short`, `int`, and `double`, functions, global and local variables,
expressions, `if`/`else`, `while`, and `return`. Programs use `getchar` and
`putchar` for byte input and output. See the [technical report](docs/design.md)
for the grammar, data structures, and LLVM code generation.

## Repository layout

| Directory | Contents |
| --- | --- |
| [src/](src/) | Compiler driver, shared data structures, lexer, parser, semantic checks and LLVM emitter |
| [examples/](examples/) | Runnable UC programs, including [recursion](examples/recursion.uc) and [byte I/O](examples/echo.uc) |
| [tests/](tests/) | Test runner, [fixtures by stage](tests/fixtures/) and comparison with Clang |
| [tools/](tools/) | Run, test and packaging scripts |
| [docs/](docs/) | Compiler design, testing notes and original project report |

Make puts generated files in `build/` and keeps `./uccompiler` at the root.
To rebuild and run one example, use `./tools/run.sh examples/alphabet.uc -s`.

## Tools

| Task | Requirements |
| --- | --- |
| Build | Make, a C99 compiler, Flex and Bison |
| Run LLVM IR | LLVM `lli` or Clang |
| Run tests | Python 3.9+ and `lli` or Clang. Add `llvm-as` for assembly checks |
| Measure coverage | Matching Clang, llvm-profdata and llvm-cov tools |
| Build archives | Python 3.9+ with its standard library |

The build uses `bison -y -d` for the yacc interface. It needs no LLVM libraries.
On macOS, if Homebrew installed a versioned LLVM, add its binaries to your
shell path, for example `export PATH="$(brew --prefix llvm@22)/bin:$PATH"`.

## Inspect each stage

The compiler reads standard input. It writes results and diagnostics to
standard output. Use one option at a time.

| Command | Output |
| --- | --- |
| `./uccompiler -l < examples/alphabet.uc` | Tokens and lexical diagnostics |
| `./uccompiler -t < examples/alphabet.uc` | Diagnostics and the syntax tree |
| `./uccompiler -s < examples/alphabet.uc` | Diagnostics, symbol tables and the typed tree |
| `./uccompiler -e3 < tests/fixtures/cli/diagnostics.uc` | Diagnostics through semantic analysis. Use `-e1` or `-e2` to stop earlier |
| `./uccompiler < examples/recursion.uc` | LLVM IR for valid input, otherwise diagnostics |

An unknown option selects the default mode. Syntax errors suppress the tree.
After a lexical error, `-t` and `-s` still show the tree if parsing succeeds.
The compiler treats source errors as normal diagnostic output. To check a
file in a script, test whether `-e3` produces any output.

## Test and package

```sh
make test
make coverage
make sanitize
make check-packages
```

1. `make test` checks the saved outputs, option behavior, and executable programs.
   When Clang is available, it also compares 600 generated expressions against C99.
2. `make coverage` measures handwritten C lines, functions and branches. It
   also checks every lexer rule and parser production. Open
   `build/coverage/html/index.html` for line counts and missed branches.
3. `make sanitize` runs the same tests with AddressSanitizer and UndefinedBehaviorSanitizer.
4. `make check-packages` builds each milestone in a fresh directory and runs
   all fixtures for the stages it supports.
   Use `make package` to create the archives without running tests.

Packaging renames [lexer.l](src/lexer.l) and [parser.y](src/parser.y) to
`uccompiler.l` and `uccompiler.y` as required by the assignment.
The flat source archives are `dist/1.zip` through `dist/4.zip`.
`dist/uccompiler.zip` is a copy of the final archive. They are reproducible
build outputs for this implementation. The first archive contains only the
scanner. The others include the sources for all stages up to that milestone.

Read the [validation notes](docs/testing.md) for coverage, assumptions, and
two changes to the historical expected results. Run `make clean` to remove
generated C files and compiler binaries.

## Project history

Duarte Dias and [Miguel Rabuge](https://github.com/MikeLrUC) wrote the original
project. The [original Portuguese report](docs/original-report-pt.pdf)
describes that version. This branch contains a new implementation by OpenAI
Codex. It keeps the original test inputs and the [MIT license](LICENSE).
