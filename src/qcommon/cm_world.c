#ifdef SINGLEPLAYER
#include "server.h"
#else
#include "../server_mp/server.h"
#endif
#include "cm_local.h"
#include "../xanim/xanim_local.h"

static worldSector_t *CM_AllocWorldSector( const float mins[2],
										   const float maxs[2] ) {
	worldSector_t *sector;
	float size[2];
	int axis;

	sector = cm.freeSectors;
	if ( !sector ) {
		return NULL;
	}

	size[0] = maxs[0] - mins[0];
	size[1] = maxs[1] - mins[1];
	axis = ( size[0] <= size[1] );

	if ( size[axis] <= 512.0f ) {
		return NULL;
	}

	cm.freeSectors = sector->parent;
	sector->axis = axis;
	sector->dist = ( maxs[axis] + mins[axis] ) * 0.5f;
	sector->children[0] = &cm.listHeadNull;
	sector->children[1] = &cm.listHeadNull;

	return sector;
}

void CM_ClearWorld( void ) {
	clipHandle_t h;
	unsigned int i;

	h = CM_InlineModel( 0 );
	CM_ModelBounds( h, cm.worldMins, cm.worldMaxs );

	cm.freeSectors = &cm.pool[0];
	for ( i = 0; i < CM_MAX_WORLD_SECTORS - 1; i++ ) {
		cm.pool[i].parent = &cm.pool[i + 1];
	}
	cm.pool[CM_MAX_WORLD_SECTORS - 1].parent = NULL;

	{
		vec3_t size;

		VectorSubtract( cm.worldMaxs, cm.worldMins, size );
		cm.sectors.axis = size[0] <= size[1];
	}
	cm.sectors.dist = ( cm.worldMins[cm.sectors.axis] + cm.worldMaxs[cm.sectors.axis] ) * 0.5f;
	cm.sectors.children[0] = &cm.listHeadNull;
	cm.sectors.children[1] = &cm.listHeadNull;
}

void CM_UnlinkEntity( svEntity_t *ent ) {
	worldSector_t *sector;
	worldSector_t *parent;
	svEntity_t *scan;
	int contents;

	sector = ent->worldSector;
	if ( !sector ) {
		return;
	}

	ent->worldSector = NULL;

	if ( sector->entities == ent ) {
		sector->entities = ent->nextEntityInWorldSector;
	} else {
		scan = sector->entities;
		while ( scan->nextEntityInWorldSector != ent ) {
			scan = scan->nextEntityInWorldSector;
		}
		scan->nextEntityInWorldSector = ent->nextEntityInWorldSector;
	}

	while ( sector->entities == NULL &&
			sector->staticModels == NULL &&
			sector->children[0] == &cm.listHeadNull &&
			sector->children[1] == &cm.listHeadNull ) {
		sector->entityContents = 0;

		parent = sector->parent;
		if ( !parent ) {
			break;
		}

		sector->parent = cm.freeSectors;
		cm.freeSectors = sector;

		if ( parent->children[0] == sector ) {
			parent->children[0] = &cm.listHeadNull;
		} else {
			parent->children[1] = &cm.listHeadNull;
		}

		sector = parent;
	}

	for ( ; sector; sector = sector->parent ) {
		contents = sector->children[0]->entityContents |
				   sector->children[1]->entityContents;

		for ( scan = sector->entities; scan; scan = scan->nextEntityInWorldSector ) {
			contents |= SV_GEntityForSvEntity( scan )->r.contents;
		}

		sector->entityContents = contents;
	}
}

static void CM_SortNode( worldSector_t *node, const float mins[2],
						 const float maxs[2] ) {
	int axis;
	float dist;
	svEntity_t *prevEnt, *ent, *nextEnt;
	cmStaticModel_t *prevLink, *link, *nextLink;
	worldSector_t *child;

	axis = node->axis;
	dist = node->dist;

	prevEnt = NULL;
	ent = node->entities;
	while ( ent ) {
		if ( ent->linkmin[axis] > dist ) {
			child = node->children[0];
			if ( child == &cm.listHeadNull ) {
				child = CM_AllocWorldSector( mins, maxs );
				if ( !child ) {
					return;
				}
				node->children[0] = child;
				child->parent = node;
			}
		} else if ( ent->linkmax[axis] < dist ) {
			child = node->children[1];
			if ( child == &cm.listHeadNull ) {
				child = CM_AllocWorldSector( mins, maxs );
				if ( !child ) {
					return;
				}
				node->children[1] = child;
				child->parent = node;
			}
		} else {
			prevEnt = ent;
			ent = ent->nextEntityInWorldSector;
			continue;
		}

		nextEnt = ent->nextEntityInWorldSector;
		ent->worldSector = child;
		ent->nextEntityInWorldSector = child->entities;
		child->entities = ent;
		child->entityContents |= SV_GEntityForSvEntity( ent )->r.contents;

		if ( !prevEnt ) {
			node->entities = nextEnt;
		} else {
			prevEnt->nextEntityInWorldSector = nextEnt;
		}
		ent = nextEnt;
	}

	prevLink = NULL;
	link = node->staticModels;
	while ( link ) {
		if ( link->linkMins[axis] > dist ) {
			child = node->children[0];
			if ( child == &cm.listHeadNull ) {
				child = CM_AllocWorldSector( mins, maxs );
				if ( !child ) {
					return;
				}
				node->children[0] = child;
				child->parent = node;
			}
		} else if ( link->linkMaxs[axis] < dist ) {
			child = node->children[1];
			if ( child == &cm.listHeadNull ) {
				child = CM_AllocWorldSector( mins, maxs );
				if ( !child ) {
					return;
				}
				node->children[1] = child;
				child->parent = node;
			}
		} else {
			prevLink = link;
			link = link->next;
			continue;
		}

		nextLink = link->next;
		link->next = child->staticModels;
		child->staticModels = link;
		child->staticModelContents |= XModelGetContents( link->model );
		if ( link->isBig ) {
			child->sightStaticModelContents |= XModelGetContents( link->model );
		}

		if ( !prevLink ) {
			node->staticModels = nextLink;
		} else {
			prevLink->next = nextLink;
		}
		link = nextLink;
	}
}

void CM_LinkEntity( svEntity_t *ent, const vec3_t absmin,
					const vec3_t absmax ) {
	int contents;
	worldSector_t *sector;
	int axis;
	float dist;
	float sectorMins[2], sectorMaxs[2];
	qboolean stoppedAtNull;

	contents = SV_GEntityForSvEntity( ent )->r.contents;

	for ( ;; ) {
		sectorMins[0] = cm.worldMins[0];
		sectorMins[1] = cm.worldMins[1];
		sectorMaxs[0] = cm.worldMaxs[0];
		sectorMaxs[1] = cm.worldMaxs[1];
		sector = &cm.sectors;
		stoppedAtNull = qfalse;

		for ( ;; ) {
			sector->entityContents |= contents;
			axis = sector->axis;
			dist = sector->dist;

			if ( absmin[axis] > dist ) {
				sectorMins[axis] = dist;
				if ( sector->children[0] == &cm.listHeadNull ) {
					stoppedAtNull = qtrue;
					break;
				}
				sector = sector->children[0];
				continue;
			}

			if ( !( dist > absmax[axis] ) ) {
				break;
			}

			sectorMaxs[axis] = dist;
			if ( sector->children[1] == &cm.listHeadNull ) {
				stoppedAtNull = qtrue;
				break;
			}
			sector = sector->children[1];
		}

		if ( !stoppedAtNull && sector == ent->worldSector &&
			 ( ~contents & ent->linkcontents ) == 0 ) {
			ent->linkcontents = contents;
			ent->linkmin[0] = absmin[0];
			ent->linkmin[1] = absmin[1];
			ent->linkmax[0] = absmax[0];
			ent->linkmax[1] = absmax[1];
			return;
		}

		if ( ent->worldSector ) {
			if ( sector == ent->worldSector &&
				 ( ~contents & ent->linkcontents ) == 0 ) {
				break;
			}
			CM_UnlinkEntity( ent );
			continue;
		}

		ent->worldSector = sector;
		ent->nextEntityInWorldSector = sector->entities;
		sector->entities = ent;
		break;
	}

	ent->linkcontents = contents;
	ent->linkmin[0] = absmin[0];
	ent->linkmin[1] = absmin[1];
	ent->linkmax[0] = absmax[0];
	ent->linkmax[1] = absmax[1];
	CM_SortNode( sector, sectorMins, sectorMaxs );
}

void CM_LinkStaticModel( cmStaticModel_t *link ) {
	int contents;
	worldSector_t *sector;
	int axis;
	float dist;
	float sectorMins[2], sectorMaxs[2];
	int isBig;

	/* only big models are in the way of sight traces */
	do {
		if ( link->linkMaxs[2] - link->linkMins[2] < 64.0f ) {
			isBig = 0;
			break;
		}
		if ( link->linkMaxs[1] - link->linkMins[1] < 32.0f ) {
			isBig = 0;
			break;
		}
		if ( link->linkMaxs[0] - link->linkMins[0] < 32.0f ) {
			isBig = 0;
			break;
		}
		isBig = 1;
	} while ( 0 );
	link->isBig = isBig;

	contents = XModelGetContents( link->model );

	sectorMins[0] = cm.worldMins[0];
	sectorMins[1] = cm.worldMins[1];
	sectorMaxs[0] = cm.worldMaxs[0];
	sectorMaxs[1] = cm.worldMaxs[1];
	sector = &cm.sectors;

	for ( ;; ) {
		sector->staticModelContents |= contents;
		if ( link->isBig ) {
			sector->sightStaticModelContents |= contents;
		}

		axis = sector->axis;
		dist = sector->dist;

		if ( dist < link->linkMins[axis] ) {
			sectorMins[axis] = dist;
			if ( sector->children[0] == &cm.listHeadNull ) {
				break;
			}
			sector = sector->children[0];
		} else {
			if ( !( dist > link->linkMaxs[axis] ) ) {
				break;
			}
			sectorMaxs[axis] = dist;
			if ( sector->children[1] == &cm.listHeadNull ) {
				break;
			}
			sector = sector->children[1];
		}
	}

	link->next = sector->staticModels;
	sector->staticModels = link;
	CM_SortNode( sector, sectorMins, sectorMaxs );
}

typedef struct areaParms_t {
	int unused;
	const float     *mins;
	const float     *maxs;
	int             *list;
	int count;
	int maxcount;
	int contentmask;
	int unused2;
} areaParms_t;

static void CM_AreaEntities_r( worldSector_t *node, areaParms_t *ap ) {
	svEntity_t *ent;
	const sharedEntity_t *gent;
	const float *absmin;
	const float *absmax;

	if ( ( ap->contentmask & node->entityContents ) == 0 ) {
		return;
	}

	for ( ent = node->entities; ent; ent = ent->nextEntityInWorldSector ) {
		gent = SV_GEntityForSvEntity( ent );

		if ( ( ap->contentmask & gent->r.contents ) == 0 ) {
			continue;
		}

		absmin = gent->r.absmin;
		absmax = gent->r.absmax;

		if ( absmin[0] > ap->maxs[0] || absmax[0] < ap->mins[0] ||
			 absmin[1] > ap->maxs[1] || absmax[1] < ap->mins[1] ||
			 absmin[2] > ap->maxs[2] || absmax[2] < ap->mins[2] ) {
			continue;
		}

		if ( ap->count == ap->maxcount ) {
			Com_DPrintf( "CM_AreaEntities: MAXCOUNT\n" );
			return;
		}

		ap->list[ap->count] = ( int )( ent - sv.svEntities );
		ap->count++;
	}

	if ( ap->maxs[node->axis] > node->dist ) {
		CM_AreaEntities_r( node->children[0], ap );
	}
	if ( ap->mins[node->axis] < node->dist ) {
		CM_AreaEntities_r( node->children[1], ap );
	}
}

int CM_AreaEntities( const vec3_t mins, const vec3_t maxs, int *entityList,
					 int maxcount, int contentmask ) {
	areaParms_t ap;

	ap.mins = mins;
	ap.maxs = maxs;
	ap.list = entityList;
	ap.count = 0;
	ap.maxcount = maxcount;
	ap.contentmask = contentmask;

	CM_AreaEntities_r( &cm.sectors, &ap );

	return ap.count;
}

qboolean CM_TraceBox( const vec3_t start, const vec3_t end, const vec3_t mins,
					  const vec3_t maxs, float fraction ) {
	float leaveFrac, enterFrac, sign;
	const float *bounds;
	float d1, d2, denom;
	int axis;

	enterFrac = 0.0f;
	leaveFrac = fraction;
	sign = -1.0f;
	bounds = mins;

	for ( ;; ) {
		for ( axis = 0; axis < 3; axis++ ) {
			d1 = ( start[axis] - bounds[axis] ) * sign;
			d2 = ( end[axis] - bounds[axis] ) * sign;

			if ( d1 > 0.0f ) {
				if ( d2 > 0.0f ) {
					return qtrue;
				}
				denom = d1 - d2;
				if ( enterFrac * denom < d1 ) {
					enterFrac = d1 / denom;
					if ( enterFrac >= leaveFrac ) {
						return qtrue;
					}
				}
			} else if ( d2 > 0.0f ) {
				denom = d1 - d2;
				if ( leaveFrac * denom < d1 ) {
					leaveFrac = d1 / denom;
					if ( enterFrac >= leaveFrac ) {
						return qtrue;
					}
				}
			}
		}

		if ( sign == 1.0f ) {
			return qfalse;
		}
		sign = 1.0f;
		bounds = maxs;
	}
}

typedef struct pointStaticModelWork_t {
	trace_t trace;
	int contentmask;
	vec3_t start;
	vec3_t end;
} pointStaticModelWork_t;

static void CM_PointTraceStaticModels_r( pointStaticModelWork_t *work,
										 worldSector_t *node, float p1f,
										 float p2f, const vec3_t p1,
										 const vec3_t p2 ) {
	float d1, frac;
	float d2, midf;
	vec3_t mid;
	int side;
	cmStaticModel_t *link;

	if ( work->trace.fraction <= p1f ) {
		return;
	}
	if ( ( work->contentmask & node->staticModelContents ) == 0 ) {
		return;
	}

	d1 = ( float )p1[node->axis] - node->dist;
	d2 = p2[node->axis] - node->dist;

	if ( d1 >= 0.0f && d2 >= 0.0f ) {
		CM_PointTraceStaticModels_r( work, node->children[0], p1f, p2f,
									 p1, p2 );
	} else if ( d1 <= 0.0f && d2 <= 0.0f ) {
		CM_PointTraceStaticModels_r( work, node->children[1], p1f, p2f,
									 p1, p2 );
	} else {
		frac = d1 / ( d1 - d2 );
		midf = p1f + ( p2f - p1f ) * frac;
		mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac;
		mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac;
		mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac;

		side = ( d1 < 0.0f );
		CM_PointTraceStaticModels_r( work, node->children[side], p1f, midf,
									 p1, mid );
		CM_PointTraceStaticModels_r( work, node->children[1 - side], midf,
									 p2f, mid, p2 );
	}

	for ( link = node->staticModels; link; link = link->next ) {
		if ( ( XModelGetContents( link->model ) &
			   work->contentmask ) == 0 ) {
			continue;
		}
		if ( CM_TraceBox( work->start, work->end, link->linkMins,
						  link->linkMaxs, work->trace.fraction ) ) {
			continue;
		}
		CM_TraceStaticModel( link, &work->trace, work->start, work->end,
							 work->contentmask );
	}
}

void CM_PointTraceStaticModels( trace_t *results, const vec3_t start,
								const vec3_t end, int contentmask ) {
	vec3_t delta; pointStaticModelWork_t work; unsigned int *clear; int i;

	clear=(unsigned int *)&work.trace; for ( i=0;i<sizeof( work.trace )/sizeof( *clear );i++ )clear[i]=0;
	work.trace.fraction = results->fraction;
	work.contentmask = contentmask;
	VectorCopy( start, work.start );
	VectorCopy( end, work.end );

	CM_PointTraceStaticModels_r( &work, &cm.sectors, 0.0f,
								 work.trace.fraction, work.start, work.end );

	if ( work.trace.fraction < results->fraction ) {
		delta[0]=end[0]-start[0]; delta[1]=end[1]-start[1]; delta[2]=end[2]-start[2];
		work.trace.endpos[0] = start[0] +
							   delta[0] * work.trace.fraction;
		work.trace.endpos[1] = start[1] +
							   delta[1] * work.trace.fraction;
		work.trace.endpos[2] = start[2] +
							   delta[2] *
							   work.trace.fraction;
		*results = work.trace;
	}
}

static void CM_ClipMoveToEntities_r( moveclip_t *clip, worldSector_t *node,
									 float p1f, float p2f, const vec3_t p1,
									 const vec3_t p2 ) {
	int axis;
	float d1, d2, offset, midf;
	vec3_t mid;
	int side;
	svEntity_t *touch;

	if ( clip->trace.fraction <= p1f ) {
		return;
	}
	if ( ( clip->contentmask & node->entityContents ) == 0 ) {
		return;
	}

	axis = node->axis;
	d1 = p1[axis] - node->dist;
	d2 = p2[axis] - node->dist;
	offset = clip->outerSize[axis];

	if ( d1 >= offset && d2 >= offset ) {
		CM_ClipMoveToEntities_r( clip, node->children[0], p1f, p2f, p1, p2 );
	} else if ( d1 <= -offset && d2 <= -offset ) {
		CM_ClipMoveToEntities_r( clip, node->children[1], p1f, p2f, p1, p2 );
	} else {
		/*
		 * the move straddles the split: the near side gets it up to frac,
		 * the far side from frac2 on
		 */
		float idist, frac;
		float frac2;

		if ( d1 < d2 ) {
			side = 1;
			idist = 1.0f / ( d1 - d2 );
			frac2 = ( d1 + offset ) * idist;
			frac = ( d1 - offset ) * idist;
		} else if ( d1 > d2 ) {
			side = 0;
			idist = 1.0f / ( d1 - d2 );
			frac2 = ( d1 - offset ) * idist;
			frac = ( d1 + offset ) * idist;
		} else {
			side = 0;
			frac = 1.0f;
			frac2 = 0.0f;
		}

		if ( frac > 1.0f ) {
			frac = 1.0f;
		}
		midf = p1f + ( float )( p2f - p1f ) * frac;
		mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac;
		mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac;
		mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac;

		CM_ClipMoveToEntities_r( clip, node->children[side], p1f, midf,
								 p1, mid );

		if ( frac2 < 0.0f ) {
			frac2 = 0.0f;
		}
		midf = p1f + ( float )( p2f - p1f ) * frac2;
		mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac2;
		mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac2;
		mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac2;

		CM_ClipMoveToEntities_r( clip, node->children[1 - side], midf, p2f,
								 mid, p2 );
	}

	for ( touch = node->entities; touch; touch = touch->nextEntityInWorldSector ) {
		SV_ClipMoveToEntity( clip, touch );
	}
}

void CM_ClipMoveToEntities( moveclip_t *clip ) {
	CM_ClipMoveToEntities_r( clip, &cm.sectors, 0.0f,
							 clip->trace.fraction, clip->start, clip->end );
}

static qboolean CM_ClipSightTraceToEntities_r( sightclip_t *clip,
											   worldSector_t *node,
											   float p1f, float p2f,
											   const vec3_t p1,
											   const vec3_t p2 ) {
	int axis;
	float d1, d2, offset, midf;
	int side;
	qboolean result;
	svEntity_t *touch;

	if ( ( clip->contentmask & node->entityContents ) == 0 ) {
		return qfalse;
	}

	axis = node->axis;
	d1 = p1[axis] - node->dist;
	d2 = p2[axis] - node->dist;
	offset = clip->outerSize[axis];

	if ( d1 >= offset && d2 >= offset ) {
		result = CM_ClipSightTraceToEntities_r( clip, node->children[0],
											   p1f, p2f, p1, p2 );
		if ( result ) {
			return result;
		}
	} else if ( d1 <= -offset && d2 <= -offset ) {
		result = CM_ClipSightTraceToEntities_r( clip, node->children[1],
											   p1f, p2f, p1, p2 );
		if ( result ) {
			return result;
		}
	} else {
		/*
		 * the move straddles the split: the near side gets it up to frac,
		 * the far side from frac2 on
		 */
		float idist, frac;
		float frac2;
		vec3_t mid;

		if ( d1 < d2 ) {
			side = 1;
			idist = 1.0f / ( d1 - d2 );
			frac2 = ( d1 + offset ) * idist;
			frac = ( d1 - offset ) * idist;
		} else if ( d1 > d2 ) {
			side = 0;
			idist = 1.0f / ( d1 - d2 );
			frac2 = ( d1 - offset ) * idist;
			frac = ( d1 + offset ) * idist;
		} else {
			side = 0;
			frac = 1.0f;
			frac2 = 0.0f;
		}

		if ( frac > 1.0f ) {
			frac = 1.0f;
		}
		midf = p1f + ( float )( p2f - p1f ) * frac;
		mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac;
		mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac;
		mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac;

		result = CM_ClipSightTraceToEntities_r( clip, node->children[side],
											   p1f, midf, p1, mid );
		if ( result ) {
			return result;
		}

		if ( frac2 < 0.0f ) {
			frac2 = 0.0f;
		}
		midf = p1f + ( float )( p2f - p1f ) * frac2;
		mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac2;
		mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac2;
		mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac2;

		result = CM_ClipSightTraceToEntities_r( clip, node->children[1 - side],
											   midf, p2f, mid, p2 );
		if ( result ) {
			return result;
		}
	}

	for ( touch = node->entities; touch; touch = touch->nextEntityInWorldSector ) {
		result = SV_ClipSightToEntity( clip, touch );
		if ( result ) {
			return result;
		}
	}

	return qfalse;
}

qboolean CM_ClipSightTraceToEntities( sightclip_t *clip ) {
	return CM_ClipSightTraceToEntities_r( clip, &cm.sectors, 0.0f, 1.0f,
										  clip->start, clip->end );
}

static void CM_PointTraceToEntities_r( pointtrace_t *clip, worldSector_t *node,
									   float p1f, float p2f, const vec3_t p1,
									   const vec3_t p2 ) {
	float d1, frac;
	float d2, midf;
	vec3_t mid;
	int side;
	svEntity_t *touch;

	if ( clip->trace.fraction <= p1f ) {
		return;
	}
	if ( ( clip->contentmask & node->entityContents ) == 0 ) {
		return;
	}

	d1 = ( float )p1[node->axis] - node->dist;
	d2 = p2[node->axis] - node->dist;

	if ( d1 >= 0.0f && d2 >= 0.0f ) {
		CM_PointTraceToEntities_r( clip, node->children[0], p1f, p2f, p1, p2 );
	} else if ( d1 <= 0.0f && d2 <= 0.0f ) {
		CM_PointTraceToEntities_r( clip, node->children[1], p1f, p2f, p1, p2 );
	} else {
		frac = d1 / ( d1 - d2 );
		midf = p1f + ( p2f - p1f ) * frac;
		mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac;
		mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac;
		mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac;

		side = ( d1 < 0.0f );
		CM_PointTraceToEntities_r( clip, node->children[side], p1f, midf,
								   p1, mid );
		CM_PointTraceToEntities_r( clip, node->children[1 - side], midf, p2f,
								   mid, p2 );
	}

	for ( touch = node->entities; touch; touch = touch->nextEntityInWorldSector ) {
		SV_PointTraceToEntity( clip, touch );
	}
}

void CM_PointTraceToEntities( pointtrace_t *clip ) {
	CM_PointTraceToEntities_r( clip, &cm.sectors, 0.0f,
							   clip->trace.fraction, clip->start, clip->end );
}

static qboolean CM_PointSightTraceToEntities_r( sightpointtrace_t *clip,
												worldSector_t *node,
												float p1f, float p2f,
												const vec3_t p1,
												const vec3_t p2 ) {
	float d1, frac;
	float d2, midf;
	vec3_t mid;
	int side;
	qboolean result;
	svEntity_t *touch;

	if ( ( clip->contentmask & node->entityContents ) == 0 ) {
		return qfalse;
	}

	d1 = ( float )p1[node->axis] - node->dist;
	d2 = p2[node->axis] - node->dist;

	if ( d1 >= 0.0f && d2 >= 0.0f ) {
		result = CM_PointSightTraceToEntities_r( clip, node->children[0],
												 p1f, p2f, p1, p2 );
		if ( result ) {
			return result;
		}
	} else if ( d1 <= 0.0f && d2 <= 0.0f ) {
		result = CM_PointSightTraceToEntities_r( clip, node->children[1],
												 p1f, p2f, p1, p2 );
		if ( result ) {
			return result;
		}
	} else {
		/*
		 * the line crosses the split: the near side gets it up to mid, the
		 * far side from there on
		 */
		frac = d1 / ( d1 - d2 );
		midf = p1f + ( p2f - p1f ) * frac;
		mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac;
		mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac;
		mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac;

		side = ( d1 < 0.0f );
		result = CM_PointSightTraceToEntities_r( clip, node->children[side],
												 p1f, midf, p1, mid );
		if ( result ) {
			return result;
		}
		result = CM_PointSightTraceToEntities_r( clip,
												 node->children[1 - side],
												 midf, p2f, mid, p2 );
		if ( result ) {
			return result;
		}
	}

	for ( touch = node->entities; touch; touch = touch->nextEntityInWorldSector ) {
		result = SV_PointSightTraceToEntity( clip, touch );
		if ( result ) {
			return result;
		}
	}

	return qfalse;
}

qboolean CM_PointSightTraceToEntities( sightpointtrace_t *clip ) {
	return CM_PointSightTraceToEntities_r( clip, &cm.sectors, 0.0f, 1.0f,
										   clip->start, clip->end );
}

typedef struct sightStaticModelWork_t {
	int contentmask;
	vec3_t start;
	vec3_t end;
} sightStaticModelWork_t;

static qboolean CM_SightTraceStaticModels_r( sightStaticModelWork_t *work,
											 worldSector_t *node, float p1f,
											 float p2f, const vec3_t p1,
											 const vec3_t p2 ) {
	float d1, frac;
	float d2, midf;
	vec3_t mid;
	int side;
	cmStaticModel_t *link;
	trace_t trace;

	if ( ( work->contentmask & node->sightStaticModelContents ) == 0 ) {
		return qtrue;
	}

	d1 = ( float )p1[node->axis] - node->dist;
	d2 = p2[node->axis] - node->dist;

	if ( d1 >= 0.0f && d2 >= 0.0f ) {
		if ( !CM_SightTraceStaticModels_r( work, node->children[0], p1f, p2f,
										   p1, p2 ) ) {
			return qfalse;
		}
	} else if ( d1 <= 0.0f && d2 <= 0.0f ) {
		if ( !CM_SightTraceStaticModels_r( work, node->children[1], p1f, p2f,
										   p1, p2 ) ) {
			return qfalse;
		}
	} else {
		frac = d1 / ( d1 - d2 );
		midf = p1f + ( p2f - p1f ) * frac;
		mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac;
		mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac;
		mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac;

		side = ( d1 < 0.0f );
		if ( !CM_SightTraceStaticModels_r( work, node->children[side], p1f,
										   midf, p1, mid ) ) {
			return qfalse;
		}
		if ( !CM_SightTraceStaticModels_r( work, node->children[1 - side],
										   midf, p2f, mid, p2 ) ) {
			return qfalse;
		}
	}

	trace.fraction = 1.0f;
	for ( link = node->staticModels; link; link = link->next ) {
		if ( !link->isBig ) {
			continue;
		}
		if ( ( work->contentmask &
			   XModelGetContents( link->model ) ) == 0 ) {
			continue;
		}
		if ( CM_TraceBox( work->start, work->end, link->linkMins,
						  link->linkMaxs, 1.0f ) ) {
			continue;
		}

		CM_TraceStaticModel( link, &trace, work->start, work->end,
							 work->contentmask );
		if ( trace.fraction != 1.0f ) {
			return qfalse;
		}
	}

	return qtrue;
}

qboolean CM_SightTraceStaticModels( const vec3_t start, const vec3_t end,
									int contentmask ) {
	sightStaticModelWork_t work;

	work.contentmask = contentmask;
	VectorCopy( start, work.start );
	VectorCopy( end, work.end );

	return CM_SightTraceStaticModels_r( &work, &cm.sectors, 0.0f, 1.0f,
										work.start, work.end ) != 0;
}

cplane_t *CM_GetPlaneNum( int num ) {
	return &cm.planes[num];
}
