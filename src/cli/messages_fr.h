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
// for find_place, which does not know whether the place was an input
std::string describe_place(bool input, const Diagnostic &d);
// name is empty when the place was given as a cell
std::string place_name(const std::string &name, const std::string &sheet, int row, int column);
// place comes from place_name
std::string input_line(const std::string &place, bool named, bool replaces, bool empty);
std::string output_line(const std::string &place);
std::string idle_warning(const std::string &input);
// three lines
std::string slice_summary(size_t live, size_t once, size_t useless);
