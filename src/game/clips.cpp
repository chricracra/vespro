#include "clips.h"
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include "../core/json.h"
#include "../core/util.h"

namespace {

// glTF e destrorso (+Z avanti, la destra di chi e dentro sta a -X): si specchia la X, come per i corpi.
Vec3 mirrored(const Vec3& v) { return {-v.x, v.y, v.z}; }
Quat mirrored(const Quat& q) { return {q.x, -q.y, -q.z, q.w}; }

struct Glb {
    Json json;
    std::vector<unsigned char> bin;

    bool load(const std::wstring& path) {
        FILE* f = _wfopen(path.c_str(), L"rb");
        if (!f) return false;
        std::vector<unsigned char> data;
        fseek(f, 0, SEEK_END);
        const long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        data.resize(size > 0 ? (size_t)size : 0);
        const bool ok = size > 20 && fread(data.data(), 1, data.size(), f) == data.size();
        fclose(f);
        if (!ok || std::memcmp(data.data(), "glTF", 4)) return false;
        size_t at = 12;
        while (at + 8 <= data.size()) {
            uint32_t length, type;
            std::memcpy(&length, &data[at], 4);
            std::memcpy(&type, &data[at + 4], 4);
            at += 8;
            if (at + length > data.size()) return false;
            if (type == 0x4E4F534Au) {   // JSON
                const char* text = (const char*)&data[at];
                if (!Json::parse(text, text + length, json)) return false;
            } else if (type == 0x004E4942u) bin.assign(data.begin() + at, data.begin() + at + length);
            at += length;
        }
        return json.has("nodes") && !bin.empty();
    }
    // Un accessore di numeri in virgola mobile, con 'width' componenti per elemento.
    bool floats(int accessor, int width, std::vector<float>& out) const {
        const Json& a = json["accessors"].at(accessor);
        if (a["componentType"].asInt() != 5126) return false;
        const Json& view = json["bufferViews"].at(a["bufferView"].asInt());
        const size_t count = (size_t)a["count"].asInt();
        const size_t stride = view.has("byteStride") ? (size_t)view["byteStride"].asInt() : width * 4u;
        const size_t start = (size_t)view["byteOffset"].asInt() + (size_t)a["byteOffset"].asInt();
        if (!count || start + (count - 1) * stride + width * 4u > bin.size()) return false;
        out.resize(count * width);
        for (size_t i = 0; i < count; i++) std::memcpy(&out[i * width], &bin[start + i * stride], width * 4u);
        return true;
    }
};

struct ClipTrack {
    std::vector<float> time, value;
    int width = 0;
    void at(float t, float* out) const {
        const size_t n = time.size();
        size_t hi = std::upper_bound(time.begin(), time.end(), t) - time.begin();
        const size_t a = hi ? hi - 1 : 0, b = hi < n ? hi : n - 1;
        const float span = time[b] - time[a], k = span > 1e-6f ? saturate((t - time[a]) / span) : 0.0f;
        for (int i = 0; i < width; i++) out[i] = value[a * width + i];
        if (width == 4) {
            const Quat q = nlerp(Quat{out[0], out[1], out[2], out[3]},
                                 Quat{value[b * 4], value[b * 4 + 1], value[b * 4 + 2], value[b * 4 + 3]}, k);
            out[0] = q.x, out[1] = q.y, out[2] = q.z, out[3] = q.w;
        } else
            for (int i = 0; i < width; i++) out[i] = lerpf(out[i], value[b * width + i], k);
    }
};

struct ClipNode {
    int parent = -1;
    std::string name;
    Vec3 t;
    Quat r;
};

std::string lower(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

}  // namespace

bool ClipLib::loadFile(const std::wstring& path) {
    Glb g;
    if (!g.load(path)) return false;
    const Json& jn = g.json["nodes"];
    std::vector<ClipNode> nodes(jn.size());
    int meshNode = -1;
    for (size_t i = 0; i < jn.size(); i++) {
        const Json& n = jn.at(i);
        nodes[i].name = n["name"].text;
        if (n.has("translation"))
            nodes[i].t = {n["translation"].at(0).asFloat(), n["translation"].at(1).asFloat(), n["translation"].at(2).asFloat()};
        if (n.has("rotation"))
            nodes[i].r = {n["rotation"].at(0).asFloat(), n["rotation"].at(1).asFloat(), n["rotation"].at(2).asFloat(), n["rotation"].at(3).asFloat(1)};
        for (const Json& c : n["children"].items)
            if (c.asInt(-1) >= 0 && c.asInt() < (int)nodes.size()) nodes[c.asInt()].parent = (int)i;
        if (n.has("mesh") && n.has("skin")) meshNode = (int)i;
    }
    // Quale nodo muove ciascun osso del nostro scheletro.
    int node[B_COUNT];
    for (int b = 0; b < B_COUNT; b++) {
        node[b] = -1;
        const char* wanted = boneName(b);
        if (!wanted) continue;
        for (size_t i = 0; i < nodes.size(); i++)
            if (lower(nodes[i].name) == wanted) node[b] = (int)i;
        if (node[b] < 0) return false;
    }
    // Ordine di visita: ogni nodo dopo il padre.
    std::vector<int> order;
    std::vector<bool> done(nodes.size(), false);
    while (order.size() < nodes.size()) {
        const size_t before = order.size();
        for (size_t i = 0; i < nodes.size(); i++)
            if (!done[i] && (nodes[i].parent < 0 || done[nodes[i].parent])) {
                done[i] = true;
                order.push_back((int)i);
            }
        if (order.size() == before) return false;
    }
    std::vector<Quat> world(nodes.size());
    std::vector<Vec3> place(nodes.size());
    auto pose = [&](const std::vector<ClipNode>& local) {
        for (int i : order) {
            const int p = local[i].parent;
            world[i] = p < 0 ? local[i].r : world[p] * local[i].r;
            place[i] = p < 0 ? local[i].t : place[p] + rotate(world[p], local[i].t);
        }
    };
    // La posa di riferimento (quella a cui sono legate le ossa) dalle matrici inverse.
    pose(nodes);
    const Quat meshRot = meshNode >= 0 ? world[meshNode] : Quat();
    const Vec3 meshAt = meshNode >= 0 ? place[meshNode] : Vec3();
    const Json& skin = g.json["skins"].at(0);
    std::vector<float> inverseBind;
    if (!g.floats(skin["inverseBindMatrices"].asInt(), 16, inverseBind)) return false;
    Quat bind[B_COUNT];
    for (int b = 0; b < B_COUNT; b++) {
        if (node[b] < 0) continue;
        int joint = -1;
        for (size_t j = 0; j < skin["joints"].size(); j++)
            if (skin["joints"].at(j).asInt() == node[b]) joint = (int)j;
        if (joint < 0 || (size_t)(joint + 1) * 16 > inverseBind.size()) return false;
        Mat4 m;
        std::memcpy(&m.m[0][0], &inverseBind[(size_t)joint * 16], 64);   // per colonne = le nostre righe
        const Mat4 toMesh = inverse(m);
        bind[b] = meshRot * quatFromMatrix(toMesh);
        source[b] = mirrored(meshAt + rotate(meshRot, Vec3(toMesh.m[3][0], toMesh.m[3][1], toMesh.m[3][2])));
    }
    hip = maxf(source[B_ROOT].y, 0.1f);

    for (const Json& anim : g.json["animations"].items) {
        std::map<int, ClipTrack> rotations, translations;
        float duration = 0;
        for (const Json& channel : anim["channels"].items) {
            const Json& sampler = anim["samplers"].at(channel["sampler"].asInt());
            const std::string& what = channel["target"]["path"].text;
            const bool turns = what == "rotation";
            if (!turns && what != "translation") continue;
            const int target = channel["target"]["node"].asInt(-1);
            if (target < 0) continue;
            ClipTrack& track = turns ? rotations[target] : translations[target];
            track.width = turns ? 4 : 3;
            if (!g.floats(sampler["input"].asInt(), 1, track.time) || !g.floats(sampler["output"].asInt(), track.width, track.value) ||
                track.value.size() < track.time.size() * track.width) {
                logf("Animazioni: canale illeggibile in %s", anim["name"].text.c_str());
                return false;
            }
            duration = maxf(duration, track.time.back());
        }
        Clip clip;
        clip.name = anim["name"].text;
        clip.duration = duration;
        clip.frames = std::max(2, (int)(duration * kClipRate + 0.5f) + 1);
        clip.local.resize((size_t)clip.frames * B_COUNT);
        clip.pelvis.resize(clip.frames);
        std::vector<ClipNode> posed = nodes;
        for (int f = 0; f < clip.frames; f++) {
            const float t = duration * f / (clip.frames - 1);
            float v[4];
            for (const auto& r : rotations) {
                r.second.at(t, v);
                posed[r.first].r = {v[0], v[1], v[2], v[3]};
            }
            for (const auto& r : translations) {
                r.second.at(t, v);
                posed[r.first].t = {v[0], v[1], v[2]};
            }
            pose(posed);
            Quat delta[B_COUNT];   // quanto ogni osso e ruotato, nel mondo, rispetto alla posa di riferimento
            for (int b = 0; b < B_COUNT; b++)
                if (node[b] >= 0) delta[b] = mirrored(normalize(world[node[b]] * conj(bind[b])));
            int n = 0;
            const int* ids = boneOrder(n);
            for (int i = 0; i < n; i++) {
                const int b = ids[i], p = boneParent(b);
                clip.local[(size_t)f * B_COUNT + b] = p < 0 ? delta[b] : normalize(conj(delta[p]) * delta[b]);
            }
            clip.pelvis[f] = (mirrored(place[node[B_ROOT]]) - source[B_ROOT]) * (1.0f / hip);
        }
        // Lunghezza del passo: a che velocita il piede appoggiato scorre indietro, per la durata del ciclo. Contano
        // solo gli istanti in cui un piede e davvero a terra (correndo c'e anche il volo).
        if (clip.name.find("Walk") != std::string::npos || clip.name.find("Jog") != std::string::npos ||
            clip.name.find("Sprint") != std::string::npos || clip.name.find("Crouch_Fwd") != std::string::npos) {
            const int feet[2] = {node[B_BALLR], node[B_BALLL]};
            std::vector<ClipNode> step = nodes;
            float ground = 1e9f, travel = 0, contact = 0;
            for (int pass = 0; pass < 2; pass++) {   // prima l'altezza del suolo, poi l'appoggio
                Vec3 before[2];
                for (int f = 0; f < clip.frames; f++) {
                    const float t = duration * f / (clip.frames - 1);
                    float v[4];
                    for (const auto& r : rotations) r.second.at(t, v), step[r.first].r = {v[0], v[1], v[2], v[3]};
                    for (const auto& r : translations) r.second.at(t, v), step[r.first].t = {v[0], v[1], v[2]};
                    pose(step);
                    const int k = place[feet[0]].y < place[feet[1]].y ? 0 : 1;
                    if (!pass) ground = minf(ground, place[feet[k]].y);
                    else if (f > 0 && place[feet[k]].y < ground + 0.035f * hip) {
                        travel += before[k].z - place[feet[k]].z;
                        contact += duration / (clip.frames - 1);
                    }
                    before[0] = place[feet[0]], before[1] = place[feet[1]];
                }
            }
            clip.stride = contact > 0 ? travel / contact * duration / hip : 0;
        }
        byName[clip.name] = (int)clips.size();
        clips.push_back(std::move(clip));
    }
    return true;
}

bool ClipLib::load(const std::wstring& assetDir) {
    const bool one = loadFile(assetDir + L"\\anim\\ual1.glb"), two = loadFile(assetDir + L"\\anim\\ual2.glb");
    logf("Animazioni registrate: %d movimenti", (int)clips.size());
    return one && two;
}

void ClipLib::sample(int clip, float time, bool loop, RigPose& out) const {
    if (clip < 0 || clip >= (int)clips.size()) {
        for (Quat& q : out.local) q = Quat();
        out.pelvis = Vec3();
        return;
    }
    const Clip& c = clips[clip];
    float u = c.duration > 0 ? time / c.duration : 0.0f;
    u = loop ? u - std::floor(u) : saturate(u);
    const float at = u * (c.frames - 1);
    const int a = std::min((int)at, c.frames - 1), b = std::min(a + 1, c.frames - 1);
    const float k = at - a;
    for (int i = 0; i < B_COUNT; i++) out.local[i] = nlerp(c.local[(size_t)a * B_COUNT + i], c.local[(size_t)b * B_COUNT + i], k);
    out.pelvis = lerp3(c.pelvis[a], c.pelvis[b], k);
}

void ClipLib::bind(Rig& rig) const {
    // Verso quale giunto "punta" ogni osso (-1: segue l'allineamento del padre).
    int toward[B_COUNT];
    for (int& t : toward) t = -1;
    toward[B_SPINE1] = B_SPINE2, toward[B_SPINE2] = B_TORSO, toward[B_TORSO] = B_NECK, toward[B_NECK] = B_HEAD;
    toward[B_CLAVR] = B_SHR, toward[B_SHR] = B_ELR, toward[B_ELR] = B_HANDR, toward[B_HANDR] = B_FINGR + 6;
    toward[B_CLAVL] = B_SHL, toward[B_SHL] = B_ELL, toward[B_ELL] = B_HANDL, toward[B_HANDL] = B_FINGL + 6;
    toward[B_HIPR] = B_KNR, toward[B_KNR] = B_FOOTR, toward[B_FOOTR] = B_BALLR;
    toward[B_HIPL] = B_KNL, toward[B_KNL] = B_FOOTL, toward[B_FOOTL] = B_BALLL;
    for (int side = 0; side < 2; side++)
        for (int f = 0; f < 5; f++)
            for (int k = 0; k < 2; k++) toward[(side ? B_FINGL : B_FINGR) + f * 3 + k] = (side ? B_FINGL : B_FINGR) + f * 3 + k + 1;
    int n = 0;
    const int* ids = boneOrder(n);
    for (int i = 0; i < n; i++) {
        const int b = ids[i], p = boneParent(b), t = toward[b];
        Quat a = p < 0 ? Quat() : rig.align[p];
        if (t >= 0) {
            const Vec3 mine = rig.rest[t] - rig.rest[b], theirs = source[t] - source[b];
            if (length(mine) > 1e-4f && length(theirs) > 1e-4f) a = fromTo(rotate(a, mine), theirs) * a;
            // Le mani: anche il polso deve girare giusto, con la linea delle nocche dalla stessa parte.
            if (b == B_HANDR || b == B_HANDL) {
                const int index = (b == B_HANDR ? B_FINGR : B_FINGL) + 3, pinky = index + 9;
                const Vec3 axis = normalize(theirs);
                Vec3 u = rotate(a, rig.rest[index] - rig.rest[pinky]), v = source[index] - source[pinky];
                u -= axis * dot(u, axis);
                v -= axis * dot(v, axis);
                if (length(u) > 1e-4f && length(v) > 1e-4f) a = fromTo(u, v) * a;
            }
        }
        rig.align[b] = a;
    }
    rig.bound = true;
}
