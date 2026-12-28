"""Build a project-local makerom with separate tool and CIA version identifiers."""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile

PIN = "446bd23919b7e9fa10540a784202d388a0b93ef4d7165f3990481edd2aa2f946"
ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / "build/makerom-0.19.0"


def prepare(archive):
    if hashlib.sha256(archive.read_bytes()).hexdigest() != PIN:
        raise SystemExit("Expected the upstream makerom-v0.19.0 source archive. See docs/build.md.")
    with tempfile.TemporaryDirectory(prefix="mist-harbor-makerom-") as folder:
        src = Path(folder)
        subprocess.run(["tar", "-xzf", archive.resolve(), "--strip-components=2", "-C", src,
                        "Project_CTR-makerom-v0.19.0/makerom/"], check=True)
        # version.h macros also replace the enum indices in user_settings.c.
        # Qualify only the tool's banner, preserving the CIA parser's enum names.
        header = src / "src/version.h"
        settings = src / "src/user_settings.c"
        header.write_text(header.read_text().replace("VER_MAJOR", "APP_VER_MAJOR")
                          .replace("VER_MINOR", "APP_VER_MINOR"))
        settings.write_text(settings.read_text().replace(
            "APP_NAME, VER_MAJOR, VER_MINOR, VER_PATCH",
            "APP_NAME, APP_VER_MAJOR, APP_VER_MINOR, VER_PATCH"))
        subprocess.run(["make", "-j3", "deps"], cwd=src, check=True)
        subprocess.run(["make", "-j3"], cwd=src, check=True)
        (DEST / "bin").mkdir(parents=True, exist_ok=True)
        shutil.copy2(src / "LICENSE", DEST)
        with tempfile.TemporaryDirectory(dir=DEST) as staging:
            staged = Path(staging) / "makerom"
            shutil.copy2(src / "bin/makerom", staged)
            staged.replace(DEST / "bin/makerom")
        print("Built", DEST / "bin/makerom")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    prepare(parser.parse_args().archive)
