#include <windows.h>
#include <tlhelp32.h>
#include <direct.h>

#include "../qcommon/qcommon.h"
#include "../qcommon/win_vars.h"
#ifndef SINGLEPLAYER
#include "../qcommon/pb_engine.h"
#include "../universal/files_local.h"
#endif

char sys_cdRootPath[MAX_OSPATH];
unsigned char FileName[32];   /* the single-instance marker file name */
cvar_t *sys_cpuMHz;
cvar_t *sys_sysMB;
cvar_t *sys_vidMB;
sysInfo_t sys_info;
int sys_hasSSE;
int sys_monkeySpank;
int eventHead;
int eventTail;
char         commandLine[1024];
int          sys_exeChecksum;   /* passed on the "monkey" rerun command line */

#define SYS_MB_YESNO            0x04
#define SYS_MB_ICONINFORMATION  0x40
#define SYS_IDYES               6

#define SEH_LOCALIZATION_SIZE   4096

static struct {
	int  base;
	int  table;
	char buffer[SEH_LOCALIZATION_SIZE];
} seh_localization;


int Win_InitLocalization( void ) {
	FILE *f;
	int   len;
	int   i;
	int   language;

	seh_localization.base = 0;
	seh_localization.table = 0;

	f = fopen( "localization.txt", "r" );
	if ( !f ) {
		return 0;
	}

	fseek( f, 0, SEEK_END );
	len = ftell( f );
	fseek( f, 0, SEEK_SET );

	seh_localization.base = (int) seh_localization.buffer;
	len = (int) fread( seh_localization.buffer, 1, len, f );
	fclose( f );

	if ( !len ) {
		seh_localization.base = 0;
		return 0;
	}

	( (char *) seh_localization.base )[len] = 0;
	language = 0;
	for ( i = 0; ( (char *) seh_localization.base )[i]; i++ ) {
		if ( ( (char *) seh_localization.base )[i] == '\n' ) {
			( (char *) seh_localization.base )[i] = 0;
			seh_localization.table = seh_localization.base + i + 1;
			SEH_GetLanguageIndexForName( (char *) seh_localization.base, &language );
			break;
		}
	}
	return language;
}

int Win_ShutdownLocalization() {
	int result;

	result = 0;
	seh_localization.base = 0;
	seh_localization.table = 0;
	return result;
}

char *SEH_LocalizeIdentity( const char *text ) {
	return va( "%s", text );
}

char *Win_LocalizeRef( const char *key ) {
	char *data_p;
	char *token;
	int   matched;

	/* with no table loaded the key is echoed back */
	Com_BeginParseSession( "localization" );
	data_p = (char *) seh_localization.table;

	for ( ;; ) {
		token = Com_Parse( &data_p );
		if ( !*token ) {
			break;
		}
		matched = ( strcmp( token, key ) == 0 );

		token = Com_Parse( &data_p );
		if ( !*token ) {
			break;
		}
		if ( matched ) {
			Com_EndParseSession();
			return va( "%s", token );
		}
	}

	Com_EndParseSession();
	return va( "%s", key );
}

void Sys_GetInfo( sysInfo_t *info ) {
	*info = sys_info;
}

int Sys_UpdateForConfigChange( void ) {
	return MessageBoxA( 0, Win_LocalizeRef( "WIN_CONFIGURE_UPDATED_BODY" ),
	                    Win_LocalizeRef( "WIN_CONFIGURE_UPDATED_TITLE" ),
	                    MB_YESNO | MB_ICONINFORMATION ) == IDYES;
}

int Sys_ConfigureChecksumChanged( int checksum ) {
	cvar_t     *sum;
	int        result = 0;

	sum = Cvar_Get( "sys_configSum", "0", CVAR_ARCHIVE | CVAR_ROM );
	if ( sum->integer && sum->integer != checksum ) {
		result = MessageBoxA( 0, Win_LocalizeRef( "WIN_CONFIGURE_UPDATED_BODY" ),
		                      Win_LocalizeRef( "WIN_CONFIGURE_UPDATED_TITLE" ),
		                      MB_YESNO | MB_ICONINFORMATION ) == IDYES;
	}

	if ( !sum->integer || sum->integer != checksum ) {
		Cvar_Set( "sys_configSum", va( "%i", checksum ) );
	}

	return result;
}

cvar_t *Sys_RegisterInfoCvars( void ) {
	cvar_t *result;

	sys_cpuMHz = Cvar_Get( "sys_cpuMHz", "0", CVAR_ARCHIVE | CVAR_ROM );
	sys_sysMB  = Cvar_Get( "sys_sysMB",  "0", CVAR_ARCHIVE | CVAR_ROM );
	result     = Cvar_Get( "sys_vidMB", "0", CVAR_ARCHIVE | CVAR_ROM );
	sys_vidMB  = result;
	return result;
}

int Sys_DetectHardware( void ) {
	sys_info.cpuMHz = Sys_GetCPUSpeed();
	sys_info.sysMB = Sys_GetSystemRam();
	sys_info.vidMB = Sys_DetectVideoRamMegs();

	sys_hasSSE = Sys_HasSSE();
	return sys_hasSSE;
}

/* Rewrites the cvars, and asks whether to change the settings. */
static qboolean Sys_PromptReconfigure( void ) {
	Sys_SetConfigCvars( 0 );
	return MessageBoxA( NULL, Win_LocalizeRef( "WIN_COMPUTER_CHANGE_BODY" ),
	                    Win_LocalizeRef( "WIN_COMPUTER_CHANGE_TITLE" ),
	                    SYS_MB_YESNO | SYS_MB_ICONINFORMATION ) == SYS_IDYES;
}

/* Compares the archived cvars with the hardware.  On a mismatch it prompts;
   Com_Init sets the recommended settings when the answer is Yes. */
qboolean Sys_ShouldReconfigure( void ) {
	sys_cpuMHz = Cvar_Get( "sys_cpuMHz", "0", CVAR_ARCHIVE | CVAR_ROM );
	sys_sysMB = Cvar_Get( "sys_sysMB", "0", CVAR_ARCHIVE | CVAR_ROM );
	sys_vidMB = Cvar_Get( "sys_vidMB", "0", CVAR_ARCHIVE | CVAR_ROM );

	if ( sys_cpuMHz->value > sys_info.cpuMHz * 1.100000023841858
	     || sys_cpuMHz->value < sys_info.cpuMHz * 0.8999999761581421 ) {
		return Sys_PromptReconfigure();
	}
	if ( sys_sysMB->integer > sys_info.sysMB + 32
	     || sys_sysMB->integer < sys_info.sysMB - 32
	     || sys_vidMB->integer > sys_info.vidMB + 16
	     || sys_vidMB->integer < sys_info.vidMB - 16 ) {
		return Sys_PromptReconfigure();
	}
	return qfalse;
}

void Sys_SetConfigCvars( int configSum ) {
	sys_cpuMHz = Cvar_Get( "sys_cpuMHz", "0", CVAR_ARCHIVE | CVAR_ROM );
	sys_sysMB = Cvar_Get( "sys_sysMB", "0", CVAR_ARCHIVE | CVAR_ROM );
	sys_vidMB = Cvar_Get( "sys_vidMB", "0", CVAR_ARCHIVE | CVAR_ROM );

	Cvar_Set( "sys_cpuMHz", va( "%lg", sys_info.cpuMHz ) );
	Cvar_Set( "sys_sysMB", va( "%i", sys_info.sysMB ) );
	Cvar_Set( "sys_vidMB", va( "%i", sys_info.vidMB ) );
	Cvar_Set( "sys_configSum", va( "%i", configSum ) );
}

int Sys_LowPhysicalMemory() {
	return sys_info.sysMB <= 100663296;
}

void Sys_WriteCrashMarker( void ) {
	void *h;

	h = CreateFileA( "crash", 0x40000000u, 0, 0, 1, 2u, 0 );
	if ( h != (void *) -1 ) {
		CloseHandle( h );
	}
}

/* Compares two copies of a function, up to the "ret; nop; nop" that ends it.
   A jump to the function is followed, and calls to the same address are equal. */
int Sys_VerifyFunctionIntegrity( const byte *code1, const byte *code2 ) {
	byte        pattern[32];
	const byte  *func1;
	const byte  *func2;
	int         i;
	int         j;
	int         length;
	int         pos;
	byte        b;

	pattern[0] = 0xC3;
	pattern[1] = 0x90;
	pattern[2] = 0x90;
	pattern[3] = 0;
	memset( &pattern[4], 0, 28 );

	func2 = ( code2[0] == 0xE9 ) ? code2 + 5 + *(const int *)( code2 + 1 ) : code2;
	func1 = ( code1[0] == 0xE9 ) ? code1 + 5 + *(const int *)( code1 + 1 ) : code1;

	for ( i = 0; i < 1024; i++ ) {
		j = 0;
		while ( pattern[j] != 0 ) {
			if ( func2[i + j] != pattern[j] ) {
				break;
			}
			j++;
		}
		if ( pattern[j] == 0 ) {
			break;
		}
	}

	length = i + 2;

	for ( pos = 0; pos < length; pos++ ) {
		b = func2[pos];

		if ( b == 0xE8
		     && func2 + pos + 5 + *(const int *)( func2 + pos + 1 )
		        == func1 + pos + 5 + *(const int *)( func1 + pos + 1 ) ) {
			/* a call to the same address */
			pos += 4;
		} else if ( b != func1[pos] ) {
			return 0;
		}
	}

	return 1;
}

/* The checksum of a function, up to the "ret; nop; nop" that ends it. */
unsigned int Sys_ScanForInlineHook( byte *funcStart ) {
	byte    pattern[32];
	byte    *func;
	int     i;
	int     j;

	pattern[0] = 0xC3;
	pattern[1] = 0x90;
	pattern[2] = 0x90;
	pattern[3] = 0;
	memset( &pattern[4], 0, 28 );

	func = ( funcStart[0] == 0xE9 ) ? funcStart + 5 + *(const int *)( funcStart + 1 ) : funcStart;

	for ( i = 0; i < 1024; i++ ) {
		j = 0;
		while ( pattern[j] != 0 ) {
			if ( func[i + j] != pattern[j] ) {
				break;
			}
			j++;
		}
		if ( pattern[j] == 0 ) {
			break;
		}
	}

	return Com_BlockChecksum( func, i + 2 );
}

int Sys_MonkeyShouldBeSpanked() {
	return sys_monkeySpank;
}

void Sys_ErrorCleanup( void ) {
	Sys_DestroySplashWindow();
	timeEndPeriod( 1 );
	IN_Shutdown();
	CL_ShutdownCGame();
	CL_ShutdownUI();
	CL_ShutdownRef();
}

void Sys_OutOfMemError( void ) {
	Sys_ErrorCleanup();
	MessageBoxA( 0, Win_LocalizeRef( "WIN_OUT_OF_MEM_BODY" ),
	             Win_LocalizeRef( "WIN_OUT_OF_MEM_TITLE" ), MB_ICONHAND );
	exit( -1 );
}

void  Sys_UnableToLoadDLLError() {
	char *localizedString;

	localizedString = Win_LocalizeRef( "WIN_UNABLE_LOAD_DLL_BODY" );
	Com_Error( ERR_FATAL, "%s\n", localizedString );
}

#define PE_DOS_LFANEW_OFFSET   0x3C          /* IMAGE_DOS_HEADER.e_lfanew */
#define PE_NT_SIGNATURE        0x00004550    /* 'PE\0\0' */
#define PE_NT_HEADERS_SIZE     0xF8          /* bytes covered by the read guard */

/* The checksum of a loaded module's code, which is its first section:
   ntHeaders[65] is its address and ntHeaders[66] its size. */
unsigned int Sys_ChecksumModuleImage( int moduleBase ) {
	const unsigned int *ntHeaders;

	ntHeaders = (const unsigned int *)( moduleBase + *(const int *)( moduleBase + PE_DOS_LFANEW_OFFSET ) );

	if ( IsBadReadPtr( ntHeaders, PE_NT_HEADERS_SIZE ) || ntHeaders[0] != PE_NT_SIGNATURE ) {
		return 0;
	}

	return Com_BlockChecksum( (void *)( moduleBase + ntHeaders[65] ), ntHeaders[66] );
}

/* Sys_MonkeyCheck writes the checksum over it */
char *sys_monkeyId = "q3monkeyid\0\0\0\0\0";

/* Writes the checksum into the exe, over the "q3monkeyid" tag.  As the exe can't be
   written to while it runs, it starts a temporary copy of itself with "monkey" on the
   command line, which waits for it to exit and does it then. */
void Sys_MonkeyCheck( void ) {
	PROCESS_INFORMATION ProcessInformation;
	STARTUPINFOA StartupInfo;
	char             tempPath[260];
	char             exePath[260];
	char             CommandLine[512];
	void            *hFile;
	void            *hProcess;
	FILE            *f;
	int              len;
	byte            *buf;
	int              tagLen;
	int              i;

	if ( Q_stricmp( __argv[1], "monkey" ) ) {
		GetModuleFileNameA( NULL, exePath, sizeof( exePath ) );
		GetTempPathA( sizeof( tempPath ), tempPath );
		GetTempFileNameA( tempPath, "Del", 0, tempPath );
		CopyFileA( exePath, tempPath, 0 );
		hFile = CreateFileA( tempPath, 0, FILE_SHARE_READ, NULL, OPEN_EXISTING,
		                     FILE_FLAG_DELETE_ON_CLOSE, NULL );
		hProcess = OpenProcess( SYNCHRONIZE, 1, GetCurrentProcessId() );
		wsprintfA( CommandLine, "%s monkey %d %d \"%s\"", tempPath, sys_exeChecksum, hProcess, exePath );
		memset( &StartupInfo, 0, sizeof( StartupInfo ) );
		StartupInfo.cb = sizeof( StartupInfo );
		CreateProcessA( NULL, CommandLine, NULL, NULL, 1, 0, NULL, NULL, &StartupInfo, &ProcessInformation );
		CloseHandle( hProcess );
		CloseHandle( hFile );
	} else {
		sys_exeChecksum = atoi( __argv[2] );
		hProcess = (void *) atoi( __argv[3] );
		WaitForSingleObject( hProcess, INFINITE );
		CloseHandle( hProcess );

		f = fopen( __argv[4], "rb" );
		if ( !f ) {
			return;
		}
		fseek( f, 0, SEEK_END );
		len = ftell( f );
		fseek( f, 0, SEEK_SET );
		buf = (byte *) Z_MallocInternal( len );
		if ( fread( buf, len, 1, f ) != 1 ) {
			return;
		}
		fclose( f );

		tagLen = (int) strlen( sys_monkeyId );
		for ( i = 0; i < len; i++ ) {
			if ( !Q_strncmp( (char *) buf + i, sys_monkeyId, tagLen ) ) {
				break;
			}
		}
		if ( i >= len ) {
			return;
		}

		buf[i]     = (byte)( sys_exeChecksum >> 24 );
		buf[i + 1] = (byte)( sys_exeChecksum >> 16 );
		buf[i + 2] = (byte)( sys_exeChecksum >> 8 );
		buf[i + 3] = (byte) sys_exeChecksum;
		buf[i + 4] = buf[i + 5] = buf[i + 6] = buf[i + 7] = buf[i + 8] = buf[i + 9] = 0;

		f = fopen( __argv[4], "wb" );
		if ( !f ) {
			return;
		}
		if ( fwrite( buf, len, 1, f ) != 1 ) {
			return;
		}
		fclose( f );
		free( buf );
	}
	exit( 0 );
}

void Sys_StartProcess( const char *cmd, int doexit ) {
	PROCESS_INFORMATION ProcessInformation;
	STARTUPINFOA StartupInfo;
	char            *msgbuf;
	char             Buffer[260];
	unsigned         lastError;

	memset( &StartupInfo, 0, sizeof( StartupInfo ) );
	StartupInfo.cb = sizeof( StartupInfo );

	GetCurrentDirectoryA( 0x104, Buffer );

	if ( !CreateProcessA( NULL, va( "\"%s\\%s\"", Buffer, cmd ),
	                      NULL, NULL, 0, 0, NULL, NULL,
	                      &StartupInfo, &ProcessInformation ) ) {
		lastError = GetLastError();
		FormatMessageA( 0x1300, NULL, lastError, 0x400, (char *) &msgbuf, 0, NULL );
		Com_Error( ERR_DROP, va( "EXE_ERR_COULDNT_START_PROCESS\x15" "'%s\\%s'\n%s\n%08x",
		                         Buffer, cmd, msgbuf, lastError ) );
	}

	if ( doexit ) {
		Cbuf_AddText( "quit\n" );
	}
}

#define SW_MAXIMIZE_    3
#define SW_RESTORE_     9

void Sys_OpenURL( const char *url, int doexit ) {
	void *wnd;

	if ( !ShellExecuteA( NULL, "open", url, NULL, NULL, SW_RESTORE_ ) ) {
		Com_Error( ERR_DROP, va( "EXE_ERR_COULDNT_OPEN_URL\x15" "%s", url ) );
	}

	wnd = GetForegroundWindow();
	if ( wnd ) {
		ShowWindow( wnd, SW_MAXIMIZE_ );
	}

	if ( doexit ) {
		Cbuf_AddText( "quit\n" );
	}
}

void Sys_BeginProfiling() {
	;
}


/* Shows the error in the console, and quits when the console is closed. */
void Sys_Error( const char *error, ... ) {
	va_list argptr;
	char    text[4096];
	MSG msg;

	va_start( argptr, error );
	vsprintf( text, error, argptr );
	va_end( argptr );

#ifndef SINGLEPLAYER
	Sys_ErrorCleanup();
	Sys_RestoreDesktop();
#endif
	Conbuf_AppendText( text );
	Conbuf_AppendText( "\n" );
	Sys_SetErrorText( text );
	Sys_ShowConsole( 1, 1 );
#ifdef SINGLEPLAYER
	Sys_ErrorCleanup();
#endif

	while ( 1 ) {
		if ( !GetMessageA( &msg, NULL, 0, 0 ) ) {
			Com_Quit_f();
		}
		TranslateMessage( &msg );
		DispatchMessageA( &msg );
	}
}

#ifndef SINGLEPLAYER
void Sys_ShutdownEvents( void );
#endif
void Sys_Quit( void ) {
	timeEndPeriod( 1 );
	IN_Shutdown();
	Sys_DestroyConsole();
	Sys_DeleteInstanceMarker();
	Win_ShutdownLocalization();
	Cvar_Shutdown();
	Cmd_Shutdown();
#ifndef SINGLEPLAYER
	Com_FreeEvents();
	Sys_ShutdownEvents();
#endif
	Key_Shutdown();
	exit( 0 );
}

void Sys_Print( const char *msg ) {
	Conbuf_AppendText( msg );
}

int Sys_RunSetup( void ) {
	FILE *f;
	char  rootPath[4];
	char  path[256];

	rootPath[1] = ':';
	rootPath[2] = '\\';
	rootPath[3] = 0;
	for ( rootPath[0] = 'c'; rootPath[0] <= 'z'; rootPath[0]++ ) {
		if ( GetDriveTypeA( rootPath ) != DRIVE_CDROM ) {
			continue;
		}

		sprintf( (char *) sys_cdRootPath, "%s%s", rootPath, "" );
		sprintf( path, "%s\\%s", (char *) sys_cdRootPath, "setup\\setup.exe" );
		f = fopen( path, "r" );
		if ( f ) {
			fclose( f );
			return 1;
		}

		sprintf( (char *) sys_cdRootPath, "%s%s", rootPath, "bin\\x86\\glibc-2.1" );
		sprintf( path, "%s\\%s", (char *) sys_cdRootPath, "setup\\setup" );
		f = fopen( path, "r" );
		if ( f ) {
			fclose( f );
			return 1;
		}
	}

	return 0;
}

int Sys_CheckCD() {
	return 1;
}


char *Sys_GetClipboardData( void ) {
	char   *data = NULL;
	char   *cliptext;
	void   *hClipboardData;

	if ( OpenClipboard( NULL ) != 0 ) {
		if ( ( hClipboardData = GetClipboardData( 1  ) ) != 0 ) {
			if ( ( cliptext = (char *) GlobalLock( hClipboardData ) ) != 0 ) {
				unsigned size;

				data = (char *) Z_MallocInternal( GlobalSize( hClipboardData ) + 1 );
				size = GlobalSize( hClipboardData );
				strncpy( data, cliptext, size - 1 );
				data[ size - 1 ] = 0;
				GlobalUnlock( hClipboardData );

				strtok( data, "\n\r\b" );
			}
		}
		CloseClipboard();
	}
	return data;
}

void Sys_UnloadDll( void *dllHandle ) {
	if ( dllHandle ) {
		if ( !FreeLibrary( dllHandle ) )
			Com_Error( ERR_FATAL, "\x15Sys_UnloadDll FreeLibrary failed" );
	}
}

LRESULT CALLBACK MainWndProc( HWND hWnd, UINT Msg, WPARAM wParam, LPARAM lParam );

#ifdef SINGLEPLAYER
void *Sys_LoadDll( const char *name,
                   int ( **entryPoint )( int, ... ),
                   int ( *systemcalls )( int, ... ) ) {
	void        *libHandle;
	void        ( *dllEntry )( int ( *syscallptr )( int, ... ) );
	const char  *basepath;
	const char  *cdpath;
	const char  *gamedir;
	char        fname[64];
	char        fn[MAX_OSPATH];

	Com_sprintf( fname, sizeof( fname ), "%sx86.dll", name );

	libHandle = LoadLibraryA( fname );

	if ( !libHandle ) {
		basepath = Cvar_VariableString( "fs_basepath" );
		cdpath = Cvar_VariableString( "fs_cdpath" );
		gamedir = Cvar_VariableString( "fs_game" );

		FS_BuildOSPath( basepath, gamedir, fname, fn );
		libHandle = LoadLibraryA( fn );

		if ( !libHandle ) {
			if ( cdpath[0] ) {
				FS_BuildOSPath( cdpath, gamedir, fname, fn );
				libHandle = LoadLibraryA( fn );
			}

			if ( !libHandle ) {
				return NULL;
			}
		}
	}

	dllEntry = (void ( * )( int ( * )( int, ... ) ))
	           GetProcAddress( libHandle, "dllEntry" );
	*entryPoint = (int ( * )( int, ... )) GetProcAddress( libHandle, "vmMain" );

	if ( !*entryPoint || !dllEntry ) {
		FreeLibrary( libHandle );
		return NULL;
	}

	dllEntry( systemcalls );

	return libHandle;
}
#else
void *Sys_LoadDll( const char *name, char *fqpath,
                   int ( **entryPoint )( int, ... ),
                   int ( *systemcalls )( int, ... ) ) {
	char        dllName[64];
	char        ospath[MAX_OSPATH];
	const char  *basepath;
	const char  *gamedir;
	void        *libHandle;
	void        ( *dllEntry )( int ( *syscallptr )( int, ... ) );
	fileHandle_t dllFile;
	pack_t      *pak;
	qboolean    failed;

	*fqpath = 0;

	Com_sprintf( dllName, sizeof( dllName ), "%s_mp_x86.dll", name );

	basepath = Cvar_VariableString( "fs_basepath" );
	Cvar_FindVar( "fs_cdpath" );
	gamedir = Cvar_VariableString( "fs_game" );

	FS_BuildOSPath( basepath, gamedir, dllName, ospath );

	if ( Q_strncmp( name, "game", 4 ) ) {
		/* the dll is extracted from the pak that holds it, into that
		 * pak's game directory */
		failed = qtrue;
		if ( FS_FOpenFileRead( dllName, &dllFile, qfalse ) >= 0 ) {
			pak = fsh[dllFile].zipFile;
			FS_FCloseFile( dllFile );
			if ( pak ) {
				FS_BuildOSPath( basepath, pak->pakGamename, dllName, ospath );
				failed = !FS_CL_ExtractFromPakFile( ospath, (int) pak->pakGamename, dllName, 0 );
			}
		}
		if ( failed ) {
			if ( cl_connectedToPureServer ) {
				Com_Error( ERR_DROP,
				           va( "EXE_ERR_GAME_FAILED_PURE_CHECK\x15%s", dllName ) );
			}
			FS_BuildOSPath( basepath, "main", dllName, ospath );
		}
	}

	libHandle = LoadLibraryA( ospath );
	if ( !libHandle ) {
		FS_BuildOSPath( basepath, "main", dllName, ospath );
		libHandle = LoadLibraryA( ospath );
		if ( !libHandle ) {
			libHandle = LoadLibraryA( dllName );
			if ( !libHandle ) {
				return NULL;
			}
			Q_strncpyz( fqpath, dllName, 64 );
		} else {
			Q_strncpyz( fqpath, ospath, 64 );
		}
	} else {
		Q_strncpyz( fqpath, ospath, 64 );
	}

	dllEntry = (void ( * )( int ( * )( int, ... ) ))
	           GetProcAddress( libHandle, "dllEntry" );
	*entryPoint = (int ( * )( int, ... )) GetProcAddress( libHandle, "vmMain" );

	if ( !*entryPoint || !dllEntry ) {
		FreeLibrary( libHandle );
		return NULL;
	}

	dllEntry( systemcalls );

	return libHandle;
}
#endif

#define MAX_QUED_EVENTS     256
#define MASK_QUED_EVENTS    ( MAX_QUED_EVENTS - 1 )

static sysEvent_t   eventQue[MAX_QUED_EVENTS];

#ifdef SINGLEPLAYER
byte                sys_packetReceived[MAX_MSGLEN];
#else
static byte         sys_packetReceived[MAX_MSGLEN];
#endif

void Sys_QueEvent( int time, int type, int value, int value2,
                   int ptrLength, void *ptr ) {
	sysEvent_t  *ev;

	ev = &eventQue[eventHead & MASK_QUED_EVENTS];

	if ( eventHead - eventTail >= MAX_QUED_EVENTS ) {
		Com_Printf( "Sys_QueEvent: overflow\n" );
		if ( ev->evPtr ) {
			Z_FreeInternal( ev->evPtr );
		}
		eventTail++;
	}

	eventHead++;

	if ( time == 0 ) {
		time = Sys_Milliseconds();
	}

	ev->evTime = time;
	ev->evType = (sysEventType_t) type;
	ev->evValue = value;
	ev->evValue2 = value2;
	ev->evPtrLength = ptrLength;
	ev->evPtr = ptr;
}

#ifndef SINGLEPLAYER
/* frees the data of the events still queued */
void Sys_ShutdownEvents( void ) {
	sysEvent_t  *ev;

	while ( eventHead > eventTail ) {
		ev = &eventQue[eventTail & MASK_QUED_EVENTS];
		eventTail++;
		if ( ev->evPtr ) {
			free( ev->evPtr );
		}
	}
}
#endif
unsigned Sys_LoadingKeepAlive( void ) {
	MSG msg;

	if ( PeekMessageA( &msg, NULL, 0x218, 0x218, 0  ) ) {
		if ( GetMessageA( &msg, NULL, 0x218, 0x218 ) > 0 ) {
			TranslateMessage( &msg );
			DispatchMessageA( &msg );
		}
	}
	return SetThreadExecutionState( ES_DISPLAY_REQUIRED );
}

sysEvent_t Sys_GetEvent( void ) {
	MSG    msg;
	sysEvent_t  ev;
	char        *s;
#ifndef SINGLEPLAYER
	msg_t       netmsg;
	netadr_t    adr;
#endif

	if ( eventHead > eventTail ) {
		eventTail++;
		return eventQue[( eventTail - 1 ) & MASK_QUED_EVENTS];
	}

	while ( PeekMessageA( &msg, NULL, 0, 0, PM_NOREMOVE ) ) {
		if ( !GetMessageA( &msg, NULL, 0, 0 ) ) {
			Com_Quit_f();
		}
		g_wv.sysMsgTime = msg.time;
		TranslateMessage( &msg );
		DispatchMessageA( &msg );
	}

	s = Sys_ConsoleInput();
	if ( s ) {
		char    *b;
		int     len;

		/* strip the newline */
		len = strlen( s ) + 1;
		b = Z_MallocInternal( len );
		Q_strncpyz( b, s, len - 1 );
		Sys_QueEvent( 0, SE_CONSOLE, 0, 0, len, b );
	}

#ifndef SINGLEPLAYER
	MSG_Init( &netmsg, sys_packetReceived, sizeof( sys_packetReceived ) );
	if ( Sys_GetPacket( &netmsg, &adr ) ) {
		netadr_t    *buf;
		int         len;

		len = netmsg.cursize - netmsg.readcount;
		buf = Z_MallocInternal( sizeof( netadr_t ) + len );
		*buf = adr;
		memcpy( buf + 1, &netmsg.data[netmsg.readcount], len );
		Sys_QueEvent( 0, SE_PACKET, 0, 0, sizeof( netadr_t ) + len, buf );
	}
#endif
	if ( eventHead > eventTail ) {
		eventTail++;
		return eventQue[( eventTail - 1 ) & MASK_QUED_EVENTS];
	}

	memset( &ev, 0, sizeof( ev ) );
	ev.evTime = (int) timeGetTime();

	return ev;
}

void Sys_In_Restart_f( void ) {
	IN_Shutdown();
	IN_Init();
}

#ifndef SINGLEPLAYER
void Sys_Net_Restart_f( void ) {
	NET_Config( networkingEnabled );
}
#endif

#define CPUID_GENERIC               0x00
#define CPUID_AXP                   0x10
#define CPUID_INTEL_UNSUPPORTED     0x20
#define CPUID_INTEL_PENTIUM         0x21
#define CPUID_INTEL_MMX             0x22
#define CPUID_INTEL_KATMAI          0x23
#define CPUID_AMD_3DNOW             0x30

void Sys_Init( void ) {
	int             cpuid;

	timeBeginPeriod( 1 );

	Cmd_AddCommand( "in_restart", Sys_In_Restart_f );
#ifndef SINGLEPLAYER
	Cmd_AddCommand( "net_restart", Sys_Net_Restart_f );
#endif

	g_wv.osversion.dwOSVersionInfoSize = sizeof( g_wv.osversion );
	if ( !GetVersionExA( &g_wv.osversion ) ) {
		Sys_Error( "Couldn't get OS info" );
	}

	if ( g_wv.osversion.dwMajorVersion < 4 ) {
#ifdef SINGLEPLAYER
		Sys_Error( "Call of Duty requires Windows version 4 or greater" );
#else
		Sys_Error( "Call of Duty Multiplayer requires Windows version 4 or greater" );
#endif
	}
	if ( g_wv.osversion.dwPlatformId == 0 /* VER_PLATFORM_WIN32s */ ) {
#ifdef SINGLEPLAYER
		Sys_Error( "Call of Duty doesn't run on Win32s" );
#else
		Sys_Error( "Call of Duty Multiplayer doesn't run on Win32s" );
#endif
	}

	if ( g_wv.osversion.dwPlatformId == VER_PLATFORM_WIN32_NT ) {
		Cvar_Set( "arch", "winnt" );
	} else if ( g_wv.osversion.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS ) {
		if ( (unsigned short) ( g_wv.osversion.dwBuildNumber & 0xffff ) >= 0x7CE ) {
			Cvar_Set( "arch", "win98" );
		} else if ( (unsigned short) ( g_wv.osversion.dwBuildNumber & 0xffff ) >= 0x457 ) {
			Cvar_Set( "arch", "win95 osr2.x" );
		} else {
			Cvar_Set( "arch", "win95" );
		}
	} else {
		Cvar_Set( "arch", "unknown Windows variant" );
	}

	Cvar_Get( "win_hinstance", va( "%i", g_wv.hInstance ), CVAR_ROM );
	Cvar_Get( "win_wndproc", va( "%i", (int) MainWndProc ), CVAR_ROM );

	Cvar_Get( "sys_cpustring", "detect", 0 );

	if ( !Q_stricmp( Cvar_VariableString( "sys_cpustring" ), "detect" ) ) {
		Com_Printf( "...detecting CPU, found " );

		cpuid = Sys_GetProcessorId();

		switch ( cpuid ) {
		case CPUID_GENERIC:
			Cvar_Set( "sys_cpustring", "generic" );
			break;
		case CPUID_INTEL_UNSUPPORTED:
			Cvar_Set( "sys_cpustring", "x86 (pre-Pentium)" );
			break;
		case CPUID_INTEL_PENTIUM:
			Cvar_Set( "sys_cpustring", "x86 (P5/PPro, non-MMX)" );
			break;
		case CPUID_INTEL_MMX:
			Cvar_Set( "sys_cpustring", "x86 (P5/Pentium2, MMX)" );
			break;
		case CPUID_INTEL_KATMAI:
			Cvar_Set( "sys_cpustring", "Intel Pentium III" );
			break;
		case CPUID_AMD_3DNOW:
			Cvar_Set( "sys_cpustring", "AMD w/ 3DNow!" );
			break;
		case CPUID_AXP:
			Cvar_Set( "sys_cpustring", "Alpha AXP" );
			break;
		default:
			Com_Error( ERR_FATAL, "\x15" "Unknown cpu type %d\n", cpuid );
			break;
		}
	} else {
		Com_Printf( "...forcing CPU type to " );

		if ( !Q_stricmp( Cvar_VariableString( "sys_cpustring" ), "generic" ) ) {
			cpuid = CPUID_GENERIC;
		} else if ( !Q_stricmp( Cvar_VariableString( "sys_cpustring" ), "x87" ) ) {
			cpuid = CPUID_INTEL_PENTIUM;
		} else if ( !Q_stricmp( Cvar_VariableString( "sys_cpustring" ), "mmx" ) ) {
			cpuid = CPUID_INTEL_MMX;
		} else if ( !Q_stricmp( Cvar_VariableString( "sys_cpustring" ), "3dnow" ) ) {
			cpuid = CPUID_AMD_3DNOW;
		} else if ( !Q_stricmp( Cvar_VariableString( "sys_cpustring" ), "PentiumIII" ) ) {
			cpuid = CPUID_INTEL_KATMAI;
		} else if ( !Q_stricmp( Cvar_VariableString( "sys_cpustring" ), "axp" ) ) {
			cpuid = CPUID_AXP;
		} else {
			Com_Printf( "WARNING: unknown sys_cpustring '%s'\n", Cvar_VariableString( "sys_cpustring" ) );
			cpuid = CPUID_GENERIC;
		}
	}
	Cvar_SetValue( "sys_cpuid", (float) cpuid );
	Com_Printf( "%s\n", Cvar_VariableString( "sys_cpustring" ) );

	Com_Printf( "Measured CPU speed is %.2lf GHz\n", sys_info.cpuMHz * 0.001 );
	Com_Printf( "System memory is %i MB (capped at 1 GB)\n", sys_info.sysMB );
	Com_Printf( "Video card memory is %i MB\n", sys_info.vidMB );
	Com_Printf( "Streaming SIMD Extensions (SSE) %ssupported\n",
	            sys_hasSSE ? "" : "not " );
	Com_Printf( "\n" );

	Cvar_Set( "username", Sys_GetCurrentUser() );

	IN_Init();
}


__declspec(noreturn) void Sys_OutOfDiskSpaceError( void ) {
	MessageBoxA( 0, Win_LocalizeRef( "WIN_DISK_FULL_BODY" ), Win_LocalizeRef( "WIN_DISK_FULL_TITLE" ), 0x10u );
	exit( -1 );
}

int Sys_FindModuleInProcess( unsigned int pid ) {
	MODULEENTRY32 me;
	void *process;
	void *snapshot;
	char  ourPath[260];
	const char *ourName;
	char *p;
	int   found;

	process = OpenProcess( 0x1F0FFFu, 0, pid );
	if ( !process ) {
		return 0;
	}
	CloseHandle( process );

	snapshot = CreateToolhelp32Snapshot( 8u, pid );
	if ( snapshot == (void *) -1 ) {
		return 0;
	}

	found = 0;

	me.dwSize = sizeof( me );
	if ( Module32First( snapshot, &me ) ) {
		GetModuleFileNameA( 0, ourPath, sizeof( ourPath ) );
		ourPath[sizeof( ourPath ) - 1] = 0;

		ourName = ourPath;
		for ( p = ourPath; *p; p++ ) {
			if ( *p == '\\' || *p == ':' ) {
				ourName = p + 1;
			}
		}

		do {
			if ( !_stricmp( me.szModule, ourName ) ) {
				found = 1;
				break;
			}
		} while ( Module32Next( snapshot, &me ) );
	}

	CloseHandle( snapshot );
	return found;
}

int Sys_BuildInstanceMutexName( void ) {
	char path[260];
	const char *base;
	char *p;

	GetModuleFileNameA( 0, path, (unsigned) sizeof( path ) );
	path[sizeof( path ) - 1] = 0;

	/* the name of the exe without the extension */
	base = path;
	for ( p = path; *p; p++ ) {
		if ( *p == '\\' || *p == ':' ) {
			base = p + 1;
		} else if ( *p == '.' ) {
			*p = 0;
		}
	}

	return sprintf( (char *) FileName, "__%s", base );
}

int Sys_CheckCrashOrRerun( void ) {
	void *h;
	unsigned int pid;
	unsigned int marker;
	unsigned int transferred;

	pid = GetCurrentProcessId();

	h = CreateFileA( (const char *) FileName, 0x80000000u, 0, 0, 3u, 2u, 0 );
	if ( h != (void *) -1 ) {
		if ( ReadFile( h, &marker, 4, &transferred, 0 ) && transferred == 4 ) {
			int answer;

			CloseHandle( h );

			/* it is running already */
			if ( pid != marker && Sys_FindModuleInProcess( marker ) ) {
				return 0;
			}

			answer = MessageBoxA( 0, Win_LocalizeRef( "WIN_IMPROPER_QUIT_BODY" ),
			                      Win_LocalizeRef( "WIN_IMPROPER_QUIT_TITLE" ),
			                      MB_YESNOCANCEL | MB_ICONEXCLAMATION );
			if ( answer == IDYES ) {
				com_safemode = 1;
			} else if ( answer == 7 ) {     /* IDNO */
			} else if ( answer == 2 ) {     /* IDCANCEL */
				return 0;
			}
		} else {
			CloseHandle( h );
		}
	}

	h = CreateFileA( (const char *) FileName, 0x40000000u, 0, 0, 2u, 2u, 0 );
	if ( h != (void *) -1 ) {
		if ( WriteFile( h, &pid, 4, &transferred, 0 ) && transferred == 4 ) {
			CloseHandle( h );
			return 1;
		}
		CloseHandle( h );
	}

	MessageBoxA( 0, Win_LocalizeRef( "WIN_DISK_FULL_BODY" ),
	             Win_LocalizeRef( "WIN_DISK_FULL_TITLE" ), MB_ICONHAND );
	exit( -1 );
	return 0;
}

int Sys_DeleteInstanceMarker( void ) {
	return DeleteFileA( (const char *) FileName );
}

int WINAPI WinMain( HINSTANCE hInstance, HINSTANCE hPrevInstance,
                    LPSTR lpCmdLine, int nCmdShow ) {
	char cwd[256];

	(void) nCmdShow;

	Win_InitLocalization();

	if ( _strnicmp( lpCmdLine, "allowdupe", 9 ) || lpCmdLine[9] > 32 ) {
		Sys_BuildInstanceMutexName();
		if ( !Sys_CheckCrashOrRerun() ) {
			Win_ShutdownLocalization();
			return 0;
		}
	}

	if ( hPrevInstance ) {
		Win_ShutdownLocalization();
		return 0;
	}

	Sys_DetectHardware();
	sys_exeChecksum = Sys_ChecksumModuleImage( (int) hInstance );

	g_wv.hInstance = hInstance;
	Q_strncpyz( commandLine, lpCmdLine, sizeof( commandLine ) );

	Sys_CreateConsole();
	Sys_CreateSplashWindow();
	Sys_ShowSplashWindow();

	SetErrorMode( SEM_FAILCRITICALERRORS );

	Sys_Milliseconds();

	Com_Init( commandLine );

	_getcwd( cwd, sizeof( cwd ) );
	Com_Printf( "Working directory: %s\n", cwd );

#ifdef SINGLEPLAYER
	if ( !com_viewlog->integer )
#else
	if ( !com_dedicated->integer && !com_viewlog->integer )
#endif
	{
		Sys_ShowConsole( 0, 0 );
	}

#ifndef SINGLEPLAYER
	// PunkBuster
	if ( !com_dedicated || !com_dedicated->integer ) {
		PbClientInitialize( hInstance );
	}
	PbServerInitialize();
#endif
	SetFocus( g_wv.hWnd );

#ifdef SINGLEPLAYER
	while ( 1 ) {
		if ( g_wv.isMinimized ) {
			Sleep( 5 );
		}
		IN_Frame();
		Com_Frame();
	}
#else
	while ( 1 )
	while ( 1 ) {
		if ( g_wv.isMinimized || ( com_dedicated && com_dedicated->integer ) ) {
			Sleep( 5 );
		}
		IN_Frame();
		Com_Frame();

		// PunkBuster
		if ( !com_dedicated || !com_dedicated->integer ) {
			PbClientProcessEvents();
		}
		PbServerProcessEvents();
	}
#endif

	return 0;
}
