// Le case di Pisa: un fronte lungo si divide in case, ognuna di una "famiglia" con colori, finestre e ornamenti suoi.
// Le altezze dei piani restano quelle dell'edificio (tetto e file di finestre non cambiano): cambia la pelle.

// Che famiglia tocca a questa casa. Sul Lungarno soprattutto palazzi, in Borgo case-torri, altrove case semplici.
void dressHouse(Style& s, bool lungarno, bool commercial, Rng& r) {
    static const Vec3 medieval[4] = {{0.86f, 0.58f, 0.26f}, {0.74f, 0.40f, 0.24f}, {0.90f, 0.74f, 0.46f}, {0.66f, 0.56f, 0.44f}};
    static const Vec3 renaissance[5] = {{0.90f, 0.76f, 0.52f}, {0.84f, 0.80f, 0.70f}, {0.66f, 0.70f, 0.56f}, {0.90f, 0.66f, 0.46f}, {0.94f, 0.84f, 0.60f}};
    static const Vec3 stately[8] = {{0.90f, 0.70f, 0.36f}, {0.92f, 0.48f, 0.36f}, {0.94f, 0.66f, 0.62f}, {0.54f, 0.72f, 0.86f},
                                    {0.66f, 0.80f, 0.56f}, {0.96f, 0.88f, 0.66f}, {0.74f, 0.24f, 0.17f}, {0.88f, 0.86f, 0.82f}};
    const float pick = r.f();
    if (s.fixed) s.family = FAM_SIGNORILE;
    else if (lungarno)
        s.family = pick < 0.42f ? FAM_SIGNORILE : pick < 0.66f ? FAM_RINASCIMENTO : pick < 0.86f ? FAM_MEDIEVALE : FAM_POPOLARE;
    else if (commercial)
        s.family = pick < 0.46f ? FAM_MEDIEVALE : pick < 0.68f ? FAM_SIGNORILE : pick < 0.86f ? FAM_RINASCIMENTO : FAM_POPOLARE;
    else
        s.family = pick < 0.40f ? FAM_POPOLARE : pick < 0.68f ? FAM_MEDIEVALE : pick < 0.82f ? FAM_RINASCIMENTO : FAM_SIGNORILE;
    s.pediment = 0;
    s.arches = s.bifore = s.gelosie = s.rustic = s.longBalcony = s.arched = false;
    const Vec3 keptWall = s.wall, keptGround = s.ground, keptShutter = s.shutter;
    s.shutter = kTwShutter[r.irange(0, 3)];
    s.awning = kTwAwning[r.irange(0, 3)];
    s.mat = s.groundMat = MAT_PLASTER;
    if (s.family == FAM_MEDIEVALE) {   // mattoni o pietra, archi di scarico, bifore, gronda di legno
        const float stone = r.f();
        if (stone < 0.40f) {
            s.mat = MAT_BRICK;
            s.wall = Vec3(1.0f, 0.84f, 0.72f) * r.range(0.85f, 1.15f);
        } else if (stone < 0.60f) {
            s.mat = MAT_COURT_WALL;
            s.wall = Vec3(0.94f, 0.82f, 0.60f) * r.range(0.9f, 1.1f);
        } else {
            s.wall = medieval[r.irange(0, 3)] * r.range(0.92f, 1.06f);
        }
        s.groundMat = MAT_RUIN;
        s.ground = Vec3(0.90f, 0.82f, 0.68f) * r.range(0.86f, 1.10f);
        s.trim = {0.96f, 0.56f, 0.40f};   // riquadri di cotto
        s.shutter = {0.40f, 0.24f, 0.13f};
        s.arches = r.f() < 0.88f;
        s.bifore = r.f() < 0.75f;
        s.bay = r.range(2.7f, 3.4f);
    } else if (s.family == FAM_RINASCIMENTO) {   // bugnato, timpani, pietra serena, mensole
        s.wall = renaissance[r.irange(0, 4)] * r.range(0.94f, 1.05f);
        s.ground = Vec3(0.78f, 0.74f, 0.66f) * r.range(0.9f, 1.08f);
        s.trim = {0.68f, 0.68f, 0.68f};
        s.rustic = true;
        s.pediment = r.irange(1, 3);
        s.bay = r.range(3.0f, 3.5f);
    } else if (s.family == FAM_SIGNORILE) {   // tinte accese, riquadri bianchi, balconate, dentelli
        s.wall = stately[r.irange(0, 7)] * r.range(0.95f, 1.04f);
        s.ground = s.wall * 0.78f;
        if (r.f() < 0.45f) s.groundMat = MAT_RUIN, s.ground = {0.92f, 0.88f, 0.80f};
        s.trim = {1.16f, 1.15f, 1.08f};
        s.pediment = r.f() < 0.35f ? 2 : 0;
        s.arched = s.pediment == 0 && r.f() < 0.30f;
        s.longBalcony = r.f() < 0.60f;
        s.bay = r.range(2.6f, 3.1f);
    } else {   // la casa di tutti i giorni, con le persiane alla pisana
        s.wall = kTwPlaster[r.irange(0, 8)] * r.range(0.90f, 1.07f);
        s.ground = s.wall * 0.90f;
        if (r.f() < 0.35f) s.groundMat = MAT_RUIN, s.ground = {0.84f, 0.80f, 0.72f};
        s.trim = r.f() < 0.5f ? Vec3(1, 1, 1) : Vec3(1.04f, 0.80f, 0.50f);
        s.gelosie = r.f() < 0.65f;
        s.arched = r.f() < 0.18f;
        s.bay = r.range(2.4f, 2.9f);
    }
    if (s.fixed) {   // il Palazzo Blu resta del suo colore
        s.wall = keptWall;
        s.ground = keptGround;
        s.shutter = keptShutter;
        s.mat = s.groundMat = MAT_PLASTER;
    }
}

// Vero se sul muro, fra quelle misure, non c'e un vano ne un voltone.
bool bareWall(const std::vector<Opening>& list, const Gaps& gaps, float u0, float u1, float y0, float y1, float passH) {
    for (const Opening& o : list)
        if (u1 > o.u0 - 0.1f && u0 < o.u1 + 0.1f && y1 > o.v0 - 0.1f && y0 < o.v1 + 0.1f) return false;
    return y0 >= passH || !inGaps(gaps, u0, u1);
}

// Gli ornamenti che non stanno sui vani: lesene, bugne, marcapiani, stemmi, orologi, edicole e altane.
void decorate(CityBuilder& b, const Edge& e, const Style& s, const std::vector<Opening>& list, const Gaps& gaps, float passH,
              bool arcade, Rng& r) {
    const Rng keep = b.rng;   // i pezzi in piu non devono spostare alberi e arredo
    const float yaw = e.yaw(), turn = std::atan2(-e.dir.z, e.dir.x), H = s.height, G = s.ground_;
    const int bays = std::max(1, (int)((e.len - 0.7f) / s.bay));
    const float bw = (e.len - 0.7f) / bays;
    if (s.family == FAM_MEDIEVALE && H > 5.0f && e.len > 3.0f)
        for (int i = 0; i <= bays; i++) {
            if (i != 0 && i != bays && (i & 1)) continue;
            const float u = clampf(i == 0 ? 0.23f : i == bays ? e.len - 0.23f : 0.35f + i * bw, 0.23f, e.len - 0.23f);
            const float y0 = arcade ? G : inGaps(gaps, u - 0.3f, u + 0.3f) ? passH : -0.05f;
            if (H - 0.3f - y0 > 1.0f) b.copy(MOD_PIER, e.at(u, y0), yaw, {1, H - 0.3f - y0, 1}, {0.96f, 0.88f, 0.72f});
        }
    if (s.family == FAM_RINASCIMENTO && H > 5.0f && e.len > 3.0f) {
        for (float u : {0.29f, e.len - 0.29f})
            for (float y = arcade ? G : inGaps(gaps, u - 0.3f, u + 0.3f) ? passH : 0.0f; y < H - 0.9f; y += 3.0f)
                b.copy(MOD_QUOIN, e.at(u, y), yaw, {1, minf(3.0f, H - 0.3f - y) / 3.0f, 1});
        for (int f = 1; f < s.floors; f++)
            b.block(e.at(e.len * 0.5f, G + f * s.floorH + 0.30f, -0.04f), {e.len, 0.13f, 0.14f}, {0.60f, 0.59f, 0.56f}, MAT_MARBLE, turn,
                    0.02f, 0, 0, LOD_NEAR);
    }
    // In mezzo a due finestre del primo piano: lo stemma di famiglia o un orologio fermo.
    if (s.floors > 0 && bays >= 2 && bw > 2.3f) {
        const float u = 0.35f + (bays / 2) * bw, y = G + minf(1.75f, s.floorH * 0.55f);
        const float pick = r.f(), crest = s.family == FAM_RINASCIMENTO ? 0.55f : 0.12f;
        if (pick < crest) b.copy(MOD_STEMMA, e.at(u, y), yaw, {1, 1, 1});
        else if (pick < crest + 0.07f) b.copy(MOD_CLOCK, e.at(u, y), yaw, {1, 1, 1});
    }
    // L'edicola votiva col suo lume, sopra la testa dei passanti.
    if (!arcade && s.ground_ > 3.4f && e.len > 3.0f && r.f() < 0.11f)
        for (int tries = 0; tries < 6; tries++) {
            const float u = r.range(0.6f, maxf(0.61f, e.len - 0.6f));
            if (!bareWall(list, gaps, u - 0.5f, u + 0.5f, 2.2f, 3.55f, passH)) continue;
            b.copy(MOD_SHRINE, e.at(u, 2.35f), yaw, {1, 1, 1});
            b.copy(MOD_BULB, e.at(u - 0.22f, 2.57f, -0.20f), yaw, {0.7f, 0.9f, 0.7f}, {1.0f, 0.62f, 0.22f}, 5.0f);
            b.light(e.at(u, 2.8f, -0.55f), {1.3f, 0.75f, 0.35f}, 4.5f);
            break;
        }
    // L'altana sul tetto rompe la linea delle gronde.
    if (H > 9.0f && e.len > 6.0f && r.f() < 0.20f) {
        const float u = r.range(2.0f, e.len - 2.0f), wide = r.range(0.8f, 1.25f);
        b.copy(MOD_ALTANA, e.at(u, H - 0.05f, 1.45f), yaw, {wide, r.range(0.9f, 1.15f), 1}, s.wall * 1.08f);
    }
    b.rng = keep;
}
