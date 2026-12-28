#include "animator.h"

namespace {

const Skeleton& restSkeleton() {
    static const Skeleton k = buildSkeleton({0, 0, 0}, 0, 1.0f, Pose{});
    return k;
}
// Le 13 ossa di Skeleton nell'ordine di Bone.
const Mat4& gameBone(const Skeleton& k, int i) {
    const Mat4* all[13] = {&k.root, &k.torso, &k.head, &k.shR, &k.elR, &k.handR, &k.shL, &k.elL, &k.handL, &k.hipR, &k.knR, &k.hipL, &k.knL};
    return *all[i];
}
Vec3 gameJoint(int i) { return transformPoint({0, 0, 0}, gameBone(restSkeleton(), i)); }

// Quali ossa prende una sovrapposizione, e quanto.
enum Part { PART_UPPER, PART_ARM_R, PART_ARM_L, PART_FINGERS_R, PART_FINGERS_L };
float partWeight(Part part, int b) {
    const bool fingersR = b >= B_FINGR && b < B_FINGL, fingersL = b >= B_FINGL && b < B_VISOR;
    const bool armR = b == B_CLAVR || b == B_SHR || b == B_ELR || b == B_HANDR || fingersR;
    const bool armL = b == B_CLAVL || b == B_SHL || b == B_ELL || b == B_HANDL || fingersL;
    if (part == PART_FINGERS_R) return fingersR ? 1.0f : 0.0f;
    if (part == PART_FINGERS_L) return fingersL ? 1.0f : 0.0f;
    if (part == PART_ARM_R) return armR ? 1.0f : 0.0f;
    if (part == PART_ARM_L) return armL ? 1.0f : 0.0f;
    if (armR || armL || b == B_TORSO || b == B_NECK || b == B_HEAD) return 1.0f;
    return b == B_SPINE1 ? 0.35f : b == B_SPINE2 ? 0.7f : 0.0f;
}
void overlay(RigPose& base, const RigPose& over, Part part, float weight) {
    if (weight <= 0.001f) return;
    for (int b = 0; b < B_VISOR; b++) {
        const float w = partWeight(part, b) * weight;
        if (w > 0) base.local[b] = nlerp(base.local[b], over.local[b], w);
    }
}
void blend(RigPose& a, const RigPose& b, float w) {
    for (int i = 0; i < B_COUNT; i++) a.local[i] = nlerp(a.local[i], b.local[i], w);
    a.pelvis = lerp3(a.pelvis, b.pelvis, w);
}

// Le posizioni e le rotazioni di ogni osso. 'turn' gira il bacino e le gambe (strafe e passi all'indietro).
void place(const Rig& rig, const RigPose& pose, float turn, RigFrame& f) {
    int n = 0;
    const int* ids = boneOrder(n);
    Quat world[B_COUNT];
    for (int i = 0; i < n; i++) {
        const int b = ids[i], p = boneParent(b);
        world[b] = p < 0 ? pose.local[b] : world[p] * pose.local[b];
    }
    for (int i = 0; i < n; i++) {
        const int b = ids[i], p = boneParent(b);
        float twist = 0;
        if (b == B_ROOT || (b >= B_HIPR && b <= B_KNL) || (b >= B_FOOTR && b <= B_BALLL)) twist = 1.0f;
        else if (b == B_SPINE1) twist = 0.6f;
        else if (b == B_SPINE2) twist = 0.3f;
        Quat d = world[b];
        if (twist > 0 && std::fabs(turn) > 0.001f) d = axisAngle({0, 1, 0}, turn * twist) * d;
        f.rot[b] = normalize(d * rig.align[b]);
        f.pos[b] = p < 0 ? rig.rest[b] + pose.pelvis * rig.rest[B_ROOT].y : f.pos[p] + rotate(f.rot[p], rig.rest[b] - rig.rest[p]);
    }
}
// Le ossa calcolate: a meta di gomiti e ginocchia, e la visiera.
void finish(const Rig& rig, RigFrame& f) {
    const int half[4][3] = {{B_ELHR, B_SHR, B_ELR}, {B_ELHL, B_SHL, B_ELL}, {B_KNHR, B_HIPR, B_KNR}, {B_KNHL, B_HIPL, B_KNL}};
    for (const auto& h : half) {
        f.rot[h[0]] = nlerp(f.rot[h[1]], f.rot[h[2]], 0.5f);
        f.pos[h[0]] = f.pos[h[2]];
    }
    f.rot[B_VISOR] = f.rot[B_HEAD];
    f.pos[B_VISOR] = f.pos[B_HEAD] + rotate(f.rot[B_HEAD], rig.rest[B_VISOR] - rig.rest[B_HEAD]);
}

// Tutte le ossa che stanno sotto 'root' (compresa) ruotano di 'q' attorno al suo giunto.
void swivel(RigFrame& f, int root, const Quat& q) {
    const Vec3 pivot = f.pos[root];
    for (int b = 0; b < B_VISOR; b++) {
        if (!boneName(b)) continue;
        int up = b;
        while (up >= 0 && up != root) up = boneParent(up);
        if (up < 0) continue;
        f.rot[b] = normalize(q * f.rot[b]);
        f.pos[b] = pivot + rotate(q, f.pos[b] - pivot);
    }
}
// Cinematica inversa a due ossa: porta l'estremita in 'goal' col gomito (o ginocchio) dalla parte di prima.
void twoBone(const Rig& rig, RigFrame& f, int top, int mid, int end, const Vec3& goal, const Vec3& fallbackPole) {
    const Vec3 root = f.pos[top];
    const float a = length(rig.rest[mid] - rig.rest[top]), b = length(rig.rest[end] - rig.rest[mid]);
    const Vec3 to = goal - root;
    const float d = clampf(length(to), std::fabs(a - b) + 0.01f, a + b - 0.002f);
    const Vec3 dir = normalize(to);
    Vec3 pole = f.pos[mid] - root;
    pole -= dir * dot(pole, dir);
    if (length(pole) < 0.01f) pole = fallbackPole - dir * dot(fallbackPole, dir);
    pole = normalize(pole);
    const float cosine = clampf((a * a + d * d - b * b) / (2 * a * d), -1.0f, 1.0f);
    const Vec3 joint = root + dir * (cosine * a) + pole * (std::sqrt(maxf(0.0f, 1.0f - cosine * cosine)) * a);
    const Vec3 tip = root + dir * d;
    f.rot[top] = normalize(fromTo(rotate(f.rot[top], rig.rest[mid] - rig.rest[top]), joint - root) * f.rot[top]);
    f.rot[mid] = normalize(fromTo(rotate(f.rot[mid], rig.rest[end] - rig.rest[mid]), tip - joint) * f.rot[mid]);
    f.pos[mid] = joint;
    f.pos[end] = tip;
}
// Quello che sta oltre l'estremita (dita o punta del piede) la segue, con la nuova rotazione.
void trail(const Rig& rig, RigFrame& f, int end, const Quat& turned) {
    const Quat change = turned * conj(f.rot[end]);
    f.rot[end] = turned;
    int first = 0, last = 0;
    if (end == B_HANDR) first = B_FINGR, last = B_FINGR + 15;
    else if (end == B_HANDL) first = B_FINGL, last = B_FINGL + 15;
    else first = end == B_FOOTR ? B_BALLR : B_BALLL, last = first + 1;
    for (int i = first; i < last; i++) {
        const int p = boneParent(i);
        f.rot[i] = normalize(change * f.rot[i]);
        f.pos[i] = f.pos[p] + rotate(f.rot[p], rig.rest[i] - rig.rest[p]);
    }
}
// Il braccio: polso in 'target' e mano nell'orientamento 'hand'.
void reach(const Rig& rig, RigFrame& f, bool left, const Vec3& target, const Quat& hand, float weight) {
    if (weight <= 0.001f) return;
    const int hd = left ? B_HANDL : B_HANDR;
    twoBone(rig, f, left ? B_SHL : B_SHR, left ? B_ELL : B_ELR, hd, lerp3(f.pos[hd], target, weight),
            Vec3(left ? -0.4f : 0.4f, -1.0f, -0.6f));
    trail(rig, f, hd, nlerp(f.rot[hd], hand, weight));
}
// Prima del colpo il corpo va incontro a quello simulato: bacino e spalla dove li mette il gioco, i piedi fermi.
void brace(const Rig& rig, RigFrame& f, const Vec3& pelvis, const Vec3& shoulder, float weight) {
    if (weight <= 0.001f) return;
    // I piedi vanno a terra (nel colpo non si resta su una gamba sola).
    Vec3 ankleR = f.pos[B_FOOTR], ankleL = f.pos[B_FOOTL];
    ankleR.y = lerpf(ankleR.y, rig.rest[B_FOOTR].y, weight * 0.9f);
    ankleL.y = lerpf(ankleL.y, rig.rest[B_FOOTL].y, weight * 0.9f);
    const Quat footR = f.rot[B_FOOTR], footL = f.rot[B_FOOTL];
    Vec3 shift = (pelvis - f.pos[B_ROOT]) * weight;
    shift.y *= 0.75f;   // l'affondo resta un po' piu basso, per dare peso al colpo
    for (int b = 0; b < B_COUNT; b++) f.pos[b] += shift;
    twoBone(rig, f, B_HIPR, B_KNR, B_FOOTR, ankleR, Vec3(0, 0, 1));
    trail(rig, f, B_FOOTR, footR);
    twoBone(rig, f, B_HIPL, B_KNL, B_FOOTL, ankleL, Vec3(0, 0, 1));
    trail(rig, f, B_FOOTL, footL);
    // La spalla della spada: un terzo della rotazione a ogni vertebra, cosi il busto resta morbido.
    const int spine[3] = {B_SPINE1, B_SPINE2, B_TORSO};
    for (int i = 0; i < 3; i++) {
        const Quat whole = fromTo(f.pos[B_SHR] - f.pos[spine[i]], shoulder - f.pos[spine[i]]);
        swivel(f, spine[i], nlerp(Quat(), whole, weight * (i == 0 ? 0.45f : i == 1 ? 0.65f : 1.0f)));
    }
}
// Un colpo registrato: una o due clip di seguito, con gli istanti in cui la lama parte e arriva.
struct Swing {
    const char* first;
    const char* then;
    float begin, hit0, hit1, end;
};

bool talker(Kind k) { return isCivil(k) || k == K_GALILEO || k == K_UGOLINO || k == K_KINZICA; }

}  // namespace

bool Animator::load(const std::wstring& assetDir) {
    ready = lib.load(assetDir);
    return ready;
}

void Animator::clip(const char* name, float time, bool loop, RigPose& out) const { lib.sample(lib.find(name), time, loop, out); }
float Animator::length_(const char* name) const {
    const int i = lib.find(name);
    return i < 0 ? 1.0f : maxf(0.05f, lib.clips[i].duration);
}

// La posa calcolata dal gioco, riscritta per lo scheletro completo (per cio che non ha un movimento registrato).
void Animator::computed(const Pose& pose, const Rig& rig, RigPose& out) const {
    const Skeleton k = buildSkeleton({0, 0, 0}, 0, 1.0f, pose);
    Quat g[13];
    for (int i = 0; i < 13; i++) g[i] = quatFromMatrix(inverse(gameBone(restSkeleton(), i)) * gameBone(k, i));
    Quat r[B_COUNT];
    r[B_ROOT] = g[B_ROOT];
    r[B_SPINE1] = nlerp(g[B_ROOT], g[B_TORSO], 0.33f);
    r[B_SPINE2] = nlerp(g[B_ROOT], g[B_TORSO], 0.66f);
    r[B_NECK] = nlerp(g[B_TORSO], g[B_HEAD], 0.5f);
    for (int i = B_TORSO; i <= B_KNL; i++) r[i] = g[i];
    r[B_CLAVR] = r[B_CLAVL] = g[B_TORSO];
    r[B_FOOTR] = r[B_BALLR] = g[B_KNR];
    r[B_FOOTL] = r[B_BALLL] = g[B_KNL];
    int n = 0;
    const int* ids = boneOrder(n);
    Quat world[B_COUNT];
    RigPose grip, open;
    clip("Sword_Idle", 0, true, grip);
    clip("Idle_Loop", 0, true, open);
    for (int i = 0; i < n; i++) {
        const int b = ids[i], p = boneParent(b);
        if (b >= B_FINGR) {   // le dita: chiuse sull'arma a destra, rilassate a sinistra
            out.local[b] = b < B_FINGL ? grip.local[b] : open.local[b];
            continue;
        }
        world[b] = normalize(r[b] * conj(rig.align[b]));
        out.local[b] = p < 0 ? world[b] : normalize(conj(world[p]) * world[b]);
    }
    const Vec3 moved = transformPoint({0, 0, 0}, k.root) - gameJoint(B_ROOT);
    out.pelvis = moved * (1.0f / maxf(0.1f, rig.rest[B_ROOT].y));
}

void Animator::pose(const PoseInput& in, const Rig& rig, AnimState& s, RigFrame& out) const {
    const Actor& a = *in.actor;
    const KindDef& d = kindDef(a.kind);
    const float dt = s.last < 0 ? 0.0f : clampf(in.time - s.last, 0.0f, 0.1f);
    s.last = in.time;
    if (s.key < 0) {   // appena apparso: ognuno col suo passo
        s.phase = a.walkPhase / TAU;
        s.clock = std::fmod(std::fabs(a.home.x * 0.73f + a.home.z * 0.41f), 10.0f);
        s.speed = std::fabs(a.speed);
        s.stance = in.alert ? 1.0f : 0.0f;
    }
    s.clock += dt;

    const bool civil = talker(a.kind), hollow = a.kind == K_HOLLOW;
    const bool armed = !civil && !hollow && !in.sheathed;
    const bool twoHands = armed && (d.weapon == WP_HALBERD || d.weapon == WP_GREATSWORD);
    const float t = maxf(0.0f, in.t);
    float yaw = 0;            // scostamento del verso disegnato
    float turn = 0;           // gambe girate
    float ikRight = 0, ikLeft = 0;
    float fadeTime = 0.2f;
    int key = a.state * 100;
    RigPose pose, other;
    bool posed = false;       // viene dalla posa calcolata (che ha gia dentro il fluttuare del Conte)

    // ---- In piedi: fermo, al passo, di corsa.
    auto locomotion = [&](RigPose& p) {
        s.speed = lerpf(s.speed, std::fabs(a.speed), dampf(10.0f, dt));
        const float v = s.speed;
        const bool low = a.crouching;
        const char* idle = low ? "Crouch_Idle_Loop" : hollow ? "Zombie_Idle_Loop" : "Idle_Loop";
        if (a.kind == K_GALILEO) idle = "Idle_Lantern_Loop";
        const char* walk = low ? "Crouch_Fwd_Loop" : hollow ? "Zombie_Walk_Fwd_Loop" : "Walk_Loop";
        clip(idle, s.clock, true, p);
        // La guardia: bassa e larga in combattimento, rilassata (ma con l'arma in pugno) negli altri momenti.
        s.stance = lerpf(s.stance, in.alert ? 1.0f : 0.0f, dampf(6.0f, dt));
        if (armed && !low) {
            RigPose guard;
            clip("Sword_Idle", s.clock, true, guard);
            const float calm = 1.0f - saturate(v / 1.1f);
            blend(p, guard, s.stance * calm);
            overlay(p, guard, PART_ARM_R, (1.0f - s.stance) * calm);
        }
        if (v < 0.06f) return;
        float jog = low ? 0.0f : smooth01((v - 2.6f) / 1.6f), sprint = low ? 0.0f : smooth01((v - 5.6f) / 1.5f);
        const float legs = maxf(0.3f, rig.rest[B_ROOT].y * d.scale);
        auto stride = [&](const char* name) {
            const int i = lib.find(name);
            return i < 0 || lib.clips[i].stride < 0.1f ? 1.3f : lib.clips[i].stride * legs;
        };
        const float step = lerpf(lerpf(stride(walk), stride("Jog_Fwd_Loop"), jog), stride("Sprint_Loop"), sprint);
        // Il verso del passo: girando le gambe verso dove si va, o camminando all'indietro.
        const Vec3 moved = (a.pos - a.prevPos) * (1.0f / kStep);
        const float ahead = dot(moved, yawDir(a.yaw)), side = dot(moved, yawRight(a.yaw));
        float direction = a.speed < 0 ? -1.0f : 1.0f, wanted = 0;
        if (ahead * ahead + side * side > 0.36f) {
            wanted = std::atan2(side, ahead);
            direction = 1.0f;
            if (std::fabs(wanted) > 1.85f) direction = -1.0f, wanted += wanted > 0 ? -PI : PI;
            wanted = clampf(wanted, -1.25f, 1.25f);
        }
        s.turn = lerpf(s.turn, wanted, dampf(9.0f, dt));
        turn = s.turn * saturate(v / 1.0f);
        s.phase += direction * minf(v / maxf(0.2f, step), 2.1f) * dt;
        s.phase -= std::floor(s.phase);
        RigPose gait, fast;
        clip(walk, s.phase * length_(walk), true, gait);
        if (jog > 0) clip("Jog_Fwd_Loop", s.phase * length_("Jog_Fwd_Loop"), true, fast), blend(gait, fast, jog);
        if (sprint > 0) clip("Sprint_Loop", s.phase * length_("Sprint_Loop"), true, fast), blend(gait, fast, sprint);
        const float moving = smooth01(v / 1.1f);
        blend(p, gait, moving);
        if (armed && !low) {   // l'arma resta impugnata mentre si cammina
            RigPose held;
            clip("Sword_Idle", s.clock, true, held);
            overlay(p, held, PART_ARM_R, moving * (0.8f - 0.45f * sprint));
        }
    };

    if (!forced.empty()) {
        clip(forced.c_str(), forcedTime, false, pose);
        key = 9500;
        fadeTime = 0.02f;
    } else if (in.scripted) {
        computed(in.pose, rig, pose);
        posed = true;
        key = 9000;
        fadeTime = 0.25f;
        s.turn = 0;
    } else switch (a.state) {
    case ST_IDLE: {
        key += a.crouching ? 1 : 0;
        locomotion(pose);
        s.guard = clampf(s.guard + (a.blocking ? dt * 9.0f : -dt * 6.0f), 0.0f, 1.0f);
        if (s.guard > 0) {
            if (d.look.shield) clip("Idle_Shield_Loop", s.clock, true, other);
            else clip("Sword_Block", 0.33f, false, other);
            overlay(pose, other, PART_UPPER, smooth01(s.guard));
        } else if (d.look.shield && armed) {
            clip("Idle_Shield_Loop", s.clock, true, other);
            overlay(pose, other, PART_ARM_L, 0.35f);
        }
        if (in.talking && s.speed < 0.3f) {
            clip("Idle_Talking_Loop", s.clock, true, other);
            overlay(pose, other, PART_UPPER, 1.0f);
        }
        if (twoHands && s.speed < 3.0f && s.guard <= 0) ikLeft = 0.9f;
        break;
    }
    case ST_ATTACK: {
        if (a.attack < 0 || a.attack >= (int)d.attacks.size()) {
            locomotion(pose);
            break;
        }
        const Attack& atk = d.attacks[a.attack];
        key += 1 + a.attack;
        fadeTime = minf(0.12f, atk.windup * 0.6f);
        const Swing* swing = nullptr;
        static const Swing slashR{"Sword_Regular_A", "Sword_Regular_A_Rec", 0.02f, 0.19f, 0.31f, 1.05f};
        static const Swing slashL{"Sword_Regular_B", "Sword_Regular_B_Rec", 0.02f, 0.21f, 0.33f, 1.20f};
        static const Swing overhead{"Sword_Heavy_Combo", nullptr, 2.10f, 2.58f, 2.80f, 3.90f};
        static const Swing sweep{"Sword_Heavy_Combo", nullptr, 0.05f, 0.37f, 0.60f, 1.05f};
        static const Swing lunge{"Sword_Dash", nullptr, 0.0f, 0.27f, 0.42f, 1.30f};
        static const Swing thrust{"Punch_Cross", nullptr, 0.0f, 0.16f, 0.27f, 0.95f};
        static const Swing cast{"Spell_Simple_Enter", "Spell_Simple_Shoot", 0.0f, 0.55f, 0.80f, 1.03f};
        switch (atk.anim) {
        case AN_SLASH_R: swing = &slashR; break;
        case AN_SLASH_L: swing = &slashL; break;
        case AN_OVERHEAD: swing = &overhead; break;
        case AN_SWEEP: swing = &sweep; break;
        case AN_THRUST: swing = atk.type == AT_CHARGE ? &lunge : &thrust; break;
        case AN_CAST: swing = &cast; break;
        default: break;   // il resto usa la posa calcolata
        }
        const float strike = atk.windup + atk.active;
        if (swing) {
            float u;
            if (t < atk.windup) u = lerpf(swing->begin, swing->hit0, easeOut(t / maxf(0.01f, atk.windup)));
            else if (t < strike) u = lerpf(swing->hit0, swing->hit1, (t - atk.windup) / maxf(0.01f, atk.active));
            else u = lerpf(swing->hit1, swing->end, smooth01((t - strike) / maxf(0.01f, atk.recover)));
            const float first = length_(swing->first);
            if (swing->then && u > first) clip(swing->then, u - first, false, pose);
            else clip(swing->first, u, false, pose);
            if (t > strike) {   // alla fine del recupero si torna in guardia
                clip("Sword_Idle", s.clock, true, other);
                if (!armed) clip(hollow ? "Zombie_Idle_Loop" : "Idle_Loop", s.clock, true, other);
                blend(pose, other, smooth01(((t - strike) / maxf(0.01f, atk.recover) - 0.6f) / 0.4f));
            }
        } else
            computed(in.pose, rig, pose), posed = true;
        // Il braccio va dove va l'arma simulata: tutto nel colpo, a sfumare prima e dopo.
        if (t < atk.windup) ikRight = smooth01((t / maxf(0.01f, atk.windup) - 0.35f) / 0.65f);
        else if (t < strike) ikRight = 1.0f;
        else ikRight = 1.0f - smooth01((t - strike) / maxf(0.01f, atk.recover * 0.4f));
        if (twoHands || (d.weapon == WP_STAFF && atk.anim == AN_SWEEP)) ikLeft = ikRight;
        s.speed = 0;
        break;
    }
    case ST_ROLL: {
        fadeTime = 0.08f;
        const float u = saturate(t / maxf(a.dur, 0.01f));
        clip("Roll", u * 1.25f, false, pose);
        if (length(a.moveDir) > 0.1f) {
            yaw = yawOf(a.moveDir) - a.yaw;
            while (yaw > PI) yaw -= TAU;
            while (yaw < -PI) yaw += TAU;
            yaw *= 1.0f - smooth01((u - 0.8f) / 0.2f);
        }
        break;
    }
    case ST_JUMP: {
        fadeTime = 0.1f;
        if (t < 0.25f) clip("Jump_Start", 0.45f + t, false, pose);
        else clip("Jump_Loop", t, true, pose);
        if (armed) {
            clip("Sword_Idle", s.clock, true, other);
            overlay(pose, other, PART_ARM_R, 0.8f);
        }
        break;
    }
    case ST_HURT: {
        fadeTime = 0.06f;
        const float u = saturate(t / maxf(a.dur, 0.01f));
        if (a.dur > 0.55f) clip("Hit_Knockback", u * length_("Hit_Knockback"), false, pose);
        else {
            const bool high = ((int)(std::fabs(a.home.x * 7.0f) + a.hp) & 1) != 0;
            const char* name = high ? "Hit_Head" : "Hit_Chest";
            clip(name, u * length_(name), false, pose);
        }
        break;
    }
    case ST_STAGGER: {   // equilibrio spezzato: in ginocchio
        fadeTime = 0.12f;
        const float left = a.dur - t;
        const float u = left < 0.45f ? lerpf(5.15f, 4.2f, saturate(left / 0.45f)) : t < 0.35f ? t / 0.35f * 1.15f : 1.15f + (t - 0.35f) * 0.12f;
        clip("Fixing_Kneeling", u, false, pose);
        break;
    }
    case ST_DEAD: {
        fadeTime = 0.12f;
        clip("Death01", t * 1.1f, false, pose);
        break;
    }
    case ST_HEAL: {
        locomotion(pose);
        computed(in.pose, rig, other);   // beve con la sinistra, la destra tiene l'arma
        const float u = saturate(t / 0.3f) * saturate((a.dur - t) / 0.25f);
        overlay(pose, other, PART_ARM_L, u);
        overlay(pose, other, PART_UPPER, u * 0.35f);
        break;
    }
    default:   // passo indietro, riposo, ruggito
        computed(in.pose, rig, pose);
        posed = true;
        fadeTime = a.state == ST_BACKSTEP ? 0.08f : 0.25f;
        break;
    }

    // ---- Il pugno si chiude su quello che si tiene (in alcuni movimenti la mano e aperta).
    if (forced.empty() && !in.scripted && a.state != ST_DEAD && armed) {
        clip("Sword_Idle", 0, true, other);
        overlay(pose, other, PART_FINGERS_R, 1.0f);
        if (d.look.shield || twoHands) {   // a sinistra, lo stesso pugno allo specchio
            for (int i = 0; i < 15; i++) {
                const Quat q = other.local[B_FINGR + i];
                other.local[B_FINGL + i] = {q.x, -q.y, -q.z, q.w};
            }
            overlay(pose, other, PART_FINGERS_L, 1.0f);
        }
    }

    // ---- Dissolvenza tra un movimento e l'altro.
    if (key != s.key) {
        if (s.key >= 0) {
            s.from = s.shown;
            s.fade = 0;
            s.fadeTime = maxf(0.02f, fadeTime);
        }
        s.key = key;
    }
    if (s.fade < 1.0f) {
        s.fade = minf(1.0f, s.fade + dt / s.fadeTime);
        RigPose mixed = s.from;
        blend(mixed, pose, smooth01(s.fade));
        pose = mixed;
    }
    s.shown = pose;

    // ---- Ritocchi che non passano dalla dissolvenza.
    // Il Conte non tocca terra (i movimenti registrati non lo sanno).
    if (a.kind == K_CONTE && !posed && a.state != ST_DEAD && a.state != ST_STAGGER)
        pose.pelvis.y += (0.28f + std::sin(in.time * 1.7f) * 0.07f) / maxf(0.1f, rig.rest[B_ROOT].y);
    place(rig, pose, turn, out);
    if (!in.scripted && (in.headPitch != 0 || in.headTurn != 0)) {
        const Quat extra = axisAngle({0, 1, 0}, in.headTurn * DEG) * axisAngle({1, 0, 0}, in.headPitch * DEG);
        out.rot[B_NECK] = normalize(nlerp(Quat(), extra, 0.35f) * out.rot[B_NECK]);
        out.pos[B_HEAD] = out.pos[B_NECK] + rotate(out.rot[B_NECK], rig.rest[B_HEAD] - rig.rest[B_NECK]);
        out.rot[B_HEAD] = normalize(extra * out.rot[B_HEAD]);
    }
    out.yaw = yaw;

    // A terra l'arma si corica invece di restare ritta nel pugno.
    if (a.state == ST_DEAD && !in.scripted && forced.empty()) {
        const float w = smooth01((t - 0.7f) / 0.6f);
        const Vec3 aim = rotate(out.rot[B_HANDR], Vec3(0, 0, 1));
        const Vec3 flat(aim.x, 0, aim.z);
        if (w > 0 && length(flat) > 0.05f)
            trail(rig, out, B_HANDR, normalize(nlerp(Quat(), fromTo(aim, flat), w) * out.rot[B_HANDR]));
    }

    // ---- La mano sull'arma simulata (cosi quello che si vede colpisce davvero).
    if (ikRight > 0.001f) {
        const Skeleton sim = buildSkeleton({0, 0, 0}, 0, 1.0f, evalPose(a, t, in.time));
        const Quat chest = quatFromMatrix(inverse(restSkeleton().torso) * sim.torso);
        const Vec3 pelvis = rig.rest[B_ROOT] + (transformPoint({0, 0, 0}, sim.root) - gameJoint(B_ROOT));
        const Vec3 shoulder = transformPoint({0, 0, 0}, sim.shR) - rotate(chest, gameJoint(B_SHR) - rig.rest[B_SHR]);
        brace(rig, out, pelvis, shoulder, ikRight);
        const Quat hand = quatFromMatrix(inverse(restSkeleton().handR) * sim.handR);
        const Vec3 grip = transformPoint({0, 0, 0}, sim.handR);
        reach(rig, out, false, grip - rotate(hand, rig.grip[0] - rig.rest[B_HANDR]), hand, ikRight);
    }    if (ikLeft > 0.001f) {
        const Quat right = out.rot[B_HANDR];
        const Vec3 grip = out.pos[B_HANDR] + rotate(right, rig.grip[0] - rig.rest[B_HANDR]);
        const float along = d.weapon == WP_GREATSWORD ? -0.17f : d.weapon == WP_HALBERD ? 0.42f : 0.36f;
        const Vec3 point = grip + rotate(right, Vec3(0, 0, along));
        const Quat hand = out.rot[B_HANDL];
        reach(rig, out, true, point - rotate(hand, rig.grip[1] - rig.rest[B_HANDL]), hand, ikLeft);
    }
    finish(rig, out);
}

void Animator::matrices(const Rig& rig, const RigFrame& f, const Mat4& world, Mat4 out[kBones]) {
    for (int b = 0; b < B_COUNT; b++) {
        // Le ossa a meta ruotano attorno al giunto di sotto.
        const Vec3 rest = b == B_ELHR ? rig.rest[B_ELR] : b == B_ELHL ? rig.rest[B_ELL] : b == B_KNHR ? rig.rest[B_KNR]
                        : b == B_KNHL ? rig.rest[B_KNL] : rig.rest[b];
        out[b] = translation(rest * -1.0f) * rotationMatrix(f.rot[b]) * translation(f.pos[b]) * world;
    }
}

Skeleton Animator::gameSkeleton(const Rig& rig, const Mat4 bones[kBones]) {
    Skeleton k;
    Mat4* all[13] = {&k.root, &k.torso, &k.head, &k.shR, &k.elR, &k.handR, &k.shL, &k.elL, &k.handL, &k.hipR, &k.knR, &k.hipL, &k.knL};
    for (int i = 0; i < 13; i++) {
        // Busto e testa come nello scheletro di gioco (mantello, occhi); gli arti sui giunti veri del corpo.
        const Vec3 origin = i <= B_HEAD ? gameJoint(i) : i == B_HANDR ? rig.grip[0] : i == B_HANDL ? rig.grip[1] : rig.rest[i];
        *all[i] = translation(origin) * bones[i];
    }
    return k;
}
