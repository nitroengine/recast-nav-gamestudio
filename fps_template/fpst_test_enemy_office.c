// test: the Office enemy walks his whole round; log where he is
#include <acknex.h>
#include <default.c>
#define PRAGMA_PATH "..\\office";
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";
#include "fpst_player.c"
#include "fpst_nav_recast.c"
#include "fpst_combat.c"
#include "fpst_enemy.c"
function main()
{
	video_mode = 9;
	level_load("office.wmb"); wait(2);
	vec_set(fpst_player_start, vector(-509, 372, 60));
	ent_create(FPST_PLAYER_MODEL, fpst_player_start, fpst_player_act);
	fpst_nav_build(fpst_player_start);
	while (!fpst_nav_ready) wait(1);
	fpst_patrol_add(303, 384); fpst_patrol_add(1200, 800); fpst_patrol_add(1200, -600); fpst_patrol_add(100, -500);
	fpst_enemy_add(vector(303, 384, 60), 0, 0, 4);
	fpst_combat();
	while (!fpst_enemy) wait(1);
	vec_set(fpst_player.x, vector(-1600, 1300, 60));        // out of the way
	int i;
	for (i = 0; i < 50; i++) {
		wait(-1);
		diag(str_printf(NULL, "\nEO t=%d %s enemy %.0f %.0f %.0f", (long)i, _chr(fpst_state_name(fpst_en_state_now)), (double)fpst_enemy.x, (double)fpst_enemy.y, (double)fpst_enemy.z));
	}
	fpst_camera_free = 1;
	vec_set(camera.x, vector(fpst_enemy.x - cosv(fpst_enemy.pan) * 500, fpst_enemy.y - sinv(fpst_enemy.pan) * 500, 400));
	VECTOR d; vec_set(d, fpst_enemy.x); vec_sub(d, camera.x); vec_to_angle(camera.pan, d);
	wait(2); file_for_screen("enemy_office.jpg", 1);
	sys_exit(NULL);
}
