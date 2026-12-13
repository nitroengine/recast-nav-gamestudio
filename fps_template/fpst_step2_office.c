///////////////////////////////////////////////////////////////////////////////
// FPS TEMPLATE - the Office (fpst_office.c) - run this file.
// The classic AUM workshop level (office.wmp, 2001), rebuilt in GameStudio 8,
// played with the template's player.
// Controls: WASD move - mouse look (or arrow keys) - Shift run - Ctrl crouch - Space jump - Esc quit
///////////////////////////////////////////////////////////////////////////////
#include <acknex.h>
#include <default.c>
long __stdcall ShowCursor(long show);
#define PRAGMA_API ShowCursor;user32!ShowCursor
#define PRAGMA_PATH "..\\office";                               // the level and its models
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";

#include "fpst_player.c"
#include "fpst_nav.c"
#include "fpst_navdemo.c"

function main()
{
	video_mode = 9;
	fps_max = 60;
	mouse_mode = 0; mouse_pointer = 0;
	level_load("office.wmb");
	wait(2);
	ent_create(FPST_PLAYER_MODEL, vector(-509, 372, 60), fpst_player_act);   // the level's first start position
	fpst_crosshair();
	fpst_navdemo_start(vector(-509, 372, 60), vector(303, 384, 60));   // the walk grid, then the walker
	while (ShowCursor(0) >= 0) {}
}
