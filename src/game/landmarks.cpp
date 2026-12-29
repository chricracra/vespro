// I monumenti modellati a mano sulle piante vere, e gli oggetti della storia.
#include <algorithm>
#include "city.h"

namespace {

const Vec3 kLmMarble(0.93f, 0.91f, 0.86f), kLmGrey(0.52f, 0.54f, 0.58f), kLmStone(0.80f, 0.76f, 0.70f);
const Vec3 kLmGold(0.86f, 0.68f, 0.30f), kLmIron(0.30f, 0.27f, 0.25f), kLmCandle(1.0f, 0.66f, 0.28f);

// Il rettangolo piu stretto attorno a una pianta: centro, asse lungo (yaw) e semilati.
struct Rect {
    P2 c;
    float yaw = 0, hx = 0, hz = 0;   // hx lungo l'asse X locale (il lato lungo)
};

Rect minRect(const std::vector<P2>& ring) {
    Rect best;
    float area = 1e18f;
    for (size_t i = 0; i < ring.size(); i++) {
        const P2 u = norm2(ring[(i + 1) % ring.size()] - ring[i]);
        if (len2(u) < 0.5f) continue;
        const P2 v(-u.z, u.x);
        float u0 = 1e18f, u1 = -1e18f, v0 = 1e18f, v1 = -1e18f;
        for (const P2& p : ring) {
            u0 = minf(u0, dot2(p, u));
            u1 = maxf(u1, dot2(p, u));
            v0 = minf(v0, dot2(p, v));
            v1 = maxf(v1, dot2(p, v));
        }
        const float a = (u1 - u0) * (v1 - v0);
        if (a >= area) continue;
        area = a;
        const bool swap = (v1 - v0) > (u1 - u0);
        const P2 along = swap ? v : u;
        best.c = u * ((u0 + u1) * 0.5f) + v * ((v0 + v1) * 0.5f);
        best.hx = (swap ? v1 - v0 : u1 - u0) * 0.5f;
        best.hz = (swap ? u1 - u0 : v1 - v0) * 0.5f;
        // yawRight(yaw) = asse lungo.
        best.yaw = std::atan2(-along.z, along.x);
    }
    return best;
}

void lumino(CityBuilder& b, const Vec3& p, float size = 0.075f) {
    b.put(MESH_BOX, p, {size, size * 1.35f, size}, b.shade(kLmCandle, 0.12f), MAT_PLAIN, 0, 0, 0, LOD_ALL, L_LUMINI);
}

// Le Logge di Banchi: pilastri, arcate aperte e il piano dell'Archivio.
void logge(CityBuilder& b, const MapBuilding& m) {
    const Rect r = minRect(m.ring);
    b.place(r.c);
    b.framed = true;
    b.frame = {r.c.at(0), r.yaw};
    const float hx = r.hx - 0.6f, hz = r.hz - 0.6f, spring = 5.4f;
    const Vec3 stone(0.84f, 0.79f, 0.68f);
    auto pillar = [&](float x, float z) {
        b.block({x, 0.25f, z}, {1.45f, 0.5f, 1.45f}, kLmStone, MAT_MARBLE, 0, 0.08f);
        b.block({x, spring * 0.5f, z}, {1.1f, spring, 1.1f}, stone, MAT_MARBLE, 0, 0.09f);
        b.block({x, spring + 0.12f, z}, {1.42f, 0.26f, 1.42f}, kLmMarble, MAT_MARBLE, 0, 0.07f);
        b.solidCircle(b.frame.point2(x, z), 0.72f, 9.0f, true);
    };
    auto side = [&](float x0, float z0, float x1, float z1) {
        const float len = std::sqrt((x1 - x0) * (x1 - x0) + (z1 - z0) * (z1 - z0));
        const int bays = std::max(1, (int)(len / 6.0f + 0.5f));
        const Vec3 dir((x1 - x0) / len, 0, (z1 - z0) / len);
        for (int i = 0; i <= bays; i++) pillar(x0 + (x1 - x0) * i / bays, z0 + (z1 - z0) * i / bays);
        for (int i = 0; i < bays; i++) {
            const float t = (i + 0.5f) / bays, w = len / bays;
            const Vec3 mid(x0 + (x1 - x0) * t, spring, z0 + (z1 - z0) * t);
            b.arch(mid, dir, w * 0.5f - 0.55f, 1.7f, 0.42f, 0.9f, kLmMarble, stone, MAT_MARBLE, 17);
            // Pennacchi fino alla cornice.
            const Vec3 n = normalize(cross(Vec3(0, 1, 0), dir)) * 0.4f;
            const float rx = w * 0.5f - 0.13f;
            for (int k = 0; k < 14; k++) {
                auto curve = [&](int q) {
                    const float u = -w * 0.5f + w * q / 14.0f;
                    return std::make_pair(u, spring + 2.1f * std::sqrt(clampf(1.0f - u * u / (rx * rx), 0.0f, 1.0f)));
                };
                const auto p = curve(k), q = curve(k + 1);
                for (float face : {-1.0f, 1.0f}) {
                    const Vec3 o = Vec3(mid.x, 0, mid.z) + n * face;
                    b.quad(o + dir * p.first + Vec3(0, p.second, 0), o + dir * q.first + Vec3(0, q.second, 0),
                           o + dir * q.first + Vec3(0, 8.1f, 0), o + dir * p.first + Vec3(0, 8.1f, 0), n * (face * 2.5f), stone, MAT_MARBLE);
                }
            }
            // Il piano alto: finestre con timpano.
            const Vec3 o(mid.x, 0, mid.z);
            const Vec3 out = normalize(cross(Vec3(0, 1, 0), dir));
            const float yaw = std::atan2(-dir.z, dir.x);
            for (float face : {-1.0f, 1.0f}) {
                const Vec3 p = o + out * (0.43f * face);
                b.block(p + Vec3(0, 10.3f, 0), {1.5f, 2.3f, 0.06f}, {0.14f, 0.17f, 0.23f}, MAT_GLOSS, yaw, 0.01f);
                for (float s : {-0.86f, 0.86f})
                    b.block(p + dir * s + Vec3(0, 10.3f, 0), {0.2f, 2.55f, 0.16f}, kLmMarble, MAT_MARBLE, yaw, 0.03f);
                b.block(p + Vec3(0, 11.62f, 0), {2.2f, 0.2f, 0.26f}, kLmMarble, MAT_MARBLE, yaw, 0.05f);
                b.block(p + Vec3(0, 9.02f, 0), {2.2f, 0.18f, 0.28f}, kLmMarble, MAT_MARBLE, yaw, 0.04f);
                for (float u = -w * 0.5f + 0.3f; u < w * 0.5f; u += 0.5f) lumino(b, p + dir * u + out * (face * 0.12f) + Vec3(0, 8.55f, 0));
            }
            b.wall(P2(o - dir * (w * 0.5f) + out * 0.4f), P2(o + dir * (w * 0.5f) + out * 0.4f), 8.1f, 12.6f, P2(out), stone, MAT_PLASTER);
            b.wall(P2(o - dir * (w * 0.5f) - out * 0.4f), P2(o + dir * (w * 0.5f) - out * 0.4f), 8.1f, 12.6f, P2(out * -1.0f), stone, MAT_PLASTER);
        }
        const float yaw = std::atan2(-dir.z, dir.x);
        const Vec3 c((x0 + x1) * 0.5f, 0, (z0 + z1) * 0.5f);
        b.block(c + Vec3(0, 8.25f, 0), {len + 1.3f, 0.35f, 1.15f}, kLmMarble, MAT_MARBLE, yaw, 0.1f);
        b.block(c + Vec3(0, 12.75f, 0), {len + 1.5f, 0.45f, 1.35f}, kLmMarble, MAT_MARBLE, yaw, 0.12f);
    };
    side(-hx, -hz, hx, -hz);
    side(hx, -hz, hx, hz);
    side(hx, hz, -hx, hz);
    side(-hx, hz, -hx, -hz);
    // Soffitto, pavimento di lastre e tetto.
    b.quad({-hx, 8.05f, -hz}, {hx, 8.05f, -hz}, {hx, 8.05f, hz}, {-hx, 8.05f, hz}, {0, -1, 0}, {0.62f, 0.52f, 0.40f}, MAT_WOOD);
    b.quad({-hx - 0.5f, 0.02f, -hz - 0.5f}, {hx + 0.5f, 0.02f, -hz - 0.5f}, {hx + 0.5f, 0.02f, hz + 0.5f}, {-hx - 0.5f, 0.02f, hz + 0.5f},
           {0, 1, 0}, kLmStone, MAT_ABBEY_FLOOR);
    for (float s : {-1.0f, 1.0f}) {
        const Vec3 a(-hx - 0.7f, 13.0f, s * (hz + 0.7f)), c(hx + 0.7f, 13.0f, s * (hz + 0.7f)), d(hx - hz * 0.7f, 15.4f, 0),
            e(-hx + hz * 0.7f, 15.4f, 0);
        b.quad(a, c, d, e, normalize(Vec3(0, hz, s * 2.4f)), {0.92f, 0.82f, 0.74f}, MAT_ROOF);
        const Vec3 f(s * (hx + 0.7f), 13.0f, -hz - 0.7f), g(s * (hx + 0.7f), 13.0f, hz + 0.7f), h(s * (hx - hz * 0.7f), 15.4f, 0);
        b.quad(f, g, h, h, normalize(Vec3(s * 2.4f, hz, 0)), {0.92f, 0.82f, 0.74f}, MAT_ROOF);
    }
    b.light({0, 6.5f, 0}, {1.7f, 1.05f, 0.5f}, 16.0f);
    b.framed = false;
    b.w.lights.back().pos = b.frame.point(0, 6.5f, 0);
}

// ---- La Torre, a pezzi (si disegna a parte per poterla raddrizzare).
void leaningTower(World& w, float radius) {
    w.tower.clear();
    auto part = [&](MeshId mesh, const Vec3& pos, const Vec3& size, const Vec3& tint, MatId mat, float yaw = 0, float glow = 0, float roll = 0) {
        w.tower.push_back({mesh, scaling(size) * rotZ(roll) * rotY(yaw) * translation(pos), tint, mat, glow});
    };
    // Per la Luminara la Torre si disegna tutta di lumini: archi e cornicioni.
    auto lamp = [&](const Vec3& pos, float yaw) { part(MESH_BOX, pos, {0.16f, 0.23f, 0.16f}, {1.0f, 0.42f, 0.08f}, MAT_PLAIN, yaw, 2.2f); };
    auto archLamps = [&](float a, float r, float spring, float half, int n) {
        const Vec3 out = yawDir(a), along = yawRight(a);
        for (int k = 0; k <= n; k++) {
            const float t = PI * k / n;
            lamp(out * r + along * (std::cos(t) * half) + Vec3(0, spring + std::sin(t) * half, 0), a);
        }
    };
    auto ringLamps = [&](float r, float y, int n) {
        for (int i = 0; i < n; i++) lamp(yawDir(TAU * i / n) * r + Vec3(0, y, 0), TAU * i / n);
    };
    // La fondazione scende sotto terra: inclinandosi la Torre non deve staccarsi dal prato.
    part(MESH_CYL, {0, -0.7f, 0}, {radius * 2.28f, 1.7f, radius * 2.28f}, kLmGrey, MAT_MARBLE);
    // Ordine di base: fusto pieno con arcate cieche.
    part(MESH_CYL, {0, 0.4f, 0}, {radius * 2.3f, 0.8f, radius * 2.3f}, kLmStone, MAT_MARBLE);
    part(MESH_CYL, {0, 5.6f, 0}, {radius * 2.0f, 10.4f, radius * 2.0f}, kLmMarble, MAT_MARBLE);
    for (float y : {3.0f, 5.4f}) part(MESH_CYL, {0, y, 0}, {radius * 2.02f, 0.34f, radius * 2.02f}, kLmGrey, MAT_MARBLE);
    const int bays = 15;
    for (int i = 0; i < bays; i++) {
        const float a = (i + 0.5f) * TAU / bays + PI;   // la porta guarda verso chi arriva
        const Vec3 out = yawDir(a);
        const Vec3 colAt = yawDir(a + PI / bays) * (radius + 0.12f);
        part(MESH_CYL, colAt + Vec3(0, 4.3f, 0), {0.55f, 7.2f, 0.55f}, kLmMarble, MAT_MARBLE);
        part(MESH_BOX, colAt + Vec3(0, 8.0f, 0), {0.85f, 0.4f, 0.85f}, kLmMarble, MAT_MARBLE, a + PI / bays);
        const float chord = 2.0f * radius * std::sin(PI / bays);
        part(MESH_ARCH, out * (radius + 0.04f) + Vec3(0, 8.2f, 0), {chord * 1.04f, chord * 1.04f, 0.35f}, kLmGrey, MAT_MARBLE, a);
        archLamps(a, radius + 0.32f, 8.2f, chord * 0.52f, 9);
        // La losanga intarsiata sotto ogni arco cieco.
        part(MESH_BOX, out * (radius + 0.02f) + Vec3(0, 7.6f, 0), {0.78f, 0.78f, 0.1f}, kLmGrey, MAT_MARBLE, a, 0, PI * 0.25f);
        part(MESH_BOX, out * (radius + 0.07f) + Vec3(0, 7.6f, 0), {0.46f, 0.46f, 0.1f}, {0.58f, 0.26f, 0.18f}, MAT_MARBLE, a, 0, PI * 0.25f);
    }
    const Vec3 door = yawDir(PI) * (radius + 0.02f);
    part(MESH_BOX, door + Vec3(0, 2.1f, 0), {2.0f, 3.4f, 0.3f}, {0.04f, 0.03f, 0.03f}, MAT_PLAIN);
    part(MESH_ARCH, door + Vec3(0, 3.8f, -0.1f), {2.6f, 2.6f, 0.45f}, kLmMarble, MAT_MARBLE);
    for (float s : {-1.15f, 1.15f}) part(MESH_BOX, door + Vec3(s, 2.1f, -0.1f), {0.3f, 3.5f, 0.4f}, kLmMarble, MAT_MARBLE);

    // Sei ordini di logge.
    float y = 10.8f;
    for (int level = 0; level < 6; level++, y += 5.6f) {
        part(MESH_CYL, {0, y + 0.25f, 0}, {radius * 2.14f, 0.5f, radius * 2.14f}, kLmMarble, MAT_MARBLE);
        part(MESH_CYL, {0, y + 2.9f, 0}, {(radius - 1.25f) * 2, 5.0f, (radius - 1.25f) * 2}, {0.62f, 0.59f, 0.53f}, MAT_MARBLE);
        const int columns = 30;
        const float chord = 2.0f * radius * std::sin(PI / columns);
        for (int i = 0; i < columns; i++) {
            const float a = i * TAU / columns + level * 0.06f;
            const Vec3 p = yawDir(a) * (radius - 0.12f);
            part(MESH_CYL, p + Vec3(0, y + 2.25f, 0), {0.34f, 3.5f, 0.34f}, kLmMarble, MAT_MARBLE);
            part(MESH_BOX, p + Vec3(0, y + 4.1f, 0), {0.52f, 0.25f, 0.52f}, kLmMarble, MAT_MARBLE, a);
            const float am = a + PI / columns;
            part(MESH_ARCH, yawDir(am) * (radius - 0.14f) + Vec3(0, y + 4.2f, 0), {chord * 1.08f, chord * 1.08f, 0.4f}, kLmMarble,
                 MAT_MARBLE, am);
            archLamps(am, radius + 0.12f, y + 4.2f, chord * 0.5f, 5);
        }
        ringLamps(radius * 1.075f + 0.06f, y + 0.66f, 66);
        part(MESH_CYL, {0, y + 5.25f, 0}, {radius * 2.05f, 0.45f, radius * 2.05f}, kLmGrey, MAT_MARBLE);
    }
    // Cella campanaria.
    const float top = radius - 1.7f;
    part(MESH_CYL, {0, y + 0.25f, 0}, {radius * 2.14f, 0.5f, radius * 2.14f}, kLmMarble, MAT_MARBLE);
    part(MESH_CYL, {0, y + 3.6f, 0}, {top * 2, 6.6f, top * 2}, kLmMarble, MAT_MARBLE);
    for (int i = 0; i < 8; i++) {
        const float a = i * TAU / 8 + PI;
        part(MESH_BOX, yawDir(a) * top + Vec3(0, y + 2.9f, 0), {1.7f, 3.4f, 0.35f}, {0.05f, 0.04f, 0.04f}, MAT_PLAIN, a);
        part(MESH_ARCH, yawDir(a) * (top + 0.06f) + Vec3(0, y + 4.6f, 0), {2.2f, 2.2f, 0.45f}, kLmGrey, MAT_MARBLE, a);
        part(MESH_SPHERE, yawDir(a) * (top + 0.1f) + Vec3(0, y + 3.6f, 0), {0.9f, 1.1f, 0.9f}, {0.75f, 0.55f, 0.25f}, MAT_GOLD);
        archLamps(a, top + 0.34f, y + 4.6f, 1.1f, 8);
    }
    ringLamps(radius * 1.075f + 0.06f, y + 0.66f, 66);
    ringLamps(top + 0.55f, y + 7.5f, 36);
    part(MESH_CYL, {0, y + 7.1f, 0}, {(top + 0.4f) * 2, 0.5f, (top + 0.4f) * 2}, kLmMarble, MAT_MARBLE);
    for (int i = 0; i < 20; i++) {
        const float a = i * TAU / 20;
        part(MESH_BOX, yawDir(a) * (top + 0.2f) + Vec3(0, y + 7.7f, 0), {0.25f, 0.8f, 0.25f}, kLmMarble, MAT_MARBLE, a);
    }
    part(MESH_CYL, {0, y + 9.0f, 0}, {0.14f, 3.0f, 0.14f}, kLmGold, MAT_GOLD);
    part(MESH_SPHERE, {0, y + 10.6f, 0}, {0.6f, 0.6f, 0.6f}, kLmGold, MAT_GOLD);
}

// I rottami del Pendolo Isocrono.
void wreck(CityBuilder& b, const Vec3& c) {
    World& w = b.w;
    b.place(c);
    b.put(MESH_CYL, {c.x, 0.08f, c.z}, {5.0f, 0.16f, 5.0f}, {0.55f, 0.56f, 0.60f}, MAT_METAL);
    b.put(MESH_CYL, {c.x, 0.18f, c.z}, {3.9f, 0.08f, 3.9f}, kLmGold * 0.8f, MAT_GOLD);
    auto ring = [&](const Vec3& p, float d, float yaw, float pitch, const Vec3& tint, MatId mat) {
        b.put(MESH_ARCH, p, {d, d, 0.22f}, tint, mat, yaw, pitch);
        b.put(MESH_ARCH, p, {d, d, 0.22f}, tint, mat, yaw, pitch, PI);
    };
    ring({c.x, 2.1f, c.z}, 4.2f, 0.5f, 0, kLmGold, MAT_GOLD);
    ring({c.x, 2.1f, c.z}, 3.4f, 1.9f, 0.45f, {0.6f, 0.62f, 0.68f}, MAT_METAL);
    w.fallen.clear();
    auto fall = [&](MeshId id, const Vec3& p, const Vec3& size, const Vec3& tint, float yaw, float pitch, float roll) {
        w.fallen.push_back({id, scaling(size) * rotZ(roll) * rotX(pitch) * rotY(yaw) * translation(p), tint, MAT_METAL, 0});
    };
    for (float roll : {0.0f, PI}) fall(MESH_ARCH, {c.x + 2.6f, 0.3f, c.z - 0.8f}, {2.8f, 2.8f, 0.22f}, {0.6f, 0.62f, 0.68f}, 0.9f, 1.42f, roll);
    b.put(MESH_CYL, {c.x + 0.25f, 2.6f, c.z}, {0.1f, 3.0f, 0.1f}, {0.6f, 0.62f, 0.68f}, MAT_METAL, 0, 0, 0.18f);
    b.put(MESH_SPHERE, {c.x - 0.05f, 1.0f, c.z}, {0.9f, 0.9f, 0.9f}, kLmGold, MAT_GOLD);
    for (float s : {-1.0f, 1.0f}) {
        b.block({c.x + s * 2.3f, 1.3f, c.z + 0.6f * s}, {0.3f, 2.6f, 0.3f}, {0.5f, 0.52f, 0.58f}, MAT_METAL, 0, 0.05f, 0, s * 0.12f);
        b.put(MESH_BOX, {c.x + s * 2.5f, 2.7f, c.z + 0.6f * s}, {0.34f, 0.2f, 0.34f}, {0.3f, 0.85f, 1.0f}, MAT_PLAIN, 0, 0, 0, LOD_ALL,
              L_LUMINI);
    }
    for (int i = 0; i < 16; i++) {   // schegge e cavi
        const float a = b.rng.range(0, TAU), d = b.rng.range(2.4f, 4.4f);
        const float len = b.rng.range(0.15f, 0.7f), wide = b.rng.range(0.08f, 0.35f);
        fall(MESH_BOX, {c.x + std::sin(a) * d, 0.06f, c.z + std::cos(a) * d}, {len, 0.08f, wide}, {0.5f, 0.5f, 0.55f}, a, 0, 0);
    }
    b.light({c.x, 2.0f, c.z}, {0.6f, 2.0f, 3.2f}, 12.0f);
}

// Il Pendolo ai piedi della Torre (la sfera la disegna la scena, perche oscilla).
void pendulumFrame(CityBuilder& b, const Vec3& c) {
    b.place(c);
    for (float s : {-2.2f, 2.2f}) {
        b.block({c.x + s, 2.6f, c.z}, {0.3f, 5.2f, 0.3f}, kLmGold, MAT_GOLD, 0, 0.06f);
        b.block({c.x + s, 0.2f, c.z}, {0.8f, 0.4f, 0.8f}, kLmStone, MAT_MARBLE);
        b.solidCircle({c.x + s, c.z}, 0.3f, 5.2f);
    }
    b.put(MESH_ARCH, {c.x, 5.2f, c.z}, {4.7f, 2.6f, 0.3f}, kLmGold, MAT_GOLD);
}

// Lumini a terra e sui parapetti: dove qualcuno ha pregato.
void candles(CityBuilder& b, const Vec3& at_) {
    b.place(at_);
    for (int i = 0; i < 6; i++) {
        const float x = at_.x + b.rng.range(-0.45f, 0.45f), z = at_.z + b.rng.range(-0.45f, 0.45f), h = b.rng.range(0.15f, 0.5f);
        b.put(MESH_CYL, {x, h * 0.5f, z}, {0.08f, h, 0.08f}, {0.86f, 0.80f, 0.66f}, MAT_BONE);
        lumino(b, {x, h + 0.05f, z}, 0.05f);
    }
    b.light(at_ + Vec3(0, 0.9f, 0), {1.7f, 0.9f, 0.32f}, 6.0f);
}

void brazier(CityBuilder& b, const Vec3& p) {
    b.place(p);
    b.put(MESH_CYL, p + Vec3(0, 0.6f, 0), {0.18f, 1.2f, 0.18f}, kLmIron, MAT_METAL);
    b.block(p + Vec3(0, 0.08f, 0), {0.7f, 0.16f, 0.7f}, kLmIron, MAT_METAL);
    b.put(MESH_LIMB, p + Vec3(0, 1.35f, 0), {0.8f, 0.45f, 0.8f}, kLmIron, MAT_METAL);
    b.put(MESH_CYL, p + Vec3(0, 1.56f, 0), {0.86f, 0.05f, 0.86f}, kLmIron, MAT_METAL);
    b.put(MESH_ROCK3, p + Vec3(0, 1.55f, 0), {0.55f, 0.24f, 0.55f}, {1.0f, 0.55f, 0.20f}, MAT_PLAIN, 0, 0, 0, LOD_ALL, L_WINDOW);
    b.solidCircle(P2(p), 0.4f, 1.6f);
    b.light(p + Vec3(0, 2.0f, 0), {3.2f, 1.45f, 0.45f}, 11.0f, 1.0f);
}

void storyProps(CityBuilder& b) {
    World& w = b.w;
    wreck(b, w.wreck);
    pendulumFrame(b, w.bellPos);
    // Il Ponte di Mezzo addobbato per il Gioco del Ponte: stendardi e bracieri lungo i parapetti.
    const Arena& a = w.arenas[0];
    const P2 c(a.x, a.z), f(std::sin(a.yaw), std::cos(a.yaw)), side(f.z, -f.x);
    for (int i = -2; i <= 2; i++)
        for (float s : {-1.0f, 1.0f}) {
            const P2 p = c + f * (i * 13.5f) + side * (s * (a.hx - 0.3f));
            if (i % 2 == 0) {
                brazier(b, p.at(0));
            } else {
                b.place(p);
                b.put(MESH_CYL, p.at(2.4f), {0.14f, 4.8f, 0.14f}, {0.7f, 0.6f, 0.5f}, MAT_WOOD);
                b.block(p.at(4.7f), {1.3f, 0.1f, 0.1f}, kLmGold, MAT_GOLD, a.yaw);
                b.put(MESH_SPHERE, p.at(4.9f), {0.2f, 0.28f, 0.2f}, kLmGold, MAT_GOLD);
                b.solidCircle(p, 0.2f, 4.8f);
                w.banners.push_back({p.at(4.65f), a.yaw});   // il drappo e simulato
            }
        }
    for (const P2 d : {P2(-1.8f, 1.2f), P2(1.6f, 1.8f)}) candles(b, P2(w.lanterns[0].pos) .at(0) + d.at(0) * 2.0f);
}

}  // namespace

void buildLandmarks(CityBuilder& b) {
    for (const MapBuilding& m : b.w.map.buildings) {
        if (!isLandmark(m)) continue;
        if (m.name == "Logge dei Banchi") logge(b, m);
        else buildMonument(b, m);
    }
    leaningTower(b.w, 7.7f);
    b.w.addCircle(b.w.towerBase.x, b.w.towerBase.z, 8.4f, 60.0f, true);
    storyProps(b);
}
