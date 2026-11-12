#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0500
#include <windows.h>
#include <ddraw.h>

#include "../qcommon/qcommon.h"
#include <io.h>
#include <direct.h>
#include <string.h>

char sys_cwd[256];

/* spelled out so neither dxguid.lib nor INITGUID is needed */
const GUID IID_IDirectDraw7 = { 0x15E65EC0, 0x3B9C, 0x11D2, { 0xB9, 0x2F, 0x00, 0x60, 0x97, 0x97, 0xEA, 0x5B } };

#pragma comment( lib, "ddraw.lib" )

void Sys_Mkdir( const char *path ) {
	_mkdir( path );
}

char *Sys_Cwd() {
	getcwd( sys_cwd, 255 );
	sys_cwd[255] = 0;
	return sys_cwd;
}

char *Sys_DefaultCDPath() {
	return "";
}

char *Sys_DefaultBasePath() {
	getcwd( sys_cwd, 255 );
	sys_cwd[255] = 0;
	return sys_cwd;
}

char *Sys_DefaultHomePath( void ) {
	return 0;
}

char *Sys_DefaultInstallPath() {
	getcwd( sys_cwd, 255 );
	sys_cwd[255] = 0;
	return sys_cwd;
}

static void Sys_ListFilteredFiles( const char *basedir, char *subdirs,
                                   char *filter, char **list, int *numfiles ) {
	char search[MAX_OSPATH], filename[MAX_OSPATH];
	struct _finddata_t findinfo;
	long findhandle;

	if ( *numfiles >= MAX_FOUND_FILES - 1 ) {
		return;
	}

	if ( strlen( subdirs ) ) {
		Com_sprintf( search, sizeof( search ), "%s\\%s\\*", basedir, subdirs );
	} else {
		Com_sprintf( search, sizeof( search ), "%s\\*", basedir );
	}

	findhandle = _findfirst( search, &findinfo );
	if ( findhandle == -1 ) {
		return;
	}

	do {
		if ( ( findinfo.attrib & _A_SUBDIR )
		     && ( !Q_stricmp( findinfo.name, "." )
		       || !Q_stricmp( findinfo.name, ".." )
		       || !Q_stricmp( findinfo.name, "CVS" ) ) ) {
			continue;
		}

		if ( *numfiles >= MAX_FOUND_FILES - 1 ) {
			break;
		}

		if ( subdirs ) {
			Com_sprintf( filename, sizeof( filename ), "%s\\%s", subdirs, findinfo.name );
		} else {
			Com_sprintf( filename, sizeof( filename ), "%s", findinfo.name );
		}

		if ( !Com_FilterPath( filter, filename, qfalse ) ) {
			continue;
		}
		list[*numfiles] = CopyStringInternal( filename );
		( *numfiles )++;
	} while ( _findnext( findhandle, &findinfo ) != -1 );

	_findclose( findhandle );
}

char **Sys_ListFiles( const char *directory, const char *extension,
                      const char *filter, int *numfiles, int wantsubs ) {
	char search[MAX_OSPATH];
	int nfiles;
	char **listCopy;
	char *list[MAX_FOUND_FILES];
	struct _finddata_t findinfo;
	long findhandle;
	int flag;
	int i;

	if ( filter ) {
		nfiles = 0;
		Sys_ListFilteredFiles( directory, "", (char *) filter, list, &nfiles );

		list[nfiles] = NULL;
		*numfiles = nfiles;

		if ( !nfiles ) {
			return NULL;
		}

		listCopy = Z_MallocInternal( ( nfiles + 1 ) * sizeof( *listCopy ) );
		for ( i = 0 ; i < nfiles ; i++ ) {
			listCopy[i] = list[i];
		}
		listCopy[i] = NULL;

		return listCopy;
	}

	if ( !extension ) {
		extension = "";
	}

	if ( extension[0] == '/' && extension[1] == 0 ) {
		extension = "";
		flag = 0;
	} else {
		flag = _A_SUBDIR;
	}

	Com_sprintf( search, sizeof( search ), "%s\\*%s", directory, extension );

	nfiles = 0;

	findhandle = _findfirst( search, &findinfo );
	if ( findhandle == -1 ) {
		*numfiles = 0;
		return NULL;
	}

	do {
		if ( ( !wantsubs && flag ^ ( findinfo.attrib & _A_SUBDIR ) ) || ( wantsubs && findinfo.attrib & _A_SUBDIR ) ) {
			/* skip ".", ".." and "CVS" */
			if ( ( findinfo.attrib & _A_SUBDIR )
			     && ( !Q_stricmp( findinfo.name, "." )
			       || !Q_stricmp( findinfo.name, ".." )
			       || !Q_stricmp( findinfo.name, "CVS" ) ) ) {
				continue;
			}
			list[nfiles] = CopyStringInternal( findinfo.name );
			nfiles++;
			if ( nfiles == MAX_FOUND_FILES - 1 ) {
				break;
			}
		}
	} while ( _findnext( findhandle, &findinfo ) != -1 );

	list[nfiles] = NULL;
	_findclose( findhandle );

	*numfiles = nfiles;

	if ( !nfiles ) {
		return NULL;
	}

	listCopy = Z_MallocInternal( ( nfiles + 1 ) * sizeof( *listCopy ) );
	for ( i = 0 ; i < nfiles ; i++ ) {
		listCopy[i] = list[i];
	}
	listCopy[i] = NULL;

	return listCopy;
}

void Sys_FreeFileList( char **list ) {
	int i;

	if ( !list ) {
		return;
	}

	for ( i = 0 ; list[i] ; i++ ) {
		Z_FreeInternal( list[i] );
	}

	Z_FreeInternal( list );
}

int Sys_DirectoryHasContents( const char *path ) {
	struct _finddata_t findinfo;
	long findhandle;
	char search[256];

	Com_sprintf( search, sizeof( search ), "%s\\*", path );

	findhandle = _findfirst( search, &findinfo );
	if ( findhandle == -1 ) {
		return 0;
	}

	do {
		if ( !( findinfo.attrib & _A_SUBDIR )
		  || ( Q_stricmp( findinfo.name, "." )
		    && Q_stricmp( findinfo.name, ".." )
		    && Q_stricmp( findinfo.name, "CVS" ) ) ) {
			return 1;
		}
	} while ( _findnext( findhandle, &findinfo ) != -1 );

	return 0;
}

void Sys_InitStreamThread() { ; }
void Sys_ShutdownStreamThread() { ; }
#ifdef SINGLEPLAYER
void Sys_BeginStreamedFile( fileHandle_t f, int readahead ) { ; }
void Sys_EndStreamedFile( fileHandle_t f ) { ; }

int Sys_StreamedRead( void *buffer, int size, int count, fileHandle_t f )
#else
void Sys_BeginStreamedFile() { ; }
void Sys_EndStreamedFile() { ; }

int FS_FReadCallback( fileHandle_t f, void *buffer, int size, int count )
#endif
{
	return FS_Read( buffer, count * size, f );
}

int FS_FSeekCallback( int offset, fileHandle_t f, __int64 origin ) {
	return FS_Seek( f, offset, (int)origin );
}

/* the stream "tell" callback */
int FS_FTellCallback( fileHandle_t f ) {
	return -1;
}

void Sys_EnterCriticalSection() { ; }
void Sys_LeaveCriticalSection() { ; }

int RoundFloatToInt( float f ) {
	int i;
	double half = 0.5 - 1.0 / ( 1 << 30 );

	__asm {
		fld     f
		fadd    half
		fistp   i
	}

	return i;
}

/* Measures the speed of the processor, in MHz. */
double Sys_GetCPUSpeed( void ) {
	LARGE_INTEGER   freq, start, end;
	__int64         tscStart, tscEnd;

	Sleep( 0 );

	tscStart       = 0;
	tscEnd         = 0;
	start.QuadPart = 0;
	end.QuadPart   = 0;

	QueryPerformanceFrequency( &freq );
	QueryPerformanceCounter( &start );
	__asm {
		_emit 0x0F
		_emit 0x31
		mov     dword ptr [tscStart], eax
		mov     dword ptr [tscStart + 4], edx
	}
	QueryPerformanceCounter( &start );

	Sleep( 250 );

	__asm {
		_emit 0x0F
		_emit 0x31
		mov     dword ptr [tscEnd], eax
		mov     dword ptr [tscEnd + 4], edx
	}
	QueryPerformanceCounter( &end );

	{
		double      mhz;

		mhz = (double) ( ( tscEnd - tscStart ) * freq.QuadPart ) * 0.000001
		      / (double) ( end.QuadPart - start.QuadPart );
		return mhz;
	}
}


typedef BOOL ( WINAPI *pfnGlobalMemoryStatusEx_t )( MEMORYSTATUSEX *lpBuffer );

#define SYS_LOW_MEMORY_BYTES    0x8000000

/* Low memory prompt: anything but Yes exits. */
#define SYS_LOW_MEMORY_PROMPT() \
	do { \
		if ( MessageBoxA( NULL, Win_LocalizeRef( "WIN_LOW_MEMORY_BODY" ), \
		                  Win_LocalizeRef( "WIN_LOW_MEMORY_TITLE" ), \
		                  MB_YESNO | MB_ICONEXCLAMATION ) != IDYES ) { \
			Sys_DeleteInstanceMarker(); \
			exit( 0 ); \
		} \
	} while ( 0 )

#define SYS_RAM_BYTES( x )  ( x )

/* In MB, capped at 1 GB. */
int Sys_GetSystemRam( void ) {
	HMODULE                     kernel32;
	pfnGlobalMemoryStatusEx_t   pGlobalMemoryStatusEx;
	MEMORYSTATUSEX         statex;
	MEMORYSTATUS                stat;
	int                         mb;

	kernel32 = GetModuleHandleA( "kernel32.dll" );
	if ( kernel32 ) {
		pGlobalMemoryStatusEx = (pfnGlobalMemoryStatusEx_t)
		                        GetProcAddress( kernel32, "GlobalMemoryStatusEx" );
		if ( pGlobalMemoryStatusEx ) {
			statex.dwLength = 64;
			pGlobalMemoryStatusEx( &statex );

			if ( statex.ullAvailVirtual < SYS_LOW_MEMORY_BYTES ) {
				SYS_LOW_MEMORY_PROMPT();
			}
			mb = RoundFloatToInt( statex.ullTotalPhys * ( 1.0f / 1048576.0f ) );
			if ( mb * 1048576.0f < SYS_RAM_BYTES( statex.ullTotalPhys ) || mb > 1024 ) {
				mb = 1024;
			}
			return mb;
		}
	}

	stat.dwLength = sizeof( stat );
	GlobalMemoryStatus( &stat );

	if ( stat.dwAvailVirtual < SYS_LOW_MEMORY_BYTES ) {
		SYS_LOW_MEMORY_PROMPT();
	}
	mb = RoundFloatToInt( stat.dwTotalPhys * ( 1.0f / 1048576.0f ) );
	if ( mb * 1048576.0f < SYS_RAM_BYTES( stat.dwTotalPhys ) || mb > 1024 ) {
		mb = 1024;
	}
	return mb;
}


/* driverDesc is "NULL device", or lpDriverDescription from the enum callback */
int Sys_GetDDrawVidMem( GUID *lpGuid, const char *driverDesc ) {
	LPDIRECTDRAW7  lpDD;
	DDSCAPS2        caps;
	unsigned long           totalMem;
	unsigned long           freeMem;
	int             hr;

	if ( DirectDrawCreateEx( lpGuid, (void **)&lpDD, &IID_IDirectDraw7, 0 ) < 0 ) {
		return 0;
	}

	memset( &caps, 0, sizeof( caps ) );
	caps.dwCaps = DDSCAPS_VIDEOMEMORY;

	hr = lpDD->lpVtbl->GetAvailableVidMem( lpDD, &caps, &totalMem, &freeMem );
	lpDD->lpVtbl->Release( lpDD );

	return ( hr < 0 ) ? 0 : (int)totalMem;
}

int WINAPI Sys_DDrawEnumVidMemCallback( GUID *lpGuid, char *lpDriverDescription, char *lpDriverName, unsigned int *maxVidMem, HMONITOR hMonitor ) {
	unsigned int vidMem;

	if ( !hMonitor ) {
		vidMem = Sys_GetDDrawVidMem( lpGuid, lpDriverDescription );
		if ( *maxVidMem < vidMem )
			*maxVidMem = vidMem;
	}
	return 1;
}

unsigned int Sys_QueryDDrawVidMem( GUID *lpGuid, const char *driverDesc ) {
	LPDIRECTDRAW7  lpDD;
	HWND            hWnd;
	DDSCAPS2        caps;
	unsigned long           totalMem;
	unsigned long           freeMem;
	int             hr;

	if ( DirectDrawCreateEx( lpGuid, (void **)&lpDD, &IID_IDirectDraw7, 0 ) < 0 ) {
		return 0;
	}

	hWnd = CreateWindowExA( 0, "static", "dummy", 0, 0, 0, 1, 1, 0, 0, GetModuleHandleA( 0 ), 0 );

	if ( !hWnd ) {
		lpDD->lpVtbl->Release( lpDD );
		return 0;
	}

	if ( lpDD->lpVtbl->SetCooperativeLevel( lpDD, hWnd, 17 ) < 0 ) {
		DestroyWindow( hWnd );
		lpDD->lpVtbl->Release( lpDD );
		return 0;
	}

	memset( &caps, 0, sizeof( caps ) );
	caps.dwCaps = DDSCAPS_VIDEOMEMORY;

	hr = lpDD->lpVtbl->GetAvailableVidMem( lpDD, &caps, &totalMem, &freeMem );

	DestroyWindow( hWnd );
	lpDD->lpVtbl->Release( lpDD );

	return ( hr < 0 ) ? 0 : totalMem;
}

int WINAPI Sys_DDrawEnumQueryCallback( GUID *lpGuid, char *lpDriverDescription, char *lpDriverName, unsigned int *maxVidMem, HMONITOR hMonitor ) {
	unsigned int vidMem;

	vidMem = Sys_QueryDDrawVidMem( lpGuid, lpDriverDescription );
	if ( *maxVidMem < vidMem )
		*maxVidMem = vidMem;
	return 1;
}

typedef struct {
	const char *renderer;
	int         megs;
} sys_vidMemEntry_t;

/* The memory of the cards we know, in MB. */
int Sys_VideoRamFromRenderer( const char *renderer ) {
	sys_vidMemEntry_t table[] = {
		{ "Radeon 7200",              64 },
		{ "Radeon 7500",              64 },
		{ "Radeon 8500",              64 },
		{ "Radeon 9000",              64 },
		{ "Radeon 9100",              64 },
		{ "Radeon 9200",              64 },
		{ "Radeon 9500",              64 },
		{ "Radeon 9600",             128 },
		{ "Radeon 9700",             128 },
		{ "Radeon 9800",             128 },
		{ "Radeon",                   32 },
		{ "GeForce 256",              32 },
		{ "GeForce2 GTS",             32 },
		{ "GeForce2 MX",              32 },
		{ "GeForce2",                 32 },
		{ "GeForce3",                 64 },
		{ "GeForce4 420 Go",          64 },
		{ "GeForce4 4200 Go",         64 },
		{ "GeForce4 440 Go",          64 },
		{ "GeForce4 460 Go",          64 },
		{ "GeForce4 MX 420",          64 },
		{ "GeForce4 MX 440",          64 },
		{ "GeForce4 MX 460",          64 },
		{ "GeForce4 MX",              64 },
		{ "GeForce4 Ti 4200",         64 },
		{ "GeForce4 Ti 4400",        128 },
		{ "GeForce4 Ti 4600",        128 },
		{ "GeForce4 Ti 4800",        128 },
		{ "GeForce4",                 64 },
		{ "GeForce FX 5200",          64 },
		{ "GeForce FX 5600",         128 },
		{ "GeForce FX 5800 Ultra",   128 },
		{ "GeForce FX 5800",         128 },
		{ "GeForce FX 5900 Ultra",   128 },
		{ "GeForce FX 5900",         128 },
		{ "Quadro FX 1000",          128 },
		{ "Quadro FX",               128 },
		{ "Quadro4 500",              64 },
		{ "Quadro4 700",              64 },
		{ "Quadro4 900",              64 },
		{ "Quadro4",                  64 },
		{ "Quadro2 Pro",              32 },
		{ "Quadro2 MXR",              32 },
		{ "Quadro2",                  32 },
		{ "Quadro DCC",               32 },
		{ "Quadro",                   32 },
		{ "Matrox ICD for Parhelia", 128 }
	};
	unsigned int i;

	for ( i = 0; i < sizeof( table ) / sizeof( table[0] ); i++ ) {
		if ( !_strnicmp( table[i].renderer, renderer, strlen( table[i].renderer ) ) ) {
			return table[i].megs << 20;
		}
	}

	return 0;
}

#define GL_RENDERER     0x1F01

/* In bytes, 0 when no GL context can be made or the card is not known. */
int Sys_GetVideoRam( void ) {
	HWND        hWnd;
	HDC         hDC;
	HMODULE     hOpenGL;
	HGLRC       ( WINAPI *qwglCreateContext )( HDC );
	BOOL        ( WINAPI *qwglMakeCurrent )( HDC, HGLRC );
	BOOL        ( WINAPI *qwglDeleteContext )( HGLRC );
	const char  *( WINAPI *qglGetString )( unsigned int );
	PIXELFORMATDESCRIPTOR pfd;
	int         pixelformat;
	HGLRC       hGLRC;
	int         vidMem;

	vidMem = 0;

	hWnd = CreateWindowEx( 0, "static", "dummy", 0, 0, 0, 1, 1,
	                       NULL, NULL, GetModuleHandle( NULL ), NULL );
	if ( hWnd ) {
		hDC = GetDC( hWnd );
		if ( hDC ) {
			hOpenGL = LoadLibrary( "opengl32.dll" );
			if ( hOpenGL ) {
				qwglCreateContext = (void *) GetProcAddress( hOpenGL, "wglCreateContext" );
				qwglMakeCurrent = (void *) GetProcAddress( hOpenGL, "wglMakeCurrent" );
				qwglDeleteContext = (void *) GetProcAddress( hOpenGL, "wglDeleteContext" );
				qglGetString = (void *) GetProcAddress( hOpenGL, "glGetString" );

				memset( &pfd, 0, sizeof( pfd ) );
				pfd.nSize = sizeof( pfd );
				pfd.nVersion = 1;
				pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
				pfd.iPixelType = PFD_TYPE_RGBA;
				pfd.cColorBits = 0;
				pfd.cDepthBits = 0;

				pixelformat = ChoosePixelFormat( hDC, &pfd );
				if ( pixelformat ) {
					DescribePixelFormat( hDC, pixelformat, sizeof( pfd ), &pfd );
					if ( SetPixelFormat( hDC, pixelformat, &pfd ) ) {
						hGLRC = qwglCreateContext( hDC );
						if ( hGLRC ) {
							qwglMakeCurrent( hDC, hGLRC );
							vidMem = Sys_VideoRamFromRenderer( qglGetString( GL_RENDERER ) );
							qwglMakeCurrent( NULL, NULL );
							qwglDeleteContext( hGLRC );
						}
					}
				}
				FreeLibrary( hOpenGL );
			}
			DeleteDC( hDC );
		}
		DestroyWindow( hWnd );
	}

	return vidMem;
}

unsigned int Sys_DetectVideoRamMegs( void ) {
	unsigned int bytes;
	unsigned int megs;
	int          pow2;

	bytes = Sys_GetDDrawVidMem( 0, "NULL device" );

	if ( !bytes ) {
		DirectDrawEnumerateExA( (void *) Sys_DDrawEnumVidMemCallback, &bytes, 0 );
	}
	if ( !bytes ) {
		bytes = Sys_QueryDDrawVidMem( NULL, "NULL device" );
	}
	if ( !bytes ) {
		DirectDrawEnumerateExA( (void *) Sys_DDrawEnumQueryCallback, &bytes, 0 );
	}
	if ( !bytes ) {
		bytes = Sys_GetVideoRam();
	}
	if ( !bytes ) {
		return 0;
	}

	megs = ( ( bytes - 1 ) >> 20 ) + 1;

	for ( pow2 = 1; pow2 < megs; pow2 <<= 1 ) {
		;
	}
	if ( pow2 - megs > 0x20 ) {
		return pow2 >> 1;
	}
	return pow2;
}

/* Asks the processor, and tries an SSE instruction, which the OS has to support. */
int Sys_HasSSE( void ) {
	int hasSSE = 0;

	__asm {
		mov   eax, 1
		cpuid
		xor   eax, eax
		test  edx, 2000000h
		jz    noSSE
		xorps xmm0, xmm0
		mov   eax, 1
		mov   hasSSE, eax
	}
noSSE:
	return hasSSE;
}
