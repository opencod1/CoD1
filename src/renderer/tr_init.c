#include "../qcommon/qcommon.h"


int reverseBitsTableNeedsInitialization = 1;

#include "tr_local.h"
extern image_t *hashTable[4096];

glstate_t glState;
glconfig_t glConfig;
cvar_t *r_shadows;
cvar_t *r_portalsky;
cvar_t *r_lightmap;
cvar_t *r_lodbias;
cvar_t *r_nv_fogdist_mode;
cvar_t *r_optimize;
cvar_t *r_optimizeXModels;
cvar_t *r_textureMode;
cvar_t *r_vc_compile;
cvar_t *r_cheats;
cvar_t *r_arb_texture_cube_map;
cvar_t *r_arb_texture_env_add;
cvar_t *r_arb_texture_env_combine;
cvar_t *r_arb_texture_env_dot3;
cvar_t *r_arb_vertex_buffer_object;
cvar_t *r_arb_vertex_program;
cvar_t *r_ati_element_array;
cvar_t *r_ati_fragment_shader;
cvar_t *r_ati_pntriangles;
cvar_t *r_ati_vertex_array_object;
cvar_t *r_colorbits;
cvar_t *r_depthbits;
cvar_t *r_displayRefresh;
cvar_t *r_drawBuffer;
cvar_t *r_ext_compiled_vertex_array;
cvar_t *r_ext_draw_range_elements;
cvar_t *r_ext_rescale_normal;
cvar_t *r_ext_texture_filter_anisotropic;
cvar_t *r_ignorehwgamma;
cvar_t *r_logFile;
cvar_t *r_maxActiveTextures;
cvar_t *r_mode;
cvar_t *r_nv_fence;
cvar_t *r_nv_fog_dist;
cvar_t *r_nv_register_combiners;
cvar_t *r_nv_texture_shader;
cvar_t *r_nv_vertex_array_range;
cvar_t *r_stencilbits;
cvar_t *r_swapInterval;
cvar_t *r_verbose;
cvar_t *r_inGameVideo;
cvar_t *r_outsideMapEnts;
cvar_t *r_ati_fsaa_samples;
cvar_t *r_ati_truform_normalmode;
cvar_t *r_ati_truform_pointmode;
cvar_t *r_ati_truform_tess;
cvar_t *r_clear;
cvar_t *r_colorMipLevels;
cvar_t *r_cullBModels;
cvar_t *r_cullXModels;
cvar_t *r_customaspect;
cvar_t *r_customheight;
cvar_t *r_customwidth;
cvar_t *r_debugEntLight;
cvar_t *r_debugGLErrors;
cvar_t *r_debugOptTex;
cvar_t *r_debugSort;
cvar_t *r_detailTextures;
cvar_t *r_diffuseSunQuality;
cvar_t *r_diffuseSunSteps;
cvar_t *r_dlightQuality;
cvar_t *r_drawBModels;
cvar_t *r_drawSModels;
cvar_t *r_drawSun;
cvar_t *r_drawXModels;
cvar_t *r_drawentities;
cvar_t *r_drawworld;
cvar_t *r_dynamiclight;
cvar_t *r_entFullbright;
cvar_t *r_entLightCutoff;
cvar_t *r_entMinLight;
cvar_t *r_errorOnConflicts;
cvar_t *r_fastsky;
cvar_t *r_finish;
cvar_t *r_flareFadeIn;
cvar_t *r_flareFadeOut;
cvar_t *r_flareSize;
cvar_t *r_flares;
cvar_t *r_fog;
cvar_t *r_fullbright;
cvar_t *r_gamma;
cvar_t *r_graymap;
cvar_t *r_highLodDist;
cvar_t *r_ignore;
cvar_t *r_ignoreGLErrors;
cvar_t *r_intensity;
cvar_t *r_lockpvs;
cvar_t *r_lodViewDist;
cvar_t *r_lodscale;
cvar_t *r_lowLodDist;
cvar_t *r_maxEntLights;
cvar_t *r_maxTextureSize;
cvar_t *r_maxpolys;
cvar_t *r_maxpolyverts;
cvar_t *r_measureOverdraw;
cvar_t *r_mediumLodDist;
cvar_t *r_mem_agp;
cvar_t *r_mem_backend;
cvar_t *r_mem_manual;
cvar_t *r_mem_video;
cvar_t *r_minEntLightIntensity;
cvar_t *r_nobind;
cvar_t *r_nocull;
cvar_t *r_noportals;
cvar_t *r_norefresh;
cvar_t *r_offsetFactor;
cvar_t *r_offsetUnits;
cvar_t *r_optimizeBackend;
cvar_t *r_optimizeSModels;
cvar_t *r_optimizeTextures;
cvar_t *r_optimizeWorld;
cvar_t *r_overBrightBits;
cvar_t *r_picmip;
cvar_t *r_picmip2;
cvar_t *r_portalOnly;
cvar_t *r_portalbevels;
cvar_t *r_primitives;
cvar_t *r_printShaders;
cvar_t *r_profileDrawElements;
cvar_t *r_railCoreWidth;
cvar_t *r_railSegmentLength;
cvar_t *r_railWidth;
cvar_t *r_saveFontData;
cvar_t *r_showCullBModels;
cvar_t *r_showCullSModels;
cvar_t *r_showCullXModels;
cvar_t *r_showImages;
cvar_t *r_showLeafLights;
cvar_t *r_showaabbtrees;
cvar_t *r_shownormals;
cvar_t *r_showportals;
cvar_t *r_showsky;
cvar_t *r_showsurfcounts;
cvar_t *r_showtricounts;
cvar_t *r_showtris;
cvar_t *r_simpleMipMaps;
cvar_t *r_singleShader;
cvar_t *r_singlecell;
cvar_t *r_skipBackEnd;
cvar_t *r_skip_auto_config;
cvar_t *r_smc_enable;
cvar_t *r_speeds;
cvar_t *r_sunblind_fadein;
cvar_t *r_sunblind_fadeout;
cvar_t *r_sunblind_max_angle;
cvar_t *r_sunblind_max_darken;
cvar_t *r_sunblind_min_angle;
cvar_t *r_sunflare_fadein;
cvar_t *r_sunflare_fadeout;
cvar_t *r_sunflare_max_alpha;
cvar_t *r_sunflare_max_angle;
cvar_t *r_sunflare_max_size;
cvar_t *r_sunflare_min_angle;
cvar_t *r_sunflare_min_size;
cvar_t *r_sunflare_shader;
cvar_t *r_sunglare_fadein;
cvar_t *r_sunglare_fadeout;
cvar_t *r_sunglare_max_angle;
cvar_t *r_sunglare_max_lighten;
cvar_t *r_sunglare_min_angle;
cvar_t *r_sunsprite_shader;
cvar_t *r_sunsprite_size;
cvar_t *r_suntest;
cvar_t *r_swapDelay;
cvar_t *r_texturebits;
cvar_t *r_uiFullScreen;
cvar_t *r_vbo_interleave;
cvar_t *r_vbo_paranoia;
cvar_t *r_vbo_smc_static_draw;
cvar_t *r_vbo_stream_draw;
cvar_t *r_vc_makelog;
cvar_t *r_vc_showlog;
cvar_t *r_weightMipMaps;
cvar_t *r_xdebug;
cvar_t *r_zfar;
cvar_t *r_znear;
cvar_t *r_znear_depthhack;

/* the scene polygon limits, from r_maxpolys / r_maxpolyverts */
int max_polys;
int max_polyverts;


void GfxInfo_f( void );
void GL_SetDefaultState( void );
extern unsigned char s_gammatable[256];


/*
=================
AssertCvarRange

Warn (and clamp via Cvar_Set) when a cvar is non-integral or out of range.
=================
*/
void AssertCvarRange( cvar_t *cv, float minVal, float maxVal, int shouldBeIntegral ) {
	if ( shouldBeIntegral ) {
		if ( (int)cv->value != cv->integer ) {
			ri.Printf( PRINT_WARNING, "WARNING: cvar '%s' must be integral (%f)\n", cv->name, cv->value );
			ri.Cvar_Set( cv->name, va( "%d", cv->integer ) );
		}
	}
	if ( cv->value < minVal ) {
		ri.Printf( PRINT_WARNING, "WARNING: cvar '%s' out of range (%f < %f)\n", cv->name, cv->value, minVal );
		ri.Cvar_Set( cv->name, va( "%f", minVal ) );
	} else if ( cv->value > maxVal ) {
		ri.Printf( PRINT_WARNING, "WARNING: cvar '%s' out of range (%f > %f)\n", cv->name, cv->value, maxVal );
		ri.Cvar_Set( cv->name, va( "%f", maxVal ) );
	}
}

/*
=================
GL_SetupVBO

Latch the VBO cvars.
=================
*/
void GL_SetupVBO( void ) {
	tr.vboInterleaved = r_vbo_interleave->integer != 0;
	tr.vboStreamDraw  = r_vbo_stream_draw->integer != 0;
	tr.vboUsage = r_vbo_smc_static_draw ? GL_STATIC_DRAW_ARB : GL_DYNAMIC_DRAW_ARB;
}

/*
=================
InitOpenGL

This function is responsible for initializing a valid OpenGL subsystem.  This
is done by calling GLimp_Init (which gives us a working OGL subsystem) then
setting variables, checking GL constants, and reporting the gfx system config
to the user.
=================
*/
void InitOpenGL( void ) {
	char renderer_buffer[1024];
	int  temp;

	if ( !glConfig.vidWidth ) {
		GLimp_Init();

		/* lower-cased copy of GL_RENDERER */
		strcpy( renderer_buffer, (const char *)glConfig.renderer_string );
		Q_strlwr( renderer_buffer );

		qglGetIntegerv( GL_MAX_TEXTURE_SIZE, &temp );
		glConfig.maxTextureSize = temp;
		if ( glConfig.maxTextureSize <= 0 )
			glConfig.maxTextureSize = 0;
		else if ( glConfig.maxTextureSize > 0x2000 )
			glConfig.maxTextureSize = 0x2000;

		/* honor the r_maxTextureSize (>= 1024) cap by halving down */
		if ( r_maxTextureSize->integer >= 1024 ) {
			while ( glConfig.maxTextureSize > r_maxTextureSize->integer )
				glConfig.maxTextureSize >>= 1;
		}

		qglGetIntegerv( GL_MAX_LIGHTS, &temp );
		glConfig.maxLights = temp;
		if ( glConfig.maxLights <= 0 )
			glConfig.maxLights = 8;
		else if ( glConfig.maxLights > 16 )
			glConfig.maxLights = 16;
	}

	GfxInfo_f();
	glState.numEnabledLights = 0;
	GL_SetDefaultState();
	GL_SetupVBO();
}

void GL_CheckErrors( const char *location ) {
	int		err;
	char	s[64];

	err = qglGetError();
	if ( !err || r_ignoreGLErrors->integer ) {
		return;
	}

	switch ( err ) {
	case GL_INVALID_ENUM:	strcpy( s, "GL_INVALID_ENUM" );			break;
	case GL_INVALID_VALUE:	strcpy( s, "GL_INVALID_VALUE" );		break;
	case GL_INVALID_OPERATION:	strcpy( s, "GL_INVALID_OPERATION" );	break;
	case GL_STACK_OVERFLOW:	strcpy( s, "GL_STACK_OVERFLOW" );		break;
	case GL_STACK_UNDERFLOW:	strcpy( s, "GL_STACK_UNDERFLOW" );		break;
	case GL_OUT_OF_MEMORY:	strcpy( s, "GL_OUT_OF_MEMORY" );		break;
	default:		Com_sprintf( s, sizeof( s ), "%i", err );	break;
	}

	ri.Error( ERR_FATAL, "\x15" "GL_CheckErrors: %s (location = %s)", s, location );
}

typedef struct vidmode_s {
	const char *description;
	int width, height;
	float pixelAspect;              // pixel width / height
} vidmode_t;

vidmode_t r_vidModes[] = {
	{ "Mode  0: 320x240",           320,  240, 1 },
	{ "Mode  1: 400x300",           400,  300, 1 },
	{ "Mode  2: 512x384",           512,  384, 1 },
	{ "Mode  3: 640x480",           640,  480, 1 },
	{ "Mode  4: 800x600",           800,  600, 1 },
	{ "Mode  5: 960x720",           960,  720, 1 },
	{ "Mode  6: 1024x768",         1024,  768, 1 },
	{ "Mode  7: 1152x864",         1152,  864, 1 },
	{ "Mode  8: 1280x1024",        1280, 1024, 1 },
	{ "Mode  9: 1600x1200",        1600, 1200, 1 },
	{ "Mode 10: 2048x1536",        2048, 1536, 1 },
	{ "Mode 11: 856x480 (wide)",    856,  480, 1 },
	{ "Mode 12: 1920x1200 (wide)", 1920, 1200, 1 },
};

static int s_numVidModes = ( sizeof( r_vidModes ) / sizeof( r_vidModes[0] ) );
int screenShotTGA_lastNumber = -1;
int screenShotJPEG_lastNumber = -1;

qboolean R_GetModeInfo( int *width, int *height, float *windowAspect, int mode ) {
	vidmode_t   *vm;

	if ( mode < -1 )
		return qfalse;

	if ( mode >= s_numVidModes )
		return qfalse;

	if ( mode == -1 ) {
		*width = r_customwidth->integer;
		*height = r_customheight->integer;
		*windowAspect = r_customaspect->value;
		return qtrue;
	}

	vm = &r_vidModes[mode];

	*width  = vm->width;
	*height = vm->height;
	*windowAspect = (float)vm->width / ( vm->height * vm->pixelAspect );
	return qtrue;
}

void R_ModeList_f( void ) {
	int i;

	ri.Printf( PRINT_ALL, "\n" );
	for ( i = 0; i < s_numVidModes; i++ ) {
			ri.Printf( PRINT_ALL, "%s\n", r_vidModes[i].description );
	}

	ri.Printf( PRINT_ALL, "\n" );
}

/*
==================
R_TakeScreenshot

Read the framebuffer into an uncompressed 24-bit BGR TGA (header + RGB->BGR
swap + optional gamma) and write it out.
==================
*/
int R_TakeScreenshot( GLsizei width, GLint x, GLint y, GLsizei height, const char *fileName ) {
	byte *buffer;
	int   c;
	int   i;

	buffer = (byte *)ri.Hunk_AllocateTempMemory( 3 * ( glConfig.vidWidth * glConfig.vidHeight + 6 ) );   /* 18 + w*h*3 */

	memset( buffer, 0, 18 );                   /* TGA header */
	buffer[2]  = 2;                            /* uncompressed true-color */
	buffer[12] = (byte)width;
	buffer[13] = (byte)( width >> 8 );
	buffer[14] = (byte)height;
	buffer[15] = (byte)( height >> 8 );
	buffer[16] = 24;                           /* bits per pixel */

#ifdef SINGLEPLAYER
	qglReadPixels( x, y, width, height, GL_RGB, GL_UNSIGNED_BYTE, buffer + 18 );
#else
	qglReadBuffer( GL_FRONT );
	qglReadPixels( x, y, width, height, GL_RGB, GL_UNSIGNED_BYTE, buffer + 18 );
	qglReadBuffer( GL_BACK );
#endif

	/* swap RGB -> BGR in place */
	c = 3 * ( height * width + 6 );
	for ( i = 18; i < c; i += 3 ) {
		byte tmp      = buffer[i];
		buffer[i]     = buffer[i + 2];
		buffer[i + 2] = tmp;
	}

	if ( tr.overbrightBits > 0 && glConfig.deviceSupportsGamma )
		R_GammaCorrect( buffer + 18, 3 * glConfig.vidWidth * glConfig.vidHeight );

	ri.FS_WriteFile( fileName, buffer, c );
	return ri.Hunk_FreeTempMemory( buffer );
}

/*
======================
R_TakeScreenshotJPEG

Read the framebuffer as 32-bit RGBA, gamma-correct it and hand it to the JPEG
encoder.
======================
*/
int R_TakeScreenshotJPEG( const char *fileName, GLint x, GLint y, GLsizei width, GLsizei height ) {
	GLvoid *buffer;

	buffer = (GLvoid *)ri.Hunk_AllocateTempMemory( 4 * glConfig.vidWidth * glConfig.vidHeight );
#ifdef SINGLEPLAYER
	qglReadPixels( x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, buffer );
#else
	qglReadBuffer( GL_FRONT );
	qglReadPixels( x, y, width, height, GL_RGBA, GL_UNSIGNED_BYTE, buffer );
	qglReadBuffer( GL_BACK );
#endif

	if ( tr.overbrightBits > 0 && glConfig.deviceSupportsGamma )
		R_GammaCorrect( (unsigned char *)buffer, 4 * glConfig.vidWidth * glConfig.vidHeight );

	ri.FS_WriteFile( fileName, buffer, 1 );
	SaveJPG( fileName, 95, glConfig.vidWidth, glConfig.vidHeight, 1, buffer );

	return ri.Hunk_FreeTempMemory( buffer );
}

void R_ScreenshotFilename( int lastNumber, char *fileName ) {
	if ( lastNumber < 0 || lastNumber > 9999 ) {
		Com_sprintf( fileName, MAX_OSPATH, "screenshots/shot9999.tga" );
		return;
	}
	Com_sprintf( fileName, MAX_OSPATH, "screenshots/shot%04i.tga", lastNumber );
}

void R_ScreenshotFilenameJPEG( int lastNumber, char *fileName ) {
	if ( lastNumber < 0 || lastNumber > 9999 ) {
		Com_sprintf( fileName, MAX_OSPATH, "screenshots/shot9999.jpg" );
		return;
	}
	Com_sprintf( fileName, MAX_OSPATH, "screenshots/shot%04i.jpg", lastNumber );
}

/*
=================
R_LevelShot

levelshots are specialized 128*128 thumbnails for
the menu system, sampled down from full screen distorted images
=================
*/
void R_LevelShot( void ) {
	char    checkname[MAX_OSPATH];
	byte   *buffer;
	byte   *source;
	byte   *src, *dst;
	int     x, y;
	int     r, g, b;
	float   xScale, yScale;
	int     xx, yy;

	sprintf( checkname, "levelshots/%s.tga", tr.world->baseName );

	source = (byte *)ri.Hunk_AllocateTempMemory( glConfig.vidWidth * glConfig.vidHeight * 3 );

	buffer = (byte *)ri.Hunk_AllocateTempMemory( 128 * 128 * 3 + 18 );
	memset( buffer, 0, 18 );
	buffer[2] = 2;          /* uncompressed type */
	buffer[12] = 128;
	buffer[14] = 128;
	buffer[16] = 24;        /* pixel size */

#ifdef SINGLEPLAYER
	qglReadPixels( 0, 0, glConfig.vidWidth, glConfig.vidHeight, GL_RGB, GL_UNSIGNED_BYTE, source );
#else
	qglReadBuffer( GL_FRONT );
	qglReadPixels( 0, 0, glConfig.vidWidth, glConfig.vidHeight, GL_RGB, GL_UNSIGNED_BYTE, source );
	qglReadBuffer( GL_BACK );
#endif

	/* resample from source */
	xScale = glConfig.vidWidth * (float)( 1.0f / 512.0f );
	yScale = glConfig.vidHeight * (float)( 1.0f / 384.0f );
	for ( y = 0 ; y < 128 ; y++ ) {
		for ( x = 0 ; x < 128 ; x++ ) {
			r = g = b = 0;
			for ( yy = 0 ; yy < 3 ; yy++ ) {
				for ( xx = 0 ; xx < 4 ; xx++ ) {
					src = source + 3 * ( glConfig.vidWidth * (int)( ( y * 3 + yy ) * yScale ) + (int)( ( x * 4 + xx ) * xScale ) );
					r += src[0];
					g += src[1];
					b += src[2];
				}
			}
			dst = buffer + 18 + 3 * ( y * 128 + x );
			dst[0] = b / 12;
			dst[1] = g / 12;
			dst[2] = r / 12;
		}
	}

	/* gamma correct */
	if ( tr.overbrightBits > 0 && glConfig.deviceSupportsGamma ) {
		R_GammaCorrect( buffer + 18, 128 * 128 * 3 );
	}

	ri.FS_WriteFile( checkname, buffer, 128 * 128 * 3 + 18 );

	ri.Hunk_FreeTempMemory( buffer );
	ri.Hunk_FreeTempMemory( source );

	ri.Printf( PRINT_ALL, "Wrote %s\n", checkname );
}

/*
=================
R_SaveGameShot

Like R_LevelShot, but 512x512 and written as "<baseName>.jpg".
=================
*/
void R_SaveGameShot( const char *baseName ) {
	char    fileName[MAX_OSPATH];
	byte   *buffer;
	byte   *source;
	byte   *src, *dst;
	int     x, y;
	int     r, g, b;
	float   xScale, yScale;
	int     xx, yy;
	int     i;

	sprintf( fileName, "%s.jpg", baseName );

	source = (byte *)ri.Hunk_AllocateTempMemory( glConfig.vidWidth * glConfig.vidHeight * 4 );
#ifdef SINGLEPLAYER
	qglReadPixels( 0, 0, glConfig.vidWidth, glConfig.vidHeight, GL_RGBA, GL_UNSIGNED_BYTE, source );
#else
	qglReadBuffer( GL_FRONT );
	qglReadPixels( 0, 0, glConfig.vidWidth, glConfig.vidHeight, GL_RGBA, GL_UNSIGNED_BYTE, source );
	qglReadBuffer( GL_BACK );
#endif

	buffer = (byte *)ri.Hunk_AllocateTempMemory( 512 * 512 * 4 );

	/* resample from source */
	xScale = glConfig.vidWidth * (float)( 1.0f / 2048.0f );
	yScale = glConfig.vidHeight * (float)( 1.0f / 1536.0f );
	for ( y = 0 ; y < 512 ; y++ ) {
		for ( x = 0 ; x < 512 ; x++ ) {
			r = g = b = 0;
			for ( yy = 0 ; yy < 3 ; yy++ ) {
				for ( xx = 0 ; xx < 4 ; xx++ ) {
					src = source + 4 * ( glConfig.vidWidth * (int)( ( y * 3 + yy ) * yScale ) + (int)( ( x * 4 + xx ) * xScale ) );
					r += src[0];
					g += src[1];
					b += src[2];
				}
			}
			dst = buffer + 4 * ( y * 512 + x );
			dst[0] = r / 12;
			dst[1] = g / 12;
			dst[2] = b / 12;
			dst[3] = 0;
		}
	}

	/* gamma correct */
	if ( tr.overbrightBits > 0 && glConfig.deviceSupportsGamma ) {
		i = 0;
		do {
			buffer[i] = s_gammatable[buffer[i]];
		} while ( ++i < 512 * 512 * 4 );
	}

	SaveJPG( fileName, 90, 512, 512, 1, buffer );

	ri.Hunk_FreeTempMemory( buffer );
	ri.Hunk_FreeTempMemory( source );
}


/*
=================
RE_CubemapShot

Write a rendered cube face as a 32-bit TGA, with the Fresnel reflectance between
the indices n1 and n2 of each texel's view ray in the alpha channel.
=================
*/
void RE_CubemapShot( const char *fileName, int size, int face, float n1, float n2 ) {
	vec3_t  axis[7][3] = {
		{ {  0, 0, 0 }, {  0, 0, 0 }, {  0, 0, 0 } },
		{ {  0, 0, 1 }, {  0, 1, 0 }, { -1, 0, 0 } },
		{ {  0, 0,-1 }, {  0, 1, 0 }, {  1, 0, 0 } },
		{ { -1, 0, 0 }, {  0,-1, 0 }, {  0, 0, 1 } },
		{ {  1, 0, 0 }, {  0, 1, 0 }, {  0, 0, 1 } },
		{ {  0,-1, 0 }, {  1, 0, 0 }, {  0, 0, 1 } },
		{ {  0, 1, 0 }, { -1, 0, 0 }, {  0, 0, 1 } } };
	byte   *source, *buffer, *src, *dst;
	int     bufSize;
	int     x, y, i;
	vec3_t  dir;
	double  incident, refract;
	double  sum, diff;
	double  rs, rp;
	float   R;

	source = (byte *)ri.Hunk_AllocateTempMemory( size * size * 3 );
	bufSize = size * size * 4 + 18;
	buffer = (byte *)ri.Hunk_AllocateTempMemory( bufSize );
	memset( buffer, 0, 18 );
	buffer[2] = 2;          /* uncompressed type */
	buffer[12] = size & 255;
	buffer[13] = size >> 8;
	buffer[14] = size & 255;
	buffer[15] = size >> 8;
	buffer[16] = 32;        /* pixel size */

	qglFinish();
	qglReadPixels( 1, glConfig.vidHeight - size - 1, size, size, GL_RGB, GL_UNSIGNED_BYTE, source );

	if ( tr.overbrightBits > 0 && glConfig.deviceSupportsGamma )
		R_GammaCorrect( source, size * size * 3 );

	i = 0;
	for ( y = 0; y < size; y++ ) {
		for ( x = 0; x < size; i++, x++ ) {
			VectorScale( axis[face][0], size / 2 - 0.5f, dir );
			VectorMA( dir, ( x - size / 2 ) + 0.5f, axis[face][1], dir );
			VectorMA( dir, ( y - size / 2 ) + 0.5f, axis[face][2], dir );
			VectorNormalize( dir );
			if ( dir[2] > 0 ) {
				incident = acos( dir[2] );
				refract = asin( sin( incident ) * ( n1 / n2 ) );
			} else {
				incident = acos( -dir[2] );
				refract = asin( sin( incident ) * ( n2 / n1 ) );
			}
			sum = incident + refract;
			diff = incident - refract;
			rs = sin( diff ) / sin( sum );
			rp = tan( diff ) / tan( sum );
			R = ( ( rs * rs + rp * rp ) * 0.5 );
			if ( R < 0 )
				R = 0;
			else if ( R > 1 )
				R = 1;
			src = source + 3 * i;
			dst = buffer + 4 * i;
			dst[18] = src[2];
			dst[19] = src[1];
			dst[20] = src[0];
			dst[21] = FastRound( R * 255.0f );
		}
	}

	ri.FS_WriteFile( fileName, buffer, bufSize );
	ri.Hunk_FreeTempMemory( buffer );
	ri.Hunk_FreeTempMemory( source );
}

/*
=====================
RE_CubemapWaterShot

Write a 24-bit TGA that blends colorLow -> colorHigh by the view ray's up
component, lit by the sun if the world has one.
=====================
*/
void RE_CubemapWaterShot( const char *fileName, int size, int face, const float *colorLow, const float *colorHigh ) {
	vec3_t  axis[7][3] = {
		{ {  0, 0, 0 }, {  0, 0, 0 }, {  0, 0, 0 } },
		{ {  0, 0, 1 }, {  0, 1, 0 }, { -1, 0, 0 } },
		{ {  0, 0,-1 }, {  0, 1, 0 }, {  1, 0, 0 } },
		{ { -1, 0, 0 }, {  0,-1, 0 }, {  0, 0, 1 } },
		{ {  1, 0, 0 }, {  0, 1, 0 }, {  0, 0, 1 } },
		{ {  0,-1, 0 }, {  1, 0, 0 }, {  0, 0, 1 } },
		{ {  0, 1, 0 }, { -1, 0, 0 }, {  0, 0, 1 } } };
	byte   *buffer, *dst;
	int     x, y, i;
	vec3_t  dir;
	vec3_t  color;
	vec3_t  sun;
	float   frac;
	float   d;
	dlight_t *sunLight;

	buffer = (byte *)ri.Hunk_AllocateTempMemory( 3 * ( size * size + 6 ) );
	memset( buffer, 0, 18 );
	buffer[2] = 2;          /* uncompressed type */
	buffer[12] = size & 255;
	buffer[13] = size >> 8;
	buffer[14] = size & 255;
	buffer[15] = size >> 8;
	buffer[16] = 24;        /* pixel size */

	i = 0;
	for ( y = 0; y < size; y++ ) {
		for ( x = 0; x < size; i++, x++ ) {
			VectorScale( axis[face][0], size / 2 - 0.5f, dir );
			VectorMA( dir, ( x - size / 2 ) + 0.5f, axis[face][1], dir );
			VectorMA( dir, ( y - size / 2 ) + 0.5f, axis[face][2], dir );
			VectorNormalize( dir );

			frac = max( 0, dir[2] );
			VectorScale( colorLow, 1.0f - frac, color );
			VectorMA( color, frac, colorHigh, color );

			sunLight = tr.world->sunLight;
			if ( sunLight ) {
				d = max( 0, DotProduct( dir, sunLight->position ) );
				VectorAdd( sunLight->ambient, sunLight->diffuse, sun );
				VectorMA( sun, d, sunLight->diffuse, sun );
				color[0] *= sun[0];
				color[1] *= sun[1];
				color[2] *= sun[2];
			}

			/* clamp to [0,2] */
			if ( !( 2 < color[0] ) ) {
				if ( 0 > color[0] )
					color[0] = 0;
			} else
				color[0] = 2;
			if ( !( 2 < color[1] ) ) {
				if ( 0 > color[1] )
					color[1] = 0;
			} else
				color[1] = 2;
			if ( !( 2 < color[2] ) ) {
				if ( 0 > color[2] )
					color[2] = 0;
			} else
				color[2] = 2;

			dst = buffer + 3 * i;
			dst[18] = FastRound( color[2] * 255.0f );
			dst[19] = FastRound( color[1] * 255.0f );
			dst[20] = FastRound( color[0] * 255.0f );
		}
	}

	ri.FS_WriteFile( fileName, buffer, 3 * ( size * size + 6 ) );
	ri.Hunk_FreeTempMemory( buffer );
}

/*
=================
R_ScreenShot_f

"screenshot [name|silent]" -- writes a TGA.
=================
*/
void R_ScreenShot_f( void ) {
	char     checkname[MAX_OSPATH];
#ifdef SINGLEPLAYER
	int      len;
#endif
	qboolean silent;

	if ( !strcmp( ri.Cmd_Argv( 1 ), "levelshot" ) ) {
		R_LevelShot();
		return;
	}
	if ( !strcmp( ri.Cmd_Argv( 1 ), "savegame" ) && ri.Cmd_Argc() == 3 && *ri.Cmd_Argv( 2 ) ) {
		R_SaveGameShot( ri.Cmd_Argv( 2 ) );
		return;
	}

	if ( !strcmp( ri.Cmd_Argv( 1 ), "silent" ) ) {
		silent = qtrue;
	} else {
		silent = qfalse;
	}

	if ( ri.Cmd_Argc() == 2 && !silent ) {
		Com_sprintf( checkname, MAX_OSPATH, "screenshots/%s.tga", ri.Cmd_Argv( 1 ) );
	} else {
		// scan for a free filename

		// if we have saved a previous screenshot, don't scan
		// again, because recording demo avis can involve
		// thousands of shots
		if ( screenShotTGA_lastNumber == -1 ) {
			screenShotTGA_lastNumber = 0;
		}
		// scan for a free number
		for ( ; screenShotTGA_lastNumber <= 9999 ; screenShotTGA_lastNumber++ ) {
			R_ScreenshotFilename( screenShotTGA_lastNumber, checkname );

#ifdef SINGLEPLAYER
			len = ri.FS_ReadFile( checkname, NULL );
			if ( len <= 0 ) {
				break;  // file doesn't exist
			}
#else
			if ( !ri.FS_FileExists( checkname ) ) {
				break;  // file doesn't exist
			}
#endif
		}

		if ( screenShotTGA_lastNumber >= 9999 ) {
			ri.Printf( PRINT_ALL, "ScreenShot: Couldn't create a file\n" );
			return;
		}

		screenShotTGA_lastNumber++;
	}

	R_TakeScreenshot( glConfig.vidWidth, 0, 0, glConfig.vidHeight, checkname );

	if ( !silent ) {
		ri.Printf( PRINT_ALL, "Wrote %s\n", checkname );
	}
}

/*
====================
R_ScreenShotJPEG_f

"screenshotJPEG [name|silent]" -- writes a JPEG.
====================
*/
void R_ScreenShotJPEG_f( void ) {
	char     checkname[MAX_OSPATH];
#ifdef SINGLEPLAYER
	int      len;
#endif
	qboolean silent;

	if ( !strcmp( ri.Cmd_Argv( 1 ), "levelshot" ) ) {
		R_LevelShot();
		return;
	}
	if ( !strcmp( ri.Cmd_Argv( 1 ), "savegame" ) && ri.Cmd_Argc() == 3 && *ri.Cmd_Argv( 2 ) ) {
		R_SaveGameShot( ri.Cmd_Argv( 2 ) );
		return;
	}

	if ( !strcmp( ri.Cmd_Argv( 1 ), "silent" ) ) {
		silent = qtrue;
	} else {
		silent = qfalse;
	}

	if ( ri.Cmd_Argc() == 2 && !silent ) {
		Com_sprintf( checkname, MAX_OSPATH, "screenshots/%s.jpg", ri.Cmd_Argv( 1 ) );
	} else {
		// scan for a free filename

		// if we have saved a previous screenshot, don't scan
		// again, because recording demo avis can involve
		// thousands of shots
		if ( screenShotJPEG_lastNumber == -1 ) {
			screenShotJPEG_lastNumber = 0;
		}
		// scan for a free number
		for ( ; screenShotJPEG_lastNumber <= 9999 ; screenShotJPEG_lastNumber++ ) {
			R_ScreenshotFilenameJPEG( screenShotJPEG_lastNumber, checkname );

#ifdef SINGLEPLAYER
			len = ri.FS_ReadFile( checkname, NULL );
			if ( len <= 0 ) {
				break;  // file doesn't exist
			}
#else
			if ( !ri.FS_FileExists( checkname ) ) {
				break;  // file doesn't exist
			}
#endif
		}

		if ( screenShotJPEG_lastNumber == 10000 ) {
			ri.Printf( PRINT_ALL, "ScreenShot: Couldn't create a file\n" );
			return;
		}

		screenShotJPEG_lastNumber++;
	}

	R_TakeScreenshotJPEG( checkname, 0, 0, glConfig.vidWidth, glConfig.vidHeight );

	if ( !silent ) {
		ri.Printf( PRINT_ALL, "Wrote %s\n", checkname );
	}
}

void R_SetNVFogMode( void ) {
	if ( !Q_stricmp( r_nv_fogdist_mode->string, "GL_EYE_PLANE_ABSOLUTE_NV" ) ) {
		glConfig.NVFogMode = GL_EYE_PLANE_ABSOLUTE_NV;
	} else if ( !Q_stricmp( r_nv_fogdist_mode->string, "GL_EYE_PLANE" ) ) {
		glConfig.NVFogMode = GL_EYE_PLANE;
	} else if ( !Q_stricmp( r_nv_fogdist_mode->string, "GL_EYE_RADIAL_NV" ) ) {
		glConfig.NVFogMode = GL_EYE_RADIAL_NV;
	} else {
		glConfig.NVFogMode = GL_EYE_RADIAL_NV;
		ri.Cvar_Set( "r_nv_fogdist_mode", "GL_EYE_RADIAL_NV" );
	}
	qglFogi( GL_FOG_DISTANCE_MODE_NV, glConfig.NVFogMode );
}

static const GLfloat s_matAmbientDiffuse[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
static const GLfloat s_matSpecular[4]       = { 0.0f, 0.0f, 0.0f, 1.0f };
static const GLfloat s_matEmission[4]       = { 0.0f, 0.0f, 0.0f, 1.0f };
static const GLfloat s_lightModelAmbient[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

void GL_SetDefaultState( void ) {
	int tmu;
	int numTextureUnits;

	qglClearDepth( 1.0 );
	qglCullFace( GL_FRONT );
	qglColor4f( 1.0f, 1.0f, 1.0f, 1.0f );
	if ( qglActiveTextureARB ) {
		tmu = 1;
		if ( glConfig.maxActiveTextures > 1 ) {
			do {
				if ( glState.currenttmu != tmu ) {
					qglActiveTextureARB( tmu + GL_TEXTURE0_ARB );
					glState.currenttmu = tmu;
				}
				if ( glState.currentClientTmu != tmu ) {
					qglClientActiveTextureARB( tmu + GL_TEXTURE0_ARB );
					glState.currentClientTmu = tmu;
				}
				GL_TextureMode( r_textureMode->string );
				if ( glState.texEnv[glState.currenttmu] != GL_MODULATE ) {
					glState.texEnv[glState.currenttmu] = GL_MODULATE;
					qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE );
				}
				if ( glConfig.textureCubeMap )
					qglDisable( GL_TEXTURE_CUBE_MAP_ARB );
				qglDisable( GL_TEXTURE_2D );
				qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
				numTextureUnits = glConfig.maxActiveTextures;
				glState.cap[tmu++] = 0;
			} while ( tmu < numTextureUnits );
		}
		if ( glState.currenttmu ) {
			qglActiveTextureARB( GL_TEXTURE0_ARB );
			glState.currenttmu = 0;
		}
		if ( glState.currentClientTmu ) {
			qglClientActiveTextureARB( GL_TEXTURE0_ARB );
			glState.currentClientTmu = 0;
		}
	}
	if ( glConfig.textureCubeMap )
		qglDisable( GL_TEXTURE_CUBE_MAP_ARB );
	qglEnable( GL_TEXTURE_2D );
	qglDisableClientState( GL_TEXTURE_COORD_ARRAY );
	glState.cap[0] = GL_TEXTURE_2D;
	GL_TextureMode( r_textureMode->string );
	if ( glState.texEnv[glState.currenttmu] != GL_MODULATE ) {
		glState.texEnv[glState.currenttmu] = GL_MODULATE;
		qglTexEnvi( GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE );
	}
	qglShadeModel( GL_SMOOTH );
	qglDepthFunc( GL_LEQUAL );
	qglLightModelfv( GL_LIGHT_MODEL_AMBIENT, s_lightModelAmbient );
	qglLightModelf( GL_LIGHT_MODEL_LOCAL_VIEWER, 0.0f );
	qglLightModelf( GL_LIGHT_MODEL_TWO_SIDE, 0.0f );
	qglMaterialfv( GL_FRONT, GL_AMBIENT_AND_DIFFUSE, s_matAmbientDiffuse );
	qglMaterialfv( GL_FRONT, GL_SPECULAR, s_matSpecular );
	qglMaterialf( GL_FRONT, GL_SHININESS, 0.0f );
	qglMaterialfv( GL_FRONT, GL_EMISSION, s_matEmission );
	qglEnableClientState( GL_VERTEX_ARRAY );
	qglDisableClientState( GL_COLOR_ARRAY );
	qglDisableClientState( GL_NORMAL_ARRAY );
	glState.clientStateBits = GLS_CLIENT_VERTEX_ARRAY;
	glState.glStateBits = GLS_DEPTHMASK_TRUE | GLS_DEPTHTEST_DISABLE;
	qglPolygonMode( GL_FRONT_AND_BACK, GL_FILL );
	qglDepthMask( 1 );
	qglDisable( GL_DEPTH_TEST );
	qglEnable( GL_SCISSOR_TEST );
	qglDisable( GL_CULL_FACE );
	qglDisable( GL_BLEND );
	if ( qglPNTrianglesiATI ) {
		int maxtess;

		/* get max supported tesselation */
		qglGetIntegerv( GL_MAX_PN_TRIANGLES_TESSELATION_LEVEL_ATI, &maxtess );
		glConfig.ATIMaxTruformTess = maxtess;
		if ( maxtess < r_ati_truform_tess->value ) {
			ri.Cvar_Set( "r_ati_truform_tess", va( "%d", maxtess ) );
		}
		qglPNTrianglesiATI( GL_PN_TRIANGLES_TESSELATION_LEVEL_ATI, r_ati_truform_tess->integer );
	}
	if ( glConfig.anisotropicAvailable ) {
		float maxAnisotropy;

		qglGetFloatv( GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAnisotropy );
		glConfig.maxAnisotropy = maxAnisotropy;
	}
	glState.fogMode = GL_EXP;
	glState.fogHint = GL_DONT_CARE;
	glState.fogColor[0] = 0.0;
	glState.fogColor[1] = 0.0;
	glState.fogColor[2] = 0.0;
	glState.fogColor[3] = 0.0;
	glState.fogStart = 0.0;
	glState.fogEnd = 1.0;
	glState.fogDensity = 1.0;
	qglFogi( GL_FOG_MODE, GL_EXP );
	qglHint( GL_FOG_HINT, glState.fogHint );
	qglFogf( GL_FOG_DENSITY, glState.fogDensity );
	qglFogf( GL_FOG_START, glState.fogStart );
	qglFogf( GL_FOG_END, glState.fogEnd );
	if ( glConfig.NVFogAvailable )
		R_SetNVFogMode();
	glState.numEnabledLights = 0;
	glState.currentStorageMode = 3;
}

/*
=================
GfxInfo_f

Print the GL driver / mode / feature report (the "gfxinfo" command).
=================
*/
void GfxInfo_f( void ) {
	cvar_t     *cpuCvar = ri.Cvar_Get( "sys_cpustring", "", 0 );
	const char *enabledStr[]    = { "disabled", "enabled" };
	const char *fullscreenStr[] = { "windowed", "fullscreen" };
	int         primitives;


	ri.Printf( PRINT_ALL, "\nGL_VENDOR: %s\n",    (const char *)glConfig.vendor_string );
	ri.Printf( PRINT_ALL, "GL_RENDERER: %s\n",    (const char *)glConfig.renderer_string );
	ri.Printf( PRINT_ALL, "GL_VERSION: %s\n",     glConfig.version_string );
	ri.Printf( PRINT_ALL, "GL_EXTENSIONS: %s\n",  (const char *)glConfig.extensions_string );
	ri.Printf( PRINT_ALL, "WGL_EXTENSIONS: %s\n", (const char *)glConfig.wextensions_string );
	ri.Printf( PRINT_ALL, "GL_MAX_TEXTURE_SIZE: %d\n", glConfig.maxTextureSize );
	ri.Printf( PRINT_ALL, "GL_MAX_ACTIVE_TEXTURES_ARB: %d\n", glConfig.maxActiveTextures );
	ri.Printf( PRINT_ALL, "\nPIXELFORMAT: color(%d-bits) Z(%d-bit) stencil(%d-bits)\n",
	           glConfig.colorBits, glConfig.depthBits, glConfig.stencilBits );
	ri.Printf( PRINT_ALL, "MODE: %d, %d x %d %s hz:",
	           r_mode->integer, glConfig.vidWidth, glConfig.vidHeight,
	           fullscreenStr[r_fullscreen->integer == 1] );
	if ( glConfig.displayFrequency )
		ri.Printf( PRINT_ALL, "%d\n", glConfig.displayFrequency );
	else
		ri.Printf( PRINT_ALL, "N/A\n" );

	if ( glConfig.deviceSupportsGamma )
		ri.Printf( PRINT_ALL, "GAMMA: hardware w/ %d overbright bits\n", tr.overbrightBits );
	else
		ri.Printf( PRINT_ALL, "GAMMA: software w/ %d overbright bits\n", tr.overbrightBits );

	ri.Printf( PRINT_ALL, "CPU: %s\n", cpuCvar->string );

	/* default is to use triangles if compiled vertex arrays are present */
	ri.Printf( PRINT_ALL, "rendering primitives: " );
	primitives = r_primitives->integer;
	if ( primitives == 0 ) {
		if ( qglLockArraysEXT )
			primitives = 2;
		else
			primitives = 1;
	}
	if ( primitives == -1 )
		ri.Printf( PRINT_ALL, "none\n" );
	else if ( primitives == 2 )
		ri.Printf( PRINT_ALL, "single glDrawElements\n" );
	else if ( primitives == 1 )
		ri.Printf( PRINT_ALL, "multiple glArrayElement\n" );
	else if ( primitives == 3 )
		ri.Printf( PRINT_ALL, "multiple glColor4ubv + glTexCoord2fv + glVertex3fv\n" );

	ri.Printf( PRINT_ALL, "texturemode: %s\n", r_textureMode->string );
	ri.Printf( PRINT_ALL, "picmip: %d\n", r_picmip->integer );
	ri.Printf( PRINT_ALL, "picmip2: %d\n", r_picmip2->integer );
	ri.Printf( PRINT_ALL, "texture bits: %d\n", r_texturebits->integer );
	ri.Printf( PRINT_ALL, "multitexture: %s\n",           enabledStr[qglActiveTextureARB != 0] );
	ri.Printf( PRINT_ALL, "compiled vertex arrays: %s\n", enabledStr[qglLockArraysEXT != 0] );
	ri.Printf( PRINT_ALL, "texenv add: %s\n",             enabledStr[glConfig.textureEnvAddAvailable != 0] );
	ri.Printf( PRINT_ALL, "ATI truform: %s\n",            enabledStr[qglPNTrianglesiATI != 0] );
	if ( qglPNTrianglesiATI ) {
		ri.Printf( PRINT_ALL, "Truform Tess: %d\n", r_ati_truform_tess->integer );
		ri.Printf( PRINT_ALL, "Truform Point Mode: %s\n", r_ati_truform_pointmode->string );
		ri.Printf( PRINT_ALL, "Truform Normal Mode: %s\n", r_ati_truform_normalmode->string );
	}
	ri.Printf( PRINT_ALL, "NV distance fog: %s\n", enabledStr[glConfig.NVFogAvailable != 0] );
	if ( glConfig.NVFogAvailable )
		ri.Printf( PRINT_ALL, "Fog Mode: %s\n", r_nv_fogdist_mode->string );
	if ( r_finish->integer )
		ri.Printf( PRINT_ALL, "Forcing glFinish\n" );
}

/*
=================
R_VboRefresh_f

"r_vbo_refresh [list]" -- force a rebuild of the named VBO groups.
=================
*/
void R_VboRefresh_f( void ) {
	const char *arg;
	int         argc;
	int         i;

	if ( !tr.world || !glConfig.ARBVertexBufferObject )
		return;

	argc = Cmd_Argc();
	i = 1;
	if ( i < Cmd_Argc() ) do {
		arg = Cmd_Argv( i );

		if      ( !_stricmp( arg, "world" ) )    R_RefreshOptimizedWorldSurfaces_ARB();
		else if ( !_stricmp( arg, "smodels" ) )  R_RefreshStaticModels_ARB( 3 );
		else if ( !_stricmp( arg, "sverts" ) )   R_RefreshStaticModels_ARB( 1 );
		else if ( !_stricmp( arg, "sindexes" ) ) R_RefreshStaticModels_ARB( 2 );
		else if ( !_stricmp( arg, "xmodels" ) )  R_RefreshXModels_ARB( 3 );
		else if ( !_stricmp( arg, "xverts" ) )   R_RefreshXModels_ARB( 1 );
		else if ( !_stricmp( arg, "xindexes" ) ) R_RefreshXModels_ARB( 2 );
		else                                     break;   /* unrecognized token */
	} while ( ++i < argc );

	if ( argc == 1 || i < argc )
		ri.Printf( PRINT_ALL,
			"usage: r_vbo_refresh [list], where list is one or more of world, smodels, sverts, sindexes, xmodels, xverts, and xindexes\n" );
}


void R_Register( void ) {
	r_cheats = Cvar_Get( "sv_cheats", "0", CVAR_SYSTEMINFO|CVAR_ROM );

	r_maxActiveTextures           = ri.Cvar_Get( "r_maxActiveTextures", "0", CVAR_LATCH );
	r_maxTextureSize              = ri.Cvar_Get( "r_maxTextureSize", "0", CVAR_LATCH );
	r_ext_compiled_vertex_array   = ri.Cvar_Get( "r_ext_compiled_vertex_array", "1", CVAR_LATCH );
	r_ext_rescale_normal          = ri.Cvar_Get( "r_ext_rescale_normal", "1", CVAR_LATCH );
	r_ext_draw_range_elements     = ri.Cvar_Get( "r_ext_draw_range_elements", "1", CVAR_LATCH );

	r_ati_pntriangles                 = ri.Cvar_Get( "r_ati_pntriangles", "0", CVAR_ARCHIVE|CVAR_LATCH );
	r_ati_truform_tess                = ri.Cvar_Get( "r_ati_truform_tess", "1", CVAR_ARCHIVE );
	r_ati_truform_normalmode          = ri.Cvar_Get( "r_ati_truform_normalmode", "QUADRATIC", CVAR_ARCHIVE );
	r_ati_truform_pointmode           = ri.Cvar_Get( "r_ati_truform_pointmode", "CUBIC", CVAR_ARCHIVE );
	r_ati_fsaa_samples                = ri.Cvar_Get( "r_ati_fsaa_samples", "1", CVAR_ARCHIVE );
	r_ext_texture_filter_anisotropic  = ri.Cvar_Get( "r_ext_texture_filter_anisotropic", "0", CVAR_ARCHIVE );

	r_nv_fog_dist       = ri.Cvar_Get( "r_nv_fog_dist", "1", CVAR_ARCHIVE|CVAR_LATCH );
	r_nv_fogdist_mode   = ri.Cvar_Get( "r_nv_fogdist_mode", "GL_EYE_RADIAL_NV", CVAR_ARCHIVE );

	ri.Cvar_Get( "r_nv_fog_available", "1", CVAR_ROM );
	r_arb_texture_env_add       = ri.Cvar_Get( "r_arb_texture_env_add", "1", CVAR_LATCH );
	r_arb_texture_cube_map      = ri.Cvar_Get( "r_arb_texture_cube_map", "1", CVAR_LATCH );
	r_arb_texture_env_combine   = ri.Cvar_Get( "r_arb_texture_env_combine", "1", CVAR_LATCH );
	r_arb_texture_env_dot3      = ri.Cvar_Get( "r_arb_texture_env_dot3", "1", CVAR_LATCH );
	r_arb_vertex_buffer_object  = ri.Cvar_Get( "r_arb_vertex_buffer_object", "1", CVAR_LATCH );
	r_arb_vertex_program        = ri.Cvar_Get( "r_arb_vertex_program", "1", CVAR_LATCH );

	r_nv_register_combiners     = ri.Cvar_Get( "r_nv_register_combiners", "2", CVAR_LATCH );
	r_nv_texture_shader         = ri.Cvar_Get( "r_nv_texture_shader", "1", CVAR_LATCH );
	r_nv_fence                  = ri.Cvar_Get( "r_nv_fence", "1", CVAR_LATCH );
	r_nv_vertex_array_range     = ri.Cvar_Get( "r_nv_vertex_array_range", "2", CVAR_LATCH );

	r_ati_vertex_array_object   = ri.Cvar_Get( "r_ati_vertex_array_object", "1", CVAR_LATCH );
	r_ati_element_array         = ri.Cvar_Get( "r_ati_element_array", "1", CVAR_LATCH );
	r_ati_fragment_shader       = ri.Cvar_Get( "r_ati_fragment_shader", "1", CVAR_LATCH );

	r_vbo_smc_static_draw       = ri.Cvar_Get( "r_vbo_smc_static_draw", "1", CVAR_ARCHIVE|CVAR_LATCH );
	r_vbo_stream_draw           = ri.Cvar_Get( "r_vbo_stream_draw", "1", CVAR_ARCHIVE|CVAR_LATCH );
	r_vbo_interleave            = ri.Cvar_Get( "r_vbo_interleave", "0", CVAR_ARCHIVE|CVAR_LATCH );
	r_vbo_paranoia              = ri.Cvar_Get( "r_vbo_paranoia", "0", CVAR_ARCHIVE );

	r_skip_auto_config          = ri.Cvar_Get( "r_skip_auto_config", "0", CVAR_ARCHIVE|CVAR_LATCH );


	r_picmip          = ri.Cvar_Get( "r_picmip", "1", CVAR_ARCHIVE|CVAR_LATCH );
	r_picmip2         = ri.Cvar_Get( "r_picmip2", "2", CVAR_ARCHIVE|CVAR_LATCH );
#ifdef SINGLEPLAYER
	r_colorMipLevels  = ri.Cvar_Get( "r_colorMipLevels", "0", CVAR_LATCH );
#else
	r_colorMipLevels  = ri.Cvar_Get( "r_colorMipLevels", "0", CVAR_LATCH|CVAR_CHEAT );
#endif
	AssertCvarRange( r_picmip, 0.0f, 3.0f, qtrue );
	AssertCvarRange( r_picmip2, 0.0f, 3.0f, qtrue );

	r_detailTextures  = ri.Cvar_Get( "r_detailtextures", "1", CVAR_ARCHIVE|CVAR_LATCH );
	r_texturebits     = ri.Cvar_Get( "r_texturebits", "0", CVAR_ARCHIVE|CVAR_LATCH );
	r_colorbits       = ri.Cvar_Get( "r_colorbits", "32", CVAR_ARCHIVE|CVAR_LATCH );
	r_stencilbits     = ri.Cvar_Get( "r_stencilbits", "8", CVAR_ARCHIVE|CVAR_LATCH );
	r_depthbits       = ri.Cvar_Get( "r_depthbits", "0", CVAR_ARCHIVE|CVAR_LATCH );
	r_overBrightBits  = ri.Cvar_Get( "r_overBrightBits", "1", CVAR_ARCHIVE|CVAR_LATCH );
	r_ignorehwgamma   = ri.Cvar_Get( "r_ignorehwgamma", "0", CVAR_ARCHIVE|CVAR_LATCH );

	r_mode            = ri.Cvar_Get( "r_mode", "3", CVAR_ARCHIVE|CVAR_LATCH );
	r_fullscreen      = ri.Cvar_Get( "r_fullscreen", "1", CVAR_ARCHIVE|CVAR_LATCH );
	r_customwidth     = ri.Cvar_Get( "r_customwidth", "1600", CVAR_ARCHIVE|CVAR_LATCH );
	r_customheight    = ri.Cvar_Get( "r_customheight", "1024", CVAR_ARCHIVE|CVAR_LATCH );
	r_customaspect    = ri.Cvar_Get( "r_customaspect", "1", CVAR_ARCHIVE|CVAR_LATCH );

	r_simpleMipMaps   = ri.Cvar_Get( "r_simpleMipMaps", "1", CVAR_ARCHIVE|CVAR_LATCH );
	r_weightMipMaps   = ri.Cvar_Get( "r_weightMipMaps", "0", CVAR_LATCH );

	r_uiFullScreen    = ri.Cvar_Get( "r_uifullscreen", "0", 0 );
	r_displayRefresh  = ri.Cvar_Get( "r_displayRefresh", "0", CVAR_LATCH );
	AssertCvarRange( r_displayRefresh, 0.0f, 200.0f, qtrue );

	r_fullbright      = ri.Cvar_Get( "r_fullbright", "0", CVAR_LATCH|CVAR_CHEAT );
#ifdef SINGLEPLAYER
	r_intensity       = ri.Cvar_Get( "r_intensity", "1", CVAR_LATCH );
#else
	r_intensity       = ri.Cvar_Get( "r_intensity", "1", CVAR_LATCH|CVAR_CHEAT );
#endif
	r_singleShader    = ri.Cvar_Get( "r_singleShader", "0", CVAR_LATCH|CVAR_CHEAT );
	r_lodbias         = ri.Cvar_Get( "r_lodbias", "0", CVAR_ARCHIVE );
#ifdef SINGLEPLAYER
	r_flares          = ri.Cvar_Get( "r_flares", "1", CVAR_ARCHIVE );
#else
	r_flares          = ri.Cvar_Get( "r_flares", "1", CVAR_CHEAT );
#endif
	r_znear           = ri.Cvar_Get( "r_znear", "4", CVAR_CHEAT );
	AssertCvarRange( r_znear, 0.001f, 200.0f, qtrue );

	r_zfar            = ri.Cvar_Get( "r_zfar", "0", CVAR_CHEAT );
	r_znear_depthhack = ri.Cvar_Get( "r_znear_depthhack", "0.1", CVAR_CHEAT );
	AssertCvarRange( r_znear_depthhack, 0.001f, 100.0f, qtrue );

	r_ignoreGLErrors  = ri.Cvar_Get( "r_ignoreGLErrors", "1", CVAR_ARCHIVE );
	r_fastsky         = ri.Cvar_Get( "r_fastsky", "0", CVAR_ARCHIVE );
	r_inGameVideo   = ri.Cvar_Get( "r_inGameVideo", "1", CVAR_ARCHIVE );
	r_drawSun         = ri.Cvar_Get( "r_drawSun", "1", CVAR_ARCHIVE );
	r_dynamiclight    = ri.Cvar_Get( "r_dynamiclight", "1", CVAR_ARCHIVE );
	r_dlightQuality   = ri.Cvar_Get( "r_dlightQuality", "1", CVAR_ARCHIVE );
	r_finish          = ri.Cvar_Get( "r_finish", "0", CVAR_ARCHIVE );
	r_textureMode     = ri.Cvar_Get( "r_textureMode", "GL_LINEAR_MIPMAP_NEAREST", CVAR_ARCHIVE );
	r_swapDelay       = ri.Cvar_Get( "r_swapDelay", "0", CVAR_ARCHIVE );
	r_swapInterval    = ri.Cvar_Get( "r_swapInterval", "0", CVAR_ARCHIVE );
	r_gamma           = ri.Cvar_Get( "r_gamma", "1.0", CVAR_ARCHIVE );

	r_railWidth           = ri.Cvar_Get( "r_railWidth", "16", CVAR_ARCHIVE );
	r_railCoreWidth       = ri.Cvar_Get( "r_railCoreWidth", "1", CVAR_ARCHIVE );
	r_railSegmentLength   = ri.Cvar_Get( "r_railSegmentLength", "32", CVAR_ARCHIVE );

	r_primitives      = ri.Cvar_Get( "r_primitives", "0", CVAR_ARCHIVE );

	r_showImages      = ri.Cvar_Get( "r_showImages", "0", CVAR_TEMP );

	r_debugSort       = ri.Cvar_Get( "r_debugSort", "0", CVAR_CHEAT );
	r_printShaders    = ri.Cvar_Get( "r_printShaders", "0", 0 );
	r_saveFontData    = ri.Cvar_Get( "r_saveFontData", "0", 0 );

	r_showLeafLights        = ri.Cvar_Get( "r_showLeafLights", "0", CVAR_CHEAT );
	r_debugEntLight         = ri.Cvar_Get( "r_debugEntLight", "0", CVAR_CHEAT );
	r_maxEntLights          = ri.Cvar_Get( "r_maxEntLights", "8", CVAR_ARCHIVE );
#ifdef SINGLEPLAYER
	r_minEntLightIntensity  = ri.Cvar_Get( "r_minEntLightIntensity", "0.02", CVAR_ARCHIVE );
#else
	r_minEntLightIntensity  = ri.Cvar_Get( "r_minEntLightIntensity", "0.02", CVAR_ARCHIVE|CVAR_CHEAT );
#endif
	r_entLightCutoff        = ri.Cvar_Get( "r_entLightCutoff", "0.2", CVAR_ARCHIVE );
	r_entFullbright         = ri.Cvar_Get( "r_entFullbright", "0", CVAR_CHEAT );
	r_entMinLight           = ri.Cvar_Get( "r_entMinLight", ".15", CVAR_CHEAT );
	r_diffuseSunSteps       = ri.Cvar_Get( "r_diffuseSunSteps", "3", CVAR_ARCHIVE );
	r_diffuseSunQuality     = ri.Cvar_Get( "r_diffuseSunQuality", "2", CVAR_ARCHIVE );

	r_vc_makelog  = ri.Cvar_Get( "r_vc_makelog", "0", CVAR_LATCH );
	r_vc_showlog  = ri.Cvar_Get( "r_vc_showlog", "0", 0 );
	r_vc_compile  = ri.Cvar_Get( "r_vc_compile", "0", CVAR_LATCH );

	r_fog         = ri.Cvar_Get( "r_fog", "1", CVAR_CHEAT );
	r_drawworld   = ri.Cvar_Get( "r_drawworld", "1", CVAR_CHEAT );
	r_lightmap    = ri.Cvar_Get( "r_lightmap", "0", CVAR_CHEAT );
	r_graymap     = ri.Cvar_Get( "r_graymap", "0", CVAR_LATCH|CVAR_CHEAT );
	r_portalOnly  = ri.Cvar_Get( "r_portalOnly", "0", CVAR_CHEAT );

	r_flareSize     = ri.Cvar_Get( "r_flareSize", "96", CVAR_CHEAT );
	r_flareFadeIn   = ri.Cvar_Get( "r_flareFadeIn", ".2", CVAR_CHEAT );
	r_flareFadeOut  = ri.Cvar_Get( "r_flareFadeOut", ".2", CVAR_CHEAT );

	r_skipBackEnd   = ri.Cvar_Get( "r_skipBackEnd", "0", CVAR_CHEAT );

	r_measureOverdraw       = ri.Cvar_Get( "r_measureOverdraw", "0", CVAR_CHEAT );
	r_lodscale              = ri.Cvar_Get( "r_lodscale", "1", CVAR_ARCHIVE );
	r_norefresh             = ri.Cvar_Get( "r_norefresh", "0", CVAR_CHEAT );
	r_drawentities          = ri.Cvar_Get( "r_drawentities", "1", CVAR_CHEAT );
	r_drawBModels           = ri.Cvar_Get( "r_drawBModels", "1", CVAR_CHEAT );
	r_drawSModels           = ri.Cvar_Get( "r_drawSModels", "1", CVAR_CHEAT );
	r_drawXModels           = ri.Cvar_Get( "r_drawXModels", "1", CVAR_CHEAT );
	r_ignore                = ri.Cvar_Get( "r_ignore", "1", 0 );
	r_nocull                = ri.Cvar_Get( "r_nocull", "0", CVAR_CHEAT );
	r_outsideMapEnts          = ri.Cvar_Get( "outsideMapEnts", "0", CVAR_CHEAT );
	r_speeds                = ri.Cvar_Get( "r_speeds", "0", CVAR_CHEAT );
	r_verbose               = ri.Cvar_Get( "r_verbose", "0", 0 );
	r_logFile               = ri.Cvar_Get( "r_logFile", "0", 0 );
	r_debugGLErrors         = ri.Cvar_Get( "r_debugGLErrors", "0", 0 );
	r_profileDrawElements   = ri.Cvar_Get( "r_profileDrawElements", "0", CVAR_CHEAT );
	r_nobind                = ri.Cvar_Get( "r_nobind", "0", CVAR_CHEAT );
	r_showtris              = ri.Cvar_Get( "r_showtris", "0", CVAR_CHEAT );
	r_showtricounts         = ri.Cvar_Get( "r_showtricounts", "0", CVAR_CHEAT );
	r_showsurfcounts        = ri.Cvar_Get( "r_showsurfcounts", "0", CVAR_CHEAT );
	r_showsky               = ri.Cvar_Get( "r_showsky", "0", CVAR_CHEAT );
	r_shownormals           = ri.Cvar_Get( "r_shownormals", "", CVAR_CHEAT );
	r_clear                 = ri.Cvar_Get( "r_clear", "0", 0 );
	r_offsetFactor          = ri.Cvar_Get( "r_offsetfactor", "-1", CVAR_CHEAT );
	r_offsetUnits           = ri.Cvar_Get( "r_offsetunits", "-2", CVAR_CHEAT );
	r_drawBuffer            = ri.Cvar_Get( "r_drawBuffer", "GL_BACK", CVAR_CHEAT );
	r_lockpvs               = ri.Cvar_Get( "r_lockpvs", "0", CVAR_CHEAT );
	r_noportals             = ri.Cvar_Get( "r_noportals", "0", CVAR_CHEAT );
	r_shadows              = ri.Cvar_Get( "cg_shadows", "0", CVAR_ARCHIVE|CVAR_CHEAT );
	r_portalsky               = ri.Cvar_Get( "cg_skybox", "1", 0 );

	r_maxpolys      = ri.Cvar_Get( "r_maxpolys", va( "%d", MAX_POLYS ), 0 );
	r_maxpolyverts  = ri.Cvar_Get( "r_maxpolyverts", va( "%d", MAX_POLYVERTS ), 0 );

	r_showportals       = ri.Cvar_Get( "r_showportals", "0", CVAR_CHEAT );
	r_showaabbtrees     = ri.Cvar_Get( "r_showaabbtrees", "0", CVAR_CHEAT );
	r_cullBModels       = ri.Cvar_Get( "r_cullBModels", "1", 0 );
	r_showCullBModels   = ri.Cvar_Get( "r_showCullBModels", "0", CVAR_CHEAT );
	r_showCullSModels   = ri.Cvar_Get( "r_showCullSModels", "0", CVAR_CHEAT );
	r_cullXModels       = ri.Cvar_Get( "r_cullXModels", "1", 0 );
	r_showCullXModels   = ri.Cvar_Get( "r_showCullXModels", "0", CVAR_CHEAT );
	r_singlecell        = ri.Cvar_Get( "r_singlecell", "0", CVAR_CHEAT );
	r_portalbevels      = ri.Cvar_Get( "r_portalbevels", "0.7", CVAR_ARCHIVE );
	r_xdebug            = ri.Cvar_Get( "r_xdebug", "", CVAR_CHEAT );
	r_errorOnConflicts  = ri.Cvar_Get( "r_errorOnConflicts", "1", 0 );

	r_highLodDist     = ri.Cvar_Get( "r_highLodDist", "-1", CVAR_CHEAT );
	r_mediumLodDist   = ri.Cvar_Get( "r_mediumLodDist", "0", CVAR_CHEAT );
	r_lowLodDist      = ri.Cvar_Get( "r_lowLodDist", "0", CVAR_CHEAT );
	r_lodViewDist     = ri.Cvar_Get( "r_lodViewDist", "0", CVAR_CHEAT );

	r_suntest           = ri.Cvar_Get( "r_suntest", "0", CVAR_CHEAT );
	r_sunsprite_shader  = ri.Cvar_Get( "r_sunsprite_shader", "sun", 0 );
	r_sunsprite_size    = ri.Cvar_Get( "r_sunsprite_size", "16", 0 );

	r_sunflare_shader       = ri.Cvar_Get( "r_sunflare_shader", "sunFlareShader", 0 );
	r_sunflare_min_size     = ri.Cvar_Get( "r_sunflare_min_size", "0", 0 );
	r_sunflare_min_angle    = ri.Cvar_Get( "r_sunflare_min_angle", "45", 0 );
	r_sunflare_max_size     = ri.Cvar_Get( "r_sunflare_max_size", "2500", 0 );
	r_sunflare_max_angle    = ri.Cvar_Get( "r_sunflare_max_angle", "2", 0 );
	r_sunflare_max_alpha    = ri.Cvar_Get( "r_sunflare_max_alpha", "1", 0 );
	r_sunflare_fadein       = ri.Cvar_Get( "r_sunflare_fadein", "1", 0 );
	r_sunflare_fadeout      = ri.Cvar_Get( "r_sunflare_fadeout", "1", 0 );

	r_sunblind_min_angle    = ri.Cvar_Get( "r_sunblind_min_angle", "30", 0 );
	r_sunblind_max_angle    = ri.Cvar_Get( "r_sunblind_max_angle", "5", 0 );
	r_sunblind_max_darken   = ri.Cvar_Get( "r_sunblind_max_darken", ".75", 0 );
	r_sunblind_fadein       = ri.Cvar_Get( "r_sunblind_fadein", ".5", 0 );
	r_sunblind_fadeout      = ri.Cvar_Get( "r_sunblind_fadeout", "3", 0 );

	r_sunglare_min_angle    = ri.Cvar_Get( "r_sunglare_min_angle", "30", 0 );
	r_sunglare_max_angle    = ri.Cvar_Get( "r_sunglare_max_angle", "5", 0 );
	r_sunglare_max_lighten  = ri.Cvar_Get( "r_sunglare_max_lighten", ".75", 0 );
	r_sunglare_fadein       = ri.Cvar_Get( "r_sunglare_fadein", ".5", 0 );
	r_sunglare_fadeout      = ri.Cvar_Get( "r_sunglare_fadeout", "3", 0 );

	r_optimize          = ri.Cvar_Get( "r_optimize", "1", CVAR_LATCH );
	r_optimizeBackend   = ri.Cvar_Get( "r_optimizeBackend", "1", CVAR_LATCH );
	r_optimizeSModels   = ri.Cvar_Get( "r_optimizeSModels", "1", CVAR_LATCH );
	r_optimizeXModels   = ri.Cvar_Get( "r_optimizeXModels", "100", CVAR_LATCH );
	r_optimizeWorld     = ri.Cvar_Get( "r_optimizeWorld", "1", CVAR_LATCH );
	r_optimizeTextures  = ri.Cvar_Get( "r_optimizeTextures", "2", CVAR_LATCH );
	r_debugOptTex       = ri.Cvar_Get( "r_debugOptTex", "0", 0 );

	r_mem_manual    = ri.Cvar_Get( "r_mem_manual", "0", CVAR_ARCHIVE|CVAR_LATCH );
	r_mem_agp       = ri.Cvar_Get( "r_mem_agp", "8", CVAR_ARCHIVE|CVAR_LATCH );
	r_mem_video     = ri.Cvar_Get( "r_mem_video", "2", CVAR_ARCHIVE|CVAR_LATCH );
	r_mem_backend   = ri.Cvar_Get( "r_mem_backend", "0.5", CVAR_ARCHIVE|CVAR_LATCH );
	r_smc_enable    = ri.Cvar_Get( "r_smc_enable", "1", 0 );

	ri.Cmd_AddCommand( "imagelist", R_ImageList_f );
	ri.Cmd_AddCommand( "shaderlist", R_ShaderList_f );
	ri.Cmd_AddCommand( "modelist", R_ModeList_f );
	ri.Cmd_AddCommand( "screenshot", R_ScreenShot_f );
	ri.Cmd_AddCommand( "screenshotJPEG", R_ScreenShotJPEG_f );
	ri.Cmd_AddCommand( "gfxinfo", GfxInfo_f );
	ri.Cmd_AddCommand( "r_meminfo", R_MemInfo_f );
	ri.Cmd_AddCommand( "r_vc_stats", R_VC_Stats_f );
	ri.Cmd_AddCommand( "r_smc_stats", R_StaticModelCacheStats_f );
	ri.Cmd_AddCommand( "r_smc_flush", R_StaticModelCacheFlush_f );
	ri.Cmd_AddCommand( "r_loadsun", R_LoadSun_f );
	ri.Cmd_AddCommand( "r_savesun", R_SaveSun_f );
	ri.Cmd_AddCommand( "r_sunhelp", R_SunHelp_f );
	ri.Cmd_AddCommand( "r_vbo_refresh", R_VboRefresh_f );
}


/*
=================
R_Init
=================
*/
void R_Init( void ) {
	model_t *model;
	int      i;
	int      err;

	ri.Printf( PRINT_ALL, "----- R_Init -----\n" );
	/* clear all our internal state */
	memset( &tr, 0, sizeof( tr ) );
	memset( &backEnd, 0, sizeof( backEnd ) );
	memset( &tess, 0, sizeof( tess ) );

	Swap_Init();

	if ( (int)tess.xyz & 15 ) {
		Com_Printf( "WARNING: tess.xyz not 16 byte aligned\n" );
	}

	memset( tess.constantColor255, 255, sizeof( tess.constantColor255 ) );

	for ( i = 0; i < FUNCTABLE_SIZE; i++ ) {
		tr.sinTable[i] = sin( ( ( (float)i * ( 360.0f / FUNCTABLE_SIZE ) ) * M_PI ) * ( 1.0f / 180.0f ) );
		tr.squareTable[i] = ( i < FUNCTABLE_SIZE / 2 ) ? 1.0f : -1.0f;
		tr.sawToothTable[i] = (float)i / FUNCTABLE_SIZE;
		tr.inverseSawToothTable[i] = 1.0f - tr.sawToothTable[i];

		if ( i < FUNCTABLE_SIZE / 2 ) {
			if ( i < FUNCTABLE_SIZE / 4 )
				tr.triangleTable[i] = (float)i / ( FUNCTABLE_SIZE / 4 );
			else
				tr.triangleTable[i] = 1.0f - tr.triangleTable[i - FUNCTABLE_SIZE / 4];
		} else {
			tr.triangleTable[i] = -tr.triangleTable[i - FUNCTABLE_SIZE / 2];
		}
	}

	Com_NoiseInit();
	R_Register();

	max_polys = r_maxpolys->integer;
	if ( max_polys < MAX_POLYS ) {
		max_polys = MAX_POLYS;
	}

	max_polyverts = r_maxpolyverts->integer;
	if ( max_polyverts < MAX_POLYVERTS ) {
		max_polyverts = MAX_POLYVERTS;
	}
	backEndData = (backEndData_t *)ri.Hunk_Alloc( 16 * (max_polys + 2 * max_polyverts) + sizeof( backEndData_t ) );

	/* reset the per-frame scene builders */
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

	InitOpenGL();
	R_InitAllocators();

	memset( hashTable, 0, sizeof( hashTable ) );
	R_SetColorMappings();
	R_CreateBuiltinImages();
	R_DeleteVertexPrograms();

	R_InitShaders();

	/* leave a space for NULL model */
	tr.numModels = 0;
	model = (model_t *)ri.Hunk_Alloc( sizeof( model_t ) );
	model->index = tr.numModels;
	tr.models[tr.numModels++] = model;
	model->type = MOD_BAD;

	registeredFontCount = 0;
	asianLoaded = 0;
	R_SetHwLightGlobals();
	memset( &viscache, 0, sizeof( viscache ) );

	r_vc_maxAssoc         = 0;
	r_vc_maxEntries             = 0;
	r_vc_numFlushes          = 0;
	r_vc_numFills  = 0;

	err = qglGetError();
	if ( err ) {
		ri.Printf( PRINT_ALL, "glGetError() = 0x%x\n", err );
	}

	R_InitDebug();

	xmodel_animCheck  = 0;
	s_waterCount    = 0;

	FFT_Init();

	ri.Printf( PRINT_ALL, "----- finished R_Init -----\n" );
}

void R_DeleteFragmentShaders( void ) {
	int result;
	int i;

	result = glConfig.ATIFragmentShader;
	if ( glConfig.ATIFragmentShader ) {
		if ( glState.boundFragmentShader ) {
			qglBindFragmentShaderATI( 0 );
			glState.boundFragmentShader = 0;
		}
		result = tr.fragmentShaderCount;
		for ( i = 1; i <= tr.fragmentShaderCount; ++i ) {
			qglDeleteFragmentShaderATI( i );
			result = tr.fragmentShaderCount;
		}
		tr.fragmentShaderCount = 0;
		glState.boundFragmentShader = 0;
	}
}

void RE_Shutdown( int destroyWindow ) {
	ri.Printf( PRINT_ALL, "RE_Shutdown( %i )\n", destroyWindow );
	ri.Cmd_RemoveCommand( "modellist" );
	ri.Cmd_RemoveCommand( "screenshotJPEG" );
	ri.Cmd_RemoveCommand( "screenshot" );
	ri.Cmd_RemoveCommand( "imagelist" );
	ri.Cmd_RemoveCommand( "shaderlist" );
	ri.Cmd_RemoveCommand( "skinlist" );
	ri.Cmd_RemoveCommand( "gfxinfo" );
	ri.Cmd_RemoveCommand( "modelist" );
	ri.Cmd_RemoveCommand( "shaderstate" );
	ri.Cmd_RemoveCommand( "taginfo" );
	ri.Cmd_RemoveCommand( "cropimages" );
	ri.Cmd_RemoveCommand( "r_meminfo" );
	ri.Cmd_RemoveCommand( "r_vc_stats" );
	ri.Cmd_RemoveCommand( "r_smc_stats" );
	ri.Cmd_RemoveCommand( "r_smc_flush" );
	ri.Cmd_RemoveCommand( "r_loadsun" );
	ri.Cmd_RemoveCommand( "r_savesun" );
	ri.Cmd_RemoveCommand( "r_sunhelp" );
	ri.Cmd_RemoveCommand( "r_vbo_refresh" );

	if ( tr.registered ) {
		R_DeleteTextures();
		R_DeleteVertexPrograms();
		R_DeleteFragmentShaders();
		R_DeleteBuffersARB();
	}
	R_SaveLightVisHistory();
	registeredFontCount = 0;
	asianLoaded = 0;
	R_ShutdownAllocators();
	R_ShutdownStaticModels();
	if ( destroyWindow )
		GLimp_Shutdown();
	R_ShutdownDebug();
	tr.registered = qfalse;
}

/*
====================
RE_EndRegistration

Touch all images to make sure they are resident
====================
*/
void RE_EndRegistration( void ) {
	R_SyncRenderThread();
	if ( sys_info.sysMB > 100663296 )   /* 96 MB */
		RB_ShowImages();
}

#ifdef SINGLEPLAYER
extern cvar_t *com_dumpingdxf;

fileHandle_t dxfFile;

#define R_WriteDXFString( text ) { const char *dxfText = ( text ); FS_Write( dxfText, strlen( dxfText ), dxfFile ); }

/*
====================
RE_StartDXFFile

Open <map>_local / _view / _full.dxf (by com_dumpingdxf) and write the DXF
header, tables and blocks; the surfaces drawn until RE_FinishDXFFile go to
its entities section.
====================
*/
void RE_StartDXFFile( const char *mapname ) {
	char name[MAX_QPATH];
	char *filename;

	strcpy( name, mapname );
	Com_StripExtension( name, name );
	if ( abs( com_dumpingdxf->integer ) == 1 )
		strcat( name, "_local" );
	else if ( abs( com_dumpingdxf->integer ) == 2 )
		strcat( name, "_view" );
	else
		strcat( name, "_full" );
	strcat( name, ".dxf" );
	filename = Com_SkipPath( name );
	dxfFile = FS_FOpenFileWrite( filename );
	ri.Printf( PRINT_ALL, "Writting out DXF File \"%s\"...\n", filename );

	R_WriteDXFString( "999\nDXF exported from MK for the level " );
	R_WriteDXFString( mapname );
	R_WriteDXFString( "\n0\nSECTION\n2\nHEADER\n9\n$ACADVER\n1\nAC1006\n9\n$INSBASE\n10\n0.0\n20\n0.0\n30\n0.0\n0\nENDSEC\n" );
	R_WriteDXFString( "0\nSECTION\n2\nTABLES\n0\nTABLE\n2\nLTYPE\n70\n1\n0\nLTYPE\n2\nCONTINUOUS\n70\n64\n3\n" );
	R_WriteDXFString( "Solid Line\n72\n65\n73\n0\n40\n0.000000\n0\nENDTAB\n0\nTABLE\n2\nLAYER\n70\n6\n0\nLAYER\n2\n1\n" );
	R_WriteDXFString( "70\n64\n62\n7\n6\nCONTINUOUS\n0\nENDTAB\n0\nTABLE\n2\nSTYLE\n70\n0\n0\nENDTAB\n0\nENDSEC\n" );
	R_WriteDXFString( "0\nSECTION\n2\nBLOCKS\n0\nENDSEC\n" );
	R_WriteDXFString( "0\nSECTION\n2\nENTITIES\n" );
}

/*
====================
RE_FinishDXFFile

Close the DXF file and put back the cvars the dump changed.
====================
*/
void RE_FinishDXFFile( void ) {
	R_WriteDXFString( "0\nENDSEC\n0\nEOF\n" );
	FS_FCloseFile( dxfFile );
	dxfFile = 0;
	Cvar_Set( "r_nocull", "0" );
	Cvar_Set( "r_showtris", "0" );
	Cvar_Set( "r_fastsky", "0" );
	Cvar_Set( "r_highLodDist", "-1" );
	Cvar_Set( "r_errorOnConflicts", "1" );
	Cvar_Set( "com_dumpingdxf", "0" );
	ri.Printf( PRINT_ALL, "Done writting out DXF File.\n" );
}
#endif
#define REF_API_VERSION 14

/*
=================
GetRefAPI

Copy the import table into ri and fill in the export table.
=================
*/
refexport_t *GetRefAPI( int apiVersion, const refimport_t *rimp ) {
	static refexport_t re;

	ri = *rimp;

	memset( &re, 0, sizeof( re ) );

	if ( apiVersion != REF_API_VERSION ) {
		ri.Printf( PRINT_ALL, "Mismatched REF_API_VERSION: expected %i, got %i\n", REF_API_VERSION, apiVersion );
		return NULL;
	}

	re.Shutdown                 = RE_Shutdown;
	re.BeginRegistration        = RE_BeginRegistration;
	re.GetXModelByHandle        = RE_GetXModelByHandle;
	re.RegisterModel            = RE_RegisterModel;
	re.GetShaderFromModel       = RE_GetShaderFromModel;
	re.GetImageMemory           = RE_GetImageMemory;
	re.RegisterShader           = RE_RegisterShader;
	re.RegisterShaderNoMip      = RE_RegisterShaderNoMip;
	re.LoadWorldMap             = RE_LoadWorldMap;
	re.FinishLoadingModels      = RE_FinishLoadingModels;
	re.SetIgnorePrecacheErrors  = RE_SetIgnorePrecacheErrors;
	re.GetIgnorePrecacheErrors  = RE_GetIgnorePrecacheErrors;
	re.EndRegistration          = RE_EndRegistration;
	re.GetShaderName            = RE_GetShaderName;
	re.GetFarPlaneDist          = RE_GetFarPlaneDist;
	re.BeginFrame               = RE_BeginFrame;
	re.EndFrame                 = RE_EndFrame;
	re.SaveScreen               = RE_SaveScreen;
	re.BlendSavedScreen         = RE_BlendSavedScreen;
	re.MarkFragments            = RE_MarkFragments;
	re.ModelBounds              = R_ModelBounds;
	re.ClearScene               = RE_ClearScene;
	re.AddRefEntityToScene      = RE_AddRefEntityToScene;
	re.AddPolyToScene           = RE_AddPolyToScene;
	re.AddPolysToScene          = RE_AddPolysToScene;
	re.AddLightToScene          = RE_AddLightToScene;
	re.AddCoronaToScene         = RE_AddCoronaToScene;
	re.SetFarPlaneDist          = RE_SetFarPlaneDist;
	re.SetFog                   = R_SetFog;
	re.SaveFogState             = RE_SaveFogState;
	re.RestoreFogState          = RE_RestoreFogState;
	re.RenderScene              = RE_RenderScene;
	re.ClearFlares              = RE_ClearFlares;
	re.SetColor                 = RE_SetColor;
	re.StretchPic               = RE_StretchPic;
	re.StretchPicGradient       = RE_StretchPicGradient;
	re.StretchPicRotate         = RE_StretchPicRotate;
	re.DrawQuadPic              = RE_DrawQuadPic;
	re.StretchRaw               = RE_StretchRaw;
	re.UploadCinematic          = RE_UploadCinematic;
	re.RegisterFont             = RE_RegisterFont;
	re.GetEntityToken           = R_GetEntityToken;
	re.ResetImageAllocations    = R_ResetImageAllocations;
	re.FreeImageAllocations     = R_FreeImageAllocations;
	re.CubemapShot              = RE_CubemapShot;
	re.CubemapWaterShot         = RE_CubemapWaterShot;
	re.LocateDebugStrings       = RE_LocateDebugStrings;
	re.LocateDebugLines         = RE_LocateDebugLines;
	re.AddPlume                 = RE_AddPlume;
#ifdef SINGLEPLAYER
	re.StartDXFFile             = RE_StartDXFFile;
	re.FinishDXFFile            = RE_FinishDXFFile;
#endif
	re.TrackStatistics          = RE_TrackStatistics;
	re.PickShader               = RE_PickShader;
	re.Text_Width               = RE_Text_Width;
	re.Text_Height              = RE_Text_Height;
	re.Text_Paint               = RE_Text_Paint;
	re.Text_ConsoleWidth        = RE_Text_ConsoleWidth;
	re.Text_ConsolePaint        = RE_Text_ConsolePaint;
	re.Text_PaintWithCursor     = RE_Text_PaintWithCursor;
	return &re;
}
#ifndef SINGLEPLAYER
/*
=================
PbGlQuery

PunkBuster's renderer queries for its screenshot capture: the
glReadPixels entry point, the frame size and the pixel format to read.
=================
*/
int PbGlQuery( int query ) {
	switch ( query ) {
		case 101: return (int)qglReadPixels;
		case 102: return glConfig.vidWidth;
		case 103: return glConfig.vidHeight;
		case 104: return GL_RGB;
		case 105: return GL_UNSIGNED_BYTE;
	}
	return 0;
}
#endif
