# The formula parser is written by hand

- Status: accepted

## Context and problem statement

Excel formulas have about ten operators, with a few traps in their precedence.

## Considered options

- A parser generator.
- A hand-written parser, by precedence (Pratt).

## Decision outcome

Chosen: by hand. For so few operators, a generator would add a tool and give poorer error messages.

## Consequences

- Good: the messages can name the exact place and reason.
- Bad: precedence is ours to test, one pitfall at a time, in `grammar.xlsx`.
