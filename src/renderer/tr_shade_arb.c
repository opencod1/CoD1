#include "../qcommon/qcommon.h"
#include "tr_local.h"

/* -------------------------------------------------------------------------
 *  Drawing with ARB_vertex_buffer_object: the vertices of every stage go into a
 *  dynamic buffer, interleaved or one array after the other.
 * ------------------------------------------------------------------------- */

#define RB_ARB_MAX_UPLOADS          11           /* 8 texcoords + color + normal + position */

/* RB_SingleStageGenericARB's general interleave path, one texcoord unit */
#define RB_ARB_INTERLEAVE_TEXCOORDS( n ) \
	if ( ( stage->flags & (SHADER_STAGE_TEXCOORD_ARRAY0 << (n)) ) != 0 ) \
	{ \
		*(int *)( (char *)out + texCoordOfs[n] + 0 ) = *texCoordSrc[n]++; \
		*(int *)( (char *)out + texCoordOfs[n] + 4 ) = *texCoordSrc[n]++; \
		if ( texCoordComps[n] >= 3 ) \
		{ \
			*(int *)( (char *)out + texCoordOfs[n] + 8 ) = *texCoordSrc[n]++; \
			if ( texCoordComps[n] == 4 ) \
				*(int *)( (char *)out + texCoordOfs[n] + 12 ) = *texCoordSrc[n]++; \
		} \
	}

/* RB_SingleStageGenericARB's draw */
#define RB_ARB_DRAW_ELEMENTS( count, elements ) \
	{ \
		GLsizei  drawCount = (count); \
		GLvoid  *drawElements = (elements); \
		backEnd.pc.c_totalIndexes += drawCount; \
		++backEnd.pc.c_drawCalls; \
		qglDrawElements( GL_TRIANGLES, drawCount, GL_UNSIGNED_SHORT, drawElements ); \
	}


/*
==========================
RB_SingleStageGenericARB

Draw a stage with its vertex arrays interleaved (r_vbo_interleave).  The vertices
are written to the mapped buffer, or to temp memory when a persistent VBO exists
or the buffer can't be mapped.
==========================
*/
void RB_SingleStageGenericARB( shaderStage_t *stage, GLsizei numIndexes, GLvoid *indexes ) {
	int   texCoordOfs[NUM_TEXTURE_BUNDLES];          /* byte offset of each unit's texcoords in the vertex */
	int   texCoordComps[NUM_TEXTURE_BUNDLES];        /* components per unit (2/3/4) */
	int  *texCoordSrc[NUM_TEXTURE_BUNDLES];          /* source array per unit (advances per vertex) */
	int   uploadTexCoordOffsets[NUM_TEXTURE_BUNDLES];/* buffer offsets handed to RB_SetupMultitexture */
	int  *stageColors;                               /* tess.svars.colors as packed RGBA dwords */
	int  *xyz;                                        /* tess.xyz read cursor */
	int  *out;                                        /* interleave write cursor */
	int  *tempMem;                                    /* Hunk scratch (NULL when writing a mapped VBO) */
	int   colorOfs;
	int   normalOfs;
	int   positionOfs;
	int   vertexStride;                               /* running attribute offset, then bytes per vertex */
	int   totalBytes;                                 /* vertexStride * tess.numVertexes */
	int   bufBase;                                    /* base byte offset into the persistent VBO */
	int   unit;
	int   v;

	colorOfs     = 0;
	vertexStride = 0;
	normalOfs    = 0;
	stageColors  = (int *)tess.svars.colors;

	RB_ComputeTexCoords( stage );

	/* reserve a texcoord block for each active unit */
	for ( unit = 0; unit < glConfig.maxActiveTextures; ++unit ) {
		if ( ( stage->flags & (SHADER_STAGE_TEXCOORD_ARRAY0 << unit) ) != 0 ) {
			int comps = stage->bundle[unit].texCoordComponentCount;
			texCoordOfs[unit]   = vertexStride;
			texCoordComps[unit] = comps;
			vertexStride += 4 * comps;
			texCoordSrc[unit]   = (int *)tess.svars.activeTexCoords[unit];
		}
	}

	if ( ( stage->flags & SHADER_STAGE_COLOR_ARRAY ) != 0 ) {
		colorOfs = vertexStride;
		vertexStride += 4;
		RB_ComputeColors( stage );
	}
	if ( ( stage->flags & SHADER_STAGE_NORMAL_ARRAY ) != 0 ) {
		normalOfs = vertexStride;
		vertexStride += 12;
	}

	positionOfs  = vertexStride;
	vertexStride += 4 * tess.vertexComponentCount;
	xyz          = (int *)tess.xyz;
	bufBase      = 0;
	totalBytes   = vertexStride * tess.numVertexes;

	if ( backEnd.dynamicBuffer.storage ) {
		qglBindBufferARB( GL_ARRAY_BUFFER_ARB, backEnd.dynamicBuffer.storage );
		if ( backEnd.dynamicBuffer.currentOffset + totalBytes <= backEnd.dynamicBuffer.capacity )
			bufBase = backEnd.dynamicBuffer.currentOffset;
	} else {
		qglBindBufferARB( GL_ARRAY_BUFFER_ARB, ++backEnd.dynamicBuffer.frameSerial );
	}

	for ( unit = 0; unit < glConfig.maxActiveTextures; ++unit )
		uploadTexCoordOffsets[unit] = bufBase + texCoordOfs[unit];
	RB_SetupMultitexture( stage, (GLvoid **)uploadTexCoordOffsets, vertexStride );

	/* color: a client array, else the entity color or the stage constant */
	if ( ( stage->flags & SHADER_STAGE_COLOR_ARRAY ) != 0 ) {
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
			qglEnableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
		}
		qglColorPointer( 4, GL_UNSIGNED_BYTE, vertexStride, (const GLvoid *)( colorOfs + bufBase ) );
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

	/* normal client array */
	if ( ( stage->flags & SHADER_STAGE_NORMAL_ARRAY ) != 0 ) {
		if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) == 0 ) {
			qglEnableClientState( GL_NORMAL_ARRAY );
			glState.clientStateBits |= GLS_CLIENT_NORMAL_ARRAY;
		}
		qglNormalPointer( GL_FLOAT, vertexStride, (const GLvoid *)( normalOfs + bufBase ) );
	} else if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}

	/* position client array (always present) */
	if ( ( glState.clientStateBits & GLS_CLIENT_VERTEX_ARRAY ) == 0 ) {
		qglEnableClientState( GL_VERTEX_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_VERTEX_ARRAY;
	}
	qglVertexPointer( tess.vertexComponentCount, GL_FLOAT, vertexStride, (const GLvoid *)( positionOfs + bufBase ) );

	/* choose the interleave target */
	if ( backEnd.dynamicBuffer.storage ) {
		out     = (int *)ri.Hunk_AllocateTempMemory( totalBytes );
		tempMem = out;
	} else {
		tempMem = 0;
		qglBufferDataARB( GL_ARRAY_BUFFER_ARB, totalBytes, 0, GL_STREAM_DRAW_ARB );
		out = (int *)qglMapBufferARB( GL_ARRAY_BUFFER_ARB, GL_WRITE_ONLY_ARB );
		if ( !out ) {
			out     = (int *)ri.Hunk_AllocateTempMemory( totalBytes );
			tempMem = out;
		}
	}

	/* ---- interleave the vertices ---- */
	if ( (stage->flags & SHADER_STAGE_VERTEX_ARRAY_MASK) == (SHADER_STAGE_TEXCOORD_ARRAY0 | SHADER_STAGE_NORMAL_ARRAY)
	     && texCoordComps[0] == 2 && tess.vertexComponentCount == 3 ) {
		for ( v = 0; v < tess.numVertexes; ++v ) {
			*out++ = *texCoordSrc[0]++;
			*out++ = *texCoordSrc[0]++;
			*out++ = ((int *)tess.normal)[3 * v + 0];
			*out++ = ((int *)tess.normal)[3 * v + 1];
			*out++ = ((int *)tess.normal)[3 * v + 2];
			*out++ = *xyz++;
			*out++ = *xyz++;
			*out++ = *xyz++;
		}
	} else if ( (stage->flags & SHADER_STAGE_VERTEX_ARRAY_MASK) == (SHADER_STAGE_TEXCOORD_ARRAY0 | SHADER_STAGE_COLOR_ARRAY)
	          && texCoordComps[0] == 2 && tess.vertexComponentCount == 3 ) {
		for ( v = 0; v < tess.numVertexes; ++v ) {
			*out++ = *texCoordSrc[0]++;
			*out++ = *texCoordSrc[0]++;
			*out++ = stageColors[v];
			*out++ = *xyz++;
			*out++ = *xyz++;
			*out++ = *xyz++;
		}
	} else if ( (stage->flags & SHADER_STAGE_VERTEX_ARRAY_MASK) == SHADER_STAGE_TEXCOORD_ARRAY0
	          && texCoordComps[0] == 2 && tess.vertexComponentCount == 3 ) {
		for ( v = 0; v < tess.numVertexes; ++v ) {
			*out++ = *texCoordSrc[0]++;
			*out++ = *texCoordSrc[0]++;
			*out++ = *xyz++;
			*out++ = *xyz++;
			*out++ = *xyz++;
		}
	} else if ( (stage->flags & SHADER_STAGE_VERTEX_ARRAY_MASK)
	            == (SHADER_STAGE_TEXCOORD_ARRAY0 | (SHADER_STAGE_TEXCOORD_ARRAY0 << 1) | SHADER_STAGE_COLOR_ARRAY)
	          && texCoordComps[0] == 2 && texCoordComps[1] == 2 && tess.vertexComponentCount == 3 ) {
		for ( v = 0; v < tess.numVertexes; ++v ) {
			*out++ = *texCoordSrc[0]++;
			*out++ = *texCoordSrc[0]++;
			*out++ = *texCoordSrc[1]++;
			*out++ = *texCoordSrc[1]++;
			*out++ = stageColors[v];
			*out++ = *xyz++;
			*out++ = *xyz++;
			*out++ = *xyz++;
		}
	} else {
		/* general path: each attribute written at its own byte offset */
		for ( v = 0; v < tess.numVertexes; ++v ) {
			RB_ARB_INTERLEAVE_TEXCOORDS( 0 );
			RB_ARB_INTERLEAVE_TEXCOORDS( 1 );
			RB_ARB_INTERLEAVE_TEXCOORDS( 2 );
			RB_ARB_INTERLEAVE_TEXCOORDS( 3 );
			RB_ARB_INTERLEAVE_TEXCOORDS( 4 );
			RB_ARB_INTERLEAVE_TEXCOORDS( 5 );
			RB_ARB_INTERLEAVE_TEXCOORDS( 6 );
			RB_ARB_INTERLEAVE_TEXCOORDS( 7 );
			if ( ( stage->flags & SHADER_STAGE_COLOR_ARRAY ) != 0 )
				*(int *)( (char *)out + colorOfs ) = stageColors[v];
			if ( ( stage->flags & SHADER_STAGE_NORMAL_ARRAY ) != 0 ) {
				*(int *)( (char *)out + normalOfs + 0 ) = ((int *)tess.normal)[3 * v + 0];
				*(int *)( (char *)out + normalOfs + 4 ) = ((int *)tess.normal)[3 * v + 1];
				*(int *)( (char *)out + normalOfs + 8 ) = ((int *)tess.normal)[3 * v + 2];
			}
			*(int *)( (char *)out + positionOfs + 0 ) = *xyz++;
			*(int *)( (char *)out + positionOfs + 4 ) = *xyz++;
			*(int *)( (char *)out + positionOfs + 8 ) = *xyz++;
			if ( tess.vertexComponentCount == 4 )
				*(int *)( (char *)out + positionOfs + 12 ) = *xyz++;
			out = (int *)( (char *)out + vertexStride );
		}
	}

	GL_State( stage->stateBits );

	if ( backEnd.dynamicBuffer.storage ) {
		qglBufferSubDataARB( GL_ARRAY_BUFFER_ARB, bufBase, totalBytes, tempMem );
		backEnd.dynamicBuffer.currentOffset = ( totalBytes + bufBase + 31 ) & 0xFFFFFFE0;
		ri.Hunk_FreeTempMemory( tempMem );
		RB_ARB_DRAW_ELEMENTS( numIndexes, indexes );
	} else {
		if ( !tempMem ) {
			if ( !(unsigned char)qglUnmapBufferARB( GL_ARRAY_BUFFER_ARB ) )   /* the buffer contents are lost: skip the draw */
				goto done;
		} else {
			qglBufferDataARB( GL_ARRAY_BUFFER_ARB, vertexStride * tess.numVertexes, tempMem, GL_STREAM_DRAW_ARB );
			ri.Hunk_FreeTempMemory( tempMem );
		}
		RB_ARB_DRAW_ELEMENTS( numIndexes, indexes );
	}
done:
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
}

/*
========================
RB_PickBufferOffsetARB

Reserve size bytes in the dynamic buffer, wrapping to the start when they don't
fit before capacity.
========================
*/
int RB_PickBufferOffsetARB( int *cursor, int size, int capacity ) {
	int result;

	result  = ( *cursor + size > capacity ) ? 0 : *cursor;
	*cursor = result + size;
	return result;
}

/*
===========================
RB_SingleStageGenericARB2

Draw a stage with each vertex array in its own part of the buffer.  Without a
persistent VBO every stage gets a buffer of its own.
===========================
*/
void RB_SingleStageGenericARB2( shaderStage_t *stage, GLsizei numIndexes, GLvoid *indexes ) {
	GLint         uploadOffset[RB_ARB_MAX_UPLOADS];
	const GLvoid *uploadSource[RB_ARB_MAX_UPLOADS];
	GLsizei       uploadSize[RB_ARB_MAX_UPLOADS];
	int           texCoordUploadOffsets[NUM_TEXTURE_BUNDLES];
	int           buffer;
	int           cursor;
	int           capacity;
	int           uploadCount;
	int           size;
	int           ofs;
	int           positionEnd;
	int           totalUploads;
	int           unit;
	int           i;

	if ( backEnd.dynamicBuffer.storage ) {
		buffer   = backEnd.dynamicBuffer.storage;
		cursor   = backEnd.dynamicBuffer.currentOffset;
		capacity = backEnd.dynamicBuffer.capacity;
	} else {
		cursor   = 0;
		capacity = 0x7FFFFFFF;
		buffer   = ++backEnd.dynamicBuffer.frameSerial;
	}
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, buffer );

	uploadCount = 0;
	RB_ComputeTexCoords( stage );

	/* one upload per active texcoord unit */
	for ( unit = 0; unit < glConfig.maxActiveTextures; ++unit ) {
		texCoordUploadOffsets[unit] = 0;
		if ( ( stage->flags & (SHADER_STAGE_TEXCOORD_ARRAY0 << unit) ) != 0 ) {
			size = 4 * tess.numVertexes * stage->bundle[unit].texCoordComponentCount;
			ofs  = ( cursor + size > capacity ) ? 0 : cursor;
			cursor = ofs + size;
			uploadSize[uploadCount]     = size;
			uploadOffset[uploadCount]   = ofs;
			uploadSource[uploadCount]   = (const GLvoid *)tess.svars.activeTexCoords[unit];
			texCoordUploadOffsets[unit] = ofs;
			++uploadCount;
		}
	}
	RB_SetupMultitexture( stage, (GLvoid **)texCoordUploadOffsets, 0 );

	/* color */
	if ( ( stage->flags & SHADER_STAGE_COLOR_ARRAY ) != 0 ) {
		size = 4 * tess.numVertexes;
		ofs  = ( cursor + size > capacity ) ? 0 : cursor;
		cursor = ofs + size;
		uploadSize[uploadCount]   = size;
		uploadSource[uploadCount] = (const GLvoid *)tess.svars.colors;
		uploadOffset[uploadCount] = ofs;
		RB_ComputeColors( stage );
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
			qglEnableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
		}
		qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, (const GLvoid *)ofs );
		++uploadCount;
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

	/* normal */
	if ( ( stage->flags & SHADER_STAGE_NORMAL_ARRAY ) != 0 ) {
		size = 12 * tess.numVertexes;
		ofs  = ( cursor + size > capacity ) ? 0 : cursor;
		cursor = ofs + size;
		uploadSize[uploadCount]   = size;
		uploadSource[uploadCount] = (const GLvoid *)tess.normal;
		uploadOffset[uploadCount] = ofs;
		if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) == 0 ) {
			qglEnableClientState( GL_NORMAL_ARRAY );
			glState.clientStateBits |= GLS_CLIENT_NORMAL_ARRAY;
		}
		qglNormalPointer( GL_FLOAT, 0, (const GLvoid *)ofs );
		++uploadCount;
	} else if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}

	/* position -- always uploaded, and the final upload */
	size = 4 * tess.numVertexes * tess.vertexComponentCount;
	ofs  = ( cursor + size > capacity ) ? 0 : cursor;
	positionEnd = ofs + size;
	uploadSize[uploadCount]   = size;
	uploadSource[uploadCount] = (const GLvoid *)tess.xyz;
	uploadOffset[uploadCount] = ofs;
	if ( ( glState.clientStateBits & GLS_CLIENT_VERTEX_ARRAY ) == 0 ) {
		qglEnableClientState( GL_VERTEX_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_VERTEX_ARRAY;
	}
	qglVertexPointer( tess.vertexComponentCount, GL_FLOAT, 0, (const GLvoid *)ofs );
	totalUploads = uploadCount + 1;

	if ( !backEnd.dynamicBuffer.storage )
		qglBufferDataARB( GL_ARRAY_BUFFER_ARB, positionEnd, 0, GL_STREAM_DRAW_ARB );
	else
		backEnd.dynamicBuffer.currentOffset = positionEnd;

	for ( i = 0; i < totalUploads; ++i )
		qglBufferSubDataARB( GL_ARRAY_BUFFER_ARB, uploadOffset[i], uploadSize[i], uploadSource[i] );

	GL_State( stage->stateBits );
	backEnd.pc.c_totalIndexes += numIndexes;
	++backEnd.pc.c_drawCalls;
	qglDrawElements( GL_TRIANGLES, numIndexes, GL_UNSIGNED_SHORT, indexes );
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
}

/*
============================
RB_IterateStagesGenericARB

Draw every stage that isn't per light.  With r_lightmap, stop after the first one
with a lightmap.
============================
*/
void RB_IterateStagesGenericARB( shaderCommands_t *input ) {
	int            i;
	shaderStage_t *stage;

	for ( i = 0; i < MAX_SHADER_STAGES; ++i ) {
		stage = tess.xstages[i];
		if ( !stage )
			break;

		if ( ( stage->flags & SHADER_STAGE_PER_LIGHT ) == 0 ) {
			if ( tr.vboInterleaved )
				RB_SingleStageGenericARB( stage, input->numIndexes, (GLvoid *)input->indexes );
			else
				RB_SingleStageGenericARB2( stage, input->numIndexes, (GLvoid *)input->indexes );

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
=========================
ProjectDlightTextureARB

ProjectDlightTexture with ARB buffers.
=========================
*/
void ProjectDlightTextureARB( void ) {
	shaderStage_t *stage;
	shaderStage_t *dlightStage;
	int      stageIndex;
	int      i;
	GLsizei  hitIndexCount;
	unsigned short hitIndexes[49152];

	if ( !backEnd.refdef.num_dlights )
		return;

	for ( i = 0; i < backEnd.refdef.num_dlights; ++i ) {
		if ( ( ( 1 << i ) & tess.dlightBits ) == 0 )
			continue;

		hitIndexCount = RB_BuildDlightArrays( tess.texCoords[1],
		                                      (unsigned char *)tess.vertexColors,
		                                      &backEnd.refdef.dlights[i],
		                                      hitIndexes );
		if ( !hitIndexCount )
			continue;

		if ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) {
			backEnd.currentDlight = &backEnd.refdef.dlights[i];
			for ( stageIndex = 0; stageIndex < MAX_SHADER_STAGES; ++stageIndex ) {
				stage = tess.xstages[stageIndex];
				if ( !stage )
					break;
				if ( ( stage->flags & SHADER_STAGE_PER_LIGHT ) != 0 ) {
					if ( tr.vboInterleaved )
						RB_SingleStageGenericARB( stage, hitIndexCount, hitIndexes );
					else
						RB_SingleStageGenericARB2( stage, hitIndexCount, hitIndexes );
				}
			}
		} else {
			dlightStage = tr.dlightShader->stages[0];
			if ( dlightStage ) {
				if ( tr.vboInterleaved )
					RB_SingleStageGenericARB( dlightStage, hitIndexCount, hitIndexes );
				else
					RB_SingleStageGenericARB2( dlightStage, hitIndexCount, hitIndexes );
			}
		}
	}
}

/*
============================
RB_StageIteratorGenericARB

RB_StageIteratorGeneric with ARB buffers.
============================
*/
void RB_StageIteratorGenericARB( int portalPass ) {
	char          *logText;
	shaderStage_t *stage;
	trRefEntity_t *entity;
	int            lightCount;
	int            lightIndex;
	int            stageIndex;

	if ( tess.numPasses <= 0 )
		return;
	if ( portalPass && !tess.dlightBits )
		return;

	if ( r_logFile->integer ) {
		logText = va( "--- RB_StageIteratorGenericARB( %s ) ---\n", tess.shader->name );
		GLimp_LogComment( logText );
	}

	RB_DeformTessGeometry();
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );

	if ( !portalPass )
		RB_IterateStagesGenericARB( &tess );

	/* dynamic-light pass */
	if ( tess.dlightBits ) {
		if ( tess.shader->sort <= 5.0f
			|| ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) != 0 ) {
			if ( ( tess.shader->surfaceFlags & 0x20004 ) == 0 ) {
				ProjectDlightTextureARB();
				return;
			}
		}
	}

	/* per-entity light stages */
	if ( ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) == 0 )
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

			for ( stageIndex = 0; stageIndex < MAX_SHADER_STAGES; ++stageIndex ) {
				stage = tess.xstages[stageIndex];
				if ( !stage )
					break;
				if ( ( stage->flags & SHADER_STAGE_PER_LIGHT ) != 0 ) {
					if ( tr.vboInterleaved )
						RB_SingleStageGenericARB( stage, tess.numIndexes, (GLvoid *)tess.indexes );
					else
						RB_SingleStageGenericARB2( stage, tess.numIndexes, (GLvoid *)tess.indexes );
				}
				entity = backEnd.currentEntity;
			}
		}
		lightCount = entity->lightCount;
	}

	backEnd.currentDlight = NULL;
}
