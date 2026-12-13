///////////////////////////////////////////////////////////////////////////////
// FPS TEMPLATE - pathfinding (fpst_nav.c)
// Works in ANY level with no setup: no waypoints or nodes to place.
//
// 1. fpst_nav_build(start) walks the level from one spot with collision rays and
//    lays a walk grid over every floor you can reach on foot: 2 ft 8 in cells,
//    kept clear of walls, with enough headroom, steps no higher than a stair.
// 2. fpst_nav_find(from, to, points, max) finds the shortest route on that grid
//    (A* search) and straightens it, so walkers cut across open floor instead
//    of zig-zagging from cell to cell.
//
// Actors (the player, enemies) carry FLAG2, so the grid is built around the
// level only and never around somebody who happened to be standing there.
// One floor per spot: a room stacked over another room is not handled yet.
///////////////////////////////////////////////////////////////////////////////

// ---- settings ---------------------------------------------------------------
var fpst_nav_cell   = 32;     // grid cell size in quants (2 ft 8 in)
var fpst_nav_radius = 16;     // keep this far from walls (half a body + a little)
var fpst_nav_stair  = 16;     // highest step a walker climbs (1 ft 4 in)
var fpst_nav_height = 72;     // headroom needed (6 ft)

// ---- the grid -----------------------------------------------------------------
#define FPST_NAV_N      256           // N x N cells around the start (8,192 quants = 680 ft across)
#define FPST_NAV_CELLS  65536
#define FPST_NAV_HEAP   131072
#define FPST_NAV_TRACE  (IGNORE_PASSABLE | IGNORE_SPRITES | IGNORE_FLAG2)

float fpst_nav_z[FPST_NAV_CELLS];     // floor height of each cell
char  fpst_nav_state[FPST_NAV_CELLS]; // 0 not looked at, 1 walkable, 2 not walkable
int   fpst_nav_links[FPST_NAV_CELLS]; // bit d set = you can walk to neighbour d
var   fpst_nav_ox, fpst_nav_oy;       // world position of cell (0,0)
int   fpst_nav_count = 0;             // walkable cells
var   fpst_nav_ready = 0;             // 1 when the grid is built
var   fpst_nav_build_ms = 0;          // how long building took
var   fpst_nav_search_ms = 0;         // how long the last route search took
// routes keep away from a spot (the player, for flanking): set before fpst_nav_find, r = 0 is off
var   fpst_nav_avoid_x = 0, fpst_nav_avoid_y = 0, fpst_nav_avoid_r = 0;

// the 8 neighbours: E, NE, N, NW, W, SW, S, SE
int fpst_nav_dx[8];
int fpst_nav_dy[8];

function fpst_nav_dirs()
{
	fpst_nav_dx[0] = 1;  fpst_nav_dy[0] = 0;   fpst_nav_dx[1] = 1;  fpst_nav_dy[1] = 1;
	fpst_nav_dx[2] = 0;  fpst_nav_dy[2] = 1;   fpst_nav_dx[3] = -1; fpst_nav_dy[3] = 1;
	fpst_nav_dx[4] = -1; fpst_nav_dy[4] = 0;   fpst_nav_dx[5] = -1; fpst_nav_dy[5] = -1;
	fpst_nav_dx[6] = 0;  fpst_nav_dy[6] = -1;  fpst_nav_dx[7] = 1;  fpst_nav_dy[7] = -1;
}

var fpst_nav_cx(int i) { return fpst_nav_ox + (i % FPST_NAV_N) * fpst_nav_cell; }
var fpst_nav_cy(int i) { return fpst_nav_oy + (i / FPST_NAV_N) * fpst_nav_cell; }

// the cell a world position falls in, or -1 outside the grid
int fpst_nav_index(var x, var y)
{
	int ix = integer((x - fpst_nav_ox) / fpst_nav_cell + 0.5);
	int iy = integer((y - fpst_nav_oy) / fpst_nav_cell + 0.5);
	if (ix < 0 || iy < 0 || ix >= FPST_NAV_N || iy >= FPST_NAV_N) return -1;
	return iy * FPST_NAV_N + ix;
}

// the floor at (x, y), searched from a little above zref; sets fpst_nav_hitz
var fpst_nav_hitz = 0;
var fpst_nav_floor(var x, var y, var zref, var depth)
{
	if (c_trace(vector(x, y, zref + fpst_nav_stair + 8), vector(x, y, zref - depth), FPST_NAV_TRACE) <= 0) return 0;
	fpst_nav_hitz = target.z;
	return 1;
}

// can a body stand here: headroom above, and no wall closer than the radius
var fpst_nav_room(var x, var y, var z)
{
	if (c_trace(vector(x, y, z + 2), vector(x, y, z + fpst_nav_height), FPST_NAV_TRACE) > 0) return 0;
	var h = z + fpst_nav_stair + 8;
	int d;
	for (d = 0; d < 8; d++) {
		var r = fpst_nav_radius; if (d % 2) r *= 0.75;      // corners: the diagonal reaches as far as the sides
		if (c_trace(vector(x, y, h), vector(x + fpst_nav_dx[d] * r, y + fpst_nav_dy[d] * r, h), FPST_NAV_TRACE) > 0) return 0;
	}
	return 1;
}

int fpst_nav_queue[FPST_NAV_CELLS];

// build the walk grid outward from start - call once after the level is loaded,
// before the player and enemies are created. It spreads over a few frames.
function fpst_nav_build(VECTOR* start_at)
{
	VECTOR start;
	vec_set(start, start_at);                  // our own copy: the caller's may be gone after a wait
	fpst_nav_dirs();
	fpst_nav_ready = 0;
	wait(2);                                   // objects created this frame only collide from the next one
	fpst_nav_count = 0;
	int i;
	for (i = 0; i < FPST_NAV_CELLS; i++) { fpst_nav_state[i] = 0; fpst_nav_links[i] = 0; }
	fpst_nav_ox = start.x - (FPST_NAV_N / 2) * fpst_nav_cell;
	fpst_nav_oy = start.y - (FPST_NAV_N / 2) * fpst_nav_cell;
	var t0 = total_ticks;

	int seed = fpst_nav_index(start.x, start.y);
	if (!fpst_nav_floor(start.x, start.y, start.z, 4000)) { diag(str_printf(NULL, "\nfpst_nav: no floor under the start (%.0f %.0f %.0f)", (double)start.x, (double)start.y, (double)start.z)); return; }
	fpst_nav_z[seed] = fpst_nav_hitz;
	if (!fpst_nav_room(start.x, start.y, fpst_nav_hitz)) diag("\nfpst_nav: the start is cramped - building anyway");
	fpst_nav_state[seed] = 1; fpst_nav_count = 1;
	int head = 0, tail = 0;
	fpst_nav_queue[tail] = seed; tail++;

	while (head < tail)
	{
		int c = fpst_nav_queue[head]; head++;
		var cx = fpst_nav_cx(c), cy = fpst_nav_cy(c), cz = fpst_nav_z[c];
		int cix = c % FPST_NAV_N, ciy = c / FPST_NAV_N, d;
		for (d = 0; d < 8; d++)
		{
			if (fpst_nav_links[c] & (1 << d)) continue;                    // already linked from the other side
			int nix = cix + fpst_nav_dx[d], niy = ciy + fpst_nav_dy[d];
			if (nix < 0 || niy < 0 || nix >= FPST_NAV_N || niy >= FPST_NAV_N) continue;
			int n = niy * FPST_NAV_N + nix;
			if (fpst_nav_state[n] == 2) continue;
			var nx = fpst_nav_cx(n), ny = fpst_nav_cy(n);
			if (!fpst_nav_floor(nx, ny, cz, fpst_nav_stair * 3)) continue;  // a drop or a hole
			var nz = fpst_nav_hitz;
			if (abs(nz - cz) > fpst_nav_stair) continue;                    // too high a step
			if (fpst_nav_state[n] == 1 && abs(nz - fpst_nav_z[n]) > 4) continue;   // a different floor at this spot
			// nothing in the way between the two cells: at knee height and at head height
			if (c_trace(vector(cx, cy, cz + fpst_nav_stair + 4), vector(nx, ny, nz + fpst_nav_stair + 4), FPST_NAV_TRACE) > 0) continue;
			if (c_trace(vector(cx, cy, cz + fpst_nav_height - 12), vector(nx, ny, nz + fpst_nav_height - 12), FPST_NAV_TRACE) > 0) continue;
			if (fpst_nav_state[n] == 0) {
				if (!fpst_nav_room(nx, ny, nz)) { fpst_nav_state[n] = 2; continue; }
				fpst_nav_state[n] = 1; fpst_nav_z[n] = nz; fpst_nav_count++;
				fpst_nav_queue[tail] = n; tail++;
			}
			fpst_nav_links[c] |= (1 << d);
			fpst_nav_links[n] |= (1 << ((d + 4) % 8));
		}
		if (head % 400 == 0) wait(1);                                       // keep the game responsive while it builds
	}
	fpst_nav_build_ms = (total_ticks - t0) * 1000 / 16;
	fpst_nav_ready = 1;
	diag(str_printf(NULL, "\nfpst_nav: %d walkable cells in %d ms", (long)fpst_nav_count, (long)fpst_nav_build_ms));
}

// the nearest walkable cell to a world position (within about 7 ft), or -1
int fpst_nav_nearest(var x, var y)
{
	int c = fpst_nav_index(x, y);
	if (c >= 0) if (fpst_nav_state[c] == 1) return c;
	int best = -1, r, ix, iy;
	var bestd = 999999;
	for (r = 1; r <= 3; r++) {
		for (iy = -r; iy <= r; iy++) for (ix = -r; ix <= r; ix++) {
			int n = fpst_nav_index(x + ix * fpst_nav_cell, y + iy * fpst_nav_cell);
			if (n < 0) continue;
			if (fpst_nav_state[n] != 1) continue;
			var d = vec_dist(vector(x, y, 0), vector(fpst_nav_cx(n), fpst_nav_cy(n), 0));
			if (d < bestd) { bestd = d; best = n; }
		}
		if (best >= 0) return best;
	}
	return -1;
}

// can a walker go straight from a to b? Steps along the line through the grid,
// checking every cell it crosses is walkable and joined to the one before.
var fpst_nav_line(var ax, var ay, var bx, var by)
{
	var len = vec_dist(vector(ax, ay, 0), vector(bx, by, 0));
	int steps = integer(len / (fpst_nav_cell * 0.25)) + 1, s;
	int prev = fpst_nav_index(ax, ay);
	if (prev < 0) return 0;
	for (s = 1; s <= steps; s++) {
		var f = s; f /= steps;                                   // (whole numbers would divide to 0)
		int c = fpst_nav_index(ax + (bx - ax) * f, ay + (by - ay) * f);
		if (c < 0) return 0;
		if (c == prev) continue;
		if (fpst_nav_state[c] != 1) return 0;
		int ddx = (c % FPST_NAV_N) - (prev % FPST_NAV_N), ddy = (c / FPST_NAV_N) - (prev / FPST_NAV_N), d, ok = 0;
		for (d = 0; d < 8; d++) if (fpst_nav_dx[d] == ddx && fpst_nav_dy[d] == ddy) { if (fpst_nav_links[prev] & (1 << d)) ok = 1; }
		if (!ok) return 0;
		prev = c;
	}
	return 1;
}

// ... and the same along both sides of the walker's body, so shortcuts don't clip corners
var fpst_nav_straight(var ax, var ay, var bx, var by)
{
	if (!fpst_nav_line(ax, ay, bx, by)) return 0;
	if (fpst_nav_avoid_r > 0) {                         // a shortcut must not cut close past the spot to avoid
		double abx = bx - ax, aby = by - ay, apx = fpst_nav_avoid_x - ax, apy = fpst_nav_avoid_y - ay;
		double L = abx * abx + aby * aby;
		if (L > 1) {
			double t = (apx * abx + apy * aby) / L; if (t < 0) t = 0; if (t > 1) t = 1;
			double qx = ax + abx * t - fpst_nav_avoid_x, qy = ay + aby * t - fpst_nav_avoid_y;
			var dq = sqrt(qx * qx + qy * qy);
			var da = vec_dist(vector(ax, ay, 0), vector(fpst_nav_avoid_x, fpst_nav_avoid_y, 0));
			var db = vec_dist(vector(bx, by, 0), vector(fpst_nav_avoid_x, fpst_nav_avoid_y, 0));
			if (dq < fpst_nav_avoid_r * 0.7 && dq < minv(da, db) - 16) return 0;
		}
	}
	var len = vec_dist(vector(ax, ay, 0), vector(bx, by, 0));
	if (len < 1) return 1;
	var side = fpst_nav_radius * 0.75;
	var ox = -(by - ay) / len * side, oy = (bx - ax) / len * side;
	if (!fpst_nav_line(ax + ox, ay + oy, bx + ox, by + oy)) return 0;
	if (!fpst_nav_line(ax - ox, ay - oy, bx - ox, by - oy)) return 0;
	return 1;
}

// ---- A* search ------------------------------------------------------------------
int fpst_nav_g[FPST_NAV_CELLS];       // cost so far (tenths of a cell)
int fpst_nav_par[FPST_NAV_CELLS];     // where we came from
int fpst_nav_seen[FPST_NAV_CELLS];    // search number that last touched this cell
int fpst_nav_done[FPST_NAV_CELLS];    // search number that finished this cell
int fpst_nav_hc[FPST_NAV_HEAP];       // open list (a binary heap): cell
int fpst_nav_hf[FPST_NAV_HEAP];       //                            and its estimate
int fpst_nav_hn = 0;
int fpst_nav_search = 0;

function fpst_nav_push(int c, int f)
{
	if (fpst_nav_hn >= FPST_NAV_HEAP) return;
	int i = fpst_nav_hn; fpst_nav_hn++;
	while (i > 0) {
		int p = (i - 1) / 2;
		if (fpst_nav_hf[p] <= f) break;
		fpst_nav_hc[i] = fpst_nav_hc[p]; fpst_nav_hf[i] = fpst_nav_hf[p]; i = p;
	}
	fpst_nav_hc[i] = c; fpst_nav_hf[i] = f;
}

int fpst_nav_pop()
{
	int top = fpst_nav_hc[0];
	fpst_nav_hn--;
	int c = fpst_nav_hc[fpst_nav_hn], f = fpst_nav_hf[fpst_nav_hn], i = 0;
	while (1) {
		int k = i * 2 + 1;
		if (k >= fpst_nav_hn) break;
		if (k + 1 < fpst_nav_hn) if (fpst_nav_hf[k + 1] < fpst_nav_hf[k]) k++;
		if (fpst_nav_hf[k] >= f) break;
		fpst_nav_hc[i] = fpst_nav_hc[k]; fpst_nav_hf[i] = fpst_nav_hf[k]; i = k;
	}
	fpst_nav_hc[i] = c; fpst_nav_hf[i] = f;
	return top;
}

int fpst_nav_h(int a, int b)       // distance estimate: 10 per straight cell, 14 per diagonal
{
	int dx = abs((a % FPST_NAV_N) - (b % FPST_NAV_N)), dy = abs((a / FPST_NAV_N) - (b / FPST_NAV_N));
	if (dx > dy) return dx * 10 + dy * 4;
	return dy * 10 + dx * 4;
}

// the raw route, cell by cell (for drawing): filled by fpst_nav_find
#define FPST_NAV_RAW 2048
int fpst_nav_raw[FPST_NAV_RAW];
int fpst_nav_rawn = 0;

// find a route from 'from' to 'to'. Writes up to max points (straightened) into
// pts, from the start to the goal, each on the floor. Returns how many, 0 = no route.
int fpst_nav_find(VECTOR* from, VECTOR* to, VECTOR* pts, int max)
{
	fpst_nav_rawn = 0;
	if (!fpst_nav_ready || max < 2) return 0;
	dtimer();
	int a = fpst_nav_nearest(from.x, from.y), b = fpst_nav_nearest(to.x, to.y);
	if (a < 0 || b < 0) return 0;
	fpst_nav_search++;
	fpst_nav_hn = 0;
	fpst_nav_g[a] = 0; fpst_nav_par[a] = -1; fpst_nav_seen[a] = fpst_nav_search;
	fpst_nav_push(a, fpst_nav_h(a, b));
	int found = 0;
	while (fpst_nav_hn > 0)
	{
		int c = fpst_nav_pop();
		if (fpst_nav_done[c] == fpst_nav_search) continue;
		fpst_nav_done[c] = fpst_nav_search;
		if (c == b) { found = 1; break; }
		int d;
		for (d = 0; d < 8; d++) {
			if (!(fpst_nav_links[c] & (1 << d))) continue;
			int n = c + fpst_nav_dy[d] * FPST_NAV_N + fpst_nav_dx[d];
			if (fpst_nav_done[n] == fpst_nav_search) continue;
			int g = fpst_nav_g[c] + 10; if (d % 2) g = fpst_nav_g[c] + 14;
			if (fpst_nav_avoid_r > 0) {                     // near the spot to avoid: costs more, the closer the dearer
				var ad = vec_dist(vector(fpst_nav_cx(n), fpst_nav_cy(n), 0), vector(fpst_nav_avoid_x, fpst_nav_avoid_y, 0));
				if (ad < fpst_nav_avoid_r) g += integer(40 * (fpst_nav_avoid_r - ad) / fpst_nav_avoid_r);
			}
			if (fpst_nav_seen[n] == fpst_nav_search) if (fpst_nav_g[n] <= g) continue;
			fpst_nav_seen[n] = fpst_nav_search; fpst_nav_g[n] = g; fpst_nav_par[n] = c;
			fpst_nav_push(n, g + fpst_nav_h(n, b));
		}
	}
	if (!found) { fpst_nav_search_ms = dtimer() / 1000; return 0; }

	// the route backwards from the goal
	int c = b;
	while (c >= 0 && fpst_nav_rawn < FPST_NAV_RAW) { fpst_nav_raw[fpst_nav_rawn] = c; fpst_nav_rawn++; c = fpst_nav_par[c]; }
	// reverse it, start first
	int i;
	for (i = 0; i < fpst_nav_rawn / 2; i++) { int t = fpst_nav_raw[i]; fpst_nav_raw[i] = fpst_nav_raw[fpst_nav_rawn - 1 - i]; fpst_nav_raw[fpst_nav_rawn - 1 - i] = t; }

	// straighten: from each corner, jump to the farthest cell still reachable in a straight line
	int n = 0;
	var px = from.x, py = from.y;
	if (!fpst_nav_straight(px, py, fpst_nav_cx(a), fpst_nav_cy(a))) { px = fpst_nav_cx(a); py = fpst_nav_cy(a); }
	vec_set(pts[0], vector(px, py, fpst_nav_z[a])); n = 1;
	var gx = to.x, gy = to.y;                                       // the goal itself, if it can be reached from its cell
	if (!fpst_nav_straight(fpst_nav_cx(b), fpst_nav_cy(b), gx, gy)) { gx = fpst_nav_cx(b); gy = fpst_nav_cy(b); }
	int k = 0;
	while (k < fpst_nav_rawn - 1 && n < max - 1)
	{
		int far = k + 1, j;
		for (j = fpst_nav_rawn - 1; j > k + 1; j--)
			if (fpst_nav_straight(px, py, fpst_nav_cx(fpst_nav_raw[j]), fpst_nav_cy(fpst_nav_raw[j]))) { far = j; break; }
		if (far == fpst_nav_rawn - 1) if (fpst_nav_straight(px, py, gx, gy)) break;   // the goal is in sight
		k = far;
		px = fpst_nav_cx(fpst_nav_raw[k]); py = fpst_nav_cy(fpst_nav_raw[k]);
		vec_set(pts[n], vector(px, py, fpst_nav_z[fpst_nav_raw[k]])); n++;
	}
	vec_set(pts[n], vector(gx, gy, fpst_nav_z[b])); n++;
	fpst_nav_search_ms = dtimer() / 1000;
	return n;
}

// draw the walk grid around a spot (for testing): a dot on every walkable cell
function fpst_nav_draw_grid(VECTOR* around, var range)
{
	if (!fpst_nav_ready) return;
	int r = integer(range / fpst_nav_cell), ix, iy;
	for (iy = -r; iy <= r; iy++) for (ix = -r; ix <= r; ix++) {
		int c = fpst_nav_index(around.x + ix * fpst_nav_cell, around.y + iy * fpst_nav_cell);
		if (c < 0) continue;
		if (fpst_nav_state[c] != 1) continue;
		draw_point3d(vector(fpst_nav_cx(c), fpst_nav_cy(c), fpst_nav_z[c] + 1), vector(60, 200, 60), 70, 3);
	}
}
