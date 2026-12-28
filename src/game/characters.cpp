#include "characters.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <functional>
#include <memory>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <set>
#include <vector>
#include "../core/util.h"

// Rotazione a meta fra due ossa, con l'origine sul giunto del figlio: cosi i pezzi sul gomito non si schiacciano.
static Mat4 halfJoint(const Mat4& parent, const Mat4& child) {
    Mat4 h = child;
    for (int i = 0; i < 3; i++) {
        const Vec3 a(parent.m[i][0], parent.m[i][1], parent.m[i][2]), b(child.m[i][0], child.m[i][1], child.m[i][2]);
        const Vec3 d = normalize(normalize(a) + normalize(b)) * length(b);
        h.m[i][0] = d.x;
        h.m[i][1] = d.y;
        h.m[i][2] = d.z;
    }
    return h;
}

void skeletonBones(const Skeleton& k, Mat4 out[kBones]) {
    const Mat4* all[13] = {&k.root, &k.torso, &k.head, &k.shR, &k.elR, &k.handR, &k.shL,
                           &k.elL,  &k.handL, &k.hipR, &k.knR, &k.hipL, &k.knL};
    for (int i = 0; i < 13; i++) out[i] = *all[i];
    out[B_ELHR] = halfJoint(k.shR, k.elR);
    out[B_ELHL] = halfJoint(k.shL, k.elL);
    out[B_KNHR] = halfJoint(k.hipR, k.knR);
    out[B_KNHL] = halfJoint(k.hipL, k.knL);
    // Le ossa in piu seguono quelle vicine (le matrici sono poi moltiplicate per le inverse di riposo di queste).
    out[B_SPINE1] = out[B_SPINE2] = out[B_NECK] = out[B_CLAVR] = out[B_CLAVL] = k.torso;
    out[B_FOOTR] = out[B_BALLR] = k.knR;
    out[B_FOOTL] = out[B_BALLL] = k.knL;
    for (int i = 0; i < 15; i++) out[B_FINGR + i] = k.handR, out[B_FINGL + i] = k.handL;
    out[B_VISOR] = k.head;
}
namespace {

using Weights = std::array<float, kBones>;

// Superficie indicizzata con i pesi delle ossa di gioco.
struct Surf {
    std::vector<Vec3> p, n;
    std::vector<Weights> w;
    std::vector<uint32_t> tri;
};

Weights only(int bone) {
    Weights w{};
    w[bone] = 1;
    return w;
}
Weights blend(int a, float wa, int b) {
    Weights w{};
    w[a] += wa;
    w[b] += 1 - wa;
    return w;
}

void computeNormals(Surf& s) {
    s.n.assign(s.p.size(), Vec3());
    for (size_t t = 0; t + 2 < s.tri.size(); t += 3) {
        const uint32_t a = s.tri[t], b = s.tri[t + 1], c = s.tri[t + 2];
        const Vec3 n = cross(s.p[b] - s.p[a], s.p[c] - s.p[a]);
        s.n[a] += n;
        s.n[b] += n;
        s.n[c] += n;
    }
    for (Vec3& n : s.n) n = normalize(n);
}

int slotOf(MatId mat) {
    return mat == MAT_CLOTH ? TINT_CLOTH : mat == MAT_SKIN ? TINT_SKIN : mat == MAT_LEATHER ? TINT_LEATHER : TINT_ARMOR;
}

// Le quattro ossa piu pesanti di un vertice, impacchettate (pesi che sommano a 255).
void packBones(Weights w, uint32_t& bones, uint32_t& weights) {
    static const int joints[4][3] = {{B_SHR, B_ELR, B_ELHR}, {B_SHL, B_ELL, B_ELHL}, {B_HIPR, B_KNR, B_KNHR}, {B_HIPL, B_KNL, B_KNHL}};
    // Dove due ossa si contendono un vertice, la parte contesa va all'osso di mezzo (niente giunture strizzate).
    for (const auto& j : joints) {
        const float shared = minf(w[j[0]], w[j[1]]);
        w[j[0]] -= shared;
        w[j[1]] -= shared;
        w[j[2]] += 2 * shared;
    }
    int order[kBones];
    for (int b = 0; b < kBones; b++) order[b] = b;
    std::partial_sort(order, order + 4, order + kBones, [&](int a, int b) { return w[a] > w[b]; });
    float total = 0;
    for (int k = 0; k < 4; k++) total += w[order[k]];
    bones = weights = 0;
    int left = 255;
    for (int k = 3; k >= 0; k--) {
        int q = total > 0 ? (int)(w[order[k]] / total * 255.0f + 0.5f) : 0;
        q = k == 0 ? left : std::min(q, left);
        left -= q;
        bones |= (uint32_t)order[k] << (8 * k);
        weights |= (uint32_t)q << (8 * k);
    }
}

// Aggiunge la superficie alla mesh con materiale e tinta.
void emit(SkinnedMesh& out, const Surf& s, MatId mat, const Vec3& tint, int slot = -1) {
    const uint32_t base = (uint32_t)out.v.size(), color = packColor(tint);
    const uint32_t packed = (uint32_t)mat | (uint32_t)(slot < 0 ? slotOf(mat) : slot) << 8;
    for (size_t i = 0; i < s.p.size(); i++) {
        uint32_t bones, weights;
        packBones(s.w[i], bones, weights);
        out.v.push_back({s.p[i], s.n[i], color, packed, bones, weights});
    }
    for (uint32_t i : s.tri) out.i.push_back(base + i);
}

float handness(const Weights& w) {
    float sum = w[B_HANDR] + w[B_HANDL];
    for (int i = B_FINGR; i < B_FINGL + 15; i++) sum += w[i];
    return sum;
}
float arm(const Weights& w) { return w[B_SHR] + w[B_ELR] + w[B_SHL] + w[B_ELL] + w[B_ELHR] + w[B_ELHL] + handness(w); }
// Testa e collo: quello che resta scoperto sopra colletti e gorgiere.
float headness(const Weights& w) { return w[B_HEAD] + 0.6f * w[B_NECK]; }

// Tiene solo la parte della superficie dove f >= 0, tagliando i triangoli lungo il bordo.
template <class F>
Surf clip(const Surf& s, F&& f) {
    std::vector<float> value(s.p.size());
    for (size_t i = 0; i < s.p.size(); i++) value[i] = f(s.p[i], s.w[i]);
    Surf out;
    std::vector<int> kept(s.p.size(), -1);
    std::map<std::pair<uint32_t, uint32_t>, uint32_t> edges;
    auto keep = [&](uint32_t i) {
        if (kept[i] < 0) {
            kept[i] = (int)out.p.size();
            out.p.push_back(s.p[i]);
            out.n.push_back(s.n[i]);
            out.w.push_back(s.w[i]);
        }
        return (uint32_t)kept[i];
    };
    auto cut = [&](uint32_t a, uint32_t b) {
        const auto key = std::make_pair(std::min(a, b), std::max(a, b));
        auto it = edges.find(key);
        if (it != edges.end()) return it->second;
        const float t = value[a] / (value[a] - value[b]);
        const uint32_t at = (uint32_t)out.p.size();
        out.p.push_back(lerp3(s.p[a], s.p[b], t));
        out.n.push_back(normalize(lerp3(s.n[a], s.n[b], t)));
        Weights w;
        for (int k = 0; k < kBones; k++) w[k] = lerpf(s.w[a][k], s.w[b][k], t);
        out.w.push_back(w);
        edges[key] = at;
        return at;
    };
    for (size_t t = 0; t + 2 < s.tri.size(); t += 3) {
        uint32_t poly[6];
        int count = 0;
        for (int k = 0; k < 3; k++) {
            const uint32_t a = s.tri[t + k], b = s.tri[t + (k + 1) % 3];
            if (value[a] >= 0) poly[count++] = keep(a);
            if ((value[a] >= 0) != (value[b] >= 0)) poly[count++] = cut(a, b);
        }
        for (int k = 1; k + 1 < count; k++) out.tri.insert(out.tri.end(), {poly[0], poly[k], poly[k + 1]});
    }
    return out;
}

// Vertici di bordo con i due vicini lungo il bordo.
std::vector<std::vector<uint32_t>> neighbours(const Surf& s, std::vector<std::pair<uint32_t, uint32_t>>* border) {
    std::map<std::pair<uint32_t, uint32_t>, int> uses;
    for (size_t t = 0; t + 2 < s.tri.size(); t += 3)
        for (int k = 0; k < 3; k++) {
            const uint32_t a = s.tri[t + k], b = s.tri[t + (k + 1) % 3];
            uses[{std::min(a, b), std::max(a, b)}]++;
        }
    std::vector<std::vector<uint32_t>> all(s.p.size()), edge(s.p.size());
    for (const auto& u : uses) {
        const uint32_t a = u.first.first, b = u.first.second;
        all[a].push_back(b);
        all[b].push_back(a);
        if (u.second == 1) {
            edge[a].push_back(b);
            edge[b].push_back(a);
        }
    }
    for (size_t i = 0; i < all.size(); i++)
        if (!edge[i].empty()) all[i] = edge[i];   // il bordo si liscia solo lungo se stesso
    if (border)
        for (size_t t = 0; t + 2 < s.tri.size(); t += 3)
            for (int k = 0; k < 3; k++) {
                const uint32_t a = s.tri[t + k], b = s.tri[t + (k + 1) % 3];
                if (uses[{std::min(a, b), std::max(a, b)}] == 1) border->push_back({a, b});
            }
    return all;
}

// Liscia la superficie (via l'anatomia) e la porta a 'offset' dal corpo lungo le normali.
void shell(Surf& s, float offset, int smoothing) {
    const std::vector<Vec3> origin = s.p, originN = s.n;
    const auto next = neighbours(s, nullptr);
    for (int it = 0; it < smoothing; it++) {
        std::vector<Vec3> q = s.p;
        for (size_t i = 0; i < s.p.size(); i++) {
            if (next[i].empty()) continue;
            Vec3 mean;
            for (uint32_t j : next[i]) mean += s.p[j];
            q[i] = lerp3(s.p[i], mean * (1.0f / next[i].size()), 0.6f);
        }
        s.p = q;
    }
    computeNormals(s);
    for (size_t i = 0; i < s.p.size(); i++) {
        s.p[i] += s.n[i] * offset;
        const float clearance = dot(s.p[i] - origin[i], originN[i]);
        if (clearance < offset * 0.85f) s.p[i] += originN[i] * (offset * 0.85f - clearance);
    }
    computeNormals(s);
}

// Spessore e bordino sul contorno: la piastra non e un foglio.
void rim(SkinnedMesh& out, const Surf& s, float thickness, float width, MatId mat, const Vec3& tint, int slot = TINT_TRIM) {
    std::vector<std::pair<uint32_t, uint32_t>> border;
    neighbours(s, &border);
    // Direzione verso l'interno di ogni vertice di bordo (dal terzo vertice dei suoi triangoli).
    std::vector<Vec3> inward(s.p.size());
    std::set<std::pair<uint32_t, uint32_t>> isBorder(border.begin(), border.end());
    for (size_t t = 0; t + 2 < s.tri.size(); t += 3)
        for (int k = 0; k < 3; k++) {
            const uint32_t a = s.tri[t + k], b = s.tri[t + (k + 1) % 3], c = s.tri[t + (k + 2) % 3];
            if (!isBorder.count({a, b})) continue;
            const Vec3 e = normalize(s.p[b] - s.p[a]);
            Vec3 in = s.p[c] - s.p[a];
            in = normalize(in - e * dot(in, e));
            inward[a] += in;
            inward[b] += in;
        }
    Surf band, wall;
    for (const auto& e : border) {
        const uint32_t ids[2] = {e.first, e.second};
        const uint32_t base = (uint32_t)band.p.size();
        for (uint32_t i : ids) {
            const Vec3 in = normalize(inward[i]), top = s.p[i] + s.n[i] * 0.004f;
            band.p.push_back(top);
            band.p.push_back(top + in * width);
            for (int k = 0; k < 2; k++) {
                band.n.push_back(s.n[i]);
                band.w.push_back(s.w[i]);
            }
            wall.p.push_back(top);
            wall.p.push_back(s.p[i] - s.n[i] * thickness);
            for (int k = 0; k < 2; k++) {
                wall.n.push_back(-in);
                wall.w.push_back(s.w[i]);
            }
        }
        for (Surf* q : {&band, &wall}) q->tri.insert(q->tri.end(), {base, base + 2, base + 3, base, base + 3, base + 1});
    }
    emit(out, band, mat, tint, slot);
    emit(out, wall, mat, tint * 0.6f, slot);
}

// Cuce i vertici coincidenti (chiusura del giro, poli) e toglie i triangoli degeneri: senza, il bordino
// seguirebbe anche le cuciture.
void weld(Surf& s) {
    std::map<std::array<int, 3>, uint32_t> seen;
    std::vector<uint32_t> remap(s.p.size());
    Surf out;
    for (size_t i = 0; i < s.p.size(); i++) {
        const std::array<int, 3> key = {(int)std::lround(s.p[i].x * 5000), (int)std::lround(s.p[i].y * 5000),
                                        (int)std::lround(s.p[i].z * 5000)};
        auto it = seen.find(key);
        if (it == seen.end()) {
            it = seen.emplace(key, (uint32_t)out.p.size()).first;
            out.p.push_back(s.p[i]);
            out.w.push_back(s.w[i]);
        }
        remap[i] = it->second;
    }
    for (size_t t = 0; t + 2 < s.tri.size(); t += 3) {
        const uint32_t a = remap[s.tri[t]], b = remap[s.tri[t + 1]], c = remap[s.tri[t + 2]];
        if (a != b && b != c && c != a) out.tri.insert(out.tri.end(), {a, b, c});
    }
    s = out;
}

// Superficie parametrica a griglia: point(u, v) con u e v in 0..1.
template <class P>
Surf grid(int nu, int nv, const Weights& w, P&& point) {
    Surf s;
    for (int j = 0; j <= nv; j++)
        for (int i = 0; i <= nu; i++) {
            s.p.push_back(point((float)i / nu, (float)j / nv));
            s.w.push_back(w);
        }
    for (int j = 0; j < nv; j++)
        for (int i = 0; i < nu; i++) {
            const uint32_t a = j * (nu + 1) + i, b = a + 1, c = a + nu + 1, d = c + 1;
            s.tri.insert(s.tri.end(), {a, b, d, a, d, c});
        }
    weld(s);
    computeNormals(s);
    return s;
}

// Orienta le normali lontano da un centro (le superfici a griglia non hanno un verso certo).
void faceAway(Surf& s, const Vec3& centre) {
    float sum = 0;
    for (size_t i = 0; i < s.p.size(); i++) sum += dot(s.n[i], s.p[i] - centre);
    if (sum < 0) {
        for (size_t t = 0; t + 2 < s.tri.size(); t += 3) std::swap(s.tri[t + 1], s.tri[t + 2]);
        computeNormals(s);
    }
}

// Cupola ellissoidale: 'top' l'asse del polo, angoli in radianti dal polo.
Surf dome(const Vec3& c, const Vec3& radii, const Vec3& pole, float from, float to, const Weights& w, int nu = 28, int nv = 10) {
    const Vec3 y = normalize(pole);
    const Vec3 x = normalize(cross(std::fabs(y.z) < 0.9f ? Vec3(0, 0, 1) : Vec3(1, 0, 0), y)), z = cross(y, x);
    Surf s = grid(nu, nv, w, [&](float u, float v) {
        const float a = u * TAU, t = lerpf(from, to, v);
        const Vec3 d = x * (std::cos(a) * std::sin(t)) + y * std::cos(t) + z * (std::sin(a) * std::sin(t));
        return c + d * radii;
    });
    faceAway(s, c);
    return s;
}

struct Xf {   // trasformazione di un osso sorgente nella posa di gioco
    Vec3 src, dst, axis, turn;
    float stretch = 1, radial = 1, cosA = 1, sinA = 0;
    Vec3 apply(const Vec3& v) const {
        Vec3 d = v - src;
        const float along = dot(d, axis);
        d = d * radial + axis * (along * (stretch - radial));
        d = d * cosA + cross(turn, d) * sinA + turn * (dot(turn, d) * (1 - cosA));
        return dst + d;
    }
};

// Porta il segmento a-b sul segmento ta-tb.
Xf segment(const Vec3& a, const Vec3& b, const Vec3& ta, const Vec3& tb, float radial) {
    Xf x;
    x.src = a;
    x.dst = ta;
    x.axis = normalize(b - a);
    const Vec3 to = normalize(tb - ta), c = cross(x.axis, to);
    x.stretch = length(tb - ta) / maxf(length(b - a), 1e-4f);
    x.radial = radial;
    x.turn = normalize(c);
    x.cosA = dot(x.axis, to);
    x.sinA = length(c);
    return x;
}

Vec3 rotateY(const Vec3& v, float a) { return {v.x * std::cos(a) + v.z * std::sin(a), v.y, v.z * std::cos(a) - v.x * std::sin(a)}; }

bool readFile(const std::wstring& path, std::string& out) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    out.resize(size > 0 ? (size_t)size : 0);
    const bool ok = size > 0 && fread(&out[0], 1, (size_t)size, f) == (size_t)size;
    fclose(f);
    return ok;
}

// Un file .target di MakeHuman: per riga il numero del vertice e il suo spostamento.
template <class F>
bool readTarget(const std::wstring& path, size_t count, F&& each) {
    std::string target;
    if (!readFile(path, target)) return false;
    for (const char* c = target.c_str(); *c;) {
        char* stop = nullptr;
        const long i = std::strtol(c, &stop, 10);
        if (stop != c && i >= 0 && i < (long)count) {
            const float dx = std::strtof(stop, &stop), dy = std::strtof(stop, &stop), dz = std::strtof(stop, &stop);
            each((int)i, Vec3(dx, dy, dz));
        }
        const char* end = std::strchr(c, '\n');
        if (!end) break;
        c = end + 1;
    }
    return true;
}

struct ShapeUse {
    int shape;
    const wchar_t* name;
    float weight;
};
// Che cosa distingue un viso dall'altro (assets\chars\face).
const ShapeUse kShapes[] = {
    {SHAPE_ELIA, L"head-oval", 0.6f}, {SHAPE_ELIA, L"chin-prominent-incr", 0.5f}, {SHAPE_ELIA, L"l-cheek-bones-incr", 0.4f},
    {SHAPE_ELIA, L"r-cheek-bones-incr", 0.4f}, {SHAPE_ELIA, L"nose-scale-vert-incr", 0.2f},
    {SHAPE_ELIA_BOY, L"head-oval", 0.4f}, {SHAPE_ELIA_BOY, L"head-round", 0.5f}, {SHAPE_ELIA_BOY, L"chin-prominent-incr", 0.2f},
    {SHAPE_GALILEO, L"head-rectangular", 0.8f}, {SHAPE_GALILEO, L"nose-hump-incr", 0.7f}, {SHAPE_GALILEO, L"nose-volume-incr", 0.5f},
    {SHAPE_GALILEO, L"forehead-scale-vert-incr", 0.6f},
    {SHAPE_CONTE, L"head-triangular", 0.4f}, {SHAPE_CONTE, L"l-cheek-volume-decr", 1.0f}, {SHAPE_CONTE, L"r-cheek-volume-decr", 1.0f},
    {SHAPE_CONTE, L"nose-hump-incr", 0.8f}, {SHAPE_CONTE, L"chin-prominent-incr", 0.8f},
    {SHAPE_UGOLINO, L"head-square", 0.7f}, {SHAPE_UGOLINO, L"l-cheek-volume-decr", 0.6f}, {SHAPE_UGOLINO, L"r-cheek-volume-decr", 0.6f},
    {SHAPE_UGOLINO, L"forehead-scale-vert-incr", 0.5f}, {SHAPE_UGOLINO, L"chin-width-incr", 0.6f},
    {SHAPE_BRUNO, L"head-round", 0.8f}, {SHAPE_BRUNO, L"nose-volume-incr", 1.0f}, {SHAPE_BRUNO, L"head-fat-incr", 0.6f},
    {SHAPE_BRUNO, L"nose-width2-incr", 0.6f},
    {SHAPE_GHELARDI, L"head-diamond", 0.7f}, {SHAPE_GHELARDI, L"nose-point-width-decr", 0.6f}, {SHAPE_GHELARDI, L"chin-width-decr", 0.5f},
    {SHAPE_KINZICA, L"head-invertedtriangular", 0.5f}, {SHAPE_KINZICA, L"l-cheek-bones-incr", 0.7f},
    {SHAPE_KINZICA, L"r-cheek-bones-incr", 0.7f}, {SHAPE_KINZICA, L"mouth-upperlip-volume-incr", 0.6f},
    {SHAPE_KINZICA, L"mouth-lowerlip-volume-incr", 0.6f}, {SHAPE_KINZICA, L"nose-scale-horiz-decr", 0.4f},
    {SHAPE_ADA, L"head-round", 0.6f}, {SHAPE_ADA, L"head-fat-incr", 0.4f}, {SHAPE_ADA, L"mouth-scale-horiz-incr", 0.5f},
    {SHAPE_ROSA, L"head-oval", 0.5f}, {SHAPE_ROSA, L"nose-scale-vert-incr", 0.5f}, {SHAPE_ROSA, L"chin-height-incr", 0.4f},
    {SHAPE_NINA, L"head-round", 0.4f}, {SHAPE_NINA, L"nose-scale-horiz-decr", 0.4f},
    {SHAPE_TOMMASO, L"head-round", 0.3f}, {SHAPE_TOMMASO, L"chin-width-decr", 0.4f}, {SHAPE_TOMMASO, L"nose-scale-horiz-incr", 0.3f},
    {SHAPE_CITIZEN_A, L"head-square", 0.7f}, {SHAPE_CITIZEN_A, L"nose-width2-incr", 0.6f}, {SHAPE_CITIZEN_A, L"chin-bones-incr", 0.5f},
    {SHAPE_CITIZEN_B, L"head-oval", 0.7f}, {SHAPE_CITIZEN_B, L"mouth-lowerlip-volume-incr", 0.5f},
    {SHAPE_CITIZEN_C, L"head-rectangular", 0.5f}, {SHAPE_CITIZEN_C, L"chin-height-incr", 0.6f}, {SHAPE_CITIZEN_C, L"nose-hump-incr", 0.4f},
    {SHAPE_HOLLOW, L"l-cheek-volume-decr", 1.3f}, {SHAPE_HOLLOW, L"r-cheek-volume-decr", 1.3f}, {SHAPE_HOLLOW, L"head-invertedtriangular", 0.4f},
    {SHAPE_MONK, L"l-cheek-volume-decr", 1.3f}, {SHAPE_MONK, L"r-cheek-volume-decr", 1.3f}, {SHAPE_MONK, L"nose-hump-incr", 0.9f},
    {SHAPE_LAVANDAIA, L"l-cheek-volume-decr", 0.9f}, {SHAPE_LAVANDAIA, L"r-cheek-volume-decr", 0.9f}, {SHAPE_LAVANDAIA, L"chin-prominent-incr", 0.5f},
};
// Di che cosa e fatta ogni espressione.
const ShapeUse kExpressions[] = {
    {EXPR_BLINK, L"eyeBlinkLeft", 1.0f}, {EXPR_BLINK, L"eyeBlinkRight", 1.0f},
    {EXPR_SMILE, L"mouthSmileLeft", 1.0f}, {EXPR_SMILE, L"mouthSmileRight", 1.0f}, {EXPR_SMILE, L"cheekSquintLeft", 0.7f},
    {EXPR_SMILE, L"cheekSquintRight", 0.7f}, {EXPR_SMILE, L"eyeSquintLeft", 0.4f}, {EXPR_SMILE, L"eyeSquintRight", 0.4f},
    {EXPR_SAD, L"browInnerUp", 1.0f}, {EXPR_SAD, L"mouthFrownLeft", 1.0f}, {EXPR_SAD, L"mouthFrownRight", 1.0f},
    {EXPR_ANGRY, L"browDownLeft", 1.0f}, {EXPR_ANGRY, L"browDownRight", 1.0f}, {EXPR_ANGRY, L"noseSneerLeft", 0.7f},
    {EXPR_ANGRY, L"noseSneerRight", 0.7f}, {EXPR_ANGRY, L"mouthPressLeft", 0.5f}, {EXPR_ANGRY, L"mouthPressRight", 0.5f},
    {EXPR_SURPRISE, L"browInnerUp", 0.8f}, {EXPR_SURPRISE, L"browOuterUpLeft", 0.7f}, {EXPR_SURPRISE, L"browOuterUpRight", 0.7f},
    {EXPR_SURPRISE, L"eyeWideLeft", 0.35f}, {EXPR_SURPRISE, L"eyeWideRight", 0.35f}, {EXPR_SURPRISE, L"jawOpen", 0.15f},
    {EXPR_PAIN, L"eyeSquintLeft", 1.0f}, {EXPR_PAIN, L"eyeSquintRight", 1.0f}, {EXPR_PAIN, L"eyeBlinkLeft", 0.4f},
    {EXPR_PAIN, L"eyeBlinkRight", 0.4f}, {EXPR_PAIN, L"browDownLeft", 0.8f}, {EXPR_PAIN, L"browDownRight", 0.8f},
    {EXPR_PAIN, L"mouthStretchLeft", 0.8f}, {EXPR_PAIN, L"mouthStretchRight", 0.8f}, {EXPR_PAIN, L"jawOpen", 0.25f},
    {EXPR_AA, L"viseme_aa", 1.0f}, {EXPR_E, L"viseme_E", 1.0f}, {EXPR_O, L"viseme_O", 1.0f},
    {EXPR_U, L"viseme_U", 1.0f}, {EXPR_PP, L"viseme_PP", 1.0f}, {EXPR_FF, L"viseme_FF", 1.0f},
};

// Lettore dei soli pesi: "weights": { "osso": [[vertice, peso], ...], ... }
bool readWeights(const std::string& text, std::map<std::string, std::vector<std::pair<int, float>>>& out) {
    size_t at = text.find("\"weights\"");
    if (at == std::string::npos || (at = text.find('{', at)) == std::string::npos) return false;
    const char* c = text.c_str() + at + 1;
    auto skip = [&] {
        while (*c == ' ' || *c == '\n' || *c == '\r' || *c == '\t') c++;
    };
    auto comma = [&] {   // fra un elemento e l'altro
        skip();
        if (*c == ',') c++;
        skip();
    };
    auto expect = [&](char ch) {
        skip();
        if (*c != ch) return false;
        c++;
        return true;
    };
    for (;;) {
        comma();
        if (*c == '}') return !out.empty();
        if (!expect('"')) return false;
        const char* end = std::strchr(c, '"');
        if (!end) return false;
        std::vector<std::pair<int, float>>& list = out[std::string(c, end)];
        c = end + 1;
        if (!expect(':') || !expect('[')) return false;
        for (;;) {
            comma();
            if (*c == ']') {
                c++;
                break;
            }
            if (!expect('[')) return false;
            char* stop = nullptr;
            const int vertex = (int)std::strtol(c, &stop, 10);
            c = stop;
            if (!expect(',')) return false;
            const float weight = std::strtof(c, &stop);
            c = stop;
            if (!expect(']')) return false;
            list.push_back({vertex, weight});
        }
    }
}

// ---------------------------------------------------------------- File di MakeHuman

struct Obj {
    struct Tri {
        int v[3], t[3];
    };
    std::vector<Vec3> v;
    std::vector<std::array<float, 2>> vt;
    std::vector<Tri> tri;
    std::map<std::string, std::set<int>> joints;   // cubetti "joint-..." del corpo base
};

// only: tiene le facce di quel solo gruppo (nullo = tutte).
void parseObj(const std::string& text, const char* only, Obj& out) {
    std::string group;
    for (const char* line = text.c_str(); *line;) {
        const char* end = std::strchr(line, '\n');
        if (!end) end = line + std::strlen(line);
        if (line[0] == 'v' && line[1] == ' ') {
            char* c = nullptr;
            Vec3 p;
            p.x = std::strtof(line + 2, &c);
            p.y = std::strtof(c, &c);
            p.z = std::strtof(c, &c);
            out.v.push_back(p);
        } else if (line[0] == 'v' && line[1] == 't') {
            char* c = nullptr;
            std::array<float, 2> uv;
            uv[0] = std::strtof(line + 3, &c);
            uv[1] = std::strtof(c, &c);
            out.vt.push_back(uv);
        } else if (line[0] == 'g' && line[1] == ' ') {
            group.assign(line + 2, end);
            while (!group.empty() && (group.back() == '\r' || group.back() == ' ')) group.pop_back();
        } else if (line[0] == 'f' && line[1] == ' ') {
            int ids[8], uvs[8], n = 0;
            const char* c = line + 1;
            while (c < end && n < 8) {
                while (c < end && *c == ' ') c++;
                if (c >= end || *c == '\r') break;
                char* stop = nullptr;
                ids[n] = (int)std::strtol(c, &stop, 10) - 1;
                uvs[n] = *stop == '/' ? (int)std::strtol(stop + 1, &stop, 10) - 1 : -1;
                n++;
                while (c < end && *c != ' ') c++;
            }
            if (group.rfind("joint-", 0) == 0) {
                for (int k = 0; k < n; k++) out.joints[group].insert(ids[k]);
            } else if (!only || group == only) {
                for (int k = 1; k + 1 < n; k++) out.tri.push_back({{ids[0], ids[k], ids[k + 1]}, {uvs[0], uvs[k], uvs[k + 1]}});
            }
        }
        line = *end ? end + 1 : end;
    }
}

// Un capo (vestito, capelli, occhi): ogni vertice sta su un triangolo del corpo, piu uno scostamento.
struct Proxy {
    struct Ref {
        int i[3];
        float w[3];
        Vec3 off;
    };
    Obj obj;
    std::vector<Ref> refs;
    int scaleA[3] = {0, 0, 0}, scaleB[3] = {0, 0, 0};
    float scaleDen[3] = {0, 0, 0};   // 0 = nessuna scala
    std::vector<int> hidden;         // vertici del corpo che il capo copre
};

bool loadProxy(const std::wstring& folder, const std::wstring& name, Proxy& out) {
    std::string mhclo, obj;
    if (!readFile(folder + name + L".mhclo", mhclo) || !readFile(folder + name + L".obj", obj)) return false;
    parseObj(obj, nullptr, out.obj);
    enum { HEADER, VERTS, HIDDEN } state = HEADER;
    bool range = false;
    for (const char* line = mhclo.c_str(); *line;) {
        const char* end = std::strchr(line, '\n');
        if (!end) end = line + std::strlen(line);
        const std::string text(line, end);
        const bool number = !text.empty() && (std::isdigit((unsigned char)text[0]) || text[0] == ' ');
        if (text.rfind("x_scale", 0) == 0 || text.rfind("y_scale", 0) == 0 || text.rfind("z_scale", 0) == 0) {
            const int axis = text[0] - 'x';
            std::sscanf(text.c_str() + 7, "%d %d %f", &out.scaleA[axis], &out.scaleB[axis], &out.scaleDen[axis]);
        } else if (text.rfind("verts", 0) == 0) {
            state = VERTS;
        } else if (text.rfind("delete_verts", 0) == 0) {
            state = HIDDEN;
        } else if (state == VERTS && number) {
            float f[9];
            int n = 0;
            const char* c = text.c_str();
            char* stop = nullptr;
            for (; n < 9; n++) {
                f[n] = std::strtof(c, &stop);
                if (stop == c) break;
                c = stop;
            }
            if (n == 1) out.refs.push_back({{(int)f[0], (int)f[0], (int)f[0]}, {1, 0, 0}, Vec3()});
            else if (n == 9) out.refs.push_back({{(int)f[0], (int)f[1], (int)f[2]}, {f[3], f[4], f[5]}, {f[6], f[7], f[8]}});
        } else if (state == HIDDEN && number) {
            const char* c = text.c_str();
            while (*c) {
                while (*c == ' ' || *c == '\r') c++;
                if (!*c) break;
                if (*c == '-') {
                    range = true;
                    c++;
                    continue;
                }
                char* stop = nullptr;
                const int v = (int)std::strtol(c, &stop, 10);
                if (stop == c) break;
                c = stop;
                if (range && !out.hidden.empty())
                    for (int k = out.hidden.back() + 1; k <= v; k++) out.hidden.push_back(k);
                else out.hidden.push_back(v);
                range = false;
            }
        } else if (state == HIDDEN) {   // fra i vertici possono esserci altre righe d'intestazione
            state = HEADER;
        }
        line = *end ? end + 1 : end;
    }
    return out.refs.size() == out.obj.v.size() && !out.obj.tri.empty();
}

// ---------------------------------------------------------------- Dalla posa di MakeHuman a quella del gioco

struct Influence {
    int bone;
    float w;
};

struct BoneMap {
    bool moves = false, twisted = false, forearm = false;
    Xf xf;
    Vec3 twistAt;
    float twistAngle = 0;
    Weights game{};                             // ossa del gioco che questa muove
};

struct Poser {
    float srcY[6] = {}, dstY[6] = {}, widen = 1, hipZ = 0, slope = 0;   // slope: quanto scendono le spalle (m)
    std::vector<BoneMap> bones;

    Vec3 trunk(const Vec3& p) const {   // tronco e testa: le altezze si rimappano, le spalle si allargano
        int k = 0;
        while (k < 4 && p.y > srcY[k + 1]) k++;
        const float y = dstY[k] + (p.y - srcY[k]) * (dstY[k + 1] - dstY[k]) / maxf(srcY[k + 1] - srcY[k], 1e-3f);
        const float sh = smooth01((y - 1.05f) / 0.30f) * (1.0f - smooth01((y - 1.50f) / 0.12f));
        const float x = p.x * lerpf(1.0f, widen, sh);
        const float drop = slope * smooth01((std::fabs(x) - 0.06f) / 0.13f) * smooth01((y - 1.30f) / 0.14f) * (1.0f - smooth01((y - 1.60f) / 0.08f));
        return Vec3(x, y - drop, (p.z - hipZ) * lerpf(1.0f, 1.08f, sh));
    }

    Vec3 apply(const Vec3& p, const std::vector<Influence>& influences, Weights& game) const {
        Vec3 sum;
        float total = 0;
        game = Weights{};
        for (const Influence& in : influences) {
            const BoneMap& b = bones[in.bone];
            Vec3 q;
            if (!b.moves) q = trunk(p);
            else {
                q = b.xf.apply(p);
                if (b.twisted) {
                    // La torsione del polso cresce lungo l'avambraccio.
                    const float amount = b.forearm ? saturate((1.19f - q.y) / (1.19f - b.twistAt.y)) : 1.0f;
                    q = rotateY(q - b.twistAt, b.twistAngle * amount) + b.twistAt;
                }
            }
            sum += q * in.w;
            total += in.w;
            for (int i = 0; i < kBones; i++) game[i] += b.game[i] * in.w;
        }
        float weight = 0;
        for (float w : game) weight += w;
        if (weight <= 0) game = only(B_TORSO);
        else
            for (float& w : game) w /= weight;
        return total > 0 ? sum * (1.0f / total) : trunk(p);
    }
};

}  // namespace

struct BodyData {
    std::vector<Vec3> morphed;    // il corpo deformato, nelle unita e nel verso di MakeHuman
    float s0 = 1, low = 0;
    Poser poser;
    Surf skin;                    // la pelle, nella posa di gioco
    Rig rig;
    std::vector<int> vertexOf;    // vertice base -> vertice di 'skin' (-1)
    Vec3 head, headHalf;          // ingombro della testa
    Vec3 eyeR, eyeL;
    float eyeY = 1.75f;
    std::vector<Vec3> faceDelta;  // EXPR_COUNT spostamenti per ogni vertice base che si muove, nella posa di gioco
    std::vector<int> faceOf;      // vertice di 'skin' -> suo posto in faceDelta (-1)
    // Da decimetri destrorsi a metri sinistrorsi: si specchia la X, cosi la destra del corpo resta la destra.
    Vec3 convert(const Vec3& p) const { return {-p.x * 0.1f * s0, (p.y * 0.1f - low) * s0, p.z * 0.1f * s0}; }
};

struct LibData {
    std::wstring dir;
    Obj base;
    std::vector<std::string> boneNames;
    std::vector<std::vector<Influence>> influences;   // per vertice base
    std::map<int, std::unique_ptr<BodyData>> bodies;   // per corporatura e viso
    std::vector<int> moving;                          // i vertici base che le espressioni spostano
    std::vector<int> movingOf;                        // vertice base -> suo posto in 'moving' (-1)
    std::vector<Vec3> expressions;                    // EXPR_COUNT per vertice in 'moving', unita di MakeHuman
};

CharacterLib::~CharacterLib() { delete data; }

bool CharacterLib::load(const std::wstring& assetDir) {
    std::unique_ptr<LibData> d(new LibData);
    d->dir = assetDir + L"\\chars\\";
    std::string obj, weightText;
    if (!readFile(d->dir + L"base.obj", obj) || !readFile(d->dir + L"weights.game_engine.json", weightText)) {
        logf("Personaggi scolpiti: file mancanti in assets\\chars");
        return false;
    }
    parseObj(obj, "body", d->base);
    std::map<std::string, std::vector<std::pair<int, float>>> weights;
    if (d->base.v.size() < 13000 || d->base.tri.empty() || !readWeights(weightText, weights)) {
        logf("Personaggi scolpiti: corpo o pesi illeggibili");
        return false;
    }
    d->influences.resize(d->base.v.size());
    for (const auto& bone : weights) {
        const int b = (int)d->boneNames.size();
        d->boneNames.push_back(bone.first);
        for (const auto& e : bone.second)
            if (e.first >= 0 && e.first < (int)d->base.v.size() && e.second > 0) d->influences[e.first].push_back({b, e.second});
    }
    // Le espressioni: si sommano le forme di ciascuna e si tengono solo i vertici che si muovono.
    std::map<int, std::vector<Vec3>> moved;
    for (const ShapeUse& use : kExpressions)
        if (!readTarget(d->dir + L"face\\" + use.name + L".target", d->base.v.size(), [&](int i, const Vec3& offset) {
                std::vector<Vec3>& all = moved[i];
                all.resize(EXPR_COUNT);
                all[use.shape] += offset * use.weight;
            }))
            logf("Personaggi scolpiti: manca face\\%ls.target", use.name);
    d->movingOf.assign(d->base.v.size(), -1);
    for (const auto& one : moved) {
        d->movingOf[one.first] = (int)d->moving.size();
        d->moving.push_back(one.first);
        d->expressions.insert(d->expressions.end(), one.second.begin(), one.second.end());
    }
    data = d.release();
    return body(BUILD_STRONG) != nullptr;
}

// La corporatura richiesta, costruita la prima volta che serve.
BodyData* CharacterLib::body(Build build, FaceShape face) const {
    if (!data) return nullptr;
    const int key = build + face * BUILD_COUNT;
    const auto made = data->bodies.find(key);
    if (made != data->bodies.end()) return made->second.get();
    static const wchar_t* targets[BUILD_COUNT][2] = {
        {L"caucasian-male-young", nullptr},
        {L"caucasian-male-young", L"universal-male-young-maxmuscle-averageweight"},
        {L"caucasian-male-young", L"universal-male-young-minmuscle-minweight"},
        {L"caucasian-male-old", nullptr},
        {L"caucasian-female-young", nullptr},
        {L"caucasian-female-child", nullptr},
        {L"caucasian-male-young", nullptr},
        {L"caucasian-male-old", nullptr},
        {L"caucasian-female-young", nullptr},
    };
    std::unique_ptr<BodyData> B(new BodyData);
    const std::vector<Vec3>& base = data->base.v;
    B->morphed = base;
    for (const wchar_t* name : targets[build]) {
        if (!name) continue;
        if (!readTarget(data->dir + name + L".target", base.size(), [&](int i, const Vec3& offset) { B->morphed[i] += offset; })) {
            logf("Personaggi scolpiti: manca %ls.target", name);
            return nullptr;
        }
    }
    for (const ShapeUse& use : kShapes)
        if (use.shape == face &&
            !readTarget(data->dir + L"face\\" + use.name + L".target", base.size(),
                        [&](int i, const Vec3& offset) { B->morphed[i] += offset * use.weight; }))
            logf("Personaggi scolpiti: manca face\\%ls.target", use.name);
    float low = 1e9f, high = -1e9f;
    for (const Obj::Tri& tri : data->base.tri)
        for (int i : tri.v) {
            low = minf(low, B->morphed[i].y * 0.1f);
            high = maxf(high, B->morphed[i].y * 0.1f);
        }
    B->low = low;
    B->s0 = 1.87f / (high - low);

    auto joint = [&](const std::string& name) {
        Vec3 sum;
        const auto found = data->base.joints.find("joint-" + name);
        if (found == data->base.joints.end() || found->second.empty()) return sum;
        for (int i : found->second) sum += B->convert(B->morphed[i]);
        return sum * (1.0f / found->second.size());
    };

    // ---- Posa di gioco (scheletro a riposo: anca 0,96; spalla 1,51; gomito 1,19; mano 0,89; ginocchio 0,50).
    const bool woman = build == BUILD_WOMAN || build == BUILD_CIVIL_WOMAN;
    // In abiti civili il tronco non va allargato alle misure dell'armatura.
    const bool civil = build >= BUILD_CIVIL_MAN || build == BUILD_GAUNT;
    const bool strong = build == BUILD_STRONG;   // solo il corpo sotto l'armatura tiene le spalle larghe
    const bool child = build == BUILD_CHILD;
    const float shoulderHalf = strong ? 0.235f : child ? 0.180f : civil ? (woman ? 0.178f : 0.192f) : woman ? 0.212f : 0.216f,
                shoulderX = strong ? 0.245f : child ? 0.196f : civil ? (woman ? 0.196f : 0.210f) : woman ? 0.228f : 0.232f,
                elbowX = strong ? 0.28f : child ? 0.226f : civil ? (woman ? 0.238f : 0.252f) : woman ? 0.268f : 0.272f,
                wristX = strong ? 0.30f : child ? 0.246f : civil ? (woman ? 0.264f : 0.276f) : woman ? 0.292f : 0.295f;
    Poser& P = B->poser;
    auto sho_ = [](int side) { return side ? B_SHL : B_SHR; };
    auto elb_ = [](int side) { return side ? B_ELL : B_ELR; };
    auto han_ = [](int side) { return side ? B_HANDL : B_HANDR; };
    const Vec3 hip = joint("r-upper-leg"), shoulder = joint("r-shoulder"), neck = joint("neck"), headJ = joint("head");
    const float srcY[6] = {0.0f, hip.y, shoulder.y, neck.y, headJ.y, 1.87f};
    // Una bambina ha la testa grande: non va schiacciata nelle misure di un adulto (la riporta piccola la scala).
    const float dstY[6] = {0.0f, 0.96f, 1.485f, 1.56f, 1.645f, child ? 1.645f + (1.87f - headJ.y) : 1.87f};
    std::copy(srcY, srcY + 6, P.srcY);
    std::copy(dstY, dstY + 6, P.dstY);
    P.widen = shoulderHalf / maxf(std::fabs(shoulder.x), 0.05f);
    P.hipZ = hip.z;
    P.slope = civil ? 0.042f : 0.0f;

    P.bones.assign(data->boneNames.size(), BoneMap());
    std::map<std::string, BoneMap*> bone;
    for (size_t i = 0; i < data->boneNames.size(); i++) bone[data->boneNames[i]] = &P.bones[i];
    std::map<std::string, BoneMap> unused;
    auto at = [&](const std::string& name) -> BoneMap& {
        auto found = bone.find(name);
        return found != bone.end() ? *found->second : unused[name];
    };
    for (int i = 0; i < B_VISOR; i++)   // ogni osso di MakeHuman muove il suo omonimo
        if (boneName(i)) at(boneName(i)).game = only(i);
    Rig& rig = B->rig;
    auto trunkAt = [&](const std::string& name) { return P.trunk(joint(name)); };
    rig.rest[B_ROOT] = trunkAt("pelvis");
    rig.rest[B_SPINE1] = trunkAt("spine-4");
    rig.rest[B_SPINE2] = trunkAt("spine-3");
    rig.rest[B_TORSO] = trunkAt("spine-2");
    rig.rest[B_NECK] = trunkAt("neck");
    rig.rest[B_HEAD] = trunkAt("head");
    rig.rest[B_CLAVR] = trunkAt("r-clavicle");
    rig.rest[B_CLAVL] = trunkAt("l-clavicle");

    // Mani: oltre al braccio va ruotato il polso (pollice in avanti) e chiuse le dita attorno all'impugnatura.
    for (int side = 0; side < 2; side++) {
        const std::string s = side ? "l" : "r", us = "_" + s;
        const float m = side ? -1.0f : 1.0f;
        const Vec3 sh = joint(s + "-shoulder"), el = joint(s + "-elbow"), wr = joint(s + "-hand");
        const Vec3 tsh(m * shoulderX, 1.485f - P.slope, 0), tel(m * elbowX, 1.19f, 0), twr(m * wristX, 0.955f, 0);
        auto place = [&](const std::string& name, const Xf& xf, int) {
            BoneMap& b = at(name);
            b.moves = true;
            b.xf = xf;
        };
        rig.rest[sho_(side)] = tsh;
        rig.rest[elb_(side)] = tel;
        rig.rest[han_(side)] = twr;
        rig.rest[side ? B_ELHL : B_ELHR] = tel;
        const int sho = side ? B_SHL : B_SHR, elb = side ? B_ELL : B_ELR, han = side ? B_HANDL : B_HANDR;
        place("upperarm" + us, segment(sh, el, tsh, tel, 1.06f), sho);
        place("lowerarm" + us, segment(el, wr, tel, twr, 1.04f), elb);
        const Vec3 middle = joint(s + "-finger-3-1");
        const Xf hand = segment(wr, middle, twr, twr + Vec3(0, -length(middle - wr), 0), 1.0f);
        place("hand" + us, hand, han);
        const Vec3 thumb = hand.apply(joint(s + "-finger-1-2")) - twr;
        const float angle = std::atan2(-m * 0.35f, 1.0f) - std::atan2(thumb.x, thumb.z);
        auto twist = [&](const std::string& name) {
            BoneMap& b = at(name);
            b.twisted = true;
            b.twistAt = twr;
            b.twistAngle = angle;
        };
        twist("hand" + us);
        twist("lowerarm" + us);
        at("lowerarm" + us).forearm = true;

        // Le dita restano distese: a chiuderle pensano i movimenti.
        static const char* fingers[5] = {"thumb", "index", "middle", "ring", "pinky"};
        for (int f = 0; f < 5; f++)
            for (int k = 0; k < 3; k++) {
                const std::string name = std::string(fingers[f]) + "_0" + std::to_string(k + 1) + us;
                place(name, hand, han);
                twist(name);
                rig.rest[(side ? B_FINGL : B_FINGR) + f * 3 + k] =
                    rotateY(hand.apply(joint(s + "-finger-" + std::to_string(f + 1) + "-" + std::to_string(k + 1))) - twr, angle) + twr;
            }

        const Vec3 h = joint(s + "-upper-leg"), kn = joint(s + "-knee"), an = joint(s + "-ankle");
        const float legX = child ? 0.097f : 0.12f;
        const Vec3 th(m * (legX - 0.002f), 0.96f, 0), tk(m * legX, 0.50f, 0), ta(m * (legX + 0.002f), an.y, -0.025f);
        const int hipB = side ? B_HIPL : B_HIPR, knB = side ? B_KNL : B_KNR;
        place("thigh" + us, segment(h, kn, th, tk, 1.04f), hipB);
        place("calf" + us, segment(kn, an, tk, ta, 1.04f), knB);
        Xf foot;
        foot.src = an;
        foot.dst = ta;
        foot.axis = {0, 1, 0};
        // Il palmo (a braccia distese guarda verso il corpo): li si impugnano armi e lampade.
        rig.grip[side] = lerp3(twr, rig.rest[(side ? B_FINGL : B_FINGR) + 6], 0.75f) + Vec3(side ? 0.025f : -0.025f, 0, 0);
        place("foot" + us, foot, knB);
        place("ball" + us, foot, knB);
        rig.rest[hipB] = th;
        rig.rest[knB] = tk;
        rig.rest[side ? B_FOOTL : B_FOOTR] = ta;
        rig.rest[side ? B_BALLL : B_BALLR] = foot.apply(joint(s + "-foot-1"));
        rig.rest[side ? B_KNHL : B_KNHR] = tk;
    }

    // ---- La pelle: ogni vertice si sposta con la media pesata delle ossa che lo tirano.
    Surf& s = B->skin;
    B->vertexOf.assign(base.size(), -1);
    for (const Obj::Tri& tri : data->base.tri) {
        uint32_t ids[3];
        for (int k = 0; k < 3; k++) {
            const int i = tri.v[k];
            if (B->vertexOf[i] < 0) {
                B->vertexOf[i] = (int)s.p.size();
                Weights w;
                s.p.push_back(P.apply(B->convert(B->morphed[i]), data->influences[i], w));
                s.w.push_back(w);
            }
            ids[k] = (uint32_t)B->vertexOf[i];
        }
        s.tri.insert(s.tri.end(), {ids[0], ids[2], ids[1]});   // lo specchio inverte il verso
    }
    computeNormals(s);

    // Di quanto si sposta ogni vertice del viso, portato nella posa di gioco.
    B->faceDelta.assign(data->moving.size() * EXPR_COUNT, Vec3());
    B->faceOf.assign(s.p.size(), -1);
    for (size_t m = 0; m < data->moving.size(); m++) {
        const int i = data->moving[m];
        Weights w;
        const Vec3 still = P.apply(B->convert(B->morphed[i]), data->influences[i], w);
        for (int e = 0; e < EXPR_COUNT; e++) {
            const Vec3& offset = data->expressions[m * EXPR_COUNT + e];
            if (dot(offset, offset) > 0) B->faceDelta[m * EXPR_COUNT + e] = P.apply(B->convert(B->morphed[i] + offset), data->influences[i], w) - still;
        }
        if (B->vertexOf[i] >= 0) B->faceOf[B->vertexOf[i]] = (int)m;
    }

    Vec3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
    for (size_t i = 0; i < s.p.size(); i++) {
        if (s.w[i][B_HEAD] < 0.95f) continue;
        lo = {minf(lo.x, s.p[i].x), minf(lo.y, s.p[i].y), minf(lo.z, s.p[i].z)};
        hi = {maxf(hi.x, s.p[i].x), maxf(hi.y, s.p[i].y), maxf(hi.z, s.p[i].z)};
    }
    B->head = (lo + hi) * 0.5f;
    B->headHalf = (hi - lo) * 0.5f;
    B->eyeR = P.trunk(joint("r-eye"));
    B->eyeL = P.trunk(joint("l-eye"));
    B->eyeY = B->eyeR.y;
    B->rig.visorHinge = {0, B->eyeY + 0.035f, B->head.z - 0.02f};
    B->rig.rest[B_VISOR] = B->rig.visorHinge;
    logf("Corporatura %d, viso %d: %d triangoli, occhi %.3f %.3f %.3f", (int)build, (int)face, (int)s.tri.size() / 3, B->eyeR.x, B->eyeR.y,
         B->eyeR.z);
    return (data->bodies[key] = std::move(B)).get();
}

const Rig* CharacterLib::rig(Build build) const {
    const BodyData* b = body(build);
    return b ? &b->rig : nullptr;
}

bool CharacterLib::eyes(Build build, Vec3& right, Vec3& left, FaceShape face) const {
    const BodyData* b = body(build, face);
    if (!b) return false;
    right = b->eyeR;
    left = b->eyeL;
    return true;
}

// ---------------------------------------------------------------- Persone

namespace {

// Aggiunge un pezzo con la sua texture: i vertici si sdoppiano dove la mappa UV ha una cucitura.
void addTextured(SkinnedMesh& out, const std::vector<Vec3>& p, const std::vector<Weights>& w, const std::vector<Obj::Tri>& tris,
                 const std::vector<std::array<float, 2>>& vt, const Vec3& tint, int slot, const std::wstring& texture,
                 const std::wstring& normal, bool cutout, float rough, float pale, float grime, const std::vector<int>& faceOf,
                 const std::vector<Vec3>& faceDelta) {
    // Normali per vertice di posizione, cosi le cuciture non si vedono. Lo specchio inverte il verso.
    std::vector<Vec3> n(p.size(), Vec3());
    for (const Obj::Tri& t : tris) {
        const Vec3 f = cross(p[t.v[2]] - p[t.v[0]], p[t.v[1]] - p[t.v[0]]);
        for (int i : t.v) n[i] += f;
    }
    SkinPart part;
    part.first = (uint32_t)out.i.size();
    part.texture = texture;
    part.normal = normal;
    part.cutout = cutout;
    part.rough = rough;
    part.pale = pale;
    part.grime = grime;
    const uint32_t color = packColor(tint), packed = (uint32_t)slot << 8;
    std::map<std::pair<int, int>, uint32_t> seen;
    for (const Obj::Tri& t : tris) {
        for (int k : {0, 2, 1}) {
            const auto key = std::make_pair(t.v[k], t.t[k]);
            auto it = seen.find(key);
            if (it == seen.end()) {
                uint32_t bones, weights;
                packBones(w[t.v[k]], bones, weights);
                SkinVertex v{p[t.v[k]], normalize(n[t.v[k]]), color, packed, bones, weights};
                if (t.t[k] >= 0 && t.t[k] < (int)vt.size()) {
                    v.u = vt[t.t[k]][0];
                    v.t = 1.0f - vt[t.t[k]][1];   // le immagini hanno l'origine in alto
                }
                const int moves = t.v[k] < (int)faceOf.size() ? faceOf[t.v[k]] : -1;
                if (moves >= 0 && out.morphs.size() / EXPR_COUNT < 0xFFFF) {
                    v.mat |= (uint32_t)(out.morphs.size() / EXPR_COUNT + 1) << 16;
                    out.morphs.insert(out.morphs.end(), faceDelta.begin() + moves * EXPR_COUNT, faceDelta.begin() + (moves + 1) * EXPR_COUNT);
                }
                it = seen.emplace(key, (uint32_t)out.v.size()).first;
                out.v.push_back(v);
            }
            out.i.push_back(it->second);
        }
    }
    part.count = (uint32_t)out.i.size() - part.first;
    if (part.count) out.parts.push_back(part);
}

}  // namespace

void CharacterLib::append(SkinnedMesh& mesh, const SkinnedMesh& more) {
    auto whole = [](const SkinnedMesh& m) {   // senza parti vale tutta la mesh, senza texture
        std::vector<SkinPart> parts = m.parts;
        if (parts.empty() && !m.i.empty()) {
            SkinPart p;
            p.count = (uint32_t)m.i.size();
            parts.push_back(p);
        }
        return parts;
    };
    std::vector<SkinPart> parts = whole(mesh);
    const uint32_t vertices = (uint32_t)mesh.v.size(), indices = (uint32_t)mesh.i.size();
    for (SkinPart p : whole(more)) {
        p.first += indices;
        parts.push_back(p);
    }
    const uint32_t expressive = (uint32_t)(mesh.morphs.size() / EXPR_COUNT);
    mesh.v.insert(mesh.v.end(), more.v.begin(), more.v.end());
    for (size_t i = vertices; i < mesh.v.size(); i++)
        if (mesh.v[i].mat >> 16) mesh.v[i].mat += expressive << 16;
    mesh.morphs.insert(mesh.morphs.end(), more.morphs.begin(), more.morphs.end());
    for (uint32_t i : more.i) mesh.i.push_back(vertices + i);
    mesh.parts = parts;
}

namespace {
void skirtWeights(Surf& skirt);
}

SkinnedMesh CharacterLib::person(const PersonSpec& spec) const {
    SkinnedMesh out;
    const BodyData* B = body(spec.build, spec.face);
    if (!B) return out;

    struct Piece {
        Proxy proxy;
        std::wstring texture, normal;
        Vec3 tint;
        int slot;
        bool cutout;
        float rough;
        Vec3 legs;
        bool moves = true, mouth = false;   // segue le espressioni; sta dentro la bocca e gira con la testa
        int metal = -1;
        Vec3 outer;
        bool skirt = false;
        float squeeze = 0, pale = 0;
    };
    std::vector<Piece> pieces;
    auto exists = [](const std::wstring& path) { return GetFileAttributesW(path.c_str()) != INVALID_FILE_ATTRIBUTES; };
    auto add = [&](const std::wstring& group, const std::wstring& name, const std::wstring& texture, const Vec3& tint, int slot,
                   bool cutout, float rough) {
        const std::wstring folder = data->dir + group + L"\\" + name + L"\\";
        Piece piece{{}, data->dir + group + L"\\" + texture, L"", tint, slot, cutout, rough};
        if (!loadProxy(folder, name, piece.proxy)) {
            logf("Personaggi scolpiti: capo mancante %ls", name.c_str());
            return;
        }
        const std::wstring normal = folder + name + L"_normal.png";
        if (!cutout && exists(normal)) piece.normal = normal;
        pieces.push_back(std::move(piece));
    };
    for (const Worn& worn : spec.wear) {
        const std::wstring n = worn.name;
        const size_t before = pieces.size();
        add(L"clothes", n, n + L"\\" + n + L"_diffuse.png", worn.tint, TINT_CLOTH, false, n.rfind(L"shoes", 0) == 0 ? 0.55f : 0.86f);
        if (pieces.size() > before) {
            Piece& added = pieces.back();
            added.legs = worn.legs;
            added.metal = worn.metal;
            added.outer = worn.outer;
            added.skirt = worn.skirt;
            added.squeeze = worn.squeeze;
            added.pale = worn.pale;
            if (worn.metal >= 0) added.texture.clear(), added.normal.clear(), added.moves = false;
        }
    }
    if (spec.hair) add(L"hair", spec.hair, std::wstring(spec.hair) + L"\\" + spec.hair + L"_diffuse.png", spec.hairTint, TINT_HAIR, true, 0.55f);
    if (spec.brows) add(L"eyebrows", spec.brows, std::wstring(spec.brows) + L"\\" + spec.brows + L".png", spec.hairTint, TINT_HAIR, true, 0.7f);
    if (spec.eyes) {
        add(L"eyes", L"low-poly", std::wstring(L"materials\\") + spec.eyes + L".png", Vec3(1, 1, 1), TINT_ARMOR, true, 0.12f);
        if (!pieces.empty()) pieces.back().moves = false;   // il globo non segue le palpebre
    }
    if (spec.lashes) {
        add(L"eyelashes", spec.lashes, std::wstring(spec.lashes) + L"\\" + spec.lashes + L".png", spec.hairTint * 0.4f, TINT_HAIR, true, 0.7f);
        for (const wchar_t* part : {L"teeth", L"tongue"}) {
            const bool teeth = part[1] == L'e';
            const size_t before = pieces.size();
            add(part, teeth ? L"teeth_base" : L"tongue01", teeth ? L"teeth_base\\teeth.png" : L"tongue01\\tongue01_diffuse.png",
                Vec3(0.75f, 0.72f, 0.68f), TINT_SKIN, false, 0.35f);
            if (pieces.size() > before) pieces.back().mouth = true;
        }
    }

    // La pelle coperta dai vestiti non si disegna: non puo bucarli.
    std::vector<bool> hidden(data->base.v.size(), false);
    for (const Piece& piece : pieces)
        for (int i : piece.proxy.hidden)
            if (i >= 0 && i < (int)hidden.size()) hidden[i] = true;
    if (spec.skinParts != SKIN_NONE) {
        std::vector<Obj::Tri> tris;
        for (const Obj::Tri& t : data->base.tri) {
            if (hidden[t.v[0]] || hidden[t.v[1]] || hidden[t.v[2]]) continue;
            if (spec.skinParts != SKIN_ALL) {
                bool keep = true;
                for (int i : t.v) {
                    const Weights& w = B->skin.w[B->vertexOf[i]];
                    keep = keep && headness(w) + (spec.skinParts == SKIN_HEAD_HANDS ? handness(w) : 0.0f) > 0.35f;
                }
                if (!keep) continue;
            }
            Obj::Tri mapped = t;
            for (int& i : mapped.v) i = B->vertexOf[i];
            tris.push_back(mapped);
        }
        addTextured(out, B->skin.p, B->skin.w, tris, data->base.vt, spec.skinTint, TINT_SKIN, data->dir + L"skins\\" + spec.skin, L"",
                    false, 0.58f, spec.skinPale, spec.grime * 0.6f, B->faceOf, B->faceDelta);
        if (!out.parts.empty()) out.parts.back().blur = 0.35f;
    }
    for (const Piece& piece : pieces) {
        const Proxy& proxy = piece.proxy;
        std::vector<Vec3> p(proxy.refs.size());
        std::vector<Weights> w(proxy.refs.size());
        Vec3 scale(1, 1, 1);
        float* axis[3] = {&scale.x, &scale.y, &scale.z};
        for (int k = 0; k < 3; k++) {
            if (proxy.scaleDen[k] <= 0) continue;
            const Vec3 d = B->morphed[proxy.scaleA[k]] - B->morphed[proxy.scaleB[k]];
            const float along[3] = {d.x, d.y, d.z};
            *axis[k] = std::fabs(along[k]) / proxy.scaleDen[k];
        }
        std::vector<Influence> mixed;
        for (size_t i = 0; i < proxy.refs.size(); i++) {
            const Proxy::Ref& r = proxy.refs[i];
            Vec3 at = r.off * scale;
            mixed.clear();
            for (int k = 0; k < 3; k++) {
                if (r.i[k] < 0 || r.i[k] >= (int)B->morphed.size()) continue;
                at += B->morphed[r.i[k]] * r.w[k];
                if (r.w[k] <= 0) continue;
                for (const Influence& in : data->influences[r.i[k]]) mixed.push_back({in.bone, in.w * r.w[k]});
            }
            p[i] = B->poser.apply(B->convert(at), mixed, w[i]);
            if (piece.mouth) w[i] = only(B_HEAD);
            if (piece.metal >= 0 && headness(w[i]) > 0.4f) w[i] = only(B_HEAD);   // un elmo non si piega col collo
            if (piece.squeeze > 0 && arm(w[i]) < 0.45f) {
                const float k = 1.0f - piece.squeeze * smooth01((p[i].y - 1.05f) / 0.08f) * smooth01((1.64f - p[i].y) / 0.05f);
                p[i].x *= k;
                p[i].z *= k;
            }
            if (piece.skirt && arm(w[i]) < 0.3f && p[i].y < 1.04f) {
                Surf one;
                one.p = {p[i]};
                one.w = {w[i]};
                skirtWeights(one);
                const float below = smooth01((1.04f - p[i].y) / 0.14f);
                for (int b = 0; b < kBones; b++) w[i][b] = lerpf(w[i][b], one.w[0][b], below);
            }
        }
        // Sopracciglia e capelli seguono il viso come i vertici del corpo a cui sono cuciti; gli occhi stanno fermi.
        std::vector<int> moves(p.size(), -1);
        std::vector<Vec3> offsets;
        if (piece.moves)
            for (size_t i = 0; i < proxy.refs.size(); i++) {
                const Proxy::Ref& r = proxy.refs[i];
                Vec3 sum[EXPR_COUNT];
                bool any = false;
                for (int k = 0; k < 3; k++) {
                    const int m = r.i[k] >= 0 && r.i[k] < (int)data->movingOf.size() ? data->movingOf[r.i[k]] : -1;
                    if (m < 0 || r.w[k] == 0) continue;
                    any = true;
                    for (int e = 0; e < EXPR_COUNT; e++) sum[e] += B->faceDelta[m * EXPR_COUNT + e] * r.w[k];
                }
                if (!any) continue;
                moves[i] = (int)(offsets.size() / EXPR_COUNT);
                offsets.insert(offsets.end(), sum, sum + EXPR_COUNT);
            }
        const size_t firstVertex = out.v.size();
        // La maglia che va sotto l'armatura: dietro i teli della sopravveste si toglie, o sbuca fra le gambe.
        std::vector<Obj::Tri> shown = proxy.obj.tri;
        if (piece.squeeze > 0)
            shown.erase(std::remove_if(shown.begin(), shown.end(), [&](const Obj::Tri& t) {
                            const Vec3 c = (p[t.v[0]] + p[t.v[1]] + p[t.v[2]]) * (1.0f / 3.0f);
                            const float half = lerpf(0.100f, 0.152f, saturate((1.012f - c.y) / 0.427f));
                            return c.y > 0.55f && c.y < 1.035f && std::fabs(c.x) < half + 0.004f;
                        }), shown.end());
        addTextured(out, p, w, shown, proxy.obj.vt, piece.tint, piece.slot, piece.texture, piece.normal, piece.cutout,
                    piece.rough, piece.slot == TINT_HAIR && spec.hairPale > 0 ? 1.0f + spec.hairPale : piece.pale, piece.slot == TINT_CLOTH ? spec.grime : 0.0f,
                    moves, offsets);
        if (piece.metal >= 0)
            for (size_t i = firstVertex; i < out.v.size(); i++) {
                SkinVertex& v = out.v[i];
                v.mat = (v.mat & ~0xFFu) | (uint32_t)piece.metal;
                const Vec3 d = v.p - B->head;
                const float x = d.x / (B->headHalf.x * 1.32f), y = d.y / (B->headHalf.y * 1.30f), z = d.z / (B->headHalf.z * 1.32f);
                if (piece.outer.x + piece.outer.y + piece.outer.z > 0 && x * x + y * y + z * z > 1) v.c = packColor(piece.outer);
            }
        // Occhi, sopracciglia, ciglia e bocca restano nitidi; i peli sottili con la soglia piena da lontano sparirebbero.
        const bool brow = piece.texture.find(L"eyebrow") != std::wstring::npos, lash = piece.texture.find(L"eyelashes") != std::wstring::npos;
        if (!out.parts.empty() && (brow || lash || !piece.moves || piece.mouth)) {
            out.parts.back().blur = 0.2f;
            if (brow || lash) out.parts.back().threshold = brow ? 0.2f : 0.34f;
        }
        if (piece.legs.x + piece.legs.y + piece.legs.z > 0 && !p.empty()) {
            // I pantaloni: la parte bassa del capo, vicino all'asse (le maniche stanno piu in fuori).
            Vec3 lo = p[0], hi = p[0];
            for (const Vec3& q : p)
                lo = Vec3(minf(lo.x, q.x), minf(lo.y, q.y), 0), hi = Vec3(maxf(hi.x, q.x), maxf(hi.y, q.y), 0);
            const float waist = lo.y + 0.57f * (hi.y - lo.y), middle = 0.5f * (lo.x + hi.x), side = 0.39f * (hi.x - lo.x);
            const uint32_t color = packColor(piece.legs);
            for (size_t i = firstVertex; i < out.v.size(); i++)
                if (out.v[i].p.y < waist && std::fabs(out.v[i].p.x - middle) < side) out.v[i].c = color;
        }
    }
    return out;
}

// ---------------------------------------------------------------- L'armatura

namespace {

float leg(const Weights& w) {
    return w[B_HIPR] + w[B_KNR] + w[B_HIPL] + w[B_KNL] + w[B_KNHR] + w[B_KNHL] + w[B_FOOTR] + w[B_FOOTL] + w[B_BALLR] + w[B_BALLL];
}

// Estensione orizzontale del tronco a una certa altezza (per cingerlo con fasce).
void girth(const Surf& s, float y, float& halfX, float& zBack, float& zFront) {
    halfX = 0.12f;
    zBack = -0.09f;
    zFront = 0.10f;
    for (size_t i = 0; i < s.p.size(); i++) {
        if (std::fabs(s.p[i].y - y) > 0.025f || arm(s.w[i]) > 0.15f) continue;
        halfX = maxf(halfX, std::fabs(s.p[i].x));
        zBack = minf(zBack, s.p[i].z);
        zFront = maxf(zFront, s.p[i].z);
    }
}

// Scarpa d'arme: sezioni che seguono l'ingombro del piede, a lamine, chiusa a punta e al tallone.
void sabaton(SkinnedMesh& out, const Surf& skin, float m, const Weights& w, const Vec3& steel) {
    float z0 = 1e9f, z1 = -1e9f;
    for (size_t i = 0; i < skin.p.size(); i++)
        if (skin.p[i].y < 0.09f && skin.p[i].x * m > 0) {
            z0 = minf(z0, skin.p[i].z);
            z1 = maxf(z1, skin.p[i].z);
        }
    if (z0 >= z1) return;
    constexpr int kRings = 16;
    float cx[kRings], half[kRings], top[kRings];
    const float stride = (z1 - z0) / (kRings - 1);
    for (int j = 0; j < kRings; j++) {
        const float z = z0 + stride * j;
        float lo = 1e9f, hi = -1e9f, up = 0.035f;
        for (size_t i = 0; i < skin.p.size(); i++) {
            const Vec3& p = skin.p[i];
            if (p.y > 0.10f || p.x * m <= 0 || std::fabs(p.z - z) > stride) continue;
            lo = minf(lo, p.x);
            hi = maxf(hi, p.x);
            up = maxf(up, p.y);
        }
        if (lo > hi) lo = hi = m * 0.122f;
        cx[j] = (lo + hi) * 0.5f;
        half[j] = (hi - lo) * 0.5f;
        top[j] = z < 0.02f ? maxf(up, 0.135f) : up;   // alla caviglia sale sotto la gambiera
    }
    for (int pass = 0; pass < 2; pass++)
        for (int j = 1; j + 1 < kRings; j++) {
            cx[j] = (cx[j - 1] + cx[j] * 2 + cx[j + 1]) * 0.25f;
            half[j] = (half[j - 1] + half[j] * 2 + half[j + 1]) * 0.25f;
            top[j] = (top[j - 1] + top[j] * 2 + top[j + 1]) * 0.25f;
        }
    Surf s = grid(28, kRings + 1, w, [&](float u, float v) {
        const int ring = (int)(v * (kRings + 1) + 0.5f);
        const int j = std::max(0, std::min(kRings - 1, ring - 1));
        const float cap = ring == 0 || ring == kRings + 1 ? 0.30f : 1.0f;
        const float z = z0 + stride * j + (ring == 0 ? -0.012f : (ring == kRings + 1 ? 0.014f : 0.0f));
        const float pad = 0.009f + (j > 5 && j % 2 ? 0.004f : 0.0f);
        const float a = u * TAU, ca = std::cos(a), sa = std::sin(a), middle = top[j] * 0.34f;
        const float sx = std::copysign(std::pow(std::fabs(ca), 0.7f), ca), sy = std::copysign(std::pow(std::fabs(sa), 0.7f), sa);
        const float y = middle + sy * (sa >= 0 ? top[j] + pad - middle : middle - 0.002f) * cap;
        return Vec3(cx[j] + sx * (half[j] + pad) * cap, y, z);
    });
    faceAway(s, {m * 0.122f, 0.045f, (z0 + z1) * 0.5f});
    emit(out, s, MAT_STEEL, steel * 0.92f);
}

// Sopravveste: due teli dalla cintura, che seguono un po' le cosce.
void tabard(SkinnedMesh& out, const Surf& skin, const Vec3& cloth, const Vec3& gold, MatId fabric = MAT_CLOTH) {
    float front = -1e9f, back = 1e9f, beltFront = 0;
    for (float y : {1.02f, 0.94f, 0.86f, 0.76f}) {
        float x, b, f;
        girth(skin, y, x, b, f);
        if (y == 1.02f) beltFront = f;
        front = maxf(front, f);
        back = minf(back, b);
    }
    float x, beltBack, f;
    girth(skin, 1.02f, x, beltBack, f);
    for (int face = 0; face < 2; face++) {
        const float dir = face ? -1.0f : 1.0f;
        const float start = face ? beltBack - 0.032f : beltFront + 0.032f;
        const float reach = face ? back - 0.050f : front + 0.052f;
        Surf s = grid(10, 12, only(B_ROOT), [&](float u, float v) {
            const float across = u * 2 - 1, width = lerpf(0.100f, 0.152f, v);
            const float z = lerpf(start, reach, smooth01(v * 3.0f)) + dir * (0.020f * v - 0.014f * across * across)
                          + dir * 0.006f * std::sin(across * 9.0f) * v;   // pieghe
            return Vec3(across * width, lerpf(1.012f, 0.585f, v), z);
        });
        for (size_t i = 0; i < s.p.size(); i++) {   // ogni meta segue la sua gamba
            const float v = saturate((1.012f - s.p[i].y) / 0.427f), right = smooth01(s.p[i].x / 0.14f + 0.5f);
            Weights w{};
            w[B_HIPR] = 0.75f * v * right;
            w[B_HIPL] = 0.75f * v * (1 - right);
            w[B_ROOT] = 1 - w[B_HIPR] - w[B_HIPL];
            s.w[i] = w;
        }
        faceAway(s, {0, 0.8f, (beltFront + beltBack) * 0.5f});
        emit(out, s, fabric, cloth);
        rim(out, s, 0.004f, 0.012f, fabric == MAT_CLOTH ? MAT_STEEL : fabric, gold);
    }
}

// Stemmi dipinti sul petto, sopra la superficie della corazza.
template <class F>
void emblem(SkinnedMesh& out, F&& surface, int kind) {
    auto band = [&](float a0, float a1, float y0, float y1, float lift, const Vec3& tint) {
        Surf s = grid(8, 8, only(B_TORSO), [&](float u, float v) { return surface(lerpf(a0, a1, u), lerpf(y1, y0, v), lift); });
        faceAway(s, {0, 1.29f, 0});
        emit(out, s, MAT_CLOTH, tint, TINT_TRIM);
    };
    // Un braccio di croce dal centro: si allarga verso la punta; 'notch' la incava (le otto punte).
    auto limb = [&](float da, float dy, float narrow, float wide, float notch, float lift, const Vec3& tint) {
        Surf s = grid(10, 8, only(B_TORSO), [&](float u, float v) {
            const float side = u * 2 - 1, reach = v * (1.0f - notch * (1.0f - std::fabs(side)) * v * v), half = lerpf(narrow, wide, v);
            const float a = da != 0 ? da * reach : side * half / 0.19f, y = 1.322f + (dy != 0 ? dy * reach : side * half);
            return surface(a, y, lift);
        });
        faceAway(s, {0, 1.29f, 0});
        emit(out, s, MAT_CLOTH, tint, TINT_TRIM);
    };
    if (kind == 1) {   // la croce rossa di Santo Stefano, a otto punte, su campo bianco
        band(-0.78f, 0.78f, 1.175f, 1.455f, 0.004f, {0.92f, 0.90f, 0.84f});
        const Vec3 red(0.78f, 0.03f, 0.02f);
        for (float s : {-1.0f, 1.0f}) {
            limb(0, s * 0.130f, 0.010f, 0.060f, 0.36f, 0.008f, red);
            limb(s * 0.70f, 0, 0.010f, 0.060f, 0.36f, 0.009f, red);
        }
    } else if (kind == 3) {   // la croce bianca di Pisa, con le tre palle a ogni punta
        const Vec3 white(1.45f, 1.42f, 1.32f);
        for (float s : {-1.0f, 1.0f}) {
            limb(0, s * 0.112f, 0.011f, 0.046f, 0, 0.008f, white);
            limb(s * 0.56f, 0, 0.011f, 0.046f, 0, 0.009f, white);
        }
        auto dot_ = [&](float a, float y) {
            Surf s = grid(12, 4, only(B_TORSO), [&](float u, float v) {
                const float t = u * TAU, r = v * 0.016f;
                return surface(a + std::cos(t) * r / 0.19f, y + std::sin(t) * r, 0.011f);
            });
            faceAway(s, {0, 1.29f, 0});
            emit(out, s, MAT_CLOTH, white, TINT_TRIM);
        };
        for (float s : {-1.0f, 1.0f}) {
            dot_(0, 1.322f + s * 0.131f);
            dot_(s * 0.67f, 1.322f);
            for (float side : {-1.0f, 1.0f}) {
                dot_(side * 0.25f, 1.322f + s * 0.118f);
                dot_(s * 0.59f, 1.322f + side * 0.048f);
            }
        }
    } else if (kind == 2) {   // le fasce delle due parti del Gioco: Tramontana e Mezzogiorno
        band(-0.62f, -0.14f, 1.10f, 1.44f, 0.005f, {0.62f, 0.05f, 0.03f});
        band(0.14f, 0.62f, 1.10f, 1.44f, 0.005f, {0.05f, 0.14f, 0.56f});
    }
}

// Corazza a sezioni: petto bombato, vita stretta, nervatura davanti. Ogni sezione contiene il corpo.
void cuirass(SkinnedMesh& out, const Surf& skin, const Vec3& steel, const Vec3& gold, int badge) {
    constexpr int kRings = 8;
    const float ys[kRings] = {1.072f, 1.130f, 1.200f, 1.270f, 1.335f, 1.395f, 1.445f, 1.496f};
    const float wide[kRings] = {0.190f, 0.176f, 0.188f, 0.202f, 0.206f, 0.200f, 0.190f, 0.150f};
    const float chest[kRings] = {0.018f, 0.018f, 0.028f, 0.040f, 0.044f, 0.038f, 0.028f, 0.016f};
    constexpr float kRound = 0.82f;   // esponente della sezione (1 = ellisse)
    float half[kRings], front[kRings], back[kRings];
    for (int k = 0; k < kRings; k++) {
        float x, b, f;
        girth(skin, minf(ys[k], 1.46f), x, b, f);
        half[k] = minf(maxf(x + 0.030f, 0.150f), wide[k]);
        front[k] = minf(f + chest[k], 0.19f);
        back[k] = maxf(b - 0.030f, -0.165f);
    }
    for (int k = 1; k + 1 < kRings; k++) {
        front[k] = (front[k - 1] + front[k] * 2 + front[k + 1]) * 0.25f;
        back[k] = (back[k - 1] + back[k] * 2 + back[k + 1]) * 0.25f;
    }
    // Dove il corpo sporge, la sezione si allarga fino a contenerlo.
    for (int k = 0; k < kRings; k++) {
        const float cz = (front[k] + back[k]) * 0.5f, hz = (front[k] - back[k]) * 0.5f;
        float grow = 1;
        for (size_t i = 0; i < skin.p.size(); i++) {
            const Vec3& p = skin.p[i];
            if (std::fabs(p.y - ys[k]) > 0.036f || arm(skin.w[i]) > 0.25f || std::fabs(p.x) > wide[k] + 0.02f) continue;
            const float n = std::pow(std::fabs(p.x) / half[k], 2 / kRound) + std::pow(std::fabs(p.z - cz) / hz, 2 / kRound);
            grow = maxf(grow, std::pow(n, kRound * 0.5f) * 1.09f);
        }
        grow = minf(grow, 1.25f);
        half[k] = minf(half[k] * grow, wide[k] + 0.012f);
        front[k] = cz + hz * grow;
        back[k] = cz - hz * grow;
    }
    auto surface = [&](float a, float y, float lift) {   // a = 0 guarda avanti
        int k = 0;
        while (k < kRings - 2 && y > ys[k + 1]) k++;
        const float t = saturate((y - ys[k]) / (ys[k + 1] - ys[k]));
        const float hx = lerpf(half[k], half[k + 1], t) + lift, zf = lerpf(front[k], front[k + 1], t) + lift;
        const float zb = lerpf(back[k], back[k + 1], t) - lift, cz = (zf + zb) * 0.5f;
        const float sa = std::sin(a), ca = std::cos(a);
        const float x = std::copysign(std::pow(std::fabs(sa), kRound), sa) * hx;
        float z = cz + std::copysign(std::pow(std::fabs(ca), kRound), ca) * (zf - zb) * 0.5f;
        if (ca > 0) z += maxf(0.0f, 1 - std::fabs(x) / 0.060f) * 0.016f * smooth01((1.44f - y) / 0.10f);
        return Vec3(x, y, z);
    };
    // Il bordo alto segue le spalle: piu basso ai fianchi, scollato davanti.
    Surf s = grid(44, 24, only(B_TORSO), [&](float u, float v) {
        const float a = (u - 0.5f) * TAU, sa = std::sin(a), ca = maxf(0.0f, std::cos(a));
        const float top = ys[kRings - 1] - 0.045f * sa * sa - 0.010f * ca * ca;
        return surface(a, lerpf(top, ys[0], v), 0);
    });
    faceAway(s, {0, 1.29f, 0});
    emit(out, s, MAT_STEEL, steel);
    rim(out, s, 0.009f, 0.016f, MAT_STEEL, gold);
    // Il filetto a V sul petto.
    for (float m : {-1.0f, 1.0f}) {
        Surf line = grid(14, 1, only(B_TORSO), [&](float u, float v) {
            const float a = m * lerpf(0.92f, 0.0f, u), y = lerpf(1.425f, 1.245f, u) - v * 0.016f;
            return surface(a, y, 0.0035f);
        });
        faceAway(line, {0, 1.29f, 0});
        if (!badge) emit(out, line, MAT_STEEL, gold, TINT_TRIM);   // il filetto a V dove non c'e stemma
    }
    emblem(out, surface, badge);
}

// Gorgiera a lamine, che entra sotto l'elmo.
void gorget(SkinnedMesh& out, float headZ, const Vec3& steel, const Vec3& gold) {
    Surf s = grid(36, 8, only(B_TORSO), [&](float u, float v) {
        const float a = u * TAU, y = lerpf(1.466f, 1.632f, v);
        const float flare = std::pow(1 - v, 2.0f) * 0.036f + ((int)(v * 8 + 0.5f) % 2 ? 0.004f : 0.0f);
        const float z = lerpf(0.000f, headZ - 0.026f, smooth01(v));
        return Vec3(std::sin(a) * (0.082f + flare), y, z + std::cos(a) * (0.092f + flare * 0.6f));
    });
    for (size_t i = 0; i < s.p.size(); i++) s.w[i] = blend(B_HEAD, saturate((s.p[i].y - 1.50f) / 0.13f) * 0.6f, B_TORSO);
    faceAway(s, {0, 1.55f, headZ - 0.02f});
    emit(out, s, MAT_STEEL, steel);
    rim(out, s, 0.006f, 0.009f, MAT_STEEL, gold);
}

// La gonna segue il bacino in alto, poi cosce e stinchi di lato.
void skirtWeights(Surf& skirt) {
    for (size_t i = 0; i < skirt.p.size(); i++) {
        const Vec3& p = skirt.p[i];
        const float right = smooth01(p.x / 0.24f + 0.5f), legs = smooth01((1.0f - p.y) / 0.40f) * 0.85f;
        const float low = smooth01((0.56f - p.y) / 0.30f) * 0.65f;
        Weights w{};
        w[B_HIPR] = legs * (1 - low) * right;
        w[B_KNR] = legs * low * right;
        w[B_HIPL] = legs * (1 - low) * (1 - right);
        w[B_KNL] = legs * low * (1 - right);
        w[B_ROOT] = 1 - w[B_HIPR] - w[B_KNR] - w[B_HIPL] - w[B_KNL];
        skirt.w[i] = w;
    }
}

// Tonaca: busto e maniche dalla forma del corpo, gonna lunga che segue le gambe.
void robeShell(SkinnedMesh& out, const Surf& skin, const Vec3& cloth, const Vec3& trim) {
    Surf upper = clip(skin, [](const Vec3& p, const Weights& w) {
        const float covered = maxf(p.y - 0.97f, arm(w) - 0.5f);
        return minf(covered, minf(0.55f - headness(w), 0.5f - handness(w)));
    });
    shell(upper, 0.042f, 18);
    emit(out, upper, MAT_WOOL, cloth);

    for (int side = 0; side < 2; side++) {
        const float m = side ? -1.0f : 1.0f;
        Surf sleeve = grid(24, 8, only(side ? B_ELL : B_ELR), [&](float u, float v) {
            const float a = u * TAU, y = lerpf(1.20f, 0.975f, v), r = 0.062f + 0.050f * v * v;
            const float fold = 1.0f + 0.07f * std::sin(a * 7.0f) * v;
            return Vec3(m * lerpf(0.28f, 0.302f, v) + std::cos(a) * r * fold, y - (std::sin(a) < 0 ? 0.035f * v * -std::sin(a) : 0.0f),
                        std::sin(a) * r * fold);
        });
        faceAway(sleeve, {m * 0.29f, 1.09f, 0});
        emit(out, sleeve, MAT_WOOL, cloth);
        rim(out, sleeve, 0.004f, 0.016f, MAT_WOOL, trim);
    }

    float x0, back0, front0;
    girth(skin, 1.0f, x0, back0, front0);
    const float cz = (front0 + back0) * 0.5f, hz = (front0 - back0) * 0.5f;
    Surf skirt = grid(64, 18, only(B_ROOT), [&](float u, float v) {
        const float a = u * TAU, y = lerpf(1.075f, 0.085f, v);
        const float flare = std::pow(v, 0.8f), fold = 1.0f + 0.09f * std::sin(a * 13.0f + std::sin(a * 5.0f)) * v;
        const float rx = lerpf(x0 + 0.032f, 0.285f, flare) * fold, rz = lerpf(hz + 0.034f, 0.255f, flare) * fold;
        return Vec3(std::cos(a) * rx, y, cz + std::sin(a) * rz);
    });
    skirtWeights(skirt);
    faceAway(skirt, {0, 0.6f, cz});
    emit(out, skirt, MAT_WOOL, cloth);
    rim(out, skirt, 0.005f, 0.028f, MAT_WOOL, trim);

    // Cordone in vita.
    Surf cord = grid(48, 3, only(B_ROOT), [&](float u, float v) {
        const float a = u * TAU, bulge = std::sin(v * PI) * 0.010f;
        return Vec3(std::cos(a) * (x0 + 0.040f + bulge), 1.062f - v * 0.038f, cz + std::sin(a) * (hz + 0.042f + bulge));
    });
    faceAway(cord, {0, 1.04f, cz});
    emit(out, cord, MAT_LEATHER, trim * 0.7f);
}

// Vestito estivo: corpetto senza maniche e gonna a pieghe fino al ginocchio.
void dressShell(SkinnedMesh& out, const Surf& skin, const Vec3& cloth, const Vec3& trim) {
    Surf upper = clip(skin, [](const Vec3& p, const Weights& w) {
        const float torso = minf(minf(p.y - 0.97f, 1.515f - p.y), 0.45f - arm(w));
        const float sleeve = minf(p.y - 1.395f, arm(w) - 0.45f);   // manichette sulle spalle
        return minf(maxf(torso, sleeve), 0.5f - headness(w));
    });
    shell(upper, 0.014f, 8);
    emit(out, upper, MAT_CLOTH, cloth);
    rim(out, upper, 0.004f, 0.012f, MAT_CLOTH, trim);
    float x0, back0, front0;
    girth(skin, 1.0f, x0, back0, front0);
    const float cz = (front0 + back0) * 0.5f, hz = (front0 - back0) * 0.5f;
    Surf skirt = grid(64, 14, only(B_ROOT), [&](float u, float v) {
        const float a = u * TAU, y = lerpf(1.06f, 0.56f, v);
        const float flare = std::pow(v, 0.8f), fold = 1.0f + 0.10f * std::sin(a * 15.0f + std::sin(a * 4.0f)) * v;
        const float rx = lerpf(x0 + 0.018f, x0 + 0.115f, flare) * fold, rz = lerpf(hz + 0.020f, hz + 0.120f, flare) * fold;
        return Vec3(std::cos(a) * rx, y, cz + std::sin(a) * rz);
    });
    skirtWeights(skirt);
    faceAway(skirt, {0, 0.8f, cz});
    emit(out, skirt, MAT_CLOTH, cloth);
    rim(out, skirt, 0.004f, 0.022f, MAT_CLOTH, trim);
    Surf sash = grid(48, 3, only(B_ROOT), [&](float u, float v) {
        const float a = u * TAU, bulge = std::sin(v * PI) * 0.008f;
        return Vec3(std::cos(a) * (x0 + 0.030f + bulge), 1.085f - v * 0.042f, cz + std::sin(a) * (hz + 0.032f + bulge));
    });
    faceAway(sash, {0, 1.06f, cz});
    emit(out, sash, MAT_CLOTH, trim);
}

// Grembiule da fornaia: pettorina con le spalline, fascia in vita e telo lungo davanti.
void apronShell(SkinnedMesh& out, const Surf& skin, const Vec3& colour) {
    float x0, back0, front0, x1, back1, front1;
    girth(skin, 1.0f, x0, back0, front0);
    girth(skin, 0.91f, x1, back1, front1);
    const float wide = maxf(x0, x1), front = maxf(front0, front1), back = minf(back0, back1);
    const float cz = (front + back) * 0.5f, hz = (front - back) * 0.5f;
    float waist, waistBack, waistFront;   // la vita, piu' stretta dei fianchi
    girth(skin, 1.05f, waist, waistBack, waistFront);
    // La pettorina e' un telo appeso: a ogni quota sta davanti al punto piu' sporgente che ha sopra, cosi' la
    // camicetta non la taglia.
    constexpr int kAcross = 10, kDown = 12;
    const float high = 1.345f, low = 1.050f;
    auto halfAt = [](float v) { return lerpf(0.090f, 0.128f, v); };
    float hang[kAcross + 1][kDown + 1];
    for (int i = 0; i <= kAcross; i++) {
        float reach = 0.0f;
        for (int j = 0; j <= kDown; j++) {
            const float v = (float)j / kDown, x = (i / (float)kAcross * 2 - 1) * halfAt(v), y = lerpf(high, low, v);
            for (size_t n = 0; n < skin.p.size(); n++) {
                const Vec3& p = skin.p[n];
                if (std::fabs(p.x - x) < 0.022f && std::fabs(p.y - y) < 0.022f && arm(skin.w[n]) < 0.3f) reach = maxf(reach, p.z);
            }
            const float onto = cz + hz + 0.070f;   // dove comincia il telo di sotto
            hang[i][j] = lerpf(onto, maxf(reach + 0.058f, onto), smooth01((y - 1.07f) / 0.13f));
        }
    }
    auto bibPoint = [&](float u, float v) {
        const int i = std::min((int)(u * kAcross + 0.5f), kAcross), j = std::min((int)(v * kDown + 0.5f), kDown);
        return Vec3((u * 2 - 1) * halfAt(v), lerpf(high, low, v), hang[i][j]);
    };
    Surf bib = grid(kAcross, kDown, only(B_TORSO), bibPoint);
    for (size_t i = 0; i < bib.p.size(); i++) bib.w[i] = blend(B_TORSO, smooth01((bib.p[i].y - 1.05f) / 0.12f), B_ROOT);
    faceAway(bib, {0, 1.2f, cz});
    emit(out, bib, MAT_WOOL, colour);
    rim(out, bib, 0.004f, 0.014f, MAT_WOOL, colour * 0.72f);
    // Le spalline: dagli angoli della pettorina, sopra le spalle, fino alla vita sulla schiena.
    float top = 1.38f, chest = 0.10f;
    for (size_t i = 0; i < skin.p.size(); i++) {
        const Vec3& p = skin.p[i];
        if (std::fabs(std::fabs(p.x) - 0.10f) > 0.02f || arm(skin.w[i]) > 0.3f || headness(skin.w[i]) > 0.3f) continue;
        top = maxf(top, p.y);
        if (std::fabs(p.y - 1.32f) < 0.02f) chest = maxf(chest, p.z);
    }
    for (float side : {-1.0f, 1.0f}) {
        std::vector<Vec3> path;
        const Vec3 a = bibPoint(side > 0 ? 0.92f : 0.08f, 0.0f), b(side * 0.120f, top + 0.060f, maxf(a.z - 0.02f, chest * 0.8f)),
            c(side * 0.100f, top + 0.045f, waistBack - 0.052f), d(side * 0.030f, 1.06f, waistBack - 0.036f);
        for (int i = 0; i <= 16; i++) {
            const float t = i / 16.0f, s = 1 - t;
            path.push_back(a * (s * s * s) + b * (3 * s * s * t) + c * (3 * s * t * t) + d * (t * t * t));
        }
        Surf strap = grid(6, 16, only(B_TORSO), [&](float u, float v) {
            const int i = (int)(v * 16 + 0.5f);
            return path[i] + Vec3(std::cos(u * TAU) * 0.018f, 0, std::sin(u * TAU) * 0.007f);
        });
        emit(out, strap, MAT_WOOL, colour * 0.9f);
    }    // La fascia segue la vita, che e' piu' stretta dei fianchi.
    const float wz = (waistFront + waistBack) * 0.5f, wh = (waistFront - waistBack) * 0.5f;
    Surf band = grid(48, 3, only(B_ROOT), [&](float u, float v) {
        const float a = u * TAU, bulge = std::sin(v * PI) * 0.006f;
        return Vec3(std::cos(a) * (waist + 0.030f + bulge), 1.070f - v * 0.048f, wz + std::sin(a) * (wh + 0.040f + bulge));
    });
    faceAway(band, {0, 1.045f, wz});
    emit(out, band, MAT_WOOL, colour * 0.82f);
    Surf cloth = grid(24, 14, only(B_ROOT), [&](float u, float v) {
        const float a = lerpf(0.36f, PI - 0.36f, u), y = lerpf(1.05f, 0.44f, v);
        const float fold = 1.0f + 0.05f * std::sin(a * 11.0f) * v;
        const float rx = lerpf(wide + 0.054f, wide + 0.095f, v) * fold, rz = lerpf(hz + 0.064f, hz + 0.120f, v) * fold;
        return Vec3(std::cos(a) * rx, y, cz + std::sin(a) * rz);
    });
    skirtWeights(cloth);
    faceAway(cloth, {0, 0.8f, cz});
    emit(out, cloth, MAT_WOOL, colour);
    rim(out, cloth, 0.004f, 0.018f, MAT_WOOL, colour * 0.72f);
}
// Camice: aperto davanti a V, maniche lunghe, fino al ginocchio.
void coatShell(SkinnedMesh& out, const Surf& skin, const Vec3& colour, float hem = 0.53f, float puff = 0.030f) {
    auto opening = [](float y) { return 0.024f + 0.062f * saturate((y - 1.05f) / 0.42f); };
    Surf upper = clip(skin, [&](const Vec3& p, const Weights& w) {
        const float covered = maxf(p.y - 0.97f, arm(w) - 0.5f);
        float keep = minf(covered, minf(0.55f - headness(w), 0.5f - handness(w)));
        if (p.z > 0.0f && arm(w) < 0.5f) keep = minf(keep, std::fabs(p.x) - opening(p.y));
        return keep;
    });
    shell(upper, puff, 3);
    emit(out, upper, MAT_WOOL, colour);
    rim(out, upper, 0.005f, 0.014f, MAT_WOOL, colour * 0.85f);

    float x0, back0, front0, x1, back1, front1;
    girth(skin, 1.0f, x0, back0, front0);
    girth(skin, 0.91f, x1, back1, front1);
    const float wide = maxf(x0, x1), front = maxf(front0, front1), back = minf(back0, back1);
    const float cz = (front + back) * 0.5f, hz = (front - back) * 0.5f, gap = 0.30f;
    Surf skirt = grid(48, 12, only(B_ROOT), [&](float u, float v) {
        const float a = PI * 0.5f + gap + u * (TAU - 2 * gap), y = lerpf(1.03f, hem, v);
        const float flare = std::pow(v, 0.8f), grow = saturate((1.03f - hem) / 0.50f);
        const float rx = lerpf(wide + puff + 0.015f, lerpf(wide + puff + 0.030f, 0.245f, grow), flare),
                    rz = lerpf(hz + puff + 0.018f, lerpf(hz + puff + 0.032f, 0.215f, grow), flare);
        return Vec3(std::cos(a) * rx, y, cz + std::sin(a) * rz);
    });
    skirtWeights(skirt);
    faceAway(skirt, {0, 0.75f, cz});
    emit(out, skirt, MAT_WOOL, colour);
    rim(out, skirt, 0.005f, 0.012f, MAT_WOOL, colour * 0.85f);
}

// Ciocche: strisce sottili che nascono dalla pelle, scendono incurvandosi e si assottigliano.
void strands(SkinnedMesh& out, const Surf& roots, int count, const Vec3& colour, float width, const std::function<Vec3(const Vec3&)>& fall) {
    std::vector<float> area;
    float total = 0;
    for (size_t t = 0; t + 2 < roots.tri.size(); t += 3) {
        const Vec3& a = roots.p[roots.tri[t]];
        total += length(cross(roots.p[roots.tri[t + 1]] - a, roots.p[roots.tri[t + 2]] - a));
        area.push_back(total);
    }
    if (total <= 0) return;
    uint32_t seed = 1234567u;
    auto rnd = [&] {
        seed = seed * 1664525u + 1013904223u;
        return (seed >> 8) / 16777216.0f;
    };
    static const float shade[4] = {0.62f, 0.85f, 1.05f, 1.35f};
    Surf tone[4];
    for (int i = 0; i < count; i++) {
        const size_t k = std::lower_bound(area.begin(), area.end(), rnd() * total) - area.begin();
        const size_t t = std::min(k, area.size() - 1) * 3;
        float u = rnd(), v = rnd();
        if (u + v > 1) {
            u = 1 - u;
            v = 1 - v;
        }
        const uint32_t i0 = roots.tri[t], i1 = roots.tri[t + 1], i2 = roots.tri[t + 2];
        const Vec3 root = roots.p[i0] * (1 - u - v) + roots.p[i1] * u + roots.p[i2] * v;
        const Vec3 normal = normalize(roots.n[i0] * (1 - u - v) + roots.n[i1] * u + roots.n[i2] * v);
        const Vec3 drop = fall(root) * (0.7f + 0.6f * rnd());
        const float len = length(drop);
        if (len < 0.003f) continue;
        const Vec3 jitter((rnd() - 0.5f) * 0.012f, (rnd() - 0.5f) * 0.006f, (rnd() - 0.5f) * 0.012f);
        Vec3 side = cross(drop, normal);
        side = length(side) > 1e-6f ? normalize(side) : Vec3(1, 0, 0);
        Surf& s = tone[i & 3];
        const uint32_t base = (uint32_t)s.p.size();
        for (int seg = 0; seg <= 3; seg++) {
            const float f = seg / 3.0f;
            const Vec3 centre = root + normal * (0.009f * std::sin(f * PI * 0.5f)) + drop * f + jitter * f;
            const float half = width * (1.0f - 0.88f * f);
            for (float e : {-half, half}) {
                s.p.push_back(centre + side * e);
                s.n.push_back(normalize(normal + Vec3(0, 0.25f, 0.1f)));
                s.w.push_back(only(B_HEAD));
            }
        }
        for (int seg = 0; seg < 3; seg++) {
            const uint32_t a = base + seg * 2;
            s.tri.insert(s.tri.end(), {a, a + 1, a + 2, a + 1, a + 3, a + 2});
        }
    }
    for (int i = 0; i < 4; i++) emit(out, tone[i], MAT_CLOTH, colour * shade[i], TINT_HAIR);
}

// Barba: ciocche sulle guance, sul mento e sotto la mascella, lunghe fino a 'length' al centro; e i baffi.
void beardShell(SkinnedMesh& out, const Surf& skin, const Vec3& head, float eyeY, const Vec3& colour, float length_) {
    const float mouth = eyeY - 0.068f, chin = eyeY - 0.118f;
    Surf jaw = clip(skin, [&](const Vec3& p, const Weights& w) {
        const float lips = std::fabs(p.x) < 0.032f ? mouth - 0.019f - p.y : mouth + 0.001f - p.y;
        return minf(minf(w[B_HEAD] - 0.45f, lips), minf(p.y - (chin - 0.022f), p.z - (head.z + 0.004f)));
    });
    // Il corpo della barba e un volume pieno: la mascella ispessita e tirata giu verso la punta.
    Surf body_ = jaw;
    shell(body_, 0.009f, 2);
    for (Vec3& p : body_.p) {
        const float centre = std::sqrt(saturate(1.0f - std::fabs(p.x) / 0.068f)), low = smooth01((mouth - 0.014f - p.y) / 0.040f);
        const float len = length_ * centre * low;
        p.y -= len * (0.35f + 0.65f * centre);
        p.x *= 1.0f - 0.18f * centre * low * saturate(length_ * 6.0f);
        p.z += len * 0.16f + 0.0035f * std::sin(p.x * 620.0f) * low;
    }
    computeNormals(body_);
    emit(out, body_, MAT_WOOL, colour * 0.92f, TINT_HAIR);
    // I fili stanno sopra il volume, scuri e chiari mescolati: cosi la barba ha le ciocche e non sembra un blocco.
    auto fall = [&](const Vec3& r) {
        const float centre = saturate(1.0f - std::fabs(r.x) / 0.066f);
        const float len = 0.016f + 0.30f * length_ * centre;
        return Vec3(-r.x * 0.25f * centre, -len, 0.004f + len * 0.10f);
    };
    strands(out, body_, 620, colour, 0.0018f, fall);
    strands(out, body_, 300, colour * 2.0f, 0.0012f, fall);
    // I baffi stanno sopra il labbro e scendono ai lati: la bocca resta in vista.
    Surf lip = clip(skin, [&](const Vec3& p, const Weights& w) {
        return minf(minf(w[B_HEAD] - 0.45f, minf(p.y - mouth - 0.012f, mouth + 0.021f - p.y)),
                    minf(0.026f - std::fabs(p.x), p.z - (head.z + 0.05f)));
    });
    strands(out, lip, 150, colour, 0.0015f, [](const Vec3& r) { return Vec3(r.x >= 0 ? 0.026f : -0.026f, -0.009f, -0.002f); });
}

// Cappuccio: cala dalla sommita, lascia libero il viso e si appoggia sulle spalle.
void hoodShell(SkinnedMesh& out, const Vec3& head, const Vec3& half, const Vec3& colour) {
    const float rx = half.x + 0.030f, ry = half.y + 0.028f, rz = half.z + 0.030f, turn = 2.0f;
    Surf hood = grid(48, 24, only(B_HEAD), [&](float u, float v) {
        const float open = 0.12f + 0.88f * smooth01(v / 0.24f) * (1.0f - 0.85f * smooth01((v - 0.66f) / 0.26f));
        const float a = PI * 0.5f + open + u * (TAU - 2 * open);
        const float fold = 1.0f + 0.045f * std::sin(a * 9.0f) * v;
        Vec3 p;
        if (v <= 0.62f) {
            const float th = v / 0.62f * turn;
            p = Vec3(head.x + std::cos(a) * rx * std::sin(th) * fold, head.y + ry * std::cos(th),
                     head.z + std::sin(a) * rz * std::sin(th) * fold);
        } else {
            const float s = (v - 0.62f) / 0.38f, ring = std::sin(turn);
            const float x = lerpf(rx * ring, 0.175f, std::pow(s, 1.3f)), z = lerpf(rz * ring, 0.140f, s);
            p = Vec3(std::cos(a) * x * fold, lerpf(head.y + ry * std::cos(turn), 1.470f, s),
                     lerpf(head.z, -0.010f, s) + std::sin(a) * z * fold);
        }
        const float edge = 1.0f - saturate(minf(u, 1 - u) / 0.07f);
        p.z += 0.022f * edge * smooth01(v / 0.2f) * (1.0f - smooth01((v - 0.55f) / 0.3f));
        return p;
    });
    for (size_t i = 0; i < hood.p.size(); i++) {
        const float h = smooth01((hood.p[i].y - (head.y - 0.14f)) / 0.10f);   // sopra il mento segue la testa, o il cranio sbuca
        hood.w[i] = blend(B_HEAD, h, B_TORSO);
    }
    faceAway(hood, {head.x, head.y - 0.02f, head.z - 0.01f});
    emit(out, hood, MAT_WOOL, colour);
    rim(out, hood, 0.006f, 0.016f, MAT_WOOL, colour * 0.7f);
}

}  // namespace

SkinnedMesh CharacterLib::robe(const Look& L, Build build) const {
    SkinnedMesh out;
    const BodyData* b = body(build);
    if (b) robeShell(out, b->skin, L.cloth, L.trim * 0.8f);
    return out;
}

SkinnedMesh CharacterLib::dress(Build build, const Vec3& colour, const Vec3& trim) const {
    SkinnedMesh out;
    const BodyData* b = body(build);
    if (b) dressShell(out, b->skin, colour, trim);
    return out;
}

SkinnedMesh CharacterLib::apron(Build build, const Vec3& colour) const {
    SkinnedMesh out;
    const BodyData* b = body(build);
    if (b) apronShell(out, b->skin, colour);
    return out;
}

SkinnedMesh CharacterLib::beard(Build build, const Vec3& colour, float length, FaceShape face) const {
    SkinnedMesh out;
    const BodyData* b = body(build, face);
    if (!b) return out;
    beardShell(out, b->skin, b->head, b->eyeY, colour, length);
    // La barba si muove con la pelle che ha sotto: ogni suo vertice copia gli spostamenti di quello piu vicino.
    std::vector<int> near_;
    for (size_t s = 0; s < b->skin.p.size(); s++)
        if (b->faceOf[s] >= 0 && b->skin.p[s].y > b->head.y - 0.25f) near_.push_back((int)s);
    for (SkinVertex& v : out.v) {
        float best = 0.05f * 0.05f;
        int found = -1;
        for (int s : near_) {
            const Vec3 d = b->skin.p[s] - v.p;
            const float q = dot(d, d);
            if (q < best) best = q, found = b->faceOf[s];
        }
        if (found < 0) continue;
        v.mat |= (uint32_t)(out.morphs.size() / EXPR_COUNT + 1) << 16;
        out.morphs.insert(out.morphs.end(), b->faceDelta.begin() + found * EXPR_COUNT, b->faceDelta.begin() + (found + 1) * EXPR_COUNT);
    }
    return out;
}

SkinnedMesh CharacterLib::coat(Build build, const Vec3& colour, float hem, float puff) const {
    SkinnedMesh out;
    const BodyData* b = body(build);
    if (b) coatShell(out, b->skin, colour, hem, puff);
    return out;
}

SkinnedMesh CharacterLib::hood(Build build, const Vec3& colour, FaceShape face) const {
    SkinnedMesh out;
    const BodyData* b = body(build, face);
    if (b) hoodShell(out, b->head, b->headHalf, colour);
    return out;
}

SkinnedMesh CharacterLib::statue(const Look& L) const {
    SkinnedMesh out;
    const BodyData* b = body(BUILD_STRONG);
    if (!b) return out;
    emit(out, b->skin, MAT_MARBLE, L.armor * 1.25f);
    tabard(out, b->skin, L.cloth * 1.4f, L.trim, MAT_MARBLE);   // il panneggio, nella stessa pietra
    float x, back, front;
    girth(b->skin, 1.02f, x, back, front);
    Surf hips = clip(b->skin, [](const Vec3& p, const Weights& w) { return minf(minf(p.y - 0.80f, 1.05f - p.y), 0.4f - arm(w)); });
    shell(hips, 0.022f, 3);
    emit(out, hips, MAT_MARBLE, L.cloth * 1.4f);
    return out;
}

SkinnedMesh CharacterLib::knight(const Look& L, const ArmorStyle& style) const {
    SkinnedMesh out;
    const BodyData* b = body(style.build, style.face);
    if (!b) return out;
    const Surf& skin = b->skin;
    const Vec3 steel = L.armor * 1.75f, gold = L.trim, cloth = L.cloth, leather(0.16f, 0.11f, 0.08f);
    const Vec3 mail = steel * 0.40f, dark(0.02f, 0.02f, 0.02f);

    // Sotto le piastre: farsetto e maglia, con i pesi morbidi della pelle (riempiono le giunture).
    {
        Surf s = clip(skin, [](const Vec3&, const Weights& w) { return minf(0.5f - headness(w), 0.55f - handness(w)); });
        shell(s, 0.006f, 1);
        if (style.mail) emit(out, clip(s, [](const Vec3& p, const Weights& w) { return maxf(p.y - 0.80f, arm(w) - 0.5f); }), MAT_STEEL, mail);
        emit(out, clip(s, [](const Vec3& p, const Weights& w) { return minf(minf(0.80f - p.y, p.y - 0.10f), 0.5f - arm(w)); }), MAT_CLOTH, cloth * 0.55f);
    }

    // Una piastra ricavata dalla pelle: regione, distanza, lisciatura, osso rigido.
    auto plate = [&](auto&& region, float offset, int smoothing, int bone, float edge) {
        Surf s = clip(skin, region);
        if (s.tri.empty()) return;
        shell(s, offset, smoothing);
        if (bone >= 0)
            for (Weights& w : s.w) w = only(bone);
        emit(out, s, MAT_STEEL, steel);
        if (edge > 0) rim(out, s, 0.008f, edge, MAT_STEEL, gold);
    };

    cuirass(out, skin, steel, gold, style.emblem);
    // Sopra la corazza, la piastra che copre collo e spalle seguendone la forma.
    plate([](const Vec3& p, const Weights& w) { return minf(minf(p.y - 1.445f, 1.60f - p.y), minf(0.45f - headness(w), 0.205f - std::fabs(p.x))); },
          0.017f, 9, B_TORSO, 0.008f);
    gorget(out, b->head.z, steel, gold);
    // Ventre: due lamine sovrapposte.
    plate([](const Vec3& p, const Weights& w) { return minf(minf(p.y - 1.005f, 1.11f - p.y), 0.4f - arm(w)); }, 0.020f, 8, B_ROOT, 0.008f);
    for (int side = 0; side < 2; side++) {
        const float m = side ? -1.0f : 1.0f;
        const int sh = side ? B_SHL : B_SHR, el = side ? B_ELL : B_ELR, hand = side ? B_HANDL : B_HANDR;
        const int hip = side ? B_HIPL : B_HIPR, kn = side ? B_KNL : B_KNR;
        auto armBand = [&](float y0, float y1) {
            return [=](const Vec3& p, const Weights& w) { return minf(minf(p.y - y0, y1 - p.y), minf(arm(w) - 0.5f, p.x * m)); };
        };
        auto legBand = [&](float y0, float y1) {
            return [=](const Vec3& p, const Weights& w) { return minf(minf(p.y - y0, y1 - p.y), minf(leg(w) - 0.35f, p.x * m - 0.012f)); };
        };
        plate(armBand(1.225f, 1.40f), 0.016f, 4, sh, 0.009f);   // bracciale
        plate(armBand(0.985f, 1.155f), 0.015f, 4, el, 0.009f);  // avambraccio
        plate([=](const Vec3& p, const Weights& w) { return minf(handness(w) - 0.5f, p.x * m); }, 0.007f, 1, hand, 0.0f);
        plate(legBand(0.545f, 0.86f), 0.018f, 5, hip, 0.010f);   // cosciale
        plate(legBand(0.115f, 0.455f), 0.017f, 5, kn, 0.010f);   // gambiera
        sabaton(out, skin, m, only(kn), steel);

        // Spallaccio: cupola e due lamine. La cupola sta soprattutto sulla clavicola, le lamine sul braccio: cosi
        // resta sulla spalla quando il braccio si abbassa o ruota.
        const bool big = !side && style.bigPauldron > 0;
        const float grow = big ? style.bigPauldron : 1.0f;
        const Vec3 pc(m * (0.272f + (grow - 1) * 0.05f), 1.462f + (grow - 1) * 0.03f, 0.0f);
        const int clav = side ? B_CLAVL : B_CLAVR;
        auto pauldron = [&](const Vec3& r, float from, float to, float drop, float armShare) {
            Surf s = dome(pc + Vec3(m * drop * 0.35f, -drop * grow, 0), r * grow, {m * 0.55f, 1.0f, 0.0f}, from, to, blend(sh, armShare, clav));
            emit(out, s, MAT_STEEL, steel);
            rim(out, s, 0.008f * grow, 0.012f * grow, MAT_STEEL, gold);
        };
        pauldron({0.130f, 0.122f, 0.148f}, 0.0f, 1.42f, 0.0f, 0.40f);
        pauldron({0.122f, 0.114f, 0.138f}, 1.15f, 1.62f, 0.034f, 0.65f);
        pauldron({0.110f, 0.108f, 0.122f}, 1.25f, 1.70f, 0.076f, 0.85f);
        if (big)
            for (int i = 0; i < 4; i++) {
                const float a = -0.9f + i * 0.6f;
                const Vec3 dir_ = normalize(Vec3(m * 0.55f, 0.80f, std::sin(a) * 0.9f));
                const Vec3 at = pc + dir_ * (0.128f * grow);
                Surf spike = grid(10, 3, blend(sh, 0.40f, clav), [&](float u, float v) {
                    const Vec3 x = normalize(cross(dir_, Vec3(0, 0, 1))), z = cross(dir_, x);
                    return at + dir_ * (0.13f * v) + (x * std::cos(u * TAU) + z * std::sin(u * TAU)) * (0.030f * (1 - v) + 0.001f);
                });
                faceAway(spike, at + dir_ * 0.04f);
                emit(out, spike, MAT_STEEL, gold);
            }

        // Cubitiera e ginocchiera.
        for (int knee = 0; knee < 2; knee++) {
            const Vec3 c = knee ? Vec3(m * 0.12f, 0.502f, 0.034f) : Vec3(m * 0.28f, 1.19f, -0.012f);
            const Vec3 pole = knee ? Vec3(0, 0, 1) : Vec3(m * 0.35f, 0, -1);
            const float r = knee ? 0.072f : 0.062f;
            const int mid = knee ? (side ? B_KNHL : B_KNHR) : (side ? B_ELHL : B_ELHR);
            Surf s = dome(c, {r, r * 1.12f, r}, pole, 0.0f, 1.45f, only(mid), 20, 8);
            emit(out, s, MAT_STEEL, steel);
            rim(out, s, 0.006f, 0.008f, MAT_STEEL, gold);
        }

        // Guanto: la svasatura al polso.
        Surf cuff = grid(20, 3, only(el), [&](float u, float v) {
            const float a = u * TAU, r = lerpf(0.052f, 0.070f, v * v);
            return Vec3(m * 0.30f + std::cos(a) * r * 0.85f, lerpf(0.955f, 1.045f, v), std::sin(a) * r);
        });
        faceAway(cuff, {m * 0.30f, 1.0f, 0});
        emit(out, cuff, MAT_STEEL, steel * 0.85f);
        rim(out, cuff, 0.005f, 0.008f, MAT_STEEL, gold);
    }

    // Falda a tre lamine e scarselle sulle cosce.
    for (int i = 0; i < 3; i++) {
        const float top = 1.035f - i * 0.048f, bottom = top - 0.064f;
        float x0, b0, f0, x1, b1, f1;
        girth(skin, top, x0, b0, f0);
        girth(skin, bottom, x1, b1, f1);
        const float extra = 0.022f + i * 0.008f;
        Surf s = grid(48, 3, only(B_ROOT), [&](float u, float v) {
            const float a = u * TAU, rx = lerpf(x0, x1, v) + extra;
            const float back = lerpf(b0, b1, v) - extra, front = lerpf(f0, f1, v) + extra, cz = (back + front) * 0.5f;
            return Vec3(std::cos(a) * rx, lerpf(top, bottom, v), cz + std::sin(a) * (front - back) * 0.5f);
        });
        faceAway(s, {0, (top + bottom) * 0.5f, 0});
        emit(out, s, MAT_STEEL, steel);
        rim(out, s, 0.006f, i == 2 ? 0.012f : 0.006f, MAT_STEEL, gold);
    }
    for (int side = 0; side < 2; side++) {
        const float m = side ? -1.0f : 1.0f;
        float x0, b0, f0;
        girth(skin, 0.90f, x0, b0, f0);
        Surf s = grid(10, 8, blend(side ? B_HIPL : B_HIPR, 0.8f, B_ROOT), [&](float u, float v) {
            const float a = lerpf(-0.62f, 0.62f, u), y = lerpf(0.90f, 0.70f, v - 0.12f * v * std::sin(u * PI));
            const float r = 0.105f + 0.008f * v;
            return Vec3(m * 0.112f + std::sin(a) * r, y, std::cos(a) * r + 0.012f + 0.012f * (1 - v));
        });
        faceAway(s, {m * 0.11f, 0.8f, -0.1f});
        emit(out, s, MAT_STEEL, steel);
        rim(out, s, 0.007f, 0.011f, MAT_STEEL, gold);
    }
    tabard(out, skin, cloth * 1.35f, gold);
    // Cintura con la fibbia.
    {
        float x, b, f;
        girth(skin, 1.035f, x, b, f);
        Surf s = grid(48, 1, only(B_ROOT), [&](float u, float v) {
            const float a = u * TAU, cz = (b + f) * 0.5f;
            return Vec3(std::cos(a) * (x + 0.036f), 1.052f - v * 0.044f, cz + std::sin(a) * ((f - b) * 0.5f + 0.036f));
        });
        faceAway(s, {0, 1.03f, 0});
        emit(out, s, MAT_LEATHER, leather);
        emit(out, dome({0, 1.030f, f + 0.036f}, {0.036f, 0.028f, 0.014f}, {0, 0, 1}, 0.0f, 1.5f, only(B_ROOT), 16, 5), MAT_STEEL, gold, TINT_TRIM);
    }

    if (!style.helmet) return out;
    // ---- Elmo con celata: forma propria, attorno alla testa.
    const Vec3 hc = b->head, hh = b->headHalf;
    const float rx = hh.x + 0.020f, rz = hh.z + 0.018f, chin = hc.y - hh.y * 0.78f, crown = hc.y + hh.y + 0.020f;
    const float eye = b->eyeY;
    auto helmPoint = [&](float a, float y) {   // a = 0 guarda avanti
        const float mid = hc.y + hh.y * 0.15f;
        float k = 1;
        if (y > mid) k = std::sqrt(maxf(0.0f, 1 - std::pow((y - mid) / (crown - mid), 2.0f)));
        else k = 1 - 0.12f * smooth01((mid - y) / (mid - chin));
        const float front = maxf(0.0f, std::cos(a));
        const float visor = front * front * front * 0.040f * smooth01((eye + 0.015f - y) / 0.03f) * smooth01((y - chin) / 0.05f);
        return Vec3(hc.x + std::sin(a) * rx * k, y, hc.z + std::cos(a) * (rz * k + visor));
    };
    // La celata (davanti, sotto la fronte) e un pezzo a parte: ruota sui cardini alle tempie e scopre il viso.
    const float brow = eye + 0.018f, wide = 1.2f;
    auto shellPart = [&](float a0, float a1, float y0, float y1, int nu, int nv, int bone) {
        Surf s = grid(nu, nv, only(bone), [&](float u, float v) { return helmPoint(lerpf(a0, a1, u), lerpf(y0, y1, v)); });
        faceAway(s, hc);
        emit(out, s, MAT_STEEL, steel);
        rim(out, s, 0.006f, 0.011f, MAT_STEEL, gold);
    };
    shellPart(-PI, PI, crown, brow, 48, 10, B_HEAD);
    shellPart(wide, TAU - wide, brow, chin, 32, 12, B_HEAD);
    shellPart(-wide, wide, brow, chin, 24, 12, B_VISOR);
    // Una fascia appena sopra la superficie dell'elmo, fra due angoli e due quote.
    auto strip = [&](float a0, float a1, float y0, float y1, float lift, MatId mat, const Vec3& tint, int nu) {
        Surf s = grid(nu, 2, only(y1 <= brow + 0.005f ? B_VISOR : B_HEAD), [&](float u, float v) {
            const float a = lerpf(a0, a1, u), y = lerpf(y1, y0, v);
            Vec3 p = helmPoint(a, y);
            return p + normalize(Vec3(p.x - hc.x, maxf(0.0f, y - hc.y) * 0.5f, p.z - hc.z)) * lift;
        });
        faceAway(s, hc);
        emit(out, s, mat, tint, mat == MAT_PLAIN ? TINT_ARMOR : TINT_TRIM);
    };
    strip(-1.05f, -0.07f, eye - 0.008f, eye + 0.008f, 0.0025f, MAT_PLAIN, dark, 16);   // le due feritoie
    strip(0.07f, 1.05f, eye - 0.008f, eye + 0.008f, 0.0025f, MAT_PLAIN, dark, 16);
    strip(-1.35f, 1.35f, eye + 0.020f, eye + 0.040f, 0.004f, MAT_STEEL, gold, 28);    // fascia frontale
    strip(-0.045f, 0.045f, chin + 0.01f, eye + 0.02f, 0.005f, MAT_STEEL, gold, 2);    // nasale
    for (int i = 0; i < 4; i++)
        for (float a : {-0.62f, -0.45f, -0.28f, 0.28f, 0.45f, 0.62f}) {
            const float y = chin + 0.028f + i * 0.015f;
            if (i == 3 && std::fabs(a) > 0.5f) continue;
            strip(a - 0.022f, a + 0.022f, y, y + 0.005f, 0.002f, MAT_PLAIN, dark, 1);   // fori di respiro
        }
    // Cresta.
    if (style.comb) {
        Surf s = grid(30, 1, only(B_HEAD), [&](float u, float v) {
            const float t = lerpf(-1.0f, 1.0f, u), mid = hc.y + hh.y * 0.15f, rise = crown - mid;
            const float ang = t * PI * 0.46f;
            const float y = mid + std::cos(ang) * rise, z = hc.z + std::sin(ang) * rz;
            const float h = v * 0.028f * std::cos(ang * 0.9f);
            return Vec3(hc.x, y + std::cos(ang) * h, z + std::sin(ang) * h);
        });
        emit(out, s, MAT_STEEL, gold, TINT_TRIM);
    }
    return out;
}

#include "props.inl"
