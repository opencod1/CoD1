#include "server.h"
#include "../script/scr_local.h"

#include <string.h>
#include <stdlib.h>
#include <malloc.h>

static qboolean sv_commandsInitialized;


/* toggled on every map spawn or restart */
#define SV_SNAPFLAG_SERVERCOUNT     4

void SV_MapRestart_f( void );

client_t *SV_GetPlayerByName( void ) {
	client_t    *cl;
	int i;
	const char  *s;
	char cleanName[64];

	if ( !com_sv_running->integer ) {
		return NULL;
	}

	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "No player specified.\n" );
		return NULL;
	}

	s = Cmd_Argv( 1 );

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( !cl->state ) {
			continue;
		}
		if ( !Q_stricmp( cl->name, s ) ) {
			return cl;
		}

		Q_strncpyz( cleanName, cl->name, sizeof( cleanName ) );
		Q_CleanStr( cleanName );

		if ( !Q_stricmp( cleanName, s ) ) {
			return cl;
		}
	}

	Com_Printf( "Player %s is not on the server\n", s );
	return NULL;
}

client_t *SV_GetPlayerByNum( void ) {
	client_t    *cl;
	int i;
	int idnum;
	const char  *s;

	if ( !com_sv_running->integer ) {
		return NULL;
	}

	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "No player specified.\n" );
		return NULL;
	}

	s = Cmd_Argv( 1 );

	for ( i = 0 ; s[i] ; i++ ) {
		if ( s[i] < '0' || s[i] > '9' ) {
			Com_Printf( "Bad slot number: %s\n", s );
			return NULL;
		}
	}

	idnum = atoi( s );
	if ( idnum < 0 || idnum >= sv_maxclients->integer ) {
		Com_Printf( "Bad client slot: %i\n", idnum );
		return NULL;
	}

	cl = &svs.clients[idnum];
	if ( cl->state == CS_FREE ) {
		Com_Printf( "Client %i is not active\n", idnum );
		return NULL;
	}
	return cl;
}

/*
==================
SV_GetMapBaseName

Strips a leading "mp/" and a trailing ".bsp" from a map name
==================
*/
const char *SV_GetMapBaseName( const char *mapname ) {
	char basename[MAX_QPATH];
	int len;

	if ( !Q_stricmpn( mapname, "mp", 2 ) && ( mapname[2] == '/' || mapname[2] == '\\' ) ) {
		mapname += 3;
	}

	len = strlen( mapname );
	if ( !strcmp( mapname + len - 4, ".bsp" ) ) {
		len -= 4;
	}
	memcpy( basename, mapname, len );
	basename[len] = 0;

	return va( "%s", basename );
}

void SV_Map_f( void ) {
	const char  *map;
	const char  *basename;
	const char  *expanded;
	qboolean cheats;
	char mapname[MAX_QPATH];

	map = Cmd_Argv( 1 );
	if ( !map[0] ) {
		return;
	}

	basename = SV_GetMapBaseName( map );
	expanded = va( "maps/mp/%s.bsp", basename );
	if ( FS_ReadFile( expanded, NULL ) == -1 ) {
		Com_Printf( "Can't find map %s\n", expanded );
		return;
	}

	cheats = ( Q_stricmp( Cmd_Argv( 0 ), "devmap" ) == 0 );

	// a paused server would never finish loading the map
	if ( com_sv_running->integer && com_timescale->value <= 0 ) {
		Cvar_SetValue( "timescale", 1 );
	}

	if ( com_sv_running->integer && !_stricmp( basename, sv_mapname->string ) ) {
		SV_MapRestart_f();
	} else {
		Q_strncpyz( mapname, basename, sizeof( mapname ) );
		SV_SpawnServer( mapname );
	}

	if ( cheats ) {
		Cvar_Set( "sv_cheats", "1" );
	} else {
		Cvar_Set( "sv_cheats", "0" );
	}
}

void SV_MapRestart_f( void ) {
	int i;
	client_t    *client;
	const char  *denied;
	char mapname[MAX_QPATH];
	int matchState;

	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	if ( com_timescale->value <= 0 ) {
		Cvar_SetValue( "timescale", 1 );
	}

	Cvar_Get( "g_gametype", "dm", CVAR_SERVERINFO | CVAR_LATCH );

	matchState = VM_Call( vm, GAME_GET_SAVE_PERSIST );

	if ( matchState ) {
		// keep the gametype the match was started with
		Cvar_Set( "g_gametype", sv.gametype );
	} else {
		if ( _stricmp( sv.gametype, sv_gametype->string ) ) {
			Com_Printf( "g_gametype variable change -- restarting.\n" );
			Q_strncpyz( mapname, Cvar_VariableString( "mapname" ), sizeof( mapname ) );
			SV_SpawnServer( mapname );
			return;
		}

		if ( sv_maxclients->modified ) {
			Com_Printf( "sv_maxclients variable change -- restarting.\n" );
			Q_strncpyz( mapname, Cvar_VariableString( "mapname" ), sizeof( mapname ) );
			SV_SpawnServer( mapname );
			return;
		}
	}

	if ( com_frameTime == sv.serverId ) {
		return;
	}

	SV_InitCvar();
	SV_InitArchivedSnapshot();
	svs.snapFlagServerBit ^= SV_SNAPFLAG_SERVERCOUNT;

	sv_rollingServerId = ( sv_rollingServerId & 0xF0 ) + ( ( sv_rollingServerId + 1 ) & 0x0F );
	Cvar_Set( "sv_serverid", va( "%i", sv_rollingServerId ) );

	sv.serverId = com_frameTime;
	sv.state = SS_LOADING;
	sv.restarting = qtrue;
	Cvar_Set( "sv_serverRestarting", "1" );

	XAnimSetUser( 1 );
	SV_RestartGameProgs( matchState );

	for ( i = 0 ; i < 3 ; i++ ) {
		svs.time += 100;
		svs.gameTime += 100;
		SV_RunFrame();
	}

	for ( i = 0 ; i < sv_maxclients->integer ; i++ ) {
		client = &svs.clients[i];

		if ( client->state < CS_CONNECTED ) {
			continue;
		}

		SV_AddServerCommand( client, 1, matchState ? "n" : "B" );

		denied = (const char *)VM_Call( vm, GAME_CLIENT_CONNECT, i,
										client->scriptId );
		if ( denied ) {
			SV_DropClient( client, denied );
			Com_Printf( "SV_MapRestart_f: dropped client %i - denied!\n", i );
			continue;
		}

		if ( client->state == CS_ACTIVE ) {
			SV_ClientEnterWorld( client, &client->lastUsercmd );
		}
	}

	sv.state = SS_GAME;
	sv.restarting = qfalse;
	Cvar_Set( "sv_serverRestarting", "0" );
}

char *SV_GetMapRotationToken( void ) {
	char    *data_p;
	char    *token;
	char    *remainder;

	data_p = sv_mapRotationCurrent->string;

	if ( parseInfo->ungetReady ) {
		parseInfo->ungetReady = qfalse;
		data_p = parseInfo->backup_text;
		parseInfo->lines = parseInfo->backup_lines;
	}

	token = Com_ParseExt( &data_p, qtrue );

	if ( !data_p ) {
		Cvar_Set( "sv_mapRotationCurrent", "" );
		return NULL;
	}

	/* setting the cvar frees the string data_p points into */
	remainder = (char *)_alloca( strlen( data_p ) + 1 );
	strcpy( remainder, data_p );
	Cvar_Set( "sv_mapRotationCurrent", remainder );
	return token;
}

void SV_MapRotate_f( void ) {
	char    *token;
	char    *value;

	Com_Printf( "map_rotate...\n\n" );
	Com_Printf( "\"sv_mapRotation\" is:\"%s\"\n\n", sv_mapRotation->string );
	Com_Printf( "\"sv_mapRotationCurrent\" is:\"%s\"\n\n",
				sv_mapRotationCurrent->string );

	if ( !sv_mapRotationCurrent->string[0] ) {
		Cvar_Set( "sv_mapRotationCurrent", sv_mapRotation->string );
	}

	token = SV_GetMapRotationToken();
	if ( !token ) {
		Cvar_Set( "sv_mapRotationCurrent", sv_mapRotation->string );
		token = SV_GetMapRotationToken();
	}

	for ( ;; ) {
		if ( !token ) {
			Com_Printf( "No map specified in sv_mapRotation - forcing map_restart.\n" );
			SV_MapRestart_f();
			return;
		}

		if ( !_stricmp( token, "gametype" ) ) {
			value = SV_GetMapRotationToken();
			if ( !value ) {
				Com_Printf( "No gametype specified after 'gametype' keyword "
							"in sv_mapRotation - forcing map_restart.\n" );
				SV_MapRestart_f();
				return;
			}

			Com_Printf( "Setting g_gametype: %s.\n", value );
			if ( com_sv_running->integer
				 && _stricmp( sv_gametype->string, value ) ) {
				VM_Call( vm, GAME_SET_SAVE_PERSIST, 0 );
			}
			Cvar_Set( "g_gametype", value );

			token = SV_GetMapRotationToken();
			continue;
		}

		if ( !_stricmp( token, "map" ) ) {
			value = SV_GetMapRotationToken();
			if ( !value ) {
				Com_Printf( "No map specified after 'map' keyword in "
							"sv_mapRotation - forcing map_restart.\n" );
				SV_MapRestart_f();
				return;
			}

			Com_Printf( "Setting map: %s.\n", value );
			Cbuf_ExecuteText( EXEC_NOW, va( "map %s\n", value ) );
			return;
		}

		Com_Printf( "Unknown keyword '%s' in sv_mapRotation.\n", token );
		token = SV_GetMapRotationToken();
	}
}

/*
==================
SV_KickClient

Drops a kicked client; returns its guid, and its cleaned name in playerName
==================
*/
int SV_KickClient( client_t *cl, char *playerName, int nameBufferLen ) {
	int guid;

	if ( cl->netchan.remoteAddress.type == NA_LOOPBACK ) {
		SV_SendServerCommand( NULL, 0, "e \"EXE_CANNOTKICKHOSTPLAYER\"" );
		return 0;
	}

	if ( playerName ) {
		Q_strncpyz( playerName, cl->name, nameBufferLen );
		Q_CleanStr( playerName );
	}

	guid = cl->guid;
	SV_DropClient( cl, "EXE_PLAYERKICKED" );
	cl->lastPacketTime = svs.time;

	return guid;
}

int SV_KickUser_f( char *playerName, int nameBufferLen ) {
	client_t    *cl;
	int i;
	const char  *cmd;

	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return 0;
	}

	if ( Cmd_Argc() != 2 ) {
		cmd = Cmd_Argv( 0 );
		Com_Printf( "Usage: %s <player name>\n%s all = kick everyone\n", cmd, cmd );
		return 0;
	}

	cl = SV_GetPlayerByName();
	if ( !cl ) {
		if ( !Q_stricmp( Cmd_Argv( 1 ), "all" ) ) {
			for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
				if ( !cl->state ) {
					continue;
				}
				SV_KickClient( cl, NULL, 0 );
			}
		}
		return 0;
	}

	return SV_KickClient( cl, playerName, nameBufferLen );
}

int SV_KickClient_f( char *playerName, int nameBufferLen ) {
	client_t    *cl;

	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return 0;
	}

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: %s <client number>\n", Cmd_Argv( 0 ) );
		return 0;
	}

	cl = SV_GetPlayerByNum();
	if ( !cl ) {
		return 0;
	}

	return SV_KickClient( cl, playerName, nameBufferLen );
}

void SV_TempBan_f( void ) {
	int guid;
	char cleanName[64];

	guid = SV_KickUser_f( cleanName, sizeof( cleanName ) );
	if ( guid ) {
		Com_Printf( "%s (guid %i) was kicked for cheating\n", cleanName, guid );
		SV_BanGuidBriefly( guid );
	}
}

void SV_Ban_f( void ) {
	client_t    *cl;

	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: banUser <player name>\n" );
		return;
	}

	cl = SV_GetPlayerByName();
	if ( !cl ) {
		return;
	}

	SV_BanClient( cl );
}

void SV_BanNum_f( void ) {
	client_t    *cl;

	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: banClient <client number>\n" );
		return;
	}

	cl = SV_GetPlayerByNum();
	if ( !cl ) {
		return;
	}

	SV_BanClient( cl );
}

void SV_Unban_f( void ) {
	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: unban <client name>\n" );
		return;
	}

	SV_UnbanClient( Cmd_Argv( 1 ) );
}

void SV_Drop_f( void ) {
	SV_KickUser_f( NULL, 0 );
}

void SV_DropNum_f( void ) {
	SV_KickClient_f( NULL, 0 );
}

void SV_TempBanNum_f( void ) {
	int guid;
	char cleanName[64];

	guid = SV_KickClient_f( cleanName, sizeof( cleanName ) );
	if ( guid ) {
		Com_Printf( "%s (guid %i) was kicked for cheating\n", cleanName, guid );
		SV_BanGuidBriefly( guid );
	}
}

void SV_Status_f( void ) {
	int i;
	int j;
	int l;
	int ping;
	client_t        *cl;
	const char      *s;

	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	Com_Printf( "map: %s\n", sv_mapname->string );
	Com_Printf( "num score ping guid   name            lastmsg address               qport rate\n" );
	Com_Printf( "--- ----- ---- ------ --------------- ------- --------------------- ----- -----\n" );

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( !cl->state ) {
			continue;
		}

		Com_Printf( "%3i ", i );
		Com_Printf( "%5i ", SV_GetClientScore( cl ) );

		if ( cl->state == CS_CONNECTED ) {
			Com_Printf( "CNCT " );
		} else if ( cl->state == CS_ZOMBIE ) {
			Com_Printf( "ZMBI " );
		} else {
			ping = cl->ping < 9999 ? cl->ping : 9999;
			Com_Printf( "%4i ", ping );
		}

		Com_Printf( "%6i ", cl->guid );

		Com_Printf( "%s^7", cl->name );
		l = 16 - Q_DrawStrlen( cl->name );
		for ( j = 0 ; j < l ; j++ ) {
			Com_Printf( " " );
		}

		Com_Printf( "%7i ", svs.time - cl->lastPacketTime );

		s = NET_AdrToString( cl->netchan.remoteAddress );
		Com_Printf( "%s", s );
		l = 22 - (int)strlen( s );
		for ( j = 0 ; j < l ; j++ ) {
			Com_Printf( " " );
		}

		Com_Printf( "%5i", cl->netchan.qport );
		Com_Printf( " %5i", cl->rate );
		Com_Printf( "\n" );
	}

	Com_Printf( "\n" );
}

void SV_ConSay_f( void ) {
	char    *p;
	char text[1024];

	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	if ( Cmd_Argc() < 2 ) {
		return;
	}

	strcpy( text, "console: " );
	p = Cmd_Args( 1 );

	if ( *p == '"' ) {
		p++;
		p[strlen( p ) - 1] = 0;
	}

	strcat( text, p );

	SV_SendServerCommand( NULL, 0, "h \"\x15%s\"", text );
}

void SV_ConTell_f( void ) {
	char    *p;
	client_t    *cl;
	int clientNum;
	char text[1024];

	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	if ( Cmd_Argc() < 3 ) {
		return;
	}

	clientNum = atoi( Cmd_Argv( 1 ) );
	if ( clientNum < 0 || clientNum >= sv_maxclients->integer ) {
		return;
	}

	cl = &svs.clients[clientNum];
	if ( cl->state != CS_ACTIVE ) {
		return;
	}

	strcpy( text, "console: " );
	p = Cmd_Args( 2 );

	if ( *p == '"' ) {
		p++;
		p[strlen( p ) - 1] = 0;
	}

	strcat( text, p );

	SV_SendServerCommand( cl, 0, "h \"\x15%s\"", text );
}

void SV_Heartbeat_f( void ) {
	svs.nextHeartbeatTime = 0x80000000;
}

void SV_Serverinfo_f( void ) {
	Com_Printf( "Server info settings:\n" );
	Info_Print( Cvar_InfoString( CVAR_SERVERINFO | CVAR_SERVERINFO_NOUPDATE ) );
}

void SV_Systeminfo_f( void ) {
	Com_Printf( "System info settings:\n" );
	Info_Print( Cvar_InfoString( CVAR_SYSTEMINFO ) );
}

void SV_DumpUser_f( void ) {
	client_t    *cl;

	if ( !com_sv_running->integer ) {
		Com_Printf( "Server is not running.\n" );
		return;
	}

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: info <userid>\n" );
		return;
	}

	cl = SV_GetPlayerByName();
	if ( !cl ) {
		return;
	}

	Com_Printf( "userinfo\n" );
	Com_Printf( "--------\n" );
	Info_Print( cl->userinfo );
}

void SV_KillServer_f( void ) {
	Com_Shutdown( "EXE_SERVERKILLED" );
}

static void SV_GameCompleteStatus_f( void ) {
	SV_MasterGameCompleteStatus();
}

void SV_ScriptUsage_f( void ) {
	Scr_DumpScriptThreads();
}

void SV_StringUsage_f( void ) {
	MT_DumpTree();
}

void SV_SetDrawFriend_f( void ) {
	const char  *value;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: %s <integer>\n", Cmd_Argv( 0 ) );
		return;
	}

	value = Cmd_Argv( 1 );
	Cvar_Set( "scr_drawfriend", value );
	Cvar_Set( "ui_drawfriend", value );
}

void SV_SetFriendlyFire_f( void ) {
	const char  *value;

	if ( Cmd_Argc() == 1 ) {
		Com_Printf( "Usage: %s <integer>\n", Cmd_Argv( 0 ) );
		return;
	}

	value = Cmd_Argv( 1 );
	Cvar_Set( "scr_friendlyfire", value );
	Cvar_Set( "ui_friendlyfire", value );
}

void SV_SetKillcam_f( void ) {
	const char  *value;

	if ( Cmd_Argc() == 1 ) {
		Com_Printf( "Usage: %s <integer>\n", Cmd_Argv( 0 ) );
		return;
	}

	value = Cmd_Argv( 1 );
	Cvar_Set( "scr_killcam", value );
	Cvar_Set( "ui_killcam", value );
}

void SV_AddOperatorCommands( void ) {
	if ( sv_commandsInitialized ) {
		return;
	}
	sv_commandsInitialized = qtrue;

	Cmd_AddCommand( "heartbeat", SV_Heartbeat_f );
	Cmd_AddCommand( "kick", SV_Drop_f );
	Cmd_AddCommand( "banUser", SV_Ban_f );
	Cmd_AddCommand( "banClient", SV_BanNum_f );
	Cmd_AddCommand( "tempBanUser", SV_TempBan_f );
	Cmd_AddCommand( "tempBanClient", SV_TempBanNum_f );
	Cmd_AddCommand( "unbanUser", SV_Unban_f );
	Cmd_AddCommand( "clientkick", SV_DropNum_f );
	Cmd_AddCommand( "status", SV_Status_f );
	Cmd_AddCommand( "serverinfo", SV_Serverinfo_f );
	Cmd_AddCommand( "systeminfo", SV_Systeminfo_f );
	Cmd_AddCommand( "dumpuser", SV_DumpUser_f );
	Cmd_AddCommand( "map_restart", SV_MapRestart_f );
	Cmd_AddCommand( "map", SV_Map_f );
	Cmd_AddCommand( "map_rotate", SV_MapRotate_f );
	Cmd_AddCommand( "gameCompleteStatus", SV_GameCompleteStatus_f );
	Cmd_AddCommand( "devmap", SV_Map_f );
	Cmd_AddCommand( "killserver", SV_KillServer_f );

	if ( com_dedicated->integer ) {
		SV_AddDedicatedCommands();
	}

	Cmd_AddCommand( "scriptUsage", SV_ScriptUsage_f );
	Cmd_AddCommand( "stringUsage", SV_StringUsage_f );
	Cmd_AddCommand( "setdrawfriend", SV_SetDrawFriend_f );
	Cmd_AddCommand( "setfriendlyfire", SV_SetFriendlyFire_f );
	Cmd_AddCommand( "setkillcam", SV_SetKillcam_f );
}

void SV_RemoveOperatorCommands( void ) {
}

void SV_AddDedicatedCommands( void ) {
	Cmd_AddCommand( "say", SV_ConSay_f );
	Cmd_AddCommand( "tell", SV_ConTell_f );
}

void SV_RemoveDedicatedCommands( void ) {
	Cmd_RemoveCommand( "say" );
	Cmd_RemoveCommand( "tell" );
}
