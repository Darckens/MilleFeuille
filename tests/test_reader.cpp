#include "check.h"
#include "model/cell_ref.h"
#include "reader/xlsx_reader.h"

static std::string folder;

static Workbook open(const char *file)
{
    Workbook workbook;
    std::string problem;
    if (!read_xlsx(folder + "/" + file, workbook, problem)) {
        printf("%s: %s\n", file, problem.c_str());
        failures++;
    }
    return workbook;
}

static int count(const Workbook &workbook, CellKind kind)
{
    int n = 0;
    for (const Sheet &s : workbook.sheets)
        for (const Cell &c : s.cells)
            n += c.kind == kind;
    return n;
}

// a missing cell comes back empty, which fails the check without crashing
static Cell find_cell(const Workbook &workbook, size_t sheet, const char *ref)
{
    int row = 0, column = 0;
    read_cell_ref(ref, row, column);
    if (sheet < workbook.sheets.size())
        for (const Cell &c : workbook.sheets[sheet].cells)
            if (c.row == row && c.column == column)
                return c;
    return Cell();
}

static void test_ordinary()
{
    Workbook g = open("grammar.xlsx");
    CHECK(count(g, CellKind::Formula) == 34);
    CHECK(find_cell(g, 0, "A1").formula == "-2^2");
    CHECK(find_cell(g, 0, "A1").cached.number == 4);
    CHECK(find_cell(g, 0, "A11").formula == "\"a\"&1+2");
    CHECK(find_cell(g, 0, "A13").cached.type == ValueType::Boolean);
    CHECK(find_cell(g, 0, "A25").cached.text == "#DIV/0!");
    CHECK(g.sheets.size() == 2 && g.sheets[1].name == "L'an 1");

    Workbook r = open("filled_down.xlsx");
    CHECK(count(r, CellKind::Formula) == 2);
    CHECK(count(r, CellKind::SharedFormula) == 570);
    CHECK(find_cell(r, 0, "J20").shared_group == 1);

    Workbook s = open("solar_plant.xlsx");
    CHECK(count(s, CellKind::Formula) == 253);
    CHECK(s.names.size() == 12);
    CHECK(find_cell(s, 1, "J26").cached.type == ValueType::Text);
    CHECK(find_cell(s, 1, "J26").cached.text.empty());

    Workbook x = open("unsupported.xlsx");
    CHECK(count(x, CellKind::Formula) == 6);
    CHECK(find_cell(x, 0, "C5").cached.type == ValueType::Empty);
}

static void test_unusual()
{
    Workbook t = open("unusual.xlsx");
    CHECK(t.sheets.size() == 3);
    if (t.sheets.size() != 3)
        return;
    CHECK(t.sheets[0].name == "Première" && t.sheets[2].name == "Dernière");
    CHECK(t.sheets[1].cells.empty());

    CHECK(find_cell(t, 0, "A1").cached.text == "été & <hiver>");
    CHECK(find_cell(t, 0, "B1").cached.text == "gras puis maigre");
    CHECK(find_cell(t, 0, "C1").cached.text == "   ");
    CHECK(find_cell(t, 0, "A2").cached.number == 7);
    CHECK(find_cell(t, 0, "B2").cached.number == 1.5e-7);
    CHECK(find_cell(t, 0, "A5").cached.number == 9);

    CHECK(find_cell(t, 2, "A1").kind == CellKind::Refused);
    CHECK(find_cell(t, 2, "A2").kind == CellKind::Refused);
    CHECK(find_cell(t, 2, "A3").kind == CellKind::Constant);
    CHECK(find_cell(t, 2, "C1").kind == CellKind::Refused);
    CHECK(find_cell(t, 2, "C2").kind == CellKind::Refused);
    CHECK(t.refusals.size() == 2);

    CHECK(t.names.size() == 2 && t.names[0].sheet == -1 && t.names[1].sheet == 2);
}

static void test_unreadable()
{
    Workbook c;
    std::string problem;
    CHECK(!read_xlsx(folder + "/nowhere.xlsx", c, problem) && !problem.empty());
    problem.clear();
    CHECK(!read_xlsx(folder + "/grammar.csv", c, problem) && !problem.empty());

    problem.clear();
    CHECK(!read_xlsx(folder + "/array_without_range.xlsx", c, problem));
    CHECK(problem.find("Dernière!A1") != std::string::npos);
    problem.clear();
    CHECK(!read_xlsx(folder + "/table_with_bad_range.xlsx", c, problem));
    CHECK(problem.find("Dernière!C1") != std::string::npos);
}

int main(int argc, char **argv)
{
    folder = argc > 1 ? argv[1] : "tests/workbooks";
    test_ordinary();
    test_unusual();
    test_unreadable();
    return report();
}
