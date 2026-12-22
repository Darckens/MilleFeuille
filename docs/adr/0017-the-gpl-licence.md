# The GPL licence

- Status: accepted

## Context and problem statement

Without a licence, anyone can read a public repository but nobody has the right to reuse the code. The project must stay
open, including in the versions that others distribute.

## Considered options

- MIT: short and well known, but anyone may sell a closed version.
- Apache-2.0: the same freedom, with clauses on patents, contributions and the name of the project.
- GPL-3.0: whoever distributes a modified version must give its source under the same licence.

## Decision outcome

Chosen: GPL-3.0, version 3 only. The author can move to a more permissive licence later, but could not take back a
permission already given.

## Consequences

- Good: a version distributed by someone else stays open.
- Good: the author can sell another licence to whoever needs a closed product. Each contributor must agree to it, see
  `CONTRIBUTING.md`.
- Bad: some companies avoid the GPL.
- To settle before the first generated program: it will embed code of this repository. An exception must leave users
  free to do what they want with what they generate, as Bison does for its parsers.
