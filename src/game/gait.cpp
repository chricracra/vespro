#include "gait.h"
#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <vector>
#include "../core/math.h"
#include "../core/util.h"

namespace {

constexpr int kSamples = 64;
using Angles = std::array<float, CH_COUNT>;

struct Cycle {
    std::vector<Angles> samples;
    Angles mean{};
    float lift = 0;   // di quanto alzare il bacino registrato perche i piedi non entrino nel terreno
    float travel = 1.5f;   // metri per ciclo fatti dal piede d'appoggio
    bool ok = false;
    float at(int ch, float t) const {   // t in [0, 1)
        const float x = (t - std::floor(t)) * kSamples;
        const int i = (int)x % kSamples, j = (i + 1) % kSamples;
        return lerpf(samples[i][ch], samples[j][ch], x - std::floor(x));
    }
} gWalk, gRun;

// ---- I piedi dello scheletro di gioco (scala 1): punto piu basso di tallone e punta rispetto al bacino.
Vec3 lowestOfFoot(float hipPitch, float hipRoll, float knee) {
    const Mat4 leg = rotX(knee * DEG) * translation({0, -0.46f, 0}) * rotZ(hipRoll * DEG) * rotX(hipPitch * DEG);
    const Vec3 heel = transformPoint({0, -0.50f, -0.10f}, leg), toe = transformPoint({0, -0.50f, 0.18f}, leg);
    return heel.y < toe.y ? heel : toe;
}
// Valore di HIPY per cui il piede piu basso tocca terra (il bacino sta a 0.96 + HIPY).
float groundedHips(const float* a) {
    return -minf(lowestOfFoot(a[HRP], a[HRR], a[KNR]).y, lowestOfFoot(a[HLP], a[HLR], a[KNL]).y) - 0.96f;
}

// ---- Lettura del BVH: gerarchia, rotazioni per fotogramma, posizione delle articolazioni.
struct Joint {
    std::string name;
    int parent = -1;
    float off[3] = {};
    std::vector<std::string> channels;
};
struct M3 {
    float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
};
M3 mul(const M3& a, const M3& b) {
    M3 r;
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) r.m[i][j] = a.m[i][0] * b.m[0][j] + a.m[i][1] * b.m[1][j] + a.m[i][2] * b.m[2][j];
    return r;
}
M3 axisRotation(char axis, float degrees) {
    const float a = degrees * DEG, c = std::cos(a), s = std::sin(a);
    const int i = axis == 'X' ? 1 : axis == 'Y' ? 2 : 0, j = axis == 'X' ? 2 : axis == 'Y' ? 0 : 1;
    M3 r;
    r.m[i][i] = c;
    r.m[j][j] = c;
    r.m[i][j] = -s;
    r.m[j][i] = s;
    return r;
}
Vec3 apply(const M3& m, const float v[3]) {
    return {m.m[0][0] * v[0] + m.m[0][1] * v[1] + m.m[0][2] * v[2], m.m[1][0] * v[0] + m.m[1][1] * v[1] + m.m[1][2] * v[2],
            m.m[2][0] * v[0] + m.m[2][1] * v[1] + m.m[2][2] * v[2]};
}

struct Motion {
    std::vector<Joint> joints;
    std::vector<std::vector<Vec3>> frames;   // posizioni delle articolazioni
    float frameTime = 1.0f / 120.0f;
    int index(const char* name) const {
        for (size_t i = 0; i < joints.size(); i++)
            if (joints[i].name == name) return (int)i;
        return -1;
    }
};

bool readMotion(const std::wstring& path, Motion& out) {
    FILE* f = _wfopen(path.c_str(), L"rb");
    if (!f) return false;
    std::string text;
    char buffer[65536];
    for (size_t n; (n = fread(buffer, 1, sizeof(buffer), f)) > 0;) text.append(buffer, n);
    fclose(f);
    std::istringstream in(text);
    std::string word;
    std::vector<int> stack;
    int last = -1;
    while (in >> word && word != "MOTION") {
        if (word == "ROOT" || word == "JOINT") {
            Joint j;
            in >> j.name;
            j.parent = stack.empty() ? -1 : stack.back();
            last = (int)out.joints.size();
            out.joints.push_back(j);
        } else if (word == "End") {   // "End Site { OFFSET x y z }": non serve
            while (in >> word && word != "}") {}
        } else if (word == "{") {
            stack.push_back(last);
        } else if (word == "}") {
            if (stack.empty()) return false;
            stack.pop_back();
        } else if (word == "OFFSET" && last >= 0) {
            in >> out.joints[last].off[0] >> out.joints[last].off[1] >> out.joints[last].off[2];
        } else if (word == "CHANNELS" && last >= 0) {
            int n = 0;
            in >> n;
            for (int i = 0; i < n && i < 6; i++) {
                in >> word;
                out.joints[last].channels.push_back(word);
            }
        }
    }
    int count = 0;
    in >> word >> count >> word >> word >> out.frameTime;   // "Frames: n  Frame Time: t"
    if (out.joints.empty() || count < 40 || count > 20000 || out.frameTime <= 0) return false;
    for (int k = 0; k < count; k++) {
        std::vector<Vec3> p(out.joints.size());
        std::vector<M3> global(out.joints.size());
        for (size_t i = 0; i < out.joints.size(); i++) {
            const Joint& j = out.joints[i];
            M3 local;
            float move[3] = {j.off[0], j.off[1], j.off[2]};
            for (const std::string& c : j.channels) {
                float v = 0;
                if (!(in >> v)) return false;
                if (c.find("position") != std::string::npos) move[c[0] - 'X'] = v;
                else local = mul(local, axisRotation(c[0], v));
            }
            if (j.parent < 0) {
                p[i] = {move[0], move[1], move[2]};
                global[i] = local;
            } else {
                p[i] = p[j.parent] + apply(global[j.parent], move);
                global[i] = mul(global[j.parent], local);
            }
        }
        out.frames.push_back(std::move(p));
    }
    return true;
}

// ---- Dalle posizioni agli angoli dello scheletro di gioco, poi un ciclo di passo che si richiude.
bool buildCycle(const Motion& m, Cycle& out) {
    const char* names[] = {"Hips",     "LeftUpLeg", "LeftLeg",      "LeftFoot",  "RightUpLeg", "RightLeg",     "RightFoot",
                           "Neck1",    "LeftArm",   "LeftForeArm",  "LeftHand",  "RightArm",   "RightForeArm", "RightHand"};
    enum { HIPS, LUP, LLEG, LFOOT, RUP, RLEG, RFOOT, NECK, LARM, LFORE, LHAND, RARM, RFORE, RHAND, COUNT };
    int id[COUNT];
    for (int i = 0; i < COUNT; i++)
        if ((id[i] = m.index(names[i])) < 0) return false;
    const int frames = (int)m.frames.size();
    Vec3 travel = m.frames.back()[id[HIPS]] - m.frames.front()[id[HIPS]];
    travel.y = 0;
    if (length(travel) < 1e-3f) return false;
    const Vec3 ahead = normalize(travel), up(0, 1, 0);
    float height = 0;
    for (const auto& p : m.frames) height += p[id[HIPS]].y - minf(p[id[LFOOT]].y, p[id[RFOOT]].y);
    height /= frames;

    std::vector<Angles> all(frames);
    float meanHips = 0;
    for (const auto& p : m.frames) meanHips += p[id[HIPS]].y / frames;
    for (int k = 0; k < frames; k++) {
        const std::vector<Vec3>& p = m.frames[k];
        auto at = [&](int i) { return p[id[i]]; };
        Vec3 right = at(RUP) - at(LUP);
        right = right - ahead * dot(right, ahead);
        right.y = 0;
        right = normalize(right);
        auto forwardAngle = [&](const Vec3& v) { return std::atan2(dot(v, ahead), -dot(v, up)) / DEG; };
        auto sideAngle = [&](const Vec3& v) { return std::atan2(dot(v, right), -dot(v, up)) / DEG; };
        auto bend = [&](const Vec3& a, const Vec3& b) { return std::acos(clampf(dot(normalize(a), normalize(b)), -1.0f, 1.0f)) / DEG; };
        Angles a{};
        const Vec3 spine = at(NECK) - at(HIPS);
        a[TORSOP] = std::atan2(dot(spine, ahead), dot(spine, up)) / DEG;
        const Vec3 shoulders = at(RARM) - at(LARM), hips = at(RUP) - at(LUP);
        auto turn = [&](const Vec3& v) { return std::atan2(dot(v, ahead), dot(v, right)) / DEG; };
        a[TORSOY] = -(turn(shoulders) - turn(hips));
        a[HRP] = -forwardAngle(at(RLEG) - at(RUP));
        a[HLP] = -forwardAngle(at(LLEG) - at(LUP));
        a[HRR] = sideAngle(at(RLEG) - at(RUP));
        a[HLR] = sideAngle(at(LLEG) - at(LUP));
        a[KNR] = bend(at(RLEG) - at(RUP), at(RFOOT) - at(RLEG));
        a[KNL] = bend(at(LLEG) - at(LUP), at(LFOOT) - at(LLEG));
        // Il braccio si misura rispetto al busto, che e gia inclinato.
        a[SRP] = -(forwardAngle(at(RFORE) - at(RARM)) + a[TORSOP]);
        a[SLP] = -(forwardAngle(at(LFORE) - at(LARM)) + a[TORSOP]);
        a[SRR] = sideAngle(at(RFORE) - at(RARM));
        a[SLR] = sideAngle(at(LFORE) - at(LARM));
        a[ELR] = -bend(at(RFORE) - at(RARM), at(RHAND) - at(RFORE));
        a[ELL] = -bend(at(LFORE) - at(LARM), at(LHAND) - at(LFORE));
        a[HIPY] = (at(HIPS).y - meanHips) / maxf(height, 1e-3f) * 0.92f;
        all[k] = a;
    }

    // Il ciclo: i due istanti, a un passo doppio di distanza, in cui gambe e braccia si somigliano di piu.
    static const int watched[] = {HRP, HLP, KNR, KNL, SRP, SLP};
    const int shortest = (int)(0.55f / m.frameTime), longest = (int)(1.45f / m.frameTime);
    float best = 1e30f;
    int start = -1, lag = 0;
    for (int l = shortest; l <= longest; l++)
        for (int s = 1; s + l + 1 < frames; s++) {
            float d = 0;
            for (int c : watched) {
                const float e = all[s][c] - all[s + l][c];
                const float speed = (all[s + 1][c] - all[s - 1][c]) - (all[s + l + 1][c] - all[s + l - 1][c]);
                d += e * e + 30.0f * speed * speed;
            }
            if (d < best) {
                best = d;
                start = s;
                lag = l;
            }
        }
    if (start < 0) return false;

    std::vector<Angles> cycle(kSamples);
    for (int i = 0; i < kSamples; i++) {
        const float t = (float)i / kSamples, x = start + t * lag;
        const int k = (int)x;
        for (int c = 0; c < CH_COUNT; c++) {
            const float v = lerpf(all[k][c], all[std::min(k + 1, frames - 1)][c], x - k);
            cycle[i][c] = v - (all[start + lag][c] - all[start][c]) * t;   // il giro si richiude senza scatti
        }
    }
    // Fase come nei passi calcolati: gamba destra tutta avanti a un quarto di giro.
    int forward = 0;
    for (int i = 1; i < kSamples; i++)
        if (cycle[i][HRP] < cycle[forward][HRP]) forward = i;
    out.samples.assign(kSamples, Angles{});
    out.mean = Angles{};
    for (int i = 0; i < kSamples; i++) {
        out.samples[i] = cycle[(i + forward - kSamples / 4 + 2 * kSamples) % kSamples];
        for (int c = 0; c < CH_COUNT; c++) out.mean[c] += out.samples[i][c] / kSamples;
    }
    out.lift = -1e9f;
    for (const Angles& s : out.samples) out.lift = maxf(out.lift, groundedHips(s.data()) - s[HIPY]);
    // Strada fatta dal piede d'appoggio in un ciclo: da confrontare col passo della simulazione.
    float travelled = 0;
    for (int i = 0; i < kSamples; i++) {
        const Angles &a = out.samples[i], &b = out.samples[(i + 1) % kSamples];
        const Vec3 r = lowestOfFoot(a[HRP], a[HRR], a[KNR]), l = lowestOfFoot(a[HLP], a[HLR], a[KNL]);
        const bool right = r.y < l.y;
        const Vec3 next = right ? lowestOfFoot(b[HRP], b[HRR], b[KNR]) : lowestOfFoot(b[HLP], b[HLR], b[KNL]);
        travelled += maxf(0.0f, (right ? r.z : l.z) - next.z);
    }
    out.travel = maxf(travelled, 0.5f);
    out.ok = true;
    logf("Passo registrato: %.2f s per ciclo, %.2f m percorsi dal piede d'appoggio, bacino alzato di %.3f m", lag * m.frameTime,
         travelled, out.lift);
    return true;
}

}  // namespace

bool loadGait(const std::wstring& assetDir) {
    Motion walk, run;
    const bool ok = readMotion(assetDir + L"\\anim\\walk.bvh", walk) && buildCycle(walk, gWalk) &&
                    readMotion(assetDir + L"\\anim\\run.bvh", run) && buildCycle(run, gRun);
    if (!ok) logf("Passi registrati non disponibili (assets\\anim)");
    return ok;
}

bool gaitReady() { return gWalk.ok && gRun.ok; }

void applyGait(Pose& pose, float phase, float speed, bool armed, bool shield, bool blocking, bool crouching, float weight, float maxKnee) {
    if (!gaitReady()) return;
    const float t = phase / TAU, run = smooth01((std::fabs(speed) - 2.4f) / 2.2f);
    auto value = [&](int c) { return lerpf(gWalk.at(c, t), gRun.at(c, t), run); };
    auto mean = [&](int c) { return lerpf(gWalk.mean[c], gRun.mean[c], run); };
    Pose target = pose;
    for (int c : {KNR, KNL}) target.a[c] = minf(value(c), maxKnee);
    // Al passo la falcata si allunga fino a quella della simulazione, cosi i piedi non pattinano.
    const float stretch = lerpf(clampf((1.35f + 0.3f * std::fabs(speed)) / gWalk.travel, 0.85f, 1.25f), 1.0f, run);
    for (int c : {HRP, HLP}) target.a[c] = mean(c) + (value(c) - mean(c)) * stretch;
    for (int c : {HRR, HLR}) target.a[c] = 0.5f * (pose.a[c] + value(c));
    // Guardia e accovacciato aggiungono alle gambe le stesse flessioni delle pose calcolate.
    if (blocking) {
        target.a[KNR] += 15;
        target.a[KNL] += 15;
    }
    if (crouching) {
        target.a[HRP] -= 46;
        target.a[KNR] += 66;
        target.a[HLP] -= 30;
        target.a[KNL] += 62;
    }
    // Al passo il bacino segue i piedi (toccano sempre); di corsa segue il rimbalzo registrato, con la fase di volo.
    const float grounded = groundedHips(target.a), running = gRun.at(HIPY, t) + gRun.lift;
    target.a[HIPY] = lerpf(grounded, running, (blocking || crouching) ? 0.0f : run);
    target.a[TORSOP] = pose.a[TORSOP] + 0.8f * value(TORSOP);
    target.a[TORSOY] = pose.a[TORSOY] + value(TORSOY);
    auto arm = [&](bool busy, int shoulderPitch, int shoulderRoll, int elbow) {
        if (blocking) return;   // in parata le braccia restano ferme dove sono
        for (int c : {shoulderPitch, elbow}) target.a[c] = busy ? pose.a[c] + (value(c) - mean(c)) * 0.45f : value(c);
        if (!busy) target.a[shoulderRoll] = 0.5f * (pose.a[shoulderRoll] + value(shoulderRoll));
    };
    arm(armed, SRP, SRR, ELR);
    arm(shield, SLP, SLR, ELL);
    for (int c = 0; c < CH_COUNT; c++) pose.a[c] = lerpf(pose.a[c], target.a[c], weight);
}