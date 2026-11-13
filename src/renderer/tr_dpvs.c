/*
 * tr_dpvs.c -- DPVS world visibility.
 *
 * The entities are linked into the cells they touch, then the view floods out
 * of the camera's cell through the portals, and every cell it reaches adds its
 * occluders and its surfaces.
 */

#include "../qcommon/qcommon.h"
#include "tr_local.h"

/* the DPVS working state */
dpvsGlob_t g_dpvs;

/* ------------------------------------------------------------------------- *
 *  Constants.
 * ------------------------------------------------------------------------- */
#define DPVS_PLANE_BIAS              0.001f

/* dpvsPlane_t::sideOffsets values: byte offsets of the mins and maxs components
 * in a bounds pair */
#define DPVS_OFF_MINS_X   0
#define DPVS_OFF_MINS_Y   4
#define DPVS_OFF_MINS_Z   8
#define DPVS_OFF_MAXS_X   12
#define DPVS_OFF_MAXS_Y   16
#define DPVS_OFF_MAXS_Z   20

#define DPVS_MAX_OCCLUDERS           1024    /* g_dpvs.occluders */
#define DPVS_MAX_OCCLUDER_PLANES     6144    /* g_dpvs.activePlanes */
#define DPVS_MAX_CELL_ENTITY_LINKS   4096    /* g_dpvs.cellEntityLinks */

/* refEntity_t::reType values the DPVS code looks at */
#define DPVS_RT_BRUSH_MODEL          0
#define DPVS_RT_XMODEL               1
#define DPVS_RT_SPRITE               4       /* built for each corona */

/* r_showCull* modes */
#define DPVS_SHOWCULL_BOUNDS         1
#define DPVS_SHOWCULL_CELL_LINKS     2


/* mnode_t cellIndex sentinels used to walk the BSP */
#define DPVS_NODE_INTERNAL   (-2)   /* cellIndex value for a decision node */
#define DPVS_NODE_NO_CELL    (-1)   /* leaf/node with no cell */

/* ------------------------------------------------------------------------- *
 *  Box-vs-plane visibility tests.
 *
 *  A plane's sideOffsets[] pick, per component, whether the box's mins or maxs
 *  value is the corner farthest along +normal.
 *
 *  planeIndex is the depth in the AABB tree.  From g_dpvs.cullPlaneLimit (or an
 *  occluder's) on, a box above was found to be clear of the planes, so they are
 *  not tested again.
 * ------------------------------------------------------------------------- */

/* the box corner farthest along +normal is behind the plane */
static int R_BoxBehindPlane( const vec3_t *bounds, const dpvsPlane_t *plane ) {
	const char *b = (const char *)bounds;
	float z = *(const float *)( b + plane->sideOffsets[2] );
	float y = *(const float *)( b + plane->sideOffsets[1] );
	float x = *(const float *)( b + plane->sideOffsets[0] );
	return z * plane->normal[2] + y * plane->normal[1] + x * plane->normal[0] < plane->distance;
}

/* the box corner nearest along +normal is in front of the plane */
static int R_BoxInFrontOfPlane( const vec3_t *bounds, const dpvsPlane_t *plane ) {
	const char *b = (const char *)bounds;
	float z = *(const float *)(b - plane->sideOffsets[2] + DPVS_OFF_MAXS_Z + DPVS_OFF_MINS_Z);
	float y = *(const float *)(b - plane->sideOffsets[1] + DPVS_OFF_MAXS_Y + DPVS_OFF_MINS_Y);
	float x = *(const float *)(b - plane->sideOffsets[0] + DPVS_OFF_MAXS_X);
	return z * plane->normal[2] + y * plane->normal[1] + x * plane->normal[0] > plane->distance;
}

/* cull a box behind any frustum plane or the near/far plane, or wholly inside an
 * active occluder. */
static __forceinline int R_CullBoxDPVS( const vec3_t *bounds, const dpvsPlane_t *planes, int planeCount, int planeIndex ) {
	int i;
	int j;

	if ( planeIndex < g_dpvs.cullPlaneLimit ) {
		g_dpvs.cullPlaneLimit = 0x7FFFFFFF;
		for ( i = 0; i < planeCount; ++i ) {
			const char *b = (const char *)bounds;
			if ( *(const float *)( b + planes[i].sideOffsets[0] ) * planes[i].normal[0]
			   + *(const float *)( b + planes[i].sideOffsets[1] ) * planes[i].normal[1]
			   + *(const float *)( b + planes[i].sideOffsets[2] ) * planes[i].normal[2] < planes[i].distance )
				return 1;
		}
	}

	if ( R_BoxBehindPlane( bounds, g_dpvs.activeNearPlane ) )
		return 1;
	if ( g_dpvs.activeFarPlane && R_BoxBehindPlane( bounds, g_dpvs.activeFarPlane ) )
		return 1;

	/* a box behind every active plane of an occluder is occluded */
	for ( i = 0; i < g_dpvs.occluderCount; ++i ) {
		if ( planeIndex >= g_dpvs.occluders[i]->cullPlaneLimit )
			continue;
		g_dpvs.occluders[i]->cullPlaneLimit = 0x7FFFFFFF;
		for ( j = 0; ; ++j ) {
			if ( j >= g_dpvs.occluders[i]->activePlaneCount )
				return 1;
			if ( !R_BoxBehindPlane( bounds, &g_dpvs.occluders[i]->activePlanes[j] ) )
				break;
		}
	}
	return 0;
}

/* false only if the box is wholly in front of every frustum plane and wholly
 * outside every occluder, so everything in it can be added without more tests. */
static __forceinline int R_CullBoxDPVSStrict( const vec3_t *bounds, const dpvsPlane_t *planes, int planeCount, int planeIndex ) {
	int i;
	int j;

	if ( planeIndex < g_dpvs.cullPlaneLimit ) {
		for ( i = 0; i < planeCount; ++i ) {
			const char *b = (const char *)bounds;
			float x = *(const float *)( b + DPVS_OFF_MAXS_X - planes[i].sideOffsets[0] );
			float y = *(const float *)( b + DPVS_OFF_MAXS_Y + DPVS_OFF_MINS_Y - planes[i].sideOffsets[1] );
			float z = *(const float *)( b + DPVS_OFF_MAXS_Z + DPVS_OFF_MINS_Z - planes[i].sideOffsets[2] );
			if ( !( x * planes[i].normal[0] + y * planes[i].normal[1] + z * planes[i].normal[2] > planes[i].distance ) )
				return 1;
		}
		g_dpvs.cullPlaneLimit = planeIndex + 1;
	}

	for ( i = 0; i < g_dpvs.occluderCount; ++i ) {
		if ( planeIndex >= g_dpvs.occluders[i]->cullPlaneLimit )
			continue;
		for ( j = 0; ; ++j ) {
			if ( j >= g_dpvs.occluders[i]->activePlaneCount )
				return 1;
			if ( R_BoxInFrontOfPlane( bounds, &g_dpvs.occluders[i]->activePlanes[j] ) )
				break;
		}
		g_dpvs.occluders[i]->cullPlaneLimit = planeIndex + 1;
	}
	return 0;
}


void R_BiasPlaneDPVS( dpvsPlane_t *plane ) {
	plane->distance -= DPVS_PLANE_BIAS;
	plane->sideOffsets[0] = *(int *)&plane->normal[0] > 0 ? DPVS_OFF_MAXS_X : DPVS_OFF_MINS_X;
	plane->sideOffsets[1] = *(int *)&plane->normal[1] > 0 ? DPVS_OFF_MAXS_Y : DPVS_OFF_MINS_Y;
	plane->sideOffsets[2] = *(int *)&plane->normal[2] > 0 ? DPVS_OFF_MAXS_Z : DPVS_OFF_MINS_Z;
}

/*
=====================
R_SetPlaneSidesDPVS

Bias a DPVS plane back by 0.001 and precompute the byte offset that selects
the box corner farthest along each normal component.
=====================
*/
void R_SetPlaneSidesDPVS( dpvsPlane_t *result ) {
	dpvsPlane_t *plane = result;

	plane->sideOffsets[0] = *(int *)&plane->normal[0] > 0 ? DPVS_OFF_MAXS_X : DPVS_OFF_MINS_X;
	plane->sideOffsets[1] = *(int *)&plane->normal[1] > 0 ? DPVS_OFF_MAXS_Y : DPVS_OFF_MINS_Y;
	plane->sideOffsets[2] = *(int *)&plane->normal[2] > 0 ? DPVS_OFF_MAXS_Z : DPVS_OFF_MINS_Z;
	plane->distance -= DPVS_PLANE_BIAS;
}

/*
====================
RE_GetFarPlaneDist

An explicit r_zfar wins; otherwise the current linear world fog supplies its
end distance, and the renderer's cull distance is the lower bound.
====================
*/
float RE_GetFarPlaneDist( void ) {
	float result;

	result = r_zfar->value;
	if ( result == 0.0f ) {
		if ( glfogNum > 0 && glfogsettings[5].registered && glfogsettings[5].mode == GL_LINEAR )
			result = glfogsettings[5].end;
	}
	if ( result < g_dpvs.cullDist )
		return g_dpvs.cullDist;
	return result;
}

/*
=====================
R_CullDlightsForBox

Keep only the dlight bits whose light sphere overlaps the box.
=====================
*/
int R_CullDlightsForBox( int dlightBits, float *mins, float *maxs ) {
	int      result = 0;
	int      bit;
	dlight_t *light;

	for ( bit = 1, light = tr.refdef.dlights; dlightBits; bit *= 2, ++light ) {
		if ( !(dlightBits & bit) )
			continue;
		dlightBits &= ~bit;
		if ( light->radius + light->transformed[0] <= mins[0]
			|| light->transformed[0] - light->radius >= maxs[0]
			|| light->radius + light->transformed[1] <= mins[1]
			|| light->transformed[1] - light->radius >= maxs[1]
			|| light->radius + light->transformed[2] <= mins[2]
			|| light->transformed[2] - light->radius >= maxs[2] )
			continue;
		result |= bit;
	}
	return result;
}

/*
=========================
R_AddWorldSurfaceNoCull

Add a surface to the view.  Only indexed world surfaces get dlights, and have
their own storage mode.
=========================
*/
void R_AddWorldSurfaceNoCull( int dlightBits, msurface_t *surf ) {
	srfTriangles_t *data;

	data = (srfTriangles_t *)surf->data;
	surf->viewCount = tr.viewCount;
	if ( data->surfaceType >= SF_TRIANGLES ) {
		if ( dlightBits ) {
			dlightBits = R_CullDlightsForBox( dlightBits, data->bounds[0], data->bounds[1] );
			data->dlightBits = dlightBits;
			dlightBits = dlightBits != 0;
		}
		R_AddDrawSurf( data->storageMode, surf->shader, surf->data, dlightBits, 0, 0 );
		return;
	}
	if ( dlightBits )
		dlightBits = 0;
	R_AddDrawSurf( tr.vertexStorageMode, surf->shader, (surfaceType_t *)data, dlightBits, 0, 0 );
}

dpvsPlane_t *R_AllocClipPlanes( int planeCount ) {
	return (dpvsPlane_t *)ri.Hunk_AllocateTempMemory( planeCount * sizeof( dpvsPlane_t ) );
}

void R_FreeClipPlanes( dpvsPlane_t *planes ) {
	ri.Hunk_FreeTempMemory( planes );
}

/*
=====================
R_FrustumClipPlanes

Copy the four view-frustum planes into the DPVS frustum bank, biasing each
and precomputing its corner offsets.
=====================
*/
void R_FrustumClipPlanes( void ) {
	int i;

	for ( i = 0; i < TR_FRUSTUM_PLANES; ++i ) {
		VectorCopy( tr.viewParms.frustum[i].normal, g_dpvs.frustumPlanes[i].normal );
		g_dpvs.frustumPlanes[i].distance = tr.viewParms.frustum[i].dist;
		R_SetPlaneSidesDPVS( &g_dpvs.frustumPlanes[i] );
	}
}

/*
========================
R_SetupTransformMatrix

Build world.modelMatrix * projectionMatrix, invert it (for portal
unprojection), and store its transpose for R_PortalClipPlanesInternal.
========================
*/
void R_SetupTransformMatrix( void ) {
	int          row;
	int          col;
	const float *world = tr.viewParms.world.modelMatrix;
	const float *proj  = tr.viewParms.projectionMatrix;
	float        combined[16];   /* row-major */
	int          k;
	float       *out;

	for ( col = 0; col < 4; ++col ) {
		for ( row = 0; row < 4; ++row ) {
			out = &combined[4 * row + col];
			*out = 0;
			for ( k = 0; k < 4; ++k )
				*out += world[4 * row + k] * proj[4 * k + col];
		}
	}

	MatrixInverse44( combined, g_dpvs.transformMatrixInverse );

	g_dpvs.transformMatrixTransposed[0] = combined[0];
	g_dpvs.transformMatrixTransposed[1] = combined[4];
	g_dpvs.transformMatrixTransposed[2] = combined[8];
	g_dpvs.transformMatrixTransposed[3] = combined[12];
	g_dpvs.transformMatrixTransposed[4] = combined[1];
	g_dpvs.transformMatrixTransposed[5] = combined[5];
	g_dpvs.transformMatrixTransposed[6] = combined[9];
	g_dpvs.transformMatrixTransposed[7] = combined[13];
	g_dpvs.transformMatrixTransposed[8] = combined[2];
	g_dpvs.transformMatrixTransposed[9] = combined[6];
	g_dpvs.transformMatrixTransposed[10] = combined[10];
	g_dpvs.transformMatrixTransposed[11] = combined[14];
	g_dpvs.transformMatrixTransposed[12] = combined[3];
	g_dpvs.transformMatrixTransposed[13] = combined[7];
	g_dpvs.transformMatrixTransposed[14] = combined[11];
	g_dpvs.transformMatrixTransposed[15] = combined[15];
}

/*
============================
R_PortalClipPlanesInternal

Make the planes through the view origin and the edges of a portal winding.  With
r_portalbevels, up to four more bound its rectangle on the screen.  The planes
are in temp memory.
============================
*/
dpvsPlane_t *R_PortalClipPlanesInternal( int *outPlaneCount, int vertexCount, vec3_t *vertices, dpvsCell_t *cell ) {
	dpvsPlane_t *outPlanes;
	dpvsPlane_t *plane;
	int          planeCount;
	int          i;
	int          k;
	int          c;
	int          rejected;
	float        mins[2];
	float        maxs[2];
	float        x;
	float        y;
	float        invW;
	float        w;
	float        corner[2];
	float       *normal;
	float        h[4];
	float        bevelCorners[5][3];
	float        relVerts[1025][3];
	float        edgeNormals[1024][3];

	if ( r_portalbevels->value > 0.0f ) {
		outPlanes = R_AllocClipPlanes( vertexCount + 4 );
		x = g_dpvs.viewOrigin[0];
		mins[0] = 1.0f;
		mins[1] = 1.0f;
		maxs[0] = -1.0f;
		maxs[1] = -1.0f;
		for ( i = 0; i < vertexCount; ++i ) {
			w = DotProduct( vertices[i], &g_dpvs.transformMatrixTransposed[12] ) + g_dpvs.transformMatrixTransposed[15];
			invW = 1.0f / w;
			x = ( DotProduct( vertices[i], &g_dpvs.transformMatrixTransposed[0] ) + g_dpvs.transformMatrixTransposed[3] ) * invW;
			y = ( DotProduct( vertices[i], &g_dpvs.transformMatrixTransposed[4] ) + g_dpvs.transformMatrixTransposed[7] ) * invW;
			if ( mins[0] > x )
				mins[0] = x;
			if ( maxs[0] < x )
				maxs[0] = x;
			if ( mins[1] > y )
				mins[1] = y;
			if ( maxs[1] < y )
				maxs[1] = y;
		}
		for ( k = 0; k < 4; ++k ) {
			corner[0] = k < 2 ? mins[0] : maxs[0];
			corner[1] = ( k == 1 || k == 2 ) ? mins[1] : maxs[1];
			for ( c = 0; c < 4; ++c )
				h[c] = g_dpvs.transformMatrixInverse[4 + c] * corner[1] + g_dpvs.transformMatrixInverse[c] * corner[0] + g_dpvs.transformMatrixInverse[12 + c];
			invW = 1.0f / h[3];
			bevelCorners[k][0] = h[0] * invW;
			bevelCorners[k][1] = h[1] * invW;
			bevelCorners[k][2] = h[2] * invW;
		}
		VectorCopy( bevelCorners[0], bevelCorners[4] );
	} else {
		outPlanes = R_AllocClipPlanes( vertexCount );
	}

	planeCount = 0;
	y = g_dpvs.viewOrigin[2];
	for ( i = 0; i < vertexCount; ++i ) {
		VectorSubtract( vertices[i], g_dpvs.viewOrigin, relVerts[i] );
	}
	VectorCopy( relVerts[0], relVerts[i] );

	for ( i = 0; i < vertexCount; ++i ) {
		CrossProduct( relVerts[i + 1], relVerts[i], edgeNormals[i] );
		VectorNormalizeFast( edgeNormals[i] );
	}

	if ( r_portalbevels->value > 0.0f ) {
		for ( k = 0; k < 4; ++k ) {
			_VectorSubtract( bevelCorners[k], g_dpvs.viewOrigin, relVerts[k] );
		}
		VectorCopy( relVerts[0], relVerts[4] );

		for ( k = 0; k < 4; ++k ) {
			plane = &outPlanes[planeCount];
			normal = outPlanes[planeCount].normal;
			CrossProduct( relVerts[k + 1], relVerts[k], normal );
			VectorNormalizeFast( normal );
			rejected = 0;
			for ( i = 0; i < vertexCount; ++i ) {
				if ( DotProduct( edgeNormals[i], plane->normal ) > r_portalbevels->value ) {
					rejected = 1;
					break;
				}
			}
			if ( rejected ) {
				if ( (r_showportals->integer & 2) != 0 )
					R_AddDebugLine( bevelCorners[k], bevelCorners[k + 1], colorMdCyan );
				continue;
			}
			if ( r_showportals->integer )
				R_AddDebugLine( bevelCorners[k], bevelCorners[k + 1], colorLtCyan );
			outPlanes[planeCount].distance = ( ( ( DotProduct( g_dpvs.viewOrigin, plane->normal ) ) ) );
			R_SetPlaneSidesDPVS( &outPlanes[planeCount] );
			++planeCount;
		}
	}

	for ( i = 0; i < vertexCount; ++i ) {
		if ( ( DotProduct( edgeNormals[i], edgeNormals[i] ) ) == 0.0f )
			continue;
		plane = &outPlanes[planeCount];
		VectorCopy( edgeNormals[i], outPlanes[planeCount].normal );
		outPlanes[planeCount].distance = ( DotProduct( g_dpvs.viewOrigin, outPlanes[planeCount].normal ) );
		R_SetPlaneSidesDPVS( plane );
		++planeCount;
	}

	*outPlaneCount = planeCount;
	return outPlanes;
}

/*
=======================
R_CullOccluderByPlane

True when every occluder vertex lies on or behind the plane (the occluder is
wholly clipped away by it).
=======================
*/
int R_CullOccluderByPlane( const dpvsOccluder_t *occluder, const float *plane ) {
	const dpvsOccluder_t *occ = occluder;
	int             i;

	for ( i = 0; i < occ->vertexCount; ++i ) {
		const float *v = occ->vertices[i];
		if ( ( v[2]*plane[2] + v[1]*plane[1] ) + v[0]*plane[0] > plane[3] )
			return 0;
	}
	return 1;
}

/*
====================
R_AddCellOccluders

Add the cell's occluders that aren't behind the near plane or the incoming
planes: the faces toward the camera and a plane through the view origin for
each silhouette edge.
====================
*/
void R_AddCellOccluders( dpvsCell_t *visitedCell, const dpvsPlane_t *planes, int planeCount ) {
	dpvsCell_t     *cell = visitedCell;
	int             occIdx;
	dpvsOccluder_t *occ;
	int             planeIdx;
	int             edgeIdx;
	int             vi;
	int             cameraSide;
	int             otherSide;
	vec3_t          dir[2];

	g_dpvs.occluderCount = 0;
	g_dpvs.activePlaneCount = 0;

	for ( occIdx = 0; occIdx < cell->occluderCount; ++occIdx ) {
		occ = cell->occluders[occIdx];
		{
			const dpvsPlane_t *plane = g_dpvs.activeNearPlane;
			int culled = 1;

			for ( vi = 0; vi < occ->vertexCount; ++vi ) {
				const float *v = occ->vertices[vi];
				if ( ( v[2]*plane->normal[2] + v[1]*plane->normal[1] ) + v[0]*plane->normal[0] > plane->distance ) {
					culled = 0;
					break;
				}
			}
			if ( culled )
				continue;
		}

		for ( ; planeCount; --planeCount, ++planes ) {
			if ( R_CullOccluderByPlane( occ, planes->normal ) )
				goto nextOccluder;
		}

		if ( g_dpvs.occluderCount == DPVS_MAX_OCCLUDERS )
			ri.Error( ERR_DROP, "\x15" "Too many active occluder brushes" );
		g_dpvs.occluders[g_dpvs.occluderCount++] = occ;

		occ->cullPlaneLimit = 0x7FFFFFFF;
		occ->activePlaneCount = g_dpvs.activePlaneCount;
		occ->activePlanes = &g_dpvs.activePlanes[g_dpvs.activePlaneCount];

		for ( planeIdx = 0; planeIdx < occ->planeCount; ++planeIdx ) {
			occ->planes[planeIdx].cameraSide = 0;
			if ( DotProduct( g_dpvs.viewOrigin, occ->planes[planeIdx].normal ) > occ->planes[planeIdx].distance ) {
				dpvsPlane_t *activePlane;

				occ->planes[planeIdx].cameraSide = 1;
				if ( g_dpvs.activePlaneCount == DPVS_MAX_OCCLUDER_PLANES )
					ri.Error( ERR_DROP, "\x15" "Too many active occluder faces" );
				activePlane = &g_dpvs.activePlanes[g_dpvs.activePlaneCount];
				*activePlane = occ->planes[planeIdx];
				++g_dpvs.activePlaneCount;
			}
		}

		for ( edgeIdx = 0; edgeIdx < occ->edgeCount; ++edgeIdx ) {
			if ( occ->edges[edgeIdx].planes[0]->cameraSide == occ->edges[edgeIdx].planes[1]->cameraSide )
				continue;
			cameraSide = occ->edges[edgeIdx].planes[0]->cameraSide;
			otherSide = !cameraSide;

			VectorSubtract( *occ->edges[edgeIdx].vertices[otherSide], g_dpvs.viewOrigin, dir[0] );
			VectorSubtract( *occ->edges[edgeIdx].vertices[cameraSide], g_dpvs.viewOrigin, dir[1] );

			CrossProduct( dir[1], dir[0], g_dpvs.activePlanes[g_dpvs.activePlaneCount].normal );
			VectorNormalizeFast( g_dpvs.activePlanes[g_dpvs.activePlaneCount].normal );
			g_dpvs.activePlanes[g_dpvs.activePlaneCount].distance =
					DotProduct( g_dpvs.viewOrigin, g_dpvs.activePlanes[g_dpvs.activePlaneCount].normal );
			R_SetPlaneSidesDPVS( &g_dpvs.activePlanes[g_dpvs.activePlaneCount] );
			++g_dpvs.activePlaneCount;
		}

		occ->activePlaneCount = g_dpvs.activePlaneCount - occ->activePlaneCount;
nextOccluder:
		;
	}
}

/*
=================
R_CellForCamera

Descend the world BSP from the root by the view origin.  Returns the cell of
the leaf it ends in.
=================
*/
int R_CellForCamera( void ) {
	mnode_t *node;

	if ( !tr.world )
		ri.Error( ERR_DROP, "\x15" "R_CellForCamera: bad model" );

	node = tr.world->nodes;
	while ( node->contents == CONTENTS_NODE ) {
		const cplane_t *plane = node->u.node.plane;
		float           d = g_dpvs.viewOrigin[1]*plane->normal[1]
		                  + g_dpvs.viewOrigin[2]*plane->normal[2]
		                  + g_dpvs.viewOrigin[0]*plane->normal[0]
		                  - plane->dist;
		node = d > 0.0f ? node->u.node.children[0] : node->u.node.children[1];
	}
	return node->cellIndex;
}

/*
========================
R_PortalBehindAnyPlane

True when some supplied plane has no portal vertex strictly in front.
========================
*/
int R_PortalBehindAnyPlane( const dpvsPortal_t *portal, const dpvsPlane_t *planes, int planeCount ) {
	for ( ; planeCount; --planeCount, ++planes ) {
		const float *v = portal->vertices[0];
		unsigned     i;
		for ( i = (unsigned)portal->vertexCount; ; --i, v += 3 ) {
			if ( !i )
				return 1;
			if ( v[2]*planes->normal[2] + v[1]*planes->normal[1] + v[0]*planes->normal[0] > planes->distance )
				break;
		}
	}
	return 0;
}

/*
=========================
R_PortalBehindAllPlanes

True when every portal vertex is non-front-facing for every supplied plane.
=========================
*/
int R_PortalBehindAllPlanes( const dpvsPortal_t *portal, const dpvsPlane_t *planes, int planeCount ) {
	for ( ; planeCount; --planeCount, ++planes ) {
		const float *v = portal->vertices[0];
		unsigned     i;
		for ( i = (unsigned)portal->vertexCount; i; --i, v += 3 ) {
			if ( v[2]*planes->normal[2] + v[1]*planes->normal[1] + v[0]*planes->normal[0] > planes->distance )
				return 0;
		}
	}
	return 1;
}

/*
=====================
R_ChopPortalWinding

Clip a winding to the front side of a plane.  Returns the input if nothing is
behind the plane, NULL if nothing is in front.
=====================
*/
vec3_t *R_ChopPortalWinding( const dpvsPlane_t *plane, vec3_t *inVertices, int *vertexCount, vec3_t *outVertices ) {
	int          sides[1025];
	float        dists[1025];
	int          frontCount = 0;
	int          backCount = 0;
	int          outCount;
	int          i;
	const float *v;
	const float *p1;
	const float *p2;
	float        frac;

	for ( i = 0; i < *vertexCount; ++i ) {
		float d;

		v = inVertices[i];
		sides[i] = 2;   /* ON */
		d = plane->normal[2]*v[2] + plane->normal[0]*v[0] + plane->normal[1]*v[1];
		d -= plane->distance;
		dists[i] = (float)d;
		if ( d < -DPVS_PLANE_BIAS ) {
			sides[i] = 1;   /* BACK */
			++backCount;
		} else if ( d > DPVS_PLANE_BIAS ) {
			sides[i] = 0;   /* FRONT */
			++frontCount;
		}
	}

	if ( !frontCount ) {
		*vertexCount = 0;
		return 0;
	}
	if ( !backCount )
		return inVertices;

	sides[i] = sides[0];
	dists[i] = dists[0];

	outCount = 0;
	for ( i = 0; i < *vertexCount; ++i ) {
		p1 = inVertices[i];
		if ( sides[i] == 2 ) { /* ON: copy, no split */
			VectorCopy( p1, outVertices[outCount] );
			++outCount;
			continue;
		}
		if ( sides[i] == 0 ) { /* FRONT: copy */
			VectorCopy( p1, outVertices[outCount] );
			++outCount;
		}
		if ( sides[i + 1] == 2 || sides[i + 1] == sides[i] )
			continue;

		/* the edge crosses the plane -- emit the intersection point */
		p2 = inVertices[(i + 1) % *vertexCount];
		frac = dists[i] / (dists[i] - dists[i + 1]);
		outVertices[outCount][0] = (p2[0] - p1[0])*frac + p1[0];
		outVertices[outCount][1] = (p2[1] - p1[1])*frac + p1[1];
		outVertices[outCount][2] = (p2[2] - p1[2])*frac + p1[2];
		++outCount;
		if ( outCount == 1024 )
			break;
	}

	*vertexCount = outCount;
	return outVertices;
}

const float colorDebugPortal[4] = { 0.0f, 1.0f, 1.0f, 0.25f };

/*
====================
R_PortalClipPlanes

Clip the portal winding by its source plane, the far plane and the incoming
planes, and make the planes for what is left.  Portals within one unit of the
camera keep the incoming planes.
====================
*/
dpvsPlane_t *R_PortalClipPlanes( int planeCount, int *outPlaneCount, dpvsPortal_t *portal, const dpvsPlane_t *sourcePlane, const dpvsPlane_t *planes ) {
	vec3_t        windings[2][1024];   /* two 1024-vertex ping-pong banks */
	vec3_t       *verts;
	dpvsPlane_t  *result;
	int           i;

	*outPlaneCount = portal->vertexCount;
	verts = portal->vertices;
	verts = R_ChopPortalWinding( sourcePlane, verts, outPlaneCount, windings[0] );
	if ( !*outPlaneCount )
		return 0;

	if ( portal->plane.distance
	   - ( g_dpvs.viewOrigin[0]*portal->plane.normal[0]
	     + ( g_dpvs.viewOrigin[1]*portal->plane.normal[1]
	       + g_dpvs.viewOrigin[2]*portal->plane.normal[2] ) ) < 1.0f ) {
		*outPlaneCount = planeCount;
		result = R_AllocClipPlanes( planeCount );
		memcpy( result, planes, planeCount * sizeof( dpvsPlane_t ) );
		return result;
	}

	if ( g_dpvs.activeFarPlane ) {
		verts = R_ChopPortalWinding( g_dpvs.activeFarPlane, verts, outPlaneCount,
		                             windings[verts == windings[0]] );
		if ( !*outPlaneCount )
			return 0;
	}

	for ( i = 0; i < planeCount; ++i ) {
		verts = R_ChopPortalWinding( &planes[i], verts, outPlaneCount,
		                             windings[verts == windings[0]] );
		if ( !*outPlaneCount )
			return 0;
	}

	if ( r_showportals->integer )
		R_AddDebugPolygon( colorDebugPortal, *outPlaneCount, verts );

	return R_PortalClipPlanesInternal( outPlaneCount, *outPlaneCount, verts, portal->cell );
}


/*
=======================
R_AddTrianglesSurface

Cull one world surface's bounds and, if visible, hand it to the draw list.
=======================
*/
void R_AddTrianglesSurface( int planeCount, msurface_t *surf, int dlightBits, dpvsPlane_t *planes, int planeIndex ) {
	srfTriangles_t *data;

	if ( surf->viewCount == tr.viewCount )
		return;

	data = (srfTriangles_t *)surf->data;
	if ( R_CullBoxDPVS( (const vec3_t *)data->bounds, planes, planeCount, planeIndex ) )
		return;

	if ( (r_showaabbtrees->integer & 2) != 0 )
		R_AddDebugBox( data->bounds[0], data->bounds[1], colorGreen );

	R_AddWorldSurfaceNoCull( dlightBits, surf );
}

/*
=========================
R_AddAABBTreeSurfaces_r

The surfaces of a node wholly in front of every plane are added without more
tests.
=========================
*/
void R_AddAABBTreeSurfaces_r( dpvsAabbTree_t *tree, dpvsPlane_t *planes, int planeCount, int dlightBits, int planeIndex ) {
	int i;

	if ( R_CullBoxDPVS( (const vec3_t *)&tree->mins, planes, planeCount, planeIndex ) )
		return;

	if ( dlightBits )
		dlightBits = R_CullDlightsForBox( dlightBits, tree->mins, tree->maxs );

	if ( R_CullBoxDPVSStrict( (const vec3_t *)&tree->mins, planes, planeCount, planeIndex ) ) {
		if ( tree->childCount ) {
			for ( i = 0; i < tree->childCount; ++i )
				R_AddAABBTreeSurfaces_r( &tree->children[i], planes, planeCount, dlightBits, planeIndex + 1 );
		} else {
			if ( r_showaabbtrees->integer )
				R_AddDebugBox( tree->mins, tree->maxs, colorOrange );
			for ( i = 0; i < tree->surfaceCount; ++i )
				R_AddTrianglesSurface( planeCount, &tree->surfaces[i], dlightBits, planes, planeIndex + 1 );
		}
	} else {
		if ( r_showaabbtrees->integer )
			R_AddDebugBox( tree->mins, tree->maxs, colorYellow );
		for ( i = 0; i < tree->surfaceCount; ++i ) {
			if ( tree->surfaces[i].viewCount != tr.viewCount )
				R_AddWorldSurfaceNoCull( dlightBits, &tree->surfaces[i] );
		}
	}
}


/*
=================
R_CullModels

Admit any brush/xmodel entity linked into this cell that survives the box
test; an entity already admitted by another cell is left alone.
=================
*/
void R_CullModels( dpvsCell_t *cell, const dpvsPlane_t *planes, int planeCount ) {
	dpvsCellEntityLink_t *link;

	for ( link = cell->entityLinks; link; link = link->next ) {
		if ( link->entity->cullState == CULL_IN )
			continue;
		if ( !R_CullBoxDPVS( (const vec3_t *)link->mins, planes, planeCount, 0 ) )
			link->entity->cullState = CULL_IN;
	}
}

/*
=====================
R_XModelWorldBounds

World-space AABB for an xmodel entity: the first DObj model's bounds scaled by
the largest entity-axis length.
=====================
*/
void R_XModelWorldBounds( float *outMins, const trRefEntity_t *ent, float *outMaxs ) {
	float          axisLenSq[3];
	float          maxLenSq;
	float          scale;
	const XModelInfo *modelInfo;
	vec3_t         mins;
	vec3_t         maxs;

	axisLenSq[0] = ent->e.axis[0][0]*ent->e.axis[0][0]
	             + ent->e.axis[0][1]*ent->e.axis[0][1]
	             + ent->e.axis[0][2]*ent->e.axis[0][2];
	maxLenSq = axisLenSq[0];
	axisLenSq[1] = ent->e.axis[1][0]*ent->e.axis[1][0]
	             + ent->e.axis[1][1]*ent->e.axis[1][1]
	             + ent->e.axis[1][2]*ent->e.axis[1][2];
	axisLenSq[2] = ent->e.axis[2][0]*ent->e.axis[2][0]
	             + ent->e.axis[2][1]*ent->e.axis[2][1]
	             + ent->e.axis[2][2]*ent->e.axis[2][2];
	if ( axisLenSq[0] < axisLenSq[1] )
		maxLenSq = axisLenSq[1];
	if ( maxLenSq < axisLenSq[2] )
		maxLenSq = axisLenSq[2];
	scale = sqrt( maxLenSq );

	modelInfo = ent->e.dobj->models[0]->info;
	VectorCopy( modelInfo->mins, mins );
	VectorCopy( modelInfo->maxs, maxs );

	VectorMA( ent->e.origin, scale, mins, outMins );
	VectorMA( ent->e.origin, scale, maxs, outMaxs );
}

/*
=====================
R_BModelWorldBounds

World-space AABB for a brush-model entity: its 8 local corners transformed by
the entity axis/origin and merged.
=====================
*/
void R_BModelWorldBounds( trRefEntity_t *ent, float *mins, float *maxs ) {
	bmodel_t *bmodel = tr.models[ent->e.hModel]->bmodel;
	int       i;
	vec3_t    local;
	vec3_t    world;

	ClearBounds( mins, maxs );
	for ( i = 0; i < 8; i++ ) {
		local[0] = bmodel->bounds[i & 1][0];
		local[1] = bmodel->bounds[(i >> 1) & 1][1];
		local[2] = bmodel->bounds[(i >> 2) & 1][2];
		VectorCopy( ent->e.origin, world );
		VectorMA( world, local[0], ent->e.axis[0], world );
		VectorMA( world, local[1], ent->e.axis[1], world );
		VectorMA( world, local[2], ent->e.axis[2], world );
		AddPointToBounds( world, mins, maxs );
	}
}

/*
==================
R_AddModelToCell

Link an entity into a cell, merging bounds on a repeat visit.
==================
*/
static void R_AddModelToCell( trRefEntity_t *entity, dpvsCell_t *cell, const float *mins, const float *maxs ) {
	dpvsCellEntityLink_t *link;

	if ( g_dpvs.cellEntityLinkCount == DPVS_MAX_CELL_ENTITY_LINKS ) {
		ri.Printf( PRINT_DEVELOPER, "^1Max xmodel refs (%i) exceeded\n", DPVS_MAX_CELL_ENTITY_LINKS );
		return;
	}

	for ( link = cell->entityLinks; link; link = link->next ) {
		if ( link->entity == entity ) {
			ExpandBounds( mins, link->mins, maxs, link->maxs );
			return;
		}
	}

	link = &g_dpvs.cellEntityLinks[g_dpvs.cellEntityLinkCount];
	++g_dpvs.cellEntityLinkCount;
	link->entity = entity;
	VectorCopy( mins, link->mins );
	VectorCopy( maxs, link->maxs );
	link->next = cell->entityLinks;
	cell->entityLinks = link;
}

/*
==========================
R_FilterModelIntoCells_r

Link the entity into every cell its box reaches.  Returns the cell if there is
only one, DPVS_NODE_INTERNAL if there are more, DPVS_NODE_NO_CELL if there is
none.
==========================
*/
static int R_FilterModelIntoCells_r( mnode_t *node, trRefEntity_t *entity, float *mins, float *maxs ) {
	const cplane_t *plane;
	int      side;
	int      firstCell;
	int      secondCell;
	float    frontMins[3];
	float    backMaxs[3];

	while ( node->cellIndex == DPVS_NODE_INTERNAL ) {
		side = BoxOnPlaneSide( mins, maxs, node->u.node.plane );
		if ( side == 3 ) {
			plane = node->u.node.plane;
			if ( plane->type < 3 ) {
				VectorCopy( mins, frontMins );
				frontMins[plane->type] = plane->dist;
				VectorCopy( maxs, backMaxs );
				backMaxs[plane->type] = plane->dist;

				firstCell = secondCell = R_FilterModelIntoCells_r( node->u.node.children[1], entity, mins, backMaxs );
				if ( frontMins[node->u.node.plane->type] < maxs[node->u.node.plane->type] )
					firstCell = R_FilterModelIntoCells_r( node->u.node.children[0], entity, frontMins, maxs );
			} else {
				firstCell = R_FilterModelIntoCells_r( node->u.node.children[0], entity, mins, maxs );
				secondCell = R_FilterModelIntoCells_r( node->u.node.children[1], entity, mins, maxs );
			}
			return firstCell == secondCell ? firstCell : DPVS_NODE_INTERNAL;
		}
		node = node->u.node.children[side - 1];
	}

	if ( node->cellIndex >= 0 )
		R_AddModelToCell( entity, &tr.world->cells[node->cellIndex], mins, maxs );
	return node->cellIndex;
}

/*
=================
R_XModelIsHuge

True when at least two world-bounds dimensions exceed 1536 units.
=================
*/
int R_XModelIsHuge( const float *mins, const float *maxs ) {
	if ( maxs[0] - mins[0] > 1536.0f ) {
		if ( maxs[1] - mins[1] > 1536.0f || maxs[2] - mins[2] > 1536.0f )
			return 1;
		return 0;
	}
	if ( maxs[1] - mins[1] > 1536.0f && maxs[2] - mins[2] > 1536.0f )
		return 1;
	return 0;
}

/*
=========================
R_FilterModelsIntoCells

Link the brush and xmodel entities in the view into the cells they touch.  Huge
ones and ones outside all cells are always drawn.
=========================
*/
void R_FilterModelsIntoCells( const dpvsPlane_t *planes, int planeCount ) {
	int          filterBrush = r_cullBModels->integer && r_drawBModels->integer;
	int          filterX = r_cullXModels->integer && r_drawXModels->integer;
	int          i;

	for ( i = 0; i < tr.world->cellCount; ++i ) {
		tr.world->cells[i].entityLinks = 0;
	}
	g_dpvs.cellEntityLinkCount = 0;

	/* brush and xmodel entities each run their own DPVS cull */
	for ( i = 0; i < tr.refdef.num_entities; ++i ) {
		float          bounds[6];
		float         *mins = bounds;
		float         *maxs = bounds + 3;

		tr.refdef.entities[i].cullState = CULL_IN;
		switch ( tr.refdef.entities[i].e.reType ) {
		case DPVS_RT_BRUSH_MODEL:
			if ( !filterBrush )
				break;
			tr.refdef.entities[i].cullState = CULL_OUT;
			R_BModelWorldBounds( &tr.refdef.entities[i], mins, maxs );
			if ( R_CullBoxDPVS( (const vec3_t *)mins, planes, planeCount, 0 ) )
				break;
			if ( R_FilterModelIntoCells_r( tr.world->nodes, &tr.refdef.entities[i], mins, maxs ) == DPVS_NODE_NO_CELL )
				tr.refdef.entities[i].cullState = CULL_IN;
			if ( r_showCullBModels->integer == DPVS_SHOWCULL_BOUNDS )
				R_AddDebugBox( mins, maxs, colorCyan );
			break;
		case DPVS_RT_XMODEL:
			if ( !filterX )
				break;
			tr.refdef.entities[i].cullState = CULL_OUT;
			R_XModelWorldBounds( mins, &tr.refdef.entities[i], maxs );
			if ( R_CullBoxDPVS( (const vec3_t *)mins, planes, planeCount, 0 ) )
				break;
			if ( R_XModelIsHuge( mins, maxs ) )
				tr.refdef.entities[i].cullState = CULL_IN;
			else if ( R_FilterModelIntoCells_r( tr.world->nodes, &tr.refdef.entities[i], mins, maxs ) == DPVS_NODE_NO_CELL )
				tr.refdef.entities[i].cullState = CULL_IN;
			if ( r_showCullXModels->integer == DPVS_SHOWCULL_BOUNDS )
				R_AddDebugBox( mins, maxs, colorCyan );
			break;
		}
	}
}


/*
===================
R_AddCellSurfaces

Add the cell's surfaces, then cull the entities linked into it.
===================
*/
void R_AddCellSurfaces( dpvsCell_t *cell, dpvsPlane_t *planes, int planeCount, int dlightBits ) {
	int         i;

	g_dpvs.cullPlaneLimit = 0x7FFFFFFF;
	if ( cell->aabbTree->childCount ) {
		for ( i = 0; i < cell->aabbTree->childCount; ++i )
			R_AddAABBTreeSurfaces_r( &cell->aabbTree->children[i], planes, planeCount, dlightBits, 0 );
	} else {
		for ( i = 0; i < cell->aabbTree->surfaceCount; ++i )
			R_AddTrianglesSurface( planeCount, &cell->aabbTree->surfaces[i], dlightBits, planes, 0 );
	}

	if ( r_drawentities->integer )
		R_CullModels( cell, planes, planeCount );
}

/*
====================
R_AddCullGroupDPVS

Cull one cull group's bounds; if visible, stamp it and submit its surfaces.
====================
*/
void R_AddCullGroupDPVS( dpvsCullGroup_t *group, dpvsPlane_t *planes, int planeCount, int dlightBits ) {
	msurface_t *surf;
	int         count;

	if ( R_CullBoxDPVS( (const vec3_t *)&group->mins, planes, planeCount, 0 ) )
		return;

	if ( (r_showportals->integer & 1) != 0 )
		R_AddDebugBox( group->mins, group->maxs, colorLtYellow );

	group->viewCount = tr.viewCount;
	for ( surf = group->surfaces, count = group->surfaceCount; count; --count, ++surf )
		R_AddWorldSurfaceNoCull( dlightBits, surf );
}

/*
======================
R_AddStaticModelDPVS

Cull a static model's bounds; if visible, stamp it and add it to the scene.
======================
*/
void R_AddStaticModelDPVS( const dpvsPlane_t *planes, int planeCount, renderer_static_model_t *model, int dlightBits ) {
	if ( R_CullBoxDPVS( (const vec3_t *)model->bounds, planes, planeCount, 0 ) )
		return;

	if ( r_showCullSModels->integer )
		R_AddDebugBox( model->bounds[0], model->bounds[1], colorLtGrey );

	model->viewCount = tr.viewCount;
	RE_AddRefEntityToScene( &model->e, model );
}

/*
=====================
R_AddCellCullGroups

Submit the cell's cull groups and (when enabled) its linked static models,
each stamped so it is added at most once per view.
=====================
*/
void R_AddCellCullGroups( dpvsCell_t *cell, dpvsPlane_t *planes, int planeCount, int dlightBits ) {
	dpvsCullGroup_t    **groups;
	dpvsCellModelLink_t *link;
	int                  count;

	for ( count = cell->cullGroupCount, groups = cell->cullGroups; count; --count, ++groups ) {
		if ( (*groups)->viewCount != tr.viewCount )
			R_AddCullGroupDPVS(*groups, planes, planeCount, dlightBits);
	}

	if ( r_drawSModels->integer ) {
		for ( link = cell->modelLinks; link; link = link->next ) {
			renderer_static_model_t *model = link->model;
			if ( model->viewCount != tr.viewCount )
				R_AddStaticModelDPVS( planes, planeCount, model, dlightBits );
		}
	}
}

/*
=======================
R_RecursivePortalWalk

Add the cell's occluders and surfaces, then go through its portals that face the
camera and aren't clipped away or occluded.
=======================
*/
void R_RecursivePortalWalk( dpvsCell_t *cell, const dpvsPlane_t *sourcePlane, dpvsPlane_t *planes, int planeCount, int dlightBits ) {
	dpvsPortal_t *portal;
	int           portalCount;
	dpvsPlane_t  *clippedPlanes;
	int           clippedCount;
	int           occluded;
	int           o;

	R_AddCellOccluders( cell, planes, planeCount );
	R_AddCellSurfaces( cell, planes, planeCount, dlightBits );
	R_AddCellCullGroups( cell, planes, planeCount, dlightBits );

	portal = cell->portals;
	for ( portalCount = cell->portalCount; portalCount; --portalCount, ++portal ) {
		if ( portal->recursionActive )
			continue;

		if ( g_dpvs.viewOrigin[0]*portal->plane.normal[0]
		   + ( g_dpvs.viewOrigin[1]*portal->plane.normal[1]
#ifdef SINGLEPLAYER
		     + g_dpvs.viewOrigin[2]*portal->plane.normal[2] ) > portal->plane.distance )
#else
		     + g_dpvs.viewOrigin[2]*portal->plane.normal[2] ) > portal->plane.distance + 0.001f )
#endif
			continue;

		if ( R_PortalBehindAnyPlane( portal, planes, planeCount ) )
			continue;

		occluded = 0;
		for ( o = 0; o < g_dpvs.occluderCount; ++o ) {
			dpvsOccluder_t *occ = g_dpvs.occluders[o];
			if ( R_PortalBehindAllPlanes( portal, occ->activePlanes, occ->activePlaneCount ) ) {
				occluded = 1;
				break;
			}
		}
		if ( occluded )
			continue;

		clippedPlanes = R_PortalClipPlanes( planeCount, &clippedCount, portal, sourcePlane, planes );
		if ( clippedCount ) {
			portal->recursionActive = 1;
			R_RecursivePortalWalk( portal->cell, &portal->plane, clippedPlanes, clippedCount, dlightBits );
			R_FreeClipPlanes( clippedPlanes );
			portal->recursionActive = 0;
		}
	}
}

/*
=================
R_SetupDPVS

Set up the planes for the current view, unless the PVS is locked.  The near plane
is 0.1 units behind the view origin, or the portal plane in a mirror.
=================
*/
void R_SetupDPVS( void ) {
	float farDist;

	if ( !dpvs_initialSetup && r_lockpvs->integer )
		return;

	dpvs_initialSetup = 0;
	R_FrustumClipPlanes();

	VectorCopy( tr.viewParms.or.origin, g_dpvs.viewOrigin );

	{
		const viewParms_t *viewParms = &tr.viewParms;

		VectorCopy( viewParms->or.axis[0], g_dpvs.nearPlane.normal );
		g_dpvs.nearPlane.distance = DotProduct( g_dpvs.nearPlane.normal, viewParms->or.origin ) - 0.1f;
		R_SetPlaneSidesDPVS( &g_dpvs.nearPlane );
	}

	g_dpvs.activeNearPlane = &tr.viewParms.portalPlane;
	if ( !tr.viewParms.isMirror )
		g_dpvs.activeNearPlane = &g_dpvs.nearPlane;

	farDist = RE_GetFarPlaneDist();
	if ( farDist > 0.0f ) {
		g_dpvs.activeFarPlane = &g_dpvs.farPlane;
		g_dpvs.farPlane.normal[0] = tr.viewParms.or.axis[0][0] * -1.0f;
		g_dpvs.farPlane.normal[1] = tr.viewParms.or.axis[0][1] * -1.0f;
		g_dpvs.farPlane.normal[2] = tr.viewParms.or.axis[0][2] * -1.0f;
		g_dpvs.farPlane.distance = g_dpvs.farPlane.normal[2] * tr.viewParms.or.origin[2]
		            + g_dpvs.farPlane.normal[1] * tr.viewParms.or.origin[1]
		            + g_dpvs.farPlane.normal[0] * tr.viewParms.or.origin[0]
		            - farDist;
		R_SetPlaneSidesDPVS( &g_dpvs.farPlane );
	} else {
		g_dpvs.activeFarPlane = 0;
	}

	if ( r_portalbevels->value > 0.0f )
		R_SetupTransformMatrix();
}

/*
=================
R_AddCoronas

Add a sprite for each corona of the map in view, moved 16 units toward the
camera.
=================
*/
void R_AddCoronas( const dpvsPlane_t *planes, int planeCount ) {
	refEntity_t entity;
	int         i;

	memset( &entity, 0, sizeof( entity ) );
	entity.reType = DPVS_RT_SPRITE;

	for ( i = 0; i < tr.world->coronaCount; ++i ) {
		float         viewDir[3];
		float         bounds[6];

		VectorSubtract( tr.refdef.vieworg, tr.world->coronas[i].origin, viewDir );
		VectorNormalize( viewDir );

		if ( !(viewDir[2] >= tr.world->coronas[i].zCutoff) ) {
			float scaledRadius = tr.world->coronas[i].scale * 1.73205081f;

			bounds[0] = tr.world->coronas[i].origin[0] - scaledRadius;
			bounds[1] = tr.world->coronas[i].origin[1] - scaledRadius;
			bounds[2] = tr.world->coronas[i].origin[2] - scaledRadius;
			bounds[3] = tr.world->coronas[i].origin[0] + scaledRadius;
			bounds[4] = tr.world->coronas[i].origin[1] + scaledRadius;
			bounds[5] = tr.world->coronas[i].origin[2] + scaledRadius;

			if ( !R_CullBoxDPVS( (const vec3_t *)bounds, planes, planeCount, 0 ) ) {
				entity.customShader = tr.world->coronas[i].shader->index;
				entity.origin[0] = viewDir[0]*16.0f + tr.world->coronas[i].origin[0];
				entity.origin[1] = viewDir[1]*16.0f + tr.world->coronas[i].origin[1];
				entity.origin[2] = viewDir[2]*16.0f + tr.world->coronas[i].origin[2];
				entity.shaderRGBA[0] = tr.world->coronas[i].color[0];
				entity.shaderRGBA[1] = tr.world->coronas[i].color[1];
				entity.shaderRGBA[2] = tr.world->coronas[i].color[2];
				entity.backlerp = entity.radius = tr.world->coronas[i].scale;

				if ( viewDir[2] > tr.world->coronas[i].zFadeOut )
					entity.shaderRGBA[3] = (byte)(int)(tr.world->coronas[i].color[3] * (tr.world->coronas[i].zCutoff - viewDir[2]) / (tr.world->coronas[i].zCutoff - tr.world->coronas[i].zFadeOut));
				else
					entity.shaderRGBA[3] = tr.world->coronas[i].color[3];

				RE_AddRefEntityToScene( &entity, 0 );
			}
		}
	}
}

/*
======================
R_AddSkySurfacesDPVS

Add the sky surfaces behind the far plane, it must not cull them.
======================
*/
void R_AddSkySurfacesDPVS( void ) {
	dpvsPlane_t *farPlane = g_dpvs.activeFarPlane;
	int          i;

	if ( farPlane ) {
		g_dpvs.activeFarPlane = 0;
		for ( i = 0; i < tr.world->skySurfaceCount; ++i ) {
			msurface_t *surf = tr.world->skySurfaces[i];
			if ( surf->viewCount != tr.viewCount ) {
				srfTriangles_t *data = (srfTriangles_t *)surf->data;
				if ( R_BoxBehindPlane( (const vec3_t *)data->bounds, farPlane ) )
					R_AddTrianglesSurface( 4, surf, 0, g_dpvs.frustumPlanes, 0 );
			}
		}
	}
}

/*
========================
R_AddWorldSurfacesDPVS

Add the world surfaces, walking the portals from the camera's cell.  When the
camera is outside the world every cell is added, with its static models if
r_outsideMapEnts is set.
========================
*/
void R_AddWorldSurfacesDPVS( void ) {
	dpvsOccluder_t *occluderBank[DPVS_MAX_OCCLUDERS];
	dpvsPlane_t activePlaneBank[DPVS_MAX_OCCLUDER_PLANES];
	dpvsCellEntityLink_t entityLinkBank[DPVS_MAX_CELL_ENTITY_LINKS];

	if ( !r_drawworld->integer )
		return;
	if ( (tr.refdef.rdflags & RDF_NOWORLDMODEL) != 0 )
		return;

	g_dpvs.occluders = occluderBank;
	g_dpvs.activePlanes = activePlaneBank;
	g_dpvs.cellEntityLinks = entityLinkBank;
	g_dpvs.occluderCount = 0;
	tr.currentEntityNum = ENTITYNUM_WORLD;
	tr.shiftedEntityNum = ENTITYNUM_WORLD << QSORT_ENTITYNUM_SHIFT;

	{
		int dlightBits = (1 << tr.refdef.num_dlights) - 1;
		int cameraCell;
		int i;

		R_SetupDPVS();
		R_FilterModelsIntoCells( g_dpvs.frustumPlanes, 4 );
		R_AddCoronas( g_dpvs.frustumPlanes, 4 );

		cameraCell = R_CellForCamera();
		if ( cameraCell >= 0 ) {
			dpvsCell_t *cell = &tr.world->cells[cameraCell];
			if ( r_singlecell->integer ) {
				g_dpvs.activeFarPlane = 0;
				R_AddCellSurfaces( cell, g_dpvs.frustumPlanes, 4, dlightBits );
				R_AddCellCullGroups( cell, g_dpvs.frustumPlanes, 4, dlightBits );
			} else {
				R_RecursivePortalWalk( cell, &g_dpvs.nearPlane, g_dpvs.frustumPlanes, 4, dlightBits );
			}
		} else {
			if ( r_outsideMapEnts->integer ) {
				for ( i = 0; i < tr.world->cellCount; ++i ) {
					R_AddCellSurfaces( &tr.world->cells[i], g_dpvs.frustumPlanes, 4, dlightBits );
					R_AddCellCullGroups( &tr.world->cells[i], g_dpvs.frustumPlanes, 4, dlightBits );
				}
			} else {
				for ( i = 0; i < tr.world->cellCount; ++i )
					R_AddCellSurfaces( &tr.world->cells[i], g_dpvs.frustumPlanes, 4, dlightBits );
				for ( i = 0; i < tr.world->cullGroupCount; ++i )
					R_AddCullGroupDPVS( &tr.world->cullGroups[i], g_dpvs.frustumPlanes, 4, dlightBits );
			}
		}

		R_AddSkySurfacesDPVS();

		if ( r_showCullXModels->integer == 2
			|| r_showCullBModels->integer == 2 ) {
			for ( i = 0; i < tr.world->cellCount; ++i ) {
				dpvsCellEntityLink_t *link;
				for ( link = tr.world->cells[i].entityLinks; link; link = link->next ) {
					if ( (link->entity->e.reType != RT_DOBJ || r_showCullXModels->integer == 2)
						&& (link->entity->e.reType != RT_MODEL || r_showCullBModels->integer == 2) )
						R_AddDebugBox( link->mins, link->maxs, link->entity->cullState == CULL_IN ? colorGreen : colorRed );
				}
			}
		}
	}
}

void RE_SetFarPlaneDist( float dist ) {
	if ( dist <= 0.0f )
		g_dpvs.cullDist = 0.0f;
	else
		g_dpvs.cullDist = dist;
}


int dpvs_initialSetup = 1;
