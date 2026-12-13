///////////////////////////////////////////////////////////////////////////////
// FPS TEMPLATE - the Office (fpst_office.c) - run this file.
// The classic AUM workshop level (office.wmp, 2001), rebuilt in GameStudio 8,
// with the template's player and one enemy on patrol (step 3).
// (Step 2's walker demo here: fpst_step2_office.c)
// Controls: WASD move - mouse look (or arrow keys) - Shift run - Ctrl crouch - Space jump
//           left mouse shoot - V show/hide what the enemy senses - Esc quit
///////////////////////////////////////////////////////////////////////////////
#include <acknex.h>
#include <default.c>
long __stdcall ShowCursor(long show);
#define PRAGMA_API ShowCursor;user32!ShowCursor
#define PRAGMA_PATH "..\\office";                               // the level and its models
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";

#include "fpst_player.c"
#include "fpst_nav.c"
#include "fpst_combat.c"
#include "fpst_enemy_step3.c"

function main()
{
	video_mode = 9;
	fps_max = 60;
	mouse_mode = 0; mouse_pointer = 0;
	level_load("office.wmb");
	wait(2);
	vec_set(fpst_player_start, vector(-509, 372, 60));            // the level's first start position
	ent_create(FPST_PLAYER_MODEL, fpst_player_start, fpst_player_act);
	fpst_crosshair();
	fpst_nav_build(fpst_player_start);
	while (!fpst_nav_ready) wait(1);
	// his round: the far side of the yard
	fpst_patrol_add(303, 384); fpst_patrol_add(1200, 800); fpst_patrol_add(1200, -600); fpst_patrol_add(100, -500);
	fpst_enemy_add(vector(303, 384, 60), 0, 0, 4);
	fpst_combat();
	fpst_enemy_keys();
	while (ShowCursor(0) >= 0) {}
}
