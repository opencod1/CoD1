#include "../qcommon/qcommon.h"
#include "tr_local.h"

int c_begins;
int c_vertexes;
int setArraysOnce;
shaderCommands_t tess;

#ifndef SINGLEPLAYER
/* max( x, 0 ) without a branch */
int ClampPositiveInt( int x ) {
	return ~( x >> 31 ) & x;
}
#endif

/* clamps without a branch */
static int ClampNegativeInt( int x ) {
	return ( x >> 31 ) & x;
}

static float ClampPositiveFloat( float f ) {
	int i = ~( *(int *)&f >> 31 ) & *(int *)&f;

	return *(float *)&i;
}

static float ClampNegativeFloat( float f ) {
	int i = ClampNegativeInt( *(int *)&f );

	return *(float *)&i;
}

void RB_ChooseSurfaceCountColor( int indexCount, byte *color ) {
	unsigned int savedSeed;
	float        normal[3];

	if ( r_showtris->integer>6 ) {
		/* pseudo-random color keyed on the shader + triangle count */
		savedSeed = rand();
		srand( 31337 * ( indexCount + tess.shader->sortedIndex ) );
		normal[0] = random();
		normal[1] = random();
		normal[2] = random();
		VectorNormalize( normal );
		color[0] = (byte)FastRound( normal[0] * 255.0f );
		color[1] = (byte)FastRound( normal[1] * 255.0f );
		color[2] = (byte)FastRound( normal[2] * 255.0f );
		srand( savedSeed );
		color[3] = -1;
	} else {
		/* fixed color ramp keyed on the triangle/index count */
		if ( indexCount <= 30 ) {
			color[0] = tr.identityLightByte;
			color[1] = tr.identityLightByte;
			color[2] = tr.identityLightByte;
			color[3] = -1;
		} else if ( indexCount <= 150 ) {
			color[0] = tr.identityLightByte;
			color[1] = tr.identityLightByte >> 1;
			color[2] = tr.identityLightByte >> 1;
			color[3] = -1;
		} else if ( indexCount <= 450 ) {
			color[0] = tr.identityLightByte;
			color[1] = 0;
			color[2] = 0;
			color[3] = -1;
		} else if ( indexCount <= 1200 ) {
			color[0] = tr.identityLightByte;
			color[1] = tr.identityLightByte;
			color[2] = 0;
			color[3] = -1;
		} else if ( indexCount > 3000 ) {
			color[0] = 0;
			color[1] = tr.identityLightByte;
			color[2] = 0;
			color[3] = -1;
		} else {
			color[0] = tr.identityLightByte >> 2;
			color[1] = tr.identityLightByte >> 2;
			color[2] = tr.identityLightByte;
			color[3] = -1;
		}
	}
}

void RB_SetSurfaceCountColor( int indexCount ) {
	GLubyte v[4];

	RB_ChooseSurfaceCountColor( indexCount, v );
	qglColor4ubv( v );
}

/*
======================
RB_MakeNormalVectors

Given a unit forward vector, build an orthonormal right / up basis.
The basis is returned through the two output vectors.
======================
*/
void RB_MakeNormalVectors( const float *forward, float *up, float *right ) {
	float  d, zz;
	float xx, xy, yy, zy;

	if ( forward[0] > -1.0f ) {
		d  = 1.0f / ( forward[0] + 1.0f );
		yy = forward[1] * forward[1] * d;
		zy = forward[2] * forward[1] * d;
		zz = forward[2] * forward[2] * d;
		up[0]    = forward[1];
		up[1]    = yy - 1.0f;
		up[2]    = zy;
		right[0] = forward[2];
		right[1] = zy;
		right[2] = zz - 1.0f;
	} else {
		d  = 1.0f / ( forward[2] + 1.0f );
		xx = forward[0] * forward[0] * d;
		xy = forward[1] * forward[0] * d;
		yy = forward[1] * forward[1] * d;
		up[0]    = -xy;
		up[1]    = 1.0f - yy;
		up[2]    = -forward[1];
		right[0] = xx - 1.0f;
		right[1] = xy;
		right[2] = forward[0];
	}
}

/*
=====================
R_DrawStripElements

Feed a triangle-list index buffer to GL as one or more triangle strips,
starting a new strip whenever a triangle cannot extend the current one.
=====================
*/
void R_DrawStripElements( unsigned short *indexes,
                                 void ( QGLAPI *arrayElement )( int ),
                                 signed int numIndexes ) {
	int      i;
	int      last[3] = { -1, -1, -1 };
	qboolean even;

	c_begins++;

	if ( numIndexes <= 0 )
		return;

	qglBegin( GL_TRIANGLE_STRIP );

	/* prime the strip */
	arrayElement( indexes[0] );
	arrayElement( indexes[1] );
	arrayElement( indexes[2] );
	c_vertexes += 3;

	last[0] = indexes[0];
	last[1] = indexes[1];
	last[2] = indexes[2];

	even = qfalse;

	for ( i = 3; i < numIndexes; i += 3 ) {
		/* odd numbered triangle in potential strip */
		if ( !even ) {
			/* check previous triangle to see if we're continuing a strip */
			if ( ( indexes[i + 0] == last[2] ) && ( indexes[i + 1] == last[1] ) ) {
				arrayElement( indexes[i + 2] );
				c_vertexes++;
				even = qtrue;
			}
			/* otherwise we're done with this strip so finish it and start a new one */
			else {
				qglEnd();

				qglBegin( GL_TRIANGLE_STRIP );
				c_begins++;

				arrayElement( indexes[i + 0] );
				arrayElement( indexes[i + 1] );
				arrayElement( indexes[i + 2] );

				c_vertexes += 3;

				even = qfalse;
			}
		} else {
			/* check previous triangle to see if we're continuing a strip */
			if ( ( last[2] == indexes[i + 1] ) && ( last[0] == indexes[i + 0] ) ) {
				arrayElement( indexes[i + 2] );
				c_vertexes++;

				even = qfalse;
			}
			/* otherwise we're done with this strip so finish it and start a new one */
			else {
				qglEnd();

				qglBegin( GL_TRIANGLE_STRIP );
				c_begins++;

				arrayElement( indexes[i + 0] );
				arrayElement( indexes[i + 1] );
				arrayElement( indexes[i + 2] );
				c_vertexes += 3;

				even = qfalse;
			}
		}

		/* cache the last three vertices */
		last[0] = indexes[i + 0];
		last[1] = indexes[i + 1];
		last[2] = indexes[i + 2];
	}

	qglEnd();
}

void R_DrawElements( GLsizei numIndexes, GLvoid *indexes ) {
	int primitives = r_primitives->integer;

	/* default is to use triangles if compiled vertex arrays are present */
	if ( primitives == 0 ) {
		if ( qglLockArraysEXT )
			primitives = 2;
		else
			primitives = 1;
	}
	if ( primitives == 2 ) {
		backEnd.pc.c_totalIndexes += numIndexes;
		++backEnd.pc.c_drawCalls;
		qglDrawElements( GL_TRIANGLES, numIndexes, GL_UNSIGNED_SHORT, indexes );
		return;
	}
	if ( primitives == 1 ) {
		R_DrawStripElements( (unsigned short *)indexes,
		                     (void (QGLAPI *)(int))qglArrayElement, numIndexes );
		return;
	}
	/* anything else will cause no drawing */
}

/*
=====================
RB_GetAnimatedImage

Resolve the GL image handle for a texture bundle this frame: a cinematic,
a live water render, or the current frame of an animated image list.
=====================
*/
image_t *RB_GetAnimatedImage( int tmu, const textureBundle_t *bundle ) {
	int   frame;
	int   frameCount;
	float t;

	if ( bundle->isVideoMap ) {
		ri.CIN_RunCinematic( bundle->videoMapHandle );
		ri.CIN_UploadCinematic( bundle->videoMapHandle );
		return tr.scratchImage[bundle->videoMapHandle];
	}
	if ( bundle->waterMap ) {
		RB_UploadWaterTexture( bundle->waterMap, tr.refdef.time, tmu );
		return bundle->image[0];
	}
	if ( bundle->numImageAnimations <= 1 )
		return bundle->image[0];

	/* it is necessary to do this messy calc to make sure animations line up
	 * exactly with waveforms of the same frequency */
	t = tess.shaderTime * bundle->imageAnimationSpeed * 1024.0f;
	__asm fld   t
	__asm fistp ftol_tempSpill
	frame = ftol_tempSpill >> 10;
	if ( frame < 0 )
		frame = 0;
	if ( bundle->oneShotAnimMap ) {
		frameCount = bundle->numImageAnimations;
		if ( frame >= frameCount )
			frame = frameCount - 1;
	} else {
		frame %= bundle->numImageAnimations;
	}
	return bundle->image[frame];
}

void RB_BindAnimatedImage( const textureBundle_t *bundle ) {
	image_t *image;

	image = RB_GetAnimatedImage( glState.currenttmu, bundle );

	GL_Bind( image );
}

/*
=================
RB_EnableTMU

Bind the texture unit tmu to the bundle's animated image and texture
environment (plain, ARB combine, or NV texture shader).
=================
*/
void RB_EnableTMU( int tmu, const textureBundle_t *bundle ) {
	image_t *image;
	GLenum  target;
	GLenum  prevTarget;
	int     texEnvMode;

	texEnvMode = bundle->textureEnvMode;
	if ( bundle->isLightmap ) {
		if ( r_lightmap->integer )
			texEnvMode = GL_REPLACE;
	}
	image  = RB_GetAnimatedImage( tmu, bundle );
	target = image->target;
	if ( glState.cap[tmu] != target
		|| image->texnum != glState.currenttextures[tmu]
		|| texEnvMode != glState.texEnv[tmu] ) {
		if ( tmu != glState.currenttmu ) {
			qglActiveTextureARB( tmu + GL_TEXTURE0_ARB );
			glState.currenttmu = tmu;
		}
		prevTarget = glState.cap[tmu];
		if ( prevTarget != target ) {
			if ( prevTarget )
				qglDisable( glState.cap[tmu] );
			qglEnable( target );
			glState.cap[tmu] = target;
		}
		if ( image->texnum != glState.currenttextures[tmu] ) {
			image->frameUsed = tr.frameCount;
			qglBindTexture( target, image->texnum );
			glState.currenttextures[tmu] = image->texnum;
		}
		if ( texEnvMode != glState.texEnv[tmu] ) {
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, texEnvMode );
			glState.texEnv[tmu] = texEnvMode;
		}
	}
	if ( texEnvMode == GL_COMBINE_ARB ) {
		if ( tmu != glState.currenttmu ) {
			qglActiveTextureARB( tmu + GL_TEXTURE0_ARB );
			glState.currenttmu = tmu;
		}
		/* upload the ARB combine environment */
		qglTexEnvfv( GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, bundle->texEnvCombine->color );
		qglTexEnvi( GL_TEXTURE_ENV, GL_COMBINE_RGB_ARB, bundle->texEnvCombine->rgb.function );
		qglTexEnvf( GL_TEXTURE_ENV, GL_RGB_SCALE_ARB, bundle->texEnvCombine->rgb.scale );
		qglTexEnvi( GL_TEXTURE_ENV, GL_SOURCE0_RGB_ARB, bundle->texEnvCombine->rgb.source[0] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_SOURCE1_RGB_ARB, bundle->texEnvCombine->rgb.source[1] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_SOURCE2_RGB_ARB, bundle->texEnvCombine->rgb.source[2] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_OPERAND0_RGB_ARB, bundle->texEnvCombine->rgb.operand[0] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_OPERAND1_RGB_ARB, bundle->texEnvCombine->rgb.operand[1] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_OPERAND2_RGB_ARB, bundle->texEnvCombine->rgb.operand[2] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_COMBINE_ALPHA_ARB, bundle->texEnvCombine->alpha.function );
		qglTexEnvf( GL_TEXTURE_ENV, GL_ALPHA_SCALE, bundle->texEnvCombine->alpha.scale );
		qglTexEnvi( GL_TEXTURE_ENV, GL_SOURCE0_ALPHA_ARB, bundle->texEnvCombine->alpha.source[0] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_SOURCE1_ALPHA_ARB, bundle->texEnvCombine->alpha.source[1] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_SOURCE2_ALPHA_ARB, bundle->texEnvCombine->alpha.source[2] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_OPERAND0_ALPHA_ARB, bundle->texEnvCombine->alpha.operand[0] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_OPERAND1_ALPHA_ARB, bundle->texEnvCombine->alpha.operand[1] );
		qglTexEnvi( GL_TEXTURE_ENV, GL_OPERAND2_ALPHA_ARB, bundle->texEnvCombine->alpha.operand[2] );
	}
	if ( bundle->nvTextureShader
		&& ( bundle->nvTextureShader->operation || glState.textureShaderEnabled[tmu] ) ) {
		if ( tmu != glState.currenttmu ) {
			qglActiveTextureARB( tmu + GL_TEXTURE0_ARB );
			glState.currenttmu = tmu;
		}
		qglTexEnvi( GL_TEXTURE_SHADER_NV, GL_SHADER_OPERATION_NV, bundle->nvTextureShader->operation );
		switch ( bundle->nvTextureShader->operation ) {
			case GL_CULL_FRAGMENT_NV:
				qglTexEnvfv( GL_TEXTURE_SHADER_NV, GL_CULL_MODES_NV, bundle->nvTextureShader->argument.parameter );
				break;
			case GL_DEPENDENT_AR_TEXTURE_2D_NV:
			case GL_DEPENDENT_GB_TEXTURE_2D_NV:
				qglTexEnvi( GL_TEXTURE_SHADER_NV, GL_PREVIOUS_TEXTURE_INPUT_NV, bundle->nvTextureShader->textureSource );
				break;
			case GL_DOT_PRODUCT_CONST_EYE_REFLECT_CUBE_MAP_NV:
				qglTexEnvfv( GL_TEXTURE_SHADER_NV, GL_CONST_EYE_NV, bundle->nvTextureShader->argument.parameter );
				/* fall through */
			case GL_DOT_PRODUCT_NV:
			case GL_DOT_PRODUCT_TEXTURE_2D_NV:
			case GL_DOT_PRODUCT_TEXTURE_CUBE_MAP_NV:
			case GL_DOT_PRODUCT_DIFFUSE_CUBE_MAP_NV:
			case GL_DOT_PRODUCT_REFLECT_CUBE_MAP_NV:
				qglTexEnvi( GL_TEXTURE_SHADER_NV, GL_PREVIOUS_TEXTURE_INPUT_NV, bundle->nvTextureShader->textureSource );
				qglTexEnvi( GL_TEXTURE_SHADER_NV, GL_RGBA_UNSIGNED_DOT_PRODUCT_MAPPING_NV, bundle->nvTextureShader->inputMapping );
				break;
			default:
				break;
		}
		glState.textureShaderEnabled[tmu] = bundle->nvTextureShader->operation != 0;
	}
}

void RB_DisableTMU( int tmu ) {
	if ( !glState.cap[tmu] )
		return;

	if ( tmu != glState.currenttmu ) {
		qglActiveTextureARB( tmu + GL_TEXTURE0_ARB );
		glState.currenttmu = tmu;
	}

	qglDisable( glState.cap[tmu] );
	glState.cap[tmu] = 0;

	if ( glState.textureShaderEnabled[tmu] ) {
		qglTexEnvi( GL_TEXTURE_SHADER_NV, GL_SHADER_OPERATION_NV, GL_NONE );
		glState.textureShaderEnabled[tmu] = 0;
	}
}

void RB_SetupTmu( int tmu, shaderStage_t *stage ) {
	if ( stage->bundle[tmu].textureEnvMode )
		RB_EnableTMU( tmu, &stage->bundle[tmu] );
	else
		RB_DisableTMU( tmu );
}

void RB_EnableClientTmu( int tmu, const textureBundle_t *bundle, GLvoid *pointer, GLsizei stride ) {
	if ( glState.currentClientTmu != tmu ) {
		qglClientActiveTextureARB( tmu + GL_TEXTURE0_ARB );
		glState.currentClientTmu = tmu;
	}
	if ( ( glState.clientStateBits & ( GLS_CLIENT_TEXCOORD_ARRAY0 << glState.currentClientTmu ) ) == 0 ) {
		qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_TEXCOORD_ARRAY0 << glState.currentClientTmu;
	}
	qglTexCoordPointer( bundle->texCoordComponentCount, GL_FLOAT, stride, pointer );
}

void RB_DisableClientTmu( int tmu ) {
	int bit;

	bit = 1 << tmu;
	if ( bit & glState.clientStateBits ) {
		if ( glState.currentClientTmu != tmu ) {
			qglClientActiveTextureARB( tmu + GL_TEXTURE0_ARB );
			glState.currentClientTmu = tmu;
		}
		qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
		glState.clientStateBits &= ~bit;
	}
}

void RB_SetupClientTmu( int tmu, GLsizei stride, shaderStage_t *stage, GLvoid **texCoordPointers ) {
	if ( stage->bundle[tmu].textureEnvMode )
		RB_EnableClientTmu( tmu, &stage->bundle[tmu], texCoordPointers[tmu], stride );
	else
		RB_DisableClientTmu( tmu );
}

void RB_EnableClientTmuATI( int tmu, const textureBundle_t *bundle, int arrayObject, int offset, int stride ) {
	if ( glState.currentClientTmu != tmu ) {
		qglClientActiveTextureARB( tmu + GL_TEXTURE0_ARB );
		glState.currentClientTmu = tmu;
	}
	if ( ( glState.clientStateBits & ( GLS_CLIENT_TEXCOORD_ARRAY0 << glState.currentClientTmu ) ) == 0 ) {
		qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_TEXCOORD_ARRAY0 << glState.currentClientTmu;
	}
	qglArrayObjectATI( GL_TEXTURE_COORD_ARRAY, bundle->texCoordComponentCount, GL_FLOAT, stride, arrayObject, offset );
}

void RB_SetupClientTmuATI( int tmu, int stride, shaderStage_t *stage, int arrayObject, int *offsets ) {
	if ( stage->bundle[tmu].textureEnvMode )
		RB_EnableClientTmuATI( tmu, &stage->bundle[tmu], arrayObject, offsets[tmu], stride );
	else
		RB_DisableClientTmu( tmu );
}

/*
===========================
RB_SetupRegisterCombiners

Set the NV_register_combiners state of a stage: the two constant colors, each
general combiner's input mappings (four RGB and four alpha) and its RGB / alpha
output, then the final combiner.
===========================
*/
void RB_SetupRegisterCombiners( ShaderNVCombinerState *state ) {
	ShaderNVGeneralBlock *block;
	ShaderNVGeneralCombiner *rgb, *alpha;
	ShaderNVRegisterMapping *rgbInput, *alphaInput;
	int i, j;
	qglCombinerParameterfvNV( GL_CONSTANT_COLOR0_NV, state->constants[0] );
	qglCombinerParameterfvNV( GL_CONSTANT_COLOR1_NV, state->constants[1] );
	qglCombinerParameteriNV( GL_NUM_GENERAL_COMBINERS_NV, state->numCombiners );
	if ( glConfig.NVRegisterCombiners >= 2 ) {
		if ( state->perCombinerConstants ) qglEnable( GL_PER_STAGE_CONSTANTS_NV );
		else qglDisable( GL_PER_STAGE_CONSTANTS_NV );
	}
	for ( i=0; i<state->numCombiners; ++i ) {
		block=&state->general[i];
		rgb=&block->portion[0];
		alpha=&block->portion[1];
		for ( j=0; j<4; ++j ) {
			rgbInput=&rgb->input[j];
			alphaInput=&alpha->input[j];
			qglCombinerInputNV( i+GL_COMBINER0_NV, GL_RGB, j+GL_VARIABLE_A_NV, rgbInput->registerName, rgbInput->inputMapping, rgbInput->componentUsage );
			qglCombinerInputNV( i+GL_COMBINER0_NV, GL_ALPHA, j+GL_VARIABLE_A_NV, alphaInput->registerName, alphaInput->inputMapping, alphaInput->componentUsage );
		}
		qglCombinerOutputNV( i+GL_COMBINER0_NV, GL_RGB,
		                   rgb->output[0], rgb->output[1], rgb->output[2], rgb->scale, rgb->bias,
		                   rgb->flags[0], rgb->flags[1], rgb->flags[2] );
		qglCombinerOutputNV( i+GL_COMBINER0_NV, GL_ALPHA,
		                   alpha->output[0], alpha->output[1], alpha->output[2], alpha->scale, alpha->bias,
		                   alpha->flags[0], alpha->flags[1], alpha->flags[2] );
		if ( state->perCombinerConstants ) {
			qglCombinerStageParameterfvNV( i+GL_COMBINER0_NV, GL_CONSTANT_COLOR0_NV, state->general[i].constants[0] );
			qglCombinerStageParameterfvNV( i+GL_COMBINER0_NV, GL_CONSTANT_COLOR1_NV, state->general[i].constants[1] );
		}
	}
	for ( i=0;i<7;++i ) {
		qglFinalCombinerInputNV( i+GL_VARIABLE_A_NV, state->final.input[i].registerName, state->final.input[i].inputMapping, state->final.input[i].componentUsage );
	}
	GL_CheckErrors( "RB_SetupRegisterCombiners" );
}

/*
=======================
RB_SetupVertexProgram

Bind the ARB vertex program and upload its local parameters: the local view
origin, and (for a dynamic light) the light origin, color and attenuation.
=======================
*/
void RB_SetupVertexProgram( const vertexProgram_t *program ) {
	float local[4];

	if ( program != glState.boundVertexProgram ) {
		qglBindProgramARB( GL_VERTEX_PROGRAM_ARB, program->glName );
		glState.boundVertexProgram = program;
	}
	GlobalPositionToLocal( backEnd.viewParms.or.origin, local );
	local[3] = 1.0;
	qglProgramLocalParameter4fvARB( GL_VERTEX_PROGRAM_ARB, 0, local );
	if ( backEnd.currentDlight ) {
		GlobalPositionToLocal( backEnd.currentDlight->position, local );
		local[3] = 1.0;
		qglProgramLocalParameter4fvARB( GL_VERTEX_PROGRAM_ARB, 1, local );
		local[0] = backEnd.currentLightScale * backEnd.currentDlight->diffuse[0];
		local[1] = backEnd.currentLightScale * backEnd.currentDlight->diffuse[1];
		local[2] = backEnd.currentLightScale * backEnd.currentDlight->diffuse[2];
		local[3] = backEnd.currentLightScale * backEnd.currentDlight->diffuse[3];
		qglProgramLocalParameter4fvARB( GL_VERTEX_PROGRAM_ARB, 2, backEnd.currentDlight->diffuse );
		qglProgramLocalParameter4fARB( GL_VERTEX_PROGRAM_ARB, 3,
		                              backEnd.currentDlight->constantAttenuation,
		                              backEnd.currentDlight->linearAttenuation,
		                              backEnd.currentDlight->quadraticAttenuation,
		                              1.0f );
	}
}

void GL_BindFragmentShaderATI( int shaderId ) {
	if ( shaderId != glState.boundFragmentShader ) {
		qglBindFragmentShaderATI( shaderId );
		glState.boundFragmentShader = shaderId;
	}
}

/*
======================
RB_SetupMultitexture

Set up the texture units and the card's programs for a stage, the current units
first.
======================
*/
void RB_SetupMultitexture( shaderStage_t *stage, GLvoid **texCoordPointers, GLsizei stride ) {
	int clientTmu;
	int serverTmu;
	int tmu;

	clientTmu = glState.currentClientTmu;
	RB_SetupClientTmu( glState.currentClientTmu, stride, stage, texCoordPointers );
	serverTmu = glState.currenttmu;
	RB_SetupTmu( glState.currenttmu, stage );
	for ( tmu = 0; tmu < glConfig.maxActiveTextures; tmu++ ) {
		if ( tmu != clientTmu ) {
			if ( stage->bundle[tmu].textureEnvMode )
				RB_EnableClientTmu( tmu, &stage->bundle[tmu], texCoordPointers[tmu], stride );
			else if ( ( ( 1 << tmu ) & glState.clientStateBits ) != 0 ) {
				if ( glState.currentClientTmu != tmu ) {
					qglClientActiveTextureARB( tmu + GL_TEXTURE0_ARB );
					glState.currentClientTmu = tmu;
				}
				qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
				glState.clientStateBits &= ~( 1 << tmu );
			}
		}
		if ( tmu != serverTmu )
			RB_SetupTmu( tmu, stage );
	}
	if ( stage->registerCombiners )
		RB_SetupRegisterCombiners( stage->registerCombiners );
	if ( stage->vertexProgram )
		RB_SetupVertexProgram( stage->vertexProgram );
	GL_BindFragmentShaderATI( stage->atiFragmentShader );
}

/*
=========================
RB_SetupMultitextureATI

ATI array-object variant of RB_SetupMultitexture.
=========================
*/
void RB_SetupMultitextureATI( shaderStage_t *stage, int arrayObject, int *offsets, int stride ) {
	int clientTmu;
	int serverTmu;
	int tmu;

	clientTmu = glState.currentClientTmu;
	RB_SetupClientTmuATI( glState.currentClientTmu, stride, stage, arrayObject, offsets );
	serverTmu = glState.currenttmu;
	RB_SetupTmu( glState.currenttmu, stage );
	for ( tmu = 0; tmu < glConfig.maxActiveTextures; tmu++ ) {
		if ( tmu != clientTmu ) {
			if ( stage->bundle[tmu].textureEnvMode )
				RB_EnableClientTmuATI( tmu, &stage->bundle[tmu], arrayObject, offsets[tmu], stride );
			else if ( ( ( 1 << tmu ) & glState.clientStateBits ) != 0 ) {
				if ( glState.currentClientTmu != tmu ) {
					qglClientActiveTextureARB( tmu + GL_TEXTURE0_ARB );
					glState.currentClientTmu = tmu;
				}
				qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
				glState.clientStateBits &= ~( 1 << tmu );
			}
		}
		if ( tmu != serverTmu )
			RB_SetupTmu( tmu, stage );
	}
	if ( stage->registerCombiners )
		RB_SetupRegisterCombiners( stage->registerCombiners );
	if ( stage->vertexProgram )
		RB_SetupVertexProgram( stage->vertexProgram );
	GL_BindFragmentShaderATI( stage->atiFragmentShader );
}

/*
====================
RB_EndMultitexture

Disable every texture unit above 0, return to unit 0 and restore GL_MODULATE.
====================
*/
void RB_EndMultitexture( void ) {
	int i;

	for ( i = 1; i < glConfig.maxActiveTextures; ++i ) {
		if ( ( glState.clientStateBits & ( GLS_CLIENT_TEXCOORD_ARRAY0 << i ) ) != 0 ) {
			if ( glState.currentClientTmu != i ) {
				qglClientActiveTextureARB( i + GL_TEXTURE0_ARB );
				glState.currentClientTmu = i;
			}
			qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
			glState.clientStateBits &= ~( 1 << i );
		}
		RB_DisableTMU( i );
	}
	if ( glState.currenttmu ) {
		qglActiveTextureARB( GL_TEXTURE0_ARB );
		glState.currenttmu = 0;
	}
	if ( glState.currentClientTmu ) {
		qglClientActiveTextureARB( GL_TEXTURE0_ARB );
		glState.currentClientTmu = 0;
	}
	if ( glState.texEnv[glState.currenttmu] != GL_MODULATE ) {
		glState.texEnv[glState.currenttmu] = GL_MODULATE;
		qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE );
	}
}

void RB_SetupStage( shaderStage_t *stage, int texCoordPointers, GLsizei stride ) {
	GL_State( stage->stateBits );
	RB_SetupMultitexture( stage, (GLvoid **)texCoordPointers, stride );
}

void RB_SetupStageATI( shaderStage_t *stage, int arrayObject, int offsets, int stride ) {
	GL_State( stage->stateBits );
	RB_SetupMultitextureATI( stage, arrayObject, (int *)offsets, stride );
}

#ifdef SINGLEPLAYER
extern fileHandle_t dxfFile;
extern cvar_t *com_dumpingdxf;

/*
=================
VectorRotate44

Transform a point by a 4x4 matrix, with the divide by w.
=================
*/
static void VectorRotate44( const float *in, const float *m, float *out ) {
	float tmp[4];
	float invW;

	tmp[0] = ( (float)( m[4] * in[1] ) + m[8] * in[2] ) + in[0] * m[0] + m[12];
	tmp[1] = ( m[1] * in[0] + m[5] * in[1] ) + m[9] * in[2] + m[13];
	tmp[2] = ( m[2] * in[0] + m[6] * in[1] ) + m[10] * in[2] + m[14];
	tmp[3] = ( m[3] * in[0] + m[7] * in[1] ) + m[11] * in[2] + m[15];
	invW = 1.0f / tmp[3];
	out[0] = invW * tmp[0];
	out[1] = invW * tmp[1];
	out[2] = invW * tmp[2];
}

/*
=================
DumpToDXFFile

Write the current surface's triangles to the DXF file as 3DFACEs in world
space, colored by entity (0 for the world).
=================
*/
static void DumpToDXFFile( shaderCommands_t *input ) {
	char  buffer[1024];
	float inverse[16];
	float world[3];
	float v[3];
	int   corner[4];
	int   color;
	int   i;
	int   j;

	if ( input->entity == &backEnd.entity2D || input->entity == &backEnd.debugEntity )
		return;
	if ( input->shader->flags & SHADER_SKY )
		return;
	if ( input->entity->e.renderfx & 0x1c )
		return;
	if ( input->entity->e.reType == RT_POLY || input->entity->e.reType == RT_SPRITE
		|| input->entity->e.reType == RT_SPLASH || input->entity->e.reType == RT_BEAM
		|| input->entity->e.reType == RT_RAIL_CORE || input->entity->e.reType == RT_RAIL_CORE_TAPER
		|| input->entity->e.reType == RT_RAIL_RINGS || input->entity->e.reType == RT_LIGHTNING )
		return;
	if ( input->vertexComponentCount == 4 )
		return;

	if ( input->entity == &tr.worldEntity )
		color = 0;
	else
		color = input->entity - backEnd.refdef.entities + 1;

	corner[0] = 2;
	corner[1] = 1;
	corner[2] = 0;
	corner[3] = 2;
	MatrixInverse44( backEnd.viewParms.world.modelMatrix, inverse );

	for ( i = 0; i < input->numIndexes; i += 3 ) {
		sprintf( buffer, "0\n3DFACE\n8\n1\n62\n%i\n", color );
		FS_Write( buffer, strlen( buffer ), dxfFile );
		for ( j = 0; j < 4; j++ ) {
			VectorCopy( &tess.xyz[3 * input->indexes[i + corner[j]]], v );
			VectorRotate44( v, backEnd.or.modelMatrix, world );
			VectorRotate44( world, inverse, v );
			sprintf( buffer, "1%i\n%f\n2%i\n%f\n3%i\n%f\n", j, v[0], j, v[1], j, v[2] );
			FS_Write( buffer, strlen( buffer ), dxfFile );
		}
	}
}
#endif
/*
=================
DrawTris

Re-draw the current surface's triangles with the r_showtris debug shader.
=================
*/
void DrawTris( shaderCommands_t *input ) {
	int             savedStageCount;
	shader_t       *savedShader;
	shaderStage_t **savedStages;

	if ( r_showtris->integer > 2
		|| ( input->entity != &backEnd.entity2D
			&& input->entity != &backEnd.debugEntity ) ) {
		savedShader     = tess.shader;
		savedStages     = tess.xstages;
		savedStageCount = tess.numPasses;
		tess.shader           = tr.showTrisShader;
		tess.xstages     = tr.showTrisShader->stages;
		tess.numPasses = tr.showTrisShader->numUnfoggedPasses;
		if ( ( r_showtris->integer & 1 ) != 0 )
			qglDepthRange( 0.0, 0.1f );
		tr.stageIteratorFunc( 0 );
		qglDepthRange( 0.0, 1.0 );
		tess.xstages     = savedStages;
		tess.shader           = savedShader;
		tess.numPasses = savedStageCount;
#ifdef SINGLEPLAYER
		if ( com_dumpingdxf->integer < 0 )
			DumpToDXFFile( input );
#endif
	}
}

/*
=================
DrawNormals

r_shownormals "white": draw the normal (and, when valid, tangent and
bitangent) at each vertex as colored lines.
=================
*/
void DrawNormals( shaderCommands_t *input ) {
	int    i;
	float *xyz;
	float  end[3];

	if ( !input->requiresVertexBasis )
		return;

	RB_BeginImmediateMode();
	qglDepthRange( 0.0, 0.999f );
	GL_Bind( tr.whiteImage );
	tr.debug.immediateColorR = -1;
	tr.debug.immediateColorG = -1;
	tr.debug.immediateColorB = -1;
	tr.debug.immediateColorA = -1;
	if ( !input->stageBitangentsValid || !input->stageTangentsValid )
		RB_CalcTangentSpace();
	if ( r_shownormals->integer == 1 )
		qglDepthRange( 0.0, 0.0 );
	GL_State( GLS_DEPTHMASK_TRUE | GLS_POLYMODE_LINE );
	tr.debug.immediateMode = GL_LINES;

	xyz = tess.xyz;
	for ( i = 0; i < input->numVertexes; i++ ) {
		if ( input->stageTangentsValid && input->stageBitangentsValid ) {
			tr.debug.immediateColorR = -1;
			tr.debug.immediateColorG = 127;
			tr.debug.immediateColorB = 127;
			tr.debug.immediateColorA = -1;
			RB_glVertex3fv( xyz );
			VectorMA( xyz, 2, &input->stageTangents[3 * i], end );
			RB_glVertex3fv( end );

			tr.debug.immediateColorR = 127;
			tr.debug.immediateColorG = -1;
			tr.debug.immediateColorB = 127;
			tr.debug.immediateColorA = -1;
			RB_glVertex3fv( xyz );
			VectorMA( xyz, 2, &input->stageBitangents[3 * i], end );
			RB_glVertex3fv( end );

			tr.debug.immediateColorR = 127;
			tr.debug.immediateColorG = 127;
			tr.debug.immediateColorB = -1;
			tr.debug.immediateColorA = -1;
		}

		RB_glVertex3fv( xyz );
		VectorMA( xyz, 2, &input->normal[3 * i], end );
		RB_glVertex3fv( end );

		if ( (unsigned char)i == 0xFF ) {               /* flush the immediate buffer every 256 verts */
			qglDrawArrays( tr.debug.immediateMode, 0, tr.debug.immediateVertexCount );
			tr.debug.immediateVertexCount = 0;
			tr.debug.immediateMode = GL_LINES;
		}
		xyz += tess.vertexComponentCount;
	}

	qglDrawArrays( tr.debug.immediateMode, 0, tr.debug.immediateVertexCount );
	tr.debug.immediateVertexCount = 0;
	tr.debug.immediateMode = 0;
	qglDepthRange( 0.0, 1.0 );
	tr.debug.immediateModeActive = 0;
	if ( !backEnd.projection2D && ( glState.glStateBits & GLS_FOG ) == 0 && r_fog->integer ) {
		int fogNum = glfogsettings[2].registered;
		if ( ( backEnd.refdef.rdflags & RDF_SKYBOXPORTAL ) == 0 )
			fogNum = glfogNum;
		if ( fogNum ) {
			qglEnable( GL_FOG );
			glState.glStateBits |= GLS_FOG;
		}
	}
	qglVertexPointer( 3, GL_FLOAT, 0, tess.xyz );
}

/*
====================
DrawColoredNormals

r_shownormals "color": draw each vertex normal as a line colored by the
normal direction.
====================
*/
void DrawColoredNormals( shaderCommands_t *input ) {
	int    i;
	const float *xyz;

	RB_BeginImmediateMode();
	GL_Bind( tr.whiteImage );
	tr.debug.immediateColorR = -1;
	tr.debug.immediateColorG = -1;
	tr.debug.immediateColorB = -1;
	tr.debug.immediateColorA = -1;
	GL_State( GLS_DEPTHMASK_TRUE | GLS_POLYMODE_LINE );
	tr.debug.immediateMode = GL_LINES;

	xyz = tess.xyz;
	for ( i = 0; i < input->numVertexes; i++ ) {
		float        r, g, b;
		float        end[3];

		b = ( (float)input->normal[3 * i + 6] + 1.0f ) * 0.5f;
		g = ( (float)input->normal[3 * i + 3] + 1.0f ) * 0.5f;
		r = ( (float)input->normal[3 * i + 0] + 1.0f ) * 0.5f;
		tr.debug.immediateColorR = (unsigned char)( r * 255.0f );
		tr.debug.immediateColorG = (unsigned char)( g * 255.0f );
		tr.debug.immediateColorB = (unsigned char)( b * 255.0f );
		tr.debug.immediateColorA = -1;

		RB_glVertex3fv( xyz );
		VectorMA( xyz, 2, &input->normal[3 * i], end );
		RB_glVertex3fv( end );

		xyz += tess.vertexComponentCount;
	}

	qglDrawArrays( tr.debug.immediateMode, 0, tr.debug.immediateVertexCount );
	tr.debug.immediateVertexCount = 0;
	tr.debug.immediateMode = 0;
	qglDepthRange( 0.0, 1.0 );
	tr.debug.immediateModeActive = 0;
	if ( !backEnd.projection2D && ( glState.glStateBits & GLS_FOG ) == 0 && r_fog->integer ) {
		int fogNum = glfogsettings[2].registered;
		if ( ( backEnd.refdef.rdflags & RDF_SKYBOXPORTAL ) == 0 )
			fogNum = glfogNum;
		if ( fogNum ) {
			qglEnable( GL_FOG );
			glState.glStateBits |= GLS_FOG;
		}
	}
	qglVertexPointer( 3, GL_FLOAT, 0, tess.xyz );
}

void RB_SelectStorageATI( int storageMode ) {
	if ( storageMode == 3 ) {
		qglVertexPointer( tess.vertexComponentCount, GL_FLOAT, 0, tess.xyz );
		qglNormalPointer( GL_FLOAT, 12, tess.normal );
		qglTexCoordPointer( 2, GL_FLOAT, 0, tess.svars.activeTexCoords[0] );
	}
}

void RB_SelectStorage( int storageMode ) {
	if ( storageMode != glState.currentStorageMode ) {
		if ( glConfig.NVVertexArrayRange ) {
			RB_SelectStorageNV( storageMode );
			glState.currentStorageMode = storageMode;
		} else {
			if ( glConfig.ATIVertexArrayObject )
				RB_SelectStorageATI( storageMode );
			glState.currentStorageMode = storageMode;
		}
	}
}


void RB_BeginSurface( shader_t *shader, int vertexComponentCount ) {
	tess.numIndexes = 0;
	tess.numVertexes = 0;
	tess.optimizedFirstVertex = 0;
	tess.optimizedVertexEnd = 0;
	tess.dlightBits = 0;

	tess.shader = shader;
	tess.xstages = shader->stages;
	tess.numPasses = shader->numUnfoggedPasses;
	tess.currentStageIteratorFunc = shader->optimalStageIteratorFunc;
	tess.entity = backEnd.currentEntity;
	tess.requiresVertexBasis = ( shader->needsFlags >> 1 ) & 1;
	tess.vertexComponentCount = vertexComponentCount;

	tess.stageBitangentsValid = 0;
	tess.stageTangentsValid = 0;
	tess.renderedIndexCount = 0;
	tess.renderedVertexCount = 0;

	tess.shaderTime = backEnd.refdef.floatTime - shader->timeOffset;

	if ( shader->clampTime != 0.0f
		&& tess.shaderTime >= shader->clampTime ) {
		tess.shaderTime = shader->clampTime;
	}
}

void DrawMultitextured( shaderStage_t *stage, GLsizei numIndexes, GLvoid *indexes ) {
	GL_State( stage->stateBits );
	if ( backEnd.viewParms.isPortal )
		qglPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
	RB_SetupMultitexture( stage, (GLvoid **)&tess.svars.activeTexCoords, 0 );
	R_DrawElements( numIndexes, indexes );
}


/*
======================
RB_BuildDlightArrays

The texture coordinates, colors and lit triangles of one light, for
ProjectDlightTexture.
======================
*/
int RB_BuildDlightArrays( float *texCoords, byte *colors, const dlight_t *dl, unsigned short *hitIndexes ) {
	int     i;
	int     numIndexes;
	float  *xyz;
	float  *tangent;
	float  *bitangent;
	float  *normal;
	vec3_t  origin;
	vec3_t  delta;
	vec3_t  dist;
	vec3_t  floatColor;
	float   radius;
	float   scale;
	float   modulate;
	char    clip;
	byte   clipBits[SHADER_MAX_VERTEXES];

	VectorCopy( dl->transformed, origin );
	radius = dl->radius;
	scale = 1.0f / radius;
	floatColor[0] = dl->color[0] * 255.0f;
	floatColor[1] = dl->color[1] * 255.0f;
	floatColor[2] = dl->color[2] * 255.0f;

	if ( r_dlightQuality->integer && tess.requiresVertexBasis ) {
		if ( !tess.stageBitangentsValid || !tess.stageTangentsValid ) {
			for ( i = 0; i < tess.numVertexes; i++ ) {
				RB_MakeNormalVectors( &tess.normal[3 * i], &tess.stageTangents[3 * i], &tess.stageBitangents[3 * i] );
			}
			tess.stageBitangentsValid = 1;
			tess.stageTangentsValid = 1;
		}
	}

	xyz = tess.xyz;
	for ( i = 0; i < tess.numVertexes; i++, texCoords += 2, colors += 4, xyz += tess.vertexComponentCount ) {
		if ( r_dlightQuality->integer && tess.requiresVertexBasis ) {
			tangent   = &tess.stageTangents[3 * i];
			bitangent = &tess.stageBitangents[3 * i];
			normal    = &tess.normal[3 * i];
			VectorSubtract( origin, xyz, delta );
			dist[0] = delta[2] * tangent[2] + delta[0] * tangent[0] + delta[1] * tangent[1];
			dist[1] = delta[2] * bitangent[2] + delta[1] * bitangent[1] + delta[0] * bitangent[0];
			dist[2] = delta[2] * normal[2] + delta[1] * normal[1] + delta[0] * normal[0];
		} else {
			VectorSubtract( origin, xyz, dist );
		}

		backEnd.pc.c_dlightVertexes++;

		texCoords[0] = 0.5f + dist[0] * scale;
		texCoords[1] = 0.5f + dist[1] * scale;

		clip = 0;
		if ( texCoords[0] < 0.0f )
			clip |= 1;
		else if ( texCoords[0] > 1.0f )
			clip |= 2;

		if ( texCoords[1] < 0.0f )
			clip |= 4;
		else if ( texCoords[1] > 1.0f )
			clip |= 8;

		/* modulate the strength based on the height and color */
		if ( dist[2] > radius ) {
			clip |= 0x10;
			modulate = 0.0f;
		} else if ( dist[2] < -radius ) {
			clip |= 0x20;
			modulate = 0.0f;
		} else {
			{
				/* absolute value */
				float f = dist[2];
				int   tmp = *(int *)&f & 0x7FFFFFFF;
				dist[2] = *(float *)&tmp;
			}
			if ( dist[2] < radius * 0.5f )
				modulate = 1.0f;
			else {
				modulate = ( radius - dist[2] ) * scale;
				modulate = modulate + modulate;
			}
		}

		clipBits[i] = clip;
		colors[0] = (byte)myftol( modulate * floatColor[0] );
		colors[1] = (byte)myftol( modulate * floatColor[1] );
		colors[2] = (byte)myftol( modulate * floatColor[2] );
		colors[3] = 0xFF;
	}

	/* build a list of triangles that need light */
	numIndexes = 0;
	for ( i = 0; i < tess.numIndexes; i += 3 ) {
		unsigned short a, b, c;

		a = tess.indexes[i];
		b = tess.indexes[i + 1];
		c = tess.indexes[i + 2];
		if ( clipBits[a] & clipBits[b] & clipBits[c] )
			continue;   /* not lighted */
		hitIndexes[numIndexes] = a;
		hitIndexes[numIndexes + 1] = b;
		hitIndexes[numIndexes + 2] = c;
		numIndexes += 3;
	}
	return numIndexes;
}

/* view-angle alpha, AGEN_DOT and up */
#define RB_VIEW_ANGLE_ALPHA( alphaGen ) \
{ \
	float        direction[3]; \
	float        localViewOrigin[3]; \
	const float *xyz; \
	const float *normal; \
	int          i; \
 \
	/* the local view origin */ \
	if ( backEnd.currentEntity == &tr.worldEntity ) \
	{ \
		localViewOrigin[0] = backEnd.viewParms.or.origin[0]; \
		localViewOrigin[1] = backEnd.viewParms.or.origin[1]; \
		localViewOrigin[2] = backEnd.viewParms.or.origin[2]; \
	} \
	else \
	{ \
		direction[0] = backEnd.viewParms.or.origin[0] - backEnd.currentEntity->e.origin[0]; \
		direction[1] = backEnd.viewParms.or.origin[1]    - backEnd.currentEntity->e.origin[1]; \
		direction[2] = backEnd.viewParms.or.origin[2]    - backEnd.currentEntity->e.origin[2]; \
		VectorRotate( direction, backEnd.currentEntity->e.axis, localViewOrigin ); \
	} \
 \
	xyz    = tess.xyz; \
	normal = tess.normal; \
	for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount, normal += 3 ) \
	{ \
		float  alpha; \
 \
		direction[0] = localViewOrigin[0] - xyz[0]; \
		direction[1] = localViewOrigin[1] - xyz[1]; \
		direction[2] = localViewOrigin[2] - xyz[2]; \
		VectorNormalizeFast( direction ); \
 \
		if ( alphaGen == AGEN_ONE_PLUS_DOT ) \
		{ \
			alpha = (float)( direction[0] * normal[0] ) + direction[2] * normal[2] \
						+ direction[1] * normal[1]; \
		} \
		else \
		{ \
			alpha = direction[2] * normal[2] + direction[0] * normal[0] \
						+ direction[1] * normal[1]; \
			if ( alphaGen == AGEN_NEGATIVE_DOT ) \
				alpha = -alpha; \
		} \
 \
		if ( alphaGen == AGEN_ONE_MINUS_DOT ) \
			tess.svars.colors[i][3] = (unsigned char)(int)( ( 1.0f - ClampPositiveFloat( alpha ) ) * 255.0f + 0.5f ); \
		else if ( alphaGen == AGEN_ONE_PLUS_DOT ) \
			tess.svars.colors[i][3] = (unsigned char)(int)( ( ClampNegativeFloat( alpha ) + 1.0f ) * 255.0f + 0.5f ); \
		else \
			tess.svars.colors[i][3] = (unsigned char)(int)( ClampPositiveFloat( alpha ) * 255.0f + 0.5f ); \
	} \
}

/*
==================
RB_ComputeColors
==================
*/
void RB_ComputeColors( shaderStage_t *stage ) {
	int          i;
	const float *xyz;

	switch ( stage->rgbGen ) {
		case CGEN_LIGHTING_AMBIENT:
		case CGEN_LIGHTING_DIFFUSE:
			if ( tr.world->lightIndexCount )
				memset( tess.svars.colors, 0xFF, 4 * tess.numVertexes );
			else
				RB_CalcDiffuseColor( (unsigned char *)tess.svars.colors );
			break;

		case CGEN_IDENTITY:
			memset( tess.svars.colors, 0xFF, 4 * tess.numVertexes );
			break;

		case CGEN_CONST:
			for ( i = 0; i < tess.numVertexes; i++ )
				*(int *)tess.svars.colors[i] = *(int *)stage->constantColor;
			break;

		case CGEN_VERTEX:
			if ( !tr.overbrightBits ) {
				memcpy( tess.svars.colors, tess.vertexColors, 4 * tess.numVertexes );
			} else {
				for ( i = 0; i < tess.numVertexes; i++ ) {
					tess.svars.colors[i][0] = (unsigned char)( tess.vertexColors[i][0] >> tr.overbrightBits );
					tess.svars.colors[i][1] = (unsigned char)( tess.vertexColors[i][1] >> tr.overbrightBits );
					tess.svars.colors[i][2] = (unsigned char)( tess.vertexColors[i][2] >> tr.overbrightBits );
					tess.svars.colors[i][3] = tess.vertexColors[i][3];
				}
			}
			break;

		case CGEN_EXACT_VERTEX:
			memcpy( tess.svars.colors, tess.vertexColors, 4 * tess.numVertexes );
			break;

		case CGEN_ONE_MINUS_VERTEX:
			if ( tr.identityLight == 1.0f ) {
				for ( i = 0; i < tess.numVertexes; i++ ) {
					tess.svars.colors[i][0] = (unsigned char)( 255 - tess.vertexColors[i][0] );
					tess.svars.colors[i][1] = (unsigned char)( 255 - tess.vertexColors[i][1] );
					tess.svars.colors[i][2] = (unsigned char)( 255 - tess.vertexColors[i][2] );
				}
			} else {
				for ( i = 0; i < tess.numVertexes; i++ ) {
					tess.svars.colors[i][0] = (unsigned char)(int)( (float)( 255 - tess.vertexColors[i][0] ) * tr.identityLight );
					tess.svars.colors[i][1] = (unsigned char)(int)( (float)( 255 - tess.vertexColors[i][1] ) * tr.identityLight );
					tess.svars.colors[i][2] = (unsigned char)(int)( (float)( 255 - tess.vertexColors[i][2] ) * tr.identityLight );
				}
			}
			break;

		case CGEN_WAVEFORM:
			RB_CalcWaveColor( (unsigned char *)tess.svars.colors, &stage->rgbWave );
			break;

		case CGEN_ENTITY:
			RB_CalcColorFromEntity( (unsigned char *)tess.svars.colors );
			break;

		case CGEN_ONE_MINUS_ENTITY:
			RB_CalcColorFromOneMinusEntity( (unsigned char *)tess.svars.colors );
			break;

		case CGEN_SURFACE_COUNT:
			if ( r_showtris->integer >= 5 )
				RB_ChooseSurfaceCountColor( tess.numIndexes, tess.svars.colors[0] );
			else
				*(int *)tess.svars.colors[0] = *(int *)stage->constantColor;
			for ( i = 1; i < tess.numVertexes; i++ )
				*(int *)tess.svars.colors[i] = *(int *)tess.svars.colors[0];
			break;

		default:
			memset( tess.svars.colors, tr.identityLightByte, 4 * tess.numVertexes );
			break;
	}

	switch ( stage->alphaGen ) {
		case AGEN_IDENTITY:
			if ( stage->rgbGen == CGEN_IDENTITY )
				return;
			if ( stage->rgbGen == CGEN_VERTEX && tr.identityLight == 1.0f )
				return;
			for ( i = 0; i < tess.numVertexes; i++ )
				tess.svars.colors[i][3] = 0xFF;
			return;

		case AGEN_CONST:
			if ( stage->rgbGen != CGEN_CONST ) {
				for ( i = 0; i < tess.numVertexes; i++ )
					tess.svars.colors[i][3] = stage->constantColor[3];
			}
			return;

		case AGEN_WAVEFORM:
			RB_CalcWaveAlpha( &stage->alphaWave, (unsigned char *)tess.svars.colors );
			return;

		case AGEN_LIGHTING_SPECULAR:
			RB_CalcSpecularAlpha( (unsigned char *)tess.svars.colors );
			return;

		case AGEN_ENTITY:
			RB_CalcAlphaFromEntity( (unsigned char *)tess.svars.colors );
			return;

		case AGEN_ONE_MINUS_ENTITY:
			RB_CalcAlphaFromOneMinusEntity( (unsigned char *)tess.svars.colors );
			return;

		case AGEN_VERTEX:
			if ( stage->rgbGen != CGEN_VERTEX ) {
				for ( i = 0; i < tess.numVertexes; i++ )
					tess.svars.colors[i][3] = tess.vertexColors[i][3];
			}
			return;

		case AGEN_ONE_MINUS_VERTEX:
			for ( i = 0; i < tess.numVertexes; i++ )
				tess.svars.colors[i][3] = (unsigned char)( 255 - tess.vertexColors[i][3] );
			return;

		case AGEN_PORTAL:
			xyz = tess.xyz;
			for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount ) {
				unsigned char value;
				double dx = (double)xyz[0] - backEnd.viewParms.or.origin[0];
				double dy = (double)xyz[1] - backEnd.viewParms.or.origin[1];
				double dz = (double)xyz[2] - backEnd.viewParms.or.origin[2];
				float alpha;

				alpha = (float)sqrt( dz * dz + dy * dy + dx * dx );
				alpha = alpha / tess.shader->portalRange;

				if ( alpha < 0.0f )
					value = 0;
				else if ( alpha > 1.0f )
					value = 0xFF;
				else
					value = (unsigned char)(int)( alpha * 255.0f );
				tess.svars.colors[i][3] = value;
			}
			return;

		case AGEN_DOT:
			RB_VIEW_ANGLE_ALPHA( AGEN_DOT )
			return;

		case AGEN_ONE_MINUS_DOT:
			RB_VIEW_ANGLE_ALPHA( AGEN_ONE_MINUS_DOT )
			return;

		case AGEN_ONE_PLUS_DOT:
			RB_VIEW_ANGLE_ALPHA( AGEN_ONE_PLUS_DOT )
			return;

		case AGEN_NEGATIVE_DOT:
			RB_VIEW_ANGLE_ALPHA( AGEN_NEGATIVE_DOT )
			return;

		default:
			return;
	}
}
#undef RB_VIEW_ANGLE_ALPHA

/*
=====================
RB_ComputeTexCoords

Generate the texture coordinates of each texture unit, then apply its modifiers.
=====================
*/
void RB_ComputeTexCoords( shaderStage_t *stage ) {
	int      tcGen;
	textureBundle_t *bundle;
	float   *generated;
	float  **active;
	int      i = 0;
	int      m;
	int      b;

	for ( b = 0; b < 8; b++ ) {
		generated = tess.svars.texcoords[b];
		active    = &tess.svars.activeTexCoords[b];
		*active   = generated;
		bundle    = &stage->bundle[b];
		tcGen   = bundle->tcGen;

		switch ( tcGen ) {
			case TCGEN_BAD:                                     /* stop */
				return;
			case TCGEN_IDENTITY:
				memset( generated, 0, 8 * tess.numVertexes );
				break;
			case TCGEN_TEXTURE:                                     /* base coords */
				if ( setArraysOnce || bundle->numTexMods ) {
					memcpy( generated, tess.texCoords[0], 8 * tess.numVertexes );
				} else {
					*active = tess.texCoords[0];
				}
				break;
			case TCGEN_LIGHTMAP:                                     /* lightmap coords */
				if ( setArraysOnce || bundle->numTexMods ) {
					memcpy( generated, tess.texCoords[1], 8 * tess.numVertexes );
				} else {
					*active = tess.texCoords[1];
				}
				break;
			case TCGEN_VECTOR:
			{
				const float *xyz = tess.xyz;
				for ( i = 0; i < tess.numVertexes; i++, xyz += tess.vertexComponentCount ) {
					(*active)[2 * i + 0] = ( ( ( DotProduct( xyz, bundle->tcGenVectors[0] ) ) ) );
					(*active)[2 * i + 1] = DotProduct( xyz, bundle->tcGenVectors[1] );
				}
				break;
			}
			case TCGEN_ENVIRONMENT_MAPPED:
				RB_CalcEnvironmentTexCoords( generated );
				break;
			case TCGEN_NORMAL:                                     /* normals */
				if ( !bundle->numTexMods ) {
					*active = tess.normal;
				} else {
					memcpy( generated, tess.normal, tess.numVertexes * sizeof( vec3_t ) );
				}
				break;
			case TCGEN_TANGENT:                                     /* tangents */
				if ( !tess.stageTangentsValid )
					RB_CalcTangentSpace();
				if ( !bundle->numTexMods ) {
					*active = tess.stageTangents;
				} else {
					memcpy( *active, tess.stageTangents, tess.numVertexes * sizeof( vec3_t ) );
				}
				break;
			case TCGEN_BINORMAL:                                     /* bitangents */
				if ( !tess.stageBitangentsValid )
					RB_CalcTangentSpace();
				if ( !bundle->numTexMods ) {
					*active = tess.stageBitangents;
				} else {
					memcpy( *active, tess.stageBitangents, tess.numVertexes * sizeof( vec3_t ) );
				}
				break;
			case TCGEN_TBN_X:
				RB_CalcCubeMapTbnTexCoords( generated, 0 );
				break;
			case TCGEN_TBN_Y:
				RB_CalcCubeMapTbnTexCoords( generated, 1 );
				break;
			case TCGEN_TBN_Z:
				RB_CalcCubeMapTbnTexCoords( generated, 2 );
				break;
			case TCGEN_VERTEX_TO_EYE:
				RB_CalcCubeMapVertexToEyeTexCoords( generated );
				break;
			case TCGEN_EYE_TO_VERTEX:
				RB_CalcCubeMapEyeToVertexTexCoords( generated );
				break;
			case TCGEN_REFLECTION:
				RB_CalcCubeMapReflectionTexCoords( generated );
				break;
			case TCGEN_LIGHT_VECTOR:
				RB_CalcCubeMapLightVectorTexCoords( generated );
				break;
			case TCGEN_LIGHT_HALF_ANGLE:
				RB_CalcCubeMapLightHalfAngleTexCoords( generated );
				break;
			case TCGEN_SUN_HALF_ANGLE:
				RB_CalcCubeMapSunHalfAngleTexCoords( generated );
				break;
			case TCGEN_NV_DOT_REFLECT_CUBE_1:
				RB_CalcCubeMapDot3ReflectTexCoords( (float *)generated, 0 );
				break;
			case TCGEN_NV_DOT_REFLECT_CUBE_2:
				RB_CalcCubeMapDot3ReflectTexCoords( (float *)generated, 1 );
				break;
			case TCGEN_NV_DOT_REFLECT_CUBE_3:
				RB_CalcCubeMapDot3ReflectTexCoords( (float *)generated, 2 );
				break;
			default:
				break;
		}

		/* apply this unit's texture-coordinate modifiers */
		for ( m=0;m<bundle->numTexMods;++m ) {
			switch ( bundle->texMods[m].type ) {
				case TMOD_NONE:
					m = 4;       /* break out of for loop */
					break;
				case TMOD_SWAP:
					RB_CalcSwapTexCoords( *active );
					break;
				case TMOD_TURBULENT:
					RB_CalcTurbulentTexCoords( *active, &bundle->texMods[m].wave );
					break;
				case TMOD_ENTITY_TRANSLATE:
					RB_CalcScrollTexCoords( backEnd.currentEntity->e.shaderTexCoord, *active );
					break;
				case TMOD_SCROLL:
					RB_CalcScrollTexCoords( bundle->texMods[m].scroll, *active );
					break;
				case TMOD_SCALE:
					RB_CalcScaleTexCoords( bundle->texMods[m].scale, *active );
					break;
				case TMOD_STRETCH:
					RB_CalcStretchTexCoords( &bundle->texMods[m].wave, *active );
					break;
				case TMOD_TRANSFORM:
					RB_CalcTransformTexCoords( &bundle->texMods[m], *active );
					break;
				case TMOD_ROTATE:
					RB_CalcRotateTexCoords( bundle->texMods[m].rotateSpeed, *active );
					break;
				case TMOD_NEGATE:                                   /* negate all coords */
				{
					float *st = *active;
					int    n  = 3 * tess.numVertexes;
					while ( n-- > 0 ) {
						*st = -*st;
						st++;
					}
					break;
				}
				case TMOD_BUMPMAP_FRAME:
					RB_CalcCubeMapBumpmapFrameTexCoords( *active );
					break;
				default:
					ri.Error( ERR_DROP, "\x15" "ERROR: unknown texmod '%d' in shader '%s'\n", bundle->texMods[m].type, tess.shader->name );
					break;
			}
		}
	}
	return;
}


/*
===================
RB_SetIteratorFog

Set up (or disable) the fixed-function GL fog for the current view / surface.
===================
*/
void RB_SetIteratorFog( void ) {
	if ( backEnd.refdef.rdflags & RDF_NOWORLDMODEL ) {
		R_FogOff();
		return;
	}

	if ( backEnd.refdef.rdflags & RDF_DRAWINGSKY ) {
		if ( glfogsettings[1].registered )
			R_Fog( &glfogsettings[1] );
		else
			R_FogOff();
		return;
	}

	if ( drawskyboxportal && ( backEnd.refdef.rdflags & RDF_SKYBOXPORTAL ) ) {
		if ( glfogsettings[2].registered )
			R_Fog( &glfogsettings[2] );
		else
			R_FogOff();
	} else {
		if ( glfogNum > 0 )
			R_Fog( &glfogsettings[5] );
		else
			R_FogOff();
	}
}

/*
=======================
RB_SingleStageGeneric

Compute colors and texcoords for one shader stage and draw it, either
through the multitexture collapse path or as a single textured pass.
=======================
*/
void RB_SingleStageGeneric( shaderStage_t *stage, GLsizei numIndexes, GLvoid *indexes ) {
	vertexProgram_t *program;
	int     fragmentShader;

	RB_ComputeColors( stage );
	RB_ComputeTexCoords( stage );

	if ( !setArraysOnce ) {
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
			qglEnableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
		}
		qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.svars.colors );
	}

	if ( stage->bundle[1].image[0] ) {                       /* multitexture collapse */
		GL_State( stage->stateBits );
		if ( backEnd.viewParms.isPortal )
			qglPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
		RB_SetupMultitexture( stage, (GLvoid **)&tess.svars.activeTexCoords, 0 );
		R_DrawElements( numIndexes, indexes );
	} else {
		if ( !setArraysOnce )
			qglTexCoordPointer( stage->bundle[0].texCoordComponentCount, GL_FLOAT, 0, tess.svars.activeTexCoords[0] );

		if ( ( tess.shader->stages[0]->stateBits & GLS_LIGHTING ) != 0
			&& r_debugEntLight->integer )
			GL_Bind( tr.whiteImage );
		else
			GL_Bind( RB_GetAnimatedImage( glState.currenttmu, &stage->bundle[0] ) );
		GL_State( stage->stateBits );
		if ( stage->registerCombiners )
			RB_SetupRegisterCombiners( stage->registerCombiners );
		program = stage->vertexProgram;
		if ( program )
			RB_SetupVertexProgram( program );
		fragmentShader = stage->atiFragmentShader;
		if ( fragmentShader != glState.boundFragmentShader ) {
			qglBindFragmentShaderATI( fragmentShader );
			glState.boundFragmentShader = fragmentShader;
		}
		R_DrawElements( numIndexes, indexes );
	}
}

/*
======================
ProjectDlightTexture

Perform dynamic lighting with another rendering pass
======================
*/
void ProjectDlightTexture( void ) {
	int      dlightIndex;
	dlight_t *dlight;
	GLsizei  hitCount;
	int      stageIndex;
	shaderStage_t *stage;
	shaderStage_t *dlightStage;
	unsigned short hitIndexes[49152];       /* projected index scratch */


	if ( !backEnd.refdef.num_dlights )
		return;

	RB_EndMultitexture();

	for ( dlightIndex = 0; dlightIndex < backEnd.refdef.num_dlights; dlightIndex++ ) {
		if ( ( ( 1 << dlightIndex ) & tess.dlightBits ) != 0 ) {
			dlight   = &backEnd.refdef.dlights[dlightIndex];
			hitCount = RB_BuildDlightArrays( tess.texCoords[1], (byte *)tess.vertexColors,
			                                 &backEnd.refdef.dlights[dlightIndex],
			                                 hitIndexes );
			if ( hitCount ) {
				if ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) {
					backEnd.currentDlight = dlight;
					for ( stageIndex = 0; stageIndex < 8; stageIndex++ ) {
						stage = tess.xstages[stageIndex];
						if ( !stage )
							break;
						if ( stage->flags & SHADER_STAGE_PER_LIGHT )
							RB_SingleStageGeneric( stage, hitCount, hitIndexes );
					}
				} else {
					dlightStage = tr.dlightShader->stages[0];
					if ( dlightStage )
						RB_SingleStageGeneric( dlightStage, hitCount, hitIndexes );
				}
			}
		}
	}
	return;
}

void RB_IterateStagesGeneric( shaderCommands_t *input ) {
	int   i;
	shaderStage_t *stage;

	RB_EndMultitexture();

	for ( i = 0; i < 8; i++ ) {
		stage = tess.xstages[i];
		if ( !stage )
			break;

		if ( !( stage->flags & SHADER_STAGE_PER_LIGHT ) ) {
			RB_SingleStageGeneric( stage, tess.numIndexes, tess.indexes );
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
RB_StageIteratorGeneric

portalPass draws only the dlights.
=========================
*/
void RB_StageIteratorGeneric( int portalPass ) {
	int     needsNormals;
	char   *logText;
	trRefEntity_t *entity;
	int     lightCount;
	int     lightIndex;
	int     stageIndex;
	shaderStage_t *stage;

	if ( tess.numPasses <= 0 )
		return;
	if ( portalPass ) {
		if ( !tess.dlightBits )
			return;
	}

	RB_DeformTessGeometry();
	needsNormals = ( tess.shader->needsFlags >> 8 ) & 1;      /* shader needs normals */
	if ( r_logFile->integer ) {
		logText = va( "--- RB_StageIteratorGeneric( %s ) ---\n", tess.shader->name );
		GLimp_LogComment( logText );
	}
	RB_EndMultitexture();
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );

	if ( tess.numPasses > 1
		|| tess.shader->stages[0]->bundle[1].textureEnvMode ) {    /* collapsed multitexture */
		if ( needsNormals )
			GL_ClientState( GLS_CLIENT_NORMAL_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
		else
			GL_ClientState( GLS_CLIENT_VERTEX_ARRAY );
	} else {
		setArraysOnce = 1;
		if ( needsNormals )
			GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_COLOR_ARRAY | GLS_CLIENT_NORMAL_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
		else
			GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_COLOR_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
		qglColorPointer( 4, GL_UNSIGNED_BYTE, 0, tess.svars.colors );
		qglTexCoordPointer( tess.shader->stages[0]->bundle[0].texCoordComponentCount, GL_FLOAT, 0,
		                   &tess.svars.texcoords );
	}
	if ( needsNormals )
		qglNormalPointer( GL_FLOAT, 12, tess.normal );

	qglVertexPointer( tess.vertexComponentCount, GL_FLOAT, 0, tess.xyz );
	if ( qglLockArraysEXT )
		qglLockArraysEXT( 0, tess.numVertexes );
	if ( !setArraysOnce ) {
		if ( needsNormals )
			GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_COLOR_ARRAY | GLS_CLIENT_NORMAL_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
		else
			GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_COLOR_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
	}
	if ( !portalPass )
		RB_IterateStagesGeneric( &tess );

	if ( tess.dlightBits
		&& tess.shader->sort <= 5.0f                       /* SS_OPAQUE */
		&& ( tess.shader->surfaceFlags & 0x20004 ) == 0 ) { /* neither SURF_NODLIGHT nor SURF_SKY */
		ProjectDlightTexture();
	} else {
		if ( tess.shader->lightingFlags & SHADER_LIGHTING_PER_ENTITY ) {
			entity = backEnd.currentEntity;
			if ( entity ) {
				lightCount = entity->lightCount;
				if ( lightCount ) {
					for ( lightIndex = 0; lightIndex < lightCount; lightIndex++ ) {
						backEnd.currentDlight = entity->lights[lightIndex].light;
						if ( backEnd.currentDlight->type != R_LIGHT_TYPE_DIFFUSE_SUN ) {
							backEnd.currentLightScale = entity->lights[lightIndex].scale;
							for ( stageIndex = 0; stageIndex < 8; stageIndex++ ) {
								stage = tess.xstages[stageIndex];
								if ( !stage )
									break;
								if ( stage->flags & SHADER_STAGE_PER_LIGHT ) {
									RB_SingleStageGeneric( stage, tess.numIndexes, tess.indexes );
									entity = backEnd.currentEntity;
								}
							}
						}
						lightCount = entity->lightCount;
					}
					backEnd.currentDlight = 0;
				}
			}
		}
	}

	if ( qglUnlockArraysEXT )
		qglUnlockArraysEXT();
	setArraysOnce = 0;
	return;
}

/*
================================
RB_EndSurface_OptimizedGeneric

Draw an optimized (pre-tessellated) surface from its static vertex buffer
with the generic (client-array) backend, then the r_showtris overlay.
================================
*/
void RB_EndSurface_OptimizedGeneric( void ) {
	int     i;
	shaderStage_t *stage;
	int     showtris;
	shaderStage_t *trisStage;
	unsigned int  vertexArrays[9];

	if ( r_lightmap->integer ) {
		if ( glState.texEnv[glState.currenttmu] != GL_REPLACE ) {
			glState.texEnv[glState.currenttmu] = GL_REPLACE;
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE );
		}
	} else {
		GL_TexEnv( tess.shader->stages[0]->bundle[1].textureEnvMode );
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
		qglEnableClientState( GL_COLOR_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}
	qglColorPointer( 4, GL_UNSIGNED_BYTE, 32, (const GLvoid *)( tess.shader->optimizedVertexStorage + 16 ) );
	qglVertexPointer( 3, GL_FLOAT, 32, (const GLvoid *)( tess.shader->optimizedVertexStorage + 20 ) );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	vertexArrays[0] = tess.shader->optimizedVertexStorage;
	vertexArrays[1] = vertexArrays[0] + 8;
	for ( i = 0; i < tess.numPasses; ++i ) {
		stage = tess.xstages[i];
		if ( !( stage->flags & SHADER_STAGE_PER_LIGHT ) ) {
			GL_State( stage->stateBits );
			RB_SetupMultitexture( stage, (GLvoid **)vertexArrays, 32 );
			if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			} else {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			}
		}
	}
	showtris = r_showtris->integer;
	if ( showtris ) {
		if ( ( showtris & 1 ) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_Cull( tr.showTrisShader->cullType );
		trisStage = tr.showTrisShader->stages[0];
		GL_State( trisStage->stateBits );
		RB_SetupMultitexture( trisStage, (GLvoid **)vertexArrays, 32 );
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) != 0 ) {
			qglDisableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits &= ~GLS_CLIENT_COLOR_ARRAY;
		}
		if ( r_showtris->integer >= 5 ) {
			RB_SetSurfaceCountColor( tess.renderedIndexCount );
		} else {
			qglColor3f( 0.0f, tr.identityLight, 0.0f );
		}
		if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		} else {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		}
		qglDepthRange( 0.0, 1.0 );
	}
	GLimp_LogComment( "----------\n" );
}

/*
============================
RB_EndSurface_OptimizedARB

ARB vertex-buffer-object variant of RB_EndSurface_OptimizedGeneric.
============================
*/
void RB_EndSurface_OptimizedARB( void ) {
	char   *logText;
	int     i;
	shaderStage_t *stage;
	int     showtris;
	shaderStage_t *trisStage;
	unsigned int  vertexArrays[9];

	if ( r_logFile->integer ) {
		logText = va( "--- RB_SurfaceOptimizedARB( %s ) ---\n", tess.shader->name );
		GLimp_LogComment( logText );
	}
	if ( r_lightmap->integer ) {
		if ( glState.texEnv[glState.currenttmu] != GL_REPLACE ) {
			glState.texEnv[glState.currenttmu] = GL_REPLACE;
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE );
		}
	} else {
		GL_TexEnv( tess.shader->stages[0]->bundle[1].textureEnvMode );
	}
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, tess.shader->optimizedVertexStorage );
	if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
		qglEnableClientState( GL_COLOR_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}
	qglColorPointer( 4, GL_UNSIGNED_BYTE, 32, (const GLvoid *)0x10 );
	qglVertexPointer( 3, GL_FLOAT, 32, (const GLvoid *)0x14 );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	vertexArrays[0] = 0;
	vertexArrays[1] = 8;
	for ( i = 0; i < tess.numPasses; ++i ) {
		stage = tess.xstages[i];
		if ( !( stage->flags & SHADER_STAGE_PER_LIGHT ) ) {
			GL_State( stage->stateBits );
			RB_SetupMultitexture( stage, (GLvoid **)vertexArrays, 32 );
			if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			} else {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			}
		}
	}
	showtris = r_showtris->integer;
	if ( showtris ) {
		if ( ( showtris & 1 ) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_Cull( tr.showTrisShader->cullType );
		trisStage = tr.showTrisShader->stages[0];
		GL_State( trisStage->stateBits );
		RB_SetupMultitexture( trisStage, (GLvoid **)vertexArrays, 32 );
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) != 0 ) {
			qglDisableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits &= ~GLS_CLIENT_COLOR_ARRAY;
		}
		if ( r_showtris->integer >= 5 ) {
			RB_SetSurfaceCountColor( tess.renderedIndexCount );
		} else {
			qglColor3f( 0.0f, tr.identityLight, 0.0f );
		}
		if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		} else {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		}
		qglDepthRange( 0.0, 1.0 );
	}
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
	GLimp_LogComment( "----------\n" );
}

/*
============================
RB_EndSurface_OptimizedATI

ATI array-object variant of RB_EndSurface_OptimizedGeneric.
============================
*/
void RB_EndSurface_OptimizedATI( void ) {
	int     storage;
	int     base;
	int     i;
	shaderStage_t *stage;
	int     showtris;
	shaderStage_t *trisStage;
	unsigned int  vertexArrays[9];

	storage = tess.shader->optimizedVertexStorage;
	base    = tess.shader->optimizedVertexStorageOffset;
	if ( r_lightmap->integer ) {
		if ( glState.texEnv[glState.currenttmu] != GL_REPLACE ) {
			glState.texEnv[glState.currenttmu] = GL_REPLACE;
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE );
		}
	} else {
		GL_TexEnv( tess.shader->stages[0]->bundle[1].textureEnvMode );
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
		qglEnableClientState( GL_COLOR_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}
	qglArrayObjectATI( GL_COLOR_ARRAY, 4, GL_UNSIGNED_BYTE, 32, storage, base + 16 );
	qglArrayObjectATI( GL_VERTEX_ARRAY, 3, GL_FLOAT, 32, storage, base + 20 );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	vertexArrays[0] = base;
	vertexArrays[1] = base + 8;
	for ( i = 0; i < tess.numPasses; ++i ) {
		stage = tess.xstages[i];
		if ( !( stage->flags & SHADER_STAGE_PER_LIGHT ) ) {
			GL_State( stage->stateBits );
			RB_SetupMultitextureATI( stage, storage, (int *)vertexArrays, 32 );
			if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			} else {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			}
		}
	}
	showtris = r_showtris->integer;
	if ( showtris ) {
		if ( ( showtris & 1 ) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_Cull( tr.showTrisShader->cullType );
		trisStage = tr.showTrisShader->stages[0];
		GL_State( trisStage->stateBits );
		RB_SetupMultitextureATI( trisStage, storage, (int *)vertexArrays, 32 );
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) != 0 ) {
			qglDisableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits &= ~GLS_CLIENT_COLOR_ARRAY;
		}
		if ( r_showtris->integer >= 5 ) {
			RB_SetSurfaceCountColor( tess.renderedIndexCount );
		} else {
			qglColor3f( 0.0f, tr.identityLight, 0.0f );
		}
		if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		} else {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		}
		qglDepthRange( 0.0, 1.0 );
	}
	GLimp_LogComment( "----------\n" );
}

/*
===========================
RB_EndSurface_OptimizedNV

NV variant of RB_EndSurface_OptimizedGeneric.
===========================
*/
void RB_EndSurface_OptimizedNV( void ) {
	char   *logText;
	int     i;
	shaderStage_t *stage;
	int     showtris;
	shaderStage_t *trisStage;
	unsigned int  vertexArrays[9];

	if ( r_logFile->integer ) {
		logText = va( "--- RB_SurfaceOptimizedNV( %s ) ---\n", tess.shader->name );
		GLimp_LogComment( logText );
	}
	if ( r_lightmap->integer ) {
		if ( glState.texEnv[glState.currenttmu] != GL_REPLACE ) {
			glState.texEnv[glState.currenttmu] = GL_REPLACE;
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE );
		}
	} else {
		GL_TexEnv( tess.shader->stages[0]->bundle[1].textureEnvMode );
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
		qglEnableClientState( GL_COLOR_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}
	qglColorPointer( 4, GL_UNSIGNED_BYTE, 32, (const GLvoid *)( tess.shader->optimizedVertexStorage + 16 ) );
	qglVertexPointer( 3, GL_FLOAT, 32, (const GLvoid *)( tess.shader->optimizedVertexStorage + 20 ) );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	vertexArrays[0] = tess.shader->optimizedVertexStorage;
	vertexArrays[1] = vertexArrays[0] + 8;
	for ( i = 0; i < tess.numPasses; ++i ) {
		stage = tess.xstages[i];
		if ( !( stage->flags & SHADER_STAGE_PER_LIGHT ) ) {
			GL_State( stage->stateBits );
			RB_SetupMultitexture( stage, (GLvoid **)vertexArrays, 32 );
			if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			} else {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			}
		}
	}
	showtris = r_showtris->integer;
	if ( showtris ) {
		if ( ( showtris & 1 ) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_Cull( tr.showTrisShader->cullType );
		trisStage = tr.showTrisShader->stages[0];
		GL_State( trisStage->stateBits );
		RB_SetupMultitexture( trisStage, (GLvoid **)vertexArrays, 32 );
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) != 0 ) {
			qglDisableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits &= ~GLS_CLIENT_COLOR_ARRAY;
		}
		if ( r_showtris->integer >= 5 ) {
			RB_SetSurfaceCountColor( tess.renderedIndexCount );
		} else {
			qglColor3f( 0.0f, tr.identityLight, 0.0f );
		}
		if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		} else {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		}
		qglDepthRange( 0.0, 1.0 );
	}
	GLimp_LogComment( "----------\n" );
}

/*
========================================
RB_EndSurface_CachedStaticModelGeneric

Draw a cached static-model surface with the generic backend.
========================================
*/
void RB_EndSurface_CachedStaticModelGeneric( void ) {
	int     i;
	shaderStage_t *stage;
	int     showtris;
	shaderStage_t *trisStage;
	float   trisGrey;
	unsigned int  vertexArrays[9];

	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
		qglEnableClientState( GL_COLOR_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}
	qglColorPointer( 4, GL_UNSIGNED_BYTE, 24, (const GLvoid *)( tr.cachedStaticModelStorage + 8 ) );
	qglVertexPointer( 3, GL_FLOAT, 24, (const GLvoid *)( tr.cachedStaticModelStorage + 12 ) );
	vertexArrays[0] = tr.cachedStaticModelStorage;
	for ( i = 0; i < tess.numPasses; ++i ) {
		stage = tess.xstages[i];
		if ( !( stage->flags & SHADER_STAGE_PER_LIGHT ) ) {
			GL_State( stage->stateBits );
			RB_SetupMultitexture( stage, (GLvoid **)vertexArrays, 24 );
			if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			} else {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			}
		}
	}
	showtris = r_showtris->integer;
	if ( showtris ) {
		if ( ( showtris & 1 ) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_Cull( tr.showTrisShader->cullType );
		trisStage = tr.showTrisShader->stages[0];
		GL_State( trisStage->stateBits );
		RB_SetupMultitexture( trisStage, (GLvoid **)vertexArrays, 24 );
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) != 0 ) {
			qglDisableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits &= ~GLS_CLIENT_COLOR_ARRAY;
		}
		if ( r_showtris->integer >= 5 ) {
			RB_SetSurfaceCountColor( tess.renderedIndexCount );
		} else {
			trisGrey = tr.identityLight * 0.5f;
			qglColor3f( trisGrey, tr.identityLight, tr.identityLight );
		}
		if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		} else {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		}
		qglDepthRange( 0.0, 1.0 );
	}
	GLimp_LogComment( "----------\n" );
}

/*
====================================
RB_EndSurface_CachedStaticModelARB

ARB VBO variant of RB_EndSurface_CachedStaticModelGeneric.
====================================
*/
void RB_EndSurface_CachedStaticModelARB( void ) {
	int     i;
	shaderStage_t *stage;
	int     showtris;
	shaderStage_t *trisStage;
	float   trisGrey;
	unsigned int  vertexArrays[9];

	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, tr.cachedStaticModelStorage );
	if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
		qglEnableClientState( GL_COLOR_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}
	qglColorPointer( 4, GL_UNSIGNED_BYTE, 24, (const GLvoid *)8 );
	qglVertexPointer( 3, GL_FLOAT, 24, (const GLvoid *)0xC );
	vertexArrays[0] = 0;
	for ( i = 0; i < tess.numPasses; ++i ) {
		stage = tess.xstages[i];
		if ( !( stage->flags & SHADER_STAGE_PER_LIGHT ) ) {
			GL_State( stage->stateBits );
			RB_SetupMultitexture( stage, (GLvoid **)vertexArrays, 24 );
			if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			} else {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			}
		}
	}
	showtris = r_showtris->integer;
	if ( showtris ) {
		if ( ( showtris & 1 ) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_Cull( tr.showTrisShader->cullType );
		trisStage = tr.showTrisShader->stages[0];
		GL_State( trisStage->stateBits );
		RB_SetupMultitexture( trisStage, (GLvoid **)vertexArrays, 24 );
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) != 0 ) {
			qglDisableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits &= ~GLS_CLIENT_COLOR_ARRAY;
		}
		if ( r_showtris->integer >= 5 ) {
			RB_SetSurfaceCountColor( tess.renderedIndexCount );
		} else {
			trisGrey = tr.identityLight * 0.5f;
			qglColor3f( trisGrey, tr.identityLight, tr.identityLight );
		}
		if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		} else {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		}
		qglDepthRange( 0.0, 1.0 );
	}
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
	GLimp_LogComment( "----------\n" );
}

/*
====================================
RB_EndSurface_CachedStaticModelATI

ATI array-object variant of RB_EndSurface_CachedStaticModelGeneric.
====================================
*/
void RB_EndSurface_CachedStaticModelATI( void ) {
	int     storage;
	int     base;
	int     i;
	shaderStage_t *stage;
	int     showtris;
	shaderStage_t *trisStage;
	float   trisGrey;
	unsigned int  vertexArrays[9];

	storage = tr.cachedStaticModelStorage;
	base    = tr.cachedStaticModelStorageOffset;
	if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
		qglEnableClientState( GL_COLOR_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}
	qglArrayObjectATI( GL_COLOR_ARRAY, 4, GL_UNSIGNED_BYTE, 24, storage, base + 8 );
	qglArrayObjectATI( GL_VERTEX_ARRAY, 3, GL_FLOAT, 24, storage, base + 12 );
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	vertexArrays[0] = base;
	for ( i = 0; i < tess.numPasses; ++i ) {
		stage = tess.xstages[i];
		if ( !( stage->flags & SHADER_STAGE_PER_LIGHT ) ) {
			GL_State( stage->stateBits );
			RB_SetupMultitextureATI( stage, storage, (int *)vertexArrays, 24 );
			if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			} else {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			}
		}
	}
	showtris = r_showtris->integer;
	if ( showtris ) {
		if ( ( showtris & 1 ) != 0 )
			qglDepthRange( 0.0, 0.1f );
		trisStage = tr.showTrisShader->stages[0];
		GL_State( trisStage->stateBits );
		RB_SetupMultitextureATI( trisStage, storage, (int *)vertexArrays, 24 );
		if ( r_showtris->integer >= 5 ) {
			RB_SetSurfaceCountColor( tess.renderedIndexCount );
		} else {
			trisGrey = tr.identityLight * 0.5f;
			qglColor3f( trisGrey, tr.identityLight, tr.identityLight );
		}
		if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		} else {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		}
		qglDepthRange( 0.0, 1.0 );
	}
}

/*
===================================
RB_EndSurface_CachedStaticModelNV

NV variant of RB_EndSurface_CachedStaticModelGeneric.
===================================
*/
void RB_EndSurface_CachedStaticModelNV( void ) {
	int     i;
	shaderStage_t *stage;
	int     showtris;
	shaderStage_t *trisStage;
	float   trisGrey;
	unsigned int  vertexArrays[9];

	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) == 0 ) {
		qglEnableClientState( GL_COLOR_ARRAY );
		glState.clientStateBits |= GLS_CLIENT_COLOR_ARRAY;
	}
	if ( ( glState.clientStateBits & GLS_CLIENT_NORMAL_ARRAY ) != 0 ) {
		qglDisableClientState( GL_NORMAL_ARRAY );
		glState.clientStateBits &= ~GLS_CLIENT_NORMAL_ARRAY;
	}
	qglColorPointer( 4, GL_UNSIGNED_BYTE, 24, (const GLvoid *)( tr.cachedStaticModelStorage + 8 ) );
	qglVertexPointer( 3, GL_FLOAT, 24, (const GLvoid *)( tr.cachedStaticModelStorage + 12 ) );
	vertexArrays[0] = tr.cachedStaticModelStorage;
	for ( i = 0; i < tess.numPasses; ++i ) {
		stage = tess.xstages[i];
		if ( !( stage->flags & SHADER_STAGE_PER_LIGHT ) ) {
			GL_State( stage->stateBits );
			RB_SetupMultitexture( stage, (GLvoid **)vertexArrays, 24 );
			if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			} else {
				backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
				++backEnd.pc.c_drawCalls;
				qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
			}
		}
	}
	showtris = r_showtris->integer;
	if ( showtris ) {
		if ( ( showtris & 1 ) != 0 )
			qglDepthRange( 0.0, 0.1f );
		GL_Cull( tr.showTrisShader->cullType );
		trisStage = tr.showTrisShader->stages[0];
		GL_State( trisStage->stateBits );
		RB_SetupMultitexture( trisStage, (GLvoid **)vertexArrays, 24 );
		if ( ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) != 0 ) {
			qglDisableClientState( GL_COLOR_ARRAY );
			glState.clientStateBits &= ~GLS_CLIENT_COLOR_ARRAY;
		}
		if ( r_showtris->integer >= 5 ) {
			RB_SetSurfaceCountColor( tess.renderedIndexCount );
		} else {
			trisGrey = tr.identityLight * 0.5f;
			qglColor3f( trisGrey, tr.identityLight, tr.identityLight );
		}
		if ( qglDrawRangeElementsEXT && tess.optimizedVertexEnd ) {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawRangeElementsEXT( GL_TRIANGLES, tess.optimizedFirstVertex, tess.optimizedVertexEnd, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		} else {
			backEnd.pc.c_totalIndexes += tess.renderedIndexCount;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, tess.renderedIndexCount, GL_UNSIGNED_SHORT, &tess.optimizedIndexes );
		}
		qglDepthRange( 0.0, 1.0 );
	}
	GLimp_LogComment( "----------\n" );
}

void RB_EndSurface_Optimized( void ) {
	switch ( tess.shader->optimizedBackend ) {
		case SF_OPTIMIZED_GENERIC:          RB_EndSurface_OptimizedGeneric();         break;
		case SF_OPTIMIZED_ARB:              RB_EndSurface_OptimizedARB();             break;
		case SF_OPTIMIZED_ATI:              RB_EndSurface_OptimizedATI();             break;
		case SF_OPTIMIZED_NV:               RB_EndSurface_OptimizedNV();              break;
		case SF_STATICMODEL_CACHED_GENERIC: RB_EndSurface_CachedStaticModelGeneric(); break;
		case SF_STATICMODEL_CACHED_ARB:     RB_EndSurface_CachedStaticModelARB();     break;
		case SF_STATICMODEL_CACHED_ATI:     RB_EndSurface_CachedStaticModelATI();     break;
		case SF_STATICMODEL_CACHED_NV:      RB_EndSurface_CachedStaticModelNV();      break;
		default:   break;
	}
	backEnd.pc.c_indexes += tess.renderedIndexCount;
	backEnd.pc.c_vertexes += tess.renderedVertexCount;
	tess.renderedIndexCount = 0;
	tess.renderedVertexCount = 0;
}

void RB_EndSurface( void ) {
	int   optimizedDrawn;
	char *string;

	optimizedDrawn = 0;
	if ( tess.renderedIndexCount ) {
		RB_EndSurface_Optimized();
		optimizedDrawn = 1;
	}

	if ( !tess.numIndexes )
		return;

	if ( tess.indexes[SHADER_MAX_INDEXES - 1] )
		ri.Error( ERR_DROP, "\x15" "RB_EndSurface() - SHADER_MAX_INDEXES hit" );
	if ( tess.xyz[( SHADER_MAX_VERTEXES - 1 ) * tess.vertexComponentCount] != 0.0f )
		ri.Error( ERR_DROP, "\x15" "RB_EndSurface() - SHADER_MAX_VERTEXES hit" );

	if ( tess.shader == tr.shadowShader ) {
		RB_ShadowTessEnd();
		tess.numIndexes = 0;
		return;
	}

	if ( r_debugSort->integer
		&& (float)( r_debugSort->integer ) < tess.shader->sort ) {
		tess.numIndexes = 0;
		return;
	}

	if ( drawskyboxportal ) {
		if ( !( backEnd.refdef.rdflags & RDF_SKYBOXPORTAL ) ) {
			if ( tess.currentStageIteratorFunc == RB_StageIteratorSky ) {
				tess.numIndexes = 0;
				return;
			}
		} else if ( !skyboxportal && tess.currentStageIteratorFunc != RB_StageIteratorSky ) {
			tess.numIndexes = 0;
			return;
		}
	}

	++backEnd.pc.c_shaders;
	if ( tess.numPasses ) {
		backEnd.pc.c_vertexes += tess.numVertexes;
		backEnd.pc.c_indexes += tess.numIndexes;
	}

	tess.currentStageIteratorFunc( optimizedDrawn );

	if ( r_showtris->integer ) {
		if ( tess.numIndexes )
			DrawTris( &tess );
	}

	string = r_shownormals->string;
	if ( *string ) {
		if ( !_stricmp( string, "white" ) ) {
			DrawNormals( &tess );
		} else if ( !_stricmp( r_shownormals->string, "color" ) ) {
			DrawColoredNormals( &tess );
		} else {
			Cvar_Set( "r_shownormals", "" );
			Com_Printf( "Proper Usage: r_shownormals white | color\n" );
		}
	}

	tess.numIndexes = 0;
	GLimp_LogComment( "----------\n" );
}
