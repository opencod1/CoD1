#include "cm_local.h"

int cm_boxOnTerrainWarned;


typedef struct terrainPlane_t {
	vec3_t normal;
	float dist;
} terrainPlane_t;

typedef struct terrainVertexSphere_t {
	int checkcount;
	vec3_t origin;
} terrainVertexSphere_t;

typedef struct terrainEdgeCylinder_t {
	int checkcount;
	vec3_t origin;
	vec3_t radialAxes[2];
	vec3_t axis;
	float length;
} terrainEdgeCylinder_t;

typedef struct terrainFacet_t {
	terrainPlane_t surfacePlane;
	terrainPlane_t edgePlanes[2];
	terrainVertexSphere_t   *vertexSpheres[3];
	terrainEdgeCylinder_t   *edgeCylinders[3];
} terrainFacet_t;

typedef struct terrainCollide_t {
	unsigned short facetCount;
	byte capsuleOffsetSign;
} terrainCollide_t;

#define CM_TC_FACETS( p )   ( ( const terrainFacet_t * ) (const void *) \
							  ( ( const char * ) (p) + 4 ) )
#define CM_TC_FACETS_W( p ) ( ( terrainFacet_t * ) (void *) \
							  ( ( char * ) (p) + 4 ) )

#define TERRAIN_CLIP_EPSILON    0.125f
#define TERRAIN_BARY_MIN        ( -0.001f )
#define TERRAIN_BARY_MAX        1.001f
/* the sphere trace backs off every hit by this */
#define TERRAIN_HIT_EPSILON     0.00001f


int FindEdge( short ( *edges )[2], int numEdges, short p1, short p2 ) {
	int i;

	/* an edge matches ( p1, p2 ) in either orientation */
	for ( i = 0; i < numEdges; i++ ) {
		if ( edges[i][0] == p2 && edges[i][1] == p1 ) {
			return i;
		}
		if ( edges[i][0] == p1 && edges[i][1] == p2 ) {
			return i;
		}
	}
	return -1;
}

/*
==================
CM_GenerateTerrainCollide

Creates an internal structure that will be used to perform collision
detection with a terrain mesh: a facet per triangle, a cylinder per edge
that is not in a flat seam, and a sphere per end of such an edge.

PlaneFromPoints needs the vertices in the order ( a, b, c ).  Any other order
turns the facets around: the terrain is solid from behind then, and passable
from the front.
==================
*/
terrainCollide_t *CM_GenerateTerrainCollide( int numIndexes, const short *indexes,
										 int numVerts, const vec3_t *points,
										 vec3_t *bounds ) {
	short vertMap[0x10000];         /* per-edge opposite vertex, then reused as
									 * a vertex -> sphere-index map */
	short edgeVerts[0x10000][2];    /* the two endpoint vertices of each edge */
	terrainCollide_t *tc;
	terrainFacet_t *facets;
	terrainVertexSphere_t *vertSpheres;
	terrainEdgeCylinder_t *edgeCylinders;
	int numFacets;
	int numEdges;
	int numSpheres;
	int i, f, k, j;
	int edge;
	byte hasUpFacing;
	byte hasDownFacing;

	numFacets = numIndexes / 3;
	if ( numIndexes % 3 ) {
		Com_Error( ERR_DROP, "\x15" "CM_GenerateTerrainCollide: numIndexes % 3 != 0, corrupt bsp?" );
	}
	if ( (unsigned int) numVerts >= 0x10000 ) {
		Com_Error( ERR_DROP, "\x15" "CM_GenerateTerrainCollide: too many vertices" );
	}

	/* ---- Pass 1: build the unique edge list, dropping every interior edge
	 * whose two triangles are near-coplanar (no cylinder on a flat seam). ---- */
	numEdges = 0;
	j = 0;
	for ( f = 0; f < numIndexes; f += 3 ) {
		for ( k = 0; k < 3; k++ ) {
			short p1;
			short p2;
			short opp;
			p1 = indexes[f + k];
			p2 = indexes[f + ( k + 1 ) % 3];
			opp = indexes[f + ( k + 2 ) % 3];

			if ( p1 == p2 ) {
				Com_Error( ERR_DROP, "\x15" "CM_GenerateTerrainCollide: degenerate triangle, corrupt bsp?" );
				p1 += j - f;
			}

			edge = FindEdge( ( short ( * )[2] ) edgeVerts, numEdges, p1, p2 );
			if ( edge < 0 ) {
				if ( (unsigned int)numEdges >= 0x10000 ) {
					Com_Error( ERR_DROP, "\x15" "CM_GenerateTerrainCollide: too many edges" );
				}
				edgeVerts[numEdges][0] = p1;
				edgeVerts[numEdges][1] = p2;
				vertMap[numEdges] = opp;
				numEdges++;
			} else {
				vec3_t dP1, dP2, dOther, n;
				float side, lenSq[2], maxLenSq;

				VectorSubtract( points[p1], points[opp], dP1 );
				VectorSubtract( points[p2], points[opp], dP2 );
				VectorSubtract( points[vertMap[edge]], points[opp], dOther );
				CrossProduct( dP2, dP1, n );

				side = ( ( n[1] * dOther[1] + n[2] * dOther[2] ) + n[0] * dOther[0] );
				if ( side > 0.0f ) {
					lenSq[0] = VectorDistanceSquared( points[p1], points[vertMap[edge]] );
					lenSq[1] = VectorDistanceSquared( points[p2], points[vertMap[edge]] );
					maxLenSq = ( lenSq[0] > lenSq[1] ) ? lenSq[0] : lenSq[1];

					if ( ( maxLenSq * 6.4e-9f )
						 > ( ( n[2] * n[2] + n[1] * n[1] ) + n[0] * n[0] ) ) {
						/* swap-remove the interior edge */
						numEdges--;
						edgeVerts[edge][0] = edgeVerts[numEdges][0];
						edgeVerts[edge][1] = edgeVerts[numEdges][1];
						vertMap[edge] = vertMap[numEdges];
					}
				}
			}
		}
		j += 3;
	}

	/* ---- vertMap now becomes a vertex -> sphere-index map: every vertex that
	 * survives as an edge endpoint is assigned one sphere. ---- */
	memset( vertMap, 0xFF, sizeof( vertMap ) );
	numSpheres = 0;
	for ( i = 0; i < numEdges; i++ ) {
		short *sp;

		sp = &vertMap[edgeVerts[i][0]];
		if ( *sp < 0 ) {
			*sp = numSpheres++;
		}
		sp = &vertMap[edgeVerts[i][1]];
		if ( *sp < 0 ) {
			*sp = numSpheres++;
		}
	}

	/* ---- Allocate the collide and its two side arrays. ---- */
	tc = Hunk_AllocInternal( 72 * numFacets + 4 );
	vertSpheres = Hunk_AllocInternal( numSpheres * sizeof( *vertSpheres ) );
	edgeCylinders = Hunk_AllocInternal( numEdges * sizeof( *edgeCylinders ) );

	hasDownFacing = 0;
	hasUpFacing = 0;
	tc->facetCount = ( unsigned short ) numFacets;
	facets = CM_TC_FACETS_W( tc );

	/* ---- Pass 2: one facet per triangle. ---- */
	for ( f = 0; f < tc->facetCount; f++ ) {
		const short *tri = &indexes[3 * f];
		terrainFacet_t *facet;
		short i0;
		short i1;
		short i2;
		const float *b;
		const float *a;
		const float *c;
		vec3_t edge1, edge2;
		float len1, len2, cosAngle, scale, negCos, inv1, inv2;
		i0 = tri[0];
		i1 = tri[1];
		i2 = tri[2];
		c = points[i2];
		b = points[i1];
		a = points[i0];
		facet = &facets[f];

		/* Surface plane -- ( a, b, c ) must be in this order. */
		PlaneFromPoints( ( float * ) &facet->surfacePlane, a, b, c );
		if ( facet->surfacePlane.normal[2] < -0.001f ) {
			hasDownFacing = 1;
		} else if ( facet->surfacePlane.normal[2] > 0.001f ) {
			hasUpFacing = 1;
		}

		/* Two edge planes for the barycentric inside test.  edge1 = b - a and
		 * edge2 = c - a, each normalized, then de-skewed by the cosine of the
		 * angle between them. */
		VectorSubtract( b, a, edge1 );
		len1 = VectorNormalize( edge1 );
		VectorSubtract( c, a, edge2 );
		len2 = VectorNormalize( edge2 );
		cosAngle = ( edge2[2] * edge1[2] + edge2[1] * edge1[1] )
				   + edge2[0] * edge1[0];
		scale = 1.0f / ( 1.0f - cosAngle * cosAngle );
		VectorScale( edge1, scale, edge1 );
		VectorScale( edge2, scale, edge2 );
		negCos = -cosAngle;

		inv1 = 1.0f / len1;
		VectorMA( edge1, negCos, edge2, facet->edgePlanes[0].normal );
		VectorScale( facet->edgePlanes[0].normal, inv1, facet->edgePlanes[0].normal );
		facet->edgePlanes[0].dist =
			( ( facet->edgePlanes[0].normal[1] * a[1]
			    + facet->edgePlanes[0].normal[2] * a[2] )
			  + facet->edgePlanes[0].normal[0] * a[0] );

		inv2 = 1.0f / len2;
		VectorMA( edge2, negCos, edge1, facet->edgePlanes[1].normal );
		VectorScale( facet->edgePlanes[1].normal, inv2, facet->edgePlanes[1].normal );
		facet->edgePlanes[1].dist =
			( facet->edgePlanes[1].normal[1] * a[1]
			  + facet->edgePlanes[1].normal[2] * a[2] )
			+ facet->edgePlanes[1].normal[0] * a[0];

		/* Vertex spheres for i0, i1, i2. */
		facet->vertexSpheres[0] = ( vertMap[i0] >= 0 ) ? &vertSpheres[vertMap[i0]] : NULL;
		facet->vertexSpheres[1] = ( vertMap[i1] >= 0 ) ? &vertSpheres[vertMap[i1]] : NULL;
		facet->vertexSpheres[2] = ( vertMap[i2] >= 0 ) ? &vertSpheres[vertMap[i2]] : NULL;

		/* Edge cylinders, each keyed on the edge opposite the like-numbered
		 * vertex: [0] = edge i1-i2, [1] = edge i0-i2, [2] = edge i0-i1
		 * (FindEdge is symmetric). */
		edge = FindEdge( ( short ( * )[2] ) edgeVerts, numEdges, i1, i2 );
		facet->edgeCylinders[0] = ( edge >= 0 ) ? &edgeCylinders[edge] : NULL;
		edge = FindEdge( ( short ( * )[2] ) edgeVerts, numEdges, i2, i0 );
		facet->edgeCylinders[1] = ( edge >= 0 ) ? &edgeCylinders[edge] : NULL;
		edge = FindEdge( ( short ( * )[2] ) edgeVerts, numEdges, i0, i1 );
		facet->edgeCylinders[2] = ( edge >= 0 ) ? &edgeCylinders[edge] : NULL;
	}

	tc->capsuleOffsetSign = ( hasDownFacing && !hasUpFacing ) ? 1 : 0;

	/* ---- Fold every vertex into the patch bounds and seed its sphere. ---- */
	bounds[0][0] = bounds[0][1] = bounds[0][2] = 262144.0f;
	bounds[1][0] = bounds[1][1] = bounds[1][2] = -262144.0f;
	for ( j = 0; j < numVerts; j++ ) {
		const float *p = points[j];
		short s;

		if ( p[0] < bounds[0][0] ) { bounds[0][0] = p[0]; }
		if ( p[0] > bounds[1][0] ) { bounds[1][0] = p[0]; }
		if ( p[1] < bounds[0][1] ) { bounds[0][1] = p[1]; }
		if ( p[1] > bounds[1][1] ) { bounds[1][1] = p[1]; }
		if ( p[2] < bounds[0][2] ) { bounds[0][2] = p[2]; }
		if ( p[2] > bounds[1][2] ) { bounds[1][2] = p[2]; }

		s = ( short ) vertMap[j];
		if ( s >= 0 ) {
			vertSpheres[s].checkcount = 0;
			VectorCopy( p, vertSpheres[s].origin );
		}
	}

	/* ---- Build each surviving edge's cylinder. ---- */
	for ( f = 0; f < numEdges; f++ ) {
		terrainEdgeCylinder_t *cyl = &edgeCylinders[f];
		int ea = edgeVerts[f][0];
		int eb = edgeVerts[f][1];

		cyl->checkcount = 0;
		VectorCopy( points[ea], cyl->origin );
		VectorSubtract( points[eb], points[ea], cyl->axis );
		cyl->length = VectorNormalize( cyl->axis );
		PerpendicularVector( cyl->radialAxes[0], cyl->axis );
		CrossProduct( cyl->axis, cyl->radialAxes[0], cyl->radialAxes[1] );
	}

	return tc;
}

void CM_TracePointThroughTerrainCollide( traceWork_t *tw, terrainCollide_t *tc ) {
	const terrainFacet_t *facet;
	int i;
	float d1, d2, frac, e0;
	float d1u, d2u, fracU, hitFrac, e0u, e1;
	vec3_t hit;

	for ( i = 0; i < tc->facetCount; i++ ) {
		facet = &CM_TC_FACETS( tc )[i];

		d2u = ( float ) tw->end[2] * facet->surfacePlane.normal[2]
			  + ( ( float ) tw->end[1] * facet->surfacePlane.normal[1]
				  + ( float ) tw->end[0] * facet->surfacePlane.normal[0] )
			  - facet->surfacePlane.dist;
		d2 = d2u;
		if ( d2u >= 0.0f ) {
			continue;
		}

		d1u = ( ( float ) tw->start[2] * facet->surfacePlane.normal[2]
				+ ( float ) tw->start[1] * facet->surfacePlane.normal[1] )
			  + ( float ) tw->start[0] * facet->surfacePlane.normal[0]
			  - facet->surfacePlane.dist;
		d1 = d1u;
		if ( d1u <= 0.0f ) {
			continue;
		}

		fracU = ( ( float ) d1 - TERRAIN_CLIP_EPSILON ) / ( ( float ) d1 - d2 );
		frac = fracU;
		if ( fracU >= tw->trace.fraction ) {
			continue;
		}

		hitFrac = ( float ) d1 / ( ( float ) d1 - d2 );
		hit[0] = tw->start[0] + ( float ) tw->delta[0] * hitFrac;
		hit[1] = tw->start[1] + ( float ) tw->delta[1] * hitFrac;
		hit[2] = tw->start[2] + ( float ) tw->delta[2] * hitFrac;
		e0u = ( ( float ) hit[2] * facet->edgePlanes[0].normal[2]
				+ ( float ) hit[1] * facet->edgePlanes[0].normal[1] )
			  + ( float ) hit[0] * facet->edgePlanes[0].normal[0]
			  - facet->edgePlanes[0].dist;
		e0 = e0u;
		if ( e0u < TERRAIN_BARY_MIN ) {
			continue;
		}
		if ( e0 > TERRAIN_BARY_MAX ) {
			continue;
		}

		e1 = ( ( float ) hit[2] * facet->edgePlanes[1].normal[2]
			   + ( float ) hit[1] * facet->edgePlanes[1].normal[1] )
			 + ( float ) hit[0] * facet->edgePlanes[1].normal[0]
			 - facet->edgePlanes[1].dist;
		if ( e1 < TERRAIN_BARY_MIN ) {
			continue;
		}
		if ( e0 + e1 > TERRAIN_BARY_MAX ) {
			continue;
		}

		tw->trace.fraction = frac;
		VectorCopy( facet->surfacePlane.normal, tw->trace.normal );
	}
}

void CM_TraceSphereThroughTerrainCollide( traceWork_t *tw,
												 const terrainCollide_t *tc ) {
	terrainEdgeCylinder_t *cyl;
	terrainVertexSphere_t *vert;
	int i, e;
	unsigned int outside;
	float capOffset, t, off, e1, hitFrac, disc, frac, inv, axialAt, vlenSq;
	float capDelta, radius, negRadius, d1, d2, delta, invNz, baseE0, baseE1, e0;
	float radiusDelta, vdot;
	vec3_t hit, d, local, n;

	capOffset = tw->sphere.halfheight - tw->sphere.radius;
	if ( tc->capsuleOffsetSign ) {
		capDelta = capOffset * -2.0f;
		tw->start[2] += capOffset;
		tw->end[2] += capOffset;
	} else {
		capDelta = capOffset + capOffset;
		tw->start[2] -= capOffset;
		tw->end[2] -= capOffset;
	}

	radius = tw->sphere.radius + TERRAIN_CLIP_EPSILON;
	negRadius = -radius;

	for ( i = 0; i < tc->facetCount; i++ ) {
		d2 = ( tw->end[2] * CM_TC_FACETS( tc )[i].surfacePlane.normal[2]
			   + tw->end[1] * CM_TC_FACETS( tc )[i].surfacePlane.normal[1] )
			 + tw->end[0] * CM_TC_FACETS( tc )[i].surfacePlane.normal[0]
			 - CM_TC_FACETS( tc )[i].surfacePlane.dist;
		if ( d2 >= radius ) {
			continue;
		}
		d1 = ( CM_TC_FACETS( tc )[i].surfacePlane.normal[2] * tw->start[2]
			   + CM_TC_FACETS( tc )[i].surfacePlane.normal[1] * tw->start[1] )
			 + CM_TC_FACETS( tc )[i].surfacePlane.normal[0] * tw->start[0]
			 - CM_TC_FACETS( tc )[i].surfacePlane.dist;
		delta = d1 - d2;
		if ( delta <= 0.0f ) {
			continue;
		}

		if ( d1 <= negRadius ) {
			t = capDelta * CM_TC_FACETS( tc )[i].surfacePlane.normal[2] + d1;
			if ( t <= negRadius ) {
				continue;
			}
			invNz = 1.0f / CM_TC_FACETS( tc )[i].surfacePlane.normal[2];
			off = ( negRadius - d1 ) * invNz;
			baseE0 = DotProduct( tw->start, CM_TC_FACETS( tc )[i].edgePlanes[0].normal )
					 - CM_TC_FACETS( tc )[i].edgePlanes[0].dist;
			baseE1 = DotProduct( tw->start, CM_TC_FACETS( tc )[i].edgePlanes[1].normal )
					 - CM_TC_FACETS( tc )[i].edgePlanes[1].dist;
			e0 = off * CM_TC_FACETS( tc )[i].edgePlanes[0].normal[2] + baseE0;
			if ( e0 >= 0.0f ) {
				e1 = off * CM_TC_FACETS( tc )[i].edgePlanes[1].normal[2] + baseE1;
				if ( e1 >= 0.0f && e0 + e1 <= 1.0f ) {
					VectorCopy( CM_TC_FACETS( tc )[i].surfacePlane.normal, tw->trace.normal );
					tw->trace.fraction = 0.0f;
					tw->trace.startsolid = 1;
					return;
				}
			}
			if ( t < radius ) {
				off = capDelta;
			} else {
				off = ( radius - d1 ) * invNz;
			}
			e0 = off * CM_TC_FACETS( tc )[i].edgePlanes[0].normal[2] + baseE0;
			if ( e0 < 0.0f ) {
				continue;
			}
			e1 = off * CM_TC_FACETS( tc )[i].edgePlanes[1].normal[2] + baseE1;
			if ( e1 < 0.0f ) {
				continue;
			}
			if ( e0 + e1 > 1.0f ) {
				continue;
			}
			VectorCopy( CM_TC_FACETS( tc )[i].surfacePlane.normal, tw->trace.normal );
			tw->trace.fraction = 0.0f;
			tw->trace.startsolid = 1;
			return;
		}

		if ( d1 < radius ) {
			hitFrac = 0.0f;
			VectorCopy( tw->start, hit );
		} else {
			hitFrac = ( d1 - radius ) / delta;
			if ( hitFrac > tw->trace.fraction ) {
				continue;
			}
			VectorMA( tw->start, hitFrac, tw->delta, hit );
		}
		e0 = DotProduct( hit, CM_TC_FACETS( tc )[i].edgePlanes[0].normal )
			 - CM_TC_FACETS( tc )[i].edgePlanes[0].dist;
		e1 = DotProduct( hit, CM_TC_FACETS( tc )[i].edgePlanes[1].normal )
			 - CM_TC_FACETS( tc )[i].edgePlanes[1].dist;
		outside = ( e0 + e1 > 1.0f );
		outside |= ( e0 < 0.0f ) << 1;
		outside |= ( e1 < 0.0f ) << 2;
		if ( !outside ) {
			VectorCopy( CM_TC_FACETS( tc )[i].surfacePlane.normal, tw->trace.normal );
			if ( hitFrac <= TERRAIN_HIT_EPSILON ) {
				tw->trace.fraction = 0.0f;
				tw->trace.startsolid = 1;
				return;
			}
			tw->trace.fraction = hitFrac - TERRAIN_HIT_EPSILON;
			continue;
		}

		for ( e = 0; e < 3; e++ ) {
			if ( outside & ( 1 << e ) ) {
				cyl = CM_TC_FACETS( tc )[i].edgeCylinders[e];
				if ( !cyl ) {
					continue;
				}
				if ( cyl->checkcount == cm.checkcount ) {
					continue;
				}
				cyl->checkcount = cm.checkcount;
				VectorSubtract( tw->start, cyl->origin, d );
				local[0] = DotProduct( d, cyl->radialAxes[0] );
				local[1] = DotProduct( d, cyl->radialAxes[1] );
				local[2] = DotProduct( d, cyl->axis );
				radiusDelta = local[0] * local[0] + local[1] * local[1] - radius * radius;
				if ( radiusDelta <= 0.0f ) {
					if ( local[2] < 0.0f ) {
						continue;
					}
					if ( local[2] > cyl->length ) {
						continue;
					}
					VectorCopy( CM_TC_FACETS( tc )[i].surfacePlane.normal, tw->trace.normal );
					tw->trace.fraction = 0.0f;
					tw->trace.startsolid = 1;
					return;
				}
				/* d[0..1] now hold the velocity in the cylinder frame. */
				d[0] = DotProduct( tw->delta, cyl->radialAxes[0] );
				d[1] = DotProduct( tw->delta, cyl->radialAxes[1] );
				vdot = d[0] * local[0] + d[1] * local[1];
				if ( vdot >= 0.0f ) {
					continue;
				}
				vlenSq = d[0] * d[0] + d[1] * d[1];
				disc = vdot * vdot - vlenSq * radiusDelta;
				if ( disc <= 0.0f ) {
					continue;
				}
				t = ( -sqrt( disc ) - vdot ) / vlenSq;
				if ( t < tw->trace.fraction ) {
					axialAt = DotProduct( cyl->axis, tw->delta ) * t + local[2];
					if ( axialAt < 0.0f ) {
						continue;
					}
					if ( axialAt > cyl->length ) {
						continue;
					}
					inv = 1.0f / radius;
					n[0] = ( d[0] * t + local[0] ) * inv;
					n[1] = ( d[1] * t + local[1] ) * inv;
					VectorScale( cyl->radialAxes[0], n[0], tw->trace.normal );
					VectorMA( tw->trace.normal, n[1], cyl->radialAxes[1], tw->trace.normal );
					if ( tw->trace.fraction <= TERRAIN_HIT_EPSILON ) {
						tw->trace.fraction = 0.0f;
						tw->trace.startsolid = 1;
						return;
					}
					tw->trace.fraction = t - TERRAIN_HIT_EPSILON;
				}
			} else {
				vert = CM_TC_FACETS( tc )[i].vertexSpheres[e];
				if ( !vert ) {
					continue;
				}
				if ( vert->checkcount == cm.checkcount ) {
					continue;
				}
				vert->checkcount = cm.checkcount;
				VectorSubtract( tw->start, vert->origin, d );
				radiusDelta = DotProduct( d, d ) - radius * radius;
				if ( radiusDelta <= 0.0f ) {
					VectorCopy( CM_TC_FACETS( tc )[i].surfacePlane.normal, tw->trace.normal );
					tw->trace.fraction = 0.0f;
					tw->trace.startsolid = 1;
					return;
				}
				vdot = DotProduct( tw->delta, d );
				if ( vdot >= 0.0f ) {
					continue;
				}
				vlenSq = tw->deltaLengthSquared;
				disc = vdot * vdot - vlenSq * radiusDelta;
				if ( disc < 0.0f ) {
					continue;
				}
				frac = ( -sqrt( disc ) - vdot ) / vlenSq;
				if ( frac < tw->trace.fraction ) {
					inv = 1.0f / radius;
					tw->trace.normal[0] = ( frac * tw->delta[0] + d[0] ) * inv;
					tw->trace.normal[1] = ( frac * tw->delta[1] + d[1] ) * inv;
					tw->trace.normal[2] = ( frac * tw->delta[2] + d[2] ) * inv;
					if ( tw->trace.fraction <= TERRAIN_HIT_EPSILON ) {
						tw->trace.fraction = 0.0f;
						tw->trace.startsolid = 1;
						return;
					}
					tw->trace.fraction = frac - TERRAIN_HIT_EPSILON;
				}
			}
		}
	}
}

/*
 * Is the capsule in the terrain?
 */
qboolean CM_PositionTestSphereWithTerrainCollide( traceWork_t *tw,
														  const terrainCollide_t *tc ) {
	const terrainFacet_t *facets;
	const terrainFacet_t *facet;
	const terrainEdgeCylinder_t *cyl;
	const terrainVertexSphere_t *vert;
	int i, e;
	unsigned int outside;
	float capOffset, capDist, off, e0, distSq;
	float capDelta, radius, negRadius, surfDist, invNz, baseE0, baseE1, e1, along;
	vec3_t proj, d;

	capOffset = tw->sphere.halfheight - tw->sphere.radius;
	if ( tc->capsuleOffsetSign ) {
		capDelta = capOffset * -2.0f;
		tw->start[2] += capOffset;
		tw->end[2] += capOffset;
	} else {
		capDelta = capOffset + capOffset;
		tw->start[2] -= capOffset;
		tw->end[2] -= capOffset;
	}

	radius = tw->sphere.radius;
	negRadius = -radius;

	facets = CM_TC_FACETS( tc );
	for ( i = 0; i < tc->facetCount; i++ ) {
		facet = &facets[i];
		surfDist = ( tw->start[0] * facet->surfacePlane.normal[0] + tw->start[1] * facet->surfacePlane.normal[1]
					 + ( ( ( tw->start[2] * facet->surfacePlane.normal[2] ) ) ) )
				   - facet->surfacePlane.dist;
		if ( surfDist >= radius ) {
			continue;
		}

		if ( surfDist <= negRadius ) {
			capDist = capDelta * facet->surfacePlane.normal[2] + surfDist;
			if ( capDist <= negRadius ) {
				continue;
			}
			invNz = 1.0f / facet->surfacePlane.normal[2];
			off = ( negRadius - surfDist ) * invNz;
			baseE0 = DotProduct( tw->start, facet->edgePlanes[0].normal )
					 - facet->edgePlanes[0].dist;
			baseE1 = DotProduct( tw->start, facet->edgePlanes[1].normal )
					 - facet->edgePlanes[1].dist;
			e0 = off * facet->edgePlanes[0].normal[2] + baseE0;
			if ( e0 >= 0.0f ) {
				e1 = off * facet->edgePlanes[1].normal[2] + baseE1;
				if ( e1 >= 0.0f && e0 + e1 <= 1.0f ) {
					return qtrue;
				}
			}
			if ( capDist < radius ) {
				off = capDelta;
			} else {
				off = ( radius - surfDist ) * invNz;
			}
			e0 = off * facet->edgePlanes[0].normal[2] + baseE0;
			if ( e0 < 0.0f ) {
				continue;
			}
			e1 = off * facet->edgePlanes[1].normal[2] + baseE1;
			if ( e1 < 0.0f ) {
				continue;
			}
			if ( e0 + e1 > 1.0f ) {
				continue;
			}
			return qtrue;
		}

		VectorMA( tw->start, -surfDist, facet->surfacePlane.normal, proj );
		e0 = ( proj[2] * facet->edgePlanes[0].normal[2]
			   + proj[1] * facet->edgePlanes[0].normal[1] )
			 + proj[0] * facet->edgePlanes[0].normal[0]
			 - facet->edgePlanes[0].dist;
		e1 = ( proj[2] * facet->edgePlanes[1].normal[2]
			   + proj[1] * facet->edgePlanes[1].normal[1] )
			 + proj[0] * facet->edgePlanes[1].normal[0]
			 - facet->edgePlanes[1].dist;
		outside = 0;
		outside |= ( e1 + e0 > 1.0f );
		outside |= ( e0 < 0.0f ) << 1;
		outside |= ( e1 < 0.0f ) << 2;
		if ( !outside ) {
			return qtrue;
		}

		for ( e = 0; e < 3; e++ ) {
			if ( outside & ( 1 << e ) ) {
				cyl = CM_TC_FACETS( tc )[i].edgeCylinders[e];
				if ( !cyl ) {
					continue;
				}
				VectorSubtract( tw->start, cyl->origin, d );
				along = ( d[2] * cyl->axis[2] + d[1] * cyl->axis[1] ) + d[0] * cyl->axis[0];
				if ( !( along >= 0.0f ) ) {
					continue;
				}
				if ( !( along <= cyl->length ) ) {
					continue;
				}
				VectorMA( d, -along, cyl->axis, d );
				distSq = ( d[2] * d[2] + d[1] * d[1] ) + d[0] * d[0];
				if ( distSq < tw->sphere.radius * tw->sphere.radius ) {
					return qtrue;
				}
			} else {
				vert = CM_TC_FACETS( tc )[i].vertexSpheres[e];
				if ( !vert ) {
					continue;
				}
				VectorSubtract( tw->start, vert->origin, d );
				distSq = ( d[2] * d[2] + d[1] * d[1] ) + d[0] * d[0];
				if ( distSq < tw->sphere.radius * tw->sphere.radius ) {
					return qtrue;
				}
			}
		}
	}

	return qfalse;
}

void CM_TraceSquareThroughTerrainCollide( traceWork_t *tw, terrainCollide_t *tc ) {
	float savedStartZ, savedEndZ, savedRadius;

	if ( !cm_boxOnTerrainWarned ) {
		cm_boxOnTerrainWarned = 1;
		Com_DPrintf( "^1Box collision on terrain currently being faked with capsule collision\n" );
	}

	savedStartZ = tw->start[2];
	savedEndZ = tw->end[2];
	savedRadius = tw->sphere.radius;

	tw->sphere.use = 1;
	tw->sphere.radius = tw->maxs[0];

	CM_TraceSphereThroughTerrainCollide( tw, tc );

	tw->sphere.use = 0;
	tw->start[2] = savedStartZ;
	tw->end[2] = savedEndZ;
	tw->sphere.radius = savedRadius;
}

void CM_TraceThroughTerrainCollide( traceWork_t *tw, terrainCollide_t *tc ) {
	if ( tw->isPoint ) {
		CM_TracePointThroughTerrainCollide( tw, tc );
		return;
	}

	if ( tw->sphere.use ) {
		float savedStartZ = tw->start[2];
		float savedEndZ = tw->end[2];

		CM_TraceSphereThroughTerrainCollide( tw, tc );

		tw->start[2] = savedStartZ;
		tw->end[2] = savedEndZ;
		return;
	}

	CM_TraceSquareThroughTerrainCollide( tw, tc );

	if ( 0 )
		Com_Printf( "" );
}

qboolean CM_SightTraceThroughTerrainCollide( traceWork_t *tw, terrainCollide_t *tc ) {
	traceWork_t sightWork;

	sightWork = *tw;
	sightWork.trace.fraction = 1.0f;

	CM_TraceThroughTerrainCollide( &sightWork, tc );

	return sightWork.trace.fraction == 1.0f;
}

qboolean CM_PositionTestInTerrainCollide( traceWork_t *tw, terrainCollide_t *tc ) {
	float savedStartZ, savedEndZ;
	qboolean result;

	if ( tw->isPoint ) {
		return qfalse;
	}

	savedStartZ = tw->start[2];
	savedEndZ = tw->end[2];

	result = CM_PositionTestSphereWithTerrainCollide( tw, tc );

	tw->start[2] = savedStartZ;
	tw->end[2] = savedEndZ;

	return result;
}
