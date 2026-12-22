# Failures are returned, not thrown

- Status: accepted, completed by [0010](0010-diagnostic-codes.md)

## Context and problem statement

Workbooks come from elsewhere and are often damaged or unsupported. Failing is an ordinary outcome.

## Considered options

- Exceptions.
- `std::expected`.
- Return `false` and explain why in an output parameter.

## Decision outcome

Chosen: `false` and an explanation. The error path can be read in the function. `std::expected` was ruled out:
it does not compile with clang 18 on the standard library of GCC 13.

## Consequences

- Good: no hidden exit from a function.
- Bad: each caller must test the result.
