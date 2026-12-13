// test: the squad in the arena - spotted, cover, flank, lost, search; logged once a second
#include <acknex.h>
#include <default.c>
#define PRAGMA_PATH "..\\office";
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";
#include "fpst_player.c"
#include "fpst_nav_recast.c"
#include "fpst_combat.c"
#include "fpst_enemy.c"
function log_all(STRING* what)
{
	int k;
	STRING* s = str_create("");
	str_cpy(s, str_printf(NULL, "\nSQ %s t=%d player %.0f %.0f hits taken %d |", _chr(what), (long)(total_ticks / 16), (double)fpst_player.x, (double)fpst_player.y, (long)fpst_hits_taken));
	for (k = 0; k < fpst_sq_n; k++) {
		ENTITY* e = fpst_sq_ent[k];
		var a = ang(atan2v(e.y - fpst_player.y, e.x - fpst_player.x));
		str_cat(s, str_printf(NULL, " [%d %s %.0f,%.0f at %.0fdeg %.0fft]", (long)k, _chr(fpst_state_name(fpst_sq_state[k])), (double)e.x, (double)e.y, (double)a, (double)(vec_dist(e.x, fpst_player.x) / 12)));
	}
	diag(s);
	ptr_remove(s);
}
VECTOR d;
function main()
{
	video_mode = 9;
	level_load("office.wmb"); wait(2);
	vec_set(fpst_player_start, vector(-509, 372, 60));
	ent_create(FPST_PLAYER_MODEL, fpst_player_start, fpst_player_act);
	fpst_nav_build(fpst_player_start);
	while (!fpst_nav_ready) wait(1);
	diag(str_printf(NULL, "\nSQ walk map: %d areas, built in %.0f ms", (long)fpst_nav_polys, (double)fpst_nav_build_ms));
	fpst_patrol_add(303, 384); fpst_patrol_add(1200, 800); fpst_patrol_add(1200, -600); fpst_patrol_add(100, -500);
	fpst_patrol_add(800, 1150); fpst_patrol_add(-200, 1150);
	fpst_enemy_add(vector(303, 384, 60), 0, 0, 4);
	fpst_enemy_add(vector(800, 1150, 60), 180, 4, 2);
	fpst_enemy_add(vector(1350, 100, 60), 180, 0, 0);
	fpst_combat();
	fpst_squad_draw();
	while (!fpst_enemy) wait(1);
	int i;
	vec_set(fpst_player.x, vector(-1600, 1300, 60));
	wait(-8);
	log_all("start");
	// stand in the open, west of the middle, in front of the loop walker
	vec_set(fpst_player.x, vector(fpst_enemy.x + cosv(fpst_enemy.pan) * 480, fpst_enemy.y + sinv(fpst_enemy.pan) * 480, 60));
	for (i = 0; i < 16; i++) {
		wait(-1); fpst_health = 100; log_all("fight");
		if (i == 7) {
			fpst_camera_free = 1;
			vec_set(camera.x, vector(fpst_player.x - 150, fpst_player.y - 150, 1100));
			vec_set(d, vector(fpst_player.x + 300, fpst_player.y + 150, 0)); vec_sub(d, camera.x); vec_to_angle(camera.pan, d);
			wait(2); file_for_screen("squad_office.jpg", 1);
			fpst_camera_free = 0;
		}
	}
	// vanish
	vec_set(fpst_player.x, vector(-1600, 1300, 60));
	if (fpst_enemy.y > 300) vec_set(fpst_player.x, vector(-1600, -1300, 60));
	for (i = 0; i < 6; i++) { wait(-1); fpst_health = 100; log_all("lost"); }
	sys_exit(NULL);
}
