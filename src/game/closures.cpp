// Le vie si chiudono: dove fra due case resta un varco senza strada, un muro da casa a casa.
// Si prendono prima i varchi piu stretti; un muro non taglia mai una via, l'acqua, una casa o un altro muro.
#include <algorithm>
#include <unordered_map>
#include "city.h"

namespace {

constexpr float kReachGap = 18.0f;   // il varco piu largo che si chiude
constexpr float kInfill = 2.6f;      // fino a qui e un tamponamento alto come le case, oltre un muro di cinta

struct Gap {
    P2 a, b;
    float len;
    int from, to;   // le case ai due capi (-1: le mura)
};

// I muri gia messi, per cella: per non incrociarli e non raddoppiarli.
struct Placed {
    static constexpr float kCell = 20.0f;
    std::unordered_map<long long, std::vector<std::pair<P2, P2>>> cells;
    static long long key(int i, int j) { return ((long long)j << 32) ^ (unsigned)i; }
    template <class F>
    void visit(const P2& a, const P2& b, F&& f) {
        for (int j = (int)std::floor((minf(a.z, b.z) - 1) / kCell); j <= (int)std::floor((maxf(a.z, b.z) + 1) / kCell); j++)
            for (int i = (int)std::floor((minf(a.x, b.x) - 1) / kCell); i <= (int)std::floor((maxf(a.x, b.x) + 1) / kCell); i++)
                f(cells[key(i, j)]);
    }
    void add(const P2& a, const P2& b) {
        visit(a, b, [&](std::vector<std::pair<P2, P2>>& c) { c.push_back({a, b}); });
    }
};

// Vero se i due segmenti si incrociano (i capi in comune non contano).
bool cuts(const P2& a, const P2& b, const P2& c, const P2& d) {
    const float d1 = cross2(b - a, c - a), d2 = cross2(b - a, d - a);
    const float d3 = cross2(d - c, a - c), d4 = cross2(d - c, b - c);
    return d1 * d2 < -1e-6f && d3 * d4 < -1e-6f;
}

// I tratti di via (e i raccordi delle vie che finiscono nel vuoto), per cella.
struct Streets {
    struct Seg {
        P2 a, b;
        int road;   // -1: un raccordo
    };
    std::vector<Seg> segs;
    std::unordered_map<long long, std::vector<int>> cells;
    void add(const P2& a, const P2& b, int road) {
        const int id = (int)segs.size();
        segs.push_back({a, b, road});
        for (int j = (int)std::floor((minf(a.z, b.z) - 1) / 20.0f); j <= (int)std::floor((maxf(a.z, b.z) + 1) / 20.0f); j++)
            for (int i = (int)std::floor((minf(a.x, b.x) - 1) / 20.0f); i <= (int)std::floor((maxf(a.x, b.x) + 1) / 20.0f); i++)
                cells[Placed::key(i, j)].push_back(id);
    }
    void near_(const P2& a, const P2& b, std::vector<int>& out) const {
        out.clear();
        for (int j = (int)std::floor((minf(a.z, b.z) - 1) / 20.0f); j <= (int)std::floor((maxf(a.z, b.z) + 1) / 20.0f); j++)
            for (int i = (int)std::floor((minf(a.x, b.x) - 1) / 20.0f); i <= (int)std::floor((maxf(a.x, b.x) + 1) / 20.0f); i++) {
                const auto it = cells.find(Placed::key(i, j));
                if (it != cells.end()) out.insert(out.end(), it->second.begin(), it->second.end());
            }
        std::sort(out.begin(), out.end());
        out.erase(std::unique(out.begin(), out.end()), out.end());
    }
};

bool inOpenPlace(const Map& map, const P2& p, float inset) {
    for (const MapPoly& s : map.squares) {
        if (!s.contains(p)) continue;
        float edge = 1e9f;
        for (size_t i = 0; i < s.ring.size(); i++) edge = minf(edge, segDist(p, s.ring[i], s.ring[(i + 1) % s.ring.size()]));
        if (edge > inset) return true;
    }
    for (const MapPoly& s : map.green)
        if (std::fabs(ringArea(s.ring)) > 3500.0f && s.contains(p)) return true;
    return false;
}

// Le arene dei guardiani (le stesse posizioni di placeArenas) restano sgombre.
bool nearArena(const P2& a, const P2& b) {
    static const float arenas[4][3] = {{-694, -353, 16}, {-915, -215, 17}, {-120, 372, 19}, {-436, 748, 18}};
    for (const auto& c : arenas)
        if (segDist(P2(c[0], c[1]), a, b) < c[2] + 2.0f) return true;
    return false;
}

// Un muro qui chiuderebbe un passaggio, taglierebbe una casa o starebbe in mezzo a una piazza.
bool allowed(const CityBuilder& b, const Gap& g, const Streets& streets, std::vector<int>& scratch) {
    const Map& map = b.w.map;
    const P2 dir = norm2(g.b - g.a), mid = (g.a + g.b) * 0.5f;
    streets.near_(g.a, g.b, scratch);
    for (int k : scratch) {
        const Streets::Seg& s = streets.segs[(size_t)k];
        if (cuts(g.a, g.b, s.a, s.b)) return false;
        // Una via che finisce o passa rasente.
        if (segDist(s.a, g.a, g.b) < 0.8f || segDist(s.b, g.a, g.b) < 0.8f) return false;
        // Un muro non finisce in mezzo alla via.
        if (segDist(g.a, s.a, s.b) < 0.7f || segDist(g.b, s.a, s.b) < 0.7f) return false;
    }
    const int n = std::max(2, (int)std::ceil(g.len / 0.35f));
    for (int i = 1; i < n; i++) {
        const float u = g.len * i / n;
        if (u < 0.12f || u > g.len - 0.12f) continue;
        const P2 p = g.a + dir * u;
        if (map.buildingAt(p) >= 0 || map.inWater(p)) return false;
        for (const auto& a : b.w.porticoes)
            if (segDist(p, a.first, a.second) < 1.3f) return false;
    }
    if (g.len > kInfill && inOpenPlace(map, mid, 2.0f)) return false;
    return !nearArena(g.a, g.b);
}

// Il disegno e la collisione di un varco chiuso. I capi entrano un poco nei muri delle case.
void build(CityBuilder& b, const Gap& g, const std::vector<float>& height) {
    const P2 dir = norm2(g.b - g.a), n(dir.z, -dir.x), a = g.a - dir * 0.12f, c = g.b + dir * 0.12f;
    const P2 mid = (g.a + g.b) * 0.5f;
    const float len = g.len + 0.24f, yaw = std::atan2(-dir.z, dir.x), face = std::atan2(n.x, n.z);
    b.place(mid);
    Rng r((uint32_t)(std::fabs(mid.x * 31.7f + mid.z * 17.3f) * 8.0f) + 5u);
    static const Vec3 plaster[5] = {{0.80f, 0.62f, 0.38f}, {0.76f, 0.46f, 0.34f}, {0.84f, 0.74f, 0.55f}, {0.72f, 0.68f, 0.58f}, {0.80f, 0.56f, 0.36f}};
    const bool brick = r.f() < 0.3f;
    const int mat = brick ? MAT_BRICK : MAT_PLASTER;
    const Vec3 tint = brick ? Vec3(0.95f, 0.90f, 0.84f) : plaster[r.irange(0, 4)] * r.range(0.86f, 0.98f);
    const Vec3 stone(0.74f, 0.70f, 0.63f);

    float top = 3.3f + r.range(-0.2f, 0.35f);
    if (g.len <= kInfill) {
        float low = 1e9f;
        for (int h : {g.from, g.to})
            if (h >= 0) low = minf(low, height[(size_t)h]);
        top = low < 1e8f ? clampf(low - 0.15f, 3.3f, 14.0f) : 6.0f;
    }
    const float half = 0.18f;
    for (float s : {-1.0f, 1.0f}) b.wall(a + n * (s * half), c + n * (s * half), -0.1f, top, n * s, tint, mat);
    b.block(mid.at(top + 0.07f), {len, 0.14f, half * 2 + 0.18f}, stone, MAT_MARBLE, yaw, 0.04f);   // copertina
    b.block(mid.at(0.2f), {len, 0.42f, half * 2 + 0.10f}, stone * 0.9f, MAT_RUIN, yaw, 0.04f);       // zoccolo
    // Un portone chiuso, su tutte e due le facce, dove c'e posto.
    const bool portal = g.len > 2.2f && r.f() < (g.len > 5.0f ? 0.7f : 0.45f);
    if (portal) {
        const float sx = minf(1.0f, g.len / 2.4f), scale = minf(1.0f, (top - 0.25f) / 2.9f);
        const Vec3 wood(0.34f, 0.23f, 0.14f);
        for (float s : {-1.0f, 1.0f}) {
            const P2 foot = mid + n * (s * half);
            b.copy(MOD_DOOR, foot.at(0.0f), s > 0 ? face : face + PI, {sx, scale, 1});
            // Il muro non ha il vano: l'anta del portone si mette a filo, davanti.
            b.block((foot + n * (s * 0.012f)).at(1.45f * scale), {1.40f * sx, 2.90f * scale, 0.04f}, wood * 0.8f, MAT_WOOD, yaw, 0.0f);
            for (float x : {-0.34f, 0.34f})
                for (float y : {0.60f, 1.55f, 2.45f})
                    b.block((foot + dir * (x * sx) + n * (s * 0.038f)).at(y * scale), {0.48f * sx, (y > 2.0f ? 0.56f : 0.72f) * scale, 0.02f}, wood, MAT_WOOD, yaw, 0.008f);
        }
    }
    // Lesene sui muri lunghi, per non avere una lastra liscia.
    for (float u = 3.2f; g.len > 6.0f && u < g.len - 1.5f; u += 3.2f)
        if (!portal || std::fabs(u - g.len * 0.5f) > 1.5f)
            b.block((g.a + dir * u).at(top * 0.5f), {0.34f, top, half * 2 + 0.14f}, tint * 0.9f, mat, yaw, 0.04f);
    b.solidLine(g.a, g.b, maxf(top, 3.0f));
}

}  // namespace

void buildClosures(CityBuilder& b, const std::vector<float>& height) {
    const Map& map = b.w.map;
    std::vector<Gap> gaps;
    std::vector<int> near_;
    Placed placed;
    // Le mura della citta dove fermano davvero: ai varchi sulle strade non ci si puo attaccare niente.
    std::vector<std::pair<P2, P2>> ramparts;
    for (const Wall& w : b.w.walls)
        if (std::fabs(w.height - 10.4f) < 0.01f) ramparts.push_back({w.a, w.b});
    for (const auto& r : ramparts) placed.add(r.first, r.second);

    // Da ogni spigolo, il punto piu vicino di ogni casa (e delle mura) a portata.
    for (int index = 0; index < (int)map.buildings.size(); index++) {
        const MapBuilding& m = map.buildings[index];
        if (isLandmark(m) || !b.playable(m.center(), 20)) continue;
        const size_t n = m.ring.size();
        for (size_t v = 0; v < n; v++) {
            const P2 p = m.ring[v];
            if (!b.playable(p, 8)) continue;
            map.buildingsNear(p, kReachGap, near_);
            for (int other : near_) {
                const MapBuilding& o = map.buildings[(size_t)other];
                if (isLandmark(o)) continue;
                float best = 1e9f;
                P2 q;
                const size_t on = o.ring.size();
                for (size_t e = 0; e < on; e++) {
                    // Sulla stessa casa contano solo i lati lontani da questo spigolo (le rientranze).
                    if (other == index && ((e + 2) % on == v || (e + 1) % on == v || e == v || e == (v + 1) % on)) continue;
                    float t;
                    const float d = segDist(p, o.ring[e], o.ring[(e + 1) % on], &t);
                    if (d < best) best = d, q = o.ring[e] + (o.ring[(e + 1) % on] - o.ring[e]) * t;
                }
                if (best >= 0.12f && best <= kReachGap) gaps.push_back({p, q, best, index, other});
            }
            for (const auto& r : ramparts) {
                float t;
                const float d = segDist(p, r.first, r.second, &t);
                if (d >= 0.12f && d <= kReachGap) gaps.push_back({p, r.first + (r.second - r.first) * t, d, index, -1});
            }
        }
    }
    std::stable_sort(gaps.begin(), gaps.end(), [](const Gap& x, const Gap& y) { return x.len < y.len; });

    // Le vie, piu un raccordo per quelle che sulla mappa finiscono a pochi metri da un'altra: restano aperte.
    Streets streets;
    std::unordered_map<long long, int> used;
    auto vertex = [](const P2& p) { return (long long)std::llround(p.x * 2.0f) * 100000LL + std::llround(p.z * 2.0f); };
    for (int k = 0; k < (int)map.roads.size(); k++) {
        const MapRoad& r = map.roads[(size_t)k];
        for (size_t i = 0; i < r.pts.size(); i++) used[vertex(r.pts[i])]++;
        for (size_t i = 0; i + 1 < r.pts.size(); i++) streets.add(r.pts[i], r.pts[i + 1], k);
    }
    std::vector<int> scratch;
    const size_t mapped = streets.segs.size();
    for (int k = 0; k < (int)map.roads.size(); k++) {
        const MapRoad& r = map.roads[(size_t)k];
        if (r.pts.size() < 2) continue;
        for (const P2& p : {r.pts.front(), r.pts.back()}) {
            if (used[vertex(p)] > 1 || !b.playable(p)) continue;
            float best = 12.0f;
            P2 to;
            streets.near_(p - P2(12, 12), p + P2(12, 12), scratch);
            for (int s : scratch) {
                if ((size_t)s >= mapped || streets.segs[(size_t)s].road == k) continue;
                float t;
                const float d = segDist(p, streets.segs[(size_t)s].a, streets.segs[(size_t)s].b, &t);
                if (d < best) best = d, to = streets.segs[(size_t)s].a + (streets.segs[(size_t)s].b - streets.segs[(size_t)s].a) * t;
            }
            if (best < 12.0f && best > 0.3f) streets.add(p, to, -1);
        }
    }

    int built = 0;
    std::vector<std::pair<P2, P2>> walls;
    auto fits = [&](const Gap& g) {
        bool taken = false, coveredA = false, coveredB = false, coveredMid = false;
        const P2 mid = (g.a + g.b) * 0.5f;
        placed.visit(g.a, g.b, [&](std::vector<std::pair<P2, P2>>& cell) {
            for (const auto& s : cell) {
                taken = taken || cuts(g.a, g.b, s.first, s.second);
                // Superfluo solo se le collisioni dei muri vicini gia lo coprono.
                coveredA = coveredA || segDist(g.a, s.first, s.second) < 0.45f;
                coveredB = coveredB || segDist(g.b, s.first, s.second) < 0.45f;
                coveredMid = coveredMid || segDist(mid, s.first, s.second) < 0.45f;
            }
        });
        return !taken && !(coveredA && coveredB && coveredMid) && allowed(b, g, streets, scratch);
    };
    auto commit = [&](const Gap& g) {
        placed.add(g.a, g.b);
        walls.push_back({g.a, g.b});
        build(b, g, height);
        built++;
    };
    auto attempt = [&](const Gap& g) {
        if (!fits(g)) return false;
        commit(g);
        return true;
    };
    for (const Gap& g : gaps) attempt(g);

    // Dove accanto a una via non c'e ne una casa ne un muro per molti metri, un muro di cinta lungo la via.
    const int corners = built;
    auto openSide = [&](int road, const P2& c, const P2& n, const P2& at_) {
        if (!b.playable(at_) || map.buildingAt(at_) >= 0 || map.inWater(at_) || inOpenPlace(map, at_, 0.0f) || nearArena(at_, at_))
            return false;
        const P2 far_ = c + n * 15.0f;
        for (float u = 1.0f; u <= 15.0f; u += 0.5f)
            if (map.buildingAt(c + n * u) >= 0 || map.inWater(c + n * u)) return false;
        bool walled = false;
        placed.visit(c, far_, [&](std::vector<std::pair<P2, P2>>& cell) {
            for (const auto& s : cell) walled = walled || cuts(c, far_, s.first, s.second);
        });
        if (walled) return false;
        // Un'altra via di la, anche piu in la: e uno slargo pubblico, non il retro di qualcuno. Lo stesso per i filari.
        const P2 beyond = c + n * 36.0f;
        streets.near_(c, beyond, scratch);
        for (int s : scratch)
            if (streets.segs[(size_t)s].road != road && cuts(c, beyond, streets.segs[(size_t)s].a, streets.segs[(size_t)s].b)) return false;
        for (const auto& row : map.treeRows)
            for (size_t i = 0; i + 1 < row.size(); i++)
                if (segDist(at_, row[i], row[i + 1]) < 8.0f) return false;
        int trees = 0;   // un gruppo d'alberi: e un giardino o una piazza alberata
        for (const P2& tree : map.trees) trees += len2(tree - at_) < 10.0f ? 1 : 0;
        return trees < 3;
    };
    // Il capo di un muro di cinta va attaccato a qualcosa: la casa o il muro piu vicino.
    auto anchor = [&](const P2& p, Gap& out) {
        std::vector<std::pair<float, P2>> targets;
        auto consider = [&](const P2& a, const P2& c) {
            float t;
            const float d = segDist(p, a, c, &t);
            if (d < 16.0f) targets.push_back({d, a + (c - a) * t});
        };
        map.buildingsNear(p, 16.0f, near_);
        for (int k : near_) {
            const std::vector<P2>& ring = map.buildings[(size_t)k].ring;
            for (size_t e = 0; e < ring.size(); e++) consider(ring[e], ring[(e + 1) % ring.size()]);
        }
        placed.visit(p - P2(16, 16), p + P2(16, 16), [&](std::vector<std::pair<P2, P2>>& cell) {
            for (const auto& s : cell) consider(s.first, s.second);
        });
        std::sort(targets.begin(), targets.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
        out = {p, p, 0.0f, -1, -1};
        if (!targets.empty() && targets[0].first < 0.45f) {   // tocca gia: il muro arriva fin sul punto toccato
            out = {p, targets[0].second, targets[0].first, -1, -1};
            return true;
        }
        for (size_t i = 0; i < targets.size() && i < 40; i++) {
            out = {p, targets[i].second, targets[i].first, -1, -1};
            if (fits(out)) return true;
        }
        return false;
    };
    for (int k = 0; k < (int)map.roads.size(); k++) {
        const MapRoad& r = map.roads[(size_t)k];
        if (r.bridge) continue;
        for (float side : {-1.0f, 1.0f}) {
            std::vector<P2> chain;
            // Il muro si costruisce solo se si attacca da tutti e due i capi: un moncone isolato non chiude niente.
            auto finish = [&] {
                Gap head, tail;
                // I due capi devono toccare punti diversi: un giro che torna dov'e partito e solo un moncone.
                if (chain.size() > 1 && anchor(chain.front(), head) && anchor(chain.back(), tail) && len2(head.b - tail.b) > 3.5f) {
                    // Prima gli innesti, verificati un attimo fa: con i tratti gia posati potrebbero risultare di troppo.
                    if (head.len > 0.05f) commit(head);
                    if (tail.len > 0.05f && !cuts(head.a, head.b, tail.a, tail.b)) commit(tail);
                    for (size_t i = 0; i + 1 < chain.size(); i++) {
                        const Gap piece{chain[i], chain[i + 1], len2(chain[i + 1] - chain[i]), -1, -1};
                        commit(piece);
                    }
                }
                chain.clear();
            };
            for (size_t i = 0; i + 1 < r.pts.size(); i++) {
                const P2 d = norm2(r.pts[i + 1] - r.pts[i]), n = P2(d.z, -d.x) * side;
                const float len = len2(r.pts[i + 1] - r.pts[i]);
                for (float u = 0.0f; u < len; u += 2.5f) {
                    const P2 c = r.pts[i] + d * u, at_ = c + n * (r.width * 0.5f + 1.8f);
                    if (!openSide(k, c, n, at_)) {
                        finish();
                        continue;
                    }
                    if (chain.empty()) {
                        chain.push_back(at_);
                        continue;
                    }
                    const float step = len2(at_ - chain.back());
                    if (step <= 0.6f) continue;
                    if (step < 5.0f && fits({chain.back(), at_, step, -1, -1})) chain.push_back(at_);
                    else finish(), chain.push_back(at_);
                }
            }
            finish();
        }
    }
    logf("Muri di cinta lungo le vie: %d", built - corners);
    // Gli ultimi spiragli: da ogni capo di muro alla cosa piu vicina, se ci si passerebbe in mezzo.
    const int edges = built;
    for (size_t w = 0, count = walls.size(); w < count; w++)
        for (const P2 p : {walls[w].first, walls[w].second}) {
            std::vector<std::pair<float, P2>> targets;
            auto consider = [&](const P2& a, const P2& c) {
                float t;
                const float d = segDist(p, a, c, &t);
                if (d > 0.85f && d < 2.4f) targets.push_back({d, a + (c - a) * t});
            };
            map.buildingsNear(p, 2.5f, near_);
            for (int k : near_) {
                const std::vector<P2>& ring = map.buildings[(size_t)k].ring;
                for (size_t e = 0; e < ring.size(); e++) consider(ring[e], ring[(e + 1) % ring.size()]);
            }
            placed.visit(p - P2(2.5f, 2.5f), p + P2(2.5f, 2.5f), [&](std::vector<std::pair<P2, P2>>& cell) {
                for (const auto& s : cell) consider(s.first, s.second);
            });
            std::sort(targets.begin(), targets.end(), [](const auto& x, const auto& y) { return x.first < y.first; });
            for (size_t i = 0; i < targets.size() && i < 6; i++) attempt({p, targets[i].second, targets[i].first, -1, -1});
        }
    logf("Spiragli chiusi: %d", built - edges);
    b.w.closures = walls;
    logf("Varchi chiusi: %d muri fra le case", corners);
}
