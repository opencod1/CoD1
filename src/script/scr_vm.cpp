extern "C" {
#include "../qcommon/qcommon.h"
}


#include "scr_local.h"

#include <string.h>
#include <stdlib.h>
#include <malloc.h>
#include <math.h>
unsigned short          g_tempVariable;
int                     g_error_index;

#define SCR_VM_STACK_COUNT      2048
#define SCR_VM_MAX_CALL_DEPTH   32

#define SCR_TIME_MASK           0x00FFFFFFu
#define SCR_MAX_WAIT_SECONDS    16777
#define SCR_WAIT_SCALE          1000.0f
#define SCR_FLOAT_EQ_EPSILON    0.000001f

#define SCR_STRING_MT_TYPE      14

#define SCR_NAME_NOTIFY_LIST    0x20000u
#define SCR_NAME_STACK          0x20001u

#define SCR_STACK_ENTRY_SIZE    5
#define SCR_STACK_HEADER_SIZE   12
#define SCR_STACK_BUFFER_SIZE( n )  ( SCR_STACK_ENTRY_SIZE * (n) + SCR_STACK_HEADER_SIZE )
#define SCR_STACK_MT_TYPE           1

VariableValue           g_stack[SCR_VM_STACK_COUNT];
VariableValue          *g_top;
VariableValue          *g_maxstack;

int                     g_outparamcount;
int                     g_inparamcount;


const char             *g_error_message;
const char             *g_dialog_error_message;

int                     g_type1;
int                     g_type2;

int                     g_starttime;
int g_function_count;
unsigned char g_terminal_error;

/* one entry per call depth */
const char             *g_function_pos[SCR_VM_MAX_CALL_DEPTH];
const char             *g_int_pos[SCR_VM_MAX_CALL_DEPTH];
unsigned char           g_int_opcode[SCR_VM_MAX_CALL_DEPTH];


unsigned short          g_pauseArrayId;
unsigned short g_levelId;
unsigned short g_gameId;
unsigned short g_animId;
unsigned short g_timeArrayId;

unsigned int            g_time;

#define SCR_PROGRAM_BASE        ( (const char *)scr_programBuffer )
#define SCR_DEV_PATCH_TABLE     ( (unsigned char **)g_dev_op_lookup )
#ifdef SINGLEPLAYER
#define SCR_DEVELOPER           scr_developer
#endif

/* the import table has no prototypes */
#define SCR_OBJECT_FIELD_FN( fn )  ( (int (*)( unsigned int, int, int ))(fn) )

/* a binary operator's two operands, at top and top + 1 */
#ifdef SINGLEPLAYER
#define CastWeakerStackPair( top )  CastWeakerPair( top, top + 1 )
#else
#define CastWeakerStackPair( top )  CastWeakerPair( top )
#endif

extern int              g_loading;
#ifdef SINGLEPLAYER
/* the server's cycle counter read */
extern "C" int          SV_ReadTimeStampCounter( void );
#define Scr_ReadTsc()   SV_ReadTimeStampCounter()
#else
extern "C" int          __rdtsc( void );

/* newer compilers have __rdtsc as an intrinsic */
#if _MSC_VER < 1400
/*
=================
__rdtsc
=================
*/
__inline int __rdtsc( void ) {
	__asm push  edx
	__asm _emit 0x0F
	__asm _emit 0x31
	__asm pop   edx
}
#endif
#define Scr_ReadTsc()   __rdtsc()
#endif

static unsigned short   VM_Execute( VariableValue *stackTop, const char *codePos,
									unsigned short thread, unsigned short currentObject,
									VariableValue *stackBase );

/* what a script error throws and VM_Execute catches */
class ScriptErrorClass { };
ScriptErrorClass        g_script_error;

/*
=================
Scr_Error

Raises g_error_message.
=================
*/
void Scr_Error( void ) {
	if ( g_function_count ) {
		throw g_script_error;
	}
	Com_Error( ERR_DROP, "\x15%s", g_error_message );
}

void Scr_Error( const char *error ) {
	g_error_message = error;
	Scr_Error();
}

void Scr_ErrorWithDialogMessage( const char *error, const char *dialogError ) {
	g_error_message = error;
	g_dialog_error_message = dialogError;
	Scr_Error();
}

void Scr_TerminalError( const char *error ) {
	Scr_DumpScriptThreads();
	g_terminal_error = 1;
	Scr_Error( error );
}

void Scr_ParamError( unsigned int index, const char *error ) {
	g_error_index = index + 1;
	Scr_Error( error );
}

void Scr_ObjectError( const char *error ) {
	g_error_index = -1;
	Scr_Error( error );
}

#ifdef SINGLEPLAYER
#define VAR_TYPEOF( id )        GetVarType( id )
#else
#define VAR_TYPEOF( id )        ( (int)( scrVarNodes[ (id) ].status & VAR_STATUS_TYPE_MASK ) )
#endif
#define VAR_NAMEOF( id )        ( scrVarNodes[ (id) ].status >> VAR_STATUS_NAME_SHIFT )

/* a string handle's RefString */
#define SCR_REFSTRING( h )      ( (RefString *)( (MemoryNode *)mt_buffer + (h) ) )

bool IsZero( const char *s ) {
	while ( *s <= ' ' ) {
		if ( !*s ) return 0;
		++s;
	}
	if ( *s == '-' || *s == '+' ) ++s;
	if ( *s == '0' ) return 1;
	if ( *s != '.' ) return 0;
	if ( s[1] == '0' ) return 1;
	return 0;
}

int Scr_GetNumScriptThreads( void ) {
	return 0;
}

bool CastBool( VariableValue *value ) {
	unsigned short  handle;

	if ( value->type == VAR_FLOAT ) {
		value->type = VAR_INTEGER;
		value->u.intValue = ( value->u.floatValue != 0.0f ) ? 1 : 0;
		return qtrue;
	}

	if ( value->type == VAR_STRING ) {
		handle = value->u.stringValue;
		value->u.intValue = atoi( SL_ConvertToString( handle ) ) != 0;

		if ( value->u.intValue || IsZero( SL_ConvertToString( handle ) ) ) {
			value->type = VAR_INTEGER;
			SL_RemoveRefToString( handle );
			return qtrue;
		}

		g_error_message =
			va( "cannot cast \"%s\" to bool", SL_ConvertToString( handle ) );
		SL_RemoveRefToString( handle );
		value->type = VAR_UNDEFINED;
		return qfalse;
	}

	g_error_message =
		va( "cannot cast %s to bool", var_typename[value->type] );
	RemoveRefToValue( value );
	value->type = VAR_UNDEFINED;
	return qfalse;
}

bool CastInt( VariableValue *value ) {
	unsigned short  handle;
	int             n;

	if ( value->type == VAR_INTEGER ) {
		return qtrue;
	}
	if ( value->type == VAR_FLOAT ) {
		value->type = VAR_INTEGER;
		value->u.intValue = (int)value->u.floatValue;
		return qtrue;
	}
	if ( value->type == VAR_STRING ) {
		handle = value->u.stringValue;
		n = atoi( SL_ConvertToString( handle ) );
		value->u.intValue = n;

		if ( n == 0 && !IsZero( SL_ConvertToString( handle ) ) ) {
			g_error_message =
				va( "cannot cast \"%s\" to int", SL_ConvertToString( handle ) );
			SL_RemoveRefToString( handle );
			value->type = VAR_UNDEFINED;
			return qfalse;
		}
		value->type = VAR_INTEGER;
		SL_RemoveRefToString( handle );
		return qtrue;
	}

	g_error_message =
		va( "cannot cast %s to int", var_typename[value->type] );
	RemoveRefToValue( value );
	value->type = VAR_UNDEFINED;
	return qfalse;
}

bool CastFloat( VariableValue *value ) {
	unsigned short  handle;

	if ( value->type == VAR_FLOAT ) {
		return qtrue;
	}
	if ( value->type == VAR_INTEGER ) {
		value->type = VAR_FLOAT;
		value->u.floatValue = (float)value->u.intValue;
		return qtrue;
	}
	if ( value->type == VAR_STRING ) {
		handle = value->u.stringValue;
		value->u.floatValue = (float)atof( SL_ConvertToString( handle ) );

		if ( value->u.floatValue == 0 && !IsZero( SL_ConvertToString( handle ) ) ) {
			g_error_message =
				va( "cannot cast \"%s\" to float", SL_ConvertToString( handle ) );
			SL_RemoveRefToString( handle );
			value->type = VAR_UNDEFINED;
			return qfalse;
		}
		value->type = VAR_FLOAT;
		SL_RemoveRefToString( handle );
		return qtrue;
	}

	g_error_message =
		va( "cannot cast %s to float", var_typename[value->type] );
	RemoveRefToValue( value );
	value->type = VAR_UNDEFINED;
	return qfalse;
}

bool CastString( VariableValue *value ) {
	const float *v;

	if ( value->type == VAR_STRING ) {
		return qtrue;
	}
	if ( value->type == VAR_INTEGER ) {
		value->type = VAR_STRING;
		value->u.stringValue = SL_GetStringForInt( value->u.intValue );
		return qtrue;
	}
	if ( value->type == VAR_FLOAT ) {
		value->type = VAR_STRING;
		value->u.stringValue = SL_GetStringForFloat( value->u.floatValue );
		return qtrue;
	}
	if ( value->type == VAR_VECTOR ) {
		v = value->u.vectorValue;
		value->type = VAR_STRING;
		value->u.stringValue = SL_GetStringForVector( v );
		RemoveRefToVector( v );
		return qtrue;
	}

	g_error_message =
		va( "cannot cast %s to string", var_typename[value->type] );
	RemoveRefToValue( value );
	value->type = VAR_UNDEFINED;
	return qfalse;
}

byte CastIString( VariableValue *value ) {
	if ( value->type == VAR_ISTRING ) {
		return qtrue;
	}
	g_error_message =
		va( "cannot cast %s to istring", var_typename[value->type] );
	RemoveRefToValue( value );
	value->type = VAR_UNDEFINED;
	return qfalse;
}

byte CastVector( VariableValue *value ) {
	if ( value->type == VAR_VECTOR ) {
		return qtrue;
	}
	g_error_message =
		va( "cannot cast %s to vector", var_typename[value->type] );
	RemoveRefToValue( value );
	value->type = VAR_UNDEFINED;
	return qfalse;
}

byte CastPointer( VariableValue *value ) {
	if ( value->type == VAR_OBJECT ) {
		return qtrue;
	}
	g_error_message =
		va( "cannot cast %s to object", var_typename[value->type] );
	RemoveRefToValue( value );
	value->type = VAR_UNDEFINED;
	return qfalse;
}

void CastVector2( VariableValue *values ) {
	float   v[3];
	int     i;

	for ( i = 2; i >= 0; i-- ) {
		if ( CastFloat( &values[i] ) ) {
			v[2 - i] = values[i].u.floatValue;
		} else {
			g_error_index = i;
			Scr_Error();
		}
	}

	values[0].type = VAR_VECTOR;
	values[0].u = AllocVector( v );
}

void ClearVector( VariableValue *values ) {
	int i;

	for ( i = 2; i >= 0; --i ) {
		RemoveRefToValue( values[i].type, values[i].u );
	}
	values[0].type = VAR_UNDEFINED;
}

void UnmatchingTypesError( VariableValue *left, VariableValue *right ) {
	g_error_message = va( "pair has unmatching types '%s' and '%s'",
								  var_typename[g_type1],
								  var_typename[g_type2] );
#ifdef SINGLEPLAYER
	RemoveRefToValue( left );
	left->type = VAR_UNDEFINED;
	RemoveRefToValue( right );
#else
	RemoveRefToValue( left->type, left->u );
	left->type = VAR_UNDEFINED;
	RemoveRefToValue( right->type, right->u );
#endif
	right->type = VAR_UNDEFINED;
}

bool CastWeakerPair( VariableValue *left, VariableValue *right ) {
	int lt = left->type;
	int rt = right->type;
	const float *v;
	g_type1 = lt;
	g_type2 = rt;
	if ( lt == rt ) return 1;
	if ( lt < rt ) {
		switch ( lt ) {
		case VAR_STRING:
			switch ( rt ) {
			case VAR_INTEGER:
				right->type = VAR_STRING;
				right->u.stringValue = SL_GetStringForInt( right->u.intValue );
				return 1;
			case VAR_FLOAT:
				right->type = VAR_STRING;
				right->u.stringValue = SL_GetStringForFloat( right->u.floatValue );
				return 1;
			case VAR_VECTOR:
				v = right->u.vectorValue;
				right->type = VAR_STRING;
				right->u.stringValue = SL_GetStringForVector( v );
				RemoveRefToVector( v );
				return 1;
			}
		case VAR_FLOAT:
			if ( rt == VAR_INTEGER ) {
				right->type = VAR_FLOAT;
				right->u.floatValue = (float)right->u.intValue;
				return 1;
			}
			break;
		}
		UnmatchingTypesError( left, right ); return 0;
	} else {
		switch ( rt ) {
		case VAR_STRING:
			switch ( lt ) {
			case VAR_INTEGER:
				left->type = VAR_STRING;
				left->u.stringValue = SL_GetStringForInt( left->u.intValue );
				return 1;
			case VAR_FLOAT:
				left->type = VAR_STRING;
				left->u.stringValue = SL_GetStringForFloat( left->u.floatValue );
				return 1;
			case VAR_VECTOR:
				v = left->u.vectorValue;
				left->type = VAR_STRING;
				left->u.stringValue = SL_GetStringForVector( v );
				RemoveRefToVector( v );
				return 1;
			}
		case VAR_FLOAT:
			if ( lt == VAR_INTEGER ) {
				left->type = VAR_FLOAT;
				left->u.floatValue = (float)left->u.intValue;
				return 1;
			}
			break;
		}
		UnmatchingTypesError( left, right ); return 0;
	}
}

#ifndef SINGLEPLAYER
bool CastWeakerPair( VariableValue *values ) {
	return CastWeakerPair( values, values+1 );
}
#endif


bool CheckEquality( VariableValue *left, VariableValue *right ) {
	unsigned short  ls, rs;
	const float    *lv, *rv;
	float           d;
	int result;

	if ( !CastWeakerPair( left, right ) ) {
		return qfalse;
	}

	switch ( left->type ) {
	case VAR_UNDEFINED:
		left->type = VAR_INTEGER;
		left->u.intValue = 1;
		return qtrue;

	case VAR_INTEGER:
		left->u.intValue = left->u.uintValue == right->u.uintValue;
		return qtrue;

	case VAR_FLOAT:
		left->type = VAR_INTEGER;
		left->u.intValue = CM_Q_fabs( left->u.floatValue - right->u.floatValue ) < 0.000001f;
		return qtrue;

	case VAR_STRING:
	case VAR_ISTRING:
		left->type = VAR_INTEGER;
		result = (left->u.stringValue == right->u.stringValue);
		SL_RemoveRefToString( left->u.stringValue );
		SL_RemoveRefToString( right->u.stringValue );
		left->u.intValue = result;
		return qtrue;

	case VAR_VECTOR:
		left->type = VAR_INTEGER;
		lv = left->u.vectorValue;
		rv = right->u.vectorValue;
		result = (lv[0] == rv[0] && lv[1] == rv[1] && lv[2] == rv[2]);
		RemoveRefToVector( left->u.vectorValue );
		RemoveRefToVector( right->u.vectorValue );
		left->u.intValue = result;
		return qtrue;

	case VAR_OBJECT:
		left->type = VAR_INTEGER;
		result = (left->u.halfword.lo == right->u.halfword.lo);
		RemoveRefToObject( left->u.halfword.lo );
		RemoveRefToObject( right->u.halfword.lo );
		left->u.intValue = result;
		return qtrue;

	case VAR_ANIMATION:
		left->type = VAR_INTEGER;
		left->u.intValue = left->u.uintValue == right->u.uintValue;
		return qtrue;

	default:
		break;
	}

	UnmatchingTypesError( left, right );
	return qfalse;
}

unsigned short VM_ConcatenateStrings( VariableValue *values ) {
	const char     *a = SL_ConvertToString( values[0].u.stringValue );
	const char     *b = SL_ConvertToString( values[1].u.stringValue );
	unsigned int    la = (unsigned int)strlen( a );
	unsigned int    len = (unsigned int)strlen( b ) + la + 1;
	char           *buffer = (char *)_alloca( len );

	strcpy( buffer, a );
	strcpy( buffer + la, b );
	return SL_GetStringOfLen( buffer, 0, len, SCR_STRING_MT_TYPE );
}

void IncInParam( void ) {
	while ( g_outparamcount != 0 ) {
		RemoveRefToValue( g_top->type, g_top->u );
		g_top--;
		g_outparamcount--;
	}

	g_top++;
	g_inparamcount++;

	if ( g_top > g_maxstack ) {
		Com_Error( ERR_DROP, "\x15Internal script stack overflow" );
	}
}


int Scr_GetNumParam( void ) {
	return g_outparamcount;
}

int Scr_GetType( unsigned int index ) {
	if ( index < (unsigned int)g_outparamcount ) return (g_top-index)->type;
	Scr_Error( va( "parameter %d does not exist", index+1 ) );
	return 0;
}


int Scr_GetPointerType( unsigned int index ) {
	if ( index < (unsigned int)g_outparamcount ) {
		if ( ( g_top - index )->type == VAR_OBJECT ) {
			return GetVarType( ( g_top - index )->u.halfword.lo );
		}
		Scr_Error( va( "parameter %d is not a pointer", index + 1 ) );
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
	return 0;
}


int Scr_GetBool( unsigned int index ) {
	VariableValue *v;

	if ( index < (unsigned int)g_outparamcount ) {
		v = g_top - index;
		if ( v->type == VAR_INTEGER ) {
			return v->u.intValue != 0;
		}
		if ( CastBool( v ) ) {
			return ( g_top - index )->u.intValue;
		}
		g_error_index = index + 1;
		Scr_Error();
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
	return 0;
}

int Scr_GetInt( unsigned int index ) {
	if ( index < (unsigned int)g_outparamcount ) {
		if ( CastInt( g_top - index ) ) {
			return ( g_top - index )->u.intValue;
		}
		g_error_index = index + 1;
		Scr_Error();
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
	return 0;
}

float Scr_GetFloat( unsigned int index ) {
	if ( index < (unsigned int)g_outparamcount ) {
		if ( CastFloat( g_top - index ) ) {
			return ( g_top - index )->u.floatValue;
		}
		g_error_index = index + 1;
		Scr_Error();
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
	return 0.0f;
}

unsigned short Scr_GetConstString( unsigned int index ) {
	if ( index < (unsigned int)g_outparamcount ) {
		if ( CastString( g_top - index ) ) {
			return ( g_top - index )->u.stringValue;
		}
		g_error_index = index + 1;
		Scr_Error();
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
	return 0;
}

const char *Scr_GetString( unsigned int index ) {
	unsigned short handle = Scr_GetConstString( index );

	return handle != 0 ? SCR_REFSTRING( handle )->str : NULL;
}

unsigned short Scr_GetConstIString( unsigned int index ) {
	if ( index < (unsigned int)g_outparamcount ) {
		if ( CastIString( g_top - index ) ) {
			return ( g_top - index )->u.stringValue;
		}
		g_error_index = index + 1;
		Scr_Error();
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
	return 0;
}


const char *Scr_GetIString( unsigned int index ) {
	unsigned short handle = Scr_GetConstIString( index );

	return handle != 0 ? SCR_REFSTRING( handle )->str : NULL;
}

/* xanim.cpp */
extern "C" {
extern const char *XAnimGetAnimName( const void *anims, int nodeIndex );
extern const char *XAnimGetAnimTreeDebugName( const void *anims );
}


const char *Scr_GetDebugString( unsigned int index ) {
	VariableValue  *value;
	int             type;
	const char     *typeName;
	scr_anim_t      anim;

	if ( index < (unsigned int)g_outparamcount ) {
		value = g_top - index;
		type  = value->type;
		typeName = var_typename[ type != VAR_OBJECT ? type : GetVarType( value->u.halfword.lo ) ];

		if ( CastString( g_top - index ) ) {
			return SL_ConvertToString( ( g_top - index )->u.stringValue );
		}

		g_error_message = NULL;
		g_dialog_error_message = NULL;
		g_error_index = 0;

		if ( type == VAR_ANIMATION ) {
			memcpy( &anim, &( g_top - index )->u, sizeof( anim ) );
			return XAnimGetAnimName( (void *)Scr_GetAnims( anim.tree ), anim.index );
		}
		if ( type == VAR_ISTRING ) {
			return SL_ConvertToString( ( g_top - index )->u.stringValue );
		}
		return typeName;
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
	return NULL;
}

scr_anim_t Scr_GetAnim( unsigned int index, void **tree ) {
	VariableValue  *value;
	scr_anim_t      anim;

	if ( index < (unsigned int)g_outparamcount ) {
		value = g_top - index;
		if ( value->type == VAR_ANIMATION ) {
			memcpy( &anim, &value->u, sizeof( anim ) );
			if ( !tree || (void *)Scr_GetAnims( anim.tree ) == *tree ) {
				return anim;
			}
			g_error_message = va(
				"anim '%s' in animtree '%s' does not belong to the entity's animtree '%s'",
				XAnimGetAnimName( (void *)Scr_GetAnims( anim.tree ), anim.index ),
				XAnimGetAnimTreeDebugName( (void *)Scr_GetAnims( anim.tree ) ),
				XAnimGetAnimTreeDebugName( *tree ) );
		} else {
			g_error_message = va( "cannot cast %s to anim", var_typename[value->type] );
		}
		RemoveRefToValue( g_top - index );
		( g_top - index )->type = VAR_UNDEFINED;
		g_error_index = index + 1;
		Scr_Error();
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
	anim.index = 0;
	anim.tree = 0;
	return anim;
}

typedef scr_animtree_t scr_animtree_pool_t[128];

scr_animtree_t Scr_GetAnimTree( unsigned int index ) {
	VariableValue  *value;
	scr_animtree_t *tree;
	scr_animtree_t  result;

	if ( index < (unsigned int)g_outparamcount ) {
		value = g_top - index;
		if ( value->type == VAR_INTEGER ) {
			if ( value->u.uintValue <= (unsigned int)g_xanim_num[ g_xanim_user ] ) {
				tree = (scr_animtree_t *)&g_xanim_lookup[ 128 * g_xanim_user + value->u.intValue ];
				result = *tree;
				if ( result.anims ) {
					return *tree;
				}
			}
			g_error_message = "bad anim tree";
		} else {
			g_error_message = va( "cannot cast %s to animtree", var_typename[value->type] );
		}
		RemoveRefToValue( g_top - index );
		( g_top - index )->type = VAR_UNDEFINED;
		g_error_index = index + 1;
		Scr_Error();
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
	return ( (scr_animtree_pool_t *)g_xanim_lookup )[ g_xanim_user ][0];
}

void Scr_GetVector( unsigned int index, float *vectorValue ) {
	if ( index < (unsigned int)g_outparamcount ) {
		if ( CastVector( g_top - index ) ) {
			VectorCopy( ( g_top - index )->u.vectorValue, vectorValue );
			return;
		}
		g_error_index = index + 1;
		Scr_Error();
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
}

int Scr_GetFunc( unsigned int index ) {
	if ( index < (unsigned int)g_outparamcount ) {
		if ( (g_top-index)->type==VAR_FUNCTION ) return (int)((g_top-index)->u.codePosValue-SCR_PROGRAM_BASE);
		g_error_message="not a function";
		g_error_index=index+1;
		Scr_Error();
	}
	Scr_Error( va( "parameter %d does not exist", index+1 ) );
	return 0;
}


int Scr_GetEntityNum( unsigned int index, unsigned int *classnum ) {
	unsigned short id;

	if ( index < (unsigned int)g_outparamcount ) {
		if ( CastPointer( g_top - index ) ) {
			id = ( g_top - index )->u.halfword.lo;
			if ( GetVarType( id ) == VAR_ENTITY ) {
				*classnum = GetEntityType( id );
				return GetEntnum( id );
			}
			g_error_message = va( "cannot cast %s to entity", var_typename[ GetVarType( id ) ] );
		}
		g_error_index = index + 1;
		Scr_Error();
	}
	Scr_Error( va( "parameter %d does not exist", index + 1 ) );
	return 0;
}


void Scr_AddBool( qboolean value ) {
	IncInParam();
	g_top->type = VAR_INTEGER;
	g_top->u.intValue = value;
}

void Scr_AddInt( int value ) {
	IncInParam();
	g_top->type = VAR_INTEGER;
	g_top->u.intValue = value;
}

void Scr_AddFloat( float value ) {
	IncInParam();
	g_top->type = VAR_FLOAT;
	g_top->u.floatValue = value;
}

void Scr_AddAnim( unsigned int value ) {
	IncInParam();
	g_top->type = VAR_ANIMATION;
	g_top->u.uintValue = value;
}

void Scr_AddUndefined( void ) {
	IncInParam();
	g_top->type = VAR_UNDEFINED;
}

void Scr_AddObject( unsigned short id ) {
	IncInParam();
	g_top->type = VAR_OBJECT;
	g_top->u.halfword.lo = id;
	AddRefToObject( id );
}

void Scr_AddEntityNum( int entnum, int classnum ) {
	unsigned short id = Scr_GetEntityId( entnum, classnum );

	IncInParam();
	g_top->type = VAR_OBJECT;
	g_top->u.halfword.lo = id;
	AddRefToObject( id );
}

void Scr_AddStruct( void ) {
	VariableValueInternal  *node = AllocVariable();
	unsigned short          id;

	node->status = ( VAR_STAT_EXTERNAL | VAR_STRUCT );
	node->u.halfword.lo = 0;
	id = (unsigned short)( node - scrVarNodes );

	IncInParam();
	g_top->type = VAR_OBJECT;
	g_top->u.halfword.lo = id;
	AddRefToObject( id );
	RemoveRefToObject( id );
}

void Scr_AddString( const char *text ) {
	IncInParam();
	g_top->type = VAR_STRING;
	g_top->u.stringValue =
		SL_GetString( text, 0 );
}

void Scr_AddIString( const char *text ) {
	IncInParam();
	g_top->type = VAR_ISTRING;
	g_top->u.stringValue =
		SL_GetString( text, 0 );
}

void Scr_AddConstString( unsigned short handle ) {
	IncInParam();
	g_top->type = VAR_STRING;
	g_top->u.stringValue = handle;
	SCR_REFSTRING( handle )->refCount++;
}

void Scr_AddVector( const float *v ) {
	IncInParam();
	g_top->type = VAR_VECTOR;
	g_top->u = AllocVector( v );
}

void Scr_MakeArray( void ) {
	IncInParam();
	g_top->type = VAR_OBJECT;
	g_top->u.halfword.lo = Scr_AllocArray();
}

void Scr_AddArray( void ) {
	unsigned short  arrayId;

	g_top--;
	g_inparamcount--;

	arrayId = g_top->u.halfword.lo;
	SetNewVariableValue( GetArrayVariable( arrayId, GetArraySize( arrayId ) ), g_top + 1 );
}

void Scr_AddArrayStringIndexed( unsigned short name ) {
	g_top--;
	g_inparamcount--;
	SetNewVariableValue( GetVariable( g_top->u.halfword.lo, name ), g_top + 1 );
}

void SetEntityFieldValue( unsigned int classnum, int entnum,
												 int offset, VariableValue *value ) {
	g_top = value;
	g_outparamcount = 1;

	SCR_OBJECT_FIELD_FN( scrImport.SetObjectField )( classnum, entnum, offset );

	while ( g_outparamcount ) {
		RemoveRefToValue( g_top->type, g_top->u );
		--g_top;
		--g_outparamcount;
	}
}

void GetEntityFieldValue( unsigned int classnum, int entnum,
												 int offset, VariableValue *value ) {
	g_top = value - 1;
	value->type = VAR_UNDEFINED;

	SCR_OBJECT_FIELD_FN( scrImport.GetObjectField )( classnum, entnum, offset );

	g_inparamcount = 0;
}

void Scr_SetDynamicEntityField( int entnum, int classnum, unsigned short name ) {
	unsigned short entityId = Scr_GetEntityId( entnum, classnum );

	SetVariableFieldValue( GetVariableField( entityId, name ), g_top );
	g_top--;
	g_inparamcount = 0;
}

void VM_ArchiveStack( int count, const char *codePos, unsigned short thread,
					  unsigned short currentObject, VariableValue *stackBase,
					  unsigned int time ) {
	VariableStackBuffer    *buf;
	unsigned char          *out;
	VariableValue           value;

	buf = (VariableStackBuffer *)MT_Alloc( SCR_STACK_BUFFER_SIZE( count ), SCR_STACK_MT_TYPE );
	buf->localId = thread;
	AddRefToObject( currentObject );
	buf->size = (unsigned short)count;
	buf->time = time;
	buf->pos = codePos;
	out = buf->buf;
	g_function_count--;
	while ( count ) {
		count--;
		*out = (unsigned char)stackBase[1].type;
		stackBase++;
		if ( stackBase->type == VAR_CODEPOS ) {
			g_function_count--;
		}
		out++;
		*(VariableUnion *)out = stackBase->u;
		out += 4;
	}
	value.type = VAR_STACK;
	value.u.stackValue = buf;
	SetNewVariableValue( GetVariable( currentObject, SCR_NAME_STACK ), &value );
}

void VM_TerminateStackInternal( unsigned short id, const VariableStackBuffer *buf ) {
	const unsigned char    *p;
	int                     count;
	unsigned short          thread;
	VariableUnion           u;

	RemoveVariable( id, SCR_NAME_STACK );
	RemoveRefToObject( id );

	count  = buf->size;
	thread = buf->localId;
	p      = buf->buf + SCR_STACK_ENTRY_SIZE * count;

	KillThread( thread );
	RemoveRefToObject( thread );

	/* step back over the payload dword, then the type byte */
	while ( count ) {
		p -= 4;
		memcpy( &u, p, 4 );
		p--;
		count--;
		if ( *p != VAR_CODEPOS ) {
			RemoveRefToValue( *p, u );
		} else {
			p -= 4;
			memcpy( &u, p, 4 );
			p--;
			count--;
			KillThread( u.halfword.lo );
			RemoveRefToObject( u.halfword.lo );
		}
	}

	MT_Free( (void *)buf, SCR_STACK_BUFFER_SIZE( buf->size ) );
}

void VM_TerminateStack( unsigned short id ) {
	unsigned short child = FindVariable( id, SCR_NAME_STACK );

	if ( child != 0 ) {
		VM_TerminateStackInternal( id, scrVarNodes[child].u.stackValue );
		return;
	}
	KillThread( id );
	RemoveRefToObject( id );
}

void VM_CancelNotify( unsigned short startLocalId, unsigned short notifyListId ) {
	unsigned short  name;
	unsigned short  waitRoot;
	unsigned short  bucket;

	name = GetThreadNotifyName( startLocalId );
	ClearThreadNotifyName( startLocalId );

	waitRoot = scrVarNodes[ FindVariable( notifyListId, SCR_NAME_NOTIFY_LIST ) ].u.halfword.lo;
	bucket   = scrVarNodes[ FindVariable( waitRoot, name ) ].u.halfword.lo;

	RemoveObjectVariable( bucket, startLocalId );

	if ( GetArraySize( bucket ) == 0 ) {
		RemoveVariable( waitRoot, name );
		if ( GetArraySize( waitRoot ) == 0 ) {
			RemoveVariable( notifyListId, SCR_NAME_NOTIFY_LIST );
		}
	}
}

void VM_Terminate( unsigned short id ) {
	unsigned short          stackChild;
	VariableStackBuffer    *buf;
	unsigned short          self;
	unsigned short          pauseSlot;
	unsigned short          pauseBucket;
	unsigned short          waitEntry;
	unsigned short          timeBucket;
	unsigned int            time;

	stackChild = FindVariable( id, SCR_NAME_STACK );
	if ( stackChild == 0 ) {
		return;
	}
	buf  = scrVarNodes[stackChild].u.stackValue;
	self = GetSelf( id );

	pauseSlot = FindVariable( g_pauseArrayId,
							  (unsigned int)self + VAR_NAME_OBJECT_BASE );
	if ( pauseSlot != 0 ) {
		pauseBucket = scrVarNodes[pauseSlot].u.halfword.lo;
		waitEntry = FindVariable( pauseBucket, (unsigned int)id + VAR_NAME_OBJECT_BASE );
	} else {
		pauseBucket = 0;
		waitEntry = 0;
	}

	if ( waitEntry != 0 ) {
		VM_CancelNotify( id, scrVarNodes[waitEntry].u.halfword.lo );
		AddRefToObject( id );
		RemoveObjectVariable( pauseBucket, id );
		if ( GetArraySize( pauseBucket ) == 0 ) {
			RemoveObjectVariable( g_pauseArrayId, self );
		}
		VM_TerminateStackInternal( id, buf );
		return;
	} else {
		time = buf->time;
		timeBucket = scrVarNodes[ FindVariable( g_timeArrayId, time ) ].u.halfword.lo;
		AddRefToObject( id );
		RemoveObjectVariable( timeBucket, id );
		if ( GetArraySize( timeBucket ) == 0 && time != g_time ) {
			RemoveVariable( g_timeArrayId, time );
		}
	}

	VM_TerminateStackInternal( id, buf );
}

void VM_TerminateNotifyList( unsigned short id ) {
	unsigned short  notifyListId;
	unsigned short  startLocalId;

	for ( ;; ) {
		notifyListId = FindVariable( id, SCR_NAME_NOTIFY_LIST );
		if ( !notifyListId ) {
			break;
		}
		notifyListId = FindNextSibling( FindObject( notifyListId ) );
		if ( !notifyListId ) {
			break;
		}
		notifyListId = FindNextSibling( FindObject( notifyListId ) );
		if ( !notifyListId ) {
			break;
		}
		startLocalId = GetVariableKeyObject( notifyListId );
		AddRefToObject( startLocalId );
		VM_TerminateStack( startLocalId );
	}
}

void VM_TerminateTime( unsigned short bucketId ) {
	unsigned short          entry;
	unsigned short          thread;
	unsigned short          stackChild;

	AddRefToObject( bucketId );

	for ( ;; ) {
		entry = FindNextSibling( bucketId );
		if ( entry == 0 ) {
			break;
		}
		thread = VAR_NAMEOF( entry ) - VAR_NAME_OBJECT_BASE;
		AddRefToObject( thread );

		RemoveObjectVariable( bucketId, thread );

		stackChild = FindVariable( thread, SCR_NAME_STACK );
		if ( stackChild != 0 ) {
			VM_TerminateStackInternal( thread, scrVarNodes[stackChild].u.stackValue );
		} else {
			KillThread( thread );
			RemoveRefToObject( thread );
		}
	}

	RemoveRefToObject( bucketId );
}

void VM_Resume( unsigned short timeId ) {
	unsigned short              id;
	unsigned short              startLocalId;
	unsigned short              stackId;
	unsigned short              localId;
	const VariableStackBuffer  *stackValue;
	VariableValue              *top;
	const unsigned char        *buf;
	const char                 *pos;
	int                         size;

	g_starttime = Scr_ReadTsc();
	AddRefToObject( timeId );

	for ( ;; ) {
		id = FindNextSibling( timeId );
		if ( !id ) {
			break;
		}
		startLocalId = GetVariableKeyObject( id );
		RemoveObjectVariable( timeId, startLocalId );

		stackId = FindVariable( startLocalId, SCR_NAME_STACK );
		stackValue = GetVariableValueAddress( stackId )->u.stackValue;
		RemoveVariable( startLocalId, SCR_NAME_STACK );

		localId = stackValue->localId;
		size = stackValue->size;
		pos = stackValue->pos;
		buf = stackValue->buf;
		top = g_stack;

		while ( size ) {
			size--;
			top++;
			top->type = *buf++;
			top->u.codePosValue = *(const char * const *)buf;
			buf += 4;
			if ( top->type == VAR_CODEPOS ) {
				g_function_pos[g_function_count++] = top->u.codePosValue;
			}
		}
		g_function_pos[g_function_count++] = pos;

		MT_Free( (void *)stackValue, SCR_STACK_BUFFER_SIZE( stackValue->size ) );

		if ( IsFieldObject( GetSelf( localId ) ) ) {
			RemoveRefToObject( VM_Execute( top, pos, localId, startLocalId, g_stack ) );
			RemoveRefToValue( g_stack[1].type, g_stack[1].u );
		} else {
			for ( ;; ) {
				KillThread( localId );
				RemoveRefToObject( localId );

				while ( top->type != VAR_CODEPOS ) {
					RemoveRefToValue( top );
					top--;
				}
				g_function_count--;
				if ( top == g_stack ) {
					break;
				}
				top--;
				localId = top->u.halfword.lo;
				top--;
				continue;
			}
		}
	}

	RemoveRefToObject( timeId );
	ClearVariableValue( g_tempVariable );
}

void VM_Notify( unsigned short objectId, unsigned short name, VariableValue *params ) {
	unsigned short          notifyListId;
	unsigned short          bucket;
	unsigned short          entry;
	unsigned short          thread;
	unsigned short          self;
	unsigned short          pauseBucket;
	unsigned short          stackChild;
	VariableValueInternal  *stackEntry;
	VariableStackBuffer    *buf;
	VariableStackBuffer    *grown;
	VariableValue          *p;
	VariableValue           archived;
	VariableValue           supplied;
	const unsigned char    *pat;
	unsigned char          *out;
	unsigned char           noParams;
	int                     size;
	int                     newCount;
	int                     len;

	notifyListId = FindVariable( objectId, SCR_NAME_NOTIFY_LIST );
	if ( !notifyListId ) {
		return;
	}
	notifyListId = FindObject( notifyListId );

	bucket = FindVariable( notifyListId, name );
	if ( !bucket ) {
		return;
	}
	bucket = FindObject( bucket );
	AddRefToObject( bucket );

	for ( ;; ) {
		entry = FindNextSibling( bucket );
next:
		if ( !entry ) {
			break;
		}
		thread = GetVariableKeyObject( entry );
		self = GetSelf( thread );
		pauseBucket = FindObject( FindObjectVariable( g_pauseArrayId, self ) );

		stackChild = FindVariable( thread, SCR_NAME_STACK );
		if ( !stackChild ) {
			ClearThreadNotifyName( thread );
			AddRefToObject( thread );
			RemoveObjectVariable( bucket, thread );
			if ( !GetArraySize( bucket ) ) {
				RemoveVariable( notifyListId, name );
				if ( !GetArraySize( notifyListId ) ) {
					RemoveVariable( objectId, SCR_NAME_NOTIFY_LIST );
				}
			}
			RemoveObjectVariable( pauseBucket, thread );
			if ( !GetArraySize( pauseBucket ) ) {
				RemoveObjectVariable( g_pauseArrayId, self );
			}
			AddRefToObject( self );
			KillThread( thread );
			RemoveRefToObject( thread );
			VM_Terminate( self );
			RemoveRefToObject( self );
			continue;
		}

		stackEntry = &scrVarNodes[stackChild];
		buf = stackEntry->u.stackValue;

#ifdef SINGLEPLAYER
		if ( buf->pos[-1] == 79 )
#else
		if ( buf->pos[-1] == 78 )
#endif
		{
			size = (signed char)buf->pos[0];
			pat = buf->buf + SCR_STACK_ENTRY_SIZE * ( buf->size - size );

			for ( p = params; size; p-- ) {
				if ( p->type == VAR_CODEPOS ) {
					goto skip;
				}
				size--;
				archived.type = *pat;
				if ( archived.type == VAR_CODEPOS ) {
					break;
				}
				pat++;
				archived.u.intValue = *(const int *)pat;
				pat += 4;
				AddRefToValue( archived.type, archived.u );

				supplied = *p;
				AddRefToValue( supplied.type, supplied.u );

				/* the equality result lands in archived */
				if ( !CheckEquality( &archived, &supplied ) ) {
					RuntimeError( (char *)g_dialog_error_message,
								  buf->pos,
								  (signed char)buf->pos[0] - size + 2,
								  g_error_message );
					g_error_message = NULL;
					g_dialog_error_message = NULL;
					goto skip;
				}
				if ( !archived.u.intValue ) {
					goto skip;
				}
			}
			buf->pos++;
			noParams = 1;
		} else {
			noParams = params->type == VAR_CODEPOS;
		}

		ClearThreadNotifyName( thread );
		RemoveObjectVariable( bucket, thread );
		if ( !GetArraySize( bucket ) ) {
			RemoveVariable( notifyListId, name );
			if ( !GetArraySize( notifyListId ) ) {
				RemoveVariable( objectId, SCR_NAME_NOTIFY_LIST );
			}
		}

		buf->time = g_time;
		GetObjectVariable( GetArray( GetVariable( g_timeArrayId, g_time ) ),
						   thread );

		RemoveObjectVariable( pauseBucket, thread );
		if ( !GetArraySize( pauseBucket ) ) {
			RemoveObjectVariable( g_pauseArrayId, self );
		}

		if ( !noParams ) {
			size = buf->size;
			p = params;
			newCount = size;
			do {
				newCount++;
				p--;
			} while ( p->type != VAR_CODEPOS );

			len = SCR_STACK_ENTRY_SIZE * size;
			if ( !MT_Realloc( len + SCR_STACK_HEADER_SIZE,
							  SCR_STACK_BUFFER_SIZE( newCount ) ) ) {
				grown = (VariableStackBuffer *)MT_Alloc( SCR_STACK_BUFFER_SIZE( newCount ),
														 SCR_STACK_MT_TYPE );
				grown->time    = buf->time;
				grown->pos = buf->pos;
				grown->localId  = buf->localId;
				Com_Memcpy( grown->buf, buf->buf, len );
				MT_Free( buf, len + SCR_STACK_HEADER_SIZE );
				buf = grown;
				stackEntry->u.stackValue = buf;
			}
			buf->size = (unsigned short)newCount;

			out = buf->buf + len;
			newCount -= size;
			do {
				p++;
				AddRefToValue( p->type, p->u );
				*out = (unsigned char)p->type;
				out++;
				*(VariableUnion *)out = p->u;
				out += 4;
			} while ( --newCount );
		}
		continue;
skip:
		entry = FindNextSibling( entry );
		goto next;
	}

	RemoveRefToObject( bucket );
}

void Scr_NotifyId( unsigned short id, unsigned short name, unsigned int paramCount ) {
	VariableValue  *base;
	int             savedType;
	int             savedIn;

	while ( g_outparamcount ) { RemoveRefToValue( g_top->type, g_top->u ); --g_top; --g_outparamcount; }

	base    = g_top - paramCount;
	savedIn = g_inparamcount - (int)paramCount;

	savedType  = base->type;
	base->type = VAR_CODEPOS;
	g_inparamcount = 0;

	VM_Notify( id, name, g_top );

	base->type = savedType;
	while ( g_top != base ) {
		RemoveRefToValue( g_top->type, g_top->u );
		g_top--;
	}
	g_inparamcount = savedIn;
}

void Scr_NotifyNum( int entnum, int classnum, unsigned short name,
					unsigned int paramCount ) {
	VariableValue  *base;
	unsigned short  id;
	int             savedType;
	int             savedIn;

	while ( g_outparamcount ) { RemoveRefToValue( g_top->type, g_top->u ); --g_top; --g_outparamcount; }

	base    = g_top - paramCount;
	savedIn = g_inparamcount - (int)paramCount;

	id = FindEntityId( entnum, classnum );
	if ( id != 0 ) {
		savedType  = base->type;
		base->type = VAR_CODEPOS;
		g_inparamcount = 0;
		VM_Notify( id, name, g_top );
		base->type = savedType;
	}

	while ( g_top != base ) {
		RemoveRefToValue( g_top->type, g_top->u );
		g_top--;
	}
	g_inparamcount = savedIn;
}

void VM_SetTime( void ) {
	unsigned short child;

	if ( g_timeArrayId == 0 ) {
		return;
	}
	child = FindVariable( g_timeArrayId, g_time );
	if ( child == 0 ) {
		return;
	}
	VM_Resume( scrVarNodes[child].u.halfword.lo );
	SafeRemoveVariable( g_timeArrayId, g_time );
}

void Scr_RunCurrentThreads( void ) {
	VM_SetTime();
}

void Scr_SetTime( int time ) {
	unsigned short child;
	time &= 0xFFFFFF;
	if ( (int)((unsigned int)time-g_time)>0 ) {
		do {
			if ( g_timeArrayId != 0 ) {
				child=FindVariable( g_timeArrayId, g_time );
				if ( child != 0 ) {
					VM_Resume( scrVarNodes[child].u.halfword.lo );
					SafeRemoveVariable( g_timeArrayId, g_time );
				}
			}
			++g_time;
			g_time &= 0xFFFFFF;
		} while ( g_time != (unsigned int)time );
	} else g_time=(unsigned int)time;
}

#ifdef SINGLEPLAYER
void Scr_ResetTimeout( void ) {
	g_starttime = Scr_ReadTsc();
}
#else
/*
=================
Scr_ResetTimeout

reads the time stamp counter straight into g_starttime
=================
*/
void Scr_ResetTimeout( void ) {
	__asm push  edx
	__asm _emit 0x0F
	__asm _emit 0x31
	__asm pop   edx
	__asm mov   g_starttime, eax
}
#endif

typedef enum {
	OP_End,
	OP_Return,
	OP_GetUndefined,
	OP_GetInteger,
	OP_GetFloat,
	OP_GetString,
	OP_GetIString,
	OP_GetSelfObject,
	OP_GetLevelObject,
	OP_GetAnimObject,
	OP_GetSelf,
	OP_GetLevel,
	OP_GetGame,
	OP_GetAnim,
	OP_GetAnimation,
	OP_GetGameRef,
	OP_GetFunction,
	OP_GetLocal,
	OP_SetLocalRef,
	OP_ClearLocal,
	OP_EvalArray,
	OP_EvalArrayRef,
#ifdef SINGLEPLAYER
	OP_EvalArrayRefNoCreate,
#endif
	OP_ClearArray,
	OP_EmptyArray,
	OP_GetField,
	OP_SetFieldRef,
	OP_ClearField,
	OP_StoreTemp,
	OP_SetLocal,
	OP_SetLocalAndClear,
	OP_ClearParams,
	OP_CheckClearParams,
	OP_StoreRef,
	OP_CallBuiltin,
	OP_CallBuiltinMethod,
	OP_Wait,
	OP_ThreadMarker,
	OP_CallFunction,
	OP_CallPointer,
	OP_MethodCallFunction,
	OP_MethodCallPointer,
	OP_ThreadCallFunction,
	OP_ThreadCallPointer,
	OP_MethodThreadCallFunction,
	OP_MethodThreadCallPointer,
	OP_DecTop,
	OP_CastFieldObject,
	OP_CastBool,
	OP_CastInt,
	OP_CastFloat,
	OP_CastString,
	OP_BoolNot,
	OP_BitNot,
	OP_JumpOnFalse,
	OP_JumpOnTrueBack,
	OP_JumpOnFalseExpr,
	OP_JumpOnTrueExpr,
	OP_Jump,
	OP_JumpBack,
	OP_Inc,
	OP_Dec,
	OP_BitOr,
	OP_BitXor,
	OP_BitAnd,
	OP_Equality,
	OP_Inequality,
	OP_Less,
	OP_Greater,
	OP_LessEqual,
	OP_GreaterEqual,
	OP_ShiftLeft,
	OP_ShiftRight,
	OP_Plus,
	OP_Minus,
	OP_Multiply,
	OP_Divide,
	OP_Modulus,
	OP_SizeOf,
	OP_WaitTillMatch,
	OP_WaitTill,
	OP_Notify,
	OP_EndOn,
	OP_VoidCodePos,
	OP_Switch,
	OP_EndSwitch,
	OP_Vector,
	OP_NOP,
	OP_DevBlockBegin,
	OP_DevBlockEnd
} scrOpcode_t;

typedef void ( *scrBuiltinFunc_t )( void );
typedef void ( *scrBuiltinMethod_t )( int entnum );

#define SCR_OPERAND_CODEPOS     4
#define SCR_OPERAND_CALL        8
#define SCR_OPERAND_POINTERCALL 4
#define SCR_SWITCH_ENTRY        8

/* release the builtin's parameters, through g_top */
#define VM_RELEASE_IN_PARAMS() \
	while ( g_outparamcount ) { \
		RemoveRefToValue( g_top ); \
		g_top--; \
		g_outparamcount--; }

#if defined( SINGLEPLAYER ) || _MSC_VER > 1300
#define VM_FUNC_COUNT   g_function_count
#else
#define VM_FUNC_COUNT   ( *(int *)( g_int_opcode + 44 ) )
#endif

#define VM_STACK_OVERFLOW_MESSAGE   "script stack overflow (too many embedded function calls)"

/*
=================
VM_Execute

Runs a thread until it ends or waits.  A script error is caught below the opcodes,
where the operands of the one that failed are released before the error is
reported.  Scr_Error never returns, so the cases that end in one run on into the
next.
=================
*/
static unsigned short VM_Execute( VariableValue *top, const char *codePos,
								  unsigned short thread, unsigned short currentObject,
								  VariableValue *stackBase ) {
	int             devDepth = 0;
	char            opcode;
	unsigned short  fieldValueId;
	int             caseCount;
	VariableValue               tempValue;
	VariableValue              *startTop;
	const char                 *target;
	unsigned short              id;
	unsigned int                caseValue;
	int                         count;
	unsigned short              stringValue;
	float                      *vec;
	float                       waitTime;

	for ( ;; ) {
		try {
	next_opcode:
		opcode = *codePos++;

	interrupt_return:
		switch ( opcode ) {
		case OP_End:
			KillThread( thread );
			while ( top->type != VAR_CODEPOS ) {
				RemoveRefToValue( top );
				top--;
			}
			VM_FUNC_COUNT--;
			if ( top == stackBase ) {
				stackBase[1].type = VAR_UNDEFINED;
				return thread;
			}
			RemoveRefToObject( thread );
			codePos = top->u.codePosValue;
			top--;
			thread = top->u.halfword.lo;
			top->type = VAR_UNDEFINED;
			/* a caller whose self is no longer a field object is killed, and so is
			   every frame below it down to stackBase */
			if ( !IsFieldObject( GetSelf( thread ) ) ) {
				goto thread_end;
			}
			goto next_opcode;

		case OP_Return:
			KillThread( thread );
			tempValue = *top;
#ifdef SINGLEPLAYER
			while ( ( --top )->type != VAR_CODEPOS ) {
				RemoveRefToValue( top );
			}
#else
			top--;
			while ( top->type != VAR_CODEPOS ) {
				RemoveRefToValue( top );
				top--;
			}
#endif
			VM_FUNC_COUNT--;
			if ( top == stackBase ) {
#ifdef SINGLEPLAYER
				stackBase[1] = tempValue;
				return thread;
#else
				goto return_value;
#endif
			}
			RemoveRefToObject( thread );
			codePos = top->u.codePosValue;
			top--;
			thread = top->u.halfword.lo;
			*top = tempValue;
			if ( IsFieldObject( GetSelf( thread ) ) ) {
				goto next_opcode;
			}
			goto thread_end;

		case OP_GetUndefined:
			top++;
			top->type = VAR_UNDEFINED;
			goto next_opcode;

		case OP_GetInteger:
			top++;
			top->type = VAR_INTEGER;
			top->u.intValue = *(const int *)codePos;
			codePos += 4;
			goto next_opcode;

		case OP_GetFloat:
			top++;
			top->type = VAR_FLOAT;
			top->u.intValue = *(const int *)codePos;
			codePos += 4;
			goto next_opcode;

		case OP_GetString:
			top++;
			top->type = VAR_STRING;
			top->u.stringValue = *(const unsigned short *)codePos;
			SL_AddRefToString( top->u.stringValue );
			codePos += 2;
			goto next_opcode;

		case OP_GetIString:
			top++;
			top->type = VAR_ISTRING;
			top->u.stringValue = *(const unsigned short *)codePos;
			SL_AddRefToString( top->u.stringValue );
			codePos += 2;
			goto next_opcode;

		case OP_GetSelfObject:
			fieldValueId = GetSelf( thread );
			goto next_opcode;

		case OP_GetLevelObject:
			fieldValueId = g_levelId;
			goto next_opcode;

		case OP_GetAnimObject:
			fieldValueId = g_animId;
			goto next_opcode;

		case OP_GetSelf:
			top++;
			top->type = VAR_OBJECT;
			top->u.halfword.lo = GetSelf( thread );
			AddRefToObject( top->u.halfword.lo );
			goto next_opcode;

		case OP_GetLevel:
			top++;
			top->type = VAR_OBJECT;
			top->u.halfword.lo = g_levelId;
			AddRefToObject( g_levelId );
			goto next_opcode;

		case OP_GetGame:
			top++;
			GetVariableValue( g_gameId, top );
			AddRefToValue( top->type, top->u );
			goto next_opcode;

		case OP_GetAnim:
			top++;
			top->type = VAR_OBJECT;
			top->u.halfword.lo = g_animId;
			AddRefToObject( g_animId );
			goto next_opcode;

		case OP_GetAnimation:
			top++;
			top->type = VAR_ANIMATION;
			top->u.intValue = *(const int *)codePos;
			codePos += 4;
			goto next_opcode;

		case OP_GetGameRef:
			fieldValueId = g_gameId;
			goto next_opcode;

		case OP_GetFunction:
			top++;
			top->type = VAR_FUNCTION;
			top->u.intValue = *(const int *)codePos;
			codePos += 4;
			goto next_opcode;

		case OP_GetLocal:
			top++;
			GetVariableValue( GetVariable( thread, *(const unsigned short *)codePos ), top );
			AddRefToValue( top->type, top->u );
			codePos += 2;
			goto next_opcode;

		case OP_SetLocalRef:
			fieldValueId = GetVariable( thread, *(const unsigned short *)codePos );
			codePos += 2;
			goto next_opcode;

		case OP_ClearLocal:
			SafeRemoveVariable( thread, *(const unsigned short *)codePos );
			codePos += 2;
			goto next_opcode;

		case OP_EvalArray:
			/* pop first, the error handler expects top on the index */
			top--;
			EvalArray( top, top + 1 );
			goto next_opcode;

		case OP_EvalArrayRef:
			fieldValueId = EvalArrayRef( fieldValueId, top );
			top--;
			goto next_opcode;

#ifdef SINGLEPLAYER
		case OP_EvalArrayRefNoCreate:
			fieldValueId = Scr_EvalArrayIndex( fieldValueId, top );
			top--;
			goto next_opcode;
#endif
		case OP_ClearArray:
			ClearArray( fieldValueId, top );
			top--;
			goto next_opcode;

		case OP_EmptyArray:
			top++;
#ifdef SINGLEPLAYER
			top->type = VAR_OBJECT;
			top->u.halfword.lo = Scr_AllocArray();
#else
			GetEmptyArray( top );
#endif
			goto next_opcode;

		case OP_GetField:
			/* push first, the error handler steps over the name */
			top++;
			GetVariableFieldValue( GetVariableField( fieldValueId, *(const unsigned short *)codePos ), top );
			codePos += 2;
			goto next_opcode;

		case OP_SetFieldRef:
			fieldValueId = GetVariableField( fieldValueId, *(const unsigned short *)codePos );
			codePos += 2;
			goto next_opcode;

		case OP_ClearField:
			ClearVariableField( fieldValueId, *(const unsigned short *)codePos );
			codePos += 2;
			goto next_opcode;

		case OP_StoreTemp:
			fieldValueId = g_tempVariable;
			SetVariableValue( g_tempVariable, top );
			top--;
			goto next_opcode;

		case OP_SetLocal:
			if ( top->type != VAR_CODEPOS ) {
				SetVariableFieldValue( GetVariable( thread, *(const unsigned short *)codePos ), top );
				top--;
			}
			codePos += 2;
			goto next_opcode;

		case OP_SetLocalAndClear:
			if ( top->type != VAR_CODEPOS ) {
				SetVariableFieldValue( GetVariable( thread, *(const unsigned short *)codePos ), top );
				top--;
			} else {
				SafeRemoveVariable( thread, *(const unsigned short *)codePos );
			}
			codePos += 2;
			goto next_opcode;

		case OP_ClearParams:
			while ( top->type != VAR_CODEPOS ) {
				RemoveRefToValue( top );
				top--;
			}
			goto next_opcode;

		case OP_CheckClearParams:
			if ( top->type == VAR_CODEPOS ) {
				goto next_opcode;
			}
			Scr_Error( "function called with too many parameters" );

		case OP_StoreRef:
			SetVariableFieldValue( fieldValueId, top );
			top--;
			goto next_opcode;

		case OP_CallBuiltin:
			/* the error handler steps over the pointer */
			g_outparamcount = *(const unsigned char *)codePos;
			codePos++;
			g_top = top;
			( *(const scrBuiltinFunc_t *)codePos )();
			codePos += sizeof( scrBuiltinFunc_t );
			top = g_top;
			if ( g_outparamcount ) {
				count = g_outparamcount;
				g_outparamcount = 0;
				g_top -= count;
				do {
					RemoveRefToValue( top );
					top--;
				} while ( --count );
			}
#ifdef SINGLEPLAYER
			goto builtin_return;
#else
			if ( g_inparamcount ) {
				g_inparamcount = 0;
			} else {
				top++;
				top->type = VAR_UNDEFINED;
			}
			goto next_opcode;
#endif

		case OP_CallBuiltinMethod:
			/* the error handler steps over the pointer */
			g_outparamcount = *(const unsigned char *)codePos;
			codePos++;
			g_top = top - 1;
			if ( top->type == VAR_OBJECT ) {
				fieldValueId = top->u.halfword.lo;
				if ( VAR_TYPEOF( fieldValueId ) == VAR_ENTITY ) {
					caseCount = GetEntnum( fieldValueId );
					RemoveRefToObject( fieldValueId );
					( *(const scrBuiltinMethod_t *)codePos )( caseCount );
					codePos += sizeof( scrBuiltinMethod_t );
					top = g_top;
					if ( g_outparamcount ) {
						count = g_outparamcount;
						g_outparamcount = 0;
						g_top -= count;
						do {
							RemoveRefToValue( top );
							top--;
						} while ( --count );
					}
#ifdef SINGLEPLAYER
builtin_return:
#endif
					if ( g_inparamcount ) {
						g_inparamcount = 0;
					} else {
						top++;
						top->type = VAR_UNDEFINED;
					}
					goto next_opcode;
				}
				caseCount = VAR_TYPEOF( fieldValueId );
				RemoveRefToObject( fieldValueId );
				g_error_index = -1;
				Scr_Error( va( "%s is not an entity", var_typename[caseCount] ) );
			}
			caseCount = top->type;
			RemoveRefToValue( top );
			g_error_index = -1;
			Scr_Error( va( "%s is not an entity", var_typename[caseCount] ) );

		case OP_Wait:
			if ( devDepth ) {
				Scr_Error( "wait not allowed in /# ... #/ comment (call as a thread to fix)" );
			}
			if ( CastFloat( top ) ) {
				waitTime = top->u.floatValue;
				if ( waitTime >= 0.0f ) {
					if ( waitTime < (float)SCR_MAX_WAIT_SECONDS ) {
						caseCount = FastRound( waitTime * SCR_WAIT_SCALE );
						caseCount = ( caseCount + g_time ) & SCR_TIME_MASK;
						GetObjectVariable( GetArray( GetVariable( g_timeArrayId, caseCount ) ),
												currentObject );
						top--;
						VM_ArchiveStack( top - stackBase, codePos, thread, currentObject, stackBase, caseCount );
						stackBase[1].type = VAR_UNDEFINED;
						return currentObject;
					}
					Scr_Error( va( "wait of %.0f seconds is too long", waitTime ) );
				}
				Scr_Error( va( "negative wait of %g is not allowed", waitTime ) );
			}
			Scr_Error();

		case OP_ThreadMarker:
			top++;
			AddRefToObject( thread );
			top->type = VAR_OBJECT;
			top->u.halfword.lo = thread;
			top++;
			top->type = VAR_UNDEFINED;
			goto next_opcode;

		case OP_CallFunction:
			RemoveRefToObject( thread );
			if ( g_function_count < SCR_VM_MAX_CALL_DEPTH ) {
				g_function_pos[ g_function_count++ ] = codePos;
				fieldValueId = GetSelf( thread );
				AddRefToObject( fieldValueId );
				thread = AllocThread( fieldValueId );
				( top - *(const int *)( codePos + 4 ) )->type = VAR_CODEPOS;
				( top - *(const int *)( codePos + 4 ) )->u.codePosValue = codePos + 8;
				codePos = *(const char * const *)codePos;
				goto next_opcode;
			}
			Scr_Error( VM_STACK_OVERFLOW_MESSAGE );

		case OP_CallPointer:
			RemoveRefToObject( thread );
			if ( top->type == VAR_FUNCTION ) {
				if ( g_function_count < SCR_VM_MAX_CALL_DEPTH ) {
					g_function_pos[ g_function_count ] = codePos;
					target = top->u.codePosValue;
					g_function_count++;
					top--;
					fieldValueId = GetSelf( thread );
					AddRefToObject( fieldValueId );
					thread = AllocThread( fieldValueId );
					( top - *(const int *)codePos )->type = VAR_CODEPOS;
					( top - *(const int *)codePos )->u.codePosValue = codePos + 4;
					codePos = target;
					goto next_opcode;
				}
				g_error_index = 1;
				Scr_Error( VM_STACK_OVERFLOW_MESSAGE );
			}
			Scr_Error( va( "%s is not a function pointer", var_typename[top->type] ) );

		case OP_MethodCallFunction:
			RemoveRefToObject( thread );
			if ( top->type == VAR_OBJECT ) {
				if ( IsFieldObject( top->u.halfword.lo ) ) {
					if ( g_function_count < SCR_VM_MAX_CALL_DEPTH ) {
						g_function_pos[ g_function_count++ ] = codePos;
						thread = AllocThread( top->u.halfword.lo );
						top--;
						( top - *(const int *)( codePos + 4 ) )->type = VAR_CODEPOS;
						( top - *(const int *)( codePos + 4 ) )->u.codePosValue = codePos + 8;
						codePos = *(const char * const *)codePos;
						goto next_opcode;
					}
					Scr_Error( VM_STACK_OVERFLOW_MESSAGE );
				}
				g_error_index = 1;
				Scr_Error( va( "%s is not an object", var_typename[ VAR_TYPEOF( top->u.halfword.lo ) ] ) );
			}
			Scr_Error( va( "%s is not an object", var_typename[top->type] ) );

		case OP_MethodCallPointer:
			RemoveRefToObject( thread );
			if ( top->type == VAR_FUNCTION ) {
				target = top->u.codePosValue;
				top--;
				if ( top->type == VAR_OBJECT ) {
					if ( IsFieldObject( top->u.halfword.lo ) ) {
						if ( g_function_count < SCR_VM_MAX_CALL_DEPTH ) {
							g_function_pos[ g_function_count++ ] = codePos;
							thread = AllocThread( top->u.halfword.lo );
							top--;
							( top - *(const int *)codePos )->type = VAR_CODEPOS;
							( top - *(const int *)codePos )->u.codePosValue = codePos + 4;
							codePos = target;
							goto next_opcode;
						}
						g_error_index = 1;
						Scr_Error( VM_STACK_OVERFLOW_MESSAGE );
					}
					g_error_index = 2;
					Scr_Error( va( "%s is not an object", var_typename[ VAR_TYPEOF( top->u.halfword.lo ) ] ) );
				}
				g_error_index = 2;
				Scr_Error( va( "%s is not an object", var_typename[top->type] ) );
			}
			RemoveRefToValue( top );
			top--;
			Scr_Error( va( "%s is not a function pointer", var_typename[top[1].type] ) );

		case OP_ThreadCallFunction:
			if ( g_function_count < SCR_VM_MAX_CALL_DEPTH ) {
				g_function_pos[ g_function_count++ ] = codePos;
				fieldValueId = GetSelf( thread );
				AddRefToObject( fieldValueId );
				fieldValueId = AllocThread( fieldValueId );
				startTop = top - *(const int *)( codePos + 4 );
				caseCount = startTop->type;
				startTop->type = VAR_CODEPOS;
				id = VM_Execute( top, *(const char * const *)codePos, fieldValueId, fieldValueId, startTop );
				RemoveRefToObject( id );
				startTop->type = caseCount;
				top = startTop + 1;
				codePos += 8;
				goto next_opcode;
			}
			g_error_index = 1;
			Scr_Error( VM_STACK_OVERFLOW_MESSAGE );

		case OP_ThreadCallPointer:
			if ( top->type == VAR_FUNCTION ) {
				if ( g_function_count < SCR_VM_MAX_CALL_DEPTH ) {
					g_function_pos[ g_function_count++ ] = codePos;
					target = top->u.codePosValue;
					top--;
					fieldValueId = GetSelf( thread );
					AddRefToObject( fieldValueId );
					fieldValueId = AllocThread( fieldValueId );
					startTop = top - *(const int *)codePos;
					caseCount = startTop->type;
					startTop->type = VAR_CODEPOS;
					id = VM_Execute( top, target, fieldValueId, fieldValueId, startTop );
					RemoveRefToObject( id );
					startTop->type = caseCount;
					top = startTop + 1;
					codePos += 4;
					goto next_opcode;
				}
				g_error_index = 1;
				Scr_Error( VM_STACK_OVERFLOW_MESSAGE );
			}
			Scr_Error( va( "%s is not a function pointer", var_typename[top->type] ) );

		case OP_MethodThreadCallFunction:
			if ( top->type == VAR_OBJECT ) {
				if ( IsFieldObject( top->u.halfword.lo ) ) {
					if ( g_function_count < SCR_VM_MAX_CALL_DEPTH ) {
						g_function_pos[ g_function_count++ ] = codePos;
						fieldValueId = AllocThread( top->u.halfword.lo );
						top--;
						startTop = top - *(const int *)( codePos + 4 );
						caseCount = startTop->type;
						startTop->type = VAR_CODEPOS;
						id = VM_Execute( top, *(const char * const *)codePos, fieldValueId, fieldValueId, startTop );
						RemoveRefToObject( id );
						startTop->type = caseCount;
						top = startTop + 1;
						codePos += 8;
						goto next_opcode;
					}
					g_error_index = 1;
					Scr_Error( VM_STACK_OVERFLOW_MESSAGE );
				}
				g_error_index = 2;
				Scr_Error( va( "%s is not an object", var_typename[ VAR_TYPEOF( top->u.halfword.lo ) ] ) );
			}
			g_error_index = 2;
			Scr_Error( va( "%s is not an object", var_typename[top->type] ) );

		case OP_MethodThreadCallPointer:
			if ( top->type == VAR_FUNCTION ) {
				target = top->u.codePosValue;
				top--;
				if ( top->type == VAR_OBJECT ) {
					if ( IsFieldObject( top->u.halfword.lo ) ) {
						if ( g_function_count < SCR_VM_MAX_CALL_DEPTH ) {
							g_function_pos[ g_function_count++ ] = codePos;
							fieldValueId = AllocThread( top->u.halfword.lo );
							top--;
							startTop = top - *(const int *)codePos;
							caseCount = startTop->type;
							startTop->type = VAR_CODEPOS;
							id = VM_Execute( top, target, fieldValueId, fieldValueId, startTop );
							RemoveRefToObject( id );
							startTop->type = caseCount;
							top = startTop + 1;
							codePos += 4;
							goto next_opcode;
						}
						g_error_index = 1;
						Scr_Error( VM_STACK_OVERFLOW_MESSAGE );
					}
					g_error_index = 2;
					Scr_Error( va( "%s is not an object", var_typename[ VAR_TYPEOF( top->u.halfword.lo ) ] ) );
				}
				g_error_index = 2;
				Scr_Error( va( "%s is not an object", var_typename[top->type] ) );
			}
			RemoveRefToValue( top );
			top--;
			Scr_Error( va( "%s is not a function pointer", var_typename[top[1].type] ) );

		case OP_DecTop:
			RemoveRefToValue( top );
			top--;
			goto next_opcode;

		case OP_CastFieldObject:
			fieldValueId = CastFieldObject( top );
			top--;
			goto next_opcode;

		case OP_CastBool:
			if ( top->type == VAR_INTEGER ) {
				top->u.intValue = top->u.intValue != 0;
				goto next_opcode;
			}
			if ( CastBool( top ) ) {
				goto next_opcode;
			}
			Scr_Error();

		case OP_CastInt:
			if ( CastInt( top ) ) {
				goto next_opcode;
			}
			Scr_Error();

		case OP_CastFloat:
			if ( CastFloat( top ) ) {
				goto next_opcode;
			}
			Scr_Error();

		case OP_CastString:
			if ( CastString( top ) ) {
				goto next_opcode;
			}
			Scr_Error();

		case OP_BoolNot:
			if ( top->type == VAR_INTEGER || CastBool( top ) ) {
				top->u.intValue = top->u.intValue == 0;
				goto next_opcode;
			}
			Scr_Error();

		case OP_BitNot:
			if ( top->type == VAR_INTEGER ) {
				top->u.intValue = ~top->u.intValue;
				goto next_opcode;
			}
			Scr_Error( va( "~ cannot be applied to \"%s\"", var_typename[top->type] ) );

		case OP_JumpOnFalse:
			if ( top->type == VAR_INTEGER || CastBool( top ) ) {
				if ( !top->u.intValue ) {
					codePos += *(const int *)codePos;
				}
				codePos += 4;
				top--;
				goto next_opcode;
			}
			Scr_Error();

		case OP_JumpOnTrueBack:
			if ( top->type == VAR_INTEGER || CastBool( top ) ) {
				if ( top->u.intValue ) {
					top--;
					goto jump_back;
				}
				codePos += 4;
				top--;
				goto next_opcode;
			}
			g_error_index = 1;
			Scr_Error();

		case OP_JumpOnFalseExpr:
			if ( top->type == VAR_INTEGER || CastBool( top ) ) {
				if ( !top->u.intValue ) {
					codePos += *(const int *)codePos;
				} else {
					top--;
				}
				codePos += 4;
				goto next_opcode;
			}
			Scr_Error();

		case OP_JumpOnTrueExpr:
			if ( top->type == VAR_INTEGER || CastBool( top ) ) {
				if ( top->u.intValue ) {
					codePos += *(const int *)codePos;
				} else {
					top--;
				}
				codePos += 4;
				goto next_opcode;
			}
			Scr_Error();

		case OP_Jump:
			codePos += *(const int *)codePos;
			goto next_opcode;

		case OP_JumpBack:
		jump_back:
			if ( (int)( Scr_ReadTsc() - g_starttime ) >= 0 ) {
				codePos += *(const int *)codePos;
				goto next_opcode;
			}
			if ( g_loading ) {
#ifdef SINGLEPLAYER
				Com_Printf( "WARNING: potential infinite loop in script.\n" );
				Scr_PrintPrevCodePos( codePos, 0 );
#else
				Com_Printf( "script runtime warning: potential infinite loop in script.\n" );
				Scr_PrintPrevCodePos( PRINT_MSG_DEFAULT, codePos, 0 );
#endif
				codePos += *(const int *)codePos;
				g_starttime = Scr_ReadTsc();
				goto next_opcode;
			}
#ifdef SINGLEPLAYER
			if ( !SCR_DEVELOPER )
#else
			if ( !scr_abort_on_error )
#endif
			{
#ifdef SINGLEPLAYER
				Com_Printf( "ERROR: potential infinite loop in script - killing thread.\n" );
				Scr_PrintPrevCodePos( codePos, 0 );
#else
				Com_Printf( "script runtime error: potential infinite loop in script - killing thread.\n" );
				Scr_PrintPrevCodePos( PRINT_MSG_DEFAULT, codePos, 0 );
#endif
				g_starttime = Scr_ReadTsc();

		thread_end:
				/* kill every frame down to stackBase.  OP_End and OP_Return come here
				   too when the caller's self is dead */
				for ( ;; ) {
					KillThread( thread );
					while ( top->type != VAR_CODEPOS ) {
						RemoveRefToValue( top );
						top--;
					}
					g_function_count--;
					if ( top == stackBase ) {
						stackBase[1].type = VAR_UNDEFINED;
						return thread;
					}
					RemoveRefToObject( thread );
					codePos = top->u.codePosValue;
					top--;
					thread = top->u.halfword.lo;
					top->type = VAR_UNDEFINED;
					continue;
				}
			}
			Scr_TerminalError( "potential infinite loop in script" );

		case OP_Inc:
			top++;
			GetVariableFieldValue( fieldValueId, top );
			if ( top->type == VAR_INTEGER ) {
				top->u.intValue++;
				goto next_opcode;
			}
			Scr_Error( va( "++ must be applied to an int (applied to %s)", var_typename[top->type] ) );

		case OP_Dec:
			top++;
			GetVariableFieldValue( fieldValueId, top );
			if ( top->type == VAR_INTEGER ) {
				top->u.intValue--;
				goto next_opcode;
			}
			Scr_Error( va( "-- must be applied to an int (applied to %s)", var_typename[top->type] ) );

		case OP_BitOr:
			top--;
			CastWeakerStackPair( top );
			if ( top->type == VAR_INTEGER ) {
				top->u.intValue |= top[1].u.intValue;
				goto next_opcode;
			}
			goto unmatching_types;

		case OP_BitXor:
			top--;
			CastWeakerStackPair( top );
			if ( top->type == VAR_INTEGER ) {
				top->u.intValue ^= top[1].u.intValue;
				goto next_opcode;
			}
			goto unmatching_types;

		case OP_BitAnd:
			top--;
			CastWeakerStackPair( top );
			if ( top->type == VAR_INTEGER ) {
				top->u.intValue &= top[1].u.intValue;
				goto next_opcode;
			}
			goto unmatching_types;

		case OP_Equality:
			top--;
			if ( CheckEquality( top, top + 1 ) ) {
				goto next_opcode;
			}
			Scr_Error();

		case OP_Inequality:
			top--;
			if ( CastWeakerStackPair( top ) ) {
				switch ( top->type ) {
				case VAR_UNDEFINED:
					top->type = VAR_INTEGER;
					top->u.intValue = 0;
					goto next_opcode;
				case VAR_INTEGER:
					top->u.intValue = top->u.intValue != top[1].u.intValue;
					goto next_opcode;
				case VAR_FLOAT:
					top->type = VAR_INTEGER;
					top->u.intValue = CM_Q_fabs( top->u.floatValue - top[1].u.floatValue ) >= SCR_FLOAT_EQ_EPSILON;
					goto next_opcode;
				case VAR_STRING:
				case VAR_ISTRING:
					caseCount = top->u.stringValue != top[1].u.stringValue;
					top->type = VAR_INTEGER;
					SL_RemoveRefToString( top->u.stringValue );
					SL_RemoveRefToString( top[1].u.stringValue );
					top->u.intValue = caseCount;
					goto next_opcode;
				case VAR_VECTOR:
					top->type = VAR_INTEGER;
					caseCount = top->u.vectorValue[0] != top[1].u.vectorValue[0]
							 || top->u.vectorValue[1] != top[1].u.vectorValue[1]
							 || top->u.vectorValue[2] != top[1].u.vectorValue[2];
					RemoveRefToVector( top->u.vectorValue );
					RemoveRefToVector( top[1].u.vectorValue );
					top->u.intValue = caseCount;
					goto next_opcode;
				case VAR_OBJECT:
					caseCount = top->u.halfword.lo != top[1].u.halfword.lo;
					top->type = VAR_INTEGER;
					RemoveRefToObject( top->u.halfword.lo );
					RemoveRefToObject( top[1].u.halfword.lo );
					top->u.intValue = caseCount;
					goto next_opcode;
				case VAR_ANIMATION:
					top->type = VAR_INTEGER;
					top->u.intValue = top->u.intValue != top[1].u.intValue;
					goto next_opcode;
				default:
					goto unmatching_types;
				}
			}
			goto unmatching_types;

		case OP_Less:
			top--;
			CastWeakerStackPair( top );
			switch ( top->type ) {
			case VAR_INTEGER:
				top->u.intValue = top->u.intValue < top[1].u.intValue;
				goto next_opcode;
			case VAR_FLOAT:
				top->type = VAR_INTEGER;
				top->u.intValue = top->u.floatValue < top[1].u.floatValue;
				goto next_opcode;
			default:
				goto unmatching_types;
			}

		case OP_Greater:
			top--;
			CastWeakerStackPair( top );
			switch ( top->type ) {
			case VAR_INTEGER:
				top->u.intValue = top->u.intValue > top[1].u.intValue;
				goto next_opcode;
			case VAR_FLOAT:
				top->type = VAR_INTEGER;
				top->u.intValue = top->u.floatValue > top[1].u.floatValue;
				goto next_opcode;
			default:
				goto unmatching_types;
			}

		case OP_LessEqual:
			top--;
			CastWeakerStackPair( top );
			switch ( top->type ) {
			case VAR_INTEGER:
				top->u.intValue = top->u.intValue <= top[1].u.intValue;
				goto next_opcode;
			case VAR_FLOAT:
				top->type = VAR_INTEGER;
				top->u.intValue = top->u.floatValue <= top[1].u.floatValue;
				goto next_opcode;
			default:
				goto unmatching_types;
			}

		case OP_GreaterEqual:
			top--;
			CastWeakerStackPair( top );
			switch ( top->type ) {
			case VAR_INTEGER:
				top->u.intValue = top->u.intValue >= top[1].u.intValue;
				goto next_opcode;
			case VAR_FLOAT:
				top->type = VAR_INTEGER;
				top->u.intValue = top->u.floatValue >= top[1].u.floatValue;
				goto next_opcode;
			default:
				goto unmatching_types;
			}

		case OP_ShiftLeft:
			top--;
			CastWeakerStackPair( top );
			if ( top->type == VAR_INTEGER ) {
				top->u.intValue <<= top[1].u.intValue;
				goto next_opcode;
			}
			goto unmatching_types;

		case OP_ShiftRight:
			top--;
			CastWeakerStackPair( top );
			if ( top->type == VAR_INTEGER ) {
				top->u.intValue >>= top[1].u.intValue;
				goto next_opcode;
			}
			goto unmatching_types;

		case OP_Plus:
			top--;
			CastWeakerStackPair( top );
			switch ( top->type ) {
			case VAR_INTEGER:
				top->u.intValue += top[1].u.intValue;
				goto next_opcode;
			case VAR_FLOAT:
				top->u.floatValue += top[1].u.floatValue;
				goto next_opcode;
			case VAR_STRING:
				stringValue = VM_ConcatenateStrings( top );
				SL_RemoveRefToString( top->u.stringValue );
				SL_RemoveRefToString( top[1].u.stringValue );
				top->u.stringValue = stringValue;
				goto next_opcode;
			case VAR_VECTOR:
				vec = AllocVector();
				vec[0] = top->u.vectorValue[0] + top[1].u.vectorValue[0];
				vec[1] = top->u.vectorValue[1] + top[1].u.vectorValue[1];
				vec[2] = top->u.vectorValue[2] + top[1].u.vectorValue[2];
				RemoveRefToVector( top->u.vectorValue );
				RemoveRefToVector( top[1].u.vectorValue );
				top->u.vectorValue = vec;
				goto next_opcode;
			default:
				goto unmatching_types;
			}

		case OP_Minus:
			top--;
			CastWeakerStackPair( top );
			switch ( top->type ) {
			case VAR_INTEGER:
				top->u.intValue -= top[1].u.intValue;
				goto next_opcode;
			case VAR_FLOAT:
				top->u.floatValue -= top[1].u.floatValue;
				goto next_opcode;
			case VAR_VECTOR:
				vec = AllocVector();
				vec[0] = top->u.vectorValue[0] - top[1].u.vectorValue[0];
				vec[1] = top->u.vectorValue[1] - top[1].u.vectorValue[1];
				vec[2] = top->u.vectorValue[2] - top[1].u.vectorValue[2];
				RemoveRefToVector( top->u.vectorValue );
				RemoveRefToVector( top[1].u.vectorValue );
				top->u.vectorValue = vec;
				goto next_opcode;
			default:
				goto unmatching_types;
			}

		case OP_Multiply:
			top--;
			CastWeakerStackPair( top );
			switch ( top->type ) {
			case VAR_INTEGER:
				top->u.intValue *= top[1].u.intValue;
				goto next_opcode;
			case VAR_FLOAT:
				top->u.floatValue *= top[1].u.floatValue;
				goto next_opcode;
			default:
				goto unmatching_types;
			}

		case OP_Divide:
			top--;
			CastWeakerStackPair( top );
			switch ( top->type ) {
			case VAR_INTEGER:
				if ( top[1].u.intValue ) {
					top->u.intValue /= top[1].u.intValue;
					goto next_opcode;
				}
				top->u.intValue = 0;
				Scr_Error( "divide by 0" );
			case VAR_FLOAT:
				if ( top[1].u.floatValue != 0.0f ) {
					top->u.floatValue /= top[1].u.floatValue;
					goto next_opcode;
				}
				top->u.intValue = 0;
				Scr_Error( "divide by 0" );
			default:
				goto unmatching_types;
			}

		case OP_Modulus:
			top--;
			CastWeakerStackPair( top );
			if ( top->type == VAR_INTEGER ) {
				if ( top[1].u.intValue ) {
					top->u.intValue %= top[1].u.intValue;
					goto next_opcode;
				}
				top->u.intValue = 0;
				Scr_Error( "divide by 0" );
			}
			goto unmatching_types;

		case OP_SizeOf:
			GetSizeValue( top );
			goto next_opcode;

		case OP_WaitTillMatch:
		case OP_WaitTill:
			if ( devDepth ) {
				Scr_Error( "waittill not allowed in /# ... #/ comment (call as a thread to fix)" );
			}
			if ( top->type == VAR_OBJECT ) {
				id = top->u.halfword.lo;
				if ( IsFieldObject( id ) ) {
					if ( top[-1].type == VAR_STRING ) {
						stringValue = top[-1].u.stringValue;
						id = GetArray( GetVariable( GetArray( GetVariable( id, SCR_NAME_NOTIFY_LIST ) ),
														stringValue ) );
						GetObjectVariable( id, currentObject );
						tempValue.type = VAR_OBJECT;
						tempValue.u.halfword.lo = top->u.halfword.lo;
						SetNewVariableValue( GetObjectVariable(
							GetArray( GetObjectVariable( g_pauseArrayId, GetSelf( currentObject ) ) ),
							currentObject ), &tempValue );
						SetThreadNotifyName( currentObject, stringValue );
						SL_RemoveRefToString( stringValue );
						top -= 2;
						VM_ArchiveStack( top - stackBase, codePos, thread, currentObject, stackBase, 0 );
						stackBase[1].type = VAR_UNDEFINED;
						return currentObject;
					}
					g_error_index = 1;
					Scr_Error( "first parameter of waittill must evaluate to a string" );
				}
				g_error_index = 2;
				Scr_Error( va( "%s is not an object", var_typename[ VAR_TYPEOF( top->u.halfword.lo ) ] ) );
			}
			g_error_index = 2;
			Scr_Error( va( "%s is not an object", var_typename[top->type] ) );

		case OP_Notify:
			if ( top->type == VAR_OBJECT ) {
				id = top->u.halfword.lo;
				if ( IsFieldObject( id ) ) {
					if ( top[-1].type == VAR_STRING ) {
						VM_Notify( id, top[-1].u.stringValue, top - 2 );
						while ( top->type != VAR_CODEPOS ) {
							RemoveRefToValue( top );
							top--;
						}
						top--;
						goto next_opcode;
					}
					g_error_index = 1;
					Scr_Error( "first parameter of notify must evaluate to a string" );
				}
				g_error_index = 2;
				Scr_Error( va( "%s is not an object", var_typename[ VAR_TYPEOF( top->u.halfword.lo ) ] ) );
			}
			g_error_index = 2;
			Scr_Error( va( "%s is not an object", var_typename[top->type] ) );

		case OP_EndOn:
			if ( top->type == VAR_OBJECT ) {
				if ( IsFieldObject( top->u.halfword.lo ) ) {
					if ( top[-1].type == VAR_STRING ) {
						stringValue = top[-1].u.stringValue;
						AddRefToObject( currentObject );
						id = AllocThread( currentObject );
						GetObjectVariable( GetArray( GetVariable( GetArray( GetVariable( top->u.halfword.lo,
																				   SCR_NAME_NOTIFY_LIST ) ),
															stringValue ) ), id );
						RemoveRefToObject( id );
						tempValue.type = VAR_OBJECT;
						tempValue.u.halfword.lo = top->u.halfword.lo;
						SetNewVariableValue( GetObjectVariable( GetArray( GetObjectVariable( g_pauseArrayId, currentObject ) ), id ),
											 &tempValue );
						SetThreadNotifyName( id, stringValue );
						SL_RemoveRefToString( stringValue );
						top -= 2;
						goto next_opcode;
					}
					Scr_Error( "first parameter of endof must evaluate to a string" );
				}
				g_error_index = 1;
				Scr_Error( va( "%s is not an object", var_typename[ VAR_TYPEOF( top->u.halfword.lo ) ] ) );
			}
			g_error_index = 1;
			Scr_Error( va( "%s is not an object", var_typename[top->type] ) );

		case OP_VoidCodePos:
			top++;
			top->type = VAR_CODEPOS;
			top->u.intValue = 0;
			goto next_opcode;

		case OP_Switch:
			codePos += *(const short *)codePos;
			caseCount = *(const short *)( codePos - 2 );
			switch ( top->type ) {
			case VAR_INTEGER:
				if ( IsValidArrayIndex( top->u.intValue ) ) {
					caseValue = GetInternalVariableIndex( top->u.intValue );
					break;
				}
				Scr_Error( va( "switch index %d out of range", top->u.intValue ) );
			case VAR_STRING:
				caseValue = top->u.stringValue;
				SL_RemoveRefToString( top->u.stringValue );
				break;
			default:
				Scr_Error( va( "cannot switch on %s", var_typename[top->type] ) );
				break;
			}
			top--;
			if ( caseCount ) {
				do {
					if ( *(const unsigned int *)codePos == caseValue ) {
						codePos = *(const char * const *)( codePos + 4 );
						goto next_opcode;
					}
					codePos += SCR_SWITCH_ENTRY;
				} while ( --caseCount );
				if ( !*(const unsigned int *)( codePos - SCR_SWITCH_ENTRY ) ) {
					codePos = *(const char * const *)( codePos - 4 );
				}
			}
			goto next_opcode;

		case OP_EndSwitch:
			codePos += *(const short *)codePos * SCR_SWITCH_ENTRY + 2;
			goto next_opcode;

		case OP_Vector:
			top -= 2;
			CastVector2( top );
			goto next_opcode;

		case OP_NOP:
			goto next_opcode;

		case OP_DevBlockBegin:
			/* patch[0] holds the displaced opcode (written by
			   Scr_InsertDeveloperOpcodes); the dev code starts at patch + 1 */
			g_int_pos[ VM_FUNC_COUNT ] = codePos;
			target = (const char *)SCR_DEV_PATCH_TABLE[ codePos - SCR_PROGRAM_BASE - 1 ];
			g_int_opcode[ VM_FUNC_COUNT ] = *target;
			codePos = target + 1;
			devDepth++;
			goto next_opcode;

		case OP_DevBlockEnd:
			codePos = g_int_pos[ VM_FUNC_COUNT ];
			opcode = g_int_opcode[ VM_FUNC_COUNT ];
			g_int_pos[ VM_FUNC_COUNT ] = NULL;
			devDepth--;
			goto interrupt_return;

		default:
		unmatching_types:
			if ( !g_error_message ) {
				UnmatchingTypesError( top, top + 1 );
			}
			Scr_Error();
		}
		}
		catch ( ScriptErrorClass ) { }

		/* RuntimeError doesn't return from a terminal error */
		if ( g_terminal_error ) {
			RuntimeError( g_dialog_error_message, codePos, g_error_index,
						  g_error_message );
		}

		switch ( opcode ) {
		case OP_EvalArrayRef:
#ifdef SINGLEPLAYER
		case OP_EvalArrayRefNoCreate:
#endif
			ClearVariableValue( g_tempVariable );
			fieldValueId = g_tempVariable;
		case OP_ClearArray:
			if ( g_error_index < 0 ) {
				g_error_index = 1;
			}
			RemoveRefToValue( top );
			top--;
			break;

		case OP_CastFieldObject:
			RemoveRefToValue( top );
			ClearVariableValue( g_tempVariable );
			fieldValueId = GetObject( g_tempVariable );
			top--;
			break;

		case OP_SetLocal:
		case OP_SetLocalAndClear:
			VM_RELEASE_IN_PARAMS();
			top--;
		case OP_GetField:
		case OP_ClearField:
			g_error_index = 0;
			codePos += 2;
			break;

		case OP_StoreRef:
			VM_RELEASE_IN_PARAMS();
			g_error_index = 0;
			top--;
			break;

		/* codePos is already past the count byte */
		case OP_CallBuiltin:
			if ( g_error_index > 0 ) {
				g_error_index = g_outparamcount - g_error_index + 1;
			}
			codePos += sizeof( scrBuiltinFunc_t );
			VM_RELEASE_IN_PARAMS();
			top = g_top + 1;
			top->type = VAR_UNDEFINED;
			break;

		case OP_CallBuiltinMethod:
			if ( g_error_index > 0 ) {
				g_error_index = g_outparamcount - g_error_index + 2;
			} else if ( g_error_index < 0 ) {
				g_error_index = 1;
			}
			codePos += sizeof( scrBuiltinMethod_t );
			VM_RELEASE_IN_PARAMS();
			top = g_top + 1;
			top->type = VAR_UNDEFINED;
			break;

		case OP_Inc:
		case OP_Dec:
			g_error_index = 0;
			break;

		case OP_SizeOf:
			RemoveRefToValue( top );
			top->type = VAR_UNDEFINED;
			break;

		case OP_EvalArray:
			RemoveRefToValue( top );
			RemoveRefToValue( top + 1 );
			top->type = VAR_UNDEFINED;
			break;

		case OP_CheckClearParams:
			do {
				RemoveRefToValue( top );
				top--;
			} while ( top->type != VAR_CODEPOS );
			break;

		/* release the args (plus the object or function pointer) and leave
		   undefined in the slot a return would have put the result in */
		case OP_CallFunction:
			codePos += 4;
			g_outparamcount = *(const int *)codePos;
			codePos += 4;
			while ( g_outparamcount ) {
				RemoveRefToValue( top );
				top--;
				g_outparamcount--;
			}
			top--;
			top->type = VAR_UNDEFINED;
			break;

		case OP_MethodCallFunction:
			codePos += 4;
		case OP_CallPointer:
		case OP_MethodCallPointer:
			g_outparamcount = *(const int *)codePos + 1;
			codePos += 4;
			while ( g_outparamcount ) {
				RemoveRefToValue( top );
				top--;
				g_outparamcount--;
			}
			top--;
			top->type = VAR_UNDEFINED;
			break;

		/* thread calls leave the result slot one above the released values */
		case OP_MethodThreadCallFunction:
			codePos += 4;
		case OP_ThreadCallPointer:
		case OP_MethodThreadCallPointer:
			g_outparamcount = *(const int *)codePos + 1;
			codePos += 4;
			while ( g_outparamcount ) {
				RemoveRefToValue( top );
				top--;
				g_outparamcount--;
			}
			top++;
			top->type = VAR_UNDEFINED;
			break;

		case OP_Wait:
			g_error_index = 1;
			top--;
			break;

		case OP_BitNot:
			RemoveRefToValue( top );
			top->type = VAR_UNDEFINED;
			break;

		case OP_JumpOnFalse:
		case OP_JumpOnTrueBack:
		case OP_JumpOnFalseExpr:
		case OP_JumpOnTrueExpr:
			codePos += 4;
			top--;
			break;

		/* top is already on the first component */
		case OP_Vector:
			ClearVector( top );
			break;

#ifdef SINGLEPLAYER
		case OP_WaitTillMatch:
#else
		/* WaitTillMatch also steps over its count byte */
		case OP_WaitTillMatch:
			codePos++;
#endif
		case OP_WaitTill:
		case OP_EndOn:
			RemoveRefToValue( top );
			top--;
			RemoveRefToValue( top );
			top--;
			break;

		case OP_Notify:
			while ( top->type != VAR_CODEPOS ) {
				RemoveRefToValue( top );
				top--;
			}
			RemoveRefToValue( top );
			top--;
			break;

		/* skip the jump table */
		case OP_Switch:
			RemoveRefToValue( top );
			codePos += caseCount * SCR_SWITCH_ENTRY;
			top--;
			break;

		default:
			break;
		}

		RuntimeError( g_dialog_error_message, codePos, g_error_index,
					  g_error_message );
		g_error_message = NULL;
		g_dialog_error_message = NULL;
		g_error_index = 0;
	}
#ifndef SINGLEPLAYER
	// OP_Return from the bottom frame: hand the value back to the caller
return_value:
	stackBase[1] = tempValue;
	return thread;
#endif
}

unsigned short VM_Execute( unsigned short self, const char *codePos, unsigned int paramCount ) {
	VariableValue  *base;
	unsigned short  thread;
	int             savedIn;
	int             savedType;

	while ( g_outparamcount ) { RemoveRefToValue( g_top->type, g_top->u ); --g_top; --g_outparamcount; }

	base    = g_top - paramCount;
	savedIn = g_inparamcount - paramCount;

	AddRefToObject( self );
	thread = AllocThread( self );

	if ( g_function_count < SCR_VM_MAX_CALL_DEPTH ) {
	g_function_pos[ g_function_count++ ] = codePos;

	savedType  = base->type;
	base->type = VAR_CODEPOS;
	g_inparamcount = 0;

	thread = VM_Execute( g_top, codePos, thread, thread, base );

	base->type = savedType;
	g_top = base + 1;
	g_inparamcount = savedIn + 1;
	ClearVariableValue( g_tempVariable );
	return thread;
	} else {
		KillThread( thread );
		g_inparamcount = savedIn + 1;
		while ( savedIn ) {
			RemoveRefToValue( g_top->type, g_top->u );
			--savedIn;
			g_top--;
		}
		g_top++;
		g_top->type = VAR_UNDEFINED;
		RuntimeError( NULL, codePos, 0,
					  "script stack overflow (too many embedded function calls)" );
		return thread;
	}
}

unsigned short Scr_ExecThread( int posOffset, int paramCount ) {
	unsigned short thread;

	if ( g_function_count == 0 ) {
		g_starttime = Scr_ReadTsc();
	}
	thread = VM_Execute( g_levelId, SCR_PROGRAM_BASE + posOffset, paramCount );
#ifdef SINGLEPLAYER
	RemoveRefToValue( g_top );
#else
	RemoveRefToValue( g_top->type, g_top->u );
#endif
	g_top->type = VAR_UNDEFINED;
	g_top--;
	g_inparamcount--;
	return thread;
}

unsigned short Scr_ExecEntThreadNum( int entnum, int classnum, int posOffset,
									 int paramCount ) {
	unsigned short thread;
	unsigned short entityId;

	if ( g_function_count == 0 ) {
		g_starttime = Scr_ReadTsc();
	}
	thread = VM_Execute( Scr_GetEntityId( entnum, classnum ), SCR_PROGRAM_BASE + posOffset, paramCount );
#ifdef SINGLEPLAYER
	RemoveRefToValue( g_top );
#else
	RemoveRefToValue( g_top->type, g_top->u );
#endif
	g_top->type = VAR_UNDEFINED;
	g_top--;
	g_inparamcount--;
	return thread;
}

void Scr_AddExecThread( int posOffset, int paramCount ) {
	unsigned short thread;

	if ( g_function_count == 0 ) {
		g_starttime = Scr_ReadTsc();
	}
	thread = VM_Execute( g_levelId, SCR_PROGRAM_BASE + posOffset, paramCount );
	RemoveRefToObject( thread );
}

void Scr_AddExecEntThreadNum( int entnum, int classnum, int posOffset, int paramCount ) {
	unsigned short thread;
	unsigned short entityId;

	if ( g_function_count == 0 ) {
		g_starttime = Scr_ReadTsc();
	}
	thread = VM_Execute( Scr_GetEntityId( entnum, classnum ), SCR_PROGRAM_BASE + posOffset, paramCount );
	RemoveRefToObject( thread );
}

void Scr_FreeThread( unsigned short thread ) {
	RemoveRefToObject( thread );
}

void Scr_InitSystem( int unused, int time ) {
#ifdef SINGLEPLAYER
	VariableValueInternal *node;

	node = AllocVariable();
	node->status = ( VAR_STAT_EXTERNAL | VAR_STRUCT );
	node->u.halfword.lo = 0;
	g_timeArrayId = (unsigned short)( node - scrVarNodes );

	node = AllocVariable();
	node->status = ( VAR_STAT_EXTERNAL | VAR_ARRAY );
	node->u.halfword.lo = 0;
	node->u.halfword.hi = 0;
	g_pauseArrayId = (unsigned short)( node - scrVarNodes );

	node = AllocVariable();
	node->status = ( VAR_STAT_EXTERNAL | VAR_STRUCT );
	node->u.halfword.lo = 0;
	g_levelId = (unsigned short)( node - scrVarNodes );

	node = AllocVariable();
	node->status = ( VAR_STAT_EXTERNAL | VAR_STRUCT );
	node->u.halfword.lo = 0;
	g_animId = (unsigned short)( node - scrVarNodes );
#else
	g_timeArrayId  = AllocObject();
	g_pauseArrayId = Scr_AllocArray();
	g_levelId      = AllocObject();
	g_animId       = AllocObject();
#endif

	g_time = (unsigned int)time & SCR_TIME_MASK;
}

void Scr_ShutdownSystem( void ) {
	unsigned short  id;

	for ( id = FindNextSibling( g_timeArrayId ); id; id = FindNextSibling( id ) ) {
		VM_TerminateTime( FindObject( id ) );
	}

	for ( ;; ) {
		id = FindNextSibling( g_pauseArrayId );
		if ( !id ) {
			break;
		}
		id = GetVariableValueAddress( FindNextSibling( FindObject( id ) ) )->u.halfword.lo;
		AddRefToObject( id );
		VM_TerminateNotifyList( id );
		RemoveRefToObject( id );
	}

	ClearObject( g_levelId );
	RemoveRefToObject( g_levelId );
	g_levelId = 0;

	ClearObject( g_animId );
	RemoveRefToObject( g_animId );
	g_animId = 0;

	ClearObject( g_timeArrayId );
	RemoveRefToObject( g_timeArrayId );
	g_timeArrayId = 0;

	RemoveRefToObject( g_pauseArrayId );
	g_pauseArrayId = 0;
}

void VM_Init( void ) {
	g_maxstack = &g_stack[SCR_VM_STACK_COUNT - 1];
	g_top      = &g_stack[0];

	g_function_count = 0;
	g_error_message = NULL;
	g_dialog_error_message = NULL;
	g_error_index = 0;
	g_terminal_error = 0;
	g_outparamcount = 0;
	g_inparamcount = 0;

	g_tempVariable = AllocValue();

	g_timeArrayId        = 0;
	g_pauseArrayId = 0;
	g_levelId      = 0;
	g_gameId       = 0;
	g_animId       = 0;
	g_loading            = 0;

	g_stack[0].type = VAR_CODEPOS;
}

#define SCR_LOADING_SCRIPTS ( g_script_loading )
#define SCR_LOADING_ANIMS   ( g_animtree_loading )

unsigned char   g_bInited;

int             g_loading;

#ifdef SINGLEPLAYER
void Scr_Init( int developer, int developerScript )
#else
void Scr_Init( int developer, int developerScript, int abortOnError )
#endif
{
	scr_developer = developer;
	scr_developer_script = developerScript;
#ifndef SINGLEPLAYER
	scr_abort_on_error = abortOnError;
#endif

	Var_Init();
	VM_Init();

	SCR_LOADING_SCRIPTS = 0;
	SCR_LOADING_ANIMS = 0;
	g_scripts = 0;
	g_loadedscripts = 0;
	g_animtrees = 0;

	g_bInited = qtrue;
}

void Scr_Shutdown( void ) {
	if ( g_bInited ) {
		g_bInited = qfalse;
	}
}

void Scr_Abort( void ) {
	g_timeArrayId = 0;
	g_bInited = qfalse;
}

void Scr_SetLoading( int bLoading ) {
	g_loading = bLoading;
}

qboolean Scr_IsSystemActive( void ) {
	return g_timeArrayId != 0 ? qtrue : qfalse;
}

#ifdef SINGLEPLAYER
bool CastWeakerPair( VariableValue *values ) {
	return CastWeakerPair( values, values+1 );
}
#endif
