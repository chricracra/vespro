// Lo scheletro completo dei personaggi: le 17 ossa di sempre (stessi indici) piu colonna, collo, clavicole,
// piedi, dita e visiera. I nomi sono quelli del rig "game_engine" di MakeHuman, gli stessi delle animazioni
// registrate, cosi i movimenti si possono portare osso per osso.
#pragma once
#include "../core/quat.h"
#include "../render/renderer.h"   // kBones

enum Bone {
    B_ROOT, B_TORSO, B_HEAD, B_SHR, B_ELR, B_HANDR, B_SHL, B_ELL, B_HANDL, B_HIPR, B_KNR, B_HIPL, B_KNL,
    B_ELHR, B_ELHL, B_KNHR, B_KNHL,   // a meta di gomiti e ginocchia (per cubitiere e ginocchiere)
    B_SPINE1, B_SPINE2, B_NECK, B_CLAVR, B_CLAVL, B_FOOTR, B_BALLR, B_FOOTL, B_BALLL,
    B_FINGR = 26,   // 15 ossa: pollice, indice, medio, anulare, mignolo, tre falangi ciascuno
    B_FINGL = 41,
    B_VISOR = 56,
    B_COUNT = 57
};
static_assert(B_COUNT == kBones, "lo scheletro e le matrici del disegno devono avere lo stesso numero di ossa");

// Il padre di ogni osso (-1 = nessuno). Le ossa "a meta" e la visiera si calcolano a parte.
inline int boneParent(int b) {
    static const int main_[26] = {-1,       B_SPINE2, B_NECK,  B_CLAVR, B_SHR,   B_ELR,    B_CLAVL, B_SHL,    B_ELL,
                                  B_ROOT,   B_HIPR,   B_ROOT,  B_HIPL,  -1,      -1,       -1,      -1,       B_ROOT,
                                  B_SPINE1, B_TORSO,  B_TORSO, B_TORSO, B_KNR,   B_FOOTR,  B_KNL,   B_FOOTL};
    if (b < 26) return main_[b];
    if (b >= B_VISOR) return B_HEAD;
    const int side = b >= B_FINGL, k = b - (side ? B_FINGL : B_FINGR);
    return k % 3 == 0 ? (side ? B_HANDL : B_HANDR) : b - 1;
}
// Nome nel rig di MakeHuman e nelle animazioni (nullo per le ossa calcolate).
inline const char* boneName(int b) {
    static const char* names[26] = {"pelvis",  "spine_03", "head",    "upperarm_r", "lowerarm_r", "hand_r",  "upperarm_l",
                                    "lowerarm_l", "hand_l", "thigh_r", "calf_r",     "thigh_l",    "calf_l",  nullptr,
                                    nullptr,   nullptr,    nullptr,   "spine_01",   "spine_02",   "neck_01", "clavicle_r",
                                    "clavicle_l", "foot_r", "ball_r", "foot_l",     "ball_l"};
    static const char* fingers[30] = {
        "thumb_01_r", "thumb_02_r", "thumb_03_r", "index_01_r", "index_02_r", "index_03_r", "middle_01_r", "middle_02_r", "middle_03_r",
        "ring_01_r",  "ring_02_r",  "ring_03_r",  "pinky_01_r", "pinky_02_r", "pinky_03_r", "thumb_01_l",  "thumb_02_l",  "thumb_03_l",
        "index_01_l", "index_02_l", "index_03_l", "middle_01_l", "middle_02_l", "middle_03_l", "ring_01_l", "ring_02_l", "ring_03_l",
        "pinky_01_l", "pinky_02_l", "pinky_03_l"};
    if (b < 0 || b >= B_VISOR) return nullptr;
    return b < 26 ? names[b] : fingers[b - 26];
}
// Ordine in cui ogni osso viene dopo suo padre.
inline const int* boneOrder(int& count) {
    static const int order[] = {B_ROOT,  B_SPINE1, B_SPINE2, B_TORSO, B_NECK,  B_HEAD,  B_CLAVR, B_SHR,   B_ELR,   B_HANDR,
                                B_CLAVL, B_SHL,    B_ELL,    B_HANDL, B_HIPR,  B_KNR,   B_FOOTR, B_BALLR, B_HIPL,  B_KNL,
                                B_FOOTL, B_BALLL,  26,       27,      28,      29,      30,      31,      32,      33,
                                34,      35,       36,       37,      38,      39,      40,      41,      42,      43,
                                44,      45,       46,       47,      48,      49,      50,      51,      52,      53,
                                54,      55};
    count = (int)(sizeof(order) / sizeof(order[0]));
    return order;
}

// Un corpo nella posa di riposo: dove stanno i giunti e come allineare i movimenti registrati.
struct Rig {
    Vec3 rest[B_COUNT];
    Quat align[B_COUNT];
    Vec3 grip[2];      // dove si impugna: palmo destro e sinistro
    Vec3 visorHinge;   // perno della visiera
    bool bound = false;
};
