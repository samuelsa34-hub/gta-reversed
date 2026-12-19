#!/usr/bin/env python3
"""Build living-world-launcher.pyz (needs only Python 3.10+, no dependencies)."""
import shutil
import sys
import tempfile
import zipapp
from pathlib import Path

HERE = Path(__file__).resolve().parent


def build(output: Path) -> Path:
    with tempfile.TemporaryDirectory() as tmp:
        shutil.copytree(HERE / "lw_launcher", Path(tmp) / "lw_launcher",
                        ignore=shutil.ignore_patterns("__pycache__", "*.pyc"))
        zipapp.create_archive(tmp, output, interpreter="/usr/bin/env python3", main="lw_launcher.cli:entry")
    return output


if __name__ == "__main__":
    print(build(Path(sys.argv[1] if len(sys.argv) > 1 else "living-world-launcher.pyz")))
