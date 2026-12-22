# Décisions

Une entrée par choix qui engage la suite. On n'efface pas une décision abandonnée, on écrit celle qui la remplace.

## 1. Références relatives dans les arbres

Raison : voir l'idée centrale dans [architecture.md](architecture.md). C'est le choix le plus coûteux à changer ensuite.

## 2. pugixml et miniz pour le XML et le zip

L'intérêt du projet est le compilateur, pas la décompression. Les versions sont figées et vérifiées par empreinte dans `cmake/dependances.cmake`.

## 3. Analyse des formules écrite à la main

Méthode par priorités (Pratt). Il y a une dizaine d'opérateurs : un générateur de parseur ajouterait un outil et donnerait de moins bons messages d'erreur.

## 4. Arbres rangés dans un `std::vector`

Les nœuds se désignent par leur indice plutôt que par des pointeurs. Comparer, hacher et libérer un arbre devient simple.

## 5. `false` et un message plutôt que des exceptions

Le chemin d'erreur se lit dans la fonction. `std::expected` a été écarté : il ne compile pas avec clang 18 sur la bibliothèque standard de GCC 13.

## 6. Une valeur porte son genre

Nombre, texte, booléen, erreur ou vide. Une même cellule peut changer de genre selon le scénario : dans `centrale.xlsx`, `Projection!J` vaut un nombre ou `""` selon la durée de la dette.

## 7. Pas de `-ffast-math`

Cette option autorise à réordonner les calculs, donc à s'écarter d'Excel. La vitesse viendra des blocs, du SIMD et des cœurs.

## 8. Quinze fonctions environ pour commencer

`SUM`, `IF`, `AND`, `OR`, `MIN`, `MAX`, `AVERAGE`, `ABS`, `ROUND`, `IFERROR`, `INDEX`, `MATCH`, `VLOOKUP`, `SUMIF`, `SUMPRODUCT`, `NPV`. Les suivantes s'ajoutent quand un vrai classeur en a besoin.

## 9. Le nom

MilleFeuille à l'affichage, `millefeuille` pour le dépôt et CMake, `mf` pour la commande.

## Encore ouvert

- **La licence.** Sans fichier `LICENSE`, personne n'a le droit de réutiliser le code.
- **Le compilateur C++ chez l'utilisateur.** Le programme généré doit être compilé quelque part : l'exiger, l'embarquer, ou livrer un binaire déjà prêt.
