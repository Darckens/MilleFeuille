"""Checks a commit message file, or with --range the messages of a range of commits."""
import re
import subprocess
import sys
from pathlib import Path

TYPES = "build|chore|ci|docs|feat|fix|perf|refactor|revert|style|test"
SCOPES = "model|reader|formula|graph|codegen|batch|cli|ci|repo"
HEADER = re.compile(rf"({TYPES})\(({SCOPES})\)!?: [^A-Z\s].*[^.\s]")
ATTRIBUTION = re.compile(r"^\s*(co-authored|assisted|generated|written)-by\s*:", re.IGNORECASE)
# git writes its help in comment lines, and the diff of a verbose commit below this line
SCISSORS = re.compile(r"^# -+ >8 -+$", re.MULTILINE)


def problems(raw):
    lines = [line for line in SCISSORS.split(raw)[0].splitlines() if not line.startswith("#")]
    while lines and not lines[0].strip():
        lines.pop(0)
    header = lines[0] if lines else ""
    found = []
    if not HEADER.fullmatch(header):
        found.append(f"expected type(scope): subject in lower case, without a final dot: {header!r}")
    if len(header) > 72:
        found.append(f"the header has {len(header)} characters, 72 at most")
    if len(lines) > 1 and lines[1].strip():
        found.append("the line after the header must be empty")
    if any(ATTRIBUTION.match(line) for line in lines):
        found.append("the message carries an attribution trailer")
    return found


def messages(revisions):
    log = subprocess.run(["git", "log", "--no-merges", "--format=%B%x00", revisions],
                         check=True, capture_output=True, encoding="utf-8").stdout
    return [m for m in log.split("\0") if m.strip()]


if __name__ == "__main__":
    if sys.argv[1] == "--range":
        raws = messages(sys.argv[2])
    else:
        raws = [Path(sys.argv[1]).read_text(encoding="utf-8")]
    found = [p for raw in raws for p in problems(raw)]
    print("\n".join(found))
    sys.exit(bool(found))
