# pugixml reads the XML and miniz the zip

- Status: accepted

## Context and problem statement

An `.xlsx` file is a zip of XML. The interest of the project is the compiler, not decompression.

## Considered options

- Write both readers.
- Use two small libraries.

## Decision outcome

Chosen: the libraries. Their versions are pinned and checked by hash in `cmake/dependencies.cmake`. They stay
inside `reader`.

## Consequences

- Good: no format code to maintain.
- Bad: two dependencies to update when a flaw is found in them.
