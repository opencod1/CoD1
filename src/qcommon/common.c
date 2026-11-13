#include "qcommon.h"
#include "../universal/com_sndalias.h"
#include "../xanim/xanim_local.h"
#include "../script/scr_local.h"


#include <setjmp.h>
#include <time.h>
#ifndef SINGLEPLAYER
#include <windows.h>
#endif

#ifdef SINGLEPLAYER
#include "cl_refapi.h"
#include "../ui/ui_public.h"
#else
#include "../client_mp/cl_refapi.h"
#include "../ui_mp/ui_public.h"
#include "pb_engine.h"
#endif

/* the weapon info, and the module that owns it */
int pWeaponInfoMemory;
int iWeaponInfoSource;

#define MAX_NUM_ARGVS       50
#define MAX_CONSOLE_LINES   32
#define MAX_PUSHED_EVENTS   256
#define MAXPRINTMSG         4096

int com_argc;
char    *com_argv[MAX_NUM_ARGVS + 1];
FILE *debuglogfile;

cvar_t  *com_developer;
cvar_t  *com_developer_script;
cvar_t  *com_dedicated;
cvar_t  *com_speeds;
cvar_t  *com_timescale;
cvar_t  *com_fixedtime;
cvar_t  *com_viewlog;
cvar_t  *com_maxfps;
cvar_t  *com_logfile;
cvar_t  *com_statmon;
cvar_t  *com_journal;
cvar_t  *com_sv_running;
cvar_t  *com_cl_running;
cvar_t  *com_introPlayed;
cvar_t  *com_animCheck;
#ifdef SINGLEPLAYER
cvar_t  *com_dumpingdxf;
#endif
cvar_t  *com_version;
cvar_t  *com_shortversion;
cvar_t  *com_recommendedSet;
cvar_t  *sv_paused;
cvar_t  *cl_paused;
cvar_t  *cl_notebook;
cvar_t  *com_hunkused;      // Ridah

int com_frameTime;
int com_frameNumber;
int com_lastFrameTime;
int com_lastStatmonTime;
qboolean com_errorEntered;
qboolean com_fullyInitialized;
char com_errorMessage[MAXPRINTMSG];

int com_skelTimeStamp;

/* com_speeds times */
int time_game;
int time_frontend;              /* renderer frontend */
int time_backend;               /* renderer backend */

fileHandle_t com_journalFile;
fileHandle_t com_journalDataFile;

static jmp_buf abortframe;
static int com_errorCode;
extern int scr_updatingScreen;

/* set by Com_ForceSafeMode */
int com_safemode;
int com_hunkMeminfoRunningTotal;

static char     *com_consoleLines[MAX_CONSOLE_LINES];
static int com_numConsoleLines;

static sysEvent_t com_pushedEvents[MAX_PUSHED_EVENTS];
static int com_pushedEventsHead;
static int com_pushedEventsTail;
static qboolean com_eventOverflowWarned;

static char     *rd_buffer;
static int rd_buffersize;
static void ( *rd_flush )( char *buffer );

static fileHandle_t logfile;
static qboolean opening_qconsole;
#ifndef SINGLEPLAYER
static qboolean opening_etconsole;
#endif

static int lastErrorTime;
static int errorCount;

static field_t  *completionField;
static const char *completionString;
static char shortestMatch[MAX_TOKEN_CHARS];
static int matchCount;

void Com_BeginRedirect( char *buffer, int buffersize, void ( *flush )( char * ) ) {
	if ( !buffer || !buffersize || !flush ) {
		return;
	}
	rd_buffer = buffer;
	rd_buffersize = buffersize;
	rd_flush = flush;

	*rd_buffer = 0;
}

void Com_EndRedirect( void ) {
	if ( rd_flush ) {
		rd_flush( rd_buffer );
	}

	rd_buffer = NULL;
	rd_buffersize = 0;
	rd_flush = NULL;
}

void Com_PrintMessage( int channel, const char *msg ) {
#ifndef SINGLEPLAYER
	PbCaptureConsoleOutput( (char *)msg, MAXPRINTMSG );
#endif

	if ( rd_buffer ) {
		if ( channel != 4 ) {
			if ( ( strlen( msg ) + strlen( rd_buffer ) ) > ( rd_buffersize - 1 ) ) {
				rd_flush( rd_buffer );
				*rd_buffer = 0;
			}
			Q_strcat( rd_buffer, rd_buffersize, msg );
		}
		return;
	}

	if ( channel != 4 ) {
#ifdef SINGLEPLAYER
		CL_ConsolePrint( channel, msg, 0, 0 );
#else
		if ( com_dedicated && !com_dedicated->integer ) {
			CL_ConsolePrint( channel, msg, 0, 0 );
		}
#endif
		Sys_Print( msg );
	}

	if ( com_logfile && com_logfile->integer ) {
		if ( !logfile && FS_Initialized() && !opening_qconsole ) {
			struct tm *newtime;
			time_t aclock;

			opening_qconsole = qtrue;

			time( &aclock );
			newtime = localtime( &aclock );

#ifdef SINGLEPLAYER
			logfile = FS_FOpenTextFileWrite( "console.log" );
#else
			logfile = FS_FOpenTextFileWrite( "console_mp.log" );
#endif
			Com_Printf( "logfile opened on %s\n", asctime( newtime ) );
			if ( com_logfile->integer > 1 ) {
				FS_ForceFlush( logfile );
			}

			opening_qconsole = qfalse;
		}
		if ( logfile && FS_Initialized() ) {
			FS_Write( msg, strlen( msg ), logfile );
		}
	}
}

#ifndef SINGLEPLAYER
/*
=================
Com_VPrintf

The print callback of the http download library: prints like Com_Printf, and
returns the length of the printed text
=================
*/
int QDECL Com_VPrintf( const char *fmt, va_list argptr ) {
	char msg[MAXPRINTMSG];

	_vsnprintf( msg, MAXPRINTMSG, fmt, argptr );
	PbCaptureConsoleOutput( msg, MAXPRINTMSG );

	if ( rd_buffer ) {
		if ( ( strlen( msg ) + strlen( rd_buffer ) ) > ( rd_buffersize - 1 ) ) {
			rd_flush( rd_buffer );
			*rd_buffer = 0;
		}
		Q_strcat( rd_buffer, rd_buffersize, msg );
		return strlen( msg );
	}

	if ( com_dedicated && !com_dedicated->integer ) {
		CL_ConsolePrint( 0, msg, 0, 0 );
	}
	Sys_Print( msg );

	if ( com_logfile && com_logfile->integer ) {
		if ( !logfile && FS_Initialized() && !opening_etconsole ) {
			struct tm *newtime;
			time_t aclock;

			opening_etconsole = qtrue;

			time( &aclock );
			newtime = localtime( &aclock );

			logfile = FS_FOpenFileWrite( "etconsole.log" );
			Com_Printf( "logfile opened on %s\n", asctime( newtime ) );
			if ( com_logfile->integer > 1 ) {
				FS_ForceFlush( logfile );
			}

			opening_etconsole = qfalse;
		}
		if ( logfile && FS_Initialized() ) {
			FS_Write( msg, strlen( msg ), logfile );
		}
	}

	return strlen( msg );
}
#endif

void QDECL Com_Printf( const char *fmt, ... ) {
	va_list argptr;
	char msg[MAXPRINTMSG];

	va_start( argptr, fmt );
	_vsnprintf( msg, MAXPRINTMSG, fmt, argptr );
	va_end( argptr );
	msg[MAXPRINTMSG - 1] = 0;

	Com_PrintMessage( 0, msg );
}

void QDECL Com_DPrintf( const char *fmt, ... ) {
	va_list argptr;
	char msg[MAXPRINTMSG];

	if ( !com_developer || !com_developer->integer ) {
		return;
	}

	va_start( argptr, fmt );
	_vsnprintf( msg, MAXPRINTMSG, fmt, argptr );
	va_end( argptr );
	msg[MAXPRINTMSG - 1] = 0;

	Com_Printf( "%s", msg );
}

void Com_Shutdown( const char *finalmsg ) {
	CL_Disconnect( qtrue );
	CL_ShutdownAll();

	SV_Shutdown( finalmsg );
	Hunk_Clear();
	CL_StartHunkUsers();
}

void Com_ErrorCleanup( void ) {
	if ( com_errorCode == ERR_SERVERDISCONNECT ) {
		Com_Shutdown( "EXE_DISCONNECTEDFROMOWNLISTENSERVER" );
		com_errorEntered = qfalse;
	} else if ( com_errorCode == ERR_AUTOUPDATE ) {
		Com_Shutdown( "EXE_ENDOFGAME" );
		com_errorEntered = qfalse;
#ifdef SINGLEPLAYER
		CL_EndgameMenu();
#endif
	} else if ( com_errorCode == ERR_DROP || com_errorCode == ERR_DISCONNECT ) {
		Com_Printf( "********************\nERROR: %s\n********************\n", com_errorMessage );
#ifdef SINGLEPLAYER
		if ( com_errorCode == ERR_DROP )
#else
		if ( com_errorCode == ERR_DROP && ( !com_dedicated || !com_dedicated->integer ) )
#endif
		{
			CL_ConsoleFixPosition();
		}
		Com_Shutdown( com_errorMessage );
		com_errorEntered = qfalse;
#ifdef SINGLEPLAYER
		if ( com_errorCode == ERR_DROP && ( Cvar_Get( "g_connectpaths", "0", 0 )->value == 2
										   || Cvar_Get( "r_vc_compile", "0", 0 )->integer == 2 ) )
#else
		if ( com_errorCode == ERR_DROP && Cvar_Get( "r_vc_compile", "0", 0 )->integer == 2 )
#endif
		{
			Com_Quit_f();
		}
	} else if ( com_errorCode == ERR_NEED_CD ) {
		Com_Shutdown( "EXE_SERVERDIDNTHAVECD" );
		if ( com_cl_running && com_cl_running->integer ) {
			com_errorEntered = qfalse;
			CL_CDDialog();
		} else {
			Com_Printf( "Server didn't have CD\n" );
		}
	}
	Com_Restart();
}

#ifdef SINGLEPLAYER
void Com_CleanupSkeletons( void ) {
	com_skelTimeStamp++;
	if ( !com_skelTimeStamp ) {
		com_skelTimeStamp = 1;
	}
	bSV_AllowedAllocSkel = 0;
	bCL_AllowedAllocSkel = 0;
}
#else
void Com_ResetSkeletonCache( void ) {
	com_skelTimeStamp++;
	if ( !com_skelTimeStamp ) {
		com_skelTimeStamp = 1;
	}
}

void Com_ClearTempMemory( void ) {
	Com_ResetSkeletonCache();
	Hunk_ClearTempMemory();
	Hunk_ClearTempMemoryHigh();
}

void Com_CleanupSkeletons( void ) {
	bSV_AllowedAllocSkel = 0;
	bCL_AllowedAllocSkel = 0;
}
#endif

void Com_SetErrorMessage( const char *errorMessage ) {
	char *localized;

	Cvar_Get( "com_errorMessage", "", CVAR_ROM );

	if ( !errorMessage || !errorMessage[0] ) {
		Cvar_Set( "com_errorMessage", "" );
		return;
	}

	localized = SEH_LocalizeTextMessage( errorMessage, "error message", 1 );
	if ( localized ) {
		Cvar_Set( "com_errorMessage", localized );
		Q_strncpyz( com_errorMessage, localized, sizeof( com_errorMessage ) );
	} else {
		Cvar_Set( "com_errorMessage", errorMessage );
	}
}

void QDECL Com_Error( int code, const char *fmt, ... ) {
	va_list argptr;
	static int lastErrorTimeLocal;
	int currentTime;
	char errorMessageCopy[MAXPRINTMSG];

	if ( com_errorEntered ) {
		Sys_Error( "recursive error after: %s", com_errorMessage );
	}

#ifndef SINGLEPLAYER
	Com_ClearTempMemory();
#endif
	va_start( argptr, fmt );
	vsprintf( com_errorMessage, fmt, argptr );
	va_end( argptr );

	/* keep the raw, unlocalized message for the fatal SV_Shutdown
	 * reason below */
	strcpy( errorMessageCopy, com_errorMessage );

	/* script and localization errors only drop */
	if ( code == 6 || code == 7 ) {
#ifdef SINGLEPLAYER
		/* unless paused, a script error only puts up the error menu */
		if ( !cl_paused->integer ) {
			if ( !VM_Call( uivm, UI_MENUS_ANY_FULLSCREEN_VISIBLE ) ) {
				CL_ConsoleFixPosition();
				Com_SetErrorMessage( com_errorMessage );
				VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_MAIN );
			}
			return;
		}
#endif
		code = ERR_DROP;
	}
	com_errorEntered = qtrue;
#ifndef SINGLEPLAYER
	FS_PureServerSetLoadedPaks( "", "" );
	SEH_UpdateLanguageInfo();
#endif

	if ( code == ERR_DISCONNECT || code == ERR_NEED_CD || code == ERR_AUTOUPDATE ) {
		char *localized;
		if ( com_errorMessage[0] ) {
			localized = SEH_LocalizeTextMessage( com_errorMessage, "error message", 1 );
			if ( localized ) {
				Q_strncpyz( com_errorMessage, localized, sizeof( com_errorMessage ) );
			}
		}
	} else {
		if ( uivm ) {
			VM_Call( uivm, UI_SET_ACTIVE_MENU, UIMENU_NONE );
		}
		Com_SetErrorMessage( com_errorMessage );
	}

#ifdef SINGLEPLAYER
	Hunk_ClearTempMemory();
	Hunk_ClearTempMemoryHigh();
#endif
	if ( code != ERR_DISCONNECT ) {
		Scr_Abort();
	}
	MSS_ErrorCleanup();
	Com_CleanupSkeletons();
	Com_ResetParseSessions();
	if ( re.ResetImageAllocations ) {
		re.ResetImageAllocations();
	}
	FS_ResetFiles();

	if ( code == ERR_DROP ) {
		Cbuf_Init();
	}

	/* drop a game- or cgame-owned weapon-info block */
	if ( iWeaponInfoSource == 1 || iWeaponInfoSource == 2 ) {
		pWeaponInfoMemory = 0;
		iWeaponInfoSource = 0;
	}
#ifdef SINGLEPLAYER
	FS_PureServerSetLoadedPaks( "", "" );
#endif

	currentTime = Sys_Milliseconds();
	if ( currentTime - lastErrorTime < 100 ) {
		if ( ++errorCount > 3 ) {
			code = ERR_FATAL;
		}
	} else {
		errorCount = 0;
	}
	lastErrorTime = currentTime;

	if ( code == ERR_SERVERDISCONNECT || code == ERR_AUTOUPDATE || code == ERR_DROP
		 || code == ERR_DISCONNECT || code == ERR_NEED_CD ) {
		/* Errors raised while drawing bypass SCR_UpdateScreen's normal
		 * cleanup; clear this guard so subsequent frames can draw. */
		scr_updatingScreen = qfalse;
		com_errorCode = code;
		longjmp( abortframe, -1 );
	}

	CL_Shutdown();
	SV_Shutdown( va( "EXE_SERVER_FATAL_CRASHED\x15 \x14%s", errorMessageCopy ) );
	Hunk_ClearToStart();
	Com_Close();
	Sys_Error( "%s", com_errorMessage );
}


void Com_Quit_f( void ) {
	if ( !com_errorEntered ) {
#ifdef SINGLEPLAYER
		Hunk_ClearTempMemory();
		Hunk_ClearTempMemoryHigh();
#else
		Com_ClearTempMemory();
#endif
		Com_CleanupSkeletons();
		Sys_DestroySplashWindow();
		CL_Shutdown();
		SV_Shutdown( "EXE_SERVERQUIT" );
		Hunk_ClearToStart();
		Com_Close();
		FS_Shutdown( qtrue );
		FS_ShutdownServerPakNames();
		FS_ShutdownServerReferencedPaks();
	}

	Sys_Quit();
}

void Com_ParseCommandLine( char *commandLine ) {
	com_consoleLines[0] = commandLine;
	com_numConsoleLines = 1;

	while ( *commandLine ) {
		if ( *commandLine == '+' || *commandLine == '\n' ) {
			if ( com_numConsoleLines == MAX_CONSOLE_LINES ) {
				return;
			}
			com_consoleLines[com_numConsoleLines] = commandLine + 1;
			com_numConsoleLines++;
			*commandLine = 0;
		}
		commandLine++;
	}
}

qboolean Com_SafeMode( void ) {
	int i;

	for ( i = 0 ; i < com_numConsoleLines ; i++ ) {
		Cmd_TokenizeString( com_consoleLines[i] );
		if ( !Q_stricmp( Cmd_Argv( 0 ), "safe" )
			 || !Q_stricmp( Cmd_Argv( 0 ), "cvar_restart" ) ) {
			com_consoleLines[i][0] = 0;
			return qtrue;
		}
	}
	/* asked for when the game did not quit properly the last time */
	return com_safemode;
}

void Com_ForceSafeMode( void ) {
	com_safemode = 1;
}

void Com_StartupVariable( const char *match ) {
	int i;
	char    *s;
	cvar_t  *cv;

	for ( i = 0 ; i < com_numConsoleLines ; i++ ) {
		Cmd_TokenizeString( com_consoleLines[i] );
		if ( strcmp( Cmd_Argv( 0 ), "set" ) ) {
			continue;
		}

		s = Cmd_Argv( 1 );
		if ( !match || !strcmp( s, match ) ) {
			Cvar_Set( s, Cmd_Argv( 2 ) );
			cv = Cvar_Get( s, "", 0 );
			cv->flags |= CVAR_USER_CREATED;
		}
	}
}

qboolean Com_AddStartupCommands( void ) {
	int i;
	qboolean added;

	added = qfalse;
	for ( i = 0 ; i < com_numConsoleLines ; i++ ) {
		if ( !com_consoleLines[i] || !com_consoleLines[i][0] ) {
			continue;
		}
		if ( Q_stricmpn( com_consoleLines[i], "set", 3 ) ) {
			added = qtrue;
		}
		Cbuf_AddText( com_consoleLines[i] );
		Cbuf_AddText( "\n" );
	}
	return added;
}

void Info_Print( const char *s ) {
	char key[512];
	char value[512];
	char    *o;
	int l;

	if ( *s == '\\' ) {
		s++;
	}
	while ( *s ) {
		o = key;
		while ( *s && *s != '\\' )
			*o++ = *s++;

		l = o - key;
		if ( l < 20 ) {
			memset( o, ' ', 20 - l );
			key[20] = 0;
		} else {
			*o = 0;
		}
		Com_Printf( "%s", key );

		if ( !*s ) {
			Com_Printf( "MISSING VALUE\n" );
			return;
		}

		o = value;
		s++;
		while ( *s && *s != '\\' )
			*o++ = *s++;
		*o = 0;

		if ( *s ) {
			s++;
		}
		Com_Printf( "%s\n", value );
	}
}

void Com_InitJournaling( void ) {
	Com_StartupVariable( "journal" );
	com_journal = Cvar_Get( "journal", "0", CVAR_INIT );
	if ( !com_journal->integer ) {
		return;
	}

	if ( com_journal->integer == 1 ) {
		Com_Printf( "Journaling events\n" );
		com_journalDataFile = FS_FOpenFileWrite( "journal.dat" );
		com_journalFile = FS_FOpenFileWrite( "journaldata.dat" );
	} else if ( com_journal->integer == 2 ) {
		Com_Printf( "Replaying journaled events\n" );
		FS_FOpenFileRead( "journal.dat", &com_journalDataFile, qtrue );
		FS_FOpenFileRead( "journaldata.dat", &com_journalFile, qtrue );
	}

	if ( !com_journalDataFile || !com_journalFile ) {
		Cvar_Set( "com_journal", "0" );
		com_journalDataFile = 0;
		com_journalFile = 0;
		Com_Printf( "Couldn't open journal files\n" );
	}
}

sysEvent_t Com_GetRealEvent( void ) {
	int r;
	sysEvent_t ev;

	if ( com_journal->integer == 2 ) {
		r = FS_Read( &ev, sizeof( ev ), com_journalDataFile );
		if ( r != sizeof( ev ) ) {
			Com_Error( ERR_FATAL, "EXE_ERR_JOURNAL_FILE_READ" );
		}
		if ( ev.evPtrLength ) {
			ev.evPtr = Z_MallocInternal( ev.evPtrLength );
			r = FS_Read( ev.evPtr, ev.evPtrLength, com_journalDataFile );
			if ( r != ev.evPtrLength ) {
				Com_Error( ERR_FATAL, "EXE_ERR_JOURNAL_FILE_READ" );
			}
		}
	} else {
		ev = Sys_GetEvent();

		if ( com_journal->integer == 1 ) {
			r = FS_Write( &ev, sizeof( ev ), com_journalDataFile );
			if ( r != sizeof( ev ) ) {
				Com_Error( ERR_FATAL, "EXE_ERR_JOURNAL_FILE_WRITE" );
			}
			if ( ev.evPtrLength ) {
				r = FS_Write( ev.evPtr, ev.evPtrLength, com_journalDataFile );
				if ( r != ev.evPtrLength ) {
					Com_Error( ERR_FATAL, "EXE_ERR_JOURNAL_FILE_WRITE" );
				}
			}
		}
	}

	return ev;
}

void Com_InitPushEvent( void ) {
	memset( com_pushedEvents, 0, sizeof( com_pushedEvents ) );
	com_pushedEventsHead = 0;
	com_pushedEventsTail = 0;
}

void Com_PushEvent( sysEvent_t *event ) {
	sysEvent_t  *ev;

	ev = &com_pushedEvents[com_pushedEventsHead & ( MAX_PUSHED_EVENTS - 1 )];

	if ( com_pushedEventsHead - com_pushedEventsTail >= MAX_PUSHED_EVENTS ) {
		if ( !com_eventOverflowWarned ) {
			com_eventOverflowWarned = qtrue;
			Com_Printf( "WARNING: Com_PushEvent overflow\n" );
		}
		if ( ev->evPtr ) {
			Z_FreeInternal( ev->evPtr );
		}
		com_pushedEventsTail++;
	} else {
		com_eventOverflowWarned = qfalse;
	}

	*ev = *event;
	com_pushedEventsHead++;
}

#ifndef SINGLEPLAYER
/*
=================
Com_FreeEvents

Drops the pushed events, freeing their data, when quitting
=================
*/
void Com_FreeEvents( void ) {
	sysEvent_t ev;

	while ( com_pushedEventsHead > com_pushedEventsTail ) {
		ev = com_pushedEvents[com_pushedEventsTail & ( MAX_PUSHED_EVENTS - 1 )];
		com_pushedEventsTail++;
		if ( ev.evPtr ) {
			Z_FreeInternal( ev.evPtr );
		}
	}
}
#endif
sysEvent_t Com_GetEvent( void ) {
	if ( com_pushedEventsHead > com_pushedEventsTail ) {
		com_pushedEventsTail++;
		return com_pushedEvents[( com_pushedEventsTail - 1 ) & ( MAX_PUSHED_EVENTS - 1 )];
	}
	return Com_GetRealEvent();
}

void Com_RunAndTimeServerPacket( netadr_t *evFrom, msg_t *buf ) {
	int t1, t2, msec;

	t1 = 0;
	if ( com_speeds->integer ) {
		t1 = Sys_Milliseconds();
	}

	SV_PacketEvent( *evFrom, buf );

	if ( com_speeds->integer ) {
		t2 = Sys_Milliseconds();
		msec = t2 - t1;
		if ( com_speeds->integer == 3 ) {
			Com_Printf( "SV_PacketEvent time: %i\n", msec );
		}
	}
}

int Com_EventLoop( void ) {
	sysEvent_t ev;
	netadr_t evFrom;
	byte bufData[MAX_MSGLEN];
	msg_t buf;

	MSG_Init( &buf, bufData, sizeof( bufData ) );

	while ( 1 ) {
		ev = Com_GetEvent();

		if ( ev.evType == SE_NONE ) {
			while ( NET_GetLoopPacket( NS_CLIENT, &evFrom, &buf ) ) {
#ifdef SINGLEPLAYER
				CL_PacketEvent( evFrom, &buf );
#else
				CL_PacketEvent( evFrom, &buf, ev.evTime );
#endif
			}
			while ( NET_GetLoopPacket( NS_SERVER, &evFrom, &buf ) ) {
				if ( com_sv_running->integer ) {
					Com_RunAndTimeServerPacket( &evFrom, &buf );
				}
			}
			return ev.evTime;
		}

		switch ( ev.evType ) {
		default:
			Com_Error( ERR_FATAL, "\x15" "Com_EventLoop: bad event type %i", ev.evType );
			break;
		case SE_NONE:
			break;
		case SE_KEY:
			CL_KeyEvent( ev.evValue, ev.evValue2, ev.evTime );
			break;
		case SE_CHAR:
			CL_CharEvent( ev.evValue );
			break;
		case SE_MOUSE:
			CL_MouseEvent( ev.evValue, ev.evValue2, ev.evTime );
			break;
		case SE_JOYSTICK_AXIS:
			CL_JoystickEvent( ev.evValue, ev.evValue2, ev.evTime );
			break;
		case SE_CONSOLE:
			Cbuf_AddText( (char *)ev.evPtr );
			Z_FreeInternal( ev.evPtr );
			Cbuf_AddText( "\n" );
			break;
		case SE_PACKET:
			evFrom = *(netadr_t *)ev.evPtr;
			buf.cursize = ev.evPtrLength - sizeof( evFrom );
			if ( (unsigned int)buf.cursize > (unsigned int)buf.maxsize ) {
				Z_FreeInternal( ev.evPtr );
				Com_Printf( "Com_EventLoop: oversize packet\n" );
				continue;
			}
			memcpy( buf.data, (byte *)( (netadr_t *)ev.evPtr + 1 ), buf.cursize );
			Z_FreeInternal( ev.evPtr );
			if ( com_sv_running->integer ) {
				Com_RunAndTimeServerPacket( &evFrom, &buf );
			} else {
#ifdef SINGLEPLAYER
				CL_PacketEvent( evFrom, &buf );
#else
				CL_PacketEvent( evFrom, &buf, ev.evTime );
#endif
			}
			break;
		}
	}
}

int Com_Milliseconds( void ) {
	sysEvent_t ev;

	do {
		ev = Com_GetRealEvent();
		if ( ev.evType != SE_NONE ) {
			Com_PushEvent( &ev );
		}
	} while ( ev.evType != SE_NONE );

	return ev.evTime;
}

#ifndef SINGLEPLAYER
/*
================
Com_PumpMessageLoop

Queues the pending system events so a long operation keeps the window responsive
================
*/
void Com_PumpMessageLoop( void ) {
	sysEvent_t ev;

	ev = Com_GetRealEvent();
	while ( ev.evType != SE_NONE ) {
		Com_PushEvent( &ev );
		ev = Com_GetRealEvent();
	}
}
#endif

void Com_Error_f( void ) {
	if ( Cmd_Argc() > 1 ) {
		Com_Error( ERR_DROP, "\x15" "Testing drop error" );
	} else {
		Com_Error( ERR_FATAL, "\x15" "Testing fatal error" );
	}
}

void Com_Freeze_f( void ) {
	float s;
	int start, now;

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "freeze <seconds>\n" );
		return;
	}
	s = atof( Cmd_Argv( 1 ) );

	start = Com_Milliseconds();

	while ( 1 ) {
		now = Com_Milliseconds();
		if ( ( now - start ) * 0.001 > s ) {
			break;
		}
	}
}

void Com_Crash_f( void ) {
	*(int *)0 = 0x12345678;
}

#ifndef SINGLEPLAYER
char cl_cdkey[34] = "                " "                ";
char cl_cdkeychecksum[10] = "    ";

#define CDKEY_REGISTRY_KEY  "SOFTWARE\\Activision\\Call of Duty"

/* the key and its checksum, as stored in the registry */
#define CDKEY_REGISTRY_SIZE 21

static void Com_ClearCDKey( void ) {
	strcpy( cl_cdkey, "                " );
}

/*
=================
Com_ReadCDKey

The cd key lives in the registry, next to the installation's keys
=================
*/
void Com_ReadCDKey( void ) {
	HKEY hKey;
	DWORD type;
	DWORD size;
	char buffer[CDKEY_REGISTRY_SIZE];

	if ( RegOpenKeyA( HKEY_LOCAL_MACHINE, CDKEY_REGISTRY_KEY, &hKey ) != ERROR_SUCCESS ) {
		Com_ClearCDKey();
		return;
	}

	type = REG_SZ;
	size = sizeof( buffer );
	if ( RegQueryValueExA( hKey, "codkey", NULL, &type, (LPBYTE)buffer, &size ) != ERROR_SUCCESS ) {
		RegCloseKey( hKey );
		Com_ClearCDKey();
		return;
	}
	RegCloseKey( hKey );

	if ( size != sizeof( buffer ) ) {
		Com_ClearCDKey();
		return;
	}

	memcpy( cl_cdkey, buffer, 16 );
	cl_cdkey[16] = 0;
	memcpy( cl_cdkeychecksum, buffer + 16, 4 );
	cl_cdkeychecksum[4] = 0;

	if ( !CL_CDKeyValidate( cl_cdkey, cl_cdkeychecksum ) ) {
		Com_ClearCDKey();
	}
}

void Com_WriteCDKey( void ) {
	HKEY hKey;
	char buffer[CDKEY_REGISTRY_SIZE];

	if ( !CL_CDKeyValidate( cl_cdkey, cl_cdkeychecksum ) ) {
		Com_ClearCDKey();
		return;
	}

	if ( RegCreateKeyA( HKEY_LOCAL_MACHINE, CDKEY_REGISTRY_KEY, &hKey ) != ERROR_SUCCESS ) {
		return;
	}

	memcpy( buffer, cl_cdkey, 16 );
	memcpy( buffer + 16, cl_cdkeychecksum, 4 );
	buffer[20] = 0;
	RegSetValueExA( hKey, "codkey", 0, REG_SZ, (const BYTE *)buffer, sizeof( buffer ) );
	RegCloseKey( hKey );
}
#endif

int Com_ConfigureChecksum( const char *data, int len ) {
	int checksum;
	int i;

	checksum = 0;
	for ( i = 0 ; i < len ; i++ ) {
		checksum = data[i] + 31337 * checksum;
	}
	return ( checksum & 0x0FFFFFFF ) + 1;
}

qboolean Com_ConfigureFileChanged( void ) {
	void *buffer;
	int len;
	int checksum;

	len = FS_ReadFile( CONFIGURE_CSV, &buffer );
	if ( len < 0 ) {
		Com_Error( ERR_FATAL, "EXE_ERR_NOT_FOUND\x15" CONFIGURE_CSV );
	}

	checksum = Com_ConfigureChecksum( (const char *)buffer, len );
	FS_FreeFile( buffer );

	return Sys_ConfigureChecksumChanged( checksum );
}


void Com_SetRecommended( int restart ) {
	void        *buffer;
	char        *data;
	char        *tok;
	char        *p;
	int len, checksum;
	char cvarNames[256][128];
	char cvarValues[256][256];
	int numCvars;
	int i;
	int c;
	sysInfo_t info;
	sysInfo_t best;
	sysInfo_t row;
	qboolean rowIsNewBest;
	cvar_t *var;

	Com_Printf( "========= autoconfigure\n" );

	Sys_GetInfo( &info );
	info.cpuMHz = sys_info.cpuMHz * 1.02;
	if ( info.sysMB < 128 ) {
		info.sysMB = 128;
	} else {
		info.sysMB += 8;
	}
	if ( info.vidMB < 32 ) {
		info.vidMB = 32;
	}

	len = FS_ReadFile( CONFIGURE_CSV, &buffer );
	if ( len < 0 ) {
		Com_Error( ERR_FATAL, "EXE_ERR_NOT_FOUND\x15" CONFIGURE_CSV );
	}
	data = buffer;

	Com_BeginParseSession( CONFIGURE_CSV );
	Com_SetCSV( qtrue );

	numCvars = 0;
	best.cpuMHz = -1.0;
	best.sysMB = 0;
	best.vidMB = 0;

	/* the header is the first row that is not a comment */
	while ( 1 ) {
		tok = Com_Parse( &data );
		if ( !data ) {
			break;
		}
		if ( tok[0] && tok[0] != '#' ) {
			if ( !numCvars ) {
				if ( _stricmp( tok, "cpu mhz" ) ) {
					Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": \"cpu mhz\" should be the first column\n" );
				}
				if ( parseInfo->ungetReady ) {
					parseInfo->ungetReady = qfalse;
					if ( !parseInfo->spaceDelimited ) {
						tok = parseInfo->token;
						goto gotSysMb;
					}
					data = parseInfo->backup_text;
					parseInfo->lines = parseInfo->backup_lines;
				}
				tok = Com_ParseExt( &data, qfalse );
gotSysMb:
				if ( _stricmp( tok, "sys mb" ) ) {
					Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": \"sys mb\" should be the second column\n" );
				}
				if ( parseInfo->ungetReady ) {
					parseInfo->ungetReady = qfalse;
					if ( !parseInfo->spaceDelimited ) {
						tok = parseInfo->token;
						goto gotVidMb;
					}
					data = parseInfo->backup_text;
					parseInfo->lines = parseInfo->backup_lines;
				}
				tok = Com_ParseExt( &data, qfalse );
gotVidMb:
				if ( _stricmp( tok, "vid mb" ) ) {
					Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": \"vid mb\" should be the third column\n" );
				}
				while ( 1 ) {
					tok = Com_ParseOnLine( &data );
					if ( !data ) {
						Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": unexpected end-of-file" );
					}
					if ( !tok[0] ) {
						break;
					}
					if ( strlen( tok ) > 127 ) {
						Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": cvar name \"%s\" longer than %i\n", tok, 127 );
					}
					if ( numCvars >= sizeof( cvarNames ) / sizeof( cvarNames[0] ) ) {
						Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": more than %i cvars\n", 256 );
					}
					strcpy( cvarNames[numCvars++], tok );
				}
			} else {
				row.cpuMHz = atof( tok );
				if ( row.cpuMHz < 0.0 ) {
					Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": cpu mhz %g not allowed to be less than 0\n", row.cpuMHz );
				}
				if ( parseInfo->ungetReady ) {
					parseInfo->ungetReady = qfalse;
					if ( !parseInfo->spaceDelimited ) {
						tok = parseInfo->token;
						goto gotRowSysMb;
					}
					data = parseInfo->backup_text;
					parseInfo->lines = parseInfo->backup_lines;
				}
				tok = Com_ParseExt( &data, qfalse );
gotRowSysMb:
				row.sysMB = atoi( tok );
				if ( row.sysMB < 128 ) {
					Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": sys mb %i not allowed to be less than 128\n", row.sysMB );
				}
				if ( parseInfo->ungetReady ) {
					parseInfo->ungetReady = qfalse;
					if ( !parseInfo->spaceDelimited ) {
						tok = parseInfo->token;
						goto gotRowVidMb;
					}
					data = parseInfo->backup_text;
					parseInfo->lines = parseInfo->backup_lines;
				}
				tok = Com_ParseExt( &data, qfalse );
gotRowVidMb:
				row.vidMB = atoi( tok );
				if ( row.vidMB < 32 ) {
					Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": vid mb %i not allowed to be less than 32\n", row.vidMB );
				}

				rowIsNewBest = qfalse;
				if ( info.cpuMHz >= row.cpuMHz && info.sysMB >= row.sysMB && info.vidMB >= row.vidMB
					 && ( best.cpuMHz < info.cpuMHz
					   || ( best.cpuMHz == info.cpuMHz
						 && ( best.vidMB < info.vidMB
						   || ( best.vidMB == info.vidMB && best.sysMB < info.sysMB ) ) ) ) ) {
					rowIsNewBest = qtrue;
					best = row;
				}

				for ( i = 0 ; i < numCvars ; i++ ) {
					tok = Com_ParseOnLine( &data );
					if ( !data ) {
						Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": unexpected end-of-file" );
					}
					if ( !tok[0] ) {
						Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": missing entry for cvar '%s' in row %lg %i %i\n",
								   cvarNames[i], row.cpuMHz, row.sysMB, row.vidMB );
					}
					if ( strlen( tok ) > 255 ) {
						Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": entry '%s' for cvar '%s' in row %lg %i %i is longer than %i\n",
								   tok, cvarNames[i], row.cpuMHz, row.sysMB, row.vidMB, 255 );
					}
					if ( rowIsNewBest ) {
						strcpy( cvarValues[i], tok );
					}
				}

				tok = Com_ParseOnLine( &data );
				if ( tok[0] ) {
					Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": extra cvar value column(s) in row %lg %i %i\n",
							   row.cpuMHz, row.sysMB, row.vidMB );
				}
			}
		} else {
			Com_SkipRestOfLine( &data );
		}
	}

	Com_EndParseSession();

	checksum = Com_ConfigureChecksum( (const char *) buffer, len );

	FS_FreeFile( buffer );

	if ( best.cpuMHz >= 0.0 && best.sysMB && best.vidMB ) {
		Com_Printf( CONFIGURE_CSV ": using configuration %.0f cpu MHz %i sys MB %i vid MB\n",
					best.cpuMHz, best.sysMB, best.vidMB );

		Cbuf_AddText( "exec " CONFIGURE_CFG );
		Cbuf_Execute();

		for ( i = 0 ; i < numCvars ; i++ ) {
			Cvar_Set( cvarNames[i], cvarValues[i] );
			var = Cvar_FindVar( cvarNames[i] );
			var->flags |= CVAR_ARCHIVE;
		}

		Sys_SetConfigCvars( checksum );

		if ( restart ) {
			Cbuf_ExecuteText( EXEC_APPEND, "snd_restart\n" );
		}
	} else {
		Com_Error( ERR_FATAL, "\x15" CONFIGURE_CSV ": \x14" "EXE_ERR_COULDNT_CONFIGURE" "\x15" " %.0f cpu MHz %i sys MB %i vid MB\n",
				   sys_info.cpuMHz, sys_info.sysMB, sys_info.vidMB );
	}
}


#ifndef SINGLEPLAYER
/*
=================
Script_Init

The script system logs its errors whenever the console would show or log them
=================
*/
void Script_Init( void ) {
	Scr_Init( com_developer->integer || com_logfile->integer, com_developer_script->integer, com_developer->integer );
}
#endif
void Com_Init( char *commandLine ) {
	char    *s;

#ifdef SINGLEPLAYER
	Com_Printf( "%s %s build %s %s\n", "COD", "1.3", "win-x86", "Mar  2 2004" );
#else
	Com_Printf( "%s %s build %s %s\n", "COD MP", "1.5", "win-x86", "Nov 10 2004" );
#endif

	if ( setjmp( abortframe ) ) {
		Com_ErrorCleanup();
		Sys_Error( "Error during initialization" );
	}

	Com_InitPushEvent();

	Cvar_Init();

	Com_ParseCommandLine( commandLine );

	Swap_Init();
	Cbuf_Init();

	Cmd_Init();

	Com_StartupVariable( NULL );
	Com_StartupVariable( "developer" );

	CL_InitKeyCommands();

	FS_InitFilesystem();

	Com_InitJournaling();

#ifdef SINGLEPLAYER
	Cbuf_AddText( "exec default.cfg\n" );
	Cbuf_AddText( "exec language.cfg\n" );
	Cbuf_AddText( "exec config.cfg\n" );
	Cbuf_AddText( "exec autoexec.cfg\n" );
#else
	Cbuf_AddText( "exec default_mp.cfg\n" );
	Cbuf_AddText( "exec language.cfg\n" );
	Cbuf_AddText( "exec config_mp.cfg\n" );
	Cbuf_AddText( "exec autoexec_mp.cfg\n" );
#endif

	if ( Com_SafeMode() ) {
#ifdef SINGLEPLAYER
		Cbuf_AddText( "exec safemode.cfg\n" );
#else
		Cbuf_AddText( "exec safemode_mp.cfg\n" );
#endif
	}

	Cbuf_Execute();

	com_recommendedSet = Cvar_Get( "com_recommendedSet", "0", CVAR_ARCHIVE );
	if ( !com_recommendedSet->integer || Com_ConfigureFileChanged() ) {
		Com_SetRecommended( 0 );
		Cvar_Set( "com_recommendedSet", "1" );
	}
	if ( Sys_ShouldReconfigure() ) {
		Com_SetRecommended( 0 );
	}

	Com_StartupVariable( NULL );

	SEH_UpdateLanguageInfo();

#ifndef SINGLEPLAYER
	com_dedicated = Cvar_Get( "dedicated", "0", CVAR_LATCH );
	if ( com_dedicated->integer ) {
		Sys_HideSplashWindow();
		Sys_ShowConsole( 1, qtrue );
		Sys_DeleteInstanceMarker();
	}
#endif

	Com_InitHunkMemory();

	cvar_modifiedFlags &= ~CVAR_ARCHIVE;

#ifdef SINGLEPLAYER
	com_maxfps = Cvar_Get( "com_maxfps", "0", CVAR_ARCHIVE );
#else
	com_maxfps = Cvar_Get( "com_maxfps", "85", CVAR_ARCHIVE );
#endif
	com_developer = Cvar_Get( "developer", "0", CVAR_TEMP );
	com_developer_script = Cvar_Get( "developer_script", "0", CVAR_TEMP );
	com_logfile = Cvar_Get( "logfile", "0", 0 );
	com_statmon = Cvar_Get( "com_statmon", "0", 0 );
#ifdef SINGLEPLAYER
	com_timescale = Cvar_Get( "timescale", "1", CVAR_CHEAT | CVAR_SYSTEMINFO );
#else
	com_timescale = Cvar_Get( "timescale", "1", CVAR_CHEAT | CVAR_WOLFINFO );
#endif
	com_fixedtime = Cvar_Get( "fixedtime", "0", CVAR_CHEAT );
	com_viewlog = Cvar_Get( "viewlog", "0", CVAR_CHEAT );
	com_speeds = Cvar_Get( "com_speeds", "0", 0 );

#ifdef SINGLEPLAYER
	cl_paused = Cvar_Get( "cl_paused", "0", 0 );
#else
	sv_paused = Cvar_Get( "sv_paused", "0", CVAR_ROM );
	cl_paused = Cvar_Get( "cl_paused", "0", CVAR_ROM );
#endif
	com_sv_running = Cvar_Get( "sv_running", "0", CVAR_ROM );
	com_cl_running = Cvar_Get( "cl_running", "0", CVAR_ROM );
	com_introPlayed = Cvar_Get( "com_introplayed", "0", CVAR_ARCHIVE );
	com_animCheck = Cvar_Get( "com_animCheck", "0", 0 );
#ifdef SINGLEPLAYER
	com_dumpingdxf = Cvar_Get( "com_dumpingdxf", "0", 0 );
#endif

	com_hunkMeminfoRunningTotal = 0;

#ifndef SINGLEPLAYER
	if ( com_dedicated->integer && !com_viewlog->integer ) {
		Cvar_Set( "viewlog", "1" );
	}
#endif

	if ( com_developer && com_developer->integer ) {
		Cmd_AddCommand( "error", Com_Error_f );
		Cmd_AddCommand( "crash", Com_Crash_f );
		Cmd_AddCommand( "freeze", Com_Freeze_f );
	}
	Cmd_AddCommand( "quit", Com_Quit_f );
	Cmd_AddCommand( "writeconfig", Com_WriteConfig_f );
	Cmd_AddCommand( "writedefaults", Com_WriteDefaults_f );

#ifdef SINGLEPLAYER
	s = va( "%s %s build %s %s", "COD", "1.3", getBuildNumber(), "win-x86" );
	com_version = Cvar_Get( "version", s, CVAR_ROM );
	com_shortversion = Cvar_Get( "shortversion", "1.3", CVAR_ROM | CVAR_SERVERINFO );
#else
	s = va( "%s %s build %s %s", "COD MP", "1.5", getBuildNumber(), "win-x86" );
	com_version = Cvar_Get( "version", s, CVAR_ROM );
	com_shortversion = Cvar_Get( "shortversion", "1.5", CVAR_ROM | CVAR_SERVERINFO );
#endif

	Sys_Init();

#ifdef SINGLEPLAYER
	Netchan_Init();

	Scr_Init( com_developer->integer, com_developer_script->integer );
#else
	Netchan_Init( Com_Milliseconds() & 0xffff );

	Script_Init();
#endif

	{
		XAnimInit();
		DObjInit();
	}

	VM_Init();

	SV_Init();
#ifdef SINGLEPLAYER
	CL_Init();
	Sys_ShowConsole( com_viewlog->integer, qfalse );
#else
	NET_Init();

	com_dedicated->modified = qfalse;
	if ( !com_dedicated->integer ) {
		CL_Init();
		Sys_ShowConsole( com_viewlog->integer, qfalse );
	}
#endif

	com_frameTime = Com_Milliseconds();

	Com_AddStartupCommands();

	Cvar_Set( "r_uiFullScreen", "1" );

	CL_StartHunkUsers();

#ifdef SINGLEPLAYER
	Sys_ShowConsole( com_viewlog->integer, qfalse );
#else
	if ( !com_dedicated->integer ) {
		Sys_ShowConsole( com_viewlog->integer, qfalse );
	}
#endif

#ifdef SINGLEPLAYER
	if ( !com_introPlayed->integer )
#else
	if ( !com_dedicated->integer && !com_introPlayed->integer )
#endif
	{
#ifndef SINGLEPLAYER
		Cvar_Set( com_introPlayed->name, "1" );
#endif
		Cbuf_AddText( "cinematic atvi.RoQ\n" );
#ifdef SINGLEPLAYER
		Cvar_Set( "nextmap", "cinematic iw_logo.roq; set nextmap cinematic cod_intro.roq" );
#else
		Cvar_Set( "nextmap", "cinematic iw_logo.roq" );
#endif
	}

	Cvar_Set( "com_statmon", "0" );

	com_fullyInitialized = qtrue;
	Com_Printf( "--- Common Initialization Complete ---\n" );
}

void Com_WriteConfigToFile( const char *filename ) {
	fileHandle_t f;

	f = FS_FOpenFileWrite( filename );
	if ( !f ) {
		Com_Printf( "Couldn't write %s.\n", filename );
		return;
	}

	FS_Printf( f, "// generated by Call of Duty, do not modify\n" );
	Key_WriteBindings( f );
	Cvar_WriteVariables( f );
	FS_FCloseFile( f );
}

void Com_WriteDefaultsToFile( const char *filename ) {
	fileHandle_t f;

	f = FS_FOpenFileWrite( filename );
	if ( !f ) {
		Com_Printf( "Couldn't write %s.\n", filename );
		return;
	}

	FS_Printf( f, "// generated by Call of Duty, do not modify\n" );
	Cvar_WriteDefaults( f );
	FS_FCloseFile( f );
}

void Com_WriteConfiguration( void ) {
	if ( !com_fullyInitialized ) {
		return;
	}

	if ( !( cvar_modifiedFlags & CVAR_ARCHIVE ) ) {
		return;
	}
	cvar_modifiedFlags &= ~CVAR_ARCHIVE;

	Com_WriteConfigToFile( CONFIG_NAME );
}

void Com_WriteConfig_f( void ) {
	char filename[MAX_QPATH];

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: writeconfig <filename>\n" );
		return;
	}

	Q_strncpyz( filename, Cmd_Argv( 1 ), sizeof( filename ) );
	Com_DefaultExtension( filename, sizeof( filename ), ".cfg" );
	Com_Printf( "Writing %s.\n", filename );
	Com_WriteConfigToFile( filename );
}

void Com_WriteDefaults_f( void ) {
	char filename[MAX_QPATH];

	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "Usage: writedefaults <filename>\n" );
		return;
	}

	Q_strncpyz( filename, Cmd_Argv( 1 ), sizeof( filename ) );
	Com_DefaultExtension( filename, sizeof( filename ), ".cfg" );
	Com_Printf( "Writing %s.\n", filename );
	Com_WriteDefaultsToFile( filename );
}

#ifdef SINGLEPLAYER
int Com_ModifyMsec( int msec ) {
	int clampTime;

	if ( com_fixedtime->integer ) {
		msec = com_fixedtime->integer;
	} else if ( com_timescale->value ) {
		msec *= com_timescale->value;
	}

	if ( msec < 1 && com_timescale->value ) {
		msec = 1;
	}

	if ( !com_sv_running->integer ) {
		clampTime = 5000;
	} else {
		clampTime = 200;
	}

	if ( msec > clampTime ) {
		msec = clampTime;
	}

	return msec;
}
#else
int Com_ModifyMsec( int msec ) {
	if ( com_timescale->value < 0 ) {
		Cvar_Set( "timescale", "0" );
	}

	if ( com_fixedtime->integer ) {
		msec = com_fixedtime->integer;
	} else {
		msec *= com_timescale->value;
	}

	if ( msec < 1 && com_timescale->value ) {
		msec = 1;
	}

	return msec;
}

/*
================
Com_ClampMsec

Caps the real frame time; the server and the client each scale it themselves
================
*/
int Com_ClampMsec( int msec ) {
	int clampTime;

	if ( com_dedicated->integer ) {
		if ( msec > 500 && msec < 500000 ) {
			Com_Printf( "Hitch warning: %i msec frame time\n", msec );
		}
		clampTime = 5000;
	} else if ( !com_sv_running->integer ) {
		clampTime = 5000;
	} else {
		clampTime = 200;
	}

	if ( msec > clampTime ) {
		msec = clampTime;
	}

	return msec;
}
#endif

void Com_Frame( void ) {
#ifdef SINGLEPLAYER
	int msec, minMsec;
#else
	int msec, minMsec, frameMsec;
#endif
	int timeBeforeFirstEvents, timeBeforeServer, timeBeforeEvents, timeBeforeClient, timeAfter;

	if ( setjmp( abortframe ) ) {
		Com_ErrorCleanup();
		return;
	}

	timeBeforeFirstEvents = 0;
	timeBeforeServer = 0;
	timeBeforeEvents = 0;
	timeBeforeClient = 0;
	timeAfter = 0;

	Com_WriteConfiguration();

	if ( com_statmon->integer && fs_loadingMode ) {
		StatMon_Warning( 1, 3000, "gfx/2d/warning@file.jpg" );
		fs_loadingMode = 0;
	}

	if ( com_viewlog->modified ) {
#ifdef SINGLEPLAYER
		Sys_ShowConsole( com_viewlog->integer, qfalse );
#else
		if ( !com_dedicated->value ) {
			Sys_ShowConsole( com_viewlog->integer, qfalse );
		}
#endif
		com_viewlog->modified = qfalse;
	}

	SetAnimCheck( com_animCheck->integer );

	if ( com_speeds->integer ) {
		timeBeforeFirstEvents = Sys_Milliseconds();
	}

	minMsec = 1;
#ifdef SINGLEPLAYER
	if ( com_maxfps->integer > 0 )
#else
	if ( com_maxfps->integer > 0 && !com_dedicated->integer )
#endif
	{
		minMsec = 1000 / com_maxfps->integer;
	}
	do {
		com_frameTime = Com_EventLoop();
		if ( com_lastFrameTime > com_frameTime ) {
			com_lastFrameTime = com_frameTime;
		}
		msec = com_frameTime - com_lastFrameTime;
	} while ( msec < minMsec );

	Cbuf_Execute();

	com_lastFrameTime = com_frameTime;

#ifdef SINGLEPLAYER
	msec = Com_ModifyMsec( msec );
#else
	msec = Com_ClampMsec( msec );
	frameMsec = Com_ModifyMsec( msec );
#endif

	if ( com_speeds->integer ) {
		timeBeforeServer = Sys_Milliseconds();
	}

	SV_Frame( msec );

#ifdef SINGLEPLAYER
		if ( com_speeds->integer ) {
			timeBeforeEvents = Sys_Milliseconds();
		}
		Com_EventLoop();
		Cbuf_Execute();

		if ( com_speeds->integer ) {
			timeBeforeClient = Sys_Milliseconds();
		}
		CL_Frame( msec );

		if ( com_statmon->integer || com_speeds->integer ) {
			int last = com_lastStatmonTime;

			com_lastStatmonTime = Sys_Milliseconds();
			if ( com_statmon->integer && com_lastStatmonTime - last > 33 && last ) {
				StatMon_Warning( 0, 3000, "gfx/2d/warning@fps.jpg" );
			}
			if ( com_speeds->integer ) {
				timeAfter = com_lastStatmonTime;
			}
		}
#else
	if ( com_dedicated->modified ) {
		int wasDedicated = com_dedicated->integer;

		Cvar_Get( "dedicated", "0", 0 );
		com_dedicated->modified = qfalse;
		if ( !com_dedicated->integer ) {
			if ( !Sys_CheckCrashOrRerun() ) {
				Com_Printf( "cannot become non-dedicated, since a non-dedicated game is already running\n" );
				Cvar_Set( "dedicated", va( "%i", wasDedicated ) );
				Cvar_Get( "dedicated", "1", 0 );
				com_dedicated->modified = qfalse;
			} else {
				SV_RemoveDedicatedCommands();
				CL_Init();
				CL_StartHunkUsers();
				Sys_ShowConsole( com_viewlog->integer, qfalse );
			}
		} else {
			CL_Shutdown();
			Sys_ShowConsole( 1, qtrue );
			Sys_DeleteInstanceMarker();
			SV_AddDedicatedCommands();
		}
	}

	if ( !com_dedicated->integer ) {
		if ( com_speeds->integer ) {
			timeBeforeEvents = Sys_Milliseconds();
		}
		Com_EventLoop();
		Cbuf_Execute();

		if ( com_speeds->integer ) {
			timeBeforeClient = Sys_Milliseconds();
		}
		CL_Frame( frameMsec, msec );

		if ( com_statmon->integer || com_speeds->integer ) {
			int last = com_lastStatmonTime;

			com_lastStatmonTime = Sys_Milliseconds();
			if ( com_statmon->integer && com_lastStatmonTime - last > 33 && last ) {
				StatMon_Warning( 0, 3000, "gfx/2d/warning@fps.jpg" );
			}
			if ( com_speeds->integer ) {
				timeAfter = com_lastStatmonTime;
			}
		}
	}
#endif

	if ( com_speeds->integer ) {
		int all, sv, ev, cl;

		all = timeAfter - timeBeforeServer;
		sv = timeBeforeEvents - timeBeforeServer - time_frontend;
		ev = timeBeforeClient + timeBeforeServer - timeBeforeFirstEvents - timeBeforeEvents;
		cl = timeAfter - timeBeforeClient - ( time_backend + time_game );

		Com_Printf( "frame:%i all:%3i sv:%3i ev:%3i cl:%3i gm:%3i rf:%3i bk:%3i\n",
					com_frameNumber, all, sv, ev, cl, time_frontend, time_backend, time_game );
	}

	com_frameNumber++;
}

void Com_ShutdownDObj( void );

/*
=================
Com_Close

Shuts down the animation and script systems, and closes the logfile and journal
=================
*/
void Com_Close( void ) {
	Com_ShutdownDObj();
	DObjShutdown();
	XAnimShutdown();
	Scr_Shutdown();

	if ( logfile ) {
		FS_FCloseFile( logfile );
		logfile = 0;
	}

	if ( com_journalDataFile ) {
		FS_FCloseFile( com_journalDataFile );
		com_journalDataFile = 0;
	}
}

void Field_Clear( field_t *edit ) {
	memset( edit->buffer, 0, sizeof( edit->buffer ) );
	edit->cursor = 0;
	edit->scroll = 0;
	edit->widthInChars = sizeof( edit->buffer );
}

static void FindMatches( const char *s ) {
	int i;

	if ( Q_stricmpn( s, completionString, strlen( completionString ) ) ) {
		return;
	}
	matchCount++;
	if ( matchCount == 1 ) {
		Q_strncpyz( shortestMatch, s, sizeof( shortestMatch ) );
		return;
	}

	/* cut shortestMatch to the amount common with s */
	for ( i = 0 ; s[i] ; i++ ) {
		if ( tolower( shortestMatch[i] ) != tolower( s[i] ) ) {
			shortestMatch[i] = 0;
		}
	}
}

static void PrintMatches( const char *s ) {
	if ( !Q_stricmpn( s, shortestMatch, strlen( shortestMatch ) ) ) {
		Com_Printf( "    %s\n", s );
	}
}

static void keyConcatArgs( void ) {
	int  i;
	char *arg;

	for ( i = 1 ; i < Cmd_Argc() ; i++ ) {
		Q_strcat( completionField->buffer, sizeof( completionField->buffer ), " " );
		arg = Cmd_Argv( i );
		while ( *arg ) {
			if ( *arg == ' ' ) {
				Q_strcat( completionField->buffer, sizeof( completionField->buffer ), "\"" );
				break;
			}
			arg++;
		}
		Q_strcat( completionField->buffer, sizeof( completionField->buffer ), Cmd_Argv( i ) );
		if ( *arg == ' ' ) {
			Q_strcat( completionField->buffer, sizeof( completionField->buffer ), "\"" );
		}
	}
}

static void ConcatRemaining( const char *src, const char *start ) {
	char *str;

	str = strstr( src, start );
	if ( !str ) {
		keyConcatArgs();
		return;
	}

	str += strlen( start );
	Q_strcat( completionField->buffer, sizeof( completionField->buffer ), str );
}

void Field_CompleteCommand( field_t *field ) {
	field_t temp;

	completionField = field;

	Cmd_TokenizeString( completionField->buffer );

	completionString = Cmd_Argv( 0 );
	if ( completionString[0] == '\\' || completionString[0] == '/' ) {
		completionString++;
	}
	matchCount = 0;
	shortestMatch[0] = 0;

	if ( strlen( completionString ) == 0 ) {
		return;
	}

	Cmd_CommandCompletion( FindMatches );
	Cvar_CommandCompletion( FindMatches );

	if ( matchCount == 0 ) {
		return;
	}

	Com_Memcpy( &temp, completionField, sizeof( field_t ) );

	if ( matchCount == 1 ) {
		Com_sprintf( completionField->buffer, sizeof( completionField->buffer ), "\\%s", shortestMatch );
		if ( Cmd_Argc() == 1 ) {
			Q_strcat( completionField->buffer, sizeof( completionField->buffer ), " " );
		} else {
			ConcatRemaining( temp.buffer, completionString );
		}
		completionField->cursor = strlen( completionField->buffer );
		return;
	}

	Com_sprintf( completionField->buffer, sizeof( completionField->buffer ), "\\%s", shortestMatch );
	completionField->cursor = strlen( completionField->buffer );
	ConcatRemaining( temp.buffer, completionString );

	Com_Printf( "]%s\n", completionField->buffer );

	Cmd_CommandCompletion( PrintMatches );
	Cvar_CommandCompletion( PrintMatches );
}


unsigned short clientObjMap[MAX_CLIENT_DOBJS];
unsigned short serverObjMap[MAX_GENTITIES];
byte objAlloced[MAX_DOBJS / 4];
DObj objBuf[MAX_DOBJS];
int com_lastDObjIndex;

int g_bDObjInited;


DObj *Com_GetClientDObj( int handle ) {
	short index;

	index = clientObjMap[handle];
	if ( index ) {
		return &objBuf[index];
	}
	return NULL;
}

DObj *Com_GetServerDObj( int handle ) {
	short index;

	index = serverObjMap[handle];
	if ( index ) {
		return &objBuf[index];
	}
	return NULL;
}

int Com_GetFreeDObjIndex( void ) {
	int index;

	for ( index = com_lastDObjIndex + 1; index < MAX_DOBJS; index++ ) {
		if ( !( objAlloced[index >> 2] & ( 3 << ( 2 * ( index & 3 ) ) ) ) ) {
			com_lastDObjIndex = index;
			return index;
		}
	}
	for ( index = 1; index <= com_lastDObjIndex; index++ ) {
		if ( !( objAlloced[index >> 2] & ( 3 << ( 2 * ( index & 3 ) ) ) ) ) {
			com_lastDObjIndex = index;
			return index;
		}
	}
	Com_Error( ERR_DROP, "\x15" "No free DObjs" );
	return 0;
}

void Com_ShutdownDObj( void ) {
	if ( g_bDObjInited ) {
		g_bDObjInited = 0;
	}
}

void Com_InitDObj( void ) {
	Com_Memset( objAlloced, 0, sizeof( objAlloced ) );
	Com_Memset( clientObjMap, 0, sizeof( clientObjMap ) );
	Com_Memset( serverObjMap, 0, sizeof( serverObjMap ) );
	com_lastDObjIndex = 1;
	g_bDObjInited = 1;
}

void Com_Restart( void ) {
	Com_ShutdownDObj();

	DObjShutdown();
	XAnimShutdown();
	Scr_Shutdown();

#ifdef SINGLEPLAYER
	Scr_Init( com_developer->integer, com_developer_script->integer );
#else
	Script_Init();
#endif

	XAnimInit();

	DObjInit();

	Com_InitDObj();
}


#define MT_TYPE_ANIMTREE    5

void Com_ClientDObjCreate( const DObjModel *models, unsigned short modelCount, XAnimTree *tree,
						   int handle, unsigned short scrNotifyId ) {
	int index;

	index = Com_GetFreeDObjIndex();

	objAlloced[index >> 2] |= (byte)( 1 << ( 2 * ( index & 3 ) ) );
	clientObjMap[handle] = (unsigned short)index;

	DObjCreate( models, modelCount, tree,
				&objBuf[index], scrNotifyId );
}

void Com_ServerDObjCreate( const DObjModel *models, unsigned short modelCount, XAnimTree *tree,
						   int handle, unsigned short scrNotifyId ) {
	int index;

	index = Com_GetFreeDObjIndex();

	objAlloced[index >> 2] |= (byte)( 2 << ( 2 * ( index & 3 ) ) );
	serverObjMap[handle] = (unsigned short)index;

	DObjCreate( models, modelCount, tree,
				&objBuf[index], scrNotifyId );
}

void Com_SafeClientDObjFree( int handle, unsigned int releaseTree ) {
	int  index;

	index = (short)clientObjMap[handle];
	if ( !index ) {
		return;
	}
	clientObjMap[handle] = 0;

	objAlloced[index >> 2] &= ~( 1 << ( 2 * ( index & 3 ) ) );
	if ( !( objAlloced[index >> 2] & ( 3 << ( 2 * ( index & 3 ) ) ) ) ) {
		DObjFree( &objBuf[index], releaseTree );
	}
}

void Com_SafeServerDObjFree( int handle, unsigned int releaseTree ) {
	int  index;

	index = (short)serverObjMap[handle];
	if ( !index ) {
		return;
	}
	serverObjMap[handle] = 0;

	objAlloced[index >> 2] &= ~( 2 << ( 2 * ( index & 3 ) ) );
	if ( !( objAlloced[index >> 2] & ( 3 << ( 2 * ( index & 3 ) ) ) ) ) {
		DObjFree( &objBuf[index], releaseTree );
	}
}

void Com_TransferDObjs( void ) {
	int  i;
	int  index;

	for ( i = 0; i < MAX_GENTITIES; i++ ) {
		index = (short)clientObjMap[i];
		if ( index ) {
			objAlloced[index >> 2] &= ~( 1 << ( 2 * ( index & 3 ) ) );
			clientObjMap[i] = 0;
			if ( !( objAlloced[index >> 2] & ( 3 << ( 2 * ( index & 3 ) ) ) ) ) {
				DObjFree( &objBuf[index], 0 );
			}
		}

		index = (short)serverObjMap[i];
		clientObjMap[i] = (unsigned short)index;
		if ( index ) {
			objAlloced[index >> 2] |=
				(byte)( 1 << ( 2 * ( index & 3 ) ) );
		}
	}
}

void *Hunk_AllocXAnimCreateTree( int size ) {
	return Hunk_AllocLowInternal( size );
}

void *Hunk_AllocXModelPrecache( int size ) {
	return Hunk_AllocInternal( size );
}

void *Hunk_AllocXModelPrecacheMesh( int size ) {
	return Hunk_AllocInternal( size );
}


void *Com_XAnimCreateTree( void *anims ) {
	return XAnimCreateTree( anims, Hunk_AllocXAnimCreateTree );
}

void *MT_AllocAnimTree( int size ) {
	return MT_Alloc( size, MT_TYPE_ANIMTREE );
}

void *Com_XAnimCreateSmallTree( void *anims ) {
	return XAnimCreateTree( anims, MT_AllocAnimTree );
}

void Com_XAnimFreeSmallTree( void *tree ) {
	const XAnimTree *t = (const XAnimTree *)tree;
	int nodeCount = t->anims->size;
	XAnimTreeLayout layout;
	int size;

#ifdef SINGLEPLAYER
	layout.headerSize = 2 * nodeCount + 8;
#else
	layout.headerSize = 2 * nodeCount + 12;
#endif
	layout.remapCount = 3 * nodeCount + 1;
	size = layout.headerSize + 2 * layout.remapCount;

#ifdef SINGLEPLAYER
	MT_FreeIndex(
		(unsigned short)( (MemoryNode *)tree - nodes ),
		size );
#else
	MT_Free( tree, size );
#endif
}

void *Com_GetWeaponInfoMemory( int size, int *pPrevOwner, int owner ) {
	void *result;

	if ( size <= 0 )
		return 0;

	result = (void *)pWeaponInfoMemory;
	if ( pWeaponInfoMemory ) {
		*pPrevOwner = iWeaponInfoSource;
		if ( !iWeaponInfoSource )
			iWeaponInfoSource = owner;
	} else {
		result = (void *)Hunk_AllocLowInternal( size );
		pWeaponInfoMemory = (int)result;
		*pPrevOwner = 0;
		iWeaponInfoSource = owner;
	}
	return result;
}

void Com_FreeWeaponInfoMemory( int owner, int iSource ) {
	if ( owner == iWeaponInfoSource ) {
		if ( !iSource )
			pWeaponInfoMemory = 0;
		iWeaponInfoSource = 0;
	}
}

qboolean Com_SaveCvarsToBuffer( const char **cvarNames, int cvarCount,
										char *buffer, int bufferSize ) {
	int i;
	int written;

	for ( i = 0; i < cvarCount; i++ ) {
		written = _snprintf( buffer, (size_t)bufferSize, "%s \"%s\"\n",
							 cvarNames[i], Cvar_VariableString( cvarNames[i] ) );
		if ( written < 0 ) {
			return qfalse;      /* buffer full */
		}
		buffer += written;
		bufferSize -= written;
	}
	return qtrue;
}

qboolean Com_LoadCvarsFromBuffer( const char **cvarNames, int cvarCount,
										  char *text, const char *filename ) {
	byte seen[65536];
	char *token;
	int found;
	int i;

	memset( seen, 0, cvarCount );
	found = 0;

	Com_BeginParseSession( filename );

	for ( ;; ) {
		token = Com_Parse( &text );
		if ( !*token ) {
			break;
		}

		for ( i = 0; i < cvarCount; i++ ) {
			if ( !_stricmp( token, cvarNames[i] ) ) {
				Cvar_Set( cvarNames[i], Com_ParseOnLine( &text ) );
				if ( !seen[i] ) {
					seen[i] = 1;
					found++;
				}
				goto skipLine;
			}
		}
		Com_Printf( "^3WARNING: unknown cvar '%s' in file '%s'\n",
					token, filename );
skipLine:
		Com_SkipRestOfLine( &text );
	}

	Com_EndParseSession();

	if ( found == cvarCount ) {
		return qtrue;
	}
	Com_Printf( "^1ERROR: the following cvars were not specified in file '%s'\n",
				filename );
	for ( i = 0; i < cvarCount; i++ ) {
		if ( !seen[i] ) {
			Com_Printf( "^1  %s\n", cvarNames[i] );
		}
	}
	return qfalse;
}

/* infoParms starts with the surface types, whose number is in the upper bits of
   surfaceFlags; the last one, "opaqueglass", is the same type as "glass" */
#define NUM_SURFACE_TYPES 23
#define NUM_MATCHABLE_SURFACE_TYPES ( NUM_SURFACE_TYPES - 1 )

/*
=================
Com_SurfaceTypeFromName
=================
*/
int Com_SurfaceTypeFromName( const char *name ) {
	int i;

	if ( !_stricmp( name, "default" ) ) {
		return 0;
	}

	for ( i = 0 ; i < (int)NUM_MATCHABLE_SURFACE_TYPES ; i++ ) {
		if ( !_stricmp( name, infoParms[i].name ) ) {
			return ( infoParms[i].surfaceFlags >> 20 ) & 0x1F;
		}
	}

	return -1;
}

/*
=================
Com_SurfaceTypeToName
=================
*/
const char *Com_SurfaceTypeToName( int type ) {
	if ( type <= 0 || type >= (int)NUM_SURFACE_TYPES ) {
		return "default";
	}
	return infoParms[type - 1].name;
}

int Com_AddToString( const char *src, char *msg, int len, int maxlen, int mayAddQuotes ) {
	int addQuotes;
	int i;

	addQuotes = 0;
	if ( mayAddQuotes ) {
#ifdef SINGLEPLAYER
		for ( i = 0 ; i < maxlen - len && src[i] ; i++ ) {
			if ( src[i] <= ' ' ) {
				addQuotes = 1;
				break;
			}
		}
#else
		if ( src[0] ) {
			for ( i = 0 ; i < maxlen - len && src[i] ; i++ ) {
				if ( src[i] <= ' ' ) {
					addQuotes = 1;
					break;
				}
			}
		} else {
			addQuotes = 1;
		}
#endif
		if ( addQuotes && len < maxlen ) {
			msg[len++] = '"';
		}
	}

	for ( i = 0 ; len < maxlen && src[i] ; i++ ) {
		msg[len++] = src[i];
	}

	if ( addQuotes && len < maxlen ) {
		msg[len++] = '"';
	}

	return len;
}
