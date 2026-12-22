#include "formula/tree.h"

#include <charconv>
#include <utility>

#include "model/cell_ref.h"

static std::string write_number(double number)
{
    char text[32];
    auto written = std::to_chars(text, text + sizeof text, number);
    return std::string(text, written.ptr);
}

static std::string write_text(const std::string &text)
{
    std::string quoted = "\"";
    for (char c : text) {
        if (c == '"')
            quoted += '"';
        quoted += c;
    }
    return quoted + '"';
}

// false when the cell is outside the sheet
static bool write_cell(const Node &node, int row, int column, std::string &ref)
{
    int cell_row = node.absolute_row ? node.row : row + node.row;
    int cell_column = node.absolute_column ? node.column : column + node.column;

    if (cell_row < 1 || cell_row > last_row || cell_column < 1 || cell_column > last_column)
        return false;
    ref = write_cell_ref(cell_row, cell_column);
    if (node.absolute_row)
        ref.insert(ref.find_first_of("0123456789"), "$");
    if (node.absolute_column)
        ref.insert(0, "$");
    return true;
}

static const char *symbol(NodeKind kind)
{
    switch (kind) {
    case NodeKind::Number:
    case NodeKind::Text:
    case NodeKind::Boolean:
    case NodeKind::Error:
    case NodeKind::Cell:
    case NodeKind::Name:
    case NodeKind::Group: return "";
    case NodeKind::Plus:
    case NodeKind::Add: return "+";
    case NodeKind::Negate:
    case NodeKind::Subtract: return "-";
    case NodeKind::Percent: return "%";
    case NodeKind::Power: return "^";
    case NodeKind::Multiply: return "*";
    case NodeKind::Divide: return "/";
    case NodeKind::Concat: return "&";
    case NodeKind::Equal: return "=";
    case NodeKind::NotEqual: return "<>";
    case NodeKind::Less: return "<";
    case NodeKind::LessEqual: return "<=";
    case NodeKind::Greater: return ">";
    case NodeKind::GreaterEqual: return ">=";
    }
    return "";
}

bool write_tree(const Tree &tree, int row, int column, std::string &formula, Diagnostic &problem)
{
    std::vector<std::string> texts(tree.size());

    formula.clear();
    for (size_t i = 0; i < tree.size(); i++) {
        const Node &node = tree[i];
        std::string &text = texts[i];
        // moved rather than copied, or a long chain of additions would be copied at each step
        if (node.first != -1)
            text = std::move(texts[node.first]);

        switch (node.kind) {
        case NodeKind::Number: text = write_number(node.number); break;
        case NodeKind::Text: text = write_text(node.text); break;
        case NodeKind::Boolean: text = node.number != 0 ? "TRUE" : "FALSE"; break;
        case NodeKind::Error:
        case NodeKind::Name: text = node.text; break;
        case NodeKind::Cell:
            if (!write_cell(node, row, column, text)) {
                problem.code = DiagnosticCode::ReferenceOutside;
                problem.position = 0;
                problem.detail.clear();
                return false;
            }
            break;
        case NodeKind::Group: text = "(" + text + ")"; break;
        case NodeKind::Negate:
        case NodeKind::Plus: text.insert(0, symbol(node.kind)); break;
        case NodeKind::Percent: text += symbol(node.kind); break;
        case NodeKind::Power:
        case NodeKind::Multiply:
        case NodeKind::Divide:
        case NodeKind::Add:
        case NodeKind::Subtract:
        case NodeKind::Concat:
        case NodeKind::Equal:
        case NodeKind::NotEqual:
        case NodeKind::Less:
        case NodeKind::LessEqual:
        case NodeKind::Greater:
        case NodeKind::GreaterEqual:
            text += symbol(node.kind);
            text += texts[tree[node.first].next];
            break;
        }
    }
    if (!texts.empty())
        formula = std::move(texts.back());
    return true;
}
