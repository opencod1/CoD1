/*
 * cm_public.h -- the collision records shared by the collision module and
 * the server.
 *
 * qcommon.h includes it.  What only the cm_*.c files need is in cm_local.h;
 * what they need from the server, to clip against an entity, is in the
 * server's server.h.
 */

#ifndef __CM_PUBLIC_H__
#define __CM_PUBLIC_H__

/*
=============================================================================

			SERVER-SIDE WORK RECORDS PASSED THROUGH THE SECTOR TREE

	The server fills these in for a trace.  cm_world.c takes them through the
	world sectors, and hands every entity that may be in the way back to the
	server.

=============================================================================
*/

/*
 * A trace with a box.
 *
 * outerSize is half the size of the box plus one unit.  If the split plane of
 * a world sector is farther away than that, only one of its children can be
 * touched.
 */
typedef struct moveclip_t {
	vec3_t mins;
	vec3_t maxs;
	vec3_t outerSize;
	vec3_t start;
	vec3_t end;
	trace_t trace;
	int passEntityNum;
	int passOwnerNum;
	int contentmask;
	qboolean capsule;
} moveclip_t;

typedef struct pointtrace_t {
	vec3_t start;
	vec3_t end;
	trace_t trace;
	int passEntityNum;
	int passOwnerNum;
	int contentmask;
	qboolean bLocational;
	const byte      *priorityMap;
	int reserved1;
	int reserved2;
} pointtrace_t;

/*
 * A sight trace with a box, which only finds out if something is in the way.
 * It ignores the entities passEntityNum and passOwnerNum, what they own, and
 * what has the same owner as they do.
 */
typedef struct sightclip_t {
	vec3_t mins;
	vec3_t maxs;
	vec3_t outerSize;
	vec3_t start;
	vec3_t end;
	int passEntityNum;
	int passOwnerNum;
	int passEntityOwnerNum;
	int passOwnerOwnerNum;
	int contentmask;
	qboolean capsule;
} sightclip_t;

/*
 * The same for a point.
 */
typedef struct sightpointtrace_t {
	vec3_t start;
	vec3_t end;
	int passEntityNum;
	int passOwnerNum;
	int passEntityOwnerNum;
	int passOwnerOwnerNum;
	int contentmask;
} sightpointtrace_t;

/* cm_world.c */
void CM_ClipMoveToEntities( moveclip_t *clip );
void CM_PointTraceToEntities( pointtrace_t *clip );
qboolean CM_ClipSightTraceToEntities( sightclip_t *clip );
qboolean CM_PointSightTraceToEntities( sightpointtrace_t *clip );

/* cm_load.c */
const char *CM_EntityString( void );
int CM_LeafArea( int leafnum );
int CM_LeafCluster( int leafnum );
int CM_NumInlineModels( void );
void CM_LoadMap( const char *name, qboolean clientload, int *checksum );
void CM_SaveLump( int lump, const void *data, int length, unsigned int *checksum );
clipHandle_t CM_InlineModel( int index );
clipHandle_t CM_TempBoxModel( const vec3_t mins, const vec3_t maxs, int contents, qboolean capsule );

/* cm_load.c */
void CM_ModelBounds( clipHandle_t model, vec3_t mins, vec3_t maxs );

/* cm_test.c */
byte *CM_ClusterPVS( int cluster );
int CM_BoxLeafnums( const vec3_t mins, const vec3_t maxs, int *list, int listsize, int *lastLeaf );
int CM_PointLeafnum( const vec3_t p );
qboolean CM_AreasConnected( int area1, int area2 );
void CM_AdjustAreaPortalState( int area1, int area2, qboolean open );
int CM_PointContents( const vec3_t p, clipHandle_t model );
int CM_TransformedPointContents( const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles );

/* cm_trace.c */
int CM_BoxSightTrace( int oldHitNum, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask, qboolean capsule );
int CM_TransformedBoxSightTrace( int oldHitNum, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask, const vec3_t origin, const vec3_t angles, qboolean capsule );
void CM_BoxTrace( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask, qboolean capsule );
void CM_TransformedBoxTrace( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask, const vec3_t origin, const vec3_t angles, qboolean capsule );
void CM_TransformedBoxTraceExternal( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask, const vec3_t origin, const vec3_t angles, qboolean capsule );
float CM_Q_fabs( float v );

/* cm_world.c */
int CM_AreaEntities( const vec3_t mins, const vec3_t maxs, int *entityList, int maxcount, int contentmask );
qboolean CM_TraceBox( const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, float fraction );
void CM_PointTraceStaticModels( trace_t *results, const vec3_t start, const vec3_t end, int contentmask );
cplane_t *CM_GetPlaneNum( int num );

#endif  /* __CM_PUBLIC_H__ */
