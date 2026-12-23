"""Black-box UC tests. Run from the repository root with make test."""
from difflib import unified_diff
from pathlib import Path
import os
import shutil
import subprocess
import sys
import tempfile

from differential import compare
from semantics import type_matrix

COMPILER = Path(sys.argv[1] if len(sys.argv) > 1 else "uccompiler").resolve()
FIXTURES = Path("tests/fixtures")
EXAMPLES = Path("examples")


def run(command, data=b"", status=0):
    result = subprocess.run(command, input=data, stdout=subprocess.PIPE, timeout=15)
    if result.returncode != status:
        raise AssertionError(f"{command} returned {result.returncode}, expected {status}")
    return result.stdout


def compile_uc(data, *options):
    return run([COMPILER, *options], data)


def check(name, actual, expected):
    if actual != expected:
        def lines(data):
            return data.decode(errors="backslashreplace").splitlines(keepends=True)
        diff = unified_diff(lines(expected), lines(actual), "expected", "actual")
        raise AssertionError(f"{name}\n{''.join(diff)[:3000]}")


def fixtures(stage, option, errors, compiler=COMPILER):
    folder = FIXTURES / stage
    files = sorted(folder.glob("*.out"))
    if not files:
        raise AssertionError(f"No fixtures in {folder}")
    for source in folder.glob("*.uc"):
        if not source.with_suffix(".out").exists():
            raise AssertionError(f"Missing expected output for {source}")
    for output in files:
        source = output.with_suffix(".uc")
        if not source.exists():
            # The runnable examples also serve as input to multiple stages.
            source = EXAMPLES / source.name
        data = source.read_bytes()
        expected = output.read_bytes()
        check(f"{option} {source}", run([compiler, option], data), expected)
        diagnostics = b"".join(row for row in expected.splitlines(True) if row.startswith(b"Line "))
        check(f"{errors} {source}", run([compiler, errors], data), diagnostics)
    print(f"{len(files)} fixtures passed for {option} and {errors}", flush=True)


def options():
    for path in sorted((FIXTURES / "cli").glob("*.uc")):
        source = path.read_bytes()
        expected = path.with_suffix(".out").read_bytes()
        for args in [(), ("-e3",), ("-unknown",)]:
            check(f"{path} {args}", compile_uc(source, *args), expected)
        check(f"{path} stop before semantics", compile_uc(source, "-e2"), b"")
    valid = b"int main(void){return 0;}"
    check("unknown option", compile_uc(valid, "-x"), compile_uc(valid))
    invalid = b"@int main(void){return missing;}"
    lexical = b"Line 1, col 1: illegal character (@)\n"
    check("lexical failure", compile_uc(invalid), lexical)
    check("lexical failure -e3", compile_uc(invalid, "-e3"), lexical)
    for mode in ("-t", "-s"):
        check(f"lexical recovery {mode}", compile_uc(invalid, mode),
              lexical + compile_uc(b" " + invalid[1:], mode))
    for mode in ([], ["-t"], ["-s"], ["-e3"]):
        check("incomplete input", compile_uc(b"int x", *mode),
              b"Line 1, col 6: syntax error: \n")
    check("comment at EOF", compile_uc(b"int x;\r\n\t/*", "-e2"),
          b"Line 2, col 2: unterminated comment\n")
    print("Option handling, recovery and semantic diagnostics passed", flush=True)


def boundaries():
    # Force scanner buffer growth, an oversized arena block and parser stack growth.
    name = b"x" * 65537
    check("large identifier", compile_uc(b"int " + name + b";", "-t"),
          b"Program\n..Declaration\n....Int\n....Id(" + name + b")\n")
    nested = b"(" * 1000 + b"7" + b")" * 1000
    check("deep parentheses", compile_uc(b"int i=" + nested + b";", "-t"),
          b"Program\n..Declaration\n....Int\n....Id(i)\n....IntLit(7)\n")
    for ending in (b"\r", b"\n", b"\r\n"):
        data = b"// ignored" + ending + b"\t/**/ @ 'xy'" + ending + b"/*"
        check("mixed comments and columns", compile_uc(data, "-e1"),
              b"Line 2, col 7: illegal character (@)\n"
              b"Line 2, col 9: invalid char constant ('xy')\n"
              b"Line 3, col 1: unterminated comment\n")
    # A read-only stdout must surface a write failure even with buffered output.
    with open(os.devnull, "rb") as sink:
        for size in (1, 20000):
            result = subprocess.run([COMPILER, "-l"], stdout=sink, input=b"x " * size, timeout=15)
            if result.returncode != 1:
                raise AssertionError(f"output failure ({size} tokens) returned {result.returncode}")
    print("Buffer, parser stack, newline and output error cases passed")


def unit_tests(binary):
    check("internal helpers", run([binary]), b"")
    failed = subprocess.run([binary, "oom"], capture_output=True, timeout=10)
    if failed.returncode != 1 or failed.stdout or not failed.stderr.startswith(b"uccompiler:"):
        raise AssertionError(f"allocation failure: {failed}")
    print("Tree links, missing types, memory reuse and allocation failure passed")


def execute(name, data, expected, stdin=b"", status=0):
    ir = compile_uc(data)
    if not ir.startswith((b"declare ", b"@")):
        raise AssertionError(f"{name} produced diagnostics\n{ir[:1000]!r}")
    with tempfile.TemporaryDirectory() as work:
        module = Path(work) / "program.ll"
        module.write_bytes(ir)
        if shutil.which("llvm-as"):
            run(["llvm-as", module, "-o", os.devnull])
        if shutil.which("lli"):
            check(f"lli {name}", run(["lli", module], stdin, status), expected)
        if shutil.which("clang"):
            binary = Path(work) / "program"
            run(["clang", "-Wno-override-module", "-O2", module, "-o", binary])
            check(f"clang {name}", run([binary], stdin, status), expected)


def wide_call():
    # Exercise multi-digit argument and register IDs, mixed literal formats
    # and a long function signature with every separator checked.
    types = ["char", "short", "int", "double"] * 8
    params = ", ".join(f"{t} p{i}" for i, t in enumerate(types))
    args = ", ".join(f"{i}.125" if t == "double" else str(i) for i, t in enumerate(types))
    source = (f"double pick({params}) {{ return p0 + p13 + p22 + p31; }}\n"
              f"int main(void) {{ return pick({args}) != 66.125; }}\n").encode()
    tables = compile_uc(source, "-s").splitlines()
    signature = f"pick\tdouble({','.join(types)})".encode()
    check("wide function signature", tables[3], signature)
    execute("mixed 32-argument call", source, b"")


def runtime():
    engines = [tool for tool in ("lli", "clang") if shutil.which(tool)]
    if not engines:
        raise RuntimeError("Add lli or clang to PATH to run the LLVM tests")
    cases = [
        (EXAMPLES / "alphabet.uc", b"ABCDEFGHIJKLMNOPQRSTUVWXYZ", b""),
        (EXAMPLES / "sierpinski.uc", b"".join(
            bytes(32 if i & j else 43 for j in range(32)) + b"\n" for i in range(32)), b""),
        (EXAMPLES / "echo.uc", bytes(range(256)), bytes(range(256))),
        (EXAMPLES / "control-flow.uc", b"23\n", b""),
        (EXAMPLES / "recursion.uc", b"72010\n", b""),
        (EXAMPLES / "globals.uc", b"2781", b""),
        (EXAMPLES / "numeric.uc", b"AB\t'\"\\\n", b""),
    ]
    for path in sorted((FIXTURES / "runtime").glob("*.uc")):
        cases.append((path, path.with_suffix(".out").read_bytes(), b""))
    for path, output, stdin in cases:
        execute(path, path.read_bytes(), output, stdin)
    name = b"very_long_" + b"x" * 4096
    execute("long local", b"int main(void){int " + name + b"=42;return " + name + b";}",
            b"", status=42)
    execute("signed octal", br"int main(void){return '\377' != -1;}", b"")
    wide_call()
    print(f"{len(cases) + 3} programs passed with {' and '.join(engines)}")


if __name__ == "__main__":
    fixtures("lexer", "-l", "-e1")
    fixtures("parser", "-t", "-e2")
    fixtures("semantics", "-s", "-e3")
    options()
    boundaries()
    type_matrix(compile_uc, check)
    if len(sys.argv) > 2:
        unit_tests(sys.argv[2])
    runtime()
    if shutil.which("clang"):
        compare(execute)
