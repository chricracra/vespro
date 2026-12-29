// Il mondo: la mappa di Pisa, collisioni, lumini, nemici, arene e geometria statica.
#pragma once
#include <unordered_map>
#include "map.h"
#include "types.h"

constexpr int kArenas = 5;

struct Collider {
    float x, z, hx, hz, yaw, radius, height, bound;
    bool circle, enabled, camera;
};
// Un tratto di muro (facciate, parapetti, mura, nebbie). 'group' >= 0: si accende e si spegne.
struct Wall {
    P2 a, b;
    float height;
    int group;
    bool camera;
};
struct Lantern {
    Vec3 pos;
    const char* name;
    float yaw = 0;           // da che parte prosegue la strada
};
struct Spawn {
    Kind kind;
    float x, z;
    float yaw = PI;
};
struct Arena {
    float x = 0, z = 0, radius = 0;
    Kind boss = K_HOLLOW;
    int group = -1;              // muri di nebbia
    float hx = 0, hz = 0, yaw = 0;   // arena rettangolare (se hx > 0), lunga lungo yaw
    float bossX = 0, bossZ = 0, bossYaw = 0;
    bool contains(const Vec3& p, float margin) const;
    void clamp(Vec3& p, float margin) const;
};
struct FogWall {
    P2 a, b;
    int group;
};
struct StaticLight {
    Vec3 pos, color;
    float radius;
    float flame;               // grandezza della fiamma (0 = solo luce)
};
struct Prop {
    Vec3 pos;
    int collider;
    int type;                 // 0 = barile, 1 = giara
};
struct Banner {
    Vec3 top;                 // centro dell'asta orizzontale
    float yaw;
};
struct NoteSpot {
    Vec3 pos;
    int id;                   // NoteId
};
struct TowerPart {
    MeshId mesh;
    Mat4 local;               // rispetto al centro della base
    Vec3 tint;
    MatId mat;
    float glow;               // > 0: emette luce
};
struct StaticChunk {
    MeshData mesh;
    Material mat;
    int lod = 0;              // 0 sempre, 1 da vicino, 2 da lontano
    float cell[4] = {};
};
struct ModuleDef {
    MeshData mesh;
    float range, minRange;
    bool shadow;
};
struct StaticCopy {
    int module;
    Mat4 world;
    Vec3 tint;
    float emissive;
    float ax, az;             // centro della cella: decide la distanza insieme ai muri che la ospitano
};
// Un posto con un nome: serve ai cartelli a schermo, alla mappa e alla musica.
struct Place {
    const char* name;
    P2 center;
    float radius;
    int region;               // 0 Lungarni, 1 Borgo e Cavalieri, 2 Miracoli, 3 Ponente
};

// Una statua di marmo da disegnare come un personaggio fermo (la posa e di chi disegna).
struct Statue {
    Vec3 pos;
    float yaw, scale;
};

// La gente della Luminara: chi si ricorda ancora di se (crowd.cpp).
enum PersonAct : uint8_t { PA_IDLE, PA_TALK, PA_ARMS, PA_PHONE, PA_CANDLE, PA_RAIL, PA_SIT, PA_SIT_TALK, PA_WALK };
constexpr int kFolkLooks = 16;   // quante persone diverse (la tabella sta in scene.cpp)
struct Person {
    Vec3 pos, to;            // pos: i piedi (al parapetto, il punto dove posa le mani; da seduto, il bacino); to: solo chi passeggia
    float yaw = 0, phase = 0;
    uint8_t look = 0, act = PA_IDLE;
    Vec3 nudge;              // di quanto si e scansata per lasciar passare: torna a zero da sola
};
struct Seat { Vec3 pos; float yaw; bool cafe; };   // dove ci si puo sedere, e verso dove si guarda
struct Rail { P2 a, b, land; float reach; };        // un tratto di spalletta: land verso chi ci si appoggia

// Dove sta adesso: chi passeggia va e viene, e si ferma a ogni capo. Vero se sta camminando ('walked': in metri).
bool personNow(const Person& p, float time, Vec3& pos, float& yaw, float& walked);
// Scarto veloce: puo trovarsi entro 'range' metri da 'at'? (chi passeggia: su tutto il suo tratto)
bool personWithin(const Person& p, const Vec3& at, float range);

struct World {
    Map map;
    std::vector<Collider> colliders;
    std::vector<Wall> walls;
    std::vector<uint8_t> groupOn;        // muri attivabili
    std::vector<Lantern> lanterns;
    std::vector<Spawn> spawns;
    Arena arenas[kArenas];
    std::vector<FogWall> fog;
    int bridgeGroup = -1;     // gli altri ponti, chiusi finche regna il Campione
    std::vector<StaticLight> lights;
    std::vector<StaticChunk> chunks;
    std::vector<ModuleDef> modules;
    std::vector<StaticCopy> copies;
    std::vector<GrassBlade> grass;
    std::vector<Banner> banners;
    std::vector<Prop> props;
    std::vector<Statue> statues;
    std::vector<Person> crowd;
    std::vector<Seat> seats;
    std::vector<Rail> rails;
    std::vector<Place> places;
    std::vector<std::pair<P2, P2>> closures;    // i muri che chiudono le vie (closures.cpp)
    std::vector<std::pair<P2, P2>> porticoes;   // l'asse dei portici, largo 2,2 m: si cammina dentro la casa
    Vec3 bellPos;             // il Pendolo ai piedi della Torre
    // Storia
    std::vector<NoteSpot> notes;
    Vec3 galileoSpot[3];
    Vec3 kinzicaSpot;
    Vec3 adaSpot, brunoSpot, tommasoSpot;
    Vec3 brunoLights[4];
    Vec3 ghostSpots[4];       // dove appare la bambina
    Vec3 wreck;               // i rottami del Pendolo alla partenza
    Vec3 labElia, labGhelardi, labSide;   // nell'introduzione, e la direzione da cui li si guarda
    Vec3 start;               // dove si risveglia Elia
    float startYaw = 0;
    // La Torre si disegna a pezzi, per poterla inclinare o raddrizzare nel finale.
    std::vector<TowerPart> tower;
    std::vector<TowerPart> fallen;   // pezzi caduti del Pendolo: si vedono solo dopo l'esplosione
    Vec3 towerBase;

    void build();
    // La copia in memoria di muri e modelli pesa circa 1,6 GB: si libera quando sta sulla scheda video, o se non si disegna.
    void releaseGeometry();
    float ground(float x, float z) const;
    // 'feet': quota dei piedi; chi sta abbastanza in alto scavalca gli ostacoli bassi.
    void collide(Vec3& pos, float radius, float feet = -1e9f) const;
    // Quota dell'appoggio piu alto sotto 'pos' (terreno o ostacolo basso).
    float support(const Vec3& pos, float feet) const;
    bool solidAt(const Vec3& p, float pad, bool forCamera) const;
    // Vero se fra i due punti (in pianta) non c'e nessun muro.
    bool clearLine(const P2& a, const P2& b) const;

    // Inquadrature delle scene (framing.cpp). 'sees': da 'eye' si vede 'p', senza case, muri o la macchina in mezzo.
    bool sees(const Vec3& eye, const Vec3& p) const;
    bool openEye(const Vec3& eye) const;                        // un posto dove la camera puo stare
    float openBehind(const Vec3& eye, const Vec3& target) const;   // quanto e aperto lo sfondo oltre il bersaglio
    // Il punto attorno a 'target' da cui si vedono tutti i soggetti, vicino alla direzione 'yaw' e con uno sfondo aperto.
    Vec3 frameShot(const Vec3& target, const std::vector<Vec3>& subjects, float yaw, float dist, float height,
                   const std::vector<P2>& crowd, float* score = nullptr, const Vec3* speaker = nullptr, const Vec3* listener = nullptr) const;
    void placeLab();                                            // dove lavorano Elia e Ghelardi, dal lato aperto
    // Vero se un cerchio di raggio r sta tutto fuori da case, muri e acqua.
    bool freeAt(const P2& p, float r) const;
    // Il punto libero piu vicino a quello voluto (entro 'reach').
    Vec3 openSpot(const P2& want, float r, float reach = 40.0f) const;
    const Place* placeAt(const Vec3& p) const;

    int addWall(const P2& a, const P2& b, float height, bool camera, int group = -1);
    int addCircle(float x, float z, float r, float height, bool camera);
    int addBox(float x, float z, float hx, float hz, float yaw, float height, bool camera);
    int newGroup(bool on);
    void indexColliders();   // dopo la costruzione

private:
    static constexpr float kGrid = 8.0f;
    std::unordered_map<long long, std::vector<int>> wallGrid, colliderGrid;
};

int regionAt(const Vec3& p);
const char* regionName(int r);
