#include "../qcommon/qcommon.h"
#include "tr_local.h"

float r_sun_visibility;
struct flare_s *r_activeFlares;
struct flare_s *r_inactiveFlares;

/*
=============================================================================

LIGHT FLARES

A light flare is an effect that takes place inside the eye when bright light
sources are visible.  The size of the flare reletive to the screen is nearly
constant, irrespective of distance, but the intensity should be proportional to the
projected area of the light source.

After all opaque surfaces have been rendered, the depth buffer is read back for
each flare in view.  If the point has not been obscured by a closer surface, the
flare should be drawn.

To prevent abrupt popping, the intensity of the flare is interpolated up and
down as it changes visibility.  This involves scene to scene state, unlike almost
all other aspects of the renderer, and is complicated by the fact that a single
frame may have multiple scenes.

=============================================================================
*/

typedef struct flare_s {
	struct flare_s *next;          /* active / free chain link */
	int             addedFrame;    /* backEnd.viewParms.frameCount when last added (-1 => fresh) */
	qboolean        inPortal;      /* true if in a portal view of the scene */
	int             frameSceneNum;
	int             fadeInMsec;
	int             fadeOutMsec;
	shader_t       *shader;        /* flare / spotlight material */
	qboolean        visible;       /* state of last test */
	int             fadeTime;      /* time of the last visibility update */
	float           drawIntensity; /* faded intensity (0 => not drawn) */
	int             windowX;
	int             windowY;
	float           eyeZ;          /* NDC depth used for the occlusion readback */
	vec3_t          color;
	float           size;
	int             screenRadius;  /* screen-space test half-size, pixels */
	int             id;            /* matches the source; -1 for the sun flare */
} flare_t;

/* -------------------------------------------------------------------------
 *  What RB_AddDlightFlares, RB_AddCoronaFlares and RB_UpdateSunFlare fill in
 *  and hand to RB_AddFlare.
 * ------------------------------------------------------------------------- */
typedef struct {
	int        id;
	shader_t  *shader;
	vec3_t     origin;
	float      depthOffset;  /* pulls the flare toward the eye; also the homogeneous w */
	vec4_t     color;
	float      size;
	int        screenRadius;
	int        fadeInMsec;
	int        fadeOutMsec;
	int        active;       /* qboolean */
} flareSource_t;

#define MAX_FLARES    128
#define FLARE_BYTES   0x2600          /* MAX_FLARES * sizeof(flare_t) */
flare_t r_flareStructs[MAX_FLARES];

/*
=================
RE_ClearFlares

Zero the flare pool and rebuild the free list (each record links back to the
previous one, so the free head is the last record).
=================
*/
void RE_ClearFlares( void ) {
	flare_t *pool = r_flareStructs;
	flare_t *prev;
	flare_t *f;

	memset( pool, 0, FLARE_BYTES );
	prev = 0;
	r_activeFlares = NULL;
	r_sun_visibility = 0.0;
	s_sun.currentBlindFraction = 0.0;
	s_sun.currentGlareFraction = 0.0;
	s_sun.lastUpdateTime = 0;

	f = pool;
	do {
		f->next = prev;
		prev = f;
		++f;
	} while ( (int)f < (int)&pool[MAX_FLARES] );
	r_inactiveFlares = prev;                      /* last record */
}

/*
=================
RB_AddFlare

This is called at surface tesselation time
=================
*/
void RB_AddFlare( flareSource_t *src, float *normal ) {
	flare_t *f;
	float    dot;
	float    margin;
	float    eye[4];
	float    point[4];  /* the source point, then window coords */
	float    clip[4];
	float    local[3];
	int      i;

	f = r_activeFlares;
	++backEnd.pc.c_flareAdds;
	if ( r_activeFlares ) {
		do {
			if ( f->id == src->id
				&& f->frameSceneNum == backEnd.viewParms.frameSceneNum
				&& f->inPortal == backEnd.viewParms.isPortal ) {
				break;
			}
			f = f->next;
		} while ( f );
	}

	point[0] = src->origin[0];
	point[1] = src->origin[1];
	point[2] = src->origin[2];
	point[3] = src->depthOffset;
	if ( point[3] != 0.0f ) {
		VectorMA( point, -point[3], backEnd.viewParms.or.origin, eye );
		VectorNormalizeFast( eye );
		VectorMA( point, point[3] * -12.0f, eye, point );
	}

	R_TransformHomogenousModelToClip( point, backEnd.or.modelMatrix, backEnd.viewParms.projectionMatrix, eye, clip );

	/* A new point flare (no existing record, no explicit screen radius) is
	 * rejected here if it falls outside the clip volume. */
	if ( !f && !src->screenRadius ) {
		for ( i = 0; i < 3; ++i ) {
			if ( clip[i] >= clip[3] || clip[i] <= -clip[3] )
				return;
		}
	}

	R_TransformClipToWindow( clip, &backEnd.viewParms, eye, point );
	if ( !f ) {
		f = r_inactiveFlares;
		if ( !r_inactiveFlares )
			return;                                      /* free list empty */

		margin = (float)src->screenRadius;
		if ( point[0] + margin < 0.0f
			|| point[0] - margin >= backEnd.viewParms.viewportWidth
			|| point[1] + margin < 0.0f
			|| point[1] - margin >= backEnd.viewParms.viewportHeight ) {
			return;
		}

		/* pop from the free list, push onto the active list */
		r_inactiveFlares = r_inactiveFlares->next;
		f->next = r_activeFlares;
		r_activeFlares = f;
		f->frameSceneNum = backEnd.viewParms.frameSceneNum;
		f->inPortal = backEnd.viewParms.isPortal;
		f->addedFrame = -1;
		f->id = src->id;
		f->drawIntensity = 0.0;
		f->fadeTime = backEnd.refdef.time - 10;
	}

	f->shader = src->shader;
	f->visible = src->active;
	f->fadeInMsec = src->fadeInMsec;
	f->fadeOutMsec = src->fadeOutMsec;
	f->addedFrame = backEnd.viewParms.frameCount;
	f->color[0] = src->color[0];
	f->color[1] = src->color[1];
	f->color[2] = src->color[2];
	f->size = src->color[3];
	f->size = src->size;
	f->screenRadius = src->screenRadius;

	if ( normal ) {
		/* fade the flare down as its surface turns away from the viewer */
		local[0] = backEnd.viewParms.or.origin[0] - src->origin[0];
		local[1] = backEnd.viewParms.or.origin[1] - src->origin[1];
		local[2] = backEnd.viewParms.or.origin[2] - src->origin[2];
		VectorNormalizeFast( local );
		dot = local[2] * normal[2] + local[1] * normal[1] + local[0] * normal[0];
		f->color[0] = dot * f->color[0];
		f->color[1] = dot * f->color[1];
		f->color[2] = dot * f->color[2];
	}

	f->windowX = (int)point[0] + backEnd.viewParms.viewportX;
	f->windowY = (int)point[1] + backEnd.viewParms.viewportY;
	if ( src->depthOffset != 0.0f )
		f->eyeZ = (clip[2] / clip[3] + 1.0f) * 0.5f;
	else
		f->eyeZ = 1.0f;
}

/*
====================
RB_AddDlightFlares

Adds a flare for each dynamic light (only when r_flares >= 2).
====================
*/
void RB_AddDlightFlares( void ) {
	dlight_t *light;
	flareSource_t src;
	int       i;

	if ( r_flares->integer >= 2 ) {
		src.shader = tr.flareShader;
		src.id = MAX_GENTITIES;
		src.color[3] = 1.0f;
		src.size = r_flareSize->value;
		src.screenRadius = 0;
		src.fadeInMsec = FastRound( r_flareFadeIn->value * 1000.0f );
		src.fadeOutMsec = FastRound( r_flareFadeOut->value * 1000.0f );
		src.active = 1;
		light = backEnd.refdef.dlights;
		for ( i = 0; i < backEnd.refdef.num_dlights; ++i, ++light ) {
			src.origin[0] = light->position[0];
			src.origin[1] = light->position[1];
			src.origin[2] = light->position[2];
			src.depthOffset = light->position[3];
			src.color[0] = light->color[0];
			src.color[1] = light->color[1];
			src.color[2] = light->color[2];
			RB_AddFlare( &src, 0 );
			++src.id;
		}
	}
}

/*
====================
RB_AddCoronaFlares

Adds a flare for each corona (only when r_flares == 1 or 3, and a world is
loaded).
====================
*/
void RB_AddCoronaFlares( void ) {
	int result;
	corona_t *corona;
	flareSource_t src;
	int i;

	result = r_flares->integer;
	if ( result == 1 || result == 3 ) {
		result = (int)tr.world;
		if ( tr.world ) {
			src.depthOffset = 1.0f;
			src.color[3] = 1.0f;
			src.screenRadius = 0;
			src.fadeInMsec = FastRound( r_flareFadeIn->value * 1000.0f );
			src.fadeOutMsec = FastRound( r_flareFadeOut->value * 1000.0f );
			src.active = 1;
			result = backEnd.refdef.num_coronas;
			corona = backEnd.refdef.coronas;
			for ( i = 0; i < backEnd.refdef.num_coronas; ++i, ++corona ) {
				src.id = corona->id;
				if ( corona->flags & 2 )
					src.shader = tr.spotLightShader;
				else
					src.shader = tr.flareShader;
				src.origin[0] = corona->origin[0];
				src.origin[1] = corona->origin[1];
				src.origin[2] = corona->origin[2];
				src.color[0] = corona->color[0];
				src.color[1] = corona->color[1];
				src.color[2] = corona->color[2];
				src.size = r_flareSize->value * corona->scale;
				RB_AddFlare( &src, 0 );
				result = backEnd.refdef.num_coronas;
			}
		}
	}
}

/*
===================
RB_UpdateSunFlare

Builds the sun's flare (id -1) from the world sun light and the caller's
shader/color/size/fade parameters.
===================
*/
void RB_UpdateSunFlare( shader_t *shader, float brightness, float size, float spriteSize, int fadeInMsec, int fadeOutMsec ) {
	flareSource_t src;
	dlight_t     *sun;
	float         screenRadius;

	src.shader = shader;
	sun = tr.world->sunLight;
	src.id = -1;
	src.origin[0] = sun->position[0];
	src.origin[1] = sun->position[1];
	src.origin[2] = sun->position[2];
	src.depthOffset = 0.0f;
	src.color[0] = brightness;
	src.color[1] = brightness;
	src.color[2] = brightness;
	src.color[3] = 1.0f;
	src.size = size;
	screenRadius = backEnd.viewParms.viewportWidth * spriteSize * 0.0015625f;
	src.screenRadius = FastRound( screenRadius );
	src.fadeInMsec = fadeInMsec;
	src.fadeOutMsec = fadeOutMsec;
	src.active = 1;
	RB_AddFlare( &src, 0 );
}

/*
=================
RB_TestFlare

Reads back the depth buffer around the flare and fades its draw intensity
toward the fraction of samples that are not occluded.
=================
*/
void RB_TestFlare( flare_t *f ) {
	int     size;
	GLint   readX;
	GLint   readY;
	GLsizei readW;
	GLsizei readH;
	int     sampleArea;
	int     visibleCount;
	int     i;
	float   fade;
	float   pixels[4225]; /* 65 * 65 depth samples */
	qboolean *finish;

	++backEnd.pc.c_flareTests;

	if ( f->windowX + f->screenRadius >= 0
		&& f->windowX - f->screenRadius < backEnd.viewParms.viewportWidth
		&& f->windowY + f->screenRadius >= 0
		&& f->windowY - f->screenRadius < backEnd.viewParms.viewportHeight ) {
		finish = &glState.finishCalled;
		*finish = 0;                                   /* readpixels acts as a sync */
		size = 2 * f->screenRadius + 1;
		if ( size > 65 )
			size = 65;
		else if ( size < 1 )
			size = 1;
		readX = f->windowX - size / 2;
		readY = f->windowY - size / 2;
		readW = size;
		readH = size;
		sampleArea = size * size;
		if ( readX < 0 ) {
			readW = readX + size;
			readX = 0;
		} else if ( size > backEnd.viewParms.viewportWidth - readX ) {
			readW = backEnd.viewParms.viewportWidth - readX;
		}
		if ( readY < 0 ) {
			readH = readY + size;
			readY = 0;
		} else if ( size > backEnd.viewParms.viewportHeight - readY ) {
			readH = backEnd.viewParms.viewportHeight - readY;
		}
		visibleCount = 0;
		if ( readW > 0 && readH > 0 ) {
			qglReadPixels( readX, readY, readW, readH, GL_DEPTH_COMPONENT, GL_FLOAT, pixels );
			for ( i = 0; i < readW * readH; ++i )
				visibleCount += (f->eyeZ <= pixels[i]);
		}
		fade = (double)visibleCount / (double)sampleArea;
	} else {
		fade = 1.0;
		if ( (f->visible & 1) == 0 )
			fade = 0.0;
	}

	if ( f->id == -1 )
		r_sun_visibility = fade;
	f->drawIntensity = R_UpdateOverTime(
	                     f->drawIntensity,
	                     fade,
	                     f->fadeInMsec,
	                     f->fadeOutMsec,
	                     backEnd.refdef.time - f->fadeTime );
	f->fadeTime = backEnd.refdef.time;
}

/*
=================
RB_RenderFlare

Emits one screen-aligned quad for the flare.
=================
*/
void RB_RenderFlare( flare_t *f ) {
	float  size;
	vec3_t color;
	int    packedColor;
	float *xyz;
	float *st;
	int   *rgba;

	++backEnd.pc.c_flareRenders;

	VectorScale( f->color, tr.identityLight, color );
	((unsigned char *)&packedColor)[0] = (unsigned __int64)(color[0] * 255.0f);
	((unsigned char *)&packedColor)[1] = (unsigned __int64)(color[1] * 255.0f);
	((unsigned char *)&packedColor)[2] = (unsigned __int64)(color[2] * 255.0f);
	((unsigned char *)&packedColor)[3] = (unsigned __int64)((float)f->drawIntensity * 255.0f);
	size = (double)backEnd.viewParms.viewportWidth * ( (float)f->size * 0.0015625f );

	backEnd.currentEntity = &tr.worldEntity;
	RB_SelectStorage( tr.vertexStorageMode );

	RB_BeginSurface( f->shader, 3 );
	xyz  = &tess.xyz[tess.numVertexes * tess.vertexComponentCount];
	st   = &tess.texCoords[0][2 * tess.numVertexes];
	rgba = &( (int *)tess.vertexColors )[tess.numVertexes];

	*xyz++ = f->windowX - size;
	*xyz++ = f->windowY - size;
	*xyz++ = r_znear->value;
	*st++ = 0.0f;
	*st++ = 0.0f;
	*rgba++ = packedColor;

	*xyz++ = f->windowX - size;
	*xyz++ = f->windowY + size;
	*xyz++ = r_znear->value;
	*st++ = 0.0f;
	*st++ = 1.0f;
	*rgba++ = packedColor;

	*xyz++ = f->windowX + size;
	*xyz++ = f->windowY + size;
	*xyz++ = r_znear->value;
	*st++ = 1.0f;
	*st++ = 1.0f;
	*rgba++ = packedColor;

	*xyz++ = f->windowX + size;
	*xyz++ = f->windowY - size;
	*xyz++ = r_znear->value;
	*st++ = 1.0f;
	*st++ = 0.0f;
	*rgba++ = packedColor;

	tess.indexes[tess.numIndexes++] = tess.numVertexes;
	tess.indexes[tess.numIndexes++] = tess.numVertexes + 1;
	tess.indexes[tess.numIndexes++] = tess.numVertexes + 2;
	tess.indexes[tess.numIndexes++] = tess.numVertexes;
	tess.indexes[tess.numIndexes++] = tess.numVertexes + 2;
	tess.indexes[tess.numIndexes++] = tess.numVertexes + 3;
	tess.numVertexes += 4;
	RB_EndSurface();
}

/*
=================
RB_RenderFlares

Because flares are simulating an occular effect, they should be drawn after
everything (all views) in the entire frame has been drawn.

Because of the way portals use the depth buffer to mark off areas, the
needed information would be lost after each view, so we are forced to draw
flares after each view.

The resulting artifact is that flares in mirrors or portals don't dim properly
when occluded by something in the main view, and portal flares that should
extend past the portal edge will be overwritten.
=================
*/
void RB_RenderFlares( void ) {
	flare_t  *f;
	flare_t **prev;
	flare_t  *rf;
	int       draw;
	float     glareFraction; /* rgb white level */
	float     blindFraction; /* overlay alpha */

	if ( !r_flares->integer )
		return;

	RB_AddDlightFlares();
	RB_AddCoronaFlares();

	r_sun_visibility = 0.0f;                              /* recomputed by RB_TestFlare for the sun */
	draw = 0;
	prev = &r_activeFlares;
	while ( (f = *prev) != 0 ) {
		/* throw out any flares that weren't added last frame */
		if ( f->addedFrame < backEnd.viewParms.frameCount ) {
			if ( f->drawIntensity <= 0.0f ) {
				*prev = f->next;
				f->next = r_inactiveFlares;
				r_inactiveFlares = f;
				continue;
			}
			f->visible = 0;
			f->eyeZ = 2.0;
		}

		/* only test flares from this scene / view */
		if ( f->frameSceneNum == backEnd.viewParms.frameSceneNum
			&& f->inPortal == backEnd.viewParms.isPortal ) {
			RB_TestFlare( f );
			if ( f->drawIntensity != 0.0f ) {
				draw = 1;
			} else {
				/* this flare has completely faded out, so remove it from the chain */
				*prev = f->next;
				f->next = r_inactiveFlares;
				r_inactiveFlares = f;
				continue;
			}
		}
		prev = &f->next;
	}

	RB_CalcSunBlind( &blindFraction, &glareFraction, r_sun_visibility );
	if ( !draw && blindFraction <= 0.0f && glareFraction <= 0.0f )
		return;

	if ( backEnd.viewParms.isPortal )
		qglDisable( GL_CLIP_PLANE0 );
	qglPushMatrix();
	qglLoadIdentity();
	qglMatrixMode( GL_PROJECTION );
	qglPushMatrix();
	qglLoadIdentity();
	qglOrtho(
		(double)backEnd.viewParms.viewportX,
		(double)(backEnd.viewParms.viewportX + backEnd.viewParms.viewportWidth),
		(double)backEnd.viewParms.viewportY,
		(double)(backEnd.viewParms.viewportY + backEnd.viewParms.viewportHeight),
		-99999.0,
		99999.0 );

	/* full-screen sun blind / glare overlay */
	if ( blindFraction != 0.0f || glareFraction != 0.0f ) {
		RB_BeginImmediateMode();
		GL_Bind( tr.whiteImage );
		GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_ONE | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );
		if ( glState.texEnv[glState.currenttmu] != GL_MODULATE ) {
			glState.texEnv[glState.currenttmu] = GL_MODULATE;
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE );
		}
		RB_glColor4f( glareFraction, glareFraction, glareFraction, blindFraction );
		RB_glBegin( GL_QUADS );
		RB_glVertex3f( (float)backEnd.viewParms.viewportX, (float)backEnd.viewParms.viewportY, 0.0f );
		RB_glVertex3f( (float)backEnd.viewParms.viewportX,
		               (float)(backEnd.viewParms.viewportY + backEnd.viewParms.viewportHeight), 0.0f );
		RB_glVertex3f( (float)(backEnd.viewParms.viewportX + backEnd.viewParms.viewportWidth),
		               (float)(backEnd.viewParms.viewportY + backEnd.viewParms.viewportHeight), 0.0f );
		RB_glVertex3f( (float)(backEnd.viewParms.viewportX + backEnd.viewParms.viewportWidth),
		               (float)backEnd.viewParms.viewportY, 0.0f );
		RB_glEnd();
		RB_EndImmediateMode();
	}

	if ( draw ) {
		for ( rf = r_activeFlares; rf; rf = rf->next ) {
			if ( rf->frameSceneNum == backEnd.viewParms.frameSceneNum
				&& rf->inPortal == backEnd.viewParms.isPortal
				&& rf->drawIntensity != 0.0f ) {
				RB_RenderFlare( rf );
			}
		}
	}

	qglPopMatrix();
	qglMatrixMode( GL_MODELVIEW );
	qglPopMatrix();
}
