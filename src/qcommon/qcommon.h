/*
 * qcommon.h -- shared engine declarations.
 */

#ifndef __QCOMMON_H__
#define __QCOMMON_H__

#include "../universal/q_shared.h"
#include "cm_public.h"

#include <stddef.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include <stdio.h>
#include <math.h>

#define QDECL

#ifndef NULL
#define NULL ( (void *)0 )
#endif

/*
=============================================================================
                        LIMITS
=============================================================================
*/

#define MAX_OSPATH              256
#define MAX_NETNAME             36

#ifdef SINGLEPLAYER
#define MAX_STRING_TOKENS       256
#else
#define MAX_STRING_TOKENS       512
#endif

#define MAX_INFO_KEY            1024
#define MAX_INFO_VALUE          1024
#define BIG_INFO_STRING         8192
#define BIG_INFO_KEY            8192
#define BIG_INFO_VALUE          8192

#ifdef SINGLEPLAYER
#define MAX_CMD_LINE            1024
#define MAX_CMD_BUFFER          16384
#else
#define MAX_CMD_LINE            4096
#define MAX_CMD_BUFFER          65536
#endif

#define MAX_RELIABLE_COMMANDS   64
#define MAX_DOWNLOAD_WINDOW     8
#define MAX_CHALLENGES          1024
#define MAX_BPS_WINDOW          20
#define PACKET_BACKUP           32
#define PACKET_MASK             ( PACKET_BACKUP - 1 )

#define MAX_JOYSTICK_AXIS       6
#define MAX_FOUND_FILES         0x1000

//
// server to client
//
enum svc_ops_e {
	svc_bad,
	svc_nop,
	svc_gamestate,
	svc_configstring,           // [short] [string] only in gamestate messages
	svc_baseline,               // only in gamestate messages
	svc_serverCommand,          // [string] to be executed by client game module
	svc_download,               // [short] size [size bytes]
	svc_snapshot,
	svc_EOF
};

//
// client to server
//
enum clc_ops_e {
	clc_move,               // [[usercmd_t]
	clc_moveNoDelta,        // [[usercmd_t]
	clc_clientCommand,      // [string] message
	clc_EOF
};

/* network ports */

#define PORT_ANY                -1
#define PORT_SERVER             0x7120
#define PORT_MASTER             20510
#define PORT_AUTHORIZE          20500

#define S_COLOR_WHITE           "^7"
#ifndef SINGLEPLAYER
/* color codes '0' to '9': 0-7 index the color table, 8 and 9 are the team colors */
#define COLOR_BLACK             '0'
#define COLOR_WHITE             '7'
#define COLOR_ALLIES            '8'
#define COLOR_AXIS              '9'
unsigned char ColorIndex( unsigned char c );
qboolean BoxDistSqrdExceeds( const vec3_t absmin, const vec3_t absmax, const vec3_t point, float distSqrd );
#endif
#define Q_IsColorString( p )    ( p && *( p ) == '^' && *( ( p ) + 1 ) && *( ( p ) + 1 ) != '^' )

typedef enum { EXEC_NOW, EXEC_INSERT, EXEC_APPEND } cbufExec_t;

typedef struct {
	byte    *data;
	int maxsize;
	int cursize;
} cmd_t;

typedef struct vm_s vm_t;

/*
=============================================================================

						COMMANDS

=============================================================================
*/

typedef void ( *xcommand_t )( void );


/*
=============================================================================

						NETWORKING

=============================================================================
*/
enum {
#ifdef SINGLEPLAYER
	// single player only talks to itself through the loopback
	MAX_PACKETLEN = 0x2000,
	MAX_MSGLEN    = 0x4000,
#else
	MAX_PACKETLEN = 0x578,
	MAX_MSGLEN    = 0x4000,
	FRAGMENT_SIZE = 0x514,
	FRAGMENT_BIT  = 0x80000000,
#endif
};

typedef enum netadrtype_t {
	NA_BOT,
	NA_BAD,
	NA_LOOPBACK,
	NA_BROADCAST,
	NA_IP,
	NA_IPX,
	NA_BROADCAST_IPX,
} netadrtype_t;

typedef enum netsrc_t {
	NS_CLIENT,
	NS_SERVER,
} netsrc_t;

typedef struct netadr_t {
	netadrtype_t type;
	byte ip[4];
	byte ipx[10];
	unsigned short port;
} netadr_t;

typedef struct msg_t {
	qboolean overflowed;            // set to true if the buffer size failed (with allowoverflow set)
#ifdef SINGLEPLAYER
	qboolean oob;                   // set to true if the buffer size failed (with allowoverflow set)
#endif
	byte            *data;
	int maxsize;
	int cursize;
	int readcount;
	int bit;                        // for bitwise reads and writes
} msg_t;

typedef struct netProfilePacket_t {
	int iTime;
	int iSize;
	int bFragment;
} netProfilePacket_t;

typedef struct netProfileStream_t {
	netProfilePacket_t packets[60];
	int iCurrPacket;
	int iBytesPerSecond;
	int iLastBPSCalcTime;
	int iCountedPackets;
	int iCountedFragments;
	int iFragmentPercentage;
	int iLargestPacket;
	int iSmallestPacket;
} netProfileStream_t;

typedef struct netProfileInfo_t {
	netProfileStream_t send;
	netProfileStream_t receive;
} netProfileInfo_t;

typedef struct netchan_t {
	netsrc_t sock;
	int dropped;                    // between last packet and previous
	netadr_t remoteAddress;
	int qport;                      // qport value to write when transmitting
	// sequencing variables
	int incomingSequence;
	int outgoingSequence;
	// incoming fragment assembly buffer
	int fragmentSequence;
	int fragmentLength;
	byte fragmentBuffer[MAX_MSGLEN];
#ifndef SINGLEPLAYER
	qboolean unsentFragments;
	int unsentFragmentStart;
	int unsentLength;
	byte unsentBuffer[MAX_MSGLEN];
	netProfileInfo_t *pProf;
#endif
} netchan_t;
typedef struct netField_t {
	const char      *name;
	int offset;
	int bits;
} netField_t;
/*
 * the fields of entityState_t, for delta encoding
 */
extern const netField_t stateFields[];

/*
=============================================================================

						HUFFMAN

=============================================================================
*/

enum {
	NYT           = 0x100,      // not yet transmitted
	INTERNAL_NODE = 0x101,
};

typedef struct node_t {
	struct node_t   *left, *right, *parent;
	struct node_t   *next, *prev;
	struct node_t   **head;
	int weight;
	int symbol;
} node_t;

typedef struct huff_t {
	int blocNode;
	int blocPtrs;
	node_t          *tree;
	node_t          *lhead;
	node_t          *ltail;
	node_t          *loc[NYT + 1];
	node_t          **freelist;
	node_t nodeList[768];
	node_t          *nodePtrs[768];
} huff_t;

typedef struct huffman_t {
	huff_t compressor;
	huff_t decompressor;
} huffman_t;
/*
=============================================================================

						SHARED / MATH

=============================================================================
*/

typedef enum sysEventType_t {
	SE_NONE,
	SE_KEY,
	SE_CHAR,
	SE_MOUSE,
	SE_JOYSTICK_AXIS,
	SE_CONSOLE,
	SE_PACKET,
} sysEventType_t;

typedef struct sysEvent_t {
	int evTime;
	sysEventType_t evType;
	int evValue;
	int evValue2;
	int evPtrLength;                // bytes of data pointed to by evPtr
	void            *evPtr;         // this must be manually freed if not NULL
} sysEvent_t;

/* an edit line: the text and the part of it that is in view; used for the
 * console with its history and for chat */
typedef struct field_t {
	int cursor;
	int scroll;
	int widthInChars;
	int widthInPixels;
	float charWidth;                /* 0 for a proportional font */
	float charHeight;
	int fixedWidth;                 /* qtrue in the console */
	char buffer[256];
} field_t;

/*
=============================================================================

						VIRTUAL MACHINE

=============================================================================
*/

enum {
	MAX_LOGFILENAMESIZE = 0x400,
};

/*
=============================================================================
                        COMMON
=============================================================================
*/

void QDECL Com_Printf( const char *fmt, ... );
void QDECL Com_DPrintf( const char *fmt, ... );
void QDECL Com_Error( int code, const char *fmt, ... );
void Com_PrintMessage( int channel, const char *msg );
int QDECL Com_VPrintf( const char *fmt, va_list argptr );
void Com_BeginRedirect( char *buffer, int buffersize, void ( *flush )( char * ) );
void Com_EndRedirect( void );

void Com_Init( char *commandLine );
void Com_Frame( void );
void Com_Shutdown( const char *finalmsg );
void Com_Restart( void );
void Com_Quit_f( void );
void Com_ErrorCleanup( void );
void Com_SetErrorMessage( const char *errorMessage );
void Com_ResetSkeletonCache( void );
void Com_ClearTempMemory( void );
void Com_FreeEvents( void );
void Com_CleanupSkeletons( void );
void Com_Close( void );

void Com_ParseCommandLine( char *commandLine );
qboolean Com_SafeMode( void );
void Com_ForceSafeMode( void );
void Com_StartupVariable( const char *match );
qboolean Com_AddStartupCommands( void );

void Com_InitJournaling( void );
void Com_InitPushEvent( void );
void Com_PushEvent( sysEvent_t *event );
sysEvent_t Com_GetEvent( void );
sysEvent_t Com_GetRealEvent( void );
int Com_EventLoop( void );
int Com_Milliseconds( void );
int Com_ModifyMsec( int msec );
int Com_ClampMsec( int msec );
void Com_PumpMessageLoop( void );

void Com_WriteConfiguration( void );
void Com_WriteConfigToFile( const char *filename );
void Com_WriteDefaultsToFile( const char *filename );
void Com_WriteConfig_f( void );
void Com_WriteDefaults_f( void );

int Com_ConfigureChecksum( const char *data, int len );
qboolean Com_ConfigureFileChanged( void );
void Com_SetRecommended( int restart );

void Com_ReadCDKey( void );
void Com_WriteCDKey( void );

void Info_Print( const char *s );
void Field_Clear( field_t *edit );
void Field_CompleteCommand( field_t *field );

void Com_Memset( void *dest, int val, size_t count );
void Com_Memcpy( void *dest, const void *src, size_t count );
qboolean Com_Filter( const char *filter, const char *name, int casesensitive );
qboolean Com_FilterPath( const char *filter, const char *name, int casesensitive );

void *Z_MallocInternal( int size );
char *CopyStringInternal( const char *in );
void *Hunk_AllocateTempMemoryInternal( int size );
void Hunk_ClearToStart( void );
void Hunk_Clear( void );
void Com_InitHunkMemory( void );

unsigned Com_BlockChecksum( void *buffer, int length );
unsigned Com_BlockChecksumKey( void *buffer, int length, int key );

int Com_GetFreeDObjIndex( void );
void Com_InitDObj( void );

/* Two different limits.
 *
 * MAX_DOBJS is the number of slots in the DObj pool, which the server and the
 * client share.
 *
 * The handle tables give the pool slot of a handle.  The server's handles are
 * entity numbers, so its table has MAX_GENTITIES entries; the client's table
 * has 64 more.
 *
 * The 64 entries above MAX_GENTITIES are weapon viewmodel slots: the cgame
 * creates them when it registers the items, at handle MAX_GENTITIES + weapon
 * index, and again when the player's hands change. */
#define MAX_DOBJS 1024
#define MAX_CLIENT_DOBJS ( MAX_GENTITIES + 64 )
extern unsigned short clientObjMap[MAX_CLIENT_DOBJS];
extern unsigned short serverObjMap[MAX_GENTITIES];
extern byte objAlloced[MAX_DOBJS / 4];
extern int com_lastDObjIndex;

extern cvar_t   *com_developer;
extern cvar_t   *com_dedicated;
extern cvar_t   *com_speeds;
extern cvar_t   *com_timescale;
extern cvar_t   *com_fixedtime;
extern cvar_t   *com_viewlog;
extern cvar_t   *com_maxfps;
extern cvar_t   *com_logfile;
extern cvar_t   *com_statmon;
extern cvar_t   *com_journal;
extern cvar_t   *com_sv_running;
extern cvar_t   *com_cl_running;
extern cvar_t   *com_introPlayed;
extern cvar_t   *com_animCheck;
extern int com_frameTime;
extern int com_frameNumber;
extern qboolean com_errorEntered;
extern qboolean com_fullyInitialized;
extern qboolean g_bAnimCheck;   /* com_animCheck latched per frame */
extern int com_skelTimeStamp;
extern int bSV_AllowedAllocSkel;
extern int bCL_AllowedAllocSkel;
extern cvar_t *com_shortversion;
extern cvar_t *com_version;
extern cvar_t *sv_paused;
extern cvar_t *cl_paused;
extern int com_safemode;
extern int g_bDObjInited;
extern unsigned short g_empty;
extern int s_hunkTotal;
extern int com_hunkMeminfoRunningTotal;
extern int fs_checksumFeed;
extern int holdrand;
/* universal/surfaceflags.c */
typedef struct {
	const char	*name;
	int		clearSolid;
	int		surfaceFlags;
	int		contents;
} infoParm_t;
extern infoParm_t infoParms[];
typedef struct {
	int		mark;
	int		tempMark;
	int		permanent;
	int		temp;
} hunkUsed_t;
extern hunkUsed_t hunk_high;
extern hunkUsed_t hunk_low;
extern int fs_loadingMode;
extern int time_game, time_frontend, time_backend;

/*
=============================================================================
                        CMD
=============================================================================
*/

void Cbuf_Init( void );
void Cbuf_AddText( const char *text );
void Cbuf_InsertText( const char *text );
void Cbuf_ExecuteText( int exec_when, const char *text );
void Cbuf_Execute( void );

void Cmd_Init( void );
void Cmd_Shutdown( void );
void Cmd_AddCommand( const char *cmd_name, xcommand_t function );
void Cmd_RemoveCommand( const char *cmd_name );
void Cmd_CommandCompletion( void ( *callback )( const char *s ) );
int Cmd_Argc( void );
char *Cmd_Argv( int arg );
void Cmd_ArgvBuffer( int arg, char *buffer, int bufferLength );
#ifdef SINGLEPLAYER
char *Cmd_Args( void );
#else
char *Cmd_Args( int start );
#endif
void Cmd_ArgsBuffer( char *buffer, int bufferLength );
void Cmd_TokenizeString( const char *text_in );
void Cmd_ExecuteString( const char *text );

/*
=============================================================================
                        CVAR
=============================================================================
*/

cvar_t *Cvar_Get( const char *var_name, const char *var_value, int flags );
cvar_t *Cvar_Set2( const char *var_name, const char *value, qboolean force );
cvar_t *Cvar_FindVar( const char *var_name );
void Cvar_Set( const char *var_name, const char *value );
void Cvar_SetLatched( const char *var_name, const char *value );
void Cvar_SetValue( const char *var_name, float value );
void Cvar_Reset( const char *var_name );
void Cvar_VMSet( vmCvar_t *vmCvar, const char *value );
void Cvar_Register( vmCvar_t *vmCvar, const char *varName, const char *defaultValue, int flags );
void Cvar_Update( vmCvar_t *vmCvar );
void Cvar_Init( void );
void Cvar_ResetScriptInfo( void );
void Cvar_Shutdown( void );
void Cvar_AddCommands( void );

float Cvar_VariableValue( const char *var_name );
int Cvar_VariableIntegerValue( const char *var_name );
char *Cvar_VariableString( const char *var_name );
void Cvar_VariableStringBuffer( const char *var_name, char *buffer, int bufsize );
void Cvar_CommandCompletion( void ( *callback )( const char *s ) );
void Cvar_SetCheatState( void );
qboolean Cvar_Command( void );
void Cvar_WriteVariables( fileHandle_t f );
void Cvar_WriteDefaults( fileHandle_t f );
char *Cvar_InfoString( int bit );
char *Cvar_InfoString_Big( int bit );
void Cvar_InfoStringBuffer( int bit, char *buff, int buffsize );
void Com_CvarDump( int channel );
void SV_SetConfig( int start, int max, int bit );

extern cvar_t   *cvar_vars;
extern cvar_t   *cvar_cheats;
extern int cvar_modifiedFlags;
extern cvar_t cvar_indexes[];
extern int cvar_numIndexes;

/*
=============================================================================
                        FILESYSTEM
=============================================================================
*/

qboolean FS_Initialized( void );
void FS_InitFilesystem( void );
void FS_Restart( int checksumFeed );
qboolean FS_ConditionalRestart( int checksumFeed );
void FS_Shutdown( qboolean closemfp );
/* the number of files from FS_ReadFile that are not freed yet */
int FS_LoadStack( void );
void FS_AddCommands( void );
void FS_RemoveCommands( void );

/* the cached-asset record FS_GetDataForFile returns; the asset's loader owns data and
   clearCallback, which runs on the record when the file system goes away */
typedef struct fileData_s {
	char    *name;
	void    *data;
	void  ( *clearCallback )( struct fileData_s * );
} fileData_t;
fileData_t *FS_GetDataForFile( const char *dir, const char *name, const char *ext );

int FS_FOpenFileRead( const char *qpath, fileHandle_t *file, qboolean uniqueFILE );
int FS_FOpenFileReadStream( const char *qpath, fileHandle_t *file, qboolean uniqueFILE );
fileHandle_t FS_FOpenFileWrite( const char *filename );
fileHandle_t FS_FOpenTextFileWrite( const char *filename );
fileHandle_t FS_FOpenFileAppend( const char *filename );
int FS_FOpenFileByMode( const char *qpath, fileHandle_t *f, fsMode_t mode );
void FS_FCloseFile( fileHandle_t f );
int FS_Read( void *buffer, int len, fileHandle_t f );
int FS_Read2( void *buffer, int len, fileHandle_t f );
int FS_Write( const void *buffer, int len, fileHandle_t f );
void QDECL FS_Printf( fileHandle_t f, const char *fmt, ... );
int FS_Seek( fileHandle_t f, int offset, int origin );
int FS_FTell( fileHandle_t f );
void FS_Flush( fileHandle_t f );
void FS_ForceFlush( fileHandle_t f );
int FS_filelength( fileHandle_t f );
int FS_ReadFile( const char *qpath, void **buffer );
void FS_FreeFile( void *buffer );
void FS_WriteFile( const char *qpath, const void *buffer, int size );
void FS_ResetFiles( void );
void FS_CopyFile( char *fromOSPath, char *toOSPath );
qboolean FS_CreatePath( char *OSPath );

char **FS_ListFiles( const char *path, const char *extension, int *numfiles );
void FS_FreeFileList( char **list );
int FS_GetFileList( const char *path, const char *extension, char *listbuf, int bufsize );
int FS_GetModList( char *listbuf, int bufsize );

qboolean FS_SV_FileExists( const char *file );
fileHandle_t FS_SV_FOpenFileWrite( const char *filename );
int FS_SV_FOpenFileRead( const char *filename, fileHandle_t *fp );
void FS_SV_Rename( const char *from, const char *to );

void FS_PureServerSetLoadedPaks( const char *pakSums, const char *pakNames );
void FS_PureServerSetReferencedPaks( const char *pakSums, const char *pakNames );
void FS_ShutdownServerPakNames( void );
void FS_ShutdownServerReferencedPaks( void );
void FS_ClearPakReferences( int flags );
void FS_Path_f( void );
void FS_FullPath_f( void );
void FS_Dir_f( void );
void FS_NewDir_f( void );
void FS_TouchFile_f( void );

/*
=============================================================================
                        Q_SHARED  (universal/q_shared.c)
=============================================================================
*/

float Com_Clamp( float min, float max, float value );
char *Com_SkipPath( char *pathname );
void Com_StripExtension( const char *in, char *out );
void Com_StripFilename( char *in, char *out );
void Com_DefaultExtension( char *path, int maxSize, const char *extension );
void Com_BeginParseSession( const char *name );
void Com_EndParseSession( void );
void Com_ResetParseSessions( void );
char *Com_Parse( char **data_p );
char *Com_ParseExt( char **data_p, qboolean allowLineBreaks );
qboolean Com_BitCheck( const int array[], int bitNum );
void Com_BitSet( int array[], int bitNum );
void Com_BitClear( int array[], int bitNum );

void Swap_Init( void );
short BigShort( short l );
int BigLong( int l );
float BigFloat( float l );
#ifdef SINGLEPLAYER
short LittleShort( short l );
int LittleLong( int l );
float LittleFloat( float l );
#else
// nothing to swap on x86
#ifndef UIDLL
static short LittleShort( short l ) { return l; }
static int LittleLong( int l ) { return l; }
static float LittleFloat( float l ) { return l; }
#endif
#endif

int Q_isprint( int c );
int Q_islower( int c );
int Q_isupper( int c );
int Q_isalpha( int c );
int Q_isnumeric( int c );
int Q_isalphanumeric( int c );
int Q_isnamechar( int c );
char *Q_strrchr( const char *string, int c );
void Q_strncpyz( char *dest, const char *src, int destsize );
int Q_stricmpn( const char *s1, const char *s2, int n );
int Q_strncmp( const char *s1, const char *s2, int n );
int Q_stricmp( const char *s1, const char *s2 );
char *Q_strlwr( char *s1 );
char *Q_strupr( char *s1 );
void Q_strcat( char *dest, int size, const char *src );
char *Q_CleanStr( char *string );
char Q_CleanCharacter( char c );
int Q_strncasecmp( char *s1, char *s2, int n );
int Q_strcasecmp( char *s1, char *s2 );
/* dest is always terminated.  The result is that of _vsnprintf: negative if
 * the text did not fit. */
int QDECL Com_sprintf( char *dest, int size, const char *fmt, ... );
char *QDECL va( char *format, ... );
float *tv( float x, float y, float z );

char *Info_ValueForKey( const char *s, const char *key );
void Info_NextPair( const char **head, char *key, char *value );
void Info_RemoveKey( char *s, const char *key );
void Info_RemoveKey_Big( char *s, const char *key );
qboolean Info_Validate( const char *s );
void Info_SetValueForKey( char *s, const char *key, const char *value );
void Info_SetValueForKey_Big( char *s, const char *key, const char *value );

float GetLeanFraction( float f );
float UnGetLeanFraction( float f );
void AddLeanToPosition( float *pos, float yaw, float leanFrac, float leanDist, float scale );
void OrientationPosToWorldPos( const orientation_t *orient, const float *pos, float *out );
void OrientationDirToWorldDir( const orientation_t *orient, const float *dir, float *out );
void OrientationPosFromWorldPos( const orientation_t *orient, const float *worldPos, float *out );
void OrientationDirFromWorldDir( const orientation_t *orient, const float *worldDir, float *out );

qboolean CL_GameCommand( void );
qboolean SV_GameCommand( void );
int UI_GameCommand( void );
int Com_SurfaceTypeFromName( const char *name );
const char *Com_SurfaceTypeToName( int type );
int Com_AddToString( const char *src, char *msg, int len, int maxlen, int mayAddQuotes );

/*
=============================================================================
                        PARSER, NOISE, HUFFMAN, MD4, VM
=============================================================================
*/

extern parseInfo_t *parseInfo;   /* the active parse session */

void Com_NoiseInit( void );
float GetNoiseValue( int x, int y, int z, int t );
/* noise from -1 to 1 */
double Com_NoiseGet4f( float x, float y, float z, float t );

void Huff_Init( huffman_t *huff );
void Huff_Compress( msg_t *mbuf, int offset );
void Huff_Decompress( msg_t *mbuf, int offset );
void Huff_addRef( huff_t *huff, byte ch );
int Huff_Receive( node_t *node, int *ch, byte *fin );
void Huff_offsetReceive( node_t *node, int *ch, byte *fin, int *offset );
void Huff_transmit( huff_t *huff, int ch, byte *fout );
void Huff_offsetTransmit( huff_t *huff, int ch, byte *fout, int *offset );
void Huff_putBit( int bit, byte *fout, int *offset );
int Huff_getBit( byte *fin, int *offset );
extern qboolean msgInit;
void MSG_initHuffman( void );

#ifndef __cplusplus
int Sys_LowPhysicalMemory( void );
int Sys_MonkeyShouldBeSpanked( void );
void Sys_Print( const char *msg );
int SEH_GetCurrentLanguage( void );
void CL_CDDialog( void );
void CL_EndgameMenu( void );
void CL_ShutdownAll( void );
void CL_InitKeyCommands( void );
int XAnimSetUser( int slot );
void XModelEnforceExist( int enforce );
void Net_DisplayProfile( void );
int CL_DrawString( int x, int y, const char *text, int shadow, int charWidth, int charHeight, int maxChars );
void CL_Netchan_AddOOBProfilePacket( int iSize );
void VM_Init( void );
#endif
vm_t *VM_Create( const char *module, int ( *systemCalls )( int * ) );
vm_t *VM_Restart( vm_t *vm );
void VM_Free( vm_t *vm );
void VM_Clear( void );
int QDECL VM_Call( vm_t *vm, int callnum, ... );
extern vm_t     *currentVM;

char *getBuildNumber( void );

void StatMon_Warning( int type, int duration, const char *materialName );
void StatMon_GetStatsArray( const statmonitor_t **array, int *count );
void StatMon_Reset( void );

/*
=============================================================================
                        SYSTEM  (win32)
=============================================================================
*/

void Sys_Init( void );
void QDECL Sys_Error( const char *error, ... );
int Sys_Milliseconds( void );
const char *Sys_DateTimeStamp( void );
sysEvent_t Sys_GetEvent( void );
void Sys_ShowConsole( int level, qboolean quitOnClose );
void Sys_OutOfMemError( void );
qboolean Sys_ShouldReconfigure( void );
void Sys_SetConfigCvars( int configSum );
int Sys_GetVideoRam( void );	/* in bytes, 0 when unknown */
int Sys_GetSystemRam( void );
double Sys_GetCPUSpeed( void );
qboolean Sys_ConfigureChecksumChanged( int checksum );
qboolean Sys_CheckCrashOrRerun( void );
void Sys_DestroySplashWindow( void );
void Sys_HideSplashWindow( void );
void Sys_DestroyConsole( void );
/* win_platform.c */
extern unsigned int sys_timeBase;
extern int sys_timeBaseInit;
/* win_main.c */
extern cvar_t *sys_cpuMHz;
extern cvar_t *sys_sysMB;
extern cvar_t *sys_vidMB;
/* the hardware we run on, see Sys_DetectHardware: the speed of the processor,
   and the size of the system and of the video memory */
typedef struct {
	double  cpuMHz;
	int     sysMB;
	int     vidMB;
} sysInfo_t;
extern sysInfo_t sys_info;
void Sys_GetInfo( sysInfo_t *info );
extern int sys_hasSSE;
extern int sys_monkeySpank;
/* removes the file that tells if the game quit properly */
int  Sys_DeleteInstanceMarker( void );
qboolean Sys_IsLANAddress( netadr_t adr );
/* win_shared.c: the search path defaults.  Sys_DefaultHomePath returns NULL on
 * Windows, where fs_basepath is the home path as well. */
char *Sys_DefaultCDPath( void );
char *Sys_DefaultBasePath( void );
char *Sys_DefaultHomePath( void );
char *Sys_DefaultInstallPath( void );
char *Sys_Cwd( void );
char **Sys_ListFiles( const char *directory, const char *extension, const char *filter, int *numfiles, int wantsubs );
void Sys_FreeFileList( char **list );
#ifdef SINGLEPLAYER
void Sys_BeginStreamedFile( fileHandle_t f, int readahead );
void Sys_EndStreamedFile( fileHandle_t f );
int Sys_StreamedRead( void *buffer, int size, int count, fileHandle_t f );
void *Sys_LoadDll( const char *name, int ( **entryPoint )( int, ... ), int ( *systemcalls )( int, ... ) );
#else
void *Sys_LoadDll( const char *name, char *fqpath, int ( **entryPoint )( int, ... ), int ( *systemcalls )( int, ... ) );
#endif
char *SEH_LocalizeTextMessage( const char *text, const char *type, int flag );
void SEH_UpdateLanguageInfo( void );
void Conbuf_AppendText( const char *msg );
void IN_Shutdown( void );
void IN_Init( void );

/*
=============================================================================
                        CLIENT / SERVER SYSTEMS

    What the common code needs from the client and the server.
=============================================================================
*/

void CL_Init( void );
void CL_Shutdown( void );
#ifdef SINGLEPLAYER
void CL_Frame( int msec );
#else
void CL_Frame( int msec, int realMsec );
#endif
void CL_Disconnect( qboolean showMainMenu );
void CL_ShutdownCGame( void );
void CL_ShutdownUI( void );
void CL_ShutdownRef( void );
void CL_StartHunkUsers( void );
/* msgtime 0 takes the time from the channel's cvar */
void CL_ConsolePrint( int channel, const char *txt, int msgtime, int width );
void CL_ConsoleFixPosition( void );
#ifdef SINGLEPLAYER
void CL_PacketEvent( netadr_t from, msg_t *msg );
#else
void CL_PacketEvent( netadr_t from, msg_t *msg, int time );
#endif
void CL_KeyEvent( int key, int down, unsigned time );
void CL_CharEvent( int key );
void CL_MouseEvent( int dx, int dy, int time );
void CL_JoystickEvent( int axis, int value, int time );
void CL_ForwardCommandToServer( const char *string );
qboolean CL_CDKeyValidate( const char *key, const char *checksum );
qboolean CL_WWWBadChecksum( const char *pakname );

/*
 * Debug lines are drawn between two points in the world, until they have been
 * flushed duration times.  color is four floats.  fromServer tells the lines
 * of the local server from those of the client, as each flushes its own.
 */
void CL_AddDebugLine( const float *start, const float *end, const float *color,
					  int depthTest, int duration, int fromServer );
/*
 * Debug strings are drawn at a point in the world, until the next flush.
 * color is four floats.
 *
 * CL_FlushDebugData drops the strings, and the lines whose time is up.  The
 * renderer calls it for those of the client once it has drawn them, the
 * server for its own before it runs a frame.  Nothing is added or dropped
 * while the renderer is not running.
 */
void CL_AddDebugString( const float *origin, const float *color, float scale,
						const char *text, int fromServer );
void CL_FlushDebugData( int fromServer );
/*
 * The server is changing the map: sets cl_serverloadmap and
 * cl_serverloadgametype, from which the cgame takes the names for the loading
 * screen.
 */
void CL_SetupForNewServerMap( const char *mapname, const char *gametype );
void CIN_CloseAllVideos( void );
void Key_WriteBindings( fileHandle_t f );
void Key_Bind_f( void );
void Key_Unbind_f( void );
void Key_Unbindall_f( void );
void Key_Bindlist_f( void );

void SV_Init( void );
/* sv_main.c: a restart from the console saves the game first */
void SV_Vid_Restart( void );
void SV_Snd_Restart( void );
void SV_Shutdown( const char *finalmsg );
void SV_ShutdownGameProgs( void );
void SV_Frame( int msec );
void SV_AddDedicatedCommands( void );
void SV_RemoveDedicatedCommands( void );
void SV_PacketEvent( netadr_t from, msg_t *msg );
void SV_SetConfigValueForKey( int start, const char *key, const char *value, int max );

void NET_Init( void );
qboolean NET_GetLoopPacket( netsrc_t sock, netadr_t *net_from, msg_t *net_message );
#ifdef SINGLEPLAYER
void Netchan_Init( void );
#else
void Netchan_Init( int qport );
#endif
/* net_chan_mp.c, msg.c */
extern cvar_t *net_profile;
extern cvar_t *net_showprofile;
extern cvar_t *net_lanauthorize;
extern int net_iProfilingOn;
void MSG_Init( msg_t *buf, byte *data, int length );
#ifdef SINGLEPLAYER
void MSG_InitOOB( msg_t *buf, byte *data, int length );
void MSG_Clear( msg_t *buf );
void MSG_Bitstream( msg_t *buf );
void MSG_BeginReadingOOB( msg_t *msg );
void MSG_WriteChar( msg_t *sb, int c );
void MSG_WriteFloat( msg_t *sb, float f );
void MSG_WriteAngle( msg_t *sb, float f );
void MSG_WriteAngle16( msg_t *sb, float f );
int MSG_ReadChar( msg_t *msg );
float MSG_ReadFloat( msg_t *msg );
float MSG_ReadAngle16( msg_t *msg );
void MSG_WriteDelta( msg_t *msg, int oldV, int newV, int bits );
int MSG_ReadDelta( msg_t *msg, int oldV, int bits );
void MSG_WriteDeltaFloat( msg_t *msg, float oldV, float newV );
float MSG_ReadDeltaFloat( msg_t *msg, float oldV );
void MSG_WriteDeltaUsercmd( msg_t *msg, const usercmd_t *from, const usercmd_t *to );
void MSG_ReadDeltaUsercmd( msg_t *msg, const usercmd_t *from, usercmd_t *to );
void MSG_WriteDeltaField( msg_t *msg, const byte *from, const byte *to, const netField_t *field );
void MSG_ReadDeltaField( msg_t *msg, const byte *from, byte *to, const netField_t *field, qboolean print );
void MSG_WriteDeltaHudElems( msg_t *msg, const hudelem_t *from, const hudelem_t *to, int count );
void MSG_ReadDeltaHudElems( msg_t *msg, const hudelem_t *from, hudelem_t *to, int count );
#endif
int MSG_ReadBits( msg_t *msg, int bits );

#ifdef SINGLEPLAYER
void Scr_Init( int developer, int developerScript );
#else
void Scr_Init( int developer, int developerScript, int abortOnError );
#endif
void Scr_Shutdown( void );

/*
 * The server's game VM.  It is here rather than in server.h for cmd.c, which
 * hands it the console commands that nothing else knows.
 */
extern vm_t     *vm;

/* The two client VMs. */
extern vm_t     *cgvm;
extern vm_t     *uivm;
extern void     *s_hunkData;
extern fileHandle_t com_journalDataFile;

/*
 * the common code looks at cls.rendererStarted, cls.uiStarted, cls.cddialog
 * and cls.realtime
 */
#if !defined( UIDLL ) && !defined( GAMEDLL ) && !defined( CGAMEDLL )
#ifdef SINGLEPLAYER
#include "cl_static.h"
#else
#include "../client_mp/cl_static.h"
#endif
#endif

/* the state of the server */
typedef enum { SS_DEAD, SS_LOADING, SS_GAME } serverState_t;
/* sv_main_mp.c */
extern cvar_t *sv_gametype;
extern cvar_t *sv_hostname;
extern cvar_t *sv_maxRate;
extern int g_xanim_user;   /* XAnim pool selector */
extern int xmodel_animCheck;
extern int g_EnforceExist;   /* cl_xmodelcheck, latched */

extern char cl_cdkey[34];
extern char cl_cdkeychecksum[10];
extern cvar_t *cl_language;
extern int cl_connectedToPureServer;
extern int g_currentAsian;
extern cvar_t *fs_ignoreLozalized;
extern int fs_numServerPaks;
extern int fs_serverPaks[];

/* cl_console_mp.c */
int FastRound( float f );

/* cl_keys_mp.c */
void Key_Shutdown( void );
void Key_ClearStates( void );

/* crt_thunks.c */
long Q_atoi( const char *string );

/* com_math.c */
signed char ClampChar( int i );
float Q_acos( float c );
vec_t VectorDistanceSquared( const vec3_t p1, const vec3_t p2 );
void VectorNormalizeFast( vec3_t v );
vec_t VectorNormalize2( const vec3_t v, vec3_t out );
void VectorInverse( vec3_t v );
void PerpendicularVector( vec3_t dst, const vec3_t src );
void MatrixMultiply( float in1[3][3], float in2[3][3], float out[3][3] );
float *MatrixTransposeTransformVector( const vec3_t in, float m[12], vec3_t out );
void MatrixTransformVector33( const vec3_t in, const float m[9], vec3_t out );
void MatrixInverse( const float in[9], float out[9] );
qboolean PlaneFromPoints( vec4_t plane, const vec3_t a, const vec3_t b, const vec3_t c );
float RadiusFromBounds( const vec3_t mins, const vec3_t maxs );
void ClearBounds( vec3_t mins, vec3_t maxs );
void AddPointToBounds( const vec3_t v, vec3_t mins, vec3_t maxs );
void AnglesToAxis( const vec3_t angles, vec3_t axis[3] );
void _VectorSubtract( const vec3_t veca, const vec3_t vecb, vec3_t out );
void _VectorAdd( const vec3_t veca, const vec3_t vecb, vec3_t out );

/* cl_net_chan_mp.c */
void CL_Netchan_PrintProfileStats( qboolean bPrintToConsole );

/* stringed_hooks.cpp */
const char *SEH_GetLanguageName( int language );
int SEH_VerifyLanguageSelection( int language );
char *SEH_StringEd_GetString( const char *key );
char *SEH_SafeTranslateString( const char *key );
int SEH_ReadCharFromString( unsigned char **pCursor, int *pIsPunct );
int SEH_PrintStrlen( char *string );
int SEH_InitLanguage( void );
qboolean SEH_GetLanguageIndexForName( const char *name, int *languageOut );
void SEH_Init_StringEd( void );
void SEH_Shutdown_StringEd( void );

/* scr_import.c */
void *Scr_NearHook( const void *gameCallbacks );

/* cmd.c */
void Cmd_TokenizeString2( const char *text_in, int max_tokens );

/* common.c */
qboolean Com_LoadCvarsFromBuffer( const char **cvarNames, int cvarCount, char *text, const char *filename );
qboolean Com_SaveCvarsToBuffer( const char **cvarNames, int cvarCount, char *buffer, int bufferSize );
void *Com_GetWeaponInfoMemory( int size, int *pPrevOwner, int owner );
void *Hunk_AllocXModelPrecache( int size );
void Com_SafeClientDObjFree( int handle, unsigned int releaseTree );
void Com_SafeServerDObjFree( int handle, unsigned int releaseTree );
void Com_FreeWeaponInfoMemory( int owner, int iSource );
void Com_XAnimFreeSmallTree( void *tree );

/* files.c */
char *FS_ShiftStr( const char *string, int shift );
const char *FS_LoadedPakNames( void );
const char *FS_LoadedPakPureChecksums( void );
const char *FS_ReferencedPakNames( void );
const char *FS_ReferencedPakPureChecksums( void );
qboolean FS_ComparePaks( char *neededpaks, int len, qboolean dlstring );
qboolean FS_idPak( const char *pak, const char *base );
int FS_FileIsInPAK( const char *filename, int *pChecksum );
void FS_SetRestrictions( void );

/* msg_mp.c */
char *MSG_ReadBigString( msg_t *msg );
char *MSG_ReadString( msg_t *msg );
char *MSG_ReadStringLine( msg_t *msg );
int MSG_ReadBit( msg_t *msg );
int MSG_ReadBitsCompress( const byte *input, byte *outputBuf, int readsize );
int MSG_ReadByte( msg_t *msg );
int MSG_ReadLong( msg_t *msg );
int MSG_ReadShort( msg_t *msg );
int MSG_WriteBitsCompress( const byte *datasrc, int bytecount, byte *buffdest );
qboolean MSG_ReadDeltaArchivedEntity( msg_t *msg, const byte *from, byte *to, int number );
qboolean MSG_ReadDeltaStruct( msg_t *msg, const byte *from, byte *to, unsigned int number, int numFields, int indexBits, const netField_t *stateFields );
void MSG_BeginReading( msg_t *msg );
void MSG_ReadData( msg_t *msg, void *data, int len );
void MSG_ReadDeltaPlayerstate( msg_t *msg, const playerState_t *from, playerState_t *to );
void MSG_ReadDeltaUsercmdKey( msg_t *msg, int key, const usercmd_t *from, usercmd_t *to );
void MSG_SetDefaultUserCmd( const playerState_t *ps, usercmd_t *ucmd );
void MSG_WriteBigString( msg_t *sb, const char *s );
void MSG_WriteBit0( msg_t *msg );
void MSG_WriteBit1( msg_t *msg );
void MSG_WriteBits( msg_t *msg, int value, int bits );
void MSG_WriteByte( msg_t *msg, int c );
void MSG_WriteData( msg_t *msg, int length, const void *data );
void MSG_WriteDeltaArchivedEntity( msg_t *msg, const byte *from, const byte *to, qboolean force );
void MSG_WriteDeltaEntity( msg_t *msg, const entityState_t *from, const entityState_t *to, qboolean force );
void MSG_WriteDeltaClient( msg_t *msg, const clientState_t *from, const clientState_t *to, qboolean force );
qboolean MSG_ReadDeltaEntity( msg_t *msg, const entityState_t *from, entityState_t *to, int number );
qboolean MSG_ReadDeltaClient( msg_t *msg, const clientState_t *from, clientState_t *to, int number );
void MSG_WriteDeltaPlayerstate( msg_t *msg, const playerState_t *from, const playerState_t *to );
void MSG_WriteDeltaUsercmdKey( msg_t *msg, int key, const usercmd_t *from, const usercmd_t *to );
void MSG_WriteLong( msg_t *msg, int c );
void MSG_WriteReliableCommandToBuffer( const char *pszCommand, int iBufferSize, char *pszBuffer );
void MSG_WriteShort( msg_t *msg, int c );
void MSG_WriteString( msg_t *sb, const char *s );

/* net_chan_mp.c */
const char *NET_AdrToString( netadr_t a );
qboolean NET_CompareAdr( netadr_t a, netadr_t b );
qboolean NET_CompareBaseAdr( netadr_t a, netadr_t b );
int NET_CompareAdrSigned( netadr_t *a, netadr_t *b );
int NET_CompareBaseAdrSigned( netadr_t *a, netadr_t *b );
qboolean NET_IsLocalAddress( netadr_t adr );
qboolean NET_StringToAdr( const char *s, netadr_t *a );
qboolean Netchan_Process( netchan_t *chan, msg_t *msg );
void NET_OutOfBandData( netsrc_t sock, netadr_t adr, int len, const void *data );
void NET_OutOfBandPrint( netsrc_t sock, netadr_t adr, const char *format, ... );
void NetProf_UpdateStatistics( netProfileStream_t *pStream );
void Netchan_Setup( netchan_t *chan, netsrc_t sock, netadr_t adr, int qport );
void Netchan_Transmit( netchan_t *chan, int length, const byte *data );
void Netchan_TransmitNextFragment( netchan_t *chan );
void NET_SendPacket( netsrc_t sock, int length, const void *data, netadr_t to );
void NetProf_AddPacket( netProfileStream_t *pStream, int iSize, int bFragment );
void NetProf_PrepProfiling( netProfileInfo_t **pProfile );

/* sv_net_chan_mp.c */
void SV_Netchan_PrintProfileStats( qboolean bPrintToConsole );

/* com_files.c */
char **FS_ListFilteredFiles( const char *path, const char *extension, char *filter, int *numfiles );
char *FS_ShortOSFilePath( const char *fullpath );
int FS_Delete( const char *filename );
qboolean FS_FileExists( const char *file );
qboolean FS_MakeReadOnly( const char *filename, qboolean readOnly );
qboolean FS_TouchFile( const char *qpath );
void FS_BuildOSPath( const char *base, const char *game, const char *qpath, char *fs_path );
void FS_ClearDataForFiles( void *lowEnd, void *highEnd );
void FS_ClearMemory( void );
void FS_ConvertPath( char *s );
void FS_Remove( const char *osPath );
void FS_SortFileList( char **filelist, int numfiles );
int FS_FOpenFileRead_Internal( const char *qpath, fileHandle_t *file, qboolean uniqueFILE, int filter_flag );
void FS_Rename( const char *from, const char *to );
qboolean FS_LanguageHasAssets( int language );
#ifdef SINGLEPLAYER
void FS_Copyfiles( const char *fromDir, const char *toDir );
#endif

/* com_shared.c */
int Com_HashKey( const char *string, int maxlen );
int Hunk_ClearTempMemoryHigh( void );
int Hunk_MemoryRemaining( void );
int Hunk_SetMarkLow( void );
void *Hunk_AllocLowAlignInternal( int size, int align );
void *Hunk_AllocLowInternal( int size );
void *Hunk_AllocInternal( int size );
void Com_TouchMemory( void );
void Hunk_ClearTempMemory( void );
void Hunk_ClearToMarkLow( void );
void Hunk_FreeTempMemory( void *buf );
void Z_FreeInternal( void *block );
int Com_RealTime( qtime_t *qtime );
int Hunk_ClearToMarkTemp( void );
int Hunk_SetMarkTemp( void );
void *Hunk_AllocAlignInternal( int size, int align );
int Hunk_ConvertTempToPermLowInternal( void );
int Hunk_SetMark2( void );
void *Hunk_AllocateTempMemoryHighInternal( int size );
void Com_Meminfo_f( void );
void Hunk_ClearToMark2( void );
void *Hunk_ReallocateTempMemory( int size );

/* q_parse.c */
char *Com_ParseOnLine( char **data_p );
void Com_SetCSV( qboolean enabled );
void Com_SkipRestOfLine( char **data_p );
void Com_UngetToken( void );
char *Com_GetLastTokenPos( void );

/* win_input.c */
void IN_Frame( void );
void IN_MouseEvent( int mstate );
int IN_DeactivateWin32Mouse( void );

/* win_main.c */
char *Sys_GetClipboardData( void );
char *Win_LocalizeRef( const char *key );
void Sys_OpenURL( const char *url, int doexit );
void Sys_QueEvent( int time, int type, int value, int value2, int ptrLength, void *ptr );
void Sys_Quit( void );
void Sys_StartProcess( const char *cmd, int doexit );
void Sys_UnloadDll( void *dllHandle );
unsigned Sys_LoadingKeepAlive( void );
void Sys_UnableToLoadDLLError( void );
void Sys_ErrorCleanup( void );
void Sys_RestoreDesktop( void );

/* win_net.c */
qboolean Sys_StringToAdr( const char *s, netadr_t *a );
void NET_Config( qboolean enableNetworking );
void Sys_SendPacket( int length, const void *data, netadr_t to );
void Sys_ShowIP( void );
qboolean Sys_GetPacket( msg_t *net_message, netadr_t *net_from );

/* win_platform.c */
char *Sys_GetCurrentUser( void );
int Sys_GetProcessorId( void );
void Sys_SnapVector( float *v );

/* win_shared.c */
int Sys_DirectoryHasContents( const char *path );
int Sys_HasSSE( void );
unsigned int Sys_DetectVideoRamMegs( void );

/* win_syscon.c */
char *Sys_ConsoleInput( void );
void Sys_CreateConsole( void );
void Sys_CreateSplashWindow( void );
void Sys_SetErrorText( const char *text );
void Sys_ShowSplashWindow( void );

/* win_wndproc.c */
int VID_AppActivate( int fActive, int minimized );
void WIN_DisableAltTab( void );
void WIN_EnableAltTab( void );
byte MapKey( unsigned int uCode, int lParam );

/* files.c */
int FS_CL_ExtractFromPakFile( char *ospath, int game, char *qpath, int unused );

/* the executable's own files, paks and window names */
#ifdef SINGLEPLAYER
#define CONFIG_NAME             "config.cfg"
#define DEFAULT_CONFIG          "default.cfg"
#define CONFIGURE_CSV           "configure.csv"
#define CONFIGURE_CFG           "configure.cfg"
#define GAME_PAK_PREFIX         "sp_"           /* this game's paks, loaded last */
#define OTHER_PAK_PREFIX        "mp_"           /* the other game's paks, not loaded */
#define SOUND_ALIAS_ALL         "all_sp"
#define GAME_WINDOW_NAME        "Call of Duty"
#define CONSOLE_WINDOW_CLASS    "Call of Duty WinConsole"
#define CONSOLE_WINDOW_TITLE    "Call of Duty Console"
#else
#define CONFIG_NAME             "config_mp.cfg"
#define DEFAULT_CONFIG          "default_mp.cfg"
#define CONFIGURE_CSV           "configure_mp.csv"
#define CONFIGURE_CFG           "configure_mp.cfg"
#define SOUND_ALIAS_ALL         "all_mp"
#define GAME_WINDOW_NAME        "Call of Duty Multiplayer"
#define CONSOLE_WINDOW_CLASS    "CoD WinConsole"
#define CONSOLE_WINDOW_TITLE    "CoD Console"
#endif
#endif  /* __QCOMMON_H__ */
