// La mappa di carta: Pisa disegnata una volta sola in un'immagine, per la schermata con M.
#pragma once
#include <cstdint>
#include <vector>
#include "map.h"

struct MapImage {
    static constexpr float kWest = -1000.0f, kEast = 600.0f, kSouth = -560.0f, kNorth = 920.0f;
    static constexpr int kW = 2048, kH = 1894;    // 1,28 punti per metro
    std::vector<uint32_t> px;                    // R8G8B8A8, riga 0 a nord

    // Posizione dentro l'immagine, 0..1.
    static void uv(const Vec3& p, float& u, float& v) {
        u = (p.x - kWest) / (kEast - kWest);
        v = (kNorth - p.z) / (kNorth - kSouth);
    }
};

MapImage paintMap(const Map& map);
