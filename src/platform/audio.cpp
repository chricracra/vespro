#include "audio.h"
#include <windows.h>
#include <mmsystem.h>
#include <atomic>
#include <cmath>
#include <mutex>
#include <thread>
#include <vector>
#include "../core/math.h"
#include "../core/util.h"

namespace {

constexpr int kRate = 44100;
constexpr int kFrames = 512;
constexpr int kBuffers = 4;

typedef std::vector<float> Buf;

// ---------------------------------------------------------------- Sintesi

static Buf silence(float sec) { return Buf((size_t)(sec * kRate), 0.0f); }

static float env(float t, float attack, float decay) {
    return (t < attack ? t / attack : 1.0f) * std::exp(-maxf(t - attack, 0.0f) / decay);
}

// Rumore filtrato con frequenza di taglio che varia nel tempo.
static void addNoise(Buf& b, float start, float dur, float amp, float cut0, float cut1, float attack, float decay, uint32_t seed) {
    Rng rng(seed);
    float lp = 0, lp2 = 0;
    size_t s0 = (size_t)(start * kRate), n = (size_t)(dur * kRate);
    for (size_t i = 0; i < n && s0 + i < b.size(); i++) {
        float t = i / (float)kRate, k = t / dur;
        float cut = lerpf(cut0, cut1, k);
        float a = 1.0f - std::exp(-TAU * cut / kRate);
        lp += a * (rng.range(-1, 1) - lp);
        lp2 += a * (lp - lp2);
        float fade = minf(1.0f, (dur - t) * 80.0f);
        b[s0 + i] += lp2 * amp * env(t, attack, decay) * fade * 2.0f;
    }
}
// Sinusoide con glissato esponenziale.
static void addTone(Buf& b, float start, float dur, float amp, float f0, float f1, float attack, float decay, float vibrato = 0) {
    float phase = 0;
    size_t s0 = (size_t)(start * kRate), n = (size_t)(dur * kRate);
    for (size_t i = 0; i < n && s0 + i < b.size(); i++) {
        float t = i / (float)kRate, k = t / dur;
        float f = f0 * std::pow(f1 / f0, k);
        f *= 1.0f + vibrato * std::sin(TAU * 6.0f * t);
        phase += f / kRate;
        float fade = minf(1.0f, (dur - t) * 80.0f);
        b[s0 + i] += std::sin(TAU * phase) * amp * env(t, attack, decay) * fade;
    }
}
static void addBell(Buf& b, float start, float freq, float amp, float decay) {
    const float ratio[] = {0.5f, 1.0f, 1.19f, 1.5f, 2.0f, 2.51f, 2.99f, 4.1f};
    const float gain[] = {0.35f, 1.0f, 0.55f, 0.35f, 0.5f, 0.25f, 0.18f, 0.1f};
    for (int k = 0; k < 8; k++)
        addTone(b, start, minf(decay * 4.0f, 9.0f), amp * gain[k] * 0.4f, freq * ratio[k], freq * ratio[k] * 0.999f,
                0.003f, decay / (0.6f + ratio[k] * 0.45f));
}
static void clip(Buf& b) {
    for (float& s : b) s = std::tanh(s);
}

static Buf makeSfx(int id) {
    Buf b;
    switch (id) {
    case SFX_SWING: b = silence(0.25f); addNoise(b, 0, 0.25f, 0.55f, 600, 3800, 0.08f, 0.07f, 11); break;
    case SFX_SWING_HEAVY: b = silence(0.45f); addNoise(b, 0, 0.45f, 0.9f, 250, 2200, 0.16f, 0.13f, 12); break;
    case SFX_HIT:
        b = silence(0.3f);
        addNoise(b, 0, 0.2f, 1.0f, 3000, 400, 0.002f, 0.05f, 13);
        addTone(b, 0, 0.25f, 0.6f, 190, 60, 0.002f, 0.08f);
        break;
    case SFX_HIT_HEAVY:
        b = silence(0.55f);
        addNoise(b, 0, 0.4f, 1.3f, 2400, 200, 0.002f, 0.1f, 14);
        addTone(b, 0, 0.5f, 0.9f, 130, 35, 0.002f, 0.18f);
        break;
    case SFX_BLOCK:
        b = silence(0.45f);
        addNoise(b, 0, 0.08f, 0.8f, 6000, 2000, 0.001f, 0.02f, 15);
        addTone(b, 0, 0.4f, 0.28f, 1180, 1170, 0.001f, 0.09f);
        addTone(b, 0, 0.4f, 0.2f, 1870, 1850, 0.001f, 0.06f);
        addTone(b, 0, 0.2f, 0.4f, 220, 120, 0.001f, 0.05f);
        break;
    case SFX_PARRY:
        b = silence(1.1f);
        addNoise(b, 0, 0.05f, 0.9f, 9000, 4000, 0.001f, 0.015f, 16);
        addBell(b, 0, 1320, 0.8f, 0.3f);
        break;
    case SFX_ROLL: b = silence(0.45f); addNoise(b, 0, 0.45f, 0.6f, 900, 250, 0.08f, 0.14f, 17); break;
    case SFX_STEP: b = silence(0.14f); addNoise(b, 0, 0.14f, 0.55f, 1200, 250, 0.004f, 0.03f, 18); break;
    case SFX_HEAL:
        b = silence(1.0f);
        for (int i = 0; i < 4; i++) addTone(b, i * 0.1f, 0.6f, 0.2f, 440.0f * std::pow(1.26f, (float)i), 450.0f * std::pow(1.26f, (float)i), 0.04f, 0.22f);
        break;
    case SFX_HURT:
        b = silence(0.3f);
        addTone(b, 0, 0.3f, 0.5f, 240, 110, 0.01f, 0.09f, 0.04f);
        addNoise(b, 0, 0.15f, 0.7f, 1500, 300, 0.002f, 0.04f, 19);
        break;
    case SFX_DEATH:
        b = silence(3.2f);
        addTone(b, 0, 3.2f, 0.4f, 110, 41, 0.1f, 1.2f, 0.01f);
        addTone(b, 0, 3.2f, 0.25f, 165, 61, 0.2f, 1.1f, 0.015f);
        addNoise(b, 0, 2.0f, 0.3f, 500, 80, 0.2f, 0.6f, 20);
        break;
    case SFX_ROAR:
        b = silence(1.6f);
        addTone(b, 0, 1.6f, 0.45f, 95, 62, 0.15f, 0.7f, 0.06f);
        addTone(b, 0, 1.6f, 0.3f, 143, 90, 0.2f, 0.6f, 0.09f);
        addTone(b, 0, 1.6f, 0.18f, 312, 190, 0.2f, 0.5f, 0.11f);
        addNoise(b, 0, 1.6f, 0.9f, 900, 350, 0.2f, 0.6f, 21);
        clip(b);
        break;
    case SFX_BELL: b = silence(8.0f); addBell(b, 0, 146.8f, 1.3f, 3.2f); break;
    case SFX_FIRE:
        b = silence(0.8f);
        addNoise(b, 0, 0.8f, 0.9f, 1800, 300, 0.05f, 0.3f, 22);
        addTone(b, 0, 0.5f, 0.25f, 80, 50, 0.02f, 0.2f);
        break;
    case SFX_UI_MOVE: b = silence(0.08f); addTone(b, 0, 0.08f, 0.2f, 660, 640, 0.002f, 0.025f); break;
    case SFX_UI_OK:
        b = silence(0.3f);
        addTone(b, 0, 0.25f, 0.2f, 523, 523, 0.002f, 0.08f);
        addTone(b, 0.05f, 0.25f, 0.2f, 784, 784, 0.002f, 0.09f);
        break;
    case SFX_REST:
        b = silence(2.5f);
        addBell(b, 0, 392, 0.45f, 0.8f);
        addTone(b, 0, 2.4f, 0.18f, 196, 196, 0.5f, 0.9f);
        addTone(b, 0.2f, 2.2f, 0.12f, 294, 294, 0.5f, 0.9f);
        break;
    case SFX_ECHO:
        b = silence(1.0f);
        addTone(b, 0, 0.9f, 0.22f, 300, 900, 0.05f, 0.3f, 0.02f);
        addTone(b, 0.08f, 0.9f, 0.16f, 450, 1350, 0.05f, 0.3f, 0.02f);
        break;
    case SFX_CAST:
        b = silence(0.7f);
        addTone(b, 0, 0.7f, 0.25f, 260, 720, 0.1f, 0.25f, 0.08f);
        addNoise(b, 0, 0.7f, 0.35f, 700, 4000, 0.2f, 0.2f, 23);
        break;
    case SFX_BOOM:
        b = silence(1.3f);
        addTone(b, 0, 1.2f, 1.1f, 90, 28, 0.004f, 0.35f);
        addNoise(b, 0, 1.3f, 1.4f, 1400, 90, 0.004f, 0.3f, 24);
        clip(b);
        break;
    case SFX_LEVELUP:
        b = silence(1.6f);
        for (int i = 0; i < 3; i++) addBell(b, i * 0.14f, 523.0f * (1.0f + 0.25f * i), 0.35f, 0.45f);
        break;
    case SFX_VICTORY:
        b = silence(4.5f);
        for (float f : {146.8f, 220.0f, 293.7f, 370.0f, 440.0f}) addTone(b, 0, 4.4f, 0.13f, f, f, 0.5f, 1.8f, 0.004f);
        addBell(b, 0.1f, 293.7f, 0.7f, 1.6f);
        break;
    }
    return b;
}

// ---------------------------------------------------------------- Musica

static float midiHz(float n) { return 440.0f * std::pow(2.0f, (n - 69.0f) / 12.0f); }

struct Track {
    Buf l, r;
    void init(float sec) { l = silence(sec); r = silence(sec); }
    // Le code delle note rientrano dall'inizio: il ciclo è senza cuciture.
    void add(size_t i, float s, float pan) {
        i %= l.size();
        l[i] += s * (1.0f - maxf(pan, 0.0f));
        r[i] += s * (1.0f + minf(pan, 0.0f));
    }
};

static void pad(Track& tr, float start, float dur, int note, float amp, float pan) {
    size_t s0 = (size_t)(start * kRate), n = (size_t)((dur + 1.2f) * kRate);
    float f = midiHz((float)note), ph[3] = {0, 0.33f, 0.66f}, lp = 0;
    const float det[3] = {0.9965f, 1.0f, 1.0041f};
    for (size_t i = 0; i < n; i++) {
        float t = i / (float)kRate;
        float e = minf(1.0f, t / 0.9f) * (t > dur ? maxf(0.0f, 1.0f - (t - dur) / 1.2f) : 1.0f);
        float s = 0;
        for (int k = 0; k < 3; k++) {
            ph[k] += f * det[k] / kRate;
            ph[k] -= std::floor(ph[k]);
            s += ph[k] * 2.0f - 1.0f;
        }
        lp += 0.055f * (s - lp);
        tr.add(s0 + i, lp * e * amp * 0.33f, pan);
    }
}
// Corda pizzicata (algoritmo di Karplus-Strong).
static void pluck(Track& tr, float start, int note, float amp, float pan) {
    float f = midiHz((float)note);
    int len = (int)(kRate / f);
    if (len < 2) return;
    Buf ring(len);
    Rng rng(note * 977 + 5);
    for (float& s : ring) s = rng.range(-1, 1);
    size_t s0 = (size_t)(start * kRate), n = (size_t)(2.4f * kRate);
    int p = 0;
    for (size_t i = 0; i < n; i++) {
        float s = ring[p];
        int q = (p + 1) % len;
        ring[p] = (ring[p] + ring[q]) * 0.4975f;
        p = q;
        tr.add(s0 + i, s * amp * minf(1.0f, (n - i) / 4000.0f), pan);
    }
}
static void addStereo(Track& tr, float start, const Buf& b, float amp, float pan) {
    size_t s0 = (size_t)(start * kRate);
    for (size_t i = 0; i < b.size(); i++) tr.add(s0 + i, b[i] * amp, pan);
}

struct Chord { int root, third, fifth; };

static Track makeTrack(int id) {
    Track tr;
    const Chord Dm{50, 53, 57}, Bb{46, 50, 53}, Gm{43, 46, 50}, A{45, 49, 52}, C{48, 52, 55},
        Em{52, 55, 59}, F{53, 57, 60}, Cm{48, 51, 55}, Ab{44, 48, 51}, Fm{41, 44, 48}, G{43, 47, 50}, D{50, 54, 57};

    if (id == MUS_TITLE || id == MUS_MOOR || id == MUS_ABBEY || id == MUS_CITADEL || id == MUS_DAWN) {
        std::vector<Chord> prog;
        float bar = 4.0f;
        if (id == MUS_TITLE) prog = {Dm, Bb, Gm, A};
        if (id == MUS_MOOR) { prog = {Dm, Dm, Bb, C, Dm, Gm, Bb, A}; bar = 3.6f; }
        if (id == MUS_ABBEY) { prog = {Em, F, Em, Dm, Em, F, C, Em}; bar = 4.0f; }
        if (id == MUS_CITADEL) { prog = {Cm, Ab, Fm, G, Cm, Ab, Bb, G}; bar = 3.4f; }
        if (id == MUS_DAWN) { prog = {D, G, D, A, D, G, A, D}; bar = 3.0f; }
        tr.init(bar * prog.size());
        Rng rng(1000 + id);
        for (size_t i = 0; i < prog.size(); i++) {
            float t = i * bar;
            const Chord& c = prog[i];
            pad(tr, t, bar, c.root - 12, 0.20f, 0);
            pad(tr, t, bar, c.root, 0.11f, -0.4f);
            pad(tr, t, bar, c.third, 0.09f, 0.4f);
            pad(tr, t, bar, c.fifth, 0.09f, 0.1f);
            int notes[4] = {c.root + 12, c.third + 12, c.fifth + 12, c.root + 24};
            int count = id == MUS_DAWN ? 6 : (id == MUS_TITLE ? 4 : 3);
            for (int k = 0; k < count; k++) {
                if (id != MUS_DAWN && rng.f() < 0.25f) continue;
                int note = id == MUS_DAWN ? notes[k % 4] : notes[rng.irange(0, 3)];
                pluck(tr, t + k * bar / count, note, 0.10f, rng.range(-0.6f, 0.6f));
            }
            if (id == MUS_ABBEY && i % 4 == 0) {
                Buf bell = silence(6.0f);
                addBell(bell, 0, midiHz((float)c.root), 0.5f, 2.0f);
                addStereo(tr, t, bell, 0.22f, 0.3f);
            }
            if (id == MUS_DAWN) {
                Buf bell = silence(5.0f);
                addBell(bell, 0, midiHz((float)c.fifth + 12), 0.5f, 1.4f);
                addStereo(tr, t, bell, 0.18f, -0.2f);
            }
        }
    } else {
        bool fin = id == MUS_FINAL;
        float bpm = fin ? 144.0f : 126.0f, beat = 60.0f / bpm, bar = beat * 4;
        std::vector<Chord> prog = fin ? std::vector<Chord>{Cm, Cm, Ab, G, Cm, Fm, Ab, G} : std::vector<Chord>{Dm, Dm, Bb, A, Dm, Gm, Bb, A};
        tr.init(bar * prog.size());
        Buf kick = silence(0.3f), snare = silence(0.25f), tom = silence(0.35f);
        addTone(kick, 0, 0.3f, 0.9f, 130, 42, 0.002f, 0.09f);
        addNoise(snare, 0, 0.25f, 0.8f, 5000, 1500, 0.002f, 0.06f, 31);
        addTone(snare, 0, 0.15f, 0.3f, 210, 150, 0.002f, 0.04f);
        addTone(tom, 0, 0.35f, 0.6f, 150, 85, 0.003f, 0.12f);
        for (size_t i = 0; i < prog.size(); i++) {
            float t = i * bar;
            const Chord& c = prog[i];
            pad(tr, t, bar, c.root - 12, 0.22f, 0);
            pad(tr, t, bar, c.root + 12, 0.09f, -0.5f);
            pad(tr, t, bar, c.third + 12, 0.08f, 0.5f);
            pad(tr, t, bar, c.fifth + 12, 0.08f, 0);
            int pattern[8] = {c.root, c.root, c.fifth, c.root, c.third, c.root, c.fifth, c.third};
            for (int k = 0; k < 8; k++) {
                pluck(tr, t + k * beat * 0.5f, pattern[k], 0.17f, -0.25f);
                if (fin && k % 2 == 0) pluck(tr, t + k * beat * 0.5f, pattern[(k + 3) % 8] + 12, 0.10f, 0.35f);
            }
            for (int k = 0; k < 4; k++) {
                if (fin || k % 2 == 0) addStereo(tr, t + k * beat, kick, 0.42f, 0);
                if (k % 2 == 1) addStereo(tr, t + k * beat, snare, 0.26f, 0.15f);
            }
            addStereo(tr, t + beat * 3.5f, tom, 0.28f, -0.3f);
            if (i % 2 == 1) {
                addStereo(tr, t + beat * 2.75f, tom, 0.25f, 0.3f);
                addStereo(tr, t + beat * 3.25f, tom, 0.25f, 0.1f);
            }
        }
    }
    for (size_t i = 0; i < tr.l.size(); i++) {
        tr.l[i] = std::tanh(tr.l[i]);
        tr.r[i] = std::tanh(tr.r[i]);
    }
    return tr;
}

// ---------------------------------------------------------------- Mixer

struct Voice {
    const Buf* buf = nullptr;
    double pos = 0;
    float l = 0, r = 0, pitch = 1;
};

struct Mixer {
    HWAVEOUT dev = nullptr;
    HANDLE event = nullptr;
    std::thread thread;
    std::atomic<bool> quit{false};
    std::mutex lock;
    Buf sfx[SFX_COUNT];
    Track tracks[MUS_COUNT];
    std::atomic<bool> trackReady[MUS_COUNT];
    Voice voices[32];
    float master = 0.8f, musicVol = 0.6f, sfxVol = 0.8f;
    int target = MUS_NONE;
    float gain[MUS_COUNT] = {};
    size_t cursor[MUS_COUNT] = {};
    WAVEHDR hdr[kBuffers] = {};
    short data[kBuffers][kFrames * 2] = {};
    std::thread composer;
};
Mixer* S = nullptr;

static void mix(short* out) {
    float acc[kFrames * 2] = {};
    std::lock_guard<std::mutex> g(S->lock);
    for (int m = 1; m < MUS_COUNT; m++) {
        if (!S->trackReady[m]) continue;
        float want = m == S->target ? 1.0f : 0.0f;
        if (S->gain[m] <= 0.0f && want <= 0.0f) { S->cursor[m] = 0; continue; }
        const Track& t = S->tracks[m];
        for (int i = 0; i < kFrames; i++) {
            S->gain[m] += clampf(want - S->gain[m], -1.0f / (kRate * 1.5f), 1.0f / (kRate * 1.0f));
            size_t c = S->cursor[m];
            acc[i * 2] += t.l[c] * S->gain[m] * S->musicVol;
            acc[i * 2 + 1] += t.r[c] * S->gain[m] * S->musicVol;
            S->cursor[m] = c + 1 >= t.l.size() ? 0 : c + 1;
        }
    }
    for (Voice& v : S->voices) {
        if (!v.buf) continue;
        for (int i = 0; i < kFrames; i++) {
            size_t p = (size_t)v.pos;
            if (p + 1 >= v.buf->size()) { v.buf = nullptr; break; }
            float f = (float)(v.pos - p);
            float s = lerpf((*v.buf)[p], (*v.buf)[p + 1], f) * S->sfxVol;
            acc[i * 2] += s * v.l;
            acc[i * 2 + 1] += s * v.r;
            v.pos += v.pitch;
        }
    }
    for (int i = 0; i < kFrames * 2; i++) {
        float s = std::tanh(acc[i] * S->master);
        out[i] = (short)(s * 32000.0f);
    }
}

static void run() {
    while (!S->quit) {
        for (int i = 0; i < kBuffers; i++) {
            if (S->hdr[i].dwFlags & WHDR_DONE) {
                mix(S->data[i]);
                S->hdr[i].dwFlags &= ~WHDR_DONE;
                waveOutWrite(S->dev, &S->hdr[i], sizeof(WAVEHDR));
            }
        }
        WaitForSingleObject(S->event, 20);
    }
}

}  // namespace

namespace audio {

bool init() {
    S = new Mixer();
    for (auto& r : S->trackReady) r = false;
    S->event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    WAVEFORMATEX fmt = {};
    fmt.wFormatTag = WAVE_FORMAT_PCM;
    fmt.nChannels = 2;
    fmt.nSamplesPerSec = kRate;
    fmt.wBitsPerSample = 16;
    fmt.nBlockAlign = 4;
    fmt.nAvgBytesPerSec = kRate * 4;
    if (waveOutOpen(&S->dev, WAVE_MAPPER, &fmt, (DWORD_PTR)S->event, 0, CALLBACK_EVENT) != MMSYSERR_NOERROR) {
        logf("Audio non disponibile");
        CloseHandle(S->event);
        delete S;
        S = nullptr;
        return false;
    }
    for (int i = 0; i < SFX_COUNT; i++) S->sfx[i] = makeSfx(i);
    for (int i = 0; i < kBuffers; i++) {
        S->hdr[i].lpData = (LPSTR)S->data[i];
        S->hdr[i].dwBufferLength = sizeof(S->data[i]);
        waveOutPrepareHeader(S->dev, &S->hdr[i], sizeof(WAVEHDR));
        S->hdr[i].dwFlags |= WHDR_DONE;
    }
    // Le musiche sono composte in un thread separato per non rallentare l'avvio.
    S->composer = std::thread([] {
        for (int i = 1; i < MUS_COUNT && !S->quit; i++) {
            S->tracks[i] = makeTrack(i);
            S->trackReady[i] = true;
        }
    });
    S->thread = std::thread(run);
    return true;
}

void shutdown() {
    if (!S) return;
    S->quit = true;
    SetEvent(S->event);
    if (S->thread.joinable()) S->thread.join();
    if (S->composer.joinable()) S->composer.join();
    waveOutReset(S->dev);
    for (auto& h : S->hdr) waveOutUnprepareHeader(S->dev, &h, sizeof(WAVEHDR));
    waveOutClose(S->dev);
    CloseHandle(S->event);
    delete S;
    S = nullptr;
}

void play(Sfx s, float volume, float pan, float pitch) {
    if (!S || volume <= 0.01f) return;
    std::lock_guard<std::mutex> g(S->lock);
    Voice* best = &S->voices[0];
    for (Voice& v : S->voices) {
        if (!v.buf) { best = &v; break; }
        if (v.pos > best->pos) best = &v;
    }
    best->buf = &S->sfx[s];
    best->pos = 0;
    best->l = volume * (1.0f - maxf(pan, 0.0f));
    best->r = volume * (1.0f + minf(pan, 0.0f));
    best->pitch = clampf(pitch, 0.3f, 3.0f);
}

void music(Music m) {
    if (!S) return;
    std::lock_guard<std::mutex> g(S->lock);
    S->target = m;
}

void setVolumes(float master, float mus, float sfx) {
    if (!S) return;
    std::lock_guard<std::mutex> g(S->lock);
    S->master = master;
    S->musicVol = mus;
    S->sfxVol = sfx;
}

}  // namespace audio
