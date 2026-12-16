// Achievements (runtime/achievements.h): each one a moment in play - a star or a Grand Star collected, a count reached,
// a power-up, a challenge done - seen as it happens. Twice a second the game's own state is read (runtime/hle/galaxy.c)
// and an achievement whose condition becomes true is earned; the challenges, which hang on what happens within a star's
// run (a jump, a hit, the clock), are earned by the run's own tracking (galaxy.c) the moment they're met. What a file
// already holds when it's loaded isn't earned again: from the title or the file menu into a file (a load, a new file,
// Mario or Luigi) the next look is the new starting point, as RetroAchievements counts them. Cheats don't stop them:
// they're the player's own. Off by default (g_settings.achievements, the Achievements page): nothing is read or earned
// until the player turns them on, and turning them on in play starts counting from that moment, as a load does.
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "../achievements.h"
#include "../project.h"
#include "../hle.h"
#include "../platform.h"
#include "../paths.h"
#include "../retroach.h"
#include "../settings.h"
#include "ach_list.h"
#include "game.h"

// ------------------------------------------------------------------ the lists (runtime/hle/ach_list.c)
static const Ach *list(int g, int *n) { return ach_list(g, n); }
int ach_game_now(void) { return strcmp(game_info()->id, "smg2") ? 0 : 1; }
uint32_t ach_ra_game(int g) { return g ? 190 : 189; }
int ach_count(int g) {
    int n;
    list(g, &n);
    return n;
}
const AchInfo *ach_info(int g, int i) {
    int n;
    const Ach *l = list(g, &n);
    return i >= 0 && i < n ? &l[i].info : NULL;
}
const char *ach_group_name(int g, int group) { return ach_list_group(g, group); }
int ach_group_count(int g) {
    int n = 0;
    while (ach_list_group(g, n)) n++;
    return n;
}

// ------------------------------------------------------------------ earned: achievements-<game>.txt
// One line per achievement earned: its id and when (Unix time). Read once; each new one appended.
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static int64_t *g_earned[ACH_GAMES];
static bool g_loaded[ACH_GAMES], g_file_bad[ACH_GAMES];
static int g_popup[16], g_npopup;  // earned in the game played, waiting for the popup

static void file_path(int g, char *out, size_t n) {
    snprintf(out, n, "%s/achievements-%s.txt", rt_data_root(), g ? "smg2" : "smg1");
}
static int index_of(int g, const char *id) {
    int n;
    const Ach *l = list(g, &n);
    for (int i = 0; i < n; i++)
        if (!strcmp(l[i].info.id, id)) return i;
    return -1;
}
static void load_locked(int g) {
    if (g_loaded[g]) return;
    g_loaded[g] = true;
    g_earned[g] = calloc((size_t)ach_count(g) + 1, sizeof(int64_t));
    char path[1100], line[200];
    file_path(g, path, sizeof path);
    FILE *f = fopen(path, "rb");
    if (!f) return;  // (none yet)
    while (fgets(line, sizeof line, f)) {
        char id[96];
        long long when;
        if (line[0] == '#' || sscanf(line, "%95s %lld", id, &when) != 2) continue;
        int i = index_of(g, id);
        if (i >= 0 && !g_earned[g][i]) g_earned[g][i] = when;
    }
    if (ferror(f)) g_file_bad[g] = true;
    fclose(f);
}

// (test) LARECOMP_ACHIEVEMENTS=1: on, whatever the settings say
static bool on(void) {
    static int forced = -1;
    if (forced < 0) forced = getenv("LARECOMP_ACHIEVEMENTS") != NULL;
    return g_settings.achievements || forced;
}

void ach_award(int g, int i, const char *why) {
    if (!on() || i < 0 || i >= ach_count(g)) return;
    pthread_mutex_lock(&g_lock);
    load_locked(g);
    if (g_earned[g][i]) {
        pthread_mutex_unlock(&g_lock);
        return;
    }
    int64_t now = (int64_t)time(NULL);
    g_earned[g][i] = now;
    char path[1100];
    file_path(g, path, sizeof path);
    FILE *f = fopen(path, "ab");
    if (f) {
        if (ftell(f) == 0) fputs("# " PROJECT_NAME ": the achievements earned, and when (Unix time). Delete a line to earn it again.\n", f);
        fprintf(f, "%s %lld\n", list(g, &(int){0})[i].info.id, (long long)now);
        if (fclose(f)) g_file_bad[g] = true;
    } else g_file_bad[g] = true;
    if (g == ach_game_now() && g_npopup < (int)(sizeof g_popup / sizeof *g_popup)) g_popup[g_npopup++] = i;
    pthread_mutex_unlock(&g_lock);
    LOG("[achievement] earned \"%s\" (%s)%s\n", ach_info(g, i)->title, why, f ? "" : " - achievements file not written");
    ra_earned();
}
void ach_award_id(const char *id, const char *why) { ach_award(ach_game_now(), index_of(ach_game_now(), id), why); }

int64_t ach_earned(int g, int i) {
    if (g < 0 || g >= ACH_GAMES || i < 0 || i >= ach_count(g)) return 0;
    pthread_mutex_lock(&g_lock);
    load_locked(g);
    int64_t t = g_earned[g][i];
    pthread_mutex_unlock(&g_lock);
    return t;
}
bool ach_file_error(int g) {
    pthread_mutex_lock(&g_lock);
    load_locked(g);
    bool bad = g_file_bad[g];
    pthread_mutex_unlock(&g_lock);
    return bad;
}
int ach_next_popup(void) {
    pthread_mutex_lock(&g_lock);
    int i = -1;
    if (g_npopup) {
        i = g_popup[0];
        memmove(g_popup, g_popup + 1, (size_t)--g_npopup * sizeof *g_popup);
    }
    pthread_mutex_unlock(&g_lock);
    return g_settings.ach_popups ? i : -1;
}

// ------------------------------------------------------------------ the look, twice a second
// Each achievement's state at the last look (the starting point after a load): met, and its count (the page's)
static bool *g_met;
static int *g_have, *g_need;
static bool g_base_ok;         // g_met holds a look from this file
static uint64_t g_file_id;     // (which file: galaxy_file_id)
static bool g_was_on;
static double g_next_look;

bool ach_progress(int g, int i, int *have, int *need) {
    if (g != ach_game_now() || !g_have || i < 0 || i >= ach_count(g) || g_need[i] <= 0) return false;
    *have = g_have[i], *need = g_need[i];
    return true;
}

void achievements_frame(void) {
    if (!on()) {
        g_was_on = false, g_base_ok = false;
        return;
    }
    double now = (double)plat_now_ns() / 1e9;
    galaxy_track();  // (every frame: the run's own counts, for the challenges)
    ach_ra_frame();  // (every frame: the ones run as the set writes them)
    if (now < g_next_look) return;
    g_next_look = now + 0.5;
    int g = ach_game_now(), n;
    const Ach *l = list(g, &n);
    if (!g_met) {
        g_met = calloc((size_t)n + 1, sizeof *g_met);
        g_have = calloc((size_t)n + 1, sizeof *g_have), g_need = calloc((size_t)n + 1, sizeof *g_need);
    }
    uint64_t file;
    if (!galaxy_look(&file)) {  // (not in a file: the title, the file menu)
        g_base_ok = false;
        return;
    }
    bool base = !g_base_ok || !g_was_on || file != g_file_id;
    g_was_on = true;
    if (file != g_file_id && g_base_ok) LOG("[achievement] another file: what it holds is the starting point\n");
    if (file != g_file_id) ach_ra_reset();
    g_file_id = file;
    static int list_log = -1;  // (test) LARECOMP_ACH_LIST=1: every achievement's state, at each new starting point
    if (list_log < 0) list_log = getenv("LARECOMP_ACH_LIST") != NULL;
    for (int i = 0; i < n; i++) {
        int have = 0, need = 0;
        bool met = ach_list_met(g, &l[i], &have, &need);
        if (list_log && base) LOG("[achievement] %-18s %s %d/%d\n", l[i].info.id, met ? "met" : "-", have, need);
        g_have[i] = have, g_need[i] = need;
        if (met && !g_met[i] && !base) ach_award(g, i, "seen in play");
        g_met[i] = met;
    }
    g_base_ok = true;
    // (test) LARECOMP_ACH_EARN=<looks>:<id>: that one earned at that look in a file, as if seen in play
    static int looks;
    const char *e = getenv("LARECOMP_ACH_EARN");
    int when;
    char id[64];
    if (e && sscanf(e, "%d:%63s", &when, id) == 2 && ++looks == when) ach_award_id(id, "LARECOMP_ACH_EARN");
}
