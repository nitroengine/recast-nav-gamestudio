///////////////////////////////////////////////////////////////////////////////
// FPS TEMPLATE - step 2 demo: pathfinding you can see (fpst_navdemo.c)
// A walker (the template's enemy model) goes wherever you point.
//   Left mouse - send the walker to the spot under the crosshair
//   R          - send the walker to you
//   G          - show / hide the walk grid around you
// Yellow line = the route the walker takes (straightened)
// Dim red     = the raw cell-by-cell route A* found, before straightening
///////////////////////////////////////////////////////////////////////////////

#define FPST_ROUTE_MAX 64
VECTOR fpst_route[FPST_ROUTE_MAX];
int fpst_route_n = 0;
int fpst_route_at = 0;               // the point the walker heads for next
VECTOR fpst_goal;
var fpst_show_grid = 1;
ENTITY* fpst_walker = NULL;
var fpst_walker_speed = 120;         // quants per second (about 7 mph: a brisk walk)

function fpst_send_walker(VECTOR* to)
{
	if (!fpst_walker) return;
	vec_set(fpst_goal, to);
	fpst_route_n = fpst_nav_find(fpst_walker.x, fpst_goal, fpst_route, FPST_ROUTE_MAX);
	fpst_route_at = 1;
}

action fpst_walker_act()
{
	fpst_walker = me;
	set(my, FLAG2);                                   // an actor
	VECTOR mn, mx;
	vec_for_min(mn, me); vec_for_max(mx, me);
	var s = 72 / maxv(mx.z - mn.z, 0.01);             // 6 ft tall
	my.scale_x = s; my.scale_y = s; my.scale_z = s;
	wait(1);                                          // the engine sets a new entity's box on its first frame - set ours after
	c_setminmax(me);
	my.min_x = -14; my.min_y = -14; my.max_x = 14; my.max_y = 14;   // a body as wide as the player's (2 ft 4 in), not the arms' reach
	var feet = -my.min_z;
	my.min_z += fpst_nav_stair;                       // like the player: the box floats a step up
	var anim = 0;
	while (me)
	{
		var dt = minv(time_step / 16, 0.05);
		var moving = 0;
		if (fpst_route_at < fpst_route_n)
		{
			VECTOR to;
			vec_set(to, fpst_route[fpst_route_at]);
			var dx = to.x - my.x, dy = to.y - my.y;
			var dist = vec_dist(vector(to.x, to.y, 0), vector(my.x, my.y, 0));   // (dx*dx overflows a var past ~1400 quants)
			if (dist < 10) fpst_route_at++;           // reached this corner: on to the next
			else {
				// turn toward it (quickly, but not instantly) and walk
				var want = atan2v(dy, dx);
				my.pan += ang(want - my.pan) * minv(1, 8 * dt);
				var stepd = minv(dist, fpst_walker_speed * dt);
				c_move(me, nullvector, vector(dx / dist * stepd, dy / dist * stepd, 0), IGNORE_PASSABLE | IGNORE_FLAG2 | GLIDE);
				moving = 1;
			}
		}
		// stand on the floor
		if (c_trace(my.x, vector(my.x, my.y, my.z - feet - 200), IGNORE_ME | IGNORE_PASSABLE | IGNORE_FLAG2) > 0)
			my.z = target.z + feet;
		if (moving) { anim += fpst_walker_speed * dt * 0.9; ent_animate(me, "walk", anim, ANM_CYCLE); }
		else        { anim += 2 * time_step;              ent_animate(me, "idle", anim, ANM_CYCLE); }
		wait(1);
	}
}

// what the crosshair points at, on the floor
var fpst_aim_point(VECTOR* out)
{
	VECTOR dir;
	vec_for_angle(dir, camera.pan);
	vec_scale(dir, 5000);
	vec_add(dir, camera.x);
	if (c_trace(camera.x, dir, IGNORE_PASSABLE | IGNORE_FLAG2 | IGNORE_SPRITES) <= 0) return 0;
	vec_set(out, target);
	return 1;
}

function fpst_navdemo_draw()
{
	while (1)
	{
		if (fpst_show_grid && fpst_player) fpst_nav_draw_grid(fpst_player.x, 600);
		int i;
		// the raw A* route, cell by cell
		if (fpst_nav_rawn > 1) {
			draw_line3d(vector(fpst_nav_cx(fpst_nav_raw[0]), fpst_nav_cy(fpst_nav_raw[0]), fpst_nav_z[fpst_nav_raw[0]] + 3), NULL, 100);
			for (i = 1; i < fpst_nav_rawn; i++)
				draw_line3d(vector(fpst_nav_cx(fpst_nav_raw[i]), fpst_nav_cy(fpst_nav_raw[i]), fpst_nav_z[fpst_nav_raw[i]] + 3), vector(40, 40, 160), 60);
		}
		// the straightened route the walker follows
		if (fpst_route_n > 1) {
			draw_line3d(vector(fpst_route[0].x, fpst_route[0].y, fpst_route[0].z + 6), NULL, 100);
			for (i = 1; i < fpst_route_n; i++) {
				draw_line3d(vector(fpst_route[i].x, fpst_route[i].y, fpst_route[i].z + 6), vector(0, 230, 255), 100);
			}
			for (i = 1; i < fpst_route_n; i++) draw_point3d(vector(fpst_route[i].x, fpst_route[i].y, fpst_route[i].z + 6), vector(0, 230, 255), 100, 6);
		}
		// numbers for the curious
		draw_text(str_printf(NULL, "walk grid: %d cells, built in %d ms    last route: %d corners, found in %.2f ms",
			(long)fpst_nav_count, (long)fpst_nav_build_ms, (long)maxv(fpst_route_n - 2, 0), (double)fpst_nav_search_ms), 10, screen_size.y - 50, COLOR_WHITE);
		wait(1);
	}
}

function fpst_navdemo_input()
{
	var was_click = 0, was_r = 0, was_g = 0;
	VECTOR p;
	while (1)
	{
		if (mouse_left && !was_click) { if (fpst_aim_point(p)) fpst_send_walker(p); }
		if (key_r && !was_r && fpst_player) fpst_send_walker(fpst_player.x);
		if (key_g && !was_g) fpst_show_grid = !fpst_show_grid;
		was_click = mouse_left; was_r = key_r; was_g = key_g;
		wait(1);
	}
}

// start the demo: build the grid from 'start' (where the player will stand), then add the walker
function fpst_navdemo_start(VECTOR* start, VECTOR* walker_at)
{
	VECTOR s, w;
	vec_set(s, start); vec_set(w, walker_at);
	fpst_nav_build(s);                           // runs over several frames
	while (!fpst_nav_ready) {
		draw_text(str_printf(NULL, "building the walk grid... %d cells", (long)fpst_nav_count), 10, screen_size.y - 50, COLOR_WHITE);
		wait(1);
	}
	ent_create("enemy.mdl", w, fpst_walker_act);
	fpst_navdemo_draw();
	fpst_navdemo_input();
}
