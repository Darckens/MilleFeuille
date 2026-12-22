# Parentheses stay in the tree

- Status: accepted

## Context and problem statement

Once the tree is built, its shape already gives the order of the calculation. Parentheses could be dropped.

Excel turns some results close to zero into zero after a final subtraction. Enclosing parentheses are reported
to disable it: `=1*(0.5-0.4-0.1)` and `=(0.5-0.4-0.1)` against `=0.5-0.4-0.1`. This has not been checked in
Excel yet.

## Considered options

- Drop the parentheses.
- Keep them as a node with one child.

## Decision outcome

Chosen: keep them. Dropping them would lose what is needed to follow Excel.

## Consequences

- Good: a tree is written back with the parentheses of the formula, without working out where they are needed.
- Bad: `(A1)+B1` and `A1+B1` are two different trees, although they usually give the same result.
