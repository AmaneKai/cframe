#!/usr/bin/env python3
"""Fail if a sentence on the website is longer than 20 words."""
import pathlib
import re
import sys

LIMIT = 20


def prose(text: str) -> str:
    text = re.sub(r"```.*?```", "\n\n", text, flags=re.S)    # code blocks
    keep = []
    for line in text.split("\n"):
        line = line.strip()
        if line.startswith(("#", "|")):                       # headings and tables
            line = ""
        elif line.startswith("> "):
            line = line[2:]
        elif re.match(r"^(-|\d+\.) ", line):
            line = "\n\n" + line.split(" ", 1)[1]
        keep.append(line)
    text = "\n".join(keep).replace("*", "")
    return re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", text)       # links


def main() -> int:
    bad = 0
    for page in sorted((pathlib.Path(__file__).parent / "src").rglob("*.md")):
        for block in re.split(r"\n\s*\n", prose(page.read_text())):
            for sentence in re.split(r"(?<=[.?!:])\s+", " ".join(block.split())):
                words = re.sub(r"`[^`]*`", "x", sentence).split()
                if page.name != "SUMMARY.md" and len(words) > LIMIT:
                    bad += 1
                    print(f"{page.name}: {len(words)} words: {sentence}")
    print("wording: all sentences are 20 words or fewer" if not bad else f"wording: {bad} long sentences")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
