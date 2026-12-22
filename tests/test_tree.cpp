#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "check.h"
#include "formula/tree.h"
#include "model/cell_ref.h"
#include "reader/xlsx_reader.h"

static std::string offset(char letter, int value, bool absolute)
{
    return (absolute ? "$" : "") + std::string(1, letter) + std::to_string(value);
}

// prefix form: "(^ (neg 2) 2)", a cell being shown as "r-1c0" or "$r1$c5"
static std::string show(const Tree &tree, int i)
{
    static const char *const names[] = {
        "num", "text", "bool", "error", "cell", "name", "group", "neg", "pos", "pct", "^",
        "*",   "/",    "+",    "-",     "&",    "=",    "<>",    "<",   "<=",  ">",   ">="};
    const Node &n = tree[i];
    char number[32];

    switch (n.kind) {
    case NodeKind::Number: snprintf(number, sizeof number, "%.17g", n.number); return number;
    case NodeKind::Text: return "'" + n.text + "'";
    case NodeKind::Boolean: return n.number != 0 ? "true" : "false";
    case NodeKind::Error: return n.text;
    case NodeKind::Cell:
        return offset('r', n.row, n.absolute_row) + offset('c', n.column, n.absolute_column);
    case NodeKind::Name: return "name:" + n.text;
    default: break;
    }
    std::string shown = "(" + std::string(names[int(n.kind)]);
    for (int child = n.first; child != -1; child = tree[child].next)
        shown += " " + show(tree, child);
    return shown + ")";
}

// a tree that must be readable, empty otherwise
static Tree tree_at(const std::string &formula, int row, int column)
{
    Tree tree;
    Diagnostic problem;
    if (!read_tree(formula, row, column, tree, problem)) {
        printf("[%.60s]: refused, code %d, position %d\n", formula.c_str(), int(problem.code),
               problem.position);
        failures++;
    }
    return tree;
}

// a tree that must be writable, empty otherwise
static std::string written_at(const Tree &tree, int row, int column)
{
    std::string formula;
    Diagnostic problem;
    if (!write_tree(tree, row, column, formula, problem)) {
        printf("not written at %s, code %d\n", write_cell_ref(row, column).c_str(),
               int(problem.code));
        failures++;
    }
    return formula;
}

struct Accepted {
    const char *formula;
    const char *tree;
    const char *written;
};

// all read at C3
static const Accepted accepted[] = {
    // operands
    {"1.5E+3", "1500", "1500"},
    {".5", "0.5", "0.5"},
    {"1E300", "1.0000000000000001e+300", "1e+300"},
    // all 17 digits count
    {"0.30000000000000004", "0.30000000000000004", "0.30000000000000004"},
    {"0.12345678901234568", "0.12345678901234568", "0.12345678901234568"},
    {"\"dit \"\"oui\"\"\"", "'dit \"oui\"'", "\"dit \"\"oui\"\"\""},
    {"\"\"", "''", "\"\""},
    {"TRUE", "true", "TRUE"},
    {"fAlse", "false", "FALSE"},
    {"\"TRUE\"", "'TRUE'", "\"TRUE\""},
    {"#DIV/0!", "#DIV/0!", "#DIV/0!"},
    {"Taux_1", "name:Taux_1", "Taux_1"},
    {"TRUEx", "name:TRUEx", "TRUEx"},
    {"c2", "name:c2", "c2"},
    {"C2", "r-1c0", "C2"},
    {"$E$1", "$r1$c5", "$E$1"},
    {"$A4", "r1$c1", "$A4"},
    {"D$1", "$r1c1", "D$1"},
    // unary operators, stronger than all the others
    {"-2^2", "(^ (neg 2) 2)", "-2^2"},
    {"0-2^2", "(- 0 (^ 2 2))", "0-2^2"},
    {"2^-1", "(^ 2 (neg 1))", "2^-1"},
    {"2^-1^2", "(^ (^ 2 (neg 1)) 2)", "2^-1^2"},
    {"-50%", "(pct (neg 50))", "-50%"},
    {"--A1", "(neg (neg r-2c-2))", "--A1"},
    {"+1", "(pos 1)", "+1"},
    {"-+1", "(neg (pos 1))", "-+1"},
    {"1--1", "(- 1 (neg 1))", "1--1"},
    {"1%%", "(pct (pct 1))", "1%%"},
    {"2^50%", "(^ 2 (pct 50))", "2^50%"},
    {"2%^2", "(^ (pct 2) 2)", "2%^2"},
    // each level against the next one, on both sides
    {"2*3^4", "(* 2 (^ 3 4))", "2*3^4"},
    {"2^3*4", "(* (^ 2 3) 4)", "2^3*4"},
    {"2^3/4", "(/ (^ 2 3) 4)", "2^3/4"},
    {"1+2*3", "(+ 1 (* 2 3))", "1+2*3"},
    {"1*2+3", "(+ (* 1 2) 3)", "1*2+3"},
    {"1-2/3", "(- 1 (/ 2 3))", "1-2/3"},
    {"1&2+3", "(& 1 (+ 2 3))", "1&2+3"},
    {"1-2&3", "(& (- 1 2) 3)", "1-2&3"},
    {"1=2&3", "(= 1 (& 2 3))", "1=2&3"},
    {"1&2=3", "(= (& 1 2) 3)", "1&2=3"},
    {"1=2+3*4^5", "(= 1 (+ 2 (* 3 (^ 4 5))))", "1=2+3*4^5"},
    // equal levels, from left to right
    {"2^3^2", "(^ (^ 2 3) 2)", "2^3^2"},
    {"1/2*3", "(* (/ 1 2) 3)", "1/2*3"},
    {"1*2/3", "(/ (* 1 2) 3)", "1*2/3"},
    {"1-2+3", "(+ (- 1 2) 3)", "1-2+3"},
    {"1+2-3", "(- (+ 1 2) 3)", "1+2-3"},
    {"1&2&3", "(& (& 1 2) 3)", "1&2&3"},
    {"1<2=3", "(= (< 1 2) 3)", "1<2=3"},
    {"1=2<>3", "(<> (= 1 2) 3)", "1=2<>3"},
    {"1<=2>3", "(> (<= 1 2) 3)", "1<=2>3"},
    {"1>2>=3", "(>= (> 1 2) 3)", "1>2>=3"},
    {"1<>2<=3", "(<= (<> 1 2) 3)", "1<>2<=3"},
    {"1>=2<3", "(< (>= 1 2) 3)", "1>=2<3"},
    // parentheses and spaces
    {"((1))", "(group (group 1))", "((1))"},
    {"-(2^2)", "(neg (group (^ 2 2)))", "-(2^2)"},
    {"(-2)^2", "(^ (group (neg 2)) 2)", "(-2)^2"},
    {"2^(3^2)", "(^ 2 (group (^ 3 2)))", "2^(3^2)"},
    {"(1+2)%*3", "(* (pct (group (+ 1 2))) 3)", "(1+2)%*3"},
    {" - ( 1 + C2 ) % ", "(pct (neg (group (+ 1 r-1c0))))", "-(1+C2)%"},
};

struct Refused {
    const char *formula;
    DiagnosticCode code;
    int position;
};

static const Refused refused[] = {
    {"1+", DiagnosticCode::OperandMissing, 3},
    {"\"é\"+", DiagnosticCode::OperandMissing, 5},
    {"*2", DiagnosticCode::OperandMissing, 1},
    {"%", DiagnosticCode::OperandMissing, 1},
    {"-", DiagnosticCode::OperandMissing, 2},
    {"1< >2", DiagnosticCode::OperandMissing, 4},
    {"()", DiagnosticCode::OperandMissing, 2},
    {"", DiagnosticCode::OperandMissing, 1},
    {"1+)", DiagnosticCode::OperandMissing, 3},
    {"(1+", DiagnosticCode::OperandMissing, 4},
    {"A1 B1", DiagnosticCode::TokenUnexpected, 4},
    {"A1$B1", DiagnosticCode::TokenUnexpected, 3},
    {"1$A$1", DiagnosticCode::TokenUnexpected, 2},
    {"#REF!A1", DiagnosticCode::TokenUnexpected, 6},
    {"\"a\"A1", DiagnosticCode::TokenUnexpected, 4},
    {"\"é\"A1", DiagnosticCode::TokenUnexpected, 4},
    {"5%2", DiagnosticCode::TokenUnexpected, 3},
    {"(1)(2)", DiagnosticCode::TokenUnexpected, 4},
    {"(1 2)", DiagnosticCode::TokenUnexpected, 4},
    {"1)", DiagnosticCode::TokenUnexpected, 2},
    {"(1))", DiagnosticCode::TokenUnexpected, 4},
    {"SUM(1)", DiagnosticCode::TokenUnexpected, 4},
    {"TRUE()", DiagnosticCode::TokenUnexpected, 5},
    {"LOG10 (1)", DiagnosticCode::TokenUnexpected, 7},
    {"A1:B2", DiagnosticCode::TokenUnexpected, 3},
    {"A:A", DiagnosticCode::TokenUnexpected, 2},
    {"1:3", DiagnosticCode::TokenUnexpected, 2},
    {"Jan:Dec!A1", DiagnosticCode::TokenUnexpected, 4},
    {"Stock!A1", DiagnosticCode::TokenUnexpected, 1},
    {"1+Stock!A1", DiagnosticCode::TokenUnexpected, 3},
    {"1,2", DiagnosticCode::TokenUnexpected, 2},
    {"(A1,B1)", DiagnosticCode::TokenUnexpected, 4},
    {",1", DiagnosticCode::TokenUnexpected, 1},
    {"1+:2", DiagnosticCode::TokenUnexpected, 3},
    {"(1+2", DiagnosticCode::ParenthesisUnclosed, 1},
    {"\"é\"&(1", DiagnosticCode::ParenthesisUnclosed, 5},
    {"((1)", DiagnosticCode::ParenthesisUnclosed, 1},
    {"(1+(2", DiagnosticCode::ParenthesisUnclosed, 4},
    // from the tokenizer
    {"1+$", DiagnosticCode::CharacterUnexpected, 3},
    {"(\"abc", DiagnosticCode::TextUnclosed, 2},
};

static void check_refused(const std::string &formula, DiagnosticCode code, int position)
{
    Tree tree(3);
    Diagnostic problem = {DiagnosticCode::FileUnreadable, "Stock", 3, 3, "old", 99};
    bool read = read_tree(formula, 3, 3, tree, problem);
    if (read || problem.code != code || problem.position != position) {
        printf("refused [%.60s]: code %d, position %d\n", formula.c_str(), int(problem.code),
               problem.position);
        failures++;
    }
    CHECK(tree.empty());
    CHECK(problem.sheet == "Stock" && problem.row == 3 && problem.column == 3);
    CHECK(problem.detail.empty());
}

static void test_cases()
{
    for (const Accepted &a : accepted) {
        Tree tree = tree_at(a.formula, 3, 3);
        std::string shown = tree.empty() ? "" : show(tree, int(tree.size()) - 1);
        std::string written = written_at(tree, 3, 3);
        if (shown != a.tree || written != a.written) {
            printf("accepted [%s]: got [%s], written [%s]\n", a.formula, shown.c_str(),
                   written.c_str());
            failures++;
        }
        CHECK(tree_at(written, 3, 3) == tree);
    }
    for (const Refused &r : refused)
        check_refused(r.formula, r.code, r.position);
}

// false for a tree that holds anything but numbers, booleans, groups and arithmetic
static bool evaluate(const Tree &tree, int i, double &result)
{
    const Node &n = tree[i];
    double a = 0, b = 0;

    if (n.first != -1 && !evaluate(tree, n.first, a))
        return false;
    if (n.first != -1 && tree[n.first].next != -1 && !evaluate(tree, tree[n.first].next, b))
        return false;
    switch (n.kind) {
    case NodeKind::Number:
    case NodeKind::Boolean: result = n.number; return true;
    case NodeKind::Group:
    case NodeKind::Plus: result = a; return true;
    case NodeKind::Negate: result = -a; return true;
    case NodeKind::Percent: result = a / 100; return true;
    case NodeKind::Power: result = std::pow(a, b); return true;
    case NodeKind::Multiply: result = a * b; return true;
    case NodeKind::Divide: result = a / b; return true;
    case NodeKind::Add: result = a + b; return true;
    case NodeKind::Subtract: result = a - b; return true;
    default: return false;
    }
}

static bool matches(const Value &cached, double result)
{
    if (cached.type == ValueType::Error)
        return cached.text == "#DIV/0!" && std::isinf(result);
    return cached.type == ValueType::Number &&
           std::fabs(result - cached.number) <= 1e-12 * std::fabs(cached.number);
}

static void test_workbook(const std::string &path, int texts, int readable, int evaluable)
{
    Workbook workbook;
    Diagnostic problem;
    Tree tree;
    int seen = 0, read = 0, evaluated = 0;

    CHECK(read_xlsx(path, workbook, problem));
    for (const Sheet &s : workbook.sheets)
        for (const Cell &c : s.cells) {
            double result = 0;
            seen += !c.formula.empty();
            if (c.formula.empty() || !read_tree(c.formula, c.row, c.column, tree, problem))
                continue;
            read++;
            bool same = tree_at(written_at(tree, c.row, c.column), c.row, c.column) == tree;
            bool right = true;
            if (evaluate(tree, int(tree.size()) - 1, result)) {
                evaluated++;
                right = matches(c.cached, result);
            }
            if (!same || !right) {
                printf("%s: %s, same %d, result %g\n", path.c_str(), c.formula.c_str(), same,
                       result);
                failures++;
            }
        }
    if (seen != texts || read != readable || evaluated != evaluable) {
        printf("%s: %d texts, %d read, %d evaluated\n", path.c_str(), seen, read, evaluated);
        failures++;
    }
}

static void test_filled_down()
{
    Tree stock = tree_at("C2*(1-$E$1)+A3-B3", 3, 3);
    for (int r = 3; r <= 502; r++) {
        std::string row = std::to_string(r);
        std::string formula = "C" + std::to_string(r - 1) + "*(1-$E$1)+A" + row + "-B" + row;
        CHECK(tree_at(formula, r, 3) == stock);
        CHECK(written_at(stock, r, 3) == formula);
    }

    Tree product = tree_at("$A3*G$1", 3, 7);
    for (int r = 3; r <= 20; r++)
        for (int c = 7; c <= 10; c++) {
            std::string formula = "$A" + std::to_string(r) + "*" + char('A' + c - 1) + "$1";
            CHECK(tree_at(formula, r, c) == product);
            CHECK(written_at(product, r, c) == formula);
        }

    for (const char *other : {"A3*G$1", "$A$3*G$1", "$A3*G1", "$A3*$G$1", "$A3*G$2", "$A4*G$1",
                              "$B3*G$1", "$A3*H$1", "$A3/G$1", "($A3)*G$1"})
        CHECK(tree_at(other, 3, 7) != product);
    // the same numbers, once as offsets and once as a place
    CHECK(tree_at("C3", 1, 1) != tree_at("$B$2", 1, 1));
}

static void check_outside(const char *read, int row, int column)
{
    std::string formula = "old";
    Diagnostic problem = {DiagnosticCode::FileUnreadable, "Stock", 3, 3, "old", 99};
    CHECK(!write_tree(tree_at(read, 3, 3), row, column, formula, problem));
    CHECK(problem.code == DiagnosticCode::ReferenceOutside && problem.position == 0);
    CHECK(problem.sheet == "Stock" && problem.row == 3 && problem.column == 3);
    CHECK(problem.detail.empty() && formula.empty());
}

static void test_outside()
{
    CHECK(written_at(tree_at("C2", 3, 3), 2, 3) == "C1");
    check_outside("C2", 1, 3);
    check_outside("1+C2*2", 1, 3);
    CHECK(written_at(tree_at("$C$2", 3, 3), 1, 3) == "$C$2");
    CHECK(written_at(tree_at("B3", 3, 3), 3, 2) == "A3");
    check_outside("B3", 3, 1);
    CHECK(written_at(tree_at("$B3", 3, 3), 3, 1) == "$B3");

    CHECK(written_at(tree_at("C4", 3, 3), 1048575, 3) == "C1048576");
    check_outside("C4", 1048576, 3);
    CHECK(written_at(tree_at("C$4", 3, 3), 1048576, 3) == "C$4");
    CHECK(written_at(tree_at("D3", 3, 3), 3, 16383) == "XFD3");
    check_outside("D3", 3, 16384);
    CHECK(written_at(tree_at("$D3", 3, 3), 3, 16384) == "$D3");
}

static std::string repeat(const char *text, int count)
{
    std::string repeated;
    for (int i = 0; i < count; i++)
        repeated += text;
    return repeated;
}

static void test_limits()
{
    CHECK(tree_at(repeat("(", 200) + "1" + repeat(")", 200), 1, 1).size() == 201);
    check_refused(repeat("(", 201) + "1" + repeat(")", 201), DiagnosticCode::FormulaTooDeep, 201);
    CHECK(tree_at(repeat("-", 200) + "1", 1, 1).size() == 201);
    check_refused(repeat("-", 201) + "1", DiagnosticCode::FormulaTooDeep, 201);
    CHECK(tree_at(repeat("-(", 100) + "1" + repeat(")", 100), 1, 1).size() == 201);
    check_refused(repeat("-(", 100) + "+1", DiagnosticCode::FormulaTooDeep, 201);
    // on the right of an operator too
    CHECK(tree_at(repeat("1+(", 200) + "1" + repeat(")", 200), 1, 1).size() == 601);
    check_refused(repeat("1+(", 201) + "1" + repeat(")", 201), DiagnosticCode::FormulaTooDeep, 603);
    // side by side, they do not add up
    CHECK(tree_at("1" + repeat("+(-1)", 300), 1, 1).size() == 1201);

    std::string longest = "10" + repeat("+1", 4095);
    CHECK(longest.size() == 8192);
    Tree tree = tree_at(longest, 1, 1);
    CHECK(tree.size() == 8191);
    CHECK(written_at(tree, 1, 1) == longest);
    CHECK(tree_at(written_at(tree, 1, 1), 1, 1) == tree);
    check_refused(longest + " ", DiagnosticCode::FormulaTooLong, 0);
    // the length is known before the tokens are read
    check_refused(longest + "$", DiagnosticCode::FormulaTooLong, 0);
    // two bytes, one character
    CHECK(tree_at("\"" + repeat("é", 8190) + "\"", 1, 1).size() == 1);
    check_refused("\"" + repeat("é", 8191) + "\"", DiagnosticCode::FormulaTooLong, 0);
}

int main(int argc, char **argv)
{
    std::string folder = argc > 1 ? argv[1] : "tests/workbooks";

    test_cases();
    test_workbook(folder + "/grammar.xlsx", 34, 22, 13);
    test_workbook(folder + "/filled_down.xlsx", 2, 2, 0);
    test_workbook(folder + "/solar_plant.xlsx", 253, 174, 0);
    test_workbook(folder + "/unsupported.xlsx", 6, 2, 0);
    test_filled_down();
    test_outside();
    test_limits();
    return report();
}
