extern "C" {
#include "../qcommon/qcommon.h"
}
#include "scr_local.h"

#include <malloc.h>
int g_scriptfilename;
int g_sourceBuf;
int g_opcodePos;


#define SCR_CODEGEN_INTERN          0
#define SCR_CODEGEN_RELOCATE        1
#define SCR_CODEGEN_DISCARD         2

#define SCR_SOURCEPOS_TABLE_COUNT       2
#define SCR_SOURCEPOS_INITIAL_CAPACITY  0x10000
#define SCR_SOURCEFILE_INITIAL_CAPACITY 0x10
#define SCR_SAVEDSOURCE_NONE            (-1)

#define ERR_SCRIPT  6   /* Com_Error turns it into an ERR_DROP */

typedef struct OpcodeLookup {
	const char     *codePos;
	unsigned int    sourcePosIndex;     /* first slot in the pool */
	unsigned int    sourcePosCount;
	int             profileTime;
} OpcodeLookup;

typedef struct SourceBufferInfo {
	const char     *codePos[2];       /* [0] low hunk mark when it compiled, [1] developer buffer mark */
	char           *buf;               /* Z_Malloc'd, buf then sourceBuf */
	char           *sourceBuf;             /* points inside ->buf */
	int             len;          /* -1 means "file was missing" */
} SourceBufferInfo;

typedef struct SaveSourceBufferInfo {
	char           *sourceBuf;
	int             len;
} SaveSourceBufferInfo;

/* [0] normal code, [1] relocated code */
static OpcodeLookup *g_opcodeLookup[SCR_SOURCEPOS_TABLE_COUNT];
static unsigned int          g_opcodeLookupLen[SCR_SOURCEPOS_TABLE_COUNT];
static unsigned int          g_opcodeLookupMaxLen[SCR_SOURCEPOS_TABLE_COUNT];

/* the flat pool every record indexes into */
static unsigned int         *g_sourcePosLookup;
static unsigned int          g_sourcePosLookupMaxLen;
static unsigned int          g_sourcePosLookupLen;

/* run of positions sharing one opcode */
static const char           *g_currentCodePos;
static unsigned int          g_currentSourcePosCount;

static SourceBufferInfo      *g_sourceBufferLookup;
static unsigned int          g_sourceBufferLookupLen;
static unsigned int          g_sourceBufferLookupMaxLen;

/* only non-NULL while loading a savegame */
static SaveSourceBufferInfo     *g_saveSourceBufferLookup;
static int                   g_saveSourceBufferLookupLen = SCR_SAVEDSOURCE_NONE;


void InitOpcodeLookup( void ) {
	int     i;

	if ( !scr_developer ) {
		return;
	}

	for ( i = 0; i < SCR_SOURCEPOS_TABLE_COUNT; i++ ) {
		g_opcodeLookupMaxLen[i] = SCR_SOURCEPOS_INITIAL_CAPACITY;
		g_opcodeLookupLen[i]    = 0;
		g_opcodeLookup[i]    = (OpcodeLookup *)
			Z_MallocInternal( g_opcodeLookupMaxLen[i] * sizeof( OpcodeLookup ) );
		memset( g_opcodeLookup[i], 0, g_opcodeLookupMaxLen[i] * sizeof( OpcodeLookup ) );
	}

	g_sourcePosLookupMaxLen = SCR_SOURCEPOS_INITIAL_CAPACITY;
	g_sourcePosLookupLen    = 0;
	g_sourcePosLookup = (unsigned int *)
		Z_MallocInternal( g_sourcePosLookupMaxLen * sizeof( unsigned int ) );

	g_currentCodePos      = NULL;
	g_currentSourcePosCount = 0;

	g_sourceBufferLookupMaxLen = SCR_SOURCEFILE_INITIAL_CAPACITY;
	g_sourceBufferLookupLen    = 0;
	g_sourceBufferLookup = (SourceBufferInfo *)
		Z_MallocInternal( g_sourceBufferLookupMaxLen * sizeof( SourceBufferInfo ) );
}

void ShutdownOpcodeLookup( void ) {
	int     i;

	for ( i = 0; i < SCR_SOURCEPOS_TABLE_COUNT; i++ ) {
		if ( g_opcodeLookup[i] ) {
			Z_FreeInternal( g_opcodeLookup[i] );
			g_opcodeLookup[i] = NULL;
		}
	}

	if ( g_sourcePosLookup ) {
		Z_FreeInternal( g_sourcePosLookup );
		g_sourcePosLookup = NULL;
	}

	if ( g_sourceBufferLookup ) {
		for ( i = 0; (unsigned int)i < g_sourceBufferLookupLen; i++ ) {
			Z_FreeInternal( g_sourceBufferLookup[i].buf );
		}
		Z_FreeInternal( g_sourceBufferLookup );
		g_sourceBufferLookup = NULL;
	}

	if ( g_saveSourceBufferLookup ) {
		for ( i = 0; i < g_saveSourceBufferLookupLen; i++ ) {
			if ( g_saveSourceBufferLookup[i].sourceBuf ) {
				Z_FreeInternal( g_saveSourceBufferLookup[i].sourceBuf );
			}
		}
		Z_FreeInternal( g_saveSourceBufferLookup );
		g_saveSourceBufferLookupLen = SCR_SAVEDSOURCE_NONE;
		g_saveSourceBufferLookup      = NULL;
	}
}

void AddOpcodePos( unsigned int sourcePos ) {
	unsigned int            tableIndex;
	OpcodeLookup   *newTable;
	unsigned int           *newPool;

	if ( !scr_developer ) {
		return;
	}
	if ( g_developer_statement == SCR_CODEGEN_DISCARD ) {
		return;
	}

	tableIndex = ( g_developer_statement == SCR_CODEGEN_RELOCATE );

	if ( g_opcodeLookupLen[tableIndex] >= g_opcodeLookupMaxLen[tableIndex] ) {
		g_opcodeLookupMaxLen[tableIndex] *= 2;
		newTable = (OpcodeLookup *)Z_MallocInternal(
			(int)( g_opcodeLookupMaxLen[tableIndex] * sizeof( OpcodeLookup ) ) );
		memset( newTable, 0, g_opcodeLookupMaxLen[tableIndex] * sizeof( OpcodeLookup ) );
		Com_Memcpy( newTable, g_opcodeLookup[tableIndex],
					g_opcodeLookupLen[tableIndex] * sizeof( OpcodeLookup ) );
		Z_FreeInternal( g_opcodeLookup[tableIndex] );
		g_opcodeLookup[tableIndex] = newTable;
	}

	if ( g_sourcePosLookupLen >= g_sourcePosLookupMaxLen ) {
		g_sourcePosLookupMaxLen *= 2;
		newPool = (unsigned int *)Z_MallocInternal(
			(int)( g_sourcePosLookupMaxLen * sizeof( unsigned int ) ) );
		Com_Memcpy( newPool, g_sourcePosLookup,
					g_sourcePosLookupLen * sizeof( unsigned int ) );
		Z_FreeInternal( g_sourcePosLookup );
		g_sourcePosLookup = newPool;
	}

	if ( (const char *)g_opcodePos == g_currentCodePos ) {
		g_opcodeLookupLen[tableIndex]--;
	} else {
		g_currentSourcePosCount = 0;
		g_currentCodePos = (const char *)g_opcodePos;
		g_opcodeLookup[tableIndex][ g_opcodeLookupLen[tableIndex] ].sourcePosIndex =
			g_sourcePosLookupLen;
	}

	if ( g_developer_statement != SCR_CODEGEN_RELOCATE ) {
		g_opcodeLookup[0][ g_opcodeLookupLen[0] ].codePos = g_currentCodePos;
	} else {
		g_opcodeLookup[1][ g_opcodeLookupLen[1] ].codePos = g_currentCodePos
			+ ( (int)g_dev_codePos - g_begin_pos );
	}

	g_sourcePosLookup[ g_opcodeLookup[tableIndex][ g_opcodeLookupLen[tableIndex] ].sourcePosIndex
							 + g_currentSourcePosCount ] = sourcePos;

	g_opcodeLookupLen[tableIndex]++;
	g_currentSourcePosCount++;
	g_sourcePosLookupLen++;
}

static unsigned int GetPrevSourcePos( const char *codePos, unsigned int offset ) {
	unsigned int    tableIndex;
	int             low;
	int             high;
	int             middle;

	tableIndex = !Scr_IsInOpcodeMemory( codePos );

	low  = 0;
	high = (int)g_opcodeLookupLen[tableIndex] - 1;

	while ( low <= high ) {
		middle = ( low + high ) / 2;
		if ( codePos > g_opcodeLookup[tableIndex][middle].codePos ) {
			low = middle + 1;
			if ( low == (int)g_opcodeLookupLen[tableIndex]
			  || codePos <= g_opcodeLookup[tableIndex][low].codePos ) {
				return g_sourcePosLookup[
					g_opcodeLookup[tableIndex][middle].sourcePosIndex + offset ];
			}
		} else {
			high = middle - 1;
		}
	}

	return 0;
}

int Scr_HasSourceFiles( void ) {
	return scr_developer;
}

void Scr_SaveSource( scrSourceIO_t write ) {
	unsigned int    i;

	write( &g_sourceBufferLookupLen, 4 );

	for ( i = 0; i < g_sourceBufferLookupLen; i++ ) {
		write( &g_sourceBufferLookup[i].len, 4 );
		if ( g_sourceBufferLookup[i].len > 0 ) {
			write( g_sourceBufferLookup[i].sourceBuf, g_sourceBufferLookup[i].len );
		}
	}
}

void Scr_LoadSource( scrSourceIO_t read ) {
	int     i;

	read( &g_saveSourceBufferLookupLen, 4 );
	g_saveSourceBufferLookup = (SaveSourceBufferInfo *)Z_MallocInternal(
		g_saveSourceBufferLookupLen * (int)sizeof( SaveSourceBufferInfo ) );

	for ( i = g_saveSourceBufferLookupLen - 1; i >= 0; i-- ) {
		read( &g_saveSourceBufferLookup[i].len, 4 );

		if ( g_saveSourceBufferLookup[i].len > 0 ) {
			g_saveSourceBufferLookup[i].sourceBuf =
				(char *)Z_MallocInternal( (unsigned int)g_saveSourceBufferLookup[i].len );
			read( g_saveSourceBufferLookup[i].sourceBuf, g_saveSourceBufferLookup[i].len );
		} else {
			g_saveSourceBufferLookup[i].sourceBuf = NULL;
		}
	}
}

void Scr_SkipSource( scrSourceIO_t read ) {
	int     count;
	int     i;
	int     sourceLen;

	read( &count, 4 );
	for ( i = count - 1; i >= 0; i-- ) {
		read( &sourceLen, 4 );
		if ( sourceLen > 0 ) {
			read( NULL, sourceLen );
		}
	}
}

static SourceBufferInfo *Scr_GetNewSourceBuffer( void ) {
	SourceBufferInfo    *newFiles;

	if ( g_sourceBufferLookupLen >= g_sourceBufferLookupMaxLen ) {
		g_sourceBufferLookupMaxLen *= 2;
		newFiles = (SourceBufferInfo *)Z_MallocInternal(
			(int)( g_sourceBufferLookupMaxLen * sizeof( SourceBufferInfo ) ) );
		Com_Memcpy( newFiles, g_sourceBufferLookup,
					g_sourceBufferLookupLen * sizeof( SourceBufferInfo ) );
		Z_FreeInternal( g_sourceBufferLookup );
		g_sourceBufferLookup = newFiles;
	}

	return &g_sourceBufferLookup[ g_sourceBufferLookupLen++ ];
}

char *Scr_AddSourceBuffer( const char *filename, const char *codeStart,
						   const char *g_dev_codePos ) {
	fileHandle_t        f;
	int                 sourceLen;
	char               *sourceBuf;
	const char         *source;
	char               *dest;
	char               *tracked;
	char               *trackedSource;
	unsigned int        nameLen;
	int                 i;
	char                c;
	SourceBufferInfo    *record;

	if ( g_saveSourceBufferLookup ) {
		g_saveSourceBufferLookupLen--;
		sourceLen = g_saveSourceBufferLookup[ g_saveSourceBufferLookupLen ].len;
		if ( sourceLen < 0 ) {
			goto missing;
		}

		sourceBuf = (char *)Hunk_AllocateTempMemoryHighInternal( sourceLen + 1 );
		source = g_saveSourceBufferLookup[ g_saveSourceBufferLookupLen ].sourceBuf;
		dest = sourceBuf;
		for ( i = 0; i < sourceLen; i++ ) {
			c = *source++;
			if ( !c ) {
				c = '\n';
			}
			*dest++ = c;
		}
		*dest = '\0';

		if ( g_saveSourceBufferLookup[ g_saveSourceBufferLookupLen ].sourceBuf ) {
			Z_FreeInternal( g_saveSourceBufferLookup[ g_saveSourceBufferLookupLen ].sourceBuf );
		}
	} else {
		sourceLen = FS_FOpenFileByMode( filename, &f, FS_READ );
		if ( sourceLen < 0 ) {
			goto missing;
		}

		sourceBuf = (char *)Hunk_AllocateTempMemoryHighInternal( sourceLen + 1 );
		FS_Read( sourceBuf, sourceLen, f );
		sourceBuf[sourceLen] = '\0';
		FS_FCloseFile( f );
	}

	if ( !g_sourceBufferLookup ) {
		g_sourceBuf = 0;
		return sourceBuf;
	}

	nameLen = strlen( filename );
	tracked = (char *)Z_MallocInternal( (int)( sourceLen + nameLen + 3 ) );
	strcpy( tracked, filename );
	trackedSource = tracked + nameLen + 1;

	source = sourceBuf;
	dest = trackedSource;
	for ( i = 0; i <= sourceLen; i++ ) {
		c = *source++;
		c = ( c == '\n' ) ? '\0' : c;
		*dest++ = c;
	}

	record = Scr_GetNewSourceBuffer();
	record->codePos[0]       = codeStart;
	record->codePos[1]       = g_dev_codePos;
	record->buf               = tracked;
	record->sourceBuf             = trackedSource;
	record->len          = sourceLen;

	g_sourceBuf = (int)trackedSource;
	return sourceBuf;

missing:
	if ( g_sourceBufferLookup ) {
		record = Scr_GetNewSourceBuffer();
		record->codePos[0]       = NULL;
		record->codePos[1]       = NULL;
		record->buf               = NULL;
		record->sourceBuf             = NULL;
		record->len          = -1;
	}
	return NULL;
}

/* prints the source line, with a '*' under the position */
#ifdef SINGLEPLAYER
static void PrintSourcePos( const char *filename, const char *source,
							unsigned int sourcePos )
#else
static void PrintSourcePos( print_msg_type_t channel, const char *filename,
							const char *source, unsigned int sourcePos )
#endif
{
	const char     *lineStart;
	int             line;
	int             lineLen;
	int             column;
	int             i;
	char           *buffer;
	char            c;
	char           *caret;

	lineStart = source;
	line      = 1;

	for ( ; sourcePos; sourcePos-- ) {
		if ( !*source ) {
			lineStart = source + 1;
			line++;
		}
		source++;
	}

	lineLen = strlen( lineStart );
	buffer = (char *)_alloca( lineLen + 1 );
	for ( i = 0; i <= lineLen; i++ ) {
		c = lineStart[i];
		buffer[i] = ( c == '\t' ) ? ' ' : c;
	}

#ifdef SINGLEPLAYER
	Com_Printf( "(file '%s'%s, line %d)\n",
				filename,
				g_saveSourceBufferLookup ? " (savegame)" : "",
				line );
	Com_Printf( "%s\n", buffer );
#else
	Com_PrintMessage( channel, va( "(file '%s'%s, line %d)\n",
								   filename,
								   g_saveSourceBufferLookup ? " (savegame)" : "",
								   line ) );
	Com_PrintMessage( channel, va( "%s\n", buffer ) );
#endif

	column = source - lineStart;
	caret = (char *)_alloca( column + 2 );
	Com_Memset( caret, ' ', column );
	caret[column]     = '*';
	caret[column + 1] = '\0';
#ifdef SINGLEPLAYER
	Com_Printf( "%s\n", caret );
#else
	Com_PrintMessage( channel, va( "%s\n", caret ) );
#endif
}

#ifdef SINGLEPLAYER
void Scr_PrintPrevCodePos( const char *codePos, int offset )
#else
void Scr_PrintPrevCodePos( print_msg_type_t channel, const char *codePos, int offset )
#endif
{
	int                 isDeveloper;
	int                 i;
	const char         *start;

	if ( !scr_developer ) {
#ifdef SINGLEPLAYER
		Com_Printf( "@ %d\n", (int)( codePos - (const char *)scr_programBuffer ) );
#else
		Com_PrintMessage( channel, va( "@ %d\n", (int)( codePos - (const char *)scr_programBuffer ) ) );
#endif
		return;
	}

	isDeveloper = !Scr_IsInOpcodeMemory( codePos );

	for ( i = (int)g_sourceBufferLookupLen - 1; i > 0; i-- ) {
		start = g_sourceBufferLookup[i].codePos[isDeveloper];
		if ( start && start < codePos ) {
			break;
		}
	}

#ifdef SINGLEPLAYER
	PrintSourcePos( g_sourceBufferLookup[i].buf, g_sourceBufferLookup[i].sourceBuf,
#else
	PrintSourcePos( channel, g_sourceBufferLookup[i].buf, g_sourceBufferLookup[i].sourceBuf,
#endif
					GetPrevSourcePos( codePos, offset ) );
}

void QDECL CompileError( unsigned int sourcePos, const char *format, ... ) {
	char        buffer[1024];
	va_list     argptr;

	Com_Printf( "\n" );
	Com_Printf( "******* script compile error *******\n" );

	va_start( argptr, format );
	vsprintf( buffer, format, argptr );
	va_end( argptr );

	if ( !scr_developer ) {
		Com_Printf( "%s\n", buffer );
	} else {
		Com_Printf( "%s: ", buffer );
#ifdef SINGLEPLAYER
		PrintSourcePos( (const char *)g_scriptfilename,
#else
		PrintSourcePos( PRINT_MSG_DEFAULT, (const char *)g_scriptfilename,
#endif
						(const char *)g_sourceBuf, sourcePos );
	}
	Com_Printf( "************************************\n" );
	Com_Error( ERR_DROP, "\x15script compile error\n(see console for details)" );
}

void QDECL CompileError2( const char *codePos, const char *format, ... ) {
	char        buffer[1024];
	va_list     argptr;

	Com_Printf( "\n" );
	Com_Printf( "******* script compile error *******\n" );

	va_start( argptr, format );
	vsprintf( buffer, format, argptr );
	va_end( argptr );

	Com_Printf( "%s: ", buffer );
#ifdef SINGLEPLAYER
	Scr_PrintPrevCodePos( codePos, 0 );
#else
	Scr_PrintPrevCodePos( PRINT_MSG_DEFAULT, codePos, 0 );
#endif
	Com_Printf( "************************************\n" );
	Com_Error( ERR_DROP, "\x15script compile error\n(see console for details)" );
}

#ifndef SINGLEPLAYER
static void RuntimeErrorInternal( print_msg_type_t channel, const char *codePos,
								  unsigned int offset, const char *message,
								  const char *dialogMessage ) {
	int             i;

	Com_PrintMessage( channel, va( "\n******* script runtime error *******\n%s: ", message ) );
	Scr_PrintPrevCodePos( channel, codePos, offset );

	for ( i = g_function_count - 1; i >= 0; i-- ) {
		Com_PrintMessage( channel, "called from:\n" );
		Scr_PrintPrevCodePos( channel, ( (const char **)&g_function_pos )[i], 0 );
	}
	Com_PrintMessage( channel, "************************************\n" );
}
#endif
void RuntimeError( const char *dialogMessage, const char *codePos, int offset,
				   const char *message ) {
#ifdef SINGLEPLAYER
	int             i;
#else
	bool            abortOnError;
#endif

	if ( !scr_developer && !g_terminal_error ) {
		return;
	}

#ifdef SINGLEPLAYER
	Com_Printf( "\n" );
	Com_Printf( "******* script runtime error *******\n" );
	Com_Printf( "%s: ", message );
	Scr_PrintPrevCodePos( codePos, offset );

	for ( i = g_function_count - 1; i >= 0; i-- ) {
		Com_Printf( "called from:\n" );
		Scr_PrintPrevCodePos( ( (const char **)&g_function_pos )[i], 0 );
	}
	Com_Printf( "************************************\n" );
#else
	abortOnError = scr_abort_on_error || g_terminal_error;
	RuntimeErrorInternal( abortOnError ? PRINT_MSG_DEFAULT : PRINT_MSG_LOGFILE_ONLY,
						  codePos, offset, message, dialogMessage );
	if ( !abortOnError ) {
		return;
	}
#endif

	Com_Error( g_terminal_error ? ERR_DROP : ERR_SCRIPT,
			   "\x15script runtime error\n(see console for details)%s%s",
			   dialogMessage ? "\n" : "", dialogMessage ? dialogMessage : "" );
}
