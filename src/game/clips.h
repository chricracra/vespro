// Animazioni registrate (Universal Animation Library di Quaternius, CC0) lette dai file .glb.
#pragma once
#include <map>
#include <string>
#include <vector>
#include "rig.h"

constexpr float kClipRate = 30.0f;

// Una posa: rotazioni di ogni osso rispetto al padre (come scostamento dalla posa di riferimento delle
// animazioni) e spostamento del bacino, in unita di "altezza del bacino".
struct RigPose {
    Quat local[B_COUNT];
    Vec3 pelvis;
};

struct Clip {
    std::string name;
    float duration = 0;
    int frames = 0;
    std::vector<Quat> local;   // frames * B_COUNT
    std::vector<Vec3> pelvis;
    // Camminate e corse: metri percorsi in un giro, per un corpo col bacino alto 1 (serve a non far slittare i piedi).
    float stride = 0;
};

struct ClipLib {
    std::vector<Clip> clips;
    std::map<std::string, int> byName;
    Vec3 source[B_COUNT];   // giunti della posa di riferimento delle animazioni (nostro sistema di assi)
    float hip = 1;          // altezza del bacino nella posa di riferimento

    bool load(const std::wstring& assetDir);
    int find(const char* name) const {
        const auto it = byName.find(name);
        return it == byName.end() ? -1 : it->second;
    }
    // Campiona una clip; con loop il tempo si avvolge, altrimenti si ferma agli estremi.
    void sample(int clip, float time, bool loop, RigPose& out) const;
    // Allinea un corpo alle animazioni.
    void bind(Rig& rig) const;

private:
    bool loadFile(const std::wstring& path);
};
