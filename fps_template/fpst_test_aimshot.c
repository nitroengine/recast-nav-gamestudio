// picture: an enemy through the player's eyes, his hit box outlined, the crosshair drawn
#include <acknex.h>
#include <default.c>
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";
#include "fpst_player.c"
#include "fpst_nav_recast.c"
#include "fpst_combat.c"
#include "fpst_enemy.c"
#include "fpst_arena.c"
VECTOR d;
function boxdraw()
{
	while (1) {
		ENTITY* e = fpst_enemy;
		if (e) {
			var x0 = e.x + e.min_x, x1 = e.x + e.max_x, y0 = e.y + e.min_y, y1 = e.y + e.max_y, z0 = e.z + e.min_z, z1 = e.z + e.max_z;
			draw_line3d(vector(x0, y0, z0), NULL, 100); draw_line3d(vector(x0, y1, z0), COLOR_WHITE, 100); draw_line3d(vector(x0, y1, z1), COLOR_WHITE, 100);
			draw_line3d(vector(x0, y0, z1), COLOR_WHITE, 100); draw_line3d(vector(x0, y0, z0), COLOR_WHITE, 100);
			draw_line3d(vector(e.x, e.y, e.z - 60), NULL, 100); draw_line3d(vector(e.x, e.y, e.z + 50), vector(0, 0, 255), 100);            // red: his origin
			var fx = e.x + cosv(e.pan) * 8, fy = e.y + sinv(e.pan) * 8;
			draw_line3d(vector(fx, fy, e.z - 60), NULL, 100); draw_line3d(vector(fx, fy, e.z + 50), vector(0, 255, 0), 100);               // green: 8 ahead
		}
		wait(1);
	}
}
function main()
{
	video_mode = 9;
	level_load(NULL); wait(2);
	fpst_build_arena();
	ent_create(FPST_PLAYER_MODEL, vector(-750, 0, 60), fpst_player_act);
	fpst_nav_build(vector(-750, 0, 60));
	while (!fpst_nav_ready) wait(1);
	fpst_enemy_add(vector(-300, 0, 60), 0, 0, 0);
	fpst_crosshair();
	wait(-2);
	vec_set(fpst_player.x, vector(-850, -850, 60));
	fpst_show_senses = 0;
	fpst_camera_free = 1;
	var pans[2];
	int k;
	for (k = 0; k < 1; k++) {
		fpst_enemy.pan = 0; if (k) fpst_enemy.pan = 90;
		vec_set(camera.x, vector(fpst_enemy.x + 200, fpst_enemy.y, fpst_enemy.z + 25));
		vec_set(d, vector(fpst_enemy.x, fpst_enemy.y, fpst_enemy.z + 5)); vec_sub(d, camera.x); vec_to_angle(camera.pan, d);
		wait(3);
		fpst_shoot(); wait(3); fpst_shoot(); wait(3); fpst_shoot(); wait(3); fpst_shoot(); wait(3);
		vec_set(camera.x, vector(fpst_enemy.x + 260, fpst_enemy.y + 60, fpst_enemy.z + 25));
		vec_set(d, vector(fpst_enemy.x, fpst_enemy.y, fpst_enemy.z + 5)); vec_sub(d, camera.x); vec_to_angle(camera.pan, d);
		wait(3);
		file_for_screen("aim_health.jpg", 1); wait(3);
	}
	sys_exit(NULL);
}
