#include <cstdio>
#include <cstring>

#include "cli/messages_fr.h"
#include "formula/workbook_formulas.h"
#include "graph/areas.h"
#include "graph/directory.h"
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
    refuse_unresolved(workbook, read_directory(workbook), formulas, refusals);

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
