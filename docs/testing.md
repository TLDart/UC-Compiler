# Validation notes

Run `make test` from the repository root. The test runner compares bytes,
including tabs, line endings, and trailing spaces. A mismatch shows the
command or case and a diff. The compiler tests run without network access.

## Coverage

| Input | Check |
| --- | --- |
| 49 scanner cases in [lexer](../tests/fixtures/lexer/) | Exact token stream and `-e1` diagnostics |
| 16 parser cases in [parser](../tests/fixtures/parser/) | Exact tree or recovery diagnostics and `-e2` output |
| 7 semantic cases in [semantics](../tests/fixtures/semantics/) | Exact tables, annotations, diagnostics and `-e3` output |
| [Runtime tests](../tests/run.py) | Alphabet, Sierpiński pattern, byte I/O, nested conditions, recursion, globals, conversions, long names and octal escapes |
| [Differential test](../tests/differential.py) | Compare output bytes for 600 deterministic expressions with Clang in C99 mode |

The runner uses all available engines on `PATH`. It assembles IR with
`llvm-as` when available, runs it with `lli`, and builds optimized native
executables when Clang is present. It checks exit codes as well as output.
The C99 comparison uses bounded arithmetic, nonzero divisors and signed
characters. [Additional error cases](../tests/fixtures/cli/diagnostics.uc) exercise
all nine messages in the assignment's semantic diagnostic catalog.

## Historical fixtures

All 72 cases use the original input bytes. Two expected outputs differ from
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
