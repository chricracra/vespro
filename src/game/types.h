// Tipi condivisi del gioco.
#pragma once
// Indici degli attacchi del giocatore (gli ultimi sono le tecniche).
enum PlayerAttack {
    PA_LIGHT1, PA_LIGHT2, PA_LIGHT3, PA_HEAVY, PA_RIPOSTE, PA_CHARGED, PA_SPRINT, PA_ROLL, PA_AIR, PA_PLUNGE,
    PA_GUARD, PA_BACKSTAB, PA_ART
};
#include <bitset>
#include <cstdint>
#include <string>
#include <vector>
#include "../core/math.h"
#include "../core/util.h"
#include "../platform/audio.h"
#include "../render/renderer.h"

constexpr float kStep = 1.0f / 60.0f;   // passo fisso della simulazione

// Dopo i guardiani: Kinzica perduta (nemica), poi i personaggi con cui si parla.
enum Kind { K_PLAYER, K_HOLLOW, K_MONK, K_BRUTE, K_KNIGHT, K_CAMPIONE, K_CONTE, K_PENDENTE, K_LAVANDAIA, K_CAPITANO, K_KINZICA_LOST, K_GALILEO, K_KINZICA, K_UGOLINO, K_ELIA, K_GHELARDI,
            K_NINA, K_ELIA_BOY, K_BRUNO, K_ADA, K_TOMMASO, K_ROSA, K_CITIZEN, K_COUNT };
// Chi non combatte: niente armatura, niente guardia.
inline bool isCivil(Kind k) { return k >= K_UGOLINO; }
enum State { ST_IDLE, ST_ATTACK, ST_ROLL, ST_BACKSTEP, ST_JUMP, ST_HEAL, ST_HURT, ST_STAGGER, ST_DEAD, ST_REST, ST_ROAR };
enum AnimId { AN_SLASH_R, AN_SLASH_L, AN_OVERHEAD, AN_THRUST, AN_SWEEP, AN_CAST, AN_CAST_UP, AN_STOMP, AN_LEAP, AN_COUNT };
enum AtkType {
    AT_MELEE,     // colpo d'arma
    AT_CHARGE,    // affondo con scatto
    AT_SHOCK,     // colpo d'arma + onda d'urto a terra
    AT_LEAP,      // balzo sul bersaglio
    AT_VOLLEY,    // dardi magici
    AT_GROUND,    // cerchi esplosivi a terra
    AT_NOVA,      // esplosione attorno a sé
    AT_RING,      // anelli in espansione (si saltano)
    AT_WAVE,      // lame d'energia
    AT_TELEPORT,
    AT_RIPOSTE,   // colpo critico del giocatore
    AT_PLUNGE,    // schianto dall'alto: danno all'atterraggio
    AT_ART        // arte della lama: onda d'energia del giocatore
};
enum { AF_UNPARRYABLE = 1, AF_HEAVY = 2 };

struct Attack {
    AnimId anim;
    AtkType type;
    float windup, active, recover;
    float damage, poise;
    float lunge;            // metri percorsi durante il colpo
    float track;            // velocità di rotazione verso il bersaglio (rad/s)
    float minR, maxR;       // distanze a cui l'IA lo sceglie
    float weight;           // 0 = solo come seguito di una combo
    int combo;              // indice del colpo successivo, -1 = nessuno
    int flags;
    int phase;              // fase minima del boss
    float radius;           // raggio per gli attacchi ad area
    float stamina;          // costo (solo giocatore)
};

enum Weapon { WP_SWORD, WP_GREATSWORD, WP_HALBERD, WP_MACE, WP_STAFF };
enum Head { HD_HELM, HD_HOOD, HD_BARE, HD_CROWN, HD_HORNS, HD_VEIL, HD_HUMAN };   // HUMAN: volto vivo, per i personaggi

struct Look {
    Vec3 armor, cloth, skin, trim;
    Head head;
    bool cape, shield, robe, pauldrons;
    Vec3 hair = Vec3();   // solo HD_HUMAN
    float beard = 0;      // lunghezza della barba
};

struct KindDef {
    const char* name;
    float hp, poise;
    float walk, run;
    float radius, scale;
    int echoes;
    float aggro, keep;     // raggio di allerta e distanza preferita
    bool boss, flinch;     // flinch: ogni colpo lo interrompe
    Weapon weapon;
    Look look;
    std::vector<Attack> attacks;
};
const KindDef& kindDef(Kind k);
float weaponLength(Weapon w);

struct Actor {
    Kind kind = K_PLAYER;
    Vec3 pos, prevPos;
    float yaw = 0, prevYaw = 0;
    Vec3 push;                        // spinta residua
    float air = 0, vy = 0;            // altezza dal suolo (salti e balzi)
    float hp = 1, maxHp = 1, poise = 1, maxPoise = 1, poiseDelay = 0;
    State state = ST_IDLE;
    float t = 0, dur = 0;             // tempo nello stato corrente
    int attack = -1;
    std::bitset<512> hitMask;          // un solo colpo per bersaglio a fendente
    bool fired = false, fired2 = false, sweeping = false;
    Vec3 prevBase, prevTip;
    Vec3 moveDir, leapFrom, leapTo;
    // Inseguendo per le strade: prossima tappa, quando ricalcolarla, da quanto il bersaglio non si vede.
    Vec3 waypoint;
    float repath = 0, unseen = 0;
    float speed = 0, walkPhase = 0;
    // IA
    bool aggro = false;
    float cooldown = 0, strafe = 1, strafeTimer = 0;
    Vec3 home;
    float homeYaw = 0;
    int phase = 0;
    int arena = -1;                   // indice dell'arena per i boss
    float flash = 0, barTimer = 0;
    bool blocking = false;
    bool crouching = false;
    bool active = true;
    bool alive() const { return active && state != ST_DEAD; }
    float height() const;
};

struct Projectile {
    Vec3 pos, vel;
    float life, radius, damage, poise, homing;
    int owner;
    bool wave;
    Vec3 color;
    std::bitset<512> hitMask;          // bersagli gia colpiti (onde del giocatore)
    int style = 0;                    // 1 = Rintocco, 2 = freccia di Kinzica
};
struct Hazard {
    Vec3 pos;
    float radius, delay, age, damage;
    bool done;
    Vec3 color;
    int owner;
};
struct ShockRing {
    Vec3 pos;
    float r, speed, maxR, damage;
    bool done;
    Vec3 color;
    int owner;
};
struct Particle {
    Vec3 pos, vel;
    float life, maxLife, size, gravity, drag;
    Vec3 color;
    float alpha;
    bool additive;
    // Solo disegno (render/fx.h). shape 0 = il pallino morbido di sempre.
    int shape = 0;
    float stretch = 0;        // scia: secondi di moto che si allungano dietro la testa
    Vec3 axis;                // tratto fermo (un fendente nell'aria): direzione...
    float length = 0;         // ...e lunghezza
    float rot = 0, spin = 0, grow = 0;
    float pull = 0;           // quanto si porta verso la camera, per non sparire dentro un corpo
    float seed = 0;
    bool bounce = false;      // rimbalza sul selciato
};

struct GameInput {
    float moveX = 0, moveY = 0;
    bool sprint = false, block = false, heavyHeld = false;
    // Pressioni (valgono per un solo passo di simulazione).
    bool blockPressed = false, dodge = false, jump = false, light = false, heavy = false, heal = false, interact = false,
         lock = false, pause = false, crouch = false, art = false, map = false;
    bool up = false, down = false, left = false, right = false, confirm = false, back = false;
    int mouseX = -1, mouseY = -1;
    bool mouseMoved = false, click = false;
    void clearEdges() {
        blockPressed = dodge = jump = light = heavy = heal = interact = lock = pause = crouch = art = map = false;
        up = down = left = right = confirm = back = mouseMoved = click = false;
    }
};

// Livelli di difficolta. «Normale» e il gioco cosi com'e stato bilanciato: tutti i fattori a 1.
struct Difficulty {
    const char* name;
    float taken;        // danni subiti
    float dealt;        // danni inflitti
    float pause;        // pausa dei nemici fra un attacco e l'altro (il caricamento del colpo non cambia)
    const char* note;   // la riga di spiegazione nei menu
};
constexpr int kDifficulties = 4, kNormal = 1;
inline const Difficulty& difficultyOf(int i) {
    static const Difficulty d[kDifficulties] = {
        {"Facile", 0.6f, 1.35f, 1.35f, "Colpi più leggeri e nemici che esitano: per godersi la storia."},
        {"Normale", 1.0f, 1.0f, 1.0f, "Il Vespro com'è stato pensato."},
        {"Difficile", 1.35f, 0.85f, 0.75f, "Ogni errore si paga, e i nemici incalzano."},
        {"Incubo", 1.8f, 0.72f, 0.55f, "Pochi colpi bastano. Per chi conosce già ogni mossa."},
    };
    return d[i < 0 || i >= kDifficulties ? kNormal : i];
}

struct Settings {
    GraphicsSettings gfx;
    int difficulty = kNormal;   // si cambia quando si vuole, dal titolo o dalle opzioni
    int master = 8, music = 6, sfx = 8;
    int sensitivity = 5;
    bool invertY = false;
};
