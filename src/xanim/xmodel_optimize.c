/*
 * These functions build the per-XSurface vertex/index buffers that a rigid
 * (non-skinned) surface is drawn from, using whichever GL path the driver
 * supports: ARB vertex_buffer_object, NV vertex_array_range, or ATI
 * vertex_array_object.  The vertices are interleaved: the texture coordinates
 * followed by the normal and the position.
 */

#include "../qcommon/qcommon.h"
#include "../renderer/qgl.h"
#include "../renderer/tr_local.h"


/* An interleaved vertex, as it is uploaded to GL. */
typedef struct {
	unsigned int texCoord[2];  /* from XSurface.texCoords */
	unsigned int vertex[6];    /* from XSurface.verts (normal+pos) */
} xoptVertex_t;


/* the vertices that are interleaved on the stack */
#define XOPT_SCRATCH_VERTS  8192

void XSurfaceRefresh_ARB( XSurface *surf, int refreshMask ) {
	xoptArbBuffers_t   *buffers;
	unsigned int        indexSize;
	int                 vertexSize;
	int                 vertexCount;
	const unsigned int *srcVertex;
	const unsigned int *srcTexCoord;
	int                 i;
	xoptVertex_t        vertexScratch[XOPT_SCRATCH_VERTS];

	buffers = surf->optimizedDataARB;
	if ( !buffers )
		return;

	indexSize   = (6 * surf->triCount + 31) & 0xFFFFFFE0;
	srcVertex   = (const unsigned int *)surf->verts;
	srcTexCoord = (const unsigned int *)surf->texCoords;
	vertexCount = surf->vertCount;
	vertexSize  = 32 * vertexCount;
	for ( i = 0; i < vertexCount; ++i ) {
		vertexScratch[i].texCoord[0] = srcTexCoord[0];
		vertexScratch[i].texCoord[1] = srcTexCoord[1];
		vertexScratch[i].vertex[0]   = srcVertex[0];
		vertexScratch[i].vertex[1]   = srcVertex[1];
		vertexScratch[i].vertex[2]   = srcVertex[2];
		vertexScratch[i].vertex[3]   = srcVertex[3];
		vertexScratch[i].vertex[4]   = srcVertex[4];
		vertexScratch[i].vertex[5]   = srcVertex[5];
		srcVertex   += 6;
		srcTexCoord += 2;
	}

	if ( refreshMask & 2 ) { /* refresh index buffer */
		qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, buffers->indexBuffer );
		qglBufferDataARB( GL_ELEMENT_ARRAY_BUFFER_ARB, indexSize, NULL, GL_STATIC_DRAW_ARB );
		qglBufferDataARB( GL_ELEMENT_ARRAY_BUFFER_ARB, indexSize, surf->triIndices, GL_STATIC_DRAW_ARB );
		qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, 0 );
	}
	if ( refreshMask & 1 ) { /* refresh vertex buffer */
		qglBindBufferARB( GL_ARRAY_BUFFER_ARB, buffers->vertexBuffer );
		qglBufferDataARB( GL_ARRAY_BUFFER_ARB, vertexSize, NULL, GL_STATIC_DRAW_ARB );
		qglBufferDataARB( GL_ARRAY_BUFFER_ARB, vertexSize, vertexScratch, GL_STATIC_DRAW_ARB );
		qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
	}
}

void XModelRefresh_ARB( XModelSurfsData *modelSurfs, int refreshMask ) {
	int       surfaceCount;
	XSurface **surfaces;
	int       i;

	surfaceCount = modelSurfs->surfaceCount;
	surfaces     = modelSurfs->surfaces;
	for ( i = 0; i < surfaceCount; ++i )
		XSurfaceRefresh_ARB( surfaces[i], refreshMask );
}

void R_OptimizeRigidXSurfaceARB( XSurface *surf, int ( *alloc )( int ) ) {
	unsigned int        indexSize;
	int                 vertexSize;
	const unsigned int *srcVertex;
	const unsigned int *srcTexCoord;
	int                 i;
	unsigned int        indexBuffer;
	unsigned int        vertexBuffer;
	xoptArbBuffers_t   *buffers;
	xoptVertex_t        vertexScratch[XOPT_SCRATCH_VERTS];

	if ( surf->optimizedDataARB )
		return;

	indexSize   = (6 * surf->triCount + 31) & 0xFFFFFFE0;
	srcVertex   = (const unsigned int *)surf->verts;
	srcTexCoord = (const unsigned int *)surf->texCoords;
	vertexSize  = 32 * surf->vertCount;
	for ( i = 0; i < surf->vertCount; ++i ) {
		vertexScratch[i].texCoord[0] = srcTexCoord[0];
		vertexScratch[i].texCoord[1] = srcTexCoord[1];
		vertexScratch[i].vertex[0]   = srcVertex[0];
		vertexScratch[i].vertex[1]   = srcVertex[1];
		vertexScratch[i].vertex[2]   = srcVertex[2];
		vertexScratch[i].vertex[3]   = srcVertex[3];
		vertexScratch[i].vertex[4]   = srcVertex[4];
		vertexScratch[i].vertex[5]   = srcVertex[5];
		srcVertex   += 6;
		srcTexCoord += 2;
	}

	indexBuffer = R_CreateBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB,
	                                 indexSize, surf->triIndices, GL_STATIC_DRAW_ARB );
	if ( !indexBuffer )
		return;
	vertexBuffer = R_CreateBufferARB( GL_ARRAY_BUFFER_ARB,
	                                  vertexSize, vertexScratch, GL_STATIC_DRAW_ARB );
	if ( !vertexBuffer ) {
		qglDeleteBuffersARB( 1, &indexBuffer );
		return;
	}
	buffers = (xoptArbBuffers_t *)alloc( 8 );
	buffers->indexBuffer   = indexBuffer;
	buffers->vertexBuffer  = vertexBuffer;
	surf->optimizedDataARB = buffers;
}

/*
===========================
R_OptimizeRigidXSurfaceNV
===========================
*/
void R_OptimizeRigidXSurfaceNV( XSurface *surf, int ( *alloc )( int ) ) {
	xoptNvBuffer_t     *nvBuffer;
	const unsigned int *srcVertex;
	const unsigned int *srcTexCoord;
	int                 i;

	if ( surf->optimizedDataNV )
		return;

	nvBuffer  = (xoptNvBuffer_t *)alloc( 8 );
	nvBuffer->poolType = R_AllocMemoryNV( 1, 32 * surf->vertCount, &nvBuffer->base );

	srcVertex   = (const unsigned int *)surf->verts;
	srcTexCoord = (const unsigned int *)surf->texCoords;
	for ( i = 0; i < surf->vertCount; ++i ) {
		((xoptVertex_t *)nvBuffer->base)[i].texCoord[0] = srcTexCoord[0];
		((xoptVertex_t *)nvBuffer->base)[i].texCoord[1] = srcTexCoord[1];
		((xoptVertex_t *)nvBuffer->base)[i].vertex[0]   = srcVertex[0];
		((xoptVertex_t *)nvBuffer->base)[i].vertex[1]   = srcVertex[1];
		((xoptVertex_t *)nvBuffer->base)[i].vertex[2]   = srcVertex[2];
		((xoptVertex_t *)nvBuffer->base)[i].vertex[3]   = srcVertex[3];
		((xoptVertex_t *)nvBuffer->base)[i].vertex[4]   = srcVertex[4];
		((xoptVertex_t *)nvBuffer->base)[i].vertex[5]   = srcVertex[5];
		srcVertex   += 6;
		srcTexCoord += 2;
	}
	surf->optimizedDataNV = nvBuffer;
}

/*
============================
R_OptimizeRigidXSurfaceATI
============================
*/
void R_OptimizeRigidXSurfaceATI( XSurface *surf, int ( *alloc )( int ) ) {
	unsigned int        indexSize;
	int                 vertexUploadSize;
	int                 allocSize;
	int                 poolBase;
	int                 poolSelect;   /* 1 = primary pool, 2 = secondary pool */
	xoptAtiBuffer_t    *atiBuffer;
	const unsigned int *srcVertex;
	const unsigned int *srcTexCoord;
	int                 i;
	xoptVertex_t        vertexScratch[XOPT_SCRATCH_VERTS];

	if ( surf->optimizedDataATI )
		return;

	if ( glConfig.ATIElementArray )
		indexSize = (6 * surf->triCount + 31) & 0xFFFFFFE0;
	else
		indexSize = 0;

	vertexUploadSize = 32 * surf->vertCount;
	allocSize        = (vertexUploadSize + indexSize + 31) & 0xFFFFFFE0;
	if ( tr.staticVertexMemoryPrimary.used + allocSize <= tr.staticVertexMemoryPrimary.limit ) {
		poolBase = tr.staticVertexMemoryPrimary.used;
		tr.staticVertexMemoryPrimary.used += allocSize;
		poolSelect = 1;
	} else {
		if ( tr.staticVertexMemorySecondary.used + allocSize > tr.staticVertexMemorySecondary.limit )
			return;
		poolBase = tr.staticVertexMemorySecondary.used;
		tr.staticVertexMemorySecondary.used += allocSize;
		poolSelect = 2;
	}

	atiBuffer = (xoptAtiBuffer_t *)alloc( 16 );
	atiBuffer->type = 3;
	if ( poolSelect == 1 )
		atiBuffer->arrayObject = tr.staticVertexMemoryPrimary.memory;
	else
		atiBuffer->arrayObject = tr.staticVertexMemorySecondary.memory;
	atiBuffer->indexOffset  = poolBase;
	atiBuffer->vertexOffset = poolBase + indexSize;

	srcVertex   = (const unsigned int *)surf->verts;
	srcTexCoord = (const unsigned int *)surf->texCoords;
	for ( i = 0; i < surf->vertCount; ++i ) {
		vertexScratch[i].texCoord[0] = srcTexCoord[0];
		vertexScratch[i].texCoord[1] = srcTexCoord[1];
		vertexScratch[i].vertex[0]   = srcVertex[0];
		vertexScratch[i].vertex[1]   = srcVertex[1];
		vertexScratch[i].vertex[2]   = srcVertex[2];
		vertexScratch[i].vertex[3]   = srcVertex[3];
		vertexScratch[i].vertex[4]   = srcVertex[4];
		vertexScratch[i].vertex[5]   = srcVertex[5];
		srcVertex   += 6;
		srcTexCoord += 2;
	}

	if ( indexSize )
		qglUpdateObjectBufferATI( atiBuffer->arrayObject, atiBuffer->indexOffset,
		                          indexSize, surf->triIndices, GL_PRESERVE_ATI );
	qglUpdateObjectBufferATI( atiBuffer->arrayObject, atiBuffer->vertexOffset,
	                          vertexUploadSize, vertexScratch, GL_PRESERVE_ATI );
	surf->optimizedDataATI = atiBuffer;
}

void XModelOptimize( XModelSurfsData *modelSurfs, int ( *alloc )( int ) ) {
	int        surfaceCount;
	XSurface **surfaces;
	XSurface  *surf;
	int        i;

	surfaceCount = modelSurfs->surfaceCount;
	surfaces     = modelSurfs->surfaces;
	for ( i = 0; i < surfaceCount; ++i ) {
		surf = surfaces[i];
		if ( surf->boneOffset != -1 ) { /* rigid surface only */
			if ( glConfig.ARBVertexBufferObject )
				R_OptimizeRigidXSurfaceARB( surf, alloc );
			else if ( glConfig.NVVertexArrayRange )
				R_OptimizeRigidXSurfaceNV( surf, alloc );
			else if ( glConfig.ATIVertexArrayObject )
				R_OptimizeRigidXSurfaceATI( surf, alloc );
		}
	}
}

/*
==================
XSurfaceOptimize
==================
*/
void XSurfaceOptimize( XSurface *surf, int ( *alloc )( int ) ) {
	if ( surf->boneOffset != -1 ) { /* rigid surface only */
		if ( glConfig.ARBVertexBufferObject )
			R_OptimizeRigidXSurfaceARB( surf, alloc );
		else if ( glConfig.NVVertexArrayRange )
			R_OptimizeRigidXSurfaceNV( surf, alloc );
		else if ( glConfig.ATIVertexArrayObject )
			R_OptimizeRigidXSurfaceATI( surf, alloc );
	}
}
