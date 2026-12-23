"""Compare the original UC front end with the committed branch on macOS or Linux."""
import os
from pathlib import Path
import shutil
from statistics import median
import subprocess
import sys
import tempfile
from time import perf_counter_ns

ORIGINAL = "32e4dd3ebad43736f5b0e3be063fe7b2539504cf"
FLAGS = ["-std=gnu99", "-O2"]
REPEATS = 20


def snapshot(revision, folder):
    folder.mkdir()
    archive = subprocess.check_output(["git", "archive", revision])
    subprocess.run(["tar", "-xf", "-"], cwd=folder, input=archive, check=True)


def build_original(folder):
    subprocess.run(["flex", "uccompiler.l"], cwd=folder, check=True)
    subprocess.run(["bison", "-y", "-d", "uccompiler.y"], cwd=folder, check=True)
    # Match the original header and supply the prototype required by modern Clang.
    lexer = folder / "lex.yy.c"
    data = lexer.read_bytes().replace(b"yy_size_t yyleng;", b"int yyleng;")
    lexer.write_bytes(b"int yyparse(void);\n" + data)
    subprocess.run(["clang", *FLAGS, "lex.yy.c", "y.tab.c", "free.c", "functions.c",
                    "print_lib.c", "symbol_table.c", "semantics.c", "-o", "uccompiler"],
                   cwd=folder, check=True)


def output(binary, option, data):
    return subprocess.check_output([binary, option], input=data, timeout=15)


def fixtures(original, branch, binaries):
    stages = [("-l", "case_tests", "lexer"), ("-t", "casetests2", "parser"),
              ("-s", "casetests3", "semantics")]
    for option, old, new in stages:
        # The original has both .c and .uc inputs, plus an unpaired .out file.
        historical = [(p, p.with_suffix(".out")) for p in (original / old).iterdir()
                      if p.suffix in (".uc", ".c")]
        current = []
        for expected in (branch / "tests/fixtures" / new).glob("*.out"):
            source = expected.with_suffix(".uc")
            if not source.exists():
                source = branch / "examples" / source.name
            current.append((source, expected))
        for suite, cases in [("main", historical), ("branch", current)]:
            if not cases:
                raise RuntimeError(f"No {new} fixtures for {suite}")
            for binary in binaries:
                missed = [p.name for p, expected in sorted(cases)
                          if output(binary, option, p.read_bytes()) != expected.read_bytes()]
                print(f"{suite} tests {option}, {binary.parent.name} code: "
                      f"{len(cases) - len(missed)}/{len(cases)}", *missed)


def measure(command, source, result):
    # wait4 gives the peak RSS for this child alone. Both compilers report
    # source errors on stdout and can exit successfully after an error.
    with source.open("rb") as inp, result.open("wb") as out:
        actions = [(os.POSIX_SPAWN_DUP2, inp.fileno(), 0),
                   (os.POSIX_SPAWN_DUP2, out.fileno(), 1)]
        start = perf_counter_ns()
        pid = os.posix_spawn(command[0], command, os.environ, file_actions=actions)
        _, status, usage = os.wait4(pid, 0)
        elapsed = perf_counter_ns() - start
        if status or result.stat().st_size:
            raise RuntimeError(f"{command}: status {status}, output {result.read_bytes()[:200]!r}")
    # Darwin reports bytes and Linux reports KiB.
    return elapsed / 1e6, usage.ru_maxrss / (2**20 if sys.platform == "darwin" else 1024)


def analysis_command(binary):
    # main checks semantics by default. The branch needs -e3 to skip LLVM.
    return [str(binary)] if binary.parent.name == "main" else [str(binary), "-e3"]


def benchmark(work, binaries, alphabet):
    commands = [analysis_command(binary) for binary in binaries]
    source, result = work / "program.uc", work / "output"
    for size in (0, 1000, 5000, 10000):
        data = alphabet if not size else (b"int main(void) {\n  int x = 0;\n"
                                          + b"  x = x + 1;\n" * size + b"  return x;\n}\n")
        trees = [output(binary, "-s", data) for binary in binaries]
        if trees[0] != trees[1] or not trees[0].startswith(b"===== Global Symbol Table"):
            raise RuntimeError(f"Different or missing annotated trees for {size or 'alphabet'}")
        source.write_bytes(data)
        samples = [[], []]
        for i in range(REPEATS + 2):
            for j in (i % 2, 1 - i % 2):
                sample = measure(commands[j], source, result)
                if i >= 2:
                    samples[j].append(sample)
        for binary, runs in zip(binaries, samples):
            ms, mib = map(median, zip(*runs))
            print(f"{size or 'alphabet'} {binary.parent.name}: {ms:.2f} ms, {mib:.2f} MiB")


def main(work):
    original, branch = work / "main", work / "branch"
    head = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip()
    print(f"main {ORIGINAL}, branch {head}", flush=True)
    snapshot(ORIGINAL, original)
    snapshot(head, branch)
    build_original(original)
    subprocess.run(["make", "CC=clang", "CFLAGS=" + " ".join(FLAGS)], cwd=branch, check=True)
    binaries = [original / "uccompiler", branch / "uccompiler"]
    fixtures(original, branch, binaries)
    for depth in (1000, 5000):
        data = b"int i=" + b"(" * depth + b"7" + b")" * depth + b";"
        for binary in binaries:
            if output(binary, "-t", data) != b"Program\n..Declaration\n....Int\n....Id(i)\n....IntLit(7)\n":
                raise RuntimeError(f"{binary} failed at depth {depth}")
        print(f"Both trees matched at depth {depth}")
    alphabet = branch / "examples/alphabet.uc"
    benchmark(work, binaries, alphabet.read_bytes())
    if sys.platform != "darwin" or not shutil.which("leaks"):
        print("Skipped macOS leaks checks")
        return
    for path in [alphabet, branch / "tests/fixtures/parser/recover-body.uc"]:
        for binary in binaries:
            command = ["leaks", "--atExit", "--", *analysis_command(binary)]
            run = subprocess.run(command, input=path.read_bytes(), capture_output=True, timeout=30)
            lines = run.stdout.decode(errors="replace").splitlines()
            report = [line for line in lines if "leaks for" in line]
            if run.returncode not in (0, 1) or not report:
                raise RuntimeError(f"leaks failed: {run.stderr!r}")
            print(path.name, binary.parent.name, *report)


if __name__ == "__main__":
    if sys.platform not in ("darwin", "linux"):
        sys.exit("Peak RSS measurement requires macOS or Linux")
    with tempfile.TemporaryDirectory() as directory:
        main(Path(directory))
