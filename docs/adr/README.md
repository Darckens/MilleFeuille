# Architecture decision records

Each file records one decision that shapes the code, in the [MADR](https://adr.github.io/madr/) format: the
context, the options, the outcome and what follows from it. A decision that changes is not edited: a new record
replaces it, and the old one stays with its new status.

| Record | Decision |
|---|---|
| [0001](0001-references-relative-to-their-cell.md) | References are stored relative to their cell |
| [0002](0002-pugixml-and-miniz.md) | pugixml reads the XML and miniz the zip |
| [0003](0003-hand-written-formula-parser.md) | The formula parser is written by hand |
| [0004](0004-trees-in-a-vector.md) | Trees are kept in a `std::vector` |
| [0005](0005-no-exceptions.md) | Failures are returned, not thrown |
| [0006](0006-a-value-carries-its-type.md) | A value carries its type |
| [0007](0007-no-fast-math.md) | No `-ffast-math` |
| [0008](0008-about-fifteen-functions-to-start.md) | About fifteen functions to start with |
| [0009](0009-the-name.md) | The name |
| [0010](0010-diagnostic-codes.md) | Problems are reported as codes, and the texts are in one file |
| [0011](0011-structures-and-free-functions.md) | Structures and free functions rather than classes |
| [0012](0012-parentheses-stay-in-the-tree.md) | Parentheses stay in the tree |
| [0013](0013-the-tree-accepts-any-function.md) | The tree accepts any function |
| [0014](0014-defined-names-stand-for-cells-or-constants.md) | Defined names stand for cells or constants |
| [0015](0015-one-node-for-each-cell.md) | The graph has one node for each cell |
| [0016](0016-inputs-and-outputs-on-the-command-line.md) | Inputs and outputs are chosen on the command line |
| [0017](0017-the-gpl-licence.md) | The GPL licence |
| [0018](0018-an-exception-for-generated-programs.md) | An exception for generated programs |

Add a record when a choice is made that a newcomer could reasonably reopen.

## Still open

- **The C++ compiler on the user's machine.** The generated program must be compiled somewhere: require a
  compiler, embed one, or deliver a binary that is ready to run. For now `mf build` calls the one of the machine.
