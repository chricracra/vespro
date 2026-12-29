// Gli effetti dei combattimenti: scintille, lampi, gocce, polvere. Solo estetica: usano fxRng e non toccano il gioco.
#include "game.h"
#include "../render/fx.h"

namespace {
constexpr size_t kFxCap = 3500;

Vec3 scatter(Rng& rng) {
    const float a = rng.range(0, TAU), u = rng.range(-1.0f, 1.0f), r = std::sqrt(maxf(0.0f, 1.0f - u * u));
    return Vec3(std::cos(a) * r, u, std::sin(a) * r);
}

Particle blank(const Vec3& pos, const Vec3& color, float size, float life, int shape) {
    Particle p;
    p.pos = pos;
    p.vel = Vec3();
    p.life = p.maxLife = life;
    p.size = size;
    p.gravity = 0;
    p.drag = 0;
    p.color = color;
    p.alpha = 1.0f;
    p.additive = false;
    p.shape = shape;
    return p;
}

void launch(std::vector<Particle>& out, Rng& rng, const Vec3& at, const Vec3& dir, float spread, int count, float speed,
            const Vec3& color, float width, float life, int shape, float gravity, float drag, float stretch, bool bounce) {
    const Vec3 way = length(dir) > 1e-4f ? normalize(dir) : Vec3(0, 1, 0);
    for (int i = 0; i < count && out.size() < kFxCap; i++) {
        Particle p = blank(at, color, width * rng.range(0.7f, 1.3f), life * rng.range(0.6f, 1.25f), shape);
        p.vel = normalize(way + scatter(rng) * spread) * (speed * rng.range(0.45f, 1.25f));
        p.gravity = gravity;
        p.drag = drag;
        p.stretch = stretch;
        p.bounce = bounce;
        p.seed = rng.f();
        p.pull = 0.25f;
        out.push_back(p);
    }
}
}  // namespace

void Game::fxSparks(const Vec3& at, const Vec3& dir, float spread, int count, float speed, const Vec3& color, float width) {
    launch(particles, fxRng, at, dir, spread, count, speed, color, width, 0.34f, FX_SPARK, 13.0f, 2.4f, 0.055f, true);
}

void Game::fxDrops(const Vec3& at, const Vec3& dir, float spread, int count, float speed, const Vec3& color, float width) {
    launch(particles, fxRng, at, dir, spread, count, speed, color, width, 0.55f, FX_DROP, 15.0f, 1.6f, 0.032f, false);
}

void Game::fxFlash(const Vec3& at, const Vec3& color, float size, float life, float pull) {
    if (particles.size() >= kFxCap) return;
    Particle p = blank(at, color, size, life, FX_FLASH);
    p.rot = fxRng.range(0, TAU);
    p.seed = fxRng.f();
    p.pull = pull;
    particles.push_back(p);
}

void Game::fxSlash(const Vec3& at, const Vec3& dir, const Vec3& color, float len, float width, float life) {
    if (particles.size() >= kFxCap) return;
    Particle p = blank(at, color, width, life, FX_SPARK);
    p.axis = length(dir) > 1e-4f ? normalize(dir) : Vec3(1, 0, 0);
    p.length = len;
    p.pull = 0.75f;
    particles.push_back(p);
}

void Game::fxRing(const Vec3& at, const Vec3& color, float size, float life, float pull) {
    if (particles.size() >= kFxCap) return;
    Particle p = blank(at, color, size, life, FX_RING);
    p.pull = pull;
    particles.push_back(p);
}

void Game::fxDust(const Vec3& at, int count, float radius, float size, const Vec3& color) {
    for (int i = 0; i < count && particles.size() < kFxCap; i++) {
        const float a = TAU * (i + fxRng.f()) / count;
        const Vec3 out(std::cos(a), 0, std::sin(a));
        const Vec3 from = at + out * (radius * fxRng.range(0.2f, 0.7f)) + Vec3(0, fxRng.range(0.05f, 0.2f), 0);
        Particle p = blank(from, color * fxRng.range(0.85f, 1.15f), size * fxRng.range(0.7f, 1.2f), fxRng.range(0.45f, 0.85f), FX_PUFF);
        p.vel = out * (radius * fxRng.range(1.6f, 3.2f)) + Vec3(0, fxRng.range(0.2f, 0.9f), 0);
        p.drag = 3.6f;
        p.gravity = -0.3f;
        p.grow = size * 0.9f;
        p.rot = fxRng.range(0, TAU);
        p.seed = fxRng.f();
        particles.push_back(p);
    }
}

void Game::fxChips(const Vec3& at, const Vec3& dir, int count, const Vec3& color) {
    for (int i = 0; i < count && particles.size() < kFxCap; i++) {
        Particle p = blank(at, color * fxRng.range(0.8f, 1.2f), fxRng.range(0.05f, 0.11f), fxRng.range(0.5f, 0.95f), FX_CHIP);
        p.vel = normalize(normalize(dir) + scatter(fxRng) * 0.9f + Vec3(0, 0.6f, 0)) * fxRng.range(2.0f, 4.8f);
        p.gravity = 14.0f;
        p.drag = 0.6f;
        p.spin = fxRng.range(-18, 18);
        p.rot = fxRng.range(0, TAU);
        p.seed = fxRng.f();
        p.bounce = true;
        particles.push_back(p);
    }
}

// Un colpo andato a segno: lampo nel punto di contatto, il taglio nell'aria, scintille e sangue nel verso della lama.
void Game::fxHit(const Vec3& at, const Vec3& dir, bool heavy) {
    const Vec3 way = normalize(dir + Vec3(0, 0.15f, 0));
    fxFlash(at, {4.2f, 2.8f, 1.0f}, heavy ? 1.30f : 0.95f, heavy ? 0.16f : 0.12f, 0.75f);
    fxSlash(at, way, {4.6f, 4.0f, 3.0f}, heavy ? 2.0f : 1.4f, heavy ? 0.12f : 0.085f, heavy ? 0.14f : 0.11f);
    fxSparks(at, way, 0.75f, heavy ? 22 : 12, heavy ? 9.5f : 7.5f, {4.2f, 2.1f, 0.55f}, 0.045f);
    fxDrops(at, way + Vec3(0, 0.35f, 0), 0.55f, heavy ? 24 : 13, heavy ? 6.0f : 4.8f, {0.20f, 0.004f, 0.008f}, heavy ? 0.065f : 0.052f);
    if (heavy) fxRing(at, {2.6f, 1.9f, 0.9f}, 1.3f, 0.18f, 0.6f);
}

// Metallo contro metallo (parate, guardie): solo luce, niente sangue.
void Game::fxClang(const Vec3& at, const Vec3& dir, float strength) {
    fxFlash(at, {4.0f, 3.1f, 1.5f}, 0.5f + 0.5f * strength, 0.10f + 0.06f * strength, 0.6f);
    fxSparks(at, dir + Vec3(0, 0.45f, 0), 1.0f, (int)(10 + 24 * strength), 6.0f + 4.0f * strength, {4.6f, 2.7f, 0.7f}, 0.038f);
}
