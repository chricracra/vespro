// Stato e logica di gioco. Non dipende da finestra o GPU: i test la eseguono "a vuoto".
#pragma once
#include "anim.h"
#include "cosmetics.h"
#include "story.h"
#include "types.h"
#include "world.h"

enum Mode { M_TITLE, M_PLAY, M_PAUSE, M_OPTIONS, M_CONTROLS, M_LANTERN, M_LEVELUP, M_TRAVEL, M_ENDING, M_GRAPHICS, M_TECHNIQUES, M_INTRO, M_DIALOG, M_NOTE, M_JOURNAL, M_MAP };
enum Buffered { B_NONE, B_LIGHT, B_HEAVY, B_DODGE, B_JUMP, B_HEAL, B_ART };
constexpr float kChargeNeeded = 0.45f;   // tenuta minima per il colpo caricato
constexpr float kArtCost = 50.0f;        // Fervore speso dall'arte della lama
enum DamageFlags { DF_MELEE = 1, DF_MAGIC = 2, DF_JUMPABLE = 4, DF_UNPARRYABLE = 8, DF_HEAVY = 16 };
enum Interact { IA_NONE, IA_LANTERN, IA_DROP, IA_TOWER, IA_NPC, IA_NOTE, IA_LUMINO };
enum NpcType { NPC_GALILEO, NPC_KINZICA, NPC_COUNT, NPC_ADA, NPC_TOMMASO, NPC_BRUNO };
// I ricordi giocabili del 2019 (memory.cpp).
enum MemoryId { MEM_NONE, MEM_PROLOGUE, MEM_SPIRES, MEM_MARKET, MEM_FALL, MEM_COUNT };
struct Npc {
    int type;
    Vec3 pos;
    float yaw;
};
Actor makeActor(Kind kind, const Vec3& pos, float yaw);

struct MenuRect {
    float x, y, w, h;
};

struct Debris {
    Vec3 pos, vel, rot, spin, size;
    float life;
    int type;
};

class Game {
public:
    World world;
    std::vector<Actor> actors;          // [0] = giocatore
    std::vector<Projectile> projectiles;
    std::vector<Hazard> hazards;
    std::vector<ShockRing> rings;
    std::vector<Particle> particles;
    Settings settings;
    Cosmetics cosmetics;                // stoffe e corpi: solo per il disegno
    std::vector<uint8_t> broken;        // oggetti gia fracassati (tornano interi al riposo)
    std::vector<Debris> debris;
    Rng fxRng{99};                      // a parte: non altera le scelte dei nemici

    // Storia (story_game.cpp)
    StoryState story;                   // salvata
    Dialog dialog;
    int dialogLine = 0;
    float dialogTime = 0;
    bool choiceShown = false;
    float choiceMouseX = 0, choiceMouseY = 0;
    bool dialogCam = false;
    float titleYaw = 1000.0f;         // da dove si guarda il lumino nel titolo (scelto una volta)
    int labShot = -1;                 // inquadratura del laboratorio gia calcolata
    Vec3 labEyeDir, labTarget;
    bool photoCam = false;            // camera fissata dalle prove fotografiche (senza interfaccia)
    Vec3 photoEye, photoTarget;             // inquadratura sugli interlocutori
    Vec3 dialogEye, dialogTarget;
    int openNote = 0;
    Mode noteReturn = M_PLAY;
    int introShot = 0;
    float introTime = 0;
    std::string barkWho, barkText;      // battute al volo, senza fermare il gioco
    float barkTime = 0;
    bool defending = false;             // Kinzica sta raggiungendo la campana
    std::vector<int> defenders;
    float allyTimer = 0, pendingTimer = 0, afterTimer = 0;
    bool countUsed = false, countOffered = false;
    float ghostFade[4] = {0, 0, 0, 0};
    float radioTimer = 0, radioWalk = 0;   // la radio di Marta parla camminando
    float crowdTimer = 0;                  // la gente per strada: fra una frase e l'altra
    int crowdLine = 0;

    // Ricordi del 2019
    int memory = MEM_NONE, memoryBeat = 0;
    float memoryTime = 0, fallTime = -1;
    bool holding = false, heldAtFall = false, memoryBarked = false;
    Vec3 memoryRiver = Vec3(0, 0, 1);   // da che parte sta l'Arno
    float memoryEvening = 0;            // 0 tramonto, 1 sera fatta: per i fuochi
    float flashTime = 0;                // il bagliore dell'ultimo fuoco
    float splashTime = 0;               // quando e dove l'acqua si e chiusa
    Vec3 splashAt;
    bool purpleSky = false;
    Vec3 flashColour, memoryLumini = Vec3(0, -100, 0);
    Vec3 fallFrom, fallLedge;           // la caduta: da dove sale, dove arriva
    float fallSide = 1;
    static constexpr float kFallCut = 2.4f, kFallSlip = 4.2f;
    Vec3 ledgeToward(const Vec3& from) const;
    float fireworkTimer = 0;
    Actor nina;                         // non sta fra gli attori: nessuno puo toccarla
    std::vector<Actor> memoryFolk;
    std::vector<Vec3> memoryStalls;

    // Progressione (salvata)
    int echoes = 0, vigor = 10, endurance = 10, strength = 10;
    bool bossDead[kArenas] = {};      // nell'ordine delle arene (world.h)
    uint32_t lanternMask = 1;
    int curLantern = 0, deaths = 0;
    double playTime = 0;
    bool finished = false, dropActive = false;
    Vec3 dropPos;
    int dropAmount = 0;

    // Giocatore
    float stamina = 100, maxStamina = 100, staminaDelay = 0, hpGhost = 100;
    int flasks = 5, maxFlasks = 5;
    int combo = 0, lockTarget = -1;
    Buffered buffered = B_NONE;
    float bufferTime = 0, parryTime = 0, lockFlick = 0;
    int riposteTarget = -1;
    Vec3 jumpVel, lastSafe;
    Vec3 moveVel;                       // inerzia della camminata

    // Tecniche
    float fervor = 0;                   // 0..100, carica l'arte della lama
    float charge = 0;                   // tenuta del colpo caricato
    bool chargeArmed = false;
    float guardWindow = 0;              // contrattacco dopo una parata
    float dodgeWindow = 0;              // fendente appena finita la schivata
    float slowTime = 0;                 // nemici rallentati dopo una schivata perfetta
    float boostTime = 0, attackBoost = 1;
    bool dodgeRewarded = false, sprinting = false, sparked = false;

    // Flusso
    Mode mode = M_TITLE, returnMode = M_TITLE;
    int menuSel = 0;
    bool confirmNew = false, quit = false;
    bool inSession = false;             // vero solo a partita caricata: protegge il salvataggio
    int activeBoss = -1, region = 0, bossActor[kArenas] = {-1, -1, -1, -1, -1};
    float time = 0, bannerTime = 0, victoryTime = 0, deathTime = 0, fade = 1, hitstop = 0, shake = 0, hurtFlash = 0,
          dawn = 0, endTime = 0, toastTime = 0;
    std::string banner, victory, toast;
    int screenW = 1280, screenH = 720;
    bool captureRequested = false;

    // Camera
    float camYaw = 0, camPitch = 0.22f, camDist = 5.0f;
    Vec3 camPivot;

    // Strumenti di test
    bool god = false;
    bool persist = true;
    std::wstring saveDir;
    Rng rng{777};

    void init(bool persistData);
    void update(const GameInput& in, float dt);
    void look(float yaw, float pitch);
    Camera makeCamera(float alpha, float dt);
    // Il primo piano su chi sta parlando; falso se per questa battuta vale l'inquadratura larga.
    bool closeUp(Camera& c) const;

    Actor& player() { return actors[0]; }
    const Actor& player() const { return actors[0]; }

    // Partita
    void newGame();
    void continueGame();
    bool hasSave() const;
    bool loadGame();
    void saveGame();
    void loadSettings();
    void saveSettings();
    void spawnActors();
    void respawn();
    void restAt(int lantern);
    void refreshStats(bool heal);
    int level() const { return vigor + endurance + strength - 29; }
    int levelCost() const { return 60 + level() * 45; }
    float damageScale() const { return (1.0f + (strength - 10) * 0.08f) * (story.count == CT_HUNGER ? 1.2f : 1.0f); }
    const Difficulty& difficulty() const { return difficultyOf(settings.difficulty); }
    void cycleDifficulty(int dir) { settings.difficulty = (settings.difficulty + dir + kDifficulties) % kDifficulties; }
    void toTitle();
    void showToast(const std::string& s);
    Interact interactTarget(int* index) const;

    // Storia
    std::vector<Npc> npcs() const;
    void talkTo(const Npc& n);
    void readNote(int index);
    void openDialog(int id, const Vec3* focus = nullptr);
    void placeDialog(int id, const Vec3* focus);   // battute, posizioni e camera
    void chooseOption(int index);
    void closeDialog();
    void bark(const char* who, const char* text, float seconds = 3.5f);
    void finishStory(int choice);
    void startIntro();
    void setArenaWalls();
    bool arenaOpen(int arena) const;   // il guardiano si mostra gia
    void spawnOpenBosses();
    void startMemory(int id);
    void endMemory();
    const char* memoryTitle() const;
    const char* memoryGoal() const;
    std::vector<std::string> memoryMisplaced() const;
    bool handsJoined() const;
    bool memorySpot(Vec3& out, bool& needsHand, bool& needsPress) const;

    // Menu
    // Sfondo del titolo (anche mentre si sfogliano le opzioni aperte dal titolo).
    bool titleBackdrop() const { return mode == M_TITLE || ((optionPage() || helpPage()) && returnMode == M_TITLE); }
    bool optionPage() const { return mode == M_OPTIONS || mode == M_GRAPHICS; }
    bool helpPage() const { return mode == M_CONTROLS || mode == M_TECHNIQUES; }
    std::vector<std::string> menuItems() const;
    std::vector<MenuRect> menuRects(int count) const;
    MenuRect mapRect() const;                 // dove sta la carta di Pisa, in punti dello schermo
    bool mapPoint(const Vec3& p, float& x, float& y) const;

    // Combattimento
    void startAttack(int actor, int attack);
    void updateAttack(int actor, float dt);
    void damage(int target, float dmg, float poise, const Vec3& from, int flags, int attacker);
    void kill(int actor);
    void burst(const Vec3& pos, const Vec3& color, int count, float speed, float size, float life, bool additive, float gravity);
    // I mattoni degli effetti (fx.cpp).
    void fxSparks(const Vec3& at, const Vec3& dir, float spread, int count, float speed, const Vec3& color, float width = 0.04f);
    void fxDrops(const Vec3& at, const Vec3& dir, float spread, int count, float speed, const Vec3& color, float width = 0.08f);
    void fxFlash(const Vec3& at, const Vec3& color, float size, float life, float pull = 0.5f);
    void fxSlash(const Vec3& at, const Vec3& dir, const Vec3& color, float len, float width, float life);
    void fxRing(const Vec3& at, const Vec3& color, float size, float life, float pull = 0.5f);
    void fxDust(const Vec3& at, int count, float radius, float size, const Vec3& color);
    void fxChips(const Vec3& at, const Vec3& dir, int count, const Vec3& color);
    void fxHit(const Vec3& at, const Vec3& dir, bool heavy);
    void fxClang(const Vec3& at, const Vec3& dir, float strength);
    Vec3 hitAt, hitDir;          // il punto di contatto e il verso della lama del colpo in corso
    bool hitKnown = false;
    void sound(Sfx s, const Vec3& at, float volume = 1.0f, float pitch = 1.0f);
    bool invulnerable() const;
    void perfectDodge();
    void shoveCrowd();   // urtata, la gente si scansa (pubblica per la prova)

private:
    void sim(const GameInput& in, float dt);
    void updatePlayer(const GameInput& in, float dt);
    bool runBuffered(const Vec3& moveDir, float moveAmount);
    void startPlayerAttack(int attack);
    void plunge();
    void breakProps(const Vec3& from, const Vec3& to, float reach);
    void updateDebris(float dt);
    void toggleLock();
    int findLockTarget(float side) const;
    void updateLockCamera(float dt);
    void updateEnemy(int i, float dt);
    void sweepHits(int attacker, const Attack& k);
    void separate();
    void updateProjectiles(float dt);
    void updateHazards(float dt);
    void updateParticles(float dt);
    void updateTriggers(float dt);
    void updateDialog(const GameInput& in, float dt);
    void updateIntro(const GameInput& in, float dt);
    void updateStory(float dt);
    void updateMemory(const GameInput& in, float dt);
    void updateFall(float dt);
    void memoryFireworks(float dt);
    void memoryChoice(int dialogId, int result);
    void updateRadio(float dt);
    void updateCrowd(float dt);   // una frase da chi ti sta accanto
    struct { Vec3 pos; float yaw, camYaw, camPitch, hp, stamina; int flasks; } memoryReturn = {};
    void startDefense();
    void spawnKinzicaLost();
    void updateMenu(const GameInput& in);
    void menuActivate(int i);
    void menuBack();
    void menuAdjust(int i, int dir);
    void openMode(Mode m);
    void updateMusic();
    void updateEnding(const GameInput& in, float dt);
};
