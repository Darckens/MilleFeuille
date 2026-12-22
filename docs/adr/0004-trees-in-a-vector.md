# Trees are kept in a `std::vector`

- Status: accepted

## Context and problem statement

Trees are compared, hashed and freed often, since equal trees reveal a filled series.

## Considered options

- Nodes linked by pointers.
- Nodes in one vector, named by their index.

## Decision outcome

Chosen: the vector. Comparing, hashing and freeing a tree become simple.

## Consequences

- Good: no ownership to follow.
- Bad: an index says nothing about the vector it belongs to.
