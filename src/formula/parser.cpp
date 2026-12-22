#include "formula/tree.h"

#include "formula/reference_reader.h"
#include "formula/tokenizer.h"

// the limit documented by excel
static const int max_characters = 8192;
// ours: each level is a recursive call, and the stack is not endless
static const int max_depth = 200;

struct Parser {
    const std::string &formula;
    int row; // of the cell that holds the formula, with column
    int column;
    Tree &tree; // what was just read has its root in the last node
    Diagnostic &problem;
    std::vector<Token> tokens;
    size_t next = 0; // the token to read, never past the final End
};

struct BinaryOperator {
    const char *symbol;
    NodeKind kind;
    int level; // the strongest has the highest
};

static const BinaryOperator binary_operators[] = {
    {"=", NodeKind::Equal, 1},    {"<>", NodeKind::NotEqual, 1},
    {"<", NodeKind::Less, 1},     {"<=", NodeKind::LessEqual, 1},
    {">", NodeKind::Greater, 1},  {">=", NodeKind::GreaterEqual, 1},
    {"&", NodeKind::Concat, 2},   {"+", NodeKind::Add, 3},
    {"-", NodeKind::Subtract, 3}, {"*", NodeKind::Multiply, 4},
    {"/", NodeKind::Divide, 4},   {"^", NodeKind::Power, 5},
};

static bool read_expression(Parser &p, int min_level, int depth);

static bool refuse(Parser &p, DiagnosticCode code, const Token &token)
{
    p.problem.code = code;
    p.problem.position = character_position(p.formula, token.start);
    p.problem.detail.clear();
    return false;
}

static bool is_operator(const Token &token, const char *symbol)
{
    return token.kind == TokenKind::Operator && token.text == symbol;
}

// nullptr when the token is not a binary operator
static const BinaryOperator *find_binary(const Token &token)
{
    for (const BinaryOperator &op : binary_operators)
        if (is_operator(token, op.symbol))
            return &op;
    return nullptr;
}

static int root(const Tree &tree)
{
    return int(tree.size()) - 1;
}

static void add_parent(Tree &tree, NodeKind kind, int first)
{
    Node node;
    node.kind = kind;
    node.first = first;
    tree.push_back(node);
}

// a space before the parenthesis could mean an intersection
static bool is_call(const Parser &p)
{
    if (p.tokens[p.next].kind != TokenKind::Name)
        return false;
    const Token &open = p.tokens[p.next + 1];
    return open.kind == TokenKind::OpenParen && !open.space_before;
}

static bool read_close(Parser &p, const Token &open)
{
    const Token &close = p.tokens[p.next];

    if (close.kind == TokenKind::End)
        return refuse(p, DiagnosticCode::ParenthesisUnclosed, open);
    if (close.kind != TokenKind::CloseParen)
        return refuse(p, DiagnosticCode::TokenUnexpected, close);
    p.next++;
    return true;
}

static bool read_group(Parser &p, int depth)
{
    const Token &open = p.tokens[p.next];

    if (depth == max_depth)
        return refuse(p, DiagnosticCode::FormulaTooDeep, open);
    p.next++;
    if (!read_expression(p, 1, depth + 1) || !read_close(p, open))
        return false;
    add_parent(p.tree, NodeKind::Group, root(p.tree));
    return true;
}

static bool read_argument(Parser &p, int depth)
{
    TokenKind kind = p.tokens[p.next].kind;

    if (kind != TokenKind::Comma && kind != TokenKind::CloseParen)
        return read_expression(p, 1, depth);
    add_parent(p.tree, NodeKind::Empty, -1);
    return true;
}

static bool read_call(Parser &p, int depth)
{
    const Token &name = p.tokens[p.next];
    const Token &open = p.tokens[p.next + 1];
    int first = -1, last = -1;

    if (depth == max_depth)
        return refuse(p, DiagnosticCode::FormulaTooDeep, open);
    p.next += 2;
    // F() has no argument, whereas F(,) has two empty ones
    bool more = p.tokens[p.next].kind != TokenKind::CloseParen;
    while (more) {
        if (!read_argument(p, depth + 1))
            return false;
        if (first == -1)
            first = root(p.tree);
        else
            p.tree[last].next = root(p.tree);
        last = root(p.tree);
        more = p.tokens[p.next].kind == TokenKind::Comma;
        if (more)
            p.next++;
    }
    if (!read_close(p, open))
        return false;
    add_parent(p.tree, NodeKind::Call, first);
    p.tree.back().text = name.text;
    return true;
}

static bool read_operand(Parser &p, int depth)
{
    const Token &token = p.tokens[p.next];
    Node node;

    // before the booleans, since TRUE() is a call
    if (is_call(p))
        return read_call(p, depth);
    switch (token.kind) {
    case TokenKind::Number:
        node.kind = NodeKind::Number;
        node.number = token.number;
        break;
    case TokenKind::Text:
        node.kind = NodeKind::Text;
        node.text = token.text;
        break;
    case TokenKind::Error:
        node.kind = NodeKind::Error;
        node.text = token.text;
        break;
    case TokenKind::Cell:
    case TokenKind::Name:
    case TokenKind::Sheet:
        if (!read_reference(p.tokens, p.next, p.row, p.column, node, p.problem.code))
            return refuse(p, p.problem.code, p.tokens[p.next]);
        p.tree.push_back(node);
        return true;
    case TokenKind::OpenParen: return read_group(p, depth);
    case TokenKind::Comma:
    case TokenKind::Colon: return refuse(p, DiagnosticCode::TokenUnexpected, token);
    case TokenKind::Operator:
    case TokenKind::CloseParen:
    case TokenKind::End: return refuse(p, DiagnosticCode::OperandMissing, token);
    }
    p.tree.push_back(node);
    p.next++;
    return true;
}

static bool read_signed(Parser &p, int depth)
{
    const Token &token = p.tokens[p.next];
    bool minus = is_operator(token, "-");

    if (!minus && !is_operator(token, "+"))
        return read_operand(p, depth);
    if (depth == max_depth)
        return refuse(p, DiagnosticCode::FormulaTooDeep, token);
    p.next++;
    if (!read_signed(p, depth + 1))
        return false;
    add_parent(p.tree, minus ? NodeKind::Negate : NodeKind::Plus, root(p.tree));
    return true;
}

// the sign is stronger: -50% is (-50)%
static bool read_percent(Parser &p, int depth)
{
    if (!read_signed(p, depth))
        return false;
    while (is_operator(p.tokens[p.next], "%")) {
        p.next++;
        add_parent(p.tree, NodeKind::Percent, root(p.tree));
    }
    return true;
}

// stops at the first operator weaker than min_level, which belongs to the caller
static bool read_expression(Parser &p, int min_level, int depth)
{
    if (!read_percent(p, depth))
        return false;
    while (true) {
        const BinaryOperator *op = find_binary(p.tokens[p.next]);
        if (!op || op->level < min_level)
            return true;
        int left = root(p.tree);
        p.next++;
        // one level higher, so that an equal operator comes back here: 2^3^2 is (2^3)^2
        if (!read_expression(p, op->level + 1, depth))
            return false;
        p.tree[left].next = root(p.tree);
        add_parent(p.tree, op->kind, left);
    }
}

static bool read_formula(Parser &p)
{
    if (character_position(p.formula, p.formula.size()) - 1 > max_characters) {
        p.problem.code = DiagnosticCode::FormulaTooLong;
        p.problem.position = 0;
        p.problem.detail.clear();
        return false;
    }
    if (!read_tokens(p.formula, p.tokens, p.problem) || !read_expression(p, 1, 0))
        return false;
    const Token &rest = p.tokens[p.next];
    return rest.kind == TokenKind::End || refuse(p, DiagnosticCode::TokenUnexpected, rest);
}

bool read_tree(const std::string &formula, int row, int column, Tree &tree, Diagnostic &problem)
{
    Parser p = {formula, row, column, tree, problem, {}};

    tree.clear();
    if (read_formula(p))
        return true;
    // a partial tree must not pass for the whole formula
    tree.clear();
    return false;
}
