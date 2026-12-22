#include "reader/xlsx_reader.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

#include <miniz.h>
#include <pugixml.hpp>

#include "model/cell_ref.h"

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
                      std::string &problem)
{
    size_t size = 0;
    void *bytes = mz_zip_reader_extract_file_to_heap(&archive.zip, part.c_str(), &size, 0);
    if (!bytes) {
        problem = "pièce absente ou abîmée : " + part;
        return false;
    }

    // without this option, a cell that holds only spaces would read as empty
    unsigned int options = pugi::parse_default | pugi::parse_ws_pcdata_single;
    pugi::xml_parse_result outcome = xml.load_buffer(bytes, size, options);
    mz_free(bytes);
    if (!outcome) {
        problem = "XML illisible dans " + part + " : " + outcome.description();
        return false;
    }
    return true;
}

// the links of xl/workbook.xml are kept in xl/_rels/workbook.xml.rels
static bool read_links(Archive &archive, const std::string &part,
                       std::map<std::string, Link> &links, std::string &problem)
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

// formatted text is split into <r> runs
static std::string join_runs(pugi::xml_node n)
{
    std::string text = n.child("t").text().get();
    for (pugi::xml_node run : n.children("r"))
        text += run.child("t").text().get();
    return text;
}

static bool read_number(const char *text, double &x)
{
    char *end;
    x = strtod(text, &end);
    // strtod also accepts "nan" and "inf"
    return end != text && *end == '\0' && std::isfinite(x);
}

static bool read_value(pugi::xml_node c, const std::vector<std::string> &strings, Value &value)
{
    std::string type = c.attribute("t").as_string("n");

    if (type == "inlineStr") {
        value.type = ValueType::Text;
        value.text = join_runs(c.child("is"));
        return true;
    }

    pugi::xml_node v = c.child("v");
    if (!v)
        return true;
    const char *raw = v.text().get();

    if (type == "str" || type == "e") {
        value.type = type == "e" ? ValueType::Error : ValueType::Text;
        value.text = raw;
        return true;
    }
    if (type == "s") {
        double index;
        if (!read_number(raw, index) || index < 0 || index >= strings.size())
            return false;
        value.type = ValueType::Text;
        value.text = strings[size_t(index)];
        return true;
    }
    if (type == "n" || type == "b") {
        // a formula that was never calculated
        if (*raw == '\0')
            return true;
        value.type = type == "b" ? ValueType::Boolean : ValueType::Number;
        return read_number(raw, value.number);
    }
    return false;
}

static bool read_sheet(Archive &archive, const std::string &part,
                       const std::vector<std::string> &strings, int index, Workbook &workbook,
                       std::string &problem)
{
    pugi::xml_document xml;
    if (!load_part(archive, part, xml, problem))
        return false;

    pugi::xml_node rows = xml.child("worksheet").child("sheetData");
    if (!rows) {
        problem = "pas de cellules reconnaissables dans " + part;
        return false;
    }

    Sheet &sheet = workbook.sheets[index];
    std::vector<Range> spills;
    int row = 0;

    for (pugi::xml_node row_node : rows.children("row")) {
        // positions are optional: without one, a cell follows the previous one
        row = row_node.attribute("r").as_int(row + 1);
        int column = 0;

        for (pugi::xml_node c : row_node.children("c")) {
            Cell cell;
            cell.row = row;
            cell.column = column + 1;
            if (pugi::xml_attribute r = c.attribute("r")) {
                const char *rest = read_cell_ref(r.value(), cell.row, cell.column);
                if (!rest || *rest != '\0') {
                    problem = "position incomprise dans " + part + " : " + r.value();
                    return false;
                }
            }
            column = cell.column;

            if (!read_value(c, strings, cell.cached)) {
                problem = "valeur incomprise dans " + sheet.name + "!" +
                          write_cell_ref(cell.row, cell.column);
                return false;
            }

            if (pugi::xml_node f = c.child("f")) {
                std::string type = f.attribute("t").as_string("normal");
                cell.formula = f.text().get();
                cell.kind = CellKind::Formula;

                if (type == "shared") {
                    cell.shared_group = f.attribute("si").as_int(-1);
                    if (cell.formula.empty())
                        cell.kind = CellKind::SharedFormula;
                } else if (type != "normal") {
                    cell.kind = CellKind::Refused;
                    workbook.refusals.push_back({index, cell.row, cell.column,
                                                 type == "array" ? "formule matricielle"
                                                 : type == "dataTable"
                                                     ? "table de données"
                                                     : "type de formule inconnu"});
                    // without its range, nothing tells which neighbours are results
                    Range range;
                    if (!read_range(f.attribute("ref").value(), range)) {
                        problem = "étendue de formule absente ou incomprise dans " + sheet.name +
                                  "!" + write_cell_ref(cell.row, cell.column);
                        return false;
                    }
                    spills.push_back(range);
                }
            }

            if (cell.kind != CellKind::Constant || cell.cached.type != ValueType::Empty)
                sheet.cells.push_back(cell);
        }
    }

    // only the first cell of an array holds the formula: without this pass,
    // its neighbours would look like constants
    for (const Range &s : spills)
        for (Cell &cell : sheet.cells)
            if (cell.row >= s.top && cell.row <= s.bottom && cell.column >= s.left &&
                cell.column <= s.right)
                cell.kind = CellKind::Refused;

    return true;
}

bool read_xlsx(const std::string &path, Workbook &workbook, std::string &problem)
{
    workbook = Workbook();

    Archive archive;
    if (!mz_zip_reader_init_file(&archive.zip, path.c_str(), 0)) {
        problem = "fichier introuvable, ou qui n'est pas un .xlsx";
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
    for (pugi::xml_node n : book.child("sheets").children("sheet"))
        workbook.sheets.push_back({n.attribute("name").value(), {}});
    if (workbook.sheets.empty()) {
        problem = "aucune feuille trouvée dans " + main_part;
        return false;
    }

    int index = 0;
    for (pugi::xml_node n : book.child("sheets").children("sheet")) {
        auto found = links.find(n.attribute("r:id").value());
        if (found == links.end()) {
            problem = "feuille sans fichier : " + workbook.sheets[index].name;
            return false;
        }
        // a chart sheet stays empty but keeps its index
        const Link &link = found->second;
        if (ends_with(link.type, "/worksheet") &&
            !read_sheet(archive, link.target, strings, index, workbook, problem))
            return false;
        index++;
    }

    for (pugi::xml_node n : book.child("definedNames").children("definedName"))
        workbook.names.push_back(
            {n.attribute("name").value(), n.text().get(), n.attribute("localSheetId").as_int(-1)});
    return true;
}
