// The games' pictures of Joy-Cons, for other devices: the help page's two halves, with lines from what each button does to
// where it is, and the guides on tilting and shaking, where a stick or a button does that. A picture of the same size, the
// lines and frames around it the game's.
#include <stddef.h>
#include <string.h>

#include "../input_bind.h"
#include "signs.h"

static const uint32_t BLACK = 0, WHITE = 0xFFFFFF, GRAY = 0x616161, BLUE = 0x00AFFF, SKY = 0xB0D8FF;  // (the guides' arrows and ground)
enum { AS_IS = 0xFFFFFF, PRESSED = 0x6CC6FF };

// ================================================================== the help page, 112 x 304: its lines end at fixed places
// Half a controller, its inner edge straight. x is the left one's: the right one's is 112 - x
static void half(const Canvas *c, bool right, bool ps) {
#define X(x) (right ? 112 - (x) : (x))
    Form body[] = {{FORM_BOX, {16, 26, 150, ps ? 200 : 206, 38}}, {FORM_LINE, {50, 150, 37, 270, 26}}};
    if (right) body[0].v[0] = -38, body[0].v[2] = 96;
    body[1].v[0] = X(50), body[1].v[2] = X(37);
    sign_paint_soft(c, body, 2, 0, BLACK, 40), sign_paint_soft(c, body, 2, -4, WHITE, 40);
    const Form cut = {FORM_BOX, {right ? 0 : 108, 26, right ? 4 : 112, ps ? 200 : 206, 0}};
    sign_paint(c, &cut, 1, 0, BLACK);
}
static void stick(const Canvas *c, float x, float y) {
    const Form rim = {FORM_DISC, {x, y, 23}}, top = {FORM_DISC, {x, y, 15.5f}};
    sign_paint(c, &rim, 1, 0, BLACK), sign_paint(c, &rim, 1, -2, GRAY), sign_paint(c, &top, 1, 0, BLACK), sign_paint(c, &top, 1, -1.5f, 0x7C7C7C);
}
static void cross(const Canvas *c, float x, float y) {
    const Form arms[] = {{FORM_BOX, {x - 6.5f, y - 20, x + 6.5f, y + 20, 2.5f}}, {FORM_BOX, {x - 20, y - 6.5f, x + 20, y + 6.5f, 2.5f}}};
    sign_paint(c, arms, 2, 0, BLACK), sign_paint(c, arms, 2, -2, GRAY);
}
static void pad_half(const Canvas *c, const SignsState *s, bool right, uint32_t mark) {
    const bool ps = s->icons == SIGNS_PLAYSTATION;
    half(c, right, ps);
    if (!right) {
        if (ps) {  // (its stick is the lower one: on with the line, past the cross)
            const Form to[] = {{FORM_LINE, {22, 82, 82, 82, 1.4f}}, {FORM_LINE, {82, 82, 82, 150, 1.4f}}};
            sign_paint(c, to, 2, 0, mark);
            cross(c, 46, 116), stick(c, 80, 168);
        } else stick(c, 52, 79), cross(c, 74, 146);
        sign_stamp(c, s, SIGN_PAD + BIND_MINUS, 90, 48, 0.24f, AS_IS);
        return;
    }
    // the pairs that spin and that jump, as the game marks them, then the four
    static const float at[4][2] = {{57, 57}, {80, 80}, {57, 103}, {34, 80}};  // (top, right, bottom, left)
    static const int by_place[4] = {BIND_X, BIND_A, BIND_B, BIND_Y}, by_label[4] = {BIND_Y, BIND_B, BIND_A, BIND_X};
    static const int places[4][2] = {{0, 3}, {1, 2}, {0, 0}, {0, 0}};
    for (int i = 0; i < 2; i++) {
        const Form pair = {FORM_LINE, {at[places[i][0]][0], at[places[i][0]][1], at[places[i][1]][0], at[places[i][1]][1], 17}};
        sign_paint(c, &pair, 1, 0, mark);
    }
    // (what's printed there: by their labels, the one that stands for a Switch's A is the one at the bottom)
    SignsState plain = *s;
    for (int b = 0; b < 4; b++) plain.on_pad[b] = (int16_t)(b == BIND_A ? 1 : b == BIND_B ? 0 : b == BIND_X ? 3 : 2);  // (SDL's south, east, west, north)
    plain.face = 0;
    for (int i = 0; i < 4; i++) sign_stamp(c, &plain, SIGN_PAD + (s->icons == SIGNS_SWITCH ? by_place : by_label)[i], at[i][0], at[i][1], 0.34f, AS_IS);
    sign_stamp(c, s, SIGN_PAD + BIND_PLUS, 23, 43, 0.24f, AS_IS);
    stick(c, ps ? 34 : 40, 163);
}
static void key_half(const Canvas *c, const SignsState *s, bool right, uint32_t mark) {
    (void)mark;
    const int16_t *k = s->on_key;
    if (!right) {
        const Canvas at = {c->px, c->w, c->h, c->zoom * 1.24f, c->left + 4 * c->zoom, c->top + 48 * c->zoom, false};  // (the line ends at the upper one)
        sign_keys(&at, &k[BIND_LS_UP], -1);
        sign_stamp(c, s, SIGN_SHAKE, 71, 272, 0.62f, AS_IS);
        return;
    }
    sign_cap(c, 8, 24, 50, 46, k[BIND_PLUS], false);
    sign_cap(c, 2, 52, 60, 76, k[BIND_Y], false), sign_cap(c, 64, 52, 110, 76, k[BIND_X], false);
    sign_cap(c, 14, 82, 76, 106, k[BIND_A], false), sign_cap(c, 14, 112, 76, 136, k[BIND_B], false);  // (the line ends at the first)
    const Canvas at = {c->px, c->w, c->h, c->zoom * 1.16f, c->left + 8 * c->zoom, c->top + 128 * c->zoom, false};
    sign_keys(&at, &k[BIND_RS_UP], -1);
    sign_stamp(c, s, SIGN_AIM, 57, 258, 1, AS_IS);
}

// ================================================================== the guides: 307 x 461 and 307 x 307
// (The larger ones have two photographs, and where they meet the game puts its cross or check: nothing there.)
static const float k_way[4][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
static void arrow(const Canvas *c, float x, float y, float size, int way) {
    const Form f = {FORM_ARROW, {x, y, size, (float)way}};
    sign_paint(c, &f, 1, 5, WHITE), sign_paint(c, &f, 1, 0, BLUE);
}
static void big_stick(const Canvas *c, const SignsState *s, int pose, float y, float r, bool pointing) {
    if (s->icons == SIGNS_KEYS) {
        const Canvas at = {c->px, c->w, c->h, c->zoom * 2.8f, c->left + (153.5f - 41.7f * 2.8f) * c->zoom, c->top + (y - 40.7f * 2.8f) * c->zoom, false};
        sign_keys(&at, &s->on_key[BIND_LS_UP], pose);
        return;
    }
    const float dx = pose < 0 ? 0 : k_way[pose][0], dy = pose < 0 ? 0 : k_way[pose][1], top = r * 0.62f;
    const Form foot = {FORM_DISC, {153.5f, y + r * 0.12f, r}}, rim = {FORM_DISC, {153.5f, y, r}}, stem = {FORM_DISC, {153.5f + dx * r * 0.16f, y + dy * r * 0.16f + r * 0.07f, top}},
               cap = {FORM_DISC, {153.5f + dx * r * 0.27f, y + dy * r * 0.27f, top}};
    sign_paint(c, &foot, 1, 0, BLACK), sign_paint(c, &rim, 1, 0, BLACK), sign_paint(c, &rim, 1, -7, WHITE);
    sign_paint(c, &stem, 1, 0, BLACK), sign_paint(c, &cap, 1, 0, BLACK), sign_paint(c, &cap, 1, -6, WHITE);
    sign_text(c, "L", cap.v[0], cap.v[1] + 1, r * 0.9f, 80, GRAY);
    if (pointing && pose >= 0) arrow(c, 153.5f + dx * (r + 25), y + dy * (r + 23), 26, pose);
}
static void big_way(const Canvas *c, int pose, float y) {  // where that goes; at rest a dot
    const Form dot = {FORM_DISC, {153.5f, y, 20}};
    if (pose < 0) sign_paint(c, &dot, 1, 5, WHITE), sign_paint(c, &dot, 1, 0, BLUE);
    else arrow(c, 153.5f - k_way[pose][0] * 15, y - k_way[pose][1] * 15, 62, pose);
}
static void big_button(const Canvas *c, const SignsState *s, int what, float y, bool pressed) {
    if (pressed) {  // (rays around it)
        static const float ray[6][4] = {{-62, -44, -80, -56}, {62, -44, 80, -56}, {-74, 0, -94, 0}, {74, 0, 94, 0}, {-30, -68, -39, -86}, {30, -68, 39, -86}};
        for (int i = 0; i < 6; i++) {
            const Form f = {FORM_LINE, {153.5f + ray[i][0], y + ray[i][1], 153.5f + ray[i][2], y + ray[i][3], 4.5f}};
            sign_paint(c, &f, 1, 3, WHITE), sign_paint(c, &f, 1, 0, BLUE);
        }
    }
    sign_stamp(c, s, what, 153.5f, y + (pressed ? 5 : 0), 1.55f, pressed ? PRESSED : AS_IS);
}

bool sign_picture(const Canvas *c, const SignsState *s, int picture, int pose, bool pressed, uint32_t mark) {
    const bool keys = s->icons == SIGNS_KEYS;
    if (picture <= PICTURE_TOP_RIGHT ? s->icons == SIGNS_SWITCH : picture == PICTURE_SPIN ? s->gyro && !keys : !s->tilt) return false;
    memset(c->px, 0, (size_t)c->w * (size_t)c->h * 4);
    if (picture >= PICTURE_STICK) {
        const Form all = {FORM_BOX, {-9, -9, 999, 999, 0}};
        sign_paint(c, &all, 1, 0, SKY);
    }
    switch (picture) {
    case PICTURE_LEFT: case PICTURE_RIGHT: (keys ? key_half : pad_half)(c, s, picture == PICTURE_RIGHT, mark); break;
    case PICTURE_TOP_LEFT: case PICTURE_TOP_RIGHT: {  // (112 x 88)
        const bool right = picture == PICTURE_TOP_RIGHT;
        sign_stamp(c, s, right ? BIND_ZR : BIND_ZL, 56, 24, 0.56f, AS_IS), sign_stamp(c, s, right ? BIND_R : BIND_L, 56, 66, 0.5f, AS_IS);
        break;
    }
    case PICTURE_STICK: big_stick(c, s, pose, 106, 74, false), big_way(c, pose, 350); break;
    case PICTURE_STICK_AND_JUMP: big_stick(c, s, pose, 121, 62, true), big_button(c, s, BIND_A, 356, pressed); break;
    case PICTURE_SPIN: big_button(c, s, BIND_Y, 158, pressed); break;
    default: break;
    }
    return true;
}
