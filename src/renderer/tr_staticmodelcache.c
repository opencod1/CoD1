/*
 * tr_staticmodelcache.c -- static-model surface vertex cache.
 *
 * The transformed, lit vertices of static (non-animated) model surfaces are
 * cached in one block of 65536 verts so a static model draws from a prebuilt
 * vertex buffer instead of re-transforming every frame.
 *
 * The cache (r_smcCache) is a buddy allocator: 128 pages of 512 verts, each
 * page a 31-node binary tree over 16 surface slots.  A request for N verts
 * takes the smallest power-of-two block (>= 32) that fits; SMC_Allocate splits
 * larger free blocks down through the size-class free lists, and
 * SMC_FreeCachedSurface_r / SMC_ForceFreeBlock recombine them.  Whole pages are
 * threaded on an LRU list so the least-recently-used page is evicted first.
 */

#include "../qcommon/qcommon.h"
#include "tr_local.h"


static_model_cache_t r_smcCache;

#define SMC_STORAGE_BYTES   1572864   /* 65536 verts */

#define SMC_MAX_SIZE_SHIFT       9    /* 512-vertex whole-page block */
#define SMC_MIN_SIZE_SHIFT       5    /* 32-vertex smallest block */
#define SMC_SIZE_CLASS_COUNT     5    /* freelist[0..4] */
#define SMC_SURFACES_PER_PAGE   16
#define SMC_PAGE_VERTEX_COUNT  512

/* one cached vertex */
typedef struct {
	float texCoord[2];
	byte  color[4];           /* RGBA */
	float position[3];        /* world space */
} smcVertex_t;


/*
=========================
SMC_FreeCachedSurface_r

Free everything below a node of a page's tree.
=========================
*/
void SMC_FreeCachedSurface_r( static_model_cache_t *cache, static_model_tree_t *page, int nodeIndex, int depth ) {
	static_model_leaf_t *surface;

	if ( !page->nodes[nodeIndex].usedVerts ) {
		/* free block: unlink it from its size-class free list */
		surface = &page->leafs[((nodeIndex + 1) << depth) - SMC_SURFACES_PER_PAGE];
		surface->freenode.next->prev = surface->freenode.prev;
		surface->freenode.prev->next = surface->freenode.next;
		return;
	}

	page->nodes[nodeIndex].usedVerts = 0;
	if ( !page->nodes[nodeIndex].inuse ) {
		/* interior node: free both children */
		SMC_FreeCachedSurface_r( cache, page, 2 * nodeIndex + 1, depth - 1 );
		SMC_FreeCachedSurface_r( cache, page, 2 * nodeIndex + 2, depth - 1 );
		return;
	}

	/* allocated leaf: release the cached surface it holds */
	surface = &page->leafs[((nodeIndex + 1) << depth) - SMC_SURFACES_PER_PAGE];
	surface->surf.owner->surfaceLightingCache[surface->surf.surfaceIndex] = 0;
	cache->stats.allocatedVerts -= 1 << (depth + SMC_MIN_SIZE_SHIFT);
	cache->stats.usedVerts -= surface->surf.source->vertexCount;
	page->nodes[nodeIndex].inuse = 0;
}

/*
====================
SMC_ForceFreeBlock

Evict the least-recently-used page (LRU-list head) back to freelist[0],
unless it was already used this frame.  Returns 1 on eviction, 0 otherwise.
====================
*/
int SMC_ForceFreeBlock( static_model_cache_t *cache ) {
	static_model_tree_t *page = (static_model_tree_t *)cache->usedlist.prev;

	if ( page->frameCount == tr.frameCount )
		return 0;

	SMC_FreeCachedSurface_r( cache, page, 0, SMC_SIZE_CLASS_COUNT - 1 );

	/* unlink the page from the LRU list */
	page->usedlist.next->prev = page->usedlist.prev;
	page->usedlist.prev->next = page->usedlist.next;

	/* return the whole-page block to freelist[0] */
	page->leafs[0].freenode.prev = &cache->freelist[0];
	page->leafs[0].freenode.next = cache->freelist[0].next;
	page->leafs[0].freenode.prev->next = &page->leafs[0].freenode;
	page->leafs[0].freenode.next->prev = &page->leafs[0].freenode;
	return 1;
}

/*
========================
SMC_GetFreeBlockOfSize

Make sure freelist[listIndex] has a block, by splitting a larger one or freeing a
page.  Returns 0 if there is none.
========================
*/
int SMC_GetFreeBlockOfSize( static_model_cache_t *cache, int listIndex ) {
	static_model_leaf_t *block;
	static_model_leaf_t *buddy;
	static_model_tree_t    *page;

	if ( listIndex == 0 )
		return SMC_ForceFreeBlock( cache );

	if ( cache->freelist[listIndex - 1].next == &cache->freelist[listIndex - 1]
		&& !SMC_GetFreeBlockOfSize( cache, listIndex - 1 ) )
		return 0;

	/* take the parent block and unlink it */
	block = (static_model_leaf_t *)cache->freelist[listIndex - 1].next;
	block->freenode.next->prev = block->freenode.prev;
	block->freenode.prev->next = block->freenode.next;

	page = &cache->trees[((char *)block - (char *)cache) / (int)sizeof( static_model_tree_t )];
	if ( listIndex == 1 ) {
		/* first split of a whole page: put the page on the LRU list */
		page->usedlist.prev = &cache->usedlist;
		page->usedlist.next = cache->usedlist.next;
		page->usedlist.prev->next = &page->usedlist;
		page->usedlist.next->prev = &page->usedlist;
	}

	/* push both halves of the split onto freelist[listIndex] */
	block->freenode.prev = &cache->freelist[listIndex];
	block->freenode.next = cache->freelist[listIndex].next;
	block->freenode.prev->next = &block->freenode;
	block->freenode.next->prev = &block->freenode;

	buddy = &page->leafs[(block - page->leafs) + (1 << ((SMC_SIZE_CLASS_COUNT - 1) - listIndex))];
	buddy->freenode.prev = &cache->freelist[listIndex];
	buddy->freenode.next = cache->freelist[listIndex].next;
	buddy->freenode.prev->next = &buddy->freenode;
	buddy->freenode.next->prev = &buddy->freenode;
	return 1;
}

/*
=================
SMC_Allocate

Allocate a block for 1 << sizeShift verts, evicting a page if it has to.  Returns
NULL if there is no room.
=================
*/
static_model_leaf_t *SMC_Allocate( static_model_cache_t *cache, int sizeShift ) {
	int           listIndex = SMC_MAX_SIZE_SHIFT - sizeShift;
	static_model_leaf_t *surface;
	static_model_tree_t    *page;
	int           pageIndex;
	int           surfaceIndex;
	int           nodeIndex;

	if ( cache->freelist[listIndex].next == &cache->freelist[listIndex]
		&& !SMC_GetFreeBlockOfSize( cache, listIndex ) )
		return 0;

	/* take the free block and unlink it */
	surface = (static_model_leaf_t *)cache->freelist[listIndex].next;
	surface->freenode.next->prev = surface->freenode.prev;
	surface->freenode.prev->next = surface->freenode.next;

	pageIndex = ((char *)surface - (char *)cache) / (int)sizeof( static_model_tree_t );
	page = &cache->trees[pageIndex];
	if ( listIndex == 0 ) {
		/* whole page allocated in one block: put it on the LRU list */
		page->usedlist.prev = &cache->usedlist;
		page->usedlist.next = cache->usedlist.next;
		page->usedlist.prev->next = &page->usedlist;
		page->usedlist.next->prev = &page->usedlist;
	}

	surfaceIndex = surface - page->leafs;
	nodeIndex = ((surfaceIndex + SMC_SURFACES_PER_PAGE) >> ((SMC_SIZE_CLASS_COUNT - 1) - listIndex)) - 1;
	page->nodes[nodeIndex].inuse = 1;
	for ( ; nodeIndex >= 0; nodeIndex = (nodeIndex - 1) >> 1 )
		page->nodes[nodeIndex].usedVerts += 1 << sizeShift;

	/* block vertex offset within the whole cache = pageIndex*512 + surfaceIndex*32 */
	page->leafs[surfaceIndex].surf.vertexOffset = 32 * (surfaceIndex + SMC_SURFACES_PER_PAGE * pageIndex);
	return &page->leafs[surfaceIndex];
}

#define SMC_CLAMP_LO( x )   ( ( x ) < 0 ? 0 : ( x ) )
#define SMC_CLAMP_HI( x )   ( ( x ) > 255 ? 255 : ( x ) )
#define SMC_CLAMP_BYTE( f ) SMC_CLAMP_HI( SMC_CLAMP_LO( FastRound( f ) ) )

/*
===========================
R_EvaluateLightingAtPoint

Add up the ambient light and the entity's lights at a point.
===========================
*/
void R_EvaluateLightingAtPoint( trRefEntity_t *entity, float *point, float *normal, byte *color ) {
	const dlight_t *light;
	float  accum[4];
	float  diffuseFactor;
	float scale;
	float  dist;
	float  spotDot;
	vec3_t dir;
	int    i;
	int    e;

	if ( !tr.world->lightIndexCount ) {
		color[0] = tr.identityLightByte;
		color[1] = tr.identityLightByte;
		color[2] = tr.identityLightByte;
		color[3] = 255;
		return;
	}

	accum[0] = tr.world->diffuseSunColor[0] * entity->diffuseSun + tr.world->entityAmbientBase[0];
	accum[1] = tr.world->diffuseSunColor[1] * entity->diffuseSun + tr.world->entityAmbientBase[1];
	accum[2] = tr.world->diffuseSunColor[2] * entity->diffuseSun + tr.world->entityAmbientBase[2];
	accum[3] = tr.world->diffuseSunColor[3] * entity->diffuseSun + tr.world->entityAmbientBase[3];

	for ( i = 0; i < entity->lightCount; ++i ) {
		light = entity->lights[i].light;
		scale = entity->lights[i].scale;

		if ( light->position[3] == 0.0f ) {
			/* directional light: dot(normal, direction) */
			diffuseFactor = light->position[2] * normal[2]
			              + light->position[0] * normal[0]
			              + light->position[1] * normal[1];
			if ( diffuseFactor < 0.0f )
				diffuseFactor = 0.0f;
		} else {
			/* point light: direction, distance attenuation, optional spot cone */
			dir[0] = light->position[0] - point[0];
			dir[1] = light->position[1] - point[1];
			dir[2] = light->position[2] - point[2];
			dist = VectorNormalize( dir );

			diffuseFactor = dir[2] * normal[2] + dir[1] * normal[1] + dir[0] * normal[0];
			if ( diffuseFactor < 0.0f )
				diffuseFactor = 0.0f;

			scale = scale / ((float)dist * ((float)dist * light->quadraticAttenuation + light->linearAttenuation)
			                 + light->constantAttenuation);

			if ( light->spotCutoff != 180.0f ) {
				spotDot = dir[2] * light->spotDirection[2]
				        + dir[1] * light->spotDirection[1]
				        + dir[0] * light->spotDirection[0];
				if ( spotDot <= tr.sinTable[FastRound( (light->spotCutoff + 90.0f) * ( FUNCTABLE_SIZE / 360.0f ) ) & 0x3FF] ) {
					scale = 0.0f;
				} else {
					scale = (float)scale;
					for ( e = 0; (float)e < light->spotExponent; ++e )
						scale *= spotDot;
				}
			}
		}

		accum[0] += ((float)diffuseFactor * light->diffuse[0] + light->ambient[0]) * scale;
		accum[1] += ((float)diffuseFactor * light->diffuse[1] + light->ambient[1]) * scale;
		accum[2] += ((float)diffuseFactor * light->diffuse[2] + light->ambient[2]) * scale;
		accum[3] += ((float)diffuseFactor * light->diffuse[3] + light->ambient[3]) * scale;
	}

	/* scale each channel to [0,255] */
	color[0] = SMC_CLAMP_BYTE( accum[0] * 255.0f );
	color[1] = SMC_CLAMP_BYTE( accum[1] * 255.0f );
	color[2] = SMC_CLAMP_BYTE( accum[2] * 255.0f );
	color[3] = SMC_CLAMP_BYTE( accum[3] * 255.0f );
}

/*
===========================
R_CacheStaticModelSurface

Transform and light a surface's vertices into a cache block.  Returns NULL if the
cache is off or the surface doesn't fit.
===========================
*/
static_model_leaf_t *R_CacheStaticModelSurface( smSurface_t *source, renderer_static_model_t *owner,
                                                int surfaceIndex, trRefEntity_t *entity, float *inverseAxis ) {
	static_model_leaf_t *cached;
	smcVertex_t  *verts;
	int           sizeShift;
	int           i;
	int           j;
	int           rgba;
	byte          alpha;
	vec3_t        transformedNormal;

	if ( !r_smc_enable->integer )
		return 0;
	if ( source->vertexCount > SMC_PAGE_VERTEX_COUNT )
		return 0;

	/* smallest size class ( >= 32 verts ) that holds the surface */
	for ( sizeShift = SMC_MIN_SIZE_SHIFT; source->vertexCount > 1 << sizeShift; ++sizeShift )
		;

	cached = SMC_Allocate( &r_smcCache, sizeShift );
	if ( !cached )
		return 0;

	r_smcCache.stats.allocatedVerts += 1 << sizeShift;
	r_smcCache.stats.usedVerts      += source->vertexCount;

	cached->surf.surfaceType  = tr.cachedStaticModelSurfaceType;
	cached->surf.owner        = owner;
	cached->surf.source       = source;
	cached->surf.surfaceIndex = surfaceIndex;

	verts = (smcVertex_t *)ri.Hunk_AllocateTempMemory( source->vertexCount * sizeof( *verts ) );

	/* transform positions into world space; copy texture coordinates */
	for ( i = 0; i < source->vertexCount; ++i ) {
		verts[i].texCoord[0] = source->texCoords[i][0];
		verts[i].texCoord[1] = source->texCoords[i][1];
		verts[i].position[0] = source->vertices[i][2] * owner->e.axis[2][0]
		                     + source->vertices[i][1] * owner->e.axis[1][0]
		                     + source->vertices[i][0] * owner->e.axis[0][0]
		                     + owner->e.origin[0];
		verts[i].position[1] = source->vertices[i][2] * owner->e.axis[2][1]
		                     + source->vertices[i][1] * owner->e.axis[1][1]
		                     + source->vertices[i][0] * owner->e.axis[0][1]
		                     + owner->e.origin[1];
		verts[i].position[2] = source->vertices[i][2] * owner->e.axis[2][2]
		                     + source->vertices[i][1] * owner->e.axis[1][2]
		                     + source->vertices[i][0] * owner->e.axis[0][2]
		                     + owner->e.origin[2];
	}

	/* color the verts per the first stage's rgbGen */
	switch ( source->cachedShader->stages[0]->rgbGen ) {
		case CGEN_LIGHTING_DIFFUSE:
			for ( i = 0; i < source->vertexCount; ++i ) {
				transformedNormal[0] = source->normals[i][1] * inverseAxis[1] + source->normals[i][0] * inverseAxis[0]
				                     + inverseAxis[2] * source->normals[i][2];
				transformedNormal[1] = ( inverseAxis[5] * source->normals[i][2] + source->normals[i][0] * inverseAxis[3]
				                       + source->normals[i][1] * inverseAxis[4] );
				transformedNormal[2] = (source->normals[i][0] * inverseAxis[6] + inverseAxis[8] * source->normals[i][2])
				                     + source->normals[i][1] * inverseAxis[7];
				VectorNormalize( transformedNormal );
				R_EvaluateLightingAtPoint( entity, verts[i].position, transformedNormal, verts[i].color );
			}
			break;
		case CGEN_IDENTITY:
			for ( j = 0; j < source->vertexCount; ++j )
				*(int *)verts[j].color = -1;
			break;
		case CGEN_IDENTITY_LIGHTING:
			rgba = 16843009 * tr.identityLightByte;   /* byte replicated */
			for ( j = 0; j < source->vertexCount; ++j )
				*(int *)verts[j].color = rgba;
			break;
		case CGEN_CONST:
			rgba = *(int *)source->cachedShader->stages[0]->constantColor;
			for ( j = 0; j < source->vertexCount; ++j )
				*(int *)verts[j].color = rgba;
			break;
		case CGEN_LIGHTING_PRECALC:
			rgba = *(int *)entity->e.shaderRGBA;
			for ( j = 0; j < source->vertexCount; ++j )
				*(int *)verts[j].color = rgba;
			break;
		default:
			break;
	}

	/* alpha channel: constant alpha, or forced opaque */
	if ( source->cachedShader->stages[0]->alphaGen != AGEN_IDENTITY ) {
		if ( source->cachedShader->stages[0]->alphaGen == AGEN_CONST
			&& source->cachedShader->stages[0]->rgbGen != CGEN_CONST ) {
			alpha = source->cachedShader->stages[0]->constantColor[3];
			for ( j = 0; j < source->vertexCount; ++j )
				verts[j].color[3] = alpha;
		}
	} else if ( source->cachedShader->stages[0]->rgbGen != CGEN_IDENTITY ) {
		for ( j = 0; j < source->vertexCount; ++j )
			verts[j].color[3] = 255;
	}

	/* upload the block to the backend-appropriate storage */
	switch ( tr.cachedStaticModelSurfaceType ) {
		case SF_STATICMODEL_CACHED_GENERIC:
			memcpy( (smcVertex_t *)tr.cachedStaticModelStorage + cached->surf.vertexOffset,
			        verts, source->vertexCount * sizeof( *verts ) );
			break;
		case SF_STATICMODEL_CACHED_ARB:
			qglBindBufferARB( GL_ARRAY_BUFFER_ARB, tr.cachedStaticModelStorage );
			qglBufferSubDataARB( GL_ARRAY_BUFFER_ARB, cached->surf.vertexOffset * sizeof( *verts ),
			                     source->vertexCount * sizeof( *verts ), verts );
			qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
			break;
		case SF_STATICMODEL_CACHED_ATI:
			qglUpdateObjectBufferATI( tr.cachedStaticModelStorage,
			                          tr.cachedStaticModelStorageOffset + cached->surf.vertexOffset * sizeof( *verts ),
			                          source->vertexCount * sizeof( *verts ), verts, GL_PRESERVE_ATI );
			break;
		case SF_STATICMODEL_CACHED_NV:
			memcpy( (smcVertex_t *)tr.cachedStaticModelStorage + cached->surf.vertexOffset,
			        verts, source->vertexCount * sizeof( *verts ) );
			break;
		default:
			break;
	}

	ri.Hunk_FreeTempMemory( verts );
	return cached;
}

/*
================================
R_UsedCachedStaticModelSurface

Mark the surface's page as used this frame and move it to the tail of the LRU
list.
================================
*/
void R_UsedCachedStaticModelSurface( static_model_leaf_t *surface ) {
	static_model_tree_t *page = &r_smcCache.trees[((char *)surface - (char *)&r_smcCache) / (int)sizeof( static_model_tree_t )];

	page->frameCount = tr.frameCount;

	/* unlink from the LRU list */
	page->usedlist.next->prev = page->usedlist.prev;
	page->usedlist.prev->next = page->usedlist.next;

	/* re-append at the tail (most recently used) */
	page->usedlist.prev = &r_smcCache.usedlist;
	page->usedlist.next = r_smcCache.usedlist.next;
	r_smcCache.usedlist.next = &page->usedlist;
	page->usedlist.next->prev = &page->usedlist;
}

/*
================================
R_AllocStaticModelCacheGeneric

Back the cache with a plain hunk block (system-memory upload path).
================================
*/
void R_AllocStaticModelCacheGeneric( void ) {
	int result;

	result = (int)ri.Hunk_Alloc( SMC_STORAGE_BYTES );
	tr.cachedStaticModelStorage = result;
	tr.cachedStaticModelSurfaceType = SF_STATICMODEL_CACHED_GENERIC;
}

/*
============================
R_AllocStaticModelCacheARB

Back the cache with an ARB vertex buffer object, falling back to a hunk
block if the buffer cannot be created.
============================
*/
void R_AllocStaticModelCacheARB( void ) {
	int result;

	result = R_CreateBufferARB( GL_ARRAY_BUFFER_ARB, SMC_STORAGE_BYTES, 0, tr.vboUsage );
	tr.cachedStaticModelStorage = result;
	if ( !result ) {
		result = (int)ri.Hunk_Alloc( SMC_STORAGE_BYTES );
		tr.cachedStaticModelStorage = result;
		tr.cachedStaticModelSurfaceType = SF_STATICMODEL_CACHED_GENERIC;
	} else {
		tr.cachedStaticModelStorageSource = tr.vertexStorageMode;
		tr.cachedStaticModelSurfaceType = SF_STATICMODEL_CACHED_ARB;
	}
}

/*
============================
R_AllocStaticModelCacheATI

Back the cache with ATI static vertex memory (primary, else secondary),
falling back to a hunk block if neither pool has room.
============================
*/
void R_AllocStaticModelCacheATI( void ) {
	tr.cachedStaticModelStorage = 0;
	if ( tr.staticVertexMemoryPrimary.used + SMC_STORAGE_BYTES <= tr.staticVertexMemoryPrimary.limit ) {
		tr.cachedStaticModelStorageOffset = tr.staticVertexMemoryPrimary.used;
		tr.staticVertexMemoryPrimary.used += SMC_STORAGE_BYTES;
		tr.cachedStaticModelStorageSource = 3;
		tr.cachedStaticModelSurfaceType = SF_STATICMODEL_CACHED_ATI;
		tr.cachedStaticModelStorage = tr.staticVertexMemoryPrimary.memory;
	} else if ( tr.staticVertexMemorySecondary.used + SMC_STORAGE_BYTES <= tr.staticVertexMemorySecondary.limit ) {
		tr.cachedStaticModelStorageOffset = tr.staticVertexMemorySecondary.used;
		tr.staticVertexMemorySecondary.used += SMC_STORAGE_BYTES;
		tr.cachedStaticModelStorageSource = 3;
		tr.cachedStaticModelStorage = tr.staticVertexMemorySecondary.memory;
		tr.cachedStaticModelSurfaceType = SF_STATICMODEL_CACHED_ATI;
	} else {
		tr.cachedStaticModelStorageSource = 0;
		ri.Printf( PRINT_ALL, "^3Couldn't allocate memory for the static model surface cache using ATI optimizations" );
		tr.cachedStaticModelStorage = (int)ri.Hunk_Alloc( SMC_STORAGE_BYTES );
		tr.cachedStaticModelSurfaceType = SF_STATICMODEL_CACHED_GENERIC;
	}
}

/*
===========================
R_AllocStaticModelCacheNV

Back the cache with NV static vertex memory (primary, else secondary), or an
aligned hunk block.  Returns the storage-source class.
===========================
*/
int R_AllocStaticModelCacheNV( void ) {
	tr.cachedStaticModelStorage = 0;
	if ( tr.staticVertexMemoryPrimary.used + SMC_STORAGE_BYTES < tr.staticVertexMemoryPrimary.limit ) {
		tr.cachedStaticModelStorage = tr.staticVertexMemoryPrimary.used + tr.staticVertexMemoryPrimary.memory;
		tr.staticVertexMemoryPrimary.used += SMC_STORAGE_BYTES;
		tr.cachedStaticModelStorageSource = 1;
		tr.cachedStaticModelSurfaceType = SF_STATICMODEL_CACHED_NV;
		return 1;
	}

	if ( tr.staticVertexMemorySecondary.used + SMC_STORAGE_BYTES < tr.staticVertexMemorySecondary.limit ) {
		tr.cachedStaticModelStorage = tr.staticVertexMemorySecondary.used + tr.staticVertexMemorySecondary.memory;
		tr.staticVertexMemorySecondary.used += SMC_STORAGE_BYTES;
		tr.cachedStaticModelStorageSource = 2;
		tr.cachedStaticModelSurfaceType = SF_STATICMODEL_CACHED_NV;
		return 2;
	}

	tr.cachedStaticModelStorage = (int)Hunk_AllocInternal( SMC_STORAGE_BYTES );
	tr.cachedStaticModelStorageSource = 3;
	tr.cachedStaticModelSurfaceType = SF_STATICMODEL_CACHED_NV;
	return 3;
}

/*
========================
R_InitStaticModelCache

Allocate the cache's vertex storage and make every page one free block.
========================
*/
void R_InitStaticModelCache( void ) {
	static_model_tree_t *page;
	int        i;

	if ( glConfig.ARBVertexBufferObject )
		R_AllocStaticModelCacheARB();
	else if ( glConfig.NVVertexArrayRange )
		R_AllocStaticModelCacheNV();
	else if ( glConfig.ATIVertexArrayObject )
		R_AllocStaticModelCacheATI();
	else
		R_AllocStaticModelCacheGeneric();

	memset( &r_smcCache, 0, sizeof( r_smcCache ) );

	/* seed the LRU list and the five size-class free lists as empty sentinels */
	r_smcCache.usedlist.prev      = &r_smcCache.usedlist;
	r_smcCache.usedlist.next      = &r_smcCache.usedlist;
	r_smcCache.freelist[1].prev = &r_smcCache.freelist[1];
	r_smcCache.freelist[1].next = &r_smcCache.freelist[1];
	r_smcCache.freelist[2].prev = &r_smcCache.freelist[2];
	r_smcCache.freelist[2].next = &r_smcCache.freelist[2];
	r_smcCache.freelist[3].prev = &r_smcCache.freelist[3];
	r_smcCache.freelist[3].next = &r_smcCache.freelist[3];
	r_smcCache.freelist[4].prev = &r_smcCache.freelist[4];
	r_smcCache.freelist[4].next = &r_smcCache.freelist[4];
	r_smcCache.freelist[0].prev = &r_smcCache.freelist[0];
	r_smcCache.freelist[0].next = &r_smcCache.freelist[0];

	/* every page starts as one whole-page free block on freelist[0] */
	for ( i = 0, page = r_smcCache.trees; i < 128; ++i, ++page ) {
		page->leafs[0].freenode.prev = &r_smcCache.freelist[0];
		page->leafs[0].freenode.next = r_smcCache.freelist[0].next;
		page->leafs[0].freenode.prev->next = &page->leafs[0].freenode;
		page->leafs[0].freenode.next->prev = &page->leafs[0].freenode;
	}
}

/*
===========================
R_StaticModelCacheStats_f

Print the cache's allocation and utilization percentages.
===========================
*/
void R_StaticModelCacheStats_f( void ) {
	ri.Printf( PRINT_ALL, "%.2f%% of cache is currently allocated.\n",
	           (float)r_smcCache.stats.allocatedVerts * ( 100.0f / 65536.0f ) );
	if ( r_smcCache.stats.allocatedVerts )
		ri.Printf( PRINT_ALL, "%.2f%% allocated cache vertices are used.\n",
		           (float)r_smcCache.stats.usedVerts * 100.0f / r_smcCache.stats.allocatedVerts );
}

/*
===========================
R_StaticModelCacheFlush_f

Evict every page: free each LRU-list page's buddy tree and return its
whole-page block to freelist[0].
===========================
*/
void R_StaticModelCacheFlush_f( void ) {
	static_model_tree_t *page;

	while ( r_smcCache.usedlist.next != &r_smcCache.usedlist ) {
		page = (static_model_tree_t *)r_smcCache.usedlist.next;
		SMC_FreeCachedSurface_r( &r_smcCache, page, 0, SMC_SIZE_CLASS_COUNT - 1 );

		/* unlink the page from the LRU list */
		r_smcCache.usedlist.next->next->prev = r_smcCache.usedlist.next->prev;
		r_smcCache.usedlist.next->prev->next = r_smcCache.usedlist.next->next;

		/* return the whole-page block to freelist[0] */
		page->leafs[0].freenode.prev = &r_smcCache.freelist[0];
		page->leafs[0].freenode.next = r_smcCache.freelist[0].next;
		page->leafs[0].freenode.prev->next = &page->leafs[0].freenode;
		page->leafs[0].freenode.next->prev = &page->leafs[0].freenode;
	}
}
