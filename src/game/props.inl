// Cio che distingue nemici e personaggi anche da lontano: elmi, pennacchi, stendardi, campane, ali, lumini.
// Tutto costruito sulle misure del corpo, nella posa di riposo (+X destra, +Y su, +Z avanti).
// Incluso in fondo a characters.cpp, di cui usa gli attrezzi per le superfici.

namespace {

// Quadrilatero con la faccia rivolta verso 'out'.
void quad(Surf& s, const Vec3& a, Vec3 b, const Vec3& c, Vec3 d, const Vec3& out, const Weights& w) {
    if (dot(cross(b - a, c - a), out) < 0) std::swap(b, d);
    const uint32_t base = (uint32_t)s.p.size();
    for (const Vec3& p : {a, b, c, d}) {
        s.p.push_back(p);
        s.w.push_back(w);
    }
    s.tri.insert(s.tri.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
}

// Lama spessa fra due spezzate di uguale lunghezza (creste, penne, tavole, stoffe).
Surf blade(const std::vector<Vec3>& a, const std::vector<Vec3>& c, const Vec3& across, float thick, const Weights& w) {
    Surf s;
    const Vec3 h = normalize(across) * (thick * 0.5f);
    const size_t n = a.size();
    for (size_t i = 0; i + 1 < n; i++) {
        quad(s, a[i] + h, a[i + 1] + h, c[i + 1] + h, c[i] + h, h, w);
        quad(s, a[i] - h, a[i + 1] - h, c[i + 1] - h, c[i] - h, h * -1.0f, w);
        const Vec3 side = a[i] - c[i] + a[i + 1] - c[i + 1];
        quad(s, a[i] + h, a[i + 1] + h, a[i + 1] - h, a[i] - h, side, w);
        quad(s, c[i] + h, c[i + 1] + h, c[i + 1] - h, c[i] - h, side * -1.0f, w);
    }
    quad(s, a[0] + h, c[0] + h, c[0] - h, a[0] - h, a[0] - a[1] + c[0] - c[1], w);
    quad(s, a[n - 1] + h, c[n - 1] + h, c[n - 1] - h, a[n - 1] - h, a[n - 1] - a[n - 2] + c[n - 1] - c[n - 2], w);
    computeNormals(s);
    return s;
}

// Tubo lungo una spezzata, con un raggio per punto; flat schiaccia la sezione.
Surf tube(const std::vector<Vec3>& path, const std::vector<float>& radius, int sides, const Weights& w, float flat = 1.0f) {
    const int n = (int)path.size();
    std::vector<Vec3> u(n), v(n);
    for (int i = 0; i < n; i++) {
        const Vec3 d = normalize(path[std::min(i + 1, n - 1)] - path[std::max(i - 1, 0)]);
        Vec3 a = i ? u[i - 1] : (std::fabs(d.y) < 0.9f ? Vec3(0, 1, 0) : Vec3(1, 0, 0));
        a = a - d * dot(a, d);
        u[i] = length(a) > 1e-4f ? normalize(a) : Vec3(0, 0, 1);
        v[i] = cross(d, u[i]);
    }
    return grid(sides, n - 1, w, [&](float around, float along) {
        const int i = (int)(along * (n - 1) + 0.5f);
        const float t = around * TAU;
        return path[i] + (u[i] * std::cos(t) + v[i] * (std::sin(t) * flat)) * radius[i];
    });
}

std::vector<Vec3> bezier(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, int n) {
    std::vector<Vec3> out;
    for (int i = 0; i < n; i++) {
        const float t = (float)i / (n - 1), s = 1 - t;
        out.push_back(a * (s * s * s) + b * (3 * s * s * t) + c * (3 * s * t * t) + d * (t * t * t));
    }
    return out;
}

// Raggi che vanno da r0 a mid (a meta) a r1.
std::vector<float> taper(size_t n, float r0, float mid, float r1) {
    std::vector<float> out;
    for (size_t i = 0; i < n; i++) {
        const float t = (float)i / (n - 1);
        out.push_back(t < 0.5f ? lerpf(r0, mid, std::sin(t * PI)) : lerpf(r1, mid, std::sin(t * PI)));
    }
    return out;
}

Surf rod(const Vec3& a, const Vec3& b, float r0, float r1, const Weights& w, int sides = 8) {
    return tube({a, lerp3(a, b, 0.5f), b}, {r0, (r0 + r1) * 0.5f, r1}, sides, w);
}

// Solido di rotazione attorno alla verticale: profilo (raggio, quota), dal basso all'alto per la faccia esterna.
template <class F>
Surf lathe(const Vec3& c, const std::vector<std::pair<float, float>>& profile, int sides, const Weights& w, F&& shape) {
    const int n = (int)profile.size() - 1;
    return grid(sides, n, w, [&](float u, float v) {
        const int i = (int)(v * n + 0.5f);
        const float a = u * TAU;
        return shape(c + Vec3(std::sin(a) * profile[i].first, profile[i].second, std::cos(a) * profile[i].first), a, i);
    });
}
Surf lathe(const Vec3& c, const std::vector<std::pair<float, float>>& profile, int sides, const Weights& w) {
    return lathe(c, profile, sides, w, [](const Vec3& p, float, int) { return p; });
}

Surf ball(const Vec3& c, float r, const Weights& w) {
    return lathe(c, {{0.001f, -r}, {r * 0.7f, -r * 0.7f}, {r, 0}, {r * 0.7f, r * 0.7f}, {0.001f, r}}, 10, w);
}

Surf torus(const Vec3& c, const Vec3& ax, const Vec3& ay, float rx, float ry, float r, const Weights& w, int segments = 28) {
    std::vector<Vec3> path;
    for (int i = 0; i <= segments; i++) {
        const float t = TAU * i / segments;
        path.push_back(c + ax * (std::cos(t) * rx) + ay * (std::sin(t) * ry));
    }
    return tube(path, std::vector<float>(path.size(), r), 7, w);
}

// Catena: maglie alternate lungo la spezzata.
void chain(SkinnedMesh& out, const std::vector<Vec3>& path, const Weights& w, const Vec3& iron) {
    const float step = 0.040f;
    int link = 0;
    float carry = 0;
    for (size_t i = 0; i + 1 < path.size(); i++) {
        const Vec3 d = path[i + 1] - path[i];
        const float len = length(d);
        const Vec3 dir = d * (1.0f / maxf(len, 1e-5f));
        const Vec3 p = normalize(cross(dir, std::fabs(dir.z) < 0.9f ? Vec3(0, 0, 1) : Vec3(1, 0, 0))), q = cross(dir, p);
        for (; carry < len; carry += step, link++)
            emit(out, torus(path[i] + dir * carry, dir, link % 2 ? p : q, 0.028f, 0.018f, 0.0065f, w, 10), MAT_METAL, iron);
        carry -= len;
    }
}

struct Measures {
    const Surf& skin;
    Vec3 hc, hh;          // centro e mezze misure della testa
    float eye, shoulder;  // altezza degli occhi e delle spalle
    float back(float y) const {
        float x, b, f;
        girth(skin, y, x, b, f);
        return b;
    }
    float front(float y) const {
        float x, b, f;
        girth(skin, y, x, b, f);
        return f;
    }
};

// Il morione dei cavalieri di fine Cinquecento, con cresta e pennacchio.
void morion(SkinnedMesh& out, const Measures& m, const Vec3& steel, const Vec3& plume) {
    const Weights head = only(B_HEAD);
    const Vec3 gold(0.90f, 0.68f, 0.28f);
    const float rx = m.hh.x + 0.022f, rz = m.hh.z + 0.022f, base = m.eye + 0.058f, top = m.hc.y + m.hh.y + 0.052f;
    std::vector<std::pair<float, float>> profile;
    for (int i = 0; i <= 10; i++) {
        const float t = i / 10.0f;
        profile.push_back({maxf(0.002f, std::pow(std::cos(t * PI * 0.5f), 0.65f)), lerpf(base, top, std::sin(t * PI * 0.5f))});
    }
    Surf dome_ = lathe(Vec3(0, 0, m.hc.z), profile, 36, head,
                       [&](const Vec3& p, float, int) { return Vec3(p.x * rx, p.y, m.hc.z + (p.z - m.hc.z) * rz); });
    emit(out, dome_, MAT_STEEL, steel);
    // La tesa: rialzata a punta davanti e dietro, calata sui lati.
    auto brim = [&](float u, float v, float lift) {
        const float a = u * TAU, ca = std::cos(a), sa = std::sin(a);
        const float x = sa * lerpf(rx * 0.97f, rx + 0.040f, v), z = ca * lerpf(rz * 0.97f, rz + 0.082f * std::fabs(ca) + 0.014f, v);
        const float y = base + lerpf(0.0f, 0.080f * ca * ca * std::fabs(ca) - 0.036f * sa * sa, v * std::sqrt(v));
        return Vec3(x, y + lift, m.hc.z + z);
    };
    for (int side = 0; side < 2; side++) {
        Surf s = grid(48, 5, head, [&](float u, float v) { return brim(u, v, side ? -0.009f : 0.0f); });
        faceAway(s, {0, base + (side ? 1.0f : -1.0f), m.hc.z});
        emit(out, s, MAT_STEEL, side ? steel * 0.7f : steel);
    }
    std::vector<Vec3> edge;
    for (int i = 0; i <= 48; i++) edge.push_back(brim(i / 48.0f, 1.0f, -0.0045f));
    emit(out, tube(edge, std::vector<float>(edge.size(), 0.0085f), 7, head), MAT_STEEL, gold);
    std::vector<Vec3> low, high;
    for (int i = 0; i <= 14; i++) {
        const float a = lerpf(-1.30f, 1.30f, i / 14.0f), c = std::cos(a), s = std::sin(a), h = 0.115f * std::cos(a * 0.85f);
        const Vec3 p(0, base + c * (top - base) * 0.96f, m.hc.z + s * rz * 0.96f);
        low.push_back(p);
        high.push_back(p + Vec3(0, c * h, s * h));
    }
    emit(out, blade(low, high, {1, 0, 0}, 0.016f, head), MAT_STEEL, gold);
    // Il pennacchio: parte da dietro, sale e ricade, a strisce.
    const Vec3 root(0, base + 0.05f, m.hc.z - rz * 0.92f);
    const auto path = bezier(root, root + Vec3(0, 0.22f, -0.05f), root + Vec3(0, 0.27f, -0.27f), root + Vec3(0, -0.05f, -0.40f), 19);
    const auto radius = taper(path.size(), 0.016f, 0.074f, 0.004f);
    for (int part = 0; part < 6; part++) {
        const std::vector<Vec3> p(path.begin() + part * 3, path.begin() + part * 3 + 4);
        const std::vector<float> r(radius.begin() + part * 3, radius.begin() + part * 3 + 4);
        emit(out, tube(p, r, 9, head, 0.8f), MAT_CLOTH, part % 2 ? Vec3(1.5f, 1.45f, 1.35f) : plume);
    }
}

// Cimiero di crini, alto, dalla fronte alla nuca, con la coda che scende.
void crest(SkinnedMesh& out, const Measures& m, const Vec3& colour) {
    const Weights head = only(B_HEAD);
    const float rz = m.hh.z + 0.018f, mid = m.hc.y + m.hh.y * 0.15f, rise = m.hc.y + m.hh.y + 0.018f - mid;
    std::vector<Vec3> low;
    for (int i = 0; i <= 28; i++) {
        const float t = i / 28.0f, a = lerpf(-1.65f, 1.15f, t), c = std::cos(a), s = std::sin(a);
        const float h = 0.19f * std::pow(maxf(0.0f, std::sin(PI * (0.06f + 0.90f * t))), 0.45f);
        const Vec3 p(0, mid + c * rise, m.hc.z + s * rz);
        low.push_back(p);
        for (int row = -1; row <= 1; row++) {
            const Vec3 x(row * 0.015f, 0, 0), from = p + x;
            const Vec3 tip = p + x * 2.3f + Vec3(0, c * h + 0.02f - 0.006f * ((i + row + 3) % 3), s * h - 0.050f);
            const auto path = bezier(from, from + Vec3(0, c * h * 0.6f, s * h * 0.6f), tip + Vec3(0, 0.022f, 0.022f), tip + Vec3(0, -0.020f, -0.030f), 7);
            emit(out, tube(path, taper(path.size(), 0.012f, 0.015f, 0.002f), 5, head), MAT_CLOTH, colour * (i % 2 ? 0.78f : 1.05f));
        }
    }
    emit(out, tube(low, std::vector<float>(low.size(), 0.022f), 8, head), MAT_STEEL, {0.90f, 0.68f, 0.28f});
    const Vec3 root = low.front();
    for (int k = -2; k <= 2; k++) {
        const Vec3 x(k * 0.014f, 0, 0);
        const auto path = bezier(root + x, root + x * 2 + Vec3(0, -0.02f, -0.15f), root + x * 3 + Vec3(0, -0.22f, -0.11f),
                                 root + x * 3.5f + Vec3(0, -0.46f - 0.03f * (k & 1), -0.16f), 12);
        emit(out, tube(path, taper(path.size(), 0.014f, 0.022f, 0.002f), 6, head), MAT_CLOTH, colour * (k & 1 ? 0.72f : 0.95f));
    }
}
// Stendardo sulla schiena, come quelli delle squadre del Gioco del Ponte.
void banner(SkinnedMesh& out, const Measures& m, const Vec3& colour) {
    const Weights torso = only(B_TORSO);
    const Vec3 gold(1.0f, 0.74f, 0.28f), wood(0.55f, 0.36f, 0.20f);
    const float z = m.back(1.30f) - 0.085f;
    const Vec3 foot(0, 1.00f, z), head(0, 2.66f, z - 0.14f);
    emit(out, rod(foot, head, 0.020f, 0.017f, torso), MAT_WOOD, wood);
    emit(out, ball(head + Vec3(0, 0.035f, 0), 0.038f, torso), MAT_STEEL, gold);
    const float bar = 2.58f, zf = z - 0.135f;
    emit(out, rod({-0.33f, bar, zf}, {0.33f, bar, zf}, 0.015f, 0.015f, torso), MAT_WOOD, wood);
    for (float s : {-0.33f, 0.33f}) emit(out, ball({s, bar, zf}, 0.026f, torso), MAT_STEEL, gold);
    auto cloth = [&](float u, float v, float lift) {
        const float x = lerpf(-0.30f, 0.30f, u), bottom = 1.86f + 0.19f * (1.0f - std::fabs(u * 2 - 1));
        const float wave = 0.040f * std::sin(u * 8.0f + v * 4.0f) * v;
        return Vec3(x, lerpf(bar - 0.02f, bottom, v), zf - 0.015f - 0.06f * v + wave + lift);
    };
    auto sheet = [&](float u0, float u1, float v0, float v1, float lift, const Vec3& tint, int nu, int nv) {
        for (int side = 0; side < 2; side++) {
            const float off = side ? -lift : lift;
            Surf s = grid(nu, nv, torso, [&](float u, float v) { return cloth(lerpf(u0, u1, u), lerpf(v0, v1, v), off); });
            faceAway(s, {0, 2.2f, zf - 0.05f + (side ? 1.0f : -1.0f)});
            emit(out, s, MAT_CLOTH, tint);
        }
    };
    sheet(0, 1, 0, 1, 0.004f, colour, 16, 14);
    sheet(0.42f, 0.58f, 0.12f, 0.68f, 0.010f, gold, 3, 10);
    sheet(0.18f, 0.82f, 0.28f, 0.43f, 0.011f, gold, 10, 3);
}

// Il targone del Gioco del Ponte: un grande scudo di legno, portato a tracolla dietro la schiena.
void targe(SkinnedMesh& out, const Measures& m, const Vec3& colour, const Vec3& stripe) {
    const Weights torso = only(B_TORSO);
    const float z = m.back(1.25f) - 0.135f;
    const Vec3 a(-0.46f, 0.55f, z - 0.03f), b(0.46f, 2.02f, z + 0.01f);
    const Vec3 side = normalize(cross(Vec3(0, 0, 1), b - a));
    std::vector<Vec3> left, right;
    for (int i = 0; i <= 14; i++) {
        const float t = i / 14.0f;
        const float half = 0.245f * std::sqrt(maxf(0.0f, std::sin(PI * (0.07f + 0.85f * t))));
        left.push_back(lerp3(a, b, t) - side * half);
        right.push_back(lerp3(a, b, t) + side * half);
    }
    emit(out, blade(left, right, {0, 0, 1}, 0.050f, torso), MAT_WOOD, colour);
    const std::vector<Vec3> l(left.begin() + 6, left.begin() + 10), r(right.begin() + 6, right.begin() + 10);
    emit(out, blade(l, r, {0, 0, 1}, 0.062f, torso), MAT_WOOD, stripe);
    const Vec3 iron(0.50f, 0.50f, 0.54f);
    for (auto* edge : {&left, &right}) emit(out, tube(*edge, std::vector<float>(edge->size(), 0.024f), 8, torso), MAT_METAL, iron);
    emit(out, ball(lerp3(a, b, 0.5f) + Vec3(0, 0, -0.035f), 0.085f, torso), MAT_STEEL, {0.95f, 0.70f, 0.28f});
}

// L'orologio spezzato del Pendente: fermo alle 21:17.
void clock(SkinnedMesh& out, const Measures& m, const Vec3& gold, const Vec3& hands) {
    const Weights torso = only(B_TORSO);
    const Vec3 c(0, 1.72f, m.back(1.40f) - 0.21f);
    const float R = 0.53f;
    auto dir = [](float degrees) {   // in senso orario per chi guarda da davanti
        const float a = degrees * DEG;
        return Vec3(-std::sin(a), std::cos(a), 0);
    };
    auto missing = [](float degrees) { return degrees > 28 && degrees < 82; };
    auto ring = [&](float radius, float thick, float from, float to) {
        std::vector<Vec3> path;
        for (int i = 0; i <= 56; i++) path.push_back(c + dir(lerpf(from, to, i / 56.0f)) * radius);
        emit(out, tube(path, std::vector<float>(path.size(), thick), 8, torso, 0.7f), MAT_METAL, gold);
    };
    ring(R, 0.038f, 82, 388);
    ring(R * 0.74f, 0.012f, 95, 372);
    for (int k = 0; k < 12; k++)
        if (!missing(k * 30.0f)) emit(out, rod(c + dir(k * 30.0f) * (R * 0.77f), c + dir(k * 30.0f) * (R * 0.96f), 0.014f, 0.019f, torso), MAT_METAL, gold);
    for (int k = 0; k < 18; k++)
        if (!missing(k * 20.0f)) emit(out, rod(c + dir(k * 20.0f) * R, c + dir(k * 20.0f) * (R + 0.095f), 0.040f, 0.015f, torso, 6), MAT_METAL, gold * 0.85f);
    const Vec3 face(0, 0, 0.040f);
    emit(out, rod(c + face, c + face + dir(278.5f) * 0.33f, 0.030f, 0.003f, torso), MAT_METAL, hands);
    emit(out, rod(c + face, c + face + dir(102.0f) * 0.50f, 0.021f, 0.002f, torso), MAT_METAL, hands);
    emit(out, ball(c + face, 0.050f, torso), MAT_METAL, gold);
    // I cocci dell'arco mancante.
    for (int k = 0; k < 3; k++) {
        const Vec3 at = c + dir(42.0f + k * 14.0f) * (R + 0.05f + 0.05f * (k % 2)) + Vec3(0, 0, -0.02f * k);
        emit(out, rod(at, at + dir(120.0f + k * 37.0f) * 0.085f, 0.026f, 0.008f, torso, 5), MAT_METAL, gold * 0.7f);
    }
    // Il pendolo appeso al fianco.
    const Weights hip = only(B_ROOT);
    const Vec3 top(0.24f, 1.03f, 0.06f), bob(0.30f, 0.62f, 0.12f);
    emit(out, rod(top, bob, 0.008f, 0.008f, hip), MAT_METAL, gold);
    emit(out, lathe(bob, {{0.001f, -0.085f}, {0.060f, -0.060f}, {0.085f, 0.0f}, {0.060f, 0.060f}, {0.001f, 0.085f}}, 20, hip,
                    [&](const Vec3& p, float, int) { return Vec3(p.x, p.y, bob.z + (p.z - bob.z) * 0.30f); }),
         MAT_STEEL, gold);
}

// Collare e catene: al collo e ai polsi.
void shackles(SkinnedMesh& out, const Measures& m, const Rig& rig, const Vec3& iron) {
    const Weights torso = only(B_TORSO);
    const float y = m.shoulder + 0.050f;
    emit(out, torus({0, y, -0.005f}, {1, 0, 0}, {0, 0, 1}, 0.135f, 0.140f, 0.024f, torso), MAT_METAL, iron);
    for (float s : {-1.0f, 1.0f})
        chain(out, bezier({s * 0.075f, y - 0.01f, 0.115f}, {s * 0.11f, y - 0.20f, 0.20f}, {s * 0.06f, 1.20f, 0.21f}, {s * 0.02f, 1.10f, 0.19f}, 9),
              torso, iron);
    for (int side = 0; side < 2; side++) {
        const int hand = side ? B_HANDL : B_HANDR;
        const Vec3 wrist = rig.rest[hand];
        const float s = side ? -1.0f : 1.0f;
        emit(out, torus(wrist + Vec3(0, 0.035f, 0), {1, 0, 0}, {0, 0, 1}, 0.048f, 0.048f, 0.017f, only(hand), 18), MAT_METAL, iron);
        chain(out, {wrist + Vec3(s * 0.05f, 0.03f, 0), wrist + Vec3(s * 0.085f, -0.16f, 0.01f), wrist + Vec3(s * 0.07f, -0.40f, 0.02f)},
              only(hand), iron);
    }
}

// Corona di ferro: le sbarre della torre della fame.
float headRadius(const Measures& m, float angle, float y);
void ironCrown(SkinnedMesh& out, const Measures& m, const Vec3& iron) {
    const Weights head = only(B_HEAD);
    const float y = m.eye + 0.066f;
    auto radius = [&](float a) { return headRadius(m, a, y) + 0.012f; };
    std::vector<Vec3> ring;
    for (int i = 0; i <= 48; i++) {
        const float a = TAU * i / 48;
        ring.push_back({std::sin(a) * radius(a), y, m.hc.z + std::cos(a) * radius(a)});
    }
    emit(out, tube(ring, std::vector<float>(ring.size(), 0.013f), 8, head), MAT_METAL, iron);
    for (int i = 0; i < 9; i++) {
        const float a = TAU * i / 9, h = i % 2 ? 0.105f : 0.175f;
        const Vec3 from(std::sin(a) * radius(a), y, m.hc.z + std::cos(a) * radius(a)), lean(std::sin(a) * 0.045f, h, std::cos(a) * 0.045f);
        emit(out, rod(from, from + lean, 0.015f, 0.002f, head, 6), MAT_METAL, iron);
        if (!(i % 2)) emit(out, ball(from + lean * 0.55f, 0.019f, head), MAT_METAL, iron);
    }
}

// La campana del Campanaro, appesa a un giogo sopra la testa.
void bell(SkinnedMesh& out, const Measures& m, const Vec3& bronze, const Vec3& wood) {
    const Weights torso = only(B_TORSO);
    const float z = m.back(1.35f) - 0.070f, zt = z - 0.17f;
    for (float s : {-1.0f, 1.0f}) emit(out, rod({s * 0.18f, 1.08f, z}, {s * 0.27f, 2.36f, zt}, 0.034f, 0.028f, torso), MAT_WOOD, wood);
    emit(out, rod({-0.37f, 2.32f, zt}, {0.37f, 2.32f, zt}, 0.038f, 0.038f, torso), MAT_WOOD, wood);
    emit(out, rod({-0.22f, 1.50f, z - 0.05f}, {0.22f, 1.50f, z - 0.05f}, 0.024f, 0.024f, torso), MAT_WOOD, wood);
    const Vec3 c(0, 1.86f, zt - 0.02f);
    const float k = 1.30f;
    std::vector<std::pair<float, float>> profile = {{0.180f, 0.000f}, {0.168f, 0.028f}, {0.128f, 0.075f}, {0.112f, 0.170f}, {0.100f, 0.245f},
                                                    {0.066f, 0.295f}, {0.012f, 0.312f}, {0.012f, 0.290f}, {0.052f, 0.268f}, {0.082f, 0.232f},
                                                    {0.096f, 0.160f}, {0.112f, 0.075f}, {0.152f, 0.028f}, {0.180f, 0.000f}};
    for (auto& p : profile) p.first *= k, p.second *= k;
    emit(out, lathe(c, profile, 32, torso), MAT_STEEL, bronze);
    for (float y : {0.040f, 0.205f})
        emit(out, torus(c + Vec3(0, y * k, 0), {1, 0, 0}, {0, 0, 1}, (y < 0.1f ? 0.163f : 0.109f) * k, (y < 0.1f ? 0.163f : 0.109f) * k, 0.010f, torso),
             MAT_STEEL, bronze * 0.75f);
    emit(out, rod(c + Vec3(0, 0.30f * k, 0), {0, 2.32f, zt}, 0.022f, 0.022f, torso), MAT_METAL, {0.3f, 0.3f, 0.32f});
    emit(out, rod(c + Vec3(0, 0.25f * k, 0), c + Vec3(0, -0.035f, 0), 0.009f, 0.009f, torso), MAT_METAL, {0.3f, 0.3f, 0.32f});
    emit(out, ball(c + Vec3(0, -0.055f, 0), 0.036f, torso), MAT_METAL, {0.3f, 0.3f, 0.32f});
    const auto rope = bezier(c + Vec3(0, -0.08f, 0), c + Vec3(0.20f, -0.30f, -0.02f), {0.34f, 1.35f, z - 0.04f}, {0.30f, 0.85f, z + 0.03f}, 16);
    emit(out, tube(rope, std::vector<float>(rope.size(), 0.012f), 6, torso), MAT_LEATHER, {0.9f, 0.75f, 0.5f});
}

// Il capitello che il Colosso porta per spallaccio e il rocchio di colonna sull'altro braccio.
void ruins(SkinnedMesh& out, const Measures& m, const Rig& rig, const Vec3& marble) {
    const Weights shoulder = blend(B_SHR, 0.45f, B_CLAVR);
    const Vec3 s(0.30f, m.shoulder - 0.035f, -0.005f);
    emit(out, lathe(s, {{0.100f, 0.0f}, {0.108f, 0.065f}, {0.150f, 0.125f}, {0.172f, 0.150f}, {0.001f, 0.152f}}, 56, shoulder,
                    [&](const Vec3& p, float a, int i) { return i > 1 ? p : s + (p - s) * Vec3(1 + 0.09f * std::cos(a * 14), 1, 1 + 0.09f * std::cos(a * 14)); }),
         MAT_MARBLE, marble);
    for (int i = 0; i < 8; i++) {   // foglie d'acanto
        const float a = TAU * i / 8;
        const Vec3 o(std::sin(a), 0, std::cos(a)), from = s + o * 0.108f;
        const auto leaf = bezier(from, from + o * 0.015f + Vec3(0, 0.08f, 0), from + o * 0.06f + Vec3(0, 0.13f, 0), from + o * 0.115f + Vec3(0, 0.085f, 0), 9);
        emit(out, tube(leaf, taper(leaf.size(), 0.018f, 0.034f, 0.004f), 8, shoulder, 0.35f), MAT_MARBLE, marble * 0.92f);
    }
    const Vec3 up = s + Vec3(0, 0.185f, 0);
    std::vector<Vec3> a, b;
    for (float x : {-0.205f, 0.205f}) {
        a.push_back(up + Vec3(x, 0, -0.195f));
        b.push_back(up + Vec3(x, 0, 0.195f));
    }
    emit(out, blade(a, b, {0, 1, 0}, 0.062f, shoulder), MAT_MARBLE, marble);
    for (float x : {-1.0f, 1.0f})
        for (float z : {-1.0f, 1.0f}) {   // volute agli angoli
            std::vector<Vec3> spiral;
            std::vector<float> radius;
            for (int i = 0; i <= 24; i++) {
                const float t = i / 24.0f, ang = t * TAU * 1.6f, r = lerpf(0.058f, 0.012f, t);
                spiral.push_back(up + Vec3(x * (0.185f + std::sin(ang) * r), -0.085f + std::cos(ang) * r, z * 0.175f));
                radius.push_back(lerpf(0.022f, 0.010f, t));
            }
            emit(out, tube(spiral, radius, 8, shoulder), MAT_MARBLE, marble * 0.95f);
        }
    const Vec3 mid = lerp3(rig.rest[B_ELL], rig.rest[B_HANDL], 0.52f);
    emit(out, lathe(mid, {{0.001f, -0.150f}, {0.098f, -0.148f}, {0.112f, -0.120f}, {0.112f, 0.115f}, {0.095f, 0.140f}, {0.001f, 0.128f}}, 48, only(B_ELL),
                    [&](const Vec3& p, float ang, int) { return mid + (p - mid) * Vec3(1 + 0.09f * std::cos(ang * 12), 1, 1 + 0.09f * std::cos(ang * 12)); }),
         MAT_MARBLE, marble * 0.94f);
}

// Le crepe della statua: linee scure che seguono la pelle di marmo.
void cracks(SkinnedMesh& out, const Measures& m) {
    auto trace = [&](const std::vector<std::pair<float, float>>& line, float lift, const Weights& w, float thick) {
        std::vector<Vec3> path;
        for (size_t i = 0; i + 1 < line.size(); i++)
            for (int k = 0; k < 4; k++) {
                const float t = k / 4.0f, x = lerpf(line[i].first, line[i + 1].first, t), y = lerpf(line[i].second, line[i + 1].second, t);
                float z = -1.0f;
                for (const Vec3& p : m.skin.p)
                    if (std::fabs(p.x - x) < 0.028f && std::fabs(p.y - y) < 0.028f) z = maxf(z, p.z);
                if (z > -1.0f) path.push_back({x + (k % 2 ? 0.006f : -0.004f), y, z + lift});
            }
        if (path.size() > 3) emit(out, tube(path, taper(path.size(), 0.002f, thick, 0.001f), 5, w), MAT_PLAIN, {0.07f, 0.06f, 0.055f});
    };
    trace({{-0.19f, 0.86f}, {-0.12f, 0.74f}, {-0.17f, 0.64f}, {-0.13f, 0.54f}}, 0.004f, only(B_HIPL), 0.007f);
    trace({{0.10f, 0.50f}, {0.17f, 0.40f}, {0.12f, 0.28f}}, 0.004f, only(B_KNR), 0.006f);
    trace({{0.14f, 1.52f}, {0.07f, 1.44f}, {0.11f, 1.33f}, {0.02f, 1.24f}, {0.06f, 1.14f}}, 0.050f, only(B_TORSO), 0.008f);
    trace({{0.040f, m.eye + 0.090f}, {0.016f, m.eye + 0.050f}, {0.040f, m.eye + 0.012f}, {0.030f, m.eye - 0.050f}}, 0.003f, only(B_HEAD), 0.0035f);
}

// Un'ala d'angelo intera e il moncone dell'altra: e una statua venuta giu da una facciata.
void wings(SkinnedMesh& out, const Measures& m, const Vec3& marble) {
    const Weights torso = only(B_TORSO);
    const float z = m.back(1.35f) - 0.055f;
    const Vec3 root(-0.11f, 1.40f, z);
    const auto arm_ = bezier(root, root + Vec3(-0.20f, 0.46f, -0.18f), root + Vec3(-0.50f, 0.82f, -0.34f), root + Vec3(-0.72f, 0.66f, -0.50f), 15);
    emit(out, tube(arm_, taper(arm_.size(), 0.070f, 0.055f, 0.022f), 10, torso), MAT_MARBLE, marble);
    auto feather = [&](const Vec3& from, const Vec3& dir, float len, float wide, float depth, const Vec3& tint) {
        const Vec3 d = normalize(dir), side = normalize(cross(d, Vec3(0, 0, 1)));
        std::vector<Vec3> a, b;
        for (int i = 0; i <= 7; i++) {
            const float t = i / 7.0f, half = wide * std::pow(maxf(0.0f, std::sin(PI * (0.10f + 0.88f * t))), 0.7f);
            const Vec3 c = from + d * (t * len) + Vec3(0, 0, depth);
            a.push_back(c - side * half);
            b.push_back(c + side * half);
        }
        emit(out, blade(a, b, {0, 0, 1}, 0.018f, torso), MAT_MARBLE, tint);
    };
    for (int k = 0; k < 14; k++) {
        const float f = k / 13.0f;
        const Vec3 from = arm_[(size_t)(f * (arm_.size() - 1) + 0.5f)];
        feather(from, {-0.05f - 0.75f * f * f, -1.0f + 0.25f * f, -0.05f}, 0.40f + 0.72f * std::pow(f, 0.8f), 0.058f, -0.005f * k, marble * (k % 2 ? 0.90f : 1.0f));
        if (k % 2 == 0) feather(from, {-0.10f - 0.55f * f, -1.0f, 0}, 0.25f + 0.30f * f, 0.050f, 0.030f, marble * 1.05f);
    }
    const Vec3 other(0.11f, 1.40f, z);
    const auto stump = bezier(other, other + Vec3(0.10f, 0.20f, -0.08f), other + Vec3(0.20f, 0.32f, -0.12f), other + Vec3(0.27f, 0.36f, -0.13f), 8);
    emit(out, tube(stump, taper(stump.size(), 0.070f, 0.064f, 0.048f), 8, torso), MAT_MARBLE, marble * 0.9f);
    const Vec3 end = stump.back();
    for (int k = 0; k < 4; k++)
        emit(out, rod(end + Vec3(-0.02f * k, -0.015f * k, 0), end + Vec3(0.07f - 0.03f * k, 0.085f - 0.04f * k, 0.02f * (k % 2)), 0.030f, 0.003f, torso, 5),
             MAT_MARBLE, marble * 0.82f);
    for (int k = 0; k < 4; k++)
        feather(stump[(size_t)(2 + k)], {0.25f + 0.1f * k, -1.0f, -0.05f}, 0.20f + 0.05f * (k % 2), 0.046f, -0.004f * k, marble * 0.88f);
}

// Il drappo di traverso sul petto e sulla schiena, con il lembo che pende.
void drape(SkinnedMesh& out, const Measures& m, const Vec3& cloth) {
    const Weights torso = only(B_TORSO);
    for (int face = 0; face < 2; face++) {
        std::vector<Vec3> a, b;
        for (int i = 0; i <= 12; i++) {
            const float t = i / 12.0f;
            const Vec3 at(lerpf(0.16f, -0.18f, t), lerpf(m.shoulder + 0.02f, 1.00f, t), 0);
            const Vec3 side = normalize(Vec3(-0.50f, 0.34f, 0));
            const float y = minf(at.y, 1.40f), z = face ? m.back(y) - 0.040f : m.front(y) + 0.040f;
            const float fold = 0.014f * std::sin(t * 23.0f) * (face ? -1.0f : 1.0f);
            a.push_back(at + side * 0.100f + Vec3(0, 0, z + fold));
            b.push_back(at - side * 0.100f + Vec3(0, 0, z - fold));
        }
        for (size_t i = 0; i < a.size(); i++) {
            std::vector<float> none;
            Weights w = i + 3 < a.size() ? torso : blend(B_ROOT, 0.8f, B_TORSO);
            if (i + 1 < a.size()) emit(out, blade({a[i], a[i + 1]}, {b[i], b[i + 1]}, {0, 0, 1}, 0.022f, w), MAT_MARBLE, cloth * (i % 2 ? 0.93f : 1.0f));
        }
    }
    emit(out, tube(bezier({0.19f, m.shoulder - 0.02f, m.front(1.40f) + 0.03f}, {0.22f, m.shoulder + 0.11f, 0.08f}, {0.22f, m.shoulder + 0.11f, -0.08f},
                          {0.19f, m.shoulder - 0.02f, m.back(1.40f) - 0.03f}, 10),
                   std::vector<float>(10, 0.055f), 10, torso, 0.45f),
         MAT_MARBLE, cloth);
    const float front = m.front(1.00f) + 0.045f;
    std::vector<Vec3> a, b;
    for (int i = 0; i <= 8; i++) {
        const float t = i / 8.0f, fold = 0.020f * std::sin(t * 17.0f);
        a.push_back({-0.10f - 0.02f * t + fold, lerpf(1.04f, 0.40f, t), front + 0.05f * t});
        b.push_back({-0.21f - 0.08f * t + fold, lerpf(1.02f, 0.46f, t), front - 0.02f + 0.03f * t});
    }
    emit(out, blade(a, b, {0, 0, 1}, 0.022f, blend(B_HIPL, 0.45f, B_ROOT)), MAT_MARBLE, cloth * 0.96f);
}

// La Lavandaia: il vestito giallo di bambina in mano e la cesta dei panni sulla schiena.
void washing(SkinnedMesh& out, const Measures& m, const Rig& rig) {
    const Vec3 yellow(1.75f, 1.20f, 0.18f);
    const Weights hand = only(B_HANDL);
    const Vec3 top = rig.rest[B_HANDL] + Vec3(-0.05f, 0.0f, 0.06f);
    emit(out, lathe(top, {{0.215f, -0.56f}, {0.170f, -0.46f}, {0.105f, -0.31f}, {0.068f, -0.20f}, {0.088f, -0.09f}, {0.040f, 0.0f}}, 40, hand,
                    [&](const Vec3& p, float a, int i) {
                        const float fold = 1.0f + (i < 3 ? 0.16f * std::sin(a * 11.0f) : 0.0f);
                        return Vec3(top.x + (p.x - top.x) * fold, p.y, top.z + (p.z - top.z) * fold * 0.45f);
                    }),
         MAT_CLOTH, yellow);
    for (float s : {-1.0f, 1.0f})
        emit(out, tube({top + Vec3(s * 0.05f, -0.06f, 0), top + Vec3(s * 0.13f, -0.11f, 0), top + Vec3(s * 0.16f, -0.21f, 0)}, {0.038f, 0.034f, 0.028f}, 8, hand),
             MAT_CLOTH, yellow * 0.9f);
    emit(out, torus(top + Vec3(0, -0.195f, 0), {1, 0, 0}, {0, 0, 1}, 0.072f, 0.036f, 0.012f, hand, 18), MAT_CLOTH, {1.6f, 1.55f, 1.45f});
    const Weights torso = only(B_TORSO);
    const Vec3 c(0.02f, 1.08f, m.back(1.25f) - 0.215f), straw(1.25f, 0.95f, 0.50f);
    emit(out, lathe(c, {{0.001f, 0.0f}, {0.135f, 0.005f}, {0.170f, 0.10f}, {0.190f, 0.20f}, {0.210f, 0.30f}, {0.225f, 0.36f}, {0.190f, 0.355f}, {0.165f, 0.22f}},
                    40, torso, [&](const Vec3& p, float a, int i) {
                        const float k = 1.0f + 0.045f * std::sin(a * 20.0f) * (i % 2 ? 1.0f : -1.0f);
                        return Vec3(c.x + (p.x - c.x) * k, p.y, c.z + (p.z - c.z) * k * 0.85f);
                    }),
         MAT_WOOD, straw);
    const Vec3 linen[3] = {{1.55f, 1.55f, 1.55f}, {0.55f, 0.85f, 1.30f}, {1.30f, 1.20f, 1.05f}};
    for (int i = 0; i < 6; i++) {
        const float a = i * 1.9f;
        const Vec3 from = c + Vec3(std::sin(a) * 0.11f, 0.31f + 0.025f * (i % 3), std::cos(a) * 0.08f);
        const auto roll = bezier(from, from + Vec3(0.06f, 0.11f, 0.02f), from + Vec3(-0.07f, 0.12f, -0.03f), from + Vec3(-0.10f, 0.0f, 0.02f), 9);
        emit(out, tube(roll, taper(roll.size(), 0.030f, 0.055f, 0.020f), 8, torso), MAT_CLOTH, linen[i % 3]);
    }
    for (float s : {-1.0f, 1.0f}) {
        const auto strap = bezier(c + Vec3(s * 0.12f, 0.32f, 0.05f), {s * 0.15f, m.shoulder + 0.13f, -0.08f}, {s * 0.15f, m.shoulder + 0.06f, 0.12f},
                                  {s * 0.12f, 1.22f, m.front(1.22f) + 0.035f}, 12);
        emit(out, tube(strap, std::vector<float>(strap.size(), 0.022f), 8, torso, 0.35f), MAT_LEATHER, {0.55f, 0.40f, 0.26f});
    }
}

// Cenci: la mantellina sfrangiata e le strisce che pendono.
void rags(SkinnedMesh& out, const Measures& m, const Vec3& colour, bool front) {
    uint32_t seed = 90001u;
    auto rnd = [&] {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) / 16777216.0f;
    };
    auto weight = [](float y) { return blend(B_ROOT, smooth01((1.18f - y) / 0.25f), B_TORSO); };
    auto strip = [&](const Vec3& from, const Vec3& drift, float len, float half, const Vec3& tint) {
        std::vector<Vec3> p;
        for (int i = 0; i <= 6; i++) {
            const float t = i / 6.0f;
            p.push_back(from + Vec3(drift.x * t + 0.018f * std::sin(t * 9 + from.x * 40), -len * t, drift.z * t + 0.012f * std::sin(t * 7)));
        }
        for (int i = 0; i < 6; i++) {
            const float w0 = half * (1 - 0.40f * i / 6.0f), w1 = half * (i == 5 ? 0.34f : 1 - 0.40f * (i + 1) / 6.0f);
            emit(out, blade({p[i] - Vec3(w0, 0, 0), p[i + 1] - Vec3(w1, 0, 0)}, {p[i] + Vec3(w0, 0, 0), p[i + 1] + Vec3(w1, 0, 0)}, {0, 0, 1}, 0.008f,
                            weight((p[i].y + p[i + 1].y) * 0.5f)),
                 MAT_WOOL, tint);
        }
    };
    for (int i = 0; i < 11; i++) {
        const float u = i / 10.0f, side = u * 2 - 1;
        const Vec3 from(lerpf(-0.25f, 0.25f, u), m.shoulder - 0.05f - 0.04f * side * side, m.back(1.36f) - 0.040f + 0.05f * side * side);
        strip(from, {0.06f * side, 0, -0.10f}, 0.55f + 0.45f * rnd(), 0.040f, colour * (0.75f + 0.5f * rnd()));
    }
    for (int i = 0; front && i < 5; i++) {
        const float u = i / 4.0f, side = u * 2 - 1;
        const Vec3 from(lerpf(-0.17f, 0.17f, u), m.shoulder - 0.07f, m.front(1.36f) + 0.050f - 0.02f * side * side);
        strip(from, {0.03f * side, 0, 0.03f}, 0.26f + 0.34f * rnd(), 0.024f, colour * (0.75f + 0.5f * rnd()));
    }
    const float y = m.shoulder;
    Surf mantle = lathe({0, 0, -0.01f},
                        {{0.285f, y - 0.13f}, {0.255f, y - 0.045f}, {0.170f, y + 0.045f}, {0.105f, y + 0.115f}, {0.092f, y + 0.110f}, {0.155f, y + 0.035f},
                         {0.238f, y - 0.055f}, {0.270f, y - 0.130f}, {0.285f, y - 0.13f}},
                        44, only(B_TORSO), [&](const Vec3& p, float a, int i) {
                            const float jag = i == 0 || i >= 7 ? 0.085f * std::fabs(std::sin(a * 6.5f)) : 0.0f;
                            return Vec3(p.x, p.y - jag, -0.01f + (p.z + 0.01f) * 0.74f);
                        });
    emit(out, mantle, MAT_WOOL, colour * 0.9f);
}

// I lumini della Luminara rimasti addosso, con la cera colata. In 'tips' i punti dove arde la fiamma.
void candles(SkinnedMesh& out, const Measures& m, std::vector<Tip>* tips) {
    struct Spot {
        int bone;
        Vec3 at;
        float r, h;
    };
    const float y = m.shoulder;
    const Spot spots[5] = {{B_CLAVR, {0.200f, y + 0.050f, -0.015f}, 0.034f, 0.150f}, {B_CLAVR, {0.140f, y + 0.070f, -0.070f}, 0.028f, 0.090f},
                           {B_CLAVL, {-0.215f, y + 0.045f, -0.035f}, 0.038f, 0.110f}, {B_CLAVL, {-0.125f, y + 0.075f, -0.075f}, 0.026f, 0.180f},
                           {B_HEAD, {0.030f, m.hc.y + m.hh.y - 0.012f, m.hc.z - 0.010f}, 0.036f, 0.105f}};
    const Vec3 wax(1.55f, 1.40f, 1.05f);
    int n = 0;
    for (const Spot& s : spots) {
        const Weights w = only(s.bone);
        emit(out, lathe(s.at, {{s.r, 0.0f}, {s.r * 0.95f, s.h}, {s.r * 0.6f, s.h + 0.006f}, {0.001f, s.h - 0.006f}}, 14, w), MAT_BONE, wax);
        emit(out, lathe(s.at, {{s.r * 2.3f, -0.020f}, {s.r * 1.8f, 0.004f}, {s.r * 1.05f, 0.022f}, {0.001f, 0.024f}}, 18, w,
                        [&](const Vec3& p, float a, int i) { return i ? p : Vec3(p.x, p.y - 0.03f * std::fabs(std::sin(a * 3.5f + n)), p.z); }),
             MAT_BONE, wax * 0.92f);
        for (int k = 0; k < 3; k++) {
            const float a = n * 1.3f + k * 2.3f, drop = 0.045f + 0.035f * ((k + n) % 3);
            const Vec3 from = s.at + Vec3(std::sin(a) * s.r * 1.05f, s.h * (0.55f + 0.15f * k), std::cos(a) * s.r * 1.05f);
            emit(out, rod(from, from - Vec3(0, drop, 0), 0.005f, 0.011f, w, 6), MAT_BONE, wax);
        }
        emit(out, rod(s.at + Vec3(0, s.h - 0.006f, 0), s.at + Vec3(0, s.h + 0.016f, 0), 0.003f, 0.002f, w, 5), MAT_PLAIN, {0.05f, 0.04f, 0.03f});
        if (tips) tips->push_back({s.bone, s.at + Vec3(0, s.h + 0.038f, 0)});
        n++;
    }
}

// La maschera bianca senza lineamenti di chi ha scordato la propria faccia.
void mask(SkinnedMesh& out, const Measures& m, const Vec3& porcelain) {
    Surf face = clip(m.skin, [&](const Vec3& p, const Weights& w) {
        const float x = p.x / (m.hh.x * 0.96f), y = (p.y - (m.eye - 0.015f)) / 0.125f;
        return minf(minf(w[B_HEAD] - 0.6f, 1.0f - x * x - y * y), p.z - (m.hc.z + 0.010f));
    });
    if (face.tri.empty()) return;
    shell(face, 0.020f, 22);
    for (Weights& w : face.w) w = only(B_HEAD);
    emit(out, face, MAT_BONE, porcelain);
    rim(out, face, 0.012f, 0.006f, MAT_BONE, porcelain * 0.8f);
    auto surfaceZ = [&](float x, float y) {
        float best = m.hc.z + 0.08f, d = 1e9f;
        for (const Vec3& p : face.p) {
            const float q = (p.x - x) * (p.x - x) + (p.y - y) * (p.y - y);
            if (q < d) d = q, best = p.z;
        }
        return best;
    };
    const Weights head = only(B_HEAD);
    for (float s : {-1.0f, 1.0f}) {
        const float cx = s * 0.033f;
        std::vector<Vec3> up, down;
        for (int i = 0; i <= 8; i++) {
            const float t = i / 8.0f * 2 - 1, half = 0.016f * std::sqrt(maxf(0.0f, 1 - t * t)) + 0.001f;
            const float x = cx + t * 0.022f, y = m.eye + s * t * 0.004f, z = surfaceZ(x, y) + 0.004f;
            up.push_back({x, y + half, z});
            down.push_back({x, y - half, z});
        }
        emit(out, blade(up, down, {0, 0, 1}, 0.004f, head), MAT_PLAIN, {0.02f, 0.015f, 0.01f});
    }
    std::vector<Vec3> crack;
    const float xs[6] = {0.030f, 0.012f, 0.024f, 0.006f, 0.014f, -0.004f}, ys[6] = {0.082f, 0.056f, 0.038f, 0.022f, -0.004f, -0.030f};
    for (int i = 0; i < 6; i++) crack.push_back({xs[i], m.eye + ys[i], surfaceZ(xs[i], m.eye + ys[i]) + 0.003f});
    emit(out, tube(crack, taper(crack.size(), 0.0016f, 0.0030f, 0.0008f), 5, head), MAT_PLAIN, {0.04f, 0.03f, 0.025f});
}

float headRadius(const Measures& m, float angle, float y);

// La coppola: ogni giro segue il cranio, sbalza solo davanti, sopra la visiera.
void flatCap(SkinnedMesh& out, const Measures& m, const Vec3& colour) {
    const Weights head = only(B_HEAD);
    const float base = m.eye + 0.058f, crown = m.hc.y + m.hh.y;
    auto fit = [&](float a) { return headRadius(m, a, base + 0.008f) + 0.013f; };
    auto ring = [&](float a, int i) {
        const float y = i == 0 ? base : i == 1 ? base + 0.016f : i == 2 ? lerpf(base, crown, 0.55f) : i == 3 ? crown - 0.004f
                        : i == 4 ? crown + 0.018f : crown + 0.024f;
        const float k = i == 0 ? 1.0f : i == 1 ? 1.08f : i == 2 ? 1.03f : i == 3 ? 0.86f : i == 4 ? 0.52f : 0.001f;
        const float front = maxf(0.0f, std::cos(a)) * (i == 1 || i == 2 ? 0.022f : i == 3 ? 0.012f : 0.0f);
        const float tilt = 0.020f * std::cos(a) * saturate((y - base) / (crown - base)) * minf(k, 1.0f);
        return Vec3(std::sin(a) * fit(a) * k, y - tilt, m.hc.z + std::cos(a) * fit(a) * k + front);
    };
    Surf s = lathe({0, 0, m.hc.z}, {{1, 0}, {1, 1}, {1, 2}, {1, 3}, {1, 4}, {0.001f, 5}}, 40, head,
                   [&](const Vec3&, float a, int i) { return ring(a, i); });
    emit(out, s, MAT_WOOL, colour);
    std::vector<Vec3> in, edge, band;
    for (int i = 0; i <= 10; i++) {
        const float a = lerpf(-0.90f, 0.90f, i / 10.0f), r = fit(a);
        const Vec3 p(std::sin(a) * r, base + 0.006f, m.hc.z + std::cos(a) * r);
        in.push_back(p);
        edge.push_back(p + Vec3(0, -0.010f, 0.050f * std::cos(a * 1.3f)));
    }
    emit(out, blade(in, edge, {0, 1, 0}, 0.010f, head), MAT_WOOL, colour * 0.85f);
    for (int i = 0; i <= 36; i++) {
        const float a = TAU * i / 36, r = fit(a) + 0.002f;
        band.push_back({std::sin(a) * r, base + 0.008f, m.hc.z + std::cos(a) * r});
    }
    emit(out, tube(band, std::vector<float>(band.size(), 0.0070f), 6, head), MAT_LEATHER, colour * 0.7f);
}
// Un piccolo pennacchio sopra la cresta dell'elmo di Elia.
void plume(SkinnedMesh& out, const Measures& m, const Vec3& colour, const Vec3& accent) {
    const Weights head = only(B_HEAD);
    const float top = m.hc.y + m.hh.y + 0.030f;
    const auto path = bezier({0, top, m.hc.z - 0.01f}, {0, top + 0.17f, m.hc.z - 0.02f}, {0, top + 0.15f, m.hc.z - 0.21f}, {0, top - 0.07f, m.hc.z - 0.28f}, 16);
    const auto radius = taper(path.size(), 0.010f, 0.044f, 0.003f);
    for (int part = 0; part < 5; part++) {
        const std::vector<Vec3> p(path.begin() + part * 3, path.begin() + part * 3 + 4);
        const std::vector<float> r(radius.begin() + part * 3, radius.begin() + part * 3 + 4);
        emit(out, tube(p, r, 9, head, 0.7f), MAT_CLOTH, part % 2 ? accent : colour);
    }
}

// Riccioli di marmo: la calotta della testa ingrossata e mossa a ciocche.
void curls(SkinnedMesh& out, const Measures& m, const Vec3& marble) {
    Surf s = clip(m.skin, [&](const Vec3& p, const Weights& w) {
        const float low = lerpf(m.hc.y - 0.075f, m.eye + 0.060f, smooth01((p.z - m.hc.z + 0.015f) / 0.070f));
        return minf(w[B_HEAD] - 0.45f, p.y - low);
    });
    if (s.tri.empty()) return;
    shell(s, 0.026f, 4);
    for (Vec3& p : s.p)
        p += normalize(p - m.hc) * (0.018f * std::sin(p.x * 150.0f) * std::sin(p.y * 135.0f + p.x * 40.0f) * std::sin(p.z * 145.0f + p.y * 30.0f));
    computeNormals(s);
    emit(out, s, MAT_MARBLE, marble);
}

// Il raggio della testa a una certa quota e in una certa direzione: cerchietti e corone ci si appoggiano.
float headRadius(const Measures& m, float angle, float y) {
    const Vec3 dir(std::sin(angle), 0, std::cos(angle));
    float best = 0;
    for (const Vec3& p : m.skin.p) {
        const Vec3 d(p.x, 0, p.z - m.hc.z);
        const float along = dot(d, dir);
        if (std::fabs(p.y - y) < 0.012f && along > best && length(d - dir * along) < 0.018f) best = along;
    }
    return best > 0 ? best : m.hh.x;
}

// La gorgiera a cannoncini, bassa sul collo.
void ruff(SkinnedMesh& out, const Measures& m, const Vec3& linen) {
    const float y = m.shoulder + 0.062f;
    Surf s = lathe({0, 0, -0.004f}, {{0.062f, y - 0.014f}, {0.100f, y - 0.026f}, {0.128f, y - 0.006f}, {0.108f, y + 0.020f}, {0.062f, y + 0.008f}},
                   120, only(B_TORSO), [](const Vec3& p, float a, int i) {
                       const float k = i == 2 ? 1.0f + 0.11f * std::fabs(std::sin(a * 15.0f)) : 1.0f + 0.05f * std::fabs(std::sin(a * 15.0f));
                       return Vec3(p.x * k, p.y + (i == 2 ? 0.010f * std::sin(a * 30.0f) : 0.0f), p.z * k);
                   });
    emit(out, s, MAT_CLOTH, linen);
}

// La lunga treccia di Kinzica sul petto, e il cerchietto d'oro.
void braid(SkinnedMesh& out, const Measures& m, const Vec3& hair) {
    const Weights torso = only(B_TORSO), head = only(B_HEAD);
    const Vec3 gold(0.95f, 0.72f, 0.28f);
    const Vec3 start(0.075f, m.eye - 0.070f, m.hc.z - 0.015f);
    const auto spine = bezier(start, {0.125f, m.shoulder + 0.02f, 0.150f}, {0.110f, 1.32f, m.front(1.32f) + 0.108f},
                              {0.075f, 1.04f, m.front(1.06f) + 0.066f}, 40);
    for (int strand = 0; strand < 3; strand++) {
        std::vector<Vec3> path;
        std::vector<float> radius;
        for (size_t i = 0; i < spine.size(); i++) {
            const float t = (float)i / (spine.size() - 1), a = i * 0.72f + strand * TAU / 3.0f, k = lerpf(1.0f, 0.45f, t);
            path.push_back(spine[i] + Vec3(std::sin(a) * 0.016f, 0, std::sin(a * 2.0f) * 0.009f) * k);
            radius.push_back(0.018f * k);
        }
        emit(out, tube(path, radius, 7, torso), MAT_WOOL, hair * (strand == 1 ? 1.25f : 1.0f), TINT_HAIR);
    }
    emit(out, torus(spine.back(), {1, 0, 0}, {0, 0, 1}, 0.014f, 0.014f, 0.007f, torso, 12), MAT_METAL, gold);
    emit(out, tube({spine.back(), spine.back() + Vec3(0, -0.11f, 0.004f)}, {0.016f, 0.002f}, 7, torso), MAT_WOOL, hair, TINT_HAIR);
    std::vector<Vec3> ring;
    for (int i = 0; i <= 48; i++) {
        const float a = TAU * i / 48, y = m.eye + 0.066f - 0.016f * std::cos(a);
        const float r = headRadius(m, a, y) + 0.012f;
        ring.push_back({std::sin(a) * r, y, m.hc.z + std::cos(a) * r});
    }
    emit(out, tube(ring, std::vector<float>(ring.size(), 0.0055f), 7, head), MAT_METAL, gold);
    emit(out, ball(ring[0] + Vec3(0, 0, 0.004f), 0.012f, head), MAT_STEEL, {0.85f, 0.05f, 0.08f});
}

// Il fazzoletto annodato dietro la nuca: una tela tesa sulla testa, con l'orlo netto e qualche piega.
void kerchief(SkinnedMesh& out, const Measures& m, const Vec3& cloth) {
    const Weights head = only(B_HEAD);
    const float crown = m.hc.y + m.hh.y;
    // Orlo: alto sulla fronte (si vede l'attaccatura), sopra le orecchie ai lati, giu' fino alla nuca dietro.
    auto edge = [&](float a) {
        const float c = std::cos(a);
        return m.eye + (c > 0 ? lerpf(0.050f, 0.100f, smooth01(c)) : lerpf(0.050f, -0.040f, smooth01(-c)));
    };
    // Il punto della tela nella direzione 'a': i primi anelli seguono il cranio, gli ultimi chiudono la calotta.
    auto drape = [&](float a, int ring, float out) {
        const float low = edge(a), high = maxf(low + 0.012f, crown - 0.045f);
        const float y = ring <= 4 ? lerpf(low, high, ring / 4.0f) : ring == 5 ? crown - 0.004f : ring == 6 ? crown + 0.024f : crown + 0.032f;
        // Dietro e in cima la tela sta larga: sotto ci sono i capelli raccolti.
        const float wide = headRadius(m, a, ring <= 4 ? y : high) + 0.012f + 0.020f * maxf(0.0f, -std::cos(a)) + out;
        const float r = wide * (ring <= 4 ? 1.0f : ring == 5 ? 0.80f : ring == 6 ? 0.46f : 0.001f);
        const float back = maxf(0.0f, -std::cos(a));
        const float fold = 0.0035f * std::sin(a * 9.0f + ring * 1.3f) * back + 0.0016f * std::sin(a * 23.0f);
        return Vec3(std::sin(a) * (r + (ring < 6 ? fold : 0.0f)), y, m.hc.z + std::cos(a) * (r + (ring < 6 ? fold : 0.0f)));
    };
    Surf s = lathe({0, 0, m.hc.z}, {{1, 0}, {1, 1}, {1, 2}, {1, 3}, {1, 4}, {1, 5}, {1, 6}, {0.001f, 7}}, 48, head,
                   [&](const Vec3&, float a, int i) { return drape(a, i, 0.0f); });
    emit(out, s, MAT_CLOTH, cloth);
    std::vector<Vec3> hem;
    for (int i = 0; i <= 48; i++) hem.push_back(drape(TAU * i / 48, 0, 0.001f));
    emit(out, tube(hem, std::vector<float>(hem.size(), 0.0055f), 6, head), MAT_CLOTH, cloth * 0.72f);
    const Vec3 knot(0, m.eye - 0.035f, m.hc.z - m.hh.z - 0.052f);
    emit(out, ball(knot, 0.040f, head), MAT_CLOTH, cloth * 0.9f);
    const auto flap = bezier({0, m.eye + 0.095f, m.hc.z - m.hh.z - 0.014f}, {0, m.eye + 0.060f, m.hc.z - m.hh.z - 0.050f},
                             {0, m.eye + 0.010f, m.hc.z - m.hh.z - 0.062f}, knot, 10);
    emit(out, tube(flap, taper(flap.size(), 0.012f, 0.040f, 0.024f), 9, head, 0.40f), MAT_CLOTH, cloth * 0.95f);
    for (float side : {-1.0f, 1.0f}) {
        const auto tail = bezier(knot, knot + Vec3(side * 0.06f, -0.04f, -0.03f), knot + Vec3(side * 0.07f, -0.12f, -0.02f),
                                 knot + Vec3(side * 0.05f, -0.20f, -0.01f), 8);
        emit(out, tube(tail, taper(tail.size(), 0.020f, 0.030f, 0.003f), 7, head, 0.35f), MAT_CLOTH, cloth);
    }
}

// Cio che si porta sulle spalle: lo scialle annodato (0), la mantelletta col fermaglio (1), la pelliccia da Conte (2).
void mantle(SkinnedMesh& out, const Measures& m, const Vec3& colour, const Vec3& trim, int style) {
    const float sh = m.shoulder, offset = style == 0 ? 0.040f : style == 1 ? 0.062f : 0.066f;
    const float frontLow = sh - (style == 0 ? 0.19f : 0.13f), backLow = sh - (style == 0 ? 0.31f : 0.25f);
    Surf s = clip(m.skin, [&](const Vec3& p, const Weights& w) {
        const float front = smooth01((p.z + 0.025f) / 0.050f);
        float low = lerpf(minf(backLow + (style == 0 ? 0.95f : 0.45f) * std::fabs(p.x), sh - 0.12f), frontLow, front);
        low = lerpf(low, sh - (style == 0 ? 0.17f : 0.14f), saturate(arm(w) * 1.6f - 0.3f));
        float keep = minf(minf(p.y - low, sh + 0.075f - p.y), 0.45f - headness(w));
        // Davanti e' aperto: a V lo scialle, appena socchiusa la mantelletta.
        if (p.z > 0.02f && arm(w) < 0.5f)
            keep = minf(keep, std::fabs(p.x) - (style == 0 ? (p.y - frontLow) * 0.40f - 0.006f : (sh + 0.04f - p.y) * 0.22f));
        return keep;
    });
    if (s.tri.empty()) return;
    shell(s, offset, 10);
    if (style == 2) {
        for (Vec3& p : s.p)
            p += normalize(Vec3(p.x, 0.15f, p.z)) * (0.011f * std::sin(p.x * 170.0f) * std::sin(p.y * 150.0f + p.x * 60.0f) * std::sin(p.z * 160.0f + p.y * 40.0f));
        computeNormals(s);
    }
    emit(out, s, MAT_WOOL, colour);
    rim(out, s, 0.006f, style == 2 ? 0.010f : 0.022f, style == 2 ? MAT_WOOL : MAT_CLOTH, trim);
    const Weights torso = only(B_TORSO);
    const Vec3 gold(0.95f, 0.72f, 0.28f);
    if (style == 1) {   // il colletto: segue il punto piu' alto della mantelletta tutto intorno al collo
        constexpr int n = 40;
        std::vector<Vec3> ring(n + 1);
        std::vector<float> best(n, -1e9f);
        for (const Vec3& p : s.p) {
            const int k = (int)std::floor((std::atan2(p.x, p.z + 0.01f) / TAU + 1.0f) * n + 0.5f) % n;
            if (std::fabs(p.x) < 0.17f && p.y > best[k]) best[k] = p.y, ring[k] = p;
        }
        for (int k = 0; k < n * 2; k++)
            if (best[k % n] < -1e8f) ring[k % n] = ring[(k + n - 1) % n];
        for (int it = 0; it < 4; it++) {
            const std::vector<Vec3> q = ring;
            for (int k = 0; k < n; k++) ring[k] = (q[(k + n - 1) % n] + q[k] * 2.0f + q[(k + 1) % n]) * 0.25f;
        }
        ring[n] = ring[0];
        emit(out, tube(ring, std::vector<float>(n + 1, 0.013f), 8, torso), MAT_CLOTH, trim);
    }
    if (style == 0) {   // il nodo sul petto, con i due capi che pendono
        const Vec3 knot(0, frontLow + 0.01f, m.front(frontLow) + offset + 0.012f);
        emit(out, ball(knot, 0.032f, torso), MAT_WOOL, trim);
        for (float side : {-1.0f, 1.0f}) {
            const auto tail = bezier(knot, knot + Vec3(side * 0.035f, -0.05f, 0.015f), knot + Vec3(side * 0.050f, -0.11f, 0.008f),
                                     knot + Vec3(side * 0.045f, -0.18f, 0.0f), 8);
            emit(out, tube(tail, taper(tail.size(), 0.018f, 0.030f, 0.004f), 7, torso, 0.35f), MAT_WOOL, colour);
        }
    } else if (style == 1) {   // il fermaglio d'oro che la chiude
        const float y = sh + 0.01f;
        emit(out, ball({0, y, m.front(y) + offset + 0.008f}, 0.024f, torso), MAT_METAL, gold);
    } else {   // la catena del Conte da una spalla all'altra, col medaglione
        const float z = m.front(sh - 0.12f) + offset + 0.016f;
        const auto chain = bezier({-0.125f, sh + 0.005f, z - 0.03f}, {-0.07f, sh - 0.17f, z + 0.01f}, {0.07f, sh - 0.17f, z + 0.01f},
                                  {0.125f, sh + 0.005f, z - 0.03f}, 24);
        emit(out, tube(chain, std::vector<float>(chain.size(), 0.0085f), 7, torso), MAT_METAL, gold);
        emit(out, ball({0, sh - 0.135f, z + 0.012f}, 0.030f, torso), MAT_METAL, gold);
    }
}

}  // namespace

SkinnedMesh CharacterLib::prop(Gear what, Build build, FaceShape face, const Vec3& colour, const Vec3& accent, std::vector<Tip>* tips) const {
    SkinnedMesh out;
    const BodyData* b = body(build, face);
    if (!b) return out;
    const Measures m{b->skin, b->head, b->headHalf, b->eyeY, b->rig.rest[B_SHR].y};
    switch (what) {
    case PROP_MORION: morion(out, m, colour, accent); break;
    case PROP_PLUME: plume(out, m, colour, accent); break;
    case PROP_CREST: crest(out, m, colour); break;
    case PROP_BANNER: banner(out, m, colour); break;
    case PROP_TARGE: targe(out, m, colour, accent); break;
    case PROP_CLOCK: clock(out, m, colour, accent); break;
    case PROP_CHAINS: shackles(out, m, b->rig, colour); break;
    case PROP_IRON_CROWN: ironCrown(out, m, colour); break;
    case PROP_BELL: bell(out, m, colour, accent); break;
    case PROP_RUINS: ruins(out, m, b->rig, colour); cracks(out, m); break;
    case PROP_WINGS: wings(out, m, colour); break;
    case PROP_DRAPE: drape(out, m, colour); break;
    case PROP_WASHING: washing(out, m, b->rig); break;
    case PROP_RAGS: rags(out, m, colour, accent.x == 0); break;
    case PROP_CANDLES: candles(out, m, tips); break;
    case PROP_MASK: mask(out, m, colour); break;
    case PROP_SHAWL: mantle(out, m, colour, accent, 0); break;
    case PROP_CAPELET: mantle(out, m, colour, accent, 1); break;
    case PROP_FUR: mantle(out, m, colour, accent, 2); break;
    case PROP_CAP: flatCap(out, m, colour); break;
    case PROP_CURLS: curls(out, m, colour); break;
    case PROP_BRAID: braid(out, m, colour); break;
    case PROP_KERCHIEF: kerchief(out, m, colour); break;
    case PROP_RUFF: ruff(out, m, colour); break;
    }
    return out;
}
