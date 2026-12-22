# Contributing

This document lists the rules reviewers apply. Report security problems as described in
[SECURITY.md](.github/SECURITY.md), not in public issues.

## Setup

```
sudo apt install build-essential cmake python3
git config core.hooksPath .githooks
cmake --preset dev && cmake --build --preset dev && ctest --preset dev
```

The `dev` preset turns on the memory error detectors and treats warnings as errors. Never measure a speed with
it: use `release`.

The code is formatted by clang-format 18:

```
clang-format-18 -i $(find src tests -name '*.cpp' -o -name '*.h')
```

## Rules that are not negotiable

1. **Refuse rather than be wrong.** Anything unsupported produces a `Diagnostic` with the cell and the reason.
   Never a default value, never silence.
2. **No `-ffast-math`**, nor any equivalent option: the results must stay those of Excel.
3. **The values cached in the workbook are the reference.** Each new function is compared with them, in a test
   workbook.
4. **Dependencies between modules go one way**, that of the diagram in
   [docs/architecture.md](docs/architecture.md). The `layers` test checks it.
5. **No new dependency** without the agreement of the maintainer and a [decision record](docs/adr/README.md).
6. **No confidential workbook** in the tests: only invented data.

## Code conventions

- Code, comments, technical documentation, test names and commit messages are written in English. Sentences
  shown to the user are in French, in `src/cli/messages_fr.cpp` only.
- C++20 close to C: plain structures and free functions. No inheritance, no home-made templates, no exceptions.
  A class is accepted when it protects a state.
- `PascalCase` for types and enumerators, `snake_case` for functions, variables and files.
- Names are precise: `spills`, `read_cell_ref`. No `manager`, `helper`, `data` or `process`.
- A failure returns `false` and fills a `Diagnostic`.
- The files of `src` hold at most 300 lines.

## Comments

Comments are rare and short. They explain why, not what.

Good:

    // strtod also accepts "nan" and "inf"

Not allowed: comments that narrate a change, separators, commented-out code, comments that repeat the code, and
`TODO` without a ticket. The `hygiene` test enforces part of this.

## Commits

Conventional Commits: `type(scope): subject`, in the imperative, lower case, at most 72 characters. The scopes
are `model`, `reader`, `formula`, `graph`, `codegen`, `batch`, `cli`, `ci` and `repo`. Add a body when the reason
is not obvious. A message carries no attribution trailer, such as `Co-authored-by`. A hook checks the message.

    feat(reader): refuse array formulas with their cell

One commit is one logical change that builds and passes the tests.

## Licence of a contribution

The project is under the [GPL, version 3](LICENSE), and its author may also offer it under other licences. You keep the
rights on what you write, but both need your agreement. Write this sentence in your first pull request:

> I wrote this contribution, I license it under the GPL version 3, and I allow the author of MilleFeuille to
> distribute it under other licences too.

Without it, the contribution cannot be merged.

## A step is finished when

- its criterion in the [roadmap](docs/roadmap.md) is met;
- the tests pass in `dev` and in `release`, without a compiler warning;
- a test fails when the new code is removed;
- the table of the README, the roadmap and the pitfalls are up to date.
