"""Proves that the repository checks refuse what they claim to refuse."""
import sys
import tempfile
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).parent.parent / "scripts"))

import check_commit_message
import check_hygiene
import check_layers


class Tree(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)

    def write(self, name, text):
        path = self.root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")


class Layers(Tree):
    def test_accepts_the_diagram(self):
        self.write("src/reader/a.cpp", '#include <pugixml.hpp>\n#include "model/b.h"\n')
        self.write("src/cli/a.cpp", '#include <cstdio>\n#include "reader/b.h"\n#include "formula/c.h"\n#include "graph/d.h"\n')
        self.write("src/codegen/a.cpp", '#include "codegen/runtime_text.h"\n#include "graph/d.h"\n')
        self.write("src/runtime/a.h", "#include <cmath>\n")
        self.assertEqual(check_layers.problems(self.root / "src"), [])

    def test_refuses_the_rest(self):
        for name, text in [("model/a.cpp", '#include "reader/b.h"'), ("formula/a.cpp", '#include "reader/b.h"'),
                           ("cli/a.cpp", "#include <miniz.h>"), ("reader/a.h", "#include <pugixml.hpp>"),
                           ("helpers/a.h", ""), ("runtime/a.h", '#include "model/b.h"'),
                           ("codegen/a.cpp", '#include "runtime/runtime.h"'),
                           ("cli/a.cpp", '#include "codegen/runtime_text.h"')]:
            with self.subTest(name):
                self.setUp()
                self.write("src/" + name, text)
                self.assertEqual(len(check_layers.problems(self.root / "src")), 1)


class Hygiene(Tree):
    def test_accepts_plain_code(self):
        self.write("src/model/a.cpp", "// strtod also accepts nan\nint a; // TODO (#12) wider\n")
        self.write("src/cli/messages_fr.cpp", 'const char *a = "refusée";\n')
        self.assertEqual(check_hygiene.problems(self.root), [])

    def test_refuses_the_rest(self):
        for text in ["// " + "-" * 8, "// FIX" + "ME later", "// add" + "ed a check", "int a; // here <" + "-",
                     '"refusée"', "\n" * 301]:
            with self.subTest(text[:20]):
                self.setUp()
                self.write("src/model/a.cpp", text)
                self.assertEqual(len(check_hygiene.problems(self.root)), 1)


class CommitMessage(unittest.TestCase):
    def test_accepts_the_convention(self):
        for text in ["feat(reader): read data tables\n", "fix(cli)!: rename --all\n\nWhy.\n# help\n"]:
            self.assertEqual(check_commit_message.problems(text), [])

    def test_refuses_the_rest(self):
        for text in ["", "read data tables", "feat: read data tables", "feat(web): read data tables",
                     "feat(reader): Read data tables", "feat(reader): read data tables.",
                     "feat(reader): " + "a" * 60, "feat(reader): read data tables\nWhy.",
                     "feat(reader): read data tables\n\nCo-" + "authored-by: someone"]:
            with self.subTest(text):
                self.assertEqual(len(check_commit_message.problems(text)), 1)


if __name__ == "__main__":
    unittest.main()
