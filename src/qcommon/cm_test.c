#include "cm_local.h"

int CM_PointLeafnum_r( const vec3_t p, int num ) {
	float d;
	cNode_t *node;
	cplane_t *plane;

	while ( num >= 0 ) {
		node = cm.nodes + num;
		plane = node->plane;

		if ( plane->type < 3 ) {
			d = p[plane->type] - plane->dist;
		} else {
			d = DotProduct( plane->normal, p ) - plane->dist;
		}

		if ( d < 0 ) {
			num = node->children[1];
		} else {
			num = node->children[0];
		}
	}

	return -1 - num;
}

int CM_PointLeafnum( const vec3_t p ) {
	return CM_PointLeafnum_r( p, 0 );
}

void CM_StoreLeafs( leafList_t *ll, int nodenum ) {
	int leafNum;

	leafNum = -1 - nodenum;

	if ( cm.leafs[leafNum].cluster != -1 ) {
		ll->lastLeaf = leafNum;
	}

	if ( ll->count >= ll->maxcount ) {
		ll->overflowed = qtrue;
		return;
	}
	ll->list[ll->count++] = leafNum;
}

void CM_StoreBrushes( leafList_t *ll, int nodenum ) {
	int i, k;
	cLeaf_t *leaf;
	int brushnum;
	cbrush_t *b;

	leaf = &cm.leafs[-1 - nodenum];

	for ( k = 0; k < leaf->numLeafBrushes; k++ ) {
		brushnum = cm.leafbrushes[leaf->firstLeafBrush + k];
		b = &cm.brushes[brushnum];

		if ( b->checkcount == cm.checkcount ) {
			continue;
		}
		b->checkcount = cm.checkcount;

		for ( i = 0; i < 3; i++ ) {
			if ( b->mins[i] >= ll->bounds[1][i] || b->maxs[i] <= ll->bounds[0][i] ) {
				break;
			}
		}
		if ( i != 3 ) {
			continue;
		}

		if ( ll->count >= ll->maxcount ) {
			ll->overflowed = qtrue;
			return;
		}
		( (cbrush_t **)ll->list )[ll->count++] = b;
	}
}

void CM_BoxLeafnums_r( leafList_t *ll, int nodenum ) {
	cplane_t *plane;
	cNode_t *node;
	int s;

	while ( nodenum >= 0 ) {
		node = &cm.nodes[nodenum];
		plane = node->plane;

		s = BoxOnPlaneSide( ll->bounds[0], ll->bounds[1], plane );
		if ( s == 1 ) {
			nodenum = node->children[0];
		} else if ( s == 2 ) {
			nodenum = node->children[1];
		} else {
			CM_BoxLeafnums_r( ll, node->children[0] );
			nodenum = node->children[1];
		}
	}

	ll->storeLeafs( ll, nodenum );
}

int CM_BoxLeafnums( const vec3_t mins, const vec3_t maxs,
					int *list, int listsize, int *lastLeaf ) {
	leafList_t ll;

	cm.checkcount++;

	VectorCopy( mins, ll.bounds[0] );
	VectorCopy( maxs, ll.bounds[1] );
	ll.count = 0;
	ll.maxcount = listsize;
	ll.list = list;
	ll.storeLeafs = CM_StoreLeafs;
	ll.lastLeaf = 0;
	ll.overflowed = qfalse;

	CM_BoxLeafnums_r( &ll, 0 );

	*lastLeaf = ll.lastLeaf;
	return ll.count;
}

int CM_BoxBrushes( const vec3_t mins, const vec3_t maxs,
				   cbrush_t **list, int listsize ) {
	leafList_t ll;

	cm.checkcount++;

	VectorCopy( mins, ll.bounds[0] );
	VectorCopy( maxs, ll.bounds[1] );
	ll.count = 0;
	ll.maxcount = listsize;
	ll.list = (int *)list;
	ll.storeLeafs = CM_StoreBrushes;
	ll.lastLeaf = 0;
	ll.overflowed = qfalse;

	CM_BoxLeafnums_r( &ll, 0 );

	return ll.count;
}

int CM_PointContents( const vec3_t p, clipHandle_t model ) {
	int leafnum;
	int i, k;
	int brushnum;
	cLeaf_t *leaf;
	cbrush_t *b;
	cbrushside_t *side;
	int contents;
	float d;

	if ( model ) {
		leaf = &CM_ClipHandleToModel( model )->leaf;
	} else {
		leafnum = CM_PointLeafnum_r( p, 0 );
		leaf = &cm.leafs[leafnum];
	}

	contents = 0;
	for ( k = 0; k < leaf->numLeafBrushes; k++ ) {
		brushnum = cm.leafbrushes[leaf->firstLeafBrush + k];
		b = &cm.brushes[brushnum];

		for ( i = 0; i < 3; i++ ) {
			if ( p[i] < b->mins[i] || p[i] > b->maxs[i] ) {
				goto next;
			}
		}

		side = b->sides;
		for ( i = b->numsides; i != 0; i--, side++ ) {
			d = DotProduct( side->plane->normal, p );
			if ( d > side->plane->dist ) {
				goto next;
			}
		}
		contents |= b->contents;
next:
		;
	}

	return contents;
}

int CM_TransformedPointContents( const vec3_t p, clipHandle_t model,
								 const vec3_t origin, const vec3_t angles ) {
	vec3_t p_l;
	vec3_t temp;
	vec3_t forward, right, up;

	VectorSubtract( p, origin, p_l );

	if ( model != BOX_MODEL_HANDLE
		 && ( angles[0] != 0.0f || angles[1] != 0.0f || angles[2] != 0.0f ) ) {
		AngleVectors( angles, forward, right, up );

		VectorCopy( p_l, temp );
		p_l[0] = DotProduct( temp, forward );
		p_l[1] = -DotProduct( temp, right );
		p_l[2] = DotProduct( temp, up );
	}

	return CM_PointContents( p_l, model );
}

byte *CM_ClusterPVS( int cluster ) {
	if ( cluster >= 0 && cluster < cm.numClusters && cm.vised ) {
		return cm.visibility + cluster * cm.clusterBytes;
	}
	return cm.visibility;
}

void CM_FloodArea_r( int areaNum, int floodnum ) {
	int i;
	cArea_t *area;
	const int *con;

	area = &cm.areas[areaNum];

	if ( area->floodvalid == cm.floodvalid ) {
		if ( area->floodnum == floodnum ) {
			return;
		}
		Com_Error( ERR_DROP, "\x15" "FloodArea_r: reflooded" );
	}

	area->floodnum = floodnum;
	area->floodvalid = cm.floodvalid;

	con = cm.areaPortals + areaNum * cm.numAreas;
	for ( i = 0; i < cm.numAreas; i++ ) {
		if ( con[i] > 0 ) {
			CM_FloodArea_r( i, floodnum );
		}
	}
}

void CM_FloodAreaConnections( void ) {
	int i;
	cArea_t *area;
	int floodnum;

	cm.floodvalid++;
	floodnum = 0;

	area = cm.areas;
	for ( i = 0; i < cm.numAreas; i++, area++ ) {
		if ( area->floodvalid == cm.floodvalid ) {
			continue;
		}
		floodnum++;
		CM_FloodArea_r( i, floodnum );
	}
}

void CM_AdjustAreaPortalState( int area1, int area2, qboolean open ) {
	if ( area1 < 0 || area2 < 0 ) {
		return;
	}

	if ( area1 >= cm.numAreas || area2 >= cm.numAreas ) {
		Com_Error( ERR_DROP, "\x15" "CM_ChangeAreaPortalState: bad area number" );
	}

	if ( open ) {
		cm.areaPortals[area1 * cm.numAreas + area2]++;
		cm.areaPortals[area2 * cm.numAreas + area1]++;
	} else if ( cm.areaPortals[area2 * cm.numAreas + area1] ) {
		cm.areaPortals[area1 * cm.numAreas + area2]--;
		if ( --cm.areaPortals[area2 * cm.numAreas + area1] < 0 ) {
			Com_Error( ERR_DROP, "\x15" "CM_AdjustAreaPortalState: negative reference count" );
		}
	}

	CM_FloodAreaConnections();
}

qboolean CM_AreasConnected( int area1, int area2 ) {
	if ( area1 < 0 || area2 < 0 ) {
		return qfalse;
	}
	return cm.areas[area1].floodnum == cm.areas[area2].floodnum;
}
