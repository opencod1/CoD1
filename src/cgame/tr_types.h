// tr_types.h -- the renderer types that the cgame and ui modules share with
// the refresh system

#ifndef __TR_TYPES_H
#define __TR_TYPES_H

#include "../universal/q_shared.h"

#define MAX_CORONAS     32
#define MAX_DLIGHTS     32          // can't be increased, because bit flags are used on surfaces
#ifdef SINGLEPLAYER
#define MAX_ENTITIES    2048
#else
#define MAX_ENTITIES    1024
#endif

// renderfx flags
#define RF_THIRD_PERSON     2       // don't draw through eyes, only mirrors (player bodies, chat sprites)
#define RF_FIRST_PERSON     4       // only draw through eyes (view weapon, damage blood blob)
#define RF_DEPTHHACK        8       // for view weapon Z crunching
#define RF_NOSHADOW         64      // don't add stencil shadows
#define RF_FORKED           0x400   // lightning forks
#define RF_TAPERED          0x800   // lightning tapers
#define RF_GROW             0x1000  // lightning grows

#define RF_LIGHTING_ORIGIN  128     // use refEntity->lightingOrigin instead of refEntity->origin
									// for lighting.  This allows entities to sink into the floor
									// with their origin going solid, and allows all parts of a
									// player to get the same lighting

// refdef flags
#define RDF_NOWORLDMODEL    1       // used for player configuration screen
#define RDF_HYPERSPACE      4       // teleportation effect
#define RDF_SKYBOXPORTAL    8
#define RDF_DRAWSKYBOX      16
#define RDF_UNDERWATER      32      // so the renderer knows to use underwater fog when the player is underwater
#define RDF_DRAWINGSKY      64

typedef struct polyVert_t {
	vec3_t xyz;
	float st[2];
	float lightmap[2];
	byte modulate[4];
} polyVert_t;

typedef struct poly_s {
	qhandle_t hShader;
	int numVerts;
	polyVert_t *verts;
} poly_t;

// markfragments are returned by R_MarkFragments()
typedef struct markFragment_t {
	qhandle_t markShader;           // shader of the surface the fragment was clipped from
	int firstPoint;
	int numPoints;
} markFragment_t;

typedef enum {
	RT_MODEL,
	RT_DOBJ,
	RT_STATICMODEL,
	RT_POLY,
	RT_SPRITE,
	RT_SPLASH,                      // ripple effect
	RT_BEAM,
	RT_RAIL_CORE,
	RT_RAIL_CORE_TAPER,             // a modified core that creates a properly texture mapped core that's wider at one end
	RT_RAIL_RINGS,
	RT_LIGHTNING,
	RT_PORTALSURFACE,               // doesn't draw anything, just info for portals
	RT_ORIENTED_QUAD,
	RT_LINE,
	RT_ELECTRICITY,
	RT_CYLINDER,

	RT_MAX_REF_ENTITY_TYPE
} refEntityType_t;

typedef struct refEntity_t {
	refEntityType_t reType;
	int renderfx;
	qhandle_t hModel;               // opaque type outside refresh

	// most recent data
	vec3_t lightingOrigin;          // so multi-part models can be lit identically (RF_LIGHTING_ORIGIN)
	float shadowPlane;              // projection shadows go here, stencils go slightly lower

	vec3_t axis[3];                 // rotation vectors
	float nonNormalizedAxes;        // axis are not normalized, this is their scale
	vec3_t origin;                  // also used as MODEL_BEAM's "from"
	int frame;                      // also used as MODEL_BEAM's diameter

	// previous data for frame interpolation
	vec3_t oldorigin;               // also used as MODEL_BEAM's "to"
	int oldframe;
	float backlerp;                 // 0.0 = current, 1.0 = old; a sprite's height

	// texturing
	qhandle_t customShader;         // use one image for the entire thing

	// misc
	byte shaderRGBA[4];             // colors used by rgbgen entity shaders
	float shaderTexCoord[2];        // texture coordinates used by tcMod entity modifiers
	float shaderTime;               // subtracted from refdef time to control effect start times

	// extra sprite information
	float radius;
	float rotation;

	vec3_t fireRiseDir;
	struct DObj_s *dobj;
	struct centity_s *owner;        // handed back through CG_DObjCalcPose
	struct smRegisteredModel_s *staticModel;
} refEntity_t;

#define MAX_RENDER_STRINGS          8
#define MAX_RENDER_STRING_LENGTH    32

typedef struct refdef_s {
	int x, y, width, height;
	float fov_x, fov_y;
	vec3_t vieworg;
	vec3_t viewaxis[3];             // transformation matrix
	int time;                       // time in milliseconds for shader effects and other time dependent rendering issues
	int rdflags;                    // RDF_NOWORLDMODEL, etc
} refdef_t;

// font support
typedef struct {
	int height;                     // number of scan lines
	int top;                        // top of glyph in buffer
	float vertBearing;
	float horzBearing;
	float xSkip;                    // x adjustment
	int imageWidth;                 // width of actual image
	int imageHeight;                // height of actual image
	float s;                        // x offset in image where glyph starts
	float t;                        // y offset in image where glyph starts
	float s2;
	float t2;
	qhandle_t glyph;                // handle to the shader with the glyph
	char shaderName[32];
} glyphInfo_t;

typedef struct {
	glyphInfo_t glyphs[256];
	float glyphScale;
	float fontHeight;
	char name[MAX_QPATH];
} fontInfo_t;

// the client's per-frame statistics, filled in when it asks with RE_TrackStatistics
typedef struct {
	int c_indexes;
	int c_totalIndexes;
	int c_vertexes;
	int c_drawCalls;
	int c_imageMemory;
	int c_lightmapMemory;
	int c_textureMemory;
	int c_refents;
	float dc;
} trStatistics_t;

/*
** glconfig_t
**
** Contains variables specific to the OpenGL configuration
** being run right now.  These are constant once the OpenGL
** subsystem is initialized.
*/
typedef struct glconfig_t {
	char *renderer_string;
	char *vendor_string;
	char *version_string;
	char *extensions_string;
	char *wextensions_string;       // WGL extensions
	int maxTextureSize;             // queried from GL
	int maxActiveTextures;          // multitexture ability
	int maxLights;
	int colorBits;
	int depthBits;
	int stencilBits;
	int deviceSupportsGamma;
	int anisotropicAvailable;
	float maxAnisotropy;
	int textureEnvAddAvailable;
	int textureCubeMap;
	int textureEnvCombine;
	int textureEnvDot3;
	int ARBVertexBufferObject;
	int ARBVertexProgram;
	int rescaleNormal;
	int NVFogAvailable;
	int NVFogMode;
	int NVVertexArrayRange;
	int NVFenceAvailable;
	int NVRegisterCombiners;
	int NVTextureShader;
	int ATIMaxTruformTess;                  // for truform support
	int ATINormalMode;
	int ATIPointMode;
	int ATIVertexArrayObject;
	int ATIElementArray;
	int ATIFragmentShader;
	int vidWidth;
	int vidHeight;
	// aspect is the screen's physical width / height, which may be different
	// than scrWidth / scrHeight if the pixels are non-square
	// normal screens should be 4/3, but wide aspect monitors may be 16/9
	float windowAspect;
	int displayFrequency;
	// synonymous with "does rendering consume the entire screen?", therefore
	// a Voodoo or Voodoo2 will have this set to TRUE, as will a Win32 ICD that
	// used CDS.
	int isFullscreen;
	int stereoEnabled;
	qboolean smpActive;             // dual processor
} glconfig_t;

/* the client's debug-draw records, handed over through LocateDebugStrings and
 * LocateDebugLines */
typedef struct {
	vec3_t   start;
	vec3_t   end;
	vec4_t   color;
	qboolean depthTest;
} trDebugLine_t;

typedef struct {
	vec3_t xyz;
	vec4_t color;
	float  scale;
	char   text[96];
} trDebugString_t;

#endif  // __TR_TYPES_H
