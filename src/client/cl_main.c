// cl_main.c  -- client main loop

#include "../qcommon/qcommon.h"
#include "cl_local.h"
#include "cl_vm.h"
#include "../script/scr_local.h"
#include "../universal/com_sndalias.h"

vm_t    *cgvm;
cvar_t *cl_debugMove;
cvar_t *cl_nodelta;

cvar_t *cl_conXOffset;
cvar_t *cl_maxpackets;
cvar_t *cl_packetdup;
cvar_t *cl_serverloadwaiting;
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
cvar_t *cl_activeAction;
cvar_t *cl_avidemo;
cvar_t *cl_forceavidemo;
cvar_t *cl_freelook;
cvar_t *cl_freezeDemo;
cvar_t *cl_mouseAccel;
cvar_t *cl_noprint;
cvar_t *cl_sensitivity;
cvar_t *cl_showSend;
cvar_t *cl_showServerCommands;
cvar_t *cl_showTimeDelta;
cvar_t *cl_showMouseRate;
cvar_t *cl_timeNudge;
cvar_t *cl_testAnimWeight;
cvar_t *m_filter;
cvar_t *m_forward;
cvar_t *m_side;
cvar_t *m_yaw;
cvar_t *cl_timedemo;

clientConnection_t clc;
clientStatic_t cls;

/* functions exported by the renderer */
refexport_t re;

clientActive_t cl;


void CL_EndgameMenu( void ) {
	cls.endgamemenu = qtrue;
}

void CL_CDDialog( void ) {
	cls.cddialog = qtrue;
}

/*
======================
CL_AddReliableCommand

The given command will be transmitted to the server, and is gauranteed to
not have future usercmd_t executed before it is executed
======================
*/
void CL_AddReliableCommand( const char *cmd ) {
	// if we would be losing an old command that hasn't been acknowledged,
	// we must drop the connection
	if ( clc.reliableSequence - clc.reliableAcknowledge > MAX_RELIABLE_COMMANDS_SP ) {
		Com_Error( ERR_DROP, "EXE_ERR_CLIENT_CMD_OVERFLOW" );
	}
	clc.reliableSequence++;
	Q_strncpyz( clc.reliableCommands[ clc.reliableSequence & ( MAX_RELIABLE_COMMANDS_SP - 1 ) ], cmd,
				sizeof( clc.reliableCommands[0] ) );
}

/*
======================
CL_ChangeReliableCommand
======================
*/
void CL_ChangeReliableCommand( void ) {
	int index, l;

	index = clc.reliableSequence & ( MAX_RELIABLE_COMMANDS_SP - 1 );
	l = strlen( clc.reliableCommands[ index ] );
	if ( l >= MAX_STRING_CHARS - 1 ) {
		l = MAX_STRING_CHARS - 2;
	}
	clc.reliableCommands[ index ][ l ] = '\n';
	clc.reliableCommands[ index ][ l + 1 ] = '\0';
}

/*
======================
CL_MakeMonkeyDoLaundry
======================
*/
void CL_MakeMonkeyDoLaundry( void ) {
	if ( Sys_MonkeyShouldBeSpanked() && ( cls.framecount & 0xFF ) == 0 ) {
		if ( rand() * ( 1.0f / 32768.0f ) < 0.1 ) {
			CL_ChangeReliableCommand();
		}
	}
}

/*
=====================
CL_ShutdownAll
=====================
*/
void CL_ShutdownAll() {
	CL_ShutdownCGame();
	CL_ShutdownUI();
	if ( re.Shutdown )
		re.Shutdown( 0 );
	cls.uiStarted = 0;
	cls.rendererStarted = 0;
}

/*
=====================
CL_MapLoading

A local server is starting to load a map, so update the
screen to let the user know about it, then dump all client
memory on the hunk from cgame, ui, and renderer
=====================
*/
void CL_MapLoading( void ) {
	Con_Close();
	cls.keyCatchers = 0;

	Cvar_Set( "nextmap", "" );
	CL_Disconnect( qtrue );
	Q_strncpyz( cls.servername, "localhost", sizeof( cls.servername ) );
	cls.state = CA_LOADING;
	VM_Call( uivm, UI_DRAW_CONNECT_SCREEN );
	SCR_UpdateScreen();
	NET_StringToAdr( "localhost", &clc.serverAddress );
	MSS_FadeAllSounds( 0.0f, 0 );
}

/*
=====================
CL_ClearState

Called before parsing a gamestate
=====================
*/
void CL_ClearState( void ) {
	int i;

	MSS_StopSounds( 0 );

	for ( i = 0; i < MAX_CONFIGSTRINGS; i++ ) {
		if ( cl.configstrings[i] ) {
			SL_RemoveRefToString( cl.configstrings[i] );
		}
	}

	memset( &cl, 0, sizeof( cl ) );
	memset( &clc, 0, sizeof( clc ) );

	re.ClearFlares();
}

/*
=====================
CL_Disconnect

Called when a connection, or cinematic is being terminated.
Goes from a connected state to either a menu state or a console state
Sends a disconnect message to the server
This is also called on Com_Error and Com_Quit, so it shouldn't cause any errors
=====================
*/
void CL_Disconnect( qboolean showMainMenu ) {
	if ( com_cl_running ) {
		if ( com_cl_running->integer ) {
			Cvar_Set( "r_uiFullScreen", "1" );
			if ( uivm ) {
				if ( showMainMenu )
					VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_NONE );
			}
			SCR_StopCinematic();
			if ( cls.state ) {
				CL_AddReliableCommand( "disconnect" );
				CL_WritePacket();
				CL_WritePacket();
				CL_WritePacket();
			}
			CL_ClearState();

			cls.state = CA_DISCONNECTED;
		}
	}
}

/*
===================
CL_ForwardCommandToServer

adds the current command line as a clientCommand
things like godmode, noclip, etc, are commands directed to the server,
so when they are typed in at the console, they will need to be forwarded.
===================
*/
void CL_ForwardCommandToServer( const char *string ) {
	const char *cmd;

	cmd = Cmd_Argv( 0 );

	// ignore key up commands
	if ( cmd[0] == '-' ) {
		return;
	}

	if ( cls.state == CA_DISCONNECTED || cmd[0] == '+' ) {
		Com_Printf( "Unknown command \"%s\"\n", cmd );
		return;
	}

	if ( Cmd_Argc() > 1 ) {
		CL_AddReliableCommand( string );
	} else {
		CL_AddReliableCommand( cmd );
	}
}

/*
==================
CL_ForwardToServer_f
==================
*/
void CL_ForwardToServer_f( void ) {
	if ( cls.state != CA_ACTIVE ) {
		Com_Printf( "Not connected to a server.\n" );
		return;
	}

	// don't forward the first argument
	if ( Cmd_Argc() > 1 ) {
		CL_AddReliableCommand( Cmd_Args() );
	}
}

/*
==================
CL_Setenv_f

Mostly for controlling voodoo environment variables
==================
*/
void CL_Setenv_f( void ) {
	int argc = Cmd_Argc();

	if ( argc > 2 ) {
		char buffer[1024];
		int i;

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

/*
==================
CL_Disconnect_f
==================
*/
void CL_Disconnect_f( void ) {
	if ( cls.state == CA_CINEMATIC ) {
		SCR_StopCinematic();
	} else if ( cls.state == CA_LOGO ) {
		CL_StopLogo();
	}

	Cvar_Set( "g_reloading", "0" );

	if ( cls.state != CA_DISCONNECTED && cls.state != CA_CINEMATIC
		 && cls.state != CA_LOGO ) {
		Com_Error( ERR_DISCONNECT, "EXE_DISCONNECTED" );
	}
}

/*
=================
CL_SendPureChecksums
=================
*/
void CL_SendPureChecksums( void ) {
	const char *pChecksums;
	char cMsg[MAX_INFO_VALUE];
	int i;

	// if we are pure we need to send back a command with our referenced pk3 checksums
	pChecksums = FS_ReferencedPakPureChecksums();

	Com_sprintf( cMsg, sizeof( cMsg ), "Yf " );
	Q_strcat( cMsg, sizeof( cMsg ), pChecksums );
	for ( i = 0; i < 2; i++ ) {
		cMsg[i] += 10;
	}
	CL_AddReliableCommand( cMsg );
}

/*
=================
CL_ResetPureClientAtServer
=================
*/
void CL_ResetPureClientAtServer() {
	CL_AddReliableCommand( va( "vdr" ) );
}

/*
=================
CL_Vid_Restart_f

Restart the video subsystem

we also have to reload the UI and CGame because the renderer
doesn't know what graphics to reload
=================
*/
void CL_Vid_Restart_f( void ) {
	extern cvar_t *fs_gamedirvar;

	// the local server saves the game and restarts from the save
	if ( com_sv_running->integer ) {
		SV_Vid_Restart();
		return;
	}

	MSS_StopSounds( 0 );

	// shutdown the UI
	CL_ShutdownCGame();
	CL_ShutdownUI();
	// shutdown the renderer and clear the renderer interface
	CL_ShutdownRef();

	// client is no longer pure untill new checksums are sent
	CL_ResetPureClientAtServer();
	// clear pak references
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

	// if not running a server clear the whole hunk
	if ( !com_sv_running->integer && ( fs_gamedirvar->modified || fs_checksumFeed ) ) {
		FS_Restart( 0 );
	}
	SEH_UpdateLanguageInfo();

	cls.rendererStarted = 0;
	cls.uiStarted = 0;

	Cvar_Set( "cl_paused", "0" );

	// initialize the renderer interface
	CL_InitRef();

	// startup all the client stuff
	CL_StartHunkUsers();
}

/*
=================
CL_Snd_Restart_f

Restart the sound subsystem
The cgame and game must also be forced to restart because
handles will be invalid
=================
*/
void CL_Snd_Restart_f( void ) {
	if ( com_sv_running->integer ) {
		SV_Snd_Restart();
		return;
	}

	MSS_Shutdown();
	MSS_Init();

	CL_Vid_Restart_f();
}

/*
==================
CL_OpenedPK3List_f
==================
*/
void CL_OpenedPK3List_f( void ) {
	const char *names = FS_LoadedPakNames();
	Com_Printf( "Opened PK3 Names: %s\n", names );
}

/*
==================
CL_ReferencedPK3List_f
==================
*/
void CL_ReferencedPK3List_f( void ) {
	const char *names = FS_ReferencedPakNames();
	Com_Printf( "Referenced PK3 Names: %s\n", names );
}

/*
=================
CL_ConnectResponse

The local server has taken the client: set up the channel to it
=================
*/
void CL_ConnectResponse( netadr_t from ) {
	Netchan_Setup( &clc.netchan, NS_CLIENT, from, Cvar_VariableValue( "net_qport" ) );
	cls.state = cgvm ? CA_PRIMED : CA_LOADING;
}

/*
=================
CL_PacketEvent

A packet has arrived from the main event loop
=================
*/
void CL_PacketEvent( netadr_t from, msg_t *msg ) {
	clc.lastPacketTime = cls.realtime;

	if ( cls.state == CA_DISCONNECTED ) {
		return;
	}

	//
	// packet from server
	//
	if ( !NET_CompareAdr( from, clc.netchan.remoteAddress ) ) {
		Com_DPrintf( "%s:sequenced packet without connection\n",
		             NET_AdrToString( from ) );
		// FIXME: send a client disconnect?
		return;
	}

	if ( !CL_Netchan_Process( &clc.netchan, msg ) ) {
		return;     // out of order, duplicated, etc
	}

	// the header is different lengths for reliable and unreliable messages
	clc.serverMessageSequence = LittleLong( *(int *)msg->data );

	clc.lastPacketTime = cls.realtime;
	CL_ParseServerMessage( msg );
}

/*
==================
CL_SetFrametime

The local server hands the client its frame time
==================
*/
void CL_SetFrametime( int frametime, int animFrametime ) {
	cls.frametime = frametime;
	cls.timeResidual = animFrametime;
}

/*
==================
CL_Frame

==================
*/
void CL_Frame( int msec ) {
	extern void CL_SendCmd( void );
	extern void MSS_Update( void );
	extern void Con_RunConsole( void );

	if ( !com_cl_running->integer ) {
		return;
	}

	XAnimSetUser( 0 );

	if ( cls.cddialog ) {
		// bring up the cd error dialog if needed
		cls.cddialog = qfalse;
		VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_NEED_CD );
	} else if ( cls.endgamemenu ) {
		// bring up the credits after the last level
		cls.endgamemenu = qfalse;
		VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_ENDGAME );
	} else if ( cls.state == CA_DISCONNECTED && !( cls.keyCatchers & KEYCATCH_UI )
		&& !com_sv_running->integer ) {
		// if disconnected, bring up the menu
		MSS_StopSounds( 0 );
		VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
	}

	// if recording an avi, lock to a fixed fps
	if ( cl_avidemo->integer && msec ) {
		// save the current screen
		if ( cls.state == CA_ACTIVE || cl_forceavidemo->integer ) {
			Cbuf_ExecuteText( EXEC_NOW, "screenshot silent\n" );
		}
		// fixed time for next frame
		msec = (int) ( (float)( (float)1000.0f / cl_avidemo->integer ) * com_timescale->value );
		if ( !msec ) {
			msec = 1;
		}
	}

	CL_MakeMonkeyDoLaundry();

	cls.realtime += cls.frametime;
	cls.realFrametime = msec;

	if ( cl_timegraph->integer ) {
		SCR_DebugGraph( msec * 0.25f, 0 );
	}

	// send intentions now
	CL_SendCmd();

	// decide on the serverTime to render
	CL_SetCGameTime();

	if ( com_dumpingdxf->integer < 0 ) {
		re.StartDXFFile( cl.mapname );
	}

	// update the screen
	SCR_UpdateScreen();

	if ( com_dumpingdxf->integer < 0 ) {
		re.FinishDXFFile();
	}

	// update audio
	MSS_Update();

	// advance local effects for next frame
	SCR_RunCinematic();

	Con_RunConsole();

	cls.framecount++;
}

//============================================================================

void CL_SetRecommended_f( void ) {
	Com_SetRecommended( 1 );
}

/*
================
CL_RefPrintf

DLL glue
================
*/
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

/*
============
CL_ShutdownRef
============
*/
void CL_ShutdownRef( void ) {
	if ( !re.Shutdown ) {
		return;
	}

	re.Shutdown( 1 );

	memset( &re, 0, sizeof( re ) );
	StatMon_Reset();
}

/*
============
CL_InitRenderer
============
*/
void CL_InitRenderer( void ) {
	// this sets up the renderer and calls R_Init
	re.BeginRegistration( &cls.glconfig );

	// load character sets
	cls.whiteShader   = re.RegisterShader( "white", 2 );
	cls.consoleShader = re.RegisterShader( "console", 2 );

	con_fieldWidthPixels  = cls.glconfig.vidWidth - 32;
	g_consoleField.widthInPixels = cls.glconfig.vidWidth - 32;

	g_consoleField.charWidth  = con_fieldCharWidth;
	g_consoleField.charHeight = con_fieldCharHeight;

	g_consoleField.fixedWidth = 1;

	StatMon_Reset();
}

/*
============================
CL_StartHunkUsers

After the server has cleared the hunk, these will need to be restarted
This is the only place that any of these functions are called from
============================
*/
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
			Com_CvarDump( 4 );
		}
	}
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
	return (fontInfo_t *)VM_Call( uivm, UI_GET_FONT_INFO, font, (int)( scale * 100.0f ) );
}

/*
============
CL_InitRef
============
*/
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

//===========================================================================================

void CL_SoundLengthCommand( void ) {
}

void CL_startMultiplayer_f( void ) {
	Sys_StartProcess( "CoDMP.exe", 1 );
}

/*
==================
CL_ShellExecute_URL_f
Format:
  shellExecute "open" <url> <doExit>

TTimo
  show_bug.cgi?id=447
  only supporting "open" syntax for URL openings, others are not portable or need to be added on a case-by-case basis
  the shellExecute syntax as been kept to remain compatible with win32 SP demo pk3, but this thing only does open URL
==================
*/
void CL_ShellExecute_URL_f( void ) {
	qboolean doexit;

	Com_DPrintf( "CL_ShellExecute_URL_f\n" );

	if ( Q_stricmp( Cmd_Argv( 1 ), "open" ) ) {
		Com_DPrintf( "invalid CL_ShellExecute_URL_f syntax (shellExecute \"open\" <url> <doExit>)\n" );
		return;
	}

	if ( Cmd_Argc() < 4 ) {
		doexit = qtrue;
	} else {
		doexit = (qboolean)( atoi( Cmd_Argv( 3 ) ) );
	}

	Sys_OpenURL( Cmd_Argv( 2 ), doexit );
}

/*
==================
CL_IncAnimWeight_f
==================
*/
void CL_IncAnimWeight_f( void ) {
	float weight;
	float timescale;

	weight = cl_testAnimWeight->value;
	if ( com_timescale->value ) {
		timescale = com_timescale->value;
	} else {
		timescale = 1.0f;
	}
	weight += cls.frametime / timescale * 0.002f;
	if ( weight > 1.0f ) {
		weight = 1.0f;
	}
	Cvar_SetValue( "cl_testAnimWeight", weight );
	Com_Printf( "anim weight: %f\n", weight );
}

/*
==================
CL_DecAnimWeight_f
==================
*/
void CL_DecAnimWeight_f( void ) {
	float weight;
	float timescale;

	weight = cl_testAnimWeight->value;
	if ( com_timescale->value ) {
		timescale = com_timescale->value;
	} else {
		timescale = 1.0f;
	}
	weight -= cls.frametime / timescale * 0.002f;
	if ( weight < 0.0f ) {
		weight = 0.0f;
	}
	Cvar_SetValue( "cl_testAnimWeight", weight );
	Com_Printf( "anim weight: %f\n", weight );
}

/*
==================
CL_DumpDXFFile_f

Draws the next frames with every surface and writes them out as a DXF file
==================
*/
void CL_DumpDXFFile_f( void ) {
	const char *mode;

	mode = Cmd_Argv( 1 );
	if ( Cmd_Argc() != 2 || !mode
		 || ( Q_stricmp( mode, "full" ) && Q_stricmp( mode, "local" ) && Q_stricmp( mode, "view" ) ) ) {
		Com_Printf( "Syntax: dumpDXF [local/full/view]\n" );
		return;
	}

	if ( Cvar_Get( "r_optimize", "1", 32 )->integer ) {
		Com_Printf( "r_optimize must be set to 0 to dump a DXF file.\n" );
		return;
	}

	Com_Printf( "Preparing to write out DXF file...\n" );
	Cvar_Set( "r_showtris", "3" );
	Cvar_Set( "r_fastsky", "1" );
	Cvar_Set( "r_highLodDist", "0" );
	Cvar_Set( "r_errorOnConflicts", "0" );

	if ( !Q_stricmp( mode, "local" ) ) {
		Cvar_Set( "r_nocull", "1" );
		Cvar_Set( "r_novis", "0" );
		Cvar_Set( "com_dumpingdxf", "1" );
		Cbuf_AddText( "wait 60;set com_dumpingdxf -1\n" );
	} else if ( !Q_stricmp( mode, "view" ) ) {
		Cvar_Set( "r_nocull", "0" );
		Cvar_Set( "r_novis", "0" );
		Cvar_Set( "com_dumpingdxf", "2" );
		Cbuf_AddText( "wait 60;set com_dumpingdxf -2\n" );
	} else {
		Cvar_Set( "r_nocull", "1" );
		Cvar_Set( "r_novis", "1" );
		Cvar_Set( "com_dumpingdxf", "3" );
		Cbuf_AddText( "wait 60;set com_dumpingdxf -3\n" );
	}
}

/*
==================
CL_DrawLogo
==================
*/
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
		CL_StopLogo();
	}
}

/*
==================
CL_StopLogo
==================
*/
void CL_StopLogo( void ) {
	const char *s;

	if ( cls.state != CA_LOGO ) {
		return;
	}

	cls.state = CA_DISCONNECTED;

	// run the map the logo was in front of
	s = Cvar_VariableString( "nextmap" );
	if ( s[0] ) {
		Cbuf_AddText( va( "%s\n", s ) );
		Cvar_Set( "nextmap", "" );
	}
}

/*
==================
CL_PlayLogo_f
==================
*/
void CL_PlayLogo_f( void ) {
	char *image;
	if ( Cmd_Argc() != 5 ) {
		Com_Printf( "USAGE: logo <image name> <fadein seconds> <full duration seconds> <fadeout seconds>\n" );
		return;
	}

	Com_DPrintf( "CL_PlayLogo_f\n" );

	if ( cls.state == CA_CINEMATIC ) {
		SCR_StopCinematic();
	} else if ( cls.state == CA_LOGO ) {
		CL_StopLogo();
	} else if ( cls.state != CA_DISCONNECTED ) {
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

/*
====================
CL_Init
====================
*/
void CL_Init( void ) {
	Com_Printf( "----- Client Initialization -----\n" );

	Con_Init();

	cls.state = CA_DISCONNECTED;    // no longer CA_UNINITIALIZED
	cls.realtime = 0;

	CL_InitInput();

	//
	// register our variables
	//
	cl_noprint = Cvar_Get( "cl_noprint", "0", 0 );
	cl_shownet = Cvar_Get( "cl_shownet", "0", CVAR_TEMP );
	cl_showSend = Cvar_Get( "cl_showSend", "0", CVAR_TEMP );
	cl_avidemo = Cvar_Get( "cl_avidemo", "0", 0 );
	cl_forceavidemo = Cvar_Get( "cl_forceavidemo", "0", 0 );
	cl_yawspeed = Cvar_Get( "cl_yawspeed", "140", CVAR_ARCHIVE );
	cl_pitchspeed = Cvar_Get( "cl_pitchspeed", "140", CVAR_ARCHIVE );
	cl_anglespeedkey = Cvar_Get( "cl_anglespeedkey", "1.5", 0 );
	cl_run = Cvar_Get( "cl_run", "1", CVAR_TEMP );
	cl_stance = Cvar_Get( "cl_stance", "0", CVAR_TEMP );
	cl_stanceTemp = Cvar_Get( "cl_stanceTemp", "0", CVAR_TEMP );
	cl_goStandJumpTime = Cvar_Get( "cl_goStandJumpTime", "0", CVAR_ARCHIVE );
	cl_sensitivity = Cvar_Get( "sensitivity", "5", CVAR_ARCHIVE );
	cl_mouseAccel = Cvar_Get( "cl_mouseAccel", "0", CVAR_ARCHIVE );
	cl_freelook = Cvar_Get( "cl_freelook", "1", CVAR_ARCHIVE );
	cl_showMouseRate = Cvar_Get( "cl_showmouserate", "0", 0 );
	cl_conXOffset = Cvar_Get( "cl_conXOffset", "0", 0 );
	cl_inGameVideo = Cvar_Get( "r_inGameVideo", "1", CVAR_ARCHIVE );
	cl_viewPitchCompensate = Cvar_Get( "cl_viewPitchCompensate", "0", CVAR_ROM );
	cl_viewYawCompensate = Cvar_Get( "cl_viewYawCompensate", "0", CVAR_ROM );
	m_pitch = Cvar_Get( "m_pitch", "0.022", CVAR_ARCHIVE );
	m_yaw = Cvar_Get( "m_yaw", "0.022", CVAR_ARCHIVE );
	m_forward = Cvar_Get( "m_forward", "0.25", CVAR_ARCHIVE );
	m_side = Cvar_Get( "m_side", "0.25", CVAR_ARCHIVE );
	m_filter = Cvar_Get( "m_filter", "0", CVAR_ARCHIVE );

	Cvar_Get( "cg_viewsize", "100", CVAR_ARCHIVE );

	fx_enable = Cvar_Get( "fx_enable", "1", CVAR_CHEAT );
	fx_draw = Cvar_Get( "fx_draw", "1", CVAR_CHEAT );
	fx_cull = Cvar_Get( "fx_cull", "1", 0 );
	fx_freeze = Cvar_Get( "fx_freeze", "0", CVAR_CHEAT );
	fx_debug = Cvar_Get( "fx_debug", "0", CVAR_CHEAT );
	fx_debugBolt = Cvar_Get( "fx_debugBolt", "0", CVAR_CHEAT );
	fx_count = Cvar_Get( "fx_count", "0", CVAR_CHEAT );

	//
	// register our commands
	//
	Cmd_AddCommand( "cmd", CL_ForwardToServer_f );
	Cmd_AddServerCommand( "snd_restart", CL_Snd_Restart_f );
	Cmd_AddServerCommand( "vid_restart", CL_Vid_Restart_f );
	Cmd_AddServerCommand( "disconnect", CL_Disconnect_f );
	Cmd_AddCommand( "cinematic", CL_PlayCinematic_f );
	Cmd_AddCommand( "logo", CL_PlayLogo_f );
	Cmd_AddCommand( "setenv", CL_Setenv_f );
	Cmd_AddCommand( "fs_openedList", CL_OpenedPK3List_f );
	Cmd_AddCommand( "fs_referencedList", CL_ReferencedPK3List_f );
	Cmd_AddCommand( "updatehunkusage", CL_UpdateLevelHunkUsage );
	Cmd_AddCommand( "updatescreen", SCR_UpdateScreen );
	Cmd_AddCommand( "sl", CL_SoundLengthCommand );
	Cmd_AddCommand( "startMultiplayer", CL_startMultiplayer_f );
	Cmd_AddCommand( "shellExecute", CL_ShellExecute_URL_f );
	Cmd_AddCommand( "setRecommended", CL_SetRecommended_f );
	Cmd_AddCommand( "+incAnimWeight", CL_IncAnimWeight_f );
	Cmd_AddCommand( "+decAnimWeight", CL_DecAnimWeight_f );
	cl_testAnimWeight = Cvar_Get( "cl_testAnimWeight", "0", 0 );
	Cmd_AddCommand( "cubemapShot", CL_CubeMapShot_f );
	Cmd_AddCommand( "dumpDXF", CL_DumpDXFFile_f );
	Cmd_AddCommand( "localizeSoundAliasFiles", Com_WriteLocalizedSoundAliasFiles );

	CL_InitRef();

	SCR_Init();

	Cbuf_Execute();

	Cvar_Set( "cl_running", "1" );

	Com_Printf( "----- Client Initialization Complete -----\n" );
}

/*
===============
CL_Shutdown

===============
*/
void CL_Shutdown( void ) {
	static qboolean recursive = qfalse;

	Com_Printf( "----- CL_Shutdown -----\n" );

	if ( recursive ) {
		printf( "recursive shutdown\n" );
		return;
	}
	recursive = qtrue;

	CL_ShutdownDebugData();

	CL_Disconnect( qtrue );

	CL_ShutdownCGame();
	MSS_Shutdown();
	CL_ShutdownRef();
	CL_ShutdownUI();
	CL_ShutdownInput();

	Cmd_RemoveCommand( "cmd" );
	Cmd_RemoveCommand( "snd_restart" );
	Cmd_RemoveCommand( "vid_restart" );
	Cmd_RemoveCommand( "disconnect" );
	Cmd_RemoveCommand( "cinematic" );
	Cmd_RemoveCommand( "setenv" );
	Cmd_RemoveCommand( "fs_openedList" );
	Cmd_RemoveCommand( "fs_referencedList" );
	Cmd_RemoveCommand( "updatehunkusage" );
	Cmd_RemoveCommand( "updatescreen" );
	Cmd_RemoveCommand( "sl" );
	Cmd_RemoveCommand( "startMultiplayer" );
	Cmd_RemoveCommand( "shellExecute" );
	Cmd_RemoveCommand( "setRecommended" );
	Cmd_RemoveCommand( "+incAnimWeight" );
	Cmd_RemoveCommand( "+decAnimWeight" );
	Cmd_RemoveCommand( "cubemapShot" );
	Cmd_RemoveCommand( "dumpDXF" );

	Cvar_Set( "cl_running", "0" );

	recursive = qfalse;

	memset( &cls, 0, sizeof( cls ) );

	Com_Printf( "-----------------------\n" );
}

/*
===============
CL_AddDebugString

Queues a string for the renderer to draw at a world position
===============
*/
void CL_AddDebugString( const float *origin, const float *color, float scale,
                        const char *text, int fromServer ) {
	trDebugString_t *rec;
	byte tag;

	if ( !cls.rendererStarted ) {
		return;
	}

	cls.debug.maxStrings = 256;
	if ( cls.debug.numStrings + 1 > 256 ) {
		return;
	}

	tag = cls.debug.serverToggle;
	if ( !fromServer ) {
		tag = 2;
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

	cls.debug.stringFromServer[cls.debug.numStrings] = tag;
	++cls.debug.numStrings;
}

/*
===============
CL_AddDebugLine

Queues a line for the renderer to draw for duration frames
===============
*/
void CL_AddDebugLine( const float *start, const float *end, const float *color,
                      int depthTest, int duration, int fromServer ) {
	int index;
	trDebugLine_t *line;
	byte tag;

	if ( !cls.rendererStarted ) {
		return;
	}

	index = cls.debug.numLines;
	cls.debug.maxLines = 4096;
	if ( index + 1 > 4096 ) {
		return;
	}

	tag = cls.debug.serverToggle;
	if ( !fromServer ) {
		tag = 2;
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

	cls.debug.lineFromServer[cls.debug.numLines] = tag;
	cls.debug.lineDuration[cls.debug.numLines] = duration;
	++cls.debug.numLines;
}

/*
===============
CL_FlushDebugData

Drops the client's strings and lines, or the server's from the frame before
===============
*/
void CL_FlushDebugData( int fromServer ) {
	int i;
	byte tag;

	if ( !cls.rendererStarted ) {
		return;
	}

	if ( fromServer ) {
		cls.debug.serverToggle = !cls.debug.serverToggle;
		tag = cls.debug.serverToggle;
	} else {
		tag = 2;
	}

	if ( cls.debug.strings ) {
		for ( i = 0; i < cls.debug.numStrings; ) {
			if ( cls.debug.stringFromServer[i] == tag ) {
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
			if ( cls.debug.lineFromServer[i] == tag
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

void CL_IgnorePrecacheErrors( void ) {
	re.SetIgnorePrecacheErrors( 1 );
}
