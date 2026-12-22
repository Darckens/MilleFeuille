#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "graph/order.h"

// an input may be an empty cell, missing from Sheet::cells
// an input keeps its old value in Sheet::cells, or is absent from them, and nothing marks it there:
// look a place up among the inputs before cells, or its value is frozen as a constant
struct CellPlace {
    int sheet = 0;
    int row = 0;
    int column = 0;
    bool named = false; // given as a defined name
};

struct Slice {
    std::vector<CellIndex> once;  // needed by an output, but no input changes them
    std::vector<CellIndex> live;  // to calculate for each scenario, after all of once
    std::vector<size_t> idle;     // indexes in inputs: those that change no output
    std::vector<size_t> replaced; // indexes in inputs: those on a formula or a refused cell
    std::vector<size_t> empty; // indexes in inputs: those whose cell is missing from Sheet::cells
};

// reads "Stock!B3", "'L''an 1'!B3" or a defined name, as a formula writes them
bool find_place(const Directory &directory, const std::string &text, CellPlace &place,
                Diagnostic &problem);

// calls read_order; false when an output cannot be calculated: refusals then holds why, and nothing
// else
// refusals comes in with those of the reader, read_formulas and refuse_unresolved
// only the tests give a limit of their own
bool read_slice(const Workbook &workbook, const Directory &directory,
                std::vector<SheetFormulas> &formulas, const std::vector<CellPlace> &inputs,
                const std::vector<CellPlace> &outputs, Slice &slice,
                std::vector<Diagnostic> &refusals, size_t limit = most_reads);
