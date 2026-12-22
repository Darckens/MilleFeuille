"""Builds small workbooks with damaged numbers and checks what mf says of each."""
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

program = sys.argv[1]
base = "http://schemas.openxmlformats.org"
main_ns = f'xmlns="{base}/spreadsheetml/2006/main"'
rel_ns = f"{base}/officeDocument/2006/relationships"


def relations(*triples):
    body = "".join(f'<Relationship Id="{i}" Type="{rel_ns}/{t}" Target="{c}"/>' for i, t, c in triples)
    return f'<Relationships xmlns="{base}/package/2006/relationships">{body}</Relationships>'


# a chart sheet comes before the sheet of cells, and counts in localSheetId
def build(path, rows, name_attributes="", after_names="", other="chartsheet"):
    parts = {
        "_rels/.rels": relations(("a", "officeDocument", "xl/workbook.xml")),
        "xl/_rels/workbook.xml.rels": relations(
            ("c", other, "chartsheets/c.xml"), ("s", "worksheet", "worksheets/s.xml"),
            ("t", "sharedStrings", "sharedStrings.xml")),
        "xl/workbook.xml": f"""<workbook {main_ns} xmlns:r="{rel_ns}"><sheets>
            <sheet name="Dessin" sheetId="1" r:id="c"/><sheet name="Stock" sheetId="2" r:id="s"/></sheets>
            <definedNames><definedName name="prix"{name_attributes}>Stock!$A$1</definedName></definedNames>
            {after_names}</workbook>""",
        "xl/sharedStrings.xml": f"<sst {main_ns}><si><t>a</t></si><si><t>b</t></si></sst>",
        "xl/chartsheets/c.xml": f"<chartsheet {main_ns}/>",
        "xl/worksheets/s.xml": f"<worksheet {main_ns}><sheetData>{rows}</sheetData></worksheet>",
    }
    with zipfile.ZipFile(path, "w") as z:
        for name, text in parts.items():
            z.writestr(name, text)


def shared(si, text=""):
    return f'<f t="shared" si="{si}">{text}</f>'


def row(cells, attributes=""):
    return f"<row{attributes}>{cells}</row>"


def cell(ref, content, attributes=""):
    position = f' r="{ref}"' if ref else ""
    return f"<c{position}{attributes}>{content}</c>"


def good(cells, formulas=""):
    return f"Dessin : 0 cellules, dont 0 calculées\nStock : {cells} cellules, dont {formulas or '0 calculées'}\n1 noms définis\n"


def group_refused(ref):
    return f"refus en Stock!{ref} : groupe de formules partagées introuvable ou ambigu\n"


one_ready = "1 formule prête à calculer\n"
one_cell = row(cell("A1", "<v>1</v>"))
failures = []


def check(label, rows, code, expected, name_attributes="", **parts):
    with tempfile.TemporaryDirectory() as folder:
        path = Path(folder) / "subject.xlsx"
        build(path, rows, name_attributes, **parts)
        r = subprocess.run([program, "read", path], capture_output=True, encoding="utf-8", errors="replace")
        # a refusal of the whole workbook starts with its path
        said = r.stdout if r.returncode == 0 else r.stderr.replace(f"{path} : ", "", 1)
        if r.returncode != code or said != expected:
            failures.append(f"{label}: code {r.returncode}, said {said!r}")


# the text and its follower carry the same damaged number, which must not join them
for si in ["abc", "", "1.5", "-", "+0", " 0", "0 ", "-1", "3000000000"]:
    rows = row(cell("A1", shared(si, "1+1")) + cell("B1", shared(si)))
    check(f"si [{si}]", rows, 0, good(2, "2 calculées, 1 formule différente") + group_refused("B1") + one_ready)

# a damaged number must not send a cell to the group 0 either
for si in ["abc", "", "-"]:
    rows = row(cell("A1", shared("0", "1+1")) + cell("B1", shared(si)))
    check(f"follower si [{si}]", rows, 0, good(2, "2 calculées, 1 formule différente") + group_refused("B1") + one_ready)

rows = row(cell("A1", shared("2147483647", "1+1")) + cell("B1", shared("2147483647")))
check("largest si", rows, 0, good(2, "2 calculées, 1 formule différente") + "2 formules prêtes à calculer\n")

position = "position incomprise dans la feuille Stock : "
for r in ["-2147483648", "0", "1048577", "2x", "", "1.5", " 2", "+2", "3000000000"]:
    check(f"row [{r}]", row(cell("", "<f>A1</f>"), f' r="{r}"'), 1, position + r + "\n")

check("row after the last one", row("", ' r="1048576"') + one_cell.replace(' r="A1"', ""), 1,
      position + "1048577\n")
check("column after the last one", row(cell("XFD1", "<v>1</v>") + cell("", "<v>1</v>")), 1,
      position + "16385\n")
check("last row and column", row(cell("XFD1048576", "<v>1</v>"), ' r="1048576"'), 0, good(1))
check("positions left out", row(cell("", "<v>1</v>") * 2) + row(cell("", "<v>2</v>")), 0, good(3))

value = "valeur incomprise dans Stock!A1\n"
for index in ["1.5", "-0", "+1", " 1", "1 ", "1e0", "2", "abc", "", "3000000000"]:
    check(f"shared text [{index}]", row(cell("A1", f"<v>{index}</v>", ' t="s"')), 1, value)
check("shared text", row(cell("A1", "<v>1</v>", ' t="s"')), 0, good(1))

scope = "portée incomprise pour le nom prix\n"
for sheet in ["abc", "", "-1", "1.0", " 1", "+1", "2", "3000000000"]:
    check(f"localSheetId [{sheet}]", one_cell, 1, scope, f' localSheetId="{sheet}"')
for sheet in ["0", "1"]:
    check(f"localSheetId {sheet}", one_cell, 0, good(1), f' localSheetId="{sheet}"')
check("no localSheetId", one_cell, 0, good(1))

# refused after the trees are read, so its formula is still counted
check("unknown name", row(cell("A1", "<f>nope</f>")), 0,
      good(1, "1 calculées, 1 formule différente") + "refus en Stock!A1 : nom inconnu : nope\n"
      + "0 formule prête à calculer\n")

# nothing says which of two cells at the same place is right, and the empty one counts too
twins = {"value": "<v>5</v>", "nothing": "", "formula": "<f>1+1</f>", "array": '<f t="array" ref="A1">1</f>'}
for one, first in twins.items():
    for two, second in twins.items():
        rows = row(cell("A1", first) + cell("B1", "<v>1</v>")) + row(cell("A1", second))
        check(f"{one} then {two}", rows, 1, "refus en Stock!A1 : cellule présente deux fois\n")
check("twice, once without a position", row(cell("", "<v>1</v>") + cell("A1", "")), 1,
      "refus en Stock!A1 : cellule présente deux fois\n")
check("neighbours", row(cell("A1", "<v>1</v>") + cell("B1", "")) + row(cell("A2", "") + cell("B2", "<v>1</v>")), 0, good(2))

# B1 reads a result of the refused formula of A1, whatever the file says of A2, then the cell below
for kind, reason in [("array", "formule matricielle"), ("dataTable", "table de données"),
                     ("other", "type de formule inconnu")]:
    refused = cell("A1", f'<f t="{kind}" ref="A1:A2">1</f><v>1</v>')
    for label, covered, cells in [("absent", "", 2), ("without a value", cell("A2", ""), 2),
                                  ("with a value", cell("A2", "<v>1</v>"), 3)]:
        for read, said in [("A2", "0 formule prête à calculer, 1 bloquée par un refus\n"), ("A3", one_ready)]:
            rows = row(refused + cell("B1", f"<f>{read}</f>")) + row(covered)
            check(f"{read} read, A2 of {kind} {label}", rows, 0,
                  good(cells, f"{cells} calculées, 1 formule différente") + f"refus en Stock!A1 : {reason}\n" + said)

check("array that covers another cell than its own", row(cell("A1", '<f t="array" ref="A2">1</f>') + cell("B1", "<f>A2</f>")), 0,
      good(2, "2 calculées, 1 formule différente")
      + "refus en Stock!A1 : formule matricielle\n0 formule prête à calculer, 1 bloquée par un refus\n")

# arrays of one cell are common, and must not use up the reads of the whole workbook
many = range(1, 15001)
rows = "".join(row(cell(f"A{r}", f'<f t="array" ref="A{r}">1</f>') + cell(f"B{r}", "<f>$C$1</f>")) for r in many)
check("many arrays of one cell", rows, 0,
      good(30000, "30000 calculées, 1 formule différente")
      + "".join(f"refus en Stock!A{r} : formule matricielle\n" for r in many) + "15000 formules prêtes à calculer\n")

check("cycle", row(cell("A1", "<f>B1</f>") + cell("B1", "<f>A1</f>")), 0,
      good(2, "2 calculées, 2 formules différentes")
      + "refus en Stock!A1 : calcul circulaire : Stock!A1, Stock!B1\n0 formule prête à calculer\n")

# a sheet of another kind has no cell to read, and its name in small letters is the same sheet
for other in ["chartsheet", "dialogsheet", "xlMacrosheet"]:
    check(f"a {other} that is read", row(cell("A1", "<f>dessin!A1+1</f>") + cell("B1", "<f>1+1</f>")), 0,
          good(2, "2 calculées, 2 formules différentes")
          + "refus en Stock!A1 : pas une feuille de calcul : Dessin\n" + one_ready, other=other)

setting = "<calcPr calcId='1' fullPrecision='{}'/>"
for value in ["0", "false"]:
    check(f"fullPrecision {value}", one_cell, 1,
          "classeur calculé avec la précision affichée : mf donnerait d'autres résultats\n", after_names=setting.format(value))
for value in ["", "2", "no", "FALSE", " 0", "00"]:
    check(f"fullPrecision [{value}]", one_cell, 1, f'réglage incompris : fullPrecision="{value}"\n',
          after_names=setting.format(value))
for text in [setting.format("1"), setting.format("true"), "<calcPr calcId='1'/>"]:
    check(text, one_cell, 0, good(1), after_names=text)
check("two settings", one_cell, 1, 'réglage incompris : fullPrecision="2"\n',
      after_names=setting.format("1") + setting.format("2"))

print("\n".join(failures))
sys.exit(bool(failures))
