#include "../qcommon/qcommon.h"

#include <string.h>
#include <stdlib.h>
#include <ctype.h>

cvar_t      *cvar_vars;
#ifndef SINGLEPLAYER
cvar_t      *cvar_consoleLockout;
#endif
cvar_t      *cvar_cheats;
int cvar_modifiedFlags;

cvar_t cvar_indexes[MAX_CVARS];
int cvar_numIndexes;

#define FILE_HASH_SIZE          256
static cvar_t  *cvar_hashTable[FILE_HASH_SIZE];

static long generateHashValue( const char *fname ) {
	int i;
	long hash;
	int letter;

	if ( !fname ) {
		Com_Error( ERR_DROP, "\x15" "null name in generateHashValue" );
	}
	hash = 0;
	i = 0;
	while ( fname[i] != '\0' ) {
		letter = tolower( fname[i] );
		hash += (long)( letter ) * ( i + 119 );
		i++;
	}
	hash &= ( FILE_HASH_SIZE - 1 );
	return hash;
}

static qboolean Cvar_ValidateString( const char *s ) {
	if ( !s ) {
		return qfalse;
	}
	if ( strchr( s, '\\' ) ) {
		return qfalse;
	}
	if ( strchr( s, '\"' ) ) {
		return qfalse;
	}
	if ( strchr( s, ';' ) ) {
		return qfalse;
	}
	return qtrue;
}

cvar_t *Cvar_FindVar( const char *var_name ) {
	cvar_t  *var;
	long hash;

	hash = generateHashValue( var_name );

	for ( var = cvar_hashTable[hash] ; var ; var = var->hashNext ) {
		if ( !Q_stricmp( var_name, var->name ) ) {
			return var;
		}
	}

	return NULL;
}

void Cvar_Shutdown( void ) {
	int i;
	cvar_t  *var;

	for ( i = 0 ; i < sizeof( cvar_hashTable ) / sizeof( cvar_hashTable[0] ) ; i++ ) {
		for ( var = cvar_hashTable[i] ; var ; var = var->hashNext ) {
			if ( var->latchedString ) {
				free( var->latchedString );
				var->latchedString = NULL;
			}
			if ( var->string ) {
				free( var->string );
				var->string = NULL;
			}
			if ( var->resetString ) {
				free( var->resetString );
				var->resetString = NULL;
			}
			free( var->name );
			var->name = NULL;
		}
#ifndef SINGLEPLAYER
		cvar_hashTable[i] = NULL;
#endif
	}

#ifndef SINGLEPLAYER
	cvar_numIndexes = 0;
	cvar_vars = NULL;
	cvar_cheats = NULL;
	cvar_consoleLockout = NULL;
	cvar_modifiedFlags = 0;
#endif
}

cvar_t *Cvar_Get( const char *var_name, const char *var_value, int flags ) {
	cvar_t  *var;
	long hash;
	cvar_t  **prev;
	char *str;

	if ( !var_name || !var_value ) {
		Com_Error( ERR_FATAL, "\x15" "Cvar_Get: NULL parameter" );
	}

	if ( !Cvar_ValidateString( var_name ) ) {
		Com_Error( ERR_FATAL, va( "invalid cvar name string: %s", var_name ) );
	}

	var = Cvar_FindVar( var_name );
	if ( var ) {
		if ( ( var->flags & ( CVAR_USER_CREATED | CVAR_UNSAFE ) )
			 && !( flags & ( CVAR_USER_CREATED | CVAR_UNSAFE ) )
			 && ( var_value[0] || ( flags & CVAR_CHEAT ) ) ) {
			var->flags &= ~( CVAR_USER_CREATED | CVAR_UNSAFE );
			Z_FreeInternal( var->resetString );
			var->resetString = CopyStringInternal( var_value );
			cvar_modifiedFlags |= flags;
		}

		var->flags |= flags;

		if ( !var->resetString[0] ) {
			Z_FreeInternal( var->resetString );
			var->resetString = CopyStringInternal( var_value );
		} else if ( var_value[0] && strcmp( var->resetString, var_value ) ) {
			Com_DPrintf( "Warning: cvar \"%s\" given initial values: \"%s\" and \"%s\"\n",
						 var_name, var->resetString, var_value );
		}

		if ( var->latchedString ) {
			char *s;

			s = var->latchedString;
			var->latchedString = NULL;
			Cvar_Set2( var_name, s, qtrue );
			Z_FreeInternal( s );
		}

#ifndef SINGLEPLAYER
		if ( ( var->flags & CVAR_CHEAT ) && cvar_cheats && !cvar_cheats->integer ) {
			Cvar_Set2( var_name, var_value, qtrue );
		}
#endif

		return var;
	}

	if ( cvar_numIndexes >= MAX_CVARS ) {
		Com_Error( ERR_FATAL, "MAX_CVARS" );
	}
	var = &cvar_indexes[cvar_numIndexes];
	cvar_numIndexes++;

	str = Z_MallocInternal( strlen( var_name ) + 1 );
	strcpy( str, var_name );
	var->name = str;
	str = Z_MallocInternal( strlen( var_value ) + 1 );
	strcpy( str, var_value );
	var->string = str;
	var->modified = qtrue;
	var->modificationCount = 1;
	var->value = atof( var->string );
	var->integer = atoi( var->string );
	str = Z_MallocInternal( strlen( var_value ) + 1 );
	strcpy( str, var_value );
	var->resetString = str;

	/* link the variable in, sorted by name */
	prev = &cvar_vars;
	while ( *prev ) {
		if ( _stricmp( var->name, ( *prev )->name ) < 0 ) {
			break;
		}
		prev = &( *prev )->next;
	}
	var->next = *prev;
	*prev = var;

	var->flags = flags;

	hash = generateHashValue( var_name );
	var->hashNext = cvar_hashTable[hash];
	cvar_hashTable[hash] = var;

	return var;
}

cvar_t *Cvar_Set2( const char *var_name, const char *value, qboolean force ) {
	cvar_t  *var;

	Com_PrintMessage( 4, va( "      cvar set %s %s\n", var_name, value ) );

	if ( !Cvar_ValidateString( var_name ) ) {
		Com_Error( ERR_FATAL, va( "invalid cvar name string: %s", var_name ) );
	}

	var = Cvar_FindVar( var_name );
	if ( !var ) {
		if ( !value ) {
			return NULL;
		}
		if ( !force ) {
			return Cvar_Get( var_name, value, CVAR_USER_CREATED );
		} else {
			return Cvar_Get( var_name, value, 0 );
		}
	}

	if ( !value ) {
		value = var->resetString;
	}

	if ( !strcmp( value, var->string ) ) {
		if ( ( var->flags & CVAR_LATCH ) && var->latchedString ) {
			Z_FreeInternal( var->latchedString );
			var->latchedString = NULL;
		}
		return var;
	}

	cvar_modifiedFlags |= var->flags;

	if ( !force ) {
		if ( var->flags & CVAR_ROM ) {
			Com_Printf( "%s is read only.\n", var_name );
			return var;
		}

		if ( var->flags & CVAR_INIT ) {
			Com_Printf( "%s is write protected.\n", var_name );
			return var;
		}

		if ( ( var->flags & CVAR_CHEAT ) && !cvar_cheats->integer ) {
			Com_Printf( "%s is cheat protected.\n", var_name );
			return var;
		}

#ifndef SINGLEPLAYER
		if ( cvar_consoleLockout->integer && com_sv_running->integer ) {
			Com_Printf( "Console is locked out, cannot change cvars.\n" );
			return var;
		}
#endif

		if ( var->flags & CVAR_LATCH ) {
			if ( var->latchedString ) {
				if ( !strcmp( value, var->latchedString ) ) {
					return var;
				}
				Z_FreeInternal( var->latchedString );
			} else {
				if ( !strcmp( value, var->string ) ) {
					return var;
				}
			}

			Com_Printf( "%s will be changed upon restarting.\n", var_name );
			var->latchedString = CopyStringInternal( value );
			var->modified = qtrue;
			return var;
		}
	} else {
		if ( var->latchedString ) {
			Z_FreeInternal( var->latchedString );
			var->latchedString = NULL;
		}
	}

	if ( !strcmp( value, var->string ) ) {
		return var;
	}

	var->modified = qtrue;
	var->modificationCount++;

	Z_FreeInternal( var->string );

	var->string = CopyStringInternal( value );
	var->value = atof( var->string );
	var->integer = atoi( var->string );

	return var;
}

void Cvar_Set( const char *var_name, const char *value ) {
	Cvar_Set2( var_name, value, qtrue );
}

void Cvar_VMSet( vmCvar_t *vmCvar, const char *value ) {
	Cvar_Set( cvar_indexes[vmCvar->handle].name, value );
	Cvar_Update( vmCvar );
}

void Cvar_SetLatched( const char *var_name, const char *value ) {
	Cvar_Set2( var_name, value, qfalse );
}

void Cvar_SetValue( const char *var_name, float value ) {
	char val[32];

	if ( value == (int)value ) {
		Com_sprintf( val, sizeof( val ), "%i", (int)value );
	} else {
		Com_sprintf( val, sizeof( val ), "%f", value );
	}
	Cvar_Set( var_name, val );
}

void Cvar_Reset( const char *var_name ) {
	Cvar_Set2( var_name, NULL, qfalse );
}

void    Cvar_Register( vmCvar_t *vmCvar, const char *varName, const char *defaultValue, int flags ) {
	cvar_t  *cv;

	cv = Cvar_Get( varName, defaultValue, flags );
	if ( !vmCvar ) {
		return;
	}
	vmCvar->handle = cv - cvar_indexes;
	vmCvar->modificationCount = -1;
	Cvar_Update( vmCvar );
}

void    Cvar_Update( vmCvar_t *vmCvar ) {
	cvar_t  *cv = NULL;

	if ( (unsigned)vmCvar->handle >= cvar_numIndexes ) {
		Com_Error( ERR_DROP, "\x15" "Cvar_Update: handle out of range" );
	}

	cv = cvar_indexes + vmCvar->handle;

	if ( cv->modificationCount == vmCvar->modificationCount ) {
		return;
	}
	if ( !cv->string ) {
		return;
	}
	vmCvar->modificationCount = cv->modificationCount;
	if ( strlen( cv->string ) + 1 > MAX_CVAR_VALUE_STRING ) {
		Com_Error( ERR_DROP, "\x15" "Cvar_Update: src %s length %d exceeds MAX_CVAR_VALUE_STRING",
				   cv->string,
				   strlen( cv->string ),
				   sizeof( vmCvar->string ) );
	}
	Q_strncpyz( vmCvar->string, cv->string, MAX_CVAR_VALUE_STRING );

	vmCvar->value = cv->value;
	vmCvar->integer = cv->integer;
}

void Cvar_Init( void ) {
	cvar_cheats = Cvar_Get( "sv_cheats", "0", CVAR_SYSTEMINFO | CVAR_ROM );
#ifndef SINGLEPLAYER
	cvar_consoleLockout = Cvar_Get( "sv_console_lockout", "0", CVAR_SYSTEMINFO | CVAR_ROM );
#endif
	Cvar_AddCommands();
}
#ifndef SINGLEPLAYER
void Cvar_ResetScriptInfo( void ) {
	cvar_t  *var;

	for ( var = cvar_vars ; var ; var = var->next ) {
		var->flags &= ~CVAR_SERVERINFO_NOUPDATE;
	}
}
#endif
