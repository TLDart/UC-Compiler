"""Measure compiler coverage with Clang. Called by make coverage."""
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

OUT = Path("build/coverage")
COMPILER = OUT / "uccompiler"
PROFILE = OUT / "compiler.profdata"


def tool(name):
    if shutil.which(name):
        return [name]
    if sys.platform == "darwin" and shutil.which("xcrun"):
        return ["xcrun", name]
    raise SystemExit(f"Add {name} and the matching clang to PATH")


def measure():
    # Keep counters from earlier builds out of this run. %m separates binaries
    # and lets LLVM merge repeated invocations of the same executable.
    with tempfile.TemporaryDirectory(dir=OUT) as work:
        env = dict(os.environ, LLVM_PROFILE_FILE=str(Path(work).resolve() / "%m.profraw"))
        subprocess.run([sys.executable, "tests/run.py", COMPILER, OUT / "unit"],
                       env=env, check=True)
        subprocess.run([*tool("llvm-profdata"), "merge", "-sparse", work, "-o", PROFILE],
                       check=True)

    # The unit executable links the same common.c and semantics.c functions.
    # Their merged counts are visible in the compiler's map without test code.
    args = [COMPILER, f"-instr-profile={PROFILE}"]
    cov = tool("llvm-cov")
    subprocess.run([*cov, "report", *args, "src"], check=True)
    subprocess.run([*cov, "show", *args, "-format=html", "-show-branches=count",
                    f"-output-dir={OUT / 'html'}", "src"], check=True)
    with (OUT / "all-files.txt").open("w") as report:
        subprocess.run([*cov, "report", *args], stdout=report, check=True)
    return json.loads(subprocess.check_output([*cov, "export", *args]))["data"][0]


def check_rules(file):
    """Match the true counter of each generated switch case to a UC rule."""
    path = Path(file["filename"])
    text = path.read_text()
    lexer = path.name == "lex.yy.c"
    macro = "YY_NUM_RULES" if lexer else "YYNRULES"
    count = int(re.search(rf"^#define\s+{macro}\s+(\d+)", text, re.M)[1])
    # Flex numbers the generated jam rule last. Bison reserves rule 1 for
    # accepting the translation unit. Neither comes from the UC grammar.
    expected = set(map(str, range(1, count) if lexer else range(2, count + 1)))
    if lexer:
        expected.update(re.findall(r"case (YY_STATE_EOF\(\w+\)):", text))
    hits = {b[0]: b[4] for b in file["branches"]}
    cases = {}
    for number, line in enumerate(text.split("\n"), 1):
        case = re.match(r"\s*case (\d+|YY_STATE_EOF\(\w+\)):", line)
        if case and case[1] in expected:
            if number not in hits or case[1] in cases:
                raise RuntimeError(f"Cannot identify the rule counter at {path}:{number}")
            cases[case[1]] = hits[number]
    if not cases or cases.keys() != expected:
        raise RuntimeError(f"Missing rule counters in {path}: {expected - cases.keys()}")
    missed = [key for key, value in cases.items() if not value]
    name = "Lexer rules" if lexer else "Parser productions"
    print(f"{name}: {len(cases) - len(missed)}/{len(cases)}")
    if missed:
        print(f"Uncovered cases in {path}: {', '.join(missed)}")
    return not missed


def main():
    report = measure()
    files = {Path(f["filename"]).resolve(): f for f in report["files"]}
    sources = [files[p.resolve()]["summary"] for p in Path("src").glob("*.c")]
    failures = []
    for metric, minimum in (("lines", 99), ("functions", 100), ("branches", 100)):
        total = sum(s[metric]["count"] for s in sources)
        covered = sum(s[metric]["covered"] for s in sources)
        if 100 * covered < minimum * total:
            failures.append(f"{metric} below {minimum}%")
    for generated in ("build/lex.yy.c", "build/y.tab.c"):
        if not check_rules(files[Path(generated).resolve()]):
            failures.append(f"uncovered rules in {generated}")
    print(f"Handwritten C report: {OUT}/html/index.html")
    print(f"Totals including generated C: {OUT}/all-files.txt")
    if failures:
        raise SystemExit(", ".join(failures))


if __name__ == "__main__":
    main()
