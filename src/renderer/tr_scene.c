#include "../qcommon/qcommon.h"
#include "tr_local.h"

int rendererVisibleModelWarningView;
int r_firstSceneCorona;
int r_firstSceneDlight;
int r_firstSceneDrawSurf;
int r_firstSceneEntity;
int r_firstScenePoly;
int r_numcoronas;
int r_numdlights;
int r_numentities;
int r_numpolys;
int r_numpolyverts;
int skyboxportal;
int drawskyboxportal;


/*
==================
R_ToggleSmpFrame

Reset the per-frame scene counters.
==================
*/
void R_ToggleSmpFrame( void ) {
	backEndData->commands.used = 0;

	r_firstSceneDrawSurf = 0;

	r_numdlights       = 0;
	r_firstSceneDlight = 0;

	r_numcoronas       = 0;
	r_firstSceneCorona = 0;

	r_numentities      = 0;
	r_firstSceneEntity = 0;

	r_numpolys       = 0;
	r_firstScenePoly = 0;

	r_numpolyverts = 0;
}

/*
=================
RE_ClearScene

Mark the current scene contents as the new baseline for the next scene.
=================
*/
void RE_ClearScene( void ) {
	r_firstSceneDlight = r_numdlights;
	r_firstSceneCorona = r_numcoronas;
	r_firstSceneEntity = r_numentities;
	r_firstScenePoly   = r_numpolys;
}

/*
======================
R_AddPolygonSurfaces

Adds all the scene's polys into this view's drawsurf list
======================
*/
void R_AddPolygonSurfaces( void ) {
	srfPoly_t *poly = tr.refdef.polys;
	shader_t  *shader;
	int        i;

	for ( i = 0; i < tr.refdef.numPolys; ++i, ++poly ) {
		tr.currentEntityNum = i & 0x3ff;
		tr.shiftedEntityNum = tr.currentEntityNum << QSORT_ENTITYNUM_SHIFT;

		shader = R_GetShaderByHandle( poly->hShader );

		if ( tr.refdef.numDrawSurfs < 0x10000 ) {
			tr.refdef.drawSurfs[ tr.refdef.numDrawSurfs ].sort =
					( ( ( tr.vertexStorageMode << 12 ) | shader->sortedIndex ) << QSORT_SHADERNUM_SHIFT )
					| tr.shiftedEntityNum | 2;
			tr.refdef.drawSurfs[ tr.refdef.numDrawSurfs ].surface = (surfaceType_t *)poly;
			++tr.refdef.numDrawSurfs;
		}
	}
}

/*
===================
RE_AddPolyToScene

Add one polygon (numVerts verts) to the scene.
===================
*/
void RE_AddPolyToScene( qhandle_t hShader, int numVerts, const polyVert_t *verts ) {
	srfPoly_t  *poly;
	polyVert_t *polyVerts;

	if ( !tr.registered )
		return;

	if ( !hShader )
		hShader = tr.defaultShader->index;

	if ( r_numpolyverts + numVerts > max_polyverts )
		return;
	if ( r_numpolys >= max_polys )
		return;

	poly      = &backEndData->polys[ r_numpolys ];
	polyVerts = &backEndData->polyVerts[ r_numpolyverts ];

	poly->surfaceType = SF_POLY;
	poly->hShader     = hShader;
	poly->numVerts    = numVerts;
	poly->verts       = polyVerts;

	memcpy( polyVerts, verts, sizeof( polyVert_t ) * numVerts );
	++r_numpolys;
	r_numpolyverts += numVerts;
}

/*
====================
RE_AddPolysToScene

Add numPolys polygons of numVerts verts each, sharing one shader; their
vertex data is packed contiguously in verts.
====================
*/
void RE_AddPolysToScene( qhandle_t hShader, int numVerts, const polyVert_t *verts, int numPolys ) {
	srfPoly_t  *poly;
	int         i;

	if ( !tr.registered )
		return;

	if ( !hShader ) {
		ri.Printf( PRINT_WARNING, "WARNING: RE_AddPolysToScene: NULL poly shader\n" );
		return;
	}

	for ( i = 0; i < numPolys; ++i ) {
		if ( r_numpolyverts + numVerts > max_polyverts || r_numpolys >= max_polys )
			return;

		poly = &backEndData->polys[ r_numpolys ];
		poly->surfaceType = SF_POLY;
		poly->hShader     = hShader;
		poly->numVerts    = numVerts;
		poly->verts       = &backEndData->polyVerts[ r_numpolyverts ];

		memcpy( poly->verts, &verts[ numVerts * i ], sizeof( polyVert_t ) * numVerts );
		++r_numpolys;
		r_numpolyverts += numVerts;
	}
}

#ifndef SINGLEPLAYER
vec_t VectorDistance( const vec3_t p1, const vec3_t p2 );

/*
====================
R_FurthestReplaceableRefEntity

The scene model entity farthest from the view, or -1 when there is none
====================
*/
static int R_FurthestReplaceableRefEntity( void ) {
	int             entityIndex;
	int             furthestIndex;
	float           furthestDist;
	float           dist;
	trRefEntity_t  *refEnt;

	furthestIndex = -1;
	furthestDist  = 0;
	for ( entityIndex = r_firstSceneEntity; entityIndex < r_numentities; entityIndex++ ) {
		refEnt = &backEndData->entities[ entityIndex ];
		if ( refEnt->e.reType == RT_DOBJ || refEnt->e.reType == RT_MODEL )
			continue;
		dist = ( VectorDistance( refEnt->e.origin, tr.refdef.vieworg ) );
		if ( furthestDist < dist ) {
			furthestDist  = dist;
			furthestIndex = entityIndex;
		}
	}

	return furthestIndex;
}

/*
====================
R_SetSceneRefEntity
====================
*/
static void R_SetSceneRefEntity( int entityIndex, const refEntity_t *ent, renderer_static_model_t *staticModelLighting ) {
	memcpy( &backEndData->entities[ entityIndex ].e, ent, sizeof( refEntity_t ) );

	backEndData->entities[ entityIndex ].lightingCalculated  = 0;
	backEndData->entities[ entityIndex ].cullState           = 0;
	backEndData->entities[ entityIndex ].staticModelLighting = staticModelLighting;
	backEndData->entities[ entityIndex ].lightCount          = 0;
}
#endif
void RE_AddRefEntityToScene( const refEntity_t *ent, renderer_static_model_t *staticModelLighting ) {
	int            reType;
#ifndef SINGLEPLAYER
	int            entityIndex;
#endif

	if ( !tr.registered )
		return;

#ifdef SINGLEPLAYER
	if ( com_statmon->integer && r_numentities >= ENTITYNUM_WORLD * 9 / 10 )
#else
	if ( com_statmon->integer && r_numentities >= 919 )
#endif
		StatMon_Warning( 9, 3000, "gfx/2d/warning@models.jpg" );

	if ( r_numentities >= ENTITYNUM_WORLD ) {
		if ( rendererVisibleModelWarningView != tr.viewCount ) {
			rendererVisibleModelWarningView = tr.viewCount;
			ri.Printf( PRINT_WARNING, "too many visible models (more than %i)\n", ENTITYNUM_WORLD - 1 );
		}
#ifndef SINGLEPLAYER
		entityIndex = R_FurthestReplaceableRefEntity();
		if ( entityIndex < 0 )
			return;
		R_SetSceneRefEntity( entityIndex, ent, staticModelLighting );
#endif
		return;
	}

	reType = ent->reType;
	if ( reType < 0 || reType >= 16 )
		ri.Error( ERR_DROP, "\x15" "RE_AddRefEntityToScene: bad reType %i", reType );

#ifdef SINGLEPLAYER
#define SCENE_ENT  backEndData->entities[ r_numentities ]
	memcpy( &SCENE_ENT.e, ent, sizeof( refEntity_t ) );

	SCENE_ENT.lightingCalculated                   = 0;
	SCENE_ENT.cullState                            = 0;
	SCENE_ENT.staticModelLighting                  = staticModelLighting;
	SCENE_ENT.lightCount                           = 0;
#undef SCENE_ENT
#else
	R_SetSceneRefEntity( r_numentities, ent, staticModelLighting );
#endif
	++r_numentities;
	++tr.refdef.num_entities;
}

/*
====================
RE_AddLightToScene

Register a point light.  radius drives the intensity (radius^2 / 32).
====================
*/
void RE_AddLightToScene( const float *origin, float radius, float r, float g, float b ) {
	dlight_t *light;
	float     intensity;

	if ( !tr.registered || r_numdlights >= MAX_DLIGHTS || radius <= 0.0f )
		return;

	intensity = radius * radius * 0.03125f;
	light = &backEndData->dlights[ r_numdlights++ ];

	light->radius    = radius;
	light->type      = R_LIGHT_TYPE_POINT;
	light->color[0]  = r;
	light->color[1]  = g;
	light->color[2]  = b;
	light->intensity = intensity;

	light->ambient[0] = 0.0f;
	light->ambient[1] = 0.0f;
	light->ambient[2] = 0.0f;
	light->ambient[3] = 1.0f;

	light->diffuse[0] = tr.identityLight * intensity * r;
	light->diffuse[1] = tr.identityLight * intensity * g;
	light->diffuse[2] = tr.identityLight * intensity * b;
	light->diffuse[3] = 1.0f;

	light->specular[0] = 0.0f;
	light->specular[1] = 0.0f;
	light->specular[2] = 0.0f;
	light->specular[3] = 1.0f;

	light->position[0] = origin[0];
	light->position[1] = origin[1];
	light->position[2] = origin[2];
	light->position[3] = 1.0f;

	light->constantAttenuation  = 0.001f;
	light->linearAttenuation    = 0.0f;
	light->quadraticAttenuation = 1.0f;
	light->spotExponent         = 0.0f;
	light->spotCutoff           = 180.0f;
}

void RE_AddCoronaToScene( const float *origin, float r, float g, float b,
                                  float scale, int id, int flags ) {
	corona_t *corona;

	if ( !tr.registered || r_numcoronas >= MAX_CORONAS )
		return;

	if ( id < 0 || id >= MAX_GENTITIES ) {
		ri.Printf( PRINT_DEVELOPER, "^3added corona with invalid id %i (should be >= 0 and < %i)\n", id, MAX_GENTITIES );
		return;
	}

	corona = &backEndData->coronas[ r_numcoronas++ ];
	corona->origin[0] = origin[0];
	corona->origin[1] = origin[1];
	corona->origin[2] = origin[2];
	corona->color[0]  = r;
	corona->color[1]  = g;
	corona->color[2]  = b;
	corona->scale     = scale;
	corona->id        = id;
	corona->flags     = flags;
}

/*
=================
RE_RenderScene

Draw a 3D view into a part of the window, then return
to 2D drawing.

Rendering a scene may require multiple views to be rendered
to handle mirrors,
=================
*/
void RE_RenderScene( const refdef_t *fd ) {
	viewParms_t parms;
	int         startTime;
	int         rdflags;
	float       fov;
#ifndef SINGLEPLAYER
	float       fovScale;
	float       lodScale;
	float       lodBias;
#endif

	if ( !tr.registered )
		return;

	GLimp_LogComment( "====== RE_RenderScene =====\n" );

	if ( r_norefresh->integer )
		return;

	startTime = ri.Milliseconds();

	if ( !tr.world && ( fd->rdflags & RDF_NOWORLDMODEL ) == 0 )
		ri.Error( ERR_DROP, "\x15" "R_RenderScene: NULL worldmodel" );

	tr.refdef.x          = fd->x;
	tr.refdef.y          = fd->y;
	tr.refdef.width      = fd->width;
	tr.refdef.height     = fd->height;
	tr.refdef.fov_x      = fd->fov_x;
	tr.refdef.fov_y      = fd->fov_y;
	VectorCopy( fd->vieworg, tr.refdef.vieworg );
	VectorCopy( fd->viewaxis[0], tr.refdef.viewaxis[0] );
	VectorCopy( fd->viewaxis[1], tr.refdef.viewaxis[1] );
	VectorCopy( fd->viewaxis[2], tr.refdef.viewaxis[2] );
	tr.refdef.time       = fd->time;
	tr.refdef.rdflags    = fd->rdflags;

	rdflags = fd->rdflags;
	if ( ( rdflags & RDF_SKYBOXPORTAL ) != 0 )
		drawskyboxportal = 1;
	if ( ( rdflags & RDF_DRAWSKYBOX ) != 0 )
		skyboxportal = 1;
	else
		skyboxportal = 0;

	tr.refdef.floatTime          = tr.refdef.time * 0.001f;
	tr.refdef.numDrawSurfs       = r_firstSceneDrawSurf;
	tr.refdef.drawSurfs          = backEndData->drawSurfs;
	tr.refdef.num_entities       = r_numentities - r_firstSceneEntity;
	tr.refdef.entities           = &backEndData->entities[r_firstSceneEntity];
	tr.refdef.entitySurfaces     = backEndData->entitySurfaces;
	tr.refdef.entitySurfaceCount = 0;
	tr.refdef.num_dlights        = r_numdlights - r_firstSceneDlight;
	tr.refdef.entityDlightCount  = tr.refdef.num_dlights;
	tr.refdef.dlights            = &backEndData->dlights[r_firstSceneDlight];
	tr.refdef.num_coronas        = r_numcoronas - r_firstSceneCorona;
	tr.refdef.coronas            = &backEndData->coronas[r_firstSceneCorona];
	tr.refdef.numPolys           = r_numpolys - r_firstScenePoly;
	tr.refdef.polys              = &backEndData->polys[r_firstScenePoly];

	if ( !r_dynamiclight->integer )
		tr.refdef.entityDlightCount = 0;
	if ( r_dynamiclight->integer != 1 )
		tr.refdef.num_dlights = 0;
	if ( r_dynamiclight->integer == 3 )
		ri.Printf( PRINT_ALL, "%i dynamic lights in scene\n", tr.refdef.num_dlights );

	/* ---- build the primary view ---- */
	memset( &parms, 0, sizeof( parms ) );

	parms.viewportX      = tr.refdef.x;
	parms.viewportY      = glConfig.vidHeight - tr.refdef.height - tr.refdef.y;
	parms.viewportWidth  = tr.refdef.width;
	parms.viewportHeight = tr.refdef.height;
	parms.fovX           = tr.refdef.fov_x;
	parms.fovY           = tr.refdef.fov_y;
	parms.isPortal       = 0;

	/* lodScale is scaled by tan(narrower-fov/2) relative to a 40-degree base */
#ifndef SINGLEPLAYER
	/* r_lodscale is capped at 4 and r_lodbias at 0; the bias is scaled too */
	lodScale = min( 4.0f, r_lodscale->value );
	lodBias  = min( 0.0f, r_lodbias->value );
#endif
	if ( parms.fovX <= parms.fovY )
		fov = parms.fovX;
	else
		fov = parms.fovY;
#ifdef SINGLEPLAYER
	parms.lodScale = tan( fov * M_PI / 360.0f ) / tan( 40.0f * M_PI / 180.0f );
	parms.lodScale *= r_lodscale->value;
	parms.lodBias  = r_lodbias->value;
#else
	fovScale = tan( fov * M_PI / 360.0f ) / tan( 40.0f * M_PI / 180.0f );
	parms.lodScale = fovScale * lodScale;
	parms.lodBias  = fovScale * lodBias;
#endif

	VectorCopy( fd->vieworg, parms.or.origin );
	VectorCopy( fd->viewaxis[0], parms.or.axis[0] );
	VectorCopy( fd->viewaxis[1], parms.or.axis[1] );
	VectorCopy( fd->viewaxis[2], parms.or.axis[2] );

	VectorCopy( fd->vieworg, parms.pvsOrigin );

	R_RenderView( &parms );

	r_firstSceneDrawSurf = tr.refdef.numDrawSurfs;
	r_firstSceneEntity   = r_numentities;
	r_firstSceneDlight   = r_numdlights;
	r_firstScenePoly     = r_numpolys;

	tr.frontEndMsec += ri.Milliseconds() - startTime;
}


/*
=================
R_GetLodDist

Distance from the view origin to the entity, scaled by lodScale/lodBias and
the entity's axis scale when it has one.
=================
*/
#ifdef SINGLEPLAYER
double VectorDistance( const vec3_t p1, const vec3_t p2 );
#endif
double R_GetLodDist( const refEntity_t *ent ) {
	float dist;
	float lodDist;

	dist = ( VectorDistance( ent->origin, tr.viewParms.or.origin ) );

	lodDist = tr.viewParms.lodScale * dist + tr.viewParms.lodBias;
	if ( ent->nonNormalizedAxes != 0.0f )
		lodDist = lodDist / ent->nonNormalizedAxes;
	return lodDist;
}
