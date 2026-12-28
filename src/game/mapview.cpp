// Disegno della mappa di carta, tutto su CPU: poligoni con copertura parziale e linee sfumate.
#include <algorithm>
#include <cmath>
#include "mapview.h"

namespace {

constexpr float kScale = MapImage::kW / (MapImage::kEast - MapImage::kWest);

struct Ink {
    float r, g, b;
};

struct Canvas {
    int w = MapImage::kW, h = MapImage::kH;
    std::vector<Ink> px;
    std::vector<float> cov;

    float sx(float x) const { return (x - MapImage::kWest) * kScale; }
    float sz(float z) const { return (MapImage::kNorth - z) * kScale; }

    void blend(int x, int y, const Ink& c, float a) {
        Ink& d = px[(size_t)y * w + x];
        d.r += (c.r - d.r) * a;
        d.g += (c.g - d.g) * a;
        d.b += (c.b - d.b) * a;
    }

    // Riempimento pari-dispari di anello e buchi, con quattro righe di prova per punto.
    void fill(const MapPoly& poly, const Ink& color) {
        const float x0 = sx(poly.lo.x), x1 = sx(poly.hi.x), y0 = sz(poly.hi.z), y1 = sz(poly.lo.z);
        if (x1 < 0 || y1 < 0 || x0 >= w || y0 >= h) return;
        const int left = std::max(0, (int)x0), right = std::min(w - 1, (int)x1);
        std::vector<float> hit;
        auto edges = [&](const std::vector<P2>& ring, float y) {
            for (size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) {
                const float ay = sz(ring[j].z), by = sz(ring[i].z);
                if ((ay <= y) == (by <= y)) continue;
                const float t = (y - ay) / (by - ay);
                hit.push_back(sx(ring[j].x) + (sx(ring[i].x) - sx(ring[j].x)) * t);
            }
        };
        for (int y = std::max(0, (int)y0); y <= std::min(h - 1, (int)y1); y++) {
            std::fill(cov.begin() + left, cov.begin() + right + 1, 0.0f);
            for (int s = 0; s < 4; s++) {
                hit.clear();
                const float line = y + (s + 0.5f) * 0.25f;
                if (poly.ring.size() > 2) edges(poly.ring, line);
                for (const std::vector<P2>& hole : poly.holes)
                    if (hole.size() > 2) edges(hole, line);
                std::sort(hit.begin(), hit.end());
                for (size_t k = 0; k + 1 < hit.size(); k += 2) {
                    const float a = std::max(hit[k], (float)left), b = std::min(hit[k + 1], (float)right + 1);
                    if (b <= a) continue;
                    const int first = (int)a, last = std::min(right, (int)b);
                    if (first == last) {
                        cov[first] += (b - a) * 0.25f;
                        continue;
                    }
                    cov[first] += (first + 1 - a) * 0.25f;
                    for (int i = first + 1; i < last; i++) cov[i] += 0.25f;
                    cov[last] += (b - last) * 0.25f;
                }
            }
            for (int x = left; x <= right; x++)
                if (cov[x] > 0.003f) blend(x, y, color, std::min(1.0f, cov[x]));
        }
    }

    // Segmento largo 'metres' (almeno 'least' punti), a estremi tondi.
    void line(const P2& from, const P2& to, float metres, const Ink& color, float alpha = 1.0f, float least = 1.0f) {
        const P2 a(sx(from.x), sz(from.z)), b(sx(to.x), sz(to.z));
        const float half = std::max(least, metres * kScale) * 0.5f;
        const int x0 = std::max(0, (int)(std::min(a.x, b.x) - half - 1)), x1 = std::min(w - 1, (int)(std::max(a.x, b.x) + half + 1));
        const int y0 = std::max(0, (int)(std::min(a.z, b.z) - half - 1)), y1 = std::min(h - 1, (int)(std::max(a.z, b.z) + half + 1));
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++) {
                const float d = segDist({x + 0.5f, y + 0.5f}, a, b);
                const float c = half + 0.5f - d;
                if (c > 0) blend(x, y, color, std::min(1.0f, c) * alpha);
            }
    }

    void outline(const std::vector<P2>& ring, float metres, const Ink& color, float alpha) {
        for (size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) line(ring[j], ring[i], metres, color, alpha);
    }
};

float grain(int x, int y) {
    uint32_t n = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (float)((n ^ (n >> 16)) & 0xFFFF) / 65535.0f;
}

float blotch(float x, float y) {
    const int ix = (int)std::floor(x), iy = (int)std::floor(y);
    float fx = x - ix, fy = y - iy;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    const float a = grain(ix, iy) + (grain(ix + 1, iy) - grain(ix, iy)) * fx;
    const float b = grain(ix, iy + 1) + (grain(ix + 1, iy + 1) - grain(ix, iy + 1)) * fx;
    return a + (b - a) * fy;
}

}  // namespace

MapImage paintMap(const Map& map) {
    const Ink paper{193, 176, 141}, square{212, 199, 166}, green{146, 153, 106}, water{101, 126, 141}, shore{62, 84, 100},
        street{232, 220, 188}, house{151, 117, 91}, holy{118, 76, 62}, shed{170, 148, 118}, edge{92, 70, 52}, wall{80, 56, 40}, tree{112, 128, 78};
    Canvas c;
    c.px.assign((size_t)c.w * c.h, paper);
    c.cov.assign((size_t)c.w, 0.0f);

    for (const MapPoly& p : map.green) c.fill(p, green);
    for (const MapPoly& p : map.squares) c.fill(p, square);
    for (const MapRoad& road : map.roads)
        if (!road.bridge)
            for (size_t i = 0; i + 1 < road.pts.size(); i++) c.line(road.pts[i], road.pts[i + 1], road.width, street, road.cls == 1 ? 0.6f : 1.0f);
    for (const P2& p : map.trees) c.line(p, p, 4.0f, tree, 0.9f);
    for (const std::vector<P2>& row : map.treeRows)
        for (size_t i = 0; i + 1 < row.size(); i++) c.line(row[i], row[i + 1], 3.0f, tree, 0.6f);
    for (const MapPoly& p : map.water) {
        c.fill(p, water);
        c.outline(p.ring, 2.0f, shore, 0.9f);
        for (const std::vector<P2>& hole : p.holes) c.outline(hole, 2.0f, shore, 0.9f);
    }
    // I ponti: il parapetto scuro e sopra la strada.
    for (const MapRoad& road : map.roads)
        if (road.bridge) {
            for (size_t i = 0; i + 1 < road.pts.size(); i++) c.line(road.pts[i], road.pts[i + 1], road.width + 3.0f, edge);
            for (size_t i = 0; i + 1 < road.pts.size(); i++) c.line(road.pts[i], road.pts[i + 1], road.width, street);
        }
    for (const MapBuilding& b : map.buildings) {
        c.fill(b, b.kind == 1 || b.kind == 2 ? holy : b.kind == 3 ? shed : house);
        c.outline(b.ring, 0.6f, edge, 0.75f);
    }
    for (const std::vector<P2>& run : map.walls)
        for (size_t i = 0; i + 1 < run.size(); i++) c.line(run[i], run[i + 1], 4.0f, wall);

    MapImage out;
    out.px.resize((size_t)c.w * c.h);
    for (int y = 0; y < c.h; y++)
        for (int x = 0; x < c.w; x++) {
            const Ink& d = c.px[(size_t)y * c.w + x];
            // Carta vecchia: grana fine, macchie larghe, bordi bruniti.
            float k = 1.0f + (grain(x, y) - 0.5f) * 0.10f + (blotch(x / 190.0f, y / 190.0f) - 0.5f) * 0.20f + (blotch(x / 37.0f, y / 37.0f) - 0.5f) * 0.07f;
            const float ex = std::min(x, c.w - 1 - x) / 120.0f, ey = std::min(y, c.h - 1 - y) / 120.0f;
            const float inside = std::min(1.0f, std::min(ex, ey));
            k *= 0.45f + 0.55f * inside;
            auto byte = [k](float v) { return (uint32_t)std::max(0.0f, std::min(255.0f, v * k)); };
            out.px[(size_t)y * c.w + x] = byte(d.r) | (byte(d.g) << 8) | (byte(d.b) << 16) | 0xFF000000u;
        }
    return out;
}
