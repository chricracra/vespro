// Primitive per costruire la citta: celle, muri, pavimenti, archi, colonne e triangolazione dei poligoni.
#include "city.h"
#include <algorithm>

CityBuilder::CityBuilder(World& world) : w(world) {
    for (int i = 0; i < MESH_COUNT; i++) prim[i] = makeMesh((MeshId)i);
}

void CityBuilder::place(const P2& p) {
    const bool distant = !playable(p, 20.0f);
    const float size = distant ? kFarCell : kCell;
    const int cx = (int)std::floor(p.x / size), cz = (int)std::floor(p.z / size);
    const long long key = ((long long)(cz + 2000) * 4096 + (cx + 2000)) * 2 + (distant ? 1 : 0);
    Cell& c = cells[key];   // gli elementi non si spostano quando la tabella cresce
    c.cx = cx;
    c.cz = cz;
    c.distant = distant;
    current = &c;
}

void CityBuilder::emit(const MeshData& m, const Vec3& scale, const Mat4& rt, const Vec3& tint, int mat, Lod lod, Layer layer,
                       bool worldTex) {
    appendMesh(at(lod, layer), m, scale, framed ? rt * frame.matrix() : rt, tint, mat, randomOffset(), worldTex);
}

void CityBuilder::put(MeshId id, const Vec3& center, const Vec3& size, const Vec3& tint, int mat, float yaw, float pitch,
                      float roll, Lod lod, Layer layer) {
    emit(prim[id], size, rotZ(roll) * rotX(pitch) * rotY(yaw) * translation(center), tint, mat, lod, layer);
}

void CityBuilder::block(const Vec3& c, const Vec3& size, const Vec3& tint, int mat, float yaw, float bevel, float pitch,
                        float roll, Lod lod, Layer layer) {
    emit(roundedBox(size, bevel), {1, 1, 1}, rotZ(roll) * rotX(pitch) * rotY(yaw) * translation(c), tint, mat, lod, layer);
}

void CityBuilder::quad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& n, const Vec3& tint, int mat,
                       Lod lod, Layer layer) {
    MeshData& dst = at(lod, layer);
    const uint32_t base = (uint32_t)dst.v.size();
    const uint32_t col = packColor(tint), m = (uint32_t)mat | ((uint32_t)mat << 8);
    const Mat4 rt = framed ? frame.matrix() : identity();
    const Vec3 nn = framed ? normalize(transformPoint(n, rt) - transformPoint(Vec3(), rt)) : n;
    // Le falde dei tetti hanno la texture stesa lungo la pendenza: le file dei coppi scendono verso la gronda.
    const bool slope = mat == MAT_ROOF && std::fabs(nn.y) < 0.995f && std::fabs(nn.y) > 0.2f;
    Vec3 down, across;
    if (slope) {
        down = normalize(Vec3(0, -1, 0) + nn * nn.y);
        across = normalize(cross(Vec3(0, 1, 0), nn));
    }
    for (const Vec3* p : {&a, &b, &c, &d}) {
        const Vec3 q = framed ? transformPoint(*p, rt) : *p;
        if (slope) dst.v.push_back({q, nn, col, {dot(q, across), 0.0f, -dot(q, down)}, {0, 1, 0}, m});
        else dst.v.push_back({q, nn, col, q, nn, m});
    }
    for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) dst.i.push_back(base + i);
}

void CityBuilder::pane(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& n, const Vec3& tint, bool shop,
                       float seed, Lod lod, Layer layer) {
    quad(a, b, c, d, n, tint, MAT_WINDOW, lod, layer);
    MeshData& dst = at(lod, layer);
    const float hw = length(b - a) * 0.5f, hh = length(d - a) * 0.5f;
    const float x[4] = {-hw, hw, hw, -hw}, y[4] = {-hh, -hh, hh, hh};
    for (int k = 0; k < 4; k++) {
        Vertex& v = dst.v[dst.v.size() - 4 + k];
        v.tp = {x[k], y[k], seed};
        v.tn = {hw, hh, shop ? 1.0f : 0.0f};
    }
}

// Schiuma sull'acqua, dal bordo p0-p1 per 'width' metri verso 'out'. Lo shader dell'Arno la riconosce da tn.z = 1.
void CityBuilder::foam(const P2& p0, const P2& p1, const P2& out, float width, float y, float along) {
    MeshData& dst = at(LOD_ALL, L_SOLID);
    const uint32_t base = (uint32_t)dst.v.size();
    const uint32_t col = packColor({0.14f, 0.21f, 0.24f}), m = (uint32_t)MAT_WATER | ((uint32_t)MAT_WATER << 8);
    const float len = len2(p1 - p0);
    const P2 q1 = p1 + out * width, q0 = p0 + out * width;
    const P2 corner[4] = {p0, p1, q1, q0};
    const float s[4] = {along, along + len, along + len, along}, d[4] = {0, 0, 1, 1};
    for (int k = 0; k < 4; k++) dst.v.push_back({corner[k].at(y), {0, 1, 0}, col, {s[k], d[k], 0}, {0, 0, 1}, m});
    for (uint32_t i : {0u, 1u, 2u, 0u, 2u, 3u}) dst.i.push_back(base + i);
}

void CityBuilder::wall(const P2& p0, const P2& p1, float y0, float y1, const P2& out, const Vec3& tint, int mat, Lod lod,
                       Layer layer) {
    if (y1 - y0 < 0.001f) return;
    quad(p0.at(y0), p1.at(y0), p1.at(y1), p0.at(y1), {out.x, 0, out.z}, tint, mat, lod, layer);
}

void CityBuilder::floor(const std::vector<P2>& ring, const std::vector<std::vector<P2>>& holes, float y, const Vec3& tint,
                        int mat, Lod lod) {
    std::vector<P2> pts;
    std::vector<int> tris;
    triangulate(ring, holes, pts, tris);
    MeshData& dst = at(lod);
    const uint32_t base = (uint32_t)dst.v.size();
    const uint32_t col = packColor(tint), m = (uint32_t)mat | ((uint32_t)mat << 8);
    const Mat4 rt = framed ? frame.matrix() : identity();
    for (const P2& p : pts) {
        const Vec3 q = framed ? transformPoint(p.at(y), rt) : p.at(y);
        dst.v.push_back({q, {0, 1, 0}, col, q, {0, 1, 0}, m});
    }
    for (int i : tris) dst.i.push_back(base + (uint32_t)i);
}

void CityBuilder::hexa(const Vec3 (&c)[8], const Vec3& tint, int mat, Lod lod) {
    static const int faces[6][4] = {{0, 1, 2, 3}, {4, 5, 6, 7}, {0, 1, 5, 4}, {1, 2, 6, 5}, {2, 3, 7, 6}, {3, 0, 4, 7}};
    Vec3 middle;
    for (const Vec3& p : c) middle += p * 0.125f;
    for (const auto& f : faces) {
        const Vec3 centre = (c[f[0]] + c[f[1]] + c[f[2]] + c[f[3]]) * 0.25f;
        Vec3 n = normalize(cross(c[f[2]] - c[f[0]], c[f[3]] - c[f[1]]));
        if (length(n) < 0.5f) continue;
        if (dot(n, centre - middle) < 0) n = -n;
        quad(c[f[0]], c[f[1]], c[f[2]], c[f[3]], n, tint, mat, lod);
    }
}

void CityBuilder::arch(const Vec3& c, const Vec3& along, float rx, float ry, float thick, float depth, const Vec3& pale,
                       const Vec3& dusk, int mat, int count, Lod lod) {
    const Vec3 side = normalize(cross(Vec3(0, 1, 0), along)) * (depth * 0.5f);
    for (int i = 0; i < count; i++) {
        const float a0 = PI * i / count, a1 = PI * (i + 1) / count;
        auto P = [&](float a, float grow) { return c + along * (std::cos(a) * (rx + grow)) + Vec3(0, std::sin(a) * (ry + grow), 0); };
        const Vec3 p[8] = {P(a0, 0) - side, P(a0, thick) - side, P(a0, thick) + side, P(a0, 0) + side,
                           P(a1, 0) - side, P(a1, thick) - side, P(a1, thick) + side, P(a1, 0) + side};
        hexa(p, i % 2 ? dusk : pale, mat, lod);
    }
}

void CityBuilder::revolve(const Vec3& c, const std::vector<std::pair<float, float>>& profile, int sides, const Vec3& tint,
                          int mat, Lod lod) {
    MeshData m;
    const uint32_t white = packColor({1, 1, 1});
    for (size_t k = 0; k + 1 < profile.size(); k++) {
        const float r0 = profile[k].first, y0 = profile[k].second, r1 = profile[k + 1].first, y1 = profile[k + 1].second;
        const float dr = r1 - r0, dy = y1 - y0, l = std::sqrt(dr * dr + dy * dy);
        if (l < 1e-5f) continue;
        const float nr = dy / l, ny = -dr / l;
        const uint32_t base = (uint32_t)m.v.size();
        for (int s = 0; s <= sides; s++) {
            const float a = TAU * s / sides, cs = std::cos(a), sn = std::sin(a);
            const Vec3 n(cs * nr, ny, sn * nr);
            const Vec3 p0(cs * r0, y0, sn * r0), p1(cs * r1, y1, sn * r1);
            m.v.push_back({p0, n, white, p0, n, 0});
            m.v.push_back({p1, n, white, p1, n, 0});
        }
        for (int s = 0; s < sides; s++) {
            const uint32_t a = base + s * 2;
            for (uint32_t i : {a, a + 1, a + 3, a, a + 3, a + 2}) m.i.push_back(i);
        }
    }
    emit(m, {1, 1, 1}, translation(c), tint, mat, lod);
}

void CityBuilder::column(const Vec3& p, float h, float r, const Vec3& tint, int mat, Lod lod, int sides) {
    // Plinto quadrato, toro, fusto rastremato con lieve entasi, capitello e abaco.
    block(p + Vec3(0, r * 0.35f, 0), {r * 2.9f, r * 0.7f, r * 2.9f}, tint * 0.94f, mat, 0, r * 0.12f, 0, 0, lod);
    const float base = r * 0.7f, neck = h - r * 1.9f;
    revolve(p, {{r * 1.3f, base}, {r * 1.38f, base + r * 0.2f}, {r * 1.22f, base + r * 0.4f}, {r * 1.02f, base + r * 0.55f},
                {r * 1.0f, base + r * 0.7f}, {r * 0.99f, h * 0.36f}, {r * 0.93f, h * 0.68f}, {r * 0.84f, neck},
                {r * 1.0f, neck + r * 0.12f}, {r * 0.86f, neck + r * 0.3f}, {r * 1.05f, neck + r * 0.85f},
                {r * 1.45f, h - r * 0.55f}, {r * 1.3f, h - r * 0.45f}},
            sides, tint, mat, lod);
    block(p + Vec3(0, h - r * 0.25f, 0), {r * 3.1f, r * 0.5f, r * 3.1f}, tint, mat, 0, r * 0.1f, 0, 0, lod);
}

void CityBuilder::copy(ModuleId module, const Vec3& pos, float yaw, const Vec3& scale, const Vec3& tint, float emissive) {
    const Vec3 at_ = framed ? frame.point(pos.x, pos.y, pos.z) : pos;
    const float turn = framed ? yaw + frame.yaw : yaw;
    const float size = current->distant ? kFarCell : kCell;
    w.copies.push_back({(int)module, scaling(scale) * rotY(turn) * translation(at_), tint, emissive,
                        (current->cx + 0.5f) * size, (current->cz + 0.5f) * size});
}

void CityBuilder::finish() {
    Material mats[L_COUNT];
    mats[L_WINDOW] = Material(MAT_PLAIN, 1.5f);
    mats[L_LUMINI] = Material(MAT_PLAIN, 6.0f);
    // Ordine stabile: stesse celle, stesso disegno a ogni avvio.
    std::vector<long long> keys;
    keys.reserve(cells.size());
    for (const auto& c : cells) keys.push_back(c.first);
    std::sort(keys.begin(), keys.end());
    for (long long key : keys) {
        Cell& c = cells[key];
        const float size = c.distant ? kFarCell : kCell;
        const float rect[4] = {c.cx * size, c.cz * size, (c.cx + 1) * size, (c.cz + 1) * size};
        for (int lod = 0; lod < 3; lod++)
            for (int l = 0; l < L_COUNT; l++) {
                if (c.mesh[lod][l].v.empty()) continue;
                StaticChunk s;
                s.mesh = std::move(c.mesh[lod][l]);
                s.mat = mats[l];
                s.lod = lod;
                for (int k = 0; k < 4; k++) s.cell[k] = rect[k];
                w.chunks.push_back(std::move(s));
            }
    }
    cells.clear();
    current = nullptr;
}

std::vector<P2> offsetRing(const std::vector<P2>& ring, float d) {
    const int n = (int)ring.size();
    std::vector<P2> out(n);
    for (int i = 0; i < n; i++) {
        const P2 a = ring[(i + n - 1) % n], b = ring[i], c = ring[(i + 1) % n];
        const P2 e0 = norm2(b - a), e1 = norm2(c - b);
        const P2 n0(e0.z, -e0.x), n1(e1.z, -e1.x);
        // Giunto a punta, accorciato negli angoli molto stretti.
        out[i] = b + (n0 + n1) * (d / maxf(0.35f, 1.0f + dot2(n0, n1)));
    }
    return out;
}

namespace {

bool inTriangle(const P2& p, const P2& a, const P2& b, const P2& c) {
    const float u = cross2(b - a, p - a), v = cross2(c - b, p - b), t = cross2(a - c, p - c);
    return (u >= 0 && v >= 0 && t >= 0) || (u <= 0 && v <= 0 && t <= 0);
}

}  // namespace

void triangulate(const std::vector<P2>& ring, const std::vector<std::vector<P2>>& holes, std::vector<P2>& points,
                 std::vector<int>& triangles) {
    points = ring;
    triangles.clear();
    if (ring.size() < 3) return;
    std::vector<int> poly(ring.size());
    for (size_t i = 0; i < ring.size(); i++) poly[i] = (int)i;

    // Ogni buco si cuce all'anello esterno con un taglio verso destra.
    std::vector<const std::vector<P2>*> order;
    for (const auto& h : holes)
        if (h.size() >= 3) order.push_back(&h);
    auto rightmost = [](const std::vector<P2>& h) {
        size_t m = 0;
        for (size_t i = 1; i < h.size(); i++)
            if (h[i].x > h[m].x) m = i;
        return m;
    };
    std::sort(order.begin(), order.end(),
              [&](const std::vector<P2>* a, const std::vector<P2>* b) { return (*a)[rightmost(*a)].x > (*b)[rightmost(*b)].x; });
    for (const std::vector<P2>* h : order) {
        const size_t m = rightmost(*h);
        const P2 from = (*h)[m];
        float best = 1e18f;
        int link = -1;
        for (size_t i = 0; i < poly.size(); i++) {
            const P2 a = points[poly[i]], b = points[poly[(i + 1) % poly.size()]];
            if ((a.z > from.z) == (b.z > from.z)) continue;
            const float x = a.x + (b.x - a.x) * (from.z - a.z) / (b.z - a.z);
            if (x >= from.x - 1e-4f && x < best) {
                best = x;
                link = a.x > b.x ? (int)i : (int)((i + 1) % poly.size());
            }
        }
        if (link < 0) continue;
        // Se un vertice si mette in mezzo, si usa quello.
        const P2 hit(best, from.z), far_ = points[poly[link]];
        float bestCos = -2;
        for (size_t i = 0; i < poly.size(); i++) {
            const P2 p = points[poly[i]];
            if (p.x < from.x || len2(p - far_) < 1e-4f || !inTriangle(p, from, hit, far_)) continue;
            const float c = norm2(p - from).x;
            if (c > bestCos) {
                bestCos = c;
                link = (int)i;
            }
        }
        const int base = (int)points.size();
        points.insert(points.end(), h->begin(), h->end());
        std::vector<int> stitch;
        for (size_t k = 0; k <= h->size(); k++) stitch.push_back(base + (int)((m + k) % h->size()));
        stitch.push_back(poly[link]);
        poly.insert(poly.begin() + link + 1, stitch.begin(), stitch.end());
    }

    while (poly.size() > 3) {
        const int n = (int)poly.size();
        int ear = -1;
        for (int i = 0; i < n && ear < 0; i++) {
            const P2 a = points[poly[(i + n - 1) % n]], b = points[poly[i]], c = points[poly[(i + 1) % n]];
            if (cross2(b - a, c - b) <= 1e-7f) continue;
            bool clear = true;
            for (int k = 0; k < n; k++) {
                const P2 p = points[poly[k]];
                if (len2(p - a) < 1e-3f || len2(p - b) < 1e-3f || len2(p - c) < 1e-3f) continue;
                if (inTriangle(p, a, b, c)) {
                    clear = false;
                    break;
                }
            }
            if (clear) ear = i;
        }
        if (ear < 0) {
            // Poligono intrecciato o degenere: si taglia il vertice piu piatto e si va avanti.
            float flat = 1e18f;
            for (int i = 0; i < n; i++) {
                const P2 a = points[poly[(i + n - 1) % n]], b = points[poly[i]], c = points[poly[(i + 1) % n]];
                const float area = std::fabs(cross2(b - a, c - b));
                if (area < flat) {
                    flat = area;
                    ear = i;
                }
            }
        }
        triangles.insert(triangles.end(), {poly[(ear + n - 1) % n], poly[ear], poly[(ear + 1) % n]});
        poly.erase(poly.begin() + ear);
    }
    triangles.insert(triangles.end(), {poly[0], poly[1], poly[2]});
}
