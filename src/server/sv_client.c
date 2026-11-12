// sv_client.c -- server code for dealing with clients

#include "server.h"

#include <string.h>

#define MAX_PACKET_USERCMDS     32      // max number of usercmd_t in a packet

void CL_ParseGamestate( unsigned short *configstrings );

/*
==================
SV_DirectConnect

The local client connects through the loopback
==================
*/
void SV_DirectConnect( netadr_t from ) {
	client_t    *newcl;

	Com_DPrintf( "SVC_DirectConnect ()\n" );

	newcl = svs.clients;
	memset( newcl, 0, sizeof( client_t ) );
	newcl->gentity = SV_GentityNum( 0 );

	// save the address
	Netchan_Setup( &newcl->netchan, NS_SERVER, from, 0 );

	SV_InitReliableCommandsForClient( newcl, MAX_RELIABLE_COMMANDS_SP );

	newcl->state = CS_ACTIVE;

	// the gamestate is sent with the first snapshot
	newcl->gamestateMessageNum = -1;
}

/*
================
SV_SendClientGameState

The client reads the configstrings straight from the server
================
*/
void SV_SendClientGameState( client_t *client ) {
	// note that the client hasn't acknowledged the gamestate yet
	client->gamestateMessageNum = client->netchan.outgoingSequence;

	CL_ParseGamestate( sv.configstrings );
}

/*
==================
SV_ClientEnterWorld
==================
*/
void SV_ClientEnterWorld( client_t *client, qboolean restart, qboolean loadgame ) {
	int clientNum;

	VM_Call( vm, GAME_CLIENT_CONNECT, 0 );

	// set up the entity for the client
	clientNum = client - svs.clients;
	client->gentity = SV_GentityNum( clientNum );

	client->deltaMessage = -1;

	// call the game begin function
	VM_Call( vm, GAME_CLIENT_BEGIN, clientNum );

	// a restart from a savegame keeps the player the save made
	if ( !restart || !loadgame ) {
		SV_PreFrame();

		if ( !++com_skelTimeStamp ) {
			com_skelTimeStamp = 1;
		}
		bSV_AllowedAllocSkel = 1;
		VM_Call( vm, GAME_CLIENT_SPAWN, loadgame );
		Hunk_ClearTempMemory();

		SV_RunFrame( qtrue, 0 );
	}
}

/*
============================================================================

CLIENT COMMAND EXECUTION

============================================================================
*/

/*
==================
SV_ExecuteClientCommand

Also called by bot code
==================
*/
void SV_ExecuteClientCommand( client_t *cl, const char *s ) {
	if ( sv.state != SS_GAME ) {
		return;
	}

	XAnimSetUser( 1 );
	Cmd_TokenizeString( s );

	// pass unknown strings to the game
	VM_Call( vm, GAME_CLIENT_COMMAND, cl - svs.clients );
}

/*
===============
SV_ClientCommand
===============
*/
static qboolean SV_ClientCommand( client_t *cl, msg_t *msg ) {
	int seq;
	const char  *s;

	seq = MSG_ReadLong( msg );
	s = MSG_ReadString( msg );

	// see if we have already executed it
	if ( cl->lastClientCommand >= seq ) {
		return qtrue;
	}

	if ( sv_showCommands->integer ) {
		Com_Printf( "clientCommand: %i : %s\n", seq, s );
	}

	SV_ExecuteClientCommand( cl, s );

	cl->lastClientCommand = seq;
	Com_sprintf( cl->lastClientCommandString, sizeof( cl->lastClientCommandString ), "%s", s );

	return qtrue;       // continue procesing
}

//==================================================================================

/*
==================
SV_ClientThink

Also called by bot code
==================
*/
void SV_ClientThink( client_t *cl, usercmd_t *cmd ) {
	cl->lastUsercmd = *cmd;

	XAnimSetUser( 1 );
	VM_Call( vm, GAME_CLIENT_THINK, cl - svs.clients );
}

/*
==================
SV_UserMove

The message usually contains all the movement commands
that were in the last three packets, so that the information
in dropped packets can be recovered.

On very fast clients, there may be multiple usercmd packed into
each of the backup packets.
==================
*/
static void SV_UserMove( client_t *cl, msg_t *msg, qboolean delta ) {
	int i;
	int cmdCount;
	usercmd_t nullcmd;
	usercmd_t cmds[MAX_PACKET_USERCMDS];
	usercmd_t   *cmd, *oldcmd;

	if ( delta ) {
		cl->deltaMessage = cl->messageAcknowledge;
	} else {
		cl->deltaMessage = -1;
	}

	cmdCount = MSG_ReadByte( msg );

	if ( cmdCount < 1 ) {
		Com_Printf( "cmdCount < 1\n" );
		return;
	}

	if ( cmdCount > MAX_PACKET_USERCMDS ) {
		Com_Printf( "cmdCount > MAX_PACKET_USERCMDS\n" );
		return;
	}

	memset( &nullcmd, 0, sizeof( nullcmd ) );
	oldcmd = &nullcmd;
	for ( i = 0 ; i < cmdCount ; i++ ) {
		cmd = &cmds[i];
		MSG_ReadDeltaUsercmd( msg, oldcmd, cmd );
		oldcmd = cmd;
	}

	// usually, the first couple commands will be duplicates
	// of ones we have previously received, but the servertimes
	// in the commands will cause them to be immediately discarded
	if ( cl->state != CS_ACTIVE ) {
		cl->deltaMessage = -1;
		return;
	}

	for ( i = 0 ; i < cmdCount ; i++ ) {
		// if this is a cmd from before a map_restart ignore it
		if ( cmds[i].serverTime > cmds[cmdCount - 1].serverTime ) {
			continue;
		}
		SV_ClientThink( cl, &cmds[ i ] );
	}
}

/*
===========================================================================

USER CMD EXECUTION

===========================================================================
*/

/*
===================
SV_ExecuteClientMessage

Parse a client packet
===================
*/
void SV_ExecuteClientMessage( client_t *cl, msg_t *msg ) {
	int c;
	int seq;
	const char  *s;

	MSG_Bitstream( msg );

	cl->serverId = MSG_ReadLong( msg );
	cl->messageAcknowledge = MSG_ReadLong( msg );
	cl->reliableAcknowledge = MSG_ReadLong( msg );

	if ( cl->serverId != sv.serverId ) {
		if ( cl->serverId == sv.restartedServerId ) {
			// a message sent before the map_restart: take note of its commands without
			// executing them
			do {
				c = MSG_ReadByte( msg );
				if ( c == clc_EOF ) {
					break;
				}
				if ( c != clc_clientCommand ) {
					break;
				}

				seq = MSG_ReadLong( msg );
				s = MSG_ReadString( msg );

				// see if we have already executed it
				if ( cl->lastClientCommand >= seq ) {
					continue;
				}

				if ( sv_showCommands->integer ) {
					Com_Printf( "Ignored clientCommand: %i : %s\n", seq, s );
				}

				cl->lastClientCommand = seq;
				Com_sprintf( cl->lastClientCommandString, sizeof( cl->lastClientCommandString ), "%s", s );
			} while ( 1 );
		}
		return;
	}

	SV_FreeAcknowledgedReliableCommands( cl );

	// read optional clientCommand strings
	do {
		c = MSG_ReadByte( msg );
		if ( c == clc_EOF ) {
			break;
		}
		if ( c != clc_clientCommand ) {
			break;
		}
		if ( !SV_ClientCommand( cl, msg ) ) {
			return; // we couldn't execute it because of the flood protection
		}
	} while ( 1 );

	// read the usercmd_t
	if ( c == clc_move ) {
		SV_UserMove( cl, msg, qtrue );
	} else if ( c == clc_moveNoDelta ) {
		SV_UserMove( cl, msg, qfalse );
	} else if ( c != clc_EOF ) {
		Com_Printf( "WARNING: bad command byte for client %i\n", cl - svs.clients );
	}
}

entityState_t *GetEntityState( int num ) {
	return &SV_GentityNum( num )->s;
}
