# References are stored relative to their cell

- Status: accepted

## Context and problem statement

A column that was filled down holds hundreds of formulas that differ only by their row. Read as text, each one
is a formula of its own.

## Considered options

- Keep each reference as written, `A3` or `$E$1`.
- Store the offset from the cell that holds the formula, and mark the absolute parts.

## Decision outcome

Chosen: the offset. Filled formulas become the same tree, so a series is found by comparing trees and becomes
one loop. See the central idea in [architecture.md](../architecture.md).

## Consequences

- Good: a shared formula is read without rewriting any text.
- Bad: this is the most expensive choice to change later, since every module after the reader relies on it.
