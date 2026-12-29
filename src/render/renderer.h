// Motore di rendering Direct3D 11: G-buffer e illuminazione differita PBR, materiali fotografici, cieli HDR con
// illuminazione ambientale, ombre a cascata, occlusione ambientale, riflessi in screen space, luce volumetrica,
// acqua nelle pozze, erba al vento, anti-aliasing temporale e post-processing.
#pragma once
#include <d3d11.h>
#include <functional>
#include <string>
#include <vector>
#include "fx.h"
#include "../core/math.h"

enum MeshId {
    MESH_BOX, MESH_CYL, MESH_LIMB, MESH_CONE, MESH_SPHERE, MESH_ROCK, MESH_RING, MESH_DISC,
    MESH_ROCK2, MESH_ROCK3,
    MESH_CHEST, MESH_PELVIS, MESH_HELM, MESH_PAULDRON, MESH_GAUNTLET, MESH_BOOT, MESH_SKIRT, MESH_BLADE,
    MESH_SHIELD, MESH_HOOD, MESH_HEAD, MESH_BARREL, MESH_ARCH,
    MESH_COUNT
};

enum MatId {
    MAT_PLAIN, MAT_SOIL, MAT_PATH, MAT_ROCK, MAT_RUIN, MAT_ABBEY_FLOOR, MAT_ABBEY_WALL, MAT_COURT_FLOOR,
    MAT_COURT_WALL, MAT_BARK, MAT_WOOD, MAT_METAL, MAT_CLOTH, MAT_LEATHER, MAT_CARPET, MAT_GOLD, MAT_SKIN, MAT_BONE,
    MAT_CLIFF, MAT_PLASTER, MAT_ROOF, MAT_MARBLE, MAT_STREET, MAT_ASPHALT, MAT_WATER, MAT_STEEL, MAT_GLOSS, MAT_WOOL, MAT_BRICK, MAT_WINDOW, MAT_LEAF, MAT_COUNT
};

struct Vertex {
    Vec3 p, n;
    uint32_t c;       // tinta/2 in RGB; in A il peso del secondo materiale
    Vec3 tp, tn;      // posizione e normale nello spazio della texture (metri)
    uint32_t mat;     // materiale | (secondo materiale << 8)
};
struct MeshData {
    std::vector<Vertex> v;
    std::vector<uint32_t> i;
};

uint32_t packColor(const Vec3& tint, float blend = 0.0f);
MeshData makeMesh(MeshId id);
// Parallelepipedo con spigoli smussati di raggio costante (in metri), centrato nell'origine.
MeshData roundedBox(const Vec3& size, float bevel);
// Aggiunge 'src' scalata e poi trasformata da 'rt' (rotazione + traslazione). Lo spazio texture è l'oggetto
// scalato più 'texOffset', salvo 'worldTex', che usa la posizione nel mondo.
void appendMesh(MeshData& dst, const MeshData& src, const Vec3& scale, const Mat4& rt, const Vec3& tint, int material,
                const Vec3& texOffset = Vec3(), bool worldTex = false);

// Mesh mossa da uno scheletro: ogni vertice segue fino a quattro ossa.
constexpr int kBones = 57;   // vedi game/rig.h: scheletro completo con colonna, piedi, dita e visiera
// Espressioni del viso: quante forme si possono miscelare (vedi game/characters.h).
constexpr int kFaceMorphs = 12;
// Tinte per personaggio: il vertice dice a quale appartiene (bit 8..15 di mat).
enum TintSlot { TINT_ARMOR, TINT_CLOTH, TINT_TRIM, TINT_SKIN, TINT_LEATHER, TINT_HAIR, TINT_COUNT };
struct SkinVertex {
    Vec3 p, n;                       // posa di riposo (anche spazio delle texture)
    uint32_t c, mat, bones, weights; // tinta/2, materiale e gruppo di tinta, 4 indici, 4 pesi (su 255)
    float u = 0, t = 0;              // coordinate della texture propria (solo le parti con texture)
};
// Un tratto di indici con la sua texture; senza texture usa i materiali procedurali.
struct SkinPart {
    uint32_t first = 0, count = 0;
    std::wstring texture, normal;    // percorsi dei file, vuoti se non ci sono
    bool cutout = false;             // il canale alfa ritaglia (capelli, sopracciglia)
    float threshold = 0.45f;         // sotto questa trasparenza il punto si scarta (piu bassa per peli sottili)
    float blur = 1.2f;               // quanto il cartone ammorbidisce la texture (poco sul viso, o i lineamenti spariscono)
    float rough = 0.8f;
    float pale = 0, grime = 0;       // pelle smorta e sporco che consuma (gli Scordati)
};
struct SkinnedMesh {
    std::vector<SkinVertex> v;
    std::vector<uint32_t> i;
    std::vector<SkinPart> parts;     // vuoto: tutta la mesh, senza texture
    // Spostamenti del viso: kFaceMorphs per vertice espressivo. I bit 16..31 di mat dicono quale (0 = nessuno).
    std::vector<Vec3> morphs;
};

struct Material {
    MatId id = MAT_PLAIN;
    float emissive = 0.0f;
    float rough = -1.0f;   // -1: dal materiale
    float metal = -1.0f;
    Material() = default;
    Material(MatId m, float emit = 0.0f, float r = -1.0f, float mt = -1.0f) : id(m), emissive(emit), rough(r), metal(mt) {}
};

struct Camera {
    Vec3 eye{0, 3, -6};
    Vec3 target{0, 1, 0};
    float fovY = 60.0f * DEG;
};

enum SkyId { SKY_MOOR, SKY_ABBEY, SKY_CITADEL, SKY_DAWN, SKY_COUNT };

struct Environment {
    Vec3 sunDir{0.4f, 0.5f, -0.6f};
    Vec3 sunColor{3.0f, 2.0f, 1.3f};
    Vec3 fogColor{0.25f, 0.17f, 0.16f};
    float fogDensity = 0.012f;
    int skyA = SKY_MOOR, skyB = SKY_MOOR;
    float skyBlend = 0;
    Vec3 skyTint{1, 1, 1};
    float ambient = 1.0f;
    float wetness = 0.0f;
    float shafts = 1.0f;
    Vec3 gradeGain{1, 1, 1};
    float gradeSat = 1.0f;
    float exposure = 1.0f;
    float time = 0;
    float night = 1.0f;        // quanto sono accese finestre e lampioni (0 di giorno)
    Vec3 pusher{0, -100, 0};   // chi piega l'erba passando
};

// Opzioni grafiche modificabili dal menu.
struct GraphicsSettings {
    int shadows = 2;        // 0 no, 1 basse, 2 alte, 3 ultra
    bool textures = true;   // materiali fotografici
    bool parallax = true;
    bool ssao = true;
    bool ssr = true;
    bool volumetric = true;
    bool taa = true;
    bool fxaa = true;       // usato quando il TAA è spento
    bool bloom = true;
    bool fog = true;
    int grass = 2;          // 0 no, 1 rada, 2 fitta
    bool vignette = true;
    bool dynamicLights = true;
    int renderScale = 100;  // percento
    bool vsync = true;
    bool fullscreen = true;
    bool sculpted = true;   // personaggi con corpo e armatura modellati
    bool motion = true;     // e con le animazioni registrate
    bool wear = true;       // usura: chiazze e sporco a terra, coppi vecchi, intonaci spenti
    bool rooms = true;      // interni finti dietro i vetri delle finestre
    bool foliage = true;    // chiome a foglie ritagliate invece che a rombi
    bool cartoon = true;    // stile a cartone: colori pieni, luce a fasce, contorni a inchiostro
};

struct PostFx {
    float fade = 0;       // 0 = immagine piena, 1 = nero
    float damage = 0;
    float lowHp = 0;
    float saturation = 1.0f;
};

struct UiVertex {
    float x, y, u, v;
    uint32_t c;
};

struct GrassBlade {
    Vec3 pos;
    float scale, yaw, tint;
};

struct GpuTiming {
    const char* name;
    float ms;
};

class Renderer {
public:
    // Fase 1: dispositivo, interfaccia e font (basta per la schermata di caricamento).
    bool init(HWND hwnd, int w, int h);
    // Fase 2: shader, mesh, texture e cieli. 'progress' viene chiamata fra un passo e l'altro.
    bool load(const std::wstring& assetDir, const std::wstring& cacheDir, const std::function<void(const char*, float)>& progress);
    void loadingFrame(const char* text, float amount);
    void shutdown();
    void resize(int w, int h);
    void applySettings(const GraphicsSettings& s);
    // Tiene in memoria tutte e due le serie di texture: serve a chi cambia stile a ogni foto.
    bool keepTextureSets = false;
    void resetHistory() { historyValid = false; }

    void clearStatic();
    // Geometria ferma. 'lod': 0 sempre, 1 solo da vicino, 2 solo da lontano; 'cell' e il rettangolo (x0, z0, x1, z1) che
    // decide fra vicino e lontano (cosi le due versioni di una cella non si sovrappongono mai).
    void addStatic(const MeshData& mesh, const Material& mat = Material(), int lod = 0, const float* cell = nullptr);
    // Pezzi ripetuti (finestre, persiane, alberi...): si registra la forma una volta e poi le copie.
    int addModule(const MeshData& mesh, float range, bool castsShadow = true, float minRange = 0.0f);
    // 'anchorX/Z': centro della cella a cui la copia appartiene (decide a che distanza si vede).
    void addStaticInstance(int module, const Mat4& world, const Vec3& tint, float emissive, float anchorX, float anchorZ);
    // Triangoli statici inviati nell'ultimo fotogramma: tre cascate d'ombra, scena, istanze in scena.
    long long statTriangles[5] = {};
    void setGrass(const std::vector<GrassBlade>& blades);

    void begin(const Camera& cam, const Environment& env);
    void draw(MeshId id, const Mat4& world, const Vec3& color, const Material& mat = Material());
    void dynamicMesh(const MeshData& mesh);            // geometria ricostruita ogni fotogramma (mantelli)
    int addSkinned(const SkinnedMesh& mesh);           // -1 se non si puo caricare
    // bones: kBones matrici dalla posa di riposo al mondo; tints: TINT_COUNT moltiplicatori, o nullo.
    void skinned(int id, const Mat4* bones, const Vec3* tints, float emissive, float ghost = 0.0f, const float* face = nullptr);
    void glow(MeshId id, const Mat4& world, const Vec3& color, float intensity);
    void veil(const Mat4& world, const Vec3& color, float alpha);
    void light(const Vec3& pos, const Vec3& color, float radius);
    void particle(const Vec3& pos, float size, const Vec3& color, float alpha, bool additive);
    void sprite(const Sprite& s);
    // Quadrilatero libero (la scia di una lama): p0,p1 alla base, p2,p3 in punta; u dal piu vecchio (0) al piu nuovo (1).
    void ribbon(const Vec3 p[4], float u0, float u1, const Vec3& color, float alpha, int shape, float seed);
    void render(const PostFx& fx);

    // UI in coordinate pixel.
    void rect(float x, float y, float w, float h, uint32_t color);
    void rectGradient(float x, float y, float w, float h, uint32_t left, uint32_t right);
    void text(float x, float y, float size, const char* utf8, uint32_t color, int align = 0, bool shadow = true);
    float textWidth(float size, const char* utf8) const;
    void flushUi();
    // L'immagine della mappa e i triangoli per i segnali che ci stanno sopra.
    bool hasUiImage() const { return imageSrv != nullptr; }
    bool setUiImage(const uint32_t* rgba, int w, int h);
    // Illustrazioni facoltative in assets\arte (nome senza estensione: .png, .jpg o .jpeg). -1 se non ci sono.
    // Con 'cutout' lo sfondo magenta diventa trasparente e l'immagine si ritaglia sulla figura.
    int art(const std::string& name, bool cutout);
    bool artSize(int id, int& w, int& h) const;
    void picture(int id, float x, float y, float w, float h, float u0, float v0, float u1, float v1, float alpha);
    void image(float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t tint);
    void triangle(float ax, float ay, float bx, float by, float cx, float cy, uint32_t color);

    void present(bool vsync);
    bool screenshot(const std::wstring& path);
    void finish();   // attende che la GPU abbia terminato
    // Coordinate schermo di un punto del mondo; false se è dietro la camera.
    bool project(const Vec3& world, float& sx, float& sy) const;
    // Tempi GPU dell'ultimo fotogramma misurato, per passata.
    const std::vector<GpuTiming>& timings() const { return gpuTimes; }

    int width() const { return backW; }
    int height() const { return backH; }

private:
    struct Instance {
        Mat4 world;
        float color[4];
        float params[4];   // materiale (-1 = dal vertice), emissione, rugosità, metallicità
    };
    struct GpuMesh {
        ID3D11Buffer* vb = nullptr;
        ID3D11Buffer* ib = nullptr;
        UINT count = 0;
    };
    struct Chunk {
        GpuMesh mesh;
        Vec3 lo, hi;
        Material mat;
        int lod = 0;
        float cell[4] = {};
    };
    struct Module {
        GpuMesh mesh;
        float range, minRange;
        bool shadow;
        bool cutout = false;   // ha foglie ritagliate: si disegna con il suo shader
    };
    // Le copie dei moduli, raggruppate per cella: ogni fotogramma si prendono solo quelle vicine e in vista.
    struct Bucket {
        float x0, z0, x1, z1, y0, y1;
        std::vector<std::pair<int, Instance>> items;
    };
    struct Target {
        ID3D11Texture2D* tex = nullptr;
        ID3D11RenderTargetView* rtv = nullptr;
        ID3D11ShaderResourceView* srv = nullptr;
        int w = 0, h = 0;
    };
    struct Sky {
        ID3D11ShaderResourceView* full = nullptr;
        ID3D11ShaderResourceView* env = nullptr;
        Vec3 sh[9];
        Vec3 sunDir{0, 0.3f, 1};
    };
    struct GrassCell {
        UINT first, count;
        Vec3 lo, hi;
    };
    struct PVertex {
        Vec3 p;
        float u, v;
        float c[4];
        float d[4];   // forma, seme, eta (0..1), dato della forma
    };
    struct Glyph {
        float u0, v0, u1, v1, w, adv;
    };

    static constexpr int kMaxLights = 32;
    static constexpr int kMaxInstances = 160000;
    static constexpr int kMaxDynamicVerts = 60000;
    static constexpr int kMaxParticles = 9000;
    static constexpr int kMaxUiVerts = 60000;
    static constexpr int kBloomLevels = 6;
    static constexpr int kCascades = 3;
    static constexpr int kTexSize = 2048;
    static constexpr int kTexLayers = 19;

    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    struct IDXGISwapChain* swap = nullptr;
    ID3D11RenderTargetView* backRtv = nullptr;
    int backW = 0, backH = 0;

    // Bersagli che dipendono dalla risoluzione.
    Target gAlbedo, gNormal, gEmissive, hdr, ldr, ssaoRaw, ssaoBlur, ssrT, shaftT, history[2];
    Target reactive;   // dove le particelle si muovono: li l'anti-aliasing temporale crede al fotogramma nuovo
    Target bloom[kBloomLevels];
    ID3D11Texture2D* depthTex = nullptr;
    ID3D11DepthStencilView *depthDsv = nullptr, *depthReadDsv = nullptr;
    ID3D11ShaderResourceView* depthSrv = nullptr;

    ID3D11Texture2D* shadowTex = nullptr;
    ID3D11DepthStencilView* shadowDsv[kCascades] = {};
    ID3D11ShaderResourceView* shadowSrv = nullptr;
    int shadowSize = 0;

    // Shader
    ID3D11VertexShader *vsGeo = nullptr, *vsShadow = nullptr, *vsGrass = nullptr, *vsPart = nullptr, *vsPost = nullptr,
                       *vsUi = nullptr;
    ID3D11VertexShader *vsLeafShadow = nullptr;   // ombre delle chiome
    ID3D11PixelShader *psLeafShadow = nullptr;
    ID3D11PixelShader *psLeaf = nullptr, *psGeo = nullptr, *psGrass = nullptr, *psLight = nullptr, *psSsao = nullptr, *psSsaoBlur = nullptr,
                      *psSsr = nullptr, *psShafts = nullptr, *psShaftsApply = nullptr, *psTaa = nullptr, *psDown = nullptr,
                      *psUp = nullptr, *psComposite = nullptr, *psFxaa = nullptr, *psCopy = nullptr, *psGlowSh = nullptr,
                      *psVeilSh = nullptr, *psPart = nullptr, *psUi = nullptr, *psPrefilter = nullptr;
    ID3D11InputLayout *ilGeo = nullptr, *ilGrass = nullptr, *ilPart = nullptr, *ilUi = nullptr;
    ID3D11Buffer *cbFrame = nullptr, *cbPass = nullptr, *cbUi = nullptr;
    ID3D11Buffer *vbInstances = nullptr, *vbDynamic = nullptr, *vbParticles = nullptr, *vbUi = nullptr;
    ID3D11Buffer *grassMeshVb = nullptr, *grassInstVb = nullptr;
    UINT grassMeshCount = 0;
    std::vector<GrassCell> grassCells;
    ID3D11SamplerState *smpAniso = nullptr, *smpShadow = nullptr, *smpLinear = nullptr, *smpPoint = nullptr, *smpSky = nullptr;
    ID3D11BlendState *bsOpaque = nullptr, *bsPremul = nullptr, *bsAdd = nullptr;
    ID3D11DepthStencilState *dsWrite = nullptr, *dsRead = nullptr, *dsOff = nullptr;
    ID3D11RasterizerState *rsSolid = nullptr, *rsShadow = nullptr;
    ID3D11ShaderResourceView* atlasSrv = nullptr;

    // Materiali: serie 0 = foto (realistico), serie 1 = dipinte (cartone). Di norma c'e solo quella in uso.
    static constexpr int kTexSets = 2;
    ID3D11ShaderResourceView *albedoArray[kTexSets] = {}, *nraArray[kTexSets] = {};
    Vec3 avgColor[kTexSets][kTexLayers];   // colore medio (lineare) di ogni texture
    int texSet = 0;                        // la serie con cui si disegna
    std::wstring assetRoot;
    void useTextureSet(int set, const std::function<void(const char*, float)>& progress);
    Sky skies[SKY_COUNT];

    GpuMesh prims[MESH_COUNT];
    std::vector<Chunk> chunks;
    std::vector<Module> modules;
    std::vector<Bucket> buckets;
    std::vector<std::pair<int, int>> bucketIndex;   // chiave della cella, indice
    std::vector<std::vector<Instance>> moduleDraws;
    struct SkinDraw {
        Mat4 bones[kBones];
        float tints[TINT_COUNT][4], params[4];
        float face[kFaceMorphs];
        int mesh;
    };
    struct SkinPartGpu {
        UINT first, count;
        ID3D11ShaderResourceView *texture, *normal;
        bool cutout;
        float rough, pale, grime, threshold = 0.45f, blur = 1.2f;
        ID3D11ShaderResourceView* painted = nullptr;   // i vestiti ridipinti, per il cartone
        float drawn = 0;   // nel cartone hanno ritocchi loro: 1 gli occhi, 2 sopracciglia e ciglia, 3 la pelle
    };
    struct SkinGpu {
        ID3D11Buffer* vb = nullptr;
        ID3D11Buffer* ib = nullptr;
        ID3D11ShaderResourceView* morphs = nullptr;   // spostamenti del viso
        std::vector<SkinPartGpu> parts;
    };
    std::vector<SkinGpu> skins;
    std::vector<std::pair<std::wstring, ID3D11ShaderResourceView*>> charTextures;
    // Decodifica in parallelo e carica le texture non ancora presenti.
    void loadCharTextures(const std::vector<std::wstring>& paths);
    ID3D11ShaderResourceView* charTexture(const std::wstring& path) const;
    std::vector<std::pair<std::wstring, ID3D11ShaderResourceView*>> paintedTextures;
    ID3D11ShaderResourceView* paintedTexture(const std::wstring& path);
    ID3D11PixelShader* psPaint = nullptr;
    ID3D11PixelShader *psSkinTex = nullptr, *psSkinCut = nullptr;
    std::vector<SkinDraw> skinDraws;
    ID3D11VertexShader *vsSkin = nullptr, *vsSkinShadow = nullptr;
    ID3D11InputLayout* ilSkin = nullptr;
    ID3D11Buffer* cbSkin = nullptr;
    void drawSkins(bool shadow);
    std::vector<Instance> opaque[MESH_COUNT];
    std::vector<Instance> glows[MESH_COUNT];
    std::vector<Instance> veils;
    MeshData dynamic;
    struct LightRec { Vec3 pos, color; float radius; };
    std::vector<LightRec> lights;
    std::vector<PVertex> particles;
    std::vector<UiVertex> ui;
    struct ImageRun { int from, to, art; };       // art < 0: l'immagine della mappa
    std::vector<ImageRun> imageRuns;              // tratti di 'ui' che usano un'immagine
    struct Art { std::string name; ID3D11ShaderResourceView* view; int w, h; };
    std::vector<Art> arts;
    std::wstring artDir;
    ID3D11PixelShader* psArt = nullptr;
    ID3D11ShaderResourceView* imageSrv = nullptr;
    ID3D11PixelShader* psImage = nullptr;
    std::vector<std::pair<uint32_t, Glyph>> glyphs;
    float glyphHeight = 1, glyphPad = 0, whiteU = 0, whiteV = 0;

    GraphicsSettings cfg;
    Camera cam;
    Environment env;
    Mat4 view, proj, projJitter, viewProj, viewProjJitter, prevViewProj, shadowVP[kCascades];
    Vec3 prevEye;
    bool historyValid = false;
    int historyIndex = 0;
    unsigned frameIndex = 0;
    bool loaded = false;

    // Misure GPU
    static constexpr int kMaxMarks = 16;
    struct TimerSet {
        ID3D11Query* disjoint = nullptr;
        ID3D11Query* mark[kMaxMarks] = {};
        const char* names[kMaxMarks] = {};
        int count = 0;
        bool pending = false;
    } timers[4];
    int timerSlot = 0;
    std::vector<GpuTiming> gpuTimes;
    void timerBegin();
    void timerMark(const char* name);
    void timerEnd();

    std::wstring shaderCache;
    ID3DBlob* compileCached(const char* source, const char* entry, const char* target);
    bool createUiPipeline();
    bool createShaders(const std::function<void(const char*, float)>& progress);
    bool createStates();
    bool createTargets();
    void releaseTargets();
    bool createShadowMap(int size);
    bool makeTarget(Target& t, int w, int h, DXGI_FORMAT fmt);
    bool loadMaterials(int set, const std::function<void(const char*, float)>& progress);
    bool loadSkies(const std::wstring& dir, const std::function<void(const char*, float)>& progress);
    bool buildFont();
    void buildGrassMesh();
    const Glyph* findGlyph(uint32_t cp) const;
    GpuMesh upload(const MeshData& m);
    void drawMesh(const GpuMesh& m, UINT instances, UINT firstInstance);
    void fullscreen(ID3D11PixelShader* ps, ID3D11RenderTargetView* rtv, int w, int h,
                    ID3D11ShaderResourceView* const* srvs, int count, const float* params, ID3D11BlendState* blend);
    void updateFrameConstants(int lightCount);
    void quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t cl, uint32_t cr);
};
