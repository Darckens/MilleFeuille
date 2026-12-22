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

static std::string refusal_at(const Diagnostic &d, const char *reason)
{
    return "refus en " + place(d) + " : " + reason + " position " + std::to_string(d.position);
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
    case DiagnosticCode::NameScopeInvalid: return "portée incomprise pour le nom " + d.detail;
    case DiagnosticCode::CellTwice: return "refus en " + place(d) + " : cellule présente deux fois";
    case DiagnosticCode::ArrayFormula: return "refus en " + place(d) + " : formule matricielle";
    case DiagnosticCode::DataTable: return "refus en " + place(d) + " : table de données";
    case DiagnosticCode::UnknownFormulaType:
        return "refus en " + place(d) + " : type de formule inconnu";
    case DiagnosticCode::CharacterUnexpected: return refusal_at(d, "caractère incompris en");
    case DiagnosticCode::NumberInvalid: return refusal_at(d, "nombre incompris en");
    case DiagnosticCode::TextUnclosed:
        return refusal_at(d, "texte sans guillemet fermant, ouvert en");
    case DiagnosticCode::SheetNameUnclosed:
        return refusal_at(d, "nom de feuille sans apostrophe fermante, ouvert en");
    case DiagnosticCode::SheetNameInvalid: return refusal_at(d, "nom de feuille non géré en");
    case DiagnosticCode::OperandMissing: return refusal_at(d, "il manque une valeur en");
    case DiagnosticCode::TokenUnexpected: return refusal_at(d, "élément inattendu en");
    case DiagnosticCode::ParenthesisUnclosed:
        return refusal_at(d, "parenthèse jamais fermée, ouverte en");
    case DiagnosticCode::FormulaTooLong:
        return "refus en " + place(d) + " : formule de plus de 8192 caractères";
    case DiagnosticCode::FormulaTooDeep: return refusal_at(d, "formule trop imbriquée en");
    case DiagnosticCode::ReferenceOutside:
        return "refus en " + place(d) + " : référence hors de la feuille";
    case DiagnosticCode::SharedGroupInvalid:
        return "refus en " + place(d) + " : groupe de formules partagées introuvable ou ambigu";
    case DiagnosticCode::FunctionUnsupported:
        return "refus en " + place(d) + " : fonction non gérée : " + d.detail;
    case DiagnosticCode::SheetUnknown:
        return "refus en " + place(d) + " : feuille inconnue : " + d.detail;
    case DiagnosticCode::NameUnknown:
        return "refus en " + place(d) + " : nom inconnu : " + d.detail;
    case DiagnosticCode::NameUnsupported:
        return "refus en " + place(d) + " : nom non géré : " + d.detail;
    case DiagnosticCode::SumRangeShape:
        return "refus en " + place(d) + " : SUMIF sans deux plages simples de même forme";
    case DiagnosticCode::CircularReference:
        return "refus en " + place(d) + " : calcul circulaire : " + d.detail;
    case DiagnosticCode::MoreCycles:
        return "refus : " + d.detail +
               (d.detail == "1" ? " autre calcul circulaire" : " autres calculs circulaires");
    case DiagnosticCode::TooManyReads:
        return "refus en " + place(d) + " : trop de plages lues par les formules du classeur";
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

std::string summary(const Sheet &sheet, size_t different_formulas)
{
    size_t formulas = 0;
    for (const Cell &c : sheet.cells)
        formulas += c.kind != CellKind::Constant;
    std::string line = sheet.name + " : " + std::to_string(sheet.cells.size()) +
                       " cellules, dont " + std::to_string(formulas) + " calculées";
    if (formulas != 0)
        line += ", " + std::to_string(different_formulas) +
                (different_formulas > 1 ? " formules différentes" : " formule différente");
    return line;
}

std::string summary(const std::vector<DefinedName> &names)
{
    return std::to_string(names.size()) + " noms définis";
}

std::string order_summary(size_t ready, size_t blocked)
{
    std::string line = std::to_string(ready) +
                       (ready > 1 ? " formules prêtes à calculer" : " formule prête à calculer");
    if (blocked != 0)
        line += ", " + std::to_string(blocked) +
                (blocked > 1 ? " bloquées par un refus" : " bloquée par un refus");
    return line;
}
