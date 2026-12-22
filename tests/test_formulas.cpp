#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "check.h"
#include "formula/functions.h"
#include "formula/workbook_formulas.h"
#include "model/cell_ref.h"
#include "reader/xlsx_reader.h"
#include "trees.h"

static Cell at(const char *ref, CellKind kind, const char *formula = "", int group = -1)
{
    Cell cell;
    CHECK(read_cell_ref(ref, cell.row, cell.column) != nullptr);
    cell.kind = kind;
    cell.formula = formula;
    cell.shared_group = group;
    return cell;
}

static Cell text(const char *ref, const char *formula, int group = -1)
{
    return at(ref, CellKind::Formula, formula, group);
}

static Cell follower(const char *ref, int group)
{
    return at(ref, CellKind::SharedFormula, "", group);
}

struct Result {
    std::vector<SheetFormulas> formulas;
    std::vector<Diagnostic> refusals;
};

static Result read(const Workbook &workbook)
{
    Result result;
    read_formulas(workbook, result.formulas, result.refusals);
    CHECK(result.formulas.size() == workbook.sheets.size());
    for (size_t i = 0; i < result.formulas.size(); i++)
        CHECK(result.formulas[i].tree_of.size() == workbook.sheets[i].cells.size());
    return result;
}

static Result read_cells(const std::vector<Cell> &cells)
{
    Workbook workbook;
    workbook.sheets = {{"Stock", cells}};
    return read(workbook);
}

static bool is(const Diagnostic &d, DiagnosticCode code, const char *ref, const char *detail = "",
               int position = 0, const char *sheet = "Stock")
{
    return d.code == code && d.sheet == sheet && write_cell_ref(d.row, d.column) == ref &&
           d.detail == detail && d.position == position;
}

static bool indexes(const Result &result, const std::vector<int> &expected, size_t sheet = 0)
{
    return result.formulas[sheet].tree_of == expected;
}

static void check_functions()
{
    for (const char *name :
         {"SUM", "IF", "AND", "OR", "MIN", "MAX", "AVERAGE", "ABS", "ROUND", "IFERROR", "INDEX",
          "MATCH", "VLOOKUP", "SUMIF", "SUMPRODUCT", "NPV", "sum", "IfError"})
        CHECK(is_supported(name));
    for (const char *name : {"OFFSET", "INDIRECT", "NOW", "MEDIAN", "SU", "SUMX", "", "_xlfn.SUM"})
        CHECK(!is_supported(name));

    Result result = read_cells({text("B1", "sum(1)")});
    CHECK(result.refusals.empty() && indexes(result, {0}));

    result = read_cells({text("B1", "OFFSET(A1,1,1)+indirect(B2)+offset(A1,1,1)"),
                         text("B2", "Now()+NOW()"), text("B3", "OFFSET(INDIRECT(A1),1,1)")});
    CHECK(result.refusals.size() == 5);
    if (result.refusals.size() == 5) {
        CHECK(is(result.refusals[0], DiagnosticCode::FunctionUnsupported, "B1", "OFFSET"));
        CHECK(is(result.refusals[1], DiagnosticCode::FunctionUnsupported, "B1", "indirect"));
        CHECK(is(result.refusals[2], DiagnosticCode::FunctionUnsupported, "B2", "Now"));
        // the order of the vector, where an argument comes before its call
        CHECK(is(result.refusals[3], DiagnosticCode::FunctionUnsupported, "B3", "INDIRECT"));
        CHECK(is(result.refusals[4], DiagnosticCode::FunctionUnsupported, "B3", "OFFSET"));
    }
    CHECK(indexes(result, {refused_formula, refused_formula, refused_formula}) &&
          result.formulas[0].trees.empty());
}

static void check_cells()
{
    // a refused cell, here by the reader, must never pass for a constant
    Result result = read_cells({at("A1", CellKind::Constant), at("B1", CellKind::Refused, "A1+"),
                                text("C3", "A3*2"), text("C4", "A4*2"), text("C5", "A5*3")});
    CHECK(no_formula == -1 && refused_formula == -2);
    CHECK(result.refusals.empty() && indexes(result, {no_formula, refused_formula, 0, 0, 1}));
    CHECK(result.formulas[0].trees.size() == 2);

    result = read_cells({text("C3", "1+")});
    CHECK(result.refusals.size() == 1 &&
          is(result.refusals[0], DiagnosticCode::OperandMissing, "C3", "", 3));
    CHECK(indexes(result, {refused_formula}) && result.formulas[0].trees.empty());

    // nothing is left from an earlier call
    Workbook empty;
    read_formulas(empty, result.formulas, result.refusals);
    CHECK(result.formulas.empty() && result.refusals.empty());
}

static void check_sheets()
{
    Workbook workbook;
    workbook.sheets = {{"Un", {text("B1", "A1", 0), follower("B2", 0), text("C1", "X()")}},
                       {"Deux", {text("B1", "A1*2", 0), follower("B2", 0), text("C1", "Y()")}},
                       {"Trois", {text("B1", "A1", 0)}}};
    Result result = read(workbook);
    CHECK(indexes(result, {0, 0, refused_formula}, 0));
    CHECK(indexes(result, {0, 0, refused_formula}, 1));
    CHECK(indexes(result, {0}, 2));
    CHECK(result.formulas[0].trees == std::vector<Tree>{tree_at("A1", 1, 2)});
    CHECK(result.formulas[1].trees == std::vector<Tree>{tree_at("A1*2", 1, 2)});
    CHECK(result.formulas[2].trees == result.formulas[0].trees);
    CHECK(result.refusals.size() == 2);
    if (result.refusals.size() == 2) {
        CHECK(is(result.refusals[0], DiagnosticCode::FunctionUnsupported, "C1", "X", 0, "Un"));
        CHECK(is(result.refusals[1], DiagnosticCode::FunctionUnsupported, "C1", "Y", 0, "Deux"));
    }
}

// every formula is refused for its group, and no tree is kept
static void check_group_refused(const Result &result, const std::vector<const char *> &refs)
{
    CHECK(result.refusals.size() == refs.size());
    if (result.refusals.size() == refs.size())
        for (size_t i = 0; i < refs.size(); i++)
            CHECK(is(result.refusals[i], DiagnosticCode::SharedGroupInvalid, refs[i]));
    for (int index : result.formulas[0].tree_of)
        CHECK(index == refused_formula);
    CHECK(result.formulas[0].trees.empty());
}

static void check_groups()
{
    Result result = read_cells({follower("C3", 0), follower("C4", 0), text("C5", "A5+1", 0)});
    CHECK(result.refusals.empty() && indexes(result, {0, 0, 0}));
    CHECK(result.formulas[0].trees == std::vector<Tree>{tree_at("A5+1", 5, 3)});

    result = read_cells({text("C3", "A3", 0), text("C4", "A4", 0), follower("C5", 0)});
    CHECK(result.refusals.empty() && indexes(result, {0, 0, 0}));

    // nothing says which text is right, so the cells that hold one are refused too
    // the third text agrees with the first one, the group stays ambiguous
    result = read_cells({text("C3", "A3", 0), follower("C4", 0), text("C5", "B5", 0),
                         text("C6", "A6", 0), follower("C7", 0)});
    check_group_refused(result, {"C3", "C4", "C5", "C6", "C7"});

    // a text that cannot be read keeps its own reason
    const char *pairs[][2] = {{"A3", "1+"}, {"1+", "A4"}, {"1+", "1+"}};
    for (const auto &pair : pairs) {
        result = read_cells({text("C3", pair[0], 0), text("C4", pair[1], 0), follower("C5", 0)});
        CHECK(result.refusals.size() == 3);
        for (int i = 0; i < 2 && result.refusals.size() == 3; i++) {
            bool unread = std::string(pair[i]) == "1+";
            CHECK(is(result.refusals[i],
                     unread ? DiagnosticCode::OperandMissing : DiagnosticCode::SharedGroupInvalid,
                     i == 0 ? "C3" : "C4", "", unread ? 3 : 0));
        }
        CHECK(!result.refusals.empty() &&
              is(result.refusals.back(), DiagnosticCode::SharedGroupInvalid, "C5"));
    }

    // a text that can be read is refused for its group before its functions
    result = read_cells({text("C3", "X()", 0), text("C4", "Y()", 0)});
    check_group_refused(result, {"C3", "C4"});

    // a text covered by an array formula may be the master, wherever it is
    const Cell covered = at("C4", CellKind::Refused, "B4", 0);
    result = read_cells({text("C3", "A3", 0), covered, follower("C5", 0)});
    check_group_refused(result, {"C3", "C5"});
    result = read_cells({covered, text("C5", "A5", 0), follower("C6", 0)});
    check_group_refused(result, {"C5", "C6"});
    result = read_cells({covered, follower("C5", 0)});
    check_group_refused(result, {"C5"});

    // a covered cell without a text says nothing of the group
    result =
        read_cells({text("C3", "A3", 0), at("C4", CellKind::Refused, "", 0), follower("C5", 0)});
    CHECK(result.refusals.empty() && indexes(result, {0, refused_formula, 0}));

    // no text, and a negative group
    result = read_cells({follower("C3", 3), text("C4", "A4", -1), follower("C5", -1)});
    CHECK(result.refusals.size() == 2);
    if (result.refusals.size() == 2) {
        CHECK(is(result.refusals[0], DiagnosticCode::SharedGroupInvalid, "C3"));
        CHECK(is(result.refusals[1], DiagnosticCode::SharedGroupInvalid, "C5"));
    }
    CHECK(indexes(result, {refused_formula, 0, refused_formula}));
}

static void check_refused_text()
{
    Result result = read_cells({follower("B1", 0), text("B2", "1+", 0), follower("B3", 0)});
    CHECK(result.refusals.size() == 3);
    if (result.refusals.size() == 3)
        for (int i = 0; i < 3; i++)
            CHECK(is(result.refusals[i], DiagnosticCode::OperandMissing,
                     write_cell_ref(i + 1, 2).c_str(), "", 3));
    CHECK(indexes(result, {refused_formula, refused_formula, refused_formula}) &&
          result.formulas[0].trees.empty());

    // the reference of the follower would leave the sheet, which is not said twice
    result = read_cells({text("B2", "X()+A1", 0), follower("B1", 0)});
    CHECK(result.refusals.size() == 2);
    if (result.refusals.size() == 2)
        CHECK(is(result.refusals[1], DiagnosticCode::FunctionUnsupported, "B1", "X"));

    result = read_cells({text("B1", "X()+Y()", 0), follower("B2", 0)});
    CHECK(result.refusals.size() == 4);
    if (result.refusals.size() == 4) {
        CHECK(is(result.refusals[2], DiagnosticCode::FunctionUnsupported, "B2", "X"));
        CHECK(is(result.refusals[3], DiagnosticCode::FunctionUnsupported, "B2", "Y"));
    }
    CHECK(indexes(result, {refused_formula, refused_formula}));

    // the tree of a group is shared with the same formula outside it
    result = read_cells({follower("C3", 0), text("C4", "A4", 0), text("C5", "B5"), text("C6", "A6"),
                         follower("C7", 0)});
    CHECK(result.refusals.empty() && indexes(result, {0, 0, 1, 0, 0}));
    CHECK(result.formulas[0].trees.size() == 2);
}

// the follower is refused, the text is kept
static void check_leaves(const char *ref, const char *formula, const char *followed)
{
    Result result = read_cells({text(ref, formula, 0), follower(followed, 0)});
    if (result.refusals.size() != 1 ||
        !is(result.refusals[0], DiagnosticCode::ReferenceOutside, followed) ||
        !indexes(result, {0, refused_formula})) {
        printf("[%s] at %s, followed at %s: not refused\n", formula, ref, followed);
        failures++;
    }
}

static void check_outside_followers()
{
    check_leaves("C3", "B2", "C1");
    check_leaves("C3", "B2", "A3");
    check_leaves("A1", "B1", "XFD1");
    check_leaves("A1", "A2", "A1048576");
    check_leaves("B2", "Autre!A2", "A2");
    // the first corner of a range, then the second one
    check_leaves("B2", "SUM(A1:B2)", "A2");
    check_leaves("B2", "SUM(A1:B2)", "B1");
    check_leaves("A1", "SUM(A1:B1)", "XFD1");
    check_leaves("A1", "SUM(A1:A2)", "A1048576");

    // an absolute reference does not move, and the edge itself is inside
    Result result = read_cells({text("C3", "$A$1+B2", 0), follower("B2", 0)});
    CHECK(result.refusals.empty() && indexes(result, {0, 0}));
}

static int count_trees(const Result &result)
{
    int count = 0;
    for (const SheetFormulas &sheet : result.formulas)
        count += int(std::count_if(sheet.tree_of.begin(), sheet.tree_of.end(),
                                   [](int index) { return index >= 0; }));
    return count;
}

static Result read_file(const std::string &path, Workbook &workbook)
{
    Diagnostic problem;
    CHECK(read_xlsx(path, workbook, problem));
    return read(workbook);
}

static void check_workbooks(const std::string &folder)
{
    Workbook workbook;
    Result result = read_file(folder + "/filled_down.xlsx", workbook);
    CHECK(result.refusals.empty() && count_trees(result) == 572);
    CHECK(result.formulas.size() == 1 && result.formulas[0].trees.size() == 2);
    // C3 comes first in the file, then G3
    for (size_t i = 0; i < workbook.sheets[0].cells.size(); i++) {
        const Cell &c = workbook.sheets[0].cells[i];
        int expected = c.kind == CellKind::Constant ? no_formula : c.column == 3 ? 0 : 1;
        CHECK(result.formulas[0].tree_of[i] == expected);
    }

    result = read_file(folder + "/grammar.xlsx", workbook);
    CHECK(result.refusals.empty() && count_trees(result) == 34);

    result = read_file(folder + "/solar_plant.xlsx", workbook);
    CHECK(result.refusals.empty() && count_trees(result) == 253);
    CHECK(result.formulas.size() == 3);
    if (result.formulas.size() == 3) {
        // one tree for each column of Projection, two for the debt whose first row differs
        CHECK(result.formulas[0].trees.empty());
        CHECK(result.formulas[1].trees.size() == 11);
        CHECK(result.formulas[2].trees.size() == 4);
    }

    result = read_file(folder + "/unsupported.xlsx", workbook);
    CHECK(count_trees(result) == 2 && result.refusals.size() == 4);
    if (result.refusals.size() == 4) {
        const char *expected[][2] = {
            {"C1", "OFFSET"}, {"C2", "INDIRECT"}, {"C5", "NOW"}, {"C6", "MEDIAN"}};
        for (int i = 0; i < 4; i++)
            CHECK(is(result.refusals[i], DiagnosticCode::FunctionUnsupported, expected[i][0],
                     expected[i][1], 0, "Refus"));
    }

    result = read_file(folder + "/unusual.xlsx", workbook);
    CHECK(result.refusals.empty());
}

int main(int argc, char **argv)
{
    check_functions();
    check_cells();
    check_sheets();
    check_groups();
    check_refused_text();
    check_outside_followers();
    check_workbooks(argc > 1 ? argv[1] : "tests/workbooks");
    return report();
}
