# Inputs and outputs are chosen on the command line

- Status: accepted

## Context and problem statement

`mf` needs to know which cells change with each scenario, the inputs, and which results are wanted, the outputs. It
keeps the formulas that lie between the two.

## Considered options

- Options of the command line.
- A file next to the workbook.

## Decision outcome

Chosen: options of the command line, `--in` and `--out`, each with a cell or a defined name.

## Consequences

- Good: nothing to create, no format to keep.
- Bad: long with fifty inputs, and `!` needs quotes in bash.
- The scenarios file of step 5 may name the inputs, which would make a second file useless.
