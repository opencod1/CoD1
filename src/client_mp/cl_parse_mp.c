#include "../qcommon/qcommon.h"
#include "cl_local.h"

/* set from the systeminfo sv_pure */
int cl_connectedToPureServer;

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

int entLastVisible[64];


extern cvar_t *fs_gamedirvar;

#define EF_NODRAW           0x100

void SHOWNET( msg_t *msg, const char *s ) {
	if ( cl_shownet->integer >= 2 ) {
		Com_Printf( "%3i:%s\n", msg->readcount - 1, s );
	}
}

/*
 * Traces from our eyes to a few points of the player
 */
qboolean isEntVisible( const entityState_t *ent ) {
	trace_t tr;
	vec3_t  start, end, temp;
	vec3_t  forward, up, right, right2;
	float   view_height;

	start[0] = cl.cgameClientLerpOrigin[0];
	start[1] = cl.cgameClientLerpOrigin[1];
	start[2] = cl.cgameClientLerpOrigin[2];
	start[2] += ( cl.snap.ps.viewHeightCurrent - 1 );
	AddLeanToPosition( start, cl.snap.ps.viewangles[1], cl.snap.ps.leanf, 16, 20 );

	VectorCopy( ent->pos.trBase, end );

	/* vector perpendicular to the view-to-ent line */
	VectorSubtract( end, start, forward );
	VectorNormalizeFast( forward );
	VectorSet( up, 0, 0, 1 );
	CrossProduct( forward, up, right );
	VectorNormalizeFast( right );
	VectorScale( right, 10, right2 );
	VectorScale( right, 18, right );

	if ( ent->animMovetype ) {
		view_height = 16;
	} else {
		view_height = 40;
	}

	/* viewpoint to viewpoint */
	end[2] += view_height;
	CM_BoxTrace( &tr, start, end, NULL, NULL, 0, 1, qfalse );
	if ( tr.fraction == 1.f ) {
		return qtrue;
	}

	/* viewpoint to top of head */
	end[2] += 16;
	CM_BoxTrace( &tr, start, end, NULL, NULL, 0, 1, qfalse );
	if ( tr.fraction == 1.f ) {
		return qtrue;
	}
	end[2] -= 16;

	/* viewpoint to the ent's origin */
	end[2] -= view_height;
	CM_BoxTrace( &tr, start, end, NULL, NULL, 0, 1, qfalse );
	if ( tr.fraction == 1.f ) {
		return qtrue;
	}

	/* right knee */
	VectorAdd( end, right, temp );
	temp[2] += 8;
	CM_BoxTrace( &tr, start, temp, NULL, NULL, 0, 1, qfalse );
	if ( tr.fraction == 1.f ) {
		return qtrue;
	}

	/* right shoulder */
	VectorAdd( end, right2, temp );
	if ( ent->animMovetype ) {
		temp[2] += 28;
	} else {
		temp[2] += 52;
	}
	CM_BoxTrace( &tr, start, temp, NULL, NULL, 0, 1, qfalse );
	if ( tr.fraction == 1.f ) {
		return qtrue;
	}

	/* left knee */
	VectorScale( right, -1, right );
	VectorScale( right2, -1, right2 );
	VectorAdd( end, right2, temp );
	temp[2] += 2;
	CM_BoxTrace( &tr, start, temp, NULL, NULL, 0, 1, qfalse );
	if ( tr.fraction == 1.f ) {
		return qtrue;
	}

	/* left shoulder */
	VectorAdd( end, right, temp );
	if ( ent->animMovetype ) {
		temp[2] += 16;
	} else {
		temp[2] += 36;
	}
	CM_BoxTrace( &tr, start, temp, NULL, NULL, 0, 1, qfalse );
	if ( tr.fraction == 1.f ) {
		return qtrue;
	}

	return qfalse;
}

void CL_DeltaEntity( msg_t *msg, clSnapshot_t *frame, unsigned int newnum,
                     const entityState_t *old, qboolean unchanged ) {
	entityState_t *state;

	state = &cl.parseEntities[ cl.parseEntitiesNum & 0x7FF ];

	if ( unchanged ) {
		*state = *old;
	} else if ( MSG_ReadDeltaEntity( msg, old, state, newnum ) ) {
		return;
	}

	if ( clc.onlyVisibleClients ) {
		if ( state->number < 64 ) {
			if ( isEntVisible( state ) ) {
				entLastVisible[ state->number ] = frame->serverTime;
				state->eFlags &= ~EF_NODRAW;
			} else {
				if ( entLastVisible[ state->number ] < ( frame->serverTime - 600 ) ) {
					state->eFlags |= EF_NODRAW;
				}
			}
		}
	}

	cl.parseEntitiesNum++;
	frame->numEntities++;
}

void CL_DeltaClient( msg_t *msg, clSnapshot_t *frame, int number,
                     const clientState_t *old, qboolean unchanged ) {
	clientState_t *state;

	state = &cl.parseClients[ cl.parseClientsNum & 0x7FF ];

	if ( unchanged ) {
		*state = *old;
	} else if ( MSG_ReadDeltaClient( msg, old, state, number ) ) {
		return;
	}

	cl.parseClientsNum++;
	frame->numClients++;
}

void CL_ParsePacketEntities( msg_t *msg, clSnapshot_t *oldframe, clSnapshot_t *newframe ) {
	int            newnum;
	entityState_t *oldstate;
	int            oldindex;
	int            oldnum;

	newframe->parseEntitiesNum = cl.parseEntitiesNum;
	newframe->numEntities      = 0;

	oldindex = 0;
	oldstate = NULL;
	if ( !oldframe ) {
		oldnum = 99999;
	} else if ( oldindex >= oldframe->numEntities ) {
		oldnum = 99999;
	} else {
		oldstate = &cl.parseEntities[ ( oldframe->parseEntitiesNum + oldindex ) & 0x7FF ];
		oldnum = oldstate->number;
	}

	while ( 1 ) {
		newnum = MSG_ReadBits( msg, 10 );

		if ( newnum == 0x3FF ) {
			break;
		}

		if ( msg->readcount > msg->cursize ) {
			Com_Error( ERR_DROP, "\x15" "CL_ParsePacketEntities: end of message" );
		}

		while ( oldnum < newnum ) {
			if ( cl_shownet->integer == 3 ) {
				Com_Printf( "%3i:  unchanged: %i\n", msg->readcount, oldnum );
			}
			CL_DeltaEntity( msg, newframe, oldnum, oldstate, qtrue );

			oldindex++;
			if ( oldindex >= oldframe->numEntities ) {
				oldnum = 99999;
			} else {
				oldstate = &cl.parseEntities[ ( oldframe->parseEntitiesNum + oldindex ) & 0x7FF ];
				oldnum = oldstate->number;
			}
		}

		if ( oldnum == newnum ) {
			if ( cl_shownet->integer == 3 ) {
				Com_Printf( "%3i:  delta: %i\n", msg->readcount, newnum );
			}
			CL_DeltaEntity( msg, newframe, newnum, oldstate, qfalse );

			oldindex++;
			if ( oldindex >= oldframe->numEntities ) {
				oldnum = 99999;
			} else {
				oldstate = &cl.parseEntities[ ( oldframe->parseEntitiesNum + oldindex ) & 0x7FF ];
				oldnum = oldstate->number;
			}
			continue;
		}

		if ( cl_shownet->integer == 3 ) {
			Com_Printf( "%3i:  baseline: %i\n", msg->readcount, newnum );
		}
		CL_DeltaEntity( msg, newframe, newnum, &cl.entityBaselines[ newnum ], qfalse );
	}

	while ( oldnum != 99999 ) {
		if ( cl_shownet->integer == 3 ) {
			Com_Printf( "%3i:  unchanged: %i\n", msg->readcount, oldnum );
		}
		CL_DeltaEntity( msg, newframe, oldnum, oldstate, qtrue );

		oldindex++;
		if ( oldindex >= oldframe->numEntities ) {
			oldnum = 99999;
		} else {
			oldstate = &cl.parseEntities[ ( oldframe->parseEntitiesNum + oldindex ) & 0x7FF ];
			oldnum = oldstate->number;
		}
	}

	if ( cl_shownuments->integer ) {
		Com_Printf( "Entities in packet: %i\n", newframe->numEntities );
	}
}

void CL_ParsePacketClients( msg_t *msg, clSnapshot_t *oldframe, clSnapshot_t *newframe ) {
	int            newnum;
	clientState_t *oldstate;
	int            oldindex;
	int            oldnum;
	clientState_t  dummy;

	newframe->parseClientsNum = cl.parseClientsNum;
	newframe->numClients      = 0;

	oldindex = 0;
	oldstate = NULL;
	if ( !oldframe ) {
		oldnum = 99999;
	} else if ( oldindex >= oldframe->numClients ) {
		oldnum = 99999;
	} else {
		oldstate = &cl.parseClients[ ( oldframe->parseClientsNum + oldindex ) & 0x7FF ];
		oldnum = oldstate->clientNum;
	}

	while ( 1 ) {
		if ( !MSG_ReadBit( msg ) ) {
			break;
		}

		newnum = MSG_ReadBits( msg, 6 );

		if ( msg->readcount > msg->cursize ) {
			Com_Error( ERR_DROP, "\x15" "CL_ParsePacketClients: end of message" );
		}

		while ( oldnum < newnum ) {
			if ( cl_shownet->integer == 3 ) {
				Com_Printf( "%3i:  unchanged: %i\n", msg->readcount, oldnum );
			}
			CL_DeltaClient( msg, newframe, oldnum, oldstate, qtrue );

			oldindex++;
			if ( oldindex >= oldframe->numClients ) {
				oldnum = 99999;
			} else {
				oldstate = &cl.parseClients[ ( oldframe->parseClientsNum + oldindex ) & 0x7FF ];
				oldnum = oldstate->clientNum;
			}
		}

		if ( oldnum == newnum ) {
			if ( cl_shownet->integer == 3 ) {
				Com_Printf( "%3i:  delta: %i\n", msg->readcount, newnum );
			}
			CL_DeltaClient( msg, newframe, newnum, oldstate, qfalse );

			oldindex++;
			if ( oldindex >= oldframe->numClients ) {
				oldnum = 99999;
			} else {
				oldstate = &cl.parseClients[ ( oldframe->parseClientsNum + oldindex ) & 0x7FF ];
				oldnum = oldstate->clientNum;
			}
			continue;
		}

		if ( cl_shownet->integer == 3 ) {
			Com_Printf( "%3i:  baseline: %i\n", msg->readcount, newnum );
		}
		memset( &dummy, 0, sizeof( dummy ) );
		CL_DeltaClient( msg, newframe, newnum, &dummy, qfalse );
	}

	while ( oldnum != 99999 ) {
		if ( cl_shownet->integer == 3 ) {
			Com_Printf( "%3i:  unchanged: %i\n", msg->readcount, oldnum );
		}
		CL_DeltaClient( msg, newframe, oldnum, oldstate, qtrue );

		oldindex++;
		if ( oldindex >= oldframe->numClients ) {
			oldnum = 99999;
		} else {
			oldstate = &cl.parseClients[ ( oldframe->parseClientsNum + oldindex ) & 0x7FF ];
			oldnum = oldstate->clientNum;
		}
	}

	if ( cl_shownuments->integer ) {
		Com_Printf( "Clients in packet: %i\n", newframe->numClients );
	}
}

void CL_ParseSnapshot( msg_t *msg ) {
	clSnapshot_t  newSnap;
	clSnapshot_t *old;
	int   deltaNum;
	int   oldMessageNum;
	int   packetNum;
	int   i;

	memset( &newSnap, 0, sizeof( newSnap ) );

	newSnap.serverCommandNum = clc.serverCommandSequence;
	newSnap.serverTime       = MSG_ReadLong( msg );
	newSnap.messageNum       = clc.serverMessageSequence;

	deltaNum = MSG_ReadByte( msg );
	if ( !deltaNum ) {
		newSnap.deltaNum = -1;
	} else {
		newSnap.deltaNum = newSnap.messageNum - deltaNum;
	}

	newSnap.snapFlags = MSG_ReadByte( msg );

	if ( newSnap.deltaNum <= 0 ) {
		newSnap.valid = qtrue;
		old = NULL;
		clc.demowaiting = qfalse;
	} else {
		old = &cl.snapshots[ newSnap.deltaNum & 31 ];

		if ( !old->valid ) {
			Com_Printf( "Delta from invalid frame (not supposed to happen!).\n" );
		} else if ( old->messageNum != newSnap.deltaNum ) {
			Com_DPrintf( "Delta frame too old.\n" );
		} else if ( cl.parseEntitiesNum - old->parseEntitiesNum > 0x780 ) {
			Com_DPrintf( "Delta parseEntitiesNum too old.\n" );
		} else if ( cl.parseClientsNum - old->parseClientsNum > 0x780 ) {
			Com_DPrintf( "Delta parseClientsNum too old.\n" );
		} else {
			newSnap.valid = qtrue;
		}
	}

	SHOWNET( msg, "playerstate" );
	if ( old ) {
		MSG_ReadDeltaPlayerstate( msg, &old->ps, &newSnap.ps );
	} else {
		MSG_ReadDeltaPlayerstate( msg, NULL, &newSnap.ps );
	}

	SHOWNET( msg, "packet entities" );
	CL_ParsePacketEntities( msg, old, &newSnap );

	SHOWNET( msg, "packet clients" );
	CL_ParsePacketClients( msg, old, &newSnap );

	if ( !newSnap.valid ) {
		return;
	}

	oldMessageNum = cl.snap.messageNum + 1;

	if ( newSnap.messageNum - oldMessageNum >= 32 ) {
		oldMessageNum = newSnap.messageNum - 31;
	}
	for ( ; oldMessageNum < newSnap.messageNum; oldMessageNum++ ) {
		cl.snapshots[ oldMessageNum & 31 ].valid = qfalse;
	}

	cl.oldSnapServerTime = cl.snap.serverTime;
	cl.snap = newSnap;
	cl.snap.ping = 999;

	for ( i = 0; i < 32; i++ ) {
		packetNum = ( clc.netchan.outgoingSequence - 1 - i ) & 31;
		if ( cl.snap.ps.commandTime >= cl.outPackets[ packetNum ].p_serverTime ) {
			cl.snap.ping = cls.realRealtime - cl.outPackets[ packetNum ].p_realtime;
			break;
		}
	}

	cl.snapshots[ cl.snap.messageNum & 31 ] = cl.snap;

	if ( cl_shownet->integer == 3 ) {
		Com_Printf( "   snapshot:%i  delta:%i  ping:%i\n",
		            cl.snap.messageNum, cl.snap.deltaNum, cl.snap.ping );
	}

	cl.newSnapshots = qtrue;
}

void CL_SystemInfoChanged( void ) {
	const char *systemInfo;
	const char *s, *t;
	char        key[8192];
	char        value[8192];

	systemInfo = &cl.gameState.stringData[ cl.gameState.stringOffsets[1] ];

	cl.serverId = atoi( Info_ValueForKey( systemInfo, "sv_serverid" ) );

	memset( entLastVisible, 0, sizeof( entLastVisible ) );

	if ( clc.demoplaying ) {
		return;
	}

	s = Info_ValueForKey( systemInfo, "sv_cheats" );
	if ( !atoi( s ) ) {
		Cvar_SetCheatState();
	}

	s = Info_ValueForKey( systemInfo, "sv_paks" );
	t = Info_ValueForKey( systemInfo, "sv_pakNames" );
	FS_PureServerSetLoadedPaks( s, t );

	s = Info_ValueForKey( systemInfo, "sv_referencedPaks" );
	t = Info_ValueForKey( systemInfo, "sv_referencedPakNames" );
	FS_PureServerSetReferencedPaks( s, t );

	if ( !com_sv_running->integer ) {
		s = systemInfo;
		while ( s ) {
			Info_NextPair( &s, key, value );
			if ( !key[0] ) {
				break;
			}
			Cvar_Set( key, value );
		}
	}

	cl_connectedToPureServer = Cvar_VariableValue( "sv_pure" );
}

void CL_ParseGamestate( msg_t *msg ) {
	int   cmd;
	int   i;
	int   newnum;
	int   len;
	char *s;
	entityState_t nullstate;

	Con_Close();

	clc.connectPacketCount = 0;
	CL_ClearState();

	clc.serverCommandSequence = MSG_ReadLong( msg );

	cl.gameState.dataCount = 1;

	while ( 1 ) {
		cmd = MSG_ReadByte( msg );

		if ( cmd == 8 ) {
			break;
		}

		if ( cmd == 3 ) {
			i = MSG_ReadShort( msg );
			if ( i < 0 || i >= 0x800 ) {
				Com_Error( ERR_DROP, "\x15" "configstring > MAX_CONFIGSTRINGS" );
			}

			s   = MSG_ReadBigString( msg );
			len = strlen( s );

			if ( len + 1 + cl.gameState.dataCount > 0x3E80 ) {
				Com_Error( ERR_DROP, "\x15" "MAX_GAMESTATE_CHARS exceeded" );
			}

			cl.gameState.stringOffsets[ i ] = cl.gameState.dataCount;
			memcpy( &cl.gameState.stringData[ cl.gameState.dataCount ],
			        s, len + 1 );
			cl.gameState.dataCount += len + 1;
		} else if ( cmd == 4 ) {
			newnum = MSG_ReadBits( msg, 10 );
			if ( newnum < 0 || newnum >= 0x400 ) {
				Com_Error( ERR_DROP, "\x15" "Baseline number out of range: %i",
				           newnum );
			}
			memset( &nullstate, 0, sizeof( nullstate ) );
			MSG_ReadDeltaEntity( msg, &nullstate, &cl.entityBaselines[ newnum ], newnum );
		} else {
			Com_Error( ERR_DROP, "\x15" "CL_ParseGamestate: bad command byte" );
		}
	}

	clc.clientNum    = MSG_ReadLong( msg );
	clc.checksumFeed = MSG_ReadLong( msg );

	CL_SystemInfoChanged();

	if ( !com_sv_running->integer
	  && ( fs_gamedirvar->modified || clc.checksumFeed != fs_checksumFeed ) ) {
		FS_Restart( clc.checksumFeed );
	}

	if ( net_lanauthorize->integer || !Sys_IsLANAddress( *(netadr_t *) clc.serverAddress ) ) {
		CL_RequestAuthorization();
	}

	CL_InitDownloads();

	Cvar_Set( "cl_paused", "0" );
}

/*
=====================
CL_ParseWWWDownload

The server redirects our download to a web site
=====================
*/
void CL_ParseWWWDownload( msg_t *msg ) {
	char        to_ospath[MAX_OSPATH];
	const char *homepath;

	homepath = Cvar_VariableString( "fs_homepath" );

	Q_strncpyz( cls.originalDownloadName, cls.downloadName, sizeof( cls.originalDownloadName ) );
	Q_strncpyz( cls.downloadName, MSG_ReadString( msg ), sizeof( cls.downloadName ) );
	clc.downloadSize = MSG_ReadLong( msg );
	clc.downloadFlags = MSG_ReadLong( msg );

	if ( clc.downloadFlags & ( 1 << DL_FLAG_URL ) ) {
		Sys_OpenURL( cls.downloadName, qtrue );
		Cbuf_AddText( "quit\n" );
		CL_AddReliableCommand( "wwwdl bbl8r" );
		clc.wwwDlAborting = qtrue;
		return;
	}

	Cvar_SetValue( "cl_downloadSize", (float)clc.downloadSize );
	Com_DPrintf( "Server redirected download: %s\n", cls.downloadName );
	clc.wwwDlInProgress = qtrue;
	CL_AddReliableCommand( "wwwdl ack" );

	/* refuse a redirect that already gave us a file with the wrong checksum */
	if ( strstr( clc.badChecksumList, va( "@%s", cls.originalDownloadName ) ) ) {
		Com_Printf( "refusing redirect to %s by server (bad checksum)\n", cls.downloadName );
		CL_AddReliableCommand( "wwwdl fail" );
		clc.wwwDlAborting = qtrue;
		return;
	}

	/* downloadTempName becomes an OS path */
	FS_BuildOSPath( homepath, cls.downloadTempName, "", to_ospath );
	Q_strncpyz( cls.downloadTempName, to_ospath, sizeof( cls.downloadTempName ) );
	cls.downloadTempName[strlen( cls.downloadTempName ) - 1] = '\0';

	if ( !DL_BeginDownload( cls.downloadTempName, cls.downloadName, com_developer->integer ) ) {
		/* CL_WWWDownload stays off until the server sends a new gamestate */
		CL_AddReliableCommand( "wwwdl fail" );
		clc.wwwDlAborting = qtrue;
		Com_Printf( "Failed to initialize download for '%s'\n", cls.downloadName );
	}

	/* a disconnected download: the server drops us when it gets bbl8r */
	if ( clc.downloadFlags & ( 1 << DL_FLAG_DISCON ) ) {
		CL_AddReliableCommand( "wwwdl bbl8r" );
		cls.wwwDlDisconnected = qtrue;
	}
}

void CL_ParseDownload( msg_t *msg ) {
	int          block;
	int          size;
	fileHandle_t f;
	byte         data[16384];

	block = MSG_ReadShort( msg );

	/* block -1 is a www download */
	if ( block == -1 ) {
		if ( !clc.wwwDlInProgress ) {
			CL_ParseWWWDownload( msg );
		} else {
			/* the server repeats the redirect until we ack it */
			MSG_ReadString( msg );
			MSG_ReadLong( msg );
			MSG_ReadLong( msg );
		}
		return;
	}

	if ( !block ) {
		/* block zero is special: it carries the total file size */
		clc.downloadSize = MSG_ReadLong( msg );
		Cvar_SetValue( "cl_downloadSize", (float)clc.downloadSize );
		if ( clc.downloadSize < 0 ) {
			Com_Error( ERR_DROP, MSG_ReadString( msg ) );
			return;
		}
	}

	size = MSG_ReadShort( msg );
	if ( size > 0 ) {
		MSG_ReadData( msg, data, size );
	}

	if ( clc.downloadBlock != block ) {
		Com_DPrintf( "CL_ParseDownload: Expected block %d, got %d\n",
		             clc.downloadBlock, block );
		if ( block > clc.downloadBlock ) {
			Com_DPrintf( "CL_ParseDownload: Sending retransmitt request to get the missed block\n" );
			CL_AddReliableCommand( va( "retransdl %d", clc.downloadBlock ) );
		}
		return;
	}

	f = clc.download;
	if ( !clc.download ) {
		if ( !cls.downloadTempName[0] ) {
			Com_Printf( "Server sending download, but no download was requested\n" );
			CL_AddReliableCommand( "stopdl" );
			return;
		}
		f = FS_SV_FOpenFileWrite( (const char *)cls.downloadTempName );
		clc.download = f;
		if ( !f ) {
			Com_Printf( "Could not create %s\n", (char *)cls.downloadTempName );
			CL_AddReliableCommand( "stopdl" );
			CL_NextDownload();
			return;
		}
	}

	if ( size ) {
		FS_Write( data, size, f );
	}

	CL_AddReliableCommand( va( "nextdl %d", clc.downloadBlock ) );
	++clc.downloadBlock;
	clc.downloadCount += size;
	Cvar_SetValue( "cl_downloadCount", (float)clc.downloadCount );

	if ( !size ) {
		/* a zero-length block means EOF */
		if ( clc.download ) {
			FS_FCloseFile( clc.download );
			clc.download = 0;
			FS_SV_Rename( (const char *)cls.downloadTempName,
			              (const char *)cls.downloadName );
		}
		cls.downloadName[0]     = 0;
		cls.downloadTempName[0] = 0;
		Cvar_Set( "cl_downloadName", "" );
		CL_WritePacket();
		CL_WritePacket();
		CL_NextDownload();
	}
}

void CL_ParseCommandString( msg_t *msg ) {
	int   seq;
	char *s;
	char *cmd;

	seq = MSG_ReadLong( msg );
	s   = MSG_ReadString( msg );

	if ( clc.serverCommandSequence < seq ) {
		clc.serverCommandSequence = seq;
		cmd = &clc.serverCommands[ 1024 * ( seq & 0x3F ) ];
		Q_strncpyz( cmd, s, 1024 );
	}
}

void CL_ParseServerMessage( msg_t *source ) {
	msg_t msg;
	byte  to[0x4000];
	int   cmd;

	if ( cl_shownet->integer == 1 ) {
		Com_Printf( "%i ", source->cursize );
	} else if ( cl_shownet->integer >= 2 ) {
		Com_Printf( "------------------\n" );
	}

	MSG_Init( &msg, to, sizeof( to ) );
	msg.cursize = MSG_ReadBitsCompress( source->data + source->readcount, to,
	                                    source->cursize - source->readcount );

	while ( 1 ) {
		if ( msg.readcount > msg.cursize ) {
			Com_Error( ERR_DROP,
			           "\x15" "CL_ParseServerMessage: read past end of server message" );
		}

		cmd = MSG_ReadByte( &msg );

		if ( cmd == 8 ) {
			SHOWNET( &msg, "END OF MESSAGE" );
			break;
		}

		if ( cl_shownet->integer >= 2 ) {
			if ( !( (const char **)&svc_strings )[ cmd ] ) {
				Com_Printf( "%3i:BAD CMD %i\n", msg.readcount - 1, cmd );
			} else {
				SHOWNET( &msg, ( (const char **)&svc_strings )[ cmd ] );
			}
		}

		switch ( cmd ) {
		default:
			Com_Error( ERR_DROP,
			           "\x15" "CL_ParseServerMessage: Illegible server message %d\n",
			           cmd );
			break;
		case 1:
			break;
		case 5:
			CL_ParseCommandString( &msg );
			break;
		case 2:
			CL_ParseGamestate( &msg );
			break;
		case 7:
			CL_ParseSnapshot( &msg );
			break;
		case 6:
			CL_ParseDownload( &msg );
			break;
		}
	}
}
