/*
 * tr_staticmodel.c -- static models, the xmodels placed in the world.
 *
 * The placements of a model share its surfaces, which are merged by shader and
 * put into vertex buffers.  A placement is linked into the cells it touches and
 * its lit vertices are kept in the static model cache.
 */

#include <malloc.h>
#include "../qcommon/qcommon.h"
#include "tr_local.h"

extern char g_default[];   /* the default model */

/* ------------------------------------------------------------------------- *
 *  Static-model surface geometry.
 *
 *  R_FinishDObjToStaticModel merges every source XSurface that shares a shader
 *  into one smSurface_t and builds the smSurfaceList_t (one per LOD) that the
 *  registered model points at.
 * ------------------------------------------------------------------------- */

/* shader.needsFlags masks that select the vertex format an optimized surface
 * uses: geometry that needs no normals (SM_NEEDS_NORMALS_MASK clear) uses T2V3,
 * otherwise T2N3V3 unless SM_NO_OPTIMIZE_MASK is also set (then it is left
 * unoptimized). */
#define SM_NEEDS_NORMALS_MASK     0x3FF5FD00
#define SM_NO_OPTIMIZE_MASK       0x3FF7FC00


/* interleaved optimized-vertex formats written into the GPU buffers */
typedef struct {
	float texCoord[2];
	float position[3];
} smVertexT2V3_t;

typedef struct {
	float texCoord[2];
	float normal[3];
	float position[3];
} smVertexT2N3V3_t;

/* ------------------------------------------------------------------------- *
 *  Placed static-model instances.
 *
 *  worldStaticModel_t is the pending placement built by R_CreateStaticModel and
 *  threaded on interimModels.  R_AddStaticModelToWorld turns each into a
 *  renderer_static_model_t that is filtered into the world cells and owns the
 *  per-surface vertex cache (surfaceLightingCache[]).
 * ------------------------------------------------------------------------- */
typedef struct worldStaticModel_s {
	char                       name[MAX_QPATH];
	vec3_t                     origin;
	float                      axis[3][3];
	float                      axisScale;     /* VectorMax of the model scale */
	vec3_t                     color;
	smRegisteredModel_t       *registered;
	vec3_t                     boundsMin;
	vec3_t                     boundsMax;
	struct worldStaticModel_s *next;
} worldStaticModel_t;

worldStaticModel_t *interimModels;


/*
====================
R_AddModelToCell

Prepend one static-model reference to a world cell's list, unless the cell's
head already references this model.  Returns the (new or existing) head.
====================
*/
static dpvsCellModelLink_t *R_AddModelToCell( int cellIndex, world_t *world, renderer_static_model_t *model ) {
	dpvsCell_t          *cell = &world->cells[cellIndex];
	dpvsCellModelLink_t *ref;

	ref = cell->modelLinks;
	if ( !ref || ref->model != model ) {
		ref = (dpvsCellModelLink_t *)ri.Hunk_Alloc( sizeof( *ref ) );
		ref->model = model;
		ref->next = cell->modelLinks;
		cell->modelLinks = ref;
	}
	return ref;
}

/*
============================
R_FilterModelIntoCells_r

Add the static model to every cell its bounding box reaches.
============================
*/
static void R_FilterModelIntoCells_r( world_t *world, mnode_t *node, renderer_static_model_t *model, float *mins, float *maxs ) {
	int       side;

	for ( ;; ) {
		if ( node->cellIndex != -2 ) { /* leaf */
			if ( node->cellIndex < 0 )
				return;
			{
				R_AddModelToCell( node->cellIndex, world, model );
				return;
			}
		}
		side = BoxOnPlaneSide( mins, maxs, node->u.node.plane );
		if ( side == 3 ) { /* straddles the plane */
			if ( node->u.node.plane->type < 3 ) {
				float newMins[3];
				float newMaxs[3];

				/* axial split: front half clipped to mins[axis] = dist, back half to maxs */
				VectorCopy( mins, newMins );
				newMins[node->u.node.plane->type] = node->u.node.plane->dist;
				VectorCopy( maxs, newMaxs );
				newMaxs[node->u.node.plane->type] = node->u.node.plane->dist;
				if ( newMins[node->u.node.plane->type] < maxs[node->u.node.plane->type] )   /* front half not empty */
					R_FilterModelIntoCells_r( world, node->u.node.children[0], model, newMins, maxs );
				R_FilterModelIntoCells_r( world, node->u.node.children[1], model, mins, newMaxs );
				return;
			}
			/* non-axial split -> recurse both */
			R_FilterModelIntoCells_r( world, node->u.node.children[0], model, mins, maxs );
			node = node->u.node.children[1];
		} else { /* wholly on one side */
			node = node->u.node.children[side - 1];
		}
	}
}

/*
=============================
R_OptimizeSModelSurfGeneric

Interleave a merged surface's vertices in system memory: T2V3 (tex + position) if
the shader needs no normals, else T2N3V3 (tex + normal + position).
=============================
*/
void R_OptimizeSModelSurfGeneric( smSurface_t *surf ) {
	int          result;
	int i,size;

	if ( (surf->shader->needsFlags&SM_NEEDS_NORMALS_MASK)==0 ) {
		smVertexT2V3_t *out;

		surf->storageMode = 3;
		surf->surfaceType = SF_STATICMODEL_T2V3_GENERIC;
		size=20*surf->vertexCount;out=(smVertexT2V3_t *)ri.Hunk_Alloc( size );
		surf->gpuVertexBuffer = out;
		for ( i = 0; i < surf->vertexCount; ++i ) {
			((smVertexT2V3_t *)surf->gpuVertexBuffer)[i].texCoord[0] = surf->texCoords[i][0];
			((smVertexT2V3_t *)surf->gpuVertexBuffer)[i].texCoord[1] = surf->texCoords[i][1];
			((smVertexT2V3_t *)surf->gpuVertexBuffer)[i].position[0] = surf->vertices[i][0];
			((smVertexT2V3_t *)surf->gpuVertexBuffer)[i].position[1] = surf->vertices[i][1];
			((smVertexT2V3_t *)surf->gpuVertexBuffer)[i].position[2] = surf->vertices[i][2];
		}
	} else {
		if ( (surf->shader->needsFlags & SM_NO_OPTIMIZE_MASK) == 0 ) {
			smVertexT2N3V3_t *out;

			surf->storageMode = 3;
			surf->surfaceType = SF_STATICMODEL_T2N3V3_GENERIC;
			size=32*surf->vertexCount;out=(smVertexT2N3V3_t *)ri.Hunk_Alloc( size );
			surf->gpuVertexBuffer = out;
			for ( i = 0; i < surf->vertexCount; ++i ) {
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].texCoord[0] = surf->texCoords[i][0];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].texCoord[1] = surf->texCoords[i][1];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].normal[0]   = surf->normals[i][0];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].normal[1]   = surf->normals[i][1];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].normal[2]   = surf->normals[i][2];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].position[0] = surf->vertices[i][0];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].position[1] = surf->vertices[i][1];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].position[2] = surf->vertices[i][2];
			}
		}
	}
	return;
}

/*
========================
R_OptimizeSModelSurfNV

As R_OptimizeSModelSurfGeneric, in NV static vertex memory.
========================
*/
void R_OptimizeSModelSurfNV( smSurface_t *surf ) {
	int i;

	if ( (surf->shader->needsFlags&SM_NEEDS_NORMALS_MASK)==0 ) {
		surf->surfaceType = SF_STATICMODEL_T2V3_NV;
		surf->storageMode = R_AllocMemoryNV( 1, 20 * surf->vertexCount, &surf->gpuVertexBuffer );
		for ( i = 0; i < surf->vertexCount; ++i ) {
			((smVertexT2V3_t *)surf->gpuVertexBuffer)[i].texCoord[0] = surf->texCoords[i][0];
			((smVertexT2V3_t *)surf->gpuVertexBuffer)[i].texCoord[1] = surf->texCoords[i][1];
			((smVertexT2V3_t *)surf->gpuVertexBuffer)[i].position[0] = surf->vertices[i][0];
			((smVertexT2V3_t *)surf->gpuVertexBuffer)[i].position[1] = surf->vertices[i][1];
			((smVertexT2V3_t *)surf->gpuVertexBuffer)[i].position[2] = surf->vertices[i][2];
		}
	} else {
		if ( (surf->shader->needsFlags & SM_NO_OPTIMIZE_MASK) == 0 ) {
			surf->surfaceType = SF_STATICMODEL_T2N3V3_NV;
			surf->storageMode = R_AllocMemoryNV( 1, 32 * surf->vertexCount, &surf->gpuVertexBuffer );
			for ( i = 0; i < surf->vertexCount; ++i ) {
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].texCoord[0] = surf->texCoords[i][0];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].texCoord[1] = surf->texCoords[i][1];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].normal[0]   = surf->normals[i][0];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].normal[1]   = surf->normals[i][1];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].normal[2]   = surf->normals[i][2];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].position[0] = surf->vertices[i][0];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].position[1] = surf->vertices[i][1];
				((smVertexT2N3V3_t *)surf->gpuVertexBuffer)[i].position[2] = surf->vertices[i][2];
			}
		}
	}
	return;
}

/*
=========================
R_OptimizeSModelSurfATI

Put a merged surface into an ATI object buffer, with its indexes if there is
ATI_element_array.  Returns 0 if that can't be done.
=========================
*/
int R_OptimizeSModelSurfATI( smSurface_t *surf ) {
	int          needsFlags;
	unsigned int indexBytes;
	int          vertexBytes;
	int          totalBytes;
	int          bufferBase;
	unsigned int alignedBytes;
	int          storageMode;
	int          i;

	needsFlags = surf->shader->needsFlags;
	indexBytes = (2 * surf->indexCount + 31) & 0xFFFFFFE0;
	if ( (needsFlags & SM_NEEDS_NORMALS_MASK) == 0 ) {
		surf->surfaceType = SF_STATICMODEL_T2V3_ATI;
		vertexBytes = 20 * surf->vertexCount;
	} else if ( (needsFlags & SM_NO_OPTIMIZE_MASK) == 0 ) {
		surf->surfaceType = SF_STATICMODEL_T2N3V3_ATI;
		vertexBytes = 32 * surf->vertexCount;
	} else {
		return 0;
	}

	totalBytes = vertexBytes;
	if ( glConfig.ATIElementArray )
		totalBytes = vertexBytes + indexBytes;   /* also reserve the index buffer */
	alignedBytes = (totalBytes + 31) & 0xFFFFFFE0;
	if ( (int)(tr.staticVertexMemoryPrimary.used + alignedBytes) <= tr.staticVertexMemoryPrimary.limit ) {
		bufferBase = tr.staticVertexMemoryPrimary.used;
		tr.staticVertexMemoryPrimary.used += alignedBytes;
		storageMode = 1;
	} else if ( (int)(tr.staticVertexMemorySecondary.used + alignedBytes) <= tr.staticVertexMemorySecondary.limit ) {
		bufferBase = tr.staticVertexMemorySecondary.used;
		tr.staticVertexMemorySecondary.used += alignedBytes;
		storageMode = 2;
	} else {
		storageMode = 0;
	}
	surf->storageMode = storageMode;
	if ( storageMode ) {
		if ( storageMode == 1 )
			surf->gpuVertexBuffer = (void *)tr.staticVertexMemoryPrimary.memory;
		else
			surf->gpuVertexBuffer = (void *)tr.staticVertexMemorySecondary.memory;
		surf->storageMode = 3;

		if ( glConfig.ATIElementArray ) {
			surf->gpuIndexBuffer = bufferBase + indexBytes;   /* vertex data after the indices */
			surf->gpuIndexOffset = bufferBase;
			qglUpdateObjectBufferATI( (int)surf->gpuVertexBuffer, bufferBase, 2 * surf->indexCount,
			                          surf->indices, GL_PRESERVE_ATI );
		} else {
			surf->gpuIndexOffset = 0;
			surf->gpuIndexBuffer = bufferBase;
		}

		if ( surf->surfaceType == SF_STATICMODEL_T2V3_ATI ) {
			smVertexT2V3_t staging[0x40000 / sizeof( smVertexT2V3_t )];

			for ( i = 0; i < surf->vertexCount; ++i ) {
				staging[i].texCoord[0] = surf->texCoords[i][0];
				staging[i].texCoord[1] = surf->texCoords[i][1];
				staging[i].position[0] = surf->vertices[i][0];
				staging[i].position[1] = surf->vertices[i][1];
				staging[i].position[2] = surf->vertices[i][2];
			}
			qglUpdateObjectBufferATI( (int)surf->gpuVertexBuffer, surf->gpuIndexBuffer, vertexBytes, staging, GL_PRESERVE_ATI );
		} else {
			smVertexT2N3V3_t staging[0x40000 / sizeof( smVertexT2N3V3_t )];

			for ( i = 0; i < surf->vertexCount; ++i ) {
				staging[i].texCoord[0] = surf->texCoords[i][0];
				staging[i].texCoord[1] = surf->texCoords[i][1];
				staging[i].normal[0]   = surf->normals[i][0];
				staging[i].normal[1]   = surf->normals[i][1];
				staging[i].normal[2]   = surf->normals[i][2];
				staging[i].position[0] = surf->vertices[i][0];
				staging[i].position[1] = surf->vertices[i][1];
				staging[i].position[2] = surf->vertices[i][2];
			}
			qglUpdateObjectBufferATI( (int)surf->gpuVertexBuffer, surf->gpuIndexBuffer, vertexBytes, staging, GL_PRESERVE_ATI );
		}
		return 1;
	}
	return 0;
}

/*
=========================
R_OptimizeSModelSurfARB

Put a merged surface into ARB vertex and index buffers.  Returns 0 if they can't
be created.
=========================
*/
int R_OptimizeSModelSurfARB( smSurface_t *surf ) {
	int          needsFlags;
	unsigned int indexBytes;
	int          vertexBytes;
	int          indexBuffer;
	int          vertexBuffer;
	int          i;

	indexBytes = (2 * surf->indexCount + 31) & 0xFFFFFFE0;
	needsFlags = surf->shader->needsFlags;
	if ( (needsFlags & SM_NEEDS_NORMALS_MASK) == 0 ) {
		surf->surfaceType = SF_STATICMODEL_T2V3_ARB;
		vertexBytes = 20 * surf->vertexCount;
	} else if ( (needsFlags & SM_NO_OPTIMIZE_MASK) == 0 ) {
		surf->surfaceType = SF_STATICMODEL_T2N3V3_ARB;
		vertexBytes = 32 * surf->vertexCount;
	} else {
		return 0;
	}

	indexBuffer = R_CreateBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, indexBytes, surf->indices, GL_STATIC_DRAW_ARB );
	surf->gpuIndexBuffer = indexBuffer;
	if ( !indexBuffer )
		return 0;

	if ( surf->surfaceType == SF_STATICMODEL_T2V3_ARB ) {
		smVertexT2V3_t staging[0x40000 / sizeof( smVertexT2V3_t )];

		for ( i = 0; i < surf->vertexCount; ++i ) {
			staging[i].texCoord[0] = surf->texCoords[i][0];
			staging[i].texCoord[1] = surf->texCoords[i][1];
			staging[i].position[0] = surf->vertices[i][0];
			staging[i].position[1] = surf->vertices[i][1];
			staging[i].position[2] = surf->vertices[i][2];
		}
		vertexBuffer = R_CreateBufferARB( GL_ARRAY_BUFFER_ARB, vertexBytes, staging, GL_STATIC_DRAW_ARB );
	} else {
		smVertexT2N3V3_t staging[0x40000 / sizeof( smVertexT2N3V3_t )];

		for ( i = 0; i < surf->vertexCount; ++i ) {
			staging[i].texCoord[0] = surf->texCoords[i][0];
			staging[i].texCoord[1] = surf->texCoords[i][1];
			staging[i].normal[0]   = surf->normals[i][0];
			staging[i].normal[1]   = surf->normals[i][1];
			staging[i].normal[2]   = surf->normals[i][2];
			staging[i].position[0] = surf->vertices[i][0];
			staging[i].position[1] = surf->vertices[i][1];
			staging[i].position[2] = surf->vertices[i][2];
		}
		vertexBuffer = R_CreateBufferARB( GL_ARRAY_BUFFER_ARB, vertexBytes, staging, GL_STATIC_DRAW_ARB );
	}
	surf->gpuVertexBuffer = (void *)vertexBuffer;
	if ( !vertexBuffer ) {
		qglDeleteBuffersARB( 1, (const GLuint *)&surf->gpuIndexBuffer );
		return 0;
	}
	return 1;
}

/*
==========================
R_SetupDObjToStaticModel

Allocate the registered model for a name.  Without r_optimizeSModels it only has
the name.
==========================
*/
smRegisteredModel_t *R_SetupDObjToStaticModel( DObj *dobj, const char *name ) {
	smRegisteredModel_t *registered;
	int                  lodCount;

	if ( r_optimize->integer && r_optimizeSModels->integer ) {
		XModel *model = dobj->models[0];
		lodCount = model->info->numLods;
		registered = (smRegisteredModel_t *)ri.Hunk_Alloc( strlen( name ) + 4 * lodCount + 13 );
		registered->name = (char *)&registered->lodSurfs[lodCount];   /* name follows the LOD slots */
		strcpy( (char *)registered->name, name );
		registered->lodCount = lodCount;
		registered->model = model;
	} else {
		registered = (smRegisteredModel_t *)ri.Hunk_Alloc( strlen( name ) + 13 );
		registered->name = (char *)&registered->lodSurfs[0];
		strcpy( (char *)registered->name, name );
		registered->lodCount = 0;
		registered->model = 0;
	}
	return registered;
}

/*
===========================
R_FinishDObjToStaticModel

Build the surfaces of a registered model, for every LOD.  The DObj's surfaces
that share a shader are merged, and go into a vertex buffer if possible.
===========================
*/
void R_FinishDObjToStaticModel( smRegisteredModel_t *registered, DObj *dobj ) {
	int                  numLods;
	int                  currentLod;
	shader_t *surfShaders[1024];      /* shader per source surface */
	shader_t *groupShaders[1024];     /* merged shader per group */
	int   surfGroup[1024];        /* group index per source surface */
	int   groupVertCount[1024];   /* per group: vertex count, then pass-2 write cursor */
	int   groupIndexCount[1024];  /* per group: index count, then pass-2 write cursor */

	numLods = XModelGetNumLods( dobj->models[0] );
	for ( currentLod = 0; currentLod < numLods; ++currentLod ) {
		int              partBits[4];
		int              lodIndex;
		DSurface  *surfRefs;
		smSurfaceList_t *surfList;
		int              surfaceCount;
		int              groupCount;
		int              child;
		int              indexCount;
		int              vertexCount;
		int              i;
		int              j;

		lodIndex = currentLod;   /* single-child static model: only child 0 is used */

		surfaceCount = 0;
		for ( child = dobj->numModels - 1; child >= 0; --child ) {
			int childLod = (&lodIndex)[child];
			if ( childLod >= 0 ) {
				XModelSurfs *surfs = dobj->models[child]->info->lodInfo[childLod].surfs;
				if ( surfs )
					surfaceCount += surfs->surfs->surfaceCount;
			}
		}
		if ( surfaceCount > 1024 )
			ri.Error( ERR_DROP, "\x15" "model '%s' has %i surfaces, which is more than %i\n",
			          registered->name, surfaceCount, 1024 );
		surfRefs = (DSurface *)alloca( 4 * surfaceCount );
		DObjGetSurfaces( partBits, dobj, surfRefs, &lodIndex );

		/* pass 1: merge surfaces sharing a shader into groups, summing their counts */
		groupCount = 0;
		for ( i = 0; i < surfaceCount; ++i ) {
			XSurface *surf;
			char     *shaderName;
			shader_t *shader;

			surf = DObjGetSurface( surfRefs[i].modelIndex, dobj, surfRefs[i].subMatIndex, &lodIndex );
			shaderName = va( "skins/%s", DObjGetSurfaceName( surfRefs[i].modelIndex, dobj, surfRefs[i].subMatIndex,
			                                              &lodIndex ) );
			shader = R_FindShader( shaderName, -1, 1, 7 );
			surfShaders[i] = shader;
			groupShaders[groupCount] = shader;
			if ( (shader->flags & SHADER_REMAPPED) != 0 )  /* SHADER_REMAPPED -> use the remap target */
				groupShaders[groupCount] = shader->remappedShader;
			indexCount = 3 * XSurfaceGetNumTris( surf );
			vertexCount = XSurfaceGetNumVerts( surf );
			for ( j = 0; j < groupCount; ++j ) {
				if ( groupShaders[j] == groupShaders[groupCount] ) {
					/* merge into existing group j */
					surfGroup[i] = j;
					groupIndexCount[j] += indexCount;
					groupVertCount[j] += vertexCount;
					goto nextSurface;
				}
			}
			/* new group */
			surfGroup[i] = groupCount;
			groupIndexCount[groupCount] = indexCount;
			groupVertCount[groupCount] = vertexCount;
			++groupCount;
nextSurface:
			;
		}

		/* allocate the surface list and each merged surface's arrays */
		surfList = (smSurfaceList_t *)ri.Hunk_Alloc( 48 * groupCount + 4 );
		surfList->surfaceCount = groupCount;
		for ( i = 0; i < groupCount; ++i ) {
			smSurface_t *record = &surfList->surfaces[i];
			int          texCoordBytes;
			int          normalBytes;
			int          vertexBytes;
			int          indexBytes;
			int          block;

			surfList->surfaces[i].surfaceType = SF_STATICMODEL;
			surfList->surfaces[i].storageMode = tr.vertexStorageMode;
			surfList->surfaces[i].shader      = groupShaders[i];
			record->cachedShader = R_CacheableStaticModelShader( groupShaders[i] );
			record->indexCount   = (unsigned short)groupIndexCount[i];
			record->vertexCount  = (unsigned short)groupVertCount[i];
			if ( (unsigned short)groupIndexCount[i] != groupIndexCount[i] || (unsigned short)groupVertCount[i] != groupVertCount[i] )
				ri.Error( ERR_DROP, "\x15" "model %s surface %s has more than 65,535 vertices"
				          " or more than 21,845 triangles", registered->name, surfShaders[i] );

			/* one hunk block holds the texcoords, normals, vertices and indices */
			vertexCount = record->vertexCount;
			texCoordBytes = 8 * vertexCount;
			normalBytes = 12 * vertexCount;
			vertexBytes = 12 * vertexCount;
			indexBytes = 2 * record->indexCount;
			block = (int)ri.Hunk_Alloc( texCoordBytes + normalBytes + vertexBytes + indexBytes );
			record->texCoords = (float (*)[2])block;
			record->normals   = (vec3_t *)(block + texCoordBytes);
			record->vertices  = (vec3_t *)(block + texCoordBytes + normalBytes);
			record->indices   = (unsigned short *)(block + texCoordBytes + normalBytes + vertexBytes);
			groupIndexCount[i] = 0;   /* reset to a write cursor for pass 2 */
			groupVertCount[i] = 0;
		}

		/* pass 2: copy and re-base each source surface's verts/indices into its group */
		for ( i = 0; i < surfaceCount; ++i ) {
			const char   *boneMatrix;
			XSurface     *surf;
			smSurface_t  *record;
			int           vertBase;
			int           indexBase;
			int           k;

			/* the child's first bone matrix */
			boneMatrix = (const char *)( ( dobj->matOffset[surfRefs[i].modelIndex] << 6 ) + (int)dobj->skel + 48 );
			surf = DObjGetSurface( surfRefs[i].modelIndex, dobj, surfRefs[i].subMatIndex, &lodIndex );
			record = &surfList->surfaces[surfGroup[i]];
			indexBase = groupIndexCount[surfGroup[i]];
			vertBase = groupVertCount[surfGroup[i]];
			indexCount = 3 * XSurfaceGetNumTris( surf );
			vertexCount = XSurfaceGetNumVerts( surf );
			XSurfaceGetTris( (unsigned int)&record->indices[indexBase], (int)surf, 0 );
			XSurfaceGetVerts( surf, boneMatrix, record->vertices[vertBase],
			                  record->texCoords[vertBase], record->normals[vertBase] );
			if ( vertBase ) { /* re-base this surface's indices onto the merged vertex range */
				for ( k = 0; k < indexCount; ++k )
					record->indices[indexBase + k] += vertBase;
			}
			if ( (surfShaders[i]->flags & 0x1000) != 0 )   /* remapped shader: fix tex coords */
				R_RemapTextureCoordinatesForSheet( surfShaders[i], &record->texCoords[vertBase], vertexCount );
			groupIndexCount[surfGroup[i]] += indexCount;
			groupVertCount[surfGroup[i]] += vertexCount;
		}

		/* upload each merged surface into a GPU vertex buffer (else keep it in system memory) */
		for ( i = 0; i < groupCount; ++i ) {
			smSurface_t *record = &surfList->surfaces[i];

			if ( glConfig.ARBVertexBufferObject ) {
				if ( !R_OptimizeSModelSurfARB( record ) )
					R_OptimizeSModelSurfGeneric( record );
			} else if ( glConfig.NVVertexArrayRange ) {
				R_OptimizeSModelSurfNV( record );
			} else if ( glConfig.ATIVertexArrayObject ) {
				if ( !R_OptimizeSModelSurfATI( record ) )
					R_OptimizeSModelSurfGeneric( record );
			} else {
				R_OptimizeSModelSurfGeneric( record );
			}
		}

		registered->lodSurfs[currentLod] = surfList;
	}
}

/*
=========================
R_NeedsBoundsAdjustment

True if any of the model's surfaces is an autosprite, which needs its bounds grown
to a sphere.
=========================
*/
int R_NeedsBoundsAdjustment( const renderer_static_model_t *model ) {
	int                      i;

	if ( model->e.staticModel ) {
		for ( i = 0; i < model->e.staticModel->lodSurfs[0]->surfaceCount; ++i ) {
			if ( (model->e.staticModel->lodSurfs[0]->surfaces[i].shader->needsFlags & 0x20000000) != 0 )
				return 1;
		}
		return 0;
	}

	{
		DObj *dobj = model->e.dobj;
		if ( dobj ) {
			int  lodIndex;
			int  partBits[4];
			int  surfaceCount;
			DSurface *surfRefs;

			lodIndex = 0;
			surfaceCount = DObjGetNumSurfaces( dobj, &lodIndex );
			surfRefs = (DSurface *)alloca( 4 * surfaceCount );
			DObjGetSurfaces( partBits, dobj, surfRefs, &lodIndex );
			for ( i = 0; i < surfaceCount; ++i ) {
				int             modelIndex   = surfRefs[i].modelIndex;
				int             surfaceIndex = surfRefs[i].subMatIndex;
				XModelLodInfo  *lod = &model->e.dobj->models[modelIndex]->info->lodInfo[(&lodIndex)[modelIndex]];
				unsigned short  nameIndex = lod->surfNames[surfaceIndex];
				const char     *skinName = nameIndex ? (const char *)(mt_buffer + 8 * nameIndex + 4) : "DEFAULT";
				shader_t       *shader = R_FindShader( va( "skins/%s", skinName ), -1, 1, 7 );

				if ( (shader->needsFlags & 0x20000000) != 0 )
					return 1;
			}
		}
		return 0;
	}
}

/*
=============================
R_AdjustBoundsForAutosprite

Grow the bounds of a model with autosprites to a cube around its bounding sphere.
=============================
*/
void R_AdjustBoundsForAutosprite( const renderer_static_model_t *model, float *mins, float *maxs ) {
	int result = R_NeedsBoundsAdjustment( model );

	if ( result ) {
		vec3_t center;
		float dx, dy, dz, radius;

		VectorAdd( mins, maxs, center );
		VectorScale( center, 0.5f, center );
		dx = maxs[0] - mins[0];
		dy = maxs[1] - mins[1];
		dz = maxs[2] - mins[2];
		radius = (float)(sqrt( dx * dx + dy * dy + dz * dz )) * 0.55f + 2.0f;

		mins[0] = center[0] - radius;
		mins[1] = center[1] - radius;
		mins[2] = center[2] - radius;
		maxs[0] = center[0] + radius;
		maxs[1] = radius + center[1];
		maxs[2] = radius + center[2];
	}
}

/*
=======================
R_RegisterStaticModel

Find or make the registered model for a name.  Returns NULL if it has no surfaces
of its own.
=======================
*/
smRegisteredModel_t *R_RegisterStaticModel( const char *name, DObj *dobj ) {
	smRegisteredModel_t *registered;
	int                  i;

	for ( i = 0; i < tr.registeredStaticModelCount; ++i ) {
		registered = tr.registeredStaticModels[i];
		if ( !Q_stricmp( registered->name, name ) )
			return registered->model ? registered : NULL;
	}
	if ( tr.registeredStaticModelCount == 2048 ) {
		ri.Printf( PRINT_WARNING, "R_RegisterStaticModel failed for '%s' -- more than %i unique static models\n", name, 2048 );
		return 0;
	}

	if ( !tr.modelsFinishedLoading )
		tr.delayedImageGroup = ++tr.delayedImageGroupSequence;
	else if ( r_errorOnConflicts->integer && !tr.ignorePrecacheErrorCount )
		ri.Error( ERR_DROP, "\x15" "model '%s' not precached\n", name );
	registered = R_SetupDObjToStaticModel( dobj, name );
	tr.delayedImageGroup = 0;
	tr.delayedImageGroupTriCount = 0;
	tr.registeredStaticModels[tr.registeredStaticModelCount] = registered;
	tr.registeredStaticModelCount++;
	return registered->model ? registered : NULL;
}

/*
=====================
R_CreateStaticModel

Queue a static model for R_FinishLoadingStaticModels to place.
=====================
*/
void R_CreateStaticModel( world_t *unused, char *name, float *origin, float *angles, float *scale, float *color ) {
	worldStaticModel_t *model;
	short               modelHandle;
	DObjModel                 dobjModel;
	XModel             *xmodel;
	DObj                dobj;
	int                 partBits[4];
	void               *evalStorage;
	float              *org;
#pragma inline_depth(0)

	if ( _strnicmp( name, "xmodel", 6 ) || ( name[6] != '/' && name[6] != '\\' ) ) {
		Com_Printf( "Model '%s' is not an xmodel\n", name );
		return;
	}

	if ( strlen( name ) >= 0x39 ) {
		Com_Printf( "Model '%s' has a name longer than %i characters\n", name, 57 );
		return;
	}

	R_SyncRenderThread();
	model = (worldStaticModel_t *)ri.Malloc( 160 );
	strcpy( model->name, name + 7 );

	modelHandle = RE_RegisterModel( name, 7 );
	dobjModel.negativeModelIndex = modelHandle;
	dobjModel.model = tr.models[modelHandle]->xmodel;
	dobjModel.tagName = 0;
#ifndef SINGLEPLAYER
	dobjModel.ignoreCollision = 0;
#endif
	DObjCreate( &dobjModel, 1, 0, &dobj, 0 );
	evalStorage = alloca( 96 * dobj.numBones + 64 );
	DObjCreateSkel( (void *)(((unsigned int)evalStorage + 15) & ~15), &dobj );
	Com_Memset( partBits, 255, sizeof( partBits ) );
	DObjCalcAnim( &dobj, partBits );
	DObjCalcSkel( partBits, &dobj );

	org = model->origin;
	VectorCopy( origin, org );
	AnglesToAxis( angles, model->axis );
	model->axisScale = 0.0f;
	if ( scale[0] != 1.0f || scale[1] != 1.0f || scale[2] != 1.0f ) {
		model->axis[0][0] = ( ( scale[0] * model->axis[0][0] ) );
		model->axis[0][1] = scale[0] * model->axis[0][1];
		model->axis[0][2] = ( ( scale[0] * model->axis[0][2] ) );
		VectorScale( model->axis[1], scale[1], model->axis[1] );
		model->axis[2][0] = model->axis[2][0] * scale[2];
		model->axis[2][1] = model->axis[2][1] * scale[2];
		model->axis[2][2] = model->axis[2][2] * scale[2];
		model->axisScale = VectorMax( scale );
	}
	R_GetXModelBounds( model->axis, &dobj, model->boundsMin, model->boundsMax );
	model->boundsMin[0] = model->origin[0] + model->boundsMin[0];
	model->boundsMin[1] = ( ( model->origin[1] + model->boundsMin[1] ) );
	model->boundsMin[2] = model->boundsMin[2] + model->origin[2];
	VectorAdd( model->boundsMax, model->origin, model->boundsMax );
	VectorCopy( color, model->color );

	xmodel = dobjModel.model;
	model->registered = 0;
	if ( (void *)xmodel->info != (void *)( g_default + 0x44 ) )
		model->registered = R_RegisterStaticModel( model->name, &dobj );
	model->next = interimModels;
	interimModels = model;
}

/*
=========================
R_AddStaticModelToWorld

Place a queued static model: link it into the cells it touches and find the
static lights that reach it.
=========================
*/
#pragma optimize( "p", on )
void R_AddStaticModelToWorld( worldStaticModel_t *source ) {
	smRegisteredModel_t *registered = source->registered;
	renderer_static_model_t      *model;
	DObj                *dobj;
	int                  reType;
	int                  surfaceSlots;
	float                c;
#pragma inline_depth()

	if ( registered ) {
		int lod;
		reType = 2;
		dobj = 0;
		surfaceSlots = 0;
		for ( lod = 0; lod < registered->lodCount; ++lod )
			surfaceSlots += registered->lodSurfs[lod]->surfaceCount;
	} else {
		/* no shared template: build a DObj so the surfaces can be enumerated later */
		short  modelHandle;
#ifdef SINGLEPLAYER
		int    dobjModel[3];   /* a DObjModel */
#else
		DObjModel  dobjModel;
#endif
		int    partBits[4];
		void  *evalStorage;
		int    skelSize;
		DObj  *obj;

		reType = 1;
#ifdef SINGLEPLAYER
		obj = (DObj *)ri.Hunk_Alloc( 88 );
		modelHandle = RE_RegisterModel( va( "xmodel/%s", source->name ), 7 );
		((DObjModel *)dobjModel)->negativeModelIndex = modelHandle;
		dobjModel[0] = (int)tr.models[modelHandle]->xmodel;
		dobjModel[1] = 0;
		DObjCreate( (DObjModel *)dobjModel, 1, 0, obj, 0 );
#else
		obj = (DObj *)ri.Hunk_Alloc( sizeof( DObj ) );
		modelHandle = RE_RegisterModel( va( "xmodel/%s", source->name ), 7 );
		dobjModel.negativeModelIndex = modelHandle;
		dobjModel.model = tr.models[modelHandle]->xmodel;
		dobjModel.tagName = 0;
		dobjModel.ignoreCollision = 0;
		DObjCreate( &dobjModel, 1, 0, obj, 0 );
#endif
		dobj = obj;
		skelSize = 96 * obj->numBones + 48;
		evalStorage = (void *)ri.Hunk_Alloc( skelSize );
		DObjCreateSkel( evalStorage, obj );
		Com_Memset( partBits, 255, sizeof( partBits ) );
		DObjCalcAnim( obj, partBits );
		DObjCalcSkel( partBits, obj );
		surfaceSlots = 0;
	}

	model = (renderer_static_model_t *)ri.Hunk_Alloc( surfaceSlots * sizeof( model->surfaceLightingCache[0] ) + sizeof( *model ) - sizeof( model->surfaceLightingCache ) );
	memset( &model->e, 0, sizeof( model->e ) );
	model->e.reType = reType;
	model->e.dobj = dobj;
	model->e.renderfx = RF_LIGHTING_ORIGIN;
	model->e.staticModel = source->registered;
	model->e.origin[0] = source->origin[0];
	model->e.origin[1] = source->origin[1];
	model->e.origin[2] = source->origin[2];
	model->e.axis[0][0] = source->axis[0][0];
	model->e.axis[0][1] = source->axis[0][1];
	model->e.axis[0][2] = source->axis[0][2];
	model->e.axis[1][0] = source->axis[1][0];
	model->e.axis[1][1] = source->axis[1][1];
	model->e.axis[1][2] = source->axis[1][2];
	model->e.axis[2][0] = source->axis[2][0];
	model->e.axis[2][1] = source->axis[2][1];
	model->e.axis[2][2] = source->axis[2][2];
	model->e.nonNormalizedAxes = source->axisScale;

	R_AdjustBoundsForAutosprite( model, source->boundsMin, source->boundsMax );
	model->e.lightingOrigin[0] = source->boundsMin[0] + source->boundsMax[0];
	model->e.lightingOrigin[1] = source->boundsMax[1] + source->boundsMin[1];
	model->e.lightingOrigin[2] = source->boundsMin[2] + source->boundsMax[2];
	model->e.lightingOrigin[0] = model->e.lightingOrigin[0] * 0.5f;
	model->e.lightingOrigin[1] = model->e.lightingOrigin[1] * 0.5f;
	model->e.lightingOrigin[2] = model->e.lightingOrigin[2] * 0.5f;

	model->e.shaderRGBA[0] = (byte)(int)( 255.0f < ( 0.0f > (tr.identityLight * source->color[0] * 255.0f) ? 0.0f : (tr.identityLight * source->color[0] * 255.0f) ) ? 255.0f : ( 0.0f > (tr.identityLight * source->color[0] * 255.0f) ? 0.0f : (tr.identityLight * source->color[0] * 255.0f) ) );
	model->e.shaderRGBA[1] = (byte)(int)( 255.0f < ( 0.0f > (tr.identityLight * source->color[1] * 255.0f) ? 0.0f : (tr.identityLight * source->color[1] * 255.0f) ) ? 255.0f : ( 0.0f > (tr.identityLight * source->color[1] * 255.0f) ? 0.0f : (tr.identityLight * source->color[1] * 255.0f) ) );
	model->e.shaderRGBA[2] = (byte)(int)( 255.0f < ( 0.0f > (tr.identityLight * source->color[2] * 255.0f) ? 0.0f : (tr.identityLight * source->color[2] * 255.0f) ) ? 255.0f : ( 0.0f > (tr.identityLight * source->color[2] * 255.0f) ? 0.0f : (tr.identityLight * source->color[2] * 255.0f) ) );
	model->e.shaderRGBA[3] = 255;

	model->bounds[0][0] = source->boundsMin[0];
	model->bounds[0][1] = source->boundsMin[1];
	model->bounds[0][2] = source->boundsMin[2];
	model->bounds[1][0] = source->boundsMax[0];
	model->bounds[1][1] = source->boundsMax[1];
	model->bounds[1][2] = source->boundsMax[2];
	model->viewCount = 0;

	R_FilterModelIntoCells_r( tr.world, tr.world->nodes, model,
	                           model->bounds[0], model->bounds[1] );
	model->numLights = R_GetStaticLightContributions( model->e.lightingOrigin, model->lightScales,
	                                                  &model->diffuseSun, model->lights );
}
#pragma optimize( "p", off )

/*
=============================
R_FinishLoadingStaticModels

Build the surfaces of the registered models, then place the queued ones.
=============================
*/
void R_FinishLoadingStaticModels( void ) {
	int                 i;
	worldStaticModel_t *pending;

	for ( i = 0; i < tr.registeredStaticModelCount; ++i ) {
		smRegisteredModel_t *registered = tr.registeredStaticModels[i];
		if ( !registered->lodSurfs[0] ) { /* not finished yet */
			short  modelHandle;
			DObjModel    dobjModel;
			DObj   dobj;
			int    partBits[4];
			void *evalStorage;int skelSize;

			modelHandle = RE_RegisterModel( va( "xmodel/%s", registered->name ), 7 );
			dobjModel.negativeModelIndex = modelHandle;
			dobjModel.model = tr.models[modelHandle]->xmodel;
			dobjModel.tagName = 0;
#ifndef SINGLEPLAYER
			dobjModel.ignoreCollision = 0;
#endif
			DObjCreate( &dobjModel, 1, 0, &dobj, 0 );
			skelSize=96*dobj.numBones+48;evalStorage=(void *)ri.Hunk_AllocateTempMemory( skelSize );
			DObjCreateSkel( evalStorage, &dobj );
			Com_Memset( partBits, 255, sizeof( partBits ) );
			DObjCalcAnim( &dobj, partBits );
			DObjCalcSkel( partBits, &dobj );
			R_FinishDObjToStaticModel( tr.registeredStaticModels[i], &dobj );
			ri.Hunk_FreeTempMemory( evalStorage );
		}
	}

	pending = interimModels;
	while ( pending ) {
		worldStaticModel_t *next = pending->next;
		R_AddStaticModelToWorld( pending );
		ri.Free( pending );
		pending = next;
	}
	interimModels = 0;
	return;
}

/*
========================
R_ShutdownStaticModels

Free every pending (not-yet-placed) static-model placement and clear the list.
========================
*/
void R_ShutdownStaticModels( void ) {
	worldStaticModel_t *model = interimModels;

	if ( interimModels ) {
		do {
			worldStaticModel_t *next = model->next;
			ri.Free( model );
			model = next;
		} while ( model );
	}
	interimModels = 0;
}

/*
==========================
R_AddStaticModelSurfaces

Add a static model's surfaces to the draw lists, from the vertex cache if they
don't have to be lit this frame.
==========================
*/
void R_AddStaticModelSurfaces( trRefEntity_t *refEntity ) {
	trRefEntity_t       *entity = refEntity;
	smRegisteredModel_t *registered = entity->e.staticModel;
	smSurfaceList_t     *surfList;
	int                  lod;
	int                  surfaceBase;   /* surfaces in the LODs below this one */
	int                  lightingSetup;
	int                  needsLighting;
	int                  indexTotal;
	int                  i;
	float                inverseAxis[9];

	lod = XModelGetLodForDist( registered->model, R_GetLodDist( &entity->e ) );
	if ( lod < 0 )
		return;

	surfaceBase = 0;
	for ( i = 0; i < lod; ++i )
		surfaceBase += registered->lodSurfs[i]->surfaceCount;

	lightingSetup = 0;
	needsLighting = 0;
	indexTotal = 0;
	surfList = registered->lodSurfs[lod];
	for ( i = 0; i < surfList->surfaceCount; ++i ) {
		smSurface_t *surf = &surfList->surfaces[i];

		/* cache the surface's lit vertices (once), unless it needs per-frame light */
		if ( !entity->staticModelLighting->surfaceLightingCache[surfaceBase + i] && surf->cachedShader ) {
			if ( !lightingSetup ) {
				MatrixInverse( entity->e.axis[0], inverseAxis );
				R_SetupStaticModelLighting( &tr.refdef, entity );
				lightingSetup = 1;
			}
			if ( !entity->hasDynamicLights )
				entity->staticModelLighting->surfaceLightingCache[surfaceBase + i] =
					R_CacheStaticModelSurface( surf, entity->staticModelLighting, surfaceBase + i, entity, inverseAxis );
		}

		if ( entity->staticModelLighting->surfaceLightingCache[surfaceBase + i] ) {
			R_UsedCachedStaticModelSurface( entity->staticModelLighting->surfaceLightingCache[surfaceBase + i] );
			if ( (surf->shader->lightingFlags & SHADER_LIGHTING_ENTITY_MASK) != 0 ) {
				R_SetupStaticModelLighting( &tr.refdef, entity );
				if ( entity->hasDynamicLights ) {
					/* dynamic light present: draw the raw merged surface so it is re-lit */
					R_AddDrawSurf( surf->storageMode, surf->shader, (surfaceType_t *)surf, 0, 0, 0 );
				} else {
					/* static: draw straight from the vertex cache */
					R_AddDrawSurf( tr.cachedStaticModelStorageSource, surf->cachedShader,
					               (surfaceType_t *)entity->staticModelLighting->surfaceLightingCache[surfaceBase + i], 0, 0, 0 );
				}
			} else {
				R_AddDrawSurf( tr.cachedStaticModelStorageSource, surf->cachedShader,
				               (surfaceType_t *)entity->staticModelLighting->surfaceLightingCache[surfaceBase + i], 0, 0, 0 );
			}
		} else {
			/* not cached: draw the raw merged surface, and flag if it wants lighting */
			R_AddDrawSurf( surf->storageMode, surf->shader, (surfaceType_t *)surf, 0, 0, 0 );
			if ( (surf->shader->lightingFlags & SHADER_LIGHTING_ENTITY_MASK) != 0 )
				needsLighting = 1;
		}
		indexTotal += surf->indexCount;
	}

	/* r_showtricounts / r_showsurfcounts overlay above the model */
	if ( !r_showtricounts->integer || (entity->e.renderfx & RF_DEPTHHACK) != 0 ) {
		if ( r_showsurfcounts->integer && (entity->e.renderfx & RF_DEPTHHACK) == 0 )
			R_AddScaledDebugString( entity->e.origin, colorCyan,
			                        va( "%i", surfList->surfaceCount ) );
	} else {
		R_AddScaledDebugString( entity->e.origin, colorCyan,
		                        va( "%i", indexTotal / 3 ) );
	}

	if ( needsLighting )
		R_SetupStaticModelLighting( &tr.refdef, entity );
}

/*
=======================
RB_SurfaceStaticModel

Copy an un-optimized surface into tess.
=======================
*/
void RB_SurfaceStaticModel( smSurface_t *surf ) {
	int          i;

	if ( r_logFile->integer ) {
		char *msg = va( "--- RB_SurfaceStaticModel( %s ) ---\n", tess.shader->name );
		GLimp_LogComment( msg );
	}
	Com_Memcpy( &tess.xyz[tess.numVertexes * tess.vertexComponentCount], surf->vertices, surf->vertexCount * sizeof( vec3_t ) );
	Com_Memcpy( &tess.texCoords[0][2 * tess.numVertexes], surf->texCoords, 8 * surf->vertexCount );
	if ( (tess.shader->needsFlags & 0x102) != 0 ) {
		Com_Memcpy( &tess.normal[3 * tess.numVertexes], surf->normals, surf->vertexCount * sizeof( vec3_t ) );
		tess.requiresVertexBasis = 1;
	}
	for ( i = 0; i < surf->indexCount; ++i )
		tess.indexes[tess.numIndexes + i] = tess.numVertexes + surf->indices[i];
	tess.numIndexes += surf->indexCount;
	tess.numVertexes += surf->vertexCount;
}

/*
=============================
RB_SurfaceStaticModelCached

Add a cached surface's indexes to the batch.  The vertex offset is in both halves
of a dword so it adds to two 16-bit indexes at a time.
=============================
*/
void RB_SurfaceStaticModelCached( static_model_leaf_t *cached ) {
	smSurface_t  *record;
	int           result;
	unsigned int *dst;
	unsigned int *src;
	int           pairs;

	if ( r_logFile->integer ) {
		char *msg = va( "--- RB_SurfaceStaticModelCached( %s ) ---\n", tess.shader->name );
		GLimp_LogComment( msg );
	}

	if ( !tess.optimizedVertexEnd ) {
		tess.optimizedFirstVertex = cached->surf.vertexOffset;
		tess.optimizedVertexEnd = cached->surf.vertexOffset + cached->surf.source->vertexCount;
	} else {
		if ( tess.optimizedFirstVertex > cached->surf.vertexOffset )
			tess.optimizedFirstVertex = cached->surf.vertexOffset;
		if ( tess.optimizedVertexEnd < cached->surf.vertexOffset + cached->surf.source->vertexCount )
			tess.optimizedVertexEnd = cached->surf.vertexOffset + cached->surf.source->vertexCount;
	}

	record = cached->surf.source;
	pairs = record->indexCount / 6;
	result = cached->surf.vertexOffset | ( cached->surf.vertexOffset << 16 );
	src = (unsigned int *)record->indices;
	dst = (unsigned int *)((char *)&tess.optimizedIndexes + 2 * tess.renderedIndexCount);
	tess.renderedIndexCount += record->indexCount;
	do {
		*dst++ = result + *src++;
		*dst++ = result + *src++;
		*dst++ = result + *src++;
	} while ( --pairs );
	return;
}

/*
===============================
RB_SurfaceStaticModelT2V3_ARB

Draw a T2V3 (tex+position) surface from its ARB buffers.
===============================
*/
void RB_SurfaceStaticModelT2V3_ARB( smSurface_t *surf ) {
	int          i;
	int          texEnv[8];

	GLimp_LogComment( "--- RB_SurfaceStaticModelT2V3_ARB ---\n" );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_VERTEX_ARRAY );
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, (int)surf->gpuVertexBuffer );
	qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, surf->gpuIndexBuffer );
	qglVertexPointer( 3, GL_FLOAT, 20, (const GLvoid *)8 );
	texEnv[0] = 0;
	for ( i = 0; i < tess.numPasses; ++i ) {
		shaderStage_t *stage = tess.xstages[i];

		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 20 );
		stage = tess.xstages[i];
		if ( stage->rgbGen == CGEN_LIGHTING_PRECALC ) {
			if ( r_entFullbright->integer )
				qglColor3f( tr.identityLight, tr.identityLight, tr.identityLight );
			else
				qglColor4ubv( (const GLubyte *)backEnd.currentEntity->e.shaderRGBA );
		} else {
			qglColor4ubv( (const GLubyte *)stage->constantColor );
		}
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, 0 );
	}
	if ( r_showtris->integer ) {
		if ( (r_showtris->integer & 1) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_State( tr.showTrisShader->stages[0]->stateBits );
		RB_BindAnimatedImage( &tr.showTrisShader->stages[0]->bundle[0] );
		if ( r_showtris->integer >= 5 ) {
			unsigned int color;

			RB_ChooseSurfaceCountColor( surf->indexCount, (byte *)&color );
			qglColor4ubv( (const GLubyte *)&color );
		} else {
			float color = tr.identityLight * 0.25f;

			qglColor3f( color, color, tr.identityLight );
		}
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, 0 );
		qglDepthRange( 0.0, 1.0 );
	}
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
	qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, 0 );
	GLimp_LogComment( "----------\n" );
	backEnd.pc.c_indexes += surf->indexCount;
	backEnd.pc.c_vertexes += surf->vertexCount;
}

/*
=================================
RB_SurfaceStaticModelT2N3V3_ARB

Draw a T2N3V3 (tex+normal+position) surface from its ARB buffers.
=================================
*/
void RB_SurfaceStaticModelT2N3V3_ARB( smSurface_t *surf ) {
	int          i;
	int          texEnv[8];

	GLimp_LogComment( "--- RB_SurfaceStaticModelT2N3V3_ARB ---\n" );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_NORMAL_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, (int)surf->gpuVertexBuffer );
	qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, surf->gpuIndexBuffer );
	qglNormalPointer( GL_FLOAT, 32, (const GLvoid *)8 );
	qglVertexPointer( 3, GL_FLOAT, 32, (const GLvoid *)0x14 );
	texEnv[0] = 0;
	for ( i = 0; i < tess.numPasses; ++i ) {
		shaderStage_t *stage = tess.xstages[i];

		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 32 );
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, 0 );
	}
	if ( r_showtris->integer ) {
		if ( (r_showtris->integer & 1) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_State( tr.showTrisShader->stages[0]->stateBits );
		RB_BindAnimatedImage( &tr.showTrisShader->stages[0]->bundle[0] );
		if ( r_showtris->integer >= 5 ) {
			unsigned int color;

			RB_ChooseSurfaceCountColor( surf->indexCount, (byte *)&color );
			qglColor4ubv( (const GLubyte *)&color );
		} else {
			float color = tr.identityLight * 0.25f;

			qglColor3f( color, color, tr.identityLight );
		}
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, 0 );
		qglDepthRange( 0.0, 1.0 );
	}
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
	qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, 0 );
	GLimp_LogComment( "----------\n" );
	backEnd.pc.c_indexes += surf->indexCount;
	backEnd.pc.c_vertexes += surf->vertexCount;
}

/*
==========================
RB_SurfaceStaticModelATI

Draw a T2V3 or T2N3V3 surface from its ATI object buffer, where the indexes are
too if there is ATI_element_array.
==========================
*/
void RB_SurfaceStaticModelATI( smSurface_t *surf ) {
	int          stride;
	int          i;
	int          texEnv[8];


	if ( r_logFile->integer ) {
		char *msg = va( "--- RB_SurfaceStaticModelATI( %s ) ---\n", tess.shader->name );
		GLimp_LogComment( msg );
	}
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_VERTEX_ARRAY );
	if ( surf->surfaceType == SF_STATICMODEL_T2V3_ATI ) {
		stride = 20;
		texEnv[0] = surf->gpuIndexBuffer;
		qglArrayObjectATI( GL_VERTEX_ARRAY, 3, GL_FLOAT, 20, (int)surf->gpuVertexBuffer, texEnv[0] + 8 );  /* positions */
	} else {
		stride = 32;
		texEnv[0] = surf->gpuIndexBuffer;
		qglArrayObjectATI( GL_NORMAL_ARRAY, 3, GL_FLOAT, 32, (int)surf->gpuVertexBuffer, texEnv[0] + 8 );  /* normals */
		qglArrayObjectATI( GL_VERTEX_ARRAY, 3, GL_FLOAT, 32, (int)surf->gpuVertexBuffer, surf->gpuIndexBuffer + 20 ); /* positions */
	}

	if ( glConfig.ATIElementArray ) {
		qglEnableClientState( GL_ELEMENT_ARRAY_ATI );
		qglArrayObjectATI( GL_ELEMENT_ARRAY_ATI, 1, GL_UNSIGNED_SHORT, 0, (int)surf->gpuVertexBuffer, surf->gpuIndexOffset );       /* indices */
		for ( i = 0; i < tess.numPasses; ++i ) {
			shaderStage_t *stage;

			if ( surf->surfaceType == SF_STATICMODEL_T2V3_ATI ) {
				stage = tess.xstages[i];
				if ( stage->rgbGen == CGEN_LIGHTING_PRECALC ) {
					if ( r_entFullbright->integer )
						qglColor3f( tr.identityLight, tr.identityLight, tr.identityLight );
					else
						qglColor4ubv( (const GLubyte *)backEnd.currentEntity->e.shaderRGBA );
				} else {
					qglColor4ubv( (const GLubyte *)stage->constantColor );
				}
			}
			RB_SetupStageATI( tess.xstages[i], (int)surf->gpuVertexBuffer, (int)texEnv, stride );
			GL_DrawElementArrayATI( surf->indexCount, 4 );
		}
		if ( r_showtris->integer ) {
			if ( (r_showtris->integer & 1) != 0 )
				qglDepthRange( 0.0, 0.1f );
			RB_SetupStageATI( tr.showTrisShader->stages[0], (int)surf->gpuVertexBuffer, (int)texEnv, stride );
			if ( r_showtris->integer >= 5 ) {
				float color;
				RB_ChooseSurfaceCountColor( surf->indexCount, (byte *)&color );
				qglColor4ubv( (const GLubyte *)&color );
			} else {
				qglColor3f( tr.identityLight * 0.5f, tr.identityLight * 0.75f, tr.identityLight );
			}
			GL_DrawElementArrayATI( surf->indexCount, 4 );
			qglDepthRange( 0.0, 1.0 );
		}
		qglDisableClientState( GL_ELEMENT_ARRAY_ATI );
	} else {
		for ( i = 0; i < tess.numPasses; ++i ) {
			shaderStage_t *stage;

			if ( surf->surfaceType == SF_STATICMODEL_T2V3_ATI ) {
				stage = tess.xstages[i];
				if ( stage->rgbGen == CGEN_LIGHTING_PRECALC ) {
					if ( r_entFullbright->integer )
						qglColor3f( tr.identityLight, tr.identityLight, tr.identityLight );
					else
						qglColor4ubv( (const GLubyte *)backEnd.currentEntity->e.shaderRGBA );
				} else {
					qglColor4ubv( (const GLubyte *)stage->constantColor );
				}
			}
			RB_SetupStageATI( tess.xstages[i], (int)surf->gpuVertexBuffer, (int)texEnv, stride );
			GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, surf->indices );
		}
		if ( r_showtris->integer ) {
			if ( (r_showtris->integer & 1) != 0 )
				qglDepthRange( 0.0, 0.1f );
			RB_SetupStageATI( tr.showTrisShader->stages[0], (int)surf->gpuVertexBuffer, (int)texEnv, stride );
			if ( r_showtris->integer >= 5 ) {
				float color;
				RB_ChooseSurfaceCountColor( surf->indexCount, (byte *)&color );
				qglColor4ubv( (const GLubyte *)&color );
			} else {
				qglColor3f( tr.identityLight * 0.5f, tr.identityLight * 0.75f, tr.identityLight );
			}
			GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, surf->indices );
			qglDepthRange( 0.0, 1.0 );
		}
	}
	GLimp_LogComment( "----------\n" );
	backEnd.pc.c_indexes += surf->indexCount;
	backEnd.pc.c_vertexes += surf->vertexCount;
}

/*
==============================
RB_SurfaceStaticModelT2V3_NV

Draw a T2V3 surface from NV vertex memory.
==============================
*/
void RB_SurfaceStaticModelT2V3_NV( smSurface_t *surf ) {
	int            i;
	int            texEnv[8];
	shaderStage_t *stage;

	GLimp_LogComment( "--- RB_SurfaceStaticModelT2V3_NV ---\n" );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_VERTEX_ARRAY );
	qglVertexPointer( 3, GL_FLOAT, 20, (const GLvoid *)((char *)surf->gpuVertexBuffer + 8) );
	texEnv[0] = (int)surf->gpuVertexBuffer;
	for ( i = 0; i < tess.numPasses; ++i ) {
		stage = tess.xstages[i];
		if ( stage->rgbGen == CGEN_LIGHTING_PRECALC ) {
			if ( r_entFullbright->integer )
				qglColor3f( tr.identityLight, tr.identityLight, tr.identityLight );
			else
				qglColor4ubv( (const GLubyte *)backEnd.currentEntity->e.shaderRGBA );
		} else {
			qglColor4ubv( (const GLubyte *)stage->constantColor );
		}
		stage = tess.xstages[i];
		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 20 );
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, surf->indices );
	}
	if ( r_showtris->integer ) {
		if ( (r_showtris->integer & 1) != 0 )
			qglDepthRange( 0.0, 0.1f );
		stage = tr.showTrisShader->stages[0];
		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 20 );
		if ( r_showtris->integer >= 5 ) {
			unsigned int color;

			RB_ChooseSurfaceCountColor( surf->indexCount, (byte *)&color );
			qglColor4ubv( (const GLubyte *)&color );
		} else {
			qglColor3f( tr.identityLight * 0.5f, tr.identityLight * 0.75f, tr.identityLight );
		}
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, surf->indices );
		qglDepthRange( 0.0, 1.0 );
	}
	GLimp_LogComment( "----------\n" );
	backEnd.pc.c_indexes += surf->indexCount;
	backEnd.pc.c_vertexes += surf->vertexCount;
}

/*
=====================================
RB_SurfaceStaticModelT2N3V3_Generic

Draw a T2N3V3 surface from system memory.
=====================================
*/
void RB_SurfaceStaticModelT2N3V3_Generic( smSurface_t *surf ) {
	int          i;
	int          texEnv[8];

	GLimp_LogComment( "--- RB_SurfaceStaticModelT2N3V3_Generic ---\n" );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_NORMAL_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
	qglNormalPointer( GL_FLOAT, 32, (const GLvoid *)((char *)surf->gpuVertexBuffer + 8) );
	qglVertexPointer( 3, GL_FLOAT, 32, (const GLvoid *)((char *)surf->gpuVertexBuffer + 20) );
	texEnv[0] = (int)surf->gpuVertexBuffer;
	for ( i = 0; i < tess.numPasses; ++i ) {
		shaderStage_t *stage = tess.xstages[i];

		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 32 );
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, surf->indices );
	}
	if ( r_showtris->integer ) {
		if ( (r_showtris->integer & 1) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_State( tr.showTrisShader->stages[0]->stateBits );
		RB_BindAnimatedImage( &tr.showTrisShader->stages[0]->bundle[0] );
		if ( r_showtris->integer >= 5 ) {
			unsigned int color;

			RB_ChooseSurfaceCountColor( surf->indexCount, (byte *)&color );
			qglColor4ubv( (const GLubyte *)&color );
		} else {
			float color = tr.identityLight * 0.25f;

			qglColor3f( color, color, tr.identityLight );
		}
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, surf->indices );
		qglDepthRange( 0.0, 1.0 );
	}
	GLimp_LogComment( "----------\n" );
	backEnd.pc.c_indexes += surf->indexCount;
	backEnd.pc.c_vertexes += surf->vertexCount;
}

/*
===================================
RB_SurfaceStaticModelT2V3_Generic

Draw a T2V3 surface from system memory.
===================================
*/
void RB_SurfaceStaticModelT2V3_Generic( smSurface_t *surf ) {
	int            i;
	int            texEnv[8];
	shaderStage_t *stage;

	GLimp_LogComment( "--- RB_SurfaceStaticModelT2V3_Generic ---\n" );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_VERTEX_ARRAY );
	qglVertexPointer( 3, GL_FLOAT, 20, (const GLvoid *)((char *)surf->gpuVertexBuffer + 8) );
	texEnv[0] = (int)surf->gpuVertexBuffer;
	for ( i = 0; i < tess.numPasses; ++i ) {
		stage = tess.xstages[i];
		if ( stage->rgbGen == CGEN_LIGHTING_PRECALC ) {
			if ( r_entFullbright->integer )
				qglColor3f( tr.identityLight, tr.identityLight, tr.identityLight );
			else
				qglColor4ubv( (const GLubyte *)backEnd.currentEntity->e.shaderRGBA );
		} else {
			qglColor4ubv( (const GLubyte *)stage->constantColor );
		}
		stage = tess.xstages[i];
		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 20 );
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, surf->indices );
	}
	if ( r_showtris->integer ) {
		if ( (r_showtris->integer & 1) != 0 )
			qglDepthRange( 0.0, 0.1f );
		stage = tr.showTrisShader->stages[0];
		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 20 );
		if ( r_showtris->integer >= 5 ) {
			unsigned int color;

			RB_ChooseSurfaceCountColor( surf->indexCount, (byte *)&color );
			qglColor4ubv( (const GLubyte *)&color );
		} else {
			qglColor3f( tr.identityLight * 0.5f, tr.identityLight * 0.75f, tr.identityLight );
		}
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, surf->indices );
		qglDepthRange( 0.0, 1.0 );
	}
	GLimp_LogComment( "----------\n" );
	backEnd.pc.c_indexes += surf->indexCount;
	backEnd.pc.c_vertexes += surf->vertexCount;
}

/*
================================
RB_SurfaceStaticModelT2N3V3_NV

Draw a T2N3V3 surface from NV vertex memory.
================================
*/
void RB_SurfaceStaticModelT2N3V3_NV( smSurface_t *surf ) {
	int          i;
	int          texEnv[8];

	GLimp_LogComment( "--- RB_SurfaceStaticModelT2N3V3_NV ---\n" );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_NORMAL_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
	qglNormalPointer( GL_FLOAT, 32, (const GLvoid *)((char *)surf->gpuVertexBuffer + 8) );
	qglVertexPointer( 3, GL_FLOAT, 32, (const GLvoid *)((char *)surf->gpuVertexBuffer + 20) );
	texEnv[0] = (int)surf->gpuVertexBuffer;
	for ( i = 0; i < tess.numPasses; ++i ) {
		shaderStage_t *stage = tess.xstages[i];

		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 32 );
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, surf->indices );
	}
	if ( r_showtris->integer ) {
		if ( (r_showtris->integer & 1) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_State( tr.showTrisShader->stages[0]->stateBits );
		RB_BindAnimatedImage( &tr.showTrisShader->stages[0]->bundle[0] );
		if ( r_showtris->integer >= 5 ) {
			unsigned int color;

			RB_ChooseSurfaceCountColor( surf->indexCount, (byte *)&color );
			qglColor4ubv( (const GLubyte *)&color );
		} else {
			float color = tr.identityLight * 0.25f;

			qglColor3f( color, color, tr.identityLight );
		}
		GL_DrawElements( surf->indexCount, GL_TRIANGLES, GL_UNSIGNED_SHORT, surf->indices );
		qglDepthRange( 0.0, 1.0 );
	}
	GLimp_LogComment( "----------\n" );
	backEnd.pc.c_indexes += surf->indexCount;
	backEnd.pc.c_vertexes += surf->vertexCount;
}

/*
===========================
R_RefreshStaticModels_ARB

Re-upload the buffers of every surface that has them (refreshFlags 1 = vertices,
2 = indices).
===========================
*/
void R_RefreshStaticModels_ARB( char refreshFlags ) {
	int  m;

	for ( m = 0; m < tr.registeredStaticModelCount; ++m ) {
		int lod;

		for ( lod = 0; lod < tr.registeredStaticModels[m]->lodCount; ++lod ) {
			smSurfaceList_t *surfList = tr.registeredStaticModels[m]->lodSurfs[lod];
			int              s;

			for ( s = 0; s < surfList->surfaceCount; ++s ) {
				smSurface_t *record = &surfList->surfaces[s];
				int          i;
				smVertexT2V3_t   staging20[8192];
				smVertexT2N3V3_t staging32[8192];

				if ( !record->gpuVertexBuffer || !record->gpuIndexBuffer )
					continue;

				if ( (refreshFlags & 2) != 0 ) {
					qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, record->gpuIndexBuffer );
					qglBufferDataARB( GL_ELEMENT_ARRAY_BUFFER_ARB, record->indexCount * sizeof( record->indices[0] ), record->indices, GL_STATIC_DRAW_ARB );
					qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, 0 );
				}
				if ( (refreshFlags & 1) != 0 ) {
					qglBindBufferARB( GL_ARRAY_BUFFER_ARB, (int)record->gpuVertexBuffer );
					if ( record->surfaceType == SF_STATICMODEL_T2V3_ARB ) {
						for ( i = 0; i < record->vertexCount; ++i ) {
							staging20[i].texCoord[0] = record->texCoords[i][0];
							staging20[i].texCoord[1] = record->texCoords[i][1];
							staging20[i].position[0] = record->vertices[i][0];
							staging20[i].position[1] = record->vertices[i][1];
							staging20[i].position[2] = record->vertices[i][2];
						}
						qglBufferDataARB( GL_ARRAY_BUFFER_ARB, 20 * record->vertexCount, staging20, GL_STATIC_DRAW_ARB );
					} else {
						for ( i = 0; i < record->vertexCount; ++i ) {
							staging32[i].texCoord[0] = record->texCoords[i][0];
							staging32[i].texCoord[1] = record->texCoords[i][1];
							staging32[i].normal[0]   = record->normals[i][0];
							staging32[i].normal[1]   = record->normals[i][1];
							staging32[i].normal[2]   = record->normals[i][2];
							staging32[i].position[0] = record->vertices[i][0];
							staging32[i].position[1] = record->vertices[i][1];
							staging32[i].position[2] = record->vertices[i][2];
						}
						qglBufferDataARB( GL_ARRAY_BUFFER_ARB, 32 * record->vertexCount, staging32, GL_STATIC_DRAW_ARB );
					}
					qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
				}
			}
		}
	}
	return;
}

/*
======================================
R_IncrementalRefreshStaticModels_ARB

Re-upload at most one surface's buffers per call.
======================================
*/
void R_IncrementalRefreshStaticModels_ARB( char refreshFlags ) {
	int  startModel;

	if ( !tr.registeredStaticModelCount || interimModels )
		return;

	startModel = tr.staticModelRefreshModelIndex;
	while ( 1 ) {
		smSurface_t *record;
		int          i;

		++tr.staticModelRefreshSurfaceIndex;
		if ( tr.staticModelRefreshSurfaceIndex >= tr.registeredStaticModels[tr.staticModelRefreshModelIndex]->lodSurfs[tr.staticModelRefreshLodIndex]->surfaceCount ) {
			tr.staticModelRefreshSurfaceIndex = 0;
			++tr.staticModelRefreshLodIndex;
			if ( tr.staticModelRefreshLodIndex >= tr.registeredStaticModels[tr.staticModelRefreshModelIndex]->lodCount ) {
				tr.staticModelRefreshLodIndex = 0;
				++tr.staticModelRefreshModelIndex;
				if ( tr.staticModelRefreshModelIndex >= tr.registeredStaticModelCount )
					tr.staticModelRefreshModelIndex = 0;
				if ( tr.staticModelRefreshModelIndex == startModel )
					break;
			}
		}

		record = &tr.registeredStaticModels[tr.staticModelRefreshModelIndex]->lodSurfs[tr.staticModelRefreshLodIndex]->surfaces[tr.staticModelRefreshSurfaceIndex];
		if ( record->gpuVertexBuffer && record->gpuIndexBuffer ) {
			if ( (refreshFlags & 2) != 0 ) {
				qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, record->gpuIndexBuffer );
				qglBufferDataARB( GL_ELEMENT_ARRAY_BUFFER_ARB, record->indexCount * sizeof( record->indices[0] ), 0, GL_STATIC_DRAW_ARB );
				qglBufferDataARB( GL_ELEMENT_ARRAY_BUFFER_ARB, record->indexCount * sizeof( record->indices[0] ), record->indices, GL_STATIC_DRAW_ARB );
				qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, 0 );
			}
			if ( (refreshFlags & 1) != 0 ) {
				qglBindBufferARB( GL_ARRAY_BUFFER_ARB, (int)record->gpuVertexBuffer );
				if ( record->surfaceType == SF_STATICMODEL_T2V3_ARB ) {
					smVertexT2V3_t staging[0x40000 / sizeof( smVertexT2V3_t )];

					for ( i = 0; i < record->vertexCount; ++i ) {
						staging[i].texCoord[0] = record->texCoords[i][0];
						staging[i].texCoord[1] = record->texCoords[i][1];
						staging[i].position[0] = record->vertices[i][0];
						staging[i].position[1] = record->vertices[i][1];
						staging[i].position[2] = record->vertices[i][2];
					}
					qglBufferDataARB( GL_ARRAY_BUFFER_ARB, 20 * record->vertexCount, 0, GL_STATIC_DRAW_ARB );
					qglBufferDataARB( GL_ARRAY_BUFFER_ARB, 20 * record->vertexCount, staging, GL_STATIC_DRAW_ARB );
				} else {
					smVertexT2N3V3_t staging[0x40000 / sizeof( smVertexT2N3V3_t )];

					for ( i = 0; i < record->vertexCount; ++i ) {
						staging[i].texCoord[0] = record->texCoords[i][0];
						staging[i].texCoord[1] = record->texCoords[i][1];
						staging[i].normal[0]   = record->normals[i][0];
						staging[i].normal[1]   = record->normals[i][1];
						staging[i].normal[2]   = record->normals[i][2];
						staging[i].position[0] = record->vertices[i][0];
						staging[i].position[1] = record->vertices[i][1];
						staging[i].position[2] = record->vertices[i][2];
					}
					qglBufferDataARB( GL_ARRAY_BUFFER_ARB, 32 * record->vertexCount, 0, GL_STATIC_DRAW_ARB );
					qglBufferDataARB( GL_ARRAY_BUFFER_ARB, 32 * record->vertexCount, staging, GL_STATIC_DRAW_ARB );
				}
				qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
			}
			return;
		}
	}
}
