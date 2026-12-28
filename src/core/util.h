// Utilità: numeri casuali, rumore procedurale, log e percorsi.
#pragma once
#include <windows.h>
#include <cstdarg>
#include <cstdio>
#include <string>
#include "math.h"

struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed = 0x9E3779B9u) : s(seed ? seed : 1u) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (next() & 0xFFFFFF) / 16777216.0f; }
    float range(float a, float b) { return a + (b - a) * f(); }
    int irange(int a, int b) { return a + (int)(next() % (uint32_t)(b - a + 1)); }
};

inline float hash2(int x, int y) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return ((h ^ (h >> 16)) & 0xFFFFFF) / 16777216.0f;
}
inline float valueNoise(float x, float y) {
    int ix = (int)std::floor(x), iy = (int)std::floor(y);
    float fx = smooth01(x - ix), fy = smooth01(y - iy);
    return lerpf(lerpf(hash2(ix, iy), hash2(ix + 1, iy), fx),
                 lerpf(hash2(ix, iy + 1), hash2(ix + 1, iy + 1), fx), fy);
}
inline float fbm(float x, float y, int octaves) {
    float sum = 0, amp = 0.5f;
    for (int i = 0; i < octaves; i++) {
        sum += valueNoise(x, y) * amp;
        x = x * 2.03f + 17.1f;
        y = y * 2.03f + 9.2f;
        amp *= 0.5f;
    }
    return sum;
}

// ---- Log ----
inline FILE*& logFile() { static FILE* f = nullptr; return f; }
inline void logOpen(const std::wstring& path) {
    if (logFile()) fclose(logFile());
    logFile() = _wfopen(path.c_str(), L"wb");
}
inline void logf(const char* fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char buf[4096];
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    if (logFile()) { fputs(buf, logFile()); fputc('\n', logFile()); fflush(logFile()); }
    OutputDebugStringA(buf);
    OutputDebugStringA("\n");
}

// Cartella con texture e cieli: "assets" accanto all'eseguibile o una cartella sopra.
inline std::wstring findAssets() {
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring dir(buf);
    dir.erase(dir.find_last_of(L"\\/"));
    for (const wchar_t* rel : {L"\\assets", L"\\..\\assets"}) {
        std::wstring p = dir + rel;
        if (GetFileAttributesW(p.c_str()) != INVALID_FILE_ATTRIBUTES) return p;
    }
    logf("Cartella assets non trovata: esegui tools\\fetch-assets.ps1");
    return dir + L"\\assets";
}

// Cartella dei dati utente: %LOCALAPPDATA%\Vespro
inline std::wstring appDataDir() {
    wchar_t buf[MAX_PATH] = {};
    DWORD n = GetEnvironmentVariableW(L"LOCALAPPDATA", buf, MAX_PATH);
    std::wstring dir = (n > 0 && n < MAX_PATH) ? std::wstring(buf) + L"\\Vespro" : L".";
    CreateDirectoryW(dir.c_str(), nullptr);
    return dir;
}
