#pragma once

#include "model/workbook.h"

// every text shown to the user is written here
std::string usage();
std::string describe(const Diagnostic &d);
std::string describe(const Cell &c);
std::string summary(const Sheet &sheet, size_t different_formulas);
std::string summary(const std::vector<DefinedName> &names);
// the formulas that can be calculated, and those that read a refused cell
std::string order_summary(size_t ready, size_t blocked);
