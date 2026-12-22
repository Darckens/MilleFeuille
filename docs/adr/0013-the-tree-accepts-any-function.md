# The tree accepts any function

- Status: accepted

## Context and problem statement

Only about fifteen functions are supported, see [record 0008](0008-about-fifteen-functions-to-start.md). A formula
that calls another one must be refused somewhere.

## Considered options

- The parser refuses the functions it does not know.
- The parser accepts every name, and a later step refuses.

## Decision outcome

Chosen: the second. The grammar stays free of a list of functions, and `mf` can report every missing function of a
workbook at once.

## Consequences

- Good: a new function changes nothing in the parser.
- Bad: until that later step exists, a tree does not mean that the formula can be calculated.
