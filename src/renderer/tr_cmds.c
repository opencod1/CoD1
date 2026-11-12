#include "../qcommon/qcommon.h"
#include "tr_local.h"

#define R_COLOR_SCALE 255.0f

/* commands.used stops short of the buffer's end, so an RC_END_OF_LIST marker
 * always fits */
#define R_CMD_USABLE_BYTES    ( MAX_RENDER_COMMANDS - 8 )
#define R_CMD_LIST            ( &backEndData->commands )


/*
=======================
R_PerformanceCounters

Fill in the client's statistics, print the r_speeds report, then clear the
front-end (tr.pc) and back-end (backEnd.pc) counters for the next frame.
=======================
*/
void R_PerformanceCounters( void ) {
	trStatistics_t *stats;
	int                 imageMemory, lightmapMemory, textureMemory;

	if ( com_statmon->integer )
		R_SumOfUsedImages( 0, 0, 0 );

	if ( tr.stats ) {
		tr.stats->c_indexes = backEnd.pc.c_indexes;
		tr.stats->c_totalIndexes = backEnd.pc.c_totalIndexes;
		tr.stats->c_vertexes = backEnd.pc.c_vertexes;
		tr.stats->c_drawCalls = backEnd.pc.c_drawCalls;
		R_SumOfUsedImages( &tr.stats->c_imageMemory, &tr.stats->c_lightmapMemory, &tr.stats->c_textureMemory );
		tr.stats->dc = backEnd.pc.c_overDraw / (float)(int)(glConfig.vidWidth * glConfig.vidHeight);
		tr.stats->c_refents = r_numentities;
	}

	if ( !r_speeds->integer ) {
		/* clear the counters even if we aren't printing */
		memset( &tr.pc, 0, sizeof( tr.pc ) );
		memset( &backEnd.pc, 0, sizeof( backEnd.pc ) );
		return;
	}

	if ( r_speeds->integer == 1 ) {
		R_SumOfUsedImages( &imageMemory, &lightmapMemory, &textureMemory );
		ri.Printf(
			PRINT_ALL,
			"%i/%i shaders/surfs %i leafs %i verts %i/%i tris %.2f/%.2f/%.2f MB %.2f dc\n",
			backEnd.pc.c_shaders,
			backEnd.pc.c_surfaces,
			tr.pc.c_leafs,
			backEnd.pc.c_vertexes,
			backEnd.pc.c_indexes / 3,
			backEnd.pc.c_totalIndexes / 3,
			(float)textureMemory  / ( 1024.0f * 1024.0f ),
			(float)(imageMemory - lightmapMemory) / ( 1024.0f * 1024.0f ),
			(float)imageMemory    / ( 1024.0f * 1024.0f ),
			backEnd.pc.c_overDraw / (float)(int)(glConfig.vidWidth * glConfig.vidHeight) );
	} else if ( r_speeds->integer == 2 ) {
		ri.Printf(
			PRINT_ALL,
			"(patch) %i sin %i sclip  %i sout %i bin %i bclip %i bout\n",
			tr.pc.c_sphere_cull_patch_in,
			tr.pc.c_sphere_cull_patch_clip,
			tr.pc.c_sphere_cull_patch_out,
			tr.pc.c_box_cull_patch_in,
			tr.pc.c_box_cull_patch_clip,
			tr.pc.c_box_cull_patch_out );
	} else if ( r_speeds->integer == 3 ) {
		ri.Printf( PRINT_ALL, "viewcluster: %i\n", tr.viewCluster );
	} else if ( r_speeds->integer == 4 ) {
		if ( backEnd.pc.c_dlightVertexes )
			ri.Printf(
				PRINT_ALL,
				"dlight srf:%i  culled:%i  verts:%i  tris:%i\n",
				tr.pc.c_dlightSurfaces,
				tr.pc.c_dlightSurfacesCulled,
				backEnd.pc.c_dlightVertexes,
				backEnd.pc.c_dlightIndexes / 3 );
	} else if ( r_speeds->integer == 6 ) {
		ri.Printf(
			PRINT_ALL,
			"flare adds:%i tests:%i renders:%i\n",
			backEnd.pc.c_flareAdds,
			backEnd.pc.c_flareTests,
			backEnd.pc.c_flareRenders );
	}

	memset( &tr.pc, 0, sizeof( tr.pc ) );
	memset( &backEnd.pc, 0, sizeof( backEnd.pc ) );
}

/*
=======================
R_IssueRenderCommands

Terminate the current command list and hand it to the back end.
=======================
*/
void R_IssueRenderCommands( int runPerformanceCounters ) {
	renderCommandList_t *cmdList;

	cmdList = R_CMD_LIST;
	*(int *)( cmdList->cmds + cmdList->used ) = RC_END_OF_LIST;
	cmdList->used = 0;
	if ( runPerformanceCounters )
		R_PerformanceCounters();
	if ( !r_skipBackEnd->integer )
		RB_ExecuteRenderCommands( cmdList->cmds );
}

/*
====================
R_SyncRenderThread

Issue any pending commands and wait for them to complete.
After exiting, the render thread will have completed its work
and will remain idle and the main thread is free to issue
OpenGL calls until R_IssueRenderCommands is called.
====================
*/
void R_SyncRenderThread( void ) {
	if ( !tr.registered )
		return;
	R_IssueRenderCommands( qfalse );
}

/*
====================
R_GetCommandBuffer

Reserve bytes bytes in the command buffer, dropping the command (returning 0)
when it would not fit.
====================
*/
void *R_GetCommandBuffer( unsigned int bytes ) {
	renderCommandList_t *cmdList;

	cmdList = R_CMD_LIST;
	if ( cmdList->used + bytes > R_CMD_USABLE_BYTES ) {
		if ( bytes > R_CMD_USABLE_BYTES )
			ri.Error( ERR_FATAL, "\x15" "R_GetCommandBuffer: bad size %i", bytes );
		return NULL;
	}
	cmdList->used += bytes;
	return cmdList->cmds + cmdList->used - bytes;
}

/*
==================
R_AddDrawSurfCmd

Queue the sorted draw-surface list along with a snapshot of the refdef and
view.
==================
*/
void R_AddDrawSurfCmd( int numDrawSurfs, drawSurf_t *drawSurfs ) {
	renderCommandList_t *cmdList;
	drawSurfsCommand_t  *cmd;
	unsigned int         newUsed;

	cmdList = R_CMD_LIST;
	newUsed = cmdList->used + sizeof( drawSurfsCommand_t );
	if ( newUsed <= R_CMD_USABLE_BYTES ) {
		cmdList->used = newUsed;
		cmd    = (drawSurfsCommand_t *)( cmdList->cmds + cmdList->used - sizeof( drawSurfsCommand_t ) );
		if ( cmd ) {
			cmd->commandId    = RC_DRAW_SURFS;
			cmd->drawSurfs    = drawSurfs;
			cmd->numDrawSurfs = numDrawSurfs;
			cmd->refdef       = tr.refdef;
			cmd->viewParms    = tr.viewParms;
		}
	}
}

/*
=================
RE_SetColor

Passing NULL will set the color to white
=================
*/
void RE_SetColor( const float *rgba ) {
#ifndef SINGLEPLAYER
	renderCommandList_t *cmdList;
#endif
	setColorCommand_t   *cmd;
	const float         *srcColor;
#ifndef SINGLEPLAYER
	unsigned int         newUsed;
#endif
	int                  ret;

#ifdef SINGLEPLAYER
	cmd = (setColorCommand_t *)R_GetCommandBuffer( sizeof( setColorCommand_t ) );
#else
	cmdList = R_CMD_LIST;
	newUsed = cmdList->used + sizeof( setColorCommand_t );
	if ( newUsed > R_CMD_USABLE_BYTES )
		return;
	cmdList->used = newUsed;
	cmd = (setColorCommand_t *)( cmdList->cmds + cmdList->used - sizeof( setColorCommand_t ) );
#endif
	if ( !cmd )
		return;
	cmd->commandId = RC_SET_COLOR;
	srcColor = rgba ? rgba : colorWhite;
	cmd->color[0] = (byte)( srcColor[0] * R_COLOR_SCALE );
	cmd->color[1] = (byte)( srcColor[1] * R_COLOR_SCALE );
	cmd->color[2] = (byte)( srcColor[2] * R_COLOR_SCALE );
	ret = (int)(__int64)( srcColor[3] * R_COLOR_SCALE );
	cmd->color[3] = (byte)ret;
}


/*
=================
RE_StretchPic
=================
*/
void RE_StretchPic( float x, float y, float w, float h,
                                    float s1, float t1, float s2, float t2, qhandle_t hShader ) {
#ifdef SINGLEPLAYER
	stretchPicCommand_t *cmd;

	cmd = (stretchPicCommand_t *)R_GetCommandBuffer( sizeof( stretchPicCommand_t ) );
#else
	renderCommandList_t *cmdList;
	stretchPicCommand_t *cmd;
	unsigned int         newUsed;

	cmdList = R_CMD_LIST;
	newUsed = cmdList->used + sizeof( stretchPicCommand_t );
	if ( newUsed > R_CMD_USABLE_BYTES )
		return;
	cmdList->used = newUsed;
	cmd = (stretchPicCommand_t *)( cmdList->cmds + cmdList->used - sizeof( stretchPicCommand_t ) );
#endif
	if ( !cmd )
		return;
	cmd->commandId = RC_STRETCH_PIC;
	cmd->shader = R_GetShaderByHandle( hShader );
	cmd->x  = x;
	cmd->y  = y;
	cmd->w  = w;
	cmd->h  = h;
	cmd->s1 = s1;
	cmd->t1 = t1;
	cmd->s2 = s2;
	cmd->t2 = t2;
}

/*
=======================
RE_StretchPicGradient

A NULL gradientColor selects white.
=======================
*/
void RE_StretchPicGradient( float x, float y, float w, float h,
                                   float s1, float t1, float s2, float t2,
                                   qhandle_t hShader, const float *gradientColor, int gradientType ) {
	static float                 colorWhite[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
#ifndef SINGLEPLAYER
	renderCommandList_t         *cmdList;
#endif
	stretchPicGradientCommand_t *cmd;
	const float                 *srcColor;
#ifndef SINGLEPLAYER
	unsigned int                 newUsed;
#endif
	int                          ret;

#ifdef SINGLEPLAYER
	cmd = (stretchPicGradientCommand_t *)R_GetCommandBuffer( sizeof( stretchPicGradientCommand_t ) );
#else
	cmdList = R_CMD_LIST;
	newUsed = cmdList->used + sizeof( stretchPicGradientCommand_t );
	if ( newUsed > R_CMD_USABLE_BYTES )
		return;
	cmdList->used = newUsed;
	cmd = (stretchPicGradientCommand_t *)( cmdList->cmds + cmdList->used - sizeof( stretchPicGradientCommand_t ) );
#endif
	if ( !cmd )
		return;
	cmd->commandId = RC_STRETCH_PIC_GRADIENT;
	cmd->shader = R_GetShaderByHandle( hShader );
	cmd->x  = x;
	cmd->y  = y;
	cmd->w  = w;
	cmd->h  = h;
	cmd->s1 = s1;
	cmd->t1 = t1;
	cmd->s2 = s2;
	cmd->t2 = t2;
	srcColor = gradientColor ? gradientColor : colorWhite;
	cmd->gradientColor[0] = (byte)( srcColor[0] * R_COLOR_SCALE );
	cmd->gradientColor[1] = (byte)( srcColor[1] * R_COLOR_SCALE );
	cmd->gradientColor[2] = (byte)( srcColor[2] * R_COLOR_SCALE );
	ret = (int)(__int64)( srcColor[3] * R_COLOR_SCALE );
	cmd->gradientColor[3] = (byte)ret;
	cmd->gradientType = gradientType;
}

/*
=====================
RE_StretchPicRotate

angle is in degrees.
=====================
*/
void RE_StretchPicRotate( float x, float y, float w, float h,
                                  float s1, float t1, float s2, float t2,
                                  float angle, qhandle_t hShader ) {
#ifdef SINGLEPLAYER
	stretchPicRotateCommand_t *cmd;

	cmd = (stretchPicRotateCommand_t *)R_GetCommandBuffer( sizeof( stretchPicRotateCommand_t ) );
#else
	renderCommandList_t       *cmdList;
	stretchPicRotateCommand_t *cmd;
	unsigned int               newUsed;

	cmdList = R_CMD_LIST;
	newUsed = cmdList->used + sizeof( stretchPicRotateCommand_t );
	if ( newUsed > R_CMD_USABLE_BYTES )
		return;
	cmdList->used = newUsed;
	cmd = (stretchPicRotateCommand_t *)( cmdList->cmds + cmdList->used - sizeof( stretchPicRotateCommand_t ) );
#endif
	if ( !cmd )
		return;
	cmd->commandId = RC_STRETCH_PIC_ROTATE;
	cmd->shader = R_GetShaderByHandle( hShader );
	cmd->x  = x;
	cmd->y  = y;
	cmd->w  = w;
	cmd->h  = h;
	cmd->s1 = s1;
	cmd->t1 = t1;
	cmd->s2 = s2;
	cmd->t2 = t2;
	cmd->angle = AngleMod( angle );
}

/*
=================
RE_DrawQuadPic

Draw a quad with explicit corner positions and texture coordinates.
=================
*/
void RE_DrawQuadPic( const float (*positions)[2], const float (*texCoords)[2], qhandle_t hShader ) {
#ifdef SINGLEPLAYER
	drawQuadPicCommand_t *cmd;
#else
	renderCommandList_t  *cmdList;
	drawQuadPicCommand_t *cmd;
	unsigned int          newUsed;
#endif
	int                   i;

#ifdef SINGLEPLAYER
	cmd = (drawQuadPicCommand_t *)R_GetCommandBuffer( sizeof( drawQuadPicCommand_t ) );
#else
	cmdList = R_CMD_LIST;
	newUsed = cmdList->used + sizeof( drawQuadPicCommand_t );
	if ( newUsed > R_CMD_USABLE_BYTES )
		return;
	cmdList->used = newUsed;
	cmd = (drawQuadPicCommand_t *)( cmdList->cmds + cmdList->used - sizeof( drawQuadPicCommand_t ) );
#endif
	if ( !cmd )
		return;
	cmd->commandId = RC_DRAW_QUAD_PIC;
	cmd->shader = R_GetShaderByHandle( hShader );
	for ( i = 0; i < 4; ++i ) {
		cmd->positions[i][0] = positions[i][0];
		cmd->positions[i][1] = positions[i][1];
		cmd->texCoords[i][0] = texCoords[i][0];
		cmd->texCoords[i][1] = texCoords[i][1];
	}
}

void RE_BeginFrame( int stereoFrame ) {
	renderCommandList_t *cmdList;
	drawBufferCommand_t *cmd;
	unsigned int         newUsed;
	int                  err;

	if ( !tr.registered )
		return;

	glState.finishCalled = 0;
	++tr.frameCount;
	tr.frameSceneNum = 0;

	if ( r_measureOverdraw->integer ) {
		if ( glConfig.stencilBits < 4 ) {
			ri.Printf( PRINT_ALL, "Warning: not enough stencil bits to measure overdraw: %d\n", glConfig.stencilBits );
			ri.Cvar_Set( "r_measureOverdraw", "0" );
			r_measureOverdraw->modified = 0;
		} else if ( r_shadows->integer == 2 ) {
			ri.Printf( PRINT_ALL, "Warning: stencil shadows and overdraw measurement are mutually exclusive\n" );
			ri.Cvar_Set( "r_measureOverdraw", "0" );
			r_measureOverdraw->modified = 0;
		} else {
			R_SyncRenderThread();
			qglEnable( GL_STENCIL_TEST );
			qglStencilMask( 0xFFFFFFFFu );
			qglClearStencil( 0 );
			qglStencilFunc( GL_ALWAYS, 0, 0xFFFFFFFFu );
			qglStencilOp( GL_KEEP, GL_INCR, GL_INCR );
		}
		r_measureOverdraw->modified = 0;
	} else {
		if ( r_measureOverdraw->modified ) {
			R_SyncRenderThread();
			qglDisable( GL_STENCIL_TEST );
		}
		r_measureOverdraw->modified = 0;
	}

	if ( r_textureMode->modified ) {
		R_SyncRenderThread();
		GL_TextureMode( r_textureMode->string );
		r_textureMode->modified = 0;
	}

	R_SetHwLightGlobals();

	if ( qglPNTrianglesiATI ) {
		if ( r_ati_truform_tess->modified ) {
			r_ati_truform_tess->modified = 0;
			if ( r_ati_truform_tess->value > (float)glConfig.ATIMaxTruformTess )
				ri.Cvar_Set( "r_ati_truform_tess", va( "%d", glConfig.ATIMaxTruformTess ) );
			qglPNTrianglesiATI( GL_PN_TRIANGLES_TESSELATION_LEVEL_ATI, r_ati_truform_tess->integer );
		}

		if ( r_ati_truform_pointmode->modified ) {
			r_ati_truform_pointmode->modified = 0;
			if ( !Q_stricmp( r_ati_truform_pointmode->string, "LINEAR" ) ) {
				glConfig.ATIPointMode = GL_PN_TRIANGLES_POINT_MODE_LINEAR_ATI;
			} else if ( !Q_stricmp( r_ati_truform_pointmode->string, "CUBIC" ) ) {
				glConfig.ATIPointMode = GL_PN_TRIANGLES_POINT_MODE_CUBIC_ATI;
			} else {
				glConfig.ATIPointMode = GL_PN_TRIANGLES_POINT_MODE_CUBIC_ATI;
				ri.Cvar_Set( "r_ati_truform_pointmode", "LINEAR" );
			}
			qglPNTrianglesiATI( GL_PN_TRIANGLES_POINT_MODE_ATI, glConfig.ATIPointMode );
		}

		if ( r_ati_truform_normalmode->modified ) {
			r_ati_truform_normalmode->modified = 0;
			if ( !Q_stricmp( r_ati_truform_normalmode->string, "LINEAR" ) ) {
				glConfig.ATINormalMode = GL_PN_TRIANGLES_NORMAL_MODE_LINEAR_ATI;
			} else if ( !Q_stricmp( r_ati_truform_normalmode->string, "QUADRATIC" ) ) {
				glConfig.ATINormalMode = GL_PN_TRIANGLES_NORMAL_MODE_QUADRATIC_ATI;
			} else {
				glConfig.ATINormalMode = GL_PN_TRIANGLES_NORMAL_MODE_LINEAR_ATI;
				ri.Cvar_Set( "r_ati_truform_normalmode", "LINEAR" );
			}
			qglPNTrianglesiATI( GL_PN_TRIANGLES_NORMAL_MODE_ATI, glConfig.ATINormalMode );
		}
	}

	if ( glConfig.NVFogAvailable && r_nv_fogdist_mode->modified ) {
		r_nv_fogdist_mode->modified = 0;
		R_SetNVFogMode();
	}

	if ( r_gamma->modified ) {
		r_gamma->modified = 0;
		R_SyncRenderThread();
		R_SetColorMappings();
	}

	if ( glConfig.ARBVertexBufferObject && r_vbo_paranoia->integer ) {
		R_IncrementalRefreshOptimizedWorldSurfaces_ARB();
		R_IncrementalRefreshStaticModels_ARB( 3 );
		R_IncrementalRefreshXModels_ARB( 3 );
	}

	if ( !r_ignoreGLErrors->integer ) {
		R_SyncRenderThread();
		err = qglGetError();
		if ( err )
			ri.Error( ERR_FATAL, "\x15" "RE_BeginFrame() - glGetError() failed (0x%x)!\n", err );
	}

	/* draw buffer stuff */
	cmdList = R_CMD_LIST;
	newUsed = cmdList->used + sizeof( drawBufferCommand_t );
	if ( newUsed > R_CMD_USABLE_BYTES )
		return;
	cmdList->used = newUsed;
	cmd = (drawBufferCommand_t *)( cmdList->cmds + cmdList->used - sizeof( drawBufferCommand_t ) );
	if ( !cmd )
		return;

	cmd->commandId = RC_DRAW_BUFFER;

	if ( glConfig.stereoEnabled ) {
		if ( stereoFrame == 1 )
			cmd->buffer = GL_BACK_LEFT;
		else if ( stereoFrame == 2 )
			cmd->buffer = GL_BACK_RIGHT;
		else
			ri.Error( ERR_FATAL, "\x15" "RE_BeginFrame: Stereo is enabled, but stereoFrame was %i", stereoFrame );
	} else {
		if ( stereoFrame )
			ri.Error( ERR_FATAL, "\x15" "RE_BeginFrame: Stereo is disabled, but stereoFrame was %i", stereoFrame );
		if ( !Q_stricmp( r_drawBuffer->string, "GL_FRONT" ) )
			cmd->buffer = GL_FRONT;
		else
			cmd->buffer = GL_BACK;
	}
}

/*
=================
RE_EndFrame

Returns the number of msec spent in the back end
=================
*/
void RE_EndFrame( int *frontEndMsec, int *backEndMsec ) {
	if ( !tr.registered )
		return;

	*(int *)( backEndData->commands.cmds + backEndData->commands.used ) = RC_SWAP_BUFFERS;
	backEndData->commands.used += sizeof( swapBuffersCommand_t );

	R_IssueRenderCommands( qtrue );

	backEndData->commands.used = 0;
	r_firstSceneDrawSurf = 0;
	r_numdlights         = 0;
	r_firstSceneDlight   = 0;
	r_numcoronas         = 0;
	r_firstSceneCorona   = 0;
	r_numentities        = 0;
	r_firstSceneEntity   = 0;
	r_numpolys           = 0;
	r_firstScenePoly     = 0;
	r_numpolyverts       = 0;

	if ( frontEndMsec )
		*frontEndMsec = tr.frontEndMsec;
	tr.frontEndMsec = 0;
	if ( backEndMsec )
		*backEndMsec = backEnd.pc.msec;
	backEnd.pc.msec = 0;
}

void RE_SaveScreen( void ) {
	renderCommandList_t *cmdList;
	saveScreenCommand_t *cmd;
	unsigned int         newUsed;

	cmdList = R_CMD_LIST;
	newUsed = cmdList->used + sizeof( saveScreenCommand_t );
	if ( newUsed <= R_CMD_USABLE_BYTES ) {
		cmdList->used = newUsed;
		cmd    = (saveScreenCommand_t *)( cmdList->cmds + cmdList->used - sizeof( saveScreenCommand_t ) );
		if ( cmd )
			cmd->commandId = RC_SAVE_SCREEN;
	}
}

void RE_BlendSavedScreen( int duration ) {
	renderCommandList_t       *cmdList;
	blendSavedScreenCommand_t *cmd;
	unsigned int               newUsed;

	if ( duration <= 0 )
		return;

	cmdList = R_CMD_LIST;
	newUsed = cmdList->used + sizeof( blendSavedScreenCommand_t );
	if ( newUsed <= R_CMD_USABLE_BYTES ) {
		cmdList->used = newUsed;
		cmd = (blendSavedScreenCommand_t *)( cmdList->cmds + cmdList->used - sizeof( blendSavedScreenCommand_t ) );
		if ( cmd ) {
			cmd->commandId = RC_BLEND_SAVED_SCREEN;
			cmd->duration  = duration;
		}
	}
}

void RE_TrackStatistics( trStatistics_t *statistics ) {
	tr.stats = statistics;
}

#define SURFACEPARM_FIRST 22    /* the flag keywords follow the surface types */

int RE_PickShader( float *start, float *dir, char *shaderName,
                           char *surfaceNames, char *contentsNames, size_t size ) {
	trace_t trace;
	float   end[3];
	int     i;
	int     surfaceType;
	size_t  surfaceLen;
	size_t  contentsLen;

	end[0] = (float)dir[0] * 262144.0f + start[0];
	end[1] = (float)dir[1] * 262144.0f + start[1];
	end[2] = (float)dir[2] * 262144.0f + start[2];

	CM_BoxTrace( &trace, start, end, 0, 0, 0, 260308983, 0 );

	if ( trace.startsolid || trace.allsolid )
		return 0;
	if ( trace.fraction == 1.0f )
		return 0;
	if ( !trace.material )
		return 0;

	strcpy( shaderName, (const char *)trace.material );

	surfaceNames[0] = 0;
	surfaceNames[size - 1] = 0;
	contentsNames[0] = 0;
	contentsNames[size - 1] = 0;

	surfaceType = ( trace.surfaceFlags >> 20 ) & 0x1F;
	if ( surfaceType > 0 && surfaceType < 23 )
		strncpy( surfaceNames, infoParms[surfaceType - 1].name, size );
	else
		strncpy( surfaceNames, "^1default^7", size );

	if ( surfaceNames[size - 1] )
		return 0;
	surfaceLen = strlen( surfaceNames );

	if ( ( trace.contents & 1 ) != 0 )
		strncpy( contentsNames, "solid", size );
	else
		strncpy( contentsNames, "^3nonsolid^7", size );

	if ( contentsNames[size - 1] )
		return 0;
	contentsLen = strlen( contentsNames );

	for ( i = SURFACEPARM_FIRST; infoParms[i].name; i++ ) {
		if ( ( trace.surfaceFlags & infoParms[i].surfaceFlags ) != 0 ) {
			surfaceNames[surfaceLen] = ' ';
			surfaceLen++;
			strncpy( surfaceNames + surfaceLen, infoParms[i].name, size - surfaceLen );
			if ( surfaceNames[size - 1] )
				return 0;
			surfaceLen += strlen( surfaceNames + surfaceLen );
		}

		if ( ( trace.contents & infoParms[i].contents ) != 0 ) {
			contentsNames[contentsLen] = ' ';
			contentsLen++;
			strncpy( contentsNames + contentsLen, infoParms[i].name, size - contentsLen );
			if ( contentsNames[size - 1] )
				return 0;
			contentsLen += strlen( contentsNames + contentsLen );
		}
	}

	return 1;
}
