#pragma once

#include <string>
#include <vector>

#include "model/workbook.h"

// pugixml.hpp stays out of the headers
namespace pugi
{
class xml_node;
}

// formatted text is split into <r> runs
std::string join_runs(pugi::xml_node n);
// the whole text, digits only: as_int reads "abc" as 0 and "1.5" as 1, and clamps large numbers
bool read_whole(const char *text, int &number);
// c is a <c> element, strings the shared texts of the workbook
bool read_value(pugi::xml_node c, const std::vector<std::string> &strings, Value &value);
