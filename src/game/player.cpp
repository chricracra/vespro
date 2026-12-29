// Il giocatore: movimento, azioni, buffer degli input, aggancio del bersaglio.
#include "game.h"

int Game::findLockTarget(float side) const {
    const Actor& p = actors[0];
    float ref = camYaw;
    if (side != 0 && lockTarget >= 0) ref = yawOf(actors[lockTarget].pos - p.pos);
    int best = -1;
    float bestScore = 1e9f;
    for (int i = 1; i < (int)actors.size(); i++) {
        const Actor& e = actors[i];
        if (!e.alive() || i == lockTarget) continue;
        if (kindDef(e.kind).boss && activeBoss != e.arena) continue;
        float dist = distXZ(e.pos, p.pos);
        if (dist > 28.0f) continue;
        float ang = wrapAngle(yawOf(e.pos - p.pos) - ref);
        float score;
        if (side != 0) {
            if (ang * side <= 0 || std::fabs(ang) > 1.8f) continue;
            score = std::fabs(ang) * 10.0f + dist * 0.3f;
        } else {
            if (std::fabs(ang) > 1.35f && dist > 5.0f) continue;
            score = dist + std::fabs(ang) * 7.0f;
        }
        if (score < bestScore) {
            bestScore = score;
            best = i;
        }
    }
    return best;
}

void Game::toggleLock() {
    if (lockTarget >= 0) {
        lockTarget = -1;
        return;
    }
    lockTarget = findLockTarget(0);
    lockFlick = 0;
    if (lockTarget < 0) camYaw = actors[0].yaw;   // come nei souls: ricentra la camera
}

void Game::look(float yaw, float pitch) {
    if (mode != M_PLAY || actors.empty() || actors[0].state == ST_DEAD) return;
    if (lockTarget >= 0) {
        // Un colpo di mouse laterale cambia bersaglio.
        lockFlick += yaw;
        if (std::fabs(lockFlick) > 0.22f) {
            float side = lockFlick > 0 ? 1.0f : -1.0f;
            int next = findLockTarget(side);
            if (next >= 0) lockTarget = next;
            lockFlick = -side * 0.25f;
        }
        return;
    }
    camYaw = wrapAngle(camYaw + yaw);
    camPitch = clampf(camPitch + pitch, -0.5f, 1.15f);
}

void Game::updateLockCamera(float dt) {
    lockFlick *= maxf(0.0f, 1.0f - 4.0f * dt);
    if (lockTarget < 0) return;
    const Actor& p = actors[0];
    const Actor& t = actors[lockTarget];
    Vec3 to = t.pos - p.pos;
    float dist = lengthXZ(to);
    if (dist > 0.6f) camYaw = lerpAngle(camYaw, yawOf(to), dampf(8.0f, dt));
    float wantPitch = clampf(std::atan2(p.pos.y + 1.6f - (t.pos.y + t.height() * 0.6f), maxf(dist, 2.0f)) + 0.24f, 0.02f, 0.6f);
    camPitch = lerpf(camPitch, wantPitch, dampf(5.0f, dt));
}

// Inizia un attacco del giocatore, portandosi dietro l'eventuale bonus della schivata perfetta.
void Game::startPlayerAttack(int attack) {
    Actor& p = actors[0];
    startAttack(0, attack);
    attackBoost = boostTime > 0 ? 1.25f : 1.0f;
    boostTime = 0;
    charge = 0;
    chargeArmed = attack == PA_HEAVY;
    sparked = false;
    p.crouching = false;
}

bool Game::runBuffered(const Vec3& dir, float amount) {
    Actor& p = actors[0];
    const KindDef& d = kindDef(K_PLAYER);
    auto spend = [&](float cost) {
        stamina = maxf(0.0f, stamina - cost);
        staminaDelay = 0.75f;
    };

    // Attacchi in salto: leggero a mezz'aria, pesante in picchiata.
    if (p.state == ST_JUMP && (buffered == B_LIGHT || buffered == B_HEAVY)) {
        if (stamina <= 0 || p.t < 0.06f) return false;
        const int attack = buffered == B_HEAVY ? PA_PLUNGE : PA_AIR;
        if (lockTarget >= 0) p.yaw = yawOf(actors[lockTarget].pos - p.pos);
        startPlayerAttack(attack);
        if (attack == PA_PLUNGE) p.vy = minf(p.vy, 1.5f);
        spend(d.attacks[attack].stamina);
        return true;
    }

    bool free = p.state == ST_IDLE;
    bool cancel = false, cancelDodge = false;
    if (p.state == ST_ATTACK) {
        const Attack& k = d.attacks[p.attack];
        float end = k.windup + k.active;
        cancel = p.t >= end + k.recover * 0.3f;
        cancelDodge = p.t >= end + k.recover * 0.05f || p.t < k.windup * 0.3f || charge > 0;
        if (p.air > 0 && (p.attack == PA_AIR || p.attack == PA_PLUNGE)) cancel = cancelDodge = false;
    } else if (p.state == ST_ROLL) {
        cancel = p.t >= p.dur * 0.8f;
    } else if (p.state == ST_BACKSTEP) {
        cancel = p.t >= p.dur * 0.75f;
    } else if (p.state == ST_HEAL || p.state == ST_HURT) {
        cancel = p.t >= p.dur * 0.85f;
    }
    if (!(free || cancel || (buffered == B_DODGE && cancelDodge))) return false;

    switch (buffered) {
    case B_LIGHT:
    case B_HEAVY: {
        if (stamina <= 0) return false;
        // Contrattacco su un nemico con l'equilibrio spezzato, pugnalata su chi dà le spalle.
        int crit = -1, behind = -1;
        float critDist = 1e9f;
        for (int j = 1; j < (int)actors.size(); j++) {
            const Actor& e = actors[j];
            if (!e.alive()) continue;
            float dist = distXZ(e.pos, p.pos);
            const Vec3 to = normalize(Vec3(e.pos.x - p.pos.x, 0, e.pos.z - p.pos.z));
            bool facing = j == lockTarget || dot(to, yawDir(p.yaw)) > 0.3f;
            if (!facing) continue;
            if (e.state == ST_STAGGER) {
                if (dist < kindDef(e.kind).radius + 2.2f && dist < critDist) {
                    crit = j;
                    critDist = dist;
                }
            } else if (buffered == B_LIGHT && !kindDef(e.kind).boss && dist < kindDef(e.kind).radius + 1.5f &&
                       dot(yawDir(e.yaw), -to) < -0.5f) {
                behind = j;
            }
        }
        int attack;
        if (crit >= 0) {
            attack = PA_RIPOSTE;
            riposteTarget = crit;
        } else if (behind >= 0) {
            attack = PA_BACKSTAB;
            riposteTarget = behind;
            Actor& v = actors[behind];   // la vittima resta bloccata mentre viene colpita
            v.state = ST_HURT;
            v.t = 0;
            v.dur = 0.9f;
        } else if (buffered == B_HEAVY) {
            attack = guardWindow > 0 ? PA_GUARD : PA_HEAVY;
        } else if (p.state == ST_ROLL || p.state == ST_BACKSTEP || dodgeWindow > 0) {
            attack = PA_ROLL;
        } else if (p.state == ST_IDLE && sprinting) {
            attack = PA_SPRINT;
        } else {
            attack = PA_LIGHT1;
            if (p.state == ST_ATTACK && d.attacks[p.attack].combo >= 0) attack = d.attacks[p.attack].combo;
        }
        // Direzione del colpo.
        if (riposteTarget >= 0 && (attack == PA_RIPOSTE || attack == PA_BACKSTAB)) p.yaw = yawOf(actors[riposteTarget].pos - p.pos);
        else if (lockTarget >= 0) p.yaw = yawOf(actors[lockTarget].pos - p.pos);
        else if (amount > 0.2f) p.yaw = yawOf(dir);
        startPlayerAttack(attack);
        guardWindow = dodgeWindow = 0;
        spend(d.attacks[attack].stamina);
        return true;
    }
    case B_ART:
        if (fervor < kArtCost) {
            showToast("Serve più Slancio per il Rintocco");
            return true;
        }
        if (stamina <= 0) return false;
        fervor -= kArtCost;
        if (lockTarget >= 0) p.yaw = yawOf(actors[lockTarget].pos - p.pos);
        else if (amount > 0.2f) p.yaw = yawOf(dir);
        startPlayerAttack(PA_ART);
        spend(d.attacks[PA_ART].stamina);
        return true;
    case B_DODGE:
        if (stamina <= 0) return false;
        p.t = 0;
        p.blocking = false;
        p.crouching = false;
        charge = 0;
        dodgeRewarded = false;
        if (amount > 0.2f) {
            p.state = ST_ROLL;
            p.dur = 0.66f;
            p.moveDir = dir;
            p.yaw = yawOf(dir);
            stamina = maxf(0.0f, stamina - 18.0f);
            fxDust(p.pos - dir * 0.2f, 6, 0.3f, 0.30f, {0.58f, 0.50f, 0.39f});
        } else {
            p.state = ST_BACKSTEP;
            p.dur = 0.42f;
            p.moveDir = -yawDir(p.yaw);
            stamina = maxf(0.0f, stamina - 12.0f);
        }
        staminaDelay = 0.7f;
        sound(SFX_ROLL, p.pos, 0.8f);
        return true;
    case B_JUMP:
        if (stamina <= 0) return false;
        p.state = ST_JUMP;
        p.t = 0;
        p.vy = 6.4f;
        p.air += 0.02f;
        p.blocking = false;
        p.crouching = false;
        jumpVel = dir * (amount * 5.2f);
        if (length(moveVel) > length(jumpVel)) jumpVel = moveVel;   // lo slancio della corsa resta
        stamina = maxf(0.0f, stamina - 10.0f);
        staminaDelay = 0.5f;
        sound(SFX_ROLL, p.pos, 0.5f, 1.4f);
        return true;
    case B_HEAL:
        if (flasks <= 0) {
            showToast("Fiale di luce esaurite");
            return true;
        }
        p.state = ST_HEAL;
        p.t = 0;
        p.dur = 1.15f;
        p.fired = false;
        p.blocking = false;
        p.crouching = false;
        return true;
    default:
        return true;
    }
}

void Game::updatePlayer(const GameInput& in, float dt) {
    Actor& p = actors[0];
    p.t += dt;
    parryTime = maxf(0.0f, parryTime - dt);
    guardWindow = maxf(0.0f, guardWindow - dt);
    dodgeWindow = maxf(0.0f, dodgeWindow - dt);
    boostTime = maxf(0.0f, boostTime - dt);
    if (hpGhost > p.hp) hpGhost = maxf(p.hp, hpGhost - p.maxHp * 0.45f * dt);
    else hpGhost = p.hp;
    if (p.state == ST_DEAD) {
        p.speed = 0;
        charge = 0;
        return;
    }

    if (in.lock) toggleLock();
    if (lockTarget >= 0) {
        const Actor& t = actors[lockTarget];
        if (!t.alive()) lockTarget = findLockTarget(0);
        else if (distXZ(t.pos, p.pos) > 34.0f) lockTarget = -1;
    }

    Vec3 mv = yawDir(camYaw) * in.moveY + yawRight(camYaw) * in.moveX;
    float amount = minf(1.0f, lengthXZ(mv));
    Vec3 dir = amount > 0.01f ? normalize(mv) : Vec3();

    // Altezza, rispetto al terreno, dell'appoggio sotto i piedi (massi e tombe basse).
    const float terrain = world.ground(p.pos.x, p.pos.z);
    const float floorH = maxf(0.0f, world.support(p.pos, terrain + p.air) - terrain);

    if (in.crouch && p.state == ST_IDLE) p.crouching = !p.crouching;
    if (buffered != B_NONE) {
        if (runBuffered(dir, amount)) {
            buffered = B_NONE;
            bufferTime = 0;
        } else {
            bufferTime -= dt;
            if (bufferTime <= 0) buffered = B_NONE;
        }
    }
    // La parata perfetta si apre nel momento in cui si alza la guardia.
    if (in.blockPressed && p.state == ST_IDLE) parryTime = 0.2f;
    p.blocking = in.block && p.state == ST_IDLE && stamina > 0;
    float regen = p.blocking ? 14.0f : 42.0f;
    if (p.state != ST_IDLE) {
        sprinting = false;
        p.crouching = false;
        if (p.state != ST_JUMP) moveVel = Vec3();
    }
    if (p.state != ST_ATTACK) charge = 0;

    switch (p.state) {
    case ST_IDLE: {
        if (in.sprint && amount > 0.5f) p.crouching = false;
        bool sprint = in.sprint && amount > 0.5f && stamina > 0 && !p.blocking;
        sprinting = sprint;
        float speed = 0;
        if (amount > 0.08f) {
            speed = p.blocking ? 2.3f : (p.crouching ? 2.4f : (sprint ? 7.6f : (amount < 0.6f ? 2.4f : 5.1f)));
            float want = yawOf(dir);
            if (lockTarget >= 0 && !sprint) want = yawOf(actors[lockTarget].pos - p.pos);
            p.yaw = turnToward(p.yaw, want, 14.0f * dt);
        } else if (lockTarget >= 0) {
            p.yaw = turnToward(p.yaw, yawOf(actors[lockTarget].pos - p.pos), 10.0f * dt);
        }
        // Inerzia: si accelera e si frena in un decimo di secondo o poco più.
        const Vec3 target = dir * speed, change = target - moveVel;
        const float step = (speed > 0 ? 45.0f : 55.0f) * dt, len = length(change);
        moveVel = len <= step ? target : moveVel + change * (step / len);
        float slow = 1.0f;
        const float pace = length(moveVel);
        if (pace > 0.1f) {   // in salita si rallenta, in discesa si prende un po' di velocità
            const Vec3 ahead = p.pos + moveVel * (0.6f / pace);
            const float slope = (world.ground(ahead.x, ahead.z) - terrain) / 0.6f;
            slow = 1.0f - clampf(slope * 0.7f, -0.10f, 0.35f);
        }
        p.pos += moveVel * (slow * dt);
        float forward = dot(dir, yawDir(p.yaw));
        p.speed = lerpf(p.speed, pace * (forward < -0.3f ? -1.0f : 1.0f), dampf(12.0f, dt));
        if (sprint) {
            stamina = maxf(0.0f, stamina - 13.0f * dt);
            staminaDelay = 0.3f;
        }
        break;
    }
    case ST_ATTACK: {
        p.speed = 0;
        const Attack& k = kindDef(K_PLAYER).attacks[p.attack];
        // Colpo caricato: finché si tiene il tasto il fendente resta sospeso a fine preparazione.
        if (p.attack == PA_HEAVY && chargeArmed) {
            const float hold = k.windup * 0.7f;
            if (p.t >= hold) {
                if (in.heavyHeld && charge < 1.0f) {
                    p.t = hold;
                    const bool ready = charge >= kChargeNeeded;
                    charge += dt;
                    if (lockTarget >= 0) p.yaw = turnToward(p.yaw, yawOf(actors[lockTarget].pos - p.pos), k.track * dt);
                    else if (amount > 0.2f) p.yaw = turnToward(p.yaw, yawOf(dir), k.track * dt);
                    if (!ready && charge >= kChargeNeeded) {
                        sound(SFX_CAST, p.pos, 0.7f, 1.7f);
                        burst(p.pos + Vec3(0, 1.4f, 0), {1.0f, 0.75f, 0.3f}, 20, 2.5f, 0.1f, 0.5f, true, -2.0f);
                        fxFlash(p.pos + Vec3(0, 1.5f, 0), {4.0f, 2.7f, 1.0f}, 1.0f, 0.16f, 0.6f);
                        fxRing(p.pos + Vec3(0, 1.1f, 0), {2.8f, 2.0f, 0.6f}, 1.7f, 0.28f, 0.5f);
                    }
                    break;
                }
                chargeArmed = false;
                if (charge >= kChargeNeeded) {
                    const Attack& big = kindDef(K_PLAYER).attacks[PA_CHARGED];
                    p.attack = PA_CHARGED;
                    p.dur = big.windup + big.active + big.recover;
                    stamina = maxf(0.0f, stamina - big.stamina);
                    staminaDelay = 0.75f;
                }
                charge = 0;
            }
        }
        // Attacco iniziato in aria: si continua a cadere e il colpo aspetta l'atterraggio.
        if ((p.attack == PA_AIR || p.attack == PA_PLUNGE) && p.air > floorH) {
            const bool dive = p.attack == PA_PLUNGE;
            p.pos += jumpVel * (dive ? dt * 0.5f : dt);
            // Con il bersaglio agganciato il colpo lo segue fino a terra.
            if (lockTarget >= 0) p.yaw = turnToward(p.yaw, yawOf(actors[lockTarget].pos - p.pos), 7.0f * dt);
            p.vy -= (dive ? 40.0f : 18.0f) * dt;
            p.air += p.vy * dt;
            p.t = minf(p.t, k.windup + k.active * 0.5f);
            if (p.air <= floorH && p.vy < 0) {
                p.air = floorH;
                sound(SFX_STEP, p.pos, 1.0f, 0.7f);
                if (dive) plunge();
                p.t = maxf(p.t, k.windup + k.active * (dive ? 0.9f : 0.5f));
            }
        }
        updateAttack(0, dt);
        break;
    }
    case ST_ROLL: {
        float u = p.t / p.dur;
        float v = u < 0.75f ? 8.8f * (1.0f - u * 0.35f) : 3.0f;
        p.pos += p.moveDir * (v * dt);
        breakProps(p.pos, p.pos, 0.5f);   // rotolando si sfondano barili e giare
        if (p.t >= p.dur) {
            p.state = ST_IDLE;
            p.t = 0;
            dodgeWindow = 0.22f;
            moveVel = p.moveDir * 3.0f;
        }
        break;
    }
    case ST_BACKSTEP: {
        float u = saturate(p.t / p.dur);
        p.pos += p.moveDir * (6.5f * (1.0f - u) * dt);
        if (p.t >= p.dur) {
            p.state = ST_IDLE;
            p.t = 0;
            dodgeWindow = 0.22f;
        }
        break;
    }
    case ST_JUMP:
        jumpVel = lerp3(jumpVel, dir * (amount * 5.2f), dampf(1.8f, dt));
        p.pos += jumpVel * dt;
        if (amount > 0.2f) p.yaw = turnToward(p.yaw, yawOf(dir), 5.0f * dt);
        p.vy -= 18.0f * dt;
        p.air += p.vy * dt;
        if (p.air <= floorH && p.vy < 0) {
            p.air = floorH;
            p.state = ST_IDLE;
            p.t = 0;
            moveVel = jumpVel * 0.6f;
            sound(SFX_STEP, p.pos, 1.0f, 0.8f);
        }
        break;
    case ST_HEAL:
        if (amount > 0.08f) {
            p.pos += dir * (1.5f * dt);
            p.yaw = turnToward(p.yaw, yawOf(dir), 6.0f * dt);
        }
        p.speed = amount * 1.5f;
        if (!p.fired && p.t >= 0.55f) {
            p.fired = true;
            flasks--;
            p.hp = minf(p.maxHp, p.hp + p.maxHp * 0.45f);
            sound(SFX_HEAL, p.pos, 1.0f);
            burst(p.pos + Vec3(0, 1.0f, 0), {0.45f, 1.0f, 0.65f}, 30, 2.0f, 0.12f, 0.9f, true, -3.0f);
            fxRing(p.pos + Vec3(0, 1.0f, 0), {1.4f, 4.2f, 2.4f}, 2.2f, 0.45f, 0.5f);
        }
        if (p.t >= p.dur) { p.state = ST_IDLE; p.t = 0; }
        break;
    case ST_HURT:
    case ST_STAGGER:
        p.speed = 0;
        if (p.t >= p.dur) { p.state = ST_IDLE; p.t = 0; }
        break;
    default:
        p.speed = 0;
        break;
    }

    // Appoggio: si cade dai bordi e si resta sopra gli ostacoli bassi.
    const bool flying = p.state == ST_JUMP || (p.state == ST_ATTACK && (p.attack == PA_AIR || p.attack == PA_PLUNGE) && p.air > floorH);
    if (!flying) {
        if (p.air > floorH + 0.02f) {
            p.vy = minf(p.vy, 0.0f) - 18.0f * dt;
            p.air = maxf(floorH, p.air + p.vy * dt);
        } else {
            p.air = floorH;
            p.vy = 0;
        }
    }

    // Passi.
    float sp = std::fabs(p.speed);
    if (p.state == ST_IDLE && sp > 0.4f) {
        float before = p.walkPhase;
        p.walkPhase += p.speed * dt * TAU / (1.4f + 0.3f * sp);
        if ((int)std::floor(before / PI) != (int)std::floor(p.walkPhase / PI))
            sound(SFX_STEP, p.pos, (0.25f + sp * 0.045f) * (p.crouching ? 0.35f : 1.0f));
    }

    if (staminaDelay > 0) staminaDelay -= dt;
    else stamina = minf(maxStamina, stamina + regen * dt);
}

// Schianto: colpisce tutto ciò che sta attorno al punto di atterraggio.
void Game::plunge() {
    const Vec3 at = actors[0].pos;
    const Attack& k = kindDef(K_PLAYER).attacks[PA_PLUNGE];
    const float power = k.damage * damageScale() * attackBoost;
    for (int j = 1; j < (int)actors.size(); j++) {
        const Actor& e = actors[j];
        if (!e.alive() || (e.arena >= 0 && e.arena != activeBoss)) continue;
        if (distXZ(e.pos, at) > k.radius + kindDef(e.kind).radius) continue;
        damage(j, power, k.poise, at, DF_MELEE | DF_HEAVY, 0);
        fervor = minf(100.0f, fervor + 8.0f);
    }
    breakProps(at, at, k.radius);
    const Vec3 floor(at.x, world.ground(at.x, at.z) + actors[0].air + 0.1f, at.z);
    hazards.push_back({floor, k.radius, 0.0f, 0, 0, true, {0.75f, 0.6f, 0.35f}, 0});   // solo effetto visivo
    fxDust(floor, 22, k.radius * 0.55f, 0.6f, {0.55f, 0.47f, 0.36f});
    fxChips(floor, {0, 1, 0}, 16, {0.30f, 0.25f, 0.20f});
    fxFlash(floor + Vec3(0, 0.35f, 0), {4.6f, 3.4f, 1.5f}, 2.0f, 0.17f, 0.4f);
    sound(SFX_BOOM, floor, 0.9f, 1.2f);
    shake = maxf(shake, 0.5f);
    hitstop = maxf(hitstop, 0.07f);
}
