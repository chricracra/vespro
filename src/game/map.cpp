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
    mergeSidewalks();
    index();
    clearFacades();
    index();
    findPassages();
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

// I marciapiedi dei ponti sono mappati come passerelle a se, sopra l'impalcato del ponte vero: i due parapetti si
// incrocerebbero. La passerella diventa un percorso sul ponte, e il parapetto resta uno solo.
void Map::mergeSidewalks() {
    auto key = [](const P2& p) { return (long long)std::llround(p.x * 2.0f) * 100000LL + std::llround(p.z * 2.0f); };
    std::unordered_map<long long, P2> moved;
    for (MapRoad& thin : roads) {
        if (!thin.bridge) continue;
        for (const MapRoad& deck : roads) {
            if (&deck == &thin || !deck.bridge || deck.width < thin.width + 2.0f) continue;
            const float half = deck.width * 0.5f;
            std::vector<P2> on;
            for (const P2& p : thin.pts) {
                float best = 1e9f;
                P2 q;
                for (size_t i = 0; i + 1 < deck.pts.size(); i++) {
                    float t;
                    const float d = segDist(p, deck.pts[i], deck.pts[i + 1], &t);
                    if (d < best) best = d, q = deck.pts[i] + (deck.pts[i + 1] - deck.pts[i]) * t;
                }
                if (best > half + 2.5f) break;
                on.push_back(best > half - 2.0f ? q + (p - q) * ((half - 2.0f) / best) : p);
            }
            if (on.size() != thin.pts.size()) continue;
            for (size_t i = 0; i < on.size(); i++) moved[key(thin.pts[i])] = on[i];
            thin.bridge = false;
            break;
        }
    }
    for (MapRoad& r : roads)
        for (P2& p : r.pts) {
            const auto it = moved.find(key(p));
            if (it != moved.end()) p = it->second;
        }
    logf("Passerelle unite al loro ponte: %zu punti", moved.size());
}

// Sotto i portici la mappa traccia la strada dentro la sagoma della casa, lungo il muro: si sposta appena fuori,
// verso la via o la piazza. Le strade che attraversano la casa di traverso (i voltoni) restano dove sono.
void Map::clearFacades() {
    auto key = [](const P2& p) { return (long long)std::llround(p.x * 2.0f) * 100000LL + std::llround(p.z * 2.0f); };
    std::unordered_map<long long, P2> moved;
    for (const MapRoad& r : roads) {
        if (r.bridge) continue;
        for (size_t i = 0; i < r.pts.size(); i++) {
            const P2 p = r.pts[i];
            if (moved.count(key(p))) continue;
            std::vector<int> near_;
            buildingsNear(p, 3.0f, near_);
            for (int k : near_) {
                const MapBuilding& m = buildings[k];
                float depth = 1e9f;
                P2 q, out;
                bool along = false;
                for (size_t v = 0; v < m.ring.size(); v++) {
                    const P2 a = m.ring[v], b = m.ring[(v + 1) % m.ring.size()], edge = norm2(b - a);
                    float t;
                    const float d = segDist(p, a, b, &t);
                    if (d > 2.5f) continue;
                    // Uno dei tratti che partono da qui corre parallelo a questo lato?
                    bool parallel = false;
                    if (i > 0) parallel |= std::fabs(cross2(edge, norm2(p - r.pts[i - 1]))) < 0.35f;
                    if (i + 1 < r.pts.size()) parallel |= std::fabs(cross2(edge, norm2(r.pts[i + 1] - p))) < 0.35f;
                    along |= parallel;
                    if (d < depth) {
                        depth = d;
                        q = a + (b - a) * t;
                        out = P2(edge.z, -edge.x);
                    }
                }
                const bool inside = m.contains(p);
                if (!along || (!inside && depth > 0.6f) || depth > 2.5f) continue;
                if (inside && depth > 0.05f) out = norm2(q - p);
                const P2 to = q + out * 1.15f;
                if (buildingAt(to) < 0 && !inWater(to)) {
                    moved[key(p)] = to;
                    break;
                }
            }
        }
    }
    for (MapRoad& r : roads)
        if (!r.bridge)
            for (P2& p : r.pts) {
                const auto it = moved.find(key(p));
                if (it != moved.end()) p = it->second;
            }
    logf("Strade spostate fuori dai muri: %zu punti", moved.size());
}

// Solo dove la strada entra davvero (non dove sfiora uno spigolo o finisce contro una porta).
void Map::findPassages() {
    passages.assign(buildings.size(), {});
    int count = 0;
    for (const MapRoad& r : roads) {
        if (r.bridge) continue;
        const float half = clampf(r.width * 0.5f, 1.3f, 1.9f);
        for (size_t i = 0; i + 1 < r.pts.size(); i++) {
            const P2 a = r.pts[i], b = r.pts[i + 1];
            const int steps = std::max(2, (int)std::ceil(len2(b - a) / 0.4f));
            for (int s = 0; s <= steps; s++) {
                const P2 p = a + (b - a) * (s / (float)steps);
                for (int k : bGrid[(size_t)cellZ(p.z) * gw + cellX(p.x)]) {
                    const MapBuilding& m = buildings[k];
                    std::vector<Passage>& list = passages[k];
                    if (!list.empty() && len2(list.back().a - a) < 0.1f && len2(list.back().b - b) < 0.1f) continue;
                    if (!m.contains(p)) continue;
                    float depth = 1e9f;
                    for (size_t v = 0; v < m.ring.size(); v++) depth = minf(depth, segDist(p, m.ring[v], m.ring[(v + 1) % m.ring.size()]));
                    if (depth < 0.35f) continue;
                    list.push_back({a, b, half});
                    count++;
                }
            }
        }
    }
    logf("Voltoni: %d tratti di strada passano dentro gli edifici", count);
}

bool Map::inPassage(int building, const P2& p) const {
    for (const Passage& s : passages[building])
        if (segDist(p, s.a, s.b) < 0.3f) return true;
    return false;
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

float Map::streetDistance(const P2& p, const char* name, float reach, P2* nearest, P2* along) const {
    float best = 1e9f;
    if (!gw) return best;
    for (int j = cellZ(p.z - reach); j <= cellZ(p.z + reach); j++)
        for (int i = cellX(p.x - reach); i <= cellX(p.x + reach); i++)
            for (int k : rGrid[(size_t)j * gw + i]) {
                const MapRoad& r = roads[k];
                if (r.name != name) continue;
                for (size_t s = 0; s + 1 < r.pts.size(); s++) {
                    float t;
                    const float d = segDist(p, r.pts[s], r.pts[s + 1], &t);
                    if (d >= best) continue;
                    best = d;
                    if (nearest) *nearest = r.pts[s] + (r.pts[s + 1] - r.pts[s]) * t;
                    // La direzione della via intera: i singoli tratti fanno piccole curve.
                    if (along) *along = norm2(r.pts.back() - r.pts.front());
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

// Non si passa attraverso le case (salvo dai voltoni) ne sull'acqua.
void Map::setBarriers(const std::vector<std::pair<P2, P2>>& walls) {
    xGrid.assign((size_t)gw * gh, {});
    for (const auto& w : walls)
        for (int j = cellZ(minf(w.first.z, w.second.z)); j <= cellZ(maxf(w.first.z, w.second.z)); j++)
            for (int i = cellX(minf(w.first.x, w.second.x)); i <= cellX(maxf(w.first.x, w.second.x)); i++) xGrid[(size_t)j * gw + i].push_back(w);
}

bool Map::walkable(const P2& a, const P2& b, bool bridge) const {
    if (!xGrid.empty())
        for (int j = cellZ(minf(a.z, b.z)); j <= cellZ(maxf(a.z, b.z)); j++)
            for (int i = cellX(minf(a.x, b.x)); i <= cellX(maxf(a.x, b.x)); i++)
                for (const auto& w : xGrid[(size_t)j * gw + i])
                    if (cross2(b - a, w.first - a) * cross2(b - a, w.second - a) < 0 &&
                        cross2(w.second - w.first, a - w.first) * cross2(w.second - w.first, b - w.first) < 0)
                        return false;
    const int steps = std::max(2, (int)std::ceil(len2(b - a) / 0.8f));
    for (int i = 1; i < steps; i++) {
        const P2 p = a + (b - a) * (i / (float)steps);
        const int k = buildingAt(p);
        if ((k >= 0 && !inPassage(k, p)) || (!bridge && inWater(p) && !onBridge(p, 0.5f))) return false;
    }
    return true;
}

// Il nodo piu vicino che si raggiunge in linea retta (non quello oltre il muro).
int Map::nearestNode(const P2& p) const {
    std::vector<std::pair<float, int>> near_;
    for (int ring = 1; ring <= 12 && near_.empty(); ring++) {
        const float r = ring * kCell;
        for (int j = cellZ(p.z - r); j <= cellZ(p.z + r); j++)
            for (int i = cellX(p.x - r); i <= cellX(p.x + r); i++)
                for (int k : nGrid[(size_t)j * gw + i]) {
                    const P2 d = nodes[k].p - p;
                    near_.push_back({dot2(d, d), k});
                }
    }
    if (near_.empty()) return -1;
    const size_t tries = std::min<size_t>(near_.size(), 40);
    std::partial_sort(near_.begin(), near_.begin() + tries, near_.end());
    for (size_t i = 0; i < tries; i++)
        if (walkable(p, nodes[near_[i].second].p, false)) return near_[i].second;
    return near_[0].second;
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
