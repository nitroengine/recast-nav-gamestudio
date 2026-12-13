// test: build the grid in the arena, send the walker to the far corner, log it
#include <acknex.h>
#include <default.c>
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";
#include "fpst_player.c"
#define PRAGMA_PATH "..\\office";
#include "fpst_nav.c"
#include "fpst_navdemo.c"
function main()
{
	level_load("office.wmb"); wait(2);
		ent_create(FPST_PLAYER_MODEL, vector(-509, 372, 60), fpst_player_act);
	fpst_navdemo_start(vector(-509, 372, 60), vector(303, 384, 60));
	while (!fpst_walker) wait(1);
	wait(8);
	fpst_send_walker(vector(-509, -268, 52));
	diag(str_printf(NULL, "\nNAV route %d points, raw %d cells, %.2f ms", (long)fpst_route_n, (long)fpst_nav_rawn, (double)fpst_nav_search_ms));
	int i;
	for (i = 0; i < fpst_route_n; i++) diag(str_printf(NULL, "\nNAV  pt %d: %.0f %.0f %.0f", (long)i, (double)fpst_route[i].x, (double)fpst_route[i].y, (double)fpst_route[i].z));
	for (i = 0; i < 30; i++) {
		wait(-1);
		diag(str_printf(NULL, "\nNAV t=%d walker %.0f %.0f %.0f  heading for %d of %d", (long)i, (double)fpst_walker.x, (double)fpst_walker.y, (double)fpst_walker.z, (long)fpst_route_at, (long)fpst_route_n));
		if (fpst_route_at >= fpst_route_n) break;
	}
	sys_exit(NULL);
}
