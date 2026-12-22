#pragma once

#include <map>
#include <string>

#include "formula/tree.h"
#include "graph/directory.h"

// false when mf does not calculate this tree yet; detail is then the function at fault, or empty
// sheet is the one of the formula
bool is_calculated(const Directory &directory, const Tree &tree, int sheet, std::string &detail);

// the C++ functions of the trees, each one after those it calls
struct TreeFunctions {
    std::string text;
    int count = 0;
    std::map<const Tree *, int> numbers; // for lookups only: the order of the keys is not stable
};

// the name of the function of this tree, written the first time; is_calculated has said yes
// its parameters are the cells that the tree names, in the order of read_areas
std::string function_of(TreeFunctions &functions, const Directory &directory, const Tree &tree,
                        int sheet);
