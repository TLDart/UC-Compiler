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
`putchar` for byte input and output.

## Technical report

Read the illustrated report in [Português (PDF)](output/pdf/uc-compiler-pt.pdf)
or [English (PDF)](output/pdf/uc-compiler-en.pdf). Each edition follows
[one short program](examples/short-circuit.uc) from the grammar through the
annotated syntax tree and symbol tables to LLVM code. It calls `emit` twice.
Short-circuit evaluation makes it print a single `A`.

```sh
./uccompiler -s < examples/short-circuit.uc
./uccompiler < examples/short-circuit.uc > build/short-circuit.ll
lli build/short-circuit.ll
```

The [design notes](docs/design.md) cover additional implementation details.
The [original 2020/21 report](docs/original-report-pt.pdf) remains available
in Portuguese.

## Repository layout

| Directory | Contents |
| --- | --- |
| [src/](src/) | Compiler driver, shared data structures, lexer, parser, semantic checks and LLVM emitter |
| [examples/](examples/) | Runnable UC programs, including [recursion](examples/recursion.uc) and [byte I/O](examples/echo.uc) |
| [tests/](tests/) | Test runner, [fixtures by stage](tests/fixtures/) and comparison with Clang |
| [tools/](tools/) | Run, test and packaging scripts |
| [docs/](docs/) | Compiler design, testing notes and original project report |
| [output/pdf/](output/pdf/) | Illustrated report for this implementation in Portuguese and English |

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

[Linux CI](https://github.com/TLDart/UC-Compiler/actions?query=branch%3Acodex%2Fuc-compiler)
builds and tests the compiler and all four archives with GCC and Clang on
Ubuntu 24.04. The Clang job also runs the sanitizers and coverage checks.
See [Linux setup and coverage downloads](docs/testing.md#linux-ci).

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

## Implementation compared with `main`

The original compiler stops after semantic analysis. This branch adds the
fourth milestone, LLVM code generation. All **14 runtime programs** produced
the expected output and exit status under both `lli` and Clang.

### Assignment milestones

The first three rows count **exact output matches**. The original tests
use the inputs and expected outputs from `main`. The expanded tests use
those from this branch. Each pair of columns compares the same tests.

| Milestone | `main` code<br>Original tests | New code<br>Original tests | `main` code<br>Expanded tests | New code<br>Expanded tests |
| --- | ---: | ---: | ---: | ---: |
| 1. Tokens (`-l`) | 49/49 | 49/49 | 50/50 | 50/50 |
| 2. Syntax tree (`-t`) | 16/16 | 16/16 | 17/18 | 18/18 |
| 3. Typed tree and tables (`-s`) | 6/7 | 5/7 | 6/8 | 8/8 |
| **Front-end total** | **71/72** | **70/72** | **73/76** | **76/76** |
| 4. LLVM execution | No tests | No tests | No backend | 14/14 |

**Why the result changes with the suite.** Both compilers differed from the
original `erros.out`. This branch also differed from `feedback1.out`. It
reports a type conflict when [line 3](tests/fixtures/semantics/redeclarations.uc#L3)
redeclares an `int` as a `char`. The expanded suite keeps all 72 original
inputs, [revises those two expected outputs](docs/testing.md#historical-fixtures)
and adds four cases. In [one new case](tests/fixtures/parser/recover-body.uc),
`main` reports errors on lines 3 and 8. This branch also finds the invalid
expression on line 5 after recovering at the closing brace.

### Bugs and errors in `main`

The original compiler accepts some invalid programs without a diagnostic.
For example, after `int a;` it accepts both `char a;` and `int a = missing;`
in separate tests. This branch reports the type conflict in the first case
and the undeclared name in the second.

The [bug report](docs/main-bugs.md) includes the inputs, observed output,
links to the original code and a command to reproduce the results. It
lists parser recovery, I/O failures and memory leaks separately.

### Design and build

| Area | Code on `main` | Code on this branch |
| --- | --- | --- |
| Syntax tree | Separate structures for declarations, statements and expressions | One [node type](src/uc.h) with a kind, source location, type and symbol link |
| Memory | Cleanup routines traverse the tree and free individual objects | [Shared blocks](src/common.c) release tokens, nodes and symbols together, including discarded nodes |
| Build and tests | Shell scripts rebuild the compiler and compare `-s` output | [Make targets](Makefile) build once per configuration, test each stage and check four standalone archives |

### Front-end time and memory

On [alphabet.uc](examples/alphabet.uc), both compilers took about 1 ms.
With **10,000 assignments** in one function, this branch took **2.79 ms**
versus **46.81 ms** on `main`, with **0.91 MiB more** peak resident memory.

| Input | Time on `main` | Time on this branch | Peak memory on `main` | Peak memory on this branch |
| --- | ---: | ---: | ---: | ---: |
| Alphabet example | 0.99 ms | 0.98 ms | 1.39 MiB | 1.41 MiB |
| 1,000 assignments | 1.88 ms | 1.24 ms | 1.88 MiB | 1.88 MiB |
| 5,000 assignments | 13.04 ms | 1.90 ms | 3.36 MiB | 3.75 MiB |
| 10,000 assignments | 46.81 ms | 2.79 ms | 5.20 MiB | 6.11 MiB |

The generated programs stress one design choice. On `main`,
[`insert_f_body_multiple`](https://github.com/TLDart/UC-Compiler/blob/32e4dd3ebad43736f5b0e3be063fe7b2539504cf/functions.c#L233-L238)
walks the existing statement list for each append. This branch
[keeps the last child](src/common.c#L60-L72), so adding one statement
takes constant time. Both compilers also parsed 5,000 nested parentheses
and produced the expected tree. This was the deepest case tested.

The table shows medians of 20 runs on an Apple M5 Pro, including process
startup and excluding LLVM generation. In separate [leak checks](docs/testing.md#leak-checks)
on a valid program and a syntax error case, macOS detected leaks on `main`
and none on this branch. These results apply only to the inputs tested.

Run `python3 tools/compare.py` to [repeat the comparison](docs/testing.md#compare-the-two-implementations).
Use `make test` for LLVM execution. See [language limits](docs/testing.md#interpretation-and-limits)
for UC rules that differ from C99, including conversions from `double` to
integer types.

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

Coverage counts code that ran, even if the output was wrong. The
[milestone results](#assignment-milestones) check the output separately.
Neither measure predicts a score on the original MOOSHAK service.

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

[Duarte Dias](https://github.com/TLDart) and
[Miguel Rabuge](https://github.com/miguelrabuge) wrote the original project.
The [original Portuguese report](docs/original-report-pt.pdf)
describes that version. This branch contains a new implementation by OpenAI
Codex. It keeps the original test inputs and the [MIT license](LICENSE).
