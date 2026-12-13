///////////////////////////////////////////////////////////////////////////////
// FPS TEMPLATE - demo (fpst_demo.c) - run this file.
// Step 2: the player in the demo arena, and a walker that finds its way (pathfinding).
// Controls: WASD move - mouse look - Shift run - Ctrl crouch - Space jump - Esc quit
///////////////////////////////////////////////////////////////////////////////
#include <acknex.h>
#include <default.c>
long __stdcall ShowCursor(long show);   // the Windows pointer (Wine needs it hidden to lock the mouse)
#define PRAGMA_API ShowCursor;user32!ShowCursor
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";   // Gamestudio's own template models (cube, barrel, enemy)

#include "fpst_player.c"
#include "fpst_nav.c"
#include "fpst_navdemo.c"
#include "fpst_arena.c"

function main()
{
	video_mode = 9;          // 1024 x 768
	fps_max = 60;
	mouse_mode = 0;          // no pointer: the mouse looks around
	mouse_pointer = 0;
	level_load(NULL);
	wait(2);
	fpst_build_arena();
	ent_create(FPST_PLAYER_MODEL, vector(-750, 0, 60), fpst_player_act);
	fpst_crosshair();
	fpst_navdemo_start(vector(-750, 0, 60), vector(750, 0, 60));   // the walk grid, then the walker
	while (ShowCursor(0) >= 0) {}   // hide the Windows pointer

	var t0 = total_ticks;    // the controls, shown for the first few seconds only
	while (total_ticks - t0 < 16 * 6) {
		draw_text("WASD move   mouse look   Shift run   Ctrl crouch   Space jump      left mouse: send the walker   R: walker to you   G: grid", 10, 10, COLOR_WHITE);
		wait(1);
	}
}
