// Control remapping (runtime/hle/bindings.c): which controller button or key drives each Switch input. Edited from the
// menu's Buttons page (runtime/ui/menu.mm), saved in novarecomp.ini.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef union SDL_Event SDL_Event;

// Switch inputs, in nn::hid's button order, then the keyboard's stick directions
enum {
    BIND_A, BIND_B, BIND_X, BIND_Y, BIND_LSTICK, BIND_RSTICK, BIND_L, BIND_R, BIND_ZL, BIND_ZR, BIND_PLUS, BIND_MINUS,
    BIND_LEFT, BIND_UP, BIND_RIGHT, BIND_DOWN,
    BIND_PAD_COUNT,  // controller: the 16 buttons (its sticks stay the sticks)
    BIND_LS_UP = BIND_PAD_COUNT, BIND_LS_DOWN, BIND_LS_LEFT, BIND_LS_RIGHT,
    BIND_RS_UP, BIND_RS_DOWN, BIND_RS_LEFT, BIND_RS_RIGHT,
    BIND_KEY_COUNT   // keyboard: the buttons and both sticks
};
enum { BIND_DEV_PAD, BIND_DEV_KEY };
// Controller binding values: an SDL_GamepadButton, or the analog triggers as buttons. The four face buttons are named by
// where a Switch controller has them (east: A, south: B, north: X, west: Y): bind_face says which one a button is
enum { PADB_LTRIGGER = 26 /* SDL_GAMEPAD_BUTTON_COUNT */, PADB_RTRIGGER, PADB_HOST_COUNT };
// Keyboard binding values: an SDL_Scancode, or a mouse button or the wheel past them
enum { BIND_MOUSE_LEFT = 512 /* SDL_SCANCODE_COUNT */, BIND_MOUSE_MIDDLE, BIND_MOUSE_RIGHT, BIND_MOUSE_X1, BIND_MOUSE_X2,
       BIND_WHEEL_UP, BIND_WHEEL_DOWN, BIND_KEY_HOST_COUNT };

extern int16_t g_bind_pad[BIND_PAD_COUNT];  // PADB value per Switch button
extern int16_t g_bind_key[BIND_KEY_COUNT];  // SDL_Scancode / BIND_MOUSE_* per input (0: none)

// The face buttons (g_settings.face_buttons). FACE_LABELS: a button is what its label says, wherever it sits - Cross, or an
// Xbox controller's A at the bottom, is A, which jumps, talks and confirms, and B goes back -; FACE_NINTENDO: what a Switch
// controller has in its place. bind_face: the face button (an SDL_GamepadButton; others unchanged) -> the one of a Switch
// controller it stands for; which: the controller (SDL_JoystickID), 0 the game's.
int bind_face(uint32_t which, int host);

const char *bind_input_name(int slot);         // "A", "D-pad Up", "Left stick Up"
const char *bind_input_action(int slot);       // what Galaxy does with it ("Jump, confirm, grab"), or ""
const char *bind_pad_label(int host);          // a controller binding in the words of the controller connected, or of the "Buttons shown" chosen
const char *bind_key_label(int host);          // a key or mouse button, as novarecomp.ini has it
int bind_key_from_name(const char *name);      // ... and back (0: unknown)
int bind_pad_from_name(const char *name);      // "south", "ltrigger" ... (novarecomp.ini) -> PADB value, -1: unknown
void bind_reset(int dev);

// "Choose a binding, then press": the next button or key is taken, BIND_CAPTURE_MS without one or Escape ends it. An input
// already on it changes places with this one.
#define BIND_CAPTURE_MS 5000
void bind_capture_begin(int dev, int slot);
bool bind_capture_active(int *dev, int *slot, int *ms_left);  // (also ends one whose time is up: poll it)
bool bind_capture_event(const SDL_Event *e);  // (the event thread, before anything else sees it) true: the capture's
// Last change for the menu: 0 none, 1 set, 2 swapped (with *other), 3 canceled, 4 timed out, 5 reset; *serial bumps
int bind_last_result(int *dev, int *slot, int *other, int *serial);

// novarecomp.ini: bind_pad_<input> / bind_key_<input>, only those that differ from the defaults
bool bind_settings_load(const char *key, const char *val);
void bind_settings_save(void (*put)(void *ctx, const char *fmt, ...), void *ctx);

#ifdef __cplusplus
}
#endif
