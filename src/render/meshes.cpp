// Generazione procedurale delle mesh: primitive, spigoli smussati, rocce e pezzi di armatura.
#include "renderer.h"
#include <map>
#include "../core/util.h"

uint32_t packColor(const Vec3& tint, float blend) {
    auto b = [](float v) { return (uint32_t)(saturate(v) * 255.0f + 0.5f); };
    return b(tint.x * 0.5f) | (b(tint.y * 0.5f) << 8) | (b(tint.z * 0.5f) << 16) | (b(blend) << 24);
}

static uint32_t pushVert(MeshData& m, const Vec3& p, const Vec3& n) {
    m.v.push_back({p, n, packColor({1, 1, 1}), p, n, 0});
    return (uint32_t)m.v.size() - 1;
}

// Triangolo piatto; la normale viene orientata lontano da 'inside'.
static void addTri(MeshData& m, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& inside = Vec3()) {
    Vec3 n = normalize(cross(b - a, c - a));
    if (length(n) < 0.5f) return;
    if (dot(n, (a + b + c) * (1.0f / 3.0f) - inside) < 0) n = -n;
    uint32_t i = pushVert(m, a, n);
    pushVert(m, b, n);
    pushVert(m, c, n);
    m.i.insert(m.i.end(), {i, i + 1, i + 2});
}
static void addQuad(MeshData& m, const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d) {
    addTri(m, a, b, c);
    addTri(m, a, c, d);
}

// Normali per vertice come media pesata sull'area dei triangoli adiacenti (orientamento dato dal verso dei triangoli).
static void smoothNormals(MeshData& m) {
    for (Vertex& v : m.v) v.n = Vec3();
    for (size_t t = 0; t + 2 < m.i.size(); t += 3) {
        Vertex &a = m.v[m.i[t]], &b = m.v[m.i[t + 1]], &c = m.v[m.i[t + 2]];
        Vec3 n = cross(b.p - a.p, c.p - a.p);
        a.n += n; b.n += n; c.n += n;
    }
    for (Vertex& v : m.v) {
        v.n = normalize(v.n);
        if (length(v.n) < 0.5f) v.n = {0, 1, 0};
        v.tn = v.n;
    }
}

struct Ring {
    float y, rx, rz, cz, power;
};

// Superficie per sezioni: ogni anello è una superellisse (power 2 = ellisse, più alto = più squadrato).
static MeshData loft(const std::vector<Ring>& rings, int sides, bool capBottom, bool capTop, float fold = 0, int folds = 0,
                     float gapHalfAngle = 0, float gapTop = 0, float ridge = 0) {
    MeshData m;
    auto point = [&](const Ring& r, int j, int i) {
        float a = TAU * i / sides;
        float c = std::cos(a), s = std::sin(a), e = 2.0f / r.power;
        float x = (c < 0 ? -1.0f : 1.0f) * std::pow(std::fabs(c), e), z = (s < 0 ? -1.0f : 1.0f) * std::pow(std::fabs(s), e);
        float k = 1.0f;
        if (folds) k += fold * std::sin(a * folds) * (1.0f - (float)j / (rings.size() - 1));
        Vec3 p(x * r.rx * k, r.y, z * r.rz * k + r.cz);
        if (ridge > 0 && s > 0) p.z += ridge * maxf(0.0f, 1.0f - std::fabs(p.x) / 0.14f);
        return p;
    };
    for (size_t j = 0; j < rings.size(); j++)
        for (int i = 0; i < sides; i++) pushVert(m, point(rings[j], (int)j, i), {0, 1, 0});
    for (size_t j = 0; j + 1 < rings.size(); j++)
        for (int i = 0; i < sides; i++) {
            // Apertura frontale (cappucci).
            float mid = TAU * (i + 0.5f) / sides;
            if (gapHalfAngle > 0 && std::fabs(wrapAngle(mid - PI * 0.5f)) < gapHalfAngle && rings[j].y < gapTop) continue;
            uint32_t a = (uint32_t)(j * sides + i), b = (uint32_t)(j * sides + (i + 1) % sides);
            uint32_t c = a + sides, d = b + sides;
            m.i.insert(m.i.end(), {a, c, d, a, d, b});
        }
    smoothNormals(m);
    for (int cap = 0; cap < 2; cap++) {
        if (!(cap ? capTop : capBottom)) continue;
        int j = cap ? (int)rings.size() - 1 : 0;
        Vec3 center(0, rings[j].y, rings[j].cz), n(0, cap ? 1.0f : -1.0f, 0);
        uint32_t c = pushVert(m, center, n);
        for (int i = 0; i < sides; i++) pushVert(m, point(rings[j], j, i), n);
        for (int i = 0; i < sides; i++)
            m.i.insert(m.i.end(), {c, c + 1 + (uint32_t)i, c + 1 + (uint32_t)((i + 1) % sides)});
    }
    return m;
}

// Tronco di cono di altezza 1 centrato, con normali smussate sul fianco.
static MeshData frustum(float rBottom, float rTop, int sides) {
    MeshData m;
    for (int i = 0; i <= sides; i++) {
        float a = TAU * i / sides;
        float c = std::cos(a), s = std::sin(a);
        Vec3 n = normalize(Vec3(c, rBottom - rTop, s));
        pushVert(m, {c * rBottom, -0.5f, s * rBottom}, n);
        pushVert(m, {c * rTop, 0.5f, s * rTop}, n);
    }
    for (int i = 0; i < sides; i++) {
        uint32_t b = i * 2;
        m.i.insert(m.i.end(), {b, b + 1, b + 3, b, b + 3, b + 2});
    }
    for (int cap = 0; cap < 2; cap++) {
        float y = cap ? 0.5f : -0.5f, r = cap ? rTop : rBottom;
        if (r <= 0.001f) continue;
        for (int i = 0; i < sides; i++) {
            float a0 = TAU * i / sides, a1 = TAU * (i + 1) / sides;
            addTri(m, {0, y, 0}, {std::cos(a0) * r, y, std::sin(a0) * r}, {std::cos(a1) * r, y, std::sin(a1) * r});
        }
    }
    return m;
}

static MeshData sphere(int slices, int stacks) {
    MeshData m;
    for (int j = 0; j <= stacks; j++) {
        float v = PI * j / stacks;
        for (int i = 0; i <= slices; i++) {
            float u = TAU * i / slices;
            Vec3 n(std::sin(v) * std::cos(u), std::cos(v), std::sin(v) * std::sin(u));
            pushVert(m, n * 0.5f, n);
        }
    }
    for (int j = 0; j < stacks; j++)
        for (int i = 0; i < slices; i++) {
            uint32_t a = j * (slices + 1) + i, b = a + slices + 1;
            m.i.insert(m.i.end(), {a, a + 1, b + 1, a, b + 1, b});
        }
    return m;
}

static float noise3d(const Vec3& p) {
    int ix = (int)std::floor(p.x), iy = (int)std::floor(p.y), iz = (int)std::floor(p.z);
    float fx = smooth01(p.x - ix), fy = smooth01(p.y - iy), fz = smooth01(p.z - iz);
    auto h = [](int x, int y, int z) { return hash2(x + z * 157, y + z * 311); };
    float a = lerpf(lerpf(h(ix, iy, iz), h(ix + 1, iy, iz), fx), lerpf(h(ix, iy + 1, iz), h(ix + 1, iy + 1, iz), fx), fy);
    float b = lerpf(lerpf(h(ix, iy, iz + 1), h(ix + 1, iy, iz + 1), fx),
                    lerpf(h(ix, iy + 1, iz + 1), h(ix + 1, iy + 1, iz + 1), fx), fy);
    return lerpf(a, b, fz);
}

// Masso: sfera geodetica deformata dal rumore e tagliata da piani casuali.
static MeshData rock(uint32_t seed, int levels) {
    const float t = 1.618034f;
    std::vector<Vec3> p = {{-1, t, 0}, {1, t, 0}, {-1, -t, 0}, {1, -t, 0}, {0, -1, t}, {0, 1, t},
                           {0, -1, -t}, {0, 1, -t}, {t, 0, -1}, {t, 0, 1}, {-t, 0, -1}, {-t, 0, 1}};
    for (Vec3& v : p) v = normalize(v);
    std::vector<uint32_t> idx = {0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8,
                                 3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1};
    for (int l = 0; l < levels; l++) {
        std::map<uint64_t, uint32_t> mids;
        auto mid = [&](uint32_t a, uint32_t b) {
            uint64_t key = a < b ? ((uint64_t)a << 32) | b : ((uint64_t)b << 32) | a;
            auto it = mids.find(key);
            if (it != mids.end()) return it->second;
            p.push_back(normalize(p[a] + p[b]));
            return mids[key] = (uint32_t)p.size() - 1;
        };
        std::vector<uint32_t> next;
        for (size_t i = 0; i + 2 < idx.size(); i += 3) {
            uint32_t a = idx[i], b = idx[i + 1], c = idx[i + 2], ab = mid(a, b), bc = mid(b, c), ca = mid(c, a);
            next.insert(next.end(), {a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca});
        }
        idx.swap(next);
    }
    Rng rng(seed);
    Vec3 offset(rng.range(0, 40), rng.range(0, 40), rng.range(0, 40));
    struct Cut { Vec3 n; float d; };
    std::vector<Cut> cuts;
    for (int i = 0; i < 9; i++)
        cuts.push_back({normalize(Vec3(rng.range(-1, 1), rng.range(-0.7f, 1), rng.range(-1, 1))), rng.range(0.34f, 0.47f)});
    for (Vec3& v : p) {
        float n = noise3d(v * 1.6f + offset) * 0.62f + noise3d(v * 3.7f + offset) * 0.27f + noise3d(v * 8.0f + offset) * 0.11f;
        v = v * (0.5f * (0.62f + 0.78f * n));
        for (const Cut& c : cuts) {
            float over = dot(v, c.n) - c.d;
            if (over > 0) v -= c.n * (over * 0.92f);
        }
    }
    // Normali a metà fra sfaccettate e lisce.
    std::vector<Vec3> smooth(p.size());
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        Vec3 n = cross(p[idx[i + 1]] - p[idx[i]], p[idx[i + 2]] - p[idx[i]]);
        if (dot(n, p[idx[i]] + p[idx[i + 1]] + p[idx[i + 2]]) < 0) n = -n;
        for (int k = 0; k < 3; k++) smooth[idx[i + k]] += n;
    }
    MeshData m;
    for (size_t i = 0; i + 2 < idx.size(); i += 3) {
        Vec3 a = p[idx[i]], b = p[idx[i + 1]], c = p[idx[i + 2]];
        Vec3 face = normalize(cross(b - a, c - a));
        if (dot(face, a + b + c) < 0) face = -face;
        uint32_t first = (uint32_t)m.v.size();
        for (int k = 0; k < 3; k++) pushVert(m, p[idx[i + k]], normalize(lerp3(normalize(smooth[idx[i + k]]), face, 0.55f)));
        m.i.insert(m.i.end(), {first, first + 1, first + 2});
    }
    return m;
}

static MeshData blade() {
    MeshData m;
    const Vec3 section[6] = {{0, 0, 0.5f}, {0.5f, 0, 0.2f}, {0.5f, 0, -0.2f}, {0, 0, -0.5f}, {-0.5f, 0, -0.2f}, {-0.5f, 0, 0.2f}};
    const float ys[5] = {-0.5f, 0.0f, 0.32f, 0.44f, 0.5f}, ws[5] = {1.0f, 0.90f, 0.80f, 0.52f, 0.0f};
    auto at = [&](int j, int i) { return Vec3(section[i].x * (ws[j] > 0 ? 1.0f : 0.0f), ys[j], section[i].z * ws[j]); };
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 6; i++) {
            Vec3 a = at(j, i), b = at(j, (i + 1) % 6), c = at(j + 1, (i + 1) % 6), d = at(j + 1, i);
            Vec3 inside(0, (ys[j] + ys[j + 1]) * 0.5f, 0);
            addTri(m, a, b, c, inside);
            addTri(m, a, c, d, inside);
        }
    for (int i = 0; i < 6; i++) addTri(m, {0, -0.5f, 0}, at(0, i), at(0, (i + 1) % 6), {0, 0, 0});
    return m;
}

// Scudo a goccia, leggermente bombato; la faccia esterna guarda verso -X.
static MeshData shield() {
    const int nz = 8, ny = 10;
    MeshData m;
    auto half = [](float y) { return y >= 0 ? 0.5f - y * y * 0.12f : 0.5f * maxf(0.0f, 1.0f - std::pow(-y / 0.5f, 1.8f)) + 0.012f; };
    auto at = [&](int i, int j, float side) {
        float y = -0.5f + (float)j / ny, z = lerpf(-half(y), half(y), (float)i / nz);
        return Vec3(-0.45f + 2.2f * z * z + side, y, z);
    };
    for (int j = 0; j < ny; j++)
        for (int i = 0; i < nz; i++)
            for (float side : {0.0f, 0.34f}) {
                Vec3 a = at(i, j, side), b = at(i + 1, j, side), c = at(i + 1, j + 1, side), d = at(i, j + 1, side);
                Vec3 inside = (a + c) * 0.5f + Vec3(side == 0.0f ? 1.0f : -1.0f, 0, 0);
                addTri(m, a, b, c, inside);
                addTri(m, a, c, d, inside);
            }
    for (int j = 0; j < ny; j++)
        for (int i : {0, nz}) {
            Vec3 a = at(i, j, 0), b = at(i, j + 1, 0), c = at(i, j + 1, 0.34f), d = at(i, j, 0.34f);
            Vec3 inside = (a + c) * 0.5f + Vec3(0, 0, i == 0 ? 1.0f : -1.0f);
            addTri(m, a, b, c, inside);
            addTri(m, a, c, d, inside);
        }
    for (int i = 0; i < nz; i++) {
        Vec3 a = at(i, ny, 0), b = at(i + 1, ny, 0), c = at(i + 1, ny, 0.34f), d = at(i, ny, 0.34f);
        Vec3 inside = (a + c) * 0.5f + Vec3(0, -1.0f, 0);
        addTri(m, a, b, c, inside);
        addTri(m, a, c, d, inside);
    }
    return m;
}

static MeshData head() {
    MeshData m = loft({{-0.50f, 0.14f, 0.16f, 0.08f, 2}, {-0.40f, 0.30f, 0.34f, 0.05f, 2.2f}, {-0.22f, 0.40f, 0.43f, 0.01f, 2.2f},
                       {-0.02f, 0.45f, 0.47f, 0.0f, 2.1f}, {0.17f, 0.48f, 0.50f, 0.0f, 2}, {0.35f, 0.41f, 0.44f, -0.01f, 2},
                       {0.46f, 0.25f, 0.28f, -0.01f, 2}, {0.50f, 0.03f, 0.03f, -0.01f, 2}},
                      16, true, false);
    // Naso e arcata sopraccigliare.
    Vec3 top(0, 0.07f, 0.47f), tip(0, -0.13f, 0.58f), l(-0.08f, -0.17f, 0.45f), r(0.08f, -0.17f, 0.45f), in(0, -0.08f, 0.3f);
    addTri(m, top, l, tip, in);
    addTri(m, top, tip, r, in);
    addTri(m, tip, l, r, in);
    for (float s : {-1.0f, 1.0f}) {
        Vec3 a(0, 0.10f, 0.50f), b(s * 0.30f, 0.11f, 0.42f), c(s * 0.14f, 0.03f, 0.46f);
        addTri(m, a, b, c, {0, 0, 0});
    }
    return m;
}

// Arco a tutto sesto: largo 1, alto 0,5, profondo 1, con l'imposta in y = 0.
static MeshData arch() {
    MeshData m;
    const int n = 14;
    const float outer = 0.5f, inner = 0.38f;
    auto at = [](float r, float a, float z) { return Vec3(std::cos(a) * r, std::sin(a) * r, z); };
    for (int i = 0; i < n; i++) {
        const float a0 = PI * i / n, a1 = PI * (i + 1) / n, mid = (a0 + a1) * 0.5f;
        const Vec3 core = at((outer + inner) * 0.5f, mid, 0);
        for (float z : {-0.5f, 0.5f}) {   // facce
            addTri(m, at(inner, a0, z), at(outer, a0, z), at(outer, a1, z), core);
            addTri(m, at(inner, a0, z), at(outer, a1, z), at(inner, a1, z), core);
        }
        for (float r : {outer, inner}) {  // estradosso e intradosso
            const Vec3 keep = r == outer ? Vec3() : at(outer, mid, 0);
            addTri(m, at(r, a0, -0.5f), at(r, a1, -0.5f), at(r, a1, 0.5f), keep);
            addTri(m, at(r, a0, -0.5f), at(r, a1, 0.5f), at(r, a0, 0.5f), keep);
        }
    }
    return m;
}

MeshData makeMesh(MeshId id) {
    switch (id) {
    case MESH_BOX: {
        MeshData m;
        float h = 0.5f;
        Vec3 p[8] = {{-h, -h, -h}, {h, -h, -h}, {h, h, -h}, {-h, h, -h}, {-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}};
        addQuad(m, p[0], p[1], p[2], p[3]);
        addQuad(m, p[5], p[4], p[7], p[6]);
        addQuad(m, p[4], p[0], p[3], p[7]);
        addQuad(m, p[1], p[5], p[6], p[2]);
        addQuad(m, p[3], p[2], p[6], p[7]);
        addQuad(m, p[4], p[5], p[1], p[0]);
        return m;
    }
    case MESH_CYL: return frustum(0.5f, 0.5f, 20);
    case MESH_LIMB:
        return loft({{-0.50f, 0.24f, 0.24f, 0, 2}, {-0.44f, 0.34f, 0.34f, 0, 2}, {-0.20f, 0.38f, 0.38f, 0, 2},
                     {0.14f, 0.50f, 0.50f, 0, 2}, {0.38f, 0.48f, 0.48f, 0, 2}, {0.47f, 0.40f, 0.40f, 0, 2}, {0.50f, 0.26f, 0.26f, 0, 2}},
                    12, true, true);
    case MESH_CONE: return frustum(0.5f, 0.0f, 16);
    case MESH_SPHERE: return sphere(24, 16);
    case MESH_ROCK: return rock(11, 3);
    case MESH_ROCK2: return rock(23, 3);
    case MESH_ROCK3: return rock(57, 2);
    case MESH_RING:
    case MESH_DISC: {
        MeshData m;
        float inner = id == MESH_RING ? 0.43f : 0.0f;
        const int n = 48;
        for (int i = 0; i <= n; i++) {
            float a = TAU * i / n;
            pushVert(m, {std::cos(a) * inner, 0, std::sin(a) * inner}, {0, 1, 0});
            pushVert(m, {std::cos(a) * 0.5f, 0, std::sin(a) * 0.5f}, {0, 1, 0});
        }
        for (int i = 0; i < n; i++) {
            uint32_t b = i * 2;
            m.i.insert(m.i.end(), {b, b + 1, b + 3, b, b + 3, b + 2});
        }
        return m;
    }
    case MESH_CHEST:
        return loft({{-0.50f, 0.34f, 0.36f, 0.00f, 2.4f}, {-0.30f, 0.36f, 0.40f, 0.01f, 2.4f}, {-0.08f, 0.42f, 0.47f, 0.03f, 2.6f},
                     {0.14f, 0.49f, 0.50f, 0.03f, 2.6f}, {0.32f, 0.50f, 0.45f, 0.01f, 2.6f}, {0.43f, 0.40f, 0.33f, -0.02f, 2.4f},
                     {0.50f, 0.17f, 0.18f, -0.02f, 2}},
                    20, true, true, 0, 0, 0, 0, 0.05f);
    case MESH_PELVIS:
        return loft({{-0.50f, 0.36f, 0.36f, 0, 2.4f}, {-0.20f, 0.47f, 0.47f, 0, 2.6f}, {0.28f, 0.50f, 0.50f, 0, 2.8f},
                     {0.50f, 0.44f, 0.44f, 0, 2.6f}},
                    16, true, true);
    case MESH_HELM:
        return loft({{-0.50f, 0.50f, 0.50f, 0, 2.2f}, {-0.42f, 0.44f, 0.45f, 0, 2.2f}, {-0.30f, 0.44f, 0.45f, 0, 2.2f},
                     {-0.04f, 0.47f, 0.49f, 0.01f, 2.3f}, {0.14f, 0.48f, 0.50f, 0.00f, 2.2f}, {0.31f, 0.41f, 0.43f, -0.01f, 2},
                     {0.43f, 0.27f, 0.29f, -0.02f, 2}, {0.50f, 0.03f, 0.03f, -0.02f, 2}},
                    20, false, false, 0, 0, 0, 0, 0.035f);
    case MESH_PAULDRON:
        return loft({{-0.50f, 0.40f, 0.40f, 0, 2}, {-0.30f, 0.50f, 0.50f, 0, 2}, {-0.27f, 0.42f, 0.42f, 0, 2},
                     {-0.05f, 0.50f, 0.50f, 0, 2}, {-0.02f, 0.43f, 0.43f, 0, 2}, {0.20f, 0.44f, 0.44f, 0, 2},
                     {0.39f, 0.31f, 0.31f, 0, 2}, {0.50f, 0.03f, 0.03f, 0, 2}},
                    18, false, false);
    case MESH_GAUNTLET:
        return loft({{-0.50f, 0.30f, 0.28f, 0.10f, 3}, {-0.24f, 0.46f, 0.44f, 0.03f, 3}, {0.12f, 0.40f, 0.38f, 0.0f, 2.6f},
                     {0.22f, 0.35f, 0.33f, 0.0f, 2.4f}, {0.50f, 0.52f, 0.50f, 0.0f, 2.4f}},
                    12, true, true);
    case MESH_BOOT:
        return loft({{-0.50f, 0.44f, 0.50f, 0.0f, 3.2f}, {-0.22f, 0.48f, 0.48f, -0.02f, 3}, {0.02f, 0.44f, 0.33f, -0.15f, 2.6f},
                     {0.22f, 0.36f, 0.26f, -0.22f, 2.4f}, {0.50f, 0.42f, 0.28f, -0.22f, 2.4f}},
                    14, true, true);
    case MESH_SKIRT:
        return loft({{-0.50f, 0.50f, 0.50f, 0, 2.2f}, {-0.30f, 0.45f, 0.45f, 0, 2.2f}, {-0.04f, 0.37f, 0.37f, 0, 2.2f},
                     {0.22f, 0.30f, 0.31f, 0, 2.4f}, {0.42f, 0.27f, 0.28f, 0, 2.6f}, {0.50f, 0.25f, 0.26f, 0, 2.6f}},
                    56, false, false, 0.075f, 14);
    case MESH_HOOD:
        return loft({{-0.50f, 0.50f, 0.48f, -0.03f, 2.2f}, {-0.28f, 0.44f, 0.45f, -0.02f, 2.2f}, {-0.02f, 0.46f, 0.49f, 0.0f, 2.2f},
                     {0.20f, 0.47f, 0.50f, 0.0f, 2.1f}, {0.36f, 0.37f, 0.43f, -0.05f, 2}, {0.46f, 0.21f, 0.28f, -0.11f, 2},
                     {0.53f, 0.02f, 0.02f, -0.22f, 2}},
                    24, false, false, 0, 0, 0.85f, 0.2f);
    case MESH_HEAD: return head();
    case MESH_ARCH: return arch();
    case MESH_BLADE: return blade();
    case MESH_SHIELD: return shield();
    case MESH_BARREL:
        return loft({{-0.50f, 0.40f, 0.40f, 0, 2}, {-0.30f, 0.47f, 0.47f, 0, 2}, {0.0f, 0.50f, 0.50f, 0, 2},
                     {0.30f, 0.47f, 0.47f, 0, 2}, {0.50f, 0.40f, 0.40f, 0, 2}},
                    18, true, true);
    default: return MeshData();
    }
}

MeshData roundedBox(const Vec3& size, float bevel) {
    MeshData m;
    float h[3] = {size.x * 0.5f, size.y * 0.5f, size.z * 0.5f};
    float b = minf(bevel, minf(h[0], minf(h[1], h[2])) * 0.6f);
    auto vec = [](int a0, float v0, int a1, float v1, int a2, float v2) {
        float c[3] = {};
        c[a0] = v0; c[a1] = v1; c[a2] = v2;
        return Vec3(c[0], c[1], c[2]);
    };
    auto axis = [&](int a, float s) { return vec(a, s, (a + 1) % 3, 0, (a + 2) % 3, 0); };
    auto quad = [&](const Vec3 p[4], const Vec3 n[4]) {
        uint32_t i = (uint32_t)m.v.size();
        for (int k = 0; k < 4; k++) pushVert(m, p[k], n[k]);
        m.i.insert(m.i.end(), {i, i + 1, i + 2, i, i + 2, i + 3});
    };
    for (int a = 0; a < 3; a++) {
        int u = (a + 1) % 3, w = (a + 2) % 3;
        for (float s : {-1.0f, 1.0f}) {   // facce piane
            Vec3 n = axis(a, s);
            Vec3 p[4] = {vec(a, s * h[a], u, -(h[u] - b), w, -(h[w] - b)), vec(a, s * h[a], u, h[u] - b, w, -(h[w] - b)),
                         vec(a, s * h[a], u, h[u] - b, w, h[w] - b), vec(a, s * h[a], u, -(h[u] - b), w, h[w] - b)};
            Vec3 ns[4] = {n, n, n, n};
            quad(p, ns);
        }
        for (float su : {-1.0f, 1.0f})   // smussi paralleli all'asse a: normali interpolate fra le due facce
            for (float sw : {-1.0f, 1.0f}) {
                Vec3 p[4] = {vec(a, -(h[a] - b), u, su * h[u], w, sw * (h[w] - b)), vec(a, h[a] - b, u, su * h[u], w, sw * (h[w] - b)),
                             vec(a, h[a] - b, u, su * (h[u] - b), w, sw * h[w]), vec(a, -(h[a] - b), u, su * (h[u] - b), w, sw * h[w])};
                Vec3 n[4] = {axis(u, su), axis(u, su), axis(w, sw), axis(w, sw)};
                quad(p, n);
            }
    }
    for (float sx : {-1.0f, 1.0f})   // angoli
        for (float sy : {-1.0f, 1.0f})
            for (float sz : {-1.0f, 1.0f}) {
                uint32_t i = pushVert(m, {sx * h[0], sy * (h[1] - b), sz * (h[2] - b)}, {sx, 0, 0});
                pushVert(m, {sx * (h[0] - b), sy * h[1], sz * (h[2] - b)}, {0, sy, 0});
                pushVert(m, {sx * (h[0] - b), sy * (h[1] - b), sz * h[2]}, {0, 0, sz});
                m.i.insert(m.i.end(), {i, i + 1, i + 2});
            }
    return m;
}

void appendMesh(MeshData& dst, const MeshData& src, const Vec3& scale, const Mat4& rt, const Vec3& tint, int material,
                const Vec3& texOffset, bool worldTex) {
    uint32_t base = (uint32_t)dst.v.size();
    uint32_t col = packColor(tint);
    uint32_t mat = (uint32_t)material | ((uint32_t)material << 8);
    Vec3 r0(rt.m[0][0], rt.m[0][1], rt.m[0][2]), r1(rt.m[1][0], rt.m[1][1], rt.m[1][2]), r2(rt.m[2][0], rt.m[2][1], rt.m[2][2]);
    Vec3 inv(1.0f / (std::fabs(scale.x) > 1e-5f ? scale.x : 1e-5f), 1.0f / (std::fabs(scale.y) > 1e-5f ? scale.y : 1e-5f),
             1.0f / (std::fabs(scale.z) > 1e-5f ? scale.z : 1e-5f));
    for (const Vertex& v : src.v) {
        Vec3 local = v.p * scale;
        Vec3 ln = normalize(v.n * inv);
        Vec3 p = transformPoint(local, rt);
        Vec3 n = normalize(r0 * ln.x + r1 * ln.y + r2 * ln.z);
        dst.v.push_back({p, n, col, worldTex ? p : local + texOffset, worldTex ? n : ln, mat});
    }
    for (uint32_t i : src.i) dst.i.push_back(base + i);
}
