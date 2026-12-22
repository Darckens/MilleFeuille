#pragma once

#include <string>
#include <vector>

enum class Genre { Vide, Nombre, Texte, Booleen, Erreur };

struct Valeur {
    Genre genre = Genre::Vide;
    double nombre = 0; // sert aussi aux booléens, 0 ou 1
    std::string texte; // sert aussi aux erreurs, "#DIV/0!" par exemple
};

enum class Nature {
    Constante,
    Formule,
    Suiveuse, // formule partagée dont le texte est dans une autre case du groupe
    Refusee,
};

struct Case {
    int ligne = 0; // à partir de 1, comme dans Excel
    int colonne = 0;
    Nature nature = Nature::Constante;
    Valeur memoire;      // pour une formule, le dernier résultat enregistré
    std::string formule; // sans le signe égal
    int groupe = -1;     // numéro de formule partagée, propre à la feuille
};

struct Feuille {
    std::string nom;
    std::vector<Case> cases;
};

struct Nom {
    std::string nom;
    std::string cible;
    int feuille = -1; // -1 : visible dans tout le classeur
};

struct Refus {
    int feuille = 0;
    int ligne = 0;
    int colonne = 0;
    std::string raison;
};

struct Classeur {
    std::vector<Feuille> feuilles;
    std::vector<Nom> noms;
    std::vector<Refus> refus;
};
