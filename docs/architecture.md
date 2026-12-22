# Architecture

## The path of a workbook

```mermaid
flowchart LR
    X[".xlsx"] --> R["reader"]
    R --> F["formula"]
    F --> G["graph"]
    G --> C["codegen"]
    C --> P["native program"]
    S["scenarios CSV"] --> P
    P --> O["results CSV"]
```

| Module | Receives | Produces | State |
|---|---|---|---|
| `model` | | the shared structures and the `BC12` references | done |
| `reader` | an `.xlsx` file | a `Workbook`: cells, raw formulas, spills of refused arrays, names, diagnostics | done |
| `formula` | the formulas of a `Workbook` | the trees of each sheet, each different one once, and the refusals | done |
| `graph` | the trees | the calculation order, reduced to what links inputs to outputs | done |
| `codegen` | the graph | C++ | to do |
| `batch` | scenarios | the run by blocks, embedded in the generated program | to do |
| `cli` | the command line | what is printed and the exit code | `read` and `slice` commands |

## Who may know whom

```mermaid
flowchart BT
    reader --> model
    formula --> model
    graph --> formula
    codegen --> graph
    cli --> reader
    cli --> formula
    cli --> graph
    cli --> codegen
```

- Each module is a CMake library and declares its dependencies in `CMakeLists.txt`. The `layers` test checks
  every `#include` against this diagram.
- `formula` knows nothing about files. It is tested with plain strings.
- pugixml and miniz stay inside `reader`. No header of the project includes them.
- Only `cli` prints and picks the exit code: 0 when all is well, 1 when the workbook cannot be read or `mf slice`
  refuses, 2 when the command is wrong.
- Every text shown to the user is in `src/cli/messages_fr.cpp`. The other modules report codes.

## The central idea

References are stored **relative to the cell that holds them**. In a column that was filled down,
`C2*(1-$E$1)+A3-B3` and `C3*(1-$E$1)+A4-B4` become the same tree.

- A shared formula is read without rewriting any text.
- A filled column is found by comparing trees, even when the file does not declare it as shared.
- `codegen` can write one loop instead of one line of C++ per cell.

## Two kinds of failure

- **The workbook cannot be read:** the function returns `false` and fills a `Diagnostic`. Everything stops.
- **A cell is not supported:** a `Diagnostic` joins the list of the workbook, the cell becomes
  `CellKind::Refused`, and reading goes on to report everything at once. `formula` and `graph` refuse cells too,
  by marking them in `tree_of`. A formula that reads a refused cell, directly or not, is blocked: it is counted,
  without a `Diagnostic` of its own. A refused cell will only prevent compiling when a requested output depends
  on it.

A `Spill` is the range where a refused array or data table puts its results, with the cell that holds it. A
formula that reads into the range depends on that cell, whose `Diagnostic` says why.

Every refusal of a cell must happen before `read_order`: one made later would not reach the formulas that read it.

## Known limits

- `read_sheet` compares each array to each cell. It will be slow with thousands of arrays.
- `read_order` looks at 200 million areas, columns of an area and spills at most. A sound workbook where a great many
  formulas read areas hundreds of columns wide may be refused for it. `mf slice` has the same limit on the columns
  that hold inputs: with inputs in 1,000 columns, about 100,000 formulas that read them all.
- The whole workbook is loaded in memory.
- `_x000D_` escapes in texts are not decoded.
- A workbook that calculates with the precision as displayed is rejected. A formula, a name or a place that reads a sheet
  without cells, a chart for example, is refused.
- ISO dates (`t="d"`) and files with prefixed tags (`x:worksheet`) are rejected with a message.
- The `date1904` option of the workbook is not read. It must be handled before any date function.
- Texts of the workbook are printed as they are, control characters included. A terminal may interpret them.
