# Validation notes

Run `make test` from the repository root. The test runner compares bytes,
including tabs, line endings, and trailing spaces. A mismatch shows the
command or case and a diff. The compiler tests run without network access.

## Linux CI

The [GitHub Actions workflow](../.github/workflows/linux.yml) runs on pushes
and pull requests. Each Ubuntu 24.04 job starts with a fresh checkout. GCC
and Clang build the compiler independently. Both jobs use LLVM 18 to
assemble the generated IR, run it with `lli` and compile native programs
with Clang. Each job also builds and tests the four milestone archives.

To repeat the jobs locally on Ubuntu 24.04, run these commands from the
repository root. The `-B` option forces a rebuild when switching compilers.

```sh
sudo apt-get update
sudo apt-get install -y --no-install-recommends \
  build-essential flex bison python3 clang-18 llvm-18 libclang-rt-18-dev
export PATH="/usr/lib/llvm-18/bin:$PATH"

make -B CC=gcc test check-packages
make -B CC=clang test check-packages sanitize coverage
```

To inspect coverage, open a [workflow run](https://github.com/TLDart/UC-Compiler/actions?query=branch%3Acodex%2Fuc-compiler)
and download `linux-coverage` under **Artifacts**. Extract the archive and
open `html/index.html`. The archive also contains `all-files.txt` for totals
including generated code. The Clang job saves the report for 14 days when
available, even if a coverage threshold fails.

## Measure coverage locally

Run `make coverage` with matching versions of Clang, `llvm-profdata` and
`llvm-cov` on your path. On macOS, the script can find the Apple LLVM tools
through `xcrun`. The command builds separate instrumented binaries and starts
each run with fresh counters.

| Measure | Verified on macOS with LLVM 22 | Minimum for a passing run |
| --- | ---: | ---: |
| Lines in `src/*.c` | 781/781 (100%) | 99% |
| Functions in `src/*.c` | 59/59 (100%) | 100% |
| Branches in `src/*.c` | 530/530 (100%) | 100% |
| Lexer rules | 50/50 | All |
| Parser productions | 69/69 | All |

Open `build/coverage/html/index.html` for the handwritten C report.
The counters combine the command-line tests with [unit tests](../tests/unit.c)
for tree operations, missing types and allocation failure. Only the unit
executable substitutes an allocator. This allows deterministic failure
testing without exhausting system memory.

The branch requirement applies to every instrumented outcome in `src/*.c`.
The compiler emits LLVM operands directly and builds function signatures
from the lengths of the type names. It dispatches comparisons by operator
and checks conversions by source type. This avoids unreachable conditions
and compiler-folded formatting macros. No coverage exclusions are needed
within these files. Branch counts can vary by platform and compiler version.

Clang maps the Flex and Bison actions to their generated C files.
[The coverage script](../tools/coverage.py) checks the execution counter
for each rule in the generated switch statements. It includes both scanner
end-of-file rules and excludes Flex's internal failure case and Bison's
automatic accept rule. It fails if it cannot match the rule counters.
For the full totals, including generated scanner and parser support code,
see `build/coverage/all-files.txt`. A covered rule can still have untested
inputs. The checks below compare behavior against independent expectations.

## What the tests check

| Input | Check |
| --- | --- |
| 50 [lexer cases](../tests/fixtures/lexer/) | Exact token stream and `-e1` diagnostics |
| 18 [parser cases](../tests/fixtures/parser/) | Tree shape, precedence, recovery and `-e2` diagnostics |
| 8 [semantic cases](../tests/fixtures/semantics/) | Tables, annotations, declaration order and `-e3` diagnostics |
| 630 [type checks](../tests/semantics.py) | All pairs of six operand types for 16 binary operators, plus assignments, unary operators and conditions |
| 14 [runtime programs](../tests/run.py) | Output bytes and exit codes for a mixed 32-argument call, [conversions, returns, recursive entry and argument evaluation](../tests/fixtures/runtime/) |
| [Differential test](../tests/differential.py) | Compare output bytes for 600 deterministic expressions with Clang in C99 mode |

The [driver tests](../tests/fixtures/cli/) check invalid declarations, scope
and failure messages. Boundary tests exercise a 65,537-byte identifier,
1,000 nested parentheses, three line endings and failed writes to stdout.
`make check-packages` repeats the applicable stage fixtures and checks
default behavior in each of the four isolated archives.

The runner uses all available engines on `PATH`. It assembles IR with
`llvm-as` when available, runs it with `lli`, and builds optimized native
executables when Clang is present. It checks exit codes as well as output.
The C99 comparison uses bounded arithmetic, nonzero divisors and signed
characters. [Additional error cases](../tests/fixtures/cli/diagnostics.uc) exercise
all nine messages in the assignment's semantic diagnostic catalog.

## Historical fixtures

All 72 historical cases use the original input bytes. Two expected outputs differ from
the original repository. The changes are isolated in commit `cb99cde`.

The runner pairs each `.out` file with the matching `.uc` input in the same
directory. For shared programs it reads [examples/](../examples/) instead.
The lexer, parser and semantic tests share [alphabet.uc](../examples/alphabet.uc).
The parser and runtime tests share [sierpinski.uc](../examples/sierpinski.uc).

The two revised outputs reflect these rules.

1. In [mixed-errors.uc](../tests/fixtures/semantics/mixed-errors.uc), lines 5 and 7 report the first invalid `void` token once
   per declaration. Section 4.3 locates the error at the type keyword.
2. On line 76, `bola` is a local integer. Calling it reports that it is
   not a function. The call has type `undef`.
3. On line 139, both operands of `==` are unknown. The compiler reports
   the invalid comparison after the two missing names.
4. The second initialized definition of `a` on line 135 is a duplicate.
   Line 293 and [redeclarations.uc](../tests/fixtures/semantics/redeclarations.uc) line 3 redeclare global integers as characters.
   Those declarations conflict under the C99 compatibility rules.

## Compare the two implementations

Run `python3 tools/compare.py` from the repository root on macOS or Linux.
The [script](../tools/compare.py) needs Git, tar, Make, Flex, Bison and Clang.
It extracts the original commit `32e4dd3` and the current commit (`HEAD`)
into temporary directories. Local edits stay out of both builds. A shallow
clone must contain the original commit.

The [README results](../README.md#implementation-compared-with-main) used
`32e4dd3` and `5859190` on an Apple M5 Pro running macOS 26.6.2. Both
compilers used Flex 2.6.4, Bison 2.3 and Clang 22.1.8 with `-std=gnu99 -O2`.
The original generated scanner needed the same two declaration fixes as
the coverage build. Neither timed binary included coverage or sanitizer code.

1. Compare each compiler's output against both sets of saved results. Run
   each input once with its stage option. Skip the original orphan output
   `testefileWIthflag.out`, which has no source file. Run `make test` separately
   for LLVM execution and the other checks specific to this branch.
2. Check the full `-t` output for an integer initializer with 1,000 and 5,000
   pairs of parentheses. This checks parser stack growth. The resulting tree
   contains a single literal, so this does not measure deep tree traversal.
3. For timing, use the alphabet example and a function that initializes
   `int x = 0`, repeats `x = x + 1` and returns `x`. First verify that both
   compilers print identical tables and annotated trees with `-s`.
4. Run through semantic analysis with no option on `main` and `-e3` on this
   branch. Require exit status zero and empty standard output. Alternate
   which compiler runs first. Discard two warm-up runs per compiler and
   input, then report medians across 20 runs. Wall time starts at process
   launch and ends when the child exits. Peak resident memory comes from
   each child's `wait4` result.

The repeated assignments use a single local variable. Programs with many
distinct names also pay for linear symbol lookup on this branch. Timing
depends on the machine and other running processes.

### Leak checks

On macOS, the script also runs `leaks --atExit` separately from timing.
The tool reported the following counts and total leaked bytes at exit.

| Input | Code on `main` | Code on this branch |
| --- | ---: | ---: |
| [Valid program](../examples/alphabet.uc) | 44 leaks, 1,104 bytes | 0 leaks, 0 bytes |
| [Syntax error recovery](../tests/fixtures/parser/recover-body.uc) | 27 leaks, 640 bytes | 0 leaks, 0 bytes |

These checks cover two executions. macOS restricted the tool's access to
memory contents. A zero count means the tool detected no leaks on that run.
Peak memory includes live objects, so a compiler can use more memory during
analysis and still release it all at exit.

## Interpretation and limits

- Integer tokens use decimal digits, even with a leading zero. Octal
  character escapes use one to three base-eight digits.
- UC integral types can convert to each other or to double. Implicit
  conversion from double to an integral type is an error. Conditions,
  logical operators, remainder and bitwise operators require integral values.
- The grammar permits expressions in global initializers. This compiler
  evaluates them before `main`. A variable initializer sees earlier
  declarations. A function that reaches its end returns zero or `void`.
- Analysis also accepts translation units with only declarations. To run
  a program, supply `int main(void)` and link any external definitions.
- Local tests cover the published assignment and repository examples.
  They do not establish a score on the original MOOSHAK service.
