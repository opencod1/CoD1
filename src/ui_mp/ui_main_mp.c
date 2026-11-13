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
#define UI_GAMETYPE                 205
#define UI_MAPPREVIEW               206
#define UI_NETSOURCE                220
#define UI_NETMAPPREVIEW            221
#define UI_NETFILTER                222
#define UI_MAPCINEMATIC             244
#define UI_NETGAMETYPE              245
#define UI_NETMAPCINEMATIC          246
#define UI_SERVERREFRESHDATE        247
#define UI_GLINFO                   249
#define UI_KEYBINDSTATUS            250
#define UI_JOINGAMETYPE             253
#define UI_PREVIEWCINEMATIC         254
#define UI_STARTMAPCINEMATIC        255

#define UI_SHOW_LEADER              0x00000001
#define UI_SHOW_NOTLEADER           0x00000002
#define UI_SHOW_FAVORITESERVERS     0x00000004
#define UI_SHOW_NEWHIGHSCORE        0x00000020
#define UI_SHOW_DEMOAVAILABLE       0x00000040
#define UI_SHOW_NEWBESTTIME         0x00000080
#define UI_SHOW_FFA                 0x00000100
#define UI_SHOW_NOTFFA              0x00000200
#define UI_SHOW_NOTFAVORITESERVERS  0x00001000

#define FEEDER_HEADS                0x00
#define FEEDER_MAPS                 0x01
#define FEEDER_SERVERS              0x02
#define FEEDER_ALLMAPS              0x04
#define FEEDER_PLAYER_LIST          0x07
#define FEEDER_TEAM_LIST            0x08
#define FEEDER_MODS                 0x09
#define FEEDER_DEMOS                0x0a
#define FEEDER_SERVERSTATUS         0x0d
#define FEEDER_FINDPLAYER           0x0e
#define FEEDER_CINEMATICS           0x0f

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
#define MAX_INFO_VALUE              1024
#define KEYCATCH_UI                 0x0002
#define CS_SERVERINFO               0
#define AS_LOCAL                    0
#define AS_GLOBAL                   1
#define AS_FAVORITES                2
#define CDKEY_LEN                   16
#define CIN_loop                    2
#define CIN_silent                  8

uiInfo_t uiInfo;

static const char *MonthAbbrev[] = {
	"EXE_MONTH_ABV_JANUARY", "EXE_MONTH_ABV_FEBRUARY", "EXE_MONTH_ABV_MARCH",
	"EXE_MONTH_ABV_APRIL", "EXE_MONTH_ABV_MAY", "EXE_MONTH_ABV_JUN",
	"EXE_MONTH_ABV_JULY", "EXE_MONTH_ABV_AUGUST", "EXE_MONTH_ABV_SEPTEMBER",
	"EXE_MONTH_ABV_OCTOBER", "EXE_MONTH_ABV_NOVEMBER", "EXE_MONTH_ABV_DECEMBER"
};

static const char *netSources[] = {
	"EXE_LOCAL",
	"EXE_INTERNET",
	"EXE_FAVORITES",
	NULL
};
static const int numNetSources = sizeof( netSources ) / sizeof( const char* ) - 1;

static const serverFilter_t serverFilters[] = {
	{"EXE_ALL", "" }
};

static const int numServerFilters = sizeof( serverFilters ) / sizeof( serverFilter_t );

vmCvar_t ui_arenasFile;
vmCvar_t ui_brass;
vmCvar_t ui_marks;

vmCvar_t ui_server1;
vmCvar_t ui_server2;
vmCvar_t ui_server3;
vmCvar_t ui_server4;
vmCvar_t ui_server5;
vmCvar_t ui_server6;
vmCvar_t ui_server7;
vmCvar_t ui_server8;
vmCvar_t ui_server9;
vmCvar_t ui_server10;
vmCvar_t ui_server11;
vmCvar_t ui_server12;
vmCvar_t ui_server13;
vmCvar_t ui_server14;
vmCvar_t ui_server15;
vmCvar_t ui_server16;

vmCvar_t ui_dedicated;
vmCvar_t ui_smallFont;
vmCvar_t ui_bigFont;
vmCvar_t ui_extraBigFont;
vmCvar_t ui_cdkeychecked;

vmCvar_t ui_selectedPlayer;
vmCvar_t ui_netSource;
vmCvar_t ui_menuFiles;
vmCvar_t ui_gameType;
vmCvar_t ui_joinGameType;
vmCvar_t ui_netGameType;
vmCvar_t ui_netGameTypeName;

vmCvar_t ui_newScriptMenu;
vmCvar_t ui_newScriptMenuIndex;
vmCvar_t ui_scriptMenu;
vmCvar_t ui_scriptMenuIndex;
vmCvar_t ui_scriptMenuAllowResponse;
vmCvar_t ui_waitingScriptMenu;
vmCvar_t ui_waitingScriptMenuIndex;
vmCvar_t ui_waitingScriptMenuNoMouse;

// NERVE - SMF - cvars for multiplayer
vmCvar_t ui_mapIndex;
vmCvar_t ui_currentMap;
vmCvar_t ui_currentNetMap;

vmCvar_t ui_browserMaster;
vmCvar_t ui_browserGameType;
vmCvar_t ui_browserSortKey;
vmCvar_t ui_browserShowFull;
vmCvar_t ui_browserShowEmpty;
vmCvar_t ui_browserShowPassword;
vmCvar_t ui_browserShowNoPassword;
vmCvar_t ui_browserShowPure;
vmCvar_t ui_browserShowDedicated;
vmCvar_t ui_browserMod;
vmCvar_t ui_browserFriendlyfire;
vmCvar_t ui_browserKillcam;
vmCvar_t ui_browserTimeoutsAllowed;
vmCvar_t ui_browserShowPunkBuster;

vmCvar_t ui_serverStatusTimeOut;

vmCvar_t ui_cmd;

vmCvar_t ui_isSpectator;
// -NERVE - SMF

vmCvar_t ui_hudAlpha;

vmCvar_t ui_languagewarnings;
vmCvar_t ui_languagewarningsaserrors;

typedef struct {
	vmCvar_t    *vmCvar;
	char        *cvarName;
	char        *defaultString;
	int         cvarFlags;
} cvarTable_t;

cvarTable_t cvarTable[] = {
	{ &ui_arenasFile, "g_arenasFile", "", CVAR_INIT | CVAR_ROM },

	{ &ui_brass, "cg_brass", "1", CVAR_ARCHIVE },
	{ &ui_marks, "cg_marks", "1", CVAR_ARCHIVE },

	{ &ui_server1, "server1", "", CVAR_ARCHIVE },
	{ &ui_server2, "server2", "", CVAR_ARCHIVE },
	{ &ui_server3, "server3", "", CVAR_ARCHIVE },
	{ &ui_server4, "server4", "", CVAR_ARCHIVE },
	{ &ui_server5, "server5", "", CVAR_ARCHIVE },
	{ &ui_server6, "server6", "", CVAR_ARCHIVE },
	{ &ui_server7, "server7", "", CVAR_ARCHIVE },
	{ &ui_server8, "server8", "", CVAR_ARCHIVE },
	{ &ui_server9, "server9", "", CVAR_ARCHIVE },
	{ &ui_server10, "server10", "", CVAR_ARCHIVE },
	{ &ui_server11, "server11", "", CVAR_ARCHIVE },
	{ &ui_server12, "server12", "", CVAR_ARCHIVE },
	{ &ui_server13, "server13", "", CVAR_ARCHIVE },
	{ &ui_server14, "server14", "", CVAR_ARCHIVE },
	{ &ui_server15, "server15", "", CVAR_ARCHIVE },
	{ &ui_server16, "server16", "", CVAR_ARCHIVE },

	{ &ui_dedicated, "ui_dedicated", "0", CVAR_ARCHIVE },
	{ &ui_smallFont, "ui_smallFont", "0.25", CVAR_ARCHIVE},
	{ &ui_bigFont, "ui_bigFont", "0.4", CVAR_ARCHIVE},
	{ &ui_extraBigFont, "ui_extraBigFont", "0.55", CVAR_ARCHIVE},
	{ &ui_cdkeychecked, "ui_cdkeychecked", "0", CVAR_ROM },
	{ &ui_selectedPlayer, "cg_selectedPlayer", "0", CVAR_ARCHIVE},
	{ &ui_netSource, "ui_netSource", "0", CVAR_ARCHIVE },
	{ &ui_menuFiles, "ui_menuFiles", "ui_mp/menus.txt", 0 },
	{ &ui_gameType, "ui_gametype", "3", CVAR_ARCHIVE },
	{ &ui_joinGameType, "ui_joinGametype", "0", CVAR_ARCHIVE },
	{ &ui_netGameType, "ui_netGametype", "0", CVAR_ARCHIVE },                 // NERVE - SMF - hardwired for now
	{ &ui_netGameTypeName, "ui_netGametypeName", "", CVAR_ARCHIVE },

	{ &ui_newScriptMenu, "ui_newScriptMenu", "", CVAR_ROM },
	{ &ui_newScriptMenuIndex, "ui_newScriptMenuIndex", "-1", CVAR_ROM },
	{ &ui_scriptMenu, "ui_scriptMenu", "", CVAR_ROM },
	{ &ui_scriptMenuIndex, "ui_scriptMenuIndex", "-1", CVAR_ROM },
	{ &ui_scriptMenuAllowResponse, "ui_scriptMenuAllowResponse", "1", CVAR_ROM },
	{ &ui_waitingScriptMenu, "ui_waitingScriptMenu", "", CVAR_ROM },
	{ &ui_waitingScriptMenuIndex, "ui_waitingScriptMenuIndex", "-1", CVAR_ROM },
	{ &ui_waitingScriptMenuNoMouse, "ui_waitingScriptMenuNoMouse", "0", CVAR_ROM },

	// NERVE - SMF - multiplayer cvars
	{ &ui_mapIndex, "ui_mapIndex", "0", CVAR_ARCHIVE },
	{ &ui_currentMap, "ui_currentMap", "0", CVAR_ARCHIVE },
	{ &ui_currentNetMap, "ui_currentNetMap", "0", CVAR_ARCHIVE },

	{ &ui_browserMaster, "ui_browserMaster", "0", CVAR_ARCHIVE },
	{ &ui_browserGameType, "ui_browserGameType", "0", CVAR_ARCHIVE },
	{ &ui_browserSortKey, "ui_browserSortKey", "4", CVAR_ARCHIVE },
	{ &ui_browserShowFull, "ui_browserShowFull", "1", CVAR_ARCHIVE },
	{ &ui_browserShowEmpty, "ui_browserShowEmpty", "1", CVAR_ARCHIVE },
	{ &ui_browserShowPassword, "ui_browserShowPassword", "1", CVAR_ARCHIVE },
	{ &ui_browserShowNoPassword, "ui_browserShowNoPassword", "1", CVAR_ARCHIVE },
	{ &ui_browserShowPure, "ui_browserShowPure", "1", CVAR_ARCHIVE },
	{ &ui_browserShowDedicated, "ui_browserShowDedicated", "0", CVAR_ARCHIVE },
	{ &ui_browserMod, "ui_browserMod", "-1", CVAR_ARCHIVE },
	{ &ui_browserFriendlyfire, "ui_browserFriendlyfire", "-1", CVAR_ARCHIVE },
	{ &ui_browserKillcam, "ui_browserKillcam", "-1", CVAR_ARCHIVE },
	{ &ui_browserTimeoutsAllowed, "ui_browserTimeoutsAllowed", "-1", CVAR_ARCHIVE },
	{ &ui_browserShowPunkBuster, "ui_browserShowPunkBuster", "-1", CVAR_ARCHIVE },

	{ &ui_serverStatusTimeOut, "ui_serverStatusTimeOut", "7000", CVAR_ARCHIVE},

	{ &ui_cmd, "ui_cmd", "", 0 },

	{ &ui_isSpectator, "ui_isSpectator", "1", 0 },
	// -NERVE - SMF

	{ &ui_hudAlpha, "cg_hudAlpha", "1.0", CVAR_ARCHIVE },

	{ &ui_languagewarnings, "cl_languagewarnings", "0", 0 },
	{ &ui_languagewarningsaserrors, "cl_languagewarningsaserrors", "0", 0 }
};

int cvarTableSize = sizeof( cvarTable ) / sizeof( cvarTable[0] );

// network protocol, for the master server query
#define PROTOCOL_VERSION    6

static void UI_StartServerRefresh( qboolean full );
static void UI_StopServerRefresh( void );
static void UI_DoServerRefresh( void );
static void UI_FeederSelection( float feederID, int index );
static void UI_BuildServerDisplayList( qboolean force );
static void UI_BuildServerStatus( qboolean force );
static void UI_BuildFindPlayerList( qboolean force );
static int UI_MapCountByGameType( void );
static void UI_SelectCurrentGameType( void );
static void UI_SelectCurrentMap( void );

/*
================
vmMain

This is the only way control passes into the module.
This must be the very first function compiled into the .qvm file
================
*/
vmCvar_t ui_new;
vmCvar_t ui_serverFilterType;
vmCvar_t ui_debug;
vmCvar_t ui_initialized;
vmCvar_t ui_playerType;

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

	case UI_GET_MAP_DISPLAY_NAME:
		return (int)UI_GetMapDisplayName( (const char *)arg0 );

	case UI_GET_GAME_TYPE_DISPLAY_NAME:
		return (int)UI_GetGameTypeDisplayName( (const char *)arg0 );

	case UI_CONSOLE_COMMAND:
		return UI_ConsoleCommand( arg0 );

	case UI_DRAW_CONNECT_SCREEN:
		UI_DrawConnectScreen( arg0 );
		return 0;
	case UI_HASUNIQUECDKEY:             // mod authors need to observe this
		return qfalse;
		// NERVE - SMF
	case UI_CHECKEXECKEY:
		return UI_CheckExecKey( arg0 );

	case UI_LOAD_SCRIPT_MENU:
		return Load_ScriptMenu( (const char *)arg0, arg1 );

	case UI_GET_FONT_INFO:
		// the scale is sent as a percentage
		return (int)UI_GetFontInfo( arg0, arg1 * 0.01f );
	}

	return -1;
}


void AssetCache( void ) {
	//if (Assets.textFont == NULL) {
	//}
	//Assets.background = trap_R_RegisterShaderNoMip( ASSET_BACKGROUND );
	//Com_Printf("Menu Size: %i bytes\n", sizeof(Menus));
	uiInfo.uiDC.Assets.gradientBar = trap_R_RegisterShaderNoMip( ASSET_GRADIENTBAR, 2 );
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

// NERVE - SMF
void Text_SetActiveFont( int font ) {
	uiInfo.activeFont = font;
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

	//if ( !( trap_Key_GetCatcher() & KEYCATCH_UI ) ) {
	//	return;
	//}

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

	// an http download shows the connect screen over the menus
	if ( trap_Cvar_VariableValue( "ui_dl_running" ) ) {
		UI_DrawConnectScreen( qfalse );
		return;
	}

	if ( Menu_Count() > 0 ) {
		// paint all the menus
		Menu_PaintAll();
		// refresh server browser list
		UI_DoServerRefresh();
		// refresh server status
		UI_BuildServerStatus( qfalse );
		// refresh find player list
		UI_BuildFindPlayerList( qfalse );
	}

	// draw cursor
	UI_SetColor( NULL );
	if ( Menu_Count() > 0 ) {
		UI_DrawHandlePic( uiInfo.uiDC.cursorx - 16, uiInfo.uiDC.cursory - 16, 32, 32, uiInfo.uiDC.Assets.cursor );
	}

#ifndef NDEBUG
	if ( uiInfo.uiDC.debug ) {
		// cursor coordinates
		//FIXME
		//UI_DrawString( 0, 0, va("(%d,%d)",uis.cursorx,uis.cursory), UI_LEFT|UI_SMALLFONT, colorRed );
	}
#endif
}

/*
=================
_UI_Shutdown
=================
*/
void _UI_Shutdown( void ) {
	Menus_CloseAll();
	trap_LAN_SaveCachedServers();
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

	Com_DPrintf( "Parsing menu file:%s\n", menuFile );

	handle = trap_PC_LoadSource( menuFile );
	if ( !handle ) {
		return qfalse;
	}

	while ( 1 ) {
		memset( &token, 0, sizeof( pc_token_t ) );
		if ( !trap_PC_ReadToken( handle, &token ) ) {
			break;
		}

		//if ( Q_stricmp( token, "{" ) ) {
		//	Com_Printf( "Missing { in menu file\n" );
		//	break;
		//}

		//if ( menuCount == MAX_MENUS ) {
		//	Com_Printf( "Too many menus!\n" );
		//	break;
		//}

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

Loads ui_mp/scriptmenus/<menuname>.menu, from the language subdirectory
first when cl_language is set.
===============
*/
qboolean Load_ScriptMenu( const char *menuname, int imageTrack ) {
	char menuFile[256];
	int cl_language;

	strcpy( menuFile, "ui_mp/scriptmenus/" );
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
	int cl_language;    // NERVE - SMF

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

		// NERVE - SMF - localization crap
		cl_language = atoi( UI_Cvar_VariableString( "cl_language" ) );

		if ( cl_language ) {
			const char *s;
			const char *filename;
			char out[256];

			Com_StripFilename( token.string, out );

			filename = Com_SkipPath( token.string );

			s = va( "%s%s/", out, trap_GetLanguagename( cl_language ) );

			if ( UI_ParseMenu( va( "%s%s", s, filename ), imageTrack ) ) {
				continue;
			}
		}
		// -NERVE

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
		handle = trap_PC_LoadSource( "ui_mp/menus.txt" );
		if ( !handle ) {
			trap_Error( va( S_COLOR_RED "default menu file not found: ui_mp/menus.txt, unable to continue!\n", menuFile ) );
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

	Com_DPrintf( "UI menu load time = %d milli seconds\n", trap_Milliseconds() - start );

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
		menuSet = "ui_mp/menus.txt";
	}

	String_Init();

	UI_GetGameTypesList();
	UI_LoadArenas();

	UI_LoadMenus( menuSet, qtrue, 2 );
	Menus_CloseAll();
	Menus_OpenByName( lastName );
}

static const char *handicapValues[] = {"None","95","90","85","80","75","70","65","60","55","50","45","40","35","30","25","20","15","10","5",NULL};
//static int numHandicaps = sizeof(handicapValues) / sizeof(const char*); // TTimo: unused

static void UI_DrawHandicap( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	int i, h;

	h = Com_Clamp( 5, 100, trap_Cvar_VariableValue( "handicap" ) );
	i = 20 - h / 5;

	trap_R_Text_Paint( rect->x, rect->y, font, scale, color, handicapValues[i], 0, 0, textStyle );
}

// ui_gameType assumes gametype 0 is -1 ALL and will not show
static void UI_DrawGameType( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	const char *s = uiInfo.gameTypes[ui_gameType.integer].gtEnum;

	if ( !*s ) {
		trap_R_Text_Paint( rect->x, rect->y, font, scale, color, "All", 0, 0, textStyle );
	} else {
		trap_R_Text_Paint( rect->x, rect->y, font, scale, color, s, 0, 0, textStyle );
	}
}

static void UI_DrawNetGameType( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	const char *s;

	if ( ui_netGameType.integer < 0 || ui_netGameType.integer > uiInfo.numGameTypes ) {
		ui_netGameType.integer = 0;
		trap_Cvar_Set( "ui_netGameType", "0" );
		trap_Cvar_Set( "ui_netGameTypeName", uiInfo.gameTypes[0].gameType );
	}
	s = uiInfo.gameTypes[ui_netGameType.integer].gtEnum;
	if ( !*s ) {
		s = UI_SafeTranslateString( "EXE_ALL" );
	} else {
		s = UI_SafeTranslateString( s );
	}
	trap_R_Text_Paint( rect->x, rect->y, font, scale, color, s, 0, 0, textStyle );
}

static void UI_DrawJoinGameType( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	const char *s;

	if ( ui_joinGameType.integer < 0 || ui_joinGameType.integer > uiInfo.numJoinGameTypes ) {
		ui_joinGameType.integer = 0;
		trap_Cvar_Set( "ui_joinGameType", "0" );
	}
	s = uiInfo.joinGameTypes[ui_joinGameType.integer].gtEnum;
	if ( !*s ) {
		trap_R_Text_Paint( rect->x, rect->y, font, scale, color, UI_SafeTranslateString( "EXE_ALL" ), 0, 0, textStyle );
	} else {
		trap_R_Text_Paint( rect->x, rect->y, font, scale, color, UI_SafeTranslateString( s ), 0, 0, textStyle );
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

	UI_DrawMapPreview( rect, scale, color, net );
}

// "\x14" separates the localization key from its argument
static void UI_DrawNetSource( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	const char *s;

	if ( ui_netSource.integer < 0 || ui_netSource.integer > numNetSources /*uiInfo.numGameTypes*/ ) {        // NERVE - SMF - possible bug
		ui_netSource.integer = 0;
	}
	s = trap_SE_LocalizeMessage( va( "EXE_NETSOURCE\x14%s", netSources[ui_netSource.integer] ), "net source" );
	trap_R_Text_Paint( rect->x, rect->y, font, scale, color, s, 0, 0, textStyle );
}

static void UI_DrawNetMapPreview( rectDef_t *rect, float scale, vec4_t color ) {
	if ( uiInfo.serverStatus.currentServerPreview > 0 ) {
		UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, uiInfo.serverStatus.currentServerPreview );
	} else {
		UI_DrawHandlePic( rect->x, rect->y, rect->w, rect->h, trap_R_RegisterShaderNoMip( "menu/art/unknownmap", 2 ) );
	}
}

static void UI_DrawNetMapCinematic( rectDef_t *rect, float scale, vec4_t color ) {
	if ( ui_currentNetMap.integer < 0 || ui_currentNetMap.integer > uiInfo.mapCount ) {
		ui_currentNetMap.integer = 0;
		trap_Cvar_Set( "ui_currentNetMap", "0" );
	}

	if ( uiInfo.serverStatus.currentServerCinematic >= 0 ) {
		trap_CIN_RunCinematic( uiInfo.serverStatus.currentServerCinematic );
		trap_CIN_SetExtents( uiInfo.serverStatus.currentServerCinematic, rect->x, rect->y, rect->w, rect->h );
		trap_CIN_DrawCinematic( uiInfo.serverStatus.currentServerCinematic );
	} else {
		UI_DrawNetMapPreview( rect, scale, color );
	}
}

static void UI_DrawNetFilter( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	const char *s;

	if ( ui_serverFilterType.integer < 0 || ui_serverFilterType.integer > numServerFilters ) {
		ui_serverFilterType.integer = 0;
	}
	s = trap_SE_LocalizeMessage( va( "EXE_SERVERFILTER\x14%s", serverFilters[ui_serverFilterType.integer].description ), "server filter" );
	trap_R_Text_Paint( rect->x, rect->y, font, scale, color, s, 0, 0, textStyle );
}

const char *UI_GetMapDisplayName( const char *mapname ) {
	int i;

	for ( i = 0; i < uiInfo.mapCount; i++ ) {
		if ( !Q_stricmp( mapname, uiInfo.mapList[i].mapLoadName ) ) {
			return uiInfo.mapList[i].mapName;
		}
	}
	return mapname;
}

const char *UI_GetGameTypeDisplayName( const char *gametype ) {
	int i;

	for ( i = 0; i < uiInfo.numGameTypes; i++ ) {
		if ( !Q_stricmp( gametype, uiInfo.gameTypes[i].gameType ) ) {
			return uiInfo.gameTypes[i].gtEnum;
		}
	}
	return gametype;
}

static int UI_OwnerDrawWidth( int ownerDraw, int font, float scale ) {
	int i, h;
	const char *s = NULL; // TTimo: init

	switch ( ownerDraw ) {
	case UI_HANDICAP:
		h = Com_Clamp( 5, 100, trap_Cvar_VariableValue( "handicap" ) );
		i = 20 - h / 5;
		s = handicapValues[i];
		break;
	case UI_GAMETYPE:
		s = uiInfo.gameTypes[ui_gameType.integer].gtEnum;
		break;
	case UI_NETSOURCE:
		if ( ui_netSource.integer < 0 || ui_netSource.integer > uiInfo.numJoinGameTypes ) {
			ui_netSource.integer = 0;
		}
		s = trap_SE_LocalizeMessage( va( "EXE_NETSOURCE\x14%s", netSources[ui_netSource.integer] ), "net source" );
		break;
	case UI_NETFILTER:
		if ( ui_serverFilterType.integer < 0 || ui_serverFilterType.integer > numServerFilters ) {
			ui_serverFilterType.integer = 0;
		}
		s = trap_SE_LocalizeMessage( va( "EXE_SERVERFILTER\x14%s", serverFilters[ui_serverFilterType.integer].description ), "server filter" );
		break;
	case UI_KEYBINDSTATUS:
		if ( Display_KeyBindPending() ) {
			s = UI_SafeTranslateString( "EXE_KEYWAIT" );
		} else {
			s = UI_SafeTranslateString( "EXE_KEYCHANGE" );
		}
		break;
	case UI_SERVERREFRESHDATE:
		s = UI_Cvar_VariableString( va( "ui_lastServerRefresh_%i", ui_netSource.integer ) );
		break;
	default:
		break;
	}

	if ( s ) {
		return trap_R_Text_Width( s, font, scale, 0 );
	}
	return 0;
}

/*
===============
UI_BuildPlayerList
===============
*/
static void UI_BuildPlayerList( void ) {
	uiClientState_t cs;
	int n, count;
	char info[MAX_INFO_STRING];
	char name[MAX_NAME_LENGTH];

	trap_GetClientState( &cs );
	uiInfo.playerNumber = cs.clientNum;
	trap_GetConfigString( CS_SERVERINFO, info, sizeof( info ) );
	count = atoi( Info_ValueForKey( info, "sv_maxclients" ) );
	uiInfo.playerCount = 0;
	for ( n = 0; n < count; n++ ) {
		if ( trap_GetClientName( n, name, sizeof( name ) ) ) {
			Q_strncpyz( uiInfo.playerNames[uiInfo.playerCount], name, MAX_NAME_LENGTH );
			Q_CleanStr( uiInfo.playerNames[uiInfo.playerCount] );
			uiInfo.playerCount++;
		}
	}
}

static void UI_DrawServerRefreshDate( rectDef_t *rect, int font, float scale, vec4_t color, int textStyle ) {
	int serverCount;            // NERVE - SMF
//#ifdef MISSIONPACK
	if ( uiInfo.serverStatus.refreshActive ) {
		vec4_t lowLight, newColor;
		lowLight[0] = 0.8 * color[0];
		lowLight[1] = 0.8 * color[1];
		lowLight[2] = 0.8 * color[2];
		lowLight[3] = 0.8 * color[3];
		LerpColor( color, lowLight, newColor, 0.5 * ( 1.0 + sin( uiInfo.uiDC.realTime / PULSE_DIVISOR ) ) );
		// NERVE - SMF
		if ( !trap_LAN_WaitServerResponse( ui_netSource.integer ) ) {
			serverCount = trap_LAN_GetServerCount( ui_netSource.integer );
			trap_R_Text_Paint( rect->x, rect->y, font, scale, newColor, va( UI_SafeTranslateString( "EXE_GETTINGINFOFORSERVERS" ), serverCount ), 0, 0, textStyle );
		} else {
			trap_R_Text_Paint( rect->x, rect->y, font, scale, newColor, UI_SafeTranslateString( "EXE_WAITINGFORMASTERSERVERRESPONSE" ), 0, 0, textStyle );
		}
	} else {
		char buff[64];
		Q_strncpyz( buff, UI_Cvar_VariableString( va( "ui_lastServerRefresh_%i", ui_netSource.integer ) ), 64 );
		trap_R_Text_Paint( rect->x, rect->y, font, scale, color, va( UI_SafeTranslateString( "EXE_REFRESHTIME" ), buff ), 0, 0, textStyle );
	}
//#endif	// #ifdef MISSIONPACK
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
				trap_R_Text_Paint( rect->x + ( rect->w / 3 ) * 2, y, font, scale, color, lines[i++], 0, 36, textStyle );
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
	case UI_PREVIEWCINEMATIC:
		UI_DrawPreviewCinematic( &rect, scale, color );
		break;
	case UI_GAMETYPE:
		UI_DrawGameType( &rect, font, scale, color, textStyle );
		break;
	case UI_NETGAMETYPE:
		UI_DrawNetGameType( &rect, font, scale, color, textStyle );
		break;
	case UI_JOINGAMETYPE:
		UI_DrawJoinGameType( &rect, font, scale, color, textStyle );
		break;
	case UI_MAPPREVIEW:
		UI_DrawMapPreview( &rect, scale, color, qtrue );
		break;
	case UI_MAPCINEMATIC:
		UI_DrawMapCinematic( &rect, scale, color, qfalse );
		break;
	case UI_STARTMAPCINEMATIC:
		UI_DrawMapCinematic( &rect, scale, color, qtrue );
		break;
	case UI_NETSOURCE:
		UI_DrawNetSource( &rect, font, scale, color, textStyle );
		break;
	case UI_NETMAPPREVIEW:
		UI_DrawNetMapPreview( &rect, scale, color );
		break;
	case UI_NETMAPCINEMATIC:
		UI_DrawNetMapCinematic( &rect, scale, color );
		break;
	case UI_NETFILTER:
		UI_DrawNetFilter( &rect, font, scale, color, textStyle );
		break;
	case UI_SERVERREFRESHDATE:
		UI_DrawServerRefreshDate( &rect, font, scale, color, textStyle );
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
		if ( flags & UI_SHOW_FFA ) {
			if ( Q_stricmp( UI_Cvar_VariableString( "g_gametype" ), "dm" ) != 0 ) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_FFA;
		}

		if ( flags & UI_SHOW_NOTFFA ) {
			if ( Q_stricmp( UI_Cvar_VariableString( "g_gametype" ), "dm" ) == 0 ) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_NOTFFA;
		}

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
		if ( flags & UI_SHOW_FAVORITESERVERS ) {
			// this assumes you only put this type of display flag on something showing in the proper context
			if ( ui_netSource.integer != AS_FAVORITES ) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_FAVORITESERVERS;
		}
		if ( flags & UI_SHOW_NOTFAVORITESERVERS ) {
			// this assumes you only put this type of display flag on something showing in the proper context
			if ( ui_netSource.integer == AS_FAVORITES ) {
				vis = qfalse;
			}
			flags &= ~UI_SHOW_NOTFAVORITESERVERS;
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

static qboolean UI_GameType_HandleKey( int flags, float *special, int key, qboolean resetMap ) {
//#ifdef MISSIONPACK
	if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_ENTER || key == K_KP_ENTER ) {
		int oldCount = UI_MapCountByGameType();

		// hard coded mess here
		if ( key == K_MOUSE2 ) {
			ui_gameType.integer--;
			if ( ui_gameType.integer == 2 ) {
				ui_gameType.integer = 1;
			} else if ( ui_gameType.integer < 2 ) {
				ui_gameType.integer = uiInfo.numGameTypes - 1;
			}
		} else {
			ui_gameType.integer++;
			if ( ui_gameType.integer >= uiInfo.numGameTypes ) {
				ui_gameType.integer = 1;
			} else if ( ui_gameType.integer == 2 ) {
				ui_gameType.integer = 3;
			}
		}

		trap_Cvar_Set( "ui_gameType", va( "%d", ui_gameType.integer ) );
		if ( resetMap && oldCount != UI_MapCountByGameType() ) {
			trap_Cvar_Set( "ui_currentMap", "0" );
			Menu_SetFeederSelection( NULL, FEEDER_MAPS, 0, NULL );
		}
		return qtrue;
	}
//#endif	// #ifdef MISSIONPACK
	return qfalse;
}

static qboolean UI_NetGameType_HandleKey( int flags, float *special, int key ) {
//#ifdef MISSIONPACK
	if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_ENTER || key == K_KP_ENTER ) {
		if ( key == K_MOUSE2 ) {
			ui_netGameType.integer--;
		} else {
			ui_netGameType.integer++;
		}

		if ( ui_netGameType.integer < 0 ) {
			ui_netGameType.integer = uiInfo.numGameTypes - 1;
		} else if ( ui_netGameType.integer >= uiInfo.numGameTypes ) {
			ui_netGameType.integer = 0;
		}

		trap_Cvar_Set( "ui_netGameType", va( "%d", ui_netGameType.integer ) );
		trap_Cvar_Set( "ui_netGameTypeName", uiInfo.gameTypes[ui_netGameType.integer].gameType );
		trap_Cvar_Set( "ui_currentNetMap", "0" );
		UI_MapCountByGameType();
		Menu_SetFeederSelection( NULL, FEEDER_ALLMAPS, 0, "createserver_maps" );
		UI_SelectCurrentMap();
		return qtrue;
	}
//#endif	// #ifdef MISSIONPACK
	return qfalse;
}

static qboolean UI_JoinGameType_HandleKey( int flags, float *special, int key ) {
//#ifdef MISSIONPACK
	if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_ENTER || key == K_KP_ENTER ) {
		if ( key == K_MOUSE2 ) {
			ui_joinGameType.integer--;
		} else {
			ui_joinGameType.integer++;
		}

		if ( ui_joinGameType.integer < 0 ) {
			ui_joinGameType.integer = uiInfo.numJoinGameTypes - 1;
		} else if ( ui_joinGameType.integer >= uiInfo.numJoinGameTypes ) {
			ui_joinGameType.integer = 0;
		}

		trap_Cvar_Set( "ui_joinGameType", va( "%d", ui_joinGameType.integer ) );
		UI_BuildServerDisplayList( qtrue );
		return qtrue;
	}
//#endif	// #ifdef MISSIONPACK
	return qfalse;
}

static qboolean UI_NetSource_HandleKey( int flags, float *special, int key ) {
//#ifdef MISSIONPACK
	if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_ENTER || key == K_KP_ENTER ) {
		if ( key == K_MOUSE2 ) {
			ui_netSource.integer--;
		} else {
			ui_netSource.integer++;
		}

		if ( ui_netSource.integer >= numNetSources ) {
			ui_netSource.integer = 0;
		} else if ( ui_netSource.integer < 0 ) {
			ui_netSource.integer = numNetSources - 1;
		}

		UI_BuildServerDisplayList( qtrue );
		if ( ui_netSource.integer != AS_GLOBAL ) {
			UI_StartServerRefresh( qtrue );
		}
		trap_Cvar_Set( "ui_netSource", va( "%d", ui_netSource.integer ) );
		return qtrue;
	}
//#endif	// #ifdef MISSIONPACK
	return qfalse;
}

static qboolean UI_NetFilter_HandleKey( int flags, float *special, int key ) {
//#ifdef MISSIONPACK
	if ( key == K_MOUSE1 || key == K_MOUSE2 || key == K_ENTER || key == K_KP_ENTER ) {
		if ( key == K_MOUSE2 ) {
			ui_serverFilterType.integer--;
		} else {
			ui_serverFilterType.integer++;
		}

		if ( ui_serverFilterType.integer >= numServerFilters ) {
			ui_serverFilterType.integer = 0;
		} else if ( ui_serverFilterType.integer < 0 ) {
			ui_serverFilterType.integer = numServerFilters - 1;
		}
		UI_BuildServerDisplayList( qtrue );
		return qtrue;
	}
//#endif	// #ifdef MISSIONPACK
	return qfalse;
}

static qboolean UI_OwnerDrawHandleKey( int ownerDraw, int flags, float *special, int key ) {
	switch ( ownerDraw ) {
	case UI_HANDICAP:
		return UI_Handicap_HandleKey( flags, special, key );
		break;
	case UI_GAMETYPE:
		return UI_GameType_HandleKey( flags, special, key, qtrue );
		break;
	case UI_NETGAMETYPE:
		return UI_NetGameType_HandleKey( flags, special, key );
		break;
	case UI_JOINGAMETYPE:
		return UI_JoinGameType_HandleKey( flags, special, key );
		break;
	case UI_NETSOURCE:
		UI_NetSource_HandleKey( flags, special, key );
		break;
	case UI_NETFILTER:
		UI_NetFilter_HandleKey( flags, special, key );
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
=================
UI_ServersQsortCompare
=================
*/
static int QDECL UI_ServersQsortCompare( const void *arg1, const void *arg2 ) {
//#ifdef MISSIONPACK
	return trap_LAN_CompareServers( ui_netSource.integer, uiInfo.serverStatus.sortKey, uiInfo.serverStatus.sortDir, *(int*)arg1, *(int*)arg2 );
//#else
//	return qfalse;
//#endif	// #ifdef MISSIONPACK
}


/*
=================
UI_ServersSort
=================
*/
void UI_ServersSort( int column, qboolean force ) {
	if ( !force ) {
		if ( uiInfo.serverStatus.sortKey == column ) {
			return;
		}
	}

	uiInfo.serverStatus.sortKey = column;
	qsort( &uiInfo.serverStatus.displayServers[0], uiInfo.serverStatus.numDisplayServers, sizeof( int ), UI_ServersQsortCompare );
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


/*
===============
UI_LoadDemos
===============
*/
static void UI_LoadDemos( void ) {
	char demolist[4096];
	char demoExt[32];
	char    *demoname;
	int i, len;

	Com_sprintf( demoExt, sizeof( demoExt ), "dm_%d", 2 );

	uiInfo.demoCount = trap_FS_GetFileList( "demos", demoExt, demolist, 4096 );

	Com_sprintf( demoExt, sizeof( demoExt ), ".dm_%d", 2 );

	if ( uiInfo.demoCount ) {
		if ( uiInfo.demoCount > MAX_DEMOS ) {
			uiInfo.demoCount = MAX_DEMOS;
		}
		demoname = demolist;
		for ( i = 0; i < uiInfo.demoCount; i++ ) {
			len = strlen( demoname );
			if ( !Q_stricmp( demoname +  len - strlen( demoExt ), demoExt ) ) {
				demoname[len - strlen( demoExt )] = '\0';
			}
			Q_strupr( demoname );
			uiInfo.demoList[i] = String_Alloc( demoname );
			demoname += len + 1;
		}
	}
}

/*
===============
UI_StartSkirmish
===============
*/
static void UI_StartSkirmish( qboolean next ) {
}

void WM_setItemPic( char *name, const char *shader ) {
	menuDef_t *menu = Menu_GetFocused();
	itemDef_t *item;

	item = Menu_FindItemByName( menu, name );
	if ( item ) {
		item->window.background = DC->registerShaderNoMip( shader, 2 );
	}
}

void WM_setVisibility( char *name, qboolean show ) {
	menuDef_t *menu = Menu_GetFocused();
	itemDef_t *item;

	item = Menu_FindItemByName( menu, name );
	if ( item ) {
		if ( show ) {
			item->window.flags |= WINDOW_VISIBLE;
		} else {
			item->window.flags &= ~WINDOW_VISIBLE;
		}
	}
}

qboolean UI_CheckExecKey( int key ) {
	menuDef_t *menu = Menu_GetFocused();

	if ( g_editingField ) {
		return qtrue;
	}

	if ( key > 256 ) {
		return qfalse;
	}

	if ( !menu ) {
		if ( !trap_Cvar_VariableValue( "cl_bypassMouseInput" ) ) {
			trap_Cvar_Set( "cl_bypassMouseInput", "0" );
		}
		return qfalse;
	}

	if ( menu->onKey[key] ) {
		return qtrue;
	}

	return qfalse;
}

/*
==============
UI_Update
==============
*/
static void UI_Update( const char *name ) {
	int val = trap_Cvar_VariableValue( name );

	if ( Q_stricmp( name, "ui_SetName" ) == 0 ) {
		trap_Cvar_Set( "name", UI_Cvar_VariableString( "ui_Name" ) );
	} else if ( Q_stricmp( name, "ui_setRate" ) == 0 ) {
		float rate = trap_Cvar_VariableValue( "rate" );
		if ( rate >= 5000 ) {
			trap_Cvar_Set( "cl_maxpackets", "30" );
			trap_Cvar_Set( "cl_packetdup", "1" );
		} else if ( rate >= 4000 ) {
			trap_Cvar_Set( "cl_maxpackets", "15" );
			trap_Cvar_Set( "cl_packetdup", "2" );       // favor less prediction errors when there's packet loss
		} else {
			trap_Cvar_Set( "cl_maxpackets", "15" );
			trap_Cvar_Set( "cl_packetdup", "1" );       // favor lower bandwidth
		}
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
	} else if ( Q_stricmp( name, "r_lodbias" ) == 0 ) {
		switch ( val ) {
		case 0:
			trap_Cvar_SetValue( "r_subdivisions", 4 );
			break;
		case 1:
			trap_Cvar_SetValue( "r_subdivisions", 12 );
			break;
		case 2:
			trap_Cvar_SetValue( "r_subdivisions", 20 );
			break;
		}
	} else if ( Q_stricmp( name, "ui_mousePitch" ) == 0 ) {
		if ( val == 0 ) {
			trap_Cvar_SetValue( "m_pitch", 0.022f );
		} else {
			trap_Cvar_SetValue( "m_pitch", -0.022f );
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

/*
==============
UI_AddServerToFavoritesList

Adds a server to the favorites, reporting the result in ui_favorite_message.
==============
*/
static void UI_AddServerToFavoritesList( const char *name, const char *addr ) {
	int res;

	if ( !strlen( name ) ) {
		Com_Printf( "%s\n", UI_SafeTranslateString( "EXE_FAVORITENAMEEMPTY" ) );
		trap_Cvar_Set( "ui_favorite_message", "@EXE_FAVORITENAMEEMPTY" );
		return;
	}
	if ( !strlen( addr ) ) {
		Com_Printf( "%s\n", UI_SafeTranslateString( "EXE_FAVORITEADDRESSEMPTY" ) );
		trap_Cvar_Set( "ui_favorite_message", "@EXE_FAVORITEADDRESSEMPTY" );
		return;
	}

	res = trap_LAN_AddServer( AS_FAVORITES, name, addr );
	if ( res == 0 ) {
		// server already in the list
		Com_Printf( "%s\n", UI_SafeTranslateString( "EXE_FAVORITEINLIST" ) );
		trap_Cvar_Set( "ui_favorite_message", "@EXE_FAVORITEINLIST" );
	} else if ( res == -1 ) {
		// list full
		Com_Printf( "%s\n", UI_SafeTranslateString( "EXE_FAVORITELISTFULL" ) );
		trap_Cvar_Set( "ui_favorite_message", "@EXE_FAVORITELISTFULL" );
	} else if ( res == -2 ) {
		Com_Printf( "%s\n", UI_SafeTranslateString( "EXE_BADSERVERADDRESS" ) );
		trap_Cvar_Set( "ui_favorite_message", "@EXE_BADSERVERADDRESS" );
	} else {
		// successfully added
		Com_Printf( va( "%s\n", UI_SafeTranslateString( "EXE_FAVORITEADDED" ) ), addr );
		trap_Cvar_Set( "ui_favorite_message", "@EXE_FAVORITEADDED" );
	}
}

/*
===============
UI_UpdateDisplayServers

Rebuilds the display list when the source list changed size
===============
*/
static void UI_UpdateDisplayServers( void ) {
	int count;

	count = trap_LAN_GetServerCount( ui_netSource.integer );
	if ( uiInfo.serverStatus.numDisplayServersQueried != count ) {
		uiInfo.serverStatus.numDisplayServersQueried = count;
		if ( uiInfo.serverStatus.numDisplayServers ) {
			uiInfo.serverStatus.currentServer = -1;
			UI_BuildServerDisplayList( qtrue );
		}
	}
}

/*
==============
UI_RunMenuScript
==============
*/
static void UI_RunMenuScript( char **args ) {
	const char *name, *name2;
	char buff[1024];

	if ( String_Parse( args, &name ) ) {
		if ( Q_stricmp( name, "StartServer" ) == 0 ) {
			if ( !ui_dedicated.integer ) {
				int sv_punkbuster = trap_Cvar_VariableValue( "sv_punkbuster" );
				int cl_punkbuster = trap_Cvar_VariableValue( "cl_punkbuster" );

				// a listen server running PunkBuster needs the client side too
				if ( sv_punkbuster && !cl_punkbuster ) {
					Menus_OpenByName( "startpb_popmenu" );
					return;
				}
			}
			trap_Cvar_Set( "cg_thirdPerson", "0" );
			trap_Cvar_SetValue( "dedicated", Com_Clamp( 0, 2, ui_dedicated.integer ) );
			trap_Cvar_Set( "g_gametype", uiInfo.gameTypes[ui_netGameType.integer].gameType );

			trap_Cmd_ExecuteText( EXEC_APPEND, va( "wait ; wait ; map %s\n", uiInfo.mapList[ui_currentNetMap.integer].mapLoadName ) );
		} else if ( Q_stricmp( name, "resetDefaults" ) == 0 ) {
			trap_Cmd_ExecuteText( EXEC_NOW, "cvar_restart\n" );            // NERVE - SMF - changed order
			trap_Cmd_ExecuteText( EXEC_NOW, "exec default_mp.cfg\n" );
			trap_Cmd_ExecuteText( EXEC_NOW, "exec language.cfg\n" );       // NERVE - SMF
			trap_Cmd_ExecuteText( EXEC_NOW, "setRecommended\n" );     // NERVE - SMF
			Controls_SetDefaults();
			trap_Cvar_Set( "com_introPlayed", "1" );
			trap_Cvar_Set( "com_recommendedSet", "1" );                   // NERVE - SMF
			trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart\n" );
		} else if ( Q_stricmp( name, "getCDKey" ) == 0 ) {
		} else if ( Q_stricmp( name, "verifyCDKey" ) == 0 ) {
			char checksum[1024];
			buff[0] = '\0';
			Q_strcat( buff, 1024, UI_Cvar_VariableString( "cdkey1" ) );
			Q_strcat( buff, 1024, UI_Cvar_VariableString( "cdkey2" ) );
			Q_strcat( buff, 1024, UI_Cvar_VariableString( "cdkey3" ) );
			Q_strcat( buff, 1024, UI_Cvar_VariableString( "cdkey4" ) );
			checksum[0] = '\0';
			Q_strcat( checksum, 1024, UI_Cvar_VariableString( "cdkey5" ) );
			if ( trap_VerifyCDKey( buff, checksum ) ) {
				trap_Cvar_Set( "ui_cdkeyvalid", UI_SafeTranslateString( "EXE_CDKEYVALID" ) );
				trap_SetCDKey( buff, checksum );
			} else {
				trap_Cvar_Set( "ui_cdkeyvalid", UI_SafeTranslateString( "EXE_CDKEYINVALID" ) );
			}
		} else if ( Q_stricmp( name, "loadArenas" ) == 0 ) {
			UI_LoadArenas();
			UI_SelectCurrentGameType();
			UI_MapCountByGameType();
			Menu_SetFeederSelection( NULL, FEEDER_ALLMAPS, 0, "createserver_maps" );
			UI_SelectCurrentMap();
		} else if ( Q_stricmp( name, "saveControls" ) == 0 ) {
			Controls_SetConfig( qtrue );
		} else if ( Q_stricmp( name, "loadControls" ) == 0 ) {
			Controls_GetConfig();
		} else if ( Q_stricmp( name, "clearError" ) == 0 ) {
			trap_Cvar_Set( "com_errorMessage", "" );
		} else if ( Q_stricmp( name, "loadGameInfo" ) == 0 ) {
			UI_GetGameTypesList();
		} else if ( Q_stricmp( name, "resetScores" ) == 0 ) {
		} else if ( Q_stricmp( name, "RefreshServers" ) == 0 ) {
			UI_StartServerRefresh( qtrue );
			UI_BuildServerDisplayList( qtrue );
		} else if ( Q_stricmp( name, "RefreshFilter" ) == 0 ) {
			UI_StartServerRefresh( qfalse );
			UI_BuildServerDisplayList( qtrue );
		} else if ( Q_stricmp( name, "RunSPDemo" ) == 0 ) {
			if ( uiInfo.demoAvailable ) {
				trap_Cmd_ExecuteText( EXEC_APPEND, va( "demo %s_%s\n", uiInfo.mapList[ui_currentMap.integer].mapLoadName, uiInfo.gameTypes[ui_gameType.integer].gameType ) );
			}
		} else if ( Q_stricmp( name, "LoadDemos" ) == 0 ) {
			UI_LoadDemos();
		} else if ( Q_stricmp( name, "LoadMovies" ) == 0 ) {
			UI_LoadMovies();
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
		} else if ( Q_stricmp( name, "Quake3" ) == 0 ) {
			trap_Cvar_Set( "fs_game", "" );
			trap_Cmd_ExecuteText( EXEC_APPEND, "vid_restart;" );
		} else if ( Q_stricmp( name, "closeJoin" ) == 0 ) {
			if ( uiInfo.serverStatus.refreshActive ) {
				UI_StopServerRefresh();
				uiInfo.serverStatus.nextDisplayRefresh = 0;
				uiInfo.nextServerStatusRefresh = 0;
				uiInfo.nextFindPlayerRefresh = 0;
				UI_BuildServerDisplayList( qtrue );
			} else {
				Menus_CloseByName( "joinserver" );
				Menus_OpenByName( "main" );
			}
		} else if ( Q_stricmp( name, "StopRefresh" ) == 0 ) {
			UI_StopServerRefresh();
			uiInfo.serverStatus.nextDisplayRefresh = 0;
			uiInfo.nextServerStatusRefresh = 0;
			uiInfo.nextFindPlayerRefresh = 0;
		} else if ( Q_stricmp( name, "UpdateFilter" ) == 0 ) {
			if ( ui_netSource.integer == AS_LOCAL ) {
				UI_StartServerRefresh( qtrue );
			}
			UI_BuildServerDisplayList( qtrue );
			UI_FeederSelection( FEEDER_SERVERS, 0 );
		} else if ( Q_stricmp( name, "ServerStatus" ) == 0 ) {
			UI_UpdateDisplayServers();
			if ( uiInfo.serverStatus.currentServer >= 0 && uiInfo.serverStatus.currentServer < uiInfo.serverStatus.numDisplayServers ) {
				trap_LAN_GetServerAddressString( ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.serverStatus.currentServer], uiInfo.serverStatusAddress, sizeof( uiInfo.serverStatusAddress ) );
				UI_BuildServerStatus( qtrue );
			}
		} else if ( Q_stricmp( name, "FoundPlayerServerStatus" ) == 0 ) {
			Q_strncpyz( uiInfo.serverStatusAddress, uiInfo.foundPlayerServerAddresses[uiInfo.currentFoundPlayerServer], sizeof( uiInfo.serverStatusAddress ) );
			UI_BuildServerStatus( qtrue );
			Menu_SetFeederSelection( NULL, FEEDER_FINDPLAYER, 0, NULL );
		} else if ( Q_stricmp( name, "FindPlayer" ) == 0 ) {
			UI_BuildFindPlayerList( qtrue );
			// clear the displayed server status info
			uiInfo.serverStatusInfo.numLines = 0;
			Menu_SetFeederSelection( NULL, FEEDER_FINDPLAYER, 0, NULL );
		} else if ( Q_stricmp( name, "JoinServer" ) == 0 ) {
			trap_Cvar_Set( "cg_thirdPerson", "0" );
			UI_UpdateDisplayServers();
			if ( uiInfo.serverStatus.currentServer >= 0 && uiInfo.serverStatus.currentServer < uiInfo.serverStatus.numDisplayServers ) {
				// joining a PunkBuster server needs PunkBuster enabled
				if ( trap_LAN_GetServerPunkBuster( ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.serverStatus.currentServer] ) == 1
					 && !(int)trap_Cvar_VariableValue( "cl_punkbuster" ) ) {
					Menus_OpenByName( "joinpb_popmenu" );
				} else {
					trap_LAN_GetServerAddressString( ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.serverStatus.currentServer], buff, 1024 );
					trap_Cmd_ExecuteText( EXEC_APPEND, va( "connect %s\n", buff ) );
				}
			}
		} else if ( Q_stricmp( name, "FoundPlayerJoinServer" ) == 0 ) {
			if ( uiInfo.currentFoundPlayerServer >= 0 && uiInfo.currentFoundPlayerServer < uiInfo.numFoundPlayerServers ) {
				trap_Cmd_ExecuteText( EXEC_APPEND, va( "connect %s\n", uiInfo.foundPlayerServerAddresses[uiInfo.currentFoundPlayerServer] ) );
			}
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
		} else if ( Q_stricmp( name, "ServerSort" ) == 0 ) {
			int sortColumn;
			if ( Int_Parse( args, &sortColumn ) ) {
				// if same column we're already sorting on then flip the direction
				if ( sortColumn == uiInfo.serverStatus.sortKey ) {
					uiInfo.serverStatus.sortDir = !uiInfo.serverStatus.sortDir;
				}
				// make sure we sort again
				UI_ServersSort( sortColumn, qtrue );
			}
		} else if ( Q_stricmp( name, "nextSkirmish" ) == 0 ) {
			UI_StartSkirmish( qtrue );
		} else if ( Q_stricmp( name, "SkirmishStart" ) == 0 ) {
			UI_StartSkirmish( qfalse );
		} else if ( Q_stricmp( name, "closeingame" ) == 0 ) {
			trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
			trap_Key_ClearStates();
			trap_Cvar_Set( "cl_paused", "0" );
			Menus_CloseAll();
		} else if ( Q_stricmp( name, "voteTypeMap" ) == 0 ) {
			trap_Cmd_ExecuteText( EXEC_APPEND, va( "callvote typemap %s %s\n", uiInfo.gameTypes[ui_netGameType.integer].gameType, uiInfo.mapList[ui_currentNetMap.integer].mapLoadName ) );
		} else if ( Q_stricmp( name, "voteMap" ) == 0 ) {
			if ( ui_currentNetMap.integer >= 0 && ui_currentNetMap.integer < uiInfo.mapCount ) {
				trap_Cmd_ExecuteText( EXEC_APPEND, va( "callvote map %s\n", uiInfo.mapList[ui_currentNetMap.integer].mapLoadName ) );
			}
		} else if ( Q_stricmp( name, "voteKick" ) == 0 ) {
			if ( uiInfo.playerIndex >= 0 && uiInfo.playerIndex < uiInfo.playerCount ) {
				trap_Cmd_ExecuteText( EXEC_APPEND, va( "callvote kick \"%s\"\n", uiInfo.playerNames[uiInfo.playerIndex] ) );
			}
		} else if ( Q_stricmp( name, "voteTempBan" ) == 0 ) {
			if ( uiInfo.playerIndex >= 0 && uiInfo.playerIndex < uiInfo.playerCount ) {
				trap_Cmd_ExecuteText( EXEC_APPEND, va( "callvote tempBanUser \"%s\"\n", uiInfo.playerNames[uiInfo.playerIndex] ) );
			}
		} else if ( Q_stricmp( name, "voteGame" ) == 0 ) {
			trap_Cmd_ExecuteText( EXEC_APPEND, va( "callvote g_gametype %s\n", uiInfo.gameTypes[ui_netGameType.integer].gameType ) );
		} else if ( Q_stricmp( name, "addFavorite" ) == 0 ) {
			if ( ui_netSource.integer != AS_FAVORITES ) {
				char name[MAX_NAME_LENGTH];
				char addr[MAX_NAME_LENGTH];

				name[0] = addr[0] = '\0';
				UI_UpdateDisplayServers();
				if ( uiInfo.serverStatus.currentServer >= 0 && uiInfo.serverStatus.currentServer < uiInfo.serverStatus.numDisplayServers ) {
					trap_LAN_GetServerInfo( ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.serverStatus.currentServer], buff, MAX_STRING_CHARS );
					Q_strncpyz( name,    Info_ValueForKey( buff, "hostname" ), MAX_NAME_LENGTH );
					Q_strncpyz( addr,    Info_ValueForKey( buff, "addr" ), MAX_NAME_LENGTH );
				}
				UI_AddServerToFavoritesList( name, addr );
			}
		} else if ( Q_stricmp( name, "deleteFavorite" ) == 0 ) {
			if ( ui_netSource.integer == AS_FAVORITES
				 && uiInfo.serverStatus.currentServer >= 0 && uiInfo.serverStatus.currentServer < uiInfo.serverStatus.numDisplayServers ) {
				char addr[MAX_NAME_LENGTH];
				UI_UpdateDisplayServers();
				trap_LAN_GetServerInfo( ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.serverStatus.currentServer], buff, MAX_STRING_CHARS );
				addr[0] = '\0';
				Q_strncpyz( addr,    Info_ValueForKey( buff, "addr" ), MAX_NAME_LENGTH );
				if ( strlen( addr ) > 0 ) {
					trap_LAN_RemoveServer( AS_FAVORITES, addr );
				}
			}
		} else if ( Q_stricmp( name, "createFavorite" ) == 0 ) {
			if ( ui_netSource.integer == AS_FAVORITES ) {
				char name[MAX_NAME_LENGTH];
				char addr[MAX_NAME_LENGTH];

				name[0] = addr[0] = '\0';
				Q_strncpyz( name,    UI_Cvar_VariableString( "ui_favoriteName" ), MAX_NAME_LENGTH );
				Q_strncpyz( addr,    UI_Cvar_VariableString( "ui_favoriteAddress" ), MAX_NAME_LENGTH );
				UI_AddServerToFavoritesList( name, addr );
			}
		} else if ( Q_stricmp( name, "orders" ) == 0 ) {
			const char *orders;
			if ( String_Parse( args, &orders ) ) {
				int selectedPlayer = trap_Cvar_VariableValue( "cg_selectedPlayer" );
				if ( selectedPlayer < uiInfo.myTeamCount ) {
					strcpy( buff, orders );
					trap_Cmd_ExecuteText( EXEC_APPEND, va( buff, uiInfo.teamClientNums[selectedPlayer] ) );
					trap_Cmd_ExecuteText( EXEC_APPEND, "\n" );
				} else {
					int i;
					for ( i = 0; i < uiInfo.myTeamCount; i++ ) {
						if ( Q_stricmp( UI_Cvar_VariableString( "name" ), uiInfo.teamNames[i] ) == 0 ) {
							continue;
						}
						strcpy( buff, orders );
						trap_Cmd_ExecuteText( EXEC_APPEND, va( buff, uiInfo.teamNames[i] ) );
						trap_Cmd_ExecuteText( EXEC_APPEND, "\n" );
					}
				}
				trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
				trap_Key_ClearStates();
				trap_Cvar_Set( "cl_paused", "0" );
				Menus_CloseAll();
			}
		} else if ( Q_stricmp( name, "voiceOrdersTeam" ) == 0 ) {
			const char *orders;
			if ( String_Parse( args, &orders ) ) {
				int selectedPlayer = trap_Cvar_VariableValue( "cg_selectedPlayer" );
				if ( selectedPlayer == uiInfo.myTeamCount ) {
					trap_Cmd_ExecuteText( EXEC_APPEND, orders );
					trap_Cmd_ExecuteText( EXEC_APPEND, "\n" );
				}
				trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
				trap_Key_ClearStates();
				trap_Cvar_Set( "cl_paused", "0" );
				Menus_CloseAll();
			}
		} else if ( Q_stricmp( name, "voiceOrders" ) == 0 ) {
			const char *orders;
			if ( String_Parse( args, &orders ) ) {
				int selectedPlayer = trap_Cvar_VariableValue( "cg_selectedPlayer" );
				if ( selectedPlayer < uiInfo.myTeamCount ) {
					strcpy( buff, orders );
					trap_Cmd_ExecuteText( EXEC_APPEND, va( buff, uiInfo.teamClientNums[selectedPlayer] ) );
					trap_Cmd_ExecuteText( EXEC_APPEND, "\n" );
				}
				trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );
				trap_Key_ClearStates();
				trap_Cvar_Set( "cl_paused", "0" );
				Menus_CloseAll();
			}
		} else if ( Q_stricmp( name, "update" ) == 0 ) {
			if ( String_Parse( args, &name2 ) ) {
				UI_Update( name2 );
			}
			// NERVE - SMF
		} else if ( Q_stricmp( name, "showSpecScores" ) == 0 ) {
			if ( atoi( UI_Cvar_VariableString( "ui_isSpectator" ) ) ) {
				trap_Cmd_ExecuteText( EXEC_APPEND, "+scores\n" );
			}
		} else if ( Q_stricmp( name, "setPbClStatus" ) == 0 ) {
			int status;
			if ( Int_Parse( args, &status ) ) {
				trap_SetPbClStatus( status );
			}
		} else if ( Q_stricmp( name, "startSingleplayer" ) == 0 ) {
			trap_Cmd_ExecuteText( EXEC_APPEND, "startSingleplayer\n" );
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

static void UI_GetTeamColor( vec4_t *color ) {
}

/*
==================
UI_SelectCurrentGameType

Points ui_netGameType at the g_gametype the server is running.
==================
*/
static void UI_SelectCurrentGameType( void ) {
	char gametype[MAX_STRING_CHARS];
	int i;

	trap_Cvar_VariableStringBuffer( "g_gametype", gametype, sizeof( gametype ) );
	for ( i = 0; i < uiInfo.numGameTypes; i++ ) {
		if ( !Q_stricmp( gametype, uiInfo.gameTypes[i].gameType ) ) {
			trap_Cvar_Set( "ui_netGameType", va( "%d", i ) );
			trap_Cvar_Set( "ui_netGameTypeName", uiInfo.gameTypes[i].gameType );
			return;
		}
	}
}

/*
==================
UI_MapCountByGameType
==================
*/
static int UI_MapCountByGameType( void ) {
	int i, c, game;
	c = 0;
	game = ui_netGameType.integer;

	for ( i = 0; i < uiInfo.mapCount; i++ ) {
		uiInfo.mapList[i].active = qfalse;
		if ( uiInfo.mapList[i].typeBits & ( 1 << game ) ) {
			c++;
			uiInfo.mapList[i].active = qtrue;
		}
	}
	return c;
}

/*
==================
UI_SelectCurrentMap

In game, moves the map feeder onto the map the server is running.
==================
*/
static void UI_SelectCurrentMap( void ) {
	uiClientState_t cs;
	char info[MAX_INFO_STRING];
	char mapname[64];
	int i, c;

	trap_GetClientState( &cs );
	if ( cs.connState != CA_ACTIVE ) {
		return;
	}

	info[0] = '\0';
	if ( !trap_GetConfigString( CS_SERVERINFO, info, sizeof( info ) ) ) {
		return;
	}
	strcpy( mapname, Info_ValueForKey( info, "mapname" ) );

	c = 0;
	for ( i = 0; i < uiInfo.mapCount; i++ ) {
		if ( uiInfo.mapList[i].active ) {
			if ( !Q_stricmp( mapname, uiInfo.mapList[i].mapName ) ) {
				Menu_SetFeederSelection( NULL, FEEDER_ALLMAPS, c, NULL );
				return;
			}
			c++;
		}
	}
}

/*
==================
UI_InsertServerIntoDisplayList
==================
*/
static void UI_InsertServerIntoDisplayList( int num, int position ) {
	int i;

	if ( position < 0 || position > uiInfo.serverStatus.numDisplayServers ) {
		return;
	}
	// keep the selection on the same server
	if ( position <= uiInfo.serverStatus.currentServer ) {
		uiInfo.serverStatus.currentServer++;
	}
	//
	uiInfo.serverStatus.numDisplayServers++;
	for ( i = uiInfo.serverStatus.numDisplayServers; i > position; i-- ) {
		uiInfo.serverStatus.displayServers[i] = uiInfo.serverStatus.displayServers[i - 1];
	}
	uiInfo.serverStatus.displayServers[position] = num;
}

/*
==================
UI_RemoveServerFromDisplayList
==================
*/
static void UI_RemoveServerFromDisplayList( int num ) {
	int i, j;

	for ( i = 0; i < uiInfo.serverStatus.numDisplayServers; i++ ) {
		if ( uiInfo.serverStatus.displayServers[i] == num ) {
			uiInfo.serverStatus.numDisplayServers--;
			for ( j = i; j < uiInfo.serverStatus.numDisplayServers; j++ ) {
				uiInfo.serverStatus.displayServers[j] = uiInfo.serverStatus.displayServers[j + 1];
			}
			return;
		}
	}
}

/*
==================
UI_BinaryServerInsertion
==================
*/
static void UI_BinaryServerInsertion( int num ) {
	int mid, offset, res, len;

	// use binary search to insert server
	len = uiInfo.serverStatus.numDisplayServers;
	mid = len;
	offset = 0;
	res = 0;
	while ( mid > 0 ) {
		mid = len >> 1;
		//
		res = trap_LAN_CompareServers( ui_netSource.integer, uiInfo.serverStatus.sortKey,
									   uiInfo.serverStatus.sortDir, num, uiInfo.serverStatus.displayServers[offset + mid] );
		// if equal
		if ( res == 0 ) {
			UI_InsertServerIntoDisplayList( num, offset + mid );
			return;
		}
		// if larger
		else if ( res > 0 ) {
			offset += mid;
			len -= mid;
		}
		// if smaller
		else {
			len -= mid;
		}
	}
	if ( res > 0 ) {
		offset++;
	}
	UI_InsertServerIntoDisplayList( num, offset );
}

/*
==================
UI_ClearDisplayedServers
==================
*/
static void UI_ClearDisplayedServers( void ) {
	// clear number of displayed servers
	uiInfo.serverStatus.numDisplayServers = 0;
	uiInfo.serverStatus.numPlayersOnServers = 0;
	uiInfo.serverStatus.numDisplayServersQueried = trap_LAN_GetServerCount( ui_netSource.integer );
}

/*
==================
UI_BuildServerDisplayList
==================
*/
static void UI_BuildServerDisplayList( qboolean force ) {
	int i, count, clients, maxClients, ping, len, hardware;
	char info[MAX_STRING_CHARS];
	//qboolean startRefresh = qtrue; // TTimo: unused
	static int numinvisible;

	if ( !( force || uiInfo.uiDC.realTime > uiInfo.serverStatus.nextDisplayRefresh ) ) {
		return;
	}
	// if we shouldn't reset
	if ( force == 2 ) {
		force = 0;
	}

	// do motd updates here too
	trap_Cvar_VariableStringBuffer( "cl_motdString", uiInfo.serverStatus.motd, sizeof( uiInfo.serverStatus.motd ) );
	len = strlen( uiInfo.serverStatus.motd );
	if ( len == 0 ) {
		strcpy( uiInfo.serverStatus.motd, va( "%s - %s", UI_SafeTranslateString( "EXE_COD_MULTIPLAYER" ), "1.5" ) );
		len = strlen( uiInfo.serverStatus.motd );
	}
	if ( len != uiInfo.serverStatus.motdLen ) {
		uiInfo.serverStatus.motdLen = len;
		uiInfo.serverStatus.motdWidth = -1;
	}

	if ( force ) {
		numinvisible = 0;
		UI_ClearDisplayedServers();
		// set list box index to zero
		if ( uiInfo.serverStatus.currentServer >= 0 ) {
			Menu_SetFeederSelection( NULL, FEEDER_SERVERS, 0, NULL );
		}
		// mark all servers as visible so we store ping updates for them
		trap_LAN_MarkServerDirty( ui_netSource.integer, -1, qtrue );
	}

	// get the server count (comes from the master)
	count = trap_LAN_GetServerCount( ui_netSource.integer );
	if ( trap_LAN_WaitServerResponse( ui_netSource.integer ) || ( ui_netSource.integer == AS_LOCAL && count == 0 ) ) {
		// still waiting on a response from the master
		UI_ClearDisplayedServers();
		uiInfo.serverStatus.nextDisplayRefresh = uiInfo.uiDC.realTime + 500;
		return;
	}

	for ( i = 0; i < count; i++ ) {
		// if we already got info for this server
		if ( !trap_LAN_ServerIsDirty( ui_netSource.integer, i ) ) {
			continue;
		}
		// get the ping for this server
		ping = trap_LAN_GetServerPing( ui_netSource.integer, i );
		if ( ping > 0 || ui_netSource.integer == AS_FAVORITES ) {
			trap_LAN_GetServerInfo( ui_netSource.integer, i, info, MAX_STRING_CHARS );

			clients = atoi( Info_ValueForKey( info, "clients" ) );
			uiInfo.serverStatus.numPlayersOnServers += clients;

			if ( !Q_stricmpn( Info_ValueForKey( info, "addr" ), "000.000.000.000", 15 ) ) {
				trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
				continue;
			}

			if ( ui_browserShowEmpty.integer == 0 ) {
				if ( clients == 0 ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_browserShowFull.integer == 0 ) {
				maxClients = atoi( Info_ValueForKey( info, "sv_maxclients" ) );
				if ( clients == maxClients ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_browserShowPassword.integer == 0 ) {
				if ( atoi( Info_ValueForKey( info, "pswrd" ) ) ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_browserShowNoPassword.integer == 0 ) {
				if ( !atoi( Info_ValueForKey( info, "pswrd" ) ) ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_browserShowPure.integer ) {
				if ( !atoi( Info_ValueForKey( info, "pure" ) ) ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_browserShowDedicated.integer ) {
				hardware = atoi( Info_ValueForKey( info, "hw" ) );
				if ( hardware != SERVER_HARDWARE_LINUX_DEDICATED && hardware != SERVER_HARDWARE_WIN_DEDICATED
					 && hardware != SERVER_HARDWARE_MAC_DEDICATED ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_browserMod.integer >= 0 ) {
				if ( atoi( Info_ValueForKey( info, "mod" ) ) != ui_browserMod.integer ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_browserFriendlyfire.integer >= 0 ) {
				if ( atoi( Info_ValueForKey( info, "ff" ) ) != ui_browserFriendlyfire.integer ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_browserKillcam.integer >= 0 ) {
				if ( atoi( Info_ValueForKey( info, "kc" ) ) != ui_browserKillcam.integer ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_browserTimeoutsAllowed.integer >= 0 ) {
				if ( atoi( Info_ValueForKey( info, "timeoutsallowed" ) ) != ui_browserTimeoutsAllowed.integer ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_browserShowPunkBuster.integer >= 0 ) {
				if ( atoi( Info_ValueForKey( info, "pb" ) ) != ui_browserShowPunkBuster.integer ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( uiInfo.joinGameTypes[ui_joinGameType.integer].gtEnum[0] ) {
				if ( Q_stricmp( Info_ValueForKey( info, "gametype" ), uiInfo.joinGameTypes[ui_joinGameType.integer].gameType ) != 0 ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}

			if ( ui_serverFilterType.integer > 0 ) {
				if ( Q_stricmp( Info_ValueForKey( info, "game" ), serverFilters[ui_serverFilterType.integer].basedir ) != 0 ) {
					trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
					continue;
				}
			}
			// make sure we never add a favorite server twice
			if ( ui_netSource.integer == AS_FAVORITES ) {
				UI_RemoveServerFromDisplayList( i );
			}
			// insert the server into the list
			UI_BinaryServerInsertion( i );
			// done with this server
			if ( ping > 0 ) {
				trap_LAN_MarkServerDirty( ui_netSource.integer, i, qfalse );
				numinvisible++;
			}
		}
	}

	uiInfo.serverStatus.refreshtime = uiInfo.uiDC.realTime;
}

// isBoolean values are shown as yes / no
typedef struct {
	char *name, *altName;
	int isBoolean;
} serverStatusCvar_t;

serverStatusCvar_t serverStatusCvars[] = {
	{"sv_hostname", "@EXE_SV_INFO_SERVERNAME", 0},
	{"address", "@EXE_SV_INFO_ADDRESS", 0},
	{"pswrd", "@EXE_SV_INFO_PASSWORD", 1},
	{"gamename", "@EXE_SV_INFO_GAMENAME", 0},
	{"g_gametype", "@EXE_SV_INFO_GAMETYPE", 0},
	{"sv_pure", "@EXE_SV_INFO_PURE", 1},
	{"mapname", "@EXE_SV_INFO_MAP", 0},
	{"shortversion", "@EXE_SV_INFO_VERSION", 0},
	{"protocol", "@EXE_SV_INFO_PROTOCOL", 0},
	{"sv_maxping", "@EXE_SV_INFO_MAXPING", 0},
	{"sv_minping", "@EXE_SV_INFO_MINPING", 0},
	{"sv_maxrate", "@EXE_SV_INFO_MAXRATE", 0},
	{"sv_floodprotect", "@EXE_SV_INFO_FLOODPROTECT", 1},
	{"sv_allowanonymous", "@EXE_SV_INFO_ALLOWANON", 0},
	{"sv_maxclients", "@EXE_SV_INFO_MAXCLIENTS", 0},
	{"sv_privateclients", "@EXE_SV_INFO_PRIVATECLIENTS", 0},
	{"scr_friendlyFire", "@EXE_SV_INFO_FRIENDLY_FIRE", 0},
	{"fs_game", "@EXE_SV_INFO_MOD", 0},
	{"mod", "@MENU_MODS", 1},
	{"scr_killcam", "@EXE_SV_INFO_KILLCAM", 1},
	{"sv_punkbuster", "@PATCH_1_3_PUNKBUSTER", 1},
	{"g_timeoutsallowed", "@PATCH_1_5_SV_INFO_TIMEOUTSALLOWED", 0},
	{NULL, NULL, 0}
};

/*
==================
UI_SortServerStatusInfo
==================
*/
static void UI_SortServerStatusInfo( serverStatusInfo_t *info ) {
	int i, j, index;
	char *tmp1, *tmp2;

	// FIXME: if "gamename" == "baseq3" or "missionpack" then
	// replace the gametype number by FFA, CTF etc.
	//
	index = 0;
	for ( i = 0; serverStatusCvars[i].name; i++ ) {
		for ( j = 0; j < info->numLines; j++ ) {
			if ( !info->lines[j][1] || info->lines[j][1][0] ) {
				continue;
			}
			if ( !Q_stricmp( serverStatusCvars[i].name, info->lines[j][0] ) ) {
				// swap lines
				tmp1 = info->lines[index][0];
				tmp2 = info->lines[index][3];
				info->lines[index][0] = info->lines[j][0];
				info->lines[index][3] = info->lines[j][3];
				info->lines[j][0] = tmp1;
				info->lines[j][3] = tmp2;
				//
				if ( strlen( serverStatusCvars[i].altName ) ) {
					info->lines[index][0] = serverStatusCvars[i].altName;
				}
				if ( serverStatusCvars[i].isBoolean == 1 ) {
					if ( atoi( info->lines[index][3] ) ) {
						info->lines[index][3] = "@EXE_YES";
					} else {
						info->lines[index][3] = "@EXE_NO";
					}
				}
				index++;
			}
		}
	}
}

/*
==================
UI_GetServerStatusInfo
==================
*/
static int UI_GetServerStatusInfo( const char *serverAddress, serverStatusInfo_t *info ) {
	char *p, *score, *ping, *name;
	int i, len;

	if ( !info ) {
		trap_LAN_ServerStatus( serverAddress, NULL, 0 );
		return qfalse;
	}
	memset( info, 0, sizeof( *info ) );
	if ( trap_LAN_ServerStatus( serverAddress, info->text, sizeof( info->text ) ) ) {
		Q_strncpyz( info->address, serverAddress, sizeof( info->address ) );
		p = info->text;
		info->numLines = 0;
		info->lines[info->numLines][0] = "address";
		info->lines[info->numLines][1] = "";
		info->lines[info->numLines][2] = "";
		info->lines[info->numLines][3] = info->address;
		info->numLines++;
		// get the cvars
		while ( p && *p ) {
			p = strchr( p, '\\' );
			if ( !p ) {
				break;
			}
			*p++ = '\0';
			if ( *p == '\\' ) {
				break;
			}
			info->lines[info->numLines][0] = p;
			info->lines[info->numLines][1] = "";
			info->lines[info->numLines][2] = "";
			p = strchr( p, '\\' );
			if ( !p ) {
				break;
			}
			*p++ = '\0';
			info->lines[info->numLines][3] = p;

			info->numLines++;
			if ( info->numLines >= MAX_SERVERSTATUS_LINES ) {
				break;
			}
		}
		// get the player list
		if ( info->numLines < MAX_SERVERSTATUS_LINES - 3 ) {
			// empty line
			info->lines[info->numLines][0] = "";
			info->lines[info->numLines][1] = "";
			info->lines[info->numLines][2] = "";
			info->lines[info->numLines][3] = "";
			info->numLines++;
			// header
			info->lines[info->numLines][0] = "@EXE_SV_INFO_NUM";
			info->lines[info->numLines][1] = "@EXE_SV_INFO_SCORE";
			info->lines[info->numLines][2] = "@EXE_SV_INFO_PING";
			info->lines[info->numLines][3] = "@EXE_SV_INFO_NAME";
			info->numLines++;
			// parse players
			i = 0;
			len = 0;
			while ( p && *p ) {
				if ( *p == '\\' ) {
					*p++ = '\0';
				}
				if ( !p ) {
					break;
				}
				score = p;
				p = strchr( p, ' ' );
				if ( !p ) {
					break;
				}
				*p++ = '\0';
				ping = p;
				p = strchr( p, ' ' );
				if ( !p ) {
					break;
				}
				*p++ = '\0';
				name = p;
				Com_sprintf( &info->pings[len], sizeof( info->pings ) - len, "%d", i );
				info->lines[info->numLines][0] = &info->pings[len];
				len += strlen( &info->pings[len] ) + 1;
				info->lines[info->numLines][1] = score;
				info->lines[info->numLines][2] = ping;
				info->lines[info->numLines][3] = name;
				info->numLines++;
				if ( info->numLines >= MAX_SERVERSTATUS_LINES ) {
					break;
				}
				p = strchr( p, '\\' );
				if ( !p ) {
					break;
				}
				*p++ = '\0';
				//
				i++;
			}
		}
		UI_SortServerStatusInfo( info );
		return qtrue;
	}
	return qfalse;
}

/*
==================
stristr
==================
*/
static char *stristr( char *str, char *charset ) {
	int i;

	while ( *str ) {
		for ( i = 0; charset[i] && str[i]; i++ ) {
			if ( toupper( charset[i] ) != toupper( str[i] ) ) {
				break;
			}
		}
		if ( !charset[i] ) {
			return str;
		}
		str++;
	}
	return NULL;
}

/*
==================
UI_BuildFindPlayerList
==================
*/
static void UI_BuildFindPlayerList( qboolean force ) {
	static int numFound, numTimeOuts;
	int i, j, resend;
	serverStatusInfo_t info;
	char name[MAX_NAME_LENGTH + 2];
	char infoString[MAX_STRING_CHARS];

	if ( !force ) {
		if ( !uiInfo.nextFindPlayerRefresh || uiInfo.nextFindPlayerRefresh > uiInfo.uiDC.realTime ) {
			return;
		}
	} else {
		memset( &uiInfo.pendingServerStatus, 0, sizeof( uiInfo.pendingServerStatus ) );
		uiInfo.numFoundPlayerServers = 0;
		uiInfo.currentFoundPlayerServer = 0;
		trap_Cvar_VariableStringBuffer( "ui_findPlayer", uiInfo.findPlayerName, sizeof( uiInfo.findPlayerName ) );
		Q_CleanStr( uiInfo.findPlayerName );
		// should have a string of some length
		if ( !strlen( uiInfo.findPlayerName ) ) {
			uiInfo.nextFindPlayerRefresh = 0;
			return;
		}
		// set resend time
		resend = ui_serverStatusTimeOut.integer / 2 - 10;
		if ( resend < 50 ) {
			resend = 50;
		}
		trap_Cvar_Set( "cl_serverStatusResendTime", va( "%d", resend ) );
		// reset all server status requests
		trap_LAN_ServerStatus( NULL, NULL, 0 );
		//
		uiInfo.numFoundPlayerServers = 1;
		Com_sprintf( uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers - 1],
					 sizeof( uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers - 1] ),
					 "searching %d...", uiInfo.pendingServerStatus.num );
		numFound = 0;
		numTimeOuts++;
	}
	UI_UpdateDisplayServers();
	for ( i = 0; i < MAX_SERVERSTATUSREQUESTS; i++ ) {
		// if this pending server is valid
		if ( uiInfo.pendingServerStatus.server[i].valid ) {
			// try to get the server status for this server
			if ( UI_GetServerStatusInfo( uiInfo.pendingServerStatus.server[i].adrstr, &info ) ) {
				//
				numFound++;
				// parse through the server status lines
				for ( j = 0; j < info.numLines; j++ ) {
					// should have ping info
					if ( !info.lines[j][2] || !info.lines[j][2][0] ) {
						continue;
					}
					// clean string first
					Q_strncpyz( name, info.lines[j][3], sizeof( name ) );
					Q_CleanStr( name );
					// if the player name is a substring
					if ( stristr( name, uiInfo.findPlayerName ) ) {
						// add to found server list if we have space (always leave space for a line with the number found)
						if ( uiInfo.numFoundPlayerServers < MAX_FOUNDPLAYER_SERVERS - 1 ) {
							//
							Q_strncpyz( uiInfo.foundPlayerServerAddresses[uiInfo.numFoundPlayerServers - 1],
										uiInfo.pendingServerStatus.server[i].adrstr,
										sizeof( uiInfo.foundPlayerServerAddresses[0] ) );
							Q_strncpyz( uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers - 1],
										uiInfo.pendingServerStatus.server[i].name,
										sizeof( uiInfo.foundPlayerServerNames[0] ) );
							uiInfo.numFoundPlayerServers++;
						} else {
							// can't add any more so we're done
							uiInfo.pendingServerStatus.num = uiInfo.serverStatus.numDisplayServers;
						}
					}
				}
				Com_sprintf( uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers - 1],
							 sizeof( uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers - 1] ),
							 "searching %d/%d...", uiInfo.pendingServerStatus.num, numFound );
				// retrieved the server status so reuse this spot
				uiInfo.pendingServerStatus.server[i].valid = qfalse;
			}
		}
		// if empty pending slot or timed out
		if ( !uiInfo.pendingServerStatus.server[i].valid ||
			 uiInfo.pendingServerStatus.server[i].startTime < uiInfo.uiDC.realTime - ui_serverStatusTimeOut.integer ) {
			if ( uiInfo.pendingServerStatus.server[i].valid ) {
				numTimeOuts++;
			}
			// reset server status request for this address
			UI_GetServerStatusInfo( uiInfo.pendingServerStatus.server[i].adrstr, NULL );
			// reuse pending slot
			uiInfo.pendingServerStatus.server[i].valid = qfalse;
			UI_UpdateDisplayServers();
			// if we didn't try to get the status of all servers in the main browser yet
			if ( uiInfo.pendingServerStatus.num < uiInfo.serverStatus.numDisplayServers ) {
				uiInfo.pendingServerStatus.server[i].startTime = uiInfo.uiDC.realTime;
				trap_LAN_GetServerAddressString( ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.pendingServerStatus.num],
												 uiInfo.pendingServerStatus.server[i].adrstr, sizeof( uiInfo.pendingServerStatus.server[i].adrstr ) );
				trap_LAN_GetServerInfo( ui_netSource.integer, uiInfo.serverStatus.displayServers[uiInfo.pendingServerStatus.num], infoString, sizeof( infoString ) );
				Q_strncpyz( uiInfo.pendingServerStatus.server[i].name, Info_ValueForKey( infoString, "hostname" ), sizeof( uiInfo.pendingServerStatus.server[0].name ) );
				uiInfo.pendingServerStatus.server[i].valid = qtrue;
				uiInfo.pendingServerStatus.num++;
				Com_sprintf( uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers - 1],
							 sizeof( uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers - 1] ),
							 "searching %d/%d...", uiInfo.pendingServerStatus.num, numFound );
			}
		}
	}
	for ( i = 0; i < MAX_SERVERSTATUSREQUESTS; i++ ) {
		if ( uiInfo.pendingServerStatus.server[i].valid ) {
			break;
		}
	}
	// if still trying to retrieve server status info
	if ( i < MAX_SERVERSTATUSREQUESTS ) {
		uiInfo.nextFindPlayerRefresh = uiInfo.uiDC.realTime + 25;
	} else {
		// add a line that shows the number of servers found
		if ( !uiInfo.numFoundPlayerServers ) {
			Com_sprintf( uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers - 1], sizeof( uiInfo.foundPlayerServerAddresses[0] ), "no servers found" );
		} else {
			Com_sprintf( uiInfo.foundPlayerServerNames[uiInfo.numFoundPlayerServers - 1], sizeof( uiInfo.foundPlayerServerAddresses[0] ),
						 "%d server%s found with player %s", uiInfo.numFoundPlayerServers - 1,
						 uiInfo.numFoundPlayerServers == 2 ? "" : "s", uiInfo.findPlayerName );
		}
		uiInfo.nextFindPlayerRefresh = 0;
		// show the server status info for the selected server
		UI_FeederSelection( FEEDER_FINDPLAYER, uiInfo.currentFoundPlayerServer );
	}
}

/*
==================
UI_BuildServerStatus
==================
*/
static void UI_BuildServerStatus( qboolean force ) {
	if ( uiInfo.nextFindPlayerRefresh ) {
		return;
	}
	if ( !force ) {
		if ( !uiInfo.nextServerStatusRefresh || uiInfo.nextServerStatusRefresh > uiInfo.uiDC.realTime ) {
			return;
		}
	} else {
		Menu_SetFeederSelection( NULL, FEEDER_SERVERSTATUS, 0, NULL );
		uiInfo.serverStatusInfo.numLines = 0;
		// reset all server status requests
		trap_LAN_ServerStatus( NULL, NULL, 0 );
	}
	UI_UpdateDisplayServers();
	if ( uiInfo.serverStatus.currentServer < 0 || uiInfo.serverStatus.currentServer > uiInfo.serverStatus.numDisplayServers || uiInfo.serverStatus.numDisplayServers == 0 ) {
		return;
	}
	if ( UI_GetServerStatusInfo( uiInfo.serverStatusAddress, &uiInfo.serverStatusInfo ) ) {
		uiInfo.nextServerStatusRefresh = 0;
		UI_GetServerStatusInfo( uiInfo.serverStatusAddress, NULL );
	} else {
		uiInfo.nextServerStatusRefresh = uiInfo.uiDC.realTime + 500;
	}
}

/*
==================
UI_FeederCount
==================
*/
static int UI_FeederCount( float feederID ) {
	if ( feederID == FEEDER_HEADS ) {
		return uiInfo.characterCount;
	} else if ( feederID == FEEDER_CINEMATICS ) {
		return uiInfo.movieCount;
	} else if ( feederID == FEEDER_MAPS || feederID == FEEDER_ALLMAPS ) {
		return UI_MapCountByGameType();
	} else if ( feederID == FEEDER_SERVERS ) {
		UI_UpdateDisplayServers();
		return uiInfo.serverStatus.numDisplayServers;
	} else if ( feederID == FEEDER_SERVERSTATUS ) {
		return uiInfo.serverStatusInfo.numLines;
	} else if ( feederID == FEEDER_FINDPLAYER ) {
		return uiInfo.numFoundPlayerServers;
	} else if ( feederID == FEEDER_PLAYER_LIST ) {
		if ( uiInfo.uiDC.realTime > uiInfo.playerRefresh ) {
			uiInfo.playerRefresh = uiInfo.uiDC.realTime + 3000;
			UI_BuildPlayerList();
		}
		return uiInfo.playerCount;
	} else if ( feederID == FEEDER_MODS ) {
		return uiInfo.modCount;
	} else if ( feederID == FEEDER_DEMOS ) {
		return uiInfo.demoCount;
	}
	return 0;
}

static const char *UI_SelectedMap( int index, int *actual ) {
	int i, c;
	c = 0;
	*actual = 0;
	for ( i = 0; i < uiInfo.mapCount; i++ ) {
		if ( uiInfo.mapList[i].active ) {
			if ( c == index ) {
				*actual = i;
				return uiInfo.mapList[i].mapName;
			} else {
				c++;
			}
		}
	}
	return "";
}

static void UI_UpdatePendingPings( void ) {
	trap_LAN_ResetPings( ui_netSource.integer );
	uiInfo.serverStatus.refreshActive = qtrue;
	uiInfo.serverStatus.refreshtime = uiInfo.uiDC.realTime + 1000;
}

// NERVE - SMF
static void UI_FeederAddItem( float feederID, const char *name, int index ) {
}
// -NERVE - SMF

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
//----(SA)	end


static const char *UI_FeederItemText( float feederID, int index, int column, qhandle_t *handle ) {
	static char info[MAX_STRING_CHARS];
	static char clientBuff[32];
	static int lastColumn = -1;
	static int lastTime = 0;
	*handle = -1;
	if ( feederID == FEEDER_HEADS ) {
		if ( index >= 0 && index < uiInfo.characterCount ) {
			return uiInfo.characterList[index].name;
		}
	} else if ( feederID == FEEDER_MAPS || feederID == FEEDER_ALLMAPS ) {
		int actual;
		return UI_SelectedMap( index, &actual );
	} else if ( feederID == FEEDER_SERVERS ) {
		UI_UpdateDisplayServers();
		if ( index >= 0 && index < uiInfo.serverStatus.numDisplayServers ) {
			int ping;
			if ( lastColumn != column || lastTime > uiInfo.uiDC.realTime + 5000 ) {
				trap_LAN_GetServerInfo( ui_netSource.integer, uiInfo.serverStatus.displayServers[index], info, MAX_STRING_CHARS );
				lastColumn = column;
				lastTime = uiInfo.uiDC.realTime;
			}
			ping = atoi( Info_ValueForKey( info, "ping" ) );
			switch ( column ) {
			case SORT_PASSWORD:
				if ( atoi( Info_ValueForKey( info, "pswrd" ) ) ) {
					return "X";
				} else {
					return "";
				}
			case SORT_HARDWARE:
				{
					int hardware = atoi( Info_ValueForKey( info, "hw" ) );
					if ( hardware >= 0 && hardware < SERVER_HARDWARE_COUNT ) {
						*handle = uiInfo.serverHardwareIconList[hardware];
					}
					return "";
				}
			case SORT_HOST:
				if ( ping <= 0 ) {
					return Info_ValueForKey( info, "addr" );
				} else {
					return Info_ValueForKey( info, "hostname" );
				}
			case SORT_MAP: return Info_ValueForKey( info, "mapname" );
			case SORT_CLIENTS:
				Com_sprintf( clientBuff, sizeof( clientBuff ), "%s (%s)", Info_ValueForKey( info, "clients" ), Info_ValueForKey( info, "sv_maxclients" ) );
				return clientBuff;
			case SORT_GAME:
				if ( Info_ValueForKey( info, "gametype" ) && *Info_ValueForKey( info, "gametype" ) ) {
					return Info_ValueForKey( info, "gametype" );
				} else {
					return "?";
				}
			case SORT_PUNKBUSTER:
				if ( atoi( Info_ValueForKey( info, "pb" ) ) ) {
					*handle = uiInfo.pbLogo;
				}
				return "";
			case SORT_MOD:
				if ( atoi( Info_ValueForKey( info, "mod" ) ) ) {
					return "X";
				} else {
					return "";
				}
			case SORT_PING:
				if ( ping <= 0 ) {
					return "...";
				} else {
					return Info_ValueForKey( info, "ping" );
				}
			}
		}
	} else if ( feederID == FEEDER_SERVERSTATUS ) {
		if ( index >= 0 && index < uiInfo.serverStatusInfo.numLines ) {
			if ( column >= 0 && column < 4 ) {
				const char *s = uiInfo.serverStatusInfo.lines[index][column];
				if ( s[0] == '@' ) {
					return UI_SafeTranslateString( s + 1 );
				}
				return s;
			}
		}
	} else if ( feederID == FEEDER_FINDPLAYER ) {
		if ( index >= 0 && index < uiInfo.numFoundPlayerServers ) {
			//return uiInfo.foundPlayerServerAddresses[index];
			return uiInfo.foundPlayerServerNames[index];
		}
	} else if ( feederID == FEEDER_PLAYER_LIST ) {
		if ( index >= 0 && index < uiInfo.playerCount ) {
			return uiInfo.playerNames[index];
		}
	} else if ( feederID == FEEDER_TEAM_LIST ) {
		if ( index >= 0 && index < uiInfo.myTeamCount ) {
			return uiInfo.teamNames[index];
		}
	} else if ( feederID == FEEDER_MODS ) {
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
	} else if ( feederID == FEEDER_DEMOS ) {
		if ( index >= 0 && index < uiInfo.demoCount ) {
			return uiInfo.demoList[index];
		}
	}
	return "";
}


static qhandle_t UI_FeederItemImage( float feederID, int index ) {
	if ( feederID == FEEDER_HEADS ) {
		if ( index >= 0 && index < uiInfo.characterCount ) {
			if ( uiInfo.characterList[index].headImage == -1 ) {
				uiInfo.characterList[index].headImage = trap_R_RegisterShaderNoMip( uiInfo.characterList[index].imageName, 2 );
			}
			return uiInfo.characterList[index].headImage;
		}
	} else if ( feederID == FEEDER_ALLMAPS || feederID == FEEDER_MAPS ) {
		int actual;

		UI_SelectedMap( index, &actual );
		index = actual;
		if ( index >= 0 && index < uiInfo.mapCount ) {
			if ( uiInfo.mapList[index].levelShot == -1 ) {
				uiInfo.mapList[index].levelShot = trap_R_RegisterShaderNoMip( uiInfo.mapList[index].imageName, 2 );
			}
			return uiInfo.mapList[index].levelShot;
		}
	}

	return 0;
}

/*
=================
UI_OverrideCursorPos

Keeps the server list scrolled to the selected server when the
display list was rebuilt underneath it
=================
*/
void UI_OverrideCursorPos( itemDef_t *item ) {
	listBoxDef_t *listPtr;
	int delta, max;

	if ( item->special != FEEDER_SERVERS ) {
		return;
	}

	listPtr = (listBoxDef_t *)item->typeData;
	if ( !listPtr->endPos ) {
		item->cursorPos = -1;
		return;
	}

	if ( uiInfo.serverStatus.currentServer < 0 ) {
		return;
	}
	if ( item->cursorPos < listPtr->startPos || item->cursorPos > listPtr->endPos ) {
		return;
	}

	delta = uiInfo.serverStatus.currentServer - item->cursorPos;
	listPtr->startPos += delta;
	listPtr->endPos += delta;
	listPtr->cursorPos += delta;
	item->cursorPos = uiInfo.serverStatus.currentServer;

	max = Item_ListBox_MaxScroll( item );
	if ( listPtr->startPos > max ) {
		listPtr->startPos = max;
	}
	if ( listPtr->startPos < 0 ) {
		listPtr->startPos = 0;
	}
}

static void UI_FeederSelection( float feederID, int index ) {
	static char info[MAX_STRING_CHARS];
	if ( feederID == FEEDER_HEADS ) {
		if ( index >= 0 && index < uiInfo.characterCount ) {
			trap_Cvar_Set( "team_model", uiInfo.characterList[index].female ? "janet" : "james" );
			trap_Cvar_Set( "team_headmodel", va( "*%s", uiInfo.characterList[index].name ) );
		}
	} else if ( feederID == FEEDER_MAPS || feederID == FEEDER_ALLMAPS ) {
		int actual, map;
		map = ( feederID == FEEDER_ALLMAPS ) ? ui_currentNetMap.integer : ui_currentMap.integer;
		if ( uiInfo.mapList[map].cinematic >= 0 ) {
			trap_CIN_StopCinematic( uiInfo.mapList[map].cinematic );
			uiInfo.mapList[map].cinematic = -1;
		}
		UI_SelectedMap( index, &actual );
		trap_Cvar_Set( "ui_mapIndex", va( "%d", index ) );
		ui_mapIndex.integer = index;

		// NERVE - SMF - setup advanced server vars
		if ( feederID == FEEDER_ALLMAPS ) {
			ui_currentMap.integer = actual;
			trap_Cvar_Set( "ui_currentMap", va( "%d", actual ) );
		}
		// -NERVE - SMF

		if ( feederID == FEEDER_MAPS ) {
			ui_currentMap.integer = actual;
			trap_Cvar_Set( "ui_currentMap", va( "%d", actual ) );
		} else {
			ui_currentNetMap.integer = actual;
			trap_Cvar_Set( "ui_currentNetMap", va( "%d", actual ) );
		}
	} else if ( feederID == FEEDER_SERVERS ) {
		uiInfo.serverStatus.currentServer = index;
		trap_LAN_GetServerInfo( ui_netSource.integer, uiInfo.serverStatus.displayServers[index], info, MAX_STRING_CHARS );
		uiInfo.serverStatus.currentServerPreview = trap_R_RegisterShaderNoMip( va( "levelshots/%s", Info_ValueForKey( info, "mapname" ) ), 2 );
		if ( uiInfo.serverStatus.currentServerCinematic >= 0 ) {
			trap_CIN_StopCinematic( uiInfo.serverStatus.currentServerCinematic );
			uiInfo.serverStatus.currentServerCinematic = -1;
		}
	} else if ( feederID == FEEDER_SERVERSTATUS ) {
		//
	} else if ( feederID == FEEDER_FINDPLAYER ) {
		uiInfo.currentFoundPlayerServer = index;
		//
		if ( index < uiInfo.numFoundPlayerServers - 1 ) {
			// build a new server status for this server
			Q_strncpyz( uiInfo.serverStatusAddress, uiInfo.foundPlayerServerAddresses[uiInfo.currentFoundPlayerServer], sizeof( uiInfo.serverStatusAddress ) );
			Menu_SetFeederSelection( NULL, FEEDER_SERVERSTATUS, 0, NULL );
			UI_BuildServerStatus( qtrue );
		}
	} else if ( feederID == FEEDER_PLAYER_LIST ) {
		uiInfo.playerIndex = index;
	} else if ( feederID == FEEDER_TEAM_LIST ) {
		uiInfo.teamIndex = index;
	} else if ( feederID == FEEDER_MODS ) {
		uiInfo.modIndex = index;
	} else if ( feederID == FEEDER_CINEMATICS ) {
		uiInfo.movieIndex = index;
		if ( uiInfo.previewMovie >= 0 ) {
			trap_CIN_StopCinematic( uiInfo.previewMovie );
		}
		uiInfo.previewMovie = -1;
	} else if ( feederID == FEEDER_DEMOS ) {
		uiInfo.demoIndex = index;
	}
}

/*
===============
UI_GetGameTypesList

One game type per maps/mp/gametypes/*.gsc (files starting with '_' are
skipped), named by the first token of the matching .txt.  joinGameTypes gets
"All" first.
===============
*/
void UI_GetGameTypesList( void ) {
	char dirlist[4096];
	char *dirptr;
	char *buf;
	int numdirs;
	int i;
	int dirlen;

	uiInfo.numGameTypes = 0;
	uiInfo.numJoinGameTypes = 0;

	uiInfo.joinGameTypes[uiInfo.numJoinGameTypes].gameType = String_Alloc( "All" );
	uiInfo.joinGameTypes[uiInfo.numJoinGameTypes].gtEnum = "";
	uiInfo.numJoinGameTypes++;

	numdirs = trap_FS_GetFileList( "maps/mp/gametypes", "gsc", dirlist, sizeof( dirlist ) );
	dirptr = dirlist;
	for ( i = 0; i < numdirs; i++ ) {
		dirlen = strlen( dirptr );
		if ( dirptr[0] == '_' ) {
			dirptr += dirlen + 1;
			continue;
		}
		if ( !Q_stricmp( dirptr + dirlen - 4, ".gsc" ) ) {
			dirptr[dirlen - 4] = '\0';
		}

		if ( uiInfo.numGameTypes == MAX_GAMETYPES || uiInfo.numJoinGameTypes == MAX_GAMETYPES ) {
			Com_Printf( "Too many game type scripts found! Only loading the first %i\n", MAX_GAMETYPES - 1 );
			break;
		}

		uiInfo.gameTypes[uiInfo.numGameTypes].gameType = String_Alloc( dirptr );
		uiInfo.joinGameTypes[uiInfo.numJoinGameTypes].gameType = uiInfo.gameTypes[uiInfo.numGameTypes].gameType;

		buf = GetMenuBuffer( va( "maps/mp/gametypes/%s.txt", dirptr ) );
		if ( !buf ) {
			uiInfo.gameTypes[uiInfo.numGameTypes].gtEnum = uiInfo.gameTypes[uiInfo.numGameTypes].gameType;
			uiInfo.joinGameTypes[uiInfo.numJoinGameTypes].gtEnum = uiInfo.gameTypes[uiInfo.numGameTypes].gtEnum;
		} else {
			uiInfo.gameTypes[uiInfo.numGameTypes].gtEnum = String_Alloc( Com_Parse( &buf ) );
			uiInfo.joinGameTypes[uiInfo.numJoinGameTypes].gtEnum = uiInfo.gameTypes[uiInfo.numGameTypes].gtEnum;
		}

		uiInfo.numGameTypes++;
		uiInfo.numJoinGameTypes++;
		dirptr += dirlen + 1;
	}

	if ( !uiInfo.numGameTypes ) {
		Com_Error( ERR_FATAL, "\x15No game type scripts found in maps/mp/gametypes folder" );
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

/*
// TTimo: unused
static int UI_OwnerDraw_Width(int ownerDraw) {
  return 0;
}
*/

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
		} else if ( handle == UI_NETMAPCINEMATIC ) {
			if ( uiInfo.serverStatus.currentServerCinematic >= 0 ) {
				trap_CIN_StopCinematic( uiInfo.serverStatus.currentServerCinematic );
				uiInfo.serverStatus.currentServerCinematic = -1;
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
=================
UI_Init
=================
*/
void _UI_Init( void ) {
	int start;
	const char *menuSet;

	//uiInfo.inGameLoad = inGameLoad;

	UI_RegisterCvars();
	UI_InitMemory();

	trap_Cvar_Set( "ui_menuFiles", "ui_mp/menus.txt" ); // NERVE - SMF - we need to hardwire for wolfMP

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


	//UI_Load();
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
	uiInfo.uiDC.setFont = &Text_SetActiveFont;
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
	uiInfo.uiDC.getTeamColor = &UI_GetTeamColor;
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
	uiInfo.uiDC.fileText = &UI_FileText;    //----(SA)	re-added
	uiInfo.uiDC.feederSelection = &UI_FeederSelection;
	uiInfo.uiDC.feederAddItem = &UI_FeederAddItem;                  // NERVE - SMF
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
	uiInfo.uiDC.getAutoUpdate = &trap_GetAutoUpdate;              // DHM - Nerve
	uiInfo.uiDC.runningGame = &trap_ClientIsInGame;               // DHM - Nerve

	Init_Display( &uiInfo.uiDC );

	String_Init();

	uiInfo.uiDC.whiteShader = trap_R_RegisterShaderNoMip( "white", 2 );

	AssetCache();

	start = trap_Milliseconds();

	uiInfo.teamCount = 0;
	uiInfo.characterCount = 0;
	uiInfo.aliasCount = 0;

	UI_GetGameTypesList();
	UI_LoadArenas();

	menuSet = UI_Cvar_VariableString( "ui_menuFiles" );
	if ( menuSet == NULL || menuSet[0] == '\0' ) {
		menuSet = "ui_mp/menus.txt";
	}
	UI_LoadMenus( menuSet, qtrue, 2 );
	UI_LoadMenus( "ui_mp/ingame.txt", qfalse, 2 );

	Menus_CloseAll();

	uiInfo.serverHardwareIconList[SERVER_HARDWARE_UNKNOWN] = trap_R_RegisterShaderNoMip( "ui_mp/assets/server_hardware_unknown", 2 );
	uiInfo.serverHardwareIconList[SERVER_HARDWARE_LINUX_DEDICATED] = trap_R_RegisterShaderNoMip( "ui_mp/assets/server_hardware_linux_dedicated", 2 );
	uiInfo.serverHardwareIconList[SERVER_HARDWARE_WIN_DEDICATED] = trap_R_RegisterShaderNoMip( "ui_mp/assets/server_hardware_win_dedicated", 2 );
	uiInfo.serverHardwareIconList[SERVER_HARDWARE_MAC_DEDICATED] = trap_R_RegisterShaderNoMip( "ui_mp/assets/server_hardware_mac_dedicated", 2 );
	uiInfo.serverHardwareIconList[SERVER_HARDWARE_WIN_LISTEN] = trap_R_RegisterShaderNoMip( "ui_mp/assets/server_hardware_win_listen", 2 );
	uiInfo.serverHardwareIconList[SERVER_HARDWARE_MAC_LISTEN] = trap_R_RegisterShaderNoMip( "ui_mp/assets/server_hardware_mac_listen", 2 );
	uiInfo.pbLogo = trap_R_RegisterShaderNoMip( "ui_mp/assets/punkbusterlogo", 2 );

	trap_LAN_LoadCachedServers();

	UI_ServersSort( SORT_PING, qfalse );

	// sets defaults for ui temp cvars
	trap_Cvar_Set( "ui_mousePitch", ( trap_Cvar_VariableValue( "m_pitch" ) >= 0 ) ? "0" : "1" );

	uiInfo.serverStatus.currentServerCinematic = -1;
	uiInfo.previewMovie = -1;

	trap_Cvar_Register( NULL, "debug_protocol", "", 0 );

	// NERVE - SMF - hardwire net cvars
	trap_Cvar_Set( "ui_netGameTypeName", uiInfo.gameTypes[ui_netGameType.integer].gameType );
	// -NERVE - SMF

	trap_Cvar_Register( NULL, "ui_multiplayer", "1", CVAR_ROM );
}


/*
=================
UI_KeyEvent
=================
*/
void _UI_KeyEvent( int key, qboolean down ) {
	static qboolean bypassKeyClear = qfalse;

	if ( Menu_Count() > 0 ) {
		menuDef_t *menu = Menu_GetFocused();
		if ( menu ) {
			if ( trap_Cvar_VariableValue( "cl_bypassMouseInput" ) ) {
				bypassKeyClear = qtrue;
			}

			if ( key == K_ESCAPE && down && !Menus_AnyFullScreenVisible() ) {
				Menus_CloseAll();
			} else {
				Menu_HandleKey( menu, key, down );
			}
		} else {
			trap_Key_SetCatcher( trap_Key_GetCatcher() & ~KEYCATCH_UI );

			// NERVE - SMF - we don't want to clear key states if bypassing input
			if ( !bypassKeyClear ) {
				trap_Key_ClearStates();
			}

			bypassKeyClear = qfalse;

			trap_Cvar_Set( "cl_paused", "0" );
		}
	}

	//if ((s > 0) && (s != menu_null_sound)) {
	//  trap_MSS_PlayLocalSoundAlias( s, CHAN_LOCAL_SOUND );
	//}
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
			// JPW NERVE stricmp() is silly but works, take a look at error.menu to see why.  I think this is bustified in q3ta
			if ( ( strlen( buf ) ) && ( Q_stricmp( buf, ";" ) ) ) {
				Menus_OpenByName( "error_popmenu" );
			}
			return qtrue;

		case UIMENU_TEAM:
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_OpenByName( "team" );
			return qtrue;

		case UIMENU_NEED_CD:
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_OpenByName( "needcd" );
			return qtrue;

		case UIMENU_BAD_CD_KEY:
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_OpenByName( "badcd" );
			return qtrue;

		case UIMENU_INGAME:
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			trap_Cvar_VariableStringBuffer( "g_scriptMainMenu", buf, sizeof( buf ) );
			if ( !Menus_OpenByName( buf ) ) {
				Menus_OpenByName( "main" );
			}
			return qtrue;

			// NERVE - SMF
		case UIMENU_WM_QUICKMESSAGE:
			DC->cursorx = 639;
			DC->cursory = 479;
			trap_Key_SetCatcher( KEYCATCH_UI );
			Menus_CloseAll();
			Menus_OpenByName( "quickmessage" );
			return qtrue;

		case UIMENU_WM_AUTOUPDATE:
			Menus_OpenByName( "autoupdate" );
			return qtrue;
			// -NERVE - SMF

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

static void UI_ReadableSize( char *buf, int bufsize, int value ) {
	if ( value > 1024 * 1024 * 1024 ) { // gigs
		Com_sprintf( buf, bufsize, "%d", value / ( 1024 * 1024 * 1024 ) );
		Com_sprintf( buf + strlen( buf ), bufsize - strlen( buf ), ".%02d %s",
					 ( value % ( 1024 * 1024 * 1024 ) ) * 100 / ( 1024 * 1024 * 1024 ), UI_SafeTranslateString( "EXE_GIGABYTE" ) );
	} else if ( value > 1024 * 1024 ) { // megs
		Com_sprintf( buf, bufsize, "%d", value / ( 1024 * 1024 ) );
		Com_sprintf( buf + strlen( buf ), bufsize - strlen( buf ), ".%02d %s",
					 ( value % ( 1024 * 1024 ) ) * 100 / ( 1024 * 1024 ), UI_SafeTranslateString( "EXE_MEGABYTE" ) );
	} else if ( value > 1024 ) { // kilos
		Com_sprintf( buf, bufsize, "%d %s", value / 1024, UI_SafeTranslateString( "EXE_KILOBYTE" ) );
	} else { // bytes
		Com_sprintf( buf, bufsize, "%d %s", value, UI_SafeTranslateString( "EXE_BYTES" ) );
	}
}

// Assumes time is in sec
static void UI_PrintTime( char *buf, int bufsize, int time ) {
	//time /= 1000;  // change to seconds

	if ( time > 3600 ) { // in the hours range
		Com_sprintf( buf, bufsize, "%d %s %d %s", time / 3600, UI_SafeTranslateString( "EXE_HOURS" ), ( time % 3600 ) / 60, UI_SafeTranslateString( "EXE_MINUTES" ) );
	} else if ( time > 60 ) { // mins
		Com_sprintf( buf, bufsize, "%d %s %d %s", time / 60, UI_SafeTranslateString( "EXE_MINUTES" ), time % 60, UI_SafeTranslateString( "EXE_SECONDS" ) );
	} else  { // secs
		Com_sprintf( buf, bufsize, "%d %s", time, UI_SafeTranslateString( "EXE_SECONDS" ) );
	}
}

void Text_PaintCenter( float x, float y, int font, float scale, const vec4_t color, const char *text, float adjust ) {
	int len = trap_R_Text_Width( text, font, scale, 0 );
	trap_R_Text_Paint( x - len / 2, y, font, scale, color, text, 0, 0, ITEM_TEXTSTYLE_SHADOWEDMORE );
}

#define ESTIMATES 80
/*
=================
UI_DisplayDownloadInfo
=================
*/
static void UI_DisplayDownloadInfo( const char *downloadName, float centerPoint, float yStart, int font, float scale ) {
	static char dlText[]    = "EXE_DOWNLOADING";
	static char etaText[]   = "EXE_EST_TIME_LEFT";
	static char xferText[]  = "EXE_TRANS_RATE";
	static int tleEstimates[ESTIMATES] = { 60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,
										   60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,
										   60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,
										   60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60,60 };
	static int tleIndex = 0;

	int downloadSize, downloadCount, downloadTime;
	char dlSizeBuf[64], totalSizeBuf[64], xferRateBuf[64], dlTimeBuf[64];
	int xferRate;
	int width;
	const char *s;
	vec4_t color;

	downloadSize = trap_Cvar_VariableValue( "cl_downloadSize" );
	downloadCount = trap_Cvar_VariableValue( "cl_downloadCount" );
	downloadTime = trap_Cvar_VariableValue( "cl_downloadTime" );

	// Background
	VectorCopy( colorBlack, color );
	color[3] = 0.2f;
	UI_FillRect( 0, yStart + 184, SCREEN_WIDTH, 85, color );
	UI_FillRect( 0, yStart + 185, SCREEN_WIDTH, 83, color );
	UI_FillRect( 0, yStart + 186, SCREEN_WIDTH, 81, color );

	if ( downloadSize > 0 ) {
		VectorCopy( colorRed, color );
		color[3] = 0.15f;
		width = (float)downloadCount / downloadSize * 640.0f;
		UI_FillRect( 0, yStart + 184, width + 2, 85, color );
		UI_FillRect( 0, yStart + 185, width + 1, 83, color );
		UI_FillRect( 0, yStart + 186, width, 81, color );
	}

	UI_SetColor( colorLtGrey );
	trap_R_Text_Paint( 24, yStart + 210, font, scale, colorLtGrey, UI_SafeTranslateString( dlText ), 0, 64, ITEM_TEXTSTYLE_SHADOWED );
	trap_R_Text_Paint( 24, yStart + 235, font, scale, colorLtGrey, UI_SafeTranslateString( etaText ), 0, 64, ITEM_TEXTSTYLE_SHADOWED );
	trap_R_Text_Paint( 24, yStart + 260, font, scale, colorLtGrey, UI_SafeTranslateString( xferText ), 0, 64, ITEM_TEXTSTYLE_SHADOWED );

	if ( downloadSize > 0 ) {
		s = va( "%s (%d%%)", downloadName, downloadCount * 100 / downloadSize );
	} else {
		s = downloadName;
	}

	trap_R_Text_Paint( 192, yStart + 210, font, scale, colorLtGrey, s, 0, 0, ITEM_TEXTSTYLE_SHADOWED );

	UI_ReadableSize( dlSizeBuf,     sizeof dlSizeBuf,       downloadCount );
	UI_ReadableSize( totalSizeBuf,  sizeof totalSizeBuf,    downloadSize );

	if ( downloadCount < 4096 || !downloadTime ) {
		Text_PaintCenter( centerPoint, yStart + 235, font, scale, colorLtGrey, UI_SafeTranslateString( "EXE_ESTIMATING" ), 0 );
		s = va( "(%s %s %s %s)", dlSizeBuf, UI_SafeTranslateString( "EXE_OF" ), totalSizeBuf, UI_SafeTranslateString( "EXE_COPIED" ) );
		Text_PaintCenter( centerPoint, yStart + 340, font, scale, colorLtGrey, s, 0 );
	} else {
		if ( ( uiInfo.uiDC.realTime - downloadTime ) / 1000 ) {
			xferRate = downloadCount / ( ( uiInfo.uiDC.realTime - downloadTime ) / 1000 );
		} else {
			xferRate = 0;
		}
		UI_ReadableSize( xferRateBuf, sizeof xferRateBuf, xferRate );

		// Extrapolate estimated completion time
		if ( downloadSize && xferRate ) {
			int n = downloadSize / xferRate; // estimated time for entire d/l in secs
			int timeleft = 0, i;

			// We do it in K (/1024) because we'd overflow around 4MB
			tleEstimates[ tleIndex ] = ( n - ( ( ( downloadCount / 1024 ) * n ) / ( downloadSize / 1024 ) ) );
			tleIndex++;
			if ( tleIndex >= ESTIMATES ) {
				tleIndex = 0;
			}

			for ( i = 0; i < ESTIMATES; i++ )
				timeleft += tleEstimates[ i ];

			timeleft /= ESTIMATES;

			UI_PrintTime( dlTimeBuf, sizeof dlTimeBuf, timeleft );

			trap_R_Text_Paint( 264, yStart + 235, font, scale, colorLtGrey, dlTimeBuf, 0, 0, ITEM_TEXTSTYLE_SHADOWED );
			s = va( "(%s %s %s %s)", dlSizeBuf, UI_SafeTranslateString( "EXE_OF" ), totalSizeBuf, UI_SafeTranslateString( "EXE_COPIED" ) );
			Text_PaintCenter( centerPoint, yStart + 320, font, scale, colorLtGrey, s, 0 );
		} else {
			Text_PaintCenter( centerPoint, yStart + 235, font, scale, colorLtGrey, UI_SafeTranslateString( "EXE_ESTIMATING" ), 0 );
			if ( downloadSize ) {
				s = va( "(%s %s %s %s)", dlSizeBuf, UI_SafeTranslateString( "EXE_OF" ), totalSizeBuf, UI_SafeTranslateString( "EXE_COPIED" ) );
				Text_PaintCenter( centerPoint, yStart + 320, font, scale, colorLtGrey, s, 0 );
			} else {
				s = va( "(%s %s)", dlSizeBuf, UI_SafeTranslateString( "EXE_COPIED" ) );
				Text_PaintCenter( centerPoint, yStart + 320, font, scale, colorLtGrey, s, 0 );
			}
		}

		if ( xferRate ) {
			trap_R_Text_Paint( 200, yStart + 260, font, scale, colorLtGrey, va( "%s/%s", xferRateBuf, UI_SafeTranslateString( "EXE_SECONDS" ) ), 0, 0, ITEM_TEXTSTYLE_SHADOWED );
		}
	}
}

/*
========================
UI_DrawConnectScreen

This will also be overlaid on the cgame info screen during loading
to prevent it from blinking away too rapidly on local or lan games.
========================
*/
#define CP_LINEWIDTH 50

void UI_DrawConnectScreen( qboolean overlay ) {
	const char      *s;
	uiClientState_t cstate;
	char info[MAX_INFO_VALUE];
	char text[256];

	char downloadName[MAX_INFO_VALUE];

	menuDef_t *menu = Menus_FindByName( "Connect" );


	if ( !overlay && menu ) {
		Menu_Paint( menu, qtrue );
	} else {
		UI_FillRect( 0, 0, SCREEN_WIDTH, 96, colorBlack );
	}

	// see what information we should display
	trap_GetClientState( &cstate );

	if ( cstate.connState < CA_LOADING ) {
		if ( !Q_stricmp( cstate.servername, "localhost" ) ) {
			Text_PaintCenter( 320, 55, UI_FONT_DEFAULT, 0.5, colorWhite, va( "%s - %s", UI_SafeTranslateString( "EXE_COD_MULTIPLAYER" ), "1.5" ), 0 );
		} else {
			if ( !Q_stricmp( cstate.servername, "Auto-Updater" ) ) {
				trap_Cvar_VariableStringBuffer( "cl_downloadName", downloadName, sizeof( downloadName ) );
				if ( *downloadName ) {
					trap_Cvar_VariableStringBuffer( "cl_updateversion", downloadName, sizeof( downloadName ) );
					strcpy( text, va( UI_SafeTranslateString( "EXE_DOWNLOADINGUPDATE" ), downloadName ) );
				} else {
					strcpy( text, va( UI_SafeTranslateString( "EXE_CONNECTINGTO" ), cstate.servername ) );
				}
			} else {
				strcpy( text, va( UI_SafeTranslateString( "EXE_CONNECTINGTO" ), cstate.servername ) );
			}
			Text_PaintCenter( 320, 55, UI_FONT_DEFAULT, 0.5, colorWhite, text, 0 );
		}
	} else if ( Q_stricmp( cstate.servername, "Auto-Updater" ) ) {
		info[0] = '\0';
		if ( trap_GetConfigString( CS_SERVERINFO, info, sizeof( info ) ) ) {
			s = UI_SafeTranslateString( UI_GetGameTypeDisplayName( Info_ValueForKey( info, "g_gametype" ) ) );
			Text_PaintCenter( 320, 55, UI_FONT_DEFAULT, 0.5, colorWhite, s, 0 );
			Text_PaintCenter( 320, 85, UI_FONT_DEFAULT, 0.5, colorWhite, va( "%s", Info_ValueForKey( info, "mapname" ) ), 0 );
		}
	}

	// display global MOTD at bottom
	Text_PaintCenter( 320, 460, UI_FONT_DEFAULT, 0.5, colorWhite, Info_ValueForKey( cstate.updateInfoString, "motd" ), 0 );

	// print any server info (server full, bad version, etc)
	// DHM - Nerve :: This now accepts strings up to 256 chars long, and will break them up into multiple lines.
	//					They are also now printed in Yellow for readability.
	if ( cstate.connState < CA_CONNECTED ) {
		const char *s;
		char ps[60];
		int i, len, index = 0, yPrint = 265;
		qboolean neednewline = qfalse;

		s = UI_SafeTranslateString( cstate.messageString );
		len = strlen( s );

		for ( i = 0; i < len; i++, index++ ) {
			// copy to temp buffer
			ps[index] = s[i];

			if ( index > ( CP_LINEWIDTH - 10 ) && i > 0 ) {
				neednewline = qtrue;
			}

			// if out of temp buffer room OR end of string OR it is time to linebreak & we've found a space
			if ( ( index >= 58 ) || ( i == ( len - 1 ) ) || ( neednewline && s[i] == ' ' ) ) {
				ps[index + 1] = '\0';

				Text_PaintCenter( 320, yPrint, UI_FONT_DEFAULT, 0.5, colorYellow, ps, 0 );

				neednewline = qfalse;
				yPrint += 22;       // next line
				index = -1;         // sigh, for loop will increment to 0
			}
		}
	}

	s = NULL;
	if ( !trap_Cvar_VariableValue( "ui_dl_running" ) ) {
		switch ( cstate.connState ) {
		case CA_CONNECTING:
			s = va( UI_SafeTranslateString( "EXE_AWAITINGCONNECTION" ), cstate.connectPacketCount );
			break;
		case CA_CHALLENGING:
			s = va( UI_SafeTranslateString( "EXE_AWAITINGCHALLENGE" ), cstate.connectPacketCount );
			break;
		case CA_CONNECTED:
			trap_Cvar_VariableStringBuffer( "cl_downloadName", downloadName, sizeof( downloadName ) );
			if ( *downloadName ) {
				UI_DisplayDownloadInfo( downloadName, 320, 55, UI_FONT_DEFAULT, 0.3 );
				return;
			}
			s = UI_SafeTranslateString( "EXE_AWAITINGGAMESTATE" );
			break;
		default:
			return;
		}
	} else {
		// an http download in progress
		trap_Cvar_VariableStringBuffer( "cl_downloadName", downloadName, sizeof( downloadName ) );
		if ( *downloadName ) {
			UI_DisplayDownloadInfo( downloadName, 320, 55, UI_FONT_DEFAULT, 0.3 );
		}
	}

	if ( s && Q_stricmp( cstate.servername, "localhost" ) ) {
		Text_PaintCenter( 320, 85, UI_FONT_DEFAULT, 0.5, colorWhite, s, 0 );
	}

	// password required / connection rejected information goes here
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

// NERVE - SMF
/*
=================
ArenaServers_StopRefresh
=================
*/
static void UI_StopServerRefresh( void ) {
	int count;

	if ( !uiInfo.serverStatus.refreshActive ) {
		// not currently refreshing
		return;
	}
	uiInfo.serverStatus.refreshActive = qfalse;
	Com_Printf( "%d servers listed in browser with %d players.\n",
				uiInfo.serverStatus.numDisplayServers,
				uiInfo.serverStatus.numPlayersOnServers );
	count = trap_LAN_GetServerCount( ui_netSource.integer );
	if ( count - uiInfo.serverStatus.numDisplayServers > 0 ) {
		// TTimo - used to be about cl_maxping filtering, that was Q3 legacy, RTCW browser has much more filtering options
		Com_Printf( "%d servers not listed (filtered out by game browser settings)\n",
					count - uiInfo.serverStatus.numDisplayServers );
	}
}

/*
=================
UI_DoServerRefresh
=================
*/
static void UI_DoServerRefresh( void ) {
	qboolean wait = qfalse;

	if ( !uiInfo.serverStatus.refreshActive ) {
		return;
	}
	if ( ui_netSource.integer != AS_FAVORITES ) {
		if ( ui_netSource.integer == AS_LOCAL ) {
			if ( !trap_LAN_GetServerCount( ui_netSource.integer ) ) {
				wait = qtrue;
			}
		} else {
			if ( trap_LAN_WaitServerResponse( ui_netSource.integer ) ) {
				wait = qtrue;
			}
		}
	}

	if ( uiInfo.uiDC.realTime < uiInfo.serverStatus.refreshtime ) {
		if ( wait ) {
			return;
		}
	}

	UI_UpdateDisplayServers();

	// if still trying to retrieve pings
	if ( trap_LAN_UpdateDirtyPings( ui_netSource.integer ) ) {
		uiInfo.serverStatus.refreshtime = uiInfo.uiDC.realTime + 1000;
	} else if ( !wait ) {
		// get the last servers in the list
		UI_BuildServerDisplayList( 2 );
		// stop the refresh
		UI_StopServerRefresh();
	}
	//
	UI_BuildServerDisplayList( qfalse );
}

/*
=================
UI_StartServerRefresh
=================
*/
static void UI_StartServerRefresh( qboolean full ) {
	char    *ptr;

	qtime_t q;
	trap_RealTime( &q );
	trap_Cvar_Set( va( "ui_lastServerRefresh_%i", ui_netSource.integer ), va( "%s %i, %i   %i:%02i", UI_SafeTranslateString( MonthAbbrev[q.tm_mon] ), q.tm_mday, 1900 + q.tm_year, q.tm_hour, q.tm_min ) );

	if ( !full ) {
		UI_UpdatePendingPings();
		return;
	}

	uiInfo.serverStatus.refreshActive = qtrue;
	uiInfo.serverStatus.nextDisplayRefresh = uiInfo.uiDC.realTime + 1000;
	UI_ClearDisplayedServers();
	// mark all servers as visible so we store ping updates for them
	trap_LAN_MarkServerDirty( ui_netSource.integer, -1, qtrue );
	// reset all the pings
	trap_LAN_ResetPings( ui_netSource.integer );
	//
	if ( ui_netSource.integer == AS_LOCAL ) {
		trap_Cmd_ExecuteText( EXEC_NOW, "localservers\n" );
		uiInfo.serverStatus.refreshtime = uiInfo.uiDC.realTime + 1000;
		return;
	}

	uiInfo.serverStatus.refreshtime = uiInfo.uiDC.realTime + 5000;
	if ( ui_netSource.integer == AS_GLOBAL ) {
		ptr = UI_Cvar_VariableString( "debug_protocol" );
		if ( strlen( ptr ) ) {
			trap_Cmd_ExecuteText( EXEC_NOW, va( "globalservers %d %s full empty\n", 0, ptr ) );
		} else {
			trap_Cmd_ExecuteText( EXEC_NOW, va( "globalservers %d %d full empty\n", 0, PROTOCOL_VERSION ) );
		}
	}
}
// -NERVE - SMF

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
