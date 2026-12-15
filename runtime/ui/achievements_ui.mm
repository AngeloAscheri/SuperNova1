// The menu's Achievements page (in the game and at the start screen) and the popup when one is earned
// (runtime/achievements.h). The RetroAchievements login on the page: from a phone (a QR code over the list,
// runtime/ra_phone.c) or the name and password typed in (runtime/retroach.c).
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include <string>

#include <SDL3/SDL.h>

#include "ui.h"
extern "C" {
#include "../achievements.h"
#include "../retroach.h"
#include "../settings.h"
void settings_save(void);
}
using namespace ui;

static std::string when_text(int64_t t) {
    time_t tt = (time_t)t;
    struct tm tmv;
#ifdef _WIN32
    localtime_s(&tmv, &tt);
#else
    localtime_r(&tt, &tmv);
#endif
    char buf[64];
    strftime(buf, sizeof buf, "%b %d, %Y", &tmv);
    return buf;
}
// Its name and description: the set's own while logged in (once the server sent the set), else ours
static void names(int g, int i, std::string &title, std::string &desc) {
    char t[160], d[300];
    const AchInfo *a = ach_info(g, i);
    if (ra_names(g, i, t, sizeof t, d, sizeof d)) title = t, desc = d;
    else title = a->title, desc = a->desc;
}

// ------------------------------------------------------------------ the login
static std::string typed_name, typed_password, login_note;
static unsigned login_asked;
static std::string dots(const std::string &s) {
    size_t n = 0;
    for (unsigned char c : s) n += (c & 0xC0) != 0x80;
    return std::string(n, '*');
}

// The phone's QR code, over the list while it's shown: black on white with its quiet zone, whole pixels a module
static void phone_over(Box b) {
    RaPhone ph;
    ra_phone_status(&ph);
    if (ph.state != RA_PHONE_WAITING && ph.state != RA_PHONE_LOGGING_IN) return;
    if (ph.where_count > 1 && ph.state == RA_PHONE_WAITING && pressed(OK)) ra_phone_start();  // (the next address; the rows under it take none)
    Box p = {b.x + b.w / 2 - 330, b.y + 20, 660, 600};
    dl->AddRectFilled(P(p.x, p.y), P(p.x + p.w, p.y + p.h), IM_COL32(6, 22, 52, 245), 28 * S);
    dl->AddRect(P(p.x, p.y), P(p.x + p.w, p.y + p.h), CYAN, 28 * S, 0, 3 * S);
    text(NORMAL, 30, p.x + p.w / 2, p.y + 44, YELLOW, "Log in from your phone", 0.5f);
    float side = 330;
    if (ph.size > 0) {
        const int quiet = 4, mods = ph.size + 2 * quiet;
        float px = floorf(side * S / (float)mods);  // (whole pixels a module)
        float full = px * (float)mods, x0 = floorf((p.x + p.w / 2) * S - full / 2), y0 = floorf((p.y + 80) * S);
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + full, y0 + full), IM_COL32(255, 255, 255, 255));
        for (int y = 0; y < ph.size; y++)
            for (int x = 0; x < ph.size; x++)
                if (ra_phone_dark(&ph, x, y)) {
                    float a = x0 + (float)(x + quiet) * px, c = y0 + (float)(y + quiet) * px;
                    dl->AddRectFilled(ImVec2(a, c), ImVec2(a + px, c + px), IM_COL32(0, 0, 0, 255));
                }
        side = full / S;
    } else
        text(SMALL, 28, p.x + p.w / 2, p.y + 80 + side / 2, SOFT, "Making the code...", 0.5f);
    char line[400];
    if (ph.state == RA_PHONE_LOGGING_IN) snprintf(line, sizeof line, "Logging in...");
    else snprintf(line, sizeof line, "%s%sScan it with your phone's camera and log in there. %d:%02d left.", ph.msg, ph.msg[0] ? " " : "", ph.secs_left / 60,
                  ph.secs_left % 60);
    float y = p.y + 96 + side;
    y += text_wrapped(SMALL, 24, p.x + 40, y, p.w - 80, WHITE, line) + 8;
    std::string hint = "Your phone needs this computer's network: its Wi-Fi, not mobile data. Back closes this.";
    if (ph.where_count > 1)
        hint += std::string(" The page won't open? Choose again for this computer's next address (") + ph.where + ", " + std::to_string(ph.where_n) + " of " +
                std::to_string(ph.where_count) + ").";
    text_wrapped(SMALL, 22, p.x + 40, y, p.w - 80, SOFT, hint);
}

// ------------------------------------------------------------------ the page
static int viewed = -1;  // (the start screen: which game's list)
Page achievements_page(bool in_game) {
    if (viewed < 0 || in_game) viewed = ach_game_now();
    const int g = viewed;
    Page p;
    p.name = "Achievements";
    Row r;
    r.name = "Achievements", r.help = "Earned as you play: a star, a power-up, a challenge done. Off: nothing is earned or sent, and nothing pops up over the game. "
                                      "What a file already has when it's loaded doesn't count.";
    r.value = [] { return std::string(g_settings.achievements ? "On" : "Off"); };
    r.step = [](int) { g_settings.achievements = !g_settings.achievements, settings_save(); };
    p.rows.push_back(r);
    r = Row();
    r.name = "Popups", r.help = "A note at the top of the picture when one is earned. Off: they're still earned, and sent to RetroAchievements.";
    r.value = [] { return std::string(g_settings.ach_popups ? "On" : "Off"); };
    r.step = [](int) { g_settings.ach_popups = !g_settings.ach_popups, settings_save(); };
    p.rows.push_back(r);
    if (!in_game) {
        r = Row();
        r.name = "Game", r.help = "Whose achievements the list shows.";
        r.value = [] { return std::string(viewed ? "Super Mario Galaxy 2" : "Super Mario Galaxy"); };
        r.step = [](int) { viewed = !viewed; };
        p.rows.push_back(r);
    }

    // RetroAchievements
    RaStatus st;
    ra_status(&st);
    {
        Row h;
        h.name = "RetroAchievements", h.heading = true;
        p.rows.push_back(h);
    }
    const std::string ra_help = std::string("Your retroachievements.org account: what's earned here goes to it, to its set for the Wii game, in Casual mode. ") +
                                (st.msg[0] ? st.msg : "");
    if (st.state == RA_UNAVAILABLE) {
        r = Row();
        r.name = "Not available", r.help = st.msg;
        p.rows.push_back(r);
    } else if (st.logged_in) {
        r = Row();
        r.name = "Account";
        r.help = ra_help + (st.counted ? " " + std::to_string(st.on_account) + " of this game's are on your account" +
                                             (st.waiting ? ", " + std::to_string(st.waiting) + " still to send." : ".")
                                       : std::string());
        std::string v = std::string(st.user) + (st.points ? " (" + std::to_string(st.points) + " points)" : "");
        r.value = [v] { return v; };
        p.rows.push_back(r);
        p.rows.push_back([&] {
            Row o;
            o.name = "Log out", o.help = "Forgets the login here. What you earn meanwhile goes to the account the next time you log in.";
            o.choose = [] { ra_logout(); };
            return o;
        }());
    } else {
        Row ph;
        ph.name = "Log in from your phone";
        ph.help = "A QR code: your phone's camera opens a login page this computer serves on your network, so you type there. Only a login token is kept, never "
                  "your password." + (login_note.empty() ? std::string() : " " + login_note);
        ph.choose = [] { ra_phone_start(); };
        p.rows.push_back(ph);
        Row n;
        n.name = "Name", n.help = "Your RetroAchievements user name. OK, then type; Enter when done.";
        n.value = [] { return typing(&typed_name) ? typed_name + "_" : typed_name.empty() ? std::string("-") : typed_name; };
        n.choose = [] { type_into(&typed_name, 63); };
        p.rows.push_back(n);
        Row pw;
        pw.name = "Password", pw.help = "Sent to retroachievements.org once, for a login token; never kept.";
        pw.value = [] { return typing(&typed_password) ? dots(typed_password) + "_" : typed_password.empty() ? std::string("-") : dots(typed_password); };
        pw.choose = [] { type_into(&typed_password, 255); };
        p.rows.push_back(pw);
        Row go;
        go.name = st.state == RA_WORKING ? "Logging in..." : "Log in";
        go.help = (login_note.empty() ? ra_help : login_note) + " No account yet? Make one at retroachievements.org.";
        go.enabled = [] { return !typed_name.empty() && !typed_password.empty(); };
        go.choose = [] {
            type_into(nullptr);
            login_asked = ra_login(typed_name.c_str(), typed_password.c_str());
            std::fill(typed_password.begin(), typed_password.end(), '\0');
            typed_password.clear();
            login_note = "Logging in...";
        };
        p.rows.push_back(go);
        if (login_asked) {
            char why[300] = "";
            int o = ra_login_outcome(login_asked, why, sizeof why);
            if (o) login_note = o > 0 ? "Logged in." : why, login_asked = 0;
        }
    }
    p.over = phone_over;
    p.modal = [] {
        RaPhone ph;
        ra_phone_status(&ph);
        return ph.state == RA_PHONE_WAITING || ph.state == RA_PHONE_LOGGING_IN;
    };
    p.dismiss = [] { ra_phone_stop(); };
    {
        RaPhone ph;
        ra_phone_status(&ph);  // (keeps the code alive while the page is shown)
        if (ph.state == RA_PHONE_DONE && !g_settings.achievements) g_settings.achievements = true, settings_save();
    }

    // The list, by group
    int earned = 0, points = 0, all_points = 0;
    for (int i = 0; i < ach_count(g); i++) {
        all_points += ach_info(g, i)->points;
        if (ach_earned(g, i)) earned++, points += ach_info(g, i)->points;
    }
    {
        Row s;
        s.heading = true;
        s.name = std::to_string(earned) + " of " + std::to_string(ach_count(g)) + " earned, " + std::to_string(points) + " of " + std::to_string(all_points) +
                 " points" + (ach_file_error(g) ? " (the achievements file couldn't be read or written)" : "");
        p.rows.push_back(s);
    }
    for (int grp = 0; grp < ach_group_count(g); grp++) {
        Row h;
        h.heading = true, h.name = ach_group_name(g, grp);
        p.rows.push_back(h);
        for (int i = 0; i < ach_count(g); i++) {
            const AchInfo *a = ach_info(g, i);
            if (a->group != grp) continue;
            Row e;
            std::string title, desc;
            names(g, i, title, desc);
            const int64_t when = ach_earned(g, i);
            int have, need;
            const bool count = !when && ach_progress(g, i, &have, &need);
            e.id = a->id, e.name = title;
            e.help = desc + " " + std::to_string(a->points) + (a->points == 1 ? " point." : " points.") + (when ? " Earned " + when_text(when) + "." : "");
            std::string v = when ? std::string("Earned") : count ? std::to_string(have < need ? have : need) + " of " + std::to_string(need) : std::string("");
            e.value = [v] { return v; };
            p.rows.push_back(e);
        }
    }
    return p;
}

// ------------------------------------------------------------------ the popup: at the top, five seconds each
static int shown = -1;
static double shown_at;
static double clock_s(void) { return (double)SDL_GetTicksNS() / 1e9; }  // (ui::now only runs while the interface draws)
bool achievements_popup_wanted(void) {
    if (shown >= 0 && clock_s() - shown_at < 5.5) return true;
    int i = ach_next_popup();
    if (i < 0) return shown = -1, false;
    shown = i, shown_at = clock_s();
    return true;
}
void achievements_popup_draw(void) {
    if (shown < 0) return;
    const double t = clock_s() - shown_at;
    const float a = (float)fmin(1.0, fmin(t / 0.3, (5.5 - t) / 0.5));
    if (a <= 0) return;
    const int g = ach_game_now();
    std::string title, desc;
    names(g, shown, title, desc);
    const float w = fmaxf(560, text_width(NORMAL, 30, title) + 200), h = 108, x = (W - w) / 2, y = 34 - (1 - a) * 40;
    const ImU32 fill = IM_COL32(6, 22, 52, (int)(235 * a)), edge = IM_COL32(0, 214, 240, (int)(255 * a));
    dl->AddRectFilled(P(x, y), P(x + w, y + h), fill, h / 2 * S);
    dl->AddRect(P(x, y), P(x + w, y + h), edge, h / 2 * S, 0, 3 * S);
    star(x + 62, y + h / 2, 30, IM_COL32(255, 222, 70, (int)(255 * a)), IM_COL32(255, 255, 255, (int)(255 * a)), (float)t * 1.5f);
    text(SMALL, 22, x + 112, y + 32, IM_COL32(127, 230, 245, (int)(255 * a)), "Achievement earned", 0);
    text(NORMAL, 30, x + 112, y + 70, IM_COL32(255, 255, 255, (int)(255 * a)), title, 0);
}
