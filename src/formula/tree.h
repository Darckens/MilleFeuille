#pragma once

#include <string>
#include <vector>

#include "model/diagnostic.h"

enum class NodeKind {
    Number,
    Text,
    Boolean,
    Error,
    Cell,
    Name,
    Group, // parentheses, see record 0012
    Negate,
    Plus,
    Percent,
    Power,
    Multiply,
    Divide,
    Add,
    Subtract,
    Concat,
    Equal,
    NotEqual,
    Less,
    LessEqual,
    Greater,
    GreaterEqual,
};

struct Node {
    NodeKind kind = NodeKind::Number;
    int first = -1;    // first child, -1 when there is none
    int next = -1;     // next child of the same parent
    double number = 0; // also holds booleans, 0 or 1
    std::string text;  // of a text, an error or a name
    int row = 0; // offset from the cell that holds the formula, or the row itself when absolute
    int column = 0;
    bool absolute_row = false;
    bool absolute_column = false;

    bool operator==(const Node &) const = default;
};

// children come before their parent, so the root is the last node
// a long chain of additions or % is as deep as it is long, whatever the limit on parentheses and
// signs: go through the vector rather than recurse
// equal trees mean the same formula only within one sheet, which A1 does not name
using Tree = std::vector<Node>;

// row and column are those of the cell that holds the formula
// on failure, returns false and says why in problem, whose sheet and cell are left to the caller
bool read_tree(const std::string &formula, int row, int column, Tree &tree, Diagnostic &problem);
// fails when a reference leaves the sheet, once moved to this cell
bool write_tree(const Tree &tree, int row, int column, std::string &formula, Diagnostic &problem);
