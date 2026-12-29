// La gente della Luminara: chi si ricorda ancora di se. Sta ai parapetti dell'Arno, sulla soglia di casa, in
// capannelli per le vie e le piazze, seduta ai tavolini e sulle panchine, oppure passeggia. Non ha collisioni
// proprie (il gioco la scansa con dolcezza), quindi non chiude nessun passaggio.
#include "city.h"

bool personNow(const Person& p, float time, Vec3& pos, float& yaw, float& walked) {
    walked = 0;
    yaw = p.yaw;
    pos = p.pos;
    if (p.act == PA_RAIL) pos = p.pos - yawDir(p.yaw) * 0.40f;   // i piedi stanno un passo dietro le mani
    if (p.act != PA_WALK) {
        pos += p.nudge;
        return false;
    }
    const Vec3 way = p.to - p.pos;
    const float length_ = maxf(0.1f, lengthXZ(way)), speed = 0.85f, pause = 3.5f;
    const float leg = length_ / speed, cycle = 2.0f * (leg + pause);
    float t = std::fmod(time + p.phase * cycle, cycle);
    const float ahead = yawOf(way);
    const bool back = t >= leg + pause;
    if (back) t -= leg + pause;
    if (t < leg) {
        const float u = t / leg;
        pos = (back ? p.to - way * u : p.pos + way * u) + p.nudge;
        yaw = back ? ahead + PI : ahead;
        walked = t * speed;
        return true;
    }
    pos = (back ? p.pos : p.to) + p.nudge;
    yaw = (back ? ahead + PI : ahead) + PI * smooth01((t - leg) / pause * 1.6f - 0.4f);   // si guarda attorno e torna
    return false;
}

bool personWithin(const Person& p, const Vec3& at, float range) {
    Vec3 middle = p.pos;
    if (p.act == PA_WALK) middle = (p.pos + p.to) * 0.5f, range += lengthXZ(p.to - p.pos) * 0.5f;
    return std::fabs(middle.x - at.x) <= range && std::fabs(middle.z - at.z) <= range;
}

namespace {

class CrowdMaker {
public:
    explicit CrowdMaker(CityBuilder& builder) : b(builder), w(builder.w) {
        auto keep = [&](const Vec3& p, float r) { clear.push_back({P2(p), r}); };
        for (const Lantern& l : w.lanterns) keep(l.pos, 4.5f);
        for (const Vec3& p : w.galileoSpot) keep(p, 5.0f);
        for (const Vec3& p : {w.kinzicaSpot, w.adaSpot, w.brunoSpot, w.tommasoSpot, w.labElia, w.labGhelardi}) keep(p, 5.0f);
        for (const Vec3& p : w.brunoLights) keep(p, 3.0f);
        for (const Vec3& p : w.ghostSpots) keep(p, 4.0f);
        for (const NoteSpot& n : w.notes) keep(n.pos, 2.5f);
        keep(w.start, 10.0f);
        keep(w.wreck, 9.0f);
    }

    // Sulle panchine e ai tavolini.
    void sitters() {
        for (size_t i = 0; i < w.seats.size(); i++) {
            const Seat& s = w.seats[i];
            if (rng.f() > (s.cafe ? 0.45f : 0.24f) || !quiet(P2(s.pos))) continue;
            const bool company = s.cafe && i + 1 < w.seats.size() && w.seats[i + 1].cafe && len2(P2(w.seats[i + 1].pos - s.pos)) < 1.5f;
            add(s.pos, s.yaw, company ? PA_SIT_TALK : PA_SIT);
            if (company && rng.f() < 0.8f) add(w.seats[i + 1].pos, w.seats[i + 1].yaw, PA_SIT_TALK);
            if (company) i++;
        }
    }

    // Alle spallette dell'Arno, a guardare i lumini sull'acqua.
    void rails() {
        float carry = 2.0f;
        for (const Rail& r : w.rails) {
            const P2 way = r.b - r.a;
            const float length_ = len2(way);
            for (; carry < length_; carry += rng.range(1.7f, 7.5f)) {
                const P2 at = r.a + way * (carry / maxf(length_, 0.01f));
                const P2 hands = at + r.land * r.reach, feet = at + r.land * (r.reach + 0.45f);
                if (!stand(feet, 0.30f)) continue;
                const float toWater = std::atan2(-r.land.x, -r.land.z);
                const float pick = rng.f();
                if (pick < 0.55f) {
                    add(hands.at(0), toWater + rng.range(-0.08f, 0.08f), PA_RAIL);
                } else if (pick < 0.75f) {
                    add(feet.at(0), toWater + rng.range(-0.25f, 0.25f), PA_CANDLE);
                } else {   // in due, a parlare davanti all'acqua
                    const P2 along = norm2(way), other = feet + along * 0.85f;
                    if (!stand(other, 0.30f)) continue;
                    const Vec3 to((other - feet).x, 0, (other - feet).z);
                    add(feet.at(0), lerpAngle(toWater, yawOf(to), 0.65f), PA_TALK);
                    add(other.at(0), lerpAngle(toWater, yawOf(to * -1.0f), 0.65f), PA_TALK);
                    carry += 0.9f;
                }
            }
            carry -= length_;
        }
    }

    // Sulla soglia, dove la via e larga.
    void doors() {
        for (const Front& f : b.fronts) {
            if (!b.playable(f.a, -4)) continue;
            for (const Front::Hole& h : f.holes) {
                if (h.row != 0 || h.type != OP_DOOR || rng.f() > 0.020f) continue;
                const float u = (h.u0 + h.u1) * 0.5f + rng.range(-0.3f, 0.3f);
                const P2 p = f.a + f.dir * u + f.n * 0.50f;
                if (!stand(p, 0.28f) || !w.clearLine(p, p + f.n * 5.0f)) continue;
                const float pick = rng.f();
                add(p.at(0), std::atan2(f.n.x, f.n.z) + rng.range(-0.5f, 0.5f),
                    pick < 0.40f ? PA_ARMS : pick < 0.65f ? PA_IDLE : pick < 0.82f ? PA_PHONE : PA_CANDLE);
            }
        }
    }

    // Capannelli lungo le vie, di lato.
    void groups() {
        float carry = 9.0f;
        for (const MapRoad& road : w.map.roads) {
            if (road.cls < 2 || road.bridge || road.width < 4.5f) continue;
            for (size_t i = 0; i + 1 < road.pts.size(); i++) {
                const P2 way = road.pts[i + 1] - road.pts[i];
                const float length_ = len2(way);
                if (length_ < 0.01f) continue;
                const P2 dir = way * (1.0f / length_), side(dir.z, -dir.x);
                for (; carry < length_; carry += busy(road) ? rng.range(13.0f, 30.0f) : rng.range(40.0f, 95.0f)) {
                    const float off = (road.width * 0.5f - 1.25f) * (rng.f() < 0.5f ? -1.0f : 1.0f);
                    // Il bordo puo cadere sotto i portici o contro un muro: in quel caso piu verso il centro.
                    for (const float k : {1.0f, 0.55f, 0.15f})
                        if (circle(road.pts[i] + dir * carry + side * (off * k), std::atan2(dir.x, dir.z))) break;
                }
                carry -= length_;
            }
        }
        // Nelle piazze ce n'e di piu.
        for (const Place& place : w.places) {
            if (std::string(place.name).find("Piazza") == std::string::npos && std::string(place.name).find("Logge") == std::string::npos) continue;
            const bool miracles = std::string(place.name).find("Miracoli") != std::string::npos;
            const float radius = minf(place.radius, miracles ? 140.0f : 80.0f);
            int made = 0;
            for (int tries = 0; tries < 900 && made < (int)(radius / (miracles ? 4.0f : 7.0f)) + 2; tries++) {
                const float a = rng.range(0, TAU), d = radius * std::sqrt(rng.f());
                const P2 c = P2(place.center) + P2(std::sin(a) * d, std::cos(a) * d);
                P2 street;
                if (w.map.roadDistance(c, &street) < 22.0f && w.freeAt(c, 2.0f) && w.clearLine(c, street) && circle(c, rng.range(0, TAU))) made++;
            }
        }
    }

    // Sotto i portici di Borgo Stretto: chi guarda le vetrine, chi chiacchiera, chi passeggia. Per la mappa li e casa,
    // per questo non si usa freeAt.
    void porticoes() {
        for (const auto& axis : w.porticoes) {
            const P2 way = axis.second - axis.first;
            const float length_ = len2(way);
            if (length_ < 3.0f) continue;
            const P2 dir = way * (1.0f / length_), mid = axis.first + way * 0.5f;
            P2 in(dir.z, -dir.x);   // verso il muro di fondo
            if (w.map.buildingAt(mid - in * 1.7f) >= 0) in = in * -1.0f;
            for (float s = 1.1f; s < length_ - 1.1f; s += rng.range(1.8f, 4.6f)) {
                const P2 on = axis.first + dir * s;
                const float pick = rng.f();
                if (pick < 0.38f) {
                    const P2 p = on + in * 0.45f;
                    if (shelter(p, 0.25f))
                        add(p.at(0), std::atan2(in.x, in.z) + rng.range(-0.4f, 0.4f), pick < 0.20f ? PA_IDLE : pick < 0.29f ? PA_ARMS : PA_PHONE);
                } else if (pick < 0.60f) {
                    const P2 a = on - dir * 0.5f + in * 0.35f, c = on + dir * 0.5f + in * 0.35f;
                    if (!shelter(a, 0.25f) || !shelter(c, 0.25f)) continue;
                    add(a.at(0), std::atan2(dir.x, dir.z), PA_TALK);
                    add(c.at(0), std::atan2(-dir.x, -dir.z), pick < 0.50f ? PA_TALK : PA_IDLE);
                    s += 1.0f;
                } else if (pick < 0.82f) {
                    const float to = minf(length_ - 1.1f, s + rng.range(5.0f, 15.0f));
                    if (to - s < 3.0f) continue;
                    const P2 a = on - in * 0.55f, c = axis.first + dir * to - in * 0.55f;
                    bool open = w.clearLine(a, c);
                    for (int i = 0, n = (int)(to - s) * 2 + 2; open && i <= n; i++) open = shelter(a + (c - a) * ((float)i / n), 0.22f);
                    if (!open) continue;
                    add(a.at(0), yawOf({dir.x, 0, dir.z}), PA_WALK);
                    w.crowd.back().to = c.at(0);
                    reserve(a, c);
                }
            }
        }
    }

    // Chi passeggia, avanti e indietro lungo il bordo della via.
    void walkers() {
        float carry = 5.0f;
        for (const MapRoad& road : w.map.roads) {
            if (road.cls < 2 || road.bridge || road.width < 4.0f) continue;
            for (size_t i = 0; i + 1 < road.pts.size(); i++) {
                const P2 way = road.pts[i + 1] - road.pts[i];
                const float length_ = len2(way);
                if (length_ < 0.01f) continue;
                const P2 dir = way * (1.0f / length_), side(dir.z, -dir.x);
                for (; carry < length_; carry += busy(road) ? rng.range(12.0f, 28.0f) : rng.range(55.0f, 130.0f)) {
                    if (length_ < 7.0f) continue;
                    const float off = rng.range(-1.0f, 1.0f) * maxf(0.0f, road.width * 0.5f - 0.9f);
                    const float span = minf(length_ - 2.0f, rng.range(6.0f, 22.0f));
                    const float from = rng.range(1.0f, maxf(1.01f, length_ - 1.0f - span)), to = from + span;
                    for (const float k : {1.0f, 0.5f, 0.0f}) {
                        const P2 a = road.pts[i] + dir * from + side * (off * k), c = road.pts[i] + dir * to + side * (off * k);
                        bool open = w.clearLine(a, c);
                        for (int j = 0, n = (int)(to - from) * 2 + 2; open && j <= n; j++) {   // capolinea compresi
                            const P2 at = a + (c - a) * ((float)j / n);
                            open = quiet(at) && w.freeAt(at, 0.55f) && apart(at, 0.65f);
                        }
                        if (!open) continue;
                        add(a.at(0), yawOf({dir.x, 0, dir.z}), PA_WALK);
                        w.crowd.back().to = c.at(0);
                        reserve(a, c);
                        break;
                    }
                }
                carry -= length_;
            }
        }
    }

private:
    CityBuilder& b;
    World& w;
    Rng rng{1617};
    std::vector<std::pair<P2, float>> clear;
    std::unordered_map<long long, std::vector<P2>> taken;
    int last = -1;

    static long long key(int x, int z) { return (long long)x * 100000LL + z; }
    // Le vie del passeggio e della festa: li la gente e fitta.
    static bool busy(const MapRoad& road) {
        for (const char* name : {"Lungarno", "Borgo", "Corso Italia", "Via Santa Maria", "Via Ulisse Dini", "Via Guglielmo Oberdan", "Via Roma"})
            if (road.name.find(name) != std::string::npos) return true;
        return false;
    }

    // Lontano da dove si combatte, si parla o si ricorda.
    bool quiet(const P2& p) const {
        const Vec3 at = p.at(0);
        for (int i = 0; i < kArenas; i++)
            if (w.arenas[i].contains(at, -6.0f)) return false;
        for (const Spawn& s : w.spawns)
            if (len2(p - P2(s.x, s.z)) < 11.0f) return false;
        for (const auto& c : clear)
            if (len2(p - c.first) < c.second) return false;
        return true;
    }
    bool stand(const P2& p, float room) const { return b.playable(p, -4) && w.freeAt(p, room) && quiet(p) && apart(p); }
    bool shelter(const P2& p, float room) const {
        return b.playable(p, -4) && !w.solidAt(p.at(0.5f), room, false) && quiet(p) && apart(p);
    }
    // Il percorso di chi passeggia resta occupato: nessun altro ci si mette in mezzo.
    void reserve(const P2& a, const P2& c) {
        const int n = (int)(len2(c - a) / 0.4f) + 1;
        for (int i = 0; i <= n; i++) {
            const P2 q = a + (c - a) * ((float)i / n);
            taken[key((int)std::floor(q.x / 4.0f), (int)std::floor(q.z / 4.0f))].push_back(q);
        }
    }
    bool apart(const P2& p, float gap = 0.75f) const {
        const int x = (int)std::floor(p.x / 4.0f), z = (int)std::floor(p.z / 4.0f);
        for (int i = -1; i <= 1; i++)
            for (int j = -1; j <= 1; j++) {
                const auto it = taken.find(key(x + i, z + j));
                if (it == taken.end()) continue;
                for (const P2& q : it->second)
                    if (len2(p - q) < gap) return false;
            }
        return true;
    }
    void add(const Vec3& pos, float yaw, PersonAct act) {
        Person p;
        p.pos = pos;
        p.yaw = yaw;
        p.act = (uint8_t)act;
        p.phase = rng.f();
        int look = rng.irange(0, kFolkLooks - 1);
        if (look == last) look = (look + 1 + rng.irange(0, kFolkLooks - 2)) % kFolkLooks;   // mai due gemelli accanto
        p.look = (uint8_t)(last = look);
        w.crowd.push_back(p);
        taken[key((int)std::floor(pos.x / 4.0f), (int)std::floor(pos.z / 4.0f))].push_back(P2(pos));
    }
    // Due, tre o quattro che si parlano, stretti attorno a un punto.
    bool circle(const P2& c, float heading) {
        if (!stand(c, 1.25f)) return false;
        const float pick = rng.f();
        const int n = pick < 0.45f ? 2 : pick < 0.80f ? 3 : 4;
        const float radius = n == 2 ? 0.55f : n == 3 ? 0.68f : 0.80f;
        std::vector<P2> spots;
        for (int i = 0; i < n; i++) {
            const float a = heading + TAU * i / n + rng.range(-0.18f, 0.18f);
            const P2 p = c + P2(std::sin(a), std::cos(a)) * radius;
            if (stand(p, 0.28f)) spots.push_back(p);
        }
        if (spots.size() < 2) return false;
        for (const P2& p : spots) {
            const float act = rng.f();
            add(p.at(0), std::atan2(c.x - p.x, c.z - p.z) + rng.range(-0.2f, 0.2f),
                act < 0.52f ? PA_TALK : act < 0.70f ? PA_IDLE : act < 0.82f ? PA_ARMS : PA_CANDLE);
        }
        return true;
    }
};

}  // namespace

void placeCrowd(CityBuilder& b) {
    CrowdMaker maker(b);
    maker.sitters();
    maker.rails();
    maker.doors();
    maker.groups();
    maker.porticoes();
    maker.walkers();
    int counts[PA_WALK + 1] = {};
    for (const Person& p : b.w.crowd) counts[p.act]++;
    logf("Gente per strada: %zu (parapetti %d, col lumino %d, a parlare %d, seduti %d, a passeggio %d)", b.w.crowd.size(), counts[PA_RAIL],
         counts[PA_CANDLE], counts[PA_TALK], counts[PA_SIT] + counts[PA_SIT_TALK], counts[PA_WALK]);
}
