#pragma once

#include <vector>

#include "formula/workbook_formulas.h"
#include "graph/directory.h"

// adds the area that this node names, one at most: none for an operator, a call or a constant
bool add_node(const Directory &directory, const Node &node, int sheet, int row, int column,
              std::vector<Area> &areas, Diagnostic &problem);

// every cell that the formula reads is in one of the areas; row and column are those of its cell
bool read_areas(const Directory &directory, const Tree &tree, int sheet, int row, int column,
                std::vector<Area> &areas, Diagnostic &problem);

// marks as refused, and reports, each formula whose sheets or names cannot be resolved
void refuse_unresolved(const Workbook &workbook, const Directory &directory,
                       std::vector<SheetFormulas> &formulas, std::vector<Diagnostic> &refusals);
