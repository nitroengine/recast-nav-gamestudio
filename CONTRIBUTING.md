# How to help

Everyone is welcome — level builders, scripters, C++ people, testers.

## Report something
Open an **issue**: what you did, what happened, what you expected. Attach `acklog.txt` if the engine printed an error. Tell us your GameStudio version and edition, and Windows or Wine.

## Ask or show something
Use **Discussions**: questions, ideas, and "here's my game using it".

## Send a change
1. Fork the project (your own copy on GitHub).
2. Make your change. Keep each change about one thing.
3. If you changed `nitro_nav.cpp`, rebuild the DLL (see README, "Building the DLL yourself") and run `nitro_nav/navtest.c` and `fps_template/fpst_test_squad.c` — both write their results to `acklog.txt`.
4. Open a **pull request** saying what it does and how you tested it.

## Good first tasks
Recast can do far more than the DLL offers so far. The engine code is already inside; each of these needs a few new functions in `nitro_nav.cpp` plus their lines in `nitro_nav.h`:

- **Moving obstacles** (DetourTileCache): doors, crates and vehicles that block the way during play, without rebaking.
- **Big levels in tiles**: very large outdoor levels can hit Recast's size limit for one piece.
- **Jumps, ladders, drop-downs** (off-mesh links).
- **Ground types and costs**: water is slow, mud costs more, a zone for guards only.
- **Save and load the walk map**, so big levels don't rebake every start.
- **More crowd settings**: avoidance quality, more bots, separation.
- **Windows test reports** for the template and the DLL.
- **Enemy behaviour**: a soldier caught in the open with no cover nearby keeps shooting where he stands — he should fall back.

By sending a change you agree it is shared under the project's zlib licence.
