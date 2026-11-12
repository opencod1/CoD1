/*
=======================================================================

USER INTERFACE MAIN

=======================================================================
*/

#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <ctype.h>

#include "ui_local.h"

// owner draw ids, feeders and display flags from menudef.h
#define UI_HANDICAP                 200
#define UI_EFFECTS                  201
#define UI_MAPPREVIEW               206
#define UI_SKILL                    207
#define UI_MAPCINEMATIC             244
#define UI_GLINFO                   249
#define UI_KEYBINDSTATUS            250
#define UI_PREVIEWCINEMATIC         254
#define UI_STARTMAPCINEMATIC        255
#define UI_SAVEGAME_SHOT            258
#define UI_LEVELSHOT                260
#define UI_LOADSTATUSBAR            261
#define UI_SAVEGAMENAME             262
#define UI_SAVEGAMEINFO             263

#define UI_SHOW_LEADER              0x00000001
#define UI_SHOW_NOTLEADER           0x00000002
#define UI_SHOW_NEWHIGHSCORE        0x00000008
#define UI_SHOW_DEMOAVAILABLE       0x00000010
#define UI_SHOW_NEWBESTTIME         0x00000020

#define FEEDER_MODS                 0x09
#define FEEDER_DEMOS                0x0a
#define FEEDER_CINEMATICS           0x0f
#define FEEDER_SAVEGAMES            0x10
#define FEEDER_PICKSPAWN            0x11

// savegame list sort keys
#define SORT_SAVENAME               0
#define SORT_SAVETIME               1

// savegame header version
#define SAVE_VERSION                282

// UI_FilledBar flags
#define BAR_LEFT                    0x0001
#define BAR_CENTER                  0x0002
#define BAR_VERT                    0x0004
#define BAR_NOHUDALPHA              0x0008
#define BAR_BG                      0x0010
#define BAR_BGSPACING_X0Y5          0x0020
#define BAR_BGSPACING_X0Y0          0x0040
#define BAR_LERP_COLOR              0x0100
#define BAR_BORDERSIZE              2

#define HUD_HORIZONTAL              0x01

#define ITEM_TEXTSTYLE_SHADOWED     3
#define ITEM_TEXTSTYLE_SHADOWEDMORE 6

// menu font indexes
#define UI_FONT_DEFAULT             0
#define UI_FONT_BIG                 2
#define UI_FONT_SMALL               3
#define UI_FONT_BOLD                4
#define UI_FONT_CONSOLE             5

#define ASSET_GRADIENTBAR           "ui/assets/gradientbar2.tga"
#define ASSET_SCROLLBAR             "ui/assets/scrollbar.tga"
#define ASSET_SCROLLBAR_ARROWDOWN   "ui/assets/scrollbar_arrow_dwn_a.tga"
#define ASSET_SCROLLBAR_ARROWUP     "ui/assets/scrollbar_arrow_up_a.tga"
#define ASSET_SCROLLBAR_ARROWLEFT   "ui/assets/scrollbar_arrow_left.tga"
#define ASSET_SCROLLBAR_ARROWRIGHT  "ui/assets/scrollbar_arrow_right.tga"
#define ASSET_SCROLL_THUMB          "ui/assets/scrollbar_thumb.tga"
#define ASSET_SLIDER_BAR            "ui/assets/slider2.tga"
#define ASSET_SLIDER_THUMB          "ui/assets/sliderbutt_1.tga"

#define SCREEN_WIDTH                640
#define SCREEN_HEIGHT               480
#define KEYCATCH_UI                 0x0002
#define CIN_system                  1
#define CIN_loop                    2
#define CIN_silent                  8

#define PLAYERS_PER_TEAM            5

// lerps a color from v to b by s
#define Vector4Average( v, b, s, o ) ( ( o )[0] = ( ( v )[0] * ( 1 - ( s ) ) ) + ( ( b )[0] * ( s ) ), \
									   ( o )[1] = ( ( v )[1] * ( 1 - ( s ) ) ) + ( ( b )[1] * ( s ) ), \
									   ( o )[2] = ( ( v )[2] * ( 1 - ( s ) ) ) + ( ( b )[2] * ( s ) ), \
									   ( o )[3] = ( ( v )[3] * ( 1 - ( s ) ) ) + ( ( b )[3] * ( s ) ) )

uiInfo_t uiInfo;

static const char *MonthAbbrev[] = {
	"EXE_MONTH_ABV_JANUARY", "EXE_MONTH_ABV_FEBRUARY", "EXE_MONTH_ABV_MARCH",
	"EXE_MONTH_ABV_APRIL", "EXE_MONTH_ABV_MAY", "EXE_MONTH_ABV_JUN",
	"EXE_MONTH_ABV_JULY", "EXE_MONTH_ABV_AUGUST", "EXE_MONTH_ABV_SEPTEMBER",
	"EXE_MONTH_ABV_OCTOBER", "EXE_MONTH_ABV_NOVEMBER", "EXE_MONTH_ABV_DECEMBER"
};

static const char *skillLevels[] = {
	"I Can Win",
	"Bring It On",
	"Hurt Me Plenty",
	"Hardcore",
	"Nightmare"
};

static const int numSkillLevels = sizeof( skillLevels ) / sizeof( const char* );

// effects colors, game to ui order and back
static int gamecodetoui[] = {4,2,3,0,5,1,6};
static int uitogamecode[] = {4,6,2,3,1,5,7};

vmCvar_t ui_spSkill;
vmCvar_t ui_brass;
vmCvar_t ui_marks;
vmCvar_t ui_smallFont;
vmCvar_t ui_bigFont;
vmCvar_t ui_extraBigFont;
vmCvar_t ui_selectedPlayer;
vmCvar_t ui_menuFiles;
vmCvar_t ui_currentMap;
vmCvar_t ui_currentNetMap;
vmCvar_t ui_initialized;
vmCvar_t ui_debug;
vmCvar_t ui_cmd;
vmCvar_t ui_prevTeam;
vmCvar_t ui_prevClass;
vmCvar_t ui_prevWeapon;
vmCvar_t ui_newScriptMenu;
vmCvar_t ui_newScriptMenuIndex;
vmCvar_t ui_scriptMenu;
vmCvar_t ui_scriptMenuIndex;
vmCvar_t ui_scriptMenuAllowResponse;
vmCvar_t ui_waitingScriptMenu;
vmCvar_t ui_waitingScriptMenuIndex;
vmCvar_t ui_waitingScriptMenuNoMouse;
vmCvar_t ui_hudAlpha;
vmCvar_t ui_savegameName;
vmCvar_t ui_campaign;
vmCvar_t ui_languagewarnings;
vmCvar_t ui_languagewarningsaserrors;

vmCvar_t ui_new;

typedef struct {
	vmCvar_t    *vmCvar;
	char        *cvarName;
	char        *defaultString;
	int         cvarFlags;
} cvarTable_t;

cvarTable_t cvarTable[] = {
	{ &ui_spSkill, "g_spSkill", "2", CVAR_ARCHIVE | CVAR_LATCH },
	{ &ui_brass, "cg_brass", "1", CVAR_ARCHIVE },
	{ &ui_marks, "cg_marks", "1", CVAR_ARCHIVE },
	{ &ui_smallFont, "ui_smallFont", "0.25", CVAR_ARCHIVE },
	{ &ui_bigFont, "ui_bigFont", "0.4", CVAR_ARCHIVE },
	{ &ui_extraBigFont, "ui_extraBigFont", "0.55", CVAR_ARCHIVE },
	{ &ui_selectedPlayer, "cg_selectedPlayer", "0", CVAR_ARCHIVE },
	{ &ui_menuFiles, "ui_menuFiles", "ui/menus.txt", 0 },
	{ &ui_currentMap, "ui_currentMap", "0", CVAR_ARCHIVE },
	{ &ui_currentNetMap, "ui_currentNetMap", "0", CVAR_ARCHIVE },
	{ &ui_initialized, "ui_initialized", "0", CVAR_TEMP },
	{ &ui_debug, "ui_debug", "0", CVAR_TEMP },
	{ &ui_cmd, "ui_cmd", "", 0 },
	{ &ui_prevTeam, "ui_prevTeam", "-1", 0 },
	{ &ui_prevClass, "ui_prevClass", "-1", 0 },
	{ &ui_prevWeapon, "ui_prevWeapon", "-1", 0 },
	{ &ui_newScriptMenu, "ui_newScriptMenu", "", CVAR_ROM },
	{ &ui_newScriptMenuIndex, "ui_newScriptMenuIndex", "-1", CVAR_ROM },
	{ &ui_scriptMenu, "ui_scriptMenu", "", CVAR_ROM },
	{ &ui_scriptMenuIndex, "ui_scriptMenuIndex", "-1", CVAR_ROM },
	{ &ui_scriptMenuAllowResponse, "ui_scriptMenuAllowResponse", "1", CVAR_ROM },
	{ &ui_waitingScriptMenu, "ui_waitingScriptMenu", "", CVAR_ROM },
	{ &ui_waitingScriptMenuIndex, "ui_waitingScriptMenuIndex", "-1", CVAR_ROM },
	{ &ui_waitingScriptMenuNoMouse, "ui_waitingScriptMenuNoMouse", "0", CVAR_ROM },
	{ &ui_hudAlpha, "cg_hudAlpha", "1.0", CVAR_ARCHIVE },
	{ &ui_savegameName, "ui_savegameName", "", CVAR_ROM },
	{ &ui_campaign, "ui_campaign", "american", CVAR_ARCHIVE },
	{ &ui_languagewarnings, "cl_languagewarnings", "0", 0 },
	{ &ui_languagewarningsaserrors, "cl_languagewarningsaserrors", "0", 0 }
};

int cvarTableSize = sizeof( cvarTable ) / sizeof( cvarTable[0] );

static void UI_FeederSelection( float feederID, int index );

/*
================
vmMain

This is the only way control passes into the module.
This must be the very first function compiled into the .qvm file
================
*/
int vmMain( int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7, int arg8, int arg9, int arg10, int arg11  ) {
	switch ( command ) {
	case UI_GETAPIVERSION:
		return UI_API_VERSION;

	case UI_INIT:
		_UI_Init();
		return 0;

	case UI_SHUTDOWN:
		_UI_Shutdown();
		return 0;

	case UI_KEY_EVENT:
		_UI_KeyEvent( arg0, arg1 );
		return 0;

	case UI_MOUSE_EVENT:
		_UI_MouseEvent( arg0, arg1 );
		return 0;

	case UI_REFRESH:
		_UI_Refresh( arg0 );
		return 0;

	case UI_IS_FULLSCREEN:
		return _UI_IsFullscreen();

	case UI_SET_ACTIVE_MENU:
		// qtrue if a menu was opened
		return _UI_SetActiveMenu( arg0 );

	case UI_GET_ACTIVE_MENU:
		return _UI_GetActiveMenu();

	case UI_MENUS_ANY_FULLSCREEN_VISIBLE:
		return Menus_AnyFullScreenVisible();

	case UI_CONSOLE_COMMAND:
		return UI_ConsoleCommand( arg0 );

	case UI_DRAW_CONNECT_SCREEN:
		UI_DrawConnectScreen();
		return 0;

	case UI_LOAD_SCRIPT_MENU:
		return Load_ScriptMenu( (const char *)arg0, arg1 );

	case UI_GET_FONT_INFO:
		// the scale is sent as a percentage
		return (int)UI_GetFontInfo( arg0, arg1 * 0.01f );
	}

	return -1;
}


void AssetCache( void ) {
	int n;

	uiInfo.uiDC.Assets.gradientBar = trap_R_RegisterShaderNoMip( ASSET_GRADIENTBAR, 2 );
	uiInfo.uiDC.Assets.fxBasePic = trap_R_RegisterShaderNoMip( "menu/art/fx_base", 2 );
	uiInfo.uiDC.Assets.fxPic[0] = trap_R_RegisterShaderNoMip( "menu/art/fx_red", 2 );
	uiInfo.uiDC.Assets.fxPic[1] = trap_R_RegisterShaderNoMip( "menu/art/fx_yel", 2 );
	uiInfo.uiDC.Assets.fxPic[2] = trap_R_RegisterShaderNoMip( "menu/art/fx_grn", 2 );
	uiInfo.uiDC.Assets.fxPic[3] = trap_R_RegisterShaderNoMip( "menu/art/fx_teal", 2 );
	uiInfo.uiDC.Assets.fxPic[4] = trap_R_RegisterShaderNoMip( "menu/art/fx_blue", 2 );
	uiInfo.uiDC.Assets.fxPic[5] = trap_R_RegisterShaderNoMip( "menu/art/fx_cyan", 2 );
	uiInfo.uiDC.Assets.fxPic[6] = trap_R_RegisterShaderNoMip( "menu/art/fx_white", 2 );
	uiInfo.uiDC.Assets.scrollBar = trap_R_RegisterShaderNoMip( ASSET_SCROLLBAR, 2 );
	uiInfo.uiDC.Assets.scrollBarArrowDown = trap_R_RegisterShaderNoMip( ASSET_SCROLLBAR_ARROWDOWN, 2 );
	uiInfo.uiDC.Assets.scrollBarArrowUp = trap_R_RegisterShaderNoMip( ASSET_SCROLLBAR_ARROWUP, 2 );
	uiInfo.uiDC.Assets.scrollBarArrowLeft = trap_R_RegisterShaderNoMip( ASSET_SCROLLBAR_ARROWLEFT, 2 );
	uiInfo.uiDC.Assets.scrollBarArrowRight = trap_R_RegisterShaderNoMip( ASSET_SCROLLBAR_ARROWRIGHT, 2 );
	uiInfo.uiDC.Assets.scrollBarThumb = trap_R_RegisterShaderNoMip( ASSET_SCROLL_THUMB, 2 );
	uiInfo.uiDC.Assets.sliderBar = trap_R_RegisterShaderNoMip( ASSET_SLIDER_BAR, 2 );
	uiInfo.uiDC.Assets.sliderThumb = trap_R_RegisterShaderNoMip( ASSET_SLIDER_THUMB, 2 );
}

void _UI_DrawSides( float x, float y, float w, float h, float size ) {
	UI_AdjustFrom640( &x, &y, &w, &h );
	size *= uiInfo.uiDC.xscale;
	trap_R_DrawStretchPic( x, y, size, h, 0, 0, 0, 0, uiInfo.uiDC.whiteShader );
	trap_R_DrawStretchPic( x + w - size, y, size, h, 0, 0, 0, 0, uiInfo.uiDC.whiteShader );
}

void _UI_DrawTopBottom( float x, float y, float w, float h, float size ) {
	UI_AdjustFrom640( &x, &y, &w, &h );
	size *= uiInfo.uiDC.yscale;
	trap_R_DrawStretchPic( x, y, w, size, 0, 0, 0, 0, uiInfo.uiDC.whiteShader );
	trap_R_DrawStretchPic( x, y + h - size, w, size, 0, 0, 0, 0, uiInfo.uiDC.whiteShader );
}
/*
================
UI_DrawRect

Coordinates are 640*480 virtual values
=================
*/
void _UI_DrawRect( float x, float y, float width, float height, float size, const float *color ) {
	trap_R_SetColor( color );

	_UI_DrawTopBottom( x, y, width, height, size );
	_UI_DrawSides( x, y, width, height, size );

	trap_R_SetColor( NULL );
}

/*
================
UI_GetFontInfo

The font for a menu font index at a text scale.  The big, small and console
fonts are fixed; the others depend on the scaled size.
================
*/
fontInfo_t *UI_GetFontInfo( int font, float scale ) {
	float scaledSize;

	if ( font == UI_FONT_BIG ) {
		return &uiInfo.uiDC.Assets.bigFont;
	}
	if ( font == UI_FONT_SMALL ) {
		return &uiInfo.uiDC.Assets.smallFont;
	}
	if ( font == UI_FONT_CONSOLE ) {
		return &uiInfo.uiDC.Assets.consoleFont;
	}

	scaledSize = uiInfo.uiDC.yscale * scale;

	if ( font == UI_FONT_BOLD ) {
		if ( scaledSize <= ui_smallFont.value ) {
			return &uiInfo.uiDC.Assets.smallFont;
		}
		if ( scaledSize >= ui_bigFont.value ) {
			return &uiInfo.uiDC.Assets.boldFont;
		}
		return &uiInfo.uiDC.Assets.textFont;
	}

	if ( scaledSize <= ui_smallFont.value ) {
		return &uiInfo.uiDC.Assets.smallFont;
	}
	if ( scaledSize >= ui_extraBigFont.value ) {
		return &uiInfo.uiDC.Assets.extraBigFont;
	}
	if ( scaledSize >= ui_bigFont.value ) {
		return &uiInfo.uiDC.Assets.bigFont;
	}
	return &uiInfo.uiDC.Assets.textFont;
}

void UI_ShowPostGame( qboolean newHigh ) {
	trap_Cvar_Set( "cg_thirdPerson", "0" );
	trap_Cvar_Set( "sv_killserver", "1" );
	uiInfo.soundHighScore = newHigh;
	_UI_SetActiveMenu( UIMENU_POSTGAME );
}
/*
=================
_UI_Refresh
=================
*/

void UI_DrawCenteredPic( qhandle_t image, int w, int h ) {
	int x, y;
	x = ( SCREEN_WIDTH - w ) / 2;
	y = ( SCREEN_HEIGHT - h ) / 2;
	UI_DrawHandlePic( x, y, w, h, image );
}

#define UI_FPS_FRAMES   4
void _UI_Refresh( int realtime ) {
	static int index;
	static int previousTimes[UI_FPS_FRAMES];

	uiInfo.uiDC.frameTime = realtime - uiInfo.uiDC.realTime;
	uiInfo.uiDC.realTime = realtime;

	previousTimes[index % UI_FPS_FRAMES] = uiInfo.uiDC.frameTime;
	index++;
	if ( index > UI_FPS_FRAMES ) {
		int i, total;
		// average multiple frames together to smooth changes out a bit
		total = 0;
		for ( i = 0 ; i < UI_FPS_FRAMES ; i++ ) {
			total += previousTimes[i];
		}
		if ( !total ) {
			total = 1;
		}
		uiInfo.uiDC.FPS = 1000 * UI_FPS_FRAMES / total;
	}

	UI_UpdateCvars();

	if ( Menu_Count() > 0 ) {
		// paint all the menus
		Menu_PaintAll();
	}

	// draw cursor
	UI_SetColor( NULL );
	if ( Menu_Count() > 0 && _UI_GetActiveMenu() != UIMENU_BRIEFING ) {
		UI_DrawHandlePic( uiInfo.uiDC.cursorx - 16.0f, uiInfo.uiDC.cursory - 16.0f, 32, 32, uiInfo.uiDC.Assets.cursor );
	}
}

/*
=================
_UI_Shutdown
=================
*/
void _UI_Shutdown( void ) {
}

char *defaultMenu = NULL;

char *GetMenuBuffer( const char *filename ) {
	int len;
	fileHandle_t f;
	static char buf[MAX_MENUFILE];

	len = trap_FS_FOpenFile( filename, &f, FS_READ );
	if ( !f ) {
		trap_Print( va( S_COLOR_RED "menu file not found: %s, using default\n", filename ) );
		return defaultMenu;
	}
	if ( len >= MAX_MENUFILE ) {
		trap_Print( va( S_COLOR_RED "menu file too large: %s is %i, max allowed is %i", filename, len, MAX_MENUFILE ) );
		trap_FS_FCloseFile( f );
		return defaultMenu;
	}

	trap_FS_Read( buf, len, f );
	buf[len] = 0;
	trap_FS_FCloseFile( f );
	//COM_Compress(buf);
	return buf;
}

qboolean Asset_Parse( int handle, int imageTrack ) {
	pc_token_t token;
	const char *tempStr;

	if ( !trap_PC_ReadToken( handle, &token ) ) {
		return qfalse;
	}
	if ( Q_stricmp( token.string, "{" ) != 0 ) {
		return qfalse;
	}

	while ( 1 ) {
		memset( &token, 0, sizeof( pc_token_t ) );

		if ( !trap_PC_ReadToken( handle, &token ) ) {
			return qfalse;
		}

		if ( Q_stricmp( token.string, "}" ) == 0 ) {
			return qtrue;
		}

		// font
		if ( Q_stricmp( token.string, "font" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			trap_R_RegisterFont( tempStr, pointSize, &uiInfo.uiDC.Assets.textFont, imageTrack );
			uiInfo.uiDC.Assets.fontRegistered = qtrue;
			continue;
		}

		if ( Q_stricmp( token.string, "smallFont" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			trap_R_RegisterFont( tempStr, pointSize, &uiInfo.uiDC.Assets.smallFont, imageTrack );
			continue;
		}

		if ( Q_stricmp( token.string, "bigFont" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			trap_R_RegisterFont( tempStr, pointSize, &uiInfo.uiDC.Assets.bigFont, imageTrack );
			continue;
		}

		if ( Q_stricmp( token.string, "extraBigFont" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			trap_R_RegisterFont( tempStr, pointSize, &uiInfo.uiDC.Assets.extraBigFont, imageTrack );
			continue;
		}

		if ( Q_stricmp( token.string, "boldFont" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			trap_R_RegisterFont( tempStr, pointSize, &uiInfo.uiDC.Assets.boldFont, imageTrack );
			continue;
		}

		if ( Q_stricmp( token.string, "consoleFont" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			trap_R_RegisterFont( tempStr, pointSize, &uiInfo.uiDC.Assets.consoleFont, imageTrack );
			continue;
		}


		// gradientbar
		if ( Q_stricmp( token.string, "gradientbar" ) == 0 ) {
			if ( !PC_String_Parse( handle, &tempStr ) ) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.gradientBar = trap_R_RegisterShaderNoMip( tempStr, imageTrack );
			continue;
		}

		// enterMenuSound
		if ( Q_stricmp( token.string, "menuEnterSound" ) == 0 ) {
			if ( !PC_String_Parse( handle, &tempStr ) ) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.menuEnterSound = trap_Com_SoundAliasString( tempStr );
			continue;
		}

		// exitMenuSound
		if ( Q_stricmp( token.string, "menuExitSound" ) == 0 ) {
			if ( !PC_String_Parse( handle, &tempStr ) ) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.menuExitSound = trap_Com_SoundAliasString( tempStr );
			continue;
		}

		// itemFocusSound
		if ( Q_stricmp( token.string, "itemFocusSound" ) == 0 ) {
			if ( !PC_String_Parse( handle, &tempStr ) ) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.itemFocusSound = trap_Com_SoundAliasString( tempStr );
			continue;
		}

		// menuBuzzSound
		if ( Q_stricmp( token.string, "menuBuzzSound" ) == 0 ) {
			if ( !PC_String_Parse( handle, &tempStr ) ) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.menuBuzzSound = trap_Com_SoundAliasString( tempStr );
			continue;
		}

		if ( Q_stricmp( token.string, "cursor" ) == 0 ) {
			if ( !PC_String_Parse( handle, &uiInfo.uiDC.Assets.cursorStr ) ) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.cursor = trap_R_RegisterShaderNoMip( uiInfo.uiDC.Assets.cursorStr, imageTrack );
			continue;
		}

		if ( Q_stricmp( token.string, "fadeClamp" ) == 0 ) {
			if ( !PC_Float_Parse( handle, &uiInfo.uiDC.Assets.fadeClamp ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "fadeCycle" ) == 0 ) {
			if ( !PC_Int_Parse( handle, &uiInfo.uiDC.Assets.fadeCycle ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "fadeAmount" ) == 0 ) {
			if ( !PC_Float_Parse( handle, &uiInfo.uiDC.Assets.fadeAmount ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "fadeInAmount" ) == 0 ) {
			if ( !PC_Float_Parse( handle, &uiInfo.uiDC.Assets.fadeInAmount ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "shadowX" ) == 0 ) {
			if ( !PC_Float_Parse( handle, &uiInfo.uiDC.Assets.shadowX ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "shadowY" ) == 0 ) {
			if ( !PC_Float_Parse( handle, &uiInfo.uiDC.Assets.shadowY ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "shadowColor" ) == 0 ) {
			if ( !PC_Color_Parse( handle, &uiInfo.uiDC.Assets.shadowColor ) ) {
				return qfalse;
			}
			uiInfo.uiDC.Assets.shadowFadeClamp = uiInfo.uiDC.Assets.shadowColor[3];
			continue;
		}
	}
	return qfalse;
}

void Font_Report( void ) {
	int i;
	Com_Printf( "Font Info\n" );
	Com_Printf( "=========\n" );
	for ( i = 32; i < 96; i++ ) {
		Com_Printf( "Glyph handle %i: %i\n", i, uiInfo.uiDC.Assets.textFont.glyphs[i].glyph );
	}
}

void UI_Report( void ) {
	String_Report();
	//Font_Report();
}

qboolean UI_ParseMenu( const char *menuFile, int imageTrack ) {
	int handle;
	pc_token_t token;

	Com_Printf( "Parsing menu file:%s\n", menuFile );

	handle = trap_PC_LoadSource( menuFile );
	if ( !handle ) {
		return qfalse;
	}

	while ( 1 ) {
		memset( &token, 0, sizeof( pc_token_t ) );
		if ( !trap_PC_ReadToken( handle, &token ) ) {
			break;
		}

		if ( token.string[0] == '}' ) {
			break;
		}

		if ( Q_stricmp( token.string, "assetGlobalDef" ) == 0 ) {
			if ( Asset_Parse( handle, imageTrack ) ) {
				continue;
			} else {
				break;
			}
		}

		if ( Q_stricmp( token.string, "menudef" ) == 0 ) {
			// start a new menu
			Menu_New( handle, imageTrack );
		}
	}
	trap_PC_FreeSource( handle );
	return qtrue;
}

/*
===============
Load_ScriptMenu

Loads ui/scriptmenus/<menuname>.menu, from the language subdirectory
first when cl_language is set.
===============
*/
qboolean Load_ScriptMenu( const char *menuname, int imageTrack ) {
	char menuFile[256];
	int cl_language;

	strcpy( menuFile, "ui/scriptmenus/" );
	strcat( menuFile, menuname );
	strcat( menuFile, ".menu" );

	cl_language = atoi( UI_Cvar_VariableString( "cl_language" ) );

	if ( cl_language ) {
		const char *s;
		const char *filename;
		char out[256];

		Com_StripFilename( menuFile, out );

		filename = Com_SkipPath( menuFile );

		s = va( "%s%s/", out, trap_GetLanguagename( cl_language ) );

		if ( UI_ParseMenu( va( "%s%s", s, filename ), imageTrack ) ) {
			return qtrue;
		}
	}

	if ( UI_ParseMenu( menuFile, imageTrack ) ) {
		return qtrue;
	}
	return qfalse;
}

qboolean Load_Menu( int handle, int imageTrack ) {
	pc_token_t token;

	if ( !trap_PC_ReadToken( handle, &token ) ) {
		return qfalse;
	}
	if ( token.string[0] != '{' ) {
		return qfalse;
	}

	while ( 1 ) {
		if ( !trap_PC_ReadToken( handle, &token ) ) {
			return qfalse;
		}

		if ( token.string[0] == 0 ) {
			return qfalse;
		}

		if ( token.string[0] == '}' ) {
			return qtrue;
		}

		UI_ParseMenu( token.string, imageTrack );
	}
}

void UI_LoadMenus( const char *menuFile, qboolean reset, int imageTrack ) {
	pc_token_t token;
	int handle;
	int start;

	start = trap_Milliseconds();

	handle = trap_PC_LoadSource( menuFile );
	if ( !handle ) {
		trap_Error( va( S_COLOR_YELLOW "menu file not found: %s, using default\n", menuFile ) );
		handle = trap_PC_LoadSource( "ui/demomenus.txt" );
		if ( !handle ) {
			trap_Error( va( S_COLOR_RED "default menu file not found: ui/menus.txt, unable to continue!\n", menuFile ) );
		}
	}

	ui_new.integer = 1;

	if ( reset ) {
		Menu_Reset();
	}

	while ( 1 ) {
		if ( !trap_PC_ReadToken( handle, &token ) ) {
			break;
		}
		if ( token.string[0] == 0 || token.string[0] == '}' ) {
			break;
		}

		if ( token.string[0] == '}' ) {
			break;
		}

		if ( Q_stricmp( token.string, "loadmenu" ) == 0 ) {
			if ( Load_Menu( handle, imageTrack ) ) {
				continue;
			} else {
				break;
			}
		}
	}

	Com_Printf( "UI menu load time = %d milli seconds\n", trap_Milliseconds() - start );

	trap_PC_FreeSource( handle );
}

void UI_Load( void ) {
	char lastName[1024];
	menuDef_t *menu = Menu_GetFocused();
	char *menuSet = UI_Cvar_VariableString( "ui_menuFiles" );
	if ( menu && menu->window.name ) {
		strcpy( lastName, menu->window.name );
	}
	if ( menuSet == NULL || menuSet[0] == '\0' ) {
		menuSet = "ui/menus.txt";
	}

	String_Init();

	UI_LoadMenus( menuSet, qtrue, 2 );
	Menus_CloseAll();
	Menus_OpenByName( lastName );
}

static const char *handicapValues[] = {"None","95","90","85","80","75","70","65","60","55","50","45","40","35","30","25","20","15","10","5",NULL};

static void UI_DrawHandicap( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	int i, h;

	h = Com_Clamp( 5, 100, trap_Cvar_VariableValue( "handicap" ) );
	i = 20 - h / 5;

	trap_R_Text_Paint( rect->x, rect->y, font, scale, color, handicapValues[i], 0, 0, textStyle );
}

static void UI_DrawSavegameName( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	Text_PaintCenter( rect->x, rect->y, font, scale, color, ui_savegameName.string, textStyle );
}

/*
==============
UI_SavegameIndexFromName

The display position of the named savegame, 0 when it is not in the list.
==============
*/
int UI_SavegameIndexFromName( const char *name ) {
	int i;

	if ( name && *name ) {
		for ( i = 0; i < uiInfo.savegameCount; i++ ) {
			if ( uiInfo.savegameList[uiInfo.savegameStatus[i]].savegameName && !Q_stricmp( name, uiInfo.savegameList[uiInfo.savegameStatus[i]].savegameName ) ) {
				return i;
			}
		}
	}

	return 0;
}

// the list index of the named savegame
int UI_SavegameIndexFromName2( const char *name ) {
	return uiInfo.savegameStatus[UI_SavegameIndexFromName( name )];
}

static void UI_DrawSaveGameShot( rectDef_t *rect, float scale, vec4_t color ) {
	int i;
	qhandle_t shot;

	trap_R_SetColor( color );

	if ( !strlen( ui_savegameName.string ) || ui_savegameName.string[0] == '0' ) {
		shot = trap_R_RegisterShaderNoMip( "unknownsave", 2 );
	} else {
		i = UI_SavegameIndexFromName2( ui_savegameName.string );
		if ( uiInfo.savegameList[i].sshotImage == -1 ) {
			if ( uiInfo.savegameList[i].imageName ) {
				uiInfo.savegameList[i].sshotImage = trap_R_RegisterShaderNoMip( uiInfo.savegameList[i].imageName, 2 );
			}
			if ( !uiInfo.savegameList[i].imageName || !uiInfo.savegameList[i].sshotImage ) {
				uiInfo.savegameList[i].sshotImage = trap_R_RegisterShaderNoMip( "unknownsave", 2 );
			}
		}
		shot = uiInfo.savegameList[i].sshotImage;
	}
	UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, shot );

	trap_R_SetColor( NULL );
}

static void UI_DrawPregameCinematic( rectDef_t *rect, float scale, vec4_t color ) {
	if ( uiInfo.previewMovie > -2 ) {
		uiInfo.previewMovie = trap_CIN_PlayCinematic( va( "%s.roq", "assault" ), 0, 0, 0, 0, ( CIN_system | CIN_loop | CIN_silent ) );
		if ( uiInfo.previewMovie >= 0 ) {
			trap_CIN_RunCinematic( uiInfo.previewMovie );
			trap_CIN_SetExtents( uiInfo.previewMovie, rect->x, rect->y, rect->w, rect->h );
			trap_CIN_DrawCinematic( uiInfo.previewMovie );
		} else {
			uiInfo.previewMovie = -2;
		}
	}
}

static void UI_DrawPreviewCinematic( rectDef_t *rect, float scale, vec4_t color ) {
	if ( uiInfo.previewMovie > -2 ) {
		uiInfo.previewMovie = trap_CIN_PlayCinematic( va( "%s.roq", uiInfo.movieList[uiInfo.movieIndex] ), 0, 0, 0, 0, ( CIN_loop | CIN_silent ) );
		if ( uiInfo.previewMovie >= 0 ) {
			trap_CIN_RunCinematic( uiInfo.previewMovie );
			trap_CIN_SetExtents( uiInfo.previewMovie, rect->x, rect->y, rect->w, rect->h );
			trap_CIN_DrawCinematic( uiInfo.previewMovie );
		} else {
			uiInfo.previewMovie = -2;
		}
	}
}

static void UI_DrawSkill( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	int i;

	i = trap_Cvar_VariableValue( "g_spSkill" );
	if ( i < 1 || i > numSkillLevels ) {
		i = 1;
	}
	trap_R_Text_Paint( rect->x, rect->y, font, scale, color, skillLevels[i - 1], 0, 0, textStyle );
}

static void UI_DrawEffects( rectDef_t *rect, float scale, vec4_t color ) {
	UI_DrawHandlePic( rect->x, rect->y - 14, 128, 8, uiInfo.uiDC.Assets.fxBasePic );
	UI_DrawHandlePic( rect->x + uiInfo.effectsColor * 16 + 8, rect->y - 16, 16, 12, uiInfo.uiDC.Assets.fxPic[uiInfo.effectsColor] );
}

static void UI_DrawMapLevelshot( rectDef_t *rect ) {
	char levelname[64];
	qhandle_t levelshot;

	DC->getCVarString( "mapname", levelname, sizeof( levelname ) );
	if ( levelname[0] ) {
		levelshot = trap_R_RegisterShaderNoMip( va( "levelshots/%s.tga", levelname ), 2 );
		if ( levelshot ) {
			UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, levelshot );
		}
	}
}

/*
==============
UI_FilledBar

A box filled to frac of its length, same as CG_FilledBar.
==============
*/
void UI_FilledBar( float x, float y, float w, float h, float *startColor, float *endColor, const float *bgColor, float frac, int flags ) {
	vec4_t backgroundcolor = {1, 1, 1, 0.25f}, colorAtPos;  // colorAtPos is the lerped color if necessary
	int indent = BAR_BORDERSIZE;

	if ( ( flags & BAR_BG ) && bgColor ) { // BAR_BG set, and color specified, use specified bg color
		Vector4Copy( bgColor, backgroundcolor );
	}

	// hud alpha
	if ( !( flags & BAR_NOHUDALPHA ) ) {
		startColor[3] *= ui_hudAlpha.value;
		if ( endColor ) {
			endColor[3] *= ui_hudAlpha.value;
		}
		backgroundcolor[3] *= ui_hudAlpha.value;
	}

	if ( flags & BAR_LERP_COLOR ) {
		Vector4Average( startColor, endColor, frac, colorAtPos );
	}

	// background
	if ( flags & BAR_BG ) {
		// draw background at full size and shrink the remaining box to fit inside with a border
		UI_FillRect( x, y, w, h, backgroundcolor );

		if ( flags & BAR_BGSPACING_X0Y0 ) {          // fill the whole box (no border)
		} else if ( flags & BAR_BGSPACING_X0Y5 ) {
			indent *= 3;
			y += indent;
			h -= ( 2 * indent );
		} else {                                // default spacing of 2 units on each side
			x += indent;
			y += indent;
			w -= ( 2 * indent );
			h -= ( 2 * indent );
		}
	}

	// adjust for horiz/vertical and draw the fractional box
	if ( flags & BAR_VERT ) {
		if ( flags & BAR_LEFT ) {
			y += ( h * ( 1 - frac ) );
		} else if ( flags & BAR_CENTER ) {
			y += ( h * ( 1 - frac ) / 2 );
		}

		if ( flags & BAR_LERP_COLOR ) {
			UI_FillRect( x, y, w, h * frac, colorAtPos );
		} else {
			UI_FillRect( x, y, w, h * frac, startColor );
		}
	} else {
		if ( flags & BAR_LEFT ) {
			x += ( w * ( 1 - frac ) );
		} else if ( flags & BAR_CENTER ) {
			x += ( w * ( 1 - frac ) / 2 );
		}

		if ( flags & BAR_LERP_COLOR ) {
			UI_FillRect( x, y, w * frac, h, colorAtPos );
		} else {
			UI_FillRect( x, y, w * frac, h, startColor );
		}
	}
}

/*
==============
UI_DrawLoadStatus

The level load progress: hunk use against com_expectedhunkusage.
==============
*/
static void UI_DrawLoadStatus( rectDef_t *rect, vec4_t color, int align ) {
	int expectedHunk;
	float percentDone = 0.0f;
	char hunkBuf[64];
	int flags = 0;

	if ( align != HUD_HORIZONTAL ) {
		flags |= BAR_VERT;
	}

	flags |= BAR_BG;

	trap_Cvar_VariableStringBuffer( "com_expectedhunkusage", hunkBuf, sizeof( hunkBuf ) );
	expectedHunk = atoi( hunkBuf );

	if ( expectedHunk > 0 ) {
		percentDone = (float)trap_hunkUsed() / (float)expectedHunk;
		if ( percentDone > 1.0f ) {
			percentDone = 1.0f;
		}
	} else {
		percentDone = 0.0f;
	}

	UI_FilledBar( rect->x, rect->y, rect->w, rect->h, color, NULL, NULL, percentDone, flags );
}

static void UI_DrawMapPreview( rectDef_t *rect, float scale, vec4_t color, qboolean net ) {
	int map = ( net ) ? ui_currentNetMap.integer : ui_currentMap.integer;
	if ( map < 0 || map > uiInfo.mapCount ) {
		if ( net ) {
			ui_currentNetMap.integer = 0;
			trap_Cvar_Set( "ui_currentNetMap", "0" );
		} else {
			ui_currentMap.integer = 0;
			trap_Cvar_Set( "ui_currentMap", "0" );
		}
		map = 0;
	}

	if ( uiInfo.mapList[map].levelShot == -1 ) {
		uiInfo.mapList[map].levelShot = trap_R_RegisterShaderNoMip( uiInfo.mapList[map].imageName, 2 );
	}

	if ( uiInfo.mapList[map].levelShot > 0 ) {
		UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.mapList[map].levelShot );
	} else {
		UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, trap_R_RegisterShaderNoMip( "menu/art/unknownmap", 2 ) );
	}
}

static void UI_DrawMapCinematic( rectDef_t *rect, float scale, vec4_t color, qboolean net ) {
	int map = ( net ) ? ui_currentNetMap.integer : ui_currentMap.integer;
	if ( map < 0 || map > uiInfo.mapCount ) {
		if ( net ) {
			ui_currentNetMap.integer = 0;
			trap_Cvar_Set( "ui_currentNetMap", "0" );
		} else {
			ui_currentMap.integer = 0;
			trap_Cvar_Set( "ui_currentMap", "0" );
		}
		map = 0;
	}

	if ( uiInfo.mapList[map].cinematic >= -1 ) {
		if ( uiInfo.mapList[map].cinematic == -1 ) {
			uiInfo.mapList[map].cinematic = trap_CIN_PlayCinematic( va( "%s.roq", uiInfo.mapList[map].mapLoadName ), 0, 0, 0, 0, ( CIN_loop | CIN_silent ) );
		}
		if ( uiInfo.mapList[map].cinematic >= 0 ) {
			trap_CIN_RunCinematic( uiInfo.mapList[map].cinematic );
			trap_CIN_SetExtents( uiInfo.mapList[map].cinematic, rect->x, rect->y, rect->w, rect->h );
			trap_CIN_DrawCinematic( uiInfo.mapList[map].cinematic );
		} else {
			uiInfo.mapList[map].cinematic = -2;
		}
	} else {
		UI_DrawMapPreview( rect, scale, color, net );
	}
}

static int UI_OwnerDrawWidth( int ownerDraw, int font, float scale ) {
	int i, h;
	const char *s = NULL;

	switch ( ownerDraw ) {
	case UI_HANDICAP:
		h = Com_Clamp( 5, 100, trap_Cvar_VariableValue( "handicap" ) );
		i = 20 - h / 5;
		s = handicapValues[i];
		break;
	case UI_SAVEGAMENAME:
		s = ui_savegameName.string;
		break;
	case UI_SAVEGAMEINFO:
		s = uiInfo.savegameList[UI_SavegameIndexFromName2( ui_savegameName.string )].savegameInfoText;
		break;
	case UI_SKILL:
		i = trap_Cvar_VariableValue( "g_spSkill" );
		if ( i < 1 || i > numSkillLevels ) {
			i = 1;
		}
		s = skillLevels[i - 1];
		break;
	case UI_KEYBINDSTATUS:
		if ( Display_KeyBindPending() ) {
			s = UI_SafeTranslateString( "EXE_KEYWAIT" );
		} else {
			s = UI_SafeTranslateString( "EXE_KEYCHANGE" );
		}
		break;
	default:
		break;
	}

	if ( s ) {
		return trap_R_Text_Width( s, font, scale, 0 );
	}
	return 0;
}

static void UI_DrawKeyBindStatus( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	//int ofs = 0; // TTimo: unused
	if ( Display_KeyBindPending() ) {
		trap_R_Text_Paint( rect->x, rect->y, font, scale, color, UI_SafeTranslateString( "EXE_KEYWAIT" ), 0, 0, textStyle );
	} else {
		trap_R_Text_Paint( rect->x, rect->y, font, scale, color, UI_SafeTranslateString( "EXE_KEYCHANGE" ), 0, 0, textStyle );
	}
}

static void UI_DrawGLInfo( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	char *eptr;
	char buff[4096];
	const char *lines[256];
	float y, bottom;
	int numLines, i;

	trap_R_Text_Paint( rect->x + 2, rect->y, font, scale, color, va( "VENDOR: %s", uiInfo.uiDC.glconfig.vendor_string ), 0, 80, textStyle );
	trap_R_Text_Paint( rect->x + 2, rect->y + 15, font, scale, color, va( "VERSION: %s: %s", uiInfo.uiDC.glconfig.version_string, uiInfo.uiDC.glconfig.renderer_string ), 0, 80, textStyle );
	trap_R_Text_Paint( rect->x + 2, rect->y + 30, font, scale, color, va( "PIXELFORMAT: color(%d-bits) Z(%d-bits) stencil(%d-bits)", uiInfo.uiDC.glconfig.colorBits, uiInfo.uiDC.glconfig.depthBits, uiInfo.uiDC.glconfig.stencilBits ), 0, 80, textStyle );

	// build null terminated extension strings
	Q_strncpyz( buff, uiInfo.uiDC.glconfig.extensions_string, 4096 );
	eptr = buff;
	y = rect->y + 45;
	bottom = rect->h + rect->y;
	numLines = 0;
	while ( y < bottom && *eptr && numLines < 256 ) {
		while ( *eptr && *eptr == ' ' )
			*eptr++ = '\0';

		// track start of valid string
		if ( *eptr && *eptr != ' ' ) {
			lines[numLines++] = eptr;
		}

		while ( *eptr && *eptr != ' ' )
			eptr++;
	}

	i = 0;
	while ( i < numLines ) {
		trap_R_Text_Paint( rect->x + 2, y, font, scale, color, lines[i++], 0, 36, textStyle );
		if ( i < numLines ) {
			trap_R_Text_Paint( rect->x + rect->w / 3, y, font, scale, color, lines[i++], 0, 36, textStyle );
			if ( i < numLines ) {
				trap_R_Text_Paint( rect->x + (float)( ( rect->w / 3 ) * 2 ), y, font, scale, color, lines[i++], 0, 36, textStyle );
			}
		}
		y += 10;
		if ( y > rect->y + rect->h - 11 ) {
			break;
		}
	}
}

// FIXME: table drive
//
static void UI_OwnerDraw( float x, float y, float w, float h, float text_x, float text_y, int ownerDraw, int ownerDrawFlags, int align, float special, int font, float scale, vec4_t color, qhandle_t shader, int textStyle ) {
	rectDef_t rect;

	rect.x = x + text_x;
	rect.y = y + text_y;
	rect.w = w;
	rect.h = h;

	switch ( ownerDraw ) {
	case UI_HANDICAP:
		UI_DrawHandicap( &rect, font, scale, color, textStyle );
		break;
	case UI_EFFECTS:
		UI_DrawEffects( &rect, scale, color );
		break;
	case UI_SAVEGAME_SHOT:
		UI_DrawSaveGameShot( &rect, scale, color );
		break;
	case UI_STARTMAPCINEMATIC:
		UI_DrawPregameCinematic( &rect, scale, color );
		break;
	case UI_PREVIEWCINEMATIC:
		UI_DrawPreviewCinematic( &rect, scale, color );
		break;
	case UI_MAPPREVIEW:
		UI_DrawMapPreview( &rect, scale, color, qtrue );
		break;
	case UI_SAVEGAMENAME:
		UI_DrawSavegameName( &rect, font, scale, color, textStyle );
		break;
	case UI_LEVELSHOT:
		UI_DrawMapLevelshot( &rect );
		break;
	case UI_LOADSTATUSBAR:
		UI_DrawLoadStatus( &rect, color, align );
		break;
	case UI_MAPCINEMATIC:
		UI_DrawMapCinematic( &rect, scale, color, qfalse );
		break;
	case UI_SKILL:
		UI_DrawSkill( &rect, font, scale, color, textStyle );
		break;
	case UI_GLINFO:
		UI_DrawGLInfo( &rect, font, scale, color, textStyle );
		break;
	case UI_KEYBINDSTATUS:
		UI_DrawKeyBindStatus( &rect, font, scale, color, textStyle );
		break;
	default:
		break;
	}
}

static qboolean UI_OwnerDrawVisible( int flags ) {
	qboolean vis = qtrue;

	while ( flags ) {
		if ( flags & UI_SHOW_LEADER ) {
			// these need to show when this client can give orders to a player or a group
			if ( !uiInfo.teamLeader ) {
				vis = qfalse;
			} else {
				// if showing yourself
				if ( ui_selectedPlayer.integer < uiInfo.myTeamCount && uiInfo.teamClientNums[ui_selectedPlayer.integer] == uiInfo.playerNumber ) {
					vis = qfalse;
				}
			}
			flags &= ~UI_SHOW_LEADER;
		}
		if ( flags & UI_SHOW_NOTLEADER ) {
			// these need to show when this client is assigning their own status or they are NOT the leader
			if ( uiInfo.teamLeader ) {
				// if not showing yourself
				if ( !( ui_selectedPlayer.integer < uiInfo.myTeamCount && uiInfo.teamClientNums[ui_selectedPlayer.integer] == uiInfo.playerNumber ) ) {
					vis = qfalse;
				}
			}
			flags &= ~UI_SHOW_NOTLEADER;
		}
		if ( flags & UI_SHOW_NEWHIGHSCORE ) {
			if ( uiInfo.newHighScoreTime < uiInfo.uiDC.realTime ) {
				vis = qfalse;
			} else {
				if ( uiInfo.soundHighScore ) {
					if ( trap_Cvar_VariableValue( "sv_killserver" ) == 0 ) {
						// wait on server to go down before playing sound
						trap_MSS_PlayLocalSoundAlias( (const char *)uiInfo.newHighScoreSound );
						uiInfo.soundHighScore = qfalse;
					}
				}
			}
			flags &= ~UI_SHOW_NEWHIGHSCORE;
		}
		if ( flags & UI_SHOW_NEWBESTTIME ) {
			if ( uiInfo.newBestTime < uiInfo.uiDC.realTime ) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_NEWBESTTIME;
		}
		if ( flags & UI_SHOW_DEMOAVAILABLE ) {
			if ( !uiInfo.demoAvailable ) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_DEMOAVAILABLE;
		} else {
			flags = 0;
		}
	}
	return vis;
}

static qboolean UI_Handicap_HandleKey( int flags, float *special, int key ) {
	if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_ENTER || key == K_KP_ENTER ) {
		int h;
		h = Com_Clamp( 5, 100, trap_Cvar_VariableValue( "handicap" ) );
		if ( key == K_MOUSE2 ) {
			h -= 5;
		} else {
			h += 5;
		}
		if ( h > 100 ) {
			h = 5;
		} else if ( h < 0 ) {
			h = 100;
		}
		trap_Cvar_Set( "handicap", va( "%i", h ) );
		return qtrue;
	}
	return qfalse;
}

static qboolean UI_Effects_HandleKey( int flags, float *special, int key ) {
	if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_ENTER || key == K_KP_ENTER ) {
		if ( key == K_MOUSE2 ) {
			uiInfo.effectsColor--;
		} else {
			uiInfo.effectsColor++;
		}

		if ( uiInfo.effectsColor > 6 ) {
			uiInfo.effectsColor = 0;
		} else if ( uiInfo.effectsColor < 0 ) {
			uiInfo.effectsColor = 6;
		}

		trap_Cvar_SetValue( "color", uitogamecode[uiInfo.effectsColor] );
		return qtrue;
	}
	return qfalse;
}

static qboolean UI_SavegameName_HandleKey( int flags, float *special, int key ) {
	return qfalse;
}

static qboolean UI_Skill_HandleKey( int flags, float *special, int key ) {
	if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_ENTER || key == K_KP_ENTER ) {
		int i = trap_Cvar_VariableValue( "g_spSkill" );

		if ( key == K_MOUSE2 ) {
			i--;
		} else {
			i++;
		}

		if ( i < 1 ) {
			i = numSkillLevels;
		} else if ( i > numSkillLevels ) {
			i = 1;
		}

		trap_Cvar_Set( "g_spSkill", va( "%i", i ) );
		return qtrue;
	}
	return qfalse;
}

static qboolean UI_OwnerDrawHandleKey( int ownerDraw, int flags, float *special, int key ) {
	switch ( ownerDraw ) {
	case UI_HANDICAP:
		return UI_Handicap_HandleKey( flags, special, key );
		break;
	case UI_EFFECTS:
		return UI_Effects_HandleKey( flags, special, key );
		break;
	case UI_SKILL:
		return UI_Skill_HandleKey( flags, special, key );
		break;
	case UI_SAVEGAMENAME:
	case UI_SAVEGAMEINFO:
		return UI_SavegameName_HandleKey( flags, special, key );
		break;
	default:
		break;
	}

	return qfalse;
}


static float UI_GetValue( int ownerDraw, int type ) {
	return 0;
}

/*
==============
UI_SavegamesQsortCompare
==============
*/
static int QDECL UI_SavegamesQsortCompare( const void *arg1, const void *arg2 ) {
	int *ea, *eb, res;
	savegameInfo *sg, *sg2;

	ea = (int *)arg1;
	eb = (int *)arg2;

	if ( *ea == *eb ) {
		return 0;
	}

	sg = &uiInfo.savegameList[*eb];
	sg2 = &uiInfo.savegameList[*ea];

	if ( uiInfo.savegameSortKey == SORT_SAVENAME ) {
		const char *name = sg->savegameName;
		const char *name2 = sg2->savegameName;

		if ( name && name2 ) {
			res = Q_stricmp( name, name2 );
		} else {
			res = -1;
		}
	} else if ( uiInfo.savegameSortKey == SORT_SAVETIME ) {
		if ( sg->tm.tm_year < sg2->tm.tm_year ) {
			res = -1;
		} else if ( sg->tm.tm_year > sg2->tm.tm_year ) {
			res = 1;
		} else if ( sg->tm.tm_yday < sg2->tm.tm_yday ) {
			res = -1;
		} else if ( sg->tm.tm_yday > sg2->tm.tm_yday ) {
			res = 1;
		} else if ( sg->tm.tm_hour < sg2->tm.tm_hour ) {
			res = -1;
		} else if ( sg->tm.tm_hour > sg2->tm.tm_hour ) {
			res = 1;
		} else if ( sg->tm.tm_min < sg2->tm.tm_min ) {
			res = -1;
		} else if ( sg->tm.tm_min > sg2->tm.tm_min ) {
			res = 1;
		} else if ( sg->tm.tm_sec < sg2->tm.tm_sec ) {
			res = -1;
		} else {
			res = sg->tm.tm_sec > sg2->tm.tm_sec;
		}
	} else {
		res = 0;
	}

	if ( !uiInfo.savegameSortDir ) {
		return -res;
	}
	return res;
}

/*
==============
UI_SavegameSort
==============
*/
void UI_SavegameSort( int column, qboolean force ) {
	int i;

	if ( !force ) {
		if ( uiInfo.savegameSortKey == column ) {
			return;
		}
	}

	uiInfo.savegameSortKey = column;

	if ( uiInfo.savegameCount ) {
		qsort( &uiInfo.savegameStatus[0], uiInfo.savegameCount, sizeof( int ), UI_SavegamesQsortCompare );

		// keep the selection
		i = UI_SavegameIndexFromName( ui_savegameName.string );
		UI_FeederSelection( FEEDER_SAVEGAMES, i );
		Menu_SetFeederSelection( NULL, FEEDER_SAVEGAMES, i, NULL );
	} else {
		trap_Cvar_Set( "ui_savegame", "" );
		trap_Cvar_Set( "ui_savegameName", "" );
		trap_Cvar_Set( "ui_savegameInfo", "EXE_NOSAVEGAMES" );
	}
}

/*
===============
UI_LoadMods
===============
*/
static void UI_LoadMods( void ) {
	int numdirs;
	char dirlist[2048];
	char    *dirptr;
	char  *descptr;
	int i;
	int dirlen;

	uiInfo.modCount = 0;
	numdirs = trap_FS_GetFileList( "$modlist", "", dirlist, sizeof( dirlist ) );
	dirptr  = dirlist;
	for ( i = 0; i < numdirs; i++ ) {
		dirlen = strlen( dirptr ) + 1;
		descptr = dirptr + dirlen;
		uiInfo.modList[uiInfo.modCount].modName = String_Alloc( dirptr );
		uiInfo.modList[uiInfo.modCount].modDescr = String_Alloc( descptr );
		dirptr += dirlen + strlen( descptr ) + 1;
		uiInfo.modCount++;
		if ( uiInfo.modCount >= MAX_MODS ) {
			break;
		}
	}
}

/*
==============
UI_DelSavegame
==============
*/
static void UI_DelSavegame( void ) {
	int i;
	qboolean ret;

	if ( !ui_savegameName.string[0] ) {
		return;
	}

	i = UI_SavegameIndexFromName2( ui_savegameName.string );

	ret = trap_FS_Delete( va( "save/%s.svg", uiInfo.savegameList[i].savegameFile ) );
	trap_FS_Delete( va( "save/%s.jpg", uiInfo.savegameList[i].savegameFile ) );

	if ( ret ) {
		Com_Printf( "Deleted savegame: %s.svg\n", uiInfo.savegameList[i].savegameName );
	} else {
		Com_Printf( "Unable to delete savegame: %s.svg\n", uiInfo.savegameList[i].savegameName );
	}

	UI_SavegameSort( uiInfo.savegameSortKey, qtrue );
}

/*
==============
UI_ParseSavegame

Reads the description and time stamp of save/<file>.svg.
==============
*/
static void UI_ParseSavegame( int index ) {
	fileHandle_t f;
	int len;
	int ver;
	int levelTime;
	int playTime;
	vec3_t origin;
	char screenShot[64];
	char mapname[256];
	char campaign[256];
	char gameName[256];
	static char buf[257];
	qtime_t *tm;

	uiInfo.savegameList[index].valid = qfalse;
	uiInfo.savegameList[index].imageName = String_Alloc( "" );
	uiInfo.savegameList[index].sshotImage = -1;

	trap_FS_FOpenFile( va( "save/%s.svg", uiInfo.savegameList[index].savegameFile ), &f, FS_READ );
	if ( !f ) {
		return;
	}

	// read the version
	trap_FS_Read( &ver, sizeof( ver ), f );
	if ( ver != SAVE_VERSION ) {
		trap_FS_FCloseFile( f );
		uiInfo.savegameList[index].savegameInfoText = "";
		uiInfo.savegameList[index].date = "temp_date";
		memset( &uiInfo.savegameList[index].tm, 0, sizeof( qtime_t ) );
		uiInfo.savegameList[index].time = String_Alloc( va( "(old save ver: %d)", ver ) );
		return;
	}

	// read the mapname
	len = 0;
	trap_FS_Read( &len, 1, f );
	trap_FS_Read( mapname, len, f );
	mapname[len] = '\0';
	uiInfo.savegameList[index].mapName = String_Alloc( mapname );

	if ( abs( ver ) >= 262 ) {
		trap_FS_Read( &len, 1, f );
		trap_FS_Read( gameName, len, f );
	}

	trap_FS_Read( &levelTime, sizeof( levelTime ), f );
	trap_FS_Read( origin, sizeof( origin ), f );
	trap_FS_Read( &playTime, sizeof( playTime ), f );

	len = 0;
	trap_FS_Read( &len, 1, f );
	trap_FS_Read( campaign, len, f );
	campaign[len] = '\0';

	// the screenshot
	len = 0;
	trap_FS_Read( &len, 1, f );
	trap_FS_Read( screenShot, len, f );
	screenShot[len] = '\0';
	uiInfo.savegameList[index].imageName = String_Alloc( screenShot );

	trap_FS_Read( &len, sizeof( len ), f );

	// the description
	len = 0;
	trap_FS_Read( &len, 1, f );
	if ( len <= 0 || len > sizeof( buf ) - 1 ) {
		trap_FS_FCloseFile( f );
		uiInfo.savegameList[index].savegameInfoText = "";
		uiInfo.savegameList[index].date = "temp_date";
		memset( &uiInfo.savegameList[index].tm, 0, sizeof( qtime_t ) );
		uiInfo.savegameList[index].time = "(corrupted)";
	} else {
		trap_FS_Read( buf, len, f );
		buf[len] = '\0';
		uiInfo.savegameList[index].savegameInfoText = String_Alloc( buf );

		// the time stamp
		tm = &uiInfo.savegameList[index].tm;
		trap_FS_Read( &tm->tm_sec, sizeof( tm->tm_sec ), f );
		trap_FS_Read( &tm->tm_min, sizeof( tm->tm_min ), f );
		trap_FS_Read( &tm->tm_hour, sizeof( tm->tm_hour ), f );
		trap_FS_Read( &tm->tm_mday, sizeof( tm->tm_mday ), f );
		trap_FS_Read( &tm->tm_mon, sizeof( tm->tm_mon ), f );
		trap_FS_Read( &tm->tm_year, sizeof( tm->tm_year ), f );
		trap_FS_Read( &tm->tm_wday, sizeof( tm->tm_wday ), f );
		trap_FS_Read( &tm->tm_yday, sizeof( tm->tm_yday ), f );
		trap_FS_Read( &tm->tm_isdst, sizeof( tm->tm_isdst ), f );

		if ( !( tm->tm_sec >= 0 && tm->tm_sec < 60
			 && tm->tm_min >= 0 && tm->tm_min < 60
			 && tm->tm_hour >= 0 && tm->tm_hour < 24
			 && tm->tm_mday >= 1 && tm->tm_mday <= 31
			 && tm->tm_mon >= 0 && tm->tm_mon < 12
			 && tm->tm_year >= 0
			 && tm->tm_wday >= 0 && tm->tm_wday < 7
			 && tm->tm_yday >= 0 && tm->tm_yday < 366
			 && tm->tm_isdst >= 0 && tm->tm_isdst <= 1 ) ) {
			Com_Printf( "Parsing savegame: corrupt timestamp in 'save/%s.svg'\n", uiInfo.savegameList[index].savegameFile );
			uiInfo.savegameList[index].time = "(corrupted)";
		} else {
			uiInfo.savegameList[index].time = String_Alloc( va( "%s %i, %i   %02i:%02i",
															   UI_SafeTranslateString( MonthAbbrev[tm->tm_mon] ),
															   tm->tm_mday, 1900 + tm->tm_year, tm->tm_hour, tm->tm_min ) );
		}

		trap_FS_FCloseFile( f );
		uiInfo.savegameList[index].valid = qtrue;
	}
}

/*
==============
UI_AddSaveGamesToList

Appends a file list of savegames; dir is the save/ subdirectory they are in.
==============
*/
static void UI_AddSaveGamesToList( int count, char *sglist, const char *dir ) {
	int i, len;
	char *sgname;
	char *ext;

	if ( uiInfo.savegameCount + count > MAX_SAVEGAMES ) {
		count = MAX_SAVEGAMES - uiInfo.savegameCount;
	}

	if ( count <= 0 ) {
		return;
	}

	sgname = sglist;
	for ( i = uiInfo.savegameCount; i < uiInfo.savegameCount + count; i++ ) {
		len = strlen( sgname );
		ext = sgname + len - 4;
		if ( ext && !Q_stricmp( ext, ".svg" ) ) {
			*ext = '\0';
		}
		if ( dir ) {
			uiInfo.savegameList[i].savegameFile = String_Alloc( va( "%s/%s", dir, sgname ) );
		} else {
			uiInfo.savegameList[i].savegameFile = String_Alloc( sgname );
		}
		uiInfo.savegameList[i].savegameName = String_Alloc( sgname );
		uiInfo.savegameStatus[i] = i;
		UI_ParseSavegame( i );
		sgname += len + 1;
	}

	uiInfo.savegameCount += count;
}

/*
==============
UI_LoadSavegames

The savegames of save/<dir> and then save/, or of save/ alone.
==============
*/
static void UI_LoadSavegames( char *dir ) {
	char sglist[4096];
	int count;

	uiInfo.savegameCount = 0;

	if ( dir ) {
		count = trap_FS_GetFileList( va( "save/%s", dir ), "svg", sglist, 4096 );
	} else {
		count = trap_FS_GetFileList( "save", "svg", sglist, 4096 );
	}
	UI_AddSaveGamesToList( count, sglist, dir );

	if ( dir ) {
		count = trap_FS_GetFileList( "save", "svg", sglist, 4096 );
		UI_AddSaveGamesToList( count, sglist, NULL );
	}

	if ( uiInfo.savegameCount ) {
		uiInfo.savegameSortDir = qtrue;
		UI_SavegameSort( SORT_SAVETIME, qtrue );
	} else {
		trap_Cvar_Set( "ui_savegame", "" );
		trap_Cvar_Set( "ui_savegameName", "" );
		trap_Cvar_Set( "ui_savegameInfo", "EXE_NOSAVEGAMES" );
	}
}

/*
===============
UI_LoadMovies
===============
*/
static void UI_LoadMovies( void ) {
	char movielist[4096];
	char    *moviename;
	int i, len;

	uiInfo.movieCount = trap_FS_GetFileList( "video", "roq", movielist, 4096 );

	if ( uiInfo.movieCount ) {
		if ( uiInfo.movieCount > MAX_MOVIES ) {
			uiInfo.movieCount = MAX_MOVIES;
		}
		moviename = movielist;
		for ( i = 0; i < uiInfo.movieCount; i++ ) {
			len = strlen( moviename );
			if ( !Q_stricmp( moviename +  len - 4, ".roq" ) ) {
				moviename[len - 4] = '\0';
			}
			Q_strupr( moviename );
			uiInfo.movieList[i] = String_Alloc( moviename );
			moviename += len + 1;
		}
	}
}

static void UI_Update( const char *name ) {
	int val = trap_Cvar_VariableValue( name );

	if ( Q_stricmp( name, "ui_SetName" ) == 0 ) {
		trap_Cvar_Set( "name", UI_Cvar_VariableString( "ui_Name" ) );
	} else if ( Q_stricmp( name, "ui_GetName" ) == 0 ) {
		trap_Cvar_Set( "ui_Name", UI_Cvar_VariableString( "name" ) );
	} else if ( Q_stricmp( name, "r_colorbits" ) == 0 ) {
		switch ( val ) {
		case 0:
			trap_Cvar_SetValue( "r_depthbits", 0 );
			trap_Cvar_SetValue( "r_stencilbits", 0 );
			break;
		case 16:
			trap_Cvar_SetValue( "r_depthbits", 16 );
			trap_Cvar_SetValue( "r_stencilbits", 0 );
			break;
		case 32:
			trap_Cvar_SetValue( "r_depthbits", 24 );
			break;
		}
	} else if ( Q_stricmp( name, "ui_mousePitch" ) == 0 ) {
		if ( val == 0 ) {
			trap_Cvar_SetValue( "m_pitch", 0.022f );
		} else {
			trap_Cvar_SetValue( "m_pitch", -0.022f );
		}
	} else if ( Q_stricmp( name, "ui_savegameListAutosave" ) == 0 ) {
		if ( val == 0 ) {
			UI_LoadSavegames( NULL );
		} else {
			UI_LoadSavegames( "autosave" );
		}
	}
}

/*
==============
UI_VerifyLanguage

Changes ui_language to a language that is present and sets
ui_languagechanged when it differs from cl_language.
==============
*/
void UI_VerifyLanguage( void ) {
	char cl_language[8];
	char ui_language[8];
	int verified;

	cl_language[0] = '\0';
	Q_strncpyz( cl_language, UI_Cvar_VariableString( "cl_language" ), sizeof( cl_language ) );
	ui_language[0] = '\0';
	Q_strncpyz( ui_language, UI_Cvar_VariableString( "ui_language" ), sizeof( ui_language ) );

	verified = trap_VerifyLanguageSelection( atoi( ui_language ) );
	if ( verified != atoi( ui_language ) ) {
		Q_strncpyz( ui_language, va( "%i", verified ), sizeof( ui_language ) );
		trap_Cvar_Set( "ui_language", ui_language );
	}

	if ( atoi( ui_language ) != atoi( cl_language ) ) {
		trap_Cvar_Set( "ui_languagechanged", "1" );
	} else {
		trap_Cvar_Set( "ui_languagechanged", "0" );
	}
}

static void UI_RunMenuScript( char **args ) {
	const char *name, *name2;
	char buff[1024];

	if ( String_Parse( args, &name ) ) {
		if ( Q_stricmp( name, "StartServer" ) == 0 ) {
			int i, clients;
			float skill;

			trap_Cvar_Set( "cg_thirdPerson", "0" );
			trap_Cmd_ExecuteText( EXEC_APPEND, va( "wait ; wait ; map %s\n", uiInfo.mapList[ui_currentNetMap.integer].mapLoadName ) );
			skill = trap_Cvar_VariableValue( "g_spSkill" );

			// set max clients based on spots
			clients = 0;
			for ( i = 0; i < PLAYERS_PER_TEAM; i++ ) {
				int bot = trap_Cvar_VariableValue( va( "ui_blueteam%i", i + 1 ) );
				if ( bot >= 0 ) {
					clients++;
				}
				bot = trap_Cvar_VariableValue( va( "ui_redteam%i", i + 1 ) );
				if ( bot >= 0 ) {
					clients++;
				}
			}
			if ( clients == 0 ) {
				clients = UI_MAX_CLIENTS;
			}
			trap_Cvar_Set( "sv_maxClients", va( "%d", clients ) );

			for ( i = 0; i < PLAYERS_PER_TEAM; i++ ) {
				int bot = trap_Cvar_VariableValue( va( "ui_blueteam%i", i + 1 ) );
				if ( bot > 1 ) {
					trap_Cmd_ExecuteText( EXEC_APPEND, buff );
				}
				bot = trap_Cvar_VariableValue( va( "ui_redteam%i", i + 1 ) );
				if ( bot > 1 ) {
					trap_Cmd_ExecuteText( EXEC_APPEND, buff );
				}
			}
		} else if ( Q_stricmp( name, "saveControls" ) == 0 ) {
			Controls_SetConfig( qtrue );
		} else if ( Q_stricmp( name, "loadControls" ) == 0 ) {
			Controls_GetConfig();
		} else if ( Q_stricmp( name, "clearError" ) == 0 ) {
			trap_Cvar_Set( "com_errorMessage", "" );
		} else if ( Q_stricmp( name, "LoadMovies" ) == 0 ) {
			UI_LoadMovies();
		} else if ( Q_stricmp( name, "LoadSaveGames" ) == 0 ) {
			UI_LoadSavegames( NULL );
		} else if ( Q_stricmp( name, "Loadgame" ) == 0 ) {
			int i = UI_SavegameIndexFromName2( ui_savegameName.string );
			if ( uiInfo.savegameList[i].valid ) {
				trap_Cvar_Set( "g_reloading", va( "%d", 32 ) );
				trap_Cmd_ExecuteText( EXEC_APPEND, va( "loadgame %s\n", uiInfo.savegameList[i].savegameFile ) );
				Menus_CloseAll();
			}
		} else if ( Q_stricmp( name, "Savegame" ) == 0 ) {
			char savename[32];
			int i;

			savename[0] = '\0';
			Q_strncpyz( savename, UI_Cvar_VariableString( "ui_savegame" ), sizeof( savename ) );

			if ( !strlen( savename ) ) {
				Menus_OpenByName( "save_name_popmenu" );
			} else {
				// ask before overwriting
				for ( i = 0; i < uiInfo.savegameCount; i++ ) {
					if ( !Q_stricmp( savename, uiInfo.savegameList[uiInfo.savegameStatus[i]].savegameName ) ) {
						Menus_OpenByName( "save_overwrite_popmenu" );
						break;
					}
				}
				if ( i == uiInfo.savegameCount ) {
					Menus_CloseAll();
					trap_Cmd_ExecuteText( EXEC_APPEND, va( "savegame %s\n", UI_Cvar_VariableString( "ui_savegame" ) ) );
				}
			}
		} else if ( Q_stricmp( name, "Savegame2" ) == 0 ) {
			if ( !strlen( name ) ) {
				Menus_OpenByName( "save_name_popmenu" );
			} else {
				Menus_CloseAll();
				trap_Cmd_ExecuteText( EXEC_APPEND, va( "savegame %s\n", UI_Cvar_VariableString( "ui_savegame" ) ) );
			}
		} else if ( Q_stricmp( name, "DelSavegame" ) == 0 ) {
			UI_DelSavegame();
		} else if ( Q_stricmp( name, "SavegameSort" ) == 0 ) {
			int sortColumn;
			if ( Int_Parse( args, &sortColumn ) ) {
				// if same column we're already sorting on then flip the direction
				if ( sortColumn == uiInfo.savegameSortKey ) {
					uiInfo.savegameSortDir = !uiInfo.savegameSortDir;
				}
				// make sure we sort again
				UI_SavegameSort( sortColumn, qtrue );
			}
		} else if ( Q_stricmp( name, "playerstart" ) == 0 ) {
			trap_Cvar_Set( "cl_paused", "0" );
			trap_Cmd_ExecuteText( EXEC_APPEND, "fade 0 0 0 0 3\n" );
			trap_Cvar_Set( "cg_norender", "0" );
			Menus_CloseAll();
		} else if ( Q_stricmp( name, "LoadMods" ) == 0 ) {
			UI_LoadMods();
		} else if ( Q_stricmp( name, "playMovie" ) == 0 ) {
			if ( uiInfo.previewMovie >= 0 ) {
				trap_CIN_StopCinematic( uiInfo.previewMovie );
			}
			trap_Cmd_ExecuteText( EXEC_APPEND, va( "cinematic %s.roq 2\n", uiInfo.movieList[uiInfo.movieIndex] ) );
		} else if ( Q_stricmp( name, "RunMod" ) == 0 ) {
			trap_Cvar_Set( "fs_game", uiInfo.modList[uiInfo.modIndex].modName );
			trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart;" );
		} else if ( Q_stricmp( name, "RunDemo" ) == 0 ) {
			trap_Cmd_ExecuteText( EXEC_APPEND, va( "demo %s\n", uiInfo.demoList[uiInfo.demoIndex] ) );
		} else if ( Q_stricmp( name, "COD" ) == 0 ) {
			trap_Cvar_Set( "fs_game", "" );
			trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart;" );
		} else if ( Q_stricmp( name, "Quit" ) == 0 ) {
			trap_Cmd_ExecuteText( EXEC_NOW, "quit" );
		} else if ( Q_stricmp( name, "Controls" ) == 0 ) {
			trap_Cvar_Set( "cl_paused", "1" );
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_OpenByName( "setup_menu2" );
		} else if ( Q_stricmp( name, "Leave" ) == 0 ) {
			trap_Cmd_ExecuteText( EXEC_APPEND, "disconnect\n" );
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_OpenByName( "main" );
		} else if ( Q_stricmp( name, "closeingame" ) == 0 ) {
			trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
			trap_Key_ClearStates();
			trap_Cvar_Set( "cl_paused", "0" );
			Menus_CloseAll();
		} else if ( Q_stricmp( name, "update" ) == 0 ) {
			if ( String_Parse( args, &name2 ) ) {
				UI_Update( name2 );
			}
		} else if ( Q_stricmp( name, "startSingleplayer" ) == 0 ) {
			trap_Cmd_ExecuteText( EXEC_APPEND, "startMultiplayer\n" );
		} else if ( Q_stricmp( name, "startMultiplayer" ) == 0 ) {
			trap_Cmd_ExecuteText( EXEC_APPEND, "startMultiplayer\n" );
		} else if ( Q_stricmp( name, "getLanguage" ) == 0 ) {
			char language[8];

			language[0] = '\0';
			Q_strncpyz( language, UI_Cvar_VariableString( "cl_language" ), sizeof( language ) );
			trap_Cvar_Set( "ui_language", language );
			UI_VerifyLanguage();
		} else if ( Q_stricmp( name, "verifyLanguage" ) == 0 ) {
			UI_VerifyLanguage();
		} else if ( Q_stricmp( name, "updateLanguage" ) == 0 ) {
			char language[8];

			language[0] = '\0';
			Q_strncpyz( language, UI_Cvar_VariableString( "ui_language" ), sizeof( language ) );
			trap_Cvar_Set( "cl_language", language );
			UI_VerifyLanguage();
			trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart\n" );
		} else {
			Com_Printf( "unknown UI script %s\n", name );
		}
	}
}

static int UI_FeederCount( float feederID ) {
	if ( feederID == FEEDER_CINEMATICS ) {
		return uiInfo.movieCount;
	} else if ( feederID == FEEDER_SAVEGAMES ) {
		return uiInfo.savegameCount;
	} else if ( feederID == FEEDER_MODS ) {
		return uiInfo.modCount;
	} else if ( feederID == FEEDER_DEMOS ) {
		return uiInfo.demoCount;
	} else if ( feederID == FEEDER_PICKSPAWN ) {
		return uiInfo.spawnCount;
	}
	return 0;
}

// NERVE - SMF
static void UI_FeederAddItem( float feederID, const char *name, int index ) {
}

//----(SA)	added (whoops, this got nuked in a check-in...)
static const char *UI_FileText( const char *fileName ) {
	int len;
	fileHandle_t f;
	static char buf[MAX_MENUDEFFILE];

//	return "flubber";

	len = trap_FS_FOpenFile( fileName, &f, FS_READ );
	if ( !f ) {
		return NULL;
	}

	trap_FS_Read( buf, len, f );
	buf[len] = 0;
	trap_FS_FCloseFile( f );
	return &buf[0];
}

static qboolean UI_FileExists( const char *fileName ) {
	int len;
	fileHandle_t f;

	len = trap_FS_FOpenFile( fileName, &f, FS_READ );
	if ( !f ) {
		return qfalse;
	}
	trap_FS_FCloseFile( f );
	return qtrue;
}

static const char *UI_FeederItemText( float feederID, int index, int column, qhandle_t *handle ) {
	static int lastIndex = -1;
	static int lastColumn = -1;
	static int lastTime = 0;

	*handle = -1;
	if ( feederID == FEEDER_MODS ) {
		if ( index >= 0 && index < uiInfo.modCount ) {
			if ( uiInfo.modList[index].modDescr && *uiInfo.modList[index].modDescr ) {
				return uiInfo.modList[index].modDescr;
			} else {
				return uiInfo.modList[index].modName;
			}
		}
	} else if ( feederID == FEEDER_CINEMATICS ) {
		if ( index >= 0 && index < uiInfo.movieCount ) {
			return uiInfo.movieList[index];
		}
	} else if ( feederID == FEEDER_SAVEGAMES ) {
		if ( index >= 0 && index < uiInfo.savegameCount ) {
			if ( lastColumn != column ) {
				lastColumn = column;
				lastTime = uiInfo.uiDC.realTime;
			}
			switch ( column ) {
			case 0:
				return uiInfo.savegameList[uiInfo.savegameStatus[index]].savegameName;
			case 1:
				return uiInfo.savegameList[uiInfo.savegameStatus[index]].time;
			}
		}
	} else if ( feederID == FEEDER_DEMOS ) {
		if ( index >= 0 && index < uiInfo.demoCount ) {
			return uiInfo.demoList[index];
		}
	} else if ( feederID == FEEDER_PICKSPAWN ) {
		return uiInfo.spawnPoints[index];
	}
	return "";
}


static qhandle_t UI_FeederItemImage( float feederID, int index ) {
	if ( feederID == FEEDER_SAVEGAMES ) {
		if ( index >= 0 && index < uiInfo.savegameCount ) {
			if ( uiInfo.savegameList[uiInfo.savegameStatus[index]].sshotImage == -1 ) {
				uiInfo.savegameList[uiInfo.savegameStatus[index]].sshotImage = trap_R_RegisterShaderNoMip( va( "levelshots/%s.tga", uiInfo.savegameList[uiInfo.savegameStatus[index]].mapName ), 2 );
			}
			return uiInfo.savegameList[uiInfo.savegameStatus[index]].sshotImage;
		}
	}
	return 0;
}

static void UI_FeederSelection( float feederID, int index ) {
	if ( feederID == FEEDER_MODS ) {
		uiInfo.modIndex = index;
	} else if ( feederID == FEEDER_CINEMATICS ) {
		uiInfo.movieIndex = index;
		if ( uiInfo.previewMovie >= 0 ) {
			trap_CIN_StopCinematic( uiInfo.previewMovie );
		}
		uiInfo.previewMovie = -1;
	} else if ( feederID == FEEDER_SAVEGAMES ) {
		if ( index >= 0 && index < uiInfo.savegameCount ) {
			if ( DC->getCVarValue( "developer" ) ) {
				Com_Printf( "setting sel save to: %s\n  (savename: %s)\n", uiInfo.savegameList[uiInfo.savegameStatus[index]].savegameName, uiInfo.savegameList[uiInfo.savegameStatus[index]].savegameFile );
			}
			trap_Cvar_Set( "ui_savegame", uiInfo.savegameList[uiInfo.savegameStatus[index]].savegameName );
			trap_Cvar_Set( "ui_savegameName", uiInfo.savegameList[uiInfo.savegameStatus[index]].savegameName );
			trap_Cvar_Set( "ui_savegameInfo", uiInfo.savegameList[uiInfo.savegameStatus[index]].savegameInfoText );
		}
	} else if ( feederID == FEEDER_DEMOS ) {
		uiInfo.demoIndex = index;
	} else if ( feederID == FEEDER_PICKSPAWN ) {
		trap_Cmd_ExecuteText( EXEC_NOW, va( "setspawnpt %i\n", index ) );
	}
}

static void UI_Pause( qboolean b ) {
	if ( b ) {
		// pause the game and set the ui keycatcher
		trap_Cvar_Set( "cl_paused", "1" );
		trap_Key_SetCatcher( KEYCATCH_UI );
	} else {
		// unpause the game and clear the ui keycatcher
		trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
		trap_Key_ClearStates();
		trap_Cvar_Set( "cl_paused", "0" );
	}
}

static int UI_PlayCinematic( const char *name, float x, float y, float w, float h ) {
	return trap_CIN_PlayCinematic( name, x, y, w, h, ( CIN_loop | CIN_silent ) );
}

static void UI_StopCinematic( int handle ) {
	if ( handle >= 0 ) {
		trap_CIN_StopCinematic( handle );
	} else {
		handle = abs( handle );
		if ( handle == UI_MAPCINEMATIC ) {
			if ( uiInfo.mapList[ui_currentMap.integer].cinematic >= 0 ) {
				trap_CIN_StopCinematic( uiInfo.mapList[ui_currentMap.integer].cinematic );
				uiInfo.mapList[ui_currentMap.integer].cinematic = -1;
			}
		}
	}
}

static void UI_DrawCinematic( int handle, float x, float y, float w, float h ) {
	trap_CIN_SetExtents( handle, x, y, w, h );
	trap_CIN_DrawCinematic( handle );
}

static void UI_RunCinematicFrame( int handle ) {
	trap_CIN_RunCinematic( handle );
}

/*
===============
UI_BuildQ3Model_List

The heads of models/players/<model>/icon_<skin> for the head feeder.
===============
*/
static void UI_BuildQ3Model_List( void ) {
	int numdirs;
	int numfiles;
	char dirlist[2048];
	char filelist[2048];
	char skinname[64];
	char *dirptr;
	char *fileptr;
	int i;
	int j;
	int dirlen;
	int filelen;

	uiInfo.q3HeadCount = 0;

	// iterate directory of all player models
	numdirs = trap_FS_GetFileList( "models/players", "/", dirlist, 2048 );
	dirptr  = dirlist;
	for ( i = 0; i < numdirs && uiInfo.q3HeadCount < MAX_PLAYERMODELS; i++, dirptr += dirlen + 1 ) {
		dirlen = strlen( dirptr );

		if ( dirlen && dirptr[dirlen - 1] == '/' ) {
			dirptr[dirlen - 1] = '\0';
		}

		if ( !strcmp( dirptr, "." ) || !strcmp( dirptr, ".." ) ) {
			continue;
		}

		// iterate all skin files in directory
		numfiles = trap_FS_GetFileList( va( "models/players/%s", dirptr ), "tga", filelist, 2048 );
		fileptr  = filelist;
		for ( j = 0; j < numfiles && uiInfo.q3HeadCount < MAX_PLAYERMODELS; j++, fileptr += filelen + 1 ) {
			filelen = strlen( fileptr );

			Com_StripExtension( fileptr, skinname );

			// look for icon_????
			if ( Q_stricmpn( skinname, "icon_", 5 ) == 0 && !( Q_stricmp( skinname, "icon_blue" ) == 0 || Q_stricmp( skinname, "icon_red" ) == 0 ) ) {
				if ( Q_stricmp( skinname, "icon_default" ) == 0 ) {
					Com_sprintf( uiInfo.q3HeadNames[uiInfo.q3HeadCount], sizeof( uiInfo.q3HeadNames[uiInfo.q3HeadCount] ), dirptr );
				} else {
					Com_sprintf( uiInfo.q3HeadNames[uiInfo.q3HeadCount], sizeof( uiInfo.q3HeadNames[uiInfo.q3HeadCount] ), "%s/%s", dirptr, skinname + 5 );
				}
				uiInfo.q3HeadIcons[uiInfo.q3HeadCount++] = trap_R_RegisterShaderNoMip( va( "models/players/%s/%s", dirptr, skinname ), 7 );
			}
		}
	}
}

/*
=================
UI_Init
=================
*/
void _UI_Init( void ) {
	int start;
	const char *menuSet;

	UI_RegisterCvars();
	UI_InitMemory();

	// cache redundant calulations
	trap_GetGlconfig( &uiInfo.uiDC.glconfig );

	// for 640x480 virtualized screen
	uiInfo.uiDC.yscale = uiInfo.uiDC.glconfig.vidHeight * ( 1.0f / 480.0f );
	uiInfo.uiDC.xscale = uiInfo.uiDC.glconfig.vidWidth * ( 1.0f / 640.0f );
	if ( uiInfo.uiDC.glconfig.vidWidth * 480 > uiInfo.uiDC.glconfig.vidHeight * 640 ) {
		// wide screen
		uiInfo.uiDC.bias = 0.5f * ( uiInfo.uiDC.glconfig.vidWidth - ( uiInfo.uiDC.glconfig.vidHeight * ( 640.0f / 480.0f ) ) );
	} else {
		// no wide screen
		uiInfo.uiDC.bias = 0;
	}


	uiInfo.uiDC.registerShaderNoMip = &trap_R_RegisterShaderNoMip;
	uiInfo.uiDC.setColor = &UI_SetColor;
	uiInfo.uiDC.drawHandlePic = &UI_DrawHandlePic;
	uiInfo.uiDC.drawStretchPic = &trap_R_DrawStretchPic;
	uiInfo.uiDC.drawText = &trap_R_Text_Paint;
	uiInfo.uiDC.textWidth = &trap_R_Text_Width;
	uiInfo.uiDC.textHeight = &trap_R_Text_Height;
	uiInfo.uiDC.translateReference = &trap_SE_TranslateReference;
	uiInfo.uiDC.safeTranslateString = &UI_SafeTranslateString;
	uiInfo.uiDC.translatedMessage = &trap_SE_LocalizeMessage;
	uiInfo.uiDC.registerModel = &trap_R_RegisterModel;
	uiInfo.uiDC.modelBounds = &trap_R_ModelBounds;
	uiInfo.uiDC.fillRect = &UI_FillRect;
	uiInfo.uiDC.drawRect = &_UI_DrawRect;
	uiInfo.uiDC.drawTopBottom = &_UI_DrawTopBottom;
	uiInfo.uiDC.clearScene = &trap_R_ClearScene;
	uiInfo.uiDC.drawSides = &_UI_DrawSides;
	uiInfo.uiDC.addRefEntityToScene = &trap_R_AddRefEntityToScene;
	uiInfo.uiDC.renderScene = &trap_R_RenderScene;
	uiInfo.uiDC.registerFont = &trap_R_RegisterFont;
	uiInfo.uiDC.ownerDrawItem = &UI_OwnerDraw;
	uiInfo.uiDC.getValue = &UI_GetValue;
	uiInfo.uiDC.ownerDrawVisible = &UI_OwnerDrawVisible;
	uiInfo.uiDC.runScript = &UI_RunMenuScript;
	uiInfo.uiDC.setCVar = trap_Cvar_Set;
	uiInfo.uiDC.getCVarString = trap_Cvar_VariableStringBuffer;
	uiInfo.uiDC.getCVarValue = trap_Cvar_VariableValue;
	uiInfo.uiDC.configString = &UI_ConfigString;
	uiInfo.uiDC.drawTextWithCursor = &trap_R_Text_PaintWithCursor;
	uiInfo.uiDC.setOverstrikeMode = &trap_Key_SetOverstrikeMode;
	uiInfo.uiDC.getOverstrikeMode = &trap_Key_GetOverstrikeMode;
	uiInfo.uiDC.playClientSoundAliasByName = &trap_MSS_PlayLocalSoundAlias;
	uiInfo.uiDC.ownerDrawHandleKey = &UI_OwnerDrawHandleKey;
	uiInfo.uiDC.feederCount = &UI_FeederCount;
	uiInfo.uiDC.feederItemImage = &UI_FeederItemImage;
	uiInfo.uiDC.feederItemText = &UI_FeederItemText;
	uiInfo.uiDC.fileText = &UI_FileText;
	uiInfo.uiDC.fileExists = &UI_FileExists;
	uiInfo.uiDC.copyFile = &trap_FS_CopyFile;
	uiInfo.uiDC.feederSelection = &UI_FeederSelection;
	uiInfo.uiDC.feederAddItem = &UI_FeederAddItem;
	uiInfo.uiDC.setBinding = &trap_Key_SetBinding;
	uiInfo.uiDC.getBindingBuf = &trap_Key_GetBindingBuf;
	uiInfo.uiDC.keynumToStringBuf = &trap_Key_KeynumToStringBuf;
	uiInfo.uiDC.executeText = &trap_Cmd_ExecuteText;
	uiInfo.uiDC.Error = &Com_Error;
	uiInfo.uiDC.Print = &Com_Printf;
	uiInfo.uiDC.Pause = &UI_Pause;
	uiInfo.uiDC.ownerDrawWidth = &UI_OwnerDrawWidth;
	uiInfo.uiDC.registerSound = &trap_Com_SoundAliasString;
	uiInfo.uiDC.playCinematic = &UI_PlayCinematic;
	uiInfo.uiDC.stopCinematic = &UI_StopCinematic;
	uiInfo.uiDC.drawCinematic = &UI_DrawCinematic;
	uiInfo.uiDC.runCinematicFrame = &UI_RunCinematicFrame;
	uiInfo.uiDC.getRestartSaveGame = &trap_GetRestartSaveGame;

	Init_Display( &uiInfo.uiDC );

	String_Init();

	uiInfo.uiDC.whiteShader = trap_R_RegisterShaderNoMip( "white", 0 );

	AssetCache();

	start = trap_Milliseconds();

	uiInfo.characterCount = 0;
	uiInfo.aliasCount = 0;

	menuSet = UI_Cvar_VariableString( "ui_menuFiles" );
	if ( menuSet == NULL || menuSet[0] == '\0' ) {
		menuSet = "ui/menus.txt";
	}
	UI_LoadMenus( menuSet, qtrue, 2 );
	UI_LoadMenus( "ui/ingame.txt", qfalse, 2 );

	Menus_CloseAll();

	UI_BuildQ3Model_List();

	uiInfo.effectsColor = gamecodetoui[(int)trap_Cvar_VariableValue( "color" ) - 1];
	uiInfo.currentCrosshair = (int)trap_Cvar_VariableValue( "cg_drawCrosshair" );

	// sets defaults for ui temp cvars
	trap_Cvar_Set( "ui_mousePitch", ( trap_Cvar_VariableValue( "m_pitch" ) >= 0 ) ? "0" : "1" );

	uiInfo.previewMovie = -1;

	trap_Cvar_Register( NULL, "ui_multiplayer", "0", CVAR_ROM );
}


/*
=================
UI_KeyEvent
=================
*/
void _UI_KeyEvent( int key, qboolean down ) {
	if ( Menu_Count() > 0 ) {
		menuDef_t *menu = Menu_GetFocused();
		if ( menu ) {
			if ( key == K_ESCAPE && down && !Menus_AnyFullScreenVisible() ) {
				Menus_CloseAll();
			} else {
				Menu_HandleKey( menu, key, down );
			}
		} else {
			trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
			trap_Key_ClearStates();
			trap_Cvar_Set( "cl_paused", "0" );
		}
	}
}

/*
=================
UI_MouseEvent
=================
*/
void _UI_MouseEvent( int dx, int dy ) {
	// update mouse screen position
	uiInfo.uiDC.cursorx += dx;
	if ( uiInfo.uiDC.cursorx < 0 ) {
		uiInfo.uiDC.cursorx = 0;
	} else if ( uiInfo.uiDC.cursorx > SCREEN_WIDTH ) {
		uiInfo.uiDC.cursorx = SCREEN_WIDTH;
	}

	uiInfo.uiDC.cursory += dy;
	if ( uiInfo.uiDC.cursory < 0 ) {
		uiInfo.uiDC.cursory = 0;
	} else if ( uiInfo.uiDC.cursory > SCREEN_HEIGHT ) {
		uiInfo.uiDC.cursory = SCREEN_HEIGHT;
	}

	if ( Menu_Count() > 0 ) {
		//menuDef_t *menu = Menu_GetFocused();
		//Menu_HandleMouseMove(menu, uiInfo.uiDC.cursorx, uiInfo.uiDC.cursory);
		Display_MouseMove( NULL, uiInfo.uiDC.cursorx, uiInfo.uiDC.cursory );
	}
}


//----(SA)	added
static uiMenuCommand_t menutype = UIMENU_NONE;

uiMenuCommand_t _UI_GetActiveMenu( void ) {
	return menutype;
}
//----(SA)	end

/*
=================
_UI_SetActiveMenu

Returns qtrue when a menu was opened.  The script popups will not open over
a focused menu that is not itself a popup.
=================
*/
qboolean _UI_SetActiveMenu( uiMenuCommand_t menu ) {
	char buf[256];

	// this should be the ONLY way the menu system is brought up
	// enusure minumum menu data is cached
	if ( Menu_Count() > 0 ) {
		// the briefing stays up while it is the active menu
		if ( menu == UIMENU_BRIEFING && menutype == UIMENU_BRIEFING ) {
			return qfalse;
		}

		if ( menu != UIMENU_SCRIPT_POPUP && menu != UIMENU_SCRIPT_POPUP_NO_MOUSE ) {
			menutype = menu;    //----(SA)	added
		}

		switch ( menu ) {
		case UIMENU_NONE:
			trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
			trap_Key_ClearStates();
			trap_Cvar_Set( "cl_paused", "0" );
			Menus_CloseAll();

			return qtrue;
		case UIMENU_MAIN:
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_OpenByName( "main" );
			trap_Cvar_VariableStringBuffer( "com_errorMessage", buf, sizeof( buf ) );
			if ( strlen( buf ) ) {
				Menus_OpenByName( "error_popmenu" );
			}
			trap_MSS_FadeAllSounds( 1.0f, 1000 );
			trap_Cvar_Set( "g_reloading", "0" );
			return qtrue;

		case UIMENU_TEAM:
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_OpenByName( "team" );
			return qtrue;

		case UIMENU_ENDGAME:
			trap_MSS_FadeAllSounds( 1.0f, 1000 );
			trap_Cvar_Set( "g_reloading", "0" );
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_OpenByName( "credit" );
			return qtrue;

		case UIMENU_NEED_CD:
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_OpenByName( "needcd" );
			return qtrue;

		case UIMENU_POSTGAME:
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_OpenByName( "endofgame" );
			return qtrue;

		case UIMENU_INGAME:
			trap_Cvar_Set( "cl_paused", "1" );
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_OpenByName( "main" );
			return qtrue;

		case UIMENU_PREGAME:
			trap_Cvar_Set( "cl_paused", "1" );
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_OpenByName( "pregame" );
			return qtrue;

		case UIMENU_BRIEFING:
			Menus_CloseAll();
			Menus_OpenByName( "briefing" );
			return qtrue;

		case UIMENU_DEADSCREEN:
			DC->cursorx = 320;
			DC->cursory = 448;
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_OpenByName( "deadscreen" );
			return qtrue;

		case UIMENU_VICTORYSCREEN:
			DC->cursorx = 320;
			DC->cursory = 448;
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_OpenByName( "victoryscreen" );
			return qtrue;

		case UIMENU_SCRIPT_POPUP:
		case UIMENU_SCRIPT_POPUP_NO_MOUSE:
		{
			menuDef_t *focused = Menu_GetFocused();

			if ( focused && menutype != UIMENU_SCRIPT_POPUP && menutype != UIMENU_SCRIPT_POPUP_NO_MOUSE ) {
				return qfalse;
			}

			trap_Cvar_VariableStringBuffer( "ui_newScriptMenu", buf, sizeof( buf ) );
			if ( !focused || Q_stricmp( focused->window.name, buf ) ) {
				menutype = UIMENU_SCRIPT_POPUP;
				if ( menu == UIMENU_SCRIPT_POPUP_NO_MOUSE ) {
					DC->cursorx = 639;
					DC->cursory = 479;
				} else {
					DC->cursorx = 320;
					DC->cursory = 240;
				}
				trap_Key_SetCatcher( KEYCATCH_UI );
				Menus_CloseAll();
				trap_Cvar_Set( "ui_scriptMenu", buf );
				trap_Cvar_VariableStringBuffer( "ui_newScriptMenuIndex", buf, sizeof( buf ) );
				trap_Cvar_Set( "ui_scriptMenuIndex", buf );
				trap_Cvar_Set( "ui_newScriptMenu", "" );
				trap_Cvar_Set( "ui_newScriptMenuIndex", "-1" );
				trap_Cvar_VariableStringBuffer( "ui_scriptMenu", buf, sizeof( buf ) );
				Menus_OpenByName( buf );
			}
			return qtrue;
		}

		default:
			return qfalse; // TTimo: a lot of not handled
		}
	}
	return qfalse;
}

qboolean _UI_IsFullscreen( void ) {
	return Menus_AnyFullScreenVisible();
}

void Text_PaintCenter( float x, float y, int font, float scale, const vec4_t color, const char *text, float adjust ) {
	int len = trap_R_Text_Width( text, font, scale, 0 );
	trap_R_Text_Paint( x - len / 2, y, font, scale, color, text, 0, 0, ITEM_TEXTSTYLE_SHADOWEDMORE );
}

/*
========================
UI_DrawConnectScreen

The level load screen is the "Connect" menu.
========================
*/
void UI_DrawConnectScreen( void ) {
	menuDef_t *menu = Menus_FindByName( "Connect" );

	if ( menu ) {
		Menu_Paint( menu, qtrue );
	}
}


/*
================
cvars
================
*/


/*
=================
UI_RegisterCvars
=================
*/
void UI_RegisterCvars( void ) {
	int i;
	cvarTable_t *cv;

	for ( i = 0, cv = cvarTable ; i < cvarTableSize ; i++, cv++ ) {
		trap_Cvar_Register( cv->vmCvar, cv->cvarName, cv->defaultString, cv->cvarFlags );
	}
}

/*
=================
UI_UpdateCvars
=================
*/
void UI_UpdateCvars( void ) {
	int i;
	cvarTable_t *cv;

	for ( i = 0, cv = cvarTable ; i < cvarTableSize ; i++, cv++ ) {
		trap_Cvar_Update( cv->vmCvar );
	}
}

const char *UI_ConfigString( int index ) {
	static char buff[MAX_STRING_CHARS];

	trap_GetConfigString( index, buff, sizeof( buff ) );
	return buff;
}

/*
=================
UI_SafeTranslateString

The translation of the reference, or the reference itself (marked
UNLOCALIZED when ui_languagewarnings is on).
=================
*/
const char *UI_SafeTranslateString( const char *reference ) {
	static char buffer[1024];
	const char *s;

	s = trap_SE_TranslateReference( reference );
	if ( s ) {
		return s;
	}

	if ( ui_languagewarnings.integer ) {
		if ( ui_languagewarningsaserrors.integer ) {
			Com_Error( ERR_LOCALIZATION, "Could not translate ui string \"%s\"", reference );
		} else {
			Com_Printf( "^3WARNING: Could not translate ui string \"%s\"\n", reference );
		}
		strcpy( buffer, "^1UNLOCALIZED(^7" );
		strcat( buffer, reference );
		strcat( buffer, "^1)^7" );
		return buffer;
	}

	strcpy( buffer, reference );
	return buffer;
}

int UI_FloorToInt( float f ) {
	double  bias = 0.5 - 1.0 / ( 1 << 30 );
	int     i;

	__asm fld f
	__asm fsub bias
	__asm fistp i

	return i;
}
