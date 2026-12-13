// test: the Office's Recast walk map seen from above - saves navmap_office1.jpg, quits
#include <acknex.h>
#include <default.c>
#define PRAGMA_PATH "..\\office";
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";
#include "fpst_nav_recast.c"
function main()
{
	video_mode = 9;
	level_load("office.wmb"); wait(2);
	fpst_nav_build(vector(-509, 372, 60));          // the level's player start
	diag(str_printf(NULL, "\nMAP %d areas, %.0f ms, %d edges", (long)fpst_nav_polys, (double)fpst_nav_build_ms, (long)nav_edge_n));
	VECTOR mn, mx; vec_set(mn, level_ent.min_x); vec_set(mx, level_ent.max_x);
	diag(str_printf(NULL, "\nMAP level box %.0f %.0f %.0f .. %.0f %.0f %.0f", (double)mn.x, (double)mn.y, (double)mn.z, (double)mx.x, (double)mx.y, (double)mx.z));
	camera.x = 0; camera.y = 0; camera.z = 3200;                 // (the level box is the whole world here, so a fixed view)
	camera.pan = 90; camera.tilt = -90; camera.arc = 70; camera.clip_far = 20000;
	var i;
	for (i = 0; i < 40; i++) { fpst_nav_draw(); if (i == 30) file_for_screen("navmap_office.jpg", 1); wait(1); }
	sys_exit(NULL);
}
