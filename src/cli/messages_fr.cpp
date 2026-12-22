#include "cli/messages_fr.h"

#include <cstdio>

#include "model/cell_ref.h"

std::string usage()
{
    return "usage : mf read classeur.xlsx [--all]";
}

static std::string place(const Diagnostic &d)
{
    return d.sheet + "!" + write_cell_ref(d.row, d.column);
}

std::string describe(const Diagnostic &d)
{
    switch (d.code) {
    case DiagnosticCode::FileUnreadable: return "fichier introuvable, ou qui n'est pas un .xlsx";
    case DiagnosticCode::PartMissing: return "pièce absente ou abîmée : " + d.detail;
    case DiagnosticCode::PartInvalidXml: return "XML illisible dans " + d.detail;
    case DiagnosticCode::NoSheet: return "aucune feuille trouvée dans " + d.detail;
    case DiagnosticCode::SheetWithoutFile: return "feuille sans fichier : " + d.sheet;
    case DiagnosticCode::SheetWithoutCells:
        return "pas de cellules reconnaissables dans " + d.detail;
    case DiagnosticCode::PositionInvalid:
        return "position incomprise dans la feuille " + d.sheet + " : " + d.detail;
    case DiagnosticCode::ValueInvalid: return "valeur incomprise dans " + place(d);
    case DiagnosticCode::RangeInvalid:
        return "étendue de formule absente ou incomprise dans " + place(d);
    case DiagnosticCode::ArrayFormula: return "refus en " + place(d) + " : formule matricielle";
    case DiagnosticCode::DataTable: return "refus en " + place(d) + " : table de données";
    case DiagnosticCode::UnknownFormulaType:
        return "refus en " + place(d) + " : type de formule inconnu";
    }
    return "";
}

static std::string describe(const Value &value)
{
    char number[32];

    switch (value.type) {
    case ValueType::Empty: return "(vide)";
    case ValueType::Number: snprintf(number, sizeof number, "%.15g", value.number); return number;
    case ValueType::Boolean: return value.number != 0 ? "VRAI" : "FAUX";
    case ValueType::Text: return "\"" + value.text + "\"";
    case ValueType::Error: return value.text;
    }
    return "";
}

std::string describe(const Cell &c)
{
    std::string ref = write_cell_ref(c.row, c.column);
    if (ref.size() < 8)
        ref.resize(8, ' ');
    std::string line = "  " + ref + describe(c.cached);

    if (c.kind == CellKind::SharedFormula)
        line += "   suit le groupe " + std::to_string(c.shared_group);
    else if (c.kind == CellKind::Refused)
        line += "   refusée";
    else if (c.kind == CellKind::Formula)
        line += "   =" + c.formula;
    return line;
}

std::string summary(const Sheet &sheet)
{
    size_t formulas = 0;
    for (const Cell &c : sheet.cells)
        formulas += c.kind != CellKind::Constant;
    return sheet.name + " : " + std::to_string(sheet.cells.size()) + " cellules, dont " +
           std::to_string(formulas) + " calculées";
}

std::string summary(const std::vector<DefinedName> &names)
{
    return std::to_string(names.size()) + " noms définis";
}
