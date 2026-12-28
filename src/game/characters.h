// Personaggi scolpiti: il corpo di MakeHuman (dati CC0) portato nella posa di riposo dello scheletro di gioco,
// con armature ricavate dalla sua superficie e abiti, capelli e occhi dello stesso pacchetto. La simulazione
// non li conosce: sono solo grafica.
#pragma once
#include <string>
#include <vector>
#include "../render/renderer.h"
#include "anim.h"
#include "rig.h"

// Lo scheletro di gioco (13 matrici) esteso a tutte le ossa del disegno: serve alle pose calcolate e alle cadute.
void skeletonBones(const Skeleton& k, Mat4 out[kBones]);

enum Build { BUILD_MAN, BUILD_STRONG, BUILD_GAUNT, BUILD_OLD, BUILD_WOMAN, BUILD_CHILD,
             BUILD_CIVIL_MAN, BUILD_CIVIL_OLD, BUILD_CIVIL_WOMAN, BUILD_COUNT };   // civili: in giacca le spalle da armatura gonfiano

// Il viso di ognuno (ovale, naso, mento, zigomi) e le espressioni che puo fare, miscelabili tra loro.
enum FaceShape {
    SHAPE_PLAIN, SHAPE_ELIA, SHAPE_ELIA_BOY, SHAPE_GALILEO, SHAPE_CONTE, SHAPE_UGOLINO, SHAPE_BRUNO, SHAPE_GHELARDI, SHAPE_KINZICA,
    SHAPE_ADA, SHAPE_ROSA, SHAPE_NINA, SHAPE_TOMMASO, SHAPE_CITIZEN_A, SHAPE_CITIZEN_B, SHAPE_CITIZEN_C, SHAPE_HOLLOW, SHAPE_MONK,
    SHAPE_LAVANDAIA, SHAPE_COUNT
};
enum Expression {
    EXPR_BLINK, EXPR_SMILE, EXPR_SAD, EXPR_ANGRY, EXPR_SURPRISE, EXPR_PAIN,
    EXPR_AA, EXPR_E, EXPR_O, EXPR_U, EXPR_PP, EXPR_FF, EXPR_COUNT   // le ultime sei sono forme della bocca
};
static_assert(EXPR_COUNT == kFaceMorphs, "le espressioni e i pesi del disegno devono coincidere");

struct Worn {
    const wchar_t* name;           // cartella in assets\chars\clothes
    Vec3 tint = Vec3(1, 1, 1);
    Vec3 legs = Vec3(0, 0, 0);     // tinta a parte per i pantaloni (nero = la stessa del resto)
    int metal = -1;                // >= 0: materiale del gioco (MatId) al posto della texture, per elmi e ferri
    Vec3 outer = Vec3(0, 0, 0);    // con metal: colore di cio che sporge molto dalla testa (le corna)
    bool skirt = false;            // sotto la vita segue le gambe come una gonna
    float squeeze = 0;             // stringe il busto, perche non buchi la corazza che ci va sopra
    float pale = 0;                // quanto e scolorito (0..1): i vestiti di chi si e scordato
};

// Quanta pelle disegnare: sotto armature e tonache resta solo quella scoperta.
enum SkinParts { SKIN_ALL, SKIN_HEAD_HANDS, SKIN_HEAD, SKIN_NONE };

// Cio che si indossa o si porta addosso e distingue un nemico o un personaggio (vedi props.inl).
enum Gear {
    PROP_MORION, PROP_PLUME, PROP_CREST, PROP_BANNER, PROP_TARGE, PROP_CLOCK, PROP_CHAINS, PROP_IRON_CROWN, PROP_BELL,
    PROP_RUINS, PROP_WINGS, PROP_DRAPE, PROP_WASHING, PROP_RAGS, PROP_CANDLES, PROP_MASK, PROP_CAP, PROP_CURLS, PROP_BRAID, PROP_KERCHIEF, PROP_RUFF,
    PROP_SHAWL, PROP_CAPELET, PROP_FUR
};
// Il punto di una fiammella, nella posa di riposo, e l'osso che la porta.
struct Tip {
    int bone;
    Vec3 at;
};

struct ArmorStyle {
    Build build = BUILD_STRONG;
    bool helmet = true;
    int emblem = 0;   // 1 croce di Santo Stefano, 2 fasce del Gioco del Ponte, 3 croce di Pisa
    bool mail = true;              // la maglia sotto le piastre di busto e braccia (no se c'e una tunica)
    bool comb = true;              // la cresta dorata dell'elmo
    float bigPauldron = 0;         // uno spallaccio destro piu grande, con le punte (0 = come l'altro)
    FaceShape face = SHAPE_PLAIN;   // la testa su cui si misura l'elmo
};

struct PersonSpec {
    Build build = BUILD_MAN;
    FaceShape face = SHAPE_PLAIN;
    const wchar_t* skin = nullptr;    // percorso sotto assets\chars\skins
    std::vector<Worn> wear;
    const wchar_t* hair = nullptr;    // cartella in assets\chars\hair
    const wchar_t* brows = nullptr;   // cartella in assets\chars\eyebrows
    const wchar_t* eyes = nullptr;    // colore in assets\chars\eyes\materials
    const wchar_t* lashes = nullptr;  // cartella in assets\chars\eyelashes; con le ciglia arrivano anche denti e lingua
    Vec3 skinTint = Vec3(1, 1, 1), hairTint = Vec3(1, 1, 1);
    float skinPale = 0, grime = 0;    // pelle smorta, abiti consumati
    float hairPale = 0;               // capelli ingrigiti
    SkinParts skinParts = SKIN_ALL;
};

struct BodyData;
struct LibData;

class CharacterLib {
public:
    ~CharacterLib();
    // Legge assets\chars; falso se mancano i file (il gioco usa allora i personaggi a pezzi).
    bool load(const std::wstring& assetDir);
    // Armatura completa nei colori di 'look'.
    SkinnedMesh knight(const Look& look, const ArmorStyle& style = ArmorStyle()) const;
    SkinnedMesh robe(const Look& look, Build build) const;     // tonaca (senza testa ne mani)
    SkinnedMesh coat(Build build, const Vec3& colour, float hem = 0.53f, float puff = 0.030f) const;   // camice aperto
    SkinnedMesh hood(Build build, const Vec3& colour, FaceShape face = SHAPE_PLAIN) const;   // cappuccio
    SkinnedMesh statue(const Look& look) const;                // Colosso di marmo
    SkinnedMesh dress(Build build, const Vec3& colour, const Vec3& trim) const;   // vestito estivo al ginocchio
    SkinnedMesh apron(Build build, const Vec3& colour) const;  // grembiule
    SkinnedMesh prop(Gear what, Build build, FaceShape face, const Vec3& colour, const Vec3& accent = Vec3(),
                     std::vector<Tip>* tips = nullptr) const;
    SkinnedMesh beard(Build build, const Vec3& colour, float length, FaceShape face = SHAPE_PLAIN) const;
    // Una persona vestita.
    SkinnedMesh person(const PersonSpec& spec) const;
    // Posizione degli occhi nella posa di riposo.
    bool eyes(Build build, Vec3& right, Vec3& left, FaceShape face = SHAPE_PLAIN) const;
    // I giunti di una corporatura nella posa di riposo (nullo se mancano i file).
    const Rig* rig(Build build) const;
    // Accoda 'more' a 'mesh', tenendo separate le parti con texture diverse.
    static void append(SkinnedMesh& mesh, const SkinnedMesh& more);

private:
    BodyData* body(Build build, FaceShape face = SHAPE_PLAIN) const;
    LibData* data = nullptr;
};
