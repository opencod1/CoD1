/*
 * tr_allocator.c -- vertex memory
 *
 * Two pools of static vertex memory, "primary" (video) and "secondary" (AGP),
 * with the hunk as the fallback, and one dynamic ARB buffer for the tessellator.
 */

#include "../qcommon/qcommon.h"
#include "tr_local.h"

extern void *( QGLAPI * qwglAllocateMemoryNV )( int size, float readFreq,
												   float writeFreq, float priority );
extern void  ( QGLAPI * qwglFreeMemoryNV )( void *pointer );


#define QALIGN32( mb )  ( ( 31 - (int)( (mb) * -1048576.0f ) ) & 0xFFFFFFE0 )

/*
==================
R_InitAllocators

Size and allocate the static vertex-memory pools and the dynamic ARB stream
buffer, then select the matching back-end stage iterator.
==================
*/
void R_InitAllocators( void ) {
	float	agpMB, backendMB, videoMB;
	int		size;

	tr.vertexStorageMode   = 3;
	tr.stageIteratorFunc = RB_StageIteratorGeneric;

	if ( !r_optimize->integer ) {
		return;
	}

	memset( &tr.staticVertexMemorySecondary, 0, sizeof( tr.staticVertexMemorySecondary ) );
	memset( &tr.staticVertexMemoryPrimary, 0, sizeof( tr.staticVertexMemoryPrimary ) );

	agpMB   = 0.0f;
	videoMB = 0.0f;

	if ( r_mem_manual->integer ) {
		agpMB     = r_mem_agp->value;
		videoMB   = r_mem_video->value;
		backendMB = r_mem_backend->value;

		if ( backendMB < 1.0f ) {
			backendMB = 1.0f;
		} else if ( backendMB > 32.0f ) {
			backendMB = 32.0f;
		}
	} else {
		if ( glConfig.NVVertexArrayRange ) {
			backendMB      = 1.0f;
			agpMB          = 13.0f;
			tr.staticVertexMemorySecondary.limit   = 13 * 1048576;
			tr.staticVertexMemorySecondary.memory = (int)qwglAllocateMemoryNV( 13 * 1048576, 0.0f, 0.0f, 0.5f );
			if ( !tr.staticVertexMemorySecondary.memory ) {
				ri.Printf( PRINT_ALL,
					"^3No AGP memory available for video card to use with NV_vertex_array_range.\n"
					"^3This is usually because the motherboard has no AGP drivers installed,\n"
					"^3forcing the video card to use PCI mode.\n" );
				agpMB        = 0.0f;
				videoMB      = 13.0f;
				backendMB    = 1.0f;
				tr.staticVertexMemorySecondary.limit = 0;
			}
		} else {
			backendMB = 1.0f;
			agpMB     = 1.0f;
			videoMB   = 12.0f;
		}
	}

	if ( videoMB > 0.0f ) {
		size = QALIGN32( videoMB );
		tr.staticVertexMemoryPrimary.limit = size;

		if ( glConfig.NVVertexArrayRange ) {
			tr.staticVertexMemoryPrimary.memory = (int)qwglAllocateMemoryNV( size, 0.0f, 0.0f, 1.0f );
			if ( tr.staticVertexMemoryPrimary.memory ) {
				ri.Printf( PRINT_ALL, "Allocated %i MB of video memory for vertex data\n", videoMB );
				tr.staticVertexMemoryPrimary.used = 0;
			} else {
				ri.Printf( PRINT_WARNING, "Failed to allocate %i MB of video memory for vertex data\n", videoMB );
				tr.staticVertexMemoryPrimary.limit = 0;
			}
		} else if ( glConfig.ATIVertexArrayObject ) {
			tr.staticVertexMemoryPrimary.memory = qglNewObjectBufferATI( size, 0, GL_STATIC_ATI );
			if ( tr.staticVertexMemoryPrimary.memory ) {
				ri.Printf( PRINT_ALL, "Allocated %i MB of static buffers\n", videoMB );
				tr.staticVertexMemoryPrimary.used = 0;
			} else {
				ri.Printf( PRINT_WARNING, "Failed to allocate %i MB of static buffers\n", videoMB );
				tr.staticVertexMemoryPrimary.limit = 0;
			}
		} else {
			tr.staticVertexMemoryPrimary.limit = 0;
		}
	}

	if ( agpMB > 0.0f ) {
		size = QALIGN32( agpMB );
		tr.staticVertexMemorySecondary.limit = size;

		if ( glConfig.NVVertexArrayRange ) {
			if ( !tr.staticVertexMemorySecondary.memory ) {
				tr.staticVertexMemorySecondary.memory = (int)qwglAllocateMemoryNV( size, 0.0f, 0.0f, 0.5f );
			}
			if ( tr.staticVertexMemorySecondary.memory ) {
				ri.Printf( PRINT_ALL, "Allocated %i MB of AGP memory for vertex data\n", agpMB );
				tr.staticVertexMemorySecondary.used = 0;
			} else {
				ri.Printf( PRINT_WARNING, "Failed to allocate %i MB of AGP memory for vertex data\n", agpMB );
				tr.staticVertexMemorySecondary.limit = 0;
			}
		} else if ( glConfig.ATIVertexArrayObject ) {
			tr.staticVertexMemorySecondary.memory = qglNewObjectBufferATI( size, 0, GL_DYNAMIC_ATI );
			if ( tr.staticVertexMemorySecondary.memory ) {
				ri.Printf( PRINT_ALL, "Allocated %i MB of dynamic buffers\n", agpMB );
				tr.staticVertexMemorySecondary.used = 0;
			} else {
				ri.Printf( PRINT_WARNING, "Failed to allocate %i MB of dynamic buffers\n", agpMB );
				tr.staticVertexMemorySecondary.limit = 0;
			}
		} else {
			tr.staticVertexMemorySecondary.limit = 0;
		}
	}

	if ( glConfig.ARBVertexBufferObject ) {
		backEnd.dynamicBuffer.storage       = 0;
		backEnd.dynamicBuffer.currentOffset = 0;
		backEnd.dynamicBuffer.capacity   = 0;

		if ( !r_optimizeBackend->integer ) {
			return;
		}
		tr.stageIteratorFunc = RB_StageIteratorGenericARB;
		if ( tr.vboStreamDraw ) {
			return;
		}
		size = QALIGN32( backendMB );
		backEnd.dynamicBuffer.capacity = size;
		if ( size < 0 ) {
			backEnd.dynamicBuffer.capacity = 0;
			return;
		}
		if ( size > 0 ) {
			backEnd.dynamicBuffer.storage = R_CreateBufferARB( GL_ARRAY_BUFFER_ARB, size, 0,
										  GL_DYNAMIC_DRAW_ARB );
		}
		return;
	}

	size = QALIGN32( backendMB );
	backEnd.dynamicBuffer.capacity   = size;
	backEnd.dynamicBuffer.currentOffset = 0;
	if ( size < 0 ) {
		backEnd.dynamicBuffer.capacity = 0;
		return;
	}
	if ( !r_optimizeBackend->integer ) {
		backEnd.dynamicBuffer.capacity = 0;
		return;
	}
	if ( size <= 0 ) {
		return;
	}

	if ( tr.staticVertexMemorySecondary.limit ) {
		if ( size > tr.staticVertexMemorySecondary.limit ) {
			size = tr.staticVertexMemorySecondary.limit;
			backEnd.dynamicBuffer.capacity = size;
		}
		tr.staticVertexMemorySecondary.used = size;
		backEnd.dynamicBuffer.storage     = tr.staticVertexMemorySecondary.memory;
		if ( glConfig.NVVertexArrayRange && glConfig.NVFenceAvailable ) {
			tr.vertexStorageMode   = 2;
			tr.stageIteratorFunc = RB_StageIteratorGenericNV;
			return;
		}
	} else {
		if ( !tr.staticVertexMemoryPrimary.limit ) {
			return;
		}
		if ( size > tr.staticVertexMemoryPrimary.limit ) {
			size = tr.staticVertexMemoryPrimary.limit;
			backEnd.dynamicBuffer.capacity = size;
		}
		backEnd.dynamicBuffer.storage       = tr.staticVertexMemoryPrimary.memory;
		tr.staticVertexMemoryPrimary.used = size;
		if ( glConfig.NVVertexArrayRange && glConfig.NVFenceAvailable ) {
			tr.vertexStorageMode   = 1;
			tr.stageIteratorFunc = RB_StageIteratorGenericNV;
			return;
		}
	}

	if ( glConfig.ATIVertexArrayObject ) {
		tr.stageIteratorFunc = RB_StageIteratorGenericATI;
	}
}


#define R_VERTEX_POOL_VIDEO	1
#define R_VERTEX_POOL_AGP	2
#define R_VERTEX_POOL_HUNK	3

#define R_VERTEX_ALIGN		32


/*
=================
R_AllocMemoryNV

Sub-allocate size bytes (32-byte aligned) from the requested pool, writing
the block address to *memory.  Falls through from the video pool to the AGP
pool to the hunk.  Returns the pool that satisfied the request.
=================
*/
int R_AllocMemoryNV( int firstPool, unsigned int size, void **memory ) {
	unsigned int	aligned = ( size + ( R_VERTEX_ALIGN - 1 ) ) & ~( R_VERTEX_ALIGN - 1 );

	if ( firstPool == R_VERTEX_POOL_VIDEO ) {
		if ( (int)( tr.staticVertexMemoryPrimary.used + aligned ) < tr.staticVertexMemoryPrimary.limit ) {
			*memory = (void *)( tr.staticVertexMemoryPrimary.memory + tr.staticVertexMemoryPrimary.used );
			tr.staticVertexMemoryPrimary.used += aligned;
			return R_VERTEX_POOL_VIDEO;
		}
	} else if ( firstPool != R_VERTEX_POOL_AGP ) {
		*memory = Hunk_AllocAlignInternal( aligned, R_VERTEX_ALIGN );
		return R_VERTEX_POOL_HUNK;
	}

	if ( (int)( tr.staticVertexMemorySecondary.used + aligned ) < tr.staticVertexMemorySecondary.limit ) {
		*memory = (void *)( tr.staticVertexMemorySecondary.memory + tr.staticVertexMemorySecondary.used );
		tr.staticVertexMemorySecondary.used += aligned;
		return R_VERTEX_POOL_AGP;
	}

	*memory = Hunk_AllocAlignInternal( aligned, R_VERTEX_ALIGN );
	return R_VERTEX_POOL_HUNK;
}

/*
==================
R_AllocMemoryATI

As R_AllocMemoryNV, but for ATI_vertex_array_object: it writes the block's
offset into the object buffer instead of an address, and there is no hunk
fallback.  Returns 0 on failure.
==================
*/
int R_AllocMemoryATI( int firstPool, unsigned int size, int *offset ) {
	unsigned int	aligned = ( size + ( R_VERTEX_ALIGN - 1 ) ) & ~( R_VERTEX_ALIGN - 1 );

	if ( firstPool == R_VERTEX_POOL_VIDEO ) {
		if ( (int)( tr.staticVertexMemoryPrimary.used + aligned ) <= tr.staticVertexMemoryPrimary.limit ) {
			*offset = tr.staticVertexMemoryPrimary.used;
			tr.staticVertexMemoryPrimary.used += aligned;
			return R_VERTEX_POOL_VIDEO;
		}
	} else if ( firstPool != R_VERTEX_POOL_AGP ) {
		return 0;
	}

	if ( (int)( tr.staticVertexMemorySecondary.used + aligned ) <= tr.staticVertexMemorySecondary.limit ) {
		*offset = tr.staticVertexMemorySecondary.used;
		tr.staticVertexMemorySecondary.used += aligned;
		return R_VERTEX_POOL_AGP;
	}

	return 0;
}

/*
===================
R_CreateBufferARB

Create and fill one ARB buffer object.  Returns its name, or 0 on GL error.
===================
*/
int R_CreateBufferARB( int target, int size, const void *data, int usage ) {
	int  name;
	int  serial;
	int  err;

	serial = tr.dynamicBufferFrameSerial;
	if ( tr.dynamicBufferFrameSerial < tr.dynamicBufferMaxFrameSerial )
		serial = tr.dynamicBufferMaxFrameSerial;
	tr.dynamicBufferFrameSerial = serial + 1;
	name = serial + 1;

	qglBindBufferARB( target, name );
	qglGetError();
	qglBufferDataARB( target, size, data, usage );
	err = qglGetError();
	qglBindBufferARB( target, 0 );

	if ( err ) {
		qglDeleteBuffersARB( 1, (const GLuint *)&name );
		return 0;
	}
	return name;
}

/*
====================
R_DeleteBuffersARB

Unbind the ARB array/element buffers, detach every texture unit's array
pointers, then delete all buffer objects created so far and reset the
frame-serial counters.
====================
*/
int R_DeleteBuffersARB( void ) {
	int result;
	int tmu;
	int enumTmu;
	int last;
	int i;

	result = glConfig.ARBVertexBufferObject;
	if ( glConfig.ARBVertexBufferObject ) {
		qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
		qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, 0 );

		tmu = glConfig.maxActiveTextures - 1;
		if ( tmu >= 0 ) {
			enumTmu = tmu + GL_TEXTURE0_ARB;
			do {
				if ( glState.currenttmu != tmu ) {
					qglActiveTextureARB( enumTmu );
					glState.currenttmu = tmu;
				}
				if ( glState.currentClientTmu != tmu ) {
					qglClientActiveTextureARB( enumTmu );
					glState.currentClientTmu = tmu;
				}
				qglTexCoordPointer( 2, GL_FLOAT, 0, 0 );
				--tmu;
				--enumTmu;
			} while ( tmu >= 0 );
		}
		qglNormalPointer( GL_FLOAT, 0, 0 );
		qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, 0 );
		qglVertexPointer( 3, GL_FLOAT, 0, 0 );

		result = tr.dynamicBufferFrameSerial;
		last   = tr.dynamicBufferMaxFrameSerial;
		if ( tr.dynamicBufferFrameSerial > tr.dynamicBufferMaxFrameSerial )
			last = tr.dynamicBufferFrameSerial;
		for ( i = 1; i <= last; ++i ) {
			qglDeleteBuffersARB( 1, (const GLuint *)&i );
			result = i + 1;
		}
		tr.dynamicBufferFrameSerial    = 0;
		tr.dynamicBufferMaxFrameSerial = 0;
	}
	return result;
}

/*
======================
R_ShutdownAllocators

Restore the default (system-memory) array pointers if a NV/ATI storage mode
was active, then free both static vertex-memory pools.
======================
*/
void R_ShutdownAllocators( void ) {
	if ( glState.currentStorageMode != 3 ) {
		if ( glConfig.NVVertexArrayRange ) {
			if ( glConfig.NVVertexArrayRange == 1 ) {
				qglDisableClientState( GL_VERTEX_ARRAY_RANGE_NV );
			} else {
				qglDisableClientState( GL_VERTEX_ARRAY_RANGE_WITHOUT_FLUSH_NV );
			}
			qglVertexPointer( tess.vertexComponentCount, GL_FLOAT, 0, tess.xyz );
			qglNormalPointer( GL_FLOAT, 0, tess.normal );
			qglTexCoordPointer( 2, GL_FLOAT, 0, tess.svars.activeTexCoords[0] );
			qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.svars.colors );
		} else if ( glConfig.ATIVertexArrayObject ) {
			qglVertexPointer( tess.vertexComponentCount, GL_FLOAT, 0, tess.xyz );
			qglNormalPointer( GL_FLOAT, 12, tess.normal );
			qglTexCoordPointer( 2, GL_FLOAT, 0, tess.svars.activeTexCoords[0] );
		}
		glState.currentStorageMode = 3;
	}

	if ( glConfig.NVVertexArrayRange ) {
		if ( tr.staticVertexMemorySecondary.memory ) {
			qwglFreeMemoryNV( (void *)tr.staticVertexMemorySecondary.memory );
			tr.staticVertexMemorySecondary.memory = 0;
			tr.staticVertexMemorySecondary.limit   = 0;
		}
		if ( tr.staticVertexMemoryPrimary.memory ) {
			qwglFreeMemoryNV( (void *)tr.staticVertexMemoryPrimary.memory );
			tr.staticVertexMemoryPrimary.memory = 0;
			tr.staticVertexMemoryPrimary.limit   = 0;
		}
	} else if ( glConfig.ATIVertexArrayObject ) {
		if ( tr.staticVertexMemorySecondary.memory ) {
			qglFreeObjectBufferATI( tr.staticVertexMemorySecondary.memory );
			tr.staticVertexMemorySecondary.memory = 0;
			tr.staticVertexMemorySecondary.limit   = 0;
		}
		if ( tr.staticVertexMemoryPrimary.memory ) {
			qglFreeObjectBufferATI( tr.staticVertexMemoryPrimary.memory );
			tr.staticVertexMemoryPrimary.memory = 0;
			tr.staticVertexMemoryPrimary.limit   = 0;
		}
	}
}

/*
=================
R_MemInfo_f

"r_meminfo".
=================
*/
void R_MemInfo_f( void ) {
	ri.Printf( PRINT_ALL, "AGP:   %.2f / %.2f MB (%.1f%%)\n",
			   tr.staticVertexMemorySecondary.used * ( 1.0f / ( 1024.0f * 1024.0f ) ),
			   tr.staticVertexMemorySecondary.limit * ( 1.0f / ( 1024.0f * 1024.0f ) ),
			   tr.staticVertexMemorySecondary.limit ? tr.staticVertexMemorySecondary.used * 100.0f / tr.staticVertexMemorySecondary.limit : 0.0f );
	ri.Printf( PRINT_ALL, "Video: %.2f / %.2f MB (%.1f%%)\n",
			   tr.staticVertexMemoryPrimary.used * ( 1.0f / ( 1024.0f * 1024.0f ) ),
			   tr.staticVertexMemoryPrimary.limit * ( 1.0f / ( 1024.0f * 1024.0f ) ),
			   tr.staticVertexMemoryPrimary.limit ? tr.staticVertexMemoryPrimary.used * 100.0f / tr.staticVertexMemoryPrimary.limit : 0.0f );
}
