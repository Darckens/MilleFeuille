#pragma once

#include <map>
#include <set>
#include <string>
#include <utility>

#include "formula/tree.h"
#include "model/cell_ref.h"
#include "model/workbook.h"

// a rectangle of cells in one sheet
struct Area {
    int sheet = 0; // index in the workbook
    Range range;
};

enum class NameKind { Cells, Constant, Unsupported };

struct NameTarget {
    NameKind kind = NameKind::Unsupported;
    Area area;     // for Cells
    Tree constant; // for Constant
};

// the names are the keys, in capitals (ascii letters only)
struct Directory {
    std::map<std::string, int> sheets; // -1 when two sheets have the same key
    // the sheets that hold no cell, a chart for example: their index, then their name as written
    std::map<int, std::string> others;
    // the int is the sheet of the name, -1 for the whole workbook
    std::map<std::pair<int, std::string>, NameTarget> names;
    // the names of a sheet that hold other letters than ascii ones, as their ascii_key
    std::set<std::pair<int, std::string>> accented;
};

Directory read_directory(const Workbook &workbook);
// the name in capitals, without the bytes that are not ascii
std::string ascii_key(const std::string &name);
// -1 when no sheet, or more than one, has this name
int find_sheet(const Directory &directory, const std::string &name);
// the cells or the constant that a name of a formula of this sheet stands for, -1 for no sheet
// nullptr when there is none, with why in problem, whose sheet and cell are left to the caller
const NameTarget *find_name(const Directory &directory, const Node &node, int sheet,
                            Diagnostic &problem);
// the sorted rectangle of a cell or a range, false when a corner leaves the sheet
bool locate_node(const Node &node, int row, int column, Range &range);
