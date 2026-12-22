#include "graph/areas.h"

#include "formula/functions.h"

static bool refuse(Diagnostic &problem, DiagnosticCode code, const std::string &detail = "")
{
    problem.code = code;
    problem.detail = detail;
    problem.position = 0;
    return false;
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
    areas.push_back(area);
    return true;
}

// the name as the formula writes it
static std::string written_name(const Node &node)
{
    return node.sheet.empty() ? node.text : node.sheet + "!" + node.text;
}

// excel ignores the case of all letters and mf of the ascii ones only: a name of the sheet under
// another spelling would hide the one of the whole workbook
static bool may_have_own(const Directory &directory, int sheet, const std::string &name)
{
    std::string letters = ascii_key(name);
    // as long as the name when all of it is ascii, and then the lookup has ignored its case
    return letters.size() != name.size() && directory.accented.count({sheet, letters}) != 0;
}

static bool add_name(const Directory &directory, const Node &node, int sheet,
                     std::vector<Area> &areas, Diagnostic &problem)
{
    int scope = sheet;

    if (!node.sheet.empty()) {
        scope = find_sheet(directory, node.sheet);
        if (scope == -1)
            return refuse(problem, DiagnosticCode::SheetUnknown, node.sheet);
    }
    std::string key = upper_case(node.text);
    auto found = directory.names.find({scope, key});
    // a name written without a sheet may belong to the whole workbook
    if (found == directory.names.end() && node.sheet.empty()) {
        if (may_have_own(directory, sheet, node.text))
            return refuse(problem, DiagnosticCode::NameUnsupported, written_name(node));
        found = directory.names.find({-1, key});
    }
    if (found == directory.names.end())
        return refuse(problem, DiagnosticCode::NameUnknown, written_name(node));

    const NameTarget &target = found->second;
    if (target.kind == NameKind::Unsupported)
        return refuse(problem, DiagnosticCode::NameUnsupported, written_name(node));
    if (target.kind == NameKind::Cells)
        areas.push_back(target.area);
    return true;
}

// adds the cells that this node names: none for an operator, a call or a constant
static bool add_node(const Directory &directory, const Node &node, int sheet, int row, int column,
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
