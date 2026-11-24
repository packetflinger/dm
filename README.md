# dm
The mod used on the tastyspleen dm server

## High scores

Each map keeps a list of the fastest times anyone has taken to reach the
fraglimit. It's only active in deathmatch.

### Cvars

| Cvar                | Default      | Meaning |
|---------------------|--------------|---------|
| `highscores_enable` | `1`          | Record and show high scores. `0` turns the feature off and restores the normal intermission. |
| `highscores_dir`    | `highscores` | Directory inside the mod folder where the lists are kept. |
| `highscores_max`    | `10`         | Number of entries kept per map (1-100). |

The list for a map is read from `<quake2>/<mod>/<highscores_dir>/<mapname>.txt`.
For example, `baseq2/highscores/q2dm1.txt`. `<quake2>` is the server's
`basedir` and `<mod>` is its `game` (`baseq2` if `game` isn't set). The directory
is created the first time a score is saved. Changes to these cvars apply from
the next map.

### How a high score is set

- The time is measured from when the player entered the game to the moment
  they reached the fraglimit. The time has 0.1 second resolution, the length of
  one server frame.
- Only the player alone in first place when the fraglimit is hit can set a
  score. A tie for first, or a map that ends on the timelimit, adds nothing.
- The time has to beat at least one entry on the list, or the list must
  have room left. The new entry is put in order, fastest first, and the
  slowest entry drops off if the list is full. Equal times keep the older entry
  ahead.
- A player who set a handicap below 100 at any point during the map can't
  set a score.
- With `sv_noobquad` enabled, a player who used a quad damage at any point
  during the map can't set a score.

When a score is set, everyone sees a message like
`Player set high score #2 on q2dm1 with a time of 4:12.300 (713 fph)!` and the
file is rewritten straight away.

### File format

One entry per line, fastest first:

```
<unix timestamp> <minutes>:<seconds>.<milliseconds> <frags per hour> <player name>
```

For example:

```
1764000000 4:12.300 713 Player
1764003600 5:01.900 597 Some Other Player
```

The name is the rest of the line, so it can contain spaces. Lines that don't
match this format are ignored. The file can be edited by hand between maps,
to remove an entry for example. Keep it sorted, fastest first, because entries
past `highscores_max` are dropped when it's read.

### In game

- **Intermission:** when a map ends on the fraglimit or the timelimit, the
  normal scoreboard is shown for 5 seconds. The map's high scores follow for
  another 5 seconds, then the server moves on to the next map by itself. A
  score set on this map is highlighted. While high scores are enabled, pressing
  a button doesn't skip the intermission.
- **`highscores` command:** shows the current map's list on screen. Type it
  again, or use `putaway`, to close it.

The on-screen list shows each entry's rank, name, time, frags per hour and
date. Quake 2 layouts are limited to 1024 bytes, which fits about 15 entries.
Any entries past that are still kept in the file but aren't displayed.
