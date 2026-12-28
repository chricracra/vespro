// Le inquadrature delle scene: la camera si mette dove i protagonisti si vedono, non dove capita.
#include "world.h"

bool World::openEye(const Vec3& eye) const {
    const P2 p(eye);
    return map.buildingAt(p) < 0 && (!map.inWater(p) || map.onBridge(p, -0.3f)) && !solidAt(eye, 0.35f, true) && distXZ(eye, wreck) > 2.6f;
}

bool World::sees(const Vec3& eye, const Vec3& target) const {
    const Vec3 d = target - eye;
    const float len = length(d);
    const bool inside = distXZ(target, wreck) < 2.0f;   // si guarda proprio la macchina
    for (float s = 0.2f; s < len - 0.3f; s += 0.2f) {
        const Vec3 q = eye + d * (s / len);
        if (solidAt(q, 0.12f, true)) return false;
        if (!inside && q.y < 4.2f && distXZ(q, wreck) < 2.0f) return false;
    }
    return true;
}

float World::openBehind(const Vec3& eye, const Vec3& target) const {
    Vec3 d(target.x - eye.x, 0, target.z - eye.z);
    d = normalize(d);
    float s = 0.5f;
    for (; s < 18.0f; s += 0.5f) {
        const Vec3 q = Vec3(target.x, 1.6f, target.z) + d * s;
        if (solidAt(q, 0.25f, true) || map.buildingAt(P2(q)) >= 0) break;
    }
    return s;
}

Vec3 World::frameShot(const Vec3& target, const std::vector<Vec3>& subjects, float yaw, float dist, float height,
                      const std::vector<P2>& crowd, float* score, const Vec3* speaker, const Vec3* listener) const {
    static const float turns[] = {0, 0.25f, -0.25f, 0.5f, -0.5f, 0.8f, -0.8f, 1.15f, -1.15f, 1.55f, -1.55f, 2.1f, -2.1f, 2.7f, -2.7f, PI};
    Vec3 best = target + Vec3(0, 2.6f, 0) - yawDir(yaw) * 0.2f;
    float bestScore = -1e9f;
    for (float far_ : {1.0f, 0.82f, 1.2f, 0.62f, 1.55f})   // piu indietro, se da vicino ci si copre
        for (float turn : turns) {
            const Vec3 eye = target + yawDir(yaw + turn) * (dist * far_) + Vec3(0, height, 0);
            if (!openEye(eye)) continue;
            int seen = 0;
            for (const Vec3& s : subjects) {
                // Dentro il campo visivo (verticale 60 gradi), con un margine per teste ed elmi.
                const Vec3 f = normalize(target - eye), right = normalize(Vec3(f.z, 0, -f.x)), v = s - eye;
                const float z = dot(v, f);
                const float x = dot(v, right), y2 = dot(v, v) - z * z - x * x;
                const bool inFrame = z > 0.5f && std::fabs(x) < z * 0.72f && std::sqrt(maxf(0.0f, y2)) < z * 0.44f;
                bool visible = inFrame && sees(eye, s);                for (const P2& o : crowd) visible = visible && segDist(o, P2(s), P2(eye)) > 0.55f;
                seen += visible;
            }
            float value = seen * 100.0f + minf(openBehind(eye, target), 12.0f) - std::fabs(turn) * 5.0f - std::fabs(far_ - 1.0f) * 6.0f;
            // Nessuno davanti a un altro: due persone diverse devono stare in punti diversi dello schermo.
            bool covered = false;
            for (size_t i = 0; i < subjects.size(); i++)
                for (size_t j = i + 1; j < subjects.size(); j++) {
                    if (distXZ(subjects[i], subjects[j]) < 0.5f) continue;
                    const P2 a = norm2(P2(subjects[i]) - P2(eye)), b = norm2(P2(subjects[j]) - P2(eye));
                    // Ne nella stessa direzione, ne a ridosso della linea di vista verso l'altro (l'armatura e larga).
                    covered = covered || dot2(a, b) > 0.975f || segDist(P2(subjects[i]), P2(subjects[j]), P2(eye)) < 0.62f ||
                              segDist(P2(subjects[j]), P2(subjects[i]), P2(eye)) < 0.62f;
                }
            if (covered) value -= 150.0f;
            // Chi parla si vede in faccia: la camera non gli sta alle spalle.
            if (speaker && listener && dot2(norm2(P2(eye) - P2(*speaker)), norm2(P2(*listener) - P2(*speaker))) < 0.15f) value -= 60.0f;
            if (value > bestScore) bestScore = value, best = eye;
        }
    if (score) *score = bestScore;
    return best;
}

void World::placeLab() {
    // Il lato della macchina con piu spazio libero: li stanno i due, e da li li si guarda.
    float best = -1.0f, yaw = 0.0f;
    for (int i = 0; i < 24; i++) {
        float room = 1e9f;
        for (float turn : {-0.3f, 0.0f, 0.3f}) {
            const Vec3 d = yawDir(i * TAU / 24.0f + turn);
            float s = 2.4f;
            for (; s < 14.0f; s += 0.4f) {
                const Vec3 q = Vec3(wreck.x, 1.6f, wreck.z) + d * s;
                if (solidAt(q, 0.4f, true) || map.buildingAt(P2(q)) >= 0 || map.inWater(P2(q))) break;
            }
            room = minf(room, s);
        }
        if (room > best) best = room, yaw = i * TAU / 24.0f;
    }
    labSide = yawDir(yaw);
    const Vec3 right = yawRight(yaw);
    labElia = wreck + labSide * 2.7f - right * 0.9f;
    labGhelardi = wreck + labSide * 3.2f + right * 1.0f;
    labElia.y = labGhelardi.y = 0;
    logf("Laboratorio: spazio libero %.1f m verso (%.2f, %.2f)", best, labSide.x, labSide.z);
}