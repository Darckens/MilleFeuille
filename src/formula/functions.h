#pragma once

#include <string>

// the functions of record 0008, whatever their case
bool is_supported(const std::string &function);
// ascii letters only, which is enough for the names of functions
std::string upper_case(const std::string &name);
