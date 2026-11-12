#include "server.h"
#include "../script/scr_local.h"
#include "../client/cl_refapi.h"
#include "../ui/ui_public.h"

#include <string.h>
#include <stdlib.h>


// client functions the server drives directly
void CL_MapLoading( void );
void CL_ConnectResponse( netadr_t from );
void CL_FirstSnapshot( void );
void CL_InitCGame( void );
void SCR_UpdateScreen( void );

void SV_ClearLoadGame( void );

static const char *sv_noReliableCommand = "";

/*
===============
SV_SetConfigstring
===============
*/
void SV_SetConfigstring( int index, const char *val ) {
	int len, i;
	client_t    *client;
	int maxChunkSize = MAX_STRING_CHARS - 24;

	if ( index < 0 || index >= MAX_CONFIGSTRINGS ) {
		Com_Error( ERR_DROP, "\x15SV_SetConfigstring: bad index %i\n", index );
	}

	if ( !val ) {
		val = "";
	}

	// don't bother broadcasting an update if no change
	if ( !strcmp( val, SV_GetConfigstringConst( index ) ) ) {
		return;
	}

	// change the string in sv
	SL_RemoveRefToString( sv.configstrings[index] );
	sv.configstrings[index] = SL_GetString_( val, 0, 18 );

	// send it to all the clients if we aren't
	// spawning a new server
	if ( sv.state == SS_GAME ) {
		// send the data to all relevent clients
		for ( i = 0, client = svs.clients; i < MAX_CLIENTS_SP ; i++, client++ ) {
			if ( client->state != CS_ACTIVE ) {
				continue;
			}

			len = strlen( val );
			if ( len >= maxChunkSize ) {
				int sent = 0;
				int remaining = len;
				char    *cmd;
				char buf[MAX_STRING_CHARS];

				while ( remaining > 0 ) {
					if ( sent == 0 ) {
						cmd = "bcs0";
					} else if ( remaining < maxChunkSize ) {
						cmd = "bcs2";
					} else {
						cmd = "bcs1";
					}
					Q_strncpyz( buf, &val[sent], maxChunkSize );

					SV_SendServerCommand( client, "%s %i %s", cmd, index, buf );

					sent += ( maxChunkSize - 1 );
					remaining -= ( maxChunkSize - 1 );
				}
			} else {
				// standard cs, just send it
				SV_SendServerCommand( client, "cs %i %s", index, val );
			}
		}
	}
}

/*
===============
SV_GetConfigstring
===============
*/
void SV_GetConfigstring( int index, char *buffer, int bufferSize ) {
	if ( bufferSize < 1 ) {
		Com_Error( ERR_DROP, "\x15SV_GetConfigstring: bufferSize == %i", bufferSize );
	}
	if ( index < 0 || index >= MAX_CONFIGSTRINGS ) {
		Com_Error( ERR_DROP, "\x15SV_GetConfigstring: bad index %i\n", index );
	}

	Q_strncpyz( buffer, SV_GetConfigstringConst( index ), bufferSize );
}

const char *SV_GetConfigstringConst( int index ) {
	return SL_ConvertToString( sv.configstrings[index] );
}

/*
================
SV_InitReliableCommandsForClient

The reliable commands live in one buffer per client; each slot points into it.
================
*/
void SV_InitReliableCommandsForClient( client_t *cl, int commands ) {
	cl->reliableCommandBufferSize = commands * RELIABLE_COMMAND_BYTES;
	cl->reliableCommandBuffer = Z_MallocInternal( cl->reliableCommandBufferSize );
	cl->reliableCommandLengths = Z_MallocInternal( commands * sizeof( *cl->reliableCommandLengths ) );
	cl->reliableCommands = Z_MallocInternal( commands * sizeof( *cl->reliableCommands ) );
	cl->reliableCommandBufferPos = cl->reliableCommandBuffer;
}

void SV_FreeReliableCommandsForClient( client_t *cl ) {
	if ( !cl->reliableCommandBufferSize ) {
		return;
	}
	Z_FreeInternal( cl->reliableCommandBuffer );
	Z_FreeInternal( cl->reliableCommandLengths );
	Z_FreeInternal( cl->reliableCommands );
	Com_Memset( &cl->reliableCommandBufferSize, 0, sizeof( cl->reliableCommandBufferSize ) );
}

const char *SV_GetReliableCommand( client_t *cl, int index ) {
	if ( !cl->reliableCommandBufferSize ) {
		return sv_noReliableCommand;
	}
	if ( !cl->reliableCommandLengths[index] ) {
		return sv_noReliableCommand;
	}
	return cl->reliableCommands[index];
}

/*
================
SV_AddReliableCommand

Stores the command at the buffer position, or in the first free run that holds
it; the position wraps to the start of the buffer.
================
*/
void SV_AddReliableCommand( client_t *cl, int index, const char *cmd ) {
	int i, j;
	int length;
	char    *p;

	if ( !cl->reliableCommandBufferSize ) {
		SV_DumpServerCommands( cl );
		Com_Error( ERR_DROP, "Reliable command buffer overflow" );
	}

	length = strlen( cmd );
	if ( cl->reliableCommandBufferPos + length + 1 - cl->reliableCommandBuffer >= cl->reliableCommandBufferSize ) {
		cl->reliableCommandBufferPos = cl->reliableCommandBuffer;
	}

	// is the space at the position still taken by an unacknowledged command
	p = cl->reliableCommandBufferPos;
	for ( j = length ; j ; j--, p++ ) {
		if ( *p ) {
			break;
		}
	}

	if ( j ) {
		p = cl->reliableCommandBuffer;
		for ( i = 0 ; i < cl->reliableCommandBufferSize ; i++, p++ ) {
			if ( *p || ( i && p[-1] ) ) {
				continue;
			}
			for ( j = 0 ; i < cl->reliableCommandBufferSize - 1 && j < length + 1 && !p[j] ; i++, j++ ) {
			}
			if ( j == length + 1 ) {
				cl->reliableCommandBufferPos = p;
				break;
			}
			if ( i == cl->reliableCommandBufferSize - 1 ) {
				SV_DumpServerCommands( cl );
				Com_Error( ERR_DROP, "Reliable command buffer overflow" );
			}
			p = cl->reliableCommandBuffer + i;
		}
	}

	cl->reliableCommands[index] = cl->reliableCommandBufferPos;
	cl->reliableCommandLengths[index] = length;
	for ( i = 0 ; i < length ; i++ ) {
		p = cl->reliableCommands[index] + i;
		*p = cmd[i];
		if ( *p == '%' ) {
			*p = '.';
		}
	}
	cl->reliableCommands[index][length] = 0;
	cl->reliableCommandBufferPos += length + 1;
}

/*
================
SV_FreeAcknowledgedReliableCommands

Clears the commands the client has acknowledged, back from the last one
================
*/
void SV_FreeAcknowledgedReliableCommands( client_t *cl ) {
	int ack;
	int realAck;

	if ( !cl->reliableCommandBufferSize ) {
		return;
	}

	realAck = cl->reliableAcknowledge & ( MAX_RELIABLE_COMMANDS_SP - 1 );
	ack = ( cl->reliableAcknowledge - 1 ) & ( MAX_RELIABLE_COMMANDS_SP - 1 );
	while ( cl->reliableCommands[ack] ) {
		memset( cl->reliableCommands[ack], 0, cl->reliableCommandLengths[ack] );
		cl->reliableCommands[ack] = NULL;
		cl->reliableCommandLengths[ack] = 0;
		ack--;
		if ( ack < 0 ) {
			ack = MAX_RELIABLE_COMMANDS_SP - 1;
		}
		if ( ack == realAck ) {
			break;
		}
	}
}

/*
===============
SV_Startup

Called when a host starts a map when it wasn't running
one before.  Successive map or map_restart commands will
NOT cause this to be called, unless the game is exited to
the menu system first.
===============
*/
void SV_Startup( void ) {
	if ( svs.initialized ) {
		Com_Error( ERR_FATAL, "\x15SV_Startup: svs.initialized" );
	}

	svs.clients = Z_MallocInternal( sizeof( client_t ) * MAX_CLIENTS_SP );
	if ( !svs.clients ) {
		Com_Error( ERR_FATAL, "\x15SV_Startup: unable to allocate svs.clients" );
	}
	svs.numSnapshotEntities = MAX_SNAPSHOT_ENTITIES_SP;
	svs.initialized = qtrue;

	Cvar_Set( "sv_running", "1" );
}

/*
================
SV_SetExpectedHunkUsage
================
*/
void SV_SetExpectedHunkUsage( const char *mapname ) {
	int len;
	fileHandle_t f;
	char        *buf;
	char        *parse;
	char        *token;

	len = FS_FOpenFileByMode( "hunkusage.dat", &f, FS_READ );
	if ( len >= 0 ) {
		buf = (char *)Z_MallocInternal( len + 1 );
		memset( buf, 0, len + 1 );
		FS_Read( buf, len, f );
		FS_FCloseFile( f );

		parse = buf;
		while ( 1 ) {
			token = Com_Parse( &parse );
			if ( !token || !token[0] ) {
				break;
			}

			if ( Q_strcasecmp( token, (char *)mapname ) ) {
				continue;
			}

			token = Com_Parse( &parse );
			if ( token && token[0] ) {
				Cvar_Set( "com_expectedhunkusage", token );
				Z_FreeInternal( buf );
				return;
			}
		}

		Z_FreeInternal( buf );
	}
	Cvar_Set( "com_expectedhunkusage", "-1" );
}

/*
================
SV_ClearServer
================
*/
void SV_ClearServer( void ) {
	int i;

	if ( svs.clients ) {
		for ( i = 0 ; i < MAX_CLIENTS_SP ; i++ ) {
			SV_FreeReliableCommandsForClient( &svs.clients[i] );
		}
	}

	for ( i = 0 ; i < MAX_CONFIGSTRINGS ; i++ ) {
		if ( sv.configstrings[i] ) {
			SL_RemoveRefToString( sv.configstrings[i] );
		}
	}
	Com_Memset( &sv, 0, sizeof( sv ) );

	sv_frameStarted = qfalse;
}

/*
================
SV_SpawnServer

Change the server to a new map, taking all connected
clients along with it.
This is NOT called for map_restart
================
*/
void SV_SpawnServer( const char *server, qboolean loadgame ) {
	static cvar_t *g_gameskill;
	int i;
	char systemInfo[MAX_STRING_CHARS];
	client_t    *client;
	netadr_t adr;

	SV_SetExpectedHunkUsage( va( "maps/%s.bsp", server ) );
	g_EnforceExist = Cvar_Get( "cl_xmodelcheck", "0", CVAR_ARCHIVE | CVAR_LATCH )->integer;
	SV_ClearLoadGame();

	if ( !g_gameskill ) {
		g_gameskill = Cvar_Get( "g_gameskill", "1", CVAR_ROM | CVAR_LATCH | CVAR_SERVERINFO );
	}

	// connect the client to the server and print some status stuff
	CL_MapLoading();

	// make sure all the client stuff is unloaded
	CL_ShutdownAll();

	// shut down the existing game if it is running
	SV_ShutdownGameProgs();

	Com_Printf( "------ Server Initialization ------\n" );
	Com_Printf( "Server: %s\n", server );

	// clear the whole hunk because we're (re)loading the server
	Hunk_Clear();

	// clear collision map data
	SV_ClearServer();

	FS_Shutdown( qtrue );
	FS_ClearPakReferences( 0 );

	srand( Sys_Milliseconds() );

	// clear physics interaction links
	FS_Restart( 0 );

	FS_ClearMemory();

	sv_frameStarted = qfalse;

	// wipe the entire per-level structure
	sv.state = SS_LOADING;
	Cvar_Set( "cl_paused", "1" );

	svs.nextSnapshotEntities = 0;

	Cvar_Set( "nextmap", "map_restart" );
	Cvar_Set( "mapname", server );

	// serverid should be different each time
	sv.serverId = com_frameTime;
	sv.restartedServerId = sv.serverId;
	Cvar_Set( "sv_serverid", va( "%i", sv.serverId ) );

	CL_StartHunkUsers();
	Cvar_Set( "r_uiFullScreen", "0" );
	VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_BRIEFING );
	SCR_UpdateScreen();
	Cvar_Set( "cl_paused", "1" );

	XAnimSetUser( 1 );
	if ( !Cvar_VariableValue( "sv_running" ) ) {
		Com_Restart();
		SV_Startup();
	} else {
		Com_InitDObj();
	}

	Netchan_Init();

	memset( &adr, 0, sizeof( adr ) );
	adr.type = NA_LOOPBACK;
	SV_DirectConnect( adr );
	CL_ConnectResponse( adr );

	// make sure we are not paused
	for ( i = 0 ; i < MAX_CONFIGSTRINGS ; i++ ) {
		sv.configstrings[i] = SL_GetString_( "", 0, 18 );
	}
	SCR_UpdateScreen();

	// load the map data
	CM_LoadMap( va( "maps/%s.bsp", server ), qfalse, &sv.checksumFeed );
	SCR_UpdateScreen();

	Com_LoadSoundAliases( va( "maps/%s.bsp", server ), 2 );
	SCR_UpdateScreen();

	// load and spawn all other entities
	SV_InitGameProgs( loadgame );
	SCR_UpdateScreen();

	// run a few frames to allow everything to settle
	sv_gameTime = 0;
	for ( i = 0 ; i < 5 ; i++ ) {
		SV_PreFrame();
		SV_RunFrame( qtrue, 0 );
	}
	SCR_UpdateScreen();

	Cvar_Set( "sv_paks", "" );
	Cvar_Set( "sv_pakNames", "" );

	// the server sends these to the clients so they will only
	// load pk3s also loaded at the server
	Cvar_Set( "sv_referencedPaks", FS_ReferencedPakChecksums() );
	Cvar_Set( "sv_referencedPakNames", FS_ReferencedPakNames() );

	// save systeminfo and serverinfo strings
	Q_strncpyz( systemInfo, Cvar_InfoString_Big( CVAR_SYSTEMINFO ), sizeof( systemInfo ) );
	cvar_modifiedFlags &= ~CVAR_SYSTEMINFO;
	SV_SetConfigstring( CS_SYSTEMINFO, systemInfo );

	SV_SetConfigstring( CS_SERVERINFO, Cvar_InfoString( CVAR_SERVERINFO ) );
	cvar_modifiedFlags &= ~CVAR_SERVERINFO;

	Cvar_Set( "cg_norender", "1" );

	Com_Printf( "-----------------------------------\n" );
	SCR_UpdateScreen();

	client = svs.clients;
	SV_ClientEnterWorld( client, qfalse, loadgame );
	SCR_UpdateScreen();

	SV_SendClientGameState( client );
	SCR_UpdateScreen();

	CL_InitCGame();
	XAnimSetUser( 1 );
	SCR_UpdateScreen();

	SV_CheckLoadLevel( loadgame );
	SCR_UpdateScreen();

	SV_SendClientMessages();
	SCR_UpdateScreen();

	Com_EventLoop();
	SCR_UpdateScreen();

	SV_SendClientGameState( client );
	CL_FirstSnapshot();

	Cvar_Set( "cl_paused", "1" );
	sv.state = SS_GAME;
}

/*
===============
SV_Init

Only called at main exe startup, not for each game
===============
*/
void SV_Init( void ) {
	SV_AddOperatorCommands();

	// serverinfo vars
	sv_gameskill = Cvar_Get( "g_gameskill", "1", CVAR_SERVERINFO | CVAR_LATCH );
	sv_mapname = Cvar_Get( "mapname", "nomap", CVAR_SERVERINFO | CVAR_ROM );
	sv_showCommands = Cvar_Get( "sv_showCommands", "0", 0 );

	// systeminfo
	Cvar_Get( "sv_cheats", "0", CVAR_SYSTEMINFO | CVAR_ROM );
	sv_serverid = Cvar_Get( "sv_serverid", "0", CVAR_SYSTEMINFO | CVAR_ROM );
	Cvar_Get( "sv_paks", "", CVAR_SYSTEMINFO | CVAR_ROM );
	Cvar_Get( "sv_pakNames", "", CVAR_SYSTEMINFO | CVAR_ROM );
	Cvar_Get( "sv_referencedPaks", "", CVAR_SYSTEMINFO | CVAR_ROM );
	Cvar_Get( "sv_referencedPakNames", "", CVAR_SYSTEMINFO | CVAR_ROM );

	// server vars
	Cvar_Get( "nextmap", "", CVAR_TEMP );
	sv_killserver = Cvar_Get( "sv_killserver", "0", 0 );
	sv_reloading = Cvar_Get( "g_reloading", "0", CVAR_ROM );
	sv_framerate_smoothing = Cvar_Get( "sv_framerate_smoothing", "1", 0 );
}

/*
================
SV_Shutdown

Called when each game quits,
before Sys_Quit or Sys_Error
================
*/
void SV_Shutdown( const char *finalmsg ) {
	if ( !com_sv_running || !com_sv_running->integer ) {
		return;
	}

	Com_Printf( "----- Server Shutdown -----\n" );

	SV_ShutdownGameProgs();

	// free current level
	SV_ClearServer();

	// free server static data
	if ( svs.clients ) {
		Z_FreeInternal( svs.clients );
	}
	memset( &svs, 0, sizeof( svs ) );

	Cvar_Set( "sv_running", "0" );

	Com_Printf( "---------------------------\n" );

	// disconnect any local clients
	CL_Disconnect( qfalse );
}
