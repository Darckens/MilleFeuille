# A value carries its type

- Status: accepted

## Context and problem statement

The same cell can change type from one scenario to the next: in `solar_plant.xlsx`, `Projection!J` is a number
or `""` depending on the length of the debt.

## Considered options

- Give each cell a fixed type when compiling.
- Keep the type with the value: number, text, boolean, error or empty.

## Decision outcome

Chosen: the type travels with the value.

## Consequences

- Good: the results stay those of Excel in every scenario.
- Bad: the generated code must check types that rarely change.
