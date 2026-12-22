#pragma once

#include <vector>

#include "graph/columns.h"
#include "graph/slice.h"

// for each sheet, all that is not a constant: a refused cell has to be reached too
std::vector<Columns> read_all_columns(const Workbook &workbook,
                                      const std::vector<SheetFormulas> &formulas);

// adds the cells of the area not taken yet, and takes them: no cell is gone through twice
// a column with nothing left is erased: an input may be alone in one that read_order does not count
void take_area(std::vector<Columns> &columns, const Area &area, std::vector<CellIndex> &taken);

// what a walk through the formulas needs, as it was before read_order
struct Links {
    const Workbook &workbook;
    const Directory &directory;
    const std::vector<SheetFormulas> &formulas; // for the trees only
    std::vector<std::vector<int>> tree_of;
    std::vector<Columns> columns; // the inputs are taken: a walk stops there
};

// the cells that the outputs depend on, themselves included, directly or not, down to the inputs
// arrays receives the cells that hold the arrays read on the way, each once
std::vector<CellIndex> reach(const Links &links, const std::vector<CellPlace> &outputs,
                             std::vector<CellPlace> &arrays);

Diagnostic at_place(const Workbook &workbook, const CellPlace &place, DiagnosticCode code);

// OutputBlocked for each output, then the diagnostics that explain them, each once
std::vector<Diagnostic> explain(const Links &links, const std::vector<CellPlace> &blocked,
                                const std::vector<Diagnostic> &refusals);
