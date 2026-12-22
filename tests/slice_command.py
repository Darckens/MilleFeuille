"""Runs mf slice and checks what it prints and its exit code."""
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

program = sys.argv[1]
workbooks = Path(sys.argv[2])
base = "http://schemas.openxmlformats.org"
main_ns = f'xmlns="{base}/spreadsheetml/2006/main"'
rel_ns = f"{base}/officeDocument/2006/relationships"
failures = []


def relations(*triples):
    body = "".join(f'<Relationship Id="{i}" Type="{rel_ns}/{t}" Target="{c}"/>' for i, t, c in triples)
    return f'<Relationships xmlns="{base}/package/2006/relationships">{body}</Relationships>'


def build(path, rows):
    parts = {
        "_rels/.rels": relations(("a", "officeDocument", "xl/workbook.xml")),
        "xl/_rels/workbook.xml.rels": relations(("s", "worksheet", "worksheets/s.xml")),
        "xl/workbook.xml": f"""<workbook {main_ns} xmlns:r="{rel_ns}">
            <sheets><sheet name="Stock" sheetId="1" r:id="s"/></sheets>
            <definedNames><definedName name="prix">Stock!$A$1</definedName></definedNames></workbook>""",
        "xl/worksheets/s.xml": f"<worksheet {main_ns}><sheetData>{rows}</sheetData></worksheet>",
    }
    with zipfile.ZipFile(path, "w") as z:
        for name, text in parts.items():
            z.writestr(name, text)


def check(arguments, code, out="", err=""):
    r = subprocess.run([program, "slice", *arguments], capture_output=True, encoding="utf-8")
    if (r.returncode, r.stdout, r.stderr) != (code, out, err):
        failures.append(f"{arguments[1:]}: code {r.returncode}, printed {r.stdout!r}, said {r.stderr!r}")


def lines(*text):
    return "".join(line + "\n" for line in text)


def counts(live, once, useless):
    return lines(live + " à recalculer à chaque scénario", once + " à calculer une seule fois", useless)


solar = workbooks / "solar_plant.xlsx"
check([solar, "--in", "prix", "--in", "indexation", "--out", "Synthese!B1"], 0,
      lines("entrée prix : Hypotheses!B3", "entrée indexation : Hypotheses!B4", "sortie Synthese!B1")
      + counts("101 formules", "124 formules", "28 formules inutiles"))
# in any order, the sheet written as in the workbook
check([solar, "--out", "projection!E26", "--in", "prix"], 0,
      lines("entrée prix : Hypotheses!B3", "sortie Projection!E26", "attention : prix ne change aucune sortie")
      + counts("0 formule", "25 formules", "228 formules inutiles"))
check([solar, "--in", "hypotheses!b9", "--out", "synthese!b2"], 0,
      lines("entrée Hypotheses!B9", "sortie Synthese!B2")
      + counts("51 formules", "174 formules", "28 formules inutiles"))

usage = lines("usage : mf read classeur.xlsx [--all]",
              "        mf slice classeur.xlsx --in cellule_ou_nom --out cellule_ou_nom")
for arguments in [[], [solar], [solar, "--in", "prix"], [solar, "--out", "Synthese!B1"],
                  [solar, "--in", "prix", "--out"], [solar, "--in", "prix", "--out", "Synthese!B1", "--all"],
                  [solar, "--in", "prix", "--to", "Synthese!B1"], [solar, "prix", "--out", "Synthese!B1"]]:
    check(arguments, 2, err=usage)

check(["nowhere.xlsx", "--in", "prix", "--out", "Synthese!B1"], 1,
      err="nowhere.xlsx : fichier introuvable, ou qui n'est pas un .xlsx\n")
check([solar, "--in", "prx", "--in", "B3", "--out", "Stok!B1"], 1,
      err=lines("entrée inconnue : prx", "entrée refusée : B3 : une seule cellule attendue, avec sa feuille",
                "sortie inconnue : Stok!B1"))
check([solar, "--in", "prx", "--out", "Synthese!B1"], 1, err="entrée inconnue : prx\n")
# the text of the user is kept
check([solar, "--in", "prix", "--out", "synthese!b99999999"], 1, err="sortie inconnue : synthese!b99999999\n")


def cell(ref, content):
    return f'<c r="{ref}">{content}</c>'


with tempfile.TemporaryDirectory() as folder:
    path = Path(folder) / "subject.xlsx"
    build(path, "<row>" + cell("A1", "<f>1+1</f>") + cell("B1", "<f>A1</f>") + cell("C1", "<f>NOW()</f>")
          + cell("D1", '<f t="array" ref="D1:D2">1</f>') + cell("E1", "<v>1</v>")
          + cell("G1", "<f>H1</f>") + cell("I1", '<f t="array" ref="H1:I1">1</f>') + "</row>")
    check([path, "--in", "Stock!A1", "--out", "Stock!B1"], 0,
          lines("entrée Stock!A1 : remplace une formule", "sortie Stock!B1")
          + counts("1 formule", "0 formule", "4 formules inutiles"))
    # a refused cell chosen as an input
    check([path, "--in", "prix", "--in", "Stock!C1", "--out", "Stock!B1"], 0,
          lines("entrée prix : Stock!A1, remplace une formule", "entrée Stock!C1 : remplace une formule",
                "sortie Stock!B1", "attention : Stock!C1 ne change aucune sortie")
          + counts("1 formule", "0 formule", "3 formules inutiles"))
    check([path, "--in", "Stock!D2", "--in", "Stock!E1", "--in", "Stock!E1", "--out", "Stock!E1",
           "--out", "Stock!F1", "--out", "Stock!D1", "--out", "Stock!B1", "--out", "Stock!B1"], 1,
          err=lines("entrée refusée : Stock!D2 : partie d'une matrice ou d'une table de données",
                    "entrée refusée : Stock!E1 : donnée deux fois", "sortie refusée : Stock!E1 : aussi une entrée",
                    "sortie refusée : Stock!F1 : pas de formule",
                    "sortie refusée : Stock!D1 : partie d'une matrice ou d'une table de données",
                    "sortie refusée : Stock!B1 : donnée deux fois"))
    build(Path(folder) / "small.xlsx", "<row>" + cell("A1", "<v>1</v>") + cell("B1", "<f>A1</f>")
          + cell("C1", "<f>A1</f>") + "</row>")
    check([Path(folder) / "small.xlsx", "--in", "prix", "--out", "Stock!B1"], 0,
          lines("entrée prix : Stock!A1", "sortie Stock!B1") + counts("1 formule", "0 formule", "1 formule inutile"))
    # an empty cell as an input is announced, a constant is not
    check([Path(folder) / "small.xlsx", "--in", "Stock!C9", "--in", "Stock!A1", "--out", "Stock!B1"], 0,
          lines("entrée Stock!C9 : cellule vide", "entrée Stock!A1", "sortie Stock!B1",
                "attention : Stock!C9 ne change aucune sortie") + counts("1 formule", "0 formule", "1 formule inutile"))
    build(Path(folder) / "empty.xlsx", "<row>" + cell("B1", "<f>A1</f>") + "</row>")
    check([Path(folder) / "empty.xlsx", "--in", "prix", "--out", "Stock!B1"], 0,
          lines("entrée prix : Stock!A1, cellule vide", "sortie Stock!B1")
          + counts("1 formule", "0 formule", "0 formule inutile"))
    # the refusals of the reader: the array is named from the cell that holds it
    check([path, "--in", "Stock!E1", "--out", "Stock!G1"], 1,
          err=lines("refus : la sortie Stock!G1 dépend d'une cellule refusée",
                    "refus en Stock!I1 : formule matricielle"))
    check([path, "--in", "Stock!E1", "--out", "Stock!C1"], 1,
          err=lines("refus : la sortie Stock!C1 dépend d'une cellule refusée",
                    "refus en Stock!C1 : fonction non gérée : NOW"))

print("\n".join(failures))
sys.exit(bool(failures))
