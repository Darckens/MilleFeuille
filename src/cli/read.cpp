#include <cstdio>

#include "cli/commands.h"
#include "cli/messages_fr.h"
#include "cli/request.h"

int run_read(const char *path, bool all)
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
