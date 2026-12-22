#pragma once

#include <vector>

#include "formula/tree.h"
#include "model/workbook.h"

// in tree_of, for a cell without a tree; a refused cell must never pass for a constant
const int no_formula = -1;
const int refused_formula = -2; // refused by the reader, here or by graph
const int blocked_formula = -3; // reads, directly or not, a refused cell

struct SheetFormulas {
    std::vector<Tree> trees;  // each different tree once, in order of first use
    std::vector<int> tree_of; // for each cell of the sheet: its tree, or one of the above
};

// one SheetFormulas for each sheet; each formula refused here adds at least one diagnostic
// formulas and refusals are emptied first
void read_formulas(const Workbook &workbook, std::vector<SheetFormulas> &formulas,
                   std::vector<Diagnostic> &refusals);
