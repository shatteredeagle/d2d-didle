# Dev control channel

Local-development only. Speaks over an AF_UNIX stream socket at a path
chosen by the host binary. Line-based text protocol, single client at a
time, non-blocking pump driven from the game's main loop.

**Never enable in shipped builds.** There is no auth, and any local
process that can `connect()` the socket can drive input, dump state, and
in principle write files (via `screenshot`).

## Transport

- Framing: LF-terminated (`\n`) lines, one command per line.
- Encoding: ASCII/UTF-8; whitespace-separated tokens.
- Reply: LF-terminated. Success ends with `ok\n` (either as the sole reply
  or after any payload lines). Failure is `err <message>\n`.
- Second concurrent client is rejected with `err busy\n` and dropped.
- A line longer than 64 KiB drops the client with `err line too long\n`.

## Built-in verbs

| verb            | reply             | notes                                                  |
|-----------------|-------------------|--------------------------------------------------------|
| `ping`          | `ok`              | Liveness probe.                                        |
| *unknown verb*  | `err unknown verb '<name>'` | Handler not registered.                     |

Everything else is registered by the host binary via `Channel::on()`.

## `apps/d2d/` verbs (current)

The verbs are in `apps/d2d/devctl/verbs.hpp`; `debug`'s sub-verbs are one
handler each in `apps/d2d/devctl/debug_*.cpp` (fight, hero, level, net), in
name order. A new sub-verb goes in its area's file where its name sorts.

### `--lab-verbs` (lab patch set, default off)

Without `--lab-verbs` only the read-only `debug` sub-verbs answer: `players level warps warptriggers portals presets objects levelmap levelmonsters doors corpses layout nearby grid blocked attack passives itemat missiles help tomb unbuilt pets critters net roster laid light walls tiles objectlist minions skillstate combatlog`, plus `debug wp list` and `debug quest words` (the last three only with `--read-combat`, else `err read combat off`), bare `debug states`, `debug quest <q> show` and `debug quest list`. Every other `debug` sub-verb (clearinv, give, stat, statpts, skillpts, points, equip, unequip, belt, durability, wear, unid, skill, spawn, goto, warp, wp, act, enter, hit, kill, die, merc, pin, cast, mana, mon, states set|clear, quest writers, difficulty, boss, charges, release, day, rain, alt, collision, automap, relevel, operate, chat, typing, netsend, tradestate, party, ...) answers `err lab verbs off: debug <sub> needs d2d --lab-verbs`. The list is an allow-list in `DebugVerbs::read_only` (`devctl/debug.cpp`): a new sub-verb is gated until listed there. Not gated: `ping state info clock dump screenshot step lockstep timescale`, `cmd`, `click key move` and the other input verbs, `save`, `quit`. Test: `tests/lab_verbs_d2d.py`.

| verb                        | reply                  | notes                                                     |
|-----------------------------|------------------------|-----------------------------------------------------------|
| `screenshot <path>`         | `ok <bytes>`           | Writes current framebuffer to `<path>` as PNG. Relative paths land in `<user dir>/screenshots/` (e.g. `~/Library/Preferences/d2d/screenshots/`). |
| `cursor off` / `cursor on`  | `ok`                   | Leaves the pointer sprite (and the item in hand, and the identify pointer) out of the drawn frame, or draws it again (default). Draw only: the mouse position, the held item, clicks and the game state are untouched. For a viewer that streams a bot's frames. Test: `tests/cursor_verb_d2d.py`. |
| `info`                      | `w=… h=… frame=…\nok`  | Framebuffer dimensions + current frame counter.           |
| `quit`                      | `ok`                   | Main loop exits after this pump completes.                |
| `click <x> <y> [down\|up]`  | `ok`                   | Pushes real SDL motion + left down/up at window coords; the motion and down are handled next frame, the up the frame after (a press ends a frame's poll, #545). `down` or `up` pushes only that one, to hold a press across frames. |
| `rclick <x> <y> [down\|up]` | `ok`                   | Same with the right button (opens the Horadric Cube item). |
| `pad [n] axis <stick> <v>` | `ok`                   | Virtual pad n (0..3, default 0): a stick axis (`leftx`, `lefty`, `rightx`, `righty`) at -1..1. |
| `pad <n> plug [deck]` / `pad <n> unplug` | `ok`     | Plug virtual pad n in (`deck`: with the Steam Deck's own controls' ids, 0x28de / 0x1205) or pull it out (co-op seats). |
| `debug chatlog`            | a line per chat line on screen, oldest first, then `ok` | The chat and news lines showing now (a LAN game's chat, joins, leaves, deaths). |
| `debug view`               | `ok level=<id> monsters=<n> others=<names,> ground=<n> where=<sum> near=<x,y or -> ids=<ids,>` | What this screen was last told: its level, monsters, other players (`-` none), floor items, the monsters' x + y summed (it changes as they move), the nearest monster, the monsters' unit ids (a LAN joiner's View). |
| `debug minions`            | one JSON line, then `ok`: `{tick,hero,minions:[{id,name,owner,skill,life,maxlife,x,y,mode,here,ttl,visible:true,hidden:["ttl"]}]}` | Combat READ verb (ADR 0022 and 0026 of the bot repo; reads are never CHEATED). The hero's summons, the list the engine walks for owner == hero (`debug pets`), NOT the hireling. `skill` is the Skills.txt id that made it, `ttl` ticks of 40 ms left for a timed summon (-1 never; hidden: no timer on screen). Needs `--read-combat` (implied by `--lab-verbs`), else `err read combat off`; listed in `caps` as `read.minions`. Test: `tests/combat_reads_d2d.py`. |
| `debug skillstate`         | one JSON line, then `ok`: `{tick,class,left,right,skills:[{id,name,base,level,mana,cooldown,usable,left,right,charges,status,visible:[..],hidden:["status"]}]}` | Per skill the hero can use (class skills with a level, plus Attack 0): points, level with gear, whole mana the next cast takes, ticks until the skill's own delay allows another cast (0 ready), usable (engine `skill_status` 0 or 5), bound to left/right, charge-ups held, and the engine's refusal code (hidden). `--read-combat`; `caps` `read.skillstate`. |
| `debug combatlog [n]`      | one JSON line, then `ok`: `{tick,total,enabled,events:[{seq,tick,kind,source,target,skill,by_hero,amount,detail,visible:[..],hidden:["amount","detail"]}]}` | The last n (default 64, max 1024) events of a bounded ring, oldest first. kinds: `cast` (amount mana paid, detail level), `refuse` (amount engine status), `hit` (amount damage taken, detail life left), `miss`, `block`, `kill` (detail 1 the hero's credit), `hurt` (the hero took amount in detail blows), `missile_hit` (amount Missiles.txt id). Recorded only with `--read-combat`/`--lab-verbs`; one relaxed atomic load per site when off. `caps` `read.combat-events`. |
| `debug levelmap`           | one JSON line, then `ok`: `{level,unit:"cell",width,height,rooms:[{x,y,w,h,preset,def}],objects:[{index,class,name,x,y,kind,state,hidden}],warps:[{index,x,y,to}],portals:[{which,level,x,y}]}` | K1 (ADR 0022 of the bot repo): the CURRENT level's room layout and objects as the engine generated them (cells; `kind` from OperateFn: shrine chest tree stone cage waypoint portal door object). Read-only, on the allow-list; `objects` is the same walk as `debug presets`. `def` is the LvlPrest row of a preset room (-1 otherwise), the same number as the `room` rows of `debug presets` (a quest object's room is known before its object streams in). Test: `tests/levelmap_d2d.py`. |
| `debug merc hire <type> [level 1..98]` / `merc level <n>` / `merc heal` | `ok present=<0\|1>` / `ok level=<L> life=<hp> dead=<0\|1>` / same; `err level 1..98`, `err no merc` | labverbs-20261123 (d.idle fork only, not for upstream), `--lab-verbs`. A lab merc at a realistic level: the experience is that of the level, `(L + 1) * ExpPerLvl * L^2` of the type's hireling.txt row (the inverse of `rules::merc_stats`). `merc level` changes the level of the hired merc, `merc heal` gives full life; both stand the live merc up again beside the player (`World::spawn_merc`, full life); a dead merc stays dead (`merc revive` brings it back at the new level). |
| `debug wp list` | `<index>\t<Levels.txt id or -1>\t<0\|1>` x 39 (active difficulty), `ok mask=<d0>,<d1>,<d2> active=<d>` | labverbs-20261123, read-only (allow-list). The LIVE waypoint bits of the in-memory header (written by `debug wp`, by touching a waypoint and by quest joins), the same masks as `dump quests` `waypoints`. A .d2s on disk is only written on save and exit. |
| `debug quest words` | `<diff>\t<48 decimal words>` x 3, `ok active=<d>` | labverbs-20261123, read-only. The LIVE quest words of all three difficulties, zeros included (`debug quest list` shows only the nonzero records of the active one; `dump quests` carries the same as JSON). Records 15..47 are Acts 3 to 5. |
| `debug objectlist` | `<index>\t<objects.txt class>\t<x>\t<y>\t<operate_fn>\t<mode>\t<hidden>\t<locked>\t<name>` per object row, then `room\t<def>\t<x>\t<y>` for preset rooms; `ok` | labverbs-20261123, read-only. Every object row of the current level including hidden and non-operable ones (`debug objects` lists operable ones only). The Staff of Kings chest of Maggot Lair 3 has operate_fn 41 (`kShaftChest`). Test: `tests/labverbs_d2d.py`. |
| `debug pads` | `<index>\t<class>\t<x>\t<y>\t<room>\t<target>\t<target_x>\t<target_y>\t<land_x>\t<land_y>` per teleport pad (OperateFn 27) up, `ok` | read-only (stepverbs2-20261124). The pad `<target>` it takes the player to (another pad of its row in its own room, else the first near room that has one: `teleport_pad_target`, the rule `World::operate` uses) and the free spot he lands on; -1 columns when none. Only the rooms up so far hold pads. |
| `debug position` | `ok level=<id> x= y= sx= sy= walking=<0\|1> goal_x= goal_y= warp=<index or -1>` | read-only. The hero now: cells, subtiles, the walk's goal, the warp being walked to. For stepped probes. |
| `debug grid <n> raw` | as `debug grid` | read-only. `#` where the subtile is blocked terrain (walk bits 0x0c09, no plus pattern); the default grid is where a unit can stand (the plus), a subtile off each side of a path. |
| `debug spawn super <name\|index> [group]` | `ok spawned=1 ids=#<id> <name> super=<row> tc=<treasure class> hp=<n> lvl=<n> minions=<n>` | stepverbs-20261123, `--lab-verbs`. A NAMED superunique of SuperUniques.txt (Countess, Fangskin, Shenk, Smith, Summoner, ... by name, a unique prefix, or the row number without the Expansion row) as the level makes it: `make_boss` Boss::superunique with its Mod1..3, Utrans colour and `Monster::super`, so its death rolls its own TC / TC(N) / TC(H) (`loot.hpp`). Placed 3 cells east of the player, field levels only. `group` adds its minions as `World::seal_boss` does. `debug spawn <name>` falls back to this when MonStats has no such Id (countess, fangskin, shenk). Test: `tests/stepverbs_d2d.py`. |
| `debug object add <class> [x y]` | `ok index=<i> class=<c> x= y= operate_fn= mode= hidden= name=` | stepverbs-20261123, `--lab-verbs`. Puts an objects.txt class on the current level through `add_object` (as a quest puts the last portal) in its default state, beside the player or at cell x y, with its state row and footprint. `<i>` is the index `cmd interact <i>` and `debug objectlist` use, so a stand, chest or lever is operated as a player would. |
| `debug rooms up` | `ok rooms=<n> npcs=<a>-><b> monsters=<a>-><b>` | stepverbs3-20261124, `--lab-verbs` (a writer: monsters of every room are made, as a walk through the level would). Town NPCs, objects and monsters exist only as their room is in play (`Fight::rooms_up`, the near list round the player): on arrival in Kurast Docktown 9 of 48 rooms are up, so `npcs` lists Hratli and Natalya only; Ormus, Meshif, Alkor, Asheara, Deckard Cain, the stash and the waypoint come as the walk reaches them. The verb runs that call for every room's middle and then for the player's own room, the player staying where it stands (what a `debug warp` lattice did, without moving). The order the rooms come up in differs from a natural walk, so unit seeds differ (U). Test: `tests/devp28_d2d.py`. |
| `debug object state <index> <NU\|OP\|ON\|S1..S5> [hidden\|shown]` | same line | stepverbs-20261123, `--lab-verbs`. Sets an object's mode (its footprint follows the mode's HasCollision bit) and optionally hides or shows it. |
| `debug warptriggers`      | one JSON line, then `ok`: `{level,unit:"subtile",scan,reach_rule,warps:[{index,to,unit:[x,y],select:[x,y,dx,dy],click:[[y,x0,x1]],reach:[[y,x0,x1]],exact:[x,y]|null,truncated}]}` | K1 (ADR 0022 of the bot repo): the TRIGGER AREAS of the level's warps, `index` and `to` as `debug warps`. A warp is taken by a click inside its tile unit's LvlWarp Select box (`World::warp_clicked`), and the walk then ends within `World::warp_close` of the unit (`reach_rule` is `kWarpReach`); stepping over the tile alone takes nothing. `click` is the set of subtile cells (level-relative, tested at the centre (x + 0.5) / 5 like a client click) whose click takes the warp, `reach` the cells from which that click is taken at once, both as runs `[y, x0, x1]` (x0..x1 inclusive) over the unit's subtile +-`scan`; `truncated` when a run touches the scan edge. Read-only, on the allow-list, both sets asked of the engine's own predicates (no copy of the rule). Test: `tests/warptriggers_d2d.py` (differential against `debug warps` and a real `cmd move` onto listed and unlisted cells). `exact` (stepverbs2-20261124): a cell point (floats) that the warp click test takes at the Select box's middle, for `cmd move x y`. LvlWarp rows 19, 50, 60, 61 (Kurast Bazaar to the Ruined Temple), 64, 79, 80 have a 0 x 0 box: `click` is empty (no subtile centre lands on its one pixel, game.exe compares whole pixels, FUN_00463ee0) and only `exact` takes the warp. |
| `debug doors [level]`      | one TSV row per door, then `ok doors=<n> total=<n> truncated=<0\|1> owners=<id>:<n>,...` | Bot card doorsverb (private branch `didle/navtruth-20261204`). Every door of the current level AND of the levels linked past its edges (`Level::nearby`, neighbour doors included). Row: `door owner via(self\|near) npc unit class kind cx cy sx sy WxH orient mode built room room_up locked hidden pair`. `owner` the level whose object list holds the door (the Cathedral's door to the Inner Cloister is the Inner Cloister's: that list is the only one `cmd interact` addresses); `npc` its index there (-1 until its room is up), `unit` the DS1 preset unit; `cx cy` cells in the owner's frame, `sx sy` the subtile in the CURRENT level's frame (what `debug blocked` answers in); `WxH` the footprint in subtiles (objects.txt SizeX x SizeY), `orient` h (wider), v, sq; `mode` NU OP ON S1..S5 as the World's door table holds it, `unbuilt` a preset of a room not up; `locked` mode S4; `pair` the other levels (current included) whose rectangle lies within 3 cells of the door, `-` none. `level` keeps one owner. Capped at 400 rows (`truncated=1`, `total` the true count). Read-only, on the allow-list. Test: `tests/doors_d2d.py`. |
| `debug levelmonsters`      | one JSON line, then `ok`: `{level,unit:"cell",rooms_up:[room],presets:[{index,kind,id,super,name,x,y,room,up}],monsters:[{id,type,name,display,x,y,boss,super,mode,life,alive}],objpresets:[{index,class,name,kind,x,y,room,built,npc}]}` | K1 (ADR 0022 of the bot repo): `presets` are the level's monster-type DS1 preset units (kind monster / superunique / place; a superunique's spawn point, e.g. the Countess in Tower Cellar 5, is one: `super` is its SuperUniques row, `up` whether its room has come into play), from the level's build, so known before the player is near; `monsters` are the units made so far (rooms populate as the player nears them, `Fight::rooms_up`): a monster of a room not up is not there yet. Cells (subtile + 0.5, / 5). `objpresets` (K1) are every object-type DS1 preset unit of ALL the level's rooms, built or not (a waypoint, the Stones, the cage, a chest of a room not yet neared): `class` the DS1 object id, `name` objects.txt Name (empty above 573: a random shrine or chest), `kind` as `levelmap`'s, `built` whether a made object sits within 1 cell (`npc` its `levelmap` index, else -1). Read-only, on the allow-list. Tests: `tests/levelmonsters_d2d.py`, `tests/levelobjects_d2d.py`. |
| `debug players [q]`        | `<id>\t<name>\t<x>\t<y>\t<seat>\t<pmode>\t<ghost>\t<level>[\t<bits>]` per player, `ok` | The game's players (local co-op): cell, co-op seat (-1: the first player), mode (-1 none), a ghost (1), the Levels.txt id they're on (a LAN host: each their own); with `q`, their quest q's 16 bits (the active difficulty). |
| `debug roster`             | `<seat>\t<stage>\t<pick>\t<entries,>\t<name>` per open roster, `ok` | Each joining pad's roster: stage (0 character, 1 class, 2 name), the line picked, entries (`*` greyed), the name typed. |
| `pad [n] <button> down\|up` | `ok`                   | Holds a button of virtual pad n (0..3, default 0; plugged in at its first use) down or lets it go (`a`, `b`, `x`, `y`, `dpleft`, `leftshoulder`, `lefttrigger`, ...: SDL's names; a trigger goes all the way); plugged in on first use. Press = down, a frame, up. |
| `save`                      | `ok` / `err <why>`     | Save the character now (character_store.hpp), as leaving the game does. |
| `cmd <what> ...`            | `ok`                   | A command straight to the World, applied at its next tick (apps/d2d/protocol.hpp): `move <x> <y>`, `skill <id> <x> <y> [unit] [left] [item]` (item: a charged entry's item unit id), `interact <npc>`, `pickup <unit>`, `resurrect`, `stat <stat> [n]`, `skillpt <index>`, `select <skill> <left>`, `belt <slot> [merc]` (merc: the merc drinks it, shift held), `place <object> [item]` (the held item into an object's item panel: the orifice, C→S 0x44). What a remote client would send. |
| `cube make owned=<0\|1> [clvl=N] [diff=N] <hex>...` | `cube row=<n> det=1 n=<k> consumed=<i,..>` + one `#<i> raw=.. norm=.. <view>` line per output, `ok`; `cube row=<n> det=0 why=random\|portal consumed=..`, `ok`; `err norecipe` / `nocube` / `nogame` / `parse` / `version` / `usage` | Read-only dry transmute (devctl/cube_verbs.hpp, rules::cube_dry): what the Cube would make of recorded item bytes, on copies and private seeds; nothing is created, nothing leaves the hero, no seed moves. `det=1` only for rows whose every output is a fixed code without flags, mods or forced affixes, quality none or normal, equal on two seeds (gem and rune upgrades); other rows answer no item. `owned=` is required: d2d transmutes without a Cube in the pack, so the caller says whether the hero owns one. Outside a game `clvl=` and `diff=` are required. |
| `npcs`                      | `<name>\t<x>\t<y>\t<menu 0/1>\t<index>\t<cell x>\t<cell y>` per named NPC/object, then `ok` | Feet on screen in game pixels; menu = has an NPC menu; index for `cmd interact`. |
| `monsters`                  | `<id>\t<x>\t<y>\t<sx>\t<sy>\t<hp>/<max>\t<mode>\t<boss>\t<mods>\tlvl<n>\t<name>\t#<unit>\t<row>` per monster of the current outdoor level, then `ok` | Cells, feet on screen (while there), life, animation mode; champion / unique / superunique / minion (or -), MonUMod ids, level, name, unit id (what `cmd skill` takes), the skill sequence row drawn (`<mode>:<frame>`, `-` none). |
| `ground`                    | `<code>\t<label>\t<sx>\t<sy>\t#<unit>` per item on the level's ground, then `ok` | Loot: gold is `gld`; feet on screen; unit id (what `cmd pickup` takes). |
| `menu`                      | `<text>\t<x>\t<y>` per line of the open NPC menu, then `ok` | A point inside each line, header first; then the hire list's rows shown (each row's first line). |
| `debug collision`           | `ok on` / `ok off`     | Toggle the InGame overlay: red dot on every blocked subtile. |
| `debug automap`             | `ok <cells>`           | Reveal the whole level on the automap; `err rooms not ready` while a preset level's rooms can't be made yet. |
| `debug statpts <n>` / `debug skillpts <n>` | `ok`    | Set the in-game character's unspent stat / skill points. |
| `debug equip <code> <slot>` | `ok quantity=<n>`      | A normal `<code>` (rolled as a drop) worn in body slot `<slot>`, replacing what's there (shot / ammo tests). |
| `debug wear`                | `ok`                   | Halve the durability of everything worn (repair tests). |
| `debug unid`                | `ok <count>`           | Unidentify every carried item (Cain tests). |
| `debug clearinv`            | `ok`                   | Empty the inventory grid (tests that need room, whatever the save carries). |
| `debug skillat <id>` | `ok <tab> <x> <y>` | The class skill icon location for real input-path tests; does not learn or assign it. |
| `debug stat <id> <v>`       | `ok`                   | Set character stat 0..15 (12 level, 14 gold, 15 stash gold, ...). |
| `debug attack`              | `ok dmg=<min>-<max> ar=… def=… block=… dr=…%+… mdr=… res=f/l/c/p cb=… ds=… ow=… ll=… ml=… ias=… wsm=… frw=… fhr=… fbr=… thorns=…+…l cold=… fire=… light=… crit=… def_melee=… def_missile=… dodge=… avoid=… evade=…` | The player as combat sees them (components/rules Fighter). |
| `debug die [id]`            | `ok`                   | The player (or player `id`, local co-op) dies where they stand (death penalty, then a corpse; in co-op a ghost). |
| `debug corpses`             | `<level>\t<x>\t<y>\t<items>` per corpse, `ok` | The player's corpses. |
| `debug rain [state]`       | `ok state= density= drops= splashes= bubbles= wind= lightning= second= flash= strike_left= flashing= [bubble=x,y,kind,frame]` | The weather; with a state (0 clear, 1 rising, 2 full, 3 falling) it starts that state next tick. `flashing=1` is the current drawn lightning flash. `bubble` describes the first live mud bubble's screen position and animation frame. |
| `debug walls <x> <y>`      | `ok w<type>...`        | The current level's wall tiles at cell (x, y): each wall layer's orientation (h: hidden), or layer:orientation of the tiles game.exe picked. |
| `debug tiles [server]`      | `level <id>`, then `<x> <y> wall\|floor\|shadow o<orientation> <dt1>:<index>` per picked tile, `ok` | The current level's tiles as drawn (the client's order, `Level::drawn`), or with `server` collision's (`Level::picks`), DS1 cells: diff against a live game.exe's (`whisper.py … town`, room-relative there). |
| `debug laid`                | `up <n>`, then `<list index> <x> <y>` per room, `ok` | The order the current level's rooms were laid in (tiles depend on it: edge sharing); the first n were up. |
| `debug relevel <x>,<y> ...` | `ok <rooms>`           | Lay the current level's server tiles again with these rooms (DS1 cells of their corners) up in this order, the rest after; `debug tiles server` shows the result. |
| `debug alt on\|off`         | `ok`                   | Hold "Show Items" (Alt): every ground item's label. |
| `debug day [deg]`          | `ok phase= time= intensity=` | The time of day, set to `deg` degrees (0 sunrise, 90 noon, 180 dusk, 270 midnight). |
| `debug light [more]`       | a row of levels (`0`..`v`, 0..31) per subtile; with `more`, a `light <x> <y> r8 <radius x 8> shadowed\|plain` line per light (eighths of a subtile) and a `#`/`.` row per subtile walls block; then `ok <origin x> <origin y> bonus=<n>` | The light grid as the frame builds it (the player's light where they stand), to diff against game.exe's (0x7b0e68, 48 × 48, intensity at +4; `--toggle light_grid=off` for its size). |
| `debug difficulty <d>`      | `ok`                   | Play on difficulty d (0 normal, 1 nightmare, 2 hell): a new game on d, as a real one starts: the levels built again for d (LvlMaze Rooms(N) / (H)), its monsters, entered in that difficulty's act town. A level-1 character dies at once past Normal; probe with a sturdy save. |
| `debug skill left\|right <id>` | `ok` / `err not usable` | Put Skills.txt skill id on that button (the picker's rules). |
| `debug points <id> <n>`    | `ok` / `err not a class skill` | Give the character's class skill `id` n points (for testing a skill a save lacks). |
| `debug passives`          | `ok <stat>=<value>[/<itype>] ...` | The passive skills' stats on the character (FUN_00646d60), with the weapon type a mastery needs. |
| `debug charges <id> <n>`  | `ok`                   | Hold n (1..3) charges of charge-up skill id (release tests). |
| `debug release`           | `ok <missiles>` / `err no monster` | Release the held charges on the nearest live monster (FUN_005d5220). |
| `debug quest <q>`           | `ok`                   | Mark quest q done on the active difficulty (Act 1: 1 Den of Evil .. 6 Andariel), then run its join and the chain from quest 1 as a new game would. |
| `debug quest <q> show\|reset` | `ok bits=0x.. den=N skillpts=N states=<den>,<burial>,<tools>,<cain>,<tower>,<andy>` | Quest q's 16 flag bits and every Act 1 quest record's state; `reset` clears the bits and restarts the game's Den of Evil. |
| `debug boss <mod>...`       | `ok #<id> <name> aura=<skill> lvl=<n>` | The nearest plain monster becomes a unique with those MonUMod ids (7 cursed, 26 teleport, 30 aura ...). |
| `debug kill [n] [spare <id>] [within <cells>]` | `ok` / `err spare <MonStats id> / within <cells>` | Kill the level's monsters but n, those of MonStats id `<id>` (`spare diablo`) and those over `<cells>` off, as kills (experience, drops, quest deaths; for quest tests). In town it kills nothing: the fight still holds the last level's monsters. |
| `debug critters`            | `<row>\t<x>\t<y>\t<walking>\t<marked>` per critter, `ok` | The client's critters (critters.md) in the rooms up so far: MonStats row, cell, walking 0/1, marked 0/1 (a bird that's flown, a rat resting at a corpse). |
| `debug level`               | `ok <id> <x> <y> <w> <h> <wx> <wy>` | The player's level (1 town, 2 Blood Moor), position, level size and its act-tile origin. |
| `debug blocked <x> <y>`     | `ok 0\|1`              | Whether a unit can't stand at (x, y) in the player's level (past its edge: the neighbour's collision). |
| `debug grid [n]`           | a `.` / `#` row per row, `ok` | The level at n spots a cell (1..5, default 1; 5 is subtiles): `#` where a unit can't stand at the spot's middle (`debug blocked` for the whole level at once; route planning in probes). |
| `debug warp <x> <y>`        | `ok`                   | Put the player at DS1 cell (x, y), or the nearest free spot when that's blocked; past the edge next to another level, the next frame crosses into it. |
| `debug presets`            | `<i>\t<object id>\t<x>\t<y>\t<hidden>\t<name>` per object / NPC the level placed, `ok` | Hidden (quest-gated) ones too; `i` for `cmd interact`. |
| `debug itemat <id>`        | `ok <x> <y>` / `err ...` | Carried item `id`'s box middle on screen, the inventory panel open (a click there picks it). |
| `debug goto <level> [<player>]` | `ok <x> <y>` / `err no such level` / `err no such player` | Arrive on Levels.txt id `level` at a free cell by its middle (quest tests); with a name, that player (a LAN host's joiner goes alone). |
| `debug warps`               | `<i>\t<x>\t<y>\t<to>` per warp, `ok` | The level's warps (cave mouths, stairs): cell and the Levels.txt Id they lead to. |
| `debug objects`             | `<i>\t<x>\t<y>\t<shrine\|chest>\t<row\|trap>\t<locked\|->\t<mode>` per object, `ok` | The level's shrines (Shrines.txt row) and chests (trap type 0..8, locked), and their mode now. |
| `debug portals`             | `<which>\t<level>\t<x>\t<y>` per open portal, `ok` | The player's portals: 0 where it was cast, 1 its twin in camp (cells). |
| `debug net`                 | `host <x> <y> local <x> <y> apart <d> units <n> trade <state> self <id>`, then `player\t<id>\t<name>\t<x>\t<y>` per other player, `ok` | A joined game: where the host has the player and where d2d does (act subtiles), how far apart, how many host units d2d knows, the trade's state; the other players (cells). |
| `debug chat <text>`        | `ok` | Shows a chat line as if it came from the host ("name: message"), to look at it; no one is told. |
| `debug typing [text]`      | `ok` | Opens the chat edit box holding `text`, to look at it; nothing is sent. |
| `debug netsend <hex…>`     | `ok` | A joined game: sends the bytes to the host as one C->S packet (live checks). |
| `debug tomb`               | `ok <level>` | The true Tal Rasha's Tomb of this map seed (`roll_act2_tombs`). |
| `debug tradestate <n>`      | `ok` | A joined game: sets the trade's state (0 none, 1 asked, 2 asked of us, 3 open, 5 they accepted, 7 we did) to look at its box or window; the host isn't told. |
| `debug operate <i> [n]`     | `ok life=… mana=… boost=<row>` | Operate shrine / chest i (session.hpp operate) without walking to it; `n` plays that Shrines.txt row / chest trap type instead. |
| `debug enter <i>`           | `ok` / `err no such warp` | Stand by warp i as if it was clicked; the next frame takes it (`debug level` shows where). |
| `key <name>`                | `ok`                   | Pushes SDL key down+up by SDL key name (`Left`, `Home`, `Escape`, `Return`); `_` for a space (`AC_Back`, Android's Back). |
| `text <words>`              | `ok`                   | Pushes the words as typed text (SDL text input), e.g. into the chat box. |
| `move <x> <y>`              | `ok`                   | Pushes an SDL mouse motion to game coords (hover without clicking). |
| `touch <finger> down\|move\|up\|cancel <x> <y>` | `ok` | Inject an SDL finger event in full logical viewport coordinates (including widescreen gutters); legacy panels remain centered. Requires the touch prototype; distinct finger IDs support simultaneous movement and aiming. |
| `wheel <dy>`                | `ok`                   | Pushes an SDL wheel event (+up / -down); handled next frame. |
| `state`                     | `screen=… save=… scroll=… class=… name=… hardcore=… difficulty=<0..2; "?" while char select's difficulty box is up> cam=x.xx,y.yy walking=… dir=… saves=… inventory=0/1 identify=<source item id, -1 inactive> pad_field=0/1 stash=0/1 cube=0/1 store=<vendor> gold=… statpts=… str=… life=cur/max mana=cur/max stamina=<cur/max, 8.8 fixed> level=… exp=… pmode=<A1/GH/DT/DD or -> missiles=<in flight> pets=<life/max:mode,… or -> lskill=<Skills.txt id> rskill=<id> picker=<0 closed, 1 left, 2 right> charges=<skill:count,… or -> skillpts=… tree=<tab, 0 closed> waypoint=… items=<count> held=<code or -> useitem=<an NPC service's item panel: 0 shut, 1 open, 2 item placed, 3 waiting> unid=<unidentified carried> merc=<x,y:code or -> menu=<lines> automap=<cells when open> speech=<lines> voice=<Sounds.txt index> music=<index> music_old=<the song fading out, 0 none> quake=<strength,offset_x,offset_y,loop_sound,instance_volume; zeros when inactive> sfx=<world sounds on: Sounds.txt index:owner:gain, p paused; or ->\nok` | Loop state for scripted asserts. Keyboard checks expose `hotkeys` (16 packed save values, comma separated) and `debug pickerat <skill>` (the actual open picker icon centre). `touch_last` is 1 while touch drove the seat last. Touch item holds expose `touch_item_finger` (-1 inactive, -2 single pointer, otherwise an SDL finger ID). Controller navigation also exposes `panel_tab` (-1 or Party/Quests/Character/Inventory/Skills/Options as 0..5), `radial_at` (highlight index) and `radial_skill` (highlighted ID, -1 if absent). |
| `caps`                      | `caps=state.caps[,item.equip,item.unequip,…,item.merc-equip,item.merc-unequip]` | Capabilities of this build (`input.select`, `input.repair`, `input.menu-choose`, `input.item-equip|unequip|move|identify|drop`, `input.gold-stash`, `input.buy`, `input.sell`, `input.waypoint`, `input.portal`, `input.pickup` always, and on `didle/forkcaps-20261127` also `input.use-item`, `input.cast-unit`, `input.cast-point`, `input.cast-hold`; the older `item.*`, `gold.stash`, `ui.labels` and merc names only with `--item-verbs`); a build without the verb answers `err`. |
| `item equip <id> [slot]`    | `equip id=… slot=… displaced=<id or -1> at=col,row` / `noop …` / `err <code> <why>` | No flag (input verb, Q13). Wear backpack item `id` (slot 0/omitted: the one it fits) through the server handlers `ToCursor`, `ToBody` and, for the item that comes off, `ToGrid` on the first free backpack spot. Planned first on a copy with `rules::can_wear/equip/put_in_grid/free_spot`; a refusal (`item cursor place slot identified class requirements twohand nospace`) moves nothing. Applied next tick: read `items`. |
| `item merc-equip <id>` / `item merc-unequip <head\|torso\|rhand\|lhand>` | `merc-equip id=… slot=… displaced=<id or -1> at=col,row` / `merc-unequip id=… slot=… displaced=… at=col,row` / `err <code> <why>` | `--item-verbs` (d.idle fork only, not for upstream). Give backpack item `id` to the hired mercenary, or take what he wears in a slot into the backpack: `ToCursor`, the mercenary item command (0x61, slot 0 / the slot) and, for the item that comes off, `ToGrid`, planned first on a copy with `rules::merc_slot` (the server's own rule, with his stats plus worn gear). Refusals move nothing: `merc dead item place cursor identified broken merctype requirements slot nospace`. Applied next tick: read `dump merc` (`items`, `loc:"merc"`) and `items`. |
| `item unequip <id>`         | `unequip id=… slot=… at=col,row` / `noop …` / `err <code> <why>` | No flag (input verb, Q13). Worn item to the first free backpack spot (`ToCursor`, `ToGrid`). |
| `items`                     | per item `[code loc=… slot=… q=… panel=… size=WxH at=col,row]` then its hover-text lines, indented; `ok` | The in-game character's items as the tooltip shows them. |

Future verbs (as the engine grows): `load <act>/<level>`, etc.

## Enabling

Any host that links `devctl` calls `Channel::listen(path)` — an empty path
is a no-op, so a `--devctl <path>` CLI flag or `D2D_DEVCTL` env var gates
it. Absent that, zero cost — nothing binds, no threads, no cleanup.

## Driving from the shell

```
# Start the game with control enabled (add --headless for no window —
# SDL dummy driver + software renderer; tests/smoke_d2d.py drives it):
d2d --devctl /tmp/d2d.sock

# Drive it from another shell:
nc -U /tmp/d2d.sock <<'EOF'
ping
info
screenshot /tmp/frame.png
quit
EOF
```

`nc -U` speaks AF_UNIX. On macOS `nc` is BSD `netcat`; on Linux use
`ncat -U` from nmap-ncat if the packaged `nc` is missing.

## Testing Sentry crash reporting

For an intentional end-to-end crash test, build with crash reports
(`cmake -DD2D_SENTRY=ON`: a development build leaves them out), start d2d
with crash reporting enabled, set `SENTRY_DSN` to the project's DSN, and
explicitly enable the crash-test command:

```
SENTRY_DSN='https://<public-key>@<sentry-host>/<project-id>' \
  d2d --send-crash-reports --enable-crash-test --devctl /tmp/d2d-crash-test.sock
```

Crash dumps may contain sensitive in-memory data, and crash reports include
the most recently captured game frame. This test sends a report to the
configured Sentry project; run it only if you accept that upload.

Then, from another terminal, send the exact confirmation:

```
printf 'crash-test CONFIRM_CRASH\n' | nc -U /tmp/d2d-crash-test.sock
```

This deliberately terminates d2d; only use it when losing the current game
session is acceptable. The verb is disabled unless both opt-in flags are
provided, requires successful Sentry initialization, and requires the
confirmation token.
The event is tagged `crash_test=true` so it can be filtered from real crashes.

## Prior art

Same shape as the third-eye control channel
(`/Users/bret.curtis/Workspace/private/eob3/thirdeye/apps/thirdeye/control.cpp`).
The differences are:

- Handler registration is decoupled — devctl doesn't know about game types.
- Reply framing enforced by the pump (auto-appends `\n` if missing).
- No auto-release ticks (mouse-button state is engine-side when we get there).

## Windows

The same AF_UNIX socket, through Winsock (Windows 10 1803 and later,
`afunix.h`): the protocol and the pump are the same on every OS. The path is
a file path (`%TEMP%\d2d.sock`), at most 107 bytes.

Python on Windows has no `socket.AF_UNIX`. `smoke_d2d.py`, `coop_d2d.py`,
`coop_lobby_d2d.py` and `pad_use_d2d.py` connect through
`tests/devctl_client.py`, which calls Winsock with `ctypes` there.
`quests_d2d.py` doesn't yet: it still opens `socket.AF_UNIX` itself, so the
`quests_act*` tests don't run on Windows.
`devctl_client.isolated(home)` also gives the user dir and the environment
for a throwaway run: d2d's user dir on Windows is `Documents\My Games\d2d`
whatever `HOME` says, so `D2D_USER_DIR` names it on every OS.

To run the headless tests on Windows, d2d needs an OpenAL device even with
the null backend: put openal-soft's `soft_oal.dll` on `PATH` as
`OpenAL32.dll`. The OpenAL router looks for drivers only next to the exe, in
the working directory and in the system directory, not on `PATH`.

## PS Vita and Switch

No channel: neither has Unix sockets, so `listen()` logs that it didn't
open the path and d2d runs without one (`docs/d2vita.md`, `docs/switch.md`).

## Vault gold payment (`--vault-pay`, lab fork only, default off, not implied by `--lab-verbs`)

d.idle fork addition: not for upstream without the owner's approval. Code: `apps/d2d/devctl/debug_hero.cpp` (`debug paygold`); test: `tests/paygold_d2d.py`. `debug paygold <amount> <orderid>` takes <amount> from the STASH gold (never the purse or the pack), once per order id (the last 256 ids of the process are remembered; a repeat answers `paid:0, already:true`). Answers one JSON line, then `ok`: `{"ok":true,"paid":N,"stash_before":A,"stash_after":B,"order":"id"}`. Refuses (`err ...`): no `--vault-pay` (`--lab-verbs` alone does not pay), a measured run (`--lockstep`, or the environment variable D2BOT_RUN or D2D_MEASURED_RUN set when d2d started), amount <= 0 or not a whole number, amount above the stash. `caps` lists `vault.paygold` only with the flag. Each payment logs one info line.

## Vault verbs (`--vault-verbs`, lab only, default off, not implied by `--lab-verbs`)

Branch `didle/vault-verbs` (V1, built on `didle/vault-spike`). d.idle fork addition: not for upstream without the owner's approval. Code: `apps/d2d/devctl/vault_verbs.hpp`; test: `tests/vault_verbs_d2d.py`. Without the flag each verb answers `err vault verbs off: <verb> needs d2d --vault-verbs` and `caps` does not list them. With it, `caps` adds `ground.full,ground.take,item.full,item.create,item.vault,vault.stats`. The verbs run on the main loop's pump, so each is atomic within a tick; no chest-proximity rule (the bot walks first).

- `ground full [id]`: per non-gold ground item `#<id> raw=<hex> norm=<hex> at=<x>,<y> <view>`. `raw` = the item as `write_item` writes it (file version 0x60); `norm` = same item with its place cleared (stored, stash, 0,0, slot 0), the key to compare copies.
- `ground take <id>`: the same line, then the unit leaves the floor. Refuses `err item no such ground item`, `err gold`, `err state` (dead hero, or a joined game).
- `item full [id]`: the same lines for carried items. `item vault <id>`: the line, then the item leaves the hero (grid or belt); refuses `err item`, `err place` (worn or socketed child), `err cursor`, `err state` (dead).
- `inv_tint` / `inv_colour` (item colour, slice 1; needs `--vault-verbs` for the two verbs, `--item-verbs` or `--vault-verbs` for `dump items`; d.idle fork only, not for upstream without the owner's approval): the pair the inventory picture is drawn with (`Scene::inv_tint_colour`, the same `Colours::of(.., inv=true)` chain as `Scene::item_map`). `inv_tint` = the base's InvTrans when it tints (1, 2, 5..8), else 0; `inv_colour` = Colors.txt index 0..20 (magic/rare: first suffix transformcolor, else first prefix, else automod; unique/set: invtransform; else socketed gem transform or automod), else -1. `ground full` and `item full` append ` inv_tint=T inv_colour=C` after `children=N`; `dump items` (and the merc's `items`) rows get `"inv_tint":T,"inv_colour":C` after `name`. Without the flags nothing changes. `ground take` / `item vault` lines do not carry them. Test: `tests/item_colour_d2d.py`.
- `inv_pic` (item pictures; same flags and places as the pair, appended after it: ` inv_pic=P` on `ground full` / `item full`, `"inv_pic":P` in `dump items` rows): the item's own picture index `d2s::Item::picture` (the 1 + 3 bit field of the item record), the index into ItemTypes `InvGfx1..6` (VarInvGfx pictures: jewel 0..5, ring 0..4, amulet and charm 0..2); -1 when the item has none (base `invfile`). Private fork only.
- `item create <hex> [stash|inv] [col row] [key=<token>] [identified=0|1]`: `identified=1` (or `0`) sets the item's identified flag after the parse, so a vault record captured unidentified can be created identified (the affixes are in the record either way); absent, the record's own flag stands (default unchanged); any other `identified=` value is `err parse`. Test: `tests/item_create_identified_d2d.py`. Parses with the save reader. Refuses `err parse` (bad hex, truncated, trailing bytes), `err version` (not 101), `err dup` (same non-zero seed and code carried, or the same `key` already created in this process), `err nospace`, `err place`, `err state` (dead hero). Else `create id=<new unit id> at=<col>,<row>`. `uid` is 0 on every d2d item, so a record has no seed identity: dedupe is the caller's `key` (the Go store derives it from the content hash plus the drop), identical content without a key is allowed (two identical normal items are legitimate). Persist with the `save` verb (read-back check and `.bak` are the save writer's).
- Direct equip (devp29; d.idle fork only, not for upstream; `--item-verbs`, `--lab-verbs` or `--vault-verbs`; refused in a measured run like paygold; `caps` lists `item.equipdirect,item.unequipdirect,item.wearset`; code `apps/d2d/devctl/direct_equip.hpp`, test `tests/devp29_d2d.py`): `item equipdirect <hex> <slot> [identified=0|1]` makes the unit from the hex straight into the body slot (slot 1..10 or head neck torso rarm larm rring lring belt feet gloves; `charm` puts a charm in the first free pack cell) after the game's own wear check (`rules::can_wear`, then `rules::equip` for the swap and the hands) on a copy; the units that come off (the slot's, and the other hand's when the hands cannot hold both) are deleted and returned: `ok equipped <slot> id=<n> removed=<raw1>[,<raw2>] removed_norm=<n1>[,<n2>]`, or `err <reason> <text>`: `parse version state slot class identified level str dex requirements hands dup nospace item`. `item unequipdirect <slot>` / `item unequipdirect charm <id>`: `ok unequipped <slot> id=<n> hex=<raw> norm=<norm>`, `err empty`. `item wearset <slot>=<hex> ...` (1..12): applied torso, head, gloves, feet, belt, neck, shield, weapon, rings, charms; one `piece <i> slot=<s> ok id=<n> removed=..|err <reason> <text>` line per argument, then `ok wearset applied=<m>/<n> removed=<all>`. No cursor, no click, no town rule; belt spill, requirement settle and hand skills run as after a ToBody.
- `vault stats`: `vault creates=N takes=N vaults=N` (the ledger; each also logs a line).
- `item purge <id>`: drill housekeeping only.
- `debug give <code>` now answers `err nothing landed` for a code with no ground animation (a type code such as `bow`; the base item is `sbw`). Before, the reply named the previous item's id.

## Input verbs (the action verbs are the game's own client messages)

Rule (fork only; nothing here goes upstream without the owner's go): an action verb of the `cmd` family is ONE client-to-server message of `components/game/protocol.hpp`, applied by the same World handler a click would reach. A real client can send it, so it is ordinary input and needs no lab flag. A verb that makes something a client cannot (create an item, set a quest bit) stays behind `--lab-verbs`. The bot prefers verb, then key, then a verified click (`docs/design/fable-review-2026-11-19/07-input-layer.md` of the bot repo, section 4.2).

| verb | message | state | notes |
|---|---|---|---|
| `cmd select <skill> <left>` | 0x3c SelectSkill | **fixed here** | Sets the skillbar button first (as the picker and the touch pad's aura choice do: `skillbar.choose` then `NetGame::hand`), then sends 0x3c. Before: only the message went, and `walk.cpp` (the "skill buttons" block) sent the skillbar's old value back one frame later, so the World's hand reverted and `state` (which prints the skillbar) never changed: deviation R08. A skill the hero has not learned is refused (`err select: skill <id> is not on the hero`), skill 0 (Attack) always allowed. |
| `cmd repair <item\|-1>` | 0x35 Repair | **new** | `-1` is the repair-all button. Same handler as the vendor's repair button (`World::deal`); needs the vendor's store open (the store npc), like the button. |
| `menu choose <text>` | none (client UI) | **new** | An NPC menu line is taken without a pointer: the verb sets `Town::menu_choose`, and `Town::update` takes the same branch as a press on that line (`line_index` from the verb, not from `line_at`). Case-insensitive, first non-header line; the hire list's rows are not lines (`Hire` stays a click, U). |
| `cmd use <item>` | 0x20 / 0x26 UseItem | exists (differential: item use below) | A potion or a tome of town portal from the pack (`portal_tome` then `UseItem` is what the touch path does): replaces the bot's inventory right-click. |
| `cmd buy <stock>` / `sell <item>` / `trade <npc> [gamble]` / `close` | 0x32 / 0x33 / 0x38 / close | exist | Replace tab and cell clicks at vendors. |
| `cmd waypoint <npc> <level>` | 0x49 | exists | After `cmd interact <npc>` opens the panel: replaces the act tab and row clicks. |
| `cmd belt <slot> [merc]`, `cmd skill`, `cmd pickup`, `cmd interact`, `cmd stat`, `cmd skillpt` | 0x26, 0x0c.., 0x16, 0x13, 0x3a, 0x3b | exist | `stat` and `skillpt` have no bot caller yet. |
| `cmd skillhold <id> <x> <y> <unit> <frames> [left]`, `cmd skillhold status` | 0x3c SelectSkill, then one 0x05..0x10 UseSkill per world tick | **new** (branch `didle/forkcaps-20261127`) | The hand's skill held for `frames` game frames (40 ms ticks, 1..2500): the hand is set as `cmd select` does, then each tick sends the held frame's UseSkill (the latched unit while it is alive and targetable, else the spot: `hand_hold::Held`); at the end, or when the hero dies, the level changes or the game is left, nothing more is sent (a held button has no release message). Replies at once `ok hold=<frames> skill=<id> left|right` (a blocking reply would deadlock a lockstep driver that must send `step`); `status` answers `held=<sent> casts=<n> frames=<n> state=running|done|dead|level|left`. `casts` counts sequences started from idle, so back-to-back sequences count once (U as a cast count). Refused: not in a game or dead, frames out of range, a skill not on the hero, a hold already running. Differential: `tests/input_cast_tp_diff_d2d.py hold` (Zeal held on a monster against a held LEFT button: 0 differences; a pushed right press cannot be held from devctl, so right-hand channel and repeat holds are checked on the verb run alone). |
| `cmd move <x> <y>` without a priming click | 0x01 / 0x03 | **open (U)** | The bot sends a screen click before the first `cmd move` after a level change. The World's `walk_to` takes a fresh move in every state the source shows, so the cause is not in `World::apply`; candidates: the client side (`Town::send` to `net`, `pmode >= 0` busy return in `apply` right after an arrival, the pad's walking flag). `tests/input_verbs_d2d.py` prints the observation (`debug goto`, then `cmd move`, no click) so the next round starts from a number. |

Branch `didle/forkcaps-20261127` adds `input.use-item` (`cmd use`, town portal differential), `input.cast-unit`, `input.cast-point` (`cmd skill`, fused against select then a press: 0 differences) and `input.cast-hold` (`cmd skillhold`) to `caps`; test `tests/input_cast_tp_diff_d2d.py`. `caps` lists `input.select,input.repair,input.menu-choose` (no flag needed): the bot's input planner asks `caps` once and uses a verb only when its name is there, otherwise it falls back to the key or the verified click, so an older image is never driven with a verb it does not have.

### Differential design (one per promoted verb; the click or key path is the oracle)

Same starting state (a throwaway `--no-save` hero, the seed fixed, `--lab-verbs` only for SETUP), action A by the UI path (a pointer event through `click`, the way a player does it), action B by the verb, then compare `state`, `dump player`, `dump items` and the journal for N ticks: identical expected. Differences to list, never to hide: a refusal the client makes before sending (busy, panel open, range), the one-tick delay of the pointer path, target choice by pointer versus by id. Game.exe references (decomp functions, from the comments of this tree): select = 0x3c, right-skill setter FUN_005701b0 (called at 0x54bee4 and 0x561aa9); buy 0x32 = FUN_00577830 (the gamble's buy is a buy); repair 0x35 = the vendor's button, click gate FUN_004b1f80; belt drink FUN_00562390 (merc: shift held); stash gold FUN_00564d50; waypoint 0x49 = FUN_0054c5d0 / FUN_00584f60; NPC menu lines FUN_004b4830, FUN_004b85f0, FUN_004b8410 (the layout) and `docs/research/re/npc-menu.md`. V: names taken from the comments of this tree; S/U: whether the 1.14d client refuses `select` while busy is not read yet, which the select differential decides.

`tests/input_verbs_d2d.py` is the fork's own test of what exists: caps, select (stays selected, aura switch, left hand, unlearned refused), menu choose (a vendor's trade opens), repair-all, and the move observation. The differential against the click path for select is its first case (picker click through `click` versus the verb) once the harness has the picker coordinates (`debug pickerat <skill>`, see `state`); it is not written yet.

### Promoted from lab to input (Q13, ADR 0021 of the bot repo; 2026-11-20)

`item equip|unequip|move|identify|drop <..>` and `gold deposit|withdraw <n>` need no flag any more (only `item merc-equip|merc-unequip` and `labels` keep `--item-verbs`; every `debug` setup verb keeps `--lab-verbs`). Each sends the client's own messages in order (ToCursor 0x19.., ToBody, ToGrid, Drop, IdentifyWith, StashGold) after planning on a copy; a real client sends the same sequence, so the verb makes nothing a client cannot. The chest rule is the client's (stash and stash gold only with the panel open, within 3 cells of the chest). Differential: `tests/input_items_diff_d2d.py` runs the verb on one headless d2d and the same action by the engine's own path on a second (same seed, same setup): the manual message sequence (`cmd hand|body|grid|drop|idwith|stashgold`) and, where the panel has a pointer path, `click`/`rclick`/`text`/`key` through it (move, identify, drop, gold, pickup, use). After each step the digest `dump player|stats|items`, the ground, the item and gold fields of `state` and the item hover text are compared (life, mana, stamina, camera and open-panel flags are left out: they differ by design). A step that changed nothing on the verb side fails (so two idle runs cannot pass), and a refusal must move nothing. V (run on the builder against the build of this branch): 19 steps, 0 differences: equip x2 (nothing comes off; axe over the javelin), unequip x2, move x3 (message, pointer, to the stash at the chest), identify x2 (the verb's own scroll choice; an explicit scroll with the pointer path), drop x2 (message; pointer), pickup x2 (`cmd pickup` vs click on the item), use x1 (`cmd use` vs right click), gold x3 (deposit and withdraw by message, deposit through the coin and the amount box), refusals x2 (wrong slot, too much gold) that move nothing. Differences the test does not hide: the pointer path needs the panel open and, for a ground item, a `move` onto the item before the click (a click at the label only walks); the pointer path takes about half a second per click; the verb plans the target spot (the first free spot) where a player chooses one. Not covered: merc verbs, the cube, stacked drops.

## Input verbs, second set (buy, sell, waypoint, portal, pickup)

Each is the client's own message sent through `Town::send` as the pointer handler sends it (C->S 0x32 buy, 0x33 sell, 0x49 waypoint, 0x13 interact with a town portal `-2000 - which`, 0x16 pickup), routed to the World handlers that the click reaches. The handlers drop a bad request silently; the verb names the cause first by running the handler's own rule function on a copy. No flag (`caps`: `input.buy,input.sell,input.waypoint,input.portal,input.pickup`). Reply: one JSON line, then `ok`; a refusal is `err <code> <why>` and nothing is sent. Single player only (`err joined` on a joined game); `err dead` when dead. Opening the window stays `menu choose Trade` (input.menu-choose); a town portal CAST from the tome is `cmd skill <id> <x> <y> -1 0 <tome id>`.

| verb | reply | refusals |
|---|---|---|
| `buy <stock> [tab] [fill]` | `{"verb":"buy","code","stock","tab","price","gold_after"}` | `closed`, `stock`, `gold`, `space`, `refused` |
| `sell <item id>` | `{"verb":"sell","id","code","price"}` | `closed`, `item`, `refused`, `belt`, `cursor` |
| `waypoint <level> [object]` (panel open) | `{"verb":"waypoint","object","level","from"}` | `closed`, `object`, `level`, `here`, `inactive` |
| `portal` / `portal <which>` | `{"verb":"portal","portals":[...]}` / `{"verb":"portal","which","x","y","dist"}` | `none`, `elsewhere` |
| `pickup <ground id> [max cells]` | `{"verb":"pickup","id","code","dist"}` | `item`, `far` (only with a maximum; the engine walks to the item) |

