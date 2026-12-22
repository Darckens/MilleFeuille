# No `-ffast-math`

- Status: accepted

## Context and problem statement

The promise of the project is the same results as Excel, and speed.

## Considered options

- Let the compiler reorder floating-point calculations.
- Keep the order of the formula.

## Decision outcome

Chosen: keep the order. Reordering would move the results away from Excel. Speed will come from blocks, SIMD and
cores.

## Consequences

- Good: a difference with Excel is a bug, not a compiler option.
- Bad: some sums will not be vectorised.
