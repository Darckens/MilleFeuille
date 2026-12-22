#pragma once

#include <climits>
#include <map>
#include <set>
#include <vector>

#include "model/cell_ref.h"
#include "model/workbook.h"

// the path of read_order holds the cells that have begun and are not finished; the depth of a cell
// is its index there
const int off_path = INT_MAX;

// every row may read the whole column: the cells of an area are never listed, the column answers
// for all of them at once through next, depths and stopped
// a place is an index in rows
struct Column {
    std::vector<int> rows;  // of the formulas, sorted
    std::vector<int> cells; // their index in Sheet::cells
    // the place itself until the formula begins, then a later place: following the links steps over
    // the formulas that have begun, and ends at the size of rows when none is left
    std::vector<int> next;
    // the depth of each place, after a binary tree that holds the lowest depth of each half, of
    // each quarter and so on: node i covers the nodes 2i and 2i + 1
    std::vector<int> depths;
    std::set<int> stopped; // rows of the refused and blocked cells
};

// by number, only those that hold something else than constants
using Columns = std::map<int, Column>;

// tree_of is the one of the sheet, see SheetFormulas
Columns read_columns(const Sheet &sheet, const std::vector<int> &tree_of);
// the first place at this row or below
int place_of(const Column &column, int row);
// the first place from this one whose formula has not begun
int next_waiting(Column &column, int place);
void set_depth(Column &column, int place, int depth);
// off_path when no cell of these rows is on the path
int lowest_depth(const Column &column, const Range &range);
bool holds_stopped(const Column &column, const Range &range);
