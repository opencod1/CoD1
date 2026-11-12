// g_svcmds.cpp -- the game's server console commands

#include "g_local.h"

/*
===================
Svcmd_EntityList_f
===================
*/
void Svcmd_EntityList_f( void ) {
	int         e;
	gentity_t   *check;

	check = g_entities + 1;
	for ( e = 1; e < level.num_entities; e++, check++ ) {
		if ( !check->inuse ) {
			continue;
		}
		G_Printf( "%3i: ", e );
		G_Printf( "'%s'", G_GetEntityTypeName( check ) );
		if ( check->classname ) {
			G_Printf( ", '%s'", SL_ConvertToString( check->classname ) );
		}
		G_Printf( "\n" );
	}
}

/*
=================
ConsoleCommand

=================
*/
qboolean ConsoleCommand( void ) {
	char cmd[MAX_TOKEN_CHARS];

	trap_Argv( 0, cmd, sizeof( cmd ) );

	if ( Q_stricmp( cmd, "entitylist" ) == 0 ) {
		Svcmd_EntityList_f();
		return qtrue;
	}

	return qfalse;
}
