"""Damages a workbook at random and checks that mf fails cleanly, without crashing."""
import io
import random
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

program, model = sys.argv[1:3]
rounds = int(sys.argv[3]) if len(sys.argv) > 3 else 60

rng = random.Random(4)
intact = Path(model).read_bytes()
with zipfile.ZipFile(io.BytesIO(intact)) as z:
    parts = {n: z.read(n) for n in z.namelist()}


def scratch(content, choices):
    content = bytearray(content)
    for _ in range(3):
        content[rng.randrange(len(content))] = rng.choice(choices)
    return bytes(content)


def damaged_zip():
    return scratch(intact, range(256))


def damaged_xml():
    victim = rng.choice(list(parts))
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w") as z:
        for name, content in parts.items():
            z.writestr(name, scratch(content, b'0<>/"A9 -n') if name == victim else content)
    return buffer.getvalue()


with tempfile.TemporaryDirectory() as folder:
    subject = Path(folder) / "subject.xlsx"
    for turn in range(rounds):
        subject.write_bytes(damaged_zip() if turn % 2 else damaged_xml())
        r = subprocess.run([program, "read", subject, "--all"], capture_output=True)
        # asan exits with code 1 too, so its messages are read
        if r.returncode not in (0, 1) or b"Sanitizer" in r.stderr or b"runtime error" in r.stderr:
            Path("failing.xlsx").write_bytes(subject.read_bytes())
            sys.exit(f"round {turn}, code {r.returncode}, file kept in failing.xlsx\n"
                     + r.stderr.decode(errors="replace")[-2000:])
