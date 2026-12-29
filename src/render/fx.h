// Le forme degli effetti: il gioco dice quale, lo shader delle particelle la disegna (a cartone o realistica).
#pragma once
#include "../core/math.h"

enum FxShape {
    FX_GLOW = 0,    // pallino morbido (pulviscolo, aloni)
    FX_SPARK,       // scintilla: un ago incandescente lungo la sua scia
    FX_FLASH,       // lampo a stella di un colpo
    FX_PUFF,        // nuvoletta di polvere o di fumo
    FX_DROP,        // goccia (sangue, acqua) lungo la scia
    FX_FLAME,       // lingua di fuoco che si muove
    FX_TRAIL,       // scia della lama
    FX_RING,        // anello d'urto
    FX_FIREFLY,     // lucciola
    FX_CHIP,        // scheggia di pietra
    FX_REFLECT,     // riflesso di un lume sull'acqua
};

struct Sprite {
    Vec3 pos;                 // centro; per le forme con asse, la testa
    float width = 0.1f, height = 0.1f;
    Vec3 color{1, 1, 1};
    float alpha = 1;
    bool additive = false;
    int shape = FX_GLOW;
    float seed = 0, age = 0, extra = 0;
    Vec3 axis;                // se non nullo, la forma si stende lungo questa direzione: larghezza = lunghezza
    float rot = 0;
    bool upright = false;     // in piedi nel mondo (le fiamme): pos e la base
};