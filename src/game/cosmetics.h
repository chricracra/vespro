// Simulazioni solo estetiche, che non influiscono sul gioco: stoffa (mantelli, stendardi) e corpi che crollano.
#pragma once
#include <unordered_map>
#include <vector>
#include "anim.h"
#include "animator.h"
#include "world.h"

struct Capsule {
    Vec3 a, b;
    float radius;
};

struct Cloth {
    int cols = 0, rows = 0;
    float topWidth = 0, bottomWidth = 0, height = 0;
    std::vector<Vec3> p, prev;
    Vec3 anchor;            // punto di aggancio all'ultimo passo
    Vec3 facing;            // l'asse delle spalle all'ultimo passo
    bool ready = false;

    void init(int columns, int lines, float top, float bottom, float length);
    // 'left' e 'right' sono i punti di aggancio del bordo superiore; 'back' è la direzione in cui ricade.
    void step(const Vec3& left, const Vec3& right, const Vec3& back, const Vec3& wind, const Capsule* caps, int capCount,
              const Mat4* torso, float floorY);
    // 'offset' segue il corpo nei fotogrammi fra un passo e l'altro.
    // 'cross': il colore della croce cucita sul mantello (nessuna se nullo); pisan: con le tre palle a ogni punta,
    // altrimenti a otto punte.
    void build(MeshData& out, const Vec3& tint, MatId mat, const Vec3& offset = Vec3(), const Vec3* cross = nullptr,
               bool pisan = false) const;
};

struct Ragdoll {
    enum { PELVIS, CHEST, HEAD, SH_R, EL_R, HAND_R, SH_L, EL_L, HAND_L, HIP_R, KN_R, FOOT_R, HIP_L, KN_L, FOOT_L, COUNT };
    bool active = false;
    float scale = 1;
    Vec3 p[COUNT], prev[COUNT], last[COUNT];
    float len[32] = {};

    void start(const Skeleton& k, float actorScale, const Vec3& velocity);
    void step(const World& world);
    // blend: frazione tra la posizione precedente e quella attuale.
    Skeleton skeleton(float sink, float blend) const;
};

// Dove sta la testa di chi e stato disegnato: serve ai primi piani dei dialoghi.
struct HeadSpot {
    Vec3 feet, face;   // piedi e altezza degli occhi
    Vec3 ahead;        // verso dove guarda il viso
    int kind, index;
};

// Se chi ha questo tipo e questo posto in lista e colui che dice la battuta.
bool speakerIs(const char* who, int kind, int index);

struct Cosmetics {
    std::vector<HeadSpot> heads;
    std::vector<Cloth> capes;       // uno per attore
    std::vector<Ragdoll> dolls;     // uno per attore
    std::vector<Cloth> banners;
    Cloth npcCapes[5];              // personaggi: tre Galileo, Kinzica, il Conte
    Ragdoll npcDoll;                // mai attivo: i personaggi non cadono
    std::unordered_map<unsigned long long, AnimState> anims;   // il movimento in corso di ciascuno
    float accumulator = 0;
};
