// What the games' texts mean by their signs. They show the same Joy-Con wherever something is shaken, tilted or aimed; here
// that's done with a button, the left stick or the mouse as often as not. And they say B for jumping, the lowest button of a
// Switch controller, as for going back: A jumps too, the lowest one elsewhere, and on the keyboard it's the key that should.
// So as a text archive is loaded, tilting, aiming and jumping get signs of their own, numbers nothing else uses: prompts.c
// draws them. "{Joy-Con}/{console}" is one sign then: what tilts is the same wherever it's played.
#include <string.h>

#include "../hle.h"

typedef enum { SHAKE, TILT, AIM, NOT_JUMP } Job;  // what the Joy-Con stands for; NOT_JUMP: B is B
enum { JOBS = 12 };
static const struct { const char *label; Job job; } k_jobs[2][JOBS] = {
    {{"Common_TamakoroTutorial006", TILT}, {"HellBallZone_SignBoard001", TILT}, {"HellBallZone_SignBoard002", TILT}, {"TamakoroExBZone_SignBoard001", TILT},
     {"TamakoroExBZone_SignBoard002", TILT}, {"SurfingLv2Galaxy_Penguin007", TILT}, {"AstroDome_Butler012", AIM}, {"DiskGardenZone_Tico001", AIM},
     {"PeachCastleGardenGalaxy_Kinopio013", AIM}, {"ZZZ_Layout_HelpAim", AIM}, {"Layout_BackButtonBack", NOT_JUMP}, {"ZZZ_Layout_HelpAB", NOT_JUMP}},
    {{"TamakoroTutorial_Flow005", TILT}, {"Help_Aim", AIM}, {"BackButton_Back", NOT_JUMP}, {"Help_AB", NOT_JUMP}},
};
static Job job(int game, const char *label, size_t len) {
    for (int i = 0; i < JOBS; i++)
        if (k_jobs[game][i].label && strlen(k_jobs[game][i].label) == len && !memcmp(k_jobs[game][i].label, label, len)) return k_jobs[game][i].job;
    return SHAKE;
}
static uint16_t u16(const void *p) { uint16_t v; memcpy(&v, p, 2); return v; }
static uint32_t u32(const void *p) { uint32_t v; memcpy(&v, p, 4); return v; }

// A tag in a text: its length in bytes, 0 if there's none here. *icon: the icon font's sign it is (its character - 0x30), else -1
static size_t tag(int game, const uint8_t *t, int *icon) {
    *icon = -1;
    if (game == 0 && u16(t) == 0x1A) {  // 1A, its length, its group; the icons' is 3
        if (t[2] < 4) return 0;
        if (t[3] == 3 && t[2] >= 6) *icon = u16(t + 4);
        return t[2];
    }
    if (game == 1 && u16(t) == 0x0E) {  // 0E, its group, its number in it, how much follows
        if (u16(t + 2) == 3 && u16(t + 6) == 2) *icon = u16(t + 8);
        return 8 + (size_t)u16(t + 6);
    }
    return 0;
}
static int rewrite(int game, uint8_t *text, size_t room, Job job) {
    // the signs' numbers, and (in the second game, whose tags have both) their tags'
    static const struct { int hand[2], console, b, to[3], no[3]; } k[2] = {{{0x47, 0x47}, 0x44, 0x39, {0x01, 0x45, 0x46}, {0, 0, 0}},
                                                                           {{0x63, 0x03}, 0x5E, 0x52, {0x01, 0x61, 0x62}, {0x01, 0x56, 0x57}}};  // (to: jump, tilt, aim)
    size_t end = 0, n;
    int icon, done = 0;
    while (end + 2 <= room && u16(text + end)) end += (n = tag(game, text + end, &icon)) ? n : 2;
    if (end + 2 > room) return 0;
    for (size_t at = 0; at < end; at += n ? n : 2) {
        n = tag(game, text + at, &icon);
        const bool jump = icon == k[game].b && job != NOT_JUMP;
        if (!jump && ((icon != k[game].hand[0] && icon != k[game].hand[1]) || (job != TILT && job != AIM))) continue;
        const int as = jump ? 0 : job == TILT ? 1 : 2;
        const uint16_t to = (uint16_t)k[game].to[as], no = (uint16_t)k[game].no[as];
        memcpy(text + at + (game ? 8 : 4), &to, 2);
        if (game) memcpy(text + at + 4, &no, 2);
        done++;
        if (as != 1) continue;
        for (size_t to_it = at + n, k2; to_it < end && to_it <= at + n + 12; to_it += k2 ? k2 : 2) {  // (" or " and the like between them)
            int other;
            k2 = tag(game, text + to_it, &other);
            if (other != k[game].console) { if (k2) break; continue; }
            const size_t from = to_it + k2, less = from - (at + n);
            memmove(text + at + n, text + from, end - from);
            memset(text + end - less, 0, less);
            end -= less;
            break;
        }
    }
    return done;
}

// Super Mario Galaxy: Message.bmg and the table of its messages' names, as MessageData's constructor gets them
void rt_messages_bmg(uint64_t bmg, uint64_t names) {
    uint8_t *b = (uint8_t *)(uintptr_t)bmg, *inf = NULL, *dat = NULL;
    const uint8_t *t = (const uint8_t *)(uintptr_t)names;
    if (!b || !t || memcmp(b, "GSEM", 4)) return;
    for (uint32_t i = 0, at = 32, n = u32(b + 12); i < n; i++, at += u32(b + at + 4)) {
        if (!memcmp(b + at, "1FNI", 4)) inf = b + at;
        if (!memcmp(b + at, "1TAD", 4)) dat = b + at;
    }
    if (!inf || !dat) return;
    // the table: how many, how many columns, where its rows begin, how long one is; the columns: two, a name and a number
    const uint32_t rows = u32(t), columns = u32(t + 4), first = u32(t + 8), row = u32(t + 12), texts = first + rows * row;
    int name = -1, index = -1, done = 0;
    for (uint32_t i = 0; i < columns; i++) {
        const uint8_t *c = t + 16 + i * 12;
        if (c[11] == 6) name = u16(c + 8);  // (6: text)
        else index = u16(c + 8);
    }
    if (name < 0 || index < 0) return;
    for (uint32_t i = 0; i < rows; i++) {
        const uint8_t *r = t + first + i * row;
        const char *label = (const char *)t + texts + u32(r + name);
        const uint32_t at = u32(r + index);
        if (at >= u16(inf + 8)) continue;
        const uint32_t text = u32(inf + 16 + at * u16(inf + 10));
        if (text + 8 < u32(dat + 4)) done += rewrite(0, dat + 8 + text, u32(dat + 4) - 8 - text, job(0, label, strlen(label)));
    }
    if (done) LOG("[prompts] %d signs for jumping, tilting and aiming in the messages\n", done);
}
// Super Mario Galaxy 2: each .msbt as it's opened
void rt_messages_msbt(uint64_t file) {
    uint8_t *b = (uint8_t *)(uintptr_t)file, *lbl = NULL, *txt = NULL;
    uint32_t size = 0;
    if (!b || memcmp(b, "MsgStdBn", 8)) return;
    for (uint32_t i = 0, at = 32, n = u16(b + 14); i < n; i++, at = (at + 16 + u32(b + at + 4) + 15) & ~15u) {
        if (!memcmp(b + at, "1LBL", 4)) lbl = b + at + 16;
        if (!memcmp(b + at, "2TXT", 4)) txt = b + at + 16, size = u32(b + at + 4);
    }
    if (!lbl || !txt) return;
    int done = 0;
    for (uint32_t i = 0; i < u32(lbl); i++) {  // (a hash table: each slot's names, their length before them and their number after)
        const uint8_t *l = lbl + u32(lbl + 8 + i * 8);
        for (uint32_t n = u32(lbl + 4 + i * 8); n; n--, l += 1 + l[0] + 4) {
            const uint32_t at = u32(l + 1 + l[0]);
            if (at >= u32(txt)) continue;
            const uint32_t text = u32(txt + 4 + at * 4), end = at + 1 < u32(txt) ? u32(txt + 8 + at * 4) : size;
            if (text < end && end <= size) done += rewrite(1, txt + text, end - text, job(1, (const char *)l + 1, l[0]));
        }
    }
    if (done) LOG("[prompts] %d signs for jumping, tilting and aiming in the messages\n", done);
}
