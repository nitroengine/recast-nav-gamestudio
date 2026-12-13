///////////////////////////////////////////////////////////////////////////////
// FPS TEMPLATE - an enemy that sees, hears and remembers (fpst_enemy.c)
//
// SENSES
//   Sight   - a cone in front (110 degrees, 75 ft), blocked by walls. Seeing
//             you fills his AWARENESS: fast when you're close, in the middle
//             of his view or moving; slowly far off or crouched.
//   Hearing - your footsteps within 30 ft (running: 60 ft, crouched: 10 ft),
//             half as far through walls. Gunshots are heard 200 ft away.
//   Memory  - where he last saw you and which way you were going; where he
//             last heard something.
// STATES
//   patrol     walks his round, stops and looks around at each point
//   suspicious stops and stares at what he glimpsed or heard
//   search     goes to look where it was, looks around, checks nearby spots
//   chase      runs to where he last saw you
//   attack     you're in sight and in range: stands and shoots
//   down       shot down; gets up again at his post after a while
//
// Show/hide what he senses: V. On the floor: his sight cone, cut off by walls,
// and two rings - how far he hears you walk (inner) and run (outer). Above his
// head: what he's doing and his awareness.
//
// Use: fpst_patrol_add() his points, then
//      ent_create("enemy.mdl", where, fpst_enemy_act) with skill1/skill2 =
//      first patrol point / how many (set in fpst_enemy_add).
// Needs fpst_player.c, fpst_nav.c, fpst_combat.c.
///////////////////////////////////////////////////////////////////////////////

var fpst_en_sight     = 900;    // how far he sees (75 ft)
var fpst_en_fov       = 110;    // his view, side to side, in degrees
var fpst_en_hearing   = 360;    // how far he hears you walk (30 ft)
var fpst_en_walk      = 100;    // quants per second
var fpst_en_run       = 230;
var fpst_en_range     = 700;    // shoots from this close (58 ft)
var fpst_en_reaction  = 0.6;    // seconds from spotting you to the first shot
var fpst_en_fire_gap  = 0.8;    // seconds between shots
var fpst_en_damage    = 12;
var fpst_en_eye       = 64;     // his eyes above his feet (5 ft 4 in)
var fpst_show_senses  = 1;

#define FPST_PATROL     0
#define FPST_SUSPICIOUS 1
#define FPST_SEARCH     2
#define FPST_CHASE      3
#define FPST_ATTACK     4
#define FPST_DOWN       5

#define FPST_PATROL_MAX 64
VECTOR fpst_patrol[FPST_PATROL_MAX];
int fpst_patrol_n = 0;
function fpst_patrol_add(var x, var y) { if (fpst_patrol_n < FPST_PATROL_MAX) { vec_set(fpst_patrol[fpst_patrol_n], vector(x, y, 0)); fpst_patrol_n++; } }

SOUND* fpst_snd_en_gun   = "shot3.wav";
SOUND* fpst_snd_en_death = "death.ogg";

ENTITY* fpst_enemy = NULL;              // the last enemy made (for tests)
var fpst_en_state_now = 0;              // (its state, for tests)
var fpst_en_aware_now = 0;

STRING* fpst_state_name(var s)
{
	if (s == FPST_PATROL)     return "patrol";
	if (s == FPST_SUSPICIOUS) return "? suspicious";
	if (s == FPST_SEARCH)     return "searching";
	if (s == FPST_CHASE)      return "! chase";
	if (s == FPST_ATTACK)     return "! attack";
	return "down";
}
COLOR* fpst_state_color(var s)
{
	if (s == FPST_PATROL)     return vector(80, 220, 80);
	if (s == FPST_SUSPICIOUS) return vector(0, 220, 255);
	if (s == FPST_SEARCH)     return vector(0, 150, 255);
	if (s == FPST_DOWN)       return vector(140, 140, 140);
	return vector(50, 50, 255);
}

// can he see the player? 0 = no, else how plainly (0..1). Call with me = the enemy.
var fpst_en_sees(var feet)
{
	if (!fpst_player || fpst_health <= 0) return 0;
	VECTOR eye, head, chest;
	vec_set(eye, vector(my.x, my.y, my.z - feet + fpst_en_eye));
	vec_set(head, camera.x);                                  // the player's eyes
	vec_set(chest, vector(fpst_player.x, fpst_player.y, (camera.z + fpst_player.z) / 2 - 8));
	var d = vec_dist(eye, head);
	if (d > fpst_en_sight) return 0;
	var off = abs(ang(atan2v(head.y - eye.y, head.x - eye.x) - my.pan));
	if (d > 60 && off > fpst_en_fov / 2) return 0;            // behind him (unless you're touching him)
	var clear = 0;
	if (c_trace(eye, head,  IGNORE_ME | IGNORE_PASSABLE | IGNORE_SPRITES | IGNORE_FLAG2) <= 0) clear = 1;
	else if (c_trace(eye, chest, IGNORE_ME | IGNORE_PASSABLE | IGNORE_SPRITES | IGNORE_FLAG2) <= 0) clear = 1;
	if (!clear) return 0;
	var close = 1 - d / fpst_en_sight;
	var centre = 1 - 0.5 * off / (fpst_en_fov / 2);
	return maxv(0.05, close * centre);
}

// draw his senses on the floor
function fpst_en_draw(var feet, var state, var aware, VECTOR* route, int rn, int ra)
{
	COLOR* col = fpst_state_color(state);
	var fz = my.z - feet + 3;
	VECTOR eye, p, first;
	vec_set(eye, vector(my.x, my.y, my.z - feet + fpst_en_eye));
	// the sight cone: rays at eye height, stopped by walls, drawn on the floor
	int i, rays = 22;
	draw_line3d(vector(my.x, my.y, fz), NULL, 100);
	for (i = 0; i <= rays; i++) {
		var a = my.pan - fpst_en_fov / 2 + fpst_en_fov * i / rays;
		var len = fpst_en_sight;
		vec_set(p, vector(eye.x + cosv(a) * len, eye.y + sinv(a) * len, eye.z));
		if (c_trace(eye, p, IGNORE_ME | IGNORE_PASSABLE | IGNORE_SPRITES | IGNORE_FLAG2) > 0)
			len = vec_dist(vector(eye.x, eye.y, 0), vector(target.x, target.y, 0));
		draw_line3d(vector(my.x + cosv(a) * len, my.y + sinv(a) * len, fz), col, 70);
	}
	draw_line3d(vector(my.x, my.y, fz), col, 70);
	// hearing: walking (inner ring) and running (outer ring)
	int k;
	for (k = 1; k <= 2; k++) {
		var r = fpst_en_hearing * k, alpha = 45; if (k == 2) alpha = 20;
		draw_line3d(vector(my.x + r, my.y, fz), NULL, 100);
		for (i = 1; i <= 40; i++) draw_line3d(vector(my.x + cosv(i * 9) * r, my.y + sinv(i * 9) * r, fz), col, alpha);
	}
	// where he's going
	if (ra < rn) {
		draw_line3d(vector(my.x, my.y, fz + 3), NULL, 100);
		for (i = ra; i < rn; i++) draw_line3d(vector(route[i].x, route[i].y, route[i].z + 6), col, 60);
	}
	// above his head: what he's doing, and his awareness
	vec_set(p, vector(my.x, my.y, my.z - feet + 90));
	if (vec_to_screen(p, camera)) {
		STRING* s = fpst_state_name(state);
		draw_text(s, p.x - str_len(s) * 4, p.y - 22, col);
		draw_quad(NULL, vector(p.x - 25, p.y, 0), NULL, vector(50, 5, 0), NULL, vector(30, 30, 30), 70, 0);
		if (aware > 0) draw_quad(NULL, vector(p.x - 25, p.y, 0), NULL, vector(aware / 2, 5, 0), NULL, col, 90, 0);
	}
}

action fpst_enemy_act()
{
	fpst_enemy = me;
	set(my, FLAG2);
	VECTOR mn, mx;
	vec_for_min(mn, me); vec_for_max(mx, me);
	var s = 72 / maxv(mx.z - mn.z, 0.01);                     // 6 ft tall
	my.scale_x = s; my.scale_y = s; my.scale_z = s;
	wait(1);                                                  // (the engine sets the box on the first frame; and skill1/2 are set after ent_create)
	int pfirst = my.skill1, pcount = my.skill2;
	c_setminmax(me);
	my.min_x = -14; my.min_y = -14; my.max_x = 14; my.max_y = 14;
	var feet = -my.min_z;
	my.min_z += fpst_nav_stair;
	my.fpst_hp = 100;
	my.fpst_feet = feet; my.fpst_tall = 72; fpst_target_add(me);   // (the gun's body check)
	VECTOR home; vec_set(home, my.x);
	var home_pan = my.pan;

	VECTOR route[32];
	int rn = 0, ra = 0;                  // route length, the point he heads for
	VECTOR spot;                         // where he's searching
	VECTOR last_seen, last_dir;          // memory of the player
	VECTOR look_at;                      // what he turns to face when standing
	var looking = 0;
	VECTOR heard_at;
	var state = FPST_PATROL, state_t = 0, aware = 0;
	var seen = 0, unseen_t = 99, replan_t = 0, fire_t = 0, shot_anim = 100;
	var hurry = 0, look_base = home_pan, searches = 0, phase = 0;
	int pnext = -1;
	var noise_id = fpst_noise_id, forget = fpst_forget;
	var anim = 0, stuck_t = 0;
	VECTOR stuck_at; vec_set(stuck_at, my.x);
	looking = 0;

	while (me)
	{
		var dt = minv(time_step / 16, 0.05);
		state_t += dt;
		var heard = 0;

		// ---- shot down: fall, lie there, get up again at his post
		if (my.fpst_hp <= 0 && state != FPST_DOWN) {
			state = FPST_DOWN; state_t = 0; rn = 0; anim = 0;
			set(my, PASSABLE);
			ent_playsound(me, fpst_snd_en_death, 300);
		}
		if (state == FPST_DOWN) {
			anim = minv(100, anim + 100 * dt);
			ent_animate(me, "death", anim, 0);
			if (state_t > 8) {
				vec_set(my.x, home); my.pan = home_pan;
				reset(my, PASSABLE);
				my.fpst_hp = 100; my.fpst_hit = 0;
				state = FPST_PATROL; state_t = 0; aware = 0; phase = 0;
			}
			if (fpst_show_senses) {
				vec_set(mn, vector(my.x, my.y, my.z - feet + 40));
				if (vec_to_screen(mn, camera)) draw_text("down", mn.x - 16, mn.y - 22, fpst_state_color(FPST_DOWN));
			}
			fpst_en_state_now = state; fpst_en_aware_now = 0;
			wait(1);
			continue;
		}
		// the player came back after being shot down: forget them
		if (forget != fpst_forget) { forget = fpst_forget; aware = 0; state = FPST_PATROL; state_t = 0; phase = 0; rn = 0; }

		// ---- SIGHT
		seen = fpst_en_sees(feet);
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
				if (c_trace(vector(my.x, my.y, my.z - feet + fpst_en_eye), camera.x, IGNORE_ME | IGNORE_PASSABLE | IGNORE_SPRITES | IGNORE_FLAG2) > 0) r *= 0.5;   // through a wall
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
		// ---- hit by a bullet: now he knows where you are
		if (my.fpst_hit) {
			my.fpst_hit = 0;
			aware = 100;
			if (fpst_player) vec_set(last_seen, vector(fpst_player.x, fpst_player.y, fpst_player.z));
			if (state != FPST_ATTACK) { state = FPST_CHASE; state_t = 0; replan_t = 0; }
		}

		// ---- DECIDE
		if (state == FPST_PATROL) {
			if (aware >= 30)    { state = FPST_SUSPICIOUS; state_t = 0; rn = 0; { vec_set(look_at, last_seen); looking = 1; } }
			else if (heard == 2) { state = FPST_SEARCH; state_t = 0; vec_set(spot, heard_at); hurry = 1; searches = 1; phase = 0; replan_t = 0; }
			else if (heard)      { state = FPST_SUSPICIOUS; state_t = 0; rn = 0; { vec_set(look_at, heard_at); looking = 1; } }
			else if (ra >= rn) {
				// at a patrol point: look around a little, then on to the next
				if (phase == 0) { phase = 1; state_t = 0; look_base = my.pan; }
				looking = 0;
				if (state_t > 2.5 || (pcount == 0 && state_t > 0.1)) {
					phase = 0;
					if (pcount > 0) { pnext = (pnext + 1) % pcount; rn = fpst_nav_find(my.x, fpst_patrol[pfirst + pnext], route, 32); }
					else            { rn = fpst_nav_find(my.x, home, route, 32); }
					ra = 1;
					if (rn == 0) state_t = 0;
				}
			}
		}
		else if (state == FPST_SUSPICIOUS) {
			if (seen > 0) { vec_set(look_at, last_seen); looking = 1; }
			if (heard) { { vec_set(look_at, heard_at); looking = 1; } vec_set(spot, heard_at); }
			if (aware >= 100)                    { state = FPST_CHASE; state_t = 0; replan_t = 0; }
			else if (heard == 2)                 { state = FPST_SEARCH; state_t = 0; vec_set(spot, heard_at); hurry = 1; searches = 1; phase = 0; replan_t = 0; }
			else if (state_t > 2.5 || (heard && state_t > 1.2)) {
				state = FPST_SEARCH; state_t = 0; vec_set(spot, look_at); hurry = 0; searches = 2; phase = 0; replan_t = 0;
			}
		}
		else if (state == FPST_SEARCH) {
			if (aware >= 100) { state = FPST_CHASE; state_t = 0; replan_t = 0; }
			else {
				if (heard) { vec_set(spot, heard_at); phase = 0; replan_t = minv(replan_t, 0); if (heard == 2) hurry = 1; }
				if (seen > 0) { vec_set(spot, last_seen); phase = 0; }
				replan_t -= dt;
				if (phase == 0) {                                // go there
					if (replan_t <= 0) { rn = fpst_nav_find(my.x, spot, route, 32); ra = 1; replan_t = 0.5; phase = 1; state_t = 0; }
				}
				else if (phase == 1) {                           // walking there
					if (ra >= rn) { phase = 2; state_t = 0; look_base = my.pan; }
				}
				else if (phase == 2) {                           // look around
					looking = 0;
					if (state_t > 3) {
						if (searches > 0) {                      // try a spot nearby
							searches--;
							var a = random(360);
							vec_set(spot, vector(spot.x + cosv(a) * 250, spot.y + sinv(a) * 250, spot.z));
							phase = 0; replan_t = 0;
						} else { state = FPST_PATROL; state_t = 0; phase = 0; rn = 0; aware = minv(aware, 20); hurry = 0; }
					}
				}
			}
		}
		else if (state == FPST_CHASE) {
			replan_t -= dt;
			var pd = 99999; if (fpst_player) pd = vec_dist(my.x, fpst_player.x);
			if (seen > 0 && pd < fpst_en_range) { state = FPST_ATTACK; state_t = 0; rn = 0; fire_t = fpst_en_reaction; }
			else if (replan_t <= 0 && (seen > 0 || rn == 0)) { rn = fpst_nav_find(my.x, last_seen, route, 32); ra = 1; replan_t = 0.4; }
			else if (ra >= rn && unseen_t > 0.5) {
				// lost you: search ahead, the way you were going
				vec_set(spot, last_seen);
				if (vec_length(last_dir) > 20) { vec_normalize(last_dir, 240); vec_add(spot, last_dir); }
				state = FPST_SEARCH; state_t = 0; hurry = 1; searches = 2; phase = 0; replan_t = 0;
				aware = 70;                                  // must see you again to chase
			}
		}
		else if (state == FPST_ATTACK) {
			rn = 0;
			if (fpst_player) { vec_set(look_at, fpst_player.x); looking = 1; }
			var pd = 99999; if (fpst_player) pd = vec_dist(my.x, fpst_player.x);
			fire_t -= dt;
			var aim_off = 180; if (fpst_player) aim_off = abs(ang(atan2v(fpst_player.y - my.y, fpst_player.x - my.x) - my.pan));
			if (fire_t <= 0 && seen > 0 && aim_off < 12) {
				// shoot: likelier to hit up close, at a standing target
				VECTOR gun, aim;
				vec_set(gun, vector(my.x + cosv(my.pan) * 20, my.y + sinv(my.pan) * 20, my.z - feet + 50));
				vec_set(aim, vector(fpst_player.x, fpst_player.y, (camera.z + fpst_player.z) / 2));
				var chance = 0.85 - 0.4 * pd / fpst_en_range;
				if (fpst_moving == 2) chance -= 0.25; else if (fpst_moving) chance -= 0.1;
				if (fpst_crouching) chance -= 0.1;
				if (random(1) < maxv(0.15, chance)) {
					fpst_player_hurt(fpst_en_damage);
				} else {                                      // a miss: past you, into whatever is behind
					vec_add(aim, vector(random(80) - 40, random(80) - 40, random(50) - 15));
					vec_sub(aim, gun); vec_normalize(aim, 3000); vec_add(aim, gun);
					if (c_trace(gun, aim, IGNORE_ME | IGNORE_PASSABLE | IGNORE_SPRITES | IGNORE_FLAG2) > 0) vec_set(aim, target);
				}
				fpst_tracer(gun, aim);
				ent_playsound(me, fpst_snd_en_gun, 600);
				fire_t = fpst_en_fire_gap + random(0.3);
				shot_anim = 0;
			}
			if (unseen_t > 0.6 || pd > fpst_en_range * 1.3) { state = FPST_CHASE; state_t = 0; replan_t = 0; }
		}

		// ---- MOVE along the route
		var moving = 0, speed = fpst_en_walk;
		if (state == FPST_CHASE || (state == FPST_SEARCH && hurry)) speed = fpst_en_run;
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
			var turn = 4; if (state == FPST_ATTACK) turn = 10;
			my.pan += ang(want - my.pan) * minv(1, turn * dt);
		}
		if (state != FPST_SUSPICIOUS && state != FPST_ATTACK && moving) looking = 0;

		// ---- stand on the floor
		if (c_trace(my.x, vector(my.x, my.y, my.z - feet - 200), IGNORE_ME | IGNORE_PASSABLE | IGNORE_FLAG2) > 0)
			my.z = target.z + feet;

		// ---- animate
		if (state == FPST_ATTACK) {
			shot_anim = minv(100, shot_anim + 300 * dt);
			ent_animate(me, "attack", shot_anim, 0);
		}
		else if (moving) { anim += speed * dt * 0.9; if (speed > fpst_en_walk) ent_animate(me, "run", anim, ANM_CYCLE); else ent_animate(me, "walk", anim, ANM_CYCLE); }
		else             { anim += 2 * time_step;    ent_animate(me, "idle", anim, ANM_CYCLE); }

		if (fpst_show_senses) fpst_en_draw(feet, state, aware, route, rn, ra);
		fpst_en_state_now = state; fpst_en_aware_now = aware;
		wait(1);
	}
}

// place an enemy that walks patrol points first..first+count-1 (count 0 = guards his spot)
ENTITY* fpst_enemy_add(VECTOR* at, var pan, int first, int count)
{
	ENTITY* e = ent_create("enemy.mdl", at, fpst_enemy_act);
	e.pan = pan;
	e.skill1 = first; e.skill2 = count;
	return e;
}

function fpst_enemy_keys()
{
	var was_v = 0;
	while (1) {
		if (key_v && !was_v) fpst_show_senses = !fpst_show_senses;
		was_v = key_v;
		wait(1);
	}
}
