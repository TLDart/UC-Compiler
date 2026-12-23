# UC compiler

Build the compiler and run the alphabet example from the 2020/21 University of
Coimbra assignment.

```sh
make
./uccompiler < case_tests/first.c > build-first.ll
lli build-first.ll
```

Expected output is `ABCDEFGHIJKLMNOPQRSTUVWXYZ` with no trailing newline.
If you have Clang instead of `lli`, use `clang build-first.ll -o first && ./first`.

This branch implements all four milestones in C99. UC supports signed
`char`, `short`, `int`, and `double`, functions, global and local variables,
expressions, `if`/`else`, `while`, and `return`. Programs use `getchar` and
`putchar` for byte input and output. See the [technical report](docs/REPORT.md)
for the grammar, data structures, and LLVM code generation.

## Tools

| Task | Requirements |
| --- | --- |
| Build | Make, a C99 compiler, Flex and Bison |
| Run LLVM IR | LLVM `lli` or Clang |
| Run tests | Python 3.9+ and `lli` or Clang. Add `llvm-as` for assembly checks |
| Build archives | Python 3.9+ with its standard library |

The build uses `bison -y -d` for the yacc interface. It needs no LLVM libraries.
On macOS, if Homebrew installed a versioned LLVM, add its binaries to your
shell path, for example `export PATH="$(brew --prefix llvm@22)/bin:$PATH"`.

## Inspect each stage

The compiler reads standard input. It writes results and diagnostics to
standard output. Use one option at a time.

| Command | Output |
| --- | --- |
| `./uccompiler -l < case_tests/first.c` | Tokens and lexical diagnostics |
| `./uccompiler -t < casetests2/first.c` | Diagnostics and the syntax tree |
| `./uccompiler -s < casetests3/first.c` | Diagnostics, symbol tables and the typed tree |
| `./uccompiler -e3 < tests/programs/errors.uc` | Diagnostics through semantic analysis. Use `-e1` or `-e2` to stop earlier |
| `./uccompiler < tests/programs/functions.uc` | LLVM IR for valid input, otherwise diagnostics |

An unknown option selects the default mode. Syntax errors suppress the tree.
After a lexical error, `-t` and `-s` still show the tree if parsing succeeds.
The compiler treats source errors as normal diagnostic output. To check a
file in a script, test whether `-e3` produces any output.

## Test and package

```sh
make test
make sanitize
make check-packages
```

1. `make test` checks the saved outputs, option behavior, and executable programs.
   When Clang is available, it also compares 600 generated expressions against C99.
2. `make sanitize` runs the same tests with AddressSanitizer and UndefinedBehaviorSanitizer.
3. `make check-packages` builds and runs each milestone in a fresh directory.
   Use `make package` to create the archives without running tests.

The flat source archives are `dist/1.zip` through `dist/4.zip`.
`dist/uccompiler.zip` is a copy of the final archive. They are reproducible
build outputs for this implementation. The first archive contains only the
scanner. The others include the sources for all stages up to that milestone.

Read the [validation notes](docs/TESTING.md) for coverage, assumptions, and
two changes to the historical expected results. Run `make clean` to remove
generated C files and compiler binaries.

## Project history

Duarte Dias and [Miguel Rabuge](https://github.com/MikeLrUC) wrote the original
project. The [original Portuguese report](Report%20%28in%20portuguese%29.pdf)
describes that version. This branch contains a new implementation by OpenAI
Codex. It keeps the original test inputs and the [MIT license](LICENSE).
