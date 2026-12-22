# MilleFeuille

Replay an Excel workbook over thousands of scenarios, without Excel.

MilleFeuille reads an `.xlsx` file, translates its formulas to C++ and compiles a program that runs the
calculation in parallel. A formula it does not support is refused with its cell and the reason, never calculated
approximately.

## Status

| Step | State |
|---|---|
| Read sheets, cells, formulas and names | done |
| Understand formulas | to do |
| Order the calculations | to do |
| Generate the C++ | to do |
| Replay scenarios in parallel | to do |

Today it reads a workbook and shows what it holds. It does not calculate anything yet. The messages of the
program are in French.

## Build

On Debian, Ubuntu or WSL, with CMake 3.24 or later and a C++20 compiler:

```
sudo apt install build-essential cmake python3
cmake --preset release
cmake --build --preset release
```

## Use

```
./build/release/mf read workbook.xlsx
./build/release/mf read workbook.xlsx --all
```

`--all` lists each cell with its value and its formula. The workbook is never modified.

## Out of scope

VBA, `OFFSET`, `INDIRECT`, circular references, graphical interface.

## Repository layout

- `src/model`: the shared structures.
- `src/reader`: the `.xlsx` reader.
- `src/cli`: the `mf` command and its messages.
- `tests`: the tests and their [workbooks](tests/workbooks/README.md).
- `docs`: [architecture](docs/architecture.md), [roadmap](docs/roadmap.md),
  [Excel pitfalls](docs/excel-pitfalls.md) and [decision records](docs/adr/README.md).

See [CONTRIBUTING.md](CONTRIBUTING.md) to take part, and [SECURITY.md](.github/SECURITY.md) to report a security
problem. No licence has been chosen yet: all rights reserved.
