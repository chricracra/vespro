// Intelligenza artificiale di nemici e boss.
#include "game.h"

static void walk(Actor& e, const Vec3& dir, float speed, float dt, bool backwards) {
    e.pos += dir * (speed * dt);
    e.speed = lerpf(e.speed, backwards ? -speed : speed, dampf(10.0f, dt));
    float sp = std::fabs(e.speed);
    float scale = kindDef(e.kind).scale;
    e.walkPhase += e.speed * dt * TAU / ((1.3f + 0.3f * sp) * scale);
}

// Dove dirigersi per raggiungere 'goal': dritto se si vede, altrimenti lungo le strade.
static Vec3 toward(const World& w, Actor& e, const Vec3& goal, float dt) {
    if (w.clearLine(P2(e.pos), P2(goal))) return goal;
    e.repath -= dt;
    if (e.repath <= 0 || distXZ(e.pos, e.waypoint) < 0.8f) {
        e.repath = 0.8f;
        const std::vector<P2> way = w.map.path(P2(e.pos), P2(goal));
        e.waypoint = way.front().at(e.pos.y);
        // La tappa piu lontana che si vede da qui, fra le prime.
        for (size_t k = 0; k < way.size() && k < 8; k++)
            if (w.clearLine(P2(e.pos), way[k])) e.waypoint = way[k].at(e.pos.y);
    }
    return e.waypoint;
}

void Game::updateEnemy(int i, float dt) {
    Actor& e = actors[i];
    if (!e.active) return;
    const KindDef& d = kindDef(e.kind);
    Actor& p = actors[0];
    const float mul = (d.boss && e.phase) ? 1.14f : 1.0f;
    e.t += dt * mul;
    if (e.poiseDelay > 0) e.poiseDelay -= dt;
    else e.poise = minf(e.maxPoise, e.poise + 30.0f * dt);

    if (e.state == ST_DEAD) {
        if (e.t > 7.0f) e.active = false;
        return;
    }

    // Seconda fase dei boss.
    if (d.boss && e.phase == 0 && e.hp < e.maxHp * 0.5f && e.state != ST_STAGGER) {
        e.phase = 1;
        e.state = ST_ROAR;
        e.t = 0;
        e.dur = 2.4f;
        e.air = 0;
        e.speed = 0;
        e.poise = e.maxPoise;
        sound(SFX_ROAR, e.pos, 1.2f, 0.8f);
        shake = maxf(shake, 0.6f);
        Vec3 color = e.kind == K_PENDENTE ? Vec3(1.0f, 0.4f, 0.08f) : (e.kind == K_CONTE ? Vec3(0.65f, 0.35f, 1.0f) : Vec3(0.9f, 0.7f, 0.4f));
        const Vec3 heart = e.pos + Vec3(0, e.height() * 0.5f, 0);
        burst(heart, color, 140, 11.0f, 0.3f, 1.3f, true, 0);
        fxRing(heart, color * 4.5f, 12.0f, 0.7f, 0.3f);
        fxSparks(heart, {0, 1, 0}, 2.0f, 60, 14.0f, color * 4.0f, 0.08f);
        fxDust(e.pos, 24, 3.0f, 1.2f, color * 0.18f);
        if (distXZ(e.pos, p.pos) < 7.0f) p.push = normalize(Vec3(p.pos.x - e.pos.x, 0, p.pos.z - e.pos.z)) * 16.0f;
        return;
    }

    switch (e.state) {
    case ST_HURT:
        e.speed = 0;
        if (e.t >= e.dur) { e.state = ST_IDLE; e.t = 0; e.cooldown = maxf(e.cooldown, 0.25f); }
        return;
    case ST_STAGGER:
        e.speed = 0;
        if (e.t >= e.dur) { e.state = ST_IDLE; e.t = 0; e.poise = e.maxPoise; e.cooldown = 0.5f; }
        return;
    case ST_ROAR:
        if (e.t >= e.dur) { e.state = ST_IDLE; e.t = 0; e.cooldown = 0.2f; }
        return;
    case ST_ATTACK:
        updateAttack(i, dt * mul);
        return;
    default:
        break;
    }

    Vec3 to = p.pos - e.pos;
    to.y = 0;
    const float dist = length(to);
    const float wantYaw = yawOf(to);
    const float off = std::fabs(wrapAngle(wantYaw - e.yaw));

    if (d.boss) {
        if (activeBoss != e.arena) {
            e.speed = 0;
            return;
        }
        e.aggro = true;
    } else {
        // Accovacciati si viene notati molto piu tardi, e quasi mai alle spalle. Attraverso i muri, mai.
        const float sight = d.aggro * (p.crouching ? 0.45f : 1.0f), hearing = p.crouching ? 1.1f : 5.5f;
        if (!e.aggro && p.alive() && dist < sight && (off < 105 * DEG || dist < hearing) && std::fabs(p.pos.y - e.pos.y) < 5.0f &&
            world.clearLine(P2(e.pos), P2(p.pos))) {
            e.aggro = true;
            e.cooldown = 0.35f;
            e.unseen = 0;
            sound(SFX_ROAR, e.pos, 0.3f, 1.7f / d.scale);
        }
        if (e.aggro) e.unseen = world.clearLine(P2(e.pos), P2(p.pos)) ? 0.0f : e.unseen + dt;
        if (e.aggro && (!p.alive() || distXZ(e.pos, e.home) > 34.0f || dist > d.aggro + 18.0f || e.unseen > 6.0f)) e.aggro = false;
    }

    if (!e.aggro) {
        Vec3 h = e.home - e.pos;
        h.y = 0;
        if (length(h) > 0.6f) {
            Vec3 step = toward(world, e, e.home, dt) - e.pos;
            step.y = 0;
            e.yaw = turnToward(e.yaw, yawOf(step), 4.0f * dt);
            walk(e, normalize(step), d.walk, dt, false);
        } else {
            e.yaw = turnToward(e.yaw, e.homeYaw, 3.0f * dt);
            e.speed = 0;
            e.hp = e.maxHp;
        }
        return;
    }
    if (!p.alive()) {
        e.speed = 0;
        return;
    }

    e.cooldown -= dt * mul;
    // Se il bersaglio e dietro un muro si segue la strada, e non si attacca.
    if (!d.boss && e.unseen > 0) {
        Vec3 step = toward(world, e, p.pos, dt) - e.pos;
        step.y = 0;
        e.yaw = turnToward(e.yaw, yawOf(step), 5.5f * mul * dt);
        walk(e, normalize(step), d.walk * 1.35f * mul, dt, false);
        return;
    }
    e.yaw = turnToward(e.yaw, wantYaw, (d.boss ? 3.6f : 5.5f) * mul * dt);

    // Scelta pesata dell'attacco fra quelli adatti alla distanza.
    if (e.cooldown <= 0 && off < 55 * DEG) {
        float total = 0;
        auto usable = [&](const Attack& a) { return a.weight > 0 && a.phase <= e.phase && dist >= a.minR && dist <= a.maxR; };
        for (const Attack& a : d.attacks)
            if (usable(a)) total += a.weight;
        if (total > 0) {
            float r = rng.f() * total;
            for (int k = 0; k < (int)d.attacks.size(); k++) {
                if (!usable(d.attacks[k])) continue;
                r -= d.attacks[k].weight;
                if (r <= 0) {
                    startAttack(i, k);
                    return;
                }
            }
        }
    }

    Vec3 dir = normalize(to);
    if (dist > d.keep + 0.3f) {
        walk(e, dir, (dist > 7.0f ? d.run : d.walk * 1.35f) * mul, dt, false);
    } else if (d.keep > 6.0f && dist < d.keep - 3.0f) {
        walk(e, -dir, d.walk * 0.8f, dt, true);
    } else {
        e.strafeTimer -= dt;
        if (e.strafeTimer <= 0) {
            e.strafe = rng.f() < 0.5f ? -1.0f : 1.0f;
            e.strafeTimer = rng.range(1.0f, 2.6f);
        }
        walk(e, yawRight(wantYaw) * e.strafe, d.walk * 0.55f, dt, false);
    }
}
