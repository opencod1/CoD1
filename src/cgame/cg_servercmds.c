// cg_servercmds.c -- reliably sequenced text commands sent by the server
// these are processed at snapshot transition time, so there will definately
// be a valid snapshot this frame

#include "cg_local.h"

#include <stdlib.h>
#include <string.h>

void        BG_SetupWeaponInfo( void );

// configstrings
#define CS_CULLDIST                 9

// cbufExec_t
#define EXEC_NOW                    0

#define REGISTER_SHADER_ARG2        5

// fog types passed to trap_R_SetFog
#define FOG_MAP                     4
#define FOG_CMD_SWITCHFOG           8

/*
================
CG_ParseServerinfo

This is called explicitly when the gamestate is first received,
and whenever the server updates any serverinfo flagged cvars
================
*/
void CG_ParseServerinfo( void ) {
	const char  *info;

	info = CG_ConfigString( CS_SERVERINFO );
	cgs.maxclients = 4;
	Com_sprintf( cgs.mapname, sizeof( cgs.mapname ), "maps/%s.bsp", Info_ValueForKey( info, "mapname" ) );
}

/*
================
CG_ParseCullDist
================
*/
static void CG_ParseCullDist( void ) {
	trap_R_SetCullDist( atof( CG_ConfigString( CS_CULLDIST ) ) );
}

/*
==============
CG_ParseFog
	float near dist
	float far dist
	float density
	float[3] r,g,b
	int		time

From the "fog" command's arguments.  A command carrying only the first value
means "fade the fog back out over that many milliseconds".
==============
*/
static void CG_ParseFog( void ) {
	const char  *token;
	float ne, fa, density, r, g, b;
	int time;

	ne = atof( CG_Argv( 1 ) );

	token = CG_Argv( 2 );
	if ( token && token[0] ) {
		fa = atof( token );
		density = atof( CG_Argv( 3 ) );
		r = atof( CG_Argv( 4 ) );
		g = atof( CG_Argv( 5 ) );
		b = atof( CG_Argv( 6 ) );
		time = atoi( CG_Argv( 7 ) );

		trap_R_SetFog( FOG_MAP, (int)ne, (int)fa, r, g, b, density );
		trap_R_SetFog( FOG_CMD_SWITCHFOG, FOG_MAP, time, 0, 0, 0, 0 );
	} else {
		trap_R_SetFog( FOG_CMD_SWITCHFOG, 3, (int)ne, 0, 0, 0, 0 );
	}
}

/*
================
CG_PrecacheScriptMenu

Loads the script menu named by a configstring
================
*/
void CG_PrecacheScriptMenu( int index ) {
	const char  *str;

	str = CG_ConfigString( index );
	if ( str[0] && !trap_UI_LoadMenu( str ) ) {
		CG_Error( "Could not load script menu file '%s'\n", str );
	}
}

/*
================
CG_RegisterServerShader

Registers the shader named by a configstring
================
*/
static void CG_RegisterServerShader( int index ) {
	const char  *str;

	str = CG_ConfigString( index );
	if ( str[0] ) {
		trap_R_RegisterShaderNoMip( str, REGISTER_SHADER_ARG2 );
	}
}

/*
================
CG_RegisterServerShaders
================
*/
void CG_RegisterServerShaders( void ) {
	int i;

	// slot 0 means "no shader", so the precache starts one past the base
	for ( i = CS_SHADERS + 1 ; i < CS_SHADERS + CS_SHADERS_COUNT ; i++ ) {
		CG_RegisterServerShader( i );
	}
}

/*
================
CG_ConfigStringModifiedInternal
================
*/
void CG_ConfigStringModifiedInternal( int num ) {
	const char  *str;

	// look up the individual string that was modified
	str = CG_ConfigString( num );

	// do something with it if necessary
	if ( num == CS_ITEMS ) {
		CG_RegisterItems();
	} else if ( num == CS_MUSIC ) {
		CG_StartAmbient();
	} else if ( num == CS_SERVERINFO ) {
		CG_ParseServerinfo();
	} else if ( num == CS_CULLDIST ) {
		CG_ParseCullDist();
	} else if ( num >= CS_MODELS && num < CS_MODELS + CS_MODELS_COUNT ) {
		cgs.gameModels[ num - CS_MODELS ] = trap_R_RegisterModel( str, 7 );
	} else if ( num >= CS_EFFECTS && num < CS_EFFECTS + CS_EFFECTS_COUNT ) {
		cgs.fxs[ num - CS_EFFECTS ] = trap_FX_RegisterEffect( str );
	} else if ( num >= CS_SHELLSHOCKS && num < CS_SHELLSHOCKS + CS_SHELLSHOCKS_COUNT ) {
		if ( str[0] && CG_LoadShellShockCvars( str ) ) {
			CG_SetShellShockParmsFromCvars( &cgs.shellshockParms[ num - CS_SHELLSHOCKS ] );
		}
	} else if ( num >= CS_OBJECTIVES && num < CS_OBJECTIVES + CS_OBJECTIVES_COUNT ) {
		CG_ParseObjectiveChange( num );
	} else if ( num >= CS_MENUS && num < CS_MENUS + CS_MENUS_COUNT ) {
		CG_PrecacheScriptMenu( num );
	} else if ( num >= CS_SHADERS && num < CS_SHADERS + CS_SHADERS_COUNT ) {
		CG_RegisterServerShader( num );
	} else if ( num == CS_NORTHYAW ) {
		CG_NorthDirectionChanged();
	}
}

/*
================
CG_ConfigStringModified

================
*/
static void CG_ConfigStringModified( void ) {
	CG_ConfigStringModifiedInternal( atoi( CG_Argv( 1 ) ) );
}

/*
===============
CG_MapInit

Clears the client game for a new map; restart is set when the level restarts
from a savegame
===============
*/
void CG_MapInit( qboolean restart ) {
	int i;

	if ( restart ) {
		trap_FreeWeaponInfoMemory( 1 );
		BG_SetupWeaponInfo();
	}

	memset( &cg, 0, sizeof( cg ) );
	memset( cg_entities, 0, sizeof( cg_entities ) );

	cg.infoScreenDone = restart;

	CG_InitLocalEntities();
	CG_InitMarkPolys();
	CG_ParseFog();

	for ( i = CS_OBJECTIVES ; i < CS_OBJECTIVES + CS_OBJECTIVES_COUNT ; i++ ) {
		CG_ParseObjectiveChange( i );
	}

	CG_ParseCullDist();
	cg.compassNorthYaw = atof( CG_ConfigString( CS_NORTHYAW ) );

	trap_MSS_StopSounds( 0 );
	CG_StartAmbient();
	trap_FX_FreeActive();

	trap_Cvar_SetVar( &cg_thirdPerson, "0" );

	trap_Cvar_Set( "ui_scriptMenuAllowResponse", "0" );
	CG_CloseScriptMenu();
	trap_Cvar_Set( "ui_scriptMenuAllowResponse", "1" );

	CG_Respawn();
}

/*
=================
CG_OpenScriptMenu

"cmd mr <index> <response>" is the way back to the server, so every refusal
still has to answer it.
=================
*/
static void CG_OpenScriptMenu( void ) {
	int index;
	qboolean noMouse;
	const char  *menu;
	char waiting[MAX_STRING_CHARS];

	noMouse = qfalse;

	index = atoi( CG_Argv( 1 ) );
	if ( index < 0 || index >= CS_MENUS_COUNT ) {
		Com_Printf( "Server tried to open a bad script menu index: %i\n", index );
		trap_SendConsoleCommand( va( "cmd mr %i bad\n", index ) );
		return;
	}

	menu = CG_ConfigString( CS_MENUS + index );
	if ( !menu[0] ) {
		Com_Printf( "Server tried to open a non-loaded script menu index: %i\n", index );
		trap_SendConsoleCommand( va( "cmd mr %i bad\n", index ) );
		return;
	}

	if ( trap_Argc() > 2 && CG_Argv( 2 ) && CG_Argv( 2 )[0] ) {
		noMouse = qtrue;
	}

	trap_Cvar_Set( "ui_newScriptMenu", menu );
	trap_Cvar_Set( "ui_newScriptMenuIndex", va( "%i", index ) );

	if ( noMouse ) {
		if ( trap_UI_Popup( "UIMENU_SCRIPT_POPUP_NO_MOUSE" ) ) {
			return;
		}
	} else {
		if ( trap_UI_Popup( "UIMENU_SCRIPT_POPUP" ) ) {
			return;
		}
	}

	// the ui was busy -- park the menu and try again next frame
	trap_Cvar_Set( "ui_newScriptMenu", "" );
	trap_Cvar_Set( "ui_newScriptMenuIndex", "-1" );

	trap_Cvar_VariableStringBuffer( "ui_waitingScriptMenu", waiting, sizeof( waiting ) );
	if ( waiting[0] ) {
		if ( !Q_stricmp( menu, waiting ) ) {
			return;
		}
		trap_Cvar_VariableStringBuffer( "ui_waitingScriptMenuIndex", waiting, sizeof( waiting ) );
		trap_SendConsoleCommand( va( "cmd mr %s noop\n", waiting ) );
	}

	trap_Cvar_Set( "ui_waitingScriptMenu", menu );
	trap_Cvar_Set( "ui_waitingScriptMenuIndex", va( "%i", index ) );
	trap_Cvar_Set( "ui_waitingScriptMenuNoMouse", va( "%i", noMouse ) );
}

/*
=================
CG_CheckOpenWaitingScriptMenu

Pops up the script menu CG_OpenScriptMenu parked, if any.
=================
*/
static void CG_CheckOpenWaitingScriptMenu( void ) {
	char string[MAX_STRING_CHARS];
	int popped;

	trap_Cvar_VariableStringBuffer( "ui_waitingScriptMenu", string, sizeof( string ) );
	if ( !string[0] ) {
		return;
	}

	trap_Cvar_Set( "ui_newScriptMenu", string );
	trap_Cvar_VariableStringBuffer( "ui_waitingScriptMenuIndex", string, sizeof( string ) );
	trap_Cvar_Set( "ui_newScriptMenuIndex", string );
	trap_Cvar_VariableStringBuffer( "ui_waitingScriptMenuNoMouse", string, sizeof( string ) );

	if ( atoi( string ) ) {
		popped = trap_UI_Popup( "UIMENU_SCRIPT_POPUP_NO_MOUSE" );
	} else {
		popped = trap_UI_Popup( "UIMENU_SCRIPT_POPUP" );
	}

	if ( popped ) {
		trap_Cvar_Set( "ui_waitingScriptMenu", "" );
		trap_Cvar_Set( "ui_waitingScriptMenuIndex", "-1" );
		trap_Cvar_Set( "ui_waitingScriptMenuNoMouse", "0" );
	} else {
		trap_Cvar_Set( "ui_newScriptMenu", "" );
		trap_Cvar_Set( "ui_newScriptMenuIndex", "-1" );
	}
}

/*
=================
CG_CloseScriptMenu
=================
*/
void CG_CloseScriptMenu( void ) {
	trap_UI_ClosePopup( "UIMENU_SCRIPT_POPUP" );
	trap_UI_ClosePopup( "UIMENU_SCRIPT_POPUP_NO_MOUSE" );

	trap_Cvar_Set( "ui_scriptMenu", "" );
	trap_Cvar_Set( "ui_scriptMenuIndex", "-1" );
	trap_Cvar_Set( "ui_newScriptMenu", "" );
	trap_Cvar_Set( "ui_newScriptMenuIndex", "-1" );
	trap_Cvar_Set( "ui_waitingScriptMenu", "" );
	trap_Cvar_Set( "ui_waitingScriptMenuIndex", "-1" );
	trap_Cvar_Set( "ui_waitingScriptMenuNoMouse", "0" );
}

/*
=================
CG_ReverbCmd

"r <roomtype> <wetlevel> <time>"
=================
*/
static void CG_ReverbCmd( void ) {
	int argc;
	float dryLevel;
	float time;
	const char *roomType;

	argc = trap_Argc();
	if ( argc != 4 ) {
		CG_Printf( "ERROR: CG_ReverbCmd called with %i args (should be 4)\n", argc );
		return;
	}

	dryLevel = atof( CG_Argv( 2 ) );
	time = atof( CG_Argv( 3 ) );
	roomType = CG_Argv( 1 );

	trap_MSS_SetEnvironmentEffects( roomType, dryLevel,
					   0 > Q_ftol( time * 1000.0f ) ? 0 : Q_ftol( time * 1000.0f ) );
}

/*
=================
CG_LocalSound

"ls <index>"
=================
*/
static void CG_LocalSound( void ) {
	int argc;
	int index;

	argc = trap_Argc();
	if ( argc != 2 ) {
		CG_Printf( "ERROR: CG_LocalSound called with %i args (should be 2)\n", argc );
		return;
	}

	index = atoi( CG_Argv( 1 ) );
	if ( index <= 0 || index > CS_SOUNDS_COUNT ) {
		CG_Printf( "ERROR: CG_LocalSound called with index %i (should be in range[1,%i])\n",
				   index, CS_SOUNDS_COUNT );
		return;
	}

	CG_PlayClientSoundAliasByName( CG_ConfigString( CS_SOUNDS + index ) );
}

/*
=================
CG_ServerCommand

The string has been tokenized and can be retrieved with
Cmd_Argc() / Cmd_Argv()
=================
*/
static void CG_ServerCommand( void ) {
	const char  *cmd;

	cmd = CG_Argv( 0 );
	if ( !cmd[0] ) {
		// server claimed the command
		return;
	}

	if ( !strcmp( cmd, "startCam" ) ) {
		CG_StartCamera( CG_Argv( 1 ), atoi( CG_Argv( 2 ) ) );
		return;
	}
	if ( !strcmp( cmd, "stopCam" ) ) {
		CG_StopCamera();
		return;
	}
	if ( !strcmp( cmd, "cp" ) ) {
		CG_CenterPrint( CG_Argv( 1 ), 360, SMALLCHAR_WIDTH );
		return;
	}
	if ( !strcmp( cmd, "cs" ) ) {
		CG_ConfigStringModified();
		return;
	}
	if ( !strcmp( cmd, "print" ) ) {
		CG_Printf( "%s\n", trap_SE_LocalizeMessage( CG_Argv( 1 ), "server print" ) );
		return;
	}
	if ( !strcmp( cmd, "gm" ) ) {
		CG_GameMessage( trap_SE_LocalizeMessage( CG_Argv( 1 ), "game message" ) );
		return;
	}
	if ( !strcmp( cmd, "gmb" ) ) {
		CG_PlayClientSoundAliasByName( cgs.media.gameMessageSound );
		CG_BoldGameMessage( trap_SE_LocalizeMessage( CG_Argv( 1 ), "bold game message" ) );
		return;
	}
	if ( !strcmp( cmd, "obj_update" ) ) {
		CG_PlayClientSoundAliasByName( cgs.media.gameMessageSound );
		CG_GameMessage( va( "^2%s", trap_SE_LocalizeMessage( CG_Argv( 1 ), "game message" ) ) );
		return;
	}
	if ( !strcmp( cmd, "obj_complete" ) ) {
		CG_PlayClientSoundAliasByName( cgs.media.objectiveCompleteSound );
		CG_GameMessage( va( "^2%s", trap_SE_LocalizeMessage( CG_Argv( 1 ), "game message" ) ) );
		return;
	}
	if ( !strcmp( cmd, "opendeadscreen" ) ) {
		trap_MSS_FadeAllSounds( 1.0f, 0 );
		trap_UI_Popup( "deadscreen" );
		return;
	}
	if ( !strcmp( cmd, "openvictoryscreen" ) ) {
		trap_MSS_FadeAllSounds( 1.0f, 0 );
		trap_UI_Popup( "victoryscreen" );
		return;
	}
	if ( !strcmp( cmd, "clientLevelShot" ) ) {
		cg.levelShot = qtrue;
		return;
	}
	if ( !strcmp( cmd, "saveshot" ) ) {
		trap_Cmd_ExecuteText( EXEC_NOW, va( "screenshotJPEG savegame %s", CG_Argv( 1 ) ) );
		return;
	}
	if ( !strcmp( cmd, "mu_play" ) ) {
		trap_MSS_PlayMusicAlias( trap_Com_PickSoundAlias( CG_Argv( 1 ) ) );
		return;
	}
	if ( !strcmp( cmd, "mu_stop" ) ) {
		trap_MSS_StopMusic( atoi( CG_Argv( 1 ) ) );
	}
	if ( !strcmp( cmd, "snd_fade" ) ) {
		trap_MSS_FadeAllSounds( atof( CG_Argv( 1 ) ), atoi( CG_Argv( 2 ) ) );
		return;
	}
	if ( !strcmp( cmd, "scr_fade" ) ) {
		CG_Fade( 0, 0, 0, (int)( (float)atof( CG_Argv( 1 ) ) * 255.0f ), atoi( CG_Argv( 2 ) ), atoi( CG_Argv( 3 ) ) );
		return;
	}
	if ( !strcmp( cmd, "reverb" ) ) {
		CG_ReverbCmd();
		return;
	}
	if ( !strcmp( cmd, "fog" ) ) {
		CG_ParseFog();
		return;
	}
	if ( !strcmp( cmd, "ls" ) ) {
		CG_LocalSound();
		return;
	}
	if ( !strcmp( cmd, "popupopen" ) ) {
		CG_OpenScriptMenu();
		return;
	}
	if ( !strcmp( cmd, "popupclose" ) ) {
		CG_CloseScriptMenu();
		return;
	}

	CG_Printf( "Unknown client game command: %s\n", cmd );
}

/*
====================
CG_ExecuteNewServerCommands

Execute all of the server commands that were received along
with this this snapshot.

====================
*/
void CG_ExecuteNewServerCommands( int latestSequence ) {
	CG_CheckOpenWaitingScriptMenu();

	while ( cg.serverCommandSequence < latestSequence ) {
		if ( trap_GetServerCommand( ++cg.serverCommandSequence ) ) {
			CG_ServerCommand();
		}
	}
}
