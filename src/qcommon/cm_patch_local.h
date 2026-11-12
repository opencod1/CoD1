/*
 * cm_patch_local.h -- what cm_patch.c makes of a curved patch
 */

#ifndef __CM_PATCH_LOCAL_H__
#define __CM_PATCH_LOCAL_H__

#include "qcommon.h"

typedef struct patchPlane_t {
	float plane[4];
	int signbits;
} patchPlane_t;

#define MAX_PATCH_PLANES        4096
#define MAX_FACET_BORDERS       26

typedef struct {
	int surfacePlane;
	int numBorders;                             /* 3 or four + 6 axial bevels + 4 or 3 * 4 edge bevels */
	int borderPlanes[MAX_FACET_BORDERS];
	qboolean borderInward[MAX_FACET_BORDERS];
	qboolean borderNoAdjust[MAX_FACET_BORDERS];
} facet_t;

typedef struct patchCollide_s {
	int numPlanes;
	patchPlane_t    *planes;
	int numFacets;
	facet_t         *facets;
} patchCollide_t;

#define MAX_GRID_SIZE   129

typedef struct {
	int width;
	int height;
	qboolean wrapWidth;
	qboolean wrapHeight;
	vec3_t points[MAX_GRID_SIZE][MAX_GRID_SIZE];    /* [width][height] */
} cGrid_t;

#endif  /* __CM_PATCH_LOCAL_H__ */
