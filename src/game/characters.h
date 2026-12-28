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

struct Worn {
    const wchar_t* name;           // cartella in assets\chars\clothes
    Vec3 tint = Vec3(1, 1, 1);
    Vec3 legs = Vec3(0, 0, 0);     // tinta a parte per i pantaloni (nero = la stessa del resto)
};

// Quanta pelle disegnare: sotto armature e tonache resta solo quella scoperta.
enum SkinParts { SKIN_ALL, SKIN_HEAD_HANDS, SKIN_HEAD };

struct ArmorStyle {
    Build build = BUILD_STRONG;
    bool helmet = true;
    int emblem = 0;   // 1 croce di Santo Stefano, 2 fasce del Gioco del Ponte
};

struct PersonSpec {
    Build build = BUILD_MAN;
    const wchar_t* skin = nullptr;    // percorso sotto assets\chars\skins
    std::vector<Worn> wear;
    const wchar_t* hair = nullptr;    // cartella in assets\chars\hair
    const wchar_t* brows = nullptr;   // cartella in assets\chars\eyebrows
    const wchar_t* eyes = nullptr;    // colore in assets\chars\eyes\materials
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
    SkinnedMesh coat(Build build, const Vec3& colour) const;   // camice aperto
    SkinnedMesh hood(Build build, const Vec3& colour) const;   // cappuccio
    SkinnedMesh statue(const Look& look) const;                // Colosso di marmo
    SkinnedMesh dress(Build build, const Vec3& colour, const Vec3& trim) const;   // vestito estivo al ginocchio
    SkinnedMesh apron(Build build, const Vec3& colour) const;  // grembiule
    SkinnedMesh beard(Build build, const Vec3& colour, float length) const;
    // Una persona vestita.
    SkinnedMesh person(const PersonSpec& spec) const;
    // Posizione degli occhi nella posa di riposo.
    bool eyes(Build build, Vec3& right, Vec3& left) const;
    // I giunti di una corporatura nella posa di riposo (nullo se mancano i file).
    const Rig* rig(Build build) const;
    // Accoda 'more' a 'mesh', tenendo separate le parti con texture diverse.
    static void append(SkinnedMesh& mesh, const SkinnedMesh& more);

private:
    BodyData* body(Build build) const;
    LibData* data = nullptr;
};
