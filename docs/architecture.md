# Architecture

## Le trajet d'un classeur

```mermaid
flowchart LR
    X[".xlsx"] --> L["lecture"]
    L --> F["formule"]
    F --> G["graphe"]
    G --> E["emission"]
    E --> P["programme natif"]
    S["scénarios CSV"] --> P
    P --> R["résultats CSV"]
```

| Module | Reçoit | Produit | État |
|---|---|---|---|
| `modele` | | les structures communes et les repères `BC12` | fait |
| `lecture` | un `.xlsx` | un `Classeur` : cellules, formules brutes, noms, refus | fait |
| `formule` | le texte d'une formule | un arbre | à faire |
| `graphe` | les arbres | l'ordre de calcul, réduit à ce qui relie entrées et sorties | à faire |
| `emission` | le graphe | du C++ | à faire |
| `lots` | des scénarios | l'exécution par blocs, embarquée dans le programme généré | à faire |
| `cli` | la ligne de commande | l'affichage et le code de sortie | commande `lire` |

## Qui a le droit de connaître qui

```mermaid
flowchart BT
    lecture --> modele
    formule --> modele
    graphe --> formule
    emission --> graphe
    cli --> lecture
    cli --> emission
```

- Chaque module est une bibliothèque CMake et déclare ses dépendances dans `CMakeLists.txt`.
- `formule` ignore l'existence des fichiers. On la teste avec de simples chaînes.
- pugixml et miniz ne sortent pas de `lecture`. Aucun en-tête du projet ne les inclut.
- Seul `cli` écrit à l'écran et choisit le code de sortie : 0 si tout va bien, 1 si le classeur est illisible, 2 si la commande est mal formée.

## L'idée centrale

Les références sont stockées **en relatif par rapport à la cellule qui les contient**. Dans une colonne recopiée, `C2*(1-$E$1)+A3-B3` et `C3*(1-$E$1)+A4-B4` deviennent le même arbre.

- Une formule partagée se lit sans réécrire de texte.
- Une colonne recopiée se repère par égalité d'arbres, même si le fichier ne la déclare pas partagée.
- `emission` peut produire une boucle au lieu d'une ligne de C++ par cellule.

## Deux sortes d'échec

- **Le classeur est illisible :** la fonction renvoie `false` et remplit `souci`. On s'arrête.
- **Une cellule n'est pas gérée :** on ajoute un `Refus`, la case passe en `Nature::Refusee`, et la lecture continue pour tout signaler d'un coup. Un refus n'empêchera de compiler que si une sortie demandée en dépend.

## Limites connues

- `lit_feuille` compare chaque matrice à chaque case. Ce sera lent avec des milliers de matrices.
- Le classeur entier est chargé en mémoire.
- Les textes échappés `_x000D_` ne sont pas décodés.
- Les dates ISO (`t="d"`) et les fichiers aux balises préfixées (`x:worksheet`) sont rejetés avec un message.
- L'option `date1904` du classeur n'est pas lue. Il faudra la traiter avant toute fonction de date.
