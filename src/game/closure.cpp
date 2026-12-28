// Si percorre tutta la citta a passi di 25 cm, partendo dai lumini, con le stesse regole di World::collide,
// e si guarda con la mappa se si e finiti dove non si deve.
#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include "closure.h"

namespace {

constexpr float kStepC = 0.25f;
enum Flaw : uint8_t { FL_NONE, FL_WATER, FL_INSIDE, FL_CREVICE, FL_OFFROAD, FL_COUNT };

struct CellGrid {
    float x0 = -985, z0 = -525;
    int nx = 6280, nz = 6120;   // la zona giocabile, con 5 m di margine
    P2 pos(int i, int j) const { return {x0 + (i + 0.5f) * kStepC, z0 + (j + 0.5f) * kStepC}; }
    int index(const P2& p) const {
        const int i = (int)std::floor((p.x - x0) / kStepC), j = (int)std::floor((p.z - z0) / kStepC);
        return i < 0 || j < 0 || i >= nx || j >= nz ? -1 : j * nx + i;
    }
};

// Le celle dove il centro di un giocatore di raggio r non puo stare. Le nebbie si considerano dissolte.
void blockedCells(const World& w, const CellGrid& g, float r, float feet, std::vector<uint8_t>& blocked) {
    blocked.assign((size_t)g.nx * g.nz, 0);
    auto paint = [&](float ax, float az, float bx, float bz, auto&& inside) {
        const int i0 = std::max(0, (int)std::floor((ax - g.x0) / kStepC)), i1 = std::min(g.nx - 1, (int)std::floor((bx - g.x0) / kStepC));
        const int j0 = std::max(0, (int)std::floor((az - g.z0) / kStepC)), j1 = std::min(g.nz - 1, (int)std::floor((bz - g.z0) / kStepC));
        for (int j = j0; j <= j1; j++)
            for (int i = i0; i <= i1; i++)
                if (inside(g.pos(i, j))) blocked[(size_t)j * g.nx + i] = 1;
    };
    const float thick = r + 0.08f;
    for (const Wall& s : w.walls) {
        if (s.group >= 0 || feet >= s.height) continue;
        paint(minf(s.a.x, s.b.x) - thick, minf(s.a.z, s.b.z) - thick, maxf(s.a.x, s.b.x) + thick, maxf(s.a.z, s.b.z) + thick,
              [&](const P2& p) { return segDist(p, s.a, s.b) < thick; });
    }
    for (const Collider& c : w.colliders) {
        if (!c.enabled || (c.circle && c.height <= 1.2f && c.height <= feet + 0.25f)) continue;
        const float reach = c.bound + r, cs = std::cos(c.yaw), sn = std::sin(c.yaw);
        paint(c.x - reach, c.z - reach, c.x + reach, c.z + reach, [&](const P2& p) {
            const float dx = p.x - c.x, dz = p.z - c.z;
            if (c.circle) return dx * dx + dz * dz < (c.radius + r) * (c.radius + r);
            return std::fabs(dx * cs - dz * sn) < c.hx + r && std::fabs(dx * sn + dz * cs) < c.hz + r;
        });
    }
}

void flood(const CellGrid& g, const std::vector<uint8_t>& blocked, const std::vector<P2>& seeds, std::vector<uint8_t>& out) {
    out.assign(blocked.size(), 0);
    std::vector<int> todo;
    auto visit = [&](int k) {
        if (k >= 0 && !out[k] && !blocked[k]) {
            out[k] = 1;
            todo.push_back(k);
        }
    };
    // I lumini sono solidi: si parte dal primo punto libero accanto.
    for (const P2& p : seeds)
        for (float d = 0; d <= 3.0f; d += 0.25f) {
            const int k = g.index(p + P2(d, 0));
            if (k >= 0 && !blocked[k]) {
                visit(k);
                break;
            }
        }
    while (!todo.empty()) {
        const int k = todo.back();
        todo.pop_back();
        const int i = k % g.nx, j = k / g.nx;
        if (i > 0) visit(k - 1);
        if (i + 1 < g.nx) visit(k + 1);
        if (j > 0) visit(k - g.nx);
        if (j + 1 < g.nz) visit(k + g.nx);
    }
}

bool underVault(const World& w, int building, const P2& p) {
    for (const Passage& s : w.map.passages[(size_t)building])
        if (segDist(p, s.a, s.b) < s.half + 0.1f) return true;
    return false;
}

bool underPortico(const World& w, const P2& p) {
    for (const auto& a : w.porticoes)
        if (segDist(p, a.first, a.second) < 1.35f) return true;
    return false;
}

std::string text(const char* fmt, ...) {
    char buf[400];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    return buf;
}

// Una mappa vista dall'alto, nord in su.
void writeImage(const World& w, const CellGrid& g, const std::vector<uint8_t>& blocked, const std::vector<uint8_t>& reach,
                const std::vector<uint8_t>& flaw, const std::wstring& path, float x0, float z0, float x1, float z1, float scale) {
    const int width = (int)((x1 - x0) * scale), height = (int)((z1 - z0) * scale), row = (width * 3 + 3) & ~3;
    std::vector<uint8_t> px((size_t)row * height, 0);
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            const P2 p(x0 + (x + 0.5f) / scale, z0 + (y + 0.5f) / scale);
            const int k = g.index(p);
            Vec3 c(245, 245, 245);
            if (k >= 0 && reach[k]) {
                static const Vec3 tone[FL_COUNT] = {{150, 215, 150}, {225, 25, 25}, {205, 0, 205}, {255, 135, 0}, {240, 215, 50}};
                c = tone[flaw[k]];
            } else if (k >= 0 && blocked[k]) {
                c = {45, 45, 45};
            } else if (w.map.buildingAt(p) >= 0) {
                c = {160, 160, 160};
            } else if (w.map.inWater(p)) {
                c = {95, 140, 220};
            }
            if (w.map.roadDistance(p) < 0.5f / scale + 0.2f) c = c * 0.6f;
            uint8_t* out = &px[(size_t)y * row + x * 3];
            out[0] = (uint8_t)c.z;
            out[1] = (uint8_t)c.y;
            out[2] = (uint8_t)c.x;
        }
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return;
    BITMAPFILEHEADER head = {};
    BITMAPINFOHEADER info = {};
    head.bfType = 0x4D42;
    head.bfOffBits = sizeof(head) + sizeof(info);
    head.bfSize = head.bfOffBits + (DWORD)px.size();
    info.biSize = sizeof(info);
    info.biWidth = width;
    info.biHeight = height;
    info.biPlanes = 1;
    info.biBitCount = 24;
    fwrite(&head, sizeof(head), 1, f);
    fwrite(&info, sizeof(info), 1, f);
    fwrite(px.data(), 1, px.size(), f);
    fclose(f);
}

}  // namespace

ClosureResult checkClosure(const World& w, const std::wstring& dir) {
    ClosureResult res;
    const CellGrid g;
    const float radius = kindDef(K_PLAYER).radius;
    std::vector<P2> seeds = {P2(w.start)};
    for (const Lantern& l : w.lanterns) seeds.push_back(P2(l.pos));

    // Piedi all'altezza di un salto: quello che si scavalca conta come aperto.
    std::vector<uint8_t> blocked, reach, wideBlocked, wide;
    blockedCells(w, g, radius, 1.15f, blocked);
    flood(g, blocked, seeds, reach);
    blockedCells(w, g, 1.1f, 1.15f, wideBlocked);
    flood(g, wideBlocked, seeds, wide);
    // Dove arriva anche chi e largo piu di due metri, allargato di quel che basta.
    std::vector<uint8_t> roomy(wide.size(), 0);
    const int spread = (int)(1.4f / kStepC);
    for (int j = 1; j + 1 < g.nz; j++)
        for (int i = 1; i + 1 < g.nx; i++) {
            const int k = j * g.nx + i;
            if (!wide[k]) continue;
            roomy[k] = 1;
            if (wide[k - 1] && wide[k + 1] && wide[k - g.nx] && wide[k + g.nx]) continue;
            for (int b = -spread; b <= spread; b++)
                for (int a = -spread; a <= spread; a++)
                    if (a * a + b * b <= spread * spread && i + a >= 0 && i + a < g.nx && j + b >= 0 && j + b < g.nz)
                        roomy[k + b * g.nx + a] = 1;
        }

    std::vector<uint8_t> flaw(reach.size(), FL_NONE);
    size_t counts[FL_COUNT] = {}, reached = 0;
    for (int j = 0; j < g.nz; j++)
        for (int i = 0; i < g.nx; i++) {
            const int k = j * g.nx + i;
            if (!reach[k]) continue;
            reached++;
            const P2 p = g.pos(i, j);
            const int b = w.map.buildingAt(p);
            const MapRoad* road = nullptr;
            const float d = w.map.roadDistance(p, nullptr, &road);
            const float halfRoad = road ? road->width * 0.5f : 0.0f;
            Flaw f = FL_NONE;
            if (w.map.inWater(p) && !w.map.onBridge(p, 0.0f)) f = FL_WATER;
            else if (b >= 0 && !underVault(w, b, p) && !underPortico(w, p) && w.map.buildings[b].name != "Logge dei Banchi") f = FL_INSIDE;
            else if (!roomy[k] && (!road || d > maxf(1.0f, halfRoad)) && !underPortico(w, p)) f = FL_CREVICE;
            else if (!road || d > halfRoad + 6.0f) {
                bool open = false;
                for (const MapPoly& s : w.map.squares) open = open || s.contains(p);
                for (const MapPoly& s : w.map.green) open = open || s.contains(p);
                for (const Arena& a : w.arenas) open = open || len2(p - P2(a.x, a.z)) < a.radius;
                if (!open) f = FL_OFFROAD;
            }
            flaw[k] = f;
            counts[f]++;
        }
    const double cellArea = kStepC * kStepC;
    res.total = reached * cellArea;
    res.water = counts[FL_WATER] * cellArea;
    res.inside = counts[FL_INSIDE] * cellArea;
    res.crevice = counts[FL_CREVICE] * cellArea;
    res.offroad = counts[FL_OFFROAD] * cellArea;
    res.report.push_back(text("Raggiungibili %.0f m2: sull'Arno %.0f, dentro le case %.0f, in fessure %.0f, lontano dalle vie %.0f", res.total,
                              res.water, res.inside, res.crevice, res.offroad));

    // I difetti a macchie, con il punto da cui ci si entra.
    struct Blob {
        int flaw, cells;
        P2 sum, door;
        bool hasDoor;
    };
    std::vector<Blob> blobs;
    std::vector<uint8_t> seen(reach.size(), 0);
    std::vector<int> todo;
    for (int start = 0; start < (int)flaw.size(); start++) {
        if (!flaw[start] || seen[start]) continue;
        Blob blob{flaw[start], 0, P2(), P2(), false};
        todo.assign(1, start);
        seen[start] = 1;
        while (!todo.empty()) {
            const int k = todo.back();
            todo.pop_back();
            const P2 p = g.pos(k % g.nx, k / g.nx);
            blob.cells++;
            blob.sum = blob.sum + p;
            for (int n : {k - 1, k + 1, k - g.nx, k + g.nx}) {
                if (n < 0 || n >= (int)flaw.size() || !reach[n]) continue;
                if (flaw[n] == blob.flaw && !seen[n]) {
                    seen[n] = 1;
                    todo.push_back(n);
                } else if (!flaw[n] && !blob.hasDoor) {
                    blob.door = p;
                    blob.hasDoor = true;
                }
            }
        }
        if (blob.cells * cellArea >= 1.0) blobs.push_back(blob);
    }
    std::sort(blobs.begin(), blobs.end(), [](const Blob& a, const Blob& b) { return a.cells > b.cells; });
    static const char* names[FL_COUNT] = {"", "ARNO", "CASA", "FESSURA", "FUORI"};
    int listed[FL_COUNT] = {}, total[FL_COUNT] = {};
    for (const Blob& b : blobs) total[b.flaw]++;
    res.report.push_back(text("Macchie di almeno 1 m2: Arno %d, case %d, fessure %d, fuori via %d", total[FL_WATER], total[FL_INSIDE],
                              total[FL_CREVICE], total[FL_OFFROAD]));
    for (const Blob& b : blobs) {
        if (listed[b.flaw]++ >= 14) continue;
        const P2 c = b.sum * (1.0f / b.cells);
        res.report.push_back(text("  %-8s %8.0f m2  centro (%.0f, %.0f)  entrata (%.0f, %.0f)", names[b.flaw], b.cells * cellArea, c.x, c.z,
                                  b.hasDoor ? b.door.x : c.x, b.hasDoor ? b.door.z : c.z));
    }

    // Ogni muro che chiude una via deve toccare qualcosa a tutti e due i capi: casa, muro, mura o fiume.
    std::vector<int> found;
    std::string examples;
    for (size_t i = 0; i < w.closures.size(); i++)
        for (const P2 p : {w.closures[i].first, w.closures[i].second}) {
            bool held = w.map.inWater(p);
            w.map.buildingsNear(p, 1.0f, found);
            for (size_t k = 0; !held && k < found.size(); k++) {
                const std::vector<P2>& ring = w.map.buildings[(size_t)found[k]].ring;
                for (size_t e = 0; e < ring.size(); e++) held = held || segDist(p, ring[e], ring[(e + 1) % ring.size()]) < 0.6f;
            }
            for (const auto& line : w.map.walls)
                for (size_t e = 0; !held && e + 1 < line.size(); e++) held = segDist(p, line[e], line[e + 1]) < 1.1f;
            for (size_t j = 0; !held && j < w.closures.size(); j++)
                held = j != i && segDist(p, w.closures[j].first, w.closures[j].second) < 0.6f;
            if (!held && res.loose++ < 6) examples += text(" (%.0f, %.0f)", p.x, p.z);
        }
    res.report.push_back(text("Muri di chiusura: %d, capi attaccati a niente: %d%s", (int)w.closures.size(), res.loose, examples.c_str()));

    // Tutto quello che il giocatore deve poter raggiungere.
    auto near_ = [&](const P2& p, float within) {
        const int n = (int)(within / kStepC);
        for (int b = -n; b <= n; b++)
            for (int a = -n; a <= n; a++) {
                const int k = g.index(p + P2(a * kStepC, b * kStepC));
                if (k >= 0 && reach[k] && a * a + b * b <= n * n) return true;
            }
        return false;
    };
    auto want = [&](const P2& p, const std::string& what, float within) {
        if (!near_(p, within)) res.unreachable.push_back(text("%s (%.0f, %.0f)", what.c_str(), p.x, p.z));
    };
    for (const Lantern& l : w.lanterns) want(P2(l.pos), l.name, 2.0f);
    for (const NoteSpot& n : w.notes) want(P2(n.pos), "appunto " + std::to_string(n.id), 2.5f);
    for (const Spawn& s : w.spawns) want(P2(s.x, s.z), "nemico", 2.0f);
    for (int k = 0; k < kArenas; k++) want(P2(w.arenas[k].x, w.arenas[k].z), "arena " + std::to_string(k), 4.0f);
    for (int k = 0; k < 3; k++) want(P2(w.galileoSpot[k]), "Galileo", 2.5f);
    want(P2(w.kinzicaSpot), "Kinzica", 2.5f);
    want(P2(w.adaSpot), "Ada", 2.5f);
    want(P2(w.brunoSpot), "Bruno", 2.5f);
    want(P2(w.tommasoSpot), "Tommaso", 2.5f);
    for (const Vec3& p : w.brunoLights) want(P2(p), "lumino di Bruno", 2.5f);
    for (const Vec3& p : w.ghostSpots) want(P2(p), "bambina", 4.0f);
    want(P2(w.bellPos), "il Pendolo", 4.0f);
    res.report.push_back(text("Luoghi irraggiungibili: %d", (int)res.unreachable.size()));
    for (const std::string& s : res.unreachable) res.report.push_back("  IRRAGGIUNGIBILE " + s);

    // Le vie della mappa: quanti punti dell'asse stradale si raggiungono (e quali, per confrontare prima e dopo).
    int samples = 0, open = 0;
    std::string list;
    for (size_t r = 0; r < w.map.roads.size(); r++) {
        const MapRoad& road = w.map.roads[r];
        int n = 0;
        for (size_t i = 0; i + 1 < road.pts.size(); i++) {
            const float len = len2(road.pts[i + 1] - road.pts[i]);
            const P2 d = norm2(road.pts[i + 1] - road.pts[i]);
            for (float u = 1.0f; u < len; u += 2.0f, n++) {
                const P2 p = road.pts[i] + d * u;
                if (g.index(p) < 0) continue;
                samples++;
                if (!near_(p, 1.5f)) continue;
                open++;
                list += text("%d %d %.1f %.1f %s\n", (int)r, n, p.x, p.z, road.name.c_str());
            }
        }
    }
    res.report.push_back(text("Punti di strada raggiungibili: %d di %d", open, samples));

    if (!dir.empty()) {
        CreateDirectoryW(dir.c_str(), nullptr);
        writeImage(w, g, blocked, reach, flaw, dir + L"\\chiusura.bmp", -985, -525, 585, 1005, 1.0f);
        // Ingrandimenti delle zone piu giocate: Ponte di Mezzo e Borgo, i Cavalieri, i Miracoli.
        writeImage(w, g, blocked, reach, flaw, dir + L"\\zoom_ponte.bmp", -90, -90, 110, 90, 6.0f);
        writeImage(w, g, blocked, reach, flaw, dir + L"\\zoom_borgo.bmp", -20, 40, 180, 240, 6.0f);
        writeImage(w, g, blocked, reach, flaw, dir + L"\\zoom_miracoli.bmp", -520, 680, -340, 820, 6.0f);
        // Altri ingrandimenti a richiesta: righe "x z mezzolato" in zoom.txt.
        if (FILE* f = _wfopen((dir + L"\\zoom.txt").c_str(), L"rb")) {
            float x, z, h;
            for (int n = 0; fscanf(f, "%f %f %f", &x, &z, &h) == 3; n++)
                writeImage(w, g, blocked, reach, flaw, dir + L"\\zoom_" + std::to_wstring(n) + L".bmp", x - h, z - h, x + h, z + h, 360.0f / h);
            fclose(f);
        }
        if (FILE* f = _wfopen((dir + L"\\strade_raggiunte.txt").c_str(), L"wb")) {
            fwrite(list.data(), 1, list.size(), f);
            fclose(f);
        }
        if (FILE* f = _wfopen((dir + L"\\chiusura.txt").c_str(), L"wb")) {
            for (const std::string& s : res.report) fprintf(f, "%s\n", s.c_str());
            fclose(f);
        }
    }
    return res;
}

// --chiusura <cartella>: solo il controllo, con le mappe dei difetti.
int runClosure(const std::wstring& dir) {
    CreateDirectoryW(dir.c_str(), nullptr);
    logOpen(dir + L"\\chiusura.log");
    static World w;
    w.build();
    const ClosureResult r = checkClosure(w, dir);
    for (const std::string& s : r.report) logf("%s", s.c_str());
    return 0;
}
