"""abîme un classeur au hasard et vérifie que mf échoue proprement, sans planter"""
import io
import random
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

programme, modele = sys.argv[1:3]
tours = int(sys.argv[3]) if len(sys.argv) > 3 else 60

hasard = random.Random(4)
intact = Path(modele).read_bytes()
with zipfile.ZipFile(io.BytesIO(intact)) as z:
    pieces = {n: z.read(n) for n in z.namelist()}


def gratte(octets, choix):
    octets = bytearray(octets)
    for _ in range(3):
        octets[hasard.randrange(len(octets))] = hasard.choice(choix)
    return bytes(octets)


def zip_abime():
    return gratte(intact, range(256))


def xml_abime():
    victime = hasard.choice(list(pieces))
    tampon = io.BytesIO()
    with zipfile.ZipFile(tampon, "w") as z:
        for nom, octets in pieces.items():
            z.writestr(nom, gratte(octets, b'0<>/"A9 -n') if nom == victime else octets)
    return tampon.getvalue()


with tempfile.TemporaryDirectory() as dossier:
    cobaye = Path(dossier) / "cobaye.xlsx"
    for tour in range(tours):
        cobaye.write_bytes(zip_abime() if tour % 2 else xml_abime())
        r = subprocess.run([programme, "lire", cobaye, "--tout"], capture_output=True)
        # asan sort lui aussi avec le code 1, d'où la lecture des messages
        if r.returncode not in (0, 1) or b"Sanitizer" in r.stderr or b"runtime error" in r.stderr:
            Path("cobaye.xlsx").write_bytes(cobaye.read_bytes())
            sys.exit(f"tour {tour}, code {r.returncode}, fichier gardé dans cobaye.xlsx\n"
                     + r.stderr.decode(errors="replace")[-2000:])
