#include <cstdio>
#include <cstring>

#include "cli/messages_fr.h"
#include "formula/workbook_formulas.h"
#include "graph/areas.h"
#include "graph/directory.h"
#include "graph/order.h"
#include "reader/xlsx_reader.h"

static int run_read(const char *path, bool all)
{
    Workbook workbook;
    Diagnostic problem;
    if (!read_xlsx(path, workbook, problem)) {
        fprintf(stderr, "%s : %s\n", path, describe(problem).c_str());
        return 1;
    }

    std::vector<SheetFormulas> formulas;
    std::vector<Diagnostic> refusals;
    read_formulas(workbook, formulas, refusals);
    Directory directory = read_directory(workbook);
    refuse_unresolved(workbook, directory, formulas, refusals);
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

int main(int argc, char **argv)
{
    bool all = argc == 4 && strcmp(argv[3], "--all") == 0;
    if ((argc != 3 && !all) || strcmp(argv[1], "read") != 0) {
        fprintf(stderr, "%s\n", usage().c_str());
        return 2;
    }
    return run_read(argv[2], all);
}
