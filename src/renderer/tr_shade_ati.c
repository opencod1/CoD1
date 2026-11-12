#include "../qcommon/qcommon.h"
#include "tr_local.h"


/* the surfaceFlags that block dlight projection */
#define SHADER_DLIGHT_PROJECTION_BLOCK_MASK   0x20004

/*
========================
RB_PickBufferOffsetATI

Allocate size bytes from the ATI object buffer, wrapping the cursor back to
offset 0 when the allocation would run past capacity.
========================
*/
int RB_PickBufferOffsetATI( int *cursor, int capacity, int size ) {
	int offset;

	offset  = ( *cursor + size > capacity ) ? 0 : *cursor;
	*cursor = size + offset;
	return offset;
}

/*
==========================
RB_SingleStageGenericATI

Upload a stage's vertex arrays into the ATI object buffer and draw it.
==========================
*/
void RB_SingleStageGenericATI( shaderStage_t *stage, GLsizei numIndexes, GLvoid *indexes ) {
	int capacity;
	int cursor;                 /* running object-buffer offset */
	int i;
	int size;
	int offset;
	int colorOffset;
	int normalOffset;
	int vertexOffset;
	int texCoordOffsets[NUM_TEXTURE_BUNDLES];

	capacity = backEnd.dynamicBuffer.capacity;
	cursor   = backEnd.dynamicBuffer.currentOffset;

	qglEnableClientState( GL_ELEMENT_ARRAY_ATI );

	RB_ComputeTexCoords( stage );

	for ( i = 0; i < glConfig.maxActiveTextures; i++ ) {
		texCoordOffsets[i] = 0;
		if ( ( stage->flags & ( SHADER_STAGE_TEXCOORD_ARRAY0 << i ) ) != 0 ) {
			size   = 4 * tess.numVertexes * stage->bundle[i].texCoordComponentCount;
			offset = ( size + cursor > capacity ) ? 0 : cursor;
			cursor = offset + size;
			texCoordOffsets[i] = offset;
			qglUpdateObjectBufferATI( backEnd.dynamicBuffer.storage, offset, size,
			                          (const GLvoid *)tess.svars.activeTexCoords[i],
			                          GL_PRESERVE_ATI );
		}
	}

	RB_SetupMultitextureATI( stage, backEnd.dynamicBuffer.storage, texCoordOffsets, 0 );

	if ( ( stage->flags & SHADER_STAGE_COLOR_ARRAY ) != 0 ) {
		size        = 4 * tess.numVertexes;
		colorOffset = ( size + cursor > capacity ) ? 0 : cursor;
		cursor      = colorOffset + size;

		RB_ComputeColors( stage );

		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
			qglEnableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
		}
		qglUpdateObjectBufferATI( backEnd.dynamicBuffer.storage, colorOffset, size,
		                          tess.svars.colors, GL_PRESERVE_ATI );
		qglArrayObjectATI( GL_COLOR_ARRAY, 4, GL_UNSIGNED_BYTE,
		                   0, backEnd.dynamicBuffer.storage, colorOffset );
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

	if ( ( stage->flags & SHADER_STAGE_NORMAL_ARRAY ) != 0 ) {
		size         = 12 * tess.numVertexes;
		normalOffset = ( size + cursor > capacity ) ? 0 : cursor;
		cursor       = normalOffset + size;
		qglUpdateObjectBufferATI( backEnd.dynamicBuffer.storage, normalOffset, size,
		                          tess.normal, GL_PRESERVE_ATI );
		if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) == 0 ) {
			qglEnableClientState( GL_NORMAL_ARRAY );
			glState.clientStateBits |= GLS_CLIENT_NORMAL_ARRAY;
		}
		qglArrayObjectATI( GL_NORMAL_ARRAY, 3, GL_FLOAT, 0,
		                   backEnd.dynamicBuffer.storage, normalOffset );
	} else if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}

	size         = 4 * tess.numVertexes * tess.vertexComponentCount;
	vertexOffset = ( size + cursor > capacity ) ? 0 : cursor;
	cursor       = vertexOffset + size;
	qglUpdateObjectBufferATI( backEnd.dynamicBuffer.storage, vertexOffset, size,
	                          tess.xyz, GL_PRESERVE_ATI );
	if ( ( glState.clientStateBits & GLS_CLIENT_VERTEX_ARRAY ) == 0 ) {
		qglEnableClientState( GL_VERTEX_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_VERTEX_ARRAY;
	}
	qglArrayObjectATI( GL_VERTEX_ARRAY, tess.vertexComponentCount, GL_FLOAT, 0,
	                   backEnd.dynamicBuffer.storage, vertexOffset );

	GL_State( stage->stateBits );

	backEnd.dynamicBuffer.currentOffset = cursor;

	qglDrawElements( GL_TRIANGLES, numIndexes,
	                 GL_UNSIGNED_SHORT, indexes );
	qglDisableClientState( GL_ELEMENT_ARRAY_ATI );
}

/*
============================
RB_IterateStagesGenericATI

Draw every stage that isn't per light.  With r_lightmap, stop after the first one
with a lightmap.
============================
*/
void RB_IterateStagesGenericATI( shaderCommands_t *input ) {
	shaderStage_t *stage;
	int            i;

	for ( i = 0; i < MAX_SHADER_STAGES; i++ ) {
		stage = tess.xstages[i];
		if ( !stage )
			break;

		if ( ( stage->flags & SHADER_STAGE_PER_LIGHT ) == 0 ) {
			RB_SingleStageGenericATI( stage, input->numIndexes, (GLvoid *)input->indexes );
			if ( r_lightmap->integer
			  && ( stage->bundle[0].isLightmap || stage->bundle[1].isLightmap ) )
				break;
		}
	}
}

/*
=========================
ProjectDlightTextureATI

ProjectDlightTexture with the ATI object buffer.
=========================
*/
void ProjectDlightTextureATI( void ) {
	shaderStage_t *dlightStage;
	shaderStage_t *stage;
	GLsizei        hitIndexCount;
	int            i;
	int            stageIndex;
	unsigned short hitIndexes[49152];   /* projected index scratch */

	if ( !backEnd.refdef.num_dlights )
		return;

	for ( i = 0; i < backEnd.refdef.num_dlights; i++ ) {
		if ( ( ( 1 << i ) & tess.dlightBits ) == 0 )
			continue;

		hitIndexCount = RB_BuildDlightArrays( tess.texCoords[1],
		                                      (unsigned char *)tess.vertexColors,
		                                      &backEnd.refdef.dlights[i],
		                                      hitIndexes );
		if ( !hitIndexCount )
			continue;

		if ( ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) != 0 ) {
			backEnd.currentDlight = &backEnd.refdef.dlights[i];
			for ( stageIndex = 0; stageIndex < MAX_SHADER_STAGES; stageIndex++ ) {
				stage = tess.xstages[stageIndex];
				if ( !stage )
					break;
				if ( ( stage->flags & SHADER_STAGE_PER_LIGHT ) != 0 )
					RB_SingleStageGenericATI( stage, hitIndexCount, hitIndexes );
			}
		} else {
			dlightStage = tr.dlightShader->stages[0];
			if ( dlightStage )
				RB_SingleStageGenericATI( dlightStage, hitIndexCount, hitIndexes );
		}
	}
}

/*
============================
RB_StageIteratorGenericATI

RB_StageIteratorGeneric with the ATI object buffer.
============================
*/
void RB_StageIteratorGenericATI( int portalPass ) {
	shaderStage_t *stage;
	char          *logText;
	trRefEntity_t             *entity;
	int            lightCount;
	int            lightIndex;
	int            stageIndex;

	if ( tess.numPasses <= 0 )
		return;
	if ( portalPass && !tess.dlightBits )
		return;

	if ( r_logFile->integer ) {
		logText = va( "--- RB_StageIteratorGenericATI( %s ) ---\n", tess.shader->name );
		GLimp_LogComment( logText );
	}

	RB_DeformTessGeometry();
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );

	if ( !portalPass )
		RB_IterateStagesGenericATI( &tess );

	/* projected dynamic lights: shaders sorting early, or that are per-entity
	 * lit, unless the shader blocks dlight projection */
	if ( tess.dlightBits ) {
		if ( tess.shader->sort <= 5.0f
		  || ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) != 0 ) {
			if ( ( tess.shader->surfaceFlags & SHADER_DLIGHT_PROJECTION_BLOCK_MASK ) == 0 ) {
				ProjectDlightTextureATI();
				return;
			}
		}
	}

	if ( ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) == 0 )
		return;

	entity = backEnd.currentEntity;
	if ( !entity )
		return;
	lightCount = entity->lightCount;
	if ( !lightCount )
		return;

	for ( lightIndex = 0; lightIndex < lightCount; lightIndex++ ) {
		backEnd.currentDlight = entity->lights[lightIndex].light;
		if ( backEnd.currentDlight->type != R_LIGHT_TYPE_DIFFUSE_SUN ) {
			backEnd.currentLightScale = entity->lights[lightIndex].scale;

			for ( stageIndex = 0; stageIndex < MAX_SHADER_STAGES; stageIndex++ ) {
				stage = tess.xstages[stageIndex];
				if ( !stage )
					break;
				if ( ( stage->flags & SHADER_STAGE_PER_LIGHT ) != 0 ) {
					RB_SingleStageGenericATI( stage, tess.numIndexes,
					                          (GLvoid *)tess.indexes );
					entity = backEnd.currentEntity;
				}
			}
		}
		lightCount = entity->lightCount;
	}

	backEnd.currentDlight = NULL;
}
