# Problems are reported as codes, and the texts are in one file

- Status: accepted, completes [0005](0005-no-exceptions.md)

## Context and problem statement

The reader wrote its messages in French, in the middle of the parsing code. The tests could only search for
words in them.

## Considered options

- Keep messages where the problem is found.
- Report a code with its place, and let `cli` write the sentence.

## Decision outcome

Chosen: a `Diagnostic` holds a code, the sheet, the cell and the text at fault. `src/cli/messages_fr.cpp` holds
every sentence shown to the user, in French. The compiler warns when a code has no message.

## Consequences

- Good: tests check the code and the cell, not the wording.
- Good: another language means another file.
- Bad: a new problem needs a line in two files.
