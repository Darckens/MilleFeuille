#pragma once

#include <string>
#include <vector>

#include "formula/workbook_formulas.h"
#include "graph/directory.h"
#include "graph/slice.h"
#include "model/workbook.h"

// a workbook with its trees, and every refusal before the order
struct Loaded {
    Workbook workbook;
    std::vector<SheetFormulas> formulas;
    Directory directory;
    std::vector<Diagnostic> refusals; // those of the workbook are apart
};

// what slice and build are asked for
struct Request {
    Loaded loaded;
    std::vector<CellPlace> inputs;
    std::vector<CellPlace> outputs;
    std::vector<std::string> input_names; // of each input, as mf prints it
    std::vector<std::string> output_names;
    Slice slice;
};

// both print why on the error output when they return false
bool load(const char *path, Loaded &loaded);
bool read_request(const char *path, const std::vector<std::string> &in,
                  const std::vector<std::string> &out, Request &request);
void print_refusals(const std::vector<Diagnostic> &refusals);
