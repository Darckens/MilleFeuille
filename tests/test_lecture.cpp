#include "lecture/xlsx.h"
#include "modele/reperes.h"
#include "verifie.h"

static std::string dossier;

static Classeur ouvre(const char *fichier)
{
    Classeur c;
    std::string souci;
    if (!ouvre_xlsx(dossier + "/" + fichier, c, souci)) {
        printf("%s : %s\n", fichier, souci.c_str());
        rates++;
    }
    return c;
}

static int combien(const Classeur &classeur, Nature nature)
{
    int n = 0;
    for (const Feuille &f : classeur.feuilles)
        for (const Case &c : f.cases)
            n += c.nature == nature;
    return n;
}

// une case absente revient vide, ce qui fait échouer la vérification sans planter
static Case prends(const Classeur &classeur, size_t feuille, const char *repere)
{
    int ligne = 0, colonne = 0;
    lit_repere(repere, ligne, colonne);
    if (feuille < classeur.feuilles.size())
        for (const Case &c : classeur.feuilles[feuille].cases)
            if (c.ligne == ligne && c.colonne == colonne)
                return c;
    return Case();
}

static void ordinaires()
{
    Classeur g = ouvre("grammaire.xlsx");
    VERIFIE(combien(g, Nature::Formule) == 34);
    VERIFIE(prends(g, 0, "A1").formule == "-2^2");
    VERIFIE(prends(g, 0, "A1").memoire.nombre == 4);
    VERIFIE(prends(g, 0, "A11").formule == "\"a\"&1+2");
    VERIFIE(prends(g, 0, "A13").memoire.genre == Genre::Booleen);
    VERIFIE(prends(g, 0, "A25").memoire.texte == "#DIV/0!");
    VERIFIE(g.feuilles.size() == 2 && g.feuilles[1].nom == "L'an 1");

    Classeur r = ouvre("recopie.xlsx");
    VERIFIE(combien(r, Nature::Formule) == 2);
    VERIFIE(combien(r, Nature::Suiveuse) == 570);
    VERIFIE(prends(r, 0, "J20").groupe == 1);

    Classeur s = ouvre("centrale.xlsx");
    VERIFIE(combien(s, Nature::Formule) == 253);
    VERIFIE(s.noms.size() == 12);
    VERIFIE(prends(s, 1, "J26").memoire.genre == Genre::Texte);
    VERIFIE(prends(s, 1, "J26").memoire.texte.empty());

    Classeur x = ouvre("refus.xlsx");
    VERIFIE(combien(x, Nature::Formule) == 6);
    VERIFIE(prends(x, 0, "C5").memoire.genre == Genre::Vide);
}

static void tordu()
{
    Classeur t = ouvre("tordu.xlsx");
    VERIFIE(t.feuilles.size() == 3);
    if (t.feuilles.size() != 3)
        return;
    VERIFIE(t.feuilles[0].nom == "Première" && t.feuilles[2].nom == "Dernière");
    VERIFIE(t.feuilles[1].cases.empty());

    VERIFIE(prends(t, 0, "A1").memoire.texte == "été & <hiver>");
    VERIFIE(prends(t, 0, "B1").memoire.texte == "gras puis maigre");
    VERIFIE(prends(t, 0, "C1").memoire.texte == "   ");
    VERIFIE(prends(t, 0, "A2").memoire.nombre == 7);
    VERIFIE(prends(t, 0, "B2").memoire.nombre == 1.5e-7);
    VERIFIE(prends(t, 0, "A5").memoire.nombre == 9);

    VERIFIE(prends(t, 2, "A1").nature == Nature::Refusee);
    VERIFIE(prends(t, 2, "A2").nature == Nature::Refusee);
    VERIFIE(prends(t, 2, "A3").nature == Nature::Constante);
    VERIFIE(prends(t, 2, "C1").nature == Nature::Refusee);
    VERIFIE(prends(t, 2, "C2").nature == Nature::Refusee);
    VERIFIE(t.refus.size() == 2);

    VERIFIE(t.noms.size() == 2 && t.noms[0].feuille == -1 && t.noms[1].feuille == 2);
}

static void illisibles()
{
    Classeur c;
    std::string souci;
    VERIFIE(!ouvre_xlsx(dossier + "/nulle_part.xlsx", c, souci) && !souci.empty());
    souci.clear();
    VERIFIE(!ouvre_xlsx(dossier + "/grammaire.csv", c, souci) && !souci.empty());

    souci.clear();
    VERIFIE(!ouvre_xlsx(dossier + "/matrice_sans_ref.xlsx", c, souci));
    VERIFIE(souci.find("Dernière!A1") != std::string::npos);
    souci.clear();
    VERIFIE(!ouvre_xlsx(dossier + "/table_ref_illisible.xlsx", c, souci));
    VERIFIE(souci.find("Dernière!C1") != std::string::npos);
}

int main(int argc, char **argv)
{
    dossier = argc > 1 ? argv[1] : "tests/classeurs";
    ordinaires();
    tordu();
    illisibles();
    return bilan();
}
