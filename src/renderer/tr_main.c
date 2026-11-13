#include "../qcommon/qcommon.h"
#include "tr_local.h"

int glfogNum;
refimport_t ri;
glfog_t glfogsettings[9];
trGlobals_t tr;

/* slots 0-4 of glfogsettings are the named fogs, these are for the transition
 * from one to another */
#define FOG_CURRENT                5
#define FOG_LAST                   6
#define FOG_TARGET                 7


extern float         g_testLodDist;
extern unsigned char g_bUseTestLods;
extern float         g_testLods[15];

void R_LocalPointToWorld( const float *local, float *world );

/*
=================
R_Fog

Set the GL fog state for a fog.  r_zfar, when set, overrides the fog's own far
distance.
=================
*/
void R_Fog( glfog_t *fog ) {
	float fogEnd;

	if ( !r_fog->integer ) {
		R_FogOff();
		return;
	}
	if ( !fog->registered ) {
		R_FogOff();
		return;
	}

	if ( fog->density == 0.0f )
		fog->density = 1.0f;
	if ( !fog->hint )
		fog->hint = GL_DONT_CARE;
	if ( !fog->mode )
		fog->mode = GL_LINEAR;

	R_FogOn();

	if ( fog->mode != glState.fogMode ) {
		qglFogi( GL_FOG_MODE, fog->mode );
		glState.fogMode = fog->mode;
	}

	glState.fogColor[0] = fog->color[0];
	glState.fogColor[1]      = fog->color[1];
	glState.fogColor[2]      = fog->color[2];
	glState.fogColor[3]    = fog->color[3];
	R_SetFogColor();

	if ( fog->density != glState.fogDensity ) {
		qglFogf( GL_FOG_DENSITY, fog->density );
		glState.fogDensity = fog->density;
	}
	if ( glState.fogHint != fog->hint ) {
		qglHint( GL_FOG_HINT, fog->hint );
		glState.fogHint = fog->hint;
	}
	if ( glState.fogStart != fog->start ) {
		qglFogf( GL_FOG_START, fog->start );
		glState.fogStart = fog->start;
	}

	fogEnd = ( r_zfar->value != 0.0f ) ? r_zfar->value : fog->end;
	if ( fogEnd != glState.fogEnd ) {
		qglFogf( GL_FOG_END, fogEnd );
		glState.fogEnd = fogEnd;
	}
}


void R_FogOff( void ) {
	if ( ( glState.glStateBits & GLS_FOG ) == 0 )
		return;
	qglDisable( GL_FOG );
	glState.glStateBits &= ~GLS_FOG;
}


void R_FogOn( void ) {
	int registered;

	if ( backEnd.projection2D || (glState.glStateBits & GLS_FOG) != 0 )
		return;
	if ( !r_fog->integer )
		return;

	registered = glfogsettings[2].registered;
	if ( (backEnd.refdef.rdflags & RDF_SKYBOXPORTAL) == 0 )
		registered = glfogNum;

	if ( registered ) {
		qglEnable( GL_FOG );
		glState.glStateBits |= GLS_FOG;
	}
}


void R_SetFogColor( void ) {
	float fogColor[4];

	if ( !glfogNum )
		return;

	if ( (glState.glStateBits & GLS_DSTBLEND_BITS) == GLS_DSTBLEND_ONE ) {
		VectorClear( fogColor );
	} else {
		VectorScale( glState.fogColor, tr.identityLight, fogColor );
	}
	fogColor[3] = glState.fogColor[3];
	qglFogfv( GL_FOG_COLOR, fogColor );
}

/*
=================
R_SetFog

Register fog fogvar, or (FOG_CMD_SWITCHFOG) start a transition to fog var1
over var2 ms.
=================
*/
void R_SetFog( int fogvar, int var1, int var2, float r, float g, float b, float density ) {
	if ( fogvar != 8 ) {
		if ( var1 || var2 ) {
				glfogsettings[fogvar].color[0] = r;
				glfogsettings[fogvar].color[1] = g;
				glfogsettings[fogvar].color[2] = b;
				glfogsettings[fogvar].color[3] = 1.0f;
				glfogsettings[fogvar].start = (float)var1;
				glfogsettings[fogvar].end   = (float)var2;
				glfogsettings[fogvar].clearscreen = 0;
				glfogsettings[fogvar].drawsky     = 1;
				if ( density >= 1.0f ) {
					glfogsettings[fogvar].mode = GL_LINEAR;
					glfogsettings[fogvar].density = 1.0f;
				} else {
					glfogsettings[fogvar].mode = GL_EXP;
					glfogsettings[fogvar].density = density;
				}
				glfogsettings[fogvar].registered = 1;
				glfogsettings[fogvar].hint = GL_DONT_CARE;
		} else {
			glfogsettings[fogvar].registered = 0;
		}
	} else {
		if ( var1 == 3 ) {
			if ( glfogsettings[FOG_CURRENT].registered )
				glfogsettings[FOG_LAST] = glfogsettings[FOG_CURRENT];
			memset( &glfogsettings[3], 0, sizeof( glfog_t ) );
			memset( &glfogsettings[FOG_TARGET], 0, sizeof( glfog_t ) );
			glfogNum = 0;
		} else if ( glfogsettings[var1].registered == 1 ) {
			glfogNum = var1;


			if ( glfogsettings[FOG_CURRENT].registered )
				glfogsettings[FOG_LAST] = glfogsettings[FOG_CURRENT];
			else
				glfogsettings[FOG_LAST] = glfogsettings[var1];
			glfogsettings[FOG_TARGET] = glfogsettings[var1];

			if ( !var2 ) {
				glfogsettings[FOG_TARGET].dirty = 1;
				glfogsettings[FOG_CURRENT].dirty = 1;
				glfogsettings[FOG_TARGET].startTime = 0;
				glfogsettings[FOG_TARGET].finishTime = 0;
			} else {
				glfogsettings[FOG_TARGET].startTime = tr.refdef.time;
				glfogsettings[FOG_TARGET].finishTime = var2 + tr.refdef.time;
			}
		}
	}
}

int RE_SaveFogState( unsigned int *dst, unsigned int size ) {
	if ( size < 0x244 )
		ri.Error( ERR_DROP, "couldn't save fog settings (%i bytes available, %i bytes needed)\n", size, 580 );
	memcpy( dst, glfogsettings, sizeof( glfogsettings ) );
	dst[144] = glfogNum;
	return 580;
}

int RE_RestoreFogState( unsigned int *src, unsigned int size ) {
	if ( size < 0x244 )
		ri.Error( ERR_DROP, "couldn't restore fog settings (savegame is probably corrupt or an old version)\n" );
	memcpy( glfogsettings, src, sizeof( glfogsettings ) );
	glfogNum = src[144];
	return 580;
}

/*
==================
R_UpdateOverTime

Move current toward target, rate-limited by the fade-in / fade-out
time, clamping so it never overshoots.
==================
*/
double R_UpdateOverTime( float current, float target, int fadeInTime, int fadeOutTime, int elapsed ) {
	if ( current < target ) {
		if ( fadeInTime <= 0 )
			return target;
		current = (double)elapsed / (double)fadeInTime + current;
		if ( current > target )
			return target;
	} else if ( current > target ) {
		if ( fadeOutTime <= 0 )
			return target;
		current = current - (float)elapsed / (float)fadeOutTime;
		if ( current < target )
			return target;
	}
	return current;
}

/*
=================
R_CullLocalBox

Returns CULL_IN, CULL_CLIP, or CULL_OUT
=================
*/
int R_CullLocalBox( vec3_t *bounds ) {
	int       i, j;
	vec3_t    transformed[8];
	vec3_t    v;
	float     dists[8];
	cplane_t *frust;
	int       anyBack, front, back;

	if ( r_nocull->integer )
		return CULL_CLIP;

	/* transform the 8 corners into world space */
	for ( i = 0; i < 8; ++i ) {
		v[0] = bounds[i & 1][0];
		v[1] = bounds[(i >> 1) & 1][1];
		v[2] = bounds[(i >> 2) & 1][2];

		VectorCopy( tr.or.origin, transformed[i] );
		VectorMA( transformed[i], v[0], tr.or.axis[0], transformed[i] );
		VectorMA( transformed[i], v[1], tr.or.axis[1], transformed[i] );
		VectorMA( transformed[i], v[2], tr.or.axis[2], transformed[i] );
	}

	/* test against the frustum planes */
	anyBack = 0;
	for ( i = 0; i < TR_FRUSTUM_PLANES; ++i ) {
		frust = &tr.viewParms.frustum[i];
		front = back = 0;
		for ( j = 0; j < 8; ++j ) {
			dists[j] = DotProduct( transformed[j], frust->normal );
			if ( dists[j] > frust->dist ) {
				front = 1;
				if ( back )
					break;
			} else {
				back = 1;
			}
		}
		if ( !front )
			return CULL_OUT;
		anyBack |= back;
	}

	if ( !anyBack )
		return CULL_IN;
	return CULL_CLIP;
}


int R_CullLocalPointAndRadius( const float *pt, float radius ) {
	vec3_t world;

	R_LocalPointToWorld( pt, world );
	return R_CullPointAndRadius( world, radius );
}

int R_CullPointAndRadius( const float *pt, float radius ) {
	int       i;
	cplane_t *frust;
	float     dist;
	int       mightBeClipped;

	mightBeClipped = 0;
	if ( r_nocull->integer )
		return CULL_CLIP;

	for ( i = 0; i < TR_FRUSTUM_PLANES; ++i ) {
		frust = &tr.viewParms.frustum[i];
		dist = DotProduct( pt, frust->normal ) - frust->dist;
		if ( dist < -radius )
			return CULL_OUT;
		if ( dist <= radius )
			mightBeClipped = 1;
	}

	return mightBeClipped ? CULL_CLIP : CULL_IN;
}


void R_LocalNormalToWorld( const float *local, float *world ) {
	world[0] = tr.or.axis[0][0] * local[0] + tr.or.axis[1][0] * local[1] + tr.or.axis[2][0] * local[2];
	world[1] = tr.or.axis[0][1] * local[0] + tr.or.axis[1][1] * local[1] + tr.or.axis[2][1] * local[2];
	world[2] = tr.or.axis[0][2] * local[0] + tr.or.axis[1][2] * local[1] + tr.or.axis[2][2] * local[2];
}

void R_LocalPointToWorld( const float *local, float *world ) {
	world[0] = tr.or.axis[0][0] * local[0] + tr.or.axis[1][0] * local[1] + tr.or.axis[2][0] * local[2] + tr.or.origin[0];
	world[1] = tr.or.axis[0][1] * local[0] + tr.or.axis[1][1] * local[1] + tr.or.axis[2][1] * local[2] + tr.or.origin[1];
	world[2] = tr.or.axis[0][2] * local[0] + tr.or.axis[1][2] * local[1] + tr.or.axis[2][2] * local[2] + tr.or.origin[2];
}

void R_WorldToLocal( const float *world, float *local ) {
	local[0] = tr.or.axis[0][0] * world[0] + tr.or.axis[0][1] * world[1] + tr.or.axis[0][2] * world[2];
	local[1] = tr.or.axis[1][0] * world[0] + tr.or.axis[1][1] * world[1] + tr.or.axis[1][2] * world[2];
	local[2] = tr.or.axis[2][0] * world[0] + tr.or.axis[2][1] * world[1] + tr.or.axis[2][2] * world[2];
}

/*
========================
R_TransformModelToClip

eye = modelMatrix * src ; dst = projectionMatrix * eye.
========================
*/
void R_TransformModelToClip(
		const float *src,
		const float *modelMatrix,
		const float *projectionMatrix,
		float       *eye,
		float       *dst ) {
	int i;

	for ( i = 0; i < 4; i++ ) {
		eye[i] =
			src[0] * modelMatrix[i + 0 * 4] +
			src[1] * modelMatrix[i + 1 * 4] +
			src[2] * modelMatrix[i + 2 * 4] +
			1 * modelMatrix[i + 3 * 4];
	}

	for ( i = 0; i < 4; i++ ) {
		dst[i] =
			eye[0] * projectionMatrix[i + 0 * 4] +
			eye[1] * projectionMatrix[i + 1 * 4] +
			eye[2] * projectionMatrix[i + 2 * 4] +
			eye[3] * projectionMatrix[i + 3 * 4];
	}
}

/*
==================================
R_TransformHomogenousModelToClip

As R_TransformModelToClip, but src is a homogeneous vec4.
==================================
*/
void R_TransformHomogenousModelToClip(
		const float *src,
		const float *modelMatrix,
		const float *projectionMatrix,
		float       *eye,
		float       *dst ) {
	int i;

	for ( i = 0; i < 4; i++ )
		eye[i] = src[0] * modelMatrix[i + 0 * 4] + src[1] * modelMatrix[i + 1 * 4] + src[2] * modelMatrix[i + 2 * 4] + src[3] * modelMatrix[i + 3 * 4];
	for ( i = 0; i < 4; i++ )
		dst[i] = eye[0] * projectionMatrix[i + 0 * 4] + eye[1] * projectionMatrix[i + 1 * 4] + eye[2] * projectionMatrix[i + 2 * 4] + eye[3] * projectionMatrix[i + 3 * 4];
}

void R_TransformClipToWindow( const float *clip, viewParms_t *view, float *normalized, float *window ) {
	normalized[0] = clip[0] / clip[3];
	normalized[1] = clip[1] / clip[3];
	normalized[2] = ( clip[2] + clip[3] ) / ( clip[3] + clip[3] );

	window[0] = ( normalized[0] + 1.0f ) * view->viewportWidth * 0.5f;
	window[1] = view->viewportHeight * ( normalized[1] + 1.0f ) * 0.5f;
	window[2] = normalized[2];

	window[0] = floor( window[0] + 0.5f );
	window[1] = floor( window[1] + 0.5f );
}

/*
=================
myGlMultMatrix

out = a * b, row-major 4x4.
=================
*/
void myGlMultMatrix( const float *a, const float *b, float *out ) {
	int i, j;

	for ( i = 0; i < 4; ++i ) {
		for ( j = 0; j < 4; ++j ) {
			out[i * 4 + j] = a[i * 4 + 0] * b[0 * 4 + j]
			               + a[i * 4 + 1] * b[1 * 4 + j]
			               + a[i * 4 + 2] * b[2 * 4 + j]
			               + a[i * 4 + 3] * b[3 * 4 + j];
		}
	}
}


/*
========================
R_RotateForModelEntity

Build the model orientation for a model-space entity and set the GL
normal-rescale mode from its axis scaling.
========================
*/
void R_RotateForModelEntity( trRefEntity_t *ent, viewParms_t *viewParms, orientationr_t *entOr ) {
	float  glMatrix[16];
	vec3_t delta;
	vec3_t axisLength;
	float  len;
	int    i;

	VectorCopy( ent->e.origin, entOr->origin );
	entOr->axis[0][0] = ent->e.axis[0][0];
	entOr->axis[0][1] = ent->e.axis[0][1];
	entOr->axis[0][2] = ent->e.axis[0][2];
	entOr->axis[1][0] = ent->e.axis[1][0];
	entOr->axis[1][1] = ent->e.axis[1][1];
	entOr->axis[1][2] = ent->e.axis[1][2];
	entOr->axis[2][0] = ent->e.axis[2][0];
	entOr->axis[2][1] = ent->e.axis[2][1];
	entOr->axis[2][2] = ent->e.axis[2][2];

	glMatrix[0]  = entOr->axis[0][0];
	glMatrix[4]  = entOr->axis[1][0];
	glMatrix[8]  = entOr->axis[2][0];
	glMatrix[12] = entOr->origin[0];

	glMatrix[1]  = entOr->axis[0][1];
	glMatrix[5]  = entOr->axis[1][1];
	glMatrix[9]  = entOr->axis[2][1];
	glMatrix[13] = entOr->origin[1];

	glMatrix[2]  = entOr->axis[0][2];
	glMatrix[6]  = entOr->axis[1][2];
	glMatrix[10] = entOr->axis[2][2];
	glMatrix[14] = entOr->origin[2];

	glMatrix[3]  = 0.0f;
	glMatrix[7]  = 0.0f;
	glMatrix[11] = 0.0f;
	glMatrix[15] = 1.0f;

	myGlMultMatrix( glMatrix, viewParms->world.modelMatrix, entOr->modelMatrix );

	/* viewOrigin = camera origin expressed in the entity's local frame */
	VectorSubtract( viewParms->or.origin, entOr->origin, delta );
	entOr->viewOrigin[0] = DotProduct( delta, entOr->axis[0] );
	entOr->viewOrigin[1] = DotProduct( delta, entOr->axis[1] );
	entOr->viewOrigin[2] = DotProduct( delta, entOr->axis[2] );

	ent->normalizationTarget = 0;
	if ( ent->e.nonNormalizedAxes ) {
		for ( i = 0; i < 3; ++i ) {
			len = (float)sqrt( DotProduct( ent->e.axis[i], ent->e.axis[i] ) );
			axisLength[i] = len;
			if ( axisLength[i] != 0.0f )
				entOr->viewOrigin[i] = entOr->viewOrigin[i] / axisLength[i];
		}

		ent->normalizationTarget = GL_NORMALIZE;

		if ( glConfig.rescaleNormal
			&& CM_Q_fabs( axisLength[2] - axisLength[0] ) < 0.001f
			&& CM_Q_fabs( axisLength[2] - axisLength[1] ) < 0.001f ) {
			ent->normalizationTarget = GL_RESCALE_NORMAL_EXT;
		}
	}
}

void R_RotateForEntity( trRefEntity_t *ent, viewParms_t *viewParms, orientationr_t *entOr ) {
	if ( ent->e.reType == RT_DOBJ || ent->e.reType == RT_STATICMODEL || ent->e.reType == RT_MODEL )
		R_RotateForModelEntity( ent, viewParms, entOr );
	else
		*entOr = viewParms->world;
}

/*
===================
R_RotateForViewer

Sets up the modelview matrix for a given viewParm
===================
*/
void R_RotateForViewer( void ) {
	float  viewerMatrix[16];
	vec3_t origin;

	memset( &tr.or, 0, sizeof( orientationr_t ) );
	tr.or.axis[0][0] = 1.0f;
	tr.or.axis[1][1] = 1.0f;
	tr.or.axis[2][2] = 1.0f;
	VectorCopy( tr.viewParms.or.origin, tr.or.viewOrigin );

	VectorCopy( tr.viewParms.or.origin, origin );

	viewerMatrix[0]  = tr.viewParms.or.axis[0][0];
	viewerMatrix[4]  = tr.viewParms.or.axis[0][1];
	viewerMatrix[8]  = tr.viewParms.or.axis[0][2];
	viewerMatrix[12] = -origin[0] * viewerMatrix[0] + -origin[1] * viewerMatrix[4] + -origin[2] * viewerMatrix[8];

	viewerMatrix[1]  = tr.viewParms.or.axis[1][0];
	viewerMatrix[5]  = tr.viewParms.or.axis[1][1];
	viewerMatrix[9]  = tr.viewParms.or.axis[1][2];
	viewerMatrix[13] = -origin[0] * viewerMatrix[1] + -origin[1] * viewerMatrix[5] + -origin[2] * viewerMatrix[9];

	viewerMatrix[2]  = tr.viewParms.or.axis[2][0];
	viewerMatrix[6]  = tr.viewParms.or.axis[2][1];
	viewerMatrix[10] = tr.viewParms.or.axis[2][2];
	viewerMatrix[14] = -origin[0] * viewerMatrix[2] + -origin[1] * viewerMatrix[6] + -origin[2] * viewerMatrix[10];

	viewerMatrix[3]  = 0.0f;
	viewerMatrix[7]  = 0.0f;
	viewerMatrix[11] = 0.0f;
	viewerMatrix[15] = 1.0f;

	myGlMultMatrix( viewerMatrix, s_flipMatrix, tr.or.modelMatrix );

	tr.viewParms.world = tr.or;
}

/*
=================
R_SetFrameFog

Advance any active fog transition for this frame and, for a far-clip fog,
pull the view's zFar in to the fog end.
=================
*/
void R_SetFrameFog( void ) {
	float    lerpPos;
	int      fadeTime;

	if ( r_speeds->integer == 5 ) {
		if ( !glfogsettings[FOG_TARGET].registered ) {
			ri.Printf( PRINT_ALL, "no fog - calc zFar: %0.1f\n", tr.viewParms.zFar );
			return;
		}
	}

	if ( glfogsettings[FOG_TARGET].finishTime && glfogsettings[FOG_TARGET].finishTime >= tr.refdef.time ) {
		/* still fading; a fog mode change snaps instead of blending */
		if ( glfogsettings[FOG_LAST].mode == GL_EXP && glfogsettings[FOG_TARGET].mode == GL_LINEAR ) {
			glfogsettings[FOG_CURRENT] = glfogsettings[FOG_TARGET];
			glfogsettings[FOG_TARGET].finishTime = 0;
		} else if ( glfogsettings[FOG_LAST].mode == GL_LINEAR && glfogsettings[FOG_TARGET].mode == GL_EXP ) {
			glfogsettings[FOG_CURRENT] = glfogsettings[FOG_TARGET];
			glfogsettings[FOG_TARGET].finishTime = 0;
		} else {
			fadeTime = glfogsettings[FOG_TARGET].finishTime - glfogsettings[FOG_TARGET].startTime;
			if ( fadeTime <= 0 )
				fadeTime = 1;
			lerpPos = (float)( tr.refdef.time - glfogsettings[FOG_TARGET].startTime ) / (float)fadeTime;
			if ( lerpPos > 1.0f )
				lerpPos = 1.0f;

			glfogsettings[FOG_CURRENT].mode = glfogsettings[FOG_TARGET].mode;
			glfogsettings[FOG_CURRENT].registered = 1;
			glfogsettings[FOG_CURRENT].start    = ( glfogsettings[FOG_TARGET].start    - glfogsettings[FOG_LAST].start )    * lerpPos + glfogsettings[FOG_LAST].start;
			glfogsettings[FOG_CURRENT].end      = ( glfogsettings[FOG_TARGET].end      - glfogsettings[FOG_LAST].end )      * lerpPos + glfogsettings[FOG_LAST].end;
			glfogsettings[FOG_CURRENT].density  = ( glfogsettings[FOG_TARGET].density  - glfogsettings[FOG_LAST].density )  * lerpPos + glfogsettings[FOG_LAST].density;
			glfogsettings[FOG_CURRENT].color[0] = ( glfogsettings[FOG_TARGET].color[0] - glfogsettings[FOG_LAST].color[0] ) * lerpPos + glfogsettings[FOG_LAST].color[0];
			glfogsettings[FOG_CURRENT].color[1] = ( glfogsettings[FOG_TARGET].color[1] - glfogsettings[FOG_LAST].color[1] ) * lerpPos + glfogsettings[FOG_LAST].color[1];
			glfogsettings[FOG_CURRENT].color[2] = ( glfogsettings[FOG_TARGET].color[2] - glfogsettings[FOG_LAST].color[2] ) * lerpPos + glfogsettings[FOG_LAST].color[2];

			glfogsettings[FOG_CURRENT].clearscreen = ( glfogsettings[FOG_TARGET].clearscreen || glfogsettings[FOG_LAST].clearscreen );
		}
		glfogsettings[FOG_CURRENT].dirty = 1;
	} else {
		/* transition finished (or none) -- current becomes the target */
		glfogsettings[FOG_CURRENT] = glfogsettings[FOG_TARGET];
		glfogsettings[FOG_CURRENT].dirty = 0;
	}

	if ( glfogsettings[FOG_CURRENT].mode == GL_LINEAR && glfogsettings[FOG_CURRENT].end < tr.viewParms.zFar )
		tr.viewParms.zFar = glfogsettings[FOG_CURRENT].end;

	if ( r_speeds->integer == 5 ) {
		if ( glfogsettings[FOG_CURRENT].mode == GL_LINEAR )
			ri.Printf( PRINT_ALL, "farclip fog - den: %0.1f  calc zFar: %0.1f  fog zfar: %0.1f\n", glfogsettings[FOG_CURRENT].density, tr.viewParms.zFar, glfogsettings[FOG_CURRENT].end );
		else
			ri.Printf( PRINT_ALL, "density fog - den: %0.6f  calc zFar: %0.1f  fog zFar: %0.1f\n", glfogsettings[FOG_CURRENT].density, tr.viewParms.zFar, glfogsettings[FOG_CURRENT].end );
	}
}


void SetFarClip( void ) {
	if ( (tr.refdef.rdflags & RDF_NOWORLDMODEL) != 0 ) {
		tr.viewParms.zFar = 2048.0f;
	} else if ( r_zfar->value != 0.0f ) {
		tr.viewParms.zFar = r_zfar->value;
		R_SetFrameFog();
		if ( r_speeds->integer == 5 )
			ri.Printf( PRINT_ALL, "r_zfar value forcing farclip at: %f\n", tr.viewParms.zFar );
	} else {
		tr.viewParms.zFar = 524288.0f;
		R_SetFrameFog();
	}
}


/*
===================
R_SetupProjection

Infinite far-plane projection: zFar never enters the matrix.
depthHackProjectionMatrix is the same with r_znear_depthhack for the near
plane.
===================
*/
void R_SetupProjection( void ) {
	float zNear, zNearDepthHack;
	float xmin, xmax, ymin, ymax;
	float width, height;

	SetFarClip();

	zNear = r_znear->value;

	tr.viewParms.projectionMatrix[4]  = 0.0f;
	tr.viewParms.projectionMatrix[12] = 0.0f;
	tr.viewParms.projectionMatrix[1]  = 0.0f;
	tr.viewParms.projectionMatrix[13] = 0.0f;
	tr.viewParms.projectionMatrix[2]  = 0.0f;
	tr.viewParms.projectionMatrix[6]  = 0.0f;
	tr.viewParms.projectionMatrix[10] = -1.0f;
	tr.viewParms.projectionMatrix[3]  = 0.0f;
	tr.viewParms.projectionMatrix[7]  = 0.0f;
	tr.viewParms.projectionMatrix[11] = -1.0f;
	tr.viewParms.projectionMatrix[15] = 0.0f;

	ymax = tan( tr.refdef.fov_y * M_PI / 360.0f );
	ymin = -ymax;
	xmax = tan( tr.refdef.fov_x * M_PI / 360.0f );
	xmin = -xmax;

	width  = xmax - xmin;
	height = ymax - ymin;

	tr.viewParms.projectionMatrix[0] = 2.0f / width;
	tr.viewParms.projectionMatrix[8] = ( xmax + xmin ) / width;
	tr.viewParms.projectionMatrix[5] = 2.0f / height;
	tr.viewParms.projectionMatrix[9] = ( ymax + ymin ) / height;
	tr.viewParms.projectionMatrix[14] = zNear * -2.0f;
	zNearDepthHack = r_znear_depthhack->value;

	memcpy( tr.viewParms.depthHackProjectionMatrix, tr.viewParms.projectionMatrix, sizeof( tr.viewParms.projectionMatrix ) );
	tr.viewParms.depthHackProjectionMatrix[14] = zNearDepthHack * -2.0f;
}

void R_SetupFrustum( void ) {
	int   i;
	float xs, xc;
	float ang;

	ang = tr.viewParms.fovX / 180.0f * M_PI * 0.5f;
	SinCos( ang, &xs, &xc );

	VectorScale( tr.viewParms.or.axis[0], xs, tr.viewParms.frustum[0].normal );
	VectorMA( tr.viewParms.frustum[0].normal, xc, tr.viewParms.or.axis[1], tr.viewParms.frustum[0].normal );

	VectorScale( tr.viewParms.or.axis[0], xs, tr.viewParms.frustum[1].normal );
	VectorMA( tr.viewParms.frustum[1].normal, -xc, tr.viewParms.or.axis[1], tr.viewParms.frustum[1].normal );

	ang = tr.viewParms.fovY / 180.0f * M_PI * 0.5f;
	SinCos( ang, &xs, &xc );

	VectorScale( tr.viewParms.or.axis[0], xs, tr.viewParms.frustum[2].normal );
	VectorMA( tr.viewParms.frustum[2].normal, xc, tr.viewParms.or.axis[2], tr.viewParms.frustum[2].normal );

	VectorScale( tr.viewParms.or.axis[0], xs, tr.viewParms.frustum[3].normal );
	VectorMA( tr.viewParms.frustum[3].normal, -xc, tr.viewParms.or.axis[2], tr.viewParms.frustum[3].normal );

	for ( i = 0; i < TR_FRUSTUM_PLANES; i++ ) {
		tr.viewParms.frustum[i].type = 3;               /* PLANE_NON_AXIAL */
		tr.viewParms.frustum[i].dist = DotProduct( tr.viewParms.or.origin, tr.viewParms.frustum[i].normal );
		SetPlaneSignbits( &tr.viewParms.frustum[i] );
	}
}

/*
=================
R_MirrorPoint

Map a world point across the portal: express it in the surface frame, then
rebuild it in the camera frame.
=================
*/
void R_MirrorPoint( const float *in, orientation_t *surface, orientation_t *camera, float *out ) {
	int    i;
	vec3_t local;
	vec3_t transformed;
	float d;

	VectorSubtract( in, surface->origin, local );

	VectorClear( transformed );
	for ( i = 0; i < 3; i++ ) {
		d = DotProduct( local, surface->axis[i] );
		VectorMA( transformed, d, camera->axis[i], transformed );
	}

	VectorAdd( transformed, camera->origin, out );
}

/*
=================
R_MirrorVector
=================
*/
void R_MirrorVector( const float *in, orientation_t *surface, orientation_t *camera, float *out ) {
	int    i;
	float d;

	VectorClear( out );
	for ( i = 0; i < 3; i++ ) {
		d = DotProduct( in, surface->axis[i] );
		VectorMA( out, d, camera->axis[i], out );
	}
}

/*
===================
R_PlaneForSurface

Recover the plane of a surface from three of its vertices.
===================
*/
void R_PlaneForSurface( surfaceType_t *surf, cplane_t *plane ) {
	int   surfaceType;
	float plane4[4];

	if ( !surf ) {
		memset( plane, 0, sizeof( *plane ) );
		plane->normal[0] = 1.0f;
		return;
	}

	surfaceType = *surf;
	if ( surfaceType >= SF_TRIANGLES ) {
		/* world surface: the first triangle */
		PlaneFromPoints(
			plane4,
			((srfTriangles_t *)surf)->positions[0],
			((srfTriangles_t *)surf)->positions[((srfTriangles_t *)surf)->indexes[1] - ((srfTriangles_t *)surf)->indexes[0]],
			((srfTriangles_t *)surf)->positions[((srfTriangles_t *)surf)->indexes[2] - ((srfTriangles_t *)surf)->indexes[0]] );
		VectorCopy( plane4, plane->normal );
		plane->dist = plane4[3];
		return;
	}

	if ( surfaceType == SF_POLY ) {
		PlaneFromPoints(
			plane4,
			((srfPoly_t *)surf)->verts[0].xyz,
			((srfPoly_t *)surf)->verts[1].xyz,
			((srfPoly_t *)surf)->verts[2].xyz );
		VectorCopy( plane4, plane->normal );
		plane->dist = plane4[3];
		return;
	}

	memset( plane, 0, sizeof( *plane ) );
	plane->normal[0] = 1.0f;
}

/*
=========================
R_GetPortalOrientations

entityNum is the entity that the portal surface is a part of, which may
be moving and rotating.
=========================
*/
int R_GetPortalOrientations( drawSurf_t *drawSurf, int entityNum, orientation_t *surface, orientation_t *camera,
                                     vec3_t pvsOrigin, qboolean *isMirror ) {
	int            i;
	cplane_t       originalPlane, plane;
	trRefEntity_t *e;
	float          d;
	vec3_t         transformed;

	/* create plane axis for the portal we are seeing */
	R_PlaneForSurface( drawSurf->surface, &originalPlane );

	/* rotate the plane if necessary */
	if ( entityNum != ENTITYNUM_WORLD ) {
		tr.currentEntityNum = entityNum;
		tr.currentEntity = &tr.refdef.entities[entityNum];
		R_RotateForEntity( tr.currentEntity, &tr.viewParms, &tr.or );

		/* rotate the plane, but keep the non-rotated version for matching
		 * against the portalSurface entities */
		R_LocalNormalToWorld( originalPlane.normal, plane.normal );
		plane.dist = originalPlane.dist + DotProduct( plane.normal, tr.or.origin );

		/* translate the original plane */
		originalPlane.dist = originalPlane.dist + DotProduct( originalPlane.normal, tr.or.origin );
	} else {
		plane = originalPlane;
	}

	VectorCopy( plane.normal, surface->axis[0] );
	PerpendicularVector( surface->axis[1], surface->axis[0] );
	CrossProduct( surface->axis[0], surface->axis[1], surface->axis[2] );

	/* locate the portal entity closest to this plane */
	for ( i = 0; i < tr.refdef.num_entities; i++ ) {
		e = &tr.refdef.entities[i];
		if ( e->e.reType != RT_PORTALSURFACE )
			continue;

		d = DotProduct( e->e.origin, originalPlane.normal ) - originalPlane.dist;
		if ( d > 64.0f || d < -64.0f )
			continue;

		/* get the pvsOrigin from the entity */
		VectorCopy( e->e.oldorigin, pvsOrigin );

		/* if the entity is just a mirror, don't use as a camera point */
		if ( e->e.oldorigin[0] == e->e.origin[0]
			&& e->e.oldorigin[1] == e->e.origin[1]
			&& e->e.oldorigin[2] == e->e.origin[2] ) {
			VectorScale( plane.normal, plane.dist, surface->origin );
			VectorCopy( surface->origin, camera->origin );
			VectorSubtract( vec3_origin, surface->axis[0], camera->axis[0] );
			VectorCopy( surface->axis[1], camera->axis[1] );
			VectorCopy( surface->axis[2], camera->axis[2] );

			*isMirror = 1;
			return 1;
		}

		/* project the origin onto the surface plane to get
		 * an origin point we can rotate around */
		d = DotProduct( e->e.origin, plane.normal ) - plane.dist;
		VectorMA( e->e.origin, -d, surface->axis[0], surface->origin );

		/* now get the camera origin and orientation */
		VectorCopy( e->e.oldorigin, camera->origin );
		AxisCopy( e->e.axis, camera->axis );
		VectorSubtract( vec3_origin, camera->axis[0], camera->axis[0] );
		VectorSubtract( vec3_origin, camera->axis[1], camera->axis[1] );

		/* optionally rotate */
		if ( e->e.oldframe ) {
			/* if a speed is specified */
			if ( e->e.frame ) {
				/* continuous rotate */
				d = ( tr.refdef.time / 1000.0f ) * e->e.frame;
				VectorCopy( camera->axis[1], transformed );
				RotatePointAroundVector( camera->axis[1], camera->axis[0], transformed, d );
				CrossProduct( camera->axis[0], camera->axis[1], camera->axis[2] );
			} else {
				/* bobbing rotate, with the rotation offset */
				d = sin( tr.refdef.time * 0.003f );
				d = e->e.rotation + d * 4;
				VectorCopy( camera->axis[1], transformed );
				RotatePointAroundVector( camera->axis[1], camera->axis[0], transformed, d );
				CrossProduct( camera->axis[0], camera->axis[1], camera->axis[2] );
			}
		} else if ( e->e.rotation ) {
			d = e->e.rotation;
			VectorCopy( camera->axis[1], transformed );
			RotatePointAroundVector( camera->axis[1], camera->axis[0], transformed, d );
			CrossProduct( camera->axis[0], camera->axis[1], camera->axis[2] );
		}

		*isMirror = 0;
		return 1;
	}

	/* if we didn't locate a portal entity, don't render anything */
	return 0;
}

int IsMirror( drawSurf_t *drawSurf, int entityNum ) {
	trRefEntity_t *e;
	int            i;
	float          d;
	cplane_t       plane;

	R_PlaneForSurface( drawSurf->surface, &plane );

	/* translate the plane if necessary */
	if ( entityNum != ENTITYNUM_WORLD ) {
		tr.currentEntityNum = entityNum;
		tr.currentEntity = &tr.refdef.entities[entityNum];
		R_RotateForEntity( tr.currentEntity, &tr.viewParms, &tr.or );
		plane.dist = plane.dist + DotProduct( plane.normal, tr.or.origin );
	}

	for ( i = 0; i < tr.refdef.num_entities; ++i ) {
		e = &tr.refdef.entities[i];
		if ( e->e.reType != RT_PORTALSURFACE )
			continue;

		d = DotProduct( e->e.origin, plane.normal ) - plane.dist;
		if ( d > 64.0f || d < -64.0f )
			continue;

		return e->e.oldorigin[0] == e->e.origin[0]
				&& e->e.oldorigin[1] == e->e.origin[1]
				&& e->e.oldorigin[2] == e->e.origin[2];
	}

	return 0;
}

/*
=================
SurfIsOffscreen

Determines if a surface is completely offscreen.
=================
*/
int SurfIsOffscreen( drawSurf_t *drawSurf, float (*clipDest)[4] ) {
	float shortest;
	unsigned int pointAnd;
	unsigned int pointFlags;
	unsigned int sort;
	int    entityNum;
	int    shader;
	int    sortStorage;
	int    numTriangles;
	int    i, j;
	float normal[3];
	float len;
	float *xyz;
	float  clip[4];
	float  eye[4];

	shortest = 100000000.0f;
	pointAnd = (unsigned int)~0;

	R_RotateForViewer();

	sort         = drawSurf->sort;
	entityNum    = ( sort >> QSORT_ENTITYNUM_SHIFT ) & QSORT_ENTITYNUM_MASK;
	shader       = (int)tr.sortedShaders[ ( (unsigned int)sort >> QSORT_SHADERNUM_SHIFT ) & QSORT_SHADERNUM_MASK ];
	sortStorage = (unsigned int)sort >> QSORT_STORAGECLASS_SHIFT;
	if ( ( sort & 2 ) != 0 )
		entityNum = ENTITYNUM_WORLD;

	if ( entityNum != ENTITYNUM_WORLD )
		backEnd.currentEntity = &backEnd.refdef.entities[entityNum];
	else
		backEnd.currentEntity = &tr.worldEntity;

	if ( sortStorage != glState.currentStorageMode ) {
		if ( glConfig.NVVertexArrayRange )
			RB_SelectStorageNV( sortStorage );
		else if ( glConfig.ATIVertexArrayObject )
			RB_SelectStorageATI( sortStorage );
		glState.currentStorageMode = sortStorage;
	}

	RB_BeginSurface( (void *)shader, 3 );
	rb_surfaceTable[ *drawSurf->surface ]( drawSurf->surface );

	for ( i = 0, xyz = tess.xyz; i < tess.numVertexes; ++i ) {
		pointFlags = 0;

		R_TransformModelToClip( xyz, tr.or.modelMatrix, tr.viewParms.projectionMatrix, eye, clip );

		for ( j = 0; j < 3; ++j ) {
			if ( clip[j] >= clip[3] )
				pointFlags |= ( 1 << ( j * 2 ) );
			else if ( clip[j] <= -clip[3] )
				pointFlags |= ( 1 << ( j * 2 + 1 ) );
		}
		pointAnd &= pointFlags;

		xyz += tess.vertexComponentCount;
	}

	if ( pointAnd )
		return 1;

	numTriangles = tess.numIndexes / 3;

	for ( i = 0; i < tess.numIndexes; i += 3 ) {
		normal[0] = tess.xyz[ tess.indexes[i] * tess.vertexComponentCount     ] - tr.viewParms.or.origin[0];
		normal[1] = tess.xyz[ tess.indexes[i] * tess.vertexComponentCount + 1 ] - tr.viewParms.or.origin[1];
		normal[2] = tess.xyz[ tess.indexes[i] * tess.vertexComponentCount + 2 ] - tr.viewParms.or.origin[2];

		len = normal[2] * normal[2] + normal[1] * normal[1] + normal[0] * normal[0];
		if ( len < shortest )
			shortest = (float)len;

		if ( normal[2] * tess.normal[ 3 * tess.indexes[i] + 2 ]
		   + normal[1] * tess.normal[ 3 * tess.indexes[i] + 1 ]
		   + normal[0] * tess.normal[ 3 * tess.indexes[i]     ] >= 0.0f )
			numTriangles--;
	}

	if ( !numTriangles )
		return 1;

	if ( IsMirror( drawSurf, entityNum ) )
		return 0;

	if ( shortest > tess.shader->portalRange * tess.shader->portalRange )
		return 1;

	return 0;
}

int R_MirrorViewBySurface( drawSurf_t *drawSurf, int entityNum ) {
	orientation_t surface;
	orientation_t camera;
	viewParms_t   newParms;
	viewParms_t   oldParms;
	vec4_t        clipDest[128];

	if ( tr.viewParms.isPortal ) {
		ri.Printf( PRINT_DEVELOPER, "WARNING: recursive mirror/portal found\n" );
		return 0;
	}
	if ( r_noportals->integer )
		return 0;
	if ( r_fastsky->integer )
		return 0;

	if ( SurfIsOffscreen( drawSurf, clipDest ) )
		return 0;

	oldParms = tr.viewParms;
	newParms = tr.viewParms;
	newParms.isPortal = 1;

	if ( !R_GetPortalOrientations( drawSurf, entityNum, &surface, &camera,
	                               newParms.pvsOrigin, &newParms.isMirror ) ) {
		return 0;
	}

	R_MirrorPoint( oldParms.or.origin, &surface, &camera, newParms.or.origin );

	VectorSubtract( vec3_origin, camera.axis[0], newParms.portalPlane.normal );
	newParms.portalPlane.distance = DotProduct( camera.origin, newParms.portalPlane.normal );

	R_SetPlaneSidesDPVS( &newParms.portalPlane );

	R_MirrorVector( oldParms.or.axis[0], &surface, &camera, newParms.or.axis[0] );
	R_MirrorVector( oldParms.or.axis[1], &surface, &camera, newParms.or.axis[1] );
	R_MirrorVector( oldParms.or.axis[2], &surface, &camera, newParms.or.axis[2] );

	R_RenderView( &newParms );

	tr.viewParms = oldParms;
	return 1;
}

/* swap two drawSurfs (needs an int temp in scope) */
#define SWAP_DRAW_SURF( a, b ) \
	temp = ( (int *)(a) )[0]; ( (int *)(a) )[0] = ( (int *)(b) )[0]; ( (int *)(b) )[0] = temp; \
	temp = ( (int *)(a) )[1]; ( (int *)(a) )[1] = ( (int *)(b) )[1]; ( (int *)(b) )[1] = temp;

/*
=================
shortsort

Selection sort of a small run of drawSurfs, for qsortFast.
=================
*/
void shortsort( int *hiArg, int *loArg ) {
	drawSurf_t *lo = (drawSurf_t *)loArg;
	drawSurf_t *hi = (drawSurf_t *)hiArg;
	drawSurf_t *p, *max;
	unsigned    k;
	void       *s;

	for ( ; hi > lo; --hi ) {
		max = lo;
		for ( p = lo + 1; p <= hi; ++p ) {
			if ( p->sort > max->sort )
				max = p;
		}
		k = max->sort;    max->sort = hi->sort;       hi->sort = k;
		s = max->surface; max->surface = hi->surface; hi->surface = s;
	}
}

/*
=================
qsortFast

Iterative quicksort of drawSurfs by their sort key, dropping to shortsort
below a small cutoff.
=================
*/
void qsortFast( void *base, unsigned num, unsigned width ) {
	char    *lo, *hi;              /* ends of sub-array currently sorting */
	char    *mid;                  /* points to middle of subarray */
	char    *loguy, *higuy;        /* traveling pointers for partition step */
	unsigned size;                 /* size of the sub-array */
	char    *lostk[30], *histk[30];
	int      stkptr;               /* stack for saving sub-array to be processed */
	int      temp;

	if ( num < 2 || width == 0 )
		return;                      /* nothing to do */

	stkptr = 0;                    /* initialize stack */

	lo = base;
	hi = (char *)base + width * ( num - 1 );   /* initialize limits */

recurse:

	size = ( hi - lo ) / width + 1;            /* number of el's to sort */

	/* below a certain size, it is faster to use a O(n^2) sorting method */
	if ( size <= 8 ) {
		shortsort( (int *)hi, (int *)lo );
	} else {
		mid = lo + ( size / 2 ) * width;         /* find middle element */
		SWAP_DRAW_SURF( mid, lo );               /* swap it to beginning of array */

		loguy = lo;
		higuy = hi + width;

		for ( ;; ) {
			do
				loguy += width;
			while ( loguy <= hi && ( (drawSurf_t *)loguy )->sort <= ( (drawSurf_t *)lo )->sort );

			do
				higuy -= width;
			while ( higuy > lo && ( (drawSurf_t *)higuy )->sort >= ( (drawSurf_t *)lo )->sort );

			if ( higuy < loguy )
				break;

			SWAP_DRAW_SURF( loguy, higuy );
		}

		SWAP_DRAW_SURF( lo, higuy );             /* put partition element in place */

		/* sort the smaller sub-array first to minimize stack usage */
		if ( higuy - 1 - lo >= hi - loguy ) {
			if ( lo + width < higuy ) {
				lostk[stkptr] = lo;
				histk[stkptr] = higuy - width;
				++stkptr;
			}                                      /* save big recursion for later */

			if ( loguy < hi ) {
				lo = loguy;
				goto recurse;                        /* do small recursion */
			}
		} else {
			if ( loguy < hi ) {
				lostk[stkptr] = loguy;
				histk[stkptr] = hi;
				++stkptr;                            /* save big recursion for later */
			}

			if ( lo + width < higuy ) {
				hi = higuy - width;
				goto recurse;                        /* do small recursion */
			}
		}
	}

	/* pop any pending sub-array */
	--stkptr;
	if ( stkptr >= 0 ) {
		lo = lostk[stkptr];
		hi = histk[stkptr];
		goto recurse;
	}
}
#undef SWAP_DRAW_SURF

/*
=================
R_AddDrawSurf

Append a draw surface, packing the sort key from storage class, shader
sorted-index, entity number and the fog/dlight flags.
=================
*/
void R_AddDrawSurf( int sortStorage, shader_t *shader, surfaceType_t *surface, int dlightBits, int fogIndex, int worldEntityFlag ) {
	if ( tr.refdef.numDrawSurfs < MAX_DRAWSURFS ) {
		tr.refdef.drawSurfs[ tr.refdef.numDrawSurfs ].sort = dlightBits | tr.shiftedEntityNum
		         | ( 2 * ( worldEntityFlag | ( 2 * ( fogIndex | ( ( ( sortStorage << 12 ) | shader->sortedIndex ) << 16 ) ) ) ) );
		tr.refdef.drawSurfs[ tr.refdef.numDrawSurfs ].surface = surface;
		++tr.refdef.numDrawSurfs;
	}
}

void R_DecomposeSort(
		unsigned int sort,
		int *entityNum,
		int *sortStorage,
		shader_t **shader,
		int *dlightMap,
		int *fogIndex ) {
	*sortStorage = sort >> QSORT_STORAGECLASS_SHIFT;
	*entityNum    = ( sort >> QSORT_ENTITYNUM_SHIFT ) & QSORT_ENTITYNUM_MASK;
	*shader       = tr.sortedShaders[ ( sort >> QSORT_SHADERNUM_SHIFT ) & QSORT_SHADERNUM_MASK ];
	*dlightMap           = sort & 1;
	*fogIndex           = ( sort >> 2 ) & 1;
	if ( ( sort & 2 ) != 0 )
		*entityNum = ENTITYNUM_WORLD;
}

/*
=================
R_SortDrawSurfs

Sort the frame's draw surfaces, then walk them to spawn portal/mirror
sub-views before handing the batch to the backend.
=================
*/
#ifdef SINGLEPLAYER
extern cvar_t *com_dumpingdxf;
#endif
void R_SortDrawSurfs( drawSurf_t *drawSurfs, int numDrawSurfs ) {
	shader_t *shader;
	int       entityNum;
	int       sortStorage;
	int       dlightMap, fogIndex;
	int       i;

	/* it is possible for some views to not have any surfaces */
	if ( numDrawSurfs < 1 ) {
		R_AddDrawSurfCmd( numDrawSurfs, drawSurfs );
		return;
	}

	/* if we overflowed MAX_DRAWSURFS, the drawsurfs wrapped around in the
	 * buffer and we will be missing the first surfaces, not the newest ones */
	if ( numDrawSurfs > MAX_DRAWSURFS )
		numDrawSurfs = MAX_DRAWSURFS;

	qsortFast( drawSurfs, numDrawSurfs, sizeof( drawSurf_t ) );

	/* check for any pass through drawing, which may cause another view to be rendered first */
	for ( i = 0; i < numDrawSurfs; i++ ) {
		R_DecomposeSort( ( drawSurfs + i )->sort, &entityNum, &sortStorage, &shader, &dlightMap, &fogIndex );

		if ( shader->sort > 1.0f )                     /* > SS_PORTAL */
			break;

		/* no shader should ever have this sort type */
		if ( shader->sort == 0.0f )
			ri.Error( ERR_DROP, "\x15" "Shader '%s'with sort == SS_BAD", shader );
#ifdef SINGLEPLAYER
		/* a DXF dump draws no portal views */
		if ( com_dumpingdxf->integer )
			break;
#endif

		if ( shader->sort == 1.0f ) {                  /* SS_PORTAL */
			if ( R_MirrorViewBySurface( drawSurfs + i, entityNum ) && r_portalOnly->integer )
				return;
		}
	}

	R_AddDrawSurfCmd( numDrawSurfs, drawSurfs );
}


void R_AddEntitySurfaces( void ) {
	trRefEntity_t *ent;
	shader_t      *shader;

	if ( !r_drawentities->integer )
		return;

	for ( tr.currentEntityNum = 0; tr.currentEntityNum < tr.refdef.num_entities; tr.currentEntityNum++ ) {
		ent = &tr.refdef.entities[tr.currentEntityNum];
		tr.currentEntity = ent;
		ent->needDlights = qfalse;
		tr.shiftedEntityNum = tr.currentEntityNum << QSORT_ENTITYNUM_SHIFT;

		/* the first-person weapon must not appear in mirror/portal views */
		if ( (ent->e.renderfx & RF_FIRST_PERSON) && tr.viewParms.isPortal )
			continue;

		switch ( ent->e.reType ) {
			case 0xB:                                    /* RT_PORTALSURFACE */
				break;
			case 4: case 5: case 6: case 7: case 8: case 9: case 0xA:
			case 0xC: case 0xD: case 0xE: case 0xF:
				/* sprites, beams, ... -- not drawn in the primary view */
				if ( (ent->e.renderfx & RF_THIRD_PERSON) && !tr.viewParms.isPortal )
					continue;
				shader = R_GetShaderByHandle( ent->e.customShader );
				R_AddDrawSurf( tr.vertexStorageMode, shader, &entitySurface, 0, 0, 0 );
				break;
			case 0:
				R_AddBrushModelSurfaces( ent );
				break;
			case 1:
				R_AddXModelSurfaces( ent );
				break;
			case 2:
				R_AddStaticModelSurfaces( ent );
				break;
			default:
				ri.Error( ERR_DROP, "\x15" "R_AddEntitySurfaces: Bad reType" );
				break;
		}
	}
}

#ifdef SINGLEPLAYER
void R_AddWorldSurfaces( void );
#endif
void R_GenerateDrawSurfs( void ) {
	R_SetupProjection();
#ifdef SINGLEPLAYER
	if ( com_dumpingdxf->integer ) {
		/* a full dump takes every world surface, not only the visible cells */
		if ( abs( com_dumpingdxf->integer ) == 3 )
			R_AddWorldSurfaces();
		else
			R_AddWorldSurfacesDPVS();
	} else if ( tr.world && tr.world->cells )
#else
	if ( tr.world && tr.world->cells )
#endif
		R_AddWorldSurfacesDPVS();
	R_AddPolygonSurfaces();
	R_AddEntitySurfaces();
	if ( r_vc_makelog->integer )
		R_ShowLightVisCachePoints();
}

void R_RenderView( viewParms_t *parms ) {
	int    firstDrawSurf;
	float lodDist;

	if ( parms->viewportWidth <= 0 || parms->viewportHeight <= 0 )
		return;

	++tr.viewCount;
	tr.viewParms = *parms;
	tr.viewParms.frameSceneNum = tr.frameSceneNum;
	tr.viewParms.frameCount = tr.frameCount;

	firstDrawSurf = tr.refdef.numDrawSurfs;

	++tr.viewCount;

	lodDist = r_highLodDist->value;
	g_bUseTestLods = lodDist >= 0.0f;
	if ( lodDist < 0.0f )
		lodDist = 0.0f;
	g_testLods[0] = lodDist;
	lodDist = r_mediumLodDist->value;
	if ( lodDist < 0.0f )
		lodDist = 0.0f;
	g_testLods[5] = lodDist;
	lodDist = r_lowLodDist->value;
	if ( lodDist < 0.0f )
		lodDist = 0.0f;
	g_testLods[10] = lodDist;
	lodDist = r_lodViewDist->value;
	if ( lodDist > 0.0f )
		g_testLodDist = lodDist;
	else
		g_testLodDist = 0.0f;

	/* set viewParms.world */
	R_RotateForViewer();
	R_SetupFrustum();
	R_GenerateDrawSurfs();
	R_SortDrawSurfs( tr.refdef.drawSurfs + firstDrawSurf, tr.refdef.numDrawSurfs - firstDrawSurf );
}

float s_flipMatrix[16] = {
	 0.0f,  0.0f, -1.0f,  0.0f,
	-1.0f,  0.0f,  0.0f,  0.0f,
	 0.0f,  1.0f,  0.0f,  0.0f,
	 0.0f,  0.0f,  0.0f,  1.0f,
};

surfaceType_t entitySurface = SF_ENTITY;
