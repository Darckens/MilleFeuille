<h1 align="center">MilleFeuille</h1>

<p align="center">
  <strong>Replay an Excel workbook over thousands of scenarios, without Excel.</strong><br>
  <em>A thousand sheets, no crumbs in the results.</em>
</p>

<p align="center">
  <a href="https://github.com/Darckens/MilleFeuille/actions/workflows/ci.yml"><img alt="CI" src="https://github.com/Darckens/MilleFeuille/actions/workflows/ci.yml/badge.svg"></a>
  <a href="https://en.cppreference.com/w/cpp/20"><img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599C?style=flat-square&logo=cplusplus&logoColor=white"></a>
  <a href="https://cmake.org"><img alt="CMake 3.24 or later" src="https://img.shields.io/badge/CMake-3.24%2B-064F8C?style=flat-square&logo=cmake&logoColor=white"></a>
  <a href="#taste-it"><img alt="Linux and WSL" src="https://img.shields.io/badge/Linux-and%20WSL-FCC624?style=flat-square&logo=linux&logoColor=black"></a>
  <a href="docs/excel-pitfalls.md"><img alt="Reads .xlsx" src="https://img.shields.io/badge/reads-.xlsx-1d6f42?style=flat-square"></a>
  <a href="docs/adr/0007-no-fast-math.md"><img alt="No -ffast-math" src="https://img.shields.io/badge/no-ffast--math-4a2a1a?style=flat-square"></a>
  <a href="LICENSE"><img alt="GPL-3.0 licence" src="https://img.shields.io/badge/licence-GPL--3.0-6b8e23?style=flat-square"></a>
  <a href="docs/roadmap.md"><img alt="Status: in the oven" src="https://img.shields.io/badge/status-in%20the%20oven-e0a04d?style=flat-square"></a>
</p>

<p align="center">
  <a href="#the-idea">The idea</a> ·
  <a href="#the-recipe">The recipe</a> ·
  <a href="#taste-it">Taste it</a> ·
  <a href="#the-cookbook">The cookbook</a> ·
  <a href="#join-the-kitchen">Join the kitchen</a>
</p>

<p align="center">
  <img src="docs/images/millefeuille.svg" width="900" alt="A mille-feuille on a spreadsheet, with arrows: the icing is the gridlines, one feuille is one sheet, the crème is C++, the plate is a circular reference. A skeleton waits for Excel to recalculate, and a chef refuses to cook OFFSET.">
</p>

## The idea

A *mille-feuille* is a French pastry. Its name means "a thousand sheets", which is also a fair description of
the workbook your team depends on.

That workbook gives one answer for one set of assumptions. The interesting question is often what happens with a
hundred thousand of them. MilleFeuille is a compiler for that question: it takes the `.xlsx` file as it is,
translates its formulas to C++, and builds a native program that replays the calculation on every scenario.

- **The same results as Excel.** The values saved in the workbook are the reference, and the order of the
  calculations is never changed to go faster.
- **A refusal rather than a guess.** An unsupported formula is named, with its cell and the reason. It is never
  calculated approximately.
- **Formulas become loops.** Five hundred cells filled down a column are one formula, so they become one loop.
- **Your workbook stays yours.** It is read, never modified, and nothing leaves your machine.

## The recipe

<p align="center">
  <img src="docs/images/recipe.svg" width="900" alt="Five steps: read the xlsx file, understand each formula as a tree, order the cells by who needs whom, whisk them into loops of C++, serve all scenarios at once.">
</p>

The secret is in step 2. References are stored relative to the cell that holds them, so these two formulas are
the same one:

```
C3   =C2*(1-$E$1)+A3-B3
C4   =C3*(1-$E$1)+A4-B4
```

## Taste it

On Debian, Ubuntu or WSL:

```
sudo apt install build-essential cmake python3
cmake --preset release && cmake --build --preset release
./build/release/mf read tests/workbooks/solar_plant.xlsx --all
```

The project is young: today `mf` opens a workbook, shows every value and formula in it, and turns the formulas made of
numbers, cells and operators into a program. Functions, texts and scenario files come next. `mf` speaks French, like
the pastry.

```
Synthese : 8 cellules, dont 4 calculées, 4 formules différentes
  A2      "Couverture minimale"
  B2      1.18317265556529   =MIN(Projection!J2:J26)
```

Name the ingredients that change and the dish you want, and `mf` sorts the formulas: those to cook again for each
scenario, those to cook once, and those to leave in the cupboard.

```
./build/release/mf slice tests/workbooks/solar_plant.xlsx --in prix --in indexation --out 'Synthese!B1'
```

```
entrée prix : Hypotheses!B3
entrée indexation : Hypotheses!B4
sortie Synthese!B1
101 formules à recalculer à chaque scénario
124 formules à calculer une seule fois
28 formules inutiles
```

Then bake it: `mf build` writes the C++ of these formulas and calls the compiler of your machine, `c++` or the one named
by `CXX`. A formula it does not know how to calculate yet is refused with its cell.

```
./build/release/mf build tests/workbooks/solar_plant.xlsx --in indexation --out 'Projection!E26' -o plant
./plant
./plant 0.03
```

```
programme écrit : plant, son code est dans plant.cpp
Projection!E26	300195.590505095
Projection!E26	426886.762356685
```

Without an argument the program uses the values of the workbook; otherwise it takes one number for each `--in`.

## The cookbook

<p align="center">
  <a href="docs/architecture.md"><img src="docs/images/card-architecture.svg" width="24%" alt="Architecture: who may know whom"></a>
  <a href="docs/roadmap.md"><img src="docs/images/card-roadmap.svg" width="24%" alt="Roadmap: where it is going"></a>
  <a href="docs/excel-pitfalls.md"><img src="docs/images/card-pitfalls.svg" width="24%" alt="Excel pitfalls: where Excel bites"></a>
  <a href="docs/adr/README.md"><img src="docs/images/card-decisions.svg" width="24%" alt="Decision records: the recipe book"></a>
</p>

## Join the kitchen

[CONTRIBUTING.md](CONTRIBUTING.md) holds the house rules, and [SECURITY.md](.github/SECURITY.md) says how to report
a security problem.

Copyright (C) 2026 Ibrahim BENKHERFELLAH. Everything in this repository is under the
[GNU General Public License, version 3](LICENSE): use it, change it, share it, and keep the recipe open. It comes
without any warranty. The programs that `mf` generates are yours to distribute under the terms of your choice, thanks to
[an exception](docs/adr/0018-an-exception-for-generated-programs.md) for what `mf` writes in them.

<p align="center"><em>No spreadsheet was harmed in the making of this software.</em></p>
