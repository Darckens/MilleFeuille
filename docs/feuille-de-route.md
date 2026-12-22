# Feuille de route

Une étape ne commence que si la précédente remplit son critère.

## 1. Lecture : fait

Reste à essayer sur un fichier enregistré par Excel : ouvrir `tests/classeurs/centrale.xlsx` dans Excel, changer une hypothèse, la remettre, enregistrer, puis ajouter le résultat aux tests.

## 2. Formules : prochaine étape

1. Découper le texte en jetons.
2. Construire l'arbre : opérateurs, priorités, parenthèses.
3. Ajouter les appels, plages, feuilles et noms définis.
4. Passer les références en relatif et résoudre les formules partagées.

**Critère :**
- les 34 formules de `grammaire.xlsx`, les 572 de `recopie.xlsx` et les 253 de `centrale.xlsx` sont comprises ;
- un arbre réimprimé puis relu redonne le même arbre ;
- `Stock!C3:C502` tient en un seul arbre, et `Stock!G3:J20` en un autre ;
- dans `refus.xlsx`, `OFFSET`, `INDIRECT`, `NOW` et `MEDIAN` sont refusés avec leur cellule.

**En option ensuite :** signaler une constante placée entre deux formules au même arbre, en colonne ou en ligne. C'est souvent une valeur tapée par erreur. Le calcul n'en est pas changé. On compare les cases elles-mêmes, sans supposer que la zone est mise en forme en Tableau : une série s'arrête dès qu'une case manque ou que son arbre diffère.

## 3. Graphe

Ordre de calcul, détection des cycles, tranche utile entre les entrées et les sorties choisies.

**Critère :** le cycle `C3` et `C4` de `refus.xlsx` est refusé en nommant ses cellules, et aucune formule n'est placée avant celles dont elle dépend.

## 4. Émission

Générer du C++ pour un seul scénario, avec les fonctions de la décision 8.

**Critère :** chaque cellule calculée de `grammaire.xlsx`, `recopie.xlsx` et `centrale.xlsx` retrouve la valeur mémorisée. Les nombres se comparent avec une tolérance relative de 1e-12, le reste à l'identique.

## 5. Lots

Lire des scénarios dans un CSV, les traiter par blocs, avec SIMD et plusieurs cœurs.

**Critère :** les résultats sont identiques à ceux du programme scalaire, quel que soit le nombre de cœurs.

## 6. Mesure

Comparer sur le même classeur : table de données d'Excel, Analytic Solver, MilleFeuille. Publier la méthode, la machine et les fichiers.

**Critère :** quelqu'un d'autre peut refaire la mesure.
