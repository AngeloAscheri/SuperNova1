// Control remapping: the tables runtime/hle/input.c reads on every input event (so a change applies at once), the capture
// behind the menu's "Press it now", and their novarecomp.ini lines. See runtime/input_bind.h.
#include <SDL3/SDL.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "../input_bind.h"
#include "../settings.h"

_Static_assert(PADB_LTRIGGER == SDL_GAMEPAD_BUTTON_COUNT, "trigger pseudo-buttons follow SDL's buttons");
_Static_assert(BIND_MOUSE_LEFT == SDL_SCANCODE_COUNT, "mouse buttons follow SDL's scancodes");

// Controller: as on a Switch one, the triggers ZL and ZR.
// Keyboard and mouse: WASD moves, the arrows turn the camera, the mouse is the Star Pointer (runtime/hle/pointer.c): its
// left button grabs and confirms (A: input.c), its right one shoots Star Bits (ZR). Space jumps and confirms (A), Left
// Shift spins (Y), Left Ctrl crouches (ZL), Q puts the camera behind Mario (L), R the pointer in the middle (R), Esc
// pauses (Plus), Tab is Minus, Backspace goes back (B).
#define DEF_PAD { \
    SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_NORTH, SDL_GAMEPAD_BUTTON_WEST, \
    SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, \
    SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, PADB_LTRIGGER, PADB_RTRIGGER, SDL_GAMEPAD_BUTTON_START, SDL_GAMEPAD_BUTTON_BACK, \
    SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_UP, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_DOWN}
#define DEF_KEY { \
    SDL_SCANCODE_SPACE, SDL_SCANCODE_BACKSPACE, SDL_SCANCODE_X, SDL_SCANCODE_LSHIFT, 0, 0, \
    SDL_SCANCODE_Q, SDL_SCANCODE_R, SDL_SCANCODE_LCTRL, BIND_MOUSE_RIGHT, SDL_SCANCODE_ESCAPE, SDL_SCANCODE_TAB, \
    SDL_SCANCODE_F, SDL_SCANCODE_T, SDL_SCANCODE_H, SDL_SCANCODE_G, \
    SDL_SCANCODE_W, SDL_SCANCODE_S, SDL_SCANCODE_A, SDL_SCANCODE_D, \
    SDL_SCANCODE_UP, SDL_SCANCODE_DOWN, SDL_SCANCODE_LEFT, SDL_SCANCODE_RIGHT}
static const int16_t k_def_pad[BIND_PAD_COUNT] = DEF_PAD, k_def_key[BIND_KEY_COUNT] = DEF_KEY;
int16_t g_bind_pad[BIND_PAD_COUNT] = DEF_PAD, g_bind_key[BIND_KEY_COUNT] = DEF_KEY;

// runtime/hle/input.c: the game's controller, as noted on the event thread (the game's threads never ask SDL: its
// joystick lock can hold them up)
extern int input_pad_type(void);        // SDL_GamepadType, -1: none
extern int input_pad_label(int host);   // SDL_GamepadButtonLabel

int bind_face(uint32_t which, int host) {
    if (host < SDL_GAMEPAD_BUTTON_SOUTH || host > SDL_GAMEPAD_BUTTON_NORTH || g_settings.face_buttons == FACE_NINTENDO) return host;
    SDL_Gamepad *p = which ? SDL_GetGamepadFromID((SDL_JoystickID)which) : NULL;
    switch (p ? (int)SDL_GetGamepadButtonLabel(p, (SDL_GamepadButton)host) : input_pad_label(host)) {
    case SDL_GAMEPAD_BUTTON_LABEL_A: case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return SDL_GAMEPAD_BUTTON_EAST;
    case SDL_GAMEPAD_BUTTON_LABEL_B: case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return SDL_GAMEPAD_BUTTON_SOUTH;
    case SDL_GAMEPAD_BUTTON_LABEL_X: case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return SDL_GAMEPAD_BUTTON_NORTH;
    case SDL_GAMEPAD_BUTTON_LABEL_Y: case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return SDL_GAMEPAD_BUTTON_WEST;
    default:  // (not labeled, as far as SDL knows: as an Xbox controller, as most are)
        return host == SDL_GAMEPAD_BUTTON_SOUTH ? SDL_GAMEPAD_BUTTON_EAST : host == SDL_GAMEPAD_BUTTON_EAST ? SDL_GAMEPAD_BUTTON_SOUTH
             : host == SDL_GAMEPAD_BUTTON_WEST ? SDL_GAMEPAD_BUTTON_NORTH : SDL_GAMEPAD_BUTTON_WEST;
    }
}

static const char *const k_ini[BIND_KEY_COUNT] = {
    "a", "b", "x", "y", "lstick", "rstick", "l", "r", "zl", "zr", "plus", "minus", "left", "up", "right", "down",
    "ls_up", "ls_down", "ls_left", "ls_right", "rs_up", "rs_down", "rs_left", "rs_right",
};
static const char *const k_names[BIND_KEY_COUNT] = {
    "A", "B", "X", "Y", "Left stick press", "Right stick press", "L", "R", "ZL", "ZR", "Plus", "Minus",
    "D-pad Left", "D-pad Up", "D-pad Right", "D-pad Down", "Left stick Up", "Left stick Down", "Left stick Left",
    "Left stick Right", "Right stick Up", "Right stick Down", "Right stick Left", "Right stick Right",
};
static const char *const k_actions[BIND_KEY_COUNT] = {
    "Jump, confirm, grab", "Jump, back", "Spin", "Spin", "", "", "Camera behind Mario", "Star Pointer to the middle",
    "Crouch, ground pound", "Shoot Star Bits", "Pause", "", "Camera left", "Camera up", "Camera right", "Camera down",
    "Move", "Move", "Move", "Move", "Camera", "Camera", "Camera", "Camera",
};
static const char *const k_pad_ini[PADB_HOST_COUNT] = {  // (novarecomp.ini)
    "south", "east", "west", "north", "back", "guide", "start", "lstick", "rstick", "lshoulder", "rshoulder",
    "dpad_up", "dpad_down", "dpad_left", "dpad_right", "misc1", "rpaddle1", "lpaddle1", "rpaddle2", "lpaddle2",
    "touchpad", "misc2", "misc3", "misc4", "misc5", "misc6", "ltrigger", "rtrigger",
};
static const char *const k_mouse_names[BIND_KEY_HOST_COUNT - BIND_MOUSE_LEFT] = {
    "Mouse Left", "Mouse Middle", "Mouse Right", "Mouse 4", "Mouse 5", "Wheel Up", "Wheel Down",
};

const char *bind_input_name(int slot) { return slot >= 0 && slot < BIND_KEY_COUNT ? k_names[slot] : "?"; }
const char *bind_input_action(int slot) { return slot >= 0 && slot < BIND_KEY_COUNT ? k_actions[slot] : ""; }

const char *bind_pad_label(int host) {
    static const char *const nin[PADB_HOST_COUNT] = {
        "B", "A", "Y", "X", "Minus", "Home", "Plus", "Left stick press", "Right stick press", "L", "R",
        "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right", "Capture", "Right paddle 1", "Left paddle 1",
        "Right paddle 2", "Left paddle 2", "Touchpad", "Misc 2", "Misc 3", "Misc 4", "Misc 5", "Misc 6", "ZL", "ZR",
    };
    static const char *const xb[PADB_HOST_COUNT] = {
        "A", "B", "X", "Y", "View", "Xbox", "Menu", "LS (press)", "RS (press)", "LB", "RB",
        "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right", "Share", "Paddle P1", "Paddle P3",
        "Paddle P2", "Paddle P4", "Touchpad", "Misc 2", "Misc 3", "Misc 4", "Misc 5", "Misc 6", "LT", "RT",
    };
    static const char *const ps[PADB_HOST_COUNT] = {
        "Cross", "Circle", "Square", "Triangle", "Create", "PS", "Options", "L3", "R3", "L1", "R1",
        "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right", "Mute", "Right back button", "Left back button",
        "Right Fn", "Left Fn", "Touchpad", "Misc 2", "Misc 3", "Misc 4", "Misc 5", "Misc 6", "L2", "R2",
    };
    if (host < 0 || host >= PADB_HOST_COUNT) return "(none)";
    for (int h = 0; h < 4 && input_pad_type() >= 0; h++)  // (the button that stands for it)
        if (host < 4 && bind_face(0, h) == host) { host = h; break; }
    switch (g_settings.button_icons) {  // (the Controls page's "Buttons shown", when not automatic: names too)
    case 1: return nin[host];
    case 2: return xb[host];
    case 3: return ps[host];
    }
    switch (input_pad_type()) {
    case SDL_GAMEPAD_TYPE_XBOX360: case SDL_GAMEPAD_TYPE_XBOXONE: case SDL_GAMEPAD_TYPE_STANDARD: return xb[host];
    case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return ps[host];
    default: return nin[host];  // (none connected: as a Switch controller's)
    }
}
const char *bind_key_label(int sc) {
    if (sc >= BIND_MOUSE_LEFT && sc < BIND_KEY_HOST_COUNT) return k_mouse_names[sc - BIND_MOUSE_LEFT];
    if (sc <= 0 || sc >= SDL_SCANCODE_COUNT) return "(none)";
    const char *n = SDL_GetScancodeName((SDL_Scancode)sc);
    return n && *n ? n : "(unnamed key)";
}
int bind_key_from_name(const char *name) {
    for (int i = 0; i < BIND_KEY_HOST_COUNT - BIND_MOUSE_LEFT; i++)
        if (!SDL_strcasecmp(name, k_mouse_names[i])) return BIND_MOUSE_LEFT + i;
    return SDL_GetScancodeFromName(name);
}
int bind_pad_from_name(const char *name) {
    for (int i = 0; i < PADB_HOST_COUNT; i++) if (!strcmp(name, k_pad_ini[i])) return i;
    return -1;
}

// ------------------------------------------------------------------ changing them
static _Atomic int cap_dev = -1, cap_slot = -1;
static _Atomic uint64_t cap_deadline;
static _Atomic int res_kind, res_dev, res_slot, res_other, res_serial;

static void result(int kind, int dev, int slot, int other) {
    res_kind = kind, res_dev = dev, res_slot = slot, res_other = other;
    res_serial++;
}
int bind_last_result(int *dev, int *slot, int *other, int *serial) {
    if (dev) *dev = res_dev;
    if (slot) *slot = res_slot;
    if (other) *other = res_other;
    if (serial) *serial = res_serial;
    return res_kind;
}

void bind_reset(int dev) {
    if (dev == BIND_DEV_PAD) memcpy(g_bind_pad, k_def_pad, sizeof g_bind_pad);
    else memcpy(g_bind_key, k_def_key, sizeof g_bind_key);
    LOG("[input] %s bindings reset to the defaults\n", dev == BIND_DEV_PAD ? "controller" : "keyboard");
    result(5, dev, -1, -1);
}

void bind_capture_begin(int dev, int slot) {
    if (slot < 0 || slot >= (dev == BIND_DEV_PAD ? BIND_PAD_COUNT : BIND_KEY_COUNT)) return;
    cap_deadline = SDL_GetTicks() + BIND_CAPTURE_MS;
    cap_slot = slot;
    cap_dev = dev;
}
static void capture_end(int kind) {
    int d = cap_dev;
    if (d >= 0 && atomic_compare_exchange_strong(&cap_dev, &d, -1)) result(kind, d, cap_slot, -1);
}
bool bind_capture_active(int *dev, int *slot, int *ms_left) {
    if (cap_dev >= 0 && SDL_GetTicks() >= cap_deadline) capture_end(4);
    int d = cap_dev;
    if (dev) *dev = d;
    if (slot) *slot = d >= 0 ? cap_slot : -1;
    if (ms_left) *ms_left = d >= 0 ? (int)(cap_deadline - SDL_GetTicks()) : 0;
    return d >= 0;
}

// The capture's input to host; one already on it takes the input's old one
static void assign(int dev, int host) {
    int slot = cap_slot, d = dev;
    if (!atomic_compare_exchange_strong(&cap_dev, &d, -1)) return;
    int16_t *t = dev == BIND_DEV_PAD ? g_bind_pad : g_bind_key;
    int n = dev == BIND_DEV_PAD ? BIND_PAD_COUNT : BIND_KEY_COUNT, other = -1;
    for (int i = 0; i < n; i++)
        if (i != slot && t[i] == host) other = i, t[i] = t[slot];
    t[slot] = (int16_t)host;
    LOG("[input] %s %s -> %s%s%s\n", dev == BIND_DEV_PAD ? "controller" : "keyboard", k_names[slot],
        dev == BIND_DEV_PAD ? k_pad_ini[host] : bind_key_label(host), other >= 0 ? ", changing places with " : "", other >= 0 ? k_names[other] : "");
    result(other >= 0 ? 2 : 1, dev, slot, other);
}

bool bind_capture_event(const SDL_Event *e) {
    int dev = cap_dev;
    if (dev < 0) return false;
    const bool keys = dev == BIND_DEV_KEY;
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN:
        if (e->key.repeat) return true;
        if (e->key.scancode == SDL_SCANCODE_ESCAPE) capture_end(3);
        else if (keys && (e->key.scancode < SDL_SCANCODE_F1 || e->key.scancode > SDL_SCANCODE_F12) && e->key.scancode < SDL_SCANCODE_COUNT)
            assign(dev, e->key.scancode);  // (the F keys are NovaRecomp's own)
        return true;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        if (keys && e->button.button >= 1 && e->button.button <= 5) assign(dev, BIND_MOUSE_LEFT + e->button.button - 1);
        return true;
    case SDL_EVENT_MOUSE_WHEEL:
        if (keys && e->wheel.y != 0) assign(dev, e->wheel.y > 0 ? BIND_WHEEL_UP : BIND_WHEEL_DOWN);
        return true;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
        if (!keys && e->gbutton.button != SDL_GAMEPAD_BUTTON_GUIDE && e->gbutton.button < SDL_GAMEPAD_BUTTON_COUNT)
            assign(dev, bind_face(e->gbutton.which, e->gbutton.button));
        return true;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION:  // (the sticks don't move the menu meanwhile)
        if (!keys && e->gaxis.value > 16000 && e->gaxis.axis == SDL_GAMEPAD_AXIS_LEFT_TRIGGER) assign(dev, PADB_LTRIGGER);
        else if (!keys && e->gaxis.value > 16000 && e->gaxis.axis == SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) assign(dev, PADB_RTRIGGER);
        return true;
    case SDL_EVENT_KEY_UP: case SDL_EVENT_TEXT_INPUT: case SDL_EVENT_MOUSE_BUTTON_UP: case SDL_EVENT_GAMEPAD_BUTTON_UP: return true;
    default: return false;
    }
}

// ------------------------------------------------------------------ novarecomp.ini
bool bind_settings_load(const char *key, const char *val) {
    const bool pad = !strncmp(key, "bind_pad_", 9);
    if (!pad && strncmp(key, "bind_key_", 9)) return false;
    for (int i = 0; i < (pad ? BIND_PAD_COUNT : BIND_KEY_COUNT); i++) {
        if (strcmp(key + 9, k_ini[i])) continue;
        const int h = pad ? bind_pad_from_name(val) : bind_key_from_name(val);
        if (pad && h >= 0) g_bind_pad[i] = (int16_t)h;
        if (!pad && (h > 0 || !strcmp(val, "none"))) g_bind_key[i] = (int16_t)h;
    }
    return true;
}
void bind_settings_save(void (*put)(void *ctx, const char *fmt, ...), void *ctx) {
    for (int i = 0; i < BIND_PAD_COUNT; i++)
        if (g_bind_pad[i] != k_def_pad[i]) put(ctx, "bind_pad_%s = %s\n", k_ini[i], k_pad_ini[g_bind_pad[i]]);
    for (int i = 0; i < BIND_KEY_COUNT; i++)
        if (g_bind_key[i] != k_def_key[i]) put(ctx, "bind_key_%s = %s\n", k_ini[i], g_bind_key[i] ? bind_key_label(g_bind_key[i]) : "none");
}
