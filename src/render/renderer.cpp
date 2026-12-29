#include "renderer.h"
#include <d3dcompiler.h>
#include <dxgi.h>
#include <algorithm>
#include <atomic>
#include <cstring>
#include <thread>
#include "../core/util.h"
#include "shaders.h"

template <class T> static void release(T*& p) {
    if (p) { p->Release(); p = nullptr; }
}
#define CHECK(expr)                                                              \
    do {                                                                         \
        HRESULT hr_ = (expr);                                                    \
        if (FAILED(hr_)) { logf("D3D errore 0x%08lx: %s", (unsigned long)hr_, #expr); return false; } \
    } while (0)

// Deve coincidere con il cbuffer "Frame" degli shader.
struct FrameCB {
    Mat4 viewProj, viewProjClean, prevViewProj, invViewProj, view, proj;
    Mat4 shadowVP[3];
    float cascade[4], camPos[4], sunDir[4], sunColor[4], fogColor[4], skyTint[4], skyRot[4], screen[4], flags[4], ambient[4], options[4];
    float sh[9][4];
    float lightPos[32][4];
    float lightCol[32][4];
    float matA[MAT_COUNT][4], matB[MAT_COUNT][4], matC[MAT_COUNT][4];
};

struct MatDef {
    int layer;
    float scale, metal, roughMul, normal, recolor, parallax, roughAdd, wet;
};
// strato, ripetizioni/m, metallo, rugosita x, normali, ricolorabile (o variazione), parallasse (m), rugosita +, si bagna
static const MatDef kMats[MAT_COUNT] = {
    {-1, 1.0f, 0, 0.70f, 0, 0, 0, 0, 0},                       // PLAIN
    {0, 1 / 2.2f, 0, 1.0f, 1.2f, 0, 0.055f, 0.12f, 1},         // SOIL
    {1, 1 / 2.4f, 0, 1.0f, 1.2f, 0, 0.05f, 0.10f, 1},          // PATH
    {2, 1 / 3.0f, 0, 1.0f, 1.2f, 0, 0, 0, 0},                  // ROCK
    {3, 1 / 2.2f, 0, 1.0f, 1.0f, 0, 0, 0, 0},                  // RUIN
    {4, 1 / 3.4f, 0, 0.85f, 1.2f, 0, 0.03f, 0, 1},             // ABBEY_FLOOR (lastrico)
    {5, 1 / 2.5f, 0, 1.0f, 1.0f, 0, 0, 0, 0},                  // ABBEY_WALL
    {6, 1 / 2.5f, 0, 1.0f, 1.0f, 0, 0.035f, 0.10f, 1},         // COURT_FLOOR
    {7, 1 / 2.5f, 0, 1.0f, 1.0f, 0, 0, 0, 0},                  // COURT_WALL
    {8, 1 / 1.2f, 0, 1.0f, 1.4f, 0, 0, 0, 0},                  // BARK
    {9, 1 / 1.5f, 0, 1.0f, 1.0f, 0, 0, 0, 0},                  // WOOD
    {10, 1.0f, 1, 0.75f, 0.6f, 1, 0, 0.02f, 0},                // METAL
    {11, 2.0f, 0, 1.0f, 0.8f, 1, 0, 0.08f, 0},                 // CLOTH
    {12, 1.6f, 0, 1.0f, 0.8f, 1, 0, 0, 0},                     // LEATHER
    {13, 1 / 1.5f, 0, 1.0f, 0.8f, 1, 0, 0.05f, 0},             // CARPET
    {10, 1.3f, 1, 0.5f, 0.4f, 1, 0, 0, 0},                     // GOLD
    {-1, 1.0f, 0, 0.55f, 1, 0, 0, 0, 0},                       // SKIN
    {-1, 1.0f, 0, 0.65f, 1, 0, 0, 0, 0},                       // BONE
    {2, 1 / 11.0f, 0, 1.0f, 2.0f, 0, 0, 0.05f, 0},             // CLIFF
    {14, 1 / 2.6f, 0, 1.0f, 0.9f, 1, 0, 0, 0},                 // PLASTER (tinta dal vertice)
    {15, 1 / 1.6f, 0, 1.0f, 1.3f, 0, 0, 0, 0},                 // ROOF
    {16, 1 / 2.4f, 0, 0.75f, 0.8f, 1, 0, 0, 0},                // MARBLE (tinta dal vertice)
    {17, 1 / 1.8f, 0, 0.9f, 1.1f, 0, 0.025f, 0.04f, 1},        // STREET (selciato)
    {18, 1 / 3.0f, 0, 1.0f, 1.0f, 0, 0, 0, 1},                 // ASPHALT
    {-1, 1.0f, 0, 0.04f, 0, 0, 0, 0, 0},                       // WATER
    {-1, 1.0f, 1, 0.33f, 0, 0, 0, 0, 0},                       // STEEL (procedurale, senza giunzioni)
    {-1, 1.0f, 0.35f, 0.07f, 0, 0, 0, 0, 0},                   // GLOSS (vetri e vernici)
    {-1, 1.0f, 0, 0.92f, 0, 0, 0, 0, 0},                       // WOOL (tessuto procedurale, senza cuciture)
    {5, 1 / 2.2f, 0, 1.0f, 1.1f, 0, 0, 0, 0},                  // BRICK (la tinta del muro moltiplica quella dei mattoni)
    {-1, 1.0f, 0, 0.06f, 0, 0, 0, 0, 0},                       // WINDOW (vetro con la stanza dietro)
    {-1, 1.0f, 0, 0.80f, 0, 0, 0, 0, 0},                       // LEAF (foglie ritagliate)
};

// La serie dipinta del cartone: strato, ripetizioni/m, rilievo, ricolorabile (il resto viene da kMats).
struct PaintDef {
    int layer;
    float scale, normal, recolor;
};
static const PaintDef kPaint[MAT_COUNT] = {
    {-1, 1.0f, 0, 0},                // PLAIN
    {0, 1 / 2.0f, 1.4f, 0},          // SOIL (terra; il prato ha il suo strato, vedi lo shader)
    {6, 1 / 2.0f, 1.6f, 0},          // PATH (ciottoli)
    {2, 1 / 3.0f, 1.6f, 0},          // ROCK
    {7, 1 / 2.8f, 1.5f, 0},          // RUIN (conci)
    {4, 1 / 3.2f, 1.5f, 0},          // ABBEY_FLOOR (lastroni)
    {7, 1 / 3.0f, 1.5f, 0},          // ABBEY_WALL
    {6, 1 / 2.0f, 1.6f, 0},          // COURT_FLOOR (ciottoli)
    {7, 1 / 4.0f, 1.5f, 0},          // COURT_WALL (conci grandi: le mura)
    {8, 1 / 1.3f, 1.6f, 0},          // BARK
    {9, 1 / 1.4f, 1.2f, 0},          // WOOD (assi)
    {10, 1.0f, 0.8f, 1},             // METAL
    {11, 2.2f, 0.9f, 1},             // CLOTH
    {12, 1.6f, 1.0f, 1},             // LEATHER
    {11, 1 / 1.2f, 0.9f, 1},         // CARPET
    {10, 1.3f, 0.6f, 1},             // GOLD
    {-1, 1.0f, 1, 0},                // SKIN
    {-1, 1.0f, 1, 0},                // BONE
    {2, 1 / 11.0f, 2.2f, 0},         // CLIFF
    {14, 1 / 3.2f, 1.2f, 1},         // PLASTER
    {15, 1 / 1.6f, 1.8f, 0},         // ROOF (coppi)
    {16, 1 / 2.4f, 1.0f, 1},         // MARBLE
    {17, 1 / 2.2f, 1.5f, 0},         // STREET (selciato)
    {18, 1 / 3.0f, 1.0f, 0},         // ASPHALT
    {-1, 1.0f, 0, 0},                // WATER
    {1, 1 / 0.5f, 1.3f, 1},          // STEEL
    {-1, 1.0f, 0, 0},                // GLOSS
    {3, 1 / 0.35f, 1.0f, 1},         // WOOL
    {5, 1 / 1.7f, 1.4f, 0},          // BRICK
    {-1, 1.0f, 0, 0},                // WINDOW
    {-1, 1.0f, 0, 0},                // LEAF
};

struct GrassVert {
    Vec3 p, n;
    float h;
};

static void set4(float* d, const Vec3& v, float w) { d[0] = v.x; d[1] = v.y; d[2] = v.z; d[3] = w; }

static void upload_(ID3D11DeviceContext* ctx, ID3D11Buffer* b, const void* data, size_t size) {
    D3D11_MAPPED_SUBRESOURCE m;
    if (SUCCEEDED(ctx->Map(b, 0, D3D11_MAP_WRITE_DISCARD, 0, &m))) {
        memcpy(m.pData, data, size);
        ctx->Unmap(b, 0);
    }
}

// ---------------------------------------------------------------- Shader con cache su disco

static uint64_t fnv1a(const char* s, uint64_t h) {
    while (*s) { h ^= (unsigned char)*s++; h *= 1099511628211ull; }
    return h;
}

ID3DBlob* Renderer::compileCached(const char* src, const char* entry, const char* target) {
    std::wstring path;
    if (!shaderCache.empty()) {
        uint64_t h = fnv1a(target, fnv1a(entry, fnv1a(src, 14695981039346656037ull)));
        wchar_t name[32];
        swprintf(name, 32, L"%016llx.cso", (unsigned long long)h);
        path = shaderCache + L"\\" + name;
        if (FILE* f = _wfopen(path.c_str(), L"rb")) {
            fseek(f, 0, SEEK_END);
            long size = ftell(f);
            fseek(f, 0, SEEK_SET);
            ID3DBlob* blob = nullptr;
            if (size > 0 && SUCCEEDED(D3DCreateBlob((SIZE_T)size, &blob))) {
                if (fread(blob->GetBufferPointer(), 1, (size_t)size, f) != (size_t)size) release(blob);
            }
            fclose(f);
            if (blob) return blob;
        }
    }
    ID3DBlob *code = nullptr, *err = nullptr;
    HRESULT hr = D3DCompile(src, strlen(src), entry, nullptr, nullptr, entry, target, D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &code, &err);
    if (FAILED(hr)) {
        logf("Errore shader %s: %s", entry, err ? (const char*)err->GetBufferPointer() : "sconosciuto");
        release(err);
        return nullptr;
    }
    release(err);
    if (!path.empty()) {
        if (FILE* f = _wfopen(path.c_str(), L"wb")) {
            fwrite(code->GetBufferPointer(), 1, code->GetBufferSize(), f);
            fclose(f);
        }
    }
    return code;
}

// ---------------------------------------------------------------- Avvio

bool Renderer::init(HWND hwnd, int w, int h) {
    backW = w;
    backH = h;
    DXGI_SWAP_CHAIN_DESC sd = {};
    sd.BufferCount = 2;
    sd.BufferDesc.Width = w;
    sd.BufferDesc.Height = h;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
    D3D_FEATURE_LEVEL want = D3D_FEATURE_LEVEL_11_0, got;
    D3D_DRIVER_TYPE types[] = {D3D_DRIVER_TYPE_HARDWARE, D3D_DRIVER_TYPE_WARP};
    HRESULT hr = E_FAIL;
    for (D3D_DRIVER_TYPE t : types) {
        hr = D3D11CreateDeviceAndSwapChain(nullptr, t, nullptr, 0, &want, 1, D3D11_SDK_VERSION, &sd, &swap, &dev, &got, &ctx);
        if (FAILED(hr)) {  // Windows più vecchi: senza flip model
            sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
            hr = D3D11CreateDeviceAndSwapChain(nullptr, t, nullptr, 0, &want, 1, D3D11_SDK_VERSION, &sd, &swap, &dev, &got, &ctx);
        }
        if (SUCCEEDED(hr)) break;
    }
    if (FAILED(hr)) { logf("Impossibile creare il device Direct3D 11 (0x%08lx)", (unsigned long)hr); return false; }

    // Alt+Invio è gestito dal gioco (finestra senza bordi).
    IDXGIFactory* factory = nullptr;
    if (SUCCEEDED(swap->GetParent(__uuidof(IDXGIFactory), (void**)&factory))) {
        factory->MakeWindowAssociation(hwnd, DXGI_MWA_NO_ALT_ENTER);
        factory->Release();
    }
    return createStates() && createUiPipeline() && createTargets() && buildFont();
}

bool Renderer::load(const std::wstring& assetDir, const std::wstring& cacheDir,
                    const std::function<void(const char*, float)>& progress) {
    artDir = assetDir + L"\\arte\\";
    if (!cacheDir.empty()) {
        shaderCache = cacheDir;
        CreateDirectoryW(shaderCache.c_str(), nullptr);
    }
    if (!createShaders(progress)) return false;

    auto cbuf = [&](UINT size, ID3D11Buffer** out) {
        D3D11_BUFFER_DESC d = {};
        d.ByteWidth = (size + 15) & ~15u;
        d.Usage = D3D11_USAGE_DYNAMIC;
        d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        return SUCCEEDED(dev->CreateBuffer(&d, nullptr, out));
    };
    auto vbuf = [&](UINT size, ID3D11Buffer** out) {
        D3D11_BUFFER_DESC d = {};
        d.ByteWidth = size;
        d.Usage = D3D11_USAGE_DYNAMIC;
        d.BindFlags = D3D11_BIND_VERTEX_BUFFER;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        return SUCCEEDED(dev->CreateBuffer(&d, nullptr, out));
    };
    if (!cbuf(sizeof(FrameCB), &cbFrame) || !cbuf(64, &cbPass) ||
        !vbuf(kMaxInstances * sizeof(Instance), &vbInstances) || !vbuf(kMaxDynamicVerts * sizeof(Vertex), &vbDynamic) ||
        !vbuf(kMaxParticles * 6 * sizeof(PVertex), &vbParticles)) {
        logf("Creazione buffer fallita");
        return false;
    }

    for (int i = 0; i < MESH_COUNT; i++) prims[i] = upload(makeMesh((MeshId)i));
    buildGrassMesh();
    assetRoot = assetDir;
    useTextureSet(cfg.cartoon ? 1 : 0, progress);
    if (!albedoArray[texSet]) return false;
    if (!loadSkies(assetDir + L"\\sky", progress)) return false;

    D3D11_QUERY_DESC q = {};
    for (TimerSet& t : timers) {
        q.Query = D3D11_QUERY_TIMESTAMP_DISJOINT;
        if (FAILED(dev->CreateQuery(&q, &t.disjoint))) release(t.disjoint);
        q.Query = D3D11_QUERY_TIMESTAMP;
        for (auto& m : t.mark)
            if (FAILED(dev->CreateQuery(&q, &m))) release(t.disjoint);
    }

    loaded = true;
    releaseTargets();
    if (!createTargets()) return false;
    int want = cfg.shadows <= 1 ? 1024 : (cfg.shadows == 2 ? 2048 : 3072);
    return createShadowMap(want);
}

void Renderer::loadingFrame(const char* title, float amount) {
    if (!backRtv) return;
    float clear[4] = {0.010f, 0.008f, 0.010f, 1};
    ctx->ClearRenderTargetView(backRtv, clear);
    float w = (float)backW, h = (float)backH, s = h / 1080.0f;
    auto col = [](int r, int g, int b, int a = 255) {
        return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)a << 24);
    };
    ui.clear();
    imageRuns.clear();
    text(w / 2, h * 0.38f, 84 * s, "V E S P R O", col(222, 190, 128), 1);
    text(w / 2, h * 0.56f, 26 * s, title, col(176, 166, 152), 1);
    float bw = 420 * s, bh = 4 * s, x = w / 2 - bw / 2, y = h * 0.62f;
    rect(x, y, bw, bh, col(48, 40, 34));
    rect(x, y, bw * saturate(amount), bh, col(214, 170, 90));
    flushUi();
    present(true);
}

bool Renderer::createStates() {
    D3D11_SAMPLER_DESC s = {};
    s.AddressU = s.AddressV = s.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
    s.MaxLOD = D3D11_FLOAT32_MAX;
    s.Filter = D3D11_FILTER_ANISOTROPIC;
    s.MaxAnisotropy = 8;
    CHECK(dev->CreateSamplerState(&s, &smpAniso));
    s.MaxAnisotropy = 1;
    s.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
    s.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
    CHECK(dev->CreateSamplerState(&s, &smpSky));
    s.AddressU = s.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
    CHECK(dev->CreateSamplerState(&s, &smpLinear));
    s.Filter = D3D11_FILTER_MIN_MAG_MIP_POINT;
    CHECK(dev->CreateSamplerState(&s, &smpPoint));
    s.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    s.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
    CHECK(dev->CreateSamplerState(&s, &smpShadow));

    auto blend = [&](D3D11_BLEND src, D3D11_BLEND dst, bool on, ID3D11BlendState** out) {
        D3D11_BLEND_DESC d = {};
        auto& rt = d.RenderTarget[0];
        rt.BlendEnable = on;
        rt.SrcBlend = src;
        rt.DestBlend = dst;
        rt.BlendOp = D3D11_BLEND_OP_ADD;
        rt.SrcBlendAlpha = D3D11_BLEND_ONE;
        rt.DestBlendAlpha = D3D11_BLEND_ZERO;
        rt.BlendOpAlpha = D3D11_BLEND_OP_ADD;
        rt.RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        return SUCCEEDED(dev->CreateBlendState(&d, out));
    };
    if (!blend(D3D11_BLEND_ONE, D3D11_BLEND_ZERO, false, &bsOpaque) ||
        !blend(D3D11_BLEND_ONE, D3D11_BLEND_INV_SRC_ALPHA, true, &bsPremul) ||
        !blend(D3D11_BLEND_ONE, D3D11_BLEND_ONE, true, &bsAdd))
        return false;

    D3D11_DEPTH_STENCIL_DESC ds = {};
    ds.DepthEnable = TRUE;
    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
    ds.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
    CHECK(dev->CreateDepthStencilState(&ds, &dsWrite));
    ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
    CHECK(dev->CreateDepthStencilState(&ds, &dsRead));
    ds.DepthEnable = FALSE;
    CHECK(dev->CreateDepthStencilState(&ds, &dsOff));

    D3D11_RASTERIZER_DESC rs = {};
    rs.FillMode = D3D11_FILL_SOLID;
    rs.CullMode = D3D11_CULL_NONE;
    rs.DepthClipEnable = TRUE;
    CHECK(dev->CreateRasterizerState(&rs, &rsSolid));
    rs.DepthBias = 700;
    rs.SlopeScaledDepthBias = 1.25f;   // troppo scostamento stacca le ombre dai piedi
    // Chi sta oltre il piano vicino della luce viene schiacciato su di esso, non tagliato.
    rs.DepthClipEnable = FALSE;
    CHECK(dev->CreateRasterizerState(&rs, &rsShadow));
    return true;
}

bool Renderer::createUiPipeline() {
    ID3DBlob* v = compileCached(kUiHlsl, "vsMain", "vs_5_0");
    ID3DBlob* p = compileCached(kUiHlsl, "psMain", "ps_5_0");
    if (!v || !p) return false;
    CHECK(dev->CreateVertexShader(v->GetBufferPointer(), v->GetBufferSize(), nullptr, &vsUi));
    CHECK(dev->CreatePixelShader(p->GetBufferPointer(), p->GetBufferSize(), nullptr, &psUi));
    ID3DBlob* pic = compileCached(kUiHlsl, "psImage", "ps_5_0");
    if (!pic) return false;
    CHECK(dev->CreatePixelShader(pic->GetBufferPointer(), pic->GetBufferSize(), nullptr, &psImage));
    pic->Release();
    ID3DBlob* drawing = compileCached(kUiHlsl, "psArt", "ps_5_0");
    if (!drawing) return false;
    CHECK(dev->CreatePixelShader(drawing->GetBufferPointer(), drawing->GetBufferSize(), nullptr, &psArt));
    drawing->Release();
    const D3D11_INPUT_ELEMENT_DESC uil[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 8, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 16, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    CHECK(dev->CreateInputLayout(uil, 3, v->GetBufferPointer(), v->GetBufferSize(), &ilUi));
    v->Release();
    p->Release();

    D3D11_BUFFER_DESC d = {};
    d.ByteWidth = 16;
    d.Usage = D3D11_USAGE_DYNAMIC;
    d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
    CHECK(dev->CreateBuffer(&d, nullptr, &cbUi));
    d.ByteWidth = kMaxUiVerts * sizeof(UiVertex);
    d.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    CHECK(dev->CreateBuffer(&d, nullptr, &vbUi));
    return true;
}

bool Renderer::createShaders(const std::function<void(const char*, float)>& progress) {
    struct Job {
        std::string source;
        const char* entry;
        const char* target;
        ID3DBlob* blob;
    };
    const std::string common = kCommonHlsl;
    const std::string geo = common + kGeoHlsl, grass = common + kGrassHlsl, light = common + kShadowHlsl + kLightHlsl,
                      fx = common + kShadowHlsl + kEffectsHlsl, part = common + kParticleHlsl;
    std::vector<Job> jobs = {
        {geo, "vsMain", "vs_5_0", nullptr},      {geo, "vsShadow", "vs_5_0", nullptr},   {geo, "psGeo", "ps_5_0", nullptr},
        {geo, "psGlow", "ps_5_0", nullptr},      {geo, "psVeil", "ps_5_0", nullptr},     {grass, "vsMain", "vs_5_0", nullptr},
        {grass, "psMain", "ps_5_0", nullptr},    {light, "psMain", "ps_5_0", nullptr},   {fx, "vsMain", "vs_5_0", nullptr},
        {fx, "psSsao", "ps_5_0", nullptr},       {fx, "psSsaoBlur", "ps_5_0", nullptr},  {fx, "psSsr", "ps_5_0", nullptr},
        {fx, "psShafts", "ps_5_0", nullptr},     {fx, "psShaftsApply", "ps_5_0", nullptr}, {fx, "psTaa", "ps_5_0", nullptr},
        {fx, "psPrefilter", "ps_5_0", nullptr},  {fx, "psDown", "ps_5_0", nullptr},      {fx, "psUp", "ps_5_0", nullptr},
        {fx, "psComposite", "ps_5_0", nullptr},  {fx, "psFxaa", "ps_5_0", nullptr},      {fx, "psCopy", "ps_5_0", nullptr},
        {part, "vsMain", "vs_5_0", nullptr},     {part, "psMain", "ps_5_0", nullptr},
        {geo, "vsSkin", "vs_5_0", nullptr},       {geo, "vsSkinShadow", "vs_5_0", nullptr},
        {geo, "psSkinTex", "ps_5_0", nullptr},    {geo, "psSkinCut", "ps_5_0", nullptr},
        {geo, "psLeaf", "ps_5_0", nullptr},
        {geo, "vsLeafShadow", "vs_5_0", nullptr},  {geo, "psLeafShadow", "ps_5_0", nullptr},
        {fx, "psPaint", "ps_5_0", nullptr},
    };
    std::atomic<int> next{0}, done{0};
    auto work = [&] {
        for (int k = next++; k < (int)jobs.size(); k = next++) {
            jobs[k].blob = compileCached(jobs[k].source.c_str(), jobs[k].entry, jobs[k].target);
            done++;
        }
    };
    int threads = std::max(1, std::min(8, (int)std::thread::hardware_concurrency() - 1));
    std::vector<std::thread> pool;
    for (int i = 0; i < threads; i++) pool.emplace_back(work);
    while (done < (int)jobs.size()) {
        if (progress) progress("Preparo gli shader…", 0.25f * done / jobs.size());
        Sleep(12);
    }
    for (auto& t : pool) t.join();
    for (const Job& j : jobs)
        if (!j.blob) return false;

    auto vs = [&](int k, ID3D11VertexShader** out) {
        return SUCCEEDED(dev->CreateVertexShader(jobs[k].blob->GetBufferPointer(), jobs[k].blob->GetBufferSize(), nullptr, out));
    };
    auto ps = [&](int k, ID3D11PixelShader** out) {
        return SUCCEEDED(dev->CreatePixelShader(jobs[k].blob->GetBufferPointer(), jobs[k].blob->GetBufferSize(), nullptr, out));
    };
    bool ok = vs(0, &vsGeo) && vs(1, &vsShadow) && ps(2, &psGeo) && ps(3, &psGlowSh) && ps(4, &psVeilSh) && vs(5, &vsGrass) &&
              ps(6, &psGrass) && ps(7, &psLight) && vs(8, &vsPost) && ps(9, &psSsao) && ps(10, &psSsaoBlur) && ps(11, &psSsr) &&
              ps(12, &psShafts) && ps(13, &psShaftsApply) && ps(14, &psTaa) && ps(15, &psPrefilter) && ps(16, &psDown) &&
              ps(17, &psUp) && ps(18, &psComposite) && ps(19, &psFxaa) && ps(20, &psCopy) && vs(21, &vsPart) && ps(22, &psPart) &&
              vs(23, &vsSkin) && vs(24, &vsSkinShadow) && ps(25, &psSkinTex) && ps(26, &psSkinCut) &&
              ps(27, &psLeaf) && vs(28, &vsLeafShadow) && ps(29, &psLeafShadow) && ps(30, &psPaint);
    if (!ok) return false;
    const D3D11_INPUT_ELEMENT_DESC skinL[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"MATERIAL", 0, DXGI_FORMAT_R32_UINT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"BLENDINDICES", 0, DXGI_FORMAT_R8G8B8A8_UINT, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"BLENDWEIGHT", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 40, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    CHECK(dev->CreateInputLayout(skinL, 7, jobs[23].blob->GetBufferPointer(), jobs[23].blob->GetBufferSize(), &ilSkin));
    {
        D3D11_BUFFER_DESC d = {};
        d.ByteWidth = (UINT)(kBones * sizeof(Mat4) + (TINT_COUNT + 1) * 16 + kFaceMorphs * sizeof(float));
        d.Usage = D3D11_USAGE_DYNAMIC;
        d.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
        d.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
        CHECK(dev->CreateBuffer(&d, nullptr, &cbSkin));
    }

    const D3D11_INPUT_ELEMENT_DESC scene[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 28, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32B32_FLOAT, 0, 40, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"MATERIAL", 0, DXGI_FORMAT_R32_UINT, 0, 52, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"WORLD", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"WORLD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 16, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"WORLD", 2, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 32, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"WORLD", 3, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 48, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"ICOLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 64, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"IPARAMS", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 1, 80, D3D11_INPUT_PER_INSTANCE_DATA, 1},
    };
    const D3D11_INPUT_ELEMENT_DESC grassL[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"IPOS", 0, DXGI_FORMAT_R32G32B32_FLOAT, 1, 0, D3D11_INPUT_PER_INSTANCE_DATA, 1},
        {"IPARAMS", 0, DXGI_FORMAT_R32G32B32_FLOAT, 1, 12, D3D11_INPUT_PER_INSTANCE_DATA, 1},
    };
    const D3D11_INPUT_ELEMENT_DESC partL[] = {
        {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 20, D3D11_INPUT_PER_VERTEX_DATA, 0},
        {"TEXCOORD", 1, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 36, D3D11_INPUT_PER_VERTEX_DATA, 0},
    };
    CHECK(dev->CreateInputLayout(scene, 12, jobs[0].blob->GetBufferPointer(), jobs[0].blob->GetBufferSize(), &ilGeo));
    CHECK(dev->CreateInputLayout(grassL, 5, jobs[5].blob->GetBufferPointer(), jobs[5].blob->GetBufferSize(), &ilGrass));
    CHECK(dev->CreateInputLayout(partL, 4, jobs[21].blob->GetBufferPointer(), jobs[21].blob->GetBufferSize(), &ilPart));
    for (Job& j : jobs) release(j.blob);
    return true;
}

bool Renderer::makeTarget(Target& t, int w, int h, DXGI_FORMAT fmt) {
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = t.w = std::max(w, 1);
    d.Height = t.h = std::max(h, 1);
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = fmt;
    d.SampleDesc.Count = 1;
    d.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
    CHECK(dev->CreateTexture2D(&d, nullptr, &t.tex));
    CHECK(dev->CreateRenderTargetView(t.tex, nullptr, &t.rtv));
    CHECK(dev->CreateShaderResourceView(t.tex, nullptr, &t.srv));
    return true;
}

bool Renderer::createTargets() {
    ID3D11Texture2D* back = nullptr;
    CHECK(swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back));
    CHECK(dev->CreateRenderTargetView(back, nullptr, &backRtv));
    back->Release();
    historyValid = false;
    if (!loaded) return true;

    int w = std::max(backW * cfg.renderScale / 100, 16), h = std::max(backH * cfg.renderScale / 100, 16);
    if (!makeTarget(gAlbedo, w, h, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB)) return false;
    if (!makeTarget(gNormal, w, h, DXGI_FORMAT_R16G16B16A16_UNORM)) return false;
    if (!makeTarget(gEmissive, w, h, DXGI_FORMAT_R11G11B10_FLOAT)) return false;
    if (!makeTarget(hdr, w, h, DXGI_FORMAT_R16G16B16A16_FLOAT)) return false;
    if (!makeTarget(history[0], w, h, DXGI_FORMAT_R16G16B16A16_FLOAT)) return false;
    if (!makeTarget(history[1], w, h, DXGI_FORMAT_R16G16B16A16_FLOAT)) return false;
    if (!makeTarget(ldr, w, h, DXGI_FORMAT_R8G8B8A8_UNORM)) return false;
    if (!makeTarget(reactive, w, h, DXGI_FORMAT_R8_UNORM)) return false;
    if (!makeTarget(ssaoRaw, w / 2, h / 2, DXGI_FORMAT_R8_UNORM)) return false;
    if (!makeTarget(ssaoBlur, w / 2, h / 2, DXGI_FORMAT_R8_UNORM)) return false;
    if (!makeTarget(ssrT, w / 2, h / 2, DXGI_FORMAT_R16G16B16A16_FLOAT)) return false;
    if (!makeTarget(shaftT, w / 2, h / 2, DXGI_FORMAT_R11G11B10_FLOAT)) return false;
    int bw = w / 2, bh = h / 2;
    for (int i = 0; i < kBloomLevels; i++) {
        if (!makeTarget(bloom[i], bw, bh, DXGI_FORMAT_R11G11B10_FLOAT)) return false;
        bw /= 2;
        bh /= 2;
    }
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = w;
    d.Height = h;
    d.MipLevels = 1;
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R32_TYPELESS;
    d.SampleDesc.Count = 1;
    d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    CHECK(dev->CreateTexture2D(&d, nullptr, &depthTex));
    D3D11_DEPTH_STENCIL_VIEW_DESC dv = {};
    dv.Format = DXGI_FORMAT_D32_FLOAT;
    dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
    CHECK(dev->CreateDepthStencilView(depthTex, &dv, &depthDsv));
    dv.Flags = D3D11_DSV_READ_ONLY_DEPTH;
    CHECK(dev->CreateDepthStencilView(depthTex, &dv, &depthReadDsv));
    D3D11_SHADER_RESOURCE_VIEW_DESC sv = {};
    sv.Format = DXGI_FORMAT_R32_FLOAT;
    sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
    sv.Texture2D.MipLevels = 1;
    CHECK(dev->CreateShaderResourceView(depthTex, &sv, &depthSrv));
    return true;
}

void Renderer::releaseTargets() {
    ctx->OMSetRenderTargets(0, nullptr, nullptr);
    release(backRtv);
    auto rel = [](Target& t) { release(t.srv); release(t.rtv); release(t.tex); };
    rel(gAlbedo); rel(gNormal); rel(gEmissive); rel(hdr); rel(ldr); rel(reactive); rel(ssaoRaw); rel(ssaoBlur); rel(ssrT); rel(shaftT);
    rel(history[0]); rel(history[1]);
    for (auto& b : bloom) rel(b);
    release(depthSrv);
    release(depthDsv);
    release(depthReadDsv);
    release(depthTex);
}

bool Renderer::createShadowMap(int size) {
    release(shadowSrv);
    for (auto& d : shadowDsv) release(d);
    release(shadowTex);
    shadowSize = size;
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = d.Height = size;
    d.MipLevels = 1;
    d.ArraySize = kCascades;
    d.Format = DXGI_FORMAT_R32_TYPELESS;
    d.SampleDesc.Count = 1;
    d.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;
    CHECK(dev->CreateTexture2D(&d, nullptr, &shadowTex));
    for (int i = 0; i < kCascades; i++) {
        D3D11_DEPTH_STENCIL_VIEW_DESC dv = {};
        dv.Format = DXGI_FORMAT_D32_FLOAT;
        dv.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2DARRAY;
        dv.Texture2DArray.FirstArraySlice = i;
        dv.Texture2DArray.ArraySize = 1;
        CHECK(dev->CreateDepthStencilView(shadowTex, &dv, &shadowDsv[i]));
    }
    D3D11_SHADER_RESOURCE_VIEW_DESC sv = {};
    sv.Format = DXGI_FORMAT_R32_FLOAT;
    sv.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2DARRAY;
    sv.Texture2DArray.MipLevels = 1;
    sv.Texture2DArray.ArraySize = kCascades;
    CHECK(dev->CreateShaderResourceView(shadowTex, &sv, &shadowSrv));
    return true;
}

void Renderer::resize(int w, int h) {
    if (!swap || (w == backW && h == backH) || w <= 0 || h <= 0) return;
    releaseTargets();
    backW = w;
    backH = h;
    HRESULT hr = swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, 0);
    if (FAILED(hr)) logf("ResizeBuffers fallita 0x%08lx", (unsigned long)hr);
    createTargets();
}

void Renderer::applySettings(const GraphicsSettings& s) {
    bool rescale = s.renderScale != cfg.renderScale;
    if (s.taa != cfg.taa || s.ssr != cfg.ssr) historyValid = false;
    cfg = s;
    if (!loaded) return;
    if ((cfg.cartoon ? 1 : 0) != texSet) useTextureSet(cfg.cartoon ? 1 : 0, {});
    if (rescale) {
        releaseTargets();
        createTargets();
    }
    int want = cfg.shadows <= 1 ? 1024 : (cfg.shadows == 2 ? 2048 : 3072);
    if (want != shadowSize) createShadowMap(want);
}

Renderer::GpuMesh Renderer::upload(const MeshData& m) {
    GpuMesh g;
    if (m.v.empty() || m.i.empty()) return g;
    D3D11_BUFFER_DESC d = {};
    D3D11_SUBRESOURCE_DATA init = {};
    d.Usage = D3D11_USAGE_IMMUTABLE;
    d.ByteWidth = (UINT)(m.v.size() * sizeof(Vertex));
    d.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    init.pSysMem = m.v.data();
    if (FAILED(dev->CreateBuffer(&d, &init, &g.vb))) return g;
    d.ByteWidth = (UINT)(m.i.size() * sizeof(uint32_t));
    d.BindFlags = D3D11_BIND_INDEX_BUFFER;
    init.pSysMem = m.i.data();
    if (FAILED(dev->CreateBuffer(&d, &init, &g.ib))) return g;
    g.count = (UINT)m.i.size();
    return g;
}

void Renderer::clearStatic() {
    for (auto& c : chunks) { release(c.mesh.vb); release(c.mesh.ib); }
    chunks.clear();
    for (auto& m : modules) { release(m.mesh.vb); release(m.mesh.ib); }
    modules.clear();
    buckets.clear();
    bucketIndex.clear();
    moduleDraws.clear();
}

int Renderer::addModule(const MeshData& mesh, float range, bool castsShadow, float minRange) {
    Module m{upload(mesh), range, minRange, castsShadow};
    for (const Vertex& v : mesh.v)
        if ((v.mat & 255) == MAT_LEAF) { m.cutout = true; break; }
    modules.push_back(m);
    moduleDraws.resize(modules.size());
    return (int)modules.size() - 1;
}

void Renderer::addStaticInstance(int module, const Mat4& world, const Vec3& tint, float emissive, float anchorX, float anchorZ) {
    if (module < 0 || module >= (int)modules.size()) return;
    const float size = 64.0f;
    const Vec3 p(world.m[3][0], world.m[3][1], world.m[3][2]);
    const int cx = (int)std::floor(anchorX / size), cz = (int)std::floor(anchorZ / size);
    const int key = cz * 4096 + cx;
    auto it = std::lower_bound(bucketIndex.begin(), bucketIndex.end(), std::make_pair(key, 0),
                               [](const std::pair<int, int>& a, const std::pair<int, int>& b) { return a.first < b.first; });
    if (it == bucketIndex.end() || it->first != key) {
        buckets.push_back({cx * size, cz * size, (cx + 1) * size, (cz + 1) * size, p.y, p.y + 4.0f, {}});
        it = bucketIndex.insert(it, {key, (int)buckets.size() - 1});
    }
    Bucket& b = buckets[it->second];
    b.y0 = minf(b.y0, p.y - 2.0f);
    b.y1 = maxf(b.y1, p.y + 14.0f);
    Instance in;
    in.world = world;
    set4(in.color, tint, 1.0f);
    in.params[0] = -1;
    in.params[1] = emissive;
    in.params[2] = in.params[3] = -1;
    b.items.push_back({module, in});
}

void Renderer::addStatic(const MeshData& mesh, const Material& mat, int lod, const float* cell) {
    if (mesh.v.empty()) return;
    Chunk c;
    c.mat = mat;
    c.lod = cell ? lod : 0;
    if (cell)
        for (int k = 0; k < 4; k++) c.cell[k] = cell[k];
    c.lo = c.hi = mesh.v[0].p;
    for (const Vertex& v : mesh.v) {
        c.lo = {minf(c.lo.x, v.p.x), minf(c.lo.y, v.p.y), minf(c.lo.z, v.p.z)};
        c.hi = {maxf(c.hi.x, v.p.x), maxf(c.hi.y, v.p.y), maxf(c.hi.z, v.p.z)};
    }
    c.mesh = upload(mesh);
    chunks.push_back(c);
}

// ---------------------------------------------------------------- Erba

void Renderer::buildGrassMesh() {
    std::vector<GrassVert> v;
    Rng rng(4711);
    for (int b = 0; b < 9; b++) {
        float a = rng.range(0, TAU), rad = std::sqrt(rng.f()) * 0.16f;
        Vec3 base(std::cos(a) * rad, -0.02f, std::sin(a) * rad);
        float yaw = rng.range(0, TAU), height = rng.range(0.20f, 0.46f), width = rng.range(0.008f, 0.017f);
        Vec3 side = yawRight(yaw), lean = yawDir(yaw) * rng.range(0.03f, 0.17f);
        const int seg = 3;
        auto point = [&](int k) {
            float t = k / (float)seg;
            return base + lean * (t * t) + Vec3(0, height * (t - 0.12f * t * t), 0);
        };
        for (int k = 0; k < seg; k++) {
            float t0 = k / (float)seg, t1 = (k + 1) / (float)seg;
            Vec3 p0 = point(k), p1 = point(k + 1);
            float w0 = width * (1 - t0 * 0.85f), w1 = width * (1 - t1 * 0.85f);
            Vec3 n = normalize(cross(side, p1 - p0));
            GrassVert a0{p0 - side * w0, n, t0}, a1{p0 + side * w0, n, t0}, b0{p1 - side * w1, n, t1}, b1{p1 + side * w1, n, t1};
            v.insert(v.end(), {a0, a1, b1});
            if (k == seg - 1) v.back() = {p1, n, t1};
            else v.insert(v.end(), {a0, b1, b0});
        }
    }
    D3D11_BUFFER_DESC d = {};
    d.ByteWidth = (UINT)(v.size() * sizeof(GrassVert));
    d.Usage = D3D11_USAGE_IMMUTABLE;
    d.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA init = {v.data(), 0, 0};
    if (SUCCEEDED(dev->CreateBuffer(&d, &init, &grassMeshVb))) grassMeshCount = (UINT)v.size();
}

void Renderer::setGrass(const std::vector<GrassBlade>& blades) {
    release(grassInstVb);
    grassCells.clear();
    if (blades.empty() || !dev) return;
    const float cell = 8.0f;
    Rng rng(99);
    struct Item { int key; uint32_t order; GrassBlade g; };
    std::vector<Item> items;
    items.reserve(blades.size());
    for (const GrassBlade& g : blades) {
        int key = (int)std::floor(g.pos.z / cell) * 1000 + (int)std::floor(g.pos.x / cell) + 500;
        items.push_back({key, rng.next(), g});
    }
    // Ordine casuale dentro la cella: disegnarne solo una parte dirada in modo uniforme.
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
        return a.key != b.key ? a.key < b.key : a.order < b.order;
    });
    std::vector<GrassBlade> sorted;
    sorted.reserve(items.size());
    for (size_t i = 0; i < items.size(); i++) {
        const GrassBlade& g = items[i].g;
        if (i == 0 || items[i].key != items[i - 1].key)
            grassCells.push_back({(UINT)i, 0, g.pos, g.pos});
        GrassCell& c = grassCells.back();
        c.count++;
        c.lo = {minf(c.lo.x, g.pos.x - 0.4f), minf(c.lo.y, g.pos.y), minf(c.lo.z, g.pos.z - 0.4f)};
        c.hi = {maxf(c.hi.x, g.pos.x + 0.4f), maxf(c.hi.y, g.pos.y + 0.7f), maxf(c.hi.z, g.pos.z + 0.4f)};
        sorted.push_back(g);
    }
    D3D11_BUFFER_DESC d = {};
    d.ByteWidth = (UINT)(sorted.size() * sizeof(GrassBlade));
    d.Usage = D3D11_USAGE_IMMUTABLE;
    d.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    D3D11_SUBRESOURCE_DATA init = {sorted.data(), 0, 0};
    if (FAILED(dev->CreateBuffer(&d, &init, &grassInstVb))) grassCells.clear();
}

// ---------------------------------------------------------------- Raccolta della scena

static float halton(unsigned i, unsigned base) {
    float f = 1, r = 0;
    while (i > 0) {
        f /= base;
        r += f * (i % base);
        i /= base;
    }
    return r;
}

void Renderer::begin(const Camera& c, const Environment& e) {
    cam = c;
    env = e;
    env.sunDir = normalize(env.sunDir);
    for (int i = 0; i < MESH_COUNT; i++) { opaque[i].clear(); glows[i].clear(); }
    veils.clear();
    skinDraws.clear();
    dynamic.v.clear();
    dynamic.i.clear();
    lights.clear();
    particles.clear();
    ui.clear();
    imageRuns.clear();
    view = lookAtLH(cam.eye, cam.target, {0, 1, 0});
    proj = perspectiveLH(cam.fovY, (float)backW / (float)std::max(backH, 1), 0.2f, 2200.0f);
    viewProj = view * proj;
    projJitter = proj;
    if (cfg.taa && hdr.w > 0) {
        unsigned k = frameIndex % 8 + 1;
        projJitter.m[2][0] += (halton(k, 2) - 0.5f) * 2.0f / hdr.w;
        projJitter.m[2][1] -= (halton(k, 3) - 0.5f) * 2.0f / hdr.h;
    }
    viewProjJitter = view * projJitter;
}

void Renderer::draw(MeshId id, const Mat4& world, const Vec3& color, const Material& mat) {
    Instance in;
    in.world = world;
    set4(in.color, color, 1.0f);
    in.params[0] = (float)mat.id;
    in.params[1] = mat.emissive;
    in.params[2] = mat.rough;
    in.params[3] = mat.metal;
    opaque[id].push_back(in);
}
void Renderer::dynamicMesh(const MeshData& mesh) {
    uint32_t base = (uint32_t)dynamic.v.size();
    dynamic.v.insert(dynamic.v.end(), mesh.v.begin(), mesh.v.end());
    for (uint32_t i : mesh.i) dynamic.i.push_back(base + i);
}
int Renderer::addSkinned(const SkinnedMesh& mesh) {
    if (!dev || mesh.v.empty() || mesh.i.empty()) return -1;
    std::vector<std::wstring> paths;
    for (const SkinPart& p : mesh.parts)
        for (const std::wstring* path : {&p.texture, &p.normal})
            if (!path->empty()) paths.push_back(*path);
    loadCharTextures(paths);

    SkinGpu g;
    D3D11_BUFFER_DESC d = {};
    D3D11_SUBRESOURCE_DATA init = {};
    d.Usage = D3D11_USAGE_IMMUTABLE;
    d.ByteWidth = (UINT)(mesh.v.size() * sizeof(SkinVertex));
    d.BindFlags = D3D11_BIND_VERTEX_BUFFER;
    init.pSysMem = mesh.v.data();
    if (FAILED(dev->CreateBuffer(&d, &init, &g.vb))) return -1;
    d.ByteWidth = (UINT)(mesh.i.size() * sizeof(uint32_t));
    d.BindFlags = D3D11_BIND_INDEX_BUFFER;
    init.pSysMem = mesh.i.data();
    if (FAILED(dev->CreateBuffer(&d, &init, &g.ib))) {
        release(g.vb);
        return -1;
    }
    if (!mesh.morphs.empty()) {   // gli spostamenti del viso, letti dal vertex shader
        D3D11_BUFFER_DESC b = {};
        b.ByteWidth = (UINT)(mesh.morphs.size() * sizeof(Vec3));
        b.Usage = D3D11_USAGE_IMMUTABLE;
        b.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        b.MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED;
        b.StructureByteStride = sizeof(Vec3);
        D3D11_SUBRESOURCE_DATA data = {};
        data.pSysMem = mesh.morphs.data();
        ID3D11Buffer* buffer = nullptr;
        if (SUCCEEDED(dev->CreateBuffer(&b, &data, &buffer))) {
            dev->CreateShaderResourceView(buffer, nullptr, &g.morphs);
            release(buffer);
        }
    }
    if (mesh.parts.empty()) g.parts.push_back({0, (UINT)mesh.i.size(), nullptr, nullptr, false, 0.8f, 0, 0});
    for (const SkinPart& p : mesh.parts)
        g.parts.push_back({p.first, p.count, charTexture(p.texture), charTexture(p.normal), p.cutout, p.rough, p.pale, p.grime, p.threshold, p.blur,
                           p.texture.find(L"\\clothes\\") != std::wstring::npos ? paintedTexture(p.texture) : nullptr,
                           p.texture.find(L"\\eyes\\") != std::wstring::npos ? 1.0f
                           : p.texture.find(L"\\eyebrows\\") != std::wstring::npos || p.texture.find(L"\\eyelashes\\") != std::wstring::npos ? 2.0f
                           : p.texture.find(L"\\skins\\") != std::wstring::npos ? 3.0f : 0.0f});
    skins.push_back(g);
    return (int)skins.size() - 1;
}
void Renderer::skinned(int id, const Mat4* bones, const Vec3* tints, float emissive, float ghost, const float* face) {
    if (id < 0 || id >= (int)skins.size()) return;
    SkinDraw d;
    for (int i = 0; i < kBones; i++) d.bones[i] = bones[i];
    for (int i = 0; i < TINT_COUNT; i++) set4(d.tints[i], tints ? tints[i] : Vec3(1, 1, 1), 1.0f);
    d.params[0] = emissive;
    d.params[1] = ghost;
    d.params[2] = d.params[3] = 0;
    for (int i = 0; i < kFaceMorphs; i++) d.face[i] = face && skins[id].morphs ? face[i] : 0.0f;
    d.mesh = id;
    skinDraws.push_back(d);
}
void Renderer::drawSkins(bool shadow) {
    if (skinDraws.empty()) return;
    ctx->IASetInputLayout(ilSkin);
    ctx->VSSetShader(shadow ? vsSkinShadow : vsSkin, nullptr, 0);
    ctx->VSSetConstantBuffers(2, 1, &cbSkin);
    float pass[16] = {0, 1, 0, 0};   // nel G-buffer: oggetto in movimento; p1 per le parti con texture
    for (const SkinDraw& d : skinDraws) {
        upload_(ctx, cbSkin, &d, kBones * sizeof(Mat4) + (TINT_COUNT + 1) * 16 + kFaceMorphs * sizeof(float));
        const SkinGpu& m = skins[d.mesh];
        ctx->VSSetShaderResources(12, 1, &m.morphs);
        UINT stride = sizeof(SkinVertex), off = 0;
        ctx->IASetVertexBuffers(0, 1, &m.vb, &stride, &off);
        ctx->IASetIndexBuffer(m.ib, DXGI_FORMAT_R32_UINT, 0);
        for (const SkinPartGpu& p : m.parts) {
            if (shadow) {
                const bool cut = p.cutout && p.texture;
                ctx->PSSetShader(cut ? psSkinCut : nullptr, nullptr, 0);
                if (cut) ctx->PSSetShaderResources(2, 1, &p.texture);
            } else if (p.texture) {
                pass[4] = p.rough;
                pass[5] = p.cutout ? p.threshold : 0.0f;
                pass[6] = p.normal ? 1.0f : 0.0f;
                pass[7] = p.pale;
                pass[8] = p.grime;
                const bool repaint = p.painted && cfg.cartoon;
                pass[9] = repaint ? 0.0f : p.blur;
                pass[10] = p.painted ? 1.0f : 0.0f;   // e un vestito: ha la sua trama
                pass[11] = p.drawn;
                upload_(ctx, cbPass, pass, sizeof(pass));
                ID3D11ShaderResourceView* srvs[2] = {repaint ? p.painted : p.texture, p.normal};
                ctx->PSSetShaderResources(2, 2, srvs);
                ctx->PSSetShader(psSkinTex, nullptr, 0);
            } else {
                ctx->PSSetShader(psGeo, nullptr, 0);
            }
            ctx->DrawIndexed(p.count, p.first, 0);
        }
    }
    if (shadow) ctx->PSSetShader(nullptr, nullptr, 0);
}void Renderer::glow(MeshId id, const Mat4& world, const Vec3& color, float intensity) {
    Instance in;
    in.world = world;
    set4(in.color, color, 1.0f);
    in.params[0] = 0;
    in.params[1] = intensity;
    // Anelli e dischi a terra coprono un po' il fondo, per restare leggibili anche alla luce.
    in.params[2] = (id == MESH_RING || id == MESH_DISC) ? 0.65f : (id == MESH_CONE ? -2.0f : -1.0f);
    in.params[3] = -1;
    glows[id].push_back(in);
}
void Renderer::veil(const Mat4& world, const Vec3& color, float alpha) {
    Instance in;
    in.world = world;
    set4(in.color, color, 1.0f);
    in.params[0] = 0;
    in.params[1] = alpha;
    in.params[2] = in.params[3] = -1;
    veils.push_back(in);
}
void Renderer::light(const Vec3& pos, const Vec3& color, float radius) {
    lights.push_back({pos, color, radius});
}
void Renderer::particle(const Vec3& pos, float size, const Vec3& color, float alpha, bool additive) {
    Sprite s;
    s.pos = pos;
    s.width = s.height = size;
    s.color = color;
    s.alpha = alpha;
    s.additive = additive;
    sprite(s);
}

void Renderer::sprite(const Sprite& s) {
    if ((int)particles.size() + 6 > kMaxParticles * 6 || s.alpha <= 0.001f) return;
    const Vec3 fwd = normalize(cam.target - cam.eye);
    Vec3 right = normalize(cross({0, 1, 0}, fwd));
    Vec3 up = normalize(cross(fwd, right));
    Vec3 centre = s.pos;
    float w = s.width * 0.5f, h = s.height * 0.5f;
    if (s.upright) {   // le fiamme stanno dritte nel mondo, girate verso chi guarda
        up = {0, 1, 0};
        centre = s.pos + up * h;
    } else if (length(s.axis) > 1e-5f) {   // scia: la testa e in pos, la coda dietro
        const Vec3 view = normalize(s.pos - cam.eye);
        Vec3 along = s.axis - view * dot(s.axis, view);
        const float shown = length(along) / length(s.axis);
        if (shown > 0.05f) {
            right = normalize(along);
            up = normalize(cross(view, right));
            w = maxf(s.width * shown, s.height) * 0.5f;   // vista di punta si accorcia, fino a un tondo
        }
        centre = s.pos - right * (w - h * 0.5f);
    } else if (s.rot != 0) {
        const float cs = std::cos(s.rot), sn = std::sin(s.rot);
        const Vec3 r0 = right, u0 = up;
        right = r0 * cs + u0 * sn;
        up = u0 * cs - r0 * sn;
    }
    right = right * w;
    up = up * h;
    const float a = s.additive ? -s.alpha : s.alpha;
    auto v = [&](const Vec3& p, float u, float vv) {
        return PVertex{p, u, vv, {s.color.x, s.color.y, s.color.z, a}, {(float)s.shape, s.seed, s.age, s.extra}};
    };
    const PVertex q[4] = {v(centre - right + up, 0, 0), v(centre + right + up, 1, 0), v(centre + right - up, 1, 1), v(centre - right - up, 0, 1)};
    for (int k : {0, 1, 2, 0, 2, 3}) particles.push_back(q[k]);
}

void Renderer::ribbon(const Vec3 p[4], float u0, float u1, const Vec3& color, float alpha, int shape, float seed) {
    if ((int)particles.size() + 6 > kMaxParticles * 6 || alpha <= 0.001f) return;
    auto v = [&](int i, float u, float vv) {
        return PVertex{p[i], u, vv, {color.x, color.y, color.z, alpha}, {(float)shape, seed, 0.0f, 0.0f}};
    };
    const PVertex q[4] = {v(0, u0, 0), v(1, u1, 0), v(3, u1, 1), v(2, u0, 1)};
    for (int k : {0, 1, 2, 0, 2, 3}) particles.push_back(q[k]);
}

void Renderer::drawMesh(const GpuMesh& m, UINT instances, UINT first) {
    if (!m.vb || !m.ib || instances == 0) return;
    ID3D11Buffer* b[2] = {m.vb, vbInstances};
    UINT stride[2] = {sizeof(Vertex), sizeof(Instance)}, off[2] = {0, 0};
    ctx->IASetVertexBuffers(0, 2, b, stride, off);
    ctx->IASetIndexBuffer(m.ib, DXGI_FORMAT_R32_UINT, 0);
    ctx->DrawIndexedInstanced(m.count, instances, 0, 0, first);
}

// Scarta i blocchi completamente fuori dal volume di vista.
static bool visible(const Vec3& lo, const Vec3& hi, const Mat4& vp, bool nearPlane = true) {
    int out[6] = {0, 0, 0, 0, 0, 0};
    for (int i = 0; i < 8; i++) {
        Vec3 p((i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z);
        float x = p.x * vp.m[0][0] + p.y * vp.m[1][0] + p.z * vp.m[2][0] + vp.m[3][0];
        float y = p.x * vp.m[0][1] + p.y * vp.m[1][1] + p.z * vp.m[2][1] + vp.m[3][1];
        float z = p.x * vp.m[0][2] + p.y * vp.m[1][2] + p.z * vp.m[2][2] + vp.m[3][2];
        float w = p.x * vp.m[0][3] + p.y * vp.m[1][3] + p.z * vp.m[2][3] + vp.m[3][3];
        out[0] += x < -w; out[1] += x > w; out[2] += y < -w; out[3] += y > w; out[4] += nearPlane && z < 0; out[5] += z > w;
    }
    for (int k = 0; k < 6; k++)
        if (out[k] == 8) return false;
    return true;
}

void Renderer::fullscreen(ID3D11PixelShader* ps, ID3D11RenderTargetView* rtv, int w, int h,
                          ID3D11ShaderResourceView* const* srvs, int count, const float* params, ID3D11BlendState* blend) {
    ID3D11ShaderResourceView* none[11] = {};
    ctx->PSSetShaderResources(0, 11, none);
    ctx->OMSetRenderTargets(1, &rtv, nullptr);
    D3D11_VIEWPORT vp = {0, 0, (float)w, (float)h, 0, 1};
    ctx->RSSetViewports(1, &vp);
    float zero[16] = {};
    upload_(ctx, cbPass, params ? params : zero, 64);
    ctx->IASetInputLayout(nullptr);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    ctx->VSSetShader(vsPost, nullptr, 0);
    ctx->PSSetShader(ps, nullptr, 0);
    if (count) ctx->PSSetShaderResources(0, count, srvs);
    float bf[4] = {0, 0, 0, 0};
    ctx->OMSetBlendState(blend, bf, 0xFFFFFFFF);
    ctx->OMSetDepthStencilState(dsOff, 0);
    ctx->RSSetState(rsSolid);
    ctx->Draw(3, 0);
}

// ---------------------------------------------------------------- Misure dei tempi GPU

void Renderer::timerBegin() {
    TimerSet& t = timers[timerSlot];
    if (!t.disjoint) return;
    if (t.pending) {
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT dj = {};
        while (ctx->GetData(t.disjoint, &dj, sizeof(dj), 0) == S_FALSE) Sleep(0);
        UINT64 prev = 0;
        while (ctx->GetData(t.mark[0], &prev, sizeof(prev), 0) == S_FALSE) Sleep(0);
        gpuTimes.clear();
        for (int i = 1; i < t.count; i++) {
            UINT64 v = 0;
            while (ctx->GetData(t.mark[i], &v, sizeof(v), 0) == S_FALSE) Sleep(0);
            if (!dj.Disjoint && dj.Frequency) gpuTimes.push_back({t.names[i], (float)((v - prev) * 1000.0 / dj.Frequency)});
            prev = v;
        }
        t.pending = false;
    }
    ctx->Begin(t.disjoint);
    ctx->End(t.mark[0]);
    t.count = 1;
}
void Renderer::timerMark(const char* name) {
    TimerSet& t = timers[timerSlot];
    if (!t.disjoint || t.count >= kMaxMarks) return;
    ctx->End(t.mark[t.count]);
    t.names[t.count++] = name;
}
void Renderer::timerEnd() {
    TimerSet& t = timers[timerSlot];
    if (!t.disjoint) return;
    ctx->End(t.disjoint);
    t.pending = true;
    timerSlot = (timerSlot + 1) % 4;
}

void Renderer::finish() {
    if (!dev) return;
    D3D11_QUERY_DESC q = {D3D11_QUERY_EVENT, 0};
    ID3D11Query* query = nullptr;
    if (FAILED(dev->CreateQuery(&q, &query))) return;
    ctx->End(query);
    BOOL ready = FALSE;
    while (ctx->GetData(query, &ready, sizeof(ready), 0) == S_FALSE) Sleep(0);
    query->Release();
}

// ---------------------------------------------------------------- Costanti del fotogramma

// Ruota i coefficienti SH (asse polare verso l'alto) come se il cielo venisse ruotato di 'a' attorno alla verticale.
static void rotateSh(const Vec3 in[9], float a, Vec3 out[9]) {
    float c = std::cos(a), s = std::sin(a), c2 = std::cos(2 * a), s2 = std::sin(2 * a);
    out[0] = in[0];
    out[1] = in[1] * c + in[3] * s;
    out[2] = in[2];
    out[3] = in[3] * c - in[1] * s;
    out[5] = in[5] * c + in[7] * s;
    out[7] = in[7] * c - in[5] * s;
    out[4] = in[4] * c2 + in[8] * s2;
    out[8] = in[8] * c2 - in[4] * s2;
    out[6] = in[6];
}

void Renderer::updateFrameConstants(int lightCount) {
    static FrameCB f;
    f = FrameCB{};
    f.viewProj = viewProjJitter;
    f.viewProjClean = viewProj;
    f.prevViewProj = historyValid ? prevViewProj : viewProj;
    f.invViewProj = inverse(viewProjJitter);
    f.view = view;
    f.proj = projJitter;

    // Cascate: sfera che racchiude ogni fetta del volume di vista (stabile anche quando la camera ruota).
    float tanH = std::tan(cam.fovY * 0.5f), aspect = (float)backW / (float)std::max(backH, 1);
    float k2 = tanH * tanH * (1 + aspect * aspect);
    const float splits[4] = {0.15f, 10.0f, 32.0f, cfg.shadows >= 3 ? 170.0f : 120.0f};
    Vec3 fwd = normalize(cam.target - cam.eye);
    Mat4 lv = lookAtLH(env.sunDir * 150.0f, {0, 0, 0}, {0, 1, 0});
    for (int c = 0; c < kCascades; c++) {
        float n = splits[c], fa = splits[c + 1];
        float cz = (fa + n) * (1 + k2) * 0.5f, radius;
        if (cz >= fa) { cz = fa; radius = fa * std::sqrt(k2); }
        else radius = std::sqrt((fa - cz) * (fa - cz) + fa * fa * k2);
        radius = std::ceil(radius * 4) / 4;
        Vec3 lc = transformPoint(cam.eye + fwd * cz, lv);
        float texel = 2 * radius / (float)std::max(shadowSize, 1);
        lc.x = std::floor(lc.x / texel) * texel;
        lc.y = std::floor(lc.y / texel) * texel;
        Mat4 lp = translation({-lc.x, -lc.y, -lc.z + radius + 60.0f}) * orthoLH(2 * radius, 2 * radius, 0.0f, 2 * radius + 75.0f);
        shadowVP[c] = lv * lp;
        f.shadowVP[c] = shadowVP[c];
    }
    f.cascade[0] = splits[1];
    f.cascade[1] = splits[2];
    f.cascade[2] = splits[3];
    f.cascade[3] = 1.0f / (float)std::max(shadowSize, 1);

    set4(f.camPos, cam.eye, env.time);
    set4(f.sunDir, env.sunDir, cfg.shadows > 0 ? 1.0f : 0.0f);
    set4(f.sunColor, env.sunColor, cfg.fog ? env.fogDensity : 0.0f);
    set4(f.fogColor, env.fogColor, env.wetness);
    set4(f.skyTint, env.skyTint, env.skyBlend);

    float yaw = yawOf(env.sunDir);
    float aA = yawOf(skies[env.skyA].sunDir) - yaw, aB = yawOf(skies[env.skyB].sunDir) - yaw;
    f.skyRot[0] = std::cos(aA);
    f.skyRot[1] = std::sin(aA);
    f.skyRot[2] = std::cos(aB);
    f.skyRot[3] = std::sin(aB);
    Vec3 shA[9], shB[9];
    rotateSh(skies[env.skyA].sh, aA, shA);
    rotateSh(skies[env.skyB].sh, aB, shB);
    for (int i = 0; i < 9; i++) set4(f.sh[i], lerp3(shA[i], shB[i], env.skyBlend), 0);

    f.screen[0] = (float)hdr.w;
    f.screen[1] = (float)hdr.h;
    f.screen[2] = 1.0f / hdr.w;
    f.screen[3] = 1.0f / hdr.h;
    f.flags[0] = (float)lightCount;
    f.flags[1] = cfg.textures ? 1.0f : 0.0f;
    f.flags[2] = cfg.parallax ? 1.0f : 0.0f;
    f.flags[3] = cfg.taa ? (float)(frameIndex % 64) : 0.0f;
    f.ambient[0] = env.ambient;
    f.ambient[1] = env.night;
    f.ambient[2] = cfg.wear ? 1.0f : 0.0f;
    f.ambient[3] = cfg.rooms ? 1.0f : 0.0f;
    f.options[0] = cfg.foliage ? 1.0f : 0.0f;
    f.options[1] = cfg.cartoon ? 1.0f : 0.0f;
    const bool painted = texSet == 1;
    f.options[2] = painted ? 1.0f : 0.0f;
    if (cfg.cartoon) f.sunColor[3] *= 0.6f;   // aria piu limpida: i contorni si leggono anche lontano

    for (int i = 0; i < lightCount; i++) {
        set4(f.lightPos[i], lights[i].pos, lights[i].radius);
        set4(f.lightCol[i], lights[i].color, 0);
    }
    for (int m = 0; m < MAT_COUNT; m++) {
        const MatDef& d = kMats[m];
        const int layer = painted ? kPaint[m].layer : d.layer;
        f.matA[m][0] = (float)layer;
        f.matA[m][1] = painted ? kPaint[m].scale : d.scale;
        f.matA[m][2] = d.metal;
        f.matA[m][3] = d.roughMul;
        f.matB[m][0] = painted ? kPaint[m].normal : d.normal;
        f.matB[m][1] = painted ? kPaint[m].recolor : d.recolor;
        f.matB[m][2] = d.parallax;
        f.matB[m][3] = d.roughAdd;
        set4(f.matC[m], layer >= 0 ? avgColor[texSet][layer] : Vec3(1, 1, 1), d.wet);
    }
    upload_(ctx, cbFrame, &f, sizeof(f));
}

// ---------------------------------------------------------------- Disegno del fotogramma

void Renderer::render(const PostFx& fx) {
    if (!loaded || !hdr.rtv) return;
    float bf[4] = {0, 0, 0, 0};
    if (length(cam.eye - prevEye) > 6.0f) historyValid = false;
    timerBegin();

    // ---- Buffer delle istanze: la prima è l'identità (geometria dinamica), poi una per blocco statico.
    static std::vector<Instance> all;
    all.clear();
    Instance ident;
    ident.world = identity();
    set4(ident.color, {1, 1, 1}, 1);
    ident.params[0] = -1;
    ident.params[1] = 0;
    ident.params[2] = ident.params[3] = -1;
    all.push_back(ident);
    // Ogni cella ha la versione da vicino e quella da lontano: se ne disegna sempre una sola.
    auto rectDistance = [&](float x0, float z0, float x1, float z1) {
        const float dx = maxf(0.0f, maxf(x0 - cam.eye.x, cam.eye.x - x1)), dz = maxf(0.0f, maxf(z0 - cam.eye.z, cam.eye.z - z1));
        return std::sqrt(dx * dx + dz * dz);
    };
    const float nearLimit = 85.0f;
    auto wanted = [&](const Chunk& c) {
        if (c.lod == 0) return true;
        const bool isNear = rectDistance(c.cell[0], c.cell[1], c.cell[2], c.cell[3]) < nearLimit;
        return isNear == (c.lod == 1);
    };
    for (long long& s : statTriangles) s = 0;
    // Pezzi ripetuti: solo le celle a portata; quelle vicine anche se fuori vista, perche fanno ombra.
    for (auto& v : moduleDraws) v.clear();
    float farthest = 0;
    for (const Module& m : modules) farthest = maxf(farthest, m.range);
    for (const Bucket& b : buckets) {
        const float d = rectDistance(b.x0, b.z0, b.x1, b.z1);
        if (d > farthest) continue;
        if (d > 45.0f && !visible({b.x0 - 2, b.y0, b.z0 - 2}, {b.x1 + 2, b.y1, b.z1 + 2}, viewProj)) continue;
        for (const auto& item : b.items)
            if (d < modules[item.first].range && d >= modules[item.first].minRange) moduleDraws[item.first].push_back(item.second);
    }
    std::vector<UINT> chunkInst(chunks.size());
    for (size_t i = 0; i < chunks.size(); i++) {
        Instance in = ident;
        in.params[1] = chunks[i].mat.emissive;
        in.params[2] = chunks[i].mat.rough;
        in.params[3] = chunks[i].mat.metal;
        chunkInst[i] = (UINT)all.size();
        all.push_back(in);
    }
    UINT opFirst[MESH_COUNT], opCount[MESH_COUNT], glFirst[MESH_COUNT], glCount[MESH_COUNT];
    auto append = [&](const std::vector<Instance>& v, UINT& first, UINT& count) {
        first = (UINT)all.size();
        count = (UINT)std::min<size_t>(v.size(), (size_t)kMaxInstances - all.size());
        all.insert(all.end(), v.begin(), v.begin() + count);
    };
    static std::vector<UINT> modFirst, modCount;
    modFirst.assign(modules.size(), 0);
    modCount.assign(modules.size(), 0);
    for (int i = 0; i < MESH_COUNT; i++) append(opaque[i], opFirst[i], opCount[i]);
    for (size_t i = 0; i < modules.size(); i++) append(moduleDraws[i], modFirst[i], modCount[i]);
    for (int i = 0; i < MESH_COUNT; i++) append(glows[i], glFirst[i], glCount[i]);
    UINT veilFirst, veilCount;
    append(veils, veilFirst, veilCount);
    upload_(ctx, vbInstances, all.data(), all.size() * sizeof(Instance));

    // ---- Geometria dinamica (mantelli, detriti) senza indici.
    static std::vector<Vertex> dyn;
    dyn.clear();
    for (size_t i = 0; i + 2 < dynamic.i.size() && (int)dyn.size() + 3 <= kMaxDynamicVerts; i += 3)
        for (int k = 0; k < 3; k++) dyn.push_back(dynamic.v[dynamic.i[i + k]]);
    if (!dyn.empty()) upload_(ctx, vbDynamic, dyn.data(), dyn.size() * sizeof(Vertex));
    auto drawDynamic = [&] {
        if (dyn.empty()) return;
        ID3D11Buffer* b[2] = {vbDynamic, vbInstances};
        UINT stride[2] = {sizeof(Vertex), sizeof(Instance)}, off[2] = {0, 0};
        ctx->IASetVertexBuffers(0, 2, b, stride, off);
        ctx->DrawInstanced((UINT)dyn.size(), 1, 0, 0);
    };

    // ---- Costanti (le luci più vicine alla camera).
    int lightCount = 0;
    if (cfg.dynamicLights) {
        Vec3 eye = cam.eye;
        auto rank = [eye](const LightRec& a) { return length(a.pos - eye) - a.radius * 2; };
        std::sort(lights.begin(), lights.end(), [&](const LightRec& a, const LightRec& b) { return rank(a) < rank(b); });
        lightCount = (int)std::min<size_t>(lights.size(), kMaxLights);
        if (lights.size() > (size_t)kMaxLights) {   // chi sta per uscire dal conto si spegne piano, senza scatti
            const float out = rank(lights[kMaxLights]);
            for (int i = 0; i < lightCount; i++) lights[i].color *= saturate((out - rank(lights[i])) / 4.0f);
        }
    }
    updateFrameConstants(lightCount);

    ID3D11ShaderResourceView* none[11] = {};
    ctx->PSSetShaderResources(0, 11, none);
    ID3D11SamplerState* smps[5] = {smpAniso, smpShadow, smpLinear, smpPoint, smpSky};
    ctx->PSSetSamplers(0, 5, smps);
    ID3D11Buffer* cbs[2] = {cbFrame, cbPass};
    ctx->VSSetConstantBuffers(0, 2, cbs);
    ctx->PSSetConstantBuffers(0, 2, cbs);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    float pass[16] = {};

    // ---- 1. Ombre a cascata
    if (cfg.shadows > 0) {
        D3D11_VIEWPORT vp = {0, 0, (float)shadowSize, (float)shadowSize, 0, 1};
        ctx->RSSetViewports(1, &vp);
        ctx->RSSetState(rsShadow);
        ctx->OMSetDepthStencilState(dsWrite, 0);
        ctx->PSSetShader(nullptr, nullptr, 0);
        for (int c = 0; c < kCascades; c++) {
            ctx->OMSetRenderTargets(0, nullptr, shadowDsv[c]);
            ctx->ClearDepthStencilView(shadowDsv[c], D3D11_CLEAR_DEPTH, 1.0f, 0);
            pass[0] = (float)c;
            upload_(ctx, cbPass, pass, sizeof(pass));
            ctx->IASetInputLayout(ilGeo);
            ctx->VSSetShader(vsShadow, nullptr, 0);
            for (size_t i = 0; i < chunks.size(); i++)
                if (wanted(chunks[i]) && visible(chunks[i].lo, chunks[i].hi, shadowVP[c], false)) {
                    drawMesh(chunks[i].mesh, 1, chunkInst[i]);
                    statTriangles[c] += chunks[i].mesh.count / 3;
                }
            if (c < kCascades - 1) {
                for (size_t i = 0; i < modules.size(); i++)
                    if (modules[i].shadow && !modules[i].cutout) drawMesh(modules[i].mesh, modCount[i], modFirst[i]);
                ctx->VSSetShader(vsLeafShadow, nullptr, 0);   // le chiome, con il loro ritaglio
                ctx->PSSetShader(psLeafShadow, nullptr, 0);
                for (size_t i = 0; i < modules.size(); i++)
                    if (modules[i].shadow && modules[i].cutout) drawMesh(modules[i].mesh, modCount[i], modFirst[i]);
                ctx->VSSetShader(vsShadow, nullptr, 0);
                ctx->PSSetShader(nullptr, nullptr, 0);
            }
            for (int i = 0; i < MESH_COUNT; i++)
                if (i != MESH_RING && i != MESH_DISC) drawMesh(prims[i], opCount[i], opFirst[i]);
            drawDynamic();
            drawSkins(true);
        }
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
    }
    timerMark("ombre");

    // ---- 2. G-buffer
    ID3D11RenderTargetView* mrt[3] = {gAlbedo.rtv, gNormal.rtv, gEmissive.rtv};
    ctx->OMSetRenderTargets(3, mrt, depthDsv);
    ctx->ClearDepthStencilView(depthDsv, D3D11_CLEAR_DEPTH, 1.0f, 0);
    D3D11_VIEWPORT vp = {0, 0, (float)hdr.w, (float)hdr.h, 0, 1};
    ctx->RSSetViewports(1, &vp);
    ctx->RSSetState(rsSolid);
    ctx->OMSetBlendState(bsOpaque, bf, 0xFFFFFFFF);
    ctx->OMSetDepthStencilState(dsWrite, 0);
    ID3D11ShaderResourceView* mats[2] = {albedoArray[texSet], nraArray[texSet]};
    ctx->PSSetShaderResources(0, 2, mats);
    ctx->IASetInputLayout(ilGeo);
    ctx->VSSetShader(vsGeo, nullptr, 0);
    ctx->PSSetShader(psGeo, nullptr, 0);
    pass[1] = 0;   // geometria ferma
    upload_(ctx, cbPass, pass, sizeof(pass));
    for (size_t i = 0; i < chunks.size(); i++) {
        if (!wanted(chunks[i]) || !visible(chunks[i].lo, chunks[i].hi, viewProj)) continue;
        drawMesh(chunks[i].mesh, 1, chunkInst[i]);
        statTriangles[3] += chunks[i].mesh.count / 3;
    }
    for (size_t i = 0; i < modules.size(); i++) {
        if (modules[i].cutout) continue;
        drawMesh(modules[i].mesh, modCount[i], modFirst[i]);
        statTriangles[4] += (long long)modules[i].mesh.count / 3 * modCount[i];
    }
    ctx->PSSetShader(psLeaf, nullptr, 0);
    for (size_t i = 0; i < modules.size(); i++) {
        if (!modules[i].cutout) continue;
        drawMesh(modules[i].mesh, modCount[i], modFirst[i]);
        statTriangles[4] += (long long)modules[i].mesh.count / 3 * modCount[i];
    }
    ctx->PSSetShader(psGeo, nullptr, 0);
    pass[1] = 1;   // personaggi, oggetti e stoffe
    upload_(ctx, cbPass, pass, sizeof(pass));
    for (int i = 0; i < MESH_COUNT; i++) drawMesh(prims[i], opCount[i], opFirst[i]);
    drawDynamic();
    drawSkins(false);

    if (cfg.grass > 0 && grassInstVb && grassMeshVb) {
        set4(pass + 4, env.pusher, 0);
        upload_(ctx, cbPass, pass, sizeof(pass));
        ctx->IASetInputLayout(ilGrass);
        ctx->VSSetShader(vsGrass, nullptr, 0);
        ctx->PSSetShader(psGrass, nullptr, 0);
        ID3D11Buffer* b[2] = {grassMeshVb, grassInstVb};
        UINT stride[2] = {sizeof(GrassVert), sizeof(GrassBlade)}, off[2] = {0, 0};
        ctx->IASetVertexBuffers(0, 2, b, stride, off);
        for (const GrassCell& c : grassCells) {
            float dist = lengthXZ((c.lo + c.hi) * 0.5f - cam.eye);
            if (dist > 62.0f || !visible(c.lo, c.hi, viewProj)) continue;
            float frac = cfg.grass >= 2 ? 1.0f : 0.45f;
            frac *= clampf(1.25f - dist / 50.0f, 0.18f, 1.0f);
            UINT count = (UINT)(c.count * frac);
            if (count) ctx->DrawInstanced(grassMeshCount, count, 0, c.first);
        }
    }
    ctx->OMSetRenderTargets(0, nullptr, nullptr);
    timerMark("geometria");

    // ---- 3. Occlusione ambientale
    float one[4] = {1, 1, 1, 1}, zero[4] = {0, 0, 0, 0};
    if (cfg.ssao) {
        ID3D11ShaderResourceView* a[2] = {depthSrv, gNormal.srv};
        fullscreen(psSsao, ssaoRaw.rtv, ssaoRaw.w, ssaoRaw.h, a, 2, nullptr, bsOpaque);
        ID3D11ShaderResourceView* b[2] = {ssaoRaw.srv, depthSrv};
        float p[16] = {1.0f / ssaoRaw.w, 1.0f / ssaoRaw.h};
        fullscreen(psSsaoBlur, ssaoBlur.rtv, ssaoBlur.w, ssaoBlur.h, b, 2, p, bsOpaque);
    } else {
        ctx->ClearRenderTargetView(ssaoBlur.rtv, one);
    }
    timerMark("occlusione");

    // ---- 4. Riflessi in screen space (sul fotogramma precedente)
    Target& cur = history[historyIndex];
    Target& prev = history[historyIndex ^ 1];
    if (cfg.ssr && historyValid) {
        ID3D11ShaderResourceView* a[3] = {depthSrv, gNormal.srv, prev.srv};
        float p[16] = {1.0f};
        fullscreen(psSsr, ssrT.rtv, ssrT.w, ssrT.h, a, 3, p, bsOpaque);
    } else {
        ctx->ClearRenderTargetView(ssrT.rtv, zero);
    }
    timerMark("riflessi");

    // ---- 5. Illuminazione
    {
        ID3D11ShaderResourceView* a[11] = {gAlbedo.srv, gNormal.srv, gEmissive.srv, depthSrv, shadowSrv, ssaoBlur.srv, ssrT.srv,
                                           skies[env.skyA].full, skies[env.skyB].full, skies[env.skyA].env, skies[env.skyB].env};
        fullscreen(psLight, hdr.rtv, hdr.w, hdr.h, a, 11, nullptr, bsOpaque);
    }
    timerMark("luce");

    // ---- 6. Fasci di luce nella nebbia
    if (cfg.volumetric && !cfg.cartoon && cfg.fog && cfg.shadows > 0 && env.shafts > 0) {
        ID3D11ShaderResourceView* a[5] = {depthSrv, nullptr, nullptr, nullptr, shadowSrv};
        float p[16] = {env.shafts * 0.028f};
        fullscreen(psShafts, shaftT.rtv, shaftT.w, shaftT.h, a, 5, p, bsOpaque);
        float q[16] = {1.0f / shaftT.w, 1.0f / shaftT.h};
        fullscreen(psShaftsApply, hdr.rtv, hdr.w, hdr.h, &shaftT.srv, 1, q, bsAdd);
    }
    timerMark("volumetrica");

    // ---- 7. Trasparenze: nebbie, bagliori, particelle
    ctx->PSSetShaderResources(0, 11, none);
    ctx->OMSetRenderTargets(1, &hdr.rtv, depthReadDsv);
    ctx->RSSetViewports(1, &vp);
    ctx->RSSetState(rsSolid);
    ctx->OMSetDepthStencilState(dsRead, 0);
    ctx->OMSetBlendState(bsPremul, bf, 0xFFFFFFFF);
    ctx->IASetInputLayout(ilGeo);
    ctx->VSSetShader(vsGeo, nullptr, 0);
    ctx->PSSetShader(psVeilSh, nullptr, 0);
    drawMesh(prims[MESH_BOX], veilCount, veilFirst);
    ctx->PSSetShader(psGlowSh, nullptr, 0);
    for (int i = 0; i < MESH_COUNT; i++) drawMesh(prims[i], glCount[i], glFirst[i]);
    ctx->ClearRenderTargetView(reactive.rtv, zero);
    if (!particles.empty()) {
        // Dal lontano al vicino: le forme piene (a cartone) si coprono nell'ordine giusto.
        const size_t quads = particles.size() / 6;
        static std::vector<std::pair<float, uint32_t>> order;
        static std::vector<PVertex> sorted;
        order.resize(quads);
        sorted.resize(particles.size());
        const Vec3 look = normalize(cam.target - cam.eye);
        for (size_t i = 0; i < quads; i++)
            order[i] = {dot((particles[i * 6].p + particles[i * 6 + 2].p) * 0.5f - cam.eye, look), (uint32_t)i};
        std::stable_sort(order.begin(), order.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        for (size_t i = 0; i < quads; i++) std::copy_n(&particles[order[i].second * 6], 6, &sorted[i * 6]);
        particles.swap(sorted);
        ID3D11RenderTargetView* targets[2] = {hdr.rtv, reactive.rtv};
        ctx->OMSetRenderTargets(2, targets, depthReadDsv);
        upload_(ctx, vbParticles, particles.data(), particles.size() * sizeof(PVertex));
        ctx->OMSetBlendState(bsPremul, bf, 0xFFFFFFFF);
        ctx->IASetInputLayout(ilPart);
        UINT stride = sizeof(PVertex), off = 0;
        ctx->IASetVertexBuffers(0, 1, &vbParticles, &stride, &off);
        ctx->VSSetShader(vsPart, nullptr, 0);
        ctx->PSSetShader(psPart, nullptr, 0);
        ctx->PSSetShaderResources(3, 1, &depthSrv);
        ctx->Draw((UINT)particles.size(), 0);
    }
    ctx->PSSetShaderResources(0, 11, none);
    ctx->OMSetRenderTargets(0, nullptr, nullptr);
    timerMark("effetti");

    // ---- 8. Anti-aliasing temporale
    if (cfg.taa) {
        ID3D11ShaderResourceView* a[5] = {hdr.srv, prev.srv, depthSrv, gNormal.srv, reactive.srv};
        float p[16] = {historyValid ? 1.0f : 0.0f};
        fullscreen(psTaa, cur.rtv, cur.w, cur.h, a, 5, p, bsOpaque);
    } else {
        ctx->CopyResource(cur.tex, hdr.tex);
    }
    timerMark("antialias");

    // ---- 9. Bloom
    if (cfg.bloom) {
        Target* src = &cur;
        for (int i = 0; i < kBloomLevels; i++) {
            float p[16] = {1.0f / src->w, 1.0f / src->h, 1.3f, i == 0 ? 1.0f : 0.0f};
            fullscreen(psDown, bloom[i].rtv, bloom[i].w, bloom[i].h, &src->srv, 1, p, bsOpaque);
            src = &bloom[i];
        }
        for (int i = kBloomLevels - 2; i >= 0; i--) {
            float p[16] = {1.0f / bloom[i + 1].w, 1.0f / bloom[i + 1].h, 0.85f};
            fullscreen(psUp, bloom[i].rtv, bloom[i].w, bloom[i].h, &bloom[i + 1].srv, 1, p, bsAdd);
        }
    }

    // ---- 10. Composizione e uscita
    float c[16] = {cfg.bloom ? (cfg.cartoon ? 0.07f : 0.10f) : 0.0f, env.exposure, cfg.vignette ? 1.0f : 0.0f, env.time,
                   fx.fade, fx.damage, fx.lowHp, fx.saturation,
                   env.gradeGain.x, env.gradeGain.y, env.gradeGain.z, env.gradeSat,
                   cfg.taa ? 0.45f : 0.0f, 1.0f / hdr.w, 1.0f / hdr.h, 0};
    ID3D11ShaderResourceView* comp[2] = {cur.srv, bloom[0].srv};
    fullscreen(psComposite, ldr.rtv, ldr.w, ldr.h, comp, 2, c, bsOpaque);
    float q[16] = {1.0f / ldr.w, 1.0f / ldr.h};
    fullscreen(!cfg.taa && cfg.fxaa ? psFxaa : psCopy, backRtv, backW, backH, &ldr.srv, 1, q, bsOpaque);
    ctx->PSSetShaderResources(0, 11, none);
    timerMark("finale");
    timerEnd();

    prevViewProj = viewProj;
    prevEye = cam.eye;
    historyValid = true;
    historyIndex ^= 1;
    frameIndex++;
}

// ---------------------------------------------------------------- UI

bool Renderer::buildFont() {
    const int size = 1024;
    HDC dc = CreateCompatibleDC(nullptr);
    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = size;
    bmi.bmiHeader.biHeight = -size;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    HBITMAP bmp = CreateDIBSection(dc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0);
    if (!dc || !bmp) return false;
    HGDIOBJ oldBmp = SelectObject(dc, bmp);
    HFONT font = CreateFontW(-60, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, L"Palatino Linotype");
    HGDIOBJ oldFont = SelectObject(dc, font);
    SetTextColor(dc, RGB(255, 255, 255));
    SetBkMode(dc, TRANSPARENT);
    TEXTMETRICW tm;
    GetTextMetricsW(dc, &tm);
    glyphHeight = (float)tm.tmHeight;
    const int pad = 8;
    glyphPad = (float)pad;

    std::vector<uint32_t> cps;
    for (uint32_t c = 32; c < 256; c++)
        if (c < 127 || c >= 160) cps.push_back(c);
    for (uint32_t c : {0x2014u, 0x2019u, 0x2026u, 0x25C6u, 0x2022u, 0x25C4u, 0x25BAu}) cps.push_back(c);

    int x = 0, y = 0, rowH = tm.tmHeight + pad;
    for (uint32_t cp : cps) {
        wchar_t wc = (wchar_t)cp;
        SIZE ext;
        GetTextExtentPoint32W(dc, &wc, 1, &ext);
        int cell = ext.cx + pad * 2;
        if (x + cell > size) { x = 0; y += rowH; }
        if (y + rowH > size - 24) break;
        TextOutW(dc, x + pad, y, &wc, 1);
        Glyph g;
        g.u0 = x / (float)size;
        g.v0 = y / (float)size;
        g.u1 = (x + cell) / (float)size;
        g.v1 = (y + tm.tmHeight) / (float)size;
        g.w = (float)cell;
        g.adv = (float)ext.cx;
        glyphs.push_back({cp, g});
        x += cell;
    }
    GdiFlush();

    std::vector<uint32_t> pixels((size_t)size * size);
    const uint32_t* src = (const uint32_t*)bits;
    for (size_t i = 0; i < pixels.size(); i++) {
        uint32_t a = src[i] & 0xFF;
        pixels[i] = a | (a << 8) | (a << 16) | (a << 24);
    }
    // Blocco bianco per i rettangoli pieni.
    for (int yy = size - 16; yy < size; yy++)
        for (int xx = size - 16; xx < size; xx++) pixels[(size_t)yy * size + xx] = 0xFFFFFFFFu;
    whiteU = (size - 8) / (float)size;
    whiteV = (size - 8) / (float)size;

    SelectObject(dc, oldFont);
    SelectObject(dc, oldBmp);
    DeleteObject(font);
    DeleteObject(bmp);
    DeleteDC(dc);

    D3D11_TEXTURE2D_DESC d = {};
    d.Width = d.Height = size;
    d.MipLevels = 4;
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    ID3D11Texture2D* tex = nullptr;
    CHECK(dev->CreateTexture2D(&d, nullptr, &tex));
    CHECK(dev->CreateShaderResourceView(tex, nullptr, &atlasSrv));
    ctx->UpdateSubresource(tex, 0, nullptr, pixels.data(), size * 4, 0);
    ctx->GenerateMips(atlasSrv);
    tex->Release();
    return true;
}

static uint32_t nextCp(const char*& s) {
    const unsigned char* u = (const unsigned char*)s;
    uint32_t c = u[0];
    int extra = 0;
    if (c >= 0xF0) { c &= 7; extra = 3; }
    else if (c >= 0xE0) { c &= 15; extra = 2; }
    else if (c >= 0xC0) { c &= 31; extra = 1; }
    s++;
    for (int i = 0; i < extra && (*s & 0xC0) == 0x80; i++) c = (c << 6) | (*s++ & 63);
    return c;
}

const Renderer::Glyph* Renderer::findGlyph(uint32_t cp) const {
    for (const auto& g : glyphs)
        if (g.first == cp) return &g.second;
    return nullptr;
}

void Renderer::quad(float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t cl, uint32_t cr) {
    if ((int)ui.size() + 6 > kMaxUiVerts) return;
    UiVertex a{x, y, u0, v0, cl}, b{x + w, y, u1, v0, cr}, c{x + w, y + h, u1, v1, cr}, d{x, y + h, u0, v1, cl};
    ui.insert(ui.end(), {a, b, c, a, c, d});
}
void Renderer::rect(float x, float y, float w, float h, uint32_t color) {
    quad(x, y, w, h, whiteU, whiteV, whiteU, whiteV, color, color);
}
bool Renderer::setUiImage(const uint32_t* rgba, int w, int h) {
    if (!dev) return false;
    D3D11_TEXTURE2D_DESC d = {};
    d.Width = (UINT)w;
    d.Height = (UINT)h;
    d.MipLevels = 0;
    d.ArraySize = 1;
    d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    d.SampleDesc.Count = 1;
    d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
    d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
    ID3D11Texture2D* tex = nullptr;
    CHECK(dev->CreateTexture2D(&d, nullptr, &tex));
    release(imageSrv);
    CHECK(dev->CreateShaderResourceView(tex, nullptr, &imageSrv));
    ctx->UpdateSubresource(tex, 0, nullptr, rgba, (UINT)w * 4, 0);
    ctx->GenerateMips(imageSrv);
    tex->Release();
    return true;
}
void Renderer::image(float x, float y, float w, float h, float u0, float v0, float u1, float v1, uint32_t tint) {
    const int from = (int)ui.size();
    quad(x, y, w, h, u0, v0, u1, v1, tint, tint);
    if ((int)ui.size() > from) imageRuns.push_back({from, (int)ui.size(), -1});
}
void Renderer::picture(int id, float x, float y, float w, float h, float u0, float v0, float u1, float v1, float alpha) {
    if (id < 0 || id >= (int)arts.size() || !arts[id].view) return;
    const int from = (int)ui.size();
    const uint32_t tint = 0x00FFFFFFu | ((uint32_t)(saturate(alpha) * 255.0f) << 24);
    quad(x, y, w, h, u0, v0, u1, v1, tint, tint);
    if ((int)ui.size() > from) imageRuns.push_back({from, (int)ui.size(), id});
}
bool Renderer::artSize(int id, int& w, int& h) const {
    if (id < 0 || id >= (int)arts.size() || !arts[id].view) return false;
    w = arts[id].w;
    h = arts[id].h;
    return true;
}
void Renderer::triangle(float ax, float ay, float bx, float by, float cx, float cy, uint32_t color) {
    if ((int)ui.size() + 3 > kMaxUiVerts) return;
    ui.insert(ui.end(), {{ax, ay, whiteU, whiteV, color}, {bx, by, whiteU, whiteV, color}, {cx, cy, whiteU, whiteV, color}});
}
void Renderer::rectGradient(float x, float y, float w, float h, uint32_t left, uint32_t right) {
    quad(x, y, w, h, whiteU, whiteV, whiteU, whiteV, left, right);
}
float Renderer::textWidth(float size, const char* s) const {
    float k = size / glyphHeight, w = 0;
    while (*s) {
        const Glyph* g = findGlyph(nextCp(s));
        if (g) w += g->adv * k;
    }
    return w;
}
void Renderer::text(float x, float y, float size, const char* s, uint32_t color, int align, bool shadow) {
    float k = size / glyphHeight;
    if (align) x -= textWidth(size, s) * (align == 1 ? 0.5f : 1.0f);
    const char* p = s;
    if (shadow) {
        float off = maxf(1.0f, size * 0.05f), cx = x;
        uint32_t sc = (uint32_t)(((color >> 24) * 3 / 4)) << 24;
        while (*p) {
            const Glyph* g = findGlyph(nextCp(p));
            if (!g) continue;
            quad(cx - glyphPad * k + off, y + off, g->w * k, size, g->u0, g->v0, g->u1, g->v1, sc, sc);
            cx += g->adv * k;
        }
        p = s;
    }
    while (*p) {
        const Glyph* g = findGlyph(nextCp(p));
        if (!g) continue;
        quad(x - glyphPad * k, y, g->w * k, size, g->u0, g->v0, g->u1, g->v1, color, color);
        x += g->adv * k;
    }
}

void Renderer::flushUi() {
    if (ui.empty() || !backRtv) return;
    upload_(ctx, vbUi, ui.data(), ui.size() * sizeof(UiVertex));
    float screen[4] = {(float)backW, (float)backH, 0, 0};
    upload_(ctx, cbUi, screen, sizeof(screen));
    ctx->OMSetRenderTargets(1, &backRtv, nullptr);
    D3D11_VIEWPORT vp = {0, 0, (float)backW, (float)backH, 0, 1};
    ctx->RSSetViewports(1, &vp);
    ctx->RSSetState(rsSolid);
    float bf[4] = {0, 0, 0, 0};
    ctx->OMSetBlendState(bsPremul, bf, 0xFFFFFFFF);
    ctx->OMSetDepthStencilState(dsOff, 0);
    ctx->IASetInputLayout(ilUi);
    ctx->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    UINT stride = sizeof(UiVertex), off = 0;
    ctx->IASetVertexBuffers(0, 1, &vbUi, &stride, &off);
    ctx->VSSetShader(vsUi, nullptr, 0);
    ctx->PSSetShader(psUi, nullptr, 0);
    ctx->VSSetConstantBuffers(0, 1, &cbUi);
    ctx->PSSetShaderResources(0, 1, &atlasSrv);
    ctx->PSSetSamplers(2, 1, &smpLinear);
    int done = 0;
    for (const ImageRun& run : imageRuns) {
        if (run.from > done) ctx->Draw((UINT)(run.from - done), (UINT)done);
        ID3D11ShaderResourceView* view = run.art < 0 ? imageSrv : arts[run.art].view;
        if (view) {
            ctx->PSSetShader(run.art < 0 ? psImage : psArt, nullptr, 0);
            ctx->PSSetShaderResources(0, 1, &view);
            ctx->Draw((UINT)(run.to - run.from), (UINT)run.from);
            ctx->PSSetShader(psUi, nullptr, 0);
            ctx->PSSetShaderResources(0, 1, &atlasSrv);
        }
        done = run.to;
    }
    if ((int)ui.size() > done) ctx->Draw((UINT)(ui.size() - done), (UINT)done);
    imageRuns.clear();
    ID3D11ShaderResourceView* none = nullptr;
    ctx->PSSetShaderResources(0, 1, &none);
    ui.clear();
    imageRuns.clear();
}

bool Renderer::project(const Vec3& p, float& sx, float& sy) const {
    const Mat4& m = viewProj;
    float x = p.x * m.m[0][0] + p.y * m.m[1][0] + p.z * m.m[2][0] + m.m[3][0];
    float y = p.x * m.m[0][1] + p.y * m.m[1][1] + p.z * m.m[2][1] + m.m[3][1];
    float w = p.x * m.m[0][3] + p.y * m.m[1][3] + p.z * m.m[2][3] + m.m[3][3];
    if (w < 0.1f) return false;
    sx = (x / w * 0.5f + 0.5f) * backW;
    sy = (0.5f - y / w * 0.5f) * backH;
    return true;
}

void Renderer::present(bool vsync) {
    if (swap) swap->Present(vsync ? 1 : 0, 0);
}

// ---------------------------------------------------------------- Screenshot PNG

static uint32_t crc32_(const uint8_t* p, size_t n, uint32_t crc) {
    for (size_t i = 0; i < n; i++) {
        crc ^= p[i];
        for (int k = 0; k < 8; k++) crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1)));
    }
    return crc;
}
static void be32(std::vector<uint8_t>& v, uint32_t x) {
    v.insert(v.end(), {(uint8_t)(x >> 24), (uint8_t)(x >> 16), (uint8_t)(x >> 8), (uint8_t)x});
}
static void chunkPng(FILE* f, const char* type, const std::vector<uint8_t>& data) {
    std::vector<uint8_t> h;
    be32(h, (uint32_t)data.size());
    h.insert(h.end(), type, type + 4);
    fwrite(h.data(), 1, h.size(), f);
    if (!data.empty()) fwrite(data.data(), 1, data.size(), f);
    uint32_t crc = crc32_((const uint8_t*)type, 4, 0xFFFFFFFFu);
    crc = crc32_(data.data(), data.size(), crc) ^ 0xFFFFFFFFu;
    std::vector<uint8_t> t;
    be32(t, crc);
    fwrite(t.data(), 1, 4, f);
}

static bool writePng(const std::wstring& path, int w, int h, const std::vector<uint8_t>& rgb) {
    FILE* f = _wfopen(path.c_str(), L"wb");
    if (!f) return false;
    const uint8_t sig[8] = {137, 80, 78, 71, 13, 10, 26, 10};
    fwrite(sig, 1, 8, f);
    std::vector<uint8_t> ihdr;
    be32(ihdr, w);
    be32(ihdr, h);
    ihdr.insert(ihdr.end(), {8, 2, 0, 0, 0});
    chunkPng(f, "IHDR", ihdr);
    std::vector<uint8_t> raw;
    raw.reserve((size_t)(w * 3 + 1) * h);
    for (int y = 0; y < h; y++) {
        raw.push_back(0);
        raw.insert(raw.end(), rgb.begin() + (size_t)y * w * 3, rgb.begin() + (size_t)(y + 1) * w * 3);
    }
    std::vector<uint8_t> z = {0x78, 0x01};
    uint32_t a = 1, b = 0;
    for (uint8_t c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
    for (size_t off = 0; off < raw.size(); off += 65535) {
        size_t n = std::min<size_t>(65535, raw.size() - off);
        z.push_back(off + n >= raw.size() ? 1 : 0);
        z.push_back(n & 255);
        z.push_back((n >> 8) & 255);
        z.push_back(~n & 255);
        z.push_back((~n >> 8) & 255);
        z.insert(z.end(), raw.begin() + off, raw.begin() + off + n);
    }
    be32(z, (b << 16) | a);
    chunkPng(f, "IDAT", z);
    chunkPng(f, "IEND", {});
    fclose(f);
    return true;
}

bool Renderer::screenshot(const std::wstring& path) {
    ID3D11Texture2D* back = nullptr;
    if (FAILED(swap->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back))) return false;
    D3D11_TEXTURE2D_DESC d;
    back->GetDesc(&d);
    d.Usage = D3D11_USAGE_STAGING;
    d.BindFlags = 0;
    d.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    d.MiscFlags = 0;
    ID3D11Texture2D* st = nullptr;
    bool ok = false;
    if (SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &st))) {
        ctx->CopyResource(st, back);
        D3D11_MAPPED_SUBRESOURCE m;
        if (SUCCEEDED(ctx->Map(st, 0, D3D11_MAP_READ, 0, &m))) {
            std::vector<uint8_t> rgb((size_t)d.Width * d.Height * 3);
            for (UINT y = 0; y < d.Height; y++) {
                const uint8_t* src = (const uint8_t*)m.pData + (size_t)y * m.RowPitch;
                for (UINT x = 0; x < d.Width; x++) memcpy(&rgb[((size_t)y * d.Width + x) * 3], src + x * 4, 3);
            }
            ctx->Unmap(st, 0);
            ok = writePng(path, d.Width, d.Height, rgb);
        }
        st->Release();
    }
    back->Release();
    return ok;
}

void Renderer::shutdown() {
    if (!dev) return;
    ctx->ClearState();
    clearStatic();
    for (auto& m : prims) { release(m.vb); release(m.ib); }
    releaseTargets();
    release(shadowSrv);
    for (auto& d : shadowDsv) release(d);
    release(shadowTex);
    release(vsGeo); release(vsShadow); release(vsGrass); release(vsPart); release(vsPost); release(vsUi);
    release(psLeaf); release(vsLeafShadow); release(psLeafShadow); release(psGeo); release(psGrass); release(psLight); release(psSsao); release(psSsaoBlur); release(psSsr);
    release(psShafts); release(psShaftsApply); release(psTaa); release(psDown); release(psUp); release(psComposite);
    release(psFxaa); release(psCopy); release(psGlowSh); release(psVeilSh); release(psPart); release(psUi); release(psPrefilter);
    release(vsSkin); release(vsSkinShadow); release(ilSkin); release(cbSkin); release(psSkinTex); release(psSkinCut);
    for (SkinGpu& m : skins) { release(m.vb); release(m.ib); release(m.morphs); }
    skins.clear();
    for (auto& tex : charTextures) release(tex.second);
    charTextures.clear();
    for (auto& tex : paintedTextures) release(tex.second);
    paintedTextures.clear();
    release(psPaint);
    release(ilGeo); release(ilGrass); release(ilPart); release(ilUi);
    release(cbFrame); release(cbPass); release(cbUi);
    release(vbInstances); release(vbDynamic); release(vbParticles); release(vbUi);
    release(grassMeshVb); release(grassInstVb);
    release(smpAniso); release(smpShadow); release(smpLinear); release(smpPoint); release(smpSky);
    release(bsOpaque); release(bsPremul); release(bsAdd);
    release(dsWrite); release(dsRead); release(dsOff);
    release(rsSolid); release(rsShadow);
    release(atlasSrv); for (int s = 0; s < kTexSets; s++) { release(albedoArray[s]); release(nraArray[s]); } release(imageSrv); release(psImage); release(psArt);
    for (Art& a : arts) release(a.view);
    arts.clear();
    for (Sky& s : skies) { release(s.full); release(s.env); }
    for (TimerSet& t : timers) {
        release(t.disjoint);
        for (auto& m : t.mark) release(m);
    }
    release(swap);
    release(ctx);
    release(dev);
    loaded = false;
}
