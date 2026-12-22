#include <cstdio>
#include <cstring>

#include "model/cell_ref.h"
#include "reader/xlsx_reader.h"

static void print_cell(const Cell &c)
{
    printf("  %-8s", write_cell_ref(c.row, c.column).c_str());

    switch (c.cached.type) {
    case ValueType::Empty: printf("(vide)"); break;
    case ValueType::Number: printf("%.15g", c.cached.number); break;
    case ValueType::Boolean: printf("%s", c.cached.number != 0 ? "VRAI" : "FAUX"); break;
    case ValueType::Text: printf("\"%s\"", c.cached.text.c_str()); break;
    case ValueType::Error: printf("%s", c.cached.text.c_str()); break;
    }

    if (c.kind == CellKind::SharedFormula)
        printf("   suit le groupe %d", c.shared_group);
    else if (c.kind == CellKind::Refused)
        printf("   refusée");
    else if (c.kind == CellKind::Formula)
        printf("   =%s", c.formula.c_str());
    printf("\n");
}

static int run_read(const char *path, bool all)
{
    Workbook workbook;
    std::string problem;
    if (!read_xlsx(path, workbook, problem)) {
        fprintf(stderr, "%s : %s\n", path, problem.c_str());
        return 1;
    }

    for (const Sheet &sheet : workbook.sheets) {
        size_t formulas = 0;
        for (const Cell &c : sheet.cells)
            formulas += c.kind != CellKind::Constant;
        printf("%s : %zu cellules, dont %zu calculées\n", sheet.name.c_str(), sheet.cells.size(),
               formulas);
        if (all)
            for (const Cell &c : sheet.cells)
                print_cell(c);
    }

    if (!workbook.names.empty())
        printf("%zu noms définis\n", workbook.names.size());
    for (const Refusal &r : workbook.refusals)
        printf("refus en %s!%s : %s\n", workbook.sheets[r.sheet].name.c_str(),
               write_cell_ref(r.row, r.column).c_str(), r.reason.c_str());
    return 0;
}

int main(int argc, char **argv)
{
    bool all = argc == 4 && strcmp(argv[3], "--all") == 0;
    if ((argc != 3 && !all) || strcmp(argv[1], "read") != 0) {
        fprintf(stderr, "usage : mf read classeur.xlsx [--all]\n");
        return 2;
    }
    return run_read(argv[2], all);
}
