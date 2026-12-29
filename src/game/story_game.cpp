// La storia dentro il gioco: personaggi, dialoghi, scelte e le loro conseguenze, introduzione e finali.
#include <algorithm>
#include <cstring>
#include "game.h"

// ---------------------------------------------------------------- Personaggi e interazioni

std::vector<Npc> Game::npcs() const {
    std::vector<Npc> v;
    const Vec3 me = actors[0].pos;
    auto add = [&](int type, const Vec3& pos, float yaw) {
        Vec3 to = me - pos;
        // Chi ti ha vicino si volta a guardarti.
        v.push_back({type, pos, distXZ(me, pos) < 6.0f ? yawOf(to) : yaw});
    };
    if (story.galileo != GL_SNUFF)
        for (int i = 0; i < 3; i++) add(NPC_GALILEO, world.galileoSpot[i], PI * 0.8f);
    if (story.kinzica == KZ_NONE && !bossDead[0]) add(NPC_KINZICA, world.kinzicaSpot, -PI * 0.5f);
    if (bossDead[3] && story.count == CT_NONE) {
        const Arena& a = world.arenas[3];
        add(NPC_COUNT, {a.x, world.ground(a.x, a.z + 4), a.z + 4}, PI);
    }
    // Saputa la verita, Ada va dal suo bambino.
    add(NPC_ADA, story.ada == AD_TRUTH ? world.tommasoSpot + Vec3(1.1f, 0, 0.3f) : world.adaSpot, -PI * 0.5f);
    if (story.ada != AD_NONE) add(NPC_TOMMASO, world.tommasoSpot, PI * 0.5f);
    add(NPC_BRUNO, world.brunoSpot, 0);
    return v;
}

void Game::talkTo(const Npc& n) {
    const Vec3 focus = n.pos;
    if (n.type == NPC_KINZICA) {
        if (!defending) openDialog(DLG_KINZICA, &focus);
    } else if (n.type == NPC_COUNT) {
        openDialog(DLG_COUNT, &focus);
    } else if (n.type == NPC_ADA) {
        const int id = story.ada == AD_NONE ? DLG_ADA : story.ada == AD_ASKED ? DLG_ADA_WAIT : story.ada == AD_FOUND ? DLG_ADA_CHOICE : DLG_ADA_AFTER;
        if (story.ada == AD_NONE) story.ada = AD_ASKED;
        openDialog(id, &focus);
    } else if (n.type == NPC_TOMMASO) {
        if (story.ada == AD_ASKED) {
            story.ada = AD_FOUND;
            openDialog(DLG_TOMMASO, &focus);
            saveGame();
        } else {
            bark("Tommaso", "«Sto aspettando i fuochi.»", 3.0f);
        }
    } else if (n.type == NPC_BRUNO) {
        int id = DLG_BRUNO_AFTER;
        if (story.bruno == BR_NONE) {
            id = DLG_BRUNO;
            story.bruno = BR_ASKED;
        } else if (story.bruno == BR_ASKED) {
            id = story.litCount() >= 4 ? DLG_BRUNO_DONE : DLG_BRUNO_WAIT;
            if (story.litCount() >= 4) {
                story.bruno = BR_DONE;
                endurance += 2;
                refreshStats(false);
            }
        }
        openDialog(id, &focus);
        saveGame();
    } else {
        const bool confession = story.galileo == GL_NONE && story.count != CT_NONE && regionAt(n.pos) == 2;
        openDialog(confession ? DLG_CONFESS : DLG_GALILEO, &focus);
    }
}

void Game::readNote(int index) {
    openNote = world.notes[index].id;
    story.notes |= 1u << openNote;
    noteReturn = M_PLAY;
    openMode(M_NOTE);
    sound(SFX_ECHO, actors[0].pos, 0.6f, 1.4f);
    saveGame();
}

void Game::bark(const char* who, const char* text, float seconds) {
    barkWho = who;
    barkText = text;
    barkTime = seconds;
}

// ---------------------------------------------------------------- Dialoghi

// La camera di un dialogo: di tre quarti da dietro le spalle del giocatore, cosi chi parla si vede in faccia.
// Si guarda un poco in basso, perche i due stiano sopra il riquadro delle battute.
static void frameTalk(const World& world, const Vec3& me, const Vec3& other, float otherHeight, float dist, const std::vector<Actor>* crowd,
                      Vec3& eye, Vec3& target) {
    const Vec3 mid = (me + other) * 0.5f;
    Vec3 line(other.x - me.x, 0, other.z - me.z);
    line = length(line) > 0.3f ? normalize(line) : Vec3(0, 0, 1);
    target = mid + Vec3(0, 0.95f, 0);
    const std::vector<Vec3> who = {me + Vec3(0, 1.86f, 0), me + Vec3(0, 1.15f, 0), other + Vec3(0, otherHeight * 0.98f, 0),
                                   other + Vec3(0, otherHeight * 0.65f, 0)};
    std::vector<P2> people;   // nei ricordi la camera non si mette dietro la schiena di un passante
    if (crowd)
        for (const Actor& a : *crowd)
            if (distXZ(a.pos, mid) >= 1.2f) people.push_back(P2(a.pos));
    float first = 0, second = 0;
    const Vec3 right = world.frameShot(target, who, yawOf(line) + 1.85f, dist, 0.75f, people, &first, &other, &me);
    const Vec3 left = world.frameShot(target, who, yawOf(line) - 1.85f, dist, 0.75f, people, &second, &other, &me);
    eye = first >= second ? right : left;
}
void Game::openDialog(int id, const Vec3* focus) {
    placeDialog(id, focus);
    // Con le scelte il riquadro e piu alto: si guarda piu in basso e i personaggi salgono.
    if (mode == M_DIALOG && dialogCam && !dialog.options.empty()) dialogTarget.y -= 0.4f;
}

void Game::placeDialog(int id, const Vec3* focus) {
    dialog = makeDialog(id, story, region);
    if (dialog.lines.empty()) return;
    dialogLine = 0;
    dialogTime = 0;
    choiceShown = false;
    openMode(M_DIALOG);
    lockTarget = -1;
    buffered = B_NONE;
    moveVel = Vec3();
    Actor& p = actors[0];
    if (p.state != ST_REST && p.state != ST_DEAD && p.air <= 0) {
        p.state = ST_IDLE;
        p.speed = 0;
        p.blocking = p.crouching = false;
    }
    // Con un interlocutore la camera si mette di lato e li inquadra entrambi.
    // Nei ricordi Nina ti viene accanto e ti guarda: le promesse si fanno da vicino.
    // Se nel dialogo parla qualcuno che e li, va inquadrato anche lui.
    const Actor* speaker = nullptr;
    if (memory && focus && fallTime < 0)
        for (const DialogLine& l : dialog.lines) {
            const Kind kind = !std::strcmp(l.who, "Rosa") ? K_ROSA : !std::strcmp(l.who, "Bruno") ? K_BRUNO : !std::strcmp(l.who, "Ada") ? K_ADA : K_PLAYER;
            if (kind == K_PLAYER) continue;
            for (const Actor& a : memoryFolk)
                if (a.kind == kind && distXZ(a.pos, p.pos) < 9.0f) speaker = &a;
            if (speaker) break;
        }
    if (speaker) {
        Vec3 line(speaker->pos.x - p.pos.x, 0, speaker->pos.z - p.pos.z);
        const float apart = length(line);
        line = apart > 0.2f ? line * (1.0f / apart) : yawDir(p.yaw);
        const Vec3 nearer = speaker->pos - line * 1.9f;   // due passi avanti: si parla da vicino
        if (apart > 2.1f && world.freeAt(P2(nearer), 0.35f) && world.clearLine(P2(p.pos), P2(nearer))) p.pos = p.prevPos = {nearer.x, world.ground(nearer.x, nearer.z), nearer.z};
        const Vec3 mid = (p.pos + speaker->pos) * 0.5f;
        dialogCam = true;
        frameTalk(world, p.pos, speaker->pos, 1.65f, maxf(2.8f, distXZ(p.pos, speaker->pos) * 0.9f + 1.2f), &memoryFolk, dialogEye, dialogTarget);
        p.yaw = p.prevYaw = yawOf(line);
        // Nina, piccola, sta davanti a lui, dalla parte di chi guarda.
        Vec3 toward_(dialogEye.x - mid.x, 0, dialogEye.z - mid.z);
        toward_ = normalize(toward_);
        // Mai dentro un banco: il primo posto libero fra quelli buoni.
        for (const Vec3& offset : {line * 0.65f + toward_ * 0.35f, line * 0.15f + toward_ * 0.75f, toward_ * 0.8f - line * 0.35f}) {
            const Vec3 q = p.pos + offset;
            bool clear_ = world.freeAt(P2(q), 0.22f);
            for (const Vec3& s : memoryStalls) clear_ = clear_ && distXZ(s, q) > 1.05f;
            if (!clear_) continue;
            nina.pos = {q.x, world.ground(q.x, q.z), q.z};
            break;
        }
        nina.prevPos = nina.pos;
        nina.yaw = nina.prevYaw = yawOf({speaker->pos.x - nina.pos.x, 0, speaker->pos.z - nina.pos.z});
        nina.speed = 0;
        return;
    }
    Vec3 close_;
    if (memory && focus && fallTime < 0 && id != DLG_P_FIREWORKS) {
        Vec3 d(nina.pos.x - p.pos.x, 0, nina.pos.z - p.pos.z);
        const Vec3 q = p.pos + (length(d) > 0.2f ? normalize(d) : yawDir(p.yaw)) * 0.85f;
        if (world.freeAt(P2(q), 0.22f) && world.clearLine(P2(p.pos), P2(q))) nina.pos = {q.x, world.ground(q.x, q.z), q.z};
        nina.prevPos = nina.pos;
        nina.yaw = nina.prevYaw = yawOf({p.pos.x - nina.pos.x, 0, p.pos.z - nina.pos.z});
        nina.speed = 0;
        close_ = nina.pos;
        focus = &close_;
    }
    dialogCam = focus != nullptr;
    if (id == DLG_P_FIREWORKS) {   // tutti e due voltati verso il fiume, di fianco, col naso al cielo
        focus = nullptr;
        dialogCam = false;
        camYaw = yawOf(memoryRiver);
        camPitch = -0.24f;
        p.yaw = p.prevYaw = yawOf(memoryRiver);
        const Vec3 q = p.pos + yawRight(p.yaw) * 0.75f + yawDir(p.yaw) * 0.25f;
        if (world.freeAt(P2(q), 0.22f)) nina.pos = {q.x, world.ground(q.x, q.z), q.z};
        nina.prevPos = nina.pos;
        nina.yaw = nina.prevYaw = p.yaw;
        nina.speed = 0;
    }
    if (focus) {
        Vec3 line = *focus - p.pos;
        line.y = 0;
        if (length(line) < 0.3f) line = {0, 0, 1};
        line = normalize(line);
        float tall = memory ? 1.25f : 1.7f;   // nei ricordi e la bambina
        for (const Npc& n : npcs())
            if (!memory && distXZ(n.pos, *focus) < 0.6f) tall = n.type == NPC_TOMMASO ? 1.35f : n.type == NPC_COUNT ? 1.25f : 1.7f;
        frameTalk(world, p.pos, *focus, tall, memory ? 2.6f : 3.0f, memory ? &memoryFolk : nullptr, dialogEye, dialogTarget);
        p.yaw = p.prevYaw = yawOf(line);
    }
}

void Game::updateDialog(const GameInput& in, float dt) {
    dialogTime += dt;
    const int last = (int)dialog.lines.size() - 1;
    const bool choosing = dialogLine >= last && !dialog.options.empty();
    if (choosing) {
        const int n = (int)dialog.options.size();
        if (!choiceShown) {
            choiceShown = true;
            menuSel = -1;
            choiceMouseX = in.mouseX;
            choiceMouseY = in.mouseY;
        }
        if (in.up || in.down) {
            menuSel = in.up ? (menuSel <= 0 ? n - 1 : menuSel - 1) : (menuSel + 1) % n;
            audio::play(SFX_UI_MOVE);
        }
        int hover = -1;
        const std::vector<MenuRect> rects = menuRects(n);
        for (int i = 0; i < n; i++) {
            const MenuRect& r = rects[i];
            if (in.mouseX >= r.x && in.mouseX < r.x + r.w && in.mouseY >= r.y && in.mouseY < r.y + r.h) hover = i;
        }
        // Il cursore riappare al centro dello schermo, sopra le voci: conta solo se viene mosso davvero.
        const bool aimed = std::fabs(in.mouseX - choiceMouseX) + std::fabs(in.mouseY - choiceMouseY) > 24.0f;
        if (in.mouseMoved && aimed && hover >= 0) menuSel = hover;
        // Un attimo di attesa: chi sfoglia le battute di corsa non sceglie per sbaglio.
        if (dialogTime < 0.35f) return;
        // Il click vale solo sulla voce gia evidenziata, cioe scelta col mouse o con i tasti.
        const bool clicked = in.click && hover >= 0 && hover == menuSel;
        if (in.confirm || clicked) {
            if (menuSel >= 0 && dialog.options[menuSel].enabled) {
                audio::play(SFX_UI_OK);
                chooseOption(menuSel);
            }
        }
        return;
    }
    // Un dialogo puo aprirsi a meta di un combattimento: la prima battuta resta un po' di piu.
    if (dialogTime < (dialogLine == 0 ? 0.45f : 0.12f)) return;
    if (in.confirm || in.click) {
        audio::play(SFX_UI_MOVE);
        if (dialogLine < last) {
            dialogLine++;
            dialogTime = 0;
        } else {
            closeDialog();
        }
    } else if (in.back || in.pause) {
        // Saltare porta alla scelta, non la prende al posto del giocatore.
        if (!dialog.options.empty()) {
            dialogLine = last;
            dialogTime = 0;
        } else {
            closeDialog();
        }
    }
}

void Game::chooseOption(int index) {
    const int id = dialog.id, result = dialog.options[index].result;
    const Vec3 eye = dialogEye, target = dialogTarget;
    const bool cam = dialogCam;
    auto follow = [&](int next) {
        openDialog(next);
        dialogCam = cam;
        dialogEye = eye;
        dialogTarget = target;
    };
    switch (id) {
    case DLG_KINZICA:
        follow(result == 1 ? DLG_KINZICA_HELP : DLG_KINZICA_GO);
        break;
    case DLG_P_PROMISE:
        story.promise = result;
        follow(result == 1 ? DLG_P_PROMISE_YES : DLG_P_PROMISE_SULK);
        break;
    case DLG_M_SPIRES_NAME:
    case DLG_M_MARKET_BREAD:
        memoryChoice(id, result);
        closeDialog();
        break;
    case DLG_ADA_CHOICE:
        if (result == 1) {
            story.ada = AD_TRUTH;
            refreshStats(false);
            flasks = minf((float)maxFlasks, (float)flasks + 1);
        } else {
            story.ada = AD_LIE;
            echoes += 600;
        }
        setArenaWalls();
        saveGame();
        follow(result == 1 ? DLG_ADA_TRUTH : DLG_ADA_LIE);
        break;
    case DLG_MARTA:
        story.marta = result == 1 ? MA_KEPT : MA_LET_GO;
        if (result == 2) {
            vigor += 1;
            refreshStats(false);
        }
        saveGame();
        follow(result == 1 ? DLG_MARTA_KEEP : DLG_MARTA_GO);
        break;
    case DLG_COUNT:
        if (result == 0) {
            mode = M_PLAY;
            captureRequested = true;
            return;
        }
        story.count = result == 1 ? CT_NAMES : CT_HUNGER;
        setArenaWalls();
        saveGame();
        follow(result == 1 ? DLG_COUNT_NAMES : DLG_COUNT_HUNGER);
        break;
    case DLG_CONFESS:
        story.galileo = result == 1 ? GL_LISTEN : GL_SNUFF;
        if (result == 2) refreshStats(true);
        saveGame();
        follow(result == 1 ? DLG_CONFESS_LISTEN : DLG_CONFESS_SNUFF);
        break;
    case DLG_FINAL:
        if (result == 0) {   // si puo tornare indietro a cercare quel che manca
            mode = M_PLAY;
            captureRequested = true;
            return;
        }
        finishStory(result);
        break;
    default:
        closeDialog();
        break;
    }
}

void Game::closeDialog() {
    const int id = dialog.id;
    mode = M_PLAY;
    captureRequested = true;
    Actor& p = actors[0];
    if (memory) {   // nei ricordi un dialogo chiuso puo essere l'ultimo
        if (id == DLG_M_FALL_HELD || id == DLG_M_FALL_LOOKED) endMemory();
        else if (id == DLG_P_FIREWORKS || id == DLG_M_SPIRES_END || id == DLG_M_MARKET_END) endMemory();
        return;
    }
    switch (id) {
    case DLG_ADA_TRUTH:
    case DLG_ADA_LIE:
        if (!story.hasSeen(SEEN_MEM_MARKET)) startMemory(MEM_MARKET);
        break;
    case DLG_WEIGHTS:
        story.markSeen(SEEN_WEIGHTS);
        saveGame();
        break;
    case DLG_AWAKE:
        story.markSeen(SEEN_AWAKE);
        p.state = ST_IDLE;
        p.t = 0;
        banner = regionName(region);
        bannerTime = 4.5f;
        saveGame();
        break;
    case DLG_SABOTAGE:
        story.markSeen(SEEN_SABOTAGE);
        saveGame();
        break;
    case DLG_PENDENTE:
        story.markSeen(SEEN_PENDENTE);
        if (bossActor[4] >= 0) actors[bossActor[4]].cooldown = 1.0f;
        saveGame();
        break;
    case DLG_KINZICA_HELP:
        startDefense();
        break;
    case DLG_KINZICA_GO:
        story.kinzica = KZ_LEFT;
        echoes += 600;
        spawnKinzicaLost();
        saveGame();
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------- Conseguenze

void Game::startDefense() {
    defending = true;
    defenders.clear();
    const Vec3 k = world.kinzicaSpot;
    for (int i = 0; i < 3; i++) {
        // Arrivano da un punto libero che vede Kinzica: mai da dentro una casa o da dietro un muro.
        Vec3 at = k;
        for (int t = 0; t < 72; t++) {
            const float a = -PI * 0.5f + (i - 1) * 0.9f + ((t % 24 + 1) / 2) * (t % 2 ? 0.27f : -0.27f), d = 8.0f - (t / 24) * 2.0f;
            const P2 q(k.x + std::sin(a) * d, k.z + std::cos(a) * d);
            if (world.freeAt(q, 0.7f) && world.clearLine(q, P2(k))) {
                at = q.at(0);
                break;
            }
        }
        at.y = world.ground(at.x, at.z);
        Actor e = makeActor(K_HOLLOW, at, PI * 0.5f);
        e.aggro = true;
        e.cooldown = 0.8f + i * 0.5f;
        defenders.push_back((int)actors.size());
        actors.push_back(e);
        burst(at + Vec3(0, 1, 0), {0.45f, 0.85f, 1.0f}, 30, 3.0f, 0.2f, 0.9f, true, -1.0f);
    }
    showToast("Difendi Kinzica");
}

void Game::spawnKinzicaLost() {
    Vec3 at = world.openSpot({46.0f, 186.0f}, 0.8f);   // in mezzo a Borgo Stretto
    at.y = world.ground(at.x, at.z);
    actors.push_back(makeActor(K_KINZICA_LOST, at, PI));
}

void Game::updateStory(float dt) {
    Actor& p = actors[0];
    if (memory) return;
    barkTime = maxf(0.0f, barkTime - dt);
    if (!p.alive()) return;

    // La campana di Kinzica suona quando nessuno la interrompe piu.
    if (defending) {
        bool clear = true;
        for (int i : defenders) clear &= i >= (int)actors.size() || actors[i].state == ST_DEAD;
        if (clear) {
            defending = false;
            story.kinzica = KZ_HELPED;
            refreshStats(false);
            flasks = maxFlasks;
            audio::play(SFX_BELL);
            saveGame();
            const Vec3 focus = world.kinzicaSpot;
            openDialog(DLG_KINZICA_THANKS, &focus);
            return;
        }
    }

    // Momenti che seguono un guardiano abbattuto (riproposti anche dopo aver chiuso il gioco).
    const bool sabotage = bossDead[0] && !story.hasSeen(SEEN_SABOTAGE);

    // Cose che seguono, con un attimo di respiro: il ricordo delle guglie, i tre pesi, Marta che si perde.
    const bool spires = bossDead[1] && !story.hasSeen(SEEN_MEM_SPIRES);
    const bool weights = bossDead[1] && bossDead[2] && story.voices() && story.hasSeen(SEEN_MEM_MARKET) && !story.hasSeen(SEEN_WEIGHTS);
    const bool forgetting = story.galileo != GL_NONE && story.marta == MA_NONE && !bossDead[4];
    if ((story.voices() && !story.hasSeen(SEEN_MEM_MARKET)) || spires || weights || forgetting) {
        afterTimer += dt;
        if (afterTimer > 3.5f && activeBoss < 0 && !defending) {
            afterTimer = 0;
            if (spires) startMemory(MEM_SPIRES);
            else if (story.voices() && !story.hasSeen(SEEN_MEM_MARKET)) startMemory(MEM_MARKET);
            else if (weights) openDialog(DLG_WEIGHTS);
            else openDialog(DLG_MARTA);
            return;
        }
    } else {
        afterTimer = 0;
    }
    updateRadio(dt);
    updateCrowd(dt);
    const bool countWaits = bossDead[3] && story.count == CT_NONE && !countOffered;
    if (sabotage || (countWaits && distXZ(p.pos, {world.arenas[3].x, 0, world.arenas[3].z}) < 40.0f)) {
        pendingTimer += dt;
        if (pendingTimer > 4.0f && activeBoss < 0) {
            pendingTimer = 0;
            if (sabotage) {
                openDialog(DLG_SABOTAGE);
            } else {
                countOffered = true;
                const Arena& a = world.arenas[3];
                const Vec3 focus(a.x, world.ground(a.x, a.z + 4), a.z + 4);
                openDialog(DLG_COUNT, &focus);
            }
            return;
        }
    } else {
        pendingTimer = 0;
    }

    // Galileo ferma chi entra in Piazza dei Miracoli senza sapere ancora la verita.
    if (story.galileo == GL_NONE && story.count != CT_NONE && distXZ(p.pos, world.galileoSpot[2]) < 5.0f) {
        const Vec3 focus = world.galileoSpot[2];
        openDialog(DLG_CONFESS, &focus);
        return;
    }

    // La bambina svanisce quando ci si avvicina.
    for (int i = 0; i < 4; i++) {
        ghostFade[i] = maxf(0.0f, ghostFade[i] - dt);
        if (story.hasSeen(SEEN_GHOST0 + i) || distXZ(p.pos, world.ghostSpots[i]) > 11.0f) continue;
        story.markSeen(SEEN_GHOST0 + i);
        ghostFade[i] = 1.6f;
        sound(SFX_ECHO, world.ghostSpots[i], 0.7f, 1.8f);
        bark("Elia", i == 0 ? "«Ehi! Aspetta... torna qui.»" : i == 1 ? "«...Nina?»" : i == 2 ? "«Nina, fermati!»" : "«Sto arrivando.»");
    }

    if (activeBoss < 0 || bossActor[activeBoss] < 0) return;
    Actor& boss = actors[bossActor[activeBoss]];
    if (!boss.alive()) return;

    // Le frecce di Kinzica.
    if (story.kinzica == KZ_HELPED) {
        allyTimer += dt;
        if (allyTimer > 9.0f) {
            allyTimer = 0;
            const Vec3 aim = boss.pos + Vec3(0, boss.height() * 0.55f, 0);
            for (int i = 0; i < 4; i++) {
                const Vec3 from = aim + Vec3(fxRng.range(-6.0f, 6.0f), fxRng.range(7.0f, 10.0f), fxRng.range(-11.0f, -7.0f));
                Projectile arrow{from, normalize(aim - from) * (26.0f + i * 2.0f), 1.2f, 0.4f, 14, 6, 0, 0, false, {1.0f, 0.85f, 0.55f}};
                arrow.style = 2;
                projectiles.push_back(arrow);
            }
            bark("Kinzica", "«Frecce!»", 2.0f);
        }
    }

    // Il Conte trattiene il Pendente, una sola volta.
    if (activeBoss == 4 && story.count == CT_NAMES && !countUsed && boss.hp < boss.maxHp * 0.5f && boss.state != ST_ROAR) {
        countUsed = true;
        boss.state = ST_STAGGER;
        boss.t = 0;
        boss.dur = 4.5f;
        boss.air = 0;
        sound(SFX_PARRY, boss.pos, 1.0f, 0.5f);
        burst(boss.pos + Vec3(0, 0.3f, 0), {0.6f, 0.4f, 1.0f}, 120, 7.0f, 0.2f, 1.4f, true, -2.0f);
        bark("Il Conte", "«Gaddo... Anselmuccio... tenetelo con me!»", 4.5f);
    }
}

// La radio di Marta: un pensiero ogni tanto, camminando, mai nel mezzo di uno scontro.
void Game::updateRadio(float dt) {
    Actor& p = actors[0];
    radioTimer += dt;
    radioWalk += distXZ(p.pos, p.prevPos);
    if (story.marta == MA_LET_GO || barkTime > 0 || activeBoss >= 0 || defending || radioTimer < 28.0f || radioWalk < 70.0f) return;
    const bool weights = bossDead[1] && bossDead[2] && story.voices();
    const int chapter = !bossDead[0] ? 0 : !weights ? 1 : !bossDead[3] ? 2 : 3;
    const int id = nextRadio(story, chapter);
    if (id < 0) return;
    story.radio |= 1ull << id;
    radioTimer = radioWalk = 0;
    const std::string line = radioText(id);
    sound(SFX_UI_MOVE, p.pos, 0.8f, 0.6f);
    bark("Marta (radio)", radioText(id), maxf(5.0f, line.size() / 15.0f));
}

// La gente per strada non ha collisioni sue: cede e fa cedere con dolcezza, cosi non chiude mai un passaggio. Si
// chiama prima delle collisioni, che hanno l'ultima parola.
void Game::shoveCrowd() {
    Actor& p = actors[0];
    for (Person& q : world.crowd) {
        q.nudge = q.nudge * 0.985f;   // passata l'armatura, ognuno torna al suo posto
        if (!p.alive() || !personWithin(q, p.pos, 2.0f) || q.act == PA_SIT || q.act == PA_SIT_TALK) continue;   // panchine e tavolini hanno gia il loro ingombro
        Vec3 at;
        float yaw, walked;
        personNow(q, time, at, yaw, walked);
        const Vec3 away(at.x - p.pos.x, 0, at.z - p.pos.z);
        const float l = lengthXZ(away);
        if (l > 0.75f) continue;
        // Si scansa di lato; se li c'e un muro, dall'altra parte. Il giocatore non viene mai fermato.
        const Vec3 right = yawRight(p.yaw), dir = l > 1e-3f ? away * (1.0f / l) : right;
        const Vec3 side = right * (dot(dir, right) >= 0 ? 1.0f : -1.0f);
        for (const Vec3& way : {side, side * -1.0f}) {
            const Vec3 step = normalize(dir * 0.5f + way) * ((0.75f - l) * 0.35f);
            if (world.solidAt(at + step + Vec3(0, 0.5f, 0), 0.18f, false)) continue;
            q.nudge += step;
            break;
        }
    }
}

// Passando accanto a qualcuno, ogni tanto si sente quello che dice.
void Game::updateCrowd(float dt) {
    crowdTimer += dt;
    if (barkTime > 0 || activeBoss >= 0 || defending || crowdTimer < 22.0f) return;
    static const char* const lines[] = {
        "«Aspettiamo i fuochi. Sono le nove e un quarto, no?»",
        "«Tengo il lumino acceso: finché arde mi ricordo come mi chiamo.»",
        "«Bella, l'armatura. Fa il Gioco del Ponte?»",
        "«Mio marito è andato a prendere il gelato. Torna subito. Subito.»",
        "«Non guardi l'orologio. Dice sempre la stessa cosa.»",
        "«Quello che barcolla laggiù era il mio vicino. Non lo chiami per nome: non risponde più.»",
        "«Ho contato i lumini sulla spalletta. Duecentonovanta. Poi ricomincio.»",
        "«Se passa dalle Vettovaglie, dica ad Ada che il pane lo ritiro domani.»",
        "«Tenga la fiamma riparata, stasera tira vento dal mare.»",
        "«Ma non ha caldo, con tutta quella roba addosso?»",
        "«È la Luminara più lunga che mi ricordi.»",
        "«Restiamo vicini alla luce. Al buio la gente si scorda.»",
    };
    Vec3 at;
    float yaw, walked;
    for (const Person& q : world.crowd) {
        if (!personWithin(q, actors[0].pos, 2.5f)) continue;
        personNow(q, time, at, yaw, walked);
        if (distXZ(at, actors[0].pos) > 1.8f) continue;
        constexpr int count = (int)(sizeof(lines) / sizeof(lines[0]));
        bark("Una voce nella folla", lines[crowdLine++ % count], 4.5f);
        crowdTimer = 0;
        return;
    }
}

// ---------------------------------------------------------------- Introduzione

void Game::startIntro() {
    introShot = 0;
    introTime = 0;
    labShot = -1;
    openMode(M_INTRO);
    // Il Vegliante e a terra, accanto ai rottami.
    Actor& p = actors[0];
    p.state = ST_REST;
    p.t = 0;
    p.yaw = p.prevYaw = world.startYaw;
}

void Game::updateIntro(const GameInput& in, float dt) {
    const std::vector<IntroShot>& shots = introShots();
    introTime += dt;
    const bool skipAll = in.back || in.pause;
    bool next = (in.confirm || in.click) && introTime > 0.4f;
    next |= introTime > shots[introShot].duration;
    if (next && !skipAll) {
        introShot++;
        introTime = 0;
        if (introShot == kIntroBlast) {
            audio::play(SFX_PARRY, 1.0f);
            audio::play(SFX_BELL, 1.0f);
            shake = 1.0f;
        }
    }
    if (skipAll || introShot >= (int)shots.size()) {
        introShot = (int)shots.size() - 1;
        shake = 0;
        fade = 1;
        mode = M_PLAY;
        openDialog(DLG_AWAKE);
        const Vec3 g = world.galileoSpot[0], me = actors[0].pos;
        dialogCam = true;
        actors[0].yaw = actors[0].prevYaw = yawOf({g.x - me.x, 0, g.z - me.z});
        frameTalk(world, me, g, 1.7f, 3.4f, nullptr, dialogEye, dialogTarget);
    }
}

// ---------------------------------------------------------------- Finale

void Game::finishStory(int choice) {
    story.ending = resolveEnding(story, choice);
    finished = true;
    lockTarget = -1;
    endTime = 0;
    openMode(M_ENDING);
    audio::play(SFX_BELL);
    saveGame();
}
