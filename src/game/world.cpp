// Pisa alle 21:17 sulla mappa vera: disposizione di gioco (lumini, nemici, arene, personaggi) e collisioni.
#include "world.h"
#include <algorithm>
#include "../core/util.h"
#include "city.h"
#include "story.h"

namespace {

long long cellKey(int cx, int cz) { return (long long)cz * 100000LL + cx; }

bool crosses(const P2& a, const P2& b, const P2& c, const P2& d) {
    const P2 r = b - a, s = d - c;
    const float den = cross2(r, s);
    if (std::fabs(den) < 1e-9f) return false;
    const float t = cross2(c - a, s) / den, u = cross2(c - a, r) / den;
    return t >= 0 && t <= 1 && u >= 0 && u <= 1;
}

}  // namespace

// ---------------------------------------------------------------- Arene

bool Arena::contains(const Vec3& p, float margin) const {
    const P2 d(p.x - x, p.z - z);
    if (hx > 0) {
        const P2 f(std::sin(yaw), std::cos(yaw)), r(f.z, -f.x);
        return std::fabs(dot2(d, r)) < hx && std::fabs(dot2(d, f)) < hz - margin;
    }
    return len2(d) < radius - margin;
}

void Arena::clamp(Vec3& p, float margin) const {
    const P2 d(p.x - x, p.z - z);
    if (hx > 0) {
        const P2 f(std::sin(yaw), std::cos(yaw)), r(f.z, -f.x);
        const float u = clampf(dot2(d, r), -(hx - margin), hx - margin), v = clampf(dot2(d, f), -(hz - margin), hz - margin);
        p.x = x + r.x * u + f.x * v;
        p.z = z + r.z * u + f.z * v;
        return;
    }
    const float l = len2(d), limit = radius - margin;
    if (l > limit) {
        p.x = x + d.x * (limit / l);
        p.z = z + d.z * (limit / l);
    }
}

// ---------------------------------------------------------------- Collisioni

int World::newGroup(bool on) {
    groupOn.push_back(on ? 1 : 0);
    return (int)groupOn.size() - 1;
}

int World::addWall(const P2& a, const P2& b, float height, bool camera, int group) {
    walls.push_back({a, b, height, group, camera});
    return (int)walls.size() - 1;
}

int World::addCircle(float x, float z, float r, float height, bool camera) {
    colliders.push_back({x, z, 0, 0, 0, r, height, r, true, true, camera});
    return (int)colliders.size() - 1;
}

int World::addBox(float x, float z, float hx, float hz, float yaw, float height, bool camera) {
    colliders.push_back({x, z, hx, hz, yaw, 0, height, std::sqrt(hx * hx + hz * hz), false, true, camera});
    return (int)colliders.size() - 1;
}

void World::releaseGeometry() {
    for (StaticChunk& c : chunks) c.mesh = MeshData();
    for (ModuleDef& m : modules) m.mesh = MeshData();
    copies = std::vector<StaticCopy>();
    grass = std::vector<GrassBlade>();
}

void World::indexColliders() {
    wallGrid.clear();
    colliderGrid.clear();
    auto put = [&](std::unordered_map<long long, std::vector<int>>& grid, float x0, float z0, float x1, float z1, int id) {
        for (int j = (int)std::floor(z0 / kGrid); j <= (int)std::floor(z1 / kGrid); j++)
            for (int i = (int)std::floor(x0 / kGrid); i <= (int)std::floor(x1 / kGrid); i++) grid[cellKey(i, j)].push_back(id);
    };
    for (int k = 0; k < (int)walls.size(); k++) {
        const Wall& w = walls[k];
        put(wallGrid, minf(w.a.x, w.b.x), minf(w.a.z, w.b.z), maxf(w.a.x, w.b.x), maxf(w.a.z, w.b.z), k);
    }
    for (int k = 0; k < (int)colliders.size(); k++) {
        const Collider& c = colliders[k];
        put(colliderGrid, c.x - c.bound, c.z - c.bound, c.x + c.bound, c.z + c.bound, k);
    }
}

float World::ground(float, float) const { return 0.0f; }   // Pisa e piatta

float World::support(const Vec3& p, float feet) const {
    float best = ground(p.x, p.z);
    auto it = colliderGrid.find(cellKey((int)std::floor(p.x / kGrid), (int)std::floor(p.z / kGrid)));
    if (it == colliderGrid.end()) return best;
    for (int k : it->second) {
        const Collider& c = colliders[k];
        if (!c.enabled || !c.circle || c.height > 1.2f) continue;
        const float dx = p.x - c.x, dz = p.z - c.z, r = c.radius + 0.12f;
        if (dx * dx + dz * dz > r * r) continue;
        const float top = ground(c.x, c.z) + c.height;
        if (top <= feet + 0.25f && top > best) best = top;
    }
    return best;
}

void World::collide(Vec3& p, float r, float feet) const {
    const float thick = r + 0.08f;
    for (int iter = 0; iter < 2; iter++) {
        const int cx0 = (int)std::floor((p.x - thick) / kGrid), cx1 = (int)std::floor((p.x + thick) / kGrid);
        const int cz0 = (int)std::floor((p.z - thick) / kGrid), cz1 = (int)std::floor((p.z + thick) / kGrid);
        for (int j = cz0; j <= cz1; j++)
            for (int i = cx0; i <= cx1; i++) {
                auto wit = wallGrid.find(cellKey(i, j));
                if (wit != wallGrid.end())
                    for (int k : wit->second) {
                        const Wall& w = walls[k];
                        if (w.group >= 0 && !groupOn[w.group]) continue;
                        if (feet >= w.height) continue;
                        float t;
                        const float d = segDist(p, w.a, w.b, &t);
                        if (d >= thick) continue;
                        P2 n = P2(p) - (w.a + (w.b - w.a) * t);
                        if (d < 1e-4f) n = norm2(P2(w.b.z - w.a.z, w.a.x - w.b.x));
                        else n = n * (1.0f / d);
                        p.x += n.x * (thick - d);
                        p.z += n.z * (thick - d);
                    }
                auto cit = colliderGrid.find(cellKey(i, j));
                if (cit == colliderGrid.end()) continue;
                for (int k : cit->second) {
                    const Collider& c = colliders[k];
                    if (!c.enabled) continue;
                    const float dx = p.x - c.x, dz = p.z - c.z, lim = c.bound + r;
                    if (std::fabs(dx) > lim || std::fabs(dz) > lim) continue;
                    if (c.circle && c.height <= 1.2f && ground(c.x, c.z) + c.height <= feet + 0.25f) continue;
                    if (c.circle) {
                        const float d2 = dx * dx + dz * dz, m = c.radius + r;
                        if (d2 < m * m) {
                            const float d = std::sqrt(d2);
                            if (d < 1e-4f) p.x += m;
                            else {
                                p.x = c.x + dx / d * m;
                                p.z = c.z + dz / d * m;
                            }
                        }
                    } else {
                        const float cs = std::cos(c.yaw), sn = std::sin(c.yaw);
                        float lx = dx * cs - dz * sn, lz = dx * sn + dz * cs;
                        const float ex = c.hx + r, ez = c.hz + r;
                        if (std::fabs(lx) >= ex || std::fabs(lz) >= ez) continue;
                        if (ex - std::fabs(lx) < ez - std::fabs(lz)) lx = lx < 0 ? -ex : ex;
                        else lz = lz < 0 ? -ez : ez;
                        p.x = c.x + lx * cs + lz * sn;
                        p.z = c.z - lx * sn + lz * cs;
                    }
                }
            }
    }
}

bool World::solidAt(const Vec3& p, float pad, bool forCamera) const {
    const int cx0 = (int)std::floor((p.x - pad) / kGrid), cx1 = (int)std::floor((p.x + pad) / kGrid);
    const int cz0 = (int)std::floor((p.z - pad) / kGrid), cz1 = (int)std::floor((p.z + pad) / kGrid);
    for (int j = cz0; j <= cz1; j++)
        for (int i = cx0; i <= cx1; i++) {
            auto wit = wallGrid.find(cellKey(i, j));
            if (wit != wallGrid.end())
                for (int k : wit->second) {
                    const Wall& w = walls[k];
                    if (w.group >= 0 && !groupOn[w.group]) continue;
                    if ((forCamera && !w.camera) || p.y > w.height) continue;
                    if (segDist(p, w.a, w.b) < pad) return true;
                }
            auto cit = colliderGrid.find(cellKey(i, j));
            if (cit == colliderGrid.end()) continue;
            for (int k : cit->second) {
                const Collider& c = colliders[k];
                if (!c.enabled || (forCamera && !c.camera) || p.y > ground(c.x, c.z) + c.height) continue;
                const float dx = p.x - c.x, dz = p.z - c.z;
                if (c.circle) {
                    const float m = c.radius + pad;
                    if (dx * dx + dz * dz < m * m) return true;
                } else {
                    const float cs = std::cos(c.yaw), sn = std::sin(c.yaw);
                    if (std::fabs(dx * cs - dz * sn) < c.hx + pad && std::fabs(dx * sn + dz * cs) < c.hz + pad) return true;
                }
            }
        }
    return false;
}

bool World::clearLine(const P2& a, const P2& b) const {
    const int cx0 = (int)std::floor(minf(a.x, b.x) / kGrid), cx1 = (int)std::floor(maxf(a.x, b.x) / kGrid);
    const int cz0 = (int)std::floor(minf(a.z, b.z) / kGrid), cz1 = (int)std::floor(maxf(a.z, b.z) / kGrid);
    if ((cx1 - cx0 + 1) * (cz1 - cz0 + 1) > 200) return false;   // troppo lontani per vedersi
    for (int j = cz0; j <= cz1; j++)
        for (int i = cx0; i <= cx1; i++) {
            auto it = wallGrid.find(cellKey(i, j));
            if (it == wallGrid.end()) continue;
            for (int k : it->second) {
                const Wall& w = walls[k];
                if (w.group >= 0 && !groupOn[w.group]) continue;
                if (crosses(a, b, w.a, w.b)) return false;
            }
        }
    return true;
}

bool World::freeAt(const P2& p, float r) const {
    auto land = [&](const P2& q) { return map.buildingAt(q) < 0 && (!map.inWater(q) || map.onBridge(q, -0.3f)); };
    if (!land(p)) return false;
    const int rings = std::max(1, (int)std::ceil(r / 3.0f));
    for (int k = 1; k <= rings; k++) {
        const float d = r * k / rings;
        const int n = std::max(8, (int)(d * 2.5f));
        for (int i = 0; i < n; i++)
            if (!land(p + P2(std::sin(TAU * i / n) * d, std::cos(TAU * i / n) * d))) return false;
    }
    return !solidAt(p.at(0.5f), minf(r, 1.2f), false);
}

Vec3 World::openSpot(const P2& want, float r, float reach) const {
    if (freeAt(want, r)) return want.at(0);
    for (float d = 1.0f; d <= reach; d += 1.0f) {
        const int n = std::max(8, (int)(d * 3.0f));
        for (int i = 0; i < n; i++) {
            const P2 p = want + P2(std::sin(TAU * i / n) * d, std::cos(TAU * i / n) * d);
            if (freeAt(p, r)) return p.at(0);
        }
    }
    logf("Nessuno spazio libero vicino a (%.0f, %.0f), raggio %.1f", want.x, want.z, r);
    return want.at(0);
}

const Place* World::placeAt(const Vec3& p) const {
    const Place* best = nullptr;
    float ratio = 1.0f;
    for (const Place& s : places) {
        const float d = len2(P2(p) - s.center) / s.radius;
        if (d < ratio) {
            ratio = d;
            best = &s;
        }
    }
    return best;
}

int regionAt(const Vec3& p) {
    if (len2(P2(p) - P2(-470, 790)) < 210.0f) return 2;
    if (p.x < -330.0f) return 3;
    // L'Arno divide le due rive: a nord Borgo e i Cavalieri.
    const float river = p.x > 0 ? -10.0f - (p.x - 17.0f) * 0.55f : -10.0f - p.x * 0.02f;
    return p.z > river ? 1 : 0;
}

const char* regionName(int r) {
    return r == 0 ? "Lungarni" : (r == 1 ? "Borgo Stretto e i Cavalieri" : (r == 2 ? "Piazza dei Miracoli" : "Riva di ponente"));
}

// ---------------------------------------------------------------- Disposizione di gioco

namespace {

void placeArenas(World& w) {
    auto circle = [&](int i, Kind boss, const P2& want, float radius) {
        Vec3 c;
        float r = radius;
        for (;; r -= 1.5f) {
            c = w.openSpot(want, r, 45.0f);
            if (w.freeAt(c, r) || r <= 9.0f) break;
        }
        Arena a;
        a.x = c.x;
        a.z = c.z;
        a.radius = r;
        a.boss = boss;
        a.group = w.newGroup(false);
        const int n = 36;
        for (int k = 0; k < n; k++) {
            const P2 p0 = P2(c) + P2(std::sin(TAU * k / n), std::cos(TAU * k / n)) * r;
            const P2 p1 = P2(c) + P2(std::sin(TAU * (k + 1) / n), std::cos(TAU * (k + 1) / n)) * r;
            w.addWall(p0, p1, 9.0f, false, a.group);
            w.fog.push_back({p0, p1, a.group});
        }
        w.arenas[i] = a;
        logf("Arena %d in (%.0f, %.0f), raggio %.1f", i, a.x, a.z, a.radius);
    };
    // Il Ponte di Mezzo: un rettangolo lungo il ponte, chiuso ai due capi.
    Arena bridge;
    const P2 south(1.3f, -44.4f), north(32.7f, 23.5f);
    const P2 mid = (south + north) * 0.5f, f = norm2(north - south), side(f.z, -f.x);
    bridge.x = mid.x;
    bridge.z = mid.z;
    bridge.hx = 9.0f;   // tutta la larghezza: rasente al parapetto non si passa oltre
    bridge.hz = len2(north - south) * 0.5f - 2.0f;
    bridge.yaw = std::atan2(f.x, f.z);
    bridge.radius = bridge.hz;
    bridge.boss = K_CAMPIONE;
    bridge.group = w.newGroup(false);
    for (float s : {-1.0f, 1.0f}) {
        const P2 c = mid + f * (s * (bridge.hz + 1.2f));
        w.addWall(c - side * 9.0f, c + side * 9.0f, 9.0f, false, bridge.group);
        w.fog.push_back({c - side * 8.0f, c + side * 8.0f, bridge.group});
    }
    bridge.bossX = mid.x + f.x * 9.0f;
    bridge.bossZ = mid.z + f.z * 9.0f;
    bridge.bossYaw = bridge.yaw + PI;
    w.arenas[0] = bridge;
    circle(1, K_LAVANDAIA, {-694, -353}, 16.0f);   // la Lavandaia, a San Paolo a Ripa
    circle(2, K_CAPITANO, {-915, -215}, 17.0f);   // il Capitano di Mezzogiorno, in Cittadella
    circle(3, K_CONTE, {-120, 372}, 19.0f);       // il Conte, in Piazza dei Cavalieri
    circle(4, K_PENDENTE, {-436, 748}, 18.0f);    // il Pendente, ai piedi della Torre
    for (int i = 1; i < kArenas; i++) {
        Arena& a = w.arenas[i];
        a.bossX = a.x;
        a.bossZ = a.z + 4.0f;
        a.bossYaw = PI;
    }
    w.arenas[1].bossYaw = PI * 0.5f;
    w.arenas[1].bossX = w.arenas[1].x - 4.0f;
    w.arenas[1].bossZ = w.arenas[1].z;
}

// Gli altri ponti restano chiusi dalla nebbia finche il Campione tiene il suo.
void closeBridges(World& w) {
    w.bridgeGroup = w.newGroup(true);
    for (const MapRoad& road : w.map.roads) {
        if (!road.bridge || road.name.find("Ponte di Mezzo") != std::string::npos) continue;
        for (size_t i = 0; i + 1 < road.pts.size(); i++) {
            const P2 a = road.pts[i], b = road.pts[i + 1], dir = norm2(b - a), side(dir.z, -dir.x);
            const float l = len2(b - a);
            bool wet = w.map.inWater(a);
            for (float u = 1.0f; u < l; u += 1.0f) {
                const bool now = w.map.inWater(a + dir * u);
                if (now != wet) {   // un capo del ponte
                    const P2 c = a + dir * (u + (now ? -1.0f : 1.0f));
                    const float half = road.width * 0.5f + 0.6f;
                    w.addWall(c - side * half, c + side * half, 30.0f, false, w.bridgeGroup);
                    w.fog.push_back({c - side * half, c + side * half, w.bridgeGroup});
                }
                wet = now;
            }
        }
    }
}

void placeLanterns(World& w) {
    static const struct {
        float x, z, yaw;
        const char* name;
    } spots[] = {
        {-152, -28, 1.57f, "Palazzo Blu"},           {-28, -66, 0.68f, "Logge di Banchi"},
        {42, 40, 0.0f, "Ponte di Mezzo, riva nord"}, {52, 126, -0.2f, "Borgo Stretto"},
        {14, 96, 0.0f, "Piazza delle Vettovaglie"},  {-92, 345, -0.73f, "Piazza dei Cavalieri"},
        {-424, 140, 0.0f, "Via Santa Maria"},        {-440, 712, 0.45f, "Piazza dei Miracoli"},
        {-378, -70, -1.57f, "Santa Maria della Spina"}, {-655, -335, -1.57f, "San Paolo a Ripa"},
        {-868, -225, -1.57f, "Cittadella"},          {440, -395, 1.57f, "Giardino Scotto"},
    };
    for (const auto& s : spots) {
        const Vec3 p = w.openSpot({s.x, s.z}, 2.2f);
        w.lanterns.push_back({p, s.name, s.yaw});
        w.addCircle(p.x, p.z, 0.35f, 2.0f, false);
    }
    w.indexColliders();
}

void placeEnemies(World& w) {
    Rng r(2117);
    auto kindFor = [&](const Vec3& p) {
        const float k = r.f();
        switch (regionAt(p)) {
        case 0: return k < 0.72f ? K_HOLLOW : K_MONK;
        case 1: return k < 0.50f ? K_HOLLOW : k < 0.80f ? K_KNIGHT : K_BRUTE;
        case 2: return k < 0.45f ? K_KNIGHT : k < 0.75f ? K_BRUTE : K_MONK;
        default: return k < 0.45f ? K_HOLLOW : k < 0.70f ? K_MONK : k < 0.85f ? K_BRUTE : K_KNIGHT;
        }
    };
    auto farFromAll = [&](const Vec3& p) {
        for (const Lantern& l : w.lanterns)
            if (distXZ(l.pos, p) < 22.0f) return false;
        for (int i = 0; i < kArenas; i++)
            if (w.arenas[i].contains(p, -9.0f)) return false;
        for (const Spawn& s : w.spawns)
            if (distXZ({s.x, 0, s.z}, p) < 11.0f) return false;
        return distXZ(w.lanterns[0].pos, p) > 34.0f;
    };
    static const std::vector<P2> routes[] = {
        {{-152, -28}, {-30, -60}},
        {{42, 40}, {52, 126}, {40, 210}, {-30, 330}, {-92, 345}},
        {{-140, 372}, {-300, 300}, {-386, 243}, {-424, 140}},
        {{-386, 243}, {-365, 420}, {-380, 640}, {-440, 712}},
        {{-30, -66}, {-200, -30}, {-378, -70}, {-520, -170}, {-655, -335}},
        {{-655, -335}, {-760, -330}, {-868, -225}},
        {{42, 40}, {14, 96}, {-60, 150}},
        {{-10, -90}, {-70, -230}, {120, -130}, {300, -210}, {440, -395}},
    };
    for (const auto& route : routes) {
        float carry = 24.0f;
        for (size_t i = 0; i + 1 < route.size(); i++) {
            const std::vector<P2> way = w.map.path(route[i], route[i + 1]);
            for (size_t k = 0; k + 1 < way.size(); k++) {
                const P2 a = way[k], b = way[k + 1];
                const float l = len2(b - a);
                for (; carry < l; carry += r.range(34.0f, 56.0f)) {
                    const P2 at_ = a + norm2(b - a) * carry;
                    const int group = r.f() < 0.28f ? 2 : 1;
                    for (int n = 0; n < group; n++) {
                        const Vec3 p = w.openSpot(at_ + P2(r.range(-3.5f, 3.5f), r.range(-3.5f, 3.5f)), 0.9f, 6.0f);
                        // L'ultimo tratto di un percorso va dritto alla meta, anche attraverso un muro: li niente nemici.
                        if (w.freeAt(p, 0.7f) && w.clearLine(a, at_) && w.clearLine(at_, P2(p)) && farFromAll(p)) w.spawns.push_back({kindFor(p), p.x, p.z, yawOf({a.x - b.x, 0, a.z - b.z})});
                    }
                }
                carry -= l;
            }
        }
    }
    logf("%zu nemici lungo le strade", w.spawns.size());
}

void placeStory(World& w) {
    static const float notes[NT_COUNT][3] = {
        {-166, -27, NT_REGISTRO}, {-18, -72, NT_VOLANTINO}, {-880, -218, NT_VERBALE},  {10, 112, NT_DISEGNO},
        {-60, -30, NT_KINZICA},   {50, 150, NT_MARTA},      {-146, 398, NT_LAPIDE},    {-152, 388, NT_TACCHE},
        {-388, 250, NT_TACCUINO}, {-420, 716, NT_LETTERA},
    };
    for (const auto& n : notes) w.notes.push_back({w.openSpot({n[0], n[1]}, 0.7f), (int)n[2]});
    w.galileoSpot[1] = w.openSpot({-100, 338}, 0.8f);
    w.galileoSpot[2] = w.openSpot({-428, 718}, 0.8f);
    w.kinzicaSpot = w.openSpot({-38, -68}, 2.2f);   // spazio attorno: ci si combatte e ci si parla
    w.adaSpot = w.openSpot({4, 106}, 0.8f);
    w.brunoSpot = w.openSpot({-290, -36}, 0.8f);
    w.tommasoSpot = w.openSpot({455, -420}, 0.8f);
    const P2 lumini[4] = {{-240, -30}, {-398, -74}, {210, -172}, {10, 70}};
    for (int i = 0; i < 4; i++) w.brunoLights[i] = w.openSpot(lumini[i], 0.7f);
    const P2 ghosts[4] = {{-70, -30}, {46, 172}, {-388, 232}, {-430, 700}};
    for (int i = 0; i < 4; i++) w.ghostSpots[i] = w.openSpot(ghosts[i], 0.7f);
    w.start = w.lanterns[0].pos;
    w.galileoSpot[0] = w.openSpot(P2(w.start) + P2(3.2f, 1.4f), 0.8f);   // accanto a chi si risveglia
    w.startYaw = PI * 0.5f;
    w.wreck = w.openSpot(P2(w.start) + P2(9.0f, -1.0f), 2.6f);
    w.addCircle(w.wreck.x, w.wreck.z, 2.3f, 1.6f, false);
    w.placeLab();
    w.towerBase = {-408.0f, 0, 779.0f};
    w.bellPos = {-409.5f, 0, 766.0f};

    // Barili e giare lungo le strade: si possono fracassare o usare come gradino.
    Rng r(88);
    for (size_t i = 0; i < w.spawns.size(); i += 3) {
        const Vec3 p = w.openSpot(P2(w.spawns[i].x + r.range(-5, 5), w.spawns[i].z + r.range(-5, 5)), 0.6f, 8.0f);
        if (!w.freeAt(p, 0.5f)) continue;
        w.props.push_back({p, w.addCircle(p.x, p.z, 0.38f, 1.0f, false), r.f() < 0.5f ? 0 : 1});
    }

    w.places = {{"Lungarno Gambacorti", {-130, -28}, 130, 0},  {"Logge di Banchi", {-24, -76}, 38, 0},
                {"Ponte di Mezzo", {17, -10}, 40, 0},          {"Borgo Stretto", {48, 150}, 80, 1},
                {"Piazza delle Vettovaglie", {8, 108}, 34, 1}, {"Lungarno Pacinotti", {-270, 4}, 140, 1},
                {"Santa Maria della Spina", {-405, -87}, 60, 3}, {"San Paolo a Ripa", {-680, -345}, 90, 3},
                {"La Cittadella", {-895, -225}, 100, 3},       {"Piazza dei Cavalieri", {-110, 385}, 70, 1},
                {"Via Santa Maria", {-400, 270}, 190, 1},      {"Piazza dei Miracoli", {-470, 800}, 190, 2},
                {"Giardino Scotto", {470, -440}, 90, 0},       {"Corso Italia", {-85, -250}, 120, 0}};
}

}  // namespace

void World::build() {
    colliders.clear();
    walls.clear();
    groupOn.clear();
    fog.clear();
    lanterns.clear();
    spawns.clear();
    lights.clear();
    chunks.clear();
    grass.clear();
    banners.clear();
    props.clear();
    statues.clear();
    crowd.clear();
    seats.clear();
    rails.clear();
    notes.clear();
    porticoes.clear();
    closures.clear();
    tower.clear();
    fallen.clear();
    if (!map.load(findAssets() + L"\\map\\pisa.txt")) {
        logf("Senza la mappa di Pisa il mondo resta vuoto");
        return;
    }
    CityBuilder b(*this);
    buildModules(b);
    buildCity(b);
    map.setBarriers(closures);
    indexColliders();
    placeArenas(*this);
    closeBridges(*this);
    indexColliders();
    placeLanterns(*this);
    placeEnemies(*this);
    placeStory(*this);
    buildLandmarks(b);
    indexColliders();
    buildStreetLife(b);
    indexColliders();   // la gente deve vedere panchine, tavolini e bidoni
    placeCrowd(b);
    b.finish();
    indexColliders();

    size_t perLod[3] = {}, perMat[MAT_COUNT] = {};
    for (const StaticChunk& c : chunks) {
        perLod[c.lod] += c.mesh.v.size();
        perMat[c.mat.id] += c.mesh.v.size();
    }
    logf("Vertici per livello: sempre %zu, vicino %zu, lontano %zu", perLod[0], perLod[1], perLod[2]);
    for (int m = 0; m < MAT_COUNT; m++)
        if (perMat[m] > 100000) logf("    materiale %d: %zu vertici", m, perMat[m]);

    size_t vertices = 0, indices = 0;
    for (const StaticChunk& c : chunks) {
        vertices += c.mesh.v.size();
        indices += c.mesh.i.size();
    }
    logf("Geometria statica: %zu vertici, %zu triangoli, %.0f MB, %zu pezzi ripetuti, %zu ciuffi d'erba, %zu muri, %zu luci",
         vertices, indices / 3, (vertices * sizeof(Vertex) + indices * sizeof(uint32_t)) / 1048576.0, copies.size(), grass.size(),
         walls.size(), lights.size());
}
