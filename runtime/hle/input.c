// Controller input: SDL's controllers, keyboard and mouse -> nn::hid's Npad state, through the player's bindings
// (runtime/hle/bindings.c has the defaults). The mouse is the Star Pointer (runtime/hle/pointer.c).
#include <SDL3/SDL.h>
#include <ctype.h>
#include <math.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "../hle.h"
#include "../input_bind.h"
#include "../kernel.h"
#include "../settings.h"
#include "../vk/renderer.h"
#include "pointer.h"
#include "skip.h"
#include "wiimote.h"

// runtime/hle/motion.c
void motion_init(bool direct);
void motion_pad(SDL_Gamepad *pad);
void motion_event(const SDL_Event *e);
void motion_frame(uint64_t frame);
bool motion_available(void);
void motion_tilt_stick(float x, float y);
bool menu_input_captured(void);  // runtime/ui/menu.mm: the menu has the controls

_Static_assert(BIND_DOWN == 15 && BIND_ZL == 8, "bindings follow nn::hid's button bits");
#define BIT(b) (1ull << (b))

static _Atomic uint64_t key_buttons, pad_buttons;
static _Atomic int32_t key_stick[4], pad_stick[4];   // left x, y, right x, y (y up), -32767..32767
static uint8_t keys_down[BIND_KEY_HOST_COUNT];       // keys, then mouse buttons and the wheel (BIND_MOUSE_*)
static _Atomic int64_t sampling;                     // the game's reads
static _Atomic int keys_last;                        // the keyboard and mouse were used last, not a controller
bool input_keys_in_use(void) { return keys_last; }   // (runtime/hle/rumble.c: nothing to shake)

// A test's own keys, buttons and sticks (LARECOMP_HOST_INPUT, below), through the bindings like a player's
static uint8_t test_keys[BIND_KEY_HOST_COUNT];
static uint32_t test_pad;
static int32_t test_stick[4];
static bool host_test;

// ================================================================== keyboard
static bool held(int sc) { return sc > 0 && sc < BIND_KEY_HOST_COUNT && (keys_down[sc] || test_keys[sc]); }
static void read_keys(void) {
    uint64_t b = 0;
    bool enter = false;
    for (int i = 0; i < BIND_PAD_COUNT; i++) if (held(g_bind_key[i])) b |= BIT(i);
    for (int i = 0; i < BIND_KEY_COUNT; i++) enter |= g_bind_key[i] == SDL_SCANCODE_RETURN || g_bind_key[i] == SDL_SCANCODE_KP_ENTER;
    if (!enter && (held(SDL_SCANCODE_RETURN) || held(SDL_SCANCODE_KP_ENTER))) b |= BIT(BIND_A);  // (Enter confirms, if it's free)
    key_buttons = b;
    for (int s = 0; s < 2; s++) {
        const int16_t *k = g_bind_key + (s ? BIND_RS_UP : BIND_LS_UP);  // up, down, left, right
        key_stick[s * 2] = (held(k[3]) - held(k[2])) * 32767;
        key_stick[s * 2 + 1] = (held(k[0]) - held(k[1])) * 32767;
    }
}
void input_reset(void) {  // (the window lost the keyboard: what was held)
    memset(keys_down, 0, sizeof keys_down);
    speed_hold(false);
    read_keys();
}

// ================================================================== mouse
// Where it is in the window (0..1). As the Star Pointer it has the game's star in its place, so the system's own pointer is
// hidden then; it also is while a controller plays, and after 10 s without moving.
static _Atomic uint32_t mouse_at[2];
static _Atomic bool mouse_used, mouse_points, mouse_left, pad_in_use;  // pad_in_use: a controller, since the mouse last moved
static _Atomic int64_t mouse_left_to;  // (a quick click is let go before the game looks: held for a few of its reads)
static int wheel_frames[2];            // a notch holds its binding for a few frames
static uint64_t mouse_ns;
static float mouse_moved;

bool input_mouse_points(float *x, float *y) {
    uint32_t bx = mouse_at[0], by = mouse_at[1];
    memcpy(x, &bx, 4), memcpy(y, &by, 4);
    return mouse_points = mouse_used && !pad_in_use;
}
static void mouse_to(SDL_WindowID id, float x, float y) {
    SDL_Window *w = SDL_GetWindowFromID(id);
    int ww = 0, wh = 0;
    if (!w || !SDL_GetWindowSize(w, &ww, &wh) || ww <= 0 || wh <= 0) return;
    float f[2] = {x / (float)ww, y / (float)wh};
    uint32_t b[2];
    memcpy(b, f, sizeof b);
    mouse_at[0] = b[0], mouse_at[1] = b[1];
}
void input_mouse_frame(SDL_Window *w) {  // (the event loop, each pass)
    (void)w;
    const bool hide = pad_in_use || SDL_GetTicksNS() - mouse_ns > 10000000000ull || (mouse_points && !menu_input_captured());
    if (hide != SDL_CursorVisible()) return;
    if (hide) SDL_HideCursor(), mouse_moved = 0;
    else SDL_ShowCursor();
}
// Every event, before the menu takes its own (runtime/vk/device.c, runtime/ui/launcher.mm): what's being played with
static void use_pad(SDL_Gamepad *p);
void input_pointer_event(const SDL_Event *e) {
    const bool button = e->type == SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    if (button || (e->type == SDL_EVENT_GAMEPAD_AXIS_MOTION && abs(e->gaxis.value) > 20000)) {
        SDL_Gamepad *p = SDL_GetGamepadFromID(button ? e->gbutton.which : e->gaxis.which);
        if (p) use_pad(p);
        keys_last = 0;
    } else if (e->type == SDL_EVENT_MOUSE_BUTTON_DOWN || (e->type == SDL_EVENT_KEY_DOWN && (e->key.scancode < SDL_SCANCODE_F1 || e->key.scancode > SDL_SCANCODE_F12)))
        keys_last = 1;
    switch (e->type) {
    case SDL_EVENT_MOUSE_MOTION: case SDL_EVENT_MOUSE_BUTTON_DOWN: {
        const bool click = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        mouse_ns = SDL_GetTicksNS();
        if (!click) mouse_moved += fabsf(e->motion.xrel) + fabsf(e->motion.yrel);
        if (click || mouse_moved > 12) pad_in_use = false;  // (not for a nudge of the desk)
        break;
    }
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: pad_in_use = true; break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: if (abs(e->gaxis.value) > 20000) pad_in_use = true; break;
    default: break;
    }
}

// ================================================================== controllers
// All that are connected are open, and the one used last is the game's
enum { MAX_PADS = 8 };
static SDL_Gamepad *pads[MAX_PADS], *pad;
static _Atomic int pad_type = -1, pad_label[4];  // noted here, on the event thread: the game's threads read these, never SDL
int input_pad_type(void) {  // SDL_GamepadType, -1: none. LARECOMP_PAD_TYPE=xbox|playstation|nintendo pretends one (tests)
    static const char *e = (const char *)1;
    if (e == (const char *)1) e = getenv("LARECOMP_PAD_TYPE");
    return !e ? pad_type : !strcmp(e, "xbox") ? SDL_GAMEPAD_TYPE_XBOXONE : !strcmp(e, "playstation") ? SDL_GAMEPAD_TYPE_PS5 : SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO;
}
int input_pad_label(int host) {
    if (host < 0 || host > 3) return SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
    return getenv("LARECOMP_PAD_TYPE") ? (int)SDL_GetGamepadButtonLabelForType((SDL_GamepadType)input_pad_type(), (SDL_GamepadButton)host) : pad_label[host];
}

// A stick's dead zone (the Controls page): within it 0, past it from 0 up again, so there's no step at its edge and full
// tilt stays full
static void dead_zone(_Atomic int32_t *out, int32_t x, int32_t y, float dz) {
    float fx = (float)x / 32767, fy = (float)y / 32767, n = sqrtf(fx * fx + fy * fy);
    float k = n <= dz || n == 0 ? 0 : (n - dz) / (1 - dz) / n;
    out[0] = (int32_t)lroundf(fmaxf(-1, fminf(1, fx * k)) * 32767), out[1] = (int32_t)lroundf(fmaxf(-1, fminf(1, fy * k)) * 32767);
}
static void read_pad(void) {
    uint32_t host = test_pad;
    int32_t s[4];
    memcpy(s, test_stick, sizeof s);
    if (pad && !host_test) {
        for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++)
            if (SDL_GetGamepadButton(pad, (SDL_GamepadButton)i)) host |= 1u << i;
        if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) > 16000) host |= 1u << PADB_LTRIGGER;
        if (SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) > 16000) host |= 1u << PADB_RTRIGGER;
        s[0] = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX), s[1] = -SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
        s[2] = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTX), s[3] = -SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHTY);
    }
    // fast-forward: Back and the right trigger, held (neither is the game's then)
    static bool fast;
    fast = (host >> SDL_GAMEPAD_BUTTON_BACK & 1) && (host >> PADB_RTRIGGER & 1);
    static bool was_fast;
    if (fast != was_fast) speed_hold(was_fast = fast);
    if (fast) host &= ~(1u << SDL_GAMEPAD_BUTTON_BACK | 1u << PADB_RTRIGGER);
    uint32_t as = host & ~15u;  // (the face buttons as a Switch controller's: bindings.c)
    for (int f = 0; f < 4; f++) if (host >> f & 1) as |= 1u << bind_face(0, f);
    uint64_t b = 0;
    for (int i = 0; i < BIND_PAD_COUNT; i++) if (as >> g_bind_pad[i] & 1) b |= BIT(i);
    pad_buttons = b;
    dead_zone(pad_stick, s[0], s[1], g_settings.deadzone[0]);
    dead_zone(pad_stick + 2, s[2], s[3], g_settings.deadzone[1]);
}

// Rumble: runtime/hle/rumble.c plays the game's vibration; the event loop, which owns the controller, pumps it (after each
// event, and when it's idle). LARECOMP_NO_RUMBLE=1: none; scripted runs don't rumble.
static bool scripted_run(void);
void rumble_pump(SDL_Gamepad *pad, bool off);
void input_rumble_pump(void) {
    static int off = -1;
    if (off < 0) off = (getenv("LARECOMP_NO_RUMBLE") && atoi(getenv("LARECOMP_NO_RUMBLE"))) || scripted_run();
    rumble_pump(pad, off);
    static Settings was;  // (a dead zone or the buttons changed in the menu: the controller again, resting or not)
    if (memcmp(was.deadzone, g_settings.deadzone, sizeof was.deadzone) || was.face_buttons != g_settings.face_buttons) {
        memcpy(was.deadzone, g_settings.deadzone, sizeof was.deadzone), was.face_buttons = g_settings.face_buttons;
        read_pad();
    }
}

// Events a test pushes (LARECOMP_HOST_INPUT) carry this device id: they go the whole way, the menu first
#define TEST_DEVICE 0x7E57u
static bool test_event(const SDL_Event *e) {
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: return e->key.which == TEST_DEVICE;
    case SDL_EVENT_TEXT_INPUT: return e->text.windowID == TEST_DEVICE;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP: return e->gbutton.which == TEST_DEVICE;
    case SDL_EVENT_MOUSE_MOTION: return e->motion.which == TEST_DEVICE;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: return e->button.which == TEST_DEVICE;
    default: return false;
    }
}
// Scripted test runs ignore the player's own input: LARECOMP_NO_USER_INPUT=1, on by default whenever LARECOMP_INPUT or
// LARECOMP_HOST_INPUT is set (LARECOMP_NO_USER_INPUT=0 lets it through again).
static bool scripted_run(void) {
    static int on = -1;
    if (on < 0) {
        const char *v = getenv("LARECOMP_NO_USER_INPUT");
        on = v ? atoi(v) != 0 : (getenv("LARECOMP_INPUT") || getenv("LARECOMP_HOST_INPUT"));
        if (on) LOG("[input] scripted run: keyboard, mouse and controllers ignored\n");
    }
    return on;
}

// A test run (scripted, or a hidden window): the player's controllers are left alone altogether - SDL's gamepad
// subsystem isn't started (none opened: no rumble, lights or report modes sent to them, their gyro not read) and
// nothing reads their HID devices directly (runtime/vk/device.c, runtime/hle/motion.c motion_init)
bool input_leave_pads(void) {
    static int on = -1;
    if (on < 0) {
        on = scripted_run() || getenv("LARECOMP_HIDDEN");
        if (on) LOG("[input] test run: controllers left alone (none opened)\n");
    }
    return on;
}

bool input_user_blocked(const SDL_Event *e) {
    if (!scripted_run()) return false;
    if (test_event(e)) return false;  // (LARECOMP_HOST_INPUT type: / sdlkey: / sdlpad: - the test's own presses)
    switch (e->type) {
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP: case SDL_EVENT_TEXT_INPUT: case SDL_EVENT_TEXT_EDITING:
    case SDL_EVENT_MOUSE_MOTION: case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP:
    case SDL_EVENT_MOUSE_WHEEL:
    case SDL_EVENT_GAMEPAD_ADDED: case SDL_EVENT_GAMEPAD_AXIS_MOTION: case SDL_EVENT_GAMEPAD_BUTTON_DOWN:
    case SDL_EVENT_GAMEPAD_BUTTON_UP: case SDL_EVENT_JOYSTICK_ADDED: case SDL_EVENT_JOYSTICK_AXIS_MOTION:
    case SDL_EVENT_JOYSTICK_BUTTON_DOWN: case SDL_EVENT_JOYSTICK_BUTTON_UP:
        return true;
    case SDL_EVENT_GAMEPAD_SENSOR_UPDATE: return !getenv("LARECOMP_REAL_GYRO");  // (=1: for looking at a real controller's data)
    default:
        return false;
    }
}

#ifdef __ANDROID__
// SDL's own mapping for a controller it has no entry for (SDL_CreateMappingForAndroidGamepad) gives it trigger axes only
// when it reports six axes or more. One with digital triggers - KEYCODE_BUTTON_L2 / R2, SDL's buttons 15 and 16 there
// (a Switch Pro Controller, many Bluetooth pads) - got no LT / RT at all: they did nothing. They join its mapping as the
// triggers (fully pressed or not), for the game, the menu and the controls screen alike.
static bool mapping_uses_button(const char *m, int b) {
    char key[8];
    snprintf(key, sizeof key, ":b%d", b);
    for (const char *s = strstr(m, key); s; s = strstr(s + 1, key))
        if (s[strlen(key)] == ',' || !s[strlen(key)]) return true;
    return false;
}
static void android_digital_triggers(SDL_Gamepad *p) {
    SDL_Joystick *j = SDL_GetGamepadJoystick(p);
    if (!j || SDL_GamepadHasAxis(p, SDL_GAMEPAD_AXIS_LEFT_TRIGGER) || SDL_GamepadHasAxis(p, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER) ||
        SDL_GetNumJoystickButtons(j) < 17)
        return;
    char *m = SDL_GetGamepadMapping(p);
    if (!m) return;
    if (!mapping_uses_button(m, 15) && !mapping_uses_button(m, 16)) {
        size_t n = strlen(m) + 40;
        char *with = SDL_malloc(n);
        if (with) {
            snprintf(with, n, "%s%slefttrigger:b15,righttrigger:b16,", m, *m && m[strlen(m) - 1] != ',' ? "," : "");
            if (SDL_AddGamepadMapping(with) >= 0) LOG("[input] digital triggers: L2 / R2 (buttons 15 / 16) as LT / RT\n");
            else LOG("[input] digital triggers not mapped: %s\n", SDL_GetError());
            SDL_free(with);
        }
    }
    SDL_free(m);
}
#endif
static void use_pad(SDL_Gamepad *p) {
    if (p == pad) return;
    pad = p;
    pad_type = p ? (int)SDL_GetGamepadType(p) : -1;
    for (int h = 0; h < 4; h++) pad_label[h] = p ? (int)SDL_GetGamepadButtonLabel(p, (SDL_GamepadButton)h) : SDL_GAMEPAD_BUTTON_LABEL_UNKNOWN;
    motion_pad(p);
    if (!p) { LOG("[input] no controller\n"); return; }
    static const char *const side[4] = {"bottom", "right", "left", "top"};
    int a = 0, b = 0;
    for (int h = 0; h < 4; h++) {
        const int f = bind_face(0, h);
        if (f == SDL_GAMEPAD_BUTTON_EAST) a = h;
        if (f == SDL_GAMEPAD_BUTTON_SOUTH) b = h;
    }
    const SDL_JoystickConnectionState c = SDL_GetGamepadConnectionState(p);
    LOG("[input] playing with %s (%04x:%04x, %s%s, rumble %s): A is its %s button, B its %s one\n", SDL_GetGamepadName(p), SDL_GetGamepadVendor(p),
        SDL_GetGamepadProduct(p), c == SDL_JOYSTICK_CONNECTION_WIRED ? "wired" : c == SDL_JOYSTICK_CONNECTION_WIRELESS ? "wireless" : "connection unknown",
        SDL_GetGamepadSteamHandle(p) ? ", through Steam Input" : "",
        SDL_GetBooleanProperty(SDL_GetGamepadProperties(p), SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false) ? "yes" : "no", side[a], side[b]);
}
static void add_pad(SDL_JoystickID id) {
    int at = -1;
    for (int i = 0; i < MAX_PADS; i++) {
        if (pads[i] && SDL_GetGamepadID(pads[i]) == id) return;
        if (!pads[i] && at < 0) at = i;
    }
    if (at < 0 || !(pads[at] = SDL_OpenGamepad(id))) { LOG("[input] a controller that can't be used: %s\n", at < 0 ? "too many" : SDL_GetError()); return; }
#ifdef __ANDROID__
    android_digital_triggers(pads[at]);
#endif
    LOG("[input] controller connected: %s\n", SDL_GetGamepadName(pads[at]));
    if (!pad) use_pad(pads[at]);
}

void input_handle_event(const SDL_Event *e) {
    static bool looked;  // (those there at the start: their events may have gone by)
    if (!looked) {
        looked = true;
        int n = 0;
        SDL_JoystickID *ids = SDL_GetGamepads(&n);
        for (int i = 0; ids && i < n; i++) add_pad(ids[i]);
        SDL_free(ids);
    }
    switch (e->type) {
    case SDL_EVENT_WINDOW_FOCUS_LOST: input_reset(); break;
    case SDL_EVENT_KEY_DOWN: case SDL_EVENT_KEY_UP:
        if (e->key.scancode < SDL_SCANCODE_COUNT) keys_down[e->key.scancode] = e->type == SDL_EVENT_KEY_DOWN;
        if (e->key.scancode == SDL_SCANCODE_F4) speed_hold(e->type == SDL_EVENT_KEY_DOWN);
        read_keys();
        break;
    case SDL_EVENT_MOUSE_MOTION:
        if (e->motion.xrel != 0 || e->motion.yrel != 0) mouse_to(e->motion.windowID, e->motion.x, e->motion.y), mouse_used = true;
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: case SDL_EVENT_MOUSE_BUTTON_UP: {
        const bool down = e->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
        mouse_to(e->button.windowID, e->button.x, e->button.y);
        if (e->button.button == SDL_BUTTON_LEFT) {
            if (down) mouse_left_to = sampling + 5;
            mouse_left = down;
        }
        if (e->button.button >= 1 && e->button.button <= 5) keys_down[BIND_MOUSE_LEFT + e->button.button - 1] = down;
        read_keys();
        break;
    }
    case SDL_EVENT_MOUSE_WHEEL:
        if (e->wheel.y == 0) break;
        wheel_frames[e->wheel.y < 0] = 4;
        keys_down[e->wheel.y > 0 ? BIND_WHEEL_UP : BIND_WHEEL_DOWN] = 1;
        read_keys();
        break;
    case SDL_EVENT_GAMEPAD_ADDED: add_pad(e->gdevice.which); break;
    case SDL_EVENT_GAMEPAD_REMOVED:
        for (int i = 0; i < MAX_PADS; i++) {
            if (!pads[i] || SDL_GetGamepadID(pads[i]) != e->gdevice.which) continue;
            LOG("[input] controller gone: %s\n", SDL_GetGamepadName(pads[i]));
            SDL_Gamepad *was = pads[i];
            pads[i] = NULL;
            if (pad == was) {
                SDL_Gamepad *next = NULL;
                for (int k = 0; k < MAX_PADS && !next; k++) next = pads[k];
                use_pad(next);
            }
            SDL_CloseGamepad(was);
        }
        read_pad();
        break;
    case SDL_EVENT_GAMEPAD_AXIS_MOTION: case SDL_EVENT_GAMEPAD_BUTTON_DOWN: case SDL_EVENT_GAMEPAD_BUTTON_UP:
        read_pad();
        break;
    case SDL_EVENT_GAMEPAD_SENSOR_UPDATE: motion_event(e); break;
    default: break;
    }
    input_rumble_pump();
}

// ================================================================== scripted input, for tests
// LARECOMP_INPUT="frame:BUTTON:frames,...": what the game gets. BUTTON: A, B, X, Y, L, R, ZL, ZR, PLUS, MINUS, LEFT, UP, RIGHT,
//   DOWN, STICK_UP / DOWN / LEFT / RIGHT, RSTICK_..., STICK_<degrees> (0 = right, 90 = up), at full tilt.
// LARECOMP_HOST_INPUT: through the bindings, like a player's:
//   "frame:key:<SDL key name>:frames", "frame:pad:<button>:frames" hold a key / button (names as in nova.ini:
//   "Z", "south", "ltrigger"); "frame:lstick:<x>/<y>:frames", "rstick" hold a stick (SDL's units, y up);
//   "frame:sdlpad:<button>:frames", "frame:sdlkey:<key>:frames", "frame:mbutton:<left|right|middle>:frames" as real events,
//   which the menu sees first; "frame:type:<text>" types it ("{Escape}": that key); "frame:point:<x>/<y>",
//   "frame:click:<x>/<y>" move the mouse there (fractions of the window) and click; "frame:shot:<name>" saves the window to
//   build/<name>.png.
static _Atomic uint64_t script_buttons;
static _Atomic int32_t script_stick[4];

static void push_key(SDL_Scancode sc, SDL_Keymod mod, bool down) {
    SDL_Event e;
    memset(&e, 0, sizeof e);
    e.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    e.key.which = TEST_DEVICE, e.key.scancode = sc, e.key.mod = mod, e.key.down = down;
    e.key.key = SDL_GetKeyFromScancode(sc, mod, false);
    SDL_PushEvent(&e);
}
char g_window_shot_request[256];  // (runtime/vk/device.c saves the next picture here)

static void test_push(uint64_t frame, unsigned long start, unsigned long len, const char *dev, const char *arg) {
    SDL_Event e;
    memset(&e, 0, sizeof e);
    if (!strcmp(dev, "shot")) {
        if (frame == start) snprintf(g_window_shot_request, sizeof g_window_shot_request, "build/%s.png", arg);
        return;
    }
    if (!strcmp(dev, "sdlkey")) {
        if (frame == start || frame == start + len) push_key(SDL_GetScancodeFromName(arg), SDL_KMOD_NONE, frame == start);
        return;
    }
    if (!strcmp(dev, "point") || !strcmp(dev, "click")) {  // the pointer to x/y (fractions of the window), a left click
        float fx = 0, fy = 0;
        int n = 0, ww = 0, wh = 0;
        SDL_Window **ws = SDL_GetWindows(&n);
        SDL_Window *w = ws && n > 0 ? ws[0] : NULL;
        SDL_free(ws);
        if (frame != start || !w || sscanf(arg, "%f/%f", &fx, &fy) != 2 || !SDL_GetWindowSize(w, &ww, &wh)) {
            if (frame == start) LOG("[input] test: no pointer event (window %p, \"%s\")\n", (void *)w, arg);
            return;
        }
        LOG("[input] test: pointer %s at %.0f %.0f of %dx%d\n", dev, fx * ww, fy * wh, ww, wh);
        e.type = SDL_EVENT_MOUSE_MOTION, e.motion.windowID = SDL_GetWindowID(w), e.motion.which = TEST_DEVICE;
        e.motion.x = fx * ww, e.motion.y = fy * wh, e.motion.xrel = 20, e.motion.yrel = 0;
        SDL_PushEvent(&e);
        if (!strcmp(dev, "click")) {
            memset(&e, 0, sizeof e);
            e.type = SDL_EVENT_MOUSE_BUTTON_DOWN, e.button.windowID = SDL_GetWindowID(w), e.button.which = TEST_DEVICE;
            e.button.button = SDL_BUTTON_LEFT, e.button.down = true, e.button.clicks = 1, e.button.x = fx * ww, e.button.y = fy * wh;
            SDL_PushEvent(&e);
            e.type = SDL_EVENT_MOUSE_BUTTON_UP, e.button.down = false;
            SDL_PushEvent(&e);
        }
        return;
    }
    if (!strcmp(dev, "mbutton")) {
        if (frame != start && frame != start + len) return;
        e.type = frame == start ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        e.button.which = TEST_DEVICE, e.button.down = frame == start, e.button.clicks = 1;
        e.button.button = !strcmp(arg, "right") ? SDL_BUTTON_RIGHT : !strcmp(arg, "middle") ? SDL_BUTTON_MIDDLE : SDL_BUTTON_LEFT;
        SDL_PushEvent(&e);
        return;
    }
    if (!strcmp(dev, "sdlpad")) {
        int b = bind_pad_from_name(arg);
        if (b < 0 || b >= SDL_GAMEPAD_BUTTON_COUNT || (frame != start && frame != start + len)) return;
        e.type = frame == start ? SDL_EVENT_GAMEPAD_BUTTON_DOWN : SDL_EVENT_GAMEPAD_BUTTON_UP;
        e.gbutton.which = TEST_DEVICE, e.gbutton.button = (Uint8)b, e.gbutton.down = frame == start;
        SDL_PushEvent(&e);
        return;
    }
    if (frame != start) return;
    LOG("[input] test: typing \"%s\"\n", arg);
    static char ascii[128][2];  // (a text event keeps a pointer to its text: these live on)
    for (const char *p = arg; *p; p++) {
        if (*p == '{' && strchr(p, '}')) {  // a named key
            char nm[32];
            size_t n = (size_t)(strchr(p, '}') - p - 1);
            snprintf(nm, sizeof nm, "%.*s", (int)(n < sizeof nm ? n : sizeof nm - 1), p + 1);
            SDL_Scancode sc = SDL_GetScancodeFromName(nm);
            push_key(sc, SDL_KMOD_NONE, true), push_key(sc, SDL_KMOD_NONE, false);
            p += n + 1;
            continue;
        }
        SDL_Keymod mod = SDL_KMOD_NONE;
        SDL_Scancode sc = SDL_GetScancodeFromKey((SDL_Keycode)tolower((unsigned char)*p), &mod);
        if (isupper((unsigned char)*p)) mod |= SDL_KMOD_LSHIFT;
        push_key(sc, mod, true);
        int c = *p & 0x7f;
        ascii[c][0] = (char)c;
        memset(&e, 0, sizeof e);
        e.type = SDL_EVENT_TEXT_INPUT, e.text.windowID = TEST_DEVICE, e.text.text = ascii[c];
        SDL_PushEvent(&e);
        push_key(sc, mod, false);
    }
}

static void host_test_frame(uint64_t frame) {
    static const char *spec = (const char *)1;
    if (spec == (const char *)1) spec = getenv("LARECOMP_HOST_INPUT"), host_test = spec != NULL;
    if (!spec) return;
    char buf[2048], *save = NULL;
    uint8_t keys[BIND_KEY_HOST_COUNT] = {0};
    uint32_t padm = 0;
    int32_t stick[4] = {0};
    snprintf(buf, sizeof buf, "%s", spec);
    for (char *tok = strtok_r(buf, ",", &save); tok; tok = strtok_r(NULL, ",", &save)) {
        unsigned long start = 0, len = 10;
        char dev[8] = "", name[400] = "";
        if (sscanf(tok, "%lu:%7[a-z]:%399[^:]:%lu", &start, dev, name, &len) < 3) continue;
        const bool on = frame >= start && frame < start + len;
        if (!strcmp(dev, "key")) { int sc = bind_key_from_name(name); if (on && sc > 0 && sc < BIND_KEY_HOST_COUNT) keys[sc] = 1; }
        else if (!strcmp(dev, "pad")) { int h = bind_pad_from_name(name); if (on && h >= 0) padm |= 1u << h; }
        else if (!strcmp(dev, "lstick") || !strcmp(dev, "rstick")) { if (on) sscanf(name, "%d/%d", &stick[dev[0] == 'r' ? 2 : 0], &stick[dev[0] == 'r' ? 3 : 1]); }
        else test_push(frame, start, len, dev, name);
    }
    const bool k = memcmp(keys, test_keys, sizeof keys) != 0, p = padm != test_pad || memcmp(stick, test_stick, sizeof stick);
    memcpy(test_keys, keys, sizeof keys), memcpy(test_stick, stick, sizeof stick), test_pad = padm;
    if (k) read_keys();
    if (p) read_pad();
}

void input_frame(uint64_t frame) {  // (each of the game's pictures)
    wiimote_start();  // (once: its reader thread)
    motion_init(!scripted_run() || getenv("LARECOMP_REAL_GYRO"));  // (once)
    for (int i = 0; i < 2; i++)
        if (wheel_frames[i] && !--wheel_frames[i]) keys_down[i ? BIND_WHEEL_DOWN : BIND_WHEEL_UP] = 0, read_keys();
    host_test_frame(frame);
    motion_frame(frame);
    const char *spec = getenv("LARECOMP_INPUT");
    if (!spec) return;
    static const char *const names[] = {"A", "B", "X", "Y", "LSTICK", "RSTICK", "L", "R", "ZL", "ZR", "PLUS", "MINUS", "LEFT", "UP", "RIGHT", "DOWN"};
    static const struct { const char *name; int axis, to; } dirs[] = {
        {"STICK_UP", 1, 1}, {"STICK_DOWN", 1, -1}, {"STICK_LEFT", 0, -1}, {"STICK_RIGHT", 0, 1},
        {"RSTICK_UP", 3, 1}, {"RSTICK_DOWN", 3, -1}, {"RSTICK_LEFT", 2, -1}, {"RSTICK_RIGHT", 2, 1}};
    uint64_t b = 0;
    int32_t s[4] = {0};
    static char buf[16384];
    snprintf(buf, sizeof buf, "%s", spec);
    for (char *tok = strtok(buf, ","); tok; tok = strtok(NULL, ",")) {
        unsigned long start = 0, len = 10;
        char name[32] = "";
        if (sscanf(tok, "%lu:%31[A-Z_0-9]:%lu", &start, name, &len) < 2 || frame < start || frame >= start + len) continue;
        for (size_t i = 0; i < sizeof dirs / sizeof *dirs; i++) if (!strcmp(name, dirs[i].name)) s[dirs[i].axis] = dirs[i].to * 32767;
        if (!strncmp(name, "STICK_", 6) && isdigit((unsigned char)name[6])) {
            const double r = atoi(name + 6) * 3.14159265358979 / 180;
            s[0] = (int32_t)lround(cos(r) * 32767), s[1] = (int32_t)lround(sin(r) * 32767);
        }
        for (int i = 0; i < 16; i++) if (!strcmp(name, names[i])) b |= BIT(i);
    }
    script_buttons = b;
    for (int i = 0; i < 4; i++) script_stick[i] = s[i];
}

// ================================================================== a Wii Remote and Nunchuk (runtime/hle/wiimote.c)
// Held as on the Wii: A jumps, B shoots Star Bits, shaking it spins (the game sees its accelerometer), Z crouches, C puts
// the camera behind Mario, the d-pad turns it, + pauses; 1 and 2 spin too. It points with the sensor bar (pointer.c); Home:
// where it points now is the middle of the screen.
static uint64_t wiimote_buttons(int32_t s[2]) {
    WiimoteState w;
    wiimote_state(&w);
    s[0] = s[1] = 0;
    if (!w.connected || !g_settings.wiimote) return 0;
    static bool home_was;
    const bool home = (w.buttons & WM_HOME) != 0;
    if (home && !home_was && wiimote_calibrate_middle()) settings_save();
    home_was = home;
    static const struct { uint16_t wm; int bit; } map[] = {
        {WM_A, BIND_A}, {WM_B, BIND_ZR}, {WM_PLUS, BIND_PLUS}, {WM_MINUS, BIND_MINUS}, {WM_ONE, BIND_Y}, {WM_TWO, BIND_Y},
        {WM_LEFT, BIND_LEFT}, {WM_UP, BIND_UP}, {WM_RIGHT, BIND_RIGHT}, {WM_DOWN, BIND_DOWN}};
    uint64_t b = 0;
    for (size_t i = 0; i < sizeof map / sizeof *map; i++) if (w.buttons & map[i].wm) b |= BIT(map[i].bit);
    if (w.nunchuk_z) b |= BIT(BIND_ZL);
    if (w.nunchuk_c) b |= BIT(BIND_L);
    for (int i = 0; i < 2; i++) s[i] = fabsf(w.stick[i]) < 0.08f ? 0 : (int32_t)(w.stick[i] * 32767);
    return b;
}

// ================================================================== what the game reads
static int32_t clamp_axis(int32_t v) { return v > 32767 ? 32767 : v < -32767 ? -32767 : v; }
// NpadFullKeyState / NpadHandheldState / NpadJoy*State: {int64 sampling, u64 buttons, left {x, y}, right {x, y}, u32 attributes}
static _Atomic uint32_t g_presses[12];
uint32_t input_presses(int button) { return button >= 0 && button < 12 ? g_presses[button] : 0; }  // (BIND_A ... BIND_MINUS)
static _Atomic uint64_t g_buttons;
uint64_t input_buttons(void) { return g_buttons; }  // (the buttons the game read last: runtime/hle/yoshi_aim.c)
static void fill_state(Cpu *c) {
    uint8_t *out = (uint8_t *)(uintptr_t)c->x[0];
    const uint32_t id = *(uint32_t *)(uintptr_t)c->x[1];
    memset(out, 0, 0x28);
    *(int64_t *)out = ++sampling;
    if (id != 0) return;  // docked: only player 1 (FullKey); Handheld stays disconnected
    const bool menu = menu_input_captured();
    uint64_t b = script_buttons;
    int32_t s[4];
    for (int i = 0; i < 4; i++) s[i] = script_stick[i];
    if (!menu) {
        int32_t ws[2];
        const uint64_t wb = wiimote_buttons(ws);
        if (wb) pad_in_use = true, keys_last = 0;
        b |= key_buttons | pad_buttons | wb;
        for (int i = 0; i < 4; i++) s[i] = clamp_axis(s[i] + key_stick[i] + pad_stick[i] + (i < 2 ? ws[i] : 0));
        if ((mouse_left || sampling < mouse_left_to) && mouse_points) {  // (the mouse's left button, unless it's bound)
            bool bound = false;
            for (int i = 0; i < BIND_KEY_COUNT; i++) bound |= g_bind_key[i] == BIND_MOUSE_LEFT;
            if (!bound) b |= BIT(BIND_A);
        }
    }
    // Stick pointer (runtime/hle/pointer.c): R held, the left stick moves the Star Pointer and Mario stands still. R puts
    // the pointer back in the middle for as long as the game sees it held, so it's held back, but for a moment: as it's
    // pressed with a gyro moving the pointer (as on the Switch), else as it's let go, if the stick wasn't used meanwhile.
    extern bool yoshi_aim_hides_pointer(void);  // (runtime/hle/yoshi_aim.c: no pointer to move while Yoshi's ridden)
    if (g_settings.stick_pointer && !yoshi_aim_hides_pointer()) {
        static bool held_r, used;
        static int pulse;  // (reads left that the game sees R)
        const bool r = !menu && (b & BIT(BIND_R));
        if (r && !held_r) used = false, pulse = motion_available() ? 6 : 0;
        if (r && (s[0] || s[1])) used = true;
        if (!r && held_r && !used && !menu && !motion_available()) pulse = 6;
        held_r = r;
        pointer_stick(r ? (float)s[0] / 32767 : 0, r ? (float)s[1] / 32767 : 0);
        if (r) s[0] = s[1] = 0;
        b &= ~BIT(BIND_R);
        if (pulse > 0) pulse--, b |= BIT(BIND_R);
    }
    if (!menu) b = skip_input(b);
    if (skip_running()) memset(s, 0, sizeof s);
    motion_tilt_stick((float)s[0] / 32767, (float)s[1] / 32767);  // (where the game is steered by tilting)
    for (int i = 0; i < 2; i++) {  // the sticks' directions are buttons as well (bits 16-23: left, up, right, down)
        if (s[i * 2] < -16000) b |= BIT(16 + i * 4);
        if (s[i * 2 + 1] > 16000) b |= BIT(17 + i * 4);
        if (s[i * 2] > 16000) b |= BIT(18 + i * 4);
        if (s[i * 2 + 1] < -16000) b |= BIT(19 + i * 4);
    }
    *(uint64_t *)(out + 8) = b;
    g_buttons = b;
    {   // (each button's presses as the game sees them: runtime/hle/galaxy.c counts jumps and spins in a run)
        static uint64_t was;
        const uint64_t rise = b & ~was;
        was = b;
        for (int i = 0; i < 12; i++) if (rise >> i & 1) atomic_fetch_add(&g_presses[i], 1);
    }
    for (int i = 0; i < 4; i++) *(int32_t *)(out + 16 + i * 4) = s[i];
    *(uint32_t *)(out + 32) = 1;  // IsConnected
    static uint64_t last_b;
    static int log_on = -1;
    if (log_on < 0) log_on = getenv("LARECOMP_INPUT") || getenv("LARECOMP_HOST_INPUT") || getenv("LARECOMP_LOG_KEYS");
    if (b != last_b && log_on) LOG("[input] buttons %#llx (read %lld)\n", (unsigned long long)b, (long long)sampling);
    last_b = b;
}

HLE_FUNC("_ZN2nn3hid12GetNpadStateEPNS0_16NpadFullKeyStateERKj", hid_state_fullkey) { fill_state(c); }
HLE_FUNC("_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyDualStateERKj", hid_state_dual) { fill_state(c); }
HLE_FUNC("_ZN2nn3hid12GetNpadStateEPNS0_16NpadJoyLeftStateERKj", hid_state_left) { fill_state(c); }
HLE_FUNC("_ZN2nn3hid12GetNpadStateEPNS0_17NpadHandheldStateERKj", hid_state_handheld) { fill_state(c); }
HLE_FUNC("_ZN2nn3hid12GetNpadStateEPNS0_17NpadJoyRightStateERKj", hid_state_right) { fill_state(c); }

// FullKey for player 1 only (we report docked mode, where Handheld is unavailable)
HLE_FUNC("_ZN2nn3hid15GetNpadStyleSetERKj", hid_style_set) {
    uint32_t id = *(uint32_t *)(uintptr_t)c->x[0];
    static int nlog;
    if (nlog++ < 4) LOG("[input] GetNpadStyleSet id %#x\n", id);
    c->x[0] = id == 0 ? 1 : 0;  // docked: no handheld controller
}

// BindNpadStyleSetUpdateEvent(id, SystemEventType*, clear mode): signaled once so the game sees a
// controller connected.
HLE_FUNC("_ZN2nn3hid27BindNpadStyleSetUpdateEventERKjPNS_2os15SystemEventTypeENS3_14EventClearModeE", hid_bind_style_event) {
    uint32_t w, r;
    KEvent *ev = kernel_create_event_pair(&w, &r);
    pthread_mutex_lock(&g_klock);
    kernel_signal(ev);
    pthread_mutex_unlock(&g_klock);
    uint64_t clear_mode = c->x[2];
    c->x[0] = c->x[1];
    c->x[1] = r;
    c->x[2] = 0;
    c->x[3] = clear_mode;
    guest_call(c, guest_sym("_ZN2nn2os33AttachReadableHandleToSystemEventEPNS0_15SystemEventTypeEjbNS0_14EventClearModeE"));
    LOG("[input] style set update event bound\n");
}

// Vibration devices (the SDK's vibration node graph stays recompiled; its values reach hid's SendVibrationValue,
// runtime/services/hid_set.c, and the controller through input_set_vibration).
HLE_FUNC("_ZN2nn3hid25InitializeVibrationDeviceERKNS0_21VibrationDeviceHandleE", hid_init_vibration) { (void)c; }
HLE_FUNC("_ZN2nn3hid25GetVibrationDeviceHandlesEPNS0_21VibrationDeviceHandleEiRKjNS_4util10BitFlagSetILi32ENS0_12NpadStyleTagEEE", hid_vibration_handles) {
    uint32_t *out = (uint32_t *)(uintptr_t)c->x[0];
    int n = (int)c->x[1] < 2 ? (int)c->x[1] : 2;
    uint32_t id = *(uint32_t *)(uintptr_t)c->x[2];
    for (int i = 0; i < n; i++) out[i] = (id & 0xFF) << 8 | (uint32_t)i | 0x03000000u;  // type, player, position
    c->x[0] = (uint64_t)n;
}
HLE_FUNC("_ZN2nn3hid22GetVibrationDeviceInfoEPNS0_19VibrationDeviceInfoERKNS0_21VibrationDeviceHandleE", hid_vibration_info) {
    uint32_t *info = (uint32_t *)(uintptr_t)c->x[0];
    uint32_t h = *(uint32_t *)(uintptr_t)c->x[1];
    info[0] = 1;        // VibrationDeviceType_LinearResonantActuator
    info[1] = h & 1;    // position: left / right
}
