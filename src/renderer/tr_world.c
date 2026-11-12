#include "../qcommon/qcommon.h"
#include "tr_local.h"


static int R_CullSurface( srfTriangles_t *data ) {
	if ( !r_nocull->integer && data->surfaceType >= SF_TRIANGLES )
		return R_CullLocalBox( data->bounds ) == CULL_OUT;
	return 0;
}

/*
=================
R_DlightTris

Return the subset of dlightBits whose lights actually overlap the surface's
world-space bounding box.
=================
*/
int R_DlightTris( srfTriangles_t *surf, int dlightBits ) {
	dlight_t *dl;
	int       survivingBits;
	int       i;

	dl = tr.refdef.dlights;
	survivingBits = 0;

	for ( i = 0; i < tr.refdef.num_dlights; i++, dl++ ) {
		if ( !(dlightBits & (1 << i)) )
			continue;
		if ( surf->bounds[0][0] >= dl->transformed[0] + dl->radius
			|| surf->bounds[1][0] <= dl->transformed[0] - dl->radius
			|| surf->bounds[0][1] >= dl->transformed[1] + dl->radius
			|| surf->bounds[1][1] <= dl->transformed[1] - dl->radius
			|| surf->bounds[0][2] >= dl->transformed[2] + dl->radius
			|| surf->bounds[1][2] <= dl->transformed[2] - dl->radius )
			continue;
		survivingBits |= 1 << i;
	}

	return survivingBits;
}

/*
=================
R_DlightSurface
=================
*/
int R_DlightSurface( msurface_t *surf, int dlightBits ) {
	srfTriangles_t *data;

	data = (srfTriangles_t *)surf->data;
	if ( data->surfaceType >= SF_TRIANGLES )
		data->dlightBits = R_DlightTris( data, dlightBits );
	else
		dlightBits = 0;

	if ( dlightBits )
		++tr.pc.c_dlightSurfaces;

	return dlightBits;
}

/*
===================
R_AddWorldSurface
===================
*/
void R_AddWorldSurface( int dlightBits, msurface_t *surf ) {
	srfTriangles_t *data;
	int       result;

	result = tr.viewCount;
	if ( surf->viewCount == tr.viewCount )
		return;
	surf->viewCount = tr.viewCount;

	if ( (result = R_CullSurface( (srfTriangles_t *)surf->data )) != 0 )
		return;

	if ( dlightBits ) {
		dlightBits = R_DlightSurface( surf, dlightBits );
		dlightBits = dlightBits != 0;
	}

	data = (srfTriangles_t *)surf->data;
	if ( data->surfaceType >= SF_TRIANGLES )
		R_AddDrawSurf( data->storageMode, surf->shader, (surfaceType_t *)data, dlightBits, 0, 0 );
	else
		R_AddDrawSurf( tr.vertexStorageMode, surf->shader, (surfaceType_t *)data, dlightBits, 0, 0 );
}

/*
=========================
R_AddBrushModelSurfaces
=========================
*/
void R_AddBrushModelSurfaces( trRefEntity_t *ent ) {
	bmodel_t      *bmodel;
	int            i;

	if ( ent->cullState == CULL_OUT )
		return;
	if ( !r_drawBModels->integer )
		return;

	R_RotateForModelEntity( ent, &tr.viewParms, &tr.or );
	bmodel = tr.models[ent->e.hModel]->bmodel;
	R_DlightBmodel( bmodel );

	for ( i = 0; i < bmodel->numSurfaces; i++ )
		R_AddWorldSurfaceNoCull( tr.currentEntity->needDlights,
		                         &bmodel->firstSurface[i] );
}

mnode_t *R_PointInLeaf( const float *p ) {
	mnode_t *node;

	if ( !tr.world )
		ri.Error( ERR_DROP, "\x15" "R_PointInLeaf: bad model" );

	node = tr.world->nodes;
	while ( node->contents == CONTENTS_NODE ) {
		const cplane_t *plane = node->u.node.plane;
		if ( plane->normal[2] * p[2] + plane->normal[1] * p[1] + plane->normal[0] * p[0] - plane->dist > 0.0f )
			node = node->u.node.children[0];
		else
			node = node->u.node.children[1];
	}
	return node;
}

/*
====================
R_AddWorldSurfaces

Add every world surface and every static model to the view, without dlights or
the DPVS.
====================
*/
void R_AddWorldSurfaces( void ) {
	msurface_t *surf;
	srfTriangles_t   *data;
	dpvsCell_t  *cell;
	dpvsCellModelLink_t *link;
	int         i;

	if ( !r_drawworld->integer )
		return;
	if ( tr.refdef.rdflags & RDF_NOWORLDMODEL )
		return;

	tr.currentEntityNum = ENTITYNUM_WORLD;
	tr.shiftedEntityNum = ENTITYNUM_WORLD << QSORT_ENTITYNUM_SHIFT;
	tr.refdef.num_dlights = 0;

	for ( i = 0; i < tr.world->numsurfaces; i++ ) {
		surf = &tr.world->surfaces[i];
		if ( surf->viewCount == tr.viewCount )
			continue;
		surf->viewCount = tr.viewCount;
		data = (srfTriangles_t *)surf->data;
		if ( R_CullSurface( data ) )
			continue;
		if ( data->surfaceType >= SF_TRIANGLES )
			R_AddDrawSurf( data->storageMode, surf->shader, (surfaceType_t *)data, 0, 0, 0 );
		else
			R_AddDrawSurf( tr.vertexStorageMode, surf->shader, (surfaceType_t *)data, 0, 0, 0 );
	}

	cell = tr.world->cells;
	for ( i = 0; i < tr.world->cellCount; i++, cell++ ) {
		for ( link = cell->modelLinks; link; link = link->next ) {
			if ( link->model->viewCount != tr.viewCount ) {
				link->model->viewCount = tr.viewCount;
				RE_AddRefEntityToScene( &link->model->e, link->model );
			}
		}
	}
}
