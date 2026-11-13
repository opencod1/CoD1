#include "../qcommon/qcommon.h"
#include "cl_local.h"
#include "cl_vm.h"
#include "../qcommon/pb_engine.h"
#include "../universal/com_sndalias.h"
vm_t    *cgvm;
cvar_t *cl_debugMove;
cvar_t *cl_nodelta;

char autoupdateFilename[64];

/* cvars registered in CL_Init */
cvar_t *cl_conXOffset;
cvar_t *cl_maxpackets;
cvar_t *cl_motdString;
cvar_t *cl_packetdup;
cvar_t *cl_serverStatusResendTime;
cvar_t *cl_serverloadgametype;
cvar_t *cl_serverloadmap;
cvar_t *cl_serverloadwaiting;
cvar_t *cl_updateversion;
cvar_t *cl_waitForFire;
cvar_t *m_pitch;
cvar_t *cl_language;
cvar_t *cl_languagetranslate;
cvar_t *cl_languagewarnings;
cvar_t *cl_languagewarningsaserrors;
cvar_t *cl_languagesavailable;
cvar_t *cl_shownet;
cvar_t *fx_count;
cvar_t *fx_cull;
cvar_t *fx_debug;
cvar_t *fx_debugBolt;
cvar_t *fx_draw;
cvar_t *fx_enable;
cvar_t *fx_freeze;
cvar_t *cl_inGameVideo;
cvar_t *rcon_client_password;
cvar_t *cl_activeAction;
cvar_t *cl_allowDownload;
cvar_t *cl_avidemo;
cvar_t *cl_forceavidemo;
cvar_t *cl_freelook;
cvar_t *cl_freezeDemo;
cvar_t *cl_ingame;
cvar_t *cl_wwwDownload;
cvar_t *cl_executeString;           /* run once in CL_Frame, then cleared */
cvar_t *cl_mouseAccel;
cvar_t *cl_noprint;
cvar_t *cl_sensitivity;
cvar_t *cl_showSend;
cvar_t *cl_showServerCommands;
cvar_t *cl_trn;
cvar_t *cl_showTimeDelta;
cvar_t *cl_showMouseRate;
cvar_t *cl_shownuments;
cvar_t *cl_timeNudge;
cvar_t *cl_timeout;
cvar_t *cl_updateavailable;
cvar_t *cl_updatefiles;
cvar_t *cl_updateoldversion;
cvar_t *cl_visibleClients;
cvar_t *m_filter;
cvar_t *m_forward;
cvar_t *m_side;
cvar_t *m_yaw;
cvar_t *rconAddress;
cvar_t *cl_timedemo;

clientConnection_t clc;
clientStatic_t cls;

/* functions exported by the renderer */
refexport_t re;

clientActive_t cl;

/* client state */
char demoName[MAX_QPATH];
int autoupdateChecked;
int autoupdateStarted;
int serverStatusCount;
unsigned char cl_serverIPAddress[128];


extern void CL_InitRef( void );

void CL_ServerStatusResponse( netadr_t from, void *msg );
void CL_NextDemo( void );
void CL_CheckForResend( void );
void CL_UpdateInfoPacket( netadr_t from );
void CL_ServerInfoPacket( netadr_t from, msg_t *msg, int time );

#define MAX_VIDEO_HANDLES   16
#define RETRANSMIT_TIMEOUT  3000

#define PROTOCOL_VERSION    6

/* demo files carry their own version in the extension */
#define DEMO_PROTOCOL_VERSION   2

ping_t cl_pinglist[MAX_PINGREQUESTS];


#define MAX_SERVERSPERPACKET    256

#define AS_LOCAL            0
#define AS_GLOBAL           1
#define AS_FAVORITES        2

#define NUM_SERVER_PORTS    4

#define MAX_AUTOUPDATE_SERVERS  5

#define MAX_SERVERSTATUSREQUESTS    16

typedef struct serverStatus_s {
	char string[BIG_INFO_STRING];
	netadr_t address;
	int time;
	int startTime;
	qboolean pending;
	qboolean print;
	qboolean retrieved;
} serverStatus_t;

serverStatus_t cl_serverStatusList[MAX_SERVERSTATUSREQUESTS];


void CL_CDDialog() {
	cls.cddialog = 1;
}

void CL_AddReliableCommand( const char *cmd ) {
	int index;

	if ( clc.reliableSequence - clc.reliableAcknowledge > MAX_RELIABLE_COMMANDS ) {
		Com_Error( ERR_DROP, "EXE_ERR_CLIENT_CMD_OVERFLOW" );
	}
	clc.reliableSequence++;
	index = clc.reliableSequence & ( MAX_RELIABLE_COMMANDS - 1 );
	MSG_WriteReliableCommandToBuffer( cmd, MAX_STRING_CHARS,
									  &clc.reliableCommands[ MAX_STRING_CHARS * index ] );
}

void CL_ChangeReliableCommand( void ) {
	int index, l;

	rand();
	index = clc.reliableSequence & ( MAX_RELIABLE_COMMANDS - 1 );
	l = strlen( &clc.reliableCommands[ MAX_STRING_CHARS * index ] );
	if ( l >= MAX_STRING_CHARS - 1 ) {
		l = MAX_STRING_CHARS - 2;
	}
	clc.reliableCommands[ MAX_STRING_CHARS * index + l ] = '\n';
	clc.reliableCommands[MAX_STRING_CHARS * index + l + 1] = '\0';
}

void CL_MakeMonkeyDoLaundry( void ) {
	if ( Sys_MonkeyShouldBeSpanked() && ( cls.framecount & 0xFF ) == 0 ) {
		if ( rand() * ( 1.0f / 32768.0f ) < 0.1 ) {
			CL_ChangeReliableCommand();
		}
	}
}

void CL_WriteDemoMessage( msg_t *msg, int headerBytes ) {
	int len, swlen;

	len = clc.serverMessageSequence;
	swlen = LittleLong( len );
	FS_Write( &swlen, 4, clc.demofile );

	len = msg->cursize - headerBytes;
	swlen = LittleLong( len );
	FS_Write( &swlen, 4, clc.demofile );

	FS_Write( msg->data + headerBytes, len, clc.demofile );
}

void CL_StopRecord_f( void ) {
	int len;

	if ( !clc.demorecording ) {
		Com_Printf( "Not recording a demo.\n" );
		return;
	}
	len = -1;
	FS_Write( &len, 4, clc.demofile );
	FS_Write( &len, 4, clc.demofile );
	FS_FCloseFile( clc.demofile );
	clc.demofile = 0;
	clc.demorecording = 0;
	Com_Printf( "Stopped demo.\n" );
}

void CL_DemoFilename( int number, char *fileName ) {
	int a, b, c, d;
	if ( number < 0 || number > 9999 ) {
		Com_sprintf( fileName, 256, "demo9999.tga" );
		return;
	}

	a = number / 1000;
	number -= a * 1000;
	b = number / 100;
	number -= b * 100;
	c = number / 10;
	d = number - c * 10;
	Com_sprintf( fileName, 256, "demo%i%i%i%i", a, b, c, d );
}

void CL_Record_f( void ) {
	char name[MAX_OSPATH];
	byte bufData[MAX_MSGLEN];
	byte packet[MAX_MSGLEN];
	msg_t buf;
	int i;
	int len;
	entityState_t *ent;
	entityState_t nullstate;
	char *s;

	if ( Cmd_Argc() > 2 ) {
		Com_Printf( "record <demoname>\n" );
		return;
	}

	if ( clc.demorecording ) {
		Com_Printf( "Already recording.\n" );
		return;
	}

	if ( cls.state != CA_ACTIVE ) {
		Com_Printf( "You must be in a level to record.\n" );
		return;
	}

	if ( Cmd_Argc() == 2 ) {
		Q_strncpyz( demoName, Cmd_Argv( 1 ), 64 );
		Com_sprintf( name, sizeof( name ), "demos/%s.dm_%d", demoName,
					 DEMO_PROTOCOL_VERSION );
	} else {
		int number;

		for ( number = 0; number <= 9999; number++ ) {
			CL_DemoFilename( number, demoName );
			Com_sprintf( name, sizeof( name ), "demos/%s.dm_%d", demoName,
						 DEMO_PROTOCOL_VERSION );

			if ( !FS_FileExists( name ) ) {
				break;
			}
		}
	}

	Com_Printf( "recording to %s.\n", name );
	clc.demofile = FS_FOpenFileWrite( name );
	if ( !clc.demofile ) {
		Com_Printf( "ERROR: couldn't open.\n" );
		return;
	}
	clc.demorecording = qtrue;
	Q_strncpyz( clc.demoName, demoName, sizeof( clc.demoName ) );

	clc.demowaiting = qtrue;

	MSG_Init( &buf, bufData, sizeof( bufData ) );

	MSG_WriteLong( &buf, clc.reliableSequence );

	MSG_WriteByte( &buf, svc_gamestate );
	MSG_WriteLong( &buf, clc.serverCommandSequence );

	for ( i = 0; i < MAX_CONFIGSTRINGS; i++ ) {
		if ( !cl.gameState.stringOffsets[i] ) {
			continue;
		}
		s = cl.gameState.stringData + cl.gameState.stringOffsets[i];
		MSG_WriteByte( &buf, svc_configstring );
		MSG_WriteShort( &buf, i );
		MSG_WriteBigString( &buf, s );
	}

	memset( &nullstate, 0, sizeof( nullstate ) );
	for ( i = 0; i < MAX_GENTITIES; i++ ) {
		ent = &cl.entityBaselines[i];
		if ( !ent->number ) {
			continue;
		}
		MSG_WriteByte( &buf, svc_baseline );
		MSG_WriteDeltaEntity( &buf, &nullstate, ent, qtrue );
	}

	MSG_WriteByte( &buf, svc_EOF );

	MSG_WriteLong( &buf, clc.clientNum );
	MSG_WriteLong( &buf, clc.checksumFeed );

	MSG_WriteByte( &buf, svc_EOF );

	*(int *)packet = *(int *)buf.data;
	i = MSG_WriteBitsCompress( buf.data + 4, buf.cursize - 4, packet + 4 ) + 4;

	len = LittleLong( clc.serverMessageSequence );
	FS_Write( &len, 4, clc.demofile );

	len = LittleLong( i );
	FS_Write( &len, 4, clc.demofile );

	FS_Write( packet, i, clc.demofile );
}

void CL_DemoCompleted( void ) {
	if ( cl_timedemo && cl_timedemo->integer ) {
		int time;

		time = Sys_Milliseconds() - clc.timeDemoStart;
		if ( time > 0 ) {
			Com_Printf( "%i frames, %3.1f seconds: %3.1f fps\n",
						clc.timeDemoFrames,
						time * 0.001,
						clc.timeDemoFrames * 1000.0 / time );
		}
	}

	if ( clc.timeDemoLog ) {
		FS_FCloseFile( clc.timeDemoLog );
		clc.timeDemoLog = 0;
	}

	CL_Disconnect( qtrue );
	CL_NextDemo();
}

void CL_ReadDemoMessage( void ) {
	msg_t msg;
	byte  msgData[MAX_MSGLEN];
	int   sequence;

	if ( !clc.demofile ) {
		CL_DemoCompleted();
		return;
	}

	if ( FS_Read( &sequence, 4, clc.demofile ) != 4 ) {
		CL_DemoCompleted();
		return;
	}
	clc.serverMessageSequence = LittleLong( sequence );

	MSG_Init( &msg, msgData, sizeof( msgData ) );

	if ( FS_Read( &msg.cursize, 4, clc.demofile ) != 4 || msg.cursize == -1 ) {
		CL_DemoCompleted();
		return;
	}
	if ( msg.cursize > msg.maxsize ) {
		Com_Error( ERR_DROP, "\x15" "CL_ReadDemoMessage: demoMsglen > MAX_MSGLEN" );
	}

	if ( FS_Read( msg.data, msg.cursize, clc.demofile ) != msg.cursize ) {
		Com_Printf( "Demo file was truncated.\n" );
		CL_DemoCompleted();
		return;
	}

	clc.lastPacketTime = cls.realRealtime;
	msg.readcount = 0;
	clc.reliableAcknowledge = MSG_ReadLong( &msg );
	if ( clc.reliableAcknowledge < clc.reliableSequence - 64 ) {
		clc.reliableAcknowledge = clc.reliableSequence;
	} else {
		CL_ParseServerMessage( &msg );
	}
}

void CL_PlayDemo_f( void ) {
	char name[MAX_OSPATH], extension[32];
	char *arg;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "playdemo <demoname>\n" );
		return;
	}

	if ( com_sv_running->integer ) {
		Com_Printf( "listen server cannot play a demo.\n" );
		return;
	}

	CL_Disconnect( qtrue );

	arg = Cmd_Argv( 1 );
	Com_sprintf( extension, sizeof( extension ), ".dm_%d", DEMO_PROTOCOL_VERSION );
	if ( !Q_stricmp( arg + strlen( arg ) - strlen( extension ), extension ) ) {
		Com_sprintf( name, sizeof( name ), "demos/%s", arg );
	} else {
		Com_sprintf( name, sizeof( name ), "demos/%s.dm_%d", arg, DEMO_PROTOCOL_VERSION );
	}

	FS_FOpenFileRead( name, &clc.demofile, qtrue );
	if ( !clc.demofile ) {
		Com_Error( ERR_DROP, va( "EXE_ERR_NOT_FOUND" "\x15" "%s", name ) );
	}
	Q_strncpyz( clc.demoName, Cmd_Argv( 1 ), sizeof( clc.demoName ) );

	Con_Close();

	clc.demoplaying = qtrue;
	cls.state = CA_CONNECTED;
	Q_strncpyz( cls.servername, Cmd_Argv( 1 ), sizeof( cls.servername ) );

	while ( cls.state >= CA_CONNECTED && cls.state < CA_PRIMED ) {
		CL_ReadDemoMessage();
	}
	clc.firstDemoFrameSkipped = qfalse;
}

void CL_StartDemoLoop( void ) {
	Cbuf_AddText( "d1\n" );
	cls.keyCatchers = 0;
}

void CL_NextDemo( void ) {
	char v[MAX_STRING_CHARS];

	Q_strncpyz( v, Cvar_VariableString( "nextdemo" ), sizeof( v ) );
	v[MAX_STRING_CHARS - 1] = 0;
	Com_DPrintf( "CL_NextDemo: %s\n", v );
	if ( !v[0] ) {
		return;
	}

	Cvar_Set( "nextdemo", "" );
	Cbuf_AddText( v );
	Cbuf_AddText( "\n" );
	Cbuf_Execute();
}

void CL_ShutdownAll() {
	CL_ShutdownCGame();
	CL_ShutdownUI();
	if ( re.Shutdown )
		re.Shutdown( 0 );
	cls.uiStarted = 0;
	cls.rendererStarted = 0;
}

void CL_MapLoading( void ) {
	if ( !com_cl_running->integer ) {
		return;
	}

	Con_Close();
	cls.keyCatchers = 0;

	if ( cls.state >= CA_CONNECTED && !Q_stricmp( cls.servername, "localhost" ) ) {
		cls.state = CA_CONNECTED;
		memset( cls.updateInfoString, 0, MAX_INFO_STRING );
		memset( clc.serverMessage, 0, 256 );
		memset( &cl.gameState, 0, sizeof( cl.gameState ) );
		clc.lastPacketSentTime = -9999;
		SCR_UpdateScreen();
	} else {
		Cvar_Set( "nextmap", "" );
		CL_Disconnect( qtrue );
		Q_strncpyz( cls.servername, "localhost", sizeof( cls.servername ) );
		cls.state = CA_CHALLENGING;
		cls.keyCatchers = 0;
		SCR_UpdateScreen();
		clc.connectTime = -RETRANSMIT_TIMEOUT;
		NET_StringToAdr( cls.servername, (netadr_t *)clc.serverAddress );

		CL_CheckForResend();
	}

	MSS_FadeAllSounds( 0.0f, 0 );
}

void CL_ClearState( void ) {
	memset( &cl, 0, sizeof( cl ) );
}

/*
=====================
CL_ClearStaticDownload

Clears the download state kept in cls; reset cls.wwwDlDisconnected first
=====================
*/
void CL_ClearStaticDownload( void ) {
	cls.downloadRestart = qfalse;
	cls.downloadTempName[0] = 0;
	cls.downloadName[0] = 0;
	cls.originalDownloadName[0] = 0;
}

void CL_Disconnect( qboolean showMainMenu ) {
	if ( com_cl_running ) {
		if ( com_cl_running->integer ) {
			Cvar_Set( "r_uiFullScreen", "1" );
			if ( clc.demorecording )
				CL_StopRecord_f();
			if ( !cls.wwwDlDisconnected ) {
				/* stop the download, unless a www download goes on without the server */
				if ( clc.download ) {
					FS_FCloseFile( clc.download );
					clc.download = 0;
				}
				cls.downloadName[0] = 0;
				cls.downloadTempName[0] = 0;
				Cvar_Set( "cl_downloadName", "" );
			}
			autoupdateStarted = 0;
			autoupdateFilename[0] = 0;
			if ( clc.demofile ) {
				FS_FCloseFile( clc.demofile );
				clc.demofile = 0;
			}
			if ( uivm ) {
				if ( showMainMenu )
					VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_NONE );
			}
			SCR_StopCinematic();
			if ( cls.state >= CA_CONNECTED && clc.reliableSequence - clc.reliableAcknowledge <= MAX_RELIABLE_COMMANDS ) {
				CL_AddReliableCommand( "disconnect" );
				CL_WritePacket();
				CL_WritePacket();
				CL_WritePacket();
			}
			CL_ClearState();

			memset( &clc, 0, sizeof( clc ) );

			if ( !cls.wwwDlDisconnected )
				CL_ClearStaticDownload();

			cls.state = CA_DISCONNECTED;

			/* the next server says again whether its clients get a console */
			Cvar_Set( "sv_disableClientConsole", "0" );

			cl_connectedToPureServer = 0;
			fs_checksumFeed = 0;
		}
	}
}

#define UPDATE_SERVER_NAME  "codmotd.activision.com"
#define PORT_UPDATE         20520
#define AUTHORIZE_SERVER_NAME   "codauthorize.activision.com"

void CL_RequestAuthorization( void ) {
	char nums[64];
	int i, j, l;
	cvar_t *fs;

	if ( CL_CDKeyValidate( cl_cdkey, cl_cdkeychecksum ) == qfalse ) {
		Com_Error( ERR_DROP, "EXE_ERR_INVALID_CD_KEY" );
		return;
	}

	if ( !cls.authorizeServer.port ) {
		Com_Printf( "Resolving %s\n", AUTHORIZE_SERVER_NAME );
		if ( !NET_StringToAdr( AUTHORIZE_SERVER_NAME, &cls.authorizeServer ) ) {
			Com_Printf( "Couldn't resolve address\n" );
			return;
		}

		cls.authorizeServer.port = BigShort( PORT_AUTHORIZE );
		Com_Printf( "%s resolved to %i.%i.%i.%i:%i\n", AUTHORIZE_SERVER_NAME,
					cls.authorizeServer.ip[0],
					cls.authorizeServer.ip[1],
					cls.authorizeServer.ip[2],
					cls.authorizeServer.ip[3],
					BigShort( cls.authorizeServer.port ) );
	}
	if ( cls.authorizeServer.type == NA_BAD ) {
		return;
	}

	if ( Cvar_VariableValue( "fs_restrict" ) ) {
		Q_strncpyz( nums, "demo", sizeof( nums ) );
	} else {
		j = 0;
		l = strlen( cl_cdkey );
		if ( l > 32 ) {
			l = 32;
		}
		for ( i = 0; i < l; i++ ) {
			if ( ( cl_cdkey[i] >= '0' && cl_cdkey[i] <= '9' )
				 || ( cl_cdkey[i] >= 'a' && cl_cdkey[i] <= 'z' )
				 || ( cl_cdkey[i] >= 'A' && cl_cdkey[i] <= 'Z' ) ) {
				nums[j] = cl_cdkey[i];
				j++;
			}
		}
		nums[j] = 0;
	}

	fs = Cvar_Get( "cl_anonymous", "0", CVAR_INIT | CVAR_SYSTEMINFO );
	NET_OutOfBandPrint( NS_CLIENT, cls.authorizeServer,
						va( "getKeyAuthorize %i %s", fs->integer, nums ) );
}

void CL_ForwardToServer_f( void ) {
	if ( cls.state != CA_ACTIVE || clc.demoplaying ) {
		Com_Printf( "Not connected to a server.\n" );
	} else if ( Cmd_Argc() > 1 ) {
		CL_AddReliableCommand( Cmd_Args( 1 ) );
	}
}

void CL_Setenv_f( void ) {
	int argc = Cmd_Argc();

	if ( argc > 2 ) {
		char buffer[1024];
		int i;

		/* build "NAME=value1 value2 ..." and hand it to putenv */
		strcpy( buffer, Cmd_Argv( 1 ) );
		strcat( buffer, "=" );

		for ( i = 2; i < argc; i++ ) {
			strcat( buffer, Cmd_Argv( i ) );
			strcat( buffer, " " );
		}

		_putenv( buffer );
	} else if ( Cmd_Argc() == 2 ) {
		char *env = getenv( Cmd_Argv( 1 ) );

		if ( env ) {
			Com_Printf( "%s=%s\n", Cmd_Argv( 1 ), env );
		} else {
			Com_Printf( "%s undefined\n", Cmd_Argv( 1 ), env );
		}
	}
}

void CL_Disconnect_f( void ) {
	SCR_StopCinematic();

	if ( cls.state != CA_DISCONNECTED && cls.state != CA_CINEMATIC
		 && cls.state != CA_LOGO ) {
		Com_Error( ERR_DISCONNECT, "EXE_DISCONNECTED_FROM_SERVER" );
	}
}

void CL_Reconnect_f( void ) {
	if ( !strlen( cls.servername ) || !strcmp( cls.servername, "localhost" ) ) {
		Com_Printf( "Can't reconnect to localhost.\n" );
		return;
	}

	Cbuf_AddText( va( "connect %s\n", cls.servername ) );
}


void CL_Connect_f( void ) {
	const char	*server;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "usage: connect [server]\n" );
		return;
	}

	MSS_StopSounds( 0 );
	Cvar_Set( "r_uiFullScreen", "0" );
	clc.serverMessage[0] = 0;

	server = Cmd_Argv( 1 );

	if ( com_sv_running->integer && !strcmp( server, "localhost" ) ) {
		Com_Shutdown( "EXE_SERVERQUIT" );
	}

	Cvar_Set( "sv_killserver", "1" );
	SV_Frame( 0 );

	CL_Disconnect( qtrue );
	Con_Close();

	Q_strncpyz( cls.servername, server, 256 );

	if ( !NET_StringToAdr( cls.servername, (netadr_t *) clc.serverAddress ) ) {
		Com_Printf( "Bad server address\n" );
		cls.state = CA_DISCONNECTED;
		Cvar_Set( "ui_dl_running", "0" );
		return;
	}
	if ( !( (netadr_t *) clc.serverAddress )->port ) {
		( (netadr_t *) clc.serverAddress )->port = BigShort( 28960 );
	}
	Com_Printf( "%s resolved to %i.%i.%i.%i:%i\n", cls.servername,
	            ( (netadr_t *) clc.serverAddress )->ip[0],
	            ( (netadr_t *) clc.serverAddress )->ip[1],
	            ( (netadr_t *) clc.serverAddress )->ip[2],
	            ( (netadr_t *) clc.serverAddress )->ip[3],
	            BigShort( ( (netadr_t *) clc.serverAddress )->port ) );

	if ( !NET_IsLocalAddress( *(netadr_t *) clc.serverAddress ) ) {
		if ( CL_CDKeyValidate( cl_cdkey, cl_cdkeychecksum ) == qfalse ) {
			Com_Error( ERR_DROP, "EXE_ERR_INVALID_CD_KEY" );
			return;
		}
	}
	if ( NET_IsLocalAddress( *(netadr_t *) clc.serverAddress ) ) {
		cls.state = CA_CHALLENGING;
	} else {
		cls.state = CA_CONNECTING;
	}

	cls.keyCatchers = 0;
	clc.connectTime = -99999;
	clc.connectPacketCount = 0;
	Cvar_Set( "cl_currentServerAddress", server );
}

void CL_Rcon_f( void ) {
	char message[MAX_STRING_CHARS];
	netadr_t to;
	const char *src;
	const char *arg;
	int i, j, room, len;
	qboolean quote;

	if ( !rcon_client_password->string ) {
		Com_Printf( "You must set 'rcon_password' before\n"
					"issuing an rcon command.\n" );
		return;
	}

	message[0] = -1;
	message[1] = -1;
	message[2] = -1;
	message[3] = -1;
	message[4] = 0;
	len = 4;

	src = "rcon ";
	do {
		if ( !*src ) break;
		message[len++] = *src++;
	} while ( len < MAX_STRING_CHARS );

	src = rcon_client_password->string;
	while ( len < MAX_STRING_CHARS && *src ) {
		message[len++] = *src++;
	}

	for ( i = 1; i < Cmd_Argc(); i++ ) {
		if ( len < MAX_STRING_CHARS ) {
			src = " ";
			do {
				if ( !*src ) break;
				message[len++] = *src++;
			} while ( len < MAX_STRING_CHARS );
		}

		arg = Cmd_Argv( i );

		quote = qfalse;
		if ( !arg[0] ) {
			quote = qtrue;
		} else {
			room = MAX_STRING_CHARS - len;
			for ( j = 0; j < room; j++ ) {
				if ( !arg[j] ) {
					break;
				}
				if ( arg[j] <= ' ' ) {
					quote = qtrue;
					break;
				}
			}
		}

		if ( quote ) {
			if ( len >= MAX_STRING_CHARS ) {
				continue;
			}
			message[len++] = '"';
		}

		if ( len < MAX_STRING_CHARS ) {
			src = arg;
			do {
				if ( !*src ) break;
				message[len++] = *src++;
			} while ( len < MAX_STRING_CHARS );
		}

		if ( quote && len < MAX_STRING_CHARS ) {
			message[len++] = '"';
		}
	}

	if ( len == MAX_STRING_CHARS ) {
		Com_Printf( "rcon command too long\n" );
		return;
	}
	message[len] = 0;

	if ( cls.state >= CA_CONNECTED ) {
		to = clc.netchan.remoteAddress;
	} else {
		if ( !strlen( rconAddress->string ) ) {
			Com_Printf( "You must either be connected,\n"
						"or set the 'rconAddress' cvar\n"
						"to issue rcon commands\n" );
			return;
		}
		NET_StringToAdr( rconAddress->string, &to );
		if ( to.port == 0 ) {
			to.port = BigShort( PORT_SERVER );
		}
	}

	CL_Netchan_SendOOBPacket( strlen( message ) + 1, message, to );
}

void CL_SendPureChecksums( void ) {
	const char *pChecksums;
	char cMsg[MAX_INFO_VALUE];
	int i;

	pChecksums = FS_ReferencedPakPureChecksums();

	Com_sprintf( cMsg, sizeof( cMsg ), "Va " );
	Q_strcat( cMsg, sizeof( cMsg ), pChecksums );
	for ( i = 0; i < 2; i++ ) {
		cMsg[i] += 13 + ( i * 2 );
	}
	CL_AddReliableCommand( cMsg );
}

void CL_ResetPureClientAtServer() {
	CL_AddReliableCommand( va( "vdr" ) );
}

void CL_Vid_Restart_f( void ) {
	extern cvar_t *fs_gamedirvar;
	extern int CL_SaveCgameState( void *buffer, int size );

	void *hunkBuf;
	int   savedSize = 0;
	void *savedState = NULL;

	if ( com_sv_running->integer ) {
		Com_Printf( "Listen server cannot video restart.\n" );
		return;
	}

	if ( cgvm ) {
		hunkBuf = Hunk_AllocateTempMemoryInternal( 0 );
		savedSize  = CL_SaveCgameState( hunkBuf, Hunk_MemoryRemaining() );
		savedState = Z_MallocInternal( savedSize );
		memcpy( savedState, hunkBuf, savedSize );
		Hunk_FreeTempMemory( hunkBuf );
	}

	Cvar_Set( "com_expectedhunkusage", "-1" );
	MSS_StopSounds( 1 );

	CL_ShutdownCGame();
	CL_ShutdownUI();
	CL_ShutdownRef();

	CL_ResetPureClientAtServer();
	FS_ClearPakReferences( 1 );

	CL_ShutdownCGame();
	CL_ShutdownUI();
	SV_ShutdownGameProgs();
	CIN_CloseAllVideos();
	Hunk_ClearToStart();
	VM_Clear();

	Cvar_Get( "cl_language", "0", 33 );
	Cvar_Get( "cl_languagetranslate", "1", 32 );
	Cvar_Get( "fs_ignoreLozalized", "0", 544 );

	if ( !com_sv_running->integer
	  && ( fs_gamedirvar->modified || clc.checksumFeed != fs_checksumFeed ) ) {
		FS_Restart( clc.checksumFeed );
	}
	SEH_UpdateLanguageInfo();

	cls.rendererStarted = 0;
	cls.uiStarted = 0;

	Cvar_Set( "cl_paused", "0" );
	CL_InitRef();
	CL_StartHunkUsers();

	if ( cls.state > CA_CONNECTED && cls.state != CA_CINEMATIC && cls.state != CA_LOGO ) {
		CL_InitCGame();
		CL_SendPureChecksums();
	}

	if ( savedState ) {
		if ( cgvm ) {
			CL_RestoreCgameState( savedState, savedSize );
		}
		Z_FreeInternal( savedState );
	}
}
void CL_Snd_Restart_f( void ) {
	void *hunkBuf;
	int   savedSize;
	int available;
	void *savedState;

	if ( com_sv_running->integer ) {
		Com_Printf( "Listen server cannot sound restart.\n" );
		return;
	}

	hunkBuf = Hunk_AllocateTempMemoryInternal( 0 );

	available = s_hunkTotal;
	available -= hunk_low.temp;
	available -= hunk_high.temp;
	savedSize = MSS_Save( available, hunkBuf );

	savedState = Z_MallocInternal( savedSize );
	memcpy( savedState, hunkBuf, savedSize );
	Hunk_FreeTempMemory( hunkBuf );

	MSS_Shutdown();
	MSS_Init();
	CL_Vid_Restart_f();
	MSS_Restore( savedState, savedSize );
	Z_FreeInternal( savedState );
}

void CL_OpenedPK3List_f( void ) {
	const char *names = FS_LoadedPakNames();
	Com_Printf( "Opened PK3 Names: %s\n", names );
}

void CL_ReferencedPK3List_f( void ) {
	const char *names = FS_ReferencedPakNames();
	Com_Printf( "Referenced PK3 Names: %s\n", names );
}

void CL_Configstrings_f( void ) {
	int i;
	int ofs;

	if ( cls.state != CA_ACTIVE ) {
		Com_Printf( "Not connected to a server.\n" );
		return;
	}

	for ( i = 0; i < MAX_CONFIGSTRINGS; i++ ) {
		ofs = cl.gameState.stringOffsets[i];
		if ( !ofs ) {
			continue;
		}
		Com_Printf( "%4i: %s\n", i, &cl.gameState.stringData[ofs] );
	}
}

void CL_Clientinfo_f( void ) {
	Com_Printf( "--------- Client Information ---------\n" );
	Com_Printf( "state: %i\n", cls.state );
	Com_Printf( "Server: %s\n", cls.servername );
	Com_Printf( "User info settings:\n" );
	Info_Print( Cvar_InfoString( CVAR_USERINFO ) );
	Com_Printf( "--------------------------------------\n" );
}

void CL_DownloadsComplete( void ) {
	Cvar_Set( "ui_dl_running", "0" );

	if ( autoupdateStarted ) {
		if ( strlen( autoupdateFilename ) > 4 ) {
			char *fn = va( "%s/%s", FS_ShiftStr( "ni]Zm^l", 7 ), autoupdateFilename );
			/* the process spawn exits or drops, so clear a disconnected download first */
			if ( cls.wwwDlDisconnected ) {
				cls.wwwDlDisconnected = qfalse;
				CL_ClearStaticDownload();
			}
			Sys_StartProcess( fn, 1 );
		}
		autoupdateStarted = 0;
		if ( !cls.wwwDlDisconnected ) {
			CL_Disconnect( qtrue );
		}
		cls.wwwDlDisconnected = qfalse;
		CL_ClearStaticDownload();
		return;
	}

	if ( cls.downloadRestart ) {
		cls.downloadRestart = 0;
		FS_Restart( clc.checksumFeed );
		if ( !cls.wwwDlDisconnected ) {
			/* ask the server for a new gamestate */
			CL_AddReliableCommand( "donedl" );
		}
		cls.wwwDlDisconnected = qfalse;
		CL_ClearStaticDownload();
		return;
	}

	cls.state = CA_LOADING;
	Com_EventLoop();
	if ( cls.state != CA_LOADING ) {
		return;
	}

	Cvar_Set( "r_uiFullScreen", "0" );
	if ( !com_sv_running->integer ) {
		CL_ShutdownAll();
		Hunk_Clear();
	} else if ( cgvm ) {
		return;
	}

	CL_StartHunkUsers();
	Cvar_Set( "cl_paused", "1" );
	CL_InitCGame();
	CL_SendPureChecksums();
	CL_WritePacket();
	CL_WritePacket();
	CL_WritePacket();
}

void CL_BeginDownload( const char *localName, const char *remoteName ) {
	Com_DPrintf(
		"***** CL_BeginDownload *****\nLocalname: %s\nRemotename: %s\n****************************\n",
		localName,
		remoteName );

	strncpy( cls.downloadName, localName, sizeof( cls.downloadName ) - 1 );
	cls.downloadName[sizeof( cls.downloadName ) - 1] = 0;
	Com_sprintf( cls.downloadTempName, sizeof( cls.downloadTempName ), "%s.tmp", localName );

	Cvar_Set( "cl_downloadName", remoteName );
	Cvar_Set( "cl_downloadSize", "0" );
	Cvar_Set( "cl_downloadCount", "0" );
	Cvar_SetValue( "cl_downloadTime", (float)cls.realtime );

	clc.downloadBlock = 0;
	clc.downloadCount = 0;

	CL_AddReliableCommand( va( "download %s", remoteName ) );
}

void CL_NextDownload( void ) {
	char *s;
	char *remoteName, *localName;

	if ( *clc.downloadList ) {
		s = (char *)clc.downloadList;

		if ( *s == '@' ) {
			s++;
		}
		remoteName = s;

		if ( ( s = strchr( s, '@' ) ) == NULL ) {
			CL_DownloadsComplete();
			return;
		}

		*s++ = 0;
		localName = s;
		if ( ( s = strchr( s, '@' ) ) != NULL ) {
			*s++ = 0;
		} else {
			s = localName + strlen( localName );
		}
		CL_BeginDownload( localName, remoteName );

		cls.downloadRestart = 1;

		memmove( (char *)clc.downloadList, s, strlen( s ) + 1 );

		return;
	}

	CL_DownloadsComplete();
}

void CL_InitDownloads( void ) {
	char missingfiles[1024];
	char *dir = FS_ShiftStr( "ni]Zm^l", 7 );

	/* a new gamestate ends any www download */
	clc.wwwDlInProgress = qfalse;
	clc.wwwDlAborting = qfalse;
	cls.wwwDlDisconnected = qfalse;
	CL_ClearStaticDownload();

	if ( autoupdateStarted
		 && NET_CompareAdr( cls.autoupdateServer,
							*(netadr_t *)clc.serverAddress ) ) {
		if ( strlen( cl_updatefiles->string ) > 4 ) {
			Q_strncpyz( autoupdateFilename, cl_updatefiles->string, 64 );
			Q_strncpyz( (char *)clc.downloadList,
						va( "@%s/%s@%s/%s", dir, cl_updatefiles->string,
							dir, cl_updatefiles->string ),
						sizeof( clc.downloadList ) );
			cls.state = CA_CONNECTED;
			CL_NextDownload();
			return;
		}
	} else if ( com_sv_running->integer || !cl_allowDownload->integer ) {
		if ( FS_ComparePaks( missingfiles, sizeof( missingfiles ), qfalse ) ) {
			Com_Printf( "\nWARNING: You are missing some files referenced by the server:\n"
						"%sYou might not be able to join the game\n"
						"Go to the settings menu to turn on autodownload, or get the file elsewhere\n\n",
						missingfiles );
		}
	} else if ( FS_ComparePaks( (char *)clc.downloadList,
								sizeof( clc.downloadList ), qtrue ) ) {
		Com_Printf( "Need paks: %s\n", clc.downloadList );

		if ( *clc.downloadList ) {
			cls.state = CA_CONNECTED;
			CL_NextDownload();
			return;
		}
	}

	CL_DownloadsComplete();
}

void CL_CheckForResend( void ) {
	float		qport;
	char	*userinfo;
	int		i;
	char	pkt[1024 + 1];
	char	info[1024];
	char	data[1024];
	int		pktlen;

	if ( clc.demoplaying ) {
		return;
	}
	if ( cls.state != CA_CONNECTING && cls.state != CA_CHALLENGING ) {
		return;
	}
	if ( cls.realRealtime - clc.connectTime < 3000 ) {
		return;
	}

	clc.connectTime = cls.realRealtime;
	clc.connectPacketCount++;

	switch ( cls.state ) {
	case CA_CONNECTING:
		if ( net_lanauthorize->integer
		     || !Sys_IsLANAddress( *(netadr_t *) clc.serverAddress ) ) {
			CL_RequestAuthorization();
		}
		strcpy( pkt, "getchallenge" );
		pktlen = strlen( pkt );
		PbClientConnecting( PB_CONNECT_CHALLENGE, pkt, &pktlen );
		NET_OutOfBandPrint( NS_CLIENT, *(netadr_t *) clc.serverAddress, pkt );
		break;
	case CA_CHALLENGING:
	qport = Cvar_VariableValue( "net_qport" );

	userinfo = Cvar_InfoString( CVAR_USERINFO );
	Q_strncpyz( info, userinfo, 1024 );
	Info_SetValueForKey( info, "protocol", va( "%i", PROTOCOL_VERSION ) );
	Info_SetValueForKey( info, "qport", va( "%i", (int)qport ) );
	Info_SetValueForKey( info, "challenge", va( "%i", clc.challenge ) );

	strcpy( data, "connect " );
	data[8] = '"';
	for ( i = 0; (unsigned int)i < strlen( info ); i++ ) {
		data[9 + i] = info[i];
	}
	data[9 + i] = '"';
	data[10 + i] = 0;

	pktlen = i + 10;
	memcpy( pkt, data, pktlen );
	PbClientConnecting( PB_CONNECT_CONNECT, pkt, &pktlen );

	NET_OutOfBandData( NS_CLIENT, *(netadr_t *) clc.serverAddress,
	                   i + 10, data );

	cvar_modifiedFlags &= ~CVAR_USERINFO;
		break;
	default:
		Com_Error( ERR_FATAL, "\x15" "CL_CheckForResend: bad cls.state" );
		break;
	}
}

/*
===================
PBget_cl_cdkey

The CD key's letters and digits, for PunkBuster
===================
*/
void PBget_cl_cdkey( char *buf ) {
	int l, i, j;

	*buf = 0;
	j = 0;
	l = strlen( cl_cdkey );
	if ( l > 32 ) {
		l = 32;
	}
	for ( i = 0; i < l; i++ ) {
		if ( ( cl_cdkey[i] >= '0' && cl_cdkey[i] <= '9' )
			 || ( cl_cdkey[i] >= 'a' && cl_cdkey[i] <= 'z' )
			 || ( cl_cdkey[i] >= 'A' && cl_cdkey[i] <= 'Z' ) ) {
			buf[j] = cl_cdkey[i];
			j++;
		}
	}
	buf[j] = 0;
}

/*
===================
CL_SendPbPacket

PunkBuster's packets to the server
===================
*/
void CL_SendPbPacket( int datalen, char *data ) {
	NET_OutOfBandPbPacket( NS_CLIENT, *(netadr_t *) clc.serverAddress, data, datalen );
}

char *PB_Q_Serverinfo( void ) {
	return cl.gameState.stringData + cl.gameState.stringOffsets[0];
}

char *PB_Q_Serveraddr( void ) {
	return NET_AdrToString( *(netadr_t *) clc.serverAddress );
}

void CL_DisconnectPacket( netadr_t from ) {
	if ( cls.state == CA_DISCONNECTED ) {
		return;
	}

	if ( !NET_CompareAdr( from, clc.netchan.remoteAddress ) ) {
		return;
	}

	/* a packet within the last three seconds: it might be a malicious spoof */
	if ( cls.realRealtime - clc.lastPacketTime < 3000 ) {
		return;
	}

	if ( !cls.wwwDlDisconnected ) {
		Com_Error( ERR_DROP, "EXE_SERVER_DISCONNECTED" );
		CL_Disconnect( qtrue );
	} else {
		/* a disconnected www download keeps the download screen up */
		CL_Disconnect( qfalse );
		Cvar_Set( "ui_dl_running", "1" );
	}
}

void CL_MotdPacket( netadr_t from ) {
	char *challenge;
	char *info;

	if ( !NET_CompareAdr( from, cls.updateServer ) ) {
		return;
	}

	info = Cmd_Argv( 1 );

	challenge = Info_ValueForKey( info, "challenge" );
	if ( strcmp( challenge, cls.updateChallenge ) ) {
		return;
	}

	challenge = Info_ValueForKey( info, "motd" );

	Q_strncpyz( cls.updateInfoString, info, MAX_INFO_STRING );
	Cvar_Set( "cl_motdString", challenge );
}

void CL_InitServerInfo( serverInfo_t *server, netadr_t adr ) {
	server->adr = adr;
	server->clients = 0;
	server->hostName[0] = '\0';
	server->mapName[0] = '\0';
	server->maxClients = 0;
	server->maxPing = 0;
	server->minPing = 0;
	server->ping = -1;
	server->game[0] = '\0';
	server->gameType[0] = '\0';
	server->netType = 0;
	server->allowAnonymous = 0;
	server->dirty = qtrue;
	server->requestCount = 0;
}

/* qsort callback: the global server list is kept sorted by address */
int CL_CompareAdrSigned( const void *a, const void *b ) {
	return NET_CompareAdrSigned( (netadr_t *)a, (netadr_t *)b );
}

void CL_SortGlobalServers( void ) {
	qsort( cls.globalServers, cls.numglobalservers, sizeof( cls.globalServers[0] ), CL_CompareAdrSigned );
}

/*
===================
CL_FindServerInfo

Resets every global server entry with this address; false if there is none
===================
*/
qboolean CL_FindServerInfo( netadr_t adr ) {
	int low, high, mid, cmp;

	low = 0;
	high = cls.numglobalservers;
	while ( low < high ) {
		mid = ( low + high ) / 2;
		cmp = NET_CompareAdrSigned( &adr, &cls.globalServers[mid].adr );
		if ( cmp < 0 ) {
			high = mid;
			continue;
		}
		if ( cmp > 0 ) {
			low = mid + 1;
			continue;
		}
		do {
			mid--;
		} while ( mid >= 0 && !NET_CompareAdrSigned( &adr, &cls.globalServers[mid].adr ) );
		mid++;
		do {
			CL_InitServerInfo( &cls.globalServers[mid], adr );
			mid++;
		} while ( mid < cls.numglobalservers && !NET_CompareAdrSigned( &adr, &cls.globalServers[mid].adr ) );
		return qtrue;
	}

	return qfalse;
}

void CL_ServersResponsePacket( netadr_t from, msg_t *msg ) {
	int i, count;
	serverAddress_t addresses[MAX_SERVERSPERPACKET];
	int numservers;
	byte *buffptr;
	byte *buffend;
	netadr_t adr;

	Com_PumpMessageLoop();

	Com_Printf( "CL_ServersResponsePacket\n" );

	cls.waitglobalserverresponse = qfalse;

	numservers = 0;
	buffptr = msg->data;
	buffend = buffptr + msg->cursize;
	while ( buffptr + 1 < buffend ) {
		do {
			if ( *buffptr++ == '\\' ) {
				break;
			}
		} while ( buffptr < buffend );

		if ( buffptr >= buffend - 6 ) {
			break;
		}

		addresses[numservers].ip[0] = *buffptr++;
		addresses[numservers].ip[1] = *buffptr++;
		addresses[numservers].ip[2] = *buffptr++;
		addresses[numservers].ip[3] = *buffptr++;

		addresses[numservers].port = (unsigned short)( *buffptr++ << 8 );
		addresses[numservers].port += *buffptr++;
		addresses[numservers].port = BigShort( addresses[numservers].port );

		if ( *buffptr != '\\' ) {
			break;
		}

		Com_DPrintf( "server: %d ip: %d.%d.%d.%d:%d\n", numservers,
		             addresses[numservers].ip[0],
		             addresses[numservers].ip[1],
		             addresses[numservers].ip[2],
		             addresses[numservers].ip[3],
		             addresses[numservers].port );

		numservers++;
		if ( numservers >= MAX_SERVERSPERPACKET ) {
			break;
		}

		if ( buffptr[1] == 'E' && buffptr[2] == 'O' && buffptr[3] == 'T' ) {
			break;
		}
	}

	count = cls.numglobalservers;

	for ( i = 0; i < numservers && count < MAX_GLOBAL_SERVERS; i++ ) {
		serverAddress_t *addr = &addresses[i];

		// build net address
		adr.type = NA_IP;
		adr.ip[0] = addr->ip[0];
		adr.ip[1] = addr->ip[1];
		adr.ip[2] = addr->ip[2];
		adr.ip[3] = addr->ip[3];
		adr.port = addr->port;

		// a new address takes the next free slot
		if ( !CL_FindServerInfo( adr ) ) {
			serverInfo_t *server = &cls.globalServers[count++];

			CL_InitServerInfo( server, adr );
		}
	}

	cls.numglobalservers = count;
	CL_SortGlobalServers();

	Com_Printf( "%d servers parsed (total %d)\n", numservers, count );
}

void CL_ConnectionlessPacket( netadr_t from, msg_t *msg, int time ) {
	char	*s;
	char	*c;
	int		size;

	size = msg->cursize;
	MSG_BeginReading( msg );
	MSG_ReadLong( msg );

	if ( net_profile->integer ) {
		NetProf_PrepProfiling( &clc.pProf );
		NetProf_AddPacket( (void *) clc.pProf, size, 0 );
	}

	// PunkBuster packets: the server's go to the local server's PunkBuster
	if ( !_strnicmp( (char *)&msg->data[4], "PB_", 3 ) ) {
		if ( msg->data[7] == 'S' || msg->data[7] == '2' || msg->data[7] == 'I' ) {
			PbSvAddEvent( PB_EV_PACKET, -1, msg->cursize - 4, (char *)&msg->data[4] );
		} else {
			PbClAddEvent( PB_EV_PACKET, msg->cursize - 4, (char *)&msg->data[4] );
		}
		return;
	}

	s = MSG_ReadStringLine( msg );
	Cmd_TokenizeString( s );

	c = Cmd_Argv( 0 );

	Com_DPrintf( "CL packet %s: %s\n", NET_AdrToString( from ), c );

	if ( !Q_stricmp( c, "challengeResponse" ) ) {
		if ( cls.state != CA_CONNECTING  ) {
			Com_Printf( "Unwanted challenge response received.  Ignored.\n" );
			return;
		}
		clc.challenge = atoi( Cmd_Argv( 1 ) );
		if ( Cmd_Argc() > 2 ) {
			clc.onlyVisibleClients = atoi( Cmd_Argv( 2 ) );
		} else {
			clc.onlyVisibleClients = 0;
		}
		clc.connectPacketCount = 0;
		clc.connectTime = -99999;
		memcpy( clc.serverAddress, &from, sizeof( from ) );
		cls.state = CA_CHALLENGING;
		Com_DPrintf( "challenge: %d\n", clc.challenge );
		return;
	}
	if ( !Q_stricmp( c, "connectResponse" ) ) {
		if ( cls.state >= CA_CONNECTED ) {
			Com_Printf( "Dup connect received.  Ignored.\n" );
			return;
		}
		if ( cls.state != CA_CHALLENGING ) {
			Com_Printf( "connectResponse packet while not connecting.  Ignored.\n" );
			return;
		}
		if ( !NET_CompareBaseAdr( from, *(netadr_t *) clc.serverAddress ) ) {
			Com_Printf( "connectResponse from a different address.  Ignored.\n" );
			Com_Printf( "%s should have been %s\n",
			            NET_AdrToString( from ),
			            NET_AdrToString( *(netadr_t *) clc.serverAddress ) );
			return;
		}
		/* connected to the auto-update server */
		if ( autoupdateChecked
		     && NET_CompareAdr( cls.autoupdateServer,
		                        *(netadr_t *) clc.serverAddress )
		     && cl_updateavailable->integer ) {
			autoupdateStarted = 1;
		}
		Netchan_Setup( &clc.netchan, NS_CLIENT, from,
		               (int) Cvar_VariableValue( "net_qport" ) );
		cls.state = CA_CONNECTED;
		clc.lastPacketTime = cls.realRealtime;
		clc.lastPacketSentTime = -9999;
		return;
	}
	if ( !Q_stricmp( c, "infoResponse" ) ) {
		CL_ServerInfoPacket( from, msg, time );
		return;
	}
	if ( !Q_stricmp( c, "statusResponse" ) ) {
		CL_ServerStatusResponse( from, msg );
		return;
	}
	if ( !Q_stricmp( c, "disconnect" ) ) {
		CL_DisconnectPacket( from );
		return;
	}
	if ( !Q_stricmp( c, "echo" ) ) {
		NET_OutOfBandPrint( NS_CLIENT, from, "%s", Cmd_Argv( 1 ) );
		return;
	}
	if ( !Q_stricmp( c, "keyAuthorize" ) ) {
		return;
	}
	if ( !Q_stricmp( c, "motd" ) ) {
		CL_MotdPacket( from );
		return;
	}
	if ( !Q_stricmp( c, "print" ) ) {
		s = MSG_ReadBigString( msg );
		Q_strncpyz( clc.serverMessage, s, 256 );
		Com_PrintMessage( 0, s );
		return;
	}
	if ( !Q_stricmp( c, "error" ) ) {
		if ( cls.state
		     && NET_CompareBaseAdr( from, *(netadr_t *) clc.serverAddress ) ) {
			s = MSG_ReadBigString( msg );
			Com_Error( ERR_DROP, "%s",
			           SEH_LocalizeTextMessage( s, "server error", 0 ) );
		}
		return;
	}
	if ( !Q_stricmp( c, "updateResponse" ) ) {
		CL_UpdateInfoPacket( from );
		return;
	}
	if ( !Q_strncmp( c, "getserversResponse", 18 ) ) {
		CL_ServersResponsePacket( from, msg );
		return;
	}
	if ( !Q_strncmp( c, "needcdkey", 9 ) ) {
		Q_strncpyz( clc.serverMessage, "EXE_AWAITINGCDKEYAUTH", 256 );
		SEH_LocalizeTextMessage( "EXE_AWAITINGCDKEYAUTH", "need cd key message", 0 );
		Com_Printf( "%s\n", clc.serverMessage );
		CL_RequestAuthorization();
		return;
	}
	if ( !Q_stricmp( c, "loadingnewmap" ) ) {
		if ( NET_CompareBaseAdr( from, *(netadr_t *) clc.serverAddress ) ) {
			const char *mapname = va( "%s", MSG_ReadStringLine( msg ) );
			const char *gametype = MSG_ReadStringLine( msg );
			CL_SetupForNewServerMap( mapname, gametype );
		}
		return;
	}

	Com_DPrintf( "Unknown connectionless packet command.\n" );
}

void CL_CheckTimeout( void ) {
	if ( ( !cl_paused->integer || !sv_paused->integer )
		 && cls.state >= CA_CONNECTED && cls.state != CA_CINEMATIC
		 && cls.state != CA_LOGO
		 && cls.realRealtime - clc.lastPacketTime > cl_timeout->value * 1000 ) {
		if ( ++cl.timeoutcount > 5 ) {
			Com_Error( ERR_DROP, "EXE_ERR_SERVER_TIMEOUT" );
			return;
		}
	} else {
		cl.timeoutcount = 0;
	}
}

/*
==================
CL_WWWDownload

Runs the www download loop, and on completion moves the file in place
==================
*/
void CL_WWWDownload( void ) {
	extern cvar_t *fs_homepath;
	char to_ospath[MAX_OSPATH];
	dlStatus_t ret;
	static qboolean bAbort = qfalse;

	if ( clc.wwwDlAborting ) {
		if ( !bAbort ) {
			Com_DPrintf( "CL_WWWDownload: WWWDlAborting\n" );
			bAbort = qtrue;
		}
		return;
	}
	if ( bAbort ) {
		Com_DPrintf( "CL_WWWDownload: WWWDlAborting done\n" );
		bAbort = qfalse;
	}

	ret = DL_DownloadLoop();

	if ( ret == DL_CONTINUE ) {
		return;
	}

	if ( ret == DL_DONE ) {
		/* as in CL_ParseDownload, but with OS paths */
		clc.download = 0;
		FS_BuildOSPath( fs_homepath->string, cls.originalDownloadName, "", to_ospath );
		to_ospath[strlen( to_ospath ) - 1] = '\0';
		if ( rename( cls.downloadTempName, to_ospath ) ) {
			FS_CopyFile( cls.downloadTempName, to_ospath );
			remove( cls.downloadTempName );
		}
		*cls.downloadTempName = *cls.downloadName = 0;
		Cvar_Set( "cl_downloadName", "" );
		if ( cls.wwwDlDisconnected ) {
			/* an autoupdate starts its setup from CL_DownloadsComplete */
			if ( !autoupdateStarted ) {
				/* the server may send us to another disconnected download */
				Cbuf_AddText( "reconnect\n" );
			}
		} else {
			CL_AddReliableCommand( "wwwdl done" );
			/* remember the redirect, in case the file turns out to have the wrong checksum */
			if ( strlen( clc.redirectedList ) + strlen( cls.originalDownloadName ) + 1 >= sizeof( clc.redirectedList ) ) {
				Com_Printf( "ERROR: redirectedList overflow (%s)\n", clc.redirectedList );
			} else {
				strcat( clc.redirectedList, "@" );
				strcat( clc.redirectedList, cls.originalDownloadName );
			}
		}
	} else {
		if ( cls.wwwDlDisconnected ) {
			/* there is no server to tell, and reconnecting would only fail again */
			const char *error = va( "Download failure while getting '%s'\n", cls.downloadName );
			cls.wwwDlDisconnected = qfalse;
			CL_ClearStaticDownload();
			Com_Error( ERR_DROP, error );
		} else {
			/* the same abort as in CL_ParseDownload */
			Com_Printf( "Download failure while getting '%s'\n", cls.downloadName );
			CL_AddReliableCommand( "wwwdl fail" );
			clc.wwwDlAborting = qtrue;
		}
		return;
	}

	clc.wwwDlInProgress = qfalse;
	CL_NextDownload();
}

/*
==================
CL_WWWBadChecksum

FS_ComparePaks asks if a pak with the wrong checksum was downloaded through a redirect
==================
*/
qboolean CL_WWWBadChecksum( const char *pakname ) {
	if ( strstr( clc.redirectedList, va( "@%s", pakname ) ) ) {
		Com_Printf( "WARNING: file %s obtained through download redirect has wrong checksum\n", pakname );
		Com_Printf( "         this likely means the server configuration is broken\n" );
		if ( strlen( clc.badChecksumList ) + strlen( pakname ) + 1 >= sizeof( clc.badChecksumList ) ) {
			Com_Printf( "ERROR: badChecksumList overflowed (%s)\n", clc.badChecksumList );
			return qfalse;
		}
		strcat( clc.badChecksumList, "@" );
		strcat( clc.badChecksumList, pakname );
		Com_DPrintf( "bad checksums: %s\n", clc.badChecksumList );
		return qtrue;
	}
	return qfalse;
}

void CL_CheckUserinfo( void ) {
	if ( cls.state < CA_CHALLENGING ) {
		return;
	}
	if ( cl_paused->integer ) {
		return;
	}
	if ( cvar_modifiedFlags & CVAR_USERINFO ) {
		cvar_modifiedFlags &= ~CVAR_USERINFO;
		CL_AddReliableCommand( va( "userinfo \"%s\"", Cvar_InfoString( CVAR_USERINFO ) ) );
	}
}

void CL_UpdateInGameState( void ) {
	if ( cls.state == CA_ACTIVE ) {
		if ( !cl_ingame->integer ) {
			Cvar_Set( "cl_ingame", "1" );
		}
	} else {
		if ( cl_ingame->integer ) {
			Cvar_Set( "cl_ingame", "0" );
		}
	}
}

void CL_SetRecommended_f( void ) {
	Com_SetRecommended( 1 );
}

void CL_RefPrintf( int print_level, const char *fmt, ... ) {
	char    text[4096];
	va_list argptr;

	va_start( argptr, fmt );
	vsprintf( text, fmt, argptr );
	va_end( argptr );

	if ( print_level == 0 ) {
		Com_Printf( "%s", text );
	} else if ( print_level == 2 ) {
		Com_Printf( "^3%s", text );
	} else if ( print_level == 1 ) {
		Com_DPrintf( "^1%s", text );
	}
}

void CL_ShutdownRef( void ) {
	if ( !re.Shutdown ) {
		return;
	}

	re.Shutdown( 1 );

	memset( &re, 0, sizeof( re ) );
	StatMon_Reset();
}

void CL_InitRenderer( void ) {
	/* this sets up the renderer and calls R_Init */
	re.BeginRegistration( &cls.glconfig );

	cls.whiteShader   = re.RegisterShader( "white", 2 );
	cls.consoleShader = re.RegisterShader( "console", 2 );

	con_fieldWidthPixels  = cls.glconfig.vidWidth - 32;
	g_consoleField.widthInPixels = cls.glconfig.vidWidth - 32;

	g_consoleField.charWidth  = con_fieldCharWidth;
	g_consoleField.charHeight = con_fieldCharHeight;

	g_consoleField.fixedWidth = 1;

	StatMon_Reset();
}

void CL_StartHunkUsers() {
	if ( com_cl_running ) {
		if ( com_cl_running->integer ) {
			XModelEnforceExist( Cvar_Get( "cl_xmodelcheck", "0", 33 )->integer );
			if ( !cls.rendererStarted ) {
				cls.rendererStarted = 1;
				CL_InitRenderer();
				Sys_LoadingKeepAlive();
			}
			if ( !cls.soundStarted ) {
				cls.soundStarted = 1;
				MSS_Init();
				Sys_LoadingKeepAlive();
			}
			if ( !cls.uiStarted ) {
				cls.uiStarted = 1;
				CL_InitUI();
				Sys_LoadingKeepAlive();
			}
		}
	}
}

void CL_CheckAutoUpdate( void ) {
	int validServerNum = 0;
	int i = 0, rnd = 0;
	netadr_t temp;
	char *servername[MAX_AUTOUPDATE_SERVERS];

	if ( autoupdateChecked ) {
		return;
	}

	srand( Com_Milliseconds() );

	for ( i = 0; i < MAX_AUTOUPDATE_SERVERS; i++ ) {
		if ( NET_StringToAdr( cls.autoupdateServerNames[i], &temp ) ) {
			servername[validServerNum++] = cls.autoupdateServerNames[i];
		}
	}

	if ( !validServerNum ) {
		Com_DPrintf( "Couldn't resolve an AutoUpdate Server address.\n" );
	} else {
		rnd = rand() % validServerNum;

		Com_DPrintf( "Resolving AutoUpdate Server... " );
		if ( !NET_StringToAdr( servername[rnd], &cls.autoupdateServer ) ) {
			Com_DPrintf( "\nCouldn't resolve first address, trying others... " );

			for ( i = 1; i < validServerNum; i++ ) {
				if ( NET_StringToAdr( servername[( i + rnd ) % validServerNum],
									  &cls.autoupdateServer ) ) {
					Com_DPrintf( "\nAlternate server address resolved... " );
					break;
				}
			}

			if ( i == validServerNum ) {
				Com_DPrintf( "\nFailed to resolve any Auto-update servers.\n" );
				autoupdateChecked = qtrue;
				return;
			}
		}

		cls.autoupdateServer.port = BigShort( PORT_SERVER );
		Com_DPrintf( "%i.%i.%i.%i:%i\n",
					 cls.autoupdateServer.ip[0],
					 cls.autoupdateServer.ip[1],
					 cls.autoupdateServer.ip[2],
					 cls.autoupdateServer.ip[3],
					 BigShort( cls.autoupdateServer.port ) );

		NET_OutOfBandPrint( NS_CLIENT, cls.autoupdateServer,
							"getUpdateInfo \"%s\" \"%s\"\n", "1.5", "win-x86" );
	}

	autoupdateChecked = qtrue;
}

void CL_GetAutoUpdate( void ) {
	if ( !autoupdateChecked ) {
		return;
	}
	if ( !strlen( cl_updatefiles->string ) ) {
		return;
	}

	Sys_OpenURL( cl_updatefiles->string, qtrue );
}

int CL_ScaledMilliseconds( void ) {
	return Sys_Milliseconds() * com_timescale->value;
}

void *CG_GetGameModel( int handle ) {
	return (void *)VM_Call( cgvm, CG_GET_GAME_MODEL, (short)handle );
}

void CG_DObjCalcPose( struct centity_s *cent, struct DObj_s *dobj, int *partBits ) {
	VM_Call( cgvm, CG_DOBJ_CALC_POSE, cent, dobj, partBits );
}

fontInfo_t *CL_GetFontInfo( int font, float scale ) {
	return (fontInfo_t *)VM_Call( uivm, 16, font, (int)( scale * 100.0f ) );
}


void CL_InitRef( void ) {
	refimport_t  rimp;
	refexport_t *refapi;

	Com_Printf( "----- Initializing Renderer ----\n" );

	rimp.Cmd_AddCommand          = Cmd_AddCommand;
	rimp.Cmd_RemoveCommand       = Cmd_RemoveCommand;
	rimp.Cmd_Argc                = Cmd_Argc;
	rimp.Cmd_Argv                = Cmd_Argv;
	rimp.Cmd_ExecuteText         = Cbuf_ExecuteText;
	rimp.Printf                  = CL_RefPrintf;
	rimp.Error                   = (int (*)( int, const char *, ... )) Com_Error;
	rimp.Milliseconds            = CL_ScaledMilliseconds;
	rimp.Hunk_Alloc              = Hunk_AllocInternal;
	rimp.Hunk_AllocateTempMemory = Hunk_AllocateTempMemoryInternal;
	rimp.Malloc                  = Z_MallocInternal;
	rimp.Free                    = Z_FreeInternal;
	rimp.Hunk_FreeTempMemory     = (int (*)( void * )) Hunk_FreeTempMemory;
	rimp.FS_ReadFile             = FS_ReadFile;
	rimp.FS_FreeFile             = (int (*)( void * )) FS_FreeFile;
	rimp.FS_WriteFile            = FS_WriteFile;
	rimp.FS_FreeFileList         = FS_FreeFileList;
	rimp.FS_ListFiles            = FS_ListFiles;
	rimp.FS_FileIsInPAK          = FS_FileIsInPAK;
	rimp.FS_FileExists           = (int (*)( const char * )) FS_FileExists;
	rimp.FS_FOpenFileByMode      = (int (*)( const char *, int *, int )) FS_FOpenFileByMode;
	rimp.FS_FCloseFile           = FS_FCloseFile;
	rimp.FS_Read                 = FS_Read;
	rimp.FS_Write                = FS_Write;
	rimp.CM_SaveLump             = CM_SaveLump;
	rimp.CM_GetPlaneNum          = CM_GetPlaneNum;
	rimp.Cvar_Get                = Cvar_Get;
	rimp.Cvar_FindVar            = Cvar_FindVar;
	rimp.Cvar_Set                = Cvar_Set;
	rimp.SaveCvarsToBuffer       = (int (*)( const char **, int, char *, int )) Com_SaveCvarsToBuffer;
	rimp.LoadCvarsFromBuffer     = (int (*)( const char **, int, char *, const char * )) Com_LoadCvarsFromBuffer;
	rimp.CIN_UploadCinematic     = CIN_UploadCinematic;
	rimp.CIN_PlayCinematic       = CIN_PlayCinematic;
	rimp.CIN_RunCinematic        = CIN_RunCinematic;
	rimp.CG_GetGameModel         = (void *(*)( short )) CG_GetGameModel;
	rimp.CG_DObjCalcPose         = CG_DObjCalcPose;
	rimp.SCR_AdjustFrom640       = SCR_AdjustFrom640;
	rimp.GetFontInfo             = CL_GetFontInfo;

	refapi = GetRefAPI( REF_API_VERSION, &rimp );

	Com_Printf( "-------------------------------\n" );

	if ( !refapi ) {
		Com_Error( ERR_FATAL, "EXE_ERR_COULDNT_INIT_REFRESH" );
	}

	re = *refapi;

	Cvar_Set( "cl_paused", "0" );
}

void CL_startSingleplayer_f( void ) {
	Sys_StartProcess( "CoDSP.exe", 1 );
}

void set_cl_punkbuster( char *value ) {
	Cvar_Set2( "cl_punkbuster", value, qtrue );
}

void CL_DrawLogo( void ) {
	int    elapsed;
	float alpha;
	float  color[4];
	float  width, top, bottom;

	elapsed = cls.realtime - cls.logo.startTime;
	if ( elapsed < cls.logo.fadein ) {
		alpha = (float)elapsed / (float)cls.logo.fadein;
	} else if ( elapsed > cls.logo.duration - cls.logo.fadeout ) {
		alpha = (float)(cls.logo.duration - elapsed) / (float)cls.logo.fadeout;
	} else alpha = 1.0f;

	if ( alpha < 0.0f ) {
		alpha = 0.0f;
	} else if ( alpha > 1.0f ) {
		alpha = 1.0f;
	}

	color[0] = (float)alpha;
	color[1] = (float)alpha;
	color[2] = (float)alpha;
	color[3] = 1.0f;

	width  = (float)cls.glconfig.vidWidth;
	top    = (float)( ( (float)cls.glconfig.vidHeight + (float)cls.glconfig.vidHeight ) / 3.0f );
	bottom = (float)( (float)cls.glconfig.vidHeight - top );

	re.SetColor( color );
	re.StretchPic( 0.0f, 0.0f, width, top, 0.0f, 0.0f, 1.0f, 1.0f, cls.logo.material[0] );
	re.StretchPic( 0.0f, top, width, bottom, 0.0f, 0.0f, 1.0f, 1.0f, cls.logo.material[1] );
	re.SetColor( NULL );

	if ( elapsed > cls.logo.duration ) {
		cls.state = CA_DISCONNECTED;
	}
}

void CL_StopLogo( void ) {
	cls.state = CA_DISCONNECTED;
}

void CL_PlayLogo_f( void ) {
	char *image;
	if ( Cmd_Argc() != 5 ) {
		Com_Printf( "USAGE: logo <image name> <fadein seconds> <full duration seconds> <fadeout seconds>\n" );
		return;
	}

	Com_DPrintf( "CL_PlayLogo_f\n" );

	if ( cls.state == CA_CINEMATIC ) {
		SCR_StopCinematic();
	} else if ( cls.state != CA_LOGO && cls.state != CA_DISCONNECTED ) {
		return;
	}

	cls.state = CA_LOGO;
	if ( uivm ) {
		VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_NONE );
	}
	MSS_StopSounds( 0 );
	MSS_FadeAllSounds( 1.0f, 0 );
	image = Cmd_Argv( 1 );

	cls.logo.fadein  = FastRound( (float)( (float)atof( Cmd_Argv( 2 ) ) * 1000.0f ) );
	cls.logo.duration   = FastRound( (float)( (float)atof( Cmd_Argv( 3 ) ) * 1000.0f ) );
	cls.logo.fadeout = FastRound( (float)( (float)atof( Cmd_Argv( 4 ) ) * 1000.0f ) );
	cls.logo.duration  += cls.logo.fadeout + cls.logo.fadein;

	cls.logo.material[0]    = re.RegisterShaderNoMip( va( "%s1", image ), 2 );
	cls.logo.material[1] = re.RegisterShaderNoMip( va( "%s2", image ), 2 );
	cls.logo.startTime    = cls.realtime + 100;
}

void CL_SetServerInfo( serverInfo_t *server, const char *info, int ping ) {
	if ( server ) {
		if ( info ) {
			server->clients = atoi( Info_ValueForKey( info, "clients" ) );
			Q_strncpyz( server->hostName, Info_ValueForKey( info, "hostname" ), sizeof( server->hostName ) );
			Q_strncpyz( server->mapName, Info_ValueForKey( info, "mapname" ), sizeof( server->mapName ) );
			server->maxClients = atoi( Info_ValueForKey( info, "sv_maxclients" ) );
			Q_strncpyz( server->game, Info_ValueForKey( info, "game" ), sizeof( server->game ) );
			Q_strncpyz( server->gameType, Info_ValueForKey( info, "gametype" ), sizeof( server->gameType ) );
			server->netType = atoi( Info_ValueForKey( info, "nettype" ) );
			server->minPing = atoi( Info_ValueForKey( info, "minping" ) );
			server->maxPing = atoi( Info_ValueForKey( info, "maxping" ) );
			server->allowAnonymous = atoi( Info_ValueForKey( info, "sv_allowAnonymous" ) );
			server->consoleDisabled = atoi( Info_ValueForKey( info, "con_disabled" ) );
			server->bPassword = atoi( Info_ValueForKey( info, "pswrd" ) );
			server->pure = atoi( Info_ValueForKey( info, "pure" ) );
			server->friendlyfire = atoi( Info_ValueForKey( info, "ff" ) );
			server->killcam = atoi( Info_ValueForKey( info, "kc" ) );
			server->hardware = atoi( Info_ValueForKey( info, "hw" ) );
			server->mod = atoi( Info_ValueForKey( info, "mod" ) );
			server->timeoutsAllowed = atoi( Info_ValueForKey( info, "timeoutsallowed" ) );
			server->punkbuster = atoi( Info_ValueForKey( info, "pb" ) );
		}
		server->ping = ping;
	}
}

void CL_SetServerInfoByAddress( netadr_t from, const char *info, int ping ) {
	int i;
	int low, high, mid, cmp;

	Com_PumpMessageLoop();

	for ( i = 0; i < MAX_OTHER_SERVERS; i++ ) {
		if ( NET_CompareAdr( from, cls.localServers[i].adr ) ) {
			CL_SetServerInfo( &cls.localServers[i], info, ping );
		}
	}

	/* the global list is sorted by address */
	low = 0;
	high = cls.numglobalservers;
	while ( low < high ) {
		mid = ( low + high ) / 2;
		cmp = NET_CompareAdrSigned( &from, &cls.globalServers[mid].adr );
		if ( cmp < 0 ) {
			high = mid;
			continue;
		}
		if ( cmp > 0 ) {
			low = mid + 1;
			continue;
		}
		do {
			mid--;
		} while ( mid >= 0 && !NET_CompareAdrSigned( &from, &cls.globalServers[mid].adr ) );
		mid++;
		do {
			CL_SetServerInfo( &cls.globalServers[mid], info, ping );
			mid++;
		} while ( mid < cls.numglobalservers && !NET_CompareAdrSigned( &from, &cls.globalServers[mid].adr ) );
		break;
	}

	for ( i = 0; i < MAX_OTHER_SERVERS; i++ ) {
		if ( NET_CompareAdr( from, cls.favoriteServers[i].adr ) ) {
			CL_SetServerInfo( &cls.favoriteServers[i], info, ping );
		}
	}
}

void CL_ServerInfoPacket( netadr_t from, msg_t *msg, int time ) {
	int i, type;
	char info[MAX_INFO_STRING];
	char *str;
	char *infoString;
	int prot;

	infoString = MSG_ReadString( msg );

	/* debug_protocol overrides the protocol to accept */
	prot = atoi( Info_ValueForKey( infoString, "protocol" ) );
	if ( prot != ( !*Cvar_VariableString( "debug_protocol" ) ? PROTOCOL_VERSION : Cvar_VariableValue( "debug_protocol" ) ) ) {
		Com_DPrintf( "Different protocol info packet: %s\n", infoString );
		return;
	}

	for ( i = 0; i < MAX_PINGREQUESTS; i++ ) {
		if ( cl_pinglist[i].adr.port && !cl_pinglist[i].time
			 && NET_CompareAdr( from, cl_pinglist[i].adr ) ) {
			cl_pinglist[i].time = time - cl_pinglist[i].start + 1;
			Com_DPrintf( "ping time %dms from %s\n", cl_pinglist[i].time,
						 NET_AdrToString( from ) );

			Q_strncpyz( cl_pinglist[i].info, infoString,
						sizeof( cl_pinglist[i].info ) );

			switch ( from.type ) {
			case NA_BROADCAST:
			case NA_IP:
				str = "udp";
				type = 1;
				break;

			case NA_IPX:
			case NA_BROADCAST_IPX:
				str = "ipx";
				type = 2;
				break;

			default:
				str = "???";
				type = 0;
				break;
			}
			Info_SetValueForKey( cl_pinglist[i].info, "nettype", va( "%d", type ) );
			CL_SetServerInfoByAddress( from, infoString, cl_pinglist[i].time );

			return;
		}
	}

	if ( cls.pingUpdateSource != AS_LOCAL ) {
		return;
	}

	for ( i = 0; i < MAX_OTHER_SERVERS; i++ ) {
		if ( cls.localServers[i].adr.port == 0 ) {
			break;
		}

		if ( NET_CompareAdr( from, cls.localServers[i].adr ) ) {
			return;
		}
	}

	if ( i == MAX_OTHER_SERVERS ) {
		Com_DPrintf( "MAX_OTHER_SERVERS hit, dropping infoResponse\n" );
		return;
	}

	cls.numlocalservers = i + 1;
	cls.localServers[i].adr = from;
	cls.localServers[i].clients = 0;
	cls.localServers[i].hostName[0] = '\0';
	cls.localServers[i].mapName[0] = '\0';
	cls.localServers[i].maxClients = 0;
	cls.localServers[i].maxPing = 0;
	cls.localServers[i].minPing = 0;
	cls.localServers[i].ping = -1;
	cls.localServers[i].game[0] = '\0';
	cls.localServers[i].gameType[0] = '\0';
	cls.localServers[i].netType = from.type;
	cls.localServers[i].allowAnonymous = 0;
	cls.localServers[i].punkbuster = 0;

	Q_strncpyz( info, MSG_ReadString( msg ), MAX_INFO_STRING );
	if ( strlen( info ) ) {
		if ( info[strlen( info ) - 1] != '\n' ) {
			strncat( info, "\n", sizeof( info ) );
		}
		Com_Printf( "%s: %s", NET_AdrToString( from ), info );
	}
}

void CL_UpdateInfoPacket( netadr_t from ) {
	if ( cls.autoupdateServer.type == NA_BAD ) {
		Com_DPrintf( "CL_UpdateInfoPacket:  Auto-Updater has bad address\n" );
		return;
	}

	Com_DPrintf( "Auto-Updater resolved to %i.%i.%i.%i:%i\n",
				 cls.autoupdateServer.ip[0],
				 cls.autoupdateServer.ip[1],
				 cls.autoupdateServer.ip[2],
				 cls.autoupdateServer.ip[3],
				 BigShort( cls.autoupdateServer.port ) );

	if ( !NET_CompareAdr( from, cls.autoupdateServer ) ) {
		Com_DPrintf( "CL_UpdateInfoPacket:  Received packet from %i.%i.%i.%i:%i\n",
					 from.ip[0], from.ip[1], from.ip[2], from.ip[3],
					 BigShort( from.port ) );
		return;
	}

	Cvar_Set( "cl_updateavailable", Cmd_Argv( 1 ) );

	if ( cl_updateavailable->string
		 && !Q_stricmp( cl_updateavailable->string, "1" ) ) {
		Cvar_Set( "cl_updatefiles", Cmd_Argv( 2 ) );
		Cvar_Set( "cl_updateversion", Cmd_Argv( 3 ) );
		Cvar_Set( "cl_updateoldversion", "1.5" );
	}
}

serverStatus_t *CL_GetServerStatus( netadr_t from ) {
	int i, oldest, oldestTime;

	/* an existing request for this address */
	for ( i = 0; i < MAX_SERVERSTATUSREQUESTS; i++ ) {
		if ( NET_CompareAdr( from, cl_serverStatusList[i].address ) ) {
			return &cl_serverStatusList[i];
		}
	}

	/* a slot whose reply has already been retrieved */
	for ( i = 0; i < MAX_SERVERSTATUSREQUESTS; i++ ) {
		if ( cl_serverStatusList[i].retrieved ) {
			return &cl_serverStatusList[i];
		}
	}

	/* otherwise recycle the oldest request */
	oldest = -1;
	oldestTime = 0;
	for ( i = 0; i < MAX_SERVERSTATUSREQUESTS; i++ ) {
		if ( oldest == -1 || cl_serverStatusList[i].startTime < oldestTime ) {
			oldest = i;
			oldestTime = cl_serverStatusList[i].startTime;
		}
	}

	if ( oldest != -1 ) {
		return &cl_serverStatusList[oldest];
	}

	serverStatusCount++;
	return &cl_serverStatusList[serverStatusCount & ( MAX_SERVERSTATUSREQUESTS - 1 )];
}

qboolean CL_ServerStatus( char *serverAddress, char *serverStatusString, int maxLen ) {
	int i;
	netadr_t to;
	serverStatus_t *serverStatus;

	if ( !serverAddress ) {
		for ( i = 0; i < MAX_SERVERSTATUSREQUESTS; i++ ) {
			cl_serverStatusList[i].address.port = 0;
			cl_serverStatusList[i].retrieved = qtrue;
		}
		return qfalse;
	}
	if ( !NET_StringToAdr( serverAddress, &to ) ) {
		return qfalse;
	}
	serverStatus = CL_GetServerStatus( to );
	if ( !serverStatusString ) {
		serverStatus->retrieved = qtrue;
		return qfalse;
	}

	if ( NET_CompareAdr( to, serverStatus->address ) ) {
		if ( !serverStatus->pending ) {
			Q_strncpyz( serverStatusString, serverStatus->string, maxLen );
			serverStatus->retrieved = qtrue;
			serverStatus->startTime = 0;
			return qtrue;
		} else if ( serverStatus->startTime
				  < Sys_Milliseconds() - cl_serverStatusResendTime->integer ) {
			serverStatus->print = qfalse;
			serverStatus->pending = qtrue;
			serverStatus->retrieved = qfalse;
			serverStatus->time = 0;
			serverStatus->startTime = Sys_Milliseconds();
			NET_OutOfBandPrint( NS_CLIENT, to, "getstatus" );
			return qfalse;
		}
	} else if ( serverStatus->retrieved ) {
		serverStatus->address = to;
		serverStatus->print = qfalse;
		serverStatus->pending = qtrue;
		serverStatus->retrieved = qfalse;
		serverStatus->startTime = Sys_Milliseconds();
		serverStatus->time = 0;
		NET_OutOfBandPrint( NS_CLIENT, to, "getstatus" );
		return qfalse;
	}
	return qfalse;
}

void CL_ServerStatusResponse( netadr_t from, void *msg ) {
	serverStatus_t *serverStatus;
	char *s;
	char info[MAX_INFO_STRING];
	int  i, len;
	int  playerNum;

	serverStatus = NULL;
	for ( i = 0; i < MAX_SERVERSTATUSREQUESTS; i++ ) {
		if ( NET_CompareAdr( from, cl_serverStatusList[i].address ) ) {
			serverStatus = &cl_serverStatusList[i];
			break;
		}
	}
	if ( !serverStatus ) {
		return;
	}

	s = MSG_ReadStringLine( (msg_t *)msg );
	Com_sprintf( serverStatus->string, sizeof( serverStatus->string ), "%s", s );

	/* the server cvars, printed as key/value pairs (two columns per line) */
	if ( serverStatus->print ) {
		Com_Printf( "Server settings:\n" );
		while ( *s ) {
			int col;
			for ( col = 0; col < 2 && *s; col++ ) {
				if ( *s == '\\' ) {
					s++;
				}
				len = 0;
				while ( *s ) {
					info[len++] = *s;
					if ( len >= MAX_INFO_STRING - 1 ) {
						break;
					}
					s++;
					if ( *s == '\\' ) {
						break;
					}
				}
				info[len] = '\0';
				if ( col ) {
					Com_Printf( "%s\n", info );
				} else {
					Com_Printf( "%-24s", info );
				}
			}
		}
	}

	len = strlen( serverStatus->string );
	Com_sprintf( &serverStatus->string[len], sizeof( serverStatus->string ) - len, "\\" );

	if ( serverStatus->print ) {
		Com_Printf( "\nPlayers:\n" );
		Com_Printf( "num: score: ping: name:\n" );
	}

	playerNum = 0;
	s = MSG_ReadStringLine( (msg_t *)msg );
	while ( *s ) {
		len = strlen( serverStatus->string );
		Com_sprintf( &serverStatus->string[len], sizeof( serverStatus->string ) - len, "\\%s", s );
		if ( serverStatus->print ) {
			int score, ping;
			char *sp;
			const char *name;

			score = ping = 0;
			sscanf( s, "%d %d", &score, &ping );
			sp = strchr( s, ' ' );
			if ( sp && ( sp = strchr( sp + 1, ' ' ) ) != NULL ) {
				name = sp + 1;
			} else {
				name = "unknown";
			}
			Com_Printf( "%-2d   %-3d    %-3d   %s\n", playerNum, score, ping, name );
		}
		s = MSG_ReadStringLine( (msg_t *)msg );
		playerNum++;
	}

	len = strlen( serverStatus->string );
	Com_sprintf( &serverStatus->string[len], sizeof( serverStatus->string ) - len, "\\" );

	serverStatus->time = Sys_Milliseconds();
	serverStatus->address = from;
	serverStatus->pending = qfalse;
	if ( serverStatus->print ) {
		serverStatus->retrieved = qtrue;
	}
}

void CL_LocalServers_f( void ) {
	char *message;
	int i, j, len;
	struct { netadr_t to, packet; } addresses;

	Com_Printf( "Scanning for servers on the local network...\n" );

	cls.numlocalservers = 0;
	cls.pingUpdateSource = AS_LOCAL;

	for ( i = 0; i < MAX_OTHER_SERVERS; i++ ) {
		int b = cls.localServers[i].dirty;
		Com_Memset( &cls.localServers[i], 0, sizeof( cls.localServers[i] ) );
		cls.localServers[i].dirty = b;
	}
	Com_Memset( &addresses.to, 0, sizeof( addresses.to ) );

	message = "\377\377\377\377getinfo xxx";

	for ( i = 0; i < 2; i++ ) {
		for ( j = 0; j < NUM_SERVER_PORTS; j++ ) {
			addresses.to.port = BigShort( (short)( PORT_SERVER + j ) );
			addresses.to.type = NA_BROADCAST;

			len = strlen( message );
			memcpy( &addresses.packet, &addresses.to, sizeof( addresses.packet ) );
			NetProf_PrepProfiling( &clc.pProf );
			NET_SendPacket( NS_CLIENT, len, message, addresses.packet );
			if ( net_profile->integer ) {
				NetProf_PrepProfiling( &clc.pProf );
				NetProf_AddPacket( &clc.pProf->send, len, qfalse );
			}
		}
	}
}

void CL_GlobalServers_f( void ) {
	netadr_t to;
	char     command[1024];
	char     *cmd;
	int      i;
	int      count;

	if ( Cmd_Argc() < 3 ) {
		Com_Printf( "usage: globalservers <master# 0-1> <protocol> [keywords]\n" );
		return;
	}

	/* a server that misses MAX_SERVER_REQUESTS requests is dropped from the cache */
	for ( i = 0; i < cls.numglobalservers; i++ ) {
		if ( !++cls.globalServers[i].requestCount ) {
			cls.globalServers[i].requestCount = 255;
		}
	}

	Com_Printf( "Requesting servers from the master...\n" );

	NET_StringToAdr( "codmaster.activision.com", &to );
	cls.waitglobalserverresponse = qtrue;
	cls.pingUpdateSource = AS_GLOBAL;
	to.type = NA_IP;
	to.port = BigShort( 20510 );

	sprintf( command, "getservers %s", Cmd_Argv( 2 ) );
	cmd = command + strlen( command );

	count = Cmd_Argc();
	for ( i = 3; i < count; i++ ) {
		cmd += sprintf( cmd, " %s", Cmd_Argv( i ) );
	}

	if ( Cvar_VariableValue( "fs_restrict" ) != 0.0f ) {
		sprintf( cmd, " demo" );
	}

	NET_OutOfBandPrint( NS_SERVER, to, command );
}

void CL_GetPing( int n, char *buf, int buflen, int *pingtime ) {
	const char *str;
	int time;
	int maxPing;

	if ( !cl_pinglist[n].adr.port ) {
		buf[0] = '\0';
		*pingtime = 0;
		return;
	}

	str = NET_AdrToString( cl_pinglist[n].adr );
	Q_strncpyz( buf, str, buflen );

	time = cl_pinglist[n].time;
	if ( !time ) {
		time = Sys_Milliseconds() - cl_pinglist[n].start;
		maxPing = Cvar_VariableIntegerValue( "cl_maxPing" );
		if ( maxPing < 100 ) {
			maxPing = 100;
		}
		if ( time < maxPing ) {
			time = 0;
		}
	}

	CL_SetServerInfoByAddress( cl_pinglist[n].adr, cl_pinglist[n].info,
							   cl_pinglist[n].time );

	*pingtime = time;
}

void CL_UpdateServerInfo( int n ) {
	if ( !cl_pinglist[n].adr.port ) {
		return;
	}

	CL_SetServerInfoByAddress( cl_pinglist[n].adr, cl_pinglist[n].info,
							   cl_pinglist[n].time );
}

void CL_GetPingInfo( int n, char *buf, int buflen ) {
	if ( !cl_pinglist[n].adr.port ) {
		if ( buflen ) {
			buf[0] = '\0';
		}
		return;
	}

	Q_strncpyz( buf, cl_pinglist[n].info, buflen );
}

void CL_ClearPing( int n ) {
	if ( n < 0 || n >= MAX_PINGREQUESTS ) {
		return;
	}

	cl_pinglist[n].adr.port = 0;
}

int CL_GetPingQueueCount() {
	int i;
	int count;
	ping_t *pingptr;

	count = 0;
	pingptr = cl_pinglist;

	for ( i = 0; i < MAX_PINGREQUESTS; i++, pingptr++ ) {
		if ( pingptr->adr.port )
			count++;
	}
	return count;
}

ping_t *CL_GetFreePing( void ) {
	ping_t *ping;
	ping_t *oldest;
	int     i, time, oldestTime;
	int     msec;

	msec = Sys_Milliseconds();

	ping = cl_pinglist;
	for ( i = 0; i < MAX_PINGREQUESTS; i++, ping++ ) {
		/* an unused slot, or one whose reply has arrived, or that has waited too long */
		if ( ping->adr.port ) {
			if ( !ping->time ) {
				if ( msec - ping->start < 500 ) {
					continue;
				}
			} else if ( ping->time < 500 ) {
				continue;
			}
		}

		ping->adr.port = 0;
		return ping;
	}

	/* all slots busy: recycle the one that has been outstanding longest */
	ping = cl_pinglist;
	oldest = cl_pinglist;
	oldestTime = (int)0x80000000;
	for ( i = 0; i < MAX_PINGREQUESTS; i++, ping++ ) {
		time = msec - ping->start;
		if ( time > oldestTime ) {
			oldestTime = time;
			oldest = ping;
		}
	}

	return oldest;
}

void CL_Ping_f( void ) {
	netadr_t adr;
	ping_t   *ping;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "usage: ping [server]\n" );
		return;
	}

	memset( &adr, 0, sizeof( adr ) );
	if ( !NET_StringToAdr( Cmd_Argv( 1 ), &adr ) ) {
		return;
	}

	ping = CL_GetFreePing();
	memcpy( &ping->adr, &adr, sizeof( netadr_t ) );
	ping->start = Sys_Milliseconds();
	ping->time = 0;

	CL_SetServerInfoByAddress( ping->adr, NULL, 0 );
	NET_OutOfBandPrint( NS_CLIENT, adr, "getinfo xxx" );
}

qboolean CL_UpdateDirtyPings_f( int source ) {
	int slots, i;
	char buff[MAX_STRING_CHARS];
	int pingTime;
	int max;
	qboolean status = qfalse;

	if ( cls.state != CA_DISCONNECTED ) {
		return qfalse;
	}

	if ( source < AS_LOCAL || source > AS_FAVORITES ) {
		return qfalse;
	}

	cls.pingUpdateSource = source;

	slots = CL_GetPingQueueCount();
	if ( slots < MAX_PINGREQUESTS ) {
		serverInfo_t *server = NULL;

		max = ( source == AS_GLOBAL ) ? MAX_GLOBAL_SERVERS : MAX_OTHER_SERVERS;
		switch ( source ) {
		case AS_LOCAL:
			server = &cls.localServers[0];
			max = cls.numlocalservers;
			break;
		case AS_GLOBAL:
			server = &cls.globalServers[0];
			max = cls.numglobalservers;
			break;
		case AS_FAVORITES:
			server = &cls.favoriteServers[0];
			max = cls.numfavoriteservers;
			break;
		}
		for ( i = 0; i < max; i++ ) {
			if ( server[i].dirty ) {
				if ( server[i].ping == -1 ) {
					int j;

					if ( slots >= MAX_PINGREQUESTS ) {
						break;
					}
					for ( j = 0; j < MAX_PINGREQUESTS; j++ ) {
						if ( !cl_pinglist[j].adr.port ) {
							continue;
						}
						if ( NET_CompareAdr( cl_pinglist[j].adr, server[i].adr ) ) {
							break;
						}
					}
					if ( j >= MAX_PINGREQUESTS ) {
						status = qtrue;
						for ( j = 0; j < MAX_PINGREQUESTS; j++ ) {
							if ( !cl_pinglist[j].adr.port ) {
								break;
							}
						}
						memcpy( &cl_pinglist[j].adr, &server[i].adr,
									sizeof( netadr_t ) );
						cl_pinglist[j].start = Sys_Milliseconds();
						cl_pinglist[j].time = 0;
						NET_OutOfBandPrint( NS_CLIENT, cl_pinglist[j].adr,
											"getinfo xxx" );
						slots++;
					}
				}
			}
		}
	}

	if ( slots ) {
		status = qtrue;
	}
	for ( i = 0; i < MAX_PINGREQUESTS; i++ ) {
		if ( !cl_pinglist[i].adr.port ) {
			continue;
		}
		CL_GetPing( i, buff, MAX_STRING_CHARS, &pingTime );
		if ( pingTime != 0 ) {
			CL_ClearPing( i );
			status = qtrue;
		}
	}

	return status;
}

void CL_ServerStatus_f( void ) {
	netadr_t to;
	const char *server;
	serverStatus_t *serverStatus;

	Com_Memset( &to, 0, sizeof( to ) );

	if ( Cmd_Argc() != 2 ) { if ( cls.state != CA_ACTIVE || clc.demoplaying ) { Com_Printf( "Not connected to a server.\n" ); Com_Printf( "Usage: serverstatus [server]\n" ); return; } server=cls.servername; } else server=Cmd_Argv( 1 );

	if ( !NET_StringToAdr( server, &to ) ) {
		return;
	}

	NET_OutOfBandPrint( NS_CLIENT, to, "getstatus" );

	serverStatus = CL_GetServerStatus( to );
	serverStatus->address = to;
	serverStatus->print = qtrue;
	serverStatus->pending = qtrue;
}

void CL_ShowIP_f( void ) {
	Sys_ShowIP();
}

char *CL_GetServerIPAddress( void ) {
	char *s = (char *)cl_serverIPAddress;

	if ( cls.state < CA_CONNECTED ) {
		memset( s, 0, 128 );
		return s;
	}

	Com_sprintf( s, 128, "%i.%i.%i.%i:%i",
				 ( (netadr_t *)clc.serverAddress )->ip[0],
				 ( (netadr_t *)clc.serverAddress )->ip[1],
				 ( (netadr_t *)clc.serverAddress )->ip[2],
				 ( (netadr_t *)clc.serverAddress )->ip[3],
				 BigShort( ( (netadr_t *)clc.serverAddress )->port ) );
	return s;
}

qboolean CL_CDKeyValidate( const char *key, const char *checksum ) {
	unsigned int crc;
	int i, bit;
	char chs[8];

	crc = 0;
	for ( i = 0; i < 16; i++ ) {
		crc ^= key[i];
		for ( bit = 8; bit > 0; bit-- ) {
			if ( crc & 1 ) {
				crc = ( crc ^ 0x14002 ) >> 1;
			} else {
				crc >>= 1;
			}
		}
	}

	sprintf( chs, "%04x", crc );

	if ( checksum && !Q_stricmpn( chs, checksum, 4 ) ) {
		return qtrue;
	}

	if ( !checksum ) {
		return qtrue;
	}

	return qfalse;
}

void CL_SetupForNewServerMap( const char *mapname, const char *gametype ) {
	Com_Printf( "Server changing map %s, gametype %s\n", mapname, gametype );
	Cvar_Set( "cl_serverloadmap", mapname );
	Cvar_Set( "cl_serverloadgametype", gametype );
	Cvar_Set( "cl_serverloadwaiting", "0" );
}

void CL_AddDebugString( const float *origin, const float *color, float scale,
                        const char *text, int fromServer ) {
	trDebugString_t *rec;

	if ( !cls.rendererStarted ) {
		return;
	}

	cls.debug.maxStrings = 256;
	if ( cls.debug.numStrings + 1 > 256 ) {
		return;
	}

	if ( !cls.debug.strings ) {
		cls.debug.strings = Z_MallocInternal( 0x8000 );
		cls.debug.stringFromServer = Z_MallocInternal( cls.debug.maxStrings );
		cls.debug.numStrings = 0;
	}

	rec = &cls.debug.strings[cls.debug.numStrings];

	rec->xyz[0] = origin[0];
	rec->xyz[1] = origin[1];
	rec->xyz[2] = origin[2];

	rec->color[0] = color[0];
	rec->color[1] = color[1];
	rec->color[2] = color[2];
	rec->color[3] = color[3];

	rec->scale = scale;

	strncpy( rec->text, text, sizeof( rec->text ) - 1 );
	rec->text[sizeof( rec->text ) - 1] = 0;

	cls.debug.stringFromServer[cls.debug.numStrings] = (byte)fromServer;
	++cls.debug.numStrings;
}

void CL_AddDebugLine( const float *start, const float *end, const float *color,
                      int depthTest, int duration, int fromServer ) {
	int index;
	trDebugLine_t *line;

	if ( !cls.rendererStarted ) {
		return;
	}

	index = cls.debug.numLines;
	cls.debug.maxLines = 4096;
	if ( index + 1 > 4096 ) {
		return;
	}

	if ( !cls.debug.lines ) {
		cls.debug.lines = Z_MallocInternal( 0x2C000 );
		cls.debug.lineFromServer = Z_MallocInternal( cls.debug.maxLines );
		cls.debug.lineDuration = Z_MallocInternal( cls.debug.maxLines * sizeof( int ) );
		index = 0;
		cls.debug.numLines = 0;
	}

	line = &cls.debug.lines[index];

	VectorCopy( start, line->start );
	VectorCopy( end, line->end );

	line->color[0] = color[0];
	line->color[1] = color[1];
	line->color[2] = color[2];
	line->color[3] = color[3];

	line->depthTest = (qboolean)depthTest;

	cls.debug.lineFromServer[cls.debug.numLines] = (byte)fromServer;
	cls.debug.lineDuration[cls.debug.numLines] = duration;
	++cls.debug.numLines;
}

void CL_FlushDebugData( int fromServer ) {
	int i;

	if ( !cls.rendererStarted ) {
		return;
	}

	if ( cls.debug.strings ) {
		for ( i = 0; i < cls.debug.numStrings; ) {
			if ( cls.debug.stringFromServer[i] == fromServer ) {
				--cls.debug.numStrings;
				cls.debug.stringFromServer[i] =
					cls.debug.stringFromServer[cls.debug.numStrings];
				memcpy( &cls.debug.strings[i],
						&cls.debug.strings[cls.debug.numStrings], sizeof( trDebugString_t ) );
			} else {
				++i;
			}
		}
		re.LocateDebugStrings( cls.debug.strings, cls.debug.numStrings );
	}

	if ( cls.debug.lines ) {
		for ( i = 0; i < cls.debug.numLines; ) {
			if ( cls.debug.lineFromServer[i] == fromServer
				&& --cls.debug.lineDuration[i] <= 0 ) {
				--cls.debug.numLines;
				cls.debug.lineFromServer[i] =
					cls.debug.lineFromServer[cls.debug.numLines];
				cls.debug.lineDuration[i] =
					cls.debug.lineDuration[cls.debug.numLines];
				memcpy( &cls.debug.lines[i],
						&cls.debug.lines[cls.debug.numLines], sizeof( trDebugLine_t ) );
			} else {
				++i;
			}
		}
		re.LocateDebugLines( cls.debug.lines, cls.debug.numLines );
	}
}

void CL_UpdateDebugData() {
	if ( cls.rendererStarted ) {
		if ( cls.debug.strings )
			re.LocateDebugStrings( cls.debug.strings, cls.debug.numStrings );
		if ( cls.debug.lines )
			re.LocateDebugLines( cls.debug.lines, cls.debug.numLines );
	}
}

void CL_ShutdownDebugData( void ) {
	if ( cls.debug.lines ) {
		Z_FreeInternal( cls.debug.lines );
		cls.debug.lines = 0;
	}
	if ( cls.debug.lineFromServer ) {
		Z_FreeInternal( cls.debug.lineFromServer );
		cls.debug.lineFromServer = 0;
	}
	if ( cls.debug.lineDuration ) {
		Z_FreeInternal( cls.debug.lineDuration );
		cls.debug.lineDuration = 0;
	}
	if ( cls.debug.strings ) {
		Z_FreeInternal( cls.debug.strings );
		cls.debug.strings = 0;
	}
	if ( cls.debug.stringFromServer ) {
		Z_FreeInternal( cls.debug.stringFromServer );
		cls.debug.stringFromServer = 0;
	}
	memset( &cls.debug, 0, sizeof( cls.debug ) );
}

void CL_ForwardCommandToServer( const char *string ) {
	const char *cmd;

	cmd = Cmd_Argv( 0 );

	if ( cmd[0] == '-' ) {
		return;
	}

	if ( clc.demoplaying || cls.state < CA_CONNECTED || cmd[0] == '+' ) {
		Com_Printf( "Unknown command \"%s\"\n", cmd );
		return;
	}

	if ( Cmd_Argc() > 1 ) {
		CL_AddReliableCommand( string );
	} else {
		CL_AddReliableCommand( cmd );
	}
}

void CL_PacketEvent( netadr_t from, msg_t *msg, int time ) {
	int headerBytes;

	if ( msg->cursize >= 4 && *(int *)msg->data == -1 ) {
		CL_ConnectionlessPacket( from, msg, time );
		return;
	}

	if ( cls.state < CA_CONNECTED ) {
		return;
	}

	if ( msg->cursize < 4 ) {
		Com_Printf( "%s: Runt packet\n", NET_AdrToString( from ) );
		return;
	}

	if ( !NET_CompareAdr( from, clc.netchan.remoteAddress ) ) {
		Com_DPrintf( "%s:sequenced packet without connection\n",
		             NET_AdrToString( from ) );
		return;
	}

	clc.lastPacketTime = cls.realRealtime;

	if ( !Netchan_Process( &clc.netchan, msg ) ) {
		return;
	}

	headerBytes = msg->readcount;

	clc.serverMessageSequence = LittleLong( *(int *)msg->data );
	clc.reliableAcknowledge = MSG_ReadLong( msg );
	if ( clc.reliableAcknowledge < clc.reliableSequence - 64 ) {
		clc.reliableAcknowledge = clc.reliableSequence;
		return;
	}

	CL_Netchan_Decode( msg->data + msg->readcount,
	                   msg->cursize - msg->readcount );
	CL_ParseServerMessage( msg );

	if ( clc.demorecording && !clc.demowaiting ) {
		CL_WriteDemoMessage( msg, headerBytes );
	}
}

void CL_Frame( int msec, int realMsec ) {
	extern void CL_SendCmd( void );
	extern void CL_SetCGameTime( void );
	extern void MSS_Update( void );
	extern void Con_RunConsole( void );

	if ( !com_cl_running->integer ) {
		return;
	}

	if ( cls.state == CA_ACTIVE && *cl_executeString->string ) {
		Cmd_ExecuteString( cl_executeString->string );
		Cvar_Set( "cl_executeString", "" );
	}

	CL_UpdateColor();

	XAnimSetUser( 0 );

	if ( cls.cddialog ) {
		cls.cddialog = 0;
		VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_NEED_CD );
	} else if ( cls.state == CA_DISCONNECTED
	         && !( cls.keyCatchers & KEYCATCH_UI )
	         && !com_sv_running->integer ) {
		MSS_StopSounds( 0 );
		VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
	}

	if ( cl_avidemo->integer && msec ) {
		if ( cls.state == CA_ACTIVE || cl_forceavidemo->integer ) {
			Cbuf_ExecuteText( EXEC_NOW, "screenshot silent\n" );
		}
		msec = (int) ( (float)( (float)1000.0f / cl_avidemo->integer ) * com_timescale->value );
		if ( !msec ) {
			msec = 1;
		}
	}

	CL_MakeMonkeyDoLaundry();

	cls.realFrametime = realMsec;
	cls.frametime = msec;
	cls.realRealtime += cls.realFrametime;
	cls.realtime += cls.frametime;

	if ( ((cvar_t *)cl_timegraph)->integer ) {
		SCR_DebugGraph( realMsec * 0.25f, 0 );
	}

	CL_CheckUserinfo();
	CL_CheckTimeout();

	/* a www download may go on after the server disconnected us */
	if ( ( cls.state == CA_CONNECTED && clc.wwwDlInProgress ) || cls.wwwDlDisconnected ) {
		CL_WWWDownload();
	}

	CL_SendCmd();
	CL_CheckForResend();
	CL_SetCGameTime();
	CL_UpdateInGameState();

	SCR_UpdateScreen();

	MSS_Update();

	SCR_RunCinematic();

	Con_RunConsole();

	cls.framecount++;
}

void CL_Init( void ) {
	Com_Printf( "----- Client Initialization -----\n" );

	Con_Init();
	CL_ClearState();
	cls.state = CA_DISCONNECTED;
	cls.realtime = 0;
	cls.realRealtime = 0;

	CL_InitInput();

	cl_noprint = Cvar_Get( "cl_noprint", "0", 0 );
	cl_timeout = Cvar_Get( "cl_timeout", "200", 0 );
	cl_timeNudge = Cvar_Get( "cl_timeNudge", "0", CVAR_TEMP );
	cl_shownet = Cvar_Get( "cl_shownet", "0", CVAR_TEMP );
	cl_shownuments = Cvar_Get( "cl_shownuments", "0", CVAR_TEMP );
	cl_visibleClients = Cvar_Get( "cl_visibleClients", "0", CVAR_TEMP );
	cl_showServerCommands = Cvar_Get( "cl_showServerCommands", "0", 0 );
	cl_showSend = Cvar_Get( "cl_showSend", "0", CVAR_TEMP );
	cl_showTimeDelta = Cvar_Get( "cl_showTimeDelta", "0", CVAR_TEMP );
	cl_freezeDemo = Cvar_Get( "cl_freezeDemo", "0", CVAR_TEMP );
	rcon_client_password = Cvar_Get( "rconPassword", "", CVAR_TEMP );
	cl_activeAction = Cvar_Get( "activeAction", "", CVAR_TEMP );
	cl_timedemo = Cvar_Get( "timedemo", "0", 0 );
	cl_avidemo = Cvar_Get( "cl_avidemo", "0", 0 );
	cl_forceavidemo = Cvar_Get( "cl_forceavidemo", "0", 0 );
	rconAddress = Cvar_Get( "rconAddress", "", 0 );
	cl_yawspeed = Cvar_Get( "cl_yawspeed", "140", CVAR_ARCHIVE );
	cl_pitchspeed = Cvar_Get( "cl_pitchspeed", "140", CVAR_ARCHIVE );
	cl_anglespeedkey = Cvar_Get( "cl_anglespeedkey", "1.5", 0 );
	cl_maxpackets = Cvar_Get( "cl_maxpackets", "30", CVAR_ARCHIVE );
	cl_packetdup = Cvar_Get( "cl_packetdup", "1", CVAR_ARCHIVE );
	cl_run = Cvar_Get( "cl_run", "1", CVAR_TEMP );
	cl_stance = Cvar_Get( "cl_stance", "0", CVAR_TEMP );
	cl_stanceTemp = Cvar_Get( "cl_stanceTemp", "0", CVAR_TEMP );
	cl_goStandJumpTime = Cvar_Get( "cl_goStandJumpTime", "0", CVAR_ARCHIVE );
	cl_sensitivity = Cvar_Get( "sensitivity", "5", CVAR_ARCHIVE );
	cl_mouseAccel = Cvar_Get( "cl_mouseAccel", "0", CVAR_ARCHIVE );
	cl_freelook = Cvar_Get( "cl_freelook", "1", CVAR_ARCHIVE );
	cl_showMouseRate = Cvar_Get( "cl_showmouserate", "0", 0 );
	cl_allowDownload = Cvar_Get( "cl_allowDownload", "0", CVAR_ARCHIVE );
	cl_wwwDownload = Cvar_Get( "cl_wwwDownload", "1", CVAR_ARCHIVE | CVAR_USERINFO );
	cl_conXOffset = Cvar_Get( "cl_conXOffset", "0", 0 );
	cl_inGameVideo = Cvar_Get( "r_inGameVideo", "1", CVAR_ARCHIVE );
	cl_serverStatusResendTime = Cvar_Get( "cl_serverStatusResendTime", "750", 0 );
	cl_viewPitchCompensate = Cvar_Get( "cl_viewPitchCompensate", "0", CVAR_ROM );
	cl_viewYawCompensate = Cvar_Get( "cl_viewYawCompensate", "0", CVAR_ROM );
	cl_bypassMouseInput = Cvar_Get( "cl_bypassMouseInput", "0", 0 );
	m_pitch = Cvar_Get( "m_pitch", "0.022", CVAR_ARCHIVE );
	m_yaw = Cvar_Get( "m_yaw", "0.022", CVAR_ARCHIVE );
	m_forward = Cvar_Get( "m_forward", "0.25", CVAR_ARCHIVE );
	m_side = Cvar_Get( "m_side", "0.25", CVAR_ARCHIVE );
	m_filter = Cvar_Get( "m_filter", "0", CVAR_ARCHIVE );
	cl_motdString = Cvar_Get( "cl_motdString", "", CVAR_ROM );
	cl_ingame = Cvar_Get( "cl_ingame", "0", CVAR_ROM );
	Cvar_Get( "cl_maxPing", "800", CVAR_ARCHIVE );

	Cvar_Get( "cg_drawCompass", "1", CVAR_ARCHIVE );
	Cvar_Get( "cg_drawNotifyText", "1", CVAR_ARCHIVE );
	Cvar_Get( "cg_descriptiveText", "1", CVAR_ARCHIVE );
	Cvar_Get( "cg_drawTeamOverlay", "2", CVAR_ARCHIVE );
	Cvar_Get( "cg_drawGun", "1", CVAR_ARCHIVE );
	Cvar_Get( "cg_cursorHints", "4", CVAR_ARCHIVE );
	Cvar_Get( "cg_voiceSpriteTime", "6000", CVAR_ARCHIVE );
	Cvar_Get( "cg_teamChatsOnly", "0", CVAR_ARCHIVE );
	Cvar_Get( "cg_noVoiceChats", "0", CVAR_ARCHIVE );
	Cvar_Get( "cg_noVoiceText", "0", CVAR_ARCHIVE );
	Cvar_Get( "cg_crosshairSize", "48", CVAR_ARCHIVE );
	Cvar_Get( "cg_drawCrosshair", "1", CVAR_ARCHIVE );

	Cvar_Get( "name", "Unknown Soldier", CVAR_ARCHIVE | CVAR_USERINFO );
	Cvar_Get( "rate", "5000", CVAR_ARCHIVE | CVAR_USERINFO );
	Cvar_Get( "snaps", "20", CVAR_ARCHIVE | CVAR_USERINFO );
	Cvar_Get( "model", "", CVAR_ARCHIVE | CVAR_USERINFO );
	Cvar_Get( "head", "", CVAR_ARCHIVE | CVAR_USERINFO );
	Cvar_Get( "handicap", "100", CVAR_ARCHIVE | CVAR_USERINFO );
	Cvar_Get( "cl_anonymous", "0", CVAR_ARCHIVE | CVAR_USERINFO );
	Cvar_Get( "cl_guid", "unknown", CVAR_USERINFO | CVAR_ROM );
	Cvar_Get( "cl_punkbuster", "0", CVAR_ARCHIVE | CVAR_USERINFO | CVAR_ROM );
	Cvar_Get( "password", "", CVAR_USERINFO );
	Cvar_Get( "cg_predictItems", "1", CVAR_ARCHIVE | CVAR_USERINFO );
	Cvar_Get( "cg_viewsize", "100", CVAR_ARCHIVE );

	cl_waitForFire = Cvar_Get( "cl_waitForFire", "0", CVAR_ROM );

	fx_enable = Cvar_Get( "fx_enable", "1", CVAR_CHEAT );
	fx_draw = Cvar_Get( "fx_draw", "1", CVAR_CHEAT );
	fx_cull = Cvar_Get( "fx_cull", "1", 0 );
	fx_freeze = Cvar_Get( "fx_freeze", "0", CVAR_CHEAT );
	fx_debug = Cvar_Get( "fx_debug", "0", CVAR_CHEAT );
	fx_debugBolt = Cvar_Get( "fx_debugBolt", "0", CVAR_CHEAT );
	fx_count = Cvar_Get( "fx_count", "0", CVAR_CHEAT );

	cl_updateavailable = Cvar_Get( "cl_updateavailable", "0", CVAR_ROM );
	cl_updatefiles = Cvar_Get( "cl_updatefiles", "", CVAR_ROM );
	cl_updateoldversion = Cvar_Get( "cl_updateoldversion", "", CVAR_ROM );
	cl_updateversion = Cvar_Get( "cl_updateversion", "", CVAR_ROM );

	cl_serverloadmap = Cvar_Get( "cl_serverloadmap", "", CVAR_ROM );
	cl_serverloadgametype = Cvar_Get( "cl_serverloadgametype", "", CVAR_ROM );
	cl_serverloadwaiting = Cvar_Get( "cl_serverloadwaiting", "0", CVAR_ROM );

	cl_executeString = Cvar_Get( "cl_executeString", "", 0 );

	strncpy( cls.autoupdateServerNames[0], "au2cod1.activision.com", 63 ); cls.autoupdateServerNames[0][63] = 0;
	strncpy( cls.autoupdateServerNames[1], "au2cod2.activision.com", 63 ); cls.autoupdateServerNames[1][63] = 0;
	strncpy( cls.autoupdateServerNames[2], "au2cod3.activision.com", 63 ); cls.autoupdateServerNames[2][63] = 0;
	strncpy( cls.autoupdateServerNames[3], "au2cod4.activision.com", 63 ); cls.autoupdateServerNames[3][63] = 0;
	strncpy( cls.autoupdateServerNames[4], "au2cod5.activision.com", 63 ); cls.autoupdateServerNames[4][63] = 0;

	Cmd_AddCommand( "cmd", CL_ForwardToServer_f );
	Cmd_AddCommand( "configstrings", CL_Configstrings_f );
	Cmd_AddCommand( "clientinfo", CL_Clientinfo_f );
	Cmd_AddCommand( "snd_restart", CL_Snd_Restart_f );
	Cmd_AddCommand( "vid_restart", CL_Vid_Restart_f );
	Cmd_AddCommand( "disconnect", CL_Disconnect_f );
	Cmd_AddCommand( "record", CL_Record_f );
	Cmd_AddCommand( "demo", CL_PlayDemo_f );
	Cmd_AddCommand( "cinematic", CL_PlayCinematic_f );
	Cmd_AddCommand( "logo", CL_PlayLogo_f );
	Cmd_AddCommand( "stoprecord", CL_StopRecord_f );
	Cmd_AddCommand( "connect", CL_Connect_f );
	Cmd_AddCommand( "reconnect", CL_Reconnect_f );
	Cmd_AddCommand( "localservers", CL_LocalServers_f );
	Cmd_AddCommand( "globalservers", CL_GlobalServers_f );
	Cmd_AddCommand( "rcon", CL_Rcon_f );
	Cmd_AddCommand( "setenv", CL_Setenv_f );
	Cmd_AddCommand( "ping", CL_Ping_f );
	Cmd_AddCommand( "serverstatus", CL_ServerStatus_f );
	Cmd_AddCommand( "showip", CL_ShowIP_f );
	Cmd_AddCommand( "fs_openedList", CL_OpenedPK3List_f );
	Cmd_AddCommand( "fs_referencedList", CL_ReferencedPK3List_f );
	Cmd_AddCommand( "updatehunkusage", CL_UpdateLevelHunkUsage );
	Cmd_AddCommand( "updatescreen", SCR_UpdateScreen_f );
	Cmd_AddCommand( "startSingleplayer", CL_startSingleplayer_f );
	Cmd_AddCommand( "setRecommended", CL_SetRecommended_f );
	Cmd_AddCommand( "cubemapShot", CL_CubeMapShot_f );
	Cmd_AddCommand( "localizeSoundAliasFiles", Com_WriteLocalizedSoundAliasFiles );

	autoupdateChecked = 0;
	autoupdateStarted = 0;
	Cvar_Get( "cl_noautoupdate", "0", CVAR_ROM );
	if ( !Cvar_VariableValue( "cl_noautoupdate" ) ) {
		CL_CheckAutoUpdate();
	}

	CL_InitRef();
	SCR_Init();
	Cbuf_Execute();
	Cvar_Set( "cl_running", "1" );

	Com_Printf( "----- Client Initialization Complete -----\n" );
}

void CL_Shutdown( void ) {
	static int recursive = 0;

	Com_Printf( "----- CL_Shutdown -----\n" );

	if ( recursive ) {
		printf( "recursive shutdown\n" );
		return;
	}
	recursive = 1;

	CL_ShutdownDebugData();

	/* tell the server we are going, so it doesn't have to time us out */
	CL_Disconnect( qtrue );

	CL_ShutdownCGame();
	MSS_Shutdown();
	CL_ShutdownRef();
	CL_ShutdownUI();
	CL_ShutdownInput();

	Cmd_RemoveCommand( "cmd" );
	Cmd_RemoveCommand( "configstrings" );
	Cmd_RemoveCommand( "clientinfo" );
	Cmd_RemoveCommand( "snd_restart" );
	Cmd_RemoveCommand( "vid_restart" );
	Cmd_RemoveCommand( "disconnect" );
	Cmd_RemoveCommand( "record" );
	Cmd_RemoveCommand( "demo" );
	Cmd_RemoveCommand( "cinematic" );
	Cmd_RemoveCommand( "stoprecord" );
	Cmd_RemoveCommand( "connect" );
	Cmd_RemoveCommand( "reconnect" );
	Cmd_RemoveCommand( "localservers" );
	Cmd_RemoveCommand( "globalservers" );
	Cmd_RemoveCommand( "rcon" );
	Cmd_RemoveCommand( "setenv" );
	Cmd_RemoveCommand( "ping" );
	Cmd_RemoveCommand( "serverstatus" );
	Cmd_RemoveCommand( "showip" );
	Cmd_RemoveCommand( "fs_openedList" );
	Cmd_RemoveCommand( "fs_referencedList" );
	Cmd_RemoveCommand( "updatehunkusage" );
	Cmd_RemoveCommand( "updatescreen" );
	Cmd_RemoveCommand( "SaveTranslations" );
	Cmd_RemoveCommand( "SaveNewTranslations" );
	Cmd_RemoveCommand( "LoadTranslations" );
	Cmd_RemoveCommand( "startSingleplayer" );
	Cmd_RemoveCommand( "buyNow" );
	Cmd_RemoveCommand( "singlePlayLink" );
	Cmd_RemoveCommand( "setRecommended" );
	Cmd_RemoveCommand( "cubemapShot" );

	Cvar_Set( "cl_running", "0" );

	recursive = 0;

	memset( &cls, 0, sizeof( cls ) );
	Com_Printf( "-----------------------\n" );
}
