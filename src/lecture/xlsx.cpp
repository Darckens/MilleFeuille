#include "lecture/xlsx.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>

#include <miniz.h>
#include <pugixml.hpp>

#include "modele/reperes.h"

struct Archive {
    mz_zip_archive zip = {};

    ~Archive() { mz_zip_reader_end(&zip); }
};

struct Lien {
    std::string cible;
    std::string type;
};

static bool finit_par(const std::string &texte, const char *fin)
{
    size_t n = strlen(fin);
    return texte.size() >= n && texte.compare(texte.size() - n, n, fin) == 0;
}

static bool deplie(Archive &archive, const std::string &piece, pugi::xml_document &xml,
                   std::string &souci)
{
    size_t taille = 0;
    void *octets = mz_zip_reader_extract_file_to_heap(&archive.zip, piece.c_str(), &taille, 0);
    if (!octets) {
        souci = "pièce absente ou abîmée : " + piece;
        return false;
    }

    // sans cette option, une cellule qui ne contient que des espaces serait lue vide
    unsigned int options = pugi::parse_default | pugi::parse_ws_pcdata_single;
    pugi::xml_parse_result bilan = xml.load_buffer(octets, taille, options);
    mz_free(octets);
    if (!bilan) {
        souci = "XML illisible dans " + piece + " : " + bilan.description();
        return false;
    }
    return true;
}

// les liens de xl/workbook.xml sont rangés dans xl/_rels/workbook.xml.rels
static bool lit_liens(Archive &archive, const std::string &piece,
                      std::map<std::string, Lien> &liens, std::string &souci)
{
    size_t barre = piece.rfind('/');
    std::string dossier = barre == std::string::npos ? "" : piece.substr(0, barre + 1);
    std::string fichier = piece.substr(dossier.size());

    pugi::xml_document xml;
    if (!deplie(archive, dossier + "_rels/" + fichier + ".rels", xml, souci))
        return false;

    for (pugi::xml_node n : xml.child("Relationships").children("Relationship")) {
        std::string cible = n.attribute("Target").value();
        if (!cible.empty() && cible[0] == '/')
            cible.erase(0, 1);
        else
            cible = dossier + cible;
        liens[n.attribute("Id").value()] = {cible, n.attribute("Type").value()};
    }
    return true;
}

// un texte mis en forme est découpé en morceaux <r>
static std::string recolle(pugi::xml_node n)
{
    std::string texte = n.child("t").text().get();
    for (pugi::xml_node morceau : n.children("r"))
        texte += morceau.child("t").text().get();
    return texte;
}

static bool lit_nombre(const char *texte, double &x)
{
    char *fin;
    x = strtod(texte, &fin);
    // strtod accepte aussi "nan" et "inf"
    return fin != texte && *fin == '\0' && std::isfinite(x);
}

static bool lit_valeur(pugi::xml_node c, const std::vector<std::string> &textes, Valeur &valeur)
{
    std::string type = c.attribute("t").as_string("n");

    if (type == "inlineStr") {
        valeur.genre = Genre::Texte;
        valeur.texte = recolle(c.child("is"));
        return true;
    }

    pugi::xml_node v = c.child("v");
    if (!v)
        return true;
    const char *brut = v.text().get();

    if (type == "str" || type == "e") {
        valeur.genre = type == "e" ? Genre::Erreur : Genre::Texte;
        valeur.texte = brut;
        return true;
    }
    if (type == "s") {
        double rang;
        if (!lit_nombre(brut, rang) || rang < 0 || rang >= textes.size())
            return false;
        valeur.genre = Genre::Texte;
        valeur.texte = textes[size_t(rang)];
        return true;
    }
    if (type == "n" || type == "b") {
        // formule jamais calculée
        if (*brut == '\0')
            return true;
        valeur.genre = type == "b" ? Genre::Booleen : Genre::Nombre;
        return lit_nombre(brut, valeur.nombre);
    }
    return false;
}

static bool lit_feuille(Archive &archive, const std::string &piece,
                        const std::vector<std::string> &textes, int rang, Classeur &classeur,
                        std::string &souci)
{
    pugi::xml_document xml;
    if (!deplie(archive, piece, xml, souci))
        return false;

    pugi::xml_node donnees = xml.child("worksheet").child("sheetData");
    if (!donnees) {
        souci = "pas de cellules reconnaissables dans " + piece;
        return false;
    }

    Feuille &feuille = classeur.feuilles[rang];
    std::vector<Plage> debordements;
    int ligne = 0;

    for (pugi::xml_node rangee : donnees.children("row")) {
        // les positions sont facultatives : à défaut, on suit la précédente
        ligne = rangee.attribute("r").as_int(ligne + 1);
        int colonne = 0;

        for (pugi::xml_node c : rangee.children("c")) {
            Case lue;
            lue.ligne = ligne;
            lue.colonne = colonne + 1;
            if (pugi::xml_attribute r = c.attribute("r")) {
                const char *suite = lit_repere(r.value(), lue.ligne, lue.colonne);
                if (!suite || *suite != '\0') {
                    souci = "position incomprise dans " + piece + " : " + r.value();
                    return false;
                }
            }
            colonne = lue.colonne;

            if (!lit_valeur(c, textes, lue.memoire)) {
                souci = "valeur incomprise dans " + feuille.nom + "!" +
                        ecrit_repere(lue.ligne, lue.colonne);
                return false;
            }

            if (pugi::xml_node f = c.child("f")) {
                std::string type = f.attribute("t").as_string("normal");
                lue.formule = f.text().get();
                lue.nature = Nature::Formule;

                if (type == "shared") {
                    lue.groupe = f.attribute("si").as_int(-1);
                    if (lue.formule.empty())
                        lue.nature = Nature::Suiveuse;
                } else if (type != "normal") {
                    lue.nature = Nature::Refusee;
                    classeur.refus.push_back({rang, lue.ligne, lue.colonne,
                                              type == "array"       ? "formule matricielle"
                                              : type == "dataTable" ? "table de données"
                                                                    : "type de formule inconnu"});
                    // sans son étendue, on ne sait plus quelles voisines sont des résultats
                    Plage plage;
                    if (!lit_plage(f.attribute("ref").value(), plage)) {
                        souci = "étendue de formule absente ou incomprise dans " + feuille.nom +
                                "!" + ecrit_repere(lue.ligne, lue.colonne);
                        return false;
                    }
                    debordements.push_back(plage);
                }
            }

            if (lue.nature != Nature::Constante || lue.memoire.genre != Genre::Vide)
                feuille.cases.push_back(lue);
        }
    }

    // seule la première case d'une matrice porte la formule : sans ce passage,
    // ses voisines auraient l'air de constantes
    for (const Plage &p : debordements)
        for (Case &voisine : feuille.cases)
            if (voisine.ligne >= p.haut && voisine.ligne <= p.bas && voisine.colonne >= p.gauche &&
                voisine.colonne <= p.droite)
                voisine.nature = Nature::Refusee;

    return true;
}

bool ouvre_xlsx(const std::string &chemin, Classeur &classeur, std::string &souci)
{
    classeur = Classeur();

    Archive archive;
    if (!mz_zip_reader_init_file(&archive.zip, chemin.c_str(), 0)) {
        souci = "fichier introuvable, ou qui n'est pas un .xlsx";
        return false;
    }

    std::map<std::string, Lien> racine, liens;
    std::string principal;
    if (!lit_liens(archive, "", racine, souci))
        return false;
    for (const auto &[id, lien] : racine)
        if (finit_par(lien.type, "/officeDocument"))
            principal = lien.cible;

    pugi::xml_document xml;
    if (!deplie(archive, principal, xml, souci) || !lit_liens(archive, principal, liens, souci))
        return false;

    std::vector<std::string> textes;
    for (const auto &[id, lien] : liens) {
        if (!finit_par(lien.type, "/sharedStrings"))
            continue;
        pugi::xml_document table;
        if (!deplie(archive, lien.cible, table, souci))
            return false;
        for (pugi::xml_node si : table.child("sst").children("si"))
            textes.push_back(recolle(si));
    }

    pugi::xml_node livre = xml.child("workbook");
    for (pugi::xml_node n : livre.child("sheets").children("sheet"))
        classeur.feuilles.push_back({n.attribute("name").value(), {}});
    if (classeur.feuilles.empty()) {
        souci = "aucune feuille trouvée dans " + principal;
        return false;
    }

    int rang = 0;
    for (pugi::xml_node n : livre.child("sheets").children("sheet")) {
        auto trouve = liens.find(n.attribute("r:id").value());
        if (trouve == liens.end()) {
            souci = "feuille sans fichier : " + classeur.feuilles[rang].nom;
            return false;
        }
        // une feuille graphique reste vide, mais garde son rang
        const Lien &lien = trouve->second;
        if (finit_par(lien.type, "/worksheet") &&
            !lit_feuille(archive, lien.cible, textes, rang, classeur, souci))
            return false;
        rang++;
    }

    for (pugi::xml_node n : livre.child("definedNames").children("definedName"))
        classeur.noms.push_back(
            {n.attribute("name").value(), n.text().get(), n.attribute("localSheetId").as_int(-1)});
    return true;
}
