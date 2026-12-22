#include "graph/reach.h"

#include "graph/areas.h"

std::vector<Columns> read_all_columns(const Workbook &workbook,
                                      const std::vector<SheetFormulas> &formulas)
{
    std::vector<Columns> columns;
    for (size_t s = 0; s < workbook.sheets.size(); s++) {
        std::vector<int> kept = formulas[s].tree_of;
        for (int &tree : kept)
            tree = tree == no_formula ? no_formula : 0;
        columns.push_back(read_columns(workbook.sheets[s], kept));
    }
    return columns;
}

void take_area(std::vector<Columns> &columns, const Area &area, std::vector<CellIndex> &taken)
{
    Columns &sheet = columns[area.sheet];
    auto i = sheet.lower_bound(area.range.left);
    while (i != sheet.end() && i->first <= area.range.right) {
        Column &column = i->second;
        int place = next_waiting(column, place_of(column, area.range.top));
        while (place < int(column.rows.size()) && column.rows[place] <= area.range.bottom) {
            column.next[place] = place + 1;
            taken.push_back({area.sheet, column.cells[place]});
            place = next_waiting(column, place + 1);
        }
        bool exhausted = next_waiting(column, 0) == int(column.rows.size());
        i = exhausted ? sheet.erase(i) : std::next(i);
    }
}

std::vector<CellIndex> reach(const Links &links, const std::vector<CellPlace> &outputs,
                             std::vector<CellPlace> &arrays)
{
    std::vector<Columns> columns = links.columns;
    std::vector<CellIndex> reached;
    std::vector<Area> areas;
    Diagnostic problem;
    // the spills not read yet: many formulas may read many of them
    std::vector<std::vector<Spill>> waiting;

    for (const Sheet &sheet : links.workbook.sheets)
        waiting.push_back(sheet.spills);
    for (const CellPlace &output : outputs)
        take_area(columns, {output.sheet, {output.row, output.column, output.row, output.column}},
                  reached);
    // reached grows during the loop
    for (size_t i = 0; i < reached.size(); i++) {
        CellIndex at = reached[i];
        int tree = links.tree_of[at.sheet][at.cell];
        const Cell &cell = links.workbook.sheets[at.sheet].cells[at.cell];
        // a refused cell has no tree
        if (tree < 0 || !read_areas(links.directory, links.formulas[at.sheet].trees[tree], at.sheet,
                                    cell.row, cell.column, areas, problem))
            continue;
        for (const Area &area : areas) {
            take_area(columns, area, reached);
            std::vector<Spill> &spills = waiting[area.sheet];
            for (size_t j = 0; j < spills.size();) {
                if (!overlap(spills[j].range, area.range)) {
                    j++;
                    continue;
                }
                arrays.push_back({area.sheet, spills[j].row, spills[j].column});
                spills[j] = spills.back();
                spills.pop_back();
            }
        }
    }
    return reached;
}

Diagnostic at_place(const Workbook &workbook, const CellPlace &place, DiagnosticCode code)
{
    return {code, workbook.sheets[place.sheet].name, place.row, place.column, ""};
}
