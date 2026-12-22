#include <cstdio>
#include <cstring>

#include "cli/messages_fr.h"
#include "formula/workbook_formulas.h"
#include "graph/areas.h"
#include "graph/directory.h"
#include "graph/order.h"
#include "graph/slice.h"
#include "reader/xlsx_reader.h"

// a workbook with its trees, and every refusal before the order
struct Loaded {
    Workbook workbook;
    std::vector<SheetFormulas> formulas;
    Directory directory;
    std::vector<Diagnostic> refusals; // those of the workbook are apart
};

static bool load(const char *path, Loaded &loaded)
{
    Diagnostic problem;
    if (!read_xlsx(path, loaded.workbook, problem)) {
        fprintf(stderr, "%s : %s\n", path, describe(problem).c_str());
        return false;
    }
    read_formulas(loaded.workbook, loaded.formulas, loaded.refusals);
    loaded.directory = read_directory(loaded.workbook);
    refuse_unresolved(loaded.workbook, loaded.directory, loaded.formulas, loaded.refusals);
    return true;
}

static int run_read(const char *path, bool all)
{
    Loaded loaded;
    if (!load(path, loaded))
        return 1;
    auto &[workbook, formulas, directory, refusals] = loaded;
    std::vector<CellIndex> order;
    read_order(workbook, directory, formulas, order, refusals);

    for (size_t i = 0; i < workbook.sheets.size(); i++) {
        const Sheet &sheet = workbook.sheets[i];
        printf("%s\n", summary(sheet, formulas[i].trees.size()).c_str());
        if (all)
            for (const Cell &c : sheet.cells)
                printf("%s\n", describe(c).c_str());
    }

    if (!workbook.names.empty())
        printf("%s\n", summary(workbook.names).c_str());
    for (const Diagnostic &d : workbook.diagnostics)
        printf("%s\n", describe(d).c_str());
    for (const Diagnostic &d : refusals)
        printf("%s\n", describe(d).c_str());

    size_t formula_cells = 0, blocked = 0;
    for (size_t i = 0; i < workbook.sheets.size(); i++) {
        for (const Cell &c : workbook.sheets[i].cells)
            formula_cells += c.kind != CellKind::Constant;
        for (int tree : formulas[i].tree_of)
            blocked += tree == blocked_formula;
    }
    if (formula_cells != 0)
        printf("%s\n", order_summary(order.size(), blocked).c_str());
    return 0;
}

// the places of --in or of --out; false when one of the texts is not a cell, each being reported
static bool find_places(const Directory &directory, const std::vector<std::string> &texts,
                        bool input, std::vector<CellPlace> &places)
{
    bool found = true;
    for (const std::string &text : texts) {
        CellPlace place;
        Diagnostic problem;
        if (!find_place(directory, text, place, problem)) {
            fprintf(stderr, "%s\n", describe_place(input, problem).c_str());
            found = false;
        }
        places.push_back(place);
    }
    return found;
}

static int run_slice(const char *path, const std::vector<std::string> &in,
                     const std::vector<std::string> &out)
{
    Loaded loaded;
    if (!load(path, loaded))
        return 1;
    auto &[workbook, formulas, directory, refusals] = loaded;

    std::vector<CellPlace> inputs, outputs;
    bool found = find_places(directory, in, true, inputs);
    if (!find_places(directory, out, false, outputs) || !found)
        return 1;

    refusals.insert(refusals.begin(), workbook.diagnostics.begin(), workbook.diagnostics.end());
    Slice slice;
    if (!read_slice(workbook, directory, formulas, inputs, outputs, slice, refusals)) {
        for (const Diagnostic &d : refusals)
            fprintf(stderr, "%s\n", describe(d).c_str());
        return 1;
    }

    std::vector<bool> replaces(inputs.size()), empty(inputs.size());
    for (size_t i : slice.replaced)
        replaces[i] = true;
    for (size_t i : slice.empty)
        empty[i] = true;
    for (size_t i = 0; i < inputs.size(); i++) {
        const CellPlace &p = inputs[i];
        printf("%s\n", input_line(p.named ? in[i] : "", workbook.sheets[p.sheet].name, p.row,
                                  p.column, replaces[i], empty[i])
                           .c_str());
    }
    for (size_t i = 0; i < outputs.size(); i++) {
        const CellPlace &p = outputs[i];
        printf("%s\n",
               output_line(p.named ? out[i] : "", workbook.sheets[p.sheet].name, p.row, p.column)
                   .c_str());
    }
    for (size_t i : slice.idle)
        printf("%s\n", idle_warning(in[i]).c_str());

    // the formulas of the inputs are gone from tree_of: what is left and not kept is useless
    size_t useless = 0;
    for (const SheetFormulas &sheet : formulas)
        for (int tree : sheet.tree_of)
            useless += tree != no_formula;
    useless -= slice.once.size() + slice.live.size();
    printf("%s\n", slice_summary(slice.live.size(), slice.once.size(), useless).c_str());
    return 0;
}

static int refuse_command()
{
    fprintf(stderr, "%s\n", usage().c_str());
    return 2;
}

int main(int argc, char **argv)
{
    if (argc >= 3 && strcmp(argv[1], "read") == 0) {
        bool all = argc == 4 && strcmp(argv[3], "--all") == 0;
        return argc == 3 || all ? run_read(argv[2], all) : refuse_command();
    }
    if (argc < 3 || strcmp(argv[1], "slice") != 0)
        return refuse_command();

    std::vector<std::string> in, out;
    for (int i = 3; i < argc; i += 2) {
        bool input = strcmp(argv[i], "--in") == 0;
        if ((!input && strcmp(argv[i], "--out") != 0) || i + 1 == argc)
            return refuse_command();
        (input ? in : out).push_back(argv[i + 1]);
    }
    return in.empty() || out.empty() ? refuse_command() : run_slice(argv[2], in, out);
}
