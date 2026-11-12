/*
 * tr_surface.c
 *
 * THIS ENTIRE FILE IS BACK END
 *
 * backEnd.currentEntity will be valid.
 *
 * Tess_Begin has already been called for the surface's shader.
 *
 * The modelview matrix will be set.
 *
 * It is safe to actually issue drawing commands here if you don't want to
 * use the shader system.
 */

#include "../qcommon/qcommon.h"
#include "tr_local.h"


/* RB_CheckOverflow for constant counts */
#define RB_CHECKOVERFLOW_EXPANDED( v, i ) \
	if ( tess.numVertexes + ( v ) >= SHADER_MAX_VERTEXES || tess.numIndexes + ( i ) >= SHADER_MAX_INDEXES ) \
	{ \
		int verts = ( v ), indexes = ( i ); \
		int *pv = &verts, *pi = &indexes; \
		(void)pv; (void)pi; \
		if ( tess.numVertexes + verts >= SHADER_MAX_VERTEXES || tess.numIndexes + indexes >= SHADER_MAX_INDEXES ) \
		{ \
			RB_EndSurface(); \
			backEnd.currentEntity = tess.entity; \
			RB_BeginSurface( tess.shader, tess.vertexComponentCount ); \
		} \
	}

void RB_CheckOverflow( int verts, int indexes ) {
	if ( tess.numVertexes + verts < SHADER_MAX_VERTEXES
		&& tess.numIndexes + indexes < SHADER_MAX_INDEXES )
		return;

	RB_EndSurface();

	if ( verts > SHADER_MAX_VERTEXES )
		ri.Error( ERR_DROP, "\x15" "RB_CheckOverflow: verts > MAX (%d > %d)", verts, SHADER_MAX_VERTEXES );
	if ( indexes > SHADER_MAX_INDEXES )
		ri.Error( ERR_DROP, "\x15" "RB_CheckOverflow: indices > MAX (%d > %d)", indexes, SHADER_MAX_INDEXES );

	backEnd.currentEntity = tess.entity;
	RB_BeginSurface( tess.shader, tess.vertexComponentCount );
}


/*
============================
RB_CheckOverflow_Optimized
============================
*/
void RB_CheckOverflow_Optimized( int unused ) {
	RB_EndSurface();
	backEnd.currentEntity = tess.entity;
	RB_BeginSurface( tess.shader, tess.vertexComponentCount );
}

/*
=================================
RB_AddQuadStampFadingCornersExt

Sprite with a solid center (vertex 4 at full color) fading to zero alpha at
the four corners.
=================================
*/
void RB_AddQuadStampFadingCornersExt( float *origin, float *left, float *up,
                                              int *color, float s1, float t1,
                                              float s2, float t2 ) {
	int    numVertexes;
	unsigned short ndx;
	float *xyz;
	vec3_t normal;
	int    fadedColor;

	if ( tess.numVertexes + 5 >= SHADER_MAX_VERTEXES || tess.numIndexes + 12 >= SHADER_MAX_INDEXES )
		RB_CheckOverflow( 5, 12 );

	numVertexes = tess.numVertexes;
	ndx         = numVertexes;
	xyz         = &tess.xyz[ ndx * tess.vertexComponentCount ];

	/* Four triangles fanning around vertex 4. */
	tess.indexes[ tess.numIndexes      ] = (unsigned short)( numVertexes     );
	tess.indexes[ tess.numIndexes +  1 ] = (unsigned short)( numVertexes + 1 );
	tess.indexes[ tess.numIndexes +  2 ] = (unsigned short)( numVertexes + 4 );
	tess.indexes[ tess.numIndexes +  3 ] = (unsigned short)( numVertexes + 1 );
	tess.indexes[ tess.numIndexes +  4 ] = (unsigned short)( numVertexes + 2 );
	tess.indexes[ tess.numIndexes +  5 ] = (unsigned short)( numVertexes + 4 );
	tess.indexes[ tess.numIndexes +  6 ] = (unsigned short)( numVertexes + 2 );
	tess.indexes[ tess.numIndexes +  7 ] = (unsigned short)( numVertexes + 3 );
	tess.indexes[ tess.numIndexes +  8 ] = (unsigned short)( numVertexes + 4 );
	tess.indexes[ tess.numIndexes +  9 ] = (unsigned short)( numVertexes + 3 );
	tess.indexes[ tess.numIndexes + 10 ] = (unsigned short)( numVertexes     );
	tess.indexes[ tess.numIndexes + 11 ] = (unsigned short)( numVertexes + 4 );

	*xyz++ = left[0]   + up[0]     + origin[0];
	*xyz++ = origin[1] + up[1]     + left[1];
	*xyz++ = origin[2] + up[2]     + left[2];

	*xyz++ = origin[0] - left[0]   + up[0];
	*xyz++ = origin[1] - left[1]   + up[1];
	*xyz++ = origin[2] - left[2]   + up[2];

	*xyz++ = origin[0] - left[0]   - up[0];
	*xyz++ = origin[1] - left[1]   - up[1];
	*xyz++ = origin[2] - left[2]   - up[2];

	*xyz++ = left[0]   + origin[0] - up[0];
	*xyz++ = origin[1] + left[1]   - up[1];
	*xyz++ = origin[2] + left[2]   - up[2];

	*xyz++ = origin[0];
	*xyz++ = origin[1];
	*xyz   = origin[2];

	/* constant normal, opposite the view forward axis */
	VectorSubtract( vec3_origin, &backEnd.viewParms.or.axis[0][0], normal );

	((vec3_t *)tess.normal)[ ndx ][0] = ((vec3_t *)tess.normal)[ ndx + 1 ][0] = ((vec3_t *)tess.normal)[ ndx + 2 ][0] = ((vec3_t *)tess.normal)[ ndx + 3 ][0] = ((vec3_t *)tess.normal)[ ndx + 4 ][0] = normal[0];
	((vec3_t *)tess.normal)[ ndx ][1] = ((vec3_t *)tess.normal)[ ndx + 1 ][1] = ((vec3_t *)tess.normal)[ ndx + 2 ][1] = ((vec3_t *)tess.normal)[ ndx + 3 ][1] = ((vec3_t *)tess.normal)[ ndx + 4 ][1] = normal[1];
	((vec3_t *)tess.normal)[ ndx ][2] = ((vec3_t *)tess.normal)[ ndx + 1 ][2] = ((vec3_t *)tess.normal)[ ndx + 2 ][2] = ((vec3_t *)tess.normal)[ ndx + 3 ][2] = ((vec3_t *)tess.normal)[ ndx + 4 ][2] = normal[2];

	tess.texCoords[0][ 2 * ndx     ] = tess.texCoords[1][ 2 * ndx     ] = s1;
	tess.texCoords[0][ 2 * ndx + 1 ] = tess.texCoords[1][ 2 * ndx + 1 ] = t1;
	tess.texCoords[0][ 2 * ndx + 2 ] = tess.texCoords[1][ 2 * ndx + 2 ] = s2;
	tess.texCoords[0][ 2 * ndx + 3 ] = tess.texCoords[1][ 2 * ndx + 3 ] = t1;
	tess.texCoords[0][ 2 * ndx + 4 ] = tess.texCoords[1][ 2 * ndx + 4 ] = s2;
	tess.texCoords[0][ 2 * ndx + 5 ] = tess.texCoords[1][ 2 * ndx + 5 ] = t2;
	tess.texCoords[0][ 2 * ndx + 6 ] = tess.texCoords[1][ 2 * ndx + 6 ] = s1;
	tess.texCoords[0][ 2 * ndx + 7 ] = tess.texCoords[1][ 2 * ndx + 7 ] = t2;
	tess.texCoords[0][ 2 * ndx + 8 ] = tess.texCoords[1][ 2 * ndx + 8 ] = ( s1 + s2 ) * 0.5f;
	tess.texCoords[0][ 2 * ndx + 9 ] = tess.texCoords[1][ 2 * ndx + 9 ] = ( t1 + t2 ) * 0.5f;

	/* center vertex keeps full alpha; the four corners fade alpha to 0 */
	((int *)tess.vertexColors)[ndx + 4] = *color;
	fadedColor = *color;
	((unsigned char *)&fadedColor)[3] = 0;
	((int *)tess.vertexColors)[ndx    ] = ((int *)tess.vertexColors)[ndx + 1]
		= ((int *)tess.vertexColors)[ndx + 2] = ((int *)tess.vertexColors)[ndx + 3] = fadedColor;

	tess.numVertexes += 5;
	tess.numIndexes  += 12;
}

void RB_AddQuadStampExt( float *origin, float *left, float *up, int *color,
                                 float s1, float t1, float s2, float t2 ) {
	int    numVertexes;
	unsigned short ndx;
	float *xyz;
	vec3_t normal;

	numVertexes = tess.numVertexes;
	if ( tess.numVertexes + 4 >= SHADER_MAX_VERTEXES || tess.numIndexes + 6 >= SHADER_MAX_INDEXES ) {
		RB_CheckOverflow( 4, 6 );
		numVertexes = tess.numVertexes;
	}

	xyz         = &tess.xyz[ tess.vertexComponentCount * numVertexes ];

	tess.indexes[ tess.numIndexes     ] = (unsigned short)( numVertexes     );
	tess.indexes[ tess.numIndexes + 1 ] = (unsigned short)( numVertexes + 1 );
	tess.indexes[ tess.numIndexes + 2 ] = (unsigned short)( numVertexes + 3 );
	tess.indexes[ tess.numIndexes + 3 ] = (unsigned short)( numVertexes + 3 );
	tess.indexes[ tess.numIndexes + 4 ] = (unsigned short)( numVertexes + 1 );
	tess.indexes[ tess.numIndexes + 5 ] = (unsigned short)( numVertexes + 2 );

	*xyz++ = origin[0] + left[0] + up[0];
	*xyz++ = origin[1] + left[1] + up[1];
	*xyz++ = origin[2] + left[2] + up[2];

	*xyz++ = origin[0] - left[0] + up[0];
	*xyz++ = origin[1] - left[1] + up[1];
	*xyz++ = origin[2] - left[2] + up[2];

	*xyz++ = origin[0] - left[0] - up[0];
	*xyz++ = origin[1] - left[1] - up[1];
	*xyz++ = origin[2] - left[2] - up[2];

	*xyz++ = origin[0] + left[0] - up[0];
	*xyz++ = origin[1] + left[1] - up[1];
	*xyz   = origin[2] + left[2] - up[2];

	/* constant normal, opposite the view forward axis */
	VectorSubtract( vec3_origin, &backEnd.viewParms.or.axis[0][0], normal );

	ndx = numVertexes;
	((vec3_t *)tess.normal)[ ndx ][0] = ((vec3_t *)tess.normal)[ ndx + 1 ][0] = ((vec3_t *)tess.normal)[ ndx + 2 ][0] = ((vec3_t *)tess.normal)[ ndx + 3 ][0] = normal[0];
	((vec3_t *)tess.normal)[ ndx ][1] = ((vec3_t *)tess.normal)[ ndx + 1 ][1] = ((vec3_t *)tess.normal)[ ndx + 2 ][1] = ((vec3_t *)tess.normal)[ ndx + 3 ][1] = normal[1];
	((vec3_t *)tess.normal)[ ndx ][2] = ((vec3_t *)tess.normal)[ ndx + 1 ][2] = ((vec3_t *)tess.normal)[ ndx + 2 ][2] = ((vec3_t *)tess.normal)[ ndx + 3 ][2] = normal[2];

	tess.texCoords[0][ 2 * ndx     ] = tess.texCoords[1][ 2 * ndx     ] = s1;
	tess.texCoords[0][ 2 * ndx + 1 ] = tess.texCoords[1][ 2 * ndx + 1 ] = t1;
	tess.texCoords[0][ 2 * ndx + 2 ] = tess.texCoords[1][ 2 * ndx + 2 ] = s2;
	tess.texCoords[0][ 2 * ndx + 3 ] = tess.texCoords[1][ 2 * ndx + 3 ] = t1;
	tess.texCoords[0][ 2 * ndx + 4 ] = tess.texCoords[1][ 2 * ndx + 4 ] = s2;
	tess.texCoords[0][ 2 * ndx + 5 ] = tess.texCoords[1][ 2 * ndx + 5 ] = t2;
	tess.texCoords[0][ 2 * ndx + 6 ] = tess.texCoords[1][ 2 * ndx + 6 ] = s1;
	tess.texCoords[0][ 2 * ndx + 7 ] = tess.texCoords[1][ 2 * ndx + 7 ] = t2;

	/* constant color across all four vertices */
	((int *)tess.vertexColors)[ndx    ] = ((int *)tess.vertexColors)[ndx + 1]
		= ((int *)tess.vertexColors)[ndx + 2] = ((int *)tess.vertexColors)[ndx + 3] = *color;

	tess.numVertexes += 4;
	tess.numIndexes  += 6;
}

void RB_AddQuadStamp( float *up, float *left, int *color, float *origin ) {
	RB_AddQuadStampExt( origin, left, up, color, 0.0f, 0.0f, 1.0f, 1.0f );
}

void RB_SurfaceSplash( void ) {
	refEntity_t *e;
	float  radius;
	float  left[3], up[3];

	e      = &backEnd.currentEntity->e;
	radius = e->radius;

	VectorSet( left, -radius, 0, 0 );
	VectorSet( up, 0, radius, 0 );

	if ( backEnd.viewParms.isMirror )
		VectorSubtract( vec3_origin, left, left );

	RB_AddQuadStampExt( e->origin, left, up, (int *)e->shaderRGBA,
	                    0.0f, 0.0f, 1.0f, 1.0f );
}

/*
==================
RB_SurfaceSprite

A camera-facing quad; a nonzero entity rotation spins it about the view
forward axis.
==================
*/
void RB_SurfaceSprite( void ) {
	float  radius, radius2;
	float  left[3], up[3];

	radius  = backEnd.currentEntity->e.radius;
	radius2 = backEnd.currentEntity->e.backlerp;

	if ( backEnd.currentEntity->e.rotation == 0.0f ) {
		VectorScale( &backEnd.viewParms.or.axis[1][0], radius, left );
		VectorScale( &backEnd.viewParms.or.axis[2][0], radius2, up );
	} else {
		float  ang, s, c;
		float *sinOut, *cosOut;

		ang = M_PI * backEnd.currentEntity->e.rotation / 180.0f;
		cosOut = &c;
		sinOut = &s;
		__asm {
			push    eax
			push    ecx
			fld     ang
			fsincos
			mov     ecx, cosOut
			mov     eax, sinOut
			fstp    dword ptr [ecx]
			fstp    dword ptr [eax]
			pop     ecx
			pop     eax
		}

		VectorScale( &backEnd.viewParms.or.axis[1][0], c * radius, left );
		VectorMA( left, -s * radius, &backEnd.viewParms.or.axis[2][0], left );

		VectorScale( &backEnd.viewParms.or.axis[2][0], c * radius2, up );
		VectorMA( up, s * radius2, &backEnd.viewParms.or.axis[1][0], up );
	}

	if ( backEnd.viewParms.isMirror )
		VectorSubtract( vec3_origin, left, left );

	RB_AddQuadStampExt( backEnd.currentEntity->e.origin, left, up,
	                    (int *)backEnd.currentEntity->e.shaderRGBA,
	                    0.0f, 0.0f, 1.0f, 1.0f );
}

void RB_SurfaceOrientedQuad( void ) {
	float  width, height;
	float  right[3], up[3];

	width  = backEnd.currentEntity->e.radius;
	height = backEnd.currentEntity->e.backlerp;

	MakeNormalVectors( backEnd.currentEntity->e.axis[0], right, up );

	if ( backEnd.currentEntity->e.rotation == 0.0f ) {
		VectorScale( right, width, right );
		VectorScale( up, height, up );
	} else {
		float  ang, s, c;
		float *sinOut, *cosOut;
		float  tmp[3], tmp2[3];

		ang = M_PI * backEnd.currentEntity->e.rotation / 180.0f;
		cosOut = &c;
		sinOut = &s;
		__asm {
			push    eax
			push    ecx
			fld     ang
			fsincos
			mov     ecx, cosOut
			mov     eax, sinOut
			fstp    dword ptr [ecx]
			fstp    dword ptr [eax]
			pop     ecx
			pop     eax
		}

		VectorScale( right, c * width, tmp );
		VectorMA( tmp, -s * width, up, tmp );

		VectorScale( up, c * height, tmp2 );
		VectorMA( tmp2, s * height, right, up );

		VectorCopy( tmp, right );
	}

	if ( backEnd.viewParms.isMirror )
		VectorSubtract( vec3_origin, right, right );

	RB_AddQuadStampExt( backEnd.currentEntity->e.origin, right, up,
	                    (int *)backEnd.currentEntity->e.shaderRGBA,
	                    0.0f, 0.0f, 1.0f, 1.0f );
}

/*
=====================
RB_SurfacePolychain

Triangle-fans the source poly into the tess arrays, then marks which world
dlights actually reach it (per-entity lit shaders only).
=====================
*/
void RB_SurfacePolychain( srfPoly_t *p ) {
	int          i, v;
	float       *xyz;
	float       *st0;
	float       *st1;
	int         *colors;
	dlight_t    *dl;
	float        radiusSq;
	float        dx, dy, dz;

	if ( tess.numVertexes + p->numVerts >= SHADER_MAX_VERTEXES
		|| tess.numIndexes + 3 * ( p->numVerts - 2 ) >= SHADER_MAX_INDEXES )
		RB_CheckOverflow( p->numVerts, 3 * ( p->numVerts - 2 ) );

	/* fan triangles into the tess array */
	xyz    = &tess.xyz[ tess.vertexComponentCount * tess.numVertexes ];
	st0    = &tess.texCoords[0][ 2 * tess.numVertexes ];
	st1    = &tess.texCoords[1][ 2 * tess.numVertexes ];
	colors = &((int *)tess.vertexColors)[ tess.numVertexes ];
	for ( i = 0; i < p->numVerts; i++ ) {
		VectorCopy( p->verts[i].xyz, xyz );
		st0[0] = p->verts[i].st[0];
		st0[1] = p->verts[i].st[1];
		st1[0] = p->verts[i].lightmap[0];
		st1[1] = p->verts[i].lightmap[1];
		*colors = *(int *)p->verts[i].modulate;
		xyz += tess.vertexComponentCount;
		st0 += 2;
		st1 += 2;
		colors++;
	}

	/* find the dlights that reach it */
	if ( tr.refdef.num_dlights && ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) ) {
		for ( i = 0; i < tr.refdef.num_dlights; i++ ) {
			dl = &tr.refdef.dlights[i];
			if ( tess.dlightBits & ( 1 << i ) )
				continue;

			radiusSq = dl->radius * dl->radius;
			for ( v = 0; v < p->numVerts; v++ ) {
				dx = (float)p->verts[v].xyz[0] - dl->transformed[0];
				dy = (float)p->verts[v].xyz[1] - dl->transformed[1];
				dz = (float)p->verts[v].xyz[2] - dl->transformed[2];
				if ( dz * dz + dy * dy + dx * dx < radiusSq ) {
					tess.dlightBits |= 1 << i;
					break;
				}
			}
		}
	}

	/* generate fan indexes into the tess array */
	for ( i = 0; i < p->numVerts - 2; i++ ) {
		tess.indexes[ tess.numIndexes + 0 ] = tess.numVertexes;
		tess.indexes[ tess.numIndexes + 1 ] = tess.numVertexes + i + 1;
		tess.indexes[ tess.numIndexes + 2 ] = tess.numVertexes + i + 2;
		tess.numIndexes += 3;
	}

	tess.numVertexes += p->numVerts;
}

#define NUM_BEAM_SEGS 6

void RB_SurfaceBeam( void ) {
	refEntity_t *e;
	int    i;
	float  perpvec[3];
	float  direction[3], normalized_direction[3];
	float  start_points[NUM_BEAM_SEGS][3], end_points[NUM_BEAM_SEGS][3];
	float  oldorigin[3], origin[3];

	e = &backEnd.currentEntity->e;

	oldorigin[0] = e->oldorigin[0];
	oldorigin[1] = e->oldorigin[1];
	oldorigin[2] = e->oldorigin[2];

	origin[0] = e->origin[0];
	origin[1] = e->origin[1];
	origin[2] = e->origin[2];

	normalized_direction[0] = direction[0] = oldorigin[0] - origin[0];
	normalized_direction[1] = direction[1] = oldorigin[1] - origin[1];
	normalized_direction[2] = direction[2] = oldorigin[2] - origin[2];

	if ( VectorNormalize( normalized_direction ) == 0 )
		return;

	PerpendicularVector( perpvec, normalized_direction );

	VectorScale( perpvec, 4, perpvec );

	for ( i = 0; i < NUM_BEAM_SEGS; i++ ) {
		RotatePointAroundVector( start_points[i], normalized_direction, perpvec,
		                         ( 360.0f / NUM_BEAM_SEGS ) * i );
		VectorAdd( start_points[i], direction, end_points[i] );
	}

	GL_Bind( tr.whiteImage );
	GL_State( GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE );
	RB_BeginImmediateMode();

	tr.debug.immediateColorR = -1;
	tr.debug.immediateColorG = 0;
	tr.debug.immediateColorB = 0;
	tr.debug.immediateColorA = -1;
	tr.debug.immediateMode = GL_TRIANGLE_STRIP;

	for ( i = 0; i <= NUM_BEAM_SEGS; i++ ) {
		RB_glVertex3fv( start_points[i % NUM_BEAM_SEGS] );
		RB_glVertex3fv( end_points[i % NUM_BEAM_SEGS] );
	}

	RB_glEnd();
	RB_EndImmediateMode();
}

/*
=================
DoLine

side is the already-normalized quad-width direction; spanWidth offsets each of
the two segment endpoints to both sides.
=================
*/
void DoLine( float *start, float *end, float *side, float spanWidth ) {
	float  negSpan;
	int    color;
	float *xyz;
	float *st;
	int   *colors;
	unsigned short *indexes;
	int    vbase;

	if ( tess.numVertexes + 4 >= SHADER_MAX_VERTEXES || tess.numIndexes + 6 >= SHADER_MAX_INDEXES )
		RB_CheckOverflow( 4, 6 );

	xyz     = tess.xyz;
	xyz    += tess.vertexComponentCount * tess.numVertexes;
	negSpan = -spanWidth;
	st      = tess.texCoords[0];
	st     += 2 * tess.numVertexes;
	color   = *(int *)backEnd.currentEntity->e.shaderRGBA;
	colors  = (int *)tess.vertexColors;
	colors += tess.numVertexes;

	xyz[0] = spanWidth * side[0] + start[0];
	xyz[1] = spanWidth * side[1] + start[1];
	xyz[2] = spanWidth * side[2] + start[2];
	xyz += tess.vertexComponentCount;
	*st++ = 0.0f;
	*st++ = 0.0f;
	*colors++ = color;

	xyz[0] = negSpan * side[0] + start[0];
	xyz[1] = negSpan * side[1] + start[1];
	xyz[2] = negSpan * side[2] + start[2];
	xyz += tess.vertexComponentCount;
	*st++ = 1.0f;
	*st++ = 0.0f;
	*colors++ = color;

	xyz[0] = spanWidth * side[0] + end[0];
	xyz[1] = spanWidth * side[1] + end[1];
	xyz[2] = spanWidth * side[2] + end[2];
	xyz += tess.vertexComponentCount;
	*st++ = 0.0f;
	*st++ = 1.0f;
	*colors++ = color;

	xyz[0] = negSpan * side[0] + end[0];
	xyz[1] = negSpan * side[1] + end[1];
	xyz[2] = negSpan * side[2] + end[2];
	*st++ = 1.0f;
	*st++ = 1.0f;
	*colors++ = color;

	indexes = tess.indexes;
	vbase   = tess.numVertexes;
	indexes[tess.numIndexes++] = (unsigned short)( vbase     );
	indexes[tess.numIndexes++] = (unsigned short)( vbase + 1 );
	indexes[tess.numIndexes++] = (unsigned short)( vbase + 2 );
	indexes[tess.numIndexes++] = (unsigned short)( vbase + 2 );
	indexes[tess.numIndexes++] = (unsigned short)( vbase + 1 );
	indexes[tess.numIndexes++] = (unsigned short)( vbase + 3 );

	tess.numVertexes += 4;
}

void RB_SurfaceLine( void ) {
	refEntity_t *e;
	float  start[3], end[3];
	float  startFromView[3], endFromView[3];
	float  side[3];

	e = &backEnd.currentEntity->e;

	/* segment runs origin -> oldorigin */
	end[0]   = e->oldorigin[0];
	end[1]   = e->oldorigin[1];
	end[2]   = e->oldorigin[2];
	start[0] = e->origin[0];
	start[1] = e->origin[1];
	start[2] = e->origin[2];

	startFromView[0] = start[0] - backEnd.viewParms.or.origin[0];
	startFromView[1] = start[1] - backEnd.viewParms.or.origin[1];
	startFromView[2] = start[2] - backEnd.viewParms.or.origin[2];
	endFromView[0]   = end[0] - backEnd.viewParms.or.origin[0];
	endFromView[1]   = end[1] - backEnd.viewParms.or.origin[1];
	endFromView[2]   = end[2] - backEnd.viewParms.or.origin[2];
	CrossProduct( startFromView, endFromView, side );
	VectorNormalize( side );

	DoLine( start, end, side, e->radius );
}

#define CYLINDER_MIN_SEGS   8
#define CYLINDER_MAX_SEGS  32

/*
====================
RB_SurfaceCylinder

A view-adaptive tube between origin (backlerp) and oldorigin (radius).
====================
*/
void RB_SurfaceCylinder( void ) {
	refEntity_t *e;
	int    i;
	int    segs;
	int    color;
	float  lodDist;
	float  step;
	float  angle;
	float  c, s;
	float *sinOut, *cosOut;
	float  right[3], up[3];
	float  start[CYLINDER_MAX_SEGS + 1][3];
	float  end[CYLINDER_MAX_SEGS + 1][3];
	float *xyz;
	float *st;
	int   *colors;

	e = &backEnd.currentEntity->e;

	{
		float  viewDir[3];

		VectorAdd( e->origin, e->oldorigin, viewDir );
		VectorScale( viewDir, 0.5f, viewDir );
		VectorSubtract( viewDir, backEnd.viewParms.or.origin, viewDir );
		lodDist = VectorNormalize( viewDir );
	}

	segs = FastRound( ( 1.0f - lodDist * ( backEnd.viewParms.fovX / 90.0f ) / 1024.0f ) * 32.0f );
	if ( segs < CYLINDER_MIN_SEGS )
		segs = CYLINDER_MIN_SEGS;
	else if ( segs > CYLINDER_MAX_SEGS )
		segs = CYLINDER_MAX_SEGS;

	if ( tess.numVertexes + 2 * segs + 2 >= SHADER_MAX_VERTEXES
		|| tess.numIndexes + 6 * segs >= SHADER_MAX_INDEXES )
		RB_CheckOverflow( 2 * segs + 2, 6 * segs );

	{
		float  forward[3];

		VectorSubtract( e->origin, e->oldorigin, forward );
		VectorNormalize( forward );
		MakeNormalVectors( forward, right, up );
	}

	step = ( 1.0f / segs ) * ( 2.0f * M_PI );

	for ( i = 0; i < segs; i++ ) {
		angle = i * step;
		cosOut = &c;
		sinOut = &s;
		__asm {
			push    eax
			push    ecx
			fld     angle
			fsincos
			mov     ecx, cosOut
			mov     eax, sinOut
			fstp    dword ptr [ecx]
			fstp    dword ptr [eax]
			pop     ecx
			pop     eax
		}

		start[i][0] = up[0] * ( c * e->backlerp ) + right[0] * ( s * e->backlerp ) + e->origin[0];
		start[i][1] = up[1] * ( c * e->backlerp ) + right[1] * ( s * e->backlerp ) + e->origin[1];
		start[i][2] = up[2] * ( c * e->backlerp ) + right[2] * ( s * e->backlerp ) + e->origin[2];

		end[i][0] = up[0] * ( c * e->radius ) + right[0] * ( s * e->radius ) + e->oldorigin[0];
		end[i][1] = up[1] * ( c * e->radius ) + right[1] * ( s * e->radius ) + e->oldorigin[1];
		end[i][2] = up[2] * ( c * e->radius ) + right[2] * ( s * e->radius ) + e->oldorigin[2];
	}

	/* close the ring: element [segs] repeats element [0] */
	VectorCopy( start[0], start[segs] );
	VectorCopy( end[0], end[segs] );

	step = 1.0f / segs;

	for ( i = 0; i < segs; i++ ) {
		tess.indexes[ tess.numIndexes     ] = (unsigned short)( tess.numVertexes + 2 * i     );
		tess.indexes[ tess.numIndexes + 1 ] = (unsigned short)( tess.numVertexes + 2 * i + 1 );
		tess.indexes[ tess.numIndexes + 2 ] = (unsigned short)( tess.numVertexes + 2 * i + 3 );
		tess.numIndexes += 3;

		tess.indexes[ tess.numIndexes     ] = (unsigned short)( tess.numVertexes + 2 * i + 3 );
		tess.indexes[ tess.numIndexes + 1 ] = (unsigned short)( tess.numVertexes + 2 * i + 2 );
		tess.indexes[ tess.numIndexes + 2 ] = (unsigned short)( tess.numVertexes + 2 * i     );
		tess.numIndexes += 3;
	}

	xyz    = &tess.xyz[ tess.vertexComponentCount * tess.numVertexes ];
	st     = &tess.texCoords[0][ 2 * tess.numVertexes ];
	colors = &((int *)tess.vertexColors)[ tess.numVertexes ];
	color  = *(int *)backEnd.currentEntity->e.shaderRGBA;

	for ( i = 0; i <= segs; i++ ) {
		VectorCopy( start[i], xyz );
		xyz += tess.vertexComponentCount;
		*st++ = i * step;
		*st++ = 1.0f;
		*colors++ = color;

		VectorCopy( end[i], xyz );
		xyz += tess.vertexComponentCount;
		*st++ = i * step;
		*st++ = 0.0f;
		*colors++ = color;
	}

	tess.numVertexes += 2 * i;
}

/*
=================
DoRailCore

A single flat quad spanning start..end.  start gets texture S = 0, end gets
S = length / 256; width offsets both endpoints to either side.
=================
*/
void DoRailCore( float *start, float *end, float *up, float length, float width ) {
	float  t;
	float  negWidth;
	int    color;
	float *xyz;
	float *st;
	int   *colors;
	unsigned short *indexes;
	int    vbase;

	t        = length * 0.00390625f;                  /* length / 256 */
	negWidth = -width;
	xyz=tess.xyz+tess.numVertexes*tess.vertexComponentCount;
	st       = tess.texCoords[0];
	st      += 2 * tess.numVertexes;
	color    = *(int *)backEnd.currentEntity->e.shaderRGBA;
	colors=(int *)tess.vertexColors+tess.numVertexes;

	/* vertex 0: start + width * up,  st (0, 0) */
	xyz[0] = width * up[0] + start[0];
	xyz[1] = width * up[1] + start[1];
	xyz[2] = width * up[2] + start[2];
	xyz += tess.vertexComponentCount;
	*st++ = 0.0f;
	*st++ = 0.0f;
	*colors++ = color;

	/* vertex 1: start - width * up,  st (0, 1) */
	xyz[0] = negWidth * up[0] + start[0];
	xyz[1] = negWidth * up[1] + start[1];
	xyz[2] = negWidth * up[2] + start[2];
	xyz += tess.vertexComponentCount;
	*st++ = 0.0f;
	*st++ = 1.0f;
	*colors++ = color;

	/* vertex 2: end + width * up,  st (t, 0) */
	xyz[0] = width * up[0] + end[0];
	xyz[1] = width * up[1] + end[1];
	xyz[2] = width * up[2] + end[2];
	xyz += tess.vertexComponentCount;
	*st++ = t;
	*st++ = 0.0f;
	*colors++ = color;

	/* vertex 3: end - width * up,  st (t, 1) */
	xyz[0] = negWidth * up[0] + end[0];
	xyz[1] = negWidth * up[1] + end[1];
	xyz[2] = negWidth * up[2] + end[2];
	*st++ = t;
	*st++ = 1.0f;
	*colors++ = color;

	indexes = tess.indexes;
	vbase   = tess.numVertexes;
	indexes[tess.numIndexes++] = (unsigned short)( vbase     );
	indexes[tess.numIndexes++] = (unsigned short)( vbase + 1 );
	indexes[tess.numIndexes++] = (unsigned short)( vbase + 2 );
	indexes[tess.numIndexes++] = (unsigned short)( vbase + 2 );
	indexes[tess.numIndexes++] = (unsigned short)( vbase + 1 );
	indexes[tess.numIndexes++] = (unsigned short)( vbase + 3 );

	tess.numVertexes += 4;
}

void DoRailDiscs( int numSegs, float *start, float *dir,
                          float *right, float *up ) {
	int    i;
	float  pos[4][3];
	float v[3];
	int    spanWidth;
	float  c, s;
	float  radians;
	float *sinOut, *cosOut;
	int    color;
	float *xyz;
	float *st;
	int   *colors;

	spanWidth = r_railWidth->integer;

	if ( numSegs > 1 )
		numSegs--;
	if ( !numSegs )
		return;

	for ( i = 0; i < 4; i++ ) {
		cosOut = &c;
		sinOut = &s;
		radians = (float)( (float)( ( 45 + i * 90 ) * M_PI ) / 180.0f );
		__asm {
			push    eax
			push    ecx
			fld     radians
			fsincos
			mov     ecx, cosOut
			mov     eax, sinOut
			fstp    dword ptr [ecx]
			fstp    dword ptr [eax]
			pop     ecx
			pop     eax
		}

		v[0] = ( right[0] * c + up[0] * s ) * 0.25f * spanWidth;
		v[1] = ( right[1] * c + up[1] * s ) * 0.25f * spanWidth;
		v[2] = ( right[2] * c + up[2] * s ) * 0.25f * spanWidth;

		VectorAdd( start, v, pos[i] );

		if ( numSegs > 1 ) {
			VectorAdd( pos[i], dir, pos[i] );
		}
	}

	color = *(int *)backEnd.currentEntity->e.shaderRGBA;

	for ( i = 0; i < numSegs; i++ ) {
		int j;

		RB_CHECKOVERFLOW_EXPANDED( 4, 6 );

		xyz    = &tess.xyz[ tess.vertexComponentCount * tess.numVertexes ];
		st     = &tess.texCoords[0][ 2 * tess.numVertexes ];
		colors = &((int *)tess.vertexColors)[ tess.numVertexes ];

		for ( j = 0; j < 4; j++ ) {
			VectorCopy( pos[j], xyz );
			xyz += tess.vertexComponentCount;
			*st++ = ( j < 2 );
			*st++ = ( j && j != 3 );
			*colors++ = color;
			VectorAdd( pos[j], dir, pos[j] );
		}

		tess.indexes[ tess.numIndexes++ ] = tess.numVertexes;
		tess.indexes[ tess.numIndexes++ ] = tess.numVertexes + 1;
		tess.indexes[ tess.numIndexes++ ] = tess.numVertexes + 3;
		tess.indexes[ tess.numIndexes++ ] = tess.numVertexes + 3;
		tess.indexes[ tess.numIndexes++ ] = tess.numVertexes + 1;
		tess.indexes[ tess.numIndexes++ ] = tess.numVertexes + 2;
		tess.numVertexes += 4;
	}
}

void RB_SurfaceRailRings( void ) {
	refEntity_t *e;
	float  start[3], end[3], direction[3], right[3], up[3];
	float  length;
	int    segs;

	e = &backEnd.currentEntity->e;

	start[0] = e->oldorigin[0];
	start[1] = e->oldorigin[1];
	start[2] = e->oldorigin[2];
	end[0]   = e->origin[0];
	end[1]   = e->origin[1];
	end[2]   = e->origin[2];

	direction[0] = end[0] - start[0];
	direction[1] = end[1] - start[1];
	direction[2] = end[2] - start[2];
	length = VectorNormalize( direction );
	MakeNormalVectors( direction, right, up );

	segs = (int)( length / r_railSegmentLength->value );
	if ( segs <= 0 )
		segs = 1;

	/* direction becomes the per-segment step */
	direction[0] = direction[0] * r_railSegmentLength->value;
	direction[1] = direction[1] * r_railSegmentLength->value;
	direction[2] = direction[2] * r_railSegmentLength->value;

	DoRailDiscs( segs, start, direction, right, up );
}

void RB_SurfaceRailCore( void ) {
	refEntity_t *e;
	float  start[3], end[3], direction[3];
	float  startFromView[3], endFromView[3];
	float  length;

	e = &backEnd.currentEntity->e;

	/* segment runs oldorigin (S = 0) -> origin (S = t) */
	start[0] = e->oldorigin[0];
	start[1] = e->oldorigin[1];
	start[2] = e->oldorigin[2];
	end[0]   = e->origin[0];
	end[1]   = e->origin[1];
	end[2]   = e->origin[2];

	direction[0] = end[0] - start[0];
	direction[1] = end[1] - start[1];
	direction[2] = end[2] - start[2];
	length = VectorNormalize( direction );

	startFromView[0] = start[0] - backEnd.viewParms.or.origin[0];
	startFromView[1] = start[1] - backEnd.viewParms.or.origin[1];
	startFromView[2] = start[2] - backEnd.viewParms.or.origin[2];
	VectorNormalize( startFromView );
	endFromView[0]   = end[0] - backEnd.viewParms.or.origin[0];
	endFromView[1]   = end[1] - backEnd.viewParms.or.origin[1];
	endFromView[2]   = end[2] - backEnd.viewParms.or.origin[2];
	VectorNormalize( endFromView );

	/* compute side vector */
	direction[0] = startFromView[1] * endFromView[2] - startFromView[2] * endFromView[1];
	direction[1] = startFromView[2] * endFromView[0] - startFromView[0] * endFromView[2];
	direction[2] = startFromView[0] * endFromView[1] - startFromView[1] * endFromView[0];
	VectorNormalize( direction );

	DoRailCore( start, end, direction, length, r_railCoreWidth->value );
}

void RB_SurfaceLightningBolt( void ) {
	refEntity_t *e;
	float  start[3], end[3], direction[3];
	float  startFromView[3], endFromView[3], side[3], rotatedSide[3];
	float  length;
	int    i;

	e = &backEnd.currentEntity->e;

	/* segment runs origin (S = 0) -> oldorigin (S = t) */
	end[0]   = e->oldorigin[0];
	end[1]   = e->oldorigin[1];
	end[2]   = e->oldorigin[2];
	start[0] = e->origin[0];
	start[1] = e->origin[1];
	start[2] = e->origin[2];

	direction[0] = end[0] - start[0];
	direction[1] = end[1] - start[1];
	direction[2] = end[2] - start[2];
	length = VectorNormalize( direction );

	startFromView[0] = start[0] - backEnd.viewParms.or.origin[0];
	startFromView[1] = start[1] - backEnd.viewParms.or.origin[1];
	startFromView[2] = start[2] - backEnd.viewParms.or.origin[2];
	VectorNormalize( startFromView );
	endFromView[0]   = end[0] - backEnd.viewParms.or.origin[0];
	endFromView[1]   = end[1] - backEnd.viewParms.or.origin[1];
	endFromView[2]   = end[2] - backEnd.viewParms.or.origin[2];
	VectorNormalize( endFromView );

	/* compute side vector */
	side[0] = startFromView[1] * endFromView[2] - startFromView[2] * endFromView[1];
	side[1] = startFromView[2] * endFromView[0] - startFromView[0] * endFromView[2];
	side[2] = startFromView[0] * endFromView[1] - startFromView[1] * endFromView[0];
	VectorNormalize( side );

	for ( i = 0; i < 4; i++ ) {
		DoRailCore( start, end, side, length, 8.0 );
		RotatePointAroundVector( rotatedSide, direction, side, 45.0 );
		side[0] = rotatedSide[0];
		side[1] = rotatedSide[1];
		side[2] = rotatedSide[2];
	}
}

void RB_SurfaceTriangles( srfTriangles_t *surface ) {
	unsigned short *indexes;
	unsigned short *src;
	int  baseVertex;
	int  numVerts;
	int  i;

	if ( surface->numVerts + tess.numVertexes >= SHADER_MAX_VERTEXES
		|| surface->numIndexes + tess.numIndexes >= SHADER_MAX_INDEXES )
		RB_CheckOverflow( surface->numVerts, surface->numIndexes );

	tess.dlightBits |= surface->dlightBits;

	/* adjusted indexes, copied back to front */
	src        = surface->indexes;
	indexes    = &tess.indexes[ tess.numIndexes ];
	baseVertex = tess.numVertexes;
	for ( i = surface->numIndexes - 1; i >= 0; i-- )
		indexes[i] = (unsigned short)( baseVertex + src[i] );
	tess.numIndexes += surface->numIndexes;

	numVerts = surface->numVerts;
	if ( ( tess.shader->needsFlags & 2 ) != 0
		|| ( r_dlightQuality->integer && tess.dlightBits ) ) {
		Com_Memcpy( &tess.normal[ 3 * tess.numVertexes ], surface->normals, numVerts * sizeof( vec3_t ) );
		tess.requiresVertexBasis = 1;

		if ( ( tess.shader->needsFlags & 0xC ) != 0 ) {
			if ( surface->tangents ) {
				Com_Memcpy( &tess.stageTangents[ 3 * tess.numVertexes ], surface->tangents, numVerts * sizeof( vec3_t ) );
				tess.stageTangentsValid = 1;
			}
			if ( surface->bitangents ) {
				Com_Memcpy( &tess.stageBitangents[ 3 * tess.numVertexes ], surface->bitangents, numVerts * sizeof( vec3_t ) );
				tess.stageBitangentsValid = 1;
			}
		}
	}

	Com_Memcpy( &tess.xyz[ 3 * tess.numVertexes ], surface->positions, numVerts * sizeof( vec3_t ) );
	Com_Memcpy( &tess.texCoords[0][ 2 * tess.numVertexes ], surface->texCoords, 8 * numVerts );
	Com_Memcpy( &tess.texCoords[1][ 2 * tess.numVertexes ], surface->lightmapCoords, 8 * numVerts );
	Com_Memcpy( tess.vertexColors[ tess.numVertexes ], surface->colors, 4 * numVerts );

	tess.numVertexes += surface->numVerts;
}

/*
===================
RB_DlightFallback

Expands an optimized surface's shared indexes into the ordinary tess arrays
(rebasing them by indexes[0]) so the dynamic-light passes can run.
===================
*/
void RB_DlightFallback( srfTriangles_t *surface ) {
	unsigned short *indexes;
	int  adjust;
	int  i;

	if ( surface->numVerts + tess.numVertexes >= SHADER_MAX_VERTEXES
		|| surface->numIndexes + tess.numIndexes >= SHADER_MAX_INDEXES )
		RB_CheckOverflow( surface->numVerts, surface->numIndexes );

	if ( r_dlightQuality->integer ) {
		Com_Memcpy( &tess.stageTangents[ 3 * tess.numVertexes ], surface->tangents, surface->numVerts * sizeof( vec3_t ) );
		Com_Memcpy( &tess.stageBitangents[ 3 * tess.numVertexes ], surface->bitangents, surface->numVerts * sizeof( vec3_t ) );
		Com_Memcpy( &tess.normal[ 3 * tess.numVertexes ], surface->normals, surface->numVerts * sizeof( vec3_t ) );
		tess.stageTangentsValid   = 1;
		tess.stageBitangentsValid = 1;
		tess.requiresVertexBasis  = 1;
	}

	Com_Memcpy( &tess.texCoords[0][ 2 * tess.numVertexes ], surface->texCoords, 8 * surface->numVerts );
	Com_Memcpy( &tess.texCoords[1][ 2 * tess.numVertexes ], surface->lightmapCoords, 8 * surface->numVerts );
	Com_Memcpy( tess.vertexColors[ tess.numVertexes ], surface->colors, 4 * surface->numVerts );
	Com_Memcpy( &tess.xyz[ 3 * tess.numVertexes ], surface->positions, surface->numVerts * sizeof( vec3_t ) );

	/* rebase the shared indexes onto this batch */
	indexes = tess.indexes;
	adjust  = tess.numVertexes - surface->indexes[0];
	for ( i = 0; i < surface->numIndexes; i++ )
		indexes[ tess.numIndexes + i ] = (unsigned short)( surface->indexes[i] + adjust );

	tess.numVertexes += surface->numVerts;
	tess.numIndexes  += surface->numIndexes;

	tess.dlightBits |= surface->dlightBits;
}


/*
=====================
RB_SurfaceOptimized

Batches a world surface's pre-built indexes for the optimized end-surface
paths, and falls back to full tessellation when the surface is dlit.
=====================
*/
void RB_SurfaceOptimized( srfTriangles_t *surface ) {
	if ( tess.renderedIndexCount + surface->numIndexes >= 0x20000 ) {
		RB_EndSurface();
		backEnd.currentEntity = tess.entity;
		RB_BeginSurface( tess.shader, tess.vertexComponentCount );
	}

	if ( !tess.optimizedVertexEnd ) {
		tess.optimizedFirstVertex = surface->indexes[0];
		tess.optimizedVertexEnd   = surface->indexes[0] + surface->numVerts;
	} else {
		if ( tess.optimizedFirstVertex > surface->indexes[0] )
			tess.optimizedFirstVertex = surface->indexes[0];
		if ( tess.optimizedVertexEnd < surface->indexes[0] + surface->numVerts )
			tess.optimizedVertexEnd = surface->indexes[0] + surface->numVerts;
	}

	Com_Memcpy( tess.optimizedIndexes + 2 * tess.renderedIndexCount, (unsigned char *)surface->indexes, 2 * surface->numIndexes );

	tess.renderedIndexCount += surface->numIndexes;
	tess.renderedVertexCount += surface->numVerts;

	if ( backEnd.refdef.num_dlights && surface->dlightBits
		&& ( !glConfig.NVVertexArrayRange || tr.vertexStorageMode == glState.currentStorageMode ) )
		RB_DlightFallback( surface );
}

/*
=================
RB_SurfaceAxis

Draws x/y/z lines from the origin for orientation debugging
=================
*/
void RB_SurfaceAxis( void ) {
	RB_BeginImmediateMode();
	GL_Bind( tr.whiteImage );
	if ( tr.debug.immediateLineWidth != 3.0f ) {
		tr.debug.immediateLineWidth = 3.0f;
		qglLineWidth( 3.0f );
	}
	tr.debug.immediateMode = GL_LINES;
	tr.debug.immediateColorR = -1;
	tr.debug.immediateColorG = 0;
	tr.debug.immediateColorB = 0;
	tr.debug.immediateColorA = -1;
	RB_glVertex3f( 0.0f, 0.0f, 0.0f );
	RB_glVertex3f( 16.0f, 0.0f, 0.0f );
	tr.debug.immediateColorR = 0;
	tr.debug.immediateColorG = -1;
	tr.debug.immediateColorB = 0;
	tr.debug.immediateColorA = -1;
	RB_glVertex3f( 0.0f, 0.0f, 0.0f );
	RB_glVertex3f( 0.0f, 16.0f, 0.0f );
	tr.debug.immediateColorR = 0;
	tr.debug.immediateColorG = 0;
	tr.debug.immediateColorB = -1;
	tr.debug.immediateColorA = -1;
	RB_glVertex3f( 0.0f, 0.0f, 0.0f );
	RB_glVertex3f( 0.0f, 0.0f, 16.0f );
	qglDrawArrays( tr.debug.immediateMode, 0, tr.debug.immediateVertexCount );
	tr.debug.immediateVertexCount = 0;
	tr.debug.immediateMode = 0;
	if ( tr.debug.immediateLineWidth != 1.0f ) {
		tr.debug.immediateLineWidth = 1.0f;
		qglLineWidth( 1.0f );
	}
	tr.debug.immediateModeActive = 0;
	R_FogOn();
	qglVertexPointer( 3, GL_FLOAT, 0, tess.xyz );
}

/*
==================
RB_SurfaceEntity

Entities that have a single procedurally generated surface
==================
*/
void RB_SurfaceEntity( void ) {
	switch ( backEnd.currentEntity->e.reType ) {
		case 5:
			RB_SurfaceSplash();
			break;
		case 4:
			RB_SurfaceSprite();
			break;
		case 0xC:
			RB_SurfaceOrientedQuad();
			break;
		case 6:
			RB_SurfaceBeam();
			break;
		case 7:
			RB_SurfaceRailCore();
			break;
		case 9:
			RB_SurfaceRailRings();
			break;
		case 0xA:
			RB_SurfaceLightningBolt();
			break;
		case 0xE:
			ri.Printf( PRINT_ALL, "FXPORT RT_ELECTRICITY TDB\n" );
			break;
		case 0xD:
			RB_SurfaceLine();
			break;
		case 0xF:
			RB_SurfaceCylinder();
			break;
		default:
			RB_SurfaceAxis();
			break;
	}
}

void RB_SurfaceBad( void ) {
	ri.Printf( PRINT_ALL, "Bad surface tesselated.\n" );
}

void RB_SurfaceSkip( void ) {
}

rb_surfaceFunc_t rb_surfaceTable[SF_NUM_SURFACE_TYPES] = {
	(rb_surfaceFunc_t)RB_SurfaceBad,        /* SF_BAD */
	(rb_surfaceFunc_t)RB_SurfaceSkip,       /* SF_SKIP */
	(rb_surfaceFunc_t)RB_SurfacePolychain,  /* SF_POLY */
	(rb_surfaceFunc_t)RB_SurfaceEntity,     /* SF_ENTITY */
	RB_SurfaceXModelRigid,                  /* SF_XMODEL_RIGID */
	RB_SurfaceXModelRigidSSE,               /* SF_XMODEL_RIGID_SSE */
	RB_SurfaceXModelRigidARB,               /* SF_XMODEL_RIGID_ARB */
	RB_SurfaceXModelRigidATI,               /* SF_XMODEL_RIGID_ATI */
	RB_SurfaceXModelRigidNV,                /* SF_XMODEL_RIGID_NV */
	RB_SurfaceXModelWeight,                 /* SF_XMODEL_WEIGHT */
	RB_SurfaceXModelWeightSSE,              /* SF_XMODEL_WEIGHT_SSE */
	RB_SurfaceStaticModel,                  /* SF_STATICMODEL */
	RB_SurfaceStaticModelCached,            /* SF_STATICMODEL_CACHED_GENERIC */
	RB_SurfaceStaticModelCached,            /* SF_STATICMODEL_CACHED_ARB */
	RB_SurfaceStaticModelCached,            /* SF_STATICMODEL_CACHED_ATI */
	RB_SurfaceStaticModelCached,            /* SF_STATICMODEL_CACHED_NV */
	RB_SurfaceStaticModelT2V3_Generic,      /* SF_STATICMODEL_T2V3_GENERIC */
	RB_SurfaceStaticModelT2V3_ARB,          /* SF_STATICMODEL_T2V3_ARB */
	RB_SurfaceStaticModelATI,               /* SF_STATICMODEL_T2V3_ATI */
	RB_SurfaceStaticModelT2V3_NV,           /* SF_STATICMODEL_T2V3_NV */
	RB_SurfaceStaticModelT2N3V3_Generic,    /* SF_STATICMODEL_T2N3V3_GENERIC */
	RB_SurfaceStaticModelT2N3V3_ARB,        /* SF_STATICMODEL_T2N3V3_ARB */
	RB_SurfaceStaticModelATI,               /* SF_STATICMODEL_T2N3V3_ATI */
	RB_SurfaceStaticModelT2N3V3_NV,         /* SF_STATICMODEL_T2N3V3_NV */
	(rb_surfaceFunc_t)RB_SurfaceTriangles,  /* SF_TRIANGLES */
	(rb_surfaceFunc_t)RB_SurfaceOptimized,  /* SF_OPTIMIZED_GENERIC */
	(rb_surfaceFunc_t)RB_SurfaceOptimized,  /* SF_OPTIMIZED_ARB */
	(rb_surfaceFunc_t)RB_SurfaceOptimized,  /* SF_OPTIMIZED_ATI */
	(rb_surfaceFunc_t)RB_SurfaceOptimized   /* SF_OPTIMIZED_NV */
};
