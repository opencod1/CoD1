#include "scr_local.h"


#include <malloc.h>
int scr_endScriptBuffer;
int scr_programBuffer;

enum {
	SVAL_ASSIGNMENT_STATEMENT = 2,
	SVAL_STRING_REF,
	SVAL_PRIMITIVE_EXPRESSION,
	SVAL_INTEGER_LITERAL,
	SVAL_FLOAT_LITERAL,
	SVAL_NEG_INTEGER_LITERAL,
	SVAL_NEG_FLOAT_LITERAL,
	SVAL_STRING,
	SVAL_ISTRING,
	SVAL_ARRAY_REF,
	SVAL_FIELD_REF,
	SVAL_REFERENCE_EXPRESSION,
	SVAL_SCRIPT_FUNCTION_NAME,
	SVAL_CALL_VALUE,
	SVAL_FUNCTION_REF,
	SVAL_SCRIPT_FUNCTION_REF,
	SVAL_FUNCTION_POINTER_CALL,
	SVAL_FUNCTION_CALL_VALUE,
	SVAL_METHOD_CALL_VALUE,
	SVAL_CALL_STATEMENT,
	SVAL_FUNCTION_CALL,
	SVAL_RETURN_VALUE_STATEMENT,
	SVAL_RETURN_STATEMENT,
	SVAL_WAIT_STATEMENT,
	SVAL_METHOD_CALL,
	SVAL_UNDEFINED,
	SVAL_SELF,
	SVAL_LEVEL,
	SVAL_GAME,
	SVAL_ANIM,
	SVAL_IF_STATEMENT,
	SVAL_IF_ELSE_STATEMENT,
	SVAL_WHILE_STATEMENT,
	SVAL_DO_WHILE_STATEMENT,
	SVAL_FOR_STATEMENT,
	SVAL_INC_STATEMENT,
	SVAL_DEC_STATEMENT,
	SVAL_REF_ASSIGNMENT_STATEMENT,
	SVAL_STATEMENT_BLOCK,
	SVAL_DEVELOPER_BLOCK,
	SVAL_EXPRESSION_LIST,
	SVAL_BOOL_OR,
	SVAL_BOOL_AND,
	SVAL_BINARY_OPERATOR,
	SVAL_CAST_BOOL,
	SVAL_CAST_INT,
	SVAL_CAST_FLOAT,
	SVAL_CAST_STRING,
	SVAL_BOOL_NOT,
	SVAL_BOOL_COMPLEMENT,
	SVAL_SIZE,
	SVAL_WAITTILL_STATEMENT = 54,
	SVAL_WAITTILLMATCH_STATEMENT,
	SVAL_NOTIFY_STATEMENT,
	SVAL_ENDON_STATEMENT,
	SVAL_SWITCH_STATEMENT,
	SVAL_CASE_STATEMENT,
	SVAL_DEFAULT_STATEMENT,
	SVAL_BREAK_STATEMENT,
	SVAL_CONTINUE_STATEMENT,
	SVAL_FOR_CONDITION,
	SVAL_EMPTY_ARRAY,
	SVAL_ANIM_STRING,
	SVAL_FUNCTION_DEFINITION,
	SVAL_DEVELOPER_FUNCTION_DEF,
	SVAL_USING_ANIMTREE,
	SVAL_LITERAL_ZERO,
	SVAL_LITERAL_ONE,
	SVAL_ANIMTREE
};

enum {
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
	OP_EvalLocalVariable,
	OP_EvalLocalVariableRef,
	OP_ClearLocalVariable,
	OP_EvalArray,
	OP_EvalArrayRef,
#ifdef SINGLEPLAYER
	OP_EvalArrayRefNoCreate,
	OP_ClearArray,
	OP_EmptyArray,
	OP_EvalFieldVariable,
	OP_EvalFieldVariableRef,
	OP_ClearFieldVariable,
	OP_DiscardRef,
	OP_SafeSetVariableField,
	OP_SafeSetWaittillField,
	OP_EndWaittill,
	OP_CheckClearParams,
	OP_SetVariableField,
	OP_CallBuiltin,
	OP_CallBuiltinMethod,
	OP_Wait,
	OP_PreScriptCall,
	OP_ScriptFunctionCall,
	OP_ScriptFunctionCallPtr,
	OP_ScriptMethodCall,
	OP_ScriptMethodCallPtr,
	OP_ScriptThreadCall,
	OP_ScriptThreadCallPtr,
	OP_ScriptMethodThreadCall,
	OP_ScriptMethodThreadCallPtr,
	OP_DecTop,
	OP_CastFieldObject,
	OP_CastBool,
	OP_CastInt,
	OP_CastFloat,
	OP_CastString,
	OP_BoolNot,
	OP_BoolComplement,
	OP_JumpOnFalse,
	OP_JumpOnTrueBack,
	OP_JumpOnFalseExpr,
	OP_JumpOnTrueExpr,
	OP_Jump,
	OP_JumpBack,
	OP_Inc,
	OP_Dec,
	OP_Size = 78,
	OP_WaitTillMatch,
	OP_WaitTill,
	OP_Notify,
	OP_EndOn,
	OP_VoidCodepos,
	OP_Switch,
	OP_EndSwitch,
	OP_Vector,
	OP_NOP,
	OP_DevBlockBegin,
	OP_DevBlockDeferred
#else
	OP_ClearArray,
	OP_EmptyArray,
	OP_EvalFieldVariable,
	OP_EvalFieldVariableRef,
	OP_ClearFieldVariable,
	OP_DiscardRef,
	OP_SafeSetVariableField,
	OP_SafeSetWaittillField,
	OP_EndWaittill,
	OP_CheckClearParams,
	OP_SetVariableField,
	OP_CallBuiltin,
	OP_CallBuiltinMethod,
	OP_Wait,
	OP_PreScriptCall,
	OP_ScriptFunctionCall,
	OP_ScriptFunctionCallPtr,
	OP_ScriptMethodCall,
	OP_ScriptMethodCallPtr,
	OP_ScriptThreadCall,
	OP_ScriptThreadCallPtr,
	OP_ScriptMethodThreadCall,
	OP_ScriptMethodThreadCallPtr,
	OP_DecTop,
	OP_CastFieldObject,
	OP_CastBool,
	OP_CastInt,
	OP_CastFloat,
	OP_CastString,
	OP_BoolNot,
	OP_BoolComplement,
	OP_JumpOnFalse,
	OP_JumpOnTrueBack,
	OP_JumpOnFalseExpr,
	OP_JumpOnTrueExpr,
	OP_Jump,
	OP_JumpBack,
	OP_Inc,
	OP_Dec,
	OP_Size = 77,
	OP_WaitTillMatch,
	OP_WaitTill,
	OP_Notify,
	OP_EndOn,
	OP_VoidCodepos,
	OP_Switch,
	OP_EndSwitch,
	OP_Vector,
	OP_NOP,
	OP_DevBlockBegin,
	OP_DevBlockDeferred
#endif
};

#define LOCALDEPTH_NONE         0
#define LOCALDEPTH_BUILTIN      1
#define LOCALDEPTH_THREAD       2
#define LOCALDEPTH_CALL         3

#define SCR_CODEGEN_INTERN      0
#define SCR_CODEGEN_RELOCATE    1
#define SCR_CODEGEN_DISCARD     2

#define SCR_STRING_USAGE_CASE       1
#define SCR_STRING_USAGE_FUNCTION   2
#define SCR_STRING_USAGE_CANONICAL  2

#define SCR_FUNC_REFCOUNT       0
#define SCR_FUNC_DEFINITION     1
#define SCR_FUNC_FIRST_REF      2

#define SCR_DEV_OP_BUF_SIZE     0x100000
#define SCR_DEV_PATCH_CAPACITY  0x10000
#define SCR_BUILTIN_PARAM_LIMIT 0x100
#define SCR_LOCAL_SLOT_WIDTH    0x20
#define SCR_OPERAND_STACK_LIMIT 0x800

#define SCR_CASE_TEST_BIAS      0x007E0000u
#define SCR_CASE_TEST_MAX       0x00FDFFFFu
#define SCR_CASE_ENCODE_BIAS    0x00800000u
#define SCR_CASE_ENCODE_MASK    0x00FFFFFFu


unsigned char g_in_developer_statement;
unsigned char g_bConstRefCount;

int     g_cumulOffset;
int     g_maxOffset;
int     g_maxCallOffset;
typedef struct BreakStatementInfo {
	char                           *codePos;
	struct BreakStatementInfo      *next;
} BreakStatementInfo;

typedef struct ContinueStatementInfo {
	char                           *codePos;
	struct ContinueStatementInfo   *next;
} ContinueStatementInfo;

typedef struct CaseStatementInfo {
	unsigned int                    name;
	unsigned int                    codePos;
	unsigned int                    sourcePos;
	struct CaseStatementInfo         *next;
} CaseStatementInfo;

typedef struct scrCaseTableEntry_s {
	unsigned int                    value;
	unsigned int                    codePos;
} scrCaseTableEntry_t;

typedef struct scrStringFixup_s {
	unsigned short                 *codePos;
	struct scrStringFixup_s        *next;
} scrStringFixup_t;

typedef struct PrecacheEntry {
	unsigned short                  filename;
	unsigned int                    sourcePos;
} PrecacheEntry;

int g_dev_op_lookup_size;
scrStringFixup_t *g_canonical_string_list;
unsigned char bCanBreak;
unsigned char bCanIgnoreBreak;
BreakStatementInfo *currentBreakStatement;
unsigned char bCanContinue;
unsigned char bCanIgnoreContinue;
ContinueStatementInfo *currentContinueStatement;
unsigned char bCanCase;
unsigned char bCanIgnoreCase;
CaseStatementInfo *currentCaseStatement;
PrecacheEntry *g_precachescriptList;
int g_codePos;
int g_begin_pos;
void *g_dev_op_buf;
void *g_dev_op_lookup;
int g_developer_statement;
char *g_dev_codePos;
int scr_programLen;
extern "C" {
}
unsigned short g_fileId;

static void  EmitExpression( sval_u node );
static void  EmitPrimitiveExpression( sval_u node );
static void  EmitPrimitiveExpressionFieldObject( sval_u node, sval_u sourcePos );
static void  EmitExpressionFieldObject( sval_u node, sval_u sourcePos );
#ifdef SINGLEPLAYER
static void  EmitVariableExpressionRef( sval_u node, unsigned char bCreate );
static void  EmitArrayPrimitiveExpressionRef( sval_u node, unsigned char bCreate,
											  sval_u sourcePos );
static void  EmitArrayExpressionRef( sval_u node, unsigned char bCreate, sval_u sourcePos );
#else
static void  EmitVariableExpressionRef( sval_u node );
static void  EmitArrayPrimitiveExpressionRef( sval_u node, sval_u sourcePos );
static void  EmitArrayExpressionRef( sval_u node, sval_u sourcePos );
#endif
static void  EmitStatement( sval_u node );
static void  EmitStatementList( sval_u block );
static void  EmitCall( sval_u callNode, sval_u args, bool bDropTop );
static void  EmitMethod( sval_u objectNode, sval_u callNode, sval_u args,
						 sval_u methodSourcePos, bool bDropTop );

static void  Scr_TransferStatementListToDeveloperBuffer( void );
static void  EmitDeveloperStatementList( sval_u block, sval_u sourcePos );

static void CompileRemoveRefToString( unsigned short string ) {
	if ( !g_bConstRefCount ) {
		SL_RemoveRefToString( string );
	}
}

static void EmitCanonicalString( unsigned short string ) {
	unsigned short     *out;
	scrStringFixup_t   *fixup;

	out = (unsigned short *)TempMalloc( 2 );
	g_codePos = (int)out;

	if ( g_developer_statement == SCR_CODEGEN_DISCARD ) {
		CompileRemoveRefToString( string );
		return;
	}

	if ( g_bConstRefCount ) {
		SL_AddRefToString( string );
	}

	if ( g_developer_statement == SCR_CODEGEN_INTERN ) {
		*out = SL_TransferToCanonicalString( string );
		return;
	}

	*out = string;
	fixup = (scrStringFixup_t *)Z_MallocInternal( (int)sizeof( scrStringFixup_t ) );
	fixup->codePos = (unsigned short *)( (char *)g_codePos
					+ ( (int)g_dev_codePos - g_begin_pos ) );
	*fixup->codePos = 0;
	fixup->next = g_canonical_string_list;
	g_canonical_string_list = fixup;
}

static void CompileTransferRefToString( unsigned short string, unsigned char usage ) {
	if ( g_developer_statement == SCR_CODEGEN_DISCARD ) {
		CompileRemoveRefToString( string );
		return;
	}

	if ( g_bConstRefCount ) {
		SL_AddRefToString( string );
	}
	SL_TransferRefToString( string, usage );
}

static void EmitOpcode( unsigned char opcode, int stackDelta, int localDepthMode ) {
	if ( g_in_developer_statement && g_developer_statement == SCR_CODEGEN_INTERN ) {
		g_in_developer_statement = 0;
		Scr_TransferStatementListToDeveloperBuffer();
	}

	g_cumulOffset += stackDelta;
	if ( g_maxOffset < g_cumulOffset ) {
		g_maxOffset = g_cumulOffset;
	}

	if ( localDepthMode && g_maxCallOffset < g_cumulOffset ) {
		g_maxCallOffset = g_cumulOffset;
		if ( localDepthMode == LOCALDEPTH_CALL ) {
			g_maxCallOffset = g_cumulOffset + 1;
		}
	}

	g_codePos       = (int)TempMalloc( 1 );
	g_opcodePos = g_codePos;
	*(unsigned char *)g_codePos = opcode;
	scr_checksum = scr_checksum * 31 + opcode;
}

static void EmitNOP( void ) {
	EmitOpcode( OP_NOP, 0, LOCALDEPTH_NONE );
}

static void EmitInteger( int value ) {
	int    *out = (int *)TempMalloc( 4 );

	g_codePos = (int)out;
	*out = value;
}

static void EmitShort( short value ) {
	short  *out = (short *)TempMalloc( 2 );

	g_codePos = (int)out;
	*out = value;
}

static void EmitByte( unsigned char value ) {
	unsigned char  *out = (unsigned char *)TempMalloc( 1 );

	g_codePos = (int)out;
	*out = value;
}

static void EmitFloat( float value ) {
	float  *out = (float *)TempMalloc( 4 );

	g_codePos = (int)out;
	*out = value;
}

static void EmitString( unsigned short value ) {
	unsigned short *out = (unsigned short *)TempMalloc( 2 );

	g_codePos = (int)out;
	*out = value;
}

static void EmitBlankPos( void ) {
	int    *out = (int *)TempMalloc( 4 );

	g_codePos = (int)out;
	*out = 0;
}

static void EmitCodepos( const char *codePos ) {
	const char **out = (const char **)TempMalloc( 4 );

	g_codePos = (int)out;
	*out = codePos;
}

static void EmitBuiltinFunction( void ( *function )( void ) ) {
	void  ( **out )( void ) = ( void ( ** )( void ) )TempMalloc( 4 );

	g_codePos = (int)out;
	*out = function;
}

static void EmitBuiltinMethod( void ( *method )( int ) ) {
	void  ( **out )( int ) = ( void ( ** )( int ) )TempMalloc( 4 );

	g_codePos = (int)out;
	*out = method;
}

static void EmitGetFloat( float value ) {
	EmitOpcode( OP_GetFloat, 1, LOCALDEPTH_NONE );
	EmitFloat( value );
}

static void EmitGetInteger( int value ) {
	EmitOpcode( OP_GetInteger, 1, LOCALDEPTH_NONE );
	EmitInteger( value );
}

static void EmitFalse( void ) {
	EmitGetInteger( 0 );
}

static void EmitTrue( void ) {
	EmitGetInteger( 1 );
}

static void EmitIncTop( void ) {
	EmitOpcode( OP_GetUndefined, 1, LOCALDEPTH_NONE );
}

static void EmitSelf( void )  { EmitOpcode( OP_GetSelf,  1, LOCALDEPTH_NONE ); }
static void EmitLevel( void ) { EmitOpcode( OP_GetLevel, 1, LOCALDEPTH_NONE ); }
static void EmitGame( void )  { EmitOpcode( OP_GetGame,  1, LOCALDEPTH_NONE ); }
static void EmitAnim( void )  { EmitOpcode( OP_GetAnim,  1, LOCALDEPTH_NONE ); }

static void EmitEmptyArray( void ) {
	EmitOpcode( OP_EmptyArray, 1, LOCALDEPTH_NONE );
}

static void EmitAnimTree( sval_u sourcePos ) {
	if ( !g_animTreeIndex ) {
		CompileError( sourcePos.sourcePosValue, "#using_animtree was not specified" );
		return;
	}
	EmitOpcode( OP_GetInteger, 1, LOCALDEPTH_NONE );
	EmitInteger( g_animTreeIndex );
}

static void EmitSetVariableField( sval_u sourcePos ) {
	EmitOpcode( OP_SetVariableField, -1, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitSafeSetVariableField( sval_u expr, sval_u sourcePos ) {
	EmitOpcode( OP_SafeSetVariableField, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
	EmitCanonicalString( (unsigned short)expr.stringValue );
}

static void EmitSafeSetWaittillVariableField( sval_u expr, sval_u sourcePos ) {
	EmitOpcode( OP_SafeSetWaittillField, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
	EmitCanonicalString( (unsigned short)expr.stringValue );
}

static void EmitGetString( unsigned short string ) {
	EmitOpcode( OP_GetString, 1, LOCALDEPTH_NONE );
	EmitString( string );
	CompileTransferRefToString( string, SCR_STRING_USAGE_CASE );
}

static void EmitGetIString( unsigned short string ) {
	EmitOpcode( OP_GetIString, 1, LOCALDEPTH_NONE );
	EmitString( string );
	CompileTransferRefToString( string, SCR_STRING_USAGE_CASE );
}

static void EmitCastBool( sval_u sourcePos ) {
	EmitOpcode( OP_CastBool, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitCastInt( sval_u sourcePos ) {
	EmitOpcode( OP_CastInt, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitCastFloat( sval_u sourcePos ) {
	EmitOpcode( OP_CastFloat, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitCastString( sval_u sourcePos ) {
	EmitOpcode( OP_CastString, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitBoolNot( sval_u sourcePos ) {
	EmitOpcode( OP_BoolNot, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitBoolComplement( sval_u sourcePos ) {
	EmitOpcode( OP_BoolComplement, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitSize( sval_u node, sval_u sourcePos ) {
	EmitPrimitiveExpression( node );
	EmitOpcode( OP_Size, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitSelfObject( void ) {
	EmitOpcode( OP_GetSelfObject, 0, LOCALDEPTH_NONE );
}

static void EmitLevelObject( void ) {
	EmitOpcode( OP_GetLevelObject, 0, LOCALDEPTH_NONE );
}

static void EmitAnimObject( void ) {
	EmitOpcode( OP_GetAnimObject, 0, LOCALDEPTH_NONE );
}

static void EmitLocalVariable( sval_u string ) {
	EmitOpcode( OP_EvalLocalVariable, 1, LOCALDEPTH_NONE );
	EmitCanonicalString( (unsigned short)string.stringValue );
}

static void EmitLocalVariableRef( sval_u string ) {
	EmitOpcode( OP_EvalLocalVariableRef, 0, LOCALDEPTH_NONE );
	EmitCanonicalString( (unsigned short)string.stringValue );
}

static void EmitGameRef( void ) {
	EmitOpcode( OP_GetGameRef, 0, LOCALDEPTH_NONE );
}

static void EmitClearLocalVariable( sval_u string ) {
	EmitOpcode( OP_ClearLocalVariable, 0, LOCALDEPTH_NONE );
	EmitCanonicalString( (unsigned short)string.stringValue );
}

static void EmitEvalArray( sval_u arraySourcePos, sval_u indexSourcePos ) {
	EmitOpcode( OP_EvalArray, -1, LOCALDEPTH_NONE );
	AddOpcodePos( indexSourcePos.sourcePosValue );
	AddOpcodePos( arraySourcePos.sourcePosValue );
}

#ifdef SINGLEPLAYER
static void EmitEvalArrayRef( unsigned char bCreate, sval_u arraySourcePos,
							  sval_u indexSourcePos )
#else
static void EmitEvalArrayRef( sval_u arraySourcePos, sval_u indexSourcePos )
#endif
{
#ifdef SINGLEPLAYER
	if ( bCreate ) {
		EmitOpcode( OP_EvalArrayRef, -1, LOCALDEPTH_NONE );
	} else {
		EmitOpcode( OP_EvalArrayRefNoCreate, -1, LOCALDEPTH_NONE );
	}
#else
	EmitOpcode( OP_EvalArrayRef, -1, LOCALDEPTH_NONE );
#endif
	AddOpcodePos( indexSourcePos.sourcePosValue );
	AddOpcodePos( arraySourcePos.sourcePosValue );
}

static void EmitClearArray( sval_u arraySourcePos, sval_u indexSourcePos ) {
	EmitOpcode( OP_ClearArray, -1, LOCALDEPTH_NONE );
	AddOpcodePos( indexSourcePos.sourcePosValue );
	AddOpcodePos( arraySourcePos.sourcePosValue );
}

static void EmitAnimation( sval_u string, sval_u sourcePos ) {
	EmitOpcode( OP_GetAnimation, 1, LOCALDEPTH_NONE );
	EmitInteger( -1 );
	AddOpcodePos( sourcePos.sourcePosValue );

#ifdef SINGLEPLAYER
	if ( !g_animTreeNames ) {
		CompileError( sourcePos.sourcePosValue, "#using_animtree was not specified" );
	} else {
		Scr_EmitAnimationInternal( (char *)g_codePos,
								   (unsigned short)string.stringValue,
								   g_animTreeNames,
								   sourcePos.sourcePosValue );
	}
#else
	Scr_EmitAnimation( (char *)g_codePos, (unsigned short)string.stringValue, sourcePos.sourcePosValue );
#endif
	CompileRemoveRefToString( (unsigned short)string.stringValue );
}

static void EmitFieldVariable( sval_u objectNode, sval_u string, sval_u sourcePos ) {
	EmitPrimitiveExpressionFieldObject( objectNode, sourcePos );
	EmitOpcode( OP_EvalFieldVariable, 1, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
	EmitCanonicalString( (unsigned short)string.stringValue );
}

static void EmitFieldVariableRef( sval_u objectNode, sval_u string, sval_u sourcePos ) {
	EmitPrimitiveExpressionFieldObject( objectNode, sourcePos );
	EmitOpcode( OP_EvalFieldVariableRef, 0, LOCALDEPTH_NONE );
	EmitCanonicalString( (unsigned short)string.stringValue );
}

static void EmitClearFieldVariable( sval_u objectNode, sval_u string,
									sval_u objectSourcePos, sval_u opcodeSourcePos ) {
	EmitPrimitiveExpressionFieldObject( objectNode, objectSourcePos );
	EmitOpcode( OP_ClearFieldVariable, 0, LOCALDEPTH_NONE );
	AddOpcodePos( opcodeSourcePos.sourcePosValue );
	EmitCanonicalString( (unsigned short)string.stringValue );
}

static void EmitCallRef( sval_u nameNode, sval_u args, sval_u sourcePos ) {
	EmitCall( nameNode, args, qfalse );
	EmitOpcode( OP_DiscardRef, -1, LOCALDEPTH_NONE );
}

static void EmitMethodRef( sval_u objectNode, sval_u nameNode, sval_u args,
						   sval_u methodSourcePos ) {
	EmitMethod( objectNode, nameNode, args, methodSourcePos, qfalse );
	EmitOpcode( OP_DiscardRef, -1, LOCALDEPTH_NONE );
}

static void EmitDecTop( void ) {
	EmitOpcode( OP_DecTop, -1, LOCALDEPTH_NONE );
}

static void EmitCastFieldObject( sval_u sourcePos ) {
	EmitOpcode( OP_CastFieldObject, -1, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitArrayVariable( sval_u objectNode, sval_u indexNode,
							   sval_u objectSourcePos, sval_u indexSourcePos ) {
	EmitExpression( indexNode );
	EmitPrimitiveExpression( objectNode );
	EmitEvalArray( objectSourcePos, indexSourcePos );
}

static void EmitArrayVariableRef( sval_u arrayNode, sval_u indexNode,
#ifdef SINGLEPLAYER
								  sval_u arraySourcePos, sval_u indexSourcePos,
								  unsigned char bCreate )
#else
								  sval_u arraySourcePos, sval_u indexSourcePos )
#endif
{
	EmitExpression( indexNode );
#ifdef SINGLEPLAYER
	EmitArrayPrimitiveExpressionRef( arrayNode, bCreate, arraySourcePos );
	EmitEvalArrayRef( bCreate, arraySourcePos, indexSourcePos );
#else
	EmitArrayPrimitiveExpressionRef( arrayNode, arraySourcePos );
	EmitEvalArrayRef( arraySourcePos, indexSourcePos );
#endif
}

static void EmitClearArrayVariable( sval_u arrayNode, sval_u indexNode,
									sval_u arraySourcePos, sval_u indexSourcePos ) {
	EmitExpression( indexNode );
#ifdef SINGLEPLAYER
	EmitArrayPrimitiveExpressionRef( arrayNode, qfalse, arraySourcePos );
#else
	EmitArrayPrimitiveExpressionRef( arrayNode, arraySourcePos );
#endif
	EmitClearArray( arraySourcePos, indexSourcePos );
}

static void EmitVariableExpression( sval_u node ) {
	sval_u *n = node.node;

	switch ( n[0].type ) {
	case SVAL_STRING_REF:
		EmitLocalVariable( n[1] );
		break;
	case SVAL_ARRAY_REF:
		EmitArrayVariable( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_FIELD_REF:
		EmitFieldVariable( n[1], n[2], n[3] );
		break;
	default:
		break;
	}
}

static int EmitExpressionList( sval_u list ) {
	sval_u    *item;
	int             count = 0;

	for ( item = list.node->node; item; item = item[1].node ) {
		EmitExpression( item->node[0] );
		count++;
	}
	return count;
}

sval_u *GetSingleParameter( sval_u list ) {
	sval_u *item = list.node->node;
	if ( !item ) return NULL;
	return item[1].node ? NULL : item;
}

static void AddExpressionListOpcodePos( sval_u list ) {
	sval_u    *item;

	if ( !scr_developer ) {
		return;
	}
	for ( item = list.node->node; item; item = item[1].node ) {
		AddOpcodePos( item->node[1].sourcePosValue );
	}
}

static unsigned short AddFilePrecache( unsigned short filename, unsigned int sourcePos ) {
	PrecacheEntry    *cursor;

	SL_AddRefToString( filename );

	cursor = g_precachescriptList;
	cursor->filename  = filename;
	cursor->sourcePos = sourcePos;
	g_precachescriptList = cursor + 1;

	return GetObject( GetVariable( g_scripts, filename ) );
}

static void EmitFunction( sval_u func, sval_u sourcePos ) {
	unsigned short      functionObject;
	unsigned short      functionName;
	unsigned short      functionHandle;
	unsigned short      scriptFilename;
	unsigned short      scriptFunctionName;
	unsigned short      canonical;
#ifdef SINGLEPLAYER
	bool                loadedScript;
#else
	bool                bLoaded;
#endif
	unsigned short      scriptRoot;
	unsigned short      countSlot;
	unsigned short      referenceSlot;
	VariableValue       functionValue;
	VariableValue       countValue;
	VariableValue       referenceValue;

	if ( g_developer_statement == SCR_CODEGEN_DISCARD ) {
		CompileRemoveRefToString( func.node[1].stringValue );
		if ( func.node[0].type == SVAL_SCRIPT_FUNCTION_REF ) {
			CompileRemoveRefToString( func.node[2].stringValue );
			g_far_function_count--;
		}
		return;
	}

	functionObject = 0;

	switch ( func.node[0].type ) {
	case SVAL_FUNCTION_REF:
		functionName   = func.node[1].stringValue;
		functionHandle = FindVariable( g_fileId,
									   functionName );
		CompileTransferRefToString( functionName, SCR_STRING_USAGE_FUNCTION );
		if ( !functionHandle ) {
			CompileError( sourcePos.sourcePosValue, "unknown function" );
			return;
		}
		functionObject = FindObject( functionHandle );
		break;
	case SVAL_SCRIPT_FUNCTION_REF:
		scriptFilename = func.node[1].stringValue;

		canonical = Scr_CreateCanonicalFilename( SL_ConvertToString( scriptFilename ) );
		CompileRemoveRefToString( func.node[1].stringValue );

#ifdef SINGLEPLAYER
		loadedScript = FindVariable( g_loadedscripts, canonical ) != 0;
#else
		bLoaded    = FindVariable( g_loadedscripts, canonical ) != 0;
#endif
		scriptRoot   = AddFilePrecache( canonical, sourcePos.sourcePosValue );
		CompileRemoveRefToString( canonical );

#ifdef SINGLEPLAYER
		if ( loadedScript )
#else
		if ( bLoaded )
#endif
		{
			scriptFunctionName = func.node[2].stringValue;
			functionHandle = FindVariable( scriptRoot, scriptFunctionName );
			CompileTransferRefToString( scriptFunctionName, SCR_STRING_USAGE_FUNCTION );
			if ( !functionHandle ) {
				CompileError( sourcePos.sourcePosValue, "unknown function" );
				return;
			}
		} else {
			functionHandle = GetVariable( scriptRoot, func.node[2].stringValue );
			CompileTransferRefToString( func.node[2].stringValue, SCR_STRING_USAGE_FUNCTION );
		}

		GetVariableValue( functionHandle, &functionValue );
		if ( functionValue.type == VAR_CODEPOS ) {
			EmitCodepos( functionValue.u.codePosValue );
			return;
		}
		if ( functionValue.type == VAR_INTEGER ) {
			if ( g_developer_statement != SCR_CODEGEN_RELOCATE ) {
				CompileError( sourcePos.sourcePosValue,
							  "normal script cannot reference /# ... #/ comment" );
			}
			EmitCodepos( (const char *)functionValue.u.intValue );
			return;
		}
		functionObject = GetObject( functionHandle );
		break;
	}

	EmitBlankPos();
	if ( g_developer_statement == SCR_CODEGEN_DISCARD ) {
		return;
	}

	countSlot = GetVariable( functionObject, SCR_FUNC_REFCOUNT );
	GetVariableValue( countSlot, &countValue );
	if ( countValue.type == VAR_UNDEFINED ) {
		countValue.type = VAR_INTEGER;
		countValue.u.intValue = 0;
	}

	referenceSlot = GetVariable( functionObject,
								 (unsigned int)countValue.u.intValue + SCR_FUNC_FIRST_REF );
	referenceValue.u.intValue = g_codePos;
	if ( g_developer_statement != SCR_CODEGEN_RELOCATE ) {
		referenceValue.type = VAR_CODEPOS;
	} else {
		referenceValue.type = VAR_INTEGER;
		referenceValue.u.codePosValue = g_dev_codePos
			+ ( g_codePos - g_begin_pos );
	}
	SetNewVariableValue( referenceSlot, &referenceValue );

	countValue.u.intValue++;
	SetVariableValue( countSlot, &countValue );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitGetFunction( sval_u func, sval_u sourcePos ) {
	EmitOpcode( OP_GetFunction, 1, LOCALDEPTH_NONE );
	EmitFunction( func, sourcePos );
}

static void EmitPostScriptFunction( sval_u func, int argCount,
									bool bMethod, sval_u sourcePos ) {
	if ( !bMethod ) {
		EmitOpcode( OP_ScriptFunctionCall, -1 - argCount, LOCALDEPTH_CALL );
	} else {
		EmitOpcode( OP_ScriptMethodCall, -2 - argCount, LOCALDEPTH_CALL );
	}
	EmitFunction( func, sourcePos );
	EmitInteger( argCount );
}

static void EmitPostScriptFunctionPointer( sval_u expr, int argCount,
										   bool bMethod,
										   sval_u callSourcePos,
										   sval_u objectSourcePos ) {
	EmitExpression( expr );
	if ( !bMethod ) {
		EmitOpcode( OP_ScriptFunctionCallPtr, -2 - argCount, LOCALDEPTH_CALL );
	} else {
		EmitOpcode( OP_ScriptMethodCallPtr, -3 - argCount, LOCALDEPTH_CALL );
	}
	AddOpcodePos( objectSourcePos.sourcePosValue );
	AddOpcodePos( callSourcePos.sourcePosValue );
	EmitInteger( argCount );
}

static void EmitPostScriptThread( sval_u func, int argCount,
								  bool bMethod, sval_u sourcePos ) {
	if ( !bMethod ) {
		EmitOpcode( OP_ScriptThreadCall, 1 - argCount, LOCALDEPTH_THREAD );
	} else {
		EmitOpcode( OP_ScriptMethodThreadCall, -argCount, LOCALDEPTH_THREAD );
	}
	EmitFunction( func, sourcePos );
	EmitInteger( argCount );
}

static void EmitPostScriptThreadPointer( sval_u expr, int argCount,
										 bool bMethod,
										 sval_u sourcePos ) {
	EmitExpression( expr );
	if ( !bMethod ) {
		EmitOpcode( OP_ScriptThreadCallPtr, -argCount, LOCALDEPTH_THREAD );
	} else {
		EmitOpcode( OP_ScriptMethodThreadCallPtr, -1 - argCount, LOCALDEPTH_THREAD );
	}
	AddOpcodePos( sourcePos.sourcePosValue );
	EmitInteger( argCount );
}

static void EmitPostScriptFunctionCall( sval_u func, int argCount,
										bool bMethod,
										sval_u callSourcePos ) {
	sval_u *callee = func.node;

	switch ( callee[0].type ) {
	case SVAL_SCRIPT_FUNCTION_NAME:
		EmitPostScriptFunction( callee[1], argCount, bMethod, callSourcePos );
		break;
	case SVAL_FUNCTION_POINTER_CALL:
		EmitPostScriptFunctionPointer( callee[1], argCount, bMethod,
									   callSourcePos, callee[2] );
		break;
	}
}

static void EmitPostScriptThreadCall( sval_u func, int argCount,
									  bool bMethod,
									  sval_u callSourcePos,
									  sval_u methodSourcePos ) {
	sval_u *callee = func.node;

	switch ( callee[0].type ) {
	case SVAL_SCRIPT_FUNCTION_NAME:
		EmitPostScriptThread( callee[1], argCount, bMethod, methodSourcePos );
		break;
	case SVAL_FUNCTION_POINTER_CALL:
		EmitPostScriptThreadPointer( callee[1], argCount, bMethod,
									 callee[2] );
		break;
	}
	AddOpcodePos( callSourcePos.sourcePosValue );
}

static void EmitPreFunctionCall( sval_u callNode ) {
	if ( callNode.node[0].type == SVAL_FUNCTION_CALL ) {
		EmitOpcode( OP_PreScriptCall, 2, LOCALDEPTH_NONE );
	}
}

static void EmitPostFunctionCall( sval_u func, int argCount, bool bMethod ) {
	sval_u *n = func.node;

	switch ( n[0].type ) {
	case SVAL_FUNCTION_CALL:
		EmitPostScriptFunctionCall( n[1], argCount, bMethod, n[2] );
		break;
	case SVAL_METHOD_CALL:
		EmitPostScriptThreadCall( n[1], argCount, bMethod,
								  n[2], n[3] );
		break;
	}
}

static unsigned short GetBuiltin( sval_u callNode ) {
	sval_u         *n = callNode.node;
	sval_u         *callee;
	sval_u         *nameNode;

	if ( n[0].type != SVAL_FUNCTION_CALL ) {
		return 0;
	}
	callee = n[1].node;
	if ( callee[0].type != SVAL_SCRIPT_FUNCTION_NAME ) {
		return 0;
	}
	nameNode = callee[1].node;
	if ( nameNode[0].type != SVAL_FUNCTION_REF ) {
		return 0;
	}

	if ( FindVariable( g_fileId, nameNode[1].stringValue ) ) {
		return 0;
	}
	return nameNode[1].stringValue;
}

/* a developer command that isn't in a /# #/ comment is compiled as if it were in one */
static void EmitCall( sval_u callNode, sval_u args, bool bDropTop ) {
	unsigned short  builtinName;
	const char     *builtinText;
	void           *function;
	int             developerOnly;
	int             savedChecksum;
	unsigned int    callSourcePos;
	void           *tempMark;
	int             argCount;

	builtinName = GetBuiltin( callNode );
	if ( builtinName ) {
		builtinText   = SL_ConvertToString( builtinName );
		developerOnly = 0;
		function      = Scr_GetFunction( &builtinText, &developerOnly );

		callSourcePos = callNode.node[2].sourcePosValue;
		savedChecksum = scr_checksum;
		tempMark      = TempMalloc( 0 );
		if ( developerOnly ) {
			if ( g_developer_statement != SCR_CODEGEN_INTERN ) {
				developerOnly = 0;
			} else {
				if ( !bDropTop ) {
					CompileError( callSourcePos, "developer command can only be used as a statement "
												 "if not in a /# ... #/ comment" );
				}
				if ( !scr_developer_script ) {
					g_developer_statement = SCR_CODEGEN_DISCARD;
				} else {
					if ( !g_in_developer_statement ) {
						EmitOpcode( OP_DevBlockBegin, 0, LOCALDEPTH_NONE );
						g_begin_pos = g_codePos;
					}
					g_developer_statement = SCR_CODEGEN_RELOCATE;
				}
			}
		}

		argCount = EmitExpressionList( args );
		if ( argCount >= SCR_BUILTIN_PARAM_LIMIT ) {
			CompileRemoveRefToString( builtinName );
			CompileError( callSourcePos, "parameter count exceeds 256" );
		}
		if ( !function ) {
			CompileError( callSourcePos, "unknown (builtin) function '%s'", builtinText );
			CompileRemoveRefToString( builtinName );
		} else {
			CompileRemoveRefToString( builtinName );
			EmitOpcode( OP_CallBuiltin, 1 - argCount, LOCALDEPTH_BUILTIN );
			EmitByte( (unsigned char)argCount );
			EmitBuiltinFunction( ( void ( * )( void ) )function );
			AddOpcodePos( callSourcePos );
		}

		AddExpressionListOpcodePos( args );
		if ( bDropTop ) {
			EmitDecTop();
		}
		if ( developerOnly ) {
			g_developer_statement = SCR_CODEGEN_INTERN;
			if ( scr_developer_script ) {
				g_in_developer_statement = 1;
			} else {
				TempMemorySetPos( tempMark );
			}
			scr_checksum = savedChecksum;
		}
	} else {
		EmitPreFunctionCall( callNode );
		argCount = EmitExpressionList( args );
		EmitPostFunctionCall( callNode, argCount, 0 );
		AddExpressionListOpcodePos( args );
		if ( bDropTop ) {
			EmitDecTop();
		}
	}
}

static void EmitMethod( sval_u objectNode, sval_u callNode, sval_u args,
						sval_u methodSourcePos, bool bDropTop ) {
	unsigned short  builtinName;
	const char     *builtinText;
	void           *method;
	int             developerOnly;
	int             savedChecksum;
	unsigned int    callSourcePos;
	void           *tempMark;
	int             argCount;

	builtinName = GetBuiltin( callNode );
	if ( builtinName ) {
		builtinText   = SL_ConvertToString( builtinName );
		developerOnly = 0;
		method        = Scr_GetMethod( &builtinText, &developerOnly );

		callSourcePos = callNode.node[2].sourcePosValue;
		savedChecksum = scr_checksum;
		tempMark      = TempMalloc( 0 );
		if ( developerOnly ) {
			if ( g_developer_statement != SCR_CODEGEN_INTERN ) {
				developerOnly = 0;
			} else {
				if ( !bDropTop ) {
					CompileError( callSourcePos, "developer command can only be used as a statement "
												 "if not in a /# ... #/ comment" );
				}
				if ( !scr_developer_script ) {
					g_developer_statement = SCR_CODEGEN_DISCARD;
				} else {
					if ( !g_in_developer_statement ) {
						EmitOpcode( OP_DevBlockBegin, 0, LOCALDEPTH_NONE );
						g_begin_pos = g_codePos;
					}
					g_developer_statement = SCR_CODEGEN_RELOCATE;
				}
			}
		}

		argCount = EmitExpressionList( args );
		EmitPrimitiveExpression( objectNode );
		if ( argCount >= SCR_BUILTIN_PARAM_LIMIT ) {
			CompileRemoveRefToString( builtinName );
			CompileError( callSourcePos, "parameter count exceeds 256" );
		}
		if ( !method ) {
			CompileError( callSourcePos, "unknown (builtin) method '%s'", builtinText );
			CompileRemoveRefToString( builtinName );
		} else {
			CompileRemoveRefToString( builtinName );
			EmitOpcode( OP_CallBuiltinMethod, -argCount, LOCALDEPTH_BUILTIN );
			EmitByte( (unsigned char)argCount );
			EmitBuiltinMethod( ( void ( * )( int ) )method );
			AddOpcodePos( callSourcePos );
		}

		AddOpcodePos( methodSourcePos.sourcePosValue );
		AddExpressionListOpcodePos( args );
		if ( bDropTop ) {
			EmitDecTop();
		}
		if ( developerOnly ) {
			g_developer_statement = SCR_CODEGEN_INTERN;
			if ( scr_developer_script ) {
				g_in_developer_statement = 1;
			} else {
				TempMemorySetPos( tempMark );
			}
			scr_checksum = savedChecksum;
		}
	} else {
		EmitPreFunctionCall( callNode );
		argCount = EmitExpressionList( args );
		EmitPrimitiveExpression( objectNode );
		EmitPostFunctionCall( callNode, argCount, 1 );
		AddOpcodePos( methodSourcePos.sourcePosValue );
		AddExpressionListOpcodePos( args );
		if ( bDropTop ) {
			EmitDecTop();
		}
	}
}

static void AdjustFunctionAddresses( void ) {
	unsigned short      functionSlot;
	unsigned short      functionObject;
	unsigned short      definitionSlot;
	unsigned short      referenceCountSlot;
	unsigned short      referenceSlot;
	VariableValue       definitionValue;
	VariableValue       referenceCountValue;
	VariableValue      *referenceValue;
	int                 index;

	definitionValue.type = VAR_UNDEFINED;
	definitionValue.u.intValue = 0;

	for ( functionSlot = FindNextSibling( g_fileId );
		  functionSlot;
		  functionSlot = FindNextSibling( functionSlot ) ) {

		functionObject = FindObject( functionSlot );

		definitionSlot = FindVariable( functionObject, SCR_FUNC_DEFINITION );
		if ( definitionSlot ) {
			GetVariableValue( definitionSlot, &definitionValue );
		}

		referenceCountSlot = FindVariable( functionObject, SCR_FUNC_REFCOUNT );
		if ( referenceCountSlot ) {
			GetVariableValue( referenceCountSlot, &referenceCountValue );

			for ( index = 0; index < referenceCountValue.u.intValue; index++ ) {
				referenceSlot  = FindVariable( functionObject,
											   (unsigned int)( index + SCR_FUNC_FIRST_REF ) );
				referenceValue = GetVariableValueAddress( referenceSlot );

				if ( definitionValue.type == VAR_INTEGER
				  && GetVarType( referenceSlot ) == VAR_CODEPOS ) {
					CompileError2( referenceValue->u.codePosValue,
								   "normal script cannot reference /# ... #/ comment" );
				} else if ( definitionSlot ) {
					*(unsigned int *)referenceValue->u.intValue =
						(unsigned int)definitionValue.u.intValue;
				} else {
					CompileError2( referenceValue->u.codePosValue, "unknown function" );
				}
			}
		}

		if ( definitionSlot ) {
			SetVariableValue( functionSlot, &definitionValue );
		}
	}
}

static void SpecifyThreadPosition( unsigned short functionObject,
								   sval_u sourcePos ) {
	unsigned short  definitionSlot;
	VariableValue   definitionValue;

	definitionSlot = GetVariable( functionObject, SCR_FUNC_DEFINITION );
	GetVariableValue( definitionSlot, &definitionValue );

	if ( definitionValue.type != VAR_UNDEFINED ) {
		CompileError( sourcePos.sourcePosValue, "function already defined" );
		return;
	}

	definitionValue.type       = VAR_CODEPOS;
	definitionValue.u.intValue = 0;
	SetNewVariableValue( definitionSlot, &definitionValue );
}

static void SpecifyDeveloperThreadPosition( unsigned short functionObject,
											sval_u sourcePos ) {
	unsigned short  definitionSlot;
	VariableValue   definitionValue;

	if ( !scr_developer_script ) {
		return;
	}

	definitionSlot = GetVariable( functionObject, SCR_FUNC_DEFINITION );
	GetVariableValue( definitionSlot, &definitionValue );

	if ( definitionValue.type != VAR_UNDEFINED ) {
		CompileError( sourcePos.sourcePosValue, "function already defined" );
		return;
	}

	definitionValue.type       = VAR_INTEGER;
	definitionValue.u.intValue = 0;
	SetNewVariableValue( definitionSlot, &definitionValue );
}

static void SetThreadPosition( unsigned short functionObject ) {
	void *position;
	unsigned short definitionSlot;
	position = TempMalloc( 0 );
	definitionSlot = FindVariable( functionObject, SCR_FUNC_DEFINITION );
	GetVariableValueAddress( definitionSlot )->u.pointerValue = position;
}

static void SetDeveloperThreadPosition( unsigned short functionObject, sval_u sourcePos ) {
	int position;
	unsigned short definitionSlot;
	position = (int)TempMalloc( 0 ) + ( (int)g_dev_codePos - g_begin_pos );
	definitionSlot = FindVariable( functionObject, SCR_FUNC_DEFINITION );
	GetVariableValueAddress( definitionSlot )->u.intValue = position;
}

static void EmitCallExpression( sval_u node, bool bDropTop ) {
	sval_u *n = node.node;

	switch ( n[0].type ) {
	case SVAL_FUNCTION_CALL_VALUE:
		EmitCall( n[1], n[2], bDropTop );
		break;
	case SVAL_METHOD_CALL_VALUE:
		EmitMethod( n[1], n[2], n[3], n[4], bDropTop );
		break;
	}
}

static void EmitCallExpressionRef( sval_u node ) {
	sval_u *n = node.node;

	switch ( n[0].type ) {
	case SVAL_FUNCTION_CALL_VALUE:
		EmitCallRef( n[1], n[2], n[3] );
		break;
	case SVAL_METHOD_CALL_VALUE:
		EmitMethodRef( n[1], n[2], n[3], n[4] );
		break;
	}
}

static void EmitCallExpressionFieldObject( sval_u node ) {
	sval_u *n = node.node;

	switch ( n[0].type ) {
	case SVAL_FUNCTION_CALL_VALUE:
		EmitCall( n[1], n[2], qfalse );
		EmitCastFieldObject( n[3] );
		break;
	case SVAL_METHOD_CALL_VALUE:
		EmitMethod( n[1], n[2], n[3], n[4], qfalse );
		EmitCastFieldObject( n[5] );
		break;
	}
}

static void EmitPrimitiveExpressionList( sval_u list, sval_u sourcePos ) {
	int     count;

	count = EmitExpressionList( list );
	switch ( count ) {
	case 1:
		return;
	case 3:
		EmitOpcode( OP_Vector, -2, LOCALDEPTH_NONE );
		AddExpressionListOpcodePos( list );
		return;
	default:
		CompileError( sourcePos.sourcePosValue,
					  "expression list must have 1 or 3 parameters" );
		return;
	}
}

#ifdef SINGLEPLAYER
static void EmitArrayExpressionListRef( sval_u list, unsigned char bCreate,
										sval_u sourcePos )
#else
static void EmitArrayExpressionListRef( sval_u list, sval_u sourcePos )
#endif
{
	sval_u    *item;
	sval_u         *entry;

	item = list.node->node;
	if ( item && item[1].node ) item = NULL;
	if ( item ) {
		entry = item->node;
#ifdef SINGLEPLAYER
		EmitArrayExpressionRef( entry[0], bCreate, entry[1] );
#else
		EmitArrayExpressionRef( entry[0], entry[1] );
#endif
		return;
	}

	if ( EmitExpressionList( list ) == 3 ) {
		EmitOpcode( OP_Vector, -2, LOCALDEPTH_NONE );
		AddExpressionListOpcodePos( list );
		EmitOpcode( OP_DiscardRef, -1, LOCALDEPTH_NONE );
	} else {
		CompileError( sourcePos.sourcePosValue, "not an array, string, or vector" );
	}
}

static void EmitExpressionListFieldObject( sval_u list, sval_u sourcePos ) {
	sval_u    *item;
	sval_u         *entry;

	item = list.node->node;
	if ( item && item[1].node ) item = NULL;
	if ( item ) {
		entry = item->node;
		EmitExpressionFieldObject( entry[0], entry[1] );
		return;
	}

	CompileError( sourcePos.sourcePosValue, "not an object" );
	EmitExpressionList( list );
}

static void EmitPrimitiveExpression( sval_u node ) {
	sval_u *n = node.node;
	float   f;

	switch ( n[0].type ) {
	case SVAL_EXPRESSION_LIST:
		EmitPrimitiveExpressionList( n[1], n[2] );
		break;
	case SVAL_INTEGER_LITERAL:
		EmitGetInteger( n[1].intValue );
		break;
	case SVAL_FLOAT_LITERAL:
		EmitGetFloat( n[1].floatValue );
		break;
	case SVAL_NEG_INTEGER_LITERAL:
		EmitGetInteger( -n[1].intValue );
		break;
	case SVAL_NEG_FLOAT_LITERAL:
		f = -n[1].floatValue;
		EmitGetFloat( f );
		break;
	case SVAL_STRING:
		EmitGetString( n[1].stringValue );
		break;
	case SVAL_ISTRING:
		EmitGetIString( n[1].stringValue );
		break;
	case SVAL_CALL_VALUE:
		EmitCallExpression( n[1], qfalse );
		break;
	case SVAL_REFERENCE_EXPRESSION:
		EmitVariableExpression( n[1] );
		break;
	case SVAL_UNDEFINED:
		EmitIncTop();
		break;
	case SVAL_SELF:
		EmitSelf();
		break;
	case SVAL_LEVEL:
		EmitLevel();
		break;
	case SVAL_GAME:
		EmitGame();
		break;
	case SVAL_ANIM:
		EmitAnim();
		break;
	case SVAL_SIZE:
		EmitSize( n[1], n[2] );
		break;
	case SVAL_SCRIPT_FUNCTION_NAME:
		EmitGetFunction( n[1], n[2] );
		break;
	case SVAL_EMPTY_ARRAY:
		EmitEmptyArray();
		break;
	case SVAL_ANIM_STRING:
		EmitAnimation( n[1], n[2] );
		break;
	case SVAL_LITERAL_ZERO:
		EmitFalse();
		break;
	case SVAL_LITERAL_ONE:
		EmitTrue();
		break;
	case SVAL_ANIMTREE:
		EmitAnimTree( n[1] );
		break;
	default:
		break;
	}
}

static void EmitBoolOrExpression( sval_u leftNode, sval_u leftSourcePos,
								  sval_u rightNode, sval_u rightSourcePos ) {
	char   *patch;
	char   *end;

	EmitExpression( leftNode );
	EmitOpcode( OP_JumpOnTrueExpr, -1, LOCALDEPTH_NONE );
	AddOpcodePos( leftSourcePos.sourcePosValue );
	EmitInteger( 0 );
	patch = (char *)g_codePos;

	EmitExpression( rightNode );
	EmitCastBool( rightSourcePos );

	end = (char *)TempMalloc( 0 );
	*(int *)patch = (int)( end - patch ) - 4;
}

static void EmitBoolAndExpression( sval_u leftNode, sval_u leftSourcePos,
								   sval_u rightNode, sval_u rightSourcePos ) {
	char   *patch;
	char   *end;

	EmitExpression( leftNode );
	EmitOpcode( OP_JumpOnFalseExpr, -1, LOCALDEPTH_NONE );
	AddOpcodePos( leftSourcePos.sourcePosValue );
	EmitInteger( 0 );
	patch = (char *)g_codePos;

	EmitExpression( rightNode );
	EmitCastBool( rightSourcePos );

	end = (char *)TempMalloc( 0 );
	*(int *)patch = (int)( end - patch ) - 4;
}

static void EmitBinaryOperatorExpression( sval_u leftNode, sval_u rightNode,
										  sval_u opcode, sval_u sourcePos ) {
	EmitExpression( leftNode );
	EmitExpression( rightNode );
	EmitOpcode( (unsigned char)opcode.type, -1, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void EmitBinaryEqualsOperatorExpression( sval_u refNode, sval_u valueNode,
												sval_u opcode, sval_u sourcePos ) {
	g_bConstRefCount = 1;
	EmitVariableExpression( refNode );
	g_bConstRefCount = 0;

	EmitExpression( valueNode );
	EmitOpcode( (unsigned char)opcode.type, -1, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );

#ifdef SINGLEPLAYER
	EmitVariableExpressionRef( refNode, qtrue );
#else
	EmitVariableExpressionRef( refNode );
#endif
	EmitSetVariableField( sourcePos );
}

static void EmitExpression( sval_u node ) {
	sval_u *n = node.node;

	switch ( n[0].type ) {
	case SVAL_PRIMITIVE_EXPRESSION:
		EmitPrimitiveExpression( n[1] );
		break;
	case SVAL_BOOL_OR:
		EmitBoolOrExpression( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_BOOL_AND:
		EmitBoolAndExpression( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_BINARY_OPERATOR:
		EmitBinaryOperatorExpression( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_CAST_BOOL:
		EmitExpression( n[1] );
		EmitCastBool( n[2] );
		break;
	case SVAL_CAST_INT:
		EmitExpression( n[1] );
		EmitCastInt( n[2] );
		break;
	case SVAL_CAST_FLOAT:
		EmitExpression( n[1] );
		EmitCastFloat( n[2] );
		break;
	case SVAL_CAST_STRING:
		EmitExpression( n[1] );
		EmitCastString( n[2] );
		break;
	case SVAL_BOOL_NOT:
		EmitExpression( n[1] );
		EmitBoolNot( n[2] );
		break;
	case SVAL_BOOL_COMPLEMENT:
		EmitExpression( n[1] );
		EmitBoolComplement( n[2] );
		break;
	default:
		break;
	}
}

#ifdef SINGLEPLAYER
static void EmitVariableExpressionRef( sval_u node, unsigned char bCreate )
#else
static void EmitVariableExpressionRef( sval_u node )
#endif
{
	sval_u *n = node.node;

	switch ( n[0].type ) {
	case SVAL_STRING_REF:
		EmitLocalVariableRef( n[1] );
		break;
	case SVAL_ARRAY_REF:
#ifdef SINGLEPLAYER
		EmitArrayVariableRef( n[1], n[2], n[3], n[4],
							  bCreate );
#else
		EmitArrayVariableRef( n[1], n[2], n[3], n[4] );
#endif
		break;
	case SVAL_FIELD_REF:
		EmitFieldVariableRef( n[1], n[2], n[3] );
		break;
	default:
		break;
	}
}

#ifdef SINGLEPLAYER
static void EmitArrayPrimitiveExpressionRef( sval_u node, unsigned char bCreate,
											 sval_u sourcePos )
#else
static void EmitArrayPrimitiveExpressionRef( sval_u node, sval_u sourcePos )
#endif
{
	sval_u *n = node.node;

	switch ( n[0].type ) {
	case SVAL_EXPRESSION_LIST:
#ifdef SINGLEPLAYER
		EmitArrayExpressionListRef( n[1], bCreate, sourcePos );
#else
		EmitArrayExpressionListRef( n[1], sourcePos );
#endif
		break;
	case SVAL_CALL_VALUE:
		EmitCallExpressionRef( n[1] );
		break;
	case SVAL_REFERENCE_EXPRESSION:
#ifdef SINGLEPLAYER
		EmitVariableExpressionRef( n[1], bCreate );
#else
		EmitVariableExpressionRef( n[1] );
#endif
		break;
	case SVAL_GAME:
		EmitGameRef();
		break;
	default:
		CompileError( sourcePos.sourcePosValue, "not an array, string, or vector" );
		EmitPrimitiveExpression( node );
		break;
	}
}

#ifdef SINGLEPLAYER
static void EmitArrayExpressionRef( sval_u node, unsigned char bCreate, sval_u sourcePos )
#else
static void EmitArrayExpressionRef( sval_u node, sval_u sourcePos )
#endif
{
	sval_u *n = node.node;

	if ( n[0].type != SVAL_PRIMITIVE_EXPRESSION ) {
		CompileError( sourcePos.sourcePosValue, "not an array, string, or vector" );
		EmitExpression( node );
		return;
	}
#ifdef SINGLEPLAYER
	EmitArrayPrimitiveExpressionRef( n[1], bCreate, n[2] );
#else
	EmitArrayPrimitiveExpressionRef( n[1], n[2] );
#endif
}

static void EmitPrimitiveExpressionFieldObject( sval_u node, sval_u sourcePos ) {
	sval_u *n = node.node;

	switch ( n[0].type ) {
	case SVAL_EXPRESSION_LIST:
		EmitExpressionListFieldObject( n[1], sourcePos );
		return;
	case SVAL_CALL_VALUE:
		EmitCallExpressionFieldObject( n[1] );
		return;
	case SVAL_REFERENCE_EXPRESSION:
		EmitVariableExpression( n[1] );
		EmitCastFieldObject( n[2] );
		return;
	case SVAL_SELF:
		EmitSelfObject();
		return;
	case SVAL_LEVEL:
		EmitLevelObject();
		return;
	case SVAL_ANIM:
		EmitAnimObject();
		return;
	default:
		break;
	}

	CompileError( sourcePos.sourcePosValue, "not an object" );
	EmitPrimitiveExpression( node );
}

static void EmitExpressionFieldObject( sval_u node, sval_u sourcePos ) {
	sval_u *n = node.node;

	if ( n[0].type != SVAL_PRIMITIVE_EXPRESSION ) {
		CompileError( sourcePos.sourcePosValue, "not an object" );
		EmitExpression( node );
		return;
	}

	EmitPrimitiveExpressionFieldObject( n[1], n[2] );
}

static void ConnectBreakStatements( void ) {
	char                   *here;
	BreakStatementInfo   *patch;

	here = (char *)TempMalloc( 0 );
	for ( patch = currentBreakStatement;
		  patch; patch = patch->next ) {
		*(int *)patch->codePos = (int)( here - patch->codePos );
	}
}

static void ConnectContinueStatements( void ) {
	char                   *here;
	ContinueStatementInfo   *patch;

	EmitNOP();
	here = (char *)TempMalloc( 0 );
	for ( patch = currentContinueStatement;
		  patch; patch = patch->next ) {
		*(int *)patch->codePos = (int)( here - patch->codePos );
	}
}

static bool IsUndefinedPrimitiveExpression( sval_u node ) {
	return node.node[0].type == SVAL_UNDEFINED ? qtrue : qfalse;
}

static bool IsUndefinedExpression( sval_u node ) {
	sval_u         *n = node.node;
	unsigned char   result;

	if ( n[0].type == SVAL_PRIMITIVE_EXPRESSION ) {
		result = IsUndefinedPrimitiveExpression( n[1] );
		return result;
	}
	return 0;
}

static void EmitClearVariableExpression( sval_u node ) {
	sval_u *n = node.node;

	switch ( n[0].type ) {
	case SVAL_STRING_REF:
		EmitClearLocalVariable( n[1] );
		break;
	case SVAL_ARRAY_REF:
		EmitClearArrayVariable( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_FIELD_REF:
		EmitClearFieldVariable( n[1], n[2], n[3], n[4] );
		break;
	default:
		break;
	}
}

static void EmitAssignmentStatement( sval_u refNode, sval_u valueNode,
									 sval_u sourcePos ) {
	if ( IsUndefinedExpression( valueNode ) ) {
		EmitClearVariableExpression( refNode );
		return;
	}

	EmitExpression( valueNode );
#ifdef SINGLEPLAYER
	EmitVariableExpressionRef( refNode, qtrue );
#else
	EmitVariableExpressionRef( refNode );
#endif
	EmitSetVariableField( sourcePos );
}

static void EmitExpressionStatement( sval_u node ) {
	EmitCallExpression( node, qtrue );
}

static void EmitReturnStatement( sval_u node ) {
	EmitExpression( node );
	EmitOpcode( OP_Return, -1, LOCALDEPTH_NONE );
}

static void EmitEndStatement( void ) {
	EmitOpcode( OP_End, 0, LOCALDEPTH_NONE );
}

static void EmitWaitStatement( sval_u timeNode, sval_u timeSourcePos,
							   sval_u opcodeSourcePos ) {
	if ( g_developer_statement != SCR_CODEGEN_INTERN ) {
		CompileError( opcodeSourcePos.sourcePosValue,
					  "wait not allowed in /# ... #/ comment" );
	}

	EmitExpression( timeNode );
	EmitOpcode( OP_Wait, -1, LOCALDEPTH_NONE );
	AddOpcodePos( opcodeSourcePos.sourcePosValue );
	AddOpcodePos( timeSourcePos.sourcePosValue );
}

static void EmitIfStatement( sval_u conditionNode, sval_u bodyNode,
							 sval_u sourcePos ) {
	char   *falsePatch;
	char   *here;

	EmitExpression( conditionNode );
	EmitOpcode( OP_JumpOnFalse, -1, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
	EmitInteger( 0 );
	falsePatch = (char *)g_codePos;

	EmitStatement( bodyNode );
	EmitNOP();
	here = (char *)TempMalloc( 0 );
	*(int *)falsePatch = (int)( here - falsePatch ) - 4;
}

static void EmitIfElseStatement( sval_u conditionNode, sval_u thenNode,
								 sval_u elseNode, sval_u sourcePos ) {
	char   *falsePatch;
	char   *endPatch;
	char   *here;

	EmitExpression( conditionNode );
	EmitOpcode( OP_JumpOnFalse, -1, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
	EmitInteger( 0 );
	falsePatch = (char *)g_codePos;

	EmitStatement( thenNode );
	EmitOpcode( OP_Jump, 0, LOCALDEPTH_NONE );
	EmitInteger( 0 );
	endPatch = (char *)g_codePos;

	here = (char *)TempMalloc( 0 );
	*(int *)falsePatch = (int)( here - falsePatch ) - 4;

	EmitStatement( elseNode );
	EmitNOP();

	here = (char *)TempMalloc( 0 );
	*(int *)endPatch = (int)( here - endPatch );
}

static void EmitWhileStatement( sval_u conditionNode, sval_u bodyNode,
								sval_u conditionSourcePos,
								sval_u loopSourcePos ) {
	unsigned char           breakAllowed;
	unsigned char           breakAllowedDev;
	BreakStatementInfo   *breakList;
	unsigned char           contAllowed;
	unsigned char           contAllowedDev;
	ContinueStatementInfo   *contList;
	char                   *loopStart;
	char                   *falsePatch;
	char                   *jumpPos;
	char                   *here;

	EmitNOP();
	breakAllowed    = bCanBreak;
	breakAllowedDev = bCanIgnoreBreak;
	breakList       = currentBreakStatement;
	bCanBreak    = 0;
	bCanIgnoreBreak = 0;
	contAllowed     = bCanContinue;
	contAllowedDev  = bCanIgnoreContinue;
	contList        = currentContinueStatement;
	bCanContinue     = 0;
	bCanIgnoreContinue  = 0;

	loopStart = (char *)TempMalloc( 0 );
	EmitExpression( conditionNode );
	EmitOpcode( OP_JumpOnFalse, -1, LOCALDEPTH_NONE );
	AddOpcodePos( conditionSourcePos.sourcePosValue );
	EmitInteger( 0 );
	falsePatch = (char *)g_codePos;

	bCanBreak    = 1;
	bCanIgnoreBreak = g_developer_statement != SCR_CODEGEN_INTERN;
	currentBreakStatement       = 0;
	bCanContinue     = 1;
	bCanIgnoreContinue  = g_developer_statement != SCR_CODEGEN_INTERN;
	currentContinueStatement        = 0;
	EmitStatement( bodyNode );
	bCanBreak    = 0;
	bCanIgnoreBreak = 0;
	bCanContinue     = 0;
	bCanIgnoreContinue  = 0;
	ConnectContinueStatements();

	EmitOpcode( OP_JumpBack, 0, LOCALDEPTH_NONE );
	AddOpcodePos( loopSourcePos.sourcePosValue );
	jumpPos = (char *)TempMalloc( 0 );
	EmitInteger( (int)( loopStart - jumpPos ) );

	here = (char *)TempMalloc( 0 );
	*(int *)falsePatch = (int)( here - falsePatch ) - 4;
	ConnectBreakStatements();
	bCanBreak    = breakAllowed;
	bCanIgnoreBreak = breakAllowedDev;
	currentBreakStatement       = breakList;
	bCanContinue     = contAllowed;
	bCanIgnoreContinue  = contAllowedDev;
	currentContinueStatement        = contList;
}

static void EmitDoWhileStatement( sval_u bodyNode, sval_u conditionNode,
								  sval_u conditionSourcePos,
								  sval_u loopSourcePos ) {
	unsigned char           breakAllowed;
	unsigned char           breakAllowedDev;
	BreakStatementInfo   *breakList;
	unsigned char           contAllowed;
	unsigned char           contAllowedDev;
	ContinueStatementInfo   *contList;
	char                   *loopStart;
	char                   *jumpPos;

	EmitNOP();
	breakAllowed    = bCanBreak;
	breakAllowedDev = bCanIgnoreBreak;
	breakList       = currentBreakStatement;
	contAllowed     = bCanContinue;
	contAllowedDev  = bCanIgnoreContinue;
	contList        = currentContinueStatement;
	bCanBreak    = 1;
	bCanIgnoreBreak = g_developer_statement != SCR_CODEGEN_INTERN;
	currentBreakStatement       = 0;
	bCanContinue     = 1;
	bCanIgnoreContinue  = g_developer_statement != SCR_CODEGEN_INTERN;
	currentContinueStatement        = 0;

	loopStart = (char *)TempMalloc( 0 );
	EmitStatement( bodyNode );
	bCanBreak    = 0;
	bCanIgnoreBreak = 0;
	bCanContinue     = 0;
	bCanIgnoreContinue  = 0;
	ConnectContinueStatements();

	EmitExpression( conditionNode );
	EmitOpcode( OP_JumpOnTrueBack, -1, LOCALDEPTH_NONE );
	AddOpcodePos( loopSourcePos.sourcePosValue );
	AddOpcodePos( conditionSourcePos.sourcePosValue );
	jumpPos = (char *)TempMalloc( 0 );
	EmitInteger( (int)( loopStart - jumpPos ) );

	ConnectBreakStatements();
	bCanBreak    = breakAllowed;
	bCanIgnoreBreak = breakAllowedDev;
	currentBreakStatement       = breakList;
	bCanContinue     = contAllowed;
	bCanIgnoreContinue  = contAllowedDev;
	currentContinueStatement        = contList;
}

static void EmitForStatement( sval_u initNode, sval_u conditionNode,
							  sval_u incrementNode, sval_u bodyNode,
							  sval_u conditionSourcePos,
							  sval_u loopSourcePos ) {
	unsigned char           breakAllowed;
	unsigned char           breakAllowedDev;
	BreakStatementInfo   *breakList;
	unsigned char           contAllowed;
	unsigned char           contAllowedDev;
	ContinueStatementInfo   *contList;
	char                   *loopStart;
	char                   *falsePatch;
	char                   *jumpPos;
	char                   *here;

	breakAllowed    = bCanBreak;
	breakAllowedDev = bCanIgnoreBreak;
	breakList       = currentBreakStatement;
	bCanBreak    = 0;
	bCanIgnoreBreak = 0;
	contAllowed     = bCanContinue;
	contAllowedDev  = bCanIgnoreContinue;
	contList        = currentContinueStatement;
	bCanContinue     = 0;
	bCanIgnoreContinue  = 0;

	EmitStatement( initNode );
	EmitNOP();
	loopStart = (char *)TempMalloc( 0 );

	if ( conditionNode.node[0].type == SVAL_FOR_CONDITION ) {
		EmitExpression( conditionNode.node[1] );
		EmitOpcode( OP_JumpOnFalse, -1, LOCALDEPTH_NONE );
		AddOpcodePos( conditionSourcePos.sourcePosValue );
		EmitInteger( 0 );
		falsePatch = (char *)g_codePos;
	} else {
		falsePatch = NULL;
	}

	bCanBreak    = 1;
	bCanIgnoreBreak = g_developer_statement != SCR_CODEGEN_INTERN;
	currentBreakStatement       = 0;
	bCanContinue     = 1;
	bCanIgnoreContinue  = g_developer_statement != SCR_CODEGEN_INTERN;
	currentContinueStatement        = 0;
	EmitStatement( bodyNode );
	bCanBreak    = 0;
	bCanIgnoreBreak = 0;
	bCanContinue     = 0;
	bCanIgnoreContinue  = 0;
	ConnectContinueStatements();
	EmitStatement( incrementNode );

	EmitOpcode( OP_JumpBack, 0, LOCALDEPTH_NONE );
	AddOpcodePos( loopSourcePos.sourcePosValue );
	jumpPos = (char *)TempMalloc( 0 );
	EmitInteger( (int)( loopStart - jumpPos ) );

	if ( falsePatch ) {
		here = (char *)TempMalloc( 0 );
		*(int *)falsePatch = (int)( here - falsePatch ) - 4;
	}

	ConnectBreakStatements();
	bCanBreak    = breakAllowed;
	bCanIgnoreBreak = breakAllowedDev;
	currentBreakStatement       = breakList;
	bCanContinue     = contAllowed;
	bCanIgnoreContinue  = contAllowedDev;
	currentContinueStatement        = contList;
}

static void EmitIncStatement( sval_u refNode, sval_u sourcePos ) {
#ifdef SINGLEPLAYER
	EmitVariableExpressionRef( refNode, qfalse );
#else
	EmitVariableExpressionRef( refNode );
#endif
	EmitOpcode( OP_Inc, 1, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
	EmitSetVariableField( sourcePos );
}

static void EmitDecStatement( sval_u refNode, sval_u sourcePos ) {
#ifdef SINGLEPLAYER
	EmitVariableExpressionRef( refNode, qfalse );
#else
	EmitVariableExpressionRef( refNode );
#endif
	EmitOpcode( OP_Dec, 1, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
	EmitSetVariableField( sourcePos );
}

static void EmitFormalParameterListRefInternal( sval_u *item ) {
	for ( item = item[1].node; item; item = item[1].node ) {
		EmitSafeSetVariableField( item->node[0],
								  item->node[1] );
	}
}

static void EmitFormalWaittillParameterListRefInternal( sval_u *item ) {
	for ( item = item[1].node; item; item = item[1].node ) {
		EmitSafeSetWaittillVariableField(
			item->node[0],
			item->node[1] );
	}
}

static void EmitWaittillStatement( sval_u objectNode, sval_u listNode,
								   sval_u objectSourcePos,
								   sval_u opcodeSourcePos ) {
	sval_u    *eventItem;

	if ( g_developer_statement != SCR_CODEGEN_INTERN ) {
		CompileError( opcodeSourcePos.sourcePosValue,
					  "waittill not allowed in developer script" );
	}

	eventItem = listNode.node->node[1].node;
	EmitExpression( eventItem->node[0] );
	EmitPrimitiveExpression( objectNode );
	EmitOpcode( OP_WaitTill, -2, LOCALDEPTH_NONE );
	AddOpcodePos( opcodeSourcePos.sourcePosValue );
	AddOpcodePos( eventItem->node[1].sourcePosValue );
	AddOpcodePos( objectSourcePos.sourcePosValue );
	EmitFormalWaittillParameterListRefInternal( eventItem );
	EmitOpcode( OP_EndWaittill, 0, LOCALDEPTH_NONE );
}

static void EmitWaittillmatchStatement( sval_u objectNode, sval_u listNode,
										sval_u objectSourcePos,
										sval_u opcodeSourcePos ) {
	sval_u    *eventItem;
	sval_u    *item;
	int             matchCount;

	if ( g_developer_statement != SCR_CODEGEN_INTERN ) {
		CompileError( opcodeSourcePos.sourcePosValue, "waittillmatch not allowed in developer script" );
	}

	matchCount = 0;
	item = listNode.node->node[1].node;
	for ( ;; ) {
		item = item[1].node;
		if ( !item ) {
			break;
		}
		EmitExpression( item->node[0] );
		matchCount++;
	}

	eventItem = listNode.node->node[1].node;
	EmitExpression( eventItem->node[0] );
	EmitPrimitiveExpression( objectNode );
	EmitOpcode( OP_WaitTillMatch, -2 - matchCount, LOCALDEPTH_NONE );
	AddOpcodePos( opcodeSourcePos.sourcePosValue );
	AddOpcodePos( eventItem->node[1].sourcePosValue );
	AddOpcodePos( objectSourcePos.sourcePosValue );

	for ( ;; ) {
		eventItem = eventItem[1].node;
		if ( !eventItem ) {
			break;
		}
		AddOpcodePos( eventItem->node[1].sourcePosValue );
	}

	EmitByte( (unsigned char)matchCount );
	EmitOpcode( OP_EndWaittill, 0, LOCALDEPTH_NONE );
}

static void EmitNotifyStatement( sval_u objectNode, sval_u list,
								 sval_u objectSourcePos, sval_u opcodeSourcePos ) {
	sval_u    *item;
	sval_u    *lastItem;
	int             argCount;

	EmitOpcode( OP_VoidCodepos, 1, LOCALDEPTH_NONE );

	argCount = 0;
	lastItem = NULL;
	for ( item = list.node->node; item; item = item[1].node ) {
		lastItem = item;
		EmitExpression( item->node[0] );
		argCount++;
	}

	EmitPrimitiveExpression( objectNode );
	EmitOpcode( OP_Notify, -2 - argCount, LOCALDEPTH_NONE );
	AddOpcodePos( opcodeSourcePos.sourcePosValue );
	AddOpcodePos( lastItem->node[1].sourcePosValue );
	AddOpcodePos( objectSourcePos.sourcePosValue );
}

static void EmitEndOnStatement( sval_u objectNode, sval_u eventNode,
								sval_u objectSourcePos, sval_u opcodeSourcePos ) {
	EmitExpression( eventNode );
	EmitPrimitiveExpression( objectNode );
	EmitOpcode( OP_EndOn, -2, LOCALDEPTH_NONE );
	AddOpcodePos( opcodeSourcePos.sourcePosValue );
	AddOpcodePos( objectSourcePos.sourcePosValue );
}

static int CompareCaseInfo( const void *a, const void *b ) {
	const scrCaseTableEntry_t  *left  = (const scrCaseTableEntry_t *)a;
	const scrCaseTableEntry_t  *right = (const scrCaseTableEntry_t *)b;

	if ( left->value > right->value ) {
		return -1;
	}
	return left->value < right->value;
}

static void EmitCaseStatementInfo( unsigned int value, sval_u sourcePos ) {
	CaseStatementInfo    *record;

	if ( g_developer_statement == SCR_CODEGEN_DISCARD ) {
		return;
	}

	record = (CaseStatementInfo *)
		Hunk_AllocateTempMemoryHighInternal( (int)sizeof( CaseStatementInfo ) );
	record->name   = value;
	record->codePos = (unsigned int)TempMalloc( 0 );
	if ( g_developer_statement == SCR_CODEGEN_RELOCATE ) {
		record->codePos += ( (int)g_dev_codePos - g_begin_pos );
	}
	record->sourcePos = sourcePos.sourcePosValue;
	record->next      = currentCaseStatement;
	currentCaseStatement = record;
}

static void EmitCaseStatement( sval_u valueNode, sval_u sourcePos ) {
	sval_u         *n = valueNode.node;
	unsigned int    caseValue;
	int             integerValue;
	unsigned short stringValue;

	switch ( n[0].type ) {
	case SVAL_INTEGER_LITERAL:
		caseValue = n[1].intValue;
		integerValue = (int)caseValue;
		if ( (unsigned int)( integerValue + SCR_CASE_TEST_BIAS ) > SCR_CASE_TEST_MAX ) {
			CompileError( sourcePos.sourcePosValue,
						  va( "case index %d out of range", integerValue ) );
			return;
		}
		caseValue = ( caseValue + SCR_CASE_ENCODE_BIAS )
				  & SCR_CASE_ENCODE_MASK;
		break;
	case SVAL_STRING:
		stringValue = n[1].stringValue;
		caseValue = stringValue;
		CompileTransferRefToString( stringValue, SCR_STRING_USAGE_CASE );
		break;
	default:
		CompileError( sourcePos.sourcePosValue, "case expression must be an int or string" );
		EmitPrimitiveExpression( valueNode );
		return;
	}

	if ( !bCanCase ) {
		CompileError( sourcePos.sourcePosValue, "illegal case statement" );
		return;
	}
	if ( !bCanIgnoreCase
		 && g_developer_statement != SCR_CODEGEN_INTERN ) {
		CompileError( sourcePos.sourcePosValue,
					  "cannot use /# ... #/ comments directly around a case statement" );
		return;
	}

	EmitCaseStatementInfo( caseValue, sourcePos );
}

static void EmitDefaultStatement( sval_u sourcePos ) {
	if ( !bCanCase ) {
		CompileError( sourcePos.sourcePosValue, "illegal default statement" );
		return;
	}
	EmitCaseStatementInfo( 0, sourcePos );
}

extern "C" void     qsort_m( void *base, unsigned int count, unsigned int width,
							 int ( *compare )( const void *, const void * ) );

static void EmitSwitchStatement( sval_u valueNode, sval_u bodyNode, sval_u sourcePos ) {
	unsigned char           caseAllowed;
	unsigned char           caseAllowedDev;
	CaseStatementInfo        *caseList;
	unsigned char           breakAllowed;
	unsigned char           breakAllowedDev;
	BreakStatementInfo   *breakList;
	char                   *tablePatch;
	scrCaseTableEntry_t    *table;
	CaseStatementInfo        *record;
	int                     caseCount;

	caseAllowed    = bCanCase;
	caseAllowedDev = bCanIgnoreCase;
	caseList       = currentCaseStatement;
	bCanCase     = 0;
	bCanIgnoreCase  = 0;
	breakAllowed    = bCanBreak;
	breakAllowedDev = bCanIgnoreBreak;
	breakList       = currentBreakStatement;
	bCanBreak    = 0;
	bCanIgnoreBreak = 0;

	EmitExpression( valueNode );
	EmitOpcode( OP_Switch, -1, LOCALDEPTH_NONE );
	EmitInteger( 0 );
	tablePatch = (char *)g_codePos;

	bCanCase     = 1;
	bCanIgnoreCase  =
		(unsigned char)( g_developer_statement != SCR_CODEGEN_INTERN );
	currentCaseStatement        = 0;
	bCanBreak    = 1;
	bCanIgnoreBreak = bCanIgnoreCase;
	currentBreakStatement       = 0;

	EmitStatement( bodyNode );

	bCanCase     = 0;
	bCanIgnoreCase  = 0;
	bCanBreak    = 0;
	bCanIgnoreBreak = 0;

	EmitOpcode( OP_EndSwitch, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
	EmitShort( 0 );

	table = (scrCaseTableEntry_t *)TempMalloc( 0 );
	*(int *)tablePatch = (int)( (char *)table - tablePatch );

	caseCount = 0;
	record = currentCaseStatement;
	while ( record ) {
		EmitInteger( (int)record->name );
		EmitInteger( (int)record->codePos );
		caseCount++;
		record = record->next;
	}

	*(unsigned short *)( (char *)table - 2 ) = (unsigned short)caseCount;
	qsort_m( table, (unsigned int)caseCount, sizeof( scrCaseTableEntry_t ), CompareCaseInfo );

	while ( caseCount > 1 ) {
		if ( table[0].value == table[1].value ) {
			record = currentCaseStatement;
			while ( record ) {
				if ( record->name == table[0].value ) {
					CompileError( record->sourcePos, "duplicate case expression" );
				}
				record = record->next;
			}
		}
		table++;
		caseCount--;
	}

	ConnectBreakStatements();

	bCanCase     = caseAllowed;
	bCanIgnoreCase  = caseAllowedDev;
	currentCaseStatement        = caseList;
	bCanBreak    = breakAllowed;
	bCanIgnoreBreak = breakAllowedDev;
	currentBreakStatement       = breakList;
}

static void EmitBreakStatement( sval_u sourcePos ) {
	BreakStatementInfo   *patch;

	if ( !bCanBreak ) {
		CompileError( sourcePos.sourcePosValue, "illegal break statement" );
		return;
	}
	if ( !bCanIgnoreBreak
		 && g_developer_statement != SCR_CODEGEN_INTERN ) {
		CompileError( sourcePos.sourcePosValue,
					  "cannot use /# ... #/ comments directly around a break statement" );
		return;
	}

	EmitOpcode( OP_Jump, 0, LOCALDEPTH_NONE );
	EmitInteger( 0 );

	patch = (BreakStatementInfo *)
		Hunk_AllocateTempMemoryHighInternal( (int)sizeof( BreakStatementInfo ) );
	patch->codePos = (char *)g_codePos;
	patch->next    = currentBreakStatement;
	currentBreakStatement = patch;
}

static void EmitContinueStatement( sval_u sourcePos ) {
	ContinueStatementInfo   *patch;

	if ( !bCanContinue ) {
		CompileError( sourcePos.sourcePosValue, "illegal continue statement" );
		return;
	}
	if ( !bCanIgnoreContinue
		 && g_developer_statement != SCR_CODEGEN_INTERN ) {
		CompileError( sourcePos.sourcePosValue,
					  "cannot use /# ... #/ comments directly around a continue statement" );
		return;
	}

	EmitOpcode( OP_Jump, 0, LOCALDEPTH_NONE );
	EmitInteger( 0 );

	patch = (ContinueStatementInfo *)
		Hunk_AllocateTempMemoryHighInternal( (int)sizeof( ContinueStatementInfo ) );
	patch->codePos = (char *)g_codePos;
	patch->next    = currentContinueStatement;
	currentContinueStatement = patch;
}

static void EmitStatement( sval_u node ) {
	sval_u *n = node.node;

	switch ( n[0].type ) {
	case SVAL_ASSIGNMENT_STATEMENT:
		EmitAssignmentStatement( n[1], n[2], n[3] );
		break;
	case SVAL_CALL_STATEMENT:
		EmitExpressionStatement( n[1] );
		break;
	case SVAL_RETURN_VALUE_STATEMENT:
		EmitReturnStatement( n[1] );
		break;
	case SVAL_RETURN_STATEMENT:
		EmitEndStatement();
		break;
	case SVAL_WAIT_STATEMENT:
		EmitWaitStatement( n[1], n[2], n[3] );
		break;
	case SVAL_IF_STATEMENT:
		EmitIfStatement( n[1], n[2], n[3] );
		break;
	case SVAL_IF_ELSE_STATEMENT:
		EmitIfElseStatement( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_WHILE_STATEMENT:
		EmitWhileStatement( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_DO_WHILE_STATEMENT:
		EmitDoWhileStatement( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_FOR_STATEMENT:
		EmitForStatement( n[1], n[2], n[3], n[4], n[5], n[6] );
		break;
	case SVAL_INC_STATEMENT:
		EmitIncStatement( n[1], n[2] );
		break;
	case SVAL_DEC_STATEMENT:
		EmitDecStatement( n[1], n[2] );
		break;
	case SVAL_REF_ASSIGNMENT_STATEMENT:
		EmitBinaryEqualsOperatorExpression( n[1], n[2], n[3],
												n[4] );
		break;
	case SVAL_STATEMENT_BLOCK:
		EmitStatementList( n[1] );
		break;
	case SVAL_DEVELOPER_BLOCK:
		EmitDeveloperStatementList( n[1], n[2] );
		break;
	case SVAL_WAITTILL_STATEMENT:
		EmitWaittillStatement( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_WAITTILLMATCH_STATEMENT:
		EmitWaittillmatchStatement( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_NOTIFY_STATEMENT:
		EmitNotifyStatement( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_ENDON_STATEMENT:
		EmitEndOnStatement( n[1], n[2], n[3], n[4] );
		break;
	case SVAL_SWITCH_STATEMENT:
		EmitSwitchStatement( n[1], n[2], n[3] );
		break;
	case SVAL_CASE_STATEMENT:
		EmitCaseStatement( n[1], n[2] );
		break;
	case SVAL_DEFAULT_STATEMENT:
		EmitDefaultStatement( n[1] );
		break;
	case SVAL_BREAK_STATEMENT:
		EmitBreakStatement( n[1] );
		break;
	case SVAL_CONTINUE_STATEMENT:
		EmitContinueStatement( n[1] );
		break;
	default:
		break;
	}
}

static void EmitStatementList( sval_u block ) {
	sval_u    *item;

	for ( item = block.node->node[1].node; item; item = item[1].node ) {
		EmitStatement( item[0] );
	}
}

static void Scr_TransferToDeveloperBuffer( void ) {
	char   *tempEnd;
	int     byteCount;
	int     usedBytes;

	tempEnd   = (char *)TempMalloc( 0 );
	byteCount = (int)( tempEnd - (char *)g_begin_pos );
	usedBytes = g_dev_codePos - g_dev_op_buf;

	if ( usedBytes + byteCount > SCR_DEV_OP_BUF_SIZE ) {
		Com_Error( ERR_DROP,
				   "max developer script size exceeded - increase DEV_OP_BUF_SIZE" );
	}

	Com_Memcpy( (void *)g_dev_codePos,
				(const void *)g_begin_pos, (size_t)byteCount );
	g_dev_codePos += byteCount;
}

static void Scr_TransferStatementListToDeveloperBuffer( void ) {
	int         savedChecksum;
	int         codeOffset;
	int         oldCapacity;
	int         newCapacity;
	char      **newTable;

	savedChecksum = scr_checksum;
	EmitOpcode( OP_DevBlockDeferred, 0, LOCALDEPTH_NONE );
	codeOffset = g_begin_pos - scr_programBuffer;
	scr_checksum = savedChecksum;

	if ( codeOffset >= g_dev_op_lookup_size ) {
		newCapacity = g_dev_op_lookup_size * 2;
		if ( newCapacity <= codeOffset ) {
			newCapacity = codeOffset * 2;
		}

		newTable = (char **)Z_MallocInternal( newCapacity * (int)sizeof( char * ) );
		oldCapacity = g_dev_op_lookup_size;
		Com_Memcpy( newTable, (const void *)g_dev_op_lookup,
					(size_t)oldCapacity * sizeof( char * ) );
		Com_Memset( &newTable[g_dev_op_lookup_size], 0,
					(size_t)( newCapacity - g_dev_op_lookup_size ) * sizeof( char * ) );

		g_dev_op_lookup_size = newCapacity;
		Z_FreeInternal( (void *)g_dev_op_lookup );
		g_dev_op_lookup = (void *)newTable;
	}

	( (char **)g_dev_op_lookup )[codeOffset] =
		(char *)g_dev_codePos;

	Scr_TransferToDeveloperBuffer();
	TempMemorySetPos( (void *)g_begin_pos );
}

static void EmitDeveloperStatementList( sval_u block, sval_u sourcePos ) {
	int     savedChecksum;
	void   *tempMark;

	if ( g_developer_statement != SCR_CODEGEN_INTERN ) {
		CompileError( sourcePos.sourcePosValue, "cannot recurse /#" );
	}

	savedChecksum = scr_checksum;

	if ( !scr_developer_script ) {
		tempMark = TempMalloc( 0 );
		g_developer_statement = SCR_CODEGEN_DISCARD;
		EmitStatementList( block );
		TempMemorySetPos( tempMark );
	} else {
		if ( !g_in_developer_statement ) {
			EmitOpcode( OP_DevBlockBegin, 0, LOCALDEPTH_NONE );
			g_begin_pos = g_codePos;
		}
		g_developer_statement = SCR_CODEGEN_RELOCATE;
		EmitStatementList( block );
		g_in_developer_statement = 1;
	}

	g_developer_statement = SCR_CODEGEN_INTERN;
	scr_checksum = savedChecksum;
}

void Scr_InitDeveloperOpcodes( void ) {
	if ( !scr_developer_script ) {
		return;
	}

	g_dev_op_buf   = Z_MallocInternal( SCR_DEV_OP_BUF_SIZE );
	g_dev_op_lookup_size   = SCR_DEV_PATCH_CAPACITY;
	g_dev_op_lookup =
		Z_MallocInternal( SCR_DEV_PATCH_CAPACITY * (int)sizeof( char * ) );
	Com_Memset( (void *)g_dev_op_lookup, 0,
				SCR_DEV_PATCH_CAPACITY * sizeof( char * ) );

	g_dev_codePos = (char *)g_dev_op_buf;
	Com_Memset( g_int_pos, 0, sizeof( g_int_pos ) );
	g_canonical_string_list   = 0;
}

void Scr_InsertDeveloperOpcodes( void ) {
	int                 codeOffset;
	char               *patch;
	scrStringFixup_t   *fixup;
	scrStringFixup_t   *next;
	unsigned short      string;

	if ( !scr_developer_script ) {
		return;
	}

	for ( codeOffset = 0; codeOffset < g_dev_op_lookup_size; codeOffset++ ) {
		patch = ( (char **)g_dev_op_lookup )[codeOffset];
		if ( patch ) {
			*patch = ( (char *)scr_programBuffer )[codeOffset];
			( (char *)scr_programBuffer )[codeOffset] = (char)OP_DevBlockBegin;
		}
	}

	while ( g_canonical_string_list ) {
		fixup = g_canonical_string_list;
		if ( *fixup->codePos ) {
			*fixup->codePos = SL_TransferToCanonicalString( *fixup->codePos );
		}
		next = fixup->next;
		Z_FreeInternal( fixup );
		g_canonical_string_list = next;
	}
}

void Scr_ShutdownDeveloperOpcodes( void ) {
	if ( !scr_developer_script ) {
		return;
	}

	if ( g_dev_op_buf ) {
		Z_FreeInternal( (void *)g_dev_op_buf );
		g_dev_op_buf = 0;
	}
	if ( g_dev_op_lookup ) {
		Z_FreeInternal( (void *)g_dev_op_lookup );
		g_dev_op_lookup = 0;
	}
}

static void EmitFormalParameterListRef( sval_u exprlist, sval_u sourcePos ) {
	EmitFormalParameterListRefInternal( exprlist.node->node );
	EmitOpcode( OP_CheckClearParams, 0, LOCALDEPTH_NONE );
	AddOpcodePos( sourcePos.sourcePosValue );
}

static void SpecifyThread( sval_u node ) {
	sval_u         *n = node.node;

	switch ( n[0].type ) {
	case SVAL_FUNCTION_DEFINITION:
		SpecifyThreadPosition( GetObject( GetVariable( g_fileId, n[1].stringValue ) ), n[4] );
		break;
	case SVAL_DEVELOPER_FUNCTION_DEF:
		SpecifyDeveloperThreadPosition( GetObject( GetVariable( g_fileId, n[1].stringValue ) ), n[4] );
		break;
	}
}

static void EmitThreadInternal( sval_u node, sval_u sourcePos ) {
	sval_u *n = node.node;

	AddOpcodePos( sourcePos.sourcePosValue );

	g_cumulOffset   = 0;
	g_maxOffset     = 0;
	g_maxCallOffset = 0;

	CompileTransferRefToString( n[1].stringValue, SCR_STRING_USAGE_FUNCTION );
	EmitFormalParameterListRef( n[2], sourcePos );
	EmitStatementList( n[3] );
	EmitOpcode( OP_End, 0, LOCALDEPTH_NONE );

	if ( g_maxOffset
	   + SCR_LOCAL_SLOT_WIDTH * g_maxCallOffset
	   >= SCR_OPERAND_STACK_LIMIT ) {
		CompileError( sourcePos.sourcePosValue, "function exceeds operand stack size" );
	}
}

static void EmitNormalThread( sval_u node, sval_u sourcePos ) {
	sval_u         *n = node.node;
	unsigned short  functionObject;

	functionObject = FindObject( FindVariable(
		g_fileId, n[1].stringValue ) );
	SetThreadPosition( functionObject );
	EmitThreadInternal( node, sourcePos );
}

static void EmitDeveloperThread( sval_u node, sval_u sourcePos ) {
	sval_u         *n = node.node;
	int             savedChecksum;
	unsigned short  functionObject;

	if ( g_developer_statement != SCR_CODEGEN_INTERN ) {
		CompileError( sourcePos.sourcePosValue, "cannot recurse /#" );
	}

	g_begin_pos = (int)TempMalloc( 0 );
	savedChecksum = scr_checksum;

	if ( !scr_developer_script ) {
		g_developer_statement = SCR_CODEGEN_DISCARD;
		EmitThreadInternal( node, sourcePos );
	} else {
		g_developer_statement = SCR_CODEGEN_RELOCATE;
		functionObject = FindObject( FindVariable(
			g_fileId, n[1].stringValue ) );
		SetDeveloperThreadPosition( functionObject, n[4] );
		EmitThreadInternal( node, sourcePos );
		Scr_TransferToDeveloperBuffer();
	}

	g_developer_statement = SCR_CODEGEN_INTERN;
	TempMemorySetPos( (void *)g_begin_pos );
	scr_checksum = savedChecksum;
}

static void EmitThread( sval_u node, sval_u sourcePos ) {
	sval_u         *n = node.node;

	switch ( n[0].type ) {
	case SVAL_FUNCTION_DEFINITION:
		EmitNormalThread( node, sourcePos );
		break;
	case SVAL_DEVELOPER_FUNCTION_DEF:
		EmitDeveloperThread( node, sourcePos );
		break;
	case SVAL_USING_ANIMTREE:
		Scr_UsingTree( SL_ConvertToString( n[1].stringValue ), n[2].sourcePosValue );
		CompileRemoveRefToString( n[1].stringValue );
		break;
	}
}

static void EmitThreadList( sval_u block ) {
	sval_u    *item;

	for ( item = block.node->node[1].node; item; item = item[1].node ) {
		SpecifyThread( item->node[0] );
	}
	for ( item = block.node->node[1].node; item; item = item[1].node ) {
		EmitThread( item->node[0],
					item->node[1] );
	}
}

void ScriptCompile( sval_u parseTree, unsigned short currentFunctionRoot ) {
	PrecacheEntry    *pendingLoads;
	int                 pendingCount;
	int                 index;
	const char         *filename;

	g_fileId = currentFunctionRoot;

	g_codePos        = (int)TempMalloc( 0 );
	g_bConstRefCount   = 0;
	g_animTreeIndex  = 0;
	g_developer_statement    = SCR_CODEGEN_INTERN;
	g_in_developer_statement = 0;

	pendingCount = g_far_function_count;
	pendingLoads = pendingCount
		? (PrecacheEntry *)_alloca( pendingCount * sizeof( PrecacheEntry ) )
		: NULL;
	g_precachescriptList = pendingLoads;

	EmitOpcode( OP_End, 0, LOCALDEPTH_NONE );
	EmitThreadList( parseTree.node[1] );

	scr_programLen =
		(int)( (char *)TempMalloc( 0 ) - (char *)scr_programBuffer );

	AdjustFunctionAddresses();

	Hunk_ConvertTempToPermLowInternal();
	Hunk_ClearTempMemoryHigh();

	pendingCount = g_far_function_count;
	for ( index = 0; index < pendingCount; index++ ) {
		filename = SL_ConvertToString( pendingLoads[index].filename );
		if ( !Scr_LoadScript( filename ) ) {
			CompileError( pendingLoads[index].sourcePos,
						  "Could not find script '%s'",
						  SL_ConvertToString( pendingLoads[index].filename ) );
		}
		SL_RemoveRefToString( pendingLoads[index].filename );
	}
}
