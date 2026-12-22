# Defined names stand for cells or constants

- Status: accepted

## Context and problem statement

A defined name holds a text written like a formula. To order the calculations, `mf` must know which cells a
formula reads through its names.

## Considered options

- Any formula in a name.
- Cells and constants only.

## Decision outcome

Chosen: cells and constants only. A name is one cell or one range, with its sheet and absolute references, or a
number, a text or a boolean. A name with a relative reference moves with the cell that uses it, and a name that
holds a formula is one more tree to calculate: neither is common in the workbooks aimed at.

## Consequences

- Good: a name stands for the same cells wherever it is used.
- Bad: some workbooks are refused, with the name.
