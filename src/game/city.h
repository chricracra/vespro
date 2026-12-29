// Costruzione della geometria di Pisa dalla mappa: celle con due livelli di dettaglio, pezzi ripetuti e
// collisioni. Usata dalla citta generica (city.cpp) e dai monumenti (landmarks.cpp).
#pragma once
#include <unordered_map>
#include "world.h"

// Strati di una cella: da che distanza si vedono e quanto brillano.
enum Lod { LOD_ALL, LOD_NEAR, LOD_FAR };
enum Layer { L_SOLID, L_WINDOW, L_LUMINI, L_COUNT };

// Pezzi ripetuti: la forma si costruisce una volta, poi se ne mettono le copie.
enum ModuleId {
    MOD_FRAME, MOD_FRAME_ARCH, MOD_FRAME_SMALL, MOD_SHUTTER_OPEN, MOD_SHUTTER_CLOSED, MOD_DOOR, MOD_SHOP, MOD_AWNING,
    MOD_BALCONY, MOD_LUMINARIA, MOD_LUMINARIA_LIGHTS, MOD_CHIMNEY, MOD_EAVE_TILES, MOD_WALL_LANTERN, MOD_LANTERN_GLASS,
    MOD_STREET_LAMP, MOD_LAMP_GLASS, MOD_PLANE_TREE, MOD_PINE, MOD_CYPRESS, MOD_TREE_FAR, MOD_BENCH, MOD_BOLLARD,
    MOD_CAR, MOD_MERLON, MOD_SIGN,
    // La vita di strada (props.cpp).
    MOD_FLOWERBOX = MOD_SIGN + 6, MOD_FLOWERS, MOD_IVY, MOD_POSTER, MOD_POSTER_WIDE, MOD_HANGING_SIGN, MOD_ROPE,
    MOD_SHIRT, MOD_SHEET, MOD_TROUSERS, MOD_PENNANT, MOD_BULB, MOD_POT, MOD_BIKE, MOD_CRATES, MOD_CAFE, MOD_SEAT,
    MOD_BIN, MOD_CASK,
    // Gli ornamenti delle case (facades.inl).
    MOD_BIFORA, MOD_ARCH_BRICK, MOD_PEDIMENT_TRI, MOD_PEDIMENT_ARC, MOD_LINTEL, MOD_QUOIN, MOD_PIER, MOD_BRACKET,
    MOD_DENTILS, MOD_RAFTERS, MOD_STEMMA, MOD_CLOCK, MOD_SHRINE, MOD_GELOSIA, MOD_BALUSTRADE, MOD_ALTANA, MOD_COUNT
};

// Riferimento locale di un monumento: x verso destra, z in avanti (la facciata guarda verso -z).
struct Frame {
    Vec3 origin;
    float yaw = 0;
    Vec3 point(float x, float y, float z) const { return origin + yawRight(yaw) * x + yawDir(yaw) * z + Vec3(0, y, 0); }
    P2 point2(float x, float z) const { return P2(point(x, 0, z)); }
    Mat4 matrix() const { return rotY(yaw) * translation(origin); }
};

// Una facciata sulla via, annotata mentre si costruisce, per arredarla dopo aver piazzato lumini e persone.
struct Front {
    P2 a, dir, n;            // n: verso la strada
    float len, height;
    bool lungarno;           // qui le finestre hanno gia i telai della Luminara
    struct Hole { float u0, u1, v0, v1; int type, row; };
    std::vector<Hole> holes;
};

struct CityBuilder {
    static constexpr float kCell = 64.0f, kFarCell = 192.0f;
    std::vector<Front> fronts;
    World& w;
    MeshData prim[MESH_COUNT];
    Rng rng{4242};   // estetica: stessa citta a ogni avvio
    struct Cell {
        int cx = 0, cz = 0;
        bool distant = false;
        MeshData mesh[3][L_COUNT];
    };
    std::unordered_map<long long, Cell> cells;
    Cell* current = nullptr;             // tutto cio che si costruisce va qui
    float area[4] = {-980, -520, 580, 1000};   // zona giocabile (x0, z0, x1, z1): qui c'e il dettaglio da vicino
    bool framed = false;
    Frame frame;

    explicit CityBuilder(World& world);
    bool playable(const P2& p, float pad = 0) const {
        return p.x > area[0] - pad && p.x < area[2] + pad && p.z > area[1] - pad && p.z < area[3] + pad;
    }
    void place(const P2& p);   // sceglie la cella
    MeshData& at(Lod lod = LOD_ALL, Layer layer = L_SOLID) { return current->mesh[current->distant ? LOD_ALL : lod][layer]; }
    void finish();             // consegna le celle al mondo

    Vec3 shade(const Vec3& c, float amount = 0.06f) { return c * (1.0f + rng.range(-amount, amount)); }
    Vec3 randomOffset() { return {rng.range(0, 20), rng.range(0, 20), rng.range(0, 20)}; }

    // Aggiunge una mesh trasformata (tenendo conto del riferimento del monumento).
    void emit(const MeshData& m, const Vec3& scale, const Mat4& rt, const Vec3& tint, int mat, Lod lod = LOD_ALL,
              Layer layer = L_SOLID, bool worldTex = false);
    void put(MeshId id, const Vec3& center, const Vec3& size, const Vec3& tint, int mat, float yaw = 0, float pitch = 0,
             float roll = 0, Lod lod = LOD_ALL, Layer layer = L_SOLID);
    void block(const Vec3& c, const Vec3& size, const Vec3& tint, int mat, float yaw = 0, float bevel = 0.04f,
               float pitch = 0, float roll = 0, Lod lod = LOD_ALL, Layer layer = L_SOLID);
    // Quadrilatero piano a-b-c-d (in giro).
    void quad(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& n, const Vec3& tint, int mat,
              Lod lod = LOD_ALL, Layer layer = L_SOLID);
    // Vetro di una finestra, con gli stessi quattro angoli di quad (basso-basso-alto-alto): la shader vi disegna la stanza.
    void pane(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& d, const Vec3& n, const Vec3& tint, bool shop, float seed,
              Lod lod = LOD_ALL, Layer layer = L_SOLID);
    // Superficie orizzontale (poligono anche con buchi), rivolta in alto.
    void floor(const std::vector<P2>& ring, const std::vector<std::vector<P2>>& holes, float y, const Vec3& tint, int mat,
               Lod lod = LOD_ALL);
    // Muro verticale da p0 a p1, da y0 a y1, rivolto verso 'out'.
    void foam(const P2& p0, const P2& p1, const P2& out, float width, float y, float along);   // schiuma a pelo d'acqua
    void wall(const P2& p0, const P2& p1, float y0, float y1, const P2& out, const Vec3& tint, int mat, Lod lod = LOD_ALL,
              Layer layer = L_SOLID);
    // Arco a conci (mezzo anello) nel piano verticale lungo 'along'; 'c' e il centro all'imposta.
    void arch(const Vec3& c, const Vec3& along, float rx, float ry, float thick, float depth, const Vec3& pale,
              const Vec3& dusk, int mat, int count = 13, Lod lod = LOD_ALL);
    // Colonna con base, fusto rastremato e capitello; 'p' e il piede.
    void column(const Vec3& p, float h, float r, const Vec3& tint, int mat, Lod lod = LOD_ALL, int sides = 14);
    // Solido a sei facce (0-3 sotto, 4-7 sopra, in senso concorde).
    void hexa(const Vec3 (&c)[8], const Vec3& tint, int mat, Lod lod = LOD_ALL);
    // Superficie di rivoluzione attorno alla verticale per 'c': profilo di coppie (raggio, altezza).
    void revolve(const Vec3& c, const std::vector<std::pair<float, float>>& profile, int sides, const Vec3& tint, int mat,
                 Lod lod = LOD_ALL);

    void copy(ModuleId module, const Vec3& pos, float yaw, const Vec3& scale, const Vec3& tint = Vec3(1, 1, 1),
              float emissive = 0.0f);
    void light(const Vec3& p, const Vec3& color, float radius, float flame = 0) { w.lights.push_back({p, color, radius, flame}); }
    void solidLine(const P2& a, const P2& b, float height, bool camera = true) { w.addWall(a, b, height, camera); }
    void solidCircle(const P2& p, float r, float height, bool camera = false) { w.addCircle(p.x, p.z, r, height, camera); }
};

// Triangola un poligono semplice (antiorario) con eventuali buchi (orari): indici nei punti di 'points'.
void triangulate(const std::vector<P2>& ring, const std::vector<std::vector<P2>>& holes, std::vector<P2>& points,
                 std::vector<int>& triangles);
// Allarga (d > 0) o stringe (d < 0) un anello.
std::vector<P2> offsetRing(const std::vector<P2>& ring, float d);
void buildModules(CityBuilder& b);
void buildClosures(CityBuilder& b, const std::vector<float>& height);   // muri fra le case (closures.cpp)
void buildCity(CityBuilder& b);       // suolo, Arno, ponti, mura, edifici, alberi, arredo
void buildStreetLife(CityBuilder& b); // fiori, edera, manifesti, panni stesi, festoni e oggetti (props.cpp)
void buildLandmarks(CityBuilder& b);  // Torre, Logge, rottami e arredi della storia
void placeCrowd(CityBuilder& b);      // la gente della Luminara (crowd.cpp)
bool buildMonument(CityBuilder& b, const MapBuilding& m);   // chiese e Miracoli (monuments.cpp)
// I palazzi di Piazza dei Cavalieri: l'altezza (0 se non e uno di loro) e l'aspetto. Muri e collisioni
// restano quelli di una casa qualunque.
float palaceHeight(const MapBuilding& m);
void buildPalace(CityBuilder& b, const MapBuilding& m);
// Lesene e arcate cieche per le chiese qualunque.
void churchRelief(CityBuilder& b, const P2& a, const P2& c, float height, const Vec3& tint, int mat);
// Vero se l'edificio e un monumento modellato a mano (la citta generica lo salta).
bool isLandmark(const MapBuilding& b);
