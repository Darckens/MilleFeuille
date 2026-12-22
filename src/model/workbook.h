#pragma once

#include <string>
#include <vector>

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

struct Sheet {
    std::string name;
    std::vector<Cell> cells;
};

struct DefinedName {
    std::string name;
    std::string target;
    int sheet = -1; // -1: visible in the whole workbook
};

struct Refusal {
    int sheet = 0;
    int row = 0;
    int column = 0;
    std::string reason;
};

struct Workbook {
    std::vector<Sheet> sheets;
    std::vector<DefinedName> names;
    std::vector<Refusal> refusals;
};
