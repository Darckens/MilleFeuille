# Roadmap

A step starts only when the previous one meets its criterion.

## 1. Reading: done

Still to try on a file saved by Excel: open `tests/workbooks/solar_plant.xlsx` in Excel, change an assumption,
put it back, save, then add the result to the tests.

## 2. Formulas: done

1. Split the text into tokens.
2. Build the tree: operators, precedence, parentheses.
3. Add calls, ranges, sheets and defined names.
4. Make references relative and resolve shared formulas.

**Criterion:**
- the 34 formulas of `grammar.xlsx`, the 572 of `filled_down.xlsx` and the 253 of `solar_plant.xlsx` are
  understood;
- a tree printed then read again gives the same tree;
- `Stock!C3:C502` fits in a single tree, and `Stock!G3:J20` in another;
- in `unsupported.xlsx`, `OFFSET`, `INDIRECT`, `NOW` and `MEDIAN` are refused with their cell.

**Optional afterwards:** report a constant placed between two formulas that share a tree, in a column or in a
row. It is often a value typed by mistake. The calculation does not change. The cells themselves are compared,
without assuming that the area is formatted as an Excel table: a series stops as soon as a cell is missing or
its tree differs.

## 3. Graph: done

Calculation order, cycle detection, and the useful slice between the chosen inputs and outputs.

1. What each formula reads: its cells, through its sheets and defined names. Done.
2. The calculation order and the cycles, see [record 0015](adr/0015-one-node-for-each-cell.md). Done.
3. The useful slice, see
   [record 0016](adr/0016-inputs-and-outputs-on-the-command-line.md). Done.

Step 2 does not check that the defined names and the sheets of a formula exist: this step does, when it
resolves them. A defined name stands for cells or for a constant, see
[record 0014](adr/0014-defined-names-stand-for-cells-or-constants.md).

**Criterion:** the `C3` and `C4` cycle of `unsupported.xlsx` is refused with its cells named, and no formula is
placed before those it depends on.

## 4. Code generation: started

Generate C++ for a single scenario, with the functions of [record 0008](adr/0008-about-fifteen-functions-to-start.md).
No text of the workbook may become code.

1. Numbers, booleans and errors, cells and names, the operators from `%` to `-`, and the first compiled program. Done.
2. Texts, comparisons and `&`.
3. The functions, and the ranges that they read.

**Criterion:** each calculated cell of `grammar.xlsx`, `filled_down.xlsx` and `solar_plant.xlsx` matches the
cached value. Numbers are compared with a relative tolerance of 1e-12, the rest exactly. A test changes one input
of each kind, a constant, a formula and an empty cell, and the results follow.

## 5. Batches

Read scenarios from a CSV file and run them by blocks, with SIMD and several cores.

**Criterion:** the results are identical to those of the scalar program, whatever the number of cores.

## 6. Measurement

Compare on the same workbook: an Excel data table, a commercial solver, MilleFeuille. Publish the method, the
machine and the files.

**Criterion:** someone else can repeat the measurement.
