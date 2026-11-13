/*
 * Private interface of the script system (script/scr_*).
 *
 * The .cpp files are C++ for the script error exception and a few overloads;
 * what is used from C has C linkage.
 */

#ifndef __SCR_LOCAL_H__
#define __SCR_LOCAL_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "../qcommon/qcommon.h"

/*
 * ---------------------------------------------------------------------------
 * Script memory tree (scr_memorytree.cpp)
 * ---------------------------------------------------------------------------
 *
 * A buddy allocator over a fixed 512K arena of 8-byte blocks.  Every script
 * allocation is identified by a 16-bit block index, which is what makes a
 * script string or variable handle fit in a word.
 *
 * The free blocks of each power-of-two bucket are in a treap, ordered by block
 * index and heap-ordered by MT_GetScore.
 *
 * MT_Init caches &nodes[0] in mt_buffer, and the arena is read
 * through it.
 */

#define SCR_MT_BLOCK_COUNT      0x10000     /* 65536 blocks */
#define SCR_MT_BLOCK_SIZE       8
#define SCR_MT_MAX_BUCKET       16
#define SCR_MT_BUCKET_COUNT     (SCR_MT_MAX_BUCKET + 1)
#define SCR_MT_LOOKUP_COUNT     256
#define SCR_MT_MAX_ALLOC_SIZE   0x10000

typedef struct MemoryNode {
	unsigned short  left;
	unsigned short  right;
	unsigned int    padding;
} MemoryNode;

extern MemoryNode       nodes[SCR_MT_BLOCK_COUNT];
extern int              mt_buffer;           /* &nodes[0] */

/* parse nodes are passed by value as this union; a node is an array of them, its
   first element the type.  A list is { first, last } of { value, next } cells. */
typedef union sval_u {
	int              type;
	unsigned short   stringValue;
	int              intValue;
	float            floatValue;
	unsigned int     sourcePosValue;
	union sval_u    *node;
} sval_u;
extern int              g_totalAllocBuckets;

void            MT_Init( void );
unsigned short  MT_AllocIndex( int size, int type );
void            MT_FreeIndex( unsigned short blockIndex, unsigned int size );
void           *MT_Alloc( int size, int type );
void            MT_Free( void *p, unsigned int size );
qboolean        MT_Realloc( int oldSize, int newSize );
void            MT_DumpTree( void );
int             Scr_GetStringUsage( void );

/*
 * ---------------------------------------------------------------------------
 * Script string list (scr_stringlist.cpp)
 * ---------------------------------------------------------------------------
 *
 * Every string the VM has ever seen is interned exactly once in the memory
 * tree and referred to by its 16-bit block index ("string handle").  A 16384
 * entry open-addressed table with an intrusive free list maps hash -> handle.
 *
 * Slot 0 is not a hash bucket: slot0.status_next is the head of the free-slot
 * list and slot0.str its tail.  A slot's two flag bits mean:
 *
 *   0x8000  occupied, and this slot is the head of its hash chain
 *   0x4000  occupied, chained off some other slot's hash
 *   0x0000  free -- status_next/str are the free list's next/prev
 *
 * The entry for handle h (RefString) sits at nodes[h]; its user field is
 * the per-usage ownership mask that SL_ShutdownSystem sweeps.
 */

#define SCR_STRING_HASH_SLOT_COUNT      16384
#define SCR_STRING_HASH_SLOT_MASK       0x3FFF
#define SCR_STRING_HASH_LINK_MASK       0x3FFF
#define SCR_STRING_HASH_FLAGS_MASK      0xC000
#define SCR_STRING_HASH_OCCUPIED        0x8000
#define SCR_STRING_HASH_CHAINED         0x4000
#define SCR_STRING_HASH_EMPTY           0x0000
#define SCR_STRING_HASH_FIRST_SLOT      1
#define SCR_STRING_HASH_MULTIPLIER      31
#define SCR_STRING_HASH_SHORT_LIMIT     0x100
#define SCR_STRING_ENTRY_HEADER_SIZE    4
#define SCR_STRING_FORMAT_BUFFER_SIZE   128
#define SCR_STRING_CANONICAL_LIMIT      0x400

/* usage masks -- the "user" argument of SL_GetString and friends */
#define SCR_STRING_USER_SCRIPT          1
#define SCR_STRING_USER_CANONICAL       2

typedef struct RefString {
	unsigned short  refCount;
	unsigned char   byteLen;
	unsigned char   user;
	char            str[1];        /* runs on into the following blocks */
} RefString;

typedef struct HashEntry {
	unsigned short  status_next;
	union {
		unsigned short  prev;
		unsigned short  str;
	} u;
} HashEntry;

void            SL_Init( void );
const char     *SL_ConvertToString( unsigned short handle );
unsigned short  SL_ConvertFromString( const char *text );
unsigned short  SL_FindStringOfLen( const char *text, unsigned int size );
unsigned short  SL_FindString( const char *text );
unsigned short  SL_FindLowercaseString( const char *text );
unsigned short  SL_GetStringOfLen( const char *text, unsigned char user,
								   unsigned int size, int type );
unsigned short  SL_GetString_( const char *text, unsigned char user, int type );
unsigned short  SL_GetString( const char *text, unsigned char user );
unsigned short  SL_GetLowercaseStringOfLen( const char *text, unsigned char user,
											unsigned int size, int type );
unsigned short  SL_GetLowercaseString_( const char *text, unsigned char user,
										int type );
unsigned short  SL_GetLowercaseString( const char *text, unsigned char user );
void            SL_AddRefToString( unsigned short handle );
void            SL_RemoveRefToString( unsigned short handle );
void            SL_RemoveRefToStringOfLen( unsigned short handle,
										   unsigned int size );
void            SL_TransferRefToString( unsigned short handle,
										unsigned char usage );
void            SL_ShutdownSystem( unsigned char usage );
void            Scr_SetString( unsigned short *slot, unsigned short value );
unsigned short  Scr_AllocString( const char *text );
unsigned short  SL_GetStringForFloat( float value );
unsigned short  SL_GetStringForInt( int value );
unsigned short  SL_GetStringForVector( const float *v );
unsigned short  Scr_CreateCanonicalFilename( const char *filename );

/*
 * ---------------------------------------------------------------------------
 * Script temp memory (scr_tempmemory.cpp)
 * ---------------------------------------------------------------------------
 * A bump allocator on top of the hunk's temp-memory region.  The compiler uses
 * it for the parse tree, which is thrown away wholesale after each GSC file.
 */

void            TempMemoryReset( void );
void           *TempMalloc( int len );
void            TempMemorySetPos( void *pos );

/*
 * ---------------------------------------------------------------------------
 * Script variable system (scr_variable.cpp)
 * ---------------------------------------------------------------------------
 *
 * Two parallel fixed arrays of 65536 entries, and everything in the VM is a
 * 16-bit index into them: scrVarIndirections[] are the handles, scrVarNodes[]
 * the nodes.  Almost every function deals in node indices; the hash table and
 * the sibling lists deal in handle indices.  Handle h names node
 * scrVarIndirections[h].id, and the mapping is only the identity until
 * MakeVariableExternal swaps a pair to unhook a variable from its bucket
 * without moving the node its value lives in.
 *
 *   node.status  bits 0-4   variable type (scrVarType_t)
 *                bits 5-6   hash occupancy, see VAR_STAT_* below
 *                bits 8-31  the variable's NAME, which is one of
 *                             0x00000-0x0FFFF  a string handle
 *                             0x10000-0x1FFFF  0x10000 + an object node index
 *                             anything else    an array subscript, folded by
 *                                              GetInternalVariableIndex
 *                           For an ENTITY node it is the class number instead.
 *
 * The word pair in node.u (u.halfword.lo / hi) is packed: what each half means
 * depends on the node's type, and the free list overlays both of them.  See the
 * VAR_* accessors in scr_variable.cpp.
 *
 * Node 0 is not a variable.  It is the free list sentinel: node0.hashNext is
 * the head and node0.u.halfword.lo the tail, and a zero handle is what every
 * Find* function returns for "not present".
 *
 * The 0x60 occupancy field is what makes a node's hashNext link unambiguous:
 *
 *   VAR_STAT_FREE      0x00  on the free list; hashNext next free, u.halfword.lo prev free
 *   VAR_STAT_CHAINED   0x20  a collision cell interposed in a bucket's chain
 *   VAR_STAT_HEAD      0x40  occupies its own hash bucket; hashNext chains on
 *   VAR_STAT_EXTERNAL  0x60  in no bucket at all; hashNext is its own handle
 *
 * The hash is (name + 31 * parent) % 0xffff + 1.
 */

#define VARIABLELIST_SIZE       0x10000      /* nodes and handles alike */

typedef enum {
	VAR_UNDEFINED,
	VAR_STRING,
	VAR_ISTRING,        /* "localized string" */
	VAR_VECTOR,
	VAR_FLOAT,
	VAR_INTEGER,
	VAR_CODEPOS,
	VAR_OBJECT,
	VAR_KEYVALUE,       /* "key/value": a builtin entity field */
	VAR_FUNCTION,
	VAR_STACK,
	VAR_ANIMATION,
	/* 12 and up are object nodes rather than values */
	VAR_THREAD,
	VAR_ENTITY,
	VAR_STRUCT,
	VAR_ARRAY,
	VAR_DEADTHREAD,
	VAR_DEADENTITY,
	VAR_DEADOBJECT,

	VAR_TYPE_COUNT
} scrVarType_t;

#define VAR_STATUS_TYPE_MASK    0x0000001Fu
#define VAR_STATUS_STAT_MASK    0x00000060u
#define VAR_STATUS_NAME_SHIFT   8

#define VAR_STAT_FREE           0x00000000u
#define VAR_STAT_CHAINED        0x00000020u
#define VAR_STAT_HEAD           0x00000040u
#define VAR_STAT_EXTERNAL       0x00000060u

/* name-space boundaries, see the node.status comment above */
#define VAR_NAME_OBJECT_BASE    0x00010000u
#define VAR_NAME_OBJECT_LIMIT   0x00020000u
#define VAR_NAME_INDEX_BIAS     0x00800000u
#define VAR_NAME_INDEX_MASK     0x00FFFFFFu

typedef union VariableUnion {
	int                 intValue;
	unsigned int        uintValue;
	float               floatValue;
	unsigned short      stringValue;
	const float        *vectorValue;
	const char         *codePosValue;
	void               *pointerValue;
	struct VariableStackBuffer *stackValue;
	/* the two halves of the packed word */
	struct {
		unsigned short  lo;
		unsigned short  hi;
	}                   halfword;
} VariableUnion;

/* a waiting thread's saved stack: size packed entries of { byte type; VariableUnion u } follow */
typedef struct VariableStackBuffer {
	unsigned int        time;           /* resume key, or 0 for a notify wait */
	const char         *pos;            /* where to resume */
	unsigned short      size;
	unsigned short      localId;        /* innermost thread */
	unsigned char       buf[1];
} VariableStackBuffer;

typedef struct VariableValue {
	VariableUnion       u;
	int                 type;
} VariableValue;

typedef struct VariableValueInternal {
	VariableUnion       u;
	unsigned int        status;
	unsigned short      hashNext;
	unsigned short      nextSibling;
} VariableValueInternal;

typedef struct Variable {
	unsigned short      id;             /* node this handle names */
	unsigned short      prevSibling;
} Variable;

/* pool and lifetime */
int             Scr_GetNumScriptVars( void );

/* allocation */
unsigned short  Scr_AllocArray( void );

/* accessors */
qboolean        Scr_IsThreadAlive( unsigned short id );

/* entity field table (scr_variable.cpp).
 * One record is the name, a short offset and a char type, packed with no
 * alignment; an empty name ends the table. */

short           Scr_FindField( const char *name, int *typeOut );
void            Scr_AddFields( const char *path, const char *extension );

/* the game array */
void            Scr_FreeValue( unsigned short id );
void            Scr_AllocGameVariable( void );
void            Scr_FreeGameVariable( int bComplete );

/* class map / entity ids */
void            Scr_SetClassMap( scr_classStruct_t *classMap, unsigned int classCount );
void            Scr_RemoveClassMap( void );
void            Scr_AddClassField( unsigned short classId, const char *name, unsigned short offset );
int             Scr_GetOffset( unsigned short classId, const char *name );
unsigned short  Scr_GetEntityId( int entnum, int classnum );
void            Scr_FreeEntityNum( int entnum, int classnum );

void            Scr_DumpScriptThreads( void );
void            Scr_Error( const char *msg );

extern int g_far_function_count;

/* the game module's script functions, set by Scr_NearHook */
typedef struct {
	int ( *GetFunction )();
	int ( *GetMethod )();
	int ( *SetObjectField )();
	int ( *GetObjectField )();
	int ( *LoadRead )();
} scrImport_t;
extern scrImport_t scrImport;

/*
 * Animation trees (scr_animtree.cpp)
 */
extern struct XAnim_s *g_xanim_lookup[256];   /* 128 animtree handles per xanim pool */

typedef struct scr_animtree_s {
	struct XAnim_s *anims;
} scr_animtree_t;
typedef void ( *scrSourceIO_t )( void *buffer, int len );

/* scr_animtree.cpp */
struct XAnim_s *Scr_GetAnims( int slot );
int Scr_GetAnimsIndex( struct XAnim_s *anims );
scr_animtree_t Scr_FindAnimTree( const char *name );
void Scr_FindAnim( const char *treeName, const char *animName, scr_anim_t *animRef );

/* scr_compiler.cpp */
void ScriptCompile( sval_u parseTree, unsigned short currentFunctionRoot );

/* scr_import.c */
int Scr_LoadRead( int len );
void *Scr_GetFunction( const char **name, int *developerOnly );
void *Scr_GetMethod( const char **name, int *developerOnly );

/* scr_main.cpp */
int Scr_GetFunctionHandle( const char *filename, const char *funcname );
qboolean Scr_LoadScript( const char *filename );
void Scr_BeginLoadAnimTrees( void );
void Scr_BeginLoadScripts( void );
void Scr_EndLoadAnimTrees( void );
void Scr_EndLoadScripts( void );
void Scr_FreeScripts( void );
void Scr_PrecacheAnimTrees( void *allocFn );
qboolean Scr_IsInOpcodeBuffer( const char *pos );
qboolean Scr_IsInOpcodeMemory( const char *pos );

/* scr_parser.cpp */
#ifndef SINGLEPLAYER
/* Com_PrintMessage channels */
typedef enum {
	PRINT_MSG_DEFAULT       = 0,
	PRINT_MSG_LOGFILE_ONLY  = 4
} print_msg_type_t;
#endif
int Scr_HasSourceFiles( void );
void AddOpcodePos( unsigned int sourcePos );
void QDECL CompileError( unsigned int sourcePos, const char *format, ... );
void QDECL CompileError2( const char *codePos, const char *format, ... );
void RuntimeError( const char *dialogMessage, const char *codePos, int offset, const char *message );
void Scr_LoadSource( scrSourceIO_t read );
#ifdef SINGLEPLAYER
void Scr_PrintPrevCodePos( const char *codePos, int offset );
#else
void Scr_PrintPrevCodePos( print_msg_type_t channel, const char *codePos, int offset );
#endif
void Scr_SaveSource( scrSourceIO_t write );
void Scr_SkipSource( scrSourceIO_t read );
char *Scr_AddSourceBuffer( const char *filename, const char *codeStart, const char *g_dev_codePos );
void InitOpcodeLookup( void );
void ShutdownOpcodeLookup( void );

/* scr_parsetree.cpp */
sval_u append_node( sval_u val1, sval_u val2 );
sval_u linked_list_end( sval_u a );
sval_u node0( int type );
sval_u node1( int type, sval_u a );
sval_u node1_( int type );
sval_u node2( int type, sval_u a, sval_u b );
sval_u node2_( sval_u a, sval_u b );
sval_u node3( int type, sval_u a, sval_u b, sval_u c );
sval_u node4( int type, sval_u a, sval_u b, sval_u c, sval_u d );
sval_u node5( int type, sval_u a, sval_u b, sval_u c, sval_u d, sval_u e );
sval_u node6( int type, sval_u a, sval_u b, sval_u c, sval_u d, sval_u e, sval_u f );
sval_u node_pos( unsigned int sourcePos );
sval_u prepend_node( sval_u val1, sval_u val2 );

/* scr_variable.cpp */
short Scr_ConvertThreadToSave( unsigned short id );
int Scr_SaveShutdown( void );
unsigned int *Scr_GetChecksum( unsigned int *out );
unsigned short Scr_ConvertThreadFromLoad( unsigned int handle );
void Scr_CopyEntityNum( int fromEntnum, int toEntnum, int classnum );
void Scr_LoadPre( void );
void Scr_LoadShutdown( void );
void Scr_SavePost( void );
void Scr_SavePre( int sys );

/* scr_vm.cpp */
const char *Scr_GetDebugString( unsigned int index );
const char *Scr_GetIString( unsigned int index );
const char *Scr_GetString( unsigned int index );
float Scr_GetFloat( unsigned int index );
int Scr_GetBool( unsigned int index );
int Scr_GetEntityNum( unsigned int index, unsigned int *classnum );
int Scr_GetFunc( unsigned int index );
int Scr_GetInt( unsigned int index );
int Scr_GetNumParam( void );
int Scr_GetPointerType( unsigned int index );
int Scr_GetType( unsigned int index );
qboolean Scr_IsSystemActive( void );
scr_anim_t Scr_GetAnim( unsigned int index, void **tree );
scr_animtree_t Scr_GetAnimTree( unsigned int index );
unsigned short Scr_ExecEntThreadNum( int entnum, int classnum, int posOffset, int paramCount );
unsigned short Scr_ExecThread( int posOffset, int paramCount );
unsigned short Scr_GetConstIString( unsigned int index );
unsigned short Scr_GetConstString( unsigned int index );
void Scr_Abort( void );
void Scr_AddAnim( unsigned int value );
void Scr_AddArray( void );
void Scr_AddArrayStringIndexed( unsigned short name );
void Scr_AddBool( qboolean value );
void Scr_AddConstString( unsigned short handle );
void Scr_AddEntityNum( int entnum, int classnum );
void Scr_AddExecEntThreadNum( int entnum, int classnum, int posOffset, int paramCount );
void Scr_AddExecThread( int posOffset, int paramCount );
void Scr_AddFloat( float value );
void Scr_AddIString( const char *text );
void Scr_AddInt( int value );
void Scr_AddObject( unsigned short id );
void Scr_AddString( const char *text );
void Scr_AddStruct( void );
void Scr_AddUndefined( void );
void Scr_AddVector( const float *v );
void Scr_ErrorWithDialogMessage( const char *error, const char *dialogError );
void Scr_FreeThread( unsigned short thread );
void Scr_GetVector( unsigned int index, float *vectorValue );
void Scr_InitSystem( int unused, int time );
void Scr_MakeArray( void );
void Scr_NotifyId( unsigned short id, unsigned short name, unsigned int paramCount );
void Scr_NotifyNum( int entnum, int classnum, unsigned short name, unsigned int paramCount );
void Scr_ObjectError( const char *error );
void Scr_ParamError( unsigned int index, const char *error );
void Scr_ResetTimeout( void );
void Scr_RunCurrentThreads( void );
void Scr_SetDynamicEntityField( int entnum, int classnum, unsigned short name );
void Scr_SetLoading( int bLoading );
void Scr_SetTime( int time );
void Scr_ShutdownSystem( void );

/* scr_yacc.c */
void ScriptParse( const char *text, sval_u *parseTree );

/* scr_vm.cpp */
int Scr_GetNumScriptThreads( void );

/* scr_variable.cpp */
void Scr_DumpScriptVariables( void );

/* scr_animtree.cpp */
void SetAnimCheck( int result );
void *Hunk_AllocXAnimPrecache( int size );

/* scr_main.cpp */
qboolean Scr_IsInDeveloperOpcodeMemory( const char *pos );

/* scr_parsetree.cpp */
sval_u node3_( sval_u a, sval_u b, sval_u c );
sval_u node4_( sval_u a, sval_u b, sval_u c, sval_u d );

#ifdef __cplusplus
}

/*
 * ---------------------------------------------------------------------------
 * C++ linkage
 * ---------------------------------------------------------------------------
 */

/* scr_memorytree.cpp */
extern int              g_totalAlloc;

/* scr_stringlist.cpp */
extern HashEntry  hashTable[SCR_STRING_HASH_SLOT_COUNT];
extern HashEntry *g_nextFreeEntry;
extern unsigned short      *g_canonicalStrings;
extern unsigned short       g_canonicalStrCount;
RefString *GetRefString( unsigned short handle );
void            SL_FreeString( unsigned short handle, const char *text,
							   unsigned int size );
void            CreateCanonicalFilename( char *dest, const char *source,
										 int maxLength );

/* scr_main.cpp */
unsigned short  SL_FindCanonicalString( const char *text );
unsigned short SL_TransferToCanonicalString( unsigned short handle );

/* scr_tempmemory.cpp */
extern int      currentPos;

/* scr_variable.cpp */
extern Variable                 scrVarIndirections[VARIABLELIST_SIZE];
extern VariableValueInternal    scrVarNodes[VARIABLELIST_SIZE];
extern const char              *var_typename[VAR_TYPE_COUNT];
extern unsigned char            g_bInited;
extern unsigned short g_timeArrayId;
extern char    *g_fieldBuffer;
extern unsigned short g_gameId;
extern int scr_programBuffer;
extern int scr_endScriptBuffer;
extern int scr_developer;
extern int scr_developer_script;
extern int scr_abort_on_error;
extern unsigned char g_script_loading;
extern unsigned char g_animtree_loading;

/* the scratch node every entity key/value read and CastFieldObject writes through */
extern unsigned short           g_tempVariable;
extern int g_error_index;

/* scr_variable.cpp: pool and allocation */
void            InitVariables( void );
void            Var_Init( void );
VariableValueInternal *AllocVariable( void );
unsigned short  AllocValue( void );
unsigned short  AllocObject( void );
unsigned short  AllocThread( unsigned short self );
unsigned short  AllocEntity( int classnum, unsigned short entnum );
void            FreeVariable( unsigned short nodeIndex );

/* refcounting */
void            AddRefToObject( unsigned short id );
void            RemoveRefToObject( unsigned short id );
void            AddRefToValue( int type, VariableUnion u );
void            RemoveRefToValue( int type, VariableUnion u );
float          *AllocVector( void );
void            AddRefToVector( const float *v );
void            RemoveRefToVector( const float *v );
void AddRefToValue( VariableValue *value );
void RemoveRefToValue( VariableValue *value );
VariableUnion AllocVector( const float *v );

/* lookup */
unsigned short  FindVariableIndexInternal( unsigned short parentId, unsigned int name );
unsigned short  GetVariableIndexInternal( unsigned short parentId, unsigned int name );
unsigned short  FindVariable( unsigned short parentId, unsigned int name );
unsigned short  GetVariable( unsigned short parentId, unsigned int name );
unsigned short  FindObjectVariable( unsigned short parentId, unsigned short childId );
unsigned short  GetObjectVariable( unsigned short parentId, unsigned short childId );
unsigned short  FindArrayVariable( unsigned short parentId, int index );
unsigned short  GetArrayVariable( unsigned short parentId, unsigned int index );
unsigned short  FindArrayVariableIndex( unsigned short parentId, unsigned int index );
unsigned short  GetArrayVariableIndex( unsigned short parentId, unsigned int index );
unsigned short  GetVariableField( unsigned short parentId, unsigned short name );
void            ClearVariableField( unsigned short parentId, unsigned short name );
bool            IsValidArrayIndex( unsigned int index );
unsigned int    GetInternalVariableIndex( unsigned int index );
unsigned short EvalArrayRef( unsigned short id, VariableValue *index );
void ClearArray( unsigned short id, VariableValue *index );
void GetEmptyArray( VariableValue *value );
unsigned short GetArrayVariable( unsigned short parentId, int index );

/* removal */
void            FreeValue( VariableValueInternal *node );
void            MakeVariableExternal( Variable *slot, VariableValueInternal *parent );
void            RemoveVariable( unsigned short parentId, unsigned int name );
void            SafeRemoveVariable( unsigned short parentId, unsigned int name );
void            RemoveArrayVariable( unsigned short parentId, unsigned int index );
void            SafeRemoveArrayVariable( unsigned short parentId, unsigned int index );
void            RemoveObjectVariable( unsigned short parentId, unsigned short childId );
void            ClearObject( unsigned short id );
void            ClearObjectInternal( unsigned short id );
void            FreeValue( unsigned short id );

/* accessors */
int             GetVarType( unsigned short id );
unsigned int    GetVariableName( unsigned short id );
unsigned short  GetVariableKeyObject( unsigned short id );
unsigned int    GetEntityType( unsigned short id );
unsigned short  GetThreadNotifyName( unsigned short id );
void            SetThreadNotifyName( unsigned short id, unsigned short name );
void            ClearThreadNotifyName( unsigned short id );
unsigned short  GetSelf( unsigned short id );
unsigned int    GetEntnum( unsigned short id );
unsigned int    GetArraySize( unsigned short id );
unsigned short  FindNextSibling( unsigned short id );
unsigned short  GetObject( unsigned short id );
unsigned short  GetArray( unsigned short id );
unsigned short  FindObject( unsigned short id );
bool            IsFieldObject( unsigned short id );
VariableValue  *GetVariableValueAddress( unsigned short id );
void            GetVariableValue( unsigned short id, VariableValue *value );
void            GetVariableFieldValue( unsigned short id, VariableValue *value );
void            SetVariableValue( unsigned short id, VariableValue *value );
void            SetNewVariableValue( unsigned short id, VariableValue *value );
void            SetVariableFieldValue( unsigned short id, VariableValue *value );
void            ClearVariableValue( unsigned short id );
void            GetSizeValue( VariableValue *value );
unsigned short  CastFieldObject( VariableValue *value );
void            CopyArray( unsigned short sourceId, unsigned short destId );
void            EvalArray( VariableValue *index, VariableValue *container );
void            KillThread( unsigned short id );
int             Scr_MakeValuePrimitive( unsigned short arrayId );
unsigned short  FindEntityId( int entnum, int classnum );

/* save games: the read cursor and the stream helpers */
void            WriteByte( unsigned char value );
char            ReadByte( void );
void            WriteShort( unsigned short value );
short         ReadShort( void );
void            SafeWriteString( unsigned short id );
short         ReadString( void );
short         SafeReadString( void );
void            WriteFloat( float value );
float           ReadFloat( void );
extern unsigned short g_savecount;
extern unsigned short *g_saveIdMap;
extern unsigned short *g_saveIdMapRev;
extern char *g_buf;   /* the read cursor */
void WriteString( unsigned short id );

/* scr_vm.cpp */
void            Scr_TerminalError( const char *msg );
extern int g_function_count;
extern unsigned char g_terminal_error;
extern const char *g_function_pos[32];
extern const char *g_int_pos[32];
void            GetEntityFieldValue(
					unsigned int classnum, int entnum, int offset, VariableValue *value );
void            SetEntityFieldValue(
					unsigned int classnum, int entnum, int offset, VariableValue *value );
void VM_CancelNotify( unsigned short startLocalId, unsigned short notifyListId );
void VM_TerminateNotifyList( unsigned short id );

/* scr_compiler.cpp */
extern int g_begin_pos;
extern int g_opcodePos;
extern void *g_dev_op_buf;
extern void *g_dev_op_lookup;
extern int g_animTreeIndex;
extern int g_developer_statement;   /* SCR_CODEGEN_* */
extern char *g_dev_codePos;
extern int scr_checksum;
extern int scr_programLen;
extern int g_scriptfilename;
extern int g_sourceBuf;
extern unsigned short g_fileId;
extern unsigned short g_loadedscripts;
extern unsigned short g_scripts;   /* the loaded-scripts object */
extern unsigned char bCanBreak;
extern unsigned char bCanIgnoreBreak;
extern unsigned char bCanContinue;
extern unsigned char bCanIgnoreContinue;
extern unsigned char bCanCase;
extern unsigned char bCanIgnoreCase;
void Scr_InitDeveloperOpcodes( void );
void Scr_InsertDeveloperOpcodes( void );

/* scr_animtree.cpp */
extern int g_xanim_num[2];   /* one count per xanim pool */
extern unsigned short g_animtree_node;
extern unsigned short g_animTreeNames;
extern unsigned short g_animtrees;
unsigned short Scr_UsingTreeInternal( const char *name, int *slot );
void Scr_EmitAnimationInternal( char *animRef, unsigned short animName, unsigned short tree, unsigned int sourcePos );
void Scr_EmitAnimation( char *animRef, unsigned short animName, unsigned int sourcePos );
void Scr_LoadAnimTreeAtIndex( int treeIndex, void *( *allocFn )( int ) );
void Scr_UsingTree( const char *name, unsigned int sourcePos );

/* scr_variable.cpp */
unsigned short Scr_EvalArrayIndex( unsigned short id, VariableValue *index );

/* scr_main.cpp */
bool Scr_IsIdentifier( const char *name );
#endif

#endif /* __SCR_LOCAL_H__ */
