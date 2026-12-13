///////////////////////////////////////////////////////////////////////////////
// FPS TEMPLATE - step 4 frozen (fpst_step4_arena.c): the squad on my own grid pathfinding (fpst_nav.c), before Recast.
// Step 4: a squad of three - they shout to each other, take cover, peek out
// to shoot, and flank you. (Earlier steps: fpst_step2_arena.c, fpst_step3_arena.c)
// Controls: WASD move - mouse look - Shift run - Ctrl crouch - Space jump
//           left mouse shoot - V show/hide what the enemy senses - Esc quit
///////////////////////////////////////////////////////////////////////////////
#include <acknex.h>
#include <default.c>
long __stdcall ShowCursor(long show);   // the Windows pointer (Wine needs it hidden to lock the mouse)
#define PRAGMA_API ShowCursor;user32!ShowCursor
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";   // Gamestudio's own template models (cube, barrel, enemy)

#include "fpst_player.c"
#include "fpst_nav.c"
#include "fpst_combat.c"
#include "fpst_enemy_step4.c"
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
	vec_set(fpst_player_start, vector(-750, 0, 60));
	ent_create(FPST_PLAYER_MODEL, fpst_player_start, fpst_player_act);
	fpst_crosshair();
	fpst_nav_build(fpst_player_start);
	while (!fpst_nav_ready) wait(1);
	// the squad: one walks a loop round the middle of the yard, one walks the north side, one guards the east
	fpst_patrol_add(650, -480); fpst_patrol_add(0, -470); fpst_patrol_add(-480, -420);
	fpst_patrol_add(-450, 450); fpst_patrol_add(0, 470);  fpst_patrol_add(650, 450);
	fpst_patrol_add(750, 760);  fpst_patrol_add(-350, 760);
	fpst_enemy_add(vector(650, -480, 60), 180, 0, 6);
	fpst_enemy_add(vector(750, 760, 60), 180, 6, 2);
	fpst_enemy_add(vector(700, 0, 60), 180, 0, 0);
	fpst_combat();
	fpst_enemy_keys();
	while (ShowCursor(0) >= 0) {}   // hide the Windows pointer

	var t0 = total_ticks;    // the controls, shown for the first few seconds only
	while (total_ticks - t0 < 16 * 6) {
		draw_text("WASD move   mouse look   Shift run   Ctrl crouch   Space jump   left mouse shoot   V: show/hide what they sense", 10, 10, COLOR_WHITE);
		wait(1);
	}
}
