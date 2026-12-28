// Scheletro umanoide e animazioni procedurali.
#pragma once
#include "types.h"

// Canali di una posa. Angoli in gradi, HIPY in metri (a scala 1).
// Convenzione: pitch negativo porta in avanti un arto che pende.
enum Ch {
    HIPY, ROOTP, ROOTY, ROOTR, TORSOP, TORSOY, TORSOR, HEADP, HEADY,
    SRP, SRY, SRR, ELR, WRP, WRY, WRR,
    SLP, SLY, SLR, ELL,
    HRP, HRR, KNR, HLP, HLR, KNL,
    CH_COUNT
};
struct Pose {
    float a[CH_COUNT];
};
struct Skeleton {
    Mat4 root, torso, head, shR, elR, handR, shL, elL, handL, hipR, knR, hipL, knL;
};

// Con steps falso mancano i passi calcolati (li sostituiscono quelli registrati, solo nel disegno).
Pose evalPose(const Actor& a, float t, float time, bool steps = true);
Skeleton buildSkeleton(const Vec3& pos, float yaw, float scale, const Pose& p);
// Segmento dell'arma in coordinate mondo (usato per colpire e per disegnare).
void weaponSegment(const Actor& a, float t, float time, Vec3& base, Vec3& tip);
