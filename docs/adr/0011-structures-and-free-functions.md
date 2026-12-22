# Structures and free functions rather than classes

- Status: accepted

## Context and problem statement

The project borrows its layers, its records and its diagnostics from an object-oriented project. Its maintainer
comes from C.

## Considered options

- Classes behind interfaces, injected through constructors.
- Plain structures and free functions, close to C.

## Decision outcome

Chosen: structures and functions. Each module has a single implementation, so an interface would add pointers
and no choice. A class is accepted when it protects a state, such as a cursor over tokens.

## Consequences

- Good: the data can be read in one header.
- Bad: a second implementation of a module would mean revisiting this record.
