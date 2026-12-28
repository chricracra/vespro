// Bilanciamento: statistiche, aspetto e attacchi di ogni creatura.
#include "types.h"

float weaponLength(Weapon w) {
    switch (w) {
    case WP_SWORD: return 1.15f;
    case WP_GREATSWORD: return 1.65f;
    case WP_HALBERD: return 2.0f;
    case WP_MACE: return 1.05f;
    case WP_STAFF: return 1.25f;
    }
    return 1.0f;
}

float Actor::height() const { return 1.85f * kindDef(kind).scale; }

static std::vector<KindDef> buildKinds() {
    std::vector<KindDef> k(K_COUNT);

    // Colonne attacco: anim, tipo, preparazione, attivo, recupero, danno, equilibrio, affondo, inseguimento,
    //                  distMin, distMax, peso, combo, flag, fase, raggio, stamina
    k[K_PLAYER] = {"Elia", 100, 40, 2.4f, 5.2f, 0.4f, 1.0f, 0, 0, 0, false, false, WP_SWORD,
        {{0.40f, 0.43f, 0.48f}, {0.10f, 0.27f, 0.31f}, {0.72f, 0.56f, 0.45f}, {0.80f, 0.64f, 0.30f}, HD_HELM, true, true, false, true},
        {
            {AN_SLASH_R, AT_MELEE, 0.20f, 0.15f, 0.34f, 24, 20, 0.6f, 9, 0, 0, 0, 1, 0, 0, 0, 14},
            {AN_SLASH_L, AT_MELEE, 0.18f, 0.15f, 0.36f, 26, 20, 0.6f, 9, 0, 0, 0, 2, 0, 0, 0, 14},
            {AN_OVERHEAD, AT_MELEE, 0.30f, 0.15f, 0.48f, 36, 32, 0.8f, 8, 0, 0, 0, 0, 0, 0, 0, 18},
            {AN_OVERHEAD, AT_MELEE, 0.55f, 0.17f, 0.55f, 58, 55, 1.1f, 6, 0, 0, 0, -1, AF_HEAVY, 0, 0, 30},
            {AN_THRUST, AT_RIPOSTE, 0.28f, 0.20f, 0.55f, 110, 0, 0.3f, 12, 0, 0, 0, -1, AF_HEAVY, 0, 0, 10},
            // Tecniche
            {AN_OVERHEAD, AT_MELEE, 0.55f, 0.17f, 0.62f, 93, 110, 1.6f, 6, 0, 0, 0, -1, AF_HEAVY, 0, 0, 10},     // caricato
            {AN_THRUST, AT_CHARGE, 0.26f, 0.22f, 0.50f, 42, 38, 3.4f, 5, 0, 0, 0, -1, 0, 0, 0, 20},              // affondo in corsa
            {AN_SLASH_R, AT_MELEE, 0.14f, 0.15f, 0.38f, 32, 28, 1.0f, 9, 0, 0, 0, 1, 0, 0, 0, 14},               // dopo la schivata
            {AN_OVERHEAD, AT_MELEE, 0.14f, 0.34f, 0.28f, 30, 30, 0, 8, 0, 0, 0, -1, 0, 0, 0, 14},                // in salto
            {AN_OVERHEAD, AT_PLUNGE, 0.22f, 0.50f, 0.50f, 64, 80, 0, 6, 0, 0, 0, -1, AF_HEAVY, 0, 2.4f, 26},     // schianto
            {AN_SLASH_L, AT_MELEE, 0.16f, 0.16f, 0.46f, 55, 65, 1.2f, 10, 0, 0, 0, -1, AF_HEAVY, 0, 0, 18},      // contrattacco di guardia
            {AN_THRUST, AT_RIPOSTE, 0.30f, 0.20f, 0.55f, 90, 0, 0.3f, 12, 0, 0, 0, -1, AF_HEAVY, 0, 0, 10},      // pugnalata alle spalle
            {AN_SLASH_R, AT_ART, 0.36f, 0.16f, 0.50f, 60, 50, 0.4f, 9, 0, 0, 0, -1, AF_HEAVY, 0, 0, 12},         // Onda del Vespro
        }};

    k[K_HOLLOW] = {"Scordato", 62, 30, 2.2f, 4.2f, 0.4f, 1.0f, 70, 15, 1.7f, false, true, WP_SWORD,
        {{0.30f, 0.25f, 0.21f}, {0.28f, 0.22f, 0.16f}, {0.52f, 0.52f, 0.42f}, {0.40f, 0.30f, 0.20f}, HD_BARE, false, false, false, false},
        {
            {AN_SLASH_R, AT_MELEE, 0.62f, 0.17f, 0.70f, 16, 20, 0.8f, 4, 0, 2.5f, 3, 1, 0, 0, 0, 0},
            {AN_SLASH_L, AT_MELEE, 0.42f, 0.17f, 0.80f, 16, 20, 0.7f, 3, 0, 2.5f, 0, -1, 0, 0, 0, 0},
            {AN_THRUST, AT_CHARGE, 0.85f, 0.24f, 0.90f, 21, 25, 3.0f, 3, 2.4f, 4.8f, 1.5f, -1, 0, 0, 0, 0},
        }};

    k[K_MONK] = {"Campanaro Cavo", 55, 25, 1.8f, 3.2f, 0.4f, 1.02f, 100, 20, 9.0f, false, true, WP_STAFF,
        {{0.16f, 0.20f, 0.19f}, {0.13f, 0.19f, 0.18f}, {0.55f, 0.58f, 0.52f}, {0.30f, 0.65f, 0.55f}, HD_HOOD, false, false, true, false},
        {
            {AN_CAST, AT_VOLLEY, 1.00f, 0.20f, 0.90f, 18, 20, 0, 5, 3.0f, 20, 3, -1, 0, 0, 0, 0},
            {AN_SWEEP, AT_MELEE, 0.65f, 0.22f, 0.80f, 14, 15, 0.4f, 4, 0, 2.8f, 2, -1, 0, 0, 0, 0},
        }};

    k[K_BRUTE] = {"Colosso di Marmo", 190, 70, 1.7f, 3.4f, 0.62f, 1.38f, 240, 15, 2.6f, false, false, WP_MACE,
        {{0.66f, 0.64f, 0.60f}, {0.42f, 0.40f, 0.38f}, {0.72f, 0.70f, 0.66f}, {0.50f, 0.45f, 0.38f}, HD_HORNS, false, false, false, true},
        {
            {AN_OVERHEAD, AT_SHOCK, 1.10f, 0.20f, 1.10f, 34, 60, 0.6f, 2.5f, 0, 3.6f, 2, -1, AF_HEAVY, 0, 3.6f, 0},
            {AN_SWEEP, AT_MELEE, 0.85f, 0.26f, 0.95f, 28, 50, 0.8f, 3, 0, 3.6f, 2, -1, AF_HEAVY, 0, 0, 0},
        }};

    k[K_KNIGHT] = {"Cavaliere di Santo Stefano", 140, 60, 2.0f, 4.4f, 0.5f, 1.17f, 260, 17, 2.3f, false, false, WP_SWORD,
        {{0.34f, 0.30f, 0.34f}, {0.66f, 0.63f, 0.56f}, {0.60f, 0.48f, 0.40f}, {0.72f, 0.55f, 0.24f}, HD_HELM, true, true, false, true},
        {
            {AN_SLASH_R, AT_MELEE, 0.62f, 0.16f, 0.55f, 22, 30, 0.8f, 4, 0, 2.9f, 3, 1, 0, 0, 0, 0},
            {AN_SLASH_L, AT_MELEE, 0.36f, 0.16f, 0.75f, 22, 30, 0.7f, 3, 0, 2.9f, 0, -1, 0, 0, 0, 0},
            {AN_THRUST, AT_CHARGE, 0.75f, 0.24f, 0.85f, 28, 35, 3.6f, 3, 2.8f, 5.8f, 2, -1, 0, 0, 0, 0},
            {AN_OVERHEAD, AT_MELEE, 1.05f, 0.17f, 0.85f, 34, 50, 1.0f, 3, 0, 3.0f, 1.2f, -1, AF_HEAVY, 0, 0, 0},
        }};

    k[K_CAMPIONE] = {"Il Campione del Ponte", 720, 130, 2.6f, 4.6f, 1.05f, 2.05f, 1600, 40, 3.8f, true, false, WP_HALBERD,
        {{0.28f, 0.30f, 0.32f}, {0.20f, 0.17f, 0.13f}, {0.40f, 0.40f, 0.36f}, {0.55f, 0.42f, 0.22f}, HD_HORNS, false, false, false, true},
        {
            {AN_SWEEP, AT_MELEE, 0.95f, 0.30f, 0.90f, 28, 40, 0.9f, 2.6f, 0, 6.2f, 3, 1, AF_HEAVY, 0, 0, 0},
            {AN_SLASH_L, AT_MELEE, 0.55f, 0.24f, 0.95f, 25, 40, 0.9f, 2.0f, 0, 6.2f, 0, -1, 0, 0, 0, 0},
            {AN_OVERHEAD, AT_SHOCK, 1.20f, 0.20f, 1.25f, 36, 60, 0.8f, 2.2f, 0, 6.5f, 2, -1, AF_HEAVY, 0, 7.5f, 0},
            {AN_THRUST, AT_CHARGE, 0.85f, 0.45f, 0.95f, 30, 50, 8.0f, 3.0f, 5.5f, 13, 2.5f, -1, AF_HEAVY, 0, 0, 0},
            {AN_STOMP, AT_NOVA, 0.85f, 0.20f, 0.75f, 24, 40, 0, 1.0f, 0, 4.0f, 1.5f, -1, AF_UNPARRYABLE, 0, 5.0f, 0},
            {AN_LEAP, AT_LEAP, 1.15f, 0.35f, 1.10f, 40, 70, 0, 3.0f, 6, 22, 3, -1, AF_UNPARRYABLE, 1, 4.2f, 0},
        }};

    k[K_CONTE] = {"Il Conte Ugolino, la Fame", 760, 110, 2.4f, 3.8f, 0.8f, 1.7f, 3200, 40, 9.0f, true, false, WP_STAFF,
        {{0.12f, 0.09f, 0.09f}, {0.24f, 0.05f, 0.05f}, {0.58f, 0.55f, 0.50f}, {0.80f, 0.20f, 0.10f}, HD_VEIL, false, false, true, true},
        {
            {AN_CAST, AT_VOLLEY, 1.00f, 0.40f, 0.80f, 15, 20, 0, 4, 4.0f, 40, 3, -1, 0, 0, 0, 0},
            {AN_CAST_UP, AT_GROUND, 0.80f, 0.20f, 0.95f, 27, 30, 0, 3, 0, 40, 2.5f, -1, AF_UNPARRYABLE, 0, 2.1f, 0},
            {AN_SWEEP, AT_MELEE, 0.75f, 0.26f, 0.85f, 24, 30, 0.8f, 3.5f, 0, 5.0f, 3.5f, -1, 0, 0, 0, 0},
            {AN_CAST_UP, AT_NOVA, 1.30f, 0.20f, 1.10f, 32, 40, 0, 1, 0, 6.0f, 1.5f, -1, AF_UNPARRYABLE, 0, 7.5f, 0},
            {AN_CAST, AT_TELEPORT, 0.50f, 0.10f, 0.25f, 0, 0, 0, 3, 0, 4.0f, 1.6f, -1, 0, 0, 0, 0},
            {AN_CAST_UP, AT_RING, 1.00f, 0.20f, 1.00f, 24, 30, 0, 2, 0, 40, 2.2f, -1, AF_UNPARRYABLE, 1, 18.0f, 0},
        }};

    k[K_PENDENTE] = {"Il Pendente", 1200, 160, 2.8f, 5.6f, 0.9f, 1.9f, 9000, 40, 3.2f, true, false, WP_GREATSWORD,
        {{0.16f, 0.17f, 0.20f}, {0.04f, 0.10f, 0.12f}, {0.55f, 0.50f, 0.50f}, {0.92f, 0.70f, 0.22f}, HD_HELM, true, false, false, true},
        {
            {AN_SLASH_R, AT_MELEE, 0.68f, 0.17f, 0.40f, 24, 35, 1.4f, 4, 0, 5.0f, 3, 1, 0, 0, 0, 0},
            {AN_SLASH_L, AT_MELEE, 0.36f, 0.17f, 0.42f, 24, 35, 1.4f, 3.5f, 0, 5.0f, 0, 2, 0, 0, 0, 0},
            {AN_OVERHEAD, AT_SHOCK, 0.75f, 0.19f, 1.15f, 36, 60, 1.2f, 3, 0, 5.0f, 0, -1, AF_HEAVY, 0, 6.5f, 0},
            {AN_THRUST, AT_CHARGE, 0.75f, 0.38f, 0.85f, 32, 50, 9.0f, 3.5f, 5, 13, 2, -1, AF_HEAVY, 0, 0, 0},
            {AN_LEAP, AT_LEAP, 0.95f, 0.30f, 1.00f, 42, 70, 0, 3.5f, 6, 24, 2, -1, AF_UNPARRYABLE, 0, 4.0f, 0},
            {AN_SLASH_R, AT_WAVE, 0.85f, 0.20f, 0.75f, 26, 40, 0, 4, 6, 28, 2, -1, AF_UNPARRYABLE, 0, 0, 0},
            {AN_CAST_UP, AT_GROUND, 0.85f, 0.20f, 0.80f, 30, 40, 0, 3, 0, 40, 2, -1, AF_UNPARRYABLE, 1, 2.3f, 0},
            {AN_SWEEP, AT_RING, 0.95f, 0.30f, 0.90f, 28, 40, 0, 2, 0, 12, 2, -1, AF_UNPARRYABLE, 1, 16.0f, 0},
        }};
    // La Lavandaia: lava da dodici anni lo stesso vestito di bambina, e non si asciuga mai.
    k[K_LAVANDAIA] = {"La Lavandaia dell'Arno", 780, 120, 2.4f, 4.0f, 0.75f, 1.62f, 2000, 40, 3.2f, true, false, WP_MACE,
        {{0.20f, 0.27f, 0.33f}, {0.42f, 0.55f, 0.66f}, {0.62f, 0.68f, 0.70f}, {0.35f, 0.70f, 0.95f}, HD_VEIL, false, false, true, false},
        {
            {AN_SWEEP, AT_MELEE, 0.90f, 0.28f, 0.85f, 24, 35, 1.0f, 3.0f, 0, 4.6f, 3, 1, 0, 0, 0, 0},
            {AN_SLASH_L, AT_MELEE, 0.45f, 0.20f, 0.95f, 22, 30, 0.8f, 2.4f, 0, 4.6f, 0, -1, 0, 0, 0, 0},
            {AN_OVERHEAD, AT_SHOCK, 1.15f, 0.20f, 1.20f, 32, 55, 0.7f, 2.2f, 0, 5.0f, 2, -1, AF_HEAVY, 0, 8.0f, 0},
            {AN_CAST, AT_VOLLEY, 1.05f, 0.25f, 0.95f, 15, 18, 0, 4, 5.0f, 22, 2.2f, -1, 0, 0, 0, 0},
            {AN_CAST_UP, AT_GROUND, 0.95f, 0.20f, 0.95f, 24, 30, 0, 3, 0, 30, 1.6f, -1, AF_UNPARRYABLE, 0, 2.2f, 0},
            {AN_SWEEP, AT_RING, 1.10f, 0.25f, 1.05f, 26, 40, 0, 2, 0, 11, 2, -1, AF_UNPARRYABLE, 1, 15.0f, 0},
            {AN_SLASH_R, AT_WAVE, 0.90f, 0.20f, 0.85f, 22, 35, 0, 4, 5, 22, 2, -1, AF_UNPARRYABLE, 1, 0, 0},
        }};

    // Il Capitano di Mezzogiorno: comanda ancora un Gioco del Ponte che non si e mai giocato.
    k[K_CAPITANO] = {"Il Capitano di Mezzogiorno", 900, 150, 2.6f, 5.0f, 0.62f, 1.45f, 2600, 40, 3.0f, true, false, WP_SWORD,
        {{0.42f, 0.36f, 0.24f}, {0.55f, 0.09f, 0.08f}, {0.55f, 0.50f, 0.46f}, {0.95f, 0.72f, 0.28f}, HD_HELM, false, true, false, true},
        {
            {AN_SLASH_R, AT_MELEE, 0.66f, 0.16f, 0.42f, 22, 30, 1.2f, 4, 0, 3.6f, 3, 1, 0, 0, 0, 0},
            {AN_SLASH_L, AT_MELEE, 0.34f, 0.16f, 0.45f, 22, 30, 1.1f, 3.5f, 0, 3.6f, 0, 2, 0, 0, 0, 0},
            {AN_OVERHEAD, AT_MELEE, 0.62f, 0.17f, 0.95f, 32, 50, 1.2f, 3, 0, 3.8f, 0, -1, AF_HEAVY, 0, 0, 0},
            {AN_THRUST, AT_CHARGE, 0.80f, 0.34f, 0.85f, 30, 50, 7.5f, 3.5f, 4.0f, 12, 2.5f, -1, AF_HEAVY, 0, 0, 0},
            {AN_LEAP, AT_LEAP, 1.05f, 0.32f, 1.05f, 36, 65, 0, 3.0f, 5.5f, 20, 2, -1, AF_UNPARRYABLE, 0, 3.6f, 0},
            {AN_STOMP, AT_NOVA, 0.90f, 0.20f, 0.80f, 24, 40, 0, 1.0f, 0, 3.6f, 1.4f, -1, AF_UNPARRYABLE, 1, 5.0f, 0},
            {AN_SLASH_R, AT_WAVE, 0.80f, 0.20f, 0.70f, 22, 35, 0, 4, 5, 22, 2, -1, AF_UNPARRYABLE, 1, 0, 0},
        }};

    // Kinzica, se la si abbandona: veloce, con la spada che non ha mai posato.
    k[K_KINZICA_LOST] = {"Kinzica Scordata", 210, 75, 2.4f, 5.0f, 0.45f, 1.06f, 500, 18, 2.3f, false, false, WP_SWORD,
        {{0.30f, 0.26f, 0.24f}, {0.30f, 0.12f, 0.05f}, {0.50f, 0.54f, 0.50f}, {0.75f, 0.55f, 0.20f}, HD_HOOD, true, true, false, true},
        {
            {AN_SLASH_R, AT_MELEE, 0.52f, 0.15f, 0.45f, 22, 30, 1.0f, 5, 0, 2.9f, 3, 1, 0, 0, 0, 0},
            {AN_SLASH_L, AT_MELEE, 0.30f, 0.15f, 0.65f, 22, 30, 0.9f, 4, 0, 2.9f, 0, -1, 0, 0, 0, 0},
            {AN_THRUST, AT_CHARGE, 0.65f, 0.22f, 0.75f, 28, 35, 4.2f, 4, 2.8f, 6.5f, 2.5f, -1, 0, 0, 0, 0},
        }};

    // Personaggi: non combattono, servono solo aspetto e statura.
    k[K_GALILEO] = {"Galileo", 1, 1, 0, 0, 0.4f, 1.0f, 0, 0, 0, false, false, WP_STAFF,
        {{0.10f, 0.08f, 0.09f}, {0.09f, 0.07f, 0.10f}, {0.72f, 0.55f, 0.44f}, {0.70f, 0.55f, 0.28f}, HD_HUMAN, false, false, true, false,
         {0.16f, 0.09f, 0.05f}, 0.072f},
        {}};
    k[K_KINZICA] = {"Kinzica", 1, 1, 0, 0, 0.4f, 0.97f, 0, 0, 0, false, false, WP_SWORD,
        {{0.30f, 0.26f, 0.24f}, {0.42f, 0.14f, 0.06f}, {0.74f, 0.56f, 0.46f}, {0.80f, 0.62f, 0.26f}, HD_HUMAN, true, false, true, false,
         {0.20f, 0.11f, 0.05f}, 0.0f},
        {}};
    k[K_UGOLINO] = {"Il Conte Ugolino", 1, 1, 0, 0, 0.5f, 1.08f, 0, 0, 0, false, false, WP_STAFF,
        {{0.14f, 0.11f, 0.10f}, {0.20f, 0.06f, 0.05f}, {0.62f, 0.54f, 0.48f}, {0.60f, 0.45f, 0.20f}, HD_HUMAN, false, false, true, false,
         {0.55f, 0.53f, 0.50f}, 0.22f},
        {}};
    // Com'erano alle 21:16: lui in giacca, lei in camice. Solo nell'introduzione.
    k[K_ELIA] = {"Elia", 1, 1, 0, 0, 0.4f, 1.0f, 0, 0, 0, false, false, WP_SWORD,
        {{0.07f, 0.09f, 0.16f}, {0.16f, 0.20f, 0.24f}, {0.72f, 0.55f, 0.45f}, {0.30f, 0.30f, 0.32f}, HD_HUMAN, false, false, false, false,
         {0.10f, 0.06f, 0.03f}, 0.025f},
        {}};
    k[K_GHELARDI] = {"Ghelardi", 1, 1, 0, 0, 0.4f, 0.96f, 0, 0, 0, false, false, WP_SWORD,
        {{0.62f, 0.63f, 0.66f}, {0.52f, 0.54f, 0.58f}, {0.74f, 0.56f, 0.47f}, {0.35f, 0.36f, 0.40f}, HD_HUMAN, true, false, false, false,
         {0.34f, 0.32f, 0.31f}, 0.0f},
        {}};
    // La gente dei ricordi e quella che si incontra per strada.
    auto civil = [&](Kind kind, const char* name, float scale, const Vec3& jacket, const Vec3& cloth, const Vec3& hair) {
        k[kind] = {name, 1, 1, 0, 0, 0.3f, scale, 0, 0, 0, false, false, WP_SWORD,
            {jacket, cloth, {0.74f, 0.56f, 0.46f}, {0.60f, 0.55f, 0.50f}, HD_HUMAN, false, false, false, false, hair, 0.0f},
            {}};
    };
    civil(K_NINA, "Nina", 0.66f, {0.86f, 0.62f, 0.14f}, {0.86f, 0.62f, 0.14f}, {0.12f, 0.07f, 0.04f});
    civil(K_ELIA_BOY, "Elia", 0.93f, {0.16f, 0.24f, 0.44f}, {0.18f, 0.18f, 0.20f}, {0.10f, 0.06f, 0.03f});
    civil(K_BRUNO, "Bruno", 0.95f, {0.24f, 0.22f, 0.18f}, {0.20f, 0.17f, 0.13f}, {0.66f, 0.65f, 0.62f});
    civil(K_ADA, "Ada", 0.96f, {0.44f, 0.20f, 0.16f}, {0.36f, 0.30f, 0.26f}, {0.24f, 0.16f, 0.10f});
    civil(K_TOMMASO, "Tommaso", 0.76f, {0.20f, 0.42f, 0.30f}, {0.16f, 0.18f, 0.24f}, {0.20f, 0.12f, 0.06f});
    civil(K_ROSA, "Rosa", 0.94f, {0.28f, 0.36f, 0.50f}, {0.20f, 0.24f, 0.36f}, {0.70f, 0.69f, 0.68f});
    civil(K_CITIZEN, "Pisano", 0.98f, {0.30f, 0.28f, 0.34f}, {0.22f, 0.22f, 0.26f}, {0.16f, 0.10f, 0.06f});
    return k;
}

const KindDef& kindDef(Kind k) {
    static const std::vector<KindDef> kinds = buildKinds();
    return kinds[k];
}
