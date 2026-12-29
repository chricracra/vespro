// Verifica automatica.
//   Vespro.exe --test <cartella>   simula il gioco senza grafica, pilotandolo con gli stessi input del giocatore
//   Vespro.exe --shots <cartella>  salva schermate delle scene principali
#include <cstdarg>
#include <functional>
#include <string>
#include "game/input_map.h"
#include "game/closure.h"
#include "game/scene.h"
#include "platform/window.h"

namespace {

struct Report {
    FILE* f = nullptr;
    int failures = 0;
    void line(const char* fmt, ...) {
        va_list ap;
        va_start(ap, fmt);
        vfprintf(f, fmt, ap);
        va_end(ap);
        fputc('\n', f);
        fflush(f);
    }
    bool check(bool ok, const char* what) {
        line("[%s] %s", ok ? " OK " : "FAIL", what);
        if (!ok) failures++;
        return ok;
    }
};

struct Bot {
    Game& g;
    GameInput in;
    int ticks = 0;
    int memoryTicks = 0;      // quanto durano i ricordi giocati
    size_t read = 0;          // caratteri di dialogo passati sotto gli occhi
    long readLine = -1;
    Report* trace = nullptr;
    std::function<void()> each;   // chiamata a ogni passo di un ricordo (le fotografie)
    void tally() {
        if (g.mode != M_DIALOG || g.dialogLine >= (int)g.dialog.lines.size()) return;
        const long key = g.dialog.id * 100 + g.dialogLine;
        if (key != readLine) {
            readLine = key;
            read += strlen(g.dialog.lines[g.dialogLine].text);
        }
    }
    void step(int n = 1) {
        for (int i = 0; i < n; i++) {
            g.update(in, kStep);
            in.clearEdges();
            ticks++;
        }
    }
    void idle(float seconds) {
        in = GameInput();
        step((int)(seconds / kStep));
    }
    // Sfoglia intro, pagine e battute senza scelte; si ferma davanti a una scelta.
    void skipTalk() {
        const bool remembering = g.memory != 0;
        for (int i = 0; i < 80; i++) {
            if (remembering && !g.memory) return;   // il ricordo e finito: cio che segue si guarda da fuori
            const bool plain = g.mode == M_INTRO || g.mode == M_NOTE || (g.mode == M_DIALOG && g.dialog.options.empty()) ||
                               (g.mode == M_DIALOG && g.dialogLine < (int)g.dialog.lines.size() - 1);
            tally();
            if (!plain) return;
            idle(0.2f);
            if (g.mode == M_INTRO) in.back = true;
            else in.confirm = true;
            step();
            in = GameInput();
        }
    }
    // Risponde a una scelta aperta.
    bool choose(int option) {
        skipTalk();
        if (g.mode != M_DIALOG || option >= (int)g.dialog.options.size()) return false;
        idle(0.5f);
        for (int i = 0; i < 8 && g.menuSel != option; i++) {
            in.down = true;
            step();
            in = GameInput();
        }
        in.confirm = true;
        step();
        in = GameInput();
        return true;
    }
    void newGame() {
        g.newGame();
        if (g.memory) g.endMemory();   // il prologo si prova a parte, nella partita intera
        skipTalk();
    }
    // Gioca un ricordo del 2019 fino in fondo: va da Nina, le da la mano, preme E quando serve.
    bool playMemory(bool hold = true, float limit = 300) {
        const int start = ticks;
        std::vector<P2> way;
        for (int t = 0; t < (int)(limit / kStep) && g.memory; t++) {
            if (each) each();
            if (g.mode == M_DIALOG) {
                skipTalk();
                if (g.mode == M_DIALOG && !g.dialog.options.empty()) choose(0);
                continue;
            }
            if (g.mode != M_PLAY) break;
            in = GameInput();
            Vec3 spot;
            bool hand = false, press = false;
            if (!g.memorySpot(spot, hand, press)) {   // la caduta: non resta che stringere
                in.block = hold;
                step();
                continue;
            }
            const Vec3 me = g.player().pos, her = g.nina.pos;
            const float apart = distXZ(me, her);
            Vec3 goal = spot;
            if (apart > (hand ? 1.6f : 7.0f)) goal = her;
            if (distXZ(me, goal) > (goal.x == her.x && goal.z == her.z ? 1.0f : 1.2f)) {
                if (t % 30 == 0 || way.empty()) way = g.world.map.path(P2(me), P2(goal));
                size_t k = 0;
                while (k + 1 < way.size() && (distXZ(me, way[k].at(0)) < 0.9f || wide(me, way[k + 1].at(0)))) k++;
                Vec3 to = (wide(me, goal) ? goal : way[k].at(0)) - me;
                to.y = 0;
                g.camYaw = yawOf(to);
                in.moveY = 1;
            }
            in.block = hand && hold;
            in.interact = press && distXZ(me, spot) < 2.4f && t % 20 == 0;
            step();
        }
        memoryTicks += ticks - start;
        if (g.memory && trace) {
            Vec3 spot;
            bool hand = false, press = false;
            g.memorySpot(spot, hand, press);
            trace->line("       ricordo %d fermo alla tappa %d: Elia (%.1f, %.1f) Nina (%.1f, %.1f) meta (%.1f, %.1f) mode %d dialogo %d", g.memory, g.memoryBeat,
                        g.player().pos.x, g.player().pos.z, g.nina.pos.x, g.nina.pos.z, spot.x, spot.z, (int)g.mode, g.mode == M_DIALOG ? g.dialog.id : -1);
        }
        in = GameInput();
        return !g.memory;
    }
    // Fra i due punti passa un corpo, non solo lo sguardo.
    bool wide(const Vec3& a, const Vec3& b) const {
        const P2 from(a), to(b);
        const P2 d = norm2(to - from), side(d.z * 0.55f, -d.x * 0.55f);
        return g.world.clearLine(from, to) && g.world.clearLine(from + side, to + side) && g.world.clearLine(from - side, to - side);
    }
    // Cammina fino alla meta seguendo le strade, con le collisioni vere. Falso se resta incastrato.
    // Durante il viaggio, davanti al Conte si prende tempo (ultima voce) e Galileo si ascolta.
    bool travel(const Vec3& goal, float tol, float timeout) {
        std::vector<P2> way = g.world.map.path(P2(g.player().pos), P2(goal));
        size_t i = 0;
        in = GameInput();
        Vec3 last = g.player().pos;
        int stuck = 0;
        float side = 1;
        for (int t = 0; t < (int)(timeout / kStep); t++) {
            if (g.memory) {   // lungo la strada puo tornare un ricordo
                if (!playMemory()) return false;
                way = g.world.map.path(P2(g.player().pos), P2(goal));
                i = 0;
                continue;
            }
            if (g.mode == M_DIALOG || g.mode == M_NOTE) {
                skipTalk();
                if (g.mode == M_DIALOG && g.dialog.id == DLG_COUNT) choose(2);
                else if (g.mode == M_DIALOG && (g.dialog.id == DLG_CONFESS || g.dialog.id == DLG_MARTA)) choose(0);
                skipTalk();
                in = GameInput();
            }
            if (g.mode != M_PLAY || !g.player().alive()) return false;
            const Vec3 pos = g.player().pos;
            if (distXZ(pos, goal) < tol) {
                idle(0.1f);
                return true;
            }
            // Un guardiano sbarra la strada: lo si affronta.
            if (g.activeBoss >= 0 && !g.world.arenas[g.activeBoss].contains(goal, 0.0f)) {
                if (!fight(g.bossActor[g.activeBoss], 400)) return false;
                way = g.world.map.path(P2(g.player().pos), P2(goal));
                i = 0;
                continue;
            }
            while (i < way.size() && distXZ(pos, way[i].at(0)) < 0.9f) i++;
            // Si tagliano gli angoli solo quando davanti e sgombro.
            while (i + 1 < way.size() && distXZ(pos, way[i + 1].at(0)) < 14.0f && wide(pos, way[i + 1].at(0))) i++;
            Vec3 to = (i < way.size() ? way[i].at(0) : goal) - pos;
            to.y = 0;
            // Se la meta si vede ed e vicina si va dritti, come farebbe chiunque.
            if (distXZ(pos, goal) < 30.0f && wide(pos, goal)) {
                to = goal - pos;
                to.y = 0;
            }
            g.camYaw = yawOf(to);
            in = GameInput();
            in.moveY = 1;
            in.sprint = g.stamina > 20;
            if (t % 90 == 89) {
                if (distXZ(last, pos) < 0.7f) {
                    stuck++;
                    in.moveX = side;
                    in.moveY = 0;
                    in.dodge = stuck % 2 == 0;
                    step(40);
                    side = -side;
                    if (stuck % 4 == 0) {
                        way = g.world.map.path(P2(g.player().pos), P2(goal));
                        i = 0;
                    }
                    if (stuck > 12) return false;
                    in = GameInput();
                } else {
                    stuck = 0;
                }
                last = g.player().pos;
            }
            step();
        }
        return false;
    }
    // Aggancia e colpisce finché il bersaglio muore.
    bool fight(int target, float timeout) {
        in = GameInput();
        std::vector<P2> way;
        for (int i = 0; i < (int)(timeout / kStep); i++) {
            if (!g.actors[target].alive()) return true;
            skipTalk();
            if (!g.player().alive() || g.mode != M_PLAY) return false;
            const Actor& e = g.actors[target];
            float dist = distXZ(e.pos, g.player().pos);
            float reach = kindDef(e.kind).radius + 1.35f;
            in = GameInput();
            if (g.lockTarget != target) g.lockTarget = target;
            const bool seen = wide(g.player().pos, e.pos);
            if (dist > reach || !seen) {
                Vec3 goal = e.pos;
                if (!seen) {   // e dietro un muro: per le strade
                    g.lockTarget = -1;
                    if (i % 30 == 0 || way.empty()) way = g.world.map.path(P2(g.player().pos), P2(e.pos));
                    size_t k = 0;
                    while (k + 1 < way.size() && (distXZ(g.player().pos, way[k].at(0)) < 0.9f || wide(g.player().pos, way[k + 1].at(0)))) k++;
                    goal = way[k].at(0);
                }
                g.camYaw = yawOf(goal - g.player().pos);
                in.moveY = 1;
            } else if (i % 18 == 0) {
                in.light = true;
            }
            step();
        }
        return false;
    }
};

// Un prato sgombro ai Miracoli: le prove di combattimento si svolgono qui, con coordinate relative.
static Vec3 spot(const Game& g, float x, float z) {
    static Vec3 field;
    static bool found = false;
    if (!found) {
        field = g.world.openSpot({-500.0f, 750.0f}, 14.0f, 80.0f);
        found = true;
    }
    Vec3 p = field + Vec3(x, 0, z);
    p.y = g.world.ground(p.x, p.z);
    return p;
}

// Ogni colpo d'arma deve raggiungere un bersaglio fermo alla sua portata.
// La gente per strada: tanta, mai dentro un muro o in acqua, mai dove si combatte.
static void testCrowd(Report& rep, const World& w) {
    rep.line("\n== La gente per strada ==");
    int stuck = 0, fighting = 0, walkers = 0;
    for (const Person& p : w.crowd) {
        const bool sits = p.act == PA_SIT || p.act == PA_SIT_TALK;
        // Chi passeggia si controlla lungo tutto il giro; chi e seduto sta sulla sua panchina.
        const float cycle = p.act == PA_WALK ? 120.0f : 0.0f;
        walkers += p.act == PA_WALK;
        for (float t = 0; t <= cycle; t += 2.0f) {
            Vec3 at;
            float yaw, walked;
            personNow(p, t, at, yaw, walked);
            // Sotto i portici la mappa dice "casa": li contano solo i muri e le colonne.
            bool sheltered = false;
            for (const auto& axis : w.porticoes) sheltered = sheltered || segDist(P2(at), axis.first, axis.second) < 1.1f;
            if (!sits && (sheltered ? w.solidAt(at + Vec3(0, 0.5f, 0), 0.12f, false) : !w.freeAt(P2(at), 0.12f))) stuck++;
            for (int i = 0; i < kArenas; i++)
                if (w.arenas[i].contains(at, -3.0f)) fighting++;
        }
    }
    rep.line("       %zu persone, %d a passeggio", w.crowd.size(), walkers);
    rep.check(w.crowd.size() > 1500, "le strade sono piene di gente");
    rep.check(stuck == 0, "nessuno dentro un muro, un oggetto o l'Arno");
    int through = 0;
    for (const Person& walker : w.crowd) {
        if (walker.act != PA_WALK) continue;
        for (const Person& p : w.crowd)
            through += p.act != PA_WALK && p.act != PA_SIT && p.act != PA_SIT_TALK && segDist(P2(p.pos), P2(walker.pos), P2(walker.to)) < 0.45f;
    }
    rep.check(through == 0, "chi passeggia non attraversa chi sta fermo");
    rep.check(fighting == 0, "nessuno nelle arene dei guardiani");
}

// Urtando qualcuno e lui che si sposta, e senza finire in un muro.
static void testStepAside(Report& rep, Game& g) {
    g.spawnActors();
    Actor& p = g.actors[0];
    int tried = 0, moved = 0, stuck = 0;
    for (size_t i = 0; i < g.world.crowd.size() && tried < 300; i += 7) {
        Person& q = g.world.crowd[i];
        if (q.act == PA_SIT || q.act == PA_SIT_TALK || q.act == PA_WALK) continue;
        Vec3 before, after;
        float yaw, walked;
        personNow(q, g.time, before, yaw, walked);
        p.yaw = (float)i;
        p.pos = before - yawDir(p.yaw) * 0.2f;
        for (int k = 0; k < 30; k++) g.shoveCrowd();
        personNow(q, g.time, after, yaw, walked);
        tried++;
        moved += distXZ(after, before) > 0.25f;
        stuck += g.world.solidAt(after + Vec3(0, 0.5f, 0), 0.12f, false);
        q.nudge = {};
    }
    rep.line("       urtate %d persone, spostate %d", tried, moved);
    rep.check(tried > 100 && moved * 10 >= tried * 9, "chi viene urtato si fa da parte");
    rep.check(stuck == 0, "scansandosi nessuno finisce in un muro");
}

// Vie chiuse, Arno irraggiungibile, case piene: si percorre tutta la citta.
static void testClosure(Report& rep, const World& w) {
    rep.line("\n== La citta e chiusa ==");
    const ClosureResult r = checkClosure(w, L"");
    for (const std::string& s : r.report) rep.line("       %s", s.c_str());
    rep.check(r.water == 0, "l'Arno non si raggiunge da nessuna parte");
    rep.check(r.inside < 60, "nessuna casa in cui si entra");
    rep.check(r.loose == 0, "ogni muro che chiude una via e attaccato da tutti e due i capi");
    rep.check(r.crevice < 2200, "niente fessure fra due muri, se non i cortili delle strade della mappa");
    rep.check(r.unreachable.empty(), "lumini, persone, nemici e luoghi della storia si raggiungono tutti");
}

static void testReach(Report& rep) {    rep.line("\n== Portata degli attacchi (C = colpito, - = mancato) ==");
    static Game g;
    g.init(false);
    g.world.releaseGeometry();
    testCrowd(rep, g.world);
    testStepAside(rep, g);
    testClosure(rep, g.world);
    rep.line("");
    for (int kind = 0; kind < K_COUNT; kind++) {
        const KindDef& d = kindDef((Kind)kind);
        for (int k = 0; k < (int)d.attacks.size(); k++) {
            const Attack& atk = d.attacks[k];
            if (atk.type != AT_MELEE && atk.type != AT_CHARGE && atk.type != AT_SHOCK) continue;
            char marks[8] = {0};
            float dists[3];
            float contact = d.radius + 0.4f + 0.1f;
            if (kind == K_PLAYER) { dists[0] = 0.85f; dists[1] = 1.4f; dists[2] = 2.0f; }
            else if (atk.type == AT_CHARGE) { dists[0] = maxf(contact, atk.minR); dists[1] = (atk.minR + atk.maxR) * 0.5f; dists[2] = atk.maxR - 0.5f; }
            else { dists[0] = contact; dists[1] = (contact + atk.maxR * 0.75f) * 0.5f; dists[2] = atk.maxR * 0.75f; }
            for (int n = 0; n < 3; n++) {
                for (bool& d_ : g.bossDead) d_ = false;
                g.spawnActors();
                int other = -1;
                for (int i = 1; i < (int)g.actors.size(); i++)
                    if (g.actors[i].kind == (kind == K_PLAYER ? K_HOLLOW : (Kind)kind)) { other = i; break; }
                if (other < 0) {   // nemici che compaiono solo con certe scelte
                    other = (int)g.actors.size();
                    g.actors.push_back(makeActor((Kind)kind, spot(g, 0, 0), PI));
                }
                for (int i = 1; i < (int)g.actors.size(); i++) g.actors[i].active = i == other;
                int attacker = kind == K_PLAYER ? 0 : other, target = kind == K_PLAYER ? other : 0;
                Actor& a = g.actors[attacker];
                Actor& t = g.actors[target];
                a.pos = a.prevPos = spot(g, 0, 0);
                a.yaw = 0;
                a.arena = -1;
                t.pos = t.prevPos = spot(g, 0, dists[n]);
                t.yaw = PI;
                t.hp = t.maxHp = 1e6f;
                t.poise = t.maxPoise = 1e6f;
                g.startAttack(attacker, k);
                for (int i = 0; i < 600 && g.actors[attacker].state == ST_ATTACK && g.actors[attacker].attack == k; i++) {
                    g.actors[attacker].t += kStep;
                    g.updateAttack(attacker, kStep);
                }
                marks[n] = g.actors[target].hp < 1e6f ? 'C' : '-';
            }
            rep.line("  %-28s attacco %d  a %.1f/%.1f/%.1f m: %s", d.name, k, dists[0], dists[1], dists[2], marks);
            if (marks[0] != 'C' || marks[1] != 'C') rep.check(false, "  l'attacco manca un bersaglio ravvicinato");
        }
    }
}

// Un Vuoto attacca il giocatore; 'react' viene chiamata poco prima dell'impatto.
static void duel(Game& g, Bot& bot, float lead, const std::function<void()>& react) {
    g.spawnActors();
    g.mode = M_PLAY;
    for (int i = 2; i < (int)g.actors.size(); i++) g.actors[i].active = false;
    Actor& p = g.player();
    p.pos = p.prevPos = spot(g, 0, 0);
    p.yaw = g.camYaw = 0;
    Actor& e = g.actors[1];
    e.pos = e.prevPos = e.home = spot(g, 0, 1.3f);
    e.yaw = PI;
    e.aggro = true;
    e.cooldown = 100;
    bot.in = GameInput();
    g.startAttack(1, 0);
    float windup = kindDef(K_HOLLOW).attacks[0].windup;
    while (g.actors[1].state == ST_ATTACK && g.actors[1].t < windup - lead) bot.step();
    react();
    for (int i = 0; i < 40; i++) bot.step();
}

static void testDefence(Report& rep) {
    rep.line("\n== Difesa ==");
    static Game g;
    g.init(false);
    g.world.releaseGeometry();
    Bot bot{g, {}};

    duel(g, bot, 0.1f, [] {});
    float full = g.player().maxHp - g.player().hp;
    rep.check(full > 10, "senza difendersi si subisce il colpo");

    duel(g, bot, 0.45f, [&] { bot.in.block = true; });
    rep.check(g.player().maxHp - g.player().hp < full * 0.3f && g.stamina < g.maxStamina, "la parata assorbe il colpo e consuma stamina");

    duel(g, bot, 0.05f, [&] { bot.in.block = true; bot.in.blockPressed = true; });
    rep.check(g.player().hp == g.player().maxHp && g.actors[1].state == ST_STAGGER, "la parata all'ultimo istante devia e sbilancia");
    bot.in = GameInput();
    bot.in.light = true;
    bot.step(60);
    rep.check(!g.actors[1].alive(), "il contrattacco uccide lo Scordato sbilanciato");

    duel(g, bot, 0.08f, [&] { bot.in.moveY = 1; bot.in.dodge = true; });
    rep.check(g.player().hp == g.player().maxHp, "la schivata evita il colpo");
}

// Vegliante e un Vuoto immobile a 'dist' metri (yaw del Vuoto: PI = di fronte, 0 = di spalle).
static void stage(Game& g, Bot& bot, float dist, float enemyYaw, bool aware) {
    g.spawnActors();
    g.mode = M_PLAY;
    g.hitstop = 0;
    g.fervor = 0;
    g.stamina = g.maxStamina;
    for (int i = 2; i < (int)g.actors.size(); i++) g.actors[i].active = false;
    Actor& p = g.player();
    p.pos = p.prevPos = spot(g, 0, 0);
    p.yaw = g.camYaw = 0;
    Actor& e = g.actors[1];
    e.pos = e.prevPos = e.home = spot(g, 0, dist);
    e.yaw = e.homeYaw = enemyYaw;
    e.aggro = aware;
    e.cooldown = 100;
    e.hp = e.maxHp = 1000;
    e.poise = e.maxPoise = 1000;
    bot.in = GameInput();
}
static float wounds(const Game& g, int i = 1) { return g.actors[i].maxHp - g.actors[i].hp; }

static void testTechniques(Report& rep, const std::wstring& dir) {
    rep.line("\n== Tecniche ==");
    static Game g;
    g.init(false);
    g.world.releaseGeometry();
    Bot bot{g, {}};
    auto press = [&](bool GameInput::*key) {
        bot.in.*key = true;
        bot.step();
    };

    stage(g, bot, 1.4f, PI, true);
    press(&GameInput::heavy);
    bot.step(100);
    rep.check(std::fabs(wounds(g) - 58) < 1, "il colpo pesante a tocco resta invariato");

    stage(g, bot, 1.4f, PI, true);
    g.lockTarget = 1;   // il nemico gira attorno: la carica lo segue solo se agganciato
    bot.in.heavyHeld = true;
    press(&GameInput::heavy);
    bot.step(60);
    rep.check(g.player().state == ST_ATTACK && g.charge >= kChargeNeeded && wounds(g) == 0, "tenendo F il colpo si carica e resta sospeso");
    bot.in.heavyHeld = false;
    bot.step();
    rep.check(g.player().attack == PA_CHARGED, "rilasciando parte il colpo caricato");
    bot.step(80);
    rep.check(wounds(g) > 90, "il colpo caricato fa molto piu danno");
    rep.check(g.fervor > 0, "colpire accumula Slancio");

    stage(g, bot, 14.0f, 0, false);
    bot.in.moveY = 1;
    bot.in.sprint = true;
    bot.step(40);
    press(&GameInput::light);
    rep.check(g.player().state == ST_ATTACK && g.player().attack == PA_SPRINT, "correndo, il click fa un affondo");

    stage(g, bot, 14.0f, 0, false);
    bot.in.moveY = 1;
    press(&GameInput::dodge);
    bot.step(31);
    press(&GameInput::light);
    bot.step(4);
    rep.check(g.player().state == ST_ATTACK && g.player().attack == PA_ROLL, "dopo la schivata il click fa un fendente rapido");

    stage(g, bot, 1.2f, PI, true);
    g.lockTarget = 1;
    press(&GameInput::jump);
    bot.step(8);
    press(&GameInput::light);
    rep.check(g.player().attack == PA_AIR && g.player().air > 0.4f, "si attacca anche in salto");
    bot.step(80);
    rep.check(g.player().air == 0 && g.player().state == ST_IDLE && wounds(g) > 0, "il colpo aereo ferisce e si atterra");

    stage(g, bot, 1.6f, PI, true);
    {
        Actor& second = g.actors[2];
        second.active = true;
        second.pos = second.prevPos = second.home = spot(g, 1.9f, 0);
        second.aggro = true;
        second.cooldown = 100;
        second.hp = second.maxHp = 1000;
        second.poise = second.maxPoise = 1000;
    }
    press(&GameInput::jump);
    bot.step(10);
    press(&GameInput::heavy);
    rep.check(g.player().attack == PA_PLUNGE, "F in salto prepara lo schianto");
    bot.step(80);
    rep.check(wounds(g, 1) > 50 && wounds(g, 2) > 50 && g.player().air == 0, "lo schianto colpisce tutti i nemici attorno");

    stage(g, bot, 1.4f, PI, true);
    bot.in.block = true;
    bot.step(20);
    g.damage(0, 10, 10, g.actors[1].pos, DF_MELEE, 1);
    bot.step(4);
    press(&GameInput::heavy);
    rep.check(g.player().attack == PA_GUARD, "F subito dopo una parata contrattacca");

    stage(g, bot, 1.2f, 0, false);
    press(&GameInput::light);
    rep.check(g.player().attack == PA_BACKSTAB, "alle spalle parte la pugnalata");
    bot.step(70);
    rep.check(wounds(g) >= 89, "la pugnalata infligge danno critico");
    stage(g, bot, 1.2f, PI, true);
    press(&GameInput::light);
    rep.check(g.player().attack == PA_LIGHT1, "di fronte non c'e pugnalata");

    stage(g, bot, 8.0f, 0, false);
    g.fervor = 40;
    press(&GameInput::art);
    rep.check(g.player().state == ST_IDLE && g.fervor == 40, "senza Slancio il Rintocco non parte");
    g.fervor = 60;
    press(&GameInput::art);
    rep.check(g.player().attack == PA_ART && g.fervor == 10, "V lancia il Rintocco spendendo Slancio");
    bot.step(90);
    rep.check(wounds(g) > 50, "il Rintocco ferisce un nemico lontano");

    stage(g, bot, 14.0f, 0, false);
    {
        Vec3 from = g.player().pos + Vec3(0, 1.0f, 3.0f);
        g.projectiles.push_back({from, {0, 0, -10}, 2.0f, 0.3f, 20, 10, 0, 1, false, {1, 1, 1}});
        bot.step(30);
        rep.check(g.player().hp < g.player().maxHp, "i dardi nemici colpiscono ancora");
    }

    stage(g, bot, 1.4f, PI, true);
    bot.in.moveX = 1;
    press(&GameInput::dodge);
    bot.step(3);
    g.damage(0, 30, 10, g.actors[1].pos, DF_MELEE, 1);
    rep.check(g.player().hp == g.player().maxHp && g.fervor == 20 && g.slowTime > 0 && g.boostTime > 0, "la schivata perfetta rallenta e potenzia");
    g.damage(0, 30, 10, g.actors[1].pos, DF_MELEE, 1);
    rep.check(g.fervor == 20, "una sola ricompensa per schivata");
    stage(g, bot, 1.4f, PI, true);
    bot.in.moveX = 1;
    press(&GameInput::dodge);
    bot.step(20);
    g.damage(0, 30, 10, g.actors[1].pos, DF_MELEE, 1);
    rep.check(g.player().hp == g.player().maxHp && g.fervor == 0, "schivare in anticipo protegge ma non premia");

    stage(g, bot, 10.0f, PI, false);
    press(&GameInput::crouch);
    bot.step(30);
    rep.check(g.player().crouching && !g.actors[1].aggro, "accovacciati non si viene notati a distanza");
    press(&GameInput::crouch);
    bot.step(10);
    rep.check(!g.player().crouching && g.actors[1].aggro, "in piedi alla stessa distanza si");

    rep.line("\n== Fisica ==");
    // Solo barili e giare come ostacoli, per non dipendere da massi casuali.
    // Un barile con spazio libero a sud, per prendere la rincorsa.
    int barrel = 0;
    for (int i = 0; i < (int)g.world.props.size(); i++) {
        const Vec3 at = g.world.props[i].pos;
        if (g.world.props[i].type == 0 && g.world.freeAt({at.x, at.z - 2.4f}, 0.8f) && g.world.freeAt({at.x, at.z + 1.6f}, 0.8f)) {
            barrel = i;
            break;
        }
    }
    auto nearProp = [&](int index, float back) {
        stage(g, bot, 14.0f, 0, false);
        g.actors[1].active = false;
        for (Collider& c : g.world.colliders) c.enabled = false;
        for (const Prop& prop : g.world.props) g.world.colliders[prop.collider].enabled = true;
        const Prop& prop = g.world.props[index];
        Actor& p = g.player();
        p.pos = p.prevPos = {prop.pos.x, g.world.ground(prop.pos.x, prop.pos.z - back), prop.pos.z - back};
    };
    nearProp(barrel, 2.4f);
    bot.in.moveY = 1;
    press(&GameInput::jump);
    bot.step(28);
    bot.in = GameInput();
    bot.step(30);
    rep.check(g.player().state == ST_IDLE && g.player().air > 0.7f && !g.broken[barrel], "si salta sopra un barile e ci si resta");
    bot.in.moveY = 1;
    bot.step(40);
    rep.check(g.player().air == 0, "scendendo si torna a terra");

    nearProp(barrel, 1.6f);
    bot.in.moveY = 1;
    bot.step(30);
    rep.check(!g.broken[barrel] && distXZ(g.player().pos, g.world.props[barrel].pos) > 0.7f, "camminando il barile blocca");
    press(&GameInput::dodge);
    bot.step(20);
    rep.check(g.broken[barrel] && !g.debris.empty(), "rotolandoci contro si fracassa");
    nearProp(barrel, 1.3f);
    press(&GameInput::light);
    bot.step(50);
    rep.check(g.broken[barrel] != 0, "anche la spada lo sfonda");
    bot.in = GameInput();
    bot.step(600);
    rep.check(g.debris.empty(), "le schegge svaniscono");
    g.spawnActors();
    rep.check(!g.broken[barrel] && g.world.colliders[g.world.props[barrel].collider].enabled, "al riposo gli oggetti tornano interi");
    // Difficolta: «Normale» non cambia niente, gli altri livelli spostano i danni nel verso giusto.
    const Difficulty& normal = difficultyOf(kNormal);
    rep.check(g.settings.difficulty == kNormal && normal.taken == 1.0f && normal.dealt == 1.0f && normal.pause == 1.0f,
              "si parte da «Normale», che non cambia i danni");
    float taken[kDifficulties], dealt[kDifficulties];
    for (int k = 0; k < kDifficulties; k++) {
        stage(g, bot, 1.4f, PI, true);
        g.settings.difficulty = k;
        const float hp = g.player().hp;
        g.damage(0, 20, 0, g.actors[1].pos, DF_UNPARRYABLE, 1);
        taken[k] = hp - g.player().hp;
        g.damage(1, 100, 0, g.player().pos, DF_HEAVY, 0);
        dealt[k] = wounds(g);
    }
    rep.check(std::fabs(taken[kNormal] - 20) < 0.01f && std::fabs(dealt[kNormal] - 100) < 0.01f, "a Normale i danni sono quelli di sempre");
    rep.check(taken[0] < taken[1] && taken[1] < taken[2] && taken[2] < taken[3], "salendo di livello i nemici fanno piu male");
    rep.check(dealt[0] > dealt[1] && dealt[1] > dealt[2] && dealt[2] > dealt[3], "salendo di livello se ne fa di meno");

    // La scelta si ricorda; un file di impostazioni di prima, che non la nomina, vale «Normale».
    CreateDirectoryW(dir.c_str(), nullptr);
    g.saveDir = dir;
    g.persist = true;
    g.settings.difficulty = 3;
    g.settings.gfx.cartoon = false;
    g.saveSettings();
    g.settings = Settings();
    g.loadSettings();
    rep.check(g.settings.difficulty == 3, "la difficolta scelta si salva con le impostazioni");
    rep.check(!g.settings.gfx.cartoon, "anche lo stile grafico scelto si salva");
    if (FILE* f = _wfopen((dir + L"\\settings.txt").c_str(), L"wb")) {
        fputs("master=5\n", f);
        fclose(f);
    }
    g.settings = Settings();
    g.loadSettings();
    rep.check(g.settings.master == 5 && g.settings.difficulty == kNormal, "senza quella riga si gioca a Normale");
    rep.check(g.settings.gfx.cartoon, "di serie lo stile e a cartone");
    g.persist = false;
    // Chi si ritrovasse nel fiume (non deve poter capitare) torna a riva al primo passo.
    stage(g, bot, 14.0f, 0, false);
    Actor& p = g.player();
    P2 mid(0, 0);
    bool found = false;
    for (float z = -200; z <= 200 && !found; z += 5)
        for (float x = -200; x <= 0 && !found; x += 5)
            if (g.world.map.inWater(P2(x, z)) && !g.world.map.onBridge(P2(x, z), 3.0f) && g.world.map.inWater(P2(x + 8, z)) &&
                g.world.map.inWater(P2(x - 8, z))) {
                mid = P2(x, z);
                found = true;
            }
    rep.check(found, "c'e un punto in mezzo all'Arno da cui provare");
    p.pos = p.prevPos = {mid.x, g.world.ground(mid.x, mid.z), mid.z};
    bot.step(3);
    rep.check(!g.world.map.inWater(P2(p.pos)) || g.world.map.onBridge(P2(p.pos), 0.3f), "dal mezzo del fiume si torna a riva");
}
// Rinascendo a una lanterna nessuno deve aggredire il giocatore fermo.
static void testLanterns(Report& rep) {
    rep.line("\n== Lanterne ==");
    static Game g;
    g.init(false);
    g.world.releaseGeometry();
    Bot bot{g, {}};
    for (int k = 0; k < (int)g.world.lanterns.size(); k++) {
        g.curLantern = k;
        g.spawnActors();
        g.mode = M_PLAY;
        bot.idle(8.0f);
        bool safe = g.player().hp == g.player().maxHp;
        for (const Actor& a : g.actors)
            if (a.kind != K_PLAYER && a.aggro) safe = false;
        rep.check(safe, g.world.lanterns[k].name);
    }
}

static void dumpAround(Report& rep, const Game& g, const Vec3& goal);

// Morire contro un boss deve riportare tutto allo stato iniziale, senza bloccare la partita.
static void testBossDeath(Report& rep) {
    rep.line("\n== Morte contro un boss ==");
    static Game g;
    g.init(false);
    g.world.releaseGeometry();
    Bot bot{g, {}};
    bot.newGame();
    g.curLantern = 1;
    g.spawnActors();
    g.mode = M_PLAY;
    g.echoes = 500;
    const Arena& ar = g.world.arenas[0];
    const Vec3 centre(ar.x, 0, ar.z);
    const Vec3 before = centre - yawDir(ar.yaw) * (ar.hz + 3.0f);

    auto enter = [&] { return bot.travel(before, 1.5f, 60) && bot.travel(centre - yawDir(ar.yaw) * 6.0f, 1.5f, 20) && g.activeBoss == 0; };
    auto standAndDie = [&] {
        g.god = false;
        bot.in = GameInput();
        for (int i = 0; i < 60 * 120 && g.player().alive(); i++) bot.step();
        return !g.player().alive();
    };
    auto checkReset = [&] {
        bot.idle(6.0f);
        bot.skipTalk();
        const Actor& boss = g.actors[g.bossActor[0]];
        rep.check(g.mode == M_PLAY && g.player().alive() && g.player().hp == g.player().maxHp && g.activeBoss == -1,
                  "si rinasce e lo scontro si chiude");
        rep.check(boss.alive() && boss.hp == boss.maxHp && boss.phase == 0 && !boss.aggro && distXZ(boss.pos, boss.home) < 0.5f,
                  "il boss torna integro, in fase 1, al suo posto");
        rep.check(g.hazards.empty() && g.rings.empty() && g.projectiles.empty(), "nessun incantesimo resta a terra");
        rep.check(!g.world.groupOn[ar.group] && g.world.groupOn[g.world.bridgeGroup], "la nebbia d'ingresso si riapre, gli altri ponti restano chiusi");
    };
    auto recover = [&](int expected) {
        g.god = true;
        rep.check(enter(), "rientrando lo scontro ricomincia");
        if (!rep.check(bot.travel(g.dropPos, 1.2f, 40), "raggiunge gli echi nell'arena")) {
            rep.line("       echi a (%.1f, %.1f), Elia a (%.1f, %.1f)", g.dropPos.x, g.dropPos.z, g.player().pos.x, g.player().pos.z);
            dumpAround(rep, g, g.dropPos);
        }
        for (int i = 0; i < 120 && g.dropActive; i++) {   // se era in un'animazione, riprova
            bot.in.interact = true;
            bot.step(2);
        }
        rep.check(!g.dropActive && g.echoes == expected, "recupera gli echi durante lo scontro");
    };

    g.god = true;
    rep.check(enter(), "lo scontro inizia");
    g.god = false;
    bot.fight(g.bossActor[0], 6.0f);
    rep.check(g.actors[g.bossActor[0]].hp < g.actors[g.bossActor[0]].maxHp, "il boss viene ferito");
    rep.check(standAndDie(), "il boss uccide il giocatore fermo (fase 1)");
    rep.check(g.dropActive && g.dropAmount == 500 && ar.contains(g.dropPos, 0.0f), "gli echi restano nell'arena");
    checkReset();
    recover(500);

    g.actors[g.bossActor[0]].hp = g.actors[g.bossActor[0]].maxHp * 0.45f;
    for (int i = 0; i < 60 * 20 && g.actors[g.bossActor[0]].phase == 0; i++) bot.step();
    rep.check(g.actors[g.bossActor[0]].phase == 1, "passa alla fase 2");
    rep.check(standAndDie(), "il boss uccide il giocatore fermo (fase 2)");
    checkReset();
    recover(500);

    g.god = true;
    rep.check(bot.fight(g.bossActor[0], 300) && g.bossDead[0], "dopo le morti il boss si può ancora abbattere");
    rep.check(!g.world.groupOn[g.world.bridgeGroup] && !g.world.groupOn[ar.group], "la nebbia si dissolve, sul ponte e sugli altri");
    bot.idle(0.2f);
    rep.check(g.bossActor[1] > 0 && g.bossActor[2] > 0 && g.bossActor[3] < 0, "senza riposare compaiono i due guardiani dei pesi");
    g.god = false;
    g.damage(0, 100000, 0, g.player().pos + yawDir(g.player().yaw), DF_UNPARRYABLE, 1);
    bot.idle(6.0f);
    bot.skipTalk();
    rep.check(g.player().alive() && g.bossActor[0] < 0 && !g.world.groupOn[g.world.bridgeGroup], "morendo dopo, il boss abbattuto non ritorna");
}

// La catena reale dei comandi (messaggi Windows -> finestra -> traduttore -> partita), a finestra nascosta.
static void testInput(Report& rep) {
    rep.line("\n== Tastiera e mouse ==");
    static Window w;
    if (!rep.check(w.create(L"Vespro input", 1280, 720, false), "finestra di prova")) return;
    w.usePad = false;
    static Game g;
    g.init(false);
    g.world.releaseGeometry();
    g.god = true;   // qui si verificano i comandi: i nemici non devono interrompere
    g.screenW = 1280;
    g.screenH = 720;
    InputMapper mapper;
    GameInput in;
    auto frames = [&](int n) {
        for (int i = 0; i < n; i++) {
            w.pump();
            mapper.gather(w.in, w.captured, kStep, in);
            g.update(in, kStep);
            in.clearEdges();
            w.captured = g.mode == M_PLAY;
        }
    };
    auto down = [&](WPARAM vk) { PostMessageW(w.hwnd, WM_KEYDOWN, vk, 0); };
    auto up = [&](WPARAM vk) { PostMessageW(w.hwnd, WM_KEYUP, vk, (LPARAM)0xC0000000u); };
    auto tap = [&](WPARAM vk) {
        down(vk);
        frames(2);
        up(vk);
    };
    auto click = [&](UINT press, UINT release) {
        PostMessageW(w.hwnd, press, 0, MAKELPARAM(640, 360));
        frames(2);
        PostMessageW(w.hwnd, release, 0, MAKELPARAM(640, 360));
    };

    tap(VK_RETURN);
    rep.check(g.memory == MEM_PROLOGUE, "Invio avvia la nuova partita con il prologo");
    g.endMemory();   // il prologo si prova nella partita intera
    frames(40);
    tap(VK_ESCAPE);
    rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_AWAKE, "Esc salta l'introduzione e arriva il primo dialogo");
    for (int i = 0; i < 20 && g.mode == M_DIALOG; i++) {
        frames(12);
        tap(VK_RETURN);
    }
    rep.check(g.mode == M_PLAY && g.story.hasSeen(SEEN_AWAKE), "Invio sfoglia il dialogo fino al gioco");
    rep.check(g.player().state != ST_ATTACK, "chiudere il dialogo non fa attaccare");
    frames(90);
    Vec3 w0 = g.player().pos;
    down('W');
    frames(60);
    up('W');
    float walked = distXZ(g.player().pos, w0);
    rep.check(walked > 2.0f, "W fa camminare");
    frames(30);
    Vec3 w1 = g.player().pos;
    frames(30);
    rep.check(distXZ(g.player().pos, w1) < 0.05f, "rilasciando W ci si ferma");
    down(VK_SHIFT);
    down('W');
    w0 = g.player().pos;
    frames(60);
    rep.check(distXZ(g.player().pos, w0) > walked * 1.15f, "Shift fa correre");
    up('W');
    up(VK_SHIFT);
    frames(90);

    click(WM_LBUTTONDOWN, WM_LBUTTONUP);
    rep.check(g.player().state == ST_ATTACK && g.player().attack == 0, "il click sinistro attacca");
    frames(120);
    tap('F');
    rep.check(g.player().state == ST_ATTACK && g.player().attack == 3, "F esegue l'attacco pesante");
    frames(150);
    tap(VK_SPACE);
    rep.check(g.player().state == ST_ROLL || g.player().state == ST_BACKSTEP, "Spazio schiva");
    frames(120);
    tap('C');
    rep.check(g.player().state == ST_JUMP, "C salta");
    frames(120);
    PostMessageW(w.hwnd, WM_RBUTTONDOWN, 0, MAKELPARAM(640, 360));
    frames(10);
    rep.check(g.player().blocking, "il click destro tenuto para");
    PostMessageW(w.hwnd, WM_RBUTTONUP, 0, MAKELPARAM(640, 360));
    frames(30);
    rep.check(!g.player().blocking, "rilasciandolo la guardia si abbassa");
    g.player().hp = 40;
    tap('R');
    frames(90);
    rep.check(g.player().hp > 40, "R beve la fiala");
    frames(60);
    tap(VK_ESCAPE);
    rep.check(g.mode == M_PAUSE, "Esc mette in pausa");
    frames(5);
    tap(VK_ESCAPE);
    rep.check(g.mode == M_PLAY, "Esc riprende");

    down('W');
    frames(5);
    PostMessageW(w.hwnd, WM_KILLFOCUS, 0, 0);
    frames(2);
    rep.check(!w.focused && in.moveY == 0, "perdendo il primo piano i tasti si rilasciano");
    // Un controller collegato non deve muovere il gioco mentre si sta usando un altro programma.
    w.in.ly = w.in.rx = 1.0f;
    w.in.rt = w.in.lt = true;
    frames(1);
    rep.check(in.moveY == 0 && !in.heavyHeld && w.in.ly == 0 && w.in.rx == 0 && !w.in.lt, "anche stick e grilletti si azzerano");
    PostMessageW(w.hwnd, WM_SYSKEYDOWN, VK_RETURN, 0);
    frames(1);
    rep.check(w.toggleFullscreen, "Alt+Invio chiede di cambiare modalità");
    w.destroy();
}

// Piantina dei dintorni di un punto in cui il bot si e fermato (per capire che cosa lo ferma).
static void dumpAround(Report& rep, const Game& g, const Vec3& goal) {
    const P2 c(g.world.arenas[0].x * 0 + g.actors[0].pos.x, g.actors[0].pos.z);
    rep.line("@S %.2f %.2f %.2f %.2f", c.x, c.z, goal.x, goal.z);
    for (const Wall& w : g.world.walls)
        if (segDist(c, w.a, w.b) < 22 && (w.group < 0 || g.world.groupOn[w.group]))
            rep.line("@W %.2f %.2f %.2f %.2f", w.a.x, w.a.z, w.b.x, w.b.z);
    for (const Collider& k : g.world.colliders)
        if (k.enabled && len2(P2(k.x, k.z) - c) < 22) rep.line("@C %.2f %.2f %.2f %.2f %.2f %.2f", k.x, k.z, k.circle ? k.radius : k.hx, k.hz, k.yaw, k.circle ? 1.0f : 0.0f);
    P2 prev = c;
    for (const P2& q : g.world.map.path(c, P2(goal))) {
        rep.line("@P %.2f %.2f %.2f %.2f", prev.x, prev.z, q.x, q.z);
        if (len2(q - c) > 40) break;
        prev = q;
    }
}

// La partita intera, a piedi per la citta vera.
static void testGame(Report& rep, const std::wstring& dir) {
    rep.line("\n== Partita completa ==");
    DeleteFileW((dir + L"\\save_citta.txt").c_str());
    static Game g;
    g.init(false);
    g.world.releaseGeometry();
    g.persist = true;
    g.saveDir = dir;
    Bot bot{g, {}};
    bot.trace = &rep;

    rep.check(g.mode == M_TITLE, "avvio sul titolo");
    bot.in.confirm = true;
    bot.step();
    rep.check(g.memory == MEM_PROLOGUE && g.hasSave(), "Nuova partita crea il salvataggio e apre il prologo del 2019");
    const std::vector<std::string> wrong = g.memoryMisplaced();
    for (const std::string& s : wrong) rep.line("       %s", s.c_str());
    rep.check(wrong.empty(), "nei ricordi nessuno parte in acqua o dentro un muro");
    if (!rep.check(bot.playMemory(), "il prologo si gioca fino in fondo")) return;   // senza, il resto e solo una cascata
    rep.line("       prologo: %.0f s di passi e attese, promessa %d", bot.memoryTicks * kStep, g.story.promise);
    rep.check(g.mode == M_INTRO && g.story.hasSeen(SEEN_PROLOGUE) && g.story.promise > 0, "dopo il prologo parte l'introduzione");
    bot.skipTalk();
    rep.check(g.mode == M_PLAY, "dopo introduzione e risveglio si gioca");
    bot.idle(1.5f);

    bot.in.pause = true;
    bot.step();
    rep.check(g.mode == M_PAUSE, "Esc mette in pausa");
    bot.in.confirm = true;
    bot.step();
    rep.check(g.mode == M_PLAY, "Riprendi torna al gioco");

    // La carta, e il viaggio scelto cliccandoci sopra.
    bot.in.map = true;
    bot.step();
    rep.check(g.mode == M_MAP, "M apre la mappa");
    bot.in = GameInput();
    bot.in.map = true;
    bot.step();
    rep.check(g.mode == M_PLAY, "M la richiude");
    bot.in = GameInput();
    {
        const uint32_t before = g.lanternMask;
        const int cur = g.curLantern;
        const Vec3 where = g.player().pos;
        g.lanternMask = 0xFFF;
        int inside = 0;
        for (const Lantern& l : g.world.lanterns) {
            float x, y;
            inside += g.mapPoint(l.pos, x, y);
        }
        rep.check(inside == (int)g.world.lanterns.size(), "tutti i lumini stanno dentro la carta");
        g.mode = M_TRAVEL;
        g.menuSel = 0;
        const std::vector<MenuRect> rows = g.menuRects((int)g.menuItems().size());
        rep.check(rows.front().y > 0 && rows.back().y + rows.back().h <= g.screenH && rows.front().x + rows.front().w <= g.mapRect().x,
                  "l'elenco dei lumini sta nello schermo, di fianco alla carta");
        float x, y;
        g.mapPoint(g.world.lanterns[7].pos, x, y);
        bot.in.mouseX = (int)x;
        bot.in.mouseY = (int)y;
        bot.in.mouseMoved = bot.in.click = true;
        bot.step();
        bot.in = GameInput();
        rep.check(g.mode != M_TRAVEL && distXZ(g.player().pos, g.world.lanterns[7].pos) < 6.0f, "un click sulla carta porta a quel lumino");
        g.lanternMask = before;
        g.curLantern = cur;
        g.mode = M_PLAY;
        g.player().pos = g.player().prevPos = where;
        g.player().state = ST_IDLE;
        bot.idle(0.5f);
    }

    // Salto e schivata
    bot.in.jump = true;
    bot.step(12);
    rep.check(g.player().air > 0.4f, "il salto solleva da terra");
    bot.idle(1.0f);
    const Vec3 p0 = g.player().pos;
    bot.in.moveY = 1;
    bot.in.dodge = true;
    bot.step(2);
    rep.check(g.player().state == ST_ROLL && g.stamina < g.maxStamina, "la schivata consuma stamina");
    bot.step(45);
    rep.check(distXZ(g.player().pos, p0) > 2.5f, "la schivata percorre distanza");
    bot.idle(2.0f);

    // Ogni viaggio viene cronometrato (di corsa, senza esplorare): serve a stimare la durata.
    float walking = 0;
    g.god = true;
    auto go = [&](const Vec3& to, float tol, const char* what) {
        const int start = bot.ticks, before = bot.memoryTicks;
        const Vec3 from = g.player().pos;
        const bool ok = bot.travel(to, tol, 420);
        const float seconds = (bot.ticks - start - (bot.memoryTicks - before)) * kStep;
        walking += seconds;
        rep.line("       -> %s: %.0f s, %.0f m in linea d'aria", what, seconds, distXZ(from, to));
        if (!ok)
            rep.line("       BLOCCATO a (%.1f, %.1f) andando verso (%.1f, %.1f)", g.player().pos.x, g.player().pos.z, to.x, to.z);
        return rep.check(ok, what);
    };
    auto use = [&] {
        bot.idle(0.1f);
        bot.in.interact = true;
        bot.step(2);
        bot.in = GameInput();
    };
    auto note = [&](int id, const char* what) {
        for (const NoteSpot& n : g.world.notes)
            if (n.id == id) {
                go(n.pos, 1.5f, what);
                use();
                rep.check(g.story.hasNote(id), "il frammento finisce nel Diario");
                bot.skipTalk();
                return;
            }
    };

    // Primo nemico: quello piu vicino alla partenza.
    int foe = -1;
    for (int i = 1; i < (int)g.actors.size(); i++)
        if (!kindDef(g.actors[i].kind).boss && (foe < 0 || distXZ(g.actors[i].pos, g.player().pos) < distXZ(g.actors[foe].pos, g.player().pos))) foe = i;
    go(g.actors[foe].home, 6.0f, "raggiunge il primo nemico");
    g.god = false;
    rep.check(bot.fight(foe, 60), "uccide uno Scordato con attacchi normali");
    rep.line("       salute rimasta %.0f/%.0f, echi %d", g.player().hp, g.player().maxHp, g.echoes);
    rep.check(g.echoes >= 70, "il nemico rilascia echi");

    g.player().hp = 40;
    bot.idle(1.0f);
    const int flasks = g.flasks;
    bot.in.heal = true;
    bot.step(90);
    rep.check(g.player().hp > 70 && g.flasks == flasks - 1, "la fiala cura");

    // Morte, ritorno e recupero degli echi
    const int carried = g.echoes;
    const Vec3 fallAt = g.player().pos;
    g.damage(0, 100000, 0, g.player().pos + yawDir(g.player().yaw), DF_UNPARRYABLE, 1);
    bot.step(2);
    rep.check(!g.player().alive() && g.echoes == 0 && g.dropActive && g.dropAmount == carried, "gli echi restano dove si cade");
    const Vec3 drop = g.dropPos;
    bot.idle(6.0f);
    rep.check(g.player().alive() && g.player().hp == g.player().maxHp && distXZ(g.player().pos, g.world.lanterns[0].pos) < 3,
              "rinasce al lumino con la salute piena");
    g.god = true;
    go(drop, 1.2f, "torna sul luogo della caduta");
    use();
    rep.check(g.echoes == carried && !g.dropActive, "recupera gli echi");

    note(NT_REGISTRO, "raggiunge il registro");
    note(NT_VOLANTINO, "raggiunge il volantino");

    // Secondo lumino e potenziamento
    go(g.world.lanterns[1].pos, 1.8f, "raggiunge le Logge di Banchi");
    use();
    rep.check(g.mode == M_LANTERN && g.curLantern == 1, "riposa al lumino");
    g.echoes = 5000;
    bot.in.confirm = true;   // Potenzia
    bot.step();
    rep.check(g.mode == M_LEVELUP, "apre il potenziamento");
    const float hpBefore = g.player().maxHp;
    bot.in.confirm = true;   // Vigore
    bot.step();
    rep.check(g.vigor == 11 && g.echoes < 5000 && g.player().maxHp > hpBefore, "aumenta il Vigore");
    bot.in.back = true;
    bot.step();
    bot.in.back = true;
    bot.step();
    rep.check(g.mode == M_PLAY, "si rialza dal lumino");
    bot.idle(0.5f);

    // Kinzica: la si aiuta
    go(g.world.kinzicaSpot, 2.0f, "raggiunge Kinzica");
    use();
    rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_KINZICA, "Kinzica chiede aiuto");
    rep.check(bot.choose(0), "si sceglie di coprirla");
    bot.skipTalk();
    rep.check(g.mode == M_PLAY && g.defending && g.defenders.size() == 3, "arrivano tre Scordati");
    for (int i : std::vector<int>(g.defenders))
        if (!rep.check(bot.fight(i, 60), "un assalitore cade")) {
            rep.line("       assalitore a (%.1f, %.1f), Elia a (%.1f, %.1f)", g.actors[i].pos.x, g.actors[i].pos.z, g.player().pos.x, g.player().pos.z);
            dumpAround(rep, g, g.actors[i].pos);
        }
    bot.idle(0.5f);
    bot.skipTalk();
    rep.check(g.story.kinzica == KZ_HELPED && !g.defending && g.maxFlasks == 6 && g.flasks == 6, "salvata Kinzica: una fiala in piu");

    // I guardiani, nell'ordine della storia.
    auto guardian = [&](int k, const char* where) {
        const Arena& a = g.world.arenas[k];
        go({a.x, 0, a.z}, 6.0f, where);
        bot.idle(0.3f);
        bot.skipTalk();
        rep.check(g.activeBoss == k, "lo scontro con il guardiano inizia");
        rep.check(g.world.groupOn[a.group] != 0, "la nebbia chiude l'arena");
        const int boss = g.bossActor[k];
        const int start = bot.ticks;
        const bool killed = boss > 0 && bot.fight(boss, 400);
        rep.check(killed && g.bossDead[k], kindDef(a.boss).name);
        rep.line("       (bot invulnerabile: %.0f s, fase %d)", (bot.ticks - start) * kStep, boss > 0 ? g.actors[boss].phase + 1 : 0);
        rep.check(!g.world.groupOn[a.group], "la nebbia si dissolve");
        bot.idle(0.5f);
    };
    guardian(0, "raggiunge il Ponte di Mezzo");
    bot.idle(5.0f);
    rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_SABOTAGE, "il registro rivela chi ha cambiato destinazione");
    bot.skipTalk();
    // I pesi in ordine libero: prima le Voci, poi il Ferro, per ultima la Promessa.
    auto talk = [&](const Vec3& at, int dialog, const char* way, const char* what) {
        go(at, 2.0f, way);
        use();
        rep.check(g.mode == M_DIALOG && g.dialog.id == dialog, what);
    };
    talk(g.world.adaSpot, DLG_ADA, "raggiunge Ada alle Vettovaglie", "Ada chiede di Tommaso");
    bot.skipTalk();
    talk(g.world.tommasoSpot, DLG_TOMMASO, "trova Tommaso al Giardino Scotto", "Tommaso non ricorda piu");
    bot.skipTalk();
    rep.check(g.story.ada == AD_FOUND && !g.story.voices(), "le Voci aspettano la scelta");
    talk(g.world.adaSpot, DLG_ADA_CHOICE, "torna da Ada", "Ada vuole sapere");
    rep.check(bot.choose(0) && g.story.ada == AD_TRUTH && g.maxFlasks == 7, "la verita vale una fiala in piu");
    bot.skipTalk();
    rep.check(g.memory == MEM_MARKET, "comincia il ricordo del mercato");
    rep.check(bot.playMemory() && g.story.hasSeen(SEEN_MEM_MARKET), "il ricordo del mercato si gioca fino in fondo");
    guardian(2, "raggiunge la Cittadella");
    note(NT_VERBALE, "raggiunge il verbale in Cittadella");
    guardian(1, "raggiunge San Paolo a Ripa");
    bot.idle(5.0f);
    rep.check(g.memory == MEM_SPIRES, "la Lavandaia restituisce il ricordo delle guglie");
    rep.check(bot.playMemory() && g.story.hasSeen(SEEN_MEM_SPIRES), "il ricordo delle guglie si gioca fino in fondo");
    bot.idle(5.0f);
    rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_WEIGHTS, "con i tre pesi Marta indica la via");
    bot.skipTalk();

    // Bruno e i quattro lumini di Rosa
    talk(g.world.brunoSpot, DLG_BRUNO, "raggiunge Bruno", "Bruno chiede di riaccendere i lumini");
    bot.skipTalk();
    for (int i = 0; i < 4; i++) {
        go(g.world.brunoLights[i], 1.6f, "raggiunge un lumino di Rosa");
        use();
    }
    rep.check(g.story.litCount() == 4, "i quattro lumini si riaccendono");
    const int tempra = g.endurance;
    talk(g.world.brunoSpot, DLG_BRUNO_DONE, "torna da Bruno", "Bruno ricorda il colore degli occhi");
    bot.skipTalk();
    rep.check(g.story.bruno == BR_DONE && g.endurance == tempra + 2, "Bruno dona resistenza");
    guardian(3, "raggiunge Piazza dei Cavalieri");
    bot.idle(5.0f);
    rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_COUNT, "il Conte pone la sua scelta");
    bot.skipTalk();
    rep.check(!g.dialog.options.empty() && !g.dialog.options[0].enabled, "senza aver letto la lapide i nomi non si possono dire");
    rep.check(bot.choose(2) && g.mode == M_PLAY && g.story.count == CT_NONE, "si puo prendere tempo");
    bot.idle(0.5f);
    rep.check(g.bossActor[4] < 0, "finche non si risponde, il Pendente non c'e");
    note(NT_LAPIDE, "va alla lapide");
    go({g.world.arenas[3].x, 0, g.world.arenas[3].z + 4.0f}, 2.0f, "torna dal Conte");
    use();
    rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_COUNT, "il Conte aspetta ancora");
    rep.check(bot.choose(0) && g.story.count == CT_NAMES, "si dicono i quattro nomi");
    bot.skipTalk();
    bot.idle(0.5f);
    rep.check(g.bossActor[4] > 0, "risposto al Conte, il Pendente si mostra");

    go(g.world.galileoSpot[2], 3.0f, "Galileo, verso i Miracoli");
    bot.idle(0.5f);
    bot.skipTalk();
    if (g.mode == M_DIALOG) bot.choose(0);
    bot.skipTalk();
    rep.check(g.story.galileo == GL_LISTEN, "Galileo ha confessato ed e stato ascoltato");
    bot.idle(5.0f);
    rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_MARTA, "Marta dimentica chi e");
    rep.check(bot.choose(0) && g.story.marta == MA_KEPT, "glielo si ricorda");
    bot.skipTalk();
    guardian(4, "raggiunge la Torre Pendente");
    rep.check(g.story.hasSeen(SEEN_MEM_FALL) && g.heldAtFall, "prima del Pendente si rivive la caduta, stringendo la mano");
    rep.check(g.countUsed, "il Conte ha trattenuto il Pendente");

    go(g.world.bellPos, 3.0f, "raggiunge il Pendolo");
    use();
    rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_FINAL, "ai piedi della Torre si sceglie il finale");
    bot.skipTalk();
    rep.check(g.dialog.options.size() == 4 && g.dialog.options[2].enabled, "con tutte le condizioni si puo tuffarsi");
    rep.check(bot.choose(2) && g.mode == M_ENDING && g.story.ending == END_GIFT && g.finished, "il tuffo porta al finale Il Dono");
    bot.idle(30.0f);
    bot.in.confirm = true;
    bot.step();
    rep.check(g.mode == M_TITLE, "dal finale si torna al titolo");
    rep.line("       tempo di solo cammino (di corsa, per la via piu breve): %.1f minuti", walking / 60.0f);
    {   // Una stima, non una misura: il resto dipende da come si gioca.
        float intro = 0;
        for (const IntroShot& s : introShots()) intro += s.duration;
        const float reading = bot.read / 15.0f;          // caratteri al secondo, lettura comoda
        const float memories = bot.memoryTicks * kStep;  // passi dentro i ricordi
        const float fights = 5 * 180.0f + 240.0f;        // ipotesi: 3 min a guardiano (tentativi compresi) e 4 di nemici
        rep.line("       STIMA durata: cammino %.1f + ricordi %.1f + dialoghi %.1f + intro %.1f + combattimenti %.1f (ipotesi) = %.0f minuti",
                 walking / 60, memories / 60, reading / 60, intro / 60, fights / 60, (walking + memories + reading + intro + fights) / 60);
    }

    static Game g2;
    g2.init(false);
    g2.world.releaseGeometry();
    g2.persist = true;
    g2.saveDir = dir;
    bool bosses = g2.loadGame();
    for (int k = 0; k < kArenas; k++) bosses &= g2.bossDead[k];
    rep.check(bosses && g2.finished && g2.vigor == 11 && g2.echoes == g.echoes && g2.curLantern == g.curLantern &&
                  g2.lanternMask == g.lanternMask && g2.story.kinzica == g.story.kinzica && g2.story.count == g.story.count &&
                  g2.story.galileo == g.story.galileo && g2.story.ending == g.story.ending && g2.story.notes == g.story.notes &&
                  g2.story.seen == g.story.seen && g2.story.ada == g.story.ada && g2.story.marta == g.story.marta && g2.story.bruno == g.story.bruno &&
                  g2.story.promise == g.story.promise && g2.story.lumini == g.story.lumini && g2.story.radio == g.story.radio,
              "il salvataggio si ricarica identico");

    // Opzioni
    g.settings.gfx.shadows = 1;
    g.settings.gfx.ssao = false;
    g.settings.music = 3;
    g.saveSettings();
    g2.loadSettings();
    rep.check(g2.settings.gfx.shadows == 1 && !g2.settings.gfx.ssao && g2.settings.music == 3, "le opzioni si salvano");

    // Tutto quello che si puo cercare deve essere raggiungibile a piedi.
    rep.line("\n== Raggiungibilita ==");
    bot.newGame();
    g.god = true;
    g.story.kinzica = KZ_HELPED;
    for (bool& d : g.bossDead) d = true;
    g.story.count = CT_NAMES;
    g.story.galileo = GL_SNUFF;
    g.story.ada = AD_TRUTH;
    g.story.marta = MA_KEPT;
    for (int s : {SEEN_MEM_SPIRES, SEEN_MEM_MARKET, SEEN_MEM_FALL, SEEN_WEIGHTS}) g.story.markSeen(s);
    g.story.markSeen(SEEN_SABOTAGE);
    g.spawnActors();
    g.mode = M_PLAY;
    for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
    auto reach = [&](const Vec3& to, const char* what) {
        const bool ok = bot.travel(to, 1.8f, 420);
        if (!ok) {
            rep.line("       BLOCCATO a (%.1f, %.1f) andando verso %s (%.1f, %.1f)", g.player().pos.x, g.player().pos.z, what, to.x, to.z);
            dumpAround(rep, g, to);
        }
        rep.check(ok, what);
        if (!ok) {
            Actor& p = g.player();
            p.pos = p.prevPos = to;
        }
    };
    for (const Lantern& l : g.world.lanterns) reach(l.pos, l.name);
    for (const NoteSpot& n : g.world.notes) reach(n.pos, noteText(n.id).title);
    reach(g.world.adaSpot, "Ada");
    reach(g.world.brunoSpot, "Bruno");
    reach(g.world.tommasoSpot, "Tommaso");
    for (int i = 0; i < 4; i++) reach(g.world.brunoLights[i], "un lumino di Bruno");
    for (int i = 0; i < 4; i++) reach(g.world.ghostSpots[i], "un'apparizione di Nina");
}

// Tutte le combinazioni di scelte, e le strade che la partita completa non percorre.
static void testStory(Report& rep, const std::wstring& dir) {
    rep.line("\n== Scelte e finali ==");
    int combos = 0, bad = 0, gifts = 0;
    for (int kz = 0; kz <= KZ_LEFT; kz++)
        for (int ct = 0; ct <= CT_HUNGER; ct++)
            for (int gl = 0; gl <= GL_SNUFF; gl++)
                for (int verbale = 0; verbale < 2; verbale++) {
                    StoryState s;
                    s.kinzica = kz;
                    s.count = ct;
                    s.galileo = gl;
                    if (verbale) s.notes |= 1u << NT_VERBALE;
                    const Dialog d = makeDialog(DLG_FINAL, s, 2);
                    const bool should = kz == KZ_HELPED && ct == CT_NAMES && gl == GL_LISTEN && verbale;
                    bad += d.options.size() != 4 || d.options[2].enabled != should;
                    for (int choice = FINAL_STOP; choice <= FINAL_DIVE; choice++) {
                        const Ending e = resolveEnding(s, choice);
                        combos++;
                        gifts += e == END_GIFT;
                        bad += e == END_NONE || endingLines(e, s).size() < 3 || !endingName(e)[0];
                        bad += choice == FINAL_SWING && e != END_CYCLE;
                        bad += choice == FINAL_STOP && e != (ct == CT_HUNGER && gl == GL_SNUFF ? END_STONE : END_MEMORY);
                        bad += e == END_GIFT && !should;
                    }
                }
    rep.line("       %d combinazioni, %d portano al Dono", combos, gifts);
    rep.check(bad == 0 && gifts == 1, "ogni combinazione da un solo finale coerente");
    for (int id = DLG_AWAKE; id < DLG_IDS; id++) {
        StoryState s;
        for (int region = 0; region < 4; region++)
            if (makeDialog(id, s, region).lines.empty()) rep.check(false, "un dialogo e vuoto");
    }

    static Game g;
    g.init(false);
    g.world.releaseGeometry();
    g.persist = true;
    g.saveDir = dir;
    g.god = true;
    Bot bot{g, {}};
    auto put = [&](const Vec3& at) {
        Actor& p = g.player();
        const Vec3 q = g.world.openSpot(P2(at), 0.45f, 6.0f);
        p.pos = p.prevPos = q;
    };
    auto find = [&](Kind k) {
        for (int i = 1; i < (int)g.actors.size(); i++)
            if (g.actors[i].kind == k && g.actors[i].alive()) return i;
        return -1;
    };
    auto interact = [&] {
        bot.idle(0.1f);
        bot.in.interact = true;
        bot.step(2);
        bot.in = GameInput();
    };
    auto atKinzica = [&] { put(g.world.kinzicaSpot + Vec3(1.2f, 0, 0)); };
    auto atBell = [&] { put(g.world.bellPos + Vec3(0, 0, -2.0f)); };

    // Abbandonare Kinzica
    bot.newGame();
    atKinzica();
    interact();
    rep.check(bot.choose(1), "si puo lasciare Kinzica al suo destino");
    bot.skipTalk();
    rep.check(g.story.kinzica == KZ_LEFT && g.echoes == 600 && g.maxFlasks == 5 && find(K_KINZICA_LOST) > 0,
              "si ottengono 600 echi e compare la Kinzica Scordata");
    g.restAt(0);
    bot.idle(0.5f);
    rep.check(find(K_KINZICA_LOST) > 0 && g.npcs().size() == 5, "riposando resta perduta e non torna a chiedere aiuto");   // Galileo (tre luoghi), Ada e Bruno

    // Morire durante la difesa: si puo riprovare
    bot.newGame();
    atKinzica();
    interact();
    bot.choose(0);
    bot.skipTalk();
    rep.check(g.defending, "la difesa inizia");
    g.god = false;
    g.damage(0, 100000, 0, g.player().pos + Vec3(0, 0, 1), DF_UNPARRYABLE, 1);
    bot.idle(6.0f);
    g.god = true;
    rep.check(g.player().alive() && !g.defending && g.story.kinzica == KZ_NONE && g.npcs().size() == 6, "dopo la caduta Kinzica e di nuovo li");

    // Chiudere il gioco fra un guardiano e la scelta del Conte
    bot.newGame();
    g.bossDead[0] = g.bossDead[1] = g.bossDead[2] = g.bossDead[3] = true;
    g.story.markSeen(SEEN_SABOTAGE);
    g.story.ada = AD_TRUTH;
    for (int s : {SEEN_MEM_SPIRES, SEEN_MEM_MARKET, SEEN_WEIGHTS}) g.story.markSeen(s);
    g.saveGame();
    static Game g2;
    g2.init(false);
    g2.world.releaseGeometry();
    g2.persist = true;
    g2.saveDir = dir;
    const bool loaded = g2.loadGame();
    g2.spawnActors();
    bool countThere = false;
    for (const Npc& n : g2.npcs()) countThere |= n.type == NPC_COUNT;
    rep.check(loaded && g2.story.count == CT_NONE && g2.bossActor[4] < 0 && countThere,
              "ricaricando, il Conte e ancora li e la via dei Miracoli e chiusa");
    g.curLantern = 5;
    g.spawnActors();
    g.mode = M_PLAY;
    put({g.world.arenas[3].x, 0, g.world.arenas[3].z - 6.0f});
    bot.idle(5.0f);
    rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_COUNT, "la scelta viene riproposta");
    bot.skipTalk();
    bot.in.back = true;
    bot.idle(0.0f);
    bot.in.back = true;
    bot.step();
    bot.in = GameInput();
    rep.check(g.mode == M_DIALOG && g.story.count == CT_NONE, "Esc non sceglie al posto del giocatore");
    rep.check(bot.choose(1) && g.story.count == CT_HUNGER, "si puo prendere la sua fame");
    bot.skipTalk();
    bot.idle(0.5f);
    rep.check(std::fabs(g.damageScale() - 1.2f) < 0.01f && g.bossActor[4] > 0, "danni +20% e la via si apre");

    // La lampada di Galileo, spenta: piu stamina, niente piu Galileo
    const float stamina = g.maxStamina;
    put(g.world.galileoSpot[2] + Vec3(1.5f, 0, 0));
    bot.idle(0.5f);
    rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_CONFESS, "Galileo ferma chi entra ai Miracoli");
    bot.skipTalk();
    rep.check(bot.choose(1) && g.story.galileo == GL_SNUFF, "si puo spegnere la lampada");
    bot.skipTalk();
    rep.check(g.maxStamina > stamina && g.npcs().size() == 3, "tempra +3 e Galileo sparisce");   // restano Ada, Tommaso, Bruno
    g.restAt(7);
    const int strong = find(K_KNIGHT);
    rep.check(strong > 0 && g.actors[strong].maxHp >= kindDef(K_KNIGHT).hp, "i cavalieri ci sono");

    // Senza Conte ne Galileo, fermando il Pendolo si diventa pietra
    g.bossDead[4] = true;
    g.spawnActors();
    g.mode = M_PLAY;
    atBell();
    interact();
    rep.check(bot.choose(0) && g.story.ending == END_STONE, "finale La Pietra");

    // Premere di continuo conferma (tasti e click al centro) non deve mai decidere nulla.
    {
        auto mash = [&](int dialogId) {
            bot.newGame();
            g.story.notes = 0x3FF;
            const StoryState before = g.story;
            g.openDialog(dialogId);
            for (int i = 0; i < 77; i++) {   // una pressione ogni 0,13 s per 10 s
                bot.in = GameInput();
                bot.in.confirm = bot.in.click = true;
                bot.in.mouseX = g.screenW * 0.5f;
                bot.in.mouseY = g.screenH * 0.5f;
                bot.step();
                bot.idle(0.12f);
            }
            return g.mode == M_DIALOG && g.story.kinzica == before.kinzica && g.story.count == before.count &&
                   g.story.galileo == before.galileo && g.story.ending == END_NONE;
        };
        rep.check(mash(DLG_KINZICA), "premendo di fretta non si decide per Kinzica");
        rep.check(mash(DLG_COUNT), "premendo di fretta non si decide per il Conte");
        rep.check(mash(DLG_CONFESS), "premendo di fretta non si spegne la lampada");
        rep.check(mash(DLG_FINAL), "premendo di fretta non si sceglie il finale");
        rep.check(bot.choose(3) && g.mode == M_PLAY && g.story.ending == END_NONE, "al Pendolo si puo dire non ancora");

        // Chi invece muove il mouse su una voce e clicca, sceglie.
        g.openDialog(DLG_FINAL);
        bot.skipTalk();
        bot.idle(0.5f);
        const std::vector<MenuRect> rects = g.menuRects(4);
        bot.in.mouseX = rects[3].x + rects[3].w * 0.5f;
        bot.in.mouseY = rects[3].y + rects[3].h * 0.5f;
        bot.in.mouseMoved = bot.in.click = true;
        bot.step();
        bot.in = GameInput();
        rep.check(g.mode == M_PLAY && g.story.ending == END_NONE, "il mouse mosso sulla voce e il click scelgono");
    }

    // I ricordi: la mano conta, si possono saltare, e una partita vecchia non ci ricasca.
    {
        g.newGame();
        Report* const trace = bot.trace;
        bot.trace = nullptr;
        rep.check(!bot.playMemory(false, 90) && g.memory == MEM_PROLOGUE && g.memoryBeat == 1, "senza darle la mano Nina aspetta");
        bot.trace = trace;
        bot.skipTalk();
        bot.in = GameInput();
        bot.in.pause = true;
        bot.step();
        rep.check(g.mode == M_PAUSE && g.menuItems().size() == 7, "in un ricordo la pausa offre di saltarlo");
        bot.in = GameInput();
        bot.in.down = true;
        bot.step();
        bot.in = GameInput();
        bot.in.confirm = true;
        bot.step();
        bot.in = GameInput();
        rep.check(!g.memory && g.mode == M_INTRO && g.story.hasSeen(SEEN_PROLOGUE), "saltando il prologo si arriva all'introduzione");

        bot.newGame();
        g.story.seen = 1u << SEEN_AWAKE;
        g.saveGame();
        static Game g3;
        g3.init(false);
        g3.world.releaseGeometry();
        g3.saveDir = dir;
        rep.check(g3.loadGame() && g3.story.hasSeen(SEEN_PROLOGUE), "una partita di prima del prologo non ricomincia dal 2019");
    }

    // I pesi in un altro ordine (Promessa, Voci, Ferro), con la bugia ad Ada.
    {
        bot.newGame();
        g.bossDead[0] = true;
        g.story.markSeen(SEEN_SABOTAGE);
        g.spawnActors();
        g.mode = M_PLAY;
        for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
        auto settle = [&] {
            bot.idle(5.0f);
            if (g.memory) bot.playMemory();
        };
        g.bossDead[1] = true;
        settle();
        rep.check(g.story.hasSeen(SEEN_MEM_SPIRES) && !g.arenaOpen(3) && g.mode == M_PLAY, "un peso solo non apre la via del Conte");
        put(g.world.adaSpot + Vec3(0, 0, -1.6f));
        interact();
        bot.skipTalk();
        put(g.world.tommasoSpot + Vec3(-1.6f, 0, 0));
        interact();
        bot.skipTalk();
        put(g.world.adaSpot + Vec3(0, 0, -1.6f));
        interact();
        const int echoes = g.echoes;
        rep.check(bot.choose(1) && g.story.ada == AD_LIE && g.echoes == echoes + 600 && g.maxFlasks == 5, "si puo mentire ad Ada");
        bot.skipTalk();
        if (g.memory) bot.playMemory();
        rep.check(g.story.hasSeen(SEEN_MEM_MARKET) && !g.arenaOpen(3), "due pesi non bastano");
        g.bossDead[2] = true;
        settle();
        rep.check(g.mode == M_DIALOG && g.dialog.id == DLG_WEIGHTS && g.arenaOpen(3), "con il terzo, in qualunque ordine, la via si apre");
        bot.skipTalk();
    }

    // Gli altri due finali, giocati.
    for (const int choice : {0, 1}) {
        bot.newGame();
        for (bool& d : g.bossDead) d = true;
        g.spawnActors();
        g.mode = M_PLAY;
        atBell();
        interact();
        const bool chosen = bot.choose(choice);
        const Ending expected = choice == 0 ? END_MEMORY : END_CYCLE;
        rep.check(chosen && g.mode == M_ENDING && g.story.ending == expected, choice == 0 ? "finale La Memoria" : "finale Il Ciclo");
        bot.idle(45.0f);
        bot.in.confirm = true;
        bot.step();
        rep.check(g.mode == M_TITLE, "e si torna al titolo");
    }
}

}  // namespace

// Quello che si vede deve colpire: durante il colpo la punta dell'arma disegnata sta su quella simulata.
static void testDrawnWeapon(Report& rep) {
    rep.line("\n== Arma disegnata e arma che colpisce (scarto massimo della punta durante il colpo) ==");
    if (!loadMotion(findAssets())) {
        rep.line("Movimenti registrati non caricati");
        rep.failures++;
        return;
    }
    for (int kind = 0; kind < K_COUNT; kind++) {
        const KindDef& d = kindDef((Kind)kind);
        if (d.attacks.empty()) continue;
        std::string line = d.name;
        line += ":";
        for (int i = 0; i < (int)d.attacks.size(); i++) {
            const Attack& atk = d.attacks[i];
            float worst = 0;
            for (int s = 0; s <= 6; s++) {
                Actor a = makeActor((Kind)kind, {}, 0.7f);
                a.state = ST_ATTACK;
                a.attack = i;
                a.t = atk.windup + atk.active * s / 6.0f;
                a.dur = atk.windup + atk.active + atk.recover;
                worst = maxf(worst, weaponDrift(a, 1.0f));
            }
            const bool cuts = atk.type == AT_MELEE || atk.type == AT_CHARGE || atk.type == AT_SHOCK || atk.type == AT_LEAP ||
                              atk.type == AT_PLUNGE || atk.type == AT_RIPOSTE;
            char one[48];
            const bool bad = cuts && worst > 0.25f * d.scale;
            snprintf(one, sizeof(one), " %.2f%s", worst, bad ? "!" : cuts ? "" : "m");
            line += one;
            if (bad) rep.failures++;
        }
        rep.line("%s", line.c_str());
    }
    rep.line("(metri; 'm' = magia, l'arma non colpisce; '!' = oltre 0.25 m per unita di taglia)");
}

// Elia a 60 fotogrammi al secondo attraverso colpi, ferite, schivata e passo: niente strappi.
static void testMotion(Report& rep) {
    rep.line("\n== Movimenti senza strappi (salto massimo per fotogramma: bacino / testa / mano, in metri) ==");
    if (!loadMotion(findAssets())) return;
    struct Step {
        const char* name;
        float seconds;
        State state;
        int attack;
        float dur, speed;
    };
    const KindDef& d = kindDef(K_PLAYER);
    auto length_of = [&](int i, float recovery) {
        return d.attacks[i].windup + d.attacks[i].active + d.attacks[i].recover * recovery;
    };
    const Step steps[] = {
        {"fermo", 0.6f, ST_IDLE, -1, 0, 0},
        {"primo colpo", length_of(PA_LIGHT1, 0.5f), ST_ATTACK, PA_LIGHT1, 0, 0},
        {"secondo colpo", length_of(PA_LIGHT2, 0.4f), ST_ATTACK, PA_LIGHT2, 0, 0},
        {"colpito", 0.2f, ST_HURT, -1, 0.4f, 0},
        {"colpito di nuovo", 0.4f, ST_HURT, -1, 0.4f, 0},
        {"schivata", 0.6f, ST_ROLL, -1, 0.6f, 0},
        {"passo", 1.6f, ST_IDLE, -1, 0, 2.4f},
        {"corsa", 1.6f, ST_IDLE, -1, 0, 5.1f},
        {"scatto", 1.6f, ST_IDLE, -1, 0, 7.6f},
    };
    AnimState state;
    Actor a = makeActor(K_PLAYER, {}, 0);
    float time = 1.0f;
    const float dt = 1.0f / 60.0f;
    Vec3 previous[5], was[5];
    bool first = true;
    for (const Step& s : steps) {
        a.state = s.state;
        a.attack = s.attack;
        a.dur = s.dur > 0 ? s.dur : s.seconds;
        a.speed = s.speed;
        a.moveDir = s.state == ST_ROLL ? yawDir(a.yaw) : Vec3();
        float jump[3] = {0, 0, 0}, slide = 0;
        int planted = 0;
        for (a.t = 0; a.t < s.seconds; a.t += dt, time += dt) {
            a.pos += yawDir(a.yaw) * (s.speed * dt);
            a.prevPos = a.pos - yawDir(a.yaw) * (s.speed * kStep);
            Vec3 j[5];
            if (!motionSample(a, time, state, j)) return;
            Vec3 rel[5];
            for (int i = 0; i < 5; i++) rel[i] = j[i] - a.pos;
            if (!first) {
                for (int i = 0; i < 3; i++) jump[i] = maxf(jump[i], length(rel[i] - previous[i]));
                const int foot = rel[3].y < rel[4].y ? 3 : 4;
                if (s.speed > 0 && rel[foot].y < 0.085f && a.t > 0.6f) {
                    slide += length(Vec3(j[foot].x - was[foot].x, 0, j[foot].z - was[foot].z)) / dt;
                    planted++;
                }
            }
            for (int i = 0; i < 5; i++) previous[i] = rel[i], was[i] = j[i];
            first = false;
        }
        const bool bad = jump[0] > 0.22f || jump[1] > 0.30f;
        char note[64] = "";
        if (planted) snprintf(note, sizeof(note), "  il piede d'appoggio scivola a %.1f m/s su %.1f", slide / planted, s.speed);
        rep.line("%-18s %.2f / %.2f / %.2f%s%s", s.name, jump[0], jump[1], jump[2], bad ? "  STRAPPO" : "", note);
        if (bad) rep.failures++;
    }
}

int runTests(const std::wstring& dir) {
    CreateDirectoryW(dir.c_str(), nullptr);
    Report rep;
    rep.f = _wfopen((dir + L"\\test_report.txt").c_str(), L"wb");
    if (!rep.f) return 2;
    testReach(rep);
    testDefence(rep);
    testTechniques(rep, dir);
    testLanterns(rep);
    testInput(rep);
    testBossDeath(rep);
    testGame(rep, dir);
    testStory(rep, dir);
    testDrawnWeapon(rep);
    testMotion(rep);
    rep.line("\nRisultato: %d controlli falliti", rep.failures);
    fclose(rep.f);
    return rep.failures ? 1 : 0;
}

// I quattro ricordi del 2019 fotografati mentre il bot li gioca, e la gente di oggi.
int runMemories(const std::wstring& dir) {
    CreateDirectoryW(dir.c_str(), nullptr);
    logOpen(dir + L"\\shots.log");
    Window window;
    if (!window.create(L"Vespro ricordi", 1600, 900, false)) return 1;
    static Renderer r;
    if (!r.init(window.hwnd, 1600, 900)) return 2;
    if (!r.load(findAssets(), appDataDir() + L"\\shaders", [&](const char* text, float amount) {
            window.pump();
            r.loadingFrame(text, amount);
        }))
        return 3;
    static Game g;
    g.init(false);
    g.god = true;
    loadCharacters(r, findAssets());
    uploadWorld(r, g.world);
    g.world.releaseGeometry();
    r.applySettings(g.settings.gfx);
    Bot bot{g, {}};
    g.screenW = 1600;
    g.screenH = 900;

    int count = 0;
    auto shot = [&](const std::string& name) {
        window.pump();
        r.resetHistory();
        for (int i = 0; i < 24; i++) {
            drawFrame(g, r, 1.0f, kStep);
            r.present(false);
        }
        drawFrame(g, r, 1.0f, kStep);
        wchar_t file[96];
        swprintf(file, 96, L"%02d_%hs.png", ++count, name.c_str());
        r.screenshot(dir + L"\\" + file);
        r.present(false);
    };
    auto look = [&](const Vec3& eye, const Vec3& target, const std::string& name) {
        g.photoCam = true;
        g.photoEye = eye;
        g.photoTarget = target;
        shot(name);
        g.photoCam = false;
    };
    std::vector<long> done;
    auto once = [&](long key) {
        for (long k : done)
            if (k == key) return false;
        done.push_back(key);
        return true;
    };
    bot.each = [&] {
        g.makeCamera(1.0f, kStep);
        const std::string tag = "r" + std::to_string(g.memory) + "_t" + std::to_string(g.memoryBeat);
        const Actor& p = g.player();
        if (g.mode == M_DIALOG) {
            if (once(10000 + g.dialog.id)) {
                g.dialogTime = 3.0f;   // la battuta per intero
                shot(tag + "_dialogo");
            }
            return;
        }
        if (g.fallTime >= 0) {
            const float at[6] = {1.6f, 2.7f, 3.8f, 4.6f, 5.25f, 6.4f};
            for (int i = 0; i < 6; i++)
                if (g.fallTime >= at[i] && once(30000 + i)) shot("caduta_" + std::to_string(i));
            return;
        }
        const bool hand = g.holding && distXZ(p.pos, g.nina.pos) < 1.3f;
        if (hand && g.nina.speed > 1.0f && g.handsJoined() && once(20000 + g.memory * 100 + g.memoryBeat)) {
            shot(tag + "_in_cammino");
            const Vec3 mid = (p.pos + g.nina.pos) * 0.5f;
            look(mid + yawDir(p.yaw) * 2.7f + Vec3(0, 1.45f, 0), mid + Vec3(0, 0.85f, 0), tag + "_mano_davanti");
        }
        Vec3 spot;
        bool needs = false, press = false;
        if (g.memorySpot(spot, needs, press) && distXZ(p.pos, spot) < 4.0f && once(40000 + g.memory * 100 + g.memoryBeat)) shot(tag + "_arrivo");
    };

    // Il prologo, poi gli altri tre ricordi avviati dalla citta di oggi.
    g.newGame();
    bot.playMemory();
    bot.skipTalk();
    const int others[3] = {MEM_SPIRES, MEM_MARKET, MEM_FALL};
    for (int id : others) {
        g.spawnActors();
        g.mode = M_PLAY;
        for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
        g.startMemory(id);
        bot.playMemory();
    }

    // La gente di oggi.
    g.story.ada = AD_ASKED;
    g.story.bruno = BR_ASKED;
    g.story.lumini = 2;
    g.story.markSeen(SEEN_SABOTAGE);
    g.bossDead[0] = true;
    g.spawnActors();
    g.mode = M_PLAY;
    g.banner.clear();
    g.bannerTime = g.toastTime = g.barkTime = 0;
    for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
    auto visit = [&](const Vec3& at, const Vec3& from, const std::string& name) {
        Actor& p = g.player();
        const Vec3 near_ = g.world.openSpot(P2(at + from * 1.6f), 0.45f, 6.0f);
        p.pos = p.prevPos = {near_.x, g.world.ground(near_.x, near_.z), near_.z};
        p.yaw = p.prevYaw = yawOf(at - near_);
        bot.idle(0.5f);
        g.mode = M_PLAY;
        look(at + from * 2.6f + Vec3(from.z * 1.1f, 1.55f, -from.x * 1.1f), at + Vec3(0, 0.95f, 0), name);
    };
    visit(g.world.adaSpot, {-1, 0, 0}, "ada");
    visit(g.world.brunoSpot, {0, 0, 1}, "bruno");
    visit(g.world.tommasoSpot, {1, 0, 0}, "tommaso");
    visit(g.world.brunoLights[0], {0, 0, 1}, "lumino_spento");
    visit(g.world.brunoLights[1], {0, 0, 1}, "lumino_acceso");
    visit(g.world.ghostSpots[1], {0, 0, -1}, "apparizione");
    // La carta: a meta partita, e come si sceglie un lumino.
    g.photoCam = false;
    g.story.ada = AD_ASKED;
    g.story.bruno = BR_ASKED;
    g.story.lumini = 1;
    g.bossDead[0] = true;
    g.lanternMask = 0x35F;
    g.mode = M_MAP;
    shot("mappa");
    g.mode = M_TRAVEL;
    g.menuSel = 5;
    shot("viaggio");
    return 0;
}

// Le scene "registrate": titolo, introduzione, dialoghi e finali, per controllare le inquadrature.
int runScenes(const std::wstring& dir) {
    CreateDirectoryW(dir.c_str(), nullptr);
    logOpen(dir + L"\\scene.log");
    Window window;
    if (!window.create(L"Vespro scene", 1280, 720, false)) return 1;
    static Renderer r;
    if (!r.init(window.hwnd, 1280, 720)) return 2;
    if (!r.load(findAssets(), appDataDir() + L"\\shaders", [&](const char* text, float amount) {
            window.pump();
            r.loadingFrame(text, amount);
        }))
        return 3;
    static Game g;
    g.init(false);
    g.god = true;
    loadCharacters(r, findAssets());
    uploadWorld(r, g.world);
    g.world.releaseGeometry();
    r.applySettings(g.settings.gfx);
    Bot bot{g, {}};
    g.screenW = 1280;
    g.screenH = 720;
    auto shot = [&](const std::string& name) {
        window.pump();
        g.fade = g.bannerTime = g.toastTime = 0;
        r.resetHistory();
        for (int i = 0; i < 12; i++) {
            g.time += kStep;   // visi e movimenti si assestano
            drawFrame(g, r, 1.0f, kStep);
            r.present(false);
        }
        drawFrame(g, r, 1.0f, kStep);
        r.screenshot(dir + L"\\" + std::wstring(name.begin(), name.end()) + L".png");
        r.present(false);
    };

    g.mode = M_TITLE;
    const float phase[3] = {42.84f, 0.0f, 14.28f};   // i due estremi e il centro dell'oscillazione
    for (int i = 0; i < 3; i++) {
        g.time = phase[i];
        shot("a_titolo_" + std::to_string(i));
    }

    g.newGame();
    bot.playMemory();
    const std::vector<IntroShot>& shots = introShots();
    for (int i = 0; i < (int)shots.size() && g.mode == M_INTRO; i++) {
        const float at[3] = {0.05f, 0.5f, 0.95f};
        for (int k = 0; k < 3; k++) {
            g.introShot = i;
            g.introTime = shots[i].duration * at[k];
            g.shake = 0;
            shot("b_intro_" + std::to_string(i) + "_" + std::to_string(k));
        }
    }
    bot.in = GameInput();
    bot.in.back = true;   // si salta il resto: parte il dialogo del risveglio
    bot.step();
    bot.in = GameInput();
    g.dialogTime = 1.0f;
    shot("c_risveglio");
    for (int i = 0; i < 4; i++) {   // i primi piani: chi parla e le prime battute
        g.dialogLine = i;
        g.dialogTime = i ? 0.6f : 1.2f;
        shot("p_risveglio_" + std::to_string(i));
    }

    // I dialoghi con la gente di oggi, avvicinandosi da quattro lati.
    struct Talk {
        const char* name;
        int id;
        Vec3 pos;
    };
    g.story.ada = AD_ASKED;
    g.story.bruno = BR_ASKED;
    g.bossDead[3] = true;
    const Arena& count = g.world.arenas[3];
    const Talk talks[] = {
        {"galileo0", DLG_GALILEO, g.world.galileoSpot[0]}, {"galileo1", DLG_GALILEO, g.world.galileoSpot[1]},
        {"galileo2", DLG_GALILEO, g.world.galileoSpot[2]}, {"kinzica", DLG_KINZICA, g.world.kinzicaSpot},
        {"conte", DLG_COUNT, {count.x, 0, count.z + 4}},   {"ada", DLG_ADA, g.world.adaSpot},
        {"tommaso", DLG_TOMMASO, g.world.tommasoSpot},     {"bruno", DLG_BRUNO, g.world.brunoSpot},
    };
    for (const Talk& t : talks) {
        for (int k = 0; k < 4; k++) {
            g.spawnActors();
            for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
            Actor& p = g.player();
            const Vec3 near_ = g.world.openSpot(P2(t.pos + yawDir(k * PI * 0.5f) * 1.8f), 0.45f, 6.0f);
            p.pos = p.prevPos = {near_.x, 0, near_.z};
            p.yaw = p.prevYaw = yawOf(t.pos - near_);
            g.mode = M_PLAY;
            g.openDialog(t.id, &t.pos);
            g.dialogTime = 1.0f;
            logf("%s %d: occhio %.1f %.1f %.1f", t.name, k, g.dialogEye.x, g.dialogEye.y, g.dialogEye.z);
            shot(std::string("d_") + t.name + "_" + std::to_string(k));
            for (int i = 0; k == 0 && i < 3 && i < (int)g.dialog.lines.size(); i++) {
                g.dialogLine = i;
                g.dialogTime = i ? 0.6f : 1.2f;
                shot(std::string("p_") + t.name + "_" + std::to_string(i));
            }
            g.dialogLine = 0;
            if (k == 0 && !g.dialog.options.empty()) {   // la riga della scelta, con i pulsanti
                g.openDialog(t.id, &t.pos);
                g.dialogLine = (int)g.dialog.lines.size() - 1;
                g.dialogTime = 3.0f;
                shot(std::string("s_") + t.name);
            }
        }
    }

    for (int choice = 0; choice < 2; choice++) {
        g.finishStory(choice);
        const float at[3] = {0.5f, 8.0f, 16.0f};
        for (int k = 0; k < 3; k++) {
            g.endTime = at[k];
            shot("e_finale_" + std::to_string(choice) + "_" + std::to_string(k));
        }
    }
    return 0;
}

int runShots(const std::wstring& dir, bool onlyTechniques) {
    CreateDirectoryW(dir.c_str(), nullptr);
    logOpen(dir + L"\\shots.log");
    Window window;
    if (!window.create(L"Vespro shots", 1280, 720, false)) return 1;
    static Renderer r;
    if (!r.init(window.hwnd, 1280, 720)) return 2;
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    if (!r.load(findAssets(), appDataDir() + L"\\shaders", [&](const char* text, float amount) {
            window.pump();
            r.loadingFrame(text, amount);
        }))
        return 3;
    r.finish();
    QueryPerformanceCounter(&b);
    logf("Caricamento: %.1f s", (double)(b.QuadPart - a.QuadPart) / f.QuadPart);
    static Game g;
    g.init(false);
    g.god = true;
    loadCharacters(r, findAssets());
    uploadWorld(r, g.world);
    g.world.releaseGeometry();
    r.applySettings(g.settings.gfx);
    Bot bot{g, {}};
    g.screenW = 1280;
    g.screenH = 720;

    auto run = [&](float seconds) {
        for (int i = 0; i < (int)(seconds / kStep); i++) {
            bot.step();
            g.makeCamera(1.0f, kStep);   // fa avanzare lo smorzamento della camera
        }
    };
    // Qualche fotogramma di riscaldamento, così anti-aliasing temporale e riflessi hanno uno storico.
    auto shot = [&](const wchar_t* name) {
        r.resetHistory();
        for (int i = 0; i < (onlyTechniques ? 6 : 24); i++) {
            drawFrame(g, r, 1.0f, kStep);
            r.present(false);
        }
        drawFrame(g, r, 1.0f, kStep);
        r.screenshot(dir + L"\\" + name + L".png");
        r.present(false);
    };
    auto teleport = [&](float x, float z, float yaw) {
        Actor& p = g.player();
        p.pos = p.prevPos = {x, g.world.ground(x, z), z};
        p.yaw = p.prevYaw = yaw;
        g.camYaw = yaw;
        g.camPitch = 0.22f;
    };
    auto measure = [&](const char* label) {
        // Con un altro gioco aperto i tempi non valgono nulla e il carico lo rallenterebbe.
        if (GetEnvironmentVariableW(L"VESPRO_SENZA_TEMPI", nullptr, 0) > 0) return;
        for (int i = 0; i < 40; i++) {
            drawFrame(g, r, 1.0f, kStep);
            r.present(false);
        }
        r.finish();
        LARGE_INTEGER t0, t1;
        QueryPerformanceCounter(&t0);
        for (int i = 0; i < 200; i++) {
            drawFrame(g, r, 1.0f, kStep);
            r.present(false);
        }
        r.finish();
        QueryPerformanceCounter(&t1);
        logf("%s (%dx%d): %.2f ms per fotogramma", label, r.width(), r.height(),
             1000.0 * (t1.QuadPart - t0.QuadPart) / f.QuadPart / 200.0);
        for (const GpuTiming& t : r.timings()) logf("    %-12s %.2f ms", t.name, t.ms);
    };

    // Tecniche e oggetti fragili: barile o giara, schegge, colpo in carica, onda.
    auto techniqueShots = [&]() {
        g.spawnActors();
        g.mode = M_PLAY;
        g.god = true;
        g.activeBoss = g.lockTarget = -1;
        bot.in = GameInput();
        for (const Prop& prop : g.world.props) {
            if (prop.pos.z < 15 || prop.pos.z > 90) continue;
            const Vec3 at = prop.pos;
            for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
            g.player().state = ST_IDLE;
            teleport(at.x + 0.9f, at.z - 2.2f, 0);
            run(1.0f);
            shot(L"20_giara");
            teleport(at.x - 0.55f, at.z - 1.2f, 0);
            run(0.5f);
            bot.in.light = true;
            run(0.55f);
            shot(L"21_schegge");
            run(1.5f);
            teleport(0, at.z, 0);
            g.camYaw = -0.6f;   // di tre quarti, per vedere la lama
            run(0.6f);
            bot.in.heavyHeld = true;
            bot.in.heavy = true;
            run(0.85f);
            shot(L"22_carica");
            bot.in.heavyHeld = false;
            run(1.6f);
            g.fervor = 100;
            bot.in.art = true;
            run(0.62f);
            shot(L"23_onda");
            logf("Onda: fervore %.0f, proiettili %d, stato %d", g.fervor, (int)g.projectiles.size(), (int)g.player().state);

            run(2.0f);
            teleport(0, at.z, 0);
            g.camYaw = 1.2f;
            bot.in.crouch = true;
            run(1.0f);
            shot(L"24_accovacciato");
            bot.in.moveY = 1;
            // Disegnando a ogni passo il mantello viene simulato come in partita.
            for (int i = 1; i <= 100; i++) {
                bot.step();
                g.makeCamera(1.0f, kStep);
                drawFrame(g, r, 1.0f, kStep);
                r.present(false);
                if (i == 33 || i == 100) {
                    r.screenshot(dir + (i == 33 ? L"\\25_accovacciato_passo.png" : L"\\25b_accovacciato_passo.png"));
                    r.present(false);
                }
            }
            bot.in.moveY = 0;
            bot.in.crouch = true;
            run(1.0f);

            bot.in.moveX = 1;
            bot.in.dodge = true;
            run(0.05f);
            g.damage(0, 30, 10, g.player().pos + Vec3(0, 0, 1), DF_MELEE, 1);
            bot.in.moveX = 0;
            run(0.45f);
            shot(L"26_schivata_perfetta");
            logf("Schivata: lenta %.2f, spinta %.2f", g.slowTime, g.boostTime);
            run(2.0f);
            break;
        }
        // In piedi sul masso basso più vicino alla partenza.
        int best = -1;
        for (int i = 0; i < (int)g.world.colliders.size(); i++) {
            const Collider& c = g.world.colliders[i];
            bool isProp = false;
            for (const Prop& prop : g.world.props) isProp = isProp || prop.collider == i;
            if (isProp || !c.circle || !c.enabled || c.height > 1.2f || c.height < 0.6f || c.z < 12 || c.z > 95) continue;
            if (best < 0 || c.radius > g.world.colliders[best].radius) best = i;
        }
        if (best >= 0) {
            const Collider c = g.world.colliders[best];
            teleport(c.x, c.z, 0);
            g.player().pos.y = g.player().prevPos.y = g.world.ground(c.x, c.z) + c.height;
            g.player().air = c.height;
            g.camYaw = 1.4f;
            g.camPitch = 0.1f;
            run(1.0f);
            shot(L"27_sul_masso");
            logf("Masso: raggio %.2f alto %.2f, piedi a %.2f", c.radius, c.height, g.player().air);
        } else {
            logf("Nessun masso basso nella brughiera");
        }
    };
    if (onlyTechniques) {
        bot.newGame();
        run(5.0f);
        techniqueShots();
        r.shutdown();
        window.destroy();
        return 0;
    }

    run(1.5f);
    shot(L"01_titolo");
    g.menuSel = g.hasSave() ? 2 : 1;
    shot(L"01b_titolo_difficolta");
    g.menuSel = 0;
    // L'introduzione, un'inquadratura alla volta.
    g.newGame();
    if (g.memory) g.endMemory();   // dal prologo all'introduzione
    const int intros = (int)introShots().size();
    for (int i = 0; i < intros; i++) {
        g.introShot = i;
        g.introTime = 0;
        run(i == kIntroBlast ? 1.6f : introShots()[i].duration * 0.6f);
        g.introShot = i;
        wchar_t name[32];
        swprintf(name, 32, L"02_intro_%d", i);
        shot(name);
    }
    bot.in.back = true;
    bot.step();
    bot.in = GameInput();
    run(0.5f);
    shot(L"03_risveglio");
    bot.skipTalk();
    run(1.2f);
    shot(L"04_corso");
    // Stessa inquadratura con tutti gli effetti spenti: verifica che ogni opzione funzioni.
    GraphicsSettings off = g.settings.gfx;
    off.shadows = 0;
    off.textures = off.parallax = off.ssao = off.ssr = off.volumetric = off.taa = off.fxaa = false;
    off.bloom = off.fog = off.vignette = off.dynamicLights = false;
    off.grass = 0;
    off.renderScale = 50;
    r.applySettings(off);
    shot(L"04b_effetti_spenti");
    r.applySettings(g.settings.gfx);

    auto look = [&](float x, float z, float yaw, float pitch, const wchar_t* name) {
        teleport(x, z, yaw);
        g.camPitch = pitch;
        g.lockTarget = -1;
        g.activeBoss = -1;
        g.hazards.clear();
        g.projectiles.clear();
        g.rings.clear();
        for (Actor& a : g.actors)
            if (a.kind != K_PLAYER) a.aggro = false;
        g.setArenaWalls();
        run(1.6f);
        bot.skipTalk();
        g.barkTime = g.bannerTime = g.toastTime = 0;
        shot(name);
    };
    // Un nemico qualunque, il piu vicino alla partenza: lo si affronta da due passi e mezzo.
    {
        int foe = -1;
        for (int i = 1; i < (int)g.actors.size(); i++)
            if (!kindDef(g.actors[i].kind).boss && (foe < 0 || distXZ(g.actors[i].pos, g.world.start) < distXZ(g.actors[foe].pos, g.world.start)))
                foe = i;
        if (foe >= 0) {
            const Vec3 e = g.actors[foe].pos;
            const Vec3 at = g.world.openSpot({e.x + 2.6f, e.z}, 0.5f);
            teleport(at.x, at.z, yawOf(e - at));
            g.god = true;
            run(0.5f);
            bot.skipTalk();
            bot.in.lock = true;
            run(0.9f);
            shot(L"05_scordato");
            bot.in.light = true;
            run(0.27f);
            shot(L"06_attacco");
            g.god = false;
        }
    }
    // Si entra nell'arena k e si guarda il duello in due momenti.
    auto duel = [&](int k, const std::wstring& name) {
        for (int i = 0; i < kArenas; i++) g.bossDead[i] = i < k;
        g.story.ada = AD_TRUTH;
        g.story.count = CT_NAMES;
        for (auto s : {SEEN_MEM_SPIRES, SEEN_MEM_MARKET, SEEN_MEM_FALL, SEEN_WEIGHTS, SEEN_SABOTAGE}) g.story.markSeen(s);
        g.spawnActors();
        g.mode = M_PLAY;
        g.god = true;
        g.hazards.clear();
        g.projectiles.clear();
        g.rings.clear();
        const Arena& a = g.world.arenas[k];
        const Vec3 boss(a.bossX, 0, a.bossZ);
        Vec3 to = Vec3(a.x, 0, a.z) - boss;
        if (length(to) < 1.0f) to = yawDir(a.bossYaw);
        const Vec3 at = boss + normalize(to) * 7.0f;
        teleport(at.x, at.z, yawOf(boss - at));
        run(0.6f);
        bot.skipTalk();
        bot.in.lock = true;
        run(1.8f);
        g.barkTime = g.bannerTime = g.toastTime = 0;
        shot((name + L"_a").c_str());
        run(1.3f);
        bot.skipTalk();
        shot((name + L"_b").c_str());
        // Gli avvisi a terra (cerchi prima del colpo e onde) devono leggersi sul selciato.
        const Vec3 mid = (boss + g.player().pos) * 0.5f;
        g.hazards.push_back({{mid.x - 2.6f, g.world.ground(mid.x, mid.z), mid.z}, 2.0f, 1.4f, 0, 1, false, {0.7f, 0.25f, 1.0f}, g.bossActor[k]});
        g.hazards.push_back({{mid.x + 2.6f, g.world.ground(mid.x, mid.z), mid.z}, 2.0f, 1.4f, 0, 1, false, {1.0f, 0.35f, 0.1f}, g.bossActor[k]});
        g.rings.push_back({g.player().pos, 3.5f, 0.01f, 9.0f, 1, false, {1.0f, 0.75f, 0.3f}, g.bossActor[k]});
        run(0.7f);
        shot((name + L"_avvisi").c_str());
        g.hazards.clear();
        g.rings.clear();
        g.god = false;
    };
    look(0, 62, 0.0f, 0.10f, L"07_lungarno");
    look(12, 100, -0.35f, 0.06f, L"08_arno");
    look(-18, 99, -1.2f, 0.20f, L"09_verbale");
    look(17.5f, 71, 1.45f, 0.18f, L"10_kinzica");
    look(-3.6f, 34, 0.0f, 0.15f, L"11_bambina");
    duel(0, L"12_boss1");
    look(0, 156, 0, 0.12f, L"13_borgo");
    duel(1, L"14_boss2");
    duel(2, L"14b_boss3");
    duel(3, L"14c_boss4");
    // Il Conte vinto e la sua scelta.
    g.bossDead[0] = g.bossDead[1] = true;
    g.story.markSeen(SEEN_SABOTAGE);
    g.story.count = CT_NONE;
    g.curLantern = 3;
    g.spawnActors();
    g.mode = M_PLAY;
    teleport(0, 256, 0);
    g.countOffered = false;
    run(4.6f);
    for (int i = 0; i < 3; i++) {   // fino alle voci della scelta
        g.dialogLine = (int)g.dialog.lines.size() - 1;
        run(0.2f);
    }
    shot(L"15_scelta_conte");
    g.mode = M_PLAY;
    g.story.count = CT_NAMES;
    look(-11, 256, -1.55f, 0.02f, L"16_muda");
    look(0, 292, 0, 0.10f, L"17_santa_maria");
    look(0, 322, 0, 0.02f, L"18_miracoli");
    look(-3, 357, 0.1f, 0.12f, L"19_galileo");
    g.story.galileo = GL_LISTEN;
    duel(4, L"20_pendente");
    g.god = true;
    if (g.bossActor[4] >= 0) g.actors[g.bossActor[4]].hp = g.actors[g.bossActor[4]].maxHp * 0.45f;
    run(3.6f);
    shot(L"21_pendente_fase2");
    g.story.count = CT_HUNGER;
    run(0.5f);
    shot(L"21b_cielo_rosso");
    g.story.count = CT_NAMES;
    g.god = false;

    bot.in.pause = true;
    bot.step();
    shot(L"22_pausa");
    g.story.notes = 0x3FF;
    g.mode = M_JOURNAL;
    g.menuSel = 2;
    shot(L"23_diario");
    g.openNote = 0;
    for (int i = 1; i < NT_COUNT; i++)
        if (strlen(noteText(i).body) > strlen(noteText(g.openNote).body)) g.openNote = i;
    g.noteReturn = M_JOURNAL;
    g.mode = M_NOTE;
    shot(L"24_frammento");
    g.mode = M_OPTIONS;
    g.returnMode = M_PAUSE;
    shot(L"25_opzioni");
    g.menuSel = 10;
    shot(L"25c_opzioni_difficolta");
    g.menuSel = 0;
    g.mode = M_GRAPHICS;
    shot(L"25b_effetti_grafici");
    g.mode = M_CONTROLS;
    shot(L"26_comandi");
    g.mode = M_TECHNIQUES;
    shot(L"26b_tecniche");
    g.god = false;
    g.mode = M_PLAY;
    g.damage(0, 100000, 0, g.player().pos + yawDir(g.player().yaw), DF_UNPARRYABLE, 1);
    run(2.6f);
    shot(L"27_morte");
    run(3.0f);
    g.restAt(1);
    run(1.0f);
    shot(L"28_lumino");
    for (bool& d : g.bossDead) d = true;
    g.spawnActors();
    g.mode = M_PLAY;
    look(0, 403, 0, 0.0f, L"29_torre");
    g.story.kinzica = KZ_HELPED;
    g.story.ending = END_GIFT;
    g.mode = M_ENDING;
    g.endTime = 0;
    g.dawn = 0;
    run(12.0f);
    shot(L"30_dono_torre_dritta");
    run(11.0f);
    shot(L"31_dono_fine");
    for (const auto& end : {std::make_pair(END_MEMORY, std::wstring(L"31b_memoria")), std::make_pair(END_STONE, std::wstring(L"31c_pietra")),
                            std::make_pair(END_CYCLE, std::wstring(L"31d_ciclo"))}) {
        g.story.ending = end.first;
        g.story.kinzica = end.first == END_MEMORY ? KZ_HELPED : KZ_NONE;
        g.story.count = end.first == END_MEMORY ? CT_NAMES : CT_HUNGER;
        g.story.galileo = end.first == END_STONE ? GL_SNUFF : GL_LISTEN;
        g.mode = M_ENDING;
        g.endTime = 0;
        g.dawn = 0;
        run(23.0f);
        shot(end.second.c_str());
    }

    g.mode = M_PLAY;
    g.dawn = 0;   // nel gioco la azzerano titolo, nuova partita e continua
    g.story = StoryState();
    g.story.markSeen(SEEN_AWAKE);
    for (bool& d : g.bossDead) d = false;
    g.curLantern = 0;
    g.spawnActors();
    techniqueShots();
    teleport(0, 62, 0);
    run(1.0f);
    measure("Lungarno");
    // Scena più pesante (ultimo boss, fase 2) e brughiera alla risoluzione reale dello schermo.
    int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
    r.resize(sw, sh);
    g.screenW = sw;
    g.screenH = sh;
    teleport(0, 62, 0);
    run(1.0f);
    bot.skipTalk();
    measure("Lungarno nativa");
    shot(L"32_lungarno_nativa");
    for (int k = 0; k < 5; k++) g.bossDead[k] = k < 4;
    g.memory = MEM_NONE;
    g.story.count = CT_NAMES;
    g.curLantern = 5;
    g.story.markSeen(SEEN_PENDENTE);
    g.spawnActors();
    g.mode = M_PLAY;
    g.god = true;
    teleport(0, 371, 0);
    run(0.6f);
    bot.skipTalk();
    bot.in.lock = true;
    run(1.8f);
    if (g.bossActor[4] >= 0) g.actors[g.bossActor[4]].hp = g.actors[g.bossActor[4]].maxHp * 0.45f;
    run(3.6f);
    measure("Boss finale nativa");
    shot(L"33_boss_finale_nativa");
    r.shutdown();
    window.destroy();
    return 0;
}

// La citta vera, strada per strada: fotografie ogni pochi metri nelle due direzioni, piu alcune vedute dall'alto.
//   Vespro.exe --citta <cartella> [passo in metri]
int runCity(const std::wstring& dir, float every) {
    CreateDirectoryW(dir.c_str(), nullptr);
    logOpen(dir + L"\\citta.log");
    Window window;
    if (!window.create(L"Vespro citta", 1280, 720, false)) return 1;
    static Renderer r;
    if (!r.init(window.hwnd, 1280, 720)) return 2;
    LARGE_INTEGER f, a, b;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&a);
    if (!r.load(findAssets(), appDataDir() + L"\\shaders", [&](const char* text, float amount) {
            window.pump();
            r.loadingFrame(text, amount);
        }))
        return 3;
    static Game g;
    g.init(false);
    g.god = true;
    // Con VESPRO_REALE le foto si fanno nello stile realistico.
    if (GetEnvironmentVariableW(L"VESPRO_REALE", nullptr, 0) > 0) g.settings.gfx.cartoon = false;
    loadCharacters(r, findAssets());
    uploadWorld(r, g.world);
    g.world.releaseGeometry();
    r.applySettings(g.settings.gfx);
    r.finish();
    QueryPerformanceCounter(&b);
    logf("Caricamento: %.1f s", (double)(b.QuadPart - a.QuadPart) / f.QuadPart);
    g.screenW = 1280;
    g.screenH = 720;
    g.newGame();
    if (g.memory) g.endMemory();
    g.mode = M_PLAY;
    g.fade = 0;
    g.story.markSeen(SEEN_AWAKE);
    for (Actor& actor : g.actors) actor.active = false;
    g.photoCam = true;

    auto shot = [&](const std::wstring& name, const Vec3& eye, const Vec3& target) {
        window.pump();
        Actor& p = g.player();
        p.pos = p.prevPos = {target.x, 0, target.z};
        g.photoEye = eye;
        g.photoTarget = target;
        g.fade = g.barkTime = g.bannerTime = g.toastTime = 0;
        g.mode = M_PLAY;
        r.resetHistory();
        for (int i = 0; i < 10; i++) {
            drawFrame(g, r, 1.0f, kStep);
            r.present(false);
        }
        drawFrame(g, r, 1.0f, kStep);
        r.screenshot(dir + L"\\" + name + L".png");
        r.present(false);
    };
    // Vedute dall'alto: controllano la pianta e che nessun edificio sia tagliato.
    const struct {
        const wchar_t* name;
        Vec3 eye, target;
    } views[] = {
        {L"alto_00_ponte", {120, 70, -110}, {10, 0, -5}},        {L"alto_01_lungarno", {20, 55, 40}, {-150, 0, -40}},
        {L"alto_02_borgo", {110, 60, 90}, {30, 0, 190}},         {L"alto_03_cavalieri", {-60, 75, 280}, {-120, 0, 390}},
        {L"alto_04_miracoli", {-330, 110, 650}, {-500, 0, 830}}, {L"alto_05_torre", {-440, 30, 720}, {-408, 26, 779}},
        {L"alto_06_spina", {-360, 35, -10}, {-410, 4, -95}},     {L"alto_07_cittadella", {-800, 60, -150}, {-890, 0, -240}},
        {L"alto_08_citta", {260, 260, -330}, {-200, 0, 260}},    {L"alto_09_sanpaolo", {-610, 45, -270}, {-690, 5, -350}},
    };
    // Solo i monumenti, da terra e da vicino (--monumenti).
    if (every < 0) {
        const struct {
            const wchar_t* name;
            Vec3 eye, target;
        } close_[] = {
            {L"01_duomo_facciata", {-575, 6, 800}, {-528, 17, 810}},   {L"02_duomo_tre_quarti", {-585, 22, 745}, {-495, 18, 810}},
            {L"03_duomo_portali", {-545, 2.5f, 806}, {-530, 5, 810}},  {L"04_duomo_fianco", {-470, 3, 745}, {-495, 12, 795}},
            {L"05_battistero", {-560, 6, 765}, {-603, 22, 808}},       {L"06_battistero_vicino", {-577, 3, 800}, {-603, 13, 808}},
            {L"07_camposanto", {-545, 4, 835}, {-530, 8, 875}},        {L"08_miracoli_insieme", {-650, 35, 720}, {-500, 12, 820}},
            {L"09_spina", {-432, 4, -62}, {-405, 7, -86}},             {L"10_spina_fiume", {-385, 10, -55}, {-405, 7, -88}},
            {L"11_santostefano", {-125, 4, 345}, {-76, 12, 361}},      {L"12_sanmichele", {50, 3, 96}, {66, 10, 106}},
            {L"13_sanpaolo", {-715, 5, -338}, {-680, 8, -349}},        {L"14_cupola", {-430, 55, 750}, {-468, 35, 810}},
        };
        // Se nella cartella c'e viste.txt (nome, occhio, bersaglio), si fotografano quelle.
        if (FILE* list = _wfopen((dir + L"\\viste.txt").c_str(), L"r")) {
            char name[64];
            float e[3], t[3];
            while (fscanf(list, "%63s %f %f %f %f %f %f", name, &e[0], &e[1], &e[2], &t[0], &t[1], &t[2]) == 7)
            {   // l'occhio sempre in strada, mai dentro un muro
                const Vec3 open_ = g.world.openSpot({e[0], e[2]}, 0.6f, 30.0f);
                // I nomi con la "k" sono primi piani: l'occhio a 2,6 m dalla prima superficie fra occhio e bersaglio.
                if (name[0] == 'k') {
                    const Vec3 from(e[0], e[1], e[2]), way(t[0] - e[0], t[1] - e[1], t[2] - e[2]), d = normalize(way);
                    float s = 0.0f;
                    while (s < length(way) && !g.world.solidAt(from + d * s, 0.03f, true) && g.world.map.buildingAt(P2(from + d * s)) < 0) s += 0.05f;
                    const Vec3 hit = from + d * s, near_ = hit - d * 2.6f;
                    logf("%s: superficie a %.1f m, occhio %.1f %.1f %.1f", name, s, near_.x, near_.y, near_.z);
                    shot(std::wstring(name, name + strlen(name)), near_, hit);
                    continue;
                }
                if (e[1] < 4.0f) e[0] = open_.x, e[2] = open_.z;
                logf("%s: occhio %.1f %.1f %.1f", name, e[0], e[1], e[2]);
                shot(std::wstring(name, name + strlen(name)), {e[0], e[1], e[2]}, {t[0], t[1], t[2]});
            }
            fclose(list);
        } else {
            for (const auto& v : close_) shot(v.name, v.eye, v.target);
        }
        r.shutdown();
        window.destroy();
        return 0;
    }
    // Tempi alla risoluzione dello schermo, con la camera di gioco nei punti piu carichi.
    if (every == 0) {
        const int sw = GetSystemMetrics(SM_CXSCREEN), sh = GetSystemMetrics(SM_CYSCREEN);
        r.resize(sw, sh);
        g.screenW = sw;
        g.screenH = sh;
        const struct {
            const char* name;
            float x, z, yaw;
        } spots[] = {
            {"Lungarno Gambacorti", -200, -31, 1.5f}, {"Ponte di Mezzo", 8, -30, 0.44f},  {"Borgo Stretto", 50, 120, -0.1f},
            {"Piazza dei Cavalieri", -96, 350, -0.7f}, {"Via Santa Maria", -400, 300, 0.0f}, {"Piazza dei Miracoli", -440, 715, 0.3f},
            {"Lungarno verso ponente", -20, -46, -1.5f},
            {"Piazza delle Vettovaglie", 14, 90, 0.0f}, {"Logge di Banchi", -28, -52, 3.1f}, {"Sotto la Torre", -428, 748, 0.55f},
        };
        g.photoCam = false;
        g.player().active = true;
        for (const auto& s : spots) {
            window.pump();
            const Vec3 at = g.world.openSpot({s.x, s.z}, 0.5f, 20.0f);
            Actor& p = g.player();
            p.pos = p.prevPos = at;
            p.yaw = p.prevYaw = g.camYaw = s.yaw;
            g.camPitch = 0.12f;
            g.camPivot = at + Vec3(0, 1.6f, 0);
            g.fade = g.bannerTime = g.toastTime = 0;
            r.resetHistory();
            for (int i = 0; i < 90; i++) {
                drawFrame(g, r, 1.0f, kStep);
                r.present(false);
            }
            r.finish();
            LARGE_INTEGER t0, t1;
            QueryPerformanceCounter(&t0);
            for (int i = 0; i < 240; i++) {
                drawFrame(g, r, 1.0f, kStep);
                r.present(false);
            }
            r.finish();
            QueryPerformanceCounter(&t1);
            logf("%s (%dx%d): %.2f ms per fotogramma, gente in vista %d", s.name, r.width(), r.height(), 1000.0 * (t1.QuadPart - t0.QuadPart) / f.QuadPart / 240.0, gCrowdShown);
            logf("    triangoli ombre %lld / %lld / %lld, scena %lld, pezzi ripetuti %lld", r.statTriangles[0], r.statTriangles[1],
                 r.statTriangles[2], r.statTriangles[3], r.statTriangles[4]);
            for (const GpuTiming& t : r.timings()) logf("    %-12s %.2f ms", t.name, t.ms);
            std::wstring shotName = L"tempi_" + std::to_wstring((int)(&s - spots));
            drawFrame(g, r, 1.0f, kStep);
            r.screenshot(dir + L"\\" + shotName + L".png");
            r.present(false);
        }
        // Una folla davanti alla camera: il costo dei personaggi quando sono tanti.
        {
            const Vec3 at = g.world.openSpot({-96, 350}, 0.5f, 20.0f);
            Actor& p = g.player();
            p.pos = p.prevPos = at;
            p.yaw = p.prevYaw = g.camYaw = -0.7f;
            g.camPitch = 0.14f;
            g.camPivot = at + Vec3(0, 1.6f, 0);
            const Vec3 ahead = yawDir(-0.7f), side = yawRight(-0.7f);
            int placed = 0;
            for (size_t i = 1; i < g.actors.size() && placed < 30; i++, placed++) {
                Actor& a = g.actors[i];
                a = makeActor(placed % 4 == 0 ? K_HOLLOW : (Kind)(1 + placed % (K_COUNT - 1)), {}, -0.7f + PI);
                if (placed % 4 == 0) a.home = Vec3(0.5f, 0, 0);   // gli Scordati coi lumini accesi: la variante che costa di piu
                a.pos = a.prevPos = at + ahead * (3.0f + (placed / 6) * 1.8f) + side * ((placed % 6 - 2.5f) * 1.5f);
                a.active = true;
            }
            r.resetHistory();
            for (int i = 0; i < 90; i++) {
                drawFrame(g, r, 1.0f, kStep);
                r.present(false);
            }
            r.finish();
            LARGE_INTEGER t0, t1;
            QueryPerformanceCounter(&t0);
            for (int i = 0; i < 240; i++) {
                drawFrame(g, r, 1.0f, kStep);
                r.present(false);
            }
            r.finish();
            QueryPerformanceCounter(&t1);
            logf("Folla di %d personaggi (%dx%d): %.2f ms per fotogramma", placed, r.width(), r.height(), 1000.0 * (t1.QuadPart - t0.QuadPart) / f.QuadPart / 240.0);
            for (const GpuTiming& t : r.timings()) logf("    %-12s %.2f ms", t.name, t.ms);
            drawFrame(g, r, 1.0f, kStep);
            r.screenshot(dir + L"\\tempi_folla.png");
            r.present(false);
            for (Actor& actor : g.actors) actor.active = false;
            p.active = true;
        }
        // La mischia piu carica: otto nemici che attaccano e, ogni pochi fotogrammi, colpi, parate, schianti e magie.
        {
            g.spawnActors();
            g.mode = M_PLAY;
            g.god = true;
            for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
            const Vec3 at = g.world.openSpot({-96, 350}, 6.0f, 40.0f);
            Actor& p = g.player();
            p.pos = p.prevPos = at;
            p.yaw = p.prevYaw = g.camYaw = -0.7f;
            g.camPitch = 0.16f;
            g.camPivot = at + Vec3(0, 1.6f, 0);
            const Vec3 ahead = yawDir(-0.7f), side = yawRight(-0.7f);
            int placed = 0;
            for (size_t i = 1; i < g.actors.size() && placed < 8; i++, placed++) {
                Actor& a = g.actors[i];
                a = makeActor(placed % 2 ? K_KNIGHT : K_HOLLOW, {}, -0.7f + PI);
                a.pos = a.prevPos = at + ahead * (2.0f + (placed / 4) * 1.6f) + side * ((placed % 4 - 1.5f) * 1.6f);
                a.home = a.pos;
                a.active = true;
            }
            r.resetHistory();
            const GameInput still{};
            LARGE_INTEGER t0, t1;
            double worst = 0, sum = 0;
            int frames = 0, most = 0;
            r.finish();
            for (int i = 0; i < 720; i++) {
                window.pump();
                g.mode = M_PLAY;
                QueryPerformanceCounter(&t0);
                for (int k = 1; k <= placed; k++) {
                    Actor& a = g.actors[k];
                    a.hp = a.maxHp;
                    if (a.state != ST_ATTACK && (i + k * 9) % 70 == 0) g.startAttack(k, 0);
                    if ((i + k * 7) % 48 == 0) g.fxHit(a.pos + Vec3(0, 1.1f, 0), side, k % 3 == 0);
                    if ((i + k * 11) % 90 == 0) g.fxClang(a.pos + Vec3(0, 1.2f, 0), ahead * -1.0f, 1.0f);
                }
                if (i % 100 == 0) {
                    g.hazards.push_back({at + ahead * 3.0f, 2.6f, 0.2f, 0, 0, false, {0.65f, 0.35f, 1.0f}, 1});
                    g.rings.push_back({at + ahead * 3.0f, 0.6f, 9.0f, 8.0f, 0, false, {1.0f, 0.4f, 0.08f}, 1});
                }
                g.update(still, kStep);
                p.hp = p.maxHp;
                drawFrame(g, r, 1.0f, kStep);
                r.present(false);
                QueryPerformanceCounter(&t1);
                const double ms = 1000.0 * (t1.QuadPart - t0.QuadPart) / f.QuadPart;
                most = std::max(most, (int)g.particles.size());
                if (i >= 60) {
                    sum += ms;
                    worst = std::max(worst, ms);
                    frames++;
                }
            }
            r.finish();
            logf("Mischia con effetti (%dx%d): media %.2f ms, peggiore %.2f ms, particelle fino a %d", r.width(), r.height(), sum / frames, worst, most);
            for (const GpuTiming& t : r.timings()) logf("    %-12s %.2f ms", t.name, t.ms);
            drawFrame(g, r, 1.0f, kStep);
            r.screenshot(dir + L"\\tempi_mischia.png");
            r.present(false);
            g.god = false;
        }
        // La sera dei fuochi, il ricordo piu carico (particelle, lampi, acqua): qui si simula oltre a disegnare.
        g.spawnActors();
        g.mode = M_PLAY;
        for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
        g.startMemory(MEM_FALL);
        r.resetHistory();
        {
            GameInput still{};
            LARGE_INTEGER t0, t1;
            double worst = 0, sum = 0;
            int frames = 0;
            r.finish();
            for (int i = 0; i < 720; i++) {   // dodici secondi di gioco
                window.pump();
                g.mode = M_PLAY;
                QueryPerformanceCounter(&t0);
                g.update(still, kStep);
                drawFrame(g, r, 1.0f, kStep);
                r.present(false);
                QueryPerformanceCounter(&t1);
                const double ms = 1000.0 * (t1.QuadPart - t0.QuadPart) / f.QuadPart;
                if (i >= 60) {
                    sum += ms;
                    worst = std::max(worst, ms);
                    frames++;
                }
            }
            logf("Ricordo dei fuochi (%dx%d): media %.2f ms, peggiore %.2f ms", r.width(), r.height(), sum / frames, worst);
            for (const GpuTiming& t : r.timings()) logf("    %-12s %.2f ms", t.name, t.ms);
        }
        r.shutdown();
        window.destroy();
        return 0;
    }
    for (const auto& v : views) shot(v.name, v.eye, v.target);    // Ad altezza d'uomo lungo le strade principali.
    const std::vector<P2> routes[] = {
        {{-300, -36}, {-110, -24}, {-10, -52}},
        {{1, -44}, {33, 24}},
        {{42, 40}, {52, 126}, {40, 210}, {-30, 330}, {-92, 345}, {-120, 372}},
        {{-140, 372}, {-300, 300}, {-386, 243}},
        {{-386, 243}, {-365, 420}, {-380, 640}, {-440, 712}, {-420, 760}},
        {{-20, 14}, {-200, 6}, {-330, 20}},
        {{-30, -66}, {-200, -30}, {-378, -70}},
        {{-10, -90}, {-70, -230}, {-85, -340}},
        {{14, 96}, {-60, 150}},
    };
    int route = 0;
    for (const auto& way : routes) {
        std::vector<P2> line{way[0]};
        for (size_t i = 0; i + 1 < way.size(); i++)
            for (const P2& p : g.world.map.path(way[i], way[i + 1])) line.push_back(p);
        float carry = 0;
        int n = 0;
        for (size_t i = 0; i + 1 < line.size(); i++) {
            const float l = len2(line[i + 1] - line[i]);
            if (l < 0.1f) continue;
            const P2 d = norm2(line[i + 1] - line[i]);
            for (; carry < l; carry += every, n++) {
                const P2 p = line[i] + d * carry;
                wchar_t name[48];
                logf("via_%d_%03d: %.0f %.0f, direzione %.2f %.2f", route, n, p.x, p.z, d.x, d.z);
                for (int back = 0; back < 2; back++) {
                    const float s = back ? -1.0f : 1.0f;
                    swprintf(name, 48, L"via_%d_%03d_%ls", route, n, back ? L"b" : L"a");
                    shot(name, {p.x, 2.3f, p.z}, {p.x + d.x * s * 14.0f, 3.2f, p.z + d.z * s * 14.0f});
                }
            }
            carry -= l;
        }
        route++;
    }
    r.shutdown();
    window.destroy();
    return 0;
}

// Fotogrammi catturati mentre si gioca, con lo stesso ciclo della partita a 160 Hz (passi fissi e interpolazione):
// servono a controllare scie, mantelli e cadute, che da fermo non si vedono.
int runMotion(const std::wstring& dir) {
    CreateDirectoryW(dir.c_str(), nullptr);
    logOpen(dir + L"\\motion.log");
    Window window;
    if (!window.create(L"Vespro motion", 1280, 720, false)) return 1;
    static Renderer r;
    if (!r.init(window.hwnd, 1280, 720)) return 2;
    if (!r.load(findAssets(), appDataDir() + L"\\shaders", [&](const char* text, float amount) {
            window.pump();
            r.loadingFrame(text, amount);
        }))
        return 3;
    static Game g;
    g.init(false);
    g.god = true;
    loadCharacters(r, findAssets());
    uploadWorld(r, g.world);
    g.world.releaseGeometry();
    r.applySettings(g.settings.gfx);
    Bot bot{g, {}};
    g.screenW = 1280;
    g.screenH = 720;
    bot.newGame();

    const float dt = 1.0f / 160.0f;
    float acc = 0;
    auto frame = [&] {
        window.pump();
        acc += dt;
        while (acc >= kStep) {
            bot.step();
            acc -= kStep;
        }
        drawFrame(g, r, acc / kStep, dt);
    };
    auto play = [&](float seconds) {
        for (int i = 0; i < (int)(seconds / dt); i++) {
            frame();
            r.present(false);
        }
    };
    auto grab = [&](const wchar_t* name) {
        frame();
        r.screenshot(dir + L"\\" + name + L".png");
        r.present(false);
    };
    auto teleport = [&](float x, float z, float yaw) {
        Actor& p = g.player();
        p.pos = p.prevPos = {x, g.world.ground(x, z), z};
        p.yaw = p.prevYaw = yaw;
        g.camYaw = yaw;
        g.camPitch = 0.22f;
        r.resetHistory();
    };

    teleport(0, 30, 0);
    play(1.0f);
    bot.in.moveY = 1;
    bot.in.sprint = true;
    play(0.9f);
    grab(L"a_corsa");
    bot.in.moveX = 1;
    play(0.35f);
    grab(L"b_corsa_in_curva");
    bot.in = GameInput();
    bot.in.moveY = 1;
    bot.in.dodge = true;
    play(0.15f);
    grab(L"c_schivata_1");
    play(0.18f);
    grab(L"d_schivata_2");
    bot.in = GameInput();
    play(1.0f);
    bot.in.jump = true;
    play(0.25f);
    grab(L"e_salto");
    play(1.0f);

    // Un nemico che attacca.
    int foe = -1;
    for (int i = 1; i < (int)g.actors.size(); i++)
        if (g.actors[i].alive() && !kindDef(g.actors[i].kind).boss) { foe = i; break; }
    if (foe >= 0) {
        Actor& e = g.actors[foe];
        Vec3 front = e.pos + yawDir(e.yaw) * 2.6f;
        teleport(front.x, front.z, yawOf(e.pos - front));
        bot.in.lock = true;
        for (int i = 0; i < 1200 && g.actors[foe].state != ST_ATTACK; i++) play(dt);
        play(0.30f);
        grab(L"f_nemico_attacca");
        play(0.20f);
        grab(L"g_nemico_colpisce");
        // La sua caduta.
        g.damage(foe, 100000, 0, g.player().pos, DF_MELEE, 0);
        play(0.15f);
        grab(L"h_nemico_cade_1");
        play(0.35f);
        grab(L"i_nemico_cade_2");
        play(1.2f);
        grab(L"l_nemico_a_terra");
    }

    // La caduta di Elia.
    teleport(0, 40, 0);
    play(1.0f);
    g.god = false;
    g.damage(0, 100000, 0, g.player().pos + yawDir(g.player().yaw), DF_UNPARRYABLE, 1);
    play(0.10f);
    grab(L"m_caduta_1");
    play(0.30f);
    grab(L"n_caduta_2");
    play(0.60f);
    grab(L"o_caduta_3");
    play(1.0f);
    grab(L"p_caduta_4");
    r.shutdown();
    window.destroy();
    return 0;
}

// Galleria dei personaggi: stesse inquadrature e stesse pose a ogni versione, nei due stili, per il confronto
// prima/dopo. Le pose si impostano direttamente sullo stato del personaggio: la simulazione resta ferma.
int runGallery(const std::wstring& dir) {
    CreateDirectoryW(dir.c_str(), nullptr);
    logOpen(dir + L"\\galleria.log");
    Window window;
    if (!window.create(L"Vespro galleria", 1280, 720, false)) return 1;
    static Renderer r;
    if (!r.init(window.hwnd, 1280, 720)) return 2;
    r.keepTextureSets = true;   // le foto cambiano stile di continuo
    if (!r.load(findAssets(), appDataDir() + L"\\shaders", [&](const char* text, float amount) {
            window.pump();
            r.loadingFrame(text, amount);
        }))
        return 3;
    static Game g;
    g.init(false);
    g.god = true;
    loadCharacters(r, findAssets());
    uploadWorld(r, g.world);
    g.world.releaseGeometry();
    g.screenW = 1280;
    g.screenH = 720;
    Bot bot{g, {}};
    bot.newGame();
    g.photoCam = true;

    auto frame = [&](float dt) {
        window.pump();
        drawFrame(g, r, 1.0f, dt);
    };
    auto shot = [&](const std::wstring& name) {
        for (int style = 0; style < 2; style++) {
            g.settings.gfx.cartoon = style == 0;
            r.applySettings(g.settings.gfx);
            r.resetHistory();
            g.fade = g.barkTime = g.bannerTime = g.toastTime = 0;
            for (int i = 0; i < 8; i++) {
                frame(0);
                r.present(false);
            }
            frame(0);
            r.screenshot(dir + L"\\" + name + (style ? L"_r" : L"_c") + L".png");
            r.present(false);
        }
    };
    const Vec3 open_ = g.world.openSpot({-96.0f, 350.0f}, 7.0f, 40.0f);
    const P2 spot(open_.x, open_.z);
    logf("Galleria in %.1f %.1f", spot.x, spot.z);
    // Il soggetto: Elia e l'attore 0, gli altri prendono il posto del primo nemico.
    auto subject = [&](Kind kind) -> Actor& {
        g.spawnActors();
        g.mode = M_PLAY;
        for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
        Actor& p = g.player();
        p.pos = p.prevPos = {spot.x, g.world.ground(spot.x, spot.z + 12), spot.z + 12};
        p.active = kind == K_PLAYER;
        Actor& a = kind == K_PLAYER ? p : g.actors[1];
        if (kind != K_PLAYER) a = makeActor(kind, {}, 0);
        a.active = true;
        a.home = Vec3();
        a.pos = a.prevPos = {spot.x, g.world.ground(spot.x, spot.z), spot.z};
        a.yaw = a.prevYaw = 0;
        return a;
    };
    auto aim = [&](const Actor& a, float angle, float dist, float height, float look) {
        const float s = kindDef(a.kind).scale;
        g.photoEye = a.pos + yawDir(a.yaw + angle) * (dist * s) + Vec3(0, height * s, 0);
        g.photoTarget = a.pos + Vec3(0, look * s, 0);
    };
    auto settle = [&](int frames) {
        for (int i = 0; i < frames; i++) {
            g.time += kStep;
            frame(kStep);
            r.present(false);
        }
    };
    // Il primo piano segue la testa dov'e davvero: chi sta curvo o chino non resta fuori campo.
    auto aimFace = [&](const Actor& a, float angle, float dist) {
        const int index = &a == &g.player() ? 0 : 1;
        const float s = kindDef(a.kind).scale;
        for (const HeadSpot& h : g.cosmetics.heads) {
            if (h.index != index) continue;
            const float facing = yawOf(Vec3(h.ahead.x, 0, h.ahead.z));
            g.photoEye = h.face + yawDir(facing + angle) * (dist * s) + Vec3(0, 0.04f * s, 0);
            g.photoTarget = h.face + Vec3(0, -0.03f * s, 0);
            return;
        }
    };
    // Controllo dello scheletro: le clip imposte, di fronte e di fianco (VESPRO_CLIP=nome,istante;...).
    wchar_t wanted[1024];
    if (GetEnvironmentVariableW(L"VESPRO_CLIP", wanted, 1024)) {
        std::wstring list = wanted;
        for (size_t at = 0; at < list.size();) {
            size_t end = list.find(L';', at);
            if (end == std::wstring::npos) end = list.size();
            const std::wstring one = list.substr(at, end - at);
            at = end + 1;
            const size_t comma = one.find(L',');
            if (comma == std::wstring::npos) continue;
            const std::string name(one.begin(), one.begin() + comma);
            forceClip(name.c_str(), (float)_wtof(one.c_str() + comma + 1));
            Actor& a = subject(K_PLAYER);
            const std::wstring file = L"c_" + one.substr(0, comma) + L"_" + one.substr(comma + 1);
            aim(a, 0.0f, 2.9f, 1.15f, 0.95f);
            settle(12);
            shot(file + L"_a");
            aim(a, 1.25f, 2.9f, 1.25f, 0.95f);
            settle(2);
            shot(file + L"_b");
        }
        forceClip("", 0);
        return 0;
    }

    static const char* kindNames[K_COUNT] = {"elia_armato", "scordato", "campanaro", "colosso", "cavaliere", "campione", "conte",
                                             "pendente", "lavandaia", "capitano", "kinzica_perduta", "galileo", "kinzica",
                                             "ugolino", "elia", "ghelardi", "nina", "elia_ragazzo", "bruno", "ada", "tommaso",
                                             "rosa", "passante"};
    auto wide = [](const std::string& s) { return std::wstring(s.begin(), s.end()); };
    // Tutti: figura intera e volto (con VESPRO_SOLO_AZIONI si salta).
    for (int k = 0; k < K_COUNT && !GetEnvironmentVariableW(L"VESPRO_SOLO_AZIONI", nullptr, 0); k++) {
        Actor& a = subject((Kind)k);
        const float lift = k == K_CONTE ? 0.28f : 0.0f;
        aim(a, 0.55f, 3.1f, 1.35f + lift, 0.95f + lift);
        settle(40);
        shot(L"p_" + wide(kindNames[k]));
        aim(a, 0.30f, 0.80f, 1.70f + lift, 1.66f + lift);
        settle(1);
        aimFace(a, 0.30f, 0.80f);
        settle(3);
        shot(L"v_" + wide(kindNames[k]));
    }
    // Gli altri due Scordati (col primo fanno tre).
    for (int v = 0; v < 2 && !GetEnvironmentVariableW(L"VESPRO_SOLO_AZIONI", nullptr, 0); v++) {
        Actor& a = subject(K_HOLLOW);
        a.home = v ? Vec3(0.7f, 0, 0.1f) : Vec3(0.5f, 0, 0);
        const std::wstring name = L"scordato" + std::to_wstring(v + 2);
        aim(a, 0.55f, 3.1f, 1.35f, 0.95f);
        settle(40);
        shot(L"p_" + name);
        aimFace(a, 0.30f, 0.80f);
        settle(3);
        shot(L"v_" + name);
    }
    // Le pose in azione.
    struct Act {
        const char* name;
        Kind kind;
        State state;
        int attack;
        float windup, active;   // frazioni del caricamento e del colpo (attacchi); altrimenti secondi e durata
        float speed;
        bool blocking;
    };
    const Act acts[] = {
        {"01_fermo", K_PLAYER, ST_IDLE, -1, 0, 0, 0, false},
        {"02_passo", K_PLAYER, ST_IDLE, -1, 0, 0, 2.2f, false},
        {"03_corsa", K_PLAYER, ST_IDLE, -1, 0, 0, 6.0f, false},
        {"04_fendente_carica", K_PLAYER, ST_ATTACK, PA_LIGHT1, 0.95f, 0, 0, false},
        {"05_fendente_colpo", K_PLAYER, ST_ATTACK, PA_LIGHT1, 1.0f, 0.6f, 0, false},
        {"06_rovescio_colpo", K_PLAYER, ST_ATTACK, PA_LIGHT2, 1.0f, 0.6f, 0, false},
        {"07_pesante_carica", K_PLAYER, ST_ATTACK, PA_HEAVY, 0.95f, 0, 0, false},
        {"08_pesante_colpo", K_PLAYER, ST_ATTACK, PA_HEAVY, 1.0f, 0.7f, 0, false},
        {"09_parata", K_PLAYER, ST_IDLE, -1, 0, 0, 0, true},
        {"10_schivata", K_PLAYER, ST_ROLL, -1, 0.30f, 0.65f, 0, false},
        {"11_passo_indietro", K_PLAYER, ST_BACKSTEP, -1, 0.20f, 0.45f, 0, false},
        {"12_cura", K_PLAYER, ST_HEAL, -1, 0.60f, 1.30f, 0, false},
        {"13_colpito", K_PLAYER, ST_HURT, -1, 0.18f, 0.40f, 0, false},
        {"14_barcolla", K_PLAYER, ST_STAGGER, -1, 0.60f, 1.60f, 0, false},
        {"15_seduto", K_PLAYER, ST_REST, -1, 2.0f, 0, 0, false},
        {"16_caduta_a", K_PLAYER, ST_DEAD, -1, 0.45f, 0, 0, false},
        {"17_caduta_b", K_PLAYER, ST_DEAD, -1, 2.2f, 0, 0, false},
        {"20_cavaliere_carica", K_KNIGHT, ST_ATTACK, 0, 0.95f, 0, 0, false},
        {"21_cavaliere_colpo", K_KNIGHT, ST_ATTACK, 0, 1.0f, 0.6f, 0, false},
        {"22_scordato_passo", K_HOLLOW, ST_IDLE, -1, 0, 0, 1.6f, false},
        {"23_scordato_colpo", K_HOLLOW, ST_ATTACK, 0, 1.0f, 0.5f, 0, false},
        {"24_conte_magia", K_CONTE, ST_ATTACK, 0, 0.95f, 0, 0, false},
        {"25_colosso_carica", K_BRUTE, ST_ATTACK, 0, 0.95f, 0, 0, false},
        {"26_capitano_colpo", K_CAPITANO, ST_ATTACK, 0, 1.0f, 0.6f, 0, false},
        {"27_campanaro_carica", K_MONK, ST_ATTACK, 0, 0.95f, 0, 0, false},
        {"28_lavandaia_passo", K_LAVANDAIA, ST_IDLE, -1, 0, 0, 2.0f, false},
        {"29_passante_passo", K_CITIZEN, ST_IDLE, -1, 0, 0, 1.3f, false},
        {"30_kinzica_corsa", K_KINZICA, ST_IDLE, -1, 0, 0, 4.5f, false},
        {"31_elia_affondo", K_PLAYER, ST_ATTACK, PA_CHARGED, 1.0f, 0.6f, 0, false},
        {"32_elia_contraccolpo", K_PLAYER, ST_HURT, -1, 0.12f, 0.40f, 0, false},
        {"33_campione_spazzata", K_CAMPIONE, ST_ATTACK, 0, 1.0f, 0.6f, 0, false},
        {"34_campione_pestone", K_CAMPIONE, ST_ATTACK, 4, 0.9f, 0, 0, false},
        {"35_campione_balzo", K_CAMPIONE, ST_ATTACK, 5, 0.9f, 0, 0, false},
        {"36_pendente_due_mani", K_PENDENTE, ST_ATTACK, 0, 1.0f, 0.6f, 0, false},
        {"37_campione_caduta", K_CAMPIONE, ST_DEAD, -1, 2.6f, 0, 0, false},
        {"38_pendente_caduta", K_PENDENTE, ST_DEAD, -1, 2.6f, 0, 0, false},
        {"39_capitano_caduta", K_CAPITANO, ST_DEAD, -1, 2.6f, 0, 0, false},
        {"40_colosso_caduta", K_BRUTE, ST_DEAD, -1, 2.6f, 0, 0, false},
        {"41_campanaro_caduta", K_MONK, ST_DEAD, -1, 2.6f, 0, 0, false},
        {"42_scordato_caduta", K_HOLLOW, ST_DEAD, -1, 2.6f, 0, 0, false},
    };
    for (const Act& act : acts) {
        Actor& a = subject(act.kind);
        const float lift = act.kind == K_CONTE ? 0.28f : 0.0f;
        aim(a, 0.85f, 2.75f, 1.35f + lift, 0.92f + lift);
        settle(30);
        a.state = act.state;
        a.attack = act.attack;
        a.blocking = act.blocking;
        a.speed = act.speed;
        a.walkPhase = 1.1f;
        if (act.state == ST_ATTACK) {
            const Attack& k = kindDef(act.kind).attacks[act.attack];
            a.t = k.windup * act.windup + k.active * act.active;
            a.dur = k.windup + k.active + k.recover;
        } else {
            a.t = act.windup;
            a.dur = act.active;
        }
        // Qualche fotogramma perche mantelli, sciarpe e cadute si assestino.
        const float until = a.t;
        if (act.state == ST_DEAD) {
            for (a.t = 0; a.t < until;) {
                settle(1);
                a.t += kStep;
            }
        } else {
            a.t = 0;
            for (int i = 0; i < 24; i++) {
                a.t = until * (i + 1) / 24.0f;
                settle(1);
            }
            a.t = until;
        }
        shot(L"a_" + wide(act.name));
        if (act.state == ST_DEAD) {   // rasoterra: un corpo che galleggia si vede solo da qui
            aim(a, 1.57f, 3.0f, 0.22f, 0.18f);
            settle(2);
            shot(L"a_" + wide(act.name) + L"_raso");
        }
    }
    // Elia di spalle, alla distanza da cui lo si vede giocando.
    for (int moving = 0; moving < 2; moving++) {
        Actor& a = subject(K_PLAYER);
        aim(a, PI, 4.2f, 2.45f, 1.10f);
        settle(30);
        a.speed = moving ? 4.5f : 0.0f;
        a.walkPhase = 1.1f;
        settle(24);
        shot(moving ? L"g_spalle_corsa" : L"g_spalle_fermo");
    }
    r.shutdown();
    window.destroy();
    return 0;
}

// Gli effetti dal vivo (--effetti): il gioco combatte davvero un passo alla volta e si fotografano i fotogrammi
// com'escono, con lo storico dell'anti-aliasing: una scintilla ferma e ridisegnata dieci volte non direbbe nulla.
int runEffects(const std::wstring& dir) {
    CreateDirectoryW(dir.c_str(), nullptr);
    logOpen(dir + L"\\effetti.log");
    Window window;
    if (!window.create(L"Vespro effetti", 1280, 720, false)) return 1;
    static Renderer r;
    if (!r.init(window.hwnd, 1280, 720)) return 2;
    if (!r.load(findAssets(), appDataDir() + L"\\shaders", [&](const char* text, float amount) {
            window.pump();
            r.loadingFrame(text, amount);
        }))
        return 3;
    static Game g;
    g.init(false);
    if (GetEnvironmentVariableW(L"VESPRO_REALE", nullptr, 0) > 0) g.settings.gfx.cartoon = false;
    loadCharacters(r, findAssets());
    uploadWorld(r, g.world);
    g.world.releaseGeometry();
    r.applySettings(g.settings.gfx);
    g.screenW = 1280;
    g.screenH = 720;
    g.newGame();
    if (g.memory) g.endMemory();
    g.photoCam = true;
    const GameInput still{};

    auto draw = [&] {
        window.pump();
        g.fade = g.bannerTime = g.toastTime = g.barkTime = 0;
        drawFrame(g, r, 1.0f, kStep);
    };
    auto snap = [&](const std::wstring& name) {
        r.screenshot(dir + L"\\" + name + L".png");
        r.present(false);
    };
    auto advance = [&](int steps) {   // simula e disegna, come giocando
        for (int i = 0; i < steps; i++) {
            g.mode = M_PLAY;
            g.update(still, kStep);
            draw();
            if (i + 1 < steps) r.present(false);
        }
    };
    // Scatta ai passi indicati, contati da adesso: nome_01, nome_03...
    auto series = [&](const std::wstring& name, std::initializer_list<int> at) {
        int done = 0;
        for (int step : at) {
            advance(step - done);
            done = step;
            wchar_t tail[8];
            swprintf(tail, 8, L"_%02d", step);
            snap(name + tail);
        }
    };

    const Vec3 open_ = g.world.openSpot({-96.0f, 350.0f}, 7.0f, 40.0f);
    const P2 spot(open_.x, open_.z);
    // Elia in 'at' girato verso +z; il nemico di fronte a 'far' metri. Gli altri spariscono.
    auto stage = [&](Kind kind, float far_, P2 at) {
        g.spawnActors();
        g.mode = M_PLAY;
        g.god = false;
        g.hazards.clear();
        g.rings.clear();
        g.projectiles.clear();
        g.particles.clear();
        g.hitstop = g.shake = g.hurtFlash = g.slowTime = g.parryTime = 0;
        g.stamina = g.maxStamina;
        for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
        Actor& p = g.player();
        p.pos = p.prevPos = {at.x, g.world.ground(at.x, at.z), at.z};
        p.yaw = p.prevYaw = 0;
        p.hp = p.maxHp;
        p.state = ST_IDLE;
        p.t = 0;
        p.blocking = false;
        p.active = true;
        Actor& a = g.actors[1];
        a = makeActor(kind, {}, PI);
        a.pos = a.prevPos = {at.x, g.world.ground(at.x, at.z + far_), at.z + far_};
        a.home = a.pos;
        a.cooldown = 100.0f;
        a.active = kind != K_PLAYER;
    };
    auto view = [&](const Vec3& eye, const Vec3& target) {
        g.photoEye = eye;
        g.photoTarget = target;
    };
    // Di fianco al duello, alla distanza dell'azione.
    auto side = [&](float far_, float dist, float height) {
        const Vec3 mid = lerp3(g.player().pos, g.actors[1].pos, 0.5f);
        view(mid + Vec3(dist, height, -far_ * 0.4f), mid + Vec3(0, 1.05f, 0));
    };
    auto settle = [&] {
        r.resetHistory();
        advance(20);
        r.present(false);
    };
    auto attackOf = [](Kind kind, AtkType type) {
        const KindDef& d = kindDef(kind);
        for (int i = 0; i < 12; i++)
            if (d.attacks[i].type == type && d.attacks[i].windup > 0) return i;
        return 0;
    };
    // Avanza finche non succede qualcosa (al massimo 'limit' passi).
    auto until = [&](auto done, int limit) {
        for (int i = 0; i < limit && !done(); i++) {
            advance(1);
            r.present(false);
        }
    };

    // ---- Elia colpisce
    struct Blow {
        const wchar_t* name;
        int attack;
    };
    for (const Blow& b : {Blow{L"01_fendente", PA_LIGHT1}, Blow{L"02_rovescio", PA_LIGHT2}, Blow{L"03_pesante", PA_HEAVY}}) {
        stage(K_HOLLOW, 1.7f, spot);
        side(1.7f, 2.5f, 1.45f);
        settle();
        const float hp = g.actors[1].hp;
        g.startAttack(0, b.attack);
        until([&] { return g.actors[1].hp < hp; }, 200);
        series(b.name, {1, 3, 7, 14});
    }
    // La stessa cosa vista da dietro, come si gioca.
    stage(K_HOLLOW, 1.7f, spot);
    view(g.player().pos + Vec3(1.1f, 2.3f, -3.6f), g.player().pos + Vec3(0, 1.1f, 1.2f));
    settle();
    {
        const float hp = g.actors[1].hp;
        g.startAttack(0, PA_LIGHT1);
        until([&] { return g.actors[1].hp < hp; }, 200);
        series(L"04_da_dietro", {1, 3, 7});
    }
    // La lama a meta del colpo, senza nessuno davanti.
    stage(K_PLAYER, 3.0f, spot);
    view(g.player().pos + Vec3(0.6f, 1.7f, 3.3f), g.player().pos + Vec3(0, 1.1f, 0));
    settle();
    {
        g.startAttack(0, PA_HEAVY);
        const Attack k = kindDef(K_PLAYER).attacks[PA_HEAVY];
        until([&] { return g.player().t >= k.windup + k.active * 0.35f; }, 300);
        series(L"05_lama", {1, 4, 8});
    }
    // ---- Elia si difende e viene colpito
    struct Guard {
        const wchar_t* name;
        float parry;
        bool block;
    };
    for (const Guard& q : {Guard{L"06_deviata", 0.3f, false}, Guard{L"07_parata", 0.0f, true}, Guard{L"08_ferito", 0.0f, false}}) {
        stage(K_KNIGHT, 1.6f, spot);
        side(1.6f, 2.5f, 1.45f);
        settle();
        g.player().blocking = q.block;
        g.parryTime = q.parry;
        g.damage(0, 26, 20, g.actors[1].pos, DF_MELEE, 1);
        series(q.name, {1, 3, 7, 14});
    }
    // ---- Schivata perfetta e nemico abbattuto
    stage(K_KNIGHT, 1.8f, spot);
    side(1.8f, 2.8f, 1.5f);
    settle();
    g.player().state = ST_ROLL;
    g.player().t = 0.1f;
    g.player().dur = 0.65f;
    g.damage(0, 26, 20, g.actors[1].pos, DF_MELEE, 1);
    series(L"09_schivata", {2, 8, 16});
    stage(K_HOLLOW, 1.8f, spot);
    side(1.8f, 3.0f, 1.6f);
    settle();
    g.damage(1, 9999.0f, 0, g.player().pos, DF_MELEE, 0);
    series(L"10_abbattuto", {3, 10, 30});
    // ---- La lama contro il muro
    {
        const Vec3 from = g.world.openSpot({-96.0f, 350.0f}, 1.0f, 40.0f);
        float best = 1e9f;
        P2 at(from.x, from.z);
        for (int i = 0; i < 16; i++) {
            const Vec3 way = yawDir(i * TAU / 16);
            for (float s = 1.0f; s < 80.0f && s < best; s += 0.1f)
                if (g.world.solidAt(from + way * s + Vec3(0, 1.0f, 0), 0.05f, false)) {
                    best = s;
                    at = P2(from + way * (s - 1.05f));
                }
        }
        stage(K_PLAYER, 3.0f, at);
        float yaw = 0, nearest = 1e9f;
        for (int i = 0; i < 64; i++)
            for (float s = 0.5f; s < 2.5f && s < nearest; s += 0.05f)
                if (g.world.solidAt(g.player().pos + yawDir(i * TAU / 64) * s + Vec3(0, 1.0f, 0), 0.02f, false)) nearest = s, yaw = i * TAU / 64;
        g.player().yaw = g.player().prevYaw = yaw;
        view(g.player().pos + yawDir(yaw + 2.2f) * 2.8f + Vec3(0, 1.7f, 0), g.player().pos + yawDir(yaw) * 0.6f + Vec3(0, 1.1f, 0));
        settle();
        g.sparked = false;
        g.startAttack(0, PA_LIGHT1);
        until([&] { return g.sparked; }, 200);
        logf("Muro a %.2f m, lama che urta: %s", nearest, g.sparked ? "si" : "NO");
        series(L"11_muro", {1, 4, 9});
    }
    // ---- Lo schianto del Campione, la magia del Conte, il rintocco di Elia
    stage(K_CAMPIONE, 3.6f, spot);
    g.god = true;
    view(g.actors[1].pos + Vec3(7.5f, 3.6f, -3.0f), g.actors[1].pos + Vec3(0, 0.8f, -1.2f));
    settle();
    g.startAttack(1, attackOf(K_CAMPIONE, AT_LEAP));
    until([&] { return !g.rings.empty(); }, 400);
    series(L"12_schianto", {2, 8, 18, 34});
    stage(K_CONTE, 9.0f, spot);
    g.god = true;
    view(g.player().pos + Vec3(7.0f, 3.0f, 2.0f), g.player().pos + Vec3(0, 1.0f, 4.5f));
    settle();
    g.startAttack(1, attackOf(K_CONTE, AT_VOLLEY));
    until([&] { return !g.projectiles.empty(); }, 400);
    series(L"13_magia", {4, 14, 24});
    stage(K_CONTE, 8.0f, spot);
    g.god = true;
    view(g.player().pos + Vec3(6.0f, 3.4f, -1.0f), g.player().pos + Vec3(0, 0.6f, 3.0f));
    settle();
    g.startAttack(1, attackOf(K_CONTE, AT_GROUND));
    until([&] { return !g.hazards.empty(); }, 400);
    series(L"14_a_terra", {20, 66, 74});

    // ---- Fuoco
    for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
    g.hazards.clear();
    g.particles.clear();
    g.player().active = false;
    auto still_ = [&](const std::wstring& name, const Vec3& eye, const Vec3& target) {
        g.player().pos = g.player().prevPos = Vec3(target.x, g.world.ground(target.x, target.z), target.z);
        view(eye, target);
        r.resetHistory();
        advance(90);
        snap(name);
    };
    {
        float best = 1e9f;
        Vec3 flame(-96, 1, 350);
        for (const StaticLight& l : g.world.lights)
            if (l.flame > 0 && length(l.pos - Vec3(-96, 0, 350)) < best) best = length(l.pos - Vec3(-96, 0, 350)), flame = l.pos;
        const Vec3 out = g.world.openSpot({flame.x, flame.z}, 0.6f, 8.0f);
        Vec3 way = normalize(Vec3(out.x - flame.x, 0, out.z - flame.z));
        if (length(way) < 0.5f) way = {0, 0, -1};
        logf("Braciere in %.1f %.1f %.1f", flame.x, flame.y, flame.z);
        still_(L"20_braciere", flame + way * 2.1f + Vec3(0, 0.35f, 0), flame + Vec3(0, 0.05f, 0));
        still_(L"21_braciere_strada", flame + way * 8.0f + Vec3(0, 1.4f, 0), flame);
        const Vec3 lamp = g.world.lanterns[0].pos + Vec3(0, 1.5f, 0);
        still_(L"22_lanterna", lamp + Vec3(1.7f, 0.2f, 1.4f), lamp);
        stage(K_HOLLOW, 2.0f, spot);
        g.actors[1].home = Vec3(0.5f, 0, 0);
        g.player().active = false;
        const Vec3 at = g.actors[1].pos;
        view(at + Vec3(0.9f, 1.6f, -2.2f), at + Vec3(0, 1.3f, 0));
        r.resetHistory();
        for (int i = 0; i < 60; i++) {   // solo disegno: la posizione di casa qui sceglie la variante
            g.time += kStep;
            draw();
            if (i + 1 < 60) r.present(false);
        }
        snap(L"23_scordato_lumini");
        for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
    }
    // ---- L'Arno
    {
        const Vec3 a(3.4f, 0, -39.9f), b(30.2f, 0, 18.2f), mid = lerp3(a, b, 0.5f), along = normalize(b - a), west(-along.z, 0, along.x);
        const float deck = g.world.ground(mid.x, mid.z);
        still_(L"30_arno_ponente", mid + west * 9.5f + Vec3(0, deck + 3.2f, 0), mid + west * 90.0f + Vec3(0, -3.0f, 0));
        still_(L"31_arno_levante", mid - west * 9.5f + Vec3(0, deck + 3.2f, 0), mid - west * 90.0f + Vec3(0, -3.0f, 0));
        still_(L"32_arno_pila", mid + west * 24.0f - along * 14.0f + Vec3(0, -1.0f, 0), mid - along * 14.0f + Vec3(0, -2.2f, 0));
        const Vec3 quay = g.world.openSpot({-200.0f, -31.0f}, 0.5f, 20.0f);
        float best = 1e9f;
        Vec3 toRiver(0, 0, 1);
        for (int i = 0; i < 32; i++)
            for (float s = 1.0f; s < 60.0f && s < best; s += 0.25f)
                if (g.world.map.inWater(P2(quay + yawDir(i * TAU / 32) * s))) best = s, toRiver = yawDir(i * TAU / 32);
        const Vec3 edge = quay + toRiver * (best - 0.6f), run(-toRiver.z, 0, toRiver.x);
        const float y = g.world.ground(edge.x, edge.z);
        still_(L"33_arno_spalletta", edge + Vec3(0, y + 2.2f, 0), edge + toRiver * 14.0f + run * 8.0f + Vec3(0, -3.2f, 0));
        still_(L"34_arno_riva", edge + toRiver * 7.0f + Vec3(0, -1.2f, 0), edge + run * 16.0f + toRiver * 1.0f + Vec3(0, -2.4f, 0));
        logf("Spalletta a %.1f m dal Lungarno", best);
    }
    // ---- Lucciole: un prato e un giardino di notte
    {
        auto lawn = [&](const std::wstring& name, const P2& near_) {
            float best = 1e9f;
            Vec3 c(near_.x, 0, near_.z);
            for (const MapPoly& m : g.world.map.green) {
                const P2 q = m.center();
                const float d = len2(q - near_);
                if (d < best && g.world.map.buildingAt(q) < 0) best = d, c = Vec3(q.x, 0, q.z);
            }
            const float y = g.world.ground(c.x, c.z);
            logf("Prato in %.1f %.1f", c.x, c.z);
            still_(name, c + Vec3(5.0f, y + 1.5f, 5.0f), c + Vec3(0, y + 0.7f, 0));
        };
        lawn(L"40_prato_miracoli", P2(-440.0f, 715.0f));
        lawn(L"41_giardino", P2(-96.0f, 350.0f));
        lawn(L"42_giardino_sud", P2(-200.0f, -150.0f));
    }
    // ---- Il fendente pesante visto come si gioca, da dietro
    stage(K_HOLLOW, 2.2f, spot);
    view(g.player().pos + Vec3(1.1f, 2.3f, -3.6f), g.player().pos + Vec3(0, 1.1f, 1.2f));
    settle();
    {
        const float hp = g.actors[1].hp;
        g.startAttack(0, PA_HEAVY);
        until([&] { return g.actors[1].hp < hp; }, 200);
        series(L"50_pesante_da_dietro", {1, 4, 9});
    }
    // ---- Lo stesso colpo con la risoluzione 3D al 50% e con l'FXAA: gli effetti devono restare
    for (int mode = 0; mode < 2; mode++) {
        GraphicsSettings s = g.settings.gfx;
        if (mode == 0) s.renderScale = 50;
        else s.taa = false, s.fxaa = true;
        r.applySettings(s);
        stage(K_HOLLOW, 1.7f, spot);
        side(1.7f, 2.5f, 1.45f);
        settle();
        const float hp = g.actors[1].hp;
        g.startAttack(0, PA_LIGHT1);
        until([&] { return g.actors[1].hp < hp; }, 200);
        series(mode == 0 ? L"51_scala50" : L"52_fxaa", {3});
    }
    r.applySettings(g.settings.gfx);
    r.shutdown();
    window.destroy();
    return 0;
}
// Confronto fra il personaggio classico e quello scolpito: stessa posa, stessa camera.
int runCharacters(const std::wstring& dir) {
    CreateDirectoryW(dir.c_str(), nullptr);
    logOpen(dir + L"\\personaggi.log");
    Window window;
    if (!window.create(L"Vespro personaggi", 1280, 720, false)) return 1;
    static Renderer r;
    if (!r.init(window.hwnd, 1280, 720)) return 2;
    r.keepTextureSets = true;   // le foto cambiano stile di continuo
    if (!r.load(findAssets(), appDataDir() + L"\\shaders", [&](const char* text, float amount) {
            window.pump();
            r.loadingFrame(text, amount);
        }))
        return 3;
    static Game g;
    g.init(false);
    g.god = true;
    loadCharacters(r, findAssets());
    uploadWorld(r, g.world);
    g.world.releaseGeometry();
    g.screenW = 1280;
    g.screenH = 720;
    Bot bot{g, {}};
    bot.newGame();
    g.photoCam = true;

    const bool gentle = GetEnvironmentVariableW(L"VESPRO_SENZA_TEMPI", nullptr, 0) > 0;
    auto frame = [&](float dt) {
        window.pump();
        drawFrame(g, r, 1.0f, dt);
        if (gentle) Sleep(12);   // c'e un altro gioco aperto: la scheda video resta quasi tutta a lui
    };
    auto run = [&](float seconds) {
        for (int i = 0; i < (int)(seconds / kStep); i++) {
            bot.step();
            frame(kStep);
            r.present(false);
        }
    };
    // yaw: da che parte guarda la camera rispetto al personaggio (0 = di fronte).
    auto aim = [&](float angle, float dist, float height, float look) {
        const Actor& p = g.player();
        g.photoEye = p.pos + yawDir(p.yaw + angle) * dist + Vec3(0, height, 0);
        g.photoTarget = p.pos + Vec3(0, look, 0);
    };
    auto both = [&](const std::wstring& name) {
        for (int sculpted = 0; sculpted < 2; sculpted++) {
            g.settings.gfx.sculpted = sculpted != 0;
            r.applySettings(g.settings.gfx);
            r.resetHistory();
            for (int i = 0; i < 10; i++) {
                frame(0);
                r.present(false);
            }
            frame(0);
            r.screenshot(dir + L"\\" + name + (sculpted ? L"_b" : L"_a") + L".png");
            r.present(false);
        }
    };
    auto reset = [&] {
        g.spawnActors();
        g.mode = M_PLAY;
        for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
        Actor& p = g.player();
        p.pos = p.prevPos = {0, g.world.ground(0, 334), 334};
        p.yaw = p.prevYaw = PI;   // verso il sole basso
        g.camYaw = PI;
        bot.in = GameInput();
        aim(PI, 4.6f, 2.4f, 1.3f);   // le simulazioni girano solo vicino alla camera
        run(1.2f);
    };

    reset();
    const struct {
        const wchar_t* name;
        float angle, dist, height, look;
    } views[] = {{L"01_fronte", 0.0f, 2.7f, 1.35f, 1.05f},  {L"02_tre_quarti", 0.75f, 2.7f, 1.5f, 1.05f},
                 {L"03_fianco", PI * 0.5f, 2.7f, 1.3f, 1.05f}, {L"04_spalle", PI, 2.7f, 1.6f, 1.05f},
                 {L"05_busto", 0.45f, 1.25f, 1.7f, 1.45f},   {L"06_gioco", PI, 4.6f, 2.4f, 1.3f},
                 {L"14_mani", 0.9f, 1.15f, 1.2f, 0.95f},     {L"15_piedi", 0.7f, 1.05f, 0.62f, 0.14f},
                 {L"16_mantello", PI * 0.72f, 2.8f, 1.6f, 1.0f}};
    for (const auto& v : views) {
        aim(v.angle, v.dist, v.height, v.look);
        both(v.name);
    }
    auto pose = [&](const wchar_t* name, float seconds, float angle, const std::function<void()>& act) {
        reset();
        act();
        run(seconds);
        aim(angle, 4.8f, 2.5f, 1.2f);   // distanza della camera di gioco
        both(name);
    };
    pose(L"07_corsa", 0.55f, PI * 0.5f, [&] { bot.in.moveY = 1; bot.in.sprint = true; });
    pose(L"08_schivata", 0.22f, PI * 0.6f, [&] { bot.in.moveY = 1; bot.in.dodge = true; });
    pose(L"09_attacco", 0.26f, 0.8f, [&] { bot.in.light = true; });
    pose(L"10_attacco_pesante", 0.55f, -0.8f, [&] { bot.in.heavy = true; });
    pose(L"11_parata", 0.45f, 0.6f, [&] { bot.in.block = true; bot.in.blockPressed = true; });
    reset();
    g.restAt(0);
    g.mode = M_PLAY;
    for (size_t i = 1; i < g.actors.size(); i++) g.actors[i].active = false;
    aim(0.8f, 2.8f, 1.3f, 0.7f);
    run(1.2f);
    aim(0.8f, 2.8f, 1.3f, 0.7f);
    both(L"12_seduto");
    reset();
    g.god = false;
    g.damage(0, 100000, 0, g.player().pos + yawDir(g.player().yaw), DF_UNPARRYABLE, 1);
    run(1.6f);
    aim(PI * 0.5f, 3.0f, 2.0f, 0.3f);
    both(L"13_caduta");
    // Tutti i tipi, in due file davanti alla camera (senza simulazione: stanno fermi).
    {
        const Kind rows[3][7] = {{K_HOLLOW, K_HOLLOW, K_HOLLOW, K_ELIA, K_GHELARDI, K_GALILEO, K_KINZICA},
                                 {K_MONK, K_BRUTE, K_KNIGHT, K_CAMPIONE, K_CONTE, K_PENDENTE, K_KINZICA_LOST},
                                 {K_UGOLINO, K_ADA, K_ELIA_BOY, K_NINA, K_TOMMASO, K_BRUNO, K_PLAYER}};
        const Vec3 homes[] = {{0, 0, 0}, {0.5f, 0, 0}, {0.7f, 0, 0.1f}};
        auto photo = [&](const std::wstring& name, const Vec3& eye, const Vec3& look) {
            g.photoEye = eye;
            g.photoTarget = look;
            both(name);
        };
        for (int row = 0; row < 3; row++) {
            reset();
            g.player().pos = g.player().prevPos = {0, g.world.ground(0, 345), 345};
            const float gap = row == 1 ? 1.7f : 0.95f, z = 333;
            for (int i = 0; i < 7 && i + 1 < (int)g.actors.size(); i++) {
                Actor& a = g.actors[i + 1];
                a.kind = rows[row][i];
                a.active = true;
                a.state = ST_IDLE;
                a.phase = 0;
                a.home = i < 3 && !row ? homes[i] : Vec3();
                const float x = (3 - i) * gap;
                a.pos = a.prevPos = {x, g.world.ground(x, z), z};
                a.yaw = a.prevYaw = 0;   // guardano verso +Z, dove sta la camera
            }
            const float y = g.world.ground(0, z);
            const std::wstring tag = row == 1 ? L"_b" : row ? L"_c" : L"_a";
            photo(L"18_fila" + tag, {0, y + (row == 1 ? 2.6f : 1.7f), z + (row == 1 ? 9.0f : 5.6f)}, {0, y + (row == 1 ? 1.5f : 0.95f), z});
            for (int i = 0; i < 7; i++) {
                const float x = (3 - i) * gap, s = kindDef(rows[row][i]).scale;
                photo(L"19_volto" + tag + std::to_wstring(i), {x + 0.22f * s, y + 1.72f * s, z + 0.95f * s}, {x, y + 1.65f * s, z});
            }
        }
    }
    // Le vesti lunghe in movimento: la gonna deve seguire le gambe.
    {
        reset();
        g.player().pos = g.player().prevPos = {0, g.world.ground(0, 345), 345};
        Actor& a = g.actors[1];
        a.active = true;
        a.home = Vec3();
        a.pos = a.prevPos = {0, g.world.ground(0, 333), 333};
        a.yaw = a.prevYaw = 0;
        const float y = g.world.ground(0, 333);
        g.photoEye = {3.1f, y + 1.3f, 335.6f};
        g.photoTarget = {0, y + 0.85f, 333};
        const std::pair<Kind, const wchar_t*> robed[] = {{K_MONK, L"monaco"}, {K_KINZICA, L"kinzica"}};
        for (const auto& who : robed) {
            a.kind = who.first;
            a.state = ST_IDLE;
            a.t = 0;
            a.speed = 4.5f;
            for (int i = 0; i < 2; i++) {
                a.walkPhase = 1.0f + i * 3.14f;
                both(std::wstring(L"21_") + who.second + L"_corsa" + std::to_wstring(i));
            }
            a.speed = 0;
        }
        a.kind = K_MONK;
        a.state = ST_ATTACK;
        a.attack = 0;
        a.t = 1.05f;
        both(L"21_monaco_attacco");
        a.state = ST_IDLE;
        a.t = 0;
    }
    // Il passo registrato a sei istanti, di lato: prima al passo, poi di corsa, disarmato e armato.
    {
        const std::pair<Kind, float> strips[] = {{K_ELIA, 1.7f}, {K_ELIA, 5.0f}, {K_HOLLOW, 1.7f}, {K_HOLLOW, 5.0f}};
        for (int s = 0; s < 4; s++) {
            reset();
            g.player().pos = g.player().prevPos = {12, g.world.ground(12, 333), 333};
            for (int i = 0; i < 6; i++) {
                Actor& a = g.actors[1 + i];
                a.active = true;
                a.kind = strips[s].first;
                a.home = Vec3();
                a.state = ST_IDLE;
                a.t = 0;
                a.speed = strips[s].second;
                a.walkPhase = TAU * i / 6.0f;
                const float z = 333 + (i - 2.5f) * 1.35f;
                a.pos = a.prevPos = {0, g.world.ground(0, z), z};
                a.yaw = a.prevYaw = 0;
            }
            const float y = g.world.ground(0, 333);
            g.photoEye = {6.2f, y + 1.15f, 333};
            g.photoTarget = {0, y + 0.95f, 333};
            both(L"27_passo" + std::to_wstring(s));
            for (int i = 0; i < 6; i++) g.actors[1 + i].speed = 0;
        }
    }
    // Monumenti, lampioni e auto da vicino.
    {
        reset();
        g.settings.gfx.sculpted = true;
        r.applySettings(g.settings.gfx);
        auto photo = [&](const std::wstring& name, const Vec3& eye, const Vec3& look) {
            g.player().pos = g.player().prevPos = {eye.x, g.world.ground(eye.x, eye.z - 8.0f), eye.z - 8.0f};
            g.photoEye = eye;
            g.photoTarget = look;
            r.resetHistory();
            for (int i = 0; i < 10; i++) {
                frame(0);
                r.present(false);
            }
            frame(0);
            r.screenshot(dir + L"\\" + name + L".png");
            r.present(false);
            logf("%ls: triangoli ombre %lld / %lld / %lld, scena %lld (minuteria scartata %lld)", name.c_str(), r.statTriangles[0],
                 r.statTriangles[1], r.statTriangles[2], r.statTriangles[3], r.statTriangles[4]);
        };
        photo(L"28_lontano", {0, 7.0f, 236}, {16, 9.0f, 340});
        photo(L"29_tetti", {4, 9.0f, 150}, {-10, 5.0f, 215});
        photo(L"22_duomo", {20, 1.8f, 321.5f}, {38, 10.0f, 332});
        photo(L"23_battistero", {-18, 2.0f, 358}, {-39, 8.5f, 338});
        photo(L"24_lampione_auto", {-8.5f, 1.8f, 290}, {-13.5f, 1.3f, 297});
        photo(L"25_camposanto", {-22, 2.0f, 392}, {-35, 5.0f, 400});
        photo(L"26_borgo_portico", {-6, 2.2f, 166}, {-14, 4.0f, 178});
    }
    // Costo di 16 personaggi scolpiti alla risoluzione dello schermo (non con altri giochi aperti).
    if (GetEnvironmentVariableW(L"VESPRO_SENZA_TEMPI", nullptr, 0) == 0) {
        dressEveryoneForBenchmark();
        r.resize(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
        g.screenW = r.width();
        g.screenH = r.height();
        g.god = true;
        reset();
        for (size_t i = 1; i < g.actors.size() && i <= 15; i++) {
            Actor& a = g.actors[i];
            const float x = ((int)(i - 1) % 5 - 2) * 1.6f, z = 327.0f - (float)((i - 1) / 5) * 2.2f;
            a.active = true;
            a.pos = a.prevPos = {x, g.world.ground(x, z), z};
        }
        aim(PI, 6.0f, 3.0f, 1.0f);
        for (int sculpted = 0; sculpted < 2; sculpted++) {
            g.settings.gfx.sculpted = sculpted != 0;
            r.applySettings(g.settings.gfx);
            for (int i = 0; i < 40; i++) {
                frame(kStep);
                r.present(false);
            }
            r.finish();
            LARGE_INTEGER f, t0, t1;
            QueryPerformanceFrequency(&f);
            QueryPerformanceCounter(&t0);
            for (int i = 0; i < 200; i++) {
                frame(kStep);
                r.present(false);
            }
            r.finish();
            QueryPerformanceCounter(&t1);
            logf("Folla %s (%dx%d): %.2f ms per fotogramma", sculpted ? "scolpita" : "classica", r.width(), r.height(),
                 1000.0 * (t1.QuadPart - t0.QuadPart) / f.QuadPart / 200.0);
            for (const GpuTiming& t : r.timings()) logf("    %-12s %.2f ms", t.name, t.ms);
            r.screenshot(dir + L"\\17_folla" + (sculpted ? L"_b" : L"_a") + L".png");
            r.present(false);
        }
    }
    r.shutdown();
    window.destroy();
    return 0;
}
