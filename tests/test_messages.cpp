#include "check.h"
#include "cli/messages_fr.h"

int main()
{
    Diagnostic refused = {DiagnosticCode::ArrayFormula, "Ventes", 3, 28, ""};
    CHECK(describe(refused) == "refus en Ventes!AB3 : formule matricielle");

    Diagnostic missing = {DiagnosticCode::PartMissing, "", 0, 0, "xl/workbook.xml"};
    CHECK(describe(missing) == "pièce absente ou abîmée : xl/workbook.xml");

    Diagnostic unread = {DiagnosticCode::CharacterUnexpected, "Stock", 3, 3, "", 5};
    CHECK(describe(unread) == "refus en Stock!C3 : caractère incompris en position 5");
    unread.code = DiagnosticCode::SheetNameUnclosed;
    CHECK(describe(unread) ==
          "refus en Stock!C3 : nom de feuille sans apostrophe fermante, ouvert en position 5");
    unread.position = 3;
    unread.code = DiagnosticCode::OperandMissing;
    CHECK(describe(unread) == "refus en Stock!C3 : il manque une valeur en position 3");
    unread.code = DiagnosticCode::TokenUnexpected;
    CHECK(describe(unread) == "refus en Stock!C3 : élément inattendu en position 3");
    unread.code = DiagnosticCode::ParenthesisUnclosed;
    CHECK(describe(unread) ==
          "refus en Stock!C3 : parenthèse jamais fermée, ouverte en position 3");
    unread.code = DiagnosticCode::FormulaTooDeep;
    CHECK(describe(unread) == "refus en Stock!C3 : formule trop imbriquée en position 3");
    unread.code = DiagnosticCode::FormulaTooLong;
    CHECK(describe(unread) == "refus en Stock!C3 : formule de plus de 8192 caractères");
    unread.code = DiagnosticCode::ReferenceOutside;
    CHECK(describe(unread) == "refus en Stock!C3 : référence hors de la feuille");

    Cell c = {2, 1, CellKind::SharedFormula, {ValueType::Boolean, 1, ""}, "", 4};
    CHECK(describe(c) == "  A2      VRAI   suit le groupe 4");
    c = {2, 1, CellKind::Formula, {ValueType::Number, 0.1, ""}, "B1*2", -1};
    CHECK(describe(c) == "  A2      0.1   =B1*2");

    return report();
}
