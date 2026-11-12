#include "server.h"
#include "../script/scr_local.h"
#include "../universal/com_sndalias.h"

#include <string.h>

/*
===============================================================================

OPERATOR CONSOLE ONLY COMMANDS

These commands can only be entered from stdin or by a remote operator datagram
===============================================================================
*/

// the client and renderer functions a level change drives
void CL_ClearState( void );
void CL_ConnectResponse( netadr_t from );
void CL_FirstSnapshot( void );
void CL_ShutdownDebugData( void );
void CL_Restart( void );
void Con_Close( void );
void R_InitDebug( void );
void R_ShutdownDebug( void );
void Cmd_AddServerCommand( const char *cmd_name, xcommand_t function );

static char sv_loadGameName[MAX_QPATH];     // the savegame the next frame loads
static qboolean sv_loadMapRestart;          // the next frame restarts the map

/*
==================
SV_DifficultyGimp

Difficulty changes apply to a reloaded game too
==================
*/
static void SV_DifficultyGimp( void ) {
	Cvar_Set( "g_player_maxhealth", "12000" );
	Cvar_Set( "g_gameskill", va( "%d", 0 ) );
	if ( sv_reloading->integer ) {
		Cvar_Set( "g_reloading", va( "%d", 2 ) );
	}
}

static void SV_DifficultyEasy( void ) {
	Cvar_Set( "g_player_maxhealth", "1200" );
	Cvar_Set( "g_gameskill", va( "%d", 0 ) );
	if ( sv_reloading->integer ) {
		Cvar_Set( "g_reloading", va( "%d", 2 ) );
	}
}

static void SV_DifficultyMedium( void ) {
	Cvar_Set( "g_player_maxhealth", "600" );
	Cvar_Set( "g_gameskill", va( "%d", 1 ) );
	if ( sv_reloading->integer ) {
		Cvar_Set( "g_reloading", va( "%d", 2 ) );
	}
}

static void SV_DifficultyHard( void ) {
	Cvar_Set( "g_player_maxhealth", "300" );
	Cvar_Set( "g_gameskill", va( "%d", 2 ) );
	if ( sv_reloading->integer ) {
		Cvar_Set( "g_reloading", va( "%d", 2 ) );
	}
}

static void SV_DifficultyFu( void ) {
	Cvar_Set( "g_player_maxhealth", "200" );
	Cvar_Set( "g_gameskill", va( "%d", 3 ) );
	if ( sv_reloading->integer ) {
		Cvar_Set( "g_reloading", va( "%d", 2 ) );
	}
}

/*
==================
SV_Map_f

Restart the server on a different map; a savegame name loads its map
==================
*/
static void SV_Map_f( void ) {
	char        *cmd;
	char        *map;
	qboolean cheat;
	qboolean loadgame;
	byte        *buffer;
	byte        *p;
	int len;
	char savemap[MAX_QPATH];
	char expanded[MAX_QPATH];
	char mapname[256];
	char campaign[256];

	map = Cmd_Argv( 1 );
	if ( !map ) {
		return;
	}

	if ( sv_reloading->integer && sv_reloading->integer != 2 ) {
		return;
	}

	loadgame = strstr( map, ".svg" ) != NULL;
	if ( loadgame ) {
		if ( Q_stricmpn( map, "save/", 5 ) && Q_stricmpn( map, "save\\", 5 ) ) {
			Com_sprintf( savemap, sizeof( savemap ), "save/%s", map );
		} else {
			strcpy( savemap, map );
		}

		if ( FS_ReadFile( savemap, NULL ) < 0 ) {
			Com_Printf( "Can't find savegame %s\n", savemap );
			return;
		}
		FS_ReadFile( savemap, (void **)&buffer );

		if ( ( !Q_stricmpn( savemap, "save/internal", 13 ) || !Q_stricmpn( savemap, "save\\internal", 13 ) )
			 && ( savemap[13] == '/' || savemap[13] == '\\' ) ) {
			Cvar_Set( "g_internalSaveGame", savemap );
		} else {
			Cvar_Set( "g_internalSaveGame", "" );
			Cvar_Set( "g_lastSaveGame", savemap );
		}

		// the map name and the campaign follow the save's version
		p = buffer + 5;
		len = p[-1];
		memcpy( mapname, p, len );
		mapname[len] = 0;
		p += len + 1;
		len = p[-1];
		memcpy( campaign, p, len );
		map = mapname;
		campaign[len] = 0;
		Cvar_Set( "ui_campaign", campaign );

		Hunk_FreeTempMemory( buffer );
	}

	// make sure the level exists before trying to change, so that
	// a typo at the server console won't end the game
	Com_sprintf( expanded, sizeof( expanded ), "maps/%s.bsp", map );
	if ( FS_ReadFile( expanded, NULL ) == -1 ) {
		Com_Printf( "Can't find map %s\n", expanded );
		return;
	}

	Cvar_Get( "g_gameskill", "1", CVAR_ROM | CVAR_LATCH | CVAR_SERVERINFO );

	cmd = Cmd_Argv( 0 );
	if ( !Q_stricmpn( cmd, "sp", 2 ) ) {
		cmd += 2;
		if ( !Q_stricmp( cmd, "devmap" ) ) {
			cheat = qtrue;
		} else {
			cheat = qfalse;
		}
	} else {
		if ( !Q_stricmp( cmd, "devmap" ) ) {
			cheat = qtrue;
		} else {
			cheat = qfalse;
		}
	}
	if ( com_developer->integer == 2 ) {
		cheat = qtrue;
	}
	if ( Cvar_VariableIntegerValue( "thereisacow" ) != 1337 ) {
		cheat = qfalse;
	}

	// save the map name here cause on a map restart we reload the config
	// and thus nuke the arguments of the map command
	Q_strncpyz( mapname, map, sizeof( mapname ) );

	// start up the map
	SV_SpawnServer( mapname, loadgame );

	// set the cheat value
	// if the level was started with "map <levelname>", then
	// cheats will not be allowed.  If started with "devmap <levelname>"
	// then cheats will be allowed
	if ( cheat ) {
		Cvar_Set( "sv_cheats", "1" );
	} else {
		Cvar_Set( "sv_cheats", "0" );
	}
}

void SV_ClearLoadGame( void ) {
	sv_loadGameName[0] = 0;
	sv_loadMapRestart = qfalse;
}

/*
================
SV_MapRestart

Completely restarts a level, but doesn't send a new gamestate to the clients.
This allows fair starts with variable load times.
================
*/
static qboolean SV_MapRestart( qboolean loadgame ) {
	int i;
	client_t    *client;
	netadr_t adr;

	SV_ClearLoadGame();

	// make sure we aren't restarting twice in the same frame
	if ( com_frameTime == sv.serverId ) {
		return qtrue;
	}

	// make sure server is running
	if ( !com_sv_running->integer ) {
		Com_Printf( "Game is not running.\n" );
		return qtrue;
	}

	Con_Close();

	sv_frameStarted = qfalse;
	sv.state = SS_LOADING;
	sv.saveRequested = qfalse;
	Cvar_Set( "cl_paused", "1" );

	XAnimSetUser( 1 );
	if ( SV_RestartGameProgs( loadgame ) ) {
		return qfalse;
	}

	CL_ClearState();

	// generate a new serverid
	sv.restartedServerId = sv.serverId;
	sv.serverId = com_frameTime;
	Cvar_Set( "sv_serverid", va( "%i", sv.serverId ) );

	for ( i = 0 ; i < MAX_CLIENTS_SP ; i++ ) {
		SV_FreeReliableCommandsForClient( &svs.clients[i] );
	}

	if ( i == MAX_CLIENTS_SP ) {
		Netchan_Init();
	}

	memset( &adr, 0, sizeof( adr ) );
	adr.type = NA_LOOPBACK;
	SV_DirectConnect( adr );
	CL_ConnectResponse( adr );

	// run a few frames to allow everything to settle
	sv_gameTime = 0;
	for ( i = 0 ; i < 5 ; i++ ) {
		SV_PreFrame();
		SV_RunFrame( qtrue, 0 );
	}

	if ( !loadgame ) {
		Cvar_Set( "cg_norender", "1" );
	}

	client = svs.clients;
	SV_ClientEnterWorld( client, qtrue, loadgame );

	CL_Restart();

	XAnimSetUser( 1 );
	SV_CheckLoadLevel( loadgame );

	SV_SendClientMessages();
	SV_SendClientGameState( client );
	CL_FirstSnapshot();

	Cvar_Set( "cl_paused", "0" );
	sv.state = SS_GAME;

	return qtrue;
}

/*
================
SV_CheckLoadGame

Runs the pending map restart or savegame load: a save of the running map
restarts it, any other loads its map
================
*/
qboolean SV_CheckLoadGame( void ) {
	char savemap[MAX_QPATH];
	char mapname[256];
	byte        *buffer;
	int len;

	if ( svs.clients && svs.clients->serverId != sv.serverId ) {
		SV_ClearLoadGame();
		return qfalse;
	}

	if ( sv_loadMapRestart ) {
		SV_MapRestart( qfalse );
		return qtrue;
	}

	if ( !sv_loadGameName[0] ) {
		return qfalse;
	}

	strcpy( savemap, sv_loadGameName );
	sv_loadGameName[0] = 0;

	if ( FS_ReadFile( savemap, NULL ) < 0 ) {
		Com_Printf( "Can't find savegame %s\n", savemap );
		return qfalse;
	}
	FS_ReadFile( savemap, (void **)&buffer );

	len = buffer[4];
	memcpy( mapname, buffer + 5, len );
	mapname[len] = 0;

	if ( ( !Q_stricmpn( savemap, "save/internal", 13 ) || !Q_stricmpn( savemap, "save\\internal", 13 ) )
		 && ( savemap[13] == '/' || savemap[13] == '\\' ) ) {
		Cvar_Set( "g_internalSaveGame", savemap );
	} else {
		Cvar_Set( "g_internalSaveGame", "" );
		Cvar_Set( "g_lastSaveGame", savemap );
	}

	MSS_StopSounds( 0 );
	Hunk_FreeTempMemory( buffer );

	if ( !com_sv_running->integer || Q_stricmp( mapname, sv_mapname->string ) || !SV_MapRestart( qtrue ) ) {
		if ( Cvar_VariableIntegerValue( "sv_cheats" ) ) {
			Cbuf_AddText( va( "spdevmap %s\n", savemap ) );
		} else {
			Cbuf_AddText( va( "spmap %s\n", savemap ) );
		}
	}
	return qtrue;
}

/*
================
SV_MapRestart_f
================
*/
static void SV_MapRestart_f( void ) {
	CL_FlushDebugData( qtrue );
	CL_ShutdownDebugData();
	R_ShutdownDebug();
	R_InitDebug();

	sv_loadMapRestart = qtrue;
	if ( !com_sv_running->integer ) {
		SV_CheckLoadGame();
	}
}

/*
==================
SV_LoadGame_f
==================
*/
static void SV_LoadGame_f( void ) {
	if ( sv_reloading->integer ) {
		if ( sv_reloading->integer != 32 ) {
			return;
		}
		Cvar_Set( "g_reloading", "0" );
	}

	Q_strncpyz( sv_loadGameName, Cmd_Argv( 1 ), sizeof( sv_loadGameName ) );
	if ( !sv_loadGameName[0] ) {
		Com_Printf( "You must specify a savegame to load\n" );
		return;
	}

	if ( Q_strncmp( sv_loadGameName, "save/", 5 ) && Q_strncmp( sv_loadGameName, "save\\", 5 ) ) {
		Q_strncpyz( sv_loadGameName, va( "save/%s", sv_loadGameName ), sizeof( sv_loadGameName ) );
	}

	if ( !strstr( sv_loadGameName, "." ) || Q_strncmp( strstr( sv_loadGameName, "." ) + 1, "svg", 3 ) ) {
		Q_strcat( sv_loadGameName, sizeof( sv_loadGameName ), ".svg" );
	}

	while ( strstr( sv_loadGameName, "\\" ) ) {
		*strstr( sv_loadGameName, "\\" ) = '/';
	}

	if ( !com_sv_running->integer ) {
		SV_CheckLoadGame();
	}
}

/*
==================
SV_GetRestartSaveGame

The autosave of the current map
==================
*/
void SV_GetRestartSaveGame( char *filename ) {
	char mapname[MAX_QPATH];
	int len;
	int i;

	Cvar_VariableStringBuffer( "mapname", mapname, sizeof( mapname ) );

	len = strlen( mapname );
	for ( i = 0 ; i < len ; i++ ) {
		if ( mapname[i] == '/' ) {
			mapname[i] = '-';
		} else if ( !Q_isnamechar( mapname[i] ) && mapname[i] != '\\' ) {
			Com_Printf( "SV_LoadGameRestart_f: '%s'.  Invalid character (%c) in filename. Must use alphanumeric characters only.\n", mapname, mapname[i] );
			filename[0] = 0;
			return;
		}
	}

	Com_sprintf( filename, MAX_QPATH, "save/autosave/%s.svg", mapname );
	if ( FS_ReadFile( filename, NULL ) < 0 ) {
		filename[0] = 0;
	}
}

static void SV_LoadGameRestart_f( void ) {
	Cvar_Set( "g_internalSaveGame", "" );

	SV_GetRestartSaveGame( sv_loadGameName );
	if ( !sv_loadGameName[0] ) {
		Com_Error( ERR_DROP, "EXE_ERR_NO_LAST_SAVE" );
	}

	if ( !com_sv_running->integer ) {
		SV_CheckLoadGame();
	}
}

static void SV_LoadGameContinue_f( void ) {
	Cvar_Set( "g_internalSaveGame", "" );

	Cvar_VariableStringBuffer( "g_lastSaveGame", sv_loadGameName, sizeof( sv_loadGameName ) );
	if ( FS_ReadFile( sv_loadGameName, NULL ) < 0 ) {
		SV_ClearLoadGame();
		Com_Error( ERR_DROP, "EXE_ERR_NO_LAST_SAVE" );
	}

	if ( !com_sv_running->integer ) {
		SV_CheckLoadGame();
	}
}

static void SV_ScriptUsage_f( void ) {
	Scr_DumpScriptThreads();
}

static void SV_StringUsage_f( void ) {
	MT_DumpTree();
}

/*
==================
SV_SaveGame_f

The save is written at the next frame
==================
*/
static void SV_SaveGame_f( void ) {
	if ( !com_sv_running->integer || sv.state != SS_GAME ) {
		Com_Printf( "Game is not running.\n" );
		return;
	}

	if ( sv_reloading->integer ) {
		Com_Printf( "savegame request ignored\n" );
		return;
	}

	Cmd_ArgvBuffer( 1, sv.saveName, sizeof( sv.saveName ) );
	if ( !strlen( sv.saveName ) ) {
		Com_Printf( "syntax: savegame <name>\n" );
		return;
	}

	// strip any extension
	if ( strrchr( sv.saveName, '.' ) ) {
		*strrchr( sv.saveName, '.' ) = 0;
	}

	Cmd_ArgvBuffer( 2, sv.saveDescription, sizeof( sv.saveDescription ) );
	Cmd_ArgvBuffer( 3, sv.saveScreenShotName, sizeof( sv.saveScreenShotName ) );
	sv.saveRequested = qtrue;
}

//===========================================================

/*
==================
SV_AddOperatorCommands
==================
*/
void SV_AddOperatorCommands( void ) {
	static qboolean initialized;

	if ( initialized ) {
		return;
	}
	initialized = qtrue;

	Cmd_AddServerCommand( "map_restart", SV_MapRestart_f );
	Cmd_AddServerCommand( "spmap", SV_Map_f );
	Cmd_AddServerCommand( "map", SV_Map_f );
	Cmd_AddServerCommand( "devmap", SV_Map_f );
	Cmd_AddServerCommand( "spdevmap", SV_Map_f );
	Cmd_AddServerCommand( "loadgame", SV_LoadGame_f );
	Cmd_AddServerCommand( "loadgame_restart", SV_LoadGameRestart_f );
	Cmd_AddServerCommand( "loadgame_continue", SV_LoadGameContinue_f );
	Cmd_AddServerCommand( "scriptUsage", SV_ScriptUsage_f );
	Cmd_AddServerCommand( "difficultyGimp", SV_DifficultyGimp );
	Cmd_AddServerCommand( "difficultyEasy", SV_DifficultyEasy );
	Cmd_AddServerCommand( "difficultyMedium", SV_DifficultyMedium );
	Cmd_AddServerCommand( "difficultyHard", SV_DifficultyHard );
	Cmd_AddServerCommand( "difficultyFu", SV_DifficultyFu );
	Cmd_AddServerCommand( "stringUsage", SV_StringUsage_f );
	Cmd_AddServerCommand( "savegame", SV_SaveGame_f );
}

/*
==================
SV_RemoveOperatorCommands
==================
*/
void SV_RemoveOperatorCommands( void ) {
}
