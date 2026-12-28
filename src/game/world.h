// Il mondo: terreno, collisioni, lanterne, nemici, arene e geometria statica.
#pragma once
#include "types.h"

struct Collider {
    float x, z, hx, hz, yaw, radius, height, bound;
    bool circle, enabled, camera;
};
struct Lantern {
    Vec3 pos;
    const char* name;
};
struct Spawn {
    Kind kind;
    float x, z;
};
struct Arena {
    float x, z, radius;
    Kind boss;
    int entryCol, exitCol;     // collisori dei muri di nebbia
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
    bool detail = false;   // minuteria: non si disegna lontano
};

struct World {
    std::vector<float> heights;
    std::vector<Collider> colliders;
    std::vector<Lantern> lanterns;
    std::vector<Spawn> spawns;
    Arena arenas[3];
    std::vector<StaticLight> lights;
    std::vector<StaticChunk> chunks;
    std::vector<GrassBlade> grass;
    std::vector<Banner> banners;
    std::vector<Prop> props;
    Vec3 bellPos;             // il Pendolo ai piedi della Torre
    // Storia
    std::vector<NoteSpot> notes;
    Vec3 galileoSpot[3];
    Vec3 kinzicaSpot;
    Vec3 ghostSpots[4];       // dove appare la bambina
    Vec3 wreck;               // i rottami del Pendolo alla partenza
    // La Torre si disegna a pezzi, per poterla inclinare o raddrizzare nel finale.
    std::vector<TowerPart> tower;
    std::vector<TowerPart> fallen;   // pezzi caduti del Pendolo: si vedono solo dopo l'esplosione
    Vec3 towerBase;

    void build();
    float ground(float x, float z) const;
    // 'feet': quota dei piedi; chi sta abbastanza in alto scavalca gli ostacoli bassi.
    void collide(Vec3& pos, float radius, float feet = -1e9f) const;
    // Quota dell'appoggio piu alto sotto 'pos' (terreno o ostacolo basso).
    float support(const Vec3& pos, float feet) const;
    bool solidAt(const Vec3& p, float pad, bool forCamera) const;
};

int regionAt(float z);
const char* regionName(int r);
