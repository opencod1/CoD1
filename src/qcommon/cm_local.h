/*
 * cm_local.h -- private to the collision system, cm_*.c
 */

#ifndef __CM_LOCAL_H__
#define __CM_LOCAL_H__

#include "qcommon.h"
#include "qfiles.h"
#include "cm_patch_local.h"

/* a and b mean different things for patches and terrain:
 *   isTerrain == 0  -- a curved patch:  a = width, b = height, and the vertex
 *                      run starts at collisionVerts[secondIndex].
 *   isTerrain != 0  -- a terrain patch: a = vertex count, b = index count,
 *                      vertices at collisionVerts[firstIndex] and indices at
 *                      collisionIndexes[secondIndex].
 */
typedef struct dcollisionsurface_t {
	short materialIndex;
	byte isTerrain;
	short a;
	short b;
	int firstIndex;
	int secondIndex;
} dcollisionsurface_t;

/*
=============================================================================

						IN-MEMORY COLLISION RECORDS

=============================================================================
*/

typedef struct cbrushside_t {
	cplane_t        *plane;
	int shaderNum;
} cbrushside_t;

typedef struct cbrush_t {
	int contents;
	vec3_t mins;
	vec3_t maxs;
	int numsides;                   /* non-axial sides only */
	cbrushside_t    *sides;
	int checkcount;                 /* to avoid repeated testings */
	short axialShaderNum[6];      /* [0..2] mins planes, [3..5] maxs */
} cbrush_t;

/*
 * The "surface" fields index cm.leafsurfaces, which in turn indexes
 * cm.patches.
 */
typedef struct cLeaf_t {
	short cluster;
	short area;
	int firstLeafBrush;
	unsigned short numLeafBrushes;
	unsigned short firstLeafSurface;
	unsigned short numLeafSurfaces;
	short cellnum;
} cLeaf_t;

typedef struct cmodel_t {
	vec3_t mins;
	vec3_t maxs;
	cLeaf_t leaf;                   /* submodels are a single leaf */
} cmodel_t;

/*
 * Negative children are -(leafnum + 1).
 */
typedef struct cNode_t {
	cplane_t        *plane;
	short children[2];
} cNode_t;

typedef struct cArea_t {
	int floodnum;
	int floodvalid;
} cArea_t;

/*
 * Exactly one of pc/tc is non-NULL.
 */
typedef struct cPatch_t {
	int checkcount;
	int shaderNum;
	int contents;
	vec3_t mins;
	vec3_t maxs;
	patchCollide_t  *pc;            /* curved patch, or NULL */
	struct terrainCollide_t *tc;    /* terrain, or NULL */
} cPatch_t;

typedef struct leafList_t {
	int count;
	int maxcount;
	qboolean overflowed;
	int             *list;
	vec3_t bounds[2];
	int lastLeaf;
	void ( *storeLeafs )( struct leafList_t *ll, int nodenum );
} leafList_t;

/*
 * Used for oriented capsule collision detection
 */
typedef struct sphere_t {
	qboolean use;
	float radius;
	float halfheight;
	vec3_t offset;
	vec3_t extents;
} sphere_t;

typedef struct traceWork_t {
	vec3_t start;
	vec3_t end;
	vec3_t delta;
	float deltaLengthSquared;
	vec3_t mins;
	vec3_t maxs;
	vec3_t offsets[8];
	float maxsSum;
	vec3_t bounds[2];
	int contents;
	qboolean isPoint;
	trace_t trace;
	sphere_t sphere;
} traceWork_t;

/*
=============================================================================

						COLLISION GLOBALS

	All of these live in one clipMap_t, which CM_LoadMap clears.

=============================================================================
*/

#define MAX_SUBMODELS       512     /* the last two are the box models */
#define CM_MAX_WORLD_SECTORS    1024

typedef struct worldSector_t {
	int axis;                               /* 0 = x, 1 = y */
	int staticModelContents;
	int sightStaticModelContents;           /* big models only */
	int entityContents;
	float dist;                             /* split plane */
	struct svEntity_t       *entities;
	struct cmStaticModel_t *staticModels;
	struct worldSector_t    *parent;        /* also the free list link */
	struct worldSector_t    *children[2];   /* [0] above, [1] below */
} worldSector_t;

#define BOX_MODEL_HANDLE    511
#define CAPSULE_MODEL_HANDLE 510

/* a static model record, linked into the world sectors (cm_world.c) */
typedef struct cmStaticModel_t {
	struct XModel_s         *model;
	vec3_t                  origin;
	vec3_t                  inverseAxis[3];
	struct cmStaticModel_t  *next;
	vec3_t                  linkMins;
	vec3_t                  linkMaxs;
	qboolean                isBig;          /* blocks sight traces */
} cmStaticModel_t;

typedef struct {
	char                    name[MAX_QPATH];
	int                     numStaticModels;
	struct cmStaticModel_t *staticModels;
	int                     numShaders;
	dshader_t            *shaders;
	int                     numBrushSides;
	cbrushside_t           *brushsides;
	int                     numPlanes;
	cplane_t               *planes;
	int                     numNodes;
	cNode_t                *nodes;
	int                     numLeafs;
	cLeaf_t                *leafs;
	int                     numLeafBrushes;
	int                    *leafbrushes;
	int                     numLeafSurfaces;
	int                    *leafsurfaces;
	int                     numSubModels;
	cmodel_t               *cmodels;
	int                     numBrushes;
	cbrush_t               *brushes;
	int                     numClusters;
	int                     clusterBytes;
	byte                   *visibility;
	qboolean                vised;
	int                     numEntityChars;
	char                   *entityString;
	int                     numAreas;
	cArea_t                *areas;
	int                    *areaPortals;
	int                     numPatches;
	cPatch_t               *patches;
	int                     floodvalid;
	int                     checkcount;
	float                   worldMins[3];
	float                   worldMaxs[3];
	cbrush_t               *box_brush;
	cmodel_t                box_model;
	worldSector_t           sectors;            /* the root */
	worldSector_t          *freeSectors;        /* free-sector list head */
	worldSector_t           listHeadNull;       /* the "no child" sentinel */
	worldSector_t           pool[CM_MAX_WORLD_SECTORS];
} clipMap_t;

extern clipMap_t        cm;
extern byte             *cmod_base;
extern cvar_t           *cm_noCurves;
extern cvar_t           *cm_playerCurveClip;


/*
=============================================================================

						PROTOTYPES

=============================================================================
*/

/* cm_load.c */
cmodel_t *CM_ClipHandleToModel( clipHandle_t handle );
int CM_NumClusters( void );
void CM_InitBoxHull( void );
int CM_TempBoxModelContents( int contents );

/* cm_test.c */
int CM_PointLeafnum_r( const vec3_t p, int num );
void CM_StoreLeafs( leafList_t *ll, int nodenum );
void CM_StoreBrushes( leafList_t *ll, int nodenum );
void CM_BoxLeafnums_r( leafList_t *ll, int nodenum );
int CM_BoxBrushes( const vec3_t mins, const vec3_t maxs,
				   cbrush_t **list, int listsize );
void CM_FloodArea_r( int areaNum, int floodnum );
void CM_FloodAreaConnections( void );

/* cm_patch.c, cm_terrain.c */
/* bounds receives the bounds of the patch */
patchCollide_t *CM_GeneratePatchCollide( int width, int height, int maxError,
										 const vec3_t *points, vec3_t *bounds );
struct terrainCollide_t *CM_GenerateTerrainCollide( int numIndexes, const short *indexes,
								 int numVerts, const vec3_t *points,
								 vec3_t *bounds );

/* cm_world.c */
void CM_ClearWorld( void );

/* cm_staticmodel.c */
void CM_LoadStaticModels( void );

/* universal/com_math.c */
int BoxOnPlaneSide( const vec3_t emins, const vec3_t emaxs, cplane_t *p );

/* cm_staticmodel.c */
void CM_TraceStaticModel( cmStaticModel_t *sm, trace_t *results, const vec3_t start, const vec3_t end, int contentmask );

/* cm_world.c */
void CM_LinkStaticModel( cmStaticModel_t *link );

/* cm_terrain.c */
void CM_TraceThroughTerrainCollide( traceWork_t *tw, struct terrainCollide_t *tc );
qboolean CM_SightTraceThroughTerrainCollide( traceWork_t *tw, struct terrainCollide_t *tc );
qboolean CM_PositionTestInTerrainCollide( traceWork_t *tw, struct terrainCollide_t *tc );

/* cm_patch.c */
void CM_TraceThroughPatchCollide( traceWork_t *tw, const patchCollide_t *pc );
qboolean CM_SightTraceThroughPatchCollide( traceWork_t *tw, const patchCollide_t *pc );
qboolean CM_PositionTestInPatchCollide( traceWork_t *tw, const patchCollide_t *pc );

#endif  /* __CM_LOCAL_H__ */
