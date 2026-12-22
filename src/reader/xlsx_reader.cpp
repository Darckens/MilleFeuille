#include "reader/xlsx_reader.h"

#include <algorithm>
#include <cstring>
#include <map>
#include <utility>

#include <miniz.h>
#include <pugixml.hpp>

#include "model/cell_ref.h"
#include "reader/cell_value.h"

struct Archive {
    mz_zip_archive zip = {};

    ~Archive() { mz_zip_reader_end(&zip); }
};

struct Link {
    std::string target;
    std::string type;
};

static bool ends_with(const std::string &text, const char *ending)
{
    size_t n = strlen(ending);
    return text.size() >= n && text.compare(text.size() - n, n, ending) == 0;
}

static bool load_part(Archive &archive, const std::string &part, pugi::xml_document &xml,
                      Diagnostic &problem)
{
    size_t size = 0;
    void *bytes = mz_zip_reader_extract_file_to_heap(&archive.zip, part.c_str(), &size, 0);
    if (!bytes) {
        problem = {DiagnosticCode::PartMissing, "", 0, 0, part};
        return false;
    }

    // without this option, a cell that holds only spaces would read as empty
    unsigned int options = pugi::parse_default | pugi::parse_ws_pcdata_single;
    pugi::xml_parse_result outcome = xml.load_buffer(bytes, size, options);
    mz_free(bytes);
    if (!outcome) {
        problem = {DiagnosticCode::PartInvalidXml, "", 0, 0, part + " : " + outcome.description()};
        return false;
    }
    return true;
}

// the links of xl/workbook.xml are kept in xl/_rels/workbook.xml.rels
static bool read_links(Archive &archive, const std::string &part,
                       std::map<std::string, Link> &links, Diagnostic &problem)
{
    size_t slash = part.rfind('/');
    std::string folder = slash == std::string::npos ? "" : part.substr(0, slash + 1);
    std::string file = part.substr(folder.size());

    pugi::xml_document xml;
    if (!load_part(archive, folder + "_rels/" + file + ".rels", xml, problem))
        return false;

    for (pugi::xml_node n : xml.child("Relationships").children("Relationship")) {
        std::string target = n.attribute("Target").value();
        if (!target.empty() && target[0] == '/')
            target.erase(0, 1);
        else
            target = folder + target;
        links[n.attribute("Id").value()] = {target, n.attribute("Type").value()};
    }
    return true;
}

// sorts the places, each one a row then a column
static bool all_different(std::vector<std::pair<int, int>> &places, const Sheet &sheet,
                          Diagnostic &problem)
{
    std::sort(places.begin(), places.end());
    auto twice = std::adjacent_find(places.begin(), places.end());
    if (twice == places.end())
        return true;
    problem = {DiagnosticCode::CellTwice, sheet.name, twice->first, twice->second, ""};
    return false;
}

static bool refuse_position(Diagnostic &problem, const Sheet &sheet, const std::string &at_fault)
{
    problem = {DiagnosticCode::PositionInvalid, sheet.name, 0, 0, at_fault};
    return false;
}

static bool read_sheet(Archive &archive, const std::string &part,
                       const std::vector<std::string> &strings, int index, Workbook &workbook,
                       Diagnostic &problem)
{
    pugi::xml_document xml;
    if (!load_part(archive, part, xml, problem))
        return false;

    pugi::xml_node rows = xml.child("worksheet").child("sheetData");
    if (!rows) {
        problem = {DiagnosticCode::SheetWithoutCells, "", 0, 0, part};
        return false;
    }

    Sheet &sheet = workbook.sheets[index];
    // of every cell, even empty: nothing says which of two cells at the same place is right
    std::vector<std::pair<int, int>> places;
    int row = 0;

    for (pugi::xml_node row_node : rows.children("row")) {
        // positions are optional: without one, a cell follows the previous one
        std::string following = std::to_string(row + 1);
        const char *number = row_node.attribute("r").as_string(following.c_str());
        if (!read_whole(number, row) || row < 1 || row > last_row)
            return refuse_position(problem, sheet, number);
        int column = 0;

        for (pugi::xml_node c : row_node.children("c")) {
            Cell cell;
            cell.row = row;
            cell.column = column + 1;
            if (pugi::xml_attribute r = c.attribute("r")) {
                const char *rest = read_cell_ref(r.value(), cell.row, cell.column);
                if (!rest || *rest != '\0')
                    return refuse_position(problem, sheet, r.value());
            } else if (cell.column > last_column)
                return refuse_position(problem, sheet, std::to_string(cell.column));
            column = cell.column;
            places.push_back({cell.row, cell.column});

            if (!read_value(c, strings, cell.cached)) {
                problem = {DiagnosticCode::ValueInvalid, sheet.name, cell.row, cell.column, ""};
                return false;
            }

            if (pugi::xml_node f = c.child("f")) {
                std::string type = f.attribute("t").as_string("normal");
                cell.formula = f.text().get();
                cell.kind = CellKind::Formula;

                if (type == "shared") {
                    // without an exact number, the cell joins no group
                    if (!read_whole(f.attribute("si").value(), cell.shared_group))
                        cell.shared_group = -1;
                    if (cell.formula.empty())
                        cell.kind = CellKind::SharedFormula;
                } else if (type != "normal") {
                    cell.kind = CellKind::Refused;
                    DiagnosticCode code = type == "array" ? DiagnosticCode::ArrayFormula
                                          : type == "dataTable"
                                              ? DiagnosticCode::DataTable
                                              : DiagnosticCode::UnknownFormulaType;
                    workbook.diagnostics.push_back({code, sheet.name, cell.row, cell.column, ""});
                    // without its range, nothing tells which neighbours are results
                    Range range;
                    if (!read_range(f.attribute("ref").value(), range)) {
                        problem = {DiagnosticCode::RangeInvalid, sheet.name, cell.row, cell.column,
                                   ""};
                        return false;
                    }
                    // this cell is already refused: only a range that covers others is kept
                    if (range.top != cell.row || range.bottom != cell.row ||
                        range.left != cell.column || range.right != cell.column)
                        sheet.spills.push_back({cell.row, cell.column, range});
                }
            }

            if (cell.kind != CellKind::Constant || cell.cached.type != ValueType::Empty)
                sheet.cells.push_back(cell);
        }
    }

    // only the first cell of an array holds the formula: without this pass,
    // its neighbours would look like constants
    for (const Spill &spill : sheet.spills)
        for (Cell &cell : sheet.cells)
            if (overlap(spill.range, {cell.row, cell.column, cell.row, cell.column}))
                cell.kind = CellKind::Refused;

    return all_different(places, sheet, problem);
}

// excel can calculate with the values rounded as they are displayed: mf cannot
static bool check_precision(pugi::xml_node book, Diagnostic &problem)
{
    for (pugi::xml_node n : book.children("calcPr")) {
        std::string full = n.attribute("fullPrecision").as_string("1");
        if (full == "1" || full == "true")
            continue;
        if (full == "0" || full == "false")
            problem = {DiagnosticCode::PrecisionAsDisplayed, "", 0, 0, ""};
        else
            problem = {DiagnosticCode::SettingInvalid, "", 0, 0, "fullPrecision=\"" + full + "\""};
        return false;
    }
    return true;
}

bool read_xlsx(const std::string &path, Workbook &workbook, Diagnostic &problem)
{
    workbook = Workbook();

    Archive archive;
    if (!mz_zip_reader_init_file(&archive.zip, path.c_str(), 0)) {
        problem = {DiagnosticCode::FileUnreadable, "", 0, 0, path};
        return false;
    }

    std::map<std::string, Link> root, links;
    std::string main_part;
    if (!read_links(archive, "", root, problem))
        return false;
    for (const auto &[id, link] : root)
        if (ends_with(link.type, "/officeDocument"))
            main_part = link.target;

    pugi::xml_document xml;
    if (!load_part(archive, main_part, xml, problem) ||
        !read_links(archive, main_part, links, problem))
        return false;

    std::vector<std::string> strings;
    for (const auto &[id, link] : links) {
        if (!ends_with(link.type, "/sharedStrings"))
            continue;
        pugi::xml_document table;
        if (!load_part(archive, link.target, table, problem))
            return false;
        for (pugi::xml_node si : table.child("sst").children("si"))
            strings.push_back(join_runs(si));
    }

    pugi::xml_node book = xml.child("workbook");
    if (!check_precision(book, problem))
        return false;
    for (pugi::xml_node n : book.child("sheets").children("sheet"))
        workbook.sheets.push_back({n.attribute("name").value(), {}});
    if (workbook.sheets.empty()) {
        problem = {DiagnosticCode::NoSheet, "", 0, 0, main_part};
        return false;
    }

    int index = 0;
    for (pugi::xml_node n : book.child("sheets").children("sheet")) {
        auto found = links.find(n.attribute("r:id").value());
        if (found == links.end()) {
            problem = {DiagnosticCode::SheetWithoutFile, workbook.sheets[index].name, 0, 0, ""};
            return false;
        }
        // a chart sheet stays empty but keeps its index
        const Link &link = found->second;
        workbook.sheets[index].is_worksheet = ends_with(link.type, "/worksheet");
        if (workbook.sheets[index].is_worksheet &&
            !read_sheet(archive, link.target, strings, index, workbook, problem))
            return false;
        index++;
    }

    for (pugi::xml_node n : book.child("definedNames").children("definedName")) {
        DefinedName name = {n.attribute("name").value(), n.text().get(), -1};
        pugi::xml_attribute scope = n.attribute("localSheetId");
        if (scope && (!read_whole(scope.value(), name.sheet) ||
                      size_t(name.sheet) >= workbook.sheets.size())) {
            problem = {DiagnosticCode::NameScopeInvalid, "", 0, 0, name.name};
            return false;
        }
        workbook.names.push_back(name);
    }
    return true;
}
