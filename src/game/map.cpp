// Lettura della mappa di Pisa, ricerche spaziali e grafo delle strade.
#include "map.h"
#include <algorithm>
#include <cstdlib>
#include <queue>
#include <unordered_map>

float segDist(const P2& p, const P2& a, const P2& b, float* t) {
    const P2 ab = b - a;
    const float l2 = dot2(ab, ab);
    const float u = l2 > 1e-9f ? clampf(dot2(p - a, ab) / l2, 0.0f, 1.0f) : 0.0f;
    if (t) *t = u;
    return len2(p - (a + ab * u));
}

bool inRing(const P2& p, const std::vector<P2>& ring) {
    bool in = false;
    for (size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) {
        const P2& a = ring[i];
        const P2& b = ring[j];
        if ((a.z > p.z) != (b.z > p.z) && p.x < (b.x - a.x) * (p.z - a.z) / (b.z - a.z) + a.x) in = !in;
    }
    return in;
}

float ringArea(const std::vector<P2>& ring) {
    float s = 0;
    for (size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) s += cross2(ring[j], ring[i]);
    return s * 0.5f;
}

bool MapPoly::contains(const P2& p) const {
    if (p.x < lo.x || p.x > hi.x || p.z < lo.z || p.z > hi.z || !inRing(p, ring)) return false;
    for (const auto& h : holes)
        if (inRing(p, h)) return false;
    return true;
}

P2 MapPoly::center() const {
    // Baricentro dell'area: per le forme irregolari sta meglio della media dei vertici.
    float a = 0;
    P2 c;
    const P2 o = ring[0];
    for (size_t i = 0, j = ring.size() - 1; i < ring.size(); j = i++) {
        const P2 p = ring[j] - o, q = ring[i] - o;
        const float w = cross2(p, q);
        a += w;
        c = c + (p + q) * w;
    }
    if (std::fabs(a) < 1e-4f) return o;
    return o + c * (1.0f / (3.0f * a));
}

namespace {

// Toglie i punti ripetuti o quasi allineati e orienta l'anello.
void tidyRing(std::vector<P2>& r, bool counterClockwise) {
    for (size_t i = 0; i < r.size() && r.size() > 3;) {
        const P2 a = r[(i + r.size() - 1) % r.size()], b = r[i], c = r[(i + 1) % r.size()];
        const bool same = len2(b - a) < 0.35f;
        const bool straight = segDist(b, a, c) < 0.12f && dot2(b - a, c - b) > 0;
        if (same || straight) r.erase(r.begin() + i);
        else i++;
    }
    if (r.size() >= 3 && (ringArea(r) > 0) != counterClockwise) std::reverse(r.begin(), r.end());
}

void bounds(MapPoly& p) {
    p.lo = p.hi = p.ring[0];
    for (const P2& v : p.ring) {
        p.lo = {minf(p.lo.x, v.x), minf(p.lo.z, v.z)};
        p.hi = {maxf(p.hi.x, v.x), maxf(p.hi.z, v.z)};
    }
}

bool readMapFile(const std::wstring& path, std::string& out) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    out.resize(n > 0 ? (size_t)n : 0);
    const bool ok = n > 0 && fread(&out[0], 1, (size_t)n, f) == (size_t)n;
    fclose(f);
    return ok;
}

}  // namespace

bool Map::load(const std::wstring& path) {
    buildings.clear();
    roads.clear();
    water.clear();
    green.clear();
    squares.clear();
    walls.clear();
    treeRows.clear();
    trees.clear();
    std::string data;
    if (!readMapFile(path, data)) {
        logf("Mappa non trovata: %ls", path.c_str());
        return false;
    }
    MapPoly* holeOwner = nullptr;
    for (size_t pos = 0; pos < data.size();) {
        size_t end = data.find('\n', pos);
        if (end == std::string::npos) end = data.size();
        std::string line = data.substr(pos, end - pos);
        pos = end + 1;
        if (line.empty() || line[0] == '#') continue;
        std::string name;
        const size_t tab = line.find('\t');
        if (tab != std::string::npos) {
            name = line.substr(tab + 1);
            line.resize(tab);
            while (!name.empty() && (name.back() == '\r' || name.back() == ' ')) name.pop_back();
        }
        const char* s = line.c_str();
        const size_t sp = line.find(' ');
        if (sp == std::string::npos) continue;
        const std::string tag = line.substr(0, sp);
        s += sp;
        auto num = [&] {
            char* e = nullptr;
            const float v = std::strtof(s, &e);
            s = e;
            return v;
        };
        auto points = [&](std::vector<P2>& out) {
            const int n = (int)num();
            out.clear();
            out.reserve(n);
            for (int i = 0; i < n; i++) {
                const float x = num(), z = num();
                out.push_back({x, z});
            }
        };
        if (tag == "B") {
            MapBuilding b;
            b.kind = (int)num();
            b.levels = num();
            b.height = num();
            points(b.ring);
            tidyRing(b.ring, true);
            holeOwner = nullptr;
            if (b.ring.size() < 3 || std::fabs(ringArea(b.ring)) < 6.0f) continue;
            b.name = name;
            bounds(b);
            buildings.push_back(std::move(b));
            holeOwner = &buildings.back();
        } else if (tag == "H" || tag == "WI") {
            std::vector<P2> r;
            points(r);
            tidyRing(r, false);
            if (holeOwner && r.size() >= 3) holeOwner->holes.push_back(std::move(r));
        } else if (tag == "W" || tag == "G" || tag == "S") {
            MapPoly p;
            points(p.ring);
            tidyRing(p.ring, true);
            holeOwner = nullptr;
            if (p.ring.size() < 3) continue;
            p.name = name;
            bounds(p);
            auto& list = tag == "W" ? water : (tag == "G" ? green : squares);
            list.push_back(std::move(p));
            if (tag == "W") holeOwner = &list.back();
        } else if (tag == "R") {
            MapRoad r;
            r.cls = (int)num();
            r.width = num();
            r.bridge = ((int)num() & 1) != 0;
            points(r.pts);
            r.name = name;
            if (r.pts.size() >= 2) roads.push_back(std::move(r));
        } else if (tag == "M" || tag == "TR") {
            std::vector<P2> r;
            points(r);
            (tag == "M" ? walls : treeRows).push_back(std::move(r));
        } else if (tag == "T") {
            const float x = num(), z = num();
            trees.push_back({x, z});
        }
    }
    // I ponti veri sono piu larghi di una riga sulla carta.
    for (MapRoad& r : roads)
        if (r.bridge) {
            if (r.name.find("Ponte di Mezzo") != std::string::npos) r.width = 16.0f;
            else if (r.name.find("Ponte") != std::string::npos) r.width = maxf(r.width, 10.0f);
        }
    index();
    buildGraph();
    logf("Mappa di Pisa: %zu edifici, %zu strade, %zu specchi d'acqua, %zu alberi, %zu nodi", buildings.size(), roads.size(),
         water.size(), trees.size(), nodes.size());
    return !buildings.empty();
}

int Map::cellX(float x) const { return (int)clampf((x - lo.x) / kCell, 0.0f, (float)gw - 1); }
int Map::cellZ(float z) const { return (int)clampf((z - lo.z) / kCell, 0.0f, (float)gh - 1); }

void Map::index() {
    gw = (int)((hi.x - lo.x) / kCell) + 1;
    gh = (int)((hi.z - lo.z) / kCell) + 1;
    bGrid.assign((size_t)gw * gh, {});
    rGrid.assign((size_t)gw * gh, {});
    wGrid.assign((size_t)gw * gh, {});
    auto put = [&](std::vector<std::vector<int>>& grid, const P2& a, const P2& b, int id) {
        for (int j = cellZ(a.z); j <= cellZ(b.z); j++)
            for (int i = cellX(a.x); i <= cellX(b.x); i++) {
                auto& cell = grid[(size_t)j * gw + i];
                if (cell.empty() || cell.back() != id) cell.push_back(id);
            }
    };
    for (int k = 0; k < (int)buildings.size(); k++) put(bGrid, buildings[k].lo, buildings[k].hi, k);
    for (int k = 0; k < (int)water.size(); k++) put(wGrid, water[k].lo, water[k].hi, k);
    for (int k = 0; k < (int)roads.size(); k++) {
        const MapRoad& r = roads[k];
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            const float pad = r.width * 0.5f;
            put(rGrid, {minf(r.pts[i].x, r.pts[i + 1].x) - pad, minf(r.pts[i].z, r.pts[i + 1].z) - pad},
                {maxf(r.pts[i].x, r.pts[i + 1].x) + pad, maxf(r.pts[i].z, r.pts[i + 1].z) + pad}, k);
        }
    }
}

int Map::buildingAt(const P2& p) const {
    if (!gw) return -1;
    for (int k : bGrid[(size_t)cellZ(p.z) * gw + cellX(p.x)])
        if (buildings[k].contains(p)) return k;
    return -1;
}

void Map::buildingsNear(const P2& p, float r, std::vector<int>& out) const {
    out.clear();
    if (!gw) return;
    for (int j = cellZ(p.z - r); j <= cellZ(p.z + r); j++)
        for (int i = cellX(p.x - r); i <= cellX(p.x + r); i++)
            for (int k : bGrid[(size_t)j * gw + i])
                if (std::find(out.begin(), out.end(), k) == out.end()) out.push_back(k);
}

bool Map::inWater(const P2& p) const {
    if (!gw) return false;
    for (int k : wGrid[(size_t)cellZ(p.z) * gw + cellX(p.x)])
        if (water[k].contains(p)) return true;
    return false;
}

bool Map::onBridge(const P2& p, float pad) const {
    if (!gw) return false;
    for (int k : rGrid[(size_t)cellZ(p.z) * gw + cellX(p.x)]) {
        const MapRoad& r = roads[k];
        if (!r.bridge) continue;
        for (size_t i = 0; i + 1 < r.pts.size(); i++)
            if (segDist(p, r.pts[i], r.pts[i + 1]) <= r.width * 0.5f + pad) return true;
    }
    return false;
}

float Map::roadDistance(const P2& p, P2* nearest, const MapRoad** road) const {
    float best = 1e9f;
    if (!gw) return best;
    for (int j = cellZ(p.z - 30); j <= cellZ(p.z + 30); j++)
        for (int i = cellX(p.x - 30); i <= cellX(p.x + 30); i++)
            for (int k : rGrid[(size_t)j * gw + i]) {
                const MapRoad& r = roads[k];
                for (size_t s = 0; s + 1 < r.pts.size(); s++) {
                    float t;
                    const float d = segDist(p, r.pts[s], r.pts[s + 1], &t);
                    if (d < best) {
                        best = d;
                        if (nearest) *nearest = r.pts[s] + (r.pts[s + 1] - r.pts[s]) * t;
                        if (road) *road = &r;
                    }
                }
            }
    return best;
}

const MapBuilding* Map::byName(const char* part) const {
    const MapBuilding* best = nullptr;
    float area = 0;
    for (const MapBuilding& b : buildings) {
        if (b.name.find(part) == std::string::npos) continue;
        const float a = std::fabs(ringArea(b.ring));
        if (a > area) {
            area = a;
            best = &b;
        }
    }
    return best;
}

void Map::buildGraph() {
    nodes.clear();
    std::unordered_map<long long, int> where;
    // I passaggi coperti e i tratti che attraversano case o acqua non si possono percorrere.
    auto walkable = [&](const P2& a, const P2& b, bool bridge) {
        const int steps = std::max(2, (int)std::ceil(len2(b - a) / 1.0f));
        for (int i = 1; i < steps; i++) {
            const P2 p = a + (b - a) * (i / (float)steps);
            if (buildingAt(p) >= 0 || (!bridge && inWater(p) && !onBridge(p, 0.5f))) return false;
        }
        return true;
    };
    auto node = [&](const P2& p) {
        const long long key = (long long)std::llround(p.x * 2.0f) * 100000LL + std::llround(p.z * 2.0f);
        auto it = where.find(key);
        if (it != where.end()) return it->second;
        nodes.push_back({p, {}, false});
        where[key] = (int)nodes.size() - 1;
        return (int)nodes.size() - 1;
    };
    for (const MapRoad& r : roads)
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            // Tratti lunghi spezzati, cosi c'e sempre un nodo vicino.
            const float l = len2(r.pts[i + 1] - r.pts[i]);
            const int parts = std::max(1, (int)std::ceil(l / 12.0f));
            int prev = node(r.pts[i]);
            for (int k = 1; k <= parts; k++) {
                const int cur = node(r.pts[i] + (r.pts[i + 1] - r.pts[i]) * (k / (float)parts));
                if (cur != prev && walkable(nodes[prev].p, nodes[cur].p, r.bridge)) {
                    const float d = len2(nodes[cur].p - nodes[prev].p);
                    nodes[prev].next.push_back({cur, d});
                    nodes[cur].next.push_back({prev, d});
                }
                prev = cur;
            }
        }
    // La rete principale e la componente connessa piu grande: li si puo andare ovunque.
    std::vector<int> group(nodes.size(), -1), stack;
    int bestGroup = -1, bestSize = 0, groups = 0;
    for (int s = 0; s < (int)nodes.size(); s++) {
        if (group[s] >= 0) continue;
        int size = 0;
        stack.assign(1, s);
        group[s] = groups;
        while (!stack.empty()) {
            const int n = stack.back();
            stack.pop_back();
            size++;
            for (const auto& e : nodes[n].next)
                if (group[e.first] < 0) {
                    group[e.first] = groups;
                    stack.push_back(e.first);
                }
        }
        if (size > bestSize) {
            bestSize = size;
            bestGroup = groups;
        }
        groups++;
    }
    nGrid.assign((size_t)gw * gh, {});
    for (int i = 0; i < (int)nodes.size(); i++) {
        nodes[i].main = group[i] == bestGroup;
        if (nodes[i].main) nGrid[(size_t)cellZ(nodes[i].p.z) * gw + cellX(nodes[i].p.x)].push_back(i);
    }
}

int Map::nearestNode(const P2& p) const {
    int best = -1;
    float d2 = 1e18f;
    for (int ring = 1; ring <= 12 && best < 0; ring++) {
        const float r = ring * kCell;
        for (int j = cellZ(p.z - r); j <= cellZ(p.z + r); j++)
            for (int i = cellX(p.x - r); i <= cellX(p.x + r); i++)
                for (int k : nGrid[(size_t)j * gw + i]) {
                    const P2 d = nodes[k].p - p;
                    if (dot2(d, d) < d2) {
                        d2 = dot2(d, d);
                        best = k;
                    }
                }
    }
    return best;
}

std::vector<P2> Map::path(const P2& from, const P2& to) const {
    std::vector<P2> out;
    const int a = nearestNode(from), b = nearestNode(to);
    if (a < 0 || b < 0) {
        out.push_back(to);
        return out;
    }
    std::vector<float> cost(nodes.size(), 1e18f);
    std::vector<int> back(nodes.size(), -1);
    typedef std::pair<float, int> Item;
    std::priority_queue<Item, std::vector<Item>, std::greater<Item>> open;
    cost[a] = 0;
    open.push({len2(nodes[b].p - nodes[a].p), a});
    while (!open.empty()) {
        const Item top = open.top();
        open.pop();
        const int n = top.second;
        if (n == b) break;
        if (top.first > cost[n] + len2(nodes[b].p - nodes[n].p) + 0.01f) continue;
        for (const auto& e : nodes[n].next) {
            const float c = cost[n] + e.second;
            if (c < cost[e.first]) {
                cost[e.first] = c;
                back[e.first] = n;
                open.push({c + len2(nodes[b].p - nodes[e.first].p), e.first});
            }
        }
    }
    if (back[b] >= 0 || a == b) {
        for (int n = b; n >= 0; n = back[n]) out.push_back(nodes[n].p);
        std::reverse(out.begin(), out.end());
    }
    out.push_back(to);
    return out;
}
