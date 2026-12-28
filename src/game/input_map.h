#pragma once
#include "../platform/window.h"
#include "types.h"

// Traduce tastiera, mouse e controller nelle azioni di gioco.
struct InputMapper {
    float bHeld = 0, stickCooldown = 0;

    void gather(const RawInput& r, bool captured, float dt, GameInput& out) {
        auto pad = [&](int b) { return r.pad && (r.padDown & b) != 0; };
        auto padHit = [&](int b) { return r.pad && (r.padHit & b) != 0; };

        float mx = (r.key['D'] ? 1.0f : 0.0f) - (r.key['A'] ? 1.0f : 0.0f);
        float my = (r.key['W'] ? 1.0f : 0.0f) - (r.key['S'] ? 1.0f : 0.0f);
        if (r.pad) { mx += r.lx; my += r.ly; }
        out.moveX = clampf(mx, -1, 1);
        out.moveY = clampf(my, -1, 1);

        // Controller, tasto B: tocco = schivata, tenuto = corsa.
        bool dodgePad = false;
        if (pad(XINPUT_GAMEPAD_B)) bHeld += dt;
        else {
            dodgePad = bHeld > 0 && bHeld < 0.24f;
            bHeld = 0;
        }
        out.sprint = r.key[VK_SHIFT] || bHeld >= 0.24f;
        out.block = (captured && r.mouse[1]) || pad(XINPUT_GAMEPAD_LEFT_SHOULDER);
        out.heavyHeld = r.key['F'] || r.rt;
        out.crouch |= r.keyHit[VK_CONTROL] || padHit(XINPUT_GAMEPAD_LEFT_THUMB);
        out.art |= r.keyHit['V'] || r.ltHit;

        out.blockPressed |= (captured && r.mouseHit[1]) || padHit(XINPUT_GAMEPAD_LEFT_SHOULDER);
        out.light |= (captured && r.mouseHit[0]) || padHit(XINPUT_GAMEPAD_RIGHT_SHOULDER);
        out.heavy |= r.keyHit['F'] || r.rtHit;
        out.dodge |= r.keyHit[VK_SPACE] || dodgePad;
        out.jump |= r.keyHit['C'] || padHit(XINPUT_GAMEPAD_A);
        out.heal |= r.keyHit['R'] || padHit(XINPUT_GAMEPAD_X);
        out.interact |= r.keyHit['E'] || padHit(XINPUT_GAMEPAD_Y);
        out.lock |= r.keyHit['Q'] || (captured && r.mouseHit[2]) || padHit(XINPUT_GAMEPAD_RIGHT_THUMB);
        out.pause |= r.keyHit[VK_ESCAPE] || padHit(XINPUT_GAMEPAD_START);
        out.map |= r.keyHit['M'] || padHit(XINPUT_GAMEPAD_BACK);

        // Menu
        stickCooldown -= dt;
        int sy = 0, sx = 0;
        if (r.pad && stickCooldown <= 0) {
            sy = r.ly > 0.6f ? 1 : (r.ly < -0.6f ? -1 : 0);
            sx = r.lx > 0.6f ? 1 : (r.lx < -0.6f ? -1 : 0);
            if (sx || sy) stickCooldown = 0.2f;
        }
        out.up |= r.keyHit['W'] || r.keyHit[VK_UP] || padHit(XINPUT_GAMEPAD_DPAD_UP) || sy > 0;
        out.down |= r.keyHit['S'] || r.keyHit[VK_DOWN] || padHit(XINPUT_GAMEPAD_DPAD_DOWN) || sy < 0;
        out.left |= r.keyHit['A'] || r.keyHit[VK_LEFT] || padHit(XINPUT_GAMEPAD_DPAD_LEFT) || sx < 0;
        out.right |= r.keyHit['D'] || r.keyHit[VK_RIGHT] || padHit(XINPUT_GAMEPAD_DPAD_RIGHT) || sx > 0;
        out.confirm |= r.keyHit[VK_RETURN] || r.keyHit[VK_SPACE] || r.keyHit['E'] || padHit(XINPUT_GAMEPAD_A);
        out.back |= r.keyHit[VK_ESCAPE] || r.keyHit[VK_BACK] || padHit(XINPUT_GAMEPAD_B);
        out.mouseX = r.mouseX;
        out.mouseY = r.mouseY;
        out.mouseMoved |= r.mouseMoved;
        out.click |= r.mouseHit[0];
    }
};
