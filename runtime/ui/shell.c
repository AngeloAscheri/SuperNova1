// What the start screen and the in-game menu will give the rest of the runtime. Neither is here yet (the sibling ports'
// are in their own games' style): the game starts straight away, from the files already in extracted/<game>.
#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

#include "../gamelib.h"
#include "../launcher_cli.h"
#include "../rt.h"
#include "menu.h"

#define LARECOMP_VERSION "v0.0.1"
const char *rt_version(void) { return LARECOMP_VERSION; }  // (the log's first line: runtime/main.c)

bool g_cli_preload_shaders;

static bool has_file(const char *root, const char *rel) {
    char p[1200];
    snprintf(p, sizeof p, "%s/%s", root, rel);
    FILE *f = fopen(p, "rb");
    if (f) fclose(f);
    return f != NULL;
}
bool prime_game_ready(const char *root) {
    return has_file(root, "exefs/main") && has_file(root, "exefs/sdk") && has_file(root, "romfs/hagi.config") && gamelib_present(root);
}
int prime_prepare(const char *source) {
    (void)source;
    fprintf(stderr, "[setup] not built yet: extract the games into extracted/smg1 and extracted/smg2, then make gen && make\n");
    return 1;
}
void launcher_run(const char *root) {
    if (!prime_game_ready(root)) FATAL("%s: no game files, or their game code hasn't been built (docs/BUILD-windows.md)\n", root);
}

// ---- the in-game menu
bool menu_handle_event(const SDL_Event *e) { (void)e; return false; }
void menu_apply_window_requests(void *sdl_window) { (void)sdl_window; }
void menu_render(void *cmd, uint32_t target_w, uint32_t target_h) { (void)cmd, (void)target_w, (void)target_h; }
void menu_test_open(void) {}
bool menu_input_captured(void) { return false; }
int menu_keyboard_run(const char *initial, int max_len, char *out, int cap) {
    (void)initial, (void)max_len;
    if (cap) out[0] = 0;
    return 0;
}
