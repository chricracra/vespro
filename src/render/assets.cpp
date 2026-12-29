// Caricamento di texture e cieli. Va incluso in unity.cpp subito dopo renderer.cpp (ne usa gli helper).
#include <objbase.h>
#include <wincodec.h>
#include <atomic>
#include <mutex>
#include <thread>
#include "renderer.h"
#include "../core/util.h"

static const wchar_t* kTexNames[19] = {L"soil",    L"path",   L"rock",   L"ruin",  L"abbeyf",  L"abbeyw",  L"courtf",
                                       L"courtw",  L"bark",   L"wood",   L"metal", L"cloth",   L"leather", L"carpet",
                                       L"plaster", L"roof",   L"marble", L"street", L"asphalt"};
// Le texture dipinte del cartone, negli stessi strati (i nomi dicono cosa c'e: vedi kPaint).
static const wchar_t* kPaintNames[19] = {L"terra",    L"acciaio", L"roccia",   L"lana",    L"lastroni", L"mattoni", L"ciottoli",
                                         L"conci",    L"corteccia", L"assi",   L"metallo", L"stoffa",   L"cuoio",   L"prato",
                                         L"intonaco", L"coppi",   L"marmo",    L"selciato", L"asfalto"};

// Copia 'frame' in 'out' alla grandezza w x h nel formato chiesto. Il ridimensionatore di WIC non sempre
// restituisce il formato che riceve (RGBA esce in BGRA, cioe rosso e blu scambiati): la conversione va per ultima.
static bool copyScaled(IWICImagingFactory* factory, IWICBitmapFrameDecode* frame, const WICPixelFormatGUID& format, UINT w, UINT h,
                       void* out) {
    IWICFormatConverter *first = nullptr, *last = nullptr;
    IWICBitmapScaler* scaler = nullptr;
    UINT sw = 0, sh = 0;
    frame->GetSize(&sw, &sh);
    IWICBitmapSource* src = frame;
    bool ok = true;
    if (sw != w || sh != h) {
        const WICPixelFormatGUID& middle = IsEqualGUID(format, GUID_WICPixelFormat32bppPRGBA) ? GUID_WICPixelFormat32bppPBGRA
                                                                                             : GUID_WICPixelFormat32bppBGRA;
        ok = SUCCEEDED(factory->CreateFormatConverter(&first)) &&
             SUCCEEDED(first->Initialize(frame, middle, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
             SUCCEEDED(factory->CreateBitmapScaler(&scaler)) &&
             SUCCEEDED(scaler->Initialize(first, w, h, WICBitmapInterpolationModeFant));
        src = scaler;
    }
    ok = ok && SUCCEEDED(factory->CreateFormatConverter(&last)) &&
         SUCCEEDED(last->Initialize(src, format, WICBitmapDitherTypeNone, nullptr, 0, WICBitmapPaletteTypeCustom)) &&
         SUCCEEDED(last->CopyPixels(nullptr, w * 4, w * h * 4, (BYTE*)out));
    release(last);
    release(scaler);
    release(first);
    return ok;
}

static std::vector<uint8_t> decodeImage(IWICImagingFactory* factory, const std::wstring& path, int size) {
    std::vector<uint8_t> out;
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    if (factory && SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ,
                                                                WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(dec->GetFrame(0, &frame))) {
        out.resize((size_t)size * size * 4);
        if (!copyScaled(factory, frame, GUID_WICPixelFormat32bppRGBA, (UINT)size, (UINT)size, out.data())) out.clear();
    }
    release(frame);
    release(dec);
    return out;
}
// Le texture dei personaggi: dimensione originale (al massimo 2048), con le mipmap.
ID3D11ShaderResourceView* Renderer::charTexture(const std::wstring& path) const {
    for (const auto& t : charTextures)
        if (t.first == path) return t.second;
    return nullptr;
}

void Renderer::loadCharTextures(const std::vector<std::wstring>& paths) {
    struct Image {
        std::wstring path;
        std::vector<uint8_t> pixels;
        int size = 0;
    };
    std::vector<Image> images;
    for (const std::wstring& p : paths) {
        bool known = false;
        for (const auto& t : charTextures) known = known || t.first == p;
        for (const Image& i : images) known = known || i.path == p;
        if (!known) images.push_back({p, {}, 0});
    }
    if (images.empty()) return;
    std::atomic<int> next{0};
    auto work = [&] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        IWICImagingFactory* factory = nullptr;
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&factory);
        for (int k = next++; k < (int)images.size(); k = next++) {
            Image& img = images[k];
            UINT w = 0, h = 0;
            IWICBitmapDecoder* dec = nullptr;
            IWICBitmapFrameDecode* frame = nullptr;
            if (factory && SUCCEEDED(factory->CreateDecoderFromFilename(img.path.c_str(), nullptr, GENERIC_READ,
                                                                        WICDecodeMetadataCacheOnDemand, &dec)) &&
                SUCCEEDED(dec->GetFrame(0, &frame)))
                frame->GetSize(&w, &h);
            release(frame);
            release(dec);
            if (!w || !h) continue;
            img.size = (int)std::min<UINT>(std::max(w, h), 2048);
            img.pixels = decodeImage(factory, img.path, img.size);
        }
        release(factory);
        CoUninitialize();
    };
    const int threads = std::max(1, std::min(6, (int)std::thread::hardware_concurrency() - 1));
    std::vector<std::thread> pool;
    for (int i = 0; i < threads; i++) pool.emplace_back(work);
    for (auto& t : pool) t.join();

    for (const Image& img : images) {
        ID3D11ShaderResourceView* view = nullptr;
        if (!img.pixels.empty()) {
            D3D11_TEXTURE2D_DESC d = {};
            d.Width = d.Height = img.size;
            d.MipLevels = 0;
            d.ArraySize = 1;
            d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
            // Le mappe delle normali sono dati, non colori.
            if (img.path.find(L"_normal") != std::wstring::npos) d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            d.SampleDesc.Count = 1;
            d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
            ID3D11Texture2D* tex = nullptr;
            if (SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &tex))) {
                if (SUCCEEDED(dev->CreateShaderResourceView(tex, nullptr, &view))) {
                    ctx->UpdateSubresource(tex, 0, nullptr, img.pixels.data(), img.size * 4, 0);
                    ctx->GenerateMips(view);
                }
                tex->Release();
            }
        }
        if (!view) logf("Texture del personaggio mancante: %ls", img.path.c_str());
        charTextures.push_back({img.path, view});
    }
}
// Passa a un'altra serie di texture, liberando quella che non serve piu. Se manca, resta quella di prima.
void Renderer::useTextureSet(int set, const std::function<void(const char*, float)>& progress) {
    if (!albedoArray[set]) {
        if (!keepTextureSets)
            for (int other = 0; other < kTexSets; other++)
                if (other != set) { release(albedoArray[other]); release(nraArray[other]); }
        if (!loadMaterials(set, progress)) {
            logf("Serie di texture %d non disponibile: si usa l'altra", set);
            set = 1 - set;
            if (!albedoArray[set] && !loadMaterials(set, progress)) return;
        }
    }
    texSet = set;
}

bool Renderer::loadMaterials(int set, const std::function<void(const char*, float)>& progress) {
    const std::wstring dir = assetRoot + (set ? L"\\textures_dipinte" : L"\\textures");
    const wchar_t* const* names = set ? kPaintNames : kTexNames;
    if (GetFileAttributesW((dir + L"\\" + names[0] + L"\\diff.jpg").c_str()) == INVALID_FILE_ATTRIBUTES) {
        logf("Texture mancanti in %ls", dir.c_str());
        return false;
    }
    int size = kTexSize;
    ID3D11Texture2D *albTex = nullptr, *nraTex = nullptr;
    auto createArrays = [&] {
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = d.Height = size;
        d.MipLevels = 0;
        d.ArraySize = kTexLayers;
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
        d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        if (FAILED(dev->CreateTexture2D(&d, nullptr, &albTex))) return false;
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        if (FAILED(dev->CreateTexture2D(&d, nullptr, &nraTex))) { release(albTex); return false; }
        return true;
    };
    if (!createArrays()) {
        size /= 2;
        if (!createArrays()) { logf("Impossibile creare le texture dei materiali"); return false; }
        logf("Memoria video scarsa: texture dimezzate");
    }
    CHECK(dev->CreateShaderResourceView(albTex, nullptr, &albedoArray[set]));
    CHECK(dev->CreateShaderResourceView(nraTex, nullptr, &nraArray[set]));
    D3D11_TEXTURE2D_DESC desc;
    albTex->GetDesc(&desc);

    struct Layer {
        std::vector<uint8_t> alb, nra;
        Vec3 avg;
        std::atomic<bool> ready{false};
    };
    std::vector<Layer> layers(kTexLayers);
    float toLinear[256];
    for (int i = 0; i < 256; i++) {
        float c = i / 255.0f;
        toLinear[i] = c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
    }
    std::atomic<int> next{0};
    auto work = [&] {
        CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        IWICImagingFactory* factory = nullptr;
        CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&factory);
        for (int k = next++; k < kTexLayers; k = next++) {
            std::wstring base = dir + L"\\" + names[k] + L"\\";
            auto load = [&](const wchar_t* file, int r, int g, int b) {
                std::vector<uint8_t> img = decodeImage(factory, base + file, size);
                if (img.empty()) {
                    logf("Texture mancante: %ls%ls", base.c_str(), file);
                    img.resize((size_t)size * size * 4);
                    for (size_t i = 0; i < img.size(); i += 4) {
                        img[i] = (uint8_t)r; img[i + 1] = (uint8_t)g; img[i + 2] = (uint8_t)b; img[i + 3] = 255;
                    }
                }
                return img;
            };
            Layer& l = layers[k];
            l.alb = load(L"diff.jpg", 118, 110, 100);
            {
                std::vector<uint8_t> height = load(L"height.jpg", 128, 128, 128);
                for (size_t i = 0; i < l.alb.size(); i += 4) l.alb[i + 3] = height[i];
            }
            l.nra = load(L"normal.jpg", 128, 128, 255);
            {
                std::vector<uint8_t> arm = load(L"arm.jpg", 255, 200, 0);
                for (size_t i = 0; i < l.nra.size(); i += 4) {
                    l.nra[i + 2] = arm[i + 1];   // rugosità
                    l.nra[i + 3] = arm[i];       // occlusione
                }
            }
            Vec3 sum;
            size_t count = 0;
            for (size_t i = 0; i + 3 < l.alb.size(); i += 4 * 17, count++)
                sum += Vec3(toLinear[l.alb[i]], toLinear[l.alb[i + 1]], toLinear[l.alb[i + 2]]);
            l.avg = sum * (1.0f / (float)std::max<size_t>(count, 1));
            l.ready = true;
        }
        release(factory);
        CoUninitialize();
    };
    int threads = std::max(1, std::min(6, (int)std::thread::hardware_concurrency() - 1));
    std::vector<std::thread> pool;
    for (int i = 0; i < threads; i++) pool.emplace_back(work);

    std::vector<bool> uploaded(kTexLayers, false);
    for (int done = 0; done < kTexLayers;) {
        bool any = false;
        for (int k = 0; k < kTexLayers; k++) {
            if (uploaded[k] || !layers[k].ready) continue;
            UINT sub = D3D11CalcSubresource(0, k, desc.MipLevels);
            ctx->UpdateSubresource(albTex, sub, nullptr, layers[k].alb.data(), size * 4, 0);
            ctx->UpdateSubresource(nraTex, sub, nullptr, layers[k].nra.data(), size * 4, 0);
            avgColor[set][k] = layers[k].avg;
            std::vector<uint8_t>().swap(layers[k].alb);
            std::vector<uint8_t>().swap(layers[k].nra);
            uploaded[k] = any = true;
            done++;
        }
        if (progress) progress("Carico i materiali…", 0.25f + 0.55f * done / kTexLayers);
        if (!any) Sleep(10);
    }
    for (auto& t : pool) t.join();
    ctx->GenerateMips(albedoArray[set]);
    ctx->GenerateMips(nraArray[set]);
    albTex->Release();
    nraTex->Release();
    return true;
}

// I vestiti nel cartone si ridipingono sulla scheda video: tinte a macchie, pieghe marcate, un filo scuro sui bordi.
ID3D11ShaderResourceView* Renderer::paintedTexture(const std::wstring& path) {
    for (const auto& t : paintedTextures)
        if (t.first == path) return t.second;
    ID3D11ShaderResourceView* source = charTexture(path);
    ID3D11ShaderResourceView* view = nullptr;
    if (source && psPaint) {
        ID3D11Resource* from = nullptr;
        source->GetResource(&from);
        D3D11_TEXTURE2D_DESC d = {};
        static_cast<ID3D11Texture2D*>(from)->GetDesc(&d);
        release(from);
        d.MipLevels = 0;
        ID3D11Texture2D* tex = nullptr;
        ID3D11RenderTargetView* rtv = nullptr;
        if (SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &tex)) && SUCCEEDED(dev->CreateShaderResourceView(tex, nullptr, &view)) &&
            SUCCEEDED(dev->CreateRenderTargetView(tex, nullptr, &rtv))) {
            ID3D11Buffer* cb = cbPass;
            ctx->PSSetConstantBuffers(1, 1, &cb);
            ctx->PSSetSamplers(2, 1, &smpLinear);
            // Il raggio del pennello segue la grandezza della texture.
            float p[16] = {1.0f / d.Width, 1.0f / d.Height, std::max(1.0f, d.Width / 640.0f)};
            fullscreen(psPaint, rtv, (int)d.Width, (int)d.Height, &source, 1, p, bsOpaque);
            ID3D11ShaderResourceView* none = nullptr;
            ctx->PSSetShaderResources(0, 1, &none);
            ctx->OMSetRenderTargets(0, nullptr, nullptr);
            ctx->GenerateMips(view);
        }
        release(rtv);
        release(tex);
    }
    paintedTextures.push_back({path, view});
    return view;
}

// ---------------------------------------------------------------- Cieli HDR

// Lettore del formato Radiance (.hdr, RGBE con o senza compressione RLE).
static bool loadHdr(const std::wstring& path, int& w, int& h, std::vector<float>& rgb) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    std::vector<uint8_t> d(size > 0 ? (size_t)size : 0);
    bool read = !d.empty() && fread(d.data(), 1, d.size(), f) == d.size();
    fclose(f);
    if (!read || d.size() < 16 || d[0] != '#' || d[1] != '?') return false;
    size_t p = 0;
    auto line = [&] {
        std::string s;
        while (p < d.size() && d[p] != '\n') s += (char)d[p++];
        p++;
        return s;
    };
    while (p < d.size() && !line().empty()) {}
    std::string res = line();
    if (sscanf(res.c_str(), "-Y %d +X %d", &h, &w) != 2 || w < 8 || h < 8 || w > 8192 || h > 8192) return false;
    rgb.assign((size_t)w * h * 3, 0.0f);
    std::vector<uint8_t> scan((size_t)w * 4);
    for (int y = 0; y < h; y++) {
        if (p + 4 > d.size()) return false;
        if (d[p] == 2 && d[p + 1] == 2 && ((d[p + 2] << 8) | d[p + 3]) == w) {
            p += 4;
            for (int c = 0; c < 4; c++) {
                for (int x = 0; x < w;) {
                    if (p + 2 > d.size()) return false;
                    int code = d[p++];
                    bool run = code > 128;
                    int count = run ? code - 128 : code;
                    if (count == 0 || x + count > w || (!run && p + count > d.size())) return false;
                    for (int k = 0; k < count; k++, x++) scan[(size_t)x * 4 + c] = run ? d[p] : d[p + k];
                    p += run ? 1 : count;
                }
            }
        } else {
            if (p + scan.size() > d.size()) return false;
            memcpy(scan.data(), &d[p], scan.size());
            p += scan.size();
        }
        for (int x = 0; x < w; x++) {
            const uint8_t* s = &scan[(size_t)x * 4];
            if (!s[3]) continue;
            float k = std::ldexp(1.0f, s[3] - 136);
            float* out = &rgb[((size_t)y * w + x) * 3];
            out[0] = (s[0] + 0.5f) * k;
            out[1] = (s[1] + 0.5f) * k;
            out[2] = (s[2] + 0.5f) * k;
        }
    }
    return true;
}

static uint16_t toHalf(float f) {
    if (!(f > 0)) return 0;
    if (f >= 65000.0f) f = 65000.0f;
    uint32_t x;
    memcpy(&x, &f, 4);
    int e = (int)((x >> 23) & 0xFF) - 127 + 15;
    if (e <= 0) return 0;
    return (uint16_t)((e << 10) | ((x >> 13) & 0x3FF));
}

static float lumaOf(const float* c) { return c[0] * 0.2126f + c[1] * 0.7152f + c[2] * 0.0722f; }

struct SkyData {
    int w = 0, h = 0, ew = 0, eh = 0;
    std::vector<uint16_t> full, env;
    Vec3 sh[9];
    Vec3 sunDir{0, 0.3f, 1};
};

// Prepara un cielo: trova il sole, normalizza l'esposizione, calcola le armoniche sferiche.
static SkyData prepareSky(const std::wstring& path, float target) {
    SkyData s;
    std::vector<float> rgb;
    if (!loadHdr(path, s.w, s.h, rgb)) {
        logf("Cielo mancante: %ls", path.c_str());
        s.w = 512;
        s.h = 256;
        rgb.resize((size_t)s.w * s.h * 3);
        for (int y = 0; y < s.h; y++)
            for (int x = 0; x < s.w; x++) {
                float v = (float)y / s.h;
                float* c = &rgb[((size_t)y * s.w + x) * 3];
                c[0] = lerpf(0.10f, 0.55f, smooth01(v * 2)); c[1] = lerpf(0.12f, 0.36f, smooth01(v * 2));
                c[2] = lerpf(0.22f, 0.28f, smooth01(v * 2));
            }
    }
    auto dirOf = [](int x, int y, int w, int h) {
        float th = PI * (y + 0.5f) / h, ph = TAU * ((x + 0.5f) / w - 0.5f);
        return Vec3(std::sin(th) * std::sin(ph), std::cos(th), std::sin(th) * std::cos(ph));
    };

    // Sole (o luna): baricentro della zona più luminosa sopra l'orizzonte.
    float peak = 0;
    for (int y = 0; y < s.h / 2; y++)
        for (int x = 0; x < s.w; x++) peak = maxf(peak, lumaOf(&rgb[((size_t)y * s.w + x) * 3]));
    Vec3 sun;
    for (int y = 0; y < s.h / 2; y++)
        for (int x = 0; x < s.w; x++) {
            float l = lumaOf(&rgb[((size_t)y * s.w + x) * 3]);
            if (l > peak * 0.6f) sun += dirOf(x, y, s.w, s.h) * l;
        }
    if (length(sun) > 0) s.sunDir = normalize(sun);

    // Copia ridotta per la luce ambientale.
    s.ew = s.w / 2;
    s.eh = s.h / 2;
    std::vector<float> env((size_t)s.ew * s.eh * 3);
    for (int y = 0; y < s.eh; y++)
        for (int x = 0; x < s.ew; x++)
            for (int c = 0; c < 3; c++) {
                auto at = [&](int dx, int dy) { return minf(rgb[((size_t)(y * 2 + dy) * s.w + x * 2 + dx) * 3 + c], 2000.0f); };
                env[((size_t)y * s.ew + x) * 3 + c] = (at(0, 0) + at(1, 0) + at(0, 1) + at(1, 1)) * 0.25f;
            }
    auto average = [&](float limit) {
        double sum = 0, weight = 0;
        for (int y = 0; y < s.eh / 2; y++) {
            float wt = std::sin(PI * (y + 0.5f) / s.eh);
            for (int x = 0; x < s.ew; x++) {
                sum += minf(lumaOf(&env[((size_t)y * s.ew + x) * 3]), limit) * wt;
                weight += wt;
            }
        }
        return (float)(sum / weight);
    };
    float limit = average(50.0f) * 5.0f;
    float scale = target / maxf(average(limit), 1e-4f);

    // Il sole è già una luce direzionale: nella luce ambientale viene tagliato per non contarlo due volte.
    for (size_t i = 0; i < env.size(); i += 3) {
        float l = lumaOf(&env[i]);
        float k = (l > limit ? limit / l : 1.0f) * scale;
        env[i] *= k; env[i + 1] *= k; env[i + 2] *= k;
    }
    // Sotto l'orizzonte: rimbalzo del terreno.
    float horizon[3] = {};
    int rows = 0;
    for (int y = s.eh * 44 / 100; y < s.eh / 2; y++, rows++)
        for (int x = 0; x < s.ew; x++)
            for (int c = 0; c < 3; c++) horizon[c] += env[((size_t)y * s.ew + x) * 3 + c] / s.ew;
    for (int c = 0; c < 3; c++) horizon[c] = horizon[c] / std::max(rows, 1) * (c == 0 ? 0.24f : (c == 1 ? 0.19f : 0.15f));
    for (int y = s.eh / 2; y < s.eh; y++) {
        float t = smooth01(((y + 0.5f) / s.eh - 0.5f) / 0.06f);
        for (int x = 0; x < s.ew; x++)
            for (int c = 0; c < 3; c++) {
                float& v = env[((size_t)y * s.ew + x) * 3 + c];
                v = lerpf(v, horizon[c], t);
            }
    }

    // Armoniche sferiche (asse polare verso l'alto: vedi irradiance() negli shader).
    for (int y = 0; y < s.eh; y++) {
        float dw = (TAU / s.ew) * (PI / s.eh) * std::sin(PI * (y + 0.5f) / s.eh);
        for (int x = 0; x < s.ew; x++) {
            Vec3 d = dirOf(x, y, s.ew, s.eh);
            float sx = d.x, sy = d.z, sz = d.y;
            float basis[9] = {0.282095f, 0.488603f * sy, 0.488603f * sz, 0.488603f * sx, 1.092548f * sx * sy,
                              1.092548f * sy * sz, 0.315392f * (3 * sz * sz - 1), 1.092548f * sx * sz,
                              0.546274f * (sx * sx - sy * sy)};
            const float* c = &env[((size_t)y * s.ew + x) * 3];
            Vec3 l(c[0], c[1], c[2]);
            for (int k = 0; k < 9; k++) s.sh[k] += l * (basis[k] * dw);
        }
    }
    for (int k = 1; k < 9; k++) s.sh[k] *= k < 4 ? 2.0f / 3.0f : 0.25f;

    const uint16_t one = toHalf(1.0f);
    s.full.resize((size_t)s.w * s.h * 4);
    for (size_t i = 0; i < (size_t)s.w * s.h; i++) {
        for (int c = 0; c < 3; c++) s.full[i * 4 + c] = toHalf(minf(rgb[i * 3 + c] * scale, 40.0f));
        s.full[i * 4 + 3] = one;
    }
    s.env.resize((size_t)s.ew * s.eh * 4);
    for (size_t i = 0; i < (size_t)s.ew * s.eh; i++) {
        for (int c = 0; c < 3; c++) s.env[i * 4 + c] = toHalf(env[i * 3 + c]);
        s.env[i * 4 + 3] = one;
    }
    return s;
}

bool Renderer::loadSkies(const std::wstring& dir, const std::function<void(const char*, float)>& progress) {
    static const wchar_t* names[SKY_COUNT] = {L"moor", L"abbey", L"citadel", L"dawn"};
    static const float targets[SKY_COUNT] = {0.40f, 0.075f, 0.30f, 0.60f};
    std::vector<SkyData> data(SKY_COUNT);
    std::atomic<int> done{0};
    std::vector<std::thread> pool;
    for (int i = 0; i < SKY_COUNT; i++)
        pool.emplace_back([&, i] {
            data[i] = prepareSky(dir + L"\\" + names[i] + L".hdr", targets[i]);
            done++;
        });
    while (done < SKY_COUNT) {
        if (progress) progress("Dipingo il cielo…", 0.80f + 0.15f * done / SKY_COUNT);
        Sleep(12);
    }
    for (auto& t : pool) t.join();

    ID3D11Buffer* cb = cbPass;
    ctx->PSSetConstantBuffers(1, 1, &cb);
    ctx->PSSetSamplers(4, 1, &smpSky);
    for (int i = 0; i < SKY_COUNT; i++) {
        SkyData& s = data[i];
        Sky& sky = skies[i];
        for (int k = 0; k < 9; k++) sky.sh[k] = s.sh[k];
        sky.sunDir = s.sunDir;

        D3D11_TEXTURE2D_DESC d = {};
        d.Width = s.w;
        d.Height = s.h;
        d.MipLevels = 1;
        d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
        d.SampleDesc.Count = 1;
        d.Usage = D3D11_USAGE_IMMUTABLE;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA init = {s.full.data(), (UINT)s.w * 8, 0};
        ID3D11Texture2D* tex = nullptr;
        CHECK(dev->CreateTexture2D(&d, &init, &tex));
        CHECK(dev->CreateShaderResourceView(tex, nullptr, &sky.full));
        tex->Release();

        d.Width = s.ew;
        d.Height = s.eh;
        d.MipLevels = 0;
        d.Usage = D3D11_USAGE_DEFAULT;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ID3D11Texture2D* srcTex = nullptr;
        ID3D11ShaderResourceView* srcSrv = nullptr;
        CHECK(dev->CreateTexture2D(&d, nullptr, &srcTex));
        CHECK(dev->CreateShaderResourceView(srcTex, nullptr, &srcSrv));
        ctx->UpdateSubresource(srcTex, 0, nullptr, s.env.data(), s.ew * 8, 0);
        ctx->GenerateMips(srcSrv);

        // Prefiltro per i riflessi: ogni livello corrisponde a una rugosità.
        d.Width = 512;
        d.Height = 256;
        d.MipLevels = 6;
        d.MiscFlags = 0;
        ID3D11Texture2D* envTex = nullptr;
        CHECK(dev->CreateTexture2D(&d, nullptr, &envTex));
        CHECK(dev->CreateShaderResourceView(envTex, nullptr, &sky.env));
        for (int m = 0; m < 6; m++) {
            D3D11_RENDER_TARGET_VIEW_DESC rv = {};
            rv.Format = d.Format;
            rv.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
            rv.Texture2D.MipSlice = m;
            ID3D11RenderTargetView* rtv = nullptr;
            CHECK(dev->CreateRenderTargetView(envTex, &rv, &rtv));
            float p[16] = {m / 5.0f};
            fullscreen(psPrefilter, rtv, 512 >> m, 256 >> m, &srcSrv, 1, p, bsOpaque);
            rtv->Release();
        }
        ID3D11ShaderResourceView* none = nullptr;
        ctx->PSSetShaderResources(0, 1, &none);
        ctx->OMSetRenderTargets(0, nullptr, nullptr);
        srcSrv->Release();
        srcTex->Release();
        envTex->Release();
        std::vector<uint16_t>().swap(s.full);
        std::vector<uint16_t>().swap(s.env);
        if (progress) progress("Dipingo il cielo…", 0.95f + 0.05f * (i + 1) / SKY_COUNT);
    }
    return true;
}

// ---------------------------------------------------------------- Illustrazioni facoltative (assets\arte)

// Legge un'immagine mantenendone le proporzioni (lato lungo al massimo 'maxSide'), in RGBA.
static bool decodeArt(const std::wstring& path, int maxSide, std::vector<uint32_t>& px, int& w, int& h) {
    const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* factory = nullptr;
    IWICBitmapDecoder* dec = nullptr;
    IWICBitmapFrameDecode* frame = nullptr;
    bool ok = false;
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_IWICImagingFactory, (void**)&factory);
    if (factory && SUCCEEDED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
        SUCCEEDED(dec->GetFrame(0, &frame))) {
        UINT sw = 0, sh = 0;
        frame->GetSize(&sw, &sh);
        if (sw >= 8 && sh >= 8 && sw <= 16384 && sh <= 16384) {
            const float k = std::min(1.0f, maxSide / (float)std::max(sw, sh));
            w = std::max(1, (int)(sw * k));
            h = std::max(1, (int)(sh * k));
            px.resize((size_t)w * h);   // PRGBA: i PNG gia trasparenti restano giusti
            ok = copyScaled(factory, frame, GUID_WICPixelFormat32bppPRGBA, (UINT)w, (UINT)h, px.data());
        }
    }
    release(frame);
    release(dec);
    release(factory);    if (SUCCEEDED(com)) CoUninitialize();
    return ok;
}

// Toglie lo sfondo magenta (dal bordo verso l'interno), la filigrana staccata dalla figura e l'alone rosa,
// poi ritaglia sulla figura. Se lo sfondo non e magenta l'immagine resta com'e.
static void cutMagenta(std::vector<uint32_t>& px, int& w, int& h) {
    const int n = w * h;
    auto channel = [](uint32_t c, int k) { return (int)((c >> (8 * k)) & 255); };
    auto pinkness = [&](uint32_t c) { return std::min(channel(c, 0), channel(c, 2)) - channel(c, 1); };
    auto isBack = [&](uint32_t c) { return pinkness(c) > 90 && std::abs(channel(c, 0) - channel(c, 2)) < 110; };

    std::vector<uint8_t> back((size_t)n, 0);
    std::vector<int> todo;
    auto seed = [&](int i) {
        if (!back[i] && isBack(px[i])) back[i] = 1, todo.push_back(i);
    };
    for (int x = 0; x < w; x++) seed(x), seed(n - w + x);
    for (int y = 0; y < h; y++) seed(y * w), seed(y * w + w - 1);
    if (todo.empty()) return;
    while (!todo.empty()) {
        const int i = todo.back();
        todo.pop_back();
        if (i % w) seed(i - 1);
        if (i % w != w - 1) seed(i + 1);
        if (i >= w) seed(i - w);
        if (i < n - w) seed(i + w);
    }
    for (int i = 0; i < n; i++)   // i vuoti chiusi (fra braccio e busto) sono magenta pieno
        if (channel(px[i], 0) > 200 && channel(px[i], 2) > 200 && channel(px[i], 1) < 80) back[i] = 1;

    // Restano solo le figure grandi: la filigrana e la polvere sullo sfondo se ne vanno.
    std::vector<uint8_t> seen((size_t)n, 0);
    std::vector<int> part;
    for (int start = 0; start < n; start++) {
        if (back[start] || seen[start]) continue;
        part.assign(1, start);
        seen[start] = 1;
        for (size_t k = 0; k < part.size(); k++) {
            const int i = part[k];
            auto grow = [&](int j) {
                if (!back[j] && !seen[j]) seen[j] = 1, part.push_back(j);
            };
            if (i % w) grow(i - 1);
            if (i % w != w - 1) grow(i + 1);
            if (i >= w) grow(i - w);
            if (i < n - w) grow(i + w);
        }
        if ((int)part.size() < n / 50)
            for (int i : part) back[i] = 1;
    }

    std::vector<uint32_t> out((size_t)n, 0);
    int x0 = w, y0 = h, x1 = -1, y1 = -1;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const int i = y * w + x;
            if (back[i]) continue;
            int r = channel(px[i], 0), g = channel(px[i], 1), b = channel(px[i], 2);
            float alpha = 1.0f;
            bool edge = false;
            for (int dy = -2; dy <= 2 && !edge; dy++)
                for (int dx = -2; dx <= 2 && !edge; dx++)
                    edge = x + dx >= 0 && x + dx < w && y + dy >= 0 && y + dy < h && back[i + dy * w + dx];
            const int pink = std::min(r, b) - g;
            if (edge && pink > 20) {
                alpha = 1.0f - saturate((pink - 20) / 140.0f);
                r -= pink;
                b -= pink;
            }
            r = (int)(r * alpha), g = (int)(g * alpha), b = (int)(b * alpha);
            out[i] = (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)(alpha * 255.0f) << 24);
            x0 = std::min(x0, x), x1 = std::max(x1, x);
            y0 = std::min(y0, y), y1 = std::max(y1, y);
        }
    if (x1 < x0) return;   // tutto magenta: si lascia perdere il ritaglio
    const int cw = x1 - x0 + 1, ch = y1 - y0 + 1;
    px.assign((size_t)cw * ch, 0);
    for (int y = 0; y < ch; y++)
        for (int x = 0; x < cw; x++) px[(size_t)y * cw + x] = out[(size_t)(y + y0) * w + x + x0];
    w = cw;
    h = ch;
}

int Renderer::art(const std::string& name, bool cutout) {
    for (int i = 0; i < (int)arts.size(); i++)
        if (arts[i].name == name) return arts[i].view ? i : -1;
    Art a{name, nullptr, 0, 0};
    std::vector<uint32_t> px;
    for (const wchar_t* ext : {L".png", L".jpg", L".jpeg", L".webp"}) {
        const std::wstring path = artDir + std::wstring(name.begin(), name.end()) + ext;
        if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        if (!decodeArt(path, cutout ? 1200 : 2560, px, a.w, a.h)) {
            logf("Illustrazione illeggibile: %s", name.c_str());
            continue;
        }
        if (cutout) cutMagenta(px, a.w, a.h);
        D3D11_TEXTURE2D_DESC d = {};
        d.Width = (UINT)a.w;
        d.Height = (UINT)a.h;
        d.MipLevels = 0;
        d.ArraySize = 1;
        d.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        d.SampleDesc.Count = 1;
        d.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
        d.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
        ID3D11Texture2D* tex = nullptr;
        if (SUCCEEDED(dev->CreateTexture2D(&d, nullptr, &tex))) {
            if (SUCCEEDED(dev->CreateShaderResourceView(tex, nullptr, &a.view))) {
                ctx->UpdateSubresource(tex, 0, nullptr, px.data(), (UINT)a.w * 4, 0);
                ctx->GenerateMips(a.view);
                logf("Illustrazione %s: %dx%d", name.c_str(), a.w, a.h);
            }
            tex->Release();
        }
        break;
    }
    arts.push_back(a);
    return a.view ? (int)arts.size() - 1 : -1;
}
