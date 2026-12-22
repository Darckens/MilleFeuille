#include <cstdio>
#include <cstring>

#include "lecture/xlsx.h"
#include "modele/reperes.h"

static void montre(const Case &c)
{
    printf("  %-8s", ecrit_repere(c.ligne, c.colonne).c_str());

    switch (c.memoire.genre) {
    case Genre::Vide: printf("(vide)"); break;
    case Genre::Nombre: printf("%.15g", c.memoire.nombre); break;
    case Genre::Booleen: printf("%s", c.memoire.nombre != 0 ? "VRAI" : "FAUX"); break;
    case Genre::Texte: printf("\"%s\"", c.memoire.texte.c_str()); break;
    case Genre::Erreur: printf("%s", c.memoire.texte.c_str()); break;
    }

    if (c.nature == Nature::Suiveuse)
        printf("   suit le groupe %d", c.groupe);
    else if (c.nature == Nature::Refusee)
        printf("   refusée");
    else if (c.nature == Nature::Formule)
        printf("   =%s", c.formule.c_str());
    printf("\n");
}

static int lire(const char *chemin, bool tout)
{
    Classeur classeur;
    std::string souci;
    if (!ouvre_xlsx(chemin, classeur, souci)) {
        fprintf(stderr, "%s : %s\n", chemin, souci.c_str());
        return 1;
    }

    for (const Feuille &feuille : classeur.feuilles) {
        size_t formules = 0;
        for (const Case &c : feuille.cases)
            formules += c.nature != Nature::Constante;
        printf("%s : %zu cellules, dont %zu calculées\n", feuille.nom.c_str(), feuille.cases.size(),
               formules);
        if (tout)
            for (const Case &c : feuille.cases)
                montre(c);
    }

    if (!classeur.noms.empty())
        printf("%zu noms définis\n", classeur.noms.size());
    for (const Refus &r : classeur.refus)
        printf("refus en %s!%s : %s\n", classeur.feuilles[r.feuille].nom.c_str(),
               ecrit_repere(r.ligne, r.colonne).c_str(), r.raison.c_str());
    return 0;
}

int main(int argc, char **argv)
{
    bool tout = argc == 4 && strcmp(argv[3], "--tout") == 0;
    if ((argc != 3 && !tout) || strcmp(argv[1], "lire") != 0) {
        fprintf(stderr, "usage : mf lire classeur.xlsx [--tout]\n");
        return 2;
    }
    return lire(argv[2], tout);
}
