#include "scene_fx.h"
#include "../render/fx.h"

namespace {
constexpr float kRiverLevel = -3.2f;   // il pelo dell'Arno (come in town.cpp)

float frac01(float x) { return x - std::floor(x); }
float scramble(float n) { return frac01(std::sin(n * 127.1f) * 43758.547f); }
}  // namespace

void drawParticles(const Game& g, Renderer& r, const Camera& cam) {
    for (const Particle& q : g.particles) {
        const float life = saturate(q.life / q.maxLife), age = 1.0f - life;
        Sprite s;
        s.shape = q.shape;
        s.color = q.color;
        s.additive = q.additive;
        s.seed = q.seed;
        s.age = age;
        float size = q.size;
        Vec3 pos = q.pos;
        if (q.pull > 0) {   // un poco verso la camera: un colpo si vede anche se nasce a filo del corpo
            const Vec3 to = cam.eye - pos;
            const float d = length(to);
            if (d > 0.5f) {
                const float m = minf(q.pull, d * 0.4f);
                pos += to * (m / d);
                size *= (d - m) / d;
            }
        }
        s.width = s.height = size;
        s.alpha = q.alpha;
        switch (q.shape) {
        case FX_SPARK:
        case FX_DROP: {
            float len;
            Vec3 axis;
            if (q.length > 0) {   // un tratto nell'aria: si allunga di colpo e poi si assottiglia
                axis = q.axis;
                len = q.length * minf(1.0f, 0.5f + age * 3.0f);
                s.height = size * minf(1.0f, life * 2.0f);
                pos += axis * (len * 0.5f);
            } else {
                axis = q.vel;
                len = clampf(length(q.vel) * q.stretch, size * 1.6f, q.stretch > 0.1f ? 4.0f : 1.3f);
                s.height = size * (0.45f + 0.55f * life);
            }
            s.axis = axis;
            s.width = len;
            s.alpha = q.alpha * saturate(life * 3.0f);
            break;
        }
        case FX_FLASH:
            s.width = s.height = size * (0.72f + 0.38f * saturate(age * 4.0f));
            s.rot = q.rot;
            s.alpha = q.alpha * saturate(life * 2.5f);
            break;
        case FX_RING: break;
        case FX_PUFF:
            s.rot = q.rot * 0.1f;
            s.alpha = q.alpha * 0.9f * saturate(life * 2.5f);
            break;
        case FX_CHIP:
            s.rot = q.rot;
            s.alpha = q.alpha * saturate(life * 4.0f);
            break;
        default: s.alpha = q.alpha * saturate(life * 2.0f) * saturate((q.maxLife - q.life) * 6.0f); break;
        }
        s.pos = pos;
        r.sprite(s);
    }
}

void drawFlame(Renderer& r, const Vec3& base, float width, float height, const Vec3& color, float time, float seed, float strength, int embers,
               bool smoke) {
    Sprite s;
    s.shape = FX_FLAME;
    s.upright = true;
    s.alpha = strength;
    const float breathe = 1.0f + 0.10f * std::sin(time * 9.0f + seed * 40.0f) + 0.07f * std::sin(time * 21.0f + seed * 13.0f);
    s.pos = base;
    s.color = color;
    s.width = width * 1.25f;
    s.height = height * breathe;
    s.seed = frac01(seed);
    r.sprite(s);
    if (width > 0.15f) {   // i fuochi grandi hanno due lingue minori di lato
        for (int k = -1; k <= 1; k += 2) {
            s.pos = base + Vec3(k * width * 0.22f, 0, -k * width * 0.14f);
            s.width = width * 0.72f;
            s.height = height * 0.66f * (2.0f - breathe);
            s.seed = frac01(seed + 0.31f * (k + 2));
            r.sprite(s);
        }
    }
    r.particle(base + Vec3(0, height * 0.35f, 0), width * 3.4f, color * 0.55f, 0.20f * strength, true);
    for (int i = 0; i < embers; i++) {   // faville che salgono e si spengono
        const float phase = frac01(time * (0.55f + 0.35f * scramble(seed + i)) + scramble(seed * 3.0f + i));
        const float turn = phase * 5.0f + i * 2.4f + seed * 6.0f;
        Sprite e;
        e.shape = FX_SPARK;
        e.pos = base + Vec3(std::sin(turn) * width * 0.6f * phase, height * 0.55f + phase * height * 1.5f, std::cos(turn * 0.8f) * width * 0.6f * phase);
        e.axis = Vec3(std::cos(turn) * 0.3f, 1.0f, 0);
        e.width = 0.09f * (1.0f - phase * 0.5f);
        e.height = 0.028f;
        e.color = {4.4f, 1.8f, 0.35f};
        e.alpha = (1.0f - phase) * strength;
        r.sprite(e);
    }
    for (int i = 0; smoke && i < 3; i++) {
        const float phase = frac01(time * 0.28f + i / 3.0f + seed);
        Sprite m;
        m.shape = FX_PUFF;
        m.pos = base + Vec3(std::sin(phase * 3.0f + i + seed * 9.0f) * width * 0.5f * phase + phase * 0.35f, height * 1.05f + phase * height * 1.7f, 0);
        m.width = m.height = width * (0.55f + 1.1f * phase);
        m.color = {0.055f, 0.046f, 0.045f};
        m.alpha = 0.5f * strength * saturate(phase * 5.0f) * (1.0f - phase);
        m.seed = scramble(seed + i * 7.0f);
        m.age = phase * 0.6f;
        r.sprite(m);
    }
}

// La scia dell'arma nei colpi: la stessa lama (weaponSegment) campionata negli ultimi istanti.
void drawTrails(const Game& g, Renderer& r, float alpha) {
    for (size_t index = 0; index < g.actors.size(); index++) {
        const Actor& a = g.actors[index];
        if (!a.active || a.state != ST_ATTACK || a.attack < 0) continue;
        const KindDef& d = kindDef(a.kind);
        const Attack& k = d.attacks[a.attack];
        const bool cuts = k.type == AT_MELEE || k.type == AT_CHARGE || k.type == AT_SHOCK || k.type == AT_PLUNGE || k.type == AT_RIPOSTE ||
                          k.type == AT_LEAP;
        if (!cuts || k.damage <= 0) continue;
        const float end = k.windup + k.active;
        if (a.t < k.windup || a.t > end + 0.14f) continue;
        constexpr float kSpan = 0.10f;
        const float from = maxf(k.windup - 0.02f, a.t - kSpan), to = minf(a.t, end + 0.02f);
        if (to - from < 0.012f) continue;
        const float fade = 1.0f - saturate((a.t - end) / 0.14f);
        Vec3 color(1.9f, 1.55f, 1.1f);
        if (index == 0) color = k.type == AT_RIPOSTE || a.attack == PA_CHARGED ? Vec3(3.4f, 2.1f, 0.55f) : Vec3(0.75f, 1.8f, 3.1f);
        else if (k.flags & AF_UNPARRYABLE) color = {3.6f, 0.28f, 0.14f};
        Actor at = a;
        at.pos = lerp3(a.prevPos, a.pos, alpha);
        constexpr int kSteps = 20;
        Vec3 base, tip, prevBase, prevTip;
        float prevU = 0;
        for (int i = 0; i <= kSteps; i++) {
            const float t = lerpf(from, to, i / (float)kSteps);
            weaponSegment(at, t, g.time, base, tip);
            const Vec3 blade = tip - base, inner = base + blade * 0.15f, outer = tip + blade * 0.12f;
            const float u = saturate(1.0f - (a.t - t) / kSpan);
            if (i > 0) {
                const Vec3 quad[4] = {prevBase, inner, prevTip, outer};
                r.ribbon(quad, prevU, u, color, fade, FX_TRAIL, (float)(index % 7));
            }
            prevBase = inner;
            prevTip = outer;
            prevU = u;
        }
    }
}

// Le lucciole stanno sui prati e lungo le rive: posti fissi, un lento girovagare e il lampeggio. Non seguono nessuno.
void drawFireflies(const Game& g, Renderer& r, const Vec3& focus) {
    if (g.dawn > 0.35f || g.memory == MEM_SPIRES || g.memory == MEM_MARKET) return;
    struct Home {
        Vec3 at;
        float a, b, c;
    };
    static std::vector<Home> homes;
    static const World* built = nullptr;
    const World& w = g.world;
    if (built != &w) {
        built = &w;
        homes.clear();
        Rng rng(5150);   // a parte: la citta resta com'e
        auto add = [&](const Vec3& at) { homes.push_back({at, rng.range(0, TAU), rng.range(0, TAU), rng.range(0, TAU)}); };
        for (const MapPoly& m : w.map.green)
            for (float x = m.lo.x; x < m.hi.x; x += 2.8f)
                for (float z = m.lo.z; z < m.hi.z; z += 2.8f) {
                    const P2 p(x + rng.range(-1.3f, 1.3f), z + rng.range(-1.3f, 1.3f));
                    if (!m.contains(p) || w.map.buildingAt(p) >= 0 || w.map.inWater(p)) continue;
                    add({p.x, w.ground(p.x, p.z) + rng.range(0.25f, 1.9f), p.z});
                }
        for (const MapPoly& m : w.map.water)
            for (size_t i = 0; i < m.ring.size(); i++) {
                const P2 a = m.ring[i], b = m.ring[(i + 1) % m.ring.size()];
                const float len = len2(b - a);
                if (len < 0.5f) continue;
                const P2 along = (b - a) * (1.0f / len);
                P2 n(-along.z, along.x);
                if (!w.map.inWater(a + along * (len * 0.5f) + n * 1.5f)) n = n * -1.0f;
                for (float s = rng.range(0, 3.0f); s < len; s += rng.range(2.2f, 4.8f)) {
                    const P2 p = a + along * s + n * rng.range(0.4f, 3.0f);
                    add({p.x, kRiverLevel + rng.range(0.25f, 1.5f), p.z});
                }
            }
    }
    const float t = g.time;
    int lamps = 0;
    for (const Home& h : homes) {
        const float dx = h.at.x - focus.x, dz = h.at.z - focus.z, d2 = dx * dx + dz * dz;
        if (d2 > 55.0f * 55.0f) continue;
        const float wave = std::sin(t * (0.9f + 0.5f * std::sin(h.b)) + h.a * 3.0f);
        const float blink = saturate(wave * 1.5f + 0.35f);
        if (blink < 0.03f) continue;
        const Vec3 p = h.at + Vec3(std::sin(t * 0.43f + h.a) * 0.8f + std::sin(t * 1.1f + h.c) * 0.25f, std::sin(t * 0.8f + h.b) * 0.32f,
                                   std::cos(t * 0.37f + h.c) * 0.8f + std::cos(t * 0.93f + h.a) * 0.25f);
        Sprite s;
        s.shape = FX_FIREFLY;
        s.pos = p;
        s.width = s.height = 0.40f;
        s.color = {1.7f, 3.3f, 0.45f};
        s.alpha = blink * saturate((55.0f - std::sqrt(d2)) / 12.0f);
        r.sprite(s);
        if (lamps < 4 && d2 < 9.0f * 9.0f && p.y > -0.5f) {   // le piu vicine rischiarano l'erba
            r.light(p, Vec3(0.30f, 0.55f, 0.08f) * blink, 1.8f);
            lamps++;
        }
    }
}

// I lumi delle rive sull'acqua: trattini che tremano nel punto dove si specchia ognuno.
void drawReflections(const Game& g, Renderer& r, const Camera& cam) {
    if (g.memory == MEM_SPIRES || g.memory == MEM_MARKET) return;
    const World& w = g.world;
    static std::vector<uint32_t> near_;
    static const World* built = nullptr;
    static size_t lamps = 0;
    if (built != &w || lamps != w.lights.size()) {
        built = &w;
        lamps = w.lights.size();
        near_.clear();
        for (size_t i = 0; i < w.lights.size(); i++) {
            const Vec3 p = w.lights[i].pos;
            bool river = false;
            for (int k = 0; k < 16 && !river; k++)
                for (float s = 2.0f; s <= 34.0f && !river; s += 4.0f) river = w.map.inWater(P2(p + yawDir(k * TAU / 16) * s));
            if (river) near_.push_back((uint32_t)i);
        }
    }
    const float height = cam.eye.y - kRiverLevel;
    if (height < 0.4f) return;
    auto mirror = [&](const Vec3& lamp, const Vec3& colour, float seed, float power) {
        const float up = lamp.y - kRiverLevel;
        if (up < 0.2f) return;
        const float k = height / (height + up);   // dove il raggio verso l'immagine specchiata buca l'acqua
        const Vec3 hit(cam.eye.x + (lamp.x - cam.eye.x) * k, kRiverLevel, cam.eye.z + (lamp.z - cam.eye.z) * k);
        const float d = length(hit - cam.eye);
        if (d > 230.0f || !w.map.inWater(P2(hit))) return;
        const float tall = clampf(up * 0.55f + d * 0.035f, 0.9f, 7.0f), wide = 0.35f + d * 0.006f;
        // Portato verso la camera fino a stare tutto sopra l'acqua: a ritagliarlo sull'Arno pensa lo shader.
        const float pull = 0.95f * height / (height + tall * 0.5f);
        Sprite s;
        s.shape = FX_REFLECT;
        s.pos = cam.eye + (hit - cam.eye) * pull;
        s.width = wide * pull;
        s.height = tall * pull;
        s.color = colour * (2.3f / maxf(maxf(colour.x, colour.y), colour.z));
        s.alpha = power * saturate((230.0f - d) / 80.0f);
        s.additive = true;
        s.seed = seed;
        s.extra = kRiverLevel;
        r.sprite(s);
    };
    for (uint32_t i : near_) {
        const StaticLight& l = w.lights[i];
        mirror(l.pos, l.color, scramble((float)i), l.flame > 0 ? 0.95f : 0.8f);
    }
    for (size_t i = 0; !g.memory && i < w.lanterns.size(); i++)
        if (g.lanternMask & (1u << i)) mirror(w.lanterns[i].pos + Vec3(0, 1.58f, 0), {1.0f, 0.68f, 0.28f}, scramble(i + 91.0f), 0.85f);
}
