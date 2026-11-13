/*
 * tr_light.c -- dynamic lights, entity lighting and the light visibility cache,
 * a hashed grid of traces to the world's lights.
 */

#include "../qcommon/qcommon.h"
#include "tr_local.h"

const vec3_t s_luminanceWeights = { 0.299f, 0.587f, 0.114f };

char reverseBitsTable[256];
int r_vc_numFills;
int r_vc_numFlushes;
int r_vc_maxEntries;
int r_vc_maxAssoc;

/* one recorded cache miss: the grid cell and the point that asked for it */
typedef struct {
	int    x;
	int    y;
	int    z;
	vec3_t point;
} lightVisHistory_t;

/* one sorted history record: the packed (x, y) grid key, then z */
typedef struct {
	union {
		struct {
			short x;
			short y;
		} pos;
		int   key;              /* x and y compared together */
	} u;
	unsigned short  z;
} lightVisSortedEntry_t;

#define MAX_LIGHTVIS_HISTORY    0x400000

struct {
	lightVisHistory_t     *history;
	lightVisSortedEntry_t *sorted;
	int                    count;
	int                    sortedCount;
} lightVisHist;
lightVisBucket_t viscache[8192];

int  CM_SightTrace( int oldHitNum, const float *start, const float *end, const float *mins, const float *maxs, clipHandle_t model, const float *origin, int brushmask, qboolean capsule, const void *sphere );
int  R_SortedHistoryEntry( int z, int x, int y, int insertMode );


/*
=================
FastFloor

Relies on the FPU rounding to nearest.
=================
*/
int FastFloor( float value ) {
	double bias = 0.5 - 1.0 / ( 1 << 30 );
	int    i;

	__asm fld   value
	__asm fsub  bias
	__asm fistp i
	return i;
}

void R_ClearLightVisCache( void ) {
	memset( &viscache, 0, sizeof( viscache ) );
	r_vc_maxAssoc      = 0;
	r_vc_maxEntries           = 0;
	r_vc_numFlushes        = 0;
	r_vc_numFills = 0;
}

/*
=====================
R_SetHwLightGlobals

Latch the diffuse-sun and entity-light cvars into their clamped globals; a
changed r_diffuseSunSteps invalidates the light-vis cache.
=====================
*/
void R_SetHwLightGlobals( void ) {
	tr.diffuseSunQuality = r_diffuseSunQuality->integer;
	if ( tr.diffuseSunQuality < 0 )
		tr.diffuseSunQuality = 0;
	else if ( tr.diffuseSunQuality > 2 )
		tr.diffuseSunQuality = 2;

	tr.diffuseSunSteps = r_diffuseSunSteps->integer;
	if ( tr.diffuseSunSteps < 1 )
		tr.diffuseSunSteps = 1;
	else if ( tr.diffuseSunSteps > 5 )
		tr.diffuseSunSteps = 5;

	tr.diffuseSunSampleScale = 0.5f / (float)(tr.diffuseSunSteps * tr.diffuseSunSteps);

	tr.maxEntityLights = r_maxEntLights->integer;
	if ( tr.maxEntityLights < tr.diffuseSunQuality + 1 )
		tr.maxEntityLights = tr.diffuseSunQuality + 1;
	if ( tr.maxEntityLights > glConfig.maxLights )
		tr.maxEntityLights = glConfig.maxLights;

	if ( r_diffuseSunSteps->modified ) {
		r_diffuseSunSteps->modified = qfalse;
		R_ClearLightVisCache();
	}
}


/*
=================
reverse_bits

Reverse the bit order within each of the four bytes of value (byte order kept),
building a 256-entry per-byte lookup table on first use.
=================
*/
int reverse_bits( int value ) {
	int i;
	int result;

	if ( reverseBitsTableNeedsInitialization ) {
		reverseBitsTableNeedsInitialization = 0;
		for ( i = 0; i < 256; ++i ) {
			reverseBitsTable[i] = 0;
			if ( i & 0x01 ) reverseBitsTable[i]  = 0x80;
			if ( i & 0x02 ) reverseBitsTable[i] |= 0x40;
			if ( i & 0x04 ) reverseBitsTable[i] |= 0x20;
			if ( i & 0x08 ) reverseBitsTable[i] |= 0x10;
			if ( i & 0x10 ) reverseBitsTable[i] |= 0x08;
			if ( i & 0x20 ) reverseBitsTable[i] |= 0x04;
			if ( i & 0x40 ) reverseBitsTable[i] |= 0x02;
			if ( i & 0x80 ) reverseBitsTable[i] |= 0x01;
		}
	}

	((byte *)&result)[0] = reverseBitsTable[ ((byte *)&value)[0] ];
	((byte *)&result)[1] = reverseBitsTable[ ((byte *)&value)[1] ];
	((byte *)&result)[2] = reverseBitsTable[ ((byte *)&value)[2] ];
	((byte *)&result)[3] = reverseBitsTable[ ((byte *)&value)[3] ];
	return result;
}

typedef struct {
	lightVisDiskSlot_t  slots[32];
} lightVisDiskBucket_t;


/*
==================
R_SkyTracePassed

True when a light-cache trace reached the sky.
==================
*/
int R_SkyTracePassed( const trace_t *trace ) {
	if ( trace->startsolid )
		return ( trace->contents & 0x800 ) != 0;   /* started inside a sky brush (CONTENTS_SKY) */
	return trace->fraction == 1.0f               /* nothing hit */
			|| ( trace->surfaceFlags & 4 ) != 0;     /* stopped by a sky surface (SURF_SKY) */
}

/*
=====================
CM_IsBigStaticModel

A static model is "big" when its bounds span at least 64 in Z and 32 in X/Y.
=====================
*/
qboolean CM_IsBigStaticModel( const vec3_t mins, const vec3_t maxs ) {
	if ( maxs[2] - mins[2] < 64.0f )
		return qfalse;
	if ( maxs[1] - mins[1] < 32.0f )
		return qfalse;
	if ( maxs[0] - mins[0] < 32.0f )
		return qfalse;
	return qtrue;
}

/*
======================
R_LightCacheSkyTrace

Trace start->end; return 2 if it reached the sky, 0 otherwise.
======================
*/
char R_LightCacheSkyTrace( const float *start, const float *end ) {
	trace_t trace;

	CM_BoxTrace( &trace, start, end, vec3_origin, vec3_origin, 0, 0x2001, qfalse );
	if ( !R_SkyTracePassed( &trace ) )
		return 0;
	return 2;
}

/*
===================
R_LightCacheTrace

True when start->end is unobstructed (open line of sight).
===================
*/
int R_LightCacheTrace( const float *start, const float *end ) {
	trace_t trace;

	CM_BoxTrace( &trace, start, end, vec3_origin, vec3_origin, 0, 0x2001, qfalse );
	return !trace.startsolid && !(trace.fraction < 1.0f);
}

/*
==============================
R_SampleDiffuseSunVisibility

For a leaf that carries sun light, sky-trace a grid of rays from the point and
add up the ones that reach the sky in record->sunSamples.  Grid step/extent
scale with tr.diffuseSunSteps.
==============================
*/
void R_SampleDiffuseSunVisibility( lightVisSlot_t *record, const float *point, const float *unused, mnode_t *leaf ) {
	float step;
	float halfExtent;
	float x;
	float y;
	float start[3];
	float end[3];

	(void)unused;

	if ( !leaf->u.leaf.hasSunLight )
		return;

	step = 32768.0f;
	if ( tr.diffuseSunSteps > 3 )
		step = 16384.0f;
	halfExtent = (tr.diffuseSunSteps - 1) * (step * 0.5f);

	start[2] = point[2] + 0.1f;
	end[2]   = point[2] + 32768.0f;

	for ( y = -halfExtent; y <= halfExtent; y += step ) {
		start[1] = y * ( 0.02f / 32768.0f ) + point[1];
		end[1]   = y + point[1];
		for ( x = -halfExtent; x <= halfExtent; x += step ) {
			start[0] = x * ( 0.02f / 32768.0f ) + point[0];
			end[0]   = x + point[0];
			if ( R_LightCacheSkyTrace( start, end ) ) {
				record->mask |= 0x8000;
				record->sunSamples += 2;
			}
		}
	}
}

/*
=========================
R_SampleLightVisibility

Trace from a cache point to every light for its visibility mask.  The point is
occluded if it is in solid or the eye can't see it.  Returns the leaf.
=========================
*/
mnode_t *R_SampleLightVisibility( const float *point, lightVisSlot_t *record, int lightCount, dlight_t **lights, const float *eye ) {
	mnode_t *leaf;
	int      i;
	int      occluded;
	vec3_t   probe;
	vec3_t   skyEnd;

	record->mask = 0;
	record->sunSamples = 0;

	leaf = R_PointInLeaf( point );
	if ( (leaf->contents & 1) || leaf->u.leaf.cluster < 0 ) {
		occluded = 1;
	} else {
		occluded = 0;

		/* line of sight from the eye point toward the sample point */
		VectorSubtract( eye, point, probe );
		VectorNormalizeFast( probe );
		probe[0] = probe[0] * 0.01f + point[0];
		probe[1] = probe[1] * 0.01f + point[1];
		probe[2] = probe[2] * 0.01f + point[2];
		if ( CM_SightTrace( 0, eye, probe,
		                    vec3_origin, vec3_origin, 0, vec3_origin, 0x2001, qfalse, NULL ) )
			occluded = 1;
	}

	if ( !occluded ) {
		for ( i = 0; i < lightCount; ++i ) {
			dlight_t *light = lights[i];
			if ( light->position[3] == 0.0f ) {
				/* directional light: sample the sky along the light direction */
				probe[0]  = light->position[0] * 0.1f     + point[0];
				probe[1]  = light->position[1] * 0.1f     + point[1];
				probe[2]  = light->position[2] * 0.1f     + point[2];
				skyEnd[0] = light->position[0] * 32768.0f + point[0];
				skyEnd[1] = light->position[1] * 32768.0f + point[1];
				skyEnd[2] = light->position[2] * 32768.0f + point[2];
				if ( R_LightCacheSkyTrace( probe, skyEnd ) == 2 )
					record->mask |= 1 << i;
			} else {
				/* point light: trace toward the light position */
				VectorSubtract( light->position, point, probe );
				VectorNormalizeFast( probe );
				probe[0] = probe[0] * 0.1f + point[0];
				probe[1] = probe[1] * 0.1f + point[1];
				probe[2] = probe[2] * 0.1f + point[2];
				if ( R_LightCacheTrace( probe, light->position ) )
					record->mask |= 1 << i;
			}
		}
		R_SampleDiffuseSunVisibility( record, point, eye, leaf );
	}

	record->state = occluded ? 2 : 1;      /* 2 occluded, 1 visible */
	return leaf;
}

/*
=================
R_LightVisHash

Pack a grid cell (cluster, x, y, z) into a cache key (*key) and hash it into a bucket
index (*bucket).
=================
*/
void R_LightVisHash( int x, int y, int z, short cluster, int *key, int *bucket ) {
	int result;

	*key = cluster & 0xFFF | (((y << 10) | (x & 0x3FF)) << 12);
	result = (3137 * y - 3133 * x + reverse_bits( z )) & 0x1FFF;
	*bucket = result;
}


/*
=======================
R_GetCachedVisibility

The visibility mask of the lights at one grid cell, sampled and cached on a miss;
a full bucket loses its oldest slot.  Returns -1 when the point is occluded; the
diffuse-sun count is written through outSunSamples.
=======================
*/
int R_GetCachedVisibility(
		int x,
		int y,
		int z,
		int cluster,
		int lightCount,
		dlight_t **lights,
		const float *eye,
		byte *outSunSamples ) {
	int             key;
	int             hash;
	lightVisSlot_t *bucket;
	lightVisSlot_t *slot;
	int             remaining;
	float           point[3];

	R_LightVisHash( x, y, z, cluster, &key, &hash );
	bucket = viscache[hash].slots;

	slot = bucket;
	remaining = 32;
	do {
		if ( !slot->state )
			break;
		if ( slot->key == key ) {
			*outSunSamples = slot->sunSamples;
			goto found;
		}
		++slot;
		--remaining;
	} while ( remaining );

	if ( lightVisHist.history && lightVisHist.count < MAX_LIGHTVIS_HISTORY ) {
		lightVisHist.history[lightVisHist.count].x = x;
		lightVisHist.history[lightVisHist.count].y = y;
		lightVisHist.history[lightVisHist.count].z = z;
		VectorCopy( eye, lightVisHist.history[lightVisHist.count].point );
		R_SortedHistoryEntry( z, x, y, 1 );
		++lightVisHist.count;
	}

	++r_vc_numFills;
	if ( !remaining ) {
		/* bucket full: shift the first 31 slots up one and reuse the first */
		memmove( &viscache[hash].slots[1], bucket, 31 * sizeof( lightVisSlot_t ) );
		slot = bucket;
		++r_vc_numFlushes;
	} else {
		++r_vc_maxEntries;
		if ( r_vc_maxAssoc < 33 - remaining )
			r_vc_maxAssoc = 33 - remaining;
	}

	point[0] = (float)(32 * (x - 4096));
	point[1] = (float)(32 * (y - 4096));
	point[2] = (float)((z - 2048) << 6);
	slot->key = key;
	R_SampleLightVisibility( point, slot, lightCount, lights, eye );
	*outSunSamples = slot->sunSamples;

found:
	if ( slot->state == 1 )
		return slot->mask;
	return -1;
}

/*
====================
R_TransformDlights

Transforms the origins of an array of dlights.
Used by both the front end (for DlightBmodel) and
the back end (before doing the lighting calculation)
====================
*/
void R_TransformDlights( int count, dlight_t *dl, orientationr_t *orient ) {
	int    i;
	vec3_t temp;

	for ( i = 0; i < count; i++, dl++ ) {
		if ( dl->position[3] != 0.0f ) {
			VectorSubtract( dl->position, orient->origin, temp );
			dl->transformed[0] = DotProduct( temp, orient->axis[0] );
			dl->transformed[1] = DotProduct( temp, orient->axis[1] );
			dl->transformed[2] = DotProduct( temp, orient->axis[2] );
		} else {
			dl->transformed[0] = DotProduct( dl->position, orient->axis[0] );
			dl->transformed[1] = DotProduct( dl->position, orient->axis[1] );
			dl->transformed[2] = DotProduct( dl->position, orient->axis[2] );
		}
	}
}

/*
=================
R_DlightBmodel

Determine which dynamic lights may effect this bmodel
=================
*/
void R_DlightBmodel( bmodel_t *bmodel ) {
	int         i;
	int         j;
	dlight_t   *dl;
	int         mask;
	msurface_t *surf;

	R_TransformDlights( tr.refdef.num_dlights, tr.refdef.dlights, &tr.or );

	mask = 0;
	for ( i = 0; i < tr.refdef.num_dlights; ++i ) {
		dl = &tr.refdef.dlights[i];
		for ( j = 0; j < 3; ++j ) {
			if ( dl->transformed[j] - bmodel->bounds[1][j] > dl->radius )
				break;
			if ( bmodel->bounds[0][j] - dl->transformed[j] > dl->radius )
				break;
		}
		if ( j < 3 )
			continue;
		mask |= 1 << i;
	}

	tr.currentEntity->needDlights = mask;

	for ( i = 0; i < bmodel->numSurfaces; ++i ) {
		surf = bmodel->firstSurface + i;
		if ( *surf->data >= SF_TRIANGLES )
			((srfTriangles_t *)surf->data)->dlightBits = mask;
	}
}

/*
==================
R_ShowLeafLights

Draw a line to each light of the leaf the point is in, colored by whether it was
picked for the entity, and, at r_showLeafLights >= 4, the diffuse-sun sample grid.
==================
*/
void R_ShowLeafLights( const float *point, trRefEntity_t *entity ) {
	mnode_t      *leaf;
	int           i;
	int           k;
	dlight_t     *light;
	const float *color;
	float         step;
	float         halfExtent;
	float         x;
	float         y;
	float         dirEnd[3];
	float         start[3];
	trace_t       trace;

	if ( !tr.world )
		return;
	if ( !tr.world->nodes )
		return;

	if ( r_showLeafLights->integer == 3 ) {
		/* view-cone: only leaves roughly ahead of the camera */
		VectorSubtract( point, tr.refdef.vieworg, start );
		VectorNormalizeFast( start );
		if ( tr.refdef.viewaxis[0][2] * start[2]
		   + tr.refdef.viewaxis[0][1] * start[1]
		   + tr.refdef.viewaxis[0][0] * start[0] < 0.95f )
			return;
	}
	if ( r_showLeafLights->integer == 4 && VectorDistanceSquared( point, tr.refdef.vieworg ) > 9216.0f )
		return;

	leaf = R_PointInLeaf( point );
	if ( !leaf )
		return;

	for ( i = 0; i < leaf->u.leaf.lightCount; ++i ) {
		light = &tr.world->lights[tr.world->lightIndexes[i + leaf->u.leaf.firstLightIndex]];

		/* color by whether the world light was picked for the entity */
		color = colorRed;
		for ( k = 0; k < entity->lightCount; ++k ) {
			if ( entity->lights[k].light == light ) {
				color = colorGreen;
				break;
			}
		}

		if ( light->position[3] == 0.0f ) {
			/* directional: fixed-length ray along the light direction */
			color = ( color == colorGreen ) ? colorYellow : colorBlue;
			dirEnd[0] = light->position[0] * 1024.0f + point[0];
			dirEnd[1] = light->position[1] * 1024.0f + point[1];
			dirEnd[2] = light->position[2] * 1024.0f + point[2];
			R_AddDebugLine( point, dirEnd, color );
		} else {
			/* point light: draw to the light position */
			R_AddDebugLine( point, light->position, color );
		}
	}

	if ( r_showLeafLights->integer >= 4 && leaf->u.leaf.hasSunLight ) {
		step = 32768.0f;
		if ( tr.diffuseSunSteps > 3 )
			step = 16384.0f;
		halfExtent = (tr.diffuseSunSteps - 1) * (step * 0.5f);
		start[2]  = point[2] + 0.1f;
		dirEnd[2] = point[2] + 32768.0f;
		for ( y = -halfExtent; y <= halfExtent; y += step ) {
			start[1]  = y * ( 0.02f / 32768.0f ) + point[1];
			dirEnd[1] = y + point[1];
			for ( x = -halfExtent; x <= halfExtent; x += step ) {
				start[0]  = x * ( 0.02f / 32768.0f ) + point[0];
				dirEnd[0] = x + point[0];
				if ( R_LightCacheSkyTrace( start, dirEnd ) )
					R_AddDebugLine( start, dirEnd, colorOrange );
				else
					R_AddDebugLine( start, trace.endpos, colorLtGrey );
			}
		}
	}
}

/*
=====================
R_MaxLightIntensity

The intensity of a light at a point.
=====================
*/
double R_MaxLightIntensity( const dlight_t *light, const float *point ) {
	float intensity;
	float atten;
	float dx;
	float dy;
	float dz;
	float distSq;

	intensity = light->intensity;
	if ( tr.overbrightBits )
		intensity = intensity * (1 << tr.overbrightBits);

	if ( light->position[3] != 0.0f ) {               /* point light */
		atten = light->constantAttenuation;
		if ( light->linearAttenuation != 0.0f || light->quadraticAttenuation != 0.0f ) {
			dx = light->position[0] - point[0];
			dy = light->position[1] - point[1];
			dz = light->position[2] - point[2];
			distSq = dz * dz + dy * dy + dx * dx;

			atten = atten + distSq * light->quadraticAttenuation;
			if ( light->linearAttenuation != 0.0f )
				atten = atten + (float)(sqrt( distSq )) * light->linearAttenuation;
		}
		return intensity / atten;
	}
	return intensity;
}

/*
=================
R_MergeLights

When an entity has more lights than the hardware can do, keep the strongest ones
(see r_entLightCutoff) and merge the others into one directional light,
generatedLights[0].
=================
*/
void R_MergeLights( trRefEntity_t *entity, const float *point, float *intensity, const int *sortedIndex ) {
	dlight_t   *merged;
	int         lightCount;
	int         first;
	int         i;
	int         sunBiased;
	float       cutoff;
	vec3_t      dir[8];
	vec3_t      accum;

	lightCount = entity->lightCount;
	if ( lightCount <= tr.maxEntityLights )
		return;

	/* the brightest slot may be the sun sentinel (intensity == 1e19); anchor the
	 * cutoff on the brightest real light */
	first = ( intensity[sortedIndex[0]] == 1.0e19f ) ? 1 : 0;
	cutoff = intensity[sortedIndex[first]] * r_entLightCutoff->value;

	/* keep the strongest lights; the first slot at/below the cutoff starts the merge */
	for ( ++first; first < tr.maxEntityLights - 1; ++first ) {
		if ( intensity[sortedIndex[first]] <= cutoff )
			break;
	}

	VectorClear( accum );

	/* sum the intensity-weighted directions of the merged lights */
	for ( i = first; i < entity->lightCount; ++i ) {
		dlight_t *light = entity->lights[i].light;
		float     w;

		if ( light->position[3] == 0.0f ) {
			VectorCopy( light->position, dir[i] );
			if ( light->type == R_LIGHT_TYPE_SUN || light->type == R_LIGHT_TYPE_DIFFUSE_SUN ) {
				/* sun-type: back out the diffuse-sun term already folded into intensity. */
				intensity[sortedIndex[i]] -= (1 << tr.overbrightBits) * tr.world->diffuseSunIntensity
				                             * entity->diffuseSun;
			}
		} else {
			VectorSubtract( light->position, point, dir[i] );
			VectorNormalize( dir[i] );
		}

		w = intensity[sortedIndex[i]];
		accum[0] += w * dir[i][0];
		accum[1] += w * dir[i][1];
		accum[2] += w * dir[i][2];
	}
	VectorNormalize( accum );

	/* build the merged light's ambient / diffuse color */
	merged = entity->generatedLights;
	VectorClear( merged->ambient );
	VectorClear( merged->diffuse );
	VectorClear( merged->specular );

	for ( i = first; i < entity->lightCount; ++i ) {
		float ndotl = accum[0] * dir[i][0] + accum[2] * dir[i][2] + accum[1] * dir[i][1];
		float weight;

		if ( ndotl <= 0.0f ) {
			weight = 0.5f;
		} else {
			if ( entity->lights[i].light->type != R_LIGHT_TYPE_SUN && merged->type != R_LIGHT_TYPE_DIFFUSE_SUN )
				ndotl = ndotl * 0.8f;
			weight = tr.identityLight * intensity[sortedIndex[i]] * ndotl;
			merged->diffuse[0] += weight * entity->lights[i].light->color[0];
			merged->diffuse[1] += weight * entity->lights[i].light->color[1];
			merged->diffuse[2] += weight * entity->lights[i].light->color[2];
			weight = (1.0f - ndotl) * 0.5f;
		}

		weight = weight * (tr.identityLight * intensity[sortedIndex[i]]);
		merged->ambient[0] += weight * entity->lights[i].light->color[0];
		merged->ambient[1] += weight * entity->lights[i].light->color[1];
		merged->ambient[2] += weight * entity->lights[i].light->color[2];
	}

	/* finalize and append the merged directional light */
	merged->ambient[3]  = 1.0f;
	merged->diffuse[3]  = 1.0f;
	merged->specular[3] = 1.0f;
	VectorCopy( accum, merged->position );
	merged->constantAttenuation  = 1.0f;
	merged->linearAttenuation    = 0.0f;
	merged->quadraticAttenuation = 0.0f;
	merged->spotCutoff = 180.0f;

	entity->lightCount = first + 1;
	entity->lights[first].light = merged;
	entity->lights[first].scale = 1.0f;
}

/*
===============================
R_GetStaticLightContributions

The world's lights that reach a point, scaled by their visibility from the eight
corners of the light grid around it, and the diffuse-sun fraction.  Returns the
number of lights.
===============================
*/
int R_GetStaticLightContributions( const float *point, float *scales, float *diffuseSun, dlight_t **lights ) {
	mnode_t   *leaf;
	int        numLights;
	int        gridX;
	int        gridY;
	int        gridZ;
	float      weights[6];      /* x{0,1} y{2,3} z{4,5} trilinear weights */
	float      totalWeight;
	int        i;
	int        k;
	int        mode;
	byte sunByte;
	float      corner[3];       /* debug corner world position */
	float      boxA[3];
	float      boxB[3];
	float      probe[3];

	*diffuseSun = 0.0f;
	if ( !tr.world->nodes )
		return 0;

	leaf = R_PointInLeaf( point );
	if ( leaf->u.leaf.cluster < 0 ) {
		/* no light grid here: fall back to the world sun light, if any */
		dlight_t *sunLight = tr.world->sunLight;
		if ( sunLight ) {
			lights[0] = sunLight;
			scales[0] = 1.0f;
			*diffuseSun = 1.0f;
			return 1;
		}
		return 0;
	}

	if ( !leaf->u.leaf.lightCount && !leaf->u.leaf.hasSunLight )
		return 0;

	/* collect the leaf's lights */
	for ( numLights = 0; numLights < leaf->u.leaf.lightCount; ++numLights ) {
		lights[numLights] = &tr.world->lights[tr.world->lightIndexes[numLights + leaf->u.leaf.firstLightIndex]];
		scales[numLights] = 0.0f;
	}

	/* grid cell and trilinear weights (X/Y step 32, Z step 64) */
	gridX = FastFloor( point[0] - -131072.0f ) >> 5;
	weights[1] = (point[0] - -131072.0f) * 0.03125f - gridX;
	weights[0] = 1.0f - weights[1];
	gridY = FastFloor( point[1] - -131072.0f ) >> 5;
	weights[3] = (point[1] - -131072.0f) * 0.03125f - gridY;
	weights[2] = 1.0f - weights[3];
	gridZ = FastFloor( point[2] - -131072.0f ) >> 6;
	mode = r_showLeafLights->integer;
	weights[5] = (point[2] - -131072.0f) * 0.015625f - gridZ;
	weights[4] = 1.0f - weights[5];

	/* debug: outline the grid cell (mode 2 always, mode 3 within the view cone,
	 * any negative mode) */
	if ( mode == 2 || mode == 3 || mode < 0 ) {
		float cellMax[3];

		if ( mode == 3 ) {
			VectorSubtract( point, tr.refdef.vieworg, corner );
			VectorNormalizeFast( corner );
			if ( tr.refdef.viewaxis[0][2] * corner[2]
			   + tr.refdef.viewaxis[0][1] * corner[1]
			   + tr.refdef.viewaxis[0][0] * corner[0] < 0.95f )
				goto blend;
		}
		corner[0] = (float)(32 * (gridX - 4096));
		corner[1] = (float)(32 * (gridY - 4096));
		corner[2] = (float)((gridZ - 2048) << 6);
		cellMax[0] = corner[0] + 32.0f;
		cellMax[1] = corner[1] + 32.0f;
		cellMax[2] = corner[2] + 64.0f;
		R_AddDebugBox( corner, cellMax, colorWhite );
	}

	/* blend the eight surrounding grid corners */
blend:
	totalWeight = 0.0f;
	for ( i = 0; i < 8; ++i ) {
		int   zbit = (i >> 2) & 1;
		int   ybit = (i >> 1) & 1;
		int   xbit = i & 1;
		int   cornerX = gridX + xbit;
		int   visibility;
		float weight;

		visibility = R_GetCachedVisibility( cornerX, ybit + gridY, zbit + gridZ, leaf->u.leaf.cluster,
		                                    numLights, lights, point, &sunByte );
		mode = r_showLeafLights->integer;
		if ( mode < 0 ) {
			/* debug: world position of this corner and a +/-1 box */
			corner[0] = (float)(32 * cornerX) - 131072.0f;
			corner[1] = (float)(16 * ((i & 2) + 2 * gridY)) - 131072.0f;
			corner[2] = (float)(16 * ((i & 4) + 4 * gridZ)) - 131072.0f;
			boxA[0] = corner[0] - 1.0f;
			boxA[1] = corner[1] - 1.0f;
			boxA[2] = corner[2] - 1.0f;
			boxB[0] = corner[0] + 1.0f;
			boxB[1] = corner[1] + 1.0f;
			boxB[2] = corner[2] + 1.0f;
		}

		if ( visibility < 0 ) {
			if ( mode < 0 )
				R_AddDebugBox( boxA, boxB, colorRed );
		} else {
			weight = weights[2 + ybit] * weights[4 + zbit] * weights[0 + xbit];
			totalWeight = weight + totalWeight;
			*diffuseSun += sunByte * weight * tr.diffuseSunSampleScale;

			if ( !visibility ) {
				if ( r_showLeafLights->integer < 0 )
					R_AddDebugBox( boxA, boxB, colorBlue );
			} else {
				/* distribute the corner weight to each visible light */
				for ( k = 0; k < numLights; ++k ) {
					if ( (1 << k) & visibility ) {
						scales[k] += weight;
						if ( r_showLeafLights->integer < 0 ) {
							if ( lights[k]->position[3] != 0.0f ) {
								R_AddDebugLine( corner, lights[k]->position, colorGreen );
							} else {
								probe[0] = lights[k]->position[0] * 32768.0f + corner[0];
								probe[1] = lights[k]->position[1] * 32768.0f + corner[1];
								probe[2] = lights[k]->position[2] * 32768.0f + corner[2];
								R_AddDebugLine( corner, probe, colorYellow );
							}
						}
					}
				}
			}
		}
	}

	/* normalize weights / diffuse sun, or fall back to full lighting */
	if ( totalWeight < 0.98f ) {
		if ( totalWeight == 0.0f ) {
			if ( leaf->u.leaf.cluster < 0 ) {
				for ( k = 0; k < numLights; ++k )
					scales[k] = 1.0f;
				*diffuseSun = 1.0f;
			}
		} else {
			float invWeight = 1.0f / totalWeight;
			if ( *diffuseSun != 0.0f )
				*diffuseSun = invWeight * *diffuseSun;
			for ( k = 0; k < numLights; ++k ) {
				if ( scales[k] != 0.0f ) {
					if ( lights[k] == tr.world->sunLight )
						scales[k] = 1.0f - totalWeight + scales[k];    /* sun light: keep the uncovered remainder */
					else
						scales[k] = invWeight * scales[k];
				}
			}
		}
	}

	if ( leaf->u.leaf.hasSunLight ) {
		if ( *diffuseSun < 0.25f )
			*diffuseSun = 0.25f;
	}
	return numLights;
}


/*
===================
R_PickFinalLights

Choose the strongest 8 of an entity's lights: the static ones, the dynamic lights
in range and one or two lights for the diffuse sun (generatedLights[1..2]).
===================
*/
void R_PickFinalLights( trRefEntity_t *entity, const trRefdef_t *refdef, const float *point, int numLights,
                               float *lightScales, float diffuseSun, dlight_t **lightPtrs, int doMerge ) {
	dlight_t   *generated = entity->generatedLights;
	int         numSorted;
	int         k;
	int         insertAt;
	int         j;
	float       intensity;
	int         sortedIdx[8];      /* top-8 light indices, intensity-descending */
	float       intensities[49];   /* per-candidate attenuated intensity */

	entity->hasDynamicLights = 0;

	/* append the supplied in-range dynamic lights (within 2x radius) */
	if ( refdef ) {
		for ( k = 0; k < refdef->entityDlightCount; ++k ) {
			dlight_t *dl = &refdef->dlights[k];
			if ( VectorDistanceSquared( dl->position, point ) > dl->radius * dl->radius * 4.0f )
				continue;
			lightPtrs[numLights] = dl;
			lightScales[numLights] = 1.0f;
			++numLights;
			entity->hasDynamicLights = 1;
		}
	}

	/* inject synthetic sun light(s) for the diffuse-sun term */
	if ( diffuseSun != 0.0f && tr.world->diffuseSunIntensity != 0.0f && tr.diffuseSunQuality ) {
		if ( tr.diffuseSunQuality != 1 && numLights <= tr.maxEntityLights ) {
			/* soft sun: a bright up light plus a negative down fill */
			generated[1].type       = 8;
			VectorCopy( tr.world->diffuseSunColor, generated[1].color );
			generated[1].intensity  = tr.world->diffuseSunColor[3];
			generated[1].intensity  = tr.world->diffuseSunIntensity;
			generated[1].ambient[0] = tr.world->diffuseSunColor[0] * 0.75f;
			generated[1].ambient[1] = tr.world->diffuseSunColor[1] * 0.75f;
			generated[1].ambient[2] = tr.world->diffuseSunColor[2] * 0.75f;
			generated[1].ambient[3] = tr.world->diffuseSunColor[3] * 0.75f;
			generated[1].diffuse[0] = tr.world->diffuseSunColor[0] * 0.25f;
			generated[1].diffuse[1] = tr.world->diffuseSunColor[1] * 0.25f;
			generated[1].diffuse[2] = tr.world->diffuseSunColor[2] * 0.25f;
			generated[1].diffuse[3] = tr.world->diffuseSunColor[3] * 0.25f;
			generated[1].specular[0] = 0.0f;
			generated[1].specular[1] = 0.0f;
			generated[1].specular[2] = 0.0f;
			generated[1].specular[3] = 0.0f;
			generated[1].position[0] = 0.0f;
			generated[1].position[1] = 0.0f;
			generated[1].position[2] = 1.0f;
			generated[1].position[3] = 0.0f;
			generated[1].spotCutoff  = 180.0f;

			lightScales[numLights] = diffuseSun;
			lightPtrs[numLights] = &generated[1];
			++numLights;

			generated[2].type       = 8;
			VectorCopy( generated[1].color, generated[2].color );
			generated[2].intensity  = tr.world->diffuseSunIntensity * -0.25f;
			generated[2].ambient[0] = 0.0f;
			generated[2].ambient[1] = 0.0f;
			generated[2].ambient[2] = 0.0f;
			generated[2].ambient[3] = 0.0f;
			generated[2].diffuse[0] = tr.world->diffuseSunColor[0] * -0.25f;
			generated[2].diffuse[1] = tr.world->diffuseSunColor[1] * -0.25f;
			generated[2].diffuse[2] = tr.world->diffuseSunColor[2] * -0.25f;
			generated[2].diffuse[3] = tr.world->diffuseSunColor[3] * -0.25f;
			generated[2].specular[0] = 0.0f;
			generated[2].specular[1] = 0.0f;
			generated[2].specular[2] = 0.0f;
			generated[2].specular[3] = 0.0f;
			generated[2].position[0] = 0.0f;
			generated[2].position[1] = 0.0f;
			generated[2].position[2] = -1.0f;
			generated[2].position[3] = 0.0f;
			generated[2].spotCutoff  = 180.0f;

			lightScales[numLights] = diffuseSun;
			lightPtrs[numLights] = &generated[2];
			++numLights;
			diffuseSun = 0.0f;
		} else {
			/* single sun: one soft up-facing directional light */
			generated[1].type       = 8;
			VectorCopy( tr.world->diffuseSunColor, generated[1].color );
			generated[1].intensity  = tr.world->diffuseSunColor[3];
			generated[1].intensity  = tr.world->diffuseSunIntensity;
			generated[1].ambient[0] = tr.world->diffuseSunColor[0] * 0.5f;
			generated[1].ambient[1] = tr.world->diffuseSunColor[1] * 0.5f;
			generated[1].ambient[2] = tr.world->diffuseSunColor[2] * 0.5f;
			generated[1].ambient[3] = tr.world->diffuseSunColor[3] * 0.5f;
			generated[1].diffuse[0] = tr.world->diffuseSunColor[0] * 0.5f;
			generated[1].diffuse[1] = tr.world->diffuseSunColor[1] * 0.5f;
			generated[1].diffuse[2] = tr.world->diffuseSunColor[2] * 0.5f;
			generated[1].diffuse[3] = tr.world->diffuseSunColor[3] * 0.5f;
			generated[1].specular[0] = 0.0f;
			generated[1].specular[1] = 0.0f;
			generated[1].specular[2] = 0.0f;
			generated[1].specular[3] = 0.0f;
			generated[1].position[0] = 0.0f;
			generated[1].position[1] = 0.0f;
			generated[1].position[2] = 1.0f;
			generated[1].position[3] = 0.0f;
			generated[1].spotCutoff  = 180.0f;

			lightScales[numLights] = diffuseSun;
			lightPtrs[numLights] = &generated[1];
			++numLights;
			diffuseSun = 0.0f;
		}
	}

	/* rank candidates by attenuated intensity; keep the strongest 8 */
	numSorted = 0;
	for ( k = 0; k < numLights; ++k ) {
		if ( lightScales[k] == 0.0f )
			continue;

		if ( lightPtrs[k]->intensity >= 0.0f ) {
			intensity = R_MaxLightIntensity( lightPtrs[k], point ) * lightScales[k];
			intensities[k] = intensity;
			if ( lightPtrs[k]->type == R_LIGHT_TYPE_SUN || lightPtrs[k]->type == R_LIGHT_TYPE_DIFFUSE_SUN )
				intensities[k] = (float)(1 << tr.overbrightBits) * tr.world->diffuseSunIntensity * diffuseSun + intensity;
			if ( intensities[k] < r_minEntLightIntensity->value )
				continue;
		} else {
			intensities[k] = 1.0e19f;                 /* always-keep sentinel (world sun) */
		}

		for ( insertAt = 0; insertAt < numSorted; ++insertAt ) {
			if ( !(intensities[sortedIdx[insertAt]] > intensities[k]) )
				break;
		}

		if ( insertAt < 8 ) {
			if ( numSorted == 8 )
				numSorted = 7;
			for ( j = numSorted; j > insertAt; --j )
				sortedIdx[j] = sortedIdx[j - 1];
			sortedIdx[insertAt] = k;
			++numSorted;
		}
	}

	/* publish the picked lights on the entity */
	entity->lightCount = numSorted;
	for ( k = 0; k < numSorted; ++k ) {
		entity->lights[k].scale = lightScales[sortedIdx[k]];
		entity->lights[k].light = lightPtrs[sortedIdx[k]];
	}

	entity->diffuseSun = diffuseSun;
	if ( r_showLeafLights->integer > 0 )
		R_ShowLeafLights( point, entity );
	if ( doMerge )
		R_MergeLights( entity, point, intensities, sortedIdx );
}


/*
=================
R_PickLights

Pick the lights of an entity at a point, none with r_entFullbright.
=================
*/
void R_PickLights( const float *point, trRefEntity_t *entity, const trRefdef_t *refdef, int doMerge ) {
	int       numStatic;
	float     diffuseSun;
	dlight_t *lightPtrArray[49];
	float     scaleArray[49];

	if ( tr.world && tr.world->nodes && !r_entFullbright->integer ) {
		numStatic = R_GetStaticLightContributions( point, scaleArray, &diffuseSun, lightPtrArray );
		R_PickFinalLights( entity, refdef, point, numStatic,
		                   scaleArray, diffuseSun, lightPtrArray, doMerge );
	} else {
		entity->lightCount = 0;
	}
}


/*
=======================
R_SetupEntityLighting

Pick the entity's lights, once per frame, and for stencil shadows transform the
sun direction into its local frame.
=======================
*/
void R_SetupEntityLighting( trRefEntity_t *entity, const trRefdef_t *refdef ) {
	float point[3];
	float inverseAxis[9];

	if ( entity->lightingCalculated )
		return;

	entity->lightingCalculated = 1;
	if ( entity->e.renderfx & RF_LIGHTING_ORIGIN ) {
		VectorCopy( entity->e.lightingOrigin, point );
	} else {
		VectorCopy( entity->e.origin, point );
	}

	R_PickLights( point, entity, refdef, 1 );

	if ( r_shadows->integer == 2 ) {
		MatrixInverse( entity->e.axis[0], inverseAxis );
		entity->lightDir[0]  = tr.sunDirection[0] * inverseAxis[0];
		entity->lightDir[1]  = tr.sunDirection[0] * inverseAxis[1];
		entity->lightDir[2]  = tr.sunDirection[0] * inverseAxis[2];
		entity->lightDir[0] += tr.sunDirection[1] * inverseAxis[3];
		entity->lightDir[1] += tr.sunDirection[1] * inverseAxis[4];
		entity->lightDir[2] += tr.sunDirection[1] * inverseAxis[5];
		entity->lightDir[0] += tr.sunDirection[2] * inverseAxis[6];
		entity->lightDir[1] += tr.sunDirection[2] * inverseAxis[7];
		entity->lightDir[2] += tr.sunDirection[2] * inverseAxis[8];
	}
}


/*
============================
R_SetupStaticModelLighting

Like R_SetupEntityLighting, for static models, which have their static lights
precomputed.
============================
*/
void R_SetupStaticModelLighting( const trRefdef_t *refdef, trRefEntity_t *entity ) {
	renderer_static_model_t *lighting;
	float                    inverseAxis[9];

	if ( r_showLeafLights->integer < 0 ) {
		R_SetupEntityLighting( entity, refdef );
		return;
	}

	if ( !entity->lightingCalculated ) {
		lighting = entity->staticModelLighting;
		entity->lightingCalculated = 1;
		R_PickFinalLights( entity, refdef, entity->e.lightingOrigin, lighting->numLights,
		                   lighting->lightScales, lighting->diffuseSun, lighting->lights, 1 );
		if ( r_shadows->integer == 2 ) {
			MatrixInverse( entity->e.axis[0], inverseAxis );
			entity->lightDir[0]  = tr.sunDirection[0] * inverseAxis[0];
			entity->lightDir[1]  = tr.sunDirection[0] * inverseAxis[1];
			entity->lightDir[2]  = tr.sunDirection[0] * inverseAxis[2];
			entity->lightDir[0] += tr.sunDirection[1] * inverseAxis[3];
			entity->lightDir[1] += tr.sunDirection[1] * inverseAxis[4];
			entity->lightDir[2] += tr.sunDirection[1] * inverseAxis[5];
			entity->lightDir[0] += tr.sunDirection[2] * inverseAxis[6];
			entity->lightDir[1] += tr.sunDirection[2] * inverseAxis[7];
			entity->lightDir[2] += tr.sunDirection[2] * inverseAxis[8];
		}
	}
}


void R_VC_Stats_f( void ) {
	ri.Printf( PRINT_ALL, "light visibility cache performance:\n" );
	ri.Printf( PRINT_ALL, "%i entries used (%.1f%%)\n", r_vc_maxEntries, (float)r_vc_maxEntries * ( 100.0f / 262144.0f ) );
	ri.Printf( PRINT_ALL, "%i max associativity\n", r_vc_maxAssoc );
	ri.Printf( PRINT_ALL, "%i entries flushed\n", r_vc_numFlushes );
	ri.Printf( PRINT_ALL, "%i entries filled in at runtime instead of read from disk\n", r_vc_numFills );
}

/*
===========================
R_LightVisHistoryFilename

Build "<mapname>.vclog" from the loaded world's base name (up to the first
dot).
===========================
*/
void R_LightVisHistoryFilename( char *out ) {
	const char *name = tr.world->name;
	char       *dst = out;

	while ( *name && *name != '.' )
		*dst++ = *name++;
	*dst = 0;

	if ( strlen( out ) + 6 >= 0x40 )
		ri.Error( ERR_DROP, "\x15" "light vis cache log filename '%s.vclog' is too long\n", out );
	strcat( out, ".vclog" );
}

/*
=======================
R_InitLightVisHistory

Allocate the history.  With r_vc_makelog 2 it starts out as the recorded ".vclog"
file, whose points are cached again.
=======================
*/
void R_InitLightVisHistory( void ) {
	const lightVisHistory_t *fileData;
	byte        sunByte;
	dlight_t   *lightPtrs[15];
	char        filename[MAX_QPATH];
	int         size;
	int         count;
	int         i;
	int         j;
	int         cluster;
	int         numLights;
	mnode_t    *leaf;

	lightVisHist.count = 0;
	lightVisHist.sortedCount = 0;
	if ( r_vc_makelog->integer ) {
		lightVisHist.history = Z_MallocInternal( MAX_LIGHTVIS_HISTORY * sizeof( *lightVisHist.history ) );
		lightVisHist.sorted  = Z_MallocInternal( MAX_LIGHTVIS_HISTORY * sizeof( *lightVisHist.sorted ) );
		if ( r_vc_makelog->integer == 2 ) {
			R_LightVisHistoryFilename( filename );
			size = ri.FS_ReadFile( filename, (void **)&fileData );
			if ( !( (unsigned int)size % sizeof( lightVisHistory_t ) ) ) {
				if ( (unsigned int)size > 0x6000000 )
					size = 0x6000000;
				memcpy( lightVisHist.history, fileData, size );
				count = (unsigned int)size / sizeof( lightVisHistory_t );
				for ( i = 0; i < count; i++ ) {
					leaf = R_PointInLeaf( fileData[i].point );
					cluster = leaf->u.leaf.cluster;
					if ( cluster >= 0 ) {
						numLights = leaf->u.leaf.lightCount;
						for ( j = 0; j < numLights; j++ )
							lightPtrs[j] = &tr.world->lights[tr.world->lightIndexes[j + leaf->u.leaf.firstLightIndex]];
						R_GetCachedVisibility( fileData[i].x, fileData[i].y, fileData[i].z, cluster, numLights, lightPtrs, fileData[i].point, &sunByte );
					}
				}
			}
			ri.FS_FreeFile( (void *)fileData );
		}
	} else {
		lightVisHist.history = 0;
		lightVisHist.sorted  = 0;
	}
}


/*
=======================
R_SaveLightVisHistory

Write the recorded history to "<mapname>.vclog" and release the buffers.
=======================
*/
void R_SaveLightVisHistory( void ) {
	char filename[MAX_QPATH];

	if ( lightVisHist.history && tr.world ) {
		R_LightVisHistoryFilename( filename );
		ri.FS_WriteFile( filename, lightVisHist.history, lightVisHist.count * sizeof( lightVisHistory_t ) );
		Z_FreeInternal( lightVisHist.history );
		Z_FreeInternal( lightVisHist.sorted );
		memset( &lightVisHist, 0, sizeof( lightVisHist ) );
	}
}

/*
=============================
R_PrecalcLightVisCachePoint

Sample a grid point for the precompiled cache, with the diffuse sun at every step
count.  Points outside the world, already cached, or in a full bucket are skipped.
=============================
*/
void R_PrecalcLightVisCachePoint( int x, int y, int z, const float *eye, lightVisDiskBucket_t *cache ) {
	mnode_t           *leaf;
	int                cluster;
	lightVisDiskSlot_t *slot;
	int                j;
	int                numLights;
	int                key;
	int                bucket;
	int                probe;
	lightVisDiskSlot_t *entry;
	mnode_t           *sampledLeaf;
	lightVisSlot_t     sample;
	float              point[3];
	dlight_t          *lightPtrs[15];

	leaf = R_PointInLeaf( eye );
	cluster = leaf->u.leaf.cluster;
	if ( cluster < 0 )
		return;

	numLights = leaf->u.leaf.lightCount;
	for ( j = 0; j < numLights; j++ )
		lightPtrs[j] = &tr.world->lights[tr.world->lightIndexes[j + leaf->u.leaf.firstLightIndex]];

	R_LightVisHash( x, y, z, cluster, &key, &bucket );

	/* find an existing entry in the bucket, or the first free slot */
	probe = 0;
	slot = cache[bucket].slots;
	do {
		if ( !slot->state )
			goto fill;
		if ( slot->key == key )
			return;
		++probe;
		++slot;
	} while ( probe < 32 );
	return;   /* bucket full */

fill:
	point[0] = (float)(32 * (x - 4096));
	point[1] = (float)(32 * (y - 4096));
	tr.diffuseSunSteps = 1;
	point[2] = (float)((z - 2048) << 6);
	sampledLeaf = R_SampleLightVisibility( point, &sample, leaf->u.leaf.lightCount, lightPtrs, eye );

	entry = &cache[bucket].slots[probe];
	entry->key = key;
	entry->state = sample.state;
	entry->sunSamples[0] = sample.sunSamples;
	entry->mask = sample.mask;

	if ( leaf->u.leaf.hasSunLight ) {
		/* steps 2 to 5 */
		while ( ++tr.diffuseSunSteps <= 5 ) {
			if ( sample.state != 2 ) {
				sample.sunSamples = 0;
				R_SampleDiffuseSunVisibility( &sample, point, eye, sampledLeaf );
			}
			entry->sunSamples[tr.diffuseSunSteps - 1] = sample.sunSamples;
		}
	}
}

/*
========================
R_PrecalcLightVisCache

Offline: build the whole light-vis cache lump by replaying the recorded
history file point by point, then save it into the BSP.
========================
*/
void R_PrecalcLightVisCache( unsigned int *checksum ) {
	int   savedSteps;
	int   count;
	lightVisDiskBucket_t *cache;
	int   i;
	const lightVisHistory_t *fileData;
	char  filename[MAX_QPATH];
	int   size;

	if ( !tr.world->lightIndexCount )
		ri.Error( ERR_DROP, "\x15" "cannot precalculate light vis cache; no lights compiled into map '%s'\n", tr.world );

	R_LightVisHistoryFilename( filename );
	size = ri.FS_ReadFile( filename, (void **)&fileData );
	if ( size <= 0 )
		ri.Error( ERR_DROP, "\x15" "light vis cache file '%s' is missing or empty\n", filename );
	count = (unsigned int)size / sizeof( lightVisHistory_t );
	if ( (unsigned int)size % sizeof( lightVisHistory_t ) )
		ri.Error( ERR_DROP, "\x15" "light vis cache has funny size\n", filename );

	savedSteps = tr.diffuseSunSteps;
	cache = ri.Malloc( 3145728 );
	for ( i = 0; i < count; ++i )
		R_PrecalcLightVisCachePoint( fileData[i].x, fileData[i].y, fileData[i].z, fileData[i].point, cache );
	tr.diffuseSunSteps = savedSteps;

	ri.FS_FreeFile( (void *)fileData );
	ri.CM_SaveLump( 32, cache, 3145728, checksum );
	ri.Free( cache );
	if ( r_vc_compile->integer == 2 )
		ri.Cmd_ExecuteText( 0, "quit" );
	ri.Cvar_Set( "r_vc_compile", "0" );
}


/*
===============================
R_InitLightVisCacheFromBuffer

Fill the cache from a precompiled lump, with the sun samples for the current
diffuseSunSteps.
===============================
*/
int R_InitLightVisCacheFromBuffer( const lightVisDiskSlot_t *in, int size ) {
	lightVisSlot_t *out;
	int             i;
	int             assoc;

	if ( r_vc_makelog->integer || r_vc_compile->integer )
		return 1;
	if ( !in || size != 3145728 )
		return 1;

	r_vc_maxEntries = 0;
	r_vc_maxAssoc = 0;
	r_vc_numFlushes = 0;
	r_vc_numFills = 0;

	out = (lightVisSlot_t *)viscache;
	for ( i = 0; i < 0x40000; ++i ) {
		out[i].key = LittleLong( in[i].key );
		out[i].state = in[i].state;
		out[i].sunSamples = in[i].sunSamples[tr.diffuseSunSteps - 1];
		out[i].mask = LittleShort( in[i].mask );
		if ( out[i].state ) {
			++r_vc_maxEntries;
			assoc = i & 0x1F;
			if ( r_vc_maxAssoc <= assoc )
				r_vc_maxAssoc = assoc + 1;
		}
	}
	return 1;
}


/*
=========================
R_AddSortedHistoryEntry

Insert a {(x, y) key, z} pair into the sorted history array at index,
shifting the tail up.  Returns 0 when the array is full, 1 on success.
=========================
*/
int R_AddSortedHistoryEntry( const lightVisSortedEntry_t *entry, int index ) {
	if ( lightVisHist.sortedCount >= 0x400000 )
		return 0;
	memmove( &lightVisHist.sorted[index + 1],
	         &lightVisHist.sorted[index],
	         (lightVisHist.sortedCount - index) * sizeof( lightVisSortedEntry_t ) );
	lightVisHist.sorted[index] = *entry;
	++lightVisHist.sortedCount;
	return 1;
}

/*
======================
R_SortedHistoryEntry

Binary-search the sorted history for the {(x,y) key, z} entry.  insertMode controls
insertion on a miss: 1 inserts and returns the new slot, 2 inserts on a hit as
well.  Returns the found/inserted index, or -1.
======================
*/
int R_SortedHistoryEntry( int z, int x, int y, int insertMode ) {
	lightVisSortedEntry_t  entry;
	lightVisSortedEntry_t *sorted;
	int                    lo;
	int                    hi;
	int                    mid;
	int                    cmp;

	entry.u.pos.x = (short)x;
	entry.u.pos.y = (short)y;
	entry.z = (unsigned short)z;

	hi = lightVisHist.sortedCount - 1;
	lo = 0;
	while ( lo <= hi ) {
		mid = (lo + hi) >> 1;
		sorted = lightVisHist.sorted;
		cmp = entry.u.key - sorted[mid].u.key;
		if ( !cmp ) {
			cmp = (unsigned short)z - sorted[mid].z;
			if ( !cmp ) {
				if ( insertMode == 2 )
					R_AddSortedHistoryEntry( &entry, mid );
				return mid;
			}
		}
		if ( cmp < 0 )
			hi = mid - 1;
		else
			lo = mid + 1;
	}

	if ( insertMode && R_AddSortedHistoryEntry( &entry, lo ) )
		return lo;
	return -1;
}

/*
===========================
R_ShowLightVisCachePoints

Draw a "." at every grid point near the view that was recorded but not cached,
colored by its height.
===========================
*/

void R_ShowLightVisCachePoints( void ) {
	int           radius;
	int           centerX;
	int           centerY;
	int           centerZ;
	int           dz;
	int           dy;
	int           dx;
	const float *color;
	float         p[3];

	if ( !lightVisHist.history )
		return;

	radius = r_vc_showlog->integer;
	if ( radius <= 0 )
		return;

	centerX = FastRound( tr.viewParms.or.origin[0] - -131072.0f ) >> 5;
	centerY = FastRound( tr.viewParms.or.origin[1] - -131072.0f ) >> 5;
	centerZ = FastFloor( tr.viewParms.or.origin[2] - -131072.0f ) >> 6;

	p[0] = (float)(32 * (centerX - 4096));
	p[1] = (float)(32 * (centerY - 4096));
	p[2] = (float)((centerZ - 2048) << 6);

	for ( dz = -1; dz <= 1; ++dz ) {
		int gz = centerZ + dz;

		if ( gz < 0 || (gz << 6) > 0x80000 )
			continue;
		for ( dy = -radius; dy <= radius; ++dy ) {
			int y = centerY + dy;

			if ( y < 0 || (y << 5) > 0x80000 )
				continue;
			for ( dx = -radius; dx <= radius; ++dx ) {
				int x = centerX + dx;

				if ( x < 0 || (x << 5) > 0x80000 )
					continue;
				if ( R_SortedHistoryEntry( gz, x, y, 0 ) >= 0 )
					continue;

				p[0] = (float)(32 * (x - 4096));
				p[1] = (float)(32 * (y - 4096));
				p[2] = (float)((gz - 2048) << 6);
				if ( R_CullPointAndRadius( p, 0.0f ) )
					continue;

				color = ( dz == 0 || dz == 1 ) ? colorGreen : colorYellow;
				R_AddDebugString( p, color, 1.0f, "." );
			}
		}
	}
}
#ifndef SINGLEPLAYER

/*
====================
R_SwapLightShort
====================
*/
void R_SwapLightShort( void ) {
}

/*
====================
R_SwapLightLong
====================
*/
void R_SwapLightLong( void ) {
}
#endif
