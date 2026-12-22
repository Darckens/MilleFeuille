#pragma once

#include "model/workbook.h"

// on failure, returns false and explains why in problem
bool read_xlsx(const std::string &path, Workbook &workbook, std::string &problem);
