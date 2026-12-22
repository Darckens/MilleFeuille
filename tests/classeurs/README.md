# Classeurs de test

| Fichier | Formules | Ce qu'il éprouve |
|---|---|---|
| `grammaire.xlsx` | 34 | un piège par ligne, valeurs attendues aussi dans `grammaire.csv` |
| `recopie.xlsx` | 572 | formules partagées, en colonne et en rectangle |
| `centrale.xlsx` | 253 | un cas réaliste : le financement d'une centrale solaire fictive |
| `refus.xlsx` | 6 | ce qui doit être refusé, sans valeur mémorisée |
| `tordu.xlsx` | 2 | cas rares du format, écrit à la main |
| `matrice_sans_ref.xlsx` | 2 | `tordu.xlsx` sans l'étendue de sa matrice, à rejeter |
| `table_ref_illisible.xlsx` | 2 | `tordu.xlsx` avec l'étendue de sa table de données abîmée, à rejeter |

`python3 fabrique.py` les régénère, avec openpyxl et LibreOffice.

**Leur limite :** aucun n'a été enregistré par Excel. Les valeurs de `grammaire.xlsx` sont celles attendues d'Excel, et LibreOffice les confirme. Celles de `recopie.xlsx` et de `centrale.xlsx` viennent de LibreOffice. La colonne recopiée et trois sorties de `centrale.xlsx` ont été recalculées à part en Python, sans écart notable.
