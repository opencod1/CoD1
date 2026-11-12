#include "../qcommon/qcommon.h"
#include "tr_local.h"


/* The NV_vertex_array_range dynamic buffer is a ring of fenced allocations
 * (backEnd.dynamicBuffer.allocations). */

/*
==================
RB_FinishFenceNV

Wait on the oldest outstanding fence (skipping wrap markers, whose offset is
-1) and reclaim its bytes back to the free pool.
==================
*/
void RB_FinishFenceNV() {
	int slot;

	slot = backEnd.dynamicBuffer.reclaimSequence & 0x1FF;
	if ( backEnd.dynamicBuffer.allocations[slot].offset >= 0 )
		qglFinishFenceNV( backEnd.dynamicBuffer.reclaimSequence );
	backEnd.dynamicBuffer.freeBytes += backEnd.dynamicBuffer.allocations[slot].size;
	++backEnd.dynamicBuffer.reclaimSequence;
}

/*
====================
RB_SelectStorageNV

Point the client arrays at the primary (1) or secondary (2) static vertex memory,
or at the tess arrays in system memory.
====================
*/
void RB_SelectStorageNV( int storage ) {
	if ( glState.currentStorageMode == 3 ) {
		qglEnableClientState( GL_VERTEX_ARRAY_RANGE_NV );
	} else if ( storage == 3 ) {
		/* entering system-memory mode: drop the VAR client state, then bind tess */
		if ( glConfig.NVVertexArrayRange == 1 )
			qglDisableClientState( GL_VERTEX_ARRAY_RANGE_NV );
		else
			qglDisableClientState( GL_VERTEX_ARRAY_RANGE_WITHOUT_FLUSH_NV );
	}

	if ( storage == 1 ) {
		qglVertexArrayRangeNV( tr.staticVertexMemoryPrimary.limit,
		                       (const GLvoid *)tr.staticVertexMemoryPrimary.memory );
	} else if ( storage == 2 ) {
		qglVertexArrayRangeNV( tr.staticVertexMemorySecondary.limit,
		                       (const GLvoid *)tr.staticVertexMemorySecondary.memory );
	} else {
		qglVertexPointer( tess.vertexComponentCount, GL_FLOAT, 0, tess.xyz );
		qglNormalPointer( GL_FLOAT, 0, tess.normal );
		qglTexCoordPointer( 2, GL_FLOAT, 0, tess.svars.activeTexCoords[0] );
		qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.svars.colors );
	}
}

/*
=================
RB_GetBuffersNV

Reserve size bytes (rounded up to 32) from the fenced NV ring, wrapping the
cursor and finishing fences as needed, and return the mapped address.
=================
*/
int RB_GetBuffersNV( int size ) {
	int allocSize;
	int slot;
	int tailSpace;

	allocSize = ( size + 31 ) & ~31;
	slot = ++backEnd.dynamicBuffer.allocationSequence & 0x1FF;
	if ( backEnd.dynamicBuffer.allocationSequence == backEnd.dynamicBuffer.reclaimSequence + 512 )
		RB_FinishFenceNV();

	if ( backEnd.dynamicBuffer.currentOffset + allocSize > backEnd.dynamicBuffer.capacity ) {
		tailSpace = backEnd.dynamicBuffer.capacity - backEnd.dynamicBuffer.currentOffset;
		if ( tailSpace ) {
			backEnd.dynamicBuffer.allocations[slot].size   = tailSpace;
			backEnd.dynamicBuffer.allocations[slot].offset = -1;
			backEnd.dynamicBuffer.freeBytes -= tailSpace;
			slot = ++backEnd.dynamicBuffer.allocationSequence & 0x1FF;
			if ( backEnd.dynamicBuffer.allocationSequence == backEnd.dynamicBuffer.reclaimSequence + 512 )
				RB_FinishFenceNV();
		}
		backEnd.dynamicBuffer.currentOffset = 0;
	}


	while ( allocSize > backEnd.dynamicBuffer.freeBytes )
		RB_FinishFenceNV( backEnd.dynamicBuffer.reclaimSequence );

	backEnd.dynamicBuffer.allocations[slot].offset = backEnd.dynamicBuffer.currentOffset;
	backEnd.dynamicBuffer.allocations[slot].size   = allocSize;
	backEnd.dynamicBuffer.freeBytes     -= allocSize;
	backEnd.dynamicBuffer.currentOffset += allocSize;
	return backEnd.dynamicBuffer.storage + backEnd.dynamicBuffer.allocations[slot].offset;
}

/*
=================
RB_SetFenceNV

Set the fence of the current allocation.
=================
*/
void RB_SetFenceNV( void ) {
	qglSetFenceNV( backEnd.dynamicBuffer.allocationSequence, GL_ALL_COMPLETED_NV );
}

/* one texcoord unit of the general interleaver, repeated for units 0..7 */
#define NV_INTERLEAVE_TEXCOORD( unit )                                                    \
  if ( stage->flags & ( SHADER_STAGE_TEXCOORD_ARRAY0 << ( unit ) ) )                                     \
  {                                                                                       \
    *(int *)( (char *)dst + texCoordOfs[unit] + 0 ) = *texCoordSrc[unit]++;               \
    *(int *)( (char *)dst + texCoordOfs[unit] + 4 ) = *texCoordSrc[unit]++;               \
    if ( texCoordComps[unit] >= 3 )                                                       \
    {                                                                                     \
      *(int *)( (char *)dst + texCoordOfs[unit] + 8 ) = *texCoordSrc[unit]++;             \
      if ( texCoordComps[unit] == 4 )                                                     \
        *(int *)( (char *)dst + texCoordOfs[unit] + 12 ) = *texCoordSrc[unit]++;          \
    }                                                                                     \
  }

/*
=========================
RB_SingleStageGenericNV

Draw a stage with its vertex arrays interleaved in a fenced NV buffer.
=========================
*/
void RB_SingleStageGenericNV( shaderStage_t *stage, GLsizei numIndexes, GLvoid *indices ) {
	int      colorOffset;
	int      normalOffset;
	int      positionOffset;
	int      vertexStride;
	int      i;
	int      v;
	int     *dst;
	int     *xyz;

	int     *texCoordSrc[NUM_TEXTURE_BUNDLES];    /* per-unit source texcoord streams */
	int      texCoordComps[NUM_TEXTURE_BUNDLES];  /* per-unit component counts (1..4) */
	int      texCoordOfs[NUM_TEXTURE_BUNDLES];    /* per-unit byte offset within a vertex */
	int      baseTexCoords[NUM_TEXTURE_BUNDLES];  /* per-unit mapped-buffer pointer for RB_SetupMultitexture */

	colorOffset  = 0;
	vertexStride = 0;   /* running attribute offset until the position is appended */
	normalOffset = 0;
	RB_ComputeTexCoords( stage );

	/* lay out the active texcoord arrays back to back */
	for ( i = 0; i < glConfig.maxActiveTextures; ++i ) {
		if ( stage->flags & ( SHADER_STAGE_TEXCOORD_ARRAY0 << i ) ) {
			int comps = stage->bundle[i].texCoordComponentCount;
			texCoordOfs[i]   = vertexStride;
			texCoordComps[i] = comps;
			vertexStride    += 4 * comps;
			texCoordSrc[i]   = (int *)tess.svars.activeTexCoords[i];
		}
	}

	/* then the color and normal arrays, then the position at the end */
	if ( stage->flags & SHADER_STAGE_COLOR_ARRAY ) {
		colorOffset   = vertexStride;
		vertexStride += 4;
		RB_ComputeColors( stage );
	}
	if ( stage->flags & SHADER_STAGE_NORMAL_ARRAY ) {
		normalOffset  = vertexStride;
		vertexStride += 12;
	}
	positionOffset = vertexStride;
	vertexStride  += 4 * tess.vertexComponentCount;
	xyz            = (int *)tess.xyz;

	dst = (int *)RB_GetBuffersNV( vertexStride * tess.numVertexes );
	for ( i = 0; i < glConfig.maxActiveTextures; ++i )
		baseTexCoords[i] = (int)dst + texCoordOfs[i];
	RB_SetupMultitexture( stage, (GLvoid **)baseTexCoords, vertexStride );

	/* ---- point the client color / normal / vertex arrays at the buffer ---- */
	if ( stage->flags & SHADER_STAGE_COLOR_ARRAY ) {
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
			qglEnableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
		}
		qglColorPointer( 4, GL_UNSIGNED_BYTE, vertexStride, (const GLvoid *)( (char *)dst + colorOffset ) );
	} else {
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) != 0 ) {
			qglDisableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits &= ~GLS_CLIENT_COLOR_ARRAY;
		}
		if ( stage->rgbGen == CGEN_LIGHTING_PRECALC )
			qglColor4ubv( (const GLubyte *)backEnd.currentEntity->e.shaderRGBA );
		else
			qglColor4ubv( (const GLubyte *)stage->constantColor );
	}

	if ( stage->flags & SHADER_STAGE_NORMAL_ARRAY ) {
		if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) == 0 ) {
			qglEnableClientState( GL_NORMAL_ARRAY );
			glState.clientStateBits |= GLS_CLIENT_NORMAL_ARRAY;
		}
		qglNormalPointer( GL_FLOAT, vertexStride, (const GLvoid *)( (char *)dst + normalOffset ) );
	} else if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}

	if ( ( glState.clientStateBits & GLS_CLIENT_VERTEX_ARRAY ) == 0 ) {
		qglEnableClientState( GL_VERTEX_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_VERTEX_ARRAY;
	}
	qglVertexPointer( tess.vertexComponentCount, GL_FLOAT, vertexStride,
	                 (const GLvoid *)( (char *)dst + positionOffset ) );

	/* ---- interleave the vertices ---- */
	if ( ( stage->flags & SHADER_STAGE_VERTEX_ARRAY_MASK ) == ( SHADER_STAGE_TEXCOORD_ARRAY0 | SHADER_STAGE_NORMAL_ARRAY ) && texCoordComps[0] == 2 && tess.vertexComponentCount == 3 ) {
		/* texcoord0 + normal + position */
		for ( v = 0; v < tess.numVertexes; ++v ) {
			*dst++ = *texCoordSrc[0]++;
			*dst++ = *texCoordSrc[0]++;
			*dst++ = ( (int *)tess.normal )[3 * v + 0];
			*dst++ = ( (int *)tess.normal )[3 * v + 1];
			*dst++ = ( (int *)tess.normal )[3 * v + 2];
			*dst++ = *xyz++;
			*dst++ = *xyz++;
			*dst++ = *xyz++;
		}
	} else if ( ( stage->flags & SHADER_STAGE_VERTEX_ARRAY_MASK ) == ( SHADER_STAGE_TEXCOORD_ARRAY0 | SHADER_STAGE_COLOR_ARRAY ) && texCoordComps[0] == 2 && tess.vertexComponentCount == 3 ) {
		/* texcoord0 + color + position */
		for ( v = 0; v < tess.numVertexes; ++v ) {
			*dst++ = *texCoordSrc[0]++;
			*dst++ = *texCoordSrc[0]++;
			*dst++ = ( (int *)tess.svars.colors )[v];               /* packed RGBA8 vertex color */
			*dst++ = *xyz++;
			*dst++ = *xyz++;
			*dst++ = *xyz++;
		}
	} else if ( ( stage->flags & SHADER_STAGE_VERTEX_ARRAY_MASK ) == SHADER_STAGE_TEXCOORD_ARRAY0 && texCoordComps[0] == 2 && tess.vertexComponentCount == 3 ) {
		/* texcoord0 + position */
		for ( v = 0; v < tess.numVertexes; ++v ) {
			*dst++ = *texCoordSrc[0]++;
			*dst++ = *texCoordSrc[0]++;
			*dst++ = *xyz++;
			*dst++ = *xyz++;
			*dst++ = *xyz++;
		}
	} else if ( ( stage->flags & SHADER_STAGE_VERTEX_ARRAY_MASK ) == ( SHADER_STAGE_TEXCOORD_ARRAY0 | SHADER_STAGE_TEXCOORD_ARRAY1 | SHADER_STAGE_COLOR_ARRAY ) && texCoordComps[0] == 2 && texCoordComps[1] == 2
	          && tess.vertexComponentCount == 3 ) {
		/* texcoord0 + texcoord1 + color + position */
		for ( v = 0; v < tess.numVertexes; ++v ) {
			*dst++ = *texCoordSrc[0]++;
			*dst++ = *texCoordSrc[0]++;
			*dst++ = *texCoordSrc[1]++;
			*dst++ = *texCoordSrc[1]++;
			*dst++ = ( (int *)tess.svars.colors )[v];               /* packed RGBA8 vertex color */
			*dst++ = *xyz++;
			*dst++ = *xyz++;
			*dst++ = *xyz++;
		}
	} else {
		/* general interleaver: honor each array's own byte offset */
		for ( v = 0; v < tess.numVertexes; ++v ) {
			NV_INTERLEAVE_TEXCOORD( 0 )
			NV_INTERLEAVE_TEXCOORD( 1 )
			NV_INTERLEAVE_TEXCOORD( 2 )
			NV_INTERLEAVE_TEXCOORD( 3 )
			NV_INTERLEAVE_TEXCOORD( 4 )
			NV_INTERLEAVE_TEXCOORD( 5 )
			NV_INTERLEAVE_TEXCOORD( 6 )
			NV_INTERLEAVE_TEXCOORD( 7 )
			if ( stage->flags & SHADER_STAGE_COLOR_ARRAY )
				*(int *)( (char *)dst + colorOffset ) = ( (int *)tess.svars.colors )[v];
			if ( stage->flags & SHADER_STAGE_NORMAL_ARRAY ) {
				*(int *)( (char *)dst + normalOffset + 0 ) = ( (int *)tess.normal )[3 * v + 0];
				*(int *)( (char *)dst + normalOffset + 4 ) = ( (int *)tess.normal )[3 * v + 1];
				*(int *)( (char *)dst + normalOffset + 8 ) = ( (int *)tess.normal )[3 * v + 2];
			}
			*(int *)( (char *)dst + positionOffset + 0 ) = *xyz++;
			*(int *)( (char *)dst + positionOffset + 4 ) = *xyz++;
			*(int *)( (char *)dst + positionOffset + 8 ) = *xyz++;
			if ( tess.vertexComponentCount == 4 )
				*(int *)( (char *)dst + positionOffset + 12 ) = *xyz++;
			dst = (int *)( (char *)dst + vertexStride );
		}
	}

	/* pad the tail up to the next 32-byte boundary the ring allocator rounded to */
	if ( ( (int)dst & 0x1F ) != 0 ) {
		int pad = ( 32 - ( (int)dst & 0x1F ) ) >> 2;
		do
			*dst++ = 0;
		while ( --pad );
	}

	GL_State( stage->stateBits );
	backEnd.pc.c_totalIndexes += numIndexes;
	++backEnd.pc.c_drawCalls;
	qglDrawElements( GL_TRIANGLES, numIndexes, GL_UNSIGNED_SHORT, indices );
	qglSetFenceNV( backEnd.dynamicBuffer.allocationSequence, GL_ALL_COMPLETED_NV );
}

#undef NV_INTERLEAVE_TEXCOORD

/*
===========================
RB_IterateStagesGenericNV

Draw every stage that isn't per light.  With r_lightmap, stop after the first one
with a lightmap.
===========================
*/
void RB_IterateStagesGenericNV( shaderCommands_t *input ) {
	int            stageIndex;
	shaderStage_t *stage;

	for ( stageIndex = 0; stageIndex < MAX_SHADER_STAGES; stageIndex++ ) {
		stage = tess.xstages[stageIndex];
		if ( !stage )
			break;

		if ( !( stage->flags & SHADER_STAGE_PER_LIGHT ) ) {
			RB_SingleStageGenericNV( stage, input->numIndexes, input->indexes );
			if ( r_lightmap->integer ) {
				if ( stage->bundle[0].isLightmap )
					break;
				if ( stage->bundle[1].isLightmap )
					break;
			}
		}
	}
}

/*
========================
ProjectDlightTextureNV

ProjectDlightTexture with the NV buffer.
========================
*/
void ProjectDlightTextureNV( void ) {
	int      i;
	int      stageIndex;
	GLsizei  hitCount;
	shaderStage_t *stage;
	shaderStage_t *dlightStage;
	unsigned short hitIndexes[49152];   /* clipped-index scratch */

	if ( !backEnd.refdef.num_dlights )
		return;
	if ( !backEnd.dynamicBuffer.capacity )
		return;

	for ( i = 0; i < backEnd.refdef.num_dlights; ++i ) {
		if ( ( ( 1 << i ) & tess.dlightBits ) == 0 )
			continue;

		hitCount = RB_BuildDlightArrays( tess.texCoords[1],
		                                 (unsigned char *)tess.vertexColors,
		                                 &backEnd.refdef.dlights[i],
		                                 hitIndexes );
		if ( !hitCount )
			continue;

		if ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) {
			backEnd.currentDlight = &backEnd.refdef.dlights[i];
			for ( stageIndex = 0; stageIndex < MAX_SHADER_STAGES; stageIndex++ ) {
				stage = tess.xstages[stageIndex];
				if ( !stage )
					break;
				if ( stage->flags & SHADER_STAGE_PER_LIGHT )
					RB_SingleStageGenericNV( stage, hitCount, hitIndexes );
			}
		} else {
			dlightStage = tr.dlightShader->stages[0];
			if ( dlightStage )
				RB_SingleStageGenericNV( dlightStage, hitCount, hitIndexes );
		}
	}
}

/*
===========================
RB_StageIteratorGenericNV

RB_StageIteratorGeneric with the NV buffer.
===========================
*/
void RB_StageIteratorGenericNV( int portalPass ) {
	char    *logText;
	trRefEntity_t *entity;
	int      lightCount;
	int      lightIndex;
	int      stageIndex;
	shaderStage_t *stage;

	if ( tess.numPasses <= 0 )
		return;
	if ( portalPass && !tess.dlightBits )
		return;

	if ( r_logFile->integer ) {
		logText = va( "--- RB_StageIteratorGenericNV( %s ) ---\n", tess.shader->name );
		GLimp_LogComment( logText );
	}

	RB_DeformTessGeometry();
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );

	if ( !portalPass )
		RB_IterateStagesGenericNV( &tess );

	if ( tess.dlightBits
		&& ( tess.shader->sort <= 5.0f
			|| ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) )
		&& !( tess.shader->surfaceFlags & 0x20004 ) ) {
		ProjectDlightTextureNV();
		return;
	}

	if ( !( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) )
		return;

	entity = backEnd.currentEntity;
	if ( !entity )
		return;
	lightCount = entity->lightCount;
	if ( !lightCount )
		return;

	for ( lightIndex = 0; lightIndex < lightCount; ++lightIndex ) {
		backEnd.currentDlight = entity->lights[lightIndex].light;
		if ( backEnd.currentDlight->type != R_LIGHT_TYPE_DIFFUSE_SUN ) {
			backEnd.currentLightScale = entity->lights[lightIndex].scale;

			for ( stageIndex = 0; stageIndex < MAX_SHADER_STAGES; stageIndex++ ) {
				stage = tess.xstages[stageIndex];
				if ( !stage )
					break;
				if ( stage->flags & SHADER_STAGE_PER_LIGHT ) {
					RB_SingleStageGenericNV( stage, tess.numIndexes, (GLvoid *)tess.indexes );
					entity = backEnd.currentEntity;
				}
			}
		}
		lightCount = entity->lightCount;
	}

	backEnd.currentDlight = NULL;
}
