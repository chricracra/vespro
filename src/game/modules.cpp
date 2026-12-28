// I pezzi che si ripetono nella citta, modellati qui da zero: ogni forma si costruisce una volta sola.
// Coordinate locali: x lungo il muro, y in alto dalla soglia, z verso l'esterno (negativo dentro il vano).
#include "city.h"

namespace {

const Vec3 kMdMarble(0.86f, 0.83f, 0.76f), kMdStone(0.70f, 0.66f, 0.60f), kMdCream(0.74f, 0.68f, 0.56f);
const Vec3 kMdWood(0.34f, 0.23f, 0.14f), kMdIron(0.17f, 0.16f, 0.15f), kMdGold(0.85f, 0.67f, 0.30f);
const Vec3 kMdCandle(1.0f, 0.66f, 0.28f), kMdWarm(1.0f, 0.62f, 0.28f), kMdTerracotta(0.66f, 0.34f, 0.22f);

struct Shape {
    CityBuilder& b;
    MeshData m;
    Rng rng;
    Shape(CityBuilder& builder, uint32_t seed) : b(builder), rng(seed) {}
    void part(MeshId id, const Vec3& c, const Vec3& s, const Vec3& tint, int mat, float yaw = 0, float pitch = 0, float roll = 0) {
        appendMesh(m, b.prim[id], s, rotZ(roll) * rotX(pitch) * rotY(yaw) * translation(c), tint, mat,
                   {rng.range(0, 9), rng.range(0, 9), rng.range(0, 9)});
    }
    void box(const Vec3& c, const Vec3& s, const Vec3& tint, int mat, float yaw = 0, float pitch = 0, float roll = 0) {
        part(MESH_BOX, c, s, tint, mat, yaw, pitch, roll);
    }
    // Un cilindro da 'a' a 'c'.
    void rod(const Vec3& a, const Vec3& c, float radius, const Vec3& tint, int mat) {
        const Vec3 d = c - a;
        const float l = length(d);
        if (l < 1e-4f) return;
        const float pitch = std::acos(clampf(d.y / l, -1.0f, 1.0f)), yaw = std::atan2(d.x, d.z);
        part(MESH_CYL, (a + c) * 0.5f, {radius * 2, l, radius * 2}, tint, mat, yaw, pitch);
    }
    // Una foglia (o un ciuffetto): un rombo orientato a caso, illuminato come se guardasse 'normal'.
    void leaf(const Vec3& c, float size, const Vec3& normal, const Vec3& tint) {
        Vec3 u = normalize(Vec3(rng.range(-1, 1), rng.range(-0.7f, 0.7f), rng.range(-1, 1)));
        if (length(u) < 0.5f) u = {1, 0, 0};
        Vec3 v = normalize(cross(u, Vec3(rng.range(-1, 1), 1.0f, rng.range(-1, 1))));
        u *= size;
        v *= size * 0.55f;
        const uint32_t base = (uint32_t)m.v.size(), col = packColor(tint);
        const uint32_t mat = MAT_PLAIN | (MAT_PLAIN << 8);
        for (const Vec3& p : {c - u, c + v, c + u, c - v}) m.v.push_back({p, normal, col, p, normal, mat});
        for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) m.i.push_back(base + i);
    }
    // Chioma: foglie in un ellissoide, piu fitte verso il guscio.
    void crown(const Vec3& c, const Vec3& r, int count, float size, const Vec3& green) {
        for (int i = 0; i < count; i++) {
            Vec3 d;
            do d = {rng.range(-1, 1), rng.range(-1, 1), rng.range(-1, 1)};
            while (dot(d, d) > 1.0f || dot(d, d) < 0.02f);
            const float shell = std::pow(length(d), 0.35f);
            d = normalize(d) * shell;
            const Vec3 p = c + d * r;
            const Vec3 n = normalize(d + Vec3(0, 0.45f, 0));
            // Piu scure dentro e sotto, come una chioma vera.
            const float shadeIn = 0.62f + 0.38f * shell + 0.12f * d.y;
            leaf(p, size * rng.range(0.75f, 1.25f), n, green * (shadeIn * rng.range(0.85f, 1.15f)));
        }
    }
};

void windowFrame(Shape& s) {
    for (float x : {-0.61f, 0.61f}) s.box({x, 0.85f, 0.012f}, {0.12f, 1.72f, 0.07f}, kMdMarble, MAT_MARBLE);
    s.box({0, 1.775f, 0.03f}, {1.36f, 0.13f, 0.10f}, kMdMarble, MAT_MARBLE);
    s.box({0, 1.865f, 0.055f}, {1.46f, 0.05f, 0.15f}, kMdMarble, MAT_MARBLE);
    s.box({0, -0.055f, 0.06f}, {1.40f, 0.09f, 0.20f}, kMdMarble, MAT_MARBLE);
    for (float x : {-0.45f, 0.45f}) s.box({x, -0.17f, 0.035f}, {0.10f, 0.13f, 0.11f}, kMdMarble, MAT_MARBLE);
    // Telaio di legno in fondo al vano.
    for (float x : {-0.522f, 0.522f}) s.box({x, 0.85f, -0.14f}, {0.056f, 1.70f, 0.05f}, kMdCream, MAT_WOOD);
    for (float y : {0.035f, 1.668f}) s.box({0, y, -0.14f}, {1.10f, 0.065f, 0.05f}, kMdCream, MAT_WOOD);
    s.box({0, 0.85f, -0.138f}, {0.065f, 1.70f, 0.045f}, kMdCream, MAT_WOOD);
    for (float y : {0.62f, 1.18f}) s.box({0, y, -0.145f}, {1.08f, 0.035f, 0.035f}, kMdCream, MAT_WOOD);
}

void shutterLeaf(Shape& s, float cx, float width, float z) {
    const Vec3 white(1, 1, 1), dim(0.55f, 0.55f, 0.55f);
    for (float side : {-1.0f, 1.0f}) s.box({cx + side * (width * 0.5f - 0.028f), 0.85f, z}, {0.056f, 1.70f, 0.05f}, white, MAT_WOOD);
    for (float y : {0.045f, 0.82f, 1.655f}) s.box({cx, y, z}, {width - 0.05f, 0.09f, 0.048f}, white, MAT_WOOD);
    s.box({cx, 0.85f, z - 0.022f}, {width - 0.06f, 1.62f, 0.008f}, dim, MAT_WOOD);
    for (int k = 0; k < 14; k++) {
        const float y = 0.15f + k * 0.108f;
        if (std::fabs(y - 0.82f) < 0.08f) continue;
        s.box({cx, y, z + 0.002f}, {width - 0.11f, 0.078f, 0.014f}, white, MAT_WOOD, 0, 0.55f);
    }
}

void door(Shape& s) {
    s.box({0, 1.45f, -0.16f}, {1.40f, 2.90f, 0.05f}, kMdWood * 0.8f, MAT_WOOD);
    for (float x : {-0.34f, 0.34f})
        for (float y : {0.55f, 1.45f, 2.38f}) {
            s.box({x, y, -0.125f}, {0.50f, y > 2.0f ? 0.62f : 0.74f, 0.03f}, kMdWood, MAT_WOOD);
            s.box({x, y, -0.105f}, {0.34f, y > 2.0f ? 0.46f : 0.58f, 0.025f}, kMdWood * 0.9f, MAT_WOOD);
        }
    s.box({0, 1.45f, -0.12f}, {0.03f, 2.90f, 0.02f}, {0.05f, 0.04f, 0.03f}, MAT_PLAIN);
    for (float x : {-0.12f, 0.12f}) s.part(MESH_SPHERE, {x, 1.30f, -0.09f}, {0.08f, 0.08f, 0.07f}, kMdGold, MAT_GOLD);
    for (float x : {-0.81f, 0.81f}) s.box({x, 1.45f, 0.01f}, {0.21f, 2.90f, 0.11f}, kMdMarble, MAT_MARBLE);
    s.box({0, 3.01f, 0.03f}, {1.86f, 0.20f, 0.15f}, kMdMarble, MAT_MARBLE);
    s.part(MESH_ARCH, {0, 3.11f, 0.02f}, {1.66f, 1.15f, 0.14f}, kMdMarble, MAT_MARBLE);
    s.box({0, 0.05f, 0.20f}, {1.90f, 0.11f, 0.42f}, kMdStone, MAT_RUIN);
}

void shop(Shape& s) {
    const Vec3 frame = kMdWood * 0.75f;
    for (float x : {-1.13f, 1.13f}) s.box({x, 1.45f, -0.02f}, {0.14f, 2.92f, 0.14f}, frame, MAT_WOOD);
    s.box({0, 2.93f, -0.02f}, {2.40f, 0.14f, 0.14f}, frame, MAT_WOOD);
    for (float x : {-0.55f, 0.0f, 0.55f}) s.box({x, 1.45f, -0.13f}, {0.055f, 2.90f, 0.05f}, frame, MAT_WOOD);
    for (float y : {0.52f, 2.30f}) s.box({0, y, -0.13f}, {2.20f, 0.07f, 0.06f}, frame, MAT_WOOD);
    s.box({0, 0.24f, -0.10f}, {2.20f, 0.48f, 0.08f}, frame * 0.9f, MAT_WOOD);
    for (int k = 0; k < 11; k++) {   // merce in vetrina, controluce
        const float h = s.rng.range(0.14f, 0.52f);
        s.box({-0.98f + k * 0.196f, 0.55f + h * 0.5f, -0.155f}, {s.rng.range(0.08f, 0.17f), h, 0.02f}, {0.11f, 0.08f, 0.06f},
              MAT_PLAIN);
    }
    s.box({0, 3.22f, 0.045f}, {2.50f, 0.36f, 0.06f}, {0.17f, 0.12f, 0.09f}, MAT_WOOD);
    for (float y : {3.06f, 3.39f}) s.box({0, y, 0.085f}, {2.54f, 0.03f, 0.04f}, kMdGold, MAT_GOLD);
    float u = -0.95f;
    while (u < 0.9f) {   // lettere ormai illeggibili
        const float w = s.rng.range(0.035f, 0.075f);
        if (s.rng.f() < 0.82f) s.box({u + w * 0.5f, 3.22f, 0.082f}, {w, s.rng.range(0.13f, 0.18f), 0.012f}, kMdGold, MAT_GOLD);
        u += w + 0.028f;
    }
}

void balcony(Shape& s) {
    s.box({0, -0.075f, 0.31f}, {1.80f, 0.13f, 0.64f}, kMdMarble, MAT_MARBLE);
    for (float x : {-0.66f, 0.66f}) {
        s.box({x, -0.22f, 0.17f}, {0.13f, 0.17f, 0.34f}, kMdMarble, MAT_MARBLE);
        s.box({x, -0.36f, 0.08f}, {0.13f, 0.14f, 0.16f}, kMdMarble, MAT_MARBLE);
    }
    for (float x = -0.85f; x <= 0.86f; x += 0.1215f) s.box({x, 0.46f, 0.59f}, {0.022f, 0.94f, 0.022f}, kMdIron, MAT_METAL);
    for (float x : {-0.87f, 0.87f}) {
        for (float z = 0.09f; z < 0.55f; z += 0.125f) s.box({x, 0.46f, z}, {0.022f, 0.94f, 0.022f}, kMdIron, MAT_METAL);
        s.box({x, 0.95f, 0.31f}, {0.05f, 0.045f, 0.62f}, kMdIron, MAT_METAL);
    }
    s.box({0, 0.95f, 0.59f}, {1.80f, 0.05f, 0.06f}, kMdIron, MAT_METAL);
    s.box({0, 0.08f, 0.59f}, {1.76f, 0.025f, 0.025f}, kMdIron, MAT_METAL);
    for (float x : {-0.55f, 0.52f}) {   // vasi di gerani
        s.part(MESH_CONE, {x, 0.12f, 0.38f}, {0.26f, 0.26f, 0.26f}, kMdTerracotta, MAT_ROOF, 0, PI);
        for (int i = 0; i < 60; i++) {
            const Vec3 p(x + s.rng.range(-0.19f, 0.19f), s.rng.range(0.24f, 0.46f), 0.38f + s.rng.range(-0.14f, 0.14f));
            s.leaf(p, 0.055f, {0, 0.7f, 0.7f}, s.rng.f() < 0.2f ? Vec3(0.75f, 0.08f, 0.07f) : Vec3(0.17f, 0.32f, 0.10f));
        }
    }
}

// La "biancheria": i telai di legno bianco della Luminara, con i lumini.
void luminaria(Shape& s) {
    const Vec3 white(0.86f, 0.83f, 0.76f);
    for (float x : {-0.80f, 0.80f}) s.box({x, 0.90f, 0.16f}, {0.05f, 2.30f, 0.035f}, white, MAT_WOOD);
    for (float y : {-0.22f, 2.04f}) s.box({0, y, 0.16f}, {1.65f, 0.05f, 0.035f}, white, MAT_WOOD);
    s.part(MESH_ARCH, {0, 2.06f, 0.16f}, {1.66f, 1.20f, 0.04f}, white, MAT_WOOD);
    s.box({0, 2.82f, 0.16f}, {0.05f, 0.34f, 0.035f}, white, MAT_WOOD);
    s.box({0, 2.87f, 0.16f}, {0.22f, 0.045f, 0.035f}, white, MAT_WOOD);
}

void luminariaLights(Shape& s) {
    auto lamp = [&](float x, float y) {
        s.box({x, y, 0.21f}, {0.052f, 0.072f, 0.052f}, kMdCandle * s.rng.range(0.85f, 1.05f), MAT_PLAIN);
    };
    for (float x : {-0.80f, 0.80f})
        for (float y = -0.12f; y < 2.0f; y += 0.29f) lamp(x, y);
    for (float x = -0.58f; x < 0.6f; x += 0.29f) lamp(x, -0.17f);
    for (int i = 0; i <= 8; i++) {
        const float a = PI * i / 8;
        lamp(std::cos(a) * 0.80f, 2.09f + std::sin(a) * 0.58f);
    }
    lamp(0, 3.02f);
}

void eaveTiles(Shape& s) {
    // Un metro e venti di coppi che sporgono dalla gronda, pendenti verso fuori.
    const int columns = 5, sides = 5;
    const Vec3 tint(0.95f, 0.88f, 0.82f);
    for (int c = 0; c < columns; c++) {
        const float x = -0.6f + (c + 0.5f) * 0.24f;
        const uint32_t base = (uint32_t)s.m.v.size(), col = packColor(tint * s.rng.range(0.85f, 1.1f));
        const uint32_t mat = MAT_ROOF | (MAT_ROOF << 8);
        const float drop = s.rng.range(-0.012f, 0.012f);
        for (int end = 0; end < 2; end++)
            for (int k = 0; k <= sides; k++) {
                const float a = PI * k / sides, radius = end ? 0.085f : 0.105f;
                const Vec3 n(std::cos(a), std::sin(a), 0);
                const Vec3 p(x + n.x * radius, (end ? -0.10f : 0.12f) + n.y * radius * 0.85f + drop, end ? 0.14f : -0.42f);
                s.m.v.push_back({p, n, col, p, n, mat});
            }
        for (int k = 0; k < sides; k++) {
            const uint32_t a = base + k, b = base + k + sides + 1;
            for (uint32_t i : {a, b, a + 1, a + 1, b, b + 1}) s.m.i.push_back(i);
        }
    }
}

void streetLamp(Shape& s) {
    auto turn = [&](float y, float h, float r) { s.part(MESH_CYL, {0, y, 0}, {r * 2, h, r * 2}, kMdIron, MAT_METAL); };
    s.box({0, 0.07f, 0}, {0.44f, 0.14f, 0.44f}, kMdIron, MAT_METAL, PI * 0.25f);
    turn(0.28f, 0.28f, 0.15f);
    s.part(MESH_SPHERE, {0, 0.48f, 0}, {0.30f, 0.20f, 0.30f}, kMdIron, MAT_METAL);
    turn(0.80f, 0.56f, 0.095f);
    turn(1.12f, 0.08f, 0.125f);
    turn(2.55f, 2.80f, 0.060f);
    turn(3.98f, 0.07f, 0.095f);
    turn(4.14f, 0.26f, 0.042f);
    s.box({0, 4.38f, 0}, {0.30f, 0.06f, 0.30f}, kMdIron, MAT_METAL);
    for (float x : {-0.135f, 0.135f})
        for (float z : {-0.135f, 0.135f}) s.box({x, 4.63f, z}, {0.028f, 0.46f, 0.028f}, kMdIron, MAT_METAL);
    s.box({0, 4.88f, 0}, {0.36f, 0.06f, 0.36f}, kMdIron, MAT_METAL);
    s.part(MESH_CONE, {0, 5.02f, 0}, {0.46f, 0.24f, 0.46f}, kMdIron, MAT_METAL);
    s.part(MESH_SPHERE, {0, 5.17f, 0}, {0.09f, 0.11f, 0.09f}, kMdGold, MAT_GOLD);
}

const Vec3 kMdBark(0.55f, 0.50f, 0.40f);

void planeTree(Shape& s) {
    s.rod({0, 0, 0}, {0.05f, 3.6f, 0}, 0.26f, kMdBark, MAT_BARK);
    const Vec3 tips[5] = {{1.9f, 6.0f, 0.4f}, {-1.6f, 6.3f, 0.9f}, {0.3f, 6.8f, -1.8f}, {-0.6f, 7.4f, 0.1f}, {0.9f, 5.7f, 1.6f}};
    for (const Vec3& t : tips) s.rod({0.04f, 3.3f, 0}, t, 0.09f, kMdBark, MAT_BARK);
    for (const Vec3& t : tips) s.crown(t + Vec3(0, 0.4f, 0), {1.7f, 1.35f, 1.7f}, 150, 0.21f, {0.25f, 0.38f, 0.12f});
}

void pine(Shape& s) {
    s.rod({0, 0, 0}, {0.45f, 6.8f, 0.1f}, 0.24f, {0.48f, 0.34f, 0.24f}, MAT_BARK);
    const Vec3 tips[4] = {{2.3f, 8.3f, 0.3f}, {-1.4f, 8.6f, 1.4f}, {0.1f, 8.8f, -1.8f}, {0.5f, 9.1f, 0.4f}};
    for (const Vec3& t : tips) {
        s.rod({0.42f, 6.4f, 0.1f}, t, 0.08f, {0.45f, 0.33f, 0.24f}, MAT_BARK);
        s.crown(t + Vec3(0, 0.25f, 0), {2.1f, 0.75f, 2.1f}, 190, 0.19f, {0.13f, 0.27f, 0.11f});
    }
}

void cypress(Shape& s) {
    s.rod({0, 0, 0}, {0, 1.2f, 0}, 0.17f, kMdBark, MAT_BARK);
    for (int i = 0; i < 9; i++) {
        const float t = i / 8.0f;
        const float r = 0.85f * std::sin(PI * (0.16f + 0.80f * t)) * (1.0f - 0.35f * t);
        s.crown({0, 1.3f + t * 7.4f, 0}, {r, 0.75f, r}, 90, 0.15f, {0.09f, 0.20f, 0.09f});
    }
}

void car(Shape& s) {
    const Vec3 white(1, 1, 1), dark(0.07f, 0.07f, 0.075f), chrome(0.75f, 0.77f, 0.80f), glass(0.14f, 0.18f, 0.25f);
    auto block = [&](const Vec3& c, const Vec3& size, const Vec3& tint, int mat, float bevel, float pitch = 0) {
        appendMesh(s.m, roundedBox(size, bevel), {1, 1, 1}, rotX(pitch) * translation(c), tint, mat, {0, 0, 0});
    };
    block({0, 0.60f, 0}, {1.84f, 0.44f, 4.10f}, white, MAT_GLOSS, 0.17f);
    block({0, 0.80f, 1.36f}, {1.76f, 0.14f, 1.32f}, white, MAT_GLOSS, 0.065f, 0.055f);
    block({0, 0.83f, -1.58f}, {1.76f, 0.17f, 0.90f}, white, MAT_GLOSS, 0.08f, -0.04f);
    block({0, 0.42f, 0}, {1.80f, 0.16f, 3.96f}, dark, MAT_LEATHER, 0.04f);
    block({0, 1.07f, -0.34f}, {1.60f, 0.46f, 1.90f}, glass, MAT_GLOSS, 0.20f);
    block({0, 1.34f, -0.40f}, {1.44f, 0.09f, 1.24f}, white, MAT_GLOSS, 0.035f);
    for (float x : {-0.84f, 0.84f})
        for (float z : {-1.32f, 1.32f}) {
            const float out = x > 0 ? 1.0f : -1.0f;
            s.part(MESH_CYL, {x + out * 0.08f, 0.34f, z}, {0.68f, 0.24f, 0.68f}, dark, MAT_LEATHER, 0, 0, PI * 0.5f);
            s.part(MESH_CYL, {x + out * 0.205f, 0.34f, z}, {0.42f, 0.02f, 0.42f}, chrome, MAT_METAL, 0, 0, PI * 0.5f);
        }
    for (float z : {2.07f, -2.07f}) block({0, 0.47f, z}, {1.86f, 0.17f, 0.14f}, dark, MAT_LEATHER, 0.05f);
    for (float x : {-0.66f, 0.66f}) {
        s.box({x, 0.72f, 2.055f}, {0.36f, 0.11f, 0.04f}, {0.9f, 0.92f, 1.0f}, MAT_GLOSS);
        s.box({x, 0.73f, -2.055f}, {0.36f, 0.10f, 0.04f}, {0.6f, 0.05f, 0.03f}, MAT_GLOSS);
    }
}

}  // namespace

void buildModules(CityBuilder& b) {
    b.w.modules.clear();
    b.w.copies.clear();
    auto add = [&](int id, MeshData mesh, float range, float minRange = 0.0f, bool shadow = true) {
        if ((int)b.w.modules.size() <= id) b.w.modules.resize(id + 1);
        b.w.modules[id] = {std::move(mesh), range, minRange, shadow};
    };
    // Stessa soglia delle celle vicine: cornici e muri forati compaiono insieme.
    const float kNearRange = 85.0f;

    {
        Shape s(b, 11);
        windowFrame(s);
        add(MOD_FRAME, s.m, kNearRange);
        s.part(MESH_ARCH, {0, 1.89f, 0.035f}, {1.30f, 1.00f, 0.12f}, kMdMarble, MAT_MARBLE);
        add(MOD_FRAME_ARCH, s.m, kNearRange);
    }
    {   // finestra del pianterreno con inferriata (vano 1.0 x 1.3)
        Shape s(b, 12);
        for (float x : {-0.56f, 0.56f}) s.box({x, 0.65f, 0.015f}, {0.12f, 1.32f, 0.08f}, kMdStone, MAT_MARBLE);
        for (float y : {-0.06f, 1.37f}) s.box({0, y, 0.03f}, {1.28f, 0.13f, 0.12f}, kMdStone, MAT_MARBLE);
        for (float x = -0.34f; x <= 0.35f; x += 0.17f) s.box({x, 0.65f, 0.04f}, {0.028f, 1.30f, 0.028f}, kMdIron, MAT_METAL);
        for (float y : {0.30f, 0.70f, 1.10f}) s.box({0, y, 0.045f}, {1.02f, 0.03f, 0.03f}, kMdIron, MAT_METAL);
        s.box({0, 0.65f, -0.14f}, {0.05f, 1.30f, 0.04f}, kMdWood, MAT_WOOD);
        add(MOD_FRAME_SMALL, s.m, kNearRange);
    }
    {
        Shape s(b, 13);
        for (float side : {-1.0f, 1.0f}) shutterLeaf(s, side * 0.96f, 0.54f, 0.04f);
        add(MOD_SHUTTER_OPEN, s.m, kNearRange);
    }
    {
        Shape s(b, 14);
        for (float side : {-1.0f, 1.0f}) shutterLeaf(s, side * 0.275f, 0.545f, -0.045f);
        add(MOD_SHUTTER_CLOSED, s.m, kNearRange);
    }
    {
        Shape s(b, 15);
        door(s);
        add(MOD_DOOR, s.m, kNearRange);
    }
    {
        Shape s(b, 16);
        shop(s);
        add(MOD_SHOP, s.m, kNearRange);
    }
    {
        Shape s(b, 17);
        const Vec3 white(1, 1, 1);
        s.box({0, 3.02f, 0.47f}, {2.50f, 0.04f, 0.98f}, white, MAT_CLOTH, 0, 0.36f);
        for (float x = -1.14f; x < 1.2f; x += 0.228f) s.box({x, 2.76f, 0.94f}, {0.19f, 0.17f, 0.02f}, white, MAT_CLOTH);
        for (float x : {-1.2f, 1.2f}) s.rod({x, 2.55f, 0.02f}, {x, 2.86f, 0.92f}, 0.014f, kMdIron, MAT_METAL);
        add(MOD_AWNING, s.m, kNearRange);
    }
    {
        Shape s(b, 18);
        balcony(s);
        add(MOD_BALCONY, s.m, kNearRange);
    }
    {
        Shape s(b, 19);
        luminaria(s);
        add(MOD_LUMINARIA, s.m, kNearRange, 0, false);
    }
    {
        Shape s(b, 20);
        luminariaLights(s);
        add(MOD_LUMINARIA_LIGHTS, s.m, kNearRange, 0, false);
    }
    {
        Shape s(b, 21);
        s.box({0, 0.55f, 0}, {0.50f, 1.10f, 0.50f}, {0.66f, 0.55f, 0.44f}, MAT_PLASTER);
        s.box({0, 1.17f, 0}, {0.64f, 0.07f, 0.64f}, {0.8f, 0.68f, 0.6f}, MAT_ROOF);
        for (float x : {-0.18f, 0.18f}) s.box({x, 1.30f, 0}, {0.07f, 0.18f, 0.42f}, kMdStone, MAT_RUIN);
        s.box({0, 1.44f, 0}, {0.66f, 0.07f, 0.66f}, {0.85f, 0.72f, 0.64f}, MAT_ROOF);
        add(MOD_CHIMNEY, s.m, 220.0f);
    }
    {
        Shape s(b, 22);
        eaveTiles(s);
        add(MOD_EAVE_TILES, s.m, kNearRange);
    }
    {
        Shape s(b, 23);
        s.box({0, 0.25f, 0.23f}, {0.04f, 0.04f, 0.46f}, kMdIron, MAT_METAL);
        s.box({0, 0.10f, 0.12f}, {0.03f, 0.03f, 0.34f}, kMdIron, MAT_METAL, 0, -0.75f);
        s.part(MESH_CONE, {0, 0.21f, 0.44f}, {0.30f, 0.15f, 0.30f}, kMdIron, MAT_METAL);
        for (float x : {-0.085f, 0.085f})
            for (float z : {0.355f, 0.525f}) s.box({x, 0, z}, {0.018f, 0.30f, 0.018f}, kMdIron, MAT_METAL);
        s.box({0, -0.16f, 0.44f}, {0.21f, 0.035f, 0.21f}, kMdIron, MAT_METAL);
        add(MOD_WALL_LANTERN, s.m, kNearRange);
        Shape g(b, 24);
        g.box({0, 0, 0.44f}, {0.14f, 0.26f, 0.14f}, kMdWarm, MAT_PLAIN);
        add(MOD_LANTERN_GLASS, g.m, kNearRange, 0, false);
    }
    {
        Shape s(b, 25);
        streetLamp(s);
        add(MOD_STREET_LAMP, s.m, 260.0f);
        Shape g(b, 26);
        g.box({0, 4.63f, 0}, {0.22f, 0.42f, 0.22f}, kMdWarm, MAT_PLAIN);
        add(MOD_LAMP_GLASS, g.m, 600.0f, 0, false);
    }
    const float kTreeNear = 130.0f;
    {
        Shape s(b, 27);
        planeTree(s);
        add(MOD_PLANE_TREE, s.m, kTreeNear);
    }
    {
        Shape s(b, 28);
        pine(s);
        add(MOD_PINE, s.m, kTreeNear);
    }
    {
        Shape s(b, 29);
        cypress(s);
        add(MOD_CYPRESS, s.m, kTreeNear);
    }
    {   // albero da lontano: poche foglie grandi
        Shape s(b, 30);
        s.rod({0, 0, 0}, {0, 4.0f, 0}, 0.25f, kMdBark, MAT_BARK);
        s.crown({0, 6.2f, 0}, {3.0f, 2.3f, 3.0f}, 90, 0.95f, {0.20f, 0.32f, 0.11f});
        add(MOD_TREE_FAR, s.m, 900.0f, kTreeNear, false);
    }
    {
        Shape s(b, 31);
        s.box({0, 0.46f, 0}, {1.80f, 0.12f, 0.50f}, kMdMarble, MAT_MARBLE);
        for (float x : {-0.7f, 0.7f}) s.box({x, 0.20f, 0}, {0.18f, 0.40f, 0.42f}, kMdStone, MAT_MARBLE);
        add(MOD_BENCH, s.m, 120.0f);
    }
    {
        Shape s(b, 32);
        s.part(MESH_CYL, {0, 0.42f, 0}, {0.26f, 0.84f, 0.26f}, kMdMarble, MAT_MARBLE);
        s.part(MESH_SPHERE, {0, 0.89f, 0}, {0.30f, 0.24f, 0.30f}, kMdMarble, MAT_MARBLE);
        add(MOD_BOLLARD, s.m, 120.0f);
    }
    {
        Shape s(b, 33);
        car(s);
        add(MOD_CAR, s.m, 220.0f);
    }
    {   // merlo delle mura
        Shape s(b, 34);
        s.box({0, 0.45f, 0}, {0.85f, 0.90f, 0.55f}, {1, 1, 1}, MAT_BRICK);
        s.box({0, 0.94f, 0}, {0.92f, 0.09f, 0.62f}, kMdStone, MAT_RUIN);
        add(MOD_MERLON, s.m, 600.0f);
    }
}
