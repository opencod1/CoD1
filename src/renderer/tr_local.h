/*
 * tr_local.h -- the renderer's data structures.
 *
 * trGlobals_t (tr) and backEndState_t (backEnd) hold the renderer's state; the
 * surfaces, nodes, models, lights, entities and draw surfaces they point at
 * are here too.
 */
#ifndef TR_LOCAL_H
#define TR_LOCAL_H

#include "../qcommon/qcommon.h"
#include "../qcommon/qfiles.h"

#include "tr_public.h"
#include "qgl.h"
#include "qgl_constants.h"
#include "../xanim/xanim_local.h"

#define MAX_SHADERS                 4096

#ifdef SINGLEPLAYER
#define MAX_ENTSURFS                8192
#else
#define MAX_ENTSURFS                4096
#endif

#define SHADER_MAX_VERTEXES         8192
#define SHADER_MAX_INDEXES          ( 6 * SHADER_MAX_VERTEXES )

/* a DPVS clip plane: normal/dist, and the byte offsets of the box corner farthest along each axis */
typedef struct {
	float         normal[3];
	float         distance;
	unsigned char sideOffsets[3];
	unsigned char cameraSide;
} dpvsPlane_t;

/* ------------------------------------------------------------------------- *
 *  R_CullLocalBox / R_CullPointAndRadius return values
 * ------------------------------------------------------------------------- */
typedef enum {
	CULL_IN,        /* completely unclipped */
	CULL_CLIP,      /* clipped by one or more planes */
	CULL_OUT        /* completely outside the frustum */
} cullResult_t;

/* ------------------------------------------------------------------------- *
 *  Fog settings.
 * ------------------------------------------------------------------------- */
typedef struct {
	int      mode;             /* GL_LINEAR / GL_EXP */
	int      hint;             /* GL_DONT_CARE ... */
	int      startTime;        /* transition start, ms */
	int      finishTime;       /* transition end, ms */
	float    color[4];         /* RGBA */
	float    start;            /* near */
	float    end;              /* far */
	qboolean useEndForClip;    /* use the 'far' value for the far clipping plane */
	float    density;
	qboolean registered;       /* has this fog been set up? */
	qboolean drawsky;          /* draw skybox */
	qboolean clearscreen;      /* clear the GL color buffer */
	int      dirty;
} glfog_t;

/* ------------------------------------------------------------------------- *
 *  Orientations and view parameters.
 * ------------------------------------------------------------------------- */
typedef struct {
	vec3_t   origin;
	vec3_t   axis[3];
	vec3_t   viewOrigin;          /* viewParms origin in local coords */
	float    modelMatrix[16];
} orientationr_t;

typedef struct {
	orientationr_t or;
	orientationr_t world;
	vec3_t         pvsOrigin;
	qboolean       isPortal;
	qboolean       isMirror;
	int            frameSceneNum;
	int            frameCount;
	dpvsPlane_t    portalPlane;
	int            viewportX;
	int            viewportY;
	int            viewportWidth;
	int            viewportHeight;
	float          fovX;
	float          fovY;
	float          lodBias;
	float          lodScale;
	float          projectionMatrix[16];
	float          depthHackProjectionMatrix[16];
	cplane_t       frustum[4];
	float          zFar;
	int            dirty;
	glfog_t        glFog;
} viewParms_t;

/* dlight_t.type; also the on-disk bspDiskLight_t.type, except the two merged kinds */
#define R_LIGHT_TYPE_SUN           1
#define R_LIGHT_TYPE_POINT         2
#define R_LIGHT_TYPE_LINEAR_POINT  3
#define R_LIGHT_TYPE_CUSTOM_POINT  4
#define R_LIGHT_TYPE_SPOT          5
#define R_LIGHT_TYPE_CUSTOM_SPOT   7
#define R_LIGHT_TYPE_DIFFUSE_SUN   8   /* skipped by the per light stages */

/* ------------------------------------------------------------------------- *
 *  Lights: the scene's dynamic lights and the map's own.
 * ------------------------------------------------------------------------- */
typedef struct {
	int      type;                    /* R_LIGHT_TYPE_* */
	vec3_t   color;
	float    intensity;
	vec4_t   ambient;
	vec4_t   diffuse;
	vec4_t   specular;
	vec4_t   position;
	vec3_t   spotDirection;
	float    constantAttenuation;
	float    linearAttenuation;
	float    quadraticAttenuation;
	float    spotExponent;
	float    spotCutoff;
	float    radius;
	vec3_t   transformed;     /* origin in local coords */
	int      overdraw;
} dlight_t;

/* ------------------------------------------------------------------------- *
 *  Surfaces.
 *
 *  Any changes in surfaceType must be mirrored in rb_surfaceTable[].  A
 *  drawSurf/msurface_t holds a pointer to the surfaceType_t that heads any
 *  srf*_t, with one back end per kind of vertex storage.  SF_TRIANGLES and up
 *  are indexed world geometry.
 * ------------------------------------------------------------------------- */
typedef enum {
	SF_BAD,
	SF_SKIP,                          /* ignore */
	SF_POLY,
	SF_ENTITY,                        /* beams, rails, lightning, etc that can be determined by entity */
	SF_XMODEL_RIGID,
	SF_XMODEL_RIGID_SSE,
	SF_XMODEL_RIGID_ARB,
	SF_XMODEL_RIGID_ATI,
	SF_XMODEL_RIGID_NV,
	SF_XMODEL_WEIGHT,
	SF_XMODEL_WEIGHT_SSE,
	SF_STATICMODEL,                   /* un-optimized, copies into tess */
	SF_STATICMODEL_CACHED_GENERIC,
	SF_STATICMODEL_CACHED_ARB,
	SF_STATICMODEL_CACHED_ATI,
	SF_STATICMODEL_CACHED_NV,
	SF_STATICMODEL_T2V3_GENERIC,      /* tex+pos */
	SF_STATICMODEL_T2V3_ARB,
	SF_STATICMODEL_T2V3_ATI,
	SF_STATICMODEL_T2V3_NV,
	SF_STATICMODEL_T2N3V3_GENERIC,    /* tex+normal+pos */
	SF_STATICMODEL_T2N3V3_ARB,
	SF_STATICMODEL_T2N3V3_ATI,
	SF_STATICMODEL_T2N3V3_NV,
	SF_TRIANGLES,
	SF_OPTIMIZED_GENERIC,
	SF_OPTIMIZED_ARB,
	SF_OPTIMIZED_ATI,
	SF_OPTIMIZED_NV,

	SF_NUM_SURFACE_TYPES
} surfaceType_t;

typedef struct shader_s shader_t;

/* a world surface: the map's triangle soups.  The vertex arrays follow the
 * indexes in one hunk block. */
typedef struct {
	surfaceType_t  surfaceType;
	int            storageMode;      /* static-vertex memory source */

	/* dynamic lighting information */
	int            dlightBits;

	/* culling information */
	vec3_t         bounds[2];

	/* vertexes and triangle definitions */
	int            numVerts;
	vec3_t        *tangents;
	vec3_t        *bitangents;
	vec3_t        *normals;
	float        (*texCoords)[2];
	float        (*lightmapCoords)[2];
	byte         (*colors)[4];
	vec3_t        *positions;
	int            numIndexes;
	unsigned short indexes[1];       /* variable sized */
} srfTriangles_t;

typedef struct {
	int            viewCount;        /* if == tr.viewCount, already added */
	shader_t      *shader;
	surfaceType_t *data;             /* any of srf*_t */
} msurface_t;

/* when cgame directly specifies a polygon, it becomes a srfPoly_t as soon as it is called */
typedef struct {
	surfaceType_t surfaceType;
	qhandle_t    hShader;
	int          numVerts;
	polyVert_t  *verts;
} srfPoly_t;

/* ------------------------------------------------------------------------- *
 *  BSP nodes.  Internal nodes have contents == -1 and use plane + children;
 *  leaves hold cluster / light info.
 * ------------------------------------------------------------------------- */
#define CONTENTS_NODE   (-1)      /* contents value for a non-leaf node */

typedef struct mnode_s {
	int              contents;        /* -1 => internal node */
	struct mnode_s  *parent;
	int              cellIndex;
	union {
		struct {                      /* internal node */
			cplane_t        *plane;
			struct mnode_s  *children[2]; /* front, back */
		} node;
		struct {                      /* leaf */
			int   cluster;
			int   hasSunLight;
			int   firstLightIndex;
			int   lightCount;
		} leaf;
	} u;
} mnode_t;

/* ------------------------------------------------------------------------- *
 *  Inline (brush) models.
 * ------------------------------------------------------------------------- */
typedef struct {
	vec3_t       bounds[2];       /* mins / maxs */
	msurface_t  *firstSurface;
	int          numSurfaces;
} bmodel_t;

typedef enum {
	MOD_BAD,
	MOD_BRUSH,
	MOD_XMODEL
} modtype_t;

typedef struct {
	char            name[MAX_QPATH];
	modtype_t       type;
	int             index;             /* model = tr.models[model->index] */
	int             dataSize;          /* just for listing purposes */
	bmodel_t       *bmodel;            /* only if type == MOD_BRUSH */
	unsigned short **shaderHandles;    /* only if type == MOD_XMODEL: [lod][surface] */
	XModel         *xmodel;            /* only if type == MOD_XMODEL */
	void           *legacyMd3Lod2;
	int             numLods;
} model_t;

/* ------------------------------------------------------------------------- *
 *  Entities.  refEntity_t (tr_types.h) is the public part; trRefEntity_t adds
 *  the renderer's per-frame lighting/cull state.
 * ------------------------------------------------------------------------- */

/* one picked-light contribution stored in trRefEntity_t.lights[] */
typedef struct {
	dlight_t *light;
	float     scale;
} lightRef_t;

/*
 * The lighting is filled in each frame by R_SetupEntityLighting /
 * R_PickFinalLights and read by the backends.
 */
typedef struct trRefEntity_s {
	refEntity_t  e;
	qboolean     needDlights;             /* the dlight bits of a bmodel that touches any */
	byte         hasDynamicLights;        /* any dynamic light in range */
	byte         lightingCalculated;      /* lighting already computed this frame */
	vec3_t       lightDir;                /* sun direction, entity-local (stencil shadows) */
	vec3_t       ambientLight;
	int          ambientLightInt;
	vec3_t       directedLight;
	int          lightCount;              /* number of picked lights */
	lightRef_t   lights[8];               /* picked lights, strongest first */
	float        diffuseSun;              /* diffuse-sun visibility fraction */
	dlight_t     generatedLights[3];      /* synthesized merge/sun lights */
	int          normalizationTarget;     /* axis-normalization / rescale flag */
	struct renderer_static_model_s *staticModelLighting;
	cullResult_t cullState;               /* != CULL_OUT => visible */
} trRefEntity_t;

/* ------------------------------------------------------------------------- *
 *  The world and its DPVS cell / portal graph.
 * ------------------------------------------------------------------------- */

/* bounds over a run of world surfaces */
typedef struct {
	vec3_t      mins;
	vec3_t      maxs;
	msurface_t *surfaces;
	int         surfaceCount;
	int         viewCount;        /* if == tr.viewCount, already added */
} dpvsCullGroup_t;

/* one node of a cell's surface bounds hierarchy.  Internal nodes have a
 * contiguous child array, leafs a run of world surfaces. */
typedef struct dpvsAabbTree_s dpvsAabbTree_t;
struct dpvsAabbTree_s {
	vec3_t          mins;
	vec3_t          maxs;
	msurface_t     *surfaces;
	int             surfaceCount;
	dpvsAabbTree_t *children;
	int             childCount;
};

/* one outgoing portal: its plane, target cell and winding */
typedef struct dpvsCell_s dpvsCell_t;
typedef struct {
	dpvsPlane_t  plane;           /* normal/dist + side offsets */
	dpvsCell_t  *cell;            /* target cell */
	vec3_t      *vertices;
	int          vertexCount;
	int          recursionActive; /* cycle guard while walking */
} dpvsPortal_t;

/* an occluder edge: its two bounding planes and two endpoints, used to build
 * silhouette planes */
typedef struct {
	dpvsPlane_t *planes[2];
	vec3_t      *vertices[2];
} dpvsOccluderEdge_t;

/* an occluder brush: its planes, edges and vertices, then the cull limit and
 * the active planes of the current walk */
typedef struct dpvsOccluder_s {
	dpvsPlane_t        *planes;
	int                 planeCount;
	int                 edgeCount;
	dpvsOccluderEdge_t *edges;
	int                 vertexCount;
	vec3_t             *vertices;
	int                 cullPlaneLimit;  /* AABB tree depth its planes are tested to */
	int                 activePlaneCount;
	dpvsPlane_t        *activePlanes;    /* into g_dpvs.activePlanes */
} dpvsOccluder_t;

/* a merged static-model surface */
typedef struct {
	surfaceType_t   surfaceType;
	int             storageMode;
	shader_t       *shader;
	shader_t       *cachedShader;        /* R_CacheableStaticModelShader result */
	unsigned short  indexCount;          /* 3 * triangleCount */
	unsigned short  vertexCount;
	float         (*texCoords)[2];
	vec3_t         *normals;
	vec3_t         *vertices;
	unsigned short *indices;
	void           *gpuVertexBuffer;     /* ARB vertex VBO / ATI buffer object / generic+NV verts */
	int             gpuIndexBuffer;      /* ARB index VBO / ATI vertex byte offset */
	int             gpuIndexOffset;      /* ATI index byte offset */
} smSurface_t;

/* { int surfaceCount; smSurface_t surfaces[surfaceCount]; } -- one per LOD */
typedef struct {
	int         surfaceCount;
	smSurface_t surfaces[1];
} smSurfaceList_t;

/* the shared static-model template (tr.registeredStaticModels[]): its name, the
 * source XModel, and the per-LOD merged surface lists. */
typedef struct smRegisteredModel_s {
	const char       *name;
	int               lodCount;
	XModel           *model;
	smSurfaceList_t  *lodSurfs[1];  /* [lodCount]; name string follows */
} smRegisteredModel_t;

/* the static model vertex cache: whole pages of a buddy tree, each block
 * free-listed or holding one cached surface */
typedef struct static_model_node_list_s {
	struct static_model_node_list_s *prev;
	struct static_model_node_list_s *next;
} static_model_node_list_t;

typedef struct static_model_tree_list_s {
	struct static_model_tree_list_s *prev;
	struct static_model_tree_list_s *next;
} static_model_tree_list_t;

typedef struct {
	unsigned short usedVerts;
	unsigned char  inuse;
	unsigned char  reserved;
} static_model_node_t;

typedef union {
	static_model_node_list_t freenode;
	struct {
		surfaceType_t surfaceType;  /* SF_STATICMODEL_CACHED_*, the backend selector */
		smSurface_t  *source;
		int           vertexOffset; /* in vertices */
		int           surfaceIndex; /* index into owner->surfaceLightingCache */
		struct renderer_static_model_s *owner;
	} surf;
} static_model_leaf_t;

typedef struct {
	static_model_tree_list_t usedlist;  /* threaded on the cache's usedlist */
	int                      frameCount;/* tr.frameCount when last used */
	static_model_node_t      nodes[31]; /* buddy tree, 0-based heap */
	static_model_leaf_t      leafs[16];
} static_model_tree_t;

typedef struct {
	static_model_tree_t      trees[128];
	static_model_node_list_t freelist[5];   /* [0] = 512 verts .. [4] = 32 */
	static_model_tree_list_t usedlist;      /* whole trees, LRU order */
	struct {
		int allocatedVerts;                 /* sum of 1 << sizeShift */
		int usedVerts;                      /* sum of surf->vertCount */
	} stats;
} static_model_cache_t;

/* a placed static model: the entity submitted to the scene, its bounds, the
 * light set R_SetupStaticModelLighting picks from, and the per-surface vertex
 * cache (variable length) */
typedef struct renderer_static_model_s {
	refEntity_t  e;
	vec3_t       bounds[2];               /* mins / maxs */
	int          viewCount;               /* if == tr.viewCount, already added */
	int          numLights;
	float        diffuseSun;
	float        lightScales[49];
	dlight_t    *lights[49];
	static_model_leaf_t *surfaceLightingCache[1];
} renderer_static_model_t;

/* links a static model into a cell */
typedef struct dpvsCellModelLink_s dpvsCellModelLink_t;
struct dpvsCellModelLink_s {
	renderer_static_model_t *model;
	dpvsCellModelLink_t     *next;
};

/* links a brush/xmodel entity into a cell for the current view */
typedef struct dpvsCellEntityLink_s dpvsCellEntityLink_t;
struct dpvsCellEntityLink_s {
	trRefEntity_t        *entity;
	vec3_t                mins;
	vec3_t                maxs;
	dpvsCellEntityLink_t *next;
};

/* one world cell (addressed by mnode_t::cellIndex) */
struct dpvsCell_s {
	vec3_t                mins;
	vec3_t                maxs;
	dpvsAabbTree_t       *aabbTree;
	dpvsPortal_t         *portals;
	int                   portalCount;
	dpvsCullGroup_t     **cullGroups;
	int                   cullGroupCount;
	dpvsOccluder_t      **occluders;
	int                   occluderCount;
	int                   markViewCount;
	dpvsCellModelLink_t  *modelLinks;
	dpvsCellEntityLink_t *entityLinks;
};

/* a corona placed in the map */
typedef struct {
	shader_t *shader;
	vec3_t    origin;
	float     scale;              /* sprite radius */
	float     zCutoff;            /* reject below this view-dir z */
	float     zFadeOut;           /* alpha fade start */
	byte      color[4];           /* RGBA */
} dpvsCorona_t;

/* -------------------------------------------------------------------------
 *  Where the sky box's vertexes are.  R_BuildSkyBox fills it in for whichever
 *  static-vertex backend is active, and DrawSkyBox binds the arrays
 *  accordingly.
 * ------------------------------------------------------------------------- */
typedef struct {
	int      memorySource;    /* static-vertex memory source / pool selector */
	int      backend;         /* SKYVB_* */
	void    *base;            /* client vertex ptr, or ARB/ATI buffer object name */
	unsigned objectOffset;    /* ATI object-buffer byte offset */
} skyVertexStorage_t;

typedef struct {
	char              name[MAX_QPATH];               /* ie: maps/tim_dm2.bsp */
	char              baseName[MAX_QPATH];           /* ie: tim_dm2 */
	int               dataSize;
	int               numShaders;
	dshader_t        *shaders;
	bmodel_t         *bmodels;
	int               numnodes;               /* includes leafs */
	int               numDecisionNodes;
	mnode_t          *nodes;
	int               numsurfaces;
	msurface_t       *surfaces;
	int               skySurfaceCount;
	msurface_t      **skySurfaces;
	int               aabbTreeCount;
	dpvsAabbTree_t   *aabbTrees;
	int               numClusters;
	char             *entityString;
	char             *entityParsePoint;
	dpvsCorona_t     *coronas;
	int               coronaCount;
	skyVertexStorage_t skyBox;
	vec4_t            entityAmbientBase;      /* ambient an entity always gets */
	vec4_t            sunDiffuseColor;        /* the sun light's diffuse color */
	vec4_t            diffuseSunColor;        /* color of the sky's diffuse sun term */
	float             diffuseSunIntensity;    /* luminance of diffuseSunColor */
	int               lightCount;
	dlight_t         *lights;
	dlight_t         *sunLight;               /* the directional light in lights[], if any */
	int               lightIndexCount;
	short            *lightIndexes;           /* a leaf's lights, as indexes into lights[] */
	int               cellCount;
	dpvsCell_t       *cells;
	int               occluderCount;
	dpvsOccluder_t   *occluders;
	int               occluderIndexCount;
	dpvsOccluder_t  **occluderIndexes;
	int               portalCount;
	dpvsPortal_t     *portals;
	vec3_t           *portalVerts;
	int               cullGroupCount;
	dpvsCullGroup_t  *cullGroups;
	int               cullGroupIndexCount;
	dpvsCullGroup_t **cullGroupIndexes;
} world_t;

/* the DPVS frame state */
typedef struct dpvsGlob_s {
	float       viewOrigin[3];
	dpvsPlane_t frustumPlanes[4];
	dpvsPlane_t nearPlane;
	dpvsPlane_t farPlane;
	dpvsPlane_t *activeNearPlane;
	dpvsPlane_t *activeFarPlane;
	float       cullDist;
	dpvsCellEntityLink_t *cellEntityLinks;
	int         cellEntityLinkCount;
	float       transformMatrixTransposed[16];
	float       transformMatrixInverse[16];
	int         occluderCount;
	dpvsOccluder_t **occluders;
	int         activePlaneCount;
	dpvsPlane_t *activePlanes;
	int         cullPlaneLimit;
} dpvsGlob_t;

extern dpvsGlob_t g_dpvs;

/* ------------------------------------------------------------------------- *
 *  Draw surfaces and the packed sort key.
 *
 *    bit  0        : dlight map
 *    bit  1        : drawn as the world entity
 *    bit  2        : fog index
 *    bits 8..17    : entity number (7..17 in single player)
 *    bits 18..29   : shader sorted index
 *    bits 30..31   : storage class
 * ------------------------------------------------------------------------- */
#ifdef SINGLEPLAYER
#define QSORT_ENTITYNUM_SHIFT     7
#define QSORT_ENTITYNUM_MASK      0x7ff
#else
#define QSORT_ENTITYNUM_SHIFT     8
#define QSORT_ENTITYNUM_MASK      0x3ff
#endif
#define QSORT_SHADERNUM_SHIFT     18
#define QSORT_SHADERNUM_MASK      0xfff
#define QSORT_STORAGECLASS_SHIFT  30

#define MAX_DRAWSURFS           0x10000

typedef struct {
	unsigned       sort;          /* bit combination for fast compares */
	surfaceType_t *surface;       /* any of surface*_t */
} drawSurf_t;

/* ------------------------------------------------------------------------- *
 *  Shader stage generators.
 * ------------------------------------------------------------------------- */
typedef enum {
	CGEN_BAD,
	CGEN_IDENTITY_LIGHTING,   /* tr.identityLight */
	CGEN_IDENTITY,            /* always (1,1,1,1) */
	CGEN_ENTITY,              /* grabbed from entity's modulate field */
	CGEN_ONE_MINUS_ENTITY,    /* grabbed from 1 - entity.modulate */
	CGEN_EXACT_VERTEX,        /* tess.vertexColors */
	CGEN_VERTEX,              /* tess.vertexColors * tr.identityLight */
	CGEN_ONE_MINUS_VERTEX,
	CGEN_WAVEFORM,            /* programmatically generated */
	CGEN_LIGHTING_AMBIENT,
	CGEN_LIGHTING_DIFFUSE,
	CGEN_LIGHTING_PRECALC,    /* entity->e.shaderRGBA */
	CGEN_CONST,               /* fixed color */
	CGEN_SURFACE_COUNT        /* r_showtricounts */
} colorGen_t;

typedef enum {
	AGEN_IDENTITY,
	AGEN_SKIP,
	AGEN_ENTITY,
	AGEN_ONE_MINUS_ENTITY,
	AGEN_VERTEX,
	AGEN_ONE_MINUS_VERTEX,
	AGEN_LIGHTING_SPECULAR,
	AGEN_WAVEFORM,
	AGEN_PORTAL,
	AGEN_CONST,
	AGEN_DOT,
	AGEN_ONE_MINUS_DOT,
	AGEN_ONE_PLUS_DOT,
	AGEN_NEGATIVE_DOT
} alphaGen_t;

typedef enum {
	TCGEN_BAD,
	TCGEN_IDENTITY,           /* clear to 0,0 */
	TCGEN_LIGHTMAP,
	TCGEN_TEXTURE,
	TCGEN_ENVIRONMENT_MAPPED,
	TCGEN_FOG,
	TCGEN_VECTOR,             /* S and T from world coordinates */
	TCGEN_NORMAL,
	TCGEN_TANGENT,
	TCGEN_BINORMAL,
	TCGEN_TBN_X,
	TCGEN_TBN_Y,
	TCGEN_TBN_Z,
	TCGEN_VERTEX_TO_EYE,
	TCGEN_EYE_TO_VERTEX,
	TCGEN_REFLECTION,
	TCGEN_LIGHT_VECTOR,
	TCGEN_LIGHT_HALF_ANGLE,
	TCGEN_SUN_HALF_ANGLE,
	TCGEN_NV_DOT_REFLECT_CUBE_1,
	TCGEN_NV_DOT_REFLECT_CUBE_2,
	TCGEN_NV_DOT_REFLECT_CUBE_3
} texCoordGen_t;

typedef enum {
	TMOD_NONE,
	TMOD_TRANSFORM,
	TMOD_TURBULENT,
	TMOD_SCROLL,
	TMOD_SCALE,
	TMOD_STRETCH,
	TMOD_ROTATE,
	TMOD_ENTITY_TRANSLATE,
	TMOD_SWAP,
	TMOD_NEGATE,
	TMOD_BUMPMAP_FRAME
} texMod_t;

typedef enum {
	CT_FRONT_SIDED,
	CT_BACK_SIDED,
	CT_TWO_SIDED
} cullType_t;

/* waveForm_t.func */
typedef enum {
	GF_NONE,
	GF_SIN,
	GF_SQUARE,
	GF_TRIANGLE,
	GF_SAWTOOTH,
	GF_INVERSE_SAWTOOTH,
	GF_NOISE
} genFunc_t;

/* deformStage_t.deformation */
typedef enum {
	DEFORM_NONE,
	DEFORM_WAVE,
	DEFORM_FLAP_S,
	DEFORM_FLAP_T,
	DEFORM_NORMALS,
	DEFORM_SYNC_NORMALS,
	DEFORM_BULGE,
	DEFORM_MOVE,
	DEFORM_PROJECTION_SHADOW,
	DEFORM_AUTOSPRITE,
	DEFORM_AUTOSPRITE2,
	DEFORM_TEXT0,
	DEFORM_TEXT1,
	DEFORM_TEXT2,
	DEFORM_TEXT3,
	DEFORM_TEXT4,
	DEFORM_TEXT5,
	DEFORM_TEXT6,
	DEFORM_TEXT7
} deform_t;

/* ------------------------------------------------------------------------- *
 *  Shader wave forms, vertex deforms and texture coordinate modifiers.
 * ------------------------------------------------------------------------- */
typedef struct {
	genFunc_t func;
	float base;
	float amplitude;
	float phase;
	float frequency;
} waveForm_t;

#define MAX_SHADER_DEFORMS  3
typedef struct {
	deform_t   deformation;     /* vertex coordinate modification type */
	vec3_t     moveVector;
	waveForm_t deformationWave;
	float      deformationSpread;
	float      bulgeWidth;
	float      bulgeHeight;
	float      bulgeSpeed;
} deformStage_t;

#define TR_MAX_TEXMODS 4

typedef struct {
	texMod_t   type;
	waveForm_t wave;            /* used for TMOD_TURBULENT and TMOD_STRETCH */
	float      matrix[2][2];    /* used for TMOD_TRANSFORM */
	float      translate[2];
	float      scale[2];        /* used for TMOD_SCALE */
	float      scroll[2];       /* used for TMOD_SCROLL */
	float      rotateSpeed;     /* + = clockwise, - = counterclockwise */
} texModInfo_t;

/* ------------------------------------------------------------------------- *
 *  Images.
 * ------------------------------------------------------------------------- */
typedef struct {
	unsigned short x;
	unsigned short y;
	unsigned char  rotated;           /* set when width < height */
} imageSheetState_t;

typedef struct {
	int group;
	int groupTriCount;
} imageDelayState_t;

/* image_t.flags */
#define IMAGE_FLAG_MIPMAP                    0x00000001
#define IMAGE_FLAG_ALLOW_PICMIP              0x00000002
#define IMAGE_FLAG_USE_PICMIP2               0x00000004
#define IMAGE_FLAG_LIGHTMAP                  0x00000008
#define IMAGE_FLAG_CLAMP_S                   0x00000010
#define IMAGE_FLAG_CLAMP_T                   0x00000020
#define IMAGE_FLAG_HEIGHT_TO_NORMAL          0x00000040
#define IMAGE_FLAG_DELAYED_UPLOAD            0x00000080
#define IMAGE_FLAG_NO_TEXTURE_SHEET          0x00000100
#define IMAGE_FLAG_COLOR_DEPTH               0x00000200
#define IMAGE_FLAG_NO_OVERBRIGHT             0x00000400

typedef struct image_s {
	char            imgName[MAX_QPATH];
	unsigned short  width;
	unsigned short  height;
	unsigned short  uploadWidth;
	unsigned short  uploadHeight;
	int             cardMemory;
	int             textureMemory;
	int             imageTrack;
	unsigned int    target;           /* GL_TEXTURE_2D, GL_TEXTURE_CUBE_MAP_ARB */
	unsigned int    texnum;
	int             frameUsed;        /* tr.frameCount when last bound */
	unsigned int    internalFormat;
	unsigned int    flags;
	union {
		struct image_s  *textureSheet;    /* sheet image once the delay is over */
		struct shader_s *delayedShader;   /* merge-target shader while delayed */
	} link;
	union {
		imageSheetState_t sheet;
		imageDelayState_t delay;
	} state;
	struct image_s *next;
} image_t;

/* ------------------------------------------------------------------------- *
 *  One water texture (R_GetWaterTexture); the bundle's waterMap points at it.
 * ------------------------------------------------------------------------- */
typedef struct {
	float real;
	float imag;
} complex_t;

typedef struct {
	image_t   *image;
	int        uploadFrame;           /* tr.frameCount of the last upload */
	complex_t *H0;                    /* M*N frequency bins */
	float     *wTerm;                 /* one per bin */
	int        M;
	int        N;
	float      Lx;
	float      Lz;
	float      gravity;
	float      windvel;
	float      winddir[2];
	float      amplitude;
} water_t;

/* GL_ARB_texture_env_combine state of one unit */
typedef struct {
	int   function;
	int   source[3];
	int   operand[3];
	float scale;
} texEnvEquation_t;

typedef struct {
	float            color[4];
	texEnvEquation_t rgb;
	texEnvEquation_t alpha;
} texEnvCombine_t;

/* GL_NV_texture_shader state of one unit */
typedef struct {
	unsigned int operation;
	int          textureSource;
	int          inputMapping;
	union {
		int   cull[4];
		float parameter[4];
	} argument;
} nvTextureShader_t;

/* GL_NV_register_combiners state of a stage */
typedef struct {
	int registerName;
	int inputMapping;
	int componentUsage;
} ShaderNVRegisterMapping;

typedef struct {
	ShaderNVRegisterMapping input[4];
	int                     output[3];
	int                     scale;
	int                     bias;
	unsigned char           flags[3];
} ShaderNVGeneralCombiner;

typedef struct {
	float                   constants[2][4];
	ShaderNVGeneralCombiner portion[2];
} ShaderNVGeneralBlock;

typedef struct {
	ShaderNVRegisterMapping input[7];
	unsigned char           clampColorSum;
} ShaderNVFinalCombiner;

typedef struct {
	float                 constants[2][4];
	ShaderNVGeneralBlock  general[8];
	ShaderNVFinalCombiner final;
	int                   numCombiners;
	qboolean              perCombinerConstants;
} ShaderNVCombinerState;

/* one entry of the g_programs table */
typedef struct {
	char   name[MAX_QPATH];      /* scripts/<name>.vp10 lookup key */
	GLuint glName;        /* ARB program object id (slot index + 1) */
} vertexProgram_t;

/* ------------------------------------------------------------------------- *
 *  The state of one texture unit.
 * ------------------------------------------------------------------------- */
#define MAX_IMAGE_ANIMATIONS    32

typedef struct {
	image_t           *image[MAX_IMAGE_ANIMATIONS];
	int                numImageAnimations;
	float              imageAnimationSpeed;
	water_t           *waterMap;
	int                texCoordComponentCount;
	int                textureEnvMode;
	texEnvCombine_t   *texEnvCombine;
	nvTextureShader_t *nvTextureShader;
	texCoordGen_t      tcGen;
	vec3_t             tcGenVectors[2];
	int                numTexMods;
	texModInfo_t      *texMods;
	int                videoMapHandle;
	byte               isLightmap;
	byte               isVideoMap;
	byte               oneShotAnimMap;
} textureBundle_t;

/*
 * shaderStage_t.flags: what the stage is, and which vertex arrays it feeds; the texcoord
 * array of unit n is SHADER_STAGE_TEXCOORD_ARRAY0 << n
 */
#define SHADER_STAGE_ACTIVE                  0x00000001
#define SHADER_STAGE_DETAIL                  0x00000002
#define SHADER_STAGE_FOG                     0x00000004
#define SHADER_STAGE_LIGHTING_AMBIENT        0x00000008
#define SHADER_STAGE_LIGHTING_DIFFUSE        0x00000010
#define SHADER_STAGE_PER_LIGHT               0x00000080 /* replay this stage once per entity light */
#define SHADER_STAGE_TEXCOORD_ARRAY0         0x00000100
#define SHADER_STAGE_TEXCOORD_ARRAY1         0x00000200
#define SHADER_STAGE_TEXCOORD_ARRAY2         0x00000400
#define SHADER_STAGE_TEXCOORD_ARRAY3         0x00000800
#define SHADER_STAGE_TEXCOORD_ARRAY4         0x00001000
#define SHADER_STAGE_TEXCOORD_ARRAY5         0x00002000
#define SHADER_STAGE_TEXCOORD_ARRAY6         0x00004000
#define SHADER_STAGE_TEXCOORD_ARRAY7         0x00008000
#define SHADER_STAGE_COLOR_ARRAY             0x00010000
#define SHADER_STAGE_NORMAL_ARRAY            0x00020000
#define SHADER_STAGE_VERTEX_ARRAY_MASK       0x0003ff00 /* 8 texcoords + color + normal */

/*
 * shaderStage_t.stateBits, GL_State: blend factors, depth, polygon mode and offset,
 * alpha test, and the fixed-function and per-card program enables
 */
#define GLS_SRCBLEND_ZERO                    0x00000001
#define GLS_SRCBLEND_ONE                     0x00000002
#define GLS_SRCBLEND_DST_COLOR               0x00000003
#define GLS_SRCBLEND_ONE_MINUS_DST_COLOR     0x00000004
#define GLS_SRCBLEND_SRC_ALPHA               0x00000005
#define GLS_SRCBLEND_ONE_MINUS_SRC_ALPHA     0x00000006
#define GLS_SRCBLEND_DST_ALPHA               0x00000007
#define GLS_SRCBLEND_ONE_MINUS_DST_ALPHA     0x00000008
#define GLS_SRCBLEND_ALPHA_SATURATE          0x00000009
#define GLS_SRCBLEND_BITS                    0x0000000f
#define GLS_DSTBLEND_ZERO                    0x00000010
#define GLS_DSTBLEND_ONE                     0x00000020
#define GLS_DSTBLEND_SRC_COLOR               0x00000030
#define GLS_DSTBLEND_ONE_MINUS_SRC_COLOR     0x00000040
#define GLS_DSTBLEND_SRC_ALPHA               0x00000050
#define GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA     0x00000060
#define GLS_DSTBLEND_DST_ALPHA               0x00000070
#define GLS_DSTBLEND_ONE_MINUS_DST_ALPHA     0x00000080
#define GLS_DSTBLEND_BITS                    0x000000f0
#define GLS_DEPTHMASK_TRUE                   0x00000100
#define GLS_POLYMODE_LINE                    0x00001000
#define GLS_POLYGON_OFFSET                   0x00002000 /* polygonOffset: r_offsetFactor, r_offsetUnits */
#define GLS_POLYGON_OFFSET_2                 0x00004000 /* polygonOffset2: twice that */
#define GLS_POLYGON_OFFSET_CONST             0x00008000 /* polygonOffsetConst: r_offsetUnits alone */
#define GLS_POLYGON_OFFSET_BITS              0x0000e000
#define GLS_DEPTHTEST_DISABLE                0x00010000
#define GLS_DEPTHFUNC_EQUAL                  0x00020000
#define GLS_DEPTHFUNC_ALWAYS                 0x00040000
#define GLS_LIGHTING                         0x00100000 /* GL lighting, when the world has lights */
#define GLS_FOG                              0x00200000
#define GLS_TEXTURE_SHADER_NV                0x00400000
#define GLS_REGISTER_COMBINERS_NV            0x00800000
#define GLS_FRAGMENT_SHADER_ATI              0x01000000
#define GLS_VERTEX_PROGRAM_ARB               0x02000000
#define GLS_ATEST_GT_0                       0x10000000
#define GLS_ATEST_LT_80                      0x20000000 /* alpha < 0.5 */
#define GLS_ATEST_GE_80                      0x40000000 /* alpha >= 0.5 */
#define GLS_ATEST_BITS                       0x70000000

/* GL_ClientState: the vertex arrays enabled */
#define GLS_CLIENT_TEXCOORD_ARRAY0           0x00000001
#define GLS_CLIENT_TEXCOORD_ARRAY1           0x00000002
#define GLS_CLIENT_TEXCOORD_ARRAY2           0x00000004
#define GLS_CLIENT_TEXCOORD_ARRAY3           0x00000008
#define GLS_CLIENT_TEXCOORD_ARRAY4           0x00000010
#define GLS_CLIENT_TEXCOORD_ARRAY5           0x00000020
#define GLS_CLIENT_TEXCOORD_ARRAY6           0x00000040
#define GLS_CLIENT_TEXCOORD_ARRAY7           0x00000080
#define GLS_CLIENT_COLOR_ARRAY               0x00000100
#define GLS_CLIENT_NORMAL_ARRAY              0x00000200
#define GLS_CLIENT_VERTEX_ARRAY              0x00000400

/* ------------------------------------------------------------------------- *
 *  A shader stage: its flags, the texture units, the card-specific programs,
 *  the color generators and the GL state bits.
 * ------------------------------------------------------------------------- */
#define NUM_TEXTURE_BUNDLES 8

typedef struct shaderStage_s {
	unsigned int    flags;                 /* attribute bits: vertex arrays, stage type */
	textureBundle_t bundle[NUM_TEXTURE_BUNDLES];
	int             atiFragmentShader;
	ShaderNVCombinerState *registerCombiners;
	vertexProgram_t *vertexProgram;
	waveForm_t      rgbWave;
	colorGen_t      rgbGen;
	waveForm_t      alphaWave;
	alphaGen_t      alphaGen;
	byte            constantColor[4];      /* for CGEN_CONST and AGEN_CONST */
	unsigned int    stateBits;             /* GLS_xxxx mask */
} shaderStage_t;

#define MAX_SHADER_STAGES           8
#define TR_FRUSTUM_PLANES           4
#define FUNCTABLE_SIZE              1024
#define FUNCTABLE_MASK              ( FUNCTABLE_SIZE - 1 )

typedef struct {
	float    cloudHeight;
	image_t *outerbox[6], *innerbox[6];
} skyParms_t;

typedef struct {
	vec3_t color;
	float  depthForOpaque;
} fogParms_t;

/* shader_t.flags */
#define SHADER_DEFAULTED                     0x00000001
#define SHADER_EXPLICITLY_DEFINED            0x00000002 /* from a shader script, not generated */
#define SHADER_ENTITY_MERGABLE               0x00000004
#define SHADER_SKY                           0x00000008
#define SHADER_POLYGON_OFFSET                0x00000010
#define SHADER_POLYGON_OFFSET_2              0x00000020
#define SHADER_POLYGON_OFFSET_CONST          0x00000040
#define SHADER_POLYGON_OFFSET_BITS           0x00000070
#define SHADER_NOMIPMAPS                     0x00000080
#define SHADER_NOPICMIP                      0x00000100
#define SHADER_PICMIP2                       0x00000200
#define SHADER_NOFOG                         0x00000400
#define SHADER_DELAYED_IMAGES                0x00000800 /* an image of it still waits to upload */
#define SHADER_REMAPPED                      0x00001000 /* drawn as remappedShader */

/* shader_t.lightingFlags */
#define SHADER_LIGHTING_ENTITY_MASK          0x00000018
#define SHADER_LIGHTING_PER_ENTITY           0x00000080 /* the shader is lit per entity */

/* ------------------------------------------------------------------------- *
 *  Shaders.
 * ------------------------------------------------------------------------- */
struct shader_s {
	char       name[MAX_QPATH];
	int        lightmapIndex;
	int        index;
	int        sortedIndex;
	unsigned   flags;
	unsigned   needsFlags;        /* what the stages need gathered: needsNormal, needsST1, needsST2, needsColor, as bits */
	unsigned   lightingFlags;
	float      sort;              /* lower numbered shaders draw before higher numbered */
	unsigned   surfaceFlags;      /* the SURF_* flags of its surfaceparms */
	skyParms_t sky;
	fogParms_t fogParms;
	float      portalRange;
	cullType_t cullType;          /* CT_FRONT_SIDED, CT_BACK_SIDED, or CT_TWO_SIDED */
	int        numDeforms;
	deformStage_t deforms[MAX_SHADER_DEFORMS];
	float      boundsExpansion;
	int        numUnfoggedPasses;
	shaderStage_t *stages[MAX_SHADER_STAGES];
	void     ( *optimalStageIteratorFunc )( int portalPass );
	float      clampTime;
	float      timeOffset;        /* current time offset for this shader */
	shader_t  *remappedShader;  /* current shader this one is remapped too */
	image_t   *mergeImage;
	surfaceType_t optimizedBackend;
	unsigned   optimizedVertexStorage;
	int        optimizedVertexStorageOffset;
	shader_t  *next;
};

/* ------------------------------------------------------------------------- *
 *  The frame's scene arrays and render command list.
 * ------------------------------------------------------------------------- */
typedef struct {
	vec3_t origin;
	vec3_t color;
	vec3_t transformed;
	float  scale;
	int    id;
	int    flags;
} corona_t;

/* entity surface built by R_AddEntityDrawSurf and drawn by the
 * RB_SurfaceXModel* backends. */
typedef struct {
	surfaceType_t surfaceType;
	DObj      *dobj;
	XSurface  *surf;
	int        childIndex;    /* DObj child slot */
} xmodelDrawSurf_t;

/* a command is bump-allocated by advancing used; the final 8 bytes stay reserved
 * so an RC_END_OF_LIST marker always fits */
#define MAX_RENDER_COMMANDS   0x40000
typedef struct {
	byte         cmds[MAX_RENDER_COMMANDS];
	unsigned int used;
} renderCommandList_t;

#define MAX_POLYS       4096
#define MAX_POLYVERTS   8192

typedef struct {
	drawSurf_t          drawSurfs[MAX_DRAWSURFS];
	dlight_t            dlights[MAX_DLIGHTS];
	corona_t            coronas[MAX_CORONAS];
	trRefEntity_t       entities[MAX_ENTITIES];
	xmodelDrawSurf_t    entitySurfaces[MAX_ENTSURFS];
	srfPoly_t           polys[MAX_POLYS];
	polyVert_t          polyVerts[MAX_POLYVERTS];
	renderCommandList_t commands;
} backEndData_t;
/* trRefdef_t holds everything that comes in refdef_t,
 * as well as the locally generated scene information */
typedef struct {
	int            x, y, width, height;
	float          fov_x, fov_y;
	vec3_t         vieworg;
	vec3_t         viewaxis[3];       /* transformation matrix */
	int            time;              /* time in milliseconds for shader effects */
	int            rdflags;           /* RDF_NOWORLDMODEL, etc */
	float          floatTime;         /* tr.refdef.time / 1000.0 */
	char           text[MAX_RENDER_STRINGS][MAX_RENDER_STRING_LENGTH]; /* text messages for deform text shaders */
	int            num_entities;
	trRefEntity_t *entities;
	int            num_dlights;
	int            entityDlightCount;
	dlight_t      *dlights;
	int            num_coronas;
	corona_t      *coronas;
	int            numPolys;
	srfPoly_t     *polys;
	int            numDrawSurfs;
	drawSurf_t    *drawSurfs;
	int            entitySurfaceCount;
	xmodelDrawSurf_t *entitySurfaces;
} trRefdef_t;
/*
=============================================================

RENDERER BACK END COMMAND QUEUE

=============================================================
*/
typedef enum {
	RC_END_OF_LIST,
	RC_SET_COLOR,
	RC_STRETCH_PIC,
	RC_STRETCH_PIC_GRADIENT,
	RC_STRETCH_PIC_ROTATE,
	RC_DRAW_QUAD_PIC,
	RC_TEXT_PAINT,
	RC_DRAW_SURFS,
	RC_DRAW_BUFFER,
	RC_SAVE_SCREEN,
	RC_BLEND_SAVED_SCREEN,
	RC_SWAP_BUFFERS
} renderCommand_t;

typedef struct {
	int   commandId;
	byte  color[4];                   /* packed RGBA */
} setColorCommand_t;

typedef struct {
	int       commandId;
	shader_t *shader;
	float     x, y, w, h;
	float     s1, t1, s2, t2;
} stretchPicCommand_t;

typedef struct {
	int       commandId;
	shader_t *shader;
	float     x, y, w, h;
	float     s1, t1, s2, t2;
	byte      gradientColor[4];
	int       gradientType;
} stretchPicGradientCommand_t;

typedef struct {
	int       commandId;
	shader_t *shader;
	float     x, y, w, h;
	float     s1, t1, s2, t2;
	float     angle;                  /* degrees */
} stretchPicRotateCommand_t;

typedef struct {
	int       commandId;
	shader_t *shader;
	float     positions[4][2];
	float     texCoords[4][2];
} drawQuadPicCommand_t;

typedef struct {
	int         commandId;
	trRefdef_t  refdef;
	viewParms_t viewParms;
	drawSurf_t *drawSurfs;
	int         numDrawSurfs;
} drawSurfsCommand_t;

typedef struct {
	int commandId;
	int buffer;                       /* GL draw-buffer enum */
} drawBufferCommand_t;

typedef struct {
	int commandId;
} saveScreenCommand_t;

typedef struct {
	int commandId;
	int duration;
} blendSavedScreenCommand_t;

typedef struct {
	int commandId;
} swapBuffersCommand_t;

typedef struct {
	int   commandId;
	float x;
	float y;
	int   font;                       /* font handle */
	float scale;
	byte  color[4];
	float fixedWidth;                 /* per-glyph advance when nonzero */
	int   style;                      /* ITEM_TEXTSTYLE_* */
	int   cursorPos;                  /* glyph index to draw the cursor at, -1 = none */
	byte  cursorChar;
	char  text[1];                    /* NUL-terminated, variable length */
} textPaintCommand_t;

/* the back end's dynamic vertex buffer */
typedef struct {
	int     storage;
	int     capacity;
	int     currentOffset;
	int     frameSerial;
	int     reserved;
	int     allocationSequence;
	int     reclaimSequence;
	int     freeBytes;
	struct {
		int offset;
		int size;
	}       allocations[512];       /* the NV fence ring */
} backEndDynamicBuffer_t;
/* debug plumes and polygons (RE_AddPlume, R_AddDebugPolygon); the lines and
 * strings are in tr_public.h with the client's */
typedef struct {
	vec3_t origin;
	vec4_t color;         /* alpha set live by RB_AddPlumeStrings */
	int    score;         /* the integer shown */
	int    startTime;     /* spawn time, ms */
	int    duration;      /* lifetime, ms */
} debugPlume_t;

/* one filled+wireframe debug polygon; its vertices live in tr.debug.polygonVertices */
typedef struct {
	vec4_t color;
	int    firstVert;
	int    vertCount;
} debugPolygon_t;

/* Debug-draw state. */
typedef struct rendererDebugState_s {
	int polygonVertexCapacity;
	int polygonVertexCount;
	vec3_t *polygonVertices;
	int polygonCapacity;
	int polygonCount;
	debugPolygon_t *polygons;
	int stringCapacity;
	int stringCount;
	trDebugString_t *strings;
	fontInfo_t *font;
	int locatedStringCount;
	trDebugString_t *locatedStrings;
	int lineCapacity;
	int lineCount;
	trDebugLine_t *lines;
	int locatedLineCount;
	trDebugLine_t *locatedLines;
	int plumeCount;
	int plumeCapacity;
	debugPlume_t *plumes;
	int immediateModeActive;
	unsigned int immediateMode;
	float immediateLineWidth;
	float immediateTexCoordS;
	float immediateTexCoordT;
	unsigned char immediateColorR;
	unsigned char immediateColorG;
	unsigned char immediateColorB;
	unsigned char immediateColorA;
	int reserved[3];
	int immediateVertexCount;
	int immediateVertexCapacity;
	polyVert_t *immediateVertices;
} rendererDebugState_t;
/* tr.pc: reset each frame by R_PerformanceCounters */
typedef struct {
	int c_sphere_cull_patch_in, c_sphere_cull_patch_clip, c_sphere_cull_patch_out;
	int c_box_cull_patch_in, c_box_cull_patch_clip, c_box_cull_patch_out;
	int c_leafs;
	int c_dlightSurfaces;
	int c_dlightSurfacesCulled;
} frontEndCounters_t;

/* tr's static vertex-memory pools: AGP (secondary), then video (primary) */
typedef struct {
	int memory;
	int limit;
	int used;
} trVertexMemoryPool_t;

#define MAX_MOD_KNOWN           2048
#define MAX_DRAWIMAGES          2048
#define MAX_LIGHTMAPS           128

/*
** trGlobals_t
**
** Most renderer globals are defined here.
** backend functions should never modify any of these fields,
** but may read fields that aren't dynamically modified
** by the frontend.
*/
typedef struct {
	qboolean        registered;             /* cleared at shutdown, set at beginRegistration */

	int             frameCount;             /* incremented every frame */
	int             viewCount;              /* incremented every view (twice a scene if portaled)
	                                         * and every R_MarkFragments call */
	int             frameSceneNum;          /* zeroed at RE_BeginFrame */

	qboolean        worldMapLoaded;
	world_t        *world;

	image_t        *defaultImage;
	image_t        *scratchImage[32];
	image_t        *dlightImage;            /* inverse-square highlight for projective adding */
	image_t        *flareImage;
	image_t        *whiteImage;             /* full of 0xff */
	image_t        *identityLightImage;     /* full of tr.identityLightByte */
	image_t        *grayImage;

	image_t        *screenImage;            /* RB_SaveScreen's copy of the framebuffer */
	int             screenImageWidth;
	int             screenImageHeight;
	int             screenImageSaveTime;
	float           screenImageSMax;
	float           screenImageTMax;

	shader_t       *defaultShader;
	shader_t       *shadowShader;
	shader_t       *screenImageShader;
	shader_t       *dlightShader;
	shader_t       *flareShader;
	shader_t       *spotLightShader;

	char            sunName[MAX_QPATH];            /* from the sky shader for this level */

	int             ignorePrecacheErrorCount;
	int             modelsFinishedLoading;
	int             delayedImageGroup;
	int             delayedImageGroupTriCount;
	int             delayedImageGroupTileMode;
	int             delayedImageGroupSequence;
	int             delayedImageCount;

	shader_t       *showTrisShader;
	shader_t       *showImagesShader;

	int             numLightmaps;
	image_t        *lightmaps[MAX_LIGHTMAPS];

	trRefEntity_t  *currentEntity;
	trRefEntity_t   worldEntity;            /* point currentEntity at this when rendering world */
	int             currentEntityNum;
	int             shiftedEntityNum;       /* currentEntityNum << QSORT_ENTITYNUM_SHIFT */
	model_t        *currentModel;

	viewParms_t     viewParms;

	float           identityLight;          /* 1.0 / ( 1 << overbrightBits ) */
	int             identityLightByte;      /* identityLight * 255 */
	int             overbrightBits;         /* r_overbrightBits->integer, but set to 0 if no hw gamma */

	orientationr_t  or;                     /* for current entity */

	trRefdef_t      refdef;

	int             viewCluster;

	vec3_t          sunLight;               /* from the sky shader for this level */
	vec3_t          sunDirection;

	int             maxEntityLights;
	int             diffuseSunQuality;
	int             diffuseSunSteps;
	float           diffuseSunSampleScale;

	frontEndCounters_t pc;
	int             frontEndMsec;           /* not in pc due to clearing issue */
	trStatistics_t *stats;

	/*
	** put large tables at the end, so most elements will be
	** within the +/32K indexed range on risc processors
	*/
	model_t        *models[MAX_MOD_KNOWN];
	int             numModels;

	int             xmodelRefreshModelIndex;
	int             xmodelRefreshLodIndex;
	int             xmodelRefreshSurfaceIndex;
	int             staticModelRefreshModelIndex;
	int             staticModelRefreshLodIndex;
	int             staticModelRefreshSurfaceIndex;
	int             worldRefreshSurfaceIndex;

	smRegisteredModel_t *registeredStaticModels[MAX_MOD_KNOWN];
	int             registeredStaticModelCount;

	int             numImages;
	image_t        *images[MAX_DRAWIMAGES];
	int             imageMemory;
	int             imageTotal;

	/* shader indexes from other modules will be looked up in tr.shaders[]
	 * shader indexes from drawsurfs will be looked up in sortedShaders[]
	 * lower indexed sortedShaders must be rendered first (opaque surfaces before translucent) */
	int             numShaders;
	shader_t       *shaders[MAX_SHADERS];
	shader_t       *sortedShaders[MAX_SHADERS];

	int             fragmentShaderCount;

	float           sinTable[FUNCTABLE_SIZE];
	float           squareTable[FUNCTABLE_SIZE];
	float           triangleTable[FUNCTABLE_SIZE];
	float           sawToothTable[FUNCTABLE_SIZE];
	float           inverseSawToothTable[FUNCTABLE_SIZE];

	trVertexMemoryPool_t staticVertexMemorySecondary;
	trVertexMemoryPool_t staticVertexMemoryPrimary;
	int             vertexStorageMode;      /* RB_SelectStorage's mode for dynamic vertexes */
	int             dynamicBufferFrameSerial;
	int             dynamicBufferMaxFrameSerial;
	int             cachedStaticModelStorageSource;
	surfaceType_t   cachedStaticModelSurfaceType;
	int             cachedStaticModelStorage;
	int             cachedStaticModelStorageOffset;
	int             vboStreamDraw;
	int             vboInterleaved;
	int             vboUsage;
	void          ( *stageIteratorFunc )( int portalPass );
	rendererDebugState_t debug;
} trGlobals_t;

typedef struct {
	int   c_surfaces, c_shaders, c_vertexes, c_indexes, c_totalIndexes;
	int   c_drawCalls;
	float c_overDraw;

	int   c_dlightVertexes;
	int   c_dlightIndexes;

	int   c_flareAdds;
	int   c_flareTests;
	int   c_flareRenders;

	int   msec;                             /* total msec for backend run */
} backEndCounters_t;

/*
** all state modified by the back end is seperated
** from the front end state
*/
typedef struct {
	trRefdef_t      refdef;
	viewParms_t     viewParms;
	orientationr_t  or;
	backEndCounters_t pc;
	qboolean        isHyperspace;
	trRefEntity_t  *currentEntity;
	dlight_t       *currentDlight;
	float           currentLightScale;
	qboolean        skyRenderedThisView;    /* flag for drawing sun */
	qboolean        endFramePending;

	qboolean        projection2D;           /* if qtrue, drawstretchpic doesn't need to change modes */
	byte            color2D[4];
#ifndef SINGLEPLAYER
	byte            color_allies[4];        /* color code 8 */
	byte            color_axis[4];          /* color code 9 */
#endif
	qboolean        vertexes2D;             /* shader needs to be finished */
	trRefEntity_t   entity2D;               /* currentEntity will point at this when doing 2D rendering */
	trRefEntity_t   debugEntity;            /* and at this for the debug draws */
	backEndDynamicBuffer_t dynamicBuffer;
} backEndState_t;

/* the sun sprite / flare / blind / glare state (s_sun) */
typedef struct {
	shader_t *spriteShader;
	float     spriteVerts[4][4];
	float     spriteSize;
	shader_t *flareShader;
	float     flareMinSize;
	float     flareMinDot;
	float     flareMaxSize;
	float     flareMaxDot;
	float     flareMaxAlpha;
	int       flareFadeInTime;
	int       flareFadeOutTime;
	float     blindMinDot;
	float     blindMaxDot;
	float     blindMaxDarken;
	int       blindFadeInTime;
	int       blindFadeOutTime;
	float     glareMinDot;
	float     glareMaxDot;
	float     glareMaxLighten;
	int       glareFadeInTime;
	int       glareFadeOutTime;
	float     currentBlindFraction;
	float     currentGlareFraction;
	int       lastUpdateTime;
} sunflare_t;

/* the per-stage arrays; a bundle's activeTexCoords point at its texcoords, or at
 * tess.texCoords when nothing changes them */
typedef struct stageVars {
	byte            colors[SHADER_MAX_VERTEXES][4];
	float          *activeTexCoords[NUM_TEXTURE_BUNDLES];
	float           texcoords[NUM_TEXTURE_BUNDLES][4 * SHADER_MAX_VERTEXES];
} stageVars_t;

/* tess.  xyz, texCoords and normal are flat because a surface's vertex
 * component count varies. */
typedef struct shaderCommands_s {
	unsigned short  indexes[SHADER_MAX_INDEXES];
	float           xyz[4 * SHADER_MAX_VERTEXES];
	float           texCoords[2][4 * SHADER_MAX_VERTEXES];
	byte            vertexColors[SHADER_MAX_VERTEXES][4];
	float           normal[3 * SHADER_MAX_VERTEXES];
	float           stageBitangents[3 * SHADER_MAX_VERTEXES];
	float           stageTangents[3 * SHADER_MAX_VERTEXES];
	stageVars_t     svars;
	unsigned int    constantColor255[SHADER_MAX_VERTEXES];
	int             vertexComponentCount;
	int             requiresVertexBasis;
	int             stageTangentsValid;
	int             stageBitangentsValid;
	shader_t       *shader;
	int             unused;
	float           shaderTime;
	trRefEntity_t  *entity;
	int             dlightBits;
	int             numIndexes;
	int             numVertexes;
	int             optimizedFirstVertex;
	int             optimizedVertexEnd;
	unsigned char   optimizedIndexes[262144];
	int             renderedIndexCount;
	int             renderedVertexCount;
	int             numPasses;                      /* info extracted from current shader */
	void          ( *currentStageIteratorFunc )( int portalPass );
	shaderStage_t **xstages;
} shaderCommands_t;

/* the light-vis cache: a slot, a bucket, and a slot as saved in the bsp */
typedef struct {
	int             key;          /* packed grid-cell key */
	byte            state;        /* 0 empty, 1 visible, 2 occluded */
	byte            sunSamples;   /* diffuse-sun visibility count */
	unsigned short  mask;         /* per-light bits + 0x8000 sun flag */
} lightVisSlot_t;

typedef struct {
	lightVisSlot_t  slots[32];
} lightVisBucket_t;
typedef struct {
	int             key;
	byte            state;
	byte            sunSamples[5];
	unsigned short  mask;
} lightVisDiskSlot_t;

typedef struct {
	vec3_t	xyz;
	float	lightmapCoords[2];	/* carried through the chop */
} markVert_t;

/* the back end's surface dispatch table, indexed by surfaceType_t */
typedef void ( *rb_surfaceFunc_t )( void *surf );

/* the GL state cache, shared with the win32 GL code */
typedef struct {
	int             currenttmu;
	int             currentClientTmu;
	int             currenttextures[8];
	int             texEnv[8];
	unsigned int    cap[8];                     /* the enabled texture target of each TMU */
	int             textureShaderEnabled[8];
	qboolean        finishCalled;
	int             faceCulling;
	int             glStateBits;
	int             clientStateBits;
	int             fogMode;
	int             fogHint;
	float           fogColor[4];
	float           fogStart;
	float           fogEnd;
	float           fogDensity;
	int             currentStorageMode;
	int             numEnabledLights;
	int             currentLightingEntity;
	int             currentLightingFlags;
	int             normalizeTarget;
	int             boundFragmentShader;
	const vertexProgram_t *boundVertexProgram;
} glstate_t;

/* ------------------------------------------------------------------------- *
 *  Cvars.
 * ------------------------------------------------------------------------- */
extern cvar_t *r_inGameVideo;
extern cvar_t *r_outsideMapEnts;
extern cvar_t *r_ati_fsaa_samples;
extern cvar_t *r_ati_truform_normalmode;
extern cvar_t *r_ati_truform_pointmode;
extern cvar_t *r_ati_truform_tess;
extern cvar_t *r_clear;
extern cvar_t *r_colorMipLevels;
extern cvar_t *r_cullBModels;
extern cvar_t *r_cullXModels;
extern cvar_t *r_customaspect;
extern cvar_t *r_customheight;
extern cvar_t *r_customwidth;
extern cvar_t *r_debugEntLight;
extern cvar_t *r_debugGLErrors;
extern cvar_t *r_debugOptTex;
extern cvar_t *r_debugSort;
extern cvar_t *r_detailTextures;
extern cvar_t *r_diffuseSunQuality;
extern cvar_t *r_diffuseSunSteps;
extern cvar_t *r_dlightQuality;
extern cvar_t *r_drawBModels;
extern cvar_t *r_drawSModels;
extern cvar_t *r_drawSun;
extern cvar_t *r_drawXModels;
extern cvar_t *r_drawentities;
extern cvar_t *r_drawworld;
extern cvar_t *r_dynamiclight;
extern cvar_t *r_entFullbright;
extern cvar_t *r_entLightCutoff;
extern cvar_t *r_entMinLight;
extern cvar_t *r_errorOnConflicts;
extern cvar_t *r_fastsky;
extern cvar_t *r_finish;
extern cvar_t *r_flareFadeIn;
extern cvar_t *r_flareFadeOut;
extern cvar_t *r_flareSize;
extern cvar_t *r_flares;
extern cvar_t *r_fog;
extern cvar_t *r_fullbright;
extern cvar_t *r_gamma;
extern cvar_t *r_graymap;
extern cvar_t *r_highLodDist;
extern cvar_t *r_ignore;
extern cvar_t *r_ignoreGLErrors;
extern cvar_t *r_intensity;
extern cvar_t *r_lockpvs;
extern cvar_t *r_lodViewDist;
extern cvar_t *r_lodscale;
extern cvar_t *r_lowLodDist;
extern cvar_t *r_maxEntLights;
extern cvar_t *r_maxTextureSize;
extern cvar_t *r_maxpolys;
extern cvar_t *r_maxpolyverts;
extern cvar_t *r_measureOverdraw;
extern cvar_t *r_mediumLodDist;
extern cvar_t *r_mem_agp;
extern cvar_t *r_mem_backend;
extern cvar_t *r_mem_manual;
extern cvar_t *r_mem_video;
extern cvar_t *r_minEntLightIntensity;
extern cvar_t *r_nobind;
extern cvar_t *r_nocull;
extern cvar_t *r_noportals;
extern cvar_t *r_norefresh;
extern cvar_t *r_offsetFactor;
extern cvar_t *r_offsetUnits;
extern cvar_t *r_optimizeBackend;
extern cvar_t *r_optimizeSModels;
extern cvar_t *r_optimizeTextures;
extern cvar_t *r_optimizeWorld;
extern cvar_t *r_overBrightBits;
extern cvar_t *r_picmip;
extern cvar_t *r_picmip2;
extern cvar_t *r_portalOnly;
extern cvar_t *r_portalbevels;
extern cvar_t *r_primitives;
extern cvar_t *r_printShaders;
extern cvar_t *r_profileDrawElements;
extern cvar_t *r_railCoreWidth;
extern cvar_t *r_railSegmentLength;
extern cvar_t *r_railWidth;
extern cvar_t *r_saveFontData;
extern cvar_t *r_showCullBModels;
extern cvar_t *r_showCullSModels;
extern cvar_t *r_showCullXModels;
extern cvar_t *r_showImages;
extern cvar_t *r_showLeafLights;
extern cvar_t *r_showaabbtrees;
extern cvar_t *r_shownormals;
extern cvar_t *r_showportals;
extern cvar_t *r_showsky;
extern cvar_t *r_showsurfcounts;
extern cvar_t *r_showtricounts;
extern cvar_t *r_showtris;
extern cvar_t *r_simpleMipMaps;
extern cvar_t *r_singleShader;
extern cvar_t *r_singlecell;
extern cvar_t *r_skipBackEnd;
extern cvar_t *r_skip_auto_config;
extern cvar_t *r_smc_enable;
extern cvar_t *r_speeds;
extern cvar_t *r_sunblind_fadein;
extern cvar_t *r_sunblind_fadeout;
extern cvar_t *r_sunblind_max_angle;
extern cvar_t *r_sunblind_max_darken;
extern cvar_t *r_sunblind_min_angle;
extern cvar_t *r_sunflare_fadein;
extern cvar_t *r_sunflare_fadeout;
extern cvar_t *r_sunflare_max_alpha;
extern cvar_t *r_sunflare_max_angle;
extern cvar_t *r_sunflare_max_size;
extern cvar_t *r_sunflare_min_angle;
extern cvar_t *r_sunflare_min_size;
extern cvar_t *r_sunflare_shader;
extern cvar_t *r_sunglare_fadein;
extern cvar_t *r_sunglare_fadeout;
extern cvar_t *r_sunglare_max_angle;
extern cvar_t *r_sunglare_max_lighten;
extern cvar_t *r_sunglare_min_angle;
extern cvar_t *r_sunsprite_shader;
extern cvar_t *r_sunsprite_size;
extern cvar_t *r_suntest;
extern cvar_t *r_swapDelay;
extern cvar_t *r_texturebits;
extern cvar_t *r_uiFullScreen;
extern cvar_t *r_vbo_interleave;
extern cvar_t *r_vbo_paranoia;
extern cvar_t *r_vbo_smc_static_draw;
extern cvar_t *r_vbo_stream_draw;
extern cvar_t *r_vc_makelog;
extern cvar_t *r_vc_showlog;
extern cvar_t *r_weightMipMaps;
extern cvar_t *r_xdebug;
extern cvar_t *r_zfar;
extern cvar_t *r_znear;
extern cvar_t *r_znear_depthhack;

/* ------------------------------------------------------------------------- *
 *  Globals.
 * ------------------------------------------------------------------------- */
extern backEndData_t *backEndData;
extern int registeredFontCount;
extern int asianLoaded;
extern int skyboxportal;
extern int drawskyboxportal;
extern int ftol_tempSpill;
extern int r_vc_numFills;
extern int r_vc_numFlushes;
extern int r_vc_maxEntries;
extern int r_vc_maxAssoc;
extern int max_polys;
extern int max_polyverts;
extern int r_firstSceneCorona;
extern int r_firstSceneDlight;
extern int r_firstSceneDrawSurf;
extern int r_firstSceneEntity;
extern int r_firstScenePoly;
extern int r_numcoronas;
extern int r_numdlights;
extern int r_numentities;
extern int r_numpolys;
extern int r_numpolyverts;
extern skyVertexStorage_t *s_skybox;
extern int s_waterCount;

extern const float colorDebugPortal[4];
extern int reverseBitsTableNeedsInitialization;
extern int dpvs_initialSetup;
extern surfaceType_t entitySurface;
extern float s_flipMatrix[16];

extern trGlobals_t tr;
extern backEndState_t backEnd;

extern shaderCommands_t tess;

extern glyphInfo_t asianGlyph;

extern static_model_cache_t r_smcCache;

extern rb_surfaceFunc_t rb_surfaceTable[SF_NUM_SURFACE_TYPES];

extern glstate_t glState;
extern cvar_t *r_arb_texture_cube_map;
extern cvar_t *r_arb_texture_env_add;
extern cvar_t *r_arb_texture_env_combine;
extern cvar_t *r_arb_texture_env_dot3;
extern cvar_t *r_arb_vertex_buffer_object;
extern cvar_t *r_arb_vertex_program;
extern cvar_t *r_ati_element_array;
extern cvar_t *r_ati_fragment_shader;
extern cvar_t *r_ati_pntriangles;
extern cvar_t *r_ati_vertex_array_object;
extern cvar_t *r_colorbits;
extern cvar_t *r_depthbits;
extern cvar_t *r_displayRefresh;
extern cvar_t *r_drawBuffer;
extern cvar_t *r_ext_compiled_vertex_array;
extern cvar_t *r_ext_draw_range_elements;
extern cvar_t *r_ext_rescale_normal;
extern cvar_t *r_ext_texture_filter_anisotropic;
extern cvar_t *r_ignorehwgamma;
extern cvar_t *r_logFile;
extern cvar_t *r_maxActiveTextures;
extern cvar_t *r_mode;
extern cvar_t *r_nv_fence;
extern cvar_t *r_nv_fog_dist;
extern cvar_t *r_nv_register_combiners;
extern cvar_t *r_nv_texture_shader;
extern cvar_t *r_nv_vertex_array_range;
extern cvar_t *r_stencilbits;
extern cvar_t *r_swapInterval;
extern cvar_t *r_verbose;

extern cvar_t *r_shadows;
extern cvar_t *r_portalsky;
extern cvar_t *r_lightmap;
extern cvar_t *r_lodbias;
extern cvar_t *r_nv_fogdist_mode;
extern cvar_t *r_optimize;
extern cvar_t *r_optimizeXModels;
extern cvar_t *r_textureMode;
extern cvar_t *r_vc_compile;
extern cvar_t *r_cheats;
extern float s_cloudTexCoords[6][9][9][2];
extern float sky_mins[2][6];   /* s mins, then t mins */
extern float sky_maxs[2][6];   /* s maxs, then t maxs */
extern int facing[16384];
extern int edgeDefs[524288];
extern int glfogNum;
extern world_t s_worldData;
extern sunflare_t s_sun;
extern glfog_t glfogsettings[9];
extern lightVisBucket_t viscache[8192];
extern cvar_t *r_fullscreen;

/* the debug-draw colors */
extern const vec4_t colorRed;
extern const vec4_t colorGreen;
extern const vec4_t colorBlue;
extern const vec4_t colorYellow;
extern const vec4_t colorLtYellow;
extern const vec4_t colorCyan;
extern const vec4_t colorLtCyan;
extern const vec4_t colorMdCyan;
extern const vec4_t colorWhite;
extern const vec4_t colorLtGrey;
extern const vec4_t colorOrange;

extern glconfig_t glConfig;

/*
====================================================================

FUNCTIONS, BY FILE

====================================================================
*/

/* tr_allocator.c */
int R_AllocMemoryATI( int firstPool, unsigned int size, int *offset );
int R_AllocMemoryNV( int firstPool, unsigned int size, void **memory );
int R_CreateBufferARB( int target, int size, const void *data, int usage );
int R_DeleteBuffersARB( void );
void R_InitAllocators( void );
void R_MemInfo_f( void );
void R_ShutdownAllocators( void );

/* tr_backend.c */
void GL_Bind( image_t *image );
void GL_ClientState( int stateBits );
void GL_Cull( int cullType );
void GL_DrawElementArrayATI( int numIndexes, int mode );
void GL_DrawElements( GLsizei numIndexes, GLenum mode, GLenum type, GLvoid *indices );
void GL_SelectTexture( int tmu );
void GL_State( unsigned long stateBits );
void GL_TexEnv( int env );
void RB_ExecuteRenderCommands( const void *data );
void RB_ShowImages( void );
void RE_StretchRaw( int destX, int destY, int destW, int destH, GLsizei width, GLsizei height, const unsigned char *pixels, int scratchIndex, int dirty );
void RE_UploadCinematic( int w, int h, GLsizei width, GLsizei height, const unsigned char *pixels, int scratchIndex, int dirty );

/* tr_bsp.c */
int RE_LoadWorldMap( const char *name, unsigned int *checksum );
int R_GetEntityToken( char *buffer, int bufferSize );
void R_IncrementalRefreshOptimizedWorldSurfaces_ARB( void );
void R_RefreshOptimizedWorldSurfaces_ARB( void );

/* tr_cmds.c */
void RE_BeginFrame( int stereoFrame );
void RE_BlendSavedScreen( int duration );
void RE_DrawQuadPic( const float (*positions)[2], const float (*texCoords)[2], qhandle_t hShader );
void RE_EndFrame( int *frontEndMsec, int *backEndMsec );
int RE_PickShader( float *start, float *dir, char *shaderName, char *surfaceNames, char *contentsNames, size_t size );
void RE_SaveScreen( void );
void RE_SetColor( const float *rgba );
void RE_StretchPic( float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader );
void RE_StretchPicGradient( float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader, const float *gradientColor, int gradientType );
void RE_StretchPicRotate( float x, float y, float w, float h, float s1, float t1, float s2, float t2, float angle, qhandle_t hShader );
void RE_TrackStatistics( trStatistics_t *statistics );
void R_AddDrawSurfCmd( int numDrawSurfs, drawSurf_t *drawSurfs );
void *R_GetCommandBuffer( unsigned int bytes );
void R_SyncRenderThread( void );

/* tr_debug.c */
void RB_BeginImmediateMode( void );
void RB_DrawDebug( void );
void RB_EndImmediateMode( void );
void RB_glBegin( GLenum result );
void RB_glColor3f( float r, float g, float b );
void RB_glColor3fv( const float *v );
void RB_glColor4f( float r, float g, float b, float a );
void RB_glEnd( void );
void RB_glTexCoord2f( float s, float t );
void RB_glVertex2f( float x, float y );
void RB_glVertex2i( int x, int y );
void RB_glVertex3f( float x, float y, float z );
void RB_glVertex3fv( const float *v );
void RE_AddPlume( const float *origin, int labelValue, const float *color, int duration );
void RE_LocateDebugLines( trDebugLine_t *lines, int count );
void RE_LocateDebugStrings( trDebugString_t *strings, int count );
void R_AddDebugBox( const float *mins, const float *maxs, const float *color );
void R_AddDebugLine( const float *start, const float *end, const float *color );
void R_AddDebugPolygon( const float *color, int vertexCount, const void *vertices );
void R_AddDebugString( const float *origin, const float *color, float scale, const char *text );
void R_AddScaledDebugString( const float *origin, const float *color, const char *text );
void R_InitDebug( void );
void R_ShutdownDebug( void );

/* tr_dpvs.c */
float RE_GetFarPlaneDist( void );
void RE_SetFarPlaneDist( float dist );
void R_AddWorldSurfaceNoCull( int dlightBits, msurface_t *surf );
void R_AddWorldSurfacesDPVS( void );
void R_SetPlaneSidesDPVS( dpvsPlane_t *result );

/* tr_flares.c */
void RB_RenderFlares( void );
void RB_UpdateSunFlare( shader_t *shader, float brightness, float size, float spriteSize, int fadeInMsec, int fadeOutMsec );
void RE_ClearFlares( void );

/* tr_font.c */
void RE_RegisterFont( const char *fontName, int pointSize, fontInfo_t *font, int imageTrack );
int RE_Text_ConsolePaint( float x, float y, int font, float scale, const float *colorIn, const void *text, float fixedWidth, int count, int style );
int RE_Text_ConsoleWidth( const void *text, int font, float scale, float fixedWidth, int count );
int RE_Text_Height( int fontHandle, float scale );
void RE_Text_Paint( float x, float y, int font, float scale, const float *color, const char *text, float charWidth, int limit, int style );
void RE_Text_PaintWithCursor( float x, float y, int font, float scale, const float *color, const char *text, int cursorPos, char cursorChar, float fixedAdvance, int limit, int style );
int RE_Text_Width( const char *text, int fontHandle, float scale, float fixedWidth, int maxChars );
double R_GetAsianScale( fontInfo_t *font, float scale );
glyphInfo_t *R_GetCharacterGlyph( unsigned int c, fontInfo_t *font );

/* tr_image.c */
void GL_TextureMode( const char *string );
int RE_GetImageMemory( void );
int RE_GetShaderFromModel( int modelIndex, int surfaceNum );
image_t *R_AllocImage( const char *name, unsigned int target, int width, int height, unsigned int flags, int imageTrack );
void R_CreateBuiltinImages( void );
image_t *R_CreateImage( char *name, int flags, int imageTrack, byte *pixels, int width, int height, int format, float *colorScale );
int R_CreateImageInternal( image_t *image, const float *colorScale, unsigned char *pixels, unsigned int uploadTarget, unsigned int format );
void R_DeleteTextures( void );
image_t *R_FindImageFile( char *name, int target, int flags, int trackType, const float *colorScale, float heightScale );
image_t *R_FindImageInstance( char *baseName, int trackType, char *mangledName, int disableDelay, shader_t *shader );
void R_FreeImage( image_t *image );
void R_FreeImageAllocations( void );
void R_GammaCorrect( unsigned char *buffer, int bytes );
void R_ImageList_f( void );
void R_LoadDelayedImages( void );
void R_ResetImageAllocations( void );
void R_SetColorMappings( void );
void R_SumOfUsedImages( int *imageMemoryOut, unsigned int *lightmapMemoryOut, unsigned int *textureMemoryOut );
void R_UpdateDelayLoadImage( image_t *image, shader_t *shader, int forceLoad );
void SaveJPG( const char *fileName, int quality, int width, unsigned int height, int flipped, const unsigned char *pixels );
image_t *R_ImageForTexnum( int texnum );

/* tr_init.c */
void GL_CheckErrors( const char *location );
qboolean R_GetModeInfo( int *width, int *height, float *windowAspect, int mode );
void R_Init( void );
void R_SetNVFogMode( void );

/* tr_light.c */
void R_DlightBmodel( bmodel_t *bmodel );
int R_GetStaticLightContributions( const float *point, float *scales, float *diffuseSun, dlight_t **lights );
int R_InitLightVisCacheFromBuffer( const lightVisDiskSlot_t *in, int size );
void R_InitLightVisHistory( void );
void R_PrecalcLightVisCache( unsigned int *checksum );
void R_SaveLightVisHistory( void );
void R_SetHwLightGlobals( void );
void R_SetupEntityLighting( trRefEntity_t *entity, const trRefdef_t *refdef );
void R_SetupStaticModelLighting( const trRefdef_t *refdef, trRefEntity_t *entity );
void R_ShowLightVisCachePoints( void );
void R_TransformDlights( int count, dlight_t *dl, orientationr_t *orient );
void R_VC_Stats_f( void );

/* tr_main.c */
int RE_RestoreFogState( unsigned int *src, unsigned int size );
int RE_SaveFogState( unsigned int *dst, unsigned int size );
void R_AddDrawSurf( int sortStorage, shader_t *shader, surfaceType_t *surface, int dlightBits, int fogIndex, int worldEntityFlag );
int R_CullLocalBox( vec3_t *bounds );
int R_CullPointAndRadius( const float *pt, float radius );
void R_Fog( glfog_t *fog );
void R_FogOff( void );
void R_FogOn( void );
void R_RenderView( viewParms_t *parms );
void R_RotateForModelEntity( trRefEntity_t *ent, viewParms_t *viewParms, orientationr_t *entOr );
void R_SetFog( int fogvar, int var1, int var2, float r, float g, float b, float density );
void R_SetFogColor( void );
void R_TransformClipToWindow( const float *clip, viewParms_t *view, float *normalized, float *window );
void R_TransformHomogenousModelToClip( const float *src, const float *modelMatrix, const float *projectionMatrix, float *eye, float *dst );
double R_UpdateOverTime( float current, float target, int fadeInTime, int fadeOutTime, int elapsed );

/* tr_marks.c */
int RE_MarkFragments( int numPoints, const vec3_t *points, const vec3_t projectionOrigin, const vec3_t projectionAxis[3], float projectionRadius, int maxPoints, polyVert_t *pointBuffer, int maxFragments, markFragment_t *fragmentBuffer, qhandle_t hShader );

/* tr_model.c */
void RE_BeginRegistration( glconfig_t *glConfigOut );
void RE_FinishLoadingModels( void );
int RE_GetIgnorePrecacheErrors( void );
XModel *RE_GetXModelByHandle( int handle );
qhandle_t RE_RegisterModel( const char *name, int imageTrack );
int RE_SetIgnorePrecacheErrors( int ignore );
model_t *R_AllocModel( void );
model_t *R_GetModelByHandle( qhandle_t handle );
void R_GetXModelBounds( vec3_t axis[3], DObj *dobj, float *mins, float *maxs );
void R_IncrementalRefreshXModels_ARB( int refreshFlags );
void R_ModelBounds( qhandle_t handle, float *mins, float *maxs );
void R_RefreshXModels_ARB( int refreshFlags );

/* tr_scene.c */
void RE_AddCoronaToScene( const float *origin, float r, float g, float b, float scale, int id, int flags );
void RE_AddLightToScene( const float *origin, float radius, float r, float g, float b );
void RE_AddPolyToScene( qhandle_t hShader, int numVerts, const polyVert_t *verts );
void RE_AddPolysToScene( qhandle_t hShader, int numVerts, const polyVert_t *verts, int numPolys );
void RE_AddRefEntityToScene( const refEntity_t *ent, renderer_static_model_t *staticModelLighting );
void RE_ClearScene( void );
void RE_RenderScene( const refdef_t *fd );
void R_AddPolygonSurfaces( void );
double R_GetLodDist( const refEntity_t *ent );

/* tr_shade.c */
void RB_BeginSurface( shader_t *shader, int vertexComponentCount );
void RB_BindAnimatedImage( const textureBundle_t *bundle );
int RB_BuildDlightArrays( float *texCoords, byte *colors, const dlight_t *dl, unsigned short *hitIndexes );
void RB_ChooseSurfaceCountColor( int indexCount, byte *color );
void RB_ComputeColors( shaderStage_t *stage );
void RB_ComputeTexCoords( shaderStage_t *stage );
void RB_EndMultitexture( void );
void RB_EndSurface( void );
void RB_EndSurface_Optimized( void );
image_t *RB_GetAnimatedImage( int tmu, const textureBundle_t *bundle );
void RB_SelectStorage( int storageMode );
void RB_SelectStorageATI( int storageMode );
void RB_SetIteratorFog( void );
void RB_SetupMultitexture( shaderStage_t *stage, GLvoid **texCoordPointers, GLsizei stride );
void RB_SetupMultitextureATI( shaderStage_t *stage, int arrayObject, int *offsets, int stride );
void RB_SetupStageATI( shaderStage_t *stage, int arrayObject, int offsets, int stride );
void RB_StageIteratorGeneric( int portalPass );

/* tr_shade_arb.c */
void RB_StageIteratorGenericARB( int portalPass );

/* tr_shade_ati.c */
void RB_StageIteratorGenericATI( int portalPass );

/* tr_shade_calc.c */
void GlobalPositionToLocal( float *world, float *out );
void RB_CalcAlphaFromEntity( unsigned char *dstColors );
void RB_CalcAlphaFromOneMinusEntity( unsigned char *dstColors );
void RB_CalcColorFromEntity( unsigned char *dstColors );
void RB_CalcColorFromOneMinusEntity( unsigned char *dstColors );
void RB_CalcCubeMapBumpmapFrameTexCoords( float *st );
void RB_CalcCubeMapDot3ReflectTexCoords( float *out, int startIndex );
void RB_CalcCubeMapEyeToVertexTexCoords( float *st );
void RB_CalcCubeMapLightHalfAngleTexCoords( float *st );
void RB_CalcCubeMapLightVectorTexCoords( float *st );
void RB_CalcCubeMapReflectionTexCoords( float *st );
void RB_CalcCubeMapSunHalfAngleTexCoords( float *st );
void RB_CalcCubeMapTbnTexCoords( float *out, int startIndex );
void RB_CalcCubeMapVertexToEyeTexCoords( float *st );
void RB_CalcDiffuseColor( unsigned char *colors );
void RB_CalcEnvironmentTexCoords( float *st );
void RB_CalcRotateTexCoords( float degsPerSecond, float *st );
void RB_CalcScaleTexCoords( const float *scale, float *st );
void RB_CalcScrollTexCoords( const float *scrollSpeed, float *st );
void RB_CalcSpecularAlpha( unsigned char *alphas );
void RB_CalcStretchTexCoords( const waveForm_t *wf, float *st );
void RB_CalcSwapTexCoords( float *st );
void RB_CalcTangentSpace( void );
void RB_CalcTransformTexCoords( texModInfo_t *tmi, float *st );
void RB_CalcTurbulentTexCoords( float *st, waveForm_t *wf );
void RB_CalcWaveAlpha( const waveForm_t *wf, unsigned char *dstColors );
void RB_CalcWaveColor( unsigned char *dstColors, const waveForm_t *wf );
void RB_DeformTessGeometry( void );
int myftol( float value );

/* tr_shade_nv.c */
void RB_SelectStorageNV( int storage );
void RB_StageIteratorGenericNV( int portalPass );

/* tr_shader.c */
int CompareMergableShaders( const shader_t *s1, const shader_t *s2, const image_t *mergeImageA, const image_t *mergeImageB );
char *RE_GetShaderName( qhandle_t hShader );
qhandle_t RE_RegisterShader( const char *name, int imageTrack );
qhandle_t RE_RegisterShaderNoMip( const char *name, int imageTrack );
shader_t *R_CacheableStaticModelShader( shader_t *sourceShader );
shader_t *R_FindShader( const char *name, int lightmapIndex, int mipmap, int imageTrack );
shader_t *R_GetShaderByHandle( qhandle_t hShader );
void R_InitShaders( void );
void R_MergeShadersForImageSheets( void );
int R_RemapTextureCoordinatesForSheet( const shader_t *shader, float (*texCoords)[2], int numVerts );
void R_SetupTextureCoordinateRemap( const shader_t *shader, float *scale, float *offset, int *outTallAxis, int *outWideAxis );
void R_ShaderList_f( void );

/* tr_shadows.c */
void RB_ProjectionShadowDeform( void );
void RB_ShadowFinish( void );
void RB_ShadowTessEnd( void );

/* tr_sky.c */
void RB_CalcSunBlind( float *outBlind, float *outGlare, float visibility );
void RB_StageIteratorSky( int portalPass );
void R_FlushSun( void );
void R_InitSkyTexCoords( float cloudHeight );
void R_LoadSunThroughCvars( const char *sunName );
void R_LoadSun_f( void );
void R_SaveSun_f( void );
void R_SetSkyBox( skyVertexStorage_t *skyBox );
void R_SunHelp_f( void );

/* tr_staticmodel.c */
void RB_SurfaceStaticModel( smSurface_t *surf );
void RB_SurfaceStaticModelATI( smSurface_t *surf );
void RB_SurfaceStaticModelCached( static_model_leaf_t *cached );
void RB_SurfaceStaticModelT2N3V3_ARB( smSurface_t *surf );
void RB_SurfaceStaticModelT2N3V3_Generic( smSurface_t *surf );
void RB_SurfaceStaticModelT2N3V3_NV( smSurface_t *surf );
void RB_SurfaceStaticModelT2V3_ARB( smSurface_t *surf );
void RB_SurfaceStaticModelT2V3_Generic( smSurface_t *surf );
void RB_SurfaceStaticModelT2V3_NV( smSurface_t *surf );
void R_AddStaticModelSurfaces( trRefEntity_t *refEntity );
void R_CreateStaticModel( world_t *unused, char *name, float *origin, float *angles, float *scale, float *color );
void R_FinishLoadingStaticModels( void );
void R_IncrementalRefreshStaticModels_ARB( char refreshFlags );
void R_RefreshStaticModels_ARB( char refreshFlags );
void R_ShutdownStaticModels( void );

/* tr_staticmodelcache.c */
static_model_leaf_t *R_CacheStaticModelSurface( smSurface_t *source, renderer_static_model_t *owner, int surfaceIndex, trRefEntity_t *entity, float *inverseAxis );
void R_InitStaticModelCache( void );
void R_StaticModelCacheFlush_f( void );
void R_StaticModelCacheStats_f( void );
void R_UsedCachedStaticModelSurface( static_model_leaf_t *surface );

/* tr_surface.c */
void RB_AddQuadStamp( float *up, float *left, int *color, float *origin );
void RB_AddQuadStampExt( float *origin, float *left, float *up, int *color, float s1, float t1, float s2, float t2 );
void RB_CheckOverflow( int verts, int indexes );

/* tr_vertexprogram.c */
void R_DeleteVertexPrograms( void );
vertexProgram_t *R_FindVertexProgram( const char *name );

/* tr_water.c */
void FFT_Init( void );
void RB_UploadWaterTexture( water_t *water, int time, int textureUnit );
water_t *R_GetWaterTexture( water_t *config );

/* tr_world.c */
void R_AddBrushModelSurfaces( trRefEntity_t *ent );
mnode_t *R_PointInLeaf( const float *p );

/* tr_xanim.c */
void RB_SurfaceXModelRigid( xmodelDrawSurf_t *ds );
int RB_SurfaceXModelRigidARB( xmodelDrawSurf_t *ds );
void RB_SurfaceXModelRigidATI( xmodelDrawSurf_t *ds );
void RB_SurfaceXModelRigidNV( xmodelDrawSurf_t *ds );
void RB_SurfaceXModelRigidSSE( xmodelDrawSurf_t *ds );
void RB_SurfaceXModelWeight( xmodelDrawSurf_t *ds );
void RB_SurfaceXModelWeightSSE( xmodelDrawSurf_t *ds );
void R_AddXModelSurfaces( trRefEntity_t *ent );

/* win_gamma.c */
void GLimp_SetGamma( unsigned char *red, unsigned char *green, unsigned char *blue );
void WG_CheckHardwareGamma( void );
void WG_RestoreGamma( void );

/* win_glimp.c */
void GLimp_EndFrame( void );
void GLimp_Init( void );
void GLimp_Shutdown( void );
void GLimp_LogComment( char *comment );

/* win_qgl.c */
qboolean QCL_Init( const char *dllname );
void QGL_EnableDrawProfiling( qboolean enable );
void QGL_EnableErrorChecking( qboolean enable );
void QGL_EnableLogging( qboolean enable );
void QGL_Shutdown( void );

/* xmodel_optimize.c */
void XSurfaceOptimize( XSurface *surf, int ( *alloc )( int ) );
void XSurfaceRefresh_ARB( XSurface *surf, int refreshMask );

/* com_math.c */
float AngleMod( float a );
void AxisCopy( vec3_t in[3], vec3_t out[3] );
int BoxOnPlaneSide( const vec3_t emins, const vec3_t emaxs, cplane_t *p );
void SetPlaneSignbits( cplane_t *out );
void ExpandBounds( const vec3_t mins, vec3_t outMins, const vec3_t maxs, vec3_t outMaxs );
void MakeNormalVectors( const vec3_t forward, vec3_t right, vec3_t up );
float *MatrixInverse44( const float in[16], float out[16] );
void MatrixTransformVector( const vec3_t in, vec3_t matrix[3], vec3_t out );
float ColorNormalize( const vec3_t in, vec3_t out );
void Perp2D( vec3_t out, const vec3_t in );
void RotatePointAroundVector( vec3_t dst, const vec3_t dir, const vec3_t point, float degrees );
vec_t VectorMax( const vec3_t v );
vec_t VectorNormalize2D( float *v );
void VectorRotate( vec3_t in, vec3_t matrix[3], vec3_t out );
vec_t _DotProduct( const vec3_t v1, const vec3_t v2 );
void _VectorCopy( const vec3_t in, vec3_t out );
float __fsqrt( float number );

/* q_parse.c */
void Com_ParseReturnToMark( char **data_p, com_parse_mark_t *mark );
void Com_ParseSetMark( com_parse_mark_t *mark, char **data_p );
int Com_SkipBracedSection( char **data_p, int depth );

/* common.c, crt_thunks.c */
void *Hunk_AllocXModelPrecacheMesh( int size );
void qsort_m( void *base, unsigned int num, unsigned int width, int ( *comp )( const void *, const void * ) );

/* sv_game_mp.c */
void LocalMatrixTransformVector43( const vec3_t in, const float m[], vec3_t out );

/* xanim */
void DObjGetSurfaces( unsigned int *partBits, DObj *dobj, DSurface *out, const int *lodIndices );

#ifndef SINGLEPLAYER
// the bsp lumps
int LongNoSwap( int l );
#undef LittleLong
#define LittleLong( l )     LongNoSwap( l )
#endif
#endif /* TR_LOCAL_H */
