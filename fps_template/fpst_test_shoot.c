// test: shoot straight at an enemy; log what the bullet hits
#include <acknex.h>
#include <default.c>
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";
#include "fpst_player.c"
#include "fpst_nav_recast.c"
#include "fpst_combat.c"
#include "fpst_enemy.c"
#include "fpst_arena.c"
VECTOR d, to;
function main()
{
	video_mode = 9;
	level_load(NULL); wait(2);
	fpst_build_arena();
	vec_set(fpst_player_start, vector(-750, 0, 60));
	ent_create(FPST_PLAYER_MODEL, fpst_player_start, fpst_player_act);
	fpst_nav_build(fpst_player_start);
	while (!fpst_nav_ready) wait(1);
	fpst_enemy_add(vector(-300, 0, 60), 0, 0, 0);     // a guard facing away
	fpst_combat();
	wait(-2);
	vec_set(fpst_player.x, vector(-600, 0, 60));
	fpst_camera_free = 1;
	int i;
	for (i = 0; i < 11; i++) {
		vec_set(camera.x, vector(-560, 0, 60 + 4));
		vec_set(d, vector(fpst_enemy.x, fpst_enemy.y, fpst_enemy.z + 10 - (i % 3) * 15)); vec_sub(d, camera.x); vec_to_angle(camera.pan, d);
		wait(1);
		vec_for_angle(to, camera.pan); vec_scale(to, 5000); vec_add(to, camera.x);
		you = fpst_player;
		var r = c_trace(camera.x, to, IGNORE_YOU | IGNORE_PASSABLE | IGNORE_SPRITES);
		STRING* what = "none"; if (you) what = str_printf(NULL, "other at %.0f %.0f %.0f flags %d", (double)you.x, (double)you.y, (double)you.z, (long)is(you, PASSABLE)); if (you == fpst_enemy) what = "ENEMY";
		diag(str_printf(NULL, "\nSHOOT %d: aim z %.0f  trace %.0f  hit you=%s  target %.0f %.0f %.0f  enemy z %.0f box z %.0f..%.0f",
			(long)i, (double)(fpst_enemy.z + 10 - (i % 3) * 15), (double)r, _chr(what),
			(double)target.x, (double)target.y, (double)target.z, (double)fpst_enemy.z, (double)fpst_enemy.min_z, (double)fpst_enemy.max_z));
		fpst_shoot();
		wait(2);
		diag(str_printf(NULL, "\nSHOOT    enemy hp %.0f", (double)fpst_enemy.fpst_hp));
	}
	wait(-12);
	diag(str_printf(NULL, "\nSHOOT 12 s later: enemy hp %.0f, lying at %.0f %.0f %.0f, passable %d", (double)fpst_enemy.fpst_hp, (double)fpst_enemy.x, (double)fpst_enemy.y, (double)fpst_enemy.z, (long)is(fpst_enemy, PASSABLE)));
	sys_exit(NULL);
}
