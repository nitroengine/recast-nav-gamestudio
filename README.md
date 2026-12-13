# Recast Nav for GameStudio

**Recast/Detour** — the open-source navigation library behind the pathfinding in Unity, Unreal, Godot and O3DE — for **3D GameStudio lite-C**, as one DLL and one header. It works in the **free edition**: no engine plugin and no C++ on your side.

Included is a playable **FPS template** whose enemy squad (patrol, hear, see, take cover, peek, flank, search) finds its way with it, in a test arena and in the classic AUM *Office* level.

![The arena's walk map from above: blue = where a soldier can walk, pink = a route round the cover](docs/images/arena_walkmap.jpg)

## Download

- **[recast-nav-gamestudio-1.0.zip](https://github.com/nitroengine/recast-nav-gamestudio/releases/latest/download/recast-nav-gamestudio-1.0.zip)**: everything to play: the DLL, the FPS template and the Office level. Unpack it and open `fps_template/fpst_demo.c` or `fps_template/fpst_office.c` in SED.
- **[nitro_nav-1.0.zip](https://github.com/nitroengine/recast-nav-gamestudio/releases/latest/download/nitro_nav-1.0.zip)**: just `nitro_nav.dll` and `nitro_nav.h`, for your own project.

All versions are on the [Releases page](https://github.com/nitroengine/recast-nav-gamestudio/releases).

## Why a navmesh instead of a grid

Most pathfinding scripts for GameStudio lay a grid of cells or waypoints over the level and search through it. That works, but:

- **Grids give zig-zag paths.** Walkers step from cell to cell, so you need extra code to straighten the route. Recast covers the floor with a few large polygons and returns only the corners, so a route across an open yard is one straight line.
- **Grids need building.** You trace the level cell by cell, or place waypoints by hand. Recast reads the level's own geometry (blocks, models, terrain) and bakes the map by itself: 0.04 s for the test arena, about half a second for the full Office level.
- **The walker's size is built in.** Give it the walker's radius, height and highest step. The map stays that far from walls, skips spots with too little headroom, and climbs only stairs he can step.
- **Floors over floors just work.** Rooms above rooms, bridges over paths.
- **Crowds come free.** Recast can walk your bots for you and steer them around each other.

## How it plugs in

Engine plugins don't load in the free edition, but lite-C can call any function in an ordinary Windows DLL with one line per function:

```c
#define PRAGMA_API nav_build;nitro_nav!nav_build
```

`nitro_nav.dll` holds all of Recast, Detour and DetourCrowd and offers them as plain C functions. `nitro_nav.h` has those lines for you, plus easy versions that take normal `VECTOR`s. You just include the header.

## Tutorial

1. Copy `nitro_nav/nitro_nav.dll` and `nitro_nav/nitro_nav.h` into your project folder.

2. Include the header:
   ```c
   #include "nitro_nav.h"
   ```

3. After `level_load`, bake the walk map:
   ```c
   nav_add_world();                 // every solid block, model and terrain in the level
   nav_bake(16, 72, 18);            // walker radius, height, step height (quants)
   nav_keep(player_start);          // keep only floor you can walk to (no rooftops)
   ```
   Give your player and bots `FLAG2`, so the map is built around the level and not around them.

4. Ask for a route:
   ```c
   VECTOR route[64];
   var n = nav_route(my.x, goal, route, 64);   // n corners: route[0] = start ... route[n-1] = goal
   ```
   Walk your entity from corner to corner with your own movement code.

5. Or let Recast walk your bots for you:
   ```c
   var id = nav_bot_add(my.x, 200);   // speed in quants per second
   nav_bot_go(id, goal);
   while (1) {
      nav_bot_move(me, id, 30);       // 30 = height of my origin above my feet
      wait(1);
   }
   ```
   and call `nav_frame()` once per frame from your main loop.

6. To see the map while you work, call `nav_draw(vector(255, 220, 0));` every frame.

`nitro_nav/navtest.c` is a small complete example: it builds the arena, bakes the map, finds a route and walks three bots across.

### All functions

| lite-C (`nitro_nav.h`) | What it does |
|---|---|
| `nav_add_world()` | Adds the level's blocks plus every solid model and terrain (skips `PASSABLE`, `INVISIBLE`, `FLAG2`) |
| `nav_add_entity(ent)` | Adds one model or terrain |
| `nav_bake(radius, height, climb)` | Builds the walk map; returns the number of areas (0 = failed, reason in the log) |
| `nav_keep(start)` | Drops everything you can't walk to from `start` |
| `nav_route(from, to, pts, max)` | A route as corner points; returns how many |
| `nav_snap(p, out)` | The nearest walkable spot |
| `nav_straight(a, b)` | 1 if you can walk straight from a to b |
| `nav_avoid(x, y, r)` | Routes found after this keep away from a spot (e.g. flanking round the player); `r = 0` = off |
| `nav_bot_add(at, speed)` / `nav_bot_go(id, to)` / `nav_bot_move(ent, id, feet)` / `nav_bot_left(id)` | Bots that Recast walks for you |
| `nav_frame()` | Moves all bots one frame |
| `nav_draw(color)` | Draws the walk map |

## The FPS template

Open `fps_template/fpst_demo.c` (the arena) or `fps_template/fpst_office.c` (the Office) in SED and press Run.

WASD move · mouse look · Shift run · Ctrl crouch · Space jump · left mouse shoot · **V** shows what the enemies sense and where they plan to walk · Esc quit

| File | What it is |
|---|---|
| `fpst_player.c` | The player: walk, run, crouch, jump, footsteps by surface |
| `fpst_nav_recast.c` | Pathfinding for the template, on Recast |
| `fpst_combat.c` | Guns, hits, health |
| `fpst_enemy.c` | The squad's brains |
| `fpst_arena.c` | Builds the test yard from GameStudio's own template models |
| `fpst_step*_*.c` | Earlier steps, kept to compare (step 4 = the same squad on a hand-made grid, `fpst_nav.c`) |
| `fpst_test_*.c` | Self-tests: they play a scene by themselves and log what happened to `acklog.txt` |

![The squad in the arena: one attacks, two hold cover](docs/images/arena_squad.jpg)

## Building the DLL yourself

The DLL is included ready to use. To change it, edit `nitro_nav/nitro_nav.cpp` and rebuild. GameStudio is 32-bit, so the DLL must be 32-bit:

- **Visual Studio:** `cmake -B build -A Win32` then `cmake --build build --config Release`
- **MinGW (32-bit):** `cmake -B build -G "MinGW Makefiles"` then `cmake --build build`
- **Linux (cross-compile):** `nitro_nav/build_linux_mingw.sh`

The build copies the new DLL into `fps_template` too.

## Tested on

3D GameStudio A8 8.47.1, free edition, under Wine on Linux. Reports from Windows are very welcome — please open an issue either way.

## Licence

The code in this project is under the **zlib licence** (see `LICENSE`), the same as Recast itself: use it in free or commercial games, change it, share it.

Recast/Detour © Mikko Mononen and contributors, zlib licence (`third_party/recastnavigation/License.txt`). The Office level, models and sounds come from GameStudio's templates and the AUM workshops — see `CREDITS.md`.
