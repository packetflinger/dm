/*
Copyright (C) 1997-2001 Id Software, Inc.

This program is free software; you can redistribute it and/or modify
it under the terms of the GNU General Public License as published by
the Free Software Foundation; either version 2 of the License, or
(at your option) any later version.

This program is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
GNU General Public License for more details.

You should have received a copy of the GNU General Public License along
with this program; if not, write to the Free Software Foundation, Inc.,
51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
*/
// g_highscore.c -- per map "fastest to the fraglimit" high scores
//
// Each map keeps its list in <basedir>/<game>/<highscores_dir>/<map>.txt,
// one entry per line, fastest first:
//
//   <unix time> <minutes>:<seconds>.<milliseconds> <fph> <player name>
//
// e.g. "1764000000 4:12.300 713 Player". The list is loaded when a map
// spawns and written when a player wins it by reaching the fraglimit.

#include "g_local.h"

#define MAX_HIGHSCORES          100
#define HS_SCOREBOARD_FRAMES    (5 * BASE_FRAMERATE)    // normal scoreboard first
#define HS_DISPLAY_FRAMES       (5 * BASE_FRAMERATE)    // then the high scores
#define HS_LAYOUT_SIZE          1024                    // client layout buffer
#define HS_ROW_FORMAT           "%2s %-15s %9s %4s %s"  // rank, name, time, fph, date

typedef struct {
    int64_t     timestamp;
    int         msec;           // time taken to reach the fraglimit
    int         fph;
    char        name[16];
} highscore_t;

static cvar_t   *highscores_enable;
static cvar_t   *highscores_dir;
static cvar_t   *highscores_max;

static struct {
    char        mapname[MAX_QPATH];
    highscore_t entries[MAX_HIGHSCORES];
    int         count;
    int         new_index;      // entry added this map, or -1
    bool        shown;          // intermission switched to the high scores
} hs;

void HighScores_InitCvars(void)
{
    highscores_enable = gi.cvar("highscores_enable", "1", 0);
    highscores_dir = gi.cvar("highscores_dir", "highscores", 0);
    highscores_max = gi.cvar("highscores_max", "10", 0);
}

static bool HighScores_Enabled(void)
{
    return deathmatch->value && highscores_enable->value;
}

static int HighScores_Max(void)
{
    return Q_clip(highscores_max->value, 1, MAX_HIGHSCORES);
}

// <game>/<highscores_dir>, with a trailing <file> if given
static bool HighScores_Path(char *buf, size_t size, const char *file)
{
    cvar_t      *gamedir = gi.cvar("game", "", 0);
    const char  *mod = *gamedir->string ? gamedir->string : GAMEVERSION;
    size_t      len;

    if (file) {
        len = Q_snprintf(buf, size, "%s/%s/%s", mod, highscores_dir->string, file);
    } else {
        len = Q_snprintf(buf, size, "%s/%s", mod, highscores_dir->string);
    }

    if (len >= size) {
        gi.dprintf("High score path too long\n");
        return false;
    }
    return true;
}

// <map>.txt, with anything that isn't safe in a file name replaced
static void HighScores_FileName(char *buf, size_t size)
{
    char    *p;

    Q_snprintf(buf, size, "%s.txt", hs.mapname);
    for (p = buf; *p; p++) {
        if (!Q_isalnum(*p) && *p != '_' && *p != '-' && *p != '.') {
            *p = '_';
        }
    }
}

static void HighScores_FormatTime(char *buf, size_t size, int msec)
{
    Q_snprintf(buf, size, "%d:%02d.%03d", msec / 60000, (msec / 1000) % 60, msec % 1000);
}

/*
=================
HighScores_Load

Reads the list for a map. Lines that don't parse are skipped.
=================
*/
void HighScores_Load(const char *mapname)
{
    char        path[MAX_OSPATH], file[MAX_QPATH + 8], line[256];
    highscore_t *e;
    long long   timestamp;
    int         min, sec, msec, fph, ofs, max;
    char        *name;
    FILE        *f;

    memset(&hs, 0, sizeof(hs));
    hs.new_index = -1;
    Q_strlcpy(hs.mapname, mapname, sizeof(hs.mapname));

    if (!HighScores_Enabled()) {
        return;
    }

    HighScores_FileName(file, sizeof(file));
    if (!HighScores_Path(path, sizeof(path), file)) {
        return;
    }

    f = fopen(path, "r");
    if (!f) {
        return;     // no high scores for this map yet
    }

    max = HighScores_Max();
    while (hs.count < max && fgets(line, sizeof(line), f)) {
        ofs = 0;
        if (sscanf(line, "%lld %d:%d.%d %d %n", &timestamp, &min, &sec, &msec, &fph, &ofs) < 5 || !ofs) {
            continue;
        }
        if (min < 0 || sec < 0 || sec > 59 || msec < 0 || msec > 999) {
            continue;
        }

        name = line + ofs;
        name[strcspn(name, "\r\n")] = 0;
        if (!*name) {
            continue;
        }

        e = &hs.entries[hs.count++];
        e->timestamp = timestamp;
        e->msec = (min * 60 + sec) * 1000 + msec;
        e->fph = fph;
        Q_strlcpy(e->name, name, sizeof(e->name));
    }
    fclose(f);

    gi.dprintf("Loaded %d high score%s from %s\n", hs.count, hs.count == 1 ? "" : "s", path);
}

static void HighScores_Save(void)
{
    char        path[MAX_OSPATH], file[MAX_QPATH + 8], timestr[32];
    highscore_t *e;
    FILE        *f;
    int         i;

    // create the directory if needed, failure shows up in fopen
    if (!HighScores_Path(path, sizeof(path), NULL)) {
        return;
    }
    os_mkdir(path);

    HighScores_FileName(file, sizeof(file));
    if (!HighScores_Path(path, sizeof(path), file)) {
        return;
    }

    f = fopen(path, "w");
    if (!f) {
        gi.dprintf("Couldn't write high scores to %s\n", path);
        return;
    }

    for (i = 0, e = hs.entries; i < hs.count; i++, e++) {
        HighScores_FormatTime(timestr, sizeof(timestr), e->msec);
        fprintf(f, "%lld %s %d %s\n", (long long)e->timestamp, timestr, e->fph, e->name);
    }
    fclose(f);
}

/*
=================
HighScores_FindWinner

The player who reached the fraglimit, if they're eligible for a high score:
they must be alone in first place, have played without a handicap, and
(with sv_noobquad on) never have used a quad.
=================
*/
static gclient_t *HighScores_FindWinner(void)
{
    gclient_t   *cl, *best = NULL;
    bool        tied = false;
    int         i;

    if (fraglimit->value <= 0) {
        return NULL;
    }

    for (i = 0; i < game.maxclients; i++) {
        cl = &game.clients[i];
        if (!g_edicts[i + 1].inuse || cl->resp.spectator) {
            continue;
        }
        if (!best || cl->resp.score > best->resp.score) {
            best = cl;
            tied = false;
        } else if (cl->resp.score == best->resp.score) {
            tied = true;
        }
    }

    if (!best || tied || best->resp.score < fraglimit->value) {
        return NULL;
    }

    if (best->resp.used_handicap || (best->resp.handicap > 0 && best->resp.handicap < 100)) {
        gi.bprintf(PRINT_HIGH, "%s used a handicap and can't set a high score.\n", best->pers.netname);
        return NULL;
    }
    if (sv_noobquad->value && best->resp.used_quad) {
        gi.bprintf(PRINT_HIGH, "%s used the quad and can't set a high score.\n", best->pers.netname);
        return NULL;
    }

    return best;
}

/*
=================
HighScores_BeginIntermission

Called when the intermission starts. Adds the winner to the list if they
were fast enough and writes it out.
=================
*/
void HighScores_BeginIntermission(void)
{
    gclient_t   *winner;
    highscore_t entry;
    char        timestr[32];
    int         i, max, msec;

    hs.new_index = -1;
    hs.shown = false;

    if (!HighScores_Enabled()) {
        return;
    }

    winner = HighScores_FindWinner();
    if (!winner) {
        return;
    }

    msec = (level.intermission_framenum - winner->resp.enterframe) * BASE_FRAMETIME;
    if (msec <= 0) {
        return;
    }

    max = HighScores_Max();
    if (hs.count > max) {
        hs.count = max;     // highscores_max was lowered since the map loaded
    }

    // find where it goes, after any entry with the same time
    for (i = 0; i < hs.count; i++) {
        if (msec < hs.entries[i].msec) {
            break;
        }
    }
    if (i >= max) {
        return;     // not fast enough
    }

    entry.timestamp = time(NULL);
    entry.msec = msec;
    entry.fph = (int)(winner->resp.score * 3600000.0 / msec);
    Q_strlcpy(entry.name, winner->pers.netname, sizeof(entry.name));

    if (hs.count < max) {
        hs.count++;
    }
    memmove(&hs.entries[i + 1], &hs.entries[i], (hs.count - 1 - i) * sizeof(hs.entries[0]));
    hs.entries[i] = entry;
    hs.new_index = i;

    HighScores_Save();

    HighScores_FormatTime(timestr, sizeof(timestr), msec);
    gi.bprintf(PRINT_HIGH, "%s set high score #%d on %s with a time of %s (%d fph)!\n",
               entry.name, i + 1, hs.mapname, timestr, entry.fph);
}

/*
=================
HighScores_SendLayout

Shows the list as a layout. The new entry, if highlighted, is drawn in the
alternate color.
=================
*/
static void HighScores_SendLayout(edict_t *ent, bool highlight, bool reliable)
{
    char        string[HS_LAYOUT_SIZE], entry[128], line[64], timestr[32], date[16], name[16];
    highscore_t *e;
    struct tm   *tm;
    time_t      t;
    size_t      len, j;
    int         i, y;

    Q_snprintf(line, sizeof(line), HS_ROW_FORMAT, "#", "Name", "Time", "FPH", "Date");
    len = Q_snprintf(string, sizeof(string),
                     "xv -16 yv 24 string2 \"High Scores: %s\" yv 40 string2 \"%s\" ",
                     hs.mapname, line);

    if (!hs.count) {
        len += Q_snprintf(string + len, sizeof(string) - len, "yv 56 string \"No high scores yet\" ");
    }

    for (i = 0, e = hs.entries, y = 56; i < hs.count; i++, e++, y += 8) {
        // quotes would end the layout string early
        Q_strlcpy(name, e->name, sizeof(name));
        for (j = 0; name[j]; j++) {
            if (name[j] == '"')
                name[j] = '\'';
        }

        t = (time_t)e->timestamp;
        tm = localtime(&t);
        if (!tm || !strftime(date, sizeof(date), "%Y-%m-%d", tm)) {
            strcpy(date, "?");
        }
        HighScores_FormatTime(timestr, sizeof(timestr), e->msec);
        Q_snprintf(line, sizeof(line), HS_ROW_FORMAT, va("%d", i + 1), name, timestr, va("%d", e->fph), date);
        Q_snprintf(entry, sizeof(entry), "yv %d %s \"%s\" ", y,
                   (highlight && i == hs.new_index) ? "string2" : "string", line);

        if (len + strlen(entry) >= sizeof(string)) {
            break;      // the rest won't fit in the layout
        }
        strcpy(string + len, entry);
        len += strlen(entry);
    }

    gi.WriteByte(svc_layout);
    gi.WriteString(string);
    gi.unicast(ent, reliable);
}

/*
=================
HighScores_IntermissionActive

True while the intermission is being run by the high scores, which moves
on to the next map by itself (so buttons don't end it early).
=================
*/
bool HighScores_IntermissionActive(void)
{
    return level.intermission_framenum && HighScores_Enabled();
}

/*
=================
HighScores_RunFrame

Runs the intermission: scoreboard, then the high scores, then the next map.
=================
*/
void HighScores_RunFrame(void)
{
    edict_t *ent;
    int     i, elapsed;
    bool    first;

    if (!HighScores_IntermissionActive() || level.exitintermission) {
        return;
    }

    elapsed = level.framenum - level.intermission_framenum;
    if (elapsed < HS_SCOREBOARD_FRAMES) {
        return;
    }

    if (elapsed >= HS_SCOREBOARD_FRAMES + HS_DISPLAY_FRAMES) {
        level.exitintermission = true;
        return;
    }

    // switch everyone over, then refresh every second for anyone who connects
    first = !hs.shown;
    if (!first && (elapsed % BASE_FRAMERATE)) {
        return;
    }
    hs.shown = true;

    for (i = 0; i < game.maxclients; i++) {
        ent = g_edicts + 1 + i;
        if (ent->inuse) {
            HighScores_SendLayout(ent, true, first);
        }
    }
}

/*
=================
Cmd_HighScores_f

Toggles the high score list for this map on the player's screen.
=================
*/
void Cmd_HighScores_f(edict_t *ent)
{
    gclient_t *cl = ent->client;

    if (!HighScores_Enabled()) {
        gi.cprintf(ent, PRINT_HIGH, "High scores are disabled.\n");
        return;
    }
    if (level.intermission_framenum) {
        return;     // the intermission shows them itself
    }

    if (cl->showhighscores) {
        cl->showhighscores = false;
        return;
    }

    cl->showscores = false;
    cl->showhelp = false;
    cl->showinventory = false;
    cl->showhighscores = true;
    HighScores_SendLayout(ent, false, true);
}
