// nitro_nav.dll - Recast/Detour navigation for GameStudio lite-C (Dec 13 2026)
// Recast + Detour + DetourCrowd 1.6.0 (zlib licence, Mikko Mononen) built inside; lite-C sees plain C functions.
// Coordinates: lite-C passes GameStudio world units (quants, z up). Inside, Recast uses y up: rc = (x, z, y),
// the same swap DirectX uses, so model meshes (already in DirectX order) go straight in.
#include <vector>
#include <cmath>
#include <cstring>
#include <cstdio>
#include "Recast.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshBuilder.h"
#include "DetourNavMeshQuery.h"
#include "DetourCrowd.h"

#define API extern "C" __declspec(dllexport)

static std::vector<float> g_verts;     // recast coords
static std::vector<int>   g_tris;
static dtNavMesh*      g_mesh = nullptr;
static dtNavMeshQuery* g_query = nullptr;
static dtCrowd*        g_crowd = nullptr;
// routes can keep away from one spot (flanking round the player): areas near it cost more, the closer the dearer
struct AvoidFilter : public dtQueryFilter {
	float ax = 0, az = 0, ar = 0;     // recast coords (x, z) and radius; ar = 0 is off
	float getCost(const float* pa, const float* pb, const dtPolyRef prevRef, const dtMeshTile* prevTile, const dtPoly* prevPoly,
	              const dtPolyRef curRef, const dtMeshTile* curTile, const dtPoly* curPoly,
	              const dtPolyRef nextRef, const dtMeshTile* nextTile, const dtPoly* nextPoly) const override
	{
		float c = dtQueryFilter::getCost(pa, pb, prevRef, prevTile, prevPoly, curRef, curTile, curPoly, nextRef, nextTile, nextPoly);
		if (ar <= 0) return c;
		float mx = (pa[0] + pb[0]) * 0.5f - ax, mz = (pa[2] + pb[2]) * 0.5f - az;
		float d = sqrtf(mx * mx + mz * mz);
		return d < ar ? c * (1.0f + 4.0f * (ar - d) / ar) : c;
	}
};
static AvoidFilter     g_filter;
static float g_radius = 16, g_height = 72;
static char g_err[256] = "";

static void freeAll()
{
	if (g_crowd) { dtFreeCrowd(g_crowd); g_crowd = nullptr; }
	if (g_query) { dtFreeNavMeshQuery(g_query); g_query = nullptr; }
	if (g_mesh) { dtFreeNavMesh(g_mesh); g_mesh = nullptr; }
}

// game (x, y, z up) <-> recast (x, y up, z)
static inline void toRc(const float* g, float* r) { r[0] = g[0]; r[1] = g[2]; r[2] = g[1]; }
static inline void toGame(const float* r, float* g) { g[0] = r[0]; g[1] = r[2]; g[2] = r[1]; }

API const char* nav_error() { return g_err; }

API void nav_reset() { g_verts.clear(); g_tris.clear(); freeAll(); g_err[0] = 0; }

// raw triangles in game coords: v = x,y,z per vertex, idx = 3 per triangle
API int nav_add_tris(const float* v, int nverts, const int* idx, int ntris)
{
	int base = (int)g_verts.size() / 3;
	for (int i = 0; i < nverts; i++) { float r[3]; toRc(v + i * 3, r); g_verts.insert(g_verts.end(), r, r + 3); }
	for (int i = 0; i < ntris * 3; i++) g_tris.push_back(base + idx[i]);
	return ntris;
}

// minimal ID3DXBaseMesh vtable access (the order is fixed by DirectX 9)
struct MeshVtbl {
	void* QueryInterface; void* AddRef; void* Release; void* DrawSubset;
	unsigned long (__stdcall *GetNumFaces)(void*);
	unsigned long (__stdcall *GetNumVertices)(void*);
	void* GetFVF; void* GetDeclaration;
	unsigned long (__stdcall *GetNumBytesPerVertex)(void*);
	unsigned long (__stdcall *GetOptions)(void*);
	void* GetDevice; void* CloneMeshFVF; void* CloneMesh; void* GetVertexBuffer; void* GetIndexBuffer;
	long (__stdcall *LockVertexBuffer)(void*, unsigned long, void**);
	long (__stdcall *UnlockVertexBuffer)(void*);
	long (__stdcall *LockIndexBuffer)(void*, unsigned long, void**);
	long (__stdcall *UnlockIndexBuffer)(void*);
};

// GameStudio rotation: roll about x, then tilt about y, then pan about z (degrees), like vec_rotate
static void rotate(float* p, float pan, float tilt, float roll)
{
	const float d = 3.14159265f / 180.f;
	float cr = cosf(roll * d), sr = sinf(roll * d), ct = cosf(tilt * d), st = sinf(tilt * d), cp = cosf(pan * d), sp = sinf(pan * d);
	float x = p[0], y = p[1], z = p[2];
	float y1 = y * cr - z * sr, z1 = y * sr + z * cr; y = y1; z = z1;      // roll
	float x1 = x * ct - z * st; z1 = x * st + z * ct; x = x1; z = z1;      // tilt (positive = nose up)
	x1 = x * cp - y * sp; y1 = x * sp + y * cp; x = x1; y = y1;           // pan (positive = turn left)
	p[0] = x; p[1] = y; p[2] = z;
}

// a DirectX mesh from ent_getmesh: placed at pos/angles/scale (level blocks: pass 0,0,0, 0,0,0, 1,1,1)
API int nav_add_mesh(void* mesh, float x, float y, float z, float pan, float tilt, float roll, float sx, float sy, float sz)
{
	if (!mesh) return 0;
	MeshVtbl* vt = *(MeshVtbl**)mesh;
	int nf = (int)vt->GetNumFaces(mesh), nv = (int)vt->GetNumVertices(mesh), stride = (int)vt->GetNumBytesPerVertex(mesh);
	bool idx32 = (vt->GetOptions(mesh) & 1) != 0;                       // D3DXMESH_32BIT
	void* vb = nullptr; void* ib = nullptr;
	if (vt->LockVertexBuffer(mesh, 0x10 /*READONLY*/, &vb) < 0 || !vb) { snprintf(g_err, sizeof g_err, "vertex lock failed"); return 0; }
	if (vt->LockIndexBuffer(mesh, 0x10, &ib) < 0 || !ib) { vt->UnlockVertexBuffer(mesh); snprintf(g_err, sizeof g_err, "index lock failed"); return 0; }
	int base = (int)g_verts.size() / 3;
	for (int i = 0; i < nv; i++) {
		const float* dx = (const float*)((const char*)vb + i * stride);
		float p[3] = { dx[0] * sx, dx[2] * sy, dx[1] * sz };            // DirectX (x, y up, z) -> game (x, y, z up), scaled
		rotate(p, pan, tilt, roll);
		p[0] += x; p[1] += y; p[2] += z;
		float r[3]; toRc(p, r); g_verts.insert(g_verts.end(), r, r + 3);
	}
	for (int i = 0; i < nf * 3; i++) g_tris.push_back(base + (int)(idx32 ? ((const unsigned*)ib)[i] : ((const unsigned short*)ib)[i]));
	vt->UnlockIndexBuffer(mesh); vt->UnlockVertexBuffer(mesh);
	return nf;
}

// one mesh vertex in game world coords (for checking the transform against vec_for_vertex)
API int nav_mesh_vertex(void* mesh, int i, float x, float y, float z, float pan, float tilt, float roll, float sx, float sy, float sz, float* out)
{
	MeshVtbl* vt = *(MeshVtbl**)mesh;
	if (i < 0 || i >= (int)vt->GetNumVertices(mesh)) return 0;
	void* vb = nullptr; if (vt->LockVertexBuffer(mesh, 0x10, &vb) < 0) return 0;
	const float* dx = (const float*)((const char*)vb + i * vt->GetNumBytesPerVertex(mesh));
	float p[3] = { dx[0] * sx, dx[2] * sy, dx[1] * sz };
	rotate(p, pan, tilt, roll);
	out[0] = p[0] + x; out[1] = p[1] + y; out[2] = p[2] + z;
	vt->UnlockVertexBuffer(mesh);
	return 1;
}

// routes found after this keep away from (x, y), radius r (game coords); r = 0 turns it off
API void nav_avoid(float x, float y, float r) { g_filter.ax = x; g_filter.az = y; g_filter.ar = r; }

API int nav_tri_count() { return (int)g_tris.size() / 3; }

// bake the walk map. cell = grid size (quants), radius/height/climb = the walker, slope = steepest walkable (degrees)
API int nav_build(float cell, float radius, float height, float climb, float slope)
{
	freeAll();
	int nv = (int)g_verts.size() / 3, nt = (int)g_tris.size() / 3;
	if (!nt) { snprintf(g_err, sizeof g_err, "no triangles added"); return -1; }
	g_radius = radius; g_height = height;
	rcContext ctx(false);
	rcConfig c; memset(&c, 0, sizeof c);
	c.cs = cell; c.ch = cell * 0.5f;
	c.walkableSlopeAngle = slope;
	c.walkableHeight = (int)ceilf(height / c.ch);
	c.walkableClimb = (int)floorf(climb / c.ch);
	c.walkableRadius = (int)ceilf(radius / c.cs);
	c.maxEdgeLen = (int)(radius * 8 / c.cs);
	c.maxSimplificationError = 1.3f;
	c.minRegionArea = 8 * 8; c.mergeRegionArea = 20 * 20;
	c.maxVertsPerPoly = 6;
	c.detailSampleDist = cell * 6; c.detailSampleMaxError = c.ch;
	rcCalcBounds(g_verts.data(), nv, c.bmin, c.bmax);
	rcCalcGridSize(c.bmin, c.bmax, c.cs, &c.width, &c.height);

	rcHeightfield* hf = rcAllocHeightfield();
	rcCreateHeightfield(&ctx, *hf, c.width, c.height, c.bmin, c.bmax, c.cs, c.ch);
	// walkable = facing up (either winding: GameStudio and Recast disagree on handedness)
	std::vector<unsigned char> areas(nt, 0);
	float cosS = cosf(slope * 3.14159265f / 180.f);
	for (int i = 0; i < nt; i++) {
		const float* a = &g_verts[g_tris[i * 3] * 3]; const float* b = &g_verts[g_tris[i * 3 + 1] * 3]; const float* d = &g_verts[g_tris[i * 3 + 2] * 3];
		float e0[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, e1[3] = { d[0] - a[0], d[1] - a[1], d[2] - a[2] };
		float n[3] = { e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2], e0[0] * e1[1] - e0[1] * e1[0] };
		float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
		if (l > 0 && fabsf(n[1]) / l >= cosS) areas[i] = RC_WALKABLE_AREA;
	}
	rcRasterizeTriangles(&ctx, g_verts.data(), nv, g_tris.data(), areas.data(), nt, *hf, c.walkableClimb);
	rcFilterLowHangingWalkableObstacles(&ctx, c.walkableClimb, *hf);
	rcFilterLedgeSpans(&ctx, c.walkableHeight, c.walkableClimb, *hf);
	rcFilterWalkableLowHeightSpans(&ctx, c.walkableHeight, *hf);
	rcCompactHeightfield* chf = rcAllocCompactHeightfield();
	rcBuildCompactHeightfield(&ctx, c.walkableHeight, c.walkableClimb, *hf, *chf);
	rcFreeHeightField(hf);
	rcErodeWalkableArea(&ctx, c.walkableRadius, *chf);
	rcBuildDistanceField(&ctx, *chf);
	rcBuildRegions(&ctx, *chf, 0, c.minRegionArea, c.mergeRegionArea);
	rcContourSet* cset = rcAllocContourSet();
	rcBuildContours(&ctx, *chf, c.maxSimplificationError, c.maxEdgeLen, *cset);
	rcPolyMesh* pm = rcAllocPolyMesh();
	rcBuildPolyMesh(&ctx, *cset, c.maxVertsPerPoly, *pm);
	rcPolyMeshDetail* dm = rcAllocPolyMeshDetail();
	rcBuildPolyMeshDetail(&ctx, *pm, *chf, c.detailSampleDist, c.detailSampleMaxError, *dm);
	rcFreeCompactHeightfield(chf); rcFreeContourSet(cset);
	int npolys = pm->npolys;
	if (!npolys) { rcFreePolyMesh(pm); rcFreePolyMeshDetail(dm); snprintf(g_err, sizeof g_err, "no walkable ground found (%d triangles)", nt); return 0; }
	for (int i = 0; i < pm->npolys; i++) { if (pm->areas[i] == RC_WALKABLE_AREA) pm->flags[i] = 1; }

	dtNavMeshCreateParams p; memset(&p, 0, sizeof p);
	p.verts = pm->verts; p.vertCount = pm->nverts; p.polys = pm->polys; p.polyAreas = pm->areas; p.polyFlags = pm->flags;
	p.polyCount = pm->npolys; p.nvp = pm->nvp;
	p.detailMeshes = dm->meshes; p.detailVerts = dm->verts; p.detailVertsCount = dm->nverts; p.detailTris = dm->tris; p.detailTriCount = dm->ntris;
	p.walkableHeight = height; p.walkableRadius = radius; p.walkableClimb = climb;
	rcVcopy(p.bmin, pm->bmin); rcVcopy(p.bmax, pm->bmax);
	p.cs = c.cs; p.ch = c.ch; p.buildBvTree = true;
	unsigned char* data = nullptr; int size = 0;
	bool ok = dtCreateNavMeshData(&p, &data, &size);
	rcFreePolyMesh(pm); rcFreePolyMeshDetail(dm);
	if (!ok) { snprintf(g_err, sizeof g_err, "navmesh data failed (too many vertices?)"); return -2; }
	g_mesh = dtAllocNavMesh();
	if (dtStatusFailed(g_mesh->init(data, size, DT_TILE_FREE_DATA))) { dtFree(data); freeAll(); snprintf(g_err, sizeof g_err, "navmesh init failed"); return -3; }
	g_query = dtAllocNavMeshQuery();
	g_query->init(g_mesh, 2048);
	g_filter.setIncludeFlags(0xffff); g_filter.setExcludeFlags(0);
	g_crowd = dtAllocCrowd();
	g_crowd->init(128, radius, g_mesh);
	return npolys;
}

static bool nearest(const float* game, float* rcOut, dtPolyRef* ref)
{
	if (!g_query) return false;
	float r[3]; toRc(game, r);
	float ext[3] = { g_radius * 4, g_height * 2, g_radius * 4 };
	return dtStatusSucceed(g_query->findNearestPoly(r, ext, &g_filter, ref, rcOut)) && *ref;
}

// keep only the walk map you can reach on foot from 'seed' (rooftops and other islands are switched off);
// returns how many areas are kept
API int nav_keep_reachable(const float* seed)
{
	if (!g_mesh) return 0;
	float r[3]; dtPolyRef start = 0;
	if (!nearest(seed, r, &start)) { snprintf(g_err, sizeof g_err, "keep: no walk map near the start spot"); return 0; }
	std::vector<dtPolyRef> stack(1, start), seen;
	std::vector<char> mark;
	const dtNavMesh* m = g_mesh;
	// one tile here: poly index = ref's low bits
	const dtMeshTile* tile = 0; const dtPoly* poly = 0;
	m->getTileAndPolyByRefUnsafe(start, &tile, &poly);
	mark.assign(tile->header->polyCount, 0);
	unsigned salt, it, ip;
	m->decodePolyId(start, salt, it, ip); mark[ip] = 1;
	int kept = 0;
	while (!stack.empty()) {
		dtPolyRef ref = stack.back(); stack.pop_back(); kept++;
		const dtMeshTile* t; const dtPoly* p;
		m->getTileAndPolyByRefUnsafe(ref, &t, &p);
		for (unsigned i = p->firstLink; i != DT_NULL_LINK; i = t->links[i].next) {
			dtPolyRef nb = t->links[i].ref; if (!nb) continue;
			m->decodePolyId(nb, salt, it, ip);
			if (ip < mark.size() && !mark[ip]) { mark[ip] = 1; stack.push_back(nb); }
		}
	}
	dtPolyRef base = m->getPolyRefBase(tile);
	for (int i = 0; i < tile->header->polyCount; i++) g_mesh->setPolyFlags(base | (dtPolyRef)i, mark[i] ? 1 : 0);
	return kept;
}

// closest walkable point; returns 1 if found
API int nav_nearest(const float* p, float* out)
{
	float r[3]; dtPolyRef ref = 0;
	if (!nearest(p, r, &ref)) return 0;
	toGame(r, out); return 1;
}

// a walking route: out gets x,y,z per corner (first = start, last = goal); returns the number of points
API int nav_path(const float* from, const float* to, float* out, int maxPts)
{
	float a[3], b[3]; dtPolyRef ra = 0, rb = 0;
	if (!nearest(from, a, &ra) || !nearest(to, b, &rb)) return 0;
	dtPolyRef polys[512]; int np = 0;
	g_query->findPath(ra, rb, a, b, &g_filter, polys, &np, 512);
	if (!np) return 0;
	if (polys[np - 1] != rb) g_query->closestPointOnPoly(polys[np - 1], b, b, 0);   // goal not reachable: go as near as we can
	std::vector<float> pts(maxPts * 3); int n = 0;
	g_query->findStraightPath(a, b, polys, np, pts.data(), 0, 0, &n, maxPts);
	for (int i = 0; i < n; i++) toGame(&pts[i * 3], out + i * 3);
	return n;
}

// can you walk straight from a to b on the map? 1 = yes
API int nav_clear_line(const float* from, const float* to)
{
	float a[3], b[3]; dtPolyRef ra = 0;
	if (!nearest(from, a, &ra)) return 0;
	toRc(to, b);
	float t = 0, n[3]; dtPolyRef path[64]; int np = 0;
	g_query->raycast(ra, a, b, &g_filter, &t, n, path, &np, 64);
	return t >= 1.0f ? 1 : 0;
}

// the walk map's polygon edges for drawing: out gets x,y,z, x,y,z per line; returns the number of lines
API int nav_edges(float* out, int maxLines)
{
	if (!g_mesh) return 0;
	int n = 0;
	const dtNavMesh* m = g_mesh;
	for (int t = 0; t < m->getMaxTiles(); t++) {
		const dtMeshTile* tile = m->getTile(t);
		if (!tile || !tile->header) continue;
		for (int i = 0; i < tile->header->polyCount; i++) {
			const dtPoly& p = tile->polys[i];
			if (!p.flags) continue;                       // switched off (unreachable)
			for (int j = 0; j < p.vertCount; j++) {
				if (p.neis[j] && !(p.neis[j] & DT_EXT_LINK) && (int)p.neis[j] - 1 < i) continue;   // shared inner edge: draw once
				if (n >= maxLines) return n;
				const float* va = &tile->verts[p.verts[j] * 3];
				const float* vb = &tile->verts[p.verts[(j + 1) % p.vertCount] * 3];
				toGame(va, out + n * 6); toGame(vb, out + n * 6 + 3);
				out[n * 6 + 2] += 2; out[n * 6 + 5] += 2;   // just above the ground
				n++;
			}
		}
	}
	return n;
}

// ---- crowd: Recast walks the bots for you, steering round each other ----
API int nav_crowd_add(const float* p, float speed)
{
	if (!g_crowd) return -1;
	float r[3]; dtPolyRef ref = 0;
	if (!nearest(p, r, &ref)) return -1;
	dtCrowdAgentParams ap; memset(&ap, 0, sizeof ap);
	ap.radius = g_radius; ap.height = g_height;
	ap.maxAcceleration = speed * 8; ap.maxSpeed = speed;
	ap.collisionQueryRange = g_radius * 12; ap.pathOptimizationRange = g_radius * 30;
	ap.separationWeight = 2;
	ap.updateFlags = DT_CROWD_ANTICIPATE_TURNS | DT_CROWD_OPTIMIZE_VIS | DT_CROWD_OPTIMIZE_TOPO | DT_CROWD_OBSTACLE_AVOIDANCE | DT_CROWD_SEPARATION;
	ap.obstacleAvoidanceType = 3;
	return g_crowd->addAgent(r, &ap);
}

API int nav_crowd_go(int id, const float* to)
{
	if (!g_crowd || !g_crowd->getAgent(id) || !g_crowd->getAgent(id)->active) return 0;
	float r[3]; dtPolyRef ref = 0;
	if (!nearest(to, r, &ref)) return 0;
	return g_crowd->requestMoveTarget(id, ref, r) ? 1 : 0;
}

API void nav_crowd_stop(int id) { if (g_crowd) g_crowd->resetMoveTarget(id); }
API void nav_crowd_speed(int id, float speed)
{
	if (!g_crowd || !g_crowd->getAgent(id)) return;
	dtCrowdAgentParams ap = g_crowd->getAgent(id)->params; ap.maxSpeed = speed; ap.maxAcceleration = speed * 8;
	g_crowd->updateAgentParameters(id, &ap);
}
API void nav_crowd_update(float seconds) { if (g_crowd) g_crowd->update(seconds, nullptr); }

// where the bot is now (out: x,y,z) and how fast it moves (vel: x,y,z per second); returns 1 if it exists
API int nav_crowd_get(int id, float* out, float* vel)
{
	if (!g_crowd) return 0;
	const dtCrowdAgent* a = g_crowd->getAgent(id);
	if (!a || !a->active) return 0;
	toGame(a->npos, out);
	if (vel) toGame(a->vel, vel);
	return 1;
}

// distance left to its goal (0 = arrived / no goal)
API float nav_crowd_left(int id)
{
	if (!g_crowd) return 0;
	const dtCrowdAgent* a = g_crowd->getAgent(id);
	if (!a || !a->active || a->targetState == DT_CROWDAGENT_TARGET_NONE) return 0;
	float d[3] = { a->targetPos[0] - a->npos[0], 0, a->targetPos[2] - a->npos[2] };
	return sqrtf(d[0] * d[0] + d[2] * d[2]);
}

API void nav_crowd_remove(int id) { if (g_crowd) g_crowd->removeAgent(id); }
