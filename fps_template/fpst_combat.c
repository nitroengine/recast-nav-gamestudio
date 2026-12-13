///////////////////////////////////////////////////////////////////////////////
// FPS TEMPLATE - fighting (fpst_combat.c)
// The player's health and gun, and the noises enemies can hear.
//   Left mouse - shoot (9 hits drop an enemy, as 9 of theirs drop you; every shot is heard far away)
// Include after fpst_player.c.
///////////////////////////////////////////////////////////////////////////////
#define PRAGMA_PATH "%EXE_DIR%\\templates\\sounds";

#define fpst_hp  skill90                 // an enemy's health
#define fpst_hit skill91                 // set to 1 when the player's gun hits it

var fpst_health = 100;                   // the player's
var fpst_gun_damage = 12;                // the same as theirs: 9 hits drop either side
var fpst_gun_gap = 0.3;                  // seconds between shots
var fpst_gun_heard = 2400;               // how far a shot is heard (200 ft)
VECTOR fpst_player_start;                // where the player comes back after being shot down
var fpst_forget = 0;                     // goes up when the player comes back: enemies forget them

// a loud noise somewhere (a gunshot): enemies within 'range' hear it
var fpst_noise_id = 0;
VECTOR fpst_noise_at;
var fpst_noise_range = 0;
function fpst_make_noise(VECTOR* at, var range)
{
	vec_set(fpst_noise_at, at);
	fpst_noise_range = range;
	fpst_noise_id++;
}

// how loud the player's feet are right now: 0 still, 1 walking, 2 running, a third when crouched
var fpst_player_noise()
{
	if (fpst_moving == 0) return 0;
	if (fpst_crouching) return 0.33;
	return fpst_moving;
}

SOUND* fpst_snd_gun  = "shot2.wav";      // a plain gunshot
SOUND* fpst_snd_hit  = "hit.wav";
SOUND* fpst_snd_hurt = "damage1.wav";

var fpst_flash = 0;
var fpst_hits_taken = 0;                  // (count, for tests)                      // red screen when hurt, fades out

function fpst_player_hurt(var amount)
{
	if (fpst_health <= 0) return;
	fpst_health = maxv(0, fpst_health - amount);
	fpst_hits_taken++;
	fpst_flash = minv(60, fpst_flash + 35);
	snd_play(fpst_snd_hurt, 60, 0);
}

// a line that shows a bullet's path for a moment
#define FPST_TRACERS 16
VECTOR fpst_tr_a[FPST_TRACERS];
VECTOR fpst_tr_b[FPST_TRACERS];
var fpst_tr_life[FPST_TRACERS];
int fpst_tr_next = 0;
function fpst_tracer(VECTOR* a, VECTOR* b)
{
	vec_set(fpst_tr_a[fpst_tr_next], a);
	vec_set(fpst_tr_b[fpst_tr_next], b);
	fpst_tr_life[fpst_tr_next] = 0.12;
	fpst_tr_next = (fpst_tr_next + 1) % FPST_TRACERS;
}

// things the gun can hit, shaped like a body: an upright tube from the feet to the top of
// the head, a little ahead of the entity's middle (the way it faces) where the model's chest is
#define fpst_feet   skill92               // from the entity's middle down to its feet
#define fpst_tall   skill93               // its height
#define FPST_TARGETS 16
ENTITY* fpst_targets[FPST_TARGETS];
int fpst_target_n = 0;
var fpst_body_radius = 13;                // half a body's width (1 ft 1 in)
var fpst_body_ahead  = 5;                 // the chest and head lean this far ahead of the middle
function fpst_target_add(ENTITY* e) { if (fpst_target_n < FPST_TARGETS) { fpst_targets[fpst_target_n] = e; fpst_target_n++; } }

// how far along the ray (from 'from', unit direction 'dir') it hits e's body, or 0 for a miss
var fpst_ray_body(VECTOR* from, VECTOR* dir, ENTITY* e)
{
	double cx = e.x + cosv(e.pan) * fpst_body_ahead, cy = e.y + sinv(e.pan) * fpst_body_ahead;
	double z0 = e.z - e.fpst_feet, z1 = z0 + e.fpst_tall;
	double ox = from.x, oy = from.y, oz = from.z, dx = dir.x, dy = dir.y, dz = dir.z;
	double hh = dx * dx + dy * dy;
	if (hh < 0.0001) return 0;                                    // straight up or down
	double t = ((cx - ox) * dx + (cy - oy) * dy) / hh;            // where the ray passes closest to the body's axis
	if (t < 0) return 0;
	double qx = ox + dx * t - cx, qy = oy + dy * t - cy;
	double side = qx * qx + qy * qy, r = fpst_body_radius;
	if (side > r * r) return 0;                                    // passes beside him
	double back = sqrt((r * r - side) / hh);         // ... step back to where it enters the tube
	double tin = t - back; if (tin < 0) tin = 0;
	double zin = oz + dz * tin, zmid = oz + dz * t;
	if ((zin < z0 && zmid < z0) || (zin > z1 && zmid > z1)) return 0;   // over his head / under his feet
	return maxv(tin, 0.01);
}

function fpst_shoot()
{
	VECTOR to, gun, dir;
	vec_for_angle(dir, camera.pan);                   // (a unit vector)
	vec_set(to, dir); vec_scale(to, 5000); vec_add(to, camera.x);
	vec_set(gun, vector(10, -6, -8));                 // the gun: a little right of and below the eyes
	vec_rotate(gun, camera.pan);
	vec_add(gun, camera.x);
	// the first wall or object in the way (bodies are checked below, by their shape)
	var wall = 5000;
	if (c_trace(camera.x, to, IGNORE_PASSABLE | IGNORE_SPRITES | IGNORE_FLAG2) > 0) { wall = vec_dist(camera.x, target); vec_set(to, target); }
	// the nearest body in front of that
	ENTITY* struck = NULL;
	int k;
	for (k = 0; k < fpst_target_n; k++) {
		ENTITY* e = fpst_targets[k];
		if (!e) continue;
		if (e.fpst_hp <= 0) continue;
		var d = fpst_ray_body(camera.x, dir, e);
		if (d > 0 && d < wall) { wall = d; struck = e; }
	}
	if (struck) {
		vec_set(to, dir); vec_scale(to, wall); vec_add(to, camera.x);
		struck.fpst_hp -= fpst_gun_damage;
		struck.fpst_hit = 1;
		snd_play(fpst_snd_hit, 70, 0);
	}
	fpst_tracer(gun, to);
	snd_play(fpst_snd_gun, 80, 0);
	fpst_make_noise(camera.x, fpst_gun_heard);
}

function fpst_combat()
{
	var gun_wait = 0, down_t = 0;
	while (1)
	{
		var dt = minv(time_step / 16, 0.05);
		// shoot
		gun_wait -= dt;
		if (mouse_left && gun_wait <= 0 && fpst_health > 0) { fpst_shoot(); gun_wait = fpst_gun_gap; }
		// bullet lines
		int i;
		for (i = 0; i < FPST_TRACERS; i++) if (fpst_tr_life[i] > 0) {
			draw_line3d(fpst_tr_a[i], NULL, 100);
			draw_line3d(fpst_tr_a[i], vector(150, 230, 255), 80);
			draw_line3d(fpst_tr_b[i], vector(150, 230, 255), 80);
			fpst_tr_life[i] -= dt;
		}
		// hurt
		if (fpst_flash > 0) {
			draw_quad(NULL, vector(0, 0, 0), NULL, vector(screen_size.x, screen_size.y, 0), NULL, vector(0, 0, 200), fpst_flash, 0);
			fpst_flash -= 80 * dt;
		}
		draw_text(str_printf(NULL, "health %d", (long)fpst_health), 10, screen_size.y - 80, COLOR_WHITE);
		// shot down: a moment, then back to the start
		if (fpst_health <= 0) {
			down_t += dt;
			draw_quad(NULL, vector(0, 0, 0), NULL, vector(screen_size.x, screen_size.y, 0), NULL, vector(0, 0, 90), 50, 0);
			draw_text("you were shot down", screen_size.x / 2 - 70, screen_size.y / 2 - 40, COLOR_WHITE);
			if (down_t > 2.5 && fpst_player) {
				vec_set(fpst_player.x, fpst_player_start);
				vec_set(fpst_vel, nullvector);
				fpst_health = 100;
				fpst_forget++;
				down_t = 0;
			}
		}
		wait(1);
	}
}
