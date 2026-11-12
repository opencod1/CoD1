#include "../qcommon/qcommon.h"
#include "tr_local.h"

float s_cloudTexCoords[6][9][9][2];
float sky_mins[2][6];                   /* s mins, then t mins */
float sky_maxs[2][6];                   /* s maxs, then t maxs */
float sky_max;
float sky_min;
float s_cloudTexP[6][9][9];
skyVertexStorage_t *s_skybox;

/* the sun sprite / flare / blind / glare state */
sunflare_t s_sun;

/* -------------------------------------------------------------------------
 *  Sky grid geometry.  Each cube face is a 9x9 grid of vertices (8 sky
 *  subdivisions).
 * ------------------------------------------------------------------------- */
#define SKYBOX_FACE_COUNT   6
#define SKY_GRID_SIDE       9
#define SKY_GRID_CENTER     4
#define SKY_VERTEX_COUNT    ( SKYBOX_FACE_COUNT * SKY_GRID_SIDE * SKY_GRID_SIDE )
#define SKY_SUBDIVISIONS        8
#define HALF_SKY_SUBDIVISIONS   ( SKY_SUBDIVISIONS / 2 )
#define MAX_CLIP_VERTS          64

/* -------------------------------------------------------------------------
 *  One sky-grid vertex as uploaded to the vertex buffer: a 2D texcoord
 *  followed by a homogeneous position.
 * ------------------------------------------------------------------------- */
typedef struct {
	float texCoord[2];
	float position[4];
} skyVertex_t;

#define SKY_VERTEX_BYTES        ( SKY_VERTEX_COUNT * sizeof( skyVertex_t ) )

enum {
	SKYVB_CLIENT,           /* client memory (glLockArraysEXT path) */
	SKYVB_ARB_BUFFER,       /* ARB vertex buffer object */
	SKYVB_ATI_OBJECT,       /* ATI object buffer */
	SKYVB_NV_MEMORY         /* NV vertex-array-range / hunk memory */
};

static int sky_texorder[6] = { 0, 2, 1, 3, 4, 5 };

static const char *r_sunCvarNames[20] = {
	"r_sunsprite_shader",
	"r_sunsprite_size",
	"r_sunflare_shader",
	"r_sunflare_min_size",
	"r_sunflare_min_angle",
	"r_sunflare_max_size",
	"r_sunflare_max_angle",
	"r_sunflare_max_alpha",
	"r_sunflare_fadein",
	"r_sunflare_fadeout",
	"r_sunblind_min_angle",
	"r_sunblind_max_angle",
	"r_sunblind_max_darken",
	"r_sunblind_fadein",
	"r_sunblind_fadeout",
	"r_sunglare_min_angle",
	"r_sunglare_max_angle",
	"r_sunglare_max_lighten",
	"r_sunglare_fadein",
	"r_sunglare_fadeout"
};

static const char *r_sunCvarHelp[20] = {
	"name for static sprite; can be any shader",
	"diameter in pixels at 640x480 and 80 fov",
	"name for flare effect; can be any shader",
	"smallest size of flare effect in pixels at 640x480",
	"angle from sun in degrees outside which effect is 0",
	"largest size of flare effect in pixels at 640x480",
	"angle from sun in degrees inside which effect is max",
	"0-1 vertex color and alpha of sun at max effect",
	"time in seconds to fade alpha from 0% to 100%",
	"time in seconds to fade alpha from 100% to 0%",
	"angle from sun in degres outside which blinding is 0",
	"angle from sun in degres inside which blinding is max",
	"0-1 fraction for how black the world is at max blind",
	"time in seconds to fade blind from 0% to 100%",
	"time in seconds to fade blind from 100% to 0%",
	"angle from sun in degres outside which glare is 0",
	"angle from sun in degres inside which glare is max",
	"0-1 fraction for how white the world is at max glare",
	"time in seconds to fade glare from 0% to 100%",
	"time in seconds to fade glare from 100% to 0%"
};


static float sky_clip[6][3] = {
	{  1.0f,  1.0f,  0.0f },
	{  1.0f, -1.0f,  0.0f },
	{  0.0f, -1.0f,  1.0f },
	{  0.0f,  1.0f,  1.0f },
	{  1.0f,  0.0f,  1.0f },
	{ -1.0f,  0.0f,  1.0f }
};

/* AddSkyPolygon's world-vector -> face-ST axis map. */
static int vec_to_st[6][3] = {
	{ -2,  3,  1 },
	{  2,  3, -1 },
	{  1,  3,  2 },
	{ -1,  3, -2 },
	{ -2, -1,  3 },
	{ -2,  1, -3 }
};

/* MakeSkyVec's face-ST -> world-vector axis map. */
static int st_to_vec[6][3] = {
	{  3, -1,  2 },
	{ -3,  1,  2 },
	{  1,  3,  2 },
	{ -1, -3,  2 },
	{ -2, -1,  3 },
	{  2, -1, -3 }
};

/*
=================
AddSkyPolygon

Fold a clipped polygon into the dominant cube face's s/t bounds.
=================
*/
void AddSkyPolygon( int nump, float *vecs ) {
	int    i, j;
	vec3_t v, av;
	float  s, t, dv;
	int    axis;
	float *vp;

	/* decide which face it maps to */
	VectorCopy( vec3_origin, v );
	for ( i = 0, vp = vecs; i < nump; i++, vp += 3 ) {
		VectorAdd( vp, v, v );
	}
	av[0] = fabs( v[0] );
	av[1] = fabs( v[1] );
	av[2] = fabs( v[2] );
	if ( av[0] > av[1] && av[0] > av[2] ) {
		if ( v[0] < 0 )
			axis = 1;
		else
			axis = 0;
	} else if ( av[1] > av[2] && av[1] > av[0] ) {
		if ( v[1] < 0 )
			axis = 3;
		else
			axis = 2;
	} else {
		if ( v[2] < 0 )
			axis = 5;
		else
			axis = 4;
	}

	/* project new texture coords */
	for ( i = 0; i < nump; i++, vecs += 3 ) {
		j = vec_to_st[axis][2];
		if ( j > 0 )
			dv = vecs[j - 1];
		else
			dv = -vecs[-j - 1];
		if ( dv < 0.001 )
			continue;                            /* don't divide by zero */
		j = vec_to_st[axis][0];
		if ( j < 0 )
			s = -vecs[-j - 1] / dv;
		else
			s = vecs[j - 1] / dv;
		j = vec_to_st[axis][1];
		if ( j < 0 )
			t = -vecs[-j - 1] / dv;
		else
			t = vecs[j - 1] / dv;

		if ( s < sky_mins[0][axis] )
			sky_mins[0][axis] = s;
		if ( t < sky_mins[1][axis] )
			sky_mins[1][axis] = t;
		if ( s > sky_maxs[0][axis] )
			sky_maxs[0][axis] = s;
		if ( t > sky_maxs[1][axis] )
			sky_maxs[1][axis] = t;
	}
}

/*
=================
ClipSkyPolygon

Recursively clip a polygon against the six sky-box planes; a fully clipped
polygon (stage 6) is projected onto the sky bounds.  vecs needs one spare
vertex because the polygon is closed in place before it is split.
=================
*/
void ClipSkyPolygon( int nump, float *vecs, int stage ) {
	const float *norm;
	float       *v;
	qboolean     front, back;
	float        d, e;
	float        dists[MAX_CLIP_VERTS];
	int          sides[MAX_CLIP_VERTS];
	vec3_t       newv[2][MAX_CLIP_VERTS];
	int          newc[2];
	int          i, j;

	if ( nump > MAX_CLIP_VERTS - 2 )
		ri.Error( ERR_DROP, "\x15" "ClipSkyPolygon: MAX_CLIP_VERTS" );
	if ( stage == 6 ) {
		/* fully clipped, so draw it */
		AddSkyPolygon( nump, vecs );
		return;
	}

	front = back = qfalse;
	norm = sky_clip[stage];
	for ( i = 0, v = vecs; i < nump; i++, v += 3 ) {
		d = DotProduct( v, norm );
		if ( d > 0.1f ) {                      /* ON_EPSILON */
			front = qtrue;
			sides[i] = 0;                        /* SIDE_FRONT */
		} else if ( d < -0.1f ) {
			back = qtrue;
			sides[i] = 1;                        /* SIDE_BACK */
		} else
			sides[i] = 2;                        /* SIDE_ON */
		dists[i] = d;
	}

	if ( !front || !back ) {
		/* not clipped */
		ClipSkyPolygon( nump, vecs, stage + 1 );
		return;
	}

	/* clip it */
	sides[i] = sides[0];
	dists[i] = dists[0];
	VectorCopy( vecs, (vecs + (i * 3)) );
	newc[0] = newc[1] = 0;

	for ( i = 0, v = vecs; i < nump; i++, v += 3 ) {
		switch ( sides[i] ) {
			case 0:
				VectorCopy( v, newv[0][newc[0]] );
				newc[0]++;
				break;
			case 1:
				VectorCopy( v, newv[1][newc[1]] );
				newc[1]++;
				break;
			case 2:
				VectorCopy( v, newv[0][newc[0]] );
				newc[0]++;
				VectorCopy( v, newv[1][newc[1]] );
				newc[1]++;
				break;
		}

		if ( sides[i] == 2 || sides[i + 1] == 2 || sides[i + 1] == sides[i] )
			continue;

		d = dists[i] / (dists[i] - dists[i + 1]);
		for ( j = 0; j < 3; j++ ) {
			e = v[j] + d * (v[j + 3] - v[j]);
			newv[0][newc[0]][j] = e;
			newv[1][newc[1]][j] = e;
		}
		newc[0]++;
		newc[1]++;
	}

	/* continue */
	ClipSkyPolygon( newc[0], newv[0][0], stage + 1 );
	ClipSkyPolygon( newc[1], newv[1][0], stage + 1 );
}

/*
=================
ClearSkyBox

Reset every face's s/t bounds.
=================
*/
void ClearSkyBox( void ) {
	int i;

	for ( i = 0; i < 6; i++ ) {
		sky_mins[0][i] = sky_mins[1][i] =  9999.0f;
		sky_maxs[0][i] = sky_maxs[1][i] = -9999.0f;
	}
}

/*
====================
RB_ClipSkyPolygons

Project every tessellated triangle onto the sky box to grow the per-face
bounds.
====================
*/
void RB_ClipSkyPolygons( shaderCommands_t *input ) {
	vec3_t p[5];                             /* one spare vertex for the in-place close */
	int    i, j;

	ClearSkyBox();

	for ( i = 0; i < input->numIndexes; i += 3 ) {
		for ( j = 0; j < 3; j++ ) {
			VectorSubtract( &input->xyz[input->indexes[i + j] * input->vertexComponentCount],
			                backEnd.viewParms.or.origin, p[j] );
		}
		ClipSkyPolygon( 3, p[0], 0 );
	}
}

/*
=================
MakeSkyVec

Map a face-local (s,t) in [-1,1] to a world direction (position, a vec4 whose
w is 0) and, if texCoord is non-NULL, the clamped sky-image texcoord.
=================
*/
void MakeSkyVec( float s, float t, int axis, float *texCoord, float *position ) {
	float source[3];
	int   sel, c;

	source[0] = s;
	source[1] = t;
	source[2] = 1.0f;

	for ( c = 0; c < 3; c++ ) {
		sel = st_to_vec[axis][c];
		if ( sel < 0 )
			position[c] = -source[-sel - 1];
		else
			position[c] = source[sel - 1];
	}
	position[3] = 0.0f;

	/* avoid bilerp seam */
	s = (s + 1.0f) * 0.5f;
	t = (t + 1.0f) * 0.5f;
	if ( s < sky_min )      s = sky_min;
	else if ( s > sky_max ) s = sky_max;
	if ( t < sky_min )      t = sky_min;
	else if ( t > sky_max ) t = sky_max;

	t = 1.0f - t;

	if ( texCoord ) {
		texCoord[0] = s;
		texCoord[1] = t;
	}
}


/*
=================
DrawSkyBox

Draw one sky box (innerBox == 0: the opaque outer box; innerBox != 0: the blended inner
box) as GL_QUADS over the pre-built 9x9 vertex grid, one face at a time.
=================
*/
void DrawSkyBox( shader_t *shader, int innerBox ) {
	unsigned short indices[256];
	int arraysLocked;
	int i;
	int indexCount;

	RB_EndMultitexture();
	RB_SelectStorage( s_skybox->memorySource );
	GL_State( GLS_DEPTHMASK_TRUE );
	GL_Cull( 0 );                            /* CT_FRONT_SIDED */
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_VERTEX_ARRAY );
	qglColor3f( tr.identityLight, tr.identityLight, tr.identityLight );

	if ( innerBox ) {                              /* inner box: alpha blended */
		qglBlendFunc( GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA );
		qglEnable( GL_BLEND );
		if ( glState.texEnv[glState.currenttmu] != GL_MODULATE ) {
			glState.texEnv[glState.currenttmu] = GL_MODULATE;
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE );
		}
	}

	arraysLocked = 0;
	switch ( s_skybox->backend ) {
		case SKYVB_CLIENT:
			qglTexCoordPointer( 2, GL_FLOAT, 24, s_skybox->base );
			qglVertexPointer( 4, GL_FLOAT, 24, (char *)s_skybox->base + 8 );
			if ( qglLockArraysEXT ) {
				qglLockArraysEXT( 0, 486 );
				arraysLocked = 1;
			}
			break;
		case SKYVB_ARB_BUFFER:
			qglBindBufferARB( GL_ARRAY_BUFFER_ARB, (int)s_skybox->base );
			qglTexCoordPointer( 2, GL_FLOAT, 24, 0 );
			qglVertexPointer( 4, GL_FLOAT, 24, (const GLvoid *)8 );
			break;
		case SKYVB_ATI_OBJECT:
			qglArrayObjectATI( GL_TEXTURE_COORD_ARRAY, 2, GL_FLOAT, 24, (int)s_skybox->base, s_skybox->objectOffset );
			qglArrayObjectATI( GL_VERTEX_ARRAY, 4, GL_FLOAT, 24, (int)s_skybox->base, s_skybox->objectOffset + 8 );
			break;
		case SKYVB_NV_MEMORY:
			qglTexCoordPointer( 2, GL_FLOAT, 24, s_skybox->base );
			qglVertexPointer( 4, GL_FLOAT, 24, (char *)s_skybox->base + 8 );
			break;
		default:
			return;
	}

	indexCount = 0;
	for ( i = 0; i < 6; i++ ) {
		int      sky_mins_subd[2], sky_maxs_subd[2];
		int      s, t;
		image_t  *image;

		sky_mins[0][i]   = (float)(floor( sky_mins[0][i] * HALF_SKY_SUBDIVISIONS )) / HALF_SKY_SUBDIVISIONS;
		sky_mins[1][i] = (float)(floor( sky_mins[1][i] * HALF_SKY_SUBDIVISIONS )) / HALF_SKY_SUBDIVISIONS;
		sky_maxs[0][i]   = (float)ceil( sky_maxs[0][i] * HALF_SKY_SUBDIVISIONS ) / HALF_SKY_SUBDIVISIONS;
		sky_maxs[1][i] = (float)ceil( sky_maxs[1][i] * HALF_SKY_SUBDIVISIONS ) / HALF_SKY_SUBDIVISIONS;

		if ( ( sky_mins[0][i] >= sky_maxs[0][i] ) || ( sky_mins[1][i] >= sky_maxs[1][i] ) )
			continue;

		sky_mins_subd[0] = sky_mins[0][i]   * HALF_SKY_SUBDIVISIONS;
		sky_mins_subd[1] = sky_mins[1][i] * HALF_SKY_SUBDIVISIONS;
		sky_maxs_subd[0] = sky_maxs[0][i]   * HALF_SKY_SUBDIVISIONS;
		sky_maxs_subd[1] = sky_maxs[1][i] * HALF_SKY_SUBDIVISIONS;

		if ( sky_mins_subd[0] < -HALF_SKY_SUBDIVISIONS )
			sky_mins_subd[0] = -HALF_SKY_SUBDIVISIONS;
		else if ( sky_mins_subd[0] > HALF_SKY_SUBDIVISIONS )
			sky_mins_subd[0] = HALF_SKY_SUBDIVISIONS;
		if ( sky_mins_subd[1] < -HALF_SKY_SUBDIVISIONS )
			sky_mins_subd[1] = -HALF_SKY_SUBDIVISIONS;
		else if ( sky_mins_subd[1] > HALF_SKY_SUBDIVISIONS )
			sky_mins_subd[1] = HALF_SKY_SUBDIVISIONS;

		if ( sky_maxs_subd[0] < -HALF_SKY_SUBDIVISIONS )
			sky_maxs_subd[0] = -HALF_SKY_SUBDIVISIONS;
		else if ( sky_maxs_subd[0] > HALF_SKY_SUBDIVISIONS )
			sky_maxs_subd[0] = HALF_SKY_SUBDIVISIONS;
		if ( sky_maxs_subd[1] < -HALF_SKY_SUBDIVISIONS )
			sky_maxs_subd[1] = -HALF_SKY_SUBDIVISIONS;
		else if ( sky_maxs_subd[1] > HALF_SKY_SUBDIVISIONS )
			sky_maxs_subd[1] = HALF_SKY_SUBDIVISIONS;

		for ( t = sky_mins_subd[1] + HALF_SKY_SUBDIVISIONS; t < sky_maxs_subd[1] + HALF_SKY_SUBDIVISIONS; t++ ) {
			for ( s = sky_mins_subd[0] + HALF_SKY_SUBDIVISIONS; s < sky_maxs_subd[0] + HALF_SKY_SUBDIVISIONS; s++ ) {
				unsigned short vertex = 81 * i + 9 * t + s;
				indices[indexCount + 0] = vertex + 1;
				indices[indexCount + 1] = vertex;
				indices[indexCount + 2] = vertex + 9;
				indices[indexCount + 3] = vertex + 10;
				indexCount += 4;
			}
		}

		if ( innerBox )
			image = shader->sky.innerbox[sky_texorder[i]];
		else
			image = shader->sky.outerbox[sky_texorder[i]];
		GL_Bind( image );
		backEnd.pc.c_totalIndexes += indexCount;
		++backEnd.pc.c_drawCalls;
		qglDrawElements( GL_QUADS, indexCount, GL_UNSIGNED_SHORT, indices );

		if ( r_showtris->integer ) {
			qglPolygonMode( GL_FRONT_AND_BACK, GL_LINE );
			qglDisable( GL_TEXTURE_2D );
			qglColor3f( 1.0f, 1.0f, 1.0f );
			backEnd.pc.c_totalIndexes += indexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_QUADS, indexCount, GL_UNSIGNED_SHORT, indices );
			qglEnable( GL_TEXTURE_2D );
			qglPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
		}

		backEnd.pc.c_indexes  += indexCount;
		backEnd.pc.c_vertexes += 486;
		indexCount = 0;
	}

	if ( arraysLocked )
		qglUnlockArraysEXT();
	if ( innerBox )
		qglDisable( GL_BLEND );
	if ( s_skybox->backend == SKYVB_ARB_BUFFER )
		qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
}

/*
===================
FillCloudySkySide

Emit the cloud-layer vertices (and, for the first stage, the indices) for one
cube face.  mins/maxs are the clamped [-4,4] grid extents.
===================
*/
void FillCloudySkySide( int *mins, int *maxs, int side, int addIndexes ) {
	int vertexStart = tess.numVertexes;
	unsigned short tHeight;
	unsigned short sWidth;
	unsigned short s,t;

	tHeight = maxs[1] - mins[1] + 1;
	sWidth  = maxs[0] - mins[0] + 1;

	for ( t = mins[1] + 4; t <= maxs[1] + 4; t++ ) {
		for ( s = mins[0] + 4; s <= maxs[0] + 4; s++ ) {
			MakeSkyVec( (float)(s - 4) * 0.25f, (float)(t - 4) * 0.25f, side, 0,
			            &tess.xyz[tess.numVertexes * tess.vertexComponentCount] );
			tess.texCoords[0][2 * tess.numVertexes + 0] = s_cloudTexCoords[side][t][s][0];
			tess.texCoords[0][2 * tess.numVertexes + 1] = s_cloudTexCoords[side][t][s][1];
			tess.numVertexes++;
			if ( tess.numVertexes >= SHADER_MAX_VERTEXES )
				ri.Error( ERR_DROP, "\x15" "SHADER_MAX_VERTEXES hit in FillCloudySkySide()\n" );
		}
	}

	/* only the first stage adds indices, else the box would draw once per stage */
	if ( addIndexes ) {
		for ( t = 0; t < tHeight - 1; t++ ) {
			for ( s = 0; s < sWidth - 1; s++ ) {
				tess.indexes[tess.numIndexes] = vertexStart + s + t * sWidth;
				tess.numIndexes++;
				tess.indexes[tess.numIndexes] = vertexStart + s + ( t + 1 ) * sWidth;
				tess.numIndexes++;
				tess.indexes[tess.numIndexes] = vertexStart + s + 1 + t * sWidth;
				tess.numIndexes++;

				tess.indexes[tess.numIndexes] = vertexStart + s + ( t + 1 ) * sWidth;
				tess.numIndexes++;
				tess.indexes[tess.numIndexes] = vertexStart + s + 1 + ( t + 1 ) * sWidth;
				tess.numIndexes++;
				tess.indexes[tess.numIndexes] = vertexStart + s + 1 + t * sWidth;
				tess.numIndexes++;
			}
		}
	}
}

/*
=================
FillCloudBox

Build the cloud geometry for all faces except the bottom.
=================
*/
void FillCloudBox( const shader_t *shader, int stage ) {
	int   i;
	int   sky_mins_subd[2], sky_maxs_subd[2];
	float MIN_T;

	for ( i = 0; i < 6; i++ ) {
		MIN_T = -HALF_SKY_SUBDIVISIONS;

		/* still don't want to draw the bottom, even if fullClouds */
		if ( i == 5 )
			continue;

		sky_mins[0][i]   = (float)(floor( sky_mins[0][i] * HALF_SKY_SUBDIVISIONS )) / HALF_SKY_SUBDIVISIONS;
		sky_mins[1][i] = (float)(floor( sky_mins[1][i] * HALF_SKY_SUBDIVISIONS )) / HALF_SKY_SUBDIVISIONS;
		sky_maxs[0][i]   = (float)(ceil( sky_maxs[0][i] * HALF_SKY_SUBDIVISIONS )) / HALF_SKY_SUBDIVISIONS;
		sky_maxs[1][i] = (float)(ceil( sky_maxs[1][i] * HALF_SKY_SUBDIVISIONS )) / HALF_SKY_SUBDIVISIONS;

		if ( ( sky_mins[0][i] >= sky_maxs[0][i] ) || ( sky_mins[1][i] >= sky_maxs[1][i] ) )
			continue;

		sky_mins_subd[0] = myftol( sky_mins[0][i]   * HALF_SKY_SUBDIVISIONS );
		sky_mins_subd[1] = myftol( sky_mins[1][i] * HALF_SKY_SUBDIVISIONS );
		sky_maxs_subd[0] = myftol( sky_maxs[0][i]   * HALF_SKY_SUBDIVISIONS );
		sky_maxs_subd[1] = myftol( sky_maxs[1][i] * HALF_SKY_SUBDIVISIONS );

		if ( sky_mins_subd[0] < -HALF_SKY_SUBDIVISIONS )
			sky_mins_subd[0] = -HALF_SKY_SUBDIVISIONS;
		else if ( sky_mins_subd[0] > HALF_SKY_SUBDIVISIONS )
			sky_mins_subd[0] = HALF_SKY_SUBDIVISIONS;
		if ( sky_mins_subd[1] < MIN_T )
			sky_mins_subd[1] = MIN_T;
		else if ( sky_mins_subd[1] > HALF_SKY_SUBDIVISIONS )
			sky_mins_subd[1] = HALF_SKY_SUBDIVISIONS;

		if ( sky_maxs_subd[0] < -HALF_SKY_SUBDIVISIONS )
			sky_maxs_subd[0] = -HALF_SKY_SUBDIVISIONS;
		else if ( sky_maxs_subd[0] > HALF_SKY_SUBDIVISIONS )
			sky_maxs_subd[0] = HALF_SKY_SUBDIVISIONS;
		if ( sky_maxs_subd[1] < MIN_T )
			sky_maxs_subd[1] = MIN_T;
		else if ( sky_maxs_subd[1] > HALF_SKY_SUBDIVISIONS )
			sky_maxs_subd[1] = HALF_SKY_SUBDIVISIONS;

		/* only add indexes for the first stage */
		FillCloudySkySide( sky_mins_subd, sky_maxs_subd, i, ( stage == 0 ) );
	}
}

/*
===================
RB_BuildCloudData

Generate the cloud vertices for every active stage of the sky shader.
===================
*/
void RB_BuildCloudData( shaderCommands_t *input ) {
	int i;

	tess.numIndexes = 0;
	tess.numVertexes = 0;
	tess.vertexComponentCount = 4;
	sky_min = 0.00390625f;                   /* 1/256 */
	sky_max = 255.0f / 256.0f;

	if ( input->shader->sky.cloudHeight != 0.0f ) {
		for ( i = 0; i < 8; i++ ) {
			if ( !tess.xstages[i] )
				break;
			FillCloudBox( input->shader, i );
		}
	}
}


/*
=================
R_BuildSkyBox

Put the sky box's vertexes into a vertex buffer, or on the hunk.
=================
*/
void R_BuildSkyBox( const skyVertex_t *skyVertices ) {
	if ( glConfig.ARBVertexBufferObject ) {
		s_skybox->memorySource = tr.vertexStorageMode;
		s_skybox->backend = SKYVB_ARB_BUFFER;
		s_skybox->base = (void *)R_CreateBufferARB( GL_ARRAY_BUFFER_ARB, SKY_VERTEX_BYTES, skyVertices, GL_STATIC_DRAW_ARB );
		if ( !s_skybox->base ) {
			/* buffer creation failed (or no usable backend): client copy */
clientCopy:
			s_skybox->memorySource = 3;
			s_skybox->backend = SKYVB_CLIENT;
			s_skybox->base = (void *)ri.Hunk_Alloc( SKY_VERTEX_BYTES );
			memcpy( s_skybox->base, skyVertices, SKY_VERTEX_BYTES );
		}
	} else if ( glConfig.NVVertexArrayRange ) {
		s_skybox->memorySource = R_AllocMemoryNV( 1, SKY_VERTEX_BYTES, &s_skybox->base );
		s_skybox->backend = SKYVB_NV_MEMORY;
		memcpy( s_skybox->base, skyVertices, SKY_VERTEX_BYTES );
	} else if ( glConfig.ATIVertexArrayObject ) {
		s_skybox->memorySource = R_AllocMemoryATI( 1, SKY_VERTEX_BYTES, (int *)&s_skybox->objectOffset );
		s_skybox->backend = SKYVB_ATI_OBJECT;
		switch ( s_skybox->memorySource ) {
			case 1:
				s_skybox->memorySource = 3;
				s_skybox->base = (void *)tr.staticVertexMemoryPrimary.memory;
				qglUpdateObjectBufferATI( (GLuint)s_skybox->base, s_skybox->objectOffset, SKY_VERTEX_BYTES, skyVertices, GL_PRESERVE_ATI );
				break;
			case 2:
				s_skybox->memorySource = 3;
				s_skybox->base = (void *)tr.staticVertexMemorySecondary.memory;
				qglUpdateObjectBufferATI( (GLuint)s_skybox->base, s_skybox->objectOffset, SKY_VERTEX_BYTES, skyVertices, GL_PRESERVE_ATI );
				break;
			default:
				goto clientCopy;                   /* both ATI pools full */
		}
	} else {
		goto clientCopy;
	}
}

void R_SetSkyBox( skyVertexStorage_t *skyBox ) {
	s_skybox = skyBox;
}

/*
====================
R_InitSkyTexCoords

Called when a sky shader is parsed
====================
*/
#define SQR( a ) ( ( a ) * ( a ) )
void R_InitSkyTexCoords( float cloudHeight ) {
	skyVertex_t  skyVertices[SKY_VERTEX_COUNT];
	skyVertex_t *vert;
	float        radiusWorld = 4096;
	float        p;
	float        sRad, tRad;
	vec3_t       skyVec;
	vec3_t       v;
	int          side, t, s;

	sky_min = 0.0f;
	/* init zfar so MakeSkyVec works even though
	 * a world hasn't been bounded */
	backEnd.viewParms.zFar = 8.0f;
	sky_max = 1.0f;

	for ( side = 0; side < SKYBOX_FACE_COUNT; side++ ) {
		for ( t = 0; t <= SKY_GRID_SIDE - 1; t++ ) {
			for ( s = 0; s <= SKY_GRID_SIDE - 1; s++ ) {
				vert = &skyVertices[( side * SKY_GRID_SIDE + t ) * SKY_GRID_SIDE + s];
				MakeSkyVec( ( s - SKY_GRID_CENTER ) / 4.0f, ( t - SKY_GRID_CENTER ) / 4.0f, side, vert->texCoord, vert->position );
				VectorCopy( vert->position, skyVec );

				/* compute parametric value 'p' that intersects with cloud layer */
				p = ( 1.0f / ( 2 * DotProduct( skyVec, skyVec ) ) ) *
						( -2 * skyVec[2] * radiusWorld +
						  2 * (float)sqrt( SQR( skyVec[2] ) * SQR( radiusWorld ) +
						                   2 * SQR( skyVec[0] ) * radiusWorld * cloudHeight +
						                   SQR( skyVec[0] ) * SQR( cloudHeight ) +
						                   2 * SQR( skyVec[1] ) * radiusWorld * cloudHeight +
						                   SQR( skyVec[1] ) * SQR( cloudHeight ) +
						                   2 * SQR( skyVec[2] ) * radiusWorld * cloudHeight +
						                   SQR( skyVec[2] ) * SQR( cloudHeight ) ) );
				s_cloudTexP[side][t][s] = p;

				VectorScale( skyVec, p, v );
				v[2] += 4096.0f;
				VectorNormalize( v );

				sRad = Q_acos( v[0] );
				tRad = Q_acos( v[1] );

				s_cloudTexCoords[side][t][s][0] = sRad;
				s_cloudTexCoords[side][t][s][1] = tRad;
			}
		}
	}

	R_BuildSkyBox( skyVertices );
}

/*
=======================
R_FindSunSpriteShader

Find the sun sprite shader and clear the depth-write bit on each of its
stages so the sprite never occludes anything.
=======================
*/
shader_t *R_FindSunSpriteShader( const char *shaderName ) {
	shader_t *shader;
	int       i;

	shader = R_FindShader( shaderName, -3, 0, 4 );
	for ( i = 0; i < 8; i++ ) {
		if ( !shader->stages[i] )
			break;
		shader->stages[i]->stateBits &= ~GLS_DEPTHMASK_TRUE;
	}
	return shader;
}


/*
====================
R_SetSunSpriteSize

Build the four sun-sprite corner vertices from tr.sunDirection.
====================
*/
void R_SetSunSpriteSize( float spriteSize ) {
	vec3_t reference;
	vec3_t right;
	vec3_t up;
	vec3_t rpu;                              /* right + up */
	vec3_t rmu;                              /* right - up */
	float  scale;
	float  z;

	scale = spriteSize * 0.001311093f;               /* angular size -> displacement */

	/* pick a stable reference perpendicular to the sun direction */
	z = tr.sunDirection[2];
	if ( z * z > 0.99f )
		VectorSet( reference, 1.0f, 0.0f, 0.0f );
	else
		Perp2D( reference, tr.sunDirection );

	CrossProduct( tr.sunDirection, reference, right );
	VectorNormalize( right );
	VectorScale( right, scale, right );
	CrossProduct( right, tr.sunDirection, up );

	VectorAdd( up, right, rpu );
	VectorSubtract( right, up, rmu );

	VectorAdd( tr.sunDirection, rpu, s_sun.spriteVerts[0] );
	VectorAdd( tr.sunDirection, rmu, s_sun.spriteVerts[1] );
	VectorSubtract( tr.sunDirection, rpu, s_sun.spriteVerts[2] );
	VectorSubtract( tr.sunDirection, rmu, s_sun.spriteVerts[3] );
	s_sun.spriteVerts[0][3] = 0.0f;
	s_sun.spriteVerts[1][3] = 0.0f;
	s_sun.spriteVerts[2][3] = 0.0f;
	s_sun.spriteVerts[3][3] = 0.0f;
	s_sun.spriteSize = spriteSize;
}

#define SUN_DEG2RAD( a )   ( ( (a) * M_PI ) / 180.0f )

/*
===================
R_SetSunFromCvars

Rebuild the whole sun state from the r_sun* cvars.
===================
*/
void R_SetSunFromCvars( void ) {
	int result;

	s_sun.spriteShader = NULL;
	if ( r_sunsprite_shader->string[0] )
		s_sun.spriteShader = R_FindSunSpriteShader( r_sunsprite_shader->string );
	R_SetSunSpriteSize( r_sunsprite_size->value );

	s_sun.flareShader = NULL;
	if ( r_sunflare_shader->string[0] )
		s_sun.flareShader = R_FindShader( r_sunflare_shader->string, -3, 0, 4 );

	s_sun.flareMinSize = r_sunflare_min_size->value * 0.5f;
	s_sun.flareMinDot = cos( SUN_DEG2RAD( r_sunflare_min_angle->value ) );
	s_sun.flareMaxSize = r_sunflare_max_size->value * 0.5f;
	s_sun.flareMaxDot = cos( SUN_DEG2RAD( r_sunflare_max_angle->value ) );
	s_sun.flareMaxAlpha    = r_sunflare_max_alpha->value;
	s_sun.flareFadeInTime  = FastRound( r_sunflare_fadein->value * 1000.0f );
	s_sun.flareFadeOutTime = FastRound( r_sunflare_fadeout->value * 1000.0f );

	s_sun.blindMinDot = cos( SUN_DEG2RAD( r_sunblind_min_angle->value ) );
	s_sun.blindMaxDot = cos( SUN_DEG2RAD( r_sunblind_max_angle->value ) );
	s_sun.blindMaxDarken   = r_sunblind_max_darken->value;
	s_sun.blindFadeInTime  = FastRound( r_sunblind_fadein->value * 1000.0f );
	s_sun.blindFadeOutTime = FastRound( r_sunblind_fadeout->value * 1000.0f );

	s_sun.glareMinDot = cos( SUN_DEG2RAD( r_sunglare_min_angle->value ) );
	s_sun.glareMaxDot = cos( SUN_DEG2RAD( r_sunglare_max_angle->value ) );
	s_sun.glareMaxLighten  = r_sunglare_max_lighten->value;
	result                            = FastRound( r_sunglare_fadein->value * 1000.0f );
	s_sun.glareFadeInTime  = result;
	s_sun.glareFadeOutTime = FastRound( r_sunglare_fadeout->value * 1000.0f );
}

/*
====================
R_SaveSunFromCvars

Write the r_sun* cvars to scripts/<sunName>.sun.
====================
*/
void R_SaveSunFromCvars( const char *sunName ) {
	char buffer[65536];

	if ( ri.SaveCvarsToBuffer( r_sunCvarNames, 20, buffer, 0x10000 ) )
		ri.FS_WriteFile( va( "scripts/%s.sun", sunName ), buffer, strlen( buffer ) );
}

void R_LoadSunThroughCvars( const char *sunName ) {
	char *fileName;
	char *fileBuffer;

	fileName = va( "scripts/%s.sun", sunName );
	if ( ri.FS_ReadFile( fileName, (void **)&fileBuffer ) < 0 ) {
		ri.Printf( PRINT_ALL, "^3WARNING: couldn't load sun file '%s'\n", fileName );
		return;
	}
	if ( ri.LoadCvarsFromBuffer( r_sunCvarNames, 20, fileBuffer, fileName ) )
		R_SetSunFromCvars();
	ri.FS_FreeFile( fileBuffer );
}

void R_SaveSun_f( void ) {
	if ( ri.Cmd_Argc() != 2 ) {
		ri.Printf( PRINT_ALL, "USAGE: r_savesun <sunname>\n  sunname must not have an extension\n" );
		return;
	}
	R_SaveSunFromCvars( (const char *)ri.Cmd_Argv( 1 ) );
}

void R_LoadSun_f( void ) {
	if ( ri.Cmd_Argc() != 2 ) {
		ri.Printf( PRINT_ALL, "USAGE: r_loadsun <sunname>\n  sunname must not have an extension\n" );
		return;
	}
	if ( !r_cheats->integer ) {
		ri.Printf( PRINT_ALL, "You must have cheats enabled to use r_loadsun\n" );
		return;
	}
	R_LoadSunThroughCvars( (const char *)ri.Cmd_Argv( 1 ) );
}

void R_SunHelp_f( void ) {
	int i;

	ri.Printf( PRINT_ALL, "\n=== SUN COMMANDS ===\n" );
	ri.Printf( PRINT_ALL, "r_loadsun <sunname> -- loads sun from 'scripts/<sunname>.sun'\n" );
	ri.Printf( PRINT_ALL, "r_savesun <sunname> -- saves sun as 'scripts/<sunname>.sun'\n" );
	ri.Printf( PRINT_ALL, "\n=== SUN CVARS ===\n" );
	ri.Printf( PRINT_ALL, "(must have r_suntest set to 1 to tweak these values)\n" );
	for ( i = 0; i < sizeof( r_sunCvarNames ) / sizeof( r_sunCvarNames[0] ); ++i ) {
		if ( i > 0 ) {
			if ( _strnicmp( r_sunCvarNames[i - 1], r_sunCvarNames[i], 8 ) )
				ri.Printf( PRINT_ALL, "\n" );
		}
		ri.Printf( PRINT_ALL, "^2%-22s^7 %s\n", r_sunCvarNames[i], r_sunCvarHelp[i] );
	}
}

/*
==================
RB_DrawSunSprite

Emit the sun sprite (the pre-built quad in s_sun) into tess.
==================
*/
void RB_DrawSunSprite( void ) {
	if ( !s_sun.spriteShader )
		return;

	RB_SelectStorage( tr.vertexStorageMode );

	RB_BeginSurface( s_sun.spriteShader, 4 );
	tess.currentStageIteratorFunc = tr.stageIteratorFunc;

	memcpy( tess.xyz, s_sun.spriteVerts, sizeof( s_sun.spriteVerts ) );

	tess.texCoords[0][0] = 1.0f;   tess.texCoords[0][1] = 1.0f;
	tess.texCoords[0][2] = 0.0f;   tess.texCoords[0][3] = 1.0f;
	tess.texCoords[0][4] = 0.0f;   tess.texCoords[0][5] = 0.0f;
	tess.texCoords[0][6] = 1.0f;   tess.texCoords[0][7] = 0.0f;

	tess.numVertexes = 4;
	tess.indexes[0] = 0;
	tess.indexes[1] = 1;
	tess.indexes[2] = 2;
	tess.indexes[3] = 0;
	tess.indexes[4] = 2;
	tess.indexes[5] = 3;
	tess.numIndexes = 6;

	RB_EndSurface();
}

/*
=================
RB_CalcSunFlare

If the sun is within the flare cone, submit a sun flare whose alpha/size ramp
with the view-to-sun angle.
=================
*/
void RB_CalcSunFlare( float sunCosAngle ) {
	float frac;
	float alpha,size;

	if ( !s_sun.flareShader )
		return;
	if ( sunCosAngle <= s_sun.flareMinDot )
		return;

	if ( sunCosAngle >= s_sun.flareMaxDot )
		frac = 1.0f;
	else
		frac = (sunCosAngle - s_sun.flareMinDot)
		     / (s_sun.flareMaxDot - s_sun.flareMinDot);

	size  = s_sun.flareMaxSize * frac + s_sun.flareMinSize;
	alpha = s_sun.flareMaxAlpha * frac;
	RB_UpdateSunFlare( s_sun.flareShader, alpha, size,
	                   s_sun.spriteSize,
	                   s_sun.flareFadeInTime, s_sun.flareFadeOutTime );
}

/*
=================
RB_CalcSunBlind

Age the sun blind/glare fractions toward the view-angle target scaled by the
sun's current visibility.  *outGlare gets the glare's rgb level, *outBlind the
blind overlay's alpha.
=================
*/
void RB_CalcSunBlind( float *outBlind, float *outGlare, float visibility ) {
	int    elapsed;
	float frac;
	float updated;
	float  sunViewDot;

	if ( !s_sun.lastUpdateTime )
		elapsed = 10;
	else
		elapsed = backEnd.refdef.time - s_sun.lastUpdateTime;
	s_sun.lastUpdateTime = backEnd.refdef.time;

	sunViewDot = tr.sunDirection[0] * backEnd.viewParms.or.axis[0][0]
	           + tr.sunDirection[1] * backEnd.viewParms.or.axis[0][1]
	           + tr.sunDirection[2] * backEnd.viewParms.or.axis[0][2];

	if ( s_sun.blindMaxDarken <= 0.0f ) {
		*outBlind = 0.0f;
	} else {
		if ( sunViewDot <= s_sun.blindMinDot )
			frac = 0.0f;
		else if ( sunViewDot >= s_sun.blindMaxDot )
			frac = 1.0f;
		else
			frac = (sunViewDot - s_sun.blindMinDot)
			     / (s_sun.blindMaxDot - s_sun.blindMinDot);
		updated = R_UpdateOverTime( s_sun.currentBlindFraction, (float)(frac * visibility),
		                            s_sun.blindFadeInTime, s_sun.blindFadeOutTime,
		                            elapsed );
		s_sun.currentBlindFraction = updated;
		*outBlind = s_sun.currentBlindFraction * s_sun.blindMaxDarken;
	}

	if ( s_sun.glareMaxLighten <= 0.0f ) {
		*outGlare = 0.0f;
	} else {
		if ( sunViewDot <= s_sun.glareMinDot )
			frac = 0.0f;
		else if ( sunViewDot >= s_sun.glareMaxDot )
			frac = 1.0f;
		else
			frac = (sunViewDot - s_sun.glareMinDot)
			     / (s_sun.glareMaxDot - s_sun.glareMinDot);
		updated = R_UpdateOverTime( s_sun.currentGlareFraction, (float)(frac * visibility),
		                            s_sun.glareFadeInTime, s_sun.glareFadeOutTime,
		                            elapsed );
		s_sun.currentGlareFraction = updated;
		*outGlare = s_sun.currentGlareFraction * s_sun.glareMaxLighten;
	}
}

/*
==================
RB_AddSunEffects

When a sun exists and it is in front of the eye, draw the sun sprite and
queue its flare.
==================
*/
void RB_AddSunEffects( void ) {
	float sunViewDot;

	if ( !tr.world->sunLight )
		return;

	if ( r_suntest->integer )
		R_SetSunFromCvars();

	sunViewDot = tr.sunDirection[0] * backEnd.viewParms.or.axis[0][0]
	           + tr.sunDirection[1] * backEnd.viewParms.or.axis[0][1]
	           + tr.sunDirection[2] * backEnd.viewParms.or.axis[0][2];
	if ( sunViewDot <= 0.0f )
		return;

	RB_DrawSunSprite();
	RB_CalcSunFlare( sunViewDot );
}

/*
=================
RB_DrawSun

The sun sprite is a surface of its own, so the sky surface has to be begun again
after it.
=================
*/
void RB_DrawSun( void ) {
	void *skyShader;

	if ( !r_drawSun->integer )
		return;

	skyShader = tess.shader;
	RB_AddSunEffects();
	RB_BeginSurface( skyShader, 3 );
}

void R_ClearSun( void ) {
	s_sun.currentBlindFraction = 0.0;
	s_sun.currentGlareFraction = 0.0;
	s_sun.lastUpdateTime = 0;
}

/*
=================
R_FlushSun

Zero the whole sun state.
=================
*/
void R_FlushSun( void ) {
	Com_Memset( &s_sun, 0, sizeof( s_sun ) );
}

/*
=====================
RB_StageIteratorSky

All of the visible sky triangles are in tess

Other things could be stuck in here, like birds in the sky, etc
=====================
*/
void RB_StageIteratorSky( int portalPass ) {
	int outerImage;
	int innerImage;

	if ( r_fastsky->integer ) {
		RB_DrawSun();
		return;
	}

	/* with a skybox-portal view present, only render the sky for that view */
	if ( drawskyboxportal && (backEnd.refdef.rdflags & RDF_SKYBOXPORTAL) == 0 )
		return;

	/* the active fog can suppress the sky */
	if ( backEnd.viewParms.glFog.registered ) {
		if ( !backEnd.viewParms.glFog.drawsky )
			return;
	} else if ( glfogNum > 0 ) {
		if ( !glfogsettings[5].drawsky )
			return;
	}

	GLimp_LogComment( "--- RB_StageIteratorSky ---\n" );

	backEnd.refdef.rdflags |= RDF_DRAWINGSKY;
	RB_ClipSkyPolygons( &tess );

	/* r_showsky will let all the sky blocks be drawn in
	 * front of everything to allow developers to see how
	 * much sky is getting sucked in */
	if ( r_showsky->integer )
		qglDepthRange( 0.0, 0.0 );
	else
		qglDepthRange( 1.0, 1.0 );

	if ( (glState.glStateBits & GLS_FOG) != 0 ) {
		qglDisable( GL_FOG );
		glState.glStateBits &= ~GLS_FOG;
	}

	if ( tess.shader->sky.outerbox[0] && tess.shader->sky.outerbox[0] != tr.defaultImage )
		DrawSkyBox( tess.shader, 0 );

	tess.numIndexes = 0;

	RB_DrawSun();

	RB_BuildCloudData( &tess );
	if ( tess.numIndexes )
		tr.stageIteratorFunc( 0 );

	if ( tess.shader->sky.innerbox[0] && tess.shader->sky.innerbox[0] != tr.defaultImage )
		DrawSkyBox( tess.shader, 1 );

	R_FogOn();
	qglDepthRange( 0.0, 1.0 );
	backEnd.refdef.rdflags &= ~RDF_DRAWINGSKY;
	backEnd.skyRenderedThisView = 1;

	GLimp_LogComment( "----------\n" );
}
