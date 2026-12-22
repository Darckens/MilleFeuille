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
| `codegen` | the slice and its trees | the text of a C++ program | numbers, cells and operators |
| `runtime` | | the C++ copied into each generated program: values, operators, arguments, printing | same |
| `batch` | scenarios | the run by blocks, embedded in the generated program | to do |
| `cli` | the command line | what is printed and the exit code | `read`, `slice` and `build` commands |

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
    codegen -. text .-> runtime
```

- Each module is a CMake library and declares its dependencies in `CMakeLists.txt`. The `layers` test checks
  every `#include` against this diagram.
- `formula` knows nothing about files. It is tested with plain strings.
- pugixml and miniz stay inside `reader`. No header of the project includes them.
- `runtime` includes only the standard library, and no module includes it. CMake puts its text in `codegen`, which
  copies it into each program.
- `codegen` returns a text. `cli` writes the file and calls the compiler.
- Only `cli` prints and picks the exit code: 0 when all is well, 1 when the workbook cannot be read, `mf` refuses or the
  compilation fails, 2 when the command is wrong. A generated program uses the same codes: 1 when it does not know the
  result, 2 when its arguments are wrong.
- Every text shown to the user is in `src/cli/messages_fr.cpp`. The other modules report codes.

## The central idea

References are stored **relative to the cell that holds them**. In a column that was filled down,
`C2*(1-$E$1)+A3-B3` and `C3*(1-$E$1)+A4-B4` become the same tree.

- A shared formula is read without rewriting any text.
- A filled column is found by comparing trees, even when the file does not declare it as shared.
- `codegen` writes one function for each different tree, and one short line for each cell. One loop for a filled column
  will come with the batches.

## The generated program

Each cell that is read or calculated has a slot in an array of values, the inputs first. The program fills the
constants, reads its arguments, calls `once` then `live`, and prints the outputs.

- No text of the workbook is written in the C++, not even in a comment: the places that the program prints are lists of
  byte values.
- `mf build` replaces a file only when its first line says that `mf` wrote it.
- The compiler gets no option that relaxes floating point, and `-ffp-contract=off`, see
  [record 0007](adr/0007-no-fast-math.md).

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
- Excel's rule on results very close to zero after a final subtraction is not applied, see
  [excel-pitfalls.md](excel-pitfalls.md): `0.5-0.4-0.1` gives `-2.77555756156289e-17`.
- Compiling is slow for a large slice. Measured with gcc 14: about 40 s and 600 MB for 100,000 formulas of two filled
  columns, 11 s and 348 MB for 4,000 formulas that all differ, 57 s and 837 MB for 20,000 in a chain. A few hundred
  formulas with thousands of terms each may take more than 2 GB. `mf build` refuses a slice whose formulas read more than
  two million cells in all.
- A formula that was never calculated has no saved value: it cannot be an input of `mf build`.
- `_x000D_` escapes in texts are not decoded.
- A workbook that calculates with the precision as displayed is rejected. A formula, a name or a place that reads a sheet
  without cells, a chart for example, is refused.
- ISO dates (`t="d"`) and files with prefixed tags (`x:worksheet`) are rejected with a message.
- The `date1904` option of the workbook is not read. It must be handled before any date function.
- Texts of the workbook are printed as they are, control characters included. A terminal may interpret them.
