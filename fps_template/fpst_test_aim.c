// test: sweep shots across an enemy left to right; where does the box catch them vs his real body?
#include <acknex.h>
#include <default.c>
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";
#include "fpst_player.c"
#include "fpst_nav_recast.c"
#include "fpst_combat.c"
#include "fpst_enemy.c"
#include "fpst_arena.c"
VECTOR a, b, mn, mx;
VECTOR dir;
function sweep(STRING* label, var facing)
{
	int h;
	for (h = 0; h < 3; h++) {
		var z = fpst_enemy.z - fpst_enemy.fpst_feet + 10;           // ankles
		if (h == 1) z = fpst_enemy.z - fpst_enemy.fpst_feet + 48;   // chest
		if (h == 2) z = fpst_enemy.z - fpst_enemy.fpst_feet + 66;   // head
		STRING* row = str_create("");
		int i;
		for (i = -14; i <= 14; i++) {
			var off = i * 4;
			vec_set(a, vector(fpst_enemy.x + 260, fpst_enemy.y + off, z));
			vec_set(dir, vector(-1, 0, 0));
			if (fpst_ray_body(a, dir, fpst_enemy) > 0) str_cat(row, "#"); else str_cat(row, ".");
		}
		STRING* part = "ankles"; if (h == 1) part = "chest "; if (h == 2) part = "head  ";
		diag(str_printf(NULL, "\nAIM %s %s: %s", _chr(label), _chr(part), _chr(row)));
		ptr_remove(row);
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
	fpst_enemy_add(vector(-300, 0, 60), 180, 0, 0);
	wait(-2);
	vec_set(fpst_player.x, vector(-850, -850, 60));
	fpst_show_senses = 0;
	me = fpst_player;
	var r0 = c_trace(vector(fpst_enemy.x + 260, fpst_enemy.y, fpst_enemy.z + 5), vector(fpst_enemy.x - 120, fpst_enemy.y, fpst_enemy.z + 5), IGNORE_ME | IGNORE_PASSABLE | IGNORE_SPRITES);
	diag(str_printf(NULL, "\nAIM centre trace %.1f you %d target %.0f %.0f %.0f me %d", (double)r0, (long)(you != NULL), (double)target.x, (double)target.y, (double)target.z, (long)(me != NULL)));
	diag("\nAIM each mark = 4 quants sideways, -56 .. +56, middle = his centre; # = hit");
	fpst_enemy.pan = 0; wait(2); sweep("facing you ", 0);
	fpst_enemy.pan = 180; wait(2); sweep("facing away", 180);
	fpst_enemy.pan = 90;  wait(2); sweep("side on L  ", 90);
	fpst_enemy.pan = -90; wait(2); sweep("side on R  ", -90);
	vec_for_min(mn, fpst_enemy); vec_for_max(mx, fpst_enemy);
	diag(str_printf(NULL, "\nAIM model extents (unscaled) x %.0f..%.0f y %.0f..%.0f z %.0f..%.0f scale %.2f", (double)mn.x, (double)mx.x, (double)mn.y, (double)mx.y, (double)mn.z, (double)mx.z, (double)fpst_enemy.scale_x));
	sys_exit(NULL);
}
