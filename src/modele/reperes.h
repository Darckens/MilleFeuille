#pragma once

#include <string>

struct Plage {
    int haut = 0, gauche = 0, bas = 0, droite = 0;
};

// lit "BC12" et renvoie la suite du texte, ou nullptr si ce n'est pas une cellule
const char *lit_repere(const char *texte, int &ligne, int &colonne);

// accepte "A1" comme "A1:C3"
bool lit_plage(const char *texte, Plage &plage);

std::string ecrit_repere(int ligne, int colonne);
