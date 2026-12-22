#include "graph/areas.h"

#include "formula/functions.h"

static bool refuse(Diagnostic &problem, DiagnosticCode code, const std::string &detail = "")
{
    problem.code = code;
    problem.detail = detail;
    problem.position = 0;
    return false;
}

// a sheet without cells must not pass for one whose cells are empty
static bool add_area(const Directory &directory, const Area &area, std::vector<Area> &areas,
                     Diagnostic &problem)
{
    auto other = directory.others.find(area.sheet);
    if (other != directory.others.end())
        return refuse(problem, DiagnosticCode::SheetNotWorksheet, other->second);
    areas.push_back(area);
    return true;
}

static bool add_reference(const Directory &directory, const Node &node, int sheet, int row,
                          int column, std::vector<Area> &areas, Diagnostic &problem)
{
    Area area;
    area.sheet = node.sheet.empty() ? sheet : find_sheet(directory, node.sheet);
    if (area.sheet == -1)
        return refuse(problem, DiagnosticCode::SheetUnknown, node.sheet);
    if (!locate_node(node, row, column, area.range))
        return refuse(problem, DiagnosticCode::ReferenceOutside);
    return add_area(directory, area, areas, problem);
}

static bool add_name(const Directory &directory, const Node &node, int sheet,
                     std::vector<Area> &areas, Diagnostic &problem)
{
    const NameTarget *target = find_name(directory, node, sheet, problem);
    if (target && target->kind == NameKind::Cells)
        return add_area(directory, target->area, areas, problem);
    return target != nullptr;
}

bool add_node(const Directory &directory, const Node &node, int sheet, int row, int column,
              std::vector<Area> &areas, Diagnostic &problem)
{
    if (node.kind == NodeKind::Cell || node.kind == NodeKind::Range)
        return add_reference(directory, node, sheet, row, column, areas, problem);
    if (node.kind == NodeKind::Name)
        return add_name(directory, node, sheet, areas, problem);
    return true;
}

static bool same_shape(const Range &a, const Range &b)
{
    return a.bottom - a.top == b.bottom - b.top && a.right - a.left == b.right - b.left;
}

// SUMIF reads from its third argument a rectangle with the shape of the first: the formula names
// all those cells only when the two shapes are the same
static bool check_sum_range(const Directory &directory, const Tree &tree, const Node &node,
                            int sheet, int row, int column, Diagnostic &problem)
{
    if (node.kind != NodeKind::Call || upper_case(node.text) != "SUMIF")
        return true;
    int third = node.first;
    for (int i = 0; i < 2 && third != -1; i++)
        third = tree[third].next;
    if (third == -1)
        return true;

    std::vector<Area> tested, summed;
    // both arguments come before the call and have been read already: this return is never reached
    if (!add_node(directory, tree[node.first], sheet, row, column, tested, problem) ||
        !add_node(directory, tree[third], sheet, row, column, summed, problem))
        return false;
    if (tested.size() != 1 || summed.size() != 1 || !same_shape(tested[0].range, summed[0].range))
        return refuse(problem, DiagnosticCode::SumRangeShape);
    return true;
}

bool read_areas(const Directory &directory, const Tree &tree, int sheet, int row, int column,
                std::vector<Area> &areas, Diagnostic &problem)
{
    areas.clear();
    for (const Node &node : tree) {
        if (add_node(directory, node, sheet, row, column, areas, problem) &&
            check_sum_range(directory, tree, node, sheet, row, column, problem))
            continue;
        areas.clear();
        return false;
    }
    return true;
}

void refuse_unresolved(const Workbook &workbook, const Directory &directory,
                       std::vector<SheetFormulas> &formulas, std::vector<Diagnostic> &refusals)
{
    std::vector<Area> areas;

    for (size_t s = 0; s < workbook.sheets.size(); s++) {
        const Sheet &sheet = workbook.sheets[s];
        for (size_t c = 0; c < sheet.cells.size(); c++) {
            const Cell &cell = sheet.cells[c];
            int &index = formulas[s].tree_of[c];
            Diagnostic problem;
            // the same tree may be readable from one cell and not from another
            if (index < 0 || read_areas(directory, formulas[s].trees[index], int(s), cell.row,
                                        cell.column, areas, problem))
                continue;
            problem.sheet = sheet.name;
            problem.row = cell.row;
            problem.column = cell.column;
            refusals.push_back(problem);
            index = refused_formula;
        }
    }
}
