/*
 * cm_polylib.h -- windings
 */

#ifndef __CM_POLYLIB_H__
#define __CM_POLYLIB_H__

#include "../universal/q_shared.h"

/* p is variable sized, see AllocWinding */
typedef struct winding_t {
	int numpoints;
	vec3_t p[4];
} winding_t;

/* cm_polylib.c */
void ChopWindingInPlace( winding_t **inout, const vec3_t normal, vec_t dist, vec_t epsilon );
void FreeWinding( winding_t *w );
void WindingBounds( const winding_t *w, vec3_t mins, vec3_t maxs );
winding_t *BaseWindingForPlane( const vec3_t normal, vec_t dist );
winding_t *CopyWinding( const winding_t *w );

#endif  /* __CM_POLYLIB_H__ */
