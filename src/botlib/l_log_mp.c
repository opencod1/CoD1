/*****************************************************************************
 * name:		l_log_mp.c
 *
 * desc:		log file
 *
 *
 *****************************************************************************/

#include "../qcommon/qcommon.h"
#include "l_libvar.h"

#define MAX_LOGFILENAMESIZE     1024

typedef struct logfile_s {
	char filename[MAX_LOGFILENAMESIZE];
	FILE *fp;
	int numwrites;
} logfile_t;

static logfile_t logfile;

//===========================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//===========================================================================
void Log_AlwaysOpen( char *filename ) {
	if ( !filename || !strlen( filename ) ) {
		Com_Printf( "openlog <filename>\n" );
		return;
	}
	if ( logfile.fp ) {
		Com_Printf( "^1Error: log file %s is already opened\n", logfile.filename );
		return;
	}
	logfile.fp = fopen( filename, "wb" );
	if ( !logfile.fp ) {
		Com_Printf( "^1Error: can't open the log file %s\n", filename );
		return;
	}
	strncpy( logfile.filename, filename, MAX_LOGFILENAMESIZE );
	Com_Printf( "Opened log %s\n", logfile.filename );
}

//===========================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//===========================================================================
void Log_Open( char *filename ) {
	if ( !LibVar( "log", "0" )->value ) {
		return;
	}
	Log_AlwaysOpen( filename );
}

//===========================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//===========================================================================
void Log_Close( void ) {
	if ( !logfile.fp ) {
		return;
	}
	if ( fclose( logfile.fp ) ) {
		Com_Printf( "^1Error: can't close log file %s\n", logfile.filename );
		return;
	}
	logfile.fp = NULL;
	Com_Printf( "Closed log %s\n", logfile.filename );
}

//===========================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//===========================================================================
void Log_Shutdown( void ) {
	if ( logfile.fp ) {
		Log_Close();
	}
}

//===========================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//===========================================================================
void QDECL Log_Write( char *fmt, ... ) {
	va_list ap;

	if ( !logfile.fp ) {
		return;
	}
	va_start( ap, fmt );
	vfprintf( logfile.fp, fmt, ap );
	va_end( ap );
	fflush( logfile.fp );
}

//===========================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//===========================================================================
FILE *Log_FilePointer( void ) {
	return logfile.fp;
}

//===========================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//===========================================================================
void Log_Flush( void ) {
	if ( logfile.fp ) {
		fflush( logfile.fp );
	}
}
