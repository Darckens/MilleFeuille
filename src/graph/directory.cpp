#include "graph/directory.h"

#include <algorithm>

#include "formula/functions.h"

int find_sheet(const Directory &directory, const std::string &name)
{
    auto found = directory.sheets.find(upper_case(name));
    return found == directory.sheets.end() ? -1 : found->second;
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

static const NameTarget *refuse(Diagnostic &problem, DiagnosticCode code, const std::string &detail)
{
    problem.code = code;
    problem.detail = detail;
    problem.position = 0;
    return nullptr;
}

const NameTarget *find_name(const Directory &directory, const Node &node, int sheet,
                            Diagnostic &problem)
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
    if (found->second.kind == NameKind::Unsupported)
        return refuse(problem, DiagnosticCode::NameUnsupported, written_name(node));
    return &found->second;
}

bool locate_node(const Node &node, int row, int column, Range &range)
{
    // a cell has one corner only
    const Reference &to = node.kind == NodeKind::Range ? node.to : node.from;
    int row1 = 0, column1 = 0, row2 = 0, column2 = 0;

    if (!locate(node.from, row, column, row1, column1) || !locate(to, row, column, row2, column2))
        return false;
    range = {std::min(row1, row2), std::min(column1, column2), std::max(row1, row2),
             std::max(column1, column2)};
    return true;
}

// a number, a text or a boolean, with signs, % and parentheses around it
static bool is_constant(const Tree &tree)
{
    for (const Node &node : tree)
        if (node.kind != NodeKind::Number && node.kind != NodeKind::Text &&
            node.kind != NodeKind::Boolean && node.kind != NodeKind::Negate &&
            node.kind != NodeKind::Plus && node.kind != NodeKind::Percent &&
            node.kind != NodeKind::Group)
            return false;
    return true;
}

// a relative reference would move with the cell that uses the name
static bool is_fixed(const Reference &reference)
{
    return reference.absolute_row && reference.absolute_column;
}

// one cell or one range, of a sheet that it names
static bool read_fixed_area(const Directory &directory, const Tree &tree, Area &area)
{
    if (tree.size() != 1)
        return false;
    const Node &node = tree[0];
    if (node.kind != NodeKind::Cell && node.kind != NodeKind::Range)
        return false;
    if (node.sheet.empty() || !is_fixed(node.from))
        return false;
    if (node.kind == NodeKind::Range && !is_fixed(node.to))
        return false;
    area.sheet = find_sheet(directory, node.sheet);
    return area.sheet != -1 && locate_node(node, 1, 1, area.range);
}

static NameTarget read_target(const Directory &directory, const std::string &content)
{
    NameTarget target;
    Tree tree;
    // not kept: the refusal is the one of each formula that uses the name
    Diagnostic problem;

    if (!read_tree(content, 1, 1, tree, problem))
        return target;
    if (is_constant(tree)) {
        target.kind = NameKind::Constant;
        target.constant = tree;
    } else if (read_fixed_area(directory, tree, target.area)) {
        target.kind = NameKind::Cells;
    }
    return target;
}

std::string ascii_key(const std::string &name)
{
    std::string key;

    for (char c : upper_case(name))
        if (static_cast<unsigned char>(c) < 0x80)
            key += c;
    return key;
}

Directory read_directory(const Workbook &workbook)
{
    Directory directory;

    // all the sheets first: the names refer to them
    for (size_t i = 0; i < workbook.sheets.size(); i++) {
        auto [found, added] =
            directory.sheets.insert({upper_case(workbook.sheets[i].name), int(i)});
        if (!added)
            found->second = -1;
        if (!workbook.sheets[i].is_worksheet)
            directory.others.insert({int(i), workbook.sheets[i].name});
    }
    for (const DefinedName &name : workbook.names) {
        auto [found, added] = directory.names.insert(
            {{name.sheet, upper_case(name.name)}, read_target(directory, name.target)});
        // defined twice: nothing says which content is right
        if (!added)
            found->second = NameTarget();
        std::string letters = ascii_key(name.name);
        // shorter than the name when some bytes are not ascii
        if (name.sheet != -1 && letters.size() != name.name.size())
            directory.accented.insert({name.sheet, letters});
    }
    return directory;
}
