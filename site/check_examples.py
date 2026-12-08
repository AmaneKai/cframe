#!/usr/bin/env python3
"""Compile and run every example of the website against df.h.

    python3 site/check_examples.py          fail if an example does not build, run or match
    python3 site/check_examples.py --write  record the output of every example
"""
import os
import pathlib
import subprocess
import sys
import tempfile
import shutil

SITE = pathlib.Path(__file__).resolve().parent
ROOT = SITE.parent
CC = os.environ.get("CC", "cc")
FLAGS = ["-std=c11", "-Wall", "-Wextra", "-Wpedantic", "-Werror", "-I", str(ROOT)]


def run_one(source: pathlib.Path, work: pathlib.Path):
    exe = work / source.stem
    built = subprocess.run([CC, *FLAGS, str(source), "-o", str(exe)], capture_output=True, text=True)
    if built.returncode:
        return None, "does not compile:\n" + built.stderr
    ran = subprocess.run([str(exe)], cwd=work, capture_output=True, text=True, timeout=30)
    if ran.returncode:
        return None, f"exit code {ran.returncode}:\n{ran.stdout}{ran.stderr}"
    return ran.stdout, None


def main() -> int:
    write = "--write" in sys.argv
    failures = 0
    sources = sorted((SITE / "examples").glob("*.c"))
    with tempfile.TemporaryDirectory() as tmp:
        work = pathlib.Path(tmp)
        shutil.copytree(SITE / "examples" / "data", work / "data")
        for source in sources:
            output, error = run_one(source, work)
            expected = source.with_suffix(".out")
            if error is None and write:
                expected.write_text(output)
            elif error is None and (not expected.exists() or expected.read_text() != output):
                error = "output differs from " + expected.name + ":\n" + output
            if error:
                failures += 1
                print(f"FAIL {source.name}: {error}")
    print(f"{len(sources) - failures} of {len(sources)} examples are correct")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
