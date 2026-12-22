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

    Cell c = {2, 1, CellKind::SharedFormula, {ValueType::Boolean, 1, ""}, "", 4};
    CHECK(describe(c) == "  A2      VRAI   suit le groupe 4");
    c = {2, 1, CellKind::Formula, {ValueType::Number, 0.1, ""}, "B1*2", -1};
    CHECK(describe(c) == "  A2      0.1   =B1*2");

    return report();
}
