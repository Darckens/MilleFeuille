"""Runs mf build, then the programs it writes, and compares them with the values of the workbooks."""
import math
import os
import re
import signal
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

sys.dont_write_bytecode = True
from small_workbook import cell, write_workbook

mf = Path(sys.argv[1]).resolve()
workbooks = Path(sys.argv[2]).resolve()
folder = tempfile.TemporaryDirectory()
root = Path(folder.name)
failures = []


def lines(*text):
    return "".join(line + "\n" for line in text)


def expect(label, got, wanted):
    if got != wanted:
        failures.append(f"{label}: got {got!r}, wanted {wanted!r}")


def run(program, *arguments, cxx=None, path=None, **options):
    environment = dict(os.environ)
    if cxx is not None:
        environment["CXX"] = str(cxx)
    if path is not None:
        environment["PATH"] = str(path)
    r = subprocess.run([program, *arguments], capture_output=True, cwd=root, env=environment, **options)
    return r.returncode, r.stdout.decode(), r.stderr.decode()


def build(workbook, inputs, outputs, program, **options):
    chosen = [a for i in inputs for a in ("--in", i)] + [a for o in outputs for a in ("--out", o)]
    return run(mf, "build", workbook, *chosen, "-o", program, **options)


def written(program, *warnings):
    return 0, lines(*warnings, f"programme écrit : {program}, son code est dans {program}.cpp"), ""


def idle(place):
    return f"attention : {place} ne change aucune sortie"


def results(label, program, *arguments):
    code, out, err = run(root / program, *arguments)
    expect(f"{label}, exit", (code, err), (0, ""))
    return dict(line.split("\t") for line in out.splitlines())


def compare(label, got, wanted):
    """Numbers within 1e-12, the rest exactly."""
    expect(f"{label}, places", list(got), list(wanted))
    for place, value in wanted.items():
        text = got.get(place, "")
        try:
            same = math.isclose(float(text), float(value), rel_tol=1e-12)
        except ValueError:
            same = text == value
        if not same:
            failures.append(f"{label}, {place}: {text}, wanted {value}")


def saved(name, sheet):
    """The formulas and the saved values, read again with none of the code of mf."""
    with zipfile.ZipFile(workbooks / name) as z:
        text = z.read(f"xl/worksheets/sheet{sheet}.xml").decode()
    found = re.findall(r'<c r="([A-Z]+\d+)"[^>]*>(?:<f[^>]*/>|<f[^>]*>([^<]*)</f>)<v>([^<]*)</v>', text)
    return {ref: formula for ref, formula, _ in found}, {ref: value for ref, _, value in found}


def check_grammar():
    refs = [f"A{r}" for r in [*range(1, 10), 17, 19, 20, 25, 30, 33]]
    values = saved("grammar.xlsx", 1)[1]
    expect("grammar", build(workbooks / "grammar.xlsx", ["Pieges!Z99"], ["Pieges!" + r for r in refs], "grammar"),
           written("grammar", idle("Pieges!Z99")))
    compare("grammar", results("grammar", "grammar"), {"Pieges!" + r: values[r] for r in refs})
    # the 19 others, each named once
    others = [r for r in values if r not in refs]
    code, _, err = build(workbooks / "grammar.xlsx", ["Pieges!Z99"], ["Pieges!" + r for r in others], "none")
    named = re.findall(r"^refus en Pieges!(A\d+) : mf ne sait pas encore calculer cette cellule", err, re.MULTILINE)
    expect("grammar, others", (code, len(err.splitlines()), sorted(named)), (1, 19, sorted(others)))


def check_filled_down():
    values = saved("filled_down.xlsx", 1)[1]
    expect("filled_down, formulas", len(values), 572)
    expect("filled_down", build(workbooks / "filled_down.xlsx", ["Stock!E1"], ["Stock!" + r for r in values], "filled"),
           written("filled"))
    code = (root / "filled.cpp").read_text()
    expect("filled_down, functions", code.count("\nstatic Value f"), 2)
    compare("filled_down", results("filled_down", "filled"), {"Stock!" + r: v for r, v in values.items()})
    # the filled column again, by hand, with another rate
    stock = {"C2": 100}
    for r in range(3, 503):
        stock[f"C{r}"] = stock[f"C{r-1}"] * (1 - 0.05) + (r * 37) % 50 - (r * 23) % 41
    got = results("filled_down, 0.05", "filled", "0.05")
    compare("filled_down, 0.05", {p: v for p, v in got.items() if p[6] == "C"},
            {f"Stock!C{r}": stock[f"C{r}"] for r in range(3, 503)})


def check_solar_plant():
    formulas, values = saved("solar_plant.xlsx", 2)
    # what can be calculated: no function, and nothing read that cannot be; the names hold numbers
    good = {ref for ref, text in formulas.items() if not re.search(r"[A-Z]\(", text)}
    while True:
        reads = {ref: set(re.findall(r"\b[A-Z]\d+\b", formulas[ref])) for ref in good}
        lost = {ref for ref in good if any(r in formulas and r not in good for r in reads[ref])}
        if not lost:
            break
        good -= lost
    # A3:A26, B2:B26, E2:E26, F2 and G2
    expect("solar_plant, formulas", len(good), 24 + 25 + 25 + 2)
    refs = [r for r in formulas if r in good]
    expect("solar_plant", build(workbooks / "solar_plant.xlsx", ["indexation", "prix"], ["Projection!" + r for r in refs], "solar"),
           written("solar", idle("prix")))
    compare("solar_plant", results("solar_plant", "solar"), {"Projection!" + r: values[r] for r in refs})
    got = results("solar_plant, 0.07", "solar", "0.07", "50")
    compare("solar_plant, 0.07", {"E12": got["Projection!E12"], "F2": got["Projection!F2"]},
            {"E12": 210000 * 1.07 ** 10, "F2": 6300000})


HOSTILE = ['");system("touch hacked', "l'an \"1\"", "new\nline", "été %s"]


def check_inputs():
    """An input of each kind, the types of the values, and names made to break the C++."""
    name = "-it's \"my\" plant"
    row = (cell("A1", "<v>4</v>") + cell("B1", "<f>SUM(A1)</f><v>10</v>") + cell("D1", "<f>A1*2+B1</f>")
           + cell("E1", "<f>(C1+1)^2</f>") + cell("F1", "<f>A1^0.5</f>") + cell("G1", "<f>yes</f>")
           + cell("H1", "<f>+C2</f>") + cell("I1", "<f>-C2</f>") + cell("J1", "<f>C1</f>") + cell("K1", "<f>A1/C1+L1</f>")
           + cell("L1", "<v>#N/A</v>", ' t="e"') + cell("M1", "<f>+N1</f>") + cell("N1", "<v>0</v>", ' t="b"'))
    sheets = {"Un": f"<row>{row}</row>"}
    for i, hostile in enumerate(HOSTILE):
        sheets[hostile] = f"<row>{cell('A1', f'<f>Un!A1+{i}</f>')}</row>"
    write_workbook(root / "kinds.xlsx", sheets, {"yes": "TRUE", "prix": "Un!$A$1", "total": "Un!$D$1"})
    outputs = ["total"] + [f"Un!{c}1" for c in "EFGHIJKM"]
    outputs += ["'" + hostile.replace("'", "''") + "'!A1" for hostile in HOSTILE]
    expect("kinds", build("kinds.xlsx", ["prix", "Un!B1", "Un!C1"], outputs, name), written(name))
    code = (root / (name + ".cpp")).read_text()
    for part in [*HOSTILE, "prix", "total", "Un!", "system"]:
        if part in code:
            failures.append(f"{part!r} is in the code")

    def expected(total, square, root, empty, ratio, first):
        text = lines(f"total : Un!D1\t{total}", f"Un!E1\t{square}", f"Un!F1\t{root}", "Un!G1\tVRAI", "Un!H1\t0",
                     "Un!I1\t0", f"Un!J1\t{empty}", f"Un!K1\t{ratio}", "Un!M1\tFAUX",
                     *(f"{hostile}!A1\t{first + i}" for i, hostile in enumerate(HOSTILE)))
        return 0, text, ""

    program = root / name
    expect("saved values", run(program), expected(18, 1, 2, 0, "#DIV/0!", 4))
    expect("a constant", run(program, "9", "10", "0"), expected(28, 1, 3, 0, "#DIV/0!", 9))
    expect("a formula", run(program, "4", "-3", "0"), expected(5, 1, 2, 0, "#DIV/0!", 4))
    expect("an empty cell", run(program, "4", "10", "1.5"), expected(18, 6.25, 2, 1.5, "#N/A", 4))
    expect("an unknown result", run(program, "-4", "10", "0"),
           (1, "", "Un!F1 : résultat d'Excel inconnu de mf (puissance non entière d'un nombre négatif,"
                   " ou nombre trop proche de zéro)\n"))

    usage = lines("arguments attendus : aucun, ou un nombre pour chaque entrée, dans l'ordre", "  prix : Un!A1",
                  "  Un!B1", "  Un!C1")
    for arguments in [["1"], ["1", "2"], ["1", "2", "3", "4"]]:
        expect(f"{arguments}", run(program, *arguments), (2, "", usage))
    for wrong in ["0,07", "abc", "1x", "inf", "nan", ""]:
        expect(f"argument {wrong!r}", run(program, "1", wrong, "2"),
               (2, "", f"{wrong} : nombre attendu, écrit comme 0.07 ou -1500\n"))
    with open("/dev/full", "w") as full:
        r = subprocess.run([program], stdout=full, stderr=subprocess.PIPE)
        expect("a full output", (r.returncode, r.stderr), (1, b""))
    if (root / "hacked").exists():
        failures.append("a sheet name has run")


def check_long_formula():
    row = cell("A1", "<v>1</v>") + cell("B1", f"<f>A1{'+a+1' * 2000}</f>")
    write_workbook(root / "long.xlsx", {"Un": f"<row>{row}</row>"}, {"a": "Un!$A$1"})
    expect("long formula", build("long.xlsx", ["Un!A1"], ["Un!B1"], "long"), written("long"))
    expect("long formula, 4,000 additions", run(root / "long", "2"), (0, f"Un!B1\t{2 + 2000 * 3}\n", ""))


def check_refusals():
    usage = run(mf)[2]
    for tail in [[], ["-o"], ["-o", ""], ["-o", "a", "-o", "b"], ["-o", "a", "--all"]]:
        expect(f"usage {tail}", run(mf, "build", "kinds.xlsx", "--in", "prix", "--out", "total", *tail), (2, "", usage))
    expect("no input", build("kinds.xlsx", [], ["total"], "none"), (2, "", usage))
    expect("unknown place", build("kinds.xlsx", ["prx"], ["total"], "none"), (1, "", "entrée inconnue : prx\n"))

    later = " : mf ne sait pas encore calculer cette cellule"
    row = (cell("A1", "<v>1</v>") + cell("B1", "<f>SUM(A1)</f>") + cell("C1", "<f>B1+1</f>") + cell("D1", "<f>E1</f>")
           + cell("E1", "<is><t>x</t></is>", ' t="inlineStr"') + cell("F1", "<f>A1</f>") + cell("G1", "<f>NOW()</f>"))
    write_workbook(root / "refused.xlsx", {"Un": f"<row>{row}</row>"}, {})
    expect("needed SUM", build("refused.xlsx", ["Un!A1"], ["Un!C1", "Un!B1", "Un!D1"], "none"),
           (1, "", lines(f"refus en Un!D1{later}", f"refus en Un!B1{later} : SUM")))
    expect("text input", build("refused.xlsx", ["Un!E1"], ["Un!F1"], "none"), (1, "", f"refus en Un!E1{later}\n"))
    expect("refused by the reader", build("refused.xlsx", ["Un!A1"], ["Un!G1"], "none")[0], 1)
    # refused when the formula is read, before the generation
    write_workbook(root / "tiny.xlsx", {"Un": f"<row>{cell('A1', '<f>1E-310+1</f>')}</row>"}, {})
    code, _, err = build("tiny.xlsx", ["Un!B1"], ["Un!A1"], "none")
    expect("subnormal in a formula", (code, "refus en Un!A1 : nombre incompris en position 1" in err), (1, True))
    expect("nothing written", [p.name for p in root.glob("none*")], [])


def check_files():
    """With a compiler that only says how it was called."""
    fake = root / "bin" / "c++"
    fake.parent.mkdir()
    fake.write_text('#!/bin/sh\nprintf "%s\\n" "$@" > called\n: > "$5"\n')
    fake.chmod(0o755)

    def ask(program, **options):
        return build("refused.xlsx", ["Un!A1"], ["Un!F1"], program, **{"cxx": fake, **options})

    options = ["-std=c++20", "-O2", "-ffp-contract=off", "-o"]
    for program, plain in [("-plant", "./-plant"), ("@plant", "./@plant"), (f"{root}/abs", f"{root}/abs")]:
        expect(program, ask(program), written(program))
        expect(f"{program}, call", (root / "called").read_text(), lines(*options, plain, plain + ".cpp"))
    expect("again", ask("-plant"), written("-plant"))
    # the first c++ of the path when CXX is empty
    expect("empty CXX", ask("other", cxx="", path=fake.parent.as_posix() + ":/usr/bin:/bin"), written("other"))

    def protected(program, kept, label, reason="existe déjà et ne vient pas de mf build"):
        before = {p: p.read_bytes() for p in root.iterdir() if p.is_file()}
        expect(label, ask(program), (1, "", f"refus : {kept} {reason}\n"))
        expect(f"{label}, files", {p: p.read_bytes() for p in root.iterdir() if p.is_file()} == before, True)

    marker = (root / "-plant.cpp").read_text().splitlines()[0]
    (root / "mine.cpp").write_text("int main() {}\n")
    protected("mine", "mine.cpp", "a source of the user")
    (root / "mine").write_text("mine")
    protected("mine", "mine.cpp", "a program and a source of the user")
    (root / "alone").write_text("mine")
    protected("alone", "alone", "a program without a source")
    (root / "almost.cpp").write_text(marker + " \n")
    protected("almost", "almost.cpp", "a first line that is not quite the marker")
    (root / "empty.cpp").write_text("")
    protected("empty", "empty.cpp", "an empty source")
    (root / "link.cpp").symlink_to("-plant.cpp")
    protected("link", "link.cpp", "a link to a generated source")
    (root / "lost.cpp").symlink_to("nowhere")
    protected("lost", "lost.cpp", "a link to nothing")
    (root / "folder").mkdir()
    protected("folder", "folder", "a folder")
    for name in ["taken", "linked"]:
        (root / f"{name}.cpp").write_text(marker + "\n")
    (root / "taken").mkdir()
    protected("taken", "taken", "a folder beside a generated source")
    expect("the folder", (root / "taken").is_dir(), True)
    (root / "linked").symlink_to("mine")
    protected("linked", "linked", "a link beside a generated source")
    expect("the link", (root / "linked").is_symlink(), True)
    book = "est le classeur"
    protected("refused.xlsx", "refused.xlsx", "the workbook", book)
    protected("./bin/../refused.xlsx", "./bin/../refused.xlsx", "the workbook by another path", book)
    (root / "same").symlink_to("refused.xlsx")
    protected("same", "same", "a link to the workbook", book)
    (root / "source.cpp").hardlink_to(root / "refused.xlsx")
    protected("source", "source.cpp", "the workbook as a source", book)
    expect("no such folder", ask("nowhere/plant"), (1, "", "écriture impossible : nowhere/plant.cpp\n"))

    missing = "compilateur introuvable : {} (la variable CXX peut en nommer un autre, sans option)\n"
    for name in ["/nowhere/c++", "c++ -O0"]:
        (root / "plant").write_text("old")
        (root / "plant.cpp").write_text(marker + "\nprevious\n")
        expect(name, ask("plant", cxx=name), (1, "", missing.format(name)))
        # the old program would not be the one of the new source
        expect(f"{name}, files", ((root / "plant").exists(), "previous" in (root / "plant.cpp").read_text()), (False, False))
    expect("failure", ask("plant", cxx="false"),
           (1, "", "échec de la compilation par false, le code reste dans plant.cpp\n"))
    killed = root / "bin" / "killed"
    killed.write_text("#!/bin/sh\nkill -9 $$\n")
    killed.chmod(0o755)
    expect("killed", ask("plant", cxx=killed),
           (1, "", f"échec de la compilation par {killed}, le code reste dans plant.cpp\n"))
    # a parent that ignores the end of its children passes this on to mf
    ignoring = {"preexec_fn": lambda: signal.signal(signal.SIGCHLD, signal.SIG_IGN)}
    expect("SIGCHLD ignored", ask("plant", **ignoring), written("plant"))
    expect("SIGCHLD ignored, failure", ask("plant", cxx="false", **ignoring),
           (1, "", "échec de la compilation par false, le code reste dans plant.cpp\n"))


with folder:
    for check in [check_grammar, check_filled_down, check_solar_plant, check_inputs, check_long_formula,
                  check_refusals, check_files]:
        check()

print("\n".join(failures))
sys.exit(bool(failures))
