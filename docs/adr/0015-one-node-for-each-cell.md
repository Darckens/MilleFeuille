# One node for each cell

- Status: accepted

## Context and problem statement

To order the calculations, `mf` builds a graph of what reads what. A filled series shares one tree, so the graph could
hold the series rather than their cells.

## Considered options

- One node for each cell.
- One node for each filled series.

## Decision outcome

Chosen: one node for each cell. Two series can read each other row by row without any cycle: `B3` reads `C2`, `C3`
reads `B3`, `B4` reads `C3`. A graph of series would find a cycle there, or would have to split them.

## Consequences

- Good: a cycle of the graph is a cycle of the workbook, and its cells can be named.
- Bad: the graph is larger, up to a million nodes for a column.
- Bad: `codegen` has to group the cells that share a tree to write a loop.
