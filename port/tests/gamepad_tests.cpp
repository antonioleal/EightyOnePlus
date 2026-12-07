/* EightyOne+ - tests for the SDL3 game controller source
 * (port/gui/gamepads.cpp), with SDL's virtual gamepad: what a controller's
 * sticks, D-pad and buttons become for upstream's joystick code.
 *
 *   eo-gamepad-tests [--list]   --list: also print the real controllers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */
#include "gamepads.h"

#include <SDL3/SDL.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <string>

// What Gamepads publishes (the emulator's EO_SetJoystick, stubbed).
static struct
{
        int connected;
        std::string name;
        unsigned x, y, z, r, buttons;
} published[16];

// The stub: records what was published for each slot.
extern "C" void EO_SetJoystick(int id, int connected, const char* name,
                               unsigned x, unsigned y, unsigned z, unsigned r, unsigned buttons)
{
        if (id < 0 || id >= 16) return;
        published[id].connected = connected;
        if (name) published[id].name = name;
        published[id].x = x;
        published[id].y = y;
        published[id].z = z;
        published[id].r = r;
        published[id].buttons = buttons;
}

static int failures = 0;        // failed checks (exit status 1 if any)
// One check: prints "ok"/"FAIL" and the description.
#define CHECK(cond, what) do { \
        if (cond) printf("  ok   %s\n", what); \
        else { printf("  FAIL %s\n", what); failures++; } } while (0)

// The slot Gamepads gave the controller called 'name' (-1: none).
static int SlotOf(const char* name)
{
        for (int i = 0; i < 16; i++)
                if (published[i].connected && published[i].name == name) return i;
        return -1;
}

// Enough Update() calls for a plug-in or removal to be detected.
static void Settle(Gamepads& pads)
{
        for (int i = 0; i < 30; i++) pads.Update();     // past the detection countdown
}

// Checks the signal handlers, then plugs in SDL virtual gamepads and
// checks what Gamepads publishes for their sticks, D-pad and buttons.
int main(int argc, char** argv)
{
        bool list = argc > 1 && !strcmp(argv[1], "--list");
        Gamepads pads;
        Settle(pads);

#ifndef _WIN32  // (Windows has no sigaction, nor SIGTERM from outside)
        printf("signals\n");
        struct sigaction term, interrupt;
        sigaction(SIGTERM, NULL, &term);
        sigaction(SIGINT, NULL, &interrupt);
        CHECK(term.sa_handler == SIG_DFL && interrupt.sa_handler == SIG_DFL,
              "SDL leaves SIGTERM/SIGINT alone (the program can be killed)");
#endif

        if (list)
        {
                printf("controllers found by SDL:\n");
                for (int i = 0; i < 16; i++)
                        if (published[i].connected)
                                printf("  %d: %s\n", i + 1, published[i].name.c_str());
        }

        printf("virtual gamepad\n");
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        desc.name = "EightyOne Test Pad";
        SDL_JoystickID id = SDL_AttachVirtualJoystick(&desc);
        CHECK(id != 0, "SDL virtual gamepad attached");
        SDL_Joystick* stick = SDL_OpenJoystick(id);
        Settle(pads);
        int slot = SlotOf("EightyOne Test Pad");
        CHECK(slot >= 0, "the gamepad is published with its name");
        if (slot < 0 || !stick) return 1;
        CHECK(published[slot].x == 32768 && published[slot].y == 32768 && published[slot].buttons == 0,
              "centred, no buttons");

        SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, -32768);
        SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHTY, 32767);
        pads.Update();
        CHECK(published[slot].x == 0 && published[slot].r == 65535, "left stick -> X, right stick -> R");
        SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, 0);
        SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHTY, 0);

        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_DPAD_UP, true);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, true);
        pads.Update();
        CHECK(published[slot].y == 0 && published[slot].x == 65535, "D-pad up/right -> Y/X at their ends");
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_DPAD_UP, false);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, false);

        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_SOUTH, true);
        pads.Update();
        CHECK(published[slot].buttons & 0x3FF, "A/cross -> a fire button");
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_SOUTH, false);
        SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
        pads.Update();
        CHECK(published[slot].buttons & 0x3FF, "right trigger -> a fire button");
        SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 0);
        pads.Update();
        CHECK(published[slot].buttons == 0, "all released");

        SDL_CloseJoystick(stick);
        SDL_DetachVirtualJoystick(id);
        Settle(pads);
        CHECK(!published[slot].connected, "unplugged: no longer published");

        printf("%s: %d failure(s)\n", failures ? "FAILED" : "PASSED", failures);
        return failures ? 1 : 0;
}
