// I ricordi del 2019, giocabili: Elia a quindici anni, Nina accanto e un tasto per darle la mano.
// Non si combatte: si cammina insieme, si parla e, alla fine, la mano scivola.
#include "game.h"

namespace {

enum BeatKind { B_GO, B_HOLDING, B_ACT, B_FALL };
struct Beat {
    P2 spot;
    int kind;             // B_*: arrivarci, arrivarci tenendola per mano, premere E, la caduta
    int dialog;           // si apre quando la tappa e compiuta
    const char* goal;
    const char* who;      // battuta detta per strada
    const char* line;
};
struct Folk {
    P2 pos;
    float yaw;
    Kind kind;
};
struct MemoryDef {
    const char* title;
    P2 start;
    float yaw;
    int opening;
    std::vector<Beat> beats;
    std::vector<Folk> folk;   // la gente di quella sera
    std::vector<P2> stalls;    // banchetti
};

const MemoryDef& memoryDef(int id) {
    static const MemoryDef defs[MEM_COUNT] = {
        {},
        // Il lungarno e in diagonale: la spalletta passa per (-57,-19) e scende di un metro ogni tre verso levante.
        {"16 giugno 2019 — Lungarno Gambacorti", {-116, -20}, PI * 0.5f, DLG_P_START,
         {{{-83, -19.6f}, B_GO, DLG_P_ROSA, "Accompagna Nina al banco dei lumini", "Nina", "«Quello è il palazzo blu. Stasera però è giallo.»"},
          {{-62, -21}, B_HOLDING, 0, "Dalle la mano e attraversate la folla", "Nina", "«Se mi lasci mi perdo, e mi adotta una famiglia di turisti.»"},
          {{-47, -23.2f}, B_ACT, DLG_P_PROMISE, "Posate i lumini sulla spalletta  (E)", "Nina", "«Duecentonovantuno. Duecentonovantadue...»"},
          {{-32, -30}, B_HOLDING, DLG_P_FIREWORKS, "Andate verso il Ponte di Mezzo, per mano", "Nina", "«Sbrigati, Eli! Cominciano!»"}},
         {{{-82.5f, -16.6f}, PI, K_ROSA}, {{-85.5f, -16.9f}, PI, K_BRUNO}, {{-72, -16.3f}, 0.32f, K_CITIZEN}, {{-68, -17.1f}, 0.45f, K_CITIZEN},
          {{-56, -20.1f}, 0.32f, K_CITIZEN}, {{-53, -21.1f}, 0.2f, K_CITIZEN}, {{-38, -26.1f}, 0.4f, K_CITIZEN}, {{-25.5f, -31}, 0.32f, K_GHELARDI},
          {{-63, -28}, PI * 0.5f, K_CITIZEN}, {{-20, -33}, 0.3f, K_CITIZEN}, {{-98, -20}, 0.3f, K_CITIZEN}, {{-104, -21}, -0.5f, K_ADA}},
         {{-82.5f, -17.7f}}},
        {"Un pomeriggio di maggio — Santa Maria della Spina", {-425, -87}, PI * 0.25f, DLG_M_SPIRES,
         {{{-407, -77}, B_HOLDING, 0, "Girate intorno alla Spina, per mano", "Nina", "«Una, due, tre... quattro. Tieni il conto!»"},
          {{-386, -82}, B_HOLDING, DLG_M_SPIRES_NAME, "Cercate la statua senza nome", "Nina", "«Sedici, diciassette. Quella storta vale mezza.»"},
          {{-392, -94}, B_HOLDING, DLG_M_SPIRES_END, "Finite il giro", "Nina", "«Ventisette. Ventotto...»"}},
         {{{-415, -80}, PI * 0.8f, K_CITIZEN}, {{-390, -77}, PI * 1.2f, K_CITIZEN}, {{-420, -90}, PI * 0.5f, K_CITIZEN}},
         {}},
        {"Un sabato mattina — Piazza delle Vettovaglie", {-1, 99}, PI * 0.5f, DLG_M_MARKET,
         {{{10, 100}, B_GO, 0, "Attraversate il mercato", "Nina", "«Il signore delle olive mi regala sempre la più grossa.»"},
          {{4, 104.1f}, B_ACT, DLG_M_MARKET_BREAD, "Chiedete il pane a forma di Torre  (E)", "Nina", "«Senti che profumo!»"},
          {{2, 112}, B_HOLDING, DLG_M_MARKET_END, "Tornate a casa, per mano", "Nina", "«Non mangiarlo adesso! Prima si porta a casa.»"}},
         {{{4, 106.4f}, PI, K_ADA}, {{9, 103.6f}, PI, K_CITIZEN}, {{-2, 109.6f}, PI, K_BRUNO}, {{-3, 100}, 0.5f, K_CITIZEN},
          {{12, 99}, -PI * 0.6f, K_CITIZEN}, {{3, 116}, PI, K_CITIZEN}},
         {{4, 105.4f}, {9, 102.5f}, {-2, 108.5f}}},
        {"16 giugno 2019, 21:17", {-68, -19.5f}, PI * 0.5f, DLG_M_FALL,
         {{{-50, -23.5f}, B_HOLDING, 0, "Tienile la mano. Non lasciarla.", "Nina", "«Eli, sono tutti alti...»"},
          {{-41, -26.5f}, B_FALL, 0, "Guardate i fuochi. Non lasciarla.", "Nina", "«Quello viola! Guarda quello viola!»"}},
         {{{-60, -19.6f}, 0.3f, K_CITIZEN}, {{-53, -21.0f}, 0.2f, K_CITIZEN}, {{-35, -27.2f}, 0.32f, K_CITIZEN}, {{-31, -28.6f}, 0.4f, K_CITIZEN},
          {{-46, -28}, 0.1f, K_CITIZEN}, {{-40, -30.5f}, -0.1f, K_CITIZEN}, {{-55, -26}, 0, K_CITIZEN}, {{-27, -30.8f}, 0.32f, K_GHELARDI}},
         {}},
    };
    return defs[id >= 0 && id < MEM_COUNT ? id : 0];
}

}  // namespace

// ---------------------------------------------------------------- Inizio e fine

const char* Game::memoryTitle() const { return memory ? memoryDef(memory).title : ""; }

const char* Game::memoryGoal() const {
    if (!memory || memoryBeat >= (int)memoryDef(memory).beats.size() || fallTime >= 0) return "";
    return memoryDef(memory).beats[memoryBeat].goal;
}

bool Game::memorySpot(Vec3& out, bool& needsHand, bool& needsPress) const {
    if (!memory || memoryBeat >= (int)memoryDef(memory).beats.size() || fallTime >= 0) return false;
    const Beat& b = memoryDef(memory).beats[memoryBeat];
    out = b.spot.at(world.ground(b.spot.x, b.spot.z));
    needsHand = b.kind == B_HOLDING || b.kind == B_FALL;
    needsPress = b.kind == B_ACT;
    return true;
}

void Game::startMemory(int id) {
    const MemoryDef& d = memoryDef(id);
    Actor& p = actors[0];
    memoryReturn = {p.pos, p.yaw, camYaw, camPitch, p.hp, stamina, flasks};
    memory = id;
    memoryBeat = 0;
    memoryTime = 0;
    fallTime = -1;
    holding = false;
    memoryBarked = false;
    lockTarget = -1;
    buffered = B_NONE;
    moveVel = Vec3();
    projectiles.clear();
    hazards.clear();
    rings.clear();
    particles.clear();

    const Vec3 at = world.openSpot(d.start, 0.5f, 12.0f);
    // Da che parte sta il fiume.
    memoryRiver = {0, 0, 1};
    for (float reach = 1.0f; reach < 60.0f; reach += 0.5f) {
        bool found = false;
        for (int k = 0; k < 24 && !found; k++) {
            const Vec3 dir = yawDir(k * TAU / 24);
            if (world.map.inWater(P2(at + dir * reach))) memoryRiver = dir, found = true;
        }
        if (found) break;
    }
    fireworkTimer = 0;
    memoryLumini = id == MEM_FALL ? ledgeToward({-47.0f, 0, -23.2f}) : Vec3(0, -100, 0);
    memoryEvening = id == MEM_FALL ? 1.0f : 0.0f;
    flashTime = 0;
    splashTime = 0;
    purpleSky = false;
    toastTime = 0;
    p.pos = p.prevPos = {at.x, world.ground(at.x, at.z), at.z};
    p.yaw = p.prevYaw = d.yaw;
    p.state = ST_IDLE;
    p.t = 0;
    p.air = p.vy = 0;
    p.speed = 0;
    p.hp = p.maxHp;
    stamina = maxStamina;
    camYaw = d.yaw;
    camPitch = 0.2f;
    camPivot = p.pos + Vec3(0, 1.5f, 0);

    const Vec3 side = world.openSpot(P2(p.pos - yawRight(d.yaw) * 0.82f), 0.25f, 4.0f);
    nina = makeActor(K_NINA, {side.x, world.ground(side.x, side.z), side.z}, d.yaw);
    memoryFolk.clear();
    for (const Folk& f : d.folk) {
        const Vec3 q = world.openSpot(f.pos, 0.3f, 6.0f);
        Actor a = makeActor(f.kind, {q.x, world.ground(q.x, q.z), q.z}, f.yaw);
        a.home = a.pos + Vec3(memoryFolk.size() * 0.37f, 0, 0);   // sceglie la variante
        memoryFolk.push_back(a);
    }
    memoryStalls.clear();
    for (const P2& s : d.stalls) memoryStalls.push_back(s.at(world.ground(s.x, s.z)));
    // Nel 2019 non ci sono i barili che il presente ha rovesciato per strada.
    for (const Prop& prop : world.props) world.colliders[prop.collider].enabled = false;

    mode = M_PLAY;
    fade = 1;
    banner = d.title;
    bannerTime = 5.0f;
    barkTime = 0;
    const Vec3 focus = nina.pos;
    openDialog(d.opening, &focus);
}

void Game::endMemory() {
    const int done = memory;
    memory = 0;
    fallTime = -1;
    holding = false;
    memoryFolk.clear();
    memoryStalls.clear();
    particles.clear();
    barkTime = 0;
    for (size_t i = 0; i < world.props.size() && i < broken.size(); i++) world.colliders[world.props[i].collider].enabled = !broken[i];

    Actor& p = actors[0];
    p.pos = p.prevPos = memoryReturn.pos;
    p.yaw = p.prevYaw = memoryReturn.yaw;
    p.state = ST_IDLE;
    p.t = 0;
    p.speed = 0;
    p.hp = memoryReturn.hp;
    hpGhost = p.hp;
    stamina = memoryReturn.stamina;
    flasks = memoryReturn.flasks;
    camYaw = memoryReturn.camYaw;
    camPitch = memoryReturn.camPitch;
    camPivot = p.pos + Vec3(0, 1.6f, 0);
    moveVel = Vec3();
    mode = M_PLAY;
    fade = 1;
    captureRequested = true;
    pendingTimer = 0;

    switch (done) {
    case MEM_PROLOGUE:
        story.markSeen(SEEN_PROLOGUE);
        saveGame();
        startIntro();
        return;
    case MEM_SPIRES:
        story.markSeen(SEEN_MEM_SPIRES);
        showToast("Hai il Peso della Promessa");
        break;
    case MEM_MARKET:
        story.markSeen(SEEN_MEM_MARKET);
        showToast("Hai il Peso delle Voci");
        break;
    case MEM_FALL: story.markSeen(SEEN_MEM_FALL); break;
    default: break;
    }
    saveGame();
}

// Per le prove: nessun punto dei ricordi deve cadere in acqua o dentro un muro.
std::vector<std::string> Game::memoryMisplaced() const {
    std::vector<std::string> wrong;
    auto test = [&](int id, const char* what, const P2& p, float r) {
        if (!world.map.inWater(p) && world.freeAt(p, r)) return;
        char line[128];
        snprintf(line, sizeof(line), "ricordo %d, %s in (%.1f, %.1f)", id, what, p.x, p.z);
        wrong.push_back(line);
    };
    for (int id = MEM_PROLOGUE; id < MEM_COUNT; id++) {
        const MemoryDef& d = memoryDef(id);
        test(id, "partenza", d.start, 0.45f);
        for (const Beat& b : d.beats) test(id, "tappa", b.spot, 0.45f);
        for (const Folk& f : d.folk) test(id, "persona", f.pos, 0.3f);
        for (const P2& s : d.stalls) test(id, "banco", s, 0.3f);
    }
    return wrong;
}

// ---------------------------------------------------------------- Scelte fatte nei ricordi

void Game::memoryChoice(int dialogId, int result) {
    if (dialogId == DLG_M_SPIRES_NAME)
        bark("Nina", result == 1 ? "«Troppo serio. Va bene: Ranieri Naso.»" : "«SÌ. Signor Naso, re delle guglie.»", 4.0f);
    if (dialogId == DLG_M_MARKET_BREAD)
        bark("Nina", result == 1 ? "«L'abbraccio lo pago io, che sono più brava.»" : "«Allora il resto glielo conto in lumini.»", 4.0f);
}

// I fuochi sull'Arno, quando il ricordo ci arriva.
void Game::memoryFireworks(float dt) {
    const bool sky = (memory == MEM_PROLOGUE && memoryBeat >= 3) || memory == MEM_FALL;
    memoryEvening = saturate(memoryEvening + (sky ? dt / 4.0f : 0.0f));
    flashTime = maxf(0.0f, flashTime - dt * 1.6f);
    if (!sky) return;
    // Quando lei dice "quello viola", in cielo c'e quello viola.
    const bool purple = (barkTime > 0 && barkText.find("viola") != std::string::npos) ||
                        (mode == M_DIALOG && dialogLine < (int)dialog.lines.size() && std::string(dialog.lines[dialogLine].text).find("viola") != std::string::npos);
    if (purple && !purpleSky) fireworkTimer = 0;
    purpleSky = purple;
    fireworkTimer -= dt;
    if (fireworkTimer > 0) return;
    fireworkTimer = fxRng.range(0.45f, 1.0f) * (fallTime >= 0 ? 0.55f : 1.0f);
    static const Vec3 colours[5] = {{1.0f, 0.55f, 0.2f}, {0.45f, 0.7f, 1.0f}, {1.0f, 0.35f, 0.45f}, {0.75f, 0.45f, 1.0f}, {0.5f, 1.0f, 0.55f}};
    const Vec3 at = actors[0].pos + memoryRiver * fxRng.range(26.0f, 55.0f) + Vec3(fxRng.range(-30.0f, 30.0f), fxRng.range(20.0f, 38.0f), 0);
    const Vec3 colour = colours[purple ? 3 : fxRng.irange(0, 4)];
    burst(at, colour * 2.6f, 80, 9.0f, 0.85f, 2.0f, true, 2.2f);
    fxFlash(at, colour * 5.0f, 9.0f, 0.22f, 0);
    for (int n = 0; n < 190 && particles.size() < 3400; n++) {   // i fili di luce che ricadono
        fxSparks(at, {0, 1, 0}, 2.6f, 1, 17.0f, colour * 4.0f, 0.42f);
        Particle& q = particles.back();
        q.life = q.maxLife = fxRng.range(1.2f, 2.4f);
        q.gravity = 3.4f;
        q.drag = 1.3f;
        q.stretch = 0.20f;
        q.bounce = false;
        q.pull = 0;
    }
    flashTime = 1.0f;
    flashColour = colour;
    sound(SFX_BOOM, actors[0].pos, 0.22f, fxRng.range(1.1f, 1.6f));
}

// ---------------------------------------------------------------- Ciclo

void Game::updateMemory(const GameInput& in, float dt) {
    Actor& p = actors[0];
    const MemoryDef& d = memoryDef(memory);
    memoryTime += dt;
    barkTime = maxf(0.0f, barkTime - dt);
    stamina = maxStamina;

    // Si cammina, si corre, si guarda: niente lame.
    GameInput walk = in;
    walk.block = walk.blockPressed = walk.heavyHeld = walk.light = walk.heavy = walk.dodge = walk.jump = false;
    walk.heal = walk.interact = walk.lock = walk.art = walk.crouch = false;
    buffered = B_NONE;
    holding = in.block || in.heavyHeld;
    if (fallTime >= 0) walk.moveX = walk.moveY = 0, walk.sprint = false;
    // Tenendola per mano non si scappa di corsa: va al suo passo.
    if (holding && distXZ(p.pos, nina.pos) < 1.6f) {
        walk.sprint = false;
        walk.moveX *= 0.55f;
        walk.moveY *= 0.55f;
    }
    updatePlayer(walk, dt);
    memoryFireworks(dt);
    world.collide(p.pos, kindDef(K_PLAYER).radius, world.ground(p.pos.x, p.pos.z));
    for (const Actor& a : memoryFolk) {   // la gente non si attraversa
        const Vec3 away(p.pos.x - a.pos.x, 0, p.pos.z - a.pos.z);
        const float l = lengthXZ(away);
        if (l > 1e-3f && l < 0.6f) p.pos += away * ((0.6f - l) / l);
    }
    p.pos.y = world.ground(p.pos.x, p.pos.z);
    updateParticles(dt);

    nina.prevPos = nina.pos;
    nina.prevYaw = nina.yaw;

    const Beat& b = d.beats[std::min(memoryBeat, (int)d.beats.size() - 1)];
    const Vec3 spot = b.spot.at(world.ground(b.spot.x, b.spot.z));
    // I due lumini posati sul marmo.
    if (memory == MEM_PROLOGUE && memoryBeat == 2) memoryLumini = ledgeToward(spot);

    if (fallTime >= 0) {
        updateFall(dt);
        return;
    }
    if (memoryBeat >= (int)d.beats.size()) {
        endMemory();
        return;
    }
    // ---- Nina: per mano cammina al fianco; altrimenti va avanti e aspetta.
    const float apart = distXZ(p.pos, nina.pos);
    const bool linked = holding && apart < 2.4f;
    Vec3 goal = nina.pos;
    float speed = 0;
    if (linked) {
        goal = p.pos - yawRight(p.yaw) * 0.82f;
        if (!world.freeAt(P2(goal), 0.22f)) goal = p.pos - yawDir(p.yaw) * 0.6f;
        speed = minf(6.0f, distXZ(goal, nina.pos) * 8.0f);
        nina.yaw = turnToward(nina.yaw, p.yaw, 10.0f * dt);
    } else if (b.kind != B_HOLDING && b.kind != B_FALL && apart < 8.0f && distXZ(nina.pos, spot) > 1.3f) {   // dove serve la mano, aspetta
        goal = toward(world, nina, spot, dt);
        speed = apart < 3.0f ? 3.2f : 2.4f;
    } else {
        nina.yaw = turnToward(nina.yaw, yawOf({p.pos.x - nina.pos.x, 0, p.pos.z - nina.pos.z}), 6.0f * dt);
    }
    const Vec3 to(goal.x - nina.pos.x, 0, goal.z - nina.pos.z);
    const float left = lengthXZ(to);
    float moved = 0;
    if (speed > 0 && left > 0.03f) {
        moved = minf(left, speed * dt);
        nina.pos += to * (moved / left);
        if (!linked) nina.yaw = turnToward(nina.yaw, yawOf(to), 9.0f * dt);
    }
    world.collide(nina.pos, 0.22f, world.ground(nina.pos.x, nina.pos.z));
    nina.pos.y = world.ground(nina.pos.x, nina.pos.z);
    const float pace = moved / maxf(dt, 1e-4f);
    nina.speed = lerpf(nina.speed, pace, dampf(10.0f, dt));
    if (nina.speed < 0.05f) nina.speed = 0;
    nina.walkPhase += nina.speed * dt * TAU / ((1.3f + 0.3f * nina.speed) * kindDef(K_NINA).scale);
    nina.t += dt;

    // La battuta per strada, a meta del cammino.
    if (!memoryBarked && *b.line && memoryTime > 2.0f && distXZ(p.pos, spot) < 16.0f && barkTime <= 0) {
        memoryBarked = true;
        bark(b.who, b.line, 4.0f);
    }

    // ---- La tappa.
    const bool there = distXZ(p.pos, spot) < 2.8f && distXZ(nina.pos, spot) < 4.0f;
    bool done = false;
    if (b.kind == B_GO) done = there;
    else if (b.kind == B_HOLDING) done = there && linked;
    else if (b.kind == B_ACT) done = in.interact && distXZ(p.pos, spot) < 2.8f && distXZ(nina.pos, spot) < 5.0f;
    else if (b.kind == B_FALL && there && linked) {
        fallTime = 0;
        memoryBarked = false;
        fallFrom = nina.pos;
        fallLedge = ledgeToward(nina.pos);
        bark("Nina", "«Quello viola! Eli, quello viola!»", 2.2f);
        return;
    }
    if (!done) return;
    sound(SFX_ECHO, p.pos, 0.5f, 1.6f);
    memoryBeat++;
    memoryBarked = false;
    nina.speed = 0;
    if (b.dialog) {
        const Vec3 focus = nina.pos;
        openDialog(b.dialog, &focus);
    } else if (memoryBeat >= (int)d.beats.size()) {
        endMemory();
    }
}

// Dove finisce la strada: il filo di marmo della spalletta, andando da 'from' verso il fiume.
Vec3 Game::ledgeToward(const Vec3& from) const {
    Vec3 at = from;
    for (float d = 0.1f; d < 12.0f; d += 0.05f) {
        const Vec3 q = from + memoryRiver * d;
        if (!world.clearLine(P2(from), P2(q))) break;
        at = q;
    }
    at = at + memoryRiver * 0.05f;
    at.y = world.ground(from.x, from.z) + 1.07f;
    return at;
}

// La caduta: lui guarda i fuochi, lei sale sul marmo per vederli meglio, si volta a cercarlo, e non c'e piu.
void Game::updateFall(float dt) {
    Actor& p = actors[0];
    const float before = fallTime;
    fallTime += dt;
    const Vec3 river = memoryRiver;
    p.yaw = turnToward(p.yaw, yawOf(river), 2.5f * dt);
    if (fallTime < kFallCut) {   // gli occhi salgono
        camPitch = lerpf(camPitch, -0.55f, dampf(1.6f, dt));
        camYaw = lerpAngle(camYaw, yawOf(river), dampf(1.6f, dt));
        if (fallTime > 0.9f) {   // intanto lei si arrampica
            const float u = saturate((fallTime - 0.9f) / 1.3f);
            Vec3 at = lerp3(fallFrom, fallLedge, smooth01(u));
            at.y = lerpf(fallFrom.y, fallLedge.y, smooth01((u - 0.55f) / 0.45f)) + std::sin(u * PI) * 0.12f;
            nina.pos = at;
            nina.yaw = yawOf(river);
            nina.speed = u < 0.55f ? 1.3f : 0.0f;
            nina.walkPhase += nina.speed * dt * TAU / 1.1f;
        }
    } else if (fallTime < kFallSlip) {
        nina.pos = fallLedge;
        nina.yaw = yawOf(river);
        nina.speed = 0;
    } else {   // scivola
        const float u = fallTime - kFallSlip;
        const float wasY = nina.pos.y;
        nina.pos = fallLedge + river * (1.3f * u);
        nina.pos.y = maxf(-4.2f, fallLedge.y + 0.6f * u - 4.9f * u * u);
        if (wasY > -3.1f && nina.pos.y <= -3.1f) {
            const Vec3 splash(nina.pos.x, -3.1f, nina.pos.z);
            burst(splash, {0.55f, 0.75f, 1.0f}, 90, 6.5f, 0.24f, 1.7f, true, 8.0f);
            fxDrops(splash, {0, 1, 0}, 0.55f, 130, 8.0f, {0.75f, 0.95f, 1.25f}, 0.13f);
            fxDrops(splash, {0, 1, 0}, 0.2f, 70, 11.0f, {1.3f, 1.6f, 1.9f}, 0.20f);   // la colonna d'acqua
            fxSparks(splash + Vec3(0, 0.1f, 0), {0, 0.35f, 0}, 2.2f, 46, 7.0f, {1.5f, 1.9f, 2.4f}, 0.09f);
            fxRing(splash + Vec3(0, 0.5f, 0), {1.8f, 2.3f, 2.9f}, 3.6f, 0.55f, 0.3f);
            splashAt = {splash.x, -3.16f, splash.z};
            splashTime = time;
            sound(SFX_BOOM, splash, 0.5f, 2.0f);
        }
        if (nina.pos.y < -2.5f) nina.active = false;
    }
    if (before < kFallCut && fallTime >= kFallCut) {
        heldAtFall = holding;
        holding = false;
        sound(SFX_HURT, nina.pos, 0.8f, 1.8f);
        // La camera passa sul fiume, dal lato dove non c'e Elia a coprirla.
        const Vec3 side = yawRight(yawOf(river));
        fallSide = dot(p.pos - fallLedge, side) > 0 ? -1.0f : 1.0f;
    }
    if (before < 2.9f && fallTime >= 2.9f) bark("Nina", "«Eli? Eli, guarda!»", 2.2f);
    if (fallTime >= kFallCut) holding = false;
    if (fallTime >= 7.2f && memoryBeat < (int)memoryDef(memory).beats.size()) {
        memoryBeat = (int)memoryDef(memory).beats.size();
        openDialog(heldAtFall ? DLG_M_FALL_HELD : DLG_M_FALL_LOOKED);
    }
}
// Le mani si vedono strette solo quando lei e al suo posto, girata come lui.
bool Game::handsJoined() const {
    if (!memory || !holding || fallTime >= kFallCut) return false;
    const Actor& p = actors[0];
    const Vec3 place = p.pos - yawRight(p.yaw) * 0.82f;
    return distXZ(place, nina.pos) < 0.28f && std::fabs(wrapAngle(nina.yaw - p.yaw)) < 0.45f;
}
