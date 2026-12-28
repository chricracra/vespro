// Controllo di chiusura: dove arriva davvero il giocatore camminando, e dove non dovrebbe.
#pragma once
#include <string>
#include <vector>
#include "world.h"

struct ClosureResult {
    // Metri quadri raggiungibili: in tutto, sull'Arno, dentro le case, in fessure fra due muri, lontano da ogni via.
    double total = 0, water = 0, inside = 0, crevice = 0, offroad = 0;
    int loose = 0;                          // capi di muro attaccati a niente
    std::vector<std::string> unreachable;   // lumini, persone e luoghi della storia a cui non si arriva
    std::vector<std::string> report;        // righe leggibili, con le coordinate dei difetti
};

// 'dir' vuota: niente immagini ne elenchi su disco.
ClosureResult checkClosure(const World& w, const std::wstring& dir);
