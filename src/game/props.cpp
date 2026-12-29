// La vita di strada: fiori alle finestre, edera, manifesti, insegne, panni stesi, festoni, lumini appesi e gli
// oggetti a terra. Si piazza per ultima, cosi non ingombra lumini, persone, arene e ricordi.
// Regola: o sta sopra i 2,2 m, o e piatto sul muro, o ha la sua collisione ed e appoggiato alla parete.
#include "city.h"

namespace {

class Dresser {
public:
    explicit Dresser(CityBuilder& builder) : b(builder), w(builder.w) {
        for (int i = 0; i < (int)b.fronts.size(); i++) {
            const Front& f = b.fronts[i];
            const P2 end = f.a + f.dir * f.len;
            for (int x = cell(minf(f.a.x, end.x)); x <= cell(maxf(f.a.x, end.x)); x++)
                for (int z = cell(minf(f.a.z, end.z)); z <= cell(maxf(f.a.z, end.z)); z++) grid[key(x, z)].push_back(i);
        }
        // I posti dove si parla, si combatte o si ricorda: niente fra i piedi e davanti alle inquadrature.
        auto keep = [&](const P2& p, float r) { clear.push_back({p, r}); };
        for (const Arena& a : w.arenas) keep({a.x, a.z}, a.radius + 4.0f);
        for (const Lantern& l : w.lanterns) keep(P2(l.pos), 5.0f);
        for (const Vec3& p : w.galileoSpot) keep(P2(p), 6.0f);
        for (const Vec3& p : {w.kinzicaSpot, w.adaSpot, w.brunoSpot, w.tommasoSpot, w.labElia, w.labGhelardi}) keep(P2(p), 6.0f);
        keep(P2(w.start), 10.0f);
        keep(P2(w.wreck), 10.0f);
        for (const NoteSpot& n : w.notes) keep(P2(n.pos), 3.0f);
        for (int id = 1; id < MEM_COUNT; id++) {
            const MemoryDef& m = memoryDef(id);
            keep(m.start, 4.0f);
            for (const Folk& f : m.folk) keep(f.pos, 2.5f);
            for (const P2& p : m.stalls) keep(p, 3.0f);
            P2 from = m.start;
            for (const Beat& beat : m.beats) {   // la strada che si fa insieme a Nina
                const int steps = 1 + (int)(len2(beat.spot - from) / 2.0f);
                for (int i = 1; i <= steps; i++) keep(from + (beat.spot - from) * ((float)i / steps), 3.0f);
                from = beat.spot;
            }
        }
        for (const Spawn& s : w.spawns) spawns.push_back({s.x, s.z});
    }

    void facades() {
        static const Vec3 petals[5] = {{0.85f, 0.06f, 0.08f}, {0.95f, 0.35f, 0.55f}, {0.95f, 0.93f, 0.88f}, {1.0f, 0.75f, 0.05f}, {0.50f, 0.18f, 0.70f}};
        static const Vec3 paper[4] = {{1.0f, 1.0f, 1.0f}, {1.0f, 0.90f, 0.62f}, {0.80f, 0.92f, 1.0f}, {1.0f, 0.78f, 0.74f}};
        static const Vec3 boards[4] = {{0.45f, 0.08f, 0.06f}, {0.07f, 0.20f, 0.13f}, {0.08f, 0.12f, 0.30f}, {0.35f, 0.22f, 0.10f}};
        for (const Front& f : b.fronts) {
            if (!b.playable(f.a, 2) || f.len < 1.2f) continue;
            const float yaw = std::atan2(f.n.x, f.n.z);
            auto at = [&](float u, float y) { return (f.a + f.dir * u).at(y); };
            b.place(f.a);
            for (const Front::Hole& h : f.holes) {
                const float uc = (h.u0 + h.u1) * 0.5f;
                if (h.type == OP_WINDOW && h.row >= 1 && !f.lungarno && rng.f() < 0.17f) {
                    const Vec3 scale(minf((h.u1 - h.u0) * 0.98f, 1.15f), 1, 1);
                    b.copy(MOD_FLOWERBOX, at(uc, h.v0), yaw, scale);
                    b.copy(MOD_FLOWERS, at(uc, h.v0), yaw, scale, petals[rng.irange(0, 4)]);
                }
                if (h.type == OP_SHOP && rng.f() < 0.55f && h.u1 + 0.3f < f.len)
                    b.copy(MOD_HANGING_SIGN, at(h.u1 + 0.22f, 2.75f), yaw, {1, 1, 1}, boards[rng.irange(0, 3)]);
            }
            // Tratti di muro pieno: al pianterreno per i manifesti, dall'alto per l'edera.
            auto bare = [&](float u, float half, bool ground) {
                if (u - half < 0.15f || u + half > f.len - 0.15f) return false;
                for (const Front::Hole& h : f.holes)
                {
                    const bool relevant = (h.row == 0) == ground || (!ground && h.v1 > f.height - 4.2f);   // l'edera scende fino li
                    if (relevant && u + half > h.u0 - 0.12f && u - half < h.u1 + 0.12f) return false;
                }
                return true;
            };
            if (f.height > 6.5f && f.len > 3.0f && rng.f() < 0.13f)
                for (int tries = 0; tries < 8; tries++) {
                    const float u = rng.range(0.3f, f.len - 0.3f);
                    if (!bare(u, 0.55f, false)) continue;
                    b.copy(MOD_IVY, at(u, f.height - 0.25f), yaw, {rng.range(0.85f, 1.35f), rng.range(0.8f, 1.5f), 1});
                    break;
                }
            if (rng.f() < 0.30f)
                for (int tries = 0; tries < 8; tries++) {
                    const float u = rng.range(0.6f, maxf(0.61f, f.len - 0.6f));
                    if (rng.f() < 0.25f && bare(u, 1.2f, true)) {
                        b.copy(MOD_POSTER_WIDE, at(u, 2.05f), yaw, {1, 1, 1});
                        break;
                    }
                    if (!bare(u, 0.40f, true)) continue;
                    b.copy(MOD_POSTER, at(u, 1.55f), yaw, {1, 1, 1}, paper[rng.irange(0, 3)]);
                    if (rng.f() < 0.4f && bare(u + 0.82f, 0.40f, true)) b.copy(MOD_POSTER, at(u + 0.82f, 1.52f), yaw, {1, 1, 1}, paper[rng.irange(0, 3)]);
                    break;
                }
        }
    }

    void overhead() {
        static const Vec3 cloth[6] = {{0.92f, 0.92f, 0.90f}, {0.22f, 0.40f, 0.75f}, {0.75f, 0.16f, 0.14f}, {0.95f, 0.75f, 0.18f}, {0.35f, 0.62f, 0.42f}, {0.92f, 0.55f, 0.62f}};
        std::unordered_set<long long> used;
        for (const MapRoad& road : w.map.roads) {
            if (road.cls < 2 || road.bridge) continue;
            for (size_t i = 0; i + 1 < road.pts.size(); i++) {
                const P2 from = road.pts[i], to = road.pts[i + 1];
                const float length = len2(to - from);
                const P2 dir = norm2(to - from), side(dir.z, -dir.x);
                for (float u = 1.5f; u < length; u += 4.0f) {
                    const P2 p = from + dir * u;
                    if (!b.playable(p)) continue;
                    float l, r, hl, hr;
                    if (!ray(p, side, 9.0f, l, &hl) || !ray(p, side * -1.0f, 9.0f, r, &hr)) continue;
                    const float width = l + r, top = minf(hl, hr);
                    if (width < 2.6f || width > 11.0f || top < 6.0f) continue;
                    const long long spot = key((int)std::floor(p.x / 8.0f), (int)std::floor(p.z / 8.0f));
                    if (!used.insert(spot).second || rng.f() < 0.35f) continue;
                    const P2 a = p + side * (l - 0.02f), c = p - side * (r - 0.02f), across = norm2(c - a);
                    const float y = clampf(top - 0.9f - rng.range(0, 1.2f), 5.0f, 7.2f), yaw = std::atan2(-across.z, across.x);
                    const float span = len2(c - a);
                    b.place(p);
                    b.copy(MOD_ROPE, ((a + c) * 0.5f).at(y), yaw, {span, 1, 1});
                    auto hang = [&](float t) {   // il punto della corda, che pende al centro
                        const float x = t - 0.5f;
                        return (a + across * (t * span)).at(y - 0.25f * (1 - 4 * x * x));
                    };
                    const float pick = rng.f();
                    if (width < 7.0f && pick < 0.55f) {   // panni stesi
                        for (float s = rng.range(0.35f, 0.8f); s < span - 0.45f; s += rng.range(0.75f, 1.25f)) {
                            const float kind = rng.f();
                            const ModuleId id = kind < 0.45f ? MOD_SHIRT : kind < 0.72f ? MOD_TROUSERS : MOD_SHEET;
                            b.copy(id, hang(s / span), yaw, {1, 1, 1}, cloth[rng.irange(0, 5)]);
                        }
                    } else if (pick < 0.80f) {   // bandierine bianche e rosse
                        int k = 0;
                        for (float s = 0.3f; s < span - 0.15f; s += 0.34f, k++)
                            b.copy(MOD_PENNANT, hang(s / span), yaw, {1, 1, 1}, (k & 1) ? Vec3(0.94f, 0.92f, 0.86f) : Vec3(0.80f, 0.07f, 0.07f));
                    } else {                     // i lumini della Luminara, appesi
                        for (float s = 0.3f; s < span - 0.15f; s += 0.55f) b.copy(MOD_BULB, hang(s / span), yaw, {1, 1, 1}, {1.0f, 0.86f, 0.55f}, 4.0f);
                    }
                }
            }
        }
    }

    void ground() {
        static const Vec3 bikes[5] = {{0.70f, 0.08f, 0.06f}, {0.08f, 0.25f, 0.55f}, {0.10f, 0.40f, 0.28f}, {0.90f, 0.70f, 0.12f}, {0.10f, 0.10f, 0.11f}};
        struct Kit { ModuleId id; float halfW, depth; };
        for (const Front& f : b.fronts) {
            if (f.len < 3.2f || !b.playable(f.a, -3)) continue;
            const float yaw = std::atan2(f.n.x, f.n.z);
            for (float u = rng.range(1.6f, 12.0f); u < f.len - 1.6f; u += rng.range(8.0f, 18.0f)) {
                const P2 foot = f.a + f.dir * u;
                float across = 30.0f, h = 0;
                if (!ray(foot + f.n * 0.15f, f.n, 30.0f, across, &h)) across = 30.0f;
                if (across < 3.6f) continue;   // nei vicoli stretti si passa e basta
                const float pick = rng.f();
                Kit kit = pick < 0.34f ? Kit{MOD_POT, 0.30f, 0.52f} : pick < 0.54f ? Kit{MOD_BIKE, 0.90f, 0.40f}
                        : pick < 0.72f ? Kit{MOD_SEAT, 0.88f, 0.52f} : pick < 0.82f ? Kit{MOD_CASK, 0.33f, 0.64f}
                        : pick < 0.92f ? Kit{MOD_BIN, 0.28f, 0.54f} : Kit{MOD_CRATES, 0.68f, 0.48f};
                if (across < 5.5f && (kit.id == MOD_SEAT || kit.id == MOD_BIKE || kit.id == MOD_CRATES)) kit = {MOD_POT, 0.30f, 0.52f};
                bool door = false, shop = false;
                for (const Front::Hole& o : f.holes) {
                    if (o.row != 0 || u + kit.halfW + 0.15f < o.u0 || u - kit.halfW - 0.15f > o.u1) continue;
                    if (o.type == OP_DOOR) door = true;
                    if (o.type == OP_SHOP) shop = true;
                }
                if (door) continue;
                if (shop) {   // davanti alle botteghe: un tavolino dove c'e posto, se no la merce
                    if (across >= 8.0f && rng.f() < 0.6f) kit = {MOD_CAFE, 0.95f, 1.90f};
                    else if (rng.f() < 0.4f) kit = {MOD_CRATES, 0.68f, 0.48f};
                    else continue;
                }
                if (u < kit.halfW + 1.0f || u > f.len - kit.halfW - 1.0f) continue;   // niente fessure negli angoli
                const float out = kit.depth * 0.5f + 0.02f;
                const P2 p = foot + f.n * out;
                if (!fits(p, f, kit.halfW, kit.depth)) continue;
                placed.push_back(p);
                b.place(p);
                const Vec3 tint = kit.id == MOD_BIKE ? bikes[rng.irange(0, 4)] : Vec3(1, 1, 1);
                b.copy(kit.id, p.at(0), yaw, {1, 1, 1}, tint);
                if (kit.id == MOD_CAFE) w.addCircle(p.x, p.z, 0.92f, 1.0f, false);
                else w.addBox(p.x, p.z, kit.halfW, kit.depth * 0.5f, yaw, 1.0f, false);
                // Le due sedie del tavolino si guardano; sulla panchina si sta rivolti alla via.
                const Vec3 right = yawRight(yaw);
                if (kit.id == MOD_CAFE)
                    for (float side : {-1.0f, 1.0f}) w.seats.push_back({p.at(0.50f) + right * (side * 0.62f), yawOf(right * -side), true});
                if (kit.id == MOD_SEAT)
                    for (float side : {-1.0f, 1.0f}) w.seats.push_back({p.at(0.50f) + right * (side * 0.40f) + yawDir(yaw) * 0.02f, yaw, false});
            }
        }
        logf("Oggetti a terra: %zu", placed.size());
    }

private:
    CityBuilder& b;
    World& w;
    Rng rng{9090};
    std::unordered_map<long long, std::vector<int>> grid;
    std::vector<std::pair<P2, float>> clear;
    std::vector<P2> spawns, placed;

    static int cell(float v) { return (int)std::floor(v / 16.0f); }
    static long long key(int x, int z) { return (long long)x * 100000LL + z; }

    // La facciata piu vicina davanti a 'o' guardando verso 'd' (deve guardare verso di noi).
    bool ray(const P2& o, const P2& d, float reach, float& dist, float* height) const {
        dist = reach;
        bool found = false;
        const P2 end = o + d * reach;
        for (int x = cell(minf(o.x, end.x)); x <= cell(maxf(o.x, end.x)); x++)
            for (int z = cell(minf(o.z, end.z)); z <= cell(maxf(o.z, end.z)); z++) {
                const auto it = grid.find(key(x, z));
                if (it == grid.end()) continue;
                for (int i : it->second) {
                    const Front& f = b.fronts[i];
                    if (d.x * f.n.x + d.z * f.n.z > -0.6f) continue;
                    const P2 e = f.dir * f.len, r = f.a - o;
                    const float den = d.x * e.z - d.z * e.x;
                    if (std::fabs(den) < 1e-5f) continue;
                    const float t = (r.x * e.z - r.z * e.x) / den, s = (r.x * d.z - r.z * d.x) / den;
                    if (t < 0.05f || t >= dist || s < 0 || s > 1) continue;
                    dist = t;
                    *height = f.height;
                    found = true;
                }
            }
        return found;
    }

    bool fits(const P2& p, const Front& f, float halfW, float depth) const {
        for (const auto& c : clear)
            if (len2(p - c.first) < c.second + halfW) return false;
        for (const P2& s : spawns)
            if (len2(p - s) < 2.0f + halfW) return false;
        for (const P2& q : placed)
            if (len2(p - q) < 2.4f + halfW) return false;
        const MapRoad* road = nullptr;
        const float d = w.map.roadDistance(p, nullptr, &road);
        if (road && d < 1.3f + depth * 0.5f) return false;   // non in mezzo alla via
        for (float s : {-1.0f, 0.0f, 1.0f})
            for (float o : {0.0f, 1.0f}) {
                const P2 q = p + f.dir * (s * (halfW + 0.15f)) + f.n * (o * (depth * 0.5f + 0.25f));
                if (w.map.buildingAt(q) >= 0 || (w.map.inWater(q) && !w.map.onBridge(q, -0.3f)) || w.solidAt(q.at(0.5f), 0.04f, false))
                    return false;
            }
        return true;
    }
};

}  // namespace

void buildStreetLife(CityBuilder& b) {
    Dresser d(b);
    d.facades();
    d.overhead();
    d.ground();
}
