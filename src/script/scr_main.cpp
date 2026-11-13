#include "scr_local.h"

#include <ctype.h>

#define HUNK_TOTAL          ( s_hunkTotal )


#define SCR_LOADING_SCRIPTS ( g_script_loading )
#define SCR_LOADING_ANIMS   ( g_animtree_loading )


#define SCR_CANONICAL_MAP_BYTES     0x20000
#define SCR_FILENAME_BUFFER_SIZE    64

int scr_developer;
int scr_developer_script;
#ifndef SINGLEPLAYER
int scr_abort_on_error;
#endif
unsigned char g_animtree_loading;
unsigned char g_script_loading;
unsigned short         *g_canonicalStrings;
unsigned short          g_canonicalStrCount;
unsigned short  g_animtrees;
unsigned short  g_animTreeNames;
unsigned short g_scripts;   /* the loaded-scripts object */
extern "C" {
int g_far_function_count;
}
unsigned short g_loadedscripts;

qboolean Scr_IsInOpcodeMemory( const char *pos ) {
	return ( (unsigned int)pos >= (unsigned int)scr_programBuffer
		  && (unsigned int)pos <  (unsigned int)scr_programBuffer + (unsigned int)scr_programLen )
		? qtrue : qfalse;
}

qboolean Scr_IsInOpcodeBuffer( const char *pos ) {
	return ( (unsigned int)pos >= (unsigned int)g_dev_op_buf
		  && (unsigned int)pos <  (unsigned int)g_dev_codePos )
		? qtrue : qfalse;
}

qboolean Scr_IsInDeveloperOpcodeMemory( const char *pos ) {
	return ( (unsigned int)pos >= (unsigned int)scr_programBuffer
		  && (unsigned int)pos <  (unsigned int)scr_endScriptBuffer )
		? qtrue : qfalse;
}

bool Scr_IsIdentifier( const char *name ) {
	while ( *name ) {
		if ( !isalnum( *name ) && *name != '_' ) {
			return qfalse;
		}
		name++;
	}
	return qtrue;
}

int Scr_GetFunctionHandle( const char *filename, const char *funcname ) {
	unsigned short  canonical;
	unsigned short  fileId;
	unsigned short  fileObj;
	unsigned short  nameId;
	unsigned short  funcId;
	unsigned int    codePos;

	canonical = Scr_CreateCanonicalFilename( filename );
	fileId = FindVariable( g_scripts, canonical );
	SL_RemoveRefToString( canonical );
	if ( !fileId ) {
		return 0;
	}

	fileObj = FindObject( fileId );
	nameId = SL_FindLowercaseString( funcname );
	if ( !nameId ) {
		return 0;
	}

	funcId = FindVariable( fileObj, nameId );
	if ( !funcId ) {
		return 0;
	}

	codePos = GetVariableValueAddress( funcId )->u.uintValue;
	if ( codePos < (unsigned int)scr_programBuffer ) {
		return 0;
	}
	if ( codePos >= (unsigned int)scr_programBuffer + (unsigned int)scr_programLen ) {
		return 0;
	}
	return (int)( codePos - (unsigned int)scr_programBuffer );
}

void SL_BeginLoadScripts( void ) {
	Hunk_SetMark2();

	g_canonicalStrings = (unsigned short *)Hunk_AllocInternal( SCR_CANONICAL_MAP_BYTES );
	g_canonicalStrCount = 0;
}

void SL_EndLoadScripts( void ) {
	Hunk_ClearToMark2();
}

unsigned short SL_TransferToCanonicalString( unsigned short handle ) {
	RefString   *entry = GetRefString( handle );
	unsigned short      id;

	if ( entry->user & SCR_STRING_USER_CANONICAL ) {
		entry->refCount--;
	} else {
		entry->user |= SCR_STRING_USER_CANONICAL;
	}

	id = g_canonicalStrings[handle];
	if ( id ) {
		return id;
	}
	g_canonicalStrCount++;
	g_canonicalStrings[handle] = g_canonicalStrCount;
	return g_canonicalStrCount;
}

unsigned short SL_FindCanonicalString( const char *text ) {
	return g_canonicalStrings[ SL_FindString( text ) ];
}

void Scr_BeginLoadScripts( void ) {
	SCR_LOADING_SCRIPTS = 1;

	InitOpcodeLookup();
	Scr_InitDeveloperOpcodes();

	g_scripts    = Scr_AllocArray();
	g_loadedscripts = Scr_AllocArray();

	scr_programBuffer = (int)Hunk_AllocLowInternal( 0 );
	scr_programLen = 0;
	scr_endScriptBuffer = 0;

	SL_BeginLoadScripts();
	g_fieldBuffer = NULL;

	Scr_BeginLoadAnimTrees();
}

void Scr_BeginLoadAnimTrees( void ) {
	g_xanim_num[ g_xanim_user ] = 0;
	SCR_LOADING_ANIMS = 1;
	g_xanim_lookup[ 128 * g_xanim_user ] = 0;

	g_animtrees = Scr_AllocArray();
	g_animtree_node = 0;
}

qboolean Scr_LoadScript( const char *filename ) {
	unsigned short  canonical;
	unsigned short  fileId;
	int             sourceBuf;
	int             savedSourcePos;
	const char     *savedFilename;
	void           *sourceMem;
	char            name[SCR_FILENAME_BUFFER_SIZE];
	sval_u          parseTree;

	canonical = Scr_CreateCanonicalFilename( filename );

	if ( FindVariable( g_loadedscripts, canonical ) ) {
		SL_RemoveRefToString( canonical );
		return FindVariable( g_scripts, canonical ) != 0 ? qtrue : qfalse;
	}

	GetVariableIndexInternal( g_loadedscripts, canonical );
	SL_RemoveRefToString( canonical );

	currentPos = 0;

	strncpy( name, canonical ? SL_ConvertToString( canonical ) : NULL,
			 SCR_FILENAME_BUFFER_SIZE );
	strncat( name, ".gsc", SCR_FILENAME_BUFFER_SIZE );

	savedSourcePos = g_sourceBuf;
	sourceMem = (void *)Hunk_AllocLowInternal( 0 );

	sourceBuf = (int)Scr_AddSourceBuffer( name, (const char *)sourceMem, g_dev_codePos );
	if ( !sourceBuf ) {
		return qfalse;
	}

	savedFilename = (const char *)g_scriptfilename;
	g_animTreeNames = 0;
	g_far_function_count = 0;
	g_scriptfilename = (int)name;

	ScriptParse( (const char *)sourceBuf, &parseTree );

	fileId = GetVariable( g_scripts, canonical );
	ScriptCompile( parseTree, GetObject( fileId ) );

	g_scriptfilename = (int)savedFilename;
	g_sourceBuf = savedSourcePos;
	return qtrue;
}

void Scr_EndLoadScripts( void ) {
	SCR_LOADING_SCRIPTS = 0;
	SL_EndLoadScripts();

	ClearObject( g_loadedscripts );
	RemoveRefToObject( g_loadedscripts );
	g_loadedscripts = 0;

	ClearObject( g_scripts );
	RemoveRefToObject( g_scripts );
	g_scripts = 0;

	Scr_InsertDeveloperOpcodes();
	SL_ShutdownSystem( SCR_STRING_USER_CANONICAL );
}


void Scr_PrecacheAnimTrees( void *allocFn ) {
	int i;

	for ( i = 1; i <= g_xanim_num[ g_xanim_user ]; i++ ) {
		Scr_LoadAnimTreeAtIndex( i, (void *(*)( int ))allocFn );
	}
}

void Scr_EndLoadAnimTrees( void ) {
	SCR_LOADING_ANIMS = 0;

	ClearObject( g_animtrees );
	RemoveRefToObject( g_animtrees );
	g_animtrees = 0;

	if ( g_animtree_node ) {
		RemoveRefToObject( g_animtree_node );
	}

	SL_ShutdownSystem( SCR_STRING_USER_CANONICAL );

	scr_endScriptBuffer = (int)Hunk_AllocLowInternal( 0 );
}

void Scr_FreeScripts( void ) {
	if ( SCR_LOADING_SCRIPTS ) {
		Scr_EndLoadScripts();
	}
	if ( SCR_LOADING_ANIMS ) {
		Scr_EndLoadAnimTrees();
	}

	scr_programBuffer = 0;
	scr_programLen = 0;
	scr_endScriptBuffer = 0;
	scr_checksum = 0;
	SCR_LOADING_SCRIPTS = 0;

	SL_ShutdownSystem( SCR_STRING_USER_SCRIPT );
	ShutdownOpcodeLookup();

	if ( scr_developer_script ) {
		if ( g_dev_op_buf ) {
			free( (void *)g_dev_op_buf );
			g_dev_op_buf = 0;
		}
		if ( g_dev_op_lookup ) {
			free( (void *)g_dev_op_lookup );
			g_dev_op_lookup = 0;
		}
	}
}
