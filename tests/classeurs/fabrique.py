import csv
import re
import subprocess
import tempfile
import zipfile
from pathlib import Path
from xml.sax.saxutils import escape

from openpyxl import Workbook, load_workbook
from openpyxl.workbook.defined_name import DefinedName

ici = Path(__file__).parent
atelier = Path(tempfile.mkdtemp())
brut, cuit = atelier / "brut", atelier / "cuit"

# formule, valeur attendue selon les règles d'Excel
PIEGES = [
    ("=-2^2", 4),
    ("=0-2^2", -4),
    ("=2^3^2", 64),
    ("=2^-1", 0.5),
    ("=50%", 0.5),
    ("=200*10%", 20),
    ("=--TRUE", 1),
    ("=10-3-2", 5),
    ("=100/10/5", 2),
    ('=1+2&"a"', "3a"),
    ('="a"&1+2', "a3"),
    ('="dit ""oui"""', 'dit "oui"'),
    ("=1&2=\"12\"", True),
    ('="A"="a"', True),
    ("=1<>2", True),
    ("=2>=2", True),
    ("=TRUE+1", 2),
    ('="3"+4', 7),
    ("=1.5E+3", 1500),
    ("=.5+1", 1.5),
    ("=IF(FALSE,1)", False),
    ("=IF(TRUE,,5)", 0),
    ("=SUM(1,,2)", 3),
    ("=SUM( 1 , 2 )", 3),
    ("=1/0", "#DIV/0!"),
    ('=IFERROR(1/0,"rate")', "rate"),
    ("=IF(TRUE,1,1/0)", 1),
    ("=ROUND(2.5,0)", 3),
    ("=ROUND(-2.5,0)", -3),
    ("=H1+1", 1),
    ("=SUM($G$1:G3)", 6),
    ("=SUM(G1:G2,G3)", 6),
    ("='L''an 1'!A1*2", 84),
    ("=SUM('L''an 1'!A1:A2)", 50),
]


def grammaire():
    wb = Workbook()
    f = wb.active
    f.title = "Pieges"
    for i, (formule, _) in enumerate(PIEGES, 1):
        f.cell(i, 1, formule)
    for i in (1, 2, 3):
        f.cell(i, 7, i)
    an = wb.create_sheet("L'an 1")
    an["A1"], an["A2"] = 42, 8
    wb.save(brut / "grammaire.xlsx")


def recopie():
    wb = Workbook()
    f = wb.active
    f.title = "Stock"
    f["A1"], f["B1"], f["C1"] = "entrees", "sorties", "solde"
    f["E1"] = 0.02
    f["C2"] = 100
    for r in range(3, 503):
        f.cell(r, 1, (r * 37) % 50)
        f.cell(r, 2, (r * 23) % 41)
        f.cell(r, 3, f"=C{r-1}*(1-$E$1)+A{r}-B{r}")
    for c in range(7, 11):
        f.cell(1, c, c - 6)
        for r in range(3, 21):
            f.cell(r, c, f"=$A{r}*{'GHIJ'[c-7]}$1")
    wb.save(brut / "recopie.xlsx")
    partage(brut / "recopie.xlsx", ["C3:C502", "G3:J20"])


def centrale():
    wb = Workbook()
    h = wb.active
    h.title = "Hypotheses"
    lignes = [
        ("Puissance (MW)", 12, "puissance"),
        ("Heures equivalentes", 1250, "heures"),
        ("Prix de vente (EUR/MWh)", 68, "prix"),
        ("Indexation annuelle", 0.015, "indexation"),
        ("Degradation annuelle", 0.004, "degradation"),
        ("Investissement (EUR)", 9_000_000, "capex"),
        ("Charges annuelles (EUR)", 210_000, "charges"),
        ("Part de dette", 0.7, "part_dette"),
        ("Taux de dette", 0.042, "taux"),
        ("Duree de dette (ans)", 15, "duree"),
        ("Taux d'actualisation", 0.06, "actualisation"),
        ("Scenario de prix", 2, "scenario"),
    ]
    for r, (libelle, valeur, nom) in enumerate(lignes, 1):
        h.cell(r, 1, libelle)
        h.cell(r, 2, valeur)
        wb.defined_names[nom] = DefinedName(nom, attr_text=f"Hypotheses!$B${r}")
    for r, (n, nom, coef) in enumerate([(1, "bas", 0.8), (2, "central", 1), (3, "haut", 1.15)], 1):
        h.cell(r, 5, n), h.cell(r, 6, nom), h.cell(r, 7, coef)

    p = wb.create_sheet("Projection")
    for c, t in enumerate(["annee", "production", "tarif", "recettes", "charges",
                           "capital du", "interets", "remboursement", "flux", "couverture"], 1):
        p.cell(1, c, t)
    for r in range(2, 27):
        p.cell(r, 1, 1 if r == 2 else f"=A{r-1}+1")
        p.cell(r, 2, f"=puissance*heures*(1-degradation)^(A{r}-1)")
        p.cell(r, 3, f"=prix*(1+indexation)^(A{r}-1)*INDEX(Hypotheses!$G$1:$G$3,MATCH(scenario,Hypotheses!$E$1:$E$3,0))")
        p.cell(r, 4, f"=B{r}*C{r}")
        p.cell(r, 5, f"=charges*(1+indexation)^(A{r}-1)")
        p.cell(r, 6, "=capex*part_dette" if r == 2 else f"=F{r-1}-H{r-1}")
        p.cell(r, 7, f"=F{r}*taux")
        p.cell(r, 8, f"=IF(A{r}<=duree,capex*part_dette/duree,0)")
        p.cell(r, 9, f"=D{r}-E{r}-G{r}-H{r}")
        p.cell(r, 10, f'=IF(G{r}+H{r}>0.01,(D{r}-E{r})/(G{r}+H{r}),"")')

    s = wb.create_sheet("Synthese")
    for r, (t, f) in enumerate([
        ("VAN fonds propres", "=NPV(actualisation,Projection!I2:I26)-capex*(1-part_dette)"),
        ("Couverture minimale", "=MIN(Projection!J2:J26)"),
        ("Recettes cumulees", "=SUM(Projection!D2:D26)"),
        ("Verdict", '=IF(AND(B1>0,B2>=1.1),"finançable","à revoir")'),
    ], 1):
        s.cell(r, 1, t), s.cell(r, 2, f)
    wb.save(brut / "centrale.xlsx")


def refus():
    wb = Workbook()
    f = wb.active
    f.title = "Refus"
    for r, v in enumerate((1, 2, 3), 1):
        f.cell(r, 1, v)
    f["C1"] = "=SUM(OFFSET(A1,0,0,3,1))"
    f["C2"] = '=INDIRECT("A2")'
    f["C3"] = "=C4+1"
    f["C4"] = "=C3+1"
    f["C5"] = "=NOW()"
    f["C6"] = "=MEDIAN(A1:A3)"
    wb.save(brut / "refus.xlsx")


def tordu():
    """écrit à la main, pour les cas permis par le format que les autres classeurs n'ont pas"""
    norme = "http://schemas.openxmlformats.org"
    calcul = f'xmlns="{norme}/spreadsheetml/2006/main"'
    lien = f"{norme}/officeDocument/2006/relationships"

    def liens(*triplets):
        corps = "".join(f'<Relationship Id="{i}" Type="{lien}/{t}" Target="{c}"/>' for i, t, c in triplets)
        return f'<Relationships xmlns="{norme}/package/2006/relationships">{corps}</Relationships>'

    pieces = {
        "_rels/.rels": liens(("a", "officeDocument", "/xl/workbook.xml")),
        "xl/_rels/workbook.xml.rels": liens(
            ("x1", "worksheet", "worksheets/zoe.xml"), ("x2", "chartsheet", "chartsheets/dessin.xml"),
            ("x3", "worksheet", "/xl/worksheets/abel.xml"), ("x4", "sharedStrings", "sharedStrings.xml")),
        "xl/workbook.xml": f"""<workbook {calcul} xmlns:r="{lien}"><sheets>
            <sheet name="Première" sheetId="4" r:id="x1"/><sheet name="Dessin" sheetId="2" r:id="x2"/>
            <sheet name="Dernière" sheetId="9" r:id="x3"/></sheets><definedNames>
            <definedName name="seuil">Première!$A$2</definedName>
            <definedName name="seuil" localSheetId="2">Dernière!$A$3</definedName></definedNames></workbook>""",
        "xl/sharedStrings.xml": f"""<sst {calcul}><si><t>été &amp; &lt;hiver&gt;</t></si>
            <si><r><rPr><b/></rPr><t>gras</t></r><r><t xml:space="preserve"> puis maigre</t></r>
            <rPh sb="0" eb="1"><t>ignoré</t></rPh></si><si><t xml:space="preserve">   </t></si></sst>""",
        "xl/worksheets/zoe.xml": f"""<worksheet {calcul}><sheetData>
            <row r="1"><c r="A1" t="s"><v>0</v></c><c r="B1" t="s"><v>1</v></c><c r="C1" t="s"><v>2</v></c></row>
            <row><c><v>7</v></c><c><v>1.5E-7</v></c></row>
            <row r="5"><c><v>9</v></c><c r="D5" s="3"/></row></sheetData></worksheet>""",
        "xl/worksheets/abel.xml": f"""<worksheet {calcul}><sheetData>
            <row r="1"><c r="A1"><f t="array" ref="A1:A2">Première!A2:B2*2</f><v>14</v></c>
            <c r="C1"><f t="dataTable" ref="C1:C2" dt2D="0" dtr="0" r1="A3"/><v>1</v></c></row>
            <row r="2"><c r="A2"><v>14</v></c><c r="C2"><v>2</v></c></row>
            <row r="3"><c r="A3"><v>5</v></c></row></sheetData></worksheet>""",
        "xl/chartsheets/dessin.xml": f"<chartsheet {calcul}/>",
    }
    with zipfile.ZipFile(ici / "tordu.xlsx", "w", zipfile.ZIP_DEFLATED) as z:
        for nom, texte in pieces.items():
            z.writestr(nom, '<?xml version="1.0" encoding="UTF-8"?>\n' + texte)


def sans_ref():
    """tordu.xlsx, dont on abîme l'étendue d'une matrice puis d'une table de données"""
    with zipfile.ZipFile(ici / "tordu.xlsx") as z:
        pieces = {n: z.read(n).decode() for n in z.namelist()}
    for fichier, avant, apres in (("matrice_sans_ref.xlsx", ' ref="A1:A2"', ""),
                                  ("table_ref_illisible.xlsx", ' ref="C1:C2"', ' ref="C1:"')):
        with zipfile.ZipFile(ici / fichier, "w", zipfile.ZIP_DEFLATED) as z:
            for nom, texte in pieces.items():
                z.writestr(nom, texte.replace(avant, apres))


def retouche(chemin, sur_cellule):
    """repasse sur chaque cellule à formule des feuilles, sans toucher au reste du fichier"""
    with zipfile.ZipFile(chemin) as z:
        pieces = {n: z.read(n) for n in z.namelist()}
    for nom in pieces:
        m = re.fullmatch(r"xl/worksheets/sheet(\d+)\.xml", nom)
        if m:
            texte = pieces[nom].decode()
            pieces[nom] = re.sub(
                r'<c r="([A-Z]+\d+)"[^>]*>(<f.*?</f>|<f[^>]*/>)<v ?/?>(?:</v>)?</c>',
                lambda c: sur_cellule(int(m[1]) - 1, c[1], c[2]), texte).encode()
    with zipfile.ZipFile(chemin, "w", zipfile.ZIP_DEFLATED) as z:
        for nom, octets in pieces.items():
            z.writestr(nom, octets)


def partage(chemin, plages):
    dans = {}
    for si, plage in enumerate(plages):
        for ligne in Workbook().active[plage]:
            for c in ligne:
                dans[c.coordinate] = si

    def recoud(_, ref, f):
        if ref in dans:
            si = dans[ref]
            if plages[si].startswith(ref + ":"):
                f = f.replace("<f>", f'<f t="shared" ref="{plages[si]}" si="{si}">')
            else:
                f = f'<f t="shared" si="{si}"/>'
        return f'<c r="{ref}">{f}<v/></c>'

    retouche(chemin, recoud)


def memorise(nom, impose=None):
    calcule = load_workbook(cuit / nom, data_only=True)

    def remplit(feuille, ref, f):
        v = calcule.worksheets[feuille][ref].value
        if impose and feuille == 0:
            v = impose.get(ref, v)
        if v is None:
            v = ""
        if isinstance(v, bool):
            genre, v = ' t="b"', int(v)
        elif isinstance(v, str):
            genre = ' t="e"' if v.startswith("#") else ' t="str"'
        else:
            genre, v = "", repr(v)
        return f'<c r="{ref}"{genre}>{f}<v>{escape(str(v))}</v></c>'

    retouche(brut / nom, remplit)


if __name__ == "__main__":
    brut.mkdir(), cuit.mkdir()
    for fabrique in (grammaire, recopie, centrale, refus):
        fabrique()
    tordu()
    sans_ref()
    subprocess.run(["soffice", "--headless", "--convert-to", "xlsx:Calc MS Excel 2007 XML",
                    "--outdir", cuit, *sorted(brut.glob("*.xlsx"))],
                   check=True, stdout=subprocess.DEVNULL)

    calc = load_workbook(cuit / "grammaire.xlsx", data_only=True)["Pieges"]
    for i, (formule, attendu) in enumerate(PIEGES, 1):
        if calc.cell(i, 1).value != attendu:
            raise SystemExit(f"désaccord sur {formule} : {calc.cell(i, 1).value!r}")

    memorise("grammaire.xlsx", {f"A{i}": v for i, (_, v) in enumerate(PIEGES, 1)})
    memorise("recopie.xlsx")
    memorise("centrale.xlsx")
    for f in brut.glob("*.xlsx"):
        (ici / f.name).write_bytes(f.read_bytes())
    with open(ici / "grammaire.csv", "w", newline="") as sortie:
        ecrit = csv.writer(sortie)
        ecrit.writerow(["cellule", "formule", "attendu"])
        ecrit.writerows((f"A{i}", f, v) for i, (f, v) in enumerate(PIEGES, 1))
