#include "server.h"
#include "../script/scr_local.h"
#include "../qcommon/pb_engine.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>


void SV_CloseDownload( client_t *cl );
void SV_UserinfoChanged( client_t *cl );


/* numbers the names of the test clients */
int sv_testClientCounter;


#define MAX_PACKET_USERCMDS     32
#define SV_AUTHORIZE_TIMEOUT    5000
#define SV_DOWNLOAD_BLOCK_SIZE  0x800

#define AUTHORIZE_SERVER_NAME   "codauthorize.activision.com"

void SV_GetChallenge( netadr_t from ) {
	int i;
	int oldest;
	int oldestTime;
	challenge_t *challenge;

	oldest = 0;
	oldestTime = 0x7fffffff;

	challenge = &svs.challenges[0];
	for ( i = 0 ; i < MAX_CHALLENGES ; i++, challenge++ ) {
		if ( !challenge->connected && NET_CompareAdr( from, challenge->adr ) ) {
			break;
		}
		if ( challenge->time < oldestTime ) {
			oldestTime = challenge->time;
			oldest = i;
		}
	}

	if ( i == MAX_CHALLENGES ) {
		challenge = &svs.challenges[oldest];
		challenge->challenge = ( ( rand() << 16 ) ^ rand() ) ^ svs.gameTime;
		challenge->adr = from;
		challenge->firstTime = svs.time;
		challenge->firstPing = 0;
		challenge->time = svs.time;
		challenge->connected = qfalse;
		i = oldest;
	}

	if ( !net_lanauthorize->integer && Sys_IsLANAddress( from ) ) {
		challenge->pingTime = svs.time;
		if ( sv_onlyVisibleClients->integer ) {
			NET_OutOfBandPrint( NS_SERVER, from, "challengeResponse %i %i",
								challenge->challenge,
								sv_onlyVisibleClients->integer );
		} else {
			NET_OutOfBandPrint( NS_SERVER, from, "challengeResponse %i",
								challenge->challenge );
		}
		return;
	}

	if ( !svs.authorizeAddress.ip[0] && svs.authorizeAddress.type != NA_BAD ) {
		Com_Printf( "Resolving %s\n", AUTHORIZE_SERVER_NAME );
		if ( NET_StringToAdr( AUTHORIZE_SERVER_NAME, &svs.authorizeAddress ) == qfalse ) {
			Com_Printf( "Couldn't resolve address\n" );
			return;
		}
		svs.authorizeAddress.port = BigShort( PORT_AUTHORIZE );
		Com_Printf( "%s resolved to %i.%i.%i.%i:%i\n", AUTHORIZE_SERVER_NAME,
					svs.authorizeAddress.ip[0], svs.authorizeAddress.ip[1],
					svs.authorizeAddress.ip[2], svs.authorizeAddress.ip[3],
					BigShort( svs.authorizeAddress.port ) );
	}

	// the master server is always authorized
	if ( svs.time - challenge->firstTime > SV_AUTHORIZE_TIMEOUT
		 && !NET_CompareAdr( from, *SV_MasterAddress() ) ) {
		Com_DPrintf( "authorize server timed out\n" );
		challenge->pingTime = svs.time;
		if ( sv_onlyVisibleClients->integer ) {
			NET_OutOfBandPrint( NS_SERVER, challenge->adr,
								"challengeResponse %i %i",
								challenge->challenge,
								sv_onlyVisibleClients->integer );
		} else {
			NET_OutOfBandPrint( NS_SERVER, challenge->adr,
								"challengeResponse %i",
								challenge->challenge );
		}
		return;
	}

	SV_AuthorizeRequest( from, svs.challenges[i].challenge );
}

/*
==================
SV_AuthorizeRequest

Asks the authorize server to validate the cd key of the client at from
==================
*/
void SV_AuthorizeRequest( netadr_t from, int challenge ) {
	cvar_t      *fs;
	char game[MAX_STRING_CHARS];

	if ( svs.authorizeAddress.type == NA_BAD ) {
		return;
	}

	game[0] = 0;
	fs = Cvar_Get( "fs_game", "", CVAR_SYSTEMINFO | CVAR_INIT );
	if ( fs && fs->string[0] ) {
		strcpy( game, fs->string );
	}

	Com_DPrintf( "sending getIpAuthorize for %s\n", NET_AdrToString( from ) );

	NET_OutOfBandPrint( NS_SERVER, svs.authorizeAddress,
						"getIpAuthorize %i %i.%i.%i.%i %s %i",
						challenge,
						from.ip[0], from.ip[1], from.ip[2], from.ip[3],
						game,
						Cvar_Get( "sv_allowAnonymous", "0", CVAR_SERVERINFO )->integer );
}

/*
==================
SV_IsTempBannedGuid

A guid kicked for cheating stays out for sv_kickBanTime seconds
==================
*/
qboolean SV_IsTempBannedGuid( int guid ) {
	unsigned int i;

	if ( !guid ) {
		return qfalse;
	}

	for ( i = 0 ; i < MAX_TEMPBANS ; i++ ) {
		if ( svs.tempBans[i].guid != guid ) {
			continue;
		}
		if ( svs.gameTime - svs.tempBans[i].banTime > sv_kickBanTime->value * 1000 ) {
			continue;
		}
		return qtrue;
	}

	return qfalse;
}

qboolean SV_IsBannedGuid( int guid ) {
	char        *file;
	char        *text;
	char        *token;
	qboolean banned;

	if ( !guid ) {
		return qfalse;
	}

	if ( FS_ReadFile( "ban.txt", (void **)&file ) < 0 ) {
		return qfalse;
	}

	text = file;
	banned = qfalse;
	while ( 1 ) {
		token = Com_Parse( &text );
		if ( !token[0] ) {
			break;
		}
		if ( atoi( token ) == guid ) {
			banned = qtrue;
			break;
		}
		Com_SkipRestOfLine( &text );
	}

	FS_FreeFile( file );

	return banned;
}

int SV_FindFreeTempBanSlot( void ) {
	unsigned int i;
	int oldest;

	oldest = 0;
	for ( i = 0 ; i < MAX_TEMPBANS ; i++ ) {
		if ( !svs.tempBans[i].guid ) {
			return i;
		}
		if ( svs.tempBans[i].banTime < svs.tempBans[oldest].banTime ) {
			oldest = i;
		}
	}

	return oldest;
}

void SV_BanGuidBriefly( int guid ) {
	int i;

	i = SV_FindFreeTempBanSlot();
	svs.tempBans[i].guid = guid;
	svs.tempBans[i].banTime = svs.gameTime;
}

void SV_BanClient( client_t *cl ) {
	fileHandle_t file;
	char cleanName[64];

	if ( cl->netchan.remoteAddress.type == NA_LOOPBACK ) {
		SV_SendServerCommand( NULL, 0, "e \"EXE_CANNOTKICKHOSTPLAYER\"" );
		return;
	}

	if ( !cl->guid ) {
		return;
	}

	if ( SV_IsBannedGuid( cl->guid ) ) {
		return;
	}

	if ( FS_FOpenFileByMode( "ban.txt", &file, FS_APPEND ) < 0 ) {
		return;
	}

	Q_strncpyz( cleanName, cl->name, sizeof( cleanName ) );
	Q_CleanStr( cleanName );
	FS_Printf( file, "%i %s\r\n", cl->guid, cleanName );
	FS_FCloseFile( file );

	SV_DropClient( cl, "EXE_PLAYERKICKED" );
	cl->lastPacketTime = svs.time;
}

void SV_UnbanClient( const char *name ) {
	int len;
	int nameLen;
	int unbanned;
	qboolean match;
	char        *file;
	char        *text;
	char        *line;
	char cleanName[64];

	len = FS_ReadFile( "ban.txt", (void **)&file );
	if ( len < 0 ) {
		return;
	}

	Q_strncpyz( cleanName, name, sizeof( cleanName ) );
	Q_CleanStr( cleanName );
	nameLen = strlen( cleanName );

	unbanned = 0;
	text = file;
	while ( 1 ) {
		line = text;
		if ( !Com_Parse( &text )[0] ) {
			break;
		}

		while ( *text && *text <= ' ' ) {
			text++;
		}

		match = !_strnicmp( text, cleanName, nameLen )
				&& ( text[nameLen] == '\r' || text[nameLen] == '\n' );

		Com_SkipRestOfLine( &text );

		if ( match ) {
			// remove the whole line
			unbanned++;
			memmove( line, text, len - ( text - file ) + 1 );
			len -= text - line;
			text = line;
		}
	}

	FS_WriteFile( "ban.txt", file, len );
	FS_FreeFile( file );

	if ( unbanned ) {
		Com_Printf( "unbanned %i user(s) named %s\n", unbanned, cleanName );
	} else {
		Com_Printf( "no banned user has name %s\n", cleanName );
	}
}

void SV_AuthorizeIpPacket( netadr_t from ) {
	int challenge;
	int i;
	const char  *s;
	const char  *r;
	char ret[MAX_STRING_CHARS];

	if ( NET_CompareBaseAdr( from, svs.authorizeAddress ) == qfalse ) {
		Com_Printf( "SV_AuthorizeIpPacket: not from authorize server\n" );
		return;
	}

	challenge = atoi( Cmd_Argv( 1 ) );

	i = 0;
	do {
		if ( svs.challenges[i].challenge == challenge ) {
			break;
		}
		i++;
	} while ( i < MAX_CHALLENGES );
	if ( i == MAX_CHALLENGES ) {
		Com_Printf( "SV_AuthorizeIpPacket: challenge not found\n" );
		return;
	}

	svs.challenges[i].pingTime = svs.time;
	s = Cmd_Argv( 2 );
	r = Cmd_Argv( 3 );
	Q_strncpyz( svs.challenges[i].clientPBguid, Cmd_Argv( 5 ), 32 );

	if ( !Q_stricmp( s, "demo" ) ) {
		if ( Cvar_VariableValue( "fs_restrict" ) ) {
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
								"challengeResponse %i", svs.challenges[i].challenge );
			return;
		}
		NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
							"error\nEXE_ERR_NOT_A_DEMO_SERVER" );
		memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
		return;
	}
	if ( !Q_stricmp( s, "accept" ) ) {
		svs.challenges[i].guid = atoi( Cmd_Argv( 4 ) );
		if ( SV_IsBannedGuid( svs.challenges[i].guid ) ) {
			Com_Printf( "rejected connection from permanently banned GUID %i\n", svs.challenges[i].guid );
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
								"error\n\x15You are permanently banned from this server" );
			memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
			return;
		}
		if ( SV_IsTempBannedGuid( svs.challenges[i].guid ) ) {
			Com_Printf( "rejected connection from temporarily banned GUID %i\n", svs.challenges[i].guid );
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
								"error\n\x15You are temporarily banned from this server" );
			memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
			return;
		}
		// the client may already be connecting on this challenge
		if ( svs.challenges[i].connected ) {
			return;
		}
		if ( sv_onlyVisibleClients->integer ) {
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
								"challengeResponse %i %i", svs.challenges[i].challenge,
								sv_onlyVisibleClients->integer );
		} else {
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
								"challengeResponse %i", svs.challenges[i].challenge );
		}
		return;
	}
	if ( !Q_stricmp( s, "deny" ) ) {
		if ( !r || !r[0] ) {
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
								"error\nEXE_ERR_CDKEY_IN_USE" );
		} else if ( !Q_stricmpn( r, "CLIENT_UNKNOWN_TO_AUTH", 99999 ) ) {
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr, "needcdkey" );
		} else if ( !Q_stricmp( r, "BAD_CDKEY" ) ) {
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr, "needcdkey" );
		} else if ( !Q_stricmp( r, "INVALID_CDKEY" ) ) {
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
								"error\nEXE_ERR_CDKEY_IN_USE" );
		} else if ( !Q_stricmp( r, "BANNED_CDKEY" ) ) {
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
								"error\nEXE_ERR_BAD_CDKEY" );
		} else {
			NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
								"error\nEXE_ERR_BAD_CDKEY" );
		}
		memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
		return;
	}

	if ( r && r[0] ) {
		sprintf( ret, "error\n%s", r );
		NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr, ret );
	} else {
		NET_OutOfBandPrint( NS_SERVER, svs.challenges[i].adr,
							"error\nEXE_ERR_BAD_CDKEY" );
	}
	memset( &svs.challenges[i], 0, sizeof( svs.challenges[i] ) );
}

void SV_FreeClient( client_t *cl ) {
	SV_CloseDownload( cl );

	if ( sv.state == SS_GAME ) {
		VM_Call( vm, GAME_CLIENT_DISCONNECT, cl - svs.clients );
	}

	SV_SetUserinfo( cl - svs.clients, "" );
	SV_FreeClientScriptId( cl );
}

void SV_FreeClients( void ) {
	int i;
	client_t    *cl;

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state >= CS_CONNECTED ) {
			SV_FreeClient( cl );
		}
	}

	free( svs.clients );
}

void SV_DirectConnect( netadr_t from ) {
	char userinfo[MAX_INFO_STRING];
	int challengeNum;
	int qport;
	int protocol;
	int i;
	int clientNum;
	int ping;
	int count;
	int startIndex;
	int guid;
	client_t    *cl;
	client_t    *newcl;
	client_t emptyClient;
	const char  *denied;
	const char  *password;
	int clientPb;
	char        *clientGuid;

	Com_DPrintf( "SVC_DirectConnect ()\n" );

	Q_strncpyz( userinfo, Cmd_Argv( 1 ), sizeof( userinfo ) );

	protocol = atoi( Info_ValueForKey( userinfo, "protocol" ) );
	if ( protocol != PROTOCOL_VERSION ) {
		NET_OutOfBandPrint( NS_SERVER, from,
							"error\nEXE_SERVER_IS_DIFFERENT_VER\x15%s\n", "1.5" );
		Com_DPrintf( "    rejected connect from protocol version %i (should be %i)\n",
					 protocol, PROTOCOL_VERSION );
		return;
	}

	challengeNum = atoi( Info_ValueForKey( userinfo, "challenge" ) );
	qport = atoi( Info_ValueForKey( userinfo, "qport" ) );

	cl = svs.clients;
	for ( i = 0 ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( NET_CompareBaseAdr( from, cl->netchan.remoteAddress )
			 && ( cl->netchan.qport == qport
				  || from.port == cl->netchan.remoteAddress.port ) ) {
			if ( svs.time - cl->lastConnectTime
				 < 1000 * sv_reconnectlimit->integer ) {
				Com_DPrintf( "%s:reconnect rejected : too soon\n",
							 NET_AdrToString( from ) );
				return;
			}
			break;
		}
	}

	guid = 0;
	if ( !NET_IsLocalAddress( from ) ) {
		for ( i = 0 ; i < MAX_CHALLENGES ; i++ ) {
			if ( NET_CompareAdr( from, svs.challenges[i].adr )
				 && challengeNum == svs.challenges[i].challenge ) {
				guid = svs.challenges[i].guid;
				break;
			}
		}
		if ( i == MAX_CHALLENGES ) {
			NET_OutOfBandPrint( NS_SERVER, from, "error\nEXE_BAD_CHALLENGE" );
			return;
		}

		if ( svs.challenges[i].firstPing ) {
			ping = svs.challenges[i].firstPing;
		} else {
			ping = svs.time - svs.challenges[i].pingTime;
			svs.challenges[i].firstPing = ping;
		}
		Com_Printf( "Client %i connecting with %i challenge ping from %s\n", i, ping,
					NET_AdrToString( from ) );
		svs.challenges[i].connected = qtrue;

		if ( !Sys_IsLANAddress( from ) ) {
			if ( sv_minPing->value != 0.0f && (float)ping < sv_minPing->value ) {
				NET_OutOfBandPrint( NS_SERVER, from,
									"error\nEXE_ERR_HIGH_PING_ONLY" );
				Com_DPrintf( "Client %i rejected on a too low ping\n", i );
				return;
			}
			if ( sv_maxPing->value != 0.0f && (float)ping > sv_maxPing->value ) {
				NET_OutOfBandPrint( NS_SERVER, from,
									"error\nEXE_ERR_LOW_PING_ONLY" );
				Com_DPrintf( "Client %i rejected on a too high ping: %i\n",
							 i, ping );
				return;
			}
		}
	}

	// PunkBuster may refuse the client
	clientPb = atoi( Info_ValueForKey( userinfo, "cl_punkbuster" ) );
	clientGuid = Info_ValueForKey( userinfo, "cl_guid" );
	denied = PbAuthClient( NET_IsLocalAddress( from ) ? "localhost" : NET_AdrToString( from ),
						   clientPb, clientGuid );
	if ( denied ) {
		if ( !_strnicmp( denied, "error\n", 6 ) ) {
			NET_OutOfBandPrint( NS_SERVER, from, denied );
		}
		return;
	}

	memset( &emptyClient, 0, sizeof( emptyClient ) );

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state == CS_FREE ) {
			continue;
		}
		if ( NET_CompareBaseAdr( from, cl->netchan.remoteAddress )
			 && ( cl->netchan.qport == qport
				  || from.port == cl->netchan.remoteAddress.port ) ) {
			Com_Printf( "%s:reconnect\n", NET_AdrToString( from ) );
			newcl = cl;
			if ( cl->state >= CS_CONNECTED ) {
				SV_FreeClient( cl );
			}
			goto gotnewcl;
		}
	}

	password = Info_ValueForKey( userinfo, "password" );
	if ( !strcmp( password, sv_privatePassword->string ) ) {
		startIndex = 0;
	} else {
		startIndex = sv_privateClients->integer;
	}

	newcl = NULL;
	for ( i = startIndex ; i < sv_maxclients->integer ; i++ ) {
		cl = &svs.clients[i];
		if ( cl->state == CS_FREE ) {
			newcl = cl;
			break;
		}
	}

	if ( !newcl ) {
		NET_OutOfBandPrint( NS_SERVER, from, "error\nEXE_SERVERISFULL" );
		Com_DPrintf( "Rejected a connection.\n" );
		return;
	}

	cl->reliableAcknowledge = 0;
	cl->reliableSequence = 0;

gotnewcl:
	*newcl = emptyClient;
	clientNum = (int)( newcl - svs.clients );
	newcl->gentity = SV_GentityNum( clientNum );
	newcl->scriptId = Scr_AllocArray();
	newcl->challenge = challengeNum;
	newcl->guid = guid;

	Netchan_Setup( &newcl->netchan, NS_SERVER, from, qport );

	Q_strncpyz( newcl->userinfo, userinfo, sizeof( newcl->userinfo ) );

	denied = (const char *)VM_Call( vm, GAME_CLIENT_CONNECT, clientNum,
									newcl->scriptId );
	if ( denied ) {
		NET_OutOfBandPrint( NS_SERVER, from, "error\n%s", denied );
		Com_DPrintf( "Game rejected a connection: %s.\n", denied );
		SV_FreeClientScriptId( newcl );
		return;
	}

	SV_UserinfoChanged( newcl );

	svs.challenges[i].firstPing = 0;

	NET_OutOfBandPrint( NS_SERVER, from, "connectResponse" );
	Com_Printf( "Going from CS_FREE to CS_CONNECTED for %s (num %i guid %i)\n",
				newcl->name, clientNum, newcl->guid );

	newcl->state = CS_CONNECTED;
	newcl->lastPacketTime = svs.time;
	newcl->lastConnectTime = svs.time;
	newcl->nextSnapshotTime = svs.time;
	newcl->gamestateMessageNum = -1;

	count = 0;
	for ( i = 0 ; i < sv_maxclients->integer ; i++ ) {
		if ( svs.clients[i].state >= CS_CONNECTED ) {
			count++;
		}
	}
	if ( count == 1 || count == sv_maxclients->integer ) {
		svs.nextHeartbeatTime = 0x80000000;
	}
}

void SV_FreeClientScriptPers( void ) {
	int i;
	client_t    *cl;

	cl = svs.clients;
	for ( i = 0 ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state >= CS_CONNECTED ) {
			SV_FreeClientScriptId( cl );
			cl->scriptId = Scr_AllocArray();
		}
	}
}

void SV_DropClient( client_t *drop, const char *reason ) {
	int i;
	challenge_t *challenge;
	char name[MAX_NAME_LENGTH];

	if ( drop->state == CS_ZOMBIE ) {
		return;
	}

	drop->dropReason = NULL;
	strcpy( name, drop->name );
	SV_FreeClient( drop );
	Com_DPrintf( "Going to CS_ZOMBIE for %s\n", name );

	drop->state = CS_ZOMBIE;

	if ( !drop->gentity ) {
		challenge = &svs.challenges[0];
		for ( i = 0 ; i < MAX_CHALLENGES ; i++, challenge++ ) {
			if ( NET_CompareAdr( drop->netchan.remoteAddress, challenge->adr ) ) {
				challenge->connected = qfalse;
				break;
			}
		}
	}

	if ( Q_stricmp( reason, "EXE_DISCONNECTED" ) ) {
		SV_SendServerCommand( NULL, 0, "e \"\x15%s^7 \x14%s\"",
							  name, reason );
	}

	Com_Printf( "%i:%s %s\n", (int)( drop - svs.clients ), name, reason );

	// a reason that is not a localized string is shown after the player's name
	if ( !SEH_StringEd_GetString( reason ) ) {
		SV_SendServerCommand( drop, 1, va( "w \"%s^7 %s\"", name, reason ) );
	} else {
		SV_SendServerCommand( drop, 1, va( "w \"%s\"", reason ) );
	}

	for ( i = 0 ; i < sv_maxclients->integer ; i++ ) {
		if ( svs.clients[i].state >= CS_CONNECTED ) {
			break;
		}
	}
	if ( i == sv_maxclients->integer ) {
		svs.nextHeartbeatTime = 0x80000000;
	}
}

void SV_DelayDropClient( client_t *cl, const char *reason ) {
	if ( cl->state != CS_ZOMBIE && !cl->dropReason ) {
		cl->dropReason = reason;
	}
}

/*
==================
PB_DropClient

PunkBuster kicks a client
==================
*/
void PB_DropClient( int clientIndex, char *reason ) {
	SV_DropClient( svs.clients + clientIndex, reason );
}

void SV_SendClientGameState( client_t *client ) {
	int start;
	entityState_t nullstate;
	svEntity_t     *svEnt;
	msg_t msg;
	byte msgBuffer[MAX_MSGLEN];

	while ( client->state != CS_FREE && client->netchan.unsentFragments ) {
		SV_Netchan_TransmitNextFragment( &client->netchan );
	}

	Com_DPrintf( "SV_SendClientGameState() for %s\n", client->name );
	Com_DPrintf( "Going from CS_CONNECTED to CS_PRIMED for %s\n", client->name );

	client->state = CS_PRIMED;
	client->pureAuthentic = 0;

	client->gamestateMessageNum = client->netchan.outgoingSequence;

	MSG_Init( &msg, msgBuffer, sizeof( msgBuffer ) );

	MSG_WriteLong( &msg, client->lastClientCommand );

	SV_UpdateServerCommandsToClient( client, &msg );

	MSG_WriteByte( &msg, svc_gamestate );
	MSG_WriteLong( &msg, client->reliableSequence );

	for ( start = 0 ; start < MAX_CONFIGSTRINGS ; start++ ) {
		if ( sv.configstrings[start][0] ) {
			MSG_WriteByte( &msg, svc_configstring );
			MSG_WriteShort( &msg, start );
			MSG_WriteBigString( &msg, sv.configstrings[start] );
		}
	}

	memset( &nullstate, 0, sizeof( nullstate ) );
	for ( start = 0 ; start < MAX_GENTITIES ; start++ ) {
		svEnt = &sv.svEntities[start];
		if ( !svEnt->baseline.number ) {
			continue;
		}
		MSG_WriteByte( &msg, svc_baseline );
		MSG_WriteDeltaEntity( &msg, &nullstate, &svEnt->baseline, qtrue );
	}

	MSG_WriteByte( &msg, svc_EOF );

	MSG_WriteLong( &msg, (int)( client - svs.clients ) );

	MSG_WriteLong( &msg, sv.checksumFeed );

	MSG_WriteByte( &msg, svc_EOF );

	Com_DPrintf( "Sending %i bytes in gamestate to client: %i\n",
				 msg.cursize, (int)( client - svs.clients ) );

	SV_SendMessageToClient( &msg, client );

	if ( !com_timescale->integer && client->state != CS_FREE && client->netchan.unsentFragments ) {
		SV_Netchan_TransmitNextFragment( &client->netchan );
	}
}

void SV_ClientEnterWorld( client_t *cl, usercmd_t *cmd ) {
	int clientNum;
	sharedEntity_t   *ent;

	Com_DPrintf( "Going from CS_PRIMED to CS_ACTIVE for %s\n", cl->name );
	cl->state = CS_ACTIVE;

	clientNum = (int)( cl - svs.clients );
	ent = SV_GentityNum( clientNum );
	ent->s.number = clientNum;
	cl->gentity = ent;

	cl->deltaMessage = -1;
	cl->nextSnapshotTime = svs.time;
	cl->lastUsercmd = *cmd;

	VM_Call( vm, GAME_CLIENT_BEGIN, (int)( cl - svs.clients ) );
}

void SV_CloseDownload( client_t *cl ) {
	int i;

	if ( cl->download ) {
		FS_FCloseFile( cl->download );
	}
	cl->download = 0;
	cl->downloadName[0] = 0;

	/* free the temporary buffer space */
	for ( i = 0 ; i < MAX_DOWNLOAD_WINDOW ; i++ ) {
		if ( cl->downloadBlocks[i] ) {
			Z_FreeInternal( cl->downloadBlocks[i] );
			cl->downloadBlocks[i] = NULL;
		}
	}
}

void SV_StopDownload_f( client_t *cl ) {
	if ( cl->downloadName[0] ) {
		Com_DPrintf( "clientDownload: %d : file \"%s\" aborted\n",
					 (int)( cl - svs.clients ), cl->downloadName );
	}
	SV_CloseDownload( cl );
}

void SV_DoneDownload_f( client_t *cl ) {
	Com_DPrintf( "clientDownload: %s Done\n", cl->name );
	SV_SendClientGameState( cl );
}

void SV_RetransmitDownload_f( client_t *cl ) {
	int block;

	block = atoi( Cmd_Argv( 1 ) );
	if ( block == cl->downloadClientBlock ) {
		cl->downloadXmitBlock = cl->downloadClientBlock;
	}
}

void SV_NextDownload_f( client_t *cl ) {
	int block;

	block = atoi( Cmd_Argv( 1 ) );
	if ( block == cl->downloadClientBlock ) {
		Com_DPrintf( "clientDownload: %d : client acknowledge of block %d\n",
					 (int)( cl - svs.clients ), block );

		if ( !cl->downloadBlockSize[cl->downloadClientBlock % MAX_DOWNLOAD_WINDOW] ) {
			Com_Printf( "clientDownload: %d : file \"%s\" completed\n",
						(int)( cl - svs.clients ), cl->downloadName );
			SV_CloseDownload( cl );
			return;
		}

		cl->downloadSendTime = svs.time;
		cl->downloadClientBlock++;
		return;
	}

	SV_DropClient( cl, "broken download" );
}

void SV_BeginDownload_f( client_t *cl ) {
	SV_CloseDownload( cl );

	Q_strncpyz( cl->downloadName, Cmd_Argv( 1 ), sizeof( cl->downloadName ) );
}

/*
==================
SV_WWWDownload_f

The client reports on the http download it was redirected to
==================
*/
void SV_WWWDownload_f( client_t *cl ) {
	char    *subcmd;

	subcmd = Cmd_Argv( 1 );

	// only accept wwwdl commands for clients we redirected ourselves
	if ( !cl->downloadingWWW ) {
		Com_Printf( "SV_WWWDownload: unexpected wwwdl '%s' for client '%s'\n", subcmd, cl->name );
		SV_DropClient( cl, "PATCH_1_5_WWW_UNEXPECTEDDOWLOADMESSAGE" );
		return;
	}

	if ( !Q_stricmp( subcmd, "ack" ) ) {
		if ( cl->clientDownloadingWWW ) {
			Com_Printf( "WARNING: dupe wwwdl ack from client '%s'\n", cl->name );
		}
		cl->clientDownloadingWWW = qtrue;
		return;
	}

	if ( !Q_stricmp( subcmd, "bbl8r" ) ) {
		SV_DropClient( cl, "PATCH_1_5_WWW_DOWNLOADDISCONNECTED" );
		return;
	}

	// below for messages that only happen during/after the download
	if ( !cl->clientDownloadingWWW ) {
		Com_Printf( "SV_WWWDownload: unexpected wwwdl '%s' for client '%s'\n", subcmd, cl->name );
		SV_DropClient( cl, "PATCH_1_5_WWW_UNEXPECTEDDOWLOADMESSAGE" );
		return;
	}

	if ( !Q_stricmp( subcmd, "done" ) ) {
		cl->download = 0;
		cl->downloadName[0] = 0;
		cl->clientDownloadingWWW = qfalse;
		return;
	}

	if ( !Q_stricmp( subcmd, "fail" ) ) {
		cl->download = 0;
		cl->downloadName[0] = 0;
		cl->clientDownloadingWWW = qfalse;
		cl->wwwFallback = qtrue;
		// send a reconnect
		SV_SendClientGameState( cl );
		return;
	}

	if ( !Q_stricmp( subcmd, "chkfail" ) ) {
		Com_Printf( "WARNING: client '%s' reports that the redirect download for '%s' had wrong checksum.\n", cl->name, cl->downloadName );
		Com_Printf( "         you should check your download redirect configuration.\n" );
		cl->download = 0;
		cl->downloadName[0] = 0;
		cl->clientDownloadingWWW = qfalse;
		cl->wwwFallback = qtrue;
		// send a reconnect
		SV_SendClientGameState( cl );
		return;
	}

	Com_Printf( "SV_WWWDownload: unknown wwwdl subcommand '%s' for client '%s'\n", subcmd, cl->name );
	SV_DropClient( cl, "PATCH_1_5_WWW_UNEXPECTEDDOWLOADMESSAGE" );
}

/*
==================
SV_WWWRedirectClient

Sends the client to sv_wwwBaseURL for its download
==================
*/
qboolean SV_WWWRedirectClient( client_t *cl, msg_t *msg ) {
	fileHandle_t handle;
	int downloadSize;
	int download_flag;

	download_flag = 0;

	downloadSize = FS_SV_FOpenFileRead( cl->downloadName, &handle );
	if ( downloadSize ) {
		FS_FCloseFile( handle );     // don't keep open, we only care about the size

		Q_strncpyz( cl->downloadURL, va( "%s/%s", sv_wwwBaseURL->string, cl->downloadName ), sizeof( cl->downloadURL ) );
		Com_Printf( "Redirecting client '%s' to %s\n", cl->name, cl->downloadURL );
		cl->downloadingWWW = qtrue;

		MSG_WriteByte( msg, svc_download );
		MSG_WriteShort( msg, -1 );       // block -1 means http download
		MSG_WriteString( msg, cl->downloadURL );
		MSG_WriteLong( msg, downloadSize );
		if ( sv_wwwDlDisconnected->integer ) {
			download_flag |= 1;
		}
		MSG_WriteLong( msg, download_flag );

		cl->downloadName[0] = 0;
		return qtrue;
	}

	// that should NOT happen - even regular download would fail then anyway
	Com_Printf( "ERROR: Client '%s': couldn't extract file size for %s\n", cl->downloadName );
	return qfalse;
}

/*
==================
SV_BadDownload

Aborts an attempted download
==================
*/
void SV_BadDownload( client_t *cl, msg_t *msg ) {
	MSG_WriteByte( msg, svc_download );
	MSG_WriteShort( msg, 0 );        // client is expecting block zero
	MSG_WriteLong( msg, -1 );        // illegal file size

	cl->downloadName[0] = 0;
}

/*
==================
SV_CheckFallbackURL

There is no fallback URL: a client that cannot take the http download gets no download
==================
*/
qboolean SV_CheckFallbackURL( client_t *cl, msg_t *msg ) {
	return qtrue;
}

void SV_WriteDownloadToClient( client_t *cl, msg_t *msg ) {
	int curindex;
	int rate;
	int blockspersnap;
	int idPack;
	char errorMessage[MAX_STRING_CHARS];

	if ( !cl->downloadName[0] ) {
		return;
	}

	// the client is doing an http download
	if ( cl->clientDownloadingWWW ) {
		return;
	}

	if ( !cl->download ) {
		Com_Printf( "clientDownload: %d : beginning \"%s\"\n",
					(int)( cl - svs.clients ), cl->downloadName );

		idPack = FS_idPak( cl->downloadName, "main" );

		if ( !sv_allowDownload->integer || idPack
			 || ( cl->downloadSize = FS_SV_FOpenFileRead( cl->downloadName,
														  &cl->download ) ) <= 0 ) {
			if ( idPack ) {
				Com_Printf( "clientDownload: %d : \"%s\" cannot download id pk3 files\n",
							(int)( cl - svs.clients ), cl->downloadName );
				Com_sprintf( errorMessage, sizeof( errorMessage ),
							 "EXE_CANTAUTODLGAMEPAK\x15%s", cl->downloadName );
			} else if ( !sv_allowDownload->integer ) {
				Com_Printf( "clientDownload: %d : \"%s\" download disabled",
							(int)( cl - svs.clients ), cl->downloadName );
				if ( sv_pure->integer ) {
					Com_sprintf( errorMessage, sizeof( errorMessage ),
								 "EXE_AUTODL_SERVERDISABLED_PURE\x15%s",
								 cl->downloadName );
				} else {
					Com_sprintf( errorMessage, sizeof( errorMessage ),
								 "EXE_AUTODL_SERVERDISABLED\x15%s",
								 cl->downloadName );
				}
			} else {
				Com_Printf( "clientDownload: %d : \"%s\" file not found on server\n",
							(int)( cl - svs.clients ), cl->downloadName );
				Com_sprintf( errorMessage, sizeof( errorMessage ),
							 "EXE_AUTODL_FILENOTONSERVER\x15%s", cl->downloadName );
			}

			MSG_WriteByte( msg, svc_download );
			MSG_WriteShort( msg, 0 );
			MSG_WriteLong( msg, -1 );
			MSG_WriteString( msg, errorMessage );

			cl->downloadName[0] = 0;
			return;
		}

		if ( sv_wwwDownload->integer ) {
			if ( cl->wwwOk ) {
				if ( !cl->wwwFallback ) {
					if ( SV_WWWRedirectClient( cl, msg ) ) {
						return;
					}
				} else {
					cl->wwwFallback = qfalse;
					if ( SV_CheckFallbackURL( cl, msg ) ) {
						return;
					}
					Com_Printf( "Client '%s': falling back to regular downloading for failed file %s\n", cl->name, cl->downloadName );
				}
			} else {
				if ( SV_CheckFallbackURL( cl, msg ) ) {
					return;
				}
				Com_Printf( "Client '%s' is not configured for www download\n", cl->name );
			}
		}

		cl->downloadingWWW = qfalse;

		cl->downloadSize = FS_SV_FOpenFileRead( cl->downloadName, &cl->download );
		if ( cl->downloadSize <= 0 ) {
			Com_Printf( "clientDownload: %d : \"%s\" file not found on server\n",
						(int)( cl - svs.clients ), cl->downloadName );
			Com_sprintf( errorMessage, sizeof( errorMessage ),
						 "EXE_AUTODL_FILENOTONSERVER\x15%s", cl->downloadName );
			SV_BadDownload( cl, msg );
			MSG_WriteString( msg, errorMessage );
			return;
		}

		cl->downloadCurrentBlock = cl->downloadClientBlock = cl->downloadXmitBlock = 0;
		cl->downloadCount = 0;
		cl->downloadEOF = qfalse;
	}

	while ( cl->downloadCurrentBlock - cl->downloadClientBlock < MAX_DOWNLOAD_WINDOW
			&& cl->downloadSize != cl->downloadCount ) {

		curindex = cl->downloadCurrentBlock % MAX_DOWNLOAD_WINDOW;

		if ( !cl->downloadBlocks[curindex] ) {
			cl->downloadBlocks[curindex] = (byte *)Z_MallocInternal( SV_DOWNLOAD_BLOCK_SIZE );
		}

		cl->downloadBlockSize[curindex] = FS_Read( cl->downloadBlocks[curindex],
												   SV_DOWNLOAD_BLOCK_SIZE,
												   cl->download );
		if ( cl->downloadBlockSize[curindex] < 0 ) {
			cl->downloadCount = cl->downloadSize;
			break;
		}

		cl->downloadCount += cl->downloadBlockSize[curindex];
		cl->downloadCurrentBlock++;
	}

	if ( cl->downloadCount == cl->downloadSize
		 && !cl->downloadEOF
		 && cl->downloadCurrentBlock - cl->downloadClientBlock < MAX_DOWNLOAD_WINDOW ) {
		cl->downloadBlockSize[cl->downloadCurrentBlock % MAX_DOWNLOAD_WINDOW] = 0;
		cl->downloadCurrentBlock++;
		cl->downloadEOF = qtrue;
	}

	rate = cl->rate;
	if ( sv_maxRate->integer ) {
		if ( sv_maxRate->integer < 1000 ) {
			Cvar_Set( "sv_MaxRate", "1000" );
		}
		if ( sv_maxRate->integer < rate ) {
			rate = sv_maxRate->integer;
		}
	}

	if ( !rate ) {
		blockspersnap = 1;
	} else {
		blockspersnap = ( ( rate * cl->snapshotMsec ) / 1000 + SV_DOWNLOAD_BLOCK_SIZE )
						/ SV_DOWNLOAD_BLOCK_SIZE;
		if ( blockspersnap < 0 ) {
			blockspersnap = 1;
		}
	}

	while ( blockspersnap-- ) {
		if ( cl->downloadClientBlock == cl->downloadCurrentBlock ) {
			return;
		}

		if ( cl->downloadXmitBlock == cl->downloadCurrentBlock ) {
			if ( svs.time - cl->downloadSendTime <= 1000 ) {
				return;
			}
			cl->downloadXmitBlock = cl->downloadClientBlock;
		}

		curindex = cl->downloadXmitBlock % MAX_DOWNLOAD_WINDOW;

		MSG_WriteByte( msg, svc_download );
		MSG_WriteShort( msg, cl->downloadXmitBlock );

		if ( !cl->downloadXmitBlock ) {
			MSG_WriteLong( msg, cl->downloadSize );
		}

		MSG_WriteShort( msg, cl->downloadBlockSize[curindex] );

		if ( cl->downloadBlockSize[curindex] ) {
			MSG_WriteData( msg, cl->downloadBlockSize[curindex],
						   cl->downloadBlocks[curindex] );
		}

		Com_DPrintf( "clientDownload: %d : writing block %d\n",
					 (int)( cl - svs.clients ), cl->downloadXmitBlock );

		cl->downloadXmitBlock++;
		cl->downloadSendTime = svs.time;
	}
}

void SV_Disconnect_f( client_t *cl ) {
	SV_DropClient( cl, "EXE_DISCONNECTED" );
}

void SV_VerifyPaks_f( client_t *cl ) {
	int nChkSum1, nChkSum2, nClientPaks, nServerPaks, i, j, nCurArg;
	int nClientChkSum[1024];
	int nServerChkSum[1024];
	const char  *pPaks, *pArg;
	qboolean bGood;

	nChkSum1 = nChkSum2 = 0;

	bGood = ( FS_FileIsInPAK( FS_ShiftStr( "eicogaoraz:80fnn", -2 ), &nChkSum1 ) == 1 );
	if ( bGood ) {
		bGood = ( FS_FileIsInPAK( FS_ShiftStr( "zndrud}=;3iqq", -5 ), &nChkSum2 ) == 1 );
	}

	nClientPaks = Cmd_Argc();

	nCurArg = 1;

	while ( bGood ) {
		if ( Cmd_Argc() < 6 ) {
			bGood = qfalse;
			break;
		}
		pArg = Cmd_Argv( nCurArg++ );
		if ( !pArg || *pArg == '@' || atoi( pArg ) != nChkSum1 ) {
			bGood = qfalse;
			break;
		}
		pArg = Cmd_Argv( nCurArg++ );
		if ( !pArg || *pArg == '@' || atoi( pArg ) != nChkSum2 ) {
			bGood = qfalse;
			break;
		}
		pArg = Cmd_Argv( nCurArg++ );
		if ( *pArg != '@' ) {
			bGood = qfalse;
			break;
		}
		for ( i = 0 ; nCurArg < nClientPaks ; i++ ) {
			nClientChkSum[i] = atoi( Cmd_Argv( nCurArg++ ) );
		}

		nClientPaks = i - 1;

		for ( i = 0 ; i < nClientPaks ; i++ ) {
			for ( j = 0 ; j < nClientPaks ; j++ ) {
				if ( i == j ) {
					continue;
				}
				if ( nClientChkSum[i] == nClientChkSum[j] ) {
					bGood = qfalse;
					break;
				}
			}
			if ( bGood == qfalse ) {
				break;
			}
		}
		if ( bGood == qfalse ) {
			break;
		}

		pPaks = FS_LoadedPakPureChecksums();
		Cmd_TokenizeString( pPaks );
		nServerPaks = Cmd_Argc();
		if ( nServerPaks > 1024 ) {
			nServerPaks = 1024;
		}

		for ( i = 0 ; i < nServerPaks ; i++ ) {
			nServerChkSum[i] = atoi( Cmd_Argv( i ) );
		}

		for ( i = 0 ; i < nClientPaks ; i++ ) {
			for ( j = 0 ; j < nServerPaks ; j++ ) {
				if ( nClientChkSum[i] == nServerChkSum[j] ) {
					break;
				}
			}
			if ( j >= nServerPaks ) {
				bGood = qfalse;
				break;
			}
		}
		if ( bGood == qfalse ) {
			break;
		}

		nChkSum1 = sv.checksumFeed;
		for ( i = 0 ; i < nClientPaks ; i++ ) {
			nChkSum1 ^= nClientChkSum[i];
		}
		nChkSum1 ^= nClientPaks;
		if ( nChkSum1 != nClientChkSum[nClientPaks] ) {
			bGood = qfalse;
			break;
		}

		break;
	}

	if ( bGood ) {
		cl->pureAuthentic = 1;
	} else {
		cl->pureAuthentic = 2;
	}
}

void SV_ResetPureClient_f( client_t *cl ) {
	cl->pureAuthentic = 0;
}

void SV_UserinfoChanged( client_t *cl ) {
	const char  *val;
	int i;

	Q_strncpyz( cl->name, Info_ValueForKey( cl->userinfo, "name" ),
				sizeof( cl->name ) );

	if ( Sys_IsLANAddress( cl->netchan.remoteAddress ) && com_dedicated->integer != 2 ) {
		cl->rate = 99999;
	} else {
		val = Info_ValueForKey( cl->userinfo, "rate" );
		if ( strlen( val ) ) {
			i = atoi( val );
			cl->rate = i;
			if ( cl->rate < 1000 ) {
				cl->rate = 1000;
			} else if ( cl->rate > 90000 ) {
				cl->rate = 90000;
			}
		} else {
			cl->rate = 5000;
		}
	}

	val = Info_ValueForKey( cl->userinfo, "handicap" );
	if ( strlen( val ) ) {
		i = atoi( val );
		if ( i <= 0 || i > 100 || strlen( val ) > 4 ) {
			Info_SetValueForKey( cl->userinfo, "handicap", "100" );
		}
	}

	val = Info_ValueForKey( cl->userinfo, "snaps" );
	if ( strlen( val ) ) {
		i = atoi( val );
		if ( i < 1 ) {
			i = 1;
		} else if ( i > 30 ) {
			i = 30;
		}
		cl->snapshotMsec = 1000 / i;
	} else {
		cl->snapshotMsec = 50;
	}

	// the client's http download preference
	val = Info_ValueForKey( cl->userinfo, "cl_wwwDownload" );
	cl->wwwOk = qfalse;
	if ( strlen( val ) ) {
		i = atoi( val );
		if ( i ) {
			cl->wwwOk = qtrue;
		}
	}
}

void SV_UpdateUserinfo_f( client_t *cl ) {
	Q_strncpyz( cl->userinfo, Cmd_Argv( 1 ), sizeof( cl->userinfo ) );

	SV_UserinfoChanged( cl );

	VM_Call( vm, GAME_CLIENT_USERINFO_CHANGED, (int)( cl - svs.clients ) );
}

typedef struct {
	const char  *name;
	void ( *func )( client_t *cl );
} ucmd_t;

qboolean SV_ExecuteClientCommand( const char *cmd, client_t *cl, qboolean clientOK ) {
	ucmd_t  *u;
	static ucmd_t ucmds[] = {
		{ "userinfo",   SV_UpdateUserinfo_f },
		{ "disconnect", SV_Disconnect_f },
		{ "cp",         SV_VerifyPaks_f },
		{ "vdr",        SV_ResetPureClient_f },
		{ "download",   SV_BeginDownload_f },
		{ "nextdl",     SV_NextDownload_f },
		{ "stopdl",     SV_StopDownload_f },
		{ "donedl",     SV_DoneDownload_f },
		{ "retransdl",  SV_RetransmitDownload_f },
		{ "wwwdl",      SV_WWWDownload_f },
		{ NULL,         NULL }
	};

	XAnimSetUser( 1 );

	Cmd_TokenizeString( cmd );

	for ( u = ucmds ; u->name ; u++ ) {
		if ( !strcmp( Cmd_Argv( 0 ), u->name ) ) {
			u->func( cl );
			break;
		}
	}

	if ( clientOK && !u->name && sv.state == SS_GAME ) {
		return VM_Call( vm, GAME_CLIENT_COMMAND, (int)( cl - svs.clients ) );
	}

	return clientOK;
}

qboolean SV_ClientCommand( msg_t *msg, client_t *cl ) {
	int seq;
	const char  *s;
	qboolean clientOk;
	qboolean floodprotect;

	clientOk = qtrue;
	floodprotect = qtrue;

	seq = MSG_ReadLong( msg );
	s = MSG_ReadString( msg );

	if ( cl->lastClientCommand >= seq ) {
		return qtrue;
	}

	if ( sv_showCommands->integer ) {
		Com_Printf( "clientCommand: %i : %s\n", seq, s );
	}

	if ( seq > cl->lastClientCommand + 1 ) {
		Com_Printf( "Client %s lost %i clientCommands\n", cl->name,
					seq - cl->lastClientCommand + 1 );
		SV_DropClient( cl, "EXE_LOSTRELIABLECOMMANDS" );
		return qfalse;
	}

	if ( !Q_strncmp( "team ", s, 5 )
		 || !Q_strncmp( "score ", s, 6 )
		 || !Q_strncmp( "mr ", s, 3 ) ) {
		floodprotect = qfalse;
	}

	if ( !com_cl_running->integer
		 && cl->state >= CS_ACTIVE
		 && sv_floodProtect->integer
		 && svs.time < cl->nextReliableTime
		 && floodprotect ) {
		clientOk = qfalse;
		Com_DPrintf( "client text ignored for %s: %s\n", cl->name, Cmd_Argv( 0 ) );
	}

	if ( floodprotect ) {
		cl->nextReliableTime = svs.time + 800;
	}

	SV_ExecuteClientCommand( s, cl, clientOk );

	cl->lastClientCommand = seq;
	Com_sprintf( cl->lastClientCommandString,
				 sizeof( cl->lastClientCommandString ), "%s", s );

	return qtrue;
}

void SV_ClientThink( client_t *cl, usercmd_t *cmd ) {
	cl->lastUsercmd = *cmd;

	if ( cl->state != CS_ACTIVE ) {
		return;
	}

	XAnimSetUser( 1 );
	VM_Call( vm, GAME_CLIENT_THINK, (int)( cl - svs.clients ) );
}

void SV_UserMove( qboolean delta, client_t *cl, msg_t *msg ) {
	int i;
	int key;
	int cmdCount;
	usercmd_t nullcmd;
	usercmd_t cmds[MAX_PACKET_USERCMDS];
	usercmd_t   *cmd, *oldcmd;
	const playerState_t *ps;

	if ( delta ) {
		cl->deltaMessage = cl->messageAcknowledge;
	} else {
		cl->deltaMessage = -1;
	}

	if ( cl->reliableSequence - cl->reliableAcknowledge >= MAX_RELIABLE_COMMANDS ) {
		return;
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

	key = sv.checksumFeed;
	key ^= cl->messageAcknowledge;
	key ^= Com_HashKey(
		cl->reliableCommands[cl->reliableAcknowledge & ( MAX_RELIABLE_COMMANDS - 1 )].command,
		32 );

	ps = SV_GameClientNum( cl - svs.clients );

	MSG_SetDefaultUserCmd( ps, &nullcmd );
	oldcmd = &nullcmd;

	for ( i = 0 ; i < cmdCount ; i++ ) {
		cmd = &cmds[i];
		MSG_ReadDeltaUsercmdKey( msg, key, oldcmd, cmd );
		if ( !VM_Call( vm, GAME_IS_VALID_WEAPON, cmd->weapon ) ) {
			cmd->weapon = (byte)ps->weapon;
		}
		oldcmd = cmd;
	}

	cl->frames[cl->messageAcknowledge & PACKET_MASK].messageAcked = svs.time;

	if ( cl->state == CS_PRIMED ) {
		XAnimSetUser( 1 );
		SV_ClientEnterWorld( cl, &cmds[0] );
	}

	if ( sv_pure->integer && !cl->pureAuthentic ) {
		SV_DropClient( cl, "EXE_CANNOTVALIDATEPURECLIENT" );
		return;
	}

	if ( cl->state != CS_ACTIVE ) {
		cl->deltaMessage = -1;
		return;
	}

	for ( i = 0 ; i < cmdCount ; i++ ) {
		if ( cmds[i].serverTime > cmds[cmdCount - 1].serverTime ) {
			continue;
		}
		if ( cmds[i].serverTime <= cl->lastUsercmd.serverTime ) {
			continue;
		}
		SV_ClientThink( cl, &cmds[i] );
	}
}

/* returns the client number, -1 if there is no free slot */
int SV_AddTestClient( void ) {
	int i;
	client_t    *cl;
	netadr_t adr;
	usercmd_t cmd;
	char userinfo[MAX_INFO_STRING];

	cl = svs.clients;
	for ( i = 0 ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state == CS_FREE ) {
			break;
		}
	}
	if ( i == sv_maxclients->integer ) {
		return -1;
	}

	sprintf( userinfo,
			 "connect \"\\cl_guid\\unknown\\cg_predictItems\\1\\cl_punkbuster\\0\\cl_anonymous\\0\\handicap\\100"
			 "\\color\\4\\head\\default\\model\\multi\\snaps\\20\\rate\\5000"
			 "\\name\\bot%d\\protocol\\%d\"",
			 sv_testClientCounter, PROTOCOL_VERSION );
	Cmd_TokenizeString( userinfo );

	memset( &adr, 0, sizeof( adr ) );
	adr.type = NA_BOT;
	adr.port = (unsigned short)sv_testClientCounter;
	sv_testClientCounter++;
	SV_DirectConnect( adr );

	cl = svs.clients;
	for ( i = 0 ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state == CS_FREE ) {
			continue;
		}
		if ( NET_CompareBaseAdr( adr, cl->netchan.remoteAddress ) ) {
			break;
		}
	}
	if ( i == sv_maxclients->integer ) {
		return -1;
	}

	XAnimSetUser( 1 );
	cl->bIsTestClient = 1;
	SV_SendClientGameState( cl );

	memset( &cmd, 0, sizeof( cmd ) );
	SV_ClientEnterWorld( cl, &cmd );
	return i;
}

void SV_ExecuteClientMessage( client_t *cl, msg_t *msg ) {
	int c;
	msg_t decoded;
	byte decodedBuf[MAX_MSGLEN];

	MSG_Init( &decoded, decodedBuf, sizeof( decodedBuf ) );
	decoded.cursize = MSG_ReadBitsCompress( &msg->data[msg->readcount], decodedBuf,
											msg->cursize - msg->readcount );

	if ( cl->serverId != sv_rollingServerId && !cl->downloadName[0] ) {
		if ( ( cl->serverId & 0xF0 ) == ( sv_rollingServerId & 0xF0 ) ) {
			if ( cl->state == CS_PRIMED ) {
				XAnimSetUser( 1 );
				SV_ClientEnterWorld( cl, &cl->lastUsercmd );
			}
		} else if ( cl->messageAcknowledge > cl->gamestateMessageNum ) {
			Com_DPrintf( "%s : dropped gamestate, resending\n", cl->name );
			SV_SendClientGameState( cl );
			if ( net_lanauthorize->integer || !Sys_IsLANAddress( cl->netchan.remoteAddress ) ) {
				SV_AuthorizeRequest( cl->netchan.remoteAddress, cl->challenge );
			}
		}
		return;
	}

	do {
		c = MSG_ReadBits( &decoded, 2 );
		if ( c == clc_EOF ) {
			break;
		}
		if ( c != clc_clientCommand ) {
			break;
		}
		if ( !SV_ClientCommand( &decoded, cl ) ) {
			return;
		}
		if ( cl->state == CS_ZOMBIE ) {
			return;
		}
	} while ( 1 );

	if ( sv_pure->integer && cl->pureAuthentic == 2 ) {
		cl->nextSnapshotTime = -1;
		cl->state = CS_ACTIVE;
		SV_SendClientSnapshot( cl );
		SV_DropClient( cl, "EXE_UNPURECLIENTDETECTED" );
	}

	if ( c == clc_move ) {
		SV_UserMove( qtrue, cl, &decoded );
	} else if ( c == clc_moveNoDelta ) {
		SV_UserMove( qfalse, cl, &decoded );
	} else if ( c != clc_EOF ) {
		Com_Printf( "WARNING: bad command byte %i for client %i\n",
					c, (int)( cl - svs.clients ) );
	}
}
