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
enum Ending { END_NONE, END_MEMORY, END_STONE, END_CYCLE, END_GIFT };
enum { FINAL_STOP = 1, FINAL_SWING = 2, FINAL_DIVE = 3 };

enum NoteId {
    NT_REGISTRO, NT_VOLANTINO, NT_VERBALE, NT_DISEGNO, NT_KINZICA, NT_MARTA, NT_LAPIDE, NT_TACCHE, NT_TACCUINO,
    NT_LETTERA, NT_COUNT
};

// Momenti che accadono una volta sola (bit di StoryState::seen).
enum SeenId { SEEN_AWAKE, SEEN_SABOTAGE, SEEN_PENDENTE, SEEN_GHOST0, SEEN_GHOST1, SEEN_GHOST2, SEEN_GHOST3 };

struct StoryState {
    int kinzica = KZ_NONE, count = CT_NONE, galileo = GL_NONE, ending = END_NONE;
    uint32_t notes = 0;   // frammenti letti
    uint32_t seen = 0;    // momenti gia vissuti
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
    DLG_IDS
};

struct DialogLine {
    const char* who;    // "" = narrazione
    const char* text;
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
