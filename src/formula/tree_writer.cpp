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

// a quote inside the text is doubled
static std::string write_quoted(const std::string &text, char quote)
{
    std::string quoted(1, quote);
    for (char c : text) {
        if (c == quote)
            quoted += quote;
        quoted += c;
    }
    return quoted + quote;
}

// always in quotes: leaving them out would need the rules of the tokenizer
static std::string write_sheet(const std::string &sheet)
{
    return sheet.empty() ? "" : write_quoted(sheet, '\'') + "!";
}

// moves by offset from a row or a column, false when the result is not from 1 to last
static bool shift(int from, int offset, int last, int &place)
{
    // compared before the addition, which could overflow
    if (offset < 1 - from || offset > last - from)
        return false;
    place = from + offset;
    return true;
}

bool locate(const Reference &reference, int row, int column, int &cell_row, int &cell_column)
{
    return shift(reference.absolute_row ? 0 : row, reference.row, last_row, cell_row) &&
           shift(reference.absolute_column ? 0 : column, reference.column, last_column,
                 cell_column);
}

// adds the reference to the text, false when it leaves the sheet
static bool write_reference(const Reference &reference, int row, int column, std::string &text)
{
    int cell_row = 0, cell_column = 0;

    if (!locate(reference, row, column, cell_row, cell_column))
        return false;
    std::string ref = write_cell_ref(cell_row, cell_column);
    if (reference.absolute_row)
        ref.insert(ref.find_first_of("0123456789"), "$");
    if (reference.absolute_column)
        ref.insert(0, "$");
    text += ref;
    return true;
}

static bool refuse_outside(Diagnostic &problem)
{
    problem.code = DiagnosticCode::ReferenceOutside;
    problem.position = 0;
    problem.detail.clear();
    return false;
}

static const char *symbol(NodeKind kind)
{
    switch (kind) {
    case NodeKind::Number:
    case NodeKind::Text:
    case NodeKind::Boolean:
    case NodeKind::Error:
    case NodeKind::Cell:
    case NodeKind::Range:
    case NodeKind::Name:
    case NodeKind::Empty:
    case NodeKind::Call:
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
        case NodeKind::Text: text = write_quoted(node.text, '"'); break;
        case NodeKind::Boolean: text = node.number != 0 ? "TRUE" : "FALSE"; break;
        case NodeKind::Error: text = node.text; break;
        case NodeKind::Name: text = write_sheet(node.sheet) + node.text; break;
        case NodeKind::Cell:
            text = write_sheet(node.sheet);
            if (!write_reference(node.from, row, column, text))
                return refuse_outside(problem);
            break;
        case NodeKind::Range:
            text = write_sheet(node.sheet);
            if (!write_reference(node.from, row, column, text))
                return refuse_outside(problem);
            text += ":";
            if (!write_reference(node.to, row, column, text))
                return refuse_outside(problem);
            break;
        case NodeKind::Empty: break;
        case NodeKind::Call:
            text.insert(0, node.text + "(");
            // the first argument is already there
            for (int argument = node.first; argument != -1; argument = tree[argument].next)
                if (argument != node.first)
                    text += "," + texts[argument];
            text += ")";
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
