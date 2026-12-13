// test: the enemy's senses and states in the arena, logged once a second
#include <acknex.h>
#include <default.c>
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";
#include "fpst_player.c"
#include "fpst_nav_recast.c"
#include "fpst_combat.c"
#include "fpst_enemy.c"
#include "fpst_arena.c"
function log_it(STRING* what)
{
	diag(str_printf(NULL, "\nEN %s: t=%d state=%s aware=%.0f enemy %.0f %.0f pan %.0f  player %.0f %.0f health %d",
		_chr(what), (long)(total_ticks / 16), _chr(fpst_state_name(fpst_en_state_now)), (double)fpst_en_aware_now,
		(double)fpst_enemy.x, (double)fpst_enemy.y, (double)ang(fpst_enemy.pan), (double)fpst_player.x, (double)fpst_player.y, (long)fpst_health));
}
VECTOR mn_dir;
function main()
{
	video_mode = 9;
	level_load(NULL); wait(2);
	fpst_build_arena();
	vec_set(fpst_player_start, vector(-750, 0, 60));
	ent_create(FPST_PLAYER_MODEL, fpst_player_start, fpst_player_act);
	fpst_nav_build(fpst_player_start);
	while (!fpst_nav_ready) wait(1);
	fpst_patrol_add(650, -480); fpst_patrol_add(0, -470); fpst_patrol_add(-480, -420);
	fpst_patrol_add(-450, 450); fpst_patrol_add(0, 470);  fpst_patrol_add(650, 450);
	fpst_enemy_add(vector(650, -480, 60), 180, 0, 6);
	fpst_combat();
	while (!fpst_enemy) wait(1);
	int i;
	// 0. hearing: walk up behind him while he patrols
	wait(-8);                                          // (he is walking west along his round by now)
	fpst_forget++;
	vec_set(fpst_player.x, vector(fpst_enemy.x - cosv(fpst_enemy.pan) * 280, fpst_enemy.y - sinv(fpst_enemy.pan) * 280, 60));
	fpst_player.pan = fpst_enemy.pan;
	fpst_test_fwd = 1;
	for (i = 0; i < 2; i++) { wait(-0.5); log_it("walking behind"); }
	fpst_test_fwd = 0;
	vec_set(fpst_player.x, vector(-850, 850, 60));
	for (i = 0; i < 8; i++) { wait(-1); log_it("after hearing"); }
	// 1. patrol, the player hidden behind the far wall corner, standing still
	vec_set(fpst_player.x, vector(-850, 850, 60));
	for (i = 0; i < 8; i++) { wait(-1); log_it("patrol"); }
	// 2. the player stands in plain view, 40 ft in front of him
	vec_set(fpst_player.x, vector(fpst_enemy.x + cosv(fpst_enemy.pan) * 480, fpst_enemy.y + sinv(fpst_enemy.pan) * 480, 60));
	for (i = 0; i < 6; i++) { wait(-1); log_it("in view"); }
	fpst_camera_free = 1;                              // a look from above and behind him
	vec_set(camera.x, vector(fpst_enemy.x - cosv(fpst_enemy.pan) * 500, fpst_enemy.y - sinv(fpst_enemy.pan) * 500 + 150, 450));
	vec_set(mn_dir, vector(fpst_enemy.x + cosv(fpst_enemy.pan) * 300, fpst_enemy.y + sinv(fpst_enemy.pan) * 300, 0));
	vec_sub(mn_dir, camera.x); vec_to_angle(camera.pan, mn_dir);
	wait(2);
	file_for_screen("enemy_shot.jpg", 1);
	fpst_camera_free = 0;
	// 3. the player vanishes: far off, out of his sight
	if (fpst_enemy.x < 0) vec_set(fpst_player.x, vector(850, 850, 60)); else vec_set(fpst_player.x, vector(-850, 850, 60));
	for (i = 0; i < 14; i++) { wait(-1); log_it("hidden"); }
	// 4. a gunshot from behind him
	fpst_health = 100;
	if (fpst_enemy.x < 0) vec_set(fpst_player.x, vector(850, -850, 60)); else vec_set(fpst_player.x, vector(-850, -850, 60));
	fpst_make_noise(fpst_player.x, fpst_gun_heard);
	for (i = 0; i < 4; i++) { wait(-1); log_it("gunshot"); }
	vec_set(fpst_player.x, vector(0, 870, 60));
	// 5. walking up behind him
	vec_set(fpst_player.x, vector(fpst_enemy.x - cosv(fpst_enemy.pan) * 250, fpst_enemy.y - sinv(fpst_enemy.pan) * 250, 60));
	fpst_player.pan = fpst_enemy.pan + 90;
	fpst_test_fwd = 1;
	for (i = 0; i < 4; i++) { wait(-1); log_it("walk behind"); }
	fpst_test_fwd = 0;
	sys_exit(NULL);
}
