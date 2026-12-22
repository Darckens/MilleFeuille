#include <cstring>

#include "modele/reperes.h"
#include "verifie.h"

int main()
{
    int l = 0, c = 0;
    const char *suite = lit_repere("XFD1048576", l, c);
    VERIFIE(suite && *suite == '\0' && l == 1048576 && c == 16384);
    suite = lit_repere("AB12:C3", l, c);
    VERIFIE(suite && strcmp(suite, ":C3") == 0 && l == 12 && c == 28);
    for (const char *faux : {"XFE1", "A1048577", "A0", "A01", "A", "12", "", "a1"})
        VERIFIE(!lit_repere(faux, l, c));

    for (int n = 1; n <= 16384; n++)
        VERIFIE(lit_repere(ecrit_repere(7, n).c_str(), l, c) && c == n && l == 7);

    Plage p;
    VERIFIE(lit_plage("C3:A1", p) && p.haut == 1 && p.gauche == 1 && p.bas == 3 && p.droite == 3);
    VERIFIE(lit_plage("B2", p) && p.haut == 2 && p.bas == 2);
    VERIFIE(!lit_plage("A1:", p) && !lit_plage("A1;B2", p) && !lit_plage("A1:B2:C3", p));

    return bilan();
}
