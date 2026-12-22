#pragma once

#include <compare>
#include <string>
#include <vector>

#include "model/diagnostic.h"

enum class NodeKind {
    Number,
    Text,
    Boolean,
    Error,
    Cell,
    Range, // a leaf, so that no pass over the vector takes a corner for a cell to read
    Name,  // stands for cells too: resolve it to know what a formula reads
    Empty, // an argument left empty
    Call,  // of any function, known or not, see record 0013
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

struct Reference {
    int row = 0; // offset from the cell that holds the formula, or the row itself when absolute
    int column = 0;
    bool absolute_row = false;
    bool absolute_column = false;

    // also brings ==, and lets a tree be the key of a std::map
    auto operator<=>(const Reference &) const = default;
};

struct Node {
    NodeKind kind = NodeKind::Number;
    int first = -1;    // first child, -1 when there is none
    int next = -1;     // next child of the same parent
    double number = 0; // also holds booleans, 0 or 1
    std::string text;  // of a text, an error or a name, or the function of a call
    std::string sheet; // of a cell, a range or a name, empty when the formula names none
    // the corners are kept as written: B2:A1, or A1:A$5 once moved down, can be upside down
    // sort them before going from one to the other
    Reference from; // a cell, or the first corner of a range
    Reference to;   // the other corner of a range

    auto operator<=>(const Node &) const = default;
};

// children come before their parent, so the root is the last node
// a long chain of additions or % is as deep as it is long, whatever the limit on parentheses and
// signs: go through the vector rather than recurse
// equal trees mean the same formula only within one sheet, which A1 does not name
using Tree = std::vector<Node>;

// row and column are those of the cell that holds the formula
// on failure, returns false and says why in problem, whose sheet and cell are left to the caller
bool read_tree(const std::string &formula, int row, int column, Tree &tree, Diagnostic &problem);
// false when the reference leaves the sheet, once moved to this cell
bool locate(const Reference &reference, int row, int column, int &cell_row, int &cell_column);
// fails when a reference leaves the sheet, once moved to this cell
bool write_tree(const Tree &tree, int row, int column, std::string &formula, Diagnostic &problem);
