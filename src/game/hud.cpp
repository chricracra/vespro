// Interfaccia: HUD, menu, avvisi e finale.
#include "scene.h"
#include "mapview.h"

namespace {

static uint32_t rgba(int r, int g, int b, float a = 1.0f) {
    return (uint32_t)r | ((uint32_t)g << 8) | ((uint32_t)b << 16) | ((uint32_t)(saturate(a) * 255) << 24);
}

static void bar(Renderer& r, float x, float y, float w, float h, float value, float ghost, uint32_t color, float s) {
    r.rect(x - 2 * s, y - 2 * s, w + 4 * s, h + 4 * s, rgba(10, 8, 8, 0.75f));
    r.rect(x, y, w, h, rgba(45, 38, 36, 0.8f));
    if (ghost > value) r.rect(x, y, w * saturate(ghost), h, rgba(214, 170, 90, 0.9f));
    r.rect(x, y, w * saturate(value), h, color);
    r.rect(x, y, w * saturate(value), h * 0.38f, rgba(255, 255, 255, 0.14f));
}

static void menu(Game& g, Renderer& r, float s) {
    std::vector<std::string> items = g.menuItems();
    std::vector<MenuRect> rects = g.menuRects((int)items.size());
    for (int i = 0; i < (int)items.size(); i++) {
        const MenuRect& m = rects[i];
        bool sel = i == g.menuSel;
        float size = (g.optionPage() || g.mode == M_TRAVEL ? 22.0f : 29.0f) * s;
        if (sel) {
            float cy = m.y + m.h * 0.08f, ch = m.h * 0.84f;
            r.rectGradient(m.x, cy, m.w * 0.5f, ch, rgba(160, 110, 40, 0.0f), rgba(160, 110, 40, 0.55f));
            r.rectGradient(m.x + m.w * 0.5f, cy, m.w * 0.5f, ch, rgba(160, 110, 40, 0.55f), rgba(160, 110, 40, 0.0f));
        }
        r.text(m.x + m.w * 0.5f, m.y + (m.h - size) * 0.5f, size, items[i].c_str(),
               sel ? rgba(255, 232, 180) : rgba(200, 192, 180), 1);
        if (sel && items[i].rfind("Difficoltà:", 0) == 0)   // sotto l'elenco, che cosa cambia
            r.text(m.x + m.w * 0.5f, rects.back().y + rects.back().h + 8 * s, 18 * s, g.difficulty().note, rgba(170, 205, 215), 1);
    }
}

static void ornament(Renderer& r, float cx, float y, float w, float s) {
    r.rectGradient(cx - w, y, w, 2 * s, rgba(210, 170, 90, 0.0f), rgba(210, 170, 90, 0.9f));
    r.rectGradient(cx, y, w, 2 * s, rgba(210, 170, 90, 0.9f), rgba(210, 170, 90, 0.0f));
}

static void controlsPage(Game& g, Renderer& r, float s) {
    static const char* rows[][3] = {
        {"Azione", "Tastiera e mouse", "Controller"},
        {"Muoversi", "W A S D", "Stick sinistro"},
        {"Camera", "Mouse", "Stick destro"},
        {"Correre", "Shift", "Tieni premuto B"},
        {"Accovacciarsi", "Ctrl", "L3"},
        {"Schivata / passo indietro", "Spazio", "B"},
        {"Salto", "C", "A"},
        {"Attacco leggero", "Click sinistro", "RB"},
        {"Attacco pesante (tenuto: caricato)", "F", "RT"},
        {"Rintocco", "V", "LT"},
        {"Parata (all'ultimo istante: deviazione)", "Click destro", "LB"},
        {"Aggancia il bersaglio", "Q o click centrale", "R3"},
        {"Bevi la fiala", "R", "X"},
        {"Interagisci", "E", "Y"},
        {"Mappa di Pisa", "M", "View"},
        {"Pausa", "Esc", "Start"},
        {"Schermo intero", "Alt + Invio", "—"},
    };
    float cx = g.screenW * 0.5f, y = 106 * s;
    for (int i = 0; i < 17; i++) {
        uint32_t c = i == 0 ? rgba(230, 190, 110) : rgba(225, 218, 205);
        r.text(cx - 100 * s, y, 20 * s, rows[i][0], c, 2);
        r.text(cx - 40 * s, y, 20 * s, rows[i][1], c);
        r.text(cx + 250 * s, y, 20 * s, rows[i][2], c);
        y += (i == 0 ? 31 : 27.5f) * s;
    }
    r.text(cx, y + 2 * s, 18 * s, "Una lama rossa che brilla annuncia un colpo che non si può deviare: schiva o salta.", rgba(255, 150, 130), 1);
}

static void techniquesPage(Game& g, Renderer& r, float s) {
    static const char* rows[][2] = {
        {"Colpo caricato", "Tieni premuto F finché la lama brilla, poi rilascia"},
        {"Affondo in corsa", "Click sinistro mentre corri"},
        {"Fendente di rimessa", "Click sinistro alla fine di una schivata"},
        {"Colpo in salto", "Click sinistro mentre sei in aria"},
        {"Schianto", "F mentre sei in aria: travolge tutto ciò che hai attorno"},
        {"Contrattacco di guardia", "F subito dopo aver parato un colpo"},
        {"Deviazione e critico", "Para all'ultimo istante, poi attacca il nemico sbilanciato"},
        {"Pugnalata alle spalle", "Click sinistro dietro a un nemico (non un guardiano)"},
        {"Schivata perfetta", "Schiva all'ultimo: il tempo rallenta, il colpo seguente fa +25%"},
        {"Rintocco", "V, costa mezzo Slancio (si accumula colpendo e schivando)"},
        {"Furtività", "Ctrl: accovacciato ti notano molto più tardi"},
        {"Ambiente", "Barili e giare si sfondano; su massi e barili si può saltare"},
    };
    float cx = g.screenW * 0.5f, y = 118 * s;
    for (int i = 0; i < 12; i++) {
        r.text(cx - 130 * s, y, 22 * s, rows[i][0], rgba(236, 200, 120), 2);
        r.text(cx - 100 * s, y, 22 * s, rows[i][1], rgba(225, 218, 205));
        y += 37 * s;
    }
}
// Nei ricordi niente barre: il luogo, che cosa fare, e la mano di Nina.
static void memoryHud(Game& g, Renderer& r, float s) {
    const float W = (float)g.screenW, H = (float)g.screenH;
    if (g.bannerTime <= 0) r.text(32 * s, 28 * s, 24 * s, g.memoryTitle(), rgba(255, 224, 170, 0.92f));   // finche c'e il titolo grande, basta quello
    if (g.mode != M_PLAY) return;
    r.text(W - 32 * s, 30 * s, 21 * s, g.memoryGoal(), rgba(255, 236, 200, 0.95f), 2);
    Vec3 spot;
    bool hand = false, press = false;
    if (g.memorySpot(spot, hand, press)) {
        float sx, sy;
        if (r.project(spot + Vec3(0, 2.3f + 0.12f * std::sin(g.time * 3.0f), 0), sx, sy)) r.text(sx, sy, 30 * s, "◆", rgba(255, 214, 90, 0.95f), 1);
    }
    const bool near_ = distXZ(g.player().pos, g.nina.pos) < 2.4f;
    const char* hint = g.fallTime >= 0 ? nullptr
                       : g.holding && near_ ? "Le tieni la mano"
                       : hand ? "Tieni premuto F (o il tasto destro) vicino a Nina per darle la mano"
                              : "F o tasto destro: dai la mano a Nina";
    if (hint) {
        const float tw = r.textWidth(21 * s, hint);
        r.rect(W * 0.5f - tw * 0.5f - 16 * s, H - 96 * s, tw + 32 * s, 32 * s, rgba(10, 8, 8, 0.6f));
        r.text(W * 0.5f, H - 92 * s, 21 * s, hint, g.holding && near_ ? rgba(255, 214, 90) : rgba(235, 228, 210), 1);
    }
    if (press && distXZ(g.player().pos, spot) < 2.8f) {
        r.rect(W * 0.5f - 60 * s, H * 0.68f - 8 * s, 120 * s, 40 * s, rgba(12, 10, 10, 0.75f));
        r.text(W * 0.5f, H * 0.68f - 1 * s, 25 * s, "E", rgba(255, 232, 180), 1);
    }
    if (g.bannerTime > 0) {
        const float a = saturate(g.bannerTime) * saturate((5.0f - g.bannerTime) * 1.5f + 0.2f);
        r.text(W * 0.5f, H * 0.19f, 40 * s, g.banner.c_str(), rgba(255, 232, 190, a), 1);
    }
}

// I pesi che mancano ancora, in ordine libero.
static const char* weightsGoal(const Game& g) {
    static char text[160];
    std::string s = "I pesi:";
    if (!g.bossDead[1]) s += " la Promessa (San Paolo a Ripa)";
    if (!g.bossDead[2]) s += std::string(s.size() > 7 ? "," : "") + " il Ferro (Cittadella)";
    if (!g.story.voices()) s += std::string(s.size() > 7 ? "," : "") + (g.story.ada == AD_NONE ? " le Voci (Vettovaglie)" : g.story.ada == AD_ASKED ? " le Voci (cerca Tommaso al Giardino Scotto)" : " le Voci (torna da Ada)");
    snprintf(text, sizeof(text), "%s", s.c_str());
    return text;
}

static void playHud(Game& g, Renderer& r, float s) {
    const Actor& p = g.player();
    float W = (float)g.screenW, H = (float)g.screenH;
    if (g.memory) {
        memoryHud(g, r, s);
        return;
    }
    float hpW = 250 * s * std::sqrt(p.maxHp / 100.0f), stW = 220 * s * std::sqrt(g.maxStamina / 100.0f);
    bar(r, 32 * s, 30 * s, hpW, 15 * s, p.hp / p.maxHp, g.hpGhost / p.maxHp, rgba(170, 38, 34), s);
    bar(r, 32 * s, 54 * s, stW, 11 * s, g.stamina / g.maxStamina, 0, rgba(72, 152, 82), s);
    // Slancio: la tacca a metà segna il costo del Rintocco.
    const bool ready = g.fervor >= kArtCost;
    bar(r, 32 * s, 72 * s, 180 * s, 7 * s, g.fervor / 100.0f, 0, ready ? rgba(255, 204, 84) : rgba(150, 118, 56), s);
    r.rect(32 * s + 90 * s, 70 * s, 2 * s, 11 * s, rgba(255, 236, 190, ready ? 0.9f : 0.45f));
    if (ready) r.text(220 * s, 66 * s, 16 * s, "V", rgba(255, 220, 130));
    for (int i = 0; i < g.maxFlasks; i++) {
        float x = 32 * s + i * 21 * s, y = 88 * s;
        r.rect(x + 4 * s, y, 7 * s, 6 * s, rgba(190, 170, 130, 0.9f));
        r.rect(x, y + 6 * s, 15 * s, 20 * s, rgba(20, 18, 18, 0.8f));
        if (i < g.flasks) r.rect(x + 2 * s, y + 8 * s, 11 * s, 16 * s, rgba(110, 230, 160));
    }

    std::string echoes = "Echi  " + std::to_string(g.echoes);
    float ew = r.textWidth(27 * s, echoes.c_str());
    r.rectGradient(W - ew - 90 * s, H - 62 * s, ew + 66 * s, 38 * s, rgba(0, 0, 0, 0.0f), rgba(0, 0, 0, 0.7f));
    r.text(W - 36 * s, H - 57 * s, 27 * s, echoes.c_str(), rgba(215, 240, 250), 2);

    // Barre dei nemici
    for (int i = 1; i < (int)g.actors.size(); i++) {
        const Actor& e = g.actors[i];
        const KindDef& d = kindDef(e.kind);
        if (d.boss || !e.alive() || (e.barTimer <= 0 && i != g.lockTarget)) continue;
        float sx, sy;
        if (!r.project(e.pos + Vec3(0, e.height() + 0.2f, 0), sx, sy)) continue;
        bar(r, sx - 36 * s, sy, 72 * s, 6 * s, e.hp / e.maxHp, 0, rgba(180, 45, 40), s);
    }
    if (g.lockTarget >= 0) {
        const Actor& t = g.actors[g.lockTarget];
        float sx, sy;
        if (r.project(t.pos + Vec3(0, t.height() * 0.55f, 0), sx, sy)) {
            r.text(sx, sy - 13 * s, 24 * s, "◆", rgba(255, 245, 220, 0.95f), 1);
        }
    }

    if (g.activeBoss >= 0 && g.bossActor[g.activeBoss] >= 0) {
        const Actor& b = g.actors[g.bossActor[g.activeBoss]];
        if (b.alive()) {
            float w = W * 0.56f, x = (W - w) * 0.5f, y = H - 104 * s;
            r.text(x, y - 32 * s, 25 * s, kindDef(b.kind).name, rgba(240, 225, 200));
            bar(r, x, y, w, 13 * s, b.hp / b.maxHp, 0, rgba(160, 30, 36), s);
        }
    }

    // Cosa fare adesso.
    if (p.alive() && g.activeBoss < 0 && g.mode == M_PLAY) {
        const char* goal = g.defending ? "Difendi Kinzica"
                           : !g.bossDead[0] ? "Raggiungi il Ponte di Mezzo"
                           : !g.bossDead[1] || !g.bossDead[2] || !g.story.voices() ? weightsGoal(g)
                           : !g.bossDead[3] ? "Raggiungi la Torre della Muda, in Piazza dei Cavalieri"
                           : g.story.count == CT_NONE ? "Rispondi al Conte"
                           : !g.bossDead[4] ? "Raggiungi la Torre Pendente"
                                            : "Torna al Pendolo";
        r.text(W - 32 * s, 30 * s, 21 * s, goal, rgba(232, 214, 170, 0.92f), 2);
        r.text(W - 32 * s, 56 * s, 16 * s, "M  —  mappa", rgba(200, 190, 170, 0.7f), 2);
    }

    // Suggerimenti iniziali
    if (g.region == 0 && !g.bossDead[0] && p.alive() && g.activeBoss < 0 && !g.defending) {
        const char* hint = nullptr;
        // I consigli si alternano man mano che ci si allontana dal primo lumino.
        const float away = distXZ(p.pos, g.world.lanterns[0].pos);
        if (away < 12) hint = "WASD per muoverti, mouse per guardare. Premi E vicino a un lumino per fermarti.";
        else if (away < 26) hint = "Q aggancia il nemico.  Click sinistro: attacco.  F: colpo pesante, tienilo per caricarlo.";
        else if (away < 40) hint = "Spazio: schivata (all'ultimo istante rallenta il tempo).  Click destro: parata.  R: fiala.";
        else if (away < 56) hint = "Ctrl: accovacciati e colpisci alle spalle.  V: Rintocco.  Altre tecniche in Comandi.";
        if (hint) {
            float hw = r.textWidth(21 * s, hint) * 0.5f;
            r.rectGradient(W * 0.5f - hw - 90 * s, H - 154 * s, hw + 90 * s, 32 * s, rgba(0, 0, 0, 0.0f), rgba(0, 0, 0, 0.6f));
            r.rectGradient(W * 0.5f, H - 154 * s, hw + 90 * s, 32 * s, rgba(0, 0, 0, 0.6f), rgba(0, 0, 0, 0.0f));
            r.text(W * 0.5f, H - 150 * s, 21 * s, hint, rgba(235, 228, 210, 0.95f), 1);
        }
    }

    int index;
    Interact ia = g.interactTarget(&index);
    if (ia != IA_NONE && p.state == ST_IDLE) {
        std::string line = ia == IA_LANTERN ? "E  —  Fermati al lumino" : ia == IA_DROP ? "E  —  Recupera gli echi"
                           : ia == IA_NOTE ? "E  —  Leggi" : ia == IA_LUMINO ? "E  —  Riaccendi il lumino" : "E  —  Il Pendolo";
        if (ia == IA_NPC) {
            const std::vector<Npc> around = g.npcs();
            if (index >= 0 && index < (int)around.size())
                line = std::string("E  —  Parla con ") +
                       (around[index].type == NPC_GALILEO ? "Galileo" : around[index].type == NPC_KINZICA ? "Kinzica" : around[index].type == NPC_ADA ? "Ada"
                        : around[index].type == NPC_TOMMASO ? "Tommaso" : around[index].type == NPC_BRUNO ? "Bruno" : "il Conte");
        }
        const char* txt = line.c_str();
        float tw = r.textWidth(25 * s, txt);
        r.rect(W * 0.5f - tw * 0.5f - 20 * s, H * 0.68f - 8 * s, tw + 40 * s, 40 * s, rgba(12, 10, 10, 0.75f));
        r.text(W * 0.5f, H * 0.68f - 1 * s, 25 * s, txt, rgba(255, 232, 180), 1);
    }

    if (g.bannerTime > 0) {
        float a = saturate(g.bannerTime) * saturate((4.5f - g.bannerTime) * 1.5f + 0.2f);
        r.text(W * 0.5f, H * 0.19f, 46 * s, g.banner.c_str(), rgba(240, 228, 200, a), 1);
        ornament(r, W * 0.5f, H * 0.19f + 58 * s, 260 * s * a, s);
    }
    if (g.victoryTime > 0) {
        float a = saturate(g.victoryTime) * saturate((5.0f - g.victoryTime) * 2.0f);
        r.rect(0, H * 0.37f, W, 100 * s, rgba(0, 0, 0, 0.55f * a));
        r.text(W * 0.5f, H * 0.37f + 20 * s, 58 * s, g.victory.c_str(), rgba(236, 196, 96, a), 1);
    }
    if (!p.alive()) {
        float a = saturate((g.deathTime - 0.8f) / 1.2f);
        r.rect(0, H * 0.40f, W, 130 * s, rgba(0, 0, 0, 0.7f * a));
        r.text(W * 0.5f, H * 0.40f + 24 * s, 76 * s, "SEI CADUTO", rgba(150, 30, 28, a), 1);
    }
}

// Manda a capo il testo entro 'width'; restituisce le righe.
static std::vector<std::string> wrap(Renderer& r, float size, const std::string& text, float width) {
    std::vector<std::string> lines;
    std::string line, word;
    auto push = [&]() {
        if (word.empty()) return;
        const std::string joined = line.empty() ? word : line + " " + word;
        if (!line.empty() && r.textWidth(size, joined.c_str()) > width) {
            lines.push_back(line);
            line = word;
        } else {
            line = joined;
        }
        word.clear();
    };
    for (char c : text) {
        if (c == ' ') push();
        else word += c;
    }
    push();
    if (!line.empty()) lines.push_back(line);
    return lines;
}

static uint32_t speakerColor(const std::string& who, float a = 1.0f) {
    if (who == "Galileo") return rgba(150, 205, 255, a);
    if (who == "Kinzica") return rgba(255, 170, 120, a);
    if (who == "Il Conte") return rgba(235, 120, 110, a);
    if (who == "Il Pendente" || who == "Il Campione") return rgba(200, 160, 255, a);
    if (who == "Elia") return rgba(236, 210, 140, a);
    if (who == "Nina") return rgba(255, 214, 90, a);
    if (who == "Rosa" || who == "Rosa (un ricordo)") return rgba(255, 180, 200, a);
    if (who == "Bruno") return rgba(220, 190, 150, a);
    if (who == "Ada") return rgba(255, 190, 140, a);
    if (who == "Tommaso") return rgba(150, 220, 160, a);
    if (who == "Marta (radio)") return rgba(160, 230, 220, a);
    return rgba(170, 235, 200, a);
}

// Il file del ritratto di chi parla (assets\arte\ritratti), vuoto per la narrazione.
static const char* portraitName(const std::string& who) {
    static const char* names[][2] = {{"Elia", "elia"}, {"Nina", "nina"}, {"Marta", "marta"}, {"Ghelardi", "marta"},
                                     {"Galileo", "galileo"}, {"Kinzica", "kinzica"}, {"Il Conte", "ugolino"},
                                     {"Ada", "ada"}, {"Tommaso", "tommaso"}, {"Bruno", "bruno"}, {"Rosa", "rosa"}};
    for (const auto& n : names)
        if (who.rfind(n[0], 0) == 0) return n[1];   // anche «Marta (radio)» e «Rosa (un ricordo)»
    return "";
}

static void dialogScreen(Game& g, Renderer& r, float s) {
    const float W = (float)g.screenW, H = (float)g.screenH;
    const DialogLine& line = g.dialog.lines[g.dialogLine];
    float boxW = 900 * s, x = (W - boxW) * 0.5f;
    const float y = H - 210 * s;
    // Il ritratto, se c'e, sta a sinistra del riquadro, che si sposta per fargli posto.
    const char* face = portraitName(line.who);
    const int portrait = face[0] ? r.art(std::string("ritratti\\") + face, true) : -1;
    int pw = 0, ph = 0;
    if (r.artSize(portrait, pw, ph)) {
        float h = 330 * s, w = h * pw / ph;
        if (w > 270 * s) w = 270 * s, h = w * ph / pw;
        x = maxf(x, w + 24 * s);
        boxW = minf(boxW, W - x - 12 * s);
        r.picture(portrait, x - w - 10 * s, y + 170 * s - h, w, h, 0, 0, 1, 1, 1.0f);
    }
    r.rect(x, y, boxW, 170 * s, rgba(8, 7, 8, 0.86f));
    ornament(r, x + boxW * 0.5f, y, boxW * 0.49f, s);
    const std::string who = line.who;
    if (!who.empty()) r.text(x + 34 * s, y + 14 * s, 27 * s, line.who, speakerColor(who));
    const float size = 23 * s;
    const uint32_t color = who.empty() ? rgba(200, 195, 215) : rgba(235, 230, 220);
    float ly = y + (who.empty() ? 34.0f : 54.0f) * s;
    for (const std::string& l : wrap(r, size, line.text, boxW - 68 * s)) {
        r.text(x + 34 * s, ly, size, l.c_str(), color);
        ly += 29 * s;
    }
    const bool choosing = g.dialogLine >= (int)g.dialog.lines.size() - 1 && !g.dialog.options.empty();
    if (!choosing) {
        r.text(x + boxW - 26 * s, y + 140 * s, 17 * s, "Invio per continuare   ·   Esc per saltare", rgba(170, 160, 140, 0.8f), 2);
        return;
    }
    r.text(x + boxW - 26 * s, y + 140 * s, 17 * s, "W/S o mouse per scegliere   ·   Invio per confermare", rgba(170, 160, 140, 0.8f), 2);
    const std::vector<MenuRect> rects = g.menuRects((int)g.dialog.options.size());
    for (int i = 0; i < (int)g.dialog.options.size(); i++) {
        const MenuRect& m = rects[i];
        const DialogOption& o = g.dialog.options[i];
        const bool sel = i == g.menuSel;
        r.rect(m.x, m.y + 2 * s, m.w, m.h - 4 * s, sel ? rgba(120, 82, 28, 0.90f) : rgba(10, 9, 10, 0.82f));
        const uint32_t c = !o.enabled ? rgba(130, 120, 112) : sel ? rgba(255, 236, 190) : rgba(215, 208, 196);
        r.text(W * 0.5f, m.y + 9 * s, 22 * s, o.label.c_str(), c, 1);
    }
}

static void noteScreen(Game& g, Renderer& r, float s) {
    const float W = (float)g.screenW, H = (float)g.screenH;
    const NoteText& note = noteText(g.openNote);
    r.rect(0, 0, W, H, rgba(0, 0, 0, 0.62f));
    const float boxW = 700 * s, x = (W - boxW) * 0.5f;
    const std::vector<std::string> lines = wrap(r, 24 * s, note.body, boxW - 90 * s);
    const float boxH = (150 + lines.size() * 33.0f) * s, y = (H - boxH) * 0.5f;
    r.rect(x, y, boxW, boxH, rgba(228, 214, 180, 0.97f));
    r.rect(x + 14 * s, y + 14 * s, boxW - 28 * s, 2 * s, rgba(90, 60, 30, 0.7f));
    r.rect(x + 14 * s, y + boxH - 16 * s, boxW - 28 * s, 2 * s, rgba(90, 60, 30, 0.7f));
    r.text(W * 0.5f, y + 32 * s, 34 * s, note.title, rgba(70, 40, 18), 1, false);
    float ly = y + 96 * s;
    for (const std::string& l : lines) {
        r.text(x + 45 * s, ly, 24 * s, l.c_str(), rgba(45, 34, 24), 0, false);
        ly += 33 * s;
    }
    r.text(W * 0.5f, y + boxH + 14 * s, 19 * s, "Invio per chiudere", rgba(220, 212, 196, 0.9f), 1);
}

static void introScreen(Game& g, Renderer& r, float s) {
    const float W = (float)g.screenW, H = (float)g.screenH;
    const IntroShot& shot = introShots()[g.introShot];
    // La tavola disegnata dell'inquadratura, se c'e, copre la scena e si avvicina piano.
    static const char* panels[] = {"01_luminara", "02_pendolo", "03_prova", "03_prova", "04_conferma", "05_2117", "06_risveglio"};
    const int panel = g.introShot < 7 ? r.art(std::string("intro\\") + panels[g.introShot], false) : -1;
    int pw = 0, ph = 0;
    if (r.artSize(panel, pw, ph)) {
        const float zoom = 1.0f + 0.06f * saturate(g.introTime / shot.duration);
        // una tavola quasi quadrata o verticale si mostra intera, per non tagliare le teste
        const float cover = (pw > ph * 1.45f ? maxf(W / pw, H / ph) : minf(W / pw, H / ph)) * zoom;
        const float w = pw * cover, h = ph * cover;
        r.rect(0, 0, W, H, rgba(0, 0, 0, 1));
        r.picture(panel, (W - w) * 0.5f, (H - h) * 0.5f, w, h, 0, 0, 1, 1, 1.0f);
        r.rect(0, H - 150 * s, W, 150 * s, rgba(0, 0, 0, 0.74f));   // solo un velo sotto le parole
    } else {
        // Bande nere da film.
        r.rect(0, 0, W, 76 * s, rgba(0, 0, 0, 1));
        r.rect(0, H - 150 * s, W, 150 * s, rgba(0, 0, 0, 1));
    }
    const float a = saturate(g.introTime * 2.0f) * saturate((shot.duration - g.introTime) * 3.0f);
    const bool countdown = g.introShot == kIntroBlast;
    // Il lampo dell'esplosione.
    if (countdown) r.rect(0, 0, W, H, rgba(255, 250, 235, saturate(1.0f - g.introTime * 0.8f)));
    if (countdown) {
        r.text(W * 0.5f, H * 0.30f, 130 * s, shot.text, rgba(255, 214, 140, saturate(g.introTime * 1.5f)), 1);
    } else {
        float ly = H - 124 * s;
        if (shot.who[0]) {
            r.text(W * 0.5f, ly - 6 * s, 24 * s, shot.who, speakerColor(shot.who, a), 1);
            ly += 26 * s;
        }
        for (const std::string& l : wrap(r, 27 * s, shot.text, W * 0.74f)) {
            r.text(W * 0.5f, ly, 27 * s, l.c_str(), rgba(236, 230, 218, a), 1);
            ly += 34 * s;
        }
    }
    r.text(W - 30 * s, 28 * s, 18 * s, "Invio: avanti   ·   Esc: salta", rgba(170, 160, 140, 0.8f), 2);
}

static void endingScreen(Game& g, Renderer& r, float s) {
    const float W = (float)g.screenW, H = (float)g.screenH;
    const std::vector<std::string> lines = endingLines((Ending)g.story.ending, g.story);
    // Fondo scuro che si addensa, perché le parole si leggano sopra l'alba.
    r.rect(0, 0, W, H, rgba(0, 0, 0, 0.45f * saturate((g.endTime - 1.5f) / 3.0f)));
    float y = H * 0.09f;
    for (int i = 0; i < (int)lines.size(); i++) {
        const float a = saturate((g.endTime - 3.0f - i * 2.4f) / 1.2f);
        for (const std::string& l : wrap(r, 29 * s, lines[i], W * 0.78f)) {
            if (a > 0) r.text(W * 0.5f, y, 29 * s, l.c_str(), rgba(255, 244, 222, a), 1);
            y += 36 * s;
        }
        y += 12 * s;
    }
    const float done = 3.0f + lines.size() * 2.4f;
    const float a = saturate((g.endTime - done) / 1.5f);
    if (a > 0) {
        r.text(W * 0.5f, H * 0.70f, 24 * s, "Finale", rgba(200, 180, 140, a), 1);
        r.text(W * 0.5f, H * 0.70f + 28 * s, 62 * s, endingName((Ending)g.story.ending), rgba(255, 226, 160, a), 1);
        ornament(r, W * 0.5f, H * 0.70f + 106 * s, 230 * s, s);
        std::string stats = "Cadute: " + std::to_string(g.deaths) + "     Tempo: " + std::to_string((int)(g.playTime / 60)) +
                            " min     Livello: " + std::to_string(g.level());
        r.text(W * 0.5f, H * 0.70f + 120 * s, 22 * s, stats.c_str(), rgba(255, 244, 222, a), 1);
    }
    if (g.endTime > done + 3.0f) r.text(W * 0.5f, H - 40 * s, 20 * s, "Premi Invio per tornare al titolo", rgba(255, 244, 222, 0.85f), 1);
}
}  // namespace

// ---------------------------------------------------------------- La carta di Pisa

enum MarkKind { MARK_GOAL, MARK_PERSON, MARK_LIGHT, MARK_ECHOES };
struct MapMark {
    Vec3 pos;
    const char* label;
    int kind;
};

// Che cosa segnare: dove va la storia, chi ti aspetta (solo chi hai gia conosciuto), che cosa hai lasciato in giro.
static std::vector<MapMark> mapMarks(const Game& g) {
    std::vector<MapMark> v;
    const World& w = g.world;
    auto arena = [&](int i, const char* label) { v.push_back({{w.arenas[i].x, 0, w.arenas[i].z}, label, MARK_GOAL}); };
    if (g.defending) v.push_back({w.kinzicaSpot, "Kinzica", MARK_GOAL});
    else if (!g.bossDead[0]) arena(0, "Il Ponte");
    else if (!g.bossDead[1] || !g.bossDead[2] || !g.story.voices()) {
        if (!g.bossDead[1]) arena(1, "La Promessa");
        if (!g.bossDead[2]) arena(2, "Il Ferro");
        if (!g.story.voices())
            v.push_back(g.story.ada == AD_NONE ? MapMark{w.adaSpot, "Le Voci", MARK_GOAL}
                        : g.story.ada == AD_ASKED ? MapMark{w.tommasoSpot, "Tommaso", MARK_GOAL} : MapMark{w.adaSpot, "Ada", MARK_GOAL});
    } else if (!g.bossDead[3] || g.story.count == CT_NONE) arena(3, "La Muda");
    else if (!g.bossDead[4]) arena(4, "La Torre");
    else v.push_back({w.bellPos, "Il Pendolo", MARK_GOAL});

    if (g.story.bruno != BR_NONE) v.push_back({w.brunoSpot, "Bruno", MARK_PERSON});
    if (g.story.bruno == BR_ASKED)
        for (int i = 0; i < 4; i++)
            if (!((g.story.lumini >> i) & 1u)) v.push_back({w.brunoLights[i], "", MARK_LIGHT});
    if (g.story.ada == AD_TRUTH || g.story.ada == AD_LIE) v.push_back({g.story.ada == AD_TRUTH ? w.tommasoSpot : w.adaSpot, "Ada", MARK_PERSON});
    if (g.dropActive) v.push_back({g.dropPos, "I tuoi echi", MARK_ECHOES});
    return v;
}

static void diamond(Renderer& r, float x, float y, float size, uint32_t color) {
    r.triangle(x, y - size, x + size, y, x - size, y, color);
    r.triangle(x, y + size, x - size, y, x + size, y, color);
}

static void dot(Renderer& r, float x, float y, float radius, uint32_t color) {
    for (int i = 0; i < 12; i++) {
        const float a = TAU * i / 12, b = TAU * (i + 1) / 12;
        r.triangle(x, y, x + std::cos(a) * radius, y + std::sin(a) * radius, x + std::cos(b) * radius, y + std::sin(b) * radius, color);
    }
}

static void mapScreen(Game& g, Renderer& r, float s) {
    if (!r.hasUiImage()) {
        const MapImage img = paintMap(g.world.map);
        r.setUiImage(img.px.data(), MapImage::kW, MapImage::kH);
    }
    const float W = (float)g.screenW, H = (float)g.screenH;
    const MenuRect m = g.mapRect();
    r.rect(0, 0, W, H, rgba(6, 5, 5, 0.82f));
    r.rect(m.x - 4 * s, m.y - 4 * s, m.w + 8 * s, m.h + 8 * s, rgba(96, 72, 44));
    r.image(m.x, m.y, m.w, m.h, 0, 0, 1, 1, rgba(255, 255, 255));

    static const struct {
        float x, z;
        const char* name;
    } places[] = {{-520, 735, "Piazza dei Miracoli"}, {-408, 815, "Torre"},          {-95, 420, "Piazza dei Cavalieri"},
                  {62, 205, "Borgo Stretto"},         {62, 112, "Vettovaglie"},       {-405, 262, "Via Santa Maria"},
                  {-285, 40, "Lungarno Pacinotti"},   {-215, -66, "Lungarno Gambacorti"}, {92, -14, "Ponte di Mezzo"},
                  {-30, -112, "Logge di Banchi"},     {-365, -118, "La Spina"},       {-700, -385, "San Paolo a Ripa"},
                  {-880, -262, "Cittadella"},         {430, -455, "Giardino Scotto"}, {-60, -265, "Corso Italia"}};
    for (const auto& p : places) {
        float x, y;
        if (g.mapPoint({p.x, 0, p.z}, x, y)) r.text(x, y - 7 * s, 14 * s, p.name, rgba(52, 34, 20), 1, false);
    }

    // I lumini: accesi d'oro, quelli ancora da trovare appena accennati.
    const bool travel = g.mode == M_TRAVEL;
    for (int k = 0, row = 0; k < (int)g.world.lanterns.size(); k++) {
        float x, y;
        const bool lit = (g.lanternMask & (1u << k)) != 0;
        const bool chosen = lit && travel && row == g.menuSel;
        if (lit) row++;
        if (!g.mapPoint(g.world.lanterns[k].pos, x, y)) continue;
        if (!lit) {
            dot(r, x, y, 3.5f * s, rgba(70, 52, 36, 0.75f));
            continue;
        }
        if (chosen) dot(r, x, y, (12.0f + 2.0f * std::sin(g.time * 5.0f)) * s, rgba(255, 255, 255, 0.85f));
        dot(r, x, y, 7 * s, rgba(50, 30, 12));
        dot(r, x, y, 5 * s, rgba(255, 196, 60));
        if (chosen) r.text(x, y + 14 * s, 17 * s, g.world.lanterns[k].name, rgba(255, 244, 214), 1);
    }

    for (const MapMark& k : mapMarks(g)) {
        float x, y;
        if (!g.mapPoint(k.pos, x, y)) continue;
        if (k.kind == MARK_GOAL) {
            const float size = (10.0f + 1.5f * std::sin(g.time * 4.0f)) * s;
            diamond(r, x, y, size + 2.5f * s, rgba(40, 8, 6));
            diamond(r, x, y, size, rgba(214, 56, 40));
        } else if (k.kind == MARK_LIGHT) {
            dot(r, x, y, 5.5f * s, rgba(40, 20, 40));
            dot(r, x, y, 4 * s, rgba(255, 150, 190));
        } else {
            diamond(r, x, y, 8.5f * s, rgba(10, 24, 30));
            diamond(r, x, y, 6 * s, k.kind == MARK_ECHOES ? rgba(160, 235, 255) : rgba(90, 200, 130));
        }
        if (k.label[0]) r.text(x, y - 27 * s, 17 * s, k.label, k.kind == MARK_GOAL ? rgba(255, 214, 190) : rgba(226, 246, 230), 1);
    }

    // Tu: una punta che guarda dove guardi.
    float px, py;
    if (g.mapPoint(g.player().pos, px, py)) {
        const float fx = std::sin(g.player().yaw), fy = -std::cos(g.player().yaw);
        auto arrow = [&](float k, uint32_t color) {
            r.triangle(px + fx * 13 * k, py + fy * 13 * k, px - fx * 8 * k - fy * 8 * k, py - fy * 8 * k + fx * 8 * k, px - fx * 3 * k, py - fy * 3 * k, color);
            r.triangle(px + fx * 13 * k, py + fy * 13 * k, px - fx * 3 * k, py - fy * 3 * k, px - fx * 8 * k + fy * 8 * k, py - fy * 8 * k - fx * 8 * k, color);
        };
        arrow(1.45f * s, rgba(20, 10, 6));
        arrow(1.0f * s, rgba(255, 250, 235));
    }

    r.text(m.x + m.w * 0.5f, 14 * s, 30 * s, travel ? "Viaggia" : "Pisa", rgba(236, 200, 120), 1);
    r.text(m.x + 4 * s, m.y + m.h + 6 * s, 14 * s, "© OpenStreetMap contributors", rgba(190, 180, 160, 0.8f));
    r.text(m.x + m.w - 4 * s, m.y + m.h + 6 * s, 15 * s,
           travel ? "Invio o click: vai   ·   Esc: indietro"
                  : g.story.bruno == BR_ASKED ? "Rosso: la storia  ·  Verde: chi conosci  ·  Oro: lumini  ·  Rosa: i lumini di Rosa  ·  M: chiudi"
                                              : "Rosso: la storia   ·   Verde: chi conosci   ·   Oro: lumini   ·   M: chiudi",
           rgba(215, 205, 185), 2);
}

void drawHud(Game& g, Renderer& r) {
    float s = g.screenH / 720.0f;
    float W = (float)g.screenW, H = (float)g.screenH;
    bool titleLike = g.titleBackdrop();
    if (g.photoCam) return;

    switch (g.mode) {
    case M_TITLE:
        r.rectGradient(0, 0, W * 0.5f, H, rgba(0, 0, 0, 0.15f), rgba(0, 0, 0, 0.5f));
        r.rectGradient(W * 0.5f, 0, W * 0.5f, H, rgba(0, 0, 0, 0.5f), rgba(0, 0, 0, 0.15f));
        r.text(W * 0.5f, H * 0.13f, 126 * s, "VESPRO", rgba(236, 200, 120), 1);
        ornament(r, W * 0.5f, H * 0.13f + 148 * s, 270 * s, s);
        r.text(W * 0.5f, H * 0.13f + 162 * s, 33 * s, "L'Ora Pendente", rgba(228, 220, 205), 1);
        r.text(W - 24 * s, H - 34 * s, 17 * s, "Mappa di Pisa © OpenStreetMap contributors", rgba(200, 195, 185, 0.75f), 2);
        menu(g, r, s);
        break;
    case M_PLAY:
        playHud(g, r, s);
        break;
    case M_PAUSE:
    case M_OPTIONS:
    case M_GRAPHICS:
    case M_CONTROLS:
    case M_TECHNIQUES: {
        if (!titleLike && !g.helpPage()) playHud(g, r, s);
        // Le opzioni lasciano intravedere la scena per confrontare l'effetto grafico.
        r.rect(0, 0, W, H, rgba(0, 0, 0, g.optionPage() ? 0.12f : 0.68f));
        if (g.optionPage()) r.rect(W * 0.5f - 300 * s, 0, 600 * s, H, rgba(0, 0, 0, 0.66f));
        const char* title = g.mode == M_PAUSE ? "Pausa" : g.mode == M_OPTIONS ? "Opzioni" : g.mode == M_GRAPHICS ? "Effetti grafici" : g.mode == M_CONTROLS ? "Comandi" : "Tecniche";
        r.text(W * 0.5f, 34 * s, 46 * s, title, rgba(236, 200, 120), 1);
        ornament(r, W * 0.5f, 90 * s, 200 * s, s);
        if (g.mode == M_CONTROLS) controlsPage(g, r, s);
        if (g.mode == M_TECHNIQUES) techniquesPage(g, r, s);
        menu(g, r, s);
        break;
    }
    case M_MAP:
        mapScreen(g, r, s);
        break;
    case M_TRAVEL:
        mapScreen(g, r, s);
        menu(g, r, s);
        break;
    case M_LANTERN:
    case M_LEVELUP: {
        r.rect(W * 0.5f - 290 * s, H * 0.13f, 580 * s, H * 0.74f, rgba(8, 7, 7, 0.82f));
        const char* title = g.mode == M_LANTERN ? g.world.lanterns[g.curLantern].name : "Potenzia";
        r.text(W * 0.5f, H * 0.13f + 22 * s, 36 * s, title, rgba(236, 200, 120), 1);
        ornament(r, W * 0.5f, H * 0.13f + 70 * s, 220 * s, s);
        std::string info = "Livello " + std::to_string(g.level()) + "     Echi " + std::to_string(g.echoes);
        if (g.mode == M_LEVELUP) info += "     Costo " + std::to_string(g.levelCost());
        r.text(W * 0.5f, H * 0.13f + 88 * s, 23 * s, info.c_str(), rgba(215, 240, 250), 1);
        menu(g, r, s);
        break;
    }
    case M_ENDING:
        endingScreen(g, r, s);
        break;
    case M_INTRO:
        introScreen(g, r, s);
        break;
    case M_DIALOG:
        dialogScreen(g, r, s);
        break;
    case M_NOTE:
        noteScreen(g, r, s);
        break;
    case M_JOURNAL:
        r.rect(0, 0, W, H, rgba(0, 0, 0, 0.72f));
        r.text(W * 0.5f, 34 * s, 46 * s, "Diario", rgba(236, 200, 120), 1);
        ornament(r, W * 0.5f, 90 * s, 200 * s, s);
        r.text(W * 0.5f, H - 40 * s, 19 * s,
               ("Frammenti di memoria: " + std::to_string((int)g.menuItems().size() - 1) + " di " + std::to_string((int)NT_COUNT)).c_str(),
               rgba(200, 190, 170), 1);
        menu(g, r, s);
        break;
    }
    // Battute al volo, senza fermare il gioco.
    if (g.barkTime > 0 && g.mode == M_PLAY && g.player().alive()) {
        const float a = saturate(g.barkTime * 2.0f);
        const float y = g.activeBoss >= 0 ? H - 190 * s : H - 196 * s;
        const std::vector<std::string> lines = wrap(r, 22 * s, g.barkWho + ":  " + g.barkText, minf(W * 0.72f, 1050 * s));
        float wide = 0;
        for (const std::string& l : lines) wide = maxf(wide, r.textWidth(22 * s, l.c_str()));
        const float top = y - (lines.size() - 1) * 28 * s - (g.memory ? 40 * s : 0.0f);
        r.rect(W * 0.5f - wide * 0.5f - 18 * s, top - 6 * s, wide + 36 * s, 34 * s + (lines.size() - 1) * 28 * s, rgba(8, 7, 8, 0.65f * a));
        for (size_t i = 0; i < lines.size(); i++) r.text(W * 0.5f, top - 1 * s + i * 28 * s, 22 * s, lines[i].c_str(), speakerColor(g.barkWho, a), 1);
    }

    if (g.toastTime > 0 && g.mode != M_TITLE && g.mode != M_ENDING && g.mode != M_INTRO && g.mode != M_DIALOG)
        r.text(W * 0.5f, H * 0.733f, 23 * s, g.toast.c_str(), rgba(240, 232, 210, saturate(g.toastTime * 2)), 1);
}
