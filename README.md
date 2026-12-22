# MilleFeuille

Rejouer un classeur Excel sur des milliers de scénarios, sans Excel.

MilleFeuille lit un `.xlsx`, traduit ses formules en C++ et compile un programme qui refait le calcul en parallèle. Une formule qu'il ne gère pas est refusée avec sa cellule et la raison, jamais calculée à peu près.

## Où ça en est

| Étape | État |
|---|---|
| Lire les feuilles, cellules, formules et noms | fait |
| Comprendre les formules | à faire |
| Ordonner les calculs | à faire |
| Générer le C++ | à faire |
| Rejouer des scénarios en parallèle | à faire |

Aujourd'hui, il lit un classeur et montre ce qu'il contient. Il ne calcule encore rien.

## Installer

Sous Debian, Ubuntu ou WSL, avec CMake 3.24 ou plus et un compilateur C++20 :

```
sudo apt install build-essential cmake python3
cmake --preset release
cmake --build --preset release
```

## Utiliser

```
./build/release/mf lire classeur.xlsx
./build/release/mf lire classeur.xlsx --tout
```

`--tout` affiche chaque cellule, sa valeur et sa formule. Le classeur n'est jamais modifié.

## Tester

```
cmake --preset dev
cmake --build --preset dev
ctest --preset dev
```

## Hors périmètre

VBA, `OFFSET`, `INDIRECT`, références circulaires, interface graphique.

## Pour aller plus loin

- [Architecture](docs/architecture.md)
- [Décisions](docs/decisions.md)
- [Feuille de route](docs/feuille-de-route.md)
- [Pièges d'Excel](docs/pieges-excel.md)
