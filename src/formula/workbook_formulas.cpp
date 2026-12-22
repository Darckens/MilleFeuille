#include "formula/workbook_formulas.h"

#include <map>
#include <set>

#include "formula/functions.h"

// what the cells that hold a text say of their shared group
struct Group {
    Tree tree;                        // empty when the text cannot be read
    std::vector<Diagnostic> problems; // why the text is refused, empty when it is not
    int index = -1; // of the tree in the sheet, -1 until a following cell needs it
    bool ambiguous = false;
};

static Diagnostic refusal(DiagnosticCode code, const std::string &detail = "")
{
    Diagnostic problem;
    problem.code = code;
    problem.detail = detail;
    return problem;
}

// one for each different name, whatever its case
static void check_functions(const Tree &tree, std::vector<Diagnostic> &problems)
{
    std::set<std::string> seen;

    for (const Node &node : tree) {
        if (node.kind != NodeKind::Call || is_supported(node.text))
            continue;
        if (seen.insert(upper_case(node.text)).second)
            problems.push_back(refusal(DiagnosticCode::FunctionUnsupported, node.text));
    }
}

// the problems have no sheet and no cell yet
static void read_text(const Cell &cell, Tree &tree, std::vector<Diagnostic> &problems)
{
    Diagnostic problem;

    if (read_tree(cell.formula, cell.row, cell.column, tree, problem))
        check_functions(tree, problems);
    else
        problems.push_back(problem);
}

// the text may come after the cells that follow it, hence a pass of its own
static std::map<int, Group> read_groups(const Sheet &sheet)
{
    std::map<int, Group> groups;

    for (const Cell &cell : sheet.cells) {
        if (cell.shared_group < 0)
            continue;
        // covered by an array formula: its text may be the one of the master
        if (cell.kind == CellKind::Refused && !cell.formula.empty())
            groups[cell.shared_group].ambiguous = true;
        if (cell.kind != CellKind::Formula)
            continue;
        Group group;
        read_text(cell, group.tree, group.problems);
        auto [found, added] = groups.insert({cell.shared_group, group});
        // two texts that cannot be read are not known to be the same
        if (!added && (group.tree.empty() || group.tree != found->second.tree))
            found->second.ambiguous = true;
    }
    return groups;
}

static bool leaves_sheet(const Tree &tree, int row, int column)
{
    int cell_row = 0, cell_column = 0;

    for (const Node &node : tree) {
        if (node.kind != NodeKind::Cell && node.kind != NodeKind::Range)
            continue;
        if (!locate(node.from, row, column, cell_row, cell_column))
            return true;
        if (node.kind == NodeKind::Range && !locate(node.to, row, column, cell_row, cell_column))
            return true;
    }
    return false;
}

// the index of the tree among those of the sheet, which it joins when it is new
static int keep_tree(const Tree &tree, std::map<Tree, int> &index_of, std::vector<Tree> &trees)
{
    auto [found, added] = index_of.insert({tree, int(trees.size())});
    if (added)
        trees.push_back(tree);
    return found->second;
}

// for a cell that holds a text
static int read_own(const Cell &cell, const std::map<int, Group> &groups,
                    std::map<Tree, int> &index_of, std::vector<Tree> &trees,
                    std::vector<Diagnostic> &problems)
{
    Tree tree;
    read_text(cell, tree, problems);
    auto found = groups.find(cell.shared_group);
    // nothing says which text of the group is right; a text that cannot be read keeps its reason
    if (!tree.empty() && found != groups.end() && found->second.ambiguous)
        problems = {refusal(DiagnosticCode::SharedGroupInvalid)};
    return problems.empty() ? keep_tree(tree, index_of, trees) : refused_formula;
}

static int read_follower(const Cell &cell, std::map<int, Group> &groups,
                         std::map<Tree, int> &index_of, std::vector<Tree> &trees,
                         std::vector<Diagnostic> &problems)
{
    auto found = groups.find(cell.shared_group);

    if (found == groups.end() || found->second.ambiguous) {
        problems.push_back(refusal(DiagnosticCode::SharedGroupInvalid));
        return refused_formula;
    }
    Group &group = found->second;
    problems = group.problems;
    // excel may wrap around to the other side of the sheet: not checked, so refused
    if (problems.empty() && leaves_sheet(group.tree, cell.row, cell.column))
        problems.push_back(refusal(DiagnosticCode::ReferenceOutside));
    if (!problems.empty())
        return refused_formula;
    // once for the group: copying a long tree for each following cell is slow
    if (group.index == -1)
        group.index = keep_tree(group.tree, index_of, trees);
    return group.index;
}

static void read_sheet_formulas(const Sheet &sheet, SheetFormulas &formulas,
                                std::vector<Diagnostic> &refusals)
{
    std::map<int, Group> groups = read_groups(sheet);
    std::map<Tree, int> index_of;

    for (const Cell &cell : sheet.cells) {
        std::vector<Diagnostic> problems;
        int index = no_formula;

        if (cell.kind == CellKind::Formula)
            index = read_own(cell, groups, index_of, formulas.trees, problems);
        else if (cell.kind == CellKind::SharedFormula)
            index = read_follower(cell, groups, index_of, formulas.trees, problems);
        else if (cell.kind == CellKind::Refused)
            index = refused_formula;
        formulas.tree_of.push_back(index);

        for (Diagnostic &problem : problems) {
            problem.sheet = sheet.name;
            problem.row = cell.row;
            problem.column = cell.column;
            refusals.push_back(problem);
        }
    }
}

void read_formulas(const Workbook &workbook, std::vector<SheetFormulas> &formulas,
                   std::vector<Diagnostic> &refusals)
{
    formulas.assign(workbook.sheets.size(), {});
    refusals.clear();
    for (size_t i = 0; i < workbook.sheets.size(); i++)
        read_sheet_formulas(workbook.sheets[i], formulas[i], refusals);
}
