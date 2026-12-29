// Flusso di gioco: simulazione, menu, checkpoint, finale, camera e salvataggi.
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include "game.h"
#include "mapview.h"

void Game::init(bool persistData) {
    persist = persistData;
    saveDir = appDataDir();
    world.build();
    if (persist) loadSettings();
    toTitle();
}

void Game::showToast(const std::string& s) {
    toast = s;
    toastTime = 2.6f;
}

// ---------------------------------------------------------------- Attori

void Game::refreshStats(bool heal) {
    Actor& p = actors[0];
    p.maxHp = 100.0f + (vigor - 10) * 14.0f;
    // La lampada di Galileo, spenta, lascia il suo tempo; Kinzica salvata dona una fiala.
    maxStamina = 100.0f + (endurance - 10 + (story.galileo == GL_SNUFF ? 3 : 0)) * 6.0f;
    maxFlasks = (story.kinzica == KZ_HELPED ? 6 : 5) + (story.ada == AD_TRUTH ? 1 : 0);
    if (heal) {
        p.hp = p.maxHp;
        hpGhost = p.hp;
        stamina = maxStamina;
        flasks = maxFlasks;
    }
}

Actor makeActor(Kind kind, const Vec3& pos, float yaw) {
    const KindDef& d = kindDef(kind);
    Actor a;
    a.kind = kind;
    a.pos = a.prevPos = a.home = pos;
    a.yaw = a.prevYaw = a.homeYaw = yaw;
    a.hp = a.maxHp = d.hp;
    a.poise = a.maxPoise = d.poise;
    return a;
}

// Arene, in ordine: il Ponte, la Spina (San Paolo), la Cittadella, i Cavalieri, i Miracoli.
bool Game::arenaOpen(int k) const {
    switch (k) {
    case 0: return true;
    case 1:
    case 2: return bossDead[0];
    case 3: return bossDead[1] && bossDead[2] && story.voices();
    default: return bossDead[3] && story.count != CT_NONE;   // la via dei Miracoli si apre rispondendo al Conte
    }
}

// I guardiani gia al loro posto. Si chiama anche durante il gioco: aprendosi un'arena, il suo compare subito.
// Attenzione: allunga 'actors', quindi non va chiamata mentre si tiene un riferimento a un attore.
void Game::spawnOpenBosses() {
    for (int b = 0; b < kArenas; b++) {
        if (bossActor[b] >= 0 || bossDead[b] || !arenaOpen(b)) continue;
        const Arena& ar = world.arenas[b];
        Actor e = makeActor(ar.boss, {ar.bossX, 0, ar.bossZ}, ar.bossYaw);
        e.pos.y = e.prevPos.y = e.home.y = world.ground(e.pos.x, e.pos.z);
        e.arena = b;
        bossActor[b] = (int)actors.size();
        actors.push_back(e);
    }
}

// La nebbia chiude l'arena in cui si combatte; finche il Campione e in piedi, l'Arno non si passa.
void Game::setArenaWalls() {
    for (int k = 0; k < kArenas; k++)
        if (world.arenas[k].group >= 0) world.groupOn[world.arenas[k].group] = activeBoss == k;
    if (world.bridgeGroup >= 0) world.groupOn[world.bridgeGroup] = !bossDead[0];
}

// Ricrea giocatore e nemici: usato a inizio partita, al riposo e alla morte.
void Game::spawnActors() {
    cosmetics.capes.clear();
    cosmetics.anims.clear();
    cosmetics.dolls.clear();
    actors.clear();
    projectiles.clear();
    hazards.clear();
    rings.clear();
    particles.clear();
    debris.clear();
    broken.assign(world.props.size(), 0);
    for (const Prop& prop : world.props) world.colliders[prop.collider].enabled = true;

    int k = curLantern >= 0 && curLantern < (int)world.lanterns.size() ? curLantern : 0;
    // Si nasce accanto alla lanterna, rivolti dove porta la strada.
    const Vec3 at0 = world.lanterns[k].pos;
    const Vec3 beside = world.openSpot({at0.x + 1.8f, at0.z + 0.3f}, 0.5f, 8.0f);
    Vec3 pos(beside.x, 0, beside.z);
    pos.y = world.ground(pos.x, pos.z);
    const float facing = world.lanterns[k].yaw;
    actors.push_back(makeActor(K_PLAYER, pos, facing));

    for (const Spawn& s : world.spawns) {
        Vec3 at(s.x, world.ground(s.x, s.z), s.z);
        actors.push_back(makeActor(s.kind, at, s.yaw));
        // La fame del Conte, presa, rende piu feroce cio che aspetta ai Miracoli.
        if (story.count == CT_HUNGER && regionAt(at) == 2) actors.back().hp = actors.back().maxHp = actors.back().maxHp * 1.3f;
    }
    for (int& b : bossActor) b = -1;
    spawnOpenBosses();

    if (story.kinzica == KZ_LEFT) spawnKinzicaLost();
    defending = false;
    defenders.clear();
    countUsed = false;
    countOffered = false;
    allyTimer = pendingTimer = barkTime = radioTimer = radioWalk = 0;
    memory = MEM_NONE;
    fallTime = -1;
    memoryFolk.clear();
    memoryStalls.clear();

    activeBoss = -1;
    lockTarget = -1;
    riposteTarget = -1;
    buffered = B_NONE;
    moveVel = Vec3();
    charge = guardWindow = dodgeWindow = slowTime = boostTime = 0;
    chargeArmed = dodgeRewarded = sprinting = sparked = false;
    attackBoost = 1;
    bufferTime = parryTime = staminaDelay = 0;
    hitstop = shake = hurtFlash = deathTime = 0;
    camYaw = facing;
    camPitch = 0.22f;
    camPivot = pos + Vec3(0, 1.6f, 0);
    lastSafe = pos;
    region = regionAt(pos);
    refreshStats(true);
    setArenaWalls();
}

// ---------------------------------------------------------------- Partita

void Game::newGame() {
    echoes = 0;
    vigor = endurance = strength = 10;
    for (bool& b : bossDead) b = false;
    lanternMask = 1;
    curLantern = 0;
    deaths = 0;
    playTime = 0;
    finished = dropActive = false;
    dropAmount = 0;
    fervor = 0;
    story = StoryState();
    spawnActors();
    inSession = true;
    fade = 1;
    dawn = 0;
    victoryTime = bannerTime = 0;
    captureRequested = true;
    saveGame();
    startMemory(MEM_PROLOGUE);
}

void Game::continueGame() {
    if (!loadGame()) {
        newGame();
        return;
    }
    spawnActors();
    mode = M_PLAY;
    inSession = true;
    fade = 1;
    dawn = 0;
    victoryTime = 0;
    banner = regionName(region);
    bannerTime = 4.0f;
    captureRequested = true;
    if (!story.hasSeen(SEEN_PROLOGUE)) startMemory(MEM_PROLOGUE);
    else if (!story.hasSeen(SEEN_AWAKE)) openDialog(DLG_AWAKE);
}

void Game::respawn() {
    fervor = 0;
    spawnActors();
    fade = 1;
    banner = regionName(region);
    bannerTime = 3.0f;
    if (dropActive) showToast("I tuoi echi giacciono dove sei caduto");
}

void Game::restAt(int k) {
    bool fresh = !(lanternMask & (1u << k));
    curLantern = k;
    lanternMask |= 1u << k;
    spawnActors();
    Actor& p = actors[0];
    p.state = ST_REST;
    p.t = 0;
    camPitch = 0.3f;
    openMode(M_LANTERN);
    sound(SFX_REST, p.pos, 1.0f);
    showToast(fresh ? "Lumino acceso" : "Gli Scordati si ridestano");
    saveGame();
}

void Game::toTitle() {
    spawnActors();
    // Lo sfondo del titolo mostra sempre il Vegliante seduto alla prima lanterna.
    Actor& p = actors[0];
    p.state = ST_REST;
    const Vec3 first = world.lanterns[0].pos;
    const Vec3 seat = world.openSpot({first.x, first.z - 1.8f}, 0.5f, 8.0f);
    p.pos = {seat.x, 0, seat.z};
    p.pos.y = world.ground(p.pos.x, p.pos.z);
    p.prevPos = p.pos;
    mode = M_TITLE;
    inSession = false;
    menuSel = 0;
    confirmNew = false;
    fade = 1;
    dawn = 0;
    bannerTime = victoryTime = toastTime = 0;
}

Interact Game::interactTarget(int* index) const {
    const Actor& p = actors[0];
    if (index) *index = -1;
    if (!p.alive()) return IA_NONE;
    if (dropActive && distXZ(p.pos, dropPos) < 2.0f) return IA_DROP;
    if (activeBoss < 0) {
        for (int k = 0; k < (int)world.lanterns.size(); k++)
            if (distXZ(p.pos, world.lanterns[k].pos) < 2.6f) {
                if (index) *index = k;
                return IA_LANTERN;
            }
    }
    if (activeBoss < 0) {
        const std::vector<Npc> around = npcs();
        for (int i = 0; i < (int)around.size(); i++)
            if (distXZ(p.pos, around[i].pos) < 2.8f && !(around[i].type == NPC_KINZICA && defending)) {
                if (index) *index = i;
                return IA_NPC;
            }
    }
    for (int i = 0; i < (int)world.notes.size(); i++)
        if (distXZ(p.pos, world.notes[i].pos) < 2.0f && activeBoss < 0) {
            if (index) *index = i;
            return IA_NOTE;
        }
    for (int i = 0; i < 4; i++)
        if (story.bruno == BR_ASKED && !((story.lumini >> i) & 1u) && distXZ(p.pos, world.brunoLights[i]) < 2.0f && activeBoss < 0) {
            if (index) *index = i;
            return IA_LUMINO;
        }
    if (bossDead[4] && distXZ(p.pos, world.bellPos) < 5.5f) return IA_TOWER;
    return IA_NONE;
}

// ---------------------------------------------------------------- Ciclo

void Game::update(const GameInput& in, float dt) {
    time += dt;
    fade = maxf(0.0f, fade - dt * 0.9f);
    shake = maxf(0.0f, shake - dt * 1.6f);
    hurtFlash = maxf(0.0f, hurtFlash - dt * 2.2f);
    toastTime = maxf(0.0f, toastTime - dt);

    switch (mode) {
    case M_INTRO:
    case M_DIALOG:
    case M_NOTE:
        for (Actor& a : actors) {
            a.prevPos = a.pos;
            a.prevYaw = a.yaw;
        }
        updateParticles(dt);
        if (mode == M_INTRO) updateIntro(in, dt);
        else if (mode == M_DIALOG) {
            actors[0].t += dt;
            if (memory) memoryFireworks(dt);
            updateDialog(in, dt);
        } else if (in.confirm || in.back || in.pause || in.click) {
            mode = noteReturn;
            captureRequested = mode == M_PLAY;
            audio::play(SFX_UI_OK);
        }
        break;
    case M_MAP:
        for (Actor& a : actors) {
            a.prevPos = a.pos;
            a.prevYaw = a.yaw;
        }
        if (in.map || in.pause || in.back || in.confirm || in.click) {
            mode = M_PLAY;
            captureRequested = true;
            audio::play(SFX_UI_OK);
        }
        break;
    case M_PLAY:
        if (in.map && !memory && player().alive()) {
            openMode(M_MAP);
            audio::play(SFX_UI_OK);
            break;
        }
        if (in.pause) {
            openMode(M_PAUSE);
            audio::play(SFX_UI_OK);
            break;
        }
        bannerTime = maxf(0.0f, bannerTime - dt);
        victoryTime = maxf(0.0f, victoryTime - dt);
        sim(in, dt);
        break;
    case M_ENDING:
        updateEnding(in, dt);
        break;
    case M_TITLE:
    case M_LANTERN:
    case M_LEVELUP:
    case M_TRAVEL:
        for (Actor& a : actors) {
            a.prevPos = a.pos;
            a.prevYaw = a.yaw;
        }
        actors[0].t += dt;
        updateParticles(dt);
        updateMenu(in);
        break;
    default:   // pausa, opzioni, comandi: tutto fermo
        for (Actor& a : actors) {
            a.prevPos = a.pos;
            a.prevYaw = a.yaw;
        }
        updateMenu(in);
        break;
    }
    updateMusic();
}

void Game::sim(const GameInput& in, float dt) {
    playTime += dt;
    for (Actor& a : actors) {
        a.prevPos = a.pos;
        a.prevYaw = a.yaw;
        a.flash = maxf(0.0f, a.flash - dt);
        a.barTimer = maxf(0.0f, a.barTimer - dt);
    }
    // Nei ricordi si cammina soltanto: nessun nemico, nessun innesco.
    if (memory) {
        updateMemory(in, dt);
        return;
    }
    // Gli input vengono memorizzati anche durante il "fermo immagine" dei colpi.
    Buffered want = in.heal ? B_HEAL : in.jump ? B_JUMP : in.art ? B_ART : in.heavy ? B_HEAVY : in.light ? B_LIGHT : in.dodge ? B_DODGE : B_NONE;
    if (want != B_NONE) {
        buffered = want;
        bufferTime = 0.35f;
    }
    if (hitstop > 0) {
        hitstop -= dt;
        updateParticles(dt * 0.3f);
        return;
    }

    int interactIndex = -1;
    Interact interaction = in.interact && actors[0].state == ST_IDLE ? interactTarget(&interactIndex) : IA_NONE;

    updatePlayer(in, dt);
    // Dopo una schivata perfetta il mondo rallenta, il Vegliante no.
    const float worldDt = slowTime > 0 ? dt * 0.35f : dt;
    slowTime = maxf(0.0f, slowTime - dt);
    for (int i = 1; i < (int)actors.size(); i++) updateEnemy(i, worldDt);
    for (Actor& a : actors) {
        a.pos += a.push * dt;
        a.push *= maxf(0.0f, 1.0f - 8.0f * dt);
    }
    separate();
    shoveCrowd();
    for (Actor& a : actors) {
        if (!a.active) continue;
        if (a.state != ST_DEAD) {
            const bool isPlayer = &a == &actors[0];
            world.collide(a.pos, kindDef(a.kind).radius, isPlayer ? world.ground(a.pos.x, a.pos.z) + a.air : -1e9f);
            // Rete di sicurezza: se mai un muretto avesse uno spiraglio, sull'Arno non si cammina lo stesso.
            auto wet = [&](const Vec3& q) { return world.map.inWater(P2(q)) && !world.map.onBridge(P2(q), 0.3f); };
            if (isPlayer && memory != MEM_FALL && wet(a.pos)) {
                Vec3 back = a.prevPos;
                if (wet(back)) {   // gia in mezzo al fiume (non deve capitare): si torna a riva, non ci si resta inchiodati
                    P2 road;
                    back = world.lanterns[curLantern].pos;
                    if (world.map.roadDistance(P2(a.pos), &road) < 1e8f && !wet({road.x, 0, road.z})) back = {road.x, 0, road.z};
                }
                a.pos.x = back.x;
                a.pos.z = back.z;
            }
            if (a.arena >= 0)   // i boss restano nella loro arena
                world.arenas[a.arena].clamp(a.pos, kindDef(a.kind).radius + 0.8f);
        }
        a.pos.y = world.ground(a.pos.x, a.pos.z) + a.air;
    }
    updateProjectiles(worldDt);
    updateHazards(worldDt);
    updateParticles(dt);
    updateDebris(dt);
    updateLockCamera(dt);

    if (interaction == IA_DROP) {
        echoes += dropAmount;
        dropActive = false;
        sound(SFX_ECHO, actors[0].pos, 1.0f);
        showToast("Echi recuperati: " + std::to_string(dropAmount));
        dropAmount = 0;
        saveGame();
    } else if (interaction == IA_LANTERN) {
        restAt(interactIndex);
        return;
    } else if (interaction == IA_NPC) {
        const std::vector<Npc> around = npcs();
        if (interactIndex >= 0 && interactIndex < (int)around.size()) talkTo(around[interactIndex]);
        return;
    } else if (interaction == IA_NOTE) {
        readNote(interactIndex);
        return;
    } else if (interaction == IA_LUMINO) {
        static const char* rosa[4] = {"«Bruno, non metterlo sull'orlo, che il vento lo porta via.»",
                                      "«Ti ricordi quella bimba che contava tutto? Stasera ha detto trecentododici.»",
                                      "«Se me ne vado prima io, tu lo accendi lo stesso. Promesso?»",
                                      "«Verdi, Bruno. Ce li ho verdi, gli occhi. Quante volte te lo devo dire.»"};
        bark("Rosa (un ricordo)", rosa[story.litCount() & 3], 5.0f);
        story.lumini |= 1u << interactIndex;
        burst(world.brunoLights[interactIndex] + Vec3(0, 0.6f, 0), {1.0f, 0.7f, 0.3f}, 30, 1.6f, 0.12f, 1.2f, true, -1.5f);
        sound(SFX_REST, actors[0].pos, 0.6f, 1.5f);
        showToast("Lumino di Rosa riacceso (" + std::to_string(story.litCount()) + " di 4)");
        saveGame();
    } else if (interaction == IA_TOWER) {
        const Vec3 focus = world.bellPos;
        openDialog(DLG_FINAL, &focus);
        return;
    }
    updateTriggers(dt);
    if (mode == M_PLAY) updateStory(dt);
}

void Game::updateTriggers(float dt) {
    spawnOpenBosses();
    Actor& p = actors[0];
    if (activeBoss < 0 && p.alive()) {
        for (int k = 0; k < kArenas; k++) {
            if (bossDead[k] || bossActor[k] < 0) continue;
            const Arena& a = world.arenas[k];
            if (a.contains(p.pos, 1.8f)) {
                // Prima dell'ultimo guardiano, l'ultimo ricordo.
                if (k == 4 && !story.hasSeen(SEEN_MEM_FALL)) {
                    startMemory(MEM_FALL);
                    return;
                }
                activeBoss = k;
                setArenaWalls();
                Actor& boss = actors[bossActor[k]];
                boss.cooldown = 1.3f;
                banner = kindDef(boss.kind).name;
                bannerTime = 3.5f;
                sound(SFX_ROAR, boss.pos, 1.1f, 0.85f);
                shake = maxf(shake, 0.35f);
                if (k == 0) bark("Il Campione", "«Mezzogiorno! Tramontana! IL PONTE È MIO!»", 4.0f);
                if (k == 1) bark("La Lavandaia", "«Non si asciuga... non si asciuga mai.»", 4.0f);
                if (k == 2) bark("Il Capitano", "«Indietro! Il fiume è chiuso, per ordine del Gioco!»", 4.0f);
                if (k == 3) bark("Il Conte", "«Ho fame... ho tanta fame.»", 4.0f);
                if (k == 4 && !story.hasSeen(SEEN_PENDENTE)) {
                    const Vec3 focus = boss.pos;
                    openDialog(DLG_PENDENTE, &focus);
                }
                break;
            }
        }
    }
    int r = regionAt(p.pos);
    if (r != region) {
        region = r;
        banner = regionName(r);
        bannerTime = 4.0f;
        if (story.galileo != GL_SNUFF && (r == 1 || r == 2))
            bark("Galileo", r == 1 ? "«Borgo Stretto: di là si sale ai Cavalieri. Guarda bene le torri.»"
                                   : "«La Piazza dei Miracoli. Stasera il nome è una promessa che non mantiene.»", 5.0f);
    }
    if (p.state == ST_IDLE && p.air <= 0) lastSafe = p.pos;
    if (p.state == ST_DEAD) {
        deathTime += dt;
        if (deathTime > 5.0f) respawn();   // ricrea gli attori: 'p' non è più valido
    }
}

void Game::updateEnding(const GameInput& in, float dt) {
    float before = endTime;
    endTime += dt;
    // Il Ciclo non vede l'alba: la notte delle 21:17 ricomincia.
    dawn = story.ending == END_CYCLE ? 0.0f : smooth01((endTime - 0.8f) / 9.0f);
    if ((int)(before / 3.2f) != (int)(endTime / 3.2f) && endTime < 14.0f) audio::play(SFX_BELL, 0.9f);
    for (Actor& a : actors) {
        a.prevPos = a.pos;
        a.prevYaw = a.yaw;
    }
    actors[0].state = ST_IDLE;
    actors[0].speed = 0;
    updateParticles(dt);
    const float length_ = 3.0f + endingLines((Ending)story.ending, story).size() * 2.4f + 3.0f;
    if (endTime > length_ && (in.confirm || in.click || in.pause)) toTitle();
}

void Game::updateMusic() {
    Music m = MUS_NONE;
    bool titleLike = titleBackdrop();
    if (titleLike) m = MUS_TITLE;
    else if (mode == M_ENDING) m = story.ending == END_CYCLE ? MUS_TITLE : MUS_DAWN;
    else if (mode == M_INTRO) m = introShot < kIntroBlast ? MUS_TITLE : MUS_NONE;
    else if (!actors[0].alive()) m = MUS_NONE;
    else if (memory) m = MUS_DAWN;
    else if (activeBoss >= 0) m = activeBoss == 4 ? MUS_FINAL : MUS_BOSS;
    else m = (Music)(MUS_MOOR + (region > 2 ? 0 : region));
    audio::music(m);
    audio::setVolumes(settings.master / 10.0f, settings.music / 10.0f, settings.sfx / 10.0f);
}

// ---------------------------------------------------------------- Menu

void Game::openMode(Mode m) {
    mode = m;
    menuSel = 0;
    confirmNew = false;
}

// ---------------------------------------------------------------- Preset grafici

static void applyPreset(GraphicsSettings& g, int q) {
    g.shadows = q == 0 ? 1 : (q == 3 ? 3 : 2);
    g.textures = true;
    g.parallax = q >= 2;
    g.ssao = q >= 1;
    g.ssr = q >= 2;
    g.volumetric = q >= 2;
    g.fog = true;
    g.grass = q == 0 ? 0 : (q == 1 ? 1 : 2);
    g.taa = q >= 1;
    g.fxaa = true;
    g.bloom = true;
    g.vignette = true;
    g.dynamicLights = true;
}
static int qualityPreset(const GraphicsSettings& g) {
    for (int q = 0; q < 4; q++) {
        GraphicsSettings p = g;
        applyPreset(p, q);
        if (p.shadows == g.shadows && p.textures == g.textures && p.parallax == g.parallax && p.ssao == g.ssao && p.ssr == g.ssr &&
            p.volumetric == g.volumetric && p.fog == g.fog && p.grass == g.grass && p.taa == g.taa && p.fxaa == g.fxaa &&
            p.bloom == g.bloom && p.vignette == g.vignette && p.dynamicLights == g.dynamicLights)
            return q;
    }
    return -1;
}

static std::string onOff(bool b) { return b ? "Sì" : "No"; }

std::vector<std::string> Game::menuItems() const {
    std::vector<std::string> v;
    switch (mode) {
    case M_TITLE:
        if (hasSave()) v.push_back("Continua");
        v.push_back(confirmNew ? "Confermi? La partita salvata sarà persa" : "Nuova partita");
        v.push_back(std::string("Difficoltà: ") + difficulty().name);
        v.insert(v.end(), {"Opzioni", "Comandi", "Esci"});
        break;
    case M_PAUSE:
        v = {"Riprendi", "Diario", "Opzioni", "Comandi", "Torna al titolo", "Esci dal gioco"};
        if (memory) v.insert(v.begin() + 1, "Salta il ricordo");
        break;
    case M_JOURNAL:
        for (int n = 0; n < NT_COUNT; n++)
            if (story.hasNote(n)) v.push_back(noteText(n).title);
        v.push_back("Indietro");
        break;
    case M_OPTIONS: {
        const GraphicsSettings& g = settings.gfx;
        int q = qualityPreset(g);
        static const char* qn[] = {"Bassa", "Media", "Alta", "Ultra"};
        v = {std::string("Qualità grafica: ") + (q >= 0 ? qn[q] : "Personalizzata"),
             "Effetti grafici…",
             "Risoluzione 3D: " + std::to_string(g.renderScale) + "%",
             "V-Sync: " + onOff(g.vsync),
             "Schermo intero: " + onOff(g.fullscreen),
             "Volume generale: " + std::to_string(settings.master),
             "Volume musica: " + std::to_string(settings.music),
             "Volume effetti: " + std::to_string(settings.sfx),
             "Sensibilità camera: " + std::to_string(settings.sensitivity),
             "Inverti asse Y: " + onOff(settings.invertY),
             std::string("Difficoltà: ") + difficulty().name,
             std::string("Stile grafico: ") + (g.cartoon ? "Cartone" : "Realistico"),
             "Indietro"};
        break;
    }
    case M_GRAPHICS: {
        static const char* sh[] = {"No", "Basse", "Alte", "Ultra"};
        static const char* gr[] = {"No", "Rada", "Fitta"};
        const GraphicsSettings& g = settings.gfx;
        v = {std::string("Ombre: ") + sh[g.shadows & 3],
             "Texture fotografiche: " + onOff(g.textures),
             "Rilievo dei pavimenti: " + onOff(g.parallax),
             "Occlusione ambientale: " + onOff(g.ssao),
             "Riflessi: " + onOff(g.ssr),
             "Luce volumetrica: " + onOff(g.volumetric),
             "Nebbia: " + onOff(g.fog),
             std::string("Erba: ") + gr[g.grass % 3],
             std::string("Anti-aliasing: ") + (g.taa ? "Temporale" : (g.fxaa ? "FXAA" : "No")),
             "Bloom: " + onOff(g.bloom),
             "Vignettatura: " + onOff(g.vignette),
             "Luci dinamiche: " + onOff(g.dynamicLights),
             std::string("Personaggi: ") + (g.sculpted ? "Scolpiti" : "Classici"),
             std::string("Animazioni: ") + (g.motion ? "Registrate" : "Calcolate"),
             "Usura delle superfici: " + onOff(g.wear),
             "Interni alle finestre: " + onOff(g.rooms),
             std::string("Foglie degli alberi: ") + (g.foliage ? "Ritagliate" : "Semplici"),
             "Indietro"};
        break;
    }    case M_CONTROLS:
        v = {"Tecniche di combattimento…", "Indietro"};
        break;
    case M_TECHNIQUES:
        v = {"Indietro"};
        break;
    case M_LANTERN:
        v = {"Potenzia", "Viaggia", "Alzati"};
        break;
    case M_LEVELUP:
        v = {"Vigore (salute)  " + std::to_string(vigor), "Tempra (stamina)  " + std::to_string(endurance),
             "Forza (danni)  " + std::to_string(strength), "Indietro"};
        break;
    case M_TRAVEL:
        for (int k = 0; k < (int)world.lanterns.size(); k++)
            if (lanternMask & (1u << k)) v.push_back(world.lanterns[k].name);
        v.push_back("Indietro");
        break;
    default:
        break;
    }
    return v;
}

MenuRect Game::mapRect() const {
    const float s = screenH / 720.0f;
    const float h = 640.0f * s, w = h * (MapImage::kEast - MapImage::kWest) / (MapImage::kNorth - MapImage::kSouth);
    // Nel viaggio la carta fa posto all'elenco dei lumini, a sinistra.
    const float x = mode == M_TRAVEL ? maxf((screenW - w) * 0.5f + 170.0f * s, 340.0f * s) : (screenW - w) * 0.5f;
    return {x, 56.0f * s, w, h};
}

bool Game::mapPoint(const Vec3& p, float& x, float& y) const {
    float u, v;
    MapImage::uv(p, u, v);
    const MenuRect m = mapRect();
    x = m.x + u * m.w;
    y = m.y + v * m.h;
    return u >= 0 && u <= 1 && v >= 0 && v <= 1;
}

std::vector<MenuRect> Game::menuRects(int count) const {
    float s = screenH / 720.0f;
    float h = (mode == M_GRAPHICS ? 33.0f : optionPage() || mode == M_JOURNAL ? 36.0f : (mode == M_CONTROLS || mode == M_DIALOG ? 40.0f : 46.0f)) * s;
    float w = (mode == M_DIALOG ? 660.0f : 520.0f) * s;
    float y = (screenH - count * h) * 0.5f + 28.0f * s;
    if (mode == M_DIALOG) y = screenH - 236.0f * s - count * h;
    if (mode == M_TITLE) y = screenH * 0.52f;
    if (mode == M_CONTROLS) y = screenH - 92.0f * s;
    if (mode == M_TECHNIQUES) y = screenH - 70.0f * s;
    if (mode == M_LANTERN || mode == M_LEVELUP || mode == M_TRAVEL) y = screenH * 0.36f;
    float x = (screenW - w) * 0.5f;
    if (mode == M_TRAVEL) {   // dodici lumini: righe basse, di fianco alla carta
        w = 320.0f * s;
        h = 36.0f * s;
        x = mapRect().x - 336.0f * s;
        y = 128.0f * s;
    }
    std::vector<MenuRect> r;
    for (int i = 0; i < count; i++) r.push_back({x, y + i * h, w, h});
    return r;
}

void Game::updateMenu(const GameInput& in) {
    std::vector<std::string> items = menuItems();
    int n = (int)items.size();
    if (n == 0) return;
    if (menuSel >= n) menuSel = n - 1;
    if (in.up || in.down) {
        menuSel = (menuSel + (in.up ? n - 1 : 1)) % n;
        confirmNew = false;
        audio::play(SFX_UI_MOVE);
    }
    std::vector<MenuRect> rects = menuRects(n);
    int hover = -1;
    for (int i = 0; i < n; i++) {
        const MenuRect& r = rects[i];
        if (in.mouseX >= r.x && in.mouseX < r.x + r.w && in.mouseY >= r.y && in.mouseY < r.y + r.h) hover = i;
    }
    if (mode == M_TRAVEL) {   // si puo scegliere il lumino anche sulla carta
        const float reach = 15.0f * screenH / 720.0f;
        for (int k = 0, row = 0; k < (int)world.lanterns.size(); k++) {
            if (!(lanternMask & (1u << k))) continue;
            float x, y;
            if (mapPoint(world.lanterns[k].pos, x, y) && std::fabs(in.mouseX - x) < reach && std::fabs(in.mouseY - y) < reach) hover = row;
            row++;
        }
    }
    if (in.mouseMoved && hover >= 0 && hover != menuSel) {
        menuSel = hover;
        confirmNew = false;
        audio::play(SFX_UI_MOVE);
    }
    if (optionPage() && (in.left || in.right) && menuSel < n - 1) menuAdjust(menuSel, in.left ? -1 : 1);
    if (mode == M_TITLE && (in.left || in.right) && menuSel == (hasSave() ? 2 : 1)) {
        cycleDifficulty(in.left ? -1 : 1);
        saveSettings();
        audio::play(SFX_UI_MOVE);
    }

    if (in.confirm) {
        menuActivate(menuSel);
    } else if (in.click && hover >= 0) {
        menuSel = hover;
        if (optionPage() && hover < n - 1 && !(mode == M_OPTIONS && hover == 1)) menuAdjust(hover, in.mouseX < screenW / 2 ? -1 : 1);
        else menuActivate(hover);
    } else if (in.back || in.pause) {
        menuBack();
    }
}

void Game::menuAdjust(int i, int dir) {
    GraphicsSettings& g = settings.gfx;
    auto step = [dir](int v, int lo, int hi) { return std::max(lo, std::min(hi, v + dir)); };
    if (mode == M_GRAPHICS) {
        switch (i) {
        case 0: g.shadows = (g.shadows + dir + 4) % 4; break;
        case 1: g.textures = !g.textures; break;
        case 2: g.parallax = !g.parallax; break;
        case 3: g.ssao = !g.ssao; break;
        case 4: g.ssr = !g.ssr; break;
        case 5: g.volumetric = !g.volumetric; break;
        case 6: g.fog = !g.fog; break;
        case 7: g.grass = (g.grass + dir + 3) % 3; break;
        case 8: {   // Temporale -> FXAA -> No
            int aa = g.taa ? 0 : (g.fxaa ? 1 : 2);
            aa = (aa + dir + 3) % 3;
            g.taa = aa == 0;
            g.fxaa = aa != 2;
            break;
        }
        case 9: g.bloom = !g.bloom; break;
        case 10: g.vignette = !g.vignette; break;
        case 11: g.dynamicLights = !g.dynamicLights; break;
        case 12: g.sculpted = !g.sculpted; break;
        case 13: g.motion = !g.motion; break;
        case 14: g.wear = !g.wear; break;
        case 15: g.rooms = !g.rooms; break;
        case 16: g.foliage = !g.foliage; break;
        default: return;
        }
    } else {
        switch (i) {
        case 0: {
            int q = qualityPreset(g);
            applyPreset(g, q < 0 ? 2 : (q + dir + 4) % 4);
            break;
        }
        case 2: g.renderScale += dir * 25; if (g.renderScale > 150) g.renderScale = 50; if (g.renderScale < 50) g.renderScale = 150; break;
        case 3: g.vsync = !g.vsync; break;
        case 4: g.fullscreen = !g.fullscreen; break;
        case 5: settings.master = step(settings.master, 0, 10); break;
        case 6: settings.music = step(settings.music, 0, 10); break;
        case 7: settings.sfx = step(settings.sfx, 0, 10); break;
        case 8: settings.sensitivity = step(settings.sensitivity, 1, 10); break;
        case 9: settings.invertY = !settings.invertY; break;
        case 10: cycleDifficulty(dir); break;
        case 11: g.cartoon = !g.cartoon; break;
        default: return;
        }
    }
    audio::play(SFX_UI_MOVE);
}
void Game::menuActivate(int i) {
    int n = (int)menuItems().size();
    audio::play(SFX_UI_OK);
    switch (mode) {
    case M_TITLE: {
        bool save = hasSave();
        if (save && i == 0) { continueGame(); return; }
        int k = i - (save ? 1 : 0);
        if (k == 0) {
            if (save && !confirmNew) confirmNew = true;
            else newGame();
        } else if (k == 1) {
            cycleDifficulty(1);
            saveSettings();
        } else if (k == 2) {
            returnMode = M_TITLE;
            openMode(M_OPTIONS);
        } else if (k == 3) {
            returnMode = M_TITLE;
            openMode(M_CONTROLS);
        } else {
            quit = true;
        }
        break;
    }
    case M_PAUSE:
        if (memory && i == 1) { endMemory(); return; }
        if (memory && i > 1) i--;
        if (i == 0) { mode = M_PLAY; captureRequested = true; }
        else if (i == 1) openMode(M_JOURNAL);
        else if (i == 2) { returnMode = M_PAUSE; openMode(M_OPTIONS); }
        else if (i == 3) { returnMode = M_PAUSE; openMode(M_CONTROLS); }
        else if (i == 4) { saveGame(); toTitle(); }
        else { saveGame(); quit = true; }
        break;
    case M_JOURNAL: {
        int seen = 0;
        for (int k = 0; k < NT_COUNT; k++)
            if (story.hasNote(k) && seen++ == i) {
                openNote = k;
                noteReturn = M_JOURNAL;
                openMode(M_NOTE);
                return;
            }
        menuBack();
        break;
    }
    case M_OPTIONS:
        if (i == n - 1) menuBack();
        else if (i == 1) openMode(M_GRAPHICS);
        else menuAdjust(i, 1);
        break;
    case M_GRAPHICS:
        if (i == n - 1) menuBack();
        else menuAdjust(i, 1);
        break;
    case M_CONTROLS:
        if (i == 0) openMode(M_TECHNIQUES);
        else menuBack();
        break;
    case M_TECHNIQUES:
        menuBack();
        break;
    case M_LANTERN:
        if (i == 0) openMode(M_LEVELUP);
        else if (i == 1) openMode(M_TRAVEL);
        else menuBack();
        break;
    case M_LEVELUP: {
        if (i == 3) { menuBack(); break; }
        int cost = levelCost();
        if (echoes < cost) {
            showToast("Echi insufficienti");
            break;
        }
        echoes -= cost;
        (i == 0 ? vigor : i == 1 ? endurance : strength)++;
        refreshStats(true);
        audio::play(SFX_LEVELUP);
        saveGame();
        break;
    }
    case M_TRAVEL: {
        int seen = 0;
        for (int k = 0; k < (int)world.lanterns.size(); k++)
            if ((lanternMask & (1u << k)) && seen++ == i) {
                restAt(k);
                fade = 1;
                region = regionAt(actors[0].pos);
                return;
            }
        menuBack();
        break;
    }
    default:
        break;
    }
}

void Game::menuBack() {
    switch (mode) {
    case M_PAUSE:
        mode = M_PLAY;
        captureRequested = true;
        break;
    case M_OPTIONS:
    case M_CONTROLS:
        saveSettings();
        openMode(returnMode);
        break;
    case M_GRAPHICS:
        saveSettings();
        openMode(M_OPTIONS);
        break;
    case M_JOURNAL:
        openMode(M_PAUSE);
        break;
    case M_TECHNIQUES:
        openMode(M_CONTROLS);
        break;
    case M_LANTERN:
        mode = M_PLAY;
        actors[0].state = ST_IDLE;
        actors[0].t = 0;
        captureRequested = true;
        break;
    case M_LEVELUP:
    case M_TRAVEL:
        openMode(M_LANTERN);
        break;
    case M_TITLE:
        confirmNew = false;
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------- Camera

bool Game::closeUp(Camera& c) const {
    const int last = (int)dialog.lines.size() - 1;
    if (dialogLine < 0 || dialogLine > last || (dialogLine >= last && !dialog.options.empty())) return false;
    const DialogLine& line = dialog.lines[dialogLine];
    // La prima battuta comincia larga, per far vedere dove si e; poi si stringe sul viso.
    if (!line.who[0] || (dialogLine == 0 && dialogTime < 1.1f)) return false;
    const HeadSpot* speaker = nullptr;
    for (const HeadSpot& h : cosmetics.heads)
        if (speakerIs(line.who, h.kind, h.index) && distXZ(h.feet, actors[0].pos) < 9.0f) speaker = &h;
    if (!speaker) return false;
    const HeadSpot* listener = nullptr;
    float nearest = 1e9f;
    for (const HeadSpot& h : cosmetics.heads) {
        const float d = speaker->index == 0 ? distXZ(h.feet, dialogTarget) : (h.index == 0 ? 0.0f : 1e9f);
        if (&h != speaker && d < nearest) listener = &h, nearest = d;
    }
    const Vec3 face = speaker->face;
    const float facing = yawOf(Vec3(speaker->ahead.x, 0, speaker->ahead.z));
    float towards = facing;
    if (listener && distXZ(listener->feet, speaker->feet) < 6.0f) {
        const float other = yawOf(Vec3(listener->feet.x - speaker->feet.x, 0, listener->feet.z - speaker->feet.z));
        float turn = other - facing;
        while (turn > PI) turn -= TAU;
        while (turn < -PI) turn += TAU;
        if (std::fabs(turn) < 1.7f) towards = other;   // se guarda altrove, meglio riprenderlo di faccia
    }
    // Di tre quarti, dal lato della ripresa larga; se li c'e un muro, dall'altro.
    Vec3 best;
    float score = -1e9f;
    // Gli angoli larghi (oltre 0.5) servono solo se gli altri sono coperti da qualcuno.
    for (float side : {0.45f, -0.45f, 0.2f, -0.2f, 0.95f, -0.95f, 1.3f, -1.3f}) {
        // Se ha il capo chino si scende, per guardarlo in faccia da sotto.
        Vec3 eye = face + yawDir(towards + side) * 1.1f + Vec3(0, clampf(speaker->ahead.y * 0.9f + 0.03f, -0.5f, 0.15f), 0);
        eye.y = maxf(eye.y, world.ground(eye.x, eye.z) + 0.25f);
        if (world.solidAt(eye, 0.12f, true) || !world.clearLine(P2(face), P2(eye))) continue;
        float value = std::fabs(side) > 0.5f ? -50.0f - std::fabs(side) : -length(eye - dialogEye) + std::fabs(side);
        // Nessuno davanti all'obiettivo: chi ascolta, se e vicino, sta fra la camera e il viso.
        for (const HeadSpot& h : cosmetics.heads)
            if (&h != speaker && h.face.y > face.y - 0.35f && segDist(P2(h.feet), P2(face), P2(eye)) < 0.6f) value -= 100.0f;
        if (value > score) score = value, best = eye;
    }
    if (score <= -1e9f) return false;
    c.eye = best;
    c.target = face + Vec3(0, -0.11f, 0);
    c.fovY = 40.0f * DEG;
    return true;
}

Camera Game::makeCamera(float alpha, float dt) {
    Camera c;
    if (photoCam) {
        c.eye = photoEye;
        c.target = photoTarget;
        return c;
    }
    if (titleBackdrop()) {
        Vec3 center = world.lanterns[0].pos + Vec3(0, 1.3f, -0.8f);
        if (titleYaw > 100.0f) {   // il lato da cui, per tutta l'oscillazione, si vedono lumino e Vegliante
            float best = -1e9f;
            for (int i = -12; i <= 12; i++) {
                const float base = PI + 0.55f + i * 0.26f;
                float value = -std::fabs(i * 0.26f) * 3.0f;
                for (float swing : {-0.45f, 0.0f, 0.45f}) {
                    const Vec3 eye = center + yawDir(base + swing) * 5.6f + Vec3(0, 0.9f, 0);
                    const bool clear_ = world.openEye(eye) && world.sees(eye, center + Vec3(0, 0.6f, 0)) &&
                                        world.sees(eye, actors[0].pos + Vec3(0, 1.0f, 0));
                    value += (clear_ ? 0.0f : -100.0f) + minf(world.openBehind(eye, center), 16.0f);
                }
                if (value > best) best = value, titleYaw = base;
            }
        }
        float a = titleYaw + std::sin(time * 0.11f) * 0.45f;
        c.eye = center + Vec3(std::sin(a) * 5.6f, 0.9f, std::cos(a) * 5.6f);
        // La lanterna resta a destra del menu.
        c.target = center + Vec3(0, 0.45f, 0) - yawRight(yawOf(center - c.eye)) * 3.4f;
        return c;
    }
    if (mode == M_INTRO) {
        const IntroShot& s = introShots()[introShot];
        const float k = smooth01(introTime / s.duration);
        if (s.anchor == INTRO_LAB) {
            // Si riprendono i due (o la macchina) dal lato aperto; la camera si avvicina o si allontana lungo la stessa retta.
            const Vec3 elia = world.labElia + Vec3(0, 1.55f, 0), ghelardi = world.labGhelardi + Vec3(0, 1.55f, 0);
            const float open_ = yawOf(world.labSide);
            Vec3 target = ghelardi - Vec3(0, 0.3f, 0);
            std::vector<Vec3> who = {ghelardi, ghelardi - Vec3(0, 0.45f, 0)};
            float yaw = open_ + 0.35f, dist = 2.6f, near_ = 1.12f, far_ = 0.9f, high = 0.3f, rise = 0.0f;
            if (introShot == 3) {   // la domanda: tutti e due
                target = (elia + ghelardi) * 0.5f - Vec3(0, 0.35f, 0);
                who = {elia, ghelardi, elia - Vec3(0, 0.45f, 0), ghelardi - Vec3(0, 0.45f, 0)};
                yaw = open_, dist = 3.7f;
            } else if (introShot == 4) {   // il volto di Elia
                target = elia - Vec3(0, 0.08f, 0);
                who = {elia};
                yaw = open_ - 0.2f, dist = 1.55f, high = 0.08f;
            } else if (introShot >= kIntroBlast) {   // l'esplosione: ci si allontana
                target = world.wreck + Vec3(0, 1.7f, 0);
                who = {target, elia, ghelardi};
                yaw = open_ + 0.45f, dist = 8.0f, near_ = 0.85f, far_ = 1.35f, high = 1.2f, rise = 2.4f;
            }
            if (labShot != introShot) {
                labShot = introShot;
                const Vec3 eye = world.frameShot(target, who, yaw, dist, high, {});
                labEyeDir = eye - target - Vec3(0, high, 0);
                labTarget = target;
            }
            c.target = labTarget;
            c.eye = labTarget + labEyeDir * lerpf(near_, far_, k) + Vec3(0, high + rise * k, 0);
            if (!world.openEye(c.eye)) c.eye = labTarget + labEyeDir + Vec3(0, high + rise * k, 0);
        } else if (s.anchor == INTRO_ELIA) {
            // Il risveglio di profilo: Elia a terra e Galileo accanto, nessuno dei due davanti all'altro.
            if (labShot != introShot) {
                const Vec3 me = actors[0].pos, him = world.galileoSpot[0];
                const std::vector<Vec3> who = {me + Vec3(0, 1.0f, 0), me + Vec3(0, 0.35f, 0), him + Vec3(0, 1.65f, 0), him + Vec3(0, 0.8f, 0)};
                labShot = introShot;
                labTarget = (me + him) * 0.5f + Vec3(0, 0.8f, 0);
                const Vec3 eye = world.frameShot(labTarget, who, yawOf(yawRight(yawOf(him - me))), 4.0f, 0.55f, {});
                labEyeDir = eye - labTarget - Vec3(0, 0.55f, 0);
            }
            c.target = labTarget;
            c.eye = labTarget + labEyeDir * lerpf(0.92f, 1.12f, k) + Vec3(0, 0.55f + 0.35f * k, 0);
            if (!world.openEye(c.eye)) c.eye = labTarget + labEyeDir + Vec3(0, 0.55f, 0);
        } else {
            const Vec3 base = s.anchor == INTRO_TOWER ? world.towerBase : Vec3();
            c.eye = base + lerp3(s.eyeA, s.eyeB, k);
            c.target = base + lerp3(s.targetA, s.targetB, k);
        }
        if (shake > 0) {
            const float a = shake * shake * 0.6f;
            c.eye += Vec3(std::sin(time * 71.0f) * a, std::sin(time * 93.0f) * a, std::sin(time * 57.0f) * a);
        }
        return c;
    }
    if (memory == MEM_FALL && fallTime >= kFallCut) {   // dal fiume: lei sul bordo, lui con il naso in aria
        const Vec3 side = yawRight(yawOf(memoryRiver)) * fallSide;
        c.eye = fallLedge + memoryRiver * 3.4f + side * 2.3f;
        c.eye.y = fallLedge.y + 0.9f;
        const float u = smooth01((fallTime - kFallSlip - 0.15f) / 0.9f);
        Vec3 low = fallLedge + memoryRiver * 1.5f;
        low.y = -2.7f;
        c.target = lerp3(fallLedge + Vec3(0, 0.45f, 0) - memoryRiver * 0.3f, low, u);
        return c;
    }
    if ((mode == M_DIALOG || (mode == M_NOTE && noteReturn == M_PLAY)) && dialogCam && mode == M_DIALOG) {
        c.eye = dialogEye;
        c.eye.y = maxf(c.eye.y, world.ground(c.eye.x, c.eye.z) + 0.4f);
        c.target = dialogTarget;
        Camera near_ = c;
        if (closeUp(near_)) return near_;
        return c;
    }
    if (mode == M_ENDING) {
        // La camera sale davanti alla Torre, guardandola da sud.
        float k = smooth01(endTime / 16.0f);
        const Vec3 base = world.towerBase;
        c.eye = base + Vec3(std::sin(endTime * 0.1f) * 6.0f - 30.0f, lerpf(3.0f, 26.0f, k), lerpf(-46.0f, -76.0f, k));
        c.target = base + Vec3(0, lerpf(20.0f, 27.0f, k), 0);
        return c;
    }
    const Actor& p = actors[0];
    Vec3 pivot = lerp3(p.prevPos, p.pos, alpha) + Vec3(0, p.crouching ? 1.3f : 1.62f, 0);
    if (length(pivot - camPivot) > 6.0f) camPivot = pivot;
    else camPivot = lerp3(camPivot, pivot, dampf(18.0f, dt));
    float want = activeBoss >= 0 ? 6.8f : (p.state == ST_REST ? 4.2f : 4.8f);
    Vec3 dir(std::sin(camYaw) * std::cos(camPitch), -std::sin(camPitch), std::cos(camYaw) * std::cos(camPitch));
    float allowed = want;
    for (float s = 0.4f; s <= want; s += 0.2f) {
        Vec3 q = camPivot - dir * s;
        if (world.solidAt(q, 0.3f, true) || q.y < world.ground(q.x, q.z) + 0.3f) {
            allowed = maxf(0.6f, s - 0.3f);
            break;
        }
    }
    camDist = allowed < camDist ? allowed : lerpf(camDist, allowed, dampf(3.5f, dt));
    c.eye = camPivot - dir * camDist;
    c.eye.y = maxf(c.eye.y, world.ground(c.eye.x, c.eye.z) + 0.3f);
    c.target = camPivot + dir * 3.0f;
    if (lockTarget >= 0) {
        const Actor& t = actors[lockTarget];
        Vec3 tp = lerp3(t.prevPos, t.pos, alpha) + Vec3(0, t.height() * 0.55f, 0);
        c.target = lerp3(c.target, tp, 0.4f);
    }
    if (shake > 0) {
        float k = shake * shake * 0.35f;
        Vec3 off(std::sin(time * 71.0f) * k, std::sin(time * 93.0f + 1.7f) * k, std::sin(time * 57.0f + 0.6f) * k);
        c.eye += off;
        c.target += off * 0.6f;
    }
    return c;
}

// ---------------------------------------------------------------- Salvataggi

static bool writeAtomic(const std::wstring& path, const std::string& text) {
    std::wstring tmp = path + L".tmp";
    FILE* f = _wfopen(tmp.c_str(), L"wb");
    if (!f) return false;
    bool ok = fwrite(text.data(), 1, text.size(), f) == text.size();
    ok &= fclose(f) == 0;
    return ok && MoveFileExW(tmp.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING) != 0;
}
// Coppie chiave=valore, una per riga.
static std::vector<std::pair<std::string, std::string>> readPairs(const std::wstring& path) {
    std::vector<std::pair<std::string, std::string>> out;
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return out;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        out.push_back({line, eq + 1});
    }
    fclose(f);
    return out;
}

// La citta vera ha il suo file: quelli delle versioni precedenti (save.txt, save_pisa.txt) restano intatti.
static const wchar_t* kSaveName = L"\\save_citta.txt";

bool Game::hasSave() const {
    return persist && GetFileAttributesW((saveDir + kSaveName).c_str()) != INVALID_FILE_ATTRIBUTES;
}

void Game::saveGame() {
    if (!persist) return;
    char buf[1024];
    snprintf(buf, sizeof(buf),
             "version=4\nechoes=%d\nvigor=%d\nendurance=%d\nstrength=%d\nboss0=%d\nboss1=%d\nboss2=%d\nboss3=%d\nboss4=%d\nlanterns=%u\n"
             "lantern=%d\ndrop=%d\ndropx=%.3f\ndropy=%.3f\ndropz=%.3f\ndropamount=%d\ndeaths=%d\ntime=%.1f\nfinished=%d\n"
             "kinzica=%d\ncount=%d\ngalileo=%d\nending=%d\nnotes=%u\nseen=%u\nada=%d\nmarta=%d\nbruno=%d\npromise=%d\nlumini=%u\nradio=%llu\n",
             echoes, vigor, endurance, strength, bossDead[0], bossDead[1], bossDead[2], bossDead[3], bossDead[4], lanternMask, curLantern, dropActive,
             dropPos.x, dropPos.y, dropPos.z, dropAmount, deaths, playTime, finished, story.kinzica, story.count,
             story.galileo, story.ending, story.notes, story.seen, story.ada, story.marta, story.bruno, story.promise, story.lumini,
             (unsigned long long)story.radio);
    if (!writeAtomic(saveDir + kSaveName, buf)) logf("Salvataggio fallito");
}

bool Game::loadGame() {
    auto kv = readPairs(saveDir + kSaveName);
    if (kv.empty()) return false;
    story = StoryState();
    for (const auto& e : kv) {
        const std::string& k = e.first;
        int v = atoi(e.second.c_str());
        float f = (float)atof(e.second.c_str());
        if (k == "echoes") echoes = std::max(0, v);
        else if (k == "vigor") vigor = std::max(10, v);
        else if (k == "endurance") endurance = std::max(10, v);
        else if (k == "strength") strength = std::max(10, v);
        else if (k == "boss0") bossDead[0] = v != 0;
        else if (k == "boss1") bossDead[1] = v != 0;
        else if (k == "boss2") bossDead[2] = v != 0;
        else if (k == "boss3") bossDead[3] = v != 0;
        else if (k == "boss4") bossDead[4] = v != 0;
        else if (k == "lanterns") lanternMask = (uint32_t)v | 1u;
        else if (k == "lantern") curLantern = std::max(0, std::min(v, (int)world.lanterns.size() - 1));
        else if (k == "drop") dropActive = v != 0;
        else if (k == "dropx") dropPos.x = f;
        else if (k == "dropy") dropPos.y = f;
        else if (k == "dropz") dropPos.z = f;
        else if (k == "dropamount") dropAmount = v;
        else if (k == "deaths") deaths = v;
        else if (k == "time") playTime = atof(e.second.c_str());
        else if (k == "finished") finished = v != 0;
        else if (k == "kinzica") story.kinzica = std::max(0, std::min(v, (int)KZ_LEFT));
        else if (k == "count") story.count = std::max(0, std::min(v, (int)CT_HUNGER));
        else if (k == "galileo") story.galileo = std::max(0, std::min(v, (int)GL_SNUFF));
        else if (k == "ending") story.ending = std::max(0, std::min(v, (int)END_GIFT));
        else if (k == "notes") story.notes = (uint32_t)strtoul(e.second.c_str(), nullptr, 10);
        else if (k == "seen") story.seen = (uint32_t)strtoul(e.second.c_str(), nullptr, 10);
        else if (k == "ada") story.ada = std::max(0, std::min(v, (int)AD_LIE));
        else if (k == "marta") story.marta = std::max(0, std::min(v, (int)MA_LET_GO));
        else if (k == "bruno") story.bruno = std::max(0, std::min(v, (int)BR_DONE));
        else if (k == "promise") story.promise = std::max(0, std::min(v, 2));
        else if (k == "lumini") story.lumini = (uint32_t)strtoul(e.second.c_str(), nullptr, 10) & 15u;
        else if (k == "radio") story.radio = strtoull(e.second.c_str(), nullptr, 10);
    }
    // Una partita cominciata prima che esistesse il prologo non riparte dal 2019.
    if (story.hasSeen(SEEN_AWAKE)) story.markSeen(SEEN_PROLOGUE);
    return true;
}

void Game::saveSettings() {
    if (!persist) return;
    const GraphicsSettings& g = settings.gfx;
    char buf[1024];
    snprintf(buf, sizeof(buf),
             "shadows=%d\ntextures=%d\nparallax=%d\nssao=%d\nssr=%d\nvolumetric=%d\ntaa=%d\nfxaa=%d\nfog=%d\ngrass=%d\n"
             "bloom=%d\nvignette=%d\nlights=%d\nscale=%d\nvsync=%d\nfullscreen=%d\nmaster=%d\nmusic=%d\nsfx=%d\n"
             "sensitivity=%d\ninverty=%d\nsculpted=%d\nwear=%d\nrooms=%d\nfoliage=%d\ndifficulty=%d\ncartoon=%d\nmotion=%d\n",
             g.shadows, g.textures, g.parallax, g.ssao, g.ssr, g.volumetric, g.taa, g.fxaa, g.fog, g.grass, g.bloom, g.vignette,
             g.dynamicLights, g.renderScale, g.vsync, g.fullscreen, settings.master, settings.music, settings.sfx,
             settings.sensitivity, settings.invertY, g.sculpted, g.wear, g.rooms, g.foliage, settings.difficulty, g.cartoon, g.motion);
    writeAtomic(saveDir + L"\\settings.txt", buf);
}

void Game::loadSettings() {
    GraphicsSettings& g = settings.gfx;
    for (const auto& e : readPairs(saveDir + L"\\settings.txt")) {
        const std::string& k = e.first;
        int v = atoi(e.second.c_str());
        auto range = [v](int lo, int hi) { return std::max(lo, std::min(hi, v)); };
        if (k == "shadows") g.shadows = range(0, 3);
        else if (k == "bloom") g.bloom = v != 0;
        else if (k == "ssao") g.ssao = v != 0;
        else if (k == "fxaa") g.fxaa = v != 0;
        else if (k == "fog") g.fog = v != 0;
        else if (k == "textures") g.textures = v != 0;
        else if (k == "parallax") g.parallax = v != 0;
        else if (k == "ssr") g.ssr = v != 0;
        else if (k == "volumetric") g.volumetric = v != 0;
        else if (k == "taa") g.taa = v != 0;
        else if (k == "grass") g.grass = range(0, 2);
        else if (k == "vignette") g.vignette = v != 0;
        else if (k == "lights") g.dynamicLights = v != 0;
        else if (k == "sculpted") g.sculpted = v != 0;
        else if (k == "motion") g.motion = v != 0;
        else if (k == "wear") g.wear = v != 0;
        else if (k == "rooms") g.rooms = v != 0;
        else if (k == "foliage") g.foliage = v != 0;
        else if (k == "cartoon") g.cartoon = v != 0;
        else if (k == "scale") g.renderScale = range(50, 150);
        else if (k == "vsync") g.vsync = v != 0;
        else if (k == "fullscreen") g.fullscreen = v != 0;
        else if (k == "master") settings.master = range(0, 10);
        else if (k == "music") settings.music = range(0, 10);
        else if (k == "sfx") settings.sfx = range(0, 10);
        else if (k == "sensitivity") settings.sensitivity = range(1, 10);
        else if (k == "inverty") settings.invertY = v != 0;
        else if (k == "difficulty") settings.difficulty = range(0, kDifficulties - 1);
    }
}
