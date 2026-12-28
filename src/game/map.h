// La mappa vera di Pisa (assets/map/pisa.txt, da OpenStreetMap): edifici, strade, Arno, piazze, mura, alberi.
// Metri, x = est, z = nord, origine sul Ponte di Mezzo. Solo dati e interrogazioni: niente disegno.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "../core/math.h"
#include "../core/util.h"

struct P2 {
    float x = 0, z = 0;
    P2() = default;
    P2(float x_, float z_) : x(x_), z(z_) {}
    P2(const Vec3& v) : x(v.x), z(v.z) {}
    P2 operator+(const P2& o) const { return {x + o.x, z + o.z}; }
    P2 operator-(const P2& o) const { return {x - o.x, z - o.z}; }
    P2 operator*(float s) const { return {x * s, z * s}; }
    Vec3 at(float y) const { return {x, y, z}; }
};
inline float dot2(const P2& a, const P2& b) { return a.x * b.x + a.z * b.z; }
inline float cross2(const P2& a, const P2& b) { return a.x * b.z - a.z * b.x; }
inline float len2(const P2& a) { return std::sqrt(dot2(a, a)); }
inline P2 norm2(const P2& a) {
    const float l = len2(a);
    return l > 1e-6f ? a * (1.0f / l) : P2();
}
// Distanza da p al segmento a-b; in 't' (0..1) la proiezione.
float segDist(const P2& p, const P2& a, const P2& b, float* t = nullptr);
bool inRing(const P2& p, const std::vector<P2>& ring);
float ringArea(const std::vector<P2>& ring);   // positiva se antiorario nel piano (x, z)

struct MapPoly {
    std::vector<P2> ring;                 // antiorario
    std::vector<std::vector<P2>> holes;   // orari
    std::string name;
    P2 lo, hi;
    bool contains(const P2& p) const;
    P2 center() const;
};
struct MapBuilding : MapPoly {
    int kind = 0;                         // 0 casa, 1 chiesa, 2 torre, 3 tettoia o baracca
    float levels = 0, height = 0;         // 0 = non indicati
};
struct MapRoad {
    std::vector<P2> pts;
    int cls = 3;                          // 1 sentiero, 2 pedonale, 3 via, 4 strada grande
    float width = 6;
    bool bridge = false;
    std::string name;
};

// Un tratto di strada che passa dentro un edificio: li si costruisce un voltone.
struct Passage {
    P2 a, b;
    float half;
};

class Map {
public:
    std::vector<std::vector<Passage>> passages;   // per edificio
    void setBarriers(const std::vector<std::pair<P2, P2>>& walls);   // i muri fra le case: la via piu breve non li attraversa
    bool inPassage(int building, const P2& p) const;
    std::vector<MapBuilding> buildings;
    std::vector<MapRoad> roads;
    std::vector<MapPoly> water, green, squares;
    std::vector<std::vector<P2>> walls, treeRows;
    std::vector<P2> trees;
    P2 lo{-1500, -1100}, hi{1100, 1300};

    bool load(const std::wstring& path);
    bool loaded() const { return !buildings.empty(); }
    int buildingAt(const P2& p) const;                  // -1 se fuori da ogni edificio
    void buildingsNear(const P2& p, float r, std::vector<int>& out) const;
    bool inWater(const P2& p) const;                    // acqua vera: sotto un ponte conta come acqua
    bool onBridge(const P2& p, float pad = 0) const;    // sopra l'impalcato di un ponte
    // Distanza dalla strada piu vicina (entro 30 m), e il suo punto.
    float roadDistance(const P2& p, P2* nearest = nullptr, const MapRoad** road = nullptr) const;
    // La via di quel nome entro reach metri: distanza, punto piu vicino e direzione.
    float streetDistance(const P2& p, const char* name, float reach, P2* nearest, P2* along) const;
    const MapBuilding* byName(const char* part) const;  // il piu grande fra quelli col nome che contiene 'part'

    // Grafo delle strade: per chi deve aggirare gli angoli.
    std::vector<P2> path(const P2& from, const P2& to) const;   // tappe intermedie, 'to' compreso
    int nodeCount() const { return (int)nodes.size(); }
    P2 nodePos(int i) const { return nodes[i].p; }
    bool nodeWalkable(int i) const { return nodes[i].main; }
    int nearestNode(const P2& p) const;

private:
    struct Node {
        P2 p;
        std::vector<std::pair<int, float>> next;
        bool main = false;                // nella rete principale
    };
    std::vector<Node> nodes;
    std::vector<std::vector<std::pair<P2, P2>>> xGrid;   // muri che chiudono, per cella
    static constexpr float kCell = 24.0f;
    int gw = 0, gh = 0;
    std::vector<std::vector<int>> bGrid, rGrid, wGrid;   // edifici, strade, acqua per cella
    std::vector<std::vector<int>> nGrid;
    int cellX(float x) const;
    int cellZ(float z) const;
    void index();
    void clearFacades();
    void mergeSidewalks();
    void findPassages();
    void buildGraph();
    bool walkable(const P2& a, const P2& b, bool bridge) const;   // senza case (salvo voltoni) ne acqua in mezzo
};
