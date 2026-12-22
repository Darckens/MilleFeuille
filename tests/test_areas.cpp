#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "check.h"
#include "formula/workbook_formulas.h"
#include "graph/areas.h"
#include "graph/directory.h"
#include "model/cell_ref.h"
#include "reader/xlsx_reader.h"
#include "trees.h"

// "0:B3 1:G1:G3", the sheet then its cells
static std::string show_areas(const std::vector<Area> &areas)
{
    std::string shown;
    for (const Area &a : areas) {
        shown += (shown.empty() ? "" : " ") + std::to_string(a.sheet) + ":" +
                 write_cell_ref(a.range.top, a.range.left);
        if (a.range.top != a.range.bottom || a.range.left != a.range.right)
            shown += ":" + write_cell_ref(a.range.bottom, a.range.right);
    }
    return shown;
}

// a formula of the cell at ref in this sheet must read these areas
static void check_areas(const Directory &directory, const std::string &formula, int sheet,
                        const char *ref, const char *expected)
{
    int row = 0, column = 0;
    CHECK(read_cell_ref(ref, row, column) != nullptr);
    std::vector<Area> areas(2);
    Diagnostic problem;
    bool read =
        read_areas(directory, tree_at(formula, row, column), sheet, row, column, areas, problem);
    if (!read || show_areas(areas) != expected) {
        printf("areas of [%s]: %d, got [%s], code %d\n", formula.c_str(), int(read),
               show_areas(areas).c_str(), int(problem.code));
        failures++;
    }
}

// the tree is resolved at row, column of this sheet and must be refused
static void check_tree_refused(const Directory &directory, const Tree &tree, int sheet, int row,
                               int column, DiagnosticCode code, const char *detail)
{
    std::vector<Area> areas(2);
    Diagnostic problem = {DiagnosticCode::FileUnreadable, "Stock", 3, 3, "old", 99};
    bool read = read_areas(directory, tree, sheet, row, column, areas, problem);
    if (read || problem.code != code || problem.detail != detail) {
        printf("refusal: %d, code %d, detail [%s], expected [%s]\n", int(read), int(problem.code),
               problem.detail.c_str(), detail);
        failures++;
    }
    CHECK(areas.empty() && problem.position == 0);
    CHECK(problem.sheet == "Stock" && problem.row == 3 && problem.column == 3);
}

// for a formula in C3
static void check_refused_in(const Directory &directory, const std::string &formula,
                             DiagnosticCode code, const char *detail = "", int sheet = 0)
{
    int before = failures;
    check_tree_refused(directory, tree_at(formula, 3, 3), sheet, 3, 3, code, detail);
    if (failures != before)
        printf("  in [%s]\n", formula.c_str());
}

static Workbook sheets_named(const std::vector<std::string> &names)
{
    Workbook workbook;
    for (const std::string &name : names)
        workbook.sheets.push_back({name, {}});
    return workbook;
}

static void check_references()
{
    Directory d = read_directory(sheets_named({"Stock", "Autre feuille"}));
    check_areas(d, "A1", 0, "C3", "0:A1");
    check_areas(d, "A1+B2:C4", 1, "C3", "1:A1 1:B2:C4");
    check_areas(d, "'Autre feuille'!A1+Stock!B2", 0, "C3", "1:A1 0:B2");
    check_areas(d, "1+\"a\"&TRUE", 0, "C3", "");
    check_areas(d, "B2:A1", 0, "C3", "0:A1:B2");
    check_areas(d, "A2:B1", 0, "C3", "0:A1:B2");
    check_areas(d, "A1+A1", 0, "C3", "0:A1 0:A1");

    // read in B1 then moved down or right: the first corner passes the second one
    std::vector<Area> areas;
    Diagnostic problem;
    CHECK(read_areas(d, tree_at("A1:A$5", 1, 2), 0, 9, 2, areas, problem));
    CHECK(show_areas(areas) == "0:A5:A9");
    CHECK(read_areas(d, tree_at("A1:$B1", 1, 2), 0, 1, 6, areas, problem));
    CHECK(show_areas(areas) == "0:B1:E1");

    // one column to the left of its cell, then in column A; each corner of a range
    for (const char *formula : {"A1", "A1:$C$3", "$C$3:A1", "Stock!A1"})
        check_tree_refused(d, tree_at(formula, 1, 2), 0, 1, 1, DiagnosticCode::ReferenceOutside,
                           "");

    check_areas(d, "A1" + repeat("+A1", 1) + repeat("%", 4000), 0, "C3", "0:A1 0:A1");
}

static void check_sheet_names()
{
    Directory d = read_directory(sheets_named({"Stock", "\xC3\x89T\xC3\x89", "Deux", "DEUX"}));
    check_areas(d, "stock!A1+STOCK!A2", 0, "C3", "0:A1 0:A2");
    check_areas(d, "'\xC3\x89t\xC3\x89'!A1", 0, "C3", "1:A1");
    check_refused_in(d, "Stok!A1", DiagnosticCode::SheetUnknown, "Stok");
    check_refused_in(d, "SUM(Stok!A1:A2)", DiagnosticCode::SheetUnknown, "Stok");
    // only ascii letters ignore case
    check_refused_in(d, "'\xC3\xA9t\xC3\xA9'!A1", DiagnosticCode::SheetUnknown,
                     "\xC3\xA9t\xC3\xA9");
    check_refused_in(d, "Deux!A1", DiagnosticCode::SheetUnknown, "Deux");
    check_refused_in(d, "DEUX!A1", DiagnosticCode::SheetUnknown, "DEUX");
    // a formula of one of them names no sheet: nothing to guess
    check_areas(d, "A1", 3, "C3", "3:A1");

    d = read_directory(sheets_named({"a", "A", "a"}));
    check_refused_in(d, "a!A1", DiagnosticCode::SheetUnknown, "a");
}

static void check_names()
{
    Workbook workbook = sheets_named({"Stock", "Autre"});
    workbook.names = {{"prix", "Stock!$A$1", -1},
                      {"Prix", "Stock!$A$2", 1},
                      {"seul", "Stock!$A$3", 1},
                      {"\xC3\x89T\xC3\x89", "1", -1}};
    Directory d = read_directory(workbook);

    check_areas(d, "prix", 0, "C3", "0:A1");
    check_areas(d, "PRIX", 0, "C3", "0:A1");
    // the name of the sheet hides the one of the whole workbook
    check_areas(d, "prix", 1, "C3", "0:A2");
    check_areas(d, "autre!pRiX", 0, "C3", "0:A2");
    check_areas(d, "Autre!seul+seul", 1, "C3", "0:A3 0:A3");
    check_areas(d, "\xC3\x89t\xC3\x89", 0, "C3", "");

    check_refused_in(d, "seul", DiagnosticCode::NameUnknown, "seul");
    check_refused_in(d, "Couts", DiagnosticCode::NameUnknown, "Couts");
    check_refused_in(d, "Stock!prix", DiagnosticCode::NameUnknown, "Stock!prix");
    check_refused_in(d, "Stok!prix", DiagnosticCode::SheetUnknown, "Stok");
    check_refused_in(d, "\xC3\xA9t\xC3\xA9", DiagnosticCode::NameUnknown, "\xC3\xA9t\xC3\xA9");
}

// excel ignores the case of accented letters too: the name of Stock would hide the one of the
// workbook
static void check_accented_names()
{
    Workbook workbook = sheets_named({"Stock", "Autre", "Trois"});
    workbook.names = {{"\xC3\xA9t\xC3\xA9", "Stock!$A$1", -1},
                      {"\xC3\x89T\xC3\x89", "Stock!$A$2", 0},
                      {"prix", "Stock!$A$3", -1},
                      {"seul", "Stock!$A$4", 2}};
    Directory d = read_directory(workbook);

    check_refused_in(d, "\xC3\xA9t\xC3\xA9", DiagnosticCode::NameUnsupported, "\xC3\xA9t\xC3\xA9");
    // no name of its own, then an ascii one only
    check_areas(d, "\xC3\xA9t\xC3\xA9", 1, "C3", "0:A1");
    check_areas(d, "\xC3\xA9t\xC3\xA9", 2, "C3", "0:A1");
    check_areas(d, "prix", 0, "C3", "0:A3");
    check_areas(d, "\xC3\x89T\xC3\x89", 0, "C3", "0:A2");
    check_areas(d, "Stock!\xC3\x89T\xC3\x89", 1, "C3", "0:A2");

    // only a name of the sheet with the same ascii letters can be another spelling
    workbook.names = {{"co\xC3\xBBt", "Stock!$B$1", 0},
                      {"taux_\xC3\xA9t\xC3\xA9", "Stock!$B$2", -1},
                      {"\xC3\xA9", "Stock!$B$3", -1},
                      {"\xC3\xA0", "Stock!$B$4", 0},
                      {"cot", "Stock!$B$5", -1}};
    d = read_directory(workbook);

    // an ascii name is never another spelling of an accented one
    check_areas(d, "cot", 0, "C3", "0:B5");

    check_areas(d, "co\xC3\xBBt*taux_\xC3\xA9t\xC3\xA9", 0, "C3", "0:B1 0:B2");
    check_refused_in(d, "no\xC3\xABl", DiagnosticCode::NameUnknown, "no\xC3\xABl");
    // no ascii letter tells them apart: a doubt remains
    check_refused_in(d, "\xC3\xA9", DiagnosticCode::NameUnsupported, "\xC3\xA9");
    check_areas(d, "\xC3\xA9", 1, "C3", "0:B3");
}

// a chart sheet has no cell: reading one must not give an empty cell
static void check_other_sheets()
{
    Workbook workbook = sheets_named({"Stock", "Dessin"});
    workbook.sheets[1].is_worksheet = false;
    workbook.names = {{"x", "Dessin!$A$1", -1}, {"zone", "Dessin!$A$1:$B$2", -1}, {"taux", "2", 1}};
    Directory d = read_directory(workbook);
    for (const char *formula : {"Dessin!A1", "dessin!A1:B2", "SUM(A1,Dessin!A1:B2)", "x", "1+X",
                                "SUM(zone)", "SUMIF(Dessin!A1:A2,1)"})
        check_refused_in(d, formula, DiagnosticCode::SheetNotWorksheet, "Dessin");
    // nothing of the chart is read
    check_areas(d, "Dessin!taux+A1", 0, "C3", "0:A1");
}

// the name x holds this text, a formula of Stock uses it
static Directory holding(const std::string &content)
{
    Workbook workbook = sheets_named({"Stock", "Autre feuille", "Deux", "DEUX"});
    workbook.names = {{"autre", "Stock!$A$1", -1}, {"x", content, -1}};
    return read_directory(workbook);
}

static void check_contents()
{
    const std::pair<const char *, const char *> cells[] = {
        {"Stock!$B$3", "0:B3"},
        {"stock!$B$3:$C$4", "0:B3:C4"},
        {"Stock!$C$4:$B$3", "0:B3:C4"},
        {"'Autre feuille'!$A$1", "1:A1"},
    };
    for (const auto &[content, expected] : cells) {
        Directory d = holding(content);
        check_areas(d, "x", 0, "C3", expected);
        check_areas(d, "x", 1, "Z9", expected);
        CHECK(d.names.at({-1, "X"}).kind == NameKind::Cells);
    }

    for (const char *content :
         {"2", "\"a\"", "TRUE", "false", "-2", "+-2%", "(2)", "-(50%)", "((\"a\"))"}) {
        Directory d = holding(content);
        check_areas(d, "x+1", 0, "C3", "");
        const NameTarget &target = d.names.at({-1, "X"});
        CHECK(target.kind == NameKind::Constant && target.constant == tree_at(content, 1, 1));
    }

    for (const char *content : {"Stock!$A$1+1",
                                "1+2",
                                "SUM(Stock!$A$1)",
                                "TRUE()",
                                "autre",
                                "Stock!autre",
                                "Stock!A1",
                                "Stock!$A1",
                                "Stock!A$1",
                                "Stock!A1:$B$2",
                                "Stock!$A$1:B2",
                                "Stock!$A$1:$B2",
                                "$A$1",
                                "$A$1:$B$2",
                                "Stok!$A$1",
                                "Deux!$A$1",
                                "#REF!",
                                "#N/A",
                                "Stock!#REF!",
                                "Stock!$A$1,Stock!$B$1",
                                "(Stock!$A$1)",
                                "-Stock!$A$1",
                                "Stock!$A:$A",
                                "1+",
                                ""}) {
        Directory d = holding(content);
        int before = failures;
        check_refused_in(d, "x", DiagnosticCode::NameUnsupported, "x");
        check_refused_in(d, "Stock!prix+1", DiagnosticCode::NameUnknown, "Stock!prix");
        if (failures != before)
            printf("  content [%s]\n", content);
    }

    // a sheet without a name in the file must not catch the references that name no sheet
    Workbook workbook = sheets_named({""});
    workbook.names = {{"x", "$A$1", -1}};
    check_refused_in(read_directory(workbook), "x", DiagnosticCode::NameUnsupported, "x");
}

static void check_twice()
{
    Workbook workbook = sheets_named({"Stock", "Autre"});
    workbook.names = {{"a", "1", -1}, {"A", "1", -1},          {"b", "1", 0},         {"b", "2", 0},
                      {"b", "3", 0},  {"c", "Stock!$A$1", -1}, {"c", "Stock!$A$2", 0}};
    Directory d = read_directory(workbook);

    check_refused_in(d, "a", DiagnosticCode::NameUnsupported, "a");
    check_refused_in(d, "b", DiagnosticCode::NameUnsupported, "b");
    check_refused_in(d, "Stock!B", DiagnosticCode::NameUnsupported, "Stock!B");
    // once in each scope is not twice
    check_areas(d, "c", 0, "C3", "0:A2");
    check_areas(d, "c", 1, "C3", "0:A1");
}

static void check_sumif()
{
    Workbook workbook = sheets_named({"Stock", "Autre"});
    workbook.names = {{"col", "Autre!$A$1:$A$3", -1},
                      {"one", "Autre!$B$1", -1},
                      {"two", "2", -1},
                      {"bad", "1+1", -1}};
    Directory d = read_directory(workbook);

    check_areas(d, "SUMIF(A1:A3,\">0\")", 0, "C3", "0:A1:A3");
    check_areas(d, "SUMIF(A1,1)+SUMIF(two,1)+SUMIF(1,1)", 0, "C3", "0:A1");
    check_areas(d, "SUMIF(A1:A3,\">0\",B1:B3)", 0, "C3", "0:A1:A3 0:B1:B3");
    check_areas(d, "SUMIF(A1:B2,two,Autre!D5:E6)", 0, "C3", "0:A1:B2 1:D5:E6");
    check_areas(d, "SUMIF(A1,1,B1)", 0, "C3", "0:A1 0:B1");
    check_areas(d, "SUMIF(col,1,B1:B3)", 0, "C3", "1:A1:A3 0:B1:B3");
    check_areas(d, "SUMIF(B3:B1,1,col)", 0, "C3", "0:B1:B3 1:A1:A3");
    check_areas(d, "SUMIF(one,1,A1)", 0, "C3", "1:B1 0:A1");
    check_areas(d, "SUMIF(A1:A2,SUMIF(B1:B2,1,C1:C2),D1:D2)", 0, "C3",
                "0:A1:A2 0:B1:B2 0:C1:C2 0:D1:D2");

    for (const char *formula : {"SUMIF(A1:A3,1,B1)",
                                "SUMIF(A1,1,B1:B3)",
                                "SUMIF(A1:A3,1,B1:B4)",
                                "SUMIF(A1:A2,1,B1:C1)",
                                "SUMIF(A1:B3,1,C1:C3)",
                                "SUMIF(A1:A3,1,B1:C3)",
                                "sumif(A1:A3,1,B1)",
                                "SumIf(col,1,one)",
                                "SUMIF(A1:A3,1,)",
                                "SUMIF(,1,A1)",
                                "SUMIF(two,1,A1)",
                                "SUMIF(A1,1,two)",
                                "SUMIF(1,1,A1)",
                                "SUMIF(A1,1,1)",
                                "SUMIF((A1:A3),1,B1:B3)",
                                "SUMIF(A1:A3,1,(B1:B3))",
                                "SUMIF(A1:A3,1,B1:B3*2)",
                                "SUMIF(SUM(A1),1,A1)",
                                "SUMIF(SUMIF(A1,1,B1),1,C1)",
                                "SUM(SUMIF(A1:A2,1,B1:B3))",
                                "SUMIF(A1,SUMIF(A1:A2,1,B1),C1)",
                                "SUMIF(A1:A3,1,B1)+nope"})
        check_refused_in(d, formula, DiagnosticCode::SumRangeShape);

    // an argument comes before its call in the vector
    check_refused_in(d, "SUMIF(A1:A3,1,nope)", DiagnosticCode::NameUnknown, "nope");
    check_refused_in(d, "SUMIF(bad,1,A1)", DiagnosticCode::NameUnsupported, "bad");
}

static void check_first_problem()
{
    Directory d = read_directory(sheets_named({"Stock"}));
    check_refused_in(d, "A1+Stok!A1+nope", DiagnosticCode::SheetUnknown, "Stok");
    check_refused_in(d, "A1+nope+Stok!A1", DiagnosticCode::NameUnknown, "nope");
}

static bool is(const Diagnostic &d, DiagnosticCode code, const char *sheet, const char *ref,
               const char *detail)
{
    return d.code == code && d.sheet == sheet && write_cell_ref(d.row, d.column) == ref &&
           d.detail == detail && d.position == 0;
}

static Cell formula_at(const char *ref, const char *formula)
{
    Cell cell;
    CHECK(read_cell_ref(ref, cell.row, cell.column) != nullptr);
    cell.kind = CellKind::Formula;
    cell.formula = formula;
    return cell;
}

static void check_refusals()
{
    Workbook workbook = sheets_named({"Un", "Deux"});
    Cell constant = formula_at("A1", "");
    constant.kind = CellKind::Constant;
    workbook.sheets[0].cells = {constant, formula_at("B1", "local"), formula_at("B2", "X()"),
                                formula_at("B3", "nope"), formula_at("B4", "local")};
    workbook.sheets[1].cells = {formula_at("B1", "local"), formula_at("B2", "Un!A1")};
    workbook.names = {{"local", "Un!$A$1", 0}, {"unused", "1+1", -1}};

    std::vector<SheetFormulas> formulas;
    std::vector<Diagnostic> refusals;
    read_formulas(workbook, formulas, refusals);
    CHECK(refusals.size() == 1);
    size_t trees = formulas[0].trees.size();
    refuse_unresolved(workbook, read_directory(workbook), formulas, refusals);

    CHECK(refusals.size() == 3);
    if (refusals.size() == 3) {
        CHECK(is(refusals[1], DiagnosticCode::NameUnknown, "Un", "B3", "nope"));
        CHECK(is(refusals[2], DiagnosticCode::NameUnknown, "Deux", "B1", "local"));
    }
    CHECK((formulas[0].tree_of ==
           std::vector<int>{no_formula, 0, refused_formula, refused_formula, 0}));
    CHECK((formulas[1].tree_of == std::vector<int>{refused_formula, 1}));
    CHECK(formulas[0].trees.size() == trees);
}

// one tree for two cells, readable from one of them only
static void check_shared_tree()
{
    Workbook workbook = sheets_named({"Stock"});
    workbook.sheets[0].cells = {formula_at("B1", ""), formula_at("A2", ""), formula_at("B3", ""),
                                formula_at("A4", "")};
    std::vector<SheetFormulas> formulas = {{{tree_at("A1", 1, 2)}, {0, 0, 0, 0}}};
    std::vector<Diagnostic> refusals;
    refuse_unresolved(workbook, read_directory(workbook), formulas, refusals);

    CHECK((formulas[0].tree_of == std::vector<int>{0, refused_formula, 0, refused_formula}));
    CHECK(refusals.size() == 2);
    if (refusals.size() == 2) {
        CHECK(is(refusals[0], DiagnosticCode::ReferenceOutside, "Stock", "A2", ""));
        CHECK(is(refusals[1], DiagnosticCode::ReferenceOutside, "Stock", "A4", ""));
    }
}

struct Book {
    Workbook workbook;
    Directory directory;
    std::vector<SheetFormulas> formulas;
};

// no formula of this workbook may be refused for its sheets or names
static Book read_book(const std::string &path)
{
    Book book;
    Diagnostic problem;
    CHECK(read_xlsx(path, book.workbook, problem));
    std::vector<Diagnostic> refusals;
    read_formulas(book.workbook, book.formulas, refusals);
    size_t before = refusals.size();
    book.directory = read_directory(book.workbook);
    refuse_unresolved(book.workbook, book.directory, book.formulas, refusals);
    if (refusals.size() != before) {
        printf("%s: %zu new refusals\n", path.c_str(), refusals.size() - before);
        failures++;
    }
    return book;
}

// the areas of the formula of the cell at ref, "missing" without one
static std::string areas_of(const Book &book, int sheet, const char *ref)
{
    const std::vector<Cell> &cells = book.workbook.sheets[sheet].cells;

    for (size_t i = 0; i < cells.size(); i++) {
        int index = book.formulas[sheet].tree_of[i];
        if (write_cell_ref(cells[i].row, cells[i].column) != ref || index < 0)
            continue;
        std::vector<Area> areas;
        Diagnostic problem;
        CHECK(read_areas(book.directory, book.formulas[sheet].trees[index], sheet, cells[i].row,
                         cells[i].column, areas, problem));
        return show_areas(areas);
    }
    return "missing";
}

static void check_workbooks(const std::string &folder)
{
    read_book(folder + "/grammar.xlsx");
    read_book(folder + "/unsupported.xlsx");

    Book book = read_book(folder + "/solar_plant.xlsx");
    CHECK(areas_of(book, 1, "C2") == "0:B3 0:B4 1:A2 0:G1:G3 0:B12 0:E1:E3");
    CHECK(areas_of(book, 1, "C26") == "0:B3 0:B4 1:A26 0:G1:G3 0:B12 0:E1:E3");
    CHECK(areas_of(book, 2, "B1") == "0:B11 1:I2:I26 0:B6 0:B8");

    book = read_book(folder + "/filled_down.xlsx");
    CHECK(areas_of(book, 0, "C502") == "0:C501 0:E1 0:A502 0:B502");
    CHECK(areas_of(book, 0, "J20") == "0:A20 0:J1");

    book = read_book(folder + "/unusual.xlsx");
    check_areas(book.directory, "seuil", 0, "B1", "0:A2");
    check_areas(book.directory, "seuil", 1, "B1", "0:A2");
    check_areas(book.directory, "seuil", 2, "B1", "2:A3");
}

int main(int argc, char **argv)
{
    check_references();
    check_sheet_names();
    check_names();
    check_accented_names();
    check_other_sheets();
    check_contents();
    check_twice();
    check_sumif();
    check_first_problem();
    check_refusals();
    check_shared_tree();
    check_workbooks(argc > 1 ? argv[1] : "tests/workbooks");
    return report();
}
