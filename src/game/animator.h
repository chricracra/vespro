// Chi muove i corpi: sceglie i movimenti registrati, li adatta ai tempi del gioco e li sfuma uno nell'altro.
// Riguarda solo il disegno: la simulazione (colpi, parate, distanze) resta quella di anim.cpp.
#pragma once
#include <string>
#include "anim.h"
#include "clips.h"

// Quello che un attore si porta dietro da un fotogramma all'altro.
struct AnimState {
    RigPose shown, from;
    int key = -1;              // quale movimento sta facendo
    float fade = 1, fadeTime = 0.2f;
    float phase = 0;           // giro della camminata (0..1)
    float speed = 0;           // velocita smussata
    float turn = 0;            // gambe girate rispetto al busto (radianti)
    float guard = 0;           // quanto e alzata la guardia
    float stance = 0;          // quanto e in posizione di combattimento
    float clock = 0;           // orologio dei respiri, diverso per ognuno
    float last = -1;
    float lastT = 0;           // per accorgersi che lo stesso movimento e ricominciato
    // L'ultima correzione verso l'arma simulata: se il colpo viene interrotto, si scioglie in un attimo.
    float holdArm = 0, holdBody = 0;
    Vec3 holdPelvis, holdShoulder, holdWrist;
    Quat holdHand;
    bool holdPlant = false;
    // Il viso e la celata, che passano da un'espressione all'altra senza scatti.
    float face[kFaceMorphs] = {};
    float visor = 0, faceTime = -1;
};

struct PoseInput {
    const Actor* actor = nullptr;
    float t = 0, time = 0;     // tempo nello stato e orologio di gioco
    Pose pose{};               // la posa calcolata (con i ritocchi delle scene)
    bool scripted = false;     // scene recitate: vale solo la posa calcolata
    bool talking = false;
    bool sheathed = false;   // nei dialoghi la lama e riposta
    bool alert = false;      // in combattimento: la guardia bassa; altrimenti si sta dritti
    float headPitch = 0, headTurn = 0;   // gradi, ritocchi delle scene
};

// Il corpo di un fotogramma, nello spazio del personaggio (piedi nell'origine, sguardo verso +Z, scala 1).
struct RigFrame {
    Quat rot[B_COUNT];    // rotazione di ogni osso rispetto alla posa di riposo
    Vec3 pos[B_COUNT];
    float yaw = 0;        // il verso in cui disegnarlo (nelle schivate segue il movimento)
};

class Animator {
public:
    ClipLib lib;
    bool ready = false;
    // Solo per le prove: impone a tutti questa clip a questo istante.
    std::string forced;
    float forcedTime = 0;
    bool load(const std::wstring& assetDir);
    void pose(const PoseInput& in, const Rig& rig, AnimState& state, RigFrame& out) const;
    // Un movimento solo, ripetuto: per la gente per strada, senza dissolvenze ne memoria.
    void loop(const Rig& rig, const char* name, float time, RigFrame& out, bool relaxed = false) const;   // relaxed: piedi vicini
    // A che istante del passo si e dopo tanti metri (cosi i piedi non scivolano).
    float walkTime(const Rig& rig, const char* name, float metres, float scale) const;
    // Le dita chiuse a pugno sull'arma, per chi si muove con le pose calcolate: da moltiplicare per la matrice della mano.
    void fist(const Rig& rig, Mat4 out[30]) const;

    // Matrici per il disegno (riposo -> mondo).
    static void matrices(const Rig& rig, const RigFrame& f, const Mat4& world, Mat4 out[kBones]);
    // Lo scheletro di gioco ricavato dal corpo: ci si appendono armi, mantello, lampada e occhi.
    static Skeleton gameSkeleton(const Rig& rig, const Mat4 bones[kBones]);

private:
    void computed(const Pose& pose, const Rig& rig, RigPose& out) const;
    void clip(const char* name, float time, bool loop, RigPose& out) const;
    float length_(const char* name) const;
};
