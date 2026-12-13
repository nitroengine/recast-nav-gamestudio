// test run: holds forward and logs where the player is
#include <acknex.h>
#include <default.c>
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";
#include "fpst_player.c"
#define PRAGMA_PATH "..\\office";
function main()
{
	level_load("office.wmb"); wait(2);
		ent_create(FPST_PLAYER_MODEL, vector(-509, 372, 60), fpst_player_act);
	wait(32);
	fpst_test_fwd = 1;
	var i;
	for (i = 0; i < 10; i++) {
		diag(str_printf(NULL, "\nTEST t=%d pos %.1f %.1f %.1f vel %.1f %.1f %.1f steps %d ground %d", (long)i, (double)player.x, (double)player.y, (double)player.z, (double)fpst_vel.x, (double)fpst_vel.y, (double)fpst_vel.z, (long)fpst_steps_played, (long)fpst_ground_kind));
		wait(-0.5);
	}
	sys_exit(NULL);
}
