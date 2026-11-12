#ifndef __QFILES_H__
#define __QFILES_H__

/*
** qfiles.h: the BSP file format, shared by the collision loader and the renderer
*/

/*
==============================================================================

  .BSP file format

==============================================================================
*/

typedef struct {
	int filelen;
	int fileofs;
} lump_t;

#define BSP_VERSION                 59

#define LUMP_SHADERS                0
#define LUMP_LIGHTMAPS              1
#define LUMP_PLANES                 2
#define LUMP_BRUSHSIDES             3
#define LUMP_BRUSHES                4
#define LUMP_SURFACES               6
#define LUMP_DRAWVERTS              7
#define LUMP_DRAWINDEXES            8
#define LUMP_CULLGROUPS             9
#define LUMP_CULLGROUPINDEXES       10
#define LUMP_PORTALVERTS            11
#define LUMP_OCCLUDERS              12
#define LUMP_OCCLUDERPLANEINDEXES   13
#define LUMP_OCCLUDEREDGES          14
#define LUMP_OCCLUDERINDEXES        15
#define LUMP_AABBTREES              16
#define LUMP_CELLS                  17
#define LUMP_PORTALS                18
#define LUMP_LIGHTINDEXES           19
#define LUMP_NODES                  20
#define LUMP_LEAFS                  21
#define LUMP_LEAFBRUSHES            22
#define LUMP_LEAFSURFACES           23
#define LUMP_COLLISIONSURFACES      24
#define LUMP_COLLISIONVERTS         25
#define LUMP_COLLISIONINDEX         26
#define LUMP_MODELS                 27
#define LUMP_VISIBILITY             28
#define LUMP_ENTITIES               29
#define LUMP_LIGHTS                 30
#define LUMP_LIGHTVISCACHE          32

#define HEADER_LUMPS                33

typedef struct {
	int    ident;
	int    version;

	lump_t lumps[HEADER_LUMPS];
} dheader_t;

typedef struct {
	float mins[3], maxs[3];
	int   firstSurface, numSurfaces;
	int   firstLeafSurface, numLeafSurfaces;
	int   firstLeafBrush, numLeafBrushes;
} dmodel_t;

typedef struct {
	char shader[64];
	int  surfaceFlags;
	int  contentFlags;
} dshader_t;

typedef struct {
	int planeNum;
	int children[2];            /* negative numbers are -(leafs+1), not nodes */
	int mins[3];
	int maxs[3];
} dnode_t;

typedef struct {
	int cluster;
	int area;

	int firstLeafSurface;
	int numLeafSurfaces;

	int firstLeafBrush;
	int numLeafBrushes;

	int cellNum;
	int firstLightIndex;
	int numLights;
} dleaf_t;

typedef struct {
	vec3_t xyz;
	float  st[2];
	float  lightmap[2];
	vec3_t normal;
	byte   color[4];
} drawVert_t;

/* every surface is a triangle soup */
typedef struct {
	short shaderNum;
	short lightmapNum;
	int   firstVert;
	short numVerts;
	short numIndexes;
	int   firstIndex;
} dsurface_t;

/* a static light; its type says which of the params it has */
typedef struct {
	int    type;                /* R_LIGHT_TYPE_* */
	vec3_t color;
	vec3_t position;
	vec3_t direction;
	union {
		struct { float linearAttenuation; } linearPoint;
		struct { float quadraticAttenuation; float constantAttenuation; } customPoint;
		struct { float cutoffCos; int exponent; } spot;
		struct { float quadraticAttenuation; float constantAttenuation; float cutoffCos; int exponent; } customSpot;
	} params;
	byte   unused[0x10];
} bspDiskLight_t;

/* the DPVS cell / portal graph */
typedef struct {
	vec3_t mins;
	vec3_t maxs;
	int    aabbTreeIndex;
	int    firstPortal;
	int    portalCount;
	int    firstCullGroup;
	int    cullGroupCount;
	int    firstOccluder;
	int    occluderCount;
} bspDiskCell_t;

typedef struct {
	int planeIndex;
	int cellIndex;
	int firstPortalVertex;
	int portalVertexCount;
} bspDiskPortal_t;

typedef struct {
	vec3_t mins;
	vec3_t maxs;
	int    firstSurface;
	int    surfaceCount;
} bspDiskCullGroup_t;

typedef struct {
	int   firstPlane;
	short planeCount;
	short edgeCount;
	int   firstEdge;
	int   firstPortalVertex;
	short portalVertexCount;
} bspDiskOccluder_t;

typedef struct {
	byte planeIndex[2];
	byte vertexIndex[2];
} bspDiskOccluderEdge_t;

typedef struct {
	int firstSurface;
	int surfaceCount;
	int childCount;
} bspDiskAabbTree_t;

#endif
