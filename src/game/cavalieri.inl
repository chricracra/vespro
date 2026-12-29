// I palazzi di Piazza dei Cavalieri (incluso in monuments.cpp): la Carovana con la facciata graffita a due
// toni, lo scalone a due rampe, i busti dei granduchi e il monumento a Cosimo I; l'Orologio con le due ali,
// il voltone, l'orologio fermo alle 21:17 e il campanile a vela.

const Vec3 kCavBuff(0.84f, 0.78f, 0.66f), kCavInk(0.27f, 0.25f, 0.23f), kCavTone(0.64f, 0.59f, 0.50f);
const Vec3 kCavStone(0.50f, 0.54f, 0.47f), kCavMarble(0.93f, 0.91f, 0.86f), kCavGrey(0.48f, 0.49f, 0.52f);
const Vec3 kCavRed(0.68f, 0.07f, 0.05f), kCavGlass(0.12f, 0.15f, 0.23f), kCavWarm(1.35f, 0.86f, 0.38f);
const Vec3 kCavWood(0.34f, 0.22f, 0.14f), kCavTile(0.88f, 0.66f, 0.52f), kCavGold(0.90f, 0.68f, 0.26f);

// Disegno piatto su un muro: u lungo il muro (da sinistra per chi guarda), y in alto, out quanto sporge.
struct Sketch {
    CityBuilder& b;
    const Face& f;

    void quad(float u0, float y0, float u1, float y1, float u2, float y2, float u3, float y3, const Vec3& c, float out,
              int mat = MAT_PLASTER) const {
        b.quad(f.at(u0, y0, out), f.at(u1, y1, out), f.at(u2, y2, out), f.at(u3, y3, out), f.normal(), c, mat);
    }
    void rect(float u0, float y0, float u1, float y1, const Vec3& c, float out, int mat = MAT_PLASTER) const {
        if (u1 - u0 > 0.005f && y1 - y0 > 0.005f) quad(u0, y0, u1, y0, u1, y1, u0, y1, c, out, mat);
    }
    void line(float u0, float y0, float u1, float y1, float thick, const Vec3& c, float out) const {
        const float du = u1 - u0, dy = y1 - y0, l = std::sqrt(du * du + dy * dy);
        if (l < 0.001f) return;
        const float nu = -dy / l * thick * 0.5f, ny = du / l * thick * 0.5f;
        quad(u0 - nu, y0 - ny, u1 - nu, y1 - ny, u1 + nu, y1 + ny, u0 + nu, y0 + ny, c, out);
    }
    void oval(float u, float y, float rx, float ry, const Vec3& c, float out, int seg = 12, int mat = MAT_PLASTER) const {
        for (int k = 0; k < seg; k++) {
            const float a = TAU * k / seg, a1 = TAU * (k + 1) / seg;
            quad(u, y, u + std::cos(a) * rx, y + std::sin(a) * ry, u + std::cos(a1) * rx, y + std::sin(a1) * ry, u + std::cos(a1) * rx,
                 y + std::sin(a1) * ry, c, out, mat);
        }
    }
    void arc(float u, float y, float rx, float ry, float from, float to, float thick, const Vec3& c, float out, int seg = 10) const {
        for (int k = 0; k < seg; k++) {
            const float a = from + (to - from) * k / seg, a1 = from + (to - from) * (k + 1) / seg;
            line(u + std::cos(a) * rx, y + std::sin(a) * ry, u + std::cos(a1) * rx, y + std::sin(a1) * ry, thick, c, out);
        }
    }
    // Un ricciolo da grottesca: una spirale che si stringe.
    void curl(float u, float y, float r, float side, const Vec3& c, float out) const {
        float pu = u + side * r, py = y;
        for (int k = 1; k <= 16; k++) {
            const float a = TAU * 1.5f * k / 16, rr = r * (1.0f - 0.8f * k / 16);
            const float nu = u + side * std::cos(a) * rr, ny = y + std::sin(a) * rr;
            line(pu, py, nu, ny, 0.045f, c, out);
            pu = nu, py = ny;
        }
    }
    // Una fascia che si assottiglia da (u0,y0) a (u1,y1), col contorno: braccia, penne, drappi.
    void limb(float u0, float y0, float u1, float y1, float w0, float w1, const Vec3& fill, const Vec3& ink, float out) const {
        const float du = u1 - u0, dy = y1 - y0, l = std::sqrt(du * du + dy * dy);
        if (l < 0.001f) return;
        const float nu = -dy / l * 0.5f, ny = du / l * 0.5f;
        quad(u0 - nu * w0, y0 - ny * w0, u1 - nu * w1, y1 - ny * w1, u1 + nu * w1, y1 + ny * w1, u0 + nu * w0, y0 + ny * w0, fill, out);
        for (float s : {-1.0f, 1.0f}) line(u0 + nu * w0 * s, y0 + ny * w0 * s, u1 + nu * w1 * s, y1 + ny * w1 * s, 0.028f, ink, out + 0.002f);
    }
    // Testa di tre quarti: capelli, viso chiaro, occhi.
    void head(float u, float y, float r, const Vec3& skin, const Vec3& ink, float out) const {
        oval(u, y + r * 0.22f, r * 1.22f, r * 1.22f, ink * 1.5f, out, 12);
        oval(u, y, r * 0.86f, r * 1.05f, skin, out + 0.003f, 12);
        arc(u, y, r * 0.86f, r * 1.05f, PI, TAU, 0.028f, ink, out + 0.005f, 7);
        for (float s : {-0.32f, 0.32f}) oval(u + s * r, y + r * 0.10f, r * 0.11f, r * 0.09f, ink, out + 0.006f, 6);
        line(u - r * 0.20f, y - r * 0.48f, u + r * 0.20f, y - r * 0.48f, 0.022f, ink, out + 0.006f);
    }
    // Figura in piedi con la veste a pieghe, il mantello mosso e un attributo che cambia con 'kind'.
    void figure(float u, float y, float h, int kind, const Vec3& fill, const Vec3& ink, float out) const {
        const float s = h / 2.2f, side = (kind & 1) ? 1.0f : -1.0f, sway = side * 0.07f * s;
        const float hem = y + 0.05f * s, knee = y + 0.55f * s, hip = y + 0.98f * s, waist = y + 1.24f * s, sh = y + 1.68f * s;
        // Il mantello che svolazza dietro.
        limb(u - side * 0.14f * s, sh - 0.04f * s, u - side * 0.52f * s, waist + 0.12f * s, 0.20f * s, 0.26f * s, fill * 0.80f, ink, out);
        limb(u - side * 0.52f * s, waist + 0.12f * s, u - side * 0.44f * s, knee + 0.05f * s, 0.26f * s, 0.05f * s, fill * 0.80f, ink, out + 0.001f);
        const float ys[5] = {sh, waist, hip, knee, hem};
        const float cu[5] = {0, sway, sway, sway * 0.4f, 0};
        const float hw[5] = {0.25f * s, 0.16f * s, 0.26f * s, 0.23f * s, 0.34f * s};
        for (int k = 0; k < 4; k++) {
            const float a = u + cu[k], c = u + cu[k + 1];
            quad(c - hw[k + 1], ys[k + 1], c, ys[k + 1], a, ys[k], a - hw[k], ys[k], fill, out + 0.006f);
            quad(c, ys[k + 1], c + hw[k + 1], ys[k + 1], a + hw[k], ys[k], a, ys[k], fill * 0.82f, out + 0.006f);
            for (float e : {-1.0f, 1.0f}) line(c + e * hw[k + 1], ys[k + 1], a + e * hw[k], ys[k], 0.035f, ink, out + 0.009f);
        }
        line(u - hw[4], hem, u + hw[4], hem, 0.035f, ink, out + 0.009f);
        for (float e : {-0.20f, -0.07f, 0.09f, 0.21f}) {   // le pieghe che scendono dalla vita
            line(u + sway + e * 0.35f * s, waist - 0.06f * s, u + sway * 0.4f + e * 0.9f * s, knee, 0.022f, ink, out + 0.01f);
            line(u + sway * 0.4f + e * 0.9f * s, knee, u + e * 1.35f * s, hem + 0.03f * s, 0.022f, ink, out + 0.01f);
        }
        arc(u + sway, hip + 0.10f * s, 0.21f * s, 0.22f * s, PI + 0.25f, TAU - 0.25f, 0.028f, ink, out + 0.011f, 7);
        line(u - 0.20f * s, sh - 0.08f * s, u + sway + 0.14f * s, waist + 0.02f * s, 0.055f * s, ink, out + 0.011f);
        for (float e : {-0.16f, 0.16f}) oval(u + e * s, y + 0.02f * s, 0.10f * s, 0.045f * s, ink, out + 0.012f, 8);
        // Le braccia: una alzata con l'attributo, l'altra raccolta sul fianco.
        const float eu = u + side * 0.42f * s, ey = waist + 0.14f * s, hu = u + side * 0.46f * s, hy = sh - 0.02f * s;
        limb(u + side * 0.21f * s, sh - 0.07f * s, eu, ey, 0.13f * s, 0.10f * s, fill, ink, out + 0.013f);
        limb(eu, ey, hu, hy, 0.10f * s, 0.065f * s, fill * 1.05f, ink, out + 0.016f);
        limb(u - side * 0.21f * s, sh - 0.07f * s, u - side * 0.32f * s, waist + 0.04f * s, 0.13f * s, 0.09f * s, fill * 0.9f, ink, out + 0.013f);
        limb(u - side * 0.32f * s, waist + 0.04f * s, u - side * 0.08f * s, waist - 0.02f * s, 0.09f * s, 0.06f * s, fill, ink, out + 0.016f);
        switch (kind % 4) {
        case 0: line(hu + side * 0.02f * s, hem, hu, y + h * 1.02f, 0.035f, ink, out + 0.019f);
            limb(hu, y + h * 1.0f, hu, y + h * 1.12f, 0.09f * s, 0.005f, fill, ink, out + 0.02f); break;
        case 1: oval(hu + side * 0.06f * s, waist + 0.10f * s, 0.21f * s, 0.30f * s, fill * 0.9f, out + 0.019f, 14);
            arc(hu + side * 0.06f * s, waist + 0.10f * s, 0.21f * s, 0.30f * s, 0, TAU, 0.035f, ink, out + 0.022f, 14);
            arc(hu + side * 0.06f * s, waist + 0.10f * s, 0.10f * s, 0.15f * s, 0, TAU, 0.022f, ink, out + 0.023f, 10); break;
        case 2: for (int k = 0; k < 5; k++)   // un ramo di palma
                for (float e : {-1.0f, 1.0f})
                    limb(hu + e * 0.01f, hy + 0.10f * s * k, hu + e * 0.17f * s, hy + 0.10f * s * k + 0.15f * s, 0.05f * s, 0.004f, fill, ink, out + 0.019f);
            line(hu, hy - 0.1f * s, hu, hy + 0.62f * s, 0.028f, ink, out + 0.022f); break;
        default: curl(hu + side * 0.04f * s, hy + 0.14f * s, 0.15f * s, side, ink, out + 0.019f); break;
        }
        rect(u - 0.055f * s, sh - 0.02f * s, u + 0.055f * s, sh + 0.11f * s, fill, out + 0.012f);
        head(u + side * 0.02f * s, sh + 0.24f * s, 0.14f * s, fill * 1.12f, ink, out + 0.014f);
    }
    // Mezza figura alata: il busto finisce in un ricciolo, le ali sono ventagli di penne piene.
    void winged(float u, float y, float s, const Vec3& ink, float out) const {
        const Vec3 pale = kCavBuff * 1.04f;
        for (float side : {-1.0f, 1.0f})
            for (int k = 0; k < 5; k++) {
                const float a = 0.80f - 0.27f * k, len = (0.74f - 0.07f * k) * s;
                const float bu = u + side * 0.09f * s, by = y + (0.34f - 0.035f * k) * s;
                limb(bu, by, bu + side * std::cos(a) * len, by + std::sin(a) * len, 0.13f * s, 0.025f * s, k & 1 ? kCavTone : pale, ink,
                     out + 0.001f * k);
            }
        quad(u - 0.06f * s, y + 0.02f * s, u + 0.06f * s, y + 0.02f * s, u + 0.17f * s, y + 0.38f * s, u - 0.17f * s, y + 0.38f * s, pale, out + 0.008f);
        for (float side : {-1.0f, 1.0f}) {
            line(u + side * 0.06f * s, y + 0.02f * s, u + side * 0.17f * s, y + 0.38f * s, 0.03f, ink, out + 0.01f);
            curl(u + side * 0.13f * s, y, 0.12f * s, side, ink, out + 0.012f);
        }
        head(u, y + 0.53f * s, 0.11f * s, pale, ink, out + 0.012f);
    }    // Il segno zodiacale dentro il suo cartiglio.
    void zodiac(float u, float y, int sign, const Vec3& c, float out) const {
        const float t = 0.055f;
        switch (sign) {
        case 0: curl(u - 0.16f, y + 0.12f, 0.16f, -1, c, out); curl(u + 0.16f, y + 0.12f, 0.16f, 1, c, out); line(u, y - 0.30f, u, y + 0.10f, t, c, out); break;
        case 1: arc(u - 0.10f, y - 0.05f, 0.13f, 0.13f, 0, TAU, t, c, out); arc(u + 0.10f, y + 0.08f, 0.14f, 0.24f, PI, -0.6f, t, c, out); break;
        case 2: arc(u, y - 0.10f, 0.17f, 0.17f, 0, TAU, t, c, out); arc(u, y + 0.24f, 0.24f, 0.17f, PI, TAU, t, c, out); break;
        case 3: for (float s : {-0.10f, 0.10f}) line(u + s, y - 0.24f, u + s, y + 0.24f, t, c, out);
            line(u - 0.22f, y + 0.27f, u + 0.22f, y + 0.27f, t, c, out); line(u - 0.22f, y - 0.27f, u + 0.22f, y - 0.27f, t, c, out); break;
        case 4: line(u - 0.26f, y - 0.20f, u + 0.26f, y - 0.20f, t, c, out); line(u - 0.26f, y - 0.04f, u - 0.11f, y - 0.04f, t, c, out);
            line(u + 0.11f, y - 0.04f, u + 0.26f, y - 0.04f, t, c, out); arc(u, y + 0.04f, 0.14f, 0.18f, -0.6f, PI + 0.6f, t, c, out); break;
        case 5: line(u - 0.22f, y - 0.24f, u + 0.22f, y + 0.24f, t, c, out); line(u + 0.22f, y + 0.24f, u + 0.02f, y + 0.22f, t, c, out);
            line(u + 0.22f, y + 0.24f, u + 0.20f, y + 0.04f, t, c, out); line(u - 0.16f, y + 0.04f, u + 0.02f, y - 0.16f, t, c, out); break;
        case 6: arc(u - 0.30f, y, 0.19f, 0.28f, -1.2f, 1.2f, t, c, out); arc(u + 0.30f, y, 0.19f, 0.28f, PI - 1.2f, PI + 1.2f, t, c, out);
            line(u - 0.22f, y, u + 0.22f, y, t, c, out); break;
        default: for (int k = 0; k < 3; k++) { line(u - 0.24f + 0.17f * k, y - 0.16f, u - 0.24f + 0.17f * k, y + 0.20f, t, c, out);
                arc(u - 0.155f + 0.17f * k, y + 0.14f, 0.085f, 0.09f, 0, PI, t, c, out, 5); }
            line(u + 0.10f, y - 0.16f, u + 0.27f, y - 0.24f, t, c, out); break;
        }
    }
};

// Il muro di un lato qualunque: finestre a griglia, fasce e gronda.
void cavWindow(CityBuilder& b, const Face& f, float u, float y0, float y1, float wide, bool lit, bool grille = false) {
    const Sketch s{b, f};
    const float h = y1 - y0, yaw = f.yaw();
    const Vec3 tint = lit ? kCavWarm * (0.6f + 0.25f * std::fmod(u * 0.731f + y0, 1.0f)) : kCavGlass;
    const float seed = std::fmod(std::fabs(f.at(u, y0).x * 0.7137f + f.at(u, y0).z * 0.3719f + y0 * 0.1931f), 1.0f);
    b.pane(f.at(u - wide * 0.5f, y0, 0.025f), f.at(u + wide * 0.5f, y0, 0.025f), f.at(u + wide * 0.5f, y1, 0.025f),
           f.at(u - wide * 0.5f, y1, 0.025f), f.normal(), tint, false, seed, LOD_ALL, lit ? L_WINDOW : L_SOLID);
    for (float side : {-1.0f, 1.0f})
        b.block(f.at(u + side * (wide * 0.5f + 0.09f), y0 + h * 0.5f, 0.06f), {0.18f, h, 0.14f}, kCavStone, MAT_MARBLE, yaw, 0.02f);
    b.block(f.at(u, y1 + 0.10f, 0.07f), {wide + 0.50f, 0.20f, 0.18f}, kCavStone, MAT_MARBLE, yaw, 0.02f);
    b.block(f.at(u, y1 + 0.33f, 0.11f), {wide + 0.70f, 0.09f, 0.26f}, kCavStone * 1.12f, MAT_MARBLE, yaw, 0.02f);
    b.block(f.at(u, y0 - 0.09f, 0.09f), {wide + 0.50f, 0.15f, 0.24f}, kCavStone * 1.12f, MAT_MARBLE, yaw, 0.02f);
    s.rect(u - 0.035f, y0, u + 0.035f, y1, kCavWood, 0.04f, MAT_WOOD);
    s.rect(u - wide * 0.5f, y0 + h * 0.64f, u + wide * 0.5f, y0 + h * 0.64f + 0.06f, kCavWood, 0.042f, MAT_WOOD);
    if (grille) {
        for (float x = -wide * 0.5f + 0.18f; x < wide * 0.5f - 0.05f; x += 0.21f)
            b.block(f.at(u + x, y0 + h * 0.5f, 0.11f), {0.035f, h, 0.035f}, {0.10f, 0.09f, 0.09f}, MAT_METAL, yaw, 0.008f);
        for (float t : {0.25f, 0.75f})
            b.block(f.at(u, y0 + h * t, 0.12f), {wide, 0.04f, 0.035f}, {0.10f, 0.09f, 0.09f}, MAT_METAL, yaw, 0.008f);
    }
}

bool cavLit(float u, float y) { return std::fmod(std::fabs(std::sin(u * 12.9898f + y * 4.1414f)) * 43758.5f, 1.0f) < 0.16f; }

void cavSideWall(CityBuilder& b, const Face& f, float H, const std::vector<std::pair<float, float>>& rows, const Vec3& tint) {
    panel(b, f, 0, f.len, -0.1f, H, b.shade(tint, 0.03f), MAT_PLASTER);
    const int n = (int)((f.len - 0.8f) / 3.4f);
    for (int i = 0; i < n; i++) {
        const float u = (i + 0.5f) * f.len / n;
        for (const auto& row : rows) cavWindow(b, f, u, row.first, row.second, 1.1f, cavLit(u + f.a.x, row.first), row.first < 2.0f);
    }
    b.block(f.at(f.len * 0.5f, 4.25f, 0.05f), {f.len + 0.1f, 0.18f, 0.18f}, kCavStone, MAT_MARBLE, f.yaw(), 0.03f);
    b.block(f.at(f.len * 0.5f, H - 0.08f, 0.18f), {f.len + 0.4f, 0.22f, 0.55f}, kCavWood, MAT_WOOD, f.yaw(), 0.03f);
    b.block(f.at(f.len * 0.5f, H + 0.06f, 0.20f), {f.len + 0.5f, 0.10f, 0.66f}, kCavTile, MAT_ROOF, f.yaw(), 0.02f);
}

// La gronda che sporge sulle mensole e la falda dietro, con le testate chiuse.
void cavEave(CityBuilder& b, const Face& f, float H, float rise, float depth, const Vec3& gableTint) {
    for (float u = 0.35f; u < f.len - 0.2f; u += 0.92f) {
        b.block(f.at(u, H - 0.20f, 0.42f), {0.17f, 0.28f, 0.85f}, kCavWood, MAT_WOOD, f.yaw(), 0.04f);
        b.block(f.at(u, H - 0.50f, 0.18f), {0.17f, 0.36f, 0.34f}, kCavWood * 0.85f, MAT_WOOD, f.yaw(), 0.08f);
    }
    b.block(f.at(f.len * 0.5f, H, 0.48f), {f.len + 0.9f, 0.13f, 1.22f}, kCavWood * 1.15f, MAT_WOOD, f.yaw(), 0.02f);
    const Vec3 up = normalize(f.normal() * rise + Vec3(0, depth + 1.15f, 0));
    b.quad(f.at(-0.5f, H + 0.09f, 1.15f), f.at(f.len + 0.5f, H + 0.09f, 1.15f), f.at(f.len + 0.5f, H + rise, -depth),
           f.at(-0.5f, H + rise, -depth), up, kCavTile, MAT_ROOF);
    for (float u : {0.0f, f.len}) {
        const Vec3 side = f.along() * (u > 0 ? 1.0f : -1.0f);
        b.quad(f.at(u, H, 1.0f), f.at(u, H, -depth), f.at(u, H + rise, -depth), f.at(u, H + rise, -depth), side, gableTint, MAT_PLASTER);
    }
}

bool cavNear(const P2& p, const std::vector<P2>& list) {
    for (const P2& q : list)
        if (len2(p - q) < 0.6f) return true;
    return false;
}

// ---------------------------------------------------------------- Palazzo della Carovana

void cavBust(CityBuilder& b, const Face& f, float u, float y, int who) {
    const Sketch s{b, f};
    const float out = std::atan2(f.n.x, f.n.z), yaw = f.yaw();
    s.rect(u - 0.60f, y, u + 0.60f, y + 1.20f, {0.24f, 0.21f, 0.19f}, 0.03f);
    s.oval(u, y + 1.20f, 0.60f, 0.45f, {0.24f, 0.21f, 0.19f}, 0.032f, 16);
    for (float side : {-1.0f, 1.0f}) b.block(f.at(u + side * 0.68f, y + 0.62f, 0.09f), {0.15f, 1.24f, 0.2f}, kCavMarble, MAT_MARBLE, yaw, 0.03f);
    b.arch(f.at(u, y + 1.20f, 0.08f), f.along(), 0.62f, 0.48f, 0.16f, 0.22f, kCavMarble, kCavGrey, MAT_MARBLE, 11);
    b.block(f.at(u, y - 0.04f, 0.24f), {1.55f, 0.14f, 0.55f}, kCavMarble, MAT_MARBLE, yaw, 0.04f);
    b.block(f.at(u, y - 0.26f, 0.14f), {0.40f, 0.32f, 0.30f}, kCavMarble, MAT_MARBLE, yaw, 0.12f);
    const Vec3 m = kCavMarble * 1.04f;
    b.block(f.at(u, y + 0.12f, 0.26f), {0.34f, 0.20f, 0.28f}, m, MAT_MARBLE, yaw, 0.05f);
    b.put(MESH_SPHERE, f.at(u, y + 0.40f, 0.24f), {0.84f, 0.56f, 0.40f}, m, MAT_MARBLE, out);
    b.put(MESH_CYL, f.at(u, y + 0.68f, 0.26f), {0.20f, 0.22f, 0.20f}, m, MAT_MARBLE);
    b.put(MESH_SPHERE, f.at(u, y + 0.93f, 0.28f), {0.36f, 0.46f, 0.38f}, m, MAT_MARBLE, out);
    b.put(MESH_SPHERE, f.at(u, y + 1.03f, 0.22f), {0.42f, 0.34f, 0.38f}, m * 0.9f, MAT_MARBLE, out);
    b.block(f.at(u, y + 0.90f, 0.47f), {0.07f, 0.13f, 0.09f}, m, MAT_MARBLE, yaw, 0.02f);
    b.block(f.at(u, y + 0.98f, 0.45f), {0.24f, 0.05f, 0.05f}, m * 0.86f, MAT_MARBLE, yaw, 0.01f);
    if (who % 3 != 0) b.put(MESH_SPHERE, f.at(u, y + 0.76f, 0.40f), {0.26f, who % 3 == 1 ? 0.30f : 0.18f, 0.18f}, m * 0.88f, MAT_MARBLE, out);
}

// La statua allegorica che affianca lo stemma: 0 la Religione (con la croce), 1 la Giustizia (con la bilancia).
void cavAllegory(CityBuilder& b, const Face& f, float u, float y, int which) {
    const float yaw = f.yaw();
    b.block(f.at(u, y - 0.08f, 0.22f), {0.85f, 0.16f, 0.50f}, kCavMarble, MAT_MARBLE, yaw, 0.04f);
    b.revolve(f.at(u, y, 0.22f), {{0.0f, 0.0f}, {0.33f, 0.02f}, {0.27f, 0.42f}, {0.18f, 0.92f}, {0.26f, 1.18f}, {0.11f, 1.36f}, {0.07f, 1.46f}, {0.0f, 1.47f}},
              10, kCavMarble, MAT_MARBLE);
    b.put(MESH_SPHERE, f.at(u, y + 1.62f, 0.24f), {0.25f, 0.30f, 0.26f}, kCavMarble, MAT_MARBLE);
    const float side = which ? 1.0f : -1.0f;
    b.block(f.at(u + side * 0.30f, y + 1.10f, 0.36f), {0.34f, 0.09f, 0.10f}, kCavMarble, MAT_MARBLE, yaw, 0.03f, 0, side * 0.5f);
    if (which == 0) {
        b.block(f.at(u + side * 0.46f, y + 1.35f, 0.38f), {0.07f, 0.95f, 0.07f}, kCavGold, MAT_GOLD, yaw, 0.01f);
        b.block(f.at(u + side * 0.46f, y + 1.62f, 0.38f), {0.42f, 0.07f, 0.07f}, kCavGold, MAT_GOLD, yaw, 0.01f);
    } else {
        b.block(f.at(u + side * 0.48f, y + 1.42f, 0.38f), {0.56f, 0.045f, 0.05f}, kCavGold, MAT_GOLD, yaw, 0.01f);
        for (float p : {-0.25f, 0.25f}) {
            b.block(f.at(u + side * 0.48f + p, y + 1.28f, 0.38f), {0.018f, 0.28f, 0.018f}, kCavGold, MAT_GOLD, yaw, 0.004f);
            b.put(MESH_CYL, f.at(u + side * 0.48f + p, y + 1.13f, 0.38f), {0.22f, 0.04f, 0.22f}, kCavGold, MAT_GOLD);
        }
    }
}

// Lo stemma mediceo sopra la croce dell'Ordine, con la corona granducale.
void cavMedici(CityBuilder& b, const Face& f, float u, float y, float k) {
    const float out = std::atan2(f.n.x, f.n.z), yaw = f.yaw();
    for (int i = 0; i < 4; i++)
        b.block(f.at(u, y, 0.09f + 0.012f * i), {(i & 1 ? 2.2f : 2.6f) * k, 0.30f * k, 0.08f}, kCavRed, MAT_GLOSS, yaw, 0.02f, 0, PI * i / 4.0f);
    b.put(MESH_SPHERE, f.at(u, y, 0.20f), {1.35f * k, 1.70f * k, 0.34f}, kCavGold, MAT_GOLD, out);
    static const float ball[6][2] = {{0, 0.50f}, {-0.34f, 0.24f}, {0.34f, 0.24f}, {-0.30f, -0.18f}, {0.30f, -0.18f}, {0, -0.48f}};
    for (int i = 0; i < 6; i++)
        b.put(MESH_SPHERE, f.at(u + ball[i][0] * k, y + ball[i][1] * k, 0.38f), {0.30f * k, 0.30f * k, 0.18f},
              i == 0 ? Vec3(0.10f, 0.14f, 0.55f) : kCavRed, MAT_GLOSS, out);
    b.block(f.at(u, y + 1.10f * k, 0.22f), {1.05f * k, 0.22f * k, 0.30f}, kCavGold, MAT_GOLD, yaw, 0.05f);
    for (int i = -2; i <= 2; i++)
        b.block(f.at(u + i * 0.22f * k, y + 1.38f * k, 0.22f), {0.08f * k, (0.36f - 0.06f * std::abs(i)) * k, 0.1f}, kCavGold, MAT_GOLD, yaw, 0.02f, 0,
                -0.16f * i);
}

// Lo stemma dei Cavalieri: scudo bianco con la croce rossa, fra due teste di capricorno.
void cavKnights(CityBuilder& b, const Face& f, float u, float y) {
    const float out = std::atan2(f.n.x, f.n.z), yaw = f.yaw();
    b.put(MESH_SPHERE, f.at(u, y, 0.14f), {1.15f, 1.45f, 0.26f}, kCavGold, MAT_GOLD, out);
    b.put(MESH_SPHERE, f.at(u, y, 0.20f), {0.92f, 1.20f, 0.26f}, kCavMarble, MAT_MARBLE, out);
    for (int i = 0; i < 4; i++)
        b.block(f.at(u, y, 0.34f + 0.008f * i), {(i & 1 ? 0.56f : 0.80f), 0.14f, 0.05f}, kCavRed, MAT_GLOSS, yaw, 0.01f, 0, PI * i / 4.0f);
    b.block(f.at(u, y + 0.82f, 0.18f), {0.80f, 0.18f, 0.24f}, kCavGold, MAT_GOLD, yaw, 0.05f);
    const Sketch s{b, f};
    for (float side : {-1.0f, 1.0f}) {
        b.put(MESH_SPHERE, f.at(u + side * 0.82f, y + 0.15f, 0.18f), {0.34f, 0.42f, 0.30f}, kCavMarble, MAT_MARBLE, out);
        s.curl(u + side * 0.92f, y + 0.46f, 0.24f, side, kCavInk, 0.03f);
        s.curl(u + side * 0.88f, y - 0.52f, 0.30f, side, kCavInk, 0.03f);
    }
}

void cavStairs(CityBuilder& b, const Face& f) {
    const float uc = f.len * 0.5f, yaw = f.yaw();
    const Sketch s{b, f};   // il portone sotto il pianerottolo
    const Vec3 rail = kCavMarble * 1.02f;
    for (float side : {-1.0f, 1.0f}) {
        for (int k = 0; k < 21; k++) {
            const float u = uc + side * (3.2f + (20 - k) * 0.324f + 0.162f), h = (k + 1) * 0.2f;
            b.block(f.at(u, h * 0.5f - 0.03f, 1.40f), {0.33f, h - 0.04f, 2.62f}, kCavMarble * 0.93f, MAT_MARBLE, yaw, 0.008f);
            b.block(f.at(u, h - 0.03f, 1.42f), {0.345f, 0.065f, 2.68f}, kCavGrey * 1.15f, MAT_MARBLE, yaw, 0.01f);
            b.put(MESH_CYL, f.at(u, h + 0.46f, 2.62f), {0.12f, 0.92f, 0.12f}, rail, MAT_MARBLE);
            b.put(MESH_SPHERE, f.at(u, h + 0.30f, 2.62f), {0.19f, 0.30f, 0.19f}, rail, MAT_MARBLE);
        }
        // Il corrimano in pendenza e il pilastrino in fondo alla rampa, col suo lume.
        const float slope = std::atan2(4.2f, 6.8f);
        b.block(f.at(uc + side * 6.6f, 3.12f, 2.62f), {8.05f, 0.14f, 0.24f}, rail, MAT_MARBLE, yaw, 0.04f, 0, side > 0 ? -slope : slope);
        b.block(f.at(uc + side * 10.18f, 0.66f, 2.62f), {0.40f, 1.32f, 0.40f}, rail, MAT_MARBLE, yaw, 0.06f);
        b.put(MESH_SPHERE, f.at(uc + side * 10.18f, 1.48f, 2.62f), {0.34f, 0.34f, 0.34f}, rail, MAT_MARBLE);
        const float low = uc + side * 9.3f, high = uc + side * 3.35f;
        s.line(uc + side * 10.0f, 0.05f, high, 3.92f, 0.30f, kCavGrey * 1.25f, 2.775f);
        s.line(low, 0.42f, high, 0.42f, 0.07f, kCavGrey, 2.772f);
        s.line(low, 0.42f, high, 3.34f, 0.07f, kCavGrey, 2.772f);
        s.line(high, 0.42f, high, 3.34f, 0.07f, kCavGrey, 2.772f);
        s.oval(uc + side * 4.55f, 1.45f, 0.46f, 0.62f, kCavGrey * 1.2f, 2.773f, 18, MAT_MARBLE);
        s.oval(uc + side * 4.55f, 1.45f, 0.32f, 0.46f, kCavMarble, 2.776f, 18, MAT_MARBLE);
        s.rect(uc + side * 6.8f - 3.4f, -0.05f, uc + side * 6.8f + 3.4f, 0.22f, kCavGrey, 2.778f, MAT_MARBLE);
        b.block(f.at(uc + side * 3.22f, 4.78f, 2.68f), {0.34f, 1.16f, 0.34f}, rail, MAT_MARBLE, yaw, 0.05f);
        b.copy(MOD_BULB, f.at(uc + side * 3.22f, 5.50f, 2.68f), 0, {2.4f, 3.0f, 2.4f}, {1.0f, 0.62f, 0.25f}, 5.0f);
        b.light(f.at(uc + side * 3.22f, 5.6f, 3.0f), {1.7f, 1.05f, 0.45f}, 9.0f);
        // Sotto il pianerottolo, ai lati dell'arco.
        b.block(f.at(uc + side * 2.45f, 1.93f, 1.32f), {1.55f, 3.86f, 2.55f}, kCavMarble * 0.90f, MAT_MARBLE, yaw, 0.02f);
    }
    b.block(f.at(uc, 4.04f, 1.42f), {6.50f, 0.32f, 2.78f}, kCavMarble, MAT_MARBLE, yaw, 0.03f);
    b.arch(f.at(uc, 2.25f, 2.52f), f.along(), 1.62f, 1.50f, 0.26f, 0.34f, kCavMarble, kCavGrey, MAT_MARBLE, 13);
    s.rect(uc - 1.15f, -0.05f, uc + 1.15f, 2.55f, kCavWood, 0.04f, MAT_WOOD);
    s.oval(uc, 2.55f, 1.15f, 0.90f, kCavWood * 0.8f, 0.038f, 18, MAT_WOOD);
    for (float x : {-1.15f, 0.0f, 1.15f}) s.rect(uc + x - 0.03f, 0, uc + x + 0.03f, 2.55f, kCavInk, 0.045f);
    for (int k = -3; k < 3; k++) b.copy(MOD_BALUSTRADE, f.at(uc + k + 0.5f, 4.2f, 2.10f), std::atan2(f.n.x, f.n.z), {1, 1, 1});
    // Il medaglione con la croce al centro della balaustra.
    b.put(MESH_SPHERE, f.at(uc, 4.75f, 2.84f), {0.92f, 0.92f, 0.16f}, kCavMarble, MAT_MARBLE, std::atan2(f.n.x, f.n.z));
    for (int i = 0; i < 4; i++)
        b.block(f.at(uc, 4.75f, 2.93f + 0.006f * i), {(i & 1 ? 0.48f : 0.70f), 0.12f, 0.04f}, kCavRed, MAT_GLOSS, yaw, 0.01f, 0, PI * i / 4.0f);
    // L'ingombro: non ci si sale.
    const P2 p0 = f.a + f.dir * (uc - 10.4f), p3 = f.a + f.dir * (uc + 10.4f), p1 = p0 + f.n * 2.85f, p2 = p3 + f.n * 2.85f;
    b.solidLine(p0, p1, 4.2f);
    b.solidLine(p1, p2, 4.2f);
    b.solidLine(p2, p3, 4.2f);
}

// Il monumento a Cosimo I con la fontana del Gobbo. La statua e un personaggio di marmo (World::statues).
void cavCosimo(CityBuilder& b, const Face& f, float u, float out) {
    const Vec3 c = f.at(u, 0, out);
    const float yaw = f.yaw(), facing = std::atan2(f.n.x, f.n.z);
    const Vec3 m = kCavMarble, dim = kCavMarble * 0.86f;
    b.put(MESH_CYL, c + Vec3(0, 0.10f, 0), {3.0f, 0.24f, 3.0f}, kCavGrey * 1.2f, MAT_MARBLE);
    b.put(MESH_CYL, c + Vec3(0, 0.32f, 0), {2.4f, 0.22f, 2.4f}, kCavGrey * 1.35f, MAT_MARBLE);
    b.block(c + Vec3(0, 0.60f, 0), {1.60f, 0.36f, 1.60f}, m, MAT_MARBLE, yaw, 0.08f);
    b.block(c + Vec3(0, 1.72f, 0), {1.18f, 1.90f, 1.18f}, m, MAT_MARBLE, yaw, 0.05f);
    b.block(c + Vec3(0, 2.76f, 0), {1.56f, 0.22f, 1.56f}, m, MAT_MARBLE, yaw, 0.08f);
    b.block(c + Vec3(0, 2.98f, 0), {1.28f, 0.24f, 1.28f}, dim, MAT_MARBLE, yaw, 0.06f);
    // Le facce del piedistallo: l'iscrizione davanti e dietro, gli stemmi sui fianchi.
    const Vec3 n = f.normal(), r = f.along();
    for (float s : {1.0f, -1.0f}) {
        b.block(c + n * (0.60f * s) + Vec3(0, 1.75f, 0), {0.86f, 1.30f, 0.05f}, kCavGrey * 1.1f, MAT_MARBLE, yaw, 0.01f);
        for (int k = 0; k < 7; k++)
            b.block(c + n * (0.635f * s) + Vec3(0, 2.22f - 0.15f * k, 0), {(k == 0 || k == 6 ? 0.44f : 0.68f), 0.045f, 0.012f}, kCavGold,
                    MAT_GOLD, yaw, 0.004f);
        b.put(MESH_SPHERE, c + r * (0.61f * s) + Vec3(0, 1.85f, 0), {0.60f, 0.80f, 0.12f}, kCavGold, MAT_GOLD, yaw);
        for (float a : {0.0f, PI * 0.5f})
            b.block(c + r * (0.69f * s) + Vec3(0, 1.85f, 0), {0.04f, a == 0 ? 0.52f : 0.11f, a == 0 ? 0.11f : 0.40f}, kCavRed, MAT_GLOSS, yaw, 0.008f);
    }
    // Il delfino sotto il piede del granduca.
    const Vec3 d = c + n * 0.42f + r * -0.22f + Vec3(0, 3.22f, 0);
    b.put(MESH_SPHERE, d, {0.46f, 0.34f, 0.52f}, dim, MAT_MARBLE, facing);
    b.put(MESH_SPHERE, d + n * 0.30f + Vec3(0, -0.06f, 0), {0.22f, 0.18f, 0.34f}, dim, MAT_MARBLE, facing);
    for (int k = 1; k <= 4; k++)
        b.put(MESH_SPHERE, d + n * (-0.20f * k) + Vec3(0, 0.07f * k * k * 0.5f, 0), {0.36f - 0.06f * k, 0.26f - 0.04f * k, 0.34f}, dim,
              MAT_MARBLE, facing);
    b.block(d + n * -0.92f + Vec3(0, 0.62f, 0), {0.50f, 0.10f, 0.16f}, dim, MAT_MARBLE, yaw, 0.04f);
    // La fontana del Gobbo: la figura rattrappita che regge la vaschetta, e la vasca ai suoi piedi.
    const Vec3 g = c + n * 1.02f;
    b.revolve(g + Vec3(0, 0.44f, 0), {{0.0f, 0.0f}, {0.24f, 0.02f}, {0.18f, 0.22f}, {0.30f, 0.48f}, {0.16f, 0.68f}, {0.0f, 0.70f}}, 9, dim, MAT_MARBLE);
    b.put(MESH_SPHERE, g + n * 0.14f + Vec3(0, 1.20f, 0), {0.30f, 0.32f, 0.30f}, m, MAT_MARBLE);
    b.put(MESH_SPHERE, g + n * -0.12f + Vec3(0, 1.08f, 0), {0.46f, 0.36f, 0.34f}, dim, MAT_MARBLE, facing);
    for (float s : {-1.0f, 1.0f}) b.block(g + r * (0.26f * s) + n * 0.22f + Vec3(0, 0.98f, 0), {0.11f, 0.11f, 0.46f}, m, MAT_MARBLE, yaw, 0.04f);
    b.revolve(g + n * 0.44f + Vec3(0, 0.90f, 0), {{0.0f, 0.0f}, {0.14f, 0.02f}, {0.36f, 0.14f}, {0.39f, 0.17f}, {0.0f, 0.12f}}, 14, m, MAT_MARBLE);
    b.revolve(g + n * 0.40f, {{0.0f, 0.0f}, {0.40f, 0.02f}, {0.26f, 0.20f}, {0.70f, 0.44f}, {0.76f, 0.52f}, {0.64f, 0.54f}, {0.0f, 0.46f}}, 16, m, MAT_MARBLE);
    b.put(MESH_CYL, g + n * 0.40f + Vec3(0, 0.49f, 0), {1.22f, 0.02f, 1.22f}, {0.16f, 0.30f, 0.42f}, MAT_GLOSS);
    b.block(g + n * 0.44f + Vec3(0, 0.74f, 0), {0.025f, 0.44f, 0.025f}, {0.55f, 0.78f, 0.95f}, MAT_GLOSS, yaw, 0.004f);
    b.w.statues.push_back({c + Vec3(0, 3.10f, 0), facing, 1.32f});
    b.solidCircle(P2(c), 1.5f, 3.2f, true);
    b.solidCircle(P2(g + n * 0.45f), 0.8f, 1.0f, false);
    b.light(c + n * 2.6f + Vec3(0, 3.0f, 0), {1.4f, 1.1f, 0.7f}, 9.0f);
}

void carovana(CityBuilder& b, const MapBuilding& m) {
    b.place(m.center());
    const P2 left(-126.42f, 419.71f), middle(-111.46f, 401.16f), right(-100.51f, 379.76f);
    const Face f = face(left, right);
    const Sketch s{b, f};
    const float H = 20.2f, L = f.len, uc = L * 0.5f, bay = L / 13.0f, yaw = f.yaw();
    // Il fondo chiaro del graffito e le fasce fra i piani.
    panel(b, f, 0, L, -0.1f, H, kCavBuff, MAT_PLASTER);
    b.solidLine(left, right, H);
    for (float y : {4.22f, 9.42f, 15.95f}) {
        b.block(f.at(uc, y, 0.07f), {L + 0.1f, 0.18f, 0.20f}, kCavStone * 1.08f, MAT_MARBLE, yaw, 0.03f);
        s.rect(0, y + 0.17f, L, y + 0.21f, kCavInk, 0.012f);
        s.rect(0, y + 0.45f, L, y + 0.49f, kCavInk, 0.012f);
        for (float u = 0.2f; u < L - 0.1f; u += 0.30f) s.oval(u, y + 0.33f, 0.07f, 0.09f, kCavInk, 0.014f, 6);
    }
    s.rect(0, 19.00f, L, 19.05f, kCavInk, 0.012f);
    s.rect(0, 19.62f, L, 19.67f, kCavInk, 0.012f);

    for (int i = 0; i < 13; i++) {
        const float u = (i + 0.5f) * bay;
        const bool middleBay = i == 6;
        // Le finestre dei quattro piani (al centro il portale e il balcone).
        if (!middleBay) {
            cavWindow(b, f, u, 1.45f, 2.65f, 1.0f, cavLit(u, 1.0f), true);
            cavWindow(b, f, u, 5.20f, 7.75f, 1.35f, cavLit(u, 5.0f));
            cavWindow(b, f, u, 10.45f, 12.85f, 1.35f, cavLit(u, 10.0f));
            // Sotto le finestre del primo piano un busto alato; sotto quelle del secondo, ghirlande.
            s.winged(u, 4.66f, 0.50f, kCavInk, 0.014f);
            for (float side : {-1.0f, 1.0f}) {
                s.curl(u + side * 0.70f, 9.98f, 0.27f, side, kCavInk, 0.014f);
                s.curl(u + side * 1.12f, 8.62f, 0.34f, side, kCavInk, 0.014f);
                s.curl(u + side * 1.10f, 13.55f, 0.30f, side, kCavInk, 0.014f);
            }
            s.arc(u, 10.08f, 0.62f, 0.34f, PI, TAU, 0.07f, kCavInk, 0.016f);
            s.oval(u, 8.72f, 0.20f, 0.25f, kCavTone, 0.014f, 10);
            s.arc(u, 8.72f, 0.20f, 0.25f, 0, TAU, 0.045f, kCavInk, 0.018f);
        }
        cavWindow(b, f, u, 16.75f, 18.45f, 1.15f, cavLit(u, 16.0f));
        // Mascheroni del fregio sotto la gronda.
        s.oval(u, 19.34f, 0.17f, 0.20f, kCavTone, 0.014f, 10);
        s.arc(u, 19.34f, 0.17f, 0.20f, 0, TAU, 0.04f, kCavInk, 0.018f);
        for (float side : {-1.0f, 1.0f}) s.curl(u + side * 0.58f, 19.34f, 0.24f, side, kCavInk, 0.014f);
    }
    // Fra una finestra e l'altra, le figure.
    for (int i = 1; i < 13; i++) {
        const float u = i * bay, w = 0.82f;
        const bool nearDoor = i == 6 || i == 7;
        // Pianterreno: i segni zodiacali nei cartigli.
        if (i != 6 && i != 7) {
            const int sign = i < 6 ? i - 2 : i - 6;
            s.oval(u, 2.10f, 0.58f, 0.78f, kCavTone, 0.012f, 18);
            s.arc(u, 2.10f, 0.58f, 0.78f, 0, TAU, 0.08f, kCavInk, 0.018f, 18);
            s.arc(u, 2.10f, 0.45f, 0.63f, 0, TAU, 0.035f, kCavBuff, 0.02f, 18);
            for (float side : {-1.0f, 1.0f}) s.curl(u + side * 0.62f, 3.02f, 0.26f, side, kCavInk, 0.018f);
            s.zodiac(u, 2.10f, (sign + 8) % 8, kCavInk, 0.024f);
        }
        if (!nearDoor) {
            // Primo piano: le arti liberali in cornici ottagonali.
            const float y0 = 5.05f, y1 = 8.25f, cut = 0.32f;
            s.rect(u - w + 0.02f, y0 + cut, u + w - 0.02f, y1 - cut, kCavTone, 0.012f);
            s.quad(u - w + cut, y0, u + w - cut, y0, u + w, y0 + cut, u - w, y0 + cut, kCavTone, 0.012f);
            s.quad(u - w, y1 - cut, u + w, y1 - cut, u + w - cut, y1, u - w + cut, y1, kCavTone, 0.012f);
            const float ou[9] = {-w + cut, w - cut, w, w, w - cut, -w + cut, -w, -w, -w + cut};
            const float oy[9] = {y0, y0, y0 + cut, y1 - cut, y1, y1, y1 - cut, y0 + cut, y0};
            for (int k = 0; k < 8; k++) s.line(u + ou[k], oy[k], u + ou[k + 1], oy[k + 1], 0.085f, kCavInk, 0.018f);
            if (i % 2 == 0) s.winged(u, y0 + 1.55f, 1.05f, kCavInk, 0.016f);
            s.figure(u, y0 + 0.20f, 2.45f, i, kCavBuff, kCavInk, 0.024f);
        }
        // Secondo piano: le divinita sulle mezze figure alate.
        if (!nearDoor) {
            s.rect(u - 0.80f, 10.55f, u + 0.80f, 12.75f, kCavTone, 0.008f);
            s.oval(u, 12.75f, 0.80f, 0.55f, kCavTone, 0.008f, 20);
            s.arc(u, 12.75f, 0.80f, 0.55f, 0, PI, 0.075f, kCavInk, 0.012f);
            for (float side : {-1.0f, 1.0f}) s.line(u + side * 0.80f, 10.55f, u + side * 0.80f, 12.75f, 0.06f, kCavInk, 0.012f);
            s.winged(u, 9.95f, 0.95f, kCavInk, 0.014f);
            s.figure(u, 10.60f, 2.25f, i + 1, kCavBuff, kCavInk, 0.024f);
        }
        // Terzo piano: le virtu negli ovali.
        s.oval(u, 17.55f, 0.66f, 1.12f, kCavTone, 0.012f, 20);
        s.arc(u, 17.55f, 0.66f, 1.12f, 0, TAU, 0.09f, kCavInk, 0.018f, 20);
        s.figure(u, 16.74f, 1.62f, i + 2, kCavBuff, kCavInk, 0.02f);
        for (float side : {-1.0f, 1.0f}) s.curl(u + side * 0.50f, 18.66f, 0.20f, side, kCavInk, 0.02f);
    }
    // Il portale in cima allo scalone, il balcone e la portafinestra.
    s.rect(uc - 1.10f, 4.20f, uc + 1.10f, 7.35f, kCavWood, 0.04f, MAT_WOOD);
    s.oval(uc, 7.35f, 1.10f, 0.80f, kCavWood * 0.75f, 0.038f, 18, MAT_WOOD);
    for (float x : {-0.55f, 0.0f, 0.55f}) s.rect(uc + x - 0.025f, 4.2f, uc + x + 0.025f, 7.35f, kCavInk, 0.046f);
    for (float side : {-1.0f, 1.0f}) {
        b.block(f.at(uc + side * 1.35f, 6.0f, 0.14f), {0.42f, 3.6f, 0.30f}, kCavStone, MAT_MARBLE, yaw, 0.05f);
        b.block(f.at(uc + side * 1.35f, 7.92f, 0.16f), {0.60f, 0.24f, 0.38f}, kCavStone * 1.1f, MAT_MARBLE, yaw, 0.04f);
        b.block(f.at(uc + side * 1.55f, 9.0f, 0.28f), {0.24f, 0.62f, 0.58f}, kCavStone, MAT_MARBLE, yaw, 0.16f);
    }
    b.arch(f.at(uc, 7.35f, 0.10f), f.along(), 1.12f, 0.82f, 0.22f, 0.28f, kCavStone, kCavStone * 0.8f, MAT_MARBLE, 13);
    b.block(f.at(uc, 8.55f, 0.20f), {3.3f, 0.20f, 0.46f}, kCavStone * 1.1f, MAT_MARBLE, yaw, 0.04f);
    for (int k = -2; k < 2; k++) b.copy(MOD_BALUSTRADE, f.at(uc + k + 0.5f, 9.55f, 0.0f), std::atan2(f.n.x, f.n.z), {1, 1, 1});
    cavWindow(b, f, uc, 9.62f, 12.85f, 1.6f, true);
    // Il busto e la fascia dei granduchi: tre per parte dello stemma.
    cavMedici(b, f, uc, 14.35f, 1.05f);
    cavAllegory(b, f, uc - 2.15f, 13.40f, 0);
    cavAllegory(b, f, uc + 2.15f, 13.40f, 1);
    int who = 0;
    for (int i : {1, 3, 4, 8, 9, 11}) cavBust(b, f, (i + 0.5f) * bay, 13.85f, who++);
    for (int i : {0, 12}) cavKnights(b, f, (i + 0.5f) * bay, 14.6f);
    // Il bugnato d'angolo.
    for (int k = 0; k < 43; k++) {
        const float w = (k & 1) ? 0.55f : 0.86f, y = 0.23f + k * 0.455f;
        for (float u : {w * 0.5f, L - w * 0.5f})
            b.block(f.at(u, y, 0.07f), {w, 0.41f, 0.16f}, kCavStone * 1.25f, MAT_MARBLE, yaw, 0.05f);
    }
    cavEave(b, f, H, 2.7f, 4.5f, kCavBuff * 0.9f);
    cavStairs(b, f);
    cavCosimo(b, f, 27.6f, 6.3f);
    for (float u : {L * 0.18f, L * 0.82f}) b.light(f.at(u, 6.0f, 5.0f), {1.35f, 1.0f, 0.62f}, 16.0f);
    b.light(f.at(uc, 12.0f, 6.0f), {1.0f, 0.82f, 0.60f}, 18.0f);

    // Gli altri lati e il tetto.
    const std::vector<P2> front = {left, middle, right};
    for (size_t i = 0; i < m.ring.size(); i++) {
        const P2 a = m.ring[i], c = m.ring[(i + 1) % m.ring.size()];
        if (cavNear(a, front) && cavNear(c, front)) continue;
        cavSideWall(b, face(a, c), H, {{1.45f, 2.65f}, {5.2f, 7.6f}, {10.4f, 12.8f}, {16.7f, 18.4f}}, kCavBuff);
    }
    for (const auto& h : m.holes)
        for (size_t i = 0; i < h.size(); i++) {
            const Face side = face(h[i], h[(i + 1) % h.size()]);
            panel(b, side, 0, side.len, -0.1f, H, kCavBuff * 0.9f, MAT_PLASTER);
        }
    b.floor(m.ring, m.holes, H - 0.05f, kCavTile * 0.85f, MAT_ROOF);
    b.floor({left, middle, right}, {}, H - 0.07f, kCavTile * 0.85f, MAT_ROOF);
}

// ---------------------------------------------------------------- Palazzo dell'Orologio

// Un riquadro affrescato: cornice, e un paesaggio oppure una figura allegorica. I colori sono sbiaditi.
void cavFresco(CityBuilder& b, const Face& f, float u, float y0, float y1, float half, int kind) {
    const Sketch s{b, f};
    const Vec3 ochre(0.78f, 0.62f, 0.40f), red(0.60f, 0.34f, 0.25f), sky(0.60f, 0.70f, 0.74f), green(0.44f, 0.50f, 0.34f);
    const Vec3 pale(0.86f, 0.80f, 0.66f), brown(0.34f, 0.25f, 0.18f);
    s.rect(u - half - 0.11f, y0 - 0.11f, u + half + 0.11f, y1 + 0.11f, red, 0.008f);
    s.rect(u - half - 0.05f, y0 - 0.05f, u + half + 0.05f, y1 + 0.05f, pale, 0.010f);
    s.rect(u - half, y0, u + half, y1, kind % 2 ? ochre : sky, 0.012f);
    const float h = y1 - y0;
    if (kind % 2 == 0) {
        for (int k = 0; k < 3; k++)   // le nuvole
            s.oval(u - half * 0.55f + half * 0.55f * k, y1 - h * (0.16f + 0.07f * (k & 1)), half * 0.24f, h * 0.045f, pale, 0.014f, 10);
        s.quad(u - half, y0, u + half, y0, u + half, y0 + h * 0.52f, u - half, y0 + h * 0.40f, green * 1.25f, 0.016f);
        s.quad(u - half, y0, u + half, y0, u + half, y0 + h * 0.28f, u - half, y0 + h * 0.42f, green, 0.018f);
        s.quad(u - half, y0, u + half, y0, u + half, y0 + h * 0.17f, u - half, y0 + h * 0.12f, green * 0.72f, 0.020f);
        const float cu = u + half * 0.30f, base = y0 + h * 0.36f, w = half * 0.22f;
        s.rect(cu - w, base, cu + w, base + h * 0.24f, pale, 0.022f);
        s.quad(cu - w * 1.25f, base + h * 0.24f, cu + w * 1.25f, base + h * 0.24f, cu, base + h * 0.36f, cu, base + h * 0.36f, red, 0.024f);
        s.rect(cu - w * 0.18f, base, cu + w * 0.18f, base + h * 0.10f, brown, 0.026f);
        s.rect(cu + w * 0.9f, base, cu + w * 1.45f, base + h * 0.34f, pale * 0.92f, 0.023f);
        for (float t : {-0.66f, -0.44f, 0.78f}) {   // gli alberi
            const float tu = u + half * t, ty = y0 + h * 0.22f;
            s.line(tu, ty, tu, ty + h * 0.16f, 0.04f, brown, 0.028f);
            s.oval(tu, ty + h * 0.21f, half * 0.11f, h * 0.085f, green * 0.62f, 0.030f, 10);
        }
    } else {
        s.oval(u, y0 + h * 0.62f, half * 0.86f, h * 0.30f, pale, 0.014f, 20);   // la nicchia chiara dietro
        s.figure(u, y0 + 0.08f, minf(h * 0.84f, half * 3.4f), kind, (kind % 4 == 1) ? red * 1.2f : sky * 0.9f, brown, 0.018f);
        s.rect(u - half, y0, u + half, y0 + 0.08f, brown, 0.046f);
    }
}
void orologio(CityBuilder& b, const MapBuilding& m) {
    b.place(m.center());
    const P2 p6(-153.39f, 404.29f), p5(-150.45f, 414.67f), p4(-149.65f, 416.93f), p3(-148.49f, 418.92f), p2(-138.09f, 421.13f);
    const float H = 15.2f;
    const Vec3 plaster(0.86f, 0.73f, 0.54f), stone(0.62f, 0.60f, 0.54f);
    const Face left = face(p6, p5), centre = face(p5, p3), right = face(p3, p2);
    b.solidLine(p6, p5, H);
    b.solidLine(p5, p3, H);
    b.solidLine(p3, p2, H);
    for (const Face* w : {&left, &right}) {
        const Sketch s{b, *w};
        const bool medieval = w == &left;
        panel(b, *w, 0, w->len, -0.1f, H, medieval ? Vec3(0.96f, 0.86f, 0.76f) : plaster, medieval ? MAT_BRICK : MAT_PLASTER);
        const float u0 = w->len * 0.27f, u1 = w->len * 0.73f;
        // Pianterreno: una porta e una finestra.
        const float door = medieval ? u1 : u0, window = medieval ? u0 : u1;
        s.rect(door - 0.75f, -0.05f, door + 0.75f, 2.6f, kCavWood, 0.04f, MAT_WOOD);
        s.rect(door - 0.025f, 0, door + 0.025f, 2.6f, kCavInk, 0.045f);
        for (float side : {-1.0f, 1.0f})
            b.block(w->at(door + side * 0.9f, 1.3f, 0.09f), {0.28f, 2.6f, 0.2f}, stone, MAT_MARBLE, w->yaw(), 0.04f);
        b.arch(w->at(door, 2.6f, 0.06f), w->along(), 0.90f, 0.62f, 0.26f, 0.2f, stone, stone * 0.8f, MAT_MARBLE, 9);
        s.oval(door, 2.6f, 0.76f, 0.50f, kCavWood * 0.7f, 0.036f, 14, MAT_WOOD);
        cavWindow(b, *w, window, 1.35f, 2.75f, 1.05f, true, true);
        // Primo piano: a sinistra la quadrifora e le strutture medievali in vista, a destra finestre e affreschi.
        if (medieval) {
            const float uq = u0 + 0.35f, lw = 0.62f;
            s.rect(uq - lw * 2 - 0.1f, 5.3f, uq + lw * 2 + 0.1f, 7.5f, kCavGlass, 0.025f, MAT_GLOSS);
            for (int k = 0; k < 4; k++) {
                const float u = uq + (k - 1.5f) * lw;
                b.arch(w->at(u, 7.1f, 0.06f), w->along(), lw * 0.5f, 0.55f, 0.13f, 0.2f, kCavMarble, kCavGrey, MAT_MARBLE, 7);
            }
            for (int k = 0; k <= 4; k++) b.column(w->at(uq + (k - 2) * lw, 5.3f, 0.1f), 1.8f, 0.07f, kCavMarble, MAT_MARBLE, LOD_ALL, 8);
            b.block(w->at(uq, 5.2f, 0.12f), {lw * 4 + 0.5f, 0.18f, 0.34f}, kCavMarble, MAT_MARBLE, w->yaw(), 0.03f);
            b.arch(w->at(uq, 7.55f, 0.04f), w->along(), lw * 2 + 0.15f, 1.0f, 0.26f, 0.14f, stone, stone * 0.75f, MAT_MARBLE, 15);
            cavWindow(b, *w, u1 + 0.5f, 5.5f, 7.6f, 1.1f, false);
        } else {
            for (float u : {u0, u1}) cavWindow(b, *w, u, 5.4f, 7.7f, 1.15f, cavLit(u, 5.4f));
        }
        for (float u : {u0, u1}) cavWindow(b, *w, u, 10.0f, 12.1f, 1.1f, cavLit(u + 3.0f, 10.0f));
        if (medieval) {
            for (float u : {u0, u1}) b.arch(w->at(u, 12.55f, 0.03f), w->along(), 0.95f, 0.85f, 0.24f, 0.12f, stone, stone * 0.75f, MAT_MARBLE, 11);
            b.arch(w->at(u1, 3.0f, 0.02f), w->along(), 1.35f, 1.15f, 0.26f, 0.10f, stone, stone * 0.75f, MAT_MARBLE, 13);
        } else {
            int kind = 0;
            for (float u : {0.62f, w->len * 0.5f, w->len - 0.62f}) {
                const float half = std::fabs(u - w->len * 0.5f) < 0.1f ? 1.25f : 0.42f;
                cavFresco(b, *w, u, 5.0f, 8.2f, half, kind + 1);
                cavFresco(b, *w, u, 9.7f, 12.5f, half, kind);
                kind++;
            }
            for (float u : {u0, w->len * 0.5f, u1}) cavFresco(b, *w, u, 13.15f, 14.35f, 0.75f, 2 + (int)(u > u0) * 2);
        }
        b.block(w->at(w->len * 0.5f, 4.25f, 0.06f), {w->len + 0.1f, 0.2f, 0.2f}, stone, MAT_MARBLE, w->yaw(), 0.03f);
        cavEave(b, *w, H, 2.0f, 3.6f, plaster * 0.85f);
    }

    // Il corpo centrale, col voltone affrescato e il cancello chiuso in fondo.
    const Sketch s{b, centre};
    const float L = centre.len, uc = L * 0.5f, half = 1.75f, spring = 3.1f, rise = 1.45f, deep = 1.7f;
    panel(b, centre, 0, uc - half, -0.1f, H, plaster, MAT_PLASTER);
    panel(b, centre, uc + half, L, -0.1f, H, plaster, MAT_PLASTER);
    panel(b, centre, uc - half, uc + half, spring + rise, H, plaster, MAT_PLASTER);
    const Vec3 vault(0.74f, 0.60f, 0.40f);
    for (int k = 0; k < 14; k++) {
        const float a = PI - PI * k / 14, a1 = PI - PI * (k + 1) / 14;
        const float ua = uc + std::cos(a) * half, ub = uc + std::cos(a1) * half, ya = spring + std::sin(a) * rise, yb = spring + std::sin(a1) * rise;
        s.quad(ua, ya, ub, yb, ub, spring + rise, ua, spring + rise, plaster, 0.0f);   // la lunetta sopra l'arco
        b.quad(centre.at(ua, ya, 0), centre.at(ub, yb, 0), centre.at(ub, yb, -deep), centre.at(ua, ya, -deep), {0, -1, 0}, vault, MAT_PLASTER);
        s.quad(uc, spring, ub, yb, ua, ya, ua, ya, vault * 0.6f, -deep);
    }
    for (float side : {-1.0f, 1.0f}) {
        const float u = uc + side * half;
        b.quad(centre.at(u, -0.1f, 0), centre.at(u, -0.1f, -deep), centre.at(u, spring, -deep), centre.at(u, spring, 0), centre.along() * -side,
               vault, MAT_PLASTER);
        b.block(centre.at(u - side * 0.22f, 0.45f, -deep * 0.5f), {0.40f, 0.12f, deep * 0.9f}, kCavGrey * 1.2f, MAT_MARBLE, centre.yaw(), 0.03f);
        b.block(centre.at(u - side * 0.22f, 0.2f, -deep * 0.5f), {0.28f, 0.4f, deep * 0.7f}, kCavGrey, MAT_MARBLE, centre.yaw(), 0.03f);
    }
    s.rect(uc - half, -0.05f, uc + half, spring, {0.05f, 0.045f, 0.04f}, -deep, MAT_PLAIN);
    for (float u = uc - half + 0.2f; u < uc + half - 0.1f; u += 0.24f)
        b.block(centre.at(u, 1.5f, -deep + 0.06f), {0.05f, 3.0f, 0.05f}, {0.14f, 0.12f, 0.10f}, MAT_METAL, centre.yaw(), 0.01f);
    for (float y : {0.3f, 2.4f, 3.0f}) b.block(centre.at(uc, y, -deep + 0.07f), {half * 2, 0.07f, 0.05f}, {0.14f, 0.12f, 0.10f}, MAT_METAL, centre.yaw(), 0.01f);
    for (float u : {uc - 1.0f, uc + 1.0f}) s.curl(u, 3.7f, 0.34f, u < uc ? -1.0f : 1.0f, {0.45f, 0.24f, 0.16f}, -deep + 0.02f);
    b.arch(centre.at(uc, spring, 0.06f), centre.along(), half, rise, 0.30f, 0.24f, stone, stone * 0.78f, MAT_MARBLE, 17);
    for (float side : {-1.0f, 1.0f})
        b.block(centre.at(uc + side * (half + 0.17f), spring * 0.5f, 0.1f), {0.34f, spring, 0.26f}, stone, MAT_MARBLE, centre.yaw(), 0.05f);
    b.light(centre.at(uc, 3.4f, -0.6f), {1.3f, 0.85f, 0.4f}, 6.0f);
    // Sopra: lo stemma, le due finestre di misura diversa, l'orologio.
    b.block(centre.at(uc, 4.95f, 0.08f), {L + 0.05f, 0.22f, 0.24f}, stone, MAT_MARBLE, centre.yaw(), 0.03f);
    cavMedici(b, centre, uc, 5.75f, 0.52f);
    cavWindow(b, centre, uc, 7.05f, 9.05f, 1.6f, true);
    cavWindow(b, centre, uc, 10.0f, 11.15f, 1.0f, false);
    for (float u : {0.45f, L - 0.45f}) {
        cavFresco(b, centre, u, 6.9f, 9.2f, 0.30f, 1);
        cavFresco(b, centre, u, 9.9f, 11.4f, 0.30f, 3);
    }
    const float cy = 13.15f, R = 1.18f;
    s.oval(uc, cy, R + 0.22f, R + 0.22f, stone, 0.05f, 28, MAT_MARBLE);
    s.oval(uc, cy, R, R, {0.95f, 0.92f, 0.84f}, 0.07f, 28, MAT_MARBLE);
    s.arc(uc, cy, R + 0.10f, R + 0.10f, 0, TAU, 0.07f, kCavGold, 0.08f, 28);
    for (int k = 0; k < 12; k++) {
        const float a = TAU * k / 12, in = k % 3 == 0 ? 0.72f : 0.82f;
        s.line(uc + std::sin(a) * R * in, cy + std::cos(a) * R * in, uc + std::sin(a) * R * 0.93f, cy + std::cos(a) * R * 0.93f,
               k % 3 == 0 ? 0.085f : 0.045f, kCavInk, 0.082f);
    }
    const float hour = TAU * (9.0f + 17.0f / 60.0f) / 12.0f, minute = TAU * 17.0f / 60.0f;   // le 21:17
    s.line(uc - std::sin(hour) * 0.16f, cy - std::cos(hour) * 0.16f, uc + std::sin(hour) * 0.62f, cy + std::cos(hour) * 0.62f, 0.12f, kCavInk, 0.09f);
    s.line(uc - std::sin(minute) * 0.20f, cy - std::cos(minute) * 0.20f, uc + std::sin(minute) * 0.92f, cy + std::cos(minute) * 0.92f, 0.07f,
           kCavInk, 0.096f);
    s.oval(uc, cy, 0.09f, 0.09f, kCavGold, 0.10f, 10, MAT_GOLD);
    cavEave(b, centre, H, 2.0f, 3.6f, plaster * 0.85f);
    // Il campanile a vela.
    const float by = H + 0.6f, yaw = centre.yaw();
    b.block(centre.at(uc, by, 0.0f), {2.5f, 1.1f, 0.62f}, plaster, MAT_PLASTER, yaw, 0.04f);
    b.block(centre.at(uc, by + 0.62f, 0.0f), {2.75f, 0.18f, 0.76f}, kCavMarble, MAT_MARBLE, yaw, 0.04f);
    for (float side : {-1.0f, 1.0f})
        b.block(centre.at(uc + side * 0.92f, by + 1.62f, 0.0f), {0.42f, 1.85f, 0.52f}, kCavMarble, MAT_MARBLE, yaw, 0.05f);
    b.arch(centre.at(uc, by + 2.2f, 0.0f), centre.along(), 0.72f, 0.55f, 0.24f, 0.5f, kCavMarble, kCavGrey, MAT_MARBLE, 11);
    b.block(centre.at(uc, by + 2.98f, 0.0f), {2.65f, 0.20f, 0.72f}, kCavMarble, MAT_MARBLE, yaw, 0.04f);
    gable(b, centre, uc - 1.25f, uc + 1.25f, by + 3.08f, by + 3.85f, kCavMarble, MAT_MARBLE, 0.0f);
    b.block(centre.at(uc, by + 4.2f, 0.0f), {0.08f, 0.66f, 0.08f}, {0.2f, 0.18f, 0.16f}, MAT_METAL, yaw, 0.01f);
    b.block(centre.at(uc, by + 4.3f, 0.0f), {0.36f, 0.08f, 0.08f}, {0.2f, 0.18f, 0.16f}, MAT_METAL, yaw, 0.01f);
    b.revolve(centre.at(uc, by + 1.25f, 0.0f), {{0.0f, 0.02f}, {0.46f, 0.0f}, {0.34f, 0.16f}, {0.27f, 0.55f}, {0.20f, 0.80f}, {0.0f, 0.86f}}, 14,
              {0.62f, 0.46f, 0.20f}, MAT_GOLD);
    b.block(centre.at(uc, by + 2.14f, 0.0f), {1.44f, 0.12f, 0.14f}, kCavWood, MAT_WOOD, yaw, 0.02f);
    b.light(centre.at(uc, 13.0f, 3.0f), {1.3f, 1.0f, 0.65f}, 9.0f);
    for (float u : {left.len * 0.5f}) b.light(left.at(u, 5.0f, 3.5f), {1.2f, 0.9f, 0.55f}, 12.0f);
    b.light(right.at(right.len * 0.5f, 5.0f, 3.5f), {1.2f, 0.9f, 0.55f}, 12.0f);

    // Gli altri lati e il tetto.
    const std::vector<P2> front = {p2, p3, p4, p5, p6};
    for (size_t i = 0; i < m.ring.size(); i++) {
        const P2 a = m.ring[i], c = m.ring[(i + 1) % m.ring.size()];
        if (cavNear(a, front) && cavNear(c, front)) continue;
        cavSideWall(b, face(a, c), H, {{1.35f, 2.75f}, {5.4f, 7.6f}, {10.0f, 12.1f}}, plaster);
    }
    b.floor(m.ring, m.holes, H - 0.05f, kCavTile * 0.85f, MAT_ROOF);
}
