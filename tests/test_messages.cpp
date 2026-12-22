#include "check.h"
#include "cli/messages_fr.h"

int main()
{
    Diagnostic refused = {DiagnosticCode::ArrayFormula, "Ventes", 3, 28, ""};
    CHECK(describe(refused) == "refus en Ventes!AB3 : formule matricielle");

    Diagnostic missing = {DiagnosticCode::PartMissing, "", 0, 0, "xl/workbook.xml"};
    CHECK(describe(missing) == "pièce absente ou abîmée : xl/workbook.xml");

    Diagnostic scope = {DiagnosticCode::NameScopeInvalid, "", 0, 0, "prix"};
    CHECK(describe(scope) == "portée incomprise pour le nom prix");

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

    unread.code = DiagnosticCode::SharedGroupInvalid;
    CHECK(describe(unread) ==
          "refus en Stock!C3 : groupe de formules partagées introuvable ou ambigu");
    unread.code = DiagnosticCode::FunctionUnsupported;
    unread.detail = "OFFSET";
    CHECK(describe(unread) == "refus en Stock!C3 : fonction non gérée : OFFSET");
    unread.code = DiagnosticCode::SheetUnknown;
    unread.detail = "Stok";
    CHECK(describe(unread) == "refus en Stock!C3 : feuille inconnue : Stok");
    unread.code = DiagnosticCode::NameUnknown;
    unread.detail = "prix";
    CHECK(describe(unread) == "refus en Stock!C3 : nom inconnu : prix");
    unread.code = DiagnosticCode::NameUnsupported;
    CHECK(describe(unread) == "refus en Stock!C3 : nom non géré : prix");
    unread.code = DiagnosticCode::SumRangeShape;
    unread.detail = "";
    CHECK(describe(unread) == "refus en Stock!C3 : SUMIF sans deux plages simples de même forme");
    unread.code = DiagnosticCode::CellTwice;
    CHECK(describe(unread) == "refus en Stock!C3 : cellule présente deux fois");
    unread.code = DiagnosticCode::CircularReference;
    unread.detail = "Stock!C3, Stock!C4";
    CHECK(describe(unread) == "refus en Stock!C3 : calcul circulaire : Stock!C3, Stock!C4");
    unread.code = DiagnosticCode::TooManyReads;
    CHECK(describe(unread) ==
          "refus en Stock!C3 : trop de plages lues par les formules du classeur");
    Diagnostic more = {DiagnosticCode::MoreCycles, "", 0, 0, "999900"};
    CHECK(describe(more) == "refus : 999900 autres calculs circulaires");
    more.detail = "1";
    CHECK(describe(more) == "refus : 1 autre calcul circulaire");

    CHECK(order_summary(253, 0) == "253 formules prêtes à calculer");
    CHECK(order_summary(253, 12) == "253 formules prêtes à calculer, 12 bloquées par un refus");
    CHECK(order_summary(2, 2) == "2 formules prêtes à calculer, 2 bloquées par un refus");
    CHECK(order_summary(1, 1) == "1 formule prête à calculer, 1 bloquée par un refus");
    CHECK(order_summary(0, 0) == "0 formule prête à calculer");

    Diagnostic unknown = {DiagnosticCode::PlaceUnknown, "", 0, 0, "prx"};
    CHECK(describe_place(true, unknown) == "entrée inconnue : prx");
    CHECK(describe_place(false, unknown) == "sortie inconnue : prx");
    Diagnostic wide = {DiagnosticCode::PlaceNotOne, "", 0, 0, "B3"};
    CHECK(describe_place(true, wide) ==
          "entrée refusée : B3 : une seule cellule attendue, avec sa feuille");
    Diagnostic chosen = {DiagnosticCode::InputInArray, "Stock", 2, 1, ""};
    CHECK(describe(chosen) ==
          "entrée refusée : Stock!A2 : partie d'une matrice ou d'une table de données");
    chosen.code = DiagnosticCode::OutputInArray;
    CHECK(describe(chosen) ==
          "sortie refusée : Stock!A2 : partie d'une matrice ou d'une table de données");
    chosen.code = DiagnosticCode::InputTwice;
    CHECK(describe(chosen) == "entrée refusée : Stock!A2 : donnée deux fois");
    chosen.code = DiagnosticCode::OutputTwice;
    CHECK(describe(chosen) == "sortie refusée : Stock!A2 : donnée deux fois");
    chosen.code = DiagnosticCode::OutputNoFormula;
    CHECK(describe(chosen) == "sortie refusée : Stock!A2 : pas de formule");
    chosen.code = DiagnosticCode::OutputIsInput;
    CHECK(describe(chosen) == "sortie refusée : Stock!A2 : aussi une entrée");
    chosen.code = DiagnosticCode::OutputBlocked;
    CHECK(describe(chosen) == "refus : la sortie Stock!A2 dépend d'une cellule refusée");

    CHECK(input_line("prix : Hypotheses!B3", true, false, false) == "entrée prix : Hypotheses!B3");
    CHECK(input_line("Hypotheses!B3", false, false, false) == "entrée Hypotheses!B3");
    CHECK(input_line("Stock!A1", false, true, false) == "entrée Stock!A1 : remplace une formule");
    CHECK(input_line("prix : Stock!A1", true, true, false) ==
          "entrée prix : Stock!A1, remplace une formule");
    CHECK(input_line("Stock!C9", false, false, true) == "entrée Stock!C9 : cellule vide");
    CHECK(input_line("prix : Stock!C9", true, false, true) ==
          "entrée prix : Stock!C9, cellule vide");
    CHECK(output_line("Synthese!B1") == "sortie Synthese!B1");
    CHECK(place_name("", "Synthese", 1, 2) == "Synthese!B1");
    CHECK(place_name("van", "Synthese", 1, 2) == "van : Synthese!B1");

    CHECK(compiler_lost("c++", "plant.cpp") ==
          "impossible de savoir si c++ a réussi, le code reste dans plant.cpp");

    Diagnostic displayed = {DiagnosticCode::PrecisionAsDisplayed, "", 0, 0, ""};
    CHECK(describe(displayed) ==
          "classeur calculé avec la précision affichée : mf donnerait d'autres résultats");
    Diagnostic setting = {DiagnosticCode::SettingInvalid, "", 0, 0, "fullPrecision=\"2\""};
    CHECK(describe(setting) == "réglage incompris : fullPrecision=\"2\"");
    Diagnostic chart = {DiagnosticCode::SheetNotWorksheet, "Stock", 3, 3, "Dessin"};
    CHECK(describe(chart) == "refus en Stock!C3 : pas une feuille de calcul : Dessin");
    Diagnostic drawn = {DiagnosticCode::PlaceNotWorksheet, "", 0, 0, "Dessin!A1"};
    CHECK(describe_place(true, drawn) ==
          "entrée refusée : Dessin!A1 : pas dans une feuille de calcul");

    Diagnostic later = {DiagnosticCode::NotGenerated, "Stock", 3, 3, ""};
    CHECK(describe(later) == "refus en Stock!C3 : mf ne sait pas encore calculer cette cellule");
    later.detail = "SUM";
    CHECK(describe(later) ==
          "refus en Stock!C3 : mf ne sait pas encore calculer cette cellule : SUM");
    CHECK(arguments_expected({"Stock!A1", "prix : Stock!B1"}) ==
          "arguments attendus : aucun, ou un nombre pour chaque entrée, dans l'ordre\n"
          "  Stock!A1\n  prix : Stock!B1");
    CHECK(idle_warning("prix") == "attention : prix ne change aucune sortie");
    CHECK(slice_summary(101, 124, 28) == "101 formules à recalculer à chaque scénario\n"
                                         "124 formules à calculer une seule fois\n"
                                         "28 formules inutiles");
    CHECK(slice_summary(0, 1, 1) == "0 formule à recalculer à chaque scénario\n"
                                    "1 formule à calculer une seule fois\n"
                                    "1 formule inutile");
    CHECK(slice_summary(2, 0, 0) == "2 formules à recalculer à chaque scénario\n"
                                    "0 formule à calculer une seule fois\n"
                                    "0 formule inutile");

    Sheet sheet = {"Stock", std::vector<Cell>(3)};
    sheet.cells[1].kind = CellKind::Formula;
    sheet.cells[2].kind = CellKind::Refused;
    CHECK(summary(sheet, 2) == "Stock : 3 cellules, dont 2 calculées, 2 formules différentes");
    CHECK(summary(sheet, 1) == "Stock : 3 cellules, dont 2 calculées, 1 formule différente");
    // every formula refused: french keeps the singular for zero
    CHECK(summary(sheet, 0) == "Stock : 3 cellules, dont 2 calculées, 0 formule différente");
    sheet.cells.resize(1);
    CHECK(summary(sheet, 0) == "Stock : 1 cellules, dont 0 calculées");

    Cell c = {2, 1, CellKind::SharedFormula, {ValueType::Boolean, 1, ""}, "", 4};
    CHECK(describe(c) == "  A2      VRAI   suit le groupe 4");
    c = {2, 1, CellKind::Formula, {ValueType::Number, 0.1, ""}, "B1*2", -1};
    CHECK(describe(c) == "  A2      0.1   =B1*2");

    return report();
}
