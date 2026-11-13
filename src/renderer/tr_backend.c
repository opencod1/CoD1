#include "../qcommon/qcommon.h"
#include "tr_local.h"
#ifdef SINGLEPLAYER
#include "cl_refapi.h"
#else
#include "../client_mp/cl_refapi.h"
#endif

backEndData_t *backEndData;
backEndState_t backEnd;

__declspec(dllimport) unsigned long __stdcall timeGetTime( void );


/* flip matrix for the portal clip plane */
static float s_rbFlipMatrix[16] = {
	/* convert from our coordinate system (looking down X)
	   to OpenGL's coordinate system (looking down -Z) */
	0, 0, -1, 0,
	-1, 0, 0, 0,
	0, 1, 0, 0,
	0, 0, 0, 1
};

#define RF_DEPTH_RANGE_FLAGS          0x18    /* renderfx bits that select a depth range */
#define RF_FORCE_MIN_LIGHT            0x20    /* clamp entity ambient up to r_entMinLight */

void GL_Bind( image_t *image ) {
	GLuint texnum;

	if ( !image ) {
		ri.Printf( PRINT_WARNING, "GL_Bind: NULL image\n" );
		texnum = tr.defaultImage->texnum;
	} else {
		texnum = image->texnum;
	}

	if ( r_nobind->integer ) {
		if ( tr.dlightImage )
			texnum = tr.dlightImage->texnum;
	}
	if ( glState.cap[glState.currenttmu] != image->target ) {
		if ( glState.cap[glState.currenttmu] )
			qglDisable( glState.cap[glState.currenttmu] );
		qglEnable( image->target );
		glState.cap[glState.currenttmu] = image->target;
	}
	if ( glState.currenttextures[glState.currenttmu] != texnum ) {
		image->frameUsed = tr.frameCount;
		glState.currenttextures[glState.currenttmu] = texnum;
		qglBindTexture( image->target, texnum );
	}
}

void GL_SetTextureTarget( GLenum target ) {
	GLenum current = glState.cap[glState.currenttmu];

	if ( current != target ) {
		if ( current )
			qglDisable( glState.cap[glState.currenttmu] );
		if ( target )
			qglEnable( target );
		glState.cap[glState.currenttmu] = target;
	}
}

void GL_SelectTexture( int tmu ) {
	if ( glState.currenttmu != tmu ) {
		qglActiveTextureARB( tmu + GL_TEXTURE0_ARB );
		glState.currenttmu = tmu;
	}
	if ( glState.currentClientTmu != tmu ) {
		qglClientActiveTextureARB( tmu + GL_TEXTURE0_ARB );
		glState.currentClientTmu = tmu;
	}
}

/*
=====================
GL_BindMultitexture

Bind an image to each of the first two texture units.
=====================
*/
void GL_BindMultitexture( image_t *image0, int env0, image_t *image1 ) {
	GLuint texnum0;
	GLuint texnum1;

	texnum1 = image1->texnum;
	texnum0 = image0->texnum;

	if ( r_nobind->integer ) {
		if ( tr.dlightImage ) {
			texnum1 = tr.dlightImage->texnum;
			texnum0 = texnum1;
		}
	}
	if ( glState.currenttextures[1] != texnum1 ) {
		if ( glState.currenttmu != 1 ) {
			qglActiveTextureARB( GL_TEXTURE1_ARB );
			glState.currenttmu = 1;
		}
		if ( glState.currentClientTmu != 1 ) {
			qglClientActiveTextureARB( GL_TEXTURE1_ARB );
			glState.currentClientTmu = 1;
		}
		image1->frameUsed = tr.frameCount;
		glState.currenttextures[1] = texnum1;
		qglBindTexture( GL_TEXTURE_2D, texnum1 );
	}
	if ( glState.currenttextures[0] != texnum0 ) {
		if ( glState.currenttmu ) {
			qglActiveTextureARB( GL_TEXTURE0_ARB );
			glState.currenttmu = 0;
		}
		if ( glState.currentClientTmu ) {
			qglClientActiveTextureARB( GL_TEXTURE0_ARB );
			glState.currentClientTmu = 0;
		}
		image0->frameUsed = tr.frameCount;
		glState.currenttextures[0] = texnum0;
		qglBindTexture( GL_TEXTURE_2D, texnum0 );
	}
}

void GL_Cull( int cullType ) {
	if ( glState.faceCulling == cullType )
		return;
	if ( cullType == 2 ) {
		qglDisable( GL_CULL_FACE );
	} else {
		if ( glState.faceCulling == 2 )
			qglEnable( GL_CULL_FACE );
		if ( cullType == 1 ) {
			if ( backEnd.viewParms.isMirror )
				qglCullFace( GL_FRONT );
			else
				qglCullFace( GL_BACK );
		} else {
			if ( backEnd.viewParms.isMirror )
				qglCullFace( GL_BACK );
			else
				qglCullFace( GL_FRONT );
		}
	}
	glState.faceCulling = cullType;
}

void GL_TexEnv( int env ) {
	if ( env == glState.texEnv[glState.currenttmu] )
		return;

	glState.texEnv[glState.currenttmu] = env;

	switch ( env ) {
		case GL_MODULATE:
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE );
			break;
		case GL_REPLACE:
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE );
			break;
		case GL_DECAL:
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_DECAL );
			break;
		case GL_ADD:
			qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_ADD );
			break;
		default:
			ri.Error( ERR_DROP, "\x15" "GL_TexEnv: invalid env '%x' passed\n", env );
			break;
	}
}

/*
=================
GL_Normalize
=================
*/
void GL_Normalize( GLenum target ) {
	if ( target == glState.normalizeTarget )
		return;
	if ( glState.normalizeTarget )
		qglDisable( glState.normalizeTarget );
	glState.normalizeTarget = target;
	if ( target )
		qglEnable( target );
}

void GL_State( unsigned long stateBits ) {
	unsigned long diff;
	GLenum        srcFactor;
	GLenum        dstFactor;
	float         offsetFactor;
	float         offsetUnits;

	diff = stateBits ^ glState.glStateBits;
	if ( !diff )
		return;

	if ( diff & ( GLS_DEPTHTEST_DISABLE | GLS_DEPTHFUNC_EQUAL | GLS_DEPTHFUNC_ALWAYS ) ) {
		if ( diff & GLS_DEPTHTEST_DISABLE ) {
			if ( stateBits & GLS_DEPTHTEST_DISABLE )
				qglDisable( GL_DEPTH_TEST );
			else
				qglEnable( GL_DEPTH_TEST );
		}
		if ( stateBits & GLS_DEPTHFUNC_EQUAL )
			qglDepthFunc( GL_EQUAL );
		else if ( stateBits & GLS_DEPTHFUNC_ALWAYS )
			qglDepthFunc( GL_ALWAYS );
		else
			qglDepthFunc( GL_LEQUAL );
	}

	if ( diff & GLS_DEPTHMASK_TRUE ) {
		if ( stateBits & GLS_DEPTHMASK_TRUE )
			qglDepthMask( 1 );
		else
			qglDepthMask( 0 );
	}

	if ( diff & GLS_POLYMODE_LINE ) {
		if ( stateBits & GLS_POLYMODE_LINE )
			qglPolygonMode( GL_FRONT_AND_BACK, GL_LINE );
		else
			qglPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
	}

	if ( diff & GLS_ATEST_BITS ) {
		switch ( stateBits & GLS_ATEST_BITS ) {
			case 0:
				qglDisable( GL_ALPHA_TEST );
				break;
			case GLS_ATEST_GT_0:
				qglEnable( GL_ALPHA_TEST );
				qglAlphaFunc( GL_GREATER, 0.0f );
				break;
			case GLS_ATEST_LT_80:
				qglEnable( GL_ALPHA_TEST );
				qglAlphaFunc( GL_LESS, 0.5f );
				break;
			case GLS_ATEST_GE_80:
				qglEnable( GL_ALPHA_TEST );
				qglAlphaFunc( GL_GEQUAL, 0.5f );
				break;
		}
	}

	if ( diff & GLS_LIGHTING ) {
		if ( tr.world->lightIndexCount && !r_entFullbright->integer && ( stateBits & GLS_LIGHTING ) ) {
			qglEnable( GL_LIGHTING );
		} else {
			qglDisable( GL_LIGHTING );
			if ( stateBits & GLS_LIGHTING ) {
				if ( glState.clientStateBits & GLS_CLIENT_COLOR_ARRAY ) {
					qglDisableClientState( GL_COLOR_ARRAY );
					glState.clientStateBits &= ~GLS_CLIENT_COLOR_ARRAY;
				}
				qglColor3f( tr.identityLight,
				               tr.identityLight,
				               tr.identityLight );
				stateBits &= ~GLS_LIGHTING;
			}
		}
	}

	if ( diff & GLS_FOG ) {
		if ( stateBits & GLS_FOG ) {
			R_FogOn();
		} else if ( glState.glStateBits & GLS_FOG ) {
			qglDisable( GL_FOG );
			glState.glStateBits &= ~GLS_FOG;
		}
	}

	if ( diff & GLS_POLYGON_OFFSET_BITS ) {
		if ( stateBits & GLS_POLYGON_OFFSET_BITS ) {
			qglEnable( GL_POLYGON_OFFSET_FILL );
			if ( stateBits & GLS_POLYGON_OFFSET ) {
				qglPolygonOffset( r_offsetFactor->value,
				               r_offsetUnits->value );
			} else if ( stateBits & GLS_POLYGON_OFFSET_2 ) {
				offsetUnits  = r_offsetUnits->value  + r_offsetUnits->value;
				offsetFactor = r_offsetFactor->value + r_offsetFactor->value;
				qglPolygonOffset( offsetFactor, offsetUnits );
			} else {
				qglPolygonOffset( 0.0f, r_offsetUnits->value );
			}
		} else {
			qglDisable( GL_POLYGON_OFFSET_FILL );
		}
	}

	if ( diff & GLS_VERTEX_PROGRAM_ARB ) {
		if ( stateBits & GLS_VERTEX_PROGRAM_ARB )
			qglEnable( GL_VERTEX_PROGRAM_ARB );
		else
			qglDisable( GL_VERTEX_PROGRAM_ARB );
	}
	if ( diff & GLS_TEXTURE_SHADER_NV ) {
		if ( stateBits & GLS_TEXTURE_SHADER_NV )
			qglEnable( GL_TEXTURE_SHADER_NV );
		else
			qglDisable( GL_TEXTURE_SHADER_NV );
	}
	if ( diff & GLS_REGISTER_COMBINERS_NV ) {
		if ( stateBits & GLS_REGISTER_COMBINERS_NV )
			qglEnable( GL_REGISTER_COMBINERS_NV );
		else
			qglDisable( GL_REGISTER_COMBINERS_NV );
	}
	if ( diff & GLS_FRAGMENT_SHADER_ATI ) {
		if ( stateBits & GLS_FRAGMENT_SHADER_ATI )
			qglEnable( GL_FRAGMENT_SHADER_ATI );
		else
			qglDisable( GL_FRAGMENT_SHADER_ATI );
	}

	glState.glStateBits = stateBits;

	if ( diff & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) {
		if ( stateBits & ( GLS_SRCBLEND_BITS | GLS_DSTBLEND_BITS ) ) {
			switch ( stateBits & GLS_SRCBLEND_BITS ) {
				case GLS_SRCBLEND_ZERO:  srcFactor = GL_ZERO; break;
				case GLS_SRCBLEND_ONE:  srcFactor = GL_ONE; break;
				case GLS_SRCBLEND_DST_COLOR:  srcFactor = GL_DST_COLOR; break;
				case GLS_SRCBLEND_ONE_MINUS_DST_COLOR:  srcFactor = GL_ONE_MINUS_DST_COLOR; break;
				case GLS_SRCBLEND_SRC_ALPHA:  srcFactor = GL_SRC_ALPHA; break;
				case GLS_SRCBLEND_ONE_MINUS_SRC_ALPHA:  srcFactor = GL_ONE_MINUS_SRC_ALPHA; break;
				case GLS_SRCBLEND_DST_ALPHA:  srcFactor = GL_DST_ALPHA; break;
				case GLS_SRCBLEND_ONE_MINUS_DST_ALPHA:  srcFactor = GL_ONE_MINUS_DST_ALPHA; break;
				case GLS_SRCBLEND_ALPHA_SATURATE:  srcFactor = GL_SRC_ALPHA_SATURATE; break;
				default:
					srcFactor = GL_ONE;
					ri.Error( ERR_DROP, "\x15" "GL_State: invalid src blend state bits\n" );
					break;
			}

			switch ( stateBits & GLS_DSTBLEND_BITS ) {
				case GLS_DSTBLEND_ZERO:  dstFactor = GL_ZERO; break;
				case GLS_DSTBLEND_ONE:  dstFactor = GL_ONE; break;
				case GLS_DSTBLEND_SRC_COLOR:  dstFactor = GL_SRC_COLOR; break;
				case GLS_DSTBLEND_ONE_MINUS_SRC_COLOR:  dstFactor = GL_ONE_MINUS_SRC_COLOR; break;
				case GLS_DSTBLEND_SRC_ALPHA:  dstFactor = GL_SRC_ALPHA; break;
				case GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA:  dstFactor = GL_ONE_MINUS_SRC_ALPHA; break;
				case GLS_DSTBLEND_DST_ALPHA:  dstFactor = GL_DST_ALPHA; break;
				case GLS_DSTBLEND_ONE_MINUS_DST_ALPHA:  dstFactor = GL_ONE_MINUS_DST_ALPHA; break;
				default:
					dstFactor = GL_ONE;
					ri.Error( ERR_DROP, "\x15" "GL_State: invalid dst blend state bits\n" );
					break;
			}

			qglEnable( GL_BLEND );
			qglBlendFunc( srcFactor, dstFactor );
		} else {
			qglDisable( GL_BLEND );
		}
		R_SetFogColor();
	}
}


void GL_ClientState( int stateBits ) {
	int diff;

	diff = glState.clientStateBits ^ stateBits;
	if ( !diff )
		return;
	if ( diff & GLS_CLIENT_TEXCOORD_ARRAY0 ) {
		if ( glState.currentClientTmu != 0 )
			qglClientActiveTextureARB( GL_TEXTURE0_ARB );
		if ( stateBits & GLS_CLIENT_TEXCOORD_ARRAY0 )
			qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		else
			qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
		if ( glState.currentClientTmu != 0 )
			qglClientActiveTextureARB( glState.currentClientTmu + GL_TEXTURE0_ARB );
	}
	if ( diff & GLS_CLIENT_TEXCOORD_ARRAY1 ) {
		if ( glState.currentClientTmu != 1 )
			qglClientActiveTextureARB( GL_TEXTURE1_ARB );
		if ( stateBits & GLS_CLIENT_TEXCOORD_ARRAY1 )
			qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		else
			qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
		if ( glState.currentClientTmu != 1 )
			qglClientActiveTextureARB( glState.currentClientTmu + GL_TEXTURE0_ARB );
	}
	if ( diff & GLS_CLIENT_TEXCOORD_ARRAY2 ) {
		if ( glState.currentClientTmu != 2 )
			qglClientActiveTextureARB( GL_TEXTURE2_ARB );
		if ( stateBits & GLS_CLIENT_TEXCOORD_ARRAY2 )
			qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		else
			qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
		if ( glState.currentClientTmu != 2 )
			qglClientActiveTextureARB( glState.currentClientTmu + GL_TEXTURE0_ARB );
	}
	if ( diff & GLS_CLIENT_TEXCOORD_ARRAY3 ) {
		if ( glState.currentClientTmu != 3 )
			qglClientActiveTextureARB( GL_TEXTURE3_ARB );
		if ( stateBits & GLS_CLIENT_TEXCOORD_ARRAY3 )
			qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		else
			qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
		if ( glState.currentClientTmu != 3 )
			qglClientActiveTextureARB( glState.currentClientTmu + GL_TEXTURE0_ARB );
	}
	if ( diff & GLS_CLIENT_TEXCOORD_ARRAY4 ) {
		if ( glState.currentClientTmu != 4 )
			qglClientActiveTextureARB( GL_TEXTURE4_ARB );
		if ( stateBits & GLS_CLIENT_TEXCOORD_ARRAY4 )
			qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		else
			qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
		if ( glState.currentClientTmu != 4 )
			qglClientActiveTextureARB( glState.currentClientTmu + GL_TEXTURE0_ARB );
	}
	if ( diff & GLS_CLIENT_TEXCOORD_ARRAY5 ) {
		if ( glState.currentClientTmu != 5 )
			qglClientActiveTextureARB( GL_TEXTURE5_ARB );
		if ( stateBits & GLS_CLIENT_TEXCOORD_ARRAY5 )
			qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		else
			qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
		if ( glState.currentClientTmu != 5 )
			qglClientActiveTextureARB( glState.currentClientTmu + GL_TEXTURE0_ARB );
	}
	if ( diff & GLS_CLIENT_TEXCOORD_ARRAY6 ) {
		if ( glState.currentClientTmu != 6 )
			qglClientActiveTextureARB( GL_TEXTURE6_ARB );
		if ( stateBits & GLS_CLIENT_TEXCOORD_ARRAY6 )
			qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		else
			qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
		if ( glState.currentClientTmu != 6 )
			qglClientActiveTextureARB( glState.currentClientTmu + GL_TEXTURE0_ARB );
	}
	if ( diff & GLS_CLIENT_TEXCOORD_ARRAY7 ) {
		if ( glState.currentClientTmu != 7 )
			qglClientActiveTextureARB( GL_TEXTURE7_ARB );
		if ( stateBits & GLS_CLIENT_TEXCOORD_ARRAY7 )
			qglEnableClientState( GL_TEXTURE_COORD_ARRAY );
		else
			qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
		if ( glState.currentClientTmu != 7 )
			qglClientActiveTextureARB( glState.currentClientTmu + GL_TEXTURE0_ARB );
	}
	if ( diff & GLS_CLIENT_COLOR_ARRAY ) {
		if ( stateBits & GLS_CLIENT_COLOR_ARRAY )
			qglEnableClientState( GL_COLOR_ARRAY );
		else
			qglDisableClientState( GL_COLOR_ARRAY );
	}
	if ( diff & GLS_CLIENT_NORMAL_ARRAY ) {
		if ( stateBits & GLS_CLIENT_NORMAL_ARRAY )
			qglEnableClientState( GL_NORMAL_ARRAY );
		else
			qglDisableClientState( GL_NORMAL_ARRAY );
	}
	if ( diff & GLS_CLIENT_VERTEX_ARRAY ) {
		if ( stateBits & GLS_CLIENT_VERTEX_ARRAY )
			qglEnableClientState( GL_VERTEX_ARRAY );
		else
			qglDisableClientState( GL_VERTEX_ARRAY );
	}
	glState.clientStateBits = stateBits;
}

void GL_DrawElements( GLsizei numIndexes, GLenum mode, GLenum type, GLvoid *indices ) {
	backEnd.pc.c_totalIndexes += numIndexes;
	++backEnd.pc.c_drawCalls;
	qglDrawElements( mode, numIndexes, type, indices );
}

void GL_DrawRangeElements(
		GLsizei numIndexes,
		GLenum mode,
		int end,
		GLenum type,
		const GLvoid *indices,
		int start ) {
	if ( qglDrawRangeElementsEXT && end ) {
		backEnd.pc.c_totalIndexes += numIndexes;
		++backEnd.pc.c_drawCalls;
		qglDrawRangeElementsEXT( mode, start, end, numIndexes, type, indices );
	} else {
		backEnd.pc.c_totalIndexes += numIndexes;
		++backEnd.pc.c_drawCalls;
		qglDrawElements( mode, numIndexes, type, indices );
	}
}

void GL_DrawElementArrayATI( int numIndexes, int mode ) {
	backEnd.pc.c_totalIndexes += numIndexes;
	++backEnd.pc.c_drawCalls;
	qglDrawElementArrayATI( mode, numIndexes );
}

void SetViewportAndScissor( void ) {
	qglMatrixMode( GL_PROJECTION );
	qglLoadMatrixf( backEnd.viewParms.projectionMatrix );
	qglMatrixMode( GL_MODELVIEW );
	qglViewport( backEnd.viewParms.viewportX, backEnd.viewParms.viewportY,
	            backEnd.viewParms.viewportWidth, backEnd.viewParms.viewportHeight );
	qglScissor( backEnd.viewParms.viewportX, backEnd.viewParms.viewportY,
	           backEnd.viewParms.viewportWidth, backEnd.viewParms.viewportHeight );
}

static void RB_Hyperspace( void ) { float grey=(float)(backEnd.refdef.time & 255) * (1.0f/255.0f); qglClearColor( grey, grey, grey, 1.0f );qglClear( GL_COLOR_BUFFER_BIT );backEnd.isHyperspace=1;}
void RB_BeginDrawingView( void ) {
	int   clearBits;
	unsigned char flags;
	float grey;
	float one = 1.0f;

	if ( r_finish->integer == 1 && !glState.finishCalled ) {
		qglFinish();
		glState.finishCalled = 1;
	}
	if ( !r_finish->integer )
		glState.finishCalled = 1;

	backEnd.projection2D = 0;
	SetViewportAndScissor();
	GL_State( GLS_DEPTHMASK_TRUE );
	glState.currentLightingEntity = 0;

	flags     = backEnd.refdef.rdflags & 0xFF;
	clearBits = 0;

	if ( r_shadows->integer == 2
	  || ( r_measureOverdraw->integer && ( !drawskyboxportal || ( flags & 8 ) ) ) ) {
		clearBits = 0x400;
	}

	if ( r_uiFullScreen->integer ) {
		clearBits = 0x100;
		goto clear;
	}

	clearBits |= 0x100;

	if ( drawskyboxportal ) {
		if ( flags & 8 ) {
			if ( !r_fastsky->integer && !( flags & 1 ) ) {
				if ( glfogsettings[2].registered && glfogsettings[2].clearscreen ) {
					qglClearColor( glfogsettings[2].color[0], glfogsettings[2].color[1],
					              glfogsettings[2].color[2], glfogsettings[2].color[3] );
					clearBits |= 0x4000;
				}
			} else {
				clearBits |= 0x4000;
				if ( glfogsettings[2].registered ) {
					qglClearColor( glfogsettings[2].color[0], glfogsettings[2].color[1],
					              glfogsettings[2].color[2], glfogsettings[2].color[3] );
				} else if ( glfogNum > 0 && glfogsettings[5].registered ) {
					qglClearColor( glfogsettings[5].color[0], glfogsettings[5].color[1],
					              glfogsettings[5].color[2], glfogsettings[5].color[3] );
				} else {
					grey = tr.identityLight * 0.5f;
					qglClearColor( grey, grey, grey, one );
				}
			}
		} else if ( glfogNum > 0 && glfogsettings[5].registered ) {
			if ( flags & 0x20 ) {
				if ( glfogsettings[5].mode == GL_LINEAR )
					clearBits |= 0x4000;
			} else if ( !r_portalsky->integer ) {
				clearBits |= 0x4000;
			}
			if ( clearBits & 0x4000 ) {
				qglClearColor( glfogsettings[5].color[0], glfogsettings[5].color[1],
				              glfogsettings[5].color[2], glfogsettings[5].color[3] );
			}
		}
	} else if ( flags & 1 ) {
		clearBits &= ~0x4000;
	} else if ( r_fastsky->integer ) {
		clearBits |= 0x4000;
		if ( glfogsettings[5].registered ) {
			qglClearColor( glfogsettings[5].color[0], glfogsettings[5].color[1],
			              glfogsettings[5].color[2], glfogsettings[5].color[3] );
		} else {
			grey = tr.identityLight * 0.5f;
			qglClearColor( grey, grey, grey, one );
		}
	} else if ( glfogsettings[5].registered && glfogsettings[5].clearscreen ) {
		qglClearColor( glfogsettings[5].color[0], glfogsettings[5].color[1],
		              glfogsettings[5].color[2], glfogsettings[5].color[3] );
		clearBits |= 0x4000;
	}

clear:
	if ( clearBits )
		qglClear( clearBits );

	if ( backEnd.refdef.rdflags & RDF_HYPERSPACE ) {
		RB_Hyperspace();
	} else {
		backEnd.isHyperspace = 0;
		backEnd.skyRenderedThisView = 0;
	}
}


/*
=================
RB_SetupLight

Load a light into one of the fixed-function GL lights, scaled by intensity.
=================
*/
void RB_SetupLight( float intensity, int lightIndex, dlight_t *light ) {
	GLenum lightName;
	float  ambient[4];
	float  diffuse[4];

	lightName = lightIndex + GL_LIGHT0;

	if ( intensity != 1.0f ) {
		ambient[0] = intensity * light->ambient[0];
		ambient[1] = intensity * light->ambient[1];
		ambient[2] = intensity * light->ambient[2];
		ambient[3] = 1.0f;
		diffuse[0] = intensity * light->diffuse[0];
		diffuse[1] = intensity * light->diffuse[1];
		diffuse[2] = intensity * light->diffuse[2];
		diffuse[3] = 1.0f;
		qglLightfv( lightName, GL_AMBIENT, ambient );
		qglLightfv( lightName, GL_DIFFUSE, diffuse );
	} else {
		qglLightfv( lightName, GL_AMBIENT, light->ambient );
		qglLightfv( lightName, GL_DIFFUSE, light->diffuse );
	}

	qglLightfv( lightName, GL_SPECULAR, light->specular );
	qglLightfv( lightName, GL_POSITION, light->position );
	qglLightfv( lightName, GL_SPOT_DIRECTION, light->spotDirection );

	qglLightf( lightName, GL_SPOT_EXPONENT, light->spotExponent );
	qglLightf( lightName, GL_SPOT_CUTOFF, light->spotCutoff );
	qglLightf( lightName, GL_CONSTANT_ATTENUATION, light->constantAttenuation );
	qglLightf( lightName, GL_LINEAR_ATTENUATION, light->linearAttenuation );
	qglLightf( lightName, GL_QUADRATIC_ATTENUATION, light->quadraticAttenuation );

	if ( lightIndex >= glState.numEnabledLights )
		qglEnable( lightName );
}

/*
===================
RB_EnableHWLights

Set the GL lights and the ambient light for the current entity.  Returns 1 if it
loaded the world modelview matrix, so the entity's has to be loaded again.
===================
*/
int RB_EnableHWLights( void ) {
	float             ambient[3];
	lightRef_t  *sortedLights[8];
	lightRef_t  *entry;
	int               lightCount;
	int               loadedMatrix;
	int               i;
	int               j;
	float             luminance;
	float             minLight;

	if ( glState.currentLightingEntity == (int)backEnd.currentEntity
		&& glState.currentLightingFlags == (tess.shader->lightingFlags & SHADER_LIGHTING_ENTITY_MASK) ) {
		return 0;
	}
	glState.currentLightingEntity = (int)backEnd.currentEntity;
	glState.currentLightingFlags  = tess.shader->lightingFlags & SHADER_LIGHTING_ENTITY_MASK;

	loadedMatrix = 0;
	ambient[0] = tr.world->diffuseSunColor[0] * backEnd.currentEntity->diffuseSun + tr.world->entityAmbientBase[0];
	ambient[1] = tr.world->diffuseSunColor[1] * backEnd.currentEntity->diffuseSun + tr.world->entityAmbientBase[1];
	ambient[2] = tr.world->diffuseSunColor[2] * backEnd.currentEntity->diffuseSun + tr.world->entityAmbientBase[2];

	if ( (backEnd.currentEntity->e.renderfx & RF_FORCE_MIN_LIGHT) != 0 ) {
		luminance = ambient[2] * 0.114f + ambient[1] * 0.587f + ambient[0] * 0.299f;
		minLight  = tr.identityLight * r_entMinLight->value;

		if ( luminance == 0.0f ) {
			ambient[0] = minLight;
			ambient[1] = minLight;
			ambient[2] = minLight;
		} else if ( luminance < minLight ) {
			VectorScale( ambient, minLight / luminance, ambient );
		}
	}

	qglLightModelfv( GL_LIGHT_MODEL_AMBIENT, ambient );

	lightCount = backEnd.currentEntity->lightCount;

	/* insertion sort: keep lights ordered by type, then by light address */
	for ( i = 0; i < lightCount; i++ ) {
		entry = &backEnd.currentEntity->lights[i];
		for ( j = i; j > 0; j-- ) {
			if ( entry->light->type > sortedLights[j - 1]->light->type )
				break;
			if ( (unsigned int)entry->light > (unsigned int)sortedLights[j - 1]->light )
				break;
			sortedLights[j] = sortedLights[j - 1];
		}
		sortedLights[j] = entry;
	}
	if ( lightCount != 0 ) {
		qglLoadMatrixf( tr.viewParms.world.modelMatrix );
		loadedMatrix = 1;
	}

	for ( i = 0; i < backEnd.currentEntity->lightCount; ++i )
		RB_SetupLight( sortedLights[i]->scale, i, sortedLights[i]->light );
	for ( ; i < glState.numEnabledLights; ++i )
		qglDisable( i + GL_LIGHT0 );
	glState.numEnabledLights = backEnd.currentEntity->lightCount;
	return loadedMatrix;
}

void RB_RenderDrawSurfList( int numDrawSurfs, drawSurf_t *drawSurfs ) {
	float       originalTime;
	unsigned    oldSort;
	shader_t   *oldShader;
	int         oldEntityNum;
	int         oldStorageMode;
	int         oldBatchFlag0;
	int         oldBatchFlag2;
	int         oldDepthRange;
	int         depthRange;                /* depth-range flags of the current entity */
	int         shaderFlagChanges;
	int         i;
	drawSurf_t *drawSurf;
	int         entityNum;
	shader_t   *shader;
	int         storageMode;
	int         batchFlag0;
	int         batchFlag2;
	float       entityTime;

	originalTime = backEnd.refdef.floatTime;
	RB_BeginDrawingView();

	oldStorageMode        = 0;
	oldEntityNum          = -1;
	backEnd.currentEntity = &tr.worldEntity;
	oldShader             = 0;
	oldDepthRange         = 0;
	oldBatchFlag0         = 0;
	oldSort               = (unsigned)-1;
	depthRange            = 0;
	shaderFlagChanges     = 0;
	oldBatchFlag2         = -1;
	backEnd.pc.c_surfaces += numDrawSurfs;

	for ( i = 0, drawSurf = drawSurfs; i < numDrawSurfs; i++, drawSurf++ ) {
		/* fast path: identical sort key to the previous surface */
		if ( drawSurf->sort == oldSort ) {
			rb_surfaceTable[*drawSurf->surface](drawSurf->surface);
			continue;
		}
		oldSort = drawSurf->sort;

		/* unpack the sort key */
		entityNum   = (oldSort >> QSORT_ENTITYNUM_SHIFT) & QSORT_ENTITYNUM_MASK;
		shader      = tr.sortedShaders[(oldSort >> QSORT_SHADERNUM_SHIFT) & QSORT_SHADERNUM_MASK];
		storageMode = oldSort >> QSORT_STORAGECLASS_SHIFT;
		batchFlag0  = oldSort & 1;
		batchFlag2  = (oldSort >> 2) & 1;
		if ( oldSort & 2 )                                   /* world-entity flag */
			entityNum = ENTITYNUM_WORLD;

		/* start a new tess batch when the batch key changed, or when the
		 * entity changed and the shader is not entity-mergable */
		if ( shader != oldShader || storageMode != oldStorageMode
			|| batchFlag0 != oldBatchFlag0 || batchFlag2 != oldBatchFlag2
			|| ( entityNum != oldEntityNum
				&& (shader->flags & SHADER_ENTITY_MERGABLE) == 0 ) ) {
			if ( oldShader ) {
				RB_EndSurface();
				shaderFlagChanges = oldShader->flags ^ shader->flags;
			}

			if ( entityNum != ENTITYNUM_WORLD )
				backEnd.currentEntity = &backEnd.refdef.entities[entityNum];
			else
				backEnd.currentEntity = &tr.worldEntity;

			if ( storageMode != glState.currentStorageMode ) {
				if ( glConfig.NVVertexArrayRange )
					RB_SelectStorageNV( storageMode );
				else if ( glConfig.ATIVertexArrayObject )
					RB_SelectStorageATI( storageMode );
				glState.currentStorageMode = storageMode;
			}
			RB_BeginSurface( shader, 3 );
			oldShader      = shader;
			oldBatchFlag0  = batchFlag0;
			oldBatchFlag2  = batchFlag2;
			oldStorageMode = storageMode;
		}

		if ( entityNum != oldEntityNum ) {
			/* ---- entity changed: rebuild the modelview / lighting ---- */
			depthRange = 0;
			if ( entityNum != ENTITYNUM_WORLD ) {
				backEnd.currentEntity = &backEnd.refdef.entities[entityNum];
				entityTime = originalTime - backEnd.currentEntity->e.shaderTime;
				backEnd.refdef.floatTime = entityTime;
				tess.shaderTime = entityTime - tess.shader->timeOffset;

				if ( (tess.shader->flags & SHADER_ENTITY_MERGABLE) != 0 )
					backEnd.or = backEnd.viewParms.world;
				else if ( backEnd.currentEntity->e.reType != RT_DOBJ
				       && backEnd.currentEntity->e.reType != RT_STATICMODEL
				       && backEnd.currentEntity->e.reType != RT_MODEL )
					backEnd.or = backEnd.viewParms.world;
				else
					R_RotateForModelEntity( backEnd.currentEntity, &backEnd.viewParms, &backEnd.or );

				if ( backEnd.currentEntity->needDlights )
					R_TransformDlights( backEnd.refdef.entityDlightCount, backEnd.refdef.dlights, &backEnd.or );

				depthRange = backEnd.currentEntity->e.renderfx & RF_DEPTH_RANGE_FLAGS;
				if ( (tess.shader->lightingFlags & SHADER_LIGHTING_ENTITY_MASK) != 0 ) {
					RB_EnableHWLights();
					GL_Normalize( backEnd.currentEntity->normalizationTarget );
				} else {
					GL_Normalize( 0 );
				}
			} else {
				backEnd.refdef.floatTime = originalTime;
				backEnd.currentEntity    = &tr.worldEntity;
				backEnd.or = backEnd.viewParms.world;
				tess.shaderTime = originalTime - tess.shader->timeOffset;
				R_TransformDlights( backEnd.refdef.num_dlights, backEnd.refdef.dlights, &backEnd.or );
				GL_Normalize( 0 );
			}

			qglLoadMatrixf( backEnd.or.modelMatrix );

			if ( oldDepthRange != depthRange ) {
				switch ( depthRange ) {
					case 0:
						qglDepthRange( 0.0, 1.0 );
						break;
					case RF_DEPTHHACK:
						qglMatrixMode( GL_PROJECTION );
						qglLoadMatrixf( backEnd.viewParms.depthHackProjectionMatrix );
						qglMatrixMode( GL_MODELVIEW );
						qglDepthRange( 0.0, 0.2f );
						break;
					case 0x10:
					case 0x18:
						qglDepthRange( 0.0, 0.5 );
						break;
				}
				if ( oldDepthRange == 8 ) {                        /* leaving the depth hack: restore projection */
					qglMatrixMode( GL_PROJECTION );
					qglLoadMatrixf( backEnd.viewParms.projectionMatrix );
					qglMatrixMode( GL_MODELVIEW );
				}
				oldDepthRange = depthRange;
			}

			oldEntityNum = entityNum;
		} else {
			/* ---- entity unchanged: refresh lighting only ---- */
			if ( (tess.shader->lightingFlags & SHADER_LIGHTING_ENTITY_MASK) != 0 ) {
				if ( RB_EnableHWLights() )
					qglLoadMatrixf( backEnd.or.modelMatrix );
				GL_Normalize( backEnd.currentEntity->normalizationTarget );
			} else {
				GL_Normalize( 0 );
			}

			if ( entityNum != ENTITYNUM_WORLD && (shaderFlagChanges & SHADER_ENTITY_MERGABLE) != 0 ) {
				if ( (tess.shader->flags & SHADER_ENTITY_MERGABLE) != 0 )
					backEnd.or = backEnd.viewParms.world;
				else if ( backEnd.currentEntity->e.reType != RT_DOBJ
				       && backEnd.currentEntity->e.reType != RT_STATICMODEL
				       && backEnd.currentEntity->e.reType != RT_MODEL )
					backEnd.or = backEnd.viewParms.world;
				else
					R_RotateForModelEntity( backEnd.currentEntity, &backEnd.viewParms, &backEnd.or );
				qglLoadMatrixf( backEnd.or.modelMatrix );
			}
		}

		rb_surfaceTable[*drawSurf->surface](drawSurf->surface);
	}

	if ( oldShader )
		RB_EndSurface();

	/* restore the default storage class and the world modelview */
	RB_SelectStorage( tr.vertexStorageMode );
	backEnd.refdef.floatTime = originalTime;
	backEnd.currentEntity    = &tr.worldEntity;
	backEnd.or = backEnd.viewParms.world;
	R_TransformDlights( backEnd.refdef.num_dlights, backEnd.refdef.dlights, &backEnd.or );
	qglLoadMatrixf( backEnd.viewParms.world.modelMatrix );
	if ( depthRange )
		qglDepthRange( 0.0, 1.0 );
	RB_ShadowFinish();
	RB_RenderFlares();
}

void RB_SetGL2D( void ) {
	backEnd.projection2D = 1;
	RB_EndMultitexture();
	qglViewport( 0, 0, glConfig.vidWidth, glConfig.vidHeight );
	qglScissor( 0, 0, glConfig.vidWidth, glConfig.vidHeight );
	qglMatrixMode( GL_PROJECTION );
	qglLoadIdentity();
	qglOrtho( 0.0, (double)glConfig.vidWidth, (double)glConfig.vidHeight,
	               0.0, 0.0, 1.0 );
	qglMatrixMode( GL_MODELVIEW );
	qglLoadIdentity();
	GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA );

	if ( glState.glStateBits & GLS_FOG ) {
		qglDisable( GL_FOG );
		glState.glStateBits &= ~GLS_FOG;
	}
	if ( glState.faceCulling != 2 ) {
		qglDisable( GL_CULL_FACE );
		glState.faceCulling = 2;
	}
	qglDisable( GL_CLIP_PLANE0 );

	backEnd.refdef.time = ri.Milliseconds();
	backEnd.refdef.floatTime = (float)backEnd.refdef.time * 0.001f;
}


/*
=================
RE_StretchRaw

Stretches a raw 32 bit power of 2 bitmap image over the given screen rectangle.
Used for cinematics.
=================
*/
void RE_StretchRaw(
		int destX,
		int destY,
		int destW,
		int destH,
		GLsizei width,
		GLsizei height,
		const unsigned char *pixels,
		int scratchIndex,
		int dirty ) {
	int      powW, powH;
	int      startMsec;
	image_t *image;

	if ( !tr.registered )
		return;

	R_SyncRenderThread();

	/* we definately want to sync every frame for the cinematics */
	qglFinish();
	startMsec = 0;
	if ( r_speeds->integer )
		startMsec = ri.Milliseconds();

	/* make sure rows and cols are powers of 2 */
	for ( powW = 0; ( 1 << powW ) < width; powW++ ) {
	}
	for ( powH = 0; ( 1 << powH ) < height; powH++ ) {
	}
	if ( 1 << powW != width || 1 << powH != height )
		ri.Error( ERR_DROP, "\x15" "Draw_StretchRaw: size not a power of 2: %i by %i", width, height );

	image = tr.scratchImage[scratchIndex];
	GL_Bind( image );
	if ( width == tr.scratchImage[scratchIndex]->width && height == tr.scratchImage[scratchIndex]->height ) {
		if ( dirty )
			qglTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels );
	} else {
		tr.scratchImage[scratchIndex]->uploadWidth  = width;
		tr.scratchImage[scratchIndex]->width        = width;
		tr.scratchImage[scratchIndex]->uploadHeight = height;
		tr.scratchImage[scratchIndex]->height       = height;
		qglTexImage2D( GL_TEXTURE_2D, 0, 3, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	}
	if ( r_speeds->integer )
		ri.Printf( PRINT_ALL, "qglTexSubImage2D %i, %i: %i msec\n", width, height, ri.Milliseconds() - startMsec );

	RB_SetGL2D();
	RB_BeginImmediateMode();

	RB_glColor3f( tr.identityLight, tr.identityLight, tr.identityLight );

	RB_glBegin( GL_QUADS );
	RB_glTexCoord2f( 0.5f / width, 0.5f / height );
	RB_glVertex2i( destX, destY );
	RB_glTexCoord2f( ( width - 0.5f ) / width, 0.5f / height );
	RB_glVertex2i( destX + destW, destY );
	RB_glTexCoord2f( ( width - 0.5f ) / width, ( height - 0.5f ) / height );
	RB_glVertex2i( destX + destW, destY + destH );
	RB_glTexCoord2f( 0.5f / width, ( height - 0.5f ) / height );
	RB_glVertex2i( destX, destY + destH );
	RB_glEnd();

	RB_EndImmediateMode();
}

/*
====================
RE_UploadCinematic

Upload one cinematic frame into a scratch image.
====================
*/
void RE_UploadCinematic( int w, int h, GLsizei width, GLsizei height, const unsigned char *pixels, int scratchIndex, int dirty ) {
	GL_Bind( tr.scratchImage[scratchIndex] );
	if ( width == tr.scratchImage[scratchIndex]->width
		&& height == tr.scratchImage[scratchIndex]->height ) {
		if ( dirty )
			qglTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels );
	} else {
		tr.scratchImage[scratchIndex]->width  = tr.scratchImage[scratchIndex]->uploadWidth  = width;
		tr.scratchImage[scratchIndex]->height = tr.scratchImage[scratchIndex]->uploadHeight = height;
		qglTexImage2D( GL_TEXTURE_2D, 0, 3, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, pixels );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		qglTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
	}
}

const void *RB_SetColor( const void *data ) {
	const setColorCommand_t *cmd = (const setColorCommand_t *)data;

	*(int *)backEnd.color2D = *(int *)cmd->color;
	return (const void *)(cmd + 1);
}

/*
===================
RB_DrawStretchPic

Emit one screen-space quad (2 triangles) into the tess buffers; color2D is
the packed RGBA.
===================
*/
void RB_DrawStretchPic(
		float x,
		float y,
		float w,
		float h,
		float s1,
		float t1,
		float s2,
		float t2,
		shader_t *shader,
		int *color2D ) {
	unsigned short numVerts;
	int            numIndexes;
	float         *xyz;
	float         *st;

	if ( !backEnd.projection2D )
		RB_SetGL2D();

	if ( shader != tess.shader ) {
		if ( tess.numIndexes )
			RB_EndSurface();
		backEnd.currentEntity = &backEnd.entity2D;
		RB_SelectStorage( tr.vertexStorageMode );
		RB_BeginSurface( shader, 3 );
	}
	if ( tess.numVertexes + 4 >= 0x2000 || tess.numIndexes + 6 >= 49152 )
		RB_CheckOverflow( 4, 6 );

	numVerts   = tess.numVertexes;
	numIndexes = tess.numIndexes;

	tess.numVertexes += 4;
	tess.numIndexes  += 6;

	tess.indexes[numIndexes + 0] = numVerts + 3;
	tess.indexes[numIndexes + 1] = numVerts;
	tess.indexes[numIndexes + 2] = numVerts + 2;
	tess.indexes[numIndexes + 3] = numVerts + 2;
	tess.indexes[numIndexes + 4] = numVerts;
	tess.indexes[numIndexes + 5] = numVerts + 1;

	((int *)tess.vertexColors)[numVerts + 0] =
		((int *)tess.vertexColors)[numVerts + 1] =
		((int *)tess.vertexColors)[numVerts + 2] =
		((int *)tess.vertexColors)[numVerts + 3] = *color2D;

	xyz = &tess.xyz[numVerts * tess.vertexComponentCount];
	st  = &tess.texCoords[0][2 * numVerts];

	*xyz++ = x;      *xyz++ = y;      *xyz++ = 0.0f;
	*st++ = s1;      *st++ = t1;
	*xyz++ = x + w;  *xyz++ = y;      *xyz++ = 0.0f;
	*st++ = s2;      *st++ = t1;
	*xyz++ = x + w;  *xyz++ = y + h;  *xyz++ = 0.0f;
	*st++ = s2;      *st++ = t2;
	*xyz++ = x;      *xyz++ = y + h;  *xyz++ = 0.0f;
	*st++ = s1;      *st++ = t2;
}

const void *RB_StretchPic( const void *data ) {
	const stretchPicCommand_t *cmd = (const stretchPicCommand_t *)data;

	RB_DrawStretchPic(
		cmd->x,
		cmd->y,
		cmd->w,
		cmd->h,
		cmd->s1,
		cmd->t1,
		cmd->s2,
		cmd->t2,
		cmd->shader,
		(int *)backEnd.color2D );
	return (const void *)(cmd + 1);
}

/*
=======================
RB_StretchPicGradient

Like RB_StretchPic, but the bottom two vertices take the gradient color.
=======================
*/
const void *RB_StretchPicGradient( const void *data ) {
	const stretchPicGradientCommand_t *cmd = (const stretchPicGradientCommand_t *)data;
	shader_t      *shader;
	unsigned short numVerts;
	int            numIndexes;
	float         *xyz;
	float         *st;

	if ( !backEnd.projection2D )
		RB_SetGL2D();

	shader = cmd->shader;
	if ( shader != tess.shader ) {
		if ( tess.numIndexes )
			RB_EndSurface();
		backEnd.currentEntity = &backEnd.entity2D;
		RB_SelectStorage( tr.vertexStorageMode );
		RB_BeginSurface( shader, 3 );
	}
	if ( tess.numVertexes + 4 >= 0x2000 || tess.numIndexes + 6 >= 49152 )
		RB_CheckOverflow( 4, 6 );

	numVerts   = tess.numVertexes;
	numIndexes = tess.numIndexes;

	tess.numVertexes += 4;
	tess.numIndexes  += 6;

	tess.indexes[numIndexes + 0] = numVerts + 3;
	tess.indexes[numIndexes + 1] = numVerts;
	tess.indexes[numIndexes + 2] = numVerts + 2;
	tess.indexes[numIndexes + 3] = numVerts + 2;
	tess.indexes[numIndexes + 4] = numVerts;
	tess.indexes[numIndexes + 5] = numVerts + 1;

	((int *)tess.vertexColors)[numVerts + 0] =
		((int *)tess.vertexColors)[numVerts + 1] = *(int *)backEnd.color2D;
	((int *)tess.vertexColors)[numVerts + 2] =
		((int *)tess.vertexColors)[numVerts + 3] = *(int *)cmd->gradientColor;

	xyz = &tess.xyz[numVerts * tess.vertexComponentCount];
	st  = &tess.texCoords[0][2 * numVerts];

	*xyz++ = cmd->x;           *xyz++ = cmd->y;           *xyz++ = 0.0f;
	*st++ = cmd->s1;           *st++ = cmd->t1;
	*xyz++ = cmd->x + cmd->w;  *xyz++ = cmd->y;           *xyz++ = 0.0f;
	*st++ = cmd->s2;           *st++ = cmd->t1;
	*xyz++ = cmd->x + cmd->w;  *xyz++ = cmd->y + cmd->h;  *xyz++ = 0.0f;
	*st++ = cmd->s2;           *st++ = cmd->t2;
	*xyz++ = cmd->x;           *xyz++ = cmd->y + cmd->h;  *xyz++ = 0.0f;
	*st++ = cmd->s1;           *st++ = cmd->t2;

	return (const void *)(cmd + 1);
}

/*
=====================
RB_StretchPicRotate

Emit a quad rotated about its center by cmd->angle (degrees).
=====================
*/
const void *RB_StretchPicRotate( const void *data ) {
	const stretchPicRotateCommand_t *cmd = (const stretchPicRotateCommand_t *)data;
	shader_t      *shader;
	unsigned short numVerts;
	int            numIndexes;
	float         *xyz;
	struct { float halfW, halfH, centerX, centerY; } quad;
	float          radians, s, c;
	float         *sinOut, *cosOut;
	float          right[2], up[2];

	if ( !backEnd.projection2D )
		RB_SetGL2D();

	shader = cmd->shader;
	if ( shader != tess.shader ) {
		if ( tess.numIndexes )
			RB_EndSurface();
		backEnd.currentEntity = &backEnd.entity2D;
		RB_SelectStorage( tr.vertexStorageMode );
		RB_BeginSurface( shader, 3 );
	}
	if ( tess.numVertexes + 4 >= 0x2000 || tess.numIndexes + 6 >= 49152 )
		RB_CheckOverflow( 4, 6 );

	numVerts   = tess.numVertexes;
	numIndexes = tess.numIndexes;

	tess.numVertexes += 4;
	tess.numIndexes  += 6;

	tess.indexes[numIndexes + 0] = numVerts + 3;
	tess.indexes[numIndexes + 1] = numVerts;
	tess.indexes[numIndexes + 2] = numVerts + 2;
	tess.indexes[numIndexes + 3] = numVerts + 2;
	tess.indexes[numIndexes + 4] = numVerts;
	tess.indexes[numIndexes + 5] = numVerts + 1;

	((int *)tess.vertexColors)[numVerts + 0] =
		((int *)tess.vertexColors)[numVerts + 1] =
		((int *)tess.vertexColors)[numVerts + 2] =
		((int *)tess.vertexColors)[numVerts + 3] = *(int *)backEnd.color2D;

	tess.texCoords[0][2 * numVerts + 0] = cmd->s1;
	tess.texCoords[0][2 * numVerts + 1] = cmd->t1;
	tess.texCoords[0][2 * numVerts + 2] = cmd->s2;
	tess.texCoords[0][2 * numVerts + 3] = cmd->t1;
	tess.texCoords[0][2 * numVerts + 4] = cmd->s2;
	tess.texCoords[0][2 * numVerts + 5] = cmd->t2;
	tess.texCoords[0][2 * numVerts + 6] = cmd->s1;
	tess.texCoords[0][2 * numVerts + 7] = cmd->t2;

	quad.halfW   = cmd->w * 0.5f;
	quad.halfH   = cmd->h * 0.5f;
	quad.centerX = quad.halfW + cmd->x;
	quad.centerY = quad.halfH + cmd->y;
	cosOut = &c;
	sinOut = &s;
	radians = ( ( (cmd->angle) * M_PI ) / 180.0F );
	__asm {
		push    eax
		push    ecx
		fld     radians
		fsincos
		mov     ecx, cosOut
		mov     eax, sinOut
		fstp    dword ptr [ecx]
		fstp    dword ptr [eax]
		pop     ecx
		pop     eax
	}

	right[0] = c * quad.halfW;
	right[1] = s * quad.halfW;
	up[0]    = -( s * quad.halfH );
	up[1]    = c * quad.halfH;

	xyz = &tess.xyz[numVerts * tess.vertexComponentCount];
	*xyz++ = quad.centerX - right[0] - up[0];
	*xyz++ = quad.centerY - right[1] - up[1];
	*xyz++ = 0.0f;
	*xyz++ = quad.centerX + right[0] - up[0];
	*xyz++ = quad.centerY + right[1] - up[1];
	*xyz++ = 0.0f;
	*xyz++ = quad.centerX + right[0] + up[0];
	*xyz++ = quad.centerY + right[1] + up[1];
	*xyz++ = 0.0f;
	*xyz++ = quad.centerX - right[0] + up[0];
	*xyz++ = quad.centerY - right[1] + up[1];
	*xyz++ = 0.0f;

	return (const void *)(cmd + 1);
}

/*
=================
RB_DrawQuadPic

Emit a quad from four explicit positions and texcoords.
Returns the next command pointer.
=================
*/
const void *RB_DrawQuadPic( const void *data ) {
	const drawQuadPicCommand_t *cmd = (const drawQuadPicCommand_t *)data;
	shader_t      *shader;
	unsigned short numVerts;
	int            numIndexes;
	float         *xyz;

	if ( !backEnd.projection2D )
		RB_SetGL2D();

	shader = cmd->shader;
	if ( shader != tess.shader ) {
		if ( tess.numIndexes )
			RB_EndSurface();
		backEnd.currentEntity = &backEnd.entity2D;
		RB_SelectStorage( tr.vertexStorageMode );
		RB_BeginSurface( shader, 3 );
	}
	if ( tess.numVertexes + 4 >= 0x2000 || tess.numIndexes + 6 >= 49152 )
		RB_CheckOverflow( 4, 6 );

	numVerts   = tess.numVertexes;
	numIndexes = tess.numIndexes;

	tess.numVertexes += 4;
	tess.numIndexes  += 6;

	tess.indexes[numIndexes + 0] = numVerts + 3;
	tess.indexes[numIndexes + 1] = numVerts;
	tess.indexes[numIndexes + 2] = numVerts + 2;
	tess.indexes[numIndexes + 3] = numVerts + 2;
	tess.indexes[numIndexes + 4] = numVerts;
	tess.indexes[numIndexes + 5] = numVerts + 1;

	((int *)tess.vertexColors)[numVerts + 0] =
		((int *)tess.vertexColors)[numVerts + 1] =
		((int *)tess.vertexColors)[numVerts + 2] =
		((int *)tess.vertexColors)[numVerts + 3] = *(int *)backEnd.color2D;

	tess.texCoords[0][2 * numVerts + 0] = cmd->texCoords[0][0];
	tess.texCoords[0][2 * numVerts + 1] = cmd->texCoords[0][1];
	tess.texCoords[0][2 * numVerts + 2] = cmd->texCoords[1][0];
	tess.texCoords[0][2 * numVerts + 3] = cmd->texCoords[1][1];
	tess.texCoords[0][2 * numVerts + 4] = cmd->texCoords[2][0];
	tess.texCoords[0][2 * numVerts + 5] = cmd->texCoords[2][1];
	tess.texCoords[0][2 * numVerts + 6] = cmd->texCoords[3][0];
	tess.texCoords[0][2 * numVerts + 7] = cmd->texCoords[3][1];

	xyz = &tess.xyz[numVerts * tess.vertexComponentCount];
	*xyz++ = cmd->positions[0][0];  *xyz++ = cmd->positions[0][1];  *xyz++ = 0.0f;
	*xyz++ = cmd->positions[1][0];  *xyz++ = cmd->positions[1][1];  *xyz++ = 0.0f;
	*xyz++ = cmd->positions[2][0];  *xyz++ = cmd->positions[2][1];  *xyz++ = 0.0f;
	*xyz++ = cmd->positions[3][0];  *xyz++ = cmd->positions[3][1];  *xyz++ = 0.0f;

	return (const void *)(cmd + 1);
}


/*
===================
RB_Text_PaintChar
===================
*/
void RB_Text_PaintChar(
		float x,
		float y,
		float width,
		float height,
		int font,
		float scale,
		float s1,
		float t1,
		float s2,
		float t2,
		qhandle_t hShader,
		int *color2D ) {
	float w;
	float h;
	shader_t *shader;

	w = width * scale;
	h = height * scale;
	ri.SCR_AdjustFrom640( &x, &y, &w, &h );
	shader = R_GetShaderByHandle( hShader );
	RB_DrawStretchPic( x, y, w, h, s1, t1, s2, t2,
	                   shader, color2D );
}

static const unsigned int s_consoleColorTable[8] = {
	0xFF000000u, 0xFF0000FFu, 0xFF00FF00u, 0xFF00FFFFu,
	0xFFFF0000u, 0xFFFFFF00u, 0xFFFF00FFu, 0xFFFFFFFFu
};

#ifndef SINGLEPLAYER
/*
===================
RB_LookupColor

The byte color of a color code: 0 to 7 from the table, 8 and 9 the team colors
===================
*/
void RB_LookupColor( byte c, byte *color ) {
	unsigned int index;

	index = ColorIndex( c );
	if ( index < 8 ) {
		*(unsigned int *)color = s_consoleColorTable[index];
		return;
	}

	switch ( c ) {
		case COLOR_ALLIES:
			*(int *)color = *(int *)backEnd.color_allies;
			break;
		case COLOR_AXIS:
			*(int *)color = *(int *)backEnd.color_axis;
			break;
		default:
			color[0] = 0xFF;
			color[1] = 0xFF;
			color[2] = 0xFF;
			color[3] = 0xFF;
			break;
	}
}

static void RB_UpdateColorInternal( const float *from, byte *to ) {
	int i;

	for ( i = 0; i < 4; i++ )
		to[i] = (byte)FastRound( from[i] * 255.0f );
}

void RB_UpdateColor( const float *color_allies, const float *color_axis ) {
	RB_UpdateColorInternal( color_allies, backEnd.color_allies );
	RB_UpdateColorInternal( color_axis, backEnd.color_axis );
}
#endif
int RB_Text_PaintWithCursor(
		float penX,
		float penY,
		int font,
		float scale,
		const byte *colorPtr,
		const char *text,
		int cursorPos,
		byte cursorChar,
		float fixedWidth,
		int style ) {
	fontInfo_t *fontInfo;
	const char *str;
	signed int len;
	unsigned int charCode;
	char colorCode;
	char savedAlpha;
	const glyphInfo_t *glyphPtr;
	const glyphInfo_t *glyph;
	float shadowOffset;
	const glyphInfo_t *cursorGlyph;
	float glyphX;
	float glyphScale;
	int color;
	float xOffset;
	float baseScale;
	float yOffset;
	signed int charIndex;
	float AsianScale;
	float lineStartX;
	float asianYAdjust;
	int shadowColor;

	fontInfo = ri.GetFontInfo( font, scale );
	baseScale = scale * fontInfo->glyphScale;
	AsianScale = 1.0;
	asianYAdjust = 0.0;
	if ( g_currentAsian ) {
		AsianScale = (float)R_GetAsianScale( fontInfo, scale );
		asianYAdjust = ((float)asianGlyph.height * AsianScale * scale - scale * fontInfo->fontHeight) * 0.125f;
	}
	str = text;
	color = *(const int *)colorPtr;
	shadowColor = 0;
	((byte *)&shadowColor)[3] = ((byte *)&color)[3];
	len = strlen( text );
	lineStartX = penX;
	xOffset = 0.0;
	charIndex = 0;
	while ( str ) {
		if ( !*str || charIndex >= len )
			break;
		charCode = SEH_ReadCharFromString( (unsigned char **)&str, NULL );
#ifdef SINGLEPLAYER
		if ( charCode == '^' && str && *str != '^' && (unsigned char)*str >= '0' && (unsigned char)*str <= '7' )
#else
		if ( charCode == '^' && str && *str != '^' && (unsigned char)*str >= '0' && (unsigned char)*str <= '9' )
#endif
		{
				colorCode = *str;
#ifdef SINGLEPLAYER
				if ( (colorCode & 7) == 7 )
#else
				if ( ColorIndex( colorCode ) == 7 )
#endif
				{
					color = *(const int *)colorPtr;
				} else {
#ifdef SINGLEPLAYER
					savedAlpha = colorPtr[3];
					color = s_consoleColorTable[colorCode & 7];
					((byte *)&color)[3] = savedAlpha;
#else
					RB_LookupColor( colorCode, (byte *)&color );
					((byte *)&color)[3] = colorPtr[3];
#endif
				}
				++str;
		} else if ( charCode == '\n' ) {
				penX = lineStartX;
				penY = scale * fontInfo->fontHeight + penY;
				if ( g_currentAsian )
					penY = penY + 4.0f;
		} else if ( charCode == '\r' ) {
				penX = lineStartX;
		} else {
				glyphPtr = R_GetCharacterGlyph( charCode, fontInfo );
				glyph = glyphPtr;
				glyphScale = baseScale;
				if ( charCode > 0xFF )
					glyphScale = AsianScale * baseScale;
				yOffset = glyphScale * glyphPtr->vertBearing;
				xOffset = glyphScale * glyphPtr->horzBearing;
				if ( charCode > 0xFF )
					yOffset = yOffset + asianYAdjust;
				if ( fixedWidth != 0.0f )
					xOffset = (fixedWidth - glyphScale * glyphPtr->xSkip) * 0.5f + xOffset;
				if ( style == 3 || style == 6 ) {
					shadowOffset = (style != 3) + 1;
					RB_Text_PaintChar( shadowOffset + xOffset + penX, penY - yOffset + shadowOffset,
					                   (float)glyph->imageWidth, (float)glyph->imageHeight, font, glyphScale,
					                   glyph->s, glyph->t, glyph->s2, glyph->t2, glyph->glyph, &shadowColor );
				}
				glyphX = xOffset + penX;
				RB_Text_PaintChar( glyphX, penY - yOffset, (float)glyph->imageWidth, (float)glyph->imageHeight, font, glyphScale,
				                   glyph->s, glyph->t, glyph->s2, glyph->t2, glyph->glyph, &color );
				if ( charIndex == cursorPos ) {
					if ( !sys_timeBaseInit ) {
						sys_timeBase = timeGetTime();
						sys_timeBaseInit = 1;
					}
					if ( (((int)(timeGetTime() - sys_timeBase) / 256) & 1) != 0 ) {
						cursorGlyph = &fontInfo->glyphs[cursorChar];
						RB_Text_PaintChar( glyphX, penY - glyphScale * cursorGlyph->vertBearing,
						                   (float)cursorGlyph->imageWidth, (float)cursorGlyph->imageHeight, font, baseScale,
						                   cursorGlyph->s, cursorGlyph->t, cursorGlyph->s2, cursorGlyph->t2, cursorGlyph->glyph, &color );
					}
				}
				if ( fixedWidth != 0.0f )
					penX = penX + fixedWidth;
				else
					penX = glyphScale * glyph->xSkip + penX;
				++charIndex;
		}
	}
	if ( cursorPos == len ) {
		if ( !sys_timeBaseInit ) {
			sys_timeBase = timeGetTime();
			sys_timeBaseInit = 1;
		}
		if ( (((int)(timeGetTime() - sys_timeBase) / 256) & 1) != 0 ) {
			cursorGlyph = &fontInfo->glyphs[cursorChar];
			RB_Text_PaintChar( xOffset + penX, penY - baseScale * cursorGlyph->vertBearing,
			                   (float)cursorGlyph->imageWidth, (float)cursorGlyph->imageHeight, font, baseScale,
			                   cursorGlyph->s, cursorGlyph->t, cursorGlyph->s2, cursorGlyph->t2, cursorGlyph->glyph, &color );
		}
	}
#ifdef SINGLEPLAYER
	RE_SetColor( 0 );
#else
	*(int *)backEnd.color2D = -1;
#endif
	return len;
}

const void *RB_Text_Paint( const textPaintCommand_t *cmd ) {
	return (const char *)cmd
	     + ((RB_Text_PaintWithCursor(
	           cmd->x,
	           cmd->y,
	           cmd->font,
	           cmd->scale,
	           cmd->color,
	           cmd->text,
	           cmd->cursorPos,
	           cmd->cursorChar,
	           cmd->fixedWidth,
	           cmd->style )
	       + 41)
	      & 0xFFFFFFFC);
}

const void *RB_DrawSurfs( const void *data ) {
	const drawSurfsCommand_t *cmd = (const drawSurfsCommand_t *)data;

	if ( tess.numIndexes )
		RB_EndSurface();
	backEnd.refdef = cmd->refdef;
	backEnd.viewParms = cmd->viewParms;
	RB_RenderDrawSurfList( cmd->numDrawSurfs, cmd->drawSurfs );
	return (const void *)(cmd + 1);
}

const void *RB_DrawBuffer( const void *data ) {
	const drawBufferCommand_t *cmd = (const drawBufferCommand_t *)data;
	GLclampf blue;

	qglDrawBuffer( cmd->buffer );
	if ( r_clear->integer ) {
		blue = tr.identityLight * 0.5f;
		qglClearColor( tr.identityLight, 0.0, blue, 1.0 );
		qglClear( GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT );
	}
	return (const void *)(cmd + 1);
}

/*
=================
RB_ShowImages

Draw all the images to the screen, on top of whatever
was there.  This is used to test for texture thrashing.
=================
*/
void RB_ShowImages( void ) {
	int    i;
	float w, h, y;
	float  x;
	int    start;
	int    end;

	if ( !backEnd.projection2D )
		RB_SetGL2D();
	qglClear( GL_COLOR_BUFFER_BIT );
	qglFinish();
	start = ri.Milliseconds();
	GL_Bind( tr.screenImage );
	qglCopyTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, 0, 0, glConfig.vidWidth, glConfig.vidHeight );

	for ( i = 0; i < tr.numImages; ++i ) {
		if ( tr.images[i]->link.textureSheet )   /* images on a texture sheet are not drawn */
			continue;

		tr.showImagesShader->stages[0]->bundle[0].image[0] = tr.images[i];
		RB_BeginSurface( tr.showImagesShader, 3 );

		w = (float)glConfig.vidWidth  * 0.03125f;       /* 32 columns */
		h = (float)glConfig.vidHeight / 24.0f;   /* 24 rows */
		x = i % 32 * w;
		y = i / 32 * h;
		/* show in proportional size in mode 2 */
		if ( r_showImages->integer == 2 ) {
			w = w * tr.images[i]->uploadWidth  * 0.0009765625f;
			h = h * tr.images[i]->uploadHeight * 0.0009765625f;
		}

		tess.texCoords[0][0] = 0.0f;  tess.texCoords[0][1] = 0.0f;
		tess.xyz[0]  = x;           tess.xyz[1]  = y;      tess.xyz[2]  = 0.0f;
		tess.texCoords[0][2] = 1.0f;  tess.texCoords[0][3] = 0.0f;
		tess.xyz[3]  = x + w;       tess.xyz[4]  = y;      tess.xyz[5]  = 0.0f;
		tess.texCoords[0][4] = 1.0f;  tess.texCoords[0][5] = 1.0f;
		tess.xyz[6]  = x + w;       tess.xyz[7]  = y + h;  tess.xyz[8]  = 0.0f;
		tess.texCoords[0][6] = 0.0f;  tess.texCoords[0][7] = 1.0f;
		tess.xyz[9]  = x;           tess.xyz[10] = y + h;  tess.xyz[11] = 0.0f;

		tess.indexes[0] = 0;  tess.indexes[1] = 1;  tess.indexes[2] = 3;
		tess.indexes[3] = 3;  tess.indexes[4] = 1;  tess.indexes[5] = 2;
		tess.numIndexes  = 6;
		tess.numVertexes = 4;
		RB_EndSurface();
	}

	qglFinish();
	end = ri.Milliseconds();
	ri.Printf( PRINT_ALL, "%i msec to draw all images\n", end - start );
}

/*
=================
RB_SaveScreen

Copy the framebuffer into tr.screenImage and record its size ratios.
=================
*/
const void *RB_SaveScreen( const void *data ) {
	const saveScreenCommand_t *cmd = (const saveScreenCommand_t *)data;

	if ( !backEnd.projection2D )
		RB_SetGL2D();
	if ( tess.numVertexes )
		RB_EndSurface();
	RB_EndMultitexture();
	GL_Bind( tr.screenImage );
	qglCopyTexSubImage2D( GL_TEXTURE_2D, 0, 0, 0, 0, 0, glConfig.vidWidth, glConfig.vidHeight );
	tr.screenImageSaveTime = backEnd.refdef.time;
	tr.screenImageSMax = (double)(int)glConfig.vidWidth  / (double)tr.screenImageWidth;
	tr.screenImageTMax = (double)(int)glConfig.vidHeight / (double)tr.screenImageHeight;
	return (const void *)(cmd + 1);
}

/*
=====================
RB_BlendSavedScreen

Fade the saved screen back in over cmd->duration ms as a full-screen quad
(white with a decaying alpha).
=====================
*/
const void *RB_BlendSavedScreen( const void *data ) {
	const blendSavedScreenCommand_t *cmd = (const blendSavedScreenCommand_t *)data;
	int    elapsed;
	int    duration;
	float frac;
	float  scaledAlpha;
	byte   color[4];                     /* white, decaying alpha */

	if ( !backEnd.projection2D )
		RB_SetGL2D();

	elapsed  = backEnd.refdef.time - tr.screenImageSaveTime;
	duration = cmd->duration;
	if ( elapsed < duration ) {
		frac = pow( 0.01f, (double)elapsed / (double)duration );
		if ( frac > 0.99f )
			frac = 0.99f;
		color[0] = 255;
		color[1] = 255;
		color[2] = 255;
		scaledAlpha = frac * 255.0f;
		color[3] = FastRound( scaledAlpha );
		RB_DrawStretchPic( 0.0, 0.0, (float)glConfig.vidWidth, (float)glConfig.vidHeight,
		                   0.0f, tr.screenImageTMax, tr.screenImageSMax, 0.0f, tr.screenImageShader, (int *)color );
	}
	return (const void *)(cmd + 1);
}

static float s_overdrawColors[14][3] = {
	{ 0.00f, 0.00f, 0.00f },
	{ 0.00f, 1.00f, 0.00f },
	{ 0.00f, 1.00f, 1.00f },
	{ 0.00f, 0.00f, 1.00f },
	{ 1.00f, 1.00f, 0.00f },
	{ 1.00f, 0.70f, 0.00f },
	{ 1.00f, 0.00f, 0.00f },
	{ 1.00f, 0.30f, 0.30f },
	{ 1.00f, 0.50f, 0.50f },
	{ 1.00f, 0.00f, 0.70f },
	{ 1.00f, 0.00f, 1.00f },
	{ 0.52f, 0.41f, 0.30f },
	{ 1.00f, 1.00f, 1.00f },
	{ 0.50f, 0.50f, 0.50f }
};
static GLint s_overdrawStencilRefs[14] =
	{ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 20, 40, 80, 200 };

/*
=================
RB_SwapBuffers

Flush debug geometry, optionally measure/colorize stencil overdraw, then end
the frame.
=================
*/
const void *RB_SwapBuffers( const void *data ) {
	const swapBuffersCommand_t *cmd = (const swapBuffersCommand_t *)data;
	int            i;
	long           sum;
	unsigned char *stencilReadback;

	if ( tess.numIndexes )
		RB_EndSurface();
	if ( cls.rendererStarted ) {
		if ( cls.debug.strings )
			re_LocateDebugStrings( cls.debug.strings, cls.debug.numStrings );
		if ( cls.debug.lines )
			re_LocateDebugLines( cls.debug.lines, cls.debug.numLines );
	}
	RB_DrawDebug();
	CL_FlushDebugData( 0 );
	if ( r_showImages->integer )
		RB_ShowImages();

	if ( r_measureOverdraw->integer ) {
		sum = 0;

		/* sum the stencil buffer to count overdraw */
		if ( r_measureOverdraw->integer >= 2 ) {
			stencilReadback = (unsigned char *)ri.Hunk_AllocateTempMemory( glConfig.vidWidth * glConfig.vidHeight );
			qglReadPixels( 0, 0, glConfig.vidWidth, glConfig.vidHeight, GL_STENCIL_INDEX, GL_UNSIGNED_BYTE, stencilReadback );
			for ( i = 0; i < glConfig.vidWidth * glConfig.vidHeight; i++ )
				sum += stencilReadback[i];
			backEnd.pc.c_overDraw = (float)sum + backEnd.pc.c_overDraw;
			ri.Hunk_FreeTempMemory( stencilReadback );
		}

		/* colorize overdraw levels as stacked full-screen quads */
		if ( r_measureOverdraw->integer != 2 ) {
			RB_SetGL2D();
			RB_BeginImmediateMode();
			GL_State( GLS_DEPTHTEST_DISABLE | GLS_SRCBLEND_ONE | GLS_DSTBLEND_ZERO );
			GL_Bind( tr.whiteImage );
			GL_Cull( 2 );                                  /* CT_TWO_SIDED */
			qglLoadIdentity();
			qglStencilOp( GL_KEEP, GL_KEEP, GL_KEEP );

			for ( i = 13; i >= 0; i-- ) {
				qglStencilFunc( GL_GEQUAL, s_overdrawStencilRefs[i], 0xFFFFFFFF );
				RB_glColor3fv( s_overdrawColors[i] );
				RB_glBegin( GL_POLYGON );
				RB_glVertex2f( 0.0f, 0.0f );
				RB_glVertex2f( (float)glConfig.vidWidth, 0.0f );
				RB_glVertex2f( (float)glConfig.vidWidth, (float)glConfig.vidHeight );
				RB_glVertex2f( 0.0f, (float)glConfig.vidHeight );
				RB_glEnd();
			}

			RB_EndImmediateMode();
		}
	}

	if ( !glState.finishCalled )
		qglFinish();
	GLimp_LogComment( "***************** RB_SwapBuffers *****************\n\n\n" );
	if ( !r_swapDelay->integer ) {
		GLimp_EndFrame();
#ifndef SINGLEPLAYER
		backEnd.projection2D = 0;
#endif
	} else {
		qglFlush();
#ifndef SINGLEPLAYER
		backEnd.projection2D = 0;
#endif
		backEnd.endFramePending = 1;
	}
#ifdef SINGLEPLAYER
	backEnd.projection2D = 0;
#endif
	return (const void *)(cmd + 1);
}

/*
==========================
RB_ExecuteRenderCommands

This function will be called syncronously if running without
smp extensions, or asyncronously by another thread.
==========================
*/
void RB_ExecuteRenderCommands( const void *data ) {
	int t1, t2;

	t1 = ri.Milliseconds();
	if ( backEnd.endFramePending ) {
		backEnd.endFramePending = 0;
		GLimp_EndFrame();
	}

	backEnd.dynamicBuffer.freeBytes          = backEnd.dynamicBuffer.capacity;
	backEnd.dynamicBuffer.allocationSequence = 0;
	backEnd.dynamicBuffer.reclaimSequence    = 1;
	backEnd.dynamicBuffer.allocations[0].offset = -1;
	backEnd.dynamicBuffer.currentOffset      = 0;
	backEnd.dynamicBuffer.frameSerial        = tr.dynamicBufferFrameSerial;

	while ( 1 ) {
		switch ( *(const int *)data ) {
			case RC_SET_COLOR:
				data = RB_SetColor( data );
				break;
			case RC_STRETCH_PIC:
				data = RB_StretchPic( data );
				break;
			case RC_STRETCH_PIC_GRADIENT:
				data = RB_StretchPicGradient( data );
				break;
			case RC_STRETCH_PIC_ROTATE:
				data = RB_StretchPicRotate( data );
				break;
			case RC_DRAW_QUAD_PIC:
				data = RB_DrawQuadPic( data );
				break;
			case RC_TEXT_PAINT:
				data = (const char *)data
				     + ((RB_Text_PaintWithCursor(
				           ((const textPaintCommand_t *)data)->x,
				           ((const textPaintCommand_t *)data)->y,
				           ((const textPaintCommand_t *)data)->font,
				           ((const textPaintCommand_t *)data)->scale,
				           ((const textPaintCommand_t *)data)->color,
				           ((const textPaintCommand_t *)data)->text,
				           ((const textPaintCommand_t *)data)->cursorPos,
				           ((const textPaintCommand_t *)data)->cursorChar,
				           ((const textPaintCommand_t *)data)->fixedWidth,
				           ((const textPaintCommand_t *)data)->style )
				       + 41)
				      & 0xFFFFFFFC);
				break;
			case RC_DRAW_SURFS:
				data = RB_DrawSurfs( data );
				break;
			case RC_DRAW_BUFFER:
				data = RB_DrawBuffer( data );
				break;
			case RC_SAVE_SCREEN:
				data = RB_SaveScreen( data );
				break;
			case RC_BLEND_SAVED_SCREEN:
				data = RB_BlendSavedScreen( data );
				break;
			case RC_SWAP_BUFFERS:
				data = RB_SwapBuffers( data );
				break;
			case RC_END_OF_LIST:
			default:
				t2 = ri.Milliseconds();
				backEnd.pc.msec = t2 - t1;
				if ( tr.dynamicBufferMaxFrameSerial < backEnd.dynamicBuffer.frameSerial )
					tr.dynamicBufferMaxFrameSerial = backEnd.dynamicBuffer.frameSerial;
				return;
		}
	}
}
