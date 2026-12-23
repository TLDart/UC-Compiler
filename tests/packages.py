"""Compile each archive in isolation with only the files a grader receives."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
from zipfile import ZipFile


MODES = [("-l", "lexer"), ("-t", "parser"), ("-s", "semantics")]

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
        example = Path("examples/alphabet.uc").read_bytes()
        for option, folder in MODES[:stage]:
            got = subprocess.check_output(["./uccompiler", option], cwd=work, input=example)
            assert got == Path("tests/fixtures", folder, "alphabet.out").read_bytes(), (stage, option)
        default = subprocess.check_output(["./uccompiler"], cwd=work, input=example)
        expected = subprocess.check_output(["./uccompiler"], input=example) if stage == 4 else b""
        assert default == expected, stage
        print(f"Milestone {stage} archive builds and runs")
