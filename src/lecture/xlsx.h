#pragma once

#include "modele/classeur.h"

// en cas d'échec, renvoie false et explique dans souci
bool ouvre_xlsx(const std::string &chemin, Classeur &classeur, std::string &souci);
