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

## Coverage compared with `main`

### Both compilers with this branch’s tests

With the **same 202 command-line runs**, this branch reached **99.25%**
of its handwritten C branches. The original compiler reached **87.58%**
of its own branches. The difference is **11.66 percentage points**.

| Metric | Code on `main` | Code on this branch | Difference |
| --- | ---: | ---: | ---: |
| C branches | 87.58% (797/910) | 99.25% (526/530) | +11.66 pp |
| C lines | 96.81% (1,759/1,817) | 99.36% (776/781) | +2.55 pp |
| C functions | 99.12% (113/114) | 100% (59/59) | +0.88 pp |
| Lexer rules | 98.11% (52/53) | 100% (50/50) | +1.89 pp |
| Parser productions | 98.70% (76/77) | 100% (69/69) | +1.30 pp |

We replayed every compiler invocation from [the test runner](tests/run.py)
on both versions with the same input, flags and output conditions. We kept
measuring after output mismatches. Differences use unrounded fractions.
The [internal unit tests](tests/unit.c) depend on this branch’s data
structures. They cover the last four branch outcomes and bring the full
suite to **530/530**. They are excluded from the comparison above.

**What worked for the same inputs?** Coverage tells us how much code ran.
Two output checks show what each compiler could do.

- **Front end.** Using this branch’s expected outputs for `-l`, `-t` and
  `-s`, `main` matched 73 of 76 fixtures. This branch matched all 76.
  The differences were one parser recovery case and two [revised semantic
  expectations](docs/testing.md#historical-fixtures).
- **Code generation.** This branch produced LLVM IR for all 14 runtime
  programs. Each program gave the expected output and exit status under
  both `lli` and Clang. The compiler on `main` has no LLVM backend, so it
  produced no runnable IR for these programs.

### Original 72 tests and full suite

The original tests cover 756 of 910 C branches on `main`. Running this
branch’s command-line tests on that same compiler reaches **41 more
branch outcomes** (797 of 910).

| Metric | Code on `main`<br>Tests from `main` | Code on this branch<br>Tests from `main` | Code on this branch<br>Full suite | Gain from added tests | Full suite vs. original compiler |
| --- | ---: | ---: | ---: | ---: | ---: |
| C branches | 83.08% (756/910) | 59.25% (314/530) | 100% (530/530) | +40.75 pp | +16.92 pp |
| C lines | 93.67% (1,702/1,817) | 55.57% (434/781) | 100% (781/781) | +44.43 pp | +6.33 pp |
| C functions | 99.12% (113/114) | 57.63% (34/59) | 100% (59/59) | +42.37 pp | +0.88 pp |
| Lexer rules | 98.11% (52/53) | 100% (50/50) | 100% (50/50) | 0.00 pp | +1.89 pp |
| Parser productions | 98.70% (76/77) | 97.10% (67/69) | 100% (69/69) | +2.90 pp | +1.30 pp |

**Gain from added tests** compares the two test suites on the same code
in this branch. The last column compares each compiler with its own suite.
Both differences use percentage points (pp).

The original compiler stops at semantic analysis. This branch also generates
LLVM IR. The tests from `main` use `-l`, `-t` or `-s`, so they skip all 184
branches in [the LLVM backend](src/llvm.c). Run `make coverage` to check
this branch with the full suite.

<details>
<summary>Measurement method and scope</summary>

Measured on macOS with Clang and LLVM 22.1.8 at
[main 32e4dd3](https://github.com/TLDart/UC-Compiler/tree/32e4dd3ebad43736f5b0e3be063fe7b2539504cf)
and [codex/uc-compiler c9f2c82](https://github.com/TLDart/UC-Compiler/tree/c9f2c82d534415a17a98167b18872a94c3ac7ca5).
Both builds used `-O0 -fprofile-instr-generate -fcoverage-mapping`.
The original 72-case run used the 49 lexer, 16 parser and 7 semantic inputs
from `main` once in each input’s corresponding mode. Coverage counts execution even when
output differs from a saved result. See the [validation notes](docs/testing.md)
for changes to two expected outputs.

The C metrics count handwritten `.c` files. They exclude generated Flex
and Bison files, including the original driver embedded in `uccompiler.l`.
Rule counts use the generated dispatch counters, with a separate end-of-file
case per lexer state. To compile `main` on this Mac, the temporary generated
scanner declared `yyleng` as `int` to match the project headers and added
the missing `int yyparse(void)` prototype. The tracked sources on `main`
were unchanged.

</details>

## Project history

Duarte Dias and [Miguel Rabuge](https://github.com/MikeLrUC) wrote the original
project. The [original Portuguese report](docs/original-report-pt.pdf)
describes that version. This branch contains a new implementation by OpenAI
Codex. It keeps the original test inputs and the [MIT license](LICENSE).
