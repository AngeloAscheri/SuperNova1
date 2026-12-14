// The signs of buttons, sticks and keys (signs.c), and the pictures made of them (pictures.c): drawn on the CPU in the style
// of the games' own icon font, for the games' textures (prompts.c) and for the interface (runtime/ui/ui.mm)
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { SIGNS_SWITCH = 1, SIGNS_XBOX, SIGNS_PLAYSTATION, SIGNS_KEYS };  // (as g_settings.button_icons; 0 there: automatic)
// What a sign stands for: one of the Switch's buttons (BIND_*, runtime/input_bind.h: whatever the player has it on), or
enum {
    SIGN_LSTICK = 32, SIGN_RSTICK,
    SIGN_SHAKE, SIGN_AIM, SIGN_TILT,  // the controller in the hand: what does that job, which may be a button or a stick
    SIGN_JUMP,        // A and B both jump: the lowest button, and on the keyboard A's
    SIGN_OK, SIGN_BACK, SIGN_TAB_LEFT, SIGN_TAB_RIGHT, SIGN_MENU_HELD, SIGN_MENU,  // the interface's own, not rebound
    SIGN_PAD = 64,    // + BIND_*: what it's on on the controller, whatever is being played with
    SIGN_KEY = 96,    // + BIND_*: on the keyboard
    SIGN_COUNT = 128,
};
enum { SIGN_W = 83, SIGN_H = 85 };  // a sign's size, as the games' font has them

// All that decides how the signs look; the same one (memcmp) is the same signs
typedef struct {
    int icons, pad;       // SIGNS_*: what's being played with, and the controller (the last one, where it's the keyboard now)
    int face;             // g_settings.face_buttons
    int gyro, tilt;       // the controller's gyro is in use; the left stick tilts instead
    int16_t on_pad[16], on_key[24];
} SignsState;
void signs_state(SignsState *s);
int sign_letter(const SignsState *s, int host);  // a controller binding that's a face button: which is printed there, BIND_A .. BIND_Y
bool sign_is_a(const SignsState *s);  // what's A there says A

// Where to draw: RGBA8, w x h. A sign's pixel is zoom of the picture's, from (left, top) on; shaded: grayer toward its foot
typedef struct { uint8_t *px; int w, h; float zoom, left, top; bool shaded; } Canvas;
// The game's own icon for it, SIGN_W x SIGN_H out of a sheet 256 wide, or NULL: used where nothing needs scaling
typedef const uint8_t *SignOwn(void *ctx, int what);
void sign_draw(const Canvas *c, const SignsState *s, int what, SignOwn *own, void *ctx);

// Parts of pictures. Colors: 0xRRGGBB
typedef struct { enum { FORM_BOX, FORM_DISC, FORM_LINE, FORM_ARROW } kind; float v[5]; } Form;
//   box: x0, y0, x1, y1, its corners' radius; disc: x, y, radius; line: x0, y0, x1, y1, half its width;
//   arrow (a triangle): x, y, size, which way (SIGN_UP ..)
enum { SIGN_UP, SIGN_DOWN, SIGN_LEFT, SIGN_RIGHT };
void sign_paint(const Canvas *c, const Form *f, int n, float grow, uint32_t rgb);  // all n as one, that much larger
void sign_paint_soft(const Canvas *c, const Form *f, int n, float grow, uint32_t rgb, float soft);  // ... flowing into each other
void sign_text(const Canvas *c, const char *t, float x, float y, float size, float most, uint32_t rgb);  // centered, at most that wide
void sign_cap(const Canvas *c, float x0, float y0, float x1, float y1, int key, bool down);  // a key or mouse button
void sign_keys(const Canvas *c, const int16_t keys[4], int down);  // four keys as they lie; down: SIGN_UP .. pressed, -1 none
void sign_stamp(const Canvas *c, const SignsState *s, int what, float x, float y, float zoom, uint32_t tint);  // a sign, centered there

// ---- pictures.c: in place of the games' pictures of Joy-Cons
enum { PICTURE_LEFT, PICTURE_RIGHT, PICTURE_TOP_LEFT, PICTURE_TOP_RIGHT,        // the help page's: each half, its shoulder buttons
       PICTURE_STICK, PICTURE_STICK_AND_JUMP, PICTURE_SPIN };                    // the guides'
// pose: SIGN_UP .. for a stick moved, -1 at rest; pressed: the button is; mark: the help page's lines' color. False: the
// game's own is right for that device
bool sign_picture(const Canvas *c, const SignsState *s, int picture, int pose, bool pressed, uint32_t mark);

#ifdef __cplusplus
}
#endif
