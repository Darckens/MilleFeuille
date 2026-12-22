#pragma once

#include <string>

#include "model/workbook.h"

// a call of the runtime, with numbers that are always doubles: number(5.0), number(1e+300)
// false for a text, a subnormal number, or an error that the runtime does not have
bool value_literal(const Value &value, std::string &literal);
// the bytes of the text and a final 0, between braces: the text itself is never written
std::string bytes_literal(const std::string &text);
