// Le chiese e i monumenti dei Miracoli, costruiti sulle piante vere: arcate cieche, logge a colonnine,
// marmo a fasce, cupole. Le misure in altezza sono quelle reali, approssimate.
#include <algorithm>
#include "city.h"

namespace {

const Vec3 kMoWhite(0.92f, 0.89f, 0.83f), kMoGrey(0.47f, 0.48f, 0.53f), kMoShade(0.62f, 0.58f, 0.52f);
const Vec3 kMoLead(0.46f, 0.49f, 0.54f), kMoBronze(0.22f, 0.17f, 0.11f), kMoDark(0.035f, 0.032f, 0.030f);
const Vec3 kMoGold(0.86f, 0.68f, 0.30f), kMoTile(0.86f, 0.68f, 0.58f), kMoBrick(0.98f, 0.90f, 0.84f);

// Un lato di muro da a verso b, visto da fuori (per un anello antiorario la normale guarda all'esterno).
struct Face {
    P2 a, b, dir, n;
    float len;
    Vec3 at(float u, float y, float out = 0) const { return (a + dir * u + n * out).at(y); }
    Vec3 along() const { return {dir.x, 0, dir.z}; }
    Vec3 normal() const { return {n.x, 0, n.z}; }
    float yaw() const { return std::atan2(-dir.z, dir.x); }   // blocchi con la X lungo il muro
};

Face face(const P2& a, const P2& b) {
    Face f;
    f.a = a;
    f.b = b;
    f.len = len2(b - a);
    f.dir = norm2(b - a);
    f.n = {f.dir.z, -f.dir.x};
    return f;
}

void panel(CityBuilder& b, const Face& f, float u0, float u1, float y0, float y1, const Vec3& tint, int mat, float out = 0) {
    if (u1 - u0 < 0.01f || y1 - y0 < 0.01f) return;
    b.quad(f.at(u0, y0, out), f.at(u1, y0, out), f.at(u1, y1, out), f.at(u0, y1, out), f.normal(), tint, mat);
}

#include "sketch.inl"

// I lumini della Luminara, a filo dei cornicioni: solo luce propria, nessuna lampada vera.
void lume(CityBuilder& b, const Vec3& p, float size = 0.12f) {
    b.put(MESH_BOX, p, {size, size * 1.4f, size}, b.shade({0.92f, 0.50f, 0.15f}, 0.12f), MAT_PLAIN, 0, 0, 0, LOD_ALL, L_LUMINI);
}

void lumeRow(CityBuilder& b, const Vec3& from, const Vec3& to, float step = 0.55f, float size = 0.12f) {
    const int n = std::max(1, (int)(length(to - from) / step));
    for (int i = 0; i <= n; i++) lume(b, from + (to - from) * ((float)i / n), size);
}

void lumeArch(CityBuilder& b, const Vec3& c, const Vec3& along, float rx, float ry, int n, float size) {
    for (int k = 0; k <= n; k++) lume(b, c + along * (std::cos(PI * k / n) * rx) + Vec3(0, std::sin(PI * k / n) * ry, 0), size);
}

void cavStatue(CityBuilder& b, const Vec3& p, float k, float yaw, const Vec3& tint = Vec3(0.93f, 0.91f, 0.86f));   // cavalieri.inl

// Bifora: due lancette con la vetrata a riquadri, accesa da dentro, la colonnina in mezzo e l'oculo sotto l'arco.
void bifora(CityBuilder& b, const Face& f, float u, float y, float wide, float tall, float out = 0.06f) {
    const Sketch s{b, f};
    const float half = wide * 0.5f, light = wide * 0.25f, spring = y + tall - half;
    s.rect(u - half, y, u + half, spring, kMoDark, out, MAT_PLAIN);
    s.oval(u, spring, half, half, kMoDark, out + 0.001f, 16, MAT_PLAIN);
    // Vetri piccoli, quasi tutti d'ambra, con qualche tassello blu o vinaccia: la chiesa e illuminata da dentro.
    const Vec3 amber(0.150f, 0.082f, 0.022f), honey(0.205f, 0.130f, 0.045f), wine(0.085f, 0.020f, 0.016f), night(0.022f, 0.034f, 0.085f);
    auto lit = [&](float u0, float y0, float u1, float y1, const Vec3& c) {
        b.quad(f.at(u0, y0, out + 0.012f), f.at(u1, y0, out + 0.012f), f.at(u1, y1, out + 0.012f), f.at(u0, y1, out + 0.012f), f.normal(), c,
               MAT_PLAIN, LOD_ALL, L_LUMINI);
    };
    const int first = (int)std::fabs(u * 1.7f + y);
    const float low = y + 0.12f, high = spring - light * 0.6f;
    const int rows = std::max(4, (int)((high - low) / 0.26f));
    const float step = (high - low) / rows, pane = light * 0.58f;
    for (int side = 0; side < 2; side++) {
        const float c = u + (side ? light : -light);
        for (int k = 0; k < rows; k++)
            for (int col = 0; col < 2; col++) {
                const int pick = (first + k * 3 + col * 5 + side * 2) % 9;
                const float x0 = c - pane + col * pane + 0.012f;
                lit(x0, low + k * step, x0 + pane - 0.024f, low + (k + 1) * step - 0.028f, pick == 2 ? wine : pick == 6 ? night : pick % 2 ? amber : honey);
            }
        b.arch(f.at(c, high, out + 0.04f), f.along(), light * 0.78f, light * 0.95f, 0.08f, 0.10f, kMoWhite, kMoWhite, MAT_MARBLE, 7);
    }
    const float eye = half * 0.22f, ey = spring + half * 0.40f;
    lit(u - eye, ey - eye * 0.6f, u + eye, ey + eye * 0.6f, honey);
    lit(u - eye * 0.6f, ey - eye, u + eye * 0.6f, ey + eye, honey);
    b.column(f.at(u, y, out + 0.07f), high - y, 0.065f, kMoWhite, MAT_MARBLE, LOD_ALL, 8);
    for (float side : {-1.0f, 1.0f})
        b.block(f.at(u + side * (half + 0.07f), (y + spring) * 0.5f, out + 0.04f), {0.14f, spring - y, 0.16f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.02f);
    b.arch(f.at(u, spring, out + 0.02f), f.along(), half, half, 0.17f, 0.2f, kMoWhite, kMoGrey, MAT_MARBLE, 11);
    b.block(f.at(u, y - 0.08f, out + 0.07f), {wide + 0.36f, 0.16f, 0.24f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.03f);
}

// Marmo bianco con le fasce scure pisane.
void stripes(CityBuilder& b, const Face& f, float y0, float y1, float out = 0, float band = 1.3f) {
    for (float y = y0; y < y1 - 0.01f; y += band) {
        const float dark = minf(y + band - 0.22f, y1);
        panel(b, f, 0, f.len, y, dark, b.shade(kMoWhite, 0.035f), MAT_MARBLE, out);
        panel(b, f, 0, f.len, dark, minf(y + band, y1), kMoGrey, MAT_MARBLE, out);
    }
}

void cornice(CityBuilder& b, const Face& f, float y, float thick = 0.4f, float out = 0.16f) {
    b.block(f.at(f.len * 0.5f, y, out), {f.len + out * 2.0f, thick, 0.5f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.06f);
}

// Arcate cieche: lesene con capitello e un arco a tutto sesto per campata; losanghe nelle lunette.
void blindOrder(CityBuilder& b, const Face& f, float y0, float y1, float bay, bool lozenge = true) {
    const int n = std::max(1, (int)(f.len / bay + 0.5f));
    const float w = f.len / n, rx = w * 0.5f - 0.2f;
    if (rx < 0.35f) return;
    const float ry = minf(rx, (y1 - y0) * 0.35f), spring = y1 - ry - 0.45f;
    for (int i = 0; i <= n; i++) {
        const float u = clampf(i * w, 0.22f, f.len - 0.22f);
        b.block(f.at(u, (y0 + spring) * 0.5f, 0.12f), {0.40f, spring - y0, 0.30f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.07f);
        b.block(f.at(u, spring + 0.08f, 0.16f), {0.62f, 0.26f, 0.42f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.05f);
        b.block(f.at(u, y0 + 0.14f, 0.16f), {0.58f, 0.28f, 0.40f}, kMoShade, MAT_MARBLE, f.yaw(), 0.05f);
    }
    for (int i = 0; i < n; i++) {
        const float uc = (i + 0.5f) * w;
        b.arch(f.at(uc, spring + 0.2f, 0.1f), f.along(), rx, ry, 0.20f, 0.26f, kMoWhite, kMoShade, MAT_MARBLE, 9);
        if (lozenge && ry > 0.9f) {
            const float s = minf(0.75f, rx * 0.36f);
            const Vec3 c = f.at(uc, spring + 0.2f + ry * 0.45f, 0.03f), r = f.along() * s, up(0, s, 0);
            b.quad(c - r, c - up, c + r, c + up, f.normal(), kMoGrey, MAT_MARBLE);
            b.quad(c - r * 0.45f + f.normal() * 0.02f, c - up * 0.45f + f.normal() * 0.02f, c + r * 0.45f + f.normal() * 0.02f,
                   c + up * 0.45f + f.normal() * 0.02f, f.normal(), {0.55f, 0.24f, 0.18f}, MAT_MARBLE);
        }
    }
}

// Loggia: colonnine e archetti davanti a un muro arretrato.
void loggia(CityBuilder& b, const Face& f, float u0, float u1, float y0, float y1, float spacing = 1.55f, float frieze = 0,
            const Vec3& back = kMoShade) {
    const int n = std::max(1, (int)((u1 - u0) / spacing + 0.5f));
    const float w = (u1 - u0) / n, rx = w * 0.5f - 0.09f;
    const float height = y1 - y0, ry = minf(rx, height * 0.22f), spring = height - ry - 0.55f - frieze;
    panel(b, f, u0, u1, y0, y1, back, MAT_MARBLE, -0.85f);
    b.quad(f.at(u0, y1 - 0.02f, -0.85f), f.at(u1, y1 - 0.02f, -0.85f), f.at(u1, y1 - 0.02f, 0.1f), f.at(u0, y1 - 0.02f, 0.1f), {0, -1, 0},
           kMoShade, MAT_MARBLE);
    b.quad(f.at(u0, y0 + 0.01f, -0.85f), f.at(u1, y0 + 0.01f, -0.85f), f.at(u1, y0 + 0.01f, 0.1f), f.at(u0, y0 + 0.01f, 0.1f), {0, 1, 0},
           kMoWhite, MAT_MARBLE);
    for (int i = 0; i <= n; i++) b.column(f.at(u0 + i * w, y0, -0.05f), spring, 0.13f, kMoWhite, MAT_MARBLE, LOD_ALL, 8);
    for (int i = 0; i < n; i++) {
        const float uc = u0 + (i + 0.5f) * w;
        b.arch(f.at(uc, y0 + spring, -0.02f), f.along(), rx, ry, 0.13f, 0.28f, kMoWhite, kMoWhite, MAT_MARBLE, 7);
    }
    panel(b, f, u0, u1, y0 + spring + ry + 0.1f, y1, kMoWhite, MAT_MARBLE, 0.02f);
    // I pennacchi fra un archetto e l'altro, ognuno col suo tondo colorato.
    const Sketch s{b, f};
    const float top = y0 + spring + ry + 0.12f, from_ = y0 + spring + 0.04f;
    for (int i = 0; i <= n; i++) {
        const float u = u0 + i * w, a = maxf(u0, u - w * 0.46f), c = minf(u1, u + w * 0.46f);
        s.quad(maxf(u0, u - 0.07f), from_, minf(u1, u + 0.07f), from_, c, top, a, top, kMoWhite, 0.03f, MAT_MARBLE);
        if (i == 0 || i == n) continue;
        const float r = minf(0.2f, (top - from_) * 0.2f);
        const Vec3 inlay = i % 3 == 0 ? Vec3(0.58f, 0.20f, 0.14f) : i % 3 == 1 ? Vec3(0.20f, 0.34f, 0.28f) : Vec3(0.70f, 0.52f, 0.20f);
        s.oval(u, top - r * 2.0f, r * 1.45f, r * 1.45f, kMoGrey, 0.036f, 12, MAT_MARBLE);
        s.oval(u, top - r * 2.0f, r, r, inlay, 0.044f, 12, MAT_MARBLE);
    }
    if (frieze <= 0) return;
    // Il fregio: fondo grigio, losanghe rosse e tondi verdi col bordo chiaro.
    const float lo = top + 0.06f, hi = y1 - 0.08f, mid = (lo + hi) * 0.5f, half = (hi - lo) * 0.5f;
    s.rect(u0, lo, u1, hi, {0.30f, 0.31f, 0.36f}, 0.035f, MAT_MARBLE);
    const int pieces = std::max(1, (int)((u1 - u0) / (half * 2.5f)));
    for (int i = 0; i < pieces; i++) {
        const float u = u0 + (u1 - u0) * (i + 0.5f) / pieces;
        if (i % 2) {
            s.oval(u, mid, half * 0.92f, half * 0.92f, kMoWhite, 0.042f, 14, MAT_MARBLE);
            s.oval(u, mid, half * 0.66f, half * 0.66f, {0.10f, 0.34f, 0.24f}, 0.050f, 14, MAT_MARBLE);
        } else {
            s.quad(u - half, mid, u, mid - half, u + half, mid, u, mid + half, kMoWhite, 0.042f, MAT_MARBLE);
            s.quad(u - half * 0.68f, mid, u, mid - half * 0.68f, u + half * 0.68f, mid, u, mid + half * 0.68f, {0.66f, 0.12f, 0.07f}, 0.050f, MAT_MARBLE);
        }
    }
}

// I lumini che seguono gli archetti di una loggia (stesse misure di loggia).
void loggiaLamps(CityBuilder& b, const Face& f, float u0, float u1, float y0, float y1, float spacing, float frieze) {
    const int n = std::max(1, (int)((u1 - u0) / spacing + 0.5f));
    const float w = (u1 - u0) / n, rx = w * 0.5f - 0.09f, ry = minf(rx, (y1 - y0) * 0.22f), spring = y1 - y0 - ry - 0.55f - frieze;
    for (int i = 0; i < n; i++) lumeArch(b, f.at(u0 + (i + 0.5f) * w, y0 + spring, 0.22f), f.along(), rx, ry, 6, 0.11f);
}

// Portale con la porta di bronzo, gli stipiti e la lunetta.
void portal(CityBuilder& b, const Face& f, float u, float wide, float tall) {
    const Vec3 along = f.along();
    b.quad(f.at(u - wide * 0.5f, 0, 0.14f), f.at(u + wide * 0.5f, 0, 0.14f), f.at(u + wide * 0.5f, tall, 0.14f),
           f.at(u - wide * 0.5f, tall, 0.14f), f.normal(), kMoBronze, MAT_GOLD);
    // Formelle della porta, ognuna con la cornice e la sua scena in rilievo.
    for (int row = 0; row < 4; row++)
        for (float s : {-0.25f, 0.25f}) {
            const float x = u + s * wide, y = tall * (0.14f + row * 0.235f), hw = wide * 0.19f, hh = tall * 0.095f;
            b.block(f.at(x, y, 0.16f), {hw * 2.0f, hh * 2.0f, 0.05f}, kMoBronze * 1.15f, MAT_GOLD, f.yaw(), 0.015f);
            for (float e : {-1.0f, 1.0f}) {
                b.block(f.at(x + e * hw, y, 0.19f), {0.05f, hh * 2.0f + 0.05f, 0.05f}, kMoBronze * 2.2f, MAT_GOLD, f.yaw(), 0.012f);
                b.block(f.at(x, y + e * hh, 0.19f), {hw * 2.0f, 0.05f, 0.05f}, kMoBronze * 2.2f, MAT_GOLD, f.yaw(), 0.012f);
            }
            for (int who = 0; who < 3; who++) {
                const float fx = x + (who - 1) * hw * 0.55f, fh = hh * (who == 1 ? 1.25f : 0.95f);
                b.block(f.at(fx, y - hh * 0.75f + fh * 0.5f, 0.20f), {hw * 0.34f, fh, 0.07f}, kMoBronze * 1.9f, MAT_GOLD, f.yaw(), 0.05f, 0, (who - 1) * 0.12f);
                b.put(MESH_SPHERE, f.at(fx, y - hh * 0.75f + fh + hh * 0.14f, 0.21f), {hw * 0.28f, hw * 0.28f, 0.10f}, kMoBronze * 2.3f, MAT_GOLD,
                      std::atan2(f.n.x, f.n.z));
            }
        }
    for (float s : {-1.0f, 1.0f})
        b.block(f.at(u + s * (wide * 0.5f + 0.22f), tall * 0.5f, 0.24f), {0.36f, tall, 0.34f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.06f);
    b.block(f.at(u, tall + 0.22f, 0.26f), {wide + 1.1f, 0.44f, 0.4f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.07f);
    b.arch(f.at(u, tall + 0.45f, 0.24f), along, wide * 0.5f, wide * 0.5f, 0.34f, 0.34f, kMoWhite, kMoGrey, MAT_MARBLE, 13);
    for (int k = 0; k < 10; k++) {   // il fondo della lunetta, con il mosaico dorato
        auto p = [&](int q) {
            const float a = PI * q / 10.0f;
            return f.at(u + std::cos(a) * wide * 0.5f, tall + 0.45f + std::sin(a) * wide * 0.5f, 0.12f);
        };
        b.quad(f.at(u, tall + 0.45f, 0.12f), p(k), p(k + 1), p(k + 1), f.normal(), kMoGold, MAT_GOLD);
    }
    // Sul fondo d'oro, tre figure in mosaico: la veste, il mantello, l'aureola.
    const Sketch s{b, f};
    const float r = wide * 0.5f, base = tall + 0.47f;
    for (int who = 0; who < 3; who++) {
        const float x = u + (who - 1) * r * 0.50f, h = r * (who == 1 ? 0.86f : 0.66f);
        const Vec3 robe = who == 1 ? Vec3(0.10f, 0.20f, 0.55f) : who == 0 ? Vec3(0.55f, 0.12f, 0.10f) : Vec3(0.16f, 0.40f, 0.26f);
        s.oval(x, base + h * 0.90f, h * 0.17f, h * 0.17f, {0.98f, 0.90f, 0.55f}, 0.13f, 14, MAT_GOLD);
        s.figure(x, base, h, who == 1 ? 1 : who, robe, kCavInk, 0.14f);
    }
}

// Finestra stretta ad arco, con la cornice.
void slot(CityBuilder& b, const Face& f, float u, float y, float wide, float tall, float out = 0.06f) {
    panel(b, f, u - wide * 0.5f, u + wide * 0.5f, y, y + tall, kMoDark, MAT_PLAIN, out);
    for (float s : {-1.0f, 1.0f})
        b.block(f.at(u + s * (wide * 0.5f + 0.07f), y + tall * 0.5f, out + 0.03f), {0.14f, tall, 0.14f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.02f);
    b.arch(f.at(u, y + tall, out), f.along(), wide * 0.5f, wide * 0.5f, 0.14f, 0.16f, kMoWhite, kMoGrey, MAT_MARBLE, 7);
    b.block(f.at(u, y - 0.07f, out + 0.05f), {wide + 0.34f, 0.14f, 0.2f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.02f);
}

// Rosone: due mezzi archi, il vetro e i raggi.
void rose(CityBuilder& b, const Face& f, float u, float y, float r) {
    const Vec3 c = f.at(u, y, 0.08f);
    for (int k = 0; k < 20; k++) {
        auto p = [&](int q) { return c + f.along() * (std::cos(TAU * q / 20) * r) + Vec3(0, std::sin(TAU * q / 20) * r, 0); };
        b.quad(c, p(k), p(k + 1), p(k + 1), f.normal(), {0.10f, 0.12f, 0.20f}, MAT_GLOSS);
    }
    for (float s : {1.0f, -1.0f}) b.arch(c, f.along(), r, r * s, r * 0.22f, 0.22f, kMoWhite, kMoWhite, MAT_MARBLE, 11);
    for (int k = 0; k < 8; k++)
        b.block(c + f.normal() * 0.05f, {r * 2.0f, 0.09f, 0.08f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.01f, 0, PI * k / 8.0f);
    b.put(MESH_SPHERE, c + f.normal() * 0.08f, {r * 0.34f, r * 0.34f, 0.2f}, kMoWhite, MAT_MARBLE);
}

// Frontone triangolare.
void gable(CityBuilder& b, const Face& f, float u0, float u1, float y0, float apex, const Vec3& tint, int mat, float out = 0) {
    const float um = (u0 + u1) * 0.5f;
    b.quad(f.at(u0, y0, out), f.at(u1, y0, out), f.at(um, apex, out), f.at(um, apex, out), f.normal(), tint, mat);
    for (float s : {0.0f, 1.0f}) {
        const float ue = s > 0 ? u1 : u0;
        const float du = um - ue, dy = apex - y0, l = std::sqrt(du * du + dy * dy);
        b.block(f.at((ue + um) * 0.5f, (y0 + apex) * 0.5f, out + 0.1f), {l + 0.2f, 0.28f, 0.42f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.05f, 0,
                std::atan2(dy, du));
    }
}

// Pinnacolo: un dado e la guglia a quattro falde.
void pinnacle(CityBuilder& b, const Vec3& p, float w, float h) {
    b.block(p + Vec3(0, h * 0.18f, 0), {w, h * 0.36f, w}, kMoWhite, MAT_MARBLE, 0, 0.04f);
    const float s = w * 0.55f, y = p.y + h * 0.36f;
    const Vec3 tip(p.x, p.y + h, p.z);
    const Vec3 c[8] = {{p.x - s, y, p.z - s}, {p.x + s, y, p.z - s}, {p.x + s, y, p.z + s}, {p.x - s, y, p.z + s}, tip, tip, tip, tip};
    b.hexa(c, kMoWhite, MAT_MARBLE);
    b.put(MESH_SPHERE, tip, {w * 0.35f, w * 0.35f, w * 0.35f}, kMoWhite, MAT_MARBLE);
}

// Tetto a due falde fra due punti del colmo, largo 'half' per parte, coi timpani alle testate.
void pitched(CityBuilder& b, const P2& from, const P2& to, float half, float eave, float ridge, const Vec3& tint, int mat,
             bool ends = true) {
    const P2 d = norm2(to - from), s(d.z * half, -d.x * half);
    for (float side : {-1.0f, 1.0f}) {
        const Vec3 p0 = (from + s * side).at(eave), p1 = (to + s * side).at(eave), p2 = to.at(ridge), p3 = from.at(ridge);
        Vec3 n = normalize(cross(p1 - p0, p3 - p0));
        if (n.y < 0) n = -n;
        b.quad(p0, p1, p2, p3, n, tint, mat);
    }
    if (!ends) return;
    b.quad((from - s).at(eave), (from + s).at(eave), from.at(ridge), from.at(ridge), {-d.x, 0, -d.z}, kMoWhite, MAT_MARBLE);
    b.quad((to - s).at(eave), (to + s).at(eave), to.at(ridge), to.at(ridge), {d.x, 0, d.z}, kMoWhite, MAT_MARBLE);
}

// Falda singola (tetto delle navatelle): dal muro basso al muro alto.
void leanTo(CityBuilder& b, const P2& a, const P2& c, const P2& in, float low, float high, const Vec3& tint, int mat) {
    const Vec3 p0 = a.at(low), p1 = c.at(low), p2 = (c + in).at(high), p3 = (a + in).at(high);
    Vec3 n = normalize(cross(p1 - p0, p3 - p0));
    if (n.y < 0) n = -n;
    b.quad(p0, p1, p2, p3, n, tint, mat);
}

// Cupola ellittica, leggermente rialzata.
void dome(CityBuilder& b, const Vec3& c, float rx, float rz, float h, const Vec3& tint, int mat, float a0 = 0, float a1 = TAU) {
    MeshData m;
    const uint32_t white = packColor({1, 1, 1});
    const int around = 28, up = 10;
    for (int j = 0; j <= up; j++)
        for (int i = 0; i <= around; i++) {
            const float a = a0 + (a1 - a0) * i / around, phi = PI * 0.5f * j / up;
            const Vec3 p(std::cos(a) * std::cos(phi) * rx, std::sin(phi) * h, std::sin(a) * std::cos(phi) * rz);
            const Vec3 n = normalize(Vec3(p.x / (rx * rx), p.y / (h * h), p.z / (rz * rz)));
            m.v.push_back({p, n, white, p, n, 0});
        }
    for (int j = 0; j < up; j++)
        for (int i = 0; i < around; i++) {
            const uint32_t k = (uint32_t)(j * (around + 1) + i), r = around + 1;
            for (uint32_t id : {k, k + 1, k + r + 1, k, k + r + 1, k + r}) m.i.push_back(id);
        }
    b.emit(m, {1, 1, 1}, translation(c), tint, mat);
}

// Fascia cilindrica a bande, per il Battistero.
void ringWall(CityBuilder& b, const Vec3& c, float r, float y0, float y1, float band = 1.3f) {
    for (float y = y0; y < y1 - 0.01f; y += band) {
        const float dark = minf(y + band - 0.22f, y1);
        b.revolve(c, {{r, y}, {r, dark}}, 60, b.shade(kMoWhite, 0.035f), MAT_MARBLE);
        if (dark < y1) b.revolve(c, {{r, dark}, {r, minf(y + band, y1)}}, 60, kMoGrey, MAT_MARBLE);
    }
}

void ringLedge(CityBuilder& b, const Vec3& c, float r, float y, float thick = 0.4f) {
    b.put(MESH_CYL, c + Vec3(0, y, 0), {r * 2.0f, thick, r * 2.0f}, kMoWhite, MAT_MARBLE);
}

// Muri che fermano il passo lungo tutta la pianta.
void solidRing(CityBuilder& b, const std::vector<P2>& ring, float height) {
    for (size_t i = 0; i < ring.size(); i++) b.solidLine(ring[i], ring[(i + 1) % ring.size()], height);
}

// ---------------------------------------------------------------- Duomo

void cathedral(CityBuilder& b, const MapBuilding& m) {
    b.place({-480.0f, 810.0f});
    const float H = 17.0f, west = m.lo.x, mid = 810.0f;
    for (size_t i = 0; i < m.ring.size(); i++) {
        const Face f = face(m.ring[i], m.ring[(i + 1) % m.ring.size()]);
        if (f.a.x < west + 0.6f && f.b.x < west + 0.6f) continue;   // la facciata si fa a parte
        stripes(b, f, -0.1f, H);
        if (f.len > 3.0f) {
            blindOrder(b, f, 0.0f, 9.6f, 4.3f);
            blindOrder(b, f, 10.0f, 15.9f, 4.3f, false);
            const int n = std::max(1, (int)(f.len / 4.3f + 0.5f));
            for (int k = 0; k < n; k++) bifora(b, f, (k + 0.5f) * f.len / n, 10.7f, 1.25f, 2.7f, 0.1f);
        } else {
            b.block(f.at(0, H * 0.5f, 0.1f), {0.36f, H, 0.36f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.06f);
        }
        cornice(b, f, 9.8f, 0.3f);
        cornice(b, f, H, 0.5f, 0.25f);
        lumeRow(b, f.at(0.1f, H + 0.36f, 0.55f), f.at(f.len - 0.1f, H + 0.36f, 0.55f), 0.7f);
    }
    b.floor(m.ring, m.holes, H - 0.05f, kMoLead, MAT_PLASTER);
    solidRing(b, m.ring, H);

    // Navata centrale rialzata, con le finestre alte.
    auto raised = [&](const P2& from, const P2& to, float half, float top, float ridge) {
        const P2 d = norm2(to - from), s(d.z * half, -d.x * half);
        for (float side : {-1.0f, 1.0f}) {
            const Face f = side > 0 ? face(from + s, to + s) : face(to - s, from - s);
            stripes(b, f, H, top);
            const int n = std::max(1, (int)(f.len / 4.2f + 0.5f));
            for (int k = 0; k < n; k++) bifora(b, f, (k + 0.5f) * f.len / n, H + 3.3f, 1.3f, 3.2f, 0.08f);
            cornice(b, f, top, 0.45f, 0.22f);
            lumeRow(b, f.at(0.1f, top + 0.34f, 0.5f), f.at(f.len - 0.1f, top + 0.34f, 0.5f), 0.7f);
        }
        pitched(b, from, to, half + 0.5f, top + 0.15f, ridge, kMoLead, MAT_PLASTER);
    };
    raised({west + 0.3f, mid}, {-472.0f, mid}, 8.0f, 27.0f, 32.0f);
    raised({-458.0f, mid}, {-437.0f, mid}, 7.0f, 25.0f, 29.5f);
    raised({-465.0f, 778.0f}, {-465.0f, 801.0f}, 6.0f, 23.0f, 27.0f);
    raised({-465.0f, 819.0f}, {-465.0f, 841.0f}, 6.0f, 23.0f, 27.0f);
    // Le falde delle navatelle contro la navata.
    leanTo(b, {west + 0.3f, mid - 17.8f}, {-477.0f, mid - 17.8f}, {0, 9.8f}, H + 0.15f, H + 4.2f, kMoLead, MAT_PLASTER);
    leanTo(b, {-477.0f, mid + 17.8f}, {west + 0.3f, mid + 17.8f}, {0, -9.8f}, H + 0.15f, H + 4.2f, kMoLead, MAT_PLASTER);
    // Il catino dell'abside.
    dome(b, {-437.0f, H, mid}, 7.0f, 8.0f, 6.0f, kMoLead, MAT_PLASTER, -PI * 0.5f, PI * 0.5f);

    // La cupola ellittica sulla crociera, col suo tamburo.
    const Vec3 c(-465.0f, 0, mid);
    for (int i = 0; i < 16; i++) {
        auto at_ = [&](int q) { return P2(c.x + std::cos(TAU * q / 16) * 9.6f, c.z + std::sin(TAU * q / 16) * 7.8f); };
        const Face f = face(at_(i), at_(i + 1));
        stripes(b, f, 26.0f, 31.6f);
        bifora(b, f, f.len * 0.5f, 27.6f, 1.3f, 3.0f, 0.08f);
        cornice(b, f, 31.8f, 0.5f, 0.2f);
        lumeRow(b, f.at(0, 32.2f, 0.45f), f.at(f.len, 32.2f, 0.45f), 0.5f);
        pinnacle(b, f.at(0, 32.0f, 0.2f), 0.55f, 3.6f);
        // La loggetta gotica ai piedi della cupola: colonnine, archetti e le piccole cuspidi.
        for (int k = 0; k < 3; k++) {
            const float u = k * f.len / 3.0f, um = u + f.len / 6.0f;
            b.column(f.at(u, 32.05f, 0.12f), 1.9f, 0.10f, kMoWhite, MAT_MARBLE, LOD_ALL, 8);
            b.arch(f.at(um, 33.75f, 0.12f), f.along(), f.len / 6.0f - 0.05f, 0.5f, 0.12f, 0.2f, kMoWhite, kMoWhite, MAT_MARBLE, 7);
            gable(b, f, u + 0.06f, u + f.len / 3.0f - 0.06f, 34.3f, 35.3f, kMoWhite, MAT_MARBLE, 0.1f);
        }
    }
    dome(b, c + Vec3(0, 31.9f, 0), 9.4f, 7.6f, 12.5f, kMoLead, MAT_PLASTER);
    b.put(MESH_CYL, c + Vec3(0, 45.4f, 0), {2.6f, 2.6f, 2.6f}, kMoWhite, MAT_MARBLE);
    dome(b, c + Vec3(0, 46.7f, 0), 1.4f, 1.4f, 1.6f, kMoLead, MAT_PLASTER);
    b.put(MESH_SPHERE, c + Vec3(0, 48.9f, 0), {1.0f, 1.0f, 1.0f}, kMoGold, MAT_GOLD);

    // La facciata: arcate cieche e tre portali, quattro ordini di logge, il frontone.
    const Face f = face({west, mid + 18.0f}, {west, mid - 18.0f});
    b.solidLine(f.a, f.b, H);
    stripes(b, f, -0.1f, 11.0f);
    blindOrder(b, f, 0.0f, 10.8f, f.len / 7.0f);
    for (int k : {1, 3, 5}) portal(b, f, (k + 0.5f) * f.len / 7.0f, k == 3 ? 3.4f : 2.6f, k == 3 ? 6.0f : 4.8f);
    cornice(b, f, 11.1f, 0.55f, 0.3f);
    auto part = [&](float u0, float u1) { return face(P2(f.at(u0, 0)), P2(f.at(u1, 0))); };
    const Vec3 deep(0.20f, 0.18f, 0.19f);   // il fondo scuro delle logge, perche le colonnine stacchino
    // I lumini lungo i sette archi del pianterreno (stesse misure di blindOrder).
    {
        const float w = f.len / 7.0f, rx = w * 0.5f - 0.2f, ry = minf(rx, 10.8f * 0.35f), spring = 10.8f - ry - 0.45f;
        for (int i = 0; i < 7; i++) lumeArch(b, f.at((i + 0.5f) * w, spring + 0.2f, 0.42f), f.along(), rx + 0.04f, ry + 0.04f, 22, 0.15f);
    }
    loggia(b, f, 0.1f, f.len - 0.1f, 11.4f, 16.4f, 1.55f, 0.55f, deep);
    loggiaLamps(b, f, 0.1f, f.len - 0.1f, 11.4f, 16.4f, 1.55f, 0.55f);
    cornice(b, f, 16.6f, 0.45f, 0.26f);
    // Sopra le navatelle: i mezzi frontoni, con la loro loggia al centro.
    loggia(b, f, 9.2f, f.len - 9.2f, 16.8f, 21.8f, 1.55f, 0.55f, deep);
    loggiaLamps(b, f, 9.2f, f.len - 9.2f, 16.8f, 21.8f, 1.55f, 0.55f);
    for (float side : {0.0f, 1.0f}) {
        const float u0 = side > 0 ? f.len - 9.2f : 0.1f, u1 = side > 0 ? f.len - 0.1f : 9.2f;
        const float high = side > 0 ? u0 : u1, low = side > 0 ? u1 : u0;
        b.quad(f.at(low, 16.8f), f.at(high, 16.8f), f.at(high, 21.6f), f.at(low, 17.6f), f.normal(), kMoWhite, MAT_MARBLE);
        const float du = high - low;
        b.block(f.at((low + high) * 0.5f, 19.6f, 0.1f), {std::sqrt(du * du + 16.0f) + 0.2f, 0.34f, 0.5f}, kMoWhite, MAT_MARBLE, f.yaw(),
                0.06f, 0, std::atan2(4.0f, du));
        rose(b, f, (low + 2.0f * high) / 3.0f, 18.2f, 0.9f);
        b.block(f.at(low, 17.9f, 0.1f), {0.9f, 1.2f, 0.9f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.06f);
        cavStatue(b, f.at(low, 18.5f, 0.1f), 1.7f, f.yaw());
        lumeRow(b, f.at(low, 17.85f, 0.45f), f.at(high, 21.85f, 0.45f), 0.5f, 0.16f);
        // Le tarsie nel mezzo frontone.
        const Sketch s{b, f};
        for (int k = 0; k < 3; k++) {
            const float u = low + (high - low) * (0.34f + 0.24f * k), y = 17.25f + 0.55f * k;
            if (k == 2) continue;   // li c'e il rosone
            s.oval(u, y, 0.42f, 0.42f, kMoGrey, 0.03f, 14, MAT_MARBLE);
            s.oval(u, y, 0.28f, 0.28f, k ? Vec3(0.10f, 0.34f, 0.24f) : Vec3(0.66f, 0.12f, 0.07f), 0.04f, 14, MAT_MARBLE);
        }
    }
    // I cornicioni della facciata tracciati dai lumini.
    for (float y : {11.5f, 16.95f}) lumeRow(b, f.at(0.0f, y, 0.62f), f.at(f.len, y, 0.62f), 0.55f, 0.16f);
    const Face nave = part(9.2f, f.len - 9.2f);
    for (float u : {0.0f, nave.len}) cavStatue(b, nave.at(u, 22.25f, 0.2f), 1.7f, f.yaw());
    lumeRow(b, nave.at(0, 22.34f, 0.58f), nave.at(nave.len, 22.34f, 0.58f), 0.55f, 0.16f);
    lumeRow(b, nave.at(0, 27.34f, 0.58f), nave.at(nave.len, 27.34f, 0.58f), 0.55f, 0.16f);
    cornice(b, nave, 22.0f, 0.45f, 0.26f);
    loggia(b, nave, 0.1f, nave.len - 0.1f, 22.2f, 26.8f, 1.55f, 0.5f, deep);
    loggiaLamps(b, nave, 0.1f, nave.len - 0.1f, 22.2f, 26.8f, 1.55f, 0.5f);
    cornice(b, nave, 27.0f, 0.45f, 0.26f);
    const Face crown = part(10.4f, f.len - 10.4f);
    loggia(b, crown, 0.1f, crown.len - 0.1f, 27.2f, 30.0f, 1.4f, 0, deep);
    loggiaLamps(b, crown, 0.1f, crown.len - 0.1f, 27.2f, 30.0f, 1.4f, 0);
    cornice(b, crown, 30.2f, 0.4f, 0.24f);
    gable(b, crown, 0, crown.len, 30.3f, 34.4f, kMoWhite, MAT_MARBLE);
    rose(b, crown, crown.len * 0.5f, 31.8f, 0.85f);
    for (float u : {0.0f, crown.len}) cavStatue(b, crown.at(u, 30.45f, 0.1f), 1.8f, f.yaw());
    lumeRow(b, crown.at(0, 30.55f, 0.55f), crown.at(crown.len, 30.55f, 0.55f), 0.5f, 0.16f);
    for (float u : {0.0f, crown.len}) lumeRow(b, crown.at(u, 30.55f, 0.55f), crown.at(crown.len * 0.5f, 34.65f, 0.55f), 0.5f, 0.16f);
    // La Madonna in cima al frontone.
    cavStatue(b, crown.at(crown.len * 0.5f, 34.5f, 0.1f), 2.2f, f.yaw());
    // Il portale maggiore: due colonne per parte e la cuspide sopra la lunetta.
    for (float side : {-1.0f, 1.0f})
        for (float off : {2.55f, 3.05f}) b.column(f.at(f.len * 0.5f + side * off, 0.0f, 0.62f), 6.5f, 0.17f, kMoWhite, MAT_MARBLE, LOD_ALL, 12);
    for (float side : {-1.0f, 1.0f})
        b.block(f.at(f.len * 0.5f + side * 2.8f, 6.75f, 0.45f), {1.1f, 0.5f, 0.8f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.07f);
    for (float side : {-1.0f, 1.0f}) cavStatue(b, f.at(f.len * 0.5f + side * 2.8f, 7.0f, 0.55f), 1.25f, f.yaw());
    b.light(f.at(f.len * 0.5f, 5.0f, 4.0f), {0.75f, 0.50f, 0.28f}, 16.0f);
}

// ---------------------------------------------------------------- Battistero

void baptistery(CityBuilder& b, const MapBuilding& m) {
    const P2 pc = m.center();
    const Vec3 c = pc.at(0);
    b.place(pc);
    const float R = 17.0f;
    ringLedge(b, c, R + 2.2f, 0.15f, 0.34f);
    ringLedge(b, c, R + 1.3f, 0.45f, 0.30f);
    ringWall(b, c, R, 0.3f, 13.4f);
    ringWall(b, c, R - 1.3f, 13.4f, 29.0f);
    auto facet = [&](int i, int n, float r) {
        const float a0 = TAU * i / n, a1 = TAU * (i + 1) / n;
        // In senso antiorario nel piano (x, z): la normale guarda fuori.
        return face({c.x + std::cos(a0) * r, c.z + std::sin(a0) * r}, {c.x + std::cos(a1) * r, c.z + std::sin(a1) * r});
    };
    for (int i = 0; i < 20; i++) {
        const Face f = facet(i, 20, R + 0.05f);
        const float spring = 9.6f, rx = f.len * 0.5f - 0.28f;
        b.column(f.at(0, 0.6f), spring - 0.6f, 0.34f, kMoWhite, MAT_MARBLE, LOD_ALL, 10);
        b.arch(f.at(f.len * 0.5f, spring + 0.1f, 0.0f), f.along(), rx, rx, 0.30f, 0.42f, kMoWhite, kMoGrey, MAT_MARBLE, 11);
        // La pianta delle facce e un poligono: porte e finestre vanno portate fuori dal muro tondo.
        if (i % 5 == 0) portal(b, facet(i, 20, R + 0.34f), f.len * 0.5f, 2.3f, 4.8f);
        else if (i % 5 == 2 || i % 5 == 3) bifora(b, f, f.len * 0.5f, 3.0f, 1.7f, 4.6f, 0.34f);
        const Face outer = facet(i, 20, R + 0.30f);   // il tondo intarsiato sotto ogni arco
        const Sketch s{b, outer};
        s.oval(outer.len * 0.5f, 10.55f, 0.74f, 0.74f, kMoGrey, 0.0f, 20, MAT_MARBLE);
        s.oval(outer.len * 0.5f, 10.55f, 0.56f, 0.56f, kMoWhite, 0.006f, 20, MAT_MARBLE);
        s.oval(outer.len * 0.5f, 10.55f, 0.40f, 0.40f, i % 2 ? Vec3(0.72f, 0.40f, 0.32f) : Vec3(0.32f, 0.46f, 0.40f), 0.012f, 20, MAT_MARBLE);
    }
    ringLedge(b, c, R + 0.55f, 13.45f, 0.5f);
    // Loggia a colonnine.
    for (int i = 0; i < 40; i++) {
        const Face f = facet(i, 40, R - 0.15f);
        const float ry = 0.85f;
        b.column(f.at(0, 13.7f), 4.6f, 0.17f, kMoWhite, MAT_MARBLE, LOD_ALL, 8);
        b.arch(f.at(f.len * 0.5f, 18.3f, -0.05f), f.along(), f.len * 0.5f - 0.14f, ry, 0.18f, 0.34f, kMoWhite, kMoGrey, MAT_MARBLE, 9);
        panel(b, f, 0, f.len, 19.35f, 20.3f, kMoWhite, MAT_MARBLE);
    }
    ringLedge(b, c, R + 0.45f, 20.45f, 0.4f);
    // Ordine gotico: ghimberghe e pinnacoli.
    for (int i = 0; i < 20; i++) {
        const Face f = facet(i, 20, R - 0.6f);
        const Face inner = facet(i, 20, R - 1.25f);
        slot(b, inner, inner.len * 0.3f, 22.2f, 0.55f, 2.4f, 0.28f);
        slot(b, inner, inner.len * 0.7f, 22.2f, 0.55f, 2.4f, 0.28f);
        cavStatue(b, f.at(f.len * 0.5f, 30.55f, 0.1f), 1.15f, f.yaw());
        gable(b, f, 0.35f, f.len - 0.35f, 25.4f, 30.6f, kMoWhite, MAT_MARBLE);
        rose(b, f, f.len * 0.5f, 27.1f, 0.55f);
        pinnacle(b, f.at(0, 20.6f, 0.2f), 0.6f, 9.4f);
    }
    ringLedge(b, c, R - 0.7f, 29.1f, 0.45f);
    // Tre corone di lumini, una per cornicione.
    for (const auto& ring : {std::make_pair(R + 0.75f, 13.9f), std::make_pair(R + 0.65f, 20.85f), std::make_pair(R - 0.45f, 29.55f)}) {
        const int n = (int)(TAU * ring.first / 0.65f);
        for (int i = 0; i < n; i++)
            lume(b, c + Vec3(std::cos(TAU * i / n) * ring.first, ring.second, std::sin(TAU * i / n) * ring.first), 0.13f);
    }
    // La cupola: meta coperta di coppi (verso il mare) e meta di piombo, poi il cupolino.
    dome(b, c + Vec3(0, 29.2f, 0), R - 1.4f, R - 1.4f, 17.5f, kMoTile, MAT_ROOF, PI * 0.5f, PI * 1.5f);
    dome(b, c + Vec3(0, 29.2f, 0), R - 1.4f, R - 1.4f, 17.5f, kMoLead, MAT_PLASTER, -PI * 0.5f, PI * 0.5f);
    for (int i = 0; i < 12; i++) {   // costoloni
        const float a = TAU * i / 12;
        for (int k = 0; k < 9; k++) {
            auto p = [&](int q) {
                const float phi = PI * 0.5f * q / 10.0f;
                return c + Vec3(std::cos(a) * std::cos(phi) * (R - 1.3f), 29.2f + std::sin(phi) * 17.55f, std::sin(a) * std::cos(phi) * (R - 1.3f));
            };
            const Vec3 d = p(k + 1) - p(k);
            b.put(MESH_CYL, (p(k) + p(k + 1)) * 0.5f, {0.32f, length(d) * 1.04f, 0.32f}, kMoWhite, MAT_MARBLE, -a + PI * 0.5f,
                  std::atan2(std::sqrt(d.x * d.x + d.z * d.z), d.y) * -1.0f);
        }
    }
    ringWall(b, c, 3.0f, 45.0f, 50.0f, 1.6f);
    dome(b, c + Vec3(0, 50.0f, 0), 3.2f, 3.2f, 3.0f, kMoLead, MAT_PLASTER);
    b.put(MESH_CYL, c + Vec3(0, 54.0f, 0), {0.6f, 2.2f, 0.6f}, kMoBronze, MAT_GOLD);
    b.put(MESH_SPHERE, c + Vec3(0, 55.4f, 0), {0.55f, 0.65f, 0.55f}, kMoBronze, MAT_GOLD);
    b.solidCircle(pc, R + 2.3f, 30.0f, true);   // fuori dai gradini
    b.light(c + Vec3(R + 5.0f, 6.0f, 0), {1.5f, 1.05f, 0.6f}, 20.0f);
}

// ---------------------------------------------------------------- Camposanto

void camposanto(CityBuilder& b, const MapBuilding& m) {
    b.place(m.center());
    const float H = 11.5f;
    int front = -1;
    float longest = 0;
    for (size_t i = 0; i < m.ring.size(); i++) {
        const Face f = face(m.ring[i], m.ring[(i + 1) % m.ring.size()]);
        if (f.n.z < -0.7f && f.len > longest) longest = f.len, front = (int)i;
    }
    for (size_t i = 0; i < m.ring.size(); i++) {
        const Face f = face(m.ring[i], m.ring[(i + 1) % m.ring.size()]);
        panel(b, f, 0, f.len, -0.1f, 0.9f, kMoShade, MAT_MARBLE, 0.1f);
        panel(b, f, 0, f.len, 0.9f, H, kMoWhite, MAT_MARBLE);
        cornice(b, f, 0.95f, 0.2f, 0.1f);
        if (f.len > 2.5f) {
            blindOrder(b, f, 1.0f, H - 0.3f, 3.1f, true);
            // Le testine scolpite sopra i capitelli, dove gli archi si appoggiano.
            const int n = std::max(1, (int)(f.len / 3.1f + 0.5f));
            const float w = f.len / n, ry = minf(w * 0.5f - 0.2f, (H - 1.3f) * 0.35f), spring = H - 0.3f - ry - 0.45f;
            for (int k = 1; k < n; k++) b.put(MESH_SPHERE, f.at(k * w, spring + 0.42f, 0.30f), {0.30f, 0.36f, 0.26f}, kMoShade, MAT_MARBLE);
        }
        cornice(b, f, H, 0.45f, 0.24f);
        lumeRow(b, f.at(0.1f, H + 0.34f, 0.5f), f.at(f.len - 0.1f, H + 0.34f, 0.5f), 0.75f);
    }
    solidRing(b, m.ring, H);
    // Lampade lungo il fronte verso il prato.
    for (float x = m.lo.x + 12.0f; x < m.hi.x; x += 24.0f) {
        const float z = 873.0f - (x + 610.0f) * 0.093f;
        b.light({x, 5.0f, z - 5.0f}, {1.4f, 1.0f, 0.62f}, 17.0f);
    }
    if (front >= 0) {
        const Face f = face(m.ring[front], m.ring[(front + 1) % m.ring.size()]);
        const int n = std::max(1, (int)(f.len / 3.1f + 0.5f));
        const float w = f.len / n;
        for (float where : {0.3f, 0.72f}) {
            const float u = ((int)(n * where) + 0.5f) * w;
            portal(b, f, u, 1.9f, 4.2f);
            if (where < 0.5f) continue;
            // Il tabernacolo gotico sopra la porta principale.
            const Face t = face(P2(f.at(u - 2.0f, 0, 0.35f)), P2(f.at(u + 2.0f, 0, 0.35f)));
            for (float x : {0.0f, 2.0f, 4.0f}) {
                b.column(t.at(x, H - 0.1f), 2.6f, 0.14f, kMoWhite, MAT_MARBLE, LOD_ALL, 8);
                pinnacle(b, t.at(x, H + 2.5f, 0), 0.34f, 1.9f);
            }
            gable(b, t, 0, 2.0f, H + 2.5f, H + 4.2f, kMoWhite, MAT_MARBLE);
            gable(b, t, 2.0f, 4.0f, H + 2.5f, H + 4.2f, kMoWhite, MAT_MARBLE);
            for (float x : {1.0f, 3.0f}) {
                b.put(MESH_CYL, t.at(x, H + 1.0f, -0.1f), {0.5f, 1.8f, 0.5f}, kMoWhite, MAT_MARBLE);
                b.put(MESH_SPHERE, t.at(x, H + 2.15f, -0.1f), {0.42f, 0.46f, 0.42f}, kMoWhite, MAT_MARBLE);
            }
        }
    }
    // Il tetto ad anello verso il chiostro, e il prato dentro.
    const std::vector<P2> inner = offsetRing(m.ring, -10.0f);
    if (inner.size() == m.ring.size()) {
        for (size_t i = 0; i < m.ring.size(); i++) {
            const size_t j = (i + 1) % m.ring.size();
            const Vec3 p0 = m.ring[i].at(H + 0.2f), p1 = m.ring[j].at(H + 0.2f), p2 = inner[j].at(H + 2.6f), p3 = inner[i].at(H + 2.6f);
            Vec3 n = normalize(cross(p1 - p0, p3 - p0));
            if (n.y < 0) n = -n;
            b.quad(p0, p1, p2, p3, n, kMoLead, MAT_PLASTER);
            b.wall(inner[i], inner[j], 0, H + 2.6f, face(inner[i], inner[j]).n * -1.0f, kMoWhite, MAT_MARBLE);
        }
        b.floor(inner, {}, 0.03f, {0.42f, 0.66f, 0.28f}, MAT_SOIL);
    } else {
        b.floor(m.ring, m.holes, H, kMoLead, MAT_PLASTER);
    }
}

// ---------------------------------------------------------------- Santa Maria della Spina

void spina(CityBuilder& b, const MapBuilding& m) {
    b.place(m.center());
    const float H = 9.0f;
    solidRing(b, m.ring, H);
    P2 ends[2];
    int found = 0;
    for (size_t i = 0; i < m.ring.size(); i++) {
        const Face f = face(m.ring[i], m.ring[(i + 1) % m.ring.size()]);
        stripes(b, f, -0.1f, H, 0, 0.8f);
        cornice(b, f, H, 0.4f, 0.22f);
        if (f.len > 12.0f) {   // i fianchi: arcate, finestre, edicole e guglie
            blindOrder(b, f, 0.0f, 7.4f, f.len / 5.0f, false);
            for (int k = 0; k < 5; k++) {
                const float u = (k + 0.5f) * f.len / 5.0f, hw = f.len / 11.0f;
                bifora(b, f, u, 1.9f, minf(1.5f, hw * 1.5f), 3.7f, 0.1f);
                gable(b, f, u - hw, u + hw, H + 0.2f, H + 2.7f, kMoWhite, MAT_MARBLE, 0.1f);
                rose(b, f, u, H + 1.1f, 0.44f);
                cavStatue(b, f.at(u, H + 2.7f, 0.2f), 0.62f, f.yaw());
                for (float side : {-1.0f, 1.0f}) lumeRow(b, f.at(u + side * hw, H + 0.45f, 0.5f), f.at(u, H + 2.85f, 0.5f), 0.34f);
            }
            // Fra una cuspide e l'altra l'edicola con la statua, coperta dal suo tettuccio e dalla guglia.
            for (int k = 0; k <= 5; k++) {
                const float u = clampf(k * f.len / 5.0f, 0.3f, f.len - 0.3f);
                for (float side : {-0.3f, 0.3f}) b.column(f.at(u + side, H + 0.2f, 0.48f), 1.5f, 0.055f, kMoWhite, MAT_MARBLE, LOD_ALL, 6);
                cavStatue(b, f.at(u, H + 0.3f, 0.36f), 0.72f, f.yaw());
                gable(b, f, u - 0.42f, u + 0.42f, H + 1.7f, H + 2.45f, kMoWhite, MAT_MARBLE, 0.5f);
                pinnacle(b, f.at(u, H + 1.9f, 0.3f), 0.42f, 2.9f);
            }
            lumeRow(b, f.at(0.1f, H + 0.3f, 0.62f), f.at(f.len - 0.1f, H + 0.3f, 0.62f), 0.36f);
            lumeRow(b, f.at(0.1f, 7.5f, 0.4f), f.at(f.len - 0.1f, 7.5f, 0.4f), 0.45f);
        } else {
            if (found < 2) ends[found++] = (f.a + f.b) * 0.5f;
            const bool front = f.n.x < 0;   // la facciata guarda a ponente
            const float third = f.len / 3.0f;
            if (front) {
                portal(b, f, f.len * 0.3f, 1.4f, 3.2f);
                portal(b, f, f.len * 0.7f, 1.4f, 3.2f);
            } else {
                for (int k = 0; k < 3; k++) slot(b, f, (k + 0.5f) * third, 2.4f, 0.8f, 3.0f);
            }
            for (int k = 0; k < 3; k++) {
                const float u0 = k * third + 0.15f, u1 = (k + 1) * third - 0.15f, apex = H + (k == 1 ? 4.6f : 3.4f);
                gable(b, f, u0, u1, H + 0.2f, apex, kMoWhite, MAT_MARBLE, 0.1f);
                rose(b, f, (k + 0.5f) * third, H + 1.4f, k == 1 ? 0.75f : 0.5f);
                cavStatue(b, f.at((u0 + u1) * 0.5f, apex, 0.2f), k == 1 ? 0.95f : 0.72f, f.yaw());
                for (float ue : {u0, u1}) lumeRow(b, f.at(ue, H + 0.45f, 0.5f), f.at((u0 + u1) * 0.5f, apex + 0.15f, 0.5f), 0.32f);
            }
            lumeRow(b, f.at(0.1f, H + 0.3f, 0.62f), f.at(f.len - 0.1f, H + 0.3f, 0.62f), 0.3f);
            if (front) {
                rose(b, f, f.len * 0.5f, 6.4f, 1.5f);
                // Le due statue nelle nicchie sopra le porte.
                for (float u : {f.len * 0.3f, f.len * 0.7f}) {
                    cavStatue(b, f.at(u, 5.3f, 0.3f), 0.9f, f.yaw());
                    gable(b, f, u - 0.6f, u + 0.6f, 7.0f, 8.0f, kMoWhite, MAT_MARBLE, 0.34f);
                }
            }
            for (int k = 0; k <= 3; k++)
                pinnacle(b, f.at(clampf(k * third, 0.25f, f.len - 0.25f), H + 0.2f, 0.2f), 0.52f, k == 1 || k == 2 ? 5.6f : 4.2f);
        }
    }
    if (found == 2) pitched(b, ends[0], ends[1], 4.3f, H + 0.2f, H + 4.4f, kMoLead, MAT_PLASTER);
}

// ---------------------------------------------------------------- Le altre chiese monumentali

// Corpo di chiesa: muri a lesene sui fianchi, la facciata (fra i punti dati) a parte.
void churchBody(CityBuilder& b, const MapBuilding& m, const Face& front, float H, const Vec3& tint, int mat, bool naveRoof = true) {
    b.place(m.center());
    solidRing(b, m.ring, H);
    for (size_t i = 0; i < m.ring.size(); i++) {
        const Face f = face(m.ring[i], m.ring[(i + 1) % m.ring.size()]);
        const float da = dot2(f.a - front.a, front.n), db = dot2(f.b - front.a, front.n);
        if (da > -5.0f && db > -5.0f) continue;   // sta sul filo della facciata: lo copre lei
        cornice(b, f, H, 0.4f, 0.2f);
        const int n = (int)(f.len / 5.0f);
        if (mat == MAT_MARBLE) {   // i fianchi di marmo: fasce, arcate cieche con le losanghe e bifore
            stripes(b, f, -0.1f, H);
            if (f.len > 3.0f) {
                blindOrder(b, f, 0.0f, H - 0.4f, 4.6f);
                const int bays = std::max(1, (int)(f.len / 4.6f + 0.5f));
                for (int k = 0; k < bays; k++) bifora(b, f, (k + 0.5f) * f.len / bays, H * 0.28f, 1.3f, H * 0.34f, 0.08f);
                lumeRow(b, f.at(0.1f, H + 0.32f, 0.46f), f.at(f.len - 0.1f, H + 0.32f, 0.46f), 0.6f);
            }
            continue;
        }
        panel(b, f, 0, f.len, -0.1f, H, tint, mat);
        for (int k = 0; k <= n && f.len > 3.0f; k++)
            b.block(f.at(clampf(k * f.len / maxf(1.0f, (float)n), 0.25f, f.len - 0.25f), H * 0.5f, 0.12f), {0.5f, H, 0.3f}, tint * 1.08f, mat,
                    f.yaw(), 0.05f);
        for (int k = 0; k < n; k++) slot(b, f, (k + 0.5f) * f.len / n, H * 0.42f, 0.8f, H * 0.28f);
    }
    b.floor(m.ring, m.holes, H - 0.05f, kMoTile * 0.85f, MAT_ROOF);
    // Il tetto a capanna dietro la facciata, lungo quanto la chiesa.
    float depth = 0;
    for (const P2& p : m.ring) depth = maxf(depth, -dot2(p - front.a, front.n));
    const P2 from = front.a + front.dir * (front.len * 0.5f) - front.n * 0.3f;
    if (naveRoof) pitched(b, from, from - front.n * (depth - 1.5f), front.len * 0.26f, H, H + 4.6f, kMoTile, MAT_ROOF);
}

// Facciata romanico-pisana: arcate cieche, portali, ordini di loggette e frontone.
void pisanFront(CityBuilder& b, const Face& f, float H, int orders) {
    b.solidLine(f.a, f.b, H);
    const float base = H * (orders > 2 ? 0.42f : 0.5f);
    stripes(b, f, -0.1f, base);
    blindOrder(b, f, 0.0f, base - 0.2f, f.len / 5.0f);
    for (int k : {0, 2, 4}) portal(b, f, (k + 0.5f) * f.len / 5.0f, k == 2 ? 2.3f : 1.6f, k == 2 ? base * 0.5f : base * 0.4f);
    cornice(b, f, base, 0.45f, 0.26f);
    const float each = (H - base) / orders;
    for (int i = 0; i < orders; i++) {
        const float inset = i == 0 ? 0.1f : f.len * 0.2f;
        const float y0 = base + 0.25f + i * each, y1 = base + (i + 1) * each;
        loggia(b, f, inset, f.len - inset, y0, y1, 1.45f);
        cornice(b, face(P2(f.at(inset, 0)), P2(f.at(f.len - inset, 0))), y1 + 0.12f, 0.3f, 0.22f);
        if (i == 0 && orders > 1) {
            for (float side : {0.0f, 1.0f}) {
                const float low = side > 0 ? f.len - 0.1f : 0.1f, high = side > 0 ? f.len * 0.8f : f.len * 0.2f;
                b.quad(f.at(low, y1 + 0.2f), f.at(high, y1 + 0.2f), f.at(high, y1 + each * 0.8f), f.at(low, y1 + 0.5f), f.normal(), kMoWhite,
                       MAT_MARBLE);
            }
        }
    }
    const float u0 = orders > 1 ? f.len * 0.2f : 0.1f;
    gable(b, f, u0, f.len - u0, H + 0.2f, H + 3.6f, kMoWhite, MAT_MARBLE);
    rose(b, f, f.len * 0.5f, H + 1.4f, 0.8f);
    cavStatue(b, f.at(f.len * 0.5f, H + 3.7f, 0.1f), 1.3f, f.yaw());
    for (float u : {u0, f.len - u0}) {
        cavStatue(b, f.at(u, H + 0.35f, 0.2f), 1.0f, f.yaw());
        lumeRow(b, f.at(u, H + 0.5f, 0.55f), f.at(f.len * 0.5f, H + 3.85f, 0.55f), 0.42f);
    }
    lumeRow(b, f.at(0, base + 0.36f, 0.58f), f.at(f.len, base + 0.36f, 0.58f), 0.45f);
    lumeRow(b, f.at(u0, H + 0.3f, 0.55f), f.at(f.len - u0, H + 0.3f, 0.55f), 0.45f);
    b.light(f.at(f.len * 0.5f, 5.0f, 3.5f), {1.5f, 1.0f, 0.55f}, 15.0f);
}

#include "cavalieri.inl"

}  // namespace

float palaceHeight(const MapBuilding& m) {
    if (m.name == "Palazzo della Carovana") return 20.2f;
    if (m.name == "Palazzo dell'Orologio") return 15.2f;
    return 0.0f;
}

void buildPalace(CityBuilder& b, const MapBuilding& m) {
    if (m.name == "Palazzo della Carovana") carovana(b, m);
    else orologio(b, m);
}

void churchRelief(CityBuilder& b, const P2& a, const P2& c, float height, const Vec3& tint, int mat) {
    const Face f = face(a, c);
    if (f.len < 3.0f || height < 6.0f) return;
    const int n = std::max(1, (int)(f.len / 4.2f + 0.5f));
    const float w = f.len / n, rx = w * 0.5f - 0.22f, ry = minf(rx, 1.4f), spring = height - ry - 0.9f;
    for (int i = 0; i <= n; i++) {
        const float u = clampf(i * w, 0.22f, f.len - 0.22f);
        b.block(f.at(u, spring * 0.5f, 0.1f), {0.42f, spring, 0.24f}, tint * 1.08f, mat, f.yaw(), 0.05f);
        b.block(f.at(u, spring + 0.08f, 0.14f), {0.62f, 0.22f, 0.36f}, kMoWhite, MAT_MARBLE, f.yaw(), 0.04f);
    }
    for (int i = 0; i < n; i++)
        b.arch(f.at((i + 0.5f) * w, spring + 0.18f, 0.08f), f.along(), rx, ry, 0.20f, 0.22f, kMoWhite, kMoShade, MAT_MARBLE, 7);
    cornice(b, f, height - 0.35f, 0.3f, 0.2f);
}

bool buildMonument(CityBuilder& b, const MapBuilding& m) {
    if (m.name == "Cattedrale di Santa Maria Assunta") {
        cathedral(b, m);
    } else if (m.name == "Battistero di San Giovanni") {
        baptistery(b, m);
    } else if (m.name == "Camposanto Monumentale") {
        camposanto(b, m);
    } else if (m.name == "Santa Maria della Spina") {
        spina(b, m);
    } else if (m.name == "Chiesa di Santo Stefano dei Cavalieri") {
        const Face f = face({-83.0f, 377.0f}, {-70.0f, 344.0f});
        churchBody(b, m, f, 11.0f, kMoBrick, MAT_BRICK, false);
        santoStefanoFront(b, f);
        // La navata si alza dietro la parte centrale; le ali hanno il tetto a una falda.
        float depth = 0;
        for (const P2& p : m.ring) depth = maxf(depth, -dot2(p - f.a, f.n));
        const float w = f.len / 5.0f;
        const P2 back = f.n * -(depth - 1.0f);
        for (float u : {w, f.len - w}) {
            const P2 a = f.a + f.dir * u, c = a + back;
            const Face side = u < f.len * 0.5f ? face(c, a) : face(a, c);
            panel(b, side, 0, side.len, 10.9f, 18.2f, kMoBrick, MAT_BRICK);
            const float out = u < f.len * 0.5f ? 0.1f : f.len - 0.1f;
            leanTo(b, f.a + f.dir * out, f.a + f.dir * out + back, f.dir * (u - out), 11.1f, 15.6f, kMoTile, MAT_ROOF);
            b.quad(f.at(out, 11.2f, 0.05f), f.at(u, 11.2f, 0.05f), f.at(u, 16.0f, 0.05f), f.at(out, 11.5f, 0.05f), f.normal(), kMoWhite, MAT_MARBLE);
        }
        const P2 mid = f.a + f.dir * (f.len * 0.5f) - f.n * 0.3f;
        pitched(b, mid, mid + back, f.len * 0.3f, 18.2f, 21.6f, kMoTile, MAT_ROOF);
    } else if (m.name == "Chiesa di San Michele in Borgo") {
        const Face f = face({64.0f, 113.0f}, {65.0f, 97.0f});
        churchBody(b, m, f, 15.0f, kMoBrick, MAT_BRICK);
        pisanFront(b, f, 16.0f, 3);
    } else if (m.name == "Chiesa di San Paolo a Ripa d'Arno") {
        const Face f = face({-683.0f, -340.0f}, {-678.0f, -358.0f});
        churchBody(b, m, f, 14.0f, kMoWhite * 0.9f, MAT_MARBLE);
        pisanFront(b, f, 15.0f, 2);
    } else {
        return false;
    }
    return true;
}
