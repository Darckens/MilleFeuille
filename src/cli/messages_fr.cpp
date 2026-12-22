#include "cli/messages_fr.h"

#include <cstdio>

#include "model/cell_ref.h"

std::string usage()
{
    return "usage : mf read classeur.xlsx [--all]\n"
           "        mf slice classeur.xlsx --in cellule_ou_nom --out cellule_ou_nom\n"
           "        mf build classeur.xlsx --in cellule_ou_nom --out cellule_ou_nom -o programme";
}

static std::string place(const Diagnostic &d)
{
    return d.sheet + "!" + write_cell_ref(d.row, d.column);
}

// an input or an output that cannot be chosen; "entrée" and "sortie" are both feminine
static std::string rejected(const char *word, const std::string &what, const char *reason)
{
    return std::string(word) + " refusée : " + what + " : " + reason;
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
    case DiagnosticCode::PrecisionAsDisplayed:
        return "classeur calculé avec la précision affichée : mf donnerait d'autres résultats";
    case DiagnosticCode::SettingInvalid: return "réglage incompris : " + d.detail;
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
    case DiagnosticCode::SheetNotWorksheet:
        return "refus en " + place(d) + " : pas une feuille de calcul : " + d.detail;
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
    // without their first word, see describe_place
    case DiagnosticCode::PlaceUnknown: return "inconnue : " + d.detail;
    case DiagnosticCode::PlaceNotOne:
        return "refusée : " + d.detail + " : une seule cellule attendue, avec sa feuille";
    case DiagnosticCode::PlaceNotWorksheet:
        return "refusée : " + d.detail + " : pas dans une feuille de calcul";
    case DiagnosticCode::InputInArray:
        return rejected("entrée", place(d), "partie d'une matrice ou d'une table de données");
    case DiagnosticCode::InputTwice: return rejected("entrée", place(d), "donnée deux fois");
    case DiagnosticCode::OutputInArray:
        return rejected("sortie", place(d), "partie d'une matrice ou d'une table de données");
    case DiagnosticCode::OutputTwice: return rejected("sortie", place(d), "donnée deux fois");
    case DiagnosticCode::OutputNoFormula: return rejected("sortie", place(d), "pas de formule");
    case DiagnosticCode::OutputIsInput: return rejected("sortie", place(d), "aussi une entrée");
    case DiagnosticCode::OutputBlocked:
        return "refus : la sortie " + place(d) + " dépend d'une cellule refusée";
    case DiagnosticCode::NotGenerated:
        return "refus en " + place(d) + " : mf ne sait pas encore calculer cette cellule" +
               (d.detail.empty() ? "" : " : " + d.detail);
    }
    return "";
}

static std::string describe(const Value &value)
{
    char number[32];

    switch (value.type) {
    case ValueType::Empty: return "(vide)";
    case ValueType::Number: snprintf(number, sizeof number, "%.15g", value.number); return number;
    case ValueType::Boolean: return boolean_text(value.number != 0);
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

std::string describe_place(bool input, const Diagnostic &d)
{
    return (input ? "entrée " : "sortie ") + describe(d);
}

std::string place_name(const std::string &name, const std::string &sheet, int row, int column)
{
    std::string cell = sheet + "!" + write_cell_ref(row, column);
    return name.empty() ? cell : name + " : " + cell;
}

std::string input_line(const std::string &place, bool named, bool replaces, bool empty)
{
    std::string line = "entrée " + place;
    const char *link = named ? ", " : " : ";
    if (replaces)
        line += std::string(link) + "remplace une formule";
    if (empty)
        line += std::string(link) + "cellule vide";
    return line;
}

std::string output_line(const std::string &place)
{
    return "sortie " + place;
}

std::string idle_warning(const std::string &input)
{
    return "attention : " + input + " ne change aucune sortie";
}

static std::string formula_count(size_t count)
{
    return std::to_string(count) + (count > 1 ? " formules" : " formule");
}

std::string slice_summary(size_t live, size_t once, size_t useless)
{
    return formula_count(live) + " à recalculer à chaque scénario\n" + formula_count(once) +
           " à calculer une seule fois\n" + formula_count(useless) +
           (useless > 1 ? " inutiles" : " inutile");
}

std::string output_is_workbook(const std::string &path)
{
    return "refus : " + path + " est le classeur";
}

std::string output_protected(const std::string &path)
{
    return "refus : " + path + " existe déjà et ne vient pas de mf build";
}

std::string write_failed(const std::string &path)
{
    return "écriture impossible : " + path;
}

std::string compiler_missing(const std::string &compiler)
{
    return "compilateur introuvable : " + compiler +
           " (la variable CXX peut en nommer un autre, sans option)";
}

std::string compiler_failed(const std::string &compiler, const std::string &source)
{
    return "échec de la compilation par " + compiler + ", le code reste dans " + source;
}

std::string compiler_lost(const std::string &compiler, const std::string &source)
{
    return "impossible de savoir si " + compiler + " a réussi, le code reste dans " + source;
}

std::string program_written(const std::string &program, const std::string &source)
{
    return "programme écrit : " + program + ", son code est dans " + source;
}

std::string arguments_expected(const std::vector<std::string> &places)
{
    std::string text = "arguments attendus : aucun, ou un nombre pour chaque entrée, dans l'ordre";
    for (const std::string &place : places)
        text += "\n  " + place;
    return text;
}

std::string not_a_number()
{
    return " : nombre attendu, écrit comme 0.07 ou -1500";
}

std::string unknown_result()
{
    return " : résultat d'Excel inconnu de mf"
           " (puissance non entière d'un nombre négatif, ou nombre trop proche de zéro)";
}

std::string boolean_text(bool value)
{
    return value ? "VRAI" : "FAUX";
}
