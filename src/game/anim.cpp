#include "anim.h"
#include <initializer_list>

namespace {

struct KV { Ch c; float v; };

static Pose with(Pose p, std::initializer_list<KV> kv) {
    for (const KV& e : kv) p.a[e.c] = e.v;
    return p;
}
static Pose mix(const Pose& a, const Pose& b, float t) {
    Pose r;
    for (int i = 0; i < CH_COUNT; i++) r.a[i] = lerpf(a.a[i], b.a[i], t);
    return r;
}

static Pose stance(Weapon w) {
    Pose p = {};
    p = with(p, {{TORSOP, 4}, {HRP, -8}, {KNR, 12}, {HLP, 6}, {KNL, 6}, {HRR, 4}, {HLR, -4}, {HIPY, -0.02f}});
    switch (w) {
    case WP_SWORD:
        return with(p, {{SRP, -15}, {SRR, 12}, {ELR, -38}, {WRP, 25}, {SLP, -10}, {SLR, -12}, {ELL, -28}});
    case WP_GREATSWORD:
        return with(p, {{SRP, -30}, {SRY, -12}, {SRR, 10}, {ELR, -55}, {WRP, 10}, {SLP, -38}, {SLY, 30}, {ELL, -62}});
    case WP_HALBERD:
        return with(p, {{SRP, -18}, {SRR, 14}, {ELR, -60}, {WRP, -5}, {SLP, -32}, {SLY, 32}, {ELL, -65}});
    case WP_MACE:
        return with(p, {{SRP, -8}, {SRR, 18}, {ELR, -22}, {WRP, 55}, {SLP, -5}, {SLR, -18}, {ELL, -20}});
    case WP_STAFF:
        return with(p, {{SRP, -12}, {SRR, 14}, {ELR, -52}, {WRP, -26}, {SLP, -8}, {SLR, -10}, {ELL, -30}});
    }
    return p;
}

static void attackPoses(AnimId id, const Pose& s, Pose& w, Pose& h) {
    switch (id) {
    case AN_SLASH_R:
        w = with(s, {{TORSOY, 45}, {SRP, -88}, {SRY, 100}, {SRR, 0}, {ELR, -25}, {WRP, 82}, {SLP, -40}, {SLR, -25}, {HRP, 12}, {HLP, -20}, {KNL, 25}});
        h = with(s, {{TORSOY, -48}, {TORSOP, 14}, {SRP, -70}, {SRY, -72}, {SRR, 0}, {ELR, -8}, {WRP, 86}, {SLP, 10}, {SLR, -40}, {HLP, -30}, {KNL, 35}, {HRP, 22}, {HIPY, -0.08f}});
        break;
    case AN_SLASH_L:
        w = with(s, {{TORSOY, -48}, {SRP, -82}, {SRY, -80}, {SRR, 0}, {ELR, -30}, {WRP, 82}, {HLP, 12}, {HRP, -20}, {KNR, 25}});
        h = with(s, {{TORSOY, 45}, {TORSOP, 14}, {SRP, -72}, {SRY, 90}, {SRR, 0}, {ELR, -8}, {WRP, 86}, {SLP, -20}, {SLR, -45}, {HRP, -30}, {KNR, 35}, {HLP, 20}, {HIPY, -0.08f}});
        break;
    case AN_OVERHEAD:
        w = with(s, {{TORSOP, -18}, {TORSOY, 12}, {SRP, -168}, {SRR, 8}, {ELR, -45}, {WRP, 40}, {SLP, -145}, {SLY, 20}, {ELL, -65}, {HRP, 8}, {HLP, -16}, {KNL, 20}});
        h = with(s, {{TORSOP, 38}, {SRP, -58}, {SRY, -6}, {SRR, 0}, {ELR, -6}, {WRP, 88}, {SLP, -52}, {SLY, 25}, {ELL, -20}, {HRP, -35}, {KNR, 45}, {HLP, 22}, {KNL, 30}, {HIPY, -0.18f}});
        break;
    case AN_THRUST:
        w = with(s, {{TORSOY, 42}, {SRP, 35}, {SRY, 0}, {SRR, 8}, {ELR, -105}, {WRP, 74}, {SLP, -65}, {SLR, -15}, {HRP, 18}, {HLP, -15}, {KNR, 30}, {HIPY, -0.1f}});
        h = with(s, {{TORSOY, -22}, {TORSOP, 20}, {SRP, -88}, {SRY, -4}, {SRR, 0}, {ELR, -2}, {WRP, 92}, {SLP, 25}, {SLR, -25}, {HRP, -42}, {KNR, 40}, {HLP, 35}, {KNL, 12}, {HIPY, -0.16f}});
        break;
    case AN_SWEEP:
        w = with(s, {{TORSOY, 78}, {TORSOP, 12}, {SRP, -78}, {SRY, 118}, {SRR, 0}, {ELR, -18}, {WRP, 80}, {SLP, -60}, {SLY, 50}, {ELL, -50}, {HRP, 15}, {HLP, -28}, {KNL, 35}, {HIPY, -0.16f}});
        h = with(s, {{TORSOY, -82}, {TORSOP, 24}, {SRP, -58}, {SRY, -108}, {SRR, 0}, {ELR, -5}, {WRP, 72}, {SLP, -20}, {SLR, -55}, {HLP, -35}, {KNL, 45}, {HRP, 28}, {KNR, 20}, {HIPY, -0.2f}});
        break;
    case AN_CAST:
        w = with(s, {{TORSOY, 30}, {TORSOP, -10}, {SRP, -120}, {SRR, 20}, {ELR, -40}, {WRP, 70}, {SLP, -95}, {SLY, 30}, {ELL, -50}, {HEADP, -12}});
        h = with(s, {{TORSOY, -12}, {TORSOP, 14}, {SRP, -85}, {SRY, -5}, {ELR, -5}, {WRP, 88}, {SLP, -70}, {SLY, 30}, {ELL, -15}});
        break;
    case AN_CAST_UP:
        w = with(s, {{TORSOP, -16}, {HEADP, -28}, {SRP, -165}, {SRR, 25}, {ELR, -20}, {WRP, 100}, {SLP, -165}, {SLR, -25}, {ELL, -20}});
        h = with(s, {{TORSOP, 26}, {HEADP, 10}, {SRP, -48}, {SRR, 35}, {ELR, -20}, {WRP, 40}, {SLP, -48}, {SLR, -35}, {ELL, -20}, {HIPY, -0.14f}, {KNR, 30}, {KNL, 25}});
        break;
    case AN_STOMP:
        w = with(s, {{TORSOP, -10}, {HRP, -85}, {KNR, 100}, {SRR, 45}, {SLR, -45}, {HIPY, 0.04f}});
        h = with(s, {{TORSOP, 24}, {HRP, -18}, {KNR, 22}, {HLP, 10}, {KNL, 35}, {SRR, 30}, {SLR, -30}, {HIPY, -0.22f}});
        break;
    case AN_LEAP:
        w = with(s, {{TORSOP, 30}, {SRP, -40}, {ELR, -50}, {SLP, -40}, {HRP, -55}, {KNR, 90}, {HLP, -25}, {KNL, 90}, {HIPY, -0.36f}});
        h = with(s, {{TORSOP, 40}, {SRP, -55}, {ELR, -5}, {WRP, 100}, {SLP, -55}, {SLY, 25}, {HRP, -50}, {KNR, 70}, {HLP, 20}, {KNL, 60}, {HIPY, -0.3f}});
        break;
    default:
        w = h = s;
    }
}

}  // namespace

Pose evalPose(const Actor& a, float t, float time, bool steps) {
    const KindDef& d = kindDef(a.kind);
    // Chi non combatte sta a braccia distese, non in guardia.
    const bool civil = a.kind == K_ELIA || a.kind == K_GHELARDI || a.kind == K_UGOLINO;
    Pose s = civil ? with(Pose{}, {{SRR, -3}, {SLR, 3}, {ELR, -10}, {ELL, -10}, {SRP, -3}, {SLP, -3}, {HRR, 2}, {HLR, -2}}) : stance(d.weapon);
    Pose p = s;
    t = maxf(t, 0.0f);

    switch (a.state) {
    case ST_IDLE: {
        float breath = std::sin(time * 2.0f + a.home.x);
        p.a[TORSOP] += breath * 1.5f;
        p.a[SRP] += breath;
        p.a[SLP] -= breath;
        float amp = clampf(std::fabs(a.speed) / 5.0f, 0.0f, 1.35f);
        if (steps && amp > 0.02f) {
            float ph = a.walkPhase, sn = std::sin(ph), cs = std::cos(ph);
            float k = minf(1.0f, amp * 1.7f);
            p.a[HRP] += -40 * sn * k;
            p.a[HLP] += 40 * sn * k;
            p.a[KNR] += 60 * k * maxf(0, cs);
            p.a[KNL] += 60 * k * maxf(0, -cs);
            p.a[HIPY] += 0.06f * amp * std::fabs(cs) - 0.03f * amp;
            p.a[SLP] += 32 * sn * amp;
            p.a[SRP] -= 10 * sn * amp;
            p.a[TORSOP] += 9 * amp;
            p.a[TORSOY] += 7 * sn * amp;
        }
        if (a.crouching)
            p = with(p, {{HIPY, p.a[HIPY] - 0.27f}, {TORSOP, p.a[TORSOP] + 22}, {HEADP, p.a[HEADP] - 14}, {HRP, p.a[HRP] - 46}, {KNR, p.a[KNR] + 66},
                         {HLP, p.a[HLP] - 30}, {KNL, p.a[KNL] + 62}, {SRP, p.a[SRP] - 12}, {SLP, p.a[SLP] - 18}});
        if (a.blocking)
            p = with(p, {{SLP, -62}, {SLY, 48}, {SLR, -8}, {ELL, -72}, {SRP, -10}, {SRR, 22}, {TORSOY, 12}, {HIPY, p.a[HIPY] - 0.07f}, {KNR, p.a[KNR] + 15}, {KNL, p.a[KNL] + 15}});
        break;
    }
    case ST_ATTACK: {
        if (a.attack < 0 || a.attack >= (int)d.attacks.size()) break;
        const Attack& k = d.attacks[a.attack];
        Pose w, h;
        attackPoses(k.anim, s, w, h);
        if (t < k.windup) p = mix(s, w, easeOut(t / k.windup));
        else if (t < k.windup + k.active) p = mix(w, h, smooth01((t - k.windup) / k.active));
        else p = mix(h, s, smooth01(((t - k.windup - k.active) / k.recover - 0.35f) / 0.65f));
        break;
    }
    case ST_ROLL: {
        float u = saturate(t / maxf(a.dur, 0.01f));
        float tuck = std::sin(saturate(u * 1.15f) * PI);
        Pose ball = with(s, {{TORSOP, 55}, {HEADP, 35}, {HRP, -95}, {KNR, 115}, {HLP, -80}, {KNL, 110}, {SRP, -45}, {ELR, -80}, {SLP, -50}, {ELL, -90}});
        p = mix(s, ball, minf(1.0f, tuck * 1.6f));
        p.a[ROOTP] = 360.0f * smooth01(u * 1.05f);
        p.a[HIPY] = -0.42f * tuck;
        break;
    }
    case ST_BACKSTEP: {
        float u = saturate(t / maxf(a.dur, 0.01f));
        Pose back = with(s, {{TORSOP, -14}, {HRP, -30}, {KNR, 45}, {HLP, 15}, {KNL, 40}, {SLR, -35}, {HIPY, -0.1f}});
        p = mix(s, back, std::sin(u * PI));
        break;
    }
    case ST_JUMP:
        p = with(s, {{HRP, -48}, {KNR, 75}, {HLP, 8}, {KNL, 48}, {SLP, -30}, {SLR, -35}, {SRR, 35}, {TORSOP, 8}});
        break;
    case ST_HEAL: {
        Pose drink = with(s, {{SLP, -72}, {SLY, 34}, {SLR, -5}, {ELL, -118}, {HEADP, -26}, {TORSOP, -6}});
        float u = saturate(t / 0.35f) * saturate((a.dur - t) / 0.25f);
        p = mix(s, drink, u);
        break;
    }
    case ST_HURT: {
        Pose hit = with(s, {{TORSOP, -20}, {TORSOY, 14}, {HEADP, -18}, {SRR, 34}, {SLR, -34}, {HIPY, -0.07f}, {KNR, 28}});
        p = mix(s, hit, std::sin(saturate(t / maxf(a.dur, 0.01f)) * PI));
        break;
    }
    case ST_STAGGER: {
        Pose kneel = with(s, {{HIPY, -0.44f}, {HRP, -80}, {KNR, 98}, {HLP, 14}, {KNL, 108}, {TORSOP, 30}, {HEADP, 26}, {SRP, -22}, {SRR, 6}, {ELR, -25}, {WRP, 70}, {SLP, -30}, {ELL, -40}});
        p = mix(s, kneel, saturate(t / 0.22f) * saturate((a.dur - t) / 0.3f));
        break;
    }
    case ST_DEAD: {
        float u = easeIn(t / 0.95f);
        Pose lie = with(s, {{ROOTP, -88}, {HIPY, -0.78f}, {SRR, 62}, {SLR, -62}, {SRP, -20}, {SLP, -20}, {ELR, -15}, {HRP, -6}, {KNR, 18}, {HLP, 4}, {KNL, 6}, {HEADY, 30}, {TORSOP, -4}});
        p = mix(s, lie, u);
        break;
    }
    case ST_REST: {
        Pose sit = with(s, {{HIPY, -0.5f}, {HRP, -88}, {KNR, 108}, {HLP, 6}, {KNL, 100}, {TORSOP, 12}, {HEADP, 16}, {SRP, -52}, {SRY, -10}, {ELR, -35}, {WRP, 175}, {SLP, -30}, {ELL, -55}});
        p = sit;
        p.a[TORSOP] += std::sin(time * 1.4f) * 1.2f;
        break;
    }
    case ST_ROAR: {
        Pose roar = with(s, {{TORSOP, -20}, {HEADP, -32}, {SRR, 72}, {SLR, -72}, {SRP, -30}, {SLP, -30}, {HRR, 12}, {HLR, -12}, {HIPY, -0.12f}, {KNR, 30}, {KNL, 30}});
        p = mix(s, roar, saturate(t / 0.4f) * saturate((a.dur - t) / 0.35f));
        p.a[TORSOR] += std::sin(time * 30.0f) * 2.0f;
        break;
    }
    }

    // La Cantatrice fluttua.
    if (a.kind == K_CONTE && a.state != ST_DEAD && a.state != ST_STAGGER)
        p.a[HIPY] += 0.28f + std::sin(time * 1.7f) * 0.07f;
    return p;
}

Skeleton buildSkeleton(const Vec3& pos, float yaw, float scale, const Pose& p) {
    auto R = [&](int roll, int pitch, int yw) {
        Mat4 m = identity();
        if (roll >= 0) m = m * rotZ(p.a[roll] * DEG);
        if (pitch >= 0) m = m * rotX(p.a[pitch] * DEG);
        if (yw >= 0) m = m * rotY(p.a[yw] * DEG);
        return m;
    };
    Skeleton k;
    Mat4 world = scaling({scale, scale, scale}) * rotY(yaw) * translation(pos);
    k.root = R(ROOTR, ROOTP, ROOTY) * translation({0, 0.96f + p.a[HIPY], 0}) * world;
    k.torso = R(TORSOR, TORSOP, TORSOY) * translation({0, 0.03f, 0}) * k.root;
    k.head = R(-1, HEADP, HEADY) * translation({0, 0.62f, 0}) * k.torso;
    k.shR = R(SRR, SRP, SRY) * translation({0.28f, 0.52f, 0}) * k.torso;
    k.elR = R(-1, ELR, -1) * translation({0, -0.32f, 0}) * k.shR;
    k.handR = R(WRR, WRP, WRY) * translation({0, -0.30f, 0}) * k.elR;
    k.shL = R(SLR, SLP, SLY) * translation({-0.28f, 0.52f, 0}) * k.torso;
    k.elL = R(-1, ELL, -1) * translation({0, -0.32f, 0}) * k.shL;
    k.handL = translation({0, -0.30f, 0}) * k.elL;
    k.hipR = R(HRR, HRP, -1) * translation({0.12f, 0, 0}) * k.root;
    k.knR = R(-1, KNR, -1) * translation({0, -0.46f, 0}) * k.hipR;
    k.hipL = R(HLR, HLP, -1) * translation({-0.12f, 0, 0}) * k.root;
    k.knL = R(-1, KNL, -1) * translation({0, -0.46f, 0}) * k.hipL;
    return k;
}

void weaponSegment(const Actor& a, float t, float time, Vec3& base, Vec3& tip) {
    const KindDef& d = kindDef(a.kind);
    Skeleton k = buildSkeleton(a.pos, a.yaw, d.scale, evalPose(a, t, time));
    base = transformPoint({0, 0, 0.1f}, k.handR);
    tip = transformPoint({0, 0, weaponLength(d.weapon)}, k.handR);
}
