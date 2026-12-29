// I palazzi di Piazza dei Cavalieri (incluso in monuments.cpp): la Carovana con la facciata graffita a due
// toni, lo scalone a due rampe, i busti dei granduchi e il monumento a Cosimo I; l'Orologio con le due ali,
// il voltone, l'orologio fermo alle 21:17 e il campanile a vela.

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
        const Face side = face(a, c);
        cavSideWall(b, side, H, {{1.45f, 2.65f}, {5.2f, 7.6f}, {10.4f, 12.8f}, {16.7f, 18.4f}}, kCavBuff);
        // Anche sui fianchi le fasce graffite e, fra le finestre, i tondi.
        const Sketch g{b, side};
        for (float y : {4.55f, 9.42f, 15.95f}) {
            g.rect(0, y + 0.17f, side.len, y + 0.22f, kCavInk, 0.012f);
            g.rect(0, y + 0.50f, side.len, y + 0.55f, kCavInk, 0.012f);
            for (float u = 0.2f; u < side.len - 0.1f; u += 0.36f) g.oval(u, y + 0.36f, 0.08f, 0.10f, kCavInk, 0.014f, 6);
        }
        const int n = (int)((side.len - 0.8f) / 3.4f);
        for (int k = 1; k < n; k++)
            for (float y : {6.4f, 11.6f, 17.55f}) {
                const float u = k * side.len / n;
                g.oval(u, y, 0.48f, 0.80f, kCavTone, 0.012f, 16);
                g.arc(u, y, 0.48f, 0.80f, 0, TAU, 0.07f, kCavInk, 0.018f, 16);
                g.figure(u, y - 0.62f, 1.20f, k + (int)y, kCavBuff, kCavInk, 0.02f);
            }
    }
    for (const auto& h : m.holes)
        for (size_t i = 0; i < h.size(); i++) {
            const Face side = face(h[i], h[(i + 1) % h.size()]);
            panel(b, side, 0, side.len, -0.1f, H, kCavBuff * 0.9f, MAT_PLASTER);
        }
    b.floor(m.ring, m.holes, H - 0.05f, kCavTile * 0.85f, MAT_ROOF);
    b.floor({left, middle, right}, {}, H - 0.07f, kCavTile * 0.85f, MAT_ROOF);
}

// ---------------------------------------------------------------- Santo Stefano dei Cavalieri

// Una statua di marmo ritta sul suo piede: veste, testa e un braccio alzato.
void cavStatue(CityBuilder& b, const Vec3& p, float k, float yaw, const Vec3& tint) {
    b.revolve(p, {{0.0f, 0.0f}, {0.34f * k, 0.02f * k}, {0.25f * k, 0.50f * k}, {0.18f * k, 0.95f * k}, {0.27f * k, 1.22f * k}, {0.11f * k, 1.40f * k},
                  {0.07f * k, 1.50f * k}, {0.0f, 1.51f * k}},
              10, tint, MAT_MARBLE);
    b.put(MESH_SPHERE, p + Vec3(0, 1.66f * k, 0), {0.26f * k, 0.31f * k, 0.27f * k}, tint, MAT_MARBLE);
    const Vec3 along(std::cos(yaw), 0, -std::sin(yaw));
    b.block(p + along * (0.30f * k) + Vec3(0, 1.22f * k, 0), {0.36f * k, 0.10f * k, 0.11f * k}, tint, MAT_MARBLE, yaw, 0.03f, 0, 0.75f);
    b.block(p + along * (-0.26f * k) + Vec3(0, 0.98f * k, 0), {0.34f * k, 0.10f * k, 0.11f * k}, tint, MAT_MARBLE, yaw, 0.03f, 0, 1.15f);
}

// La facciata di marmo di Carrara con le tarsie colorate, le statue nelle nicchie e lo stemma mediceo.
void santoStefanoFront(CityBuilder& b, const Face& f) {
    b.solidLine(f.a, f.b, 18.0f);
    const Sketch s{b, f};
    const float L = f.len, w = L / 5.0f, yaw = f.yaw();
    const Vec3 white = kCavMarble, grey(0.55f, 0.58f, 0.66f), pink(0.80f, 0.50f, 0.42f), green(0.36f, 0.50f, 0.42f);
    panel(b, f, 0, L, -0.1f, 11.0f, white * 0.96f, MAT_MARBLE);
    s.rect(0, -0.05f, L, 0.75f, grey, 0.03f, MAT_MARBLE);
    // Le cornici di tarsia attorno a ogni campata.
    auto frame = [&](float u0, float u1, float y0, float y1, const Vec3& tint, float thick, float out) {
        s.rect(u0, y0, u1, y0 + thick, tint, out, MAT_MARBLE);
        s.rect(u0, y1 - thick, u1, y1, tint, out, MAT_MARBLE);
        s.rect(u0, y0 + thick, u0 + thick, y1 - thick, tint, out, MAT_MARBLE);
        s.rect(u1 - thick, y0 + thick, u1, y1 - thick, tint, out, MAT_MARBLE);
    };
    auto tondo = [&](float u, float y, float r, const Vec3& tint, float out) {
        s.oval(u, y, r * 1.35f, r * 1.35f, grey, out, 24, MAT_MARBLE);
        s.oval(u, y, r * 1.08f, r * 1.08f, white, out + 0.004f, 24, MAT_MARBLE);
        s.oval(u, y, r, r, tint, out + 0.008f, 24, MAT_MARBLE);
        s.oval(u, y, r * 0.34f, r * 0.34f, kCavGold, out + 0.012f, 12, MAT_GOLD);
    };
    auto lozenge = [&](float u, float y, float hw, float hh, const Vec3& tint, float out) {
        s.quad(u - hw, y, u, y - hh, u + hw, y, u, y + hh, grey, out, MAT_MARBLE);
        s.quad(u - hw * 0.68f, y, u, y - hh * 0.68f, u + hw * 0.68f, y, u, y + hh * 0.68f, tint, out + 0.006f, MAT_MARBLE);
    };
    for (int k = 0; k < 5; k++) frame(k * w + 0.62f, (k + 1) * w - 0.62f, 1.0f, 10.0f, grey * 1.15f, 0.14f, 0.012f);
    // Le sei lesene con la specchiatura scura, la base e il capitello.
    for (int k = 0; k <= 5; k++) {
        const float u = clampf(k * w, 0.45f, L - 0.45f);
        b.block(f.at(u, 5.6f, 0.20f), {0.82f, 10.2f, 0.40f}, white, MAT_MARBLE, yaw, 0.05f);
        s.rect(u - 0.17f, 1.5f, u + 0.17f, 9.7f, grey, 0.405f, MAT_MARBLE);
        for (float y : {2.3f, 5.6f, 8.9f}) lozenge(u, y, 0.15f, 0.32f, pink, 0.41f);
        b.block(f.at(u, 0.42f, 0.24f), {1.12f, 0.84f, 0.60f}, grey * 1.25f, MAT_MARBLE, yaw, 0.08f);
        b.block(f.at(u, 10.55f, 0.26f), {0.98f, 0.40f, 0.56f}, white, MAT_MARBLE, yaw, 0.12f);
        b.block(f.at(u, 10.88f, 0.30f), {1.20f, 0.22f, 0.66f}, white, MAT_MARBLE, yaw, 0.04f);
        for (float side : {-1.0f, 1.0f}) s.curl(u + side * 0.26f, 10.55f, 0.20f, side, grey * 0.8f, 0.56f);
    }
    // I tre portali coi timpani.
    for (int k : {0, 2, 4}) {
        const float u = (k + 0.5f) * w, wide = k == 2 ? 2.7f : 1.9f, tall = k == 2 ? 4.5f : 3.6f, top = tall + wide * 0.5f + 0.95f;
        portal(b, f, u, wide, tall);
        b.block(f.at(u, top, 0.26f), {wide + 1.5f, 0.22f, 0.46f}, white, MAT_MARBLE, yaw, 0.05f);
        gable(b, f, u - wide * 0.5f - 0.7f, u + wide * 0.5f + 0.7f, top + 0.1f, top + (k == 2 ? 1.5f : 1.1f), grey * 1.2f, MAT_MARBLE, 0.12f);
        if (k == 2) {   // la lapide col nome dell'Ordine
            s.rect(u - 2.1f, 8.15f, u + 2.1f, 9.75f, grey, 0.02f, MAT_MARBLE);
            s.rect(u - 1.9f, 8.3f, u + 1.9f, 9.6f, {0.20f, 0.22f, 0.26f}, 0.028f, MAT_MARBLE);
            for (int row = 0; row < 3; row++)
                for (float x = -1.65f + 0.1f * row; x < 1.6f - 0.1f * row;) {
                    const float len = 0.09f + 0.14f * std::fmod(std::fabs(std::sin(x * 7.3f + row)) * 9.0f, 1.0f);
                    s.rect(u + x, 9.24f - 0.36f * row, u + x + len, 9.42f - 0.36f * row, kCavGold, 0.034f, MAT_GOLD);
                    x += len + 0.07f;
                }
        } else {
            tondo(u, 8.55f, 0.62f, pink, 0.02f);
        }
    }
    // Le due nicchie coi santi.
    for (int k : {1, 3}) {
        const float u = (k + 0.5f) * w;
        s.rect(u - 1.45f, 1.7f, u + 1.45f, 7.7f, grey * 1.2f, 0.016f, MAT_MARBLE);
        s.rect(u - 0.95f, 2.5f, u + 0.95f, 5.9f, {0.36f, 0.37f, 0.42f}, 0.024f, MAT_MARBLE);
        s.oval(u, 5.9f, 0.95f, 0.95f, {0.36f, 0.37f, 0.42f}, 0.026f, 24, MAT_MARBLE);
        b.arch(f.at(u, 5.9f, 0.10f), f.along(), 1.0f, 1.0f, 0.24f, 0.30f, white, grey, MAT_MARBLE, 15);
        for (float side : {-1.0f, 1.0f}) b.block(f.at(u + side * 1.10f, 4.2f, 0.18f), {0.28f, 3.4f, 0.34f}, white, MAT_MARBLE, yaw, 0.08f);
        b.block(f.at(u, 2.38f, 0.34f), {2.6f, 0.24f, 0.72f}, white, MAT_MARBLE, yaw, 0.05f);
        for (float side : {-1.0f, 1.0f}) b.block(f.at(u + side * 0.9f, 2.05f, 0.24f), {0.22f, 0.46f, 0.46f}, white, MAT_MARBLE, yaw, 0.14f);
        cavStatue(b, f.at(u, 2.5f, 0.40f), 2.0f, yaw);
        gable(b, f, u - 1.45f, u + 1.45f, 7.15f, 8.1f, white, MAT_MARBLE, 0.10f);
        tondo(u, 9.15f, 0.48f, green, 0.02f);
    }
    // La trabeazione col fregio a lettere d'oro.
    cornice(b, f, 11.15f, 0.34f, 0.46f);
    s.rect(0, 11.3f, L, 12.05f, grey * 0.62f, 0.07f, MAT_MARBLE);
    for (float x = 0.8f; x < L - 0.9f;) {
        const float len = 0.12f + 0.22f * std::fmod(std::fabs(std::sin(x * 5.17f)) * 13.0f, 1.0f);
        s.rect(x, 11.5f, x + len, 11.85f, kCavGold, 0.08f, MAT_GOLD);
        x += len + 0.14f;
    }
    cornice(b, f, 12.2f, 0.28f, 0.34f);
    // L'ordine superiore.
    const Face upper = face(P2(f.at(w, 0)), P2(f.at(L - w, 0)));
    const Sketch top{b, upper};
    const float U = upper.len, uc = U * 0.5f;
    panel(b, upper, 0, U, 12.3f, 18.0f, white * 0.96f, MAT_MARBLE);
    for (int k = 0; k <= 3; k++) {
        const float u = clampf(k * U / 3.0f, 0.35f, U - 0.35f);
        b.block(upper.at(u, 15.1f, 0.18f), {0.66f, 5.6f, 0.36f}, white, MAT_MARBLE, upper.yaw(), 0.06f);
        top.rect(u - 0.13f, 12.9f, u + 0.13f, 17.0f, grey, 0.37f, MAT_MARBLE);
        b.block(upper.at(u, 17.8f, 0.24f), {0.92f, 0.34f, 0.52f}, white, MAT_MARBLE, upper.yaw(), 0.10f);
    }
    for (float u : {U / 6.0f, U * 5.0f / 6.0f}) {   // le finestre fra le tarsie
        top.rect(u - 1.05f, 13.4f, u + 1.05f, 16.5f, pink, 0.014f, MAT_MARBLE);
        cavWindow(b, upper, u, 13.7f, 16.0f, 1.25f, false);
        gable(b, upper, u - 1.15f, u + 1.15f, 16.5f, 17.3f, grey * 1.2f, MAT_MARBLE, 0.12f);
        top.quad(u - 0.55f, 12.95f, u, 12.55f, u + 0.55f, 12.95f, u, 13.3f, green, 0.02f, MAT_MARBLE);
    }
    cavMedici(b, upper, uc, 14.75f, 1.45f);
    for (float side : {-1.0f, 1.0f}) top.curl(uc + side * 2.45f, 14.6f, 0.75f, side, grey, 0.03f);
    cornice(b, upper, 18.2f, 0.6f, 0.34f);
    gable(b, upper, 0, U, 18.4f, 22.4f, white, MAT_MARBLE);
    top.quad(1.3f, 18.85f, U - 1.3f, 18.85f, uc, 21.55f, uc, 21.55f, grey * 1.2f, 0.02f, MAT_MARBLE);
    top.quad(2.2f, 19.1f, U - 2.2f, 19.1f, uc, 21.15f, uc, 21.15f, white, 0.026f, MAT_MARBLE);
    for (int i = 0; i < 4; i++)
        b.block(upper.at(uc, 19.85f, 0.07f + 0.008f * i), {(i & 1 ? 0.95f : 1.35f), 0.22f, 0.05f}, kCavRed, MAT_GLOSS, upper.yaw(), 0.01f, 0, PI * i / 4.0f);
    cavStatue(b, upper.at(uc, 22.45f, 0.1f), 1.25f, upper.yaw());
    for (float u : {0.1f, U - 0.1f}) cavStatue(b, upper.at(u, 18.55f, 0.2f), 1.35f, upper.yaw());
    // Le volute che raccordano le ali alla parte alta.
    for (float side : {-1.0f, 1.0f}) {
        const float edge = side < 0 ? w : L - w;
        float pu = 0, py = 0, pr = 0;
        for (int k = 0; k <= 26; k++) {
            const float t = k / 26.0f;
            float u, y;
            if (t < 0.55f) {   // la curva che scende dalla parte alta verso lo spigolo
                const float q = t / 0.55f;
                u = edge + side * (0.3f + (w - 1.9f) * q * q);
                y = 16.4f - 3.6f * std::sin(q * PI * 0.5f);
            } else {           // il ricciolo
                const float q = (t - 0.55f) / 0.45f, ang = PI * 1.5f - q * TAU * 1.25f, rr = 1.0f - 0.7f * q;
                u = edge + side * (0.3f + (w - 1.9f) - std::cos(ang) * rr);
                y = 13.8f + std::sin(ang) * rr;
            }
            const float r = 0.46f - 0.30f * t;
            if (k) s.limb(pu, py, u, y, pr, r, white, grey * 0.75f, 0.14f + 0.0015f * k);
            pu = u, py = y, pr = r;
        }
    }
    b.light(f.at(L * 0.5f, 5.0f, 4.0f), {1.4f, 0.95f, 0.58f}, 17.0f);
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
