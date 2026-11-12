#include "../qcommon/qcommon.h"
#include "tr_local.h"


void RB_glColor4fv( const float *v );

void RB_DrawDebugPolys( void ) {
	debugPolygon_t *polys;
	GLenum          nvDisable;
	int             fogNum;
	int             i;

	if ( !tr.debug.polygonCount )
		return;

	/* select the hunk vertex storage */
	if ( glState.currentStorageMode != 3 ) {
		if ( glConfig.NVVertexArrayRange ) {
			if ( glConfig.NVVertexArrayRange == 1 )
				qglDisableClientState( GL_VERTEX_ARRAY_RANGE_NV );
			else
				qglDisableClientState( GL_VERTEX_ARRAY_RANGE_WITHOUT_FLUSH_NV );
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

	GL_Bind( tr.whiteImage );
	GL_ClientState( GLS_CLIENT_VERTEX_ARRAY );
	qglVertexPointer( 3, GL_FLOAT, 0, tr.debug.polygonVertices );
	qglLoadMatrixf( tr.viewParms.world.modelMatrix );
	qglMatrixMode( GL_PROJECTION );
	qglLoadMatrixf( tr.viewParms.projectionMatrix );
	qglMatrixMode( GL_MODELVIEW );
	if ( (glState.glStateBits & GLS_FOG) != 0 ) {
		qglDisable( GL_FOG );
		glState.glStateBits &= ~GLS_FOG;
	}
	if ( qglLockArraysEXT )
		qglLockArraysEXT( 0, tr.debug.polygonVertexCount );
	if ( glState.faceCulling != 2 ) {
		qglDisable( GL_CULL_FACE );
		glState.faceCulling = 2;
	}

	for ( i = 0; i < tr.debug.polygonCount; ++i ) {
		GL_State( GLS_DEPTHMASK_TRUE | GLS_SRCBLEND_SRC_ALPHA | GLS_DSTBLEND_ONE_MINUS_SRC_ALPHA ); /* filled, alpha-blended */
		qglColor4fv( tr.debug.polygons[i].color );
		qglDrawArrays( GL_POLYGON, tr.debug.polygons[i].firstVert, tr.debug.polygons[i].vertCount );

		GL_State( GLS_DEPTHMASK_TRUE | GLS_POLYMODE_LINE ); /* wireframe overlay */
		qglDepthRange( 0.0, 0.0 );
		qglColor3fv( tr.debug.polygons[i].color );
		qglDrawArrays( GL_POLYGON, tr.debug.polygons[i].firstVert, tr.debug.polygons[i].vertCount );
		qglDepthRange( 0.0, 1.0 );
	}

	tr.debug.polygonCount = 0;
	tr.debug.polygonVertexCount = 0;
	if ( qglUnlockArraysEXT )
		qglUnlockArraysEXT();

	/* restore fog if it was on for this view */
	if ( !backEnd.projection2D && (glState.glStateBits & GLS_FOG) == 0 ) {
		if ( r_fog->integer ) {
			fogNum = glfogsettings[2].registered;
			if ( (backEnd.refdef.rdflags & RDF_SKYBOXPORTAL) == 0 )
				fogNum = glfogNum;
			if ( fogNum ) {
				qglEnable( GL_FOG );
				glState.glStateBits |= GLS_FOG;
			}
		}
	}
}

void RB_DrawDebugLines( int lineCount, trDebugLine_t *lines ) {
	int fogNum;
	int i;

	if ( !lineCount )
		return;

	GL_Bind( tr.whiteImage );
	RB_BeginImmediateMode();
	qglLoadMatrixf( tr.viewParms.world.modelMatrix );
	qglMatrixMode( GL_PROJECTION );
	qglLoadMatrixf( tr.viewParms.projectionMatrix );
	qglMatrixMode( GL_MODELVIEW );

	for ( i = 0; i < lineCount; ++i ) {
		trDebugLine_t *line = &lines[i];

		GL_State( line->depthTest ? GLS_DEPTHMASK_TRUE : GLS_DEPTHMASK_TRUE | GLS_DEPTHTEST_DISABLE );
		tr.debug.immediateMode = GL_LINES;
		RB_glColor4fv( line->color );
		RB_glVertex3f( line->start[0], line->start[1], line->start[2] );
		RB_glVertex3f( line->end[0], line->end[1], line->end[2] );
		qglDrawArrays( tr.debug.immediateMode, 0, tr.debug.immediateVertexCount );
		tr.debug.immediateVertexCount = 0;
		tr.debug.immediateMode = 0;
	}

	/* drop immediate mode, restore fog and the vertex array */
	tr.debug.immediateModeActive = 0;
	if ( !backEnd.projection2D && (glState.glStateBits & GLS_FOG) == 0 ) {
		if ( r_fog->integer ) {
			fogNum = glfogsettings[2].registered;
			if ( (backEnd.refdef.rdflags & RDF_SKYBOXPORTAL) == 0 )
				fogNum = glfogNum;
			if ( fogNum ) {
				qglEnable( GL_FOG );
				glState.glStateBits |= GLS_FOG;
			}
		}
	}
	qglVertexPointer( 3, GL_FLOAT, 0, tess.xyz );
}

/*
=====================
RB_DrawDebugStrings

Draw each label as camera-facing glyph quads: first a black drop-shadow quad
offset by diagonal, then the text-colored quad.
=====================
*/
void RB_DrawDebugStrings( int stringCount, trDebugString_t *strings ) {
	byte shadowColor[4];      /* opaque black */
	int  currentGlyphShader;
	int  i;

	shadowColor[0] = 0;
	shadowColor[1] = 0;
	shadowColor[2] = 0;
	shadowColor[3] = 255;
	if ( !stringCount )
		return;

	if ( !tr.debug.font ) {
		tr.debug.font = Z_MallocInternal( sizeof( *tr.debug.font ) );
		RE_RegisterFont( "fonts/normalFont", 16, tr.debug.font, 1 );
	}
	qglLoadMatrixf( tr.viewParms.world.modelMatrix );
	qglMatrixMode( GL_PROJECTION );
	qglLoadMatrixf( tr.viewParms.projectionMatrix );
	qglMatrixMode( GL_MODELVIEW );
	qglDepthRange( 0.0, 0.0 );

	currentGlyphShader = -1;
	for ( i = 0; i < stringCount; ++i ) {
		trDebugString_t       *str = &strings[i];
		int    j;
		byte   textColor[4];
		float halfScale;
		float  right[3];
		float  up[3];
		float  diagonal[3];
		float  origin[3];

		/* clamp each color component to [0,1] and pack as RGBA8 */
		textColor[0] = (byte)((float)max( 0.0f, min( 1.0f, str->color[0] ) ) * 255.0f);
		textColor[1] = (byte)((float)max( 0.0f, min( 1.0f, str->color[1] ) ) * 255.0f);
		textColor[2] = (byte)((float)max( 0.0f, min( 1.0f, str->color[2] ) ) * 255.0f);
		textColor[3] = (byte)((float)max( 0.0f, min( 1.0f, str->color[3] ) ) * 255.0f);

		VectorCopy( str->xyz, origin );
		right[0] = backEnd.refdef.viewaxis[1][0] * (str->scale * 0.5f);
		right[1] = backEnd.refdef.viewaxis[1][1] * (str->scale * 0.5f);
		right[2] = backEnd.refdef.viewaxis[1][2] * (str->scale * 0.5f);
		up[0] = backEnd.refdef.viewaxis[2][0] * (str->scale * 0.5f);
		up[1] = backEnd.refdef.viewaxis[2][1] * (str->scale * 0.5f);
		up[2] = backEnd.refdef.viewaxis[2][2] * (str->scale * 0.5f);
		VectorAdd( up, right, diagonal );
		VectorScale( diagonal, -2.0f, diagonal );

		for ( j = 0; str->text[j]; j++ ) {
			const glyphInfo_t *glyph = &tr.debug.font->glyphs[(unsigned char)str->text[j]];
			float  widthOffset[3];
			float  heightOffset[3];
			float  glyphOrigin[3];
			float advance;

			if ( currentGlyphShader != glyph->glyph ) {
				int storage;

				currentGlyphShader = glyph->glyph;
				backEnd.currentEntity = &backEnd.debugEntity;
				storage = tr.vertexStorageMode;
				if ( tr.vertexStorageMode != glState.currentStorageMode ) {
					if ( glConfig.NVVertexArrayRange ) {
						RB_SelectStorageNV( tr.vertexStorageMode );
					} else if ( glConfig.ATIVertexArrayObject && tr.vertexStorageMode == 3 ) {
						qglVertexPointer( tess.vertexComponentCount, GL_FLOAT, 0, tess.xyz );
						qglNormalPointer( GL_FLOAT, 12, tess.normal );
						qglTexCoordPointer( 2, GL_FLOAT, 0, tess.svars.activeTexCoords[0] );
					}
					glState.currentStorageMode = storage;
				}
				RB_BeginSurface( tr.shaders[currentGlyphShader], 3 );
			}

			widthOffset[0] = (float)glyph->imageWidth * right[0];
			widthOffset[1] = (float)glyph->imageWidth * right[1];
			widthOffset[2] = (float)glyph->imageWidth * right[2];
			heightOffset[0] = (float)glyph->imageHeight * up[0];
			heightOffset[1] = (float)glyph->imageHeight * up[1];
			heightOffset[2] = (float)glyph->imageHeight * up[2];

			glyphOrigin[0] = origin[0] - (float)glyph->imageWidth * right[0];
			glyphOrigin[1] = origin[1] - (float)glyph->imageWidth * right[1];
			glyphOrigin[2] = origin[2] - (float)glyph->imageWidth * right[2];
			glyphOrigin[0] = ((float)glyph->vertBearing + glyph->vertBearing - glyph->imageHeight) * up[0] + glyphOrigin[0];
			glyphOrigin[1] = ((float)glyph->vertBearing + glyph->vertBearing - glyph->imageHeight) * up[1] + glyphOrigin[1];
			glyphOrigin[2] = ((float)glyph->vertBearing + glyph->vertBearing - glyph->imageHeight) * up[2] + glyphOrigin[2];

			/* drop shadow quad (offset by diagonal), then the text quad */
			VectorAdd( glyphOrigin, diagonal, glyphOrigin );
			RB_AddQuadStampExt( glyphOrigin, widthOffset, heightOffset, (int *)shadowColor,
			                    glyph->s, glyph->t, glyph->s2, glyph->t2 );
			VectorSubtract( glyphOrigin, diagonal, glyphOrigin );
			RB_AddQuadStampExt( glyphOrigin, widthOffset, heightOffset, (int *)textColor,
			                    glyph->s, glyph->t, glyph->s2, glyph->t2 );

			advance = glyph->xSkip * -2.0f;
			VectorMA( origin, advance, right, origin );
		}
	}

	RB_EndSurface();
	qglDepthRange( 0.0, 1.0 );
}

void RB_AddPlumeStrings( void ) {
	int    i;
	int    elapsed;
	float sway;
	float  labelOrigin[3];

	for ( i = 0; i < tr.debug.plumeCount; ) {
		elapsed = tr.refdef.time - tr.debug.plumes[i].startTime;
		if ( elapsed < 0 || elapsed > tr.debug.plumes[i].duration ) {
			/* expired -- swap the last plume into this slot and re-test it */
			--tr.debug.plumeCount;
			tr.debug.plumes[i] = tr.debug.plumes[tr.debug.plumeCount];
			continue;
		}

		tr.debug.plumes[i].color[3] = 1.0f;
		if ( 2 * elapsed > tr.debug.plumes[i].duration )       /* fade over the second half of life */
			tr.debug.plumes[i].color[3] = 2.0f - ((float)elapsed + (float)elapsed) / tr.debug.plumes[i].duration;

		sway = (float)(sin( (float)elapsed * ( 4.0f * M_PI / 1000.0f ) + i )) * 4.0f;
		labelOrigin[0] = tr.refdef.viewaxis[1][0] * sway + tr.debug.plumes[i].origin[0];
		labelOrigin[1] = tr.refdef.viewaxis[1][1] * sway + tr.debug.plumes[i].origin[1];
		labelOrigin[2] = tr.refdef.viewaxis[1][2] * sway + tr.debug.plumes[i].origin[2] + (float)elapsed * 0.064f;
		R_AddDebugString( labelOrigin, tr.debug.plumes[i].color, 0.5f,
		                  va( "%i", tr.debug.plumes[i].score ) );
		++i;
	}
}

void RB_DrawDebug( void ) {
	RB_AddPlumeStrings();
	RB_DrawDebugPolys();
	RB_DrawDebugLines( tr.debug.lineCount, tr.debug.lines );
	RB_DrawDebugLines( tr.debug.locatedLineCount, tr.debug.locatedLines );
	tr.debug.lineCount = 0;
	RB_DrawDebugStrings( tr.debug.stringCount, tr.debug.strings );
	RB_DrawDebugStrings( tr.debug.locatedStringCount, tr.debug.locatedStrings );
	tr.debug.stringCount = 0;
}

void R_AddDebugPolygon( const float *color, int vertexCount, const void *vertices ) {
	debugPolygon_t *poly;

	if ( vertexCount + tr.debug.polygonVertexCount <= tr.debug.polygonVertexCapacity ) {
		if ( tr.debug.polygonCount + 1 <= tr.debug.polygonCapacity ) {
			if ( !tr.debug.polygons || !tr.debug.polygonVertices ) {
				tr.debug.polygons = Z_MallocInternal( tr.debug.polygonCapacity * sizeof( *tr.debug.polygons ) );
				tr.debug.polygonVertices = Z_MallocInternal( tr.debug.polygonVertexCapacity * sizeof( *tr.debug.polygonVertices ) );
			}

			tr.debug.polygons[tr.debug.polygonCount].firstVert = tr.debug.polygonVertexCount;
			tr.debug.polygons[tr.debug.polygonCount].vertCount = vertexCount;
			tr.debug.polygons[tr.debug.polygonCount].color[0] = color[0];
			tr.debug.polygons[tr.debug.polygonCount].color[1] = color[1];
			tr.debug.polygons[tr.debug.polygonCount].color[2] = color[2];
			tr.debug.polygons[tr.debug.polygonCount].color[3] = color[3];

			++tr.debug.polygonCount;
			memcpy( &tr.debug.polygonVertices[tr.debug.polygonVertexCount], vertices, vertexCount * sizeof( vec3_t ) );
			tr.debug.polygonVertexCount += vertexCount;
		}
	}
}

void R_AddDebugLine( const float *start, const float *end, const float *color ) {
	trDebugLine_t *line;

	if ( tr.debug.lineCount + 1 > tr.debug.lineCapacity )
		return;
	if ( !tr.debug.lines )
		tr.debug.lines = Z_MallocInternal( tr.debug.lineCapacity * sizeof( *tr.debug.lines ) );
	line = &(tr.debug.lines)[tr.debug.lineCount];
	VectorCopy( start, line->start );
	VectorCopy( end, line->end );
	line->color[0] = color[0];
	line->color[1] = color[1];
	line->color[2] = color[2];
	line->color[3] = color[3];
	line->depthTest = 0;
	++tr.debug.lineCount;
}

void R_AddDebugBox( const float *mins, const float *maxs, const float *color ) {
	int   corner;
	int   axis;
	unsigned int i;
	float corners[8][3];
	static const int r_debugBoxEdges[24] = {
			0,1,  0,2,  0,4,  1,3,  1,5,  2,3,
			2,6,  3,7,  4,5,  4,6,  5,7,  6,7
	};

	/* bit N of the corner index selects maxs on axis N */
	for ( corner = 0; corner < 8; ++corner ) {
		for ( axis = 0; axis < 3; axis++ )
			corners[corner][axis] = (corner & (1 << axis)) ? maxs[axis] : mins[axis];
	}
	for ( i = 0; i < 24; i += 2 )
		R_AddDebugLine( corners[r_debugBoxEdges[i]], corners[r_debugBoxEdges[i + 1]], color );
}

void R_AddDebugString( const float *origin, const float *color, float scale, const char *text ) {
	trDebugString_t *str;

	if ( tr.debug.stringCount + 1 > tr.debug.stringCapacity )
		return;
	if ( !tr.debug.strings )
		tr.debug.strings = Z_MallocInternal( tr.debug.stringCapacity * sizeof( trDebugString_t ) );
	str = &(tr.debug.strings)[tr.debug.stringCount];
	VectorCopy( origin, str->xyz );
	str->color[0] = color[0];
	str->color[1] = color[1];
	str->color[2] = color[2];
	str->color[3] = color[3];
	str->scale = scale;
	strncpy( str->text, text, sizeof( str->text ) - 1 );
	str->text[sizeof( str->text ) - 1] = 0;
	tr.debug.stringCount++;
}

void R_AddScaledDebugString( const float *origin, const float *color, const char *text ) {
	float dist;
	float  scale;
	float  dir[3];

	/* scale grows for points nearly collinear with the forward axis */
	VectorSubtract( origin, tr.viewParms.or.origin, dir );
	dist = VectorNormalize( dir );
	scale = (tr.viewParms.or.axis[0][2] * dir[2]
	       + tr.viewParms.or.axis[0][1] * dir[1]
	       + tr.viewParms.or.axis[0][0] * dir[0] - 0.995f) * dist;
	if ( scale < 1.0f )
		scale = 1.0f;
	R_AddDebugString( origin, color, scale, text );
}

void R_InitDebug( void ) {
	memset( &tr.debug, 0, sizeof( tr.debug ) );

	tr.debug.polygonVertexCapacity = 4096;
	tr.debug.stringCapacity = 4096;
	tr.debug.plumeCapacity = 4096;
	tr.debug.polygonCapacity = 512;
	tr.debug.lineCapacity = 0x4000;
	tr.debug.immediateMode = 0;
	tr.debug.immediateLineWidth = 0.0f;
	tr.debug.immediateTexCoordS = 0.0f;
	tr.debug.immediateTexCoordT = 0.0f;
	tr.debug.immediateColorR = 1;
	tr.debug.immediateColorG = 1;
	tr.debug.immediateColorB = 1;
	tr.debug.immediateColorA = 1;
	tr.debug.immediateVertexCapacity = 0x2000;
}

void R_ShutdownDebug( void ) {
	if ( tr.debug.polygons ) {
		Z_FreeInternal( tr.debug.polygons );
		tr.debug.polygons = 0;
	}
	if ( tr.debug.polygonVertices ) {
		Z_FreeInternal( tr.debug.polygonVertices );
		tr.debug.polygonVertices = 0;
	}
	if ( tr.debug.strings ) {
		Z_FreeInternal( tr.debug.strings );
		tr.debug.strings = 0;
	}
	if ( tr.debug.lines ) {
		Z_FreeInternal( tr.debug.lines );
		tr.debug.lines = 0;
	}
	if ( tr.debug.immediateVertices ) {
		Z_FreeInternal( tr.debug.immediateVertices );
		tr.debug.immediateVertices = 0;
	}
	if ( tr.debug.plumes ) {
		Z_FreeInternal( tr.debug.plumes );
		tr.debug.plumes = 0;
	}
	if ( tr.debug.font ) {
		Z_FreeInternal( tr.debug.font );
		tr.debug.font = 0;
	}
}

void RE_LocateDebugStrings( trDebugString_t *strings, int count ) {
	tr.debug.locatedStrings = strings;
	tr.debug.locatedStringCount = count;
}

void RE_LocateDebugLines( trDebugLine_t *lines, int count ) {
	tr.debug.locatedLines = lines;
	tr.debug.locatedLineCount = count;
}

void RE_AddPlume( const float *origin, int labelValue, const float *color, int duration ) {
	if ( !tr.debug.plumes ) {
		tr.debug.plumes = Z_MallocInternal( tr.debug.plumeCapacity * sizeof( *tr.debug.plumes ) );
		tr.debug.plumeCount = 0;
	}
	if ( tr.debug.plumeCount != tr.debug.plumeCapacity ) {
		tr.debug.plumes[tr.debug.plumeCount].origin[0] = origin[0];
		tr.debug.plumes[tr.debug.plumeCount].origin[1] = origin[1];
		tr.debug.plumes[tr.debug.plumeCount].origin[2] = origin[2];
		tr.debug.plumes[tr.debug.plumeCount].color[0] = color[0];
		tr.debug.plumes[tr.debug.plumeCount].color[1] = color[1];
		tr.debug.plumes[tr.debug.plumeCount].color[2] = color[2];
		tr.debug.plumes[tr.debug.plumeCount].score = labelValue;
		tr.debug.plumes[tr.debug.plumeCount].startTime = tr.refdef.time;
		tr.debug.plumes[tr.debug.plumeCount].duration = duration;
		++tr.debug.plumeCount;
	}
}

void RB_BeginImmediateMode( void ) {
	polyVert_t *verts;
	GLenum         nvDisable;

	if ( !tr.debug.immediateVertices )
		tr.debug.immediateVertices = Z_MallocInternal( tr.debug.immediateVertexCapacity * sizeof( *tr.debug.immediateVertices ) );
	tr.debug.immediateColorR = -1;
	tr.debug.immediateColorG = -1;
	tr.debug.immediateColorB = -1;
	tr.debug.immediateColorA = -1;
	tr.debug.immediateMode = 0;
	tr.debug.immediateLineWidth = 0.0f;
	tr.debug.immediateTexCoordS = 0.0f;
	tr.debug.immediateTexCoordT = 0.0f;
	if ( glState.currentStorageMode != 3 ) {
		if ( glConfig.NVVertexArrayRange ) {
			if ( glConfig.NVVertexArrayRange == 1 )
				qglDisableClientState( GL_VERTEX_ARRAY_RANGE_NV );
			else
				qglDisableClientState( GL_VERTEX_ARRAY_RANGE_WITHOUT_FLUSH_NV );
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
	RB_EndMultitexture();
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_COLOR_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
	if ( (glState.glStateBits & GLS_FOG) != 0 ) {
		qglDisable( GL_FOG );
		glState.glStateBits &= ~GLS_FOG;
	}
	qglTexCoordPointer( 2, GL_FLOAT, 32, tr.debug.immediateVertices->st );
	qglColorPointer( 4, GL_UNSIGNED_BYTE, 32, tr.debug.immediateVertices->modulate );
	qglNormal3f( 0.0f, 0.0f, 1.0f );
	qglVertexPointer( 3, GL_FLOAT, 32, tr.debug.immediateVertices );
	tr.debug.immediateModeActive = 1;
}

void RB_EndImmediateMode( void ) {
	tr.debug.immediateModeActive = 0;
	R_FogOn();
	qglVertexPointer( 3, GL_FLOAT, 0, tess.xyz );
}

void RB_glBegin( GLenum result ) {
	tr.debug.immediateMode = result;
}

void RB_glEnd( void ) {
	qglDrawArrays( tr.debug.immediateMode, 0, tr.debug.immediateVertexCount );
	tr.debug.immediateVertexCount = 0;
	tr.debug.immediateMode = 0;
}

void RB_glVertex2i( int x, int y ) {
	RB_glVertex3f( (float)x, (float)y, 0.0f );
}

void RB_glVertex2f( float x, float y ) {
	RB_glVertex3f( x, y, 0.0f );
}

void RB_glVertex2fv( const float *v ) {
	RB_glVertex3f( v[0], v[1], 0.0f );
}

void RB_glVertex3f( float x, float y, float z ) {
	polyVert_t *v;

	if ( tr.debug.immediateVertexCount < tr.debug.immediateVertexCapacity ) {
		v = &tr.debug.immediateVertices[tr.debug.immediateVertexCount];
		v->modulate[0] = tr.debug.immediateColorR;
		v->modulate[1] = tr.debug.immediateColorG;
		v->modulate[2] = tr.debug.immediateColorB;
		v->modulate[3] = tr.debug.immediateColorA;
		v->st[0] = tr.debug.immediateTexCoordS;
		v->st[1] = tr.debug.immediateTexCoordT;
		v->xyz[0] = x;
		v->xyz[1] = y;
		v->xyz[2] = z;
		++tr.debug.immediateVertexCount;
	}
}

void RB_glVertex3fv( const float *v ) {
	RB_glVertex3f( v[0], v[1], v[2] );
}

void RB_glTexCoord2f( float s, float t ) {
	tr.debug.immediateTexCoordS = s;
	tr.debug.immediateTexCoordT = t;
}

void RB_glTexCoord2fv( const float *st ) {
	tr.debug.immediateTexCoordS = st[0];
	tr.debug.immediateTexCoordT = st[1];
}

void RB_glColor3f( float r, float g, float b ) {
	tr.debug.immediateColorR = (unsigned __int64)( r * 255.0f );
	tr.debug.immediateColorG = (unsigned __int64)( g * 255.0f );
	tr.debug.immediateColorB = (unsigned __int64)( b * 255.0f );
	tr.debug.immediateColorA = 255;
}

void RB_glColor4f( float r, float g, float b, float a ) {
	tr.debug.immediateColorR = (unsigned __int64)( r * 255.0f );
	tr.debug.immediateColorG = (unsigned __int64)( g * 255.0f );
	tr.debug.immediateColorB = (unsigned __int64)( b * 255.0f );
	tr.debug.immediateColorA = (unsigned __int64)( a * 255.0f );
}

void RB_glColor3fv( const float *v ) {
	RB_glColor3f( v[0], v[1], v[2] );
}

void RB_glColor4fv( const float *v ) {
	RB_glColor4f( v[0], v[1], v[2], v[3] );
}

void RB_glLineWidth( float width ) {
	if ( tr.debug.immediateLineWidth != width ) {
		tr.debug.immediateLineWidth = width;
		qglLineWidth( width );
	}
}

#ifndef SINGLEPLAYER
const float colorDebugPortal[4] = { 0.0f, 1.0f, 1.0f, 0.25f };
#endif
