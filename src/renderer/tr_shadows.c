#include "../qcommon/qcommon.h"
#include "tr_local.h"

int facing[16384];
int edgeDefs[524288];
int numEdgeDefs[8192];

/* ------------------------------------------------------------------------- *
 *  Shadow volumes.
 *
 *  edgeDefs holds up to MAX_EDGE_DEFS {second vertex, facing} pairs for each
 *  first vertex (EDGE_I2 / EDGE_FACING), numEdgeDefs the number of them;
 *  facing[] flags whether each triangle faces the light.
 *
 *  Only the first half of tess.xyz may hold shadow-source vertices; the loop
 *  in RB_ShadowTessEnd fills the second half with the light-extruded copy, so
 *  vertex v pairs with the extruded vertex (v + tess.numVertexes).
 * ------------------------------------------------------------------------- */
#define MAX_EDGE_DEFS   32

#define EDGE_I2( v, n )       edgeDefs[2 * ( MAX_EDGE_DEFS * (v) + (n) )]
#define EDGE_FACING( v, n )   edgeDefs[2 * ( MAX_EDGE_DEFS * (v) + (n) ) + 1]

/*
=================
R_AddEdgeDef

Append one directed edge (i1 -> i2, carrying the source triangle's facing
flag) to i1's edge list, dropping it on overflow.
=================
*/
void R_AddEdgeDef( int i1, int i2, int facingFlag ) {
	int c;

	c = numEdgeDefs[i1];
	if ( c == MAX_EDGE_DEFS )
		return;   /* overflow */
	EDGE_I2( i1, c )     = i2;
	EDGE_FACING( i1, c ) = facingFlag;

	numEdgeDefs[i1] = c + 1;
}

/*
=====================
R_RenderShadowEdges

An edge is NOT a silhouette edge if its face doesn't face the light,
or if it has a reverse paired edge that also faces the light.
A well behaved polyhedron would have exactly two faces for each edge,
but lots of models have dangling edges or overfanned edges
=====================
*/
void R_RenderShadowEdges( void ) {
	int i;
	int c;
	int j;
	int i2;
	int c2;
	int k;
	int hit[2];

	RB_BeginImmediateMode();

	for ( i = 0; i < tess.numVertexes; i++ ) {
		c = numEdgeDefs[i];
		for ( j = 0; j < c; j++ ) {
			if ( !EDGE_FACING( i, j ) )
				continue;

			hit[0] = 0;
			hit[1] = 0;

			/* count reverse edges (i2 -> i) by their facing */
			i2 = EDGE_I2( i, j );
			c2 = numEdgeDefs[i2];
			for ( k = 0; k < c2; k++ ) {
				if ( EDGE_I2( i2, k ) == i )
					hit[EDGE_FACING( i2, k )]++;
			}

			/* if it doesn't share the edge with another front facing
			 * triangle, it is a sil edge */
			if ( hit[1] == 0 ) {
				tr.debug.immediateMode = GL_TRIANGLE_STRIP;
				RB_glVertex3fv( &tess.xyz[i * tess.vertexComponentCount] );
				RB_glVertex3fv( &tess.xyz[(i + tess.numVertexes) * tess.vertexComponentCount] );
				RB_glVertex3fv( &tess.xyz[i2 * tess.vertexComponentCount] );
				RB_glVertex3fv( &tess.xyz[(i2 + tess.numVertexes) * tess.vertexComponentCount] );
				qglDrawArrays( tr.debug.immediateMode, 0, tr.debug.immediateVertexCount );
				tr.debug.immediateVertexCount = 0;
				tr.debug.immediateMode = 0;
			}
		}
	}

	/* leave immediate mode and restore fog / xyz */
	tr.debug.immediateModeActive = 0;
	R_FogOn();
	qglVertexPointer( 3, GL_FLOAT, 0, tess.xyz );
}

/*
==================
RB_ShadowTessEnd

Draw the silhouette of the current tess's shadow volume into the stencil buffer.
==================
*/
void RB_ShadowTessEnd( void ) {
	vec3_t lightDir;
	float *front;
	float *back;
	int    numTris;
	int    i;

	/* we can only do this if we have enough space in the vertex buffers */
	if ( tess.numVertexes >= 4096 || glConfig.stencilBits < 4 )
		return;

	lightDir[0] = backEnd.currentEntity->lightDir[0];
	lightDir[1] = backEnd.currentEntity->lightDir[1];
	lightDir[2] = backEnd.currentEntity->lightDir[2];

	/* project vertexes away from light direction */
	front = tess.xyz;
	back  = &tess.xyz[tess.numVertexes * tess.vertexComponentCount];
	for ( i = 0; i < tess.numVertexes; front += tess.vertexComponentCount, back += tess.vertexComponentCount, ++i ) {
		back[0] = front[0] - lightDir[0] * 512.0f;
		back[1] = front[1] - lightDir[1] * 512.0f;
		back[2] = front[2] - lightDir[2] * 512.0f;
	}

	/* decide which triangles face the light */
	memset( numEdgeDefs, 0, tess.numVertexes * sizeof( numEdgeDefs[0] ) );

	numTris = tess.numIndexes / 3;
	for ( i = 0; i < numTris; ++i ) {
		int    i1, i2, i3;
		vec3_t d1, d2, normal;
		float *v1, *v2, *v3;
		float  d;

		i1 = tess.indexes[i * 3 + 0];
		i2 = tess.indexes[i * 3 + 1];
		i3 = tess.indexes[i * 3 + 2];

		v1 = &tess.xyz[i1 * tess.vertexComponentCount];
		v2 = &tess.xyz[i2 * tess.vertexComponentCount];
		v3 = &tess.xyz[i3 * tess.vertexComponentCount];

		d1[0] = v2[0] - v1[0];
		d1[1] = v2[1] - v1[1];
		d1[2] = v2[2] - v1[2];
		d2[0] = v3[0] - v1[0];
		d2[1] = v3[1] - v1[1];
		d2[2] = v3[2] - v1[2];

		CrossProduct( d1, d2, normal );

		d = normal[2] * lightDir[2] + normal[1] * lightDir[1] + normal[0] * lightDir[0];
		if ( d > 0.0f )
			facing[i] = 1;
		else
			facing[i] = 0;

		/* create the edges */
		R_AddEdgeDef( i1, i2, facing[i] );
		R_AddEdgeDef( i2, i3, facing[i] );
		R_AddEdgeDef( i3, i1, facing[i] );
	}

	/* draw the silhouette edges */
	GL_Bind( tr.whiteImage );
	GL_State( GLS_SRCBLEND_ONE | GLS_DSTBLEND_ZERO );
	qglColor3f( 0.2f, 0.2f, 0.2f );
	/* don't write to the color buffer */
	qglColorMask( 0, 0, 0, 0 );
	qglEnable( GL_STENCIL_TEST );
	qglStencilFunc( GL_ALWAYS, 1, 0xFF );

	/* increment the stencil on back faces (mirrors reverse the culling) */
	if ( glState.faceCulling != 1 ) {
		if ( glState.faceCulling == 2 )
			qglEnable( GL_CULL_FACE );
		if ( backEnd.viewParms.isMirror )
			qglCullFace( GL_FRONT );
		else
			qglCullFace( GL_BACK );
		glState.faceCulling = 1;
	}
	qglStencilOp( GL_KEEP, GL_KEEP, GL_INCR );
	R_RenderShadowEdges();

	/* decrement the stencil on front faces */
	if ( glState.faceCulling != 0 ) {
		if ( glState.faceCulling == 2 )
			qglEnable( GL_CULL_FACE );
		if ( backEnd.viewParms.isMirror )
			qglCullFace( GL_BACK );
		else
			qglCullFace( GL_FRONT );
		glState.faceCulling = 0;
	}
	qglStencilOp( GL_KEEP, GL_KEEP, GL_DECR );
	R_RenderShadowEdges();

	/* reenable writing to the color buffer */
	qglColorMask( 1, 1, 1, 1 );
}

/*
=================
RB_ShadowFinish

Darken everything that is is a shadow volume.
We have to delay this until everything has been shadowed,
because otherwise shadows from different body parts would
overlap and double darken.
=================
*/
void RB_ShadowFinish( void ) {
	if ( r_shadows->integer != 2 || glConfig.stencilBits < 4 )
		return;

	qglEnable( GL_STENCIL_TEST );
	qglStencilFunc( GL_NOTEQUAL, 0, 0xFF );
	qglDisable( GL_CLIP_PLANE0 );

	if ( glState.faceCulling != 2 ) {
		qglDisable( GL_CULL_FACE );
		glState.faceCulling = 2;
	}

	GL_Bind( tr.whiteImage );
	qglLoadIdentity();

	RB_BeginImmediateMode();
	tr.debug.immediateColorR = -103;                    /* 0.6 grey */
	tr.debug.immediateColorG = -103;
	tr.debug.immediateColorB = -103;
	tr.debug.immediateColorA = -1;
	GL_State( GLS_DEPTHMASK_TRUE | GLS_SRCBLEND_DST_COLOR | GLS_DSTBLEND_ZERO );

	/* fullscreen quad in identity space */
	tr.debug.immediateMode = GL_QUADS;
	RB_glVertex3f( -100.0f,  100.0f, -10.0f );
	RB_glVertex3f(  100.0f,  100.0f, -10.0f );
	RB_glVertex3f(  100.0f, -100.0f, -10.0f );
	RB_glVertex3f( -100.0f, -100.0f, -10.0f );
	qglDrawArrays( tr.debug.immediateMode, 0, tr.debug.immediateVertexCount );
	tr.debug.immediateVertexCount = 0;
	tr.debug.immediateMode = 0;

	qglDisable( GL_STENCIL_TEST );

	/* leave immediate mode and restore fog / xyz */
	tr.debug.immediateModeActive = 0;
	R_FogOn();
	qglVertexPointer( 3, GL_FLOAT, 0, tess.xyz );
}

/*
===========================
RB_ProjectionShadowDeform

Flatten the current tess onto the entity's ground plane.
===========================
*/
void RB_ProjectionShadowDeform( void ) {
	vec3_t  ground;
	vec3_t  lightDir;
	vec3_t  light;
	float   groundDist;
	float   d;
	float   extra;
	float   height;
	float  *xyz;
	int     i;

	xyz = tess.xyz;

	ground[0]  = backEnd.or.axis[0][2];
	ground[1]  = backEnd.or.axis[1][2];
	ground[2]  = backEnd.or.axis[2][2];
	groundDist = backEnd.or.origin[2] - backEnd.currentEntity->e.shadowPlane;

	lightDir[0] = backEnd.currentEntity->lightDir[0];
	lightDir[1] = backEnd.currentEntity->lightDir[1];
	lightDir[2] = backEnd.currentEntity->lightDir[2];

	d = lightDir[2] * ground[2] + lightDir[1] * ground[1] + lightDir[0] * ground[0];
	/* don't let the shadows get too long or go negative */
	if ( d < 0.5f ) {
		extra = 0.5f - d;
		lightDir[0] += ground[0] * extra;
		lightDir[1] += ground[1] * extra;
		lightDir[2] += ground[2] * extra;
		d = lightDir[2] * ground[2] + lightDir[1] * ground[1] + lightDir[0] * ground[0];
	}

	d = 1.0f / d;
	light[0] = d * lightDir[0];
	light[1] = d * lightDir[1];
	light[2] = d * lightDir[2];

	for ( i = 0; i < tess.numVertexes; ++i, xyz += tess.vertexComponentCount ) {
		height = ground[2] * xyz[2] + ground[1] * xyz[1] + ground[0] * xyz[0] + groundDist;
		xyz[0] -= light[0] * height;
		xyz[1] -= light[1] * height;
		xyz[2] -= light[2] * height;
	}
}
