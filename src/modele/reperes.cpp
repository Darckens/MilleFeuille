#include "modele/reperes.h"

#include <algorithm>

static const int derniere_ligne = 1048576;
static const int derniere_colonne = 16384;

const char *lit_repere(const char *texte, int &ligne, int &colonne)
{
    int c = 0, l = 0;

    for (; *texte >= 'A' && *texte <= 'Z'; texte++) {
        c = c * 26 + (*texte - 'A' + 1);
        if (c > derniere_colonne)
            return nullptr;
    }
    if (c == 0 || *texte == '0')
        return nullptr;

    for (; *texte >= '0' && *texte <= '9'; texte++) {
        l = l * 10 + (*texte - '0');
        if (l > derniere_ligne)
            return nullptr;
    }
    if (l == 0)
        return nullptr;

    ligne = l;
    colonne = c;
    return texte;
}

bool lit_plage(const char *texte, Plage &plage)
{
    int l1, c1, l2, c2;

    const char *suite = lit_repere(texte, l1, c1);
    if (!suite)
        return false;
    if (*suite == '\0') {
        plage = {l1, c1, l1, c1};
        return true;
    }
    if (*suite != ':')
        return false;
    suite = lit_repere(suite + 1, l2, c2);
    if (!suite || *suite != '\0')
        return false;

    plage = {std::min(l1, l2), std::min(c1, c2), std::max(l1, l2), std::max(c1, c2)};
    return true;
}

std::string ecrit_repere(int ligne, int colonne)
{
    std::string lettres;
    // pas de chiffre zéro dans cette numération : après Z vient AA
    for (; colonne > 0; colonne = (colonne - 1) / 26)
        lettres.insert(lettres.begin(), char('A' + (colonne - 1) % 26));
    return lettres + std::to_string(ligne);
}
