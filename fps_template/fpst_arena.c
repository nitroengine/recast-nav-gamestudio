///////////////////////////////////////////////////////////////////////////////
// FPS TEMPLATE - the demo arena (fpst_arena.c)
// A walled yard built from Gamestudio's own template models, so the demo runs
// without compiling a level. Your own WED levels work the same - the player and
// (later) the enemies only need solid ground and walls.
// Sizes are in quants (about an inch): 1800 = 150 ft.
///////////////////////////////////////////////////////////////////////////////

#define FPST_ARENA      1800    // the yard's width and depth
#define FPST_WALL_H     192     // 16 ft
#define FPST_BLOCK      "cube.mdl"
#define FPST_BARREL     "Fass1.MDL"

// a plain-coloured skin, made once per colour (red, green, blue 0..255)
#define FPST_MAX_SKINS 16
BMAP* fpst_skins[FPST_MAX_SKINS]; long fpst_skin_key[FPST_MAX_SKINS]; int fpst_nskins = 0;
BMAP* fpst_skin(var r, var g, var b)
{
	long key = (long)r * 65536 + (long)g * 256 + (long)b; int i;   // (long: r * 65536 overflows a var)
	for (i = 0; i < fpst_nskins; i++) if (fpst_skin_key[i] == key) return fpst_skins[i];
	BMAP* bm = bmap_createblack(32, 32, 24);
	COLOR c; c.red = r; c.green = g; c.blue = b;
	bmap_fill(bm, c, 100);
	if (fpst_nskins < FPST_MAX_SKINS) { fpst_skins[fpst_nskins] = bm; fpst_skin_key[fpst_nskins] = key; fpst_nskins++; }
	return bm;
}

// a solid box: centre x/y on the ground, size (x, y, height), turn, colour (0..255)
ENTITY* fpst_block(STRING* model, var x, var y, var sx, var sy, var sz, var pan, var r, var g, var b)
{
	ENTITY* e = ent_create(model, vector(x, y, 0), NULL);
	VECTOR mn, mx;
	vec_for_min(mn, e); vec_for_max(mx, e);
	e.scale_x = sx / maxv(mx.x - mn.x, 0.01);
	e.scale_y = sy / maxv(mx.y - mn.y, 0.01);
	e.scale_z = sz / maxv(mx.z - mn.z, 0.01);
	e.pan = pan;
	e.z = -mn.z * e.scale_z;                         // its bottom on the ground (z = 0)
	set(e, POLYGON);                                 // exact collision
	ent_cloneskin(e);                                // its OWN skin - else every cube would share the last colour set
	ent_setskin(e, fpst_skin(r, g, b), 1);           // a plain colour (the template cube's skin is bright green)
	c_setminmax(e);
	return e;
}

function fpst_crate(var x, var y, var size, var pan)  { fpst_block(FPST_BLOCK, x, y, size, size, size, pan, 150, 110, 60); }
function fpst_barrel(var x, var y)                     { fpst_block(FPST_BARREL, x, y, 30, 30, 42, random(360), 120, 60, 40); }
function fpst_lowwall(var x, var y, var len, var pan) { fpst_block(FPST_BLOCK, x, y, len, 20, 42, pan, 120, 120, 125); }   // 3 ft 6 in: crouch cover
function fpst_pillar(var x, var y)                     { fpst_block(FPST_BLOCK, x, y, 64, 64, FPST_WALL_H, 0, 105, 100, 95); }

function fpst_build_arena()
{
	var h = FPST_ARENA / 2;
	// ground: a thin slab, top at z = 0
	ENTITY* g = fpst_block(FPST_BLOCK, 0, 0, FPST_ARENA + 200, FPST_ARENA + 200, 16, 0, 70, 85, 60);
	g.z -= 16;
	g.fpst_surface = FPST_GRASS;                     // the yard is grass; walls, crates and barrels are stone
	// a paved square in the middle (stone footsteps), 2 quants high - you just walk onto it
	fpst_block(FPST_BLOCK, 0, 0, 640, 640, 2, 0, 150, 145, 138);
	// the four outer walls
	fpst_block(FPST_BLOCK,  h, 0, 24, FPST_ARENA, FPST_WALL_H, 0, 110, 105, 100);
	fpst_block(FPST_BLOCK, -h, 0, 24, FPST_ARENA, FPST_WALL_H, 0, 110, 105, 100);
	fpst_block(FPST_BLOCK, 0,  h, FPST_ARENA, 24, FPST_WALL_H, 0, 110, 105, 100);
	fpst_block(FPST_BLOCK, 0, -h, FPST_ARENA, 24, FPST_WALL_H, 0, 110, 105, 100);

	// tall cover: pillars in two rows
	fpst_pillar(-300, -400); fpst_pillar(-300, 400); fpst_pillar(300, -400); fpst_pillar(300, 400);
	fpst_pillar(0, 0);
	// low walls to crouch behind
	fpst_lowwall(-550, 0, 240, 90);   fpst_lowwall(550, 0, 240, 90);
	fpst_lowwall(0, -600, 300, 0);    fpst_lowwall(0, 600, 300, 0);
	fpst_lowwall(-150, 250, 160, 35); fpst_lowwall(150, -250, 160, 35);
	// crates, some stacked
	fpst_crate(-650, -550, 48, 10); fpst_crate(-600, -550, 48, -5);
	ENTITY* c = fpst_block(FPST_BLOCK, -625, -550, 44, 44, 44, 20, 150, 110, 60); c.z += 48;   // one on top
	fpst_crate(650, 550, 48, 0);   fpst_crate(600, 600, 48, 30);
	fpst_crate(420, -150, 60, 15); fpst_crate(-420, 150, 60, -15);
	fpst_crate(700, -300, 48, 0);  fpst_crate(-700, 300, 48, 0);
	// barrels
	fpst_barrel(-120, -80); fpst_barrel(-90, -110); fpst_barrel(130, 90);
	fpst_barrel(650, -650); fpst_barrel(-650, 650); fpst_barrel(-700, -700);

	// light and sky
	sun_angle.pan = 40; sun_angle.tilt = 55;
	vec_set(sky_color, vector(200, 170, 140));       // (blue, green, red) - a pale evening sky
	camera.clip_far = FPST_ARENA * 2;
}
