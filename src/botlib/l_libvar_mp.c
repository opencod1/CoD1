/*****************************************************************************
 * name:		l_libvar_mp.c
 *
 * desc:		bot library variables
 *
 *
 *****************************************************************************/

#include "../qcommon/qcommon.h"
#include "l_memory.h"
#include "l_libvar.h"

libvar_t *libvarlist = NULL;

/*
=================
LibVarStringValue

Converts a string of digits with an optional '.' to a float.  Returns 0
if the string holds anything else.
=================
*/
float LibVarStringValue( char *string ) {
	int dotfound = 0;
	float value = 0;

	while ( *string ) {
		if ( *string < '0' || *string > '9' ) {
			if ( dotfound || *string != '.' ) {
				return 0;
			}
			dotfound = 10;
			string++;
		}
		if ( dotfound ) {
			value = value + (float) ( *string - '0' ) / (float) dotfound;
			dotfound *= 10;
		} else {
			value = value * 10.0 + (float) ( *string - '0' );
		}
		string++;
	}
	return value;
}

/*
=================
LibVarAlloc

The name string is stored in the same allocation, right after the libvar_t.
=================
*/
libvar_t *LibVarAlloc( char *var_name ) {
	libvar_t *v;

	v = (libvar_t *) GetMemory( sizeof( libvar_t ) + strlen( var_name ) + 1 );
	memset( v, 0, sizeof( libvar_t ) );
	v->name = (char *) v + sizeof( libvar_t );
	strcpy( v->name, var_name );

	v->next = libvarlist;
	libvarlist = v;

	return v;
}

/*
=================
LibVarDeAlloc
=================
*/
void LibVarDeAlloc( libvar_t *v ) {
	if ( v->string ) {
		FreeMemory( v->string );
	}
	FreeMemory( v );
}

/*
=================
LibVarDeAllocAll
=================
*/
void LibVarDeAllocAll( void ) {
	libvar_t *v;

	for ( v = libvarlist; v; v = libvarlist ) {
		libvarlist = libvarlist->next;
		LibVarDeAlloc( v );
	}
	libvarlist = NULL;
}

/*
=================
LibVarGet
=================
*/
libvar_t *LibVarGet( char *var_name ) {
	libvar_t *v;

	for ( v = libvarlist; v; v = v->next ) {
		if ( !Q_stricmp( v->name, var_name ) ) {
			return v;
		}
	}
	return NULL;
}

/*
=================
LibVarGetString
=================
*/
char *LibVarGetString( char *var_name ) {
	libvar_t *v;

	v = LibVarGet( var_name );
	if ( v ) {
		return v->string;
	}
	return "";
}

/*
=================
LibVarGetValue
=================
*/
float LibVarGetValue( char *var_name ) {
	libvar_t *v;

	v = LibVarGet( var_name );
	if ( v ) {
		return v->value;
	}
	return 0;
}

/*
=================
LibVar

Get-or-create.  The default value is only applied on creation.
=================
*/
libvar_t *LibVar( char *var_name, char *value ) {
	libvar_t *v;

	v = LibVarGet( var_name );
	if ( v ) {
		return v;
	}

	/* create new variable */
	v = LibVarAlloc( var_name );
	v->string = (char *) GetMemory( strlen( value ) + 1 );
	strcpy( v->string, value );
	v->value = LibVarStringValue( v->string );
	v->modified = qtrue;

	return v;
}

/*
=================
LibVarString
=================
*/
char *LibVarString( char *var_name, char *value ) {
	return LibVar( var_name, value )->string;
}

/*
=================
LibVarValue
=================
*/
float LibVarValue( char *var_name, char *value ) {
	return LibVar( var_name, value )->value;
}

/*
=================
LibVarSet
=================
*/
void LibVarSet( char *var_name, char *value ) {
	libvar_t *v;

	v = LibVarGet( var_name );
	if ( v ) {
		FreeMemory( v->string );
	} else {
		v = LibVarAlloc( var_name );
	}

	v->string = (char *) GetMemory( strlen( value ) + 1 );
	strcpy( v->string, value );
	v->value = LibVarStringValue( v->string );
	v->modified = qtrue;
}

/*
=================
LibVarChanged
=================
*/
qboolean LibVarChanged( char *var_name ) {
	libvar_t *v;

	v = LibVarGet( var_name );
	if ( v ) {
		return v->modified;
	}
	return qfalse;
}

/*
=================
LibVarSetNotModified
=================
*/
void LibVarSetNotModified( char *var_name ) {
	libvar_t *v;

	v = LibVarGet( var_name );
	if ( v ) {
		v->modified = qfalse;
	}
}
