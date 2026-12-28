#include "window.h"
#include <cmath>
#include <cstring>

LRESULT CALLBACK Window::proc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCCREATE) {
        auto* cs = (CREATESTRUCTW*)lp;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        ((Window*)cs->lpCreateParams)->hwnd = h;
    }
    auto* self = (Window*)GetWindowLongPtrW(h, GWLP_USERDATA);
    return self ? self->handle(msg, wp, lp) : DefWindowProcW(h, msg, wp, lp);
}

bool Window::create(const wchar_t* title, int w, int h, bool visible) {
    // Evita che Windows ridimensioni l'immagine sui monitor ad alta densità.
    typedef BOOL(WINAPI * DpiFn)(HANDLE);
    if (auto fn = (DpiFn)(void*)GetProcAddress(GetModuleHandleW(L"user32.dll"), "SetProcessDpiAwarenessContext"))
        fn((HANDLE)-4);  // PER_MONITOR_AWARE_V2

    HINSTANCE inst = GetModuleHandleW(nullptr);
    WNDCLASSW wc = {};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW);
    wc.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    wc.lpszClassName = L"VesproWindow";
    RegisterClassW(&wc);

    RECT r = {0, 0, w, h};
    AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
    int ww = r.right - r.left, wh = r.bottom - r.top;
    int x = (GetSystemMetrics(SM_CXSCREEN) - ww) / 2, y = (GetSystemMetrics(SM_CYSCREEN) - wh) / 2;
    width = w;
    height = h;
    CreateWindowExW(0, wc.lpszClassName, title, WS_OVERLAPPEDWINDOW, x < 0 ? 0 : x, y < 0 ? 0 : y, ww, wh,
                    nullptr, nullptr, inst, this);
    if (!hwnd) return false;

    RAWINPUTDEVICE rid = {0x01, 0x02, 0, hwnd};
    RegisterRawInputDevices(&rid, 1, sizeof(rid));

    const wchar_t* dlls[] = {L"xinput1_4.dll", L"xinput9_1_0.dll"};
    for (const wchar_t* d : dlls) {
        if (HMODULE m = LoadLibraryW(d)) {
            getState = (GetStateFn)(void*)GetProcAddress(m, "XInputGetState");
            if (getState) break;
        }
    }
    if (visible) {
        ShowWindow(hwnd, SW_SHOW);
        SetForegroundWindow(hwnd);
    }
    return true;
}

LRESULT Window::handle(UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CLOSE:
        running = false;
        return 0;
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            int w = LOWORD(lp), h = HIWORD(lp);
            if (w > 0 && h > 0 && (w != width || h != height)) {
                width = w;
                height = h;
                resized = true;
            }
        }
        return 0;
    case WM_SETFOCUS:
        focused = true;
        applyClip();
        return 0;
    case WM_KILLFOCUS:
        focused = false;
        memset(in.key, 0, sizeof(in.key));
        memset(in.mouse, 0, sizeof(in.mouse));
        ClipCursor(nullptr);
        return 0;
    case WM_SETCURSOR:
        if (captured && focused && LOWORD(lp) == HTCLIENT) {
            SetCursor(nullptr);
            return TRUE;
        }
        break;
    case WM_KEYDOWN:
        if (wp < 256) {
            if (!(lp & (1 << 30))) in.keyHit[wp] = true;
            in.key[wp] = true;
        }
        return 0;
    case WM_KEYUP:
        if (wp < 256) in.key[wp] = false;
        return 0;
    case WM_SYSKEYDOWN:
        if (wp == VK_RETURN) {
            if (!(lp & (1 << 30))) toggleFullscreen = true;
            return 0;
        }
        break;
    case WM_SYSCHAR:
        if (wp == VK_RETURN) return 0;
        break;
    case WM_SYSCOMMAND:
        if ((wp & 0xFFF0) == SC_KEYMENU) return 0;  // Alt da solo non apre il menu
        break;
    case WM_LBUTTONDOWN: in.mouse[0] = in.mouseHit[0] = true; SetCapture(hwnd); return 0;
    case WM_RBUTTONDOWN: in.mouse[1] = in.mouseHit[1] = true; SetCapture(hwnd); return 0;
    case WM_MBUTTONDOWN: in.mouse[2] = in.mouseHit[2] = true; SetCapture(hwnd); return 0;
    case WM_LBUTTONUP: in.mouse[0] = false; ReleaseCapture(); return 0;
    case WM_RBUTTONUP: in.mouse[1] = false; ReleaseCapture(); return 0;
    case WM_MBUTTONUP: in.mouse[2] = false; ReleaseCapture(); return 0;
    case WM_MOUSEMOVE: {
        int x = (short)LOWORD(lp), y = (short)HIWORD(lp);
        if (x != in.mouseX || y != in.mouseY) in.mouseMoved = true;
        in.mouseX = x;
        in.mouseY = y;
        return 0;
    }
    case WM_INPUT: {
        RAWINPUT raw;
        UINT size = sizeof(raw);
        if (GetRawInputData((HRAWINPUT)lp, RID_INPUT, &raw, &size, sizeof(RAWINPUTHEADER)) != (UINT)-1 &&
            raw.header.dwType == RIM_TYPEMOUSE && !(raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE)) {
            if (focused) {
                in.mouseDX += (float)raw.data.mouse.lLastX;
                in.mouseDY += (float)raw.data.mouse.lLastY;
            }
        }
        break;  // DefWindowProc deve ripulire il messaggio
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void Window::applyClip() {
    if (captured && focused) {
        RECT r;
        GetClientRect(hwnd, &r);
        POINT c = {(r.right - r.left) / 2, (r.bottom - r.top) / 2};
        ClientToScreen(hwnd, &c);
        RECT clip = {c.x, c.y, c.x + 1, c.y + 1};
        ClipCursor(&clip);
        SetCursor(nullptr);
    } else {
        ClipCursor(nullptr);
    }
}

void Window::setCapture(bool on) {
    if (on == captured) return;
    captured = on;
    applyClip();
    if (!on) SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW));
}

void Window::setFullscreen(bool on) {
    if (on == fullscreen) return;
    fullscreen = on;
    DWORD style = (DWORD)GetWindowLongW(hwnd, GWL_STYLE);
    if (on) {
        MONITORINFO mi = {sizeof(mi)};
        if (GetWindowPlacement(hwnd, &placement) &&
            GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTOPRIMARY), &mi)) {
            SetWindowLongW(hwnd, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
            SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                         mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                         SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
        }
    } else {
        SetWindowLongW(hwnd, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd, &placement);
        SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    applyClip();
}

static float stickAxis(SHORT v, int dead) {
    float f = (float)v;
    if (std::fabs(f) < dead) return 0.0f;
    float s = (std::fabs(f) - dead) / (32767.0f - dead);
    if (s > 1) s = 1;
    return f < 0 ? -s : s;
}

void Window::pollPad() {
    if (!getState || !usePad) return;
    XINPUT_STATE st = {};
    // Interrogare slot vuoti è lento: si cerca un pad al massimo una volta al secondo.
    if (padIndex < 0) {
        ULONGLONG now = GetTickCount64();
        if (now < nextPadScan) return;
        nextPadScan = now + 1000;
        for (int i = 0; i < 4; i++)
            if (getState(i, &st) == ERROR_SUCCESS) { padIndex = i; break; }
        if (padIndex < 0) return;
    }
    if (getState(padIndex, &st) != ERROR_SUCCESS) {
        padIndex = -1;
        in.pad = false;
        in.padDown = in.padHit = 0;
        in.lx = in.ly = in.rx = in.ry = 0;
        in.lt = in.rt = false;
        return;
    }
    const XINPUT_GAMEPAD& g = st.Gamepad;
    bool lt = g.bLeftTrigger > 60, rt = g.bRightTrigger > 60;
    in.pad = true;
    in.padHit = (unsigned short)(g.wButtons & ~in.padDown);
    in.padDown = g.wButtons;
    in.ltHit = lt && !in.lt;
    in.rtHit = rt && !in.rt;
    in.lt = lt;
    in.rt = rt;
    in.lx = stickAxis(g.sThumbLX, 7849);
    in.ly = stickAxis(g.sThumbLY, 7849);
    in.rx = stickAxis(g.sThumbRX, 8689);
    in.ry = stickAxis(g.sThumbRY, 8689);
}

void Window::pump() {
    memset(in.keyHit, 0, sizeof(in.keyHit));
    memset(in.mouseHit, 0, sizeof(in.mouseHit));
    in.mouseDX = in.mouseDY = 0;
    in.mouseMoved = false;
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    pollPad();
    // XInput risponde anche in secondo piano: senza primo piano il controller va ignorato del tutto.
    if (!focused) {
        in.padHit = in.padDown = 0;
        in.lx = in.ly = in.rx = in.ry = 0;
        in.lt = in.rt = in.ltHit = in.rtHit = false;
    }
}

void Window::destroy() {
    ClipCursor(nullptr);
    if (hwnd) DestroyWindow(hwnd);
    hwnd = nullptr;
}
