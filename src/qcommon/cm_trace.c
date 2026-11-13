#include "cm_local.h"


#define CM_TEMP_BOX_HANDLE      BOX_MODEL_HANDLE
#define CM_TEMP_CAPSULE_HANDLE  CAPSULE_MODEL_HANDLE

#define SURFACE_CLIP_EPSILON    0.125f

/* dot product, subtract and add without rounding in between */
#define CM_DotProductR( x, y, a, b, c ) \
	( ( float )( x )[a] * ( y )[a] + ( float )( x )[b] * ( y )[b] + \
	  ( float )( x )[c] * ( y )[c] )
#define CM_VectorSubtractR( a, b, c ) \
	( ( c )[0] = ( float )( a )[0] - ( b )[0], \
	  ( c )[1] = ( float )( a )[1] - ( b )[1], \
	  ( c )[2] = ( float )( a )[2] - ( b )[2] )
#define CM_VectorAddR( a, b, c ) \
	( ( c )[0] = ( float )( a )[0] + ( b )[0], \
	  ( c )[1] = ( float )( a )[1] + ( b )[1], \
	  ( c )[2] = ( float )( a )[2] + ( b )[2] )

#define CM_BRUSH_DOT( x, y, a, b, c )   DotProduct( x, y )
#define CM_BRUSH_SUBTRACT( a, b, c )    VectorSubtract( a, b, c )
#define CM_BRUSH_ADD( a, b, c )         VectorAdd( a, b, c )
#define CM_SIGHT_ENTER_FRAC             enterFrac
#define CM_TRACE_ENTER_FRAC             enterFrac

float CM_Q_fabs( float v ) {
	int i = *( int * )&v & 0x7FFFFFFF;

	return *( float * )&i;
}

void RotatePoint( vec3_t point, vec3_t matrix[3] ) {
	vec3_t tvec;

	VectorCopy( point, tvec );
	point[0] = DotProduct( matrix[0], tvec );
	point[1] = DotProduct( matrix[1], tvec );
	point[2] = DotProduct( matrix[2], tvec );
}

void TransposeMatrix( vec3_t in[3], vec3_t out[3] ) {
	int i, j;

	for ( i = 0; i < 3; i++ ) {
		for ( j = 0; j < 3; j++ ) {
			out[i][j] = in[j][i];
		}
	}
}

void CreateRotationMatrix( const vec3_t angles, vec3_t matrix[3] ) {
	AngleVectors( angles, matrix[0], matrix[1], matrix[2] );
	VectorInverse( matrix[1] );
}

void CM_ProjectPointOntoVector( const vec3_t point, const vec3_t vStart,
								const vec3_t vDir, vec3_t vProj ) {
	vec3_t pVec;

	VectorSubtract( point, vStart, pVec );
	VectorMA( vStart, DotProduct( pVec, vDir ), vDir, vProj );
}

float CM_DistanceFromLineSquared( const vec3_t p, const vec3_t lp1,
								  const vec3_t lp2, const vec3_t dir ) {
	vec3_t proj, t;
	int j;

	CM_ProjectPointOntoVector( p, lp1, dir, proj );

	for ( j = 0; j < 3; j++ ) {
		if ( ( proj[j] > lp1[j] && proj[j] > lp2[j] ) ||
			 ( proj[j] < lp1[j] && proj[j] < lp2[j] ) ) {
			break;
		}
	}

	if ( j < 3 ) {
		if ( fabs( proj[j] - lp1[j] ) < fabs( proj[j] - lp2[j] ) ) {
			VectorSubtract( p, lp1, t );
		} else {
			VectorSubtract( p, lp2, t );
		}
		return DotProduct( t, t );
	}

	VectorSubtract( p, proj, t );
	return DotProduct( t, t );
}

float CM_VectorDistanceSquared( const vec3_t p1, const vec3_t p2 ) {
	vec3_t dir;

	VectorSubtract( p2, p1, dir );
	return DotProduct( dir, dir );
}

float SquareRootFloat( float number ) {
	int i;
	float x, y;
	const float f = 1.5F;

	x = number * 0.5F;
	y = number;
	i = *( int * )&y;
	i = 0x5F3759DF - ( i >> 1 );
	y = *( float * )&i;
	y = y * ( f - ( x * y * y ) );
	y = y * ( f - ( x * y * y ) );
	return number * y;
}

void CM_TestBoxInBrush( traceWork_t *tw, const cbrush_t *brush ) {
	const cbrushside_t *side;
	const cplane_t *plane;
	float dist, t, d1;
	float startp[3];
	int i;

	if ( tw->bounds[0][0] > brush->maxs[0] ||
		 tw->bounds[0][1] > brush->maxs[1] ||
		 tw->bounds[0][2] > brush->maxs[2] ||
		 tw->bounds[1][0] < brush->mins[0] ||
		 tw->bounds[1][1] < brush->mins[1] ||
		 tw->bounds[1][2] < brush->mins[2] ) {
		return;
	}

	side = brush->sides;
	i = brush->numsides;

	if ( tw->sphere.use ) {
		for ( ; i != 0; i--, side++ ) {
			plane = side->plane;

			dist = ( float )plane->dist + tw->sphere.radius;
			t = CM_DotProductR( plane->normal, tw->sphere.offset, 1, 0, 2 );
			if ( t > 0.0f ) {
				CM_VectorSubtractR( tw->start, tw->sphere.offset, startp );
			} else {
				CM_VectorAddR( tw->start, tw->sphere.offset, startp );
			}
			d1 = CM_DotProductR( startp, plane->normal, 0, 2, 1 ) - dist;
			if ( d1 > 0.0f ) {
				return;
			}
		}
	} else {
		for ( ; i != 0; i--, side++ ) {
			plane = side->plane;

			dist = plane->dist -
				   CM_DotProductR( tw->offsets[plane->signbits], plane->normal,
								   2, 0, 1 );
			d1 = CM_DotProductR( tw->start, plane->normal, 1, 0, 2 ) - dist;
			if ( d1 > 0.0f ) {
				return;
			}
		}
	}

	tw->trace.startsolid = tw->trace.allsolid = qtrue;
	tw->trace.fraction = 0.0f;
	tw->trace.contents = brush->contents;
}

void CM_TestInLeaf( traceWork_t *tw, const cLeaf_t *leaf ) {
	int i;
	cbrush_t *b;
	cPatch_t *patch;

	for ( i = 0; i < ( int )leaf->numLeafBrushes; i++ ) {
		b = &cm.brushes[cm.leafbrushes[leaf->firstLeafBrush + i]];
		if ( b->checkcount != cm.checkcount ) {
			b->checkcount = cm.checkcount;
			if ( b->contents & tw->contents ) {
				CM_TestBoxInBrush( tw, b );
				if ( tw->trace.allsolid ) {
					return;
				}
			}
		}
	}

	if ( !cm_noCurves->integer ) {
		for ( i = 0; i < ( int )leaf->numLeafSurfaces; i++ ) {
			patch = &cm.patches[cm.leafsurfaces[leaf->firstLeafSurface + i]];
			if ( patch->checkcount != cm.checkcount ) {
				patch->checkcount = cm.checkcount;
				if ( patch->contents & tw->contents ) {
					if ( patch->pc ) {
						if ( CM_PositionTestInPatchCollide( tw, patch->pc ) ) {
							tw->trace.allsolid = 1;
							tw->trace.startsolid = 1;
							tw->trace.fraction = 0.0f;
							return;
						}
					} else {
						if ( CM_PositionTestInTerrainCollide( tw, patch->tc ) ) {
							tw->trace.allsolid = 1;
							tw->trace.startsolid = 1;
							tw->trace.fraction = 0.0f;
							return;
						}
					}
				}
			}
		}
	}
}

void CM_TestCapsuleInCapsule( traceWork_t *tw ) {
	vec3_t top, bottom;
	vec3_t p1, p2, tmp;
	vec3_t offset, symetricSize[2];
	float radius, halfwidth, halfheight, offs, r;
	float zdelta, cylinderHalfHeight;
	int i;

	VectorAdd( tw->start, tw->sphere.offset, top );
	VectorSubtract( tw->start, tw->sphere.offset, bottom );
	for ( i = 0; i < 3; i++ ) {
		offset[i] = ( cm.box_model.mins[i] + cm.box_model.maxs[i] ) * 0.5f;
		symetricSize[0][i] = cm.box_model.mins[i] - offset[i];
		symetricSize[1][i] = cm.box_model.maxs[i] - offset[i];
	}
	halfwidth = symetricSize[1][0];
	halfheight = symetricSize[1][2];
	radius = ( halfwidth > halfheight ) ? halfheight : halfwidth;
	offs = halfheight - radius;

	r = ( tw->sphere.radius + radius ) * ( tw->sphere.radius + radius );
	VectorCopy( offset, p1 );
	p1[2] += offs;
	VectorSubtract( p1, top, tmp );
	if ( DotProduct( tmp, tmp ) < r ) {
		tw->trace.startsolid = tw->trace.allsolid = qtrue;
		tw->trace.fraction = 0.0f;
	}
	VectorSubtract( p1, bottom, tmp );
	if ( DotProduct( tmp, tmp ) < r ) {
		tw->trace.startsolid = tw->trace.allsolid = qtrue;
		tw->trace.fraction = 0.0f;
	}
	VectorCopy( offset, p2 );
	p2[2] -= offs;
	VectorSubtract( p2, top, tmp );
	if ( DotProduct( tmp, tmp ) < r ) {
		tw->trace.startsolid = tw->trace.allsolid = qtrue;
		tw->trace.fraction = 0.0f;
	}
	VectorSubtract( p2, bottom, tmp );
	if ( DotProduct( tmp, tmp ) < r ) {
		tw->trace.startsolid = tw->trace.allsolid = qtrue;
		tw->trace.fraction = 0.0f;
	}

	zdelta = tw->start[2] - offset[2];
	cylinderHalfHeight = offs + tw->sphere.halfheight - tw->sphere.radius;
	if ( zdelta <= cylinderHalfHeight && zdelta >= -cylinderHalfHeight ) {
		top[2] = p1[2] = 0;
		VectorSubtract( top, p1, tmp );
		if ( DotProduct( tmp, tmp ) < r ) {
			tw->trace.fraction = 0.0f;
			tw->trace.startsolid = tw->trace.allsolid = qtrue;
		}
	}
}

void CM_TestBoundingBoxInCapsule( traceWork_t *tw ) {
	float offset[3];
	vec3_t size[2];
	int i;

	for ( i = 0; i < 3; i++ ) {
		offset[i] = ( ( float )cm.box_model.mins[i] + cm.box_model.maxs[i] ) *
					0.5f;
		size[0][i] = cm.box_model.mins[i] - offset[i];
		size[1][i] = cm.box_model.maxs[i] - offset[i];
		tw->start[i] -= offset[i];
		tw->end[i] -= offset[i];
	}

	tw->sphere.use = qtrue;
	tw->sphere.radius = ( size[1][0] > size[1][2] ) ? size[1][2] : size[1][0];
	tw->sphere.halfheight = size[1][2];
	VectorSet( tw->sphere.offset, 0, 0, size[1][2] - tw->sphere.radius );

	CM_TempBoxModel( tw->mins, tw->maxs, cm.box_brush->contents, qfalse );
	CM_TestBoxInBrush( tw, cm.box_brush );
}

void CM_PositionTest( traceWork_t *tw ) {
	leafList_t ll;
	int leafs[1024];

	int i;

	VectorAdd( tw->start, tw->mins, ll.bounds[0] );
	VectorAdd( tw->start, tw->maxs, ll.bounds[1] );

	for ( i = 0 ; i < 3 ; i++ ) {
		ll.bounds[0][i] -= 1;
		ll.bounds[1][i] += 1;
	}

	ll.count = 0;
	ll.maxcount = 1024;
	ll.list = leafs;
	ll.storeLeafs = CM_StoreLeafs;
	ll.lastLeaf = 0;
	ll.overflowed = qfalse;


	cm.checkcount++;
	CM_BoxLeafnums_r( &ll, 0 );
	cm.checkcount++;

	for ( i = 0; i < ll.count; i++ ) {
		CM_TestInLeaf( tw, &cm.leafs[leafs[i]] );
		if ( tw->trace.allsolid ) {
			break;
		}
	}
}

qboolean CM_TraceMayIntersectBox( const traceWork_t *tw, const vec3_t mins,
								  const vec3_t maxs ) {
	vec3_t traceSize;
	vec3_t size;
	vec3_t delta;
	vec3_t center;
	vec3_t traceCenter;
	float cross, projected;

	if ( tw->bounds[0][0] > maxs[0] || tw->bounds[1][0] < mins[0] ) {
		return qfalse;
	}
	if ( tw->bounds[0][1] > maxs[1] || tw->bounds[1][1] < mins[1] ) {
		return qfalse;
	}
	if ( tw->bounds[0][2] > maxs[2] || tw->bounds[1][2] < mins[2] ) {
		return qfalse;
	}

	if ( !tw->isPoint ) {
		return qtrue;
	}

	VectorSubtract( maxs, mins, size );
	VectorAdd( mins, maxs, center );
	VectorAdd( tw->end, tw->start, traceCenter );
	VectorSubtract( traceCenter, center, delta );
	VectorSubtract( tw->bounds[1], tw->bounds[0], traceSize );

	cross = delta[2] * tw->delta[1] - delta[1] * tw->delta[2];
	projected = traceSize[1] * size[2] + traceSize[2] * size[1];
	if ( cross * cross > projected * projected ) {
		return qfalse;
	}

	cross = delta[0] * tw->delta[2] - delta[2] * tw->delta[0];
	projected = traceSize[0] * size[2] + traceSize[2] * size[0];
	if ( cross * cross > projected * projected ) {
		return qfalse;
	}

	cross = delta[1] * tw->delta[0] - delta[0] * tw->delta[1];
	projected = traceSize[0] * size[1] + traceSize[1] * size[0];
	if ( cross * cross > projected * projected ) {
		return qfalse;
	}

	return qtrue;
}

void CM_TraceThroughPatch( traceWork_t *tw, const cPatch_t *patch ) {
	float oldFrac;

	if ( !CM_TraceMayIntersectBox( tw, patch->mins, patch->maxs ) ) {
		return;
	}

	oldFrac = tw->trace.fraction;

	if ( patch->pc ) {
		CM_TraceThroughPatchCollide( tw, patch->pc );
	} else {
		CM_TraceThroughTerrainCollide( tw, patch->tc );
	}

	if ( tw->trace.fraction < oldFrac ) {
		tw->trace.surfaceFlags = cm.shaders[patch->shaderNum].surfaceFlags;
		tw->trace.contents = patch->contents;
		tw->trace.material = ( int )&cm.shaders[patch->shaderNum];
	}
}

static void CM_TraceThroughBrush( traceWork_t *tw, const cbrush_t *brush ) {
	int i, j, pass;
	const cplane_t *plane;
	float dist;
	float enterFrac, leaveFrac;
	float d1;
	float d2;
	qboolean startout;
	float f;
	const cbrushside_t *side, *leadside;
	float t;
	float leaveDenom;
	float startp[3];
	vec3_t endp;
	float sign;
	const float *bounds;
	cplane_t axialPlane;
	cbrushside_t axialSide;

	enterFrac = 0.0f;
	leaveFrac = tw->trace.fraction;
	startout = qtrue;
	leadside = NULL;
	sign = -1.0f;
	bounds = brush->mins;
	pass = 0;

	if ( tw->sphere.use ) {
		for ( ;; ) {
			for ( j = 0; j < 3; j++ ) {
				d1 = ( tw->start[j] - bounds[j] ) * sign - tw->sphere.extents[j];
				d2 = ( tw->end[j] - bounds[j] ) * sign - tw->sphere.extents[j];

				if ( d1 > 0.0f ) {
					f = ( d1 - d2 );
					if ( d2 > 0.0f ) {
						if ( f <= 0.0f ) {
							return;
						}
						if ( d2 >= SURFACE_CLIP_EPSILON ) {
							return;
						}
						startout = qfalse;
					}
					if ( d1 - SURFACE_CLIP_EPSILON > ( f * enterFrac ) ) {
						enterFrac = ( d1 - SURFACE_CLIP_EPSILON ) / f;
						if ( CM_TRACE_ENTER_FRAC >= leaveFrac ) {
							return;
						}
					} else if ( leadside != NULL ) {
						continue;
					}
					axialSide.shaderNum = brush->axialShaderNum[pass * 3 + j];
					VectorClear( axialPlane.normal );
					axialPlane.normal[j] = sign;
					axialSide.plane = &axialPlane;
					leadside = &axialSide;
				} else if ( d2 > 0.0f ) {
					leaveDenom = d1 - d2;
					startout = qfalse;
					if ( leaveFrac * leaveDenom < d1 ) {
						leaveFrac = d1 / leaveDenom;
						if ( enterFrac >= leaveFrac ) {
							return;
						}
					}
				}
			}
			if ( pass ) {
				break;
			}
			sign = 1.0f;
			bounds = brush->maxs;
			pass = 1;
		}

		side = brush->sides;
		for ( i = brush->numsides; i != 0; i--, side++ ) {
			plane = side->plane;

			dist = plane->dist + tw->sphere.radius;
			t = CM_BRUSH_DOT( plane->normal, tw->sphere.offset, 2, 0, 1 );
			if ( t > 0.0f ) {
				CM_BRUSH_SUBTRACT( tw->start, tw->sphere.offset, startp );
				VectorSubtract( tw->end, tw->sphere.offset, endp );
			} else {
				CM_BRUSH_ADD( tw->start, tw->sphere.offset, startp );
				VectorAdd( tw->end, tw->sphere.offset, endp );
			}

			d1 = CM_BRUSH_DOT( startp, plane->normal, 2, 1, 0 ) - dist;
			d2 = CM_BRUSH_DOT( endp, plane->normal, 2, 1, 0 ) - dist;

			if ( d1 > 0.0f ) {
				f = ( d1 - d2 );
				if ( d2 > 0.0f ) {
					if ( f <= 0.0f ) {
						return;
					}
					if ( d2 >= SURFACE_CLIP_EPSILON ) {
						return;
					}
					startout = qfalse;
				}
				if ( d1 - SURFACE_CLIP_EPSILON > ( f * enterFrac ) ) {
					enterFrac = ( d1 - SURFACE_CLIP_EPSILON ) / f;
					if ( CM_TRACE_ENTER_FRAC >= leaveFrac ) {
						return;
					}
				} else if ( leadside != NULL ) {
					continue;
				}
				leadside = side;
			} else if ( d2 > 0.0f ) {
				leaveDenom = d1 - d2;
				startout = qfalse;
				if ( leaveFrac * leaveDenom < d1 ) {
					leaveFrac = d1 / leaveDenom;
					if ( enterFrac >= leaveFrac ) {
						return;
					}
				}
			}
		}
	} else {
		for ( ;; ) {
			for ( j = 0; j < 3; j++ ) {
				d1 = ( tw->start[j] - bounds[j] ) * sign - tw->maxs[j];
				d2 = ( tw->end[j] - bounds[j] ) * sign - tw->maxs[j];

				if ( d1 > 0.0f ) {
					f = ( d1 - d2 );
					if ( d2 > 0.0f ) {
						if ( f <= 0.0f ) {
							return;
						}
						if ( d2 >= SURFACE_CLIP_EPSILON ) {
							return;
						}
						startout = qfalse;
					}
					if ( d1 - SURFACE_CLIP_EPSILON > ( f * enterFrac ) ) {
						enterFrac = ( d1 - SURFACE_CLIP_EPSILON ) / f;
						if ( CM_TRACE_ENTER_FRAC >= leaveFrac ) {
							return;
						}
					} else if ( leadside != NULL ) {
						continue;
					}
					axialSide.shaderNum = brush->axialShaderNum[pass * 3 + j];
					VectorClear( axialPlane.normal );
					axialPlane.normal[j] = sign;
					axialSide.plane = &axialPlane;
					leadside = &axialSide;
				} else if ( d2 > 0.0f ) {
					leaveDenom = d1 - d2;
					startout = qfalse;
					if ( leaveFrac * leaveDenom < d1 ) {
						leaveFrac = d1 / leaveDenom;
						if ( enterFrac >= leaveFrac ) {
							return;
						}
					}
				}
			}
			if ( pass ) {
				break;
			}
			sign = 1.0f;
			bounds = brush->maxs;
			pass = 1;
		}

		side = brush->sides;
		for ( i = brush->numsides; i != 0; i--, side++ ) {
			plane = side->plane;

			dist = plane->dist -
				   ( ( tw->offsets[plane->signbits][2] * plane->normal[2] +
					   tw->offsets[plane->signbits][0] * plane->normal[0] ) +
					 tw->offsets[plane->signbits][1] * plane->normal[1] );
			d1 = CM_BRUSH_DOT( tw->start, plane->normal, 1, 0, 2 ) - dist;
			d2 = ( ( tw->end[1] * plane->normal[1] +
					 tw->end[2] * plane->normal[2] ) +
				   tw->end[0] * plane->normal[0] ) - dist;

			if ( d1 > 0.0f ) {
				f = ( d1 - d2 );
				if ( d2 > 0.0f ) {
					if ( f <= 0.0f ) {
						return;
					}
					if ( d2 >= SURFACE_CLIP_EPSILON ) {
						return;
					}
					startout = qfalse;
				}
				if ( d1 - SURFACE_CLIP_EPSILON > ( f * enterFrac ) ) {
					enterFrac = ( d1 - SURFACE_CLIP_EPSILON ) / f;
					if ( CM_TRACE_ENTER_FRAC >= leaveFrac ) {
						return;
					}
				} else if ( leadside != NULL ) {
					continue;
				}
				leadside = side;
			} else if ( d2 > 0.0f ) {
				leaveDenom = d1 - d2;
				startout = qfalse;
				if ( leaveFrac * leaveDenom < d1 ) {
					leaveFrac = d1 / leaveDenom;
					if ( enterFrac >= leaveFrac ) {
						return;
					}
				}
			}
		}
	}

	tw->trace.contents = brush->contents;

	if ( leadside == NULL ) {
		tw->trace.startsolid = 1;
		if ( startout ) {
			tw->trace.fraction = 0.0f;
			tw->trace.allsolid = 1;
		}
		return;
	}

	tw->trace.fraction = enterFrac;
	VectorCopy( leadside->plane->normal, tw->trace.normal );
	tw->trace.surfaceFlags = cm.shaders[leadside->shaderNum].surfaceFlags;
	tw->trace.material = ( int )&cm.shaders[leadside->shaderNum];
}

void CM_TraceThroughLeaf( traceWork_t *tw, const cLeaf_t *leaf ) {
	int i;
	int brushnum, patchnum;
	cbrush_t *b;
	cPatch_t *patch;

	for ( i = 0; i < ( int )leaf->numLeafBrushes; i++ ) {
		brushnum = cm.leafbrushes[leaf->firstLeafBrush + i];
		b = &cm.brushes[brushnum];

		if ( b->checkcount == cm.checkcount ) {
			continue;
		}
		b->checkcount = cm.checkcount;

		if ( !( tw->contents & b->contents ) ) {
			continue;
		}

		CM_TraceThroughBrush( tw, b );
		if ( tw->trace.fraction == 0.0f ) {
			return;
		}
	}

	if ( cm_noCurves->integer ) {
		return;
	}

	for ( i = 0; i < ( int )leaf->numLeafSurfaces; i++ ) {
		patchnum = cm.leafsurfaces[leaf->firstLeafSurface + i];
		patch = &cm.patches[patchnum];

		if ( patch->checkcount == cm.checkcount ) {
			continue;
		}
		patch->checkcount = cm.checkcount;

		if ( !( tw->contents & patch->contents ) ) {
			continue;
		}

		CM_TraceThroughPatch( tw, patch );
		if ( tw->trace.fraction == 0.0f ) {
			return;
		}
	}
}

static qboolean CM_TraceSphereThroughSphere( traceWork_t *tw,
											 const vec3_t start,
											 const vec3_t end,
											 const vec3_t sphereOrigin,
											 float sphereRadius ) {
	vec3_t delta, normal;
	float radiusSquared, startDist;
	float deltaDot, deltaLenSq, disc, dist;
	float epsFrac, enterFrac;

	VectorSubtract( start, sphereOrigin, delta );

	radiusSquared = ( sphereRadius + tw->sphere.radius ) *
					( sphereRadius + tw->sphere.radius );
	startDist = DotProduct( delta, delta ) - radiusSquared;

	if ( startDist <= 0.0f ) {
		tw->trace.fraction = 0.0f;
		tw->trace.startsolid = 1;
		VectorNormalize2( delta, tw->trace.normal );
		tw->trace.contents = cm.box_brush->contents;

		VectorSubtract( end, sphereOrigin, delta );
		if ( DotProduct( delta, delta ) <= radiusSquared ) {
			tw->trace.allsolid = 1;
		}
		return qfalse;
	}

	deltaDot = DotProduct( tw->delta, delta );
	if ( deltaDot >= 0.0f ) {
		return qtrue;
	}

	deltaLenSq = tw->deltaLengthSquared;
	disc = deltaDot * deltaDot - deltaLenSq * startDist;
	if ( disc < 0.0f ) {
		return qtrue;
	}

	dist = VectorNormalize2( delta, normal );
	epsFrac = ( dist * SURFACE_CLIP_EPSILON ) / deltaDot;
	deltaDot = (float)( ( -deltaDot - sqrt( disc ) ) / deltaLenSq );
	enterFrac = deltaDot + epsFrac;

	if ( enterFrac < tw->trace.fraction ) {
		tw->trace.fraction = enterFrac > 0.0f ? enterFrac : 0.0f;
		VectorCopy( normal, tw->trace.normal );
		tw->trace.contents = cm.box_brush->contents;
		return qfalse;
	}

	return qtrue;
}

static qboolean CM_TraceCylinderThroughCylinder( traceWork_t *tw,
												 const vec3_t cylinderOrigin,
												 float cylinderHalfHeight,
												 float cylinderRadius ) {
	vec3_t delta, normal;
	float radiusSquared, startDist;
	float halfheight, deltaDot, lengthSquared, disc;
	float dist, epsFrac, baseFrac, hitFrac, z;

	VectorSubtract( tw->start, cylinderOrigin, delta );

	radiusSquared = ( cylinderRadius + tw->sphere.radius ) *
					( cylinderRadius + tw->sphere.radius );
	startDist = ( delta[0] * delta[0] + delta[1] * delta[1] ) - radiusSquared;

	if ( startDist <= 0.0f ) {
		halfheight = tw->sphere.halfheight - tw->sphere.radius +
					 cylinderHalfHeight;

		if ( delta[2] > halfheight || delta[2] < -halfheight ) {
			return qtrue;
		}

		tw->trace.fraction = 0.0f;
		tw->trace.startsolid = 1;
		delta[2] = 0.0f;
		VectorNormalize2( delta, tw->trace.normal );
		tw->trace.contents = cm.box_brush->contents;

		VectorSubtract( tw->end, cylinderOrigin, delta );
		if ( delta[2] <= halfheight && delta[2] >= -halfheight ) {
			tw->trace.allsolid = 1;
		}
		return qfalse;
	}

	deltaDot = tw->delta[0] * delta[0] + tw->delta[1] * delta[1];
	if ( deltaDot >= 0.0f ) {
		return qtrue;
	}

	lengthSquared = tw->delta[0] * tw->delta[0] + tw->delta[1] * tw->delta[1];
	disc = deltaDot * deltaDot - lengthSquared * startDist;
	if ( disc < 0.0f ) {
		return qtrue;
	}

	delta[2] = 0.0f;
	dist = VectorNormalize2( delta, normal );
	epsFrac = ( dist * SURFACE_CLIP_EPSILON ) / deltaDot;
	baseFrac = ( -deltaDot - ( float )sqrt( ( double )disc ) ) / lengthSquared;
	hitFrac = baseFrac + epsFrac;

	if ( !( hitFrac < tw->trace.fraction ) ) {
		return qtrue;
	}

	halfheight = tw->sphere.halfheight - tw->sphere.radius + cylinderHalfHeight;
	z = ( ( hitFrac - epsFrac ) * tw->delta[2] + tw->start[2] ) -
		cylinderOrigin[2];

	if ( z > halfheight || z < -halfheight ) {
		return qtrue;
	}

	tw->trace.fraction = hitFrac > 0.0f ? hitFrac : 0.0f;
	VectorCopy( normal, tw->trace.normal );
	tw->trace.contents = cm.box_brush->contents;
	return qfalse;
}

void CM_TraceCapsuleThroughCapsule( traceWork_t *tw ) {
	vec3_t startTop, startBottom, endTop, endBottom;
	vec3_t center, symetricSize[2], topOrigin, bottomOrigin;
	float radius, halfwidth, halfheight, offs;
	int i;

	if ( tw->bounds[0][0] > cm.box_model.maxs[0] + 1.0f ) {
		return;
	}
	if ( tw->bounds[0][1] > cm.box_model.maxs[1] + 1.0f ) {
		return;
	}
	if ( tw->bounds[0][2] > cm.box_model.maxs[2] + 1.0f ) {
		return;
	}
	if ( cm.box_model.mins[0] - 1.0f > tw->bounds[1][0] ) {
		return;
	}
	if ( cm.box_model.mins[1] - 1.0f > tw->bounds[1][1] ) {
		return;
	}
	if ( cm.box_model.mins[2] - 1.0f > tw->bounds[1][2] ) {
		return;
	}

	VectorAdd( tw->start, tw->sphere.offset, startTop );
	VectorSubtract( tw->start, tw->sphere.offset, startBottom );
	VectorAdd( tw->end, tw->sphere.offset, endTop );
	VectorSubtract( tw->end, tw->sphere.offset, endBottom );

	for ( i = 0; i < 3; i++ ) {
		center[i] = ( cm.box_model.mins[i] + cm.box_model.maxs[i] ) * 0.5f;
		symetricSize[0][i] = cm.box_model.mins[i] - center[i];
		symetricSize[1][i] = cm.box_model.maxs[i] - center[i];
	}

	halfwidth = symetricSize[1][0];
	halfheight = symetricSize[1][2];
	radius = halfwidth > halfheight ? halfheight : halfwidth;
	offs = halfheight - radius;

	topOrigin[0] = center[0];
	topOrigin[1] = center[1];
	topOrigin[2] = center[2] + offs;

	bottomOrigin[0] = center[0];
	bottomOrigin[1] = center[1];
	bottomOrigin[2] = center[2] - offs;

	if ( startBottom[2] > topOrigin[2] ) {
		if ( !CM_TraceSphereThroughSphere( tw, startBottom, endBottom,
										   topOrigin, radius ) ) {
			return;
		}
		if ( tw->delta[2] >= 0.0f ) {
			return;
		}
	} else if ( startTop[2] < bottomOrigin[2] ) {
		if ( !CM_TraceSphereThroughSphere( tw, startTop, endTop,
										   bottomOrigin, radius ) ) {
			return;
		}
		if ( tw->delta[2] <= 0.0f ) {
			return;
		}
	}

	if ( CM_TraceCylinderThroughCylinder( tw, center, offs, radius ) ) {
		if ( endBottom[2] > topOrigin[2] ) {
			if ( startBottom[2] <= topOrigin[2] ) {
				CM_TraceSphereThroughSphere( tw, startBottom, endBottom,
											 topOrigin, radius );
			}
		} else if ( endTop[2] < bottomOrigin[2] &&
					startTop[2] >= bottomOrigin[2] ) {
			CM_TraceSphereThroughSphere( tw, startTop, endTop,
										 bottomOrigin, radius );
		}
	}
}

void CM_TraceBoundingBoxThroughCapsule( traceWork_t *tw ) {
	vec3_t offset, size[2];
	int i;

	for ( i = 0; i < 3; i++ ) {
		offset[i] = ( cm.box_model.mins[i] + cm.box_model.maxs[i] ) * 0.5f;
		size[0][i] = cm.box_model.mins[i] - offset[i];
		size[1][i] = cm.box_model.maxs[i] - offset[i];
		tw->start[i] -= offset[i];
		tw->end[i] -= offset[i];
	}

	tw->sphere.use = qtrue;
	tw->sphere.radius = ( size[1][0] > size[1][2] ) ? size[1][2] : size[1][0];
	tw->sphere.halfheight = size[1][2];
	VectorSet( tw->sphere.offset, 0, 0, size[1][2] - tw->sphere.radius );
	tw->sphere.extents[0] = tw->sphere.radius;
	tw->sphere.extents[1] = tw->sphere.radius;
	tw->sphere.extents[2] = tw->sphere.halfheight;

	CM_TempBoxModel( tw->mins, tw->maxs, cm.box_brush->contents, qfalse );
	CM_TraceThroughBrush( tw, cm.box_brush );
}

void CM_TraceThroughTree( traceWork_t *tw, int num, float p1f, float p2f,
						  const vec3_t p1, const vec3_t p2 ) {
	const cNode_t *node;
	const cplane_t *plane;
	float t1, t2, offset;
	float idist, frac, frac2, midf;
	vec3_t mid;
	int side;

	if ( tw->trace.fraction <= p1f ) {
		return;
	}

	if ( num < 0 ) {
		CM_TraceThroughLeaf( tw, &cm.leafs[-1 - num] );
		return;
	}

	node = cm.nodes + num;
	plane = node->plane;

	if ( plane->type < 3 ) {
		t1 = p1[plane->type] - plane->dist;
		t2 = p2[plane->type] - plane->dist;
		offset = tw->maxs[plane->type];
	} else {
		t1 = DotProduct( plane->normal, p1 ) - plane->dist;
		t2 = DotProduct( plane->normal, p2 ) - plane->dist;
		offset = tw->isPoint ? 0.0f : 2048.0f;
	}

	if ( t1 >= offset + 1.0f && t2 >= offset + 1.0f ) {
		CM_TraceThroughTree( tw, node->children[0], p1f, p2f, p1, p2 );
		return;
	}
	if ( t1 < -offset - 1.0f && t2 < -offset - 1.0f ) {
		CM_TraceThroughTree( tw, node->children[1], p1f, p2f, p1, p2 );
		return;
	}

	if ( t1 < t2 ) {
		idist = 1.0f / ( t1 - t2 );
		side = 1;
		frac2 = ( t1 + offset + SURFACE_CLIP_EPSILON ) * idist;
		frac = ( t1 - offset + SURFACE_CLIP_EPSILON ) * idist;
	} else if ( t1 > t2 ) {
		idist = 1.0f / ( t1 - t2 );
		side = 0;
		frac2 = ( t1 - offset - SURFACE_CLIP_EPSILON ) * idist;
		frac = ( t1 + offset + SURFACE_CLIP_EPSILON ) * idist;
	} else {
		side = 0;
		frac = 1.0f;
		frac2 = 0.0f;
	}

	if ( frac < 0.0f ) {
		frac = 0.0f;
	} else if ( frac > 1.0f ) {
		frac = 1.0f;
	}

	midf = p1f + ( p2f - p1f ) * frac;
	mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac;
	mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac;
	mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac;

	CM_TraceThroughTree( tw, node->children[side], p1f, midf, p1, mid );

	if ( frac2 < 0.0f ) {
		frac2 = 0.0f;
	} else if ( frac2 > 1.0f ) {
		frac2 = 1.0f;
	}

	midf = p1f + ( p2f - p1f ) * frac2;
	mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac2;
	mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac2;
	mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac2;

	CM_TraceThroughTree( tw, node->children[side ^ 1], midf, p2f, mid, p2 );
}

void CM_Trace( trace_t *results, const vec3_t start, const vec3_t end,
			   const vec3_t mins, const vec3_t maxs, clipHandle_t model,
#ifdef SINGLEPLAYER
			   const vec3_t origin, int brushmask, qboolean capsule,
			   const sphere_t *sphere )
#else
			   int brushmask, qboolean capsule, const sphere_t *sphere )
#endif
{
	cmodel_t *cmod;
	traceWork_t tw;
	vec3_t offset;
	int i;
#ifdef SINGLEPLAYER
	( void )origin;
#endif

	cmod = CM_ClipHandleToModel( model );

	cm.checkcount++;
	Com_Memset( &tw, 0, sizeof( tw ) );
	tw.trace.fraction = results->fraction;

	if ( !mins ) {
		mins = vec3_origin;
	}
	if ( !maxs ) {
		maxs = vec3_origin;
	}

	tw.contents = brushmask;

	for ( i = 0; i < 3; i++ ) {
		offset[i] = ( mins[i] + maxs[i] ) * 0.5f;
		tw.mins[i] = mins[i] - offset[i];
		tw.maxs[i] = maxs[i] - offset[i];
		tw.start[i] = start[i] + offset[i];
		tw.end[i] = end[i] + offset[i];
		tw.delta[i] = tw.end[i] - tw.start[i];
	}
	tw.deltaLengthSquared = DotProduct( tw.delta, tw.delta );

	if ( sphere ) {
		tw.sphere = *sphere;
	} else {
		tw.sphere.use = capsule;
		tw.sphere.radius = tw.maxs[0] > tw.maxs[2] ? tw.maxs[2] : tw.maxs[0];
		tw.sphere.halfheight = tw.maxs[2];
		tw.sphere.offset[0] = 0.0f;
		tw.sphere.offset[1] = 0.0f;
		tw.sphere.offset[2] = tw.maxs[2] - tw.sphere.radius;
	}

	tw.maxsSum = tw.maxs[0] + tw.maxs[1] + tw.maxs[2];

	tw.offsets[0][0] = tw.mins[0];  tw.offsets[0][1] = tw.mins[1];  tw.offsets[0][2] = tw.mins[2];
	tw.offsets[1][0] = tw.maxs[0];  tw.offsets[1][1] = tw.mins[1];  tw.offsets[1][2] = tw.mins[2];
	tw.offsets[2][0] = tw.mins[0];  tw.offsets[2][1] = tw.maxs[1];  tw.offsets[2][2] = tw.mins[2];
	tw.offsets[3][0] = tw.maxs[0];  tw.offsets[3][1] = tw.maxs[1];  tw.offsets[3][2] = tw.mins[2];
	tw.offsets[4][0] = tw.mins[0];  tw.offsets[4][1] = tw.mins[1];  tw.offsets[4][2] = tw.maxs[2];
	tw.offsets[5][0] = tw.maxs[0];  tw.offsets[5][1] = tw.mins[1];  tw.offsets[5][2] = tw.maxs[2];
	tw.offsets[6][0] = tw.mins[0];  tw.offsets[6][1] = tw.maxs[1];  tw.offsets[6][2] = tw.maxs[2];
	tw.offsets[7][0] = tw.maxs[0];  tw.offsets[7][1] = tw.maxs[1];  tw.offsets[7][2] = tw.maxs[2];

	if ( tw.sphere.use ) {
		for ( i = 0; i < 3; i++ ) {
			if ( tw.start[i] < tw.end[i] ) {
				tw.bounds[0][i] = tw.start[i] -
								  ( float )fabs( tw.sphere.offset[i] ) -
								  tw.sphere.radius;
				tw.bounds[1][i] = tw.end[i] +
								  ( float )fabs( tw.sphere.offset[i] ) +
								  tw.sphere.radius;
			} else {
				tw.bounds[0][i] = tw.end[i] -
								  ( float )fabs( tw.sphere.offset[i] ) -
								  tw.sphere.radius;
				tw.bounds[1][i] = tw.start[i] +
								  ( float )fabs( tw.sphere.offset[i] ) +
								  tw.sphere.radius;
			}
		}
	} else {
		for ( i = 0; i < 3; i++ ) {
			if ( tw.start[i] < tw.end[i] ) {
				tw.bounds[0][i] = tw.start[i] + tw.mins[i];
				tw.bounds[1][i] = tw.end[i] + tw.maxs[i];
			} else {
				tw.bounds[0][i] = tw.end[i] + tw.mins[i];
				tw.bounds[1][i] = tw.start[i] + tw.maxs[i];
			}
		}
	}

	if ( start[0] == end[0] && start[1] == end[1] && start[2] == end[2] ) {
		if ( model ) {
			if ( model == CM_TEMP_CAPSULE_HANDLE ) {
				if ( tw.contents & cm.box_brush->contents ) {
					if ( tw.sphere.use ) {
						CM_TestCapsuleInCapsule( &tw );
					} else {
						CM_TestBoundingBoxInCapsule( &tw );
					}
				}
			} else {
				CM_TestInLeaf( &tw, &cmod->leaf );
			}
		} else {
			CM_PositionTest( &tw );
		}
	} else {
		tw.isPoint = ( tw.maxs[0] + tw.maxs[1] + tw.maxs[2] == 0.0f );

		if ( tw.sphere.use ) {
			for ( i = 0; i < 3; i++ ) {
				tw.sphere.extents[i] = tw.sphere.radius +
									  CM_Q_fabs( tw.sphere.offset[i] );
			}
		}

		if ( model ) {
			if ( model == CM_TEMP_CAPSULE_HANDLE ) {
				if ( tw.contents & cm.box_brush->contents ) {
					if ( tw.sphere.use ) {
						CM_TraceCapsuleThroughCapsule( &tw );
					} else {
						CM_TraceBoundingBoxThroughCapsule( &tw );
					}
				}
			} else {
				CM_TraceThroughLeaf( &tw, &cmod->leaf );
			}
		} else {
			CM_TraceThroughTree( &tw, 0, 0.0f, tw.trace.fraction,
								 tw.start, tw.end );
		}
	}

	tw.trace.endpos[0] = start[0] + tw.delta[0] * tw.trace.fraction;
	tw.trace.endpos[1] = start[1] + tw.delta[1] * tw.trace.fraction;
	tw.trace.endpos[2] = start[2] + tw.delta[2] * tw.trace.fraction;

	*results = tw.trace;
}

void CM_BoxTrace( trace_t *results, const vec3_t start, const vec3_t end,
				  const vec3_t mins, const vec3_t maxs, clipHandle_t model,
				  int brushmask, qboolean capsule ) {
	results->fraction = 1.0f;
#ifdef SINGLEPLAYER
	CM_Trace( results, start, end, mins, maxs, model, vec3_origin,
			  brushmask, capsule, NULL );
#else
	CM_Trace( results, start, end, mins, maxs, model, brushmask, capsule, NULL );
#endif
}

void CM_TransformedBoxTrace( trace_t *results, const vec3_t start,
							 const vec3_t end, const vec3_t mins,
							 const vec3_t maxs, clipHandle_t model,
							 int brushmask, const vec3_t origin,
							 const vec3_t angles, qboolean capsule ) {
	trace_t trace;
	vec3_t start_l, end_l;
	qboolean rotated;
	vec3_t offset;
	vec3_t symetricSize[2];
	vec3_t matrix[3], transpose[3];
	int i;
	float halfwidth;
	float halfheight;
	float t;
	sphere_t sphere;

	if ( !mins ) {
		mins = vec3_origin;
	}
	if ( !maxs ) {
		maxs = vec3_origin;
	}

	for ( i = 0; i < 3; i++ ) {
		offset[i] = ( mins[i] + maxs[i] ) * 0.5f;
		symetricSize[0][i] = mins[i] - offset[i];
		symetricSize[1][i] = maxs[i] - offset[i];
		start_l[i] = start[i] + offset[i];
		end_l[i] = end[i] + offset[i];
	}

	VectorSubtract( start_l, origin, start_l );
	VectorSubtract( end_l, origin, end_l );

	if ( model != CM_TEMP_BOX_HANDLE &&
		 ( angles[0] || angles[1] || angles[2] ) ) {
		rotated = qtrue;
	} else {
		rotated = qfalse;
	}

	halfwidth = symetricSize[1][0];
	halfheight = symetricSize[1][2];

	/* CM_Trace works out the extents */
	sphere.use = capsule;
	sphere.radius = ( halfwidth > halfheight ) ? halfheight : halfwidth;
	sphere.halfheight = halfheight;
	t = halfheight - sphere.radius;

	if ( rotated ) {
		CreateRotationMatrix( angles, matrix );
		RotatePoint( start_l, matrix );
		RotatePoint( end_l, matrix );
		sphere.offset[0] = matrix[0][2] * t;
		sphere.offset[1] = -matrix[1][2] * t;
		sphere.offset[2] = matrix[2][2] * t;
	} else {
		VectorSet( sphere.offset, 0, 0, t );
	}

	trace.fraction = results->fraction;
	CM_Trace( &trace, start_l, end_l, symetricSize[0], symetricSize[1], model,
#ifdef SINGLEPLAYER
			  origin, brushmask, capsule, &sphere );
#else
			  brushmask, capsule, &sphere );
#endif

	if ( rotated && trace.fraction < results->fraction ) {
		TransposeMatrix( matrix, transpose );
		RotatePoint( trace.normal, transpose );
	}

	trace.endpos[0] = start[0] + trace.fraction * ( end[0] - start[0] );
	trace.endpos[1] = start[1] + trace.fraction * ( end[1] - start[1] );
	trace.endpos[2] = start[2] + trace.fraction * ( end[2] - start[2] );

	*results = trace;
}

void CM_TransformedBoxTraceExternal( trace_t *results, const vec3_t start,
									 const vec3_t end, const vec3_t mins,
									 const vec3_t maxs, clipHandle_t model,
									 int brushmask, const vec3_t origin,
									 const vec3_t angles, qboolean capsule ) {
	results->fraction = 1.0f;
	CM_TransformedBoxTrace( results, start, end, mins, maxs, model, brushmask,
							origin, angles, capsule );
}

qboolean CM_SightTraceThroughPatch( const traceWork_t *tw,
									const cPatch_t *patch ) {
	if ( !CM_TraceMayIntersectBox( tw, patch->mins, patch->maxs ) ) {
		return qtrue;
	}

	if ( patch->pc ) {
		return CM_SightTraceThroughPatchCollide( ( traceWork_t * )tw,
												 patch->pc );
	}
	return CM_SightTraceThroughTerrainCollide( ( traceWork_t * )tw,
											   patch->tc );
}

static int CM_SightTraceThroughBrush( const traceWork_t *tw,
									  const cbrush_t *brush ) {
	int i, j, pass;
	const cplane_t *plane;
	float dist;
	float enterFrac, leaveFrac;
	float d1;
	float d2;
	float f;
	const cbrushside_t *side;
	float startp[3];
	vec3_t endp;
	float sign;
	const float *bounds;
	float t;

	enterFrac = 0.0f;
	leaveFrac = 1.0f;
	sign = -1.0f;
	bounds = brush->mins;
	pass = 0;

	if ( tw->sphere.use ) {
		for ( ;; ) {
			for ( j = 0; j < 3; j++ ) {
				d1 = ( tw->start[j] - bounds[j] ) * sign - tw->sphere.extents[j];
				d2 = ( tw->end[j] - bounds[j] ) * sign - tw->sphere.extents[j];

				if ( d1 > 0.0f ) {
					f = ( d1 - d2 );
					if ( d2 > 0.0f ) {
						return 0;
					}
					if ( ( f * enterFrac ) < d1 ) {
						enterFrac = d1 / f;
						if ( CM_SIGHT_ENTER_FRAC >= leaveFrac ) {
							return 0;
						}
					}
				} else if ( d2 > 0.0f ) {
					if ( leaveFrac * ( d1 - d2 ) < d1 ) {
						leaveFrac = d1 / ( d1 - d2 );
						if ( enterFrac >= leaveFrac ) {
							return 0;
						}
					}
				}
			}
			if ( pass ) {
				break;
			}
			sign = 1.0f;
			bounds = brush->maxs;
			pass = 1;
		}

		side = brush->sides;
		for ( i = brush->numsides; i != 0; i--, side++ ) {
			plane = side->plane;

			dist = plane->dist + tw->sphere.radius;
			t = CM_BRUSH_DOT( plane->normal, tw->sphere.offset, 0, 1, 2 );
			if ( t > 0.0f ) {
				CM_BRUSH_SUBTRACT( tw->start, tw->sphere.offset, startp );
				VectorSubtract( tw->end, tw->sphere.offset, endp );
			} else {
				CM_BRUSH_ADD( tw->start, tw->sphere.offset, startp );
				VectorAdd( tw->end, tw->sphere.offset, endp );
			}

			d1 = CM_BRUSH_DOT( startp, plane->normal, 0, 2, 1 ) - dist;
			d2 = CM_BRUSH_DOT( endp, plane->normal, 0, 2, 1 ) - dist;

			if ( d1 > 0.0f ) {
				f = ( d1 - d2 );
				if ( d2 > 0.0f ) {
					return 0;
				}
				if ( ( f * enterFrac ) < d1 ) {
					enterFrac = d1 / f;
					if ( CM_SIGHT_ENTER_FRAC >= leaveFrac ) {
						return 0;
					}
				}
			} else if ( d2 > 0.0f ) {
				if ( leaveFrac * ( d1 - d2 ) < d1 ) {
					leaveFrac = d1 / ( d1 - d2 );
					if ( enterFrac >= leaveFrac ) {
						return 0;
					}
				}
			}
		}
	} else {
		for ( ;; ) {
			for ( j = 0; j < 3; j++ ) {
				d1 = ( tw->start[j] - bounds[j] ) * sign - tw->maxs[j];
				d2 = ( tw->end[j] - bounds[j] ) * sign - tw->maxs[j];

				if ( d1 > 0.0f ) {
					f = ( d1 - d2 );
					if ( d2 > 0.0f ) {
						return 0;
					}
					if ( ( f * enterFrac ) < d1 ) {
						enterFrac = d1 / f;
						if ( CM_SIGHT_ENTER_FRAC >= leaveFrac ) {
							return 0;
						}
					}
				} else if ( d2 > 0.0f ) {
					if ( leaveFrac * ( d1 - d2 ) < d1 ) {
						leaveFrac = d1 / ( d1 - d2 );
						if ( enterFrac >= leaveFrac ) {
							return 0;
						}
					}
				}
			}
			if ( pass ) {
				break;
			}
			sign = 1.0f;
			bounds = brush->maxs;
			pass = 1;
		}

		side = brush->sides;
		for ( i = brush->numsides; i != 0; i--, side++ ) {
			plane = side->plane;

			dist = plane->dist - CM_BRUSH_DOT( tw->offsets[plane->signbits], plane->normal, 2, 1, 0 );
			d1 = CM_BRUSH_DOT( tw->start, plane->normal, 1, 0, 2 ) - dist;
			d2 = CM_BRUSH_DOT( tw->end, plane->normal, 0, 1, 2 ) - dist;

			if ( d1 > 0.0f ) {
				f = ( d1 - d2 );
				if ( d2 > 0.0f ) {
					return 0;
				}
				if ( ( f * enterFrac ) < d1 ) {
					enterFrac = d1 / f;
					if ( CM_SIGHT_ENTER_FRAC >= leaveFrac ) {
						return 0;
					}
				}
			} else if ( d2 > 0.0f ) {
				if ( leaveFrac * ( d1 - d2 ) < d1 ) {
					leaveFrac = d1 / ( d1 - d2 );
					if ( enterFrac >= leaveFrac ) {
						return 0;
					}
				}
			}
		}
	}

	return ( int )( brush - cm.brushes ) + 1;
}

int CM_SightTraceThroughLeaf( const traceWork_t *tw, const cLeaf_t *leaf ) {
	int i, hit;
	int brushnum, patchnum;
	cbrush_t *b;
	cPatch_t *patch;

	for ( i = 0; i < ( int )leaf->numLeafBrushes; i++ ) {
		brushnum = cm.leafbrushes[leaf->firstLeafBrush + i];
		b = &cm.brushes[brushnum];

		if ( b->checkcount == cm.checkcount ) {
			continue;
		}
		b->checkcount = cm.checkcount;

		if ( !( tw->contents & b->contents ) ) {
			continue;
		}

		hit = CM_SightTraceThroughBrush( tw, b );
		if ( hit ) {
			return hit;
		}
	}

	if ( !cm_noCurves->integer ) {
		for ( i = 0; i < ( int )leaf->numLeafSurfaces; i++ ) {
			patchnum = cm.leafsurfaces[leaf->firstLeafSurface + i];
			patch = &cm.patches[patchnum];

			if ( patch->checkcount == cm.checkcount ) {
				continue;
			}
			patch->checkcount = cm.checkcount;

			if ( !( tw->contents & patch->contents ) ) {
				continue;
			}

			if ( !CM_SightTraceThroughPatch( tw, patch ) ) {
				return cm.numBrushes + ( int )( patch - cm.patches ) + 1;
			}
		}
	}

	return 0;
}

static qboolean CM_SightTraceSphereThroughSphere( const traceWork_t *tw,
												  const vec3_t start,
												  const vec3_t end,
												  const vec3_t sphereOrigin,
												  float sphereRadius ) {
	vec3_t delta, normal;
	float radiusSquared, startDist;
	float deltaDot, deltaLenSq, disc, dist, epsNum;

	( void )end;

	VectorSubtract( start, sphereOrigin, delta );

	radiusSquared = ( sphereRadius + tw->sphere.radius ) *
					( sphereRadius + tw->sphere.radius );
	startDist = DotProduct( delta, delta ) - radiusSquared;

	if ( startDist <= 0.0f ) {
		return qfalse;
	}

	deltaDot = DotProduct( tw->delta, delta );
	if ( deltaDot >= 0.0f ) {
		return qtrue;
	}

	deltaLenSq = tw->deltaLengthSquared;
	disc = deltaDot * deltaDot - deltaLenSq * startDist;
	if ( disc < 0.0f ) {
		return qtrue;
	}

	epsNum = deltaDot * SURFACE_CLIP_EPSILON;
	dist = VectorNormalize2( delta, normal );

	deltaDot = (float)( ( -deltaDot - sqrt( disc ) ) / deltaLenSq );
	if ( deltaDot + epsNum / dist < tw->trace.fraction ) {
		return qfalse;
	}
	return qtrue;
}

static qboolean CM_SightTraceCylinderThroughCylinder( const traceWork_t *tw,
													  const vec3_t origin,
													  float halfheightIn,
													  float radiusIn ) {
	vec3_t delta, normal;
	float radiusSquared, startDist;
	float deltaDot, deltaLenSq, disc, dist, epsNum, epsFrac, hit;
	float hitSum, hh, z;

	delta[0] = tw->start[0] - origin[0];
	delta[1] = tw->start[1] - origin[1];
	z = ( double )tw->start[2] - origin[2];

	radiusSquared = ( radiusIn + tw->sphere.radius ) *
					( radiusIn + tw->sphere.radius );
	startDist = ( delta[0] * delta[0] + delta[1] * delta[1] ) - radiusSquared;

	if ( startDist <= 0.0f ) {
		hh = ( double )tw->sphere.halfheight - tw->sphere.radius + halfheightIn;

		if ( z > hh || z < -hh ) {
			return qtrue;
		}
		return qfalse;
	}

	deltaDot = tw->delta[0] * delta[0] + tw->delta[1] * delta[1];
	if ( deltaDot >= 0.0f ) {
		return qtrue;
	}

	deltaLenSq = tw->deltaLengthSquared;
	disc = deltaDot * deltaDot - deltaLenSq * startDist;
	if ( disc < 0.0f ) {
		return qtrue;
	}

	epsNum = deltaDot * SURFACE_CLIP_EPSILON;
	delta[2] = 0.0f;
	dist = VectorNormalize2( delta, normal );
	epsFrac = epsNum / dist;

	hitSum = ( -deltaDot - sqrt( ( double )disc ) ) / deltaLenSq + epsFrac;
	hit = (float)( hitSum );
	if ( !( hitSum < tw->trace.fraction ) ) {
		return qtrue;
	}

	hh = ( double )tw->sphere.halfheight - tw->sphere.radius + halfheightIn;
	z = ( ( double )hit - epsFrac ) * tw->delta[2] + tw->start[2] -
		origin[2];

	if ( z > hh || z < -hh ) {
		return qtrue;
	}

	return qfalse;
}

int CM_SightTraceCapsuleThroughCapsule( const traceWork_t *tw ) {
	vec3_t startTop, startBottom, endTop, endBottom;
	vec3_t center, symetricSize[2], topOrigin, bottomOrigin;
	float radius, halfwidth, halfheight, offs;
	int i;

	if ( tw->bounds[0][0] > cm.box_model.maxs[0] + 1.0f ||
		 tw->bounds[0][1] > cm.box_model.maxs[1] + 1.0f ||
		 tw->bounds[0][2] > cm.box_model.maxs[2] + 1.0f ||
		 cm.box_model.mins[0] - 1.0f > tw->bounds[1][0] ||
		 cm.box_model.mins[1] - 1.0f > tw->bounds[1][1] ||
		 cm.box_model.mins[2] - 1.0f > tw->bounds[1][2] ) {
		return 0;
	}

	VectorAdd( tw->start, tw->sphere.offset, startTop );
	VectorSubtract( tw->start, tw->sphere.offset, startBottom );
	VectorAdd( tw->end, tw->sphere.offset, endTop );
	VectorSubtract( tw->end, tw->sphere.offset, endBottom );

	for ( i = 0; i < 3; i++ ) {
		center[i] = ( cm.box_model.mins[i] + cm.box_model.maxs[i] ) * 0.5f;
		symetricSize[0][i] = cm.box_model.mins[i] - center[i];
		symetricSize[1][i] = cm.box_model.maxs[i] - center[i];
	}

	halfwidth = symetricSize[1][0];
	halfheight = symetricSize[1][2];
	radius = halfwidth > halfheight ? halfheight : halfwidth;
	offs = halfheight - radius;

	topOrigin[0] = center[0];
	topOrigin[1] = center[1];
	topOrigin[2] = center[2] + offs;

	bottomOrigin[0] = center[0];
	bottomOrigin[1] = center[1];
	bottomOrigin[2] = center[2] - offs;

	if ( startBottom[2] > topOrigin[2] ) {
		if ( !CM_SightTraceSphereThroughSphere( tw, startBottom, endBottom,
												topOrigin, radius ) ) {
			return -1;
		}
		if ( tw->delta[2] >= 0.0f ) {
			return 0;
		}
	} else if ( startTop[2] < bottomOrigin[2] ) {
		if ( !CM_SightTraceSphereThroughSphere( tw, startTop, endTop,
												bottomOrigin, radius ) ) {
			return -1;
		}
		if ( tw->delta[2] <= 0.0f ) {
			return 0;
		}
	}

	if ( !CM_SightTraceCylinderThroughCylinder( tw, center, offs,
												radius ) ) {
		return -1;
	}

	if ( endBottom[2] > topOrigin[2] ) {
		if ( startBottom[2] <= topOrigin[2] &&
			 !CM_SightTraceSphereThroughSphere( tw, startBottom, endBottom,
												topOrigin, radius ) ) {
			return -1;
		}
	} else if ( endTop[2] < bottomOrigin[2] &&
				startTop[2] >= bottomOrigin[2] &&
				!CM_SightTraceSphereThroughSphere( tw, startTop, endTop,
												   bottomOrigin, radius ) ) {
		return -1;
	}

	return 0;
}

int CM_SightTraceBoundingBoxThroughCapsule( traceWork_t *tw ) {
	vec3_t offset, size[2];
	int i;

	for ( i = 0; i < 3; i++ ) {
		offset[i] = ( cm.box_model.mins[i] + cm.box_model.maxs[i] ) * 0.5f;
		size[0][i] = cm.box_model.mins[i] - offset[i];
		size[1][i] = cm.box_model.maxs[i] - offset[i];
		tw->start[i] -= offset[i];
		tw->end[i] -= offset[i];
	}

	tw->sphere.use = qtrue;
	tw->sphere.radius = ( size[1][0] > size[1][2] ) ? size[1][2] : size[1][0];
	tw->sphere.halfheight = size[1][2];
	VectorSet( tw->sphere.offset, 0, 0, size[1][2] - tw->sphere.radius );
	tw->sphere.extents[0] = tw->sphere.radius;
	tw->sphere.extents[1] = tw->sphere.radius;
	tw->sphere.extents[2] = tw->sphere.halfheight;

	CM_TempBoxModel( tw->mins, tw->maxs, cm.box_brush->contents, qfalse );
	return CM_SightTraceThroughBrush( tw, cm.box_brush );
}

int CM_SightTraceThroughTree( const traceWork_t *tw, int num, float p1f,
							  float p2f, const vec3_t p1, const vec3_t p2 ) {
	const cNode_t *node;
	const cplane_t *plane;
	float t1, t2, offset;
	float idist, frac, frac2, midf;
	vec3_t mid;
	int side, hit;

	if ( num < 0 ) {
		return CM_SightTraceThroughLeaf( tw, &cm.leafs[-1 - num] );
	}

	node = cm.nodes + num;
	plane = node->plane;

	if ( plane->type < 3 ) {
		t1 = p1[plane->type] - plane->dist;
		t2 = p2[plane->type] - plane->dist;
		offset = tw->maxs[plane->type];
	} else {
		t1 = DotProduct( plane->normal, p1 ) - plane->dist;
		t2 = ( node->plane->normal[0] * p2[0] + plane->normal[1] * p2[1]
			   + plane->normal[2] * p2[2] ) - plane->dist;
		offset = tw->isPoint ? 0.0f : 2048.0f;
	}

	if ( t1 >= offset + 1.0f && t2 >= offset + 1.0f ) {
		return CM_SightTraceThroughTree( tw, node->children[0], p1f, p2f,
										 p1, p2 );
	}
	if ( t1 < -offset - 1.0f && t2 < -offset - 1.0f ) {
		return CM_SightTraceThroughTree( tw, node->children[1], p1f, p2f,
										 p1, p2 );
	}

	if ( t1 < t2 ) {
		idist = 1.0f / ( t1 - t2 );
		side = 1;
		frac = ( t1 + offset + SURFACE_CLIP_EPSILON ) * idist;
		frac2 = ( t1 - offset + SURFACE_CLIP_EPSILON ) * idist;
	} else if ( t1 > t2 ) {
		idist = 1.0f / ( t1 - t2 );
		side = 0;
		frac = ( t1 - offset - SURFACE_CLIP_EPSILON ) * idist;
		frac2 = ( t1 + offset + SURFACE_CLIP_EPSILON ) * idist;
	} else {
		side = 0;
		frac = 0.0f;
		frac2 = 1.0f;
	}

	if ( frac2 < 0.0f ) {
		frac2 = 0.0f;
	} else if ( frac2 > 1.0f ) {
		frac2 = 1.0f;
	}

	midf = p1f + ( p2f - p1f ) * frac2;
	mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac2;
	mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac2;
	mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac2;

	hit = CM_SightTraceThroughTree( tw, node->children[side], p1f, midf, p1, mid );
	if ( hit ) {
		return hit;
	}

	if ( frac < 0.0f ) {
		frac = 0.0f;
	} else if ( frac > 1.0f ) {
		frac = 1.0f;
	}

	midf = p1f + ( p2f - p1f ) * frac;
	mid[0] = p1[0] + ( p2[0] - p1[0] ) * frac;
	mid[1] = p1[1] + ( p2[1] - p1[1] ) * frac;
	mid[2] = p1[2] + ( p2[2] - p1[2] ) * frac;

	return CM_SightTraceThroughTree( tw, node->children[side ^ 1], midf, p2f, mid, p2 );
}

int CM_SightTrace( int oldHitNum, const vec3_t start, const vec3_t end,
				   const vec3_t mins, const vec3_t maxs, clipHandle_t model,
				   const vec3_t origin, int brushmask, qboolean capsule,
				   const sphere_t *sphere ) {
	cmodel_t *cmod;
	traceWork_t tw;
	vec3_t offset;
	int i, hit, index;

	( void )origin;

	cmod = CM_ClipHandleToModel( model );

	cm.checkcount++;
	Com_Memset( &tw, 0, sizeof( tw ) );
	tw.trace.fraction = 1.0f;

	if ( !mins ) {
		mins = vec3_origin;
	}
	if ( !maxs ) {
		maxs = vec3_origin;
	}

	tw.contents = brushmask;

	for ( i = 0; i < 3; i++ ) {
		offset[i] = ( mins[i] + maxs[i] ) * 0.5f;
		tw.mins[i] = mins[i] - offset[i];
		tw.maxs[i] = maxs[i] - offset[i];
		tw.start[i] = start[i] + offset[i];
		tw.end[i] = end[i] + offset[i];
		tw.delta[i] = tw.end[i] - tw.start[i];
	}
	tw.deltaLengthSquared = DotProduct( tw.delta, tw.delta );

	if ( sphere ) {
		tw.sphere = *sphere;
	} else {
		tw.sphere.use = capsule;
		tw.sphere.radius = tw.maxs[0] > tw.maxs[2] ? tw.maxs[2] : tw.maxs[0];
		tw.sphere.halfheight = tw.maxs[2];
		tw.sphere.offset[0] = 0.0f;
		tw.sphere.offset[1] = 0.0f;
		tw.sphere.offset[2] = tw.maxs[2] - tw.sphere.radius;
	}

	tw.maxsSum = tw.maxs[0] + tw.maxs[1] + tw.maxs[2];

	tw.offsets[0][0] = tw.mins[0];  tw.offsets[0][1] = tw.mins[1];  tw.offsets[0][2] = tw.mins[2];
	tw.offsets[1][0] = tw.maxs[0];  tw.offsets[1][1] = tw.mins[1];  tw.offsets[1][2] = tw.mins[2];
	tw.offsets[2][0] = tw.mins[0];  tw.offsets[2][1] = tw.maxs[1];  tw.offsets[2][2] = tw.mins[2];
	tw.offsets[3][0] = tw.maxs[0];  tw.offsets[3][1] = tw.maxs[1];  tw.offsets[3][2] = tw.mins[2];
	tw.offsets[4][0] = tw.mins[0];  tw.offsets[4][1] = tw.mins[1];  tw.offsets[4][2] = tw.maxs[2];
	tw.offsets[5][0] = tw.maxs[0];  tw.offsets[5][1] = tw.mins[1];  tw.offsets[5][2] = tw.maxs[2];
	tw.offsets[6][0] = tw.mins[0];  tw.offsets[6][1] = tw.maxs[1];  tw.offsets[6][2] = tw.maxs[2];
	tw.offsets[7][0] = tw.maxs[0];  tw.offsets[7][1] = tw.maxs[1];  tw.offsets[7][2] = tw.maxs[2];

	if ( tw.sphere.use ) {
		for ( i = 0; i < 3; i++ ) {
			if ( tw.start[i] < tw.end[i] ) {
				tw.bounds[0][i] = tw.start[i] -
								  ( float )fabs( tw.sphere.offset[i] ) -
								  tw.sphere.radius;
				tw.bounds[1][i] = tw.end[i] +
								  ( float )fabs( tw.sphere.offset[i] ) +
								  tw.sphere.radius;
			} else {
				tw.bounds[0][i] = tw.end[i] -
								  ( float )fabs( tw.sphere.offset[i] ) -
								  tw.sphere.radius;
				tw.bounds[1][i] = tw.start[i] +
								  ( ( float )fabs( tw.sphere.offset[i] ) +
									tw.sphere.radius );
			}
		}
	} else {
		for ( i = 0; i < 3; i++ ) {
			if ( tw.start[i] < tw.end[i] ) {
				tw.bounds[0][i] = tw.start[i] + tw.mins[i];
				tw.bounds[1][i] = tw.end[i] + tw.maxs[i];
			} else {
				tw.bounds[0][i] = tw.end[i] + tw.mins[i];
				tw.bounds[1][i] = tw.start[i] + tw.maxs[i];
			}
		}
	}

	tw.isPoint = ( tw.maxs[1] + tw.maxs[2] + tw.maxs[0] == 0.0f );

	if ( tw.sphere.use ) {
		for ( i = 0; i < 3; i++ ) {
			tw.sphere.extents[i] = tw.sphere.radius +
								  CM_Q_fabs( tw.sphere.offset[i] );
		}
	}

	if ( model ) {
		if ( model == CM_TEMP_CAPSULE_HANDLE ) {
			if ( tw.contents & cm.box_brush->contents ) {
				if ( tw.sphere.use ) {
					return CM_SightTraceCapsuleThroughCapsule( &tw );
				}
				return CM_SightTraceBoundingBoxThroughCapsule( &tw );
			}
			return 0;
		}
		return CM_SightTraceThroughLeaf( &tw, &cmod->leaf );
	}

	hit = 0;

	if ( oldHitNum > 0 ) {
		index = oldHitNum - 1;

		if ( index < cm.numBrushes ) {
			hit = CM_SightTraceThroughBrush( &tw, &cm.brushes[index] );
		} else if ( index - cm.numBrushes < cm.numPatches ) {
			hit = CM_SightTraceThroughPatch(
					  &tw, &cm.patches[index - cm.numBrushes] );
		}
	}

	if ( !hit ) {
		hit = CM_SightTraceThroughTree( &tw, 0, 0.0f, 1.0f,
										tw.start, tw.end );
	}
	return hit;
}

int CM_BoxSightTrace( int oldHitNum, const vec3_t start, const vec3_t end,
					  const vec3_t mins, const vec3_t maxs, clipHandle_t model,
					  int brushmask, qboolean capsule ) {
	return CM_SightTrace( oldHitNum, start, end, mins, maxs, model,
						  vec3_origin, brushmask, capsule, NULL );
}

int CM_TransformedBoxSightTrace( int oldHitNum, const vec3_t start,
								 const vec3_t end, const vec3_t mins,
								 const vec3_t maxs, clipHandle_t model,
								 int brushmask, const vec3_t origin,
								 const vec3_t angles, qboolean capsule ) {
	vec3_t start_l, end_l;
	qboolean rotated;
	vec3_t offset;
	vec3_t symetricSize[2];
	vec3_t matrix[3];
	int i;
	float halfwidth;
	float halfheight;
	float t;
	sphere_t sphere;

	if ( !mins ) {
		mins = vec3_origin;
	}
	if ( !maxs ) {
		maxs = vec3_origin;
	}

	for ( i = 0; i < 3; i++ ) {
		offset[i] = ( mins[i] + maxs[i] ) * 0.5f;
		symetricSize[0][i] = mins[i] - offset[i];
		symetricSize[1][i] = maxs[i] - offset[i];
		start_l[i] = start[i] + offset[i];
		end_l[i] = end[i] + offset[i];
	}

	VectorSubtract( start_l, origin, start_l );
	VectorSubtract( end_l, origin, end_l );

	if ( model != CM_TEMP_BOX_HANDLE &&
		 ( angles[0] || angles[1] || angles[2] ) ) {
		rotated = qtrue;
	} else {
		rotated = qfalse;
	}

	halfwidth = symetricSize[1][0];
	halfheight = symetricSize[1][2];

	/* CM_SightTrace works out the extents */
	sphere.use = capsule;
	sphere.radius = ( halfwidth > halfheight ) ? halfheight : halfwidth;
	sphere.halfheight = halfheight;
	t = halfheight - sphere.radius;

	if ( rotated ) {
		CreateRotationMatrix( angles, matrix );
		RotatePoint( start_l, matrix );
		RotatePoint( end_l, matrix );
		sphere.offset[0] = matrix[0][2] * t;
		sphere.offset[1] = -matrix[1][2] * t;
		sphere.offset[2] = matrix[2][2] * t;
	} else {
		VectorSet( sphere.offset, 0, 0, t );
	}

	return CM_SightTrace( oldHitNum, start_l, end_l, symetricSize[0],
						  symetricSize[1], model, origin, brushmask, capsule,
						  &sphere );
}
