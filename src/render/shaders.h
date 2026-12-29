// Shader HLSL (compilati all'avvio e messi in cache). Matrici row-major, vettori riga.
#pragma once

// ====================================================================== comune
static const char* kCommonHlsl = R"HLSL(
#pragma pack_matrix(row_major)
#define MAT_COUNT 31
#define MAT_WINDOW 29
#define MAT_LEAF 30
#define MAT_BRICK 28
#define MAT_SOIL 1
#define MAT_WATER 24
#define MAT_STEEL 25
#define MAT_GLOSS 26
#define MAT_WOOL 27
#define MAT_PLASTER 19
#define MAT_ABBEY_FLOOR 5
#define MAT_COURT_FLOOR 7
#define MAT_ROOF 20
#define MAT_STREET 22
#define MAT_ASPHALT 23
#define MAT_COURT_WALL 8
#define MAT_CLOTH 12
#define MAT_CLIFF 18
#define MAT_MARBLE 21
#define MAT_GOLD 15
#define MAX_LIGHTS 32
cbuffer Frame : register(b0) {
    float4x4 gViewProj;        // con jitter
    float4x4 gViewProjClean;   // senza jitter
    float4x4 gPrevViewProj;    // fotogramma precedente, senza jitter
    float4x4 gInvViewProj;     // inversa, con jitter
    float4x4 gView;
    float4x4 gProj;            // con jitter
    float4x4 gShadowVP[3];
    float4 gCascade;           // limiti delle cascate (x,y,z), 1/dimensione mappa
    float4 gCamPos;            // xyz, tempo
    float4 gSunDir;            // xyz, ombre attive
    float4 gSunColor;          // rgb, densita nebbia
    float4 gFogColor;          // rgb, bagnato
    float4 gSkyTint;           // rgb, miscela verso il cielo B
    float4 gSkyRot;            // cos/sin cielo A, cos/sin cielo B
    float4 gScreen;            // w, h, 1/w, 1/h (risoluzione di rendering)
    float4 gFlags;             // numero luci, materiali fotografici, parallasse, indice fotogramma
    float4 gAmbient;           // intensita ambientale, finestre e lampioni accesi, usura, interni
    float4 gOptions;           // foglie ritagliate, stile a cartone, texture dipinte
    float4 gSh[9];
    float4 gLightPos[MAX_LIGHTS];
    float4 gLightCol[MAX_LIGHTS];
    float4 gMatA[MAT_COUNT];   // strato, ripetizioni per metro, metallicita, rugosita (moltiplicatore)
    float4 gMatB[MAT_COUNT];   // forza normali, ricolorabile, profondita parallasse, rugosita (somma)
    float4 gMatC[MAT_COUNT];   // colore medio della texture (rgb), si bagna
};
cbuffer PassData : register(b1) { float4 p0, p1, p2, p3; };

static const float PI = 3.14159265;
static const float kNoLine = 0.495;   // nel canale w delle normali: foglie ed erba non hanno contorno

float hash3(float3 p) {
    p = frac(p * 0.3183099 + 0.1);
    p *= 17.0;
    return frac(p.x * p.y * p.z * (p.x + p.y + p.z));
}
float noise3(float3 x) {
    float3 i = floor(x), f = frac(x);
    f = f * f * (3 - 2 * f);
    return lerp(lerp(lerp(hash3(i), hash3(i + float3(1,0,0)), f.x),
                     lerp(hash3(i + float3(0,1,0)), hash3(i + float3(1,1,0)), f.x), f.y),
                lerp(lerp(hash3(i + float3(0,0,1)), hash3(i + float3(1,0,1)), f.x),
                     lerp(hash3(i + float3(0,1,1)), hash3(i + float3(1,1,1)), f.x), f.y), f.z);
}
float ign(float2 p) { return frac(52.9829189 * frac(dot(p, float2(0.06711056, 0.00583715)))); }
float lum(float3 c) { return dot(c, float3(0.2126, 0.7152, 0.0722)); }

float2 octEncode(float3 n) {
    n /= abs(n.x) + abs(n.y) + abs(n.z);
    float2 o = n.z >= 0 ? n.xy : (1 - abs(n.yx)) * (n.xy >= 0 ? 1.0 : -1.0);
    return o * 0.5 + 0.5;
}
float3 octDecode(float2 e) {
    e = e * 2 - 1;
    float3 n = float3(e, 1 - abs(e.x) - abs(e.y));
    float t = saturate(-n.z);
    n.xy += n.xy >= 0 ? -t : t;
    return normalize(n);
}
float3 worldFromDepth(float2 uv, float d) {
    float4 h = mul(float4(uv.x * 2 - 1, 1 - uv.y * 2, d, 1), gInvViewProj);
    return h.xyz / h.w;
}
float linearDepth(float d) { return gProj._43 / (d - gProj._33); }
float3 viewFromDepth(float2 uv, float d) {
    float z = linearDepth(d);
    float2 ndc = float2(uv.x * 2 - 1, 1 - uv.y * 2);
    return float3((ndc.x - gProj._31) * z / gProj._11, (ndc.y - gProj._32) * z / gProj._22, z);
}
float2 viewToUv(float3 v) {
    float4 c = mul(float4(v, 1), gProj);
    return c.xy / c.w * float2(0.5, -0.5) + 0.5;
}
float3 heightFog(float3 c, float3 wp) {
    float3 v = wp - gCamPos.xyz;
    float dist = length(v);
    float heightK = lerp(1.0, 0.3, saturate(wp.y / 16.0));
    float f = 1 - exp(-max(dist - 5.0, 0) * gSunColor.w * heightK);
    float sun = pow(saturate(dot(v / max(dist, 1e-3), gSunDir.xyz)), 6);
    return lerp(c, gFogColor.rgb + gSunColor.rgb * sun * 0.05, saturate(f));
}
)HLSL";

// ====================================================================== ombre (illuminazione e raggi)
static const char* kShadowHlsl = R"HLSL(
Texture2DArray<float> gShadowMap : register(t4);
SamplerComparisonState sShadow : register(s1);
static const float2 kPoisson[12] = {
    float2(-0.326, -0.406), float2(-0.840, -0.074), float2(-0.696, 0.457), float2(-0.203, 0.621),
    float2(0.962, -0.195), float2(0.473, -0.480), float2(0.519, 0.767), float2(0.185, -0.893),
    float2(0.507, 0.064), float2(0.896, 0.412), float2(-0.322, -0.933), float2(-0.792, -0.598) };

int cascadeOf(float3 wp) {
    float z = mul(float4(wp, 1), gView).z;
    return z < gCascade.x ? 0 : (z < gCascade.y ? 1 : (z < gCascade.z ? 2 : 3));
}
float shadowSoft(float3 wp, float3 n, float rnd) {
    if (gSunDir.w < 0.5) return 1;
    int c = cascadeOf(wp);
    if (c > 2) return 1;
    float4 sp = mul(float4(wp + n * (0.007 + 0.045 * c), 1), gShadowVP[c]);
    float2 uv = sp.xy * float2(0.5, -0.5) + 0.5;
    if (any(uv < 0) || any(uv > 1) || sp.z > 1) return 1;
    float a = rnd * 6.28318, cs = cos(a), sn = sin(a);
    // Penombra che si allarga con la distanza da chi fa ombra: netta ai piedi, morbida lontano.
    float3 side = normalize(cross(gSunDir.xyz, float3(0.0, 1.0, 0.001)));
    float uvPerMeter = length(mul(float4(side, 0), gShadowVP[c]).xy) * 0.5;
    float zPerMeter = max(abs(mul(float4(gSunDir.xyz, 0), gShadowVP[c]).z), 1e-6);
    float search = max(0.28 * uvPerMeter, gCascade.w * 2.0);
    float texelMeters = gCascade.w / max(uvPerMeter, 1e-6);
    float blockers = 0, count = 0;
    [unroll] for (int k = 0; k < 8; k++) {
        float2 o = float2(kPoisson[k].x * cs - kPoisson[k].y * sn, kPoisson[k].x * sn + kPoisson[k].y * cs);
        float d = gShadowMap.Load(int4((uv + o * search) / gCascade.w, c, 0));
        if (d < sp.z - (0.02 + texelMeters * 1.5) * zPerMeter) { blockers += d; count += 1; }
    }
    if (count == 0) return 1;
    float gap = (sp.z - blockers / count) / zPerMeter;
    float world = min(gap * 0.022, 0.30);
    float radius = max(world * uvPerMeter, gCascade.w * 1.3);
    float bias = (0.012 + texelMeters + min(radius / max(uvPerMeter, 1e-6) * 0.35, 0.07)) * zPerMeter;
    float s = 0;
    [unroll] for (int k = 0; k < 12; k++) {
        float2 o = float2(kPoisson[k].x * cs - kPoisson[k].y * sn, kPoisson[k].x * sn + kPoisson[k].y * cs);
        s += gShadowMap.SampleCmpLevelZero(sShadow, float3(uv + o * radius, c), sp.z - bias);
    }
    return s / 12.0;
}
float shadowHard(float3 wp) {
    int c = cascadeOf(wp);
    if (c > 2) return 1;
    float4 sp = mul(float4(wp, 1), gShadowVP[c]);
    float2 uv = sp.xy * float2(0.5, -0.5) + 0.5;
    if (any(uv < 0) || any(uv > 1) || sp.z > 1) return 1;
    return gShadowMap.SampleCmpLevelZero(sShadow, float3(uv, c), sp.z - 0.001);
}
)HLSL";

// ====================================================================== geometria (G-buffer, ombre, trasparenze)
static const char* kGeoHlsl = R"HLSL(
Texture2DArray gAlbedoTex : register(t0);
Texture2DArray gNraTex : register(t1);
SamplerState sAniso : register(s0);

struct VSIn {
    float3 pos : POSITION; float3 nrm : NORMAL; float4 col : COLOR;
    float3 tp : TEXCOORD0; float3 tn : TEXCOORD1; uint mat : MATERIAL;
    float4 w0 : WORLD0; float4 w1 : WORLD1; float4 w2 : WORLD2; float4 w3 : WORLD3;
    float4 icol : ICOLOR; float4 prm : IPARAMS;   // materiale (-1 = dal vertice), emissione, rugosita, metallicita
};
struct VSOut {
    float4 pos : SV_Position; float3 wp : TEXCOORD0; float3 n : TEXCOORD1; float3 tp : TEXCOORD2; float3 tn : TEXCOORD3;
    float4 col : COLOR0; nointerpolation uint mat : MATERIAL; nointerpolation float3 prm : TEXCOORD4;
    float3 lp : TEXCOORD5;   // posizione nella mesh, non scalata
    float2 uv : TEXCOORD6;   // solo le parti con texture propria
};

VSOut vsMain(VSIn i) {
    VSOut o;
    o.uv = 0;
    float4x4 W = float4x4(i.w0, i.w1, i.w2, i.w3);
    float4 wp = mul(float4(i.pos, 1), W);
    // Normale corretta anche con scale non uniformi.
    o.n = i.nrm.x * i.w0.xyz / max(dot(i.w0.xyz, i.w0.xyz), 1e-8)
        + i.nrm.y * i.w1.xyz / max(dot(i.w1.xyz, i.w1.xyz), 1e-8)
        + i.nrm.z * i.w2.xyz / max(dot(i.w2.xyz, i.w2.xyz), 1e-8);
    o.wp = wp.xyz;
    o.pos = mul(wp, gViewProj);
    if (i.prm.x >= 0) {   // oggetti dinamici: lo spazio texture e l'oggetto scalato in metri
        float3 s = float3(length(i.w0.xyz), length(i.w1.xyz), length(i.w2.xyz));
        o.tp = i.pos * s;
        o.tn = normalize(i.nrm / max(s, 1e-4));
        o.mat = (uint)(i.prm.x + 0.5) * 257;
    } else {
        o.tp = i.tp;
        o.tn = i.tn;
        o.mat = i.mat;
    }
    o.col = float4(i.col.rgb * 2.0 * i.icol.rgb, i.col.a);
    o.prm = i.prm.yzw;
    o.lp = i.pos;
    return o;
}

float4 vsShadow(VSIn i) : SV_Position {
    float4x4 W = float4x4(i.w0, i.w1, i.w2, i.w3);
    return mul(mul(float4(i.pos, 1), W), gShadowVP[(int)p0.x]);
}

// Le sei foglie a ventaglio di un quadrato di chioma. tp = posizione nel quadrato (-1..1) e seme.
// Restituisce il tono della foglia colpita (-1 = vuoto); rib = sulla nervatura.
float leafShape(float3 tp, out float rib) {
    float2 q = tp.xy;
    float seed = tp.z, tone = -1;
    rib = 0;
    [loop] for (int k = 0; k < 6; k++) {
        float a = seed * 40.0 + k * 2.39996;
        float2 dir = float2(cos(a), sin(a));
        float2 d = q - dir * (0.46 + 0.10 * frac(seed * 7.0 + k * 0.37));
        float along = dot(d, dir), side = dot(d, float2(-dir.y, dir.x));
        const float len = 0.50, wide = 0.25;
        // Contorno a punta, appena seghettato.
        float edge = wide * (1.0 - along * along / (len * len)) * (1.0 - 0.18 * frac((along + len) * 6.0));
        if (abs(along) < len && abs(side) < edge) {
            tone = frac(seed * 11.0 + k * 0.618);
            rib = abs(side) < 0.018 ? 1.0 : 0.0;
        }
    }
    return tone;
}

// Le ombre delle chiome hanno lo stesso ritaglio, o ogni ciuffo farebbe l'ombra di un quadrato.
struct LeafDepth { float4 pos : SV_Position; float3 tp : TEXCOORD0; nointerpolation uint mat : MATERIAL; };
LeafDepth vsLeafShadow(VSIn i) {
    LeafDepth o;
    o.pos = vsShadow(i);
    o.tp = i.tp;
    o.mat = i.mat;
    return o;
}
void psLeafShadow(LeafDepth i) {
    if ((i.mat & 255) != MAT_LEAF) return;
    float rib;
    if (gOptions.x > 0.5) clip(leafShape(i.tp, rib));
    else clip(1.0 - abs(i.tp.x) - abs(i.tp.y) * 1.8);
}

// Personaggi mossi dallo scheletro.
cbuffer Skin : register(b2) {
    float4x4 gBones[57];   // kBones
    float4 gSkinTint[6];   // TINT_COUNT
    float4 gSkinParams;   // emissione, apparizione
    float4 gFace[3];      // pesi delle 12 espressioni del viso
};
StructuredBuffer<float3> gMorph : register(t12);
struct SkinIn {
    float3 pos : POSITION; float3 nrm : NORMAL; float4 col : COLOR; uint mat : MATERIAL;
    uint4 bones : BLENDINDICES; float4 weights : BLENDWEIGHT; float2 uv : TEXCOORD0;
};
float4x4 skinMatrix(SkinIn i) {
    return gBones[i.bones.x] * i.weights.x + gBones[i.bones.y] * i.weights.y
         + gBones[i.bones.z] * i.weights.z + gBones[i.bones.w] * i.weights.w;
}
// Il viso cambia forma prima di seguire le ossa.
float3 facePosition(SkinIn i) {
    float3 p = i.pos;
    uint k = i.mat >> 16;
    if (k > 0) {
        [loop] for (uint c = 0; c < 12; c++) {
            float w = gFace[c / 4][c % 4];
            if (abs(w) > 0.001) p += w * gMorph[(k - 1) * 12 + c];
        }
    }
    return p;
}
VSOut vsSkin(SkinIn i) {
    VSOut o;
    float4x4 M = skinMatrix(i);
    float4 wp = mul(float4(facePosition(i), 1), M);
    o.wp = wp.xyz;
    o.pos = mul(wp, gViewProj);
    o.n = mul(i.nrm, (float3x3)M);
    o.tp = i.pos;   // le texture restano attaccate al corpo
    o.tn = i.nrm;
    o.mat = (i.mat & 255) * 257;
    o.col = float4(i.col.rgb * 2.0 * gSkinTint[min((i.mat >> 8) & 255, 5)].rgb, 0);
    o.prm = float3(gSkinParams.x, gSkinParams.y > 0 ? -2.0 - gSkinParams.y : -1.0, -1);   // sotto -1.5: apparizione
    o.lp = i.pos;
    o.uv = i.uv;
    return o;
}
struct SkinDepth { float4 pos : SV_Position; float2 uv : TEXCOORD6; };
SkinDepth vsSkinShadow(SkinIn i) {
    SkinDepth o;
    o.pos = mul(mul(float4(facePosition(i), 1), skinMatrix(i)), gShadowVP[(int)p0.x]);
    o.uv = i.uv;
    return o;
}
Texture2D gCharTex : register(t2);
Texture2D gCharNrm : register(t3);
void psSkinCut(SkinDepth i) { clip(gCharTex.Sample(sAniso, i.uv).a - 0.45); }

void samplePlane(float layer, float2 uv, float2 dx, float2 dy, float3 T, float3 B, float w,
                 inout float4 alb, inout float2 ra, inout float3 pert) {
    alb += gAlbedoTex.SampleGrad(sAniso, float3(uv, layer), dx, dy) * w;
    float4 n = gNraTex.SampleGrad(sAniso, float3(uv, layer), dx, dy);
    float2 m = n.xy * 2 - 1;
    pert += (T * m.x + B * m.y) * w;
    ra += n.zw * w;
}

// Proiezione sui tre piani dello spazio texture.
void sampleMaterial(float layer, float scale, float3 tp, float3 tn, float3 gx, float3 gy, out float4 alb, out float2 ra, out float3 pert) {
    float3 w = pow(abs(tn), 6);
    w /= dot(w, 1);
    w = max(w - 0.02, 0);
    w /= dot(w, 1);
    float3 sg = tn >= 0 ? 1.0 : -1.0;
    alb = 0; ra = 0; pert = 0;
    [branch] if (w.x > 0)
        samplePlane(layer, float2(tp.z * sg.x, -tp.y) * scale, float2(gx.z * sg.x, -gx.y) * scale,
                    float2(gy.z * sg.x, -gy.y) * scale, float3(0, 0, sg.x), float3(0, -1, 0), w.x, alb, ra, pert);
    [branch] if (w.y > 0)
        samplePlane(layer, float2(tp.x, -tp.z) * scale, float2(gx.x, -gx.z) * scale, float2(gy.x, -gy.z) * scale,
                    float3(1, 0, 0), float3(0, 0, -1), w.y, alb, ra, pert);
    [branch] if (w.z > 0)
        samplePlane(layer, float2(-tp.x * sg.z, -tp.y) * scale, float2(-gx.x * sg.z, -gx.y) * scale,
                    float2(-gy.x * sg.z, -gy.y) * scale, float3(-sg.z, 0, 0), float3(0, -1, 0), w.z, alb, ra, pert);
}

// Parallasse sui pavimenti: restituisce lo spostamento in metri (x, z).
float2 floorParallax(uint m, float3 tp, float3 vt, float3 gx, float3 gy) {
    float layer = gMatA[m].x, scale = gMatA[m].y, depth = gMatB[m].z;
    float2 full = -vt.xz / max(vt.y, 0.3) * depth;
    float2 dx = float2(gx.x, -gx.z) * scale, dy = float2(gy.x, -gy.z) * scale;
    const int steps = 14;
    float prevH = gAlbedoTex.SampleGrad(sAniso, float3(float2(tp.x, -tp.z) * scale, layer), dx, dy).a, prevRay = 1;
    [loop] for (int k = 1; k <= steps; k++) {
        float t = k / (float)steps;
        float2 o = full * t;
        float h = gAlbedoTex.SampleGrad(sAniso, float3(float2(tp.x + o.x, -(tp.z + o.y)) * scale, layer), dx, dy).a;
        float ray = 1 - t;
        if (h >= ray) {
            float above = prevRay - prevH, below = h - ray;
            return full * (t - (1.0 / steps) * (below / max(above + below, 1e-4)));
        }
        prevH = h;
        prevRay = ray;
    }
    return full;
}

struct GOut { float4 albedo : SV_Target0; float4 normal : SV_Target1; float4 emissive : SV_Target2; };

// Un'apparizione: il corpo si spegne e restano la luce delle pieghe e i contorni, azzurri.
void spectral(inout GOut o, float3 albedo, float3 N, float3 V, float amount) {
    float rim = pow(1 - saturate(abs(dot(N, V))), 1.6);
    float grey = dot(albedo, float3(0.299, 0.587, 0.114));
    o.albedo.rgb = albedo * 0.08;
    o.emissive = float4(float3(0.26, 0.46, 1.0) * (0.16 + grey * 0.75 + rim * 2.6) * amount, 1);
}

// Mattoni disegnati per calcolo: 'u' lungo il muro, 'near' 1 da vicino (lontano i giunti sfarfallerebbero).
float3 brickColor(float3 w, float u, float near) {
    float row = floor(w.y / 0.072);
    float bu = u / 0.25 + 0.5 * fmod(abs(row), 2.0);
    float mortar = 1.0 - step(0.05, frac(bu)) * step(0.16, frac(w.y / 0.072));
    float3 brick = lerp(float3(0.21, 0.075, 0.040), float3(0.34, 0.15, 0.08), hash3(float3(floor(bu), row, 3.0)));
    brick = lerp(brick * (0.8 + 0.4 * noise3(w * 40.0)), float3(0.27, 0.24, 0.20), mortar);
    return lerp(float3(0.27, 0.13, 0.08), brick, near);
}

// Pieghe disegnate a due toni, attaccate al corpo: l'ombra e piu fredda, la luce piu calda.
float3 paintedFolds(float3 p) {
    const float n = noise3(p * float3(15, 4.5, 15) + float3(0, p.x * 9.0 + p.z * 5.0, 0)) * 0.72 + noise3(p * float3(33, 12, 33)) * 0.28;
    float3 k = 1.0;
    k = lerp(k, float3(0.56, 0.58, 0.68), smoothstep(0.575, 0.605, n));
    k = lerp(k, float3(1.30, 1.26, 1.16), smoothstep(0.405, 0.375, n));
    return k;
}

// 'cutout' e costante: solo lo shader delle chiome contiene il ritaglio, cosi il resto non perde lo scarto anticipato.
GOut shadeGeo(VSOut i, uniform bool cutout) {
    float3 Ng = normalize(i.n);
    float3 V = normalize(gCamPos.xyz - i.wp);
    if (dot(Ng, V) < -0.2) Ng = -Ng;
    uint m = i.mat & 255, m2 = i.mat >> 8;
    float4 A = gMatA[m], B = gMatB[m], C = gMatC[m];

    float3 dp1 = ddx(i.wp), dp2 = ddy(i.wp), dt1 = ddx(i.tp), dt2 = ddy(i.tp);
    // La curvatura serve all'acciaio del cartone: luce sugli spigoli, ombra nelle pieghe.
    const float3 dn1 = ddx(i.n), dn2 = ddy(i.n);
    const float curve = dot(dn1, dp1) / max(dot(dp1, dp1), 1e-12) + dot(dn2, dp2) / max(dot(dp2, dp2), 1e-12);
    float3 ntp = normalize(i.tn);
    float3 tp = i.tp, albedo, N = Ng;
    float ao = 1, rough = A.w, metal = A.z;
    float3 glow = 0;
    bool recolor = B.y > 0.5;
    const bool toon = gOptions.y > 0.5;
    const bool painted = gOptions.z > 0.5;   // le texture dipinte del cartone
    const bool lawn = painted && i.col.g > i.col.r * 1.5;


    [branch] if (A.x >= 0 && gFlags.y > 0.5) {
        if (gFlags.z > 0.5 && !toon && B.z > 0 && ntp.y > 0.9) {
            float3 c2 = cross(dp2, Ng), c1 = cross(Ng, dp1);
            float det = dot(dp1, c2);
            if (abs(det) > 1e-14) {
                float3 vt = dt1 * (dot(V, c2) / det) + dt2 * (dot(V, c1) / det) + ntp * dot(V, Ng);
                float fade = saturate(1 - length(gCamPos.xyz - i.wp) / 22.0);
                if (fade > 0) {
                    float2 off = floorParallax(m, tp, vt, dt1, dt2) * fade;
                    tp.xz += off;
                }
            }
        }
        float4 alb; float2 ra; float3 pert;
        // A cartone si leggono le forme grandi, non la grana; a terra resta un po' del disegno delle pietre.
        const float blur = !toon ? 1.0 : painted ? (ntp.y > 0.9 ? 1.0 : 1.15) : (ntp.y > 0.9 ? 1.8 : 5.0);
        float3 flatColor = C.rgb;
        // Il prato e terra tinta di verde: nel cartone ha la sua texture d'erba.
        const float2 use = m == MAT_SOIL && lawn ? float2(13, 0.5) : A.xy;
        sampleMaterial(use.x, use.y, tp, ntp, dt1 * blur, dt2 * blur, alb, ra, pert);
        [branch] if (m2 != m && i.col.a > 0.004) {
            float4 alb2; float2 ra2; float3 pert2;
            const float2 use2 = m2 == MAT_SOIL && lawn ? float2(13, 0.5) : gMatA[m2].xy;
            sampleMaterial(use2.x, use2.y, tp, ntp, dt1 * blur, dt2 * blur, alb2, ra2, pert2);
            float k = saturate(i.col.a * 1.6 - 0.3 + (alb2.a - alb.a) * 0.9 * saturate(i.col.a * (1 - i.col.a) * 4));
            alb = lerp(alb, alb2, k);
            ra = lerp(ra, ra2, k);
            pert = lerp(pert, pert2, k);
            flatColor = lerp(flatColor, gMatC[m2].rgb, k);
        }
        if (toon && !painted) alb.rgb = lerp(alb.rgb, flatColor, ntp.y > 0.9 ? 0.12 : 0.35);
        if (recolor)
            albedo = lum(alb.rgb) / max(lum(C.rgb), 0.01) * i.col.rgb * i.col.rgb;
        else
            albedo = alb.rgb * i.col.rgb;
        if (lawn) albedo = lerp(albedo, lum(albedo).xxx, 0.24) * 0.84;
        rough = saturate(ra.x * A.w + B.w);
        if (toon && !(painted && m == MAT_STEEL)) rough = max(rough, 0.75);
        ao = lerp(1.0, ra.y, toon ? 0.35 : 0.9);

        // Pozze d'acqua sulle superfici che si bagnano.
        float wet = gFogColor.w * C.w * (m == MAT_SOIL && i.col.g > i.col.r * 1.5 ? 0.0 : 1.0);   // il prato non fa pozze
        [branch] if (wet > 0.001 && ntp.y > 0.9) {
            float n = noise3(float3(tp.x * 0.23, 0, tp.z * 0.23)) * 0.7 + noise3(float3(tp.x * 0.9, 3, tp.z * 0.9)) * 0.3;
            float puddle = smoothstep(0.665, 0.70, n + (0.5 - alb.a) * 0.18) * wet;
            float damp = smoothstep(0.40, 0.60, n) * wet;
            albedo *= lerp(1.0, 0.42, puddle) * lerp(1.0, 0.75, damp);
            rough = puddle > 0.5 ? 0.035 : lerp(rough, max(rough * 0.85, 0.55), damp);   // nessuna via di mezzo: brillerebbe di bianco
            ao = lerp(ao, 1.0, puddle);
            pert *= 1 - puddle;
            float t = gCamPos.w;
            float2 ripple = float2(noise3(float3(tp.x * 2.1 + t * 0.35, t * 0.2, tp.z * 2.1)) - 0.5,
                                   noise3(float3(tp.x * 2.1, t * 0.2 + 9, tp.z * 2.1 - t * 0.3)) - 0.5);
            pert += float3(ripple.x, 0, ripple.y) * 0.035 * puddle;
        }

        float3 d = pert * B.x * (toon ? 0.25 : 1.0);
        d -= ntp * dot(d, ntp);
        float3 c2 = cross(dt2, ntp), c1 = cross(ntp, dt1);
        float det = dot(dt1, c2);
        if (abs(det) > 1e-14) N = normalize(Ng + dp1 * (dot(d, c2) / det) + dp2 * (dot(d, c1) / det));
    } else if (A.x >= 0) {
        albedo = recolor ? i.col.rgb * i.col.rgb : C.rgb * i.col.rgb;
        rough = saturate(0.8 * A.w + B.w);
    } else if (m == MAT_WATER) {
        // L'Arno: onde lente in tre ottave che scendono con la corrente; la rugosita minima lascia riflettere i lumini.
        float t = gCamPos.w;
        float2 p = i.wp.xz;
        const float2 flow = float2(-0.91, 0.42);   // verso ponente
        const float2 q = float2(dot(p, flow), dot(p, float2(-flow.y, flow.x)));   // lungo la corrente, di traverso
        const float away = length(gCamPos.xyz - i.wp);
        if (i.tn.z > 0.5) {
            // La schiuma contro le rive e le pile: tp = (metri lungo il bordo, distanza dal bordo da 0 a 1).
            const float s = i.tp.x, edge = i.tp.y;
            const float wobble = noise3(float3(s * 0.9 - t * 0.35, t * 0.55, 2.0)) - 0.5;
            const float fine = noise3(float3(s * 3.1, edge * 5.0 - t * 0.9, t * 0.4));
            const float first = step(edge + wobble * 0.45 + (fine - 0.5) * 0.22, 0.34);
            const float lap = frac(edge * 1.1 - t * 0.22 + wobble * 0.7);
            const float second = step(abs(lap - 0.55), 0.055 * (1.0 - edge)) * step(0.46, noise3(float3(s * 0.7 + 5.0, t * 0.3, 7.0)));
            const float foam = saturate(first + second * step(edge, 0.9));
            if (foam < 0.5) discard;
            albedo = first > 0.5 ? float3(0.55, 0.64, 0.68) : float3(0.30, 0.42, 0.50);
            glow += albedo * 0.10 * gAmbient.y;
            rough = 0.75;
            N = float3(0, 1, 0);
        } else {
            float2 slope = 0;
            float amp = 0.055, freq = 0.55;
            for (int k = 0; k < 3; k++) {
                float3 w = float3(p.x * freq + t * 0.22 * (k + 1), k * 7.0, p.y * freq * 1.6 - t * 0.16);
                float c = noise3(w);
                slope += float2(noise3(w + float3(0.35, 0, 0)) - c, noise3(w + float3(0, 0, 0.35)) - c) * amp / 0.35;
                amp *= 0.6;
                freq *= 2.3;
            }
            // Lontano le increspature si spengono, altrimenti sfarfallano.
            slope *= saturate(1.2 - away / 140.0);
            N = normalize(float3(-slope.x, 1, -slope.y));
            albedo = i.col.rgb * i.col.rgb;
            rough = A.w;
            // Larghe macchie di corrente e, sopra, i trattini di luce dei cartoni: nascono, scorrono e si spengono.
            const float broad = noise3(float3(q.x * 0.035 - t * 0.04, q.y * 0.11, 1.0)) + 0.35 * (noise3(float3(q.x * 0.13 - t * 0.1, q.y * 0.4, 5.0)) - 0.5);
            albedo *= broad > 0.57 ? 1.35 : (broad < 0.40 ? 0.66 : 1.0);
            // Creste di traverso alla corrente (lunghe in q.y, sottili in q.x): cosi a schermo stanno sdraiate.
            const float bend = 0.45 * (noise3(float3(q.y * 0.45, q.x * 0.3 - t * 0.5, 8.0)) - 0.5);
            float crest = 0;
            for (int k = 0; k < 2; k++) {
                const float2 size = k == 0 ? float2(3.6, 2.1) : float2(1.7, 0.95);   // lunghezza della cella, passo fra le file
                const float run = (q.x + bend - t * (k == 0 ? 0.75 : 0.5)) / size.y + k * 0.37;
                const float row = floor(run);
                const float along = q.y / size.x + hash3(float3(row, 3.0, k)) * 17.0;
                const float3 id = float3(floor(along), row, k * 5.0 + 1.0);
                const float chance = hash3(id), life = sin(PI * frac(t * 0.20 + hash3(id + 4.0)));
                const float half_ = (0.20 + 0.28 * hash3(id + 9.0)) * (0.4 + 0.6 * life);
                const float x = (frac(along) - 0.5) / half_;
                const float y = (frac(run) - 0.5) * size.y;
                const float thick = (k == 0 ? 0.085 : 0.045) * saturate(1 - x * x) * life;
                const float far = saturate(1.0 - away / (k == 0 ? 90.0 : 38.0));
                crest = max(crest, step(chance, 0.36) * step(abs(y), thick) * step(0.001, thick) * saturate(far * 3.0));
            }
            crest *= toon ? 1.0 : 0.2;
            albedo = lerp(albedo, float3(0.30, 0.46, 0.56), crest);
            glow += float3(0.050, 0.095, 0.135) * crest * gAmbient.y;
            rough = lerp(rough, 0.3, crest);
        }
    } else if (m == MAT_STEEL) {
        // Acciaio lavorato: senza texture, quindi senza giunzioni. Patina, graffi e lievi martellature.
        float3 p = i.tp;
        float fine = saturate(1.0 - length(dt1) * 70.0);   // i dettagli minuti si spengono in lontananza
        float broad = noise3(p * 8.0), mid = noise3(p * 29.0 + 3.0);
        float scratch = smoothstep(0.66, 0.82, noise3(p * float3(170, 24, 170))) * smoothstep(0.45, 0.7, mid) * fine;
        albedo = i.col.rgb * i.col.rgb * (0.62 + 0.62 * broad + 0.20 * (mid - 0.5) * fine + 0.40 * scratch);
        rough = A.w + 0.34 * smoothstep(0.40, 0.78, broad * 0.60 + mid * 0.40) - 0.10 * scratch;
        float3 q = p * 21.0;
        float n0 = noise3(q);
        float3 d = float3(noise3(q + float3(0.3, 0, 0)) - n0, noise3(q + float3(0, 0.3, 0)) - n0,
                          noise3(q + float3(0, 0, 0.3)) - n0) * 0.22 * fine;
        d -= ntp * dot(d, ntp);
        float3 c2 = cross(dt2, ntp), c1 = cross(ntp, dt1);
        float det = dot(dt1, c2);
        if (abs(det) > 1e-14) N = normalize(Ng + (dp1 * dot(d, c2) + dp2 * dot(d, c1)) / det * length(dt1) / max(length(dp1), 1e-6));
    } else if (m == MAT_WOOL) {
        // Panno pesante: trama fitta, peluria e pieghe che cadono in verticale.
        float3 p = i.tp;
        float fine = saturate(1.0 - length(dt1) * 160.0);
        float weave = (noise3(p * float3(260, 40, 260)) + noise3(p * float3(40, 260, 40)) - 1.0) * fine;
        float wear = noise3(p * 9.0);
        albedo = i.col.rgb * i.col.rgb * (0.80 + 0.36 * wear + 0.34 * weave);
        rough = A.w;
        float3 q = p * float3(22, 4.5, 22);
        float n0 = noise3(q);
        float3 d = float3(noise3(q + float3(0.3, 0, 0)) - n0, 0, noise3(q + float3(0, 0, 0.3)) - n0) * 0.55;
        d -= ntp * dot(d, ntp);
        float3 c2 = cross(dt2, ntp), c1 = cross(ntp, dt1);
        float det = dot(dt1, c2);
        if (abs(det) > 1e-14) N = normalize(Ng + (dp1 * dot(d, c2) + dp2 * dot(d, c1)) / det * length(dt1) / max(length(dp1), 1e-6));
    } else if (m == MAT_WINDOW) {
        // Finestra abitata: dietro il vetro c'e una stanza in prospettiva, senza un triangolo in piu.
        // tp = posizione rispetto al centro del vano (m) e seme; tn = mezza larghezza, mezza altezza, negozio.
        float lamp = i.prm.x > 0.5 ? 1.0 : 0.0;
        [branch] if (gAmbient.w < 0.5) {
            albedo = i.col.rgb * i.col.rgb;
            if (lamp < 0.5) { rough = 0.07; metal = 0.35; } else rough = 0.7;
        } else {
            float3 T = normalize(cross(float3(0, 1, 0), Ng));
            if (dot(dp1, T) * dt1.x + dot(dp2, T) * dt2.x < 0) T = -T;
            float2 h = i.tn.xy, p = i.tp.xy;
            bool shop = i.tn.z > 0.5;
            float seed = i.tp.z;
            float h1 = frac(seed * 7.13), h2 = frac(seed * 13.71), h3 = frac(seed * 23.17), h4 = frac(seed * 31.93);
            float3 d = float3(dot(-V, T), -V.y, max(dot(V, Ng), 0.06));
            if (abs(d.x) < 1e-4) d.x = 1e-4;
            if (abs(d.y) < 1e-4) d.y = 1e-4;
            float3 lo = float3(-h.x - (shop ? 0.45 : 0.75), -h.y - (shop ? 0.15 : 0.9), 0);
            float3 hi = float3(h.x + (shop ? 0.45 : 0.75), h.y + 0.40, shop ? 3.0 : 2.6);
            float tx = ((d.x > 0 ? hi.x : lo.x) - p.x) / d.x;
            float ty = ((d.y > 0 ? hi.y : lo.y) - p.y) / d.y;
            float tz = hi.z / d.z;
            float t = min(min(tx, ty), tz);
            float3 q = float3(p, 0) + d * t;
            float detail = saturate(1.6 - (length(dt1.xy) + length(dt2.xy)) * 22.0);
            float3 wall = h1 < 0.35 ? float3(0.62, 0.50, 0.32) : h1 < 0.58 ? float3(0.50, 0.24, 0.15)
                        : h1 < 0.80 ? float3(0.30, 0.38, 0.30) : float3(0.40, 0.44, 0.52);
            float3 c = wall;
            if (t == tz) {
                if (shop) {
                    float row = (q.y - lo.y) / 0.44, cell = floor(q.x / 0.14);
                    float pick = frac(sin(cell * 12.9898 + floor(row) * 78.233 + seed * 41.0) * 43758.5453);
                    if (frac(row) < 0.09) c = float3(0.10, 0.055, 0.025);
                    else if (frac(row) < 0.35 + pick * 0.5 && frac(q.x / 0.14) > 0.14 && q.y < h.y)
                        c = lerp(c, 0.12 + 0.55 * frac(pick * float3(7.1, 3.3, 5.7)), detail);
                } else {
                    float fx = (h2 - 0.5) * (hi.x * 1.3);
                    if (abs(q.x - fx) < 0.45 && q.y < lo.y + 1.0 + h3 * 0.9) {   // mobile o libreria
                        c = float3(0.13, 0.065, 0.03);
                        if (h4 > 0.5 && abs(q.x - fx) < 0.40 && frac((q.y - lo.y) * 3.1) > 0.25)
                            c = lerp(c, 0.10 + 0.45 * frac(floor(q.x * 17.0) * float3(0.37, 0.71, 0.53)), 0.8 * detail);
                        else if (abs(q.x - fx) < 0.02) c *= 0.5;
                    } else {
                        float2 f = abs(float2(q.x + fx * 0.9, q.y - 0.25));
                        if (f.x < 0.30 && f.y < 0.22) c = f.x < 0.25 && f.y < 0.17 ? lerp(float3(0.20, 0.30, 0.38), float3(0.45, 0.33, 0.16), h4) : float3(0.30, 0.20, 0.07);
                    }
                }
            } else if (t == tx) {
                c = wall * 0.70;
            } else if (d.y < 0) {
                c = float3(0.20, 0.11, 0.055) * (0.8 + 0.3 * step(0.5, frac(q.x * 4.0)) * detail);
            } else {
                c = float3(0.66, 0.62, 0.54);
            }
            // Tende: ai lati, oppure la tendina di pizzo sui vetri bassi.
            float3 cloth = h2 < 0.5 ? float3(0.70, 0.66, 0.56) : h2 < 0.75 ? float3(0.42, 0.10, 0.07) : float3(0.55, 0.52, 0.36);
            float cover = 0;
            if (!shop && h3 > 0.20) cover = step(0.30 + 0.62 * h4 - 0.07 * sin(p.y * 3.1 + seed * 20.0), abs(p.x) / max(h.x, 0.1));
            if (!shop && h1 > 0.62 && p.y < -0.05) cover = max(cover, 0.72);
            float folds = 0.78 + 0.22 * sin(p.x * 52.0 + sin(p.y * 2.3 + seed * 9.0) * 1.7) * detail;
            if (lamp > 0.5) {
                float3 bulb = float3((h3 - 0.5) * 0.7, hi.y - 0.35, hi.z * 0.55) - q;
                float3 tone = h4 < 0.55 ? float3(1.0, 0.64, 0.33) : h4 < 0.92 ? float3(1.0, 0.82, 0.60) : float3(0.55, 0.70, 1.0);
                float3 room = c * (0.16 + 1.7 / (1.0 + 0.8 * dot(bulb, bulb)));
                albedo = lerp(room, cloth * folds * 0.60, cover) * tone * (0.45 + 0.9 * i.col.r * i.col.r) * lerp(0.15, 1.0, gAmbient.y);
            } else {
                albedo = lerp(c * 0.07, cloth * folds * 0.45, cover);
                // Il vetro spento riflette il cielo: piu in alto e di sbieco, piu chiaro.
                float fres = pow(1.0 - saturate(dot(Ng, V)), 4.0);
                float sky = 0.5 + 0.5 * saturate(p.y / max(h.y, 0.1) + (noise3(i.wp * 1.9) - 0.5));
                glow = float3(0.018, 0.030, 0.056) * sky * (0.5 + 3.0 * fres) * (1.0 - 0.6 * cover) + cloth * folds * cover * 0.012;
            }
            rough = 0.05;
            metal = 0.0;
            N = normalize(Ng + (float3(h1, h2, h3) - 0.5) * 0.035);   // ogni lastra riflette un poco per conto suo
        }
    } else if (cutout && m == MAT_LEAF) {
        // Un quadrato di chioma: qui si ritagliano sei foglie a ventaglio. tp = posizione nel quadrato (-1..1) e seme.
        float2 q = i.tp.xy;
        float seed = i.tp.z;
        albedo = i.col.rgb * i.col.rgb;
        rough = A.w;
        [branch] if (gOptions.x > 0.5) {
            float rib;
            const float tone = leafShape(i.tp, rib);
            clip(tone);
            albedo *= (0.72 + 0.56 * tone) * lerp(float3(0.92, 1.0, 0.96), float3(1.14, 1.04, 0.80), frac(tone * 3.7));
            albedo *= 1.0 + 0.30 * rib;
            // Il sole basso passa attraverso la foglia.
            glow = albedo * gSunColor.rgb * pow(saturate(dot(-V, gSunDir.xyz)), 3) * 0.35;
        } else {
            clip(1.0 - abs(q.x) - abs(q.y) * 1.8);
        }
    } else {
        albedo = i.col.rgb * i.col.rgb;
        // Variazione naturale di pelle e ossa.
        if (B.x > 0) albedo *= 0.8 + 0.4 * noise3(i.tp * 28.0) + 0.15 * (noise3(i.tp * 90.0) - 0.5);
    }
    [branch] if (painted && toon && (m == MAT_STEEL || m == MAT_GOLD)) {
        // Metallo disegnato: ombra netta in basso, una riga scura, un colpo di luce di traverso, gli spigoli accesi.
        const float3 nv = mul(float4(N, 0), gView).xyz;
        const float wave = noise3(i.tp * 11.0) - 0.5, grain = noise3(i.tp * 34.0) - 0.5;
        const float s = nv.x * 0.62 + nv.y * 0.78 + 0.24 * wave + 0.08 * grain;
        albedo *= lerp(0.50, 1.08, smoothstep(-0.27, -0.22, s));
        albedo *= 1.0 - 0.36 * smoothstep(0.085, 0.055, abs(s - 0.13));
        albedo = lerp(albedo, albedo * 1.75 + 0.10, smoothstep(0.065, 0.035, abs(s - 0.37)));
        albedo = lerp(albedo, albedo * 1.40 + 0.05, smoothstep(0.66, 0.70, s));
        const float edge = smoothstep(7.0, 26.0, curve), hollow = smoothstep(6.0, 20.0, -curve);
        albedo *= 1.0 + 0.9 * edge - 0.45 * hollow;
        rough = lerp(rough, 0.24, edge);
    }
    // Le stoffe del cartone hanno le pieghe dipinte: lingue in ombra e in luce che cadono lungo il corpo.
    [branch] if (painted && toon && (m == MAT_WOOL || m == MAT_CLOTH)) albedo *= paintedFolds(i.tp);
    if (i.prm.y >= 0) rough = i.prm.y;
    if (i.prm.z >= 0) metal = i.prm.z;
    if (m == MAT_SOIL && (rough > 0.6 || i.col.g > i.col.r * 1.5)) rough = 1.0;
    [branch] if (m == MAT_GLOSS) {   // lastre e lamiere mai perfettamente piane: il riflesso si muove
        float3 q = i.wp * 2.3;
        float n0 = noise3(q);
        N = normalize(Ng + (float3(noise3(q + float3(0.3, 0, 0)), noise3(q + float3(0, 0.3, 0)), noise3(q + float3(0, 0, 0.3))) - n0) * 0.07);
    }
    [branch] if ((m == MAT_PLASTER || m == MAT_BRICK) && abs(Ng.y) < 0.35) {
        // Muro vissuto: colature, sporco al piede e, sull'intonaco, scrostature che scoprono i mattoni.
        float3 w = i.wp;
        float u = dot(w, normalize(cross(float3(0, 1, 0), Ng)));
        float near = saturate(1.5 - length(dp1) * 25.0);
        if (m == MAT_BRICK) {
            if (gFlags.y > 0.5) albedo *= i.col.rgb * (0.85 + 0.35 * noise3(w * 1.3));
            else albedo = brickColor(w, u, near) * i.col.rgb * i.col.rgb * (0.75 + 0.5 * noise3(w * 1.3));
            rough = 0.9;
        }
        float low = saturate(1.0 - (w.y - 0.9) / 2.2);
        float streak = noise3(float3(u * 3.4, w.y * 0.32, 7.0)) * 0.75 + noise3(float3(u * 11.0, w.y * 0.9, 1.0)) * 0.25;
        if (!toon) albedo *= (1.0 - 0.30 * smoothstep(0.52, 0.80, streak) - 0.34 * low * noise3(w * 3.0)) * (0.84 + 0.32 * noise3(w * 0.45));
        else albedo *= 1.0 - 0.16 * step(0.66, streak);   // colature disegnate, a macchie nette
        // Scrostature rare e quasi solo al piede: il bordo sbriciolato viene dal rumore fine.
        float patch = noise3(w * 0.55) * 0.60 + noise3(w * 2.4) * 0.28 + noise3(w * 7.5) * 0.12 + low * 0.11;
        float peel = m == MAT_PLASTER ? smoothstep(0.748, 0.762, patch) : 0.0;
        if (m == MAT_PLASTER) albedo *= 1.0 - 0.22 * smoothstep(0.700, 0.750, patch) * (1.0 - peel);
        if (peel > 0) {
            float3 below = brickColor(w, u, near);
            if (gFlags.y > 0.5) {   // sotto l'intonaco si vedono gli stessi mattoni dei muri
                const float3 T = normalize(cross(float3(0, 1, 0), Ng));
                const float s = gMatA[MAT_BRICK].y;
                below = gAlbedoTex.SampleGrad(sAniso, float3(float2(u, -w.y) * s, gMatA[MAT_BRICK].x),
                                              float2(dot(dp1, T), -dp1.y) * s, float2(dot(dp2, T), -dp2.y) * s).rgb;
            }
            albedo = lerp(albedo, below, peel);
            rough = lerp(rough, 0.92, peel);
        }
    }

    [branch] if (gAmbient.z > 0.5 && !toon) {
        // Il terreno non si ripete mai uguale: chiazze larghe, sporco, pietra grigia piu che mattone.
        if ((m == MAT_ABBEY_FLOOR || m == MAT_STREET || m == MAT_COURT_FLOOR || m == MAT_ASPHALT) && Ng.y > 0.7) {
            float big = noise3(float3(i.wp.x * 0.055, 3.0, i.wp.z * 0.055));
            float mid = noise3(float3(i.wp.x * 0.33, 11.0, i.wp.z * 0.33));
            albedo = lerp(albedo, lum(albedo) * float3(0.95, 0.99, 1.06), 0.45);
            albedo *= 0.78 + 0.32 * big + 0.18 * (mid - 0.5);
            float grime = smoothstep(0.54, 0.80, noise3(i.wp * 0.85) * 0.55 + noise3(i.wp * 0.19) * 0.45);
            albedo *= lerp(float3(1, 1, 1), float3(0.72, 0.69, 0.62), grime);
            if (rough > 0.3) rough = lerp(rough, 0.95, grime * 0.6);
        }
        if (m == MAT_ROOF) {   // coppi vecchi: bruciati, muschio spento, mai tutti dello stesso rosso
            float old = noise3(i.wp * 0.21);
            albedo = lerp(albedo, lum(albedo) * float3(1.08, 0.99, 0.86), 0.28 + 0.45 * old);
            albedo *= 0.62 + 0.55 * noise3(i.wp * 1.7) + 0.10 * noise3(i.wp * 0.06);
        }
        if (m == MAT_PLASTER) albedo = lerp(albedo, lum(albedo).xxx, 0.14);
    }

    [branch] if (painted && toon && p0.y < 0.5 && A.x >= 0 && (m <= MAT_COURT_WALL || m == MAT_CLIFF || m == MAT_PLASTER ||
                 m == MAT_ROOF || m == MAT_MARBLE || m == MAT_STREET || m == MAT_ASPHALT || m == MAT_BRICK)) {
        // Campiture dipinte: chiazze larghe, calde o fredde, dal bordo a pennellata.
        const float stroke = noise3(i.wp * float3(1.7, 5.5, 1.7)) - 0.5;
        const float p = noise3(i.wp * 0.34 + 5.0) + stroke * 0.20, r = noise3(i.wp * 0.13 + 3.1) + stroke * 0.10;
        albedo *= lerp(1.0, float3(1.15, 1.07, 0.92), smoothstep(0.585, 0.600, p)) * lerp(float3(0.84, 0.88, 1.05), 1.0, smoothstep(0.385, 0.400, p));
        albedo *= lerp(float3(1.05, 0.97, 0.93), float3(0.93, 1.0, 1.08), smoothstep(0.47, 0.53, r));
        // Al piede dei muri una fascia piu scura, stesa col pennello.
        if (abs(Ng.y) < 0.35) albedo *= lerp(0.74, 1.0, smoothstep(0.50, 0.55, i.wp.y + stroke * 0.55));
    }

    if (toon) {   // colori pieni e puliti
        float grey = lum(albedo);
        albedo = pow(saturate(grey + (albedo - grey) * 1.2), 0.96);
        // Lastricato disegnato: lastre sfalsate con la fuga a inchiostro, che si spegne in lontananza.
        if (!painted && (m == MAT_STREET || m == MAT_ABBEY_FLOOR || m == MAT_COURT_FLOOR) && Ng.y > 0.8) {
            const float2 slab = float2(0.78, 0.52);
            float2 q = i.wp.xz / slab;
            float2 width = max((abs(dp1.xz) + abs(dp2.xz)) / slab, 1e-4);   // quanto e grande un punto, in lastre
            q.x += 0.5 * fmod(abs(floor(q.y)), 2.0);
            float2 near = min(frac(q), 1 - frac(q)) / width;                // distanza dalla fuga, in punti
            float joint = saturate(1.8 - min(near.x, near.y)) * saturate(1.5 - max(width.x, width.y) * 6.0);
            albedo *= (0.90 + 0.20 * hash3(float3(floor(q), 3.0))) * (1.0 - 0.50 * joint);
        }
    }
    GOut o;
    o.albedo = float4(saturate(albedo), ao);
    // Il canale della metallicita porta anche il segno "oggetto in movimento" (per l'anti-aliasing temporale).
    o.normal = float4(octEncode(N), rough, saturate(metal) * 0.49 + (p0.y > 0.5 ? 0.51 : 0.0));
    if (toon && m == MAT_LEAF) o.normal.w = kNoLine;
    o.emissive = float4(albedo * i.prm.x * gAmbient.y + glow, 1);
    if (i.prm.y < -1.5) spectral(o, saturate(albedo), N, V, -i.prm.y - 2);
    return o;
}

GOut psGeo(VSOut i) { return shadeGeo(i, false); }
GOut psLeaf(VSOut i) { return shadeGeo(i, true); }

// Pelle, stoffa, capelli e occhi dei personaggi. p1 = (rugosita, ritaglio, ha la mappa delle normali).
GOut psSkinTex(VSOut i) {
    const bool toon = gOptions.y > 0.5;
    float4 tex = gCharTex.Sample(sAniso, i.uv);
    const bool brows = toon && p2.w > 1.5 && p2.w < 2.5;   // sopracciglia e ciglia: nel cartone sono un segno piu grosso
    if (p1.y > 0) clip(tex.a - p1.y * (brows ? 0.8 : 1.0));
    if (toon) tex.rgb = gCharTex.SampleBias(sAniso, i.uv, p2.y).rgb;
    float3 N = normalize(i.n);
    float3 V = normalize(gCamPos.xyz - i.wp);
    if (dot(N, V) < -0.2) N = -N;
    const float3 flatN = N;
    if (p1.z > 0.5) {
        float3 m = gCharNrm.Sample(sAniso, i.uv).xyz * 2 - 1;
        float3 dp1 = ddx(i.wp), dp2 = ddy(i.wp);
        float2 du1 = ddx(i.uv), du2 = ddy(i.uv);
        float3 a = cross(dp2, N), b = cross(N, dp1);
        float3 T = a * du1.x + b * du2.x, B = a * du1.y + b * du2.y;
        float side = sign(dot(dp1, a));
        float scale = rsqrt(max(max(dot(T, T), dot(B, B)), 1e-20));
        // Le mappe sono in convenzione OpenGL e la v e capovolta: il verde va negato.
        N = normalize(N * m.z + (T * m.x - B * m.y) * scale * side);
        if (toon) N = normalize(lerp(flatN, N, 0.3));
    }
    if (!toon && p2.z > 0.5 && gFlags.y > 0.5) {   // nel realistico i vestiti hanno la trama del lino, da vicino
        const float3 tn = normalize(i.tn);
        float3 w = pow(abs(tn), 4);
        w /= dot(w, 1);
        const float s = 3.0;
        const float2 a = i.tp.zy * s, b = i.tp.xz * s, c = i.tp.xy * s;
        const float3 d = gAlbedoTex.Sample(sAniso, float3(a, 11)).rgb * w.x + gAlbedoTex.Sample(sAniso, float3(b, 11)).rgb * w.y +
                         gAlbedoTex.Sample(sAniso, float3(c, 11)).rgb * w.z;
        tex.rgb *= lerp(1.0, lum(d) / max(lum(gMatC[MAT_CLOTH].rgb), 0.01), 0.75);
        const float2 ma = gNraTex.Sample(sAniso, float3(a, 11)).xy * 2 - 1, mb = gNraTex.Sample(sAniso, float3(b, 11)).xy * 2 - 1,
                     mc = gNraTex.Sample(sAniso, float3(c, 11)).xy * 2 - 1;
        float3 bend = float3(0, ma.y, ma.x) * w.x + float3(mb.x, 0, mb.y) * w.y + float3(mc.x, mc.y, 0) * w.z;
        bend -= tn * dot(bend, tn);
        const float3 q1 = ddx(i.wp), q2 = ddy(i.wp), t1 = ddx(i.tp), t2 = ddy(i.tp);
        const float3 c2 = cross(t2, tn), c1 = cross(tn, t1);
        const float det = dot(t1, c2);
        if (abs(det) > 1e-14)
            N = normalize(N + (q1 * dot(bend, c2) + q2 * dot(bend, c1)) / det * length(t1) / max(length(q1), 1e-6) * 0.6);
    }
    if (toon && p2.z > 0.5 && gOptions.z > 0.5) {   // i vestiti ridipinti: trama di tela attaccata al corpo
        float3 w = pow(abs(normalize(i.tn)), 4);
        w /= dot(w, 1);
        const float s = 1.7;
        float3 d = gAlbedoTex.Sample(sAniso, float3(i.tp.zy * s, 11)).rgb * w.x +
                   gAlbedoTex.Sample(sAniso, float3(i.tp.xz * s, 11)).rgb * w.y +
                   gAlbedoTex.Sample(sAniso, float3(i.tp.xy * s, 11)).rgb * w.z;
        tex.rgb *= lerp(1.0, lum(d) / max(lum(gMatC[MAT_CLOTH].rgb), 0.01), 1.0);
        tex.rgb *= paintedFolds(i.tp);
    }
    float glint = 0;
    if (toon && p2.w > 0.5 && p2.w < 1.5) {   // occhi: bianco pulito, iride grande con l'orlo scuro, pupilla e riflesso
        const float2 c = i.uv.x > i.uv.y ? float2(0.7070, 0.2975) : float2(0.2890, 0.7100);   // i due centri nella texture
        const float d = length(i.uv - c) / 0.136, w = max(fwidth(d), 0.02);
        float3 hue = gCharTex.SampleLevel(sAniso, c + float2(0.07, 0.0), 3).rgb;
        hue = lerp(lum(hue).xxx, hue, 0.50) * float3(0.85, 1.0, 1.05);   // il marrone della foto diventava rosso
        float3 iris = lerp(hue * 0.7, hue * 2.1 + 0.012, smoothstep(-0.04, 0.08, i.uv.y - c.y));
        iris = lerp(iris, float3(0.004, 0.003, 0.008), 1.0 - smoothstep(0.44 - w, 0.44 + w, d));
        iris = lerp(iris, hue * 0.18, smoothstep(0.78 - w, 0.78 + w, d));
        tex.rgb = lerp(iris, float3(0.60, 0.58, 0.57), smoothstep(1.0 - w, 1.0 + w, d));
        glint = 1.0 - smoothstep(0.026, 0.032, length(i.uv - c - float2(-0.034, -0.030)));   // il riflesso in alto
        tex.rgb = lerp(tex.rgb, 0.85, glint);
    }
    float3 albedo = tex.rgb * i.col.rgb;
    if (brows) albedo *= 0.70;
    if (p1.w > 1.0)   // capelli bianchi: la texture scura va anche schiarita, non solo sbiadita
        albedo = lerp(albedo, saturate(0.24 + 3.0 * dot(tex.rgb, float3(0.299, 0.587, 0.114))) * float3(0.84, 0.83, 0.81), p1.w - 1.0);
    else if (p1.w > 0) albedo = lerp(albedo, dot(albedo, float3(0.299, 0.587, 0.114)) * float3(0.90, 1.05, 0.93), p1.w);
    if (p2.x > 0) {   // macchie attaccate al corpo
        float n = noise3(i.tp * 8.0) * 0.45 + noise3(i.tp * 27.0) * 0.55;
        float stain = smoothstep(0.34, 0.66, n);
        albedo = lerp(albedo, albedo * (0.55 + 0.45 * stain) * lerp(float3(0.90, 0.80, 0.68), float3(1, 1, 1), stain), p2.x);
    }
    if (toon && !(p2.w > 0.5 && p2.w < 1.5)) {
        float grey = lum(albedo);
        albedo = saturate(grey + (albedo - grey) * 1.3);
    }
    // L'interno delle orbite e rosso vivo nella texture: sotto gli occhi faceva due macchie.
    if (toon && p2.w > 2.5 && i.uv.x < 0.16 && i.uv.y > 0.355 && i.uv.y < 0.46) albedo = lum(albedo) * float3(1.55, 0.95, 0.74);
    GOut o;
    o.albedo = float4(saturate(albedo), 1.0);
    o.normal = float4(octEncode(N), toon ? max(p1.x, 0.6) : p1.x, p0.y > 0.5 ? 0.51 : 0.0);
    o.emissive = float4(albedo * i.prm.x + glint * 0.85, 1);
    if (i.prm.y < -1.5) spectral(o, saturate(albedo), N, V, -i.prm.y - 2);
    return o;
}
// Effetti additivi (magie, avvisi a terra, fiamme).
float4 psGlow(VSOut i) : SV_Target {
    float3 N = normalize(i.n);
    float3 V = normalize(gCamPos.xyz - i.wp);
    float core = 0.55 + 0.45 * abs(dot(N, V));
    float flicker = 0.85 + 0.3 * noise3(i.wp * 3.0 + gCamPos.w * float3(1.3, -4.0, 0.7));
    float solid = saturate(i.prm.y);
    float3 c = i.col.rgb * core * flicker * i.prm.x * (solid > 0 ? 0.75 : 1.0);
    // Colonne di luce: svaniscono verso l'alto e sui bordi.
    if (i.prm.y < -1.5) c *= pow(abs(dot(N, V)), 2) * saturate(0.45 - i.lp.y);
    return float4(c, solid * saturate(i.prm.x));
}

// Muro di nebbia che chiude le arene.
float4 psVeil(VSOut i) : SV_Target {
    float t = gCamPos.w;
    float n = noise3(i.wp * 0.9 + float3(0, -t * 0.7, t * 0.2)) * 0.65 + noise3(i.wp * 2.7 + float3(t * 0.5, -t * 1.5, 0)) * 0.45;
    // Bordi sfumati e irregolari; da lontano la nebbia si dirada.
    float side = saturate((0.5 - abs(i.lp.x) - (n - 0.5) * 0.12) * 4.0);
    float top = saturate((0.5 - i.lp.y - (n - 0.5) * 0.3) * 2.0);
    float far = lerp(1.0, 0.3, saturate((length(i.wp - gCamPos.xyz) - 25.0) / 45.0));
    float a = saturate(0.25 + n * 0.75) * i.prm.x * side * top * far;
    float3 c = i.col.rgb * (0.18 + n * 0.55);
    return float4(c * a, a);
}
)HLSL";

// ====================================================================== erba
static const char* kGrassHlsl = R"HLSL(
struct GrassIn {
    float3 pos : POSITION; float3 nrm : NORMAL; float h : TEXCOORD0;
    float3 ipos : IPOS; float3 iprm : IPARAMS;   // scala, rotazione, tinta
};
struct GrassOut { float4 pos : SV_Position; float3 wp : TEXCOORD0; float3 n : TEXCOORD1; float2 h : TEXCOORD2; };

GrassOut vsMain(GrassIn i) {
    GrassOut o;
    float cs = cos(i.iprm.y), sn = sin(i.iprm.y);
    float3 local = i.pos * i.iprm.x;
    float3 wp = i.ipos + float3(local.x * cs + local.z * sn, local.y, -local.x * sn + local.z * cs);
    float t = gCamPos.w, bend = i.h * i.h;
    float gust = sin(t * 1.6 + i.ipos.x * 0.31 + i.ipos.z * 0.23) + 0.45 * sin(t * 3.3 + i.ipos.x * 1.3 - i.ipos.z * 0.7);
    wp.xz += float2(0.85, 0.45) * gust * 0.075 * bend * i.iprm.x;
    // L'erba si piega al passaggio del Vegliante.
    float2 away = wp.xz - p1.xz;
    float d = length(away);
    float push = saturate(1 - d / 0.85) * step(abs(i.ipos.y - p1.y), 1.2);
    wp.xz += away / max(d, 0.05) * push * 0.35 * bend;
    wp.y -= push * 0.22 * bend;
    o.wp = wp;
    o.pos = mul(float4(wp, 1), gViewProj);
    o.n = float3(i.nrm.x * cs + i.nrm.z * sn, i.nrm.y, -i.nrm.x * sn + i.nrm.z * cs);
    o.h = float2(i.h, i.iprm.z);
    return o;
}

struct GOut { float4 albedo : SV_Target0; float4 normal : SV_Target1; float4 emissive : SV_Target2; };

GOut psMain(GrassOut i) {
    float3 V = normalize(gCamPos.xyz - i.wp);
    float3 n = normalize(i.n);
    if (dot(n, V) < 0) n = -n;
    n = normalize(lerp(n, float3(0, 1, 0), 0.55));
    float3 base = float3(0.018, 0.055, 0.010), dry = float3(0.135, 0.270, 0.045), pale = float3(0.075, 0.230, 0.050);
    float3 albedo = lerp(base, lerp(pale, dry, i.h.y), smoothstep(0.0, 0.85, i.h.x));
    albedo *= 0.82 + 0.36 * noise3(float3(i.wp.x * 0.8, 0, i.wp.z * 0.8));   // chiazze
    GOut o;
    o.albedo = float4(albedo, lerp(0.35, 1.0, i.h.x));
    o.normal = float4(octEncode(n), 1.0, gOptions.y > 0.5 ? kNoLine : 0.0);
    float back = pow(saturate(dot(-V, gSunDir.xyz)), 4);
    o.emissive = float4(albedo * gSunColor.rgb * back * i.h.x * 0.35, 1);
    return o;
}
)HLSL";

// ====================================================================== illuminazione
static const char* kLightHlsl = R"HLSL(
Texture2D gG0 : register(t0);
Texture2D gG1 : register(t1);
Texture2D gG2 : register(t2);
Texture2D<float> gDepth : register(t3);
Texture2D<float> gAoTex : register(t5);
Texture2D gSsrTex : register(t6);
Texture2D gSkyA : register(t7);
Texture2D gSkyB : register(t8);
Texture2D gEnvA : register(t9);
Texture2D gEnvB : register(t10);
SamplerState sLin : register(s2);
SamplerState sPoint : register(s3);
SamplerState sSky : register(s4);

struct V { float4 pos : SV_Position; float2 uv : TEXCOORD0; };

float2 equirectUv(float3 d) { return float2(atan2(d.x, d.z) / (2 * PI) + 0.5, acos(clamp(d.y, -1, 1)) / PI); }
float3 rotateSky(float3 d, float2 r) { return float3(d.x * r.x + d.z * r.y, d.y, d.z * r.x - d.x * r.y); }

float3 sky(float3 dir) {
    float3 a = gSkyA.SampleLevel(sSky, equirectUv(rotateSky(dir, gSkyRot.xy)), 0).rgb;
    float3 b = gSkyB.SampleLevel(sSky, equirectUv(rotateSky(dir, gSkyRot.zw)), 0).rgb;
    float3 c = lerp(a, b, gSkyTint.w) * gSkyTint.rgb;
    float thick = saturate(gSunColor.w * 80.0);
    c = lerp(c, gFogColor.rgb, saturate(1 - dir.y * 7.0) * 0.85 * thick);
    return c;
}
float3 environment(float3 dir, float rough) {
    float3 a = gEnvA.SampleLevel(sSky, equirectUv(rotateSky(dir, gSkyRot.xy)), rough * 5.0).rgb;
    float3 b = gEnvB.SampleLevel(sSky, equirectUv(rotateSky(dir, gSkyRot.zw)), rough * 5.0).rgb;
    return lerp(a, b, gSkyTint.w) * gSkyTint.rgb;
}
// Armoniche sferiche con l'asse polare verso l'alto (s = n.xzy), gia ruotate e miscelate dalla CPU.
float3 irradiance(float3 world) {
    float3 n = world.xzy;
    float3 r = gSh[0].rgb * 0.282095 + gSh[1].rgb * (0.488603 * n.y) + gSh[2].rgb * (0.488603 * n.z) +
               gSh[3].rgb * (0.488603 * n.x) + gSh[4].rgb * (1.092548 * n.x * n.y) + gSh[5].rgb * (1.092548 * n.y * n.z) +
               gSh[6].rgb * (0.315392 * (3 * n.z * n.z - 1)) + gSh[7].rgb * (1.092548 * n.x * n.z) +
               gSh[8].rgb * (0.546274 * (n.x * n.x - n.y * n.y));
    return max(r, 0) * gSkyTint.rgb;
}
float3 brdf(float3 diffColor, float3 F0, float rough, float3 n, float3 v, float3 l, float sheen) {
    float ndl = saturate(dot(n, l));
    if (ndl <= 0) return 0;
    float3 h = normalize(v + l);
    float ndh = saturate(dot(n, h)), vdh = saturate(dot(v, h)), ndv = saturate(dot(n, v)) + 1e-4;
    float a = rough * rough, a2 = a * a;
    float dd = ndh * ndh * (a2 - 1) + 1;
    float D = a2 / max(PI * dd * dd, 1e-6);
    float k = a * 0.5;
    float vis = 0.25 / ((ndl * (1 - k) + k) * (ndv * (1 - k) + k));
    float3 F = (F0 + (1 - F0) * pow(1 - vdh, 5)) * sheen;
    return (diffColor * (1 - F) + min(D * vis * PI, 40.0) * F) * ndl;
}
float2 envBrdf(float rough, float ndv) {
    float4 r = rough * float4(-1, -0.0275, -0.572, 0.022) + float4(1, 0.0425, 1.04, -0.04);
    float a004 = min(r.x * r.x, exp2(-9.28 * ndv)) * r.x + r.y;
    return float2(-1.04, 1.04) * a004 + r.zw;
}

// ---- Stile a cartone: cielo dipinto, tre toni netti a pennellate, ombre blu e luci calde, contorni a inchiostro.
float cloudField(float2 q) {
    return noise3(float3(q, 1.0)) * 0.56 + noise3(float3(q * 2.2, 5.0)) * 0.28 + noise3(float3(q * 4.9, 9.0)) * 0.16;
}
// Il cielo a celle di azimut e altezza: torna lo scarto (radianti) dal punto della cella, h dice se li c'e una stella.
float2 starAt(float3 dir, float2 grid, out float h) {
    const float up = asin(clamp(dir.y, -1.0, 1.0));
    const float2 q = float2(atan2(dir.z, dir.x), up) * grid, cell = floor(q);
    h = hash3(float3(cell, grid.x));
    const float2 shift = float2(hash3(float3(cell, 3.0)), hash3(float3(cell, 5.0))) - 0.5;
    return (frac(q) - 0.5 - shift * 0.5) / grid * float2(cos(up), 1.0);
}
float3 toonSky(float3 dir) {
    float3 zenith = environment(float3(0, 1, 0), 0.85);
    float3 horizon = environment(normalize(float3(dir.x, 0.15, dir.z)), 0.75);
    // In alto blu oltremare, all'orizzonte il colore della luce di quell'ora (pesca all'alba, viola di sera).
    zenith = lerp(zenith, lum(zenith) * float3(0.46, 0.70, 2.25), 0.75) * 1.05;
    float3 hour = gFogColor.rgb * 2.0 + gSunColor.rgb * 0.02;
    hour = max(lerp(lum(hour).xxx, hour, 2.0), 0);
    horizon = lerp(horizon, hour * (lum(horizon) / max(lum(hour), 1e-3)), 0.80) * 1.12;
    float3 c = lerp(horizon, zenith, smoothstep(0.0, 0.46, dir.y));
    c = max(lerp(lum(c).xxx, c, 1.35), 0);
    float night = saturate((2.8 - lum(gSunColor.rgb)) * 1.1);
    const float3 L = gSunDir.xyz;
    const float toL = saturate(dot(dir, L));
    // Nuvole dipinte: sagome piene dal bordo sfrangiato, tre toni e un filo di luce dalla parte della luna o del sole.
    float2 q = dir.xz / (max(dir.y, 0.0) + 0.22) * float2(1.0, 1.75) + float2(gCamPos.w * 0.006, 0);
    q += (float2(noise3(float3(q * 6.0, 2.0)), noise3(float3(q * 6.0, 8.0))) - 0.5) * 0.045;
    // Di notte le nuvole si aprono attorno alla luna, cosi non resta coperta mentre passano.
    const float clear = night * smoothstep(0.34, 0.09, acos(min(dot(dir, L), 1.0))) * 0.24;
    const float n = cloudField(q) - clear, lit = cloudField(q + normalize(L.xz + 1e-4) * 0.11) - clear;
    const float vis = smoothstep(0.015, 0.16, dir.y);
    const float body = smoothstep(0.580, 0.586, n) * vis, core = smoothstep(0.655, 0.661, n) * vis;
    const float rim = body * (1.0 - smoothstep(0.570, 0.590, lit));
    const float3 shade = lerp(c * 0.62, horizon * 0.55, 0.35), mid = c * 1.25 + horizon * 0.42;
    c = lerp(c, shade, body);
    c = lerp(c, mid, core);
    c = lerp(c, mid * 1.45 + gSunColor.rgb * 0.05, rim);
    if (night > 0) {
        // La luna: disco pieno con i mari dipinti e due aloni netti, dove sta la luce che fa le ombre.
        const float ang = acos(min(dot(dir, L), 1.0));
        const float disc = smoothstep(0.047, 0.045, ang), maria = step(0.54, noise3(dir * 46.0));
        c += night * (1 - body) * (smoothstep(0.075, 0.072, ang) * 0.10 + smoothstep(0.125, 0.121, ang) * 0.06) * float3(0.75, 0.85, 1.2);
        c = lerp(c, lerp(float3(2.3, 2.15, 1.65), float3(1.55, 1.55, 1.45), maria), disc * night * (1 - core));
        // Stelle: tanti punti tondi e qualche scintilla a quattro punte che pulsa.
        float h, g;
        const float2 dot_ = starAt(dir, float2(150, 170), h), spark = starAt(dir, float2(38, 46), g);
        const float seen = night * smoothstep(0.08, 0.30, dir.y) * (1 - body) * (1 - disc);
        c += seen * step(0.9940, h) * smoothstep(0.0022, 0.0013, length(dot_)) * (0.65 + 0.35 * sin(gCamPos.w * 2.0 + h * 900.0));
        const float arm = 0.0062 * (0.80 + 0.20 * sin(gCamPos.w * 3.1 + g * 700.0));
        c += seen * step(0.9940, g) * smoothstep(1.10, 0.90, (sqrt(abs(spark.x)) + sqrt(abs(spark.y))) / sqrt(arm)) * float3(1.7, 1.6, 1.3);
    } else
        c += gSunColor.rgb * 0.05 * pow(toL, 64.0);
    float thick = saturate(gSunColor.w * 80.0);
    return lerp(c, gFogColor.rgb, saturate(1 - dir.y * 7.0) * 0.85 * thick);
}

// Il tremolio del pennello: rumore stirato lungo la superficie, -0,5..0,5 circa. Serve a sfrangiare i bordi dei toni.
float brushNoise(float3 wp, float3 N) {
    const float3 q = abs(N.y) > 0.6 ? float3(dot(wp.xz, float2(0.8, 0.6)) * 1.5, wp.y, dot(wp.xz, float2(-0.6, 0.8)) * 5.5)
                                    : float3((wp.x + wp.z) * 1.6, wp.y * 6.0, (wp.x - wp.z) * 1.6);
    return (noise3(q) - 0.5) * 0.75 + (noise3(q * 2.9) - 0.5) * 0.35;
}

// I contorni. x = inchiostro (sagome spesse, spigoli rientranti sottili), y = filo di luce sugli spigoli sporgenti.
// 1/z e lineare sullo schermo per le superfici piane: la differenza seconda scatta solo sui bordi veri.
float2 inkEdge(float2 uv, float d, float3 wp, float3 N, bool moving) {
    const float wc = (d - gProj._33) / gProj._43, dist = 1.0 / wc;
    const float2 px = gScreen.zw * max(gScreen.y / 1440.0, 0.6);
    // Il tratto e piu grosso da vicino, si assottiglia lontano e respira come a mano libera (fermo sul mondo).
    const float k = clamp(13.0 / dist, 0.45, 1.25), hand = 0.72 + 0.60 * noise3(wp * 2.1);
    const float2 wide = px * (moving ? 3.7 : 2.8) * max(k * hand, 0.42);
    const float2 ring[8] = { float2(-1, 0), float2(1, 0), float2(0, -1), float2(0, 1),
                             float2(-0.71, -0.71), float2(0.71, 0.71), float2(0.71, -0.71), float2(-0.71, 0.71) };
    float w[8];
    [unroll] for (int i = 0; i < 8; i++) w[i] = (gDepth.SampleLevel(sPoint, uv + ring[i] * wide, 0) - gProj._33) / gProj._43;
    float step2 = max(max(2 * wc - w[0] - w[1], 2 * wc - w[2] - w[3]), max(2 * wc - w[4] - w[5], 2 * wc - w[6] - w[7])) / wc;
    const float gate = 0.017 + dist * 0.00018;
    const float outline = smoothstep(gate, gate * 2.0, step2) * saturate((240.0 - dist) / 130.0);
    // Gli spigoli: campioni vicini sulla stessa superficie con un'altra normale.
    float inner = 0, light = 0;
    const float2 thin = px * clamp(k, 0.6, 1.2) * 1.5;
    [unroll] for (int j = 0; j < 4; j++) {
        const float2 at = uv + ring[j] * thin;
        const float nd = gDepth.SampleLevel(sPoint, at, 0), wn = (nd - gProj._33) / gProj._43;
        const float4 g = gG1.SampleLevel(sPoint, at, 0);
        if (abs(wn - wc) > wc * 0.03 || abs(g.w - kNoLine) < 0.002) continue;
        const float bend = smoothstep(0.20, 0.42, 1 - dot(N, octDecode(g.xy)));
        if (dot(worldFromDepth(at, nd) - wp, N) < -0.0009 * dist) light = max(light, bend);   // lo spigolo sporge
        else inner = max(inner, bend);
    }
    const float near = saturate((65.0 - dist) / 30.0);
    return float2(max(outline, inner * 0.85 * near), light * near * (1 - outline));
}

float3 toonLit(float2 uv, float2 pixel, float d, float3 wp, float3 Vd) {
    float4 g0 = gG0.SampleLevel(sPoint, uv, 0);
    float4 g1 = gG1.SampleLevel(sPoint, uv, 0);
    float3 emissive = gG2.SampleLevel(sPoint, uv, 0).rgb;
    float3 N = octDecode(g1.xy);
    bool moving = g1.w > 0.505, noLine = abs(g1.w - kNoLine) < 0.002;
    float metal = noLine ? 0.0 : saturate((g1.w - (moving ? 0.51 : 0.0)) / 0.49);
    float rough = max(g1.z, 0.04);
    float ndv = saturate(dot(N, Vd)) + 1e-4;
    // L'occlusione non sfuma: e un tono in piu, netto, negli angoli.
    float ao = 0.66 + 0.34 * smoothstep(0.52, 0.62, g0.a * gAoTex.SampleLevel(sLin, uv, 0));
    float3 base = g0.rgb;
    const float brush = moving ? 0.0 : brushNoise(wp, N) * saturate(1.6 - length(gCamPos.xyz - wp) / 45.0);

    // Ombra: una tinta sola, blu-viola piena. Luce: calda. Il contrasto e di colore prima che di chiaro.
    const float night = saturate((2.8 - lum(gSunColor.rgb)) * 1.1);   // di giorno le ombre sono azzurre, non oltremare
    float3 amb = lum(lerp(irradiance(N), irradiance(float3(0, 1, 0)), 0.75)) * gAmbient.x * lerp(float3(0.88, 0.93, 1.38), float3(0.70, 0.78, 1.85), night) * 1.12;
    if (moving) amb *= 1.35;
    float shadow = smoothstep(0.44, 0.56, shadowSoft(wp, N, 0.0) + brush * 0.45);   // rotazione fissa: niente puntini
    // Il sole (o la luna) a due gradini: di striscio e di fronte.
    const float ndl = dot(N, gSunDir.xyz) + brush * 0.16;
    const float sunStep = moving ? 0.90 * smoothstep(0.07, 0.11, ndl) : 0.58 * smoothstep(0.02, 0.05, ndl) + 0.42 * smoothstep(0.40, 0.43, ndl);
    float3 light = amb * ao + gSunColor.rgb * float3(1.07, 1.0, 0.88) * sunStep * shadow * 0.80;
    // I lampioni: pozze calde a tre cerchi dal bordo dipinto.
    float3 lamps = 0;
    int count = (int)gFlags.x;
    [loop] for (int k = 0; k < count; k++) {
        float3 L = gLightPos[k].xyz - wp;
        float dist = length(L);
        float att = saturate(1 - dist / gLightPos[k].w);
        if (att <= 0) continue;
        L /= max(dist, 0.001);
        lamps += gLightCol[k].rgb * att * att * 1.3 * (0.12 + 0.75 * smoothstep(-0.05, 0.25, dot(N, L)));
    }
    const float power = lum(lamps);
    if (power > 1e-4) {
        // Il bordo delle pozze e irregolare anche da lontano: chiazze larghe ferme sul mondo.
        const float p = power * (moving ? 1.0 : 1.0 + 1.1 * (noise3(wp * 0.85) - 0.5) + 0.55 * brush);
        const float level = 0.16 * smoothstep(0.060, 0.105, p) + 0.48 * smoothstep(0.34, 0.37, p) + 0.55 * smoothstep(0.95, 0.99, p);
        const float3 tone = max(lerp(power.xxx, lamps, 1.15), 0) / power;
        light += tone * level;
    }
    // Piu luci addosso non devono bruciare i colori: sopra una certa luce si comprime.
    float total = lum(light);
    if (total > 1.7) light *= (1.7 + (total - 1.7) * 0.3) / total;
    if (moving) light = lerp(light, lum(light).xxx, 0.24);   // sui volti e sui vestiti i colori restano i loro
    light = max(light, float3(0.070, 0.070, 0.165));   // neanche l'angolo piu buio diventa nero

    float3 c = base * light;
    // Metalli alla maniera dei cartoni: tre toni netti secondo dove specchiano (terra, cielo, riflesso alto).
    if (metal > 0.05) {
        float3 r = reflect(-Vd, N);
        float tone = 0.22 + 0.30 * smoothstep(-0.04, 0.04, r.y) + 0.40 * smoothstep(0.55, 0.62, r.y);
        c = lerp(c, base * (light * 0.6 + environment(r, 0.6) * gAmbient.x * 0.45) * tone, metal);
    }
    // Riflessi netti del sole solo sulle superfici lisce.
    float gloss = saturate(1 - rough * 1.7);
    if (gloss > 0) {
        float s = pow(saturate(dot(N, normalize(Vd + gSunDir.xyz))), lerp(16.0, 300.0, gloss));
        float glint = smoothstep(0.45, 0.55, s);
        if (rough < 0.2) {   // sull'acqua il riflesso della luna o del sole e una fila di tratti orizzontali
            const float2 to = normalize(gSunDir.xz + 1e-4);
            glint *= smoothstep(0.50, 0.56, noise3(float3(dot(wp.xz, to) * 2.4, gCamPos.w * 0.8, dot(wp.xz, float2(-to.y, to.x)) * 0.45)));
        }
        c += gSunColor.rgb * glint * shadow * gloss * lerp(float3(0.35, 0.35, 0.35), base, metal);
    }
    // Acqua e vetri continuano a specchiare.
    if (rough < 0.2) {
        float3 r = reflect(-Vd, N);
        r.y = abs(r.y);
        float3 env = toonSky(normalize(r));   // si specchia il cielo disegnato, non la fotografia
        float4 ssr = gSsrTex.SampleLevel(sLin, uv, 0);
        env = lerp(env, ssr.rgb, ssr.a);
        c = lerp(c, env, saturate(0.08 + 0.92 * pow(1 - ndv, 4)) * (1 - rough * 4));
    }
    // Luce di taglio sul bordo di persone e oggetti: li stacca dallo sfondo.
    if (moving) c += smoothstep(0.56, 0.60, 1 - ndv) * saturate(N.y + 0.6) * (amb * 0.9 + gSunColor.rgb * 0.22) * lerp(base, 1.0, 0.30);
    // La stampa del cartone affonda i toni bassi: persone e nemici li riprendono, per restare leggibili in ombra.
    if (moving) c *= lerp(1.65, 1.0, smoothstep(0.02, 0.35, lum(c)));
    c += emissive;
    if (!noLine) {
        const float2 line_ = inkEdge(uv, d, wp, N, moving);
        c = lerp(c, c * 1.55 + base * 0.10, line_.y * (moving ? 0.30 : 0.75));
        c = lerp(c, c * 0.04 + float3(0.006, 0.003, 0.016), line_.x);
    }
    return c;
}

float4 psMain(V i) : SV_Target {
    float d = gDepth.SampleLevel(sPoint, i.uv, 0);
    float3 wp = worldFromDepth(i.uv, min(d, 0.999999));
    float3 toCam = gCamPos.xyz - wp;
    float3 Vd = normalize(toCam);
    if (d >= 1.0) return float4(gOptions.y > 0.5 ? toonSky(-Vd) : sky(-Vd), 1);
    [branch] if (gOptions.y > 0.5) return float4(heightFog(toonLit(i.uv, i.pos.xy, d, wp, Vd), wp), 1);

    float4 g0 = gG0.SampleLevel(sPoint, i.uv, 0);
    float4 g1 = gG1.SampleLevel(sPoint, i.uv, 0);
    float3 emissive = gG2.SampleLevel(sPoint, i.uv, 0).rgb;
    float3 N = octDecode(g1.xy);
    float rough = max(g1.z, 0.04), metal = saturate((g1.w - (g1.w > 0.5 ? 0.51 : 0.0)) / 0.49);
    float ssao = gAoTex.SampleLevel(sLin, i.uv, 0);
    float ao = g0.a * ssao;
    float3 F0 = lerp(float3(0.04, 0.04, 0.04), g0.rgb, metal);
    float3 diffColor = g0.rgb * (1 - metal);
    float ndv = saturate(dot(N, Vd)) + 1e-4;
    // Terra ed erba (ruvidita piena) sono opache: niente bagliore bianco guardando di taglio verso il sole.
    float sheen = 1 - smoothstep(0.95, 0.99, rough);

    float rnd = ign(i.pos.xy + gFlags.w * 5.588);
    float shadow = shadowSoft(wp, N, rnd);
    float3 c = brdf(diffColor, F0, rough, N, Vd, gSunDir.xyz, sheen) * gSunColor.rgb * shadow;

    int count = (int)gFlags.x;
    [loop] for (int k = 0; k < count; k++) {
        float3 L = gLightPos[k].xyz - wp;
        float dist = length(L);
        float att = saturate(1 - dist / gLightPos[k].w);
        if (att <= 0) continue;
        L /= max(dist, 0.001);
        float3 lit = brdf(diffColor, F0, max(rough, 0.12), N, Vd, L, sheen);
        lit += diffColor * 0.12;
        c += lit * gLightCol[k].rgb * att * att * 1.3;
    }

    c += diffColor * irradiance(N) * gAmbient.x * ao;

    float3 R = reflect(-Vd, N);
    R = normalize(lerp(R, N, rough * rough));
    float3 env = environment(R, rough) * gAmbient.x;
    float occluded = saturate(pow(ndv + ao, exp2(-16 * rough - 1)) - 1 + ao);
    env *= occluded;
    float4 ssr = gSsrTex.SampleLevel(sLin, i.uv, 0);
    env = lerp(env, ssr.rgb, ssr.a);
    float2 ab = envBrdf(rough, ndv);
    c += env * (F0 * ab.x + ab.y) * sheen;

    c += emissive;
    return float4(heightFog(c, wp), 1);
}
)HLSL";

// ====================================================================== effetti in screen space
static const char* kEffectsHlsl = R"HLSL(
Texture2D gTex0 : register(t0);
Texture2D gTex1 : register(t1);
Texture2D gTex2 : register(t2);
Texture2D gTex3 : register(t3);
SamplerState sLin : register(s2);
SamplerState sPoint : register(s3);
SamplerState sSky : register(s4);
struct V { float4 pos : SV_Position; float2 uv : TEXCOORD0; };
V vsMain(uint id : SV_VertexID) {
    V o;
    o.uv = float2((id << 1) & 2, id & 2);
    o.pos = float4(o.uv * float2(2, -2) + float2(-1, 1), 0, 1);
    return o;
}

// ---- Occlusione ambientale: t0 profondita, t1 normali
float4 psSsao(V i) : SV_Target {
    float d = gTex0.SampleLevel(sPoint, i.uv, 0).r;
    if (d >= 1.0) return 1;
    float3 p = viewFromDepth(i.uv, d);
    float3 n = normalize(mul(octDecode(gTex1.SampleLevel(sPoint, i.uv, 0).xy), (float3x3)gView));
    float rnd = ign(i.pos.xy + gFlags.w * 2.31) * 6.28318;
    const float radius = 0.75;
    float sr = min(radius * gProj._22 * 0.5 / p.z, 0.11);
    float occ = 0;
    [unroll] for (int k = 0; k < 16; k++) {
        float a = rnd + k * 2.39996;
        float r = (k + 0.6) / 16.0;
        float2 o = float2(cos(a) * gProj._11 / gProj._22, sin(a)) * r * sr;
        float2 uv = i.uv + o;
        float3 v = viewFromDepth(uv, gTex0.SampleLevel(sPoint, uv, 0).r) - p;
        float l2 = dot(v, v);
        occ += max(0, dot(n, v) - 0.006 * p.z) / (l2 + 0.05) * saturate(1 - l2 / (radius * radius * 3));
    }
    return saturate(1 - occ * 0.125);
}
// t0 occlusione, t1 profondita
float4 psSsaoBlur(V i) : SV_Target {
    float z = linearDepth(gTex1.SampleLevel(sPoint, i.uv, 0).r);
    float s = 0, ws = 0;
    [unroll] for (int y = -2; y < 2; y++)
        [unroll] for (int x = -2; x < 2; x++) {
            float2 uv = i.uv + (float2(x, y) + 0.5) * p0.xy;
            float w = saturate(1 - abs(linearDepth(gTex1.SampleLevel(sPoint, uv, 0).r) - z) * 4 / max(z, 1)) + 0.001;
            s += gTex0.SampleLevel(sLin, uv, 0).r * w;
            ws += w;
        }
    return s / ws;
}

// ---- Riflessi in screen space: t0 profondita, t1 normali, t2 fotogramma precedente
float4 psSsr(V i) : SV_Target {
    float d = gTex0.SampleLevel(sPoint, i.uv, 0).r;
    if (d >= 1.0) return 0;
    float4 g1 = gTex1.SampleLevel(sPoint, i.uv, 0);
    float rough = g1.z;
    const float maxRough = 0.45;
    if (rough > maxRough) return 0;
    float3 P = viewFromDepth(i.uv, d);
    float3 N = normalize(mul(octDecode(g1.xy), (float3x3)gView));
    float3 R = reflect(normalize(P), N);
    float3 O = P + N * (0.02 + P.z * 0.002);
    float stride = 0.09 + P.z * 0.006;
    float prevT = 0, t = stride * (0.4 + ign(i.pos.xy + gFlags.w * 1.7));
    bool hit = false;
    [loop] for (int k = 0; k < 40; k++) {
        float3 S = O + R * t;
        if (S.z < 0.2) break;
        float2 uv = viewToUv(S);
        if (any(uv < 0) || any(uv > 1)) break;
        float sd = gTex0.SampleLevel(sPoint, uv, 0).r;
        float diff = S.z - linearDepth(sd);
        if (sd < 1.0 && diff > 0 && diff < 0.25 + stride * 1.5) { hit = true; break; }
        prevT = t;
        t += stride;
        stride *= 1.1;
    }
    if (!hit) return 0;
    float lo = prevT, hi = t;
    [unroll] for (int k = 0; k < 5; k++) {
        float mid = (lo + hi) * 0.5;
        float3 S = O + R * mid;
        if (S.z > linearDepth(gTex0.SampleLevel(sPoint, viewToUv(S), 0).r)) hi = mid;
        else lo = mid;
    }
    float2 uv = viewToUv(O + R * hi);
    float3 wp = worldFromDepth(uv, gTex0.SampleLevel(sPoint, uv, 0).r);
    float4 prev = mul(float4(wp, 1), gPrevViewProj);
    float2 puv = prev.xy / prev.w * float2(0.5, -0.5) + 0.5;
    if (any(puv < 0) || any(puv > 1)) return 0;
    float3 col = min(gTex2.SampleLevel(sLin, puv, 0).rgb, 12.0);
    float2 e = abs(uv * 2 - 1);
    float conf = saturate((1 - max(e.x, e.y)) * 7) * saturate((maxRough - rough) * 5) * saturate(1 - hi / 40.0);
    return float4(col, conf * p0.x);
}

// ---- Raggi di luce volumetrica: t0 profondita
float4 psShafts(V i) : SV_Target {
    float d = gTex0.SampleLevel(sPoint, i.uv, 0).r;
    float3 wp = worldFromDepth(i.uv, min(d, 0.99995));
    float3 v = wp - gCamPos.xyz;
    float len = min(length(v), 48.0);
    float3 dir = normalize(v);
    const int steps = 22;
    float stepLen = len / steps;
    float t = stepLen * ign(i.pos.xy + gFlags.w * 3.7);
    float acc = 0;
    [loop] for (int k = 0; k < steps; k++) {
        float3 p = gCamPos.xyz + dir * t;
        float dens = exp(-max(p.y, 0) * 0.2) *
                     (0.45 + 1.1 * noise3(p * 0.4 + float3(gCamPos.w * 0.15, 0, gCamPos.w * 0.09)));
        acc += shadowHard(p) * dens * stepLen;
        t += stepLen;
    }
    const float g = 0.55;
    float phase = (1 - g * g) / (4 * PI * pow(1 + g * g - 2 * g * dot(dir, gSunDir.xyz), 1.5));
    return float4(gSunColor.rgb * acc * phase * p0.x, 1);
}
float4 psShaftsApply(V i) : SV_Target {
    float3 s = 0;
    [unroll] for (int y = -1; y <= 1; y++)
        [unroll] for (int x = -1; x <= 1; x++)
            s += gTex0.SampleLevel(sLin, i.uv + float2(x, y) * p0.xy * 1.3, 0).rgb;
    return float4(s / 9.0, 0);
}

// ---- Anti-aliasing temporale: t0 fotogramma, t1 storico, t2 profondita, t3 normali (segno di movimento)
float3 toYCoCg(float3 c) { return float3(dot(c, float3(0.25, 0.5, 0.25)), dot(c, float3(0.5, 0, -0.5)), dot(c, float3(-0.25, 0.5, -0.25))); }
float3 fromYCoCg(float3 c) { return float3(c.x + c.y - c.z, c.x + c.z, c.x - c.y - c.z); }
float3 compress(float3 c) { return c / (1 + max(c.r, max(c.g, c.b))); }
float3 expand(float3 c) { return c / max(1 - max(c.r, max(c.g, c.b)), 0.02); }

float3 historyCatmull(float2 uv) {
    float2 size = gScreen.xy, pos = uv * size;
    float2 c = floor(pos - 0.5) + 0.5, f = pos - c;
    float2 w0 = f * (-0.5 + f * (1 - 0.5 * f));
    float2 w1 = 1 + f * f * (-2.5 + 1.5 * f);
    float2 w2 = f * (0.5 + f * (2 - 1.5 * f));
    float2 w3 = f * f * (-0.5 + 0.5 * f);
    float2 w12 = w1 + w2;
    float2 t0 = (c - 1) * gScreen.zw, t3 = (c + 2) * gScreen.zw, t12 = (c + w2 / w12) * gScreen.zw;
    float4 s = float4(gTex1.SampleLevel(sLin, float2(t12.x, t0.y), 0).rgb, 1) * (w12.x * w0.y) +
               float4(gTex1.SampleLevel(sLin, float2(t0.x, t12.y), 0).rgb, 1) * (w0.x * w12.y) +
               float4(gTex1.SampleLevel(sLin, float2(t12.x, t12.y), 0).rgb, 1) * (w12.x * w12.y) +
               float4(gTex1.SampleLevel(sLin, float2(t3.x, t12.y), 0).rgb, 1) * (w3.x * w12.y) +
               float4(gTex1.SampleLevel(sLin, float2(t12.x, t3.y), 0).rgb, 1) * (w12.x * w3.y);
    return max(s.rgb / s.a, 0);
}

Texture2D<float> gReactive : register(t4);
float4 psTaa(V i) : SV_Target {
    float2 px = gScreen.zw;
    float closest = 2, moving = 0, react = 0;
    float2 closestUv = i.uv;
    float3 mn = 1e5, mx = -1e5, mean = 0, cur = 0;
    [unroll] for (int y = -1; y <= 1; y++)
        [unroll] for (int x = -1; x <= 1; x++) {
            float2 uv = i.uv + float2(x, y) * px;
            float d = gTex2.SampleLevel(sPoint, uv, 0).r;
            if (d < closest) { closest = d; closestUv = uv; }
            if (d < 1.0) moving = max(moving, step(0.5, gTex3.SampleLevel(sPoint, uv, 0).w));
            react = max(react, gReactive.SampleLevel(sPoint, uv, 0));
            float3 s = toYCoCg(compress(gTex0.SampleLevel(sPoint, uv, 0).rgb));
            mn = min(mn, s);
            mx = max(mx, s);
            mean += s;
            if (x == 0 && y == 0) cur = s;
        }
    mean /= 9.0;
    float3 wp = worldFromDepth(closestUv, min(closest, 0.999999));
    float4 now = mul(float4(wp, 1), gViewProjClean), before = mul(float4(wp, 1), gPrevViewProj);
    float2 huv = i.uv + (before.xy / before.w - now.xy / now.w) * float2(0.5, -0.5);
    if (p0.x < 0.5 || any(huv < 0) || any(huv > 1)) return float4(expand(fromYCoCg(cur)), 1);
    float3 hist = toYCoCg(compress(historyCatmull(huv)));
    // Ritaglia lo storico dentro il riquadro dei colori vicini.
    float3 center = (mn + mx) * 0.5, ext = (mx - mn) * 0.5 + 0.004;
    float3 off = hist - center;
    float k = max(abs(off.x / ext.x), max(abs(off.y / ext.y), abs(off.z / ext.z)));
    if (k > 1) hist = center + off / k;
    // Scintille e lampi cambiano a ogni fotogramma: li lo storico li cancellerebbe.
    float3 r = lerp(hist, cur, max(moving > 0.5 ? 0.5 : 0.1, react * 0.9));
    return float4(expand(fromYCoCg(r)), 1);
}

// ---- Prefiltro del cielo per i riflessi: t0 sorgente equirettangolare. p0.x = rugosita
float3 dirFromUv(float2 uv) {
    float th = uv.y * PI, ph = (uv.x - 0.5) * 2 * PI;
    return float3(sin(th) * sin(ph), cos(th), sin(th) * cos(ph));
}
float4 psPrefilter(V i) : SV_Target {
    float3 N = dirFromUv(i.uv);
    float rough = p0.x;
    if (rough < 0.01) return float4(gTex0.SampleLevel(sSky, i.uv, 1).rgb, 1);
    float3 up = abs(N.y) < 0.99 ? float3(0, 1, 0) : float3(1, 0, 0);
    float3 T = normalize(cross(up, N)), B = cross(N, T);
    float a = rough * rough, a2 = a * a;
    float3 sum = 0;
    float total = 0;
    const int count = 128;
    [loop] for (int k = 0; k < count; k++) {
        float2 xi = float2(k / (float)count, reversebits((uint)k) * 2.3283064365386963e-10);
        float phi = 2 * PI * xi.x;
        float ct = sqrt((1 - xi.y) / (1 + (a2 - 1) * xi.y)), st = sqrt(1 - ct * ct);
        float3 H = T * (st * cos(phi)) + B * (st * sin(phi)) + N * ct;
        float3 L = 2 * dot(N, H) * H - N;
        float ndl = dot(N, L);
        if (ndl <= 0) continue;
        float dd = ct * ct * (a2 - 1) + 1;
        float pdf = a2 / (PI * dd * dd) * 0.25 + 1e-4;
        float mip = 0.5 * log2((1.0 / (count * pdf)) / (4 * PI / (1024.0 * 512.0))) + 1;
        float2 uv = float2(atan2(L.x, L.z) / (2 * PI) + 0.5, acos(clamp(L.y, -1, 1)) / PI);
        sum += gTex0.SampleLevel(sSky, uv, max(mip, 0)).rgb * ndl;
        total += ndl;
    }
    return float4(sum / max(total, 1e-4), 1);
}

// ---- Bloom: p0 = (texel x, y, soglia, primo passaggio)
float3 bright(float3 c) {
    if (p0.w < 0.5) return c;
    float l = max(c.r, max(c.g, c.b));
    return c * max(l - p0.z, 0) / max(l, 0.0001) / (1 + l * 0.05);
}
float4 psDown(V i) : SV_Target {
    float3 s = 0;
    s += bright(gTex0.SampleLevel(sLin, i.uv + p0.xy * float2(-1, -1), 0).rgb);
    s += bright(gTex0.SampleLevel(sLin, i.uv + p0.xy * float2( 1, -1), 0).rgb);
    s += bright(gTex0.SampleLevel(sLin, i.uv + p0.xy * float2(-1,  1), 0).rgb);
    s += bright(gTex0.SampleLevel(sLin, i.uv + p0.xy * float2( 1,  1), 0).rgb);
    return float4(min(s * 0.25, 24.0), 1);
}
float4 psUp(V i) : SV_Target {
    float3 s = 0;
    [unroll] for (int y = -1; y <= 1; y++)
        [unroll] for (int x = -1; x <= 1; x++)
            s += gTex0.SampleLevel(sLin, i.uv + float2(x, y) * p0.xy, 0).rgb * ((x == 0 ? 2 : 1) * (y == 0 ? 2 : 1));
    return float4(s / 16.0 * p0.z, 1);
}

// ---- Composizione: p0 = (bloom, esposizione, vignettatura, tempo), p1 = (dissolvenza, danno, vita bassa,
//      saturazione), p2 = (correzione colore rgb, saturazione regione), p3 = (nitidezza, texel x, y)
static const float3x3 kAcesIn = { {0.59719, 0.35458, 0.04823}, {0.07600, 0.90834, 0.01566}, {0.02840, 0.13383, 0.83777} };
static const float3x3 kAcesOut = { {1.60475, -0.53108, -0.07367}, {-0.10208, 1.10813, -0.00605}, {-0.00327, -0.07276, 1.07602} };
float3 aces(float3 c) {
    c = mul(kAcesIn, c);
    float3 a = c * (c + 0.0245786) - 0.000090537;
    float3 b = c * (0.983729 * c + 0.4329510) + 0.238081;
    return saturate(mul(kAcesOut, a / b));
}
float4 psComposite(V i) : SV_Target {
    float3 c = gTex0.SampleLevel(sLin, i.uv, 0).rgb;
    if (p3.x > 0) {
        float3 n = gTex0.SampleLevel(sLin, i.uv + float2(p3.y, 0), 0).rgb + gTex0.SampleLevel(sLin, i.uv - float2(p3.y, 0), 0).rgb +
                   gTex0.SampleLevel(sLin, i.uv + float2(0, p3.z), 0).rgb + gTex0.SampleLevel(sLin, i.uv - float2(0, p3.z), 0).rgb;
        float3 detail = c - n * 0.25;
        c = max(c + clamp(detail, -c * 0.35, c * 0.35 + 0.02) * p3.x, 0);
    }
    c += gTex1.SampleLevel(sLin, i.uv, 0).rgb * p0.x;
    const bool toon = gOptions.y > 0.5;
    // A cartone la curva e piu morbida: le ombre non affogano nel nero.
    if (toon) c = 1.0 - exp(-c * p2.rgb * p0.y * 0.90);
    else c = aces(c * p2.rgb * p0.y);
    c = pow(c, 1.0 / 2.2);
    float l = dot(c, float3(0.299, 0.587, 0.114));
    c = max(lerp(float3(l, l, l), c, p1.w * p2.w * (toon ? 1.04 : 1.0)), 0);
    if (toon) {   // la stampa del cartone: ombre verso il blu, luci verso il caldo, colori pieni, un filo di contrasto
        const float k = dot(c, float3(0.299, 0.587, 0.114));
        c = lerp(c, c * float3(0.88, 0.90, 1.20) + float3(0.0, 0.002, 0.018), 1.0 - smoothstep(0.06, 0.42, k));
        c = lerp(c, c * float3(1.04, 1.01, 0.94), smoothstep(0.45, 0.88, k));
        c = saturate(lerp(dot(c, float3(0.299, 0.587, 0.114)).xxx, c, 1.12));
        c = lerp(c, c * c * (3.0 - 2.0 * c), 0.28);
    }
    float2 q = i.uv * 2 - 1;
    float r = dot(q, q);
    c *= 1 - p0.z * (toon ? 0.35 : 1.0) * saturate(r * 0.34 - 0.06);
    float edge = saturate(r * 0.7 - 0.2);
    c = lerp(c, float3(0.45, 0.0, 0.0), saturate(edge * (p1.y + p1.z * (0.55 + 0.25 * sin(p0.w * 5)))));
    c *= 1 - p1.x;
    c += (frac(sin(dot(i.pos.xy + p0.w, float2(12.9898, 78.233))) * 43758.5453) - 0.5) / 200.0;
    return float4(c, dot(c, float3(0.299, 0.587, 0.114)));
}

// ---- FXAA: p0 = (texel x, y)
float4 psFxaa(V i) : SV_Target {
    float2 t = p0.xy;
    float4 m = gTex0.SampleLevel(sLin, i.uv, 0);
    float nw = gTex0.SampleLevel(sLin, i.uv + float2(-1, -1) * t, 0).a;
    float ne = gTex0.SampleLevel(sLin, i.uv + float2( 1, -1) * t, 0).a;
    float sw = gTex0.SampleLevel(sLin, i.uv + float2(-1,  1) * t, 0).a;
    float se = gTex0.SampleLevel(sLin, i.uv + float2( 1,  1) * t, 0).a;
    float lmin = min(m.a, min(min(nw, ne), min(sw, se)));
    float lmax = max(m.a, max(max(nw, ne), max(sw, se)));
    float2 dir = float2(-((nw + ne) - (sw + se)), (nw + sw) - (ne + se));
    float reduce = max((nw + ne + sw + se) * 0.03125, 0.0078125);
    dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + reduce), -8, 8) * t;
    float4 a = 0.5 * (gTex0.SampleLevel(sLin, i.uv + dir * (1.0 / 3.0 - 0.5), 0) + gTex0.SampleLevel(sLin, i.uv + dir * (2.0 / 3.0 - 0.5), 0));
    float4 b = a * 0.5 + 0.25 * (gTex0.SampleLevel(sLin, i.uv - dir * 0.5, 0) + gTex0.SampleLevel(sLin, i.uv + dir * 0.5, 0));
    return float4((b.a < lmin || b.a > lmax) ? a.rgb : b.rgb, 1);
}
float4 psCopy(V i) : SV_Target { return float4(gTex0.SampleLevel(sLin, i.uv, 0).rgb, 1); }

// Ridipinge la texture di un vestito (p0: grandezza di un punto, raggio del pennello): filtro di Kuwahara, che
// stende il colore a macchie senza sciogliere i bordi, piu pieghe marcate e un filo scuro dove il disegno cambia.
float4 psPaint(V i) : SV_Target {
    const float2 px = p0.xy * p0.z;
    float3 mean[4], square[4];
    for (int q = 0; q < 4; q++) { mean[q] = 0; square[q] = 0; }
    [loop] for (int y = 0; y <= 4; y++)
        [loop] for (int x = 0; x <= 4; x++)
            [unroll] for (int q = 0; q < 4; q++) {
                const float2 side = float2((q & 1) ? 1 : -1, (q & 2) ? 1 : -1);
                const float3 c = gTex0.SampleLevel(sLin, i.uv + float2(x, y) * side * px, 0).rgb;
                mean[q] += c;
                square[q] += c * c;
            }
    float3 col = 0;
    float best = 1e9;
    for (int q = 0; q < 4; q++) {
        const float3 m = mean[q] / 25.0;
        const float v = dot(abs(square[q] / 25.0 - m * m), 1);
        if (v < best) { best = v; col = m; }
    }
    const float3 lw = float3(0.299, 0.587, 0.114);
    const float broad = dot(gTex0.SampleLevel(sLin, i.uv, 5).rgb, lw), here = dot(col, lw);
    col *= pow(clamp((here + 0.004) / (broad + 0.004), 0.35, 2.4), 0.95);   // le pieghe si staccano
    const float2 e = p0.xy * 3.0 * p0.z;
    const float gx = dot(gTex0.SampleLevel(sLin, i.uv + float2(e.x, 0), 1.5).rgb - gTex0.SampleLevel(sLin, i.uv - float2(e.x, 0), 1.5).rgb, lw);
    const float gy = dot(gTex0.SampleLevel(sLin, i.uv + float2(0, e.y), 1.5).rgb - gTex0.SampleLevel(sLin, i.uv - float2(0, e.y), 1.5).rgb, lw);
    const float ink = smoothstep(0.035, 0.11, sqrt(gx * gx + gy * gy) / (broad + 0.06) * 0.35);
    col *= 1.0 - 0.75 * ink;
    col = max(lerp(dot(col, lw).xxx, col, 1.18), 0);
    return float4(col, gTex0.SampleLevel(sLin, i.uv, 0).a);
}
)HLSL";

// ====================================================================== particelle
static const char* kParticleHlsl = R"HLSL(
Texture2D<float> gDepth : register(t3);
struct VSIn { float3 pos : POSITION; float2 uv : TEXCOORD0; float4 col : COLOR; float4 data : TEXCOORD1; };
struct V { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 col : COLOR; float vz : TEXCOORD1; float4 data : TEXCOORD2; };
V vsMain(VSIn i) {
    V o;
    o.pos = mul(float4(i.pos, 1), gViewProj);
    o.uv = i.uv; o.col = i.col; o.vz = o.pos.w; o.data = i.data;
    return o;
}
struct Out { float4 color : SV_Target0; float4 mask : SV_Target1; };
// Le forme (le stesse di render/fx.h). A cartone sono piene, a toni netti, col bordo scuro; altrimenti luce che si somma.
// Alfa premoltiplicato: col.a < 0 indica una particella additiva.
Out psMain(V i) {
    const bool toon = gOptions.y > 0.5;
    const int shape = (int)(i.data.x + 0.5);
    const float seed = i.data.y, age = i.data.z, time = gCamPos.w;
    const float2 p = i.uv * 2 - 1;
    float3 col = i.col.rgb;
    float alpha = abs(i.col.a);
    bool add = i.col.a < 0;
    float a = 0, react = 0.9, softness = 8.0;

    if (shape == 0) {
        const float r = saturate(1 - length(p));
        a = r * r;
        react = 0.0;
        softness = 2.5;
    } else if (shape == 1) {   // scintilla: punta in testa, coda che si assottiglia
        const float q = i.uv.x, across = abs(p.y);
        const float w = max(smoothstep(0.0, 0.8, q) * sqrt(saturate((1.0 - q) * 6.0)), 1e-3);
        const float core = saturate(1 - across / (w * 0.5)) * smoothstep(0.35, 0.7, q);
        if (toon) a = step(across, w);
        else { a = saturate((w - across) / w * 1.5); add = true; }
        col = lerp(col * (0.55 + 0.45 * q), dot(col, 0.4) * float3(1.3, 1.25, 1.1), saturate(core * 2));
    } else if (shape == 2) {   // lampo a stella: raggi di lunghezze diverse, cuore bianco
        const float r = length(p), turn = atan2(p.y, p.x) / (2 * PI) + seed;
        const float k = frac(turn) * 9.0, id = floor(k), f = frac(k) - 0.5;
        const float len = 0.45 + 0.55 * hash3(float3(id, seed * 31.0, 1.7));
        const float spike = saturate(1 - abs(f) * 2.0);
        const float R = lerp(0.20 * (1 - age), len * (1 - 0.35 * age), spike * spike * spike);
        const float white = lerp(0.62, 0.25, age);
        if (toon) {
            a = step(r, R);
            col = r < R * white ? dot(col, 0.4) * float3(1.35, 1.3, 1.2) : (r < R * 0.86 ? col : col * float3(0.85, 0.42, 0.22));
        } else {
            a = saturate(1 - r / max(R, 1e-3)) + saturate(1 - r * 2.2) * 0.8;
            col = lerp(col, dot(col, 0.4) * float3(1.3, 1.25, 1.1), saturate(1 - r * 3));
            add = true;
        }
        softness = 14.0;
    } else if (shape == 3) {   // nuvoletta che si sfalda
        const float n = noise3(float3(p * 2.1 + seed * 17.0, seed * 9.0 + age * 1.6));
        const float edge = length(p) + (n - 0.5) * 0.9;
        const float thr = 0.92 - age * age * 0.55;
        const float light = saturate(0.5 - p.y * 0.55 + (noise3(float3(p * 4.0, seed * 3.0)) - 0.5) * 0.7);
        if (toon) {
            a = step(edge, thr);
            col *= light > 0.52 ? 1.16 : 0.84;
            if (edge > thr - 0.08) col *= 0.66;
        } else {
            a = smoothstep(thr + 0.15, thr - 0.5, edge) * 0.7;
            col *= 0.75 + 0.5 * light;
        }
        react = 0.6;
        softness = 2.2;
    } else if (shape == 4) {   // goccia: tonda davanti, filo dietro
        const float q = i.uv.x, across = abs(p.y);
        const float w = max(q < 0.72 ? smoothstep(0.0, 0.72, q) * 0.92 : sqrt(saturate(1 - pow((q - 0.72) / 0.28, 2))) * 0.92, 1e-3);
        if (toon) {
            a = step(across, w);
            if (across > w * 0.62) col *= 0.35;
            else if (p.y < -w * 0.15 && q > 0.55) col = col * 2.2 + 0.02;
        } else a = saturate((w - across) / w * 2.0);
        softness = 12.0;
    } else if (shape == 5) {   // fiamma: lingua che ondeggia, tre toni a cartone
        const float h = 1 - i.uv.y;                     // 0 alla base, 1 in cima
        const float wave = noise3(float3(p.x * 1.6 + seed * 7.0, h * 3.2 - time * 4.6, seed)) - 0.5;
        const float fine = noise3(float3(p.x * 4.0 - seed * 3.0, h * 7.0 - time * 8.5, seed * 5.0)) - 0.5;
        const float x = p.x + wave * (0.25 + h * 0.9) + fine * 0.28 * h;
        const float wide = h < 0.24 ? sqrt(saturate(h / 0.24)) * 0.82 : 0.82 * pow(saturate(1 - (h - 0.24) / 0.76), 0.85);
        const float d = wide - abs(x) + fine * 0.22 * h - max(h - 0.55, 0) * max(-wave, 0) * 1.8;
        const float3 hot = dot(col, 0.4) * float3(1.55, 1.35, 0.75);
        if (toon) {
            a = step(0.0, d);
            col = (d > 0.34 && h < 0.46) ? hot : ((d > 0.15 && h < 0.70) ? i.col.rgb : i.col.rgb * float3(0.80, 0.36, 0.22));
            if (d < 0.055) col = i.col.rgb * float3(0.30, 0.07, 0.05);
        } else {
            a = smoothstep(0.0, 0.30, d);
            col = lerp(i.col.rgb * float3(0.85, 0.38, 0.2), lerp(i.col.rgb, hot, saturate(d * 2.6 - h * 1.1)), saturate(d * 3.0));
            add = true;
        }
        react = 0.6;
        softness = 9.0;
    } else if (shape == 6) {   // scia della lama: una falce che si assottiglia all'indietro
        const float q = saturate(i.uv.x), v = i.uv.y;   // v: 0 all'impugnatura, 1 in punta
        const float from = 1.0 - (0.05 + 0.42 * pow(q, 1.5));
        const float streak = noise3(float3(v * 19.0 + seed, q * 1.3, seed));
        if (toon) {   // il filo e pieno e chiaro, il resto della falce e velato e rigato
            a = step(from, v) * step(v, 1.0) * ((q < 0.55 && streak < 0.48) ? 0 : 1);
            const bool edge_ = v > 0.90;
            col = edge_ ? dot(col, 0.4) * float3(1.25, 1.25, 1.25) : col;
            alpha *= saturate(q * 1.6) * (edge_ ? 1.0 : (streak > 0.55 ? 0.62 : 0.34));
        } else {
            a = smoothstep(from - 0.05, 0.99, v) * q * q * (0.6 + 0.6 * streak) * 0.8;
            add = true;
        }
        alpha *= saturate((i.vz - 0.9) / 1.6);   // a ridosso della camera non deve coprire lo schermo
        softness = 6.0;
    } else if (shape == 7) {   // anello d'urto che si apre
        const float r = length(p), R = 0.35 + 0.62 * sqrt(age), wide = 0.055 * (1 - age) + 0.010;
        const float d = abs(r - R) / wide;
        if (toon) {
            a = step(d, 1.0);
            col = d < 0.45 ? dot(col, 0.4) * float3(1.3, 1.3, 1.25) : col;
        } else {
            a = saturate(1 - d);
            add = true;
        }
        alpha *= saturate((1 - age) * 1.6) * 0.8;
        softness = 14.0;
    } else if (shape == 8) {   // lucciola: un punto acceso e il suo alone
        const float r = length(p);
        const float halo = pow(saturate(1 - r), 2.4);
        a = halo * 0.42 + saturate((0.24 - r) * 16.0);
        col *= r < 0.24 ? 2.6 : 1.0;
        add = true;
        react = 0.5;
        softness = 3.0;
    } else if (shape == 9) {   // scheggia
        const float e = abs(p.x) * (0.85 + 0.3 * hash3(float3(seed, 2, 3))) + abs(p.y) * 1.35 + (p.x * p.y) * (seed - 0.5);
        a = step(e, 0.92);
        col *= p.y < -p.x * 0.4 ? 1.25 : 0.7;
        if (e > 0.68) col *= 0.3;
        softness = 14.0;
    } else {   // riflesso di un lume sull'acqua: trattini che tremano, solo dove si vede l'Arno
        const float d = gDepth.Load(int3(i.pos.xy, 0));
        const float3 wp = worldFromDepth(i.pos.xy * gScreen.zw, min(d, 0.999999));
        if (d >= 1.0 || wp.y > i.data.w + 0.12) discard;
        const float y = i.uv.y;
        const float row = floor(y * 34.0 - time * 3.0 + seed * 40.0);
        const float shift = (noise3(float3(row * 0.37, time * 1.6, seed * 11.0)) - 0.5) * 1.15;
        const float half_ = (0.22 + 0.55 * hash3(float3(row, seed * 17.0, 3.1))) * (1.0 - 0.55 * y);
        const float gap = frac(y * 34.0 - time * 3.0 + seed * 40.0);
        const float body = saturate(1 - abs(p.x - shift * (0.35 + y)) / max(half_, 0.05));
        a = (toon ? step(0.001, body) * step(gap, 0.62) : body * (0.55 + 0.45 * step(gap, 0.6))) * smoothstep(0.0, 0.06, y) * (1.0 - smoothstep(0.55, 1.0, y));
        if (toon && body > 0.55) col *= 1.5;
        add = true;
        react = 0.35;
        softness = 0.0;
    }

    if (softness > 0) a *= saturate((linearDepth(gDepth.Load(int3(i.pos.xy, 0))) - i.vz) * softness);
    a *= alpha;
    Out o;
    o.color = float4(col * a, add ? 0 : a);
    const float m = saturate(a * 1.6) * react;
    o.mask = float4(m, 0, 0, m);
    return o;
}
)HLSL";
// ====================================================================== interfaccia
static const char* kUiHlsl = R"HLSL(
cbuffer Ui : register(b0) { float4 uScreen; };
Texture2D gAtlas : register(t0);
SamplerState sLin : register(s2);
struct VSIn { float2 pos : POSITION; float2 uv : TEXCOORD0; float4 col : COLOR; };
struct V { float4 pos : SV_Position; float2 uv : TEXCOORD0; float4 col : COLOR; };
V vsMain(VSIn i) {
    V o;
    o.pos = float4(i.pos.x / uScreen.x * 2 - 1, 1 - i.pos.y / uScreen.y * 2, 0, 1);
    o.uv = i.uv; o.col = i.col;
    return o;
}
float4 psMain(V i) : SV_Target {
    float a = gAtlas.Sample(sLin, i.uv).r * i.col.a;
    return float4(i.col.rgb * a, a);
}
// La mappa: un'immagine a colori al posto dell'atlante dei caratteri.
float4 psImage(V i) : SV_Target {
    float3 c = gAtlas.Sample(sLin, i.uv).rgb * i.col.rgb;
    return float4(c * i.col.a, i.col.a);
}
// Le illustrazioni: colori gia moltiplicati per la trasparenza.
float4 psArt(V i) : SV_Target {
    float4 t = gAtlas.Sample(sLin, i.uv);
    return t * i.col.a;
}
)HLSL";
