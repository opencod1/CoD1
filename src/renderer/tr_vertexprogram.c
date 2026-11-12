#include "../qcommon/qcommon.h"
#include "tr_local.h"

int g_iProgCount;


/* ------------------------------------------------------------------------- *
 *  ARB_vertex_program setup / loading.
 *
 *  Rather than ask glGenProgramsARB for names, the loader uses a program's
 *  index in g_programs plus one as its ARB object id.
 * ------------------------------------------------------------------------- */

#define R_MAX_VERTEX_PROGRAMS          128       /* g_programs capacity */

vertexProgram_t g_programs[R_MAX_VERTEX_PROGRAMS];


/*
=====================
R_LoadVertexProgram

Load scripts/<name>.vp10 into the next slot of g_programs.  Returns NULL if that
fails.
=====================
*/
vertexProgram_t *R_LoadVertexProgram( const char *name ) {
	vertexProgram_t *program;
	const char      *path;
	const char      *errorString;
	int              fileLength;
	int              errorPosition;
	void            *fileBuffer;

	if ( g_iProgCount == R_MAX_VERTEX_PROGRAMS ) {
		ri.Printf( PRINT_WARNING, "WARNING: tried to load more than %i unique vertex programs in a single map\n",
		           R_MAX_VERTEX_PROGRAMS );
		return 0;
	}

	path = va( "scripts/%s.vp10", name );

	fileLength = ri.FS_ReadFile( path, &fileBuffer );
	if ( fileLength < 0 ) {
		ri.Printf( PRINT_WARNING, "WARNING: couldn't open vertex program '%s'\n", path );
		return 0;
	}

	program = &g_programs[ g_iProgCount ];
	program->glName = g_iProgCount + 1;
	strcpy( program->name, name );

	if ( glConfig.ARBVertexProgram ) {
		qglBindProgramARB( GL_VERTEX_PROGRAM_ARB, program->glName );
		qglProgramStringARB( GL_VERTEX_PROGRAM_ARB, GL_PROGRAM_FORMAT_ASCII_ARB, fileLength, fileBuffer );
		qglBindProgramARB( GL_VERTEX_PROGRAM_ARB, 0 );

		qglGetIntegerv( GL_PROGRAM_ERROR_POSITION_ARB, &errorPosition );
		if ( errorPosition >= 0 ) {
			errorString = (const char *)qglGetString( GL_PROGRAM_ERROR_STRING_ARB );
			ri.Printf( PRINT_WARNING, "WARNING: shader '%s': error in vertex program '%s' at char %i: %s\n",
			           path, errorPosition, errorString );
			qglDeleteProgramsARB( 1, &program->glName );
			ri.FS_FreeFile( fileBuffer );
			return 0;
		}
	}

	ri.FS_FreeFile( fileBuffer );
	++g_iProgCount;
	return program;
}

/*
=====================
R_FindVertexProgram

Return the cached entry whose name matches (case-insensitive), loading it on
demand when it is not present yet.
=====================
*/
vertexProgram_t *R_FindVertexProgram( const char *name ) {
	int i;

	for ( i = 0; i < g_iProgCount; ++i ) {
		if ( !_stricmp( name, g_programs[i].name ) )
			return &g_programs[i];
	}

	return R_LoadVertexProgram( name );
}

/*
======================
R_InitVertexPrograms

Reset the vertex-program table at renderer init.
======================
*/
void R_InitVertexPrograms( void ) {
	R_DeleteVertexPrograms();
}

/*
========================
R_DeleteVertexPrograms

Release every registered ARB program and clear the table.
========================
*/
void R_DeleteVertexPrograms( void ) {
	vertexProgram_t *program;
	int              i;

	if ( glConfig.ARBVertexProgram ) {
		qglBindProgramARB( GL_VERTEX_PROGRAM_ARB, 0 );
		glState.boundVertexProgram = 0;

		program = g_programs;
		for ( i = 0; i < g_iProgCount; ++i, ++program ) {
			qglDeleteProgramsARB( 1, &program->glName );
		}
	}

	g_iProgCount = 0;
}
