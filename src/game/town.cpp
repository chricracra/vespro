// La citta generica, dalla mappa: suolo e strade, Arno, ponti, mura, edifici, alberi e arredo urbano.
#include <algorithm>
#include <unordered_set>
#include "city.h"

namespace {

// Intonaci e persiane dei palazzi pisani.
const Vec3 kTwPlaster[9] = {{0.82f, 0.62f, 0.34f}, {0.80f, 0.46f, 0.36f}, {0.88f, 0.78f, 0.57f}, {0.70f, 0.33f, 0.21f},
                          {0.86f, 0.70f, 0.38f}, {0.74f, 0.72f, 0.62f}, {0.86f, 0.58f, 0.38f}, {0.90f, 0.84f, 0.70f},
                          {0.76f, 0.52f, 0.30f}};
const Vec3 kTwShutter[4] = {{0.19f, 0.34f, 0.22f}, {0.40f, 0.24f, 0.13f}, {0.14f, 0.24f, 0.18f}, {0.43f, 0.45f, 0.44f}};
const Vec3 kTwAwning[4] = {{0.58f, 0.12f, 0.09f}, {0.11f, 0.29f, 0.20f}, {0.76f, 0.66f, 0.44f}, {0.13f, 0.17f, 0.31f}};
const Vec3 kTwMarble(0.86f, 0.83f, 0.76f), kTwStone(0.72f, 0.68f, 0.61f), kTwGlass(0.17f, 0.21f, 0.28f), kTwFarGlass(0.13f, 0.14f, 0.18f);
const Vec3 kTwWarm(1.0f, 0.60f, 0.26f), kTwCandle(1.0f, 0.66f, 0.28f), kTwRoofTint(0.92f, 0.82f, 0.74f);

constexpr float kWater = -3.2f;
constexpr float kGround = 3.9f;   // altezza del pianterreno
constexpr float kPortico = 2.2f;

float buildingHeight(const MapBuilding& b, int index) {
    Rng r((uint32_t)index * 2654435761u + 17u);
    r.f();
    if (b.height > 2.0f) return clampf(b.height, 3.0f, 58.0f);
    if (b.levels >= 1.0f) return 4.35f + (b.levels - 1.0f) * 3.3f;
    if (b.kind == 3) return r.range(2.8f, 3.5f);
    if (b.kind == 1) return r.range(10.5f, 15.0f);
    if (b.kind == 2) return r.range(18.0f, 28.0f);
    if (std::fabs(ringArea(b.ring)) < 45.0f) return r.range(3.8f, 7.6f);
    const float p = r.f();
    return (p < 0.18f ? 7.65f : p < 0.66f ? 10.95f : p < 0.93f ? 14.25f : 17.55f) + r.range(-0.3f, 0.45f);
}

// Le famiglie di case (vedi facades.inl).
enum Family { FAM_POPOLARE, FAM_MEDIEVALE, FAM_RINASCIMENTO, FAM_SIGNORILE };

struct Style {
    int family = FAM_POPOLARE, pediment = 0;   // timpani: 0 niente, 1 a triangolo, 2 ad arco, 3 alternati
    bool arches = false, bifore = false, gelosie = false, rustic = false, longBalcony = false;
    bool fixed = false;                         // colore deciso (il Palazzo Blu)
    Vec3 trim = Vec3(1, 1, 1);                  // tinta di cornici e riquadri
    int mat = MAT_PLASTER, groundMat = MAT_PLASTER;
    Vec3 wall, ground, shutter, awning;
    float height = 10, ground_ = kGround, floorH = 3.3f, bay = 2.7f;
    int floors = 2;
    bool arched = false, shutters = true;
};

enum OpeningType { OP_WINDOW, OP_FRENCH, OP_DOOR, OP_SHOP, OP_SMALL, OP_TALL, OP_SLIT };
struct Opening {
    float u0, u1, v0, v1;
    int type, row;
    bool lit, closed, open, awning, lantern;
};

struct Edge {
    P2 a, b, dir, n;   // n: verso l'esterno
    float len;
    bool facing = false, lungarno = false, commercial = false, portico = false, yard = false;
    Vec3 at(float u, float y, float depth = 0) const { return (a + dir * u - n * depth).at(y); }
    float yaw() const { return std::atan2(n.x, n.z); }
};

typedef std::vector<std::pair<float, float>> Gaps;   // tratti di un lato dove si apre un voltone

// Dove le strade dei voltoni attraversano il lato.
void findGaps(const Edge& e, const std::vector<Passage>& pass, Gaps& out) {
    out.clear();
    for (const Passage& p : pass) {
        const float L = len2(p.b - p.a);
        if (L < 0.05f) continue;
        const P2 d = norm2(p.b - p.a), r = p.a - e.a;
        const float den = cross2(e.dir, d);
        if (std::fabs(den) < 0.3f) continue;
        const float u = cross2(r, d) / den, t = cross2(r, e.dir) / den;
        if (t < -0.2f || t > L + 0.2f) continue;
        const float w = minf(p.half / std::fabs(den), p.half * 1.6f);
        const float u0 = maxf(0.0f, u - w), u1 = minf(e.len, u + w);
        if (u1 - u0 > 0.3f) out.push_back({u0, u1});
    }
    std::sort(out.begin(), out.end());
    for (size_t i = 0; i + 1 < out.size();) {
        if (out[i + 1].first <= out[i].second + 0.3f) {
            out[i].second = maxf(out[i].second, out[i + 1].second);
            out.erase(out.begin() + i + 1);
        } else {
            i++;
        }
    }
}

bool inGaps(const Gaps& gaps, float u0, float u1) {
    for (const auto& g : gaps)
        if (u0 < g.second && u1 > g.first) return true;
    return false;
}

Edge makeEdge(const P2& a, const P2& b) {
    Edge e;
    e.a = a;
    e.b = b;
    e.len = len2(b - a);
    e.dir = norm2(b - a);
    e.n = {e.dir.z, -e.dir.x};
    return e;
}

// La via con quel nome passa davanti a questo lato, piu o meno parallela e senza case in mezzo?
bool facesStreet(const Map& map, const P2& p, const P2& q, const Edge& e, const char* name) {
    P2 on, along;
    if (map.streetDistance(q, name, 6.0f, &on, &along) > 6.0f) return false;
    if (std::fabs(dot2(e.dir, along)) <= 0.75f || dot2(on - p, e.n) <= -1.0f) return false;
    const float d = len2(on - q);
    for (float s = 1.0f; s < d - 1.0f; s += 1.0f)
        if (map.buildingAt(q + norm2(on - q) * s) >= 0) return false;
    return true;
}

// Che cosa guarda un lato: una via, il fiume, una piazza, oppure un cortile o il muro del vicino.
void classify(const Map& map, Edge& e) {
    if (e.len < 1.8f) return;
    for (float t : {0.5f, 0.2f, 0.8f}) {
        const P2 p = e.a + e.dir * (e.len * t) + e.n * 0.9f;
        if (map.buildingAt(p) >= 0) continue;
        const P2 q = p + e.n * 1.0f;
        P2 near_;
        const MapRoad* road = nullptr;
        const float d = map.roadDistance(q, &near_, &road);
        if (d < 28.0f && road) {
            // La strada deve stare davanti, non dietro l'angolo ne oltre un'altra casa.
            bool open = dot2(near_ - p, e.n) > -1.0f;
            for (float s = 2.0f; open && s < d - 1.0f; s += 2.0f) open = map.buildingAt(q + norm2(near_ - q) * s) < 0;
            if (open) {
                e.facing = true;
                if (road->name.find("Lungarno") != std::string::npos) e.lungarno = true;
                if (road->name == "Borgo Stretto" || road->name == "Corso Italia" || road->name == "Borgo Largo") e.commercial = true;
                // Il portico e di Borgo Stretto anche quando la via piu vicina e un sentiero senza nome.
                if (e.len > 3.0f && facesStreet(map, p, q, e, "Borgo Stretto")) e.portico = e.commercial = true;
            }
        }
        if (!e.facing)
            for (const MapPoly& s : map.squares)
                if (s.contains(q)) e.facing = true;
        if (!e.facing && map.inWater(p + e.n * 14.0f)) e.facing = e.lungarno = true;
        // La strada piu vicina puo essere un marciapiede senza nome: conta il fiume di fronte, senza case in mezzo.
        for (float d = 8.0f; e.facing && !e.lungarno && d <= 36.0f; d += 4.0f) {
            if (map.buildingAt(p + e.n * d) >= 0) break;
            e.lungarno = map.inWater(p + e.n * d);
        }
        if (e.facing) return;
    }
    // Un cortile o uno slargo senza strada: si vede lo stesso, e vuole finestre vere.
    for (float t : {0.5f, 0.2f, 0.8f}) {
        const P2 p = e.a + e.dir * (e.len * t);
        for (float s = 0.9f; s < 8.0f; s += 1.0f)
            if (map.buildingAt(p + e.n * s) >= 0) return;
    }
    e.facing = e.yard = true;
}

#include "facades.inl"

struct Town {
    CityBuilder& b;
    World& w;
    const Map& map;
    std::vector<float> height;
    std::unordered_set<long long> lampCells;
    std::vector<Passage> arcades;   // i camminamenti sotto i portici: le altre case li lasciano passare

    explicit Town(CityBuilder& builder) : b(builder), w(builder.w), map(builder.w.map) {
        height.resize(map.buildings.size());
        for (size_t i = 0; i < height.size(); i++) {
            const float palace = palaceHeight(map.buildings[i]);
            height[i] = palace > 0 ? palace : buildingHeight(map.buildings[i], (int)i);
        }
    }

    // ------------------------------------------------------------ Edifici
    Style style(const MapBuilding& m, int index, Rng& r) const {
        Style s;
        s.height = height[index];
        s.wall = kTwPlaster[r.irange(0, 8)] * r.range(0.90f, 1.07f);
        s.shutter = kTwShutter[r.irange(0, 3)];
        s.awning = kTwAwning[r.irange(0, 3)];
        s.bay = r.range(2.55f, 3.15f);
        s.arched = r.f() < 0.22f;
        const float pick = r.f();
        if (pick < 0.07f) {   // casa di mattoni a vista
            s.mat = MAT_BRICK;
            s.wall = Vec3(1.0f, 0.97f, 0.93f) * r.range(0.9f, 1.1f);
        } else if (pick < 0.11f) {
            s.mat = MAT_COURT_WALL;
            s.wall = {0.82f, 0.76f, 0.66f};
        }
        s.groundMat = s.mat;
        s.ground = s.wall * 0.93f;
        if (r.f() < 0.30f) {   // pianterreno di pietra
            s.groundMat = MAT_RUIN;
            s.ground = {0.84f, 0.80f, 0.72f};
        }
        if (m.kind == 1) {
            s.mat = s.groundMat = r.f() < 0.5f ? MAT_MARBLE : MAT_BRICK;
            s.wall = s.mat == MAT_MARBLE ? Vec3(0.74f, 0.70f, 0.62f) : Vec3(1, 0.96f, 0.9f);
            s.ground = s.wall;
            s.shutters = false;
            s.bay = 4.2f;
        } else if (m.kind == 2) {
            s.mat = s.groundMat = r.f() < 0.6f ? MAT_BRICK : MAT_COURT_WALL;
            s.wall = s.ground = s.mat == MAT_BRICK ? Vec3(0.95f, 0.9f, 0.86f) : Vec3(0.8f, 0.74f, 0.64f);
            s.shutters = false;
        } else if (m.kind == 3) {
            s.shutters = false;
        }
        const float H = s.height;
        s.ground_ = minf(kGround, H - 0.45f);
        s.floors = std::max(0, (int)std::floor((H - kGround - 0.45f) / 3.3f + 0.5f));
        if (s.floors > 0) {
            s.floorH = (H - kGround - 0.45f) / s.floors;
            if (s.floorH < 2.75f && s.floors > 1) s.floorH = (H - kGround - 0.45f) / --s.floors;
            if (s.floorH < 2.4f) s.floors = 0, s.ground_ = minf(kGround, H - 0.45f);
        }
        // Chiese e torri sono un corpo unico: niente filari di piani.
        if (m.kind == 1 || m.kind == 2) s.floors = 0, s.ground_ = minf(kGround, H - 0.45f);
        // Il Palazzo Blu, al 9 del Lungarno Gambacorti (posizione da OpenStreetMap).
        if (m.kind == 0 && (m.contains({-157.0f, -39.0f}) || m.contains({-157.0f, -46.0f}))) {
            s.mat = s.groundMat = MAT_PLASTER;
            s.wall = {0.54f, 0.66f, 0.78f};
            s.ground = s.wall * 0.9f;
            s.shutter = kTwShutter[3];
            s.fixed = true;
        }
        return s;
    }

    // Quali vani ha un lato. Le stesse aperture servono alla versione vicina e a quella lontana.
    void openings(const Edge& e, const MapBuilding& m, int index, const Style& s, Rng& r, bool& needDoor,
                  std::vector<Opening>& out) const {
        out.clear();
        if (e.len < 1.7f) return;
        const float margin = 0.35f;
        int bays = (int)((e.len - 2 * margin) / s.bay);
        if (bays < 1) bays = 1;
        const float bw = (e.len - 2 * margin) / bays;
        if (bw < 1.35f) return;
        const bool house = m.kind == 0;
        int from = e.facing && house && s.floors > 0 && r.f() < 0.35f ? r.irange(0, bays - 1) : -1, to = from;
        if (e.facing && house && s.longBalcony && s.floors > 1 && bays >= 3) from = bays / 2 - 1, to = from + 2;
        const float shopChance = e.yard ? 0.0f : e.commercial ? 0.82f : (e.lungarno ? 0.22f : 0.14f);
        for (int i = 0; i < bays; i++) {
            const float uc = margin + (i + 0.5f) * bw;
            const int other = map.buildingAt(e.a + e.dir * uc + e.n * 0.45f);
            const float hidden = other >= 0 && other != index ? height[other] : -1.0f;
            auto add = [&](int type, int row, float width, float v0, float v1) {
                if (hidden > v0 + 0.4f) return;
                if (v1 > s.height - 0.25f || width < 0.4f) return;
                Opening o{uc - width * 0.5f, uc + width * 0.5f, v0, v1, type, row, false, false, false, false, false};
                const float roll = r.f();
                o.lit = e.facing && roll < (type == OP_SHOP ? 0.45f : 0.11f);
                o.closed = s.shutters && !o.lit && type == OP_WINDOW && r.f() < 0.24f;
                o.open = s.shutters && !o.closed && type == OP_WINDOW && r.f() < 0.72f;
                o.awning = type == OP_SHOP && r.f() < 0.4f;
                out.push_back(o);
            };
            if (m.kind == 1) {   // chiese: finestre alte e strette
                if (e.facing && i % 2 == (bays > 2 ? 1 : 0) && s.height > 7)
                    add(OP_TALL, 0, minf(1.0f, bw * 0.4f), s.height * 0.42f, minf(s.height - 1.2f, s.height * 0.78f));
                if (e.facing && needDoor && i == bays / 2 && bw > 2.0f) {
                    add(OP_DOOR, 0, 1.6f, 0.0f, 3.2f);
                    needDoor = false;
                }
                continue;
            }
            if (m.kind == 2) {   // torri: feritoie
                if (i % 2 == 0)
                    for (float y = 3.0f; y + 2.0f < s.height; y += 3.4f) add(OP_SLIT, 0, 0.62f, y, y + 1.15f);
                continue;
            }
            // Pianterreno.
            const float top = minf(2.9f, s.ground_ - 0.35f);
            if (e.facing) {
                const float pick = r.f();
                if ((needDoor || pick < 0.13f) && bw > 1.9f && top > 2.4f) {
                    add(OP_DOOR, 0, 1.4f, 0.0f, top);
                    needDoor = false;
                } else if (m.kind == 0 && pick < 0.13f + shopChance && bw > 2.3f && top > 2.4f) {
                    add(OP_SHOP, 0, minf(2.2f, bw - 0.35f), 0.0f, top);
                } else if (s.ground_ > 3.0f && pick < 0.96f) {
                    add(OP_SMALL, 0, minf(1.0f, bw * 0.5f), 1.15f, 2.45f);
                }
            } else if (r.f() < 0.3f && s.ground_ > 3.0f && m.kind == 0) {
                add(OP_SMALL, 0, 0.8f, 1.3f, 2.3f);
            }
            // Piani alti.
            const float ww = minf(1.1f, bw * 0.5f);
            for (int f = 0; f < s.floors; f++) {
                const float yb = s.ground_ + f * s.floorH;
                const bool attic = s.floors >= 3 && f == s.floors - 1;
                const float tall = minf(attic ? 1.35f : 1.75f, s.floorH - 1.25f);
                if (!e.facing && r.f() < 0.2f) continue;
                if (f == 0 && i >= from && i <= to && s.floorH > 2.9f) add(OP_FRENCH, f + 1, ww, yb + 0.03f, yb + 2.55f);
                else add(OP_WINDOW, f + 1, ww, yb + 0.85f, yb + 0.85f + tall);
            }
        }
    }

    // Muro di un lato, con i vani. 'recess' > 0: vani veri, con spalle; 0: tamponati a filo (versione lontana).
    void facadeWall(const Edge& e, const Style& s, const std::vector<Opening>& list, float recess, float groundDepth, Lod lod,
                    const Gaps& gaps, float passH) {
        const float H = s.height;
        std::vector<float> rows = {-0.1f};
        if (s.floors > 0) rows.push_back(s.ground_);
        for (int f = 1; f < s.floors; f++) rows.push_back(s.ground_ + f * s.floorH);
        rows.push_back(H);
        std::vector<const Opening*> line;
        for (size_t row = 0; row + 1 < rows.size(); row++) {
            const float yb = rows[row], yt = rows[row + 1];
            const float depth = row == 0 ? groundDepth : 0.0f;
            const int mat = row == 0 ? s.groundMat : s.mat;
            const Vec3 tint = row == 0 ? s.ground : s.wall;
            auto piece = [&](float u0, float u1, float v0, float v1) {
                if (u1 - u0 < 0.005f || v1 - v0 < 0.005f) return;
                b.quad(e.at(u0, v0, depth), e.at(u1, v0, depth), e.at(u1, v1, depth), e.at(u0, v1, depth), {e.n.x, 0, e.n.z}, tint,
                       mat, lod);
                if (row != 0 || !s.rustic || recess <= 0) return;
                for (float y = 0.46f; y < v1 - 0.03f; y += 0.46f)   // i solchi del bugnato
                    if (y > v0 + 0.03f)
                        b.quad(e.at(u0, y - 0.028f, depth - 0.006f), e.at(u1, y - 0.028f, depth - 0.006f), e.at(u1, y + 0.028f, depth - 0.006f),
                               e.at(u0, y + 0.028f, depth - 0.006f), {e.n.x, 0, e.n.z}, tint * 0.50f, mat, lod);
            };
            auto strip = [&](float u0, float u1, float v0, float v1) {
                if (v0 >= passH || gaps.empty()) {
                    piece(u0, u1, v0, v1);
                    return;
                }
                float pen = u0;   // sotto i voltoni il muro non c'e
                for (const auto& g : gaps) {
                    if (g.second <= pen || g.first >= u1) continue;
                    piece(pen, minf(g.first, u1), v0, v1);
                    piece(maxf(pen, g.first), minf(g.second, u1), maxf(v0, passH), v1);
                    pen = g.second;
                }
                piece(pen, u1, v0, v1);
            };
            line.clear();
            for (const Opening& o : list)
                if (o.v0 >= yb - 0.2f && o.v0 < yt - 0.05f) line.push_back(&o);
            std::sort(line.begin(), line.end(),
                      [](const Opening* x, const Opening* y) { return x->u0 != y->u0 ? x->u0 < y->u0 : x->v0 < y->v0; });
            float pen = 0;
            for (const Opening* o : line) {
                if (o->u0 < pen - 0.001f) continue;   // torri: piu feritoie sovrapposte, gestite sotto
                // Nella stessa campata possono stare piu vani uno sopra l'altro.
                float low = yb;
                strip(pen, o->u0, yb, yt);
                for (const Opening* q : line) {
                    if (std::fabs(q->u0 - o->u0) > 0.001f) continue;
                    strip(q->u0, q->u1, low, q->v0);
                    opening(e, s, *q, depth, recess, mat, tint, lod);
                    low = minf(q->v1, yt);
                }
                strip(o->u0, o->u1, low, yt);
                pen = o->u1;
            }
            strip(pen, e.len, yb, yt);
        }
    }

    void opening(const Edge& e, const Style& s, const Opening& o, float depth, float recess, int mat, const Vec3& tint, Lod lod) {
        const Vec3 n(e.n.x, 0, e.n.z), along(e.dir.x, 0, e.dir.z);
        const float d1 = depth + recess, v0 = maxf(o.v0, -0.1f);
        if (recess > 0) {
            const Vec3 dim = tint * 0.90f;
            b.quad(e.at(o.u0, v0, depth), e.at(o.u0, v0, d1), e.at(o.u0, o.v1, d1), e.at(o.u0, o.v1, depth), along, dim, mat, lod);
            b.quad(e.at(o.u1, v0, depth), e.at(o.u1, v0, d1), e.at(o.u1, o.v1, d1), e.at(o.u1, o.v1, depth), -along, dim, mat, lod);
            b.quad(e.at(o.u0, o.v1, depth), e.at(o.u1, o.v1, depth), e.at(o.u1, o.v1, d1), e.at(o.u0, o.v1, d1), {0, -1, 0}, dim, mat,
                   lod);
            b.quad(e.at(o.u0, v0, depth), e.at(o.u1, v0, depth), e.at(o.u1, v0, d1), e.at(o.u0, v0, d1), {0, 1, 0}, kTwStone, MAT_MARBLE,
                   lod);
        }
        // Il fondo del vano: vetro, legno o luce.
        Vec3 fill = recess > 0 ? kTwGlass : kTwFarGlass;
        int fillMat = recess > 0 ? MAT_GLOSS : MAT_PLAIN;
        Layer layer = L_SOLID;
        if (o.lit) {
            fill = kTwWarm * (0.55f + 0.3f * std::fmod(o.u0 * 7.31f + o.v0, 1.0f));
            fillMat = MAT_PLAIN;
            layer = L_WINDOW;
        } else if (o.type == OP_DOOR) {
            fill = {0.20f, 0.13f, 0.08f};
            fillMat = MAT_WOOD;
        } else if (o.type == OP_SLIT) {
            fill = {0.03f, 0.03f, 0.03f};
            fillMat = MAT_PLAIN;
        } else if (o.closed && recess == 0) {
            fill = s.shutter;
            fillMat = MAT_WOOD;
        } else if (o.type == OP_SHOP) {
            fill = {0.10f, 0.11f, 0.13f};
        }
        const bool glazed = o.type != OP_DOOR && o.type != OP_SLIT && o.type != OP_TALL && !(o.closed && recess == 0 && !o.lit);
        const Vec3 lowL = e.at(o.u0, v0, d1), lowR = e.at(o.u1, v0, d1), highR = e.at(o.u1, o.v1, d1), highL = e.at(o.u0, o.v1, d1);
        if (glazed) {
            const float seed = std::fmod(std::fabs(lowL.x * 0.7137f + lowL.z * 0.3719f + lowL.y * 0.1931f), 1.0f);
            b.pane(lowL, lowR, highR, highL, n, fill, o.type == OP_SHOP, seed, lod, layer);
        } else {
            b.quad(lowL, lowR, highR, highL, n, fill, fillMat, lod, layer);
        }
    }

    // Cornici, persiane, porte e lumini: i pezzi ripetuti dei vani (si vedono solo da vicino).
    void fittings(const Edge& e, const Style& s, const std::vector<Opening>& list, float groundDepth) {
        const float yaw = e.yaw();
        const int bays = std::max(1, (int)((e.len - 0.7f) / s.bay));
        const float bw = (e.len - 0.7f) / bays;
        for (const Opening& o : list) {
            const float uc = (o.u0 + o.u1) * 0.5f, wide = o.u1 - o.u0, tall = o.v1 - o.v0;
            const float depth = o.row == 0 ? groundDepth : 0.0f;
            const Vec3 sill = e.at(uc, o.v0, depth);
            switch (o.type) {
            case OP_WINDOW:
            case OP_FRENCH: {
                const Vec3 scale(wide / 1.1f, tall / 1.7f, 1);
                const bool bifora = s.bifore && o.row == 1 && o.type == OP_WINDOW && s.floors >= 2;
                if (bifora) b.copy(MOD_BIFORA, sill, yaw, scale, {1.05f, 1.04f, 1.0f});
                else b.copy(s.arched && o.row == 1 ? MOD_FRAME_ARCH : MOD_FRAME, sill, yaw, scale, s.trim);
                if (o.type == OP_FRENCH) {
                    if (s.longBalcony) {   // pezzi di un metro, che si toccano da una campata all'altra
                        const int pieces = std::max(1, (int)(bw + 0.5f));
                        const float step = bw / pieces;
                        for (int k = 0; k < pieces; k++)
                            b.copy(MOD_BALUSTRADE, e.at(uc - bw * 0.5f + (k + 0.5f) * step, o.v0 - 0.02f, depth), yaw, {step, 1, 1});
                    } else {
                        b.copy(MOD_BALCONY, e.at(uc, o.v0 - 0.02f, depth), yaw, {1, 1, 1});
                    }
                } else if (!bifora) {
                    if (s.gelosie && (o.closed || (o.open && ((int)(o.u0 * 3.7f + o.v0) & 1)))) b.copy(MOD_GELOSIA, sill, yaw, scale, s.shutter);
                    else if (o.closed) b.copy(MOD_SHUTTER_CLOSED, sill, yaw, scale, s.shutter);
                    else if (o.open && s.family != FAM_MEDIEVALE) b.copy(MOD_SHUTTER_OPEN, sill, yaw, scale, s.shutter);
                }
                const bool pedimented = s.pediment && o.row == 1 && !bifora;
                if (pedimented) {
                    const bool curved = s.pediment == 2 || (s.pediment == 3 && ((int)(o.u0 / bw) & 1));
                    b.copy(curved ? MOD_PEDIMENT_ARC : MOD_PEDIMENT_TRI, e.at(uc, o.v1 + (o.type == OP_FRENCH ? 0.0f : 0.02f), depth), yaw,
                           {wide / 1.1f, 1, 1}, s.trim);
                } else if ((s.family == FAM_SIGNORILE || s.family == FAM_RINASCIMENTO) && o.row >= 1 && !(s.arched && o.row == 1)) {
                    b.copy(MOD_LINTEL, e.at(uc, o.v1 + 0.02f, depth), yaw, {wide / 1.1f, 1, 1}, s.trim);
                }
                if (s.arches && o.row >= 1) {   // l'arco di scarico, se c'e posto prima del piano di sopra
                    const float room = minf(s.ground_ + o.row * s.floorH, s.height - 0.3f) - o.v1;
                    if (room > 0.45f)
                        b.copy(MOD_ARCH_BRICK, e.at(uc, o.v1 + 0.03f, depth), yaw, {(wide + 0.34f) / 1.4f, minf(1.0f, (room - 0.02f) / 1.0f), 1});
                }
                if (e.lungarno && o.type == OP_WINDOW) {
                    b.copy(MOD_LUMINARIA, sill, yaw, {scale.x, scale.y, 1});
                    b.copy(MOD_LUMINARIA_LIGHTS, sill, yaw, {scale.x, scale.y, 1}, {1, 1, 1}, 6.0f);
                }
                break;
            }
            case OP_TALL: b.copy(MOD_FRAME_ARCH, sill, yaw, {wide / 1.1f, tall / 1.7f, 1}); break;
            case OP_SLIT: b.copy(MOD_FRAME, sill, yaw, {wide / 1.1f, tall / 1.7f, 1}, {0.85f, 0.8f, 0.75f}); break;
            case OP_SMALL: b.copy(MOD_FRAME_SMALL, sill, yaw, {wide / 1.0f, tall / 1.3f, 1}, s.trim); break;
            case OP_DOOR: b.copy(MOD_DOOR, sill, yaw, {wide / 1.4f, tall / 2.9f, 1}); break;
            case OP_SHOP:
                b.copy(MOD_SHOP, sill, yaw, {wide / 2.2f, tall / 2.9f, 1});
                b.copy((ModuleId)(MOD_SIGN + (int)(std::fabs(sill.x * 7.31f + sill.z * 3.17f)) % 6), sill, yaw, {wide / 2.2f, tall / 2.9f, 1});
                if (o.awning && groundDepth == 0) b.copy(MOD_AWNING, sill, yaw, {wide / 2.2f, tall / 2.9f, 1}, s.awning);
                if (o.lit) b.light(e.at(uc, 2.1f, depth - 1.1f), {1.6f, 0.95f, 0.45f}, 7.5f);
                break;
            }
        }
    }

    // Oltre 85 m (l'altra riva) i pezzi spariscono: cornici e persiane restano disegnate, quattro quadrati per vano.
    void farTrim(const Edge& e, const Style& s, const std::vector<Opening>& list, float groundDepth, Lod lod = LOD_FAR) {
        const Vec3 n(e.n.x, 0, e.n.z);
        for (const Opening& o : list) {
            if (o.type != OP_WINDOW && o.type != OP_FRENCH && o.type != OP_SMALL) continue;
            const float d = (o.row == 0 ? groundDepth : 0.0f) - 0.03f;
            auto rect = [&](float u0, float u1, float v0, float v1, const Vec3& tint, int mat) {
                b.quad(e.at(u0, v0, d), e.at(u1, v0, d), e.at(u1, v1, d), e.at(u0, v1, d), n, tint, mat, lod);
            };
            rect(o.u0 - 0.14f, o.u1 + 0.14f, o.v1, o.v1 + 0.15f, kTwStone, MAT_MARBLE);   // architrave
            rect(o.u0 - 0.17f, o.u1 + 0.17f, o.v0 - 0.12f, o.v0, kTwStone, MAT_MARBLE);   // davanzale
            const bool leaves = s.shutters && o.open && o.type == OP_WINDOW;
            const float side = leaves ? (o.u1 - o.u0) * 0.5f : 0.10f;
            const Vec3 tint = leaves ? s.shutter : kTwStone;
            const int mat = leaves ? MAT_WOOD : MAT_MARBLE;
            rect(o.u0 - side, o.u0, o.v0, o.v1, tint, mat);
            rect(o.u1, o.u1 + side, o.v0, o.v1, tint, mat);
        }
        if (s.floors > 0)   // marcapiano
            b.quad(e.at(0, s.ground_ - 0.07f, -0.035f), e.at(e.len, s.ground_ - 0.07f, -0.035f), e.at(e.len, s.ground_ + 0.07f, -0.035f),
                   e.at(0, s.ground_ + 0.07f, -0.035f), n, kTwStone, MAT_MARBLE, lod);
    }

    // I lumini visti da lontano (dall'altra riva): punti di luce attorno alle finestre.
    void farLumini(const Edge& e, const std::vector<Opening>& list) {
        const Vec3 n(e.n.x, 0, e.n.z);
        auto spot = [&](float u, float y) {
            b.quad(e.at(u - 0.045f, y - 0.055f, -0.09f), e.at(u + 0.045f, y - 0.055f, -0.09f), e.at(u + 0.045f, y + 0.055f, -0.09f),
                   e.at(u - 0.045f, y + 0.055f, -0.09f), n, kTwCandle, MAT_PLAIN, LOD_FAR, L_LUMINI);
        };
        for (const Opening& o : list) {
            if (o.type != OP_WINDOW) continue;
            for (float y = o.v0; y < o.v1 + 0.3f; y += 0.55f) {
                spot(o.u0 - 0.25f, y);
                spot(o.u1 + 0.25f, y);
            }
            spot((o.u0 + o.u1) * 0.5f, o.v1 + 0.62f);
        }
    }

    void cornices(const Edge& e, const Style& s) {
        const float yaw = std::atan2(-e.dir.z, e.dir.x);
        const Vec3 tint = s.mat == MAT_MARBLE ? kTwMarble
                          : s.family == FAM_RINASCIMENTO ? Vec3(0.60f, 0.59f, 0.56f)
                          : s.family == FAM_SIGNORILE ? Vec3(0.96f, 0.94f, 0.87f) : Vec3(0.83f, 0.79f, 0.70f);
        const bool wooden = s.family == FAM_MEDIEVALE && e.facing && e.len > 1.2f;
        if (!wooden) b.block(e.at(e.len * 0.5f, s.height - 0.14f, -0.06f), {e.len + 0.16f, 0.22f, 0.24f}, tint, MAT_MARBLE, yaw, 0.05f);
        if (s.floors > 0)
            b.block(e.at(e.len * 0.5f, s.ground_, -0.03f), {e.len + 0.04f, 0.16f, 0.15f}, tint, MAT_MARBLE, yaw, 0.03f, 0, 0, LOD_NEAR);
        if (e.facing && e.len > 1.2f) {
            const int count = std::max(1, (int)(e.len / 1.2f + 0.5f));
            const float step = e.len / count;
            for (int i = 0; i < count; i++) {
                const float u = (i + 0.5f) * step;
                if (wooden) b.copy(MOD_RAFTERS, e.at(u, s.height - 0.02f), e.yaw(), {step / 1.2f, 1, 1});
                else if (s.family == FAM_SIGNORILE) b.copy(MOD_DENTILS, e.at(u, s.height - 0.25f), e.yaw(), {step / 1.2f, 1, 1}, {1.14f, 1.12f, 1.05f});
                else if (s.family == FAM_RINASCIMENTO) b.copy(MOD_BRACKET, e.at(u, s.height - 0.25f), e.yaw(), {1, 1, 1}, {0.70f, 0.71f, 0.72f});
            }
        }
        // Pluviale all'inizio della facciata.
        b.put(MESH_CYL, e.at(0.11f, s.height * 0.5f, -0.085f), {0.09f, s.height - 0.3f, 0.09f}, {0.34f, 0.25f, 0.19f}, MAT_METAL, 0,
              0, 0, LOD_NEAR);
    }
    void eaves(const Edge& e, const Style& s) {
        const int count = (int)(e.len / 1.2f + 0.5f);
        if (count < 1) return;
        const float step = e.len / count;
        for (int i = 0; i < count; i++)
            b.copy(MOD_EAVE_TILES, e.at((i + 0.5f) * step, s.height + 0.04f, -0.36f), e.yaw(), {step / 1.2f, 1, 1}, {1, 1, 1});
    }

    // L'arco di pietra di un voltone sul filo della facciata.
    void voltMouth(const Edge& e, const Style& s, const Gaps& gaps, float passH, float depth) {
        const Vec3 along(e.dir.x, 0, e.dir.z);
        const float yaw = std::atan2(-e.dir.z, e.dir.x);
        for (const auto& g : gaps) {
            const float hw = (g.second - g.first) * 0.5f, uc = g.first + hw;
            const float rise = minf(0.75f, hw * 0.6f), spring = passH - rise;
            const int parts = 10;
            for (int k = 0; k < parts; k++) {
                const float xa = -hw + 2 * hw * k / parts, xb = -hw + 2 * hw * (k + 1) / parts;
                const float ya = spring + rise * std::sqrt(clampf(1.0f - (xa / hw) * (xa / hw), 0.0f, 1.0f));
                const float yb = spring + rise * std::sqrt(clampf(1.0f - (xb / hw) * (xb / hw), 0.0f, 1.0f));
                b.quad(e.at(uc + xa, ya, depth), e.at(uc + xb, yb, depth), e.at(uc + xb, passH, depth), e.at(uc + xa, passH, depth),
                       {e.n.x, 0, e.n.z}, s.ground, s.groundMat);
            }
            b.arch(e.at(uc, spring, depth), along, hw - 0.04f, rise - 0.04f, 0.2f, 0.34f, kTwStone, kTwStone * 0.88f, MAT_MARBLE, 11);
            for (float u : {g.first, g.second})
                b.block(e.at(u, spring * 0.5f, depth), {0.22f, spring, 0.34f}, kTwStone * 0.95f, MAT_MARBLE, yaw, 0.03f);
        }
    }

    // Il corridoio dentro l'edificio: pareti, volta, una lanterna, e i muri che fermano.
    bool underArcade(const P2& q) const {
        for (const Passage& a : arcades)
            if (segDist(q, a.a, a.b) < a.half - 0.05f) return true;
        return false;
    }

    void voltShell(const MapBuilding& m, const Style& s, const std::vector<Passage>& pass, float passH) {
        const Vec3 tint = s.ground * 0.82f;
        std::vector<P2> corners;   // la pianta della casa a triangoli, cortili esclusi
        std::vector<int> plan;
        triangulate(m.ring, m.holes, corners, plan);
        for (size_t k = 0; k < pass.size(); k++) {
            const Passage& p = pass[k];
            const float L = len2(p.b - p.a);
            if (L < 0.05f) continue;
            const P2 d = norm2(p.b - p.a), side(d.z, -d.x);
            auto line = [&](float t, float off) { return p.a + d * t + side * off; };
            auto open_ = [&](const P2& q) {   // dentro la casa e non dentro un altro tratto del voltone
                if (!m.contains(q) || underArcade(q)) return false;
                for (size_t j = 0; j < pass.size(); j++)
                    if (j != k && segDist(q, pass[j].a, pass[j].b) < pass[j].half - 0.05f) return false;
                return true;
            };
            float from[2] = {1e9f, 1e9f}, to[2] = {-1e9f, -1e9f};
            const float t0 = -p.half * 0.7f, t1 = L + p.half * 0.7f, step = 0.25f;
            for (int sg = 0; sg < 2; sg++) {
                const float off = sg ? -p.half : p.half;
                const P2 inward = sg ? side : side * -1.0f;
                // Dal campione dentro e da quello fuori, il punto esatto sul filo del muro.
                auto border = [&](float inT, float outT, bool wallOnly) {
                    for (int i = 0; i < 8; i++) {
                        const float mid = (inT + outT) * 0.5f;
                        const P2 q = line(mid, off);
                        if (wallOnly ? open_(q) : m.contains(q)) inT = mid;
                        else outT = mid;
                    }
                    return inT;
                };
                // Se il corridoio finisce che e ancora dentro la casa, si chiude fino al muro piu vicino:
                // altrimenti fra il suo capo e la facciata resta uno spiraglio da cui si entra.
                auto seal = [&](const P2& from) {
                    P2 to;
                    float best = 8.0f;
                    auto look = [&](const std::vector<P2>& ring) {
                        for (size_t v = 0; v < ring.size(); v++) {
                            float u;
                            const float d_ = segDist(from, ring[v], ring[(v + 1) % ring.size()], &u);
                            if (d_ < best) best = d_, to = ring[v] + (ring[(v + 1) % ring.size()] - ring[v]) * u;
                        }
                    };
                    look(m.ring);
                    for (const auto& h : m.holes) look(h);
                    if (best >= 8.0f || best < 0.1f) return;
                    const P2 mid = (from + to) * 0.5f;
                    for (const Passage& o : pass)
                        if (segDist(mid, o.a, o.b) < o.half - 0.25f) return;   // non si mura un altro passaggio
                    b.wall(from, to, -0.1f, passH, norm2(P2(to.z - from.z, from.x - to.x)), tint, s.groundMat);
                    b.solidLine(from, to, s.height);
                };
                float start = 0;
                bool running = false;
                const int n = (int)std::ceil((t1 - t0) / step);
                for (int i = 0; i <= n; i++) {
                    const float t = minf(t0 + i * step, t1);
                    const P2 q = line(t, off);
                    if (m.contains(q)) {
                        if (from[sg] > 1e8f) from[sg] = i ? border(t, t - step, false) : t;
                        to[sg] = t;
                    }
                    const bool is = open_(q);
                    if (is && !running) start = i ? border(t, t - step, true) : t;
                    if (is && i == 0) seal(q);
                    if (is && i == n) seal(q);
                    if (running && (!is || i == n)) {
                        const float end = is ? t : border(t - step, t, true);
                        const P2 a = line(start, off), c = line(end, off);
                        b.wall(a, c, -0.1f, passH, inward, tint, s.groundMat);
                        b.solidLine(a, c, s.height);
                    }
                    running = is;
                }
            }
            const float mid0 = maxf(0.0f, minf(from[0], from[1])), mid1 = minf(L, maxf(to[0], to[1]));
            for (int sg = 0; sg < 2; sg++)
                if (from[sg] > 1e8f) from[sg] = mid0, to[sg] = mid1;
            // Il soffitto e l'incontro fra la fascia della strada e la pianta della casa, esatto: se ne uscisse
            // resterebbe una lastra sospesa sulla via. Triangolo per triangolo, tagliato sui quattro lati.
            const P2 box[4] = {line(t0, -p.half), line(t1, -p.half), line(t1, p.half), line(t0, p.half)};
            const P2 centre = line((t0 + t1) * 0.5f, 0.0f);
            for (size_t tri = 0; tri + 2 < plan.size(); tri += 3) {
                std::vector<P2> poly = {corners[plan[tri]], corners[plan[tri + 1]], corners[plan[tri + 2]]};
                for (int side_ = 0; side_ < 4 && !poly.empty(); side_++) {
                    const P2 from_ = box[side_], edge = box[(side_ + 1) % 4] - from_;
                    const float sign = cross2(edge, centre - from_) > 0 ? 1.0f : -1.0f;
                    std::vector<P2> kept;
                    for (size_t i = 0; i < poly.size(); i++) {
                        const P2 u = poly[i], v = poly[(i + 1) % poly.size()];
                        const float du = sign * cross2(edge, u - from_), dv = sign * cross2(edge, v - from_);
                        if (du >= 0) kept.push_back(u);
                        if ((du >= 0) != (dv >= 0)) kept.push_back(u + (v - u) * (du / (du - dv)));
                    }
                    poly.swap(kept);
                }
                for (size_t i = 1; i + 1 < poly.size(); i++)
                    b.quad(poly[0].at(passH), poly[i].at(passH), poly[i + 1].at(passH), poly[i + 1].at(passH), {0, -1, 0},
                           {0.62f, 0.54f, 0.44f}, MAT_PLASTER);
            }

            // Se la strada finisce dentro la casa, in fondo c'e un muro.
            for (int endSide = 0; endSide < 2; endSide++) {
                const P2 tip = endSide ? p.b : p.a, out = endSide ? d : d * -1.0f;
                if (!m.contains(tip + out * 0.6f)) continue;
                bool continues = underArcade(tip);
                for (size_t j = 0; j < pass.size(); j++)
                    continues |= j != k && segDist(tip, pass[j].a, pass[j].b) < 0.3f;
                if (continues) continue;
                const P2 a = tip + side * p.half, c = tip - side * p.half;
                b.wall(a, c, -0.1f, passH, out * -1.0f, tint * 0.8f, s.groundMat);
                b.solidLine(a, c, s.height);
            }
            if (mid1 - mid0 > 2.5f && m.contains(line((mid0 + mid1) * 0.5f, p.half - 0.02f))) {
                const P2 at_ = line((mid0 + mid1) * 0.5f, p.half - 0.02f);
                const float yaw = std::atan2(-side.x, -side.z);
                b.copy(MOD_WALL_LANTERN, at_.at(passH - 0.9f), yaw, {1, 1, 1});
                b.copy(MOD_LANTERN_GLASS, at_.at(passH - 0.9f), yaw, {1, 1, 1}, {1, 1, 1}, 6.0f);
                b.light((at_ - side * 0.7f).at(passH - 1.0f), {1.6f, 0.95f, 0.45f}, 7.0f);
            }
        }
    }

    // Il portico di Borgo Stretto: pianterreno arretrato, colonne e archi sul filo della strada.
    void portico(const Edge& e, const Style& s, const Gaps& gaps) {
        const Vec3 along(e.dir.x, 0, e.dir.z);
        const float G = s.ground_;
        const int bays = std::max(1, (int)(e.len / 2.9f + 0.5f));
        const float bw = e.len / bays;
        for (float u : {0.0f, e.len}) {
            if (!arcadeEndWall(e, u)) continue;
            b.quad(e.at(u, -0.1f, 0), e.at(u, -0.1f, kPortico), e.at(u, G, kPortico), e.at(u, G, 0), u == 0.0f ? along : -along,
                   s.ground, s.groundMat);
        }
        b.quad(e.at(0, G - 0.02f, 0), e.at(e.len, G - 0.02f, 0), e.at(e.len, G - 0.02f, kPortico), e.at(0, G - 0.02f, kPortico),
               {0, -1, 0}, {0.70f, 0.62f, 0.50f}, MAT_PLASTER);
        const float spring = G - 1.05f, rise = 0.68f;
        // I confini delle campate che hanno davvero un appoggio: dove passa la strada la colonna manca
        // e le due campate diventano una sola, piu larga.
        std::vector<std::pair<float, bool>> stops;
        for (int i = 0; i <= bays; i++) {
            const float cu = clampf(i * bw, 0.22f, e.len - 0.22f);
            const bool held = !inGaps(gaps, cu - 0.3f, cu + 0.3f);
            if (held) {
                const Vec3 p = e.at(cu, 0, 0.2f);
                b.column(p, spring, 0.17f, kTwMarble, MAT_MARBLE);
                b.solidCircle(p, 0.24f, spring);
            }
            if (held || i == 0 || i == bays) stops.push_back({i * bw, held});
        }
        for (size_t i = 0; i + 1 < stops.size(); i++) {
            const float u0 = stops[i].first, wide = stops[i + 1].first - u0, uc = u0 + wide * 0.5f, rx = wide * 0.5f - 0.2f;
            const bool held = stops[i].second && stops[i + 1].second;
            if (!held) {   // senza un piedritto niente arco: una trave piena
                b.quad(e.at(u0, G - 0.42f, 0), e.at(u0 + wide, G - 0.42f, 0), e.at(u0 + wide, G, 0), e.at(u0, G, 0),
                       {e.n.x, 0, e.n.z}, kTwStone, MAT_MARBLE);
                b.quad(e.at(u0, G - 0.42f, 0), e.at(u0 + wide, G - 0.42f, 0), e.at(u0 + wide, G - 0.42f, 0.4f), e.at(u0, G - 0.42f, 0.4f),
                       {0, -1, 0}, kTwStone, MAT_MARBLE);
                continue;
            }
            b.arch(e.at(uc, spring, 0.2f), along, rx, rise, 0.16f, 0.42f, kTwMarble, kTwStone, MAT_MARBLE, 11);
            // Pennacchi sopra l'arco.
            const int parts = 10;
            for (int k = 0; k < parts; k++) {
                auto curve = [&](int q) {
                    const float x = -wide * 0.5f + wide * q / parts;
                    const float c = clampf(1.0f - (x / (rx + 0.1f)) * (x / (rx + 0.1f)), 0.0f, 1.0f);
                    return std::make_pair(uc + x, spring + (rise + 0.1f) * std::sqrt(c));
                };
                const auto p = curve(k), c = curve(k + 1);
                b.quad(e.at(p.first, p.second, 0), e.at(c.first, c.second, 0), e.at(c.first, G, 0), e.at(p.first, G, 0),
                       {e.n.x, 0, e.n.z}, s.ground, s.groundMat);
            }
            if (i % 2 == 0) {
                b.copy(MOD_WALL_LANTERN, e.at(uc, G - 0.55f, kPortico), e.yaw(), {1, 1, 1});
                b.copy(MOD_LANTERN_GLASS, e.at(uc, G - 0.55f, kPortico), e.yaw(), {1, 1, 1}, {1, 1, 1}, 6.0f);
                b.light(e.at(uc, G - 0.8f, 1.1f), {1.5f, 0.95f, 0.48f}, 7.0f);
            }
        }
    }

    // Tetto a padiglione (se la pianta lo permette) o terrazza col parapetto.
    void roof(const MapBuilding& m, const Style& s) {
        const float H = s.height;
        float perimeter = 0;
        for (size_t i = 0; i < m.ring.size(); i++) perimeter += len2(m.ring[(i + 1) % m.ring.size()] - m.ring[i]);
        const float area = ringArea(m.ring), width = 2.0f * area / maxf(perimeter, 1.0f);
        // Tetti di eta diverse: dal cotto nuovo a quello annerito.
        static const Vec3 tiles[5] = {{0.92f, 0.82f, 0.74f}, {0.72f, 0.60f, 0.54f}, {0.84f, 0.66f, 0.52f}, {0.66f, 0.64f, 0.60f}, {1.02f, 0.90f, 0.76f}};
        const Vec3 tint = b.shade(tiles[(int)(std::fabs(m.ring[0].x * 0.71f + m.ring[0].z * 1.37f)) % 5], 0.10f);
        if (m.holes.empty() && m.kind != 2 && width > 1.6f && m.ring.size() <= 24) {
            float d = clampf(width * 0.85f, 1.0f, 3.4f);
            for (int attempt = 0; attempt < 4; attempt++, d *= 0.66f) {
                const std::vector<P2> inner = offsetRing(m.ring, -d);
                if (!validInset(m.ring, inner)) continue;
                const float overhang = 0.42f, top = H + d * 0.44f;
                const std::vector<P2> eave = offsetRing(m.ring, overhang);
                const size_t n = m.ring.size();
                for (size_t i = 0; i < n; i++) {
                    const size_t j = (i + 1) % n;
                    const Vec3 p0 = eave[i].at(H - 0.04f), p1 = eave[j].at(H - 0.04f), p2 = inner[j].at(top), p3 = inner[i].at(top);
                    Vec3 normal = normalize(cross(p1 - p0, p3 - p0));
                    if (normal.y < 0) normal = -normal;
                    b.quad(p0, p1, p2, p3, normal, tint, MAT_ROOF);
                    // Il sotto della gronda, con i travicelli in ombra.
                    b.quad(p0, p1, m.ring[j].at(H - 0.05f), m.ring[i].at(H - 0.05f), {0, -1, 0}, {0.42f, 0.30f, 0.20f}, MAT_WOOD);
                }
                b.floor(inner, {}, top, tint * 0.95f, MAT_ROOF);
                chimneys(m, inner, top);
                return;
            }
        }
        b.floor(m.ring, m.holes, H - 0.03f, tint * 0.8f, MAT_ROOF);
        const float rim = m.kind == 2 ? 0.9f : 0.55f;
        auto parapet = [&](const std::vector<P2>& ring) {
            for (size_t i = 0; i < ring.size(); i++) {
                const Edge e = makeEdge(ring[i], ring[(i + 1) % ring.size()]);
                b.wall(e.a, e.b, H, H + rim, e.n, s.wall, s.mat);
                if (m.kind == 2)
                    for (float u = 0.6f; u < e.len - 0.3f; u += 1.6f) b.copy(MOD_MERLON, e.at(u, H + rim, 0.25f), e.yaw(), {1, 0.8f, 1}, s.wall);
            }
        };
        parapet(m.ring);
        for (const auto& h : m.holes) parapet(h);
    }

    static bool validInset(const std::vector<P2>& ring, const std::vector<P2>& inner) {
        const float a0 = ringArea(ring), a1 = ringArea(inner);
        if (a1 < a0 * 0.04f || a1 > a0) return false;
        const size_t n = ring.size();
        for (size_t i = 0; i < n; i++)
            if (dot2(inner[(i + 1) % n] - inner[i], ring[(i + 1) % n] - ring[i]) <= 0) return false;
        for (size_t i = 0; i < n; i++)
            for (size_t j = i + 2; j < n; j++) {
                if (i == 0 && j == n - 1) continue;
                const P2 a = inner[i], c = inner[i + 1], p = inner[j], q = inner[(j + 1) % n];
                if (cross2(c - a, p - a) * cross2(c - a, q - a) < 0 && cross2(q - p, a - p) * cross2(q - p, c - p) < 0) return false;
            }
        return true;
    }

    void chimneys(const MapBuilding& m, const std::vector<P2>& inner, float top) {
        const int count = b.rng.irange(0, 2) + (ringArea(m.ring) > 220 ? 1 : 0);
        P2 lo = inner[0], hi = inner[0];
        for (const P2& p : inner) {
            lo = {minf(lo.x, p.x), minf(lo.z, p.z)};
            hi = {maxf(hi.x, p.x), maxf(hi.z, p.z)};
        }
        for (int k = 0, tries = 0; k < count && tries < 12; tries++) {
            const P2 p(b.rng.range(lo.x, hi.x), b.rng.range(lo.z, hi.z));
            if (!inRing(p, inner)) continue;
            b.copy(MOD_CHIMNEY, p.at(top - 0.15f), b.rng.range(0, TAU), {1, b.rng.range(0.8f, 1.35f), 1}, {1, 1, 1});
            k++;
        }
    }

    // Prima di costruire: dove corrono i portici, perche i muri di confine vi si aprano.
    void findArcades() {
        for (int index = 0; index < (int)map.buildings.size(); index++) {
            const MapBuilding& m = map.buildings[index];
            if (m.kind != 0 || isLandmark(m) || !b.playable(m.center())) continue;
            Rng r((uint32_t)index * 747796405u + 2891336453u);
            r.f();
            if (style(m, index, r).floors == 0) continue;
            for (size_t i = 0; i < m.ring.size(); i++) {
                Edge e = makeEdge(m.ring[i], m.ring[(i + 1) % m.ring.size()]);
                if (e.len < 0.05f) continue;
                classify(map, e);
                if (e.facing && e.portico)
                    arcades.push_back({P2(e.at(-0.7f, 0, kPortico * 0.5f)), P2(e.at(e.len + 0.7f, 0, kPortico * 0.5f)), kPortico * 0.5f});
            }
        }
        for (const Passage& a : arcades) w.porticoes.push_back({a.a, a.b});
        logf("Portici: %zu facciate", arcades.size());
    }

    // La testata di un portico: murata solo se oltre c'e una casa che il portico non continua.
    bool arcadeEndWall(const Edge& e, float u) const {
        const P2 beyond = P2(e.at(u < 1.0f ? -0.6f : e.len + 0.6f, 0, kPortico * 0.5f));
        if (map.buildingAt(beyond) < 0) return false;
        for (const Passage& a : arcades) {
            const P2 d = norm2(a.b - a.a);
            const bool own = std::fabs(cross2(d, e.dir)) < 0.05f && segDist(P2(e.at(e.len * 0.5f, 0, kPortico * 0.5f)), a.a, a.b) < 0.2f;
            if (!own && segDist(beyond, a.a, a.b) < 1.0f) return false;
        }
        return true;
    }

    // I camminamenti sotto i portici, sulla mappa, sono sentieri dentro la sagoma della casa: li apre gia il
    // portico. Un voltone in piu taglierebbe le chiavi degli archi e sporgerebbe sulla via.
    // Una via che sfiora appena il muro non e un voltone: la facciata resta chiusa, o resterebbe un buco.
    static bool grazes(const MapBuilding& m, const Passage& p) {
        const float L = len2(p.b - p.a);
        if (L < 0.05f) return true;
        const P2 d = norm2(p.b - p.a);
        for (float t = 0; t <= L; t += 0.3f) {
            const P2 q = p.a + d * t;
            if (!m.contains(q)) continue;
            float depth = 1e9f;
            P2 side;
            for (size_t v = 0; v < m.ring.size(); v++) {
                const float to = segDist(q, m.ring[v], m.ring[(v + 1) % m.ring.size()]);
                if (to < depth) depth = to, side = norm2(m.ring[(v + 1) % m.ring.size()] - m.ring[v]);
            }
            // Sfiora solo se va quasi parallela al muro: chi lo attraversa di netto deve poter passare.
            if (depth >= 0.9f || std::fabs(cross2(d, side)) > 0.42f) return false;
        }
        return true;
    }

    bool porticoWalk(const MapBuilding& m, const Passage& p) const {
        const float L = len2(p.b - p.a);
        if (L < 0.05f) return false;
        const P2 d = norm2(p.b - p.a);
        int inside = 0, along = 0;
        for (float t = 0; t <= L; t += 0.5f) {
            const P2 q = p.a + d * t;
            if (!m.contains(q)) continue;
            inside++;
            for (const Passage& a : arcades)
                if (std::fabs(cross2(d, norm2(a.b - a.a))) < 0.3f && segDist(q, a.a, a.b) < 1.8f) {
                    along++;
                    break;
                }
        }
        return inside > 0 && along * 10 >= inside * 6;
    }

    // I muri che fermano. Sotto i portici sono arretrati: agli angoli si prolungano fino a incontrare il lato
    // accanto, altrimenti fra i due resterebbe uno spiraglio da cui si entra in casa.
    struct Side {
        Edge e;
        Gaps gaps;
        float back;
    };
    void solidRing(const std::vector<Side>& sides, const Style& s) {
        const size_t n = sides.size();
        std::vector<P2> start(n), end(n);
        for (size_t i = 0; i < n; i++) {
            const Side &prev = sides[(i + n - 1) % n], &cur = sides[i];
            const P2 a(cur.e.at(0, 0, cur.back)), z(prev.e.at(prev.e.len, 0, prev.back));
            start[i] = a;
            end[(i + n - 1) % n] = z;
            if (prev.back == 0 && cur.back == 0) continue;
            const float den = cross2(prev.e.dir, cur.e.dir);
            if (std::fabs(den) > 0.15f) {
                const P2 x = z + prev.e.dir * (cross2(a - z, cur.e.dir) / den);
                if (len2(x - cur.e.a) < 8.0f) {
                    start[i] = end[(i + n - 1) % n] = x;
                    continue;
                }
            }
            if (len2(a - z) > 0.05f) b.solidLine(z, a, s.height);   // lati quasi in linea: il gradino fra i due
        }
        for (size_t i = 0; i < n; i++) {
            const Side& c = sides[i];
            P2 from = start[i];
            float pen = 0;
            for (const auto& g : c.gaps) {
                if (g.first > pen) b.solidLine(from, P2(c.e.at(g.first, 0, c.back)), s.height);
                pen = maxf(pen, g.second);
                from = P2(c.e.at(pen, 0, c.back));
            }
            if (pen < c.e.len) b.solidLine(from, end[i], s.height);
            if (c.back == 0) continue;
            const float yTop = s.ground_;
            // Il muro di fondo del portico arriva fin dove arriva la collisione.
            for (const P2& tip : {start[i], end[i]}) {
                const P2 own(c.e.at(len2(tip - P2(c.e.at(0, 0, c.back))) < len2(tip - P2(c.e.at(c.e.len, 0, c.back))) ? 0.0f : c.e.len, 0, c.back));
                if (len2(tip - own) > 0.05f && len2(tip - own) < 4.0f && c.gaps.empty())
                    b.wall(own, tip, -0.1f, yTop, c.e.n, s.ground, s.groundMat);
            }
            for (float u : {0.0f, c.e.len})
                if (arcadeEndWall(c.e, u)) b.solidLine(c.e.at(u, 0, 0.0f), c.e.at(u, 0, kPortico), s.height);
        }
    }

    void building(int index) {
        const MapBuilding& m = map.buildings[index];
        if (isLandmark(m)) return;
        const P2 c = m.center();
        b.place(c);
        Rng r((uint32_t)index * 747796405u + 2891336453u);
        r.f();
        Style s = style(m, index, r);
        if (palaceHeight(m) > 0) {   // muri e collisioni come le altre case; l'aspetto e disegnato a mano
            std::vector<Side> walls;
            for (size_t i = 0; i < m.ring.size(); i++) {
                const Edge e = makeEdge(m.ring[i], m.ring[(i + 1) % m.ring.size()]);
                if (e.len >= 0.05f) walls.push_back({e, Gaps{}, 0.0f});
            }
            solidRing(walls, s);
            buildPalace(b, m);
            return;
        }
        // Le scelte delle case vengono da un generatore a parte: non spostano il resto.
        Rng look((uint32_t)index * 2246822519u + 374761393u);
        look.f();
        if (m.kind == 0) dressHouse(s, false, false, look);
        const bool near_ = !b.current->distant;
        bool needDoor = true;
        std::vector<Opening> list;
        static const std::vector<Passage> none;
        std::vector<Passage> pass;
        for (const Passage& p : near_ ? map.passages[index] : none)
            if (!porticoWalk(m, p) && !grazes(m, p)) pass.push_back(p);
        const float passH = minf(3.5f, (s.floors > 0 ? s.ground_ : s.height) - 0.25f);
        Gaps gaps, solidGaps;
        // Una casa grande puo avere il centro oltre il margine e i muri dentro la zona giocabile.
        bool solid = near_;
        for (const P2& p : m.ring) solid = solid || b.playable(p, 2);
        std::vector<Side> sides;
        Style house = s;
        float left = 0;   // quanti metri di fronte restano alla casa di adesso
        bool onRiver = false;
        auto ring = [&](const std::vector<P2>& points) {
            sides.clear();
            for (size_t i = 0; i < points.size(); i++) {
                Edge e = makeEdge(points[i], points[(i + 1) % points.size()]);
                if (e.len < 0.05f) continue;
                if (near_) classify(map, e);
                // I voltoni di questa casa, piu i portici che attraversano i suoi muri di confine.
                std::vector<Passage> here = pass;
                std::vector<Passage> foreign = pass;   // per le collisioni il proprio portico non buca niente
                if (near_)
                    for (const Passage& a : arcades)
                        if (segDist(e.a, a.a, a.b) < e.len + 2.0f) {
                            here.push_back(a);
                            if (!m.contains((a.a + a.b) * 0.5f)) foreign.push_back(a);
                        }
                findGaps(e, foreign, solidGaps);
                const bool arcade = e.portico && s.floors > 0 && m.kind == 0;
                const float back = arcade ? kPortico : 0.0f;
                if (e.facing && near_) {
                    // I fronti lunghi si dividono in case di dieci metri; i tagli non cadono mai dentro un voltone.
                    findGaps(e, here, gaps);
                    std::vector<float> cuts = {0.0f};
                    if (m.kind == 0 && !arcade && e.len > 15.0f) {
                        const int parts = (int)(e.len / 10.5f + 0.5f);
                        for (int k = 1; k < parts; k++) {
                            const float u = e.len * k / parts;
                            if (!inGaps(gaps, u - 0.8f, u + 0.8f)) cuts.push_back(u);
                        }
                    }
                    cuts.push_back(e.len);
                    for (size_t k = 0; k + 1 < cuts.size(); k++) {
                        Edge part = e;
                        part.a = e.a + e.dir * cuts[k];
                        part.b = e.a + e.dir * cuts[k + 1];
                        part.len = cuts[k + 1] - cuts[k];
                        if (m.kind == 0) {
                            if (left <= 0.0f || onRiver != e.lungarno) {
                                house = s;
                                dressHouse(house, e.lungarno, e.commercial, look);
                                left = look.range(8.0f, 13.0f);
                                onRiver = e.lungarno;
                            }
                            left -= part.len;
                        } else {
                            house = s;
                        }
                        openings(part, m, index, house, r, needDoor, list);
                        if (house.floors == 0 && m.kind == 3) list.clear();
                        findGaps(part, here, gaps);
                        if (!gaps.empty())
                            list.erase(std::remove_if(list.begin(), list.end(),
                                                      [&](const Opening& o) { return o.v0 < passH && inGaps(gaps, o.u0 - 0.3f, o.u1 + 0.3f); }),
                                       list.end());
                        if (arcade)
                            for (Opening& o : list)
                                if (o.row == 0) o.awning = false;
                        // Due versioni: forata e con i pezzi da vicino, piatta da lontano.
                        facadeWall(part, house, list, 0.17f, back, LOD_NEAR, gaps, passH);
                        facadeWall(part, house, list, 0.0f, back, LOD_FAR, gaps, passH);
                        if (part.lungarno) farTrim(part, house, list, back);
                        voltMouth(part, house, gaps, passH, back);
                        fittings(part, house, list, back);
                        if (!arcade && m.kind == 0) {
                            Front front{part.a, part.dir, part.n, part.len, house.height, part.lungarno, {}};
                            for (const Opening& o : list) front.holes.push_back({o.u0, o.u1, o.v0, o.v1, o.type, o.row});
                            // i voltoni sono passaggi: niente manifesti nel vuoto e niente oggetti davanti
                            for (const auto& gap : gaps) front.holes.push_back({gap.first, gap.second, 0.0f, passH, OP_DOOR, 0});
                            b.fronts.push_back(front);
                        }
                        if (part.lungarno) farLumini(part, list);
                        cornices(part, house);
                        if (m.kind != 2) eaves(part, house);
                        if (m.kind == 0) decorate(b, part, house, list, gaps, passH, arcade, look);
                        if (arcade) portico(part, house, gaps);
                    }
                    findGaps(e, here, gaps);
                    if (m.kind == 1) churchRelief(b, e.a, e.b, s.height, s.wall, s.mat);
                    if (!arcade && m.kind == 0 && r.f() < 0.3f && s.ground_ > 3.4f) {
                        const float u = r.range(0.4f, maxf(0.41f, e.len - 0.4f));
                        const Vec3 p = e.at(u, inGaps(gaps, u - 0.4f, u + 0.4f) ? passH + 0.5f : 3.25f);
                        b.copy(MOD_WALL_LANTERN, p, e.yaw(), {1, 1, 1});
                        b.copy(MOD_LANTERN_GLASS, p, e.yaw(), {1, 1, 1}, {1, 1, 1}, 6.0f);
                        b.light(p + Vec3(e.n.x, -0.2f, e.n.z) * 0.7f, {1.5f, 0.95f, 0.45f}, 6.5f);
                    }
                    if (e.lungarno)   // filare di lumini sul cornicione e luce calda sulla via
                        for (float u = 0.25f; u < e.len; u += 0.5f)
                            b.quad(e.at(u - 0.035f, s.height + 0.05f, -0.2f), e.at(u + 0.035f, s.height + 0.05f, -0.2f),
                                   e.at(u + 0.035f, s.height + 0.15f, -0.2f), e.at(u - 0.035f, s.height + 0.15f, -0.2f),
                                   {e.n.x, 0, e.n.z}, kTwCandle, MAT_PLAIN, LOD_ALL, L_LUMINI);
                    if (e.lungarno && e.len > 4.0f) b.light(e.at(e.len * 0.5f, 5.5f, -2.0f), {1.9f, 1.1f, 0.46f}, 11.0f);
                } else {
                    openings(e, m, index, s, r, needDoor, list);
                    if (s.floors == 0 && m.kind == 3) list.clear();
                    findGaps(e, here, gaps);
                    if (!gaps.empty())
                        list.erase(std::remove_if(list.begin(), list.end(),
                                                  [&](const Opening& o) { return o.v0 < passH && inGaps(gaps, o.u0 - 0.3f, o.u1 + 0.3f); }),
                                   list.end());
                    facadeWall(e, s, list, 0.0f, 0.0f, LOD_ALL, gaps, passH);
                    farTrim(e, s, list, 0.0f, LOD_ALL);   // anche i retri hanno davanzali e persiane: sopra i tetti si vedono
                    voltMouth(e, s, gaps, passH, 0.0f);
                }
                if (solid) sides.push_back({e, solidGaps, e.facing && arcade && near_ ? kPortico : 0.0f});
            }
            solidRing(sides, s);
        };
        ring(m.ring);
        for (const auto& h : m.holes) ring(h);
        if (!pass.empty()) voltShell(m, s, pass, passH);
        roof(m, s);
    }
    // ------------------------------------------------------------ Suolo, acqua, ponti
    bool dry(const P2& p) const { return !map.inWater(p); }

    void ground() {
        const float T = 8.0f;
        const Vec3 tint(0.72f, 0.70f, 0.67f);   // lastrico, un tono sotto le piazze
        auto slab = [&](float x0, float z0, float x1, float z1) {
            b.quad({x0, -0.08f, z0}, {x1, -0.08f, z0}, {x1, -0.08f, z1}, {x0, -0.08f, z1}, {0, 1, 0}, tint, MAT_ABBEY_FLOOR);
        };
        for (float z = std::floor(map.lo.z / T) * T; z < map.hi.z; z += T)
            for (float x = std::floor(map.lo.x / T) * T; x < map.hi.x; x += T) {
                int wet = 0;
                for (int j = 0; j < 3; j++)
                    for (int i = 0; i < 3; i++) wet += dry({x + i * T * 0.5f, z + j * T * 0.5f}) ? 0 : 1;
                b.place({x + T * 0.5f, z + T * 0.5f});
                if (wet == 0) {
                    slab(x, z, x + T, z + T);
                    continue;
                }
                if (wet == 9) continue;
                for (int j = 0; j < 8; j++) {
                    int from = -1;
                    for (int i = 0; i <= 8; i++) {
                        const float cx = x + i, cz = z + j;
                        const bool keep = i < 8 && dry({cx, cz}) && dry({cx + 1, cz}) && dry({cx, cz + 1}) && dry({cx + 1, cz + 1});
                        if (keep && from < 0) from = i;
                        if (!keep && from >= 0) {
                            slab(x + from, z + j, x + i, z + j + 1);
                            from = -1;
                        }
                    }
                }
            }
        // L'Arno: un unico specchio sotto a tutto, visibile dove il suolo manca.
        const float W = CityBuilder::kFarCell;
        for (float z = std::floor(map.lo.z / W) * W; z < map.hi.z; z += W)
            for (float x = std::floor(map.lo.x / W) * W; x < map.hi.x; x += W) {
                b.place({x + W * 0.5f, z + W * 0.5f});
                b.quad({x, kWater, z}, {x + W, kWater, z}, {x + W, kWater, z + W}, {x, kWater, z + W}, {0, 1, 0},
                       {0.14f, 0.21f, 0.24f}, MAT_WATER);
            }
    }

    // I ponti che scavalcano davvero l'acqua: l'asse, allungato oltre i capi liberi, e il tratto bagnato.
    struct Deck {
        std::vector<P2> pts;
        std::vector<float> start;
        float half, length, first, last;
        const MapRoad* road;
        P2 at(float s, P2* dir) const {
            size_t i = 0;
            while (i + 2 < pts.size() && start[i + 1] <= s) i++;
            const P2 d = norm2(pts[i + 1] - pts[i]);
            if (dir) *dir = d;
            return pts[i] + d * (s - start[i]);
        }
    };
    std::vector<Deck> decks;
    static constexpr float kRail = 0.22f;   // l'asse del parapetto sta a questa distanza dal bordo

    void findDecks() {
        auto shared = [&](const MapRoad& road, const P2& p) {   // un altro pezzo dello stesso ponte continua di li
            for (const MapRoad& o : map.roads)
                if (&o != &road && o.bridge && !o.pts.empty() && (len2(o.pts.front() - p) < 0.6f || len2(o.pts.back() - p) < 0.6f)) return true;
            return false;
        };
        for (const MapRoad& road : map.roads) {
            if (!road.bridge || road.pts.size() < 2) continue;
            Deck d;
            d.road = &road;
            d.pts = road.pts;
            d.half = road.width * 0.5f;
            if (!shared(road, road.pts.front())) d.pts.front() = d.pts.front() - norm2(d.pts[1] - d.pts[0]) * 8.0f;
            if (!shared(road, road.pts.back())) {
                const size_t n = d.pts.size();
                d.pts.back() = d.pts.back() + norm2(d.pts[n - 1] - d.pts[n - 2]) * 8.0f;
            }
            float s = 0;
            for (size_t i = 0; i < d.pts.size(); i++) {
                d.start.push_back(s);
                if (i + 1 < d.pts.size()) s += len2(d.pts[i + 1] - d.pts[i]);
            }
            d.length = s;
            d.first = d.last = -1;
            for (float u = 0; u <= s; u += 0.5f)
                if (map.inWater(d.at(u, nullptr))) {
                    if (d.first < 0) d.first = u;
                    d.last = u;
                }
            if (d.first >= 0 && d.last - d.first >= 4.0f) {
                decks.push_back(d);
                const P2 a = d.at(d.first, nullptr), z = d.at(d.last, nullptr);
                logf("Ponte %s: (%.1f, %.1f)-(%.1f, %.1f) largo %.1f", road.name.c_str(), a.x, a.z, z.x, z.z, d.half * 2);
            }
        }
    }

    // La bocca di un ponte: dove il muretto del lungarno si interrompe, esattamente fra i due parapetti.
    bool inMouth(const P2& p) const {
        for (const Deck& d : decks)
            for (size_t i = 0; i + 1 < d.pts.size(); i++)
                if (segDist(p, d.pts[i], d.pts[i + 1]) < d.half - kRail) return true;
        return false;
    }

    void quays() {
        const Vec3 brick(0.96f, 0.92f, 0.86f);
        for (const MapPoly& water : map.water) {
            auto ring = [&](const std::vector<P2>& points) {
                const std::vector<P2> back = offsetRing(points, 2.2f), lip = offsetRing(points, 0.45f);
                for (size_t i = 0; i < points.size(); i++) {
                    const size_t j = (i + 1) % points.size();
                    const Edge e = makeEdge(points[i], points[j]);
                    if (e.len < 0.05f) continue;
                    const int parts = std::max(1, (int)std::ceil(e.len / 4.0f));
                    for (int k = 0; k < parts; k++) {
                        const float t0 = (float)k / parts, t1 = (float)(k + 1) / parts;
                        const P2 p0 = e.a + (e.b - e.a) * t0, p1 = e.a + (e.b - e.a) * t1;
                        const P2 q0 = back[i] + (back[j] - back[i]) * t0, q1 = back[i] + (back[j] - back[i]) * t1;
                        const P2 l0 = lip[i] + (lip[j] - lip[i]) * t0, l1 = lip[i] + (lip[j] - lip[i]) * t1;
                        const P2 land = e.n;   // verso terra
                        b.place((p0 + p1) * 0.5f);
                        if (dry((q0 + q1) * 0.5f))
                            b.quad(p0.at(-0.045f), p1.at(-0.045f), q1.at(-0.045f), q0.at(-0.045f), {0, 1, 0}, {0.84f, 0.81f, 0.76f},
                                   MAT_ABBEY_FLOOR);
                        b.wall(p0, p1, -5.0f, -0.04f, land * -1.0f, {0.86f, 0.78f, 0.68f}, MAT_BRICK);
                        // Il filo bagnato sul muro e la schiuma al suo piede.
                        b.wall(p0 - land * 0.012f, p1 - land * 0.012f, kWater - 0.2f, kWater + 0.34f, land * -1.0f, {0.30f, 0.29f, 0.25f},
                               MAT_BRICK);
                        b.foam(p0 - land * 0.02f, p1 - land * 0.02f, land * -1.0f, 1.5f, kWater + 0.006f + 0.001f * (float)(k % 5),
                               e.len * t0 + (float)i * 7.3f);
                        // Il muretto, tolto solo dove sbocca un ponte, al centimetro.
                        auto inner = [&](float u) { return p0 + (p1 - p0) * u; };
                        auto outer = [&](float u) { return l0 + (l1 - l0) * u; };
                        auto open_ = [&](float u) { return inMouth((inner(u) + outer(u)) * 0.5f); };
                        auto boundary = [&](float kept, float cut) {
                            for (int step = 0; step < 10; step++) {
                                const float m = (kept + cut) * 0.5f;
                                (open_(m) ? cut : kept) = m;
                            }
                            return kept;
                        };
                        auto run = [&](float a, float c) {
                            if (c - a < 0.01f) return;
                            const P2 pa = inner(a), pc = inner(c), la = outer(a), lc = outer(c);
                            b.wall(pa, pc, -0.04f, 0.94f, land * -1.0f, brick, MAT_BRICK);
                            b.wall(la, lc, -0.04f, 0.94f, land, brick, MAT_BRICK);
                            const P2 centre = (pa + pc + la + lc) * 0.25f, d = lc - la;
                            b.block(centre.at(1.0f), {len2(d) + 0.06f, 0.13f, 0.62f}, kTwMarble, MAT_MARBLE, std::atan2(-d.z, d.x), 0.04f);
                            const P2 along = norm2(pc - pa);
                            if (a > 0.001f) b.wall(pa, la, -0.04f, 0.94f, along * -1.0f, brick, MAT_BRICK);
                            if (c < 0.999f) b.wall(pc, lc, -0.04f, 0.94f, along, brick, MAT_BRICK);
                            const P2 ca = (pa + la) * 0.5f, cc = (pc + lc) * 0.5f;
                            if (b.playable(centre, 10)) b.solidLine(ca, cc, 30.0f, false);
                            if (b.playable(centre, -6)) b.w.rails.push_back({ca, cc, land, 0.30f});
                        };
                        const int n = std::max(1, (int)std::ceil(len2(p1 - p0) / 0.25f));
                        float from = open_(0.0f) ? -1.0f : 0.0f;
                        for (int s = 1; s <= n; s++) {
                            const float u = (float)s / n, prev = (float)(s - 1) / n;
                            const bool cut = open_(u);
                            if (cut && from >= 0) run(from, boundary(prev, u)), from = -1.0f;
                            else if (!cut && from < 0) from = boundary(u, prev);
                        }
                        if (from >= 0) run(from, 1.0f);
                    }
                }
            };
            ring(water.ring);
            for (const auto& h : water.holes) ring(h);
        }
    }

    void bridges() {
        const Vec3 stone(0.90f, 0.86f, 0.78f);
        for (const Deck& d : decks) {
            float lo = d.last, hi = d.first;   // fin dove arrivano i due parapetti
            for (float k : {-1.0f, 1.0f}) {
                auto rail = [&](float s) {
                    P2 dir;
                    const P2 p = d.at(s, &dir);
                    return p + P2(dir.z, -dir.x) * (k * (d.half - kRail));
                };
                float s0 = -1, s1 = -1;
                for (float s = maxf(0.0f, d.first - 10.0f); s <= minf(d.length, d.last + 10.0f); s += 0.1f)
                    if (map.inWater(rail(s))) {
                        if (s0 < 0) s0 = s;
                        s1 = s;
                    }
                if (s0 < 0) continue;
                // Mezzo metro a terra per parte: li si innestano sul muretto del lungarno.
                s0 = maxf(0.0f, s0 - 0.55f);
                s1 = minf(d.length, s1 + 0.55f);
                lo = minf(lo, s0);
                hi = maxf(hi, s1);
                const int pieces = std::max(1, (int)std::ceil((s1 - s0) / 1.5f));
                for (int i = 0; i < pieces; i++) {
                    const P2 a = rail(s0 + (s1 - s0) * i / pieces), c = rail(s0 + (s1 - s0) * (i + 1) / pieces), mid = (a + c) * 0.5f;
                    const float len = len2(c - a), yaw = std::atan2(-(c.z - a.z), c.x - a.x);
                    b.place(mid);
                    b.block(mid.at(0.47f), {len + 0.05f, 1.02f, 0.36f}, stone, MAT_MARBLE, yaw, 0.03f);
                    b.block(mid.at(1.04f), {len + 0.07f, 0.14f, 0.52f}, kTwMarble, MAT_MARBLE, yaw, 0.05f);
                    if (b.playable(mid, -6)) {
                        const P2 along = norm2(c - a);
                        b.w.rails.push_back({a, c, P2(-along.z, along.x) * k, 0.26f});   // verso il mezzo del ponte
                    }
                    if (b.playable(mid, 10)) b.solidLine(a, c, 30.0f, false);
                }
                for (float s : {s0, s1}) {   // un pilastro chiude l'innesto
                    P2 dir;
                    d.at(s, &dir);
                    const P2 p = rail(s);
                    const float yaw = std::atan2(-dir.z, dir.x);
                    b.place(p);
                    b.block(p.at(0.62f), {0.66f, 1.34f, 0.66f}, stone, MAT_MARBLE, yaw, 0.04f);
                    b.block(p.at(1.36f), {0.80f, 0.16f, 0.80f}, kTwMarble, MAT_MARBLE, yaw, 0.05f);
                }
            }
            if (hi <= lo) continue;
            const float width = d.road->width;
            for (float u = lo - 0.6f; u < hi + 0.6f; u += 3.0f) {
                const float len = minf(3.0f, hi + 0.6f - u);
                P2 dir;
                const P2 mid = d.at(u + len * 0.5f, &dir);
                b.place(mid);
                b.block(mid.at(-0.62f), {len + 0.06f, 1.12f, width}, stone, MAT_MARBLE, std::atan2(-dir.z, dir.x), 0.03f);
            }
            const float half = d.half;
            const int arches = d.road->name.find("Ponte di Mezzo") != std::string::npos ? 1 : 3;
            const float span = (d.last - d.first) / arches;
            const float spring = kWater - 0.15f, under = -1.18f;
            for (int k = 1; k < arches; k++) {   // la schiuma attorno alle pile
                const float s = d.first + span * k;
                P2 dir;
                const P2 c = d.at(s, &dir), side(dir.z, -dir.x);
                const P2 a = c - dir * 1.0f, z = c + dir * 1.0f, across = side * half;
                b.place(c);
                b.foam(a + across, z + across, side, 1.3f, kWater + 0.012f, s * 3.0f);
                b.foam(a - across, z - across, side * -1.0f, 1.3f, kWater + 0.013f, s * 5.0f);
                b.foam(a - across, a + across, dir * -1.0f, 1.1f, kWater + 0.014f, s * 7.0f);
                b.foam(z - across, z + across, dir, 1.1f, kWater + 0.015f, s * 11.0f);
            }
            for (int k = 0; k < arches; k++) {
                const float s0 = d.first + span * k, s1 = s0 + span;
                P2 dir;
                const P2 c = d.at((s0 + s1) * 0.5f, &dir);
                const P2 side(dir.z, -dir.x);
                const float rx = span * 0.5f - 1.0f, ry = under - spring - 0.3f;
                if (rx < 0.8f) continue;
                b.place(c);
                for (float face : {-1.0f, 1.0f}) {
                    const P2 o = c + side * (face * (half - 0.28f));
                    b.arch(o.at(spring), {dir.x, 0, dir.z}, rx, ry, 0.34f, 0.60f, kTwMarble, kTwStone, MAT_MARBLE, arches == 1 ? 33 : 17);
                    const int parts = 16;
                    for (int q = 0; q < parts; q++) {
                        auto curve = [&](int i) {
                            const float x = -span * 0.5f + span * i / parts;
                            const float t = clampf(1.0f - (x / (rx + 0.3f)) * (x / (rx + 0.3f)), 0.0f, 1.0f);
                            return std::make_pair(x, spring + (ry + 0.28f) * std::sqrt(t));
                        };
                        const auto a = curve(q), z = curve(q + 1);
                        const P2 pa = c + dir * a.first + side * (face * half), pz = c + dir * z.first + side * (face * half);
                        b.quad(pa.at(a.second), pz.at(z.second), pz.at(under), pa.at(under), {side.x * face, 0, side.z * face}, stone,
                               MAT_MARBLE);
                        // L'intradosso dell'arcata.
                        if (face < 0) {
                            const P2 qa = c + dir * a.first + side * half, qz = c + dir * z.first + side * half;
                            b.quad(pa.at(a.second), pz.at(z.second), qz.at(z.second), qa.at(a.second), {0, -1, 0}, kTwStone, MAT_MARBLE);
                        }
                    }
                }
                for (float end : {s0, s1}) {
                    P2 d2;
                    const P2 p = d.at(end, &d2);
                    b.block(p.at(-3.1f), {2.4f, 3.9f, width + 1.0f}, kTwStone, MAT_MARBLE, std::atan2(-d2.z, d2.x), 0.35f);
                }
            }
        }
    }
    // Una striscia di strada, ritagliata dove finirebbe in acqua.
    void ribbon(const MapRoad& road) {
        const float y = road.cls == 4 ? 0.004f : road.cls == 2 ? -0.004f : road.cls == 3 ? -0.014f : -0.024f;
        const int mat = road.cls == 4 ? MAT_ASPHALT : road.cls == 2 ? MAT_ABBEY_FLOOR : road.cls == 3 ? MAT_STREET : MAT_COURT_FLOOR;
        const Vec3 tint = road.cls == 4 ? Vec3(0.92f, 0.90f, 0.88f) : Vec3(0.88f, 0.85f, 0.80f);
        const float half = road.width * 0.5f;
        auto rim = [&](const P2& c, const P2& edge) {
            if (road.bridge || dry(edge)) return edge;
            for (int k = 7; k >= 1; k--) {
                const P2 q = c + (edge - c) * (k / 8.0f);
                if (dry(q)) return q;
            }
            return c;
        };
        for (size_t i = 0; i + 1 < road.pts.size(); i++) {
            const P2 a = road.pts[i], z = road.pts[i + 1], dir = norm2(z - a), side(dir.z, -dir.x);
            const float l = len2(z - a);
            const int parts = std::max(1, (int)std::ceil(l / 4.0f));
            P2 pl = rim(a, a + side * half), pr = rim(a, a - side * half);
            for (int k = 1; k <= parts; k++) {
                const P2 c = a + (z - a) * ((float)k / parts);
                const P2 nl = rim(c, c + side * half), nr = rim(c, c - side * half);
                b.place(c);
                b.quad(pl.at(y), pr.at(y), nr.at(y), nl.at(y), {0, 1, 0}, tint, mat);
                pl = nl;
                pr = nr;
            }
        }
        for (const P2& p : road.pts) {   // giunti arrotondati
            b.place(p);
            std::vector<P2> disc;
            for (int k = 0; k < 12; k++) {
                const float ang = TAU * k / 12;
                disc.push_back(rim(p, p + P2(std::cos(ang) * half, std::sin(ang) * half)));
            }
            b.floor(disc, {}, y, tint, mat);
        }
    }

    void areas() {
        for (const MapPoly& s : map.squares) {
            b.place(s.center());
            b.floor(s.ring, s.holes, -0.052f, {0.90f, 0.87f, 0.81f}, MAT_ABBEY_FLOOR);
        }
        for (const MapPoly& g : map.green) {
            b.place(g.center());
            b.floor(g.ring, g.holes, -0.032f, {0.45f, 0.70f, 0.30f}, MAT_SOIL);
        }
    }

    void grass() {
        w.grass.clear();
        Rng r(31);
        for (const MapPoly& g : map.green) {
            if (!b.playable(g.center(), 120)) continue;
            const float area = std::fabs(ringArea(g.ring));
            const int count = (int)minf(area * 2.3f, 60000.0f);
            for (int i = 0; i < count && w.grass.size() < 260000; i++) {
                const P2 p(r.range(g.lo.x, g.hi.x), r.range(g.lo.z, g.hi.z));
                if (!g.contains(p) || !dry(p) || map.buildingAt(p) >= 0) continue;
                const MapRoad* road = nullptr;
                const float d = map.roadDistance(p, nullptr, &road);
                if (road && d < road->width * 0.5f + 0.25f) continue;
                const float noise = fbm(p.x * 0.21f + 5.3f, p.z * 0.21f + 1.9f, 3);
                w.grass.push_back({p.at(-0.05f), clampf(0.20f + (noise - 0.42f) * 0.42f, 0.13f, 0.30f) * r.range(0.85f, 1.15f),
                                   r.range(0, TAU), saturate(fbm(p.x * 0.31f, p.z * 0.31f, 2) * 1.8f - 0.3f)});
            }
        }
    }

    // ------------------------------------------------------------ Mura e confini
    void cityWalls() {
        const Vec3 tint(0.86f, 0.78f, 0.64f);
        struct Piece {
            P2 p0, p1, dir, n;
            float yaw;
            bool dry, gate;
        };
        for (const auto& line : map.walls) {
            std::vector<Piece> pieces;
            for (size_t i = 0; i + 1 < line.size(); i++) {
                const Edge e = makeEdge(line[i], line[i + 1]);
                const int parts = std::max(1, (int)std::ceil(e.len / 3.0f));
                const float step = e.len / parts;
                for (int k = 0; k < parts; k++) {
                    const P2 p0 = e.a + e.dir * (step * k), p1 = e.a + e.dir * (step * (k + 1)), mid = (p0 + p1) * 0.5f;
                    const MapRoad* road = nullptr;
                    const float d = map.roadDistance(mid, nullptr, &road);
                    pieces.push_back({p0, p1, e.dir, e.n, e.yaw(), dry(mid), road && d < road->width * 0.5f + 0.8f});
                }
            }
            auto stands = [&](size_t k) { return k < pieces.size() && pieces[k].dry && !pieces[k].gate; };
            for (size_t k = 0; k < pieces.size(); k++) {
                const Piece& q = pieces[k];
                if (!q.dry) continue;
                const P2 mid = (q.p0 + q.p1) * 0.5f, out = q.n * 0.9f;
                b.place(mid);
                const float base = q.gate ? 4.6f : -0.1f;
                for (float s : {-1.0f, 1.0f}) b.wall(q.p0 + out * s, q.p1 + out * s, base, 10.4f, P2(q.n * s), tint, MAT_COURT_WALL);
                b.quad((q.p0 + out).at(10.4f), (q.p1 + out).at(10.4f), (q.p1 - out).at(10.4f), (q.p0 - out).at(10.4f), {0, 1, 0}, tint,
                       MAT_COURT_WALL);
                if (q.gate)
                    b.quad((q.p0 + out).at(base), (q.p1 + out).at(base), (q.p1 - out).at(base), (q.p0 - out).at(base), {0, -1, 0}, tint,
                           MAT_COURT_WALL);
                b.copy(MOD_MERLON, (mid + q.n * 0.62f).at(10.4f), q.yaw, {1.4f, 1.2f, 1}, tint);
                const bool solid = b.playable(mid, 10);
                if (!q.gate && solid)
                    for (float s : {-1.0f, 1.0f}) b.solidLine(q.p0 + out * s, q.p1 + out * s, 10.4f);
                // Le testate dove il muro finisce o si apre su una via: senza, si entrava fra le due facce.
                for (int end = 0; end < 2 && !q.gate; end++) {
                    const size_t next = end ? k + 1 : k - 1;   // k - 1 con k = 0 va oltre il fondo: non c'e nessuno
                    if (stands(next)) continue;
                    const P2 p = end ? q.p1 : q.p0;
                    const bool underArch = next < pieces.size() && pieces[next].dry;
                    b.wall(p - out, p + out, -0.1f, underArch ? 4.6f : 10.4f, P2(q.dir * (end ? 1.0f : -1.0f)), tint, MAT_COURT_WALL);
                    if (solid) b.solidLine(p - out, p + out, 10.4f);
                }
                // Dove le mura piegano, le due facce si raccordano: sul lato esterno restava una fessura.
                if (k + 1 >= pieces.size() || !pieces[k + 1].dry || len2(pieces[k + 1].n - q.n) < 0.02f) continue;
                const Piece& r = pieces[k + 1];
                for (float s : {-1.0f, 1.0f}) {
                    const P2 from = q.p1 + out * s, to = r.p0 + r.n * (0.9f * s);
                    if (len2(to - from) < 0.03f) continue;
                    b.wall(from, to, q.gate || r.gate ? 4.6f : -0.1f, 10.4f, P2((q.n + r.n) * (0.5f * s)), tint, MAT_COURT_WALL);
                    b.quad(from.at(10.4f), to.at(10.4f), q.p1.at(10.4f), q.p1.at(10.4f), {0, 1, 0}, tint, MAT_COURT_WALL);
                    if (!q.gate && !r.gate && solid) b.solidLine(from, to, 10.4f);
                }
            }
        }
    }
    // Il confine della zona giocabile: un muro invisibile e, sulle strade, una barricata di macerie.
    void bounds() {
        const P2 c[4] = {{b.area[0], b.area[1]}, {b.area[2], b.area[1]}, {b.area[2], b.area[3]}, {b.area[0], b.area[3]}};
        for (int i = 0; i < 4; i++) b.solidLine(c[i], c[(i + 1) % 4], 30.0f, false);
        for (const MapRoad& road : map.roads) {
            for (size_t i = 0; i + 1 < road.pts.size(); i++) {
                const bool a = b.playable(road.pts[i]), z = b.playable(road.pts[i + 1]);
                if (a == z) continue;
                P2 in = a ? road.pts[i] : road.pts[i + 1], out = a ? road.pts[i + 1] : road.pts[i];
                for (int k = 0; k < 12; k++) {
                    const P2 mid = (in + out) * 0.5f;
                    (b.playable(mid) ? in : out) = mid;
                }
                const P2 dir = norm2(road.pts[i + 1] - road.pts[i]), side(dir.z, -dir.x);
                const P2 at_ = in - norm2(out - in) * 0.8f;
                if (!dry(at_) || map.buildingAt(at_) >= 0) continue;
                b.place(at_);
                for (float u = -road.width * 0.5f; u < road.width * 0.5f; u += 0.9f) {
                    const P2 p = at_ + side * (u + 0.45f) + dir * b.rng.range(-0.3f, 0.3f);
                    const float tall = b.rng.range(0.4f, 1.3f);
                    b.put(MESH_ROCK2, p.at(tall * 0.35f), {1.2f, tall, 1.2f}, {0.72f, 0.66f, 0.58f}, MAT_RUIN, b.rng.range(0, TAU));
                    if (b.rng.f() < 0.4f)
                        b.block(p.at(tall * 0.75f), {1.6f, 0.14f, 0.18f}, {0.55f, 0.40f, 0.28f}, MAT_WOOD, b.rng.range(0, TAU), 0.02f, 0,
                                b.rng.range(-0.5f, 0.5f));
                }
            }
        }
    }

    // ------------------------------------------------------------ Alberi e arredo
    bool freeSpot(const P2& p, float clear) const {
        if (!dry(p) || map.buildingAt(p) >= 0) return false;
        for (const P2 d : {P2(clear, 0), P2(-clear, 0), P2(0, clear), P2(0, -clear)})
            if (map.buildingAt(p + d) >= 0 || !dry(p + d)) return false;
        return true;
    }

    static bool openLawn(const P2& p) {   // il prato dei Miracoli e Piazza dei Cavalieri restano sgombri
        return (p.x > -660 && p.x < -370 && p.z > 735 && p.z < 920) || (p.x > -165 && p.x < -70 && p.z > 345 && p.z < 420);
    }

    void tree(const P2& p, int kind) {
        const ModuleId id = kind == 2 ? MOD_CYPRESS : kind == 1 ? MOD_PINE : MOD_PLANE_TREE;
        b.place(p);
        const float size = b.rng.range(0.80f, 1.18f), turn = b.rng.range(0, TAU);
        const Vec3 tint = Vec3(1, 1, 1) * b.rng.range(0.85f, 1.12f);
        b.copy(id, p.at(-0.06f), turn, {size, size, size}, tint);
        b.copy(MOD_TREE_FAR, p.at(-0.06f), turn, {size * (kind == 2 ? 0.35f : 1.0f), size * (kind == 1 ? 1.25f : 1.0f), size * (kind == 2 ? 0.35f : 1.0f)}, tint);
        if (b.playable(p, 5)) b.solidCircle(p, 0.32f * size, 6.0f);
    }

    void vegetation() {
        for (const P2& p : map.trees)
            if (!openLawn(p) && freeSpot(p, 0.8f)) tree(p, b.rng.f() < 0.6f ? 0 : 1);
        for (const auto& row : map.treeRows)
            for (size_t i = 0; i + 1 < row.size(); i++) {
                const Edge e = makeEdge(row[i], row[i + 1]);
                for (float u = 3.0f; u < e.len; u += 8.0f) {
                    const P2 p = e.a + e.dir * u;
                    if (!openLawn(p) && freeSpot(p, 0.8f)) tree(p, 0);
                }
            }
        Rng r(77);
        for (const MapPoly& g : map.green) {
            const float area = std::fabs(ringArea(g.ring));
            if (area < 150) continue;
            const int count = (int)minf(area / 190.0f, 160.0f);
            for (int i = 0; i < count; i++) {
                const P2 p(r.range(g.lo.x, g.hi.x), r.range(g.lo.z, g.hi.z));
                if (!g.contains(p) || openLawn(p) || !freeSpot(p, 1.6f)) continue;
                const MapRoad* road = nullptr;
                const float d = map.roadDistance(p, nullptr, &road);
                if (road && d < road->width * 0.5f + 2.0f) continue;
                const float pick = r.f();
                tree(p, pick < 0.55f ? 0 : pick < 0.82f ? 1 : 2);
            }
        }
    }

    void furniture() {
        Rng r(123);
        std::vector<P2> lamps, cars;   // un'auto non sta dentro un lampione
        auto clearOf = [](const std::vector<P2>& list, const P2& p) {
            for (const P2& q : list)
                if (len2(p - q) < 2.5f) return false;
            return true;
        };
        for (const MapRoad& road : map.roads) {
            if (road.cls < 2 || road.bridge) continue;
            const bool wide = road.cls == 4;
            float nextLamp = r.range(3, 14), nextCar = r.range(10, 60), side = 1, run = 0;
            for (size_t i = 0; i + 1 < road.pts.size(); i++) {
                const Edge e = makeEdge(road.pts[i], road.pts[i + 1]);
                const float from = run;
                run += e.len;
                for (; nextLamp < run; nextLamp += 21.0f, side = -side) {
                    const float u = nextLamp - from;
                    const P2 p = e.a + e.dir * u + e.n * (side * (road.width * 0.5f - 0.35f));
                    if (!b.playable(p) || !freeSpot(p, 0.45f) || !clearOf(cars, p)) continue;
                    const long long key = (long long)std::floor(p.x / 11.0f) * 100000LL + (long long)std::floor(p.z / 11.0f);
                    if (!lampCells.insert(key).second) continue;
                    b.place(p);
                    const bool lit = r.f() < 0.72f;
                    b.copy(MOD_STREET_LAMP, p.at(-0.02f), 0, {1, 1, 1});
                    b.copy(MOD_LAMP_GLASS, p.at(-0.02f), 0, {1, 1, 1}, lit ? Vec3(1, 1, 1) : Vec3(0.12f, 0.14f, 0.2f), lit ? 6.0f : 0.0f);
                    b.solidCircle(p, 0.2f, 5.0f);
                    lamps.push_back(p);
                    if (lit) b.light(p.at(4.4f), {2.6f, 1.7f, 0.8f}, 13.0f);
                }
                for (; wide && nextCar < run; nextCar += 57.0f) {
                    if (r.f() > 0.45f) continue;
                    const float s = r.f() < 0.5f ? 1.0f : -1.0f;
                    const P2 p = e.a + e.dir * (nextCar - from) + e.n * (s * (road.width * 0.5f - 1.35f));
                    if (!b.playable(p) || !freeSpot(p, 1.4f) || map.onBridge(p, 3.0f) || !clearOf(lamps, p) || !clearOf(cars, p)) continue;
                    cars.push_back(p);
                    const float yaw = std::atan2(e.dir.x, e.dir.z) + (s > 0 ? 0.0f : PI) + r.range(-0.08f, 0.08f);
                    static const Vec3 paint[5] = {{0.55f, 0.06f, 0.05f}, {0.80f, 0.80f, 0.82f}, {0.07f, 0.09f, 0.14f}, {0.30f, 0.33f, 0.36f}, {0.10f, 0.22f, 0.38f}};
                    b.place(p);
                    b.copy(MOD_CAR, p.at(0), yaw, {1, 1, 1}, paint[r.irange(0, 4)]);
                    w.addBox(p.x, p.z, 0.98f, 2.12f, yaw, 1.45f, false);
                }
            }
        }
    }
};

}  // namespace

bool isLandmark(const MapBuilding& m) {
    if (m.name.empty()) return false;
    // Solo quelli che landmarks.cpp sa davvero costruire: gli altri restano edifici normali.
    static const char* names[] = {"Torre di Pisa",
                                  "Logge dei Banchi",
                                  "Cattedrale di Santa Maria Assunta",
                                  "Battistero di San Giovanni",
                                  "Camposanto Monumentale",
                                  "Santa Maria della Spina",
                                  "Chiesa di Santo Stefano dei Cavalieri",
                                  "Chiesa di San Michele in Borgo",
                                  "Chiesa di San Paolo a Ripa d'Arno"};
    for (const char* n : names)
        if (m.name == n) return true;
    return false;
}

void buildCity(CityBuilder& b) {
    Town t(b);
    t.ground();
    t.areas();
    for (const MapRoad& road : b.w.map.roads) t.ribbon(road);
    t.findDecks();
    t.quays();
    t.bridges();
    t.findArcades();
    for (int i = 0; i < (int)b.w.map.buildings.size(); i++) t.building(i);
    t.cityWalls();   // prima dei muri di chiusura, che vi si appoggiano
    buildClosures(b, t.height);
    t.bounds();
    t.vegetation();
    t.furniture();
    t.grass();
}
