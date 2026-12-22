"""Checks the rules of CONTRIBUTING.md that a machine can check."""
import re
import sys
from pathlib import Path

MAX_LINES = 300
# the only source file allowed to hold sentences for the user
MESSAGES = "messages_fr.cpp"

COMMENT_RULES = [
    (re.compile(r"(//|#)\s*[-=*#_~]{4,}"), "separator"),
    (re.compile(r"(//|#).*(<-|←|<==)"), "narrates a change"),
    (re.compile(r"(//|#)\s*(modified|changed|added|updated|fixed)\b", re.IGNORECASE), "narrates a change"),
    (re.compile(r"(//|#).*\b(TODO|FIXME)\b(?!\s*\(#\d+\))"), "TODO without a ticket, write TODO (#12)"),
]


def problems(root):
    found = []
    files = [p for folder in ("src", "tests", "scripts") for p in sorted((root / folder).rglob("*"))
             if p.suffix in (".h", ".cpp", ".py") and p.name != Path(__file__).name]
    for path in files:
        lines = path.read_text(encoding="utf-8").splitlines()
        name = path.relative_to(root)
        if len(lines) > MAX_LINES and name.parts[0] == "src":
            found.append(f"{name}: {len(lines)} lines, {MAX_LINES} at most")
        for number, line in enumerate(lines, 1):
            for rule, reason in COMMENT_RULES:
                if rule.search(line):
                    found.append(f"{name}:{number}: {reason}")
            if name.parts[0] == "src" and path.name != MESSAGES and not line.isascii():
                found.append(f"{name}:{number}: text for the user belongs in {MESSAGES}")
    return found


if __name__ == "__main__":
    found = problems(Path(sys.argv[1]))
    print("\n".join(found))
    sys.exit(bool(found))
