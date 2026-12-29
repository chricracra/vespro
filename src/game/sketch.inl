// Disegno piatto sui muri (graffiti, tarsie, affreschi), usato dalle chiese e dai palazzi (monuments.cpp).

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

