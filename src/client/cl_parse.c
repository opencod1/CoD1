// cl_parse.c  -- parse a message received from the server

#include "../qcommon/qcommon.h"
#include "cl_local.h"
#include "../script/scr_local.h"

#include <stdlib.h>

extern int sv_gameTime;

const char *svc_strings[256] = {
	"svc_bad",

	"svc_nop",
	"svc_gamestate",
	"svc_configstring",
	"svc_baseline",
	"svc_serverCommand",
	"svc_download",
	"svc_snapshot",
};

void SHOWNET( msg_t *msg, const char *s ) {
	if ( cl_shownet->integer >= 2 ) {
		Com_Printf( "%3i %3i:%s\n", msg->readcount - 1, msg->cursize, s );
	}
}

/*
=========================================================================

MESSAGE PARSING

=========================================================================
*/

/*
==================
CL_ParsePacketEntities

The snapshot lists the numbers of the entities the server sends
==================
*/
static void CL_ParsePacketEntities( msg_t *msg, clSnapshot_t *newframe ) {
	int newnum;

	newframe->parseEntitiesNum = cl.parseEntitiesNum;
	newframe->numEntities = 0;

	while ( 1 ) {
		// read the entity index number
		newnum = MSG_ReadBits( msg, GENTITYNUM_BITS );
		if ( newnum == ENTITYNUM_NONE ) {
			break;
		}

		cl.parseEntities[cl.parseEntitiesNum & ( MAX_PARSE_ENTITIES - 1 )] = newnum;
		cl.parseEntitiesNum++;
		newframe->numEntities++;
	}
}

/*
================
CL_ParseSnapshot

If the snapshot is parsed properly, it will be copied to
cl.snap and saved in cl.snapshots[].  If the snapshot is invalid
for any reason, no changes to the state will be made at all.
================
*/
void CL_ParseSnapshot( msg_t *msg ) {
	clSnapshot_t newSnap;
	int oldMessageNum;

	// get the reliable sequence acknowledge number
	// NOTE: now sent with all server to client messages
	//clc.reliableAcknowledge = MSG_ReadLong( msg );

	// read in the new snapshot to a temporary buffer
	// we will only copy to cl.snap if it is valid
	memset( &newSnap, 0, sizeof( newSnap ) );

	// we will have read any new server commands in this
	// message before we got to svc_snapshot
	newSnap.serverCommandNum = clc.serverCommandSequence;

	newSnap.serverTime = MSG_ReadLong( msg );

	newSnap.messageNum = clc.serverMessageSequence;

	newSnap.snapFlags = MSG_ReadByte( msg );

	// the server sends the playerstate and entity numbers without deltas
	newSnap.valid = qtrue;

	// read playerinfo
	SHOWNET( msg, "playerstate" );
	MSG_ReadDeltaPlayerstate( msg, NULL, &newSnap.ps );

	// read packet entities
	SHOWNET( msg, "packet entities" );
	CL_ParsePacketEntities( msg, &newSnap );

	// if not valid, dump the entire thing now that it has
	// been properly read
	if ( !newSnap.valid ) {
		return;
	}

	// clear the valid flags of any snapshots between the last
	// received and this one, so if there was a dropped packet
	// it won't look like something valid to delta from next
	// time we wrap around in the buffer
	oldMessageNum = cl.snap.messageNum + 1;

	if ( newSnap.messageNum - oldMessageNum >= CL_PACKET_BACKUP ) {
		oldMessageNum = newSnap.messageNum - ( CL_PACKET_BACKUP - 1 );
	}
	for ( ; oldMessageNum < newSnap.messageNum ; oldMessageNum++ ) {
		cl.snapshots[oldMessageNum & CL_PACKET_MASK].valid = qfalse;
	}

	// copy to the current good spot
	cl.snap = newSnap;

	// save the frame off in the backup array for later delta comparisons
	cl.snapshots[cl.snap.messageNum & CL_PACKET_MASK] = cl.snap;

	if ( cl_shownet->integer == 3 ) {
		Com_Printf( "   snapshot:%i\n", cl.snap.messageNum );
	}
}

//=====================================================================

/*
==================
CL_SystemInfoChanged

The systeminfo configstring has been changed, so parse
new information out of it.  This will happen at every
gamestate, and possibly during gameplay.
==================
*/
void CL_SystemInfoChanged( void ) {
	const char      *systemInfo;
	const char      *s, *t;

	systemInfo = SL_ConvertToString( cl.configstrings[CS_SYSTEMINFO] );
	cl.serverId = atoi( Info_ValueForKey( systemInfo, "sv_serverid" ) );

	s = Info_ValueForKey( systemInfo, "sv_cheats" );
	if ( !atoi( s ) ) {
		Cvar_SetCheatState();
	}

	// check pure server string
	s = Info_ValueForKey( systemInfo, "sv_paks" );
	t = Info_ValueForKey( systemInfo, "sv_pakNames" );
	FS_PureServerSetLoadedPaks( s, t );

	s = Info_ValueForKey( systemInfo, "sv_referencedPaks" );
	t = Info_ValueForKey( systemInfo, "sv_referencedPakNames" );
	FS_PureServerSetReferencedPaks( s, t );
}

/*
==================
CL_ParseGamestate

The local server hands over its configstrings
==================
*/
void CL_ParseGamestate( unsigned short *configstrings ) {
	int i;
	const char  *s;

	if ( cgvm ) {
		VM_Call( cgvm, CG_SET_TIME, sv_gameTime );
	}

	for ( i = 0 ; i < MAX_CONFIGSTRINGS ; i++ ) {
		s = SL_ConvertToString( configstrings[i] );
		if ( cl.configstrings[i] ) {
			if ( !strcmp( s, SL_ConvertToString( cl.configstrings[i] ) ) ) {
				continue;
			}
			SL_RemoveRefToString( cl.configstrings[i] );
		}
		cl.configstrings[i] = SL_GetString_( s, 0, 18 );

		if ( cgvm ) {
			VM_Call( cgvm, CG_CONFIGSTRING_MODIFIED, i );
		}
	}

	// parse serverId and other cvars
	CL_SystemInfoChanged();
}

//=====================================================================

/*
=====================
CL_ParseCommandString

Command strings are just saved off until cgame asks for them
when it transitions a snapshot
=====================
*/
void CL_ParseCommandString( msg_t *msg ) {
	char    *s;
	int seq;
	int index;

	seq = MSG_ReadLong( msg );
	s = MSG_ReadString( msg );

	// see if we have already executed stored it off
	if ( clc.serverCommandSequence >= seq ) {
		return;
	}
	clc.serverCommandSequence = seq;

	index = seq & ( MAX_RELIABLE_COMMANDS_SP - 1 );
	Q_strncpyz( clc.serverCommands[ index ], s, sizeof( clc.serverCommands[ index ] ) );
}

/*
=====================
CL_ParseServerMessage
=====================
*/
void CL_ParseServerMessage( msg_t *msg ) {
	int cmd;

	if ( cl_shownet->integer == 1 ) {
		Com_Printf( "%i ", msg->cursize );
	} else if ( cl_shownet->integer >= 2 ) {
		Com_Printf( "------------------\n" );
	}

	MSG_Bitstream( msg );

	// get the reliable sequence acknowledge number
	clc.reliableAcknowledge = MSG_ReadLong( msg );
	//
	if ( clc.reliableAcknowledge < clc.reliableSequence - MAX_RELIABLE_COMMANDS_SP ) {
		clc.reliableAcknowledge = clc.reliableSequence;
	}

	//
	// parse the message
	//
	while ( 1 ) {
		if ( msg->readcount > msg->cursize ) {
			Com_Error( ERR_DROP, "\x15" "CL_ParseServerMessage: read past end of server message" );
		}

		cmd = MSG_ReadByte( msg );

		if ( cmd == svc_EOF ) {
			SHOWNET( msg, "END OF MESSAGE" );
			break;
		}

		if ( cl_shownet->integer >= 2 ) {
			if ( !svc_strings[cmd] ) {
				Com_Printf( "%3i:BAD CMD %i\n", msg->readcount - 1, cmd );
			} else {
				SHOWNET( msg, svc_strings[cmd] );
			}
		}

		// other commands
		switch ( cmd ) {
		default:
			Com_Error( ERR_DROP, "\x15" "CL_ParseServerMessage: Illegible server message %d\n", cmd );
			break;
		case svc_nop:
			break;
		case svc_serverCommand:
			CL_ParseCommandString( msg );
			break;
		case svc_snapshot:
			CL_ParseSnapshot( msg );
			break;
		}
	}
}
