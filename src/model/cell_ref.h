#pragma once

#include <string>

struct Range {
    int top = 0, left = 0, bottom = 0, right = 0;
};

// reads "BC12" and returns the rest of the text, or nullptr when it is not a cell
const char *read_cell_ref(const char *text, int &row, int &column);

// accepts "A1" as well as "A1:C3"
bool read_range(const char *text, Range &range);

std::string write_cell_ref(int row, int column);
