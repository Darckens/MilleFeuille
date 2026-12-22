#pragma once

#include <cstddef>
#include <vector>

#include "formula/tokenizer.h"
#include "formula/tree.h"

// reads a cell, a range or a name, after its sheet when there is one
// also reads TRUE and FALSE, which the tokenizer takes for names
// row and column are those of the cell that holds the formula
// on failure, returns false with next on the token at fault and says why in code
bool read_reference(const std::vector<Token> &tokens, size_t &next, int row, int column, Node &node,
                    DiagnosticCode &code);
