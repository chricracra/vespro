#include "cosmetics.h"

namespace {
constexpr float kDt = 1.0f / 60.0f;

static void satisfy(Vec3& a, Vec3& b, float rest, bool pinA, bool pinB) {
    Vec3 d = b - a;
    float l = length(d);
    if (l < 1e-6f) return;
    Vec3 corr = d * ((l - rest) / l);
    if (pinA && pinB) return;
    if (pinA) b -= corr;
    else if (pinB) a += corr;
    else { a += corr * 0.5f; b -= corr * 0.5f; }
}

static void pushOut(Vec3& p, const Capsule& c) {
    Vec3 ab = c.b - c.a;
    float t = saturate(dot(p - c.a, ab) / maxf(dot(ab, ab), 1e-6f));
    Vec3 q = c.a + ab * t, d = p - q;
    float l = length(d);
    if (l < c.radius && l > 1e-5f) p = q + d * (c.radius / l);
}

static Mat4 boneMat(const Vec3& origin, const Vec3& up, const Vec3& right, float s) {
    Vec3 y = normalize(up);
    if (length(y) < 0.5f) y = {0, 1, 0};
    Vec3 x = normalize(right - y * dot(right, y));
    if (length(x) < 0.5f) x = normalize(cross(y, std::fabs(y.z) < 0.9f ? Vec3(0, 0, 1) : Vec3(1, 0, 0)));
    Vec3 z = cross(x, y);
    Mat4 m = identity();
    m.m[0][0] = x.x * s; m.m[0][1] = x.y * s; m.m[0][2] = x.z * s;
    m.m[1][0] = y.x * s; m.m[1][1] = y.y * s; m.m[1][2] = y.z * s;
    m.m[2][0] = z.x * s; m.m[2][1] = z.y * s; m.m[2][2] = z.z * s;
    m.m[3][0] = origin.x; m.m[3][1] = origin.y; m.m[3][2] = origin.z;
    return m;
}

struct Link {
    int a, b;
    bool minOnly;
};
const Link kLinks[] = {
    {Ragdoll::PELVIS, Ragdoll::CHEST, false}, {Ragdoll::CHEST, Ragdoll::HEAD, false},   {Ragdoll::CHEST, Ragdoll::SH_R, false},
    {Ragdoll::CHEST, Ragdoll::SH_L, false},   {Ragdoll::SH_R, Ragdoll::SH_L, false},    {Ragdoll::PELVIS, Ragdoll::HIP_R, false},
    {Ragdoll::PELVIS, Ragdoll::HIP_L, false}, {Ragdoll::HIP_R, Ragdoll::HIP_L, false},  {Ragdoll::SH_R, Ragdoll::PELVIS, false},
    {Ragdoll::SH_L, Ragdoll::PELVIS, false},  {Ragdoll::HIP_R, Ragdoll::CHEST, false},  {Ragdoll::HIP_L, Ragdoll::CHEST, false},
    {Ragdoll::HEAD, Ragdoll::SH_R, false},    {Ragdoll::HEAD, Ragdoll::SH_L, false},    {Ragdoll::SH_R, Ragdoll::EL_R, false},
    {Ragdoll::EL_R, Ragdoll::HAND_R, false},  {Ragdoll::SH_L, Ragdoll::EL_L, false},    {Ragdoll::EL_L, Ragdoll::HAND_L, false},
    {Ragdoll::HIP_R, Ragdoll::KN_R, false},   {Ragdoll::KN_R, Ragdoll::FOOT_R, false},  {Ragdoll::HIP_L, Ragdoll::KN_L, false},
    {Ragdoll::KN_L, Ragdoll::FOOT_L, false},
    {Ragdoll::KN_R, Ragdoll::CHEST, true},    {Ragdoll::KN_L, Ragdoll::CHEST, true},    {Ragdoll::FOOT_R, Ragdoll::PELVIS, true},
    {Ragdoll::FOOT_L, Ragdoll::PELVIS, true}, {Ragdoll::HAND_R, Ragdoll::CHEST, true},  {Ragdoll::HAND_L, Ragdoll::CHEST, true},
};
constexpr int kLinkCount = (int)(sizeof(kLinks) / sizeof(kLinks[0]));
// Spessore di ogni giuntura (quanto resta sollevata da terra).
const float kRadius[Ragdoll::COUNT] = {0.16f, 0.19f, 0.14f, 0.13f, 0.08f, 0.06f, 0.13f, 0.08f, 0.06f, 0.11f, 0.09f, 0.07f, 0.11f, 0.09f, 0.07f};
}  // namespace

// ---------------------------------------------------------------- Stoffa

void Cloth::init(int columns, int lines, float top, float bottom, float length_) {
    cols = columns;
    rows = lines;
    topWidth = top;
    bottomWidth = bottom;
    height = length_;
    p.assign((size_t)cols * rows, Vec3());
    prev = p;
    ready = false;
}

void Cloth::step(const Vec3& left, const Vec3& right, const Vec3& back, const Vec3& wind, const Capsule* caps, int capCount,
                 const Mat4* torso, float floorY) {
    if (p.empty()) return;
    Vec3 mid = (left + right) * 0.5f;
    Vec3 side = normalize(right - left);
    float seg = height / (rows - 1);
    auto rowWidth = [&](int j) { return lerpf(topWidth, bottomWidth, (float)j / (rows - 1)); };
    auto pin = [&](int i) { return lerp3(left, right, (float)i / (cols - 1)); };
    // Prima volta o teletrasporto: stoffa distesa dietro le spalle.
    if (!ready || length(p[cols / 2] - pin(cols / 2)) > 1.5f || dot(side, facing) < 0.8f) {
        for (int j = 0; j < rows; j++)
            for (int i = 0; i < cols; i++) {
                float u = (float)i / (cols - 1) - 0.5f;
                p[(size_t)j * cols + i] = mid + side * (u * rowWidth(j)) + Vec3(0, -seg * j, 0) + back * (0.04f * j);
            }
        prev = p;
        ready = true;
    }
    facing = side;
    for (int j = 1; j < rows; j++)
        for (int i = 0; i < cols; i++) {
            size_t k = (size_t)j * cols + i;
            Vec3 v = (p[k] - prev[k]) * 0.975f;
            prev[k] = p[k];
            float gust = std::sin((float)k * 0.7f + p[k].x * 1.9f + p[k].z * 1.3f);
            p[k] += v + Vec3(0, -9.0f, 0) * (kDt * kDt) + wind * ((0.8f + 0.4f * gust) * kDt * kDt);
        }
    for (int i = 0; i < cols; i++) p[i] = prev[i] = pin(i);
    anchor = mid;

    Mat4 inv = torso ? inverse(*torso) : identity();
    for (int iter = 0; iter < 8; iter++) {
        for (int j = 0; j < rows; j++)
            for (int i = 0; i < cols; i++) {
                size_t k = (size_t)j * cols + i;
                bool pinned = j == 0;
                float w = rowWidth(j) / (cols - 1);
                if (i + 1 < cols) satisfy(p[k], p[k + 1], w, pinned, pinned);
                if (j + 1 < rows) satisfy(p[k], p[k + cols], seg, pinned, false);
                if (i + 1 < cols && j + 1 < rows) {
                    float d = std::sqrt(w * w + seg * seg);
                    satisfy(p[k], p[k + cols + 1], d, pinned, false);
                    satisfy(p[k + 1], p[k + cols], d, pinned, false);
                }
                if (iter < 3 && j + 2 < rows) satisfy(p[k], p[k + 2 * cols], seg * 2, pinned, false);
            }
        if (iter % 2 == 1)
            for (int j = 1; j < rows; j++)
                for (int i = 0; i < cols; i++) {
                    Vec3& q = p[(size_t)j * cols + i];
                    const Vec3 before = q;
                    for (int c = 0; c < capCount; c++) pushOut(q, caps[c]);
                    if (torso) {   // resta dietro la schiena
                        Vec3 l = transformPoint(q, inv);
                        if (l.z > -0.19f && l.y > -0.55f && l.y < 0.75f && std::fabs(l.x) < 0.40f) {
                            l.z = -0.19f;
                            q = transformPoint(l, *torso);
                        }
                    }
                    if (q.y < floorY + 0.03f) q.y = floorY + 0.03f;
                    prev[(size_t)j * cols + i] += (q - before) * 0.9f;   // chi viene spinto fuori non ne esce lanciato
                }
    }
    // E comunque nessun punto del telo corre piu di cosi.
    for (size_t k = cols; k < p.size(); k++) {
        const Vec3 v = p[k] - prev[k];
        const float l = length(v), most = 0.045f;
        if (l > most) prev[k] = p[k] - v * (most / l);
    }
}

void Cloth::build(MeshData& out, const Vec3& tint, MatId mat, const Vec3& offset, const Vec3* emblem, bool pisan) const {
    if (!ready) return;
    uint32_t base = (uint32_t)out.v.size();
    uint32_t col = packColor(tint);
    uint32_t m = (uint32_t)mat | ((uint32_t)mat << 8);
    for (int j = 0; j < rows; j++)
        for (int i = 0; i < cols; i++) {
            auto at = [&](int a, int b) {
                return p[(size_t)std::max(0, std::min(b, rows - 1)) * cols + std::max(0, std::min(a, cols - 1))];
            };
            Vec3 n = normalize(cross(at(i + 1, j) - at(i - 1, j), at(i, j + 1) - at(i, j - 1)));
            if (length(n) < 0.5f) n = {0, 0, 1};
            float u = (float)i / (cols - 1) - 0.5f, v = (float)j / (rows - 1);
            Vec3 tp(u * lerpf(topWidth, bottomWidth, v), -v * height, 0);
            out.v.push_back({at(i, j) + offset, n, col, tp, {0, 0, 1}, m});
        }
    for (int j = 0; j + 1 < rows; j++)
        for (int i = 0; i + 1 < cols; i++) {
            uint32_t a = base + j * cols + i, b = a + 1, c = a + cols, d = c + 1;
            out.i.insert(out.i.end(), {a, b, d, a, d, c});
        }
    if (!emblem) return;
    // La croce segue il telo: appena sopra, su tutte e due le facce.
    auto sample = [&](float u, float v) {
        const float x = saturate(u) * (cols - 1), y = saturate(v) * (rows - 1);
        const int i = std::min((int)x, cols - 2), j = std::min((int)y, rows - 2);
        const float fx = x - i, fy = y - j;
        return lerp3(lerp3(p[j * cols + i], p[j * cols + i + 1], fx), lerp3(p[(j + 1) * cols + i], p[(j + 1) * cols + i + 1], fx), fy);
    };
    const uint32_t ink = packColor(*emblem);
    // Un pezzo di stoffa cucito: 'map' porta (s, t) fra 0 e 1 nelle coordinate del mantello.
    auto patch = [&](int nu, int nv, auto&& map) {
        for (float face : {-1.0f, 1.0f}) {
            const uint32_t first = (uint32_t)out.v.size();
            for (int j = 0; j <= nv; j++)
                for (int i = 0; i <= nu; i++) {
                    float u = 0, v = 0;
                    map((float)i / nu, (float)j / nv, u, v);
                    const Vec3 at = sample(u, v);
                    const Vec3 n = normalize(cross(sample(u + 0.06f, v) - sample(u - 0.06f, v), sample(u, v + 0.06f) - sample(u, v - 0.06f)));
                    out.v.push_back({at + offset + n * (face * 0.012f), n * face, ink, {u - 0.5f, -v * height, 0}, {0, 0, 1}, m});
                }
            for (int j = 0; j < nv; j++)
                for (int i = 0; i < nu; i++) {
                    const uint32_t a = first + j * (nu + 1) + i, b = a + 1, c = a + nu + 1, d = c + 1;
                    out.i.insert(out.i.end(), {a, b, d, a, d, c});
                }
        }
    };
    const float notch = pisan ? 0.0f : 0.36f;
    for (int arm = 0; arm < 4; arm++)
        patch(8, 6, [&](float s, float t, float& u, float& v) {
            const float side = s * 2 - 1, reach = t * (1.0f - notch * (1.0f - std::fabs(side)) * t * t), sign = arm % 2 ? 1.0f : -1.0f;
            u = arm < 2 ? 0.5f + side * lerpf(0.035f, pisan ? 0.13f : 0.17f, t) : 0.5f + sign * reach * (pisan ? 0.30f : 0.36f);
            v = arm < 2 ? 0.40f + sign * reach * (pisan ? 0.20f : 0.24f) : 0.40f + side * lerpf(0.020f, pisan ? 0.080f : 0.105f, t);
        });
    if (!pisan) return;
    static const float balls[12][2] = {{0, -0.245f}, {0, 0.245f}, {-0.375f, 0}, {0.375f, 0}, {-0.17f, -0.215f}, {0.17f, -0.215f},
                                       {-0.17f, 0.215f}, {0.17f, 0.215f}, {-0.315f, -0.095f}, {-0.315f, 0.095f}, {0.315f, -0.095f}, {0.315f, 0.095f}};
    for (const auto& ball : balls)
        patch(10, 2, [&](float s, float t, float& u, float& v) {
            u = 0.5f + ball[0] + std::cos(s * TAU) * 0.042f * t;
            v = 0.40f + ball[1] + std::sin(s * TAU) * 0.024f * t;
        });
}
// ---------------------------------------------------------------- Corpi

void Ragdoll::start(const Skeleton& k, float actorScale, const Vec3& velocity) {
    scale = actorScale;
    active = true;
    auto at = [](const Mat4& m, float y) { return transformPoint({0, y, 0}, m); };
    p[PELVIS] = at(k.root, 0);
    p[CHEST] = at(k.torso, 0.45f);
    p[HEAD] = at(k.head, 0.14f);
    p[SH_R] = at(k.shR, 0);
    p[EL_R] = at(k.elR, 0);
    p[HAND_R] = at(k.handR, 0);
    p[SH_L] = at(k.shL, 0);
    p[EL_L] = at(k.elL, 0);
    p[HAND_L] = at(k.handL, 0);
    p[HIP_R] = at(k.hipR, 0);
    p[KN_R] = at(k.knR, 0);
    p[FOOT_R] = at(k.knR, -0.45f);
    p[HIP_L] = at(k.hipL, 0);
    p[KN_L] = at(k.knL, 0);
    p[FOOT_L] = at(k.knL, -0.45f);
    for (int i = 0; i < kLinkCount; i++) {
        float d = length(p[kLinks[i].a] - p[kLinks[i].b]);
        len[i] = kLinks[i].minOnly ? minf(d, 0.34f * scale) : d;
    }
    // La parte alta del corpo riceve più spinta: cade all'indietro invece di afflosciarsi.
    for (int i = 0; i < COUNT; i++) {
        float high = i == HEAD ? 1.5f : (i == CHEST || i == SH_R || i == SH_L ? 1.2f : (i == PELVIS || i == HIP_R || i == HIP_L ? 0.6f : 0.25f));
        prev[i] = p[i] - velocity * (high * kDt);
        last[i] = p[i];
    }
}

void Ragdoll::step(const World& world) {
    if (!active) return;
    for (int i = 0; i < COUNT; i++) {
        last[i] = p[i];
        Vec3 v = (p[i] - prev[i]) * 0.99f;
        prev[i] = p[i];
        p[i] += v + Vec3(0, -16.0f * kDt * kDt, 0);
    }
    for (int iter = 0; iter < 10; iter++) {
        for (int k = 0; k < kLinkCount; k++) {
            const Link& l = kLinks[k];
            if (l.minOnly && length(p[l.a] - p[l.b]) >= len[k]) continue;
            satisfy(p[l.a], p[l.b], len[k], false, false);
        }
        for (int i = 0; i < COUNT; i++) {
            float floor = world.ground(p[i].x, p[i].z) + kRadius[i] * scale;
            if (p[i].y < floor) {
                p[i].y = floor;
                // Attrito: a terra il corpo smette di scivolare.
                prev[i].x = lerpf(prev[i].x, p[i].x, 0.12f);
                prev[i].z = lerpf(prev[i].z, p[i].z, 0.12f);
            }
        }
    }
    for (int i = 0; i < COUNT; i++) world.collide(p[i], 0.1f);
}

Skeleton Ragdoll::skeleton(float sink, float blend) const {
    Vec3 q[COUNT];
    for (int i = 0; i < COUNT; i++) q[i] = lerp3(last[i], p[i], blend) - Vec3(0, sink, 0);
    float s = scale;
    Vec3 hips = q[HIP_R] - q[HIP_L], shoulders = q[SH_R] - q[SH_L], spine = q[CHEST] - q[PELVIS];
    Skeleton k;
    k.root = boneMat(q[PELVIS], spine, hips, s);
    k.torso = boneMat(q[PELVIS] + normalize(spine) * (0.03f * s), spine, shoulders, s);
    Vec3 neck = q[HEAD] - q[CHEST];
    k.head = boneMat(q[HEAD] - normalize(neck) * (0.14f * s), neck, shoulders, s);
    k.shR = boneMat(q[SH_R], q[SH_R] - q[EL_R], shoulders, s);
    k.elR = boneMat(q[EL_R], q[EL_R] - q[HAND_R], shoulders, s);
    k.shL = boneMat(q[SH_L], q[SH_L] - q[EL_L], shoulders, s);
    k.elL = boneMat(q[EL_L], q[EL_L] - q[HAND_L], shoulders, s);
    // Le mani (e quindi l'arma) si adagiano in piano.
    auto flat = [&](int hand, int elbow) {
        Vec3 f = q[hand] - q[elbow];
        f.y = 0;
        f = normalize(f);
        if (length(f) < 0.5f) f = {0, 0, 1};
        return boneMat(q[hand], {0, 1, 0}, cross(Vec3(0, 1, 0), f), s);
    };
    k.handR = flat(HAND_R, EL_R);
    k.handL = flat(HAND_L, EL_L);
    k.hipR = boneMat(q[HIP_R], q[HIP_R] - q[KN_R], hips, s);
    k.knR = boneMat(q[KN_R], q[KN_R] - q[FOOT_R], hips, s);
    k.hipL = boneMat(q[HIP_L], q[HIP_L] - q[KN_L], hips, s);
    k.knL = boneMat(q[KN_L], q[KN_L] - q[FOOT_L], hips, s);
    return k;
}
