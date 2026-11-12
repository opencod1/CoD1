/*
 * tr_marks.c -- polygon projection on the world polygons
 */

#include "../qcommon/qcommon.h"
#include "tr_local.h"


#define SURF_NOMARKS	0x20

/* mnode_t::cellIndex sentinels for the BSP walk in R_BoxSurfaces_r */
#define MNODE_INTERNAL	(-2)	/* internal (decision) node */
#define MNODE_NO_CELL	(-1)	/* leaf with no cell */

static vec3_t bestnormal;
static float bestdist;


#define MAX_VERTS_ON_POLY	64
#define MARK_CLIP_SIDES		2	/* clip ping-pong buffers */
#define MAX_MARK_SURFACES	4096	/* R_BoxSurfaces_r's limit */
#define MARK_EXTRA_PLANES	2	/* near + far projection planes */
#define MARK_SHADER_USAGE	9	/* R_FindShader usage arg */

#define MARK_SIDE_FRONT	0
#define MARK_SIDE_BACK	1
#define MARK_SIDE_ON	2

#define BOX_SIDE_FRONT	1	/* BoxOnPlaneSide: box entirely in front of plane */
#define BOX_SIDE_BACK	2	/* box entirely behind plane */


/*
=======================
R_ChopPolyBehindPlane

Clip inPoints against a plane, keeping the front side.

Out must have space for two more vertexes than in
=======================
*/
static void R_ChopPolyBehindPlane( int numInPoints, const markVert_t *inPoints, int *numOutPoints,
                                   markVert_t *outPoints, const vec3_t normal, float dist, float epsilon ) {
	float			dists[MAX_VERTS_ON_POLY + 4];
	int			sides[MAX_VERTS_ON_POLY + 4];
	int			counts[3];
	float			dot;
	int			i, j;
	const markVert_t	*p1, *p2;
	markVert_t		*clip;
	float			d;

	/* don't clip if it might overflow */
	if ( numInPoints >= MAX_VERTS_ON_POLY - 2 ) {
		*numOutPoints = 0;
		return;
	}

	counts[MARK_SIDE_FRONT] = counts[MARK_SIDE_BACK] = counts[MARK_SIDE_ON] = 0;

	for ( i = 0 ; i < numInPoints ; i++ ) {
		dot = inPoints[i].xyz[2] * normal[2] + inPoints[i].xyz[0] * normal[0]
		    + normal[1] * inPoints[i].xyz[1];
		dot -= dist;
		dists[i] = dot;
		if ( dot > epsilon ) {
			sides[i] = MARK_SIDE_FRONT;
		} else if ( dot < -epsilon ) {
			sides[i] = MARK_SIDE_BACK;
		} else {
			sides[i] = MARK_SIDE_ON;
		}
		counts[sides[i]]++;
	}
	sides[i] = sides[0];
	dists[i] = dists[0];

	*numOutPoints = 0;

	if ( !counts[MARK_SIDE_FRONT] ) {
		return;
	}
	if ( !counts[MARK_SIDE_BACK] ) {
		*numOutPoints = numInPoints;
		memcpy( outPoints, inPoints, numInPoints * sizeof( *outPoints ) );
		return;
	}

	for ( i = 0 ; i < numInPoints ; i++ ) {
		p1 = &inPoints[i];
		clip = &outPoints[*numOutPoints];

		if ( sides[i] == MARK_SIDE_ON ) {
			clip->xyz[0] = p1->xyz[0];
			clip->xyz[1] = p1->xyz[1];
			clip->xyz[2] = p1->xyz[2];
			clip->lightmapCoords[0] = p1->lightmapCoords[0];
			clip->lightmapCoords[1] = p1->lightmapCoords[1];
			( *numOutPoints )++;
			continue;
		}

		if ( sides[i] == MARK_SIDE_FRONT ) {
			clip->xyz[0] = p1->xyz[0];
			clip->xyz[1] = p1->xyz[1];
			clip->xyz[2] = p1->xyz[2];
			clip->lightmapCoords[0] = p1->lightmapCoords[0];
			clip->lightmapCoords[1] = p1->lightmapCoords[1];
			( *numOutPoints )++;
			clip = &outPoints[*numOutPoints];
		}

		if ( sides[i + 1] == MARK_SIDE_ON || sides[i + 1] == sides[i] ) {
			continue;
		}

		/* generate a split point */
		p2 = &inPoints[( i + 1 ) % numInPoints];

		d = dists[i] - dists[i + 1];
		if ( d == 0 ) {
			dot = 0;
		} else {
			dot = dists[i] / d;
		}

		for ( j = 0 ; j < 3 ; j++ ) {
			clip->xyz[j] = (float)( p1->xyz[j] + dot * ( p2->xyz[j] - p1->xyz[j] ) );
		}
		for ( j = 0 ; j < 2 ; j++ ) {
			clip->lightmapCoords[j] = (float)( p1->lightmapCoords[j]
				+ dot * ( p2->lightmapCoords[j] - p1->lightmapCoords[j] ) );
		}
		( *numOutPoints )++;
	}
}


/*
======================
R_AABBTreeSurfaces_r

Recursively gather the mark surfaces of one cell's AABB tree that overlap the
mark box, skipping nomarks shaders and bounds-rejecting each surface.
======================
*/
static void R_AABBTreeSurfaces_r( const dpvsAabbTree_t *tree, const vec3_t mins, const vec3_t maxs,
                                  msurface_t **surfaces, int maxSurfaces, int *numSurfaces ) {
	int	i;

	if ( tree->maxs[0] < mins[0] || tree->mins[0] > maxs[0]
	  || tree->maxs[1] < mins[1] || tree->mins[1] > maxs[1]
	  || tree->maxs[2] < mins[2] || tree->mins[2] > maxs[2] ) {
		return;
	}

	if ( tree->childCount != 0 ) {
		for ( i = 0 ; i < tree->childCount ; i++ ) {
			R_AABBTreeSurfaces_r( &tree->children[i], mins, maxs,
			                      surfaces, maxSurfaces, numSurfaces );
		}
		return;
	}

	for ( i = 0 ; i < tree->surfaceCount ; i++ ) {
		const srfTriangles_t	*data;

		if ( *numSurfaces >= maxSurfaces ) {
			break;
		}

		if ( ( tree->surfaces[i].shader->surfaceFlags & SURF_NOMARKS ) != 0 ) {
			continue;
		}

		data = (const srfTriangles_t *)tree->surfaces[i].data;
		if ( data->bounds[1][0] < mins[0] || data->bounds[0][0] > maxs[0]
		  || data->bounds[1][1] < mins[1] || data->bounds[0][1] > maxs[1]
		  || data->bounds[1][2] < mins[2] || data->bounds[0][2] > maxs[2] ) {
			continue;
		}

		surfaces[( *numSurfaces )++] = &tree->surfaces[i];
	}
}


/*
=================
R_CellSurfaces

Visit one world cell once per view: gather the overlapping mark surfaces of
its cull groups (with a linear duplicate check), then its AABB tree.
=================
*/
static void R_CellSurfaces( dpvsCell_t *cell, const vec3_t mins, const vec3_t maxs,
                            msurface_t **surfaces, int maxSurfaces, int *numSurfaces ) {
	int	i, j, k;

	if ( cell->markViewCount == tr.viewCount ) {
		return;
	}
	cell->markViewCount = tr.viewCount;

	for ( i = 0 ; i < cell->cullGroupCount ; i++ ) {
		const dpvsCullGroup_t	*group = cell->cullGroups[i];

		if ( group->maxs[0] < mins[0] || group->mins[0] > maxs[0]
		  || group->maxs[1] < mins[1] || group->mins[1] > maxs[1]
		  || group->maxs[2] < mins[2] || group->mins[2] > maxs[2] ) {
			continue;
		}

		for ( j = 0 ; j < group->surfaceCount ; j++ ) {
			msurface_t		*surf;
			const srfTriangles_t	*data;

			if ( *numSurfaces >= maxSurfaces ) {
				break;
			}

			if ( ( group->surfaces[j].shader->surfaceFlags & SURF_NOMARKS ) != 0 ) {
				continue;
			}

			surf = &group->surfaces[j];
			data = (const srfTriangles_t *)surf->data;
			if ( data->bounds[1][0] < mins[0] || data->bounds[0][0] > maxs[0]
			  || data->bounds[1][1] < mins[1] || data->bounds[0][1] > maxs[1]
			  || data->bounds[1][2] < mins[2] || data->bounds[0][2] > maxs[2] ) {
				continue;
			}

			for ( k = 0 ; k < *numSurfaces ; k++ ) {
				if ( surfaces[k] == surf ) {
					break;
				}
			}
			if ( k == *numSurfaces ) {
				surfaces[*numSurfaces] = surf;
				( *numSurfaces )++;
			}
		}
	}

	R_AABBTreeSurfaces_r( cell->aabbTree, mins, maxs, surfaces, maxSurfaces, numSurfaces );
}


/*
=================
R_BoxSurfaces_r

Descend the BSP against the mark box and hand each reached cell to
R_CellSurfaces.
=================
*/
static void R_BoxSurfaces_r( mnode_t *node, const vec3_t mins, const vec3_t maxs,
                             msurface_t **surfaces, int maxSurfaces, int *numSurfaces ) {
	while ( node->cellIndex == MNODE_INTERNAL ) {
		int	s = BoxOnPlaneSide( mins, maxs, node->u.node.plane );

		if ( s == BOX_SIDE_FRONT ) {
			node = node->u.node.children[0];
			continue;
		}
		if ( s != BOX_SIDE_BACK ) {
			R_BoxSurfaces_r( node->u.node.children[0], mins, maxs,
			                 surfaces, maxSurfaces, numSurfaces );
		}
		node = node->u.node.children[1];
	}

	if ( node->cellIndex != MNODE_NO_CELL ) {
		R_CellSurfaces( &tr.world->cells[node->cellIndex], mins, maxs,
		                surfaces, maxSurfaces, numSurfaces );
	}
}


/*
===================
R_AddMarkFragment

Chop one triangle against all the projection planes and, if anything
survives, copy the result into the point buffer as one fragment.
===================
*/
static qboolean R_AddMarkFragment( markVert_t clipPoints[MARK_CLIP_SIDES][MAX_VERTS_ON_POLY],
                                   int numClipPoints, int numPlanes,
                                   const vec3_t *normals, const float *dists,
                                   int maxPoints, polyVert_t *pointBuffer,
                                   markFragment_t *fragment,
                                   const vec3_t mins, const vec3_t maxs ) {
	int	pingPong = 0;
	int	i;

	(void)mins;
	(void)maxs;

	for ( i = 0 ; i < numPlanes ; i++ ) {
		R_ChopPolyBehindPlane( numClipPoints, clipPoints[pingPong], &numClipPoints,
		                       clipPoints[!pingPong], normals[i], dists[i], 0.5f );
		pingPong ^= 1;
		if ( numClipPoints == 0 ) {
			return qfalse;
		}
	}

	if ( numClipPoints > maxPoints ) {
		return qfalse;
	}

	fragment->numPoints = numClipPoints;
	for ( i = 0 ; i < numClipPoints ; i++ ) {
		const markVert_t	*src = &clipPoints[pingPong][i];
		polyVert_t		*dst = &pointBuffer[i];

		dst->xyz[0] = src->xyz[0];
		dst->xyz[1] = src->xyz[1];
		dst->xyz[2] = src->xyz[2];
		dst->lightmap[0] = src->lightmapCoords[0];
		dst->lightmap[1] = src->lightmapCoords[1];
	}

	return qtrue;
}


/*
==================
RE_MarkFragments

Project the polygon points (extruded along projectionAxis[0]) onto the
world surfaces it overlaps, returning the resulting fragments.
==================
*/
int RE_MarkFragments( int numPoints, const vec3_t *points,
                              const vec3_t projectionOrigin, const vec3_t projectionAxis[3],
                              float projectionRadius, int maxPoints, polyVert_t *pointBuffer,
                              int maxFragments, markFragment_t *fragmentBuffer, qhandle_t hShader ) {
	msurface_t	*surfaces[MAX_MARK_SURFACES];
	markVert_t	clipPoints[MARK_CLIP_SIDES][MAX_VERTS_ON_POLY];
	vec3_t		normals[MAX_VERTS_ON_POLY + MARK_EXTRA_PLANES];
	float		dists[MAX_VERTS_ON_POLY + MARK_EXTRA_PLANES];
	vec3_t		mins, maxs;
	int		numsurfaces;
	int		numPlanes;
	int		returnedPoints;
	int		returnedFragments;
	shader_t	*shader;
	int		shaderHandle;
	int		i, j, k;
	vec3_t		v1;
	qboolean	oldMapping = qfalse;

	tr.viewCount++;

	for ( i = 0 ; i < numPoints ; i++ ) {
		vec3_t	temp;
		VectorCopy( points[i], temp );
	}

	bestnormal[0] = -projectionAxis[0][0];
	bestnormal[1] = -projectionAxis[0][1];
	bestnormal[2] = -projectionAxis[0][2];
	bestdist = 0.0f;

	ClearBounds( mins, maxs );
	for ( i = 0 ; i < numPoints ; i++ ) {
		vec3_t	temp;

		AddPointToBounds( points[i], mins, maxs );
		VectorMA( points[i], projectionRadius, projectionAxis[0], temp );
		AddPointToBounds( temp, mins, maxs );
		VectorMA( points[i], projectionRadius * -20.0f, projectionAxis[0], temp );
		AddPointToBounds( temp, mins, maxs );
	}

	if ( numPoints > MAX_VERTS_ON_POLY ) {
		numPoints = MAX_VERTS_ON_POLY;
	}

	/* one bounding plane per polygon edge */
	for ( i = 0 ; i < numPoints ; i++ ) {
		VectorSubtract( points[( i + 1 ) % numPoints], points[i], v1 );

		CrossProduct( v1, projectionAxis[0], normals[i] );
		VectorNormalize( normals[i] );

		dists[i] = DotProduct( normals[i], points[i] );
	}

	/* near and far projection planes */
	VectorCopy( projectionAxis[0], normals[numPoints] );
	dists[numPoints] = DotProduct( normals[numPoints], points[0] ) - projectionRadius * ( 1 + oldMapping * 10 );
	VectorCopy( projectionAxis[0], normals[numPoints + 1] );
	VectorInverse( normals[numPoints + 1] );
	dists[numPoints + 1] = DotProduct( normals[numPoints + 1], points[0] ) - projectionRadius * ( 1 + oldMapping * 10 );

	numPlanes = numPoints + MARK_EXTRA_PLANES;

	numsurfaces = 0;
	R_BoxSurfaces_r( tr.world->nodes, mins, maxs, surfaces, MAX_MARK_SURFACES, &numsurfaces );

	returnedPoints = 0;
	returnedFragments = 0;

	VectorInverse( bestnormal );

	shader = R_GetShaderByHandle( hShader );

	for ( i = 0 ; i < numsurfaces ; i++ ) {
		srfTriangles_t	*surf;
		shader_t	*fragmentShader;
		vec3_t		*positions;
		float		( *lightmapCoords )[2];
		int		baseIndex;

		surf = (srfTriangles_t *)surfaces[i]->data;

		if ( surf->surfaceType < SF_TRIANGLES ) {
			continue;
		}

		/* the indices are absolute; rebase the vertex arrays through indexes[0] */
		baseIndex = surf->indexes[0];
		positions = surf->positions - baseIndex;
		lightmapCoords = surf->lightmapCoords - baseIndex;

		if ( shader != tr.defaultShader
		  && surfaces[i]->shader->lightmapIndex >= 0 ) {
			fragmentShader = R_FindShader( shader->name,
			                                               surfaces[i]->shader->lightmapIndex,
			                                               1, MARK_SHADER_USAGE );
		} else {
			fragmentShader = shader;
		}
		shaderHandle = fragmentShader->index;

		for ( k = 0 ; k < surf->numIndexes ; k += 3 ) {
			vec3_t			v2, normal;
			markFragment_t		*mf;
			polyVert_t		*out;

			VectorCopy( positions[surf->indexes[k]], clipPoints[0][0].xyz );
			VectorCopy( positions[surf->indexes[k + 1]], clipPoints[0][1].xyz );
			VectorCopy( positions[surf->indexes[k + 2]], clipPoints[0][2].xyz );

			VectorSubtract( clipPoints[0][0].xyz, clipPoints[0][1].xyz, v1 );
			VectorSubtract( clipPoints[0][2].xyz, clipPoints[0][1].xyz, v2 );
			CrossProduct( v1, v2, normal );
			VectorNormalize( normal );

			/* keep only triangles facing along the projection axis */
			if ( !( DotProduct( normal, projectionAxis[0] ) > 0.5f ) ) {
				continue;
			}

			clipPoints[0][0].lightmapCoords[0] = lightmapCoords[surf->indexes[k]][0];
			clipPoints[0][0].lightmapCoords[1] = lightmapCoords[surf->indexes[k]][1];
			clipPoints[0][1].lightmapCoords[0] = lightmapCoords[surf->indexes[k + 1]][0];
			clipPoints[0][1].lightmapCoords[1] = lightmapCoords[surf->indexes[k + 1]][1];
			clipPoints[0][2].lightmapCoords[0] = lightmapCoords[surf->indexes[k + 2]][0];
			clipPoints[0][2].lightmapCoords[1] = lightmapCoords[surf->indexes[k + 2]][1];

			mf = &fragmentBuffer[returnedFragments];
			if ( !R_AddMarkFragment( clipPoints, 3, numPlanes, normals, dists,
			                         maxPoints - returnedPoints,
			                         &pointBuffer[returnedPoints], mf,
			                         mins, maxs ) ) {
				continue;
			}

			for ( j = 0, out = &pointBuffer[returnedPoints] ; j < mf->numPoints ; j++, out++ ) {
				vec3_t		delta;

				delta[0] = out->xyz[0] - projectionOrigin[0];
				delta[1] = out->xyz[1] - projectionOrigin[1];
				delta[2] = out->xyz[2] - projectionOrigin[2];

				out->st[0] = _DotProduct( delta, projectionAxis[1] ) * ( 0.5f / projectionRadius ) + 0.5f;
				out->st[1] = ( delta[2] * projectionAxis[2][2] + delta[1] * projectionAxis[2][1]
				             + delta[0] * projectionAxis[2][0] ) * ( 0.5f / projectionRadius ) + 0.5f;
			}

			mf->firstPoint = returnedPoints;
			mf->markShader = shaderHandle;
			returnedPoints += mf->numPoints;
			returnedFragments++;

			if ( returnedFragments == maxFragments
			  || returnedPoints > maxPoints - 3 ) {
				return returnedFragments;
			}
		}
	}

	return returnedFragments;
}
