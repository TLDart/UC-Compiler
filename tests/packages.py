"""Compile each archive in isolation with only the files a grader receives."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile

from run import check, fixtures, run

MODES = [("lexer", "-l", "-e1"), ("parser", "-t", "-e2"), ("semantics", "-s", "-e3")]
# Each milestone defaults to the diagnostics it understands. Only stage 4 emits IR.
ERRORS = [
    (b"@int x;", b"Line 1, col 1: illegal character (@)\n"),
    (b"int x = ;", b"Line 1, col 9: syntax error: ;\n"),
    (b"int x = y;", b"Line 1, col 9: Unknown symbol y\n"),
]

for stage in range(1, 5):
    with TemporaryDirectory() as work, ZipFile(f"dist/{stage}.zip") as archive:
        assert all("/" not in name for name in archive.namelist())
        archive.extractall(work)
        subprocess.run(["flex", "uccompiler.l"], cwd=work, check=True)
        if stage > 1:
            subprocess.run(["bison", "-y", "-d", "uccompiler.y"], cwd=work, check=True)
        sources = sorted(p.name for p in Path(work).glob("*.c"))
        subprocess.run([os.environ.get("CC", "cc"), "-std=c99", *sources, "-o", "uccompiler"],
                       cwd=work, check=True)
        compiler = Path(work).resolve() / "uccompiler"
        for folder, option, errors in MODES[:stage]:
            fixtures(folder, option, errors, compiler)
        for data, diagnostic in ERRORS[:stage]:
            check(f"milestone {stage} diagnostics", run([compiler], data), diagnostic)
        example = Path("examples/alphabet.uc").read_bytes()
        expected = run(["./uccompiler"], example) if stage == 4 else b""
        check(f"milestone {stage} default", run([compiler], example), expected)
        print(f"Milestone {stage} archive builds and runs")
