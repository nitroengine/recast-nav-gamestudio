///////////////////////////////////////////////////////////////////////////////
// navtest.c - self-test of nitro_nav.dll: the FPS arena, its Recast walk map,
// one route, three bots crossing the yard. Logs numbers to acklog, saves a picture, quits.
///////////////////////////////////////////////////////////////////////////////
#include <acknex.h>
#include <default.c>
#define PRAGMA_PATH "%EXE_DIR%\\templates\\models";
#define PRAGMA_PATH "..\\fps_template";
#define fpst_surface skill98
#define FPST_GRASS 1
#include "fpst_arena.c"
#include "nitro_nav.h"

STRING* s = "";
function vsay(VECTOR* v) { diag(str_for_num(s, v.x)); diag(", "); diag(str_for_num(s, v.y)); diag(", "); diag(str_for_num(s, v.z)); }
function say(STRING* label, var v) { diag("\n"); diag(label); diag(str_for_num(s, v)); }

// does the DLL put mesh vertices where the engine does? (largest gap over the first 8 vertices)
var mesh_gap(ENTITY* e, var offset)
{
	void* m = ent_getmesh(e, 0, 0);
	if (!m) return -1;
	var worst = 0; int i; VECTOR a, b;
	for (i = 0; i < 8; i++) {
		if (!nav_mesh_vertex(m, i, e.x, e.y, e.z, e.pan, e.tilt, e.roll, e.scale_x, e.scale_y, e.scale_z, nav_c)) break;
		nav_get(a, nav_c);
		vec_for_vertex(b, e, i + offset);
		worst = maxv(worst, vec_dist(a, b));
	}
	return worst;
}

VECTOR route[64];
var route_n = 0;
ENTITY* bot[3];
var bot_id[3];

function main()
{
	video_mode = 9;
	level_load(NULL);
	wait(2);
	fpst_build_arena();
	wait(2);

	// 1. the transform check, on a box turned every way (kept out of the walk map: PASSABLE)
	ENTITY* t = ent_create("cube.mdl", vector(3000, 0, 400), NULL);
	t.scale_x = 2; t.scale_y = 1; t.scale_z = 0.5; t.pan = 30; t.tilt = 20; t.roll = 40;
	set(t, PASSABLE);
	wait(1);
	say("NAVTEST turned box: gap with vertex i+0 = ", mesh_gap(t, 0));
	say("NAVTEST turned box: gap with vertex i+1 = ", mesh_gap(t, 1));

	// 2. bake
	var tris = nav_add_world();
	say("NAVTEST triangles in = ", tris);
	var polys = nav_bake(16, 72, 18);
	say("NAVTEST walk map polygons = ", polys);
	say("NAVTEST walk map edges = ", nav_edge_n);

	// 3. one route: west end to the north-east corner, round the cover
	route_n = nav_route(vector(-750, 0, 0), vector(750, 700, 0), route, 64);
	say("NAVTEST route corners = ", route_n);
	int i;
	for (i = 0; i < route_n; i++) { diag("\n   "); vsay(route[i]); }
	VECTOR inside; nav_snap(vector(0, 0, 500), inside);
	say("NAVTEST straight line west->east blocked by pillar (0 = blocked): ", nav_straight(vector(-200, 0, 0), vector(200, 0, 0)));
	say("NAVTEST straight line in open ground (1 = clear): ", nav_straight(vector(-750, -200, 0), vector(-750, 200, 0)));

	// 4. three bots cross the yard at once
	VECTOR from[3], to[3];
	vec_set(from[0], vector(-750, -600, 0)); vec_set(to[0], vector(750, 600, 0));
	vec_set(from[1], vector(-750,  600, 0)); vec_set(to[1], vector(750, -600, 0));
	vec_set(from[2], vector( 750,    0, 0)); vec_set(to[2], vector(-750, 0, 0));
	for (i = 0; i < 3; i++) {
		bot_id[i] = nav_bot_add(from[i], 200);
		nav_bot_go(bot_id[i], to[i]);
		bot[i] = ent_create("cube.mdl", from[i], NULL);
		bot[i].scale_x = 1; bot[i].scale_y = 1; bot[i].scale_z = 2;
		set(bot[i], PASSABLE | FLAG2 | LIGHT); vec_set(bot[i].blue, vector(0, 0, 255)); bot[i].ambient = 100;
	}
	say("NAVTEST bot ids: ", bot_id[0] * 100 + bot_id[1] * 10 + bot_id[2]);
	say("NAVTEST bot 0 distance to go at start = ", nav_bot_left(bot_id[0]));

	// watch from above for 5 seconds
	camera.x = 0; camera.y = 0; camera.z = 2300; camera.pan = 90; camera.tilt = -90; camera.arc = 70;
	var t0 = total_ticks, shot = 0;
	while (total_ticks - t0 < 16 * 5) {
		nav_frame();
		for (i = 0; i < 3; i++) nav_bot_move(bot[i], bot_id[i], 30);
		nav_draw(vector(255, 220, 0));
		for (i = 0; i + 1 < route_n; i++) {
			draw_line3d(vector(route[i].x, route[i].y, route[i].z + 6), NULL, 100);
			draw_line3d(vector(route[i].x, route[i].y, route[i].z + 6), vector(255, 80, 255), 100);
			draw_line3d(vector(route[i + 1].x, route[i + 1].y, route[i + 1].z + 6), vector(255, 80, 255), 100);
		}
		if (!shot && total_ticks - t0 > 16 * 2.5) { file_for_screen("navshot.jpg", 1); shot = 1; }
		wait(1);
	}
	for (i = 0; i < 3; i++) { say("NAVTEST bot distance left after 5 s = ", nav_bot_left(bot_id[i])); diag(" at "); vsay(bot[i].x); }
	file_for_screen("navshot.jpg", 2);
	diag("\nNAVTEST done\n");
	sys_exit(NULL);
}
