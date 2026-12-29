#include "scene.h"
#include "animator.h"
#include "characters.h"
#include "gait.h"
#include "scene_fx.h"

namespace {

// Mesh scolpite per tipo, con qualche variante (-1: personaggio a pezzi) e inversa della posa di riposo.
// La gente della Luminara: corpo, viso, pelle, vestito e pettinatura di ognuno. Tutto dal pacchetto CC0 di MakeHuman.
struct FolkLook {
    Build build;
    FaceShape face;
    const wchar_t* skin;
    const wchar_t* suit;
    Vec3 suitTint;
    const wchar_t* shoes;
    const wchar_t* hair;
    Vec3 hairTint;
    float grey;              // capelli ingrigiti
    const wchar_t* brows;
    const wchar_t* eyes;
    const wchar_t* hat;
    float scale;
    Vec3 shoeTint{1.0f, 1.0f, 1.0f};
};
#define SKIN_YM L"young_caucasian_male\\young_lightskinned_male_diffuse.png"
#define SKIN_MM L"middleage_caucasian_male\\middleage_lightskinned_male_diffuse.png"
#define SKIN_OM L"old_caucasian_male\\old_lightskinned_male_diffuse.png"
#define SKIN_YF L"young_caucasian_female\\young_lightskinned_female_diffuse.png"
#define SKIN_MF L"middleage_caucasian_female\\middleage_lightskinned_female_diffuse.png"
#define SKIN_OF L"old_caucasian_female\\old_lightskinned_female_diffuse.png"
#define SKIN_AM L"young_african_male\\young_darkskinned_male_diffuse.png"
#define SKIN_AF L"young_african_female\\young_darkskinned_female_diffuse.png"
#define SKIN_BF L"middleage_african_female\\middleage_darkskinned_female_diffuse.png"
static const FolkLook kFolk[kFolkLooks] = {
    {BUILD_CIVIL_MAN, SHAPE_CITIZEN_A, SKIN_YM, L"male_casualsuit01", {1.0f, 1.0f, 1.0f}, L"shoes01", L"short02", {0.45f, 0.30f, 0.20f}, 0, L"eyebrow001", L"brown_eye", nullptr, 1.00f},
    {BUILD_CIVIL_WOMAN, SHAPE_CITIZEN_B, SKIN_YF, L"female_casualsuit01", {1.0f, 1.0f, 1.0f}, L"shoes02", L"bob01", {0.55f, 0.34f, 0.20f}, 0, L"eyebrow005", L"brown_eye", nullptr, 0.95f, {0.90f, 0.50f, 0.45f}},
    {BUILD_CIVIL_MAN, SHAPE_CITIZEN_C, SKIN_AM, L"male_casualsuit02", {1.0f, 1.0f, 1.0f}, L"shoes04", L"short04", {0.12f, 0.09f, 0.08f}, 0, L"eyebrow001", L"brown_eye", nullptr, 1.02f},
    {BUILD_CIVIL_WOMAN, SHAPE_CITIZEN_A, SKIN_AF, L"female_casualsuit02", {1.0f, 1.0f, 1.0f}, L"shoes04", L"braid01", {0.14f, 0.10f, 0.08f}, 0, L"eyebrow006", L"brown_eye", nullptr, 0.97f},
    {BUILD_CIVIL_MAN, SHAPE_PLAIN, SKIN_MM, L"male_casualsuit04", {1.0f, 1.0f, 1.0f}, L"shoes02", L"short03", {0.30f, 0.22f, 0.16f}, 0, L"eyebrow009", L"grey_eye", nullptr, 1.01f},
    {BUILD_CIVIL_WOMAN, SHAPE_CITIZEN_C, SKIN_MF, L"female_elegantsuit01", {0.55f, 1.05f, 0.80f}, L"shoes01", L"bob02", {0.40f, 0.24f, 0.14f}, 0, L"eyebrow006", L"green_eye", nullptr, 0.96f, {0.50f, 0.35f, 0.30f}},
    {BUILD_CIVIL_OLD, SHAPE_CITIZEN_B, SKIN_OM, L"male_elegantsuit01", {1.0f, 0.95f, 0.90f}, L"shoes01", L"short01", {0.80f, 0.78f, 0.75f}, 1, L"eyebrow009", L"grey_eye", L"fedora01", 0.96f},
    {BUILD_CIVIL_WOMAN, SHAPE_PLAIN, SKIN_OF, L"female_casualsuit01", {0.75f, 0.60f, 0.95f}, L"shoes01", L"short01", {0.85f, 0.83f, 0.80f}, 1, L"eyebrow005", L"grey_eye", nullptr, 0.92f, {0.55f, 0.40f, 0.35f}},
    {BUILD_CIVIL_MAN, SHAPE_CITIZEN_B, SKIN_YM, L"male_casualsuit06", {1.0f, 1.0f, 1.0f}, L"shoes02", L"short03", {0.75f, 0.55f, 0.30f}, 0, L"eyebrow002", L"green_eye", nullptr, 0.99f, {1.35f, 1.35f, 1.35f}},
    {BUILD_CIVIL_WOMAN, SHAPE_CITIZEN_C, SKIN_YF, L"female_sportsuit01", {1.0f, 1.0f, 1.0f}, L"shoes04", L"ponytail01", {0.80f, 0.62f, 0.35f}, 0, L"eyebrow010", L"green_eye", nullptr, 0.97f},
    {BUILD_CIVIL_WOMAN, SHAPE_CITIZEN_A, SKIN_BF, L"female_casualsuit02", {1.25f, 0.75f, 0.55f}, L"shoes02", L"afro01", {0.12f, 0.09f, 0.08f}, 0, L"eyebrow006", L"brown_eye", nullptr, 0.95f, {1.05f, 0.70f, 0.50f}},
    {BUILD_CIVIL_MAN, SHAPE_CITIZEN_C, SKIN_MM, L"male_casualsuit05", {0.60f, 0.85f, 1.20f}, L"shoes04", L"short04", {0.20f, 0.14f, 0.10f}, 0, L"eyebrow001", L"brown_eye", L"fedora01", 1.03f},
    {BUILD_CHILD, SHAPE_CITIZEN_B, SKIN_YM, L"male_casualsuit03", {1.30f, 0.60f, 0.45f}, L"shoes04", L"short02", {0.60f, 0.42f, 0.24f}, 0, L"eyebrow001", L"brown_eye", nullptr, 0.74f},
    {BUILD_CHILD, SHAPE_CITIZEN_A, SKIN_YF, L"female_casualsuit02", {0.95f, 1.15f, 0.55f}, L"shoes01", L"bob01", {0.30f, 0.18f, 0.10f}, 0, L"eyebrow005", L"brown_eye", nullptr, 0.70f, {1.25f, 0.35f, 0.30f}},
    {BUILD_CIVIL_MAN, SHAPE_PLAIN, SKIN_OM, L"male_casualsuit04", {0.70f, 0.75f, 0.65f}, L"shoes01", L"short01", {0.70f, 0.68f, 0.66f}, 1, L"eyebrow009", L"brown_eye", nullptr, 0.97f},
    {BUILD_CIVIL_WOMAN, SHAPE_CITIZEN_B, SKIN_MF, L"female_elegantsuit01", {1.20f, 0.45f, 0.40f}, L"shoes02", L"long01", {0.20f, 0.13f, 0.09f}, 0, L"eyebrow005", L"brown_eye", nullptr, 0.98f},
};
struct Sculpted {
    static constexpr int kVariants = kFolkLooks;   // la gente per strada e la piu varia
    int mesh[K_COUNT][kVariants];
    int variants[K_COUNT];
    Vec3 eyeR[K_COUNT], eyeL[K_COUNT];   // occhi, rispetto all'osso della testa
    Vec3 eyeColour[K_COUNT];
    float eyeGlow[K_COUNT];              // 0: occhi normali
    Mat4 restInverse[kBones];
    Rig rig[K_COUNT][kVariants];         // i giunti di ogni corpo, per i movimenti registrati
    Mat4 fist[K_COUNT][kVariants][30];   // e le dita a pugno, per chi usa le pose calcolate
    std::vector<Tip> flames;             // i lumini addosso allo Scordato della seconda variante
    int statue = -1;                     // Cosimo I di marmo, in Piazza dei Cavalieri
    Sculpted() {
        for (int k = 0; k < K_COUNT; k++) {
            variants[k] = 0;
            eyeGlow[k] = 0;
            for (int& m : mesh[k]) m = -1;
        }
    }
    void add(int kind, int id) {
        if (id >= 0 && variants[kind] < kVariants) mesh[kind][variants[kind]++] = id;
    }
    int variant(const Actor& a) const {
        const int n = variants[a.kind];
        return n ? (int)(std::fabs(a.home.x * 3.1f + a.home.z * 1.7f)) % n : 0;
    }
    int pick(const Actor& a) const { return variants[a.kind] ? mesh[a.kind][variant(a)] : -1; }
} gSculpted;
static Animator gAnimator;


// La corporatura di ogni tipo (e variante): vale sia per vestirlo sia per conoscerne i giunti.
static FaceShape shapeOf(Kind k, int variant = 0);
static Build buildOf(Kind k, int variant = 0) {
    switch (k) {
    case K_KINZICA_LOST: case K_KINZICA: case K_LAVANDAIA: return BUILD_WOMAN;
    case K_HOLLOW: case K_MONK: return BUILD_GAUNT;
    case K_CONTE: case K_UGOLINO: return BUILD_OLD;
    case K_GALILEO: return BUILD_MAN;
    case K_ELIA: case K_ELIA_BOY: return BUILD_CIVIL_MAN;
    case K_CITIZEN: return kFolk[variant].build;
    case K_GHELARDI: case K_ADA: case K_ROSA: return BUILD_CIVIL_WOMAN;
    case K_NINA: case K_TOMMASO: return BUILD_CHILD;
    case K_BRUNO: return BUILD_CIVIL_OLD;
    default: return BUILD_STRONG;
    }
}
// Il viso di ognuno (Elia e lo stesso da ragazzo, in giacca e in armatura; Kinzica anche da Scordata).
static FaceShape shapeOf(Kind k, int variant) {
    switch (k) {
    case K_PLAYER: case K_ELIA: return SHAPE_ELIA;
    case K_ELIA_BOY: return SHAPE_ELIA_BOY;
    case K_GALILEO: return SHAPE_GALILEO;
    case K_CONTE: return SHAPE_CONTE;
    case K_UGOLINO: return SHAPE_UGOLINO;
    case K_BRUNO: return SHAPE_BRUNO;
    case K_GHELARDI: return SHAPE_GHELARDI;
    case K_KINZICA: case K_KINZICA_LOST: return SHAPE_KINZICA;
    case K_ADA: return SHAPE_ADA;
    case K_ROSA: return SHAPE_ROSA;
    case K_NINA: return SHAPE_NINA;
    case K_TOMMASO: return SHAPE_TOMMASO;
    case K_CITIZEN: return kFolk[variant].face;
    case K_HOLLOW: return SHAPE_HOLLOW;
    case K_MONK: return SHAPE_MONK;
    case K_LAVANDAIA: return SHAPE_LAVANDAIA;
    default: return SHAPE_PLAIN;
    }
}
static void fitRigs(const CharacterLib& lib) {
    for (int k = 0; k < K_COUNT; k++)
        for (int v = 0; v < Sculpted::kVariants; v++)
            if (const Rig* found = lib.rig(buildOf((Kind)k, v))) {
                Rig& rig = gSculpted.rig[k][v];
                rig = *found;
                if (!gAnimator.ready) continue;
                gAnimator.lib.bind(rig);
                gAnimator.fist(rig, gSculpted.fist[k][v]);
            }
}
struct EnvKey {
    Vec3 sunDir, sun, fog;
    float density;
    int sky;
    Vec3 skyTint;
    float ambient, wetness, shafts;
    Vec3 grade;
    float saturation, exposure;
};

static EnvKey mixKeys(const EnvKey& a, const EnvKey& b, float t) {
    return {lerp3(a.sunDir, b.sunDir, t), lerp3(a.sun, b.sun, t), lerp3(a.fog, b.fog, t), lerpf(a.density, b.density, t),
            t < 0.5f ? a.sky : b.sky, lerp3(a.skyTint, b.skyTint, t), lerpf(a.ambient, b.ambient, t),
            lerpf(a.wetness, b.wetness, t), lerpf(a.shafts, b.shafts, t), lerp3(a.grade, b.grade, t),
            lerpf(a.saturation, b.saturation, t), lerpf(a.exposure, b.exposure, t)};
}

// La notte di San Ranieri, fermata alle 21:17: ogni parte della citta ha la sua luce.
static Environment makeEnvironment(const Vec3& focus, float dawn, float time, bool redSky, bool memory, float evening, bool day) {
    // Un solo tramonto per tutta la citta (le ombre non devono girare camminando): cambiano tinta e foschia.
    const Vec3 sun(-0.55f, 0.40f, 0.50f);
    const EnvKey lungarni{sun, {2.0f, 1.55f, 1.90f}, {0.058f, 0.055f, 0.092f}, 0.0022f, SKY_ABBEY,
                          {1.02f, 0.95f, 1.08f}, 1.55f, 0.55f, 0.45f, {1.02f, 0.99f, 1.03f}, 1.07f, 1.18f};
    const EnvKey cavalieri{sun, {2.3f, 1.55f, 1.65f}, {0.072f, 0.054f, 0.086f}, 0.0024f, SKY_ABBEY,
                           {1.05f, 0.93f, 1.02f}, 1.48f, 0.45f, 0.50f, {1.02f, 0.98f, 1.02f}, 1.06f, 1.12f};
    EnvKey miracoli{sun, {2.7f, 1.85f, 1.45f}, {0.088f, 0.063f, 0.084f}, 0.0018f, SKY_ABBEY,
                    {1.08f, 0.92f, 0.94f}, 1.35f, 0.20f, 0.35f, {1.02f, 0.99f, 0.98f}, 1.08f, 1.02f};
    // La fame del Conte, presa, arrossa il cielo sopra i Miracoli.
    if (redSky) miracoli = {sun, {4.0f, 1.15f, 0.75f}, {0.20f, 0.030f, 0.030f}, 0.0040f, SKY_CITADEL,
                            {1.0f, 0.55f, 0.50f}, 1.20f, 0.20f, 0.85f, {1.08f, 0.92f, 0.90f}, 1.06f, 0.95f};
    const EnvKey morning{{0.12f, 0.24f, 0.97f}, {6.2f, 4.9f, 3.3f}, {0.55f, 0.44f, 0.36f}, 0.0016f, SKY_DAWN,
                         {1, 1, 1}, 1.1f, 0.25f, 1.2f, {1.02f, 1.0f, 0.97f}, 1.08f, 1.0f};
    // Dai Lungarni si passa al Borgo salendo verso nord; attorno ai Miracoli cambia il cielo.
    const float river = focus.x > 17 ? -10.0f - (focus.x - 17.0f) * 0.55f : -10.0f - focus.x * 0.02f;
    const float toMiracoli = 1.0f - smooth01((len2(P2(focus) - P2(-470, 790)) - 170.0f) / 130.0f);
    const EnvKey* a = &lungarni;
    const EnvKey* b = &cavalieri;
    float t = smooth01((focus.z - river - 120.0f) / 110.0f);
    if (toMiracoli > 0) {
        a = &cavalieri;
        b = &miracoli;
        t = toMiracoli;
    }    EnvKey k = mixKeys(*a, *b, t);
    if (memory) {   // le sere del 2019: calde, limpide, vive
        const EnvKey warm{{-0.80f, 0.34f, 0.30f}, {4.4f, 2.7f, 1.55f}, {0.16f, 0.12f, 0.12f}, 0.0012f, SKY_DAWN,
                          {0.85f, 0.88f, 1.05f}, 1.45f, 0.05f, 0.55f, {1.05f, 1.0f, 0.95f}, 1.14f, 1.12f};
        // Le 21:15: il sole e appena sceso, e i fuochi hanno il cielo che gli serve.
        const EnvKey dusk{{-0.80f, 0.20f, 0.30f}, {1.35f, 0.90f, 1.05f}, {0.050f, 0.042f, 0.085f}, 0.0015f, SKY_ABBEY,
                          {0.62f, 0.60f, 0.92f}, 1.30f, 0.18f, 0.20f, {1.03f, 0.98f, 1.03f}, 1.14f, 1.14f};
        k = mixKeys(warm, dusk, evening);
        static EnvKey from, to;
        from = warm;
        to = dusk;
        a = &from;
        b = &to;
        t = evening;
        if (day) {   // il mercato del sabato e il pomeriggio di maggio: sole alto, lampioni spenti
            static const EnvKey noon{{-0.42f, 0.78f, 0.32f}, {5.6f, 5.0f, 4.1f}, {0.36f, 0.42f, 0.55f}, 0.0008f, SKY_DAWN,
                                     {0.62f, 0.82f, 1.25f}, 1.75f, 0.0f, 0.25f, {1.02f, 1.01f, 0.98f}, 1.10f, 0.92f};
            k = noon;
            a = b = &noon;
            t = 0;
        }
    }
    Environment e;
    e.night = day ? 0.04f : 1.0f;
    e.skyA = a->sky;
    e.skyB = b->sky;
    e.skyBlend = t;
    if (dawn > 0) {
        e.skyA = k.sky;
        e.skyB = SKY_DAWN;
        e.skyBlend = dawn;
        k = mixKeys(k, morning, dawn);
    }
    e.sunDir = k.sunDir;
    e.sunColor = k.sun;
    e.fogColor = k.fog;
    e.fogDensity = k.density;
    e.skyTint = k.skyTint;
    e.ambient = k.ambient;
    e.wetness = k.wetness;
    e.shafts = k.shafts;
    e.gradeGain = k.grade;
    e.gradeSat = k.saturation;
    e.exposure = k.exposure;
    e.time = time;
    return e;
}
static const Vec3 kSteel(0.84f, 0.85f, 0.88f), kWoodTint(0.72f, 0.60f, 0.50f), kDarkLeather(0.24f, 0.20f, 0.17f),
    kSlit(0.03f, 0.03f, 0.03f), kBronze(0.66f, 0.48f, 0.24f), kBlackIron(0.34f, 0.31f, 0.29f);
// Le mani strette: 1 Elia tende il braccio sinistro in basso, 2 Nina alza il destro.
static int gHandPose = 0;
// Ritocchi alla posa per le scene dei ricordi: capo (gradi), braccia (1 in bilico, 2 che cadono), tutto il corpo.
static float gHeadPitch = 0, gHeadTurn = 0, gTilt = 0;
static int gArms = 0;
// Le apparizioni: stesso corpo, ma di luce.
static float gGhost = 0;

// La forma della bocca per la lettera che si sta pronunciando.
static int mouthShape(const char* text, int at) {
    int i = 0;
    for (const unsigned char* c = (const unsigned char*)text; *c; c++, i++) {
        unsigned letter = *c;
        if (letter == 0xC3 && c[1]) {   // le vocali accentate
            const unsigned next = *++c;
            letter = next == 0xA0 ? 'a' : next == 0xA8 || next == 0xA9 ? 'e' : next == 0xAC ? 'i' : next == 0xB2 ? 'o' : next == 0xB9 ? 'u' : ' ';
        }
        if (i < at) continue;
        switch (letter | 32) {
        case 'a': return EXPR_AA;
        case 'e': case 'i': return EXPR_E;
        case 'o': return EXPR_O;
        case 'u': return EXPR_U;
        case 'm': case 'p': case 'b': return EXPR_PP;
        case 'f': case 'v': return EXPR_FF;
        case '.': case ',': case ':': case ';': case '?': case '!': return -1;
        default: return EXPR_E;
        }
    }
    return -1;   // ha finito di parlare
}

// Il viso di questo fotogramma: battito di ciglia, umore del momento, labbra che seguono le parole.
static void faceOf(const Game& g, const Actor& a, int index, AnimState& state, float out[kFaceMorphs]) {
    const float dt = state.faceTime < 0 ? 1.0f : clampf(g.time - state.faceTime, 0.0f, 0.1f);
    state.faceTime = g.time;
    float want[kFaceMorphs] = {};
    const bool talk = g.mode == M_DIALOG && g.dialogLine < (int)g.dialog.lines.size() && distXZ(a.pos, g.player().pos) < 9.0f;
    bool speaking = false;
    if (talk) {
        const DialogLine& line = g.dialog.lines[g.dialogLine];
        speaking = speakerIs(line.who, a.kind, index);
        const bool near_ = index == 0 || distXZ(a.pos, g.dialogTarget) < 3.0f;
        if (line.mood != MOOD_NEUTRAL && near_) want[line.mood] = speaking ? 0.95f : line.mood == MOOD_SMILE || line.mood == MOOD_SAD ? 0.4f : 0.2f;
        if (speaking) {
            const int shape = mouthShape(line.text, (int)(g.dialogTime * 17.0f));
            if (shape >= 0) want[shape] = shape == EXPR_PP || shape == EXPR_FF ? 0.9f : 0.75f;
        }
    } else if (a.state == ST_HURT || a.state == ST_STAGGER) {
        want[EXPR_PAIN] = 1.0f;
    } else if (a.state == ST_ATTACK || a.state == ST_ROAR) {
        want[EXPR_ANGRY] = 0.8f;
        want[EXPR_AA] = a.state == ST_ROAR ? 1.0f : 0.25f;
    } else if (a.kind == K_NINA) {
        want[EXPR_SMILE] = 0.35f;
    }
    for (int e = 1; e < kFaceMorphs; e++) state.face[e] += (want[e] - state.face[e]) * dampf(e >= EXPR_AA ? 24.0f : 9.0f, dt);
    for (int e = 0; e < kFaceMorphs; e++) out[e] = state.face[e];
    // Il battito di ciglia, ognuno col suo ritmo; chi e caduto li tiene chiusi.
    const float seed = std::fabs(a.home.x * 1.37f + a.home.z * 0.73f) + index * 0.61f;
    const float period = 2.6f + std::fmod(seed, 2.3f), at = std::fmod(g.time + seed * 3.1f, period);
    out[EXPR_BLINK] = a.state == ST_DEAD ? 1.0f : at < 0.16f ? std::sin(at / 0.16f * PI) : 0.0f;
}

static void drawActor(Game& g, Renderer& r, const Actor& a, int index, Cloth& cloth, Ragdoll& doll, float alpha, int steps) {
    if (!a.active) return;
    const KindDef& d = kindDef(a.kind);
    Vec3 pos = lerp3(a.prevPos, a.pos, alpha);
    float yaw = lerpAngle(a.prevYaw, a.yaw, alpha);
    float t = maxf(0.0f, a.t - (1.0f - alpha) * kStep);
    // Camminando e correndo, i passi vengono dalle registrazioni.
    const bool recorded = gaitReady() && g.settings.gfx.sculpted && a.state == ST_IDLE && std::fabs(a.speed) > 0.1f;
    Pose pose = evalPose(a, t, g.time, !recorded);
    if (recorded) {
        applyGait(pose, a.walkPhase, a.speed, !isCivil(a.kind), d.look.shield, a.blocking, a.crouching, saturate(std::fabs(a.speed) / 1.3f),
                  a.kind == K_MONK || a.kind == K_CONTE || a.kind == K_GALILEO || a.kind == K_KINZICA || a.kind == K_UGOLINO ? 42.0f : 180.0f);
    }
    if (gHandPose == 1) {
        pose.a[SLP] = -4;
        pose.a[SLR] = -17;
        pose.a[SLY] = 0;
        pose.a[ELL] = -6;
        pose.a[TORSOR] -= 3;
    } else if (gHandPose == 2) {
        pose.a[SRP] = -8;
        pose.a[SRR] = 52;
        pose.a[SRY] = 0;
        pose.a[ELR] = -18;
    }
    pose.a[HEADP] += gHeadPitch;
    pose.a[HEADY] += gHeadTurn;
    pose.a[ROOTP] += gTilt;
    if (gArms == 1) {
        pose.a[SRR] = 40;
        pose.a[SLR] = -46;
        pose.a[SRP] = pose.a[SLP] = -12;
        pose.a[ELR] = pose.a[ELL] = -8;
    } else if (gArms == 2) {
        pose.a[SRP] = -140;
        pose.a[SLP] = -155;
        pose.a[SRR] = 40;
        pose.a[SLR] = -34;
        pose.a[HRP] = -35;
        pose.a[HLP] = 18;
        pose.a[KNR] = 45;
        pose.a[KNL] = 30;
    }
    Skeleton k = buildSkeleton(pos, yaw, d.scale, pose);
    const Look& L = d.look;

    // I corpi scolpiti si muovono con le animazioni registrate; gli altri con le pose calcolate.
    const int skin = g.settings.gfx.sculpted ? gSculpted.pick(a) : -1;
    const Rig& rig = gSculpted.rig[a.kind][gSculpted.variant(a)];
    const bool animated = skin >= 0 && g.settings.gfx.motion && gAnimator.ready && rig.bound;
    Mat4 bones[kBones];
    float sink = 0, guard = 0;
    unsigned long long who = 0;
    if (animated) {
        doll.active = false;
        if (a.state == ST_DEAD && index != 0 && t > 4.0f) sink = (t - 4.0f) * 0.4f * d.scale;
        // Ognuno ricorda il proprio movimento: per gli attori il numero, per i personaggi il posto.
        who = (unsigned long long)index + 1;
        if (gGhost > 0) who = (1ull << 62) | a.kind;
        else if (index < 0)
            who = (1ull << 63) | ((unsigned long long)a.kind << 48) | ((unsigned long long)((int)(a.home.x * 2.0f) & 0xFFFFFF) << 24) |
                  (unsigned long long)((int)(a.home.z * 2.0f) & 0xFFFFFF);
        PoseInput in;
        in.actor = &a;
        in.t = t;
        in.time = g.time;
        in.pose = pose;
        in.scripted = gTilt != 0 || gArms != 0 || gHandPose != 0;
        in.sheathed = g.mode == M_DIALOG && (a.kind == K_PLAYER || a.kind == K_KINZICA);
        in.talking = g.mode == M_DIALOG && a.kind != K_PLAYER && distXZ(pos, g.dialogTarget) < 1.2f;
        in.alert = index == 0 ? g.lockTarget >= 0 || g.activeBoss >= 0 : a.aggro;
        for (size_t i = 1; index == 0 && !in.alert && i < g.actors.size(); i++)   // qualcuno ce l'ha con lui, qui vicino
            in.alert = g.actors[i].alive() && g.actors[i].aggro && distXZ(g.actors[i].pos, a.pos) < 14.0f;
        in.headPitch = gHeadPitch;
        in.headTurn = gHeadTurn;
        RigFrame frame;
        AnimState& state = g.cosmetics.anims[who];
        gAnimator.pose(in, rig, state, frame);
        guard = a.state == ST_IDLE ? smooth01(state.guard) : 0.0f;
        const Vec3 at = pos - Vec3(0, sink, 0);
        const Mat4 world = scaling({d.scale, d.scale, d.scale}) * rotY(yaw + frame.yaw) * translation(at);
        Animator::matrices(rig, frame, world, bones);
        k = Animator::gameSkeleton(rig, bones);
    } else if (a.state == ST_DEAD) {
        if (!doll.active) doll.start(k, d.scale, a.push * 0.8f - yawDir(yaw) * 1.6f + Vec3(0, 0.6f, 0));
        for (int i = 0; i < steps; i++) doll.step(g.world);
        if (index != 0 && t > 4.0f) sink = (t - 4.0f) * 0.4f * d.scale;
        k = doll.skeleton(sink, saturate(g.cosmetics.accumulator / kStep));
    } else {
        doll.active = false;
    }

    // Le armature di metallo riflettono; vesti, giacche e marmo no.
    const bool marble = a.kind == K_BRUTE;
    const bool metalArmor = !L.robe && a.kind != K_HOLLOW && !isCivil(a.kind) && !marble;
    const MatId armorMat = marble ? MAT_MARBLE : metalArmor ? MAT_METAL : (L.robe ? MAT_CLOTH : MAT_LEATHER);
    Vec3 cloth_ = L.cloth, jacket = L.armor;
    if (a.kind == K_HOLLOW) {
        // Gli Scordati erano gente qualunque: ognuno ha i suoi vestiti.
        static const Vec3 coats[5] = {{0.20f, 0.27f, 0.42f}, {0.42f, 0.14f, 0.12f}, {0.20f, 0.30f, 0.22f},
                                      {0.34f, 0.32f, 0.30f}, {0.52f, 0.40f, 0.18f}};
        const int pick = (int)(std::fabs(a.home.x * 3.1f + a.home.z * 1.7f)) % 5;
        jacket = coats[pick];
        cloth_ = coats[(pick + 3) % 5] * 0.6f;
    }
    const Vec3 armor = metalArmor ? jacket * 1.6f : marble ? jacket : jacket * 1.15f;
    const float flash = a.flash * 30.0f;
    auto part = [&](MeshId id, const Mat4& bone, const Vec3& off, const Vec3& size, const Vec3& color, MatId mat,
                    float rough = -1.0f) { r.draw(id, scaling(size) * translation(off) * bone, color, Material(mat, flash, rough)); };
    auto shine = [&](const Mat4& bone, const Vec3& off, float size, const Vec3& color, float intensity) {
        r.glow(MESH_SPHERE, scaling({size, size, size}) * translation(off) * bone, color, intensity);
    };

    if (skin >= 0) {
        if (!animated) {
            skeletonBones(k, bones);
            for (int i = 0; i < kBones; i++) bones[i] = gSculpted.restInverse[i] * bones[i];
            if (rig.bound && !isCivil(a.kind) && a.kind != K_GALILEO)   // il pugno sull'arma
                for (int i = 0; i < 30; i++)
                    bones[B_FINGR + i] = gSculpted.fist[a.kind][gSculpted.variant(a)][i] * bones[i < 15 ? B_HANDR : B_HANDL];
        }
        float face[kFaceMorphs];
        AnimState& look = g.cosmetics.anims[who ? who : (unsigned long long)index + 1];
        faceOf(g, a, index, look, face);
        // La celata di Elia si alza quando si ferma a parlare o a riposare.
        const bool open = index == 0 && (g.mode == M_DIALOG || g.mode == M_TITLE || a.state == ST_REST);
        look.visor += ((open ? 1.0f : 0.0f) - look.visor) * (open && g.mode == M_DIALOG ? 0.3f : 0.12f);
        if (rig.bound) {
            const Vec3 hinge = rig.rest[B_VISOR];
            bones[B_VISOR] = translation(hinge * -1.0f) * rotX(-1.75f * smooth01(look.visor)) * translation(hinge) * bones[B_VISOR];
            const Vec3 face_ = transformPoint(hinge + Vec3(0, -0.04f, 0.05f), bones[B_HEAD]);
            const Vec3 ahead = transformPoint(hinge + Vec3(0, -0.04f, 1.05f), bones[B_HEAD]) - face_;
            g.cosmetics.heads.push_back({a.pos, face_, normalize(ahead), (int)a.kind, index});
        }
        r.skinned(skin, bones, nullptr, flash, gGhost, face);
        if (gSculpted.eyeGlow[a.kind] > 0 && a.alive()) {
            const float glow = gSculpted.eyeGlow[a.kind] * (a.kind == K_CONTE && a.phase ? 1.6f : 1.0f);
            for (const Vec3* eye : {&gSculpted.eyeR[a.kind], &gSculpted.eyeL[a.kind]})
                shine(k.head, *eye + Vec3(0, 0, 0.012f), 0.014f, gSculpted.eyeColour[a.kind], glow);
        }
        if (L.head == HD_VEIL)
            r.glow(MESH_RING, scaling({0.72f, 1, 0.72f}) * rotX(PI * 0.5f) * translation({0, 0.20f, -0.19f}) * k.head, L.trim, 1.6f);
        if (a.kind == K_HOLLOW && gSculpted.variant(a) == 1 && a.alive() && !gSculpted.flames.empty()) {   // i lumini accesi
            Vec3 centre;
            int n = 0;
            for (const Tip& tip : gSculpted.flames) {
                const Vec3 at = transformPoint(tip.at, bones[tip.bone]);
                const float flicker = 1.0f + 0.22f * std::sin(g.time * 13.0f + n * 2.1f) * std::sin(g.time * 7.3f + n);
                r.glow(MESH_SPHERE, scaling({0.016f, 0.030f * flicker, 0.016f}) * translation(at - Vec3(0, 0.02f, 0)), {1.0f, 0.75f, 0.35f}, 6.0f);
                drawFlame(r, at - Vec3(0, 0.05f, 0), 0.085f, 0.19f, {3.4f, 1.35f, 0.22f}, g.time, n * 0.37f + 0.1f);
                centre += at;
                n++;
            }
            r.light(centre * (1.0f / n), Vec3(1.6f, 0.85f, 0.30f), 3.2f);
        }
    } else {
    // Corpo
    if (L.robe) {
        part(MESH_SKIRT, k.root, {0, -0.44f, 0}, {0.78f, 0.98f, 0.66f}, cloth_, MAT_CLOTH);
        part(MESH_CYL, k.root, {0, -0.90f, 0}, {0.79f, 0.05f, 0.67f}, L.trim * 0.8f, MAT_GOLD);
    } else {
        for (int side = 0; side < 2; side++) {
            const Mat4& hip = side ? k.hipL : k.hipR;
            const Mat4& kn = side ? k.knL : k.knR;
            part(MESH_LIMB, hip, {0, -0.22f, 0}, {0.22f, 0.52f, 0.22f}, cloth_, MAT_CLOTH);
            part(MESH_LIMB, kn, {0, -0.21f, 0}, {0.18f, 0.46f, 0.18f}, armor * 0.92f, armorMat);
            part(MESH_SPHERE, kn, {0, 0, 0.03f}, {0.14f, 0.16f, 0.14f}, armor, armorMat);
            part(MESH_BOOT, kn, {0, -0.43f, 0.035f}, {0.17f, 0.17f, 0.29f}, kDarkLeather, MAT_LEATHER);
            part(MESH_CYL, kn, {0, -0.29f, 0}, {0.165f, 0.035f, 0.165f}, kDarkLeather, MAT_LEATHER);
        }
        // Falda della sopravveste.
        part(MESH_SKIRT, k.root, {0, -0.17f, 0}, {0.46f, 0.36f, 0.36f}, cloth_, MAT_CLOTH);
    }
    part(MESH_PELVIS, k.root, {0, 0.0f, 0}, {0.35f, 0.20f, 0.25f}, cloth_, MAT_CLOTH);
    part(MESH_CYL, k.root, {0, 0.085f, 0}, {0.37f, 0.07f, 0.27f}, kDarkLeather, MAT_LEATHER);
    part(MESH_BOX, k.root, {0, 0.085f, 0.138f}, {0.075f, 0.065f, 0.02f}, L.trim, MAT_GOLD);
    part(MESH_LIMB, k.torso, {0, 0.17f, 0}, {0.36f, 0.32f, 0.25f}, cloth_, MAT_CLOTH);
    part(MESH_CHEST, k.torso, {0, 0.39f, 0}, {0.54f, 0.45f, 0.35f}, armor, armorMat);
    part(MESH_CYL, k.torso, {0, 0.61f, 0}, {0.19f, 0.065f, 0.19f}, armor * 0.9f, armorMat);
    if (metalArmor && a.kind != K_KNIGHT) part(MESH_SPHERE, k.torso, {0, 0.45f, 0.175f}, {0.09f, 0.09f, 0.04f}, L.trim, MAT_GOLD);
    if (a.kind == K_KNIGHT) {   // la croce di Santo Stefano sul petto
        part(MESH_BOX, k.torso, {0, 0.40f, 0.178f}, {0.055f, 0.24f, 0.012f}, {0.75f, 0.05f, 0.04f}, MAT_CLOTH);
        part(MESH_BOX, k.torso, {0, 0.42f, 0.178f}, {0.20f, 0.055f, 0.012f}, {0.75f, 0.05f, 0.04f}, MAT_CLOTH);
    }
    if (a.kind == K_CAMPIONE) {   // le fasce delle due parti del Gioco: Tramontana e Mezzogiorno
        part(MESH_BOX, k.torso, {-0.09f, 0.36f, 0.180f}, {0.10f, 0.34f, 0.012f}, {0.75f, 0.06f, 0.04f}, MAT_CLOTH);
        part(MESH_BOX, k.torso, {0.09f, 0.36f, 0.180f}, {0.10f, 0.34f, 0.012f}, {0.06f, 0.18f, 0.70f}, MAT_CLOTH);
    }

    // Testa
    part(MESH_CYL, k.head, {0, 0.02f, 0}, {0.11f, 0.11f, 0.11f}, L.skin, MAT_SKIN);
    if (L.head != HD_HELM) part(MESH_HEAD, k.head, {0, 0.14f, 0}, {0.23f, 0.28f, 0.25f}, L.skin, MAT_SKIN);
    auto eyes = [&](const Vec3& color, float intensity) {
        for (float s : {-0.043f, 0.043f}) shine(k.head, {s, 0.155f, 0.115f}, 0.028f, color, intensity);
    };
    switch (L.head) {
    case HD_HELM:
        part(MESH_HELM, k.head, {0, 0.165f, 0}, {0.30f, 0.37f, 0.32f}, armor, MAT_METAL);
        part(MESH_BOX, k.head, {0, 0.155f, 0.155f}, {0.19f, 0.024f, 0.02f}, kSlit, MAT_PLAIN);
        for (float s : {-0.045f, 0.0f, 0.045f})
            part(MESH_BOX, k.head, {s, 0.075f, 0.142f}, {0.012f, 0.07f, 0.012f}, kSlit, MAT_PLAIN);
        part(MESH_BOX, k.head, {0, 0.215f, 0.162f}, {0.022f, 0.10f, 0.012f}, L.trim, MAT_GOLD);
        part(MESH_BOX, k.head, {0, 0.352f, -0.02f}, {0.028f, 0.06f, 0.24f}, L.trim, MAT_GOLD);
        break;
    case HD_HOOD:
        part(MESH_HOOD, k.head, {0, 0.155f, -0.012f}, {0.36f, 0.42f, 0.36f}, cloth_, MAT_CLOTH);
        eyes(L.trim, 2.5f);
        break;
    case HD_BARE:
        part(MESH_ROCK, k.head, {0, 0.25f, -0.035f}, {0.25f, 0.13f, 0.26f}, {0.22f, 0.19f, 0.15f}, MAT_LEATHER, 0.9f);
        part(MESH_BOX, k.head, {0, 0.063f, 0.112f}, {0.085f, 0.022f, 0.02f}, kSlit, MAT_PLAIN);
        eyes({0.9f, 0.75f, 0.35f}, 1.6f);
        break;
    case HD_CROWN:
        part(MESH_CYL, k.head, {0, 0.265f, 0}, {0.26f, 0.065f, 0.28f}, L.trim, MAT_GOLD);
        for (int i = 0; i < 8; i++) {
            float ang = i * TAU / 8.0f;
            part(MESH_CONE, k.head, {std::sin(ang) * 0.115f, 0.35f, std::cos(ang) * 0.125f}, {0.042f, i % 2 ? 0.09f : 0.14f, 0.042f},
                 L.trim, MAT_GOLD);
        }
        part(MESH_CONE, k.head, {0, -0.04f, 0.095f}, {0.17f, -0.24f, 0.08f}, {0.62f, 0.62f, 0.66f}, MAT_CLOTH);
        eyes({1.0f, 0.3f, 0.1f}, a.phase ? 5.0f : 2.5f);
        break;
    case HD_HORNS:
        part(MESH_HELM, k.head, {0, 0.19f, -0.01f}, {0.29f, 0.28f, 0.31f}, armor, armorMat);
        for (float s : {-1.0f, 1.0f}) {
            r.draw(MESH_CONE, scaling({0.085f, 0.30f, 0.085f}) * rotZ(-s * 1.15f) * translation({s * 0.22f, 0.28f, 0}) * k.head,
                   {0.72f, 0.66f, 0.52f}, Material(MAT_BONE, flash));
            r.draw(MESH_CONE, scaling({0.055f, 0.22f, 0.055f}) * rotZ(-s * 0.15f) * translation({s * 0.34f, 0.42f, 0}) * k.head,
                   {0.62f, 0.56f, 0.44f}, Material(MAT_BONE, flash));
        }
        eyes({1.0f, 0.45f, 0.15f}, 2.2f);
        break;
    case HD_VEIL:
        part(MESH_HOOD, k.head, {0, 0.16f, -0.02f}, {0.37f, 0.46f, 0.38f}, cloth_, MAT_CLOTH);
        eyes(L.trim, 3.5f);
        r.glow(MESH_RING, scaling({0.72f, 1, 0.72f}) * rotX(PI * 0.5f) * translation({0, 0.24f, -0.19f}) * k.head, L.trim, 1.6f);
        break;
    case HD_HUMAN:
        part(MESH_SPHERE, k.head, {0, 0.215f, -0.025f}, {0.265f, 0.215f, 0.285f}, L.hair, MAT_LEATHER, 0.85f);
        for (float s : {-0.043f, 0.043f}) {
            part(MESH_SPHERE, k.head, {s, 0.155f, 0.112f}, {0.026f, 0.019f, 0.014f}, {0.05f, 0.03f, 0.02f}, MAT_PLAIN);
            part(MESH_BOX, k.head, {s, 0.185f, 0.115f}, {0.05f, 0.012f, 0.012f}, L.hair, MAT_LEATHER, 0.9f);
        }
        part(MESH_BOX, k.head, {0, 0.072f, 0.110f}, {0.055f, 0.012f, 0.012f}, L.skin * 0.55f, MAT_SKIN);
        if (L.beard > 0) {
            part(MESH_CONE, k.head, {0, 0.055f - L.beard * 0.75f, 0.082f}, {0.17f, -L.beard * 1.5f, 0.085f}, L.hair, MAT_CLOTH);
            part(MESH_BOX, k.head, {0, 0.090f, 0.118f}, {0.085f, 0.022f, 0.025f}, L.hair, MAT_LEATHER, 0.9f);
        } else {   // capelli lunghi
            part(MESH_LIMB, k.head, {0, 0.02f, -0.095f}, {0.24f, 0.40f, 0.15f}, L.hair, MAT_LEATHER, 0.85f);
            for (float s : {-0.105f, 0.105f}) part(MESH_LIMB, k.head, {s, 0.08f, -0.01f}, {0.07f, 0.28f, 0.11f}, L.hair, MAT_LEATHER, 0.85f);
        }
        break;
    }
    // Braccia
    for (int side = 0; side < 2; side++) {
        const Mat4& sh = side ? k.shL : k.shR;
        const Mat4& el = side ? k.elL : k.elR;
        const Mat4& hand = side ? k.handL : k.handR;
        part(MESH_LIMB, sh, {0, -0.16f, 0}, {0.155f, 0.37f, 0.155f}, L.robe ? cloth_ : armor * 0.85f, L.robe ? MAT_CLOTH : armorMat);
        part(MESH_SPHERE, el, {0, 0, 0}, {0.115f, 0.115f, 0.115f}, armor, armorMat);
        part(MESH_LIMB, el, {0, -0.14f, 0}, {0.125f, 0.30f, 0.125f}, L.robe ? cloth_ : cloth_, MAT_CLOTH);
        part(MESH_LIMB, el, {0, -0.18f, 0}, {0.138f, -0.20f, 0.138f}, armor, armorMat);
        part(MESH_GAUNTLET, hand, {0, -0.015f, 0}, {0.095f, 0.13f, 0.11f}, L.robe ? L.skin : kDarkLeather, L.robe ? MAT_SKIN : MAT_LEATHER);
        if (L.pauldrons) {
            float s = side ? -1.0f : 1.0f;
            part(MESH_PAULDRON, sh, {s * 0.045f, -0.005f, 0}, {0.27f, 0.24f, 0.29f}, armor, armorMat);
            part(MESH_CYL, sh, {s * 0.045f, -0.115f, 0}, {0.235f, 0.022f, 0.25f}, L.trim, MAT_GOLD);
        }
    }
    }   // fine del corpo a pezzi

    if (a.kind == K_GALILEO) {   // gorgiera bianca (se non ha quella a cannoncini) e la lampada del Duomo nella mano sinistra
        if (skin < 0) part(MESH_CYL, k.torso, {0, 0.625f, 0.005f}, {0.27f, 0.04f, 0.26f}, {0.92f, 0.90f, 0.86f}, MAT_CLOTH);
        part(MESH_CYL, k.handL, {0, -0.09f, 0.02f}, {0.02f, 0.14f, 0.02f}, kBronze, MAT_GOLD);
        part(MESH_CYL, k.handL, {0, -0.17f, 0.02f}, {0.17f, 0.035f, 0.17f}, kBronze, MAT_GOLD);
        part(MESH_CYL, k.handL, {0, -0.33f, 0.02f}, {0.14f, 0.03f, 0.14f}, kBronze, MAT_GOLD);
        shine(k.handL, {0, -0.25f, 0.02f}, 0.11f, {0.45f, 0.75f, 1.0f}, 5.0f);
        r.light(transformPoint({0, -0.25f, 0.02f}, k.handL), {0.9f, 1.6f, 2.8f}, 6.0f);
        for (int i = 0; i < 10; i++) {   // e un eco: brilla
            const float u = std::fmod(g.time * 0.23f + i * 0.1f, 1.0f);
            r.particle(pos + Vec3(std::sin(i * 2.4f + g.time * 0.4f) * 0.55f, u * 2.0f, std::cos(i * 2.4f + g.time * 0.4f) * 0.55f),
                       0.06f, {0.5f, 0.8f, 1.0f}, (1 - u) * u * 2.5f, true);
        }
    }

    // Mantello (o lungo velo) simulato.
    if (L.cape || (L.head == HD_VEIL && !(skin >= 0 && a.kind == K_LAVANDAIA))) {   // la Lavandaia porta la cesta, non il velo
        const bool veil = L.head == HD_VEIL;
        float s = d.scale;
        if (cloth.p.empty()) {
            if (veil) cloth.init(8, 12, 0.30f * s, 0.80f * s, 1.45f * s);
            else cloth.init(8, 12, 0.42f * s, 0.78f * s, 1.12f * s);
        }
        auto at = [](const Mat4& m, const Vec3& v) { return transformPoint(v, m); };
        // Il piano della schiena, per non far entrare il mantello nel corpo. Coi movimenti registrati segue la linea
        // anche-spalle: il solo petto, piegandosi, farebbe da leva e lancerebbe la stoffa in aria.
        Mat4 spine = k.torso;
        if (animated) {
            const Vec3 hip = at(k.root, {0, 0.03f * s, 0}) , shoulderR = at(k.torso, {0.25f, 0.52f, 0}), shoulderL = at(k.torso, {-0.25f, 0.52f, 0});
            const Vec3 up = normalize((shoulderR + shoulderL) * 0.5f - hip);
            Vec3 right = shoulderR - shoulderL;
            right = normalize(right - up * dot(right, up));
            const Vec3 ahead = cross(right, up), axes[3] = {right * s, up * s, ahead * s};
            for (int row = 0; row < 3; row++) spine.m[row][0] = axes[row].x, spine.m[row][1] = axes[row].y, spine.m[row][2] = axes[row].z;
            spine.m[3][0] = hip.x, spine.m[3][1] = hip.y, spine.m[3][2] = hip.z;
        }
        Vec3 left = veil ? at(k.head, {-0.13f, 0.27f, -0.12f}) : at(k.torso, {-0.21f, 0.55f, -0.17f});
        Vec3 right = veil ? at(k.head, {0.13f, 0.27f, -0.12f}) : at(k.torso, {0.21f, 0.55f, -0.17f});
        Vec3 back = at(spine, {0, 0, -1}) - at(spine, {0, 0, 0});
        back = normalize(Vec3(back.x, minf(back.y, 0.15f * d.scale), back.z));   // il mantello non sale col busto chino
        Capsule caps[5] = {
            {at(k.root, {0, -0.05f, 0}), at(k.torso, {0, 0.45f, 0}), 0.21f * s},
            {at(k.hipR, {0, 0, 0}), at(k.knR, {0, 0, 0}), 0.14f * s},
            {at(k.knR, {0, 0, 0}), at(k.knR, {0, -0.45f, 0}), 0.12f * s},
            {at(k.hipL, {0, 0, 0}), at(k.knL, {0, 0, 0}), 0.14f * s},
            {at(k.knL, {0, 0, 0}), at(k.knL, {0, -0.45f, 0}), 0.12f * s},
        };
        const float breeze = index < 0 || g.mode == M_DIALOG ? 0.3f : 1.0f;   // chi sta fermo a parlare non ha il mantello al vento
        Vec3 wind = (Vec3(0.9f, 0, 0.5f) * (1.0f + std::sin(g.time * 1.7f + a.home.x)) + back * 0.8f) * breeze;
        float floor = g.world.ground(pos.x, pos.z) - sink;
        for (int i = 0; i < steps; i++) cloth.step(left, right, back, wind, caps, 5, a.state == ST_DEAD ? nullptr : &spine, floor);
        static MeshData mesh;
        mesh.v.clear();
        mesh.i.clear();
        static const Vec3 white(1.0f, 0.98f, 0.90f), red(0.68f, 0.02f, 0.015f);
        const Vec3* cross_ = veil || skin < 0 ? nullptr : a.kind == K_PLAYER ? &white : a.kind == K_KNIGHT ? &red : nullptr;
        cloth.build(mesh, cloth_, MAT_CLOTH, cloth.ready ? (left + right) * 0.5f - cloth.anchor : Vec3(), cross_, a.kind == K_PLAYER);
        r.dynamicMesh(mesh);
    }
    if (L.shield) {
        Mat4 arm = k.elL;
        if (guard > 0) {   // in guardia lo scudo sta dritto davanti al corpo, non coricato lungo l'avambraccio
            const float s = d.scale;
            const Vec3 elbow = transformPoint({0, 0, 0}, k.elL), wrist = transformPoint(rig.rest[B_HANDL] - rig.rest[B_ELL], k.elL);
            const Vec3 ahead = yawDir(yaw), right = yawRight(yaw);
            const Vec3 axes[3] = {ahead * -1.0f, {0, 1, 0}, right};   // la faccia dello scudo guarda lungo -X
            const Vec3 origin = (elbow + wrist) * 0.5f + Vec3(0, 0.17f * s, 0) - ahead * (0.015f * s) - right * (0.02f * s);
            Mat4 upright = identity();
            for (int row = 0; row < 3; row++) upright.m[row][0] = axes[row].x, upright.m[row][1] = axes[row].y, upright.m[row][2] = axes[row].z;
            arm = scaling({s, s, s}) * rotationMatrix(nlerp(quatFromMatrix(k.elL), quatFromMatrix(upright), guard)) *
                  translation(lerp3(elbow, origin, guard));
        }
        part(MESH_SHIELD, arm, {-0.105f, -0.17f, 0.02f}, {0.09f, 0.66f, 0.46f}, armor, MAT_METAL);
        part(MESH_BOX, arm, {-0.150f, -0.17f, 0.02f}, {0.012f, 0.50f, 0.035f}, L.trim, MAT_GOLD);
        part(MESH_BOX, arm, {-0.150f, -0.06f, 0.02f}, {0.012f, 0.035f, 0.34f}, L.trim, MAT_GOLD);
        part(MESH_SPHERE, arm, {-0.158f, -0.06f, 0.02f}, {0.05f, 0.12f, 0.12f}, L.trim, MAT_GOLD);
    }

    // Galileo, il Conte e la gente del laboratorio non impugnano armi.
    if (a.kind == K_GALILEO || isCivil(a.kind)) return;
    // Mentre si parla il Vegliante rinfodera: la lama puntata contro chi parla copre la scena.
    if (g.mode == M_DIALOG && (a.kind == K_PLAYER || a.kind == K_KINZICA)) return;

    // Arma (si estende lungo +Z nel sistema della mano)
    const Mat4& h = k.handR;
    float len = weaponLength(d.weapon);
    Mat4 alongZ = rotX(PI * 0.5f) * h;   // l'asse Y delle primitive diventa +Z
    const MatId blade_ = skin >= 0 ? MAT_STEEL : MAT_METAL;   // accanto all'acciaio scolpito la lamiera stona
    auto along = [&](MeshId id, float z, float thickness, float length_, const Vec3& color, MatId mat) {
        part(id, alongZ, {0, z, 0}, {thickness, length_, thickness}, color, mat);
    };
    float orbZ = 0;
    switch (d.weapon) {
    case WP_SWORD:
    case WP_GREATSWORD: {
        float wdt = d.weapon == WP_GREATSWORD ? 0.15f : 0.085f;
        along(MESH_CYL, -0.03f, 0.042f, 0.26f, kDarkLeather, MAT_LEATHER);
        part(MESH_SPHERE, h, {0, 0, -0.175f}, {0.07f, 0.07f, 0.07f}, L.trim, MAT_GOLD);
        part(MESH_BOX, h, {0, 0, 0.115f}, {0.05f, wdt * 3.2f, 0.038f}, L.trim, MAT_GOLD);
        for (float s : {-1.0f, 1.0f}) part(MESH_SPHERE, h, {0, s * wdt * 1.6f, 0.115f}, {0.055f, 0.055f, 0.055f}, L.trim, MAT_GOLD);
        float blade = len - 0.13f;
        part(MESH_BLADE, alongZ, {0, 0.13f + blade * 0.5f, 0}, {0.024f, blade, wdt}, kSteel, blade_, 0.2f);
        break;
    }
    case WP_HALBERD:
        along(MESH_CYL, len * 0.5f - 0.45f, 0.052f, len + 0.7f, kWoodTint, MAT_WOOD);
        r.draw(MESH_BLADE, scaling({0.035f, 0.40f, 0.36f}) * rotZ(PI) * translation({0, -0.20f, len - 0.28f}) * h, kSteel,
               Material(MAT_METAL, flash, 0.28f));
        r.draw(MESH_BLADE, scaling({0.035f, 0.18f, 0.12f}) * translation({0, 0.11f, len - 0.28f}) * h, kSteel,
               Material(MAT_METAL, flash, 0.28f));
        part(MESH_BLADE, alongZ, {0, len + 0.10f, 0}, {0.04f, 0.42f, 0.10f}, kSteel, MAT_METAL, 0.25f);
        along(MESH_CYL, len - 0.28f, 0.08f, 0.20f, kBlackIron, MAT_METAL);
        break;
    case WP_MACE:
        along(MESH_CYL, len * 0.4f - 0.05f, 0.065f, len * 0.9f, kWoodTint, MAT_WOOD);
        part(MESH_ROCK3, h, {0, 0, len - 0.1f}, {0.34f, 0.34f, 0.34f}, kBlackIron, MAT_METAL);
        for (int i = 0; i < 6; i++) {
            float ang = i * TAU / 6.0f;
            r.draw(MESH_CONE, scaling({0.07f, 0.16f, 0.07f}) * translation({0, 0.20f, 0}) * rotZ(ang) * translation({0, 0, len - 0.1f}) * h,
                   kSteel, Material(MAT_METAL, flash));
        }
        break;
    case WP_STAFF:
        along(MESH_CYL, len * 0.5f - 0.4f, 0.05f, len + 0.7f, kWoodTint, MAT_BARK);
        part(MESH_RING, h, {0, 0, len + 0.1f}, {0.3f, 1, 0.3f}, L.trim, MAT_GOLD);
        for (float s : {-1.0f, 1.0f})
            r.draw(MESH_CONE, scaling({0.03f, 0.22f, 0.03f}) * rotZ(-s * 0.6f) * translation({s * 0.09f, 0.09f, len + 0.1f}) * h,
                   L.trim, Material(MAT_GOLD, flash));
        orbZ = len + 0.1f;
        break;
    }
    if (orbZ > 0 && a.alive()) {
        float pulse = 1.0f + 0.15f * std::sin(g.time * 5.0f);
        bool casting = a.state == ST_ATTACK;
        shine(h, {0, 0, orbZ}, (casting ? 0.24f : 0.13f) * pulse, L.trim, casting ? 6.0f : 3.0f);
        r.light(transformPoint({0, 0, orbZ}, h), L.trim * (casting ? 3.0f : 1.4f), 4.0f * d.scale);
    }
    Vec3 base = transformPoint({0, 0, 0.2f}, h), tip = transformPoint({0, 0, len}, h);
    // La lama del Vegliante si accende mentre carica (oro) o dopo una schivata perfetta (azzurro).
    if (index == 0 && a.alive()) {
        const bool charging = a.state == ST_ATTACK && g.charge > 0.05f;
        const bool charged = a.state == ST_ATTACK && a.attack == PA_CHARGED;
        const bool boosted = g.boostTime > 0 || (a.state == ST_ATTACK && g.attackBoost > 1);
        if (charging || charged || boosted) {
            const float k0 = charged ? 1.0f : (charging ? saturate(g.charge / kChargeNeeded) : 0.6f);
            const Vec3 glowColor = charging || charged ? Vec3(1.0f, 0.68f, 0.22f) : Vec3(0.45f, 0.75f, 1.0f);
            const float power = (charged || g.charge >= kChargeNeeded) ? 2.6f : 1.2f;
            r.glow(MESH_BOX, scaling({0.045f, 0.14f, len - 0.2f}) * translation({0, 0, len * 0.5f + 0.1f}) * h, glowColor, power * k0);
            r.light(lerp3(base, tip, 0.6f), glowColor * (2.0f * k0), 4.0f);
        }
    }
    // Il re in seconda fase impugna una lama di fuoco.
    if (a.kind == K_PENDENTE && a.phase && a.alive()) {
        r.glow(MESH_BOX, scaling({0.07f, 0.24f, len - 0.2f}) * translation({0, 0, len * 0.5f + 0.1f}) * h, {1.0f, 0.35f, 0.05f}, 3.5f);
        for (int i = 0; i < 9; i++)
            drawFlame(r, lerp3(base, tip, (i + 0.6f) / 9.6f) - Vec3(0, 0.08f, 0), 0.19f, 0.52f, {3.6f, 1.2f, 0.14f}, g.time, i * 0.23f, 0.95f,
                      i % 3 == 0 ? 2 : 0);
        r.light(lerp3(base, tip, 0.6f), {4.0f, 1.5f, 0.3f}, 9.0f);
    }

    // Avvisi leggibili per gli attacchi che non si possono deviare o parare.
    if (a.state == ST_ATTACK && a.attack >= 0) {
        const Attack& atk = d.attacks[a.attack];
        float u = saturate(t / atk.windup);
        if (index != 0 && (atk.flags & AF_UNPARRYABLE) && t < atk.windup) {
            shine(h, {0, 0, len * 0.6f}, 0.35f * u * (1.0f + 0.2f * std::sin(g.time * 30.0f)), {1.0f, 0.12f, 0.08f}, 5.0f);
            r.light(lerp3(base, tip, 0.6f), Vec3(3.0f, 0.3f, 0.2f) * u, 5.0f * d.scale);
        }
        float ground = pos.y - a.air + 0.06f;
        if (atk.type == AT_NOVA && t < atk.windup) {
            float dia = atk.radius * 2.0f;
            r.glow(MESH_RING, scaling({dia, 1, dia}) * translation({pos.x, ground, pos.z}), {1.0f, 0.25f, 0.1f}, 1.4f);
            r.glow(MESH_DISC, scaling({dia * u, 1, dia * u}) * translation({pos.x, ground + 0.01f, pos.z}), {1.0f, 0.25f, 0.1f}, 0.35f);
        }
        if (atk.type == AT_LEAP && a.sweeping && !a.fired2) {
            float dia = atk.radius * 2.0f;
            r.glow(MESH_RING, scaling({dia, 1, dia}) * translation({a.leapTo.x, g.world.ground(a.leapTo.x, a.leapTo.z) + 0.07f, a.leapTo.z}),
                   {1.0f, 0.25f, 0.1f}, 2.0f);
        }
    }
    // Fiala di rugiada
    if (a.state == ST_HEAL) {
        shine(k.handL, {0, -0.05f, 0.03f}, 0.14f, {0.4f, 1.0f, 0.6f}, 4.0f);
        r.light(transformPoint({0, 0, 0}, k.handL), {0.5f, 1.6f, 0.9f}, 3.0f);
    }
}

// Il tempo del mondo: fermo alle 21:17 finche un finale non lo libera.
static bool timeFlows(const Game& g) { return g.mode == M_ENDING && g.story.ending != END_CYCLE; }

// Le statue: un personaggio di marmo, sempre nella stessa posa (la destra col bastone, un piede sul delfino).
static void drawStatues(Game& g, Renderer& r, const Camera& cam) {
    if (gSculpted.statue < 0 || !g.settings.gfx.sculpted) return;
    for (const Statue& s : g.world.statues) {
        if (length(s.pos - cam.eye) > 190.0f) continue;
        Pose p{};
        p.a[SRP] = -28.0f;
        p.a[SRR] = -6.0f;
        p.a[ELR] = -68.0f;
        p.a[SLP] = 6.0f;
        p.a[SLR] = 10.0f;
        p.a[ELL] = -28.0f;
        p.a[HLP] = -34.0f;
        p.a[KNL] = 52.0f;
        p.a[HEADY] = 16.0f;
        Mat4 bones[kBones];
        skeletonBones(buildSkeleton(s.pos, s.yaw, s.scale, p), bones);
        for (int i = 0; i < kBones; i++) bones[i] = gSculpted.restInverse[i] * bones[i];
        r.skinned(gSculpted.statue, bones, nullptr, 0.0f);
    }
}

static void drawTower(Game& g, Renderer& r) {
    const World& w = g.world;
    // Pende piu di quanto dovrebbe. Nel vero finale, per un istante, e dritta.
    float tilt = 5.5f * DEG;
    if (g.mode == M_ENDING) {
        if (g.story.ending == END_GIFT) tilt *= 1.0f - (smooth01((g.endTime - 9.0f) / 2.0f) - smooth01((g.endTime - 15.0f) / 2.5f));
        if (g.story.ending == END_CYCLE) tilt += smooth01((g.endTime - 5.0f) / 2.0f) * 1.6f * DEG;
    }
    // Verso sud-est.
    const Mat4 lean = rotX(-tilt * 0.707f) * rotZ(-tilt * 0.707f) * translation(w.towerBase);
    for (const TowerPart& p : w.tower) {
        if (p.glow > 0) r.glow(p.mesh, p.local * lean, p.tint, p.glow);
        else r.draw(p.mesh, p.local * lean, p.tint, Material(p.mat));
    }
}

static float hashF(int n) {
    const float v = std::sin(n * 127.1f) * 43758.547f;
    return v - std::floor(v);
}

// I banchetti, i lumini sull'acqua, i lumini di Rosa.
static void drawMemoryThings(Game& g, Renderer& r, const Camera& cam) {
    const World& w = g.world;
    auto candle = [&](const Vec3& at, bool lit, float halo) {
        r.draw(MESH_CYL, scaling({0.095f, 0.11f, 0.095f}) * translation(at + Vec3(0, 0.055f, 0)), {0.78f, 0.55f, 0.30f}, Material(MAT_BONE));
        if (!lit) return;
        drawFlame(r, at + Vec3(0, 0.11f, 0), 0.075f, 0.15f, {3.3f, 1.4f, 0.25f}, g.time, at.x * 1.3f + at.z);
        if (halo > 0) r.particle(at + Vec3(0, 0.2f, 0), halo, {1.0f, 0.65f, 0.25f}, 0.35f, true);
    };
    if (!g.memory) {
        if (g.mode == M_TITLE || g.mode == M_INTRO) return;
        for (int i = 0; i < 4; i++) {
            const Vec3 p = w.brunoLights[i];
            if (length(p - cam.eye) > 60.0f) continue;
            const bool lit = (g.story.lumini >> i) & 1u;
            r.draw(MESH_BOX, scaling({0.55f, 0.55f, 0.55f}) * translation(p + Vec3(0, 0.275f, 0)), {0.72f, 0.70f, 0.66f}, Material(MAT_MARBLE));
            candle(p + Vec3(0, 0.55f, 0), lit, 0.9f);
            if (lit) r.light(p + Vec3(0, 1.0f, 0), {1.8f, 1.1f, 0.45f}, 7.0f);
            else if (g.story.bruno == BR_ASKED) r.particle(p + Vec3(0, 0.9f + 0.1f * std::sin(g.time * 2.0f), 0), 0.5f, {0.6f, 0.8f, 1.0f}, 0.4f, true);
        }
        return;
    }
    for (const Vec3& at : g.memoryStalls) {
        r.draw(MESH_BOX, scaling({1.9f, 0.06f, 0.8f}) * translation(at + Vec3(0, 0.86f, 0)), {0.45f, 0.30f, 0.18f}, Material(MAT_WOOD));
        r.draw(MESH_BOX, scaling({1.94f, 0.5f, 0.84f}) * translation(at + Vec3(0, 0.60f, 0)), {0.62f, 0.12f, 0.10f}, Material(MAT_CLOTH));
        for (float x : {-0.9f, 0.9f})
            r.draw(MESH_CYL, scaling({0.07f, 2.3f, 0.07f}) * translation(at + Vec3(x, 1.15f, -0.35f)), {0.25f, 0.17f, 0.10f}, Material(MAT_WOOD));
        r.draw(MESH_BOX, scaling({2.1f, 0.05f, 1.0f}) * rotX(0.22f) * translation(at + Vec3(0, 2.3f, -0.1f)), {0.80f, 0.72f, 0.55f}, Material(MAT_CLOTH));
        for (int i = 0; i < 7; i++) {
            const Vec3 q = at + Vec3(-0.75f + i * 0.25f, 0.89f, (i % 2) * 0.22f - 0.1f);
            if (g.memory == MEM_MARKET)   // pagnotte
                r.draw(MESH_SPHERE, scaling({0.24f, 0.13f, 0.17f}) * rotY(i * 1.3f) * translation(q + Vec3(0, 0.06f, 0)), {0.72f, 0.46f, 0.22f}, Material(MAT_BONE));
            else candle(q, true, 0.3f);
        }
        r.light(at + Vec3(0, 1.7f, 0.3f), {1.9f, 1.25f, 0.6f}, 6.0f);
    }
    if (g.memory != MEM_PROLOGUE && g.memory != MEM_FALL) return;
    if (g.memoryLumini.y > -10 && ((g.memory == MEM_PROLOGUE && g.memoryBeat >= 3) || g.memory == MEM_FALL)) {
        const Vec3 side = yawRight(yawOf(g.memoryRiver));
        for (float s : {0.55f, 0.85f}) candle(g.memoryLumini + side * s + Vec3(0, 0.0f, 0), true, 0.35f);
        r.light(g.memoryLumini + side * 0.7f + Vec3(0, 0.5f, 0), {1.6f, 0.95f, 0.4f}, 3.5f);
    }
    if (g.memory == MEM_FALL && g.splashTime > 0) {   // i cerchi sull'acqua, finche non resta niente
        const float since = g.time - g.splashTime;
        for (int k = 0; k < 4 && since < 8.0f; k++) {
            const float age = std::fmod(since + k * 0.7f, 2.8f);
            if (since + k * 0.7f < age + 0.01f && since < k * 0.25f) continue;
            const float dia = 0.5f + age * 1.7f, fade = (1.0f - age / 2.8f) * (1.0f - since / 8.0f);
            r.glow(MESH_RING, scaling({dia, 1, dia}) * translation(g.splashAt), {0.55f, 0.70f, 1.0f}, 1.6f * fade);
        }
    }
    if (g.flashTime > 0)   // ogni fuoco accende per un attimo le facce
        r.light(g.player().pos + g.memoryRiver * 5.0f + Vec3(0, 7.0f, 0), g.flashColour * (7.0f * g.flashTime), 26.0f);
    // I lumini sull'Arno, che vanno verso il mare.
    for (int i = 0; i < 700; i++) {   // un tratto fisso di fiume davanti al lungarno
        const float x = -210.0f + std::fmod(hashF(i) * 320.0f + g.time * (0.35f + hashF(i + 3) * 0.3f), 320.0f);
        const Vec3 p(x, -3.12f, -60.0f + hashF(i + 7) * 110.0f);
        if (!w.map.inWater(P2(p)) || length(p - cam.eye) > 130.0f) continue;
        r.glow(MESH_SPHERE, scaling({0.16f, 0.09f, 0.16f}) * translation(p), {1.0f, 0.6f, 0.22f}, 4.0f);
        r.particle(p + Vec3(0, 0.1f, 0), 0.6f, {1.0f, 0.6f, 0.25f}, 0.22f, true);
    }
}

static void drawStoryThings(Game& g, Renderer& r, const Camera& cam) {
    const World& w = g.world;
    const Material gold(MAT_GOLD);
    drawMemoryThings(g, r, cam);
    if (g.memory) return;   // nel 2019 non c'e nessun Pendolo e niente e ancora rotto
    const bool preBlast = g.mode == M_INTRO && g.introShot < kIntroBlast;

    // Il Pendolo ai piedi della Torre.
    {
        float amp = 0.42f;
        if (g.mode == M_ENDING)
            amp = g.story.ending == END_CYCLE ? 0.42f + smooth01(g.endTime / 8.0f) * 0.5f : 0.42f * maxf(0.0f, 1.0f - g.endTime / 7.0f);
        const float swing = std::sin(g.time * 1.55f) * amp;
        const Vec3 pivot = w.bellPos + Vec3(0, 5.2f, 0);
        const Mat4 arm = rotZ(swing) * translation(pivot);
        r.draw(MESH_CYL, scaling({0.08f, 3.5f, 0.08f}) * translation({0, -1.75f, 0}) * arm, kBronze, gold);
        r.draw(MESH_SPHERE, scaling({1.1f, 1.1f, 1.1f}) * translation({0, -3.7f, 0}) * arm, kBronze * 1.2f,
               Material(MAT_GOLD, 0.0f, 0.22f));
        r.draw(MESH_CONE, scaling({0.34f, -0.5f, 0.34f}) * translation({0, -4.45f, 0}) * arm, kBronze, gold);
        const Vec3 bob = transformPoint({0, -3.7f, 0}, arm);
        if (g.bossDead[4]) {
            r.particle(bob, 3.2f, {1.0f, 0.75f, 0.35f}, 0.35f, true);
            r.light(bob, {3.0f, 2.2f, 0.9f}, 12.0f);
        }
    }

    // Frammenti del diario: un foglio che galleggia.
    for (const NoteSpot& n : w.notes) {
        if (length(n.pos - cam.eye) > 45.0f || g.mode == M_TITLE || g.mode == M_INTRO) continue;
        const bool read = g.story.hasNote(n.id);
        const Vec3 p = n.pos + Vec3(0, 1.0f + 0.07f * std::sin(g.time * 2.0f + n.id), 0);
        r.draw(MESH_BOX, scaling({0.30f, 0.40f, 0.015f}) * rotZ(0.1f) * rotY(g.time * 0.9f + n.id) * translation(p),
               {0.95f, 0.88f, 0.68f}, Material(MAT_BONE, read ? 0.15f : 1.0f));
        if (!read) {
            r.particle(p, 0.85f, {1.0f, 0.85f, 0.45f}, 0.45f, true);
            r.light(p, {1.0f, 0.8f, 0.4f}, 3.0f);
        }
    }

    // La bambina: una sagoma di luce che svanisce quando ci si avvicina.
    for (int i = 0; i < 4; i++) {
        const float a = g.story.hasSeen(SEEN_GHOST0 + i) ? g.ghostFade[i] / 1.6f : 1.0f;
        const Vec3 p = w.ghostSpots[i];
        if (a <= 0 || g.mode == M_TITLE || g.mode == M_INTRO || length(p - cam.eye) > 55.0f) continue;
        // Ti guarda; poi se ne va, e camminando si disfa.
        Vec3 away(p.x - g.player().pos.x, 0, p.z - g.player().pos.z);
        away = length(away) > 0.1f ? normalize(away) : Vec3(0, 0, 1);
        const float gone = 1.0f - a;
        Vec3 pos = p + away * (gone * 1.8f);
        pos.y = w.ground(pos.x, pos.z);
        const float yaw = yawOf(away * -1.0f) + PI * smooth01(gone * 3.0f);
        if (a > 0.25f) {
            Actor nina = makeActor(K_NINA, pos, yaw);
            nina.prevPos = pos;
            nina.prevYaw = yaw;
            nina.speed = gone > 0.05f ? 1.1f : 0.0f;
            nina.walkPhase = gone * 7.0f;
            gGhost = 0.25f + 0.75f * a;
            drawActor(g, r, nina, -1, g.cosmetics.npcCapes[0], g.cosmetics.npcDoll, 1.0f, 0);
            gGhost = 0;
        }
        r.particle(pos + Vec3(0, 0.7f, 0), 1.7f, {0.45f, 0.62f, 1.0f}, 0.13f * a, true);
        for (int k = 0; k < 18; k++) {   // briciole di luce che salgono
            const float u = std::fmod(g.time * 0.35f + hashF(i * 31 + k), 1.0f);
            r.particle(pos + Vec3((hashF(k + 5) - 0.5f) * 0.8f, u * 1.6f + gone * hashF(k + 9) * 1.2f, (hashF(k + 17) - 0.5f) * 0.8f), 0.05f,
                       {0.6f, 0.8f, 1.0f}, 0.8f * a * (1.0f - u), true);
        }
        r.light(pos + Vec3(0, 0.9f, 0), Vec3(0.7f, 0.9f, 1.5f) * a, 4.0f);
    }

    // I pezzi che l'esplosione ha staccato.
    if (!preBlast)
        for (const TowerPart& p : w.fallen) r.draw(p.mesh, p.local, p.tint, Material(p.mat));

    // Il Pendolo del laboratorio, intatto e in moto fino all'esplosione.
    const Vec3 lab = w.wreck + Vec3(0, 2.1f, 0);
    if (preBlast) {
        const float spin = g.introShot >= kIntroBlast - 1 ? 9.0f : 2.2f;
        for (int i = 0; i < 3; i++) {
            const float d = 4.6f - i * 0.8f, a = g.time * spin * (1.0f + i * 0.35f) + i;
            r.glow(MESH_RING, scaling({d, 1, d}) * rotX(a) * rotY(a * 0.6f + i * 2.0f) * translation(lab), {0.35f, 0.75f, 1.0f}, 2.4f);
        }
        r.glow(MESH_SPHERE, scaling({0.7f, 0.7f, 0.7f}) * translation(lab), {0.7f, 0.9f, 1.0f}, 6.0f);
        r.light(lab, {1.2f, 2.3f, 4.0f}, 14.0f);
    } else if (length(lab - cam.eye) < 60.0f && g.mode != M_TITLE) {
        // Dai rottami salgono ancora scintille.
        for (int i = 0; i < 14; i++) {
            const float u = std::fmod(g.time * 0.45f + hashF(i), 1.0f);
            r.particle(lab + Vec3((hashF(i + 7) - 0.5f) * 3.0f, u * 2.2f - 1.0f, (hashF(i + 13) - 0.5f) * 3.0f), 0.09f, {0.4f, 0.8f, 1.0f},
                       (1 - u), true);
        }
    }

    // I fuochi d'artificio della Luminara, fermi a mezz'aria.
    static const Vec3 bursts[9][2] = {   // sopra l'Arno
        {{-300, 46, -5}, {1.0f, 0.55f, 0.2f}},  {{-226, 58, -2}, {0.45f, 0.7f, 1.0f}},  {{-168, 40, -9}, {1.0f, 0.35f, 0.45f}},
        {{-104, 62, -6}, {0.5f, 1.0f, 0.55f}},  {{-52, 44, -10}, {1.0f, 0.85f, 0.35f}}, {{62, 54, -36}, {0.85f, 0.55f, 1.0f}},
        {{128, 39, -72}, {1.0f, 0.6f, 0.25f}},  {{196, 60, -108}, {0.45f, 0.7f, 1.0f}}, {{276, 47, -153}, {1.0f, 0.55f, 0.2f}}};
    for (int b = 0; b < 9; b++) {
        if (length(bursts[b][0] - cam.eye) > 520.0f) continue;
        float size = 1.0f, strength = 1.0f;
        if (preBlast) {
            size = smooth01(std::fmod(g.introTime * 0.5f + b * 0.29f, 1.0f));
        } else if (timeFlows(g)) {   // il tempo riparte: i fuochi finiscono di esplodere e si spengono
            const float u = std::fmod(g.endTime * 0.22f + b * 0.29f, 1.0f);
            size = 0.3f + easeOut(u) * 0.9f;
            strength = 1.0f - u * u;
        }
        for (int i = 0; i < 90; i++) {
            const float cosv = hashF(b * 101 + i) * 2.0f - 1.0f, ang = hashF(b * 57 + i * 3) * TAU;
            const float sinv = std::sqrt(maxf(0.0f, 1.0f - cosv * cosv));
            const Vec3 dir(sinv * std::cos(ang), cosv, sinv * std::sin(ang));
            const float reach = (8.5f + 3.5f * hashF(i + b)) * size;
            const Vec3 end = bursts[b][0] + dir * reach - Vec3(0, reach * reach * 0.028f, 0);
            const float shimmer = 0.75f + 0.25f * std::sin(g.time * 2.0f + i * 1.7f + b);
            r.particle(end, 0.75f, bursts[b][1] * 2.2f, shimmer * strength, true);
            r.particle(lerp3(bursts[b][0], end, 0.82f), 0.32f, bursts[b][1] * 1.6f, 0.6f * strength, true);
        }
    }

    // Una luce calda dalla parte di chi guarda: nelle scene i volti si devono vedere anche di notte.
    if ((g.mode == M_DIALOG && g.dialogCam) || (g.mode == M_INTRO && g.introShot >= 2 && g.introShot < kIntroBlast)) {
        const Vec3 at = g.mode == M_DIALOG ? g.dialogTarget : (g.world.labElia + g.world.labGhelardi) * 0.5f + Vec3(0, 1.0f, 0);
        const Vec3 side = normalize(Vec3(cam.eye.x - at.x, 0, cam.eye.z - at.z));
        const float power = g.mode == M_DIALOG ? 0.75f : 0.3f;   // accanto alla macchina di luce ce n'e gia molta
        r.light(at + side * 1.5f + yawRight(yawOf(side)) * 0.8f + Vec3(0, 1.4f, 0), Vec3(2.0f, 1.6f, 1.25f) * power, 6.5f);
    }

    // Il mondo corrotto: pietre e tegole sospese, e crepe nell'aria.
    const float mend = g.mode == M_ENDING && g.story.ending != END_CYCLE ? 1.0f - smooth01(g.endTime / 6.0f) : 1.0f;
    if (mend > 0 && !preBlast) {
        // Una pietra ogni tanto, a griglia: cosi galleggiano ovunque si vada, sempre nello stesso posto.
        const int cx = (int)std::floor(cam.eye.x / 17.0f), cz = (int)std::floor(cam.eye.z / 17.0f);
        for (int gz = cz - 4; gz <= cz + 4; gz++)
        for (int gx = cx - 4; gx <= cx + 4; gx++) {
            const int i = (int)(hash2(gx, gz) * 100000.0f);
            if (hashF(i + 3) > 0.30f) continue;
            const Vec3 p((gx + hashF(i)) * 17.0f, 7.5f + hashF(i + 40) * 11.0f, (gz + hashF(i + 21)) * 17.0f);
            const float size = (0.25f + hashF(i + 80) * 0.9f) * mend;
            const float bob = std::sin(g.time * (0.3f + hashF(i + 5) * 0.4f) + i) * 0.45f;
            r.draw(i % 3 ? MESH_ROCK3 : MESH_BOX, scaling({size, size * (i % 3 ? 0.8f : 0.18f), size * 0.8f}) * rotX(i * 1.3f + g.time * 0.05f) *
                       rotY(i * 2.1f + g.time * 0.08f) * translation(p + Vec3(0, bob, 0)),
                   i % 3 ? Vec3(0.62f, 0.58f, 0.54f) : Vec3(0.75f, 0.45f, 0.32f), Material(i % 3 ? MAT_RUIN : MAT_ROOF));
            if (i % 5 == 0) r.particle(p + Vec3(0, bob - size, 0), 0.5f, {0.55f, 0.35f, 1.0f}, 0.4f, true);
        }
        for (int i = 1; i < (int)w.lanterns.size(); i++) {   // una sopra ogni lumino, di lato
            const Vec3 p = w.lanterns[i].pos + Vec3(hashF(i) * 16.0f - 8.0f, 8.0f + hashF(i + 9) * 3.0f, hashF(i + 17) * 16.0f - 8.0f);
            if (distXZ(p, cam.eye) > 90.0f) continue;
            const float pulse = 0.8f + 0.2f * std::sin(g.time * 3.0f + i);
            for (int s = 0; s < 4; s++) {   // una fenditura spezzata
                const float tilt = (hashF(i * 11 + s) - 0.5f) * 0.9f;
                r.glow(MESH_SPHERE, scaling({0.10f * mend, 1.9f, 0.10f * mend}) * rotZ(tilt) *
                           translation(p + Vec3((hashF(i * 5 + s) - 0.5f) * 0.9f, (s - 1.5f) * 1.5f, 0)),
                       {0.55f, 0.30f, 1.0f}, 4.0f * pulse);
            }
            r.particle(p, 4.5f, {0.45f, 0.20f, 0.9f}, 0.20f * pulse * mend, true);
            r.light(p, Vec3(1.4f, 0.7f, 3.0f) * mend, 9.0f);
        }
    }
}

static void drawNpcs(Game& g, Renderer& r, const Camera& cam, float alpha, int steps) {
    if (g.mode == M_INTRO && g.introShot >= 2 && g.introShot < kIntroBlast) {   // al lavoro accanto alla macchina
        struct Staff {
            Kind kind;
            Vec3 pos;
            int slot;
        };
        for (const Staff& who : {Staff{K_ELIA, g.world.labElia, 0}, Staff{K_GHELARDI, g.world.labGhelardi, 1}}) {
            Vec3 p = who.pos;
            p.y = g.world.ground(p.x, p.z);
            // Chi parla si volta verso chi guarda, chi ascolta verso chi parla; all'inizio e allo scoppio, la macchina.
            const bool elia = who.kind == K_ELIA;
            const Vec3 other = elia ? g.world.labGhelardi : g.world.labElia;
            Vec3 to = g.world.wreck - who.pos;
            if (g.introShot == 3) to = (other - who.pos) + g.world.labSide * 0.9f;
            else if (!elia && g.introShot == 2) to = (other - who.pos) * 0.4f + g.world.labSide;
            else if (g.introShot == 4) to = elia ? g.world.labSide : other - who.pos;
            Actor a = makeActor(who.kind, p, yawOf({to.x, 0, to.z}));
            a.prevPos = p;
            a.prevYaw = a.yaw;
            drawActor(g, r, a, -1, g.cosmetics.npcCapes[who.slot], g.cosmetics.npcDoll, alpha, steps);
        }
    }
    if (g.memory) {
        Cloth& cloth = g.cosmetics.npcCapes[0];
        gHeadPitch = -27.0f * g.memoryEvening;   // ai fuochi alzano tutti la testa
        for (const Actor& a : g.memoryFolk)
            if (distXZ(a.pos, cam.eye) < 70.0f) drawActor(g, r, a, -1, cloth, g.cosmetics.npcDoll, 1.0f, steps);
        gHeadPitch = 0;
        gHandPose = g.handsJoined() ? 2 : 0;
        if (g.fallTime >= Game::kFallCut) {   // in bilico sul marmo, si volta a cercarlo, poi scivola
            const float u = g.fallTime - Game::kFallSlip;
            if (u < 0) {
                const Vec3 back = g.player().pos - g.nina.pos;
                float turn = yawOf({back.x, 0, back.z}) - g.nina.yaw;
                while (turn > PI) turn -= TAU;
                while (turn < -PI) turn += TAU;
                gHeadTurn = clampf(turn / DEG, -75.0f, 75.0f) * smooth01((g.fallTime - 2.8f) / 0.5f);
                gArms = 1;
            } else {
                gArms = 2;
                gTilt = minf(150.0f, 20.0f + u * 150.0f);
            }
        }
        drawActor(g, r, g.nina, -1, cloth, g.cosmetics.npcDoll, alpha, steps);
        gHandPose = gArms = 0;
        gHeadTurn = gTilt = 0;
        return;
    }
    if (g.mode == M_TITLE || (g.mode == M_INTRO && g.introShot <= kIntroBlast)) return;
    for (const Npc& n : g.npcs()) {
        if (distXZ(n.pos, cam.eye) > 90.0f) continue;
        const Kind kind = n.type == NPC_GALILEO ? K_GALILEO : n.type == NPC_KINZICA ? K_KINZICA : n.type == NPC_ADA ? K_ADA
                          : n.type == NPC_TOMMASO ? K_TOMMASO : n.type == NPC_BRUNO ? K_BRUNO : K_UGOLINO;
        int slot = n.type == NPC_KINZICA ? 3 : n.type == NPC_COUNT ? 4 : 0;
        for (int i = 1; i < 3 && n.type == NPC_GALILEO; i++)
            if (distXZ(n.pos, g.world.galileoSpot[i]) < 1.0f) slot = i;
        Vec3 p = n.pos;
        p.y = g.world.ground(p.x, p.z);
        Actor a = makeActor(kind, p, n.yaw);
        a.prevPos = p;
        a.prevYaw = n.yaw;
        if (n.type == NPC_COUNT) {   // vinto, seduto a terra
            a.state = ST_REST;
            a.t = 5.0f;
        }
        drawActor(g, r, a, -1, g.cosmetics.npcCapes[slot], g.cosmetics.npcDoll, alpha, steps);
        // Accanto a chi aspetta c'e sempre un lumino: nella notte ferma si devono vedere in faccia.
        if (n.type == NPC_ADA || n.type == NPC_TOMMASO || n.type == NPC_BRUNO) {
            const Vec3 at = p + yawDir(n.yaw) * 0.55f + yawRight(n.yaw) * 0.5f;
            r.draw(MESH_CYL, scaling({0.13f, 0.15f, 0.13f}) * translation(at + Vec3(0, 0.075f, 0)), {0.78f, 0.55f, 0.30f}, Material(MAT_BONE));
            r.glow(MESH_SPHERE, scaling({0.055f, 0.085f, 0.055f}) * translation(at + Vec3(0, 0.19f, 0)), {1.0f, 0.62f, 0.20f}, 6.0f);
            r.light(p + yawDir(n.yaw) * 0.9f + Vec3(0, 1.7f, 0), {2.2f, 1.4f, 0.7f}, 6.5f);
        }
    }
}

// La gente per strada: solo i piu vicini fra quelli che si vedono. Niente ombre di stoffa ne armi: un movimento
// registrato per uno, il battito di ciglia, le labbra di chi parla e, a chi lo tiene, il lumino acceso.
static int gCrowdShown = 0;   // per --tempi
static void drawCrowd(Game& g, Renderer& r, const Camera& cam) {
    gCrowdShown = 0;
    if (!g.settings.gfx.sculpted || !gAnimator.ready || g.memory != MEM_NONE || g.mode == M_INTRO) return;
    const Vec3 ahead = normalize(Vec3(cam.target.x - cam.eye.x, 0, cam.target.z - cam.eye.z));
    struct Near {
        float d, yaw, walked;
        int i;
        bool walking;
        Vec3 pos;
    };
    static std::vector<Near> near_;
    near_.clear();
    for (int i = 0; i < (int)g.world.crowd.size(); i++) {
        const Person& p = g.world.crowd[i];
        if (!personWithin(p, cam.eye, 63.0f)) continue;
        Near n{0, 0, 0, i, false, {}};
        n.walking = personNow(p, g.time, n.pos, n.yaw, n.walked);
        n.d = distXZ(n.pos, cam.eye);
        const Vec3 to(n.pos.x - cam.eye.x, 0, n.pos.z - cam.eye.z);
        if (n.d > 62.0f || (n.d > 7.0f && dot(to, ahead) < n.d * 0.52f)) continue;
        near_.push_back(n);
    }
    std::sort(near_.begin(), near_.end(), [](const Near& a, const Near& b) { return a.d < b.d; });
    if (near_.size() > 36) near_.resize(36);
    gCrowdShown = (int)near_.size();

    static const Vec3 dye[8] = {{1.0f, 1.0f, 1.0f},    {1.22f, 0.86f, 0.80f}, {0.82f, 0.94f, 1.24f}, {0.90f, 1.16f, 0.88f},
                                {1.18f, 1.06f, 0.76f}, {0.72f, 0.72f, 0.78f}, {1.28f, 1.22f, 1.15f}, {1.10f, 0.80f, 1.10f}};
    int lights = 0;
    for (const Near& n : near_) {
        const Person& p = g.world.crowd[n.i];
        const int look = p.look % kFolkLooks;
        const int mesh = look < gSculpted.variants[K_CITIZEN] ? gSculpted.mesh[K_CITIZEN][look] : -1;
        const Rig& rig = gSculpted.rig[K_CITIZEN][look];
        if (mesh < 0 || !rig.bound) continue;
        const bool sits = p.act == PA_SIT || p.act == PA_SIT_TALK;
        const float scale = kFolk[look].scale * 0.99f, time = g.time + p.phase * 37.0f;
        const char* clip = "Idle_Loop";
        switch (p.act) {
        case PA_TALK: clip = "Idle_Talking_Loop"; break;
        case PA_ARMS: clip = "Idle_FoldArms_Loop"; break;
        case PA_PHONE: clip = "Idle_TalkingPhone_Loop"; break;
        case PA_CANDLE: clip = "Idle_Lantern_Loop"; break;
        case PA_RAIL: clip = "Idle_Rail_Loop"; break;
        case PA_SIT: clip = "Sitting_Idle_Loop"; break;
        case PA_SIT_TALK: clip = "Sitting_Talking_Loop"; break;
        case PA_WALK: clip = n.walking ? "Walk_Formal_Loop" : "Idle_Loop"; break;
        default: break;
        }
        RigFrame frame;
        gAnimator.loop(rig, clip, n.walking ? gAnimator.walkTime(rig, clip, n.walked, scale) : time, frame, !sits && !n.walking && p.act != PA_RAIL);
        Vec3 at = n.pos;
        if (p.act == PA_RAIL)   // le mani sul marmo della spalletta
            at = p.pos + p.nudge - yawDir(n.yaw) * ((frame.pos[B_HANDR].z + frame.pos[B_HANDL].z) * 0.5f * scale);
        if (sits) {   // il bacino sul sedile
            const Vec3 pelvis = frame.pos[B_ROOT] * scale;
            at = p.pos - yawRight(n.yaw) * pelvis.x - yawDir(n.yaw) * pelvis.z;
            at.y = p.pos.y + 0.09f - pelvis.y;
        }
        const Mat4 world = scaling({scale, scale, scale}) * rotY(n.yaw) * translation(at);
        Mat4 bones[kBones];
        Animator::matrices(rig, frame, world, bones);

        float face[kFaceMorphs] = {};
        const float seed = p.phase * 11.0f + n.i * 0.37f, period = 2.6f + std::fmod(seed, 2.3f), blink = std::fmod(g.time + seed * 3.1f, period);
        face[EXPR_BLINK] = blink < 0.16f ? std::sin(blink / 0.16f * PI) : 0.0f;
        face[EXPR_SMILE] = 0.15f + 0.45f * std::fmod(seed * 0.7f, 1.0f);
        if ((p.act == PA_TALK || p.act == PA_SIT_TALK || p.act == PA_PHONE) && std::fmod(g.time * 0.23f + seed, 1.0f) < 0.45f) {
            static const int mouth[5] = {EXPR_AA, EXPR_E, EXPR_O, EXPR_U, EXPR_PP};
            const float beat = g.time * 7.0f + seed * 5.0f;
            face[mouth[(int)(std::fabs(std::sin(std::floor(beat) * 12.9898f)) * 4999.0f) % 5]] = std::sin((beat - std::floor(beat)) * PI) * 0.7f;
        }
        Vec3 tints[TINT_COUNT];
        for (Vec3& v : tints) v = {1, 1, 1};
        tints[TINT_CLOTH] = dye[(n.i * 7 + look) % 8];
        r.skinned(mesh, bones, tints, 0.0f, 0.0f, face);

        if (p.act == PA_CANDLE) {   // il lumino in mano: chi ha una fiamma si ricorda ancora chi e
            const Skeleton k = Animator::gameSkeleton(rig, bones);
            const Vec3 hand = transformPoint({0, -0.05f, 0.03f}, k.handR);
            const float flicker = 1.0f + 0.2f * std::sin(g.time * 11.0f + seed) * std::sin(g.time * 6.7f + seed * 2.0f);
            r.draw(MESH_CYL, scaling({0.085f, 0.085f, 0.085f}) * translation(hand + Vec3(0, 0.035f, 0)), {0.75f, 0.10f, 0.06f}, Material(MAT_GLOSS));
            r.draw(MESH_CYL, scaling({0.045f, 0.075f, 0.045f}) * translation(hand + Vec3(0, 0.085f, 0)), {0.92f, 0.86f, 0.70f}, Material(MAT_BONE));
            drawFlame(r, hand + Vec3(0, 0.12f, 0), 0.07f, 0.15f * flicker, {3.3f, 1.4f, 0.25f}, g.time, hand.x * 0.7f);
            if (lights < 5 && n.d < 24.0f) r.light(hand + Vec3(0, 0.22f, 0), Vec3(1.5f, 0.85f, 0.32f) * flicker, 3.0f), lights++;
        }
    }
}
static void drawWorldObjects(Game& g, Renderer& r, const Camera& cam, int steps) {
    const World& w = g.world;
    const Material iron(MAT_METAL), gold(MAT_GOLD);

    // Luci fisse e fiamme (nei ricordi di giorno sono spente)
    for (size_t i = 0; g.memory != MEM_SPIRES && g.memory != MEM_MARKET && i < w.lights.size(); i++) {
        const StaticLight& l = w.lights[i];
        const float away = length(l.pos - cam.eye);
        if (away > 60.0f) continue;
        float flick = 0.85f + 0.1f * std::sin(g.time * 11.0f + i * 1.7f) + 0.07f * std::sin(g.time * 23.0f + i);
        r.light(l.pos, l.color * (flick * saturate((60.0f - away) / 8.0f)), l.radius);
        if (l.flame > 0) {
            Vec3 base = l.pos - Vec3(0, 0.42f, 0);
            r.glow(MESH_SPHERE, scaling({0.30f, 0.10f, 0.30f}) * translation(base + Vec3(0, 0.05f, 0)), {1.0f, 0.34f, 0.05f}, 2.6f * flick);
            drawFlame(r, base + Vec3(0, 0.02f, 0), 0.52f, 1.05f, {3.5f, 1.25f, 0.14f}, g.time, i * 0.317f, 1.0f, away < 35.0f ? 7 : 0, away < 35.0f);
        }
    }

    // Lanterne (nel 2019 non ce ne sono)
    for (size_t i = 0; !g.memory && i < w.lanterns.size(); i++) {
        Vec3 p = w.lanterns[i].pos;
        if (length(p - cam.eye) > 90.0f) continue;
        bool lit = (g.lanternMask & (1u << i)) != 0;
        r.draw(MESH_CYL, scaling({0.11f, 1.35f, 0.11f}) * translation(p + Vec3(0, 0.67f, 0)), kBlackIron, iron);
        r.draw(MESH_CYL, scaling({0.55f, 0.12f, 0.55f}) * translation(p + Vec3(0, 0.06f, 0)), kBlackIron, iron);
        r.draw(MESH_CYL, scaling({0.20f, 0.09f, 0.20f}) * translation(p + Vec3(0, 0.34f, 0)), kBronze, gold);
        r.draw(MESH_BOX, scaling({0.36f, 0.05f, 0.36f}) * translation(p + Vec3(0, 1.36f, 0)), kBronze, gold);
        r.draw(MESH_CONE, scaling({0.52f, 0.24f, 0.52f}) * translation(p + Vec3(0, 1.93f, 0)), kBronze, gold);
        r.draw(MESH_SPHERE, scaling({0.09f, 0.12f, 0.09f}) * translation(p + Vec3(0, 2.08f, 0)), kBronze, gold);
        for (float x : {-0.15f, 0.15f})
            for (float z : {-0.15f, 0.15f})
                r.draw(MESH_BOX, scaling({0.03f, 0.45f, 0.03f}) * translation(p + Vec3(x, 1.60f, z)), kBlackIron, iron);
        Vec3 flame = p + Vec3(0, 1.58f, 0);
        float pulse = 1.0f + 0.12f * std::sin(g.time * 4.0f + (float)i);
        Vec3 color = lit ? Vec3(1.0f, 0.68f, 0.28f) : Vec3(0.55f, 0.20f, 0.08f);
        r.glow(MESH_SPHERE, scaling(Vec3(0.085f, 0.11f, 0.085f) * pulse) * translation(flame - Vec3(0, 0.07f, 0)), color, lit ? 5.0f : 1.5f);
        drawFlame(r, p + Vec3(0, 1.39f, 0), lit ? 0.24f : 0.13f, lit ? 0.48f : 0.22f, lit ? Vec3(3.4f, 1.55f, 0.30f) : Vec3(1.5f, 0.40f, 0.12f),
                  g.time, i * 0.53f, 1.0f, lit ? 3 : 0);
        r.particle(flame, (lit ? 1.5f : 0.6f) * pulse, color, lit ? 0.34f : 0.16f, true);
        r.light(flame, color * (lit ? 2.8f : 0.7f), lit ? 10.0f : 4.0f);
    }

    // Barili, giare e le loro schegge
    const Vec3 clay(0.62f, 0.36f, 0.24f);
    for (size_t i = 0; !g.memory && i < w.props.size() && i < g.broken.size(); i++) {
        const Prop& prop = w.props[i];
        if (g.broken[i] || length(prop.pos - cam.eye) > 70.0f) continue;
        const Vec3 p = prop.pos;
        const float turn = (float)i * 1.3f;
        if (prop.type == 0) {
            r.draw(MESH_BARREL, scaling({0.72f, 1.0f, 0.72f}) * rotY(turn) * translation(p + Vec3(0, 0.49f, 0)), kWoodTint, Material(MAT_WOOD));
            for (float y : {0.16f, 0.82f})
                r.draw(MESH_CYL, scaling({0.685f, 0.055f, 0.685f}) * translation(p + Vec3(0, y, 0)), kBlackIron, iron);
        } else {
            r.draw(MESH_SPHERE, scaling({0.64f, 0.74f, 0.64f}) * translation(p + Vec3(0, 0.40f, 0)), clay, Material(MAT_BONE));
            r.draw(MESH_CYL, scaling({0.30f, 0.06f, 0.30f}) * translation(p + Vec3(0, 0.03f, 0)), clay, Material(MAT_BONE));
            r.draw(MESH_CYL, scaling({0.24f, 0.24f, 0.24f}) * translation(p + Vec3(0, 0.82f, 0)), clay, Material(MAT_BONE));
            r.draw(MESH_CYL, scaling({0.38f, 0.055f, 0.38f}) * translation(p + Vec3(0, 0.96f, 0)), clay, Material(MAT_BONE));
        }
    }
    for (const Debris& d : g.debris) {
        if (length(d.pos - cam.eye) > 60.0f) continue;
        const Vec3 size = d.size * minf(1.0f, d.life);
        r.draw(MESH_BOX, scaling(size) * rotX(d.rot.x) * rotZ(d.rot.z) * rotY(d.rot.y) * translation(d.pos), d.type == 0 ? kWoodTint : clay,
               Material(d.type == 0 ? MAT_WOOD : MAT_BONE));
    }

    // Muri di nebbia
    static const Vec3 veilColor[kArenas] = {{0.80f, 0.74f, 0.55f}, {0.45f, 0.65f, 0.90f}, {0.90f, 0.62f, 0.25f}, {0.80f, 0.28f, 0.22f},
                                             {0.52f, 0.40f, 0.90f}};
    for (const FogWall& f : w.fog) {
        int arena = -1;
        for (int k = 0; k < kArenas; k++)
            if (w.arenas[k].group == f.group) arena = k;
        // Gli altri ponti, finche sono chiusi; le arene durante lo scontro. I capi del Ponte di Mezzo si vedono anche prima.
        const bool on = f.group >= 0 && w.groupOn[f.group];
        const bool waiting = arena == 0 && !g.bossDead[0];
        if (g.memory || (!on && !waiting)) continue;
        const P2 mid = (f.a + f.b) * 0.5f, along = f.b - f.a;
        if (len2(mid - P2(cam.eye)) > 110.0f) continue;
        const P2 n = norm2({along.z, -along.x});
        // Se la nebbia sta fra la camera e il Vegliante diventa quasi trasparente.
        const float camSide = dot2(P2(cam.eye) - mid, n), playerSide = dot2(P2(g.player().pos) - mid, n);
        const float seeThrough = camSide * playerSide < 0 ? 0.07f : clampf(std::fabs(camSide) / 3.0f, 0.15f, 1.0f);
        const float alpha = arena >= 0 && g.activeBoss == arena ? 0.75f : 0.5f;
        r.veil(scaling({len2(along) + 0.05f, 7.0f, 0.4f}) * rotY(std::atan2(-along.z, along.x)) * translation({mid.x, 3.5f, mid.z}),
               veilColor[arena < 0 ? 0 : arena], alpha * seeThrough);
    }
    // Stendardi appesi alle aste
    g.cosmetics.banners.resize(w.banners.size());
    for (size_t i = 0; i < w.banners.size(); i++) {
        const Banner& b = w.banners[i];
        if (length(b.top - cam.eye) > 70.0f) continue;
        Cloth& cloth = g.cosmetics.banners[i];
        if (cloth.p.empty()) cloth.init(7, 12, 1.15f, 1.15f, 2.4f);
        Vec3 side = yawRight(b.yaw) * 0.575f, face = yawDir(b.yaw);
        Vec3 wind = face * (-1.6f - 1.2f * std::sin(g.time * 0.9f + b.top.z)) + side * (1.0f * std::sin(g.time * 1.3f + b.top.x));
        for (int n = 0; n < steps; n++) cloth.step(b.top - side, b.top + side, -face, wind, nullptr, 0, nullptr, 0.0f);
        static MeshData mesh;
        mesh.v.clear();
        mesh.i.clear();
        // Sul ponte i colori delle due parti.
        cloth.build(mesh, i % 2 ? Vec3(0.08f, 0.14f, 0.52f) : Vec3(0.55f, 0.08f, 0.07f), MAT_CLOTH);
        r.dynamicMesh(mesh);
    }

    // Echi perduti
    if (g.dropActive && g.mode != M_TITLE && !g.memory) {
        Vec3 p = g.dropPos + Vec3(0, 0.55f + 0.1f * std::sin(g.time * 3.0f), 0);
        r.glow(MESH_SPHERE, scaling({0.32f, 0.32f, 0.32f}) * translation(p), {0.45f, 0.9f, 1.0f}, 5.0f);
        r.particle(p, 1.7f, {0.35f, 0.8f, 1.0f}, 0.5f, true);
        for (int j = 0; j < 8; j++) {
            float u = std::fmod(g.time * 0.6f + j * 0.125f, 1.0f);
            r.particle(p + Vec3(std::sin(j * 2.1f + g.time) * 0.4f, u * 1.4f - 0.3f, std::cos(j * 2.1f + g.time) * 0.4f), 0.14f,
                       {0.5f, 0.95f, 1.0f}, 1.0f - u, true);
        }
        r.light(p, {0.7f, 1.8f, 2.4f}, 6.0f);
    }

    // Proiettili
    for (const Projectile& s : g.projectiles) {
        if (s.style == 1) {
            // Rintocco: una mezzaluna di luce, convessa nel verso di marcia.
            const float yaw = yawOf(s.vel);
            const Vec3 ahead = yawDir(yaw), side = yawRight(yaw);
            for (int i = -7; i <= 7; i++) {
                const float u = i / 7.0f, taper = 1.0f - u * u * 0.8f;
                const Vec3 at = s.pos + side * (u * s.radius * 1.35f) - ahead * (u * u * 0.9f) + Vec3(0, u * 0.28f, 0);
                r.glow(MESH_SPHERE, scaling({0.52f, 0.17f * taper, 0.24f * taper}) * rotY(yaw + u * 0.9f) * translation(at), s.color,
                       2.2f * taper);
                r.particle(at - ahead * 0.35f, 0.55f * taper, s.color, 0.28f * taper, true);
            }
        } else if (s.style == 2) {
            // Freccia di Kinzica: asta di luce lungo la traiettoria.
            const Vec3 dir = normalize(s.vel);
            for (int i = 0; i < 9; i++) {
                const Vec3 at = s.pos - dir * (i * 0.16f);
                r.glow(MESH_SPHERE, scaling(Vec3(1, 1, 1) * (0.13f - i * 0.010f)) * translation(at), s.color, 3.5f);
                if (i % 2 == 0) r.particle(at, 0.25f, s.color, 0.3f, true);
            }
        } else if (s.wave) {
            r.glow(MESH_SPHERE, scaling({s.radius * 2.2f, 0.8f, 0.3f}) * rotY(yawOf(s.vel)) * translation(s.pos), s.color, 1.3f);
        } else {
            r.glow(MESH_SPHERE, scaling(Vec3(1, 1, 1) * (s.radius * 2.0f)) * translation(s.pos), s.color, 3.0f);
            r.glow(MESH_SPHERE, scaling(Vec3(1, 1, 1) * (s.radius * 0.9f)) * translation(s.pos), {1, 1, 1}, 4.0f);
            Sprite star;
            star.shape = FX_FLASH;
            star.pos = s.pos - normalize(s.vel) * 0.1f;
            star.width = star.height = s.radius * 6.5f * (1.0f + 0.15f * std::sin(g.time * 27.0f));
            star.color = s.color * 2.4f;
            star.alpha = 0.85f;
            star.rot = g.time * 7.0f;
            star.seed = std::floor(g.time * 14.0f) * 0.137f;
            r.sprite(star);
        }
        r.light(s.pos, s.color * 2.2f, 5.0f);
    }
    // Aree di pericolo
    for (const Hazard& h : g.hazards) {
        float dia = h.radius * 2.0f;
        Vec3 at = h.pos + Vec3(0, 0.07f, 0);
        if (!h.done) {
            float u = h.delay > 0 ? saturate(h.age / h.delay) : 1.0f;
            r.glow(MESH_RING, scaling({dia, 1, dia}) * translation(at), h.color, 2.0f);
            r.glow(MESH_DISC, scaling({dia * u, 1, dia * u}) * translation(at + Vec3(0, 0.01f, 0)), h.color, 0.5f);
        } else {
            float fade = saturate(1.0f - (h.age - h.delay) / 0.35f);
            r.glow(MESH_CONE, scaling({dia * 0.8f, 1.3f * fade + 0.2f, dia * 0.8f}) * translation(at + Vec3(0, 0.65f * fade, 0)), h.color, 0.45f * fade);
            r.light(at + Vec3(0, 1.0f, 0), h.color * (2.2f * fade), h.radius * 3.0f);
            const bool dust = h.owner == 0 || (h.color.x > 0.74f && h.color.x < 0.86f && h.color.y > 0.55f);   // urti di terra, non magie
            const int tongues = dust ? 0 : (int)minf(28.0f, 3.0f + h.radius * 5.0f);
            for (int k = 0; k < tongues; k++) {
                const float a = k * 2.39996f, d = h.radius * 0.85f * std::sqrt((k + 0.5f) / tongues);
                drawFlame(r, at + Vec3(std::cos(a) * d, 0, std::sin(a) * d), 0.55f, (1.0f + 1.1f * hashF(k + 3)) * (0.35f + 0.65f * fade),
                          h.color * 2.3f, g.time * 1.4f, k * 0.137f, fade);
            }
        }
    }
    for (const ShockRing& s : g.rings) {
        if (s.r <= 0) continue;
        float dia = s.r * 2.0f;
        float fade = saturate((s.maxR - s.r) / 2.5f);
        r.glow(MESH_RING, scaling({dia, 1, dia}) * translation(s.pos + Vec3(0, 0.14f, 0)), s.color, 2.4f * fade);
        const bool dust = s.color.x > 0.74f && s.color.x < 0.86f && s.color.y > 0.55f;
        const int n = (int)minf(dust ? 46.0f : 80.0f, s.r * (dust ? 6.0f : 9.0f));
        for (int i = 0; i < n; i++) {
            const float ang = TAU * i / n;
            const Vec3 p = s.pos + Vec3(std::sin(ang) * s.r, 0.05f, std::cos(ang) * s.r);
            if (!dust) {
                drawFlame(r, p, 0.42f, (0.55f + 0.35f * hashF(i + 11)) * fade, s.color * 2.3f, g.time * 1.6f, i * 0.173f, fade);
                continue;
            }
            Sprite puff;
            puff.shape = FX_PUFF;
            puff.pos = p + Vec3(0, 0.18f, 0);
            puff.width = puff.height = 0.45f + 0.22f * hashF(i + 5);
            puff.color = {0.60f, 0.52f, 0.40f};
            puff.alpha = 0.60f * fade;
            puff.seed = hashF(i + 17);
            puff.age = 0.25f;
            r.sprite(puff);
        }
    }

    drawTower(g, r);
    drawStatues(g, r, cam);
    drawStoryThings(g, r, cam);
}

}  // namespace

// Chi pronuncia la battuta mostrata (nessuno se narrata, via radio o non presente).
bool speakerIs(const char* who, int kind_, int index) {
    static const struct {
        const char* name;
        Kind kind;
    } names[] = {{"Nina", K_NINA},   {"Galileo", K_GALILEO}, {"Kinzica", K_KINZICA}, {"Il Conte", K_CONTE},  {"Il Conte", K_UGOLINO},
                 {"Ada", K_ADA},     {"Tommaso", K_TOMMASO}, {"Bruno", K_BRUNO},     {"Rosa", K_ROSA},       {"Ghelardi", K_GHELARDI}};
    if (std::strcmp(who, "Elia") == 0) return index == 0;
    for (const auto& n : names)
        if (std::strcmp(who, n.name) == 0 && kind_ == n.kind) return true;
    return false;
}


void loadCharacters(Renderer& r, const std::wstring& assetDir, const std::function<void(float)>& progress) {
    int dressed = 0;
    // La barra avanza a ogni personaggio pronto.
    auto upload = [&](const SkinnedMesh& mesh) {
        const int id = r.addSkinned(mesh);
        if (progress) progress(minf(1.0f, ++dressed / 38.0f));
        return id;
    };
    const ULONGLONG start = GetTickCount64();
    loadGait(assetDir);
    gAnimator.load(assetDir);
    CharacterLib lib;
    if (!lib.load(assetDir)) return;
    Mat4 rest[kBones];
    skeletonBones(buildSkeleton({0, 0, 0}, 0, 1.0f, Pose{}), rest);
    for (int i = 0; i < kBones; i++) gSculpted.restInverse[i] = inverse(rest[i]);
    const Vec3 headRest = transformPoint({0, 0, 0}, rest[2]);
    // Occhi: dove stanno rispetto all'osso della testa, e se brillano.
    auto eyes = [&](Kind kind, const Vec3& colour = Vec3(), float intensity = 0) {
        Vec3 right, left;
        if (!lib.eyes(buildOf(kind), right, left, shapeOf(kind))) return;
        gSculpted.eyeR[kind] = right - headRest;
        gSculpted.eyeL[kind] = left - headRest;
        gSculpted.eyeColour[kind] = colour;
        gSculpted.eyeGlow[kind] = intensity;
    };
    const Vec3 amber(0.9f, 0.72f, 0.30f);

    const wchar_t* young = L"young_caucasian_male\\young_lightskinned_male_diffuse.png";
    const wchar_t* middle = L"middleage_caucasian_male\\middleage_lightskinned_male_diffuse.png";
    const wchar_t* old = L"old_caucasian_male\\old_lightskinned_male_diffuse.png";
    const wchar_t* female = L"young_caucasian_female\\young_lightskinned_female_diffuse.png";

    // ---- Armature.
    auto armour = [&](Kind kind, ArmorStyle style) {
        style.build = buildOf(kind);
        style.face = shapeOf(kind);
        eyes(kind);
        return lib.knight(kindDef(kind).look, style);
    };
    auto prop = [&](SkinnedMesh& m, Kind kind, Gear what, const Vec3& colour, const Vec3& accent = Vec3(), std::vector<Tip>* tips = nullptr) {
        CharacterLib::append(m, lib.prop(what, buildOf(kind), shapeOf(kind), colour, accent, tips));
    };
    // Capi indossati senza il corpo sotto (maglia sotto le piastre, elmo).
    auto outfit = [&](SkinnedMesh& m, Kind kind, std::vector<Worn> wear) {
        PersonSpec w;
        w.build = buildOf(kind);
        w.face = shapeOf(kind);
        w.skinParts = SKIN_NONE;
        if (!wear.empty()) wear.front().squeeze = 0.13f;   // il primo e la maglia: sta sotto la corazza
        w.wear = wear;
        CharacterLib::append(m, lib.person(w));
    };
    const wchar_t* tunic = L"rehmanpolanski_viking_tunic";
    const Vec3 brass(0.95f, 0.70f, 0.28f), iron(0.30f, 0.29f, 0.30f), crimson(0.72f, 0.04f, 0.03f);
    {   // Elia sotto l'armatura: sotto la celata c'e il suo viso. Croce di Pisa sul petto e maglia di ferro.
        ArmorStyle style;
        style.emblem = 3;
        style.mail = false;
        SkinnedMesh m = armour(K_PLAYER, style);
        outfit(m, K_PLAYER, {{tunic, {1.5f, 1.55f, 1.7f}}});
        prop(m, K_PLAYER, PROP_PLUME, {1.30f, 1.28f, 1.20f}, {0.05f, 0.42f, 0.48f});
        PersonSpec head;
        head.build = buildOf(K_PLAYER);
        head.face = shapeOf(K_PLAYER);
        head.skin = young;
        head.skinParts = SKIN_HEAD;
        head.brows = L"eyebrow001";
        head.eyes = L"brown_eye";
        head.lashes = L"eyelashes01";
        head.hairTint = {0.55f, 0.40f, 0.28f};
        CharacterLib::append(m, lib.person(head));
        gSculpted.add(K_PLAYER, upload(m));
    }
    // Un viso scoperto per chi porta un elmo aperto.
    auto soldier = [&](SkinnedMesh& m, Kind kind, const Vec3& skinTint, float beard, const Vec3& beardColour) {
        PersonSpec head;
        head.build = buildOf(kind);
        head.face = shapeOf(kind);
        head.skin = middle;
        head.skinTint = skinTint;
        head.skinPale = 0.6f;
        head.grime = 0.4f;
        head.skinParts = SKIN_HEAD;
        head.brows = L"eyebrow009";
        head.eyes = L"grey_eye";
        head.lashes = L"eyelashes01";
        head.hairTint = beardColour * 2.0f;
        CharacterLib::append(m, lib.person(head));
        CharacterLib::append(m, lib.beard(buildOf(kind), beardColour, beard, shapeOf(kind)));
    };
    {   // Il Cavaliere di Santo Stefano: morione, pennacchio e sopravveste bianca con la croce rossa.
        ArmorStyle style;
        style.helmet = false;
        style.emblem = 1;
        style.mail = false;
        SkinnedMesh m = armour(K_KNIGHT, style);
        soldier(m, K_KNIGHT, {0.72f, 0.66f, 0.60f}, 0.050f, {0.10f, 0.07f, 0.05f});
        outfit(m, K_KNIGHT, {{tunic, {1.6f, 0.40f, 0.35f}}});
        prop(m, K_KNIGHT, PROP_MORION, {0.66f, 0.68f, 0.74f}, crimson);
        gSculpted.add(K_KNIGHT, upload(m));
        eyes(K_KNIGHT, {1.0f, 0.55f, 0.20f}, 1.4f);
    }
    {   // Il Campione del Ponte: elmo cornuto, uno spallaccio enorme e il targone sulla schiena.
        ArmorStyle style;
        style.helmet = false;
        style.emblem = 2;
        style.mail = false;
        style.bigPauldron = 1.55f;
        SkinnedMesh m = armour(K_CAMPIONE, style);
        soldier(m, K_CAMPIONE, {0.62f, 0.62f, 0.56f}, 0.16f, {0.34f, 0.31f, 0.27f});
        Worn helm{L"culturalibre_warrior_helmet_02", {0.55f, 0.57f, 0.62f}};
        helm.metal = MAT_STEEL;
        helm.outer = {0.86f, 0.76f, 0.56f};
        outfit(m, K_CAMPIONE, {{tunic, {0.9f, 0.75f, 0.60f}}, helm});
        prop(m, K_CAMPIONE, PROP_TARGE, {0.55f, 0.07f, 0.05f}, {0.07f, 0.17f, 0.55f});
        gSculpted.add(K_CAMPIONE, upload(m));
        eyes(K_CAMPIONE, {1.0f, 0.45f, 0.15f}, 2.0f);
    }
    {   // Il Pendente: l'armatura di Elia annerita, l'orologio fermo alle 21:17 e le catene.
        SkinnedMesh m = armour(K_PENDENTE, ArmorStyle());
        outfit(m, K_PENDENTE, {{tunic, {0.55f, 0.60f, 0.75f}}});
        prop(m, K_PENDENTE, PROP_CLOCK, brass, {0.04f, 0.035f, 0.03f});
        prop(m, K_PENDENTE, PROP_CHAINS, iron);
        gSculpted.add(K_PENDENTE, upload(m));
    }
    {   // Il Capitano di Mezzogiorno: cimiero alto di crini e lo stendardo sulla schiena.
        ArmorStyle style;
        style.emblem = 2;
        style.comb = false;
        style.mail = false;
        SkinnedMesh m = armour(K_CAPITANO, style);
        outfit(m, K_CAPITANO, {{tunic, {1.7f, 0.45f, 0.35f}}});
        prop(m, K_CAPITANO, PROP_CREST, {0.82f, 0.05f, 0.03f});
        prop(m, K_CAPITANO, PROP_BANNER, {0.66f, 0.04f, 0.03f});
        gSculpted.add(K_CAPITANO, upload(m));
    }
    {   // Il Colosso: una statua caduta, con un'ala sola, un capitello per spallaccio e il drappo.
        const Look& L = kindDef(K_BRUTE).look;
        const Vec3 stone = L.armor * 1.25f;
        SkinnedMesh m = lib.statue(L);
        SkinnedMesh beard = lib.beard(buildOf(K_BRUTE), stone, 0.14f, shapeOf(K_BRUTE));
        for (SkinVertex& v : beard.v) v.mat = (v.mat & ~0xFFu) | (uint32_t)MAT_MARBLE;
        CharacterLib::append(m, beard);
        prop(m, K_BRUTE, PROP_CURLS, stone);
        prop(m, K_BRUTE, PROP_WINGS, stone * 1.05f);
        prop(m, K_BRUTE, PROP_RUINS, stone * 0.95f);
        prop(m, K_BRUTE, PROP_DRAPE, L.cloth * 1.05f);
        gSculpted.add(K_BRUTE, upload(m));
    }
    eyes(K_BRUTE, {1.0f, 0.45f, 0.15f}, 3.0f);

    // Kinzica Scordata: l'armatura senza elmo, con la sua testa.
    {
        ArmorStyle style;
        style.helmet = false;
        SkinnedMesh m = armour(K_KINZICA_LOST, style);
        PersonSpec s;
        s.build = buildOf(K_KINZICA_LOST);
        s.face = shapeOf(K_KINZICA_LOST);
        s.skin = female;
        s.skinParts = SKIN_HEAD;
        s.skinTint = {0.72f, 0.76f, 0.70f};
        s.skinPale = 0.75f;
        s.hair = L"long01";
        s.hairTint = {0.55f, 0.32f, 0.18f};
        s.brows = L"eyebrow005";
        s.eyes = L"grey_eye";
        s.lashes = L"eyelashes01";
        CharacterLib::append(m, lib.person(s));
        CharacterLib::append(m, lib.hood(buildOf(K_KINZICA_LOST), kindDef(K_KINZICA_LOST).look.cloth, shapeOf(K_KINZICA_LOST)));
        prop(m, K_KINZICA_LOST, PROP_RAGS, {0.20f, 0.07f, 0.04f}, {1, 1, 1});
        gSculpted.add(K_KINZICA_LOST, upload(m));
        eyes(K_KINZICA_LOST, kindDef(K_KINZICA_LOST).look.trim, 2.0f);
    }

    // ---- Gli Scordati: gente qualunque, smagrita e ingrigita, ognuno con i suoi vestiti.
    PersonSpec s;
    s.build = buildOf(K_HOLLOW);
    s.face = shapeOf(K_HOLLOW);
    s.skin = middle;
    s.skinTint = {0.62f, 0.66f, 0.60f};
    s.skinPale = 0.85f;
    s.grime = 0.9f;
    s.hairTint = {0.45f, 0.42f, 0.36f};
    s.brows = L"eyebrow001";
    s.eyes = L"grey_eye";
    s.lashes = L"eyelashes01";
    const Vec3 rotten(0.17f, 0.13f, 0.09f);   // i calzoni sporchi, qualunque fossero
    auto faded = [](Worn w) {   // il colore se n'e andato con la memoria
        w.pale = 0.92f;
        return w;
    };
    {   // Il primo col cappuccio e la mantellina sfrangiata.
        s.wear = {faded({L"male_worksuit01", {0.62f, 0.56f, 0.50f}, rotten}), {L"shoes01", {0.5f, 0.45f, 0.4f}}};
        s.hair = nullptr;
        SkinnedMesh m = lib.person(s);
        CharacterLib::append(m, lib.hood(buildOf(K_HOLLOW), {0.17f, 0.12f, 0.08f}, shapeOf(K_HOLLOW)));
        prop(m, K_HOLLOW, PROP_RAGS, {0.19f, 0.15f, 0.11f});
        gSculpted.add(K_HOLLOW, upload(m));
    }
    {   // Il secondo coperto dei lumini della Luminara, colati addosso.
        s.wear = {faded({L"male_casualsuit03", {0.55f, 0.50f, 0.48f}, rotten}), {L"shoes02", {0.5f, 0.45f, 0.4f}}};
        s.hair = nullptr;
        SkinnedMesh m = lib.person(s);
        prop(m, K_HOLLOW, PROP_RAGS, {0.11f, 0.10f, 0.12f});
        gSculpted.flames.clear();
        prop(m, K_HOLLOW, PROP_CANDLES, Vec3(), Vec3(), &gSculpted.flames);
        gSculpted.add(K_HOLLOW, upload(m));
    }
    {   // Il terzo senza piu un volto: una maschera bianca.
        s.skin = young;
        s.wear = {faded({L"male_casualsuit05", {0.60f, 0.52f, 0.46f}, rotten}), {L"shoes04", {0.5f, 0.45f, 0.4f}}};
        s.hair = L"short01";
        SkinnedMesh m = lib.person(s);
        prop(m, K_HOLLOW, PROP_MASK, {1.55f, 1.50f, 1.38f});
        prop(m, K_HOLLOW, PROP_RAGS, {0.20f, 0.06f, 0.05f});
        gSculpted.add(K_HOLLOW, upload(m));
    }
    eyes(K_HOLLOW, amber, 2.2f);

    // ---- Vesti lunghe: la tonaca, poi testa, mani, scarpe ed eventuale barba.
    // habit: tinta della tonaca da monaco (nera = la veste liscia di prima); cowl: col cappuccio.
    auto robed = [&](Kind kind, PersonSpec spec, float beard, const Vec3& beardColour, const Vec3& habit = Vec3(), bool cowl = false,
                     const std::function<void(SkinnedMesh&)>& extra = nullptr) {
        spec.skinParts = SKIN_HEAD_HANDS;
        spec.wear = {{L"shoes01", {0.45f, 0.38f, 0.32f}}};
        const bool monkish = habit.x + habit.y + habit.z > 0;
        if (monkish) {
            Worn gown{L"donitz_monk_robe", habit};
            gown.skirt = true;
            spec.wear.push_back(gown);
            if (cowl) spec.wear.push_back({L"donitz_monk_robe_hood", habit});
        }
        SkinnedMesh m;
        if (!monkish) m = lib.robe(kindDef(kind).look, spec.build);
        CharacterLib::append(m, lib.person(spec));
        if (beard > 0) CharacterLib::append(m, lib.beard(spec.build, beardColour, beard, spec.face));
        if (extra) extra(m);
        gSculpted.add(kind, upload(m));
        eyes(kind);
    };
    {
        PersonSpec monk;   // il Campanaro Cavo
        monk.build = buildOf(K_MONK);
        monk.face = shapeOf(K_MONK);
        monk.skin = old;
        monk.skinTint = {0.55f, 0.68f, 0.62f};
        monk.skinPale = 0.9f;
        monk.eyes = L"grey_eye";
        monk.lashes = L"eyelashes01";
        robed(K_MONK, monk, 0, Vec3(), {0.13f, 0.17f, 0.15f}, true,
              [&](SkinnedMesh& m) { prop(m, K_MONK, PROP_BELL, {0.62f, 0.50f, 0.24f}, {0.30f, 0.19f, 0.10f}); });
        eyes(K_MONK, kindDef(K_MONK).look.trim, 3.0f);

        PersonSpec conte = monk;   // il Conte, consumato dalla fame
        conte.build = buildOf(K_CONTE);
        conte.face = shapeOf(K_CONTE);
        conte.skinTint = {0.70f, 0.64f, 0.60f};
        conte.brows = L"eyebrow009";
        conte.hairTint = {1.5f, 1.5f, 1.5f};
        conte.hairPale = 1.0f;
        robed(K_CONTE, conte, 0.22f, {0.62f, 0.60f, 0.56f}, {0.62f, 0.07f, 0.06f}, false, [&](SkinnedMesh& m) {
            prop(m, K_CONTE, PROP_IRON_CROWN, {0.34f, 0.30f, 0.28f});
            prop(m, K_CONTE, PROP_CHAINS, iron);
        });
        eyes(K_CONTE, kindDef(K_CONTE).look.trim, 3.5f);

        PersonSpec galileo;
        galileo.build = buildOf(K_GALILEO);
        galileo.face = shapeOf(K_GALILEO);
        galileo.skin = middle;
        galileo.hair = L"short04";
        galileo.hairTint = {0.70f, 0.48f, 0.32f};
        galileo.brows = L"eyebrow001";
        galileo.eyes = L"brown_eye";
        galileo.lashes = L"eyelashes01";
        robed(K_GALILEO, galileo, kindDef(K_GALILEO).look.beard, kindDef(K_GALILEO).look.hair, {0.085f, 0.072f, 0.11f}, false,
              [&](SkinnedMesh& m) { prop(m, K_GALILEO, PROP_RUFF, {1.05f, 1.02f, 0.96f}); });

        PersonSpec kinzica;
        kinzica.build = buildOf(K_KINZICA);
        kinzica.face = shapeOf(K_KINZICA);
        kinzica.skin = female;
        kinzica.skinTint = {0.80f, 0.63f, 0.52f};
        kinzica.hair = L"long01";
        kinzica.hairTint = {0.75f, 0.45f, 0.26f};
        kinzica.brows = L"eyebrow005";
        kinzica.eyes = L"grey_eye";
        kinzica.lashes = L"eyelashes01";
        robed(K_KINZICA, kinzica, 0, Vec3(), Vec3(), false, [&](SkinnedMesh& m) {
            prop(m, K_KINZICA, PROP_CAPELET, {0.90f, 0.82f, 0.62f}, {0.80f, 0.56f, 0.18f});
            prop(m, K_KINZICA, PROP_BRAID, {0.32f, 0.13f, 0.05f});
        });

        PersonSpec washer = kinzica;   // la Lavandaia: livida, con l'acqua negli occhi
        washer.face = shapeOf(K_LAVANDAIA);
        washer.skinTint = {0.52f, 0.64f, 0.72f};
        washer.skinPale = 0.95f;
        washer.hairTint = {0.42f, 0.50f, 0.58f};
        washer.brows = L"eyebrow006";
        robed(K_LAVANDAIA, washer, 0, Vec3(), Vec3(), false, [&](SkinnedMesh& m) {
            prop(m, K_LAVANDAIA, PROP_WASHING, Vec3());
            prop(m, K_LAVANDAIA, PROP_KERCHIEF, {0.88f, 0.90f, 0.92f});
        });
        eyes(K_LAVANDAIA, kindDef(K_LAVANDAIA).look.trim, 2.8f);

        PersonSpec ugolino;
        ugolino.build = buildOf(K_UGOLINO);
        ugolino.face = shapeOf(K_UGOLINO);
        ugolino.skin = old;
        ugolino.hair = L"short04";
        ugolino.hairTint = {1.7f, 1.7f, 1.7f};
        ugolino.hairPale = 1.0f;
        ugolino.brows = L"eyebrow009";
        ugolino.eyes = L"grey_eye";
        ugolino.lashes = L"eyelashes01";
        robed(K_UGOLINO, ugolino, kindDef(K_UGOLINO).look.beard, kindDef(K_UGOLINO).look.hair, {0.45f, 0.12f, 0.09f}, false,
              [&](SkinnedMesh& m) { prop(m, K_UGOLINO, PROP_FUR, {0.20f, 0.14f, 0.09f}, {0.34f, 0.26f, 0.17f}); });
    }

    // ---- La gente del laboratorio, com'era alle 21:16.
    PersonSpec elia;
    elia.build = buildOf(K_ELIA);
    elia.face = shapeOf(K_ELIA);
    elia.skin = young;
    elia.wear = {{L"male_elegantsuit01", {0.75f, 0.80f, 1.0f}}, {L"shoes04"}};
    elia.hair = L"short02";
    elia.brows = L"eyebrow001";
    elia.eyes = L"brown_eye";
    elia.lashes = L"eyelashes01";
    elia.hairTint = {0.55f, 0.40f, 0.28f};
    gSculpted.add(K_ELIA, upload(lib.person(elia)));
    eyes(K_ELIA);
    {
        PersonSpec ghelardi;
        ghelardi.build = buildOf(K_GHELARDI);
        ghelardi.face = shapeOf(K_GHELARDI);
        ghelardi.skin = female;
        ghelardi.skinTint = {0.93f, 0.82f, 0.74f};
        ghelardi.wear = {{L"female_elegantsuit01", {0.65f, 0.75f, 0.85f}}, {L"shoes04"}};
        ghelardi.hair = L"ponytail01";
        ghelardi.brows = L"eyebrow005";
        ghelardi.eyes = L"green_eye";
        ghelardi.lashes = L"eyelashes01";
        ghelardi.hairTint = {0.62f, 0.60f, 0.62f};
        ghelardi.hairPale = 0.15f;
        SkinnedMesh m = lib.person(ghelardi);
        CharacterLib::append(m, lib.coat(buildOf(K_GHELARDI), {1.55f, 1.58f, 1.60f}));
        gSculpted.add(K_GHELARDI, upload(m));
        eyes(K_GHELARDI);
    }

    // ---- I ricordi del 2019 e la gente che si incontra.
    {
        PersonSpec nina;   // otto anni, il vestito giallo della Luminara
        nina.build = buildOf(K_NINA);
        nina.face = shapeOf(K_NINA);
        nina.skin = female;
        nina.skinTint = {0.98f, 0.90f, 0.84f};
        nina.wear = {{L"shoes04", {1.3f, 0.35f, 0.30f}}};
        nina.hair = L"long01";
        nina.hairTint = {0.62f, 0.40f, 0.24f};
        nina.brows = L"eyebrow006";
        nina.eyes = L"brown_eye";
        nina.lashes = L"eyelashes01";
        SkinnedMesh m = lib.person(nina);
        CharacterLib::append(m, lib.dress(buildOf(K_NINA), kindDef(K_NINA).look.cloth, {0.95f, 0.93f, 0.86f}));
        gSculpted.add(K_NINA, upload(m));
        eyes(K_NINA);

        PersonSpec boy;   // Elia a quindici anni
        boy.build = buildOf(K_ELIA_BOY);
        boy.face = shapeOf(K_ELIA_BOY);
        boy.skin = young;
        boy.wear = {{L"male_casualsuit05", {0.70f, 0.85f, 1.15f}}, {L"shoes04"}};
        boy.hair = L"short01";
        boy.hairTint = {0.55f, 0.40f, 0.28f};
        boy.brows = L"eyebrow001";
        boy.eyes = L"brown_eye";
        boy.lashes = L"eyelashes01";
        gSculpted.add(K_ELIA_BOY, upload(lib.person(boy)));
        eyes(K_ELIA_BOY);

        PersonSpec bruno;   // il lumaio
        bruno.build = buildOf(K_BRUNO);
        bruno.face = shapeOf(K_BRUNO);
        bruno.skin = old;
        bruno.wear = {{L"male_worksuit01", {0.80f, 0.72f, 0.60f}}, {L"shoes01", {0.5f, 0.4f, 0.3f}}};
        bruno.hair = L"short04";
        bruno.hairTint = {2.8f, 2.8f, 2.8f};
        bruno.hairPale = 1.0f;
        bruno.brows = L"eyebrow009";
        bruno.eyes = L"grey_eye";
        bruno.lashes = L"eyelashes01";
        SkinnedMesh bm = lib.person(bruno);
        CharacterLib::append(bm, lib.coat(buildOf(K_BRUNO), {0.17f, 0.20f, 0.10f}, 0.84f, 0.044f));   // la giacca da lavoro
        CharacterLib::append(bm, lib.beard(buildOf(K_BRUNO), {0.62f, 0.61f, 0.58f}, 0.012f, bruno.face));
        prop(bm, K_BRUNO, PROP_CAP, {0.17f, 0.13f, 0.09f});
        gSculpted.add(K_BRUNO, upload(bm));
        eyes(K_BRUNO);

        PersonSpec ada;   // la fornaia
        ada.build = buildOf(K_ADA);
        ada.face = shapeOf(K_ADA);
        ada.skin = female;
        ada.skinTint = {0.92f, 0.80f, 0.70f};
        ada.wear = {{L"female_elegantsuit01", {1.10f, 0.55f, 0.45f}}, {L"shoes02", {0.5f, 0.4f, 0.3f}}};
        ada.hair = L"ponytail01";
        ada.hairTint = {0.70f, 0.48f, 0.34f};
        ada.brows = L"eyebrow006";
        ada.eyes = L"brown_eye";
        ada.lashes = L"eyelashes01";
        SkinnedMesh am = lib.person(ada);
        CharacterLib::append(am, lib.apron(buildOf(K_ADA), {0.82f, 0.80f, 0.74f}));
        prop(am, K_ADA, PROP_KERCHIEF, {0.14f, 0.24f, 0.40f});
        gSculpted.add(K_ADA, upload(am));
        eyes(K_ADA);

        PersonSpec tommaso;   // suo figlio
        tommaso.build = buildOf(K_TOMMASO);
        tommaso.face = shapeOf(K_TOMMASO);
        tommaso.skin = young;
        tommaso.wear = {{L"male_casualsuit03", {0.40f, 1.45f, 0.55f}, {1.0f, 1.0f, 1.0f}}, {L"shoes04"}};   // la maglia verde che dice Ada
        tommaso.hair = L"short02";
        tommaso.hairTint = {0.75f, 0.50f, 0.30f};
        tommaso.brows = L"eyebrow001";
        tommaso.eyes = L"brown_eye";
        tommaso.lashes = L"eyelashes01";
        gSculpted.add(K_TOMMASO, upload(lib.person(tommaso)));
        eyes(K_TOMMASO);

        PersonSpec rosa;   // la moglie di Bruno, com'era nel 2019
        rosa.build = buildOf(K_ROSA);
        rosa.face = shapeOf(K_ROSA);
        rosa.skin = female;
        rosa.skinTint = {0.90f, 0.78f, 0.70f};
        rosa.wear = {{L"female_elegantsuit01", {0.60f, 0.80f, 1.15f}}, {L"shoes02", {0.5f, 0.4f, 0.3f}}};
        rosa.hair = L"long01";
        rosa.hairTint = {0.80f, 0.72f, 0.66f};
        rosa.hairPale = 1.0f;
        rosa.brows = L"eyebrow005";
        rosa.eyes = L"green_eye";
        rosa.lashes = L"eyelashes01";
        SkinnedMesh rm = lib.person(rosa);
        prop(rm, K_ROSA, PROP_SHAWL, {0.78f, 0.47f, 0.12f}, {0.50f, 0.20f, 0.08f});
        gSculpted.add(K_ROSA, upload(rm));
        eyes(K_ROSA);

        // La gente della Luminara (la tabella kFolk in cima al file).
        for (const FolkLook& f : kFolk) {
            PersonSpec one;
            one.build = f.build;
            one.face = f.face;
            one.skin = f.skin;
            one.wear = {{f.suit, f.suitTint}, {f.shoes, f.shoeTint}};
            if (f.hat) one.wear.push_back({f.hat, {0.55f, 0.45f, 0.36f}});
            one.hair = f.hair;
            one.hairTint = f.hairTint;
            one.hairPale = f.grey;
            one.brows = f.brows;
            one.eyes = f.eyes;
            one.lashes = L"eyelashes01";
            gSculpted.add(K_CITIZEN, upload(lib.person(one)));
        }
        eyes(K_CITIZEN);    }
    {   // Cosimo I di marmo: l'armatura dell'Ordine, il mantello e la barba, tutto di una pietra.
        ArmorStyle style;
        style.build = BUILD_STRONG;
        style.face = SHAPE_GHELARDI;
        style.helmet = false;
        style.mail = false;
        style.comb = false;
        style.emblem = 1;
        const Look& look = kindDef(K_KNIGHT).look;
        SkinnedMesh m = lib.knight(look, style);
        PersonSpec head;
        head.build = BUILD_STRONG;
        head.face = SHAPE_GHELARDI;
        head.skin = middle;
        head.skinParts = SKIN_HEAD;
        head.eyes = L"brown_eye";
        CharacterLib::append(m, lib.person(head));
        CharacterLib::append(m, lib.beard(BUILD_STRONG, {1, 1, 1}, 0.09f, SHAPE_GHELARDI));
        for (Gear what : {PROP_CURLS, PROP_DRAPE, PROP_RUFF}) CharacterLib::append(m, lib.prop(what, BUILD_STRONG, SHAPE_GHELARDI, {1, 1, 1}));
        const uint32_t marble = packColor({0.90f, 0.88f, 0.82f});
        for (SkinVertex& v : m.v) {
            v.mat = (v.mat & ~0xFFu) | (uint32_t)MAT_MARBLE;
            v.c = marble;
        }
        m.parts.clear();   // niente texture: solo il marmo
        gSculpted.statue = upload(m);
    }
    fitRigs(lib);
    logf("Personaggi scolpiti pronti in %.2f s", (GetTickCount64() - start) / 1000.0);
}

bool loadMotion(const std::wstring& assetDir) {
    if (!gAnimator.ready && !gAnimator.load(assetDir)) return false;
    CharacterLib lib;
    if (!lib.load(assetDir)) return false;
    fitRigs(lib);
    return true;
}

// Il corpo di un attore come verrebbe disegnato, senza scheda video (per le prove).
static bool probeBody(const Actor& a, float time, AnimState& state, Skeleton& skeleton, Mat4 bones[kBones]) {
    const Rig& rig = gSculpted.rig[a.kind][0];
    if (!gAnimator.ready || !rig.bound) return false;
    const KindDef& d = kindDef(a.kind);
    PoseInput in;
    in.actor = &a;
    in.t = a.t;
    in.time = time;
    in.pose = evalPose(a, a.t, time);
    RigFrame frame;
    gAnimator.pose(in, rig, state, frame);
    Animator::matrices(rig, frame, scaling({d.scale, d.scale, d.scale}) * rotY(a.yaw + frame.yaw) * translation(a.pos), bones);
    skeleton = Animator::gameSkeleton(rig, bones);
    return true;
}

bool motionSample(const Actor& a, float time, AnimState& state, Vec3 joints[5]) {
    Skeleton k;
    Mat4 bones[kBones];
    if (!probeBody(a, time, state, k, bones)) return false;
    const Rig& rig = gSculpted.rig[a.kind][0];
    const int which[5] = {B_ROOT, B_HEAD, B_HANDR, B_BALLR, B_BALLL};
    for (int i = 0; i < 5; i++) joints[i] = transformPoint(rig.rest[which[i]], bones[which[i]]);
    return true;
}

float weaponDrift(const Actor& a, float time) {
    AnimState state;
    Skeleton k;
    Mat4 bones[kBones];
    if (!probeBody(a, time, state, k, bones)) return -1.0f;
    Vec3 base, tip;
    weaponSegment(a, a.t, time, base, tip);
    return length(transformPoint({0, 0, weaponLength(kindDef(a.kind).weapon)}, k.handR) - tip);
}
// Solo per le misure di costo: veste tutti con la mesh di uno Scordato o del Vegliante.
void forceClip(const char* name, float time) {
    gAnimator.forced = name;
    gAnimator.forcedTime = time;
}

void dressEveryoneForBenchmark() {
    const int hollow = gSculpted.mesh[K_HOLLOW][0], knight = gSculpted.mesh[K_PLAYER][0];
    for (int k = 0; k < K_COUNT; k++) {
        gSculpted.variants[k] = 1;
        gSculpted.mesh[k][0] = k == K_PLAYER ? knight : hollow;
        gSculpted.eyeGlow[k] = 0;
    }
}

void uploadWorld(Renderer& r, const World& w) {
    r.clearStatic();
    for (const StaticChunk& c : w.chunks) r.addStatic(c.mesh, c.mat, c.lod, c.cell);
    std::vector<int> ids;
    for (const ModuleDef& m : w.modules) ids.push_back(m.mesh.v.empty() ? -1 : r.addModule(m.mesh, m.range, m.shadow, m.minRange));
    for (const StaticCopy& c : w.copies)
        if (c.module >= 0 && c.module < (int)ids.size() && ids[c.module] >= 0)
            r.addStaticInstance(ids[c.module], c.world, c.tint, c.emissive, c.ax, c.az);
    r.setGrass(w.grass);
}

void drawFrame(Game& g, Renderer& r, float alpha, float dt) {
    g.screenW = r.width();
    g.screenH = r.height();
    if (g.mode != M_PLAY || g.hitstop > 0) alpha = 1.0f;   // simulazione ferma: niente interpolazione
    Camera cam = g.makeCamera(alpha, dt);
    g.cosmetics.heads.clear();   // si riempie disegnando
    bool titleLike = g.titleBackdrop();
    const Actor& p = g.player();
    Vec3 focus = titleLike ? g.world.lanterns[0].pos : lerp3(p.prevPos, p.pos, alpha);
    if (g.mode == M_ENDING) focus = g.world.bellPos - Vec3(14, 0, 22);
    if (g.mode == M_INTRO) focus = cam.target;
    const bool day = g.memory == MEM_SPIRES || g.memory == MEM_MARKET;
    Environment env = makeEnvironment(focus, g.dawn, g.time, g.story.count == CT_HUNGER && !titleLike, g.memory != MEM_NONE, g.memoryEvening, day);

    env.pusher = focus;
    r.begin(cam, env);
    // Passi delle simulazioni estetiche (ferme quando il gioco è in pausa).
    int steps = 0;
    bool frozen = g.mode == M_PAUSE || ((g.optionPage() || g.helpPage()) && g.returnMode == M_PAUSE);
    if (!frozen && g.hitstop <= 0) {
        g.cosmetics.accumulator = minf(g.cosmetics.accumulator + dt, 4 * kStep);
        for (; g.cosmetics.accumulator >= kStep; g.cosmetics.accumulator -= kStep) steps++;
    }
    g.cosmetics.capes.resize(g.actors.size());
    g.cosmetics.dolls.resize(g.actors.size());
    for (int i = 0; i < (int)g.actors.size(); i++) {
        const Actor& a = g.actors[i];
        if (i == 0 && g.mode == M_ENDING) continue;
        if (i == 0 && g.mode == M_INTRO && g.introShot < kIntroBlast) continue;   // Elia non ha ancora l'armatura
        // Prima dell'esplosione non c'e ancora nessun mostro.
        if (i > 0 && g.mode == M_INTRO && g.introShot <= kIntroBlast) continue;
        if (distXZ(a.pos, cam.eye) > 90.0f) continue;
        if (g.memory) {   // nel ricordo ci sei solo tu, a quindici anni
            if (i > 0) continue;
            Actor boy = a;
            boy.kind = K_ELIA_BOY;
            gHandPose = g.handsJoined() ? 1 : 0;
            // Con il naso all'aria; poi, troppo tardi, giu.
            if (g.memory == MEM_PROLOGUE && g.memoryBeat >= 4) gHeadPitch = -30.0f;
            if (g.fallTime > 0.3f) gHeadPitch = g.fallTime < 5.2f ? -34.0f * smooth01((g.fallTime - 0.3f) / 0.9f) : lerpf(-34.0f, 24.0f, smooth01((g.fallTime - 5.2f) / 0.6f));
            drawActor(g, r, boy, i, g.cosmetics.capes[i], g.cosmetics.dolls[i], alpha, steps);
            gHandPose = 0;
            gHeadPitch = 0;
            continue;
        }
        drawActor(g, r, a, i, g.cosmetics.capes[i], g.cosmetics.dolls[i], alpha, steps);
    }
    drawNpcs(g, r, cam, alpha, steps);
    drawCrowd(g, r, cam);
    drawWorldObjects(g, r, cam, steps);
    drawParticles(g, r, cam);
    drawTrails(g, r, alpha);
    drawFireflies(g, r, focus);
    drawReflections(g, r, cam);

    PostFx fx;
    fx.fade = saturate(g.fade);
    fx.damage = g.hurtFlash * 0.55f;
    if (g.mode == M_PLAY && p.alive() && p.hp < p.maxHp * 0.3f) fx.lowHp = 1.0f - p.hp / (p.maxHp * 0.3f);
    if (p.alive() && g.slowTime > 0) fx.saturation = 1.0f - 0.55f * saturate(g.slowTime / 0.3f);
    if (!p.alive() && g.mode != M_TITLE) {
        fx.saturation = 1.0f - 0.8f * saturate(g.deathTime / 1.5f);
        fx.fade = maxf(fx.fade, saturate((g.deathTime - 3.6f) / 1.3f));
    }
    r.render(fx);
    drawHud(g, r);
    r.flushUi();
}
