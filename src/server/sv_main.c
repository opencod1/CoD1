#include "server.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>

server_t sv;                        // local server
serverStatic_t svs;                 // persistant server info

cvar_t  *sv_killserver;             // menu system can set to 1 to shut server down
cvar_t  *sv_gameskill;
cvar_t  *sv_mapname;
cvar_t  *sv_showCommands;
int sv_gameTime;
qboolean sv_frameStarted;
cvar_t  *sv_framerate_smoothing;
cvar_t  *sv_serverid;
cvar_t  *sv_reloading;

// client functions the server frame drives
qboolean CL_IsCGameRendering( void );
void CL_SetFrametime( int frametime, int animFrametime );

#pragma warning( disable : 4035 )   // no return value

/*
==================
SV_ReadTimeStampCounter

The processor's cycle counter, low 32 bits
==================
*/
int SV_ReadTimeStampCounter( void ) {
	__asm {
		push edx
		rdtsc
		pop edx
	}
}

#pragma warning( default : 4035 )

/*
=============================================================================

EVENT MESSAGES

=============================================================================
*/

/*
===============
SV_ExpandNewlines

Converts newlines to "\n" so a line prints nicer
===============
*/
char *SV_ExpandNewlines( const char *string ) {
	static char buf[1024];
	int l;

	l = 0;
	while ( *string && l < sizeof( buf ) - 3 ) {
		if ( *string == '\n' ) {
			buf[l++] = '\\';
			buf[l++] = 'n';
		} else if ( *string != 20 && *string != 21 ) {
			buf[l++] = *string;
		}
		string++;
	}
	buf[l] = 0;

	return buf;
}

void SV_DumpServerCommands( client_t *client ) {
	int i;

	Com_Printf( "===== pending server commands =====\n" );
	for ( i = client->reliableAcknowledge + 1 ; i <= client->reliableSequence ; i++ ) {
		Com_Printf( "cmd %5d: %s\n", i, client->reliableCommands[i & ( MAX_RELIABLE_COMMANDS_SP - 1 )] );
	}
}

/*
======================
SV_AddServerCommand

The given command will be transmitted to the client, and is guaranteed to
not have future snapshot_t executed before it is executed
======================
*/
void SV_AddServerCommand( client_t *client, const char *cmd ) {
	// if we would be losing an old command that hasn't been acknowledged,
	// we must drop the connection
	if ( client->reliableSequence - client->reliableAcknowledge == MAX_RELIABLE_COMMANDS_SP ) {
		SV_DumpServerCommands( client );
		Com_Error( ERR_DROP, "Server command overflow" );
	}
	client->reliableSequence++;
	SV_AddReliableCommand( client, client->reliableSequence & ( MAX_RELIABLE_COMMANDS_SP - 1 ), cmd );
}

/*
=================
SV_SendServerCommand

Sends a reliable command string to be interpreted by
the client game module: "cp", "print", "chat", etc
A NULL client will broadcast to all clients
=================
*/
void QDECL SV_SendServerCommand( client_t *cl, const char *fmt, ... ) {
	va_list argptr;
	byte message[MAX_MSGLEN];
	client_t    *client;
	int j;

	va_start( argptr, fmt );
	vsprintf( (char *)message, fmt, argptr );
	va_end( argptr );

	if ( cl != NULL ) {
		SV_AddServerCommand( cl, (char *)message );
		return;
	}

	// send the data to all relevent clients
	for ( j = 0, client = svs.clients; j < MAX_CLIENTS_SP ; j++, client++ ) {
		if ( client->state != CS_ACTIVE ) {
			continue;
		}
		SV_AddServerCommand( client, (char *)message );
	}
}

/*
=================
SV_ConnectionlessPacket

A connectionless packet has four leading 0xff
characters to distinguish it from a game channel.
Clients that are in the game can still send
connectionless packets.
=================
*/
void SV_ConnectionlessPacket( netadr_t from, msg_t *msg ) {
	char    *s;
	char    *c;

	MSG_BeginReadingOOB( msg );
	MSG_ReadLong( msg );        // skip the -1 marker

	s = MSG_ReadStringLine( msg );

	Cmd_TokenizeString( s );

	c = Cmd_Argv( 0 );
	Com_DPrintf( "SV packet %s : %s\n", NET_AdrToString( from ), c );

	if ( !Q_stricmp( c, "disconnect" ) ) {
		// if a client starts up a local server, we may see some spurious
		// server disconnect messages when their new server sees our final
		// sequenced messages to the old client
	} else {
		Com_DPrintf( "bad connectionless packet from %s:\n%s\n", NET_AdrToString( from ), s );
	}
}

/*
=================
SV_PacketEvent
=================
*/
void SV_PacketEvent( netadr_t from, msg_t *msg ) {
	int i;
	client_t    *cl;
	int qport;

	// check for connectionless packet (0xffffffff) first
	if ( msg->cursize >= 4 && *(int *)msg->data == -1 ) {
		SV_ConnectionlessPacket( from, msg );
		return;
	}

	if ( !++com_skelTimeStamp ) {
		com_skelTimeStamp = 1;
	}
	bSV_AllowedAllocSkel = 1;

	// read the qport out of the message so we can fix up
	// stupid address translating routers
	MSG_BeginReadingOOB( msg );
	MSG_ReadLong( msg );                // sequence number
	qport = MSG_ReadShort( msg ) & 0xffff;

	// find which client the message is from
	for ( i = 0, cl = svs.clients ; i < MAX_CLIENTS_SP ; i++, cl++ ) {
		if ( cl->state == CS_FREE ) {
			continue;
		}
		if ( !NET_CompareBaseAdr( from, cl->netchan.remoteAddress ) ) {
			continue;
		}
		// it is possible to have multiple clients from a single IP
		// address, so they are differentiated by the qport variable
		if ( cl->netchan.qport != qport ) {
			continue;
		}

		// the IP port can't be used to differentiate them, because
		// some address translating routers periodically change UDP
		// port assignments
		if ( cl->netchan.remoteAddress.port != from.port ) {
			Com_Printf( "SV_ReadPackets: fixing up a translated port\n" );
			cl->netchan.remoteAddress.port = from.port;
		}

		// make sure it is a valid, in sequence packet
		if ( SV_Netchan_Process( cl, msg ) ) {
			SV_ExecuteClientMessage( cl, msg );
		}
		goto done;
	}

	// if we received a sequenced packet from an address we don't recognize,
	// send an out of band disconnect packet to it
	NET_OutOfBandPrint( NS_SERVER, from, "disconnect" );

done:
	bSV_AllowedAllocSkel = 0;
	Hunk_ClearTempMemory();
}

/*
==================
SV_Vid_Restart

Saves the game for the restart; the save loads it back
==================
*/
void SV_Vid_Restart( void ) {
	Cbuf_AddText( "savegame internal\\vid_restart\n" );
}

void SV_Snd_Restart( void ) {
	Cbuf_AddText( "savegame internal\\snd_restart\n" );
}

/*
==================
SV_PreFrame
==================
*/
void SV_PreFrame( void ) {
	CL_FlushDebugData( qtrue );

	// update infostrings if anything has been changed
	if ( cvar_modifiedFlags & CVAR_SERVERINFO ) {
		SV_SetConfigstring( CS_SERVERINFO, Cvar_InfoString( CVAR_SERVERINFO ) );
		cvar_modifiedFlags &= ~CVAR_SERVERINFO;
	}
	if ( cvar_modifiedFlags & CVAR_SYSTEMINFO ) {
		SV_SetConfigstring( CS_SYSTEMINFO, Cvar_InfoString_Big( CVAR_SYSTEMINFO ) );
		cvar_modifiedFlags &= ~CVAR_SYSTEMINFO;
	}

	VM_Call( vm, GAME_PRE_FRAME );
}

/*
==================
SV_RunFrame
==================
*/
void SV_RunFrame( qboolean newFrame, int smoothTime ) {
	if ( !++com_skelTimeStamp ) {
		com_skelTimeStamp = 1;
	}
	bSV_AllowedAllocSkel = 1;
	VM_Call( vm, GAME_RUN_FRAME, newFrame, smoothTime );
	bSV_AllowedAllocSkel = 0;
	Hunk_ClearTempMemory();
}

/*
==================
SV_Frame

Player movement occurs as a result of packet events, which
happen before SV_Frame is called
==================
*/
void SV_Frame( int msec ) {
	int frameMsec;
	int time;

	// the menu kills the server with this cvar
	if ( sv_killserver->integer ) {
		Com_Shutdown( "EXE_SERVERKILLED" );
		Cvar_Set( "sv_killserver", "0" );
		return;
	}

	if ( !com_sv_running->integer ) {
		CL_SetFrametime( msec, 0 );
		return;
	}

	if ( sv.saveRequested ) {
		const char *description;
		const char *screenShotName;

		// save once the game has caught up with the last frame
		time = VM_Call( vm, GAME_GET_TIME );
		if ( sv_gameTime != time ) {
			msec = time - sv_gameTime;
			sv_gameTime = time;
			sv.timeResidual = FRAMETIME - 1;
			CL_SetFrametime( msec, msec );
			return;
		}

		sv.saveRequested = qfalse;
		if ( strlen( sv.saveDescription ) > 0 ) {
			description = sv.saveDescription;
		} else {
			description = NULL;
		}
		if ( strlen( sv.saveScreenShotName ) > 0 ) {
			screenShotName = sv.saveScreenShotName;
		} else {
			screenShotName = NULL;
		}
		XAnimSetUser( 1 );
		if ( VM_Call( vm, GAME_SAVE_GAME, sv.saveName, description, screenShotName, sv.checksumFeed ) ) {
			if ( !strcmp( sv.saveName, "internal\\vid_restart" ) ) {
				Com_Printf( "Game saved for vid_restart\n" );
				Cbuf_AddText( "disconnect;vid_restart;loadgame internal\\vid_restart\n" );
			} else if ( !strcmp( sv.saveName, "internal\\snd_restart" ) ) {
				Com_Printf( "Game saved for snd_restart\n" );
				Cbuf_AddText( "disconnect;snd_restart;loadgame internal\\snd_restart\n" );
			} else {
				SV_SendServerCommand( NULL, "%s", "cp \"EXE_GAMESAVED\"" );
			}
		} else {
			Com_Printf( "Unable to save game.\n" );
		}
	}

	// pause while the cgame isn't drawing
	if ( !cl_paused->integer && !CL_IsCGameRendering() ) {
		Cvar_Set( "cl_paused", "1" );
	}

	if ( cl_paused->integer && !sv_frameStarted ) {
		CL_SetFrametime( msec, 0 );
		return;
	}

	if ( SV_CheckLoadGame() ) {
		CL_SetFrametime( 0, 0 );
		return;
	}

	XAnimSetUser( 1 );
	if ( !sv_frameStarted ) {
		SV_PreFrame();
		sv_frameStarted = qtrue;
	}

	frameMsec = FRAMETIME;

	time = VM_Call( vm, GAME_GET_TIME ) - frameMsec;
	sv.timeResidual += msec;
	sv_gameTime = time + sv.timeResidual - frameMsec;

	// if time is about to hit the 32nd bit, restart the
	// level, which will force the time back to zero, rather
	// than checking for negative time wraparound everywhere.
	// 2giga-milliseconds = 23 days, so it won't be too often
	if ( time > 0x70000000 ) {
		Com_Shutdown( "EXE_SERVERRESTARTTIMEWRAP" );
		Cbuf_AddText( "vstr nextmap\n" );
		return;
	}
	// this can happen considerably earlier when lots of clients play and the map doesn't change
	if ( svs.nextSnapshotEntities >= 0x7FFFFFFE - svs.numSnapshotEntities ) {
		Com_Shutdown( "EXE_SERVERRESTARTSNAPSHOTWRAP" );
		Cbuf_AddText( "vstr nextmap\n" );
		return;
	}

	if ( sv.timeResidual < frameMsec ) {
		CL_SetFrametime( msec, msec );
		return;
	}

	// run the game simulation in chunks
	SV_RunFrame( qtrue, 0 );
	sv.timeResidual -= frameMsec;
	while ( sv.timeResidual >= frameMsec ) {
		sv.timeResidual -= frameMsec;
		SV_PreFrame();
		SV_RunFrame( qtrue, 0 );
	}

	// send messages back to the clients
	SV_SendClientMessages();

	CL_SetFrametime( msec, sv.timeResidual );
}

/*
==================
SV_SmoothFrame

Between server frames, when frame rate smoothing is on: runs the game's
interpolation for as long as the recent frames leave free
==================
*/
void SV_SmoothFrame( void ) {
	unsigned int start;
	int end;
	int i;
	int frameTime, gameTime;
	int idle;

	start = SV_ReadTimeStampCounter();

	if ( !sv_framerate_smoothing->integer ) {
		return;
	}
	if ( !com_sv_running->integer ) {
		return;
	}
	if ( !sv_frameStarted && ( cl_paused->integer || sv.saveRequested ) ) {
		return;
	}

	bCL_AllowedAllocSkel = 0;
	Hunk_ClearTempMemory();

	XAnimSetUser( 1 );
	if ( !sv_frameStarted ) {
		SV_PreFrame();
	}

	gameTime = 0;
	for ( i = 0 ; i < 10 ; i++ ) {
		gameTime += sv.smoothGameTimes[i];
	}
	frameTime = 0;
	for ( i = 0 ; i < 10 ; i++ ) {
		frameTime += sv.smoothFrameTimes[i];
	}
	if ( gameTime < 0 ) {
		gameTime = 0;
	}

	idle = sv.smoothLastTime - ( start + gameTime ) + frameTime;
	if ( idle > 0 ) {
		SV_RunFrame( qfalse, start + idle );
	}

	end = SV_ReadTimeStampCounter();
	if ( idle > 0 ) {
		sv.smoothGameTimes[sv.smoothGameCount % 10] = abs( start - end + idle ) / 10;
	} else if ( idle + gameTime < 0 ) {
		sv.smoothGameTimes[sv.smoothGameCount % 10] = ( idle + gameTime ) / 10;
	} else {
		sv.smoothGameTimes[sv.smoothGameCount % 10] = 0;
	}
	sv.smoothGameCount++;

	if ( !sv_frameStarted || idle < 0 ) {
		sv_frameStarted = qtrue;
		sv.smoothFrameTimes[sv.smoothFrameCount % 10] = ( end - sv.smoothLastTime ) / 10;
		sv.smoothFrameCount++;
	}
	sv.smoothLastTime = end;

	XAnimSetUser( 0 );
	if ( !++com_skelTimeStamp ) {
		com_skelTimeStamp = 1;
	}
	bCL_AllowedAllocSkel = 1;
}
