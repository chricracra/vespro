// VESPRO - L'Ora Pendente. Punto d'ingresso e ciclo principale.
#include <windows.h>
#include <shellapi.h>
#include <string>
#include "game/input_map.h"
#include "game/scene.h"
#include "platform/window.h"

int runTests(const std::wstring& dir);
int runShots(const std::wstring& dir, bool onlyTechniques);
int runCity(const std::wstring& dir, float every);
int runCharacters(const std::wstring& dir);
int runMemories(const std::wstring& dir);
int runClosure(const std::wstring& dir);
int runScenes(const std::wstring& dir);

namespace {

static LONG WINAPI crashHandler(EXCEPTION_POINTERS* e) {
    logf("Errore fatale: codice 0x%08lx all'indirizzo %p", (unsigned long)e->ExceptionRecord->ExceptionCode,
         e->ExceptionRecord->ExceptionAddress);
    ClipCursor(nullptr);
    MessageBoxW(nullptr, L"Il gioco si è chiuso per un errore.\nDettagli in %LOCALAPPDATA%\\Vespro\\vespro.log", L"Vespro",
                MB_ICONERROR);
    return EXCEPTION_EXECUTE_HANDLER;
}

static int runGame(bool forceWindowed) {
    logOpen(appDataDir() + L"\\vespro.log");
    SetUnhandledExceptionFilter(crashHandler);

    Window window;
    if (!window.create(L"Vespro - L'Ora Pendente", 1600, 900, true)) return 1;
    static Renderer renderer;
    if (!renderer.init(window.hwnd, window.width, window.height)) {
        MessageBoxW(window.hwnd, L"Impossibile inizializzare Direct3D 11.\nDettagli in %LOCALAPPDATA%\\Vespro\\vespro.log",
                    L"Vespro", MB_ICONERROR);
        return 2;
    }
    // Schermata di caricamento: shader, texture e cieli.
    auto progress = [&](const char* text, float amount) {
        window.pump();
        if (window.resized) {
            window.resized = false;
            renderer.resize(window.width, window.height);
        }
        renderer.loadingFrame(text, amount);
    };
    progress("Il vespro si addensa…", 0.0f);
    LARGE_INTEGER loadStart, loadEnd, loadFreq;
    QueryPerformanceFrequency(&loadFreq);
    QueryPerformanceCounter(&loadStart);
    // I personaggi scolpiti richiedono piu tempo del resto: occupano la seconda parte della barra.
    if (!renderer.load(findAssets(), appDataDir() + L"\\shaders", [&](const char* text, float amount) { progress(text, amount * 0.4f); })) {
        MessageBoxW(window.hwnd, L"Caricamento della grafica fallito.\nDettagli in %LOCALAPPDATA%\\Vespro\\vespro.log", L"Vespro",
                    MB_ICONERROR);
        return 2;
    }
    progress("Vesto i personaggi…", 0.4f);
    loadCharacters(renderer, findAssets(), [&](float done) { progress("Vesto i personaggi…", 0.4f + 0.6f * done); });
    QueryPerformanceCounter(&loadEnd);
    logf("Grafica caricata in %.1f s", (double)(loadEnd.QuadPart - loadStart.QuadPart) / loadFreq.QuadPart);

    static Game game;
    game.init(true);
    uploadWorld(renderer, game.world);
    // La copia in memoria dei muri non serve piu: sta gia sulla scheda video.
    for (StaticChunk& c : game.world.chunks) c.mesh = MeshData();
    for (ModuleDef& m : game.world.modules) m.mesh = MeshData();
    game.world.copies = std::vector<StaticCopy>();
    game.world.grass = std::vector<GrassBlade>();
    audio::init();

    InputMapper mapper;
    GameInput input;
    LARGE_INTEGER freq, prev, now;
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&prev);
    float accumulator = 0;
    int frames = 0, attacks = 0, dodges = 0;
    double frameSum = 0, frameWorst = 0;
    State lastState = ST_IDLE;

    while (window.running && !game.quit) {
        window.pump();
        QueryPerformanceCounter(&now);
        double frameTime = (double)(now.QuadPart - prev.QuadPart) / (double)freq.QuadPart;
        float dt = clampf((float)frameTime, 0.0f, 0.1f);
        prev = now;
        if (IsIconic(window.hwnd)) {
            if (game.mode == M_PLAY) { input.pause = true; game.update(input, kStep); input.clearEdges(); }
            Sleep(30);
            continue;
        }

        if (window.toggleFullscreen) {
            window.toggleFullscreen = false;
            game.settings.gfx.fullscreen = !game.settings.gfx.fullscreen;
            game.saveSettings();
        }
        if (window.fullscreen != (game.settings.gfx.fullscreen && !forceWindowed))
            window.setFullscreen(game.settings.gfx.fullscreen && !forceWindowed);
        if (window.resized) {
            window.resized = false;
            renderer.resize(window.width, window.height);
        }
        renderer.applySettings(game.settings.gfx);
        game.screenW = renderer.width();
        game.screenH = renderer.height();

        mapper.gather(window.in, window.captured, dt, input);
        if (!window.focused && game.mode == M_PLAY) input.pause = true;

        if (window.captured && game.mode == M_PLAY) {
            float k = 0.00045f * game.settings.sensitivity;
            float inv = game.settings.invertY ? -1.0f : 1.0f;
            float yaw = window.in.mouseDX * k, pitch = window.in.mouseDY * k * inv;
            if (window.in.pad) {
                float ps = game.settings.sensitivity / 5.0f;
                yaw += window.in.rx * 3.0f * dt * ps;
                pitch -= window.in.ry * 2.0f * dt * ps * inv;
            }
            game.look(yaw, pitch);
        }

        // L'introduzione non va avanti se si guarda altrove.
        accumulator = !window.focused && game.mode == M_INTRO ? 0.0f : accumulator + dt;
        int steps = 0;
        while (accumulator >= kStep && steps < 5) {
            game.update(input, kStep);
            input.clearEdges();
            accumulator -= kStep;
            steps++;
        }
        if (steps == 5) accumulator = 0;
        window.setCapture(window.focused && (game.mode == M_PLAY || game.mode == M_INTRO));

        drawFrame(game, renderer, accumulator / kStep, dt);
        renderer.present(game.settings.gfx.vsync);

        State state = game.player().state;
        if (state != lastState) {
            attacks += state == ST_ATTACK;
            dodges += state == ST_ROLL || state == ST_BACKSTEP;
            lastState = state;
        }
        if (++frames > 120) {   // i primi fotogrammi includono il caricamento
            frameSum += frameTime;
            frameWorst = frameTime > frameWorst ? frameTime : frameWorst;
        }
    }

    Vec3 at = game.player().pos;
    logf("Sessione: modo %d, posizione (%.1f, %.1f), camera %.2f, attacchi %d, schivate %d", (int)game.mode, at.x, at.z,
         game.camYaw, attacks, dodges);
    if (frames > 120)
        logf("Fotogrammi %d a %dx%d: media %.2f ms, peggiore %.1f ms", frames, renderer.width(), renderer.height(),
             1000.0 * frameSum / (frames - 120), 1000.0 * frameWorst);
    for (const GpuTiming& t : renderer.timings()) logf("GPU %s: %.2f ms", t.name, t.ms);

    if (game.inSession) game.saveGame();
    game.saveSettings();
    window.setCapture(false);
    audio::shutdown();
    renderer.shutdown();
    window.destroy();
    return 0;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring mode, dir;
    bool windowed = false;
    for (int i = 1; i < argc; i++) {
        std::wstring a = argv[i];
        if ((a == L"--test" || a == L"--shots" || a == L"--tecniche" || a == L"--motion" || a == L"--personaggi" || a == L"--citta" || a == L"--tempi" || a == L"--monumenti" || a == L"--ricordi" || a == L"--chiusura" || a == L"--scene") && i + 1 < argc) {
            mode = a;
            dir = argv[++i];
        } else if (a == L"--windowed") {
            windowed = true;
        }
    }
    LocalFree(argv);
    if (mode == L"--test") return runTests(dir);
    if (mode == L"--shots") return runShots(dir, false);
    if (mode == L"--tecniche") return runShots(dir, true);
    if (mode == L"--motion") return runMotion(dir);
    if (mode == L"--personaggi") return runCharacters(dir);
    if (mode == L"--citta") return runCity(dir, 34.0f);
    if (mode == L"--tempi") return runCity(dir, 0.0f);
    if (mode == L"--monumenti") return runCity(dir, -1.0f);
    if (mode == L"--ricordi") return runMemories(dir);
    if (mode == L"--chiusura") return runClosure(dir);
    if (mode == L"--scene") return runScenes(dir);
    return runGame(windowed);
}
