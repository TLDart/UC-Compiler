"""Write the four flat source archives specified for the UC milestones."""
from pathlib import Path
from shutil import copyfile
from zipfile import ZIP_DEFLATED, ZipFile, ZipInfo


def package(stage, files):
    with ZipFile(f"dist/{stage}.zip", "w") as archive:
        for name in files:
            source = Path(name).read_bytes()
            if stage == 1:
                source = source.replace(b"%{", b"%{\n#define LEX_ONLY", 1)
            if name == "main.c" and stage < 4:
                source = f"#define MILESTONE {stage}\n".encode() + source
            archive.writestr(ZipInfo(name), source, compress_type=ZIP_DEFLATED)


Path("dist").mkdir(exist_ok=True)
frontend = ["uccompiler.l", "uccompiler.y", "uc.h", "common.c", "main.c"]
package(1, ["uccompiler.l"])
package(2, frontend)
package(3, frontend + ["semantics.c"])
package(4, frontend + ["semantics.c", "llvm.c"])
copyfile("dist/4.zip", "dist/uccompiler.zip")
