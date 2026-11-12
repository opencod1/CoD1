/*****************************************************************************
 * name:		l_libvar.h
 *
 * desc:		botlib vars
 *
 *
 *****************************************************************************/

#ifndef __L_LIBVAR_H__
#define __L_LIBVAR_H__

typedef struct libvar_s {
	char *name;
	char *string;
	int flags;
	qboolean modified;          /* set each time the cvar is changed */
	float value;
	struct libvar_s *next;
} libvar_t;

extern libvar_t *libvarlist;

float LibVarStringValue( char *string );
libvar_t *LibVarAlloc( char *var_name );
void LibVarDeAlloc( libvar_t *v );
void LibVarDeAllocAll( void );
libvar_t *LibVarGet( char *var_name );
char *LibVarGetString( char *var_name );
float LibVarGetValue( char *var_name );
libvar_t *LibVar( char *var_name, char *value );
char *LibVarString( char *var_name, char *value );
float LibVarValue( char *var_name, char *value );
void LibVarSet( char *var_name, char *value );
qboolean LibVarChanged( char *var_name );
void LibVarSetNotModified( char *var_name );

#endif /* __L_LIBVAR_H__ */
