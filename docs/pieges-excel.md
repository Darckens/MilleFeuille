# Pièges d'Excel

## Le format

- Un `.xlsx` est un zip de XML. L'ordre des feuilles vient de `workbook.xml`, leur fichier de `workbook.xml.rels`. L'un ne se déduit pas de l'autre.
- Les cibles des liens sont relatives ou absolues (`/xl/...`).
- Un texte se trouve dans `sharedStrings.xml` (`t="s"`), sur place (`t="inlineStr"`) ou vient d'une formule (`t="str"`).
- Un texte mis en forme est découpé en morceaux `<r>`. Les `<rPh>` sont des indications phonétiques, à ignorer.
- pugixml jette par défaut un texte fait seulement d'espaces, d'où l'option `parse_ws_pcdata_single`.
- Les positions `r="A1"` sont facultatives sur les lignes et les cellules.
- Une feuille graphique compte dans `localSheetId`, même si elle ne contient aucune cellule.

## Les formules dans le fichier

- Une formule partagée (`t="shared"`) n'a son texte que dans une case. Les autres ne portent que le numéro `si`, propre à la feuille.
- Une formule matricielle (`t="array"`) n'est écrite que dans sa première case. Ses voisines ont l'air de constantes : il faut les refuser aussi, sinon le résultat est faux sans prévenir. Leur étendue n'est connue que par `ref` : s'il manque ou ne se lit pas, le classeur est rejeté.
- Une table de données (`t="dataTable"`) se présente de la même façon. Le fichier y note ses cellules d'entrée (`r1`, `r2`) : on pourrait un jour y lire les scénarios.

## La grammaire

Priorités, de la plus forte à la plus faible, d'après [Microsoft](https://support.microsoft.com/en-us/excel/calculation-operators-and-precedence-in-excel) :

1. références : `:`, espace (intersection), `,` (union)
2. moins unaire
3. `%`
4. `^`
5. `*` `/`
6. `+` `-`
7. `&`
8. comparaisons

- `-2^2` vaut 4, mais `0-2^2` vaut -4.
- À priorité égale on va de gauche à droite, même pour `^` : `2^3^2` vaut 64.
- La virgule sépare des arguments dans un appel et unit des références ailleurs.
- L'espace ne compte pas, sauf entre deux références où il signifie intersection. Intersection et union : à refuser.
- `LOG10(` est une fonction, `LOG10` seul est une cellule.
- Un argument peut être vide : `IF(TRUE,,5)` vaut 0.
- Une apostrophe se double dans un nom de feuille : `'L''an 1'!A1`.
- La comparaison de textes ignore la casse : `"A"="a"` est vrai.
- `ROUND` arrondit les demis en s'éloignant de zéro : `ROUND(-2.5,0)` vaut -3.

## Les calculs

- Excel semble ramener à zéro certains résultats très proches de zéro après une soustraction. À vérifier dans Excel avant de s'appuyer dessus.
- Les classeurs de test ont été calculés par LibreOffice, à 15 chiffres. Voir [tests/classeurs](../tests/classeurs/README.md).
