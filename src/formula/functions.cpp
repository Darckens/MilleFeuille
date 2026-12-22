#include "formula/functions.h"

static const char *const supported[] = {
    "SUM",   "IF",      "AND",   "OR",    "MIN",     "MAX",   "AVERAGE",    "ABS",
    "ROUND", "IFERROR", "INDEX", "MATCH", "VLOOKUP", "SUMIF", "SUMPRODUCT", "NPV",
};

std::string upper_case(const std::string &name)
{
    std::string upper = name;

    for (char &c : upper)
        if (c >= 'a' && c <= 'z')
            c = char(c - 'a' + 'A');
    return upper;
}

bool is_supported(const std::string &function)
{
    std::string upper = upper_case(function);

    for (const char *name : supported)
        if (upper == name)
            return true;
    return false;
}
