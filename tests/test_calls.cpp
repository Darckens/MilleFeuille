#include <climits>
#include <string>

#include "check.h"
#include "formula/tree.h"
#include "model/cell_ref.h"
#include "trees.h"

static const Accepted accepted[] = {
    // calls, the name being kept as written
    {"SUM(1)", "(call SUM 1)", "SUM(1)"},
    {"sum(1)", "(call sum 1)", "sum(1)"},
    {"Inconnue(1)", "(call Inconnue 1)", "Inconnue(1)"},
    {"_xlfn.STDEV.S(1,2)", "(call _xlfn.STDEV.S 1 2)", "_xlfn.STDEV.S(1,2)"},
    {"LOG10(1)", "(call LOG10 1)", "LOG10(1)"},
    {"TRUE()", "(call TRUE)", "TRUE()"},
    {"false()", "(call false)", "false()"},
    {"SUM( 1 , 2 )", "(call SUM 1 2)", "SUM(1,2)"},
    {"F(1+2,-3%)", "(call F (+ 1 2) (pct (neg 3)))", "F(1+2,-3%)"},
    {"F((1),2)", "(call F (group 1) 2)", "F((1),2)"},
    {"F(G(1,2),H(),3)", "(call F (call G 1 2) (call H) 3)", "F(G(1,2),H(),3)"},
    // a call is an operand like another
    {"-F(1)^2", "(^ (neg (call F 1)) 2)", "-F(1)^2"},
    {"1+F(2)*3", "(+ 1 (* (call F 2) 3))", "1+F(2)*3"},
    {"F(1)%-G(2)", "(- (pct (call F 1)) (call G 2))", "F(1)%-G(2)"},
    // empty arguments
    {"F()", "(call F)", "F()"},
    {"F( )", "(call F)", "F()"},
    {"F(,)", "(call F empty empty)", "F(,)"},
    {"F( , )", "(call F empty empty)", "F(,)"},
    {"F(,,)", "(call F empty empty empty)", "F(,,)"},
    {"F(,1)", "(call F empty 1)", "F(,1)"},
    {"IF(TRUE,,5)", "(call IF true empty 5)", "IF(TRUE,,5)"},
    {"IF(TRUE,)", "(call IF true empty)", "IF(TRUE,)"},
    {"SUM(A1,,2)", "(call SUM r-2c-2 empty 2)", "SUM(A1,,2)"},
    // ranges, stronger than any operator, their corners kept as written
    {"A1:B2", "r-2c-2:r-1c-1", "A1:B2"},
    {"B2:A1", "r-1c-1:r-2c-2", "B2:A1"},
    {"$A$1:C3", "$r1$c1:r0c0", "$A$1:C3"},
    {"A$5:$B1", "$r5c-2:r-2$c2", "A$5:$B1"},
    {" A1 : B2 ", "r-2c-2:r-1c-1", "A1:B2"},
    {"-A1:B2", "(neg r-2c-2:r-1c-1)", "-A1:B2"},
    {"A1:B2%", "(pct r-2c-2:r-1c-1)", "A1:B2%"},
    {"2^A1:B2^2", "(^ (^ 2 r-2c-2:r-1c-1) 2)", "2^A1:B2^2"},
    {"SUM(A1:B2,C3)", "(call SUM r-2c-2:r-1c-1 r0c0)", "SUM(A1:B2,C3)"},
    // sheets
    {"Stock!A1", "Stock!r-2c-2", "'Stock'!A1"},
    {"'Stock'!A1", "Stock!r-2c-2", "'Stock'!A1"},
    {"stock!$A$1", "stock!$r1$c1", "'stock'!$A$1"},
    {"Stock!A1:B2", "Stock!r-2c-2:r-1c-1", "'Stock'!A1:B2"},
    {"'L''an 1'!A1:A2", "L'an 1!r-2c-2:r-1c-2", "'L''an 1'!A1:A2"},
    {"été!A1", "été!r-2c-2", "'été'!A1"},
    {"Stock!prix", "name:Stock!prix", "'Stock'!prix"},
    {"Stock!TRUEx", "name:Stock!TRUEx", "'Stock'!TRUEx"},
    {"1+Stock!A1*2", "(+ 1 (* Stock!r-2c-2 2))", "1+'Stock'!A1*2"},
    {"F(Stock!A1:B2,Autre!C3,C3)", "(call F Stock!r-2c-2:r-1c-1 Autre!r0c0 r0c0)",
     "F('Stock'!A1:B2,'Autre'!C3,C3)"},
};

static const Refused refused[] = {
    // a space before the parenthesis
    {"SUM (1)", DiagnosticCode::TokenUnexpected, 5},
    {"LOG10 (1)", DiagnosticCode::TokenUnexpected, 7},
    {"TRUE ()", DiagnosticCode::TokenUnexpected, 6},
    {"F(SUM (1))", DiagnosticCode::TokenUnexpected, 7},
    // a colon after anything but a cell
    {"A:A", DiagnosticCode::TokenUnexpected, 2},
    {"1:3", DiagnosticCode::TokenUnexpected, 2},
    {"prix:A1", DiagnosticCode::TokenUnexpected, 5},
    {"(A1):B2", DiagnosticCode::TokenUnexpected, 5},
    {"A1:B2:C3", DiagnosticCode::TokenUnexpected, 6},
    {"INDEX(A1,1):A2", DiagnosticCode::TokenUnexpected, 12},
    {"Jan:Dec!A1", DiagnosticCode::TokenUnexpected, 4},
    {"Stock!prix:A1", DiagnosticCode::TokenUnexpected, 11},
    // after the colon, anything but a cell
    {"A1:B", DiagnosticCode::TokenUnexpected, 4},
    {"A1:Stock!B2", DiagnosticCode::TokenUnexpected, 4},
    {"A1:OFFSET(A1,1,1)", DiagnosticCode::TokenUnexpected, 4},
    {"A1:3", DiagnosticCode::TokenUnexpected, 4},
    {"A1:(B2)", DiagnosticCode::TokenUnexpected, 4},
    {"F(A1:)", DiagnosticCode::TokenUnexpected, 6},
    // after a sheet, anything but a cell or a name
    {"Stock!1", DiagnosticCode::TokenUnexpected, 7},
    {"Stock!(A1)", DiagnosticCode::TokenUnexpected, 7},
    {"Stock!#REF!", DiagnosticCode::TokenUnexpected, 7},
    {"Stock!TRUE", DiagnosticCode::TokenUnexpected, 7},
    {"Stock!false", DiagnosticCode::TokenUnexpected, 7},
    {"Stock!-A1", DiagnosticCode::TokenUnexpected, 7},
    {"Stock!Autre!A1", DiagnosticCode::TokenUnexpected, 7},
    {"F(Stock!)", DiagnosticCode::TokenUnexpected, 9},
    {"Stock!SUM(1)", DiagnosticCode::TokenUnexpected, 10},
    {"Stock! A1", DiagnosticCode::TokenUnexpected, 8},
    {"Stock! prix", DiagnosticCode::TokenUnexpected, 8},
    // a comma outside a call
    {"A1,B1", DiagnosticCode::TokenUnexpected, 3},
    {"(A1,B1)", DiagnosticCode::TokenUnexpected, 4},
    {"SUM((A1,B1))", DiagnosticCode::TokenUnexpected, 8},
    {"SUM(A1),B1", DiagnosticCode::TokenUnexpected, 8},
    {"SUM(1+,2)", DiagnosticCode::TokenUnexpected, 7},
    // two operands in a row
    {"SUM(A1 B1)", DiagnosticCode::TokenUnexpected, 8},
    {"SUM(A1:B2 C1)", DiagnosticCode::TokenUnexpected, 11},
    {"SUM(1)2", DiagnosticCode::TokenUnexpected, 7},
    {"SUM(1)(2)", DiagnosticCode::TokenUnexpected, 7},
    {"SUM(1))", DiagnosticCode::TokenUnexpected, 7},
    // the formula stops too early
    {"SUM(", DiagnosticCode::OperandMissing, 5},
    {"SUM(1,", DiagnosticCode::OperandMissing, 7},
    {"SUM(,", DiagnosticCode::OperandMissing, 6},
    {"SUM(1+)", DiagnosticCode::OperandMissing, 7},
    {"A1:", DiagnosticCode::OperandMissing, 4},
    {"Stock!", DiagnosticCode::OperandMissing, 7},
    {"SUM(1", DiagnosticCode::ParenthesisUnclosed, 4},
    {"1+F(G(1)", DiagnosticCode::ParenthesisUnclosed, 4},
    {"F(1,G(1", DiagnosticCode::ParenthesisUnclosed, 6},
    {"\"é\"&F(1", DiagnosticCode::ParenthesisUnclosed, 6},
};

static void test_cases()
{
    for (const Accepted &a : accepted)
        check_accepted(a);
    for (const Refused &r : refused)
        check_refused(r.formula, r.code, r.position);
}

static void check_different(const char *a, const char *b)
{
    if (tree_at(a, 3, 3) == tree_at(b, 3, 3)) {
        printf("[%s] and [%s] give the same tree\n", a, b);
        failures++;
    }
}

static void test_different()
{
    check_different("F()", "F(,)");
    check_different("F(,)", "F(,,)");
    check_different("F(1)", "F(1,)");
    check_different("F(1)", "G(1)");
    check_different("TRUE()", "TRUE");
    check_different("Stock!A1", "A1");
    check_different("Stock!A1", "Autre!A1");
    check_different("Stock!A1:B2", "A1:B2");
    check_different("Stock!prix", "prix");
    check_different("A1:A1", "A1");
    check_different("A1:B2", "A1:B3");
    check_different("A1:B2", "A1:$B2");
    check_different("A1:B2", "B2:A1");
    // a pass over the vector sees one leaf, not two cells
    CHECK(tree_at("Stock!A1:B2", 3, 3).size() == 1);
}

static void test_limits()
{
    CHECK(tree_at(repeat("F(", 200) + "1" + repeat(")", 200), 1, 1).size() == 201);
    check_refused(repeat("F(", 201) + "1" + repeat(")", 201), DiagnosticCode::FormulaTooDeep, 402);
    // in the last argument too
    CHECK(tree_at(repeat("F(1,", 200) + "1" + repeat(")", 200), 1, 1).size() == 401);
    check_refused(repeat("F(1,", 201) + "1" + repeat(")", 201), DiagnosticCode::FormulaTooDeep,
                  802);
    // 198 levels of signs, calls and parentheses, then 2 or 3 more
    std::string mixed = repeat("-F((", 66);
    CHECK(tree_at(mixed + "-F(1)" + repeat("))", 66), 1, 1).size() == 201);
    check_refused(mixed + "-F((1))" + repeat("))", 66), DiagnosticCode::FormulaTooDeep, 268);
    check_refused(mixed + "-F(-1)" + repeat("))", 66), DiagnosticCode::FormulaTooDeep, 268);
    check_refused(mixed + "-(F(1))" + repeat("))", 66), DiagnosticCode::FormulaTooDeep, 268);
    // side by side, they do not add up
    CHECK(tree_at("F(" + repeat("G(1),", 300) + "1)", 1, 1).size() == 602);

    std::string wide = "F(1" + repeat(",1", 3999) + ")";
    Tree tree = tree_at(wide, 1, 1);
    CHECK(tree.size() == 4001);
    CHECK(written_at(tree, 1, 1) == wide);
    CHECK(tree_at(written_at(tree, 1, 1), 1, 1) == tree);
}

static void test_filled_down()
{
    Tree sum = tree_at("SUM(A$1:A1)", 1, 3);
    Tree stock = tree_at("Stock!A1", 1, 3);
    Tree other = tree_at("Autre!A1", 1, 3);

    CHECK(stock != other);
    for (int r = 1; r <= 500; r++) {
        std::string row = std::to_string(r);
        CHECK(tree_at("SUM(A$1:A" + row + ")", r, 3) == sum);
        CHECK(written_at(sum, r, 3) == "SUM(A$1:A" + row + ")");
        CHECK(tree_at("Stock!A" + row, r, 3) == stock);
        CHECK(tree_at("Autre!A" + row, r, 3) == other);
    }
    // once moved, the first corner is no longer the highest
    CHECK(written_at(tree_at("A1:A$5", 3, 3), 9, 3) == "A7:A$5");
}

static void test_outside()
{
    struct Border {
        const char *cell; // read at C3, leaves the sheet when moved to row and column
        int row, column;
    };
    const Border borders[] = {
        {"C2", 1, 3}, {"B3", 3, 1}, {"C4", last_row, 3}, {"D3", 3, last_column}};

    for (const Border &b : borders) {
        std::string cell = b.cell;
        check_outside((cell + ":$A$1").c_str(), b.row, b.column);
        check_outside(("$A$1:" + cell).c_str(), b.row, b.column);
        check_outside(("Stock!" + cell).c_str(), b.row, b.column);
        check_outside(("F(1," + cell + ")").c_str(), b.row, b.column);
    }
    CHECK(written_at(tree_at("B2:D4", 3, 3), 2, 2) == "A1:C3");
    CHECK(written_at(tree_at("B2:D4", 3, 3), last_row - 1, last_column - 1) ==
          "XFB1048574:XFD1048576");
}

static void test_locate()
{
    int row = 0, column = 0;

    CHECK(locate({-2, 1, false, false}, 3, 3, row, column) && row == 1 && column == 4);
    CHECK(locate({7, 8, true, true}, 3, 3, row, column) && row == 7 && column == 8);
    CHECK(locate({7, 1, true, false}, 3, 3, row, column) && row == 7 && column == 4);
    CHECK(locate({1, 8, false, true}, 3, 3, row, column) && row == 4 && column == 8);
    CHECK(locate({last_row, last_column, true, true}, 1, 1, row, column));
    CHECK(!locate({0, 1, true, true}, 3, 3, row, column));
    CHECK(!locate({1, 0, true, true}, 3, 3, row, column));
    CHECK(!locate({last_row + 1, 1, true, true}, 3, 3, row, column));
    CHECK(!locate({1, last_column + 1, true, true}, 3, 3, row, column));
    // offsets that would overflow if they were added first
    CHECK(!locate({INT_MAX, 0, false, false}, last_row, 1, row, column));
    CHECK(!locate({0, INT_MAX, false, false}, 1, last_column, row, column));
    CHECK(!locate({INT_MIN, 0, false, false}, 1, 1, row, column));
    CHECK(!locate({0, INT_MIN, false, false}, 1, 1, row, column));
}

int main()
{
    test_cases();
    test_different();
    test_limits();
    test_filled_down();
    test_outside();
    test_locate();
    return report();
}
