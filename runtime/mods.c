// Mods: game files that replace the game's own or add to them (services/fs.c, as the game opens its RomFS). Each is a
// folder in mods/smg1 or mods/smg2, as mods for the Switch or an emulator come:
//   <mod>/romfs, <mod>/<title id>/romfs, <mod>/contents/<title id>/romfs, <mod>/atmosphere/contents/<title id>/romfs,
//   or the same one folder further down, when the archive held a folder with the mod in it.
// Or a texture pack made for the Wii game in Dolphin, as most of GameBanana's are: tex1_*.png files anywhere in the folder
// (runtime/vk/texpack.c). A mod's zip, put there as downloaded, is unpacked into a folder of its name first.
// Where two mods have the same file, the higher one's is used. The order and what's switched off are kept in the settings
// (mods_order, mods_disabled: "smg1/<name>", '|' between them); a new mod is on, below the others. Changes are used from
// the game's next start. Code patches (exefs) can't be: the game's code is compiled ahead of time.
#include "mods.h"

#include <ctype.h>
#include <dirent.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "hle/game.h"
#include "unpack.h"
#include "platform.h"
#include "rt.h"
#include "settings.h"

static const struct { const char *id, *title; } k_games[2] = {{"smg1", "010099c022b96000"}, {"smg2", "0100fd8022daa000"}};
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static ModInfo mods[MODS_MAX];
static int count;

static bool is_dir(const char *p) {
    struct stat sb;
    return stat(p, &sb) == 0 && S_ISDIR(sb.st_mode);
}
static bool same(const char *a, const char *b) {  // (any case)
    while (*a && tolower((unsigned char)*a) == tolower((unsigned char)*b)) a++, b++;
    return !*a && !*b;
}
static bool child(const char *dir, const char *name, char *out, size_t cap) {  // dir's folder of that name, in any case
    DIR *d = opendir(dir);
    bool found = false;
    for (struct dirent *e; d && !found && (e = readdir(d));) {
        if (!same(e->d_name, name)) continue;
        snprintf(out, cap, "%s/%s", dir, e->d_name);
        found = is_dir(out);
    }
    if (d) closedir(d);
    return found;
}
static int count_files(const char *dir) {
    DIR *d = opendir(dir);
    int n = 0;
    for (struct dirent *e; d && (e = readdir(d));) {
        char p[1400];
        if (e->d_name[0] == '.') continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        n += is_dir(p) ? count_files(p) : 1;
    }
    if (d) closedir(d);
    return n;
}
// Its Dolphin texture pack: how many tex1_*.png files the folder has, a few levels down
static int count_textures(const char *dir, int depth) {
    DIR *d = depth < 8 ? opendir(dir) : NULL;
    int n = 0;
    for (struct dirent *e; d && (e = readdir(d));) {
        char p[1400];
        if (e->d_name[0] == '.') continue;
        snprintf(p, sizeof p, "%s/%s", dir, e->d_name);
        const size_t l = strlen(e->d_name);
        if (!strncmp(e->d_name, "tex1_", 5) && l > 4 && (same(e->d_name + l - 4, ".png") || same(e->d_name + l - 4, ".dds"))) n++;
        else if (is_dir(p)) n += count_textures(p, depth + 1);
    }
    if (d) closedir(d);
    return n;
}
// A zip put into the folder as downloaded: unpacked into a folder of its name, once (7z and rar: the player unpacks them)
static void unpack_zips(const char *dir) {
    DIR *d = opendir(dir);
    for (struct dirent *e; d && (e = readdir(d));) {
        const size_t l = strlen(e->d_name);
        if (l < 5 || e->d_name[0] == '.') continue;
        char zip[1100], to[1100], why[300] = "";
        snprintf(zip, sizeof zip, "%s/%s", dir, e->d_name);
        if (same(e->d_name + l - 3, ".7z") || same(e->d_name + l - 4, ".rar")) {
            snprintf(to, sizeof to, "%s/%.*s", dir, (int)(l - (e->d_name[l - 3] == '.' ? 3 : 4)), e->d_name);
            if (!is_dir(to)) LOG("[mods] %s: a 7z or rar archive - unpack it into a folder of its own there\n", zip);
            continue;
        }
        if (!same(e->d_name + l - 4, ".zip")) continue;
        snprintf(to, sizeof to, "%s/%.*s", dir, (int)(l - 4), e->d_name);
        if (is_dir(to)) continue;
        int files;
        const uint64_t t0 = plat_now_ns();
        bool ok = zip_extract(zip, to, &files, why, sizeof why);
        LOG("[mods] %s: %s, %d files in %.1f s%s%s\n", zip, ok ? "unpacked" : "not unpacked", files, (double)(plat_now_ns() - t0) / 1e9, ok ? "" : ": ", ok ? "" : why);
    }
    if (d) closedir(d);
}
static bool find_romfs(const char *base, const char *title, char *out, size_t cap) {
    static const char *const ways[][2] = {{NULL}, {"contents"}, {"atmosphere", "contents"}};
    for (int w = 0; w < 3; w++) {
        char a[1100], b[1100];
        snprintf(a, sizeof a, "%s", base);
        bool ok = true;
        for (int k = 0; k < 2 && ok && ways[w][k]; k++) ok = child(a, ways[w][k], b, sizeof b), snprintf(a, sizeof a, "%s", b);
        if (!ok) continue;
        if (!w && child(a, "romfs", out, cap)) return true;
        if (child(a, title, b, sizeof b) && child(b, "romfs", out, cap)) return true;
    }
    return false;
}
static int place(const char *list, const ModInfo *m) {  // where it is in a list of the settings, -1: it isn't
    char name[300];
    const size_t n = (size_t)snprintf(name, sizeof name, "%s/%s", k_games[m->game].id, m->name);
    int i = 0;
    for (const char *p = list; *p; i++) {
        const size_t l = strcspn(p, "|");
        if (l == n && !strncmp(p, name, l)) return i;
        p += l + (p[l] == '|');
    }
    return -1;
}
static int by_place(const void *a, const void *b) {
    const ModInfo *x = a, *y = b;
    const unsigned i = (unsigned)place(g_settings.mods_order, x), j = (unsigned)place(g_settings.mods_order, y);  // (-1: last)
    return i != j ? i < j ? -1 : 1 : x->game != y->game ? x->game - y->game : strcmp(x->name, y->name);
}
static void keep(void) {  // (locked) the order and switches into the settings
    char order[sizeof g_settings.mods_order] = "", off[sizeof g_settings.mods_disabled] = "";
    for (int i = 0; i < count; i++) {
        size_t l = strlen(order), k = strlen(off);
        snprintf(order + l, sizeof order - l, "%s%s/%s", l ? "|" : "", k_games[mods[i].game].id, mods[i].name);
        if (!mods[i].on) snprintf(off + k, sizeof off - k, "%s%s/%s", k ? "|" : "", k_games[mods[i].game].id, mods[i].name);
    }
    memcpy(g_settings.mods_order, order, sizeof order), memcpy(g_settings.mods_disabled, off, sizeof off);
}

void mods_scan(void) {
    pthread_mutex_lock(&lock);
    count = 0;
    mkdir("mods", 0755);
    for (int g = 0; g < 2; g++) {
        char dir[64];
        snprintf(dir, sizeof dir, "mods/%s", k_games[g].id);
        mkdir(dir, 0755);
        unpack_zips(dir);
        DIR *d = opendir(dir);
        for (struct dirent *e; d && count < MODS_MAX && (e = readdir(d));) {
            char base[1100], inner[1400] = "";
            snprintf(base, sizeof base, "%s/%s", dir, e->d_name);
            if (e->d_name[0] == '.' || strchr(e->d_name, '|') || !is_dir(base)) continue;
            ModInfo *m = &mods[count];
            *m = (ModInfo){.game = g};
            snprintf(m->name, sizeof m->name, "%s", e->d_name);
            bool found = find_romfs(base, k_games[g].title, m->romfs, sizeof m->romfs);
            if (!found) {  // (one folder further down)
                DIR *s = opendir(base);
                for (struct dirent *f; s && !found && (f = readdir(s));) {
                    if (f->d_name[0] == '.') continue;
                    snprintf(inner, sizeof inner, "%s/%s", base, f->d_name);
                    found = is_dir(inner) && find_romfs(inner, k_games[g].title, m->romfs, sizeof m->romfs);
                }
                if (s) closedir(s);
            }
            m->textures = count_textures(base, 0);
            if (!found) m->romfs[0] = 0;
            if (!found && !m->textures) { LOG("[mods] %s: no game files in it (a romfs folder) and no texture pack (tex1_*.png)\n", base); continue; }
            m->on = place(g_settings.mods_disabled, m) < 0;
            m->files = found ? count_files(m->romfs) : 0;
            count++;
        }
        if (d) closedir(d);
    }
    qsort(mods, (size_t)count, sizeof *mods, by_place);
    if (count) keep();
    for (int i = 0; i < count; i++)
        LOG("[mods] %s/%s: %s, %d game files, %d textures for Dolphin\n", k_games[mods[i].game].id, mods[i].name, mods[i].on ? "on" : "off", mods[i].files, mods[i].textures);
    pthread_mutex_unlock(&lock);
}
int mods_count(void) { return count; }
bool mods_info(int i, ModInfo *out) {
    pthread_mutex_lock(&lock);
    const bool ok = i >= 0 && i < count;
    if (ok) *out = mods[i];
    pthread_mutex_unlock(&lock);
    return ok;
}
void mods_set_on(int i, bool on) {
    pthread_mutex_lock(&lock);
    if (i >= 0 && i < count) mods[i].on = on, keep();
    pthread_mutex_unlock(&lock);
}
void mods_move(int i, int by) {
    pthread_mutex_lock(&lock);
    int to = i + by;
    while (i >= 0 && i < count && to >= 0 && to < count && mods[to].game != mods[i].game) to += by;
    if (i >= 0 && i < count && to >= 0 && to < count) {
        const ModInfo m = mods[i];
        mods[i] = mods[to], mods[to] = m;
        keep();
    }
    pthread_mutex_unlock(&lock);
}
int mods_romfs_roots(char (*root)[1100], char (*name)[256], int max) {
    pthread_mutex_lock(&lock);
    int n = 0;
    for (int i = 0; i < count && n < max; i++) {
        if (!mods[i].on || !mods[i].romfs[0] || strcmp(k_games[mods[i].game].id, game_info()->id)) continue;
        snprintf(root[n], 1100, "%s", mods[i].romfs), snprintf(name[n], 256, "%s", mods[i].name);
        n++;
    }
    pthread_mutex_unlock(&lock);
    return n;
}
int mods_texture_roots(char (*root)[1100], int max) {
    pthread_mutex_lock(&lock);
    int n = 0;
    for (int i = 0; i < count && n < max; i++) {
        if (!mods[i].on || !mods[i].textures || strcmp(k_games[mods[i].game].id, game_info()->id)) continue;
        snprintf(root[n++], 1100, "mods/%s/%s", k_games[mods[i].game].id, mods[i].name);
    }
    pthread_mutex_unlock(&lock);
    return n;
}
