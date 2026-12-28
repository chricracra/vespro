// Storia: scelte, dialoghi, frammenti del diario, introduzione e finali. Solo dati e funzioni pure.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
#include "../core/math.h"

// Scelte (0 = ancora da fare). Si salvano con la partita.
enum { KZ_NONE, KZ_HELPED, KZ_LEFT };         // Kinzica sul Lungarno
enum { CT_NONE, CT_NAMES, CT_HUNGER };        // Il conte Ugolino
enum { GL_NONE, GL_LISTEN, GL_SNUFF };        // La confessione di Galileo
enum { AD_NONE, AD_ASKED, AD_FOUND, AD_TRUTH, AD_LIE };   // Ada e Tommaso (il peso delle Voci)
enum { MA_NONE, MA_KEPT, MA_LET_GO };          // Marta, quando comincia a dimenticare
enum { BR_NONE, BR_ASKED, BR_DONE };           // I lumini di Bruno
enum Ending { END_NONE, END_MEMORY, END_STONE, END_CYCLE, END_GIFT };
enum { FINAL_STOP = 1, FINAL_SWING = 2, FINAL_DIVE = 3 };

enum NoteId {
    NT_REGISTRO, NT_VOLANTINO, NT_VERBALE, NT_DISEGNO, NT_KINZICA, NT_MARTA, NT_LAPIDE, NT_TACCHE, NT_TACCUINO,
    NT_LETTERA, NT_COUNT
};

// Momenti che accadono una volta sola (bit di StoryState::seen).
enum SeenId {
    SEEN_AWAKE, SEEN_SABOTAGE, SEEN_PENDENTE, SEEN_GHOST0, SEEN_GHOST1, SEEN_GHOST2, SEEN_GHOST3,
    SEEN_PROLOGUE, SEEN_MEM_SPIRES, SEEN_MEM_MARKET, SEEN_MEM_FALL, SEEN_WEIGHTS
};

struct StoryState {
    int kinzica = KZ_NONE, count = CT_NONE, galileo = GL_NONE, ending = END_NONE;
    uint32_t notes = 0;   // frammenti letti
    uint32_t seen = 0;    // momenti gia vissuti
    int ada = AD_NONE, marta = MA_NONE, bruno = BR_NONE, promise = 0;
    uint32_t lumini = 0;  // lumini di Bruno riaccesi (bit)
    uint64_t radio = 0;   // messaggi di Marta gia arrivati
    int litCount() const { int n = 0; for (int i = 0; i < 4; i++) n += (lumini >> i) & 1u; return n; }
    bool voices() const { return ada == AD_TRUTH || ada == AD_LIE; }
    bool hasNote(int n) const { return (notes >> n) & 1u; }
    bool hasSeen(int n) const { return (seen >> n) & 1u; }
    void markSeen(int n) { seen |= 1u << n; }
    // Tutto cio che serve per il vero finale.
    bool giftPossible() const { return kinzica == KZ_HELPED && count == CT_NAMES && galileo == GL_LISTEN && hasNote(NT_VERBALE); }
};

struct NoteText {
    const char* title;
    const char* body;
};
const NoteText& noteText(int id);

enum DialogId {
    DLG_NONE, DLG_AWAKE, DLG_GALILEO, DLG_KINZICA, DLG_KINZICA_HELP, DLG_KINZICA_GO, DLG_KINZICA_THANKS, DLG_SABOTAGE,
    DLG_COUNT, DLG_COUNT_NAMES, DLG_COUNT_HUNGER, DLG_CONFESS, DLG_CONFESS_LISTEN, DLG_CONFESS_SNUFF, DLG_PENDENTE, DLG_FINAL,
    // I ricordi del 2019
    DLG_P_START, DLG_P_ROSA, DLG_P_PROMISE, DLG_P_PROMISE_YES, DLG_P_PROMISE_SULK, DLG_P_FIREWORKS,
    DLG_M_SPIRES, DLG_M_SPIRES_NAME, DLG_M_SPIRES_END, DLG_M_MARKET, DLG_M_MARKET_BREAD, DLG_M_MARKET_END,
    DLG_M_FALL, DLG_M_FALL_HELD, DLG_M_FALL_LOOKED,
    // La gente della citta
    DLG_ADA, DLG_ADA_WAIT, DLG_TOMMASO, DLG_ADA_CHOICE, DLG_ADA_TRUTH, DLG_ADA_LIE, DLG_ADA_AFTER,
    DLG_BRUNO, DLG_BRUNO_WAIT, DLG_BRUNO_DONE, DLG_BRUNO_AFTER,
    DLG_MARTA, DLG_MARTA_KEEP, DLG_MARTA_GO, DLG_WEIGHTS,
    DLG_IDS
};

// L'umore di una battuta: i valori coincidono con le espressioni del viso (game/characters.h).
enum Mood { MOOD_NEUTRAL, MOOD_SMILE, MOOD_SAD, MOOD_ANGRY, MOOD_SURPRISE, MOOD_PAIN };
struct DialogLine {
    const char* who;    // "" = narrazione
    const char* text;
    int mood = MOOD_NEUTRAL;
};
struct DialogOption {
    std::string label;
    int result;
    bool enabled;
};
struct Dialog {
    int id = DLG_NONE;
    std::vector<DialogLine> lines;
    std::vector<DialogOption> options;   // mostrate dopo l'ultima battuta
};
// 'region' serve alle battute di Galileo, che cambiano lungo il percorso.
Dialog makeDialog(int id, const StoryState& s, int region);

Ending resolveEnding(const StoryState& s, int finalChoice);
const char* endingName(Ending e);
std::vector<std::string> endingLines(Ending e, const StoryState& s);

// La radio di Marta: un messaggio non ancora sentito per questo punto della storia (-1 se non ce ne sono).
int nextRadio(const StoryState& s, int chapter);
const char* radioText(int id);

// Inquadratura dell'introduzione: la camera scivola da A a B.
struct IntroShot {
    Vec3 eyeA, eyeB, targetA, targetB;
    float duration;
    const char* who;
    const char* text;
    int anchor;          // INTRO_*: a che cosa sono relative le quattro posizioni
};
enum IntroAnchor { INTRO_CITY, INTRO_TOWER, INTRO_LAB, INTRO_ELIA };
const std::vector<IntroShot>& introShots();
constexpr int kIntroBlast = 5;   // inquadratura in cui il Pendolo esplode
