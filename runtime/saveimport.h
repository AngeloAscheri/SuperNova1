// Saves from elsewhere: a game's save as the Switch emulators keep it - Ryujinx, yuzu and the projects that carried it on -
// or a folder of its files (a backup made on a Switch, a portable emulator's), copied into NovaRecomp's save folder
// (user/save/<game>/save_0: runtime/services/fs.c). From the start screen: no game is running then.
#pragma once
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int game;                // 0: Super Mario Galaxy, 1: Super Mario Galaxy 2
    char from[24];           // "Ryujinx", "Eden" ... - "Backup" for one an import kept
    char user[64];           // the emulator's profile name ("" = not known)
    char dir[1100];          // the folder holding the save's files
    long long mtime;         // the newest file's (seconds since 1970)
    unsigned long long bytes;
    int files;
} FoundSave;

// The game's saves the emulators have, and the backups imports kept, newest first (at most max). Scans the disk.
int saves_find(int game, FoundSave *out, int max);
// A folder picked by the player: the game's save in it, if there is one
bool saves_from_folder(int game, const char *dir, FoundSave *out);
// Copies s in as NovaRecomp's save. The current one, if any, is moved aside first to save_0.before-import-<date and time>
// beside it (its path into backup, "" = there was none). false: nothing changed (why in msg).
bool saves_import(const FoundSave *s, char *backup, size_t backup_cap, char *msg, size_t msg_cap);

#ifdef __cplusplus
}
#endif
