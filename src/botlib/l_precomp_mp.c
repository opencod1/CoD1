/*****************************************************************************
 * name:		l_precomp_mp.c
 *
 * desc:		pre compiler
 *
 *
 *****************************************************************************/

#include "../qcommon/qcommon.h"
#include "l_script.h"
#include "l_memory.h"

int numtokens;
define_t *globaldefines;
char pc_baseFolder[64];   /* base folder for script files */

/* define->flags */
#define DEFINE_FIXED    1

/* define->builtin */
#define BUILTIN_LINE    1
#define BUILTIN_FILE    2
#define BUILTIN_DATE    3
#define BUILTIN_TIME    4

/* indent types */
#define INDENT_IF       1
#define INDENT_ELSE     2
#define INDENT_ELIF     4
#define INDENT_IFDEF    8
#define INDENT_IFNDEF   16

/* size of the define hash table */
#define DEFINEHASHSIZE  1024


extern void QDECL Log_Write( char *fmt, ... );

int PC_CheckTokenString( source_t *source, const char *string );

void SourceError( source_t *source, char *str, ... ) {
	char text[1024];
	va_list ap;

	va_start( ap, str );
	vsprintf( text, str, ap );
	Com_Printf(
		"^1Error: file %s, line %d: %s\n",
		source->scriptstack->filename,
		source->scriptstack->line,
		text );
}

void SourceWarning( source_t *source, char *str, ... ) {
	char text[1024];
	va_list ap;

	va_start( ap, str );
	vsprintf( text, str, ap );
	Com_Printf( "file %s, line %d: %s\n", source->scriptstack->filename, source->scriptstack->line, text );
}

indent_t *PC_PushIndent( source_t *source, int type, int skip ) {
	indent_t *indent;

	indent = (indent_t *)GetMemory( sizeof( indent_t ) );
	indent->type = type;
	indent->script = source->scriptstack;
	indent->skip = (skip != 0);
	source->skip += indent->skip;
	indent->next = source->indentstack;
	source->indentstack = indent;
	return indent;
}

void PC_PopIndent( source_t *source, int *type, int *skip ) {
	indent_t *indent;

	*type = 0;
	*skip = 0;
	indent = source->indentstack;
	if ( !indent )
		return;
	/* must be an indent from the current script */
	if ( indent->script != source->scriptstack )
		return;
	*type = indent->type;
	*skip = indent->skip;
	source->indentstack = source->indentstack->next;
	source->skip -= indent->skip;
	FreeMemory( indent );
}

void PC_PushScript( script_t *script, source_t *source ) {
	script_t *s;

	for ( s = source->scriptstack; s; s = s->next ) {
		if ( !Q_stricmp( s->filename, script->filename ) ) {
			SourceError( source, "%s recursively included", script->filename );
			return;
		}
	}
	/* push the script on the script stack */
	script->next = source->scriptstack;
	source->scriptstack = script;
}

//============================================================================
//
// Parameter:			-
// Returns:				-
// Changes Globals:		-
//============================================================================
void PC_InitTokenHeap( void ) {
}

token_t *PC_CopyToken( const token_t *token ) {
	token_t *t;

	t = (token_t *)GetMemory( sizeof( token_t ) );
	if ( !t ) {
		Com_Error( ERR_FATAL, "EXE_ERR_OUT_OF_MEMORY" );
		return NULL;
	}
	memcpy( t, token, sizeof( token_t ) );
	t->next = NULL;
	numtokens++;
	return t;
}

void PC_FreeToken( token_t *token ) {
	FreeMemory( token );
	numtokens--;
}

int PC_ReadSourceToken( source_t *source, token_t *token ) {
	token_t *t;
	script_t *script;
	int type, skip;

	/* if there's no token already available */
	while ( !source->tokens ) {
		if ( PS_ReadToken( source->scriptstack, token ) )
			return 1;
		/* if at the end of the script, remove all indents of the script */
		if ( EndOfScript( source->scriptstack ) ) {
			while ( source->indentstack &&
			        source->indentstack->script == source->scriptstack ) {
				SourceWarning( source, "missing #endif" );
				PC_PopIndent( source, &type, &skip );
			}
		}
		/* if this was the initial script, there are no more tokens */
		if ( !source->scriptstack->next )
			return 0;
		/* remove the script and return to the previous one */
		script = source->scriptstack;
		source->scriptstack = source->scriptstack->next;
		FreeScript( script );
	}
	/* copy the already available token */
	memcpy( token, source->tokens, sizeof( token_t ) );
	/* free the read token */
	t = source->tokens;
	source->tokens = source->tokens->next;
	PC_FreeToken( t );
	return 1;
}

int PC_UnreadSourceToken( source_t *source, const token_t *token ) {
	token_t *t;

	t = PC_CopyToken( token );
	t->next = source->tokens;
	source->tokens = t;
	return 1;
}

int PC_ReadDefineParms( source_t *source, define_t *define, token_t **parms, int maxparms ) {
	token_t token;
	token_t *t, *last;
	int i, done, lastcomma, numparms, indent;

	if ( !PC_ReadSourceToken( source, &token ) ) {
		SourceError( source, "define %s missing parms", define->name );
		return 0;
	}
	if ( define->numparms > maxparms ) {
		SourceError( source, "define with more than %d parameters", maxparms );
		return 0;
	}
	for ( i = 0; i < define->numparms; i++ )
		parms[i] = NULL;
	/* if no leading "(" */
	if ( strcmp( token.string, "(" ) ) {
		PC_UnreadSourceToken( source, &token );
		SourceError( source, "define %s missing parms", define->name );
		return 0;
	}
	/* read the define parameters */
	for ( done = 0, numparms = 0, indent = 0; !done; ) {
		if ( numparms >= maxparms ) {
			SourceError( source, "define %s with too many parms", define->name );
			return 0;
		}
		if ( numparms >= define->numparms ) {
			SourceWarning( source, "define %s has too many parms", define->name );
			return 0;
		}
		parms[numparms] = NULL;
		lastcomma = 1;
		last = NULL;
		while ( !done ) {
			if ( !PC_ReadSourceToken( source, &token ) ) {
				SourceError( source, "define %s incomplete", define->name );
				return 0;
			}
			if ( !strcmp( token.string, "," ) ) {
				if ( indent <= 0 ) {
					if ( lastcomma )
						SourceWarning( source, "too many comma's" );
					lastcomma = 1;
					break;
				}
			}
			lastcomma = 0;
			if ( !strcmp( token.string, "(" ) ) {
				indent++;
				continue;
			} else if ( !strcmp( token.string, ")" ) ) {
				if ( --indent <= 0 ) {
					if ( !parms[define->numparms - 1] )
						SourceWarning( source, "too few define parms" );
					done = 1;
					break;
				}
			}
			if ( numparms < define->numparms ) {
				t = PC_CopyToken( &token );
				t->next = NULL;
				if ( last )
					last->next = t;
				else
					parms[numparms] = t;
				last = t;
			}
		}
		numparms++;
	}
	return 1;
}

int PC_StringizeTokens( token_t *tokens, token_t *token ) {
	token_t *t;

	token->type = TT_STRING;
	token->whitespace_p = NULL;
	token->endwhitespace_p = NULL;
	token->string[0] = '\0';
	strcat( token->string, "\"" );
	for ( t = tokens; t; t = t->next )
		strncat( token->string, t->string, MAX_TOKEN - strlen( token->string ) );
	strncat( token->string, "\"", MAX_TOKEN - strlen( token->string ) );
	return 1;
}

int PC_MergeTokens( token_t *t1, token_t *t2 ) {
	/* merging of a name with a name or number */
	if ( t1->type == TT_NAME && ( t2->type == TT_NAME || t2->type == TT_NUMBER ) ) {
		strcat( t1->string, t2->string );
		return 1;
	}
	/* merging of two strings */
	if ( t1->type == TT_STRING && t2->type == TT_STRING ) {
		/* remove trailing double quote, then concat without leading double quote */
		t1->string[strlen( t1->string ) - 1] = '\0';
		strcat( t1->string, &t2->string[1] );
		return 1;
	}
	return 0;
}

void PC_PrintDefineHashTable( define_t **definehash ) {
	int i;
	define_t *d;

	for ( i = 0; i < DEFINEHASHSIZE; i++ ) {
		Log_Write( "%4d:", i );
		for ( d = definehash[i]; d; d = d->hashnext )
			Log_Write( " %s", d->name );
		Log_Write( "\n" );
	}
}

int PC_NameHash( char *name ) {
	int hash, i;

	hash = 0;
	for ( i = 0; name[i] != '\0'; i++ )
		hash += name[i] * ( 119 + i );
	hash = ( hash ^ ( hash >> 10 ) ^ ( hash >> 20 ) ) & ( DEFINEHASHSIZE - 1 );
	return hash;
}

int PC_AddDefineToHash( define_t **definehash, define_t *define ) {
	int hash;

	hash = PC_NameHash( define->name );
	define->hashnext = definehash[hash];
	definehash[hash] = define;
	return hash;
}

define_t *PC_FindHashedDefine( define_t **definehash, char *name ) {
	define_t *d;

	for ( d = definehash[PC_NameHash( name )]; d; d = d->hashnext ) {
		if ( !strcmp( d->name, name ) )
			return d;
	}
	return NULL;
}

define_t *PC_FindDefine( define_t *defines, const char *name ) {
	define_t *d;

	for ( d = defines; d; d = d->next ) {
		if ( !strcmp( d->name, name ) )
			return d;
	}
	return NULL;
}

int PC_FindDefineParm( define_t *define, const char *name ) {
	token_t *p;
	int i;

	i = 0;
	for ( p = define->parms; p; p = p->next ) {
		if ( !strcmp( p->string, name ) )
			return i;
		i++;
	}
	return -1;
}

void PC_FreeDefine( define_t *define ) {
	token_t *t, *next;

	/* free the define parameters */
	for ( t = define->parms; t; t = next ) {
		next = t->next;
		PC_FreeToken( t );
	}
	/* free the define tokens */
	for ( t = define->tokens; t; t = next ) {
		next = t->next;
		PC_FreeToken( t );
	}
	/* free the define itself */
	FreeMemory( define );
}

void PC_AddBuiltinDefines( source_t *source ) {
	int i;
	define_t *define;
	struct builtin {
		char *string;
		int builtin;
	} builtin[] = {
		{ "__LINE__", BUILTIN_LINE },
		{ "__FILE__", BUILTIN_FILE },
		{ "__DATE__", BUILTIN_DATE },
		{ "__TIME__", BUILTIN_TIME },
		{ NULL, 0 }
	};

	for ( i = 0; builtin[i].string; i++ ) {
		define = (define_t *)GetMemory( sizeof( define_t ) + strlen( builtin[i].string ) + 1 );
		memset( define, 0, sizeof( define_t ) );
		define->name = (char *)define + sizeof( define_t );
		strcpy( define->name, builtin[i].string );
		define->flags |= DEFINE_FIXED;
		define->builtin = builtin[i].builtin;
		/* add the define to the source */
		PC_AddDefineToHash( source->definehash, define );
	}
}

extern long   time( long *timer );
extern char *ctime( const long *timer );

int PC_ExpandBuiltinDefine( source_t *source, token_t *deftoken, define_t *define,
                                   token_t **firsttoken, token_t **lasttoken ) {
	token_t *token;
	char    *curtime;
	long     t;

	token = PC_CopyToken( deftoken );
	switch ( define->builtin ) {
		case BUILTIN_LINE:
			sprintf( token->string, "%d", deftoken->line );
			token->intvalue   = deftoken->line;
			token->floatvalue = (double)deftoken->line;
			token->type       = TT_NUMBER;
			token->subtype    = TT_DECIMAL | TT_INTEGER;
			*firsttoken = token;
			*lasttoken  = token;
			return 1;

		case BUILTIN_FILE:
			strcpy( token->string, source->scriptstack->filename );
			token->type    = TT_NAME;
			token->subtype = strlen( token->string );
			*firsttoken = token;
			*lasttoken  = token;
			return 1;

		case BUILTIN_DATE:
			t = time( 0 );
			curtime = ctime( &t );
			strcpy( token->string, "\"" );
			strncat( token->string, curtime + 4, 7 );
			strncat( token->string + 7, curtime + 20, 4 );
			strcat( token->string, "\"" );
			free( curtime );
			token->type    = TT_NAME;
			token->subtype = strlen( token->string );
			*firsttoken = token;
			*lasttoken  = token;
			return 1;

		case BUILTIN_TIME:
			t = time( 0 );
			curtime = ctime( &t );
			strcpy( token->string, "\"" );
			strncat( token->string, curtime + 11, 8 );
			strcat( token->string, "\"" );
			free( curtime );
			token->type    = TT_NAME;
			token->subtype = strlen( token->string );
			*firsttoken = token;
			*lasttoken  = token;
			return 1;

		default:
			*firsttoken = 0;
			*lasttoken  = 0;
			return 1;
	}
}

int PC_ExpandDefine( source_t *source, token_t *deftoken, define_t *define,
                            token_t **firsttoken, token_t **lasttoken ) {
	token_t *parms[MAX_DEFINEPARMS], *dt, *pt, *t;
	token_t *t1, *t2, *first, *last, *nextpt, token;
	int parmnum, i;

	/* if it is a builtin define */
	if ( define->builtin )
		return PC_ExpandBuiltinDefine( source, deftoken, define, firsttoken, lasttoken );
	/* if the define has parameters */
	if ( define->numparms ) {
		if ( !PC_ReadDefineParms( source, define, parms, 128 ) )
			return 0;
	}
	/* empty list at first */
	first = NULL;
	last = NULL;
	/* create a list with tokens of the expanded define */
	for ( dt = define->tokens; dt; dt = dt->next ) {
		parmnum = -1;
		/* if the token is a name, it could be a define parameter */
		if ( dt->type == TT_NAME )
			parmnum = PC_FindDefineParm( define, dt->string );
		/* if it is a define parameter */
		if ( parmnum >= 0 ) {
			for ( pt = parms[parmnum]; pt; pt = pt->next ) {
				t = PC_CopyToken( pt );
				/* add the token to the list */
				t->next = NULL;
				if ( last )
					last->next = t;
				else
					first = t;
				last = t;
			}
		} else {
			/* if stringizing operator */
			if ( dt->string[0] == '#' && dt->string[1] == '\0' ) {
				/* the stringizing operator must be followed by a define parameter */
				if ( dt->next )
					parmnum = PC_FindDefineParm( define, dt->next->string );
				else
					parmnum = -1;
				if ( parmnum >= 0 ) {
					/* step over the stringizing operator */
					dt = dt->next;
					/* stringize the define parameter tokens */
					if ( !PC_StringizeTokens( parms[parmnum], &token ) ) {
						SourceError( source, "can't stringize tokens" );
						return 0;
					}
					t = PC_CopyToken( &token );
				} else {
					SourceWarning( source, "stringizing operator without define parameter" );
					continue;
				}
			} else {
				t = PC_CopyToken( dt );
			}
			/* add the token to the list */
			t->next = NULL;
			if ( last )
				last->next = t;
			else
				first = t;
			last = t;
		}
	}
	/* check for the merging operator */
	for ( t = first; t; ) {
		if ( t->next ) {
			/* if the merging operator */
			if ( t->next->string[0] == '#' && t->next->string[1] == '#' ) {
				t1 = t;
				t2 = t->next->next;
				if ( t2 ) {
					if ( !PC_MergeTokens( t1, t2 ) ) {
						SourceError( source, "can't merge %s with %s", t1->string, t2->string );
						return 0;
					}
					PC_FreeToken( t1->next );
					t1->next = t2->next;
					if ( t2 == last )
						last = t1;
					PC_FreeToken( t2 );
					continue;
				}
			}
		}
		t = t->next;
	}
	/* store the first and last token of the list */
	*firsttoken = first;
	*lasttoken = last;
	/* free all the parameter tokens */
	for ( i = 0; i < define->numparms; i++ ) {
		for ( pt = parms[i]; pt; pt = nextpt ) {
			nextpt = pt->next;
			PC_FreeToken( pt );
		}
	}
	return 1;
}

int PC_ExpandDefineIntoSource( source_t *source, token_t *deftoken, define_t *define ) {
	token_t *firsttoken, *lasttoken;

	if ( !PC_ExpandDefine( source, deftoken, define, &firsttoken, &lasttoken ) )
		return 0;
	if ( !firsttoken || !lasttoken )
		return 0;
	lasttoken->next = source->tokens;
	source->tokens = firsttoken;
	return 1;
}

char *PC_ConvertPath( char *path ) {
	char *ptr;

	/* remove double path separators */
	for ( ptr = path; *ptr; ) {
		if ( ( *ptr == '\\' || *ptr == '/' ) && ( ptr[1] == '\\' || ptr[1] == '/' ) )
			strcpy( ptr, ptr + 1 );
		else
			ptr++;
	}
	/* set OS-dependent path separators */
	for ( ptr = path; *ptr; ptr++ ) {
		if ( *ptr == '/' || *ptr == '\\' )
			*ptr = '\\';
	}
	return ptr;
}

//============================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//============================================================================
int PC_Directive_include( source_t *source ) {
	script_t *script;
	token_t token;
	char path[260];   /* _MAX_PATH */

	if ( source->skip > 0 )
		return 1;
	if ( !PC_ReadSourceToken( source, &token ) ) {
		SourceError( source, "#include without file name" );
		return 0;
	}
	if ( token.linescrossed > 0 ) {
		SourceError( source, "#include without file name" );
		return 0;
	}
	if ( token.type == TT_STRING ) {
		StripDoubleQuotes( token.string );
		PC_ConvertPath( token.string );
		script = LoadScriptFile( token.string );
		if ( !script ) {
			strcpy( path, source->includepath );
			strcat( path, token.string );
			script = LoadScriptFile( path );
		}
	} else if ( token.type == TT_PUNCTUATION && token.string[0] == '<' ) {
		strcpy( path, source->includepath );
		while ( PC_ReadSourceToken( source, &token ) ) {
			if ( token.linescrossed > 0 ) {
				PC_UnreadSourceToken( source, &token );
				break;
			}
			if ( token.type == TT_PUNCTUATION && token.string[0] == '>' )
				break;
			strncat( path, token.string, 260 );
		}
		if ( token.string[0] != '>' )
			SourceWarning( source, "#include missing trailing >" );
		if ( !strlen( path ) ) {
			SourceError( source, "#include without file name between < >" );
			return 0;
		}
		PC_ConvertPath( path );
		script = LoadScriptFile( path );
	} else {
		SourceError( source, "#include without file name" );
		return 0;
	}
	if ( !script ) {
		SourceError( source, "file %s not found", path );
		return 0;
	}
	PC_PushScript( script, source );
	return 1;
}

int PC_ReadLine( source_t *source, token_t *token ) {
	int crossline;

	crossline = 0;
	do {
		if ( !PC_ReadSourceToken( source, token ) )
			return 0;
		if ( token->linescrossed > crossline ) {
			PC_UnreadSourceToken( source, token );
			return 0;
		}
		crossline = 1;
	} while ( !strcmp( token->string, "\\" ) );
	return 1;
}

int PC_WhiteSpaceBeforeToken( token_t *token ) {
	return token->endwhitespace_p - token->whitespace_p > 0;
}

token_t *PC_ClearTokenWhiteSpace( token_t *token ) {
	token->whitespace_p = NULL;
	token->endwhitespace_p = NULL;
	token->linescrossed = 0;
	return token;
}

int PC_Directive_undef( source_t *source ) {
	token_t token;
	define_t *define, *lastdefine;
	int hash;

	if ( source->skip > 0 )
		return 1;
	if ( !PC_ReadLine( source, &token ) ) {
		SourceError( source, "undef without name" );
		return 0;
	}
	if ( token.type != TT_NAME ) {
		PC_UnreadSourceToken( source, &token );
		SourceError( source, "expected name, found %s", token.string );
		return 0;
	}
	hash = PC_NameHash( token.string );
	for ( lastdefine = NULL, define = source->definehash[hash]; define; define = define->hashnext ) {
		if ( !strcmp( define->name, token.string ) ) {
			if ( define->flags & DEFINE_FIXED ) {
				SourceWarning( source, "can't undef %s", token.string );
			} else {
				if ( lastdefine )
					lastdefine->hashnext = define->hashnext;
				else
					source->definehash[hash] = define->hashnext;
				PC_FreeDefine( define );
			}
			break;
		}
		lastdefine = define;
	}
	return 1;
}

int PC_Directive_define( source_t *source ) {
	token_t token;
	token_t *t, *last;
	define_t *define;

	if ( source->skip > 0 )
		return 1;
	if ( !PC_ReadLine( source, &token ) ) {
		SourceError( source, "#define without name" );
		return 0;
	}
	if ( token.type != TT_NAME ) {
		PC_UnreadSourceToken( source, &token );
		SourceError( source, "expected name after #define, found %s", token.string );
		return 0;
	}
	/* check if the define already exists */
	define = PC_FindHashedDefine( source->definehash, token.string );
	if ( define ) {
		if ( define->flags & DEFINE_FIXED ) {
			SourceError( source, "can't redefine %s", token.string );
			return 0;
		}
		SourceWarning( source, "redefinition of %s", token.string );
		/* unread the define name before executing the #undef directive */
		PC_UnreadSourceToken( source, &token );
		if ( !PC_Directive_undef( source ) )
			return 0;
	}
	/* allocate define */
	define = (define_t *)GetMemory( sizeof( define_t ) + strlen( token.string ) + 1 );
	memset( define, 0, sizeof( define_t ) );
	define->name = (char *)define + sizeof( define_t );
	strcpy( define->name, token.string );
	/* add the define to the source */
	PC_AddDefineToHash( source->definehash, define );
	/* if nothing is defined, just return */
	if ( !PC_ReadLine( source, &token ) )
		return 1;
	/* if it is a define with parameters -- no whitespace between the name and '(' */
	if ( !PC_WhiteSpaceBeforeToken( &token ) && !strcmp( token.string, "(" ) ) {
		/* read the define parameters */
		last = NULL;
		if ( !PC_CheckTokenString( source, ")" ) ) {
			while ( 1 ) {
				if ( !PC_ReadLine( source, &token ) ) {
					SourceError( source, "expected define parameter" );
					return 0;
				}
				if ( token.type != TT_NAME ) {
					SourceError( source, "invalid define parameter" );
					return 0;
				}
				if ( PC_FindDefineParm( define, token.string ) >= 0 ) {
					SourceError( source, "two the same define parameters" );
					return 0;
				}
				t = PC_CopyToken( &token );
				PC_ClearTokenWhiteSpace( t );
				t->next = NULL;
				if ( last )
					last->next = t;
				else
					define->parms = t;
				last = t;
				define->numparms++;
				if ( !PC_ReadLine( source, &token ) ) {
					SourceError( source, "define parameters not terminated" );
					return 0;
				}
				if ( !strcmp( token.string, ")" ) )
					break;
				/* then it must be a comma */
				if ( strcmp( token.string, "," ) ) {
					SourceError( source, "define not terminated" );
					return 0;
				}
			}
		}
		if ( !PC_ReadLine( source, &token ) )
			return 1;
	}
	/* read the defined stuff */
	last = NULL;
	do {
		t = PC_CopyToken( &token );
		if ( t->type == TT_NAME && !strcmp( t->string, define->name ) ) {
			SourceError( source, "recursive define (removed recursion)" );
			continue;
		}
		PC_ClearTokenWhiteSpace( t );
		t->next = NULL;
		if ( last )
			last->next = t;
		else
			define->tokens = t;
		last = t;
	} while ( PC_ReadLine( source, &token ) );
	/* check for merge operators at the beginning or end */
	if ( last && ( !strcmp( define->tokens->string, "##" ) || !strcmp( last->string, "##" ) ) ) {
		SourceError( source, "define with misplaced ##" );
		return 0;
	}
	return 1;
}

define_t *PC_DefineFromString( const char *string ) {
	script_t *script;
	source_t src;
	token_t *t;
	define_t *def;
	int res, i;

	script = LoadScriptMemory( (char *)string, strlen( string ), "*extern" );
	/* create a new source */
	memset( &src, 0, sizeof( source_t ) );
	strncpy( src.filename, "*extern", 260 );   /* _MAX_PATH */
	src.scriptstack = script;
	src.definehash = GetClearedMemory( DEFINEHASHSIZE * sizeof( define_t * ) );
	/* create a define from the source */
	res = PC_Directive_define( &src );
	/* free any tokens if left */
	for ( t = src.tokens; t; t = src.tokens ) {
		src.tokens = src.tokens->next;
		PC_FreeToken( t );
	}
	/* the define is the first non-empty hash bucket */
	def = NULL;
	for ( i = 0; i < DEFINEHASHSIZE; i++ ) {
		if ( src.definehash[i] ) {
			def = src.definehash[i];
			break;
		}
	}
	/* free the hash table */
	FreeMemory( src.definehash );
	/* free the script */
	FreeScript( script );
	/* if the define was created successfully */
	if ( res > 0 )
		return def;
	/* free the define if created */
	if ( src.defines )
		PC_FreeDefine( def );
	return NULL;
}

int PC_AddDefineToSourceFromString( source_t *source, const char *string ) {
	define_t *define;

	define = PC_DefineFromString( string );
	if ( !define )
		return 0;
	PC_AddDefineToHash( source->definehash, define );
	return 1;
}

int PC_AddGlobalDefine( const char *string ) {
	define_t *define;

	define = PC_DefineFromString( string );
	if ( !define )
		return 0;
	define->next = globaldefines;
	globaldefines = define;
	return 1;
}

int PC_RemoveGlobalDefine( const char *name ) {
	define_t *define;

	define = PC_FindDefine( globaldefines, name );
	if ( define ) {
		PC_FreeDefine( define );
		return 1;
	}
	return 0;
}

void PC_RemoveAllGlobalDefines() {
	define_t *define;

	for ( define = globaldefines; globaldefines; define = globaldefines ) {
		globaldefines = define->next;
		PC_FreeDefine( define );
	}
}

define_t *PC_CopyDefine( source_t *source, const define_t *define ) {
	define_t *newdefine;
	token_t *token, *newtoken, *lasttoken;

	newdefine = (define_t *)GetMemory( sizeof( define_t ) + strlen( define->name ) + 1 );
	/* copy the define name */
	newdefine->name = (char *)newdefine + sizeof( define_t );
	strcpy( newdefine->name, define->name );
	newdefine->flags = define->flags;
	newdefine->builtin = define->builtin;
	newdefine->numparms = define->numparms;
	/* the define is not linked */
	newdefine->next = NULL;
	newdefine->hashnext = NULL;
	/* copy the define tokens */
	newdefine->tokens = NULL;
	for ( lasttoken = NULL, token = define->tokens; token; token = token->next ) {
		newtoken = PC_CopyToken( token );
		newtoken->next = NULL;
		if ( lasttoken )
			lasttoken->next = newtoken;
		else
			newdefine->tokens = newtoken;
		lasttoken = newtoken;
	}
	/* copy the define parameters */
	newdefine->parms = NULL;
	for ( lasttoken = NULL, token = define->parms; token; token = token->next ) {
		newtoken = PC_CopyToken( token );
		newtoken->next = NULL;
		if ( lasttoken )
			lasttoken->next = newtoken;
		else
			newdefine->parms = newtoken;
		lasttoken = newtoken;
	}
	return newdefine;
}

void PC_AddGlobalDefinesToSource( source_t *source ) {
	define_t *define, *newdefine;

	for ( define = globaldefines; define; define = define->next ) {
		newdefine = PC_CopyDefine( source, define );
		PC_AddDefineToHash( source->definehash, newdefine );
	}
}

int PC_Directive_if_def( source_t *source, int type ) {
	token_t token;
	define_t *d;
	int skip;

	if ( !PC_ReadLine( source, &token ) ) {
		SourceError( source, "#ifdef without name" );
		return 0;
	}
	if ( token.type != TT_NAME ) {
		PC_UnreadSourceToken( source, &token );
		SourceError( source, "expected name after #ifdef, found %s", token.string );
		return 0;
	}
	d = PC_FindHashedDefine( source->definehash, token.string );
	skip = ( type == INDENT_IFDEF ) == ( d == NULL );
	PC_PushIndent( source, type, skip );
	return 1;
}

int PC_Directive_ifdef( source_t *source ) {
	return PC_Directive_if_def( source, INDENT_IFDEF );
}

int PC_Directive_ifndef( source_t *source ) {
	return PC_Directive_if_def( source, INDENT_IFNDEF );
}

int PC_Directive_else( source_t *source ) {
	int type, skip;

	PC_PopIndent( source, &type, &skip );
	if ( !type ) {
		SourceError( source, "misplaced #else" );
		return 0;
	}
	if ( type == INDENT_ELSE ) {
		SourceError( source, "#else after #else" );
		return 0;
	}
	PC_PushIndent( source, INDENT_ELSE, skip == 0 );
	return 1;
}

int PC_Directive_endif( source_t *source ) {
	int type, skip;

	PC_PopIndent( source, &type, &skip );
	if ( !type ) {
		SourceError( source, "misplaced #endif" );
		return 0;
	}
	return 1;
}

int PC_OperatorPriority( int op ) {
	switch ( op ) {
		case P_MUL: return 15;
		case P_DIV: return 15;
		case P_MOD: return 15;
		case P_ADD: return 14;
		case P_SUB: return 14;

		case P_LOGIC_AND: return 7;
		case P_LOGIC_OR: return 6;
		case P_LOGIC_GEQ: return 12;
		case P_LOGIC_LEQ: return 12;
		case P_LOGIC_EQ: return 11;
		case P_LOGIC_UNEQ: return 11;

		case P_LOGIC_NOT: return 16;
		case P_LOGIC_GREATER: return 12;
		case P_LOGIC_LESS: return 12;

		case P_RSHIFT: return 13;
		case P_LSHIFT: return 13;

		case P_BIN_AND: return 10;
		case P_BIN_OR: return 8;
		case P_BIN_XOR: return 9;
		case P_BIN_NOT: return 16;

		case P_COLON: return 5;
		case P_QUESTIONMARK: return 5;
	}
	return 0;
}

typedef struct operator_s {
	int op;
	int priority;
	int parentheses;
	struct operator_s *prev, *next;
} operator_t;

typedef struct value_s {
	signed long int intvalue;
	long double floatvalue;
	int parentheses;
	struct value_s *prev, *next;
} value_t;

#define MAX_VALUES      64
#define MAX_OPERATORS   64
#define AllocValue( val )                                   \
  if ( numvalues >= MAX_VALUES ) {                          \
    SourceError( source, "out of value space\n" );          \
    error = 1;                                              \
    break;                                                  \
  }                                                         \
  else                                                      \
    val = &value_heap[numvalues++];
#define FreeValue( val )
#define AllocOperator( op )                                 \
  if ( numoperators >= MAX_OPERATORS ) {                    \
    SourceError( source, "out of operator space\n" );       \
    error = 1;                                              \
    break;                                                  \
  }                                                         \
  else                                                      \
    op = &operator_heap[numoperators++];
#define FreeOperator( op )

int PC_EvaluateTokens( source_t *source, token_t *tokens, int *intvalue,
                              long double *floatvalue, int integer ) {
	operator_t *o, *firstoperator, *lastoperator;
	value_t *v, *firstvalue, *lastvalue, *v1, *v2;
	token_t *t;
	int brace = 0;
	int parentheses = 0;
	int error = 0;
	int lastwasvalue = 0;
	int negativevalue = 0;
	int questmarkintvalue = 0;
	double questmarkfloatvalue = 0;
	int gotquestmarkvalue = 0;
	int lastoperatortype = 0;
	operator_t operator_heap[MAX_OPERATORS];
	int numoperators = 0;
	value_t value_heap[MAX_VALUES];
	int numvalues = 0;

	firstoperator = lastoperator = NULL;
	firstvalue = lastvalue = NULL;
	if ( intvalue )
		*intvalue = 0;
	if ( floatvalue )
		*floatvalue = 0;
	for ( t = tokens; t; t = t->next ) {
		switch ( t->type ) {
			case TT_NAME:
			{
				if ( lastwasvalue || negativevalue ) {
					SourceError( source, "syntax error in #if/#elif" );
					error = 1;
					break;
				}
				if ( strcmp( t->string, "defined" ) ) {
					SourceError( source, "undefined name %s in #if/#elif", t->string );
					error = 1;
					break;
				}
				t = t->next;
				if ( !strcmp( t->string, "(" ) ) {
					brace = 1;
					t = t->next;
				}
				if ( !t || t->type != TT_NAME ) {
					SourceError( source, "defined without name in #if/#elif" );
					error = 1;
					break;
				}
				AllocValue( v );
				if ( PC_FindHashedDefine( source->definehash, t->string ) ) {
					v->intvalue = 1;
					v->floatvalue = 1;
				} else {
					v->intvalue = 0;
					v->floatvalue = 0;
				}
				v->parentheses = parentheses;
				v->next = NULL;
				v->prev = lastvalue;
				if ( lastvalue )
					lastvalue->next = v;
				else
					firstvalue = v;
				lastvalue = v;
				if ( brace ) {
					t = t->next;
					if ( !t || strcmp( t->string, ")" ) ) {
						SourceError( source, "defined without ) in #if/#elif" );
						error = 1;
						break;
					}
				}
				brace = 0;
				/* defined() creates a value */
				lastwasvalue = 1;
				break;
			}
			case TT_NUMBER:
			{
				if ( lastwasvalue ) {
					SourceError( source, "syntax error in #if/#elif" );
					error = 1;
					break;
				}
				AllocValue( v );
				if ( negativevalue ) {
					v->intvalue = -(signed int)t->intvalue;
					v->floatvalue = -t->floatvalue;
				} else {
					v->intvalue = t->intvalue;
					v->floatvalue = t->floatvalue;
				}
				v->parentheses = parentheses;
				v->next = NULL;
				v->prev = lastvalue;
				if ( lastvalue )
					lastvalue->next = v;
				else
					firstvalue = v;
				lastvalue = v;
				/* last token was a value */
				lastwasvalue = 1;
				negativevalue = 0;
				break;
			}
			case TT_PUNCTUATION:
			{
				if ( negativevalue ) {
					SourceError( source, "misplaced minus sign in #if/#elif" );
					error = 1;
					break;
				}
				if ( t->subtype == P_PARENTHESESOPEN ) {
					parentheses++;
					break;
				} else if ( t->subtype == P_PARENTHESESCLOSE ) {
					parentheses--;
					if ( parentheses < 0 ) {
						SourceError( source, "too many ) in #if/#elsif" );
						error = 1;
					}
					break;
				}
				/* check for invalid operators on floating point values */
				if ( !integer ) {
					if ( t->subtype == P_BIN_NOT || t->subtype == P_MOD ||
					     t->subtype == P_RSHIFT || t->subtype == P_LSHIFT ||
					     t->subtype == P_BIN_AND || t->subtype == P_BIN_OR ||
					     t->subtype == P_BIN_XOR ) {
						SourceError( source, "illigal operator %s on floating point operands\n", t->string );
						error = 1;
						break;
					}
				}
				switch ( t->subtype ) {
					case P_LOGIC_NOT:
					case P_BIN_NOT:
					{
						if ( lastwasvalue ) {
							SourceError( source, "! or ~ after value in #if/#elif" );
							error = 1;
							break;
						}
						break;
					}
					case P_INC:
					case P_DEC:
					{
						SourceError( source, "++ or -- used in #if/#elif" );
						break;
					}
					case P_SUB:
					{
						if ( !lastwasvalue ) {
							negativevalue = 1;
							break;
						}
					}
					/* fall through */
					case P_MUL:
					case P_DIV:
					case P_MOD:
					case P_ADD:

					case P_LOGIC_AND:
					case P_LOGIC_OR:
					case P_LOGIC_GEQ:
					case P_LOGIC_LEQ:
					case P_LOGIC_EQ:
					case P_LOGIC_UNEQ:

					case P_LOGIC_GREATER:
					case P_LOGIC_LESS:

					case P_RSHIFT:
					case P_LSHIFT:

					case P_BIN_AND:
					case P_BIN_OR:
					case P_BIN_XOR:

					case P_COLON:
					case P_QUESTIONMARK:
					{
						if ( !lastwasvalue ) {
							SourceError( source, "operator %s after operator in #if/#elif", t->string );
							error = 1;
							break;
						}
						break;
					}
					default:
					{
						SourceError( source, "invalid operator %s in #if/#elif", t->string );
						error = 1;
						break;
					}
				}
				if ( !error && !negativevalue ) {
					AllocOperator( o );
					o->op = t->subtype;
					o->priority = PC_OperatorPriority( t->subtype );
					o->parentheses = parentheses;
					o->next = NULL;
					o->prev = lastoperator;
					if ( lastoperator )
						lastoperator->next = o;
					else
						firstoperator = o;
					lastoperator = o;
					lastwasvalue = 0;
				}
				break;
			}
			default:
			{
				SourceError( source, "unknown %s in #if/#elif", t->string );
				error = 1;
				break;
			}
		}
		if ( error )
			break;
	}
	if ( !error ) {
		if ( !lastwasvalue ) {
			SourceError( source, "trailing operator in #if/#elif" );
			error = 1;
		} else if ( parentheses ) {
			SourceError( source, "too many ( in #if/#elif" );
			error = 1;
		}
	}
	gotquestmarkvalue = 0;
	questmarkintvalue = 0;
	questmarkfloatvalue = 0;
	/* while there are operators */
	while ( !error && firstoperator ) {
		v = firstvalue;
		for ( o = firstoperator; o->next; o = o->next ) {
			/* if the current operator is nested deeper in parentheses than the
			   next operator */
			if ( o->parentheses > o->next->parentheses )
				break;
			/* if the current and next operator are nested equally deep */
			if ( o->parentheses == o->next->parentheses ) {
				/* if the priority of the current operator is equal or higher than
				   the priority of the next operator */
				if ( o->priority >= o->next->priority )
					break;
			}
			/* if the arity of the operator isn't equal to 1 */
			if ( o->op != P_LOGIC_NOT && o->op != P_BIN_NOT )
				v = v->next;
			/* if there's no value or no next value */
			if ( !v ) {
				SourceError( source, "mising values in #if/#elif" );
				error = 1;
				break;
			}
		}
		if ( error )
			break;
		v1 = v;
		v2 = v->next;
		switch ( o->op ) {
			case P_LOGIC_NOT:       v1->intvalue = !v1->intvalue;
			                        v1->floatvalue = !v1->floatvalue; break;
			case P_BIN_NOT:         v1->intvalue = ~v1->intvalue;
			                        break;
			case P_MUL:             v1->intvalue *= v2->intvalue;
			                        v1->floatvalue *= v2->floatvalue; break;
			case P_DIV:             if ( !v2->intvalue || !v2->floatvalue ) {
			                          SourceError( source, "divide by zero in #if/#elif\n" );
			                          error = 1;
			                          break;
			                        }
			                        v1->intvalue /= v2->intvalue;
			                        v1->floatvalue /= v2->floatvalue; break;
			case P_MOD:             if ( !v2->intvalue ) {
			                          SourceError( source, "divide by zero in #if/#elif\n" );
			                          error = 1;
			                          break;
			                        }
			                        v1->intvalue %= v2->intvalue; break;
			case P_ADD:             v1->intvalue += v2->intvalue;
			                        v1->floatvalue += v2->floatvalue; break;
			case P_SUB:             v1->intvalue -= v2->intvalue;
			                        v1->floatvalue -= v2->floatvalue; break;
			case P_LOGIC_AND:       v1->intvalue = v1->intvalue && v2->intvalue;
			                        v1->floatvalue = v1->floatvalue && v2->floatvalue; break;
			case P_LOGIC_OR:        v1->intvalue = v1->intvalue || v2->intvalue;
			                        v1->floatvalue = v1->floatvalue || v2->floatvalue; break;
			case P_LOGIC_GEQ:       v1->intvalue = v1->intvalue >= v2->intvalue;
			                        v1->floatvalue = v1->floatvalue >= v2->floatvalue; break;
			case P_LOGIC_LEQ:       v1->intvalue = v1->intvalue <= v2->intvalue;
			                        v1->floatvalue = v1->floatvalue <= v2->floatvalue; break;
			case P_LOGIC_EQ:        v1->intvalue = v1->intvalue == v2->intvalue;
			                        v1->floatvalue = v1->floatvalue == v2->floatvalue; break;
			case P_LOGIC_UNEQ:      v1->intvalue = v1->intvalue != v2->intvalue;
			                        v1->floatvalue = v1->floatvalue != v2->floatvalue; break;
			case P_LOGIC_GREATER:   v1->intvalue = v1->intvalue > v2->intvalue;
			                        v1->floatvalue = v1->floatvalue > v2->floatvalue; break;
			case P_LOGIC_LESS:      v1->intvalue = v1->intvalue < v2->intvalue;
			                        v1->floatvalue = v1->floatvalue < v2->floatvalue; break;
			case P_RSHIFT:          v1->intvalue >>= v2->intvalue;
			                        break;
			case P_LSHIFT:          v1->intvalue <<= v2->intvalue;
			                        break;
			case P_BIN_AND:         v1->intvalue &= v2->intvalue;
			                        break;
			case P_BIN_OR:          v1->intvalue |= v2->intvalue;
			                        break;
			case P_BIN_XOR:         v1->intvalue ^= v2->intvalue;
			                        break;
			case P_COLON:
			{
				if ( !gotquestmarkvalue ) {
					SourceError( source, ": without ? in #if/#elif" );
					error = 1;
					break;
				}
				if ( integer ) {
					if ( !questmarkintvalue )
						v1->intvalue = v2->intvalue;
				} else {
					if ( !questmarkfloatvalue )
						v1->floatvalue = v2->floatvalue;
				}
				gotquestmarkvalue = 0;
				break;
			}
			case P_QUESTIONMARK:
			{
				if ( gotquestmarkvalue ) {
					SourceError( source, "? after ? in #if/#elif" );
					error = 1;
					break;
				}
				questmarkintvalue = v1->intvalue;
				questmarkfloatvalue = v1->floatvalue;
				gotquestmarkvalue = 1;
				break;
			}
		}
		if ( error )
			break;
		lastoperatortype = o->op;
		/* if not an operator with arity 1 */
		if ( o->op != P_LOGIC_NOT && o->op != P_BIN_NOT ) {
			/* remove the second value if not question mark operator */
			if ( o->op != P_QUESTIONMARK )
				v = v->next;
			if ( v->prev )
				v->prev->next = v->next;
			else
				firstvalue = v->next;
			if ( v->next )
				v->next->prev = v->prev;
			else
				lastvalue = v->prev;
			FreeValue( v );
		}
		/* remove the operator */
		if ( o->prev )
			o->prev->next = o->next;
		else
			firstoperator = o->next;
		if ( o->next )
			o->next->prev = o->prev;
		else
			lastoperator = o->prev;
		FreeOperator( o );
	}
	if ( firstvalue ) {
		if ( intvalue )
			*intvalue = firstvalue->intvalue;
		if ( floatvalue )
			*floatvalue = firstvalue->floatvalue;
	}
	for ( o = firstoperator; o; o = lastoperator ) {
		lastoperator = o->next;
		FreeOperator( o );
	}
	for ( v = firstvalue; v; v = lastvalue ) {
		lastvalue = v->next;
		FreeValue( v );
	}
	if ( !error )
		return 1;
	if ( intvalue )
		*intvalue = 0;
	if ( floatvalue )
		*floatvalue = 0;
	return 0;
}

int PC_Evaluate( source_t *source, int *intvalue, long double *floatvalue, int integer ) {
	token_t token;
	token_t *firsttoken, *lasttoken;
	token_t *t, *nexttoken;
	define_t *define;
	int defined = 0;

	if ( intvalue )
		*intvalue = 0;
	if ( floatvalue )
		*floatvalue = 0;
	if ( !PC_ReadLine( source, &token ) ) {
		SourceError( source, "no value after #if/#elif" );
		return 0;
	}
	firsttoken = NULL;
	lasttoken = NULL;
	do {
		/* if the token is a name */
		if ( token.type == TT_NAME ) {
			if ( defined ) {
				defined = 0;
				t = PC_CopyToken( &token );
				t->next = NULL;
				if ( lasttoken )
					lasttoken->next = t;
				else
					firsttoken = t;
				lasttoken = t;
			} else if ( !strcmp( token.string, "defined" ) ) {
				defined = 1;
				t = PC_CopyToken( &token );
				t->next = NULL;
				if ( lasttoken )
					lasttoken->next = t;
				else
					firsttoken = t;
				lasttoken = t;
			} else {
				/* then it must be a define */
				define = PC_FindHashedDefine( source->definehash, token.string );
				if ( !define ) {
					SourceError( source, "can't evaluate %s, not defined", token.string );
					return 0;
				}
				if ( !PC_ExpandDefineIntoSource( source, &token, define ) )
					return 0;
			}
		}
		/* if the token is a number or a punctuation */
		else if ( token.type == TT_NUMBER || token.type == TT_PUNCTUATION ) {
			t = PC_CopyToken( &token );
			t->next = NULL;
			if ( lasttoken )
				lasttoken->next = t;
			else
				firsttoken = t;
			lasttoken = t;
		} else {
			SourceError( source, "can't evaluate %s", token.string );
			return 0;
		}
	} while ( PC_ReadLine( source, &token ) );
	if ( !PC_EvaluateTokens( source, firsttoken, intvalue, floatvalue, integer ) )
		return 0;
	for ( t = firsttoken; t; t = nexttoken ) {
		nexttoken = t->next;
		PC_FreeToken( t );
	}
	return 1;
}

int PC_DollarEvaluate( source_t *source, int *intvalue, long double *floatvalue, int integer ) {
	token_t token;
	token_t *firsttoken, *lasttoken;
	token_t *t, *nexttoken;
	define_t *define;
	int indent, defined = 0;

	if ( intvalue )
		*intvalue = 0;
	if ( floatvalue )
		*floatvalue = 0;
	if ( !PC_ReadSourceToken( source, &token ) ) {
		SourceError( source, "no leading ( after $evalint/$evalfloat" );
		return 0;
	}
	if ( !PC_ReadSourceToken( source, &token ) ) {
		SourceError( source, "nothing to evaluate" );
		return 0;
	}
	indent = 1;
	firsttoken = NULL;
	lasttoken = NULL;
	do {
		/* if the token is a name */
		if ( token.type == TT_NAME ) {
			if ( defined ) {
				defined = 0;
				t = PC_CopyToken( &token );
				t->next = NULL;
				if ( lasttoken )
					lasttoken->next = t;
				else
					firsttoken = t;
				lasttoken = t;
			} else if ( !strcmp( token.string, "defined" ) ) {
				defined = 1;
				t = PC_CopyToken( &token );
				t->next = NULL;
				if ( lasttoken )
					lasttoken->next = t;
				else
					firsttoken = t;
				lasttoken = t;
			} else {
				define = PC_FindHashedDefine( source->definehash, token.string );
				if ( !define ) {
					SourceError( source, "can't evaluate %s, not defined", token.string );
					return 0;
				}
				if ( !PC_ExpandDefineIntoSource( source, &token, define ) )
					return 0;
			}
		}
		/* if the token is a number or a punctuation */
		else if ( token.type == TT_NUMBER || token.type == TT_PUNCTUATION ) {
			if ( token.string[0] == '(' )
				indent++;
			else if ( token.string[0] == ')' )
				indent--;
			if ( indent <= 0 )
				break;
			t = PC_CopyToken( &token );
			t->next = NULL;
			if ( lasttoken )
				lasttoken->next = t;
			else
				firsttoken = t;
			lasttoken = t;
		} else {
			SourceError( source, "can't evaluate %s", token.string );
			return 0;
		}
	} while ( PC_ReadSourceToken( source, &token ) );
	if ( !PC_EvaluateTokens( source, firsttoken, intvalue, floatvalue, integer ) )
		return 0;
	for ( t = firsttoken; t; t = nexttoken ) {
		nexttoken = t->next;
		PC_FreeToken( t );
	}
	return 1;
}

int PC_Directive_elif( source_t *source ) {
	int value;
	int type, skip;

	PC_PopIndent( source, &type, &skip );
	if ( !type || type == INDENT_ELSE ) {
		SourceError( source, "misplaced #elif" );
		return 0;
	}
	if ( !PC_Evaluate( source, &value, NULL, 1 ) )
		return 0;
	skip = (value == 0);
	PC_PushIndent( source, INDENT_ELIF, skip );
	return 1;
}

int PC_Directive_if( source_t *source ) {
	int value;

	if ( !PC_Evaluate( source, &value, NULL, 1 ) )
		return 0;
	PC_PushIndent( source, INDENT_IF, value == 0 );
	return 1;
}

int PC_Directive_line( source_t *source ) {
	SourceError( source, "#line directive not supported" );
	return 0;
}

int PC_Directive_error( source_t *source ) {
	token_t token;

	token.string[0] = '\0';
	PC_ReadSourceToken( source, &token );
	SourceError( source, "#error directive: %s", token.string );
	return 0;
}

int PC_Directive_pragma( source_t *source ) {
	token_t token;

	SourceWarning( source, "#pragma directive not supported" );
	while ( PC_ReadLine( source, &token ) )
		;
	return 1;
}

void UnreadSignToken( source_t *source ) {
	token_t token;

	token.line = source->scriptstack->line;
	token.whitespace_p = source->scriptstack->script_p;
	token.endwhitespace_p = source->scriptstack->script_p;
	token.linescrossed = 0;
	strcpy( token.string, "-" );
	token.type = TT_PUNCTUATION;
	token.subtype = P_SUB;
	PC_UnreadSourceToken( source, &token );
}

int PC_Directive_eval( source_t *source ) {
	int value;
	token_t token;

	if ( !PC_Evaluate( source, &value, NULL, 1 ) )
		return 0;
	token.line = source->scriptstack->line;
	token.whitespace_p = source->scriptstack->script_p;
	token.endwhitespace_p = source->scriptstack->script_p;
	token.linescrossed = 0;
	sprintf( token.string, "%d", abs( value ) );
	token.type = TT_NUMBER;
	token.subtype = TT_INTEGER | TT_LONG | TT_DECIMAL;
	PC_UnreadSourceToken( source, &token );
	if ( value < 0 )
		UnreadSignToken( source );
	return 1;
}

int PC_Directive_evalfloat( source_t *source ) {
	double value;
	token_t token;

	if ( !PC_Evaluate( source, NULL, &value, 0 ) )
		return 0;
	token.line = source->scriptstack->line;
	token.whitespace_p = source->scriptstack->script_p;
	token.endwhitespace_p = source->scriptstack->script_p;
	token.linescrossed = 0;
	sprintf( token.string, "%1.2f", (double)fabs( value ) );
	token.type = TT_NUMBER;
	token.subtype = TT_FLOAT | TT_LONG | TT_DECIMAL;
	PC_UnreadSourceToken( source, &token );
	if ( value < 0.0 )
		UnreadSignToken( source );
	return 1;
}

typedef struct directive_s {
	const char *name;
	int ( *func )( source_t *source );
} directive_t;

//============================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//============================================================================
static directive_t directives[20] = {
	{ "if",          PC_Directive_if        },
	{ "ifdef",       PC_Directive_ifdef     },
	{ "ifndef",      PC_Directive_ifndef    },
	{ "elif",        PC_Directive_elif      },
	{ "else",        PC_Directive_else      },
	{ "endif",       PC_Directive_endif     },
	{ "include",     PC_Directive_include   },
	{ "define",      PC_Directive_define    },
	{ "undef",       PC_Directive_undef     },
	{ "line",        PC_Directive_line      },
	{ "error",       PC_Directive_error     },
	{ "pragma",      PC_Directive_pragma    },
	{ "eval",        PC_Directive_eval      },
	{ "evalfloat",   PC_Directive_evalfloat },
	{ NULL,          NULL                   }
};

int PC_ReadDirective( void *source ) {
	token_t token;
	int     i;

	/* read the directive name */
	if ( !PC_ReadSourceToken( source, &token ) ) {
		SourceError( source, "found # without name" );
		return 0;
	}
	/* the directive name must be on the same line as the # */
	if ( token.linescrossed > 0 ) {
		PC_UnreadSourceToken( source, &token );
		SourceError( source, "found # at end of line" );
		return 0;
	}
	if ( token.type == TT_NAME ) {
		for ( i = 0; directives[i].name; i++ ) {
			if ( !strcmp( directives[i].name, token.string ) ) {
				return directives[i].func( source );
			}
		}
	}
	SourceError( source, "unknown precompiler directive %s", token.string );
	return 0;
}


int PC_DollarDirective_evalint( source_t *source ) {
	int value;
	token_t token;

	if ( !PC_DollarEvaluate( source, &value, NULL, 1 ) )
		return 0;
	token.line = source->scriptstack->line;
	token.whitespace_p = source->scriptstack->script_p;
	token.endwhitespace_p = source->scriptstack->script_p;
	token.linescrossed = 0;
	sprintf( token.string, "%d", abs( value ) );
	token.type = TT_NUMBER;
	token.floatvalue = (double)value;
	token.subtype = TT_INTEGER | TT_LONG | TT_DECIMAL;
	token.intvalue = (unsigned long)value;
	PC_UnreadSourceToken( source, &token );
	if ( value < 0 )
		UnreadSignToken( source );
	return 1;
}

int PC_DollarDirective_evalfloat( source_t *source ) {
	double value;
	token_t token;

	if ( !PC_DollarEvaluate( source, NULL, &value, 0 ) )
		return 0;
	token.line = source->scriptstack->line;
	token.whitespace_p = source->scriptstack->script_p;
	token.endwhitespace_p = source->scriptstack->script_p;
	token.linescrossed = 0;
	sprintf( token.string, "%1.2f", (double)fabs( value ) );
	token.type = TT_NUMBER;
	token.subtype = TT_FLOAT | TT_LONG | TT_DECIMAL;
	token.intvalue = (unsigned long)value;
	token.floatvalue = value;
	PC_UnreadSourceToken( source, &token );
	if ( value < 0.0 )
		UnreadSignToken( source );
	return 1;
}

//============================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//============================================================================
static directive_t dollardirectives[20] = {
	{ "evalint",     PC_DollarDirective_evalint   },
	{ "evalfloat",   PC_DollarDirective_evalfloat },
	{ NULL,          NULL                         }
};

int PC_ReadDollarDirective( void *source ) {
	token_t token;
	int     i;

	if ( !PC_ReadSourceToken( source, &token ) ) {
		SourceError( source, "found $ without name" );
		return 0;
	}
	if ( token.linescrossed > 0 ) {
		PC_UnreadSourceToken( source, &token );
		SourceError( source, "found $ at end of line" );
		return 0;
	}
	if ( token.type == TT_NAME ) {
		for ( i = 0; dollardirectives[i].name; i++ ) {
			if ( !strcmp( dollardirectives[i].name, token.string ) ) {
				return dollardirectives[i].func( source );
			}
		}
	}
	PC_UnreadSourceToken( source, &token );
	SourceError( source, "unknown precompiler directive %s", token.string );
	return 0;
}

int PC_ReadToken( source_t *source, token_t *token ) {
	define_t *define;

	while ( 1 ) {
		if ( !PC_ReadSourceToken( source, token ) )
			return 0;
		/* check for precompiler directives */
		if ( token->type == TT_PUNCTUATION && token->string[0] == '#' ) {
			if ( !PC_ReadDirective( source ) )
				return 0;
			continue;
		}
		if ( token->type == TT_PUNCTUATION && token->string[0] == '$' ) {
			if ( !PC_ReadDollarDirective( source ) )
				return 0;
			continue;
		}
		/* recursively concatenate strings that are behind each other still
		   resolving defines */
		if ( token->type == TT_STRING ) {
			token_t newtoken;
			if ( PC_ReadToken( source, &newtoken ) ) {
				if ( newtoken.type == TT_STRING ) {
					token->string[strlen( token->string ) - 1] = '\0';
					if ( strlen( token->string ) + strlen( newtoken.string + 1 ) + 1 >= MAX_TOKEN ) {
						SourceError( source, "string longer than MAX_TOKEN %d\n", MAX_TOKEN );
						return 0;
					}
					strcat( token->string, newtoken.string + 1 );
				} else {
					PC_UnreadSourceToken( source, &newtoken );
				}
			}
		}
		/* if skipping source because of conditional compilation */
		if ( source->skip )
			continue;
		/* if the token is a name, check if it is a define macro */
		if ( token->type == TT_NAME ) {
			define = PC_FindHashedDefine( source->definehash, token->string );
			if ( define ) {
				/* expand the defined macro */
				if ( !PC_ExpandDefineIntoSource( source, token, define ) )
					return 0;
				continue;
			}
		}
		/* copy the token for unreading, and return it */
		memcpy( &source->token, token, sizeof( token_t ) );
		return 1;
	}
}

int PC_ExpectTokenString( const char *string, source_t *source ) {
	token_t token;

	if ( !PC_ReadToken( source, &token ) ) {
		SourceError( source, "couldn't find expected %s", string );
		return 0;
	}
	if ( strcmp( token.string, string ) ) {
		SourceError( source, "expected %s, found %s", string, token.string );
		return 0;
	}
	return 1;
}

//============================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//============================================================================
int PC_ExpectTokenType( source_t *source, int type, int subtype, token_t *token ) {
	char str[MAX_TOKEN];

	if ( !PC_ReadToken( source, token ) ) {
		SourceError( source, "couldn't read expected token" );
		return 0;
	}

	if ( token->type != type ) {
		strcpy( str, "" );
		if ( type == TT_STRING )
			strcpy( str, "string" );
		if ( type == TT_LITERAL )
			strcpy( str, "literal" );
		if ( type == TT_NUMBER )
			strcpy( str, "number" );
		if ( type == TT_NAME )
			strcpy( str, "name" );
		if ( type == TT_PUNCTUATION )
			strcpy( str, "punctuation" );
		SourceError( source, "expected a %s, found %s", str, token->string );
		return 0;
	}

	if ( token->type == TT_NUMBER ) {
		if ( ( token->subtype & subtype ) != subtype ) {
			if ( subtype & TT_DECIMAL )
				strcpy( str, "decimal" );
			if ( subtype & TT_HEX )
				strcpy( str, "hex" );
			if ( subtype & TT_OCTAL )
				strcpy( str, "octal" );
			if ( subtype & TT_BINARY )
				strcpy( str, "binary" );
			if ( subtype & TT_LONG )
				strcat( str, " long" );
			if ( subtype & TT_UNSIGNED )
				strcat( str, " unsigned" );
			if ( subtype & TT_FLOAT )
				strcat( str, " float" );
			if ( subtype & TT_INTEGER )
				strcat( str, " integer" );
			SourceError( source, "expected %s, found %s", str, token->string );
			return 0;
		}
	} else if ( token->type == TT_PUNCTUATION ) {
		if ( token->subtype != subtype ) {
			SourceError( source, "found %s", token->string );
			return 0;
		}
	}
	return 1;
}

int PC_ExpectAnyToken( token_t *token, source_t *source ) {
	if ( !PC_ReadToken( source, token ) ) {
		SourceError( source, "couldn't read expected token" );
		return 0;
	}
	return 1;
}

int PC_CheckTokenString( source_t *source, const char *string ) {
	token_t token;

	if ( !PC_ReadToken( source, &token ) )
		return 0;
	/* if the token is available */
	if ( !strcmp( token.string, string ) )
		return 1;
	/* else push it back */
	PC_UnreadSourceToken( source, &token );
	return 0;
}

int PC_CheckTokenType( source_t *source, int type, int subtype, token_t *out_token ) {
	token_t token;

	if ( !PC_ReadToken( source, &token ) )
		return 0;
	/* if the type matches */
	if ( token.type == type && (token.subtype & subtype) == subtype ) {
		memcpy( out_token, &token, sizeof( token_t ) );
		return 1;
	}
	/* else push it back */
	PC_UnreadSourceToken( source, &token );
	return 0;
}

int PC_SkipUntilString( const char *string, source_t *source ) {
	token_t token;

	while ( PC_ReadToken( source, &token ) ) {
		if ( !strcmp( token.string, string ) )
			return 1;
	}
	return 0;
}

void PC_UnreadLastToken( source_t *source ) {
	PC_UnreadSourceToken( source, &source->token );
}

void PC_UnreadToken( const token_t *token, source_t *source ) {
	PC_UnreadSourceToken( source, token );
}

void PC_SetIncludePath( const char *path, source_t *source ) {
	strncpy( source->includepath, path, 260 );   /* _MAX_PATH */
	/* add trailing path separator */
	if ( source->includepath[strlen( source->includepath ) - 1] != '\\' &&
	     source->includepath[strlen( source->includepath ) - 1] != '/' ) {
		strcat( source->includepath, "\\" );
	}
}

punctuation_t *PC_SetPunctuations( punctuation_t *p, source_t *source ) {
	source->punctuations = p;
	return p;
}

//============================================================================
//
// Parameter:			-
// Returns:				-
// Changes Globals:		-
//============================================================================
source_t *LoadSourceFile( const char *filename ) {
	source_t *source;
	script_t *script;

	script = LoadScriptFile( filename );
	if ( !script ) {
		return NULL;
	}
	script->next = NULL;

	source = (source_t *) GetMemory( sizeof( source_t ) );
	memset( source, 0, sizeof( source_t ) );

	strncpy( source->filename, filename, 260 );
	source->scriptstack = script;
	source->tokens      = NULL;
	source->defines     = NULL;
	source->indentstack = NULL;
	source->skip        = 0;

	source->definehash = GetClearedMemory( DEFINEHASHSIZE * sizeof( define_t * ) );

	PC_AddGlobalDefinesToSource( source );
	return source;
}

//============================================================================
//
// Parameter:				-
// Returns:					-
// Changes Globals:		-
//============================================================================
source_t *LoadSourceMemory( char *ptr, int length, char *name ) {
	script_t *script;
	source_t *source;

	script = LoadScriptMemory( ptr, length, name );
	if ( !script )
		return NULL;
	script->next = NULL;
	source = (source_t *)GetMemory( sizeof( source_t ) );
	memset( source, 0, sizeof( source_t ) );
	strncpy( source->filename, name, 260 );   /* _MAX_PATH */
	source->scriptstack = script;
	source->tokens = NULL;
	source->defines = NULL;
	source->indentstack = NULL;
	source->skip = 0;
	source->definehash = GetClearedMemory( DEFINEHASHSIZE * sizeof( define_t * ) );
	PC_AddGlobalDefinesToSource( source );
	return source;
}

void FreeSource( source_t *source ) {
	script_t *script;
	token_t *token;
	define_t *define;
	indent_t *indent;
	int i;

	/* free all the scripts */
	while ( source->scriptstack ) {
		script = source->scriptstack;
		source->scriptstack = script->next;
		FreeScript( script );
	}
	/* free all the tokens */
	while ( source->tokens ) {
		token = source->tokens;
		source->tokens = token->next;
		PC_FreeToken( token );
	}
	/* free all the defines */
	for ( i = 0; i < DEFINEHASHSIZE; i++ ) {
		while ( source->definehash[i] ) {
			define = source->definehash[i];
			source->definehash[i] = source->definehash[i]->hashnext;
			PC_FreeDefine( define );
		}
	}
	/* free all the indents */
	while ( source->indentstack ) {
		indent = source->indentstack;
		source->indentstack = indent->next;
		FreeMemory( indent );
	}
	/* free the hash table and the source itself */
	if ( source->definehash )
		FreeMemory( source->definehash );
	FreeMemory( source );
}

//============================================================================
// PC_LoadSourceHandle returns a handle in [1, MAX_SOURCEFILES), or 0 on
// failure; slot 0 is never used.
//
// Parameter:			-
// Returns:				-
// Changes Globals:		-
//============================================================================
int sourceFiles[64];
#define pc_sourceFiles  ( (source_t **) sourceFiles )

int PC_LoadSourceHandle( const char *filename ) {
	source_t *source;
	int       i;

	for ( i = 1; i < MAX_SOURCEFILES; i++ ) {
		if ( !pc_sourceFiles[i] ) {
			break;
		}
	}
	if ( i >= MAX_SOURCEFILES ) {
		return 0;
	}

	PS_SetBaseFolder( "" );

	source = LoadSourceFile( filename );
	if ( !source ) {
		return 0;
	}

	pc_sourceFiles[i] = source;
	return i;
}

//============================================================================
//
// Parameter:			-
// Returns:				-
// Changes Globals:		-
//============================================================================
int PC_FreeSourceHandle( int handle ) {
	if ( handle < 1 || handle >= MAX_SOURCEFILES ) {
		return 0;
	}
	if ( !pc_sourceFiles[handle] ) {
		return 0;
	}

	FreeSource( pc_sourceFiles[handle] );
	pc_sourceFiles[handle] = NULL;
	return 1;
}

//============================================================================
//
// Parameter:			-
// Returns:				-
// Changes Globals:		-
//============================================================================
int PC_ReadTokenHandle( int handle, pc_token_t *pc_token ) {
	token_t token;
	int     ret;

	if ( handle < 1 || handle >= MAX_SOURCEFILES ) {
		return 0;
	}
	if ( !pc_sourceFiles[handle] ) {
		return 0;
	}

	ret = PC_ReadToken( pc_sourceFiles[handle], &token );

	strcpy( pc_token->string, token.string );
	pc_token->type       = token.type;
	pc_token->subtype    = token.subtype;
	pc_token->intvalue   = (int) token.intvalue;
	pc_token->floatvalue = token.floatvalue;

	if ( pc_token->type == TT_STRING ) {
		StripDoubleQuotes( pc_token->string );
	}
	return ret;
}

//============================================================================
//
// Parameter:			-
// Returns:				-
// Changes Globals:		-
//============================================================================
int PC_SourceFileAndLine( int handle, char *filename, int *line ) {
	script_t *script;

	if ( handle < 1 || handle >= MAX_SOURCEFILES ) {
		return 0;
	}
	if ( !pc_sourceFiles[handle] ) {
		return 0;
	}

	/* the file and line being read: an #include'd script's own */
	script = pc_sourceFiles[handle]->scriptstack;
	if ( script ) {
		strcpy( filename, script->filename );
		*line = script->line;
	} else {
		strcpy( filename, pc_sourceFiles[handle]->filename );
		*line = 0;
	}
	return 1;
}

//============================================================================
//
// Parameter:			-
// Returns:				-
// Changes Globals:		-
//============================================================================
void PC_SetBaseFolder( char *path ) {
	Com_sprintf( (char *)pc_baseFolder, 64, path );
}

//============================================================================
//
// Parameter:			-
// Returns:				-
// Changes Globals:		-
//============================================================================
void PC_CheckOpenSourceHandles( void ) {
	int i;

	for ( i = 1; i < MAX_SOURCEFILES; i++ ) {
		if ( pc_sourceFiles[i] ) {
			Com_Printf( "^1Error: file %s still open in precompiler\n",
			            pc_sourceFiles[i]->scriptstack->filename );
		}
	}
}
