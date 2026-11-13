// cl_scrn_mp.c -- master for refresh, status bar, console, chat, notify, etc

#include <stdlib.h>
#include <string.h>

#include "../qcommon/qcommon.h"
#include "cl_local.h"
#include "../universal/com_sndalias.h"
int bCL_AllowedAllocSkel;

#undef  re_CubemapShot
#define re_CubemapShot ( *(int (**)( const char *fileName, int size, int faceIndex, float n0, float n1 ))&re.CubemapShot )
#undef  re_CubemapWaterShot
#define re_CubemapWaterShot ( *(int (**)( const char *fileName, int size, int faceIndex, float *colorLow, float *colorHigh ))&re.CubemapWaterShot )
#undef  re_Text_Paint
#define re_Text_Paint ( *(void (**)( float x, float y, int font, float scale, const float *color, const char *text, float charWidth, int limit, int style ))&re.Text_Paint )
#undef  re_Text_ConsolePaint
#define re_Text_ConsolePaint ( *(int (**)( float x, float y, int font, float scale, const float *color, const void *text, float charWidth, int limit, int style ))&re.Text_ConsolePaint )

int  scr_initialized;
int         scr_updatingScreen;

/* the debug graph's samples */
typedef struct {
	float   value;
	int     color;
} graphsamp_t;

static int         current;
static graphsamp_t values[1024];

cvar_t *cl_timegraph;
cvar_t *cl_debuggraph;
cvar_t *cl_graphheight;
cvar_t *cl_graphscale;
cvar_t *cl_graphshift;

/* stereoFrame_t */
#define STEREO_CENTER       0
#define STEREO_LEFT         1
#define STEREO_RIGHT        2

#define KEYCATCH_UI         0x0002

void SCR_DrawNamedPic( const char *picname, int type,
                               float x, float y, float w, float h ) {
	int hShader;

	hShader = re_RegisterShader( picname, type );
	SCR_AdjustFrom640( &x, &y, &w, &h );
	re.StretchPic( x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f, hShader );
}

/*
===================
SCR_AdjustFrom640

Adjusted for resolution and screen aspect ratio
===================
*/
void SCR_AdjustFrom640( float *x, float *y, float *w, float *h ) {
	float xscale;
	float  yscale;

	xscale = cls.glconfig.vidWidth / 640.0f;
	yscale = cls.glconfig.vidHeight / 480.0f;

	if ( x )
		*x = xscale * *x;
	if ( y )
		*y = yscale * *y;
	if ( w )
		*w = xscale * *w;
	if ( h )
		*h = yscale * *h;
}

void SCR_FillRect( const float *color, float x, float y, float w, float h ) {
	re.SetColor( color );
	SCR_AdjustFrom640( &x, &y, &w, &h );
	re.StretchPic( x, y, w, h, 0.0f, 0.0f, 0.0f, 0.0f, cls.whiteShader );
	re.SetColor( NULL );
}

void SCR_DrawPic( float x, float y, float w, float h, int hShader ) {
	SCR_AdjustFrom640( &x, &y, &w, &h );
	re.StretchPic( x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f, hShader );
}

/*
=================
SCR_AdjustTo640

Physical coordinates back to the 640x480 virtual screen
=================
*/
void SCR_AdjustTo640( float *x, float *y, float *w, float *h ) {
	if ( x )
		*x = (float)( (float)640.0f / cls.glconfig.vidWidth ) * *x;
	if ( y )
		*y = (float)( (float)480.0f / cls.glconfig.vidHeight ) * *y;
	if ( h )
		*h = (float)( (float)480.0f / cls.glconfig.vidHeight ) * *h;
	if ( w )
		*w = (float)( (float)640.0f / cls.glconfig.vidWidth ) * *w;
}

/*
===================
SCR_DrawSmallChar

small chars are drawn at native screen resolution
===================
*/
void SCR_DrawSmallChar( int ch, int x, int y ) {
	float  color[4];
	float  sx, sy, scale, charWidth;

	color[0] = 1.0f;
	color[1] = 1.0f;
	color[2] = 1.0f;
	color[3] = 1.0f;

	sx        = x;
	sy        = y + 16.0f;
	charWidth = 8.0f;
	scale     = 1.0f / 3.0f;
	SCR_AdjustTo640( &sx, &sy, &charWidth, &scale );

	re_Text_Paint( sx, sy, 5, scale, color, va( "%c", ch ), charWidth, 0, 0 );
}

/*
========================
SCR_DrawSmallStringExt

small strings are drawn at native screen resolution
========================
*/
void SCR_DrawSmallStringExt( const char *str, const float *color, int x, int y ) {
	float  sx, sy, scale, charWidth;

	sx        = x;
	sy        = y + 16.0f;
	charWidth = 8.0f;
	scale     = 1.0f / 3.0f;
	SCR_AdjustTo640( &sx, &sy, &charWidth, &scale );

	re_Text_Paint( sx, sy, 5, scale, color, str, charWidth, 0, 0 );
}

/*
=======================
SCR_DrawConsoleString
=======================
*/
void SCR_DrawConsoleString( int x, int y, const void *text, const float *color, int maxChars ) {
	float  sx, sy, scale, charWidth;

	sx        = x;
	sy        = y + 16.0f;
	charWidth = 8.0f;
	scale     = 1.0f / 3.0f;
	SCR_AdjustTo640( &sx, &sy, &charWidth, &scale );

	re_Text_ConsolePaint( sx, sy, 5, scale, color, text, charWidth, maxChars, 0 );
}

void SCR_DrawDemoRecording( void ) {
	char   string[1024];
	vec4_t color;
	int    pos;

	if ( !clc.demorecording )
		return;

	pos = FS_FTell( clc.demofile );
	if ( Cvar_FindVar( "cg_showdemoname" )->integer == 1 )
		sprintf( string, "RECORDING %s: %ik", clc.demoName, pos / 1024 );
	else
		sprintf( string, "RECORDING: %ik", pos / 1024 );

	CL_LookupColor( COLOR_WHITE, color );
	re_Text_Paint( 5.0f, 479.0f, 5, 1.0f / 3.0f, color, string, 8.0f, 0, 0 );
}

void SCR_DebugGraph( float value, int color ) {
	values[current & 1023].value = value;
	values[current & 1023].color = color;
	current++;
}

/*
====================
SCR_DrawDebugGraph
====================
*/
void SCR_DrawDebugGraph( void ) {
	int    a, x, y, w, h;
	float v;
	float  fh;
	vec4_t color;

	w = cls.glconfig.vidWidth;
	x = 0;
	y = cls.glconfig.vidHeight;

	CL_LookupColor( COLOR_BLACK, color );
	re.SetColor( color );
	fh = (float)cl_graphheight->integer;
	re.StretchPic( x, (float)y - fh, w, fh, 0.0f, 0.0f, 0.0f, 0.0f, cls.whiteShader );
	re.SetColor( NULL );

	for ( a = 0; a < w; a++ ) {
		v = values[( current - a - 1 ) & 1023].value;
		v = v * cl_graphscale->integer + cl_graphshift->integer;

		if ( v < 0 )
			v += cl_graphheight->integer * ( 1 - (int)( v / cl_graphheight->integer ) );
		h = (int)v % cl_graphheight->integer;

		re.StretchPic( x + w - 1 - a, y - h, 1.0f, h, 0.0f, 0.0f, 0.0f, 0.0f, cls.whiteShader );
	}
}

void CL_CubemapShotUsage( void ) {
	Com_Printf( "Syntax: cubemapShot size basefilename [water r0 g0 b0 r90 g90 b90 | fresnel n0 n1]\n" );
	Com_Printf( "size must be a power of 2 >= 4 and <= 1024\n" );
	Com_Printf( "screenshots will be written to 'env/basefilename_*.tga'\n" );
	Com_Printf( "basefilename must not exceed %i chars\n", 40 );
	Com_Printf( "If 'water' is specified, a diffuse water color cubemap is generated using local lighting.\n" );
	Com_Printf( "The water has the given colors at the given angles, and blends between them in the middle.\n" );
	Com_Printf( "If 'fresnel' is specified, the alpha channel of the cubemap contains the reflection factor.\n" );
	Com_Printf( "n0 and n1 are the index of refraction of the 'air' and 'water' surfaces, respectively.\n" );
	Com_Printf( "The index of refraction must always be 1 or greater.\n" );
	Com_Printf( "This is always calculated, and defaults to air-water interface (n0 = 1, n1 = 1.333).\n" );
}

/*
==================
CL_CubeMapShot_f

Renders the six axis views to env/<base>_<face>.tga
==================
*/
void CL_CubeMapShot_f( void ) {
	float        n1, n0;
	float        colorHigh[3];             /* water args 7..9 */
	float        colorLow[3];              /* water args 4..6 */
	char         basefilename[64];
	int          size;
	int          i;
	static const char *cl_cubemapFaceSuffixes[6] = { "_up", "_dn", "_lf", "_rt", "_ft", "_bk" };

	n0 = 1.0f;
	n1 = 1.333f;

	if ( !cgvm ) {
		Com_Printf( "must be in a map to use this command\n" );
		return;
	}

	if ( Cmd_Argc() < 3 || strlen( Cmd_Argv( 2 ) ) > 40 ) {
		CL_CubemapShotUsage();
		return;
	}
	strcpy( basefilename, Cmd_Argv( 2 ) );

	size = atoi( Cmd_Argv( 1 ) );
	if ( size < 4 || size > 1024 || ( size & ( size - 1 ) ) ) {
		CL_CubemapShotUsage();
		return;
	}

	if ( Cmd_Argc() == 10 ) {
		if ( _stricmp( Cmd_Argv( 3 ), "water" ) ) {
			CL_CubemapShotUsage();
			return;
		}

		colorLow[0]  = atof( Cmd_Argv( 4 ) );
		colorLow[1]  = atof( Cmd_Argv( 5 ) );
		colorLow[2]  = atof( Cmd_Argv( 6 ) );
		colorHigh[0] = atof( Cmd_Argv( 7 ) );
		colorHigh[1] = atof( Cmd_Argv( 8 ) );
		colorHigh[2] = atof( Cmd_Argv( 9 ) );

		for ( i = 1; i <= 6; i++ )
			re_CubemapWaterShot( va( "env/%s%s.tga", basefilename, cl_cubemapFaceSuffixes[i - 1] ),
			                     size, i, colorLow, colorHigh );
		return;
	}

	if ( Cmd_Argc() == 6 ) {
		if ( _stricmp( Cmd_Argv( 3 ), "fresnel" ) ) {
			CL_CubemapShotUsage();
			return;
		}

		n0 = atof( Cmd_Argv( 4 ) );
		n1 = atof( Cmd_Argv( 5 ) );
		if ( n0 < 1.0f || n1 < 1.0f ) {
			CL_CubemapShotUsage();
			return;
		}
	} else if ( Cmd_Argc() != 3 ) {
		CL_CubemapShotUsage();
		return;
	}

	if ( !++com_skelTimeStamp )
		com_skelTimeStamp = 1;
	bCL_AllowedAllocSkel = 1;

	for ( i = 1; i <= 6; i++ ) {
		re.BeginFrame( 0 );
		VM_Call( cgvm, CG_DRAW_ACTIVE_FRAME, cl.serverTime, 0, clc.demoplaying, i, size, qtrue );
		re.EndFrame( NULL, NULL );
		re_CubemapShot( va( "env/%s%s.tga", basefilename, cl_cubemapFaceSuffixes[i - 1] ),
		                size, i, n0, n1 );
	}

	bCL_AllowedAllocSkel = 0;
	Hunk_ClearTempMemory();
}

void SCR_Init( void ) {
	cl_timegraph   = Cvar_Get( "timegraph",   "0",  CVAR_CHEAT );
	cl_debuggraph  = Cvar_Get( "debuggraph",  "0",  CVAR_CHEAT );
	cl_graphheight = Cvar_Get( "graphheight", "32", CVAR_CHEAT );
	cl_graphscale  = Cvar_Get( "graphscale",  "1",  CVAR_CHEAT );
	cl_graphshift  = Cvar_Get( "graphshift",  "0",  CVAR_CHEAT );

	scr_initialized = qtrue;
}

/*
=====================
SCR_DrawScreenField

This will be called twice if rendering in stereo mode
=====================
*/
static void SCR_DrawScreenField( int stereoFrame ) {
	vec4_t color;

	re.BeginFrame( stereoFrame );

	if ( cls.state != CA_ACTIVE ) {
		if ( cls.glconfig.vidWidth * 480 > cls.glconfig.vidHeight * 640 ) {
			CL_LookupColor( COLOR_BLACK, color );
			re.SetColor( color );
			re.StretchPic( 0.0f, 0.0f, cls.glconfig.vidWidth, cls.glconfig.vidHeight,
			                   0.0f, 0.0f, 0.0f, 0.0f, cls.whiteShader );
			re.SetColor( NULL );
		}
	}

	if ( !uivm ) {
		Com_DPrintf( "draw screen without UI loaded\n" );
		return;
	}

	if ( !VM_Call( uivm, UI_IS_FULLSCREEN ) ) {
		switch ( cls.state ) {
		case CA_CINEMATIC:
			SCR_DrawCinematic();
			break;

		case CA_LOGO:
			CL_DrawLogo();
			if ( cls.state != CA_LOGO )
				return;
			break;

		case CA_DISCONNECTED:
			MSS_StopSounds( 0 );
			VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
			break;

		case CA_CONNECTING:
		case CA_CHALLENGING:
		case CA_CONNECTED:
			VM_Call( uivm, UI_REFRESH, cls.realtime );
			VM_Call( uivm, UI_DRAW_CONNECT_SCREEN, qfalse );
			break;

		case CA_LOADING:
		case CA_PRIMED:
			CL_CGameRendering( stereoFrame, qtrue );
			VM_Call( uivm, UI_REFRESH, cls.realtime );
			VM_Call( uivm, UI_DRAW_CONNECT_SCREEN, qtrue );
			break;

		case CA_ACTIVE:
			CL_CGameRendering( stereoFrame, qtrue );
			SCR_DrawDemoRecording();
			break;

		default:
			Com_Error( ERR_FATAL, "\x15SCR_DrawScreenField: bad cls.state" );
			break;
		}
	} else {
		/* a fullscreen menu covers the scene: the cgame still runs its frame but draws nothing */
		switch ( cls.state ) {
		case CA_DISCONNECTED:
		case CA_CONNECTING:
		case CA_CHALLENGING:
		case CA_CONNECTED:
		case CA_CINEMATIC:
		case CA_LOGO:
			break;

		case CA_LOADING:
		case CA_PRIMED:
		case CA_ACTIVE:
			CL_CGameRendering( stereoFrame, qfalse );
			break;

		default:
			Com_Error( ERR_FATAL, "\x15SCR_DrawScreenField: bad cls.state" );
			break;
		}
	}

	if ( ( cls.keyCatchers & KEYCATCH_UI ) && uivm )
		VM_Call( uivm, UI_REFRESH, cls.realtime );

	Con_DrawConsole();

	if ( cl_debuggraph->integer || cl_timegraph->integer || cl_debugMove->integer )
		SCR_DrawDebugGraph();

	if ( net_showprofile->integer )
		Net_DisplayProfile();
}

/*
==================
SCR_UpdateScreen

This is called every frame, and can also be called explicitly to flush
text to the screen.
==================
*/
void SCR_UpdateScreen( void ) {
	if ( cls.state == CA_LOADING )
		Sys_LoadingKeepAlive();

	if ( !scr_initialized )
		return;

	if ( scr_updatingScreen )
		return;
	scr_updatingScreen = qtrue;

	if ( cls.state == CA_ACTIVE ) {
		if ( ++com_skelTimeStamp == 0 )
			com_skelTimeStamp = 1;
		bCL_AllowedAllocSkel = qtrue;
	}

	if ( cls.glconfig.stereoEnabled ) {
		SCR_DrawScreenField( STEREO_LEFT );
		SCR_DrawScreenField( STEREO_RIGHT );
	} else {
		SCR_DrawScreenField( STEREO_CENTER );
	}

	if ( com_speeds->integer )
		re.EndFrame( &time_backend, &time_game );
	else
		re.EndFrame( NULL, NULL );

	if ( cls.state == CA_ACTIVE ) {
		bCL_AllowedAllocSkel = qfalse;
		Hunk_ClearTempMemory();
	}

	scr_updatingScreen = qfalse;
}

/*
==================
SCR_UpdateScreen_f

The updatescreen command only draws while the level loads
==================
*/
void SCR_UpdateScreen_f( void ) {
	if ( cls.state == CA_LOADING ) {
		SCR_UpdateScreen();
	}
}
