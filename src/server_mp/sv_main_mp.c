#include "server.h"
#include "../script/scr_local.h"
#include "../qcommon/pb_engine.h"

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
int bSV_AllowedAllocSkel;

serverStatic_t svs;             /* persistent server info */
server_t sv;                    /* local server */

cvar_t   *sv_gametype;
cvar_t   *sv_mapname;
cvar_t   *sv_hostname;
cvar_t   *sv_maxclients;
cvar_t   *sv_maxRate;
cvar_t   *sv_allowAnonymous;
cvar_t   *sv_serverid;
cvar_t   *sv_pure;
cvar_t   *sv_fps;
cvar_t   *sv_timeout;
cvar_t   *sv_killserver;
cvar_t   *sv_privateClients;
cvar_t   *sv_minPing;
cvar_t   *sv_maxPing;
cvar_t   *sv_floodProtect;
cvar_t   *sv_showCommands;
cvar_t   *sv_rconPassword;
cvar_t   *sv_privatePassword;
cvar_t   *sv_zombietime;
cvar_t   *sv_allowDownload;
cvar_t   *sv_reconnectlimit;
cvar_t   *sv_showloss;
cvar_t   *sv_padPackets;
cvar_t   *sv_onlyVisibleClients;
cvar_t   *sv_kickBanTime;
cvar_t   *sv_punkbuster;
cvar_t   *sv_disableClientConsole;
cvar_t   *sv_packet_info;
cvar_t   *sv_wwwDownload;
cvar_t   *sv_wwwBaseURL;
cvar_t   *sv_wwwDlDisconnected;
cvar_t   *sv_showAverageBPS;
cvar_t   *sv_mapRotation;
cvar_t   *sv_mapRotationCurrent;

int      sv_rconLastTime;       /* time of the last rcon packet */

/* size of the rcon redirect buffer */
#define SV_OUTPUTBUF_LENGTH     ( MAX_MSGLEN - 16 )

/* rcon packets closer together than this are ignored */
#define SV_RCON_THROTTLE_MS     500

void SVC_Status( netadr_t from ) {
	char player[1024];
	char status[MAX_MSGLEN];
	int i;
	client_t    *cl;
	int statusLength;
	int playerLength;
	char infostring[MAX_INFO_STRING];
	char keywords[MAX_INFO_STRING];
	const char  *value;
	const char  *gamedir;
	const char  *paks;
	qboolean modded;
	int count;

	modded = qfalse;

	strcpy( infostring, Cvar_InfoString( CVAR_SERVERINFO | CVAR_SERVERINFO_NOUPDATE ) );

	Info_SetValueForKey( infostring, "challenge", Cmd_Argv( 1 ) );

	if ( Cvar_VariableValue( "fs_restrict" ) != 0.0f ) {
		Com_sprintf( keywords, sizeof( keywords ), "demo %s",
					 Info_ValueForKey( infostring, "sv_keywords" ) );
		Info_SetValueForKey( infostring, "sv_keywords", keywords );
	}

	status[0] = 0;
	statusLength = 0;

	for ( i = 0 ; i < sv_maxclients->integer ; i++ ) {
		cl = &svs.clients[i];
		if ( cl->state < CS_CONNECTED ) {
			continue;
		}
		Com_sprintf( player, sizeof( player ), "%i %i \"%s\"\n",
					 SV_GetClientScore( cl ), cl->ping, cl->name );
		playerLength = (int)strlen( player );
		if ( (unsigned int)( statusLength + playerLength ) >= sizeof( status ) ) {
			break;
		}
		strcpy( status + statusLength, player );
		statusLength += playerLength;
	}

	if ( sv_disableClientConsole->integer ) {
		Info_SetValueForKey( infostring, "con_disabled", va( "%i", sv_disableClientConsole->integer ) );
	}

	value = Cvar_VariableString( "g_password" );
	if ( value && value[0] ) {
		Info_SetValueForKey( infostring, "pswrd", "1" );
	} else {
		Info_SetValueForKey( infostring, "pswrd", "0" );
	}

	// a mod directory, an unpure server or a non-id pak makes the server modded
	gamedir = Cvar_VariableString( "fs_game" );
	if ( !sv_pure->integer || ( gamedir && gamedir[0] ) ) {
		modded = qtrue;
	} else {
		paks = Cvar_VariableString( "sv_referencedPakNames" );
		if ( paks && paks[0] ) {
			Cmd_TokenizeString( paks );
			count = Cmd_Argc();
			for ( i = 0 ; i < count ; i++ ) {
				if ( !FS_idPak( Cmd_Argv( i ), "main" ) ) {
					modded = qtrue;
					break;
				}
			}
		}
	}
	Info_SetValueForKey( infostring, "mod", va( "%i", modded ) );

	NET_OutOfBandPrint( NS_SERVER, from, "statusResponse\n%s\n%s",
						infostring, status );
}

void SVC_GameCompleteStatus( netadr_t from ) {
	char player[1024];
	char status[MAX_MSGLEN];
	int i;
	client_t    *cl;
	int statusLength;
	int playerLength;
	char infostring[MAX_INFO_STRING];
	char keywords[MAX_INFO_STRING];

	strcpy( infostring, Cvar_InfoString( CVAR_SERVERINFO | CVAR_SERVERINFO_NOUPDATE ) );

	Info_SetValueForKey( infostring, "challenge", Cmd_Argv( 1 ) );

	if ( Cvar_VariableValue( "fs_restrict" ) != 0.0f ) {
		Com_sprintf( keywords, sizeof( keywords ), "demo %s",
					 Info_ValueForKey( infostring, "sv_keywords" ) );
		Info_SetValueForKey( infostring, "sv_keywords", keywords );
	}

	status[0] = 0;
	statusLength = 0;

	for ( i = 0 ; i < sv_maxclients->integer ; i++ ) {
		cl = &svs.clients[i];
		if ( cl->state < CS_CONNECTED ) {
			continue;
		}
		Com_sprintf( player, sizeof( player ), "%i %i \"%s\"\n",
					 SV_GetClientScore( cl ), cl->ping, cl->name );
		playerLength = (int)strlen( player );
		if ( (unsigned int)( statusLength + playerLength ) >= sizeof( status ) ) {
			break;
		}
		strcpy( status + statusLength, player );
		statusLength += playerLength;
	}

	NET_OutOfBandPrint( NS_SERVER, from, "gameCompleteStatus\n%s\n%s",
						infostring, status );
}

void SVC_Info( netadr_t from ) {
	int i;
	int count;
	int privateCount;
	int numPaks;
	qboolean modded;
	const char  *gamedir;
	const char  *value;
	char infostring[MAX_INFO_STRING];

	modded = qfalse;

	// the private slots are counted separately
	privateCount = 0;
	for ( i = 0 ; i < sv_privateClients->integer ; i++ ) {
		if ( svs.clients[i].state >= CS_CONNECTED ) {
			privateCount++;
		}
	}
	count = privateCount;
	for ( ; i < sv_maxclients->integer ; i++ ) {
		if ( svs.clients[i].state >= CS_CONNECTED ) {
			count++;
		}
	}

	infostring[0] = 0;

	Info_SetValueForKey( infostring, "challenge", Cmd_Argv( 1 ) );

	Info_SetValueForKey( infostring, "protocol", va( "%i", PROTOCOL_VERSION ) );
	Info_SetValueForKey( infostring, "hostname", sv_hostname->string );
	Info_SetValueForKey( infostring, "mapname", sv_mapname->string );
	if ( count ) {
		Info_SetValueForKey( infostring, "clients", va( "%i", count ) );
	}
	count = sv_maxclients->integer - sv_privateClients->integer + privateCount;
	if ( count > 0 ) {
		Info_SetValueForKey( infostring, "sv_maxclients", va( "%i", count ) );
	}
	Info_SetValueForKey( infostring, "gametype", sv_gametype->string );
	if ( sv_pure->integer ) {
		Info_SetValueForKey( infostring, "pure", va( "%i", sv_pure->integer ) );
	}

	if ( sv_minPing->integer ) {
		Info_SetValueForKey( infostring, "minPing", va( "%i", sv_minPing->integer ) );
	}
	if ( sv_maxPing->integer ) {
		Info_SetValueForKey( infostring, "maxPing", va( "%i", sv_maxPing->integer ) );
	}

	gamedir = Cvar_VariableString( "fs_game" );
	if ( gamedir && gamedir[0] ) {
		Info_SetValueForKey( infostring, "game", gamedir );
	}

	if ( sv_allowAnonymous->integer ) {
		Info_SetValueForKey( infostring, "sv_allowAnonymous", va( "%i", sv_allowAnonymous->integer ) );
	}

	value = Cvar_VariableString( "g_password" );
	if ( value && value[0] ) {
		Info_SetValueForKey( infostring, "pswrd", "1" );
	}

	value = Cvar_VariableString( "scr_friendlyfire" );
	if ( value && atoi( value ) ) {
		Info_SetValueForKey( infostring, "ff", value );
	}

	value = Cvar_VariableString( "scr_killcam" );
	if ( value && atoi( value ) ) {
		Info_SetValueForKey( infostring, "kc", value );
	}

	value = Cvar_VariableString( "g_timeoutsallowed" );
	if ( value && atoi( value ) ) {
		Info_SetValueForKey( infostring, "timeoutsAllowed", value );
	}

	if ( com_dedicated && com_dedicated->integer ) {
		Info_SetValueForKey( infostring, "hw", va( "%i", 2 ) );
	} else {
		Info_SetValueForKey( infostring, "hw", va( "%i", 4 ) );
	}

	Info_SetValueForKey( infostring, "pb", va( "%i", sv_punkbuster->integer ) );

	// a mod directory, an unpure server or a non-id pak makes the server modded
	if ( !sv_pure->integer || ( gamedir && gamedir[0] ) ) {
		modded = qtrue;
	} else {
		value = Cvar_VariableString( "sv_referencedPakNames" );
		if ( value && value[0] ) {
			Cmd_TokenizeString( value );
			numPaks = Cmd_Argc();
			for ( i = 0 ; i < numPaks ; i++ ) {
				if ( !FS_idPak( Cmd_Argv( i ), "main" ) ) {
					modded = qtrue;
					break;
				}
			}
		}
	}
	Info_SetValueForKey( infostring, "mod", va( "%i", modded ) );

	NET_OutOfBandPrint( NS_SERVER, from, "infoResponse\n%s", infostring );
}

void SVC_RemoteCommand( netadr_t from, msg_t *msg ) {
	qboolean valid;
	int i;
	int len;
	int time;
	char remaining[1024];
	char sv_outputbuf[SV_OUTPUTBUF_LENGTH];

	(void)msg;

	time = Com_Milliseconds();
	if ( sv_rconLastTime && time - sv_rconLastTime < SV_RCON_THROTTLE_MS ) {
		return;
	}
	sv_rconLastTime = time;

	if ( !strlen( sv_rconPassword->string )
		 || strcmp( Cmd_Argv( 1 ), sv_rconPassword->string ) ) {
		valid = qfalse;
		Com_Printf( "Bad rcon from %s:\n%s\n", NET_AdrToString( from ),
					Cmd_Argv( 2 ) );
	} else {
		valid = qtrue;
		Com_Printf( "Rcon from %s:\n%s\n", NET_AdrToString( from ),
					Cmd_Argv( 2 ) );
	}

	svs.redirectAddress = from;
	Com_BeginRedirect( sv_outputbuf, SV_OUTPUTBUF_LENGTH, SV_FlushRedirect );

	if ( !strlen( sv_rconPassword->string ) ) {
		Com_Printf( "No rconpassword set on the server.\n" );
	} else if ( !valid ) {
		Com_Printf( "Bad rconpassword.\n" );
	} else {
		len = 0;
		for ( i = 2 ; i < Cmd_Argc() ; i++ ) {
			len = Com_AddToString( Cmd_Argv( i ), remaining, len,
								   sizeof( remaining ), 1 );
			len = Com_AddToString( " ", remaining, len,
								   sizeof( remaining ), 0 );
		}
		if ( len < (int)sizeof( remaining ) ) {
			remaining[len] = 0;
			Cmd_ExecuteString( remaining );
			// PunkBuster runs its commands at once
			if ( !Q_stricmpn( remaining, "pb_sv_", 6 ) ) {
				PbServerForceProcess();
			}
		}
	}

	Com_EndRedirect();
}


void SV_FreeClientScriptId( client_t *client ) {
	Scr_FreeValue( client->scriptId );
	client->scriptId = 0;
}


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

qboolean SV_IsFirstTokenEqual( const char *a, const char *b ) {
	while ( *a && *b && *a != ' ' && *b != ' ' ) {
		if ( *a != *b ) {
			return qfalse;
		}
		a++;
		b++;
	}

	if ( *a && *a != ' ' ) {
		return qfalse;
	}

	return ( !*b || *b == ' ' ) ? qtrue : qfalse;
}

int SV_CanReplaceServerCommand( client_t *client, const char *cmd ) {
	int i;
	int index;

	for ( i = client->reliableSent + 1 ; i <= client->reliableSequence ; i++ ) {
		index = i & ( MAX_RELIABLE_COMMANDS - 1 );
		if ( !client->reliableCommands[index].cmdType ) {
			continue;
		}
		if ( cmd[0] != client->reliableCommands[index].command[0] ) {
			continue;
		}
		if ( cmd[0] >= 'x' && cmd[0] <= 'z' ) {
			continue;
		}
		if ( !strcmp( cmd + 1, client->reliableCommands[index].command + 1 ) ) {
			return i;
		}

		switch ( cmd[0] ) {
		case 'a':
		case 'b':
		case 'o':
		case 'p':
		case 'q':
		case 'r':
		case 't':
			return i;
		case 'd':
		case 'v':
			if ( SV_IsFirstTokenEqual( cmd + 2, client->reliableCommands[index].command + 2 ) ) {
				return i;
			}
			break;
		}
	}

	return -1;
}

void SV_CullIgnorableServerCommands( client_t *client ) {
	int i;
	int keep;
	int from;
	int to;

	keep = client->reliableSent + 1;

	for ( i = keep ; i <= client->reliableSequence ; i++ ) {
		from = i & ( MAX_RELIABLE_COMMANDS - 1 );
		if ( !client->reliableCommands[from].cmdType ) {
			continue;
		}
		to = keep & ( MAX_RELIABLE_COMMANDS - 1 );
		if ( to != from ) {
			client->reliableCommands[to] = client->reliableCommands[from];
		}
		keep++;
	}

	client->reliableSequence = keep - 1;
}

void SV_AddServerCommand( client_t *client, int isReliable, const char *cmd ) {
	int i, j;
	int replace;

	if ( client->bIsTestClient ) {
		return;
	}

	if ( !( client->reliableSequence - client->reliableAcknowledge < 32
			&& client->state == CS_ACTIVE ) ) {
		SV_CullIgnorableServerCommands( client );
		if ( !isReliable ) {
			return;
		}
	}

	replace = SV_CanReplaceServerCommand( client, cmd );
	if ( replace >= 0 ) {
		for ( i = replace + 1 ; i <= client->reliableSequence ; i++, replace++ ) {
			client->reliableCommands[replace & ( MAX_RELIABLE_COMMANDS - 1 )]
				= client->reliableCommands[i & ( MAX_RELIABLE_COMMANDS - 1 )];
		}
	} else {
		client->reliableSequence++;
	}

	if ( client->reliableSequence - client->reliableAcknowledge == 65 ) {
		Com_Printf( "===== pending server commands =====\n" );
		for ( j = client->reliableAcknowledge + 1 ; j <= client->reliableSequence ; j++ ) {
			Com_Printf( "cmd %5d: %8d: %s\n", j,
						client->reliableCommands[j & ( MAX_RELIABLE_COMMANDS - 1 )].cmdTime,
						client->reliableCommands[j & ( MAX_RELIABLE_COMMANDS - 1 )].command );
		}
		Com_Printf( "cmd %5d: %8d: %s\n", j, svs.time, cmd );

		NET_OutOfBandPrint( NS_SERVER, client->netchan.remoteAddress, "disconnect" );
		if ( client->state != CS_ZOMBIE && !client->dropReason ) {
			client->dropReason = "EXE_SERVERCOMMANDOVERFLOW";
		}
		isReliable = 1;
		cmd = "w \"EXE_SERVERCOMMANDOVERFLOW\"";
	}

	replace = client->reliableSequence & ( MAX_RELIABLE_COMMANDS - 1 );
	MSG_WriteReliableCommandToBuffer( cmd, sizeof( client->reliableCommands[replace].command ),
									  client->reliableCommands[replace].command );
	client->reliableCommands[replace].cmdTime = svs.time;
	client->reliableCommands[replace].cmdType = isReliable;
}

void QDECL SV_SendServerCommand( client_t *client, int isReliable, const char *fmt, ... ) {
	va_list argptr;
	client_t    *cl;
	int i;
	char message[MAX_MSGLEN];

	va_start( argptr, fmt );
	vsprintf( message, fmt, argptr );
	va_end( argptr );

	if ( client ) {
		SV_AddServerCommand( client, isReliable, message );
		return;
	}

	if ( com_dedicated->integer && !strncmp( message, "print", 5 ) ) {
		Com_Printf( "broadcast: %s\n", SV_ExpandNewlines( message ) );
	}

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state < CS_PRIMED ) {
			continue;
		}
		SV_AddServerCommand( cl, isReliable, message );
	}
}

static qboolean SV_ResolveMaster( cvar_t *master, netadr_t *adr ) {
	if ( !master->string[0] ) {
		return qfalse;
	}

	if ( !master->modified ) {
		return qtrue;
	}
	master->modified = qfalse;

	Com_Printf( "Resolving %s\n", master->string );
	if ( !NET_StringToAdr( master->string, adr ) ) {
		Com_Printf( "Couldn't resolve address: %s\n", master->string );
		Cvar_Set( master->name, "" );
		master->modified = qfalse;
		return qfalse;
	}

	if ( !strstr( ":", master->string ) ) {
		adr->port = BigShort( PORT_MASTER );
	}

	Com_Printf( "%s resolved to %i.%i.%i.%i:%i\n", master->string,
				adr->ip[0], adr->ip[1], adr->ip[2], adr->ip[3],
				BigShort( adr->port ) );
	return qtrue;
}

#define MASTER_SERVER_NAME  "codmaster.activision.com"

/*
================
SV_MasterAddress

Resolves the master server on first use
================
*/
const netadr_t *SV_MasterAddress( void ) {
	static netadr_t masterAddress;

	if ( masterAddress.type == NA_BOT ) {
		Com_Printf( "Resolving %s\n", MASTER_SERVER_NAME );
		if ( !NET_StringToAdr( MASTER_SERVER_NAME, &masterAddress ) ) {
			Com_Printf( "Couldn't resolve address: " MASTER_SERVER_NAME "\n" );
			return &masterAddress;
		}
		if ( !strstr( ":", MASTER_SERVER_NAME ) ) {
			masterAddress.port = BigShort( PORT_MASTER );
		}
		Com_Printf( MASTER_SERVER_NAME " resolved to %i.%i.%i.%i:%i\n",
					masterAddress.ip[0], masterAddress.ip[1], masterAddress.ip[2], masterAddress.ip[3],
					BigShort( masterAddress.port ) );
	}

	return &masterAddress;
}

#define HEARTBEAT_MSEC          180000
#define STATUS_MSEC             600000

/*
================
SV_MasterHeartbeat

Sends a heartbeat, and now and then the full status, to the master server
================
*/
void SV_MasterHeartbeat( const char *hbname ) {
	const netadr_t  *adr;

	if ( !com_dedicated || com_dedicated->integer != 2 ) {
		return;
	}

	if ( svs.time >= svs.nextHeartbeatTime ) {
		svs.nextHeartbeatTime = svs.time + HEARTBEAT_MSEC;
		adr = SV_MasterAddress();
		if ( adr->type != NA_BAD ) {
			Com_Printf( "Sending heartbeat to " MASTER_SERVER_NAME "\n" );
			NET_OutOfBandPrint( NS_SERVER, *adr, "heartbeat %s\n", hbname );
		}
	}

	if ( svs.time >= svs.nextStatusResponseTime ) {
		svs.nextStatusResponseTime = svs.time + STATUS_MSEC;
		adr = SV_MasterAddress();
		if ( adr->type != NA_BAD ) {
			SVC_Status( *adr );
		}
	}
}

void SV_MasterGameCompleteStatus( void ) {
	const netadr_t  *adr;

	if ( !com_dedicated || com_dedicated->integer != 2 ) {
		return;
	}

	adr = SV_MasterAddress();
	if ( adr->type != NA_BAD ) {
		Com_Printf( "Sending gameCompleteStatus to " MASTER_SERVER_NAME "\n" );
		SVC_GameCompleteStatus( *adr );
	}
}

void SV_MasterShutdown( void ) {
	svs.nextHeartbeatTime = 0x80000000;
	SV_MasterHeartbeat( "flatline" );
}

int SV_GetClientScore( client_t *client ) {
	if ( vm ) {
		return VM_Call( vm, GAME_GET_CLIENT_SCORE, (int)( client - svs.clients ) );
	}
	return 0;
}

/* the largest print packet the client takes */
#define SV_REDIRECT_PACKET_LENGTH   1300

void SV_FlushRedirect( char *outputbuf ) {
	int len;
	char c;

	// send it in packets the client can take
	len = strlen( outputbuf );
	while ( len > SV_REDIRECT_PACKET_LENGTH ) {
		c = outputbuf[SV_REDIRECT_PACKET_LENGTH];
		outputbuf[SV_REDIRECT_PACKET_LENGTH] = 0;
		NET_OutOfBandPrint( NS_SERVER, svs.redirectAddress, "print\n%s", outputbuf );
		outputbuf += SV_REDIRECT_PACKET_LENGTH;
		*outputbuf = c;
		len -= SV_REDIRECT_PACKET_LENGTH;
	}
	NET_OutOfBandPrint( NS_SERVER, svs.redirectAddress, "print\n%s", outputbuf );
}

void SV_ConnectionlessPacket( netadr_t from, msg_t *msg ) {
	char    *s;
	char    *c;
	int i;
	client_t    *cl;
	int clientNum = -1;

	MSG_BeginReading( msg );
	MSG_ReadLong( msg );

	/* count it in the out-of-band profile */
	SV_Netchan_AddOOBProfilePacket( msg->cursize );

	// PunkBuster packets: the client's go to the local client's PunkBuster
	if ( !Q_stricmpn( (char *)&msg->data[4], "pb_", 3 ) ) {
		for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
			if ( cl->state == CS_FREE ) {
				continue;
			}
			if ( NET_CompareBaseAdr( from, cl->netchan.remoteAddress )
				 && cl->netchan.remoteAddress.port == from.port ) {
				clientNum = i;
				break;
			}
		}
		if ( msg->data[7] == 'C' || msg->data[7] == '1' || msg->data[7] == 'J' ) {
			if ( !com_dedicated || !com_dedicated->integer ) {
				PbClAddEvent( PB_EV_PACKET, msg->cursize - 4, (char *)&msg->data[4] );
			}
		} else {
			PbSvAddEvent( PB_EV_PACKET, clientNum, msg->cursize - 4, (char *)&msg->data[4] );
		}
		return;
	}

	if ( !Q_strncmp( "connect", (const char *)msg->data + 4, 7 ) ) {
		Huff_Decompress( msg, 12 );
	}

	s = MSG_ReadStringLine( msg );
	Cmd_TokenizeString( s );
	c = Cmd_Argv( 0 );

	if ( sv_packet_info->integer ) {
		Com_Printf( "SV packet %s : %s\n", NET_AdrToString( from ), c );
	}

	if ( !Q_stricmp( c, "getstatus" ) ) {
		SVC_Status( from );
	} else if ( !Q_stricmp( c, "getinfo" ) ) {
		SVC_Info( from );
	} else if ( !Q_stricmp( c, "getchallenge" ) ) {
		SV_GetChallenge( from );
	} else if ( !Q_stricmp( c, "connect" ) ) {
		PbPassConnectString( NET_IsLocalAddress( from ) ? "localhost" : NET_AdrToString( from ),
							 (char *)msg->data );
		SV_DirectConnect( from );
	} else if ( !Q_stricmp( c, "ipAuthorize" ) ) {
		SV_AuthorizeIpPacket( from );
	} else if ( !Q_stricmp( c, "rcon" ) ) {
		SVC_RemoteCommand( from, msg );
	} else if ( Q_stricmp( c, "disconnect" ) ) {
		Com_DPrintf( "bad connectionless packet from %s:\n%s\n",
					 NET_AdrToString( from ), s );
	}
}

/*
=================
Pb_Q_maxclients, Pb_Q_client, Pb_Q_stats

PunkBuster's questions about the clients
=================
*/
int Pb_Q_maxclients( void ) {
	return sv_maxclients->integer;
}

int Pb_Q_client( int clientIndex, pbClientInfo_t *info ) {
	memset( info, 0, sizeof( *info ) );
	if ( clientIndex < 0 || clientIndex >= sv_maxclients->integer || !svs.clients
		 || svs.clients[clientIndex].state < CS_ACTIVE ) {
		return 0;
	}
	strcpy( info->name, svs.clients[clientIndex].name );
	strcpy( info->guid, svs.clients[clientIndex].PBguid );
	strcpy( info->ip, NET_AdrToString( svs.clients[clientIndex].netchan.remoteAddress ) );
	return 1;
}

int Pb_Q_stats( int clientIndex, char *buf ) {
	client_t    *cl;

	*buf = 0;
	if ( clientIndex < 0 || clientIndex >= sv_maxclients->integer || !svs.clients ) {
		return 0;
	}
	cl = &svs.clients[clientIndex];
	if ( cl->state < CS_ACTIVE ) {
		return 0;
	}
	sprintf( buf, "ping=%d score=%d", cl->ping, SV_GetClientScore( cl ) );
	return 1;
}

/*
=================
SV_SendPbPacket

PunkBuster's packets to one client, or to every client when clientIndex is -1
=================
*/
void SV_SendPbPacket( int datalen, char *data, int clientIndex ) {
	int i;

	if ( svs.initialized != qtrue ) {
		return;
	}
	for ( i = 0 ; i < sv_maxclients->integer ; i++ ) {
		if ( ( clientIndex < 0 || clientIndex == i ) && svs.clients[i].state >= CS_CONNECTED ) {
			NET_OutOfBandPbPacket( NS_SERVER, svs.clients[i].netchan.remoteAddress, data, datalen );
		}
	}
}

void SV_PacketEvent( netadr_t from, msg_t *msg ) {
	int i;
	int qport;
	client_t    *cl;

	if ( msg->cursize >= 4 && *(int *)msg->data == -1 ) {
		SV_ConnectionlessPacket( from, msg );
		return;
	}

	if ( !++com_skelTimeStamp ) {
		com_skelTimeStamp = 1;
	}
	bSV_AllowedAllocSkel = 1;

	msg->readcount = 0;
	msg->bit = 0;
	if ( msg->cursize >= 4 ) {
		msg->readcount = 4;
	}
	qport = MSG_ReadShort( msg ) & 0xffff;

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state == CS_FREE ) {
			continue;
		}
		if ( !NET_CompareBaseAdr( from, cl->netchan.remoteAddress ) ) {
			continue;
		}
		if ( cl->netchan.qport != qport ) {
			continue;
		}

		if ( cl->netchan.remoteAddress.port != from.port ) {
			Com_Printf( "SV_ReadPackets: fixing up a translated port\n" );
			cl->netchan.remoteAddress.port = from.port;
		}

		if ( Netchan_Process( &cl->netchan, msg ) ) {
			cl->serverId = MSG_ReadByte( msg );
			cl->messageAcknowledge = MSG_ReadLong( msg );
			if ( cl->messageAcknowledge >= 0 ) {
				cl->reliableAcknowledge = MSG_ReadLong( msg );

				if ( cl->reliableSequence - cl->reliableAcknowledge
					 >= MAX_RELIABLE_COMMANDS ) {
					cl->reliableAcknowledge = cl->reliableSequence;
				} else {
					SV_Netchan_Decode( cl, msg->data + msg->readcount,
									   msg->cursize - msg->readcount );
					if ( cl->state != CS_ZOMBIE ) {
						cl->lastPacketTime = svs.time;
						SV_ExecuteClientMessage( cl, msg );
					}
				}
			}
		}

		goto done;
	}

	NET_OutOfBandPrint( NS_SERVER, from, "disconnect" );

done:
	bSV_AllowedAllocSkel = 0;
	if ( s_hunkData ) {
		hunk_low.temp = hunk_low.permanent;
	}
}

void SV_CalcPings( void ) {
	int i, j;
	int delta;
	int total, count;
	client_t    *cl;

	for ( i = 0 ; i < sv_maxclients->integer ; i++ ) {
		cl = &svs.clients[i];

		if ( cl->state != CS_ACTIVE ) {
			cl->ping = 999;
			continue;
		}
		if ( !cl->gentity ) {
			cl->ping = 999;
			continue;
		}

		total = 0;
		count = 0;
		for ( j = 0 ; j < PACKET_BACKUP ; j++ ) {
			if ( (int)cl->frames[j].messageAcked <= 0 ) {
				continue;
			}
			delta = cl->frames[j].messageAcked - cl->frames[j].messageSent;
			count++;
			total += delta;
		}

		if ( !count ) {
			cl->ping = 999;
		} else {
			cl->ping = total / count;
			if ( cl->ping > 999 ) {
				cl->ping = 999;
			}
		}
	}
}

void SV_CheckTimeouts( void ) {
	int i;
	int droppoint;
	int zombiepoint;
	client_t    *cl;

	droppoint = svs.time - 1000 * sv_timeout->integer;
	zombiepoint = svs.time - 1000 * sv_zombietime->integer;

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->lastPacketTime > svs.time ) {
			cl->lastPacketTime = svs.time;
		}

		if ( cl->bIsTestClient ) {
			continue;
		}

		if ( cl->state == CS_ZOMBIE && cl->lastPacketTime < zombiepoint ) {
			Com_DPrintf( "Going from CS_ZOMBIE to CS_FREE for %s\n", cl->name );
			cl->state = CS_FREE;
			continue;
		}
		if ( cl->state >= CS_CONNECTED && cl->lastPacketTime < droppoint ) {
			if ( ++cl->timeoutCount > 5 ) {
				SV_DropClient( cl, "EXE_TIMEDOUT" );
				cl->state = CS_FREE;
			}
		} else {
			cl->timeoutCount = 0;
		}
	}
}

qboolean SV_CheckPaused( void ) {
	int i;
	int count;
	client_t    *cl;

	if ( !cl_paused->integer ) {
		return qfalse;
	}

	count = 0;
	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state >= CS_CONNECTED ) {
			count++;
		}
	}

	if ( count > 1 ) {
		sv_paused->integer = 0;
		return qfalse;
	}

	sv_paused->integer = 1;
	return qtrue;
}

void SV_RunFrame( void ) {
	VM_Call( vm, GAME_UPDATE_CVARS );

	if ( !++com_skelTimeStamp ) {
		com_skelTimeStamp = 1;
	}
	bSV_AllowedAllocSkel = 1;

	VM_Call( vm, GAME_RUN_FRAME, svs.gameTime );

	bSV_AllowedAllocSkel = 0;
	if ( s_hunkData ) {
		hunk_low.temp = hunk_low.permanent;
	}
}


void SV_BotUserMove( client_t *client ) {
	usercmd_t cmd;

	if ( !client->gentity ) {
		return;
	}

	memset( &cmd, 0, sizeof( cmd ) );

	cmd.weapon = (byte)SV_GameClientNum( (int)( client - svs.clients ) )->weapon;

	if ( !SV_GetClientArchiveTime( (int)( client - svs.clients ) ) ) {
		if ( rand() * ( 1.0f / 32768.0f ) < 0.5f ) {
			cmd.buttons |= 1;
		}
		if ( rand() * ( 1.0f / 32768.0f ) < 0.5f ) {
			cmd.buttons |= 0x40;
		}
		if ( rand() * ( 1.0f / 32768.0f ) < 0.33f ) {
			cmd.forwardmove = 127;
		} else if ( rand() * ( 1.0f / 32768.0f ) < 0.5f ) {
			cmd.forwardmove = -127;
		}
	}

	client->deltaMessage = client->netchan.outgoingSequence - 1;
	SV_ClientThink( client, &cmd );
}

void SV_UpdateBots( void ) {
	int i;
	client_t    *cl;

	if ( !++com_skelTimeStamp ) {
		com_skelTimeStamp = 1;
	}
	bSV_AllowedAllocSkel = 1;

	for ( i = 0, cl = svs.clients ; i < sv_maxclients->integer ; i++, cl++ ) {
		if ( cl->state == CS_FREE ) {
			continue;
		}
		if ( cl->netchan.remoteAddress.type == NA_BOT ) {
			SV_BotUserMove( cl );
		}
	}

	bSV_AllowedAllocSkel = 0;
	if ( s_hunkData ) {
		hunk_low.temp = hunk_low.permanent;
	}
}

void SV_Frame( int msec ) {
	char mapname[MAX_QPATH];
	int frameMsec;
	int gameFrameMsec;
	int startTime;
	qboolean more;

	if ( sv_killserver->integer ) {
		Com_Shutdown( "EXE_SERVERKILLED" );
		Cvar_Set( "sv_killserver", "0" );
		return;
	}

	if ( !com_sv_running->integer ) {
		return;
	}
	if ( SV_CheckPaused() ) {
		return;
	}

	if ( sv_fps->integer < 1 ) {
		Cvar_Set( "sv_fps", "10" );
	}
	frameMsec = 1000 / sv_fps->integer;

	sv.timeResidual += msec;
	if ( sv.timeResidual < frameMsec ) {
		return;
	}

	if ( svs.time > SV_TIME_WRAP_LIMIT || svs.gameTime > SV_TIME_WRAP_LIMIT ) {
		Q_strncpyz( mapname, sv_mapname->string, MAX_QPATH );
		Com_Shutdown( "EXE_SERVERRESTARTTIMEWRAP" );
		Cbuf_AddText( va( "map %s\n", mapname ) );
		return;
	}
	if ( svs.nextSnapshotEntities >= SV_SNAPSHOT_COUNTER_LIMIT - svs.numSnapshotEntities ) {
		Q_strncpyz( mapname, sv_mapname->string, MAX_QPATH );
		Com_Shutdown( "EXE_SERVERRESTARTMISC\x15numSnapshotEntities" );
		Cbuf_AddText( va( "map %s\n", mapname ) );
		return;
	}
	if ( svs.nextCachedSnapshotEntities >= SV_CACHED_SNAP_ENTITIES_LIMIT ) {
		Q_strncpyz( mapname, sv_mapname->string, MAX_QPATH );
		Com_Shutdown( "EXE_SERVERRESTARTMISC\x15nextCachedSnapshotEntities" );
		Cbuf_AddText( va( "map %s\n", mapname ) );
		return;
	}
	if ( svs.nextCachedSnapshotClients >= SV_CACHED_SNAP_CLIENTS_LIMIT ) {
		Q_strncpyz( mapname, sv_mapname->string, MAX_QPATH );
		Com_Shutdown( "EXE_SERVERRESTARTMISC\x15nextCachedSnapshotClients" );
		Cbuf_AddText( va( "map %s\n", mapname ) );
		return;
	}
	if ( svs.nextArchivedSnapshotFrames >= SV_ARCHIVED_SNAP_FRAMES_LIMIT ) {
		Q_strncpyz( mapname, sv_mapname->string, MAX_QPATH );
		Com_Shutdown( "EXE_SERVERRESTARTMISC\x15nextArchivedSnapshotFrames" );
		Cbuf_AddText( va( "map %s\n", mapname ) );
		return;
	}
	if ( svs.nextArchivedSnapshotBuffer >= SV_ARCHIVED_SNAP_BUFFER_LIMIT ) {
		Q_strncpyz( mapname, sv_mapname->string, MAX_QPATH );
		Com_Shutdown( "EXE_SERVERRESTARTMISC\x15nextArchivedSnapshotBuffer" );
		Cbuf_AddText( va( "map %s\n", mapname ) );
		return;
	}
	if ( svs.nextCachedSnapshotFrames >= SV_CACHED_SNAP_FRAMES_LIMIT ) {
		Q_strncpyz( mapname, sv_mapname->string, MAX_QPATH );
		Com_Shutdown( "EXE_SERVERRESTARTMISC\x15nextCachedSnapshotFrames" );
		Cbuf_AddText( va( "map %s\n", mapname ) );
		return;
	}
	if ( svs.nextSnapshotClients >= SV_SNAPSHOT_COUNTER_LIMIT - svs.numSnapshotClients ) {
		Q_strncpyz( mapname, sv_mapname->string, MAX_QPATH );
		Com_Shutdown( "EXE_SERVERRESTARTMISC\x15numSnapshotClients" );
		Cbuf_AddText( va( "map %s\n", mapname ) );
		return;
	}

	XAnimSetUser( 1 );

	if ( cvar_modifiedFlags & ( CVAR_SERVERINFO | CVAR_SERVERINFO_NOUPDATE ) ) {
		SV_SetConfigstring( CS_SERVERINFO, Cvar_InfoString( CVAR_SERVERINFO | CVAR_SERVERINFO_NOUPDATE ) );
		cvar_modifiedFlags &= ~( CVAR_SERVERINFO | CVAR_SERVERINFO_NOUPDATE );
	}
	if ( cvar_modifiedFlags & CVAR_SYSTEMINFO ) {
		SV_SetConfigstring( CS_SYSTEMINFO, Cvar_InfoString_Big( CVAR_SYSTEMINFO ) );
		cvar_modifiedFlags &= ~CVAR_SYSTEMINFO;
	}
	if ( cvar_modifiedFlags & CVAR_WOLFINFO ) {
		SV_SetConfig( CS_SCRIPT_KV_BASE, CS_SCRIPT_KV_COUNT, CVAR_WOLFINFO );
		cvar_modifiedFlags &= ~CVAR_WOLFINFO;
	}

	SV_UpdateBots();

	startTime = com_speeds->integer ? Sys_Milliseconds() : 0;

	SV_CalcPings();

	gameFrameMsec = Com_ModifyMsec( frameMsec );

	do {
		sv.timeResidual -= frameMsec;
		svs.time += frameMsec;
		svs.gameTime += gameFrameMsec;

		CL_FlushDebugData( 1 );
		SV_RunFrame();
		Scr_SetLoading( qfalse );

		/* archive between frames only while another frame is due; the last
		   frame is archived after the loop */
		more = qfalse;
		if ( frameMsec > 0 && sv.timeResidual >= frameMsec ) {
			SV_ArchiveSnapshot();
			more = qtrue;
		}
	} while ( more );

	if ( com_speeds->integer ) {
		time_frontend = Sys_Milliseconds() - startTime;
	}

	SV_CheckTimeouts();
	SV_SendClientMessages();

	// a paused server archives no snapshots
	if ( com_timescale->value > 0 ) {
		SV_ArchiveSnapshot();
	}

	SV_MasterHeartbeat( "COD-1" );
}
