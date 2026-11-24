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
// g_ssp.c -- tastyspleen "SSP" additions, ported from the r1q2-ssp game.
//
// - spawn protection (tune_spawn_prot_*, tune_spawn_interrupt)
// - item spawn remapping (tune_spawn_*)
// - starting weapons/ammo/health/armor, weapon damage and allowed items
//   (weapon_have, weapon_initial, start_*, max_*, damage_*, allow_*)
// - noob quad (sv_noobquad) and handicaps (sv_handicap)
// - end of map high score summary
//
// See ssp_flags.h for which features are compiled in.

#include "g_local.h"

#ifdef SSP_SPAWN_PROTECT
cvar_t  *tune_spawn_prot_time;
cvar_t  *tune_spawn_attack_unprot;
cvar_t  *tune_spawn_interrupt;
#endif
#ifdef SSP_SPAWN_PROTECT_EXTREME_PREJUDICE
cvar_t  *tune_spawn_prot_ratio;
#endif
#ifdef SSP_TUNE_SPAWNS
static cvar_t   *tune_spawn_power_shield;
static cvar_t   *tune_spawn_quad;
static cvar_t   *tune_spawn_invulnerability;
static cvar_t   *tune_spawn_bfg;
static cvar_t   *tune_spawn_remap[9];
static cvar_t   *tune_spawn_multimap;
#endif

cvar_t  *weapon_have;
static cvar_t   *weapon_initial;

static cvar_t   *start_shells;
static cvar_t   *start_bullets;
static cvar_t   *start_grenades;
static cvar_t   *start_rockets;
static cvar_t   *start_cells;
static cvar_t   *start_slugs;

static cvar_t   *max_shells;
static cvar_t   *max_bullets;
static cvar_t   *max_grenades;
static cvar_t   *max_rockets;
static cvar_t   *max_cells;
static cvar_t   *max_slugs;

static cvar_t   *start_health;
static cvar_t   *max_health;

static cvar_t   *start_armor;
static cvar_t   *start_armortype;

cvar_t  *damage_blaster;
cvar_t  *damage_shotgun;
cvar_t  *damage_supershotgun;
cvar_t  *damage_machinegun;
cvar_t  *damage_chaingun;
cvar_t  *damage_grenade;
cvar_t  *damage_grenadelauncher;
cvar_t  *damage_rocketlauncher;
cvar_t  *damage_hyperblaster;
cvar_t  *damage_railgun;
cvar_t  *damage_bfg;

cvar_t  *death_drop;
cvar_t  *allow_drop;

cvar_t  *sv_noobquad;
cvar_t  *sv_handicap;

// allow_* cvars, each removing one item classname from maps when 0
static struct {
    const char  *cvar;
    const char  *classname;
    cvar_t      *var;
} allow_items[] = {
    { "allow_shotgun",          "weapon_shotgun" },
    { "allow_supershotgun",     "weapon_supershotgun" },
    { "allow_machinegun",       "weapon_machinegun" },
    { "allow_chaingun",         "weapon_chaingun" },
    { "allow_grenadelauncher",  "weapon_grenadelauncher" },
    { "allow_rocketlauncher",   "weapon_rocketlauncher" },
    { "allow_hyperblaster",     "weapon_hyperblaster" },
    { "allow_railgun",          "weapon_railgun" },
    { "allow_bfg",              "weapon_bfg" },
    { "allow_shells",           "ammo_shells" },
    { "allow_bullets",          "ammo_bullets" },
    { "allow_grenades",         "ammo_grenades" },
    { "allow_rockets",          "ammo_rockets" },
    { "allow_cells",            "ammo_cells" },
    { "allow_slugs",            "ammo_slugs" },
    { "allow_powerscreen",      "item_power_screen" },
    { "allow_powershield",      "item_power_shield" },
    { "allow_quad",             "item_quad" },
    { "allow_invul",            "item_invulnerability" },
    { "allow_pack",             "item_pack" },
    { "allow_jacketarmor",      "item_armor_jacket" },
    { "allow_combatarmor",      "item_armor_combat" },
    { "allow_bodyarmor",        "item_armor_body" },
    { "allow_megahealth",       "item_health_mega" },
};

void SSP_InitCvars(void)
{
    int i;

#ifdef SSP_SPAWN_PROTECT
    tune_spawn_prot_time = gi.cvar("tune_spawn_prot_time", "2.0", 0);
    tune_spawn_attack_unprot = gi.cvar("tune_spawn_attack_unprot", "1", 0);
    tune_spawn_interrupt = gi.cvar("tune_spawn_interrupt", "2", 0);
#endif
#ifdef SSP_SPAWN_PROTECT_EXTREME_PREJUDICE
    tune_spawn_prot_ratio = gi.cvar("tune_spawn_prot_ratio", "0.75", 0);
#endif
#ifdef SSP_TUNE_SPAWNS
    tune_spawn_power_shield = gi.cvar("tune_spawn_power_shield", "item_power_shield", 0);
    tune_spawn_quad = gi.cvar("tune_spawn_quad", "item_quad", 0);
    tune_spawn_invulnerability = gi.cvar("tune_spawn_invulnerability", "item_invulnerability", 0);
    tune_spawn_bfg = gi.cvar("tune_spawn_bfg", "weapon_bfg", 0);
    for (i = 0; i < q_countof(tune_spawn_remap); i++)
        tune_spawn_remap[i] = gi.cvar(va("tune_spawn_remap%d", i + 1), "null", 0);
    tune_spawn_multimap = gi.cvar("tune_spawn_multimap", "null", 0);
#endif

    weapon_initial = gi.cvar("weapon_initial", "1", 0);
    weapon_have = gi.cvar("weapon_have", "1", 0);

    start_shells = gi.cvar("start_shells", "0", 0);
    start_bullets = gi.cvar("start_bullets", "0", 0);
    start_grenades = gi.cvar("start_grenades", "0", 0);
    start_rockets = gi.cvar("start_rockets", "0", 0);
    start_cells = gi.cvar("start_cells", "0", 0);
    start_slugs = gi.cvar("start_slugs", "0", 0);

    max_shells = gi.cvar("max_shells", "100", 0);
    max_bullets = gi.cvar("max_bullets", "200", 0);
    max_grenades = gi.cvar("max_grenades", "50", 0);
    max_rockets = gi.cvar("max_rockets", "50", 0);
    max_cells = gi.cvar("max_cells", "200", 0);
    max_slugs = gi.cvar("max_slugs", "50", 0);

    start_health = gi.cvar("start_health", "100", 0);
    max_health = gi.cvar("max_health", "100", 0);

    start_armor = gi.cvar("start_armor", "0", 0);
    start_armortype = gi.cvar("start_armortype", "0", 0);

    damage_blaster = gi.cvar("damage_blaster", "15", 0);
    damage_shotgun = gi.cvar("damage_shotgun", "4", 0);
    damage_supershotgun = gi.cvar("damage_supershotgun", "6", 0);
    damage_machinegun = gi.cvar("damage_machinegun", "8", 0);
    damage_chaingun = gi.cvar("damage_chaingun", "6", 0);
    damage_grenade = gi.cvar("damage_grenade", "125", 0);
    damage_grenadelauncher = gi.cvar("damage_grenadelauncher", "120", 0);
    damage_rocketlauncher = gi.cvar("damage_rocketlauncher", "100", 0);
    damage_hyperblaster = gi.cvar("damage_hyperblaster", "15", 0);
    damage_railgun = gi.cvar("damage_railgun", "100", 0);
    damage_bfg = gi.cvar("damage_bfg", "200", 0);

    for (i = 0; i < q_countof(allow_items); i++)
        allow_items[i].var = gi.cvar(allow_items[i].cvar, "1", 0);

    death_drop = gi.cvar("death_drop", "1", 0);
    allow_drop = gi.cvar("allow_drop", "1", 0);

    sv_noobquad = gi.cvar("sv_noobquad", "0", CVAR_SERVERINFO);
    sv_handicap = gi.cvar("sv_handicap", "0", CVAR_SERVERINFO);
}

/*
=======================================================================

STARTING INVENTORY AND ALLOWED ITEMS

=======================================================================
*/

static const struct {
    int         flag;
    const char  *name;
} start_weapons[] = {
    { SSP_FLAG_SHOTGUN,         "shotgun" },
    { SSP_FLAG_SUPERSHOTGUN,    "super shotgun" },
    { SSP_FLAG_MACHINEGUN,      "machinegun" },
    { SSP_FLAG_CHAINGUN,        "chaingun" },
    { SSP_FLAG_GRENADELAUNCHER, "grenade launcher" },
    { SSP_FLAG_ROCKETLAUNCHER,  "rocket launcher" },
    { SSP_FLAG_HYPERBLASTER,    "hyperblaster" },
    { SSP_FLAG_RAILGUN,         "railgun" },
    { SSP_FLAG_BFG,             "bfg10k" },
};

// Fills in a freshly cleared client->pers from the weapon_have,
// weapon_initial, start_* and max_* cvars.
void SSP_InitClientPersistant(gclient_t *client)
{
    int             have = (int)weapon_have->value;
    int             initial = (int)weapon_initial->value;
    const gitem_t   *item;
    int             i;

    // weapons
    item = FindItem("blaster");
    client->pers.weapon = item;
    if (have & SSP_FLAG_BLASTER)
        client->pers.inventory[ITEM_INDEX(item)] = 1;

    for (i = 0; i < q_countof(start_weapons); i++) {
        if (!(have & start_weapons[i].flag))
            continue;
        item = FindItem(start_weapons[i].name);
        client->pers.inventory[ITEM_INDEX(item)] = 1;
        if (initial & start_weapons[i].flag)
            client->pers.weapon = item;
    }

    // hand grenades are ammo, start_grenades gives them
    if ((have & SSP_FLAG_GRENADES) && (initial & SSP_FLAG_GRENADES))
        client->pers.weapon = FindItem("grenades");

    client->pers.selected_item = ITEM_INDEX(client->pers.weapon);

    // ammo
    client->pers.inventory[ITEM_INDEX(FindItem("shells"))] = (int)start_shells->value;
    client->pers.inventory[ITEM_INDEX(FindItem("bullets"))] = (int)start_bullets->value;
    client->pers.inventory[ITEM_INDEX(FindItem("grenades"))] = (int)start_grenades->value;
    client->pers.inventory[ITEM_INDEX(FindItem("rockets"))] = (int)start_rockets->value;
    client->pers.inventory[ITEM_INDEX(FindItem("cells"))] = (int)start_cells->value;
    client->pers.inventory[ITEM_INDEX(FindItem("slugs"))] = (int)start_slugs->value;

    client->pers.health         = (int)start_health->value;
    client->pers.max_health     = (int)max_health->value;

    client->pers.max_bullets    = (int)max_bullets->value;
    client->pers.max_shells     = (int)max_shells->value;
    client->pers.max_rockets    = (int)max_rockets->value;
    client->pers.max_grenades   = (int)max_grenades->value;
    client->pers.max_cells      = (int)max_cells->value;
    client->pers.max_slugs      = (int)max_slugs->value;

    // armor
    switch ((int)start_armortype->value) {
    case 1:
        item = FindItem("combat armor");
        break;
    case 2:
        item = FindItem("body armor");
        break;
    default:
        item = FindItem("jacket armor");
        break;
    }
    client->pers.inventory[ITEM_INDEX(item)] = (int)start_armor->value;
}

// Returns false if an allow_* cvar removes this item from deathmatch maps.
bool SSP_ItemAllowed(const char *classname)
{
    int i;

    for (i = 0; i < q_countof(allow_items); i++) {
        if (!strcmp(classname, allow_items[i].classname))
            return (int)allow_items[i].var->value != 0;
    }
    return true;
}

/*
=======================================================================

SPAWN PROTECTION

Yellow temporary invincibility on spawn. It uses the regular
invulnerability timer, so it can stack with a real pent.

=======================================================================
*/

#ifdef SSP_SPAWN_PROTECT

static int SpawnProtectFrames(void)
{
    return tune_spawn_prot_time->value * BASE_FRAMERATE;
}

void SSP_BestowSpawnProtection(edict_t *ent)
{
    gclient_t *client = ent->client;

    if (!client)
        return;

    if (client->invincible_framenum > level.framenum)
        client->invincible_framenum += SpawnProtectFrames();
    else
        client->invincible_framenum = level.framenum + SpawnProtectFrames();
}

// Called when a protected player fires. Takes back the protection time
// (leaving any real pent time) if tune_spawn_attack_unprot is set.
void SSP_CancelSpawnProtection(edict_t *ent)
{
    if (!tune_spawn_attack_unprot->value)
        return;
    if (!ent->client)
        return;

    if (SSP_IsSpawnProtected(ent))
        ent->client->invincible_framenum -= SpawnProtectFrames();
}

static bool IsSpawnProtectedFor(edict_t *ent, int frames)
{
    if (!ent->client)
        return false;
    if (frames <= 0)
        return false;

    return ent->client->invincible_framenum > level.framenum &&
           ent->client->respawn_framenum + frames > level.framenum;
}

bool SSP_IsSpawnProtected(edict_t *ent)
{
    return IsSpawnProtectedFor(ent, SpawnProtectFrames());
}

#endif

#ifdef SSP_SPAWN_PROTECT_EXTREME_PREJUDICE

// True during the first tune_spawn_prot_ratio of the protection time, when
// railing the player kills the attacker instead.
bool SSP_IsExtremeSpawnProtected(edict_t *ent)
{
    return IsSpawnProtectedFor(ent, SpawnProtectFrames() * tune_spawn_prot_ratio->value);
}

#endif

/*
=======================================================================

SPAWN REMAPPING

Lets map items be replaced or removed when a map loads:

  tune_spawn_power_shield/quad/invulnerability/bfg   "classname" or "null"
  tune_spawn_remap1..9      "from,to"
  tune_spawn_multimap       "from=to,from=to,..."

Remapping to "null" removes the item.

=======================================================================
*/

#ifdef SSP_TUNE_SPAWNS

#define MAX_REMAP_STRING    2048

// The returned string points into this buffer. ED_ParseField copies it
// straight away with ED_NewString.
static char remap_buf[MAX_REMAP_STRING + 1];

static bool RemapDisabled(const char *s)
{
    return !Q_stricmp(s, "null") || !Q_stricmp(s, "none") || strlen(s) > MAX_REMAP_STRING;
}

// "from,to" (spaces, commas or '=' between the two names are skipped)
static const char *RemapSpawn(const char *classname, const char *remap)
{
    char *to;

    if (RemapDisabled(remap))
        return NULL;

    Q_strlcpy(remap_buf, remap, sizeof(remap_buf));
    to = strchr(remap_buf, ',');
    if (!to)
        return NULL;
    *to++ = 0;
    while (*to == ' ' || *to == ',' || *to == '=')
        to++;

    if (Q_stricmp(classname, remap_buf))
        return NULL;
    return to;
}

// "weapon_foo=weapon_bar,item_baz=item_quz,..."
static const char *MultimapSpawn(const char *classname, const char *multimap)
{
    char *from, *to, *end;

    if (RemapDisabled(multimap))
        return NULL;

    Q_strlcpy(remap_buf, multimap, sizeof(remap_buf));
    for (from = remap_buf; from; from = end) {
        to = strchr(from, '=');
        if (!to)
            return NULL;  // malformed remap expression, just bail
        *to++ = 0;

        end = strchr(to, ',');
        if (end)
            *end++ = 0;

        if (!Q_stricmp(classname, from))
            return to;
    }

    return NULL;
}

const char *SSP_TuneSpawn(const char *classname)
{
    const char  *remapped;
    int         i;

    remapped = MultimapSpawn(classname, tune_spawn_multimap->string);
    if (remapped)
        return remapped;

    // retained for backward compatibility
    for (i = 0; i < q_countof(tune_spawn_remap); i++) {
        remapped = RemapSpawn(classname, tune_spawn_remap[i]->string);
        if (remapped)
            return remapped;
    }

    if (!Q_stricmp(classname, "item_power_shield"))
        return tune_spawn_power_shield->string;
    if (!Q_stricmp(classname, "item_quad"))
        return tune_spawn_quad->string;
    if (!Q_stricmp(classname, "item_invulnerability"))
        return tune_spawn_invulnerability->string;
    if (!Q_stricmp(classname, "weapon_bfg"))
        return tune_spawn_bfg->string;

    return classname;
}

#endif

/*
=======================================================================

NOOB QUAD (sv_noobquad)

The leading player can't pick up the quad, and drops it if they
become the leader while holding it.

=======================================================================
*/

static void PrintNoobQuadDenyMessage(edict_t *ent)
{
    if (level.framenum > ent->client->resp.noobquad_msg_framenum) {
        gi.cprintf(ent, PRINT_HIGH, "Silly %s, quad is for noobs!\n", ent->client->pers.netname);
        ent->client->resp.noobquad_msg_framenum = level.framenum + 3 * BASE_FRAMERATE;
    }
}

// Flags whoever has the top score as the game leader. Nobody is the leader
// until the top score is above 1.
static void CheckWinner(void)
{
    gclient_t   *cl;
    int         i, best = 0;

    for (i = 0; i < game.maxclients; i++) {
        cl = &game.clients[i];
        cl->resp.gameLeader = false;
        if (!cl->pers.connected || cl->resp.spectator)
            continue;
        if (cl->resp.score > best)
            best = cl->resp.score;
    }

    if (best <= 1)
        return;

    for (i = 0; i < game.maxclients; i++) {
        cl = &game.clients[i];
        if (!cl->pers.connected || cl->resp.spectator)
            continue;
        if (cl->resp.score >= best)
            cl->resp.gameLeader = true;
    }
}

static void NoobQuadDrop(edict_t *ent)
{
    edict_t *drop;

    if (!ent->client->resp.gameLeader)
        return;
    if (ent->client->quad_framenum <= level.framenum)
        return;

    drop = Drop_Item(ent, FindItemByClassname("item_quad"));
    drop->spawnflags |= DROPPED_PLAYER_ITEM;
    drop->touch = Touch_Item;
    drop->nextthink = ent->client->quad_framenum;
    drop->think = G_FreeEdict;

    ent->client->quad_framenum = 0;

    gi.sound(ent, CHAN_BODY, gi.soundindex("world/fuseout.wav"), 1, ATTN_NORM, 0);
    PrintNoobQuadDenyMessage(ent);
}

// Called from ClientObituary after a score changes.
void SSP_ScoreChanged(edict_t *quad_holder)
{
    if (!sv_noobquad->value)
        return;

    CheckWinner();
    if (quad_holder && quad_holder->client)
        NoobQuadDrop(quad_holder);
}

bool SSP_CanPickupQuad(edict_t *item_ent, edict_t *other)
{
    if (!sv_noobquad->value)
        return true;
    if (strcmp(item_ent->classname, "item_quad"))
        return true;
    if (!other->client->resp.gameLeader)
        return true;

    gi.sound(other, CHAN_BODY, gi.soundindex("misc/talk1.wav"), 1, ATTN_STATIC, 0);
    PrintNoobQuadDenyMessage(other);
    return false;
}

/*
=======================================================================

HANDICAP (sv_handicap)

A player with handicap N (25-100) does N% damage to players with a
higher handicap value than their own.

=======================================================================
*/

// environmental and other non-weapon deaths aren't affected by handicaps
static bool HandicapApplies(int mod)
{
    switch (mod) {
    case MOD_UNKNOWN:
    case MOD_WATER:
    case MOD_SLIME:
    case MOD_LAVA:
    case MOD_CRUSH:
    case MOD_TELEFRAG:
    case MOD_FALLING:
    case MOD_SUICIDE:
    case MOD_EXPLOSIVE:
    case MOD_BARREL:
    case MOD_BOMB:
    case MOD_EXIT:
    case MOD_SPLASH:
    case MOD_TARGET_LASER:
    case MOD_TRIGGER_HURT:
    case MOD_HIT:
    case MOD_TARGET_BLASTER:
#ifdef SSP_SPAWN_PROTECT_EXTREME_PREJUDICE
    case MOD_FAILED_SPAWN_CAMP:
#endif
        return false;
    default:
        return true;
    }
}

static int GetHandicap(gclient_t *cl)
{
    // never allow values of 0
    if (cl->resp.handicap == 0)
        cl->resp.handicap = 100;
    return cl->resp.handicap;
}

int SSP_HandicapDamage(edict_t *targ, edict_t *attacker, int damage, int mod)
{
    int ahandicap, thandicap;

    if (!sv_handicap->value || damage <= 0)
        return damage;
    if (!HandicapApplies(mod))
        return damage;
    if (!attacker->client || !targ->client)
        return damage;

    ahandicap = GetHandicap(attacker->client);
    thandicap = GetHandicap(targ->client);

    if (ahandicap != 100 && thandicap > ahandicap) {
        damage = damage * (ahandicap / 100.0f);
        if (damage == 0)
            damage = 1;
    }

    return damage;
}

// %%quadz - bonus sounds for difficult handicapped attacker
void SSP_HandicapKillSound(edict_t *self, edict_t *attacker)
{
    int         hc = attacker->client->resp.handicap;
    const char  *snd;

    if (hc <= 0 || hc > 50)
        return;

    snd = (Q_rand() & 1) ? "chick/chkidle1.wav" : "chick/chkidle2.wav";
    gi.sound(self, CHAN_ITEM, gi.soundindex(snd), 1, ATTN_STATIC, 0);
    gi.sound(attacker, CHAN_ITEM, gi.soundindex(snd), 1, ATTN_STATIC, 0);
}

static void ShowAllHandicaps(edict_t *ent)
{
    gclient_t   *cl;
    bool        found = false;
    int         i;

    gi.cprintf(ent, PRINT_HIGH, "Current Handicaps:\n");

    for (i = 0; i < game.maxclients; i++) {
        cl = &game.clients[i];
        if (!cl->pers.connected || cl->resp.spectator)
            continue;
        if (cl->resp.handicap > 0 && cl->resp.handicap < 100) {
            found = true;
            gi.cprintf(ent, PRINT_HIGH, "client %-2d: handicap %2d - %s\n",
                       i, cl->resp.handicap, cl->pers.netname);
        }
    }

    if (!found)
        gi.cprintf(ent, PRINT_HIGH, "(no players currently handicapped)\n");
}

// "handicap" lists handicaps, "handicap <25-100>" sets yours
void Cmd_Handicap_f(edict_t *ent)
{
    int old, value;

    if (!sv_handicap->value) {
        gi.cprintf(ent, PRINT_HIGH, "Handicap setting is currently disabled. Run server with sv_handicap 1\n");
        return;
    }

    old = GetHandicap(ent->client);

    if (gi.argc() < 2) {
        ShowAllHandicaps(ent);
        return;
    }

    // non-numeric values keep the current handicap
    value = atoi(gi.argv(1));
    if (value == 0)
        value = old;
    value = Q_clip(value, 25, 100);

    gi.bprintf(PRINT_MEDIUM, "%s sets handicap %d  (was %d)\n",
               ent->client->pers.netname, value, old);
    ent->client->resp.handicap = value;
    if (value < 100)
        ent->client->resp.used_handicap = true;    // no high score this map
}

/*
=======================================================================

HIGH SCORE SUMMARY

At the end of a map, prints the top scoring players' frags per hour,
minutes played and frags to everyone's console. (by Chattanoo)

=======================================================================
*/

#ifdef SSP_DUMP_HIGHSCORES_TO_CLIENT_CONSOLES

#define MAX_PLAYERS_TO_SHOW 5
#define FRAMES_PER_MIN      (60 * BASE_FRAMERATE)
#define FRAMES_PER_HOUR     (60 * FRAMES_PER_MIN)

static float FragsPerHour(gclient_t *cl)
{
    int frames = level.framenum - cl->resp.enterframe;

    if (frames <= 0)
        return 0;
    return (float)FRAMES_PER_HOUR * cl->resp.score / frames;
}

void SSP_DumpHighScoreSummary(void)
{
    int         sorted[MAX_CLIENTS];
    float       sorted_fph[MAX_CLIENTS];
    int         i, j, k, total = 0;
    float       fph;
    gclient_t   *cl;

    // sort the clients by frags per hour
    for (i = 0; i < game.maxclients; i++) {
        if (!g_edicts[1 + i].inuse || game.clients[i].resp.spectator)
            continue;

        fph = FragsPerHour(&game.clients[i]);
        for (j = 0; j < total; j++) {
            if (fph > sorted_fph[j])
                break;
        }
        for (k = total; k > j; k--) {
            sorted[k] = sorted[k - 1];
            sorted_fph[k] = sorted_fph[k - 1];
        }
        sorted[j] = i;
        sorted_fph[j] = fph;
        total++;
    }

    if (total > MAX_PLAYERS_TO_SHOW)
        total = MAX_PLAYERS_TO_SHOW;

    for (i = 0; i < total; i++) {
        if (i == 0)
            gi.bprintf(PRINT_MEDIUM, "-------------name---fph---minutes---frags---\n");

        cl = &game.clients[sorted[i]];
        gi.bprintf(PRINT_MEDIUM, "  %15s %5.0f    %6.2f    %4d\n",
                   cl->pers.netname, sorted_fph[i],
                   (float)(level.framenum - cl->resp.enterframe) / FRAMES_PER_MIN,
                   cl->resp.score);
    }
}

#endif
