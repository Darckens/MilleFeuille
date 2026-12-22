#pragma once

#include <cstddef>
#include <vector>

#include "formula/workbook_formulas.h"
#include "graph/directory.h"

// a cell of the workbook, by its place in Workbook::sheets and in Sheet::cells
struct CellIndex {
    int sheet = 0;
    int cell = 0;
};

// an area, a column of an area or a spill looked at counts for one read
// excel has no such limit: this one is ours, so that a workbook made on purpose ends in seconds
const size_t most_reads = 200000000;

// the formulas that can be calculated, each one after those it reads
// marks the others in tree_of: refused_formula with a diagnostic, or blocked_formula
// order is emptied first; the new refusals are added after those already there
// two cells of a sheet never share a place: the reader rejects such a workbook
// only the tests give a limit of their own
void read_order(const Workbook &workbook, const Directory &directory,
                std::vector<SheetFormulas> &formulas, std::vector<CellIndex> &order,
                std::vector<Diagnostic> &refusals, size_t limit = most_reads);
