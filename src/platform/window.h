// Finestra Win32, tastiera, mouse (raw input) e gamepad (XInput).
#pragma once
#include <windows.h>
#include <xinput.h>

struct RawInput {
    bool key[256] = {};
    bool keyHit[256] = {};     // premuto in questo frame
    bool mouse[3] = {};        // sinistro, destro, centrale
    bool mouseHit[3] = {};
    float mouseDX = 0, mouseDY = 0;
    int mouseX = 0, mouseY = 0;
    bool mouseMoved = false;
    bool pad = false;
    unsigned short padDown = 0, padHit = 0;
    float lx = 0, ly = 0, rx = 0, ry = 0;
    bool lt = false, rt = false, ltHit = false, rtHit = false;
};

struct Window {
    HWND hwnd = nullptr;
    int width = 1280, height = 720;
    bool running = true;
    bool focused = true;
    bool resized = false;
    bool fullscreen = false;
    bool captured = false;
    bool usePad = true;              // i test lo spengono: un controller collegato non deve guidarli
    bool toggleFullscreen = false;   // richiesto con Alt+Invio
    RawInput in;

    bool create(const wchar_t* title, int w, int h, bool visible);
    void pump();
    void setCapture(bool on);
    void setFullscreen(bool on);
    void destroy();

private:
    typedef DWORD(WINAPI* GetStateFn)(DWORD, XINPUT_STATE*);
    GetStateFn getState = nullptr;
    int padIndex = -1;
    ULONGLONG nextPadScan = 0;
    WINDOWPLACEMENT placement = {sizeof(WINDOWPLACEMENT)};

    void pollPad();
    void applyClip();
    LRESULT handle(UINT msg, WPARAM wp, LPARAM lp);
    static LRESULT CALLBACK proc(HWND h, UINT msg, WPARAM wp, LPARAM lp);
};
