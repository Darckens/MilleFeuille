#pragma once

#include <string>
#include <vector>

#include "model/cell_ref.h"
#include "model/diagnostic.h"

enum class ValueType { Empty, Number, Text, Boolean, Error };

struct Value {
    ValueType type = ValueType::Empty;
    double number = 0; // also holds booleans, 0 or 1
    std::string text;  // also holds errors, "#DIV/0!" for example
};

enum class CellKind {
    Constant,
    Formula,
    SharedFormula, // its text is in another cell of the group
    Refused,
};

struct Cell {
    int row = 0; // from 1, as in Excel
    int column = 0;
    CellKind kind = CellKind::Constant;
    Value cached;          // for a formula, the last saved result
    std::string formula;   // without the equals sign
    int shared_group = -1; // shared formula number, local to the sheet
};

// where a refused array or data table puts its results, and the cell that holds it
struct Spill {
    int row = 0;
    int column = 0;
    Range range;
};

struct Sheet {
    std::string name;
    std::vector<Cell> cells;
    // where the refused arrays and data tables put their results: a cell of these ranges may be
    // missing from cells, and must not pass for an empty one
    std::vector<Spill> spills = {};
    // false for a sheet of another kind, a chart for example, whose cells must not pass for empty
    bool is_worksheet = true;
};

struct DefinedName {
    std::string name;
    std::string target;
    int sheet = -1; // -1: visible in the whole workbook
};

struct Workbook {
    std::vector<Sheet> sheets;
    std::vector<DefinedName> names;
    std::vector<Diagnostic> diagnostics; // one for each refused formula
};
