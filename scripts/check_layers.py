"""Checks every #include of src against the diagram of docs/architecture.md."""
import re
import sys
from pathlib import Path

ALLOWED = {
    "model": set(),
    "reader": {"model"},
    "formula": {"model"},
    "graph": {"formula", "model"},
    "codegen": {"graph", "formula", "model"},
    # compiled into the generated programs: no module may include it
    "runtime": set(),
    "cli": {"reader", "formula", "graph", "codegen", "model"},
}
# headers and the only module that may see them
PRIVATE = {"pugixml.hpp": "reader", "miniz.h": "reader", "codegen/runtime_text.h": "codegen"}

INCLUDE = re.compile(r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', re.MULTILINE)


def problems(src):
    found = []
    for path in sorted(p for p in src.rglob("*") if p.suffix in (".h", ".cpp")):
        module = path.relative_to(src).parts[0]
        if module not in ALLOWED:
            found.append(f"{path}: unknown module {module}")
            continue
        for bracket, target in INCLUDE.findall(path.read_text(encoding="utf-8")):
            if target in PRIVATE:
                if module != PRIVATE[target] or path.suffix == ".h":
                    found.append(f"{path}: {target} must stay inside the .cpp files of {PRIVATE[target]}")
            elif bracket == '"':
                other = target.split("/")[0]
                if other != module and other not in ALLOWED[module]:
                    found.append(f"{path}: {module} may not include {target}")
    return found


if __name__ == "__main__":
    found = problems(Path(sys.argv[1]))
    print("\n".join(found))
    sys.exit(bool(found))
