#include "formula/reference_reader.h"

static Reference relative(const Token &token, int row, int column)
{
    Reference reference;
    reference.row = token.absolute_row ? token.row : token.row - row;
    reference.column = token.absolute_column ? token.column : token.column - column;
    reference.absolute_row = token.absolute_row;
    reference.absolute_column = token.absolute_column;
    return reference;
}

static void read_name(const Token &token, Node &node)
{
    std::string upper = token.text;

    for (char &c : upper)
        if (c >= 'a' && c <= 'z')
            c = char(c - 'a' + 'A');
    if (upper == "TRUE" || upper == "FALSE") {
        node.kind = NodeKind::Boolean;
        node.number = upper == "TRUE";
    } else {
        node.kind = NodeKind::Name;
        node.text = token.text;
    }
}

static bool refuse(const Token &token, DiagnosticCode &code)
{
    code = token.kind == TokenKind::End ? DiagnosticCode::OperandMissing
                                        : DiagnosticCode::TokenUnexpected;
    return false;
}

bool read_reference(const std::vector<Token> &tokens, size_t &next, int row, int column, Node &node,
                    DiagnosticCode &code)
{
    bool has_sheet = tokens[next].kind == TokenKind::Sheet;
    if (has_sheet) {
        node.sheet = tokens[next].text;
        next++;
    }

    const Token &first = tokens[next];
    // excel writes no space after a sheet
    if (has_sheet && first.space_before)
        return refuse(first, code);
    if (first.kind == TokenKind::Name) {
        read_name(first, node);
        // a boolean belongs to no sheet
        if (has_sheet && node.kind == NodeKind::Boolean)
            return refuse(first, code);
        next++;
        return true;
    }
    if (first.kind != TokenKind::Cell)
        return refuse(first, code);
    node.kind = NodeKind::Cell;
    node.from = relative(first, row, column);
    next++;
    if (tokens[next].kind != TokenKind::Colon)
        return true;

    next++;
    const Token &last = tokens[next];
    if (last.kind != TokenKind::Cell)
        return refuse(last, code);
    node.kind = NodeKind::Range;
    node.to = relative(last, row, column);
    next++;
    return true;
}
