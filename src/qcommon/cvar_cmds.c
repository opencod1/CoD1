#include "qcommon.h"
#ifndef SINGLEPLAYER
#include "pb_engine.h"
#endif

#include <string.h>

float Cvar_VariableValue( const char *var_name ) {
	cvar_t  *var;

	var = Cvar_FindVar( var_name );
	if ( !var ) {
		return 0;
	}
	return var->value;
}

int Cvar_VariableIntegerValue( const char *var_name ) {
	cvar_t  *var;

	var = Cvar_FindVar( var_name );
	if ( !var ) {
		return 0;
	}
	return var->integer;
}

char *Cvar_VariableString( const char *var_name ) {
	cvar_t *var;

	var = Cvar_FindVar( var_name );
	if ( !var ) {
		return "";
	}
	return var->string;
}

void Cvar_VariableStringBuffer( const char *var_name, char *buffer, int bufsize ) {
	cvar_t *var;

	var = Cvar_FindVar( var_name );
	if ( !var ) {
		*buffer = 0;
	} else {
		Q_strncpyz( buffer, var->string, bufsize );
	}
}

void    Cvar_CommandCompletion( void ( *callback )( const char *s ) ) {
	cvar_t      *cvar;

	for ( cvar = cvar_vars ; cvar ; cvar = cvar->next ) {
		callback( cvar->name );
	}
}

void Cvar_SetCheatState( void ) {
	cvar_t  *var;

	for ( var = cvar_vars ; var ; var = var->next ) {
		if ( var->flags & CVAR_CHEAT ) {
			if ( strcmp( var->resetString, var->string ) ) {
				Cvar_Set( var->name, var->resetString );
			}
		}
	}
}

qboolean Cvar_Command( void ) {
	cvar_t          *v;

	v = Cvar_FindVar( Cmd_Argv( 0 ) );
	if ( !v ) {
		return qfalse;
	}

	if ( Cmd_Argc() == 1 ) {
		Com_Printf( "\"%s\" is:\"%s" S_COLOR_WHITE "\" default:\"%s" S_COLOR_WHITE "\"\n",
					v->name, v->string, v->resetString );
		if ( v->latchedString ) {
			Com_Printf( "latched: \"%s\"\n", v->latchedString );
		}
		return qtrue;
	}

	Cvar_Set2( v->name, Cmd_Argv( 1 ), qfalse );
	return qtrue;
}

void Cvar_Toggle_f( void ) {
	const char *string;
	int i, v;

	if ( Cmd_Argc() < 2 ) {
		Com_Printf( "usage: toggle <variable> <optional value sequence>\n" );
		return;
	}

	if ( Cmd_Argc() == 2 ) {
		v = (int)Cvar_VariableValue( Cmd_Argv( 1 ) );
		v = !v;
		Cvar_Set2( Cmd_Argv( 1 ), va( "%i", v ), qfalse );
		return;
	}

	string = Cvar_VariableString( Cmd_Argv( 1 ) );

	for ( i = 2; i < Cmd_Argc() - 1; i++ ) {
		if ( !strcmp( string, Cmd_Argv( i ) ) ) {
			Cvar_Set2( Cmd_Argv( 1 ), Cmd_Argv( i + 1 ), qfalse );
			return;
		}
	}

	Cvar_Set2( Cmd_Argv( 1 ), Cmd_Argv( 2 ), qfalse );
}

#ifdef SINGLEPLAYER
#define CVAR_SET_F_BUFFER   30000
#else
#define CVAR_SET_F_BUFFER   4096
#endif

void Cvar_Set_f( void ) {
	int i, c, l, len;
	char combined[CVAR_SET_F_BUFFER];

	c = Cmd_Argc();
	if ( c < 3 ) {
		Com_Printf( "usage: set <variable> <value>\n" );
		return;
	}

	combined[0] = 0;
	l = 0;
	for ( i = 2 ; i < c ; i++ ) {
		len = strlen( Cmd_Argv( i ) + 1 );
		if ( l + len >= CVAR_SET_F_BUFFER - 2 ) {
			break;
		}
		strcat( combined, Cmd_Argv( i ) );
		if ( i != c - 1 ) {
			strcat( combined, " " );
		}
		l += len;
	}
	Cvar_Set2( Cmd_Argv( 1 ), combined, qfalse );
}

#ifndef SINGLEPLAYER
void Cvar_SetU_f( void ) {
	cvar_t  *v;

	if ( Cmd_Argc() != 3 ) {
		Com_Printf( "usage: setu <variable> <value>\n" );
		return;
	}
	Cvar_Set_f();
	v = Cvar_FindVar( Cmd_Argv( 1 ) );
	if ( !v ) {
		return;
	}
	v->flags |= CVAR_USERINFO;
}
#endif

void Cvar_SetS_f( void ) {
	cvar_t  *v;

	if ( Cmd_Argc() != 3 ) {
		Com_Printf( "usage: sets <variable> <value>\n" );
		return;
	}
	Cvar_Set_f();
	v = Cvar_FindVar( Cmd_Argv( 1 ) );
	if ( !v ) {
		return;
	}
	v->flags |= CVAR_SERVERINFO;
}

void Cvar_SetA_f( void ) {
	cvar_t  *v;

	if ( Cmd_Argc() != 3 ) {
		Com_Printf( "usage: seta <variable> <value>\n" );
		return;
	}
	Cvar_Set_f();
	v = Cvar_FindVar( Cmd_Argv( 1 ) );
	if ( !v ) {
		return;
	}
	v->flags |= CVAR_ARCHIVE;
}

void Cvar_SetFromCvar_f( void ) {
	if ( Cmd_Argc() != 3 ) {
		Com_Printf( "usage: setfromcvar <variable> <variablein>\n" );
		return;
	}

	Cvar_Set2( Cmd_Argv( 1 ), Cvar_VariableString( Cmd_Argv( 2 ) ), qfalse );
}

void Cvar_Reset_f( void ) {
	if ( Cmd_Argc() != 2 ) {
		Com_Printf( "usage: reset <variable>\n" );
		return;
	}
	Cvar_Reset( Cmd_Argv( 1 ) );
}

void Cvar_WriteVariables( fileHandle_t f ) {
	cvar_t  *var;
	char buffer[1024];

	for ( var = cvar_vars ; var ; var = var->next ) {
		if ( var->name && Q_stricmp( var->name, "cl_cdkey" ) == 0 ) {
			continue;
		}
		if ( var->flags & CVAR_ARCHIVE ) {
			if ( var->latchedString ) {
				Com_sprintf( buffer, sizeof( buffer ), "seta %s \"%s\"\n", var->name, var->latchedString );
			} else {
				Com_sprintf( buffer, sizeof( buffer ), "seta %s \"%s\"\n", var->name, var->string );
			}
			FS_Printf( f, "%s", buffer );
		}
	}
}

void Cvar_WriteDefaults( fileHandle_t f ) {
	cvar_t  *var;
	char buffer[1024];

	for ( var = cvar_vars ; var ; var = var->next ) {
		if ( var->name && Q_stricmp( var->name, "cl_cdkey" ) == 0 ) {
			continue;
		}
		if ( var->flags & ( CVAR_ROM | CVAR_USER_CREATED | CVAR_CHEAT | CVAR_UNSAFE ) ) {
			continue;
		}
		Com_sprintf( buffer, sizeof( buffer ), "set %s \"%s\"\n", var->name, var->resetString );
		FS_Printf( f, "%s", buffer );
	}
}

void Cvar_List_f( void ) {
	cvar_t  *var;
	int i;
	char    *match;

	if ( Cmd_Argc() > 1 ) {
		match = Cmd_Argv( 1 );
	} else {
		match = NULL;
	}

	i = 0;
	for ( var = cvar_vars ; var ; var = var->next, i++ ) {
		if ( match && !Com_Filter( match, var->name, qfalse ) ) {
			continue;
		}

#ifdef SINGLEPLAYER
		if ( var->flags & CVAR_SERVERINFO )
#else
		if ( var->flags & ( CVAR_SERVERINFO | CVAR_SERVERINFO_NOUPDATE ) )
#endif
		{
			Com_Printf( "S" );
		} else {
			Com_Printf( " " );
		}
#ifdef SINGLEPLAYER
		Com_Printf( " " );
#else
		if ( var->flags & CVAR_USERINFO ) {
			Com_Printf( "U" );
		} else {
			Com_Printf( " " );
		}
#endif
		if ( var->flags & CVAR_ROM ) {
			Com_Printf( "R" );
		} else {
			Com_Printf( " " );
		}
		if ( var->flags & CVAR_INIT ) {
			Com_Printf( "I" );
		} else {
			Com_Printf( " " );
		}
		if ( var->flags & CVAR_ARCHIVE ) {
			Com_Printf( "A" );
		} else {
			Com_Printf( " " );
		}
		if ( var->flags & CVAR_LATCH ) {
			Com_Printf( "L" );
		} else {
			Com_Printf( " " );
		}
		if ( var->flags & CVAR_CHEAT ) {
			Com_Printf( "C" );
		} else {
			Com_Printf( " " );
		}

		Com_Printf( " %s \"%s\"\n", var->name, var->string );
	}

	Com_Printf( "\n%i total cvars\n", i );
	Com_Printf( "%i cvar indexes\n", cvar_numIndexes );
}

void Cvar_Dump_f( void ) {
	Com_CvarDump( 0 );
}

void Com_CvarDump( int channel ) {
	cvar_t  *var;
	const char *match;
	int count;
	char buffer[8192];

	if ( Cmd_Argc() > 1 ) {
		match = Cmd_Argv( 1 );
	} else {
		match = NULL;
	}

	if ( !channel && !( com_logfile && com_logfile->integer ) ) {
		return;
	}

	count = 0;
	Com_PrintMessage( channel,
					  "=============================== CVAR DUMP ========================================\n" );

	for ( var = cvar_vars ; var ; var = var->next, count++ ) {
		if ( match && !Com_Filter( match, var->name, qfalse ) ) {
			continue;
		}
		if ( var->latchedString ) {
			Com_sprintf( buffer, 8192, "      %s \"%s\" -- latched \"%s\"\n",
						 var->name, var->string, var->latchedString );
		} else {
			Com_sprintf( buffer, 8192, "      %s \"%s\"\n", var->name, var->string );
		}
		Com_PrintMessage( channel, buffer );
	}

	Com_sprintf( buffer, 8192, "\n%i total cvars\n%i cvar indexes\n", count, cvar_numIndexes );
	Com_PrintMessage( channel, buffer );
	Com_PrintMessage( channel,
					  "=============================== END CVAR DUMP =====================================\n" );
}

#ifndef SINGLEPLAYER
/*
============
PBcvar_set

PunkBuster sets a cvar; a latched one waits for the latch like a console set
============
*/
void PBcvar_set( char *var_name, char *value ) {
	cvar_t  *var;

	var = Cvar_FindVar( var_name );
	if ( !var ) {
		return;
	}
	if ( var->flags & CVAR_LATCH ) {
		Cvar_Set2( var_name, value, qfalse );
	} else {
		Cvar_Set2( var_name, value, qtrue );
	}
}

/*
============
PbCvarWalk

The next cvar of the list, from the first again once it ran out
============
*/
int PbCvarWalk( char **name, char **string, int *flags, char **resetString ) {
	static cvar_t   *var = NULL;

	if ( !var ) {
		var = cvar_vars;
	} else {
		var = var->next;
	}
	if ( !var ) {
		return 0;
	}
	*name = var->name;
	*string = var->string;
	*flags = var->flags;
	*resetString = var->resetString;
	return 1;
}

/*
============
PbCvarValidate

The name of the first cvar whose value and integer do not match its string,
or an empty string
============
*/
char *PbCvarValidate( char *buf ) {
	cvar_t  *var;
	float value;
	int integer;

	var = cvar_vars;
	*buf = 0;
	for ( ; var ; var = var->next ) {
		value = atof( var->string );
		integer = atoi( var->string );
		if ( value != var->value || integer != var->integer ) {
			strcpy( buf, var->name );
			return buf;
		}
	}
	return buf;
}
#endif
void Cvar_Restart_f( void ) {
	cvar_t  *var;
	cvar_t  **prev;

	prev = &cvar_vars;
	while ( 1 ) {
		var = *prev;
		if ( !var ) {
			break;
		}

		if ( var->flags & ( CVAR_ROM | CVAR_INIT | CVAR_NORESTART ) ) {
			prev = &var->next;
			continue;
		}

		if ( var->flags & CVAR_USER_CREATED ) {
			*prev = var->next;
			if ( var->name ) {
				Z_FreeInternal( var->name );
			}
			if ( var->string ) {
				Z_FreeInternal( var->string );
			}
			if ( var->latchedString ) {
				Z_FreeInternal( var->latchedString );
			}
			if ( var->resetString ) {
				Z_FreeInternal( var->resetString );
			}
			memset( var, 0, sizeof( var ) );
			continue;
		}

		Cvar_Set( var->name, var->resetString );

		prev = &var->next;
	}
}

#ifndef SINGLEPLAYER
void SV_SetConfig( int start, int max, int bit ) {
	cvar_t  *var;

	for ( var = cvar_vars ; var ; var = var->next ) {
		if ( var->flags & bit ) {
			SV_SetConfigValueForKey( start, var->name, var->string, max );
		}
	}
}
#endif

char    *Cvar_InfoString( int bit ) {
	static char info[MAX_INFO_STRING];
	cvar_t  *var;

	info[0] = 0;

	for ( var = cvar_vars ; var ; var = var->next ) {
		if ( var->flags & bit ) {
			Info_SetValueForKey( info, var->name, var->string );
		}
	}
	return info;
}

char    *Cvar_InfoString_Big( int bit ) {
	static char info[BIG_INFO_STRING];
	cvar_t  *var;

	info[0] = 0;

	for ( var = cvar_vars ; var ; var = var->next ) {
		if ( var->flags & bit ) {
			Info_SetValueForKey_Big( info, var->name, var->string );
		}
	}
	return info;
}

void Cvar_InfoStringBuffer( int bit, char *buff, int buffsize ) {
	Q_strncpyz( buff, Cvar_InfoString( bit ), buffsize );
}

void Cvar_AddCommands( void ) {
	Cmd_AddCommand( "toggle", Cvar_Toggle_f );
	Cmd_AddCommand( "set", Cvar_Set_f );
	Cmd_AddCommand( "sets", Cvar_SetS_f );
#ifndef SINGLEPLAYER
	Cmd_AddCommand( "setu", Cvar_SetU_f );
#endif
	Cmd_AddCommand( "seta", Cvar_SetA_f );
	Cmd_AddCommand( "setfromcvar", Cvar_SetFromCvar_f );
	Cmd_AddCommand( "reset", Cvar_Reset_f );
	Cmd_AddCommand( "cvarlist", Cvar_List_f );
	Cmd_AddCommand( "cvardump", Cvar_Dump_f );
	Cmd_AddCommand( "cvar_restart", Cvar_Restart_f );
}
