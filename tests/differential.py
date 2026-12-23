"""Generate C99 expressions in the common subset, then compare output bytes."""
from pathlib import Path
from random import Random
import subprocess
from tempfile import TemporaryDirectory


def compare(execute):
    random = Random(2020)

    def expr(depth):
        if not depth:
            return random.choice(["a", "b", "c", "4", "11", "13"])
        # Keep arithmetic bounded and divisors nonzero, including in dead branches.
        op = random.choice(["+", "-", "*", "/", "%", "&", "|", "^",
                            "&&", "||", "==", "!=", "<", ">", "<=", ">="])
        left = expr(depth - 1)
        if op in ("*", "/", "%"):
            right = str(random.randint(1, 7))
        else:
            right = expr(depth - 1)
        return f"({left} {op} {right})"

    expressions = [expr(4) for _ in range(600)]
    body = "".join(f"    putchar({e} & 255);\n" for e in expressions)
    source = ("int putchar(int);\nint main(void) {\n"
              "    char a = -7; short b = 19; int c = 5;\n"
              + body + "    return 0;\n}\n").encode()
    with TemporaryDirectory() as work:
        binary = Path(work) / "reference"
        subprocess.run(["clang", "-x", "c", "-std=c99", "-fsigned-char", "-Wno-constant-logical-operand", "-Wno-tautological-compare",
                        "-", "-o", binary], input=source, check=True, timeout=30)
        expected = subprocess.check_output([binary], timeout=10)
        execute("C99 expressions", source, expected)
    print(f"{len(expressions)} generated expressions matched Clang C99")
