<h1 align="center">MilleFeuille</h1>

<p align="center">
  Replay an Excel workbook over thousands of scenarios, without Excel.<br>
  <em>A thousand sheets, no crumbs in the results.</em>
</p>

<p align="center">
  <img src="docs/images/millefeuille.svg" width="900" alt="A mille-feuille on a spreadsheet, with arrows: the icing is the gridlines, one feuille is one sheet, the crème is C++, the plate is a circular reference. A skeleton waits for Excel to recalculate, and a chef refuses to cook OFFSET.">
</p>

A *mille-feuille* is a French pastry. Its name means "a thousand sheets", which is also a fair description of
the workbook your team depends on.

MilleFeuille reads that `.xlsx` file, translates its formulas to C++ and compiles a program that runs the
calculation in parallel. A formula it does not support is refused with its cell and the reason, never calculated
approximately.

## Is it baked yet?

Not quite. Today it reads a workbook and shows what it holds. It does not calculate anything yet.

| Step | State |
|---|---|
| Read sheets, cells, formulas and names | done |
| Understand formulas | next |
| Order the calculations | to do |
| Generate the C++ | to do |
| Replay scenarios in parallel | to do |

The [roadmap](docs/roadmap.md) gives the criterion each step must meet.

## Build

On Debian, Ubuntu or WSL, with CMake 3.24 or later and a C++20 compiler:

```
sudo apt install build-essential cmake python3
cmake --preset release
cmake --build --preset release
```

## Use

The program speaks French, like the pastry. The workbook is never modified.

```
$ ./build/release/mf read tests/workbooks/solar_plant.xlsx
Hypotheses : 33 cellules, dont 0 calculées
Projection : 260 cellules, dont 249 calculées
Synthese : 8 cellules, dont 4 calculées
12 noms définis
```

`--all` lists each cell with its value and its formula:

```
  A2      "Couverture minimale"
  B2      1.18317265556529   =MIN(Projection!J2:J26)
```

What it cannot handle, it says:

```
refus en Dernière!A1 : formule matricielle
```

## Not on the menu

VBA, `OFFSET`, `INDIRECT`, circular references, graphical interface.

## In the kitchen

| Folder | Holds |
|---|---|
| `src/model` | the shared structures |
| `src/reader` | the `.xlsx` reader |
| `src/cli` | the `mf` command and its messages |
| `tests` | the tests and their [workbooks](tests/workbooks/README.md) |
| `docs` | [architecture](docs/architecture.md), [roadmap](docs/roadmap.md), [Excel pitfalls](docs/excel-pitfalls.md) and [decision records](docs/adr/README.md) |

See [CONTRIBUTING.md](CONTRIBUTING.md) to take part, and [SECURITY.md](.github/SECURITY.md) to report a security
problem. No licence has been chosen yet: all rights reserved.
