///////////////////////////////////////////////////////////////////////////////
// FPS TEMPLATE - enemies that see, hear, remember, and fight as a squad (fpst_enemy.c)
//
// SENSES
//   Sight   - a cone in front (110 degrees, 75 ft), blocked by walls. Seeing
//             you fills his AWARENESS: fast when you're close, in the middle
//             of his view or moving; slowly far off or crouched.
//   Hearing - your footsteps within 30 ft (running: 60 ft, crouched: 10 ft),
//             half as far through walls. Gunshots are heard 200 ft away.
//   Memory  - where he (or his squad) last saw you, and which way you went.
// ALONE
//   patrol     walks his round, stops and looks around at each point
//   suspicious stops and stares at what he glimpsed or heard
//   search     goes to look where it was, looks around, checks nearby spots
// AS A SQUAD (once one of them is sure he's seen you)
//   call       he shouts: squad mates within 125 ft know where you are
//   cover      the first takes COVER - a spot your line of fire can't reach
//              crouched - then PEEKS out (stands up, or steps aside) to shoot
//   flank      the next ones go round your sides, keeping their distance,
//              to shoot you from where you aren't looking
//   attack     out in the open, in sight: shoots, then looks for cover
//   chase      nobody has seen you for 5 s: they go to where you were last
//              seen, spread out, and search
//   down       shot down - for good
//
// V shows/hides what they sense and plan: sight cones (cut off by walls),
// hearing rings (walk/run), routes, cover spots (square), peek spots (dot),
// flank targets (triangle), shouts (a line to whoever heard), and a red X
// where the squad last saw you.
//
// Use: fpst_patrol_add() points, then fpst_enemy_add(where, facing, first, count).
// Needs fpst_player.c, fpst_nav.c, fpst_combat.c.
///////////////////////////////////////////////////////////////////////////////

var fpst_en_sight     = 900;    // how far he sees (75 ft)
var fpst_en_fov       = 110;    // his view, side to side, in degrees
var fpst_en_hearing   = 360;    // how far he hears you walk (30 ft)
var fpst_en_walk      = 100;    // quants per second
var fpst_en_run       = 230;
var fpst_en_range     = 700;    // shoots from this close (58 ft)
var fpst_en_reaction  = 0.6;    // seconds from spotting you to the first shot
var fpst_en_fire_gap  = 1.0;    // seconds between shots (a pump shotgun)
var fpst_en_damage    = 12;     // per hit (the player's gun does the same to him)
var fpst_en_eye       = 64;     // his eyes above his feet (5 ft 4 in)
var fpst_en_eye_low   = 36;     // ... crouched (3 ft)
var fpst_en_call      = 1500;   // how far his shout carries (125 ft)
var fpst_en_forget    = 5;      // seconds unseen before the squad stops fighting and starts hunting
var fpst_show_senses  = 1;

#define FPST_PATROL     0
#define FPST_SUSPICIOUS 1
#define FPST_SEARCH     2
#define FPST_CHASE      3
#define FPST_ATTACK     4
#define FPST_DOWN       5
#define FPST_COVER      6
#define FPST_FLANK      7

#define FPST_SEE (IGNORE_ME | IGNORE_PASSABLE | IGNORE_SPRITES | IGNORE_FLAG2)

#define FPST_PATROL_MAX 64
VECTOR fpst_patrol[FPST_PATROL_MAX];
int fpst_patrol_n = 0;
function fpst_patrol_add(var x, var y) { if (fpst_patrol_n < FPST_PATROL_MAX) { vec_set(fpst_patrol[fpst_patrol_n], vector(x, y, 0)); fpst_patrol_n++; } }

SOUND* fpst_snd_en_gun   = "shot8.wav";     // a shotgun, and its pump
SOUND* fpst_snd_en_death = "death.ogg";

// ---- the squad's shared knowledge -----------------------------------------------
#define FPST_SQ_MAX 8
ENTITY* fpst_sq_ent[FPST_SQ_MAX];
int     fpst_sq_role[FPST_SQ_MAX];          // 0 not fighting, 1 cover, 2 flank
var     fpst_sq_state[FPST_SQ_MAX];         // (for tests and the display)
var     fpst_sq_has_cover[FPST_SQ_MAX];
VECTOR  fpst_sq_cover[FPST_SQ_MAX];         // the cover spot each has taken
int     fpst_sq_n = 0;
VECTOR  fpst_sq_seen;                       // where the squad last saw the player (feet)
VECTOR  fpst_sq_eye;                        // ... and their eyes
var     fpst_sq_seen_t = -100;              // when (seconds)
var     fpst_sq_call_id = 0;
VECTOR  fpst_sq_call_at;
var     fpst_flank_side = 1;

var fpst_now() { return total_ticks / 16; }
var fpst_sq_fresh(var secs) { return (fpst_now() - fpst_sq_seen_t) < secs; }

ENTITY* fpst_enemy = NULL;              // the first enemy made (for tests)
var fpst_en_state_now = 0;              // (its state, for tests)
var fpst_en_aware_now = 0;

STRING* fpst_state_name(var s)
{
	if (s == FPST_PATROL)     return "patrol";
	if (s == FPST_SUSPICIOUS) return "? suspicious";
	if (s == FPST_SEARCH)     return "searching";
	if (s == FPST_CHASE)      return "! chase";
	if (s == FPST_ATTACK)     return "! attack";
	if (s == FPST_COVER)      return "! cover";
	if (s == FPST_FLANK)      return "! flank";
	return "down";
}
// a state's colour, written into c (blue, green, red)
function fpst_state_color(COLOR* c, var s)
{
	c.blue = 50; c.green = 50; c.red = 255;                                  // fighting: red
	if (s == FPST_PATROL)     { c.blue = 80;  c.green = 220; c.red = 80;  }  // green
	if (s == FPST_SUSPICIOUS) { c.blue = 0;   c.green = 220; c.red = 255; }  // yellow
	if (s == FPST_SEARCH)     { c.blue = 0;   c.green = 150; c.red = 255; }  // orange
	if (s == FPST_DOWN)       { c.blue = 140; c.green = 140; c.red = 140; }  // grey
	if (s == FPST_FLANK)      { c.blue = 255; c.green = 80;  c.red = 200; }  // violet
}

// can he see the player? 0 = no, else how plainly (0..1). Call with me = the enemy.
var fpst_en_sees(var feet, var eye_h)
{
	if (!fpst_player || fpst_health <= 0) return 0;
	VECTOR eye, head, chest;
	vec_set(eye, vector(my.x, my.y, my.z - feet + eye_h));
	vec_set(head, camera.x);                                  // the player's eyes
	vec_set(chest, vector(fpst_player.x, fpst_player.y, (camera.z + fpst_player.z) / 2 - 8));
	var d = vec_dist(eye, head);
	if (d > fpst_en_sight) return 0;
	var off = abs(ang(atan2v(head.y - eye.y, head.x - eye.x) - my.pan));
	if (d > 60 && off > fpst_en_fov / 2) return 0;            // behind him (unless you're touching him)
	var clear = 0;
	if (c_trace(eye, head, FPST_SEE) <= 0) clear = 1;
	else if (c_trace(eye, chest, FPST_SEE) <= 0) clear = 1;
	if (!clear) return 0;
	var close = 1 - d / fpst_en_sight;
	var centre = 1 - 0.5 * off / (fpst_en_fov / 2);
	return maxv(0.05, close * centre);
}

// ---- cover: a spot near 'around' that the squad's last sight of the player can't
// reach when crouched, with a place to shoot from (standing up there, or a step aside)
VECTOR fpst_cv_spot, fpst_cv_peek;
var fpst_cover_find(int slot, VECTOR* around)
{
	VECTOR eye, q, at;
	vec_set(eye, fpst_sq_eye);
	vec_set(at, around);
	var best = 999999, found = 0;
	int ri, ai, k, s;
	for (ri = 1; ri <= 6; ri++) for (ai = 0; ai < 12; ai++) {
		var r = ri * 80, a = ai * 30 + ri * 15;
		int c = fpst_nav_nearest(at.x + cosv(a) * r, at.y + sinv(a) * r);
		if (c < 0) continue;
		var cx = fpst_nav_cx(c), cy = fpst_nav_cy(c), cz = fpst_nav_z[c];
		var dthreat = vec_dist(vector(cx, cy, 0), vector(eye.x, eye.y, 0));
		if (dthreat < 250 || dthreat > 1100) continue;            // not too close to you, not too far to shoot
		var score = vec_dist(vector(cx, cy, 0), vector(at.x, at.y, 0)) + abs(dthreat - 550) * 0.5;
		if (score >= best) continue;
		int taken = 0;                                            // a squad mate's spot already?
		for (k = 0; k < fpst_sq_n; k++) if (k != slot && fpst_sq_has_cover[k])
			if (vec_dist(vector(cx, cy, 0), vector(fpst_sq_cover[k].x, fpst_sq_cover[k].y, 0)) < 96) taken = 1;
		if (taken) continue;
		if (c_trace(eye, vector(cx, cy, cz + 34), FPST_SEE) <= 0) continue;   // crouched: head hidden?
		if (c_trace(eye, vector(cx, cy, cz + 14), FPST_SEE) <= 0) continue;   // ... and legs?
		var ux = -(eye.y - cy) / dthreat, uy = (eye.x - cx) / dthreat;      // sideways to the threat
		var ok = 0;
		for (s = 0; s < 5; s++) {
			var off = 0;
			if (s == 1) off = 40; if (s == 2) off = -40; if (s == 3) off = 72; if (s == 4) off = -72;
			vec_set(q, vector(cx + ux * off, cy + uy * off, cz));
			if (s > 0) {
				int qc = fpst_nav_index(q.x, q.y);
				if (qc < 0) continue;
				if (fpst_nav_state[qc] != 1) continue;
				if (!fpst_nav_straight(cx, cy, q.x, q.y)) continue;
			}
			if (c_trace(vector(q.x, q.y, cz + fpst_en_eye), eye, FPST_SEE) <= 0) { ok = 1; break; }
		}
		if (!ok) continue;
		best = score; found = 1;
		vec_set(fpst_cv_spot, vector(cx, cy, cz));
		vec_set(fpst_cv_peek, q);
	}
	return found;
}

// ---- flanking: a spot off to one side of the player (side +1 / -1), in sight of them
VECTOR fpst_fl_spot;
var fpst_flank_find(var side)
{
	VECTOR eye;
	vec_set(eye, fpst_sq_eye);
	var base = atan2v(my.y - eye.y, my.x - eye.x);
	int i, j;
	for (i = 0; i < 5; i++) for (j = 0; j < 4; j++) {
		var da = 85; if (i == 1) da = 105; if (i == 2) da = 65; if (i == 3) da = 125; if (i == 4) da = 45;
		var r = 450; if (j == 1) r = 350; if (j == 2) r = 550; if (j == 3) r = 280;
		var a = base + side * da;
		int c = fpst_nav_nearest(eye.x + cosv(a) * r, eye.y + sinv(a) * r);
		if (c < 0) continue;
		var cx = fpst_nav_cx(c), cy = fpst_nav_cy(c), cz = fpst_nav_z[c];
		if (c_trace(vector(cx, cy, cz + fpst_en_eye), eye, FPST_SEE) > 0) continue;   // must see you from there
		vec_set(fpst_fl_spot, vector(cx, cy, cz));
		return 1;
	}
	return 0;
}

// is he well round to the side? (at least 50 degrees round you from every fighting squad mate)
var fpst_flank_wide(int slot)
{
	if (!fpst_player) return 0;
	var mine = atan2v(my.y - fpst_player.y, my.x - fpst_player.x);
	int k;
	for (k = 0; k < fpst_sq_n; k++) {
		if (k == slot || fpst_sq_role[k] == 0) continue;
		ENTITY* e = fpst_sq_ent[k];
		if (abs(ang(atan2v(e.y - fpst_player.y, e.x - fpst_player.x) - mine)) < 50) return 0;
	}
	return 1;
}

// which job a newcomer to the fight gets: cover first, then a flanker each side, then cover...
int fpst_pick_role()
{
	int k, nc = 0, nf = 0;
	for (k = 0; k < fpst_sq_n; k++) { if (fpst_sq_role[k] == 1) nc++; if (fpst_sq_role[k] == 2) nf++; }
	if (nc >= nf + 1) return 2;
	return 1;
}

// one shot at the player
function fpst_en_fire(var feet)
{
	VECTOR gun, aim;
	var pd = vec_dist(my.x, fpst_player.x);
	vec_set(gun, vector(my.x + cosv(my.pan) * 20, my.y + sinv(my.pan) * 20, my.z - feet + 50));
	vec_set(aim, vector(fpst_player.x, fpst_player.y, (camera.z + fpst_player.z) / 2));
	var chance = 0.95 - 0.6 * pd / fpst_en_range;             // a shotgun: deadly close, poor far off
	if (fpst_moving == 2) chance -= 0.25; else if (fpst_moving) chance -= 0.1;
	if (fpst_crouching) chance -= 0.1;
	if (random(1) < maxv(0.1, chance)) {
		fpst_player_hurt(fpst_en_damage);
	} else {                                              // a miss: past you, into whatever is behind
		vec_add(aim, vector(random(80) - 40, random(80) - 40, random(50) - 15));
		vec_sub(aim, gun); vec_normalize(aim, 3000); vec_add(aim, gun);
		if (c_trace(gun, aim, FPST_SEE) > 0) vec_set(aim, target);
	}
	fpst_tracer(gun, aim);
	ent_playsound(me, fpst_snd_en_gun, 600);
}

// draw a ring on the floor
function fpst_ring(VECTOR* at, var r, var segs, COLOR* col, var alpha)
{
	VECTOR c; vec_set(c, at);
	int i;
	draw_line3d(vector(c.x + r, c.y, c.z), NULL, 100);
	for (i = 1; i <= segs; i++) draw_line3d(vector(c.x + cosv(i * 360 / segs) * r, c.y + sinv(i * 360 / segs) * r, c.z), col, alpha);
}

// draw his senses
function fpst_en_draw(var feet, var eye_h, var state, var aware, VECTOR* route, int rn, int ra)
{
	COLOR col; fpst_state_color(col, state);
	var fz = my.z - feet + 3;
	VECTOR eye, p;
	vec_set(eye, vector(my.x, my.y, my.z - feet + eye_h));
	// the sight cone: rays from his eyes, stopped by walls, drawn on the floor
	int i, rays = 22;
	draw_line3d(vector(my.x, my.y, fz), NULL, 100);
	for (i = 0; i <= rays; i++) {
		var a = my.pan - fpst_en_fov / 2 + fpst_en_fov * i / rays;
		var len = fpst_en_sight;
		vec_set(p, vector(eye.x + cosv(a) * len, eye.y + sinv(a) * len, eye.z));
		if (c_trace(eye, p, FPST_SEE) > 0) len = vec_dist(vector(eye.x, eye.y, 0), vector(target.x, target.y, 0));
		draw_line3d(vector(my.x + cosv(a) * len, my.y + sinv(a) * len, fz), col, 70);
	}
	draw_line3d(vector(my.x, my.y, fz), col, 70);
	// hearing: walking (inner ring) and running (outer ring)
	fpst_ring(vector(my.x, my.y, fz), fpst_en_hearing, 40, col, 45);
	fpst_ring(vector(my.x, my.y, fz), fpst_en_hearing * 2, 40, col, 20);
	// where he's going
	if (ra < rn) {
		draw_line3d(vector(my.x, my.y, fz + 3), NULL, 100);
		for (i = ra; i < rn; i++) draw_line3d(vector(route[i].x, route[i].y, route[i].z + 6), col, 60);
	}
	// above his head: what he's doing, and his awareness
	vec_set(p, vector(my.x, my.y, my.z - feet + eye_h + 26));
	if (vec_to_screen(p, camera)) {
		STRING* s = fpst_state_name(state);
		draw_text(s, p.x - str_len(s) * 4, p.y - 40, col);
		// awareness: a thin bar under the health bar
		draw_quad(NULL, vector(p.x - 25, p.y + 8, 0), NULL, vector(50, 3, 0), NULL, vector(30, 30, 30), 70, 0);
		if (aware > 0) draw_quad(NULL, vector(p.x - 25, p.y + 8, 0), NULL, vector(aware / 2, 3, 0), NULL, col, 90, 0);
	}
}

// his health over his head: a bar that shrinks as he's hit, and the number left
function fpst_en_health_draw(var feet)
{
	VECTOR p;
	vec_set(p, vector(my.x, my.y, my.z - feet + 90));
	if (!vec_to_screen(p, camera)) return;
	var hp = clamp(my.fpst_hp, 0, 100);
	COLOR c; c.blue = 40; c.green = 200; c.red = 40;           // green, turning yellow then red as it drops
	if (hp < 60) { c.green = 200; c.red = 230; }
	if (hp < 30) { c.green = 50;  c.red = 230; }
	draw_quad(NULL, vector(p.x - 25, p.y, 0), NULL, vector(50, 6, 0), NULL, vector(20, 20, 60), 80, 0);
	if (hp > 0) draw_quad(NULL, vector(p.x - 25, p.y, 0), NULL, vector(hp / 2, 6, 0), NULL, c, 95, 0);
	STRING* n = str_printf(NULL, "%d", (long)hp);
	draw_text(n, p.x - str_len(n) * 4, p.y - 20, c);
}

// the squad's shared mark: a red X where they last saw you
function fpst_squad_draw()
{
	VECTOR f;
	while (1) {
		if (fpst_show_senses && fpst_sq_fresh(30)) {
			var a = 70; if (!fpst_sq_fresh(fpst_en_forget)) a = 30;
			var x = fpst_sq_seen.x, y = fpst_sq_seen.y, z = fpst_sq_seen.z;
			vec_set(f, vector(x, y, z - 200));
			if (c_trace(fpst_sq_seen, f, IGNORE_PASSABLE | IGNORE_FLAG2 | IGNORE_SPRITES) > 0) z = target.z + 3;
			draw_line3d(vector(x - 24, y - 24, z), NULL, 100); draw_line3d(vector(x + 24, y + 24, z), vector(40, 40, 255), a);
			draw_line3d(vector(x - 24, y + 24, z), NULL, 100); draw_line3d(vector(x + 24, y - 24, z), vector(40, 40, 255), a);
		}
		wait(1);
	}
}

action fpst_enemy_act()
{
	set(my, FLAG2);
	VECTOR mn, mx;
	vec_for_min(mn, me); vec_for_max(mx, me);
	var s = 72 / maxv(mx.z - mn.z, 0.01);                     // 6 ft tall
	my.scale_x = s; my.scale_y = s; my.scale_z = s;
	wait(1);                                                  // (the engine sets the box on the first frame; skill1-3 are set after ent_create)
	int pfirst = my.skill1, pcount = my.skill2, slot = my.skill3;
	c_setminmax(me);
	my.min_x = -14; my.min_y = -14; my.max_x = 14; my.max_y = 14;
	var feet = -my.min_z;
	my.min_z += fpst_nav_stair;
	var top_stand = my.max_z;
	my.fpst_feet = feet; my.fpst_tall = 72;                   // his shape, for the player's bullets
	fpst_target_add(me);
	my.fpst_hp = 100;
	VECTOR home; vec_set(home, my.x);
	var home_pan = my.pan;

	VECTOR route[48];
	int rn = 0, ra = 0;                  // route length, the point he heads for
	VECTOR spot;                         // where he's searching / flanking to
	VECTOR last_seen, last_dir;          // memory of the player
	VECTOR look_at;                      // what he turns to face when standing
	var looking = 0;
	VECTOR heard_at, cover, peek, chase_to, call_from;
	var state = FPST_PATROL, state_t = 0, aware = 0;
	var seen = 0, unseen_t = 99, replan_t = 0, fire_t = 0, shot_anim = 100;
	var hurry = 0, look_base = home_pan, searches = 0, phase = 0;
	var role = 0, side = 1, hide_t = 0, shots = 0, peek_seen = 0, blown = 0, check_t = 0, crouch = 0, called_t = 0;
	int pnext = -1;
	var noise_id = fpst_noise_id, forget = fpst_forget, call_id = fpst_sq_call_id;
	var anim = 0, stuck_t = 0;
	VECTOR stuck_at; vec_set(stuck_at, my.x);

	while (me)
	{
		var dt = minv(time_step / 16, 0.05);
		state_t += dt;
		var heard = 0, join = 0;

		// ---- shot down: fall, and lie there for good
		if (my.fpst_hp <= 0 && state != FPST_DOWN) {
			state = FPST_DOWN; state_t = 0; rn = 0; anim = 0; crouch = 0; my.max_z = top_stand;
			role = 0; fpst_sq_role[slot] = 0; fpst_sq_has_cover[slot] = 0;
			set(my, PASSABLE);
			ent_playsound(me, fpst_snd_en_death, 300);
		}
		if (state == FPST_DOWN) {
			anim = minv(100, anim + 100 * dt);
			ent_animate(me, "death", anim, 0);
			if (fpst_show_senses) {
				vec_set(mn, vector(my.x, my.y, my.z - feet + 40));
				if (vec_to_screen(mn, camera)) { COLOR grey; fpst_state_color(grey, FPST_DOWN); draw_text("down", mn.x - 16, mn.y - 22, grey); }
			}
			fpst_sq_state[slot] = state;
			if (me == fpst_enemy) { fpst_en_state_now = state; fpst_en_aware_now = 0; }
			wait(1);
			continue;
		}
		// the player came back after being shot down: forget them
		if (forget != fpst_forget) {
			forget = fpst_forget; aware = 0; state = FPST_PATROL; state_t = 0; phase = 0; rn = 0; crouch = 0;
			role = 0; fpst_sq_role[slot] = 0; fpst_sq_has_cover[slot] = 0;
			fpst_sq_seen_t = -100; call_id = fpst_sq_call_id;
		}

		var eye_h = fpst_en_eye; if (crouch) eye_h = fpst_en_eye_low;

		// ---- SIGHT
		seen = fpst_en_sees(feet, eye_h);
		if (seen > 0) {
			var rate = 30 + 220 * seen * seen;
			if (fpst_crouching) rate *= 0.5;
			if (fpst_moving) rate *= 1.3;
			if (state >= FPST_SEARCH) rate *= 2;                  // already looking for you
			if (vec_dist(my.x, fpst_player.x) < 150) rate = 1000; // right in front of him
			aware = minv(100, aware + rate * dt);
			vec_set(last_seen, vector(fpst_player.x, fpst_player.y, fpst_player.z));
			vec_set(last_dir, vector(fpst_vel.x, fpst_vel.y, 0));
			unseen_t = 0;
			if (aware >= 100) {                                   // sure of it: the squad knows where you are
				vec_set(fpst_sq_seen, last_seen); vec_set(fpst_sq_eye, camera.x); fpst_sq_seen_t = fpst_now();
			}
		} else {
			unseen_t += dt;
			if (state <= FPST_SUSPICIOUS) aware = maxv(0, aware - 12 * dt);
			if (state == FPST_SEARCH) aware = maxv(30, aware - 4 * dt);   // searching: stays on edge
		}
		// ---- HEARING: footsteps
		var loud = fpst_player_noise();
		if (loud > 0 && fpst_player && fpst_health > 0) {
			var r = fpst_en_hearing * loud;
			var d = vec_dist(my.x, fpst_player.x);
			if (d < r * 1.01) {
				if (c_trace(vector(my.x, my.y, my.z - feet + eye_h), camera.x, FPST_SEE) > 0) r *= 0.5;   // through a wall
				if (d < r) {
					heard = 1;
					var err = d * 0.15;                       // he can only tell roughly where
					vec_set(heard_at, vector(fpst_player.x + random(2 * err) - err, fpst_player.y + random(2 * err) - err, fpst_player.z));
				}
			}
		}
		// ---- HEARING: gunshots
		if (noise_id != fpst_noise_id) {
			noise_id = fpst_noise_id;
			if (vec_dist(my.x, fpst_noise_at) < fpst_noise_range) { heard = 2; vec_set(heard_at, fpst_noise_at); }
		}
		// ---- HEARING: a squad mate's shout
		if (call_id != fpst_sq_call_id) {
			call_id = fpst_sq_call_id;
			if (role == 0 && vec_dist(my.x, fpst_sq_call_at) < fpst_en_call) {
				join = 1; aware = 100; called_t = 1.5; vec_set(call_from, fpst_sq_call_at);
				vec_set(last_seen, fpst_sq_seen);
			}
		}
		// ---- hit by a bullet: now he knows where you are
		if (my.fpst_hit) {
			my.fpst_hit = 0;
			aware = 100;
			if (fpst_player) {
				vec_set(last_seen, vector(fpst_player.x, fpst_player.y, fpst_player.z));
				vec_set(fpst_sq_seen, last_seen); vec_set(fpst_sq_eye, camera.x); fpst_sq_seen_t = fpst_now();
			}
			if (role == 0) join = 2;
			else if (state == FPST_COVER && phase == 3) { phase = 1; rn = fpst_nav_find(my.x, cover, route, 48); ra = 1; state_t = 0; }   // duck back
			else if (state == FPST_ATTACK) { state = FPST_COVER; phase = 0; role = 1; fpst_sq_role[slot] = 1; }
		}
		if (role == 0 && !join) {
			if (aware >= 100 && state != FPST_CHASE) join = 2;                       // he's sure, by himself
			if (state == FPST_CHASE && (seen > 0 || fpst_sq_fresh(0.3))) join = 2;  // found you again
		}

		// ---- join the fight: pick a job; shout if he found you himself
		if (join) {
			role = fpst_pick_role();
			if (role == 2) { side = fpst_flank_side; fpst_flank_side = -fpst_flank_side; state = FPST_FLANK; }
			else state = FPST_COVER;
			fpst_sq_role[slot] = role;
			phase = 0; state_t = 0; rn = 0; crouch = 0;
			if (join == 2) { vec_set(fpst_sq_call_at, my.x); fpst_sq_call_id++; call_id = fpst_sq_call_id; }
		}
		// ---- the squad lost you: go to where you were last seen, spread out, and search
		if ((state == FPST_COVER || state == FPST_FLANK || state == FPST_ATTACK) && !fpst_sq_fresh(fpst_en_forget)) {
			role = 0; fpst_sq_role[slot] = 0; fpst_sq_has_cover[slot] = 0; crouch = 0;
			var sa = slot * 137, sr = 0; if (slot > 0) sr = 120;
			vec_set(chase_to, vector(fpst_sq_seen.x + cosv(sa) * sr, fpst_sq_seen.y + sinv(sa) * sr, fpst_sq_seen.z));
			vec_set(last_seen, fpst_sq_seen);
			state = FPST_CHASE; state_t = 0; rn = 0; replan_t = 0;
		}

		// ---- DECIDE
		if (state == FPST_PATROL) {
			crouch = 0;
			if (aware >= 30)    { state = FPST_SUSPICIOUS; state_t = 0; rn = 0; vec_set(look_at, last_seen); looking = 1; }
			else if (heard == 2) { state = FPST_SEARCH; state_t = 0; vec_set(spot, heard_at); hurry = 1; searches = 1; phase = 0; replan_t = 0; }
			else if (heard)      { state = FPST_SUSPICIOUS; state_t = 0; rn = 0; vec_set(look_at, heard_at); looking = 1; }
			else if (ra >= rn) {
				// at a patrol point: look around a little, then on to the next
				if (phase == 0) { phase = 1; state_t = 0; look_base = my.pan; }
				looking = 0;
				if (state_t > 2.5) {
					phase = 0;
					if (pcount > 0) { pnext = (pnext + 1) % pcount; rn = fpst_nav_find(my.x, fpst_patrol[pfirst + pnext], route, 48); }
					else {                                       // a guard: back to his post, facing his way
						rn = 0;
						if (vec_dist(vector(my.x, my.y, 0), vector(home.x, home.y, 0)) > 24) rn = fpst_nav_find(my.x, home, route, 48);
						look_base = home_pan;
					}
					ra = 1;
					if (rn == 0) { state_t = 0; phase = 1; }
				}
			}
		}
		else if (state == FPST_SUSPICIOUS) {
			if (seen > 0) { vec_set(look_at, last_seen); looking = 1; }
			if (heard) { vec_set(look_at, heard_at); looking = 1; vec_set(spot, heard_at); }
			if (heard == 2)      { state = FPST_SEARCH; state_t = 0; vec_set(spot, heard_at); hurry = 1; searches = 1; phase = 0; replan_t = 0; }
			else if (state_t > 2.5 || (heard && state_t > 1.2)) {
				state = FPST_SEARCH; state_t = 0; vec_set(spot, look_at); hurry = 0; searches = 2; phase = 0; replan_t = 0;
			}
		}
		else if (state == FPST_SEARCH) {
			if (heard) { vec_set(spot, heard_at); phase = 0; if (heard == 2) hurry = 1; }
			if (seen > 0) { vec_set(spot, last_seen); phase = 0; }
			replan_t -= dt;
			if (phase == 0) {                                    // go there
				if (replan_t <= 0) { rn = fpst_nav_find(my.x, spot, route, 48); ra = 1; replan_t = 0.5; phase = 1; state_t = 0; }
			}
			else if (phase == 1) {                               // walking there
				if (ra >= rn) { phase = 2; state_t = 0; look_base = my.pan; }
			}
			else if (phase == 2) {                               // look around
				looking = 0;
				if (state_t > 3) {
					if (searches > 0) {                          // try a spot nearby
						searches--;
						var a = random(360);
						vec_set(spot, vector(spot.x + cosv(a) * 250, spot.y + sinv(a) * 250, spot.z));
						phase = 0; replan_t = 0;
					} else { state = FPST_PATROL; state_t = 0; phase = 0; rn = 0; aware = minv(aware, 20); hurry = 0; }
				}
			}
		}
		else if (state == FPST_CHASE) {
			crouch = 0;
			replan_t -= dt;
			if (rn == 0 && replan_t <= 0) { rn = fpst_nav_find(my.x, chase_to, route, 48); ra = 1; replan_t = 1; }
			if (ra >= rn && replan_t < 0.5) {
				// got there, nobody in sight: search ahead, the way you were going
				vec_set(spot, chase_to);
				if (vec_length(last_dir) > 20) { vec_normalize(last_dir, 240); vec_add(spot, last_dir); }
				state = FPST_SEARCH; state_t = 0; hurry = 1; searches = 2; phase = 0; replan_t = 0;
				aware = 70;                                      // must see you again to fight
			}
		}
		else if (state == FPST_COVER) {
			vec_set(look_at, fpst_sq_seen); looking = 1;
			if (phase == 0) {                                    // find cover
				crouch = 0;
				if (fpst_cover_find(slot, my.x)) {
					vec_set(cover, fpst_cv_spot); vec_set(peek, fpst_cv_peek);
					vec_set(fpst_sq_cover[slot], cover); fpst_sq_has_cover[slot] = 1;
					fpst_nav_avoid_x = fpst_sq_seen.x; fpst_nav_avoid_y = fpst_sq_seen.y; fpst_nav_avoid_r = 300;
					rn = fpst_nav_find(my.x, cover, route, 48); ra = 1;
					fpst_nav_avoid_r = 0;
					phase = 1; state_t = 0; blown = 0;
				} else {                                         // nowhere to hide: fight in the open for a while
					fpst_sq_has_cover[slot] = 0;
					state = FPST_ATTACK; state_t = 0; fire_t = fpst_en_reaction;
				}
			}
			else if (phase == 1) {                               // running to cover
				if (ra >= rn) { phase = 2; state_t = 0; hide_t = 1.2 + random(1.3); check_t = 0; }
				else if (state_t > 8) phase = 0;                 // can't get there
			}
			else if (phase == 2) {                               // hiding
				crouch = 1;
				check_t += dt;
				if (check_t > 1) {                               // does it still hide him from where you are now?
					check_t = 0;
					if (fpst_sq_fresh(1)) if (c_trace(fpst_sq_eye, vector(cover.x, cover.y, cover.z + 34), FPST_SEE) <= 0) phase = 0;
				}
				if (phase == 2 && state_t > hide_t) {            // pop out and shoot
					crouch = 0;
					rn = 0; ra = 0;
					if (vec_dist(peek, cover) > 8) { rn = fpst_nav_find(my.x, peek, route, 48); ra = 1; }
					phase = 3; state_t = 0; shots = 0; peek_seen = 0; fire_t = 0.35;
				}
			}
			else if (phase == 3) {                               // peeking
				crouch = 0;
				if (ra >= rn) {
					if (seen > 0) { peek_seen = 1; if (fpst_player) vec_set(look_at, fpst_player.x); }
					fire_t -= dt;
					var aim_off = 180; if (fpst_player) aim_off = abs(ang(atan2v(fpst_player.y - my.y, fpst_player.x - my.x) - my.pan));
					if (fire_t <= 0 && seen > 0 && aim_off < 12) { fpst_en_fire(feet); shots++; fire_t = fpst_en_fire_gap + random(0.3); shot_anim = 0; }
				}
				if (shots >= 2 || state_t > 3.5) {               // back behind cover
					if (!peek_seen) blown++;
					if (blown >= 2) phase = 0;                   // you've moved: this spot is no use - find another
					else { rn = fpst_nav_find(my.x, cover, route, 48); ra = 1; phase = 1; state_t = 0; }
				}
			}
		}
		else if (state == FPST_FLANK) {
			crouch = 0;
			if (phase == 0) {
				rn = 0;
				if (fpst_flank_find(side)) {
					fpst_nav_avoid_x = fpst_sq_seen.x; fpst_nav_avoid_y = fpst_sq_seen.y; fpst_nav_avoid_r = 450;
					rn = fpst_nav_find(my.x, fpst_fl_spot, route, 48); ra = 1;
					fpst_nav_avoid_r = 0;
					vec_set(spot, fpst_fl_spot);
				}
				if (rn == 0) { role = 1; fpst_sq_role[slot] = 1; state = FPST_COVER; }   // no way round: take cover instead
				phase = 1; state_t = 0;
				if (state == FPST_COVER) phase = 0;
			}
			else if (phase == 1) {
				// there, or already has a clear shot from the side: open fire
				var pd = 99999; if (fpst_player) pd = vec_dist(my.x, fpst_player.x);
				if (ra >= rn || (seen > 0 && pd < fpst_en_range && fpst_flank_wide(slot))) {
					state = FPST_ATTACK; state_t = 0; fire_t = fpst_en_reaction * 0.5; rn = 0;
				}
				else if (state_t > 12) { role = 1; fpst_sq_role[slot] = 1; state = FPST_COVER; phase = 0; }
			}
		}
		else if (state == FPST_ATTACK) {
			rn = 0; crouch = 0;
			if (fpst_player) { vec_set(look_at, fpst_player.x); looking = 1; }
			fire_t -= dt;
			var aim_off = 180; if (fpst_player) aim_off = abs(ang(atan2v(fpst_player.y - my.y, fpst_player.x - my.x) - my.pan));
			if (fire_t <= 0 && seen > 0 && aim_off < 12) { fpst_en_fire(feet); fire_t = fpst_en_fire_gap + random(0.3); shot_anim = 0; }
			// a few seconds in the open, or lost sight of you: take cover (a flanker is done flanking)
			if (state_t > 3.5 || unseen_t > 1) { role = 1; fpst_sq_role[slot] = 1; state = FPST_COVER; phase = 0; state_t = 0; }
		}

		// ---- crouch: a lower body (bullets fly over) and lower eyes
		if (crouch) my.max_z = top_stand - 28; else my.max_z = top_stand;

		// ---- MOVE along the route
		var moving = 0, speed = fpst_en_walk;
		if (state == FPST_CHASE || state == FPST_COVER || state == FPST_FLANK || (state == FPST_SEARCH && hurry)) speed = fpst_en_run;
		if (state == FPST_COVER && phase == 3) speed = fpst_en_walk;   // stepping out to peek
		if (ra < rn) {
			VECTOR to;
			vec_set(to, route[ra]);
			var dx = to.x - my.x, dy = to.y - my.y;
			var dist = vec_dist(vector(to.x, to.y, 0), vector(my.x, my.y, 0));
			if (dist < 12) ra++;
			else {
				my.pan += ang(atan2v(dy, dx) - my.pan) * minv(1, 8 * dt);
				var stepd = minv(dist, speed * dt);
				c_move(me, nullvector, vector(dx / dist * stepd, dy / dist * stepd, 0), IGNORE_PASSABLE | GLIDE);
				moving = 1;
			}
			// stuck (on another body, or a corner)? skip this corner
			stuck_t += dt;
			if (stuck_t > 1) {
				if (vec_dist(my.x, stuck_at) < speed * 0.2) ra++;
				stuck_t = 0; vec_set(stuck_at, my.x);
			}
		} else {
			// standing: turn to what he's looking at, or look around
			var want = my.pan;
			if (looking) want = atan2v(look_at.y - my.y, look_at.x - my.x);
			else if (state == FPST_PATROL || state == FPST_SEARCH) want = look_base + sinv(state_t * 80) * 70;
			var turn = 4; if (state == FPST_ATTACK || state == FPST_COVER) turn = 10;
			my.pan += ang(want - my.pan) * minv(1, turn * dt);
		}
		if (state != FPST_SUSPICIOUS && state != FPST_ATTACK && state != FPST_COVER && moving) looking = 0;

		// ---- stand on the floor
		if (c_trace(my.x, vector(my.x, my.y, my.z - feet - 200), IGNORE_ME | IGNORE_PASSABLE | IGNORE_FLAG2) > 0)
			my.z = target.z + feet;

		// ---- animate
		if (crouch && !moving) ent_animate(me, "crouch", 0, 0);
		else if ((state == FPST_ATTACK || (state == FPST_COVER && phase == 3)) && !moving) {
			shot_anim = minv(100, shot_anim + 300 * dt);
			ent_animate(me, "attack", shot_anim, 0);
		}
		else if (moving) { anim += speed * dt * 0.9; if (speed > fpst_en_walk) ent_animate(me, "run", anim, ANM_CYCLE); else ent_animate(me, "walk", anim, ANM_CYCLE); }
		else             { anim += 2 * time_step;    ent_animate(me, "idle", anim, ANM_CYCLE); }

		// ---- show it
		fpst_en_health_draw(feet);
		if (fpst_show_senses) {
			fpst_en_draw(feet, eye_h, state, aware, route, rn, ra);
			COLOR col; fpst_state_color(col, state);
			if (state == FPST_COVER && phase > 0) {         // his cover spot (square) and where he peeks from (dot)
				draw_line3d(vector(cover.x - 20, cover.y - 20, cover.z + 4), NULL, 100);
				draw_line3d(vector(cover.x + 20, cover.y - 20, cover.z + 4), col, 90);
				draw_line3d(vector(cover.x + 20, cover.y + 20, cover.z + 4), col, 90);
				draw_line3d(vector(cover.x - 20, cover.y + 20, cover.z + 4), col, 90);
				draw_line3d(vector(cover.x - 20, cover.y - 20, cover.z + 4), col, 90);
				draw_point3d(vector(peek.x, peek.y, peek.z + 6), col, 90, 8);
			}
			if (state == FPST_FLANK && phase == 1) {          // where he's flanking to (triangle)
				draw_line3d(vector(spot.x + 28, spot.y, spot.z + 4), NULL, 100);
				draw_line3d(vector(spot.x - 14, spot.y + 24, spot.z + 4), col, 90);
				draw_line3d(vector(spot.x - 14, spot.y - 24, spot.z + 4), col, 90);
				draw_line3d(vector(spot.x + 28, spot.y, spot.z + 4), col, 90);
			}
			if (called_t > 0) {                               // he heard a shout: a line to who shouted
				draw_line3d(vector(call_from.x, call_from.y, call_from.z + 40), NULL, 100);
				draw_line3d(vector(my.x, my.y, my.z + 30), vector(255, 255, 255), 60 * called_t);
			}
		}
		called_t = maxv(0, called_t - dt);
		fpst_sq_state[slot] = state;
		if (me == fpst_enemy) { fpst_en_state_now = state; fpst_en_aware_now = aware; }
		wait(1);
	}
}

// place an enemy that walks patrol points first..first+count-1 (count 0 = guards his spot)
ENTITY* fpst_enemy_add(VECTOR* at, var pan, int first, int count)
{
	ENTITY* e = ent_create("enemy.mdl", at, fpst_enemy_act);
	e.pan = pan;
	e.skill1 = first; e.skill2 = count;
	e.skill3 = fpst_sq_n;
	fpst_sq_ent[fpst_sq_n] = e;
	if (fpst_sq_n < FPST_SQ_MAX - 1) fpst_sq_n++;
	if (!fpst_enemy) fpst_enemy = e;
	return e;
}

function fpst_enemy_keys()
{
	var was_v = 0;
	fpst_squad_draw();
	while (1) {
		if (key_v && !was_v) fpst_show_senses = !fpst_show_senses;
		was_v = key_v;
		wait(1);
	}
}
