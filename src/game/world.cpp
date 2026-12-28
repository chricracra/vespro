// Pisa alle 21:17: Corso Italia, i Lungarni, il Ponte di Mezzo, Borgo Stretto, Piazza dei Cavalieri, i Miracoli.
// Il percorso corre lungo +Z; le facciate dei palazzi fanno da confine.
#include "world.h"
#include <algorithm>
#include "story.h"

namespace {

constexpr float kX0 = -48.0f, kZ0 = -16.0f;
constexpr int kNX = 97, kNZ = 477;
constexpr int kBands = 12;
constexpr float kBandLen = 40.0f;
constexpr float kWater = -1.25f;

enum Layer { L_SOLID, L_WINDOW, L_LUMINI, L_DETAIL, L_COUNT };

// Tinte (moltiplicano il colore; sui materiali "ricolorabili" lo decidono).
const Vec3 kIron(0.30f, 0.27f, 0.25f), kGoldTint(0.86f, 0.68f, 0.30f);
const Vec3 kMarbleWhite(0.93f, 0.91f, 0.86f), kMarbleGrey(0.52f, 0.54f, 0.58f), kStone(0.80f, 0.76f, 0.70f);
const Vec3 kGlassDark(0.055f, 0.07f, 0.11f), kWindowWarm(1.0f, 0.60f, 0.26f), kCandle(1.0f, 0.66f, 0.28f);
const Vec3 kFrameWhite(0.86f, 0.83f, 0.76f), kSlitColour(0.03f, 0.03f, 0.03f);
// Intonaci dei palazzi pisani.
const Vec3 kPlaster[6] = {{0.78f, 0.60f, 0.34f}, {0.76f, 0.45f, 0.37f}, {0.85f, 0.76f, 0.57f},
                          {0.68f, 0.33f, 0.22f}, {0.82f, 0.68f, 0.38f}, {0.70f, 0.70f, 0.62f}};
const Vec3 kShutter[3] = {{0.20f, 0.34f, 0.22f}, {0.40f, 0.24f, 0.14f}, {0.30f, 0.33f, 0.36f}};

// Distanza all'esterno dell'area giocabile (negativa se dentro).
static float outside(float x, float z) {
    auto rect = [&](float x0, float x1, float z0, float z1) {
        float dx = maxf(x0 - x, x - x1), dz = maxf(z0 - z, z - z1);
        if (dx <= 0 && dz <= 0) return maxf(dx, dz);
        return std::sqrt(maxf(dx, 0) * maxf(dx, 0) + maxf(dz, 0) * maxf(dz, 0));
    };
    auto circ = [&](float cz, float r) { return std::sqrt(x * x + (z - cz) * (z - cz)) - r; };
    float d = rect(-16, 16, -8, 36);              // Corso Italia
    d = minf(d, rect(-31, 31, 34, 106));          // Lungarno
    d = minf(d, rect(-4.5f, 4.5f, 104, 150));     // testate del ponte
    d = minf(d, circ(126, 18.5f));                // Ponte di Mezzo
    d = minf(d, rect(-15, 15, 148, 236));         // Borgo Stretto
    d = minf(d, rect(-4.5f, 4.5f, 234, 280));
    d = minf(d, circ(256, 18.5f));                // Piazza dei Cavalieri
    d = minf(d, rect(-18, 18, 278, 320));         // via Santa Maria
    d = minf(d, rect(-27, 27, 318, 364));         // prato
    d = minf(d, rect(-4.5f, 4.5f, 362, 366));
    d = minf(d, circ(384, 20.5f));                // Piazza dei Miracoli
    d = minf(d, rect(-10, 10, 402, 434));         // ai piedi della Torre
    return d;
}
// L'Arno taglia la citta fra il Lungarno e Borgo Stretto; solo il ponte lo scavalca.
static bool inRiver(float x, float z) { return z > 107.2f && z < 146.5f && outside(x, z) > 0.7f; }

struct Builder {
    World& w;
    MeshData layers[kBands][L_COUNT];
    MeshData prim[MESH_COUNT];
    Rng rng{4242};
    Rng deco{9001};   // solo estetica

    explicit Builder(World& world) : w(world) {
        for (int i = 0; i < MESH_COUNT; i++) prim[i] = makeMesh((MeshId)i);
    }
    MeshData& at(float z, Layer l = L_SOLID) {
        int b = (int)clampf((z - kZ0) / kBandLen, 0.0f, (float)kBands - 1);
        return layers[b][l];
    }
    Vec3 shade(Vec3 c, float amount = 0.06f) { return c * (1.0f + deco.range(-amount, amount)); }
    Vec3 randomOffset() { return {deco.range(0, 20), deco.range(0, 20), deco.range(0, 20)}; }
    void put(MeshId id, const Vec3& center, const Vec3& size, const Vec3& tint, MatId mat, float yaw = 0, float pitch = 0,
             float roll = 0, Layer l = L_SOLID) {
        Mat4 rt = rotZ(roll) * rotX(pitch) * rotY(yaw) * translation(center);
        appendMesh(at(center.z, l), prim[id], size, rt, tint, mat, randomOffset());
    }
    void block(const Vec3& c, const Vec3& s, const Vec3& tint, MatId mat, float yaw = 0, float bevel = 0.04f, float pitch = 0,
               float roll = 0) {
        Mat4 rt = rotZ(roll) * rotX(pitch) * rotY(yaw) * translation(c);
        appendMesh(at(c.z), roundedBox(s, bevel), {1, 1, 1}, rt, tint, mat, randomOffset());
    }
    // Un lumino della Luminara: un punto caldo.
    void lumino(const Vec3& p, float size = 0.075f) {
        put(MESH_BOX, p, {size, size * 1.35f, size}, shade(kCandle, 0.12f), MAT_PLAIN, 0, 0, 0, L_LUMINI);
    }
    void light(const Vec3& p, const Vec3& color, float radius, float flame = 0) { w.lights.push_back({p, color, radius, flame}); }

    int circle(float x, float z, float r, float height, bool camera = true) {
        w.colliders.push_back({x, z, 0, 0, 0, r, height, r, true, true, camera});
        return (int)w.colliders.size() - 1;
    }
    int obb(float x, float z, float hx, float hz, float yaw, float height, bool camera = true) {
        w.colliders.push_back({x, z, hx, hz, yaw, 0, height, std::sqrt(hx * hx + hz * hz), false, true, camera});
        return (int)w.colliders.size() - 1;
    }

    // ---- Palazzi
    // Sei facce da otto vertici (0-3 sotto, 4-7 sopra, in senso concorde): cabine, falde e altri solidi inclinati.
    void hexa(const Vec3 (&c)[8], const Mat4& rt, const Vec3& tint, MatId mat, float z, Layer l = L_SOLID) {
        static const int faces[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
        Vec3 middle;
        for (const Vec3& p : c) middle += p * 0.125f;
        MeshData m;
        for (const auto& f : faces) {
            const Vec3 centre = (c[f[0]] + c[f[1]] + c[f[2]] + c[f[3]]) * 0.25f;
            Vec3 n = normalize(cross(c[f[2]] - c[f[0]], c[f[3]] - c[f[1]]));
            if (dot(n, centre - middle) < 0) n = -n;
            const uint32_t base = (uint32_t)m.v.size();
            for (int k = 0; k < 4; k++) m.v.push_back({c[f[k]], n, packColor({1, 1, 1}), c[f[k]], n, 0});
            for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.i.push_back(base + i);
        }
        appendMesh(at(z, l), m, {1, 1, 1}, rt, tint, mat, randomOffset());
    }
    // File di coppi stese su una falda larga 'width' e lunga 'depth', nel piano locale della falda.
    void tiles(float width, float depth, const Mat4& rt, float z) {
        const int columns = std::max(1, (int)(width / 0.23f)), rows = 4, sides = 5;
        MeshData m;
        for (int c = 0; c < columns; c++) {
            const float x = -width * 0.5f + (c + 0.5f) * width / columns;
            for (int r = 0; r < rows; r++) {
                const float z0 = -depth * 0.5f + r * depth / rows, z1 = z0 + depth / rows * 1.08f;
                const uint32_t base = (uint32_t)m.v.size();
                for (int e = 0; e < 2; e++)
                    for (int s = 0; s <= sides; s++) {
                        const float a = PI * s / sides, radius = e ? 0.072f : 0.094f;
                        const Vec3 n(std::cos(a), std::sin(a), 0);
                        const Vec3 p(x + n.x * radius, 0.045f + n.y * radius * 0.85f, e ? z1 : z0);
                        m.v.push_back({p, n, packColor({1, 1, 1}), p, n, 0});
                    }
                for (int s = 0; s < sides; s++) {
                    const uint32_t a = base + s, b = base + s + sides + 1;
                    for (uint32_t i : {a, b, a + 1, a + 1, b, b + 1}) m.i.push_back(i);
                }
            }
        }
        appendMesh(at(z, L_DETAIL), m, {1, 1, 1}, rt, shade({1.0f, 0.92f, 0.86f}, 0.14f), MAT_ROOF, randomOffset());
    }

    // Facciata da (x1,z1) a (x2,z2); le finestre guardano verso 'inside'.
    void facade(float x1, float z1, float x2, float z2, float height, const Vec3& inside, float lumini, bool solid = true) {
        const Vec3 a(x1, 0, z1), b(x2, 0, z2);
        const float len = distXZ(a, b);
        if (len < 1.0f) return;
        const Vec3 dir = (b - a) * (1.0f / len);
        const float yaw = std::atan2(-dir.z, dir.x);           // l'asse X locale segue il muro
        Vec3 n(-dir.z, 0, dir.x);
        if (dot(n, inside - (a + b) * 0.5f) < 0) n = -n;
        const float front = dot(n, yawDir(yaw)) > 0 ? 1.0f : -1.0f;
        if (solid) obb((x1 + x2) * 0.5f, (z1 + z2) * 0.5f, len * 0.5f, 0.55f, yaw, height + 3.0f);

        const int houses = std::max(1, (int)(len / 6.5f + 0.5f));
        const float wide = len / houses;
        for (int h = 0; h < houses; h++) {
            const Vec3 mid = a + dir * ((h + 0.5f) * wide);
            const float tall = height * deco.range(0.86f, 1.18f);
            const Vec3 color = shade(kPlaster[deco.irange(0, 5)]);
            const Vec3 shutter = kShutter[deco.irange(0, 2)];
            const float recess = deco.range(-0.08f, 0.08f);
            const Vec3 base = mid + n * recess;
            const bool quoins = deco.f() < 0.6f, arched = deco.f() < 0.3f, rusticated = deco.f() < 0.55f;
            const Vec3 woodwork = deco.f() < 0.6f ? kFrameWhite : Vec3(0.30f, 0.20f, 0.13f);
            // Punto sulla facciata: 'u' lungo il muro, 'out' in avanti, 'y' in alto.
            auto face = [&](float u, float y, float out) { return base + dir * u + n * (0.5f + out) + Vec3(0, y, 0); };
            auto slab = [&](float u, float y, float out, float sx, float sy, float sz, const Vec3& tint, MatId mat, Layer l = L_SOLID,
                            float pitch = 0) { put(MESH_BOX, face(u, y, out), {sx, sy, sz}, tint, mat, yaw, pitch, 0, l); };

            block(base + Vec3(0, tall * 0.5f, 0), {wide * 1.004f, tall, 1.0f}, color, MAT_PLASTER, yaw);
            block(base + Vec3(0, 0.55f, 0), {wide, 1.1f, 1.14f}, shade(kStone), MAT_RUIN, yaw, 0.05f);
            if (rusticated)   // bugnato a filari fino al marcapiano
                for (float y = 1.33f; y < 3.3f; y += 0.45f) slab(0, y, 0.0f, wide - 0.03f, 0.41f, 0.07f, shade(kStone * 0.95f), MAT_RUIN);
            slab(0, 3.48f, 0.03f, wide, 0.14f, 0.12f, shade(kMarbleWhite), MAT_MARBLE);   // marcapiano
            if (quoins)
                for (int s : {-1, 1}) {
                    int k = 0;
                    for (float y = 3.75f; y + 0.3f < tall; y += 0.34f, k++) {
                        const float w_ = k % 2 ? 0.40f : 0.24f;
                        slab(s * (wide * 0.5f - w_ * 0.5f - 0.02f), y, 0.015f, w_, 0.30f, 0.06f, shade(kStone), MAT_MARBLE);
                    }
                }

            // Cornicione a dentelli, gronda, tetto a coppi.
            block(base + Vec3(0, tall, 0), {wide, 0.20f, 1.38f}, shade(kMarbleWhite), MAT_MARBLE, yaw, 0.05f);
            slab(0, tall - 0.17f, 0.04f, wide, 0.14f, 0.12f, shade(kMarbleWhite), MAT_MARBLE);
            for (float u = -wide * 0.5f + 0.18f; u < wide * 0.5f - 0.1f; u += 0.36f)
                slab(u, tall - 0.29f, 0.06f, 0.13f, 0.13f, 0.14f, kMarbleWhite, MAT_MARBLE, L_DETAIL);
            slab(0, tall + 0.16f, 0.24f, wide, 0.08f, 0.14f, {0.30f, 0.22f, 0.16f}, MAT_METAL);
            const Mat4 roof = rotX(front * 0.40f) * rotY(yaw) * translation(base + n * -0.25f + Vec3(0, tall + 0.55f, 0));
            block(base + n * -0.25f + Vec3(0, tall + 0.55f, 0), {wide * 1.01f, 0.16f, 2.1f}, shade({0.8f, 0.7f, 0.65f}, 0.1f), MAT_ROOF,
                  yaw, 0.02f, front * 0.40f);
            tiles(wide, 2.2f, translation({0, 0.08f, 0}) * roof, base.z);
            if (deco.f() < 0.6f) {   // comignolo col suo cappello
                const Vec3 c = base + dir * deco.range(-wide * 0.3f, wide * 0.3f) + n * -0.4f + Vec3(0, tall + 1.2f, 0);
                block(c, {0.5f, 1.1f, 0.5f}, shade(color * 0.8f), MAT_PLASTER, yaw);
                block(c + Vec3(0, 0.72f, 0), {0.66f, 0.08f, 0.66f}, shade({1, 0.9f, 0.85f}), MAT_ROOF, yaw, 0.02f);
                for (float s : {-0.2f, 0.2f}) put(MESH_BOX, c + dir * s + Vec3(0, 0.62f, 0), {0.06f, 0.14f, 0.4f}, kStone, MAT_RUIN, yaw);
            }
            if (deco.f() < 0.45f) {   // antenna
                const Vec3 c = base + dir * deco.range(-wide * 0.4f, wide * 0.4f) + n * -0.7f + Vec3(0, tall + 1.7f, 0);
                put(MESH_BOX, c, {0.035f, 1.7f, 0.035f}, kIron, MAT_METAL, yaw);
                for (int k = 0; k < 4; k++)
                    put(MESH_BOX, c + Vec3(0, 0.8f - k * 0.16f, 0), {0.62f - k * 0.08f, 0.018f, 0.018f}, kIron, MAT_METAL, yaw);
            }
            {   // pluviale sul confine con la casa accanto
                const float u = wide * 0.5f - 0.07f;
                put(MESH_CYL, face(u, tall * 0.5f, 0.09f), {0.09f, tall, 0.09f}, {0.34f, 0.24f, 0.18f}, MAT_METAL);
                for (float y = 1.4f; y < tall; y += 2.2f) slab(u, y, 0.09f, 0.14f, 0.05f, 0.14f, kIron, MAT_METAL);
            }

            // Pianterreno: portone o bottega.
            const bool shop = deco.f() < 0.4f && wide > 4.0f;
            if (shop) {
                slab(0, 1.6f, 0.02f, wide * 0.62f, 2.1f, 0.06f, kWindowWarm * 0.55f, MAT_PLAIN, L_WINDOW);
                for (float u : {-wide * 0.31f, -wide * 0.155f, 0.0f, wide * 0.155f, wide * 0.31f})
                    slab(u, 1.6f, 0.08f, 0.07f, 2.2f, 0.07f, {0.20f, 0.14f, 0.09f}, MAT_WOOD);
                for (float y : {0.52f, 2.28f, 2.68f}) slab(0, y, 0.08f, wide * 0.64f, 0.08f, 0.08f, {0.20f, 0.14f, 0.09f}, MAT_WOOD);
                // Merce in vetrina, in controluce.
                for (int k = 0; k < 9; k++) {
                    const float u = -wide * 0.27f + k * wide * 0.0675f, tall_ = deco.range(0.18f, 0.55f);
                    slab(u, 0.62f + tall_ * 0.5f, 0.06f, deco.range(0.12f, 0.26f), tall_, 0.04f, {0.10f, 0.06f, 0.04f}, MAT_PLAIN);
                }
                slab(0, 2.90f, 0.42f, wide * 0.70f, 0.05f, 0.90f, shade(shutter * 1.2f), MAT_CLOTH, L_SOLID, front * 0.32f);
                for (float u = -wide * 0.33f; u <= wide * 0.34f; u += 0.22f)
                    slab(u, 2.66f, 0.85f, 0.18f, 0.16f, 0.02f, shade(shutter * 1.2f), MAT_CLOTH);
                slab(0, 3.20f, 0.07f, wide * 0.56f, 0.32f, 0.07f, {0.16f, 0.10f, 0.07f}, MAT_WOOD);   // insegna
                for (float s : {-0.19f, 0.19f}) slab(0, 3.20f + s, 0.09f, wide * 0.58f, 0.035f, 0.07f, kGoldTint, MAT_GOLD);
                for (float u = -wide * 0.20f; u < wide * 0.20f; u += 0.17f)
                    slab(u, 3.20f, 0.115f, 0.09f, deco.range(0.10f, 0.18f), 0.015f, kGoldTint, MAT_GOLD);
                if (lumini > 0) light(face(0, 2.2f, 1.2f), {1.5f, 0.85f, 0.38f}, 7.0f);
            } else {
                const float u = deco.range(-wide * 0.2f, wide * 0.2f);
                const Vec3 wood(0.34f, 0.22f, 0.14f);
                slab(u, 1.35f, 0.02f, 1.3f, 2.7f, 0.10f, wood * 0.8f, MAT_WOOD);
                for (float s : {-0.31f, 0.31f})
                    for (float y : {0.55f, 1.45f, 2.25f}) slab(u + s, y, 0.085f, 0.44f, y > 2.0f ? 0.5f : 0.72f, 0.04f, wood, MAT_WOOD);
                slab(u, 1.35f, 0.10f, 0.03f, 2.7f, 0.04f, kSlitColour, MAT_PLAIN);
                for (float s : {-0.10f, 0.10f}) put(MESH_SPHERE, face(u + s, 1.3f, 0.13f), {0.07f, 0.07f, 0.06f}, kGoldTint, MAT_GOLD);
                put(MESH_ARCH, face(u, 2.68f, 0.06f), {1.75f, 1.75f, 0.22f}, kMarbleWhite, MAT_MARBLE, yaw);
                for (float s : {-0.77f, 0.77f}) slab(u + s, 1.35f, 0.07f, 0.22f, 2.7f, 0.18f, kMarbleWhite, MAT_MARBLE);
                slab(u, 0.07f, 0.28f, 1.9f, 0.14f, 0.45f, shade(kStone), MAT_RUIN);   // gradino
            }
            if (deco.f() < 0.35f) {   // lanterna a muro
                const float u = -wide * 0.5f + 0.45f;
                const bool on = lumini > 0;
                slab(u, 3.18f, 0.24f, 0.04f, 0.04f, 0.46f, kIron, MAT_METAL);
                slab(u, 2.93f, 0.44f, 0.17f, 0.28f, 0.17f, on ? kWindowWarm : kGlassDark, on ? MAT_PLAIN : MAT_GLOSS,
                     on ? L_LUMINI : L_SOLID);
                put(MESH_CONE, face(u, 3.14f, 0.44f), {0.30f, 0.15f, 0.30f}, kIron, MAT_METAL);
                slab(u, 2.77f, 0.44f, 0.20f, 0.04f, 0.20f, kIron, MAT_METAL);
            }

            // Piani alti: finestre con cornice di pietra, persiane a stecche, qualche balcone.
            const int columns = std::max(1, (int)(wide / 2.1f));
            const float step = wide / columns;
            const int balcony = deco.f() < 0.45f ? deco.irange(0, columns - 1) : -1;
            for (float y = 4.5f; y + 1.2f < tall; y += 2.85f) {
                const bool first = y < 5.0f;
                for (int c = 0; c < columns; c++) {
                    const float u = -wide * 0.5f + (c + 0.5f) * step;
                    const bool lit = deco.f() < 0.16f, closed = !lit && deco.f() < 0.28f;
                    if (lit) {
                        slab(u, y, 0.012f, 0.80f, 1.45f, 0.03f, kWindowWarm * deco.range(0.5f, 0.85f), MAT_PLAIN, L_WINDOW);
                        for (float s : {-0.28f, 0.28f})   // tende
                            slab(u + s, y, 0.03f, 0.20f, 1.42f, 0.01f, kWindowWarm * deco.range(0.25f, 0.4f), MAT_PLAIN, L_WINDOW);
                    } else {
                        slab(u, y, 0.012f, 0.80f, 1.45f, 0.03f, shade({0.17f, 0.21f, 0.27f}, 0.3f), MAT_GLOSS);
                    }
                    slab(u, y, 0.045f, 0.045f, 1.45f, 0.035f, woodwork, MAT_WOOD);
                    for (float v : {-0.72f, 0.24f, 0.72f}) slab(u, y + v, 0.045f, 0.80f, 0.045f, 0.035f, woodwork, MAT_WOOD);
                    for (float s : {-0.455f, 0.455f}) slab(u + s, y, 0.065f, 0.11f, 1.55f, 0.15f, shade(kMarbleWhite), MAT_MARBLE);
                    slab(u, y + 0.80f, 0.08f, 1.12f, 0.14f, 0.19f, kMarbleWhite, MAT_MARBLE);
                    slab(u, y + 0.90f, 0.10f, 1.22f, 0.06f, 0.23f, kMarbleWhite, MAT_MARBLE);
                    slab(u, y - 0.80f, 0.11f, 1.16f, 0.09f, 0.27f, kMarbleWhite, MAT_MARBLE);
                    for (float s : {-0.38f, 0.38f}) slab(u + s, y - 0.91f, 0.07f, 0.09f, 0.13f, 0.15f, kMarbleWhite, MAT_MARBLE);
                    if (arched && first) put(MESH_ARCH, face(u, y + 0.86f, 0.07f), {1.10f, 0.90f, 0.16f}, kMarbleWhite, MAT_MARBLE, yaw);

                    // Una persiana: due montanti, tre traverse e le stecche inclinate.
                    auto leaf = [&](float centre, float w_, float out) {
                        const Vec3 paint = shutter * 1.1f;
                        for (float s : {-1.0f, 1.0f}) slab(centre + s * (w_ * 0.5f - 0.022f), y, out, 0.044f, 1.45f, 0.05f, paint, MAT_WOOD);
                        for (float v : {-0.69f, 0.0f, 0.69f}) slab(centre, y + v, out, w_, 0.07f, 0.05f, paint, MAT_WOOD);
                        slab(centre, y, out - 0.022f, w_ - 0.05f, 1.34f, 0.008f, paint * 0.55f, MAT_WOOD);   // fondo in ombra
                        const int slats = first ? 10 : 7;
                        for (int k = 0; k < slats; k++)
                            slab(centre, y - 0.62f + (k + 0.5f) * 1.24f / slats, out, w_ - 0.07f, 1.0f / slats, 0.016f, paint * 0.92f, MAT_WOOD,
                                 L_DETAIL, front * 0.55f);
                    };
                    if (closed)
                        for (float s : {-0.2f, 0.2f}) leaf(u + s, 0.39f, 0.085f);
                    else if (deco.f() < 0.7f)
                        for (float s : {-0.69f, 0.69f}) leaf(u + s, 0.34f, 0.05f);

                    if (first && c == balcony) {
                        const float out = 0.62f, floorY = y - 0.90f;
                        slab(u, floorY, out * 0.5f, 1.60f, 0.12f, out, shade(kMarbleWhite), MAT_MARBLE);
                        for (float s : {-0.62f, 0.62f}) {
                            slab(u + s, floorY - 0.16f, 0.17f, 0.12f, 0.22f, 0.32f, kMarbleWhite, MAT_MARBLE);
                            slab(u + s, floorY - 0.33f, 0.07f, 0.12f, 0.14f, 0.14f, kMarbleWhite, MAT_MARBLE);
                        }
                        for (float v = -0.76f; v <= 0.77f; v += 0.117f)
                            slab(u + v, floorY + 0.50f, out - 0.03f, 0.022f, 0.90f, 0.022f, kIron, MAT_METAL, L_DETAIL);
                        for (float s : {-0.78f, 0.78f}) {
                            for (float o = 0.08f; o < out - 0.05f; o += 0.13f)
                                slab(u + s, floorY + 0.50f, o, 0.022f, 0.90f, 0.022f, kIron, MAT_METAL, L_DETAIL);
                            slab(u + s, floorY + 0.97f, out * 0.5f, 0.05f, 0.045f, out, kIron, MAT_METAL);
                        }
                        slab(u, floorY + 0.97f, out - 0.03f, 1.62f, 0.045f, 0.055f, kIron, MAT_METAL);
                        for (float s : {-0.52f, 0.05f, 0.55f}) {   // vasi di gerani
                            if (deco.f() > 0.65f) continue;
                            slab(u + s, floorY + 0.17f, out - 0.17f, 0.22f, 0.22f, 0.20f, {0.66f, 0.30f, 0.18f}, MAT_ROOF);
                            put(MESH_ROCK3, face(u + s, floorY + 0.38f, out - 0.17f), {0.32f, 0.26f, 0.30f}, {0.16f, 0.30f, 0.10f}, MAT_CLOTH);
                            for (int k = 0; k < 4; k++)
                                put(MESH_BOX, face(u + s + deco.range(-0.12f, 0.12f), floorY + deco.range(0.40f, 0.52f), out - deco.range(0.05f, 0.24f)),
                                    {0.045f, 0.045f, 0.045f}, {0.85f, 0.08f, 0.07f}, MAT_PLAIN, yaw);
                        }
                    }
                    if (lumini <= 0 || deco.f() > lumini) continue;
                    // La "biancheria" della Luminara.
                    for (float s : {-0.90f, 0.90f}) slab(u + s, y + 0.06f, 0.14f, 0.05f, 1.98f, 0.035f, kFrameWhite, MAT_WOOD);
                    slab(u, y + 1.05f, 0.14f, 1.85f, 0.05f, 0.035f, kFrameWhite, MAT_WOOD);
                    for (float v = -0.80f; v <= 0.95f; v += 0.35f)
                        for (float s : {-0.90f, 0.90f}) lumino(face(u + s, y + v, 0.20f), 0.055f);
                    for (float v = -0.60f; v <= 0.61f; v += 0.30f) lumino(face(u + v, y + 1.12f, 0.20f), 0.055f);
                }
            }
            if (lumini > 0) {   // filare di lumini sul cornicione e luce calda sulla via
                for (float u = -wide * 0.5f + 0.2f; u < wide * 0.5f; u += 0.42f) lumino(face(u, tall + 0.24f, 0.24f), 0.055f);
                if (h % 2 == 0) light(face(0, 5.0f, 2.2f), Vec3(2.0f, 1.15f, 0.48f) * lumini, 11.0f);
            }
        }
    }

    // ---- Elementi di citta
    void lamp(float x, float z, bool lit = true) {
        const float y = w.ground(x, z);
        auto turn = [&](float up, float height_, float radius) {
            put(MESH_CYL, {x, y + up, z}, {radius * 2, height_, radius * 2}, kIron, MAT_METAL);
        };
        // Piede a gradini, fusto rastremato, collari.
        block({x, y + 0.07f, z}, {0.46f, 0.14f, 0.46f}, kIron, MAT_METAL, PI * 0.25f, 0.03f);
        turn(0.28f, 0.28f, 0.15f);
        put(MESH_SPHERE, {x, y + 0.48f, z}, {0.30f, 0.20f, 0.30f}, kIron, MAT_METAL);
        turn(0.80f, 0.56f, 0.095f);
        turn(1.12f, 0.08f, 0.125f);
        turn(2.55f, 2.80f, 0.060f);
        turn(3.98f, 0.07f, 0.095f);
        turn(4.14f, 0.26f, 0.042f);
        put(MESH_SPHERE, {x, y + 4.30f, z}, {0.17f, 0.12f, 0.17f}, kIron, MAT_METAL);
        // Lanterna: vetro, quattro montanti, cappello e pomo.
        block({x, y + 4.38f, z}, {0.30f, 0.06f, 0.30f}, kIron, MAT_METAL, 0, 0.02f);
        put(MESH_BOX, {x, y + 4.63f, z}, {0.22f, 0.42f, 0.22f}, lit ? kWindowWarm : kGlassDark, lit ? MAT_PLAIN : MAT_GLOSS, 0, 0, 0,
            lit ? L_LUMINI : L_SOLID);
        for (float sx : {-0.135f, 0.135f})
            for (float sz : {-0.135f, 0.135f}) put(MESH_BOX, {x + sx, y + 4.63f, z + sz}, {0.028f, 0.46f, 0.028f}, kIron, MAT_METAL);
        block({x, y + 4.88f, z}, {0.36f, 0.06f, 0.36f}, kIron, MAT_METAL, 0, 0.02f);
        put(MESH_CONE, {x, y + 5.02f, z}, {0.46f, 0.24f, 0.46f}, kIron, MAT_METAL);
        put(MESH_SPHERE, {x, y + 5.17f, z}, {0.09f, 0.11f, 0.09f}, kGoldTint, MAT_GOLD);
        circle(x, z, 0.2f, 5.0f, false);
        if (lit) light({x, y + 4.4f, z}, {2.6f, 1.7f, 0.8f}, 12.0f);
    }
    // Un'automobile del 2031, ferma dalle 21:17.
    void car(float x, float z, float yaw, const Vec3& paint, bool police = false) {
        const float y = w.ground(x, z);
        const Vec3 f = yawDir(yaw), s = yawRight(yaw);
        auto at_ = [&](float side, float up, float forward) { return Vec3(x, y, z) + s * side + f * forward + Vec3(0, up, 0); };
        const Mat4 frame = rotY(yaw) * translation({x, y, z});
        const Vec3 dark(0.06f, 0.06f, 0.065f), chrome(0.75f, 0.77f, 0.80f), glass(0.16f, 0.21f, 0.28f);
        // Scocca: fiancata bassa, cofano e coda leggermente inclinati.
        block(at_(0, 0.60f, 0), {1.84f, 0.44f, 4.20f}, paint, MAT_GLOSS, yaw, 0.17f);
        block(at_(0, 0.80f, 1.40f), {1.76f, 0.14f, 1.36f}, paint, MAT_GLOSS, yaw, 0.065f, 0.055f);
        block(at_(0, 0.83f, -1.62f), {1.76f, 0.17f, 0.92f}, paint, MAT_GLOSS, yaw, 0.08f, -0.04f);
        block(at_(0, 0.42f, 0), {1.80f, 0.16f, 4.05f}, dark, MAT_LEATHER, yaw, 0.04f);
        // Abitacolo rastremato: vetri, montanti e tetto.
        const Vec3 cab[8] = {{-0.86f, 0.80f, -1.34f}, {0.86f, 0.80f, -1.34f}, {0.86f, 0.80f, 0.86f}, {-0.86f, 0.80f, 0.86f},
                             {-0.70f, 1.36f, -0.92f}, {0.70f, 1.36f, -0.92f}, {0.70f, 1.36f, 0.22f}, {-0.70f, 1.36f, 0.22f}};
        hexa(cab, frame, glass, MAT_GLOSS, z);
        block(at_(0, 1.385f, -0.35f), {1.44f, 0.075f, 1.20f}, paint, MAT_GLOSS, yaw, 0.035f);
        for (float side : {-1.0f, 1.0f}) {
            auto strut = [&](const Vec3& a, const Vec3& b, float t) {
                const Vec3 p[8] = {a + Vec3(-t, 0, -t), a + Vec3(t, 0, -t), a + Vec3(t, 0, t), a + Vec3(-t, 0, t),
                                   b + Vec3(-t, 0, -t), b + Vec3(t, 0, -t), b + Vec3(t, 0, t), b + Vec3(-t, 0, t)};
                hexa(p, frame, paint, MAT_GLOSS, z);
            };
            strut({side * 0.86f, 0.80f, 0.86f}, {side * 0.70f, 1.37f, 0.22f}, 0.032f);
            strut({side * 0.86f, 0.80f, -1.34f}, {side * 0.70f, 1.37f, -0.92f}, 0.055f);
            strut({side * 0.86f, 0.80f, -0.30f}, {side * 0.71f, 1.37f, -0.32f}, 0.035f);
            block(at_(side * 0.97f, 0.93f, 0.78f), {0.20f, 0.11f, 0.09f}, paint, MAT_GLOSS, yaw, 0.04f);   // specchietto
            for (float fw : {-0.30f, 0.68f}) put(MESH_BOX, at_(side * 0.923f, 0.62f, fw), {0.006f, 0.40f, 0.012f}, dark, MAT_PLAIN, yaw);
            put(MESH_BOX, at_(side * 0.926f, 0.72f, -0.05f), {0.02f, 0.035f, 0.16f}, chrome, MAT_METAL, yaw);
            put(MESH_BOX, at_(side * 0.928f, 0.76f, 0), {0.008f, 0.02f, 3.6f}, chrome, MAT_METAL, yaw);
        }
        for (float side : {-0.83f, 0.83f})
            for (float fw : {-1.36f, 1.36f}) {
                const float o = side > 0 ? 1.0f : -1.0f;
                put(MESH_CYL, at_(side + o * 0.06f, 0.36f, fw), {0.84f, 0.16f, 0.84f}, dark, MAT_PLAIN, yaw, 0, PI * 0.5f);   // passaruota
                put(MESH_CYL, at_(side + o * 0.10f, 0.34f, fw), {0.68f, 0.24f, 0.68f}, {0.09f, 0.09f, 0.095f}, MAT_LEATHER, yaw, 0, PI * 0.5f);
                put(MESH_CYL, at_(side + o * 0.225f, 0.34f, fw), {0.44f, 0.02f, 0.44f}, chrome, MAT_METAL, yaw, 0, PI * 0.5f);
                for (int k = 0; k < 5; k++)
                    put(MESH_BOX, at_(side + o * 0.238f, 0.34f, fw), {0.012f, 0.40f, 0.055f}, dark, MAT_PLAIN, yaw, k * TAU / 10.0f);
                put(MESH_CYL, at_(side + o * 0.245f, 0.34f, fw), {0.11f, 0.02f, 0.11f}, chrome, MAT_METAL, yaw, 0, PI * 0.5f);
            }
        for (float fw : {2.12f, -2.12f}) {
            block(at_(0, 0.47f, fw), {1.88f, 0.17f, 0.14f}, dark, MAT_LEATHER, yaw, 0.05f);
            put(MESH_BOX, at_(0, 0.60f, fw + (fw > 0 ? 0.01f : -0.01f)), {0.52f, 0.12f, 0.012f}, {0.86f, 0.87f, 0.85f}, MAT_PLAIN, yaw);
        }
        put(MESH_BOX, at_(0, 0.73f, 2.11f), {0.86f, 0.12f, 0.02f}, dark, MAT_PLAIN, yaw);
        for (float side : {-0.66f, 0.66f}) {
            put(MESH_BOX, at_(side, 0.72f, 2.105f), {0.36f, 0.11f, 0.04f}, {0.9f, 0.92f, 1.0f}, MAT_GLOSS, yaw);
            put(MESH_BOX, at_(side, 0.73f, -2.105f), {0.36f, 0.10f, 0.04f}, {0.75f, 0.05f, 0.03f}, MAT_PLAIN, yaw, 0, 0, L_WINDOW);
        }
        if (police) {
            for (float side : {-0.32f, 0.32f})
                put(MESH_BOX, at_(side, 1.49f, -0.3f), {0.55f, 0.13f, 0.28f}, {0.1f, 0.35f, 1.0f}, MAT_PLAIN, yaw, 0, 0, L_LUMINI);
            light(at_(0, 2.0f, -0.3f), {0.3f, 0.9f, 3.0f}, 9.0f);
        }
        obb(x, z, 0.98f, 2.15f, yaw, 1.45f, false);
    }
    // Righe di lettere incise: 'top' e il centro della prima riga, 'yaw' il verso in cui guarda la lastra.
    void inscription(const Vec3& top, float yaw, float wide, int lines) {
        const Vec3 along = yawRight(yaw);
        for (int i = 0; i < lines; i++) {
            const float span = wide * (i + 1 == lines ? 0.55f : deco.range(0.82f, 1.0f));
            for (float u = -span * 0.5f; u < span * 0.5f;) {
                const float word = minf(deco.range(0.08f, 0.24f), span * 0.5f - u);
                for (float c = 0; c + 0.02f < word; c += 0.034f)
                    put(MESH_BOX, top + along * (u + c) + Vec3(0, -i * 0.16f, 0), {0.022f, deco.range(0.055f, 0.08f), 0.012f},
                        {0.12f, 0.11f, 0.10f}, MAT_PLAIN, yaw);
                u += word + 0.05f;
            }
        }
    }
    void barrier(float x, float z, float yaw) {
        const float y = w.ground(x, z);
        block({x, y + 0.22f, z}, {2.0f, 0.44f, 0.62f}, {0.62f, 0.62f, 0.60f}, MAT_RUIN, yaw, 0.1f);
        block({x, y + 0.66f, z}, {2.0f, 0.46f, 0.30f}, {0.62f, 0.62f, 0.60f}, MAT_RUIN, yaw, 0.08f);
        for (int i = 0; i < 4; i++)
            put(MESH_BOX, Vec3(x, y + 0.66f, z) + yawRight(yaw) * (-0.72f + i * 0.48f), {0.24f, 0.30f, 0.33f}, {0.85f, 0.10f, 0.06f},
                MAT_PLASTER, yaw);
        obb(x, z, 1.0f, 0.35f, yaw, 0.95f, false);
    }
    void table(float x, float z) {
        const float y = w.ground(x, z);
        put(MESH_CYL, {x, y + 0.74f, z}, {0.9f, 0.05f, 0.9f}, kMarbleWhite, MAT_MARBLE);
        put(MESH_CYL, {x, y + 0.37f, z}, {0.08f, 0.74f, 0.08f}, kIron, MAT_METAL);
        for (float a : {0.4f, 2.6f, 4.6f}) {
            const Vec3 c = Vec3(x, y, z) + yawDir(a) * 0.85f;
            block(c + Vec3(0, 0.46f, 0), {0.44f, 0.06f, 0.44f}, {0.55f, 0.4f, 0.3f}, MAT_WOOD, a);
            block(c + yawDir(a) * 0.2f + Vec3(0, 0.78f, 0), {0.44f, 0.56f, 0.05f}, {0.55f, 0.4f, 0.3f}, MAT_WOOD, a);
            put(MESH_CYL, c + Vec3(0, 0.23f, 0), {0.06f, 0.46f, 0.06f}, kIron, MAT_METAL);
        }
        put(MESH_CYL, {x, y + 0.82f, z}, {0.07f, 0.12f, 0.07f}, {0.8f, 0.85f, 0.9f}, MAT_BONE);
        circle(x, z, 0.5f, 0.8f, false);
    }
    // Orologio fermo alle 21:17; 'front' e il verso in cui guarda il quadrante.
    void clock(const Vec3& p, float yaw, float size) {
        const Vec3 front = yawDir(yaw), right = yawRight(yaw + PI);
        put(MESH_CYL, p, {size * 1.16f, 0.18f, size * 1.16f}, kGoldTint, MAT_GOLD, yaw, PI * 0.5f);
        put(MESH_CYL, p + front * 0.05f, {size, 0.18f, size}, {0.95f, 0.92f, 0.82f}, MAT_BONE, yaw, PI * 0.5f);
        auto hand = [&](float angle, float length_, float thick) {
            const Vec3 dir = right * std::sin(angle) + Vec3(0, std::cos(angle), 0);
            put(MESH_BOX, p + front * 0.17f + dir * (length_ * 0.5f), {thick, length_, 0.03f}, {0.05f, 0.04f, 0.04f}, MAT_PLAIN, yaw, 0,
                dot(dir, yawRight(yaw)) > 0 ? -std::acos(clampf(dir.y, -1, 1)) : std::acos(clampf(dir.y, -1, 1)));
        };
        hand((9.0f + 17.0f / 60.0f) * TAU / 12.0f, size * 0.26f, size * 0.06f);
        hand(17.0f * TAU / 60.0f, size * 0.40f, size * 0.04f);
        for (int i = 0; i < 12; i++) {
            const float a = i * TAU / 12.0f;
            put(MESH_BOX, p + front * 0.16f + (right * std::sin(a) + Vec3(0, std::cos(a), 0)) * (size * 0.42f),
                {size * 0.035f, size * 0.035f, 0.02f}, {0.05f, 0.04f, 0.04f}, MAT_PLAIN, yaw);
        }
    }
    // Colonna di marmo con base e capitello.
    void column(float x, float z, float h, float r, bool solid = true) {
        const float y = w.ground(x, z);
        block({x, y + 0.18f, z}, {r * 3.0f, 0.36f, r * 3.0f}, shade(kStone), MAT_MARBLE, 0, 0.05f);
        put(MESH_CYL, {x, y + h * 0.5f, z}, {r * 2, h, r * 2}, shade(kMarbleWhite), MAT_MARBLE);
        block({x, y + h - 0.08f, z}, {r * 2.7f, 0.22f, r * 2.7f}, kMarbleWhite, MAT_MARBLE, 0, 0.07f);
        block({x, y + h + 0.12f, z}, {r * 3.1f, 0.18f, r * 3.1f}, kMarbleWhite, MAT_MARBLE, 0, 0.04f);
        if (solid) circle(x, z, r * 1.2f, h);
    }
    void candles(float x, float z) {
        const float y = w.ground(x, z);
        for (int i = 0; i < 6; i++) {
            const float cx = x + rng.range(-0.45f, 0.45f), cz = z + rng.range(-0.45f, 0.45f), h = rng.range(0.15f, 0.5f);
            put(MESH_CYL, {cx, y + h * 0.5f, cz}, {0.08f, h, 0.08f}, {0.86f, 0.80f, 0.66f}, MAT_BONE);
            lumino({cx, y + h + 0.05f, cz}, 0.05f);
        }
        light({x, y + 0.9f, z}, {1.7f, 0.9f, 0.32f}, 6.0f);
    }
    void brazier(float x, float z) {
        const float y = w.ground(x, z);
        put(MESH_CYL, {x, y + 0.6f, z}, {0.18f, 1.2f, 0.18f}, kIron, MAT_METAL);
        block({x, y + 0.08f, z}, {0.7f, 0.16f, 0.7f}, kIron, MAT_METAL);
        put(MESH_LIMB, {x, y + 1.35f, z}, {0.8f, 0.45f, 0.8f}, kIron, MAT_METAL);
        put(MESH_CYL, {x, y + 1.56f, z}, {0.86f, 0.05f, 0.86f}, kIron, MAT_METAL);
        put(MESH_ROCK3, {x, y + 1.55f, z}, {0.55f, 0.24f, 0.55f}, {1.0f, 0.55f, 0.20f}, MAT_PLAIN, 0, 0, 0, L_WINDOW);
        circle(x, z, 0.4f, 1.6f, false);
        light({x, y + 2.0f, z}, {3.2f, 1.45f, 0.45f}, 11.0f, 1.0f);
    }
    void banner(float x, float z, float yaw) {
        const float y = w.ground(x, z);
        put(MESH_CYL, {x, y + 2.4f, z}, {0.14f, 4.8f, 0.14f}, {0.7f, 0.6f, 0.5f}, MAT_WOOD);
        block({x, y + 4.7f, z}, {1.3f, 0.1f, 0.1f}, kGoldTint, MAT_GOLD, yaw);
        put(MESH_SPHERE, {x, y + 4.9f, z}, {0.2f, 0.28f, 0.2f}, kGoldTint, MAT_GOLD);
        circle(x, z, 0.2f, 4.8f, false);
        w.banners.push_back({Vec3(x, y + 4.65f, z), yaw});   // il drappo e simulato
    }
    // Balaustra di marmo: parapetto basso che non ferma la camera.
    void balustrade(float x1, float z1, float x2, float z2) {
        const float dx = x2 - x1, dz = z2 - z1, len = std::sqrt(dx * dx + dz * dz);
        if (len < 0.3f) return;
        const float yaw = std::atan2(-dz, dx), mx = (x1 + x2) * 0.5f, mz = (z1 + z2) * 0.5f;
        obb(mx, mz, len * 0.5f, 0.32f, yaw, 1.15f, false);
        const float y = w.ground(mx, mz);
        block({mx, y + 0.11f, mz}, {len, 0.22f, 0.56f}, shade(kStone), MAT_MARBLE, yaw, 0.04f);
        block({mx, y + 1.02f, mz}, {len, 0.17f, 0.46f}, shade(kMarbleWhite), MAT_MARBLE, yaw, 0.06f);
        const int n = std::max(1, (int)(len / 0.62f));
        for (int i = 0; i < n; i++) {
            const float u = (i + 0.5f) / n;
            put(MESH_BARREL, {x1 + dx * u, y + 0.57f, z1 + dz * u}, {0.24f, 0.74f, 0.24f}, kMarbleWhite, MAT_MARBLE);
        }
        for (float u : {0.0f, 1.0f})
            block({x1 + dx * u, y + 0.64f, z1 + dz * u}, {0.46f, 1.28f, 0.46f}, shade(kMarbleWhite), MAT_MARBLE, yaw, 0.07f);
    }
    // Paracarri di marmo con catena, come intorno al prato dei Miracoli.
    void chain(float x1, float z1, float x2, float z2) {
        const float dx = x2 - x1, dz = z2 - z1, len = std::sqrt(dx * dx + dz * dz);
        if (len < 0.3f) return;
        const float yaw = std::atan2(-dz, dx);
        obb((x1 + x2) * 0.5f, (z1 + z2) * 0.5f, len * 0.5f, 0.3f, yaw, 6.0f, false);
        const int n = std::max(1, (int)(len / 2.3f + 0.5f));
        for (int i = 0; i <= n; i++) {
            const float u = (float)i / n, x = x1 + dx * u, z = z1 + dz * u, y = w.ground(x, z);
            put(MESH_CYL, {x, y + 0.42f, z}, {0.28f, 0.84f, 0.28f}, shade(kMarbleWhite), MAT_MARBLE);
            put(MESH_SPHERE, {x, y + 0.90f, z}, {0.32f, 0.26f, 0.32f}, kMarbleWhite, MAT_MARBLE);
            if (i == n) break;
            for (int k = 0; k < 6; k++) {   // catena che pende
                const float v = (i + (k + 0.5f) / 6.0f) / n, sag = 0.20f * (1.0f - std::pow(2.0f * (k + 0.5f) / 6.0f - 1.0f, 2.0f));
                put(MESH_BOX, {x1 + dx * v, y + 0.74f - sag, z1 + dz * v}, {len / n / 6.0f * 1.08f, 0.05f, 0.05f}, kIron, MAT_METAL, yaw);
            }
        }
    }
    // Cerchio attorno a un'arena, con due varchi (ingresso a sud, uscita a nord).
    void arenaRing(const Arena& a, int style) {
        const float gap = std::asin(4.6f / a.radius);
        const int chords = style == 1 ? 4 : 9;
        for (float side : {0.0f, PI})
            for (int i = 0; i < chords; i++) {
                const float a0 = side + gap + (PI - 2 * gap) * i / chords, a1 = side + gap + (PI - 2 * gap) * (i + 1) / chords;
                const float x1 = a.x + std::sin(a0) * a.radius, z1 = a.z + std::cos(a0) * a.radius;
                const float x2 = a.x + std::sin(a1) * a.radius, z2 = a.z + std::cos(a1) * a.radius;
                if (style == 0) balustrade(x1, z1, x2, z2);
                else if (style == 1) facade(x1, z1, x2, z2, 9.5f, {a.x, 0, a.z}, 0.55f);
                else chain(x1, z1, x2, z2);
            }
    }

    // ---- La Torre, a pezzi (si disegna a parte per poterla raddrizzare).
    void part(MeshId mesh, const Vec3& pos, const Vec3& size, const Vec3& tint, MatId mat, float yaw = 0, float glow = 0) {
        w.tower.push_back({mesh, scaling(size) * rotY(yaw) * translation(pos), tint, mat, glow});
    }
    void leaningTower(float radius) {
        w.tower.clear();
        // Ordine di base: fusto pieno con arcate cieche.
        part(MESH_CYL, {0, 0.4f, 0}, {radius * 2.3f, 0.8f, radius * 2.3f}, kStone, MAT_MARBLE);
        part(MESH_CYL, {0, 5.6f, 0}, {radius * 2.0f, 10.4f, radius * 2.0f}, kMarbleWhite, MAT_MARBLE);
        for (float y : {3.0f, 5.4f}) part(MESH_CYL, {0, y, 0}, {radius * 2.02f, 0.34f, radius * 2.02f}, kMarbleGrey, MAT_MARBLE);
        const int bays = 15;
        for (int i = 0; i < bays; i++) {
            const float a = (i + 0.5f) * TAU / bays + PI;   // la porta guarda verso chi arriva
            const Vec3 out = yawDir(a);
            const Vec3 colAt = yawDir(a + PI / bays) * (radius + 0.12f);
            part(MESH_CYL, colAt + Vec3(0, 4.3f, 0), {0.55f, 7.2f, 0.55f}, kMarbleWhite, MAT_MARBLE);
            part(MESH_BOX, colAt + Vec3(0, 8.0f, 0), {0.85f, 0.4f, 0.85f}, kMarbleWhite, MAT_MARBLE, a + PI / bays);
            const float chord = 2.0f * radius * std::sin(PI / bays);
            part(MESH_ARCH, out * (radius + 0.04f) + Vec3(0, 8.2f, 0), {chord * 1.04f, chord * 1.04f, 0.35f}, kMarbleGrey, MAT_MARBLE, a);
        }
        const Vec3 door = yawDir(PI) * (radius + 0.02f);
        part(MESH_BOX, door + Vec3(0, 2.1f, 0), {2.0f, 3.4f, 0.3f}, {0.04f, 0.03f, 0.03f}, MAT_PLAIN);
        part(MESH_ARCH, door + Vec3(0, 3.8f, -0.1f), {2.6f, 2.6f, 0.45f}, kMarbleWhite, MAT_MARBLE);
        for (float s : {-1.15f, 1.15f}) part(MESH_BOX, door + Vec3(s, 2.1f, -0.1f), {0.3f, 3.5f, 0.4f}, kMarbleWhite, MAT_MARBLE);

        // Sei ordini di logge.
        float y = 10.8f;
        for (int level = 0; level < 6; level++, y += 5.6f) {
            part(MESH_CYL, {0, y + 0.25f, 0}, {radius * 2.14f, 0.5f, radius * 2.14f}, kMarbleWhite, MAT_MARBLE);
            part(MESH_CYL, {0, y + 2.9f, 0}, {(radius - 1.25f) * 2, 5.0f, (radius - 1.25f) * 2}, {0.62f, 0.59f, 0.53f}, MAT_MARBLE);
            const int columns = 26;
            const float chord = 2.0f * radius * std::sin(PI / columns);
            for (int i = 0; i < columns; i++) {
                const float a = i * TAU / columns + level * 0.06f;
                const Vec3 p = yawDir(a) * (radius - 0.12f);
                part(MESH_CYL, p + Vec3(0, y + 2.25f, 0), {0.34f, 3.5f, 0.34f}, kMarbleWhite, MAT_MARBLE);
                part(MESH_BOX, p + Vec3(0, y + 4.1f, 0), {0.52f, 0.25f, 0.52f}, kMarbleWhite, MAT_MARBLE, a);
                const float am = a + PI / columns;
                part(MESH_ARCH, yawDir(am) * (radius - 0.14f) + Vec3(0, y + 4.2f, 0), {chord * 1.08f, chord * 1.08f, 0.4f},
                     kMarbleWhite, MAT_MARBLE, am);
                // I lumini della Luminara corrono lungo ogni loggia.
                if (i % 2 == 0) part(MESH_BOX, yawDir(am) * (radius + 0.18f) + Vec3(0, y + 0.66f, 0), {0.13f, 0.18f, 0.13f}, kCandle,
                                     MAT_PLAIN, am, 5.0f);
            }
            part(MESH_CYL, {0, y + 5.25f, 0}, {radius * 2.05f, 0.45f, radius * 2.05f}, kMarbleGrey, MAT_MARBLE);
        }
        // Cella campanaria.
        const float top = radius - 1.7f;
        part(MESH_CYL, {0, y + 0.25f, 0}, {radius * 2.14f, 0.5f, radius * 2.14f}, kMarbleWhite, MAT_MARBLE);
        part(MESH_CYL, {0, y + 3.6f, 0}, {top * 2, 6.6f, top * 2}, kMarbleWhite, MAT_MARBLE);
        for (int i = 0; i < 8; i++) {
            const float a = i * TAU / 8 + PI;
            part(MESH_BOX, yawDir(a) * top + Vec3(0, y + 2.9f, 0), {1.7f, 3.4f, 0.35f}, {0.05f, 0.04f, 0.04f}, MAT_PLAIN, a);
            part(MESH_ARCH, yawDir(a) * (top + 0.06f) + Vec3(0, y + 4.6f, 0), {2.2f, 2.2f, 0.45f}, kMarbleGrey, MAT_MARBLE, a);
            part(MESH_SPHERE, yawDir(a) * (top + 0.1f) + Vec3(0, y + 3.6f, 0), {0.9f, 1.1f, 0.9f}, {0.75f, 0.55f, 0.25f}, MAT_GOLD);
        }
        part(MESH_CYL, {0, y + 7.1f, 0}, {(top + 0.4f) * 2, 0.5f, (top + 0.4f) * 2}, kMarbleWhite, MAT_MARBLE);
        for (int i = 0; i < 20; i++) {
            const float a = i * TAU / 20;
            part(MESH_BOX, yawDir(a) * (top + 0.2f) + Vec3(0, y + 7.7f, 0), {0.25f, 0.8f, 0.25f}, kMarbleWhite, MAT_MARBLE, a);
        }
        part(MESH_CYL, {0, y + 9.0f, 0}, {0.14f, 3.0f, 0.14f}, kGoldTint, MAT_GOLD);
        part(MESH_SPHERE, {0, y + 10.6f, 0}, {0.6f, 0.6f, 0.6f}, kGoldTint, MAT_GOLD);
    }

    // ---- Monumenti dei Miracoli (scenografia, fuori dal percorso)
    // Arco a conci: mezzo anello di pietre alternate; 'c' e il centro all'imposta.
    void voussoirs(const Vec3& c, float rx, float ry, float thick, float depth, float yaw, const Vec3& pale, const Vec3& dusk,
                   int count = 11) {
        const Mat4 rt = rotY(yaw) * translation(c);
        const float half = depth * 0.5f;
        for (int i = 0; i < count; i++) {
            const float a0 = PI * i / count, a1 = PI * (i + 1) / count;
            auto P = [&](float a, float grow, float z) { return Vec3(std::cos(a) * (rx + grow), std::sin(a) * (ry + grow), z); };
            const Vec3 p[8] = {P(a0, 0, -half), P(a0, thick, -half), P(a0, thick, half), P(a0, 0, half),
                               P(a1, 0, -half), P(a1, thick, -half), P(a1, thick, half), P(a1, 0, half)};
            hexa(p, rt, i % 2 ? dusk : pale, MAT_MARBLE, c.z);
        }
    }
    // Colonnina con base, fusto e capitello; 'p' e il piede.
    void shaft(const Vec3& p, float h, float r, float yaw) {
        block(p + Vec3(0, r * 0.6f, 0), {r * 3.0f, r * 1.2f, r * 3.0f}, kMarbleGrey, MAT_MARBLE, yaw, r * 0.3f);
        put(MESH_CYL, p + Vec3(0, h * 0.5f, 0), {r * 2, h - r * 2.4f, r * 2}, shade(kMarbleWhite, 0.1f), MAT_MARBLE);
        block(p + Vec3(0, h - r * 1.1f, 0), {r * 2.6f, r * 1.0f, r * 2.6f}, kMarbleWhite, MAT_MARBLE, yaw, r * 0.45f);
        block(p + Vec3(0, h - r * 0.3f, 0), {r * 3.4f, r * 0.6f, r * 3.4f}, kMarbleWhite, MAT_MARBLE, yaw, r * 0.15f);
    }
    // Losanga incassata, il marchio del romanico pisano.
    void lozenge(const Vec3& c, float size, float yaw) {
        put(MESH_BOX, c, {size, size, 0.07f}, kMarbleGrey * 0.55f, MAT_MARBLE, yaw, 0, PI * 0.25f);
        put(MESH_BOX, c, {size * 0.68f, size * 0.68f, 0.10f}, kMarbleWhite, MAT_MARBLE, yaw, 0, PI * 0.25f);
        put(MESH_BOX, c, {size * 0.34f, size * 0.34f, 0.12f}, {0.45f, 0.20f, 0.14f}, MAT_MARBLE, yaw, 0, PI * 0.25f);
    }
    // Arcate cieche lungo il muro a-b; 'n' esce dal muro, 'inset' e quanto il muro sta dietro le colonne.
    void arcade(const Vec3& a, const Vec3& b, const Vec3& n, float y0, float h, float spacing, float inset = 0.24f) {
        const float len = distXZ(a, b);
        const Vec3 dir = (b - a) * (1.0f / len);
        const float yaw = std::atan2(-dir.z, dir.x);
        const int count = std::max(1, (int)(len / spacing + 0.5f));
        const float step = len / count, radius = step * 0.5f - 0.20f;
        for (int i = 0; i <= count; i++) {
            const Vec3 p = a + dir * (step * i) + n * 0.2f;
            shaft(p + Vec3(0, y0, 0), h, 0.20f, yaw);
            if (i == count) continue;
            const Vec3 mid = p + dir * (step * 0.5f);
            voussoirs(mid + Vec3(0, y0 + h, 0), radius, radius, 0.20f, 0.36f, yaw, kMarbleWhite, kMarbleGrey, 13);
            lozenge(mid - n * inset + Vec3(0, y0 + h + radius * 0.34f, 0), radius * 0.42f, yaw);
        }
    }
    // Loggetta aperta: pavimento, fondo in ombra, colonnine e archetti (lungo X, rivolta verso -Z).
    void loggia(float x0, float x1, float y, float h, float z) {
        const float wide = x1 - x0, mid = (x0 + x1) * 0.5f;
        block({mid, y, z}, {wide + 0.35f, 0.24f, 0.95f}, kMarbleWhite, MAT_MARBLE, 0, 0.06f);
        put(MESH_BOX, {mid, y + h * 0.5f, z + 0.34f}, {wide, h, 0.06f}, kMarbleGrey * 0.45f, MAT_MARBLE);
        const int count = std::max(1, (int)(wide / 1.05f + 0.5f));
        const float step = wide / count, radius = step * 0.5f - 0.09f;
        for (int i = 0; i <= count; i++) {
            const float x = x0 + step * i;
            shaft({x, y + 0.12f, z - 0.22f}, h - radius - 0.30f, 0.085f, 0);
            if (i < count)
                voussoirs({x + step * 0.5f, y + h - radius - 0.18f, z - 0.22f}, radius, radius, 0.11f, 0.20f, 0, kMarbleWhite,
                          kMarbleGrey, 7);
        }
        block({mid, y + h - 0.02f, z}, {wide + 0.25f, 0.12f, 0.85f}, kMarbleGrey, MAT_MARBLE, 0, 0.03f);
    }
    // Frontone triangolare.
    void gable(float x0, float x1, float y0, float y1, float z, float depth, const Vec3& tint) {
        const float mid = (x0 + x1) * 0.5f, a = z - depth * 0.5f, b = z + depth * 0.5f;
        const Vec3 p[8] = {{x0, y0, a}, {x1, y0, a}, {x1, y0, b}, {x0, y0, b},
                           {mid - 0.08f, y1, a}, {mid + 0.08f, y1, a}, {mid + 0.08f, y1, b}, {mid - 0.08f, y1, b}};
        hexa(p, identity(), tint, MAT_MARBLE, z);
    }
    void cathedral() {
        // La navata, lunga, fasciata di marmo scuro, con le arcate cieche e le losanghe.
        block({38, 8, 362}, {17, 16, 62}, kMarbleWhite, MAT_MARBLE, 0, 0.1f);
        for (float y = 1.15f; y < 15.6f; y += 1.15f) block({38, y, 362}, {17.06f, 0.14f, 62.06f}, kMarbleGrey, MAT_MARBLE, 0, 0.02f);
        block({38, 0.25f, 362}, {17.7f, 0.5f, 62.7f}, kStone, MAT_MARBLE, 0, 0.08f);
        block({38, 15.95f, 362}, {17.8f, 0.45f, 62.8f}, kMarbleWhite, MAT_MARBLE, 0, 0.1f);
        arcade({29.4f, 0, 332}, {29.4f, 0, 392}, {-1, 0, 0}, 0.45f, 5.2f, 3.0f);
        block({29.2f, 7.55f, 362}, {0.75f, 0.35f, 62.4f}, kMarbleWhite, MAT_MARBLE, 0, 0.08f);
        // Secondo ordine: lesene, archetti e monofore.
        for (int i = 0; i <= 30; i++) {
            const float z = 332.0f + i * 2.0f;
            put(MESH_BOX, {29.36f, 10.1f, z}, {0.28f, 4.7f, 0.30f}, kMarbleWhite, MAT_MARBLE);
            put(MESH_BOX, {29.30f, 12.5f, z}, {0.42f, 0.22f, 0.46f}, kMarbleWhite, MAT_MARBLE);
            if (i == 30) break;
            voussoirs({29.35f, 12.6f, z + 1.0f}, 0.80f, 0.80f, 0.16f, 0.30f, PI * 0.5f, kMarbleWhite, kMarbleGrey, 9);
            if (i % 2 == 0) {
                put(MESH_BOX, {29.47f, 10.4f, z + 1.0f}, {0.05f, 2.4f, 0.62f}, {0.14f, 0.18f, 0.26f}, MAT_GLOSS);
                voussoirs({29.42f, 11.6f, z + 1.0f}, 0.31f, 0.31f, 0.12f, 0.16f, PI * 0.5f, kMarbleGrey, kMarbleWhite, 7);
            }
        }
        // Facciata: sette arcate con tre porte di bronzo, quattro ordini di loggette e il frontone.
        arcade({30, 0, 331}, {46, 0, 331}, {0, 0, -1}, 0.45f, 4.6f, 2.29f);
        for (int bay : {1, 3, 5}) {
            const float x = 30 + (bay + 0.5f) * 16.0f / 7.0f, tall = bay == 3 ? 4.0f : 3.4f;
            put(MESH_BOX, {x, 0.5f + tall * 0.5f, 330.93f}, {1.35f, tall, 0.10f}, kGoldTint * 0.35f, MAT_GOLD);
            for (float s : {-0.34f, 0.34f})
                for (float y = 0.95f; y < tall + 0.2f; y += 0.85f)
                    put(MESH_BOX, {x + s, y, 330.86f}, {0.52f, 0.68f, 0.05f}, kGoldTint * 0.5f, MAT_GOLD);
            put(MESH_BOX, {x, tall + 0.62f, 330.82f}, {1.65f, 0.22f, 0.25f}, kMarbleWhite, MAT_MARBLE);
        }
        loggia(30, 46, 7.5f, 2.55f, 330.5f);
        loggia(30, 46, 10.2f, 2.55f, 330.5f);
        loggia(33, 43, 12.9f, 2.55f, 330.5f);
        loggia(33, 43, 15.6f, 2.35f, 330.5f);
        for (float s : {-1.0f, 1.0f}) {
            block({38 + s * 6.5f, 13.7f, 330.6f}, {3.6f, 0.30f, 0.9f}, kMarbleWhite, MAT_MARBLE, 0, 0.08f, 0, -s * 0.46f);
            shaft({38 + s * 7.9f, 12.9f, 330.5f}, 1.3f, 0.14f, 0);
        }
        gable(32.7f, 43.3f, 18.0f, 21.4f, 330.55f, 0.6f, kMarbleWhite);
        lozenge({38, 19.2f, 330.2f}, 0.9f, 0);
        put(MESH_BOX, {38, 22.1f, 330.55f}, {0.14f, 1.5f, 0.14f}, kGoldTint, MAT_GOLD);
        put(MESH_BOX, {38, 22.35f, 330.55f}, {0.75f, 0.14f, 0.14f}, kGoldTint, MAT_GOLD);
        // Navata alta, tetti, cupola.
        block({38, 20, 362}, {9, 8, 62}, kMarbleWhite, MAT_MARBLE, 0, 0.1f);
        for (float y = 17.3f; y < 24; y += 1.15f) block({38, y, 362}, {9.06f, 0.14f, 62.06f}, kMarbleGrey, MAT_MARBLE, 0, 0.02f);
        for (float s : {-1.0f, 1.0f}) {
            block({38 + s * 6.6f, 17.4f, 362}, {5.0f, 0.35f, 63}, {1, 1, 1}, MAT_ROOF, 0, 0.02f, 0, -s * 0.42f);
            block({38 + s * 2.6f, 25.2f, 362}, {5.8f, 0.35f, 63}, {1, 1, 1}, MAT_ROOF, 0, 0.02f, 0, -s * 0.46f);
        }
        put(MESH_CYL, {38, 27, 374}, {11, 6, 11}, kMarbleWhite, MAT_MARBLE);
        for (int i = 0; i < 24; i++) shaft(Vec3(38, 27.2f, 374) + yawDir(i * TAU / 24) * 5.75f, 2.7f, 0.14f, i * TAU / 24);
        put(MESH_CYL, {38, 30.1f, 374}, {12.2f, 0.35f, 12.2f}, kMarbleWhite, MAT_MARBLE);
        put(MESH_SPHERE, {38, 30, 374}, {10.4f, 13, 10.4f}, {0.50f, 0.62f, 0.60f}, MAT_MARBLE);
        put(MESH_CYL, {38, 37, 374}, {1.6f, 2.0f, 1.6f}, kMarbleWhite, MAT_MARBLE);
        put(MESH_SPHERE, {38, 38.6f, 374}, {0.9f, 0.9f, 0.9f}, kGoldTint, MAT_GOLD);
        obb(38, 362, 8.5f, 31, 0, 16);
        for (float z : {340.0f, 360.0f, 380.0f}) light({27, 3.0f, z}, {1.6f, 1.0f, 0.5f}, 12.0f);
    }
    void baptistery() {
        const float x = -39, z = 338, r = 9.5f;
        put(MESH_CYL, {x, 6, z}, {r * 2, 12, r * 2}, kMarbleWhite, MAT_MARBLE);
        for (float y = 1.2f; y < 6.0f; y += 1.2f) put(MESH_CYL, {x, y, z}, {r * 2.012f, 0.14f, r * 2.012f}, kMarbleGrey, MAT_MARBLE);
        for (float y : {0.25f, 7.0f, 10.2f, 12.0f}) put(MESH_CYL, {x, y, z}, {r * 2.09f, 0.45f, r * 2.09f}, kMarbleWhite, MAT_MARBLE);
        const int n = 20;
        for (int i = 0; i < n; i++) {
            const float a = i * TAU / n, am = a + PI / n, chord = 2 * r * std::sin(PI / n);
            const Vec3 p = Vec3(x, 0, z) + yawDir(a) * (r + 0.28f), m = Vec3(x, 0, z) + yawDir(am) * (r + 0.2f);
            shaft(p + Vec3(0, 0.45f, 0), 4.9f, 0.24f, a);
            voussoirs(m + Vec3(0, 5.35f, 0), chord * 0.5f - 0.22f, chord * 0.5f - 0.22f, 0.24f, 0.5f, am, kMarbleWhite, kMarbleGrey, 11);
            put(MESH_CONE, p + Vec3(0, 13.5f, 0), {0.5f, 2.4f, 0.5f}, kMarbleWhite, MAT_MARBLE);
            for (int k = 0; k < 2; k++) {   // loggetta del secondo ordine
                const float b = a + (k + 0.5f) * PI / n;
                shaft(Vec3(x, 7.2f, z) + yawDir(a + k * PI / n) * (r + 0.55f), 2.1f, 0.10f, a);
                voussoirs(Vec3(x, 9.3f, z) + yawDir(b) * (r + 0.52f), chord * 0.25f - 0.10f, chord * 0.25f - 0.10f, 0.12f, 0.22f, b,
                          kMarbleWhite, kMarbleGrey, 7);
            }
            // Ghimberga sopra la loggetta.
            for (float s : {-1.0f, 1.0f})
                put(MESH_BOX, Vec3(x, 11.1f, z) + yawDir(am) * (r + 0.35f) + yawRight(am) * (s * chord * 0.2f),
                    {0.14f, 1.9f, 0.14f}, kMarbleWhite, MAT_MARBLE, am, 0, s * 0.55f);
        }
        put(MESH_SPHERE, {x, 12.4f, z}, {r * 1.85f, 16.0f, r * 1.85f}, {0.72f, 0.40f, 0.28f}, MAT_MARBLE);
        for (int i = 0; i < 12; i++)   // costoloni
            put(MESH_ARCH, {x, 12.4f, z}, {r * 1.87f, 16.2f, 0.16f}, kMarbleWhite * 0.85f, MAT_MARBLE, i * PI / 12);
        put(MESH_CONE, {x, 22.2f, z}, {4.0f, 4.4f, 4.0f}, kMarbleWhite, MAT_MARBLE);
        put(MESH_SPHERE, {x, 24.8f, z}, {0.9f, 1.3f, 0.9f}, kGoldTint, MAT_GOLD);
        circle(x, z, r, 20);
        light({-28, 3.0f, 338}, {1.6f, 1.0f, 0.5f}, 14.0f);
    }
    void camposanto() {
        block({-35, 4.5f, 396}, {4, 9, 76}, kMarbleWhite, MAT_MARBLE, 0, 0.1f);
        block({-35, 0.25f, 396}, {4.7f, 0.5f, 76.7f}, kStone, MAT_MARBLE, 0, 0.08f);
        block({-35, 8.0f, 396}, {4.25f, 0.18f, 76.25f}, kMarbleGrey, MAT_MARBLE, 0, 0.03f);
        block({-35, 9.15f, 396}, {4.8f, 0.45f, 76.8f}, kMarbleWhite, MAT_MARBLE, 0, 0.12f);
        for (float z = 358.3f; z < 434; z += 0.55f) put(MESH_BOX, {-32.78f, 8.74f, z}, {0.34f, 0.30f, 0.20f}, kMarbleWhite, MAT_MARBLE);
        for (float s : {-1.0f, 1.0f})
            block({-35 + s * 1.2f, 9.9f, 396}, {2.8f, 0.2f, 76.4f}, {0.8f, 0.72f, 0.68f}, MAT_ROOF, 0, 0.02f, 0, -s * 0.36f);
        arcade({-32.7f, 0, 359}, {-32.7f, 0, 433}, {1, 0, 0}, 0.3f, 5.0f, 3.7f, 0.46f);
        // Il portale e il tabernacolo di marmo sopra.
        put(MESH_BOX, {-32.92f, 2.3f, 397.85f}, {0.12f, 4.4f, 2.2f}, {0.20f, 0.13f, 0.09f}, MAT_WOOD);
        for (float s : {-1.3f, 0.0f, 1.3f}) shaft({-32.6f, 9.4f, 397.85f + s}, 2.0f, 0.13f, 0);
        for (float s : {-0.65f, 0.65f})
            voussoirs({-32.6f, 11.4f, 397.85f + s}, 0.52f, 0.62f, 0.14f, 0.35f, PI * 0.5f, kMarbleWhite, kMarbleGrey, 7);
        put(MESH_CONE, {-32.6f, 13.2f, 397.85f}, {1.5f, 2.0f, 1.5f}, kMarbleWhite, MAT_MARBLE);
        block({0, 3.5f, 449}, {74, 7, 3}, kMarbleWhite, MAT_MARBLE, 0, 0.1f);
        block({0, 7.15f, 449}, {74.8f, 0.4f, 3.8f}, kMarbleWhite, MAT_MARBLE, 0, 0.1f);
        arcade({-36, 0, 447.2f}, {36, 0, 447.2f}, {0, 0, -1}, 0.3f, 3.9f, 3.6f, 0.28f);
    }
    // La citta oltre le facciate: sagome con poche finestre accese.
    void skyline() {
        for (int i = 0; i < 170; i++) {
            const float side = i % 2 ? 1.0f : -1.0f;
            const float x = side * deco.range(40, 78), z = deco.range(-24, 300);
            if (z > 104 && z < 150) continue;   // lasciare libero l'Arno
            const float sx = deco.range(5, 11), sy = deco.range(8, 17), sz = deco.range(5, 11);
            block({x, sy * 0.5f, z}, {sx, sy, sz}, shade(kPlaster[deco.irange(0, 5)] * 0.55f), MAT_PLASTER, 0, 0.1f);
            put(MESH_CONE, {x, sy + 1.2f, z}, {sx * 1.35f, 2.4f, sz * 1.35f}, {0.7f, 0.6f, 0.55f}, MAT_ROOF, PI * 0.25f);
            for (int k = 0; k < 5; k++)
                put(MESH_BOX, {x - side * (sx * 0.5f + 0.02f), deco.range(2, sy - 1), z + deco.range(-sz * 0.4f, sz * 0.4f)},
                    {0.06f, 1.0f, 0.6f}, kWindowWarm * deco.range(0.35f, 0.8f), MAT_PLAIN, 0, 0, 0, L_WINDOW);
        }
        // La riva nord oltre i primi palazzi e il campanile lontano.
        for (int i = 0; i < 26; i++) {
            const float x = deco.range(-70, 70), z = deco.range(156, 215), sy = deco.range(11, 20);
            if (std::fabs(x) < 24) continue;
            block({x, sy * 0.5f, z}, {8, sy, 8}, shade(kPlaster[deco.irange(0, 5)] * 0.55f), MAT_PLASTER, 0, 0.1f);
            put(MESH_CONE, {x, sy + 1.4f, z}, {11, 2.8f, 11}, {0.7f, 0.6f, 0.55f}, MAT_ROOF, PI * 0.25f);
        }
    }
    // I rottami del Pendolo Isocrono.
    void wreck(const Vec3& c) {
        const float y = w.ground(c.x, c.z);
        put(MESH_CYL, {c.x, y + 0.08f, c.z}, {5.4f, 0.16f, 5.4f}, {0.55f, 0.56f, 0.60f}, MAT_METAL);
        put(MESH_CYL, {c.x, y + 0.18f, c.z}, {4.2f, 0.08f, 4.2f}, kGoldTint * 0.8f, MAT_GOLD);
        // Tre anelli di sostegno, ciascuno fatto di due archi: uno intero, uno storto, uno caduto.
        auto ring = [&](const Vec3& p, float d, float yaw, float pitch, const Vec3& tint, MatId mat) {
            put(MESH_ARCH, p, {d, d, 0.22f}, tint, mat, yaw, pitch);
            put(MESH_ARCH, p, {d, d, 0.22f}, tint, mat, yaw, pitch, PI);
        };
        ring({c.x, y + 2.1f, c.z}, 4.4f, 0.5f, 0, kGoldTint, MAT_GOLD);
        ring({c.x, y + 2.1f, c.z}, 3.6f, 1.9f, 0.45f, {0.6f, 0.62f, 0.68f}, MAT_METAL);
        w.fallen.clear();
        auto fall = [&](MeshId id, const Vec3& p, const Vec3& size, const Vec3& tint, float yaw, float pitch, float roll) {
            w.fallen.push_back({id, scaling(size) * rotZ(roll) * rotX(pitch) * rotY(yaw) * translation(p), tint, MAT_METAL, 0});
        };
        for (float roll : {0.0f, PI}) fall(MESH_ARCH, {c.x + 2.6f, y + 0.3f, c.z - 0.8f}, {2.8f, 2.8f, 0.22f}, {0.6f, 0.62f, 0.68f}, 0.9f, 1.42f, roll);
        put(MESH_CYL, {c.x + 0.25f, y + 2.6f, c.z}, {0.1f, 3.0f, 0.1f}, {0.6f, 0.62f, 0.68f}, MAT_METAL, 0, 0, 0.18f);
        put(MESH_SPHERE, {c.x - 0.05f, y + 1.0f, c.z}, {0.9f, 0.9f, 0.9f}, kGoldTint, MAT_GOLD);
        for (float s : {-1.0f, 1.0f}) {
            block({c.x + s * 2.4f, y + 1.3f, c.z + 0.6f * s}, {0.3f, 2.6f, 0.3f}, {0.5f, 0.52f, 0.58f}, MAT_METAL, 0, 0.05f, 0, s * 0.12f);
            put(MESH_BOX, {c.x + s * 2.6f, y + 2.7f, c.z + 0.6f * s}, {0.34f, 0.2f, 0.34f}, {0.3f, 0.85f, 1.0f}, MAT_PLAIN, 0, 0, 0,
                L_LUMINI);
        }
        for (int i = 0; i < 16; i++) {   // schegge e cavi
            const float a = deco.range(0, TAU), d = deco.range(2.4f, 4.6f);
            const Vec3 p(c.x + std::sin(a) * d, 0, c.z + std::cos(a) * d);
            const float length_ = deco.range(0.15f, 0.7f), width = deco.range(0.08f, 0.35f);
            fall(MESH_BOX, {p.x, w.ground(p.x, p.z) + 0.06f, p.z}, {length_, 0.08f, width}, {0.5f, 0.5f, 0.55f}, a, 0, 0);
        }
        circle(c.x, c.z, 2.1f, 3.5f, false);
        light({c.x, y + 2.0f, c.z}, {0.6f, 2.0f, 3.2f}, 12.0f);
    }
    // Il Pendolo ai piedi della Torre (la sfera la disegna la scena, perche oscilla).
    void pendulumFrame(const Vec3& c) {
        for (float s : {-2.2f, 2.2f}) {
            block({c.x + s, 2.6f, c.z}, {0.3f, 5.2f, 0.3f}, kGoldTint, MAT_GOLD, 0, 0.06f);
            block({c.x + s, 0.2f, c.z}, {0.8f, 0.4f, 0.8f}, kStone, MAT_MARBLE);
            circle(c.x + s, c.z, 0.3f, 5.2f, false);
        }
        put(MESH_ARCH, {c.x, 5.2f, c.z}, {4.7f, 2.6f, 0.3f}, kGoldTint, MAT_GOLD);
    }
};

static float terrainHeight(float x, float z) { return inRiver(x, z) ? -3.2f : 0.0f; }

}  // namespace

int regionAt(float z) { return z < 146 ? 0 : (z < 277 ? 1 : 2); }
const char* regionName(int r) {
    static const char* names[] = {"I Lungarni", "Piazza dei Cavalieri", "Piazza dei Miracoli"};
    return names[r];
}

void World::build() {
    heights.assign((size_t)kNX * kNZ, 0.0f);
    for (int j = 0; j < kNZ; j++)
        for (int i = 0; i < kNX; i++) heights[(size_t)j * kNX + i] = terrainHeight(kX0 + i, kZ0 + j);

    colliders.clear();
    lights.clear();
    grass.clear();
    banners.clear();
    notes.clear();
    Builder b(*this);

    arenas[0] = {0, 126, 18, K_CAMPIONE, -1, -1};
    arenas[1] = {0, 256, 18, K_CONTE, -1, -1};
    arenas[2] = {0, 384, 20, K_PENDENTE, -1, -1};
    bellPos = {0, 0, 415.5f};
    towerBase = {0, 0, 426};
    wreck = {5.5f, 0, 10};
    galileoSpot[0] = {-1.0f, 0, 9.6f};
    galileoSpot[1] = {-5.5f, 0, 229};
    galileoSpot[2] = {0.6f, 0, 361};
    kinzicaSpot = {20, 0, 72};
    ghostSpots[0] = {-4, 0, 40};
    ghostSpots[1] = {6, 0, 97};
    ghostSpots[2] = {-4, 0, 188};
    ghostSpots[3] = {3, 0, 306};

    lanterns = {{{-2.6f, 0, 6}, "Corso Italia"},       {{-9, 0, 96}, "Lungarno Gambacorti"},
                {{6, 0, 154}, "Borgo Stretto"},        {{-10, 0, 231}, "Torre della Muda"},
                {{-7, 0, 284}, "Via Santa Maria"},     {{9, 0, 357}, "Piazza dei Miracoli"}};
    for (auto& l : lanterns) l.pos.y = ground(l.pos.x, l.pos.z);

    spawns = {{K_HOLLOW, -6, 30}, {K_HOLLOW, 8, 42}, {K_HOLLOW, -3, 57}, {K_HOLLOW, 12, 66}, {K_HOLLOW, -13, 75},
              {K_BRUTE, 3, 85},
              {K_HOLLOW, 10, 178}, {K_MONK, -8, 175}, {K_HOLLOW, 0, 183}, {K_MONK, 8, 193}, {K_HOLLOW, -7, 202},
              {K_BRUTE, 4, 212}, {K_MONK, 1, 226},
              {K_HOLLOW, 10, 300}, {K_KNIGHT, -5, 304}, {K_KNIGHT, 6, 320}, {K_MONK, -13, 329}, {K_HOLLOW, 3, 337},
              {K_BRUTE, -7, 343}, {K_KNIGHT, 0, 350}, {K_MONK, 15, 347}};

    // Dove si leggono i frammenti del diario.
    const float notePlaces[NT_COUNT][3] = {
        {2.2f, 12.6f, NT_REGISTRO}, {-12.5f, 26, NT_VOLANTINO}, {-24, 101, NT_VERBALE},    {14, 103, NT_DISEGNO},
        {27, 66, NT_KINZICA},       {-8, 168, NT_MARTA},        {-15.6f, 256, NT_LAPIDE}, {-14.0f, 251, NT_TACCHE},
        {14, 312, NT_TACCUINO},     {-6, 352, NT_LETTERA},
    };
    for (const auto& n : notePlaces) notes.push_back({Vec3(n[0], ground(n[0], n[1]), n[1]), (int)n[2]});

    // ---- Terreno: materiale per cella, tinta per vertice.
    for (int j = 0; j < kNZ - 1; j++) {
        for (int i = 0; i < kNX - 1; i++) {
            const float x = kX0 + i, z = kZ0 + j, cx = x + 0.5f, cz = z + 0.5f;
            MeshData& md = b.at(z);
            auto heightAt = [&](int ii, int jj) {
                ii = std::max(0, std::min(ii, kNX - 1));
                jj = std::max(0, std::min(jj, kNZ - 1));
                return heights[(size_t)jj * kNX + ii];
            };
            int mat = MAT_STREET;
            Vec3 tint(0.90f, 0.87f, 0.82f);
            const bool sloped = heightAt(i, j) != heightAt(i + 1, j) || heightAt(i, j) != heightAt(i, j + 1) ||
                                heightAt(i, j) != heightAt(i + 1, j + 1);
            if (inRiver(cx, cz) && !sloped) {
                mat = MAT_SOIL;
                tint = {0.4f, 0.4f, 0.4f};
            } else if (sloped) {
                mat = MAT_RUIN;
                tint = kStone;
            } else if (cz > 84 && cz < 98 && std::fabs(cx) < 31) {
                mat = MAT_ASPHALT;
                tint = {0.85f, 0.85f, 0.88f};
                if (std::fabs(cz - 91) < 0.6f && ((i / 3) & 1)) tint = {1.9f, 1.9f, 1.8f};   // mezzeria
            } else if (cz >= 318 && cz < 404) {
                mat = std::fabs(cx) < 3.0f ? MAT_STREET : MAT_SOIL;
                if (mat == MAT_SOIL) tint = {0.30f, 0.82f, 0.20f};
            } else if (cz >= 404) {
                mat = MAT_MARBLE;
                tint = {0.66f, 0.64f, 0.60f};
            }
            uint32_t base = (uint32_t)md.v.size();
            for (int k = 0; k < 4; k++) {
                const int ii = i + (k & 1), jj = j + (k >> 1);
                const Vec3 p(kX0 + ii, heightAt(ii, jj), kZ0 + jj);
                const Vec3 n = sloped ? normalize(Vec3(heightAt(ii - 1, jj) - heightAt(ii + 1, jj), 2.0f,
                                                       heightAt(ii, jj - 1) - heightAt(ii, jj + 1)))
                                      : Vec3(0, 1, 0);
                const float shadeK = 0.86f + 0.28f * fbm(p.x * 0.17f, p.z * 0.17f, 3);
                md.v.push_back({p, n, packColor(tint * shadeK), p, n, (uint32_t)mat | ((uint32_t)mat << 8)});
            }
            md.i.insert(md.i.end(), {base, base + 2, base + 1, base + 1, base + 2, base + 3});
        }
    }

    // ---- Cerchi di marmo nelle arene.
    for (const Arena& a : arenas) {
        const Vec3 tint = a.z < 200 ? Vec3(0.62f, 0.36f, 0.30f) : Vec3(0.74f, 0.71f, 0.64f);
        const float rings[2][2] = {{0.55f, 0.55f}, {0.82f, 0.40f}};
        for (const auto& ring : rings) {
            const int segments = 96;
            MeshData& md = b.at(a.z);
            const uint32_t mat = MAT_MARBLE | (MAT_MARBLE << 8);
            for (int i = 0; i <= segments; i++) {
                const float ang = TAU * i / segments;
                for (const float side : {-1.0f, 1.0f}) {
                    const float r = a.radius * ring[0] + side * ring[1];
                    const Vec3 p(a.x + std::sin(ang) * r, 0.012f, a.z + std::cos(ang) * r), up(0, 1, 0);
                    md.v.push_back({p, up, packColor(tint), p, up, mat});
                }
                if (i == 0) continue;
                const uint32_t n = (uint32_t)md.v.size();
                md.i.insert(md.i.end(), {n - 4, n - 3, n - 1, n - 4, n - 1, n - 2});
            }
        }
    }

    // ---- L'Arno
    {
        const Vec3 tint(0.14f, 0.21f, 0.24f);
        MeshData& md = b.at(126);
        const uint32_t base = (uint32_t)md.v.size(), mat = MAT_WATER | (MAT_WATER << 8);
        const Vec3 up(0, 1, 0);
        for (const Vec3& p : {Vec3(-90, kWater, 107.0f), Vec3(90, kWater, 107.0f), Vec3(-90, kWater, 147.0f), Vec3(90, kWater, 147.0f)})
            md.v.push_back({p, up, packColor(tint), p, up, mat});
        md.i.insert(md.i.end(), {base, base + 2, base + 1, base + 1, base + 2, base + 3});
        for (int i = 0; i < 520; i++) {   // i lumini affidati alla corrente
            const float x = b.deco.range(-58, 58), z = b.deco.range(108.5f, 145);
            if (outside(x, z) < 1.5f) continue;
            b.lumino({x, kWater + 0.06f, z}, 0.09f);
        }
        for (float x : {-22.0f, 22.0f}) b.light({x, 0.0f, 126}, {1.6f, 0.95f, 0.4f}, 16.0f);
    }

    // ---- Regione 1: Corso Italia e i Lungarni
    const Vec3 corsoIn(0, 0, 14), lungarnoIn(0, 0, 70);
    b.facade(-16, -8, -16, 34, 10, corsoIn, 0.45f);
    b.facade(16, -8, 16, 34, 10, corsoIn, 0.45f);
    b.facade(-16, -8, 16, -8, 11, corsoIn, 0.5f);
    b.facade(-31, 34, -16, 34, 10, lungarnoIn, 0.7f);
    b.facade(16, 34, 31, 34, 10, lungarnoIn, 0.7f);
    b.facade(-31, 34, -31, 106, 11, lungarnoIn, 0.9f);
    b.facade(31, 34, 31, 106, 11, lungarnoIn, 0.9f);
    b.balustrade(-31, 106.6f, -4.9f, 106.6f);
    b.balustrade(4.9f, 106.6f, 31, 106.6f);
    for (float s : {-1.0f, 1.0f}) {
        b.balustrade(s * 4.95f, 106.6f, s * 4.95f, 108.6f);
        b.balustrade(s * 4.95f, 143.4f, s * 4.95f, 148.2f);
    }
    for (float x : {-25.0f, -15.0f, 15.0f, 25.0f}) b.lamp(x, 104.6f);
    for (float z : {46.0f, 66.0f, 88.0f})
        for (float x : {-28.5f, 28.5f}) b.lamp(x, z);
    b.lamp(-13, 8);
    b.lamp(13, 24);
    b.wreck(wreck);
    b.car(-11.5f, 18, 0.08f, {0.62f, 0.64f, 0.70f});
    b.car(12.0f, 3, PI - 0.12f, {0.55f, 0.10f, 0.08f});
    b.car(-17.5f, 92, PI * 0.5f, {0.16f, 0.24f, 0.45f});
    b.car(9, 87.5f, -PI * 0.5f - 0.35f, {0.80f, 0.78f, 0.72f});
    b.car(-22, 97.5f, PI * 0.5f + 0.2f, {0.12f, 0.22f, 0.55f}, true);   // il verbale del 2019
    b.barrier(-20.5f, 101.5f, 0.25f);
    b.barrier(-27, 100, -0.2f);
    b.barrier(13, 33, 0.1f);
    b.table(10.5f, 20);
    b.table(12, 27);
    b.table(-24, 46);
    b.table(-21, 53);
    // Orologio del Corso, su una colonnina.
    b.put(MESH_CYL, {-10, 1.6f, 14}, {0.16f, 3.2f, 0.16f}, kIron, MAT_METAL);
    b.clock({-10, 3.6f, 14}, PI, 1.0f);
    b.circle(-10, 14, 0.25f, 3.2f, false);
    // La campana di guardia di Kinzica.
    for (float s : {-1.0f, 1.0f}) {
        b.block({23.5f, 1.7f, 72 + s * 1.1f}, {0.22f, 3.4f, 0.22f}, {0.5f, 0.36f, 0.25f}, MAT_WOOD);
        b.circle(23.5f, 72 + s * 1.1f, 0.2f, 3.4f, false);
    }
    b.block({23.5f, 3.45f, 72}, {0.25f, 0.22f, 2.7f}, {0.5f, 0.36f, 0.25f}, MAT_WOOD);
    b.put(MESH_SKIRT, {23.5f, 2.75f, 72}, {1.1f, 0.95f, 1.1f}, {0.72f, 0.52f, 0.26f}, MAT_GOLD);
    b.put(MESH_SPHERE, {23.5f, 3.2f, 72}, {0.62f, 0.5f, 0.62f}, {0.72f, 0.52f, 0.26f}, MAT_GOLD);
    // Targa sul muro di ponente.
    b.block({30.3f, 1.8f, 66}, {0.12f, 1.1f, 1.7f}, kMarbleWhite, MAT_MARBLE);
    b.inscription({30.23f, 2.15f, 66}, -PI * 0.5f, 1.35f, 5);
    b.obb(-15.3f, 250.8f, 0.14f, 1.2f, 0, 2.3f, false);
    b.candles(14.6f, 104.2f);
    b.candles(5.4f, 102.0f);
    // Imbocco del ponte.
    for (float s : {-1.0f, 1.0f}) {
        b.column(s * 6.2f, 103.5f, 4.6f, 0.42f);
        b.put(MESH_SPHERE, {s * 6.2f, 5.15f, 103.5f}, {0.9f, 0.9f, 0.9f}, kGoldTint, MAT_GOLD);
        b.brazier(s * 5.7f, 101.5f);
    }

    // ---- Ponte di Mezzo (arena 1): i colori del Gioco del Ponte.
    b.arenaRing(arenas[0], 0);
    for (int i = 0; i < 6; i++) {
        const float a = TAU * (i + 0.5f) / 6.0f;
        if (i % 3 == 1) b.banner(std::sin(a) * 16.6f, 126 + std::cos(a) * 16.6f, a + PI);
        else b.brazier(std::sin(a) * 16.4f, 126 + std::cos(a) * 16.4f);
    }
    for (float s : {-1.0f, 1.0f})   // piloni sotto l'impalcato
        for (float z : {113.0f, 139.0f}) b.block({s * 13.0f, -2.4f, z}, {3.2f, 4.2f, 4.4f}, kStone, MAT_RUIN, 0, 0.3f);

    // ---- La riva nord dell'Arno, tutta lumini.
    const Vec3 river(0, 0, 100);
    b.facade(-58, 148.2f, -5.2f, 148.2f, 12, river, 1.0f);
    b.facade(5.2f, 148.2f, 58, 148.2f, 12, river, 1.0f);
    b.put(MESH_ARCH, {0, 5.2f, 148.2f}, {10.8f, 7.0f, 1.0f}, kMarbleWhite, MAT_MARBLE);
    for (float x : {-5.3f, 5.3f}) b.block({x, 2.6f, 148.2f}, {0.9f, 5.2f, 1.2f}, kMarbleWhite, MAT_MARBLE);
    b.clock({-13.5f, 9.4f, 147.4f}, PI, 2.2f);

    // ---- Regione 2: Borgo Stretto, con i portici.
    const Vec3 borgoIn(0, 0, 192);
    b.facade(-15, 149, -15, 236, 11, borgoIn, 0.22f);
    b.facade(15, 149, 15, 236, 11, borgoIn, 0.22f);
    b.facade(-15, 236.5f, -5.0f, 236.5f, 10, borgoIn, 0.3f);
    b.facade(5.0f, 236.5f, 15, 236.5f, 10, borgoIn, 0.3f);
    for (float s : {-1.0f, 1.0f}) {
        for (int i = 0; i <= 15; i++) {
            const float z = 158.0f + i * 4.8f;
            if (s < 0 && z > 223) break;   // davanti alla lanterna il portico si apre
            b.column(s * 12.2f, z, 3.4f, 0.26f);
            if (i < 15) b.voussoirs({s * 12.2f, 3.5f, z + 2.4f}, 1.92f, 1.08f, 0.34f, 0.52f, PI * 0.5f, kStone, kStone * 0.72f, 15);
        }
        b.block({s * 13.4f, 5.0f, 194}, {2.6f, 0.5f, 76}, {0.78f, 0.6f, 0.36f}, MAT_PLASTER);
        for (int i = 0; i < 5; i++) b.lamp(s * 9.8f, 165.0f + i * 14.0f + (s > 0 ? 7.0f : 0), i % 2 == 0);
    }
    for (int i = 0; i < 12; i++) b.candles((i % 2 ? 1.0f : -1.0f) * b.rng.range(9.5f, 11.0f), 160.0f + i * 6.2f);
    b.table(-9.5f, 205);
    b.table(9.6f, 171);
    b.barrier(-3.5f, 197, 0.35f);
    b.car(7.5f, 219, 0.35f, {0.20f, 0.20f, 0.23f});

    // ---- Corridoi stretti
    for (float s : {-1.0f, 1.0f}) {
        b.facade(s * 5.2f, 236.5f, s * 5.2f, 240.0f, 8, {0, 0, 238}, 0);
        b.facade(s * 5.2f, 272.0f, s * 5.2f, 278.5f, 8, {0, 0, 275}, 0);
    }

    // ---- Piazza dei Cavalieri (arena 2) e la Torre della Muda.
    b.arenaRing(arenas[1], 1);
    b.block({-22.5f, 11, 256}, {7, 22, 7}, {0.82f, 0.62f, 0.48f}, MAT_RUIN, 0, 0.15f);
    b.block({-22.5f, 22.4f, 256}, {7.8f, 0.8f, 7.8f}, kMarbleWhite, MAT_MARBLE);
    b.put(MESH_CONE, {-22.5f, 25.2f, 256}, {11, 5, 11}, {1, 1, 1}, MAT_ROOF, PI * 0.25f);
    b.clock({-18.9f, 14, 256}, PI * 0.5f, 2.6f);
    b.block({-16.9f, 1.4f, 256}, {0.2f, 1.6f, 2.0f}, kMarbleWhite, MAT_MARBLE);       // la lapide
    b.inscription({-16.79f, 1.95f, 256}, PI * 0.5f, 1.6f, 7);
    b.block({-15.3f, 1.3f, 250.8f}, {0.25f, 2.0f, 2.4f}, {0.55f, 0.5f, 0.46f}, MAT_RUIN);   // le tacche
    for (int g = 0; g < 9; g++)
        for (int k = 0; k < 4; k++)
            b.put(MESH_BOX, {-15.14f, 1.95f - (g / 3) * 0.42f, 249.85f + (g % 3) * 0.72f + k * 0.11f}, {0.02f, 0.3f, 0.035f},
                  {0.92f, 0.88f, 0.8f}, MAT_PLAIN, 0, 0.05f * k);
    for (int i = 0; i < 8; i++) {
        const float a = TAU * (i + 0.5f) / 8.0f;
        b.candles(std::sin(a) * 15.4f, 256 + std::cos(a) * 15.4f);
    }

    // ---- Regione 3: via Santa Maria, poi il prato.
    const Vec3 viaIn(0, 0, 298);
    b.facade(-18, 278.5f, -18, 319, 10, viaIn, 0.3f);
    b.facade(18, 278.5f, 18, 319, 10, viaIn, 0.3f);
    b.facade(-18, 278.5f, -5.0f, 278.5f, 9, viaIn, 0.3f);
    b.facade(5.0f, 278.5f, 18, 278.5f, 9, viaIn, 0.3f);
    b.facade(-27, 319, -18, 319, 9, {0, 0, 340}, 0.4f);
    b.facade(18, 319, 27, 319, 9, {0, 0, 340}, 0.4f);
    for (float z : {290.0f, 308.0f})
        for (float x : {-15.5f, 15.5f}) b.lamp(x, z);
    b.car(-13, 296, 0.02f, {0.75f, 0.72f, 0.66f});
    b.car(12.5f, 312, PI + 0.1f, {0.14f, 0.30f, 0.22f});
    b.barrier(-4, 318.5f, 0.15f);
    b.barrier(6.5f, 319, -0.1f);
    b.chain(-27, 319, -27, 364);
    b.chain(27, 319, 27, 364);
    b.chain(-27, 364, -4.9f, 364);
    b.chain(4.9f, 364, 27, 364);
    for (int i = 0; i < 4; i++)
        for (float x : {-4.4f, 4.4f}) b.lamp(x * 1.05f, 324.0f + i * 11.0f, i % 2 == 0);

    // ---- Piazza dei Miracoli (arena 3), la Torre e i monumenti.
    b.arenaRing(arenas[2], 2);
    for (int i = 0; i < 8; i++) {
        const float a = TAU * (i + 0.5f) / 8.0f;
        b.brazier(std::sin(a) * 18.4f, 384 + std::cos(a) * 18.4f);
    }
    for (float s : {-1.0f, 1.0f}) b.chain(s * 10.3f, 401.5f, s * 10.3f, 434);
    b.chain(-10.3f, 434, 10.3f, 434);
    b.pendulumFrame(bellPos);
    b.leaningTower(7.2f);
    b.circle(towerBase.x, towerBase.z, 7.7f, 60.0f);
    b.cathedral();
    b.baptistery();
    b.camposanto();
    b.skyline();
    for (float x : {-9.0f, 9.0f}) b.light({x, 2.5f, 419}, {1.1f, 0.75f, 0.35f}, 12.0f);

    // ---- Il prato dei Miracoli.
    {
        const float step = 0.21f;
        for (float z = 319; z < 402; z += step)
            for (float x = -31; x < 31; x += step) {
                const float px = x + b.deco.range(-0.17f, 0.17f), pz = z + b.deco.range(-0.17f, 0.17f);
                if (std::fabs(px) < 3.3f) continue;
                const Arena& a = arenas[2];
                const float d = std::sqrt((px - a.x) * (px - a.x) + (pz - a.z) * (pz - a.z));
                if (std::fabs(d - a.radius * 0.55f) < 0.8f || std::fabs(d - a.radius * 0.82f) < 0.65f) continue;
                if (solidAt({px, 0.2f, pz}, 0.1f, false)) continue;
                const float n = fbm(px * 0.21f + 5.3f, pz * 0.21f + 1.9f, 3);
                grass.push_back({{px, ground(px, pz), pz}, clampf(0.24f + (n - 0.42f) * 0.45f, 0.17f, 0.34f) * b.deco.range(0.85f, 1.15f),
                                 b.deco.range(0, TAU), saturate(fbm(px * 0.31f, pz * 0.31f, 2) * 1.8f - 0.3f)});
            }
    }

    // ---- Muri di nebbia
    for (Arena& a : arenas) {
        a.entryCol = b.obb(a.x, a.z - a.radius + 0.35f, 4.9f, 0.5f, 0, 8, false);
        a.exitCol = b.obb(a.x, a.z + a.radius - 0.35f, 4.9f, 0.5f, 0, 8, false);
        colliders[a.entryCol].enabled = false;
    }

    // ---- Lumini che non si consumano (solidi)
    for (const Lantern& l : lanterns) b.circle(l.pos.x, l.pos.z, 0.35f, 2.0f, false);

    // Barili e giare ai lati del percorso: si possono fracassare o usare come gradino.
    static const float spots[][3] = {
        {-7.5f, 14, 0}, {-6.6f, 14.8f, 1}, {-8.3f, 14.9f, 0}, {8, 46, 1}, {8.8f, 45.1f, 1}, {-12, 70, 0}, {-11.1f, 70.6f, 0},
        {11, 92.5f, 1}, {-6.8f, 101, 0},
        {-10.8f, 160, 1}, {-9.9f, 160.7f, 1}, {10.8f, 158, 0}, {10, 200, 1}, {-10.6f, 215, 0}, {-9.7f, 214.3f, 1},
        {-16, 290, 0}, {-15.1f, 290.8f, 0}, {16, 292, 1}, {-16, 330, 1}, {17, 356, 0}, {16.2f, 355, 0},
    };
    props.clear();
    for (const auto& s : spots)
        props.push_back({Vec3(s[0], ground(s[0], s[1]), s[1]), b.circle(s[0], s[1], 0.38f, 1.0f, false), (int)s[2]});

    chunks.clear();
    Material mats[L_COUNT];
    mats[L_WINDOW] = Material(MAT_PLAIN, 1.5f);
    mats[L_LUMINI] = Material(MAT_PLAIN, 6.0f);
    // Ogni fascia si spezza in celle anche di lato: ombre vicine e scena disegnano solo quello che serve.
    for (int band = 0; band < kBands; band++)
        for (int l = 0; l < L_COUNT; l++) {
            const MeshData& all = b.layers[band][l];
            if (all.v.empty()) continue;
            constexpr int kCells = 7;
            MeshData part[kCells];
            std::vector<uint32_t> moved[kCells];
            for (size_t k = 0; k + 2 < all.i.size(); k += 3) {
                const float x = (all.v[all.i[k]].p.x + all.v[all.i[k + 1]].p.x + all.v[all.i[k + 2]].p.x) / 3.0f;
                const int c = (int)clampf((x + 70.0f) / 20.0f, 0.0f, (float)kCells - 1);
                if (moved[c].empty()) moved[c].assign(all.v.size(), UINT32_MAX);
                for (int j = 0; j < 3; j++) {
                    const uint32_t from = all.i[k + j];
                    if (moved[c][from] == UINT32_MAX) {
                        moved[c][from] = (uint32_t)part[c].v.size();
                        part[c].v.push_back(all.v[from]);
                    }
                    part[c].i.push_back(moved[c][from]);
                }
            }
            for (int c = 0; c < kCells; c++)
                if (!part[c].v.empty()) chunks.push_back({std::move(part[c]), mats[l], l == L_DETAIL});
            b.layers[band][l] = MeshData();
        }
    size_t vertices = 0, indices = 0;
    for (const StaticChunk& c : chunks) {
        vertices += c.mesh.v.size();
        indices += c.mesh.i.size();
    }
    logf("Geometria statica: %zu vertici, %zu triangoli, %.0f MB, %zu ciuffi d'erba", vertices, indices / 3,
         (vertices * sizeof(Vertex) + indices * sizeof(uint32_t)) / 1048576.0, grass.size());
}

float World::ground(float x, float z) const {
    if (heights.empty()) return 0;
    float fx = clampf(x - kX0, 0.0f, (float)kNX - 1.001f), fz = clampf(z - kZ0, 0.0f, (float)kNZ - 1.001f);
    int i = (int)fx, j = (int)fz;
    fx -= i;
    fz -= j;
    float h00 = heights[(size_t)j * kNX + i], h10 = heights[(size_t)j * kNX + i + 1];
    float h01 = heights[(size_t)(j + 1) * kNX + i], h11 = heights[(size_t)(j + 1) * kNX + i + 1];
    if (fx + fz <= 1.0f) return h00 + (h10 - h00) * fx + (h01 - h00) * fz;
    return h11 + (h01 - h11) * (1 - fx) + (h10 - h11) * (1 - fz);
}

float World::support(const Vec3& p, float feet) const {
    float best = ground(p.x, p.z);
    for (const Collider& c : colliders) {
        if (!c.enabled || !c.circle || c.height > 1.2f) continue;
        float dx = p.x - c.x, dz = p.z - c.z, r = c.radius + 0.12f;
        if (dx * dx + dz * dz > r * r) continue;
        float top = ground(c.x, c.z) + c.height;
        if (top <= feet + 0.25f && top > best) best = top;
    }
    return best;
}

void World::collide(Vec3& p, float r, float feet) const {
    for (int iter = 0; iter < 2; iter++) {
        for (const Collider& c : colliders) {
            if (!c.enabled) continue;
            float dx = p.x - c.x, dz = p.z - c.z;
            float lim = c.bound + r;
            if (std::fabs(dx) > lim || std::fabs(dz) > lim) continue;
            if (c.circle && c.height <= 1.2f && ground(c.x, c.z) + c.height <= feet + 0.25f) continue;
            if (c.circle) {
                float d2 = dx * dx + dz * dz, m = c.radius + r;
                if (d2 < m * m) {
                    float d = std::sqrt(d2);
                    if (d < 1e-4f) { p.x += m; continue; }
                    p.x = c.x + dx / d * m;
                    p.z = c.z + dz / d * m;
                }
                continue;
            }
            float cs = std::cos(c.yaw), sn = std::sin(c.yaw);
            float lx = dx * cs - dz * sn;   // asse lungo il muro
            float lz = dx * sn + dz * cs;   // asse di spessore
            float nx, nz;
            if (std::fabs(lx) < c.hx && std::fabs(lz) < c.hz) {
                float px = c.hx - std::fabs(lx), pz = c.hz - std::fabs(lz);
                if (px < pz) { nx = (lx < 0 ? -1.0f : 1.0f) * (px + r); nz = 0; }
                else { nx = 0; nz = (lz < 0 ? -1.0f : 1.0f) * (pz + r); }
            } else {
                float ex = lx - clampf(lx, -c.hx, c.hx), ez = lz - clampf(lz, -c.hz, c.hz);
                float d2 = ex * ex + ez * ez;
                if (d2 >= r * r || d2 < 1e-8f) continue;
                float d = std::sqrt(d2);
                nx = ex / d * (r - d);
                nz = ez / d * (r - d);
            }
            p.x += nx * cs + nz * sn;
            p.z += -nx * sn + nz * cs;
        }
    }
}

bool World::solidAt(const Vec3& p, float pad, bool forCamera) const {
    for (const Collider& c : colliders) {
        if (!c.enabled || (forCamera && !c.camera)) continue;
        float dx = p.x - c.x, dz = p.z - c.z;
        float lim = c.bound + pad;
        if (std::fabs(dx) > lim || std::fabs(dz) > lim || p.y > ground(c.x, c.z) + c.height) continue;
        if (c.circle) {
            float m = c.radius + pad;
            if (dx * dx + dz * dz < m * m) return true;
        } else {
            float cs = std::cos(c.yaw), sn = std::sin(c.yaw);
            if (std::fabs(dx * cs - dz * sn) < c.hx + pad && std::fabs(dx * sn + dz * cs) < c.hz + pad) return true;
        }
    }
    return false;
}
