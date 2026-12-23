# Bugs and errors in the original UC compiler

These results compare [`main` at 32e4dd3][original] with
[this branch at df99b4f][branch]. The examples below ran against both
compilers with the same input bytes. [Run them locally](#reproduce-the-results)
without switching branches.

The original compiler matched 71 of its 72 saved outputs. That figure
misses errors that the original tests did not check. It also depends on
the expected output. For example, the original `feedback1.out` omits
a type conflict. See [the two revised expectations](testing.md#historical-fixtures).
The missing LLVM backend is an unfinished milestone and is outside this list.

## Invalid programs that produced no diagnostic

Each row is a separate input. With `-e3`, `main` printed **nothing** for
all three. This branch reported the following errors.

| UC input | Diagnostic on this branch | Cause in the original code |
| --- | --- | --- |
| `int a;`<br>`char a;` | Line 2, col 6 — `Conflicting types (got char, expected int)` | [The type mismatch case][global] has no active diagnostic. |
| `int a;`<br>`int a = missing;` | Line 2, col 9 — `Unknown symbol missing` | [The second declaration][global] updates the definition flag without checking the initializer. |
| `void v(void);`<br>`int f(void) { v() + 1; }` | Line 2, col 19 — `Operator + cannot be applied to types void, int` | [The addition check][addition] rejects functions and unknown types but allows a call that returns `void`. |

A repeated declaration such as `int a;` followed by `int a;` is valid at
global scope. The first example fails because the second type changes.
The [new analyzer](../src/semantics.c) also checks the initializer when
a declaration already exists.

## Incorrect or incomplete diagnostics

Section 4.3 of the assignment requires the analyzer to continue after a
semantic error and report the location of the relevant token.

| Input or condition | What `main` reports | What this branch reports |
| --- | --- | --- |
| [`void a, b;`](../tests/fixtures/cli/diagnostics.uc#L1) | Two errors at columns 6 and 9, on [the names][void] | One error at column 1, on the first invalid `void` |
| `putchar(` on line 2 with `2.5` on line 3 | Type conflict at line 2, column 5. It combines [the call's line and the argument's column][location]. | Type conflict at line 3, column 5, on `2.5` |
| `getchar(missing)` | Wrong argument count. [The check returns early][arity]. | Both the undeclared name and the wrong argument count |
| [Calling an integer in an initializer](../tests/fixtures/semantics/mixed-errors.uc#L76) | Type conflict on the variable being initialized, at line 76, column 6 | `Symbol bola is not a function` at line 76, column 8 |

## Scanning, recovery and compiler errors

- **Lost tokens after a comment.** With a carriage return alone between
  `// ignored` and `int a;`, [the comment rule][comment] consumes the
  declaration. In `-l` mode, this branch prints `INT`, `ID(a)` and `SEMI`.
  This is a line-ending compatibility issue. The assignment does not
  specify the byte encoding of a line break.
- **Missed syntax error.** In [the recovery example](../tests/fixtures/parser/recover-body.uc),
  a missing semicolon precedes a closing brace. The [original grammar][body]
  reports lines 3 and 8. This branch recovers at the brace and also reports
  the incomplete expression on line 5. This example measures recovery
  quality. Section 3.3 does not prescribe that exact sequence of messages.
- **Extra errors in `-e3` mode.** For `@int main(void){return missing;}`,
  [the original driver][driver] continues into semantic analysis and prints
  two extra errors about `missing`. This branch reports only the illegal
  `@`, as required by the milestone 4 rule that `-e3` follows `-e2` after
  a lexical or syntax error.
- **Silent output failure.** When standard output is read-only, `-l` cannot
  write the tokens. [The original driver][exit] returns status 0. This
  branch checks the stream after flushing it and returns 1. This matters
  for scripts that rely on the exit status to detect an I/O failure.
- **Memory leaks.** On macOS, `leaks` reported 44 leaks for the alphabet
  example and 27 for the recovery example on `main`. It detected none in
  the two runs on this branch. See [the measurements and limitations](testing.md#leak-checks).

## Reproduce the results

Run this block from the repository root with the [comparison tools](testing.md#compare-the-two-implementations)
installed. It builds both committed versions in temporary directories.
The original build uses the same two generated scanner fixes as the
benchmark. The original driver has no explicit `-e3` option, so it falls
back to its default semantic pass.

```sh
python3 - <<'PY'
import os
import subprocess
import tempfile
from pathlib import Path
from tools.compare import FLAGS, ORIGINAL, build_original, output, snapshot

with tempfile.TemporaryDirectory() as work:
    old, new = Path(work) / "main", Path(work) / "branch"
    snapshot(ORIGINAL, old)
    snapshot("df99b4fa175188125ee01f0678df6d9dbd9f1b1c", new)
    build_original(old)
    subprocess.run(["make", "CC=clang", "CFLAGS=" + " ".join(FLAGS)], cwd=new, check=True)
    fixtures = new / "tests/fixtures"
    mixed = (fixtures / "semantics/mixed-errors.uc").read_bytes()
    cases = [
        ("-e3", b"int a;\nchar a;"),
        ("-e3", b"int a;\nint a = missing;"),
        ("-e3", b"void v(void);\nint f(void) { v() + 1; }"),
        ("-e3", b"void a, b;"),
        ("-e3", b"int f(void) {\n  putchar(\n    2.5);\n}"),
        ("-e3", b"int f(void) { getchar(missing); }"),
        ("-e3", mixed),
        ("-l", b"// ignored\rint a;"),
        ("-e2", (fixtures / "parser/recover-body.uc").read_bytes()),
        ("-e3", b"@int main(void){return missing;}"),
    ]
    for flag, data in cases:
        print(flag, "mixed-errors.uc, line 76" if data == mixed else repr(data))
        for folder in (old, new):
            lines = output(folder / "uccompiler", flag, data).decode().splitlines()
            if data == mixed:
                lines = [line for line in lines if line.startswith("Line 76,")]
            print(folder.name, *(lines or ["(empty)"]), sep="\n  ")
    with open(os.devnull, "rb") as sink:
        for folder in (old, new):
            run = subprocess.run([folder / "uccompiler", "-l"], input=b"x ", stdout=sink)
            print(folder.name, "failed write exit status", run.returncode)
PY
```

For the separate macOS leak checks, run `python3 tools/compare.py`.
That command compares the original commit with your current `HEAD`.

[original]: https://github.com/TLDart/UC-Compiler/tree/32e4dd3ebad43736f5b0e3be063fe7b2539504cf
[branch]: https://github.com/TLDart/UC-Compiler/tree/df99b4fa175188125ee01f0678df6d9dbd9f1b1c
[global]: https://github.com/TLDart/UC-Compiler/blob/32e4dd3ebad43736f5b0e3be063fe7b2539504cf/semantics.c#L212-L218
[addition]: https://github.com/TLDart/UC-Compiler/blob/32e4dd3ebad43736f5b0e3be063fe7b2539504cf/semantics.c#L572-L582
[void]: https://github.com/TLDart/UC-Compiler/blob/32e4dd3ebad43736f5b0e3be063fe7b2539504cf/semantics.c#L225-L227
[location]: https://github.com/TLDart/UC-Compiler/blob/32e4dd3ebad43736f5b0e3be063fe7b2539504cf/semantics.c#L657-L666
[arity]: https://github.com/TLDart/UC-Compiler/blob/32e4dd3ebad43736f5b0e3be063fe7b2539504cf/semantics.c#L645-L648
[comment]: https://github.com/TLDart/UC-Compiler/blob/32e4dd3ebad43736f5b0e3be063fe7b2539504cf/uccompiler.l#L45
[body]: https://github.com/TLDart/UC-Compiler/blob/32e4dd3ebad43736f5b0e3be063fe7b2539504cf/uccompiler.y#L109-L111
[driver]: https://github.com/TLDart/UC-Compiler/blob/32e4dd3ebad43736f5b0e3be063fe7b2539504cf/uccompiler.l#L144-L175
[exit]: https://github.com/TLDart/UC-Compiler/blob/32e4dd3ebad43736f5b0e3be063fe7b2539504cf/uccompiler.l#L190-L195
