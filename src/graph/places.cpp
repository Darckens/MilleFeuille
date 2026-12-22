#include "graph/slice.h"

#include "formula/functions.h"
#include "graph/areas.h"

static bool refuse_text(Diagnostic &problem, DiagnosticCode code, const std::string &text)
{
    problem = {code, "", 0, 0, text};
    return false;
}

static bool read_place(const Directory &directory, const std::string &text, CellPlace &place,
                       Diagnostic &problem)
{
    Tree tree;
    std::vector<Area> areas;
    Diagnostic cause;

    if (!read_tree(text, 1, 1, tree, cause) || tree.size() != 1)
        return refuse_text(problem, DiagnosticCode::PlaceNotOne, text);
    const Node &node = tree[0];
    bool cell = node.kind == NodeKind::Cell && !node.sheet.empty();
    if (!cell && node.kind != NodeKind::Name)
        return refuse_text(problem, DiagnosticCode::PlaceNotOne, text);
    // no sheet: a name written without one is one of the whole workbook
    if (!add_node(directory, node, -1, 1, 1, areas, cause)) {
        if (cause.code == DiagnosticCode::SheetNotWorksheet)
            return refuse_text(problem, DiagnosticCode::PlaceNotWorksheet, text);
        bool unknown =
            cause.code == DiagnosticCode::SheetUnknown || cause.code == DiagnosticCode::NameUnknown;
        return refuse_text(
            problem, unknown ? DiagnosticCode::PlaceUnknown : DiagnosticCode::PlaceNotOne, text);
    }
    // a name of a constant has no area
    if (areas.size() != 1 || areas[0].range.top != areas[0].range.bottom ||
        areas[0].range.left != areas[0].range.right)
        return refuse_text(problem, DiagnosticCode::PlaceNotOne, text);
    place = {areas[0].sheet, areas[0].range.top, areas[0].range.left, !cell};
    return true;
}

bool find_place(const Directory &directory, const std::string &text, CellPlace &place,
                Diagnostic &problem)
{
    if (read_place(directory, text, place, problem))
        return true;
    // a formula takes b9 for a name; problem keeps the text as written
    Diagnostic again;
    if (problem.code != DiagnosticCode::PlaceUnknown)
        return false;
    if (read_place(directory, upper_case(text), place, again))
        return true;
    if (again.code == DiagnosticCode::PlaceNotWorksheet)
        problem.code = again.code;
    return false;
}
