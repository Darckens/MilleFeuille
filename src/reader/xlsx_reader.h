#pragma once

#include "model/workbook.h"

// on failure, returns false and says why in problem
bool read_xlsx(const std::string &path, Workbook &workbook, Diagnostic &problem);
