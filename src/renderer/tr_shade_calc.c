#include <float.h>

#include "../qcommon/qcommon.h"
#include "tr_local.h"

/* -------------------------------------------------------------------------
 *  tr_shade_calc.c -- vertex deforms, colors and texture coordinates
 * ------------------------------------------------------------------------- */

int ftol_tempSpill;

float rbSpecularLightOrigin = -960.0f;   /* the specular light */
float rbSpecularLightOriginY           =  1980.0f;
float rbSpecularLightOriginZ           =    96.0f;


#define WAVEVALUE( table, base, amplitude, phase, freq ) \
	( ( base ) + table[ myftol( ( ( phase ) + tess.shaderTime * ( freq ) ) * FUNCTABLE_SIZE ) & FUNCTABLE_MASK ] * ( amplitude ) )

float *TableForFunc( int func ) {
	switch ( func ) {
		case GF_SIN:              return tr.sinTable;
		case GF_TRIANGLE:         return tr.triangleTable;
		case GF_SQUARE:           return tr.squareTable;
		case GF_SAWTOOTH:         return tr.sawToothTable;
		case GF_INVERSE_SAWTOOTH: return tr.inverseSawToothTable;
		default:                  break;
	}

	ri.Error( ERR_DROP, "\x15" "TableForFunc called with invalid function '%d' in shader '%s'\n", func, tess.shader );
	return NULL;
}

float EvalWaveForm( const waveForm_t *wf ) {
	float *table;

	table = TableForFunc( wf->func );
	return WAVEVALUE( table, wf->base, wf->amplitude, wf->phase, wf->frequency );
}

float EvalWaveFormClamped( const waveForm_t *wf ) {
	float glow;

	glow = EvalWaveForm( wf );
	if ( glow < 0 )
		return 0;
	if ( glow > 1 )
		return 1;
	return glow;
}

void RB_CalcStretchTexCoords( const waveForm_t *wf, float *st ) {
	float        p;
	texModInfo_t tmi;

	p = 1.0f / EvalWaveForm( wf );

	tmi.matrix[0][0] = p;
	tmi.matrix[1][0] = 0;
	tmi.translate[0] = 0.5f - 0.5f * p;

	tmi.matrix[0][1] = 0;
	tmi.matrix[1][1] = p;
	tmi.translate[1] = 0.5f - 0.5f * p;

	RB_CalcTransformTexCoords( &tmi, st );
}

/*
=======================
RB_CalcDeformVertexes

Push each vertex along its normal by a wave value.  With frequency 0 the wave
is constant; otherwise the phase is spread by the summed position.
=======================
*/
void RB_CalcDeformVertexes( deformStage_t *ds ) {
	int    i;
	vec3_t offset;
	float  scale;
	float *xyz    = tess.xyz;
	float *normal = tess.normal;
	float *table;

	if ( ds->deformationWave.frequency == 0 ) {
		scale = EvalWaveForm( &ds->deformationWave );

		for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount, normal += 3 ) {
			VectorScale( normal, scale, offset );

			xyz[0] += offset[0];
			xyz[1] += offset[1];
			xyz[2] += offset[2];
		}
	} else {
		table = TableForFunc( ds->deformationWave.func );

		for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount, normal += 3 ) {
			float off = ( xyz[2] + xyz[1] + xyz[0] ) * ds->deformationSpread;

			scale = WAVEVALUE( table, ds->deformationWave.base, ds->deformationWave.amplitude,
			                   ds->deformationWave.phase + off, ds->deformationWave.frequency );

			VectorScale( normal, scale, offset );

			xyz[0] += offset[0];
			xyz[1] += offset[1];
			xyz[2] += offset[2];
		}
	}
}

/*
=====================
RB_CalcFlapVertexes

Like RB_CalcDeformVertexes, but the displacement is additionally scaled by one
texcoord component (S when component==0, T when component==1).
=====================
*/
void RB_CalcFlapVertexes( int component, deformStage_t *ds ) {
	int    i;
	vec3_t offset;
	float  scale;
	float *xyz    = tess.xyz;
	float *st     = tess.texCoords[0] + component;
	float *normal = tess.normal;
	float *table;

	if ( ds->deformationWave.frequency == 0 ) {
		scale = EvalWaveForm( &ds->deformationWave );

		for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount, normal += 3, st += 2 ) {
			VectorScale( normal, scale * st[0], offset );

			xyz[0] += offset[0];
			xyz[1] += offset[1];
			xyz[2] += offset[2];
		}
	} else {
		table = TableForFunc( ds->deformationWave.func );

		for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount, normal += 3, st += 2 ) {
			float off = ( xyz[0] + xyz[2] + xyz[1] ) * ds->deformationSpread;

			scale = WAVEVALUE( table, ds->deformationWave.base, ds->deformationWave.amplitude,
			                   ds->deformationWave.phase + off, ds->deformationWave.frequency );

			VectorScale( normal, scale * st[0], offset );

			xyz[0] += offset[0];
			xyz[1] += offset[1];
			xyz[2] += offset[2];
		}
	}
}

/*
==========================
RB_CalcDeformSyncNormals

Perturb each normal by the wave derivative (table[i+1]-table[i]) scaled by the
summed position, then renormalize.
==========================
*/
void RB_CalcDeformSyncNormals( deformStage_t *ds ) {
	int    i;
	int    idx;
	float *xyz    = tess.xyz;
	float *normal = tess.normal;
	float *table;
	vec3_t perp;
	float sum, scale;

	table = TableForFunc( ds->deformationWave.func );

	for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount, normal += 3 ) {
		float off;

		sum = ( normal[2] + normal[1] ) + normal[0];
		perp[0] = 1.0f - sum * normal[0];
		perp[1] = 1.0f - sum * normal[1];
		perp[2] = 1.0f - sum * normal[2];

		off = ( xyz[2] + xyz[1] + xyz[0] ) * ds->deformationSpread;
		idx = myftol( ( ( ds->deformationWave.phase + off ) + tess.shaderTime * ( ds->deformationWave.frequency ) ) * FUNCTABLE_SIZE );
		scale = -( ( ( ( table[ ( idx + 1 ) & FUNCTABLE_MASK ] - table[ idx & FUNCTABLE_MASK ] )
		               * ds->deformationWave.amplitude ) * FUNCTABLE_SIZE ) * ds->deformationSpread );

		normal[0] += perp[0] * scale;
		normal[1] += perp[1] * scale;
		normal[2] += perp[2] * scale;
		VectorNormalizeFast( normal );
	}
	tess.stageTangentsValid   = 0;
	tess.stageBitangentsValid = 0;
}

/*
======================
RB_CalcDeformNormals

Wiggle the normals for wavy environment mapping
======================
*/
void RB_CalcDeformNormals( deformStage_t *ds ) {
	int    i;
	float scale;
	float *xyz    = tess.xyz;
	float *normal = tess.normal;

	for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount, normal += 3 ) {
		scale = 0.98f;
		scale = Com_NoiseGet4f( xyz[0] * scale, xyz[1] * scale, xyz[2] * scale,
		                        tess.shaderTime * ds->deformationWave.frequency );
		normal[0] += ds->deformationWave.amplitude * scale;

		scale = 0.98f;
		scale = Com_NoiseGet4f( 100 + xyz[0] * scale, xyz[1] * scale, xyz[2] * scale,
		                        tess.shaderTime * ds->deformationWave.frequency );
		normal[1] += ds->deformationWave.amplitude * scale;

		scale = 0.98f;
		scale = Com_NoiseGet4f( 200 + xyz[0] * scale, xyz[1] * scale, xyz[2] * scale,
		                        tess.shaderTime * ds->deformationWave.frequency );
		normal[2] += ds->deformationWave.amplitude * scale;

		VectorNormalizeFast( normal );
	}
	tess.stageTangentsValid   = 0;
	tess.stageBitangentsValid = 0;
}

/*
======================
RB_CalcBulgeVertexes

Bulge each vertex along its normal by a time-scrolled sine of its S texcoord.
======================
*/
void RB_CalcBulgeVertexes( deformStage_t *ds ) {
	int          i;
	const float *st     = tess.texCoords[0];
	float       *xyz    = tess.xyz;
	float       *normal = tess.normal;
	float        now;

	now = (float)backEnd.refdef.time * ds->bulgeSpeed * 0.001f;

	for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount, st += 2, normal += 3 ) {
		int   off;
		float scale;

		/* 162.97466 = FUNCTABLE_SIZE / ( M_PI * 2 ) */
		off = (int)( (float)( ds->bulgeWidth * st[0] + now ) * ( FUNCTABLE_SIZE / ( 2.0f * M_PI ) ) );

		scale = tr.sinTable[ off & FUNCTABLE_MASK ] * ds->bulgeHeight;

		xyz[0] += normal[0] * scale;
		xyz[1] += normal[1] * scale;
		xyz[2] += normal[2] * scale;
	}
}

/*
=====================
RB_CalcMoveVertexes

A deformation that can move an entire surface along a wave path
=====================
*/
void RB_CalcMoveVertexes( deformStage_t *ds ) {
	float *table;
	float *xyz;
	float  scale;
	float  offset[3];
	int    i;

	table = TableForFunc( ds->deformationWave.func );
	scale = WAVEVALUE( table, ds->deformationWave.base, ds->deformationWave.amplitude,
	                   ds->deformationWave.phase, ds->deformationWave.frequency );

	offset[0] = scale * ds->moveVector[0];
	offset[1] = scale * ds->moveVector[1];
	offset[2] = scale * ds->moveVector[2];

	xyz = tess.xyz;
	for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount ) {
		xyz[0] += offset[0];
		xyz[1] += offset[1];
		xyz[2] += offset[2];
	}
}

/*
=================
DeformText

Change a polygon into a bunch of text polygons
=================
*/
void DeformText( const char *text ) {
	int   i;
	float origin[3], width[3], height[3];
	int   len;
	int   ch;
	byte  color[4];
	float bottom, top;
	float mid[3];
	float *xyz;

	height[0] = 0;
	height[1] = 0;
	height[2] = -1;
	CrossProduct( tess.normal, height, width );

	/* find the midpoint of the box */
	VectorClear( mid );
	bottom = 999999;
	top = -999999;
	xyz = tess.xyz;
	for ( i = 0; i < 4; i++, xyz += tess.vertexComponentCount ) {
		VectorAdd( xyz, mid, mid );
		if ( xyz[2] < bottom )
			bottom = xyz[2];
		if ( xyz[2] > top )
			top = xyz[2];
	}
	VectorScale( mid, 0.25f, origin );

	/* determine the individual character size */
	height[0] = 0;
	height[1] = 0;
	height[2] = ( top - bottom ) * 0.5f;

	VectorScale( width, height[2] * -0.75f, width );

	/* determine the starting position */
	len = strlen( text );
	VectorMA( origin, ( len - 1 ), width, origin );

	/* clear the shader indexes */
	tess.numIndexes = 0;
	tess.numVertexes = 0;

	color[0] = color[1] = color[2] = color[3] = 255;

	/* draw each character */
	for ( i = 0; i < len; i++ ) {
		ch = text[i];
		ch &= 255;

		if ( ch != ' ' ) {
			int   row, col;
			float frow, fcol, size;

			row = ch >> 4;
			col = ch & 15;

			frow = row * 0.0625f;
			fcol = col * 0.0625f;
			size = 0.0625f;

			RB_AddQuadStampExt( origin, width, height, (int *)color, fcol, frow, fcol + size, frow + size );
		}
		VectorMA( origin, -2, width, origin );
	}
}

/*
=======================
GlobalPositionToLocal

Transform a world-space point into backEnd.or local space.
=======================
*/
void GlobalPositionToLocal( float *world, float *out ) {
	float dx = world[0] - backEnd.or.origin[0];
	float dy = world[1] - backEnd.or.origin[1];
	float dz = world[2] - backEnd.or.origin[2];

	out[0] = backEnd.or.axis[0][2] * dz + backEnd.or.axis[0][1] * dy + backEnd.or.axis[0][0] * dx;
	out[1] = backEnd.or.axis[1][2] * dz + backEnd.or.axis[1][1] * dy + backEnd.or.axis[1][0] * dx;
	out[2] = backEnd.or.axis[2][2] * dz + backEnd.or.axis[2][1] * dy + backEnd.or.axis[2][0] * dx;
}

/*
=====================
GlobalVectorToLocal

Rotate a world-space vector into backEnd.or local space (no translation).
=====================
*/
void GlobalVectorToLocal( float *in, float *out ) {
	out[0] = DotProduct( in, backEnd.or.axis[0] );
	out[1] = DotProduct( in, backEnd.or.axis[1] );
	out[2] = DotProduct( in, backEnd.or.axis[2] );
}

/*
==================
AutospriteDeform

Assuming all the triangles for this shader are independant
quads, rebuild them as forward facing sprites
==================
*/
void AutospriteDeform( void ) {
	int    i;
	int    oldVerts;
	float *xyz;
	vec3_t mid;
	float  delta[3];
	float  radius;
	vec3_t left, up;
	vec3_t leftDir, upDir;

	if ( tess.numVertexes & 3 )
		ri.Printf( PRINT_WARNING, "Autosprite shader %s had odd vertex count\n", tess.shader->name );
	if ( tess.numIndexes != ( tess.numVertexes >> 2 ) * 6 )
		ri.Printf( PRINT_WARNING, "Autosprite shader %s had odd index count\n", tess.shader->name );

	oldVerts = tess.numVertexes;
	tess.numVertexes = 0;
	tess.numIndexes = 0;

	if ( backEnd.currentEntity != &tr.worldEntity ) {
		GlobalVectorToLocal( &backEnd.viewParms.or.axis[1][0], leftDir );
		GlobalVectorToLocal( &backEnd.viewParms.or.axis[2][0], upDir );
	} else {
		VectorCopy( &backEnd.viewParms.or.axis[1][0], leftDir );
		VectorCopy( &backEnd.viewParms.or.axis[2][0], upDir );
	}

	xyz = tess.xyz;
	for ( i = 0; i < oldVerts; i += 4, xyz += 4 * tess.vertexComponentCount ) {
		/* find the midpoint */
		mid[0] = ( xyz[2 * tess.vertexComponentCount] + xyz[tess.vertexComponentCount] + xyz[0] + xyz[3 * tess.vertexComponentCount] ) * 0.25f;
		mid[1] = ( xyz[tess.vertexComponentCount + 1] + xyz[2 * tess.vertexComponentCount + 1] + xyz[3 * tess.vertexComponentCount + 1] + xyz[1] ) * 0.25f;
		mid[2] = ( xyz[tess.vertexComponentCount + 2] + xyz[2 * tess.vertexComponentCount + 2] + xyz[3 * tess.vertexComponentCount + 2] + xyz[2] ) * 0.25f;

		VectorSubtract( xyz, mid, delta );
		radius = (float)( sqrt( delta[2] * delta[2] + delta[1] * delta[1] + delta[0] * delta[0] ) ) * 0.707f;   /* / sqrt(2) */

		VectorScale( leftDir, radius, left );
		VectorScale( upDir, radius, up );

		if ( backEnd.viewParms.isMirror )
			VectorSubtract( vec3_origin, left, left );

		/* compensate for scale in the axes if necessary */
		if ( backEnd.currentEntity->e.nonNormalizedAxes ) {
			float *axis0 = backEnd.currentEntity->e.axis[0];
			float  axisLength;

			axisLength = (float)( sqrt( axis0[0] * axis0[0] + axis0[1] * axis0[1] + axis0[2] * axis0[2] ) );
			if ( !axisLength )
				axisLength = 0;
			else
				axisLength = 1.0f / axisLength;
			VectorScale( left, axisLength, left );
			VectorScale( up, axisLength, up );
		}

		RB_AddQuadStamp( up, left, (int *)tess.vertexColors[i], mid );
	}
}

/*
===================
Autosprite2Deform

Autosprite2 will pivot a rectangular quad along the center of its long axis
===================
*/
#pragma optimize( "p", on )
void Autosprite2Deform( void ) {
	int    j;
	int    indexes;
	float  forward[3];
	static const int edgeVerts[6][2] = { { 0, 1 }, { 1, 2 }, { 2, 0 }, { 3, 4 }, { 4, 5 }, { 5, 3 } };

	if ( tess.numVertexes & 3 )
		ri.Printf( PRINT_WARNING, "Autosprite2 shader %s had odd vertex count\n", tess.shader->name );
	if ( tess.numIndexes != ( tess.numVertexes >> 2 ) * 6 )
		ri.Printf( PRINT_WARNING, "Autosprite2 shader %s had odd index count\n", tess.shader->name );

	if ( backEnd.currentEntity != &tr.worldEntity ) {
		GlobalVectorToLocal( &backEnd.viewParms.or.axis[0][0], forward );
	} else {
		forward[0] = backEnd.viewParms.or.axis[0][0];
		forward[1] = backEnd.viewParms.or.axis[0][1];
		forward[2] = backEnd.viewParms.or.axis[0][2];
	}

	for ( indexes = 0; indexes < tess.numIndexes; indexes += 6 ) {
		float  lengths[2];
		float *ends[2][2];   /* [shortest, second shortest][edge endpoint] */
		float  mid[2][3];
		float  major[3], minor[3];
		float *v1, *v2;
		float  l;

		/* identify the two shortest edges */
		lengths[0] = lengths[1] = FLT_MAX;

		for ( j = 0; j < 6; j++ ) {
			float temp[3];

			v1 = &tess.xyz[tess.vertexComponentCount * tess.indexes[indexes + edgeVerts[j][0]]];
			v2 = &tess.xyz[tess.vertexComponentCount * tess.indexes[indexes + edgeVerts[j][1]]];

			VectorSubtract( v2, v1, temp );

			l = temp[2] * temp[2] + temp[1] * temp[1] + temp[0] * temp[0];
			if ( l < lengths[0] ) {
				ends[1][0] = ends[0][0];
				ends[1][1] = ends[0][1];
				lengths[1] = lengths[0];
				ends[0][0] = v1;
				ends[0][1] = v2;
				lengths[0] = l;
			} else if ( l < lengths[1] ) {
				ends[1][0] = v1;
				ends[1][1] = v2;
				lengths[1] = l;
			}
		}

		for ( j = 0; j < 2; j++ ) {
			v1 = ends[j][0];
			v2 = ends[j][1];

			mid[j][0] = 0.5f * ( v1[0] + v2[0] );
			mid[j][1] = 0.5f * ( v1[1] + v2[1] );
			mid[j][2] = 0.5f * ( v1[2] + v2[2] );
		}

		/* find the vector of the major axis */
		VectorSubtract( mid[1], mid[0], major );

		/* cross this with the view direction to get minor axis */
		CrossProduct( major, forward, minor );
		VectorNormalize( minor );

		/* re-project the points */
		l = (float)( 0.5f * sqrt( lengths[0] ) );
		VectorMA( mid[0], -l, minor, ends[0][0] );
		VectorMA( mid[0], l, minor, ends[0][1] );

		l = (float)( 0.5f * sqrt( lengths[1] ) );
		VectorMA( mid[1], l, minor, ends[1][0] );
		VectorMA( mid[1], -l, minor, ends[1][1] );
	}
}
#pragma optimize( "p", off )

/*
=======================
RB_DeformTessGeometry

Run every deform of the current shader over the tessellated geometry.
=======================
*/
void RB_DeformTessGeometry( void ) {
	deformStage_t *ds;
	int i;

	for ( i = 0; i < tess.shader->numDeforms; i++ ) {
		ds = &tess.shader->deforms[i];
		switch ( ds->deformation ) {
			case DEFORM_NONE:                                                  break;
			case DEFORM_NORMALS:           RB_CalcDeformNormals( ds );         break;
			case DEFORM_SYNC_NORMALS:      RB_CalcDeformSyncNormals( ds );     break;
			case DEFORM_WAVE:              RB_CalcDeformVertexes( ds );        break;
			case DEFORM_FLAP_S:            RB_CalcFlapVertexes( 0, ds );       break;
			case DEFORM_FLAP_T:            RB_CalcFlapVertexes( 1, ds );       break;
			case DEFORM_BULGE:             RB_CalcBulgeVertexes( ds );         break;
			case DEFORM_MOVE:              RB_CalcMoveVertexes( ds );          break;
			case DEFORM_PROJECTION_SHADOW: RB_ProjectionShadowDeform();        break;
			case DEFORM_AUTOSPRITE:        AutospriteDeform();                 break;
			case DEFORM_AUTOSPRITE2:       Autosprite2Deform();                break;
			case DEFORM_TEXT0:
			case DEFORM_TEXT1:
			case DEFORM_TEXT2:
			case DEFORM_TEXT3:
			case DEFORM_TEXT4:
			case DEFORM_TEXT5:
			case DEFORM_TEXT6:
			case DEFORM_TEXT7:
				DeformText( backEnd.refdef.text[ ds->deformation - DEFORM_TEXT0 ] );
				break;
		}
	}
}

void RB_CalcColorFromEntity( unsigned char *dstColors ) {
	int  i;
	int *pColors = ( int * ) dstColors;
	int  c;

	if ( !backEnd.currentEntity )
		return;

	c = *( int * )backEnd.currentEntity->e.shaderRGBA;

	for ( i = 0; i < tess.numVertexes; i++, pColors++ )
		*pColors = c;
}

void RB_CalcColorFromOneMinusEntity( unsigned char *dstColors ) {
	int           i;
	int          *pColors = ( int * ) dstColors;
	unsigned char invModulate[4];

	if ( !backEnd.currentEntity )
		return;

	invModulate[0] = 255 - backEnd.currentEntity->e.shaderRGBA[0];
	invModulate[1] = 255 - backEnd.currentEntity->e.shaderRGBA[1];
	invModulate[2] = 255 - backEnd.currentEntity->e.shaderRGBA[2];
	invModulate[3] = 255 - backEnd.currentEntity->e.shaderRGBA[3];
	for ( i = 0; i < tess.numVertexes; i++, pColors++ )
		*pColors = *( int * )invModulate;
}

void RB_CalcAlphaFromEntity( unsigned char *dstColors ) {
	int i;

	if ( !backEnd.currentEntity )
		return;

	dstColors += 3;

	for ( i = 0; i < tess.numVertexes; i++, dstColors += 4 )
		*dstColors = backEnd.currentEntity->e.shaderRGBA[3];
}

void RB_CalcAlphaFromOneMinusEntity( unsigned char *dstColors ) {
	int i;

	if ( !backEnd.currentEntity )
		return;

	dstColors += 3;

	for ( i = 0; i < tess.numVertexes; i++, dstColors += 4 )
		*dstColors = 0xff - backEnd.currentEntity->e.shaderRGBA[3];
}

/*
==================
RB_CalcWaveColor

Fill every vertex color with a shared grey level driven by the waveform
(noise or table-driven), scaled by identityLight and clamped to [0,1].
==================
*/
void RB_CalcWaveColor( unsigned char *dstColors, const waveForm_t *wf ) {
	int           i;
	int           v;
	float         glow;
	int          *colors = ( int * ) dstColors;
	unsigned char color[4];

	if ( wf->func == GF_NOISE )
		glow = wf->base + Com_NoiseGet4f( 0.0f, 0.0f, 0.0f, ( tess.shaderTime + wf->phase ) * wf->frequency ) * wf->amplitude;
	else
		glow = EvalWaveForm( wf ) * tr.identityLight;

	if ( glow < 0 )
		glow = 0;
	else if ( glow > 1 )
		glow = 1;

	v = myftol( 255 * glow );
	color[0] = color[1] = color[2] = v;
	color[3] = 255;
	v = *( int * )color;

	for ( i = 0; i < tess.numVertexes; i++, colors++ )
		*colors = v;
}

void RB_CalcWaveAlpha( const waveForm_t *wf, unsigned char *dstColors ) {
	int    i;
	int    v;
	float glow;

	glow = EvalWaveFormClamped( wf );
	v = (int)( 255 * glow );
	for ( i = 0; i < tess.numVertexes; i++, dstColors += 4 )
		dstColors[3] = v;
}

/*
=============================
RB_CalcEnvironmentTexCoords

Sphere-map environment coords from the reflected view vector.
=============================
*/
void RB_CalcEnvironmentTexCoords( float *st ) {
	int    i;
	float *v, *normal;
	vec3_t viewer, reflected;
	float  d;

	v = tess.xyz;
	normal = tess.normal;

	for ( i = 0; i < tess.numVertexes; i++, v += tess.vertexComponentCount, normal += 3, st += 2 ) {
		VectorSubtract( backEnd.or.viewOrigin, v, viewer );
		VectorNormalizeFast( viewer );

		d = DotProduct( normal, viewer );

		reflected[0] = normal[0] * 2 * d - viewer[0];
		reflected[1] = normal[1] * 2 * d - viewer[1];
		reflected[2] = normal[2] * 2 * d - viewer[2];

		st[0] = ( reflected[1] + 1.0f ) * 0.5f;
		st[1] = 0.5f - reflected[2] * 0.5f;
	}
}

/*
====================================
RB_CalcCubeMapEyeToVertexTexCoords

Cube-map coords along the eye-to-vertex direction (vertex - eye).
====================================
*/
void RB_CalcCubeMapEyeToVertexTexCoords( float *st ) {
	float *xyz;
	int    i;

	xyz = tess.xyz;
	for ( i = 0; i < tess.numVertexes; i++, st += 3, xyz += tess.vertexComponentCount )
		VectorSubtract( xyz, backEnd.or.viewOrigin, st );
}

/*
====================================
RB_CalcCubeMapVertexToEyeTexCoords

Cube-map coords along the vertex-to-eye direction (eye - vertex).
====================================
*/
void RB_CalcCubeMapVertexToEyeTexCoords( float *st ) {
	float *xyz;
	int    i;

	xyz = tess.xyz;
	for ( i = 0; i < tess.numVertexes; i++, st += 3, xyz += tess.vertexComponentCount )
		VectorSubtract( backEnd.or.viewOrigin, xyz, st );
}

/*
===================================
RB_CalcCubeMapReflectionTexCoords

Cube-map coords along the view vector reflected about the surface normal.
===================================
*/
void RB_CalcCubeMapReflectionTexCoords( float *st ) {
	int    i;
	float *xyz, *normal;
	vec3_t viewer, reflected;
	float  d;

	xyz = tess.xyz;
	normal = tess.normal;
	for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount, normal += 3, st += 3 ) {
		VectorSubtract( backEnd.or.viewOrigin, xyz, viewer );
		d = DotProduct( viewer, normal );
		VectorScale( normal, 2 * d, reflected );
		VectorSubtract( reflected, viewer, st );
	}
}

/*
====================================
RB_CalcCubeMapLightVectorTexCoords

Cube-map coords along the current light vector in local space.
====================================
*/
void RB_CalcCubeMapLightVectorTexCoords( float *st ) {
	dlight_t *dl = backEnd.currentDlight;
	float    *xyz;
	vec3_t    lv;
	vec3_t    local;
	int       i;

	if ( dl->position[3] != 0 )
		VectorSubtract( dl->position, backEnd.or.origin, lv );
	else
		VectorCopy( dl->position, lv );

	local[0] = backEnd.or.axis[0][2] * lv[2] + backEnd.or.axis[0][1] * lv[1] + backEnd.or.axis[0][0] * lv[0];
	local[1] = backEnd.or.axis[1][2] * lv[2] + backEnd.or.axis[1][1] * lv[1] + backEnd.or.axis[1][0] * lv[0];
	local[2] = backEnd.or.axis[2][2] * lv[2] + backEnd.or.axis[2][1] * lv[1] + backEnd.or.axis[2][0] * lv[0];

	xyz = tess.xyz;
	for ( i = 0; i < tess.numVertexes; i++, st += 3, xyz += tess.vertexComponentCount )
		VectorSubtract( local, xyz, st );
}

/*
=======================================
RB_CalcCubeMapLightHalfAngleTexCoords

Cube-map coords along the half-angle vector (normalized light + eye).
=======================================
*/
void RB_CalcCubeMapLightHalfAngleTexCoords( float *st ) {
	dlight_t *dl = backEnd.currentDlight;
	float    *xyz;
	vec3_t    lv;
	vec3_t    local;
	vec3_t    light, eye;
	int       i;

	if ( dl->position[3] != 0 )
		VectorSubtract( dl->position, backEnd.or.origin, lv );
	else
		VectorCopy( dl->position, lv );

	local[0] = backEnd.or.axis[0][2] * lv[2] + backEnd.or.axis[0][1] * lv[1] + backEnd.or.axis[0][0] * lv[0];
	local[1] = backEnd.or.axis[1][2] * lv[2] + backEnd.or.axis[1][1] * lv[1] + backEnd.or.axis[1][0] * lv[0];
	local[2] = backEnd.or.axis[2][2] * lv[2] + backEnd.or.axis[2][1] * lv[1] + backEnd.or.axis[2][0] * lv[0];

	xyz = tess.xyz;
	for ( i = 0; i < tess.numVertexes; i++, st += 3, xyz += tess.vertexComponentCount ) {
		VectorSubtract( backEnd.or.viewOrigin, xyz, eye );
		VectorNormalizeFast( eye );
		VectorSubtract( local, xyz, light );
		VectorNormalizeFast( light );
		VectorAdd( light, eye, st );
	}
}

/*
=====================================
RB_CalcCubeMapSunHalfAngleTexCoords

Cube-map coords along the half-angle vector for the (directional) sun.
=====================================
*/
void RB_CalcCubeMapSunHalfAngleTexCoords( float *st ) {
	int    i;
	float *xyz;
	vec3_t eye;

	xyz = tess.xyz;
	for ( i = 0; i < tess.numVertexes; i++, st += 3, xyz += tess.vertexComponentCount ) {
		VectorSubtract( backEnd.or.viewOrigin, xyz, eye );
		VectorNormalizeFast( eye );
		VectorAdd( tr.sunDirection, eye, st );
	}
}

/*
============================
RB_CalcCubeMapTbnTexCoords

Pass the per-vertex tangent/bitangent/normal basis through as three coords.
============================
*/
void RB_CalcCubeMapTbnTexCoords( float *out, int startIndex ) {
	int i;

	if ( !tess.stageTangentsValid || !tess.stageBitangentsValid )
		RB_CalcTangentSpace();

	for ( i = 0; i < tess.numVertexes; i++, out += 3 ) {
		out[0] = tess.stageTangents[ i * 3 + startIndex ];
		out[1] = tess.stageBitangents[ i * 3 + startIndex ];
		out[2] = tess.normal[ i * 3 + startIndex ];
	}
}

/*
====================================
RB_CalcCubeMapDot3ReflectTexCoords

Emit the tangent/bitangent/normal basis plus the eye-X delta in the 4th coord.
====================================
*/
void RB_CalcCubeMapDot3ReflectTexCoords( float *out, int startIndex ) {
	int i;

	if ( !tess.stageTangentsValid || !tess.stageBitangentsValid )
		RB_CalcTangentSpace();

	for ( i = 0; i < tess.numVertexes; i++, out += 4 ) {
		out[0] = tess.stageTangents[ i * 3 + startIndex ];
		out[1] = tess.stageBitangents[ i * 3 + startIndex ];
		out[2] = tess.normal[ i * 3 + startIndex ];
		out[3] = backEnd.viewParms.or.origin[ startIndex ] - tess.xyz[ i * 3 + startIndex ];
	}
}

void RB_CalcSwapTexCoords( float *st ) {
	int i;

	for ( i = 0; i < tess.numVertexes; i++, st += 2 ) {
		float s = st[0];
		float t = st[1];

		st[0] = t;
		st[1] = 1.0f - s;
	}
}

void RB_CalcTurbulentTexCoords( float *st, waveForm_t *wf ) {
	int    i;
	float  now;
	const float *xyz;

	now = ( wf->phase + tess.shaderTime * wf->frequency );

	xyz = tess.xyz;
	for ( i = 0; i < tess.numVertexes; i++, st += 2, xyz += tess.vertexComponentCount ) {
		float s = st[0];
		float t = st[1];

		st[0] = s + tr.sinTable[ ( (int)( ( ( xyz[0] + xyz[2] ) * 1.0 / 128 * 0.125 + now ) * FUNCTABLE_SIZE ) ) & ( FUNCTABLE_MASK ) ] * wf->amplitude;
		st[1] = t + tr.sinTable[ ( (int)( ( xyz[1] * 1.0 / 128 * 0.125 + now ) * FUNCTABLE_SIZE ) ) & ( FUNCTABLE_MASK ) ] * wf->amplitude;
	}
}

void RB_CalcScaleTexCoords( const float *scale, float *st ) {
	int i;

	for ( i = 0; i < tess.numVertexes; i++, st += 2 ) {
		st[0] = scale[0] * st[0];
		st[1] = scale[1] * st[1];
	}
}

void RB_CalcScrollTexCoords( const float *scrollSpeed, float *st ) {
	int   i;
	float timeScale = tess.shaderTime;
	float adjustedScrollS, adjustedScrollT;

	adjustedScrollS = scrollSpeed[0] * timeScale;
	adjustedScrollT = scrollSpeed[1] * timeScale;

	adjustedScrollS = adjustedScrollS - (float)floor( adjustedScrollS );
	adjustedScrollT = adjustedScrollT - (float)floor( adjustedScrollT );

	for ( i = 0; i < tess.numVertexes; i++, st += 2 ) {
		st[0] += adjustedScrollS;
		st[1] += adjustedScrollT;
	}
}

void RB_CalcTransformTexCoords( texModInfo_t *tmi, float *st ) {
	int   i;
	float s, t;

	for ( i = 0; i < tess.numVertexes; i++, st += 2 ) {
		s = st[0];
		t = st[1];
		st[0] = t * tmi->matrix[1][0] + s * tmi->matrix[0][0] + tmi->translate[0];
		st[1] = t * tmi->matrix[1][1] + s * tmi->matrix[0][1] + tmi->translate[1];
	}
}

void RB_CalcRotateTexCoords( float degsPerSecond, float *st ) {
	float        timeScale = tess.shaderTime;
	float        degs;
	int          index;
	float        sinValue, cosValue;
	texModInfo_t tmi;

	degs = -degsPerSecond * timeScale;
	index = (int)( degs * ( FUNCTABLE_SIZE / 360.0f ) );

	sinValue = tr.sinTable[ index & FUNCTABLE_MASK ];
	cosValue = tr.sinTable[ ( index + FUNCTABLE_SIZE / 4 ) & FUNCTABLE_MASK ];

	tmi.matrix[0][0] = cosValue;
	tmi.matrix[1][0] = -sinValue;
	tmi.translate[0] = 0.5f - 0.5f * cosValue + 0.5f * sinValue;

	tmi.matrix[0][1] = sinValue;
	tmi.matrix[1][1] = cosValue;
	tmi.translate[1] = 0.5f - 0.5f * sinValue - 0.5f * cosValue;

	RB_CalcTransformTexCoords( &tmi, st );
}

/*
===============================
RB_CalcCubeMapNegateTexCoords

Negate every component of the 3-float cube-map coords in place.
===============================
*/
void RB_CalcCubeMapNegateTexCoords( float *st ) {
	int count = 3 * tess.numVertexes;

	if ( count > 0 ) {
		do {
			*st = -*st;
			++st;
			--count;
		} while ( count );
	}
}

/*
=================
GetSTVectors

S-tangent of a triangle: the vertex positions weighted by their T deltas.
=================
*/
void GetSTVectors( int i0, int i1, int i2, float *tangent, float *bitangent ) {
	float d0, d1, d2;
	int    b0, b1, b2;

	d0 = tess.texCoords[0][2 * i1 + 1] - tess.texCoords[0][2 * i2 + 1];
	d1 = tess.texCoords[0][2 * i2 + 1] - tess.texCoords[0][2 * i0 + 1];
	d2 = tess.texCoords[0][2 * i0 + 1] - tess.texCoords[0][2 * i1 + 1];
	b0 = i0 * tess.vertexComponentCount;
	b1 = i1 * tess.vertexComponentCount;
	b2 = i2 * tess.vertexComponentCount;

	tangent[0] = d0 * tess.xyz[b0]     + d1 * tess.xyz[b1]     + d2 * tess.xyz[b2];
	tangent[1] = d0 * tess.xyz[b0 + 1] + d1 * tess.xyz[b1 + 1] + d2 * tess.xyz[b2 + 1];
	tangent[2] = d0 * tess.xyz[b0 + 2] + d1 * tess.xyz[b1 + 2] + d2 * tess.xyz[b2 + 2];
	VectorNormalizeFast( tangent );
}

/*
=====================
RB_CalcTangentSpace

Accumulate a per-vertex tangent frame from the triangles, normalize the
tangents shared by more than one triangle, then set the bitangent to
normal x tangent.
=====================
*/
void RB_CalcTangentSpace( void ) {
	vec3_t tangent;
	int    counts[8192];
	int    i;
	int    i0, i1, i2;

	memset( tess.stageTangents, 0, tess.numVertexes * sizeof( vec3_t ) );
	memset( tess.stageBitangents, 0, tess.numVertexes * sizeof( vec3_t ) );
	memset( counts, 0, tess.numVertexes * sizeof( counts[0] ) );

	for ( i = 0; i < tess.numIndexes; i += 3 ) {
		i0 = tess.indexes[i];
		i1 = tess.indexes[i + 1];
		i2 = tess.indexes[i + 2];
		GetSTVectors( i0, i1, i2, tangent, tangent );
		counts[i0]++;
		counts[i1]++;
		counts[i2]++;
		tess.stageTangents[3 * i0 + 0] += tangent[0];
		tess.stageTangents[3 * i0 + 1] += tangent[1];
		tess.stageTangents[3 * i0 + 2] += tangent[2];
		tess.stageTangents[3 * i1 + 0] += tangent[0];
		tess.stageTangents[3 * i1 + 1] += tangent[1];
		tess.stageTangents[3 * i1 + 2] += tangent[2];
		tess.stageTangents[3 * i2 + 0] += tangent[0];
		tess.stageTangents[3 * i2 + 1] += tangent[1];
		tess.stageTangents[3 * i2 + 2] += tangent[2];
	}

	for ( i = 0; i < tess.numVertexes; i++ ) {
		if ( counts[i] > 1 )
			VectorNormalize( &tess.stageTangents[3 * i] );
		CrossProduct( &tess.normal[3 * i], &tess.stageTangents[3 * i], &tess.stageBitangents[3 * i] );
		VectorNormalize( &tess.stageBitangents[3 * i] );
	}
	tess.stageTangentsValid   = 1;
	tess.stageBitangentsValid = 1;
}

/*
=====================================
RB_CalcCubeMapBumpmapFrameTexCoords

Rotate each source coord vector into the per-vertex tangent frame.
=====================================
*/
void RB_CalcCubeMapBumpmapFrameTexCoords( float *st ) {
	vec3_t v;
	int    i;

	if ( !tess.stageTangentsValid || !tess.stageBitangentsValid )
		RB_CalcTangentSpace();

	for ( i = 0; i < tess.numVertexes; i++, st += 3 ) {
		VectorCopy( st, v );
		st[0] = DotProduct( v, &tess.stageTangents[3 * i] );
		st[1] = DotProduct( v, &tess.stageBitangents[3 * i] );
		st[2] = DotProduct( v, &tess.normal[3 * i] );
	}
}

/*
=================
myftol

Rounds to nearest, unlike an (int) cast.
=================
*/
int myftol( float value ) {
	__asm fld   value
	__asm fistp ftol_tempSpill
	__asm mov   eax, ftol_tempSpill
}

/*
======================
RB_CalcSpecularAlpha

Calculates specular coefficient and places it in the alpha channel
======================
*/
void RB_CalcSpecularAlpha( unsigned char *alphas ) {
	int    i;
	float *v, *normal;
	vec3_t viewer, reflected;
	float  l, d;
	int    b;
	vec3_t lightDir;
	int    numVertexes;

	v = tess.xyz;
	normal = tess.normal;

	alphas += 3;

	numVertexes = tess.numVertexes;
	for ( i = 0; i < numVertexes; i++, v += tess.vertexComponentCount, normal += 3, alphas += 4 ) {
		float ilength;

		lightDir[0] = rbSpecularLightOrigin - v[0];
		lightDir[1] = rbSpecularLightOriginY - v[1];
		lightDir[2] = rbSpecularLightOriginZ - v[2];
		VectorNormalizeFast( lightDir );

		d = DotProduct( normal, lightDir );

		reflected[0] = normal[0] * 2 * d - lightDir[0];
		reflected[1] = normal[1] * 2 * d - lightDir[1];
		reflected[2] = normal[2] * 2 * d - lightDir[2];

		VectorSubtract( backEnd.or.viewOrigin, v, viewer );
		ilength = __fsqrt( DotProduct( viewer, viewer ) );
		l = DotProduct( reflected, viewer );
		l *= ilength;

		if ( l < 0 ) {
			b = 0;
		} else {
			l = l * l;
			l = l * l;
			b = l * 255;
			if ( b > 255 )
				b = 255;
		}

		*alphas = b;
	}
}

/*
=====================
RB_CalcDiffuseColor

The basic vertex lighting calc
=====================
*/
void RB_CalcDiffuseColor( unsigned char *colors ) {
	int    i, j;
	float *normal;
	float  incoming;
	trRefEntity_t *ent;
	int    ambientLightInt;
	vec3_t ambientLight;
	vec3_t lightDir;
	vec3_t directedLight;
	int    numVertexes;

	ent = backEnd.currentEntity;
	ambientLightInt = ent->ambientLightInt;
	VectorCopy( ent->ambientLight, ambientLight );
	VectorCopy( ent->directedLight, directedLight );
	VectorCopy( ent->lightDir, lightDir );

	normal = tess.normal;

	numVertexes = tess.numVertexes;
	for ( i = 0; i < numVertexes; i++, normal += 3 ) {
		incoming = lightDir[2] * normal[2] + lightDir[0] * normal[0] + lightDir[1] * normal[1];
		if ( incoming <= 0 ) {
			*(int *)&colors[i * 4] = ambientLightInt;
			continue;
		}
		j = myftol( ambientLight[0] + incoming * directedLight[0] );
		if ( j > 255 )
			j = 255;
		colors[i * 4 + 0] = j;

		j = myftol( ambientLight[1] + incoming * directedLight[1] );
		if ( j > 255 )
			j = 255;
		colors[i * 4 + 1] = j;

		j = myftol( ambientLight[2] + incoming * directedLight[2] );
		if ( j > 255 )
			j = 255;
		colors[i * 4 + 2] = j;

		colors[i * 4 + 3] = 255;
	}
}
