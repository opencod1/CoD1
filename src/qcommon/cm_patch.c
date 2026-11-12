#include "cm_local.h"
#include "cm_polylib.h"


#define CM_PLAYER_CURVE_CLIP()  ( ( const cvar_t * )(size_t) cm_playerCurveClip )


#define SURFACE_CLIP_EPSILON    0.125f

#define CM_DOT( a, b, i, j, k )     DotProduct( a, b )

#define PLANE_TRI_EPSILON       0.1

#define WRAP_POINT_EPSILON      0.1
#define POINT_EPSILON           0.1
#define NORMAL_EPSILON          0.0001
#define DIST_EPSILON            0.02

#define MAX_FACETS              1024

#define CM_MAX_MAP_BOUNDS       131072.0f

#define CM_SIDE_FRONT           0
#define CM_SIDE_BACK            1
#define CM_SIDE_ON              2

#define CM_FACET_LOWER          0
#define CM_FACET_UPPER          1
#define CM_FACET_QUAD           ( -1 )

/* CM_EdgePlaneNum's edge names */
#define CM_EDGE_BOTTOM          0
#define CM_EDGE_RIGHT           1
#define CM_EDGE_TOP             2
#define CM_EDGE_LEFT            3
#define CM_EDGE_DIAG_DESC       4
#define CM_EDGE_DIAG_ASC        5

#define CM_EDGE_PLANE_PUSH      4.0f

#define CM_BEVEL_MIN_LENGTH     0.5

patchPlane_t planes[MAX_PATCH_PLANES];
int numPlanes;

int c_totalPatchSurfaces;
int c_totalPatchEdges;

int CM_SignbitsForNormal( const vec3_t normal ) {
	int bits, j;

	bits = 0;
	for ( j = 0; j < 3; j++ ) {
		if ( normal[j] < 0.0f ) {
			bits |= 1 << j;
		}
	}
	return bits;
}

qboolean CM_PlaneFromPoints( vec4_t plane, const vec3_t a, const vec3_t b,
							 const vec3_t c ) {
	vec3_t d1, d2;

	VectorSubtract( b, a, d1 );
	VectorSubtract( c, a, d2 );
	CrossProduct( d2, d1, plane );

	if ( VectorNormalize( plane ) == 0.0f ) {
		return qfalse;
	}

	plane[3] = DotProduct( a, plane );
	return qtrue;
}

/*
=====================
CM_NeedsSubdivision

Returns true if the given quadratic curve is not flat enough for our
collision detection purposes
=====================
*/
qboolean CM_NeedsSubdivision( const vec3_t a, const vec3_t b, const vec3_t c,
                              int maxError ) {
	float delta[3];
	float dist;
	int i;

	for ( i = 0; i < 3; i++ ) {
		delta[i] = ( (float)a[i] + c[i] ) - 2 * b[i];
	}

	dist = sqrt( CM_DOT( delta, delta, 2, 1, 0 ) );

	return ( dist * 0.25f > (float)maxError );
}

/*
=================
CM_Subdivide

a, b, and c are control points.
the subdivided sequence will be: a, out1, out2, out3, c
=================
*/
void CM_Subdivide( const vec3_t a, const vec3_t b, const vec3_t c,
                   vec3_t out1, vec3_t out2, vec3_t out3 ) {
	int i;

	for ( i = 0; i < 3; i++ ) {
		out1[i] = 0.5f * ( a[i] + b[i] );
		out3[i] = 0.5f * ( b[i] + c[i] );
		out2[i] = 0.5f * ( out1[i] + out3[i] );
	}
}

/*
==================
CM_TransposeGrid

Swaps the rows and columns in place
==================
*/
void CM_TransposeGrid( cGrid_t *grid ) {
	int i, j, l;
	vec3_t temp;
	qboolean tempWrap;

	if ( grid->width > grid->height ) {
		for ( i = 0; i < grid->height; i++ ) {
			for ( j = i + 1; j < grid->width; j++ ) {
				if ( j < grid->height ) {
					VectorCopy( grid->points[i][j], temp );
					VectorCopy( grid->points[j][i], grid->points[i][j] );
					VectorCopy( temp, grid->points[j][i] );
				} else {
					VectorCopy( grid->points[j][i], grid->points[i][j] );
				}
			}
		}
	} else {
		for ( i = 0; i < grid->width; i++ ) {
			for ( j = i + 1; j < grid->height; j++ ) {
				if ( j < grid->width ) {
					VectorCopy( grid->points[j][i], temp );
					VectorCopy( grid->points[i][j], grid->points[j][i] );
					VectorCopy( temp, grid->points[i][j] );
				} else {
					VectorCopy( grid->points[i][j], grid->points[j][i] );
				}
			}
		}
	}

	l = grid->width;
	grid->width = grid->height;
	grid->height = l;

	tempWrap = grid->wrapWidth;
	grid->wrapWidth = grid->wrapHeight;
	grid->wrapHeight = tempWrap;
}

/*
=====================
CM_SetGridWrapWidth

If the left and right columns are exactly equal, set grid->wrapWidth true
=====================
*/
void CM_SetGridWrapWidth( cGrid_t *grid ) {
	int i, j;
	float d;

	for ( i = 0; i < grid->height; i++ ) {
		for ( j = 0; j < 3; j++ ) {
			d = (float)grid->points[0][i][j] - grid->points[grid->width - 1][i][j];
			if ( d < -WRAP_POINT_EPSILON || d > WRAP_POINT_EPSILON ) {
				break;
			}
		}
		if ( j != 3 ) {
			break;
		}
	}

	grid->wrapWidth = ( i == grid->height );
}

void CM_SubdivideGridColumns( cGrid_t *grid, int maxError ) {
	int i, j, k;
	vec3_t prev, mid, next;

	for ( i = 0; i < grid->width - 2; ) {
		for ( j = 0; j < grid->height; j++ ) {
			if ( CM_NeedsSubdivision( grid->points[i][j], grid->points[i + 1][j],
									  grid->points[i + 2][j], maxError ) ) {
				break;
			}
		}

		if ( j == grid->height ) {
			i += 2;
			continue;
		}

		for ( j = 0; j < grid->height; j++ ) {
			VectorCopy( grid->points[i][j], prev );
			VectorCopy( grid->points[i + 1][j], mid );
			VectorCopy( grid->points[i + 2][j], next );

			for ( k = grid->width - 1; k > i + 1; k-- ) {
				VectorCopy( grid->points[k][j], grid->points[k + 2][j] );
			}

			CM_Subdivide( prev, mid, next, grid->points[i + 1][j],
						  grid->points[i + 2][j], grid->points[i + 3][j] );
		}

		grid->width += 2;
	}
}

/*
==================
CM_ComparePoints
==================
*/
qboolean CM_ComparePoints( const vec3_t a, const vec3_t b ) {
	float d;

	d = (double)a[0] - b[0];
	if ( d < -POINT_EPSILON || d > POINT_EPSILON ) {
		return qfalse;
	}
	d = (double)a[1] - b[1];
	if ( d < -POINT_EPSILON || d > POINT_EPSILON ) {
		return qfalse;
	}
	d = (double)a[2] - b[2];
	if ( d < -POINT_EPSILON || d > POINT_EPSILON ) {
		return qfalse;
	}
	return qtrue;
}

/*
============================
CM_RemoveDegenerateColumns

If two adjacent columns are identical, drop one of them.
============================
*/
void CM_RemoveDegenerateColumns( cGrid_t *grid ) {
	int i, j, k;

	for ( i = 0; i < grid->width - 1; i++ ) {
		for ( j = 0; j < grid->height; j++ ) {
			if ( !CM_ComparePoints( grid->points[i][j], grid->points[i + 1][j] ) ) {
				break;
			}
		}

		if ( j != grid->height ) {
			continue;   /* not degenerate */
		}

		for ( j = 0; j < grid->height; j++ ) {
			for ( k = i + 2; k < grid->width; k++ ) {
				VectorCopy( grid->points[k][j], grid->points[k - 1][j] );
			}
		}
		grid->width--;

		/* recheck the column that shifted into this slot */
		i--;
	}
}

/*
=================
CM_PlaneEqual
=================
*/
qboolean CM_PlaneEqual( float *p, float *plane, int *flipped ) {
	vec4_t invplane;

	if ( fabs( (double)p[0] - plane[0] ) < NORMAL_EPSILON
		 && fabs( (double)p[1] - plane[1] ) < NORMAL_EPSILON
		 && fabs( (double)p[2] - plane[2] ) < NORMAL_EPSILON
		 && fabs( (double)p[3] - plane[3] ) < DIST_EPSILON ) {
		*flipped = qfalse;
		return qtrue;
	}

	VectorNegate( plane, invplane );
	invplane[3] = -plane[3];

	if ( fabs( (float)p[0] - invplane[0] ) < NORMAL_EPSILON
		 && fabs( (double)p[1] - invplane[1] ) < NORMAL_EPSILON
		 && fabs( (double)p[2] - invplane[2] ) < NORMAL_EPSILON
		 && fabs( (double)p[3] - invplane[3] ) < DIST_EPSILON ) {
		*flipped = qtrue;
		return qtrue;
	}

	return qfalse;
}

/*
=================
CM_SnapVector
=================
*/
void CM_SnapVector( vec3_t normal ) {
	int i;

	for ( i = 0; i < 3; i++ ) {
		if ( fabs( (float)normal[i] - 1.0f ) < NORMAL_EPSILON ) {
			VectorClear( normal );
			normal[i] = 1.0f;
			return;
		}
		if ( fabs( (float)normal[i] - -1.0f ) < NORMAL_EPSILON ) {
			VectorClear( normal );
			normal[i] = -1.0f;
			return;
		}
	}
}

int CM_FindPlane2( const vec4_t plane, int *flipped ) {
	int i;

	for ( i = 0; i < numPlanes; i++ ) {
		if ( CM_PlaneEqual( planes[i].plane, ( float * ) plane,
							flipped ) ) {
			return i;
		}
	}

	if ( numPlanes == MAX_PATCH_PLANES ) {
		Com_Error( ERR_DROP, "\x15" "MAX_PATCH_PLANES" );
	}

	planes[numPlanes].plane[0] = plane[0];
	planes[numPlanes].plane[1] = plane[1];
	planes[numPlanes].plane[2] = plane[2];
	planes[numPlanes].plane[3] = plane[3];
	planes[numPlanes].signbits = CM_SignbitsForNormal( plane );

	numPlanes++;

	*flipped = qfalse;

	return numPlanes - 1;
}

/*
=================
CM_FindPlane
=================
*/
int CM_FindPlane( const vec3_t p1, const vec3_t p2, const vec3_t p3 ) {
	float plane[4];
	int i;
	float d;

	if ( !CM_PlaneFromPoints( plane, p1, p2, p3 ) ) {
		return -1;
	}

	// see if the points are close enough to an existing plane
	for ( i = 0; i < numPlanes; i++ ) {
		if ( CM_DOT( plane, planes[i].plane, 1, 2, 0 ) < 0 ) {
			continue;   // allow backwards planes?
		}

		d = CM_DOT( p1, planes[i].plane, 2, 1, 0 ) - planes[i].plane[3];
		if ( d < -PLANE_TRI_EPSILON || d > PLANE_TRI_EPSILON ) {
			continue;
		}

		d = CM_DOT( p2, planes[i].plane, 2, 1, 0 ) - planes[i].plane[3];
		if ( d < -PLANE_TRI_EPSILON || d > PLANE_TRI_EPSILON ) {
			continue;
		}

		d = CM_DOT( p3, planes[i].plane, 2, 1, 0 ) - planes[i].plane[3];
		if ( d < -PLANE_TRI_EPSILON || d > PLANE_TRI_EPSILON ) {
			continue;
		}

		// found it
		return i;
	}

	// add a new plane
	if ( numPlanes == MAX_PATCH_PLANES ) {
		Com_Error( ERR_DROP, "\x15" "MAX_PATCH_PLANES" );
	}

	planes[numPlanes].plane[0] = plane[0];
	planes[numPlanes].plane[1] = plane[1];
	planes[numPlanes].plane[2] = plane[2];
	planes[numPlanes].plane[3] = plane[3];
	planes[numPlanes].signbits = CM_SignbitsForNormal( plane );

	numPlanes++;

	return numPlanes - 1;
}

/*
=====================
CM_PointOnPlaneSide
=====================
*/
int CM_PointOnPlaneSide( const vec3_t p, int planeNum ) {
	const float *plane;
	float d;

	if ( planeNum == -1 ) {
		return CM_SIDE_ON;
	}

	plane = planes[planeNum].plane;
	d = ( (double)plane[2] * p[2] + (double)plane[1] * p[1] )
		+ (double)plane[0] * p[0] - plane[3];

	if ( d > PLANE_TRI_EPSILON ) {
		return CM_SIDE_FRONT;
	}
	if ( d < -PLANE_TRI_EPSILON ) {
		return CM_SIDE_BACK;
	}
	return CM_SIDE_ON;
}

int CM_GridPlane( int gridPlanes[MAX_GRID_SIZE][MAX_GRID_SIZE][2],
                  int i, int j, int tri ) {
	int p;

	p = gridPlanes[i][j][tri];
	if ( p != -1 ) {
		return p;
	}

	p = gridPlanes[i][j][!tri];
	if ( p != -1 ) {
		return p;
	}

	return -1;
}

/*
=================
CM_EdgePlaneNum
=================
*/
int CM_EdgePlaneNum( const cGrid_t *grid,
					 int gridPlanes[MAX_GRID_SIZE][MAX_GRID_SIZE][2],
					 int i, int j, int k ) {
	const float *p1, *p2;
	vec3_t up;
	int p;

	switch ( k ) {
	case CM_EDGE_BOTTOM:
		p1 = grid->points[i][j];
		p2 = grid->points[i + 1][j];
		p = CM_GridPlane( gridPlanes, i, j, 0 );
		if ( p < 0 ) {
			return -1;
		}
		VectorMA( p1, CM_EDGE_PLANE_PUSH, planes[p].plane, up );
		return CM_FindPlane( p1, p2, up );

	case CM_EDGE_TOP:
		p1 = grid->points[i][j + 1];
		p2 = grid->points[i + 1][j + 1];
		p = CM_GridPlane( gridPlanes, i, j, 1 );
		if ( p < 0 ) {
			return -1;
		}
		VectorMA( p1, CM_EDGE_PLANE_PUSH, planes[p].plane, up );
		return CM_FindPlane( p2, p1, up );

	case CM_EDGE_LEFT:
		p1 = grid->points[i][j];
		p2 = grid->points[i][j + 1];
		p = CM_GridPlane( gridPlanes, i, j, 1 );
		if ( p < 0 ) {
			return -1;
		}
		VectorMA( p1, CM_EDGE_PLANE_PUSH, planes[p].plane, up );
		return CM_FindPlane( p2, p1, up );

	case CM_EDGE_RIGHT:
		p1 = grid->points[i + 1][j];
		p2 = grid->points[i + 1][j + 1];
		p = CM_GridPlane( gridPlanes, i, j, 0 );
		if ( p < 0 ) {
			return -1;
		}
		VectorMA( p1, CM_EDGE_PLANE_PUSH, planes[p].plane, up );
		return CM_FindPlane( p1, p2, up );

	case CM_EDGE_DIAG_DESC:
		p1 = grid->points[i + 1][j + 1];
		p2 = grid->points[i][j];
		p = CM_GridPlane( gridPlanes, i, j, 0 );
		if ( p < 0 ) {
			return -1;
		}
		VectorMA( p1, CM_EDGE_PLANE_PUSH, planes[p].plane, up );
		return CM_FindPlane( p1, p2, up );

	case CM_EDGE_DIAG_ASC:
		p1 = grid->points[i][j];
		p2 = grid->points[i + 1][j + 1];
		p = CM_GridPlane( gridPlanes, i, j, 1 );
		if ( p < 0 ) {
			return -1;
		}
		VectorMA( p1, CM_EDGE_PLANE_PUSH, planes[p].plane, up );
		return CM_FindPlane( p1, p2, up );
	}

	Com_Error( ERR_DROP, "\x15" "CM_EdgePlaneNum: bad edge name" );
	return -1;
}

void CM_SetBorderInward( facet_t *facet, const cGrid_t *grid,
						 int gridPlanes[MAX_GRID_SIZE][MAX_GRID_SIZE][2],
						 int i, int j, int which ) {
	const float *points[4];
	int numPoints;
	int k, l, side;
	int front, back;

	( void ) gridPlanes;

	switch ( which ) {
	case CM_FACET_LOWER:
		points[0] = grid->points[i][j];
		points[1] = grid->points[i + 1][j];
		points[2] = grid->points[i + 1][j + 1];
		numPoints = 3;
		break;

	case CM_FACET_UPPER:
		points[0] = grid->points[i + 1][j + 1];
		points[1] = grid->points[i][j + 1];
		points[2] = grid->points[i][j];
		numPoints = 3;
		break;

	case CM_FACET_QUAD:
		points[0] = grid->points[i][j];
		points[1] = grid->points[i + 1][j];
		points[2] = grid->points[i + 1][j + 1];
		points[3] = grid->points[i][j + 1];
		numPoints = 4;
		break;

	default:
		numPoints = 0;
		Com_Error( ERR_FATAL, "\x15" "CM_SetBorderInward: bad parameter" );
		break;
	}

	for ( k = 0; k < facet->numBorders; k++ ) {
		front = 0;
		back = 0;

		for ( l = 0; l < numPoints; l++ ) {
			side = CM_PointOnPlaneSide( points[l], facet->borderPlanes[k] );
			if ( side == CM_SIDE_FRONT ) {
				front++;
			} else if ( side == CM_SIDE_BACK ) {
				back++;
			}
		}

		if ( front && !back ) {
			facet->borderInward[k] = qtrue;
		} else if ( back && !front ) {
			facet->borderInward[k] = qfalse;
		} else if ( !front && !back ) {
			facet->borderPlanes[k] = -1;
		} else {
			Com_DPrintf( "WARNING: CM_SetBorderInward: mixed plane sides\n" );
			facet->borderInward[k] = qfalse;
		}
	}
}

qboolean CM_ValidateFacet( const facet_t *facet ) {
	vec4_t plane;
	vec3_t bounds[2];
	winding_t *w;
	int j;

	if ( facet->surfacePlane == -1 ) {
		return qfalse;
	}

	plane[0] = planes[facet->surfacePlane].plane[0];
	plane[1] = planes[facet->surfacePlane].plane[1];
	plane[2] = planes[facet->surfacePlane].plane[2];
	plane[3] = planes[facet->surfacePlane].plane[3];
	w = BaseWindingForPlane( plane, plane[3] );

	for ( j = 0; j < facet->numBorders && w; j++ ) {
		if ( facet->borderPlanes[j] == -1 ) {
			FreeWinding( w );
			return qfalse;
		}
		plane[0] = planes[facet->borderPlanes[j]].plane[0];
		plane[1] = planes[facet->borderPlanes[j]].plane[1];
		plane[2] = planes[facet->borderPlanes[j]].plane[2];
		plane[3] = planes[facet->borderPlanes[j]].plane[3];
		if ( !facet->borderInward[j] ) {
			plane[0] = -plane[0];
			plane[1] = -plane[1];
			plane[2] = -plane[2];
			plane[3] = -plane[3];
		}
		ChopWindingInPlace( &w, plane, plane[3], 0.1f );
	}

	if ( !w ) {
		return qfalse;
	}

	WindingBounds( w, bounds[0], bounds[1] );
	FreeWinding( w );

	for ( j = 0; j < 3; j++ ) {
		if ( bounds[1][j] - bounds[0][j] > CM_MAX_MAP_BOUNDS ) {
			return qfalse;
		}
		if ( bounds[0][j] >= CM_MAX_MAP_BOUNDS ) {
			return qfalse;
		}
		if ( bounds[1][j] <= -CM_MAX_MAP_BOUNDS ) {
			return qfalse;
		}
	}

	return qtrue;
}

void CM_AddFacetBevels( facet_t *facet ) {
	vec4_t plane, newplane;
	vec3_t mins, maxs, vec, vec2;
	winding_t *w, *w2;
	qboolean hasBack;
	float d;
	int i, j, k, l, next;
	int axis, dir, flipped;

	plane[0] = planes[facet->surfacePlane].plane[0];
	plane[1] = planes[facet->surfacePlane].plane[1];
	plane[2] = planes[facet->surfacePlane].plane[2];
	plane[3] = planes[facet->surfacePlane].plane[3];
	w = BaseWindingForPlane( plane, plane[3] );

	for ( j = 0; j < facet->numBorders && w; j++ ) {
		if ( facet->borderPlanes[j] == facet->surfacePlane ) {
			continue;
		}
		plane[0] = planes[facet->borderPlanes[j]].plane[0];
		plane[1] = planes[facet->borderPlanes[j]].plane[1];
		plane[2] = planes[facet->borderPlanes[j]].plane[2];
		plane[3] = planes[facet->borderPlanes[j]].plane[3];
		if ( !facet->borderInward[j] ) {
			plane[0] = -plane[0];
			plane[1] = -plane[1];
			plane[2] = -plane[2];
			plane[3] = -plane[3];
		}
		ChopWindingInPlace( &w, plane, plane[3], 0.1f );
	}

	if ( !w ) {
		return;
	}

	WindingBounds( w, mins, maxs );

	for ( axis = 0; axis < 3; axis++ ) {
		for ( dir = -1; dir <= 1; dir += 2 ) {
			VectorClear( plane );
			plane[axis] = ( float ) dir;
			if ( dir == 1 ) {
				plane[3] = maxs[axis];
			} else {
				plane[3] = -mins[axis];
			}

			if ( CM_PlaneEqual( planes[facet->surfacePlane].plane,
								plane, &flipped ) ) {
				continue;
			}

			for ( i = 0; i < facet->numBorders; i++ ) {
				if ( CM_PlaneEqual( planes[facet->borderPlanes[i]].plane,
									plane, &flipped ) ) {
					break;
				}
			}
			if ( i != facet->numBorders ) {
				continue;
			}

			if ( facet->numBorders > MAX_FACET_BORDERS ) {
				Com_Printf( "ERROR: too many bevels\n" );
			}
			facet->borderPlanes[facet->numBorders] =
				CM_FindPlane2( plane, &flipped );
			facet->borderNoAdjust[facet->numBorders] = qfalse;
			facet->borderInward[facet->numBorders] = flipped;
			facet->numBorders++;
		}
	}

	for ( j = 0; j < w->numpoints; j++ ) {
		next = ( j + 1 ) % w->numpoints;
		VectorSubtract( w->p[j], w->p[next], vec );

		if ( VectorNormalize( vec ) < CM_BEVEL_MIN_LENGTH ) {
			continue;
		}

		CM_SnapVector( vec );

		for ( k = 0; k < 3; k++ ) {
			if ( vec[k] == -1.0f || vec[k] == 1.0f ) {
				break;
			}
		}
		if ( k < 3 ) {
			continue;
		}

		for ( axis = 0; axis < 3; axis++ ) {
			for ( dir = -1; dir <= 1; dir += 2 ) {
				VectorClear( vec2 );
				vec2[axis] = ( float ) dir;
				CrossProduct( vec, vec2, plane );
				if ( VectorNormalize( plane ) < CM_BEVEL_MIN_LENGTH ) {
					continue;
				}
				plane[3] = DotProduct( w->p[j], plane );

				hasBack = qfalse;
				for ( l = 0; l < w->numpoints; l++ ) {
					d = DotProduct( w->p[l], plane ) - plane[3];
					if ( d > PLANE_TRI_EPSILON ) {
						break;
					}
					if ( d < -PLANE_TRI_EPSILON ) {
						hasBack = qtrue;
					}
				}
				if ( l < w->numpoints || !hasBack ) {
					continue;
				}

				for ( i = 0; i < facet->numBorders; i++ ) {
					if ( CM_PlaneEqual(
							 planes[facet->borderPlanes[i]].plane,
							 plane, &flipped ) ) {
						break;
					}
				}
				if ( i != facet->numBorders ) {
					continue;
				}

				if ( facet->numBorders > MAX_FACET_BORDERS ) {
					Com_Printf( "ERROR: too many bevels\n" );
				}
				facet->borderPlanes[facet->numBorders] =
					CM_FindPlane2( plane, &flipped );

				for ( i = 0; i < facet->numBorders; i++ ) {
					if ( facet->borderPlanes[facet->numBorders]
						 == facet->borderPlanes[i] ) {
						Com_Printf( "WARNING: bevel plane already used\n" );
					}
				}

				facet->borderNoAdjust[facet->numBorders] = qfalse;
				facet->borderInward[facet->numBorders] = flipped;

				w2 = CopyWinding( w );
				{
					int planeNum = facet->borderPlanes[facet->numBorders];
					qboolean inward = facet->borderInward[facet->numBorders];
					newplane[0] = planes[planeNum].plane[0];
					newplane[1] = planes[planeNum].plane[1];
					newplane[2] = planes[planeNum].plane[2];
					newplane[3] = planes[planeNum].plane[3];
					if ( !inward ) {
						newplane[0] = -newplane[0];
						newplane[1] = -newplane[1];
						newplane[2] = -newplane[2];
						newplane[3] = -newplane[3];
					}
				}
				ChopWindingInPlace( &w2, newplane, newplane[3],
									0.1f );
				if ( !w2 ) {
					Com_DPrintf(
						"WARNING: CM_AddFacetBevels... invalid bevel\n" );
					continue;
				}
				FreeWinding( w2 );
				facet->numBorders++;
			}
		}
	}

	FreeWinding( w );

	facet->borderPlanes[facet->numBorders] = facet->surfacePlane;
	facet->borderNoAdjust[facet->numBorders] = qfalse;
	facet->borderInward[facet->numBorders] = qtrue;
	facet->numBorders++;
}

/*
=========================
CM_PatchCollideFromGrid
=========================
*/
void CM_PatchCollideFromGrid( const cGrid_t *grid, patchCollide_t *pf ) {
	int i, j;
	const float *p1, *p2, *p3;
	int gridPlanes[MAX_GRID_SIZE][MAX_GRID_SIZE][2];
	facet_t *facet;
	int borders[4];
	int noAdjust[4];
	facet_t facets[MAX_FACETS];
	int numFacets;

	numPlanes = 0;
	numFacets = 0;

	// find the planes for each triangle of the grid
	for ( i = 0; i < grid->width - 1; i++ ) {
		for ( j = 0; j < grid->height - 1; j++ ) {
			p1 = grid->points[i][j];
			p2 = grid->points[i + 1][j];
			p3 = grid->points[i + 1][j + 1];
			gridPlanes[i][j][0] = CM_FindPlane( p1, p2, p3 );

			p1 = grid->points[i + 1][j + 1];
			p2 = grid->points[i][j + 1];
			p3 = grid->points[i][j];
			gridPlanes[i][j][1] = CM_FindPlane( p1, p2, p3 );
		}
	}

	// create the borders for each facet
	for ( i = 0; i < grid->width - 1; i++ ) {
		for ( j = 0; j < grid->height - 1; j++ ) {
			borders[CM_EDGE_BOTTOM] = -1;
			if ( j > 0 ) {
				borders[CM_EDGE_BOTTOM] = gridPlanes[i][j - 1][1];
			} else if ( grid->wrapHeight ) {
				borders[CM_EDGE_BOTTOM] = gridPlanes[i][grid->height - 2][1];
			}
			noAdjust[CM_EDGE_BOTTOM] = ( borders[CM_EDGE_BOTTOM] == gridPlanes[i][j][0] );
			if ( borders[CM_EDGE_BOTTOM] == -1 || noAdjust[CM_EDGE_BOTTOM] ) {
				borders[CM_EDGE_BOTTOM] = CM_EdgePlaneNum( grid, gridPlanes, i, j, CM_EDGE_BOTTOM );
			}

			borders[CM_EDGE_TOP] = -1;
			if ( j < grid->height - 2 ) {
				borders[CM_EDGE_TOP] = gridPlanes[i][j + 1][0];
			} else if ( grid->wrapHeight ) {
				borders[CM_EDGE_TOP] = gridPlanes[i][0][0];
			}
			noAdjust[CM_EDGE_TOP] = ( borders[CM_EDGE_TOP] == gridPlanes[i][j][1] );
			if ( borders[CM_EDGE_TOP] == -1 || noAdjust[CM_EDGE_TOP] ) {
				borders[CM_EDGE_TOP] = CM_EdgePlaneNum( grid, gridPlanes, i, j, CM_EDGE_TOP );
			}

			borders[CM_EDGE_LEFT] = -1;
			if ( i > 0 ) {
				borders[CM_EDGE_LEFT] = gridPlanes[i - 1][j][0];
			} else if ( grid->wrapWidth ) {
				borders[CM_EDGE_LEFT] = gridPlanes[grid->width - 2][j][0];
			}
			noAdjust[CM_EDGE_LEFT] = ( borders[CM_EDGE_LEFT] == gridPlanes[i][j][1] );
			if ( borders[CM_EDGE_LEFT] == -1 || noAdjust[CM_EDGE_LEFT] ) {
				borders[CM_EDGE_LEFT] = CM_EdgePlaneNum( grid, gridPlanes, i, j, CM_EDGE_LEFT );
			}

			borders[CM_EDGE_RIGHT] = -1;
			if ( i < grid->width - 2 ) {
				borders[CM_EDGE_RIGHT] = gridPlanes[i + 1][j][1];
			} else if ( grid->wrapWidth ) {
				borders[CM_EDGE_RIGHT] = gridPlanes[0][j][1];
			}
			noAdjust[CM_EDGE_RIGHT] = ( borders[CM_EDGE_RIGHT] == gridPlanes[i][j][0] );
			if ( borders[CM_EDGE_RIGHT] == -1 || noAdjust[CM_EDGE_RIGHT] ) {
				borders[CM_EDGE_RIGHT] = CM_EdgePlaneNum( grid, gridPlanes, i, j, CM_EDGE_RIGHT );
			}

			if ( numFacets == MAX_FACETS ) {
				Com_Error( ERR_DROP, "\x15" "MAX_FACETS" );
			}
			facet = &facets[numFacets];
			Com_Memset( facet, 0, sizeof( *facet ) );

			if ( gridPlanes[i][j][0] == gridPlanes[i][j][1] ) {
				if ( gridPlanes[i][j][0] == -1 ) {
					continue;       // degenrate
				}
				facet->surfacePlane = gridPlanes[i][j][0];
				facet->numBorders = 4;
				facet->borderPlanes[0] = borders[CM_EDGE_BOTTOM];
				facet->borderNoAdjust[0] = noAdjust[CM_EDGE_BOTTOM];
				facet->borderPlanes[1] = borders[CM_EDGE_RIGHT];
				facet->borderNoAdjust[1] = noAdjust[CM_EDGE_RIGHT];
				facet->borderPlanes[2] = borders[CM_EDGE_TOP];
				facet->borderNoAdjust[2] = noAdjust[CM_EDGE_TOP];
				facet->borderPlanes[3] = borders[CM_EDGE_LEFT];
				facet->borderNoAdjust[3] = noAdjust[CM_EDGE_LEFT];
				CM_SetBorderInward( facet, grid, gridPlanes, i, j, CM_FACET_QUAD );
				if ( CM_ValidateFacet( facet ) ) {
					CM_AddFacetBevels( facet );
					numFacets++;
				}
			} else {
				// two seperate triangles
				facet->surfacePlane = gridPlanes[i][j][0];
				facet->numBorders = 3;
				facet->borderPlanes[0] = borders[CM_EDGE_BOTTOM];
				facet->borderNoAdjust[0] = noAdjust[CM_EDGE_BOTTOM];
				facet->borderPlanes[1] = borders[CM_EDGE_RIGHT];
				facet->borderNoAdjust[1] = noAdjust[CM_EDGE_RIGHT];
				facet->borderPlanes[2] = gridPlanes[i][j][1];
				if ( facet->borderPlanes[2] == -1 ) {
					facet->borderPlanes[2] = borders[CM_EDGE_TOP];
					if ( facet->borderPlanes[2] == -1 ) {
						facet->borderPlanes[2] = CM_EdgePlaneNum( grid, gridPlanes, i, j, CM_EDGE_DIAG_DESC );
					}
				}
				CM_SetBorderInward( facet, grid, gridPlanes, i, j, CM_FACET_LOWER );
				if ( CM_ValidateFacet( facet ) ) {
					CM_AddFacetBevels( facet );
					numFacets++;
				}

				if ( numFacets == MAX_FACETS ) {
					Com_Error( ERR_DROP, "\x15" "MAX_FACETS" );
				}
				facet = &facets[numFacets];
				Com_Memset( facet, 0, sizeof( *facet ) );

				facet->surfacePlane = gridPlanes[i][j][1];
				facet->numBorders = 3;
				facet->borderPlanes[0] = borders[CM_EDGE_TOP];
				facet->borderNoAdjust[0] = noAdjust[CM_EDGE_TOP];
				facet->borderPlanes[1] = borders[CM_EDGE_LEFT];
				facet->borderNoAdjust[1] = noAdjust[CM_EDGE_LEFT];
				facet->borderPlanes[2] = gridPlanes[i][j][0];
				if ( facet->borderPlanes[2] == -1 ) {
					facet->borderPlanes[2] = borders[CM_EDGE_BOTTOM];
					if ( facet->borderPlanes[2] == -1 ) {
						facet->borderPlanes[2] = CM_EdgePlaneNum( grid, gridPlanes, i, j, CM_EDGE_DIAG_ASC );
					}
				}
				CM_SetBorderInward( facet, grid, gridPlanes, i, j, CM_FACET_UPPER );
				if ( CM_ValidateFacet( facet ) ) {
					CM_AddFacetBevels( facet );
					numFacets++;
				}
			}
		}
	}

	// copy the results out
	pf->numPlanes = numPlanes;
	pf->numFacets = numFacets;
	pf->facets = ( facet_t * ) Hunk_AllocInternal( numFacets * sizeof( *pf->facets ) );
	Com_Memcpy( pf->facets, facets, numFacets * sizeof( *pf->facets ) );
	pf->planes = ( patchPlane_t * ) Hunk_AllocInternal( numPlanes * sizeof( *pf->planes ) );
	Com_Memcpy( pf->planes, planes, numPlanes * sizeof( *pf->planes ) );
}

/*
=========================
CM_GeneratePatchCollide

Creates an internal structure that will be used to perform
collision detection with a patch mesh.

Points is packed as concatenated rows.  The patch bounds are
returned through bounds.
=========================
*/
patchCollide_t *CM_GeneratePatchCollide( int width, int height, int maxError,
										   const vec3_t *points,
										   vec3_t *bounds ) {
	patchCollide_t *pf;
	cGrid_t grid;
	int i, j;

	if ( width <= 2 || height <= 2 || !points ) {
		Com_Error( ERR_DROP,
				   "\x15" "CM_GeneratePatchFacets: bad parameters: (%i, %i, %p)",
				   width, height, points );
	}

	if ( !( width & 1 ) || !( height & 1 ) ) {
		Com_Error( ERR_DROP, "\x15"
				   "CM_GeneratePatchFacets: even sizes are invalid for quadratic meshes" );
	}

	if ( width > MAX_GRID_SIZE || height > MAX_GRID_SIZE ) {
		Com_Error( ERR_DROP,
				   "\x15" "CM_GeneratePatchFacets: source is > MAX_GRID_SIZE" );
	}

	// build a grid
	grid.width = width;
	grid.height = height;
	grid.wrapWidth = qfalse;
	grid.wrapHeight = qfalse;
	for ( i = 0; i < width; i++ ) {
		for ( j = 0; j < height; j++ ) {
			VectorCopy( points[j * width + i], grid.points[i][j] );
		}
	}

	// subdivide the grid
	CM_SetGridWrapWidth( &grid );
	CM_SubdivideGridColumns( &grid, maxError );
	CM_RemoveDegenerateColumns( &grid );

	CM_TransposeGrid( &grid );

	CM_SetGridWrapWidth( &grid );
	CM_SubdivideGridColumns( &grid, maxError );
	CM_RemoveDegenerateColumns( &grid );

	// we now have a grid of points exactly on the curve
	// the aproximate surface defined by these points will be
	// collided against
	pf = ( patchCollide_t * ) Hunk_AllocInternal( sizeof( *pf ) );
	ClearBounds( bounds[0], bounds[1] );
	for ( i = 0; i < grid.width; i++ ) {
		for ( j = 0; j < grid.height; j++ ) {
			AddPointToBounds( grid.points[i][j], bounds[0], bounds[1] );
		}
	}

	// generate a bsp tree for the surface
	CM_PatchCollideFromGrid( &grid, pf );

	// expand by one unit for epsilon purposes
	bounds[0][0] -= 1;
	bounds[0][1] -= 1;
	bounds[0][2] -= 1;

	bounds[1][0] += 1;
	bounds[1][1] += 1;
	bounds[1][2] += 1;

	return pf;
}

/*
==================================
CM_TracePointThroughPatchCollide

special case for point traces because the patch collide "brushes" have no volume
==================================
*/
void CM_TracePointThroughPatchCollide( traceWork_t *tw,
									   const patchCollide_t *pc ) {
	qboolean frontFacing[MAX_PATCH_PLANES];
	float intersection[MAX_PATCH_PLANES];
	float intersect;
	const patchPlane_t *planes;
	const facet_t *facet;
	int i, j, k;
	float offset;
	float d1;
	float d2, dist, q;

	if ( !CM_PLAYER_CURVE_CLIP()->integer || !tw->isPoint ) {
		return;
	}

	// determine the trace's relationship to all planes
	planes = pc->planes;
	for ( i = 0; i < pc->numPlanes; i++, planes++ ) {
		offset = CM_DOT( tw->offsets[planes->signbits], planes->plane, 2, 0, 1 );
		d1 = CM_DOT( tw->start, planes->plane, 0, 1, 2 ) - planes->plane[3] + offset;
		d2 = CM_DOT( tw->end, planes->plane, 2, 0, 1 ) - planes->plane[3] + offset;
		if ( d1 <= 0 ) {
			frontFacing[i] = qfalse;
		} else {
			frontFacing[i] = qtrue;
		}
		if ( d1 == d2 ) {
			intersection[i] = 99999;
		} else {
			q = d1 / ( d1 - d2 );
			intersection[i] = q;
			if ( q <= 0 ) {
				intersection[i] = 99999;
			}
		}
	}

	// see if any of the surface planes are intersected
	facet = pc->facets;
	for ( i = 0; i < pc->numFacets; i++, facet++ ) {
		if ( !frontFacing[facet->surfacePlane] ) {
			continue;
		}
		intersect = intersection[facet->surfacePlane];
		if ( intersect < 0 ) {
			continue;       // surface is behind the starting point
		}
		if ( intersect > tw->trace.fraction ) {
			continue;       // already hit something closer
		}
		for ( j = 0; j < facet->numBorders; j++ ) {
			k = facet->borderPlanes[j];
			if ( frontFacing[k] ^ facet->borderInward[j] ) {
				if ( intersection[k] > intersect ) {
					break;
				}
			} else {
				if ( intersection[k] < intersect ) {
					break;
				}
			}
		}
		if ( j == facet->numBorders ) {
			// we hit this facet
			planes = &pc->planes[facet->surfacePlane];

			// calculate intersection with a slight pushoff
			offset = CM_DOT( tw->offsets[planes->signbits], planes->plane, 2, 1, 0 );
			dist = CM_DOT( tw->start, planes->plane, 1, 2, 0 ) - planes->plane[3] + offset;
			d2 = CM_DOT( tw->end, planes->plane, 0, 1, 2 ) - planes->plane[3] + offset;
			q = ( dist - SURFACE_CLIP_EPSILON ) / ( dist - d2 );
			tw->trace.fraction = q;

			if ( q < 0 ) {
				tw->trace.fraction = 0;
			}

			VectorCopy( planes->plane, tw->trace.normal );
		}
	}
}

/*
=======================================
CM_SightTracePointThroughPatchCollide

Returns qfalse if the patch is in the way
=======================================
*/
qboolean CM_SightTracePointThroughPatchCollide( traceWork_t *tw,
												const patchCollide_t *pc ) {
	qboolean frontFacing[MAX_PATCH_PLANES];
	float intersection[MAX_PATCH_PLANES];
	float intersect;
	const patchPlane_t *planes;
	const facet_t *facet;
	int i, j, k;
	float offset;
	float d1;
	float d2, q;

	if ( !CM_PLAYER_CURVE_CLIP()->integer || !tw->isPoint ) {
		return qtrue;
	}

	// determine the trace's relationship to all planes
	planes = pc->planes;
	for ( i = 0; i < pc->numPlanes; i++, planes++ ) {
		offset = CM_DOT( tw->offsets[planes->signbits], planes->plane, 2, 0, 1 );
		d1 = CM_DOT( tw->start, planes->plane, 0, 1, 2 ) - planes->plane[3] + offset;
		d2 = CM_DOT( tw->end, planes->plane, 2, 0, 1 ) - planes->plane[3] + offset;
		if ( d1 <= 0 ) {
			frontFacing[i] = qfalse;
		} else {
			frontFacing[i] = qtrue;
		}
		if ( d1 == d2 ) {
			intersection[i] = 99999;
		} else {
			q = d1 / ( d1 - d2 );
			intersection[i] = q;
			if ( q <= 0 ) {
				intersection[i] = 99999;
			}
		}
	}

	// see if any of the surface planes are intersected
	facet = pc->facets;
	for ( i = 0; i < pc->numFacets; i++, facet++ ) {
		if ( !frontFacing[facet->surfacePlane] ) {
			continue;
		}
		intersect = intersection[facet->surfacePlane];
		if ( intersect < 0 ) {
			continue;       // surface is behind the starting point
		}
		for ( j = 0; j < facet->numBorders; j++ ) {
			k = facet->borderPlanes[j];
			if ( frontFacing[k] ^ facet->borderInward[j] ) {
				if ( intersection[k] > intersect ) {
					break;
				}
			} else {
				if ( intersection[k] < intersect ) {
					break;
				}
			}
		}
		if ( j == facet->numBorders ) {
			// we hit this facet
			planes = &pc->planes[facet->surfacePlane];

			// calculate intersection with a slight pushoff
			offset = CM_DOT( tw->offsets[planes->signbits], planes->plane, 2, 1, 0 );
			d1 = CM_DOT( tw->start, planes->plane, 1, 2, 0 ) - planes->plane[3] + offset;
			d2 = CM_DOT( tw->end, planes->plane, 0, 1, 2 ) - planes->plane[3] + offset;
			if ( d1 - d2 > 0 ) {
				if ( ( (float)d1 - SURFACE_CLIP_EPSILON ) / ( d1 - d2 ) < 1 ) {
					return qfalse;
				}
			}
		}
	}

	return qtrue;
}

/*
====================
CM_CheckFacetPlane
====================
*/
int CM_CheckFacetPlane( const float *plane, const vec3_t start, const vec3_t end,
                        float *enterFrac, float *leaveFrac, int *hit ) {
	float d1, d2;
	float f;

	*hit = qfalse;

	d1 = ( float )( ( ( (double)start[2] * plane[2] + (double)start[1] * plane[1] )
	                  + (double)plane[0] * start[0] ) - plane[3] );
	d2 = ( float )( ( ( (double)end[2] * plane[2] + (double)end[1] * plane[1] )
	                  + (double)plane[0] * end[0] ) - plane[3] );

	if ( d1 > 0.0f && ( d2 >= SURFACE_CLIP_EPSILON || d2 >= d1 ) ) {
		return qfalse;
	}

	if ( d1 <= 0.0f && d2 <= 0.0f ) {
		return qtrue;
	}

	if ( d1 > d2 ) {
		f = ( (float)d1 - SURFACE_CLIP_EPSILON ) / ( (float)d1 - d2 );
		if ( f < 0.0f ) {
			f = 0.0f;
		}
		if ( f > *enterFrac ) {
			*enterFrac = ( float )f;
			*hit = qtrue;
		}
	} else {
		f = ( (float)d1 + SURFACE_CLIP_EPSILON ) / ( (float)d1 - d2 );
		if ( f > 1.0f ) {
			f = 1.0f;
		}
		if ( f < *leaveFrac ) {
			*leaveFrac = ( float )f;
		}
	}

	return qtrue;
}

/*
=============================
CM_TraceThroughPatchCollide

Modifies tw->trace if any of the facets effect the trace.
=============================
*/
void CM_TraceThroughPatchCollide( traceWork_t *tw,
								  const patchCollide_t *pc ) {
	int i, j, hit, hitnum;
	float offset, t;
	float enterFrac, leaveFrac;
	const patchPlane_t *planes;
	const facet_t *facet;
	float plane[4];
	vec3_t startp, endp, bestplane;

	if ( tw->isPoint ) {
		CM_TracePointThroughPatchCollide( tw, pc );
		return;
	}

	facet = pc->facets;
	for ( i = 0; i < pc->numFacets; i++, facet++ ) {
		enterFrac = -1.0f;
		leaveFrac = tw->trace.fraction;
		hitnum = -1;

		planes = &pc->planes[facet->surfacePlane];
		VectorCopy( planes->plane, plane );
		plane[3] = planes->plane[3];
		if ( tw->sphere.use ) {
			plane[3] += tw->sphere.radius;

			t = CM_DOT( plane, tw->sphere.offset, 0, 2, 1 );
			if ( t > 0.0f ) {
				VectorSubtract( tw->start, tw->sphere.offset, startp );
				VectorSubtract( tw->end, tw->sphere.offset, endp );
			} else {
				VectorAdd( tw->start, tw->sphere.offset, startp );
				VectorAdd( tw->end, tw->sphere.offset, endp );
			}
		} else {
			offset = CM_DOT( tw->offsets[planes->signbits], plane, 2, 1, 0 );
			plane[3] -= offset;
			VectorCopy( tw->start, startp );
			VectorCopy( tw->end, endp );
		}

		if ( !CM_CheckFacetPlane( plane, startp, endp, &enterFrac, &leaveFrac,
								  &hit ) ) {
			continue;
		}
		if ( hit ) {
			VectorCopy( plane, bestplane );
		}

		for ( j = 0; j < facet->numBorders; j++ ) {
			planes = &pc->planes[facet->borderPlanes[j]];
			if ( facet->borderInward[j] ) {
				VectorNegate( planes->plane, plane );
				plane[3] = -planes->plane[3];
			} else {
				VectorCopy( planes->plane, plane );
				plane[3] = planes->plane[3];
			}
			if ( tw->sphere.use ) {
				plane[3] += tw->sphere.radius;

				t = CM_DOT( plane, tw->sphere.offset, 0, 2, 1 );
				if ( t > 0.0f ) {
					VectorSubtract( tw->start, tw->sphere.offset, startp );
					VectorSubtract( tw->end, tw->sphere.offset, endp );
				} else {
					VectorAdd( tw->start, tw->sphere.offset, startp );
					VectorAdd( tw->end, tw->sphere.offset, endp );
				}
			} else {
				offset = CM_DOT( tw->offsets[planes->signbits], plane, 2, 1, 0 );
				plane[3] += (float)( fabs( offset ) );
				VectorCopy( tw->start, startp );
				VectorCopy( tw->end, endp );
			}

			if ( !CM_CheckFacetPlane( plane, startp, endp, &enterFrac,
									  &leaveFrac, &hit ) ) {
				break;
			}
			if ( hit ) {
				hitnum = j;
				VectorCopy( plane, bestplane );
			}
		}
		if ( j < facet->numBorders ) {
			continue;
		}
		if ( hitnum == facet->numBorders - 1 ) {
			continue;
		}

		if ( enterFrac < leaveFrac && enterFrac >= 0.0f ) {
			if ( enterFrac < tw->trace.fraction ) {
				if ( enterFrac < 0.0f ) {
					enterFrac = 0.0f;
				}
				tw->trace.fraction = enterFrac;
				VectorCopy( bestplane, tw->trace.normal );
			}
		}
	}
}

/*
==================================
CM_SightTraceThroughPatchCollide
==================================
*/
qboolean CM_SightTraceThroughPatchCollide( traceWork_t *tw,
										   const patchCollide_t *pc ) {
	int i, j, hit, hitnum;
	float offset, t;
	float enterFrac, leaveFrac;
	const patchPlane_t *planes;
	const facet_t *facet;
	float plane[4];
	vec3_t startp, endp;

	if ( tw->isPoint ) {
		return CM_SightTracePointThroughPatchCollide( tw, pc );
	}

	facet = pc->facets;
	for ( i = 0; i < pc->numFacets; i++, facet++ ) {
		enterFrac = -1.0f;
		leaveFrac = 1.0f;
		hitnum = -1;

		planes = &pc->planes[facet->surfacePlane];
		VectorCopy( planes->plane, plane );
		plane[3] = planes->plane[3];
		if ( tw->sphere.use ) {
			plane[3] += tw->sphere.radius;

			t = CM_DOT( plane, tw->sphere.offset, 0, 2, 1 );
			if ( t > 0.0f ) {
				VectorSubtract( tw->start, tw->sphere.offset, startp );
				VectorSubtract( tw->end, tw->sphere.offset, endp );
			} else {
				VectorAdd( tw->start, tw->sphere.offset, startp );
				VectorAdd( tw->end, tw->sphere.offset, endp );
			}
		} else {
			offset = CM_DOT( tw->offsets[planes->signbits], plane, 2, 1, 0 );
			plane[3] -= offset;
			VectorCopy( tw->start, startp );
			VectorCopy( tw->end, endp );
		}

		if ( !CM_CheckFacetPlane( plane, startp, endp, &enterFrac, &leaveFrac,
								  &hit ) ) {
			continue;
		}

		for ( j = 0; j < facet->numBorders; j++ ) {
			planes = &pc->planes[facet->borderPlanes[j]];
			if ( facet->borderInward[j] ) {
				VectorNegate( planes->plane, plane );
				plane[3] = -planes->plane[3];
			} else {
				VectorCopy( planes->plane, plane );
				plane[3] = planes->plane[3];
			}
			if ( tw->sphere.use ) {
				plane[3] += tw->sphere.radius;

				t = CM_DOT( plane, tw->sphere.offset, 0, 2, 1 );
				if ( t > 0.0f ) {
					VectorSubtract( tw->start, tw->sphere.offset, startp );
					VectorSubtract( tw->end, tw->sphere.offset, endp );
				} else {
					VectorAdd( tw->start, tw->sphere.offset, startp );
					VectorAdd( tw->end, tw->sphere.offset, endp );
				}
			} else {
				offset = CM_DOT( tw->offsets[planes->signbits], plane, 2, 1, 0 );
				plane[3] += (float)( fabs( offset ) );
				VectorCopy( tw->start, startp );
				VectorCopy( tw->end, endp );
			}

			if ( !CM_CheckFacetPlane( plane, startp, endp, &enterFrac,
									  &leaveFrac, &hit ) ) {
				break;
			}
			if ( hit ) {
				hitnum = j;
			}
		}
		if ( j < facet->numBorders ) {
			continue;
		}
		if ( hitnum == facet->numBorders - 1 ) {
			continue;
		}

		if ( enterFrac < leaveFrac && enterFrac >= 0.0f ) {
			return qfalse;
		}
	}

	return qtrue;
}

/*
===============================
CM_PositionTestInPatchCollide
===============================
*/
qboolean CM_PositionTestInPatchCollide( traceWork_t *tw,
										const patchCollide_t *pc ) {
	int i, j;
	float offset, t;
	const patchPlane_t *planes;
	const facet_t *facet;
	float plane[4];
	float startp[3];

	if ( tw->isPoint ) {
		return qfalse;
	}

	facet = pc->facets;
	for ( i = 0; i < pc->numFacets; i++, facet++ ) {
		planes = &pc->planes[facet->surfacePlane];
		VectorCopy( planes->plane, plane );
		plane[3] = planes->plane[3];
		if ( tw->sphere.use ) {
			plane[3] += tw->sphere.radius;

			t = CM_DOT( plane, tw->sphere.offset, 0, 2, 1 );
			if ( t > 0 ) {
				VectorSubtract( tw->start, tw->sphere.offset, startp );
			} else {
				VectorAdd( tw->start, tw->sphere.offset, startp );
			}
		} else {
			offset = CM_DOT( tw->offsets[planes->signbits], plane, 2, 1, 0 );
			plane[3] -= offset;
			VectorCopy( tw->start, startp );
		}

		if ( CM_DOT( plane, startp, 2, 1, 0 ) - plane[3] > 0.0f ) {
			continue;
		}

		for ( j = 0; j < facet->numBorders; j++ ) {
			planes = &pc->planes[facet->borderPlanes[j]];
			if ( facet->borderInward[j] ) {
				VectorNegate( planes->plane, plane );
				plane[3] = -planes->plane[3];
			} else {
				VectorCopy( planes->plane, plane );
				plane[3] = planes->plane[3];
			}
			if ( tw->sphere.use ) {
				plane[3] += tw->sphere.radius;

				t = CM_DOT( plane, tw->sphere.offset, 0, 2, 1 );
				if ( t > 0.0f ) {
					VectorSubtract( tw->start, tw->sphere.offset, startp );
				} else {
					VectorAdd( tw->start, tw->sphere.offset, startp );
				}
			} else {
				offset = CM_DOT( tw->offsets[planes->signbits], plane, 2, 1, 0 );
				plane[3] += fabs( offset );
				VectorCopy( tw->start, startp );
			}

			if ( CM_DOT( plane, startp, 2, 1, 0 ) - plane[3] > 0.0f ) {
				break;
			}
		}
		if ( j < facet->numBorders ) {
			continue;
		}
		// inside this patch facet
		return qtrue;
	}
	return qfalse;
}
