# About fifteen functions to start with

- Status: accepted

## Context and problem statement

Excel has hundreds of functions, and each one must be compared with it.

## Considered options

- Cover as many functions as possible.
- Start with those a financial model uses.

## Decision outcome

Chosen: `SUM`, `IF`, `AND`, `OR`, `MIN`, `MAX`, `AVERAGE`, `ABS`, `ROUND`, `IFERROR`, `INDEX`, `MATCH`,
`VLOOKUP`, `SUMIF`, `SUMPRODUCT` and `NPV`. The next ones are added when a real workbook needs them.

## Consequences

- Good: each function is tested against cached values.
- Bad: many workbooks will be refused at first, with the reason.
