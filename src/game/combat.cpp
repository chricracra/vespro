// Attacchi, colpi, danni, proiettili, aree di pericolo e particelle.
#include <algorithm>
#include "game.h"

void Game::sound(Sfx s, const Vec3& at, float volume, float pitch) {
    if (actors.empty()) return;
    Vec3 d = at - player().pos;
    float dist = lengthXZ(d);
    float vol = volume / (1.0f + maxf(dist - 3.0f, 0.0f) * 0.09f);
    float pan = dist > 0.5f ? dot(d * (1.0f / dist), yawRight(camYaw)) * 0.6f : 0.0f;
    audio::play(s, vol, pan, pitch * rng.range(0.94f, 1.06f));
}

void Game::burst(const Vec3& pos, const Vec3& color, int count, float speed, float size, float life, bool additive, float gravity) {
    for (int i = 0; i < count && particles.size() < 3500; i++) {
        float a = fxRng.range(0, TAU), u = fxRng.range(-0.3f, 1.0f);
        float r = std::sqrt(maxf(0.0f, 1.0f - u * u));
        Vec3 v(std::cos(a) * r, u, std::sin(a) * r);
        Particle p;
        p.pos = pos;
        p.vel = v * (speed * fxRng.range(0.3f, 1.0f));
        p.maxLife = p.life = life * fxRng.range(0.6f, 1.2f);
        p.size = size * fxRng.range(0.6f, 1.3f);
        p.gravity = gravity;
        p.drag = 2.2f;
        p.color = color;
        p.alpha = 1.0f;
        p.additive = additive;
        particles.push_back(p);
    }
}

void Game::startAttack(int i, int attack) {
    Actor& a = actors[i];
    const KindDef& d = kindDef(a.kind);
    a.state = ST_ATTACK;
    a.attack = attack;
    a.t = 0;
    const Attack& k = d.attacks[attack];
    a.dur = k.windup + k.active + k.recover;
    a.hitMask.reset();
    a.fired = a.fired2 = a.sweeping = false;
    a.blocking = false;
    a.speed = 0;
    if (k.type == AT_NOVA) sound(SFX_CAST, a.pos, 0.8f, 0.6f);
    if (k.type == AT_LEAP) sound(SFX_ROAR, a.pos, 0.6f, 1.2f);
    if (k.type == AT_VOLLEY || k.type == AT_GROUND || k.type == AT_RING) sound(SFX_CAST, a.pos, 0.8f, 1.0f);
}

// Il colore degli incantesimi e degli urti di ogni creatura.
static Vec3 magicColor(Kind kind, int phase) {
    switch (kind) {
    case K_MONK: return {0.25f, 1.0f, 0.75f};
    case K_PENDENTE: return phase ? Vec3(1.0f, 0.4f, 0.08f) : Vec3(1.0f, 0.6f, 0.2f);
    case K_LAVANDAIA: return {0.30f, 0.65f, 1.0f};
    case K_CAPITANO: return {1.0f, 0.75f, 0.25f};
    default: return {0.65f, 0.35f, 1.0f};
    }
}
static Vec3 impactColor(Kind kind, int phase) {
    if (kind == K_LAVANDAIA || kind == K_CAPITANO || (kind == K_PENDENTE && phase)) return magicColor(kind, phase);
    return {0.8f, 0.65f, 0.45f};
}

static float segDistXZ(const Vec3& p, const Vec3& a, const Vec3& b) {
    float dx = b.x - a.x, dz = b.z - a.z;
    float l2 = dx * dx + dz * dz;
    float t = l2 > 1e-6f ? saturate(((p.x - a.x) * dx + (p.z - a.z) * dz) / l2) : 0.0f;
    float ex = a.x + dx * t - p.x, ez = a.z + dz * t - p.z;
    return std::sqrt(ex * ex + ez * ez);
}

// Colpo "spazzato": il segmento dell'arma è interpolato tra il passo precedente e quello attuale.
void Game::sweepHits(int ai, const Attack& k) {
    Actor& a = actors[ai];
    const KindDef& d = kindDef(a.kind);
    Vec3 base, tip;
    float t = minf(a.t, k.windup + k.active);
    if (!a.sweeping) {
        weaponSegment(a, k.windup, time, a.prevBase, a.prevTip);
        a.sweeping = true;
    }
    weaponSegment(a, t, time, base, tip);
    const float width = 0.22f * d.scale;
    const int steps = 6;
    for (int s = 1; s <= steps; s++) {
        float u = s / (float)steps;
        Vec3 b = lerp3(a.prevBase, base, u), e = lerp3(a.prevTip, tip, u);
        float lo = minf(b.y, e.y) - 0.7f * d.scale, hi = maxf(b.y, e.y) + 0.7f * d.scale;
        if (ai == 0) breakProps(a.pos, e, width);
        for (int j = 0; j < (int)actors.size() && j < 512; j++) {
            if ((j == 0) == (ai == 0)) continue;   // niente fuoco amico
            Actor& v = actors[j];
            if (!v.alive() || a.hitMask.test(j)) continue;
            if (v.pos.y > hi || v.pos.y + v.height() < lo) continue;
            float reach = kindDef(v.kind).radius + width;
            // Vale anche il tratto dal corpo alla punta: un bersaglio a ridosso viene colpito.
            if (segDistXZ(v.pos, a.pos, e) > reach) continue;
            a.hitMask.set(j);
            int flags = DF_MELEE;
            if (k.flags & AF_UNPARRYABLE) flags |= DF_UNPARRYABLE;
            if (k.flags & AF_HEAVY) flags |= DF_HEAVY;
            float dmg = k.damage * (ai == 0 ? damageScale() * attackBoost : 1.0f);
            // Dove la lama tocca: sulla superficie del corpo, dalla parte di chi colpisce.
            Vec3 toward = a.pos - v.pos;
            toward.y = 0;
            hitAt = v.pos + normalize(toward) * (kindDef(v.kind).radius * 0.9f) +
                    Vec3(0, clampf((b.y + e.y) * 0.5f - v.pos.y, 0.35f * v.height(), 0.78f * v.height()), 0);
            hitDir = tip - a.prevTip;
            if (length(hitDir) < 0.05f) hitDir = yawRight(a.yaw);
            hitKnown = true;
            damage(j, dmg, k.poise, a.pos, flags, ai);
            hitKnown = false;
            if (ai == 0) fervor = minf(100.0f, fervor + 8.0f);
            if (a.state != ST_ATTACK) return;   // parato: l'attacco è interrotto
        }
    }
    a.prevBase = base;
    a.prevTip = tip;
    // La lama che urta pietra o legno sprizza scintille. Si tasta tutta, dal corpo alla punta: la punta
    // da sola scavalca un muro fra un passo e l'altro.
    if (ai == 0 && !sparked) {
        const Vec3 root(a.pos.x, tip.y, a.pos.z);
        const float reach = distXZ(root, tip);
        for (float s = 0.45f; s <= reach; s += 0.08f) {
            const Vec3 q = lerp3(root, tip, s / reach);
            if (!world.solidAt(q, 0.05f, false)) continue;
            sparked = true;
            const Vec3 back = normalize(root - q), at = q + back * 0.16f;   // davanti alla parete, non dentro
            fxFlash(at, {4.6f, 3.2f, 1.4f}, 0.8f, 0.12f, 0.35f);
            fxSparks(at, back + Vec3(0, 0.5f, 0), 0.95f, 30, 7.5f, {4.6f, 2.5f, 0.6f});
            fxChips(at, back, 9, {0.34f, 0.28f, 0.22f});
            fxDust(q + back * 0.25f - Vec3(0, 0.15f, 0), 4, 0.22f, 0.30f, {0.55f, 0.47f, 0.36f});
            sound(SFX_BLOCK, q, 0.55f, 1.35f);
            shake = maxf(shake, 0.12f);
            break;
        }
    }
}

void Game::updateAttack(int i, float dt) {
    const KindDef& d = kindDef(actors[i].kind);
    const Attack k = d.attacks[actors[i].attack];
    const bool isPlayer = i == 0;
    Actor& a = actors[i];
    Actor& p = actors[0];
    const float t = a.t, w = k.windup, end = w + k.active;

    // Rotazione verso il bersaglio durante la preparazione.
    if (t < w * 0.85f) {
        int target = isPlayer ? (riposteTarget >= 0 && k.type == AT_RIPOSTE ? riposteTarget : lockTarget) : 0;
        if (target >= 0 && target < (int)actors.size())
            a.yaw = turnToward(a.yaw, yawOf(actors[target].pos - a.pos), k.track * dt);
    }

    // Affondo.
    if (k.lunge > 0 && k.type != AT_LEAP && t >= w * 0.7f && t < end) {
        float v = k.lunge / (end - w * 0.7f);
        bool contact = false;
        for (int j = 0; j < (int)actors.size(); j++) {
            if (j == i || (j != 0 && !isPlayer) || !actors[j].alive()) continue;
            Vec3 to = actors[j].pos - a.pos;
            if (lengthXZ(to) < d.radius + kindDef(actors[j].kind).radius + 0.35f * d.scale && dot(to, yawDir(a.yaw)) > 0) contact = true;
        }
        if (!contact) a.pos += yawDir(a.yaw) * (v * dt);
    }

    if (!a.fired && t >= w) {
        a.fired = true;
        if (k.damage > 0 && (k.type == AT_MELEE || k.type == AT_CHARGE || k.type == AT_SHOCK || k.type == AT_WAVE ||
                             k.type == AT_PLUNGE || k.type == AT_ART))
            sound((k.flags & AF_HEAVY) || d.scale > 1.3f ? SFX_SWING_HEAVY : SFX_SWING, a.pos, 0.8f, d.scale > 1.5f ? 0.8f : 1.0f);
        Vec3 fwd = yawDir(a.yaw);
        switch (k.type) {
        case AT_VOLLEY: {
            int n = a.kind == K_MONK ? 1 : (a.phase ? 6 : 4);
            Vec3 from = a.pos + Vec3(0, 1.7f * d.scale, 0) + fwd * (0.6f * d.scale);
            Vec3 aim = normalize(p.pos + Vec3(0, 1.0f, 0) - from);
            for (int j = 0; j < n; j++) {
                float off = (j - (n - 1) * 0.5f) * 0.28f;
                float yw = yawOf(aim) + off;
                float flat = lengthXZ(aim);
                Vec3 dir(std::sin(yw) * flat, aim.y + (n > 1 ? rng.range(0.0f, 0.22f) : 0.0f), std::cos(yw) * flat);
                Vec3 color = magicColor(a.kind, a.phase);
                projectiles.push_back({from, normalize(dir) * (a.kind == K_MONK ? 11.0f : 10.0f + j * 0.5f), 4.5f, 0.28f, k.damage,
                                       k.poise, a.kind == K_MONK ? 1.1f : 1.8f, i, false, color});
            }
            break;
        }
        case AT_GROUND: {
            int n = a.phase ? 8 : 4;
            const Arena* ar = a.arena >= 0 ? &world.arenas[a.arena] : nullptr;
            Vec3 color = magicColor(a.kind, a.phase);
            for (int j = 0; j < n; j++) {
                Vec3 at = p.pos;
                if (j > 0) at += Vec3(rng.range(-7, 7), 0, rng.range(-7, 7));
                if (ar) {
                    Vec3 c(ar->x, 0, ar->z);
                    Vec3 off = at - c;
                    off.y = 0;
                    at = c + off;
                    ar->clamp(at, 1.5f);
                }
                at.y = world.ground(at.x, at.z);
                hazards.push_back({at, k.radius, 1.0f + j * 0.14f, 0, k.damage, false, color, i});
            }
            break;
        }
        case AT_NOVA: {
            Vec3 color = magicColor(a.kind, a.phase);
            hazards.push_back({a.pos, k.radius, 0.0f, 0, k.damage, false, color, i});
            shake = maxf(shake, 0.4f);
            break;
        }
        case AT_RING: {
            Vec3 color = magicColor(a.kind, a.phase);
            rings.push_back({a.pos, 1.0f, 9.5f, k.radius, k.damage, false, color, i});
            rings.push_back({a.pos, -4.0f, 9.5f, k.radius, k.damage, false, color, i});
            sound(SFX_BOOM, a.pos, 0.8f, 1.2f);
            break;
        }
        case AT_WAVE: {
            int n = a.phase ? 3 : 1;
            for (int j = 0; j < n; j++) {
                Vec3 dir = yawDir(a.yaw + (j - (n - 1) * 0.5f) * 0.45f);
                Vec3 from = a.pos + dir * 1.8f + Vec3(0, 0.6f, 0);
                projectiles.push_back({from, dir * 13.0f, 2.2f, 1.0f, k.damage, k.poise, 0, i, true,
                                       a.kind == K_LAVANDAIA ? magicColor(a.kind, a.phase) : a.phase ? Vec3(1.0f, 0.4f, 0.08f) : Vec3(1.0f, 0.8f, 0.3f)});
            }
            break;
        }
        case AT_TELEPORT: {
            burst(a.pos + Vec3(0, 1.5f, 0), {0.6f, 0.35f, 1.0f}, 50, 5.0f, 0.22f, 0.8f, true, 0);
            fxDust(a.pos, 10, 0.8f, 0.9f, {0.09f, 0.03f, 0.16f});
            const Arena* ar = a.arena >= 0 ? &world.arenas[a.arena] : nullptr;
            Vec3 best = a.pos;
            for (int tries = 0; tries < 12; tries++) {
                float ang = rng.range(0, TAU), r = ar ? rng.range(2.0f, maxf(2.5f, ar->radius - 3.0f)) : 8.0f;
                Vec3 c = ar ? Vec3(ar->x, 0, ar->z) : a.pos;
                Vec3 cand = c + yawDir(ang) * r;
                if (ar) ar->clamp(cand, 2.0f);
                best = cand;
                if (distXZ(cand, p.pos) > 8.0f) break;
            }
            best.y = world.ground(best.x, best.z);
            a.pos = a.prevPos = best;
            a.yaw = a.prevYaw = yawOf(p.pos - a.pos);
            burst(a.pos + Vec3(0, 1.5f, 0), {0.6f, 0.35f, 1.0f}, 50, 5.0f, 0.22f, 0.8f, true, 0);
            fxDust(a.pos, 10, 0.8f, 0.9f, {0.09f, 0.03f, 0.16f});
            fxRing(a.pos + Vec3(0, 1.3f, 0), {2.6f, 1.2f, 4.2f}, 3.0f, 0.35f);
            sound(SFX_CAST, a.pos, 0.9f, 1.5f);
            break;
        }
        case AT_RIPOSTE:
            if (riposteTarget >= 0 && riposteTarget < (int)actors.size() && actors[riposteTarget].alive() &&
                distXZ(a.pos, actors[riposteTarget].pos) < kindDef(actors[riposteTarget].kind).radius + 3.0f) {
                int target = riposteTarget;
                damage(target, k.damage * damageScale() * attackBoost, 0, a.pos, DF_HEAVY, 0);
                fervor = minf(100.0f, fervor + 25.0f);
                Actor& v = actors[target];
                if (v.alive() && v.state == ST_STAGGER) { v.state = ST_HURT; v.t = 0; v.dur = 0.8f; }
                const Vec3 heart = v.pos + Vec3(0, v.height() * 0.55f, 0);
                fxDrops(heart, fwd + Vec3(0, 0.5f, 0), 0.8f, 34, 7.5f, {0.22f, 0.004f, 0.008f}, 0.075f);
                fxRing(heart, {3.0f, 2.2f, 1.1f}, 1.8f, 0.25f, 0.7f);
                fxFlash(heart, {4.4f, 3.2f, 1.6f}, 1.55f, 0.18f, 0.8f);
                hitstop = 0.14f;
                shake = maxf(shake, 0.35f);
            }
            riposteTarget = -1;
            break;
        case AT_ART: {
            const Vec3 from = a.pos + fwd * 1.2f + Vec3(0, 0.6f, 0);
            projectiles.push_back({from, fwd * 17.0f, 1.2f, 1.0f, k.damage * damageScale() * attackBoost, k.poise, 0, 0, true,
                                   {1.0f, 0.70f, 0.24f}});
            projectiles.back().style = 1;
            sound(SFX_CAST, a.pos, 0.9f, 1.3f);
            sound(SFX_BOOM, a.pos, 0.5f, 1.6f);
            shake = maxf(shake, 0.3f);
            break;
        }
        default: break;
        }
    }

    // Balzo: traiettoria parabolica fino al punto in cui si trovava il giocatore.
    if (k.type == AT_LEAP) {
        float t0 = w * 0.65f, t1 = w + k.active * 0.6f;
        if (t >= t0 && !a.fired2) {
            if (!a.sweeping) {
                a.sweeping = true;
                a.leapFrom = a.pos;
                Vec3 to = p.pos - a.pos;
                to.y = 0;
                float len = length(to);
                a.leapTo = a.pos + normalize(to) * maxf(len - 1.6f * d.scale, 0.0f);
                a.yaw = yawOf(to);
            }
            float u = saturate((t - t0) / (t1 - t0));
            a.pos.x = lerpf(a.leapFrom.x, a.leapTo.x, u);
            a.pos.z = lerpf(a.leapFrom.z, a.leapTo.z, u);
            a.air = 4.0f * 4.5f * u * (1.0f - u);
            if (u >= 1.0f) {
                a.fired2 = true;
                a.air = 0;
                Vec3 at = a.pos + yawDir(a.yaw) * (1.2f * d.scale);
                at.y = world.ground(at.x, at.z);
                Vec3 color = impactColor(a.kind, a.phase);
                hazards.push_back({at, k.radius, 0.0f, 0, k.damage, false, color, i});
                rings.push_back({at, k.radius * 0.7f, 11.0f, k.radius + (a.phase ? 8.0f : 4.5f), k.damage * 0.5f, false, color, i});
                sound(SFX_BOOM, at, 1.0f, 0.9f);
                shake = maxf(shake, 0.7f);
            }
        }
    }

    if ((k.type == AT_MELEE || k.type == AT_CHARGE || k.type == AT_SHOCK) && t >= w && t <= end + dt * 1.5f)
        sweepHits(i, k);
    if (a.state != ST_ATTACK) return;

    if (k.type == AT_SHOCK && !a.fired2 && t >= w + k.active * 0.85f) {
        a.fired2 = true;
        Vec3 base, tip;
        weaponSegment(a, end, time, base, tip);
        Vec3 at(tip.x, world.ground(tip.x, tip.z), tip.z);
        Vec3 color = impactColor(a.kind, a.phase);
        rings.push_back({at, 0.6f, 9.0f, k.radius, k.damage * 0.55f, false, color, i});
        fxDust(at, 18, 1.4f, 0.62f, {0.55f, 0.47f, 0.36f});
        fxChips(at + Vec3(0, 0.1f, 0), {0, 1, 0}, 14, {0.30f, 0.25f, 0.20f});
        fxFlash(at + Vec3(0, 0.3f, 0), {3.8f, 2.8f, 1.4f}, 1.7f, 0.16f, 0.4f);
        sound(SFX_BOOM, at, 0.9f, 1.1f);
        shake = maxf(shake, 0.45f);
    }

    if (t >= a.dur) {
        a.state = ST_IDLE;
        a.t = 0;
        a.air = 0;
        if (!isPlayer) {
            // Seguito della combo, se il giocatore è ancora a tiro.
            if (k.combo >= 0 && p.alive() && distXZ(a.pos, p.pos) < d.attacks[k.combo].maxR + 2.5f && rng.f() < (d.boss ? 0.75f : 0.55f)) {
                startAttack(i, k.combo);
                return;
            }
            a.cooldown = d.boss ? rng.range(a.phase ? 0.15f : 0.4f, a.phase ? 0.7f : 1.1f) : rng.range(0.6f, 1.7f);
            a.cooldown *= difficulty().pause;
        }
    }
}

bool Game::invulnerable() const {
    const Actor& p = actors[0];
    if (god) return true;
    if (p.state == ST_ROLL) return p.t > 0.03f && p.t < 0.46f;
    if (p.state == ST_BACKSTEP) return p.t > 0.02f && p.t < 0.26f;
    return false;
}

// Il colpo passa attraverso i primi istanti della schivata: una sola ricompensa per schivata.
void Game::perfectDodge() {
    const Actor& p = actors[0];
    if (dodgeRewarded || (p.state != ST_ROLL && p.state != ST_BACKSTEP) || p.t > 0.24f) return;
    dodgeRewarded = true;
    slowTime = 0.6f;
    boostTime = 3.0f;
    fervor = minf(100.0f, fervor + 20.0f);
    showToast("Schivata perfetta!");
    sound(SFX_PARRY, p.pos, 0.45f, 1.9f);
    burst(p.pos + Vec3(0, 1.0f, 0), {0.55f, 0.80f, 1.0f}, 26, 3.0f, 0.10f, 0.6f, true, 0);
    fxRing(p.pos + Vec3(0, 1.0f, 0), {0.7f, 1.8f, 3.2f}, 1.8f, 0.32f, 0.3f);
    for (int i = 0; i < 9; i++)   // fili di vento lasciati indietro
        fxSlash(p.pos + Vec3(fxRng.range(-0.45f, 0.45f), fxRng.range(0.3f, 1.8f), fxRng.range(-0.45f, 0.45f)) - p.moveDir * 0.5f, p.moveDir,
                {1.6f, 3.0f, 4.4f}, fxRng.range(0.7f, 1.6f), 0.035f, fxRng.range(0.20f, 0.36f));
}

void Game::damage(int target, float dmg, float poise, const Vec3& from, int flags, int attacker) {
    Actor& v = actors[target];
    if (!v.alive()) return;
    const KindDef& d = kindDef(v.kind);
    // La difficolta agisce qui, sui danni: la vita dei nemici resta quella, cosi si puo cambiare a meta partita.
    if (target == 0) dmg *= difficulty().taken;
    else if (attacker == 0) dmg *= difficulty().dealt;
    Vec3 chest = v.pos + Vec3(0, v.height() * 0.55f, 0);
    Vec3 toSource = from - v.pos;
    toSource.y = 0;
    bool facing = dot(yawDir(v.yaw), normalize(toSource)) > 0.2f;
    Vec3 away = normalize(Vec3(-toSource.x, 0, -toSource.z));

    if (target == 0) {
        if (invulnerable()) {
            perfectDodge();
            return;
        }
        if ((flags & DF_JUMPABLE) && v.air > 0.35f) return;
        if (parryTime > 0 && facing && (flags & DF_MELEE) && !(flags & DF_UNPARRYABLE) && attacker > 0) {
            Actor& a = actors[attacker];
            a.state = ST_STAGGER;
            a.t = 0;
            a.dur = 2.2f;
            a.air = 0;
            parryTime = 0;
            sound(SFX_PARRY, v.pos, 1.0f);
            const Vec3 meet = chest + yawDir(v.yaw) * 0.65f;
            fxClang(meet, yawDir(v.yaw), 1.0f);
            fxFlash(meet, {4.6f, 3.9f, 2.3f}, 1.65f, 0.18f, 0.7f);
            fxRing(meet, {3.2f, 2.4f, 1.1f}, 2.0f, 0.30f, 0.7f);
            fxSparks(meet, {0, 1, 0}, 1.8f, 26, 11.0f, {5.0f, 3.4f, 1.0f}, 0.045f);
            hitstop = 0.12f;
            showToast("Deviato!  Colpisci per il contrattacco");
            return;
        }
        if (v.blocking && facing) {
            stamina -= dmg * 1.15f;
            staminaDelay = 0.8f;
            float chip = (flags & DF_MAGIC) ? dmg * 0.35f : dmg * 0.08f;
            sound(SFX_BLOCK, v.pos, 1.0f);
            fxClang(chest + yawDir(v.yaw) * 0.55f, yawDir(v.yaw), 0.45f);
            if (stamina <= 0) fxRing(chest + yawDir(v.yaw) * 0.55f, {3.4f, 0.9f, 0.4f}, 1.7f, 0.28f, 0.7f);
            if (stamina <= 0) {
                stamina = 0;
                v.state = ST_STAGGER;
                v.t = 0;
                v.dur = 1.2f;
                v.blocking = false;
                chip = dmg * 0.5f;
                showToast("Guardia spezzata");
            } else {
                guardWindow = 0.5f;   // subito dopo si può contrattaccare
            }
            v.hp -= chip;
            v.push = away * 4.0f;
        } else {
            v.hp -= dmg;
            hurtFlash = 1.0f;
            v.flash = 0.12f;
            sound(SFX_HURT, v.pos, 1.0f);
            const Vec3 wound = hitKnown ? hitAt : chest + normalize(toSource) * 0.35f;
            fxFlash(wound, {4.0f, 1.2f, 0.5f}, (flags & DF_HEAVY) ? 1.25f : 0.9f, 0.12f, 0.75f);
            fxDrops(wound, away + Vec3(0, 0.55f, 0), 0.65f, (flags & DF_HEAVY) ? 26 : 16, 5.0f, {0.21f, 0.004f, 0.008f}, 0.058f);
            v.state = ST_HURT;
            v.t = 0;
            v.dur = (flags & DF_HEAVY) || dmg >= 30 ? 0.6f : 0.4f;
            v.blocking = false;
            v.air = 0;
            v.push = away * ((flags & DF_HEAVY) ? 9.0f : 4.5f);
            hitstop = 0.05f;
            shake = maxf(shake, 0.3f);
        }
    } else {
        if (v.state == ST_ROAR) return;
        if ((v.kind == K_KNIGHT || v.kind == K_KINZICA_LOST) && v.state == ST_IDLE && v.aggro && facing && !(flags & DF_HEAVY) && rng.f() < 0.45f) {
            v.hp -= dmg * 0.15f;
            v.poise -= poise * 0.4f;
            sound(SFX_BLOCK, v.pos, 0.9f, 0.9f);
            fxClang(hitKnown ? hitAt + yawDir(v.yaw) * 0.15f : chest + yawDir(v.yaw) * 0.55f, yawDir(v.yaw), 0.4f);
            v.cooldown = minf(v.cooldown, 0.25f);
        } else {
            v.hp -= dmg;
            v.poise -= poise;
            v.flash = 0.12f;
            sound(dmg > 40 ? SFX_HIT_HEAVY : SFX_HIT, v.pos, 1.0f);
            fxHit(hitKnown ? hitAt : chest + normalize(toSource) * (d.radius * 0.9f), hitKnown ? hitDir : yawRight(yawOf(away)) + Vec3(0, 0.3f, 0),
                  (flags & DF_HEAVY) || dmg > 40);
        }
        if (!d.boss) v.aggro = true;
        v.barTimer = 6.0f;
        v.poiseDelay = 5.0f;
        hitstop = maxf(hitstop, (flags & DF_HEAVY) ? 0.09f : 0.05f);
        shake = maxf(shake, (flags & DF_HEAVY) ? 0.25f : 0.1f);
        if (!d.boss) v.push = away * (2.5f / d.scale);
        if (v.hp > 0 && v.poise <= 0 && v.state != ST_STAGGER) {
            v.state = ST_STAGGER;
            v.t = 0;
            v.dur = d.boss ? 2.8f : 2.0f;
            v.poise = v.maxPoise;
            v.air = 0;
            sound(SFX_PARRY, v.pos, 0.6f, 0.6f);
            showToast("Equilibrio spezzato!");
        } else if (v.hp > 0 && d.flinch && v.state != ST_STAGGER &&
                   (v.state != ST_ATTACK || v.t < d.attacks[v.attack].windup * 0.8f)) {
            v.state = ST_HURT;
            v.t = 0;
            v.dur = 0.4f;
        }
    }
    if (v.hp <= 0) {
        v.hp = 0;
        kill(target);
    }
}

void Game::kill(int i) {
    Actor& v = actors[i];
    const KindDef& d = kindDef(v.kind);
    v.state = ST_DEAD;
    v.t = 0;
    v.air = 0;
    v.blocking = false;
    v.speed = 0;
    if (i == 0) {
        deaths++;
        deathTime = 0;
        dropActive = echoes > 0;      // gli echi persi in precedenza svaniscono
        if (dropActive) {
            dropPos = lastSafe;
            dropAmount = echoes;
        }
        echoes = 0;
        lockTarget = -1;
        sound(SFX_DEATH, v.pos, 1.0f);
        saveGame();
        return;
    }
    echoes += d.echoes;
    sound(SFX_ECHO, v.pos, 0.8f);
    const Vec3 heart = v.pos + Vec3(0, v.height() * 0.5f, 0);
    burst(heart, {0.45f, 0.85f, 1.0f}, d.boss ? 160 : 30, d.boss ? 7.0f : 3.0f, 0.18f, d.boss ? 2.2f : 1.1f, true, -1.0f);
    // L'ombra si scioglie in cenere scura e in scintille chiare che salgono.
    fxFlash(heart, {1.4f, 3.1f, 4.4f}, d.boss ? 3.6f : 1.35f, d.boss ? 0.32f : 0.18f, 0.7f);
    fxRing(heart, {0.9f, 2.3f, 3.4f}, d.boss ? 8.0f : 2.0f, d.boss ? 0.8f : 0.40f, 0.5f);
    fxDust(v.pos, d.boss ? 30 : 12, d.boss ? 2.2f : 0.7f, d.boss ? 1.4f : 0.6f, {0.085f, 0.040f, 0.16f});
    for (int n = 0; n < (d.boss ? 90 : 22) && particles.size() < 3400; n++) {
        fxSparks(heart + Vec3(fxRng.range(-0.4f, 0.4f), fxRng.range(-0.6f, 0.6f), fxRng.range(-0.4f, 0.4f)) * (d.boss ? 2.5f : 1.0f), {0, 1, 0},
                 0.5f, 1, d.boss ? 4.5f : 3.0f, {1.3f, 3.0f, 5.0f}, 0.05f);
        Particle& q = particles.back();
        q.gravity = -2.0f;
        q.life = q.maxLife = fxRng.range(0.7f, d.boss ? 2.4f : 1.3f);
        q.bounce = false;
    }
    if (d.boss && v.arena >= 0) {
        bossDead[v.arena] = true;
        activeBoss = -1;
        victory = v.arena == 4 ? "IL PENDENTE È CADUTO" : "GUARDIANO ABBATTUTO";
        victoryTime = 5.0f;
        audio::play(SFX_VICTORY);
        hazards.clear();
        rings.clear();
        projectiles.clear();
        setArenaWalls();
        if (v.arena == 4) showToast("Il Pendolo oscilla ai piedi della Torre");
        saveGame();
    }
    if (lockTarget == i) lockTarget = findLockTarget(0);
}

void Game::separate() {
    for (size_t i = 0; i < actors.size(); i++) {
        Actor& a = actors[i];
        if (!a.alive()) continue;
        for (size_t j = i + 1; j < actors.size(); j++) {
            Actor& b = actors[j];
            if (!b.alive()) continue;
            float dx = b.pos.x - a.pos.x, dz = b.pos.z - a.pos.z;
            float m = kindDef(a.kind).radius + kindDef(b.kind).radius;
            float d2 = dx * dx + dz * dz;
            if (d2 >= m * m) continue;
            // Si può rotolare attraverso i nemici comuni.
            if (i == 0 && a.state == ST_ROLL && !kindDef(b.kind).boss) continue;
            if (std::fabs(a.air - b.air) > 1.5f) continue;
            float d = std::sqrt(d2);
            float nx = d > 1e-4f ? dx / d : 1.0f, nz = d > 1e-4f ? dz / d : 0.0f;
            float over = m - d;
            float wa = kindDef(b.kind).scale * kindDef(b.kind).scale, wb = kindDef(a.kind).scale * kindDef(a.kind).scale;
            float ka = wa / (wa + wb);
            a.pos.x -= nx * over * ka;
            a.pos.z -= nz * over * ka;
            b.pos.x += nx * over * (1 - ka);
            b.pos.z += nz * over * (1 - ka);
        }
    }
}

void Game::updateProjectiles(float dt) {
    Actor& p = actors[0];
    for (size_t i = 0; i < projectiles.size();) {
        Projectile& s = projectiles[i];
        s.life -= dt;
        if (s.homing > 0 && p.alive()) {
            Vec3 want = p.pos + Vec3(0, 1.1f, 0) - s.pos;
            if (length(want) > 3.5f) {
                float speed = length(s.vel);
                Vec3 dir = normalize(lerp3(normalize(s.vel), normalize(want), minf(1.0f, s.homing * dt)));
                s.vel = dir * speed;
            }
        }
        s.pos += s.vel * dt;
        float g = world.ground(s.pos.x, s.pos.z);
        if (s.wave) s.pos.y = g + 0.6f;
        if (fxRng.f() < 0.8f) {
            Particle q;
            q.pos = s.pos + Vec3(fxRng.range(-0.1f, 0.1f), fxRng.range(-0.1f, 0.1f), fxRng.range(-0.1f, 0.1f)) * (s.radius * 4);
            q.vel = {0, fxRng.range(0.1f, 0.8f), 0};
            q.life = q.maxLife = s.wave ? 0.45f : 0.3f;
            q.size = s.radius * (s.wave ? 1.0f : 1.3f);
            q.gravity = 0;
            q.drag = 0;
            q.color = s.color;
            q.alpha = 0.8f;
            q.additive = true;
            particles.push_back(q);
            // La coda dell'incantesimo: fili accesi che restano nella scia.
            fxSparks(q.pos, s.vel * -1.0f, 0.35f, 1, 3.0f, s.color * 3.0f, s.wave ? 0.09f : 0.055f);
        }
        bool gone = s.life <= 0 || (!s.wave && s.pos.y < g - 0.1f) || world.solidAt(s.pos, 0.1f, false);
        if (s.owner == 0) {   // l'onda del Vespro attraversa i nemici
            breakProps(s.pos - s.vel * dt, s.pos, s.radius);
            for (int j = 1; !gone && j < (int)actors.size() && j < 512; j++) {
                const Actor& e = actors[j];
                if (!e.alive() || s.hitMask.test(j) || (e.arena >= 0 && e.arena != activeBoss)) continue;
                if (distXZ(s.pos, e.pos) > s.radius + kindDef(e.kind).radius) continue;
                s.hitMask.set(j);
                damage(j, s.damage, s.poise, s.pos - s.vel * 0.1f, DF_MAGIC | DF_HEAVY, 0);
                if (projectiles.empty()) return;   // un guardiano caduto cancella tutti gli incantesimi
            }
        } else if (!gone && p.alive() && distXZ(s.pos, p.pos) < s.radius + 0.4f) {
            bool vertical = s.wave ? p.air < 0.9f : (s.pos.y > p.pos.y - 0.3f && s.pos.y < p.pos.y + 2.1f);
            if (vertical) {
                if (invulnerable()) {   // chi schiva lascia passare il colpo
                    perfectDodge();
                } else {
                    damage(0, s.damage, s.poise, s.pos - s.vel * 0.2f, DF_MAGIC, s.owner);
                    gone = true;
                }
            }
        }
        if (gone) {
            burst(s.pos, s.color, 12, 3.0f, 0.14f, 0.4f, true, 0);
            fxFlash(s.pos, s.color * 4.0f, 0.9f + s.radius, 0.15f, 0.6f);
            fxSparks(s.pos, {0, 1, 0}, 1.8f, 12, 6.0f, s.color * 3.6f);
            projectiles.erase(projectiles.begin() + i);
        } else {
            i++;
        }
    }
}

void Game::updateHazards(float dt) {
    Actor& p = actors[0];
    for (size_t i = 0; i < hazards.size();) {
        Hazard& h = hazards[i];
        h.age += dt;
        if (!h.done && h.age >= h.delay) {
            h.done = true;
            burst(h.pos + Vec3(0, 0.2f, 0), h.color, (int)(14 + h.radius * 8), 3.0f + h.radius, 0.35f, 0.6f, true, -3.0f);
            fxSparks(h.pos + Vec3(0, 0.15f, 0), {0, 1, 0}, 0.9f, (int)(10 + h.radius * 6), 8.0f, h.color * 3.6f, 0.05f);
            fxDust(h.pos, (int)(6 + h.radius * 3), h.radius * 0.8f, 0.6f, h.color * 0.16f);
            sound(SFX_FIRE, h.pos, 0.6f, 1.0f);
            if (p.alive() && distXZ(h.pos, p.pos) < h.radius + 0.25f) damage(0, h.damage, 30, h.pos, DF_MAGIC | DF_JUMPABLE, h.owner);
        }
        if (h.age > h.delay + 0.35f) hazards.erase(hazards.begin() + i);
        else i++;
    }
    for (size_t i = 0; i < rings.size();) {
        ShockRing& r = rings[i];
        r.r += r.speed * dt;
        if (!r.done && r.r > 0 && p.alive() && std::fabs(distXZ(r.pos, p.pos) - r.r) < 0.55f && p.air < 0.3f) {
            if (invulnerable()) {
                perfectDodge();
            } else {
                r.done = true;
                damage(0, r.damage, 20, r.pos, DF_MAGIC | DF_JUMPABLE, r.owner);
            }
        }
        if (r.r > r.maxR) rings.erase(rings.begin() + i);
        else i++;
    }
}

void Game::updateParticles(float dt) {
    for (size_t i = 0; i < particles.size();) {
        Particle& p = particles[i];
        p.life -= dt;
        p.vel.y -= p.gravity * dt;
        p.vel *= maxf(0.0f, 1.0f - p.drag * dt);
        p.pos += p.vel * dt;
        p.size += p.grow * dt;
        p.rot += p.spin * dt;
        if (p.bounce && p.vel.y < 0) {
            const float floor = world.ground(p.pos.x, p.pos.z) + 0.02f;
            if (p.pos.y < floor && p.pos.y > floor - 0.5f) {   // molto piu sotto e l'Arno: li si cade e basta
                p.pos.y = floor;
                p.vel = {p.vel.x * 0.6f, -p.vel.y * 0.4f, p.vel.z * 0.6f};
                p.spin *= 0.5f;
            }
        }
        if (p.life <= 0) {
            particles[i] = particles.back();
            particles.pop_back();
        } else {
            i++;
        }
    }
    // Atmosfera: cenere nella brughiera, pulviscolo nell'abbazia, braci nella cittadella.
    if (actors.empty() || particles.size() > 2800) return;
    int reg = regionAt(player().pos);
    for (int k = 0; k < 2; k++) {
        Particle q;
        q.pos = player().pos + Vec3(fxRng.range(-18, 18), fxRng.range(0.2f, 7.0f), fxRng.range(-14, 24));
        q.life = q.maxLife = fxRng.range(3.0f, 6.0f);
        q.gravity = 0;
        q.drag = 0;
        if (dawn > 0.3f) {
            q.vel = {fxRng.range(-0.3f, 0.3f), fxRng.range(0.1f, 0.6f), fxRng.range(-0.3f, 0.3f)};
            q.size = 0.07f;
            q.color = {1.0f, 0.85f, 0.45f};
            q.alpha = 0.9f;
            q.additive = true;
        } else if (reg == 0) {
            q.vel = {fxRng.range(0.1f, 0.7f), fxRng.range(-0.45f, -0.1f), fxRng.range(-0.3f, 0.3f)};
            q.size = 0.05f;
            q.color = {0.55f, 0.48f, 0.42f};
            q.alpha = 0.7f;
            q.additive = false;
        } else if (reg == 1) {
            q.vel = {fxRng.range(-0.15f, 0.15f), fxRng.range(0.05f, 0.3f), fxRng.range(-0.15f, 0.15f)};
            q.size = 0.06f;
            q.color = {0.3f, 0.85f, 0.85f};
            q.alpha = 0.55f;
            q.additive = true;
        } else {
            q.vel = {fxRng.range(-0.4f, 0.4f), fxRng.range(0.3f, 1.1f), fxRng.range(-0.4f, 0.4f)};
            q.size = 0.07f;
            q.color = {1.0f, 0.42f, 0.1f};
            q.alpha = 0.9f;
            q.additive = true;
        }
        particles.push_back(q);
    }
}

void Game::breakProps(const Vec3& from, const Vec3& to, float reach) {
    for (size_t i = 0; i < world.props.size() && i < broken.size(); i++) {
        if (broken[i]) continue;
        const Prop& prop = world.props[i];
        if (segDistXZ(prop.pos, from, to) > reach + 0.38f || std::fabs(from.y - prop.pos.y) > 2.0f) continue;
        broken[i] = 1;
        world.colliders[prop.collider].enabled = false;
        const Vec3 away = normalize(Vec3(prop.pos.x - from.x, 0, prop.pos.z - from.z));
        for (int k = 0; k < 16 && debris.size() < 400; k++) {
            Debris d;
            d.pos = prop.pos + Vec3(fxRng.range(-0.25f, 0.25f), fxRng.range(0.15f, 0.95f), fxRng.range(-0.25f, 0.25f));
            d.vel = away * fxRng.range(1.0f, 4.0f) + Vec3(fxRng.range(-1.6f, 1.6f), fxRng.range(1.0f, 4.5f), fxRng.range(-1.6f, 1.6f));
            d.rot = {fxRng.range(0, TAU), fxRng.range(0, TAU), fxRng.range(0, TAU)};
            d.spin = {fxRng.range(-9, 9), fxRng.range(-9, 9), fxRng.range(-9, 9)};
            const float s = fxRng.range(0.6f, 1.2f);
            d.size = prop.type == 0 ? Vec3(0.11f, 0.42f * s, 0.04f) : Vec3(0.20f * s, 0.17f * s, 0.035f);
            d.life = fxRng.range(5.0f, 8.0f);
            d.type = prop.type;
            debris.push_back(d);
        }
        const Vec3 dust = prop.type == 0 ? Vec3(0.30f, 0.20f, 0.12f) : Vec3(0.45f, 0.24f, 0.15f);
        fxDust(prop.pos + Vec3(0, 0.2f, 0), 9, 0.5f, 0.55f, dust);
        fxChips(prop.pos + Vec3(0, 0.6f, 0), away, 12, dust);
        sound(SFX_BLOCK, prop.pos, 0.8f, prop.type == 0 ? 0.55f : 1.7f);
    }
}

// Rimbalzi e attrito delle schegge: solo effetto, non ostacolano nessuno.
void Game::updateDebris(float dt) {
    for (size_t i = 0; i < debris.size();) {
        Debris& d = debris[i];
        d.life -= dt;
        d.vel.y -= 18.0f * dt;
        d.pos += d.vel * dt;
        d.rot += d.spin * dt;
        const float floor = world.ground(d.pos.x, d.pos.z) + 0.03f;
        if (d.pos.y < floor) {
            d.pos.y = floor;
            if (d.vel.y < -1.6f) {
                d.vel = {d.vel.x * 0.6f, -d.vel.y * 0.35f, d.vel.z * 0.6f};
                d.spin *= 0.5f;
            } else {   // si adagia di piatto
                d.vel = {d.vel.x * 0.8f, 0, d.vel.z * 0.8f};
                d.spin = Vec3();
                d.rot.x = PI * 0.5f;
                d.rot.z = 0;
            }
        }
        if (d.life <= 0) {
            debris[i] = debris.back();
            debris.pop_back();
        } else {
            i++;
        }
    }
}
