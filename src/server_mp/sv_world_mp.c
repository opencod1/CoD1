#include "server.h"
#include "../xanim/xanim_local.h"

#include <string.h>
#include <math.h>

#define MAX_TOTAL_ENT_LEAFS         128

#define GAME_DOBJ_CALC_POSE         13

#define SVF_USE_CLIP_BOUNDS         0x00000002
#define SVF_USE_MODEL_BOUNDS        0x00000004
#define SVF_DOBJ_BOUNDS_MASK        ( SVF_USE_CLIP_BOUNDS | SVF_USE_MODEL_BOUNDS )

#define GAME_DOBJ_CALC_POSE         13

typedef struct svOrientation_t {
	vec3_t axis[3];
	vec3_t origin;
} svOrientation_t;


clipHandle_t SV_ClipHandleForEntity( sharedEntity_t *gent ) {
	int index;

	if ( gent->r.bmodel ) {
		index = gent->s.index;
		if ( index < 0 || index >= CM_NumInlineModels() ) {
			Com_Error( ERR_DROP, "\x15" "CM_InlineModel: bad number" );
		}
		return index;
	}

	if ( gent->r.svFlags & SVF_CAPSULE ) {
		return CM_TempBoxModel( gent->r.mins, gent->r.maxs, gent->r.contents, qtrue );
	}
	return CM_TempBoxModel( gent->r.mins, gent->r.maxs, gent->r.contents, qfalse );
}

void SV_UnlinkEntity( sharedEntity_t *gent ) {
	svEntity_t *svEnt;

	svEnt = SV_SvEntityForGentity( gent );
	gent->r.linked = qfalse;
	CM_UnlinkEntity( svEnt );
}

/* snaps the angles that are all but whole numbers */
void SnapAngles( float *v ) {
	int i;
	float r;
	float delta;

	for ( i = 0 ; i < 3 ; i++ ) {
		r = FastRound( v[i] );
		delta = r - v[i];
		if ( delta * delta < ( 0.001f * 0.001f ) ) {
			v[i] = r;
		}
	}
}

/* the bounds of SVF_USE_CLIP_BOUNDS entities */
static vec3_t sv_defaultEntityClipMins = { -64.0f, -64.0f, -32.0f };
static vec3_t sv_defaultEntityClipMaxs = {  64.0f,  64.0f,  72.0f };

void SV_LinkEntity( sharedEntity_t *gent ) {
	svEntity_t *svEnt;
	DObj *dobj;
	int leafs[MAX_TOTAL_ENT_LEAFS];
	int lastLeaf;
	int num;
	int i, j, k;
	int area;
	int cluster;
	float radius;
	int packed;
	float *angles;

	svEnt = SV_SvEntityForGentity( gent );

	if ( gent->r.bmodel ) {
		gent->s.solid = 0x00FFFFFF;
	} else if ( gent->r.contents & 0x02000001 ) {
		i = (int)gent->r.maxs[0];
		if ( i < 1 ) {
			i = 1;
		} else if ( i > 255 ) {
			i = 255;
		}

		j = (int)( -gent->r.mins[2] );
		if ( j < 1 ) {
			j = 1;
		} else if ( j > 255 ) {
			j = 255;
		}

		k = (int)( gent->r.maxs[2] + 32.0f );
		if ( k < 1 ) {
			k = 1;
		} else if ( k > 255 ) {
			k = 255;
		}

		packed = ( ( ( k << 8 ) | j ) << 8 ) | i;
		gent->s.solid = packed;
	} else {
		gent->s.solid = 0;
	}

	angles = gent->r.currentAngles;
	SnapAngles( angles );

	if ( gent->r.bmodel
		 && ( angles[0] != 0.0f || angles[1] != 0.0f || angles[2] != 0.0f ) ) {
		radius = RadiusFromBounds( gent->r.mins, gent->r.maxs );

		for ( i = 0 ; i < 3 ; i++ ) {
			gent->r.absmin[i] = gent->r.currentOrigin[i] - radius;
			gent->r.absmax[i] = gent->r.currentOrigin[i] + radius;
		}
	} else {
		gent->r.absmin[0] = gent->r.mins[0] + gent->r.currentOrigin[0];
		gent->r.absmin[1] = gent->r.mins[1] + gent->r.currentOrigin[1];
		gent->r.absmin[2] = gent->r.mins[2] + gent->r.currentOrigin[2];
		gent->r.absmax[0] = gent->r.maxs[0] + gent->r.currentOrigin[0];
		gent->r.absmax[1] = gent->r.maxs[1] + gent->r.currentOrigin[1];
		gent->r.absmax[2] = gent->r.maxs[2] + gent->r.currentOrigin[2];
	}

	gent->r.absmin[0] -= 1.0f;
	gent->r.absmin[1] -= 1.0f;
	gent->r.absmin[2] -= 1.0f;
	gent->r.absmax[0] += 1.0f;
	gent->r.absmax[1] += 1.0f;
	gent->r.absmax[2] += 1.0f;

	svEnt->numClusters = 0;
	svEnt->lastCluster = 0;
	svEnt->areanum = -1;
	svEnt->areanum2 = -1;

	num = CM_BoxLeafnums( gent->r.absmin, gent->r.absmax, leafs,
						  MAX_TOTAL_ENT_LEAFS, &lastLeaf );
	if ( num == 0 ) {
		CM_UnlinkEntity( svEnt );
	} else {
		for ( i = 0 ; i < num ; i++ ) {
			area = CM_LeafArea( leafs[i] );
			if ( area == -1 ) {
				continue;
			}

			if ( svEnt->areanum == -1 || svEnt->areanum == area ) {
				svEnt->areanum = area;
				continue;
			}

			if ( svEnt->areanum2 != -1 && svEnt->areanum2 != area
				 && sv.state == SS_LOADING ) {
				Com_DPrintf( "Object %i touching 3 areas at %f %f %f\n",
							 gent->s.number, gent->r.absmin[0],
							 gent->r.absmin[1], gent->r.absmin[2] );
			}
			svEnt->areanum2 = area;
		}

		svEnt->numClusters = 0;
		for ( i = 0 ; i < num ; i++ ) {
			cluster = CM_LeafCluster( leafs[i] );
			if ( cluster == -1 ) {
				continue;
			}
			svEnt->clusternums[svEnt->numClusters] = cluster;
			svEnt->numClusters++;
			if ( svEnt->numClusters == MAX_ENT_CLUSTERS ) {
				break;
			}
		}

		if ( i != num ) {
			svEnt->lastCluster = CM_LeafCluster( lastLeaf );
		}

		gent->r.linked = qtrue;

		if ( !gent->r.contents ) {
			CM_UnlinkEntity( svEnt );
			return;
		}
		dobj = Com_GetServerDObj( gent->s.number );
		if ( dobj && ( gent->r.svFlags & SVF_DOBJ_BOUNDS_MASK ) ) {
			vec3_t linkMins, linkMaxs;

			/* CM_LinkEntity only looks at x and y */
			if ( gent->r.svFlags & SVF_USE_CLIP_BOUNDS ) {
				linkMins[0] = sv_defaultEntityClipMins[0] + gent->r.currentOrigin[0];
				linkMins[1] = sv_defaultEntityClipMins[1] + gent->r.currentOrigin[1];
				linkMaxs[0] = sv_defaultEntityClipMaxs[0] + gent->r.currentOrigin[0];
				linkMaxs[1] = sv_defaultEntityClipMaxs[1] + gent->r.currentOrigin[1];
			} else {
				DObjGetBounds( dobj, linkMins, linkMaxs );
				linkMins[0] += gent->r.currentOrigin[0];
				linkMins[1] += gent->r.currentOrigin[1];
				linkMaxs[0] += gent->r.currentOrigin[0];
				linkMaxs[1] += gent->r.currentOrigin[1];
			}
			CM_LinkEntity( svEnt, linkMins, linkMaxs );
		} else {
			CM_LinkEntity( svEnt, gent->r.absmin, gent->r.absmax );
		}
	}
}

int SV_PointContents( const vec3_t p, int passEntityNum, int contentmask ) {
	int touch[MAX_GENTITIES];
	sharedEntity_t   *hit;
	int i, num;
	int contents, c2;
	clipHandle_t clipHandle;

	contents = CM_PointContents( p, 0 );

	num = CM_AreaEntities( p, p, touch, MAX_GENTITIES, contentmask );

	for ( i = 0 ; i < num ; i++ ) {
		if ( touch[i] == passEntityNum ) {
			continue;
		}
		hit = SV_GentityNum( touch[i] );
		clipHandle = SV_ClipHandleForEntity( hit );

		c2 = CM_TransformedPointContents( p, clipHandle, hit->r.currentOrigin,
										  hit->r.currentAngles );

		contents |= c2;
	}

	return contents & contentmask;
}

/*
=========================
SV_EntityNumForSvEntity
=========================
*/
#define SV_EntityNumForSvEntity( svEnt )    ( (int)( ( svEnt ) - sv.svEntities ) )

void SV_ClipMoveToEntity( moveclip_t *clip, svEntity_t *entity ) {
	sharedEntity_t *touch;
	int entityNum;
	clipHandle_t clipHandle;
	const float *angles;
	trace_t trace;

	entityNum = SV_EntityNumForSvEntity( entity );
	touch = SV_GentityNum( entityNum );

	if ( !( clip->contentmask & touch->r.contents ) ) {
		return;
	}
	if ( clip->passEntityNum != ENTITYNUM_NONE ) {
		if ( entityNum == clip->passEntityNum ) {
			return;
		}
		if ( touch->r.ownerNum == clip->passEntityNum ) {
			return;
		}
		if ( touch->r.ownerNum == clip->passOwnerNum ) {
			return;
		}
	}

	clipHandle = SV_ClipHandleForEntity( touch );

	angles = touch->r.currentAngles;

	if ( !touch->r.bmodel ) {
		angles = vec3_origin;
	}

	trace.fraction = clip->trace.fraction;
	CM_TransformedBoxTrace( &trace, clip->start, clip->end,
							clip->mins, clip->maxs, clipHandle,
							clip->contentmask, touch->r.currentOrigin, angles,
							clip->capsule );

	if ( trace.fraction >= clip->trace.fraction ) {
		clip->trace.allsolid |= trace.allsolid;
		clip->trace.startsolid |= trace.startsolid;
		return;
	}

	trace.allsolid |= clip->trace.allsolid;
	trace.startsolid |= clip->trace.startsolid;
	trace.entityNum = (unsigned short)touch->s.number;
	clip->trace = trace;
}

void SV_PointTraceToEntity( pointtrace_t *clip, svEntity_t *entity ) {
	sharedEntity_t *touch;
	int entityNum;
	clipHandle_t clipHandle;
	const float *angles;
	DObj *obj;
	trace_t trace;
	vec3_t mins, maxs;
	vec3_t localStart, localEnd;
	svOrientation_t orient;
	DObjTrace dobjTrace;

	entityNum = SV_EntityNumForSvEntity( entity );
	touch = SV_GentityNum( entityNum );

	if ( !( clip->contentmask & touch->r.contents ) ) {
		return;
	}
	if ( clip->passEntityNum != ENTITYNUM_NONE ) {
		if ( entityNum == clip->passEntityNum ) {
			return;
		}
		if ( touch->r.ownerNum == clip->passEntityNum ) {
			return;
		}
		if ( touch->r.ownerNum == clip->passOwnerNum ) {
			return;
		}
	}

	obj = NULL;
	if ( clip->bLocational ) {
		obj = Com_GetServerDObj( touch->s.number );
	}

	if ( obj && ( touch->r.svFlags & SVF_DOBJ_BOUNDS_MASK ) ) {
		if ( touch->r.svFlags & SVF_USE_MODEL_BOUNDS ) {
			if ( !DObjHasContents( obj, clip->contentmask ) ) {
				return;
			}
			VectorCopy( touch->r.currentOrigin, orient.origin );
			DObjGetBounds( obj, mins, maxs );
			VectorAdd( mins, orient.origin, mins );
			VectorAdd( maxs, orient.origin, maxs );
		} else {
			VectorCopy( touch->r.currentOrigin, orient.origin );
			VectorAdd( sv_defaultEntityClipMins, orient.origin, mins );
			VectorAdd( sv_defaultEntityClipMaxs, orient.origin, maxs );
		}

		if ( CM_TraceBox( clip->start, clip->end, mins, maxs,
						  clip->trace.fraction ) ) {
			return;
		}

		VM_Call( vm, GAME_DOBJ_CALC_POSE, touch->s.number );

		AnglesToAxis( touch->r.currentAngles, orient.axis );
		MatrixTransposeTransformVector( clip->start, (float *)&orient, localStart );
		MatrixTransposeTransformVector( clip->end, (float *)&orient, localEnd );

		dobjTrace.fraction = clip->trace.fraction;
		if ( touch->r.svFlags & SVF_USE_MODEL_BOUNDS ) {
			DObjGeomTraceline( &dobjTrace, obj, localStart, localEnd,
								 clip->contentmask );
		} else {
			DObjTraceline( &dobjTrace, obj, localStart, localEnd,
							clip->priorityMap );
		}

		if ( dobjTrace.fraction >= clip->trace.fraction ) {
			clip->trace.allsolid |= dobjTrace.allsolid;
			clip->trace.startsolid |= dobjTrace.startsolid;
			return;
		}

		trace.fraction = dobjTrace.fraction;
		trace.startsolid = dobjTrace.startsolid;
		trace.surfaceFlags = dobjTrace.surfaceFlags;
		trace.partName = dobjTrace.partName;
		trace.partGroup = dobjTrace.partGroup;
		/* allsolid is not set on this path, and is ORed into below */
#if _MSC_VER > 1300
		trace.allsolid = 0;
#endif

		MatrixTransformVector( dobjTrace.normal, (float *)&orient, trace.normal );

		trace.endpos[0] = clip->start[0]
						  + ( clip->end[0] - clip->start[0] ) * trace.fraction;
		trace.endpos[1] = clip->start[1]
						  + ( clip->end[1] - clip->start[1] ) * trace.fraction;
		trace.endpos[2] = clip->start[2]
						  + ( clip->end[2] - clip->start[2] ) * trace.fraction;
	} else {
		clipHandle = SV_ClipHandleForEntity( touch );

		angles = touch->r.currentAngles;

		if ( !touch->r.bmodel ) {
			angles = vec3_origin;
		}

		trace.fraction = clip->trace.fraction;
		CM_TransformedBoxTrace( &trace, clip->start, clip->end,
								vec3_origin, vec3_origin, clipHandle,
								clip->contentmask, touch->r.currentOrigin, angles,
								qfalse );

		if ( trace.fraction >= clip->trace.fraction ) {
			clip->trace.allsolid |= trace.allsolid;
			clip->trace.startsolid |= trace.startsolid;
			return;
		}
	}

	trace.allsolid |= clip->trace.allsolid;
	trace.startsolid |= clip->trace.startsolid;
	trace.entityNum = (unsigned short)touch->s.number;
	trace.material = 0;
	trace.contents = touch->r.contents;
	clip->trace = trace;
}

qboolean SV_ClipSightToEntity( sightclip_t *clip, svEntity_t *entity ) {
	sharedEntity_t *touch;
	int entityNum;
	clipHandle_t clipHandle;
	const float *angles;

	entityNum = SV_EntityNumForSvEntity( entity );
	touch = SV_GentityNum( entityNum );

	if ( !( clip->contentmask & touch->r.contents ) ) {
		return 0;
	}
	if ( clip->passEntityNum != ENTITYNUM_NONE ) {
		if ( entityNum == clip->passEntityNum ) {
			return 0;
		}
		if ( touch->r.ownerNum == clip->passEntityNum ) {
			return 0;
		}
		if ( touch->r.ownerNum == clip->passEntityOwnerNum ) {
			return 0;
		}
	}
	if ( clip->passOwnerNum != ENTITYNUM_NONE ) {
		if ( entityNum == clip->passOwnerNum ) {
			return 0;
		}
		if ( touch->r.ownerNum == clip->passOwnerNum ) {
			return 0;
		}
		if ( touch->r.ownerNum == clip->passOwnerOwnerNum ) {
			return 0;
		}
	}

	clipHandle = SV_ClipHandleForEntity( touch );

	angles = touch->r.currentAngles;

	if ( !touch->r.bmodel ) {
		angles = vec3_origin;
	}

	if ( !CM_TransformedBoxSightTrace( 0, clip->start, clip->end,
									   clip->mins, clip->maxs, clipHandle,
									   clip->contentmask, touch->r.currentOrigin, angles,
									   clip->capsule ) ) {
		return 0;
	}
	return -1;
}

qboolean SV_PointSightTraceToEntity( sightpointtrace_t *clip, svEntity_t *entity ) {
	sharedEntity_t *touch;
	int entityNum;
	clipHandle_t clipHandle;
	const float *angles;

	entityNum = SV_EntityNumForSvEntity( entity );
	touch = SV_GentityNum( entityNum );

	if ( !( clip->contentmask & touch->r.contents ) ) {
		return 0;
	}
	if ( clip->passEntityNum != ENTITYNUM_NONE ) {
		if ( entityNum == clip->passEntityNum ) {
			return 0;
		}
		if ( touch->r.ownerNum == clip->passEntityNum ) {
			return 0;
		}
		if ( touch->r.ownerNum == clip->passEntityOwnerNum ) {
			return 0;
		}
	}
	if ( clip->passOwnerNum != ENTITYNUM_NONE ) {
		if ( entityNum == clip->passOwnerNum ) {
			return 0;
		}
		if ( touch->r.ownerNum == clip->passOwnerNum ) {
			return 0;
		}
		if ( touch->r.ownerNum == clip->passOwnerOwnerNum ) {
			return 0;
		}
	}

	clipHandle = SV_ClipHandleForEntity( touch );

	angles = touch->r.currentAngles;

	if ( !touch->r.bmodel ) {
		angles = vec3_origin;
	}

	if ( !CM_TransformedBoxSightTrace( 0, clip->start, clip->end,
									   vec3_origin, vec3_origin, clipHandle,
									   clip->contentmask, touch->r.currentOrigin, angles,
									   qfalse ) ) {
		return 0;
	}
	return -1;
}

void SV_Trace( trace_t *results, const vec3_t start, const vec3_t mins,
			   const vec3_t maxs, const vec3_t end, int passEntityNum,
			   int contentmask, qboolean capsule, qboolean locational,
			   const byte *priorityMap, qboolean staticmodels ) {
	trace_t trace;
	vec3_t v;

	if ( !mins ) {
		mins = vec3_origin;
	}
	if ( !maxs ) {
		maxs = vec3_origin;
	}

	memset( &trace, 0, sizeof( trace ) );
	CM_BoxTrace( &trace, start, end, mins, maxs, 0, contentmask, capsule );

	trace.entityNum = ENTITYNUM_WORLD;
	if ( trace.fraction == 1.0f ) {
		trace.entityNum = ENTITYNUM_NONE;
	}

	if ( trace.fraction == 0.0f ) {
		*results = trace;
		return;
	}

	if ( staticmodels ) {
		CM_PointTraceStaticModels( &trace, start, end, contentmask );
		if ( trace.fraction == 0.0f ) {
			*results = trace;
			return;
		}
	}

	if ( maxs[0] - mins[0] + maxs[1] - mins[1] + maxs[2] - mins[2] == 0.0f ) {
		pointtrace_t pclip;

		pclip.trace = trace;
		pclip.contentmask = contentmask;
		VectorCopy( start, pclip.start );
		VectorCopy( end, pclip.end );
		pclip.passEntityNum = passEntityNum;
		pclip.bLocational = locational;
		pclip.priorityMap = priorityMap;
		if ( passEntityNum == ENTITYNUM_NONE ) {
			pclip.passOwnerNum = -1;
		} else {
			pclip.passOwnerNum = SV_GentityNum( passEntityNum )->r.ownerNum;
			if ( pclip.passOwnerNum == ENTITYNUM_NONE ) {
				pclip.passOwnerNum = -1;
			}
		}

		CM_PointTraceToEntities( &pclip );

		*results = pclip.trace;
		return;
	} else {
		moveclip_t clip;

		clip.trace = trace;
		clip.contentmask = contentmask;
		clip.passEntityNum = passEntityNum;
		clip.capsule = capsule;
		if ( passEntityNum == ENTITYNUM_NONE ) {
			clip.passOwnerNum = -1;
		} else {
			clip.passOwnerNum = SV_GentityNum( passEntityNum )->r.ownerNum;
			if ( clip.passOwnerNum == ENTITYNUM_NONE ) {
				clip.passOwnerNum = -1;
			}
		}

		VectorSubtract( maxs, mins, clip.outerSize );
		VectorScale( clip.outerSize, 0.5f, clip.outerSize );
		VectorCopy( clip.outerSize, clip.maxs );
		VectorScale( clip.maxs, -1.0f, clip.mins );
		clip.outerSize[0] += 1.0f;
		clip.outerSize[1] += 1.0f;
		clip.outerSize[2] += 1.0f;

		VectorAdd( mins, maxs, v );
		VectorScale( v, 0.5f, v );
		VectorAdd( start, v, clip.start );
		VectorAdd( end, v, clip.end );

		CM_ClipMoveToEntities( &clip );

		if ( clip.trace.fraction < trace.fraction ) {
			VectorSubtract( end, start, v );
			VectorMA( start, clip.trace.fraction, v, clip.trace.endpos );
		}

		*results = clip.trace;
	}
}

void SV_SightTrace( int *hitOut, const vec3_t start, const vec3_t mins,
					const vec3_t maxs, const vec3_t end, int passEntityNum,
					int passOwnerNum, int contentmask, qboolean capsule ) {
	vec3_t v;

	if ( !mins ) {
		mins = vec3_origin;
	}
	if ( !maxs ) {
		maxs = vec3_origin;
	}

	*hitOut = CM_BoxSightTrace( *hitOut, start, end, mins, maxs, 0,
								contentmask, capsule );
	if ( *hitOut ) {
		return;
	}

	if ( maxs[0] - mins[0] + maxs[1] - mins[1] + maxs[2] - mins[2] == 0.0f ) {
		sightpointtrace_t pclip;

		pclip.contentmask = contentmask;
		VectorCopy( start, pclip.start );
		VectorCopy( end, pclip.end );
		pclip.passEntityNum = passEntityNum;
		pclip.passOwnerNum = passOwnerNum;
		if ( passEntityNum == ENTITYNUM_NONE ) {
			pclip.passEntityOwnerNum = -1;
		} else {
			pclip.passEntityOwnerNum = SV_GentityNum( passEntityNum )->r.ownerNum;
			if ( pclip.passEntityOwnerNum == ENTITYNUM_NONE ) {
				pclip.passEntityOwnerNum = -1;
			}
		}
		if ( passOwnerNum == ENTITYNUM_NONE ) {
			pclip.passOwnerOwnerNum = -1;
		} else {
			pclip.passOwnerOwnerNum = SV_GentityNum( passOwnerNum )->r.ownerNum;
			if ( pclip.passOwnerOwnerNum == ENTITYNUM_NONE ) {
				pclip.passOwnerOwnerNum = -1;
			}
		}

		*hitOut = CM_PointSightTraceToEntities( &pclip );
		return;
	} else {
		sightclip_t clip;

		clip.contentmask = contentmask;
		clip.passEntityNum = passEntityNum;
		clip.passOwnerNum = passOwnerNum;
		clip.capsule = capsule;
		if ( passEntityNum == ENTITYNUM_NONE ) {
			clip.passEntityOwnerNum = -1;
		} else {
			clip.passEntityOwnerNum = SV_GentityNum( passEntityNum )->r.ownerNum;
			if ( clip.passEntityOwnerNum == ENTITYNUM_NONE ) {
				clip.passEntityOwnerNum = -1;
			}
		}
		if ( passOwnerNum == ENTITYNUM_NONE ) {
			clip.passOwnerOwnerNum = -1;
		} else {
			clip.passOwnerOwnerNum = SV_GentityNum( passOwnerNum )->r.ownerNum;
			if ( clip.passOwnerOwnerNum == ENTITYNUM_NONE ) {
				clip.passOwnerOwnerNum = -1;
			}
		}

		VectorSubtract( maxs, mins, clip.outerSize );
		VectorScale( clip.outerSize, 0.5f, clip.outerSize );
		VectorCopy( clip.outerSize, clip.maxs );
		VectorScale( clip.maxs, -1.0f, clip.mins );
		clip.outerSize[0] += 1.0f;
		clip.outerSize[1] += 1.0f;
		clip.outerSize[2] += 1.0f;

		VectorAdd( mins, maxs, v );
		VectorScale( v, 0.5f, v );
		VectorAdd( start, v, clip.start );
		VectorAdd( end, v, clip.end );

		*hitOut = CM_ClipSightTraceToEntities( &clip );
	}
}

int SV_SightTraceToEntity( const vec3_t start, const vec3_t mins,
						   const vec3_t maxs, const vec3_t end,
						   int entityNum, int contentmask,
						   qboolean capsule ) {
	sharedEntity_t *touch;
	vec3_t boxMins;
	vec3_t boxMaxs;
	int i;
	clipHandle_t clipHandle;
	const float *origin, *angles;

	touch = SV_GentityNum( entityNum );

	if ( !( contentmask & touch->r.contents ) ) {
		return 0;
	}

	for ( i = 0 ; i < 3 ; i++ ) {
		if ( end[i] > start[i] ) {
			boxMins[i] = start[i] + mins[i] - 1.0f;
			boxMaxs[i] = end[i] + maxs[i] + 1.0f;
		} else {
			boxMins[i] = end[i] + mins[i] - 1.0f;
			boxMaxs[i] = start[i] + maxs[i] + 1.0f;
		}
	}

	if ( touch->r.absmin[0] > boxMaxs[0]
		 || touch->r.absmin[1] > boxMaxs[1]
		 || touch->r.absmin[2] > boxMaxs[2]
		 || touch->r.absmax[0] < boxMins[0]
		 || touch->r.absmax[1] < boxMins[1]
		 || touch->r.absmax[2] < boxMins[2] ) {
		return 0;
	}

	clipHandle = SV_ClipHandleForEntity( touch );

	origin = touch->r.currentOrigin;
	angles = touch->r.currentAngles;

	if ( !touch->r.bmodel ) {
		angles = vec3_origin;
	}

	if ( !CM_TransformedBoxSightTrace( 0, start, end, mins, maxs, clipHandle,
									   contentmask, origin, angles,
									   capsule ) ) {
		return 0;
	}
	return -1;
}
