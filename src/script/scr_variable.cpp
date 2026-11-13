#include "scr_local.h"
int scr_checksum;

/* the save-state cursors and id maps */
unsigned short  *g_saveIdMap;
unsigned short  *g_saveIdMapRev;
char            *g_buf;
unsigned short  g_savecount;

extern "C" void  qsort_m( void *base, unsigned int count, unsigned int width,
					  int ( *compare )( const void *, const void * ) );

extern unsigned short g_pauseArrayId;

extern unsigned short g_levelId;
extern unsigned short g_animId;

extern unsigned int   g_time;

#define SCR_STACKENTRY_SIZE     5
#define SCR_STACKBUFFER_HEADER  12

void             AddSaveObject( unsigned short id );
void             DoLoadEntryInternal( VariableValue *value );
void             DoSaveEntryInternal( unsigned char type, VariableUnion u );
void             AddSaveEntry( unsigned char type, VariableUnion u );

float           Scr_GetObjectUsage( unsigned short id );
float           Scr_GetThreadUsage( const struct VariableStackBuffer *buf, float *endonUsage );

Variable                scrVarIndirections[VARIABLELIST_SIZE];

VariableValueInternal   scrVarNodes[VARIABLELIST_SIZE];


unsigned short          g_classMapId;
unsigned short          g_entMapId;

scr_classStruct_t     *g_classmap;
unsigned int            g_classmap_size;


char                   *g_fieldBuffer;

const char *var_typename[VAR_TYPE_COUNT] = {
	"undefined",
	"string",
	"localized string",
	"vector",
	"float",
	"int",
	"codepos",
	"object",
	"key/value",
	"function",
	"stack",
	"animation",
	"thread",
	"entity",
	"struct",
	"array",
	"dead thread",
	"dead entity",
	"dead object"
};

#define VAR_REFCOUNT( n )   ( (n)->u.halfword.lo )
#define VAR_OBJECTID( n )   ( (n)->u.halfword.lo )
#define VAR_PREVFREE( n )   ( (n)->u.halfword.lo )
#define VAR_KVENTNUM( n )   ( (n)->u.halfword.lo )
#define VAR_SELF( n )       ( (n)->u.halfword.hi )
#define VAR_ENTNUM( n )     ( (n)->u.halfword.hi )
#define VAR_ARRAYSIZE( n )  ( (n)->u.halfword.hi )
#define VAR_KVOFFSET( n )   ( (n)->u.halfword.hi )

#define VAR_NODEINDEX( n )  ( (unsigned short)( (n) - scrVarNodes ) )
#define VAR_HANDLEINDEX( s )( (unsigned short)( (s) - scrVarIndirections ) )

#define VAR_TYPE( n )       ( (int)( (n)->status & VAR_STATUS_TYPE_MASK ) )
#define VAR_STAT( n )       ( (n)->status & VAR_STATUS_STAT_MASK )
#define VAR_NAME( n )       ( (n)->status >> VAR_STATUS_NAME_SHIFT )

#define VAR_PACKED_THREAD   ( VAR_STAT_EXTERNAL | VAR_THREAD )
#define VAR_PACKED_ENTITY   ( VAR_STAT_EXTERNAL | VAR_ENTITY )
#define VAR_PACKED_STRUCT   ( VAR_STAT_EXTERNAL | VAR_STRUCT )
#define VAR_PACKED_ARRAY    ( VAR_STAT_EXTERNAL | VAR_ARRAY )

#define SCR_VECTOR_ALLOC_SIZE   ( 2 + 3 * 4 )

#define SCR_STRING_MT_TYPE_TEMP     14
#define SCR_STRING_MT_TYPE_FIELD    15      /* Scr_AddClassField */

typedef struct ThreadDebugInfo {
	const char *pos[32];  /* innermost first */
	int         posSize;
	float       varUsage;
	float       endonUsage;
} ThreadDebugInfo;

void AddRefToValue( VariableValue *value ) {
	AddRefToValue( value->type, value->u );
}

void RemoveRefToValue( VariableValue *value ) {
	RemoveRefToValue( value->type, value->u );
}

int ThreadInfoCompare( const void *a, const void *b ) {
	const ThreadDebugInfo *ta = (const ThreadDebugInfo *)a;
	const ThreadDebugInfo *tb = (const ThreadDebugInfo *)b;
	int i;

	for ( i = 0; i < ta->posSize; i++ ) {
		const char *left;
		const char *right;
		if ( i >= tb->posSize ) {
			break;
		}
		left = ta->pos[i];
		right = tb->pos[i];
		if ( left != right ) {
			return (int)( left - right );
		}
	}
	return ta->posSize - tb->posSize;
}

void Scr_DumpScriptThreads( void ) {
	ThreadDebugInfo            *threadInfo;
	ThreadDebugInfo            *nextInfo;
	ThreadDebugInfo            *pInfo;
	ThreadDebugInfo             info;
	VariableValueInternal      *node;
	const VariableStackBuffer  *stackBuf;
	const unsigned char        *buf;
	const char                 *pos;
	unsigned char               type;
	const char                 *codePos;
	int                         size;
	int                         numThreads;
	int                         count;
	int                         t;
	int                         j;
	unsigned int                i;
	unsigned short              child;
	float                       threadVarUsage;
	float                       endonUsage;

	threadInfo = (ThreadDebugInfo *)malloc( sizeof( ThreadDebugInfo ) * VARIABLELIST_SIZE );
	if ( !threadInfo ) {
		Sys_OutOfMemError();
	}
	Com_Memset( threadInfo, 0, sizeof( ThreadDebugInfo ) * VARIABLELIST_SIZE );

	numThreads = 0;
	nextInfo = threadInfo;
	for ( i = 1; i < VARIABLELIST_SIZE; i++ ) {
		node = &scrVarNodes[i];
		if ( VAR_STAT( node ) == VAR_STAT_FREE || VAR_TYPE( node ) != VAR_STACK ) {
			continue;
		}
		stackBuf = node->u.stackValue;
		pos = stackBuf->pos;
		numThreads++;
		size = stackBuf->size;
		pInfo = nextInfo++;

		info.posSize = 0;
		buf = (const unsigned char *)stackBuf + SCR_STACKBUFFER_HEADER;
		while ( size ) {
			size--;
			type = *buf++;
			codePos = *(const char * const *)buf;
			buf += sizeof( VariableUnion );
			if ( type == VAR_CODEPOS ) {
				info.pos[info.posSize++] = codePos;
			}
		}
		info.pos[info.posSize++] = pos;

		pInfo->varUsage       = Scr_GetThreadUsage( stackBuf, &pInfo->endonUsage );
		pInfo->posSize = info.posSize--;
		for ( j = 0; j < pInfo->posSize; j++ ) {
			pInfo->pos[j] = info.pos[info.posSize - j];
		}
	}

	qsort_m( threadInfo, numThreads, sizeof( ThreadDebugInfo ), ThreadInfoCompare );

	Com_Printf( "********************************\n" );
	t = 0;
	while ( t < numThreads ) {
		pInfo          = &threadInfo[t];
		threadVarUsage = 0;
		endonUsage     = 0;
		count          = 0;
		do {
			count++;
			threadVarUsage += threadInfo[t].varUsage;
			endonUsage     += threadInfo[t].endonUsage;
			t++;
		} while ( t < numThreads && !ThreadInfoCompare( pInfo, &threadInfo[t] ) );

		Com_Printf( "count: %d, var usage: %d, endon usage: %d\n",
					count, (int)threadVarUsage, (int)endonUsage );
#ifdef SINGLEPLAYER
		Scr_PrintPrevCodePos( pInfo->pos[0], 0 );
#else
		Scr_PrintPrevCodePos( PRINT_MSG_DEFAULT, pInfo->pos[0], 0 );
#endif
		for ( j = 1; j < pInfo->posSize; j++ ) {
			Com_Printf( "called from:\n" );
#ifdef SINGLEPLAYER
			Scr_PrintPrevCodePos( pInfo->pos[j], 0 );
#else
			Scr_PrintPrevCodePos( PRINT_MSG_DEFAULT, pInfo->pos[j], 0 );
#endif
		}
	}
	Z_FreeInternal( threadInfo );

	Com_Printf( "********************************\n" );
	for ( i = 0; i < g_classmap_size; i++ ) {
		if ( !FindVariable( g_entMapId, i ) ) {
			continue;
		}
		info.varUsage = 0;
		count    = 0;
		for ( child = FindNextSibling( FindObject( FindVariable( g_entMapId, i ) ) ); child;
		      child = FindNextSibling( child ) ) {
			count++;
			info.varUsage += Scr_GetObjectUsage( FindObject( child ) );
		}
		Com_Printf( "ent type '%s'... count: %d, var usage: %d\n",
					g_classmap[i].name, count, (int)info.varUsage );
	}
	Com_Printf( "********************************\n" );
}

void Scr_DumpScriptVariables( void ) {
}

void InitVariables( void ) {
	unsigned int    i;
	unsigned short  prev = 0;

	for ( i = 1; i < VARIABLELIST_SIZE; i++ ) {
		scrVarNodes[i].status = VAR_UNDEFINED;
		scrVarNodes[prev].hashNext = (unsigned short)i;
		VAR_PREVFREE( &scrVarNodes[i] ) = prev;
		scrVarIndirections[i].id = (unsigned short)i;
		prev = (unsigned short)i;
	}

	scrVarNodes[0].status = VAR_UNDEFINED;
	scrVarNodes[prev].hashNext = 0;
	scrVarIndirections[0].id = 0;
	VAR_PREVFREE( &scrVarNodes[0] ) = prev;
}

void Var_Init( void ) {
	SL_Init();
	InitVariables();
	g_classMapId = AllocObject();
	g_entMapId   = AllocObject();
}

int Scr_GetNumScriptVars( void ) {
	return 0;
}

VariableValueInternal *AllocVariable( void ) {
	unsigned short          freeHandle;
	Variable               *entry;
	VariableValueInternal  *node;

	freeHandle = scrVarNodes[0].hashNext;
	if ( !freeHandle ) {
		Scr_TerminalError( "exceeded maximum number of script variables" );
	}

	entry = &scrVarIndirections[freeHandle];
	node = &scrVarNodes[ entry->id ];

	scrVarNodes[0].hashNext = node->hashNext;
	VAR_PREVFREE( &scrVarNodes[ scrVarIndirections[ scrVarNodes[0].hashNext ].id ] ) = 0;

	node->hashNext    = freeHandle;
	node->nextSibling = freeHandle;
	entry->prevSibling = freeHandle;

	return node;
}

void FreeVariable( unsigned short id ) {
	VariableValueInternal  *node = &scrVarNodes[id];
	unsigned short          handle = node->hashNext;
	unsigned short          prev   = scrVarIndirections[handle].prevSibling;
	unsigned short          next   = node->nextSibling;

	scrVarIndirections[next].prevSibling = prev;
	scrVarNodes[ scrVarIndirections[prev].id ].nextSibling = next;

	node->status &= ~VAR_STATUS_STAT_MASK;
	node->hashNext = scrVarNodes[0].hashNext;
	VAR_PREVFREE( node ) = 0;
	VAR_PREVFREE( &scrVarNodes[ scrVarIndirections[ scrVarNodes[0].hashNext ].id ] ) = handle;
	scrVarNodes[0].hashNext = handle;
}

unsigned short AllocValue( void ) {
	VariableValueInternal *node = AllocVariable();

	node->status = VAR_STAT_EXTERNAL;
	return VAR_NODEINDEX( node );
}

unsigned short AllocObject( void ) {
	VariableValueInternal *node = AllocVariable();

	node->status = VAR_PACKED_STRUCT;
	VAR_REFCOUNT( node ) = 0;
	return VAR_NODEINDEX( node );
}

unsigned short Scr_AllocArray( void ) {
	VariableValueInternal *node = AllocVariable();

	node->status = VAR_PACKED_ARRAY;
	VAR_REFCOUNT( node )  = 0;
	VAR_ARRAYSIZE( node ) = 0;
	return VAR_NODEINDEX( node );
}

unsigned short AllocEntity( int classnum, unsigned short entnum ) {
	VariableValueInternal *node = AllocVariable();

	node->status = ( (unsigned int)classnum << VAR_STATUS_NAME_SHIFT ) | VAR_PACKED_ENTITY;
	VAR_REFCOUNT( node ) = 0;
	VAR_ENTNUM( node )   = entnum;
	return VAR_NODEINDEX( node );
}

unsigned short AllocThread( unsigned short self ) {
	VariableValueInternal *node = AllocVariable();

	node->status = VAR_PACKED_THREAD;
	VAR_REFCOUNT( node ) = 0;
	VAR_SELF( node )     = self;
	return VAR_NODEINDEX( node );
}

void AddRefToObject( unsigned short id ) {
	VAR_REFCOUNT( &scrVarNodes[id] )++;
}

void RemoveRefToObject( unsigned short id ) {
	VariableValueInternal *entry = &scrVarNodes[id];

	if ( VAR_REFCOUNT( entry ) ) {
		VAR_REFCOUNT( entry )--;
		return;
	}
	ClearObject( id );
	FreeVariable( id );
}

float *AllocVector( void ) {
	float *v = (float *)( (unsigned short *)MT_Alloc( SCR_VECTOR_ALLOC_SIZE, 2 ) + 1 );

	( (unsigned short *)v )[-1] = 0;
	return v;
}

VariableUnion AllocVector( const float *v ) {
	VariableUnion   u;
	float          *copy = AllocVector();

	copy[0] = v[0];
	copy[1] = v[1];
	copy[2] = v[2];
	u.vectorValue = copy;
	return u;
}

extern const char *mt_hunkstart;
extern int mt_hunklen;
void AddRefToVector( const float *v ) {
	if ( (unsigned int)((const char *)v - mt_hunkstart) < (unsigned int)mt_hunklen ) return;
	( (unsigned short *)v )[-1]++;
}

void RemoveRefToVector( const float *v ) {
	unsigned short refCount;
	if ( (unsigned int)((const char *)v - mt_hunkstart) < (unsigned int)mt_hunklen ) return;
	refCount = ((unsigned short *)v)[-1];
	if ( refCount ) {
		((unsigned short *)v)[-1] = refCount - 1;
		return;
	}
	MT_Free( (unsigned short *)v - 1, SCR_VECTOR_ALLOC_SIZE );
}

void AddRefToValue( int type, VariableUnion u ) {
	switch ( type ) {
	case VAR_OBJECT: AddRefToObject( u.halfword.lo ); break;
	case VAR_STRING:
	case VAR_ISTRING: SL_AddRefToString( u.stringValue ); break;
	case VAR_VECTOR: AddRefToVector( u.vectorValue ); break;
	default: break;
	}
}

void RemoveRefToValue( int type, VariableUnion u ) {
	switch ( type ) {
	case VAR_OBJECT: RemoveRefToObject( u.halfword.lo ); break;
	case VAR_STRING:
	case VAR_ISTRING: SL_RemoveRefToString( u.stringValue ); break;
	case VAR_VECTOR: RemoveRefToVector( u.vectorValue ); break;
	default: break;
	}
}

void FreeValue( VariableValueInternal *node ) {
	RemoveRefToValue( VAR_TYPE( node ), node->u );
	FreeVariable( VAR_NODEINDEX( node ) );
}

void FreeValue( unsigned short id ) {
	FreeValue( &scrVarNodes[id] );
}

bool IsValidArrayIndex( unsigned int index ) {
	return 0xFDFFFFu >= ( index + 0x7E0000u ) ? qtrue : qfalse;
}

unsigned int GetInternalVariableIndex( unsigned int index ) {
	return ( index - VAR_NAME_INDEX_BIAS ) & VAR_NAME_INDEX_MASK;
}

unsigned short FindVariableIndexInternal( unsigned short parentId, unsigned int name ) {
	unsigned short          bucket = (unsigned short)( ( name + 31u * (unsigned int)parentId ) % 0xFFFFu + 1u );
	Variable               *bucketSlot = &scrVarIndirections[bucket];
	VariableValueInternal  *node = &scrVarNodes[ bucketSlot->id ];
	unsigned short          link;
	Variable               *slot;

	if ( VAR_STAT( node ) != VAR_STAT_HEAD ) {
		return 0;
	}
	if ( VAR_NAME( node ) == name ) {
		return bucket;
	}

	link = node->hashNext;
	slot = &scrVarIndirections[link];
	node = &scrVarNodes[ slot->id ];
	while ( slot != bucketSlot ) {
		if ( VAR_NAME( node ) == name ) {
			return link;
		}
		link = node->hashNext;
		slot = &scrVarIndirections[link];
		node = &scrVarNodes[ slot->id ];
	}
	return 0;
}

unsigned short GetVariableIndexInternal( unsigned short parentId, unsigned int name ) {
	unsigned short          index;
	unsigned short          newIndex;
	unsigned short          link;
	unsigned short          id;
	Variable               *entry;
	Variable               *newEntry;
	Variable               *walkEntry;
	VariableValueInternal  *entryValue;
	VariableValueInternal  *newEntryValue;
	VariableValueInternal  *walkValue;
	VariableValueInternal  *parentValue;
	unsigned short          prevFree;
	unsigned short          nextFree;
	unsigned short          nextSibling;

	index      = (unsigned short)( ( name + 31u * (unsigned int)parentId ) % 0xFFFFu + 1u );
	entry      = &scrVarIndirections[index];
	entryValue = &scrVarNodes[entry->id];

	if ( VAR_STAT( entryValue ) == VAR_STAT_HEAD ) {
		if ( VAR_NAME( entryValue ) == name ) {
			return index;
		}

		link      = entryValue->hashNext;
		walkEntry = &scrVarIndirections[link];
		walkValue = &scrVarNodes[walkEntry->id];
		while ( walkEntry != entry ) {
			if ( VAR_NAME( walkValue ) == name ) {
				return link;
			}
			link      = walkValue->hashNext;
			walkEntry = &scrVarIndirections[link];
			walkValue = &scrVarNodes[walkEntry->id];
		}

		newIndex = scrVarNodes[0].hashNext;
		if ( !newIndex ) {
			Scr_TerminalError( "exceeded maximum number of script variables" );
		}
		newEntry      = &scrVarIndirections[newIndex];
		newEntryValue = &scrVarNodes[newEntry->id];
		scrVarNodes[0].hashNext = newEntryValue->hashNext;
		VAR_PREVFREE( &scrVarNodes[ scrVarIndirections[ scrVarNodes[0].hashNext ].id ] ) = 0;
		newEntryValue->status   = VAR_STAT_CHAINED;
		newEntryValue->hashNext = entryValue->hashNext;
		entryValue->hashNext    = newIndex;
	} else {
		if ( VAR_STAT( entryValue ) == VAR_STAT_FREE ) {
			prevFree = VAR_PREVFREE( entryValue );
			nextFree = entryValue->hashNext;
			scrVarNodes[ scrVarIndirections[prevFree].id ].hashNext = nextFree;
			VAR_PREVFREE( &scrVarNodes[ scrVarIndirections[nextFree].id ] ) = prevFree;
			newEntryValue = &scrVarNodes[entry->id];
		} else {
			newIndex = scrVarNodes[0].hashNext;
			if ( !newIndex ) {
				Scr_TerminalError( "exceeded maximum number of script variables" );
			}
			newEntry      = &scrVarIndirections[newIndex];
			newEntryValue = &scrVarNodes[newEntry->id];
			scrVarNodes[0].hashNext = newEntryValue->hashNext;
			VAR_PREVFREE( &scrVarNodes[ scrVarIndirections[ scrVarNodes[0].hashNext ].id ] ) = 0;

			nextSibling = entryValue->nextSibling;
			scrVarNodes[ scrVarIndirections[entry->prevSibling].id ].nextSibling = newIndex;
			scrVarIndirections[nextSibling].prevSibling = newIndex;

			if ( VAR_STAT( entryValue ) == VAR_STAT_CHAINED ) {
				for ( id = scrVarIndirections[entryValue->hashNext].id;
					  scrVarNodes[id].hashNext != index;
					  id = scrVarIndirections[ scrVarNodes[id].hashNext ].id ) {
				}
				scrVarNodes[id].hashNext = newIndex;
			} else {
				entryValue->hashNext = newIndex;
			}

			newEntry->prevSibling = entry->prevSibling;
			id           = newEntry->id;
			newEntry->id = entry->id;
			entry->id    = id;
		}
		newIndex = index;
		newEntryValue->status   = VAR_STAT_HEAD;
		newEntry = entry;
		newEntryValue->hashNext = index;
	}

	parentValue = &scrVarNodes[parentId];
	nextSibling = parentValue->nextSibling;
	newEntryValue->nextSibling = nextSibling;
	scrVarIndirections[nextSibling].prevSibling = newIndex;
	parentValue->nextSibling = newIndex;
	newEntry->prevSibling = parentValue->hashNext;
	newEntryValue->status = ( newEntryValue->status & 0xFF ) | ( name << VAR_STATUS_NAME_SHIFT );

	if ( VAR_TYPE( parentValue ) == VAR_ARRAY ) {
		VAR_ARRAYSIZE( parentValue )++;
		if ( name < VAR_NAME_OBJECT_BASE ) {
			SL_AddRefToString( (unsigned short)name );
		} else if ( name < VAR_NAME_OBJECT_LIMIT ) {
			AddRefToObject( (unsigned short)name );
		}
	}

	return newIndex;
}

void MakeVariableExternal( Variable *slot, VariableValueInternal *parentNode ) {
	unsigned short          index = VAR_HANDLEINDEX( slot );
	VariableValueInternal  *entryValue = &scrVarNodes[ slot->id ];
	unsigned int            name;
	unsigned short          newIndex;
	Variable               *newEntry;
	VariableValueInternal  *newEntryValue;
	Variable               *prev;
	Variable               *walkEntry;
	VariableValueInternal  *walkValue;
	Variable                tmp;
	unsigned short          removedPrev;
	unsigned short          removedNext;
	unsigned short          promotedPrev;

	if ( VAR_TYPE( parentNode ) == VAR_ARRAY ) {
		VAR_ARRAYSIZE( parentNode )--;
		name = VAR_NAME( entryValue );
		if ( name < VAR_NAME_OBJECT_BASE ) {
			SL_RemoveRefToString( (unsigned short)name );
		} else if ( name < VAR_NAME_OBJECT_LIMIT ) {
			RemoveRefToObject( (unsigned short)name );
		}
	}

	if ( VAR_STAT( entryValue ) == VAR_STAT_HEAD ) {
		newIndex      = entryValue->hashNext;
		newEntry      = &scrVarIndirections[newIndex];
		newEntryValue = &scrVarNodes[newEntry->id];
		if ( newEntry != slot ) {
			newEntryValue->status = ( newEntryValue->status & ~VAR_STATUS_STAT_MASK ) | VAR_STAT_HEAD;
			removedPrev  = slot->prevSibling;
			removedNext  = entryValue->nextSibling;
			promotedPrev = newEntry->prevSibling;
			scrVarIndirections[newEntryValue->nextSibling].prevSibling = index;
			scrVarNodes[ scrVarIndirections[promotedPrev].id ].nextSibling = index;
			scrVarIndirections[removedNext].prevSibling = newIndex;
			scrVarNodes[ scrVarIndirections[removedPrev].id ].nextSibling = newIndex;

			tmp       = *slot;
			*slot     = *newEntry;
			*newEntry = tmp;
			index = newIndex;
		}
	} else {
		walkEntry = slot;
		walkValue = entryValue;
		do {
			prev      = walkEntry;
			walkEntry = &scrVarIndirections[walkValue->hashNext];
			walkValue = &scrVarNodes[walkEntry->id];
		} while ( walkEntry != slot );

		scrVarNodes[prev->id].hashNext = entryValue->hashNext;
	}

	entryValue->status = ( entryValue->status & ~VAR_STATUS_STAT_MASK ) | VAR_STAT_EXTERNAL;
	entryValue->hashNext = index;
}

unsigned short FindArrayVariableIndex( unsigned short parentId, unsigned int index ) {
	return FindVariableIndexInternal( parentId, GetInternalVariableIndex( index ) );
}

unsigned short FindArrayVariable( unsigned short parentId, int index ) {
	return scrVarIndirections[ FindArrayVariableIndex( parentId, (unsigned int)index ) ].id;
}

unsigned short FindVariable( unsigned short parentId, unsigned int name ) {
	return scrVarIndirections[ FindVariableIndexInternal( parentId, name ) ].id;
}

unsigned short FindObjectVariable( unsigned short parentId, unsigned short childId ) {
	return scrVarIndirections[
		FindVariableIndexInternal( parentId, (unsigned int)childId + VAR_NAME_OBJECT_BASE ) ].id;
}

unsigned short GetArrayVariableIndex( unsigned short parentId, unsigned int index ) {
	return GetVariableIndexInternal( parentId, GetInternalVariableIndex( index ) );
}

unsigned short GetArrayVariable( unsigned short parentId, unsigned int index ) {
	return scrVarIndirections[ GetArrayVariableIndex( parentId, index ) ].id;
}

unsigned short GetVariable( unsigned short parentId, unsigned int name ) {
	return scrVarIndirections[ GetVariableIndexInternal( parentId, name ) ].id;
}

unsigned short GetObjectVariable( unsigned short parentId, unsigned short childId ) {
	return scrVarIndirections[
		GetVariableIndexInternal( parentId, (unsigned int)childId + VAR_NAME_OBJECT_BASE ) ].id;
}

unsigned short GetVariableField( unsigned short parentId, unsigned short name ) {
	unsigned short          handle;
	VariableValueInternal  *parentNode;
	VariableValueInternal  *tempNode;
	unsigned short          fieldId;
	unsigned int            parentType;
	unsigned short entnum;

	handle = FindVariableIndexInternal( parentId, name );
	if ( handle ) {
		return scrVarIndirections[handle].id;
	}

	parentNode = &scrVarNodes[parentId];
	parentType = VAR_TYPE( parentNode );

	if ( parentType < VAR_DEADTHREAD ) {

	if ( parentType != VAR_ENTITY ) {
		return scrVarIndirections[ GetVariableIndexInternal( parentId, name ) ].id;
	}

	fieldId = FindArrayVariable( g_classmap[ VAR_NAME( parentNode ) ].id, name );
	if ( !fieldId ) {
		return scrVarIndirections[ GetVariableIndexInternal( parentId, name ) ].id;
	}

	entnum = VAR_ENTNUM( parentNode );
	ClearVariableValue( g_tempVariable );
	tempNode = &scrVarNodes[ g_tempVariable ];
	tempNode->status = ( parentNode->status & ~0xFFu ) | tempNode->status | VAR_KEYVALUE;
	VAR_KVENTNUM( tempNode ) = entnum;
	VAR_KVOFFSET( tempNode ) = VAR_ARRAYSIZE( &scrVarNodes[fieldId] );

	return g_tempVariable;
	}
	ClearVariableValue( g_tempVariable );
	return g_tempVariable;
}

void ClearVariableField( unsigned short parentId, unsigned short name ) {
	VariableValueInternal *parentNode;

	if ( FindVariableIndexInternal( parentId, name ) ) {
		RemoveVariable( parentId, name );
		return;
	}

	parentNode = &scrVarNodes[parentId];
	if ( (parentNode->status & VAR_STATUS_TYPE_MASK) >= VAR_DEADTHREAD ) return;
	if ( VAR_TYPE( parentNode ) == VAR_ENTITY ) {
		if ( FindArrayVariable( g_classmap[ VAR_NAME( parentNode ) ].id, name ) ) {
			Scr_Error( "cannot set entity builtin key/value to undefined" );
		}
	}
}

void RemoveVariable( unsigned short parentId, unsigned int name ) {
	unsigned short          handle = FindVariableIndexInternal( parentId, name );
	Variable               *slot = &scrVarIndirections[handle];
	VariableValueInternal  *entry = &scrVarNodes[slot->id];

	MakeVariableExternal( slot, &scrVarNodes[parentId] );
	FreeValue( entry );
}

void RemoveObjectVariable( unsigned short parentId, unsigned short childId ) {
	RemoveVariable( parentId, (unsigned int)childId + VAR_NAME_OBJECT_BASE );
}

void SafeRemoveArrayVariable( unsigned short parentId, unsigned int index ) {
	SafeRemoveVariable( parentId, GetInternalVariableIndex( index ) );
}

void RemoveArrayVariable( unsigned short parentId, unsigned int index ) {
	RemoveVariable( parentId, GetInternalVariableIndex( index ) );
}

void SafeRemoveVariable( unsigned short parentId, unsigned int name ) {
	unsigned short          handle = FindVariableIndexInternal( parentId, name );
	Variable               *slot;
	VariableValueInternal  *entry;

	if ( !handle ) {
		return;
	}
	slot = &scrVarIndirections[handle];
	entry = &scrVarNodes[slot->id];
	MakeVariableExternal( slot, &scrVarNodes[parentId] );
	FreeValue( entry );
}

void ClearObjectInternal( unsigned short id ) {
	Variable       *slot;
	unsigned short  childId;
	VariableValueInternal *parent = &scrVarNodes[id];

	slot = &scrVarIndirections[ parent->nextSibling ];
	childId = slot->id;
	while ( childId != id ) {
		MakeVariableExternal( slot, parent );
		slot = &scrVarIndirections[ scrVarNodes[childId].nextSibling ];
		childId = slot->id;
	}

	childId = scrVarIndirections[ parent->nextSibling ].id;
	while ( childId != id ) {
		VariableValueInternal *child = &scrVarNodes[childId];
		childId = scrVarIndirections[child->nextSibling].id;
		FreeValue( child );
	}
}

void ClearObject( unsigned short id ) {
	AddRefToObject( id );
	ClearObjectInternal( id );
	RemoveRefToObject( id );
}

unsigned short GetThreadNotifyName( unsigned short id ) {
	return (unsigned short)VAR_NAME( &scrVarNodes[id] );
}

void SetThreadNotifyName( unsigned short id, unsigned short name ) {
	SL_AddRefToString( name );
	scrVarNodes[id].status |= (unsigned int)name << VAR_STATUS_NAME_SHIFT;
}

void ClearThreadNotifyName( unsigned short id ) {
	SL_RemoveRefToString( GetThreadNotifyName( id ) );
	scrVarNodes[id].status &= 0xFF;
}

void KillThread( unsigned short id ) {
	unsigned short endonId;
	unsigned short self;
	unsigned short pauseSlot;
	unsigned short bucket;

	AddRefToObject( id );
	ClearObjectInternal( id );

	endonId = VAR_SELF( &scrVarNodes[id] );
	RemoveRefToObject( endonId );

	self = VAR_SELF( &scrVarNodes[id] );

	pauseSlot = FindObjectVariable( g_pauseArrayId, id );
	if ( pauseSlot ) {
		bucket = VAR_OBJECTID( &scrVarNodes[pauseSlot] );

		for ( ;; ) {
			unsigned short          entry;
			unsigned short          waiter;
			unsigned short          handle;

			entry = FindNextSibling( bucket );
			if ( !entry ) {
				break;
			}
			waiter = (unsigned short)VAR_NAME( &scrVarNodes[entry] );

			handle = FindVariableIndexInternal( bucket,
					(unsigned int)waiter + VAR_NAME_OBJECT_BASE );
			VM_CancelNotify( waiter,
					VAR_OBJECTID( &scrVarNodes[ scrVarIndirections[handle].id ] ) );

			scrVarNodes[waiter].status =
				( scrVarNodes[waiter].status & ~VAR_STATUS_TYPE_MASK ) | VAR_DEADTHREAD;

			RemoveVariable( bucket, (unsigned int)waiter + VAR_NAME_OBJECT_BASE );

			RemoveRefToObject( id );
		}

		RemoveObjectVariable( g_pauseArrayId, id );
	}

	if ( GetThreadNotifyName( id ) ) {
		pauseSlot = FindObjectVariable( g_pauseArrayId, self );
		bucket    = VAR_OBJECTID( &scrVarNodes[pauseSlot] );

		VM_CancelNotify( id,
			VAR_OBJECTID( &scrVarNodes[ FindObjectVariable( bucket, id ) ] ) );

		bucket = VAR_OBJECTID( &scrVarNodes[
			FindObjectVariable( g_pauseArrayId, self ) ] );
		RemoveObjectVariable( bucket, id );

		if ( VAR_ARRAYSIZE( &scrVarNodes[bucket] ) == 0 ) {
			RemoveObjectVariable( g_pauseArrayId, self );
		}
	}

	scrVarNodes[id].status = ( scrVarNodes[id].status & ~VAR_STATUS_TYPE_MASK ) | VAR_DEADTHREAD;
	RemoveRefToObject( id );
}

void SetVariableValue( unsigned short id, VariableValue *value ) {
	VariableValueInternal *node = &scrVarNodes[id];

	RemoveRefToValue( VAR_TYPE( node ), node->u );
	node->status &= ~VAR_STATUS_TYPE_MASK;
	node->status |= (unsigned int)value->type;
	node->u = value->u;
}

void SetNewVariableValue( unsigned short id, VariableValue *value ) {
	VariableValueInternal *node = &scrVarNodes[id];

	node->status |= (unsigned int)value->type;
	node->u = value->u;
}

VariableValue *GetVariableValueAddress( unsigned short id ) {
	return (VariableValue *)&scrVarNodes[id];
}

void ClearVariableValue( unsigned short id ) {
	VariableValueInternal *node = &scrVarNodes[id];

	RemoveRefToValue( VAR_TYPE( node ), node->u );
	node->status &= VAR_STATUS_STAT_MASK;
}

void SetVariableFieldValue( unsigned short id, VariableValue *value ) {
	VariableValueInternal *node = &scrVarNodes[id];
	switch ( node->status & VAR_STATUS_TYPE_MASK ) {
	case VAR_KEYVALUE:
		SetEntityFieldValue( node->status >> 8, VAR_KVENTNUM( node ), VAR_KVOFFSET( node ), value );
		return;
	case VAR_OBJECT:
		RemoveRefToObject( VAR_OBJECTID( node ) );
		break;
	case VAR_STRING:
	case VAR_ISTRING:
		SL_RemoveRefToString( node->u.stringValue );
		break;
	case VAR_VECTOR:
		RemoveRefToVector( node->u.vectorValue );
		break;
	}
	node->status &= ~VAR_STATUS_TYPE_MASK;
	node->status |= (unsigned int)value->type;
	node->u = value->u;
}

void GetVariableValue( unsigned short id, VariableValue *value ) {
	VariableValueInternal *entry = &scrVarNodes[id];

	value->type = VAR_TYPE( entry );
	value->u = entry->u;
}

void GetVariableFieldValue( unsigned short id, VariableValue *value ) {
	VariableValueInternal *node = &scrVarNodes[id];
	unsigned int type = node->status & VAR_STATUS_TYPE_MASK;
	switch ( type ) {
	case VAR_KEYVALUE:
		GetEntityFieldValue( VAR_NAME( node ), VAR_KVENTNUM( node ), VAR_KVOFFSET( node ), value );
		if ( value->type == VAR_OBJECT && GetVarType( value->u.halfword.lo ) == VAR_ARRAY ) {
			id = value->u.halfword.lo;
			RemoveRefToObject( id );
			value->u.halfword.lo = Scr_AllocArray();
			CopyArray( id, value->u.halfword.lo );
		}
		return;
	case VAR_OBJECT:
		AddRefToObject( VAR_OBJECTID( node ) );
		break;
	case VAR_STRING:
	case VAR_ISTRING:
		SL_AddRefToString( node->u.stringValue );
		break;
	case VAR_VECTOR:
		AddRefToVector( node->u.vectorValue );
		break;
	}
	value->type = type;
	value->u = node->u;
}

void GetSizeValue( VariableValue *value ) {
	if ( value->type == VAR_OBJECT ) {
		unsigned short object = value->u.halfword.lo;
		VariableValueInternal *objectNode = &scrVarNodes[object];
		int size;

		value->type = VAR_INTEGER;
		if ( VAR_TYPE( objectNode ) == VAR_ARRAY ) {
			size = VAR_ARRAYSIZE( objectNode );
		} else {
			size = 1;
		}
		value->u.intValue = size;
		RemoveRefToObject( object );
		return;
	}

	if ( value->type == VAR_STRING ) {
		unsigned short  handle = value->u.stringValue;
		const char     *text;

		value->type = VAR_INTEGER;
		text = SL_ConvertToString( handle );
		value->u.intValue = (int)strlen( text );
		SL_RemoveRefToString( handle );
		return;
	}

	Scr_Error( va( "size cannot be applied to %s", var_typename[value->type] ) );
}

unsigned int GetArraySize( unsigned short id ) {
	return VAR_ARRAYSIZE( &scrVarNodes[id] );
}

unsigned short FindNextSibling( unsigned short id ) {
	unsigned short nextSibling = scrVarNodes[id].nextSibling;

	if ( ( scrVarNodes[ scrVarIndirections[nextSibling].id ].status
			& VAR_STATUS_TYPE_MASK ) < VAR_THREAD ) {
		return scrVarIndirections[nextSibling].id;
	}
	return 0;

}

unsigned int GetVariableName( unsigned short id ) {
	return VAR_NAME( &scrVarNodes[id] );
}

unsigned short GetVariableKeyObject( unsigned short id ) {
	return (unsigned short)( VAR_NAME( &scrVarNodes[id] ) - VAR_NAME_OBJECT_BASE );
}

unsigned int GetEntityType( unsigned short id ) {
	VariableValueInternal *entityValue = &scrVarNodes[id];

	return VAR_NAME( entityValue );
}

unsigned short GetSelf( unsigned short id ) {
	return VAR_SELF( &scrVarNodes[id] );
}

unsigned int GetEntnum( unsigned short id ) {
	return VAR_ENTNUM( &scrVarNodes[id] );
}

unsigned short GetObject( unsigned short id ) {
	VariableValueInternal *node = &scrVarNodes[id];

	if ( VAR_TYPE( node ) == VAR_UNDEFINED ) {
		node->status |= VAR_OBJECT;
		VAR_OBJECTID( node ) = AllocObject();
	}
	return VAR_OBJECTID( node );
}

unsigned short GetArray( unsigned short id ) {
	VariableValueInternal *node = &scrVarNodes[id];

	if ( VAR_TYPE( node ) == VAR_UNDEFINED ) {
		node->status |= VAR_OBJECT;
		VAR_OBJECTID( node ) = Scr_AllocArray();
	}
	return VAR_OBJECTID( node );
}

unsigned short FindObject( unsigned short id ) {
	return VAR_OBJECTID( &scrVarNodes[id] );
}

bool IsFieldObject( unsigned short id ) {
	VariableValueInternal *entryValue;

	entryValue = &scrVarNodes[id];
	return (qboolean)( ( entryValue->status & VAR_STATUS_TYPE_MASK ) < VAR_ARRAY );
}

qboolean Scr_IsThreadAlive( unsigned short id ) {
	return VAR_TYPE( &scrVarNodes[id] ) == VAR_THREAD ? qtrue : qfalse;
}

int GetVarType( unsigned short id ) {
	return VAR_TYPE( &scrVarNodes[id] );
}

unsigned short CastFieldObject( VariableValue *value ) {
	VariableValue   objectValue;
	int             type;

	if ( value->type == VAR_OBJECT ) {
		type = GetVarType( value->u.halfword.lo );
		if ( type < VAR_ARRAY ) {
			objectValue.type = VAR_OBJECT;
			objectValue.u.halfword.lo = value->u.halfword.lo;
			SetVariableValue( g_tempVariable, &objectValue );
			return objectValue.u.halfword.lo;
		}
		Scr_Error( va( "%s is not an object", var_typename[type] ) );
	}
	Scr_Error( va( "%s is not an object", var_typename[value->type] ) );
	return 0;
}

void CopyArray( unsigned short sourceId, unsigned short destId ) {
	Variable *childSlot = &scrVarIndirections[scrVarNodes[sourceId].nextSibling];
	unsigned short childId = childSlot->id;

	while ( childId != sourceId ) {
		VariableValueInternal  *childNode = &scrVarNodes[childId];
		int                     childType = GetVarType( childId );
		Variable *destSlot = &scrVarIndirections[GetVariableIndexInternal( destId, GetVariableName( childId ) )];
		unsigned short          destChild = destSlot->id;
		VariableValueInternal  *destNode = &scrVarNodes[destChild];

		destNode->status |= (unsigned int)childType;

		if ( childType != VAR_OBJECT ) {
			destNode->u = childNode->u;
			AddRefToValue( childType, childNode->u );
		} else {
			if ( GetVarType( VAR_OBJECTID( childNode ) ) == VAR_ARRAY ) {
				VAR_OBJECTID( destNode ) = Scr_AllocArray();
				CopyArray( VAR_OBJECTID( childNode ), VAR_OBJECTID( destNode ) );
			} else {
				VAR_OBJECTID( destNode ) = VAR_OBJECTID( childNode );
				AddRefToObject( VAR_OBJECTID( childNode ) );
			}
		}

		childSlot = &scrVarIndirections[childNode->nextSibling];
		childId = childSlot->id;
	}
}

void EvalArray( VariableValue *index, VariableValue *container ) {
	unsigned short  childId;
	unsigned short  stringValue;
	const char     *s;
	const float    *vectorValue;
	VariableValueInternal *arrayValue;
	char            c[2];

	/* Scr_Error doesn't return, so the cases that end in one run on into the next */
	switch ( container->type ) {
	case VAR_STRING:
		if ( index->type == VAR_INTEGER ) {
			if ( index->u.intValue >= 0 ) {
				stringValue = container->u.stringValue;
				s = SL_ConvertToString( stringValue );
				if ( (unsigned int)index->u.intValue < strlen( s ) ) {
					index->type = VAR_STRING;
					c[0] = s[index->u.intValue];
					c[1] = 0;
					index->u.stringValue = SL_GetStringOfLen( c, 0, 2, 14 );
					SL_RemoveRefToString( stringValue );
					return;
				}
			}
			Scr_Error( va( "string index %d out of range", index->u.intValue ) );
		}
		Scr_Error( va( "%s is not a string index", var_typename[index->type] ) );
	case VAR_VECTOR:
		if ( index->type == VAR_INTEGER ) {
			if ( index->u.uintValue < 3 ) {
				vectorValue = container->u.vectorValue;
				index->type = VAR_FLOAT;
				index->u.floatValue = vectorValue[index->u.intValue];
				RemoveRefToVector( vectorValue );
				return;
			}
			Scr_Error( va( "vector index %d out of range", index->u.intValue ) );
		}
		Scr_Error( va( "%s is not a vector index", var_typename[index->type] ) );
	case VAR_OBJECT:
		arrayValue = &scrVarNodes[container->u.halfword.lo];
		if ( VAR_TYPE( arrayValue ) != VAR_ARRAY ) {
			g_error_index = 1;
			Scr_Error( va( "%s is not an array", var_typename[ VAR_TYPE( arrayValue ) ] ) );
		}

		switch ( index->type ) {
		case VAR_INTEGER:
			if ( IsValidArrayIndex( index->u.uintValue ) ) {
				childId = FindArrayVariable( container->u.halfword.lo, index->u.intValue );
				break;
			}
			Scr_Error( va( "array index %d out of range", index->u.intValue ) );
		case VAR_STRING:
			childId = FindVariable( container->u.halfword.lo, index->u.stringValue );
			SL_RemoveRefToString( index->u.stringValue );
			break;
		default:
			Scr_Error( va( "%s is not an array index", var_typename[index->type] ) );
			return;
		}
		if ( childId ) {
			GetVariableValue( childId, index );
			AddRefToValue( index->type, index->u );
			RemoveRefToObject( container->u.halfword.lo );
		} else {
			RemoveRefToObject( container->u.halfword.lo );
			index->type = VAR_UNDEFINED;
		}
		return;
	default:
		g_error_index = 1;
		Scr_Error( va( "%s is not an array, string, or vector", var_typename[container->type] ) );
		return;
	}
}

extern VariableValue *g_top;
extern int g_inparamcount;
/* follows a key/value node to the value behind it; index[1] is the scratch slot of the field read */
static __forceinline int Var_ResolveArrayObject( VariableValueInternal *node, VariableUnion *arrayU,
								   VariableValue *index ) {
	int type = VAR_TYPE( node );

	*arrayU = node->u;

	while ( type != VAR_OBJECT ) {
		if ( type != VAR_KEYVALUE ) break;
		g_top = index;
		index[1].type = VAR_UNDEFINED;
		( (int (*)( unsigned int, int, int ))scrImport.GetObjectField )( VAR_NAME( node ), VAR_KVENTNUM( node ), VAR_KVOFFSET( node ) );
		g_inparamcount = 0;
		*arrayU = index[1].u;
		type = index[1].type;
		RemoveRefToValue( type, index[1].u );
	}
	return type;
}

unsigned short Scr_EvalArrayIndex( unsigned short id, VariableValue *index ) {
	VariableValueInternal  *entryValue;
	VariableValueInternal  *arrayValue;
	VariableValue           resolvedArray;
	unsigned short          handle;
	unsigned short          name;

	entryValue = &scrVarNodes[id];
	resolvedArray.u = entryValue->u;
	resolvedArray.type = VAR_TYPE( entryValue );
	while ( resolvedArray.type != VAR_OBJECT ) {
		if ( resolvedArray.type != VAR_KEYVALUE ) {
			g_error_index = 1;
			Scr_Error( va( "%s is not an array", var_typename[resolvedArray.type] ) );
			break;
		}
		GetEntityFieldValue( VAR_NAME( entryValue ), VAR_KVENTNUM( entryValue ),
													 VAR_KVOFFSET( entryValue ), index + 1 );
		resolvedArray = index[1];
		RemoveRefToValue( resolvedArray.type, resolvedArray.u );
	}

	arrayValue = &scrVarNodes[resolvedArray.u.halfword.lo];
	if ( VAR_TYPE( arrayValue ) != VAR_ARRAY ) {
		g_error_index = 1;
		Scr_Error( va( "%s is not an array", var_typename[ VAR_TYPE( arrayValue ) ] ) );
	}

	if ( index->type == VAR_INTEGER ) {
		if ( IsValidArrayIndex( index->u.uintValue ) ) {
			handle = FindArrayVariableIndex( resolvedArray.u.halfword.lo, index->u.uintValue );
			if ( handle ) {
				return scrVarIndirections[handle].id;
			}
		} else {
			Scr_Error( va( "array index %d out of range", index->u.intValue ) );
		}
	} else if ( index->type == VAR_STRING ) {
		name = index->u.stringValue;
		handle = FindVariableIndexInternal( resolvedArray.u.halfword.lo, name );
		if ( handle ) {
			SL_RemoveRefToString( name );
			return scrVarIndirections[handle].id;
		}
	} else {
		Scr_Error( va( "%s is not an array index", var_typename[index->type] ) );
	}
	Scr_Error( "array index does not exist" );
	return 0;
}

unsigned short EvalArrayRef( unsigned short id, VariableValue *index ) {
	VariableValueInternal  *entryValue;
	VariableValueInternal  *arrayValue;
	VariableValue           resolvedArray;
	unsigned short          source;
	unsigned short          handle;

	entryValue = &scrVarNodes[id];
	resolvedArray.u = entryValue->u;
	resolvedArray.type = VAR_TYPE( entryValue );
	for ( ;; ) {
		if ( resolvedArray.type == VAR_UNDEFINED ) {
			resolvedArray.u.halfword.lo = Scr_AllocArray();
			entryValue->status |= VAR_OBJECT;
			entryValue->u = resolvedArray.u;
			goto add_index;
		}
		if ( resolvedArray.type == VAR_OBJECT ) {
			break;
		}
		if ( resolvedArray.type != VAR_KEYVALUE ) {
			g_error_index = 1;
			switch ( resolvedArray.type ) {
			case VAR_STRING:
				Scr_Error( "string characters cannot be individually changed" );
			case VAR_VECTOR:
				Scr_Error( "vector components cannot be individually changed" );
			default:
				Scr_Error( va( "%s is not an array", var_typename[resolvedArray.type] ) );
			}
			break;
		}
		GetEntityFieldValue( VAR_NAME( entryValue ), VAR_KVENTNUM( entryValue ),
													 VAR_KVOFFSET( entryValue ), index + 1 );
		resolvedArray = index[1];
		RemoveRefToValue( resolvedArray.type, resolvedArray.u );
	}

	arrayValue = &scrVarNodes[resolvedArray.u.halfword.lo];
	if ( VAR_TYPE( arrayValue ) != VAR_ARRAY ) {
		g_error_index = 1;
		Scr_Error( va( "%s is not an array", var_typename[ VAR_TYPE( arrayValue ) ] ) );
	}

	if ( VAR_REFCOUNT( arrayValue ) ) {
		source = resolvedArray.u.halfword.lo;
		RemoveRefToObject( source );
		resolvedArray.u.halfword.lo = Scr_AllocArray();
		CopyArray( source, resolvedArray.u.halfword.lo );
		entryValue->u = resolvedArray.u;
	}

add_index:
	if ( index->type == VAR_INTEGER ) {
		if ( IsValidArrayIndex( index->u.uintValue ) ) {
#ifdef SINGLEPLAYER
			return scrVarIndirections[ GetArrayVariableIndex( resolvedArray.u.halfword.lo, index->u.uintValue ) ].id;
#else
			return GetArrayVariable( resolvedArray.u.halfword.lo, index->u.uintValue );
#endif
		}
		Scr_Error( va( "array index %d out of range", index->u.intValue ) );
	}

	if ( index->type == VAR_STRING ) {
		handle = scrVarIndirections[ GetVariableIndexInternal( resolvedArray.u.halfword.lo, index->u.stringValue ) ].id;
		SL_RemoveRefToString( index->u.stringValue );
		return handle;
	}
	Scr_Error( va( "%s is not an array index", var_typename[index->type] ) );
	return 0;
}

void ClearArray( unsigned short id, VariableValue *index ) {
	VariableValueInternal  *entryValue;
	VariableValueInternal  *arrayValue;
	VariableValue           resolvedArray;
#ifndef SINGLEPLAYER
	unsigned short          source;
#endif

	entryValue = &scrVarNodes[id];
	resolvedArray.u = entryValue->u;
	resolvedArray.type = VAR_TYPE( entryValue );
	while ( resolvedArray.type != VAR_OBJECT ) {
		if ( resolvedArray.type != VAR_KEYVALUE ) {
			g_error_index = 1;
			Scr_Error( va( "%s is not an array", var_typename[resolvedArray.type] ) );
			break;
		}
		GetEntityFieldValue( VAR_NAME( entryValue ), VAR_KVENTNUM( entryValue ),
													 VAR_KVOFFSET( entryValue ), index + 1 );
		resolvedArray = index[1];
		RemoveRefToValue( resolvedArray.type, resolvedArray.u );
	}

	arrayValue = &scrVarNodes[resolvedArray.u.halfword.lo];
	if ( VAR_TYPE( arrayValue ) != VAR_ARRAY ) {
		g_error_index = 1;
		Scr_Error( va( "%s is not an array", var_typename[ VAR_TYPE( arrayValue ) ] ) );
	}

#ifndef SINGLEPLAYER
	if ( VAR_REFCOUNT( arrayValue ) ) {
		source = resolvedArray.u.halfword.lo;
		RemoveRefToObject( source );
		resolvedArray.u.halfword.lo = Scr_AllocArray();
		CopyArray( source, resolvedArray.u.halfword.lo );
		entryValue->u = resolvedArray.u;
	}
#endif

	if ( index->type == VAR_INTEGER ) {
		if ( IsValidArrayIndex( index->u.uintValue ) ) {
			SafeRemoveArrayVariable( resolvedArray.u.halfword.lo, index->u.uintValue );
			return;
		}
		Scr_Error( va( "array index %d out of range", index->u.intValue ) );
	}

	if ( index->type == VAR_STRING ) {
		SafeRemoveVariable( resolvedArray.u.halfword.lo, index->u.stringValue );
		SL_RemoveRefToString( index->u.stringValue );
	} else {
		Scr_Error( va( "%s is not an array index", var_typename[index->type] ) );
	}
}

void GetEmptyArray( VariableValue *value ) {
	value->type = VAR_OBJECT;
	value->u.halfword.lo = Scr_AllocArray();
}

void SetEmptyArray( unsigned short id ) {
	VariableValueInternal *node = &scrVarNodes[id];

	node->status |= VAR_OBJECT;
	VAR_OBJECTID( node ) = Scr_AllocArray();
}

void Scr_SetClassMap( scr_classStruct_t *classMap, unsigned int classCount ) {
	unsigned int i;

	g_classmap = classMap;
	g_classmap_size = classCount;

	for ( i = 0; i < classCount; i++ ) {
		VariableValueInternal  *node;
		unsigned short          child;

		child = scrVarIndirections[ GetVariableIndexInternal( g_entMapId, i ) ].id;
		node  = &scrVarNodes[child];
		if ( VAR_TYPE( node ) == VAR_UNDEFINED ) {
			node->status |= VAR_OBJECT;
			VAR_OBJECTID( node ) = Scr_AllocArray();
		}

		child = scrVarIndirections[ GetVariableIndexInternal( g_classMapId, i ) ].id;
		node  = &scrVarNodes[child];
		if ( VAR_TYPE( node ) == VAR_UNDEFINED ) {
			node->status |= VAR_OBJECT;
			VAR_OBJECTID( node ) = Scr_AllocArray();
		}

		classMap[i].id = VAR_OBJECTID( node );
	}
}

void Scr_RemoveClassMap( void ) {
	unsigned int i;

	if ( !g_bInited ) {
		return;
	}

	for ( i = 0; i < g_classmap_size; i++ ) {
		unsigned short handle;

		handle = FindVariableIndexInternal( g_classMapId, i );
		if ( handle ) {
			Variable *slot = &scrVarIndirections[handle];
			VariableValueInternal *child = &scrVarNodes[slot->id];

			MakeVariableExternal( slot,
				&scrVarNodes[ g_classMapId ] );
			FreeValue( child );
		}

		handle = FindVariableIndexInternal( g_entMapId, i );
		if ( handle ) {
			Variable *slot = &scrVarIndirections[handle];
			VariableValueInternal *child = &scrVarNodes[slot->id];

			MakeVariableExternal( slot,
				&scrVarNodes[ g_entMapId ] );
			FreeValue( child );
		}
	}
}

void Scr_AddClassField( unsigned short classId, const char *name, unsigned short offset ) {
	unsigned short          canonical;
	unsigned short          handle;
	unsigned short          childId;
	VariableValueInternal  *node;

	canonical = g_canonicalStrings[ SL_FindString( name ) ];
	if ( canonical ) {
		childId = scrVarIndirections[
			GetVariableIndexInternal( classId, GetInternalVariableIndex( canonical ) ) ].id;
		node = &scrVarNodes[childId];
		node->status = ( node->status & ~VAR_STATUS_TYPE_MASK ) | VAR_INTEGER;
		VAR_KVOFFSET( node ) = offset;
	}

	handle = SL_GetString_( name, 0, SCR_STRING_MT_TYPE_FIELD );
	childId = scrVarIndirections[ GetVariableIndexInternal( classId, handle ) ].id;
	SL_RemoveRefToString( handle );

	node = &scrVarNodes[childId];
	node->status = ( node->status & ~VAR_STATUS_TYPE_MASK ) | VAR_INTEGER;
	VAR_KVOFFSET( node ) = offset;
}

int Scr_GetOffset( unsigned short classId, const char *name ) {
	unsigned short handle = SL_ConvertFromString( name );
	unsigned short childId = FindVariable( classId, handle );

	if ( childId ) {
		return VAR_KVOFFSET( &scrVarNodes[childId] );
	}
	return -1;
}

unsigned short FindEntityId( int entnum, int classnum ) {
	unsigned short classRoot;
	unsigned short childId;

	classRoot = VAR_OBJECTID( &scrVarNodes[
		scrVarIndirections[ FindVariableIndexInternal( g_entMapId, classnum ) ].id ] );

	childId = FindArrayVariable( classRoot, entnum );
	if ( !childId ) {
		return 0;
	}
	return VAR_OBJECTID( &scrVarNodes[childId] );
}

unsigned short Scr_GetEntityId( int entnum, int classnum ) {
	unsigned short          classRoot;
	unsigned short          childId;
	VariableValueInternal  *node;
	unsigned short object;

	classRoot = VAR_OBJECTID( &scrVarNodes[
		scrVarIndirections[ FindVariableIndexInternal( g_entMapId, classnum ) ].id ] );


	childId = GetArrayVariable( classRoot, entnum );
	node = &scrVarNodes[childId];

	if ( VAR_TYPE( node ) != VAR_UNDEFINED ) {
		return VAR_OBJECTID( node );
	}

	object = AllocEntity( classnum, (unsigned short)entnum );
	node = &scrVarNodes[childId];
	node->status |= VAR_OBJECT;
	VAR_OBJECTID( node ) = object;
	return object;

}

void Scr_FreeEntityNum( int entnum, int classnum ) {
	unsigned short          classRoot;
	unsigned short          childId;
	unsigned short          entityId;
	VariableValueInternal  *entry;

	if ( !g_bInited ) {
		return;
	}

	classRoot = VAR_OBJECTID( &scrVarNodes[
		scrVarIndirections[ FindVariableIndexInternal( g_entMapId, classnum ) ].id ] );

	childId = FindArrayVariable( classRoot, entnum );
	if ( !childId ) {
		return;
	}

	entityId = VAR_OBJECTID( &scrVarNodes[childId] );
	entry = &scrVarNodes[entityId];
	entry->status = ( entry->status & ~VAR_STATUS_TYPE_MASK ) | VAR_DEADENTITY;

	AddRefToObject( entityId );
	VM_TerminateNotifyList( entityId );
	ClearObjectInternal( entityId );
	RemoveRefToObject( entityId );

	RemoveArrayVariable( classRoot, entnum );
}

void CopyEntity( unsigned short sourceId, unsigned short destId ) {
	unsigned short childId;

	for ( childId = FindNextSibling( sourceId ); childId; childId = FindNextSibling( childId ) ) {
		VariableValueInternal *childNode = &scrVarNodes[childId];

		if ( VAR_NAME( childNode ) != VAR_NAME_OBJECT_LIMIT ) {
			unsigned short          destChild;
			VariableValueInternal  *destNode;
			unsigned int            status;

			destChild = scrVarIndirections[
				GetVariableIndexInternal( destId, VAR_NAME( childNode ) ) ].id;
			destNode = &scrVarNodes[destChild];

			status = childNode->status & ~VAR_STATUS_STAT_MASK;
			destNode->status |= status;
			{ VariableUnion value = childNode->u;
			  destNode->u = value;
			  AddRefToValue( (int)(status & VAR_STATUS_TYPE_MASK), value ); }
		}
	}
}

void Scr_CopyEntityNum( int fromEntnum, int toEntnum, int classnum ) {
	unsigned short sourceId = FindEntityId( fromEntnum, classnum );

	if ( !sourceId ) {
		return;
	}
	if ( !FindNextSibling( sourceId ) ) {
		return;
	}
	CopyEntity( sourceId, Scr_GetEntityId( toEntnum, classnum ) );
}

unsigned short GetArrayVariable( unsigned short parentId, int index ) {
	return scrVarIndirections[ GetArrayVariableIndex( parentId, (unsigned int)index ) ].id;
}

#define SCR_SAVE_IDMAP_SIZE     ( VARIABLELIST_SIZE * (int)sizeof( unsigned short ) )


void WriteByte( unsigned char value ) {
	*(unsigned char *)TempMalloc( 1 ) = value;
}

char ReadByte( void ) {
	return *(unsigned char *)g_buf++;
}

void WriteShort( unsigned short value ) {
	*(unsigned short *)TempMalloc( 2 ) = value;
}

short ReadShort( void ) {
	short value = *(unsigned short *)g_buf;

	g_buf += 2;
	return value;
}

void WriteString( unsigned short id ) {
	int d0 = 0, d1 = 0, d2 = 0, d3 = 0, d4 = 0, d5 = 0, d6 = 0, d7 = 0, d8 = 0, d9 = 0;
	int d10 = 0, d11 = 0, d12 = 0, d13 = 0, d14 = 0, d15 = 0, d16 = 0, d17 = 0, d18 = 0, d19 = 0;
	int d20 = 0, d21 = 0, d22 = 0, d23 = 0, d24 = 0, d25 = 0, d26 = 0, d27 = 0, d28 = 0;
	const char *text = SL_ConvertToString( id );
	strcpy( (char *)TempMalloc( (int)strlen( text )+1 ), text );
}

void SafeWriteString( unsigned short id ) {
	if ( !id ) {
		WriteByte( 0 );
		return;
	}
	WriteByte( 1 );
	WriteString( id );
}

short ReadString( void ) {
	unsigned int  len = strlen( (const char *)g_buf ) + 1;
	short       handle;

	handle = SL_GetStringOfLen( (char *)g_buf, 0, len, SCR_STRING_MT_TYPE_TEMP );
	g_buf += len;
	return handle;
}

short SafeReadString( void ) {
	short string;

	if ( ReadByte() ) {
		string = ReadString();
	} else {
		string = 0;
	}
	return string;
}

void WriteFloat( float value ) {
	*(float *)TempMalloc( 4 ) = value;
}

float ReadFloat( void ) {
	float value = *(float *)g_buf;

	g_buf += 4;
	return value;
}

void WriteVector( const float *v ) {
	WriteFloat( v[0] );
	WriteFloat( v[1] );
	WriteFloat( v[2] );
}

float *ReadVector( void ) {
	float value[3];
	value[0] = (float)ReadFloat();
	value[1] = (float)ReadFloat();
	value[2] = (float)ReadFloat();
	return (float *)AllocVector( value ).vectorValue;
}

void WriteInt( int value ) {
	*(int *)TempMalloc( 4 ) = value;
}

int ReadInt( void ) {
	int value = *(unsigned int *)g_buf;

	g_buf += 4;
	return value;
}

int *WriteCodepos( const char *codePos ) {
	int  offset;
	int *dest;

	offset = codePos ? (int)codePos - scr_programBuffer : -1;
	dest = (int *)TempMalloc( 4 );
	*dest = offset;
	return dest;
}

int ReadCodepos( void ) {
	int offset = *(int *)g_buf;

	g_buf += 4;
	if ( offset >= 0 ) {
		return scr_programBuffer + offset;
	}
	return 0;
}

void WriteId( unsigned short id ) {
	WriteShort( g_saveIdMap[id] );
}

unsigned short ReadId( void ) {
	unsigned short saveId = *(unsigned short *)g_buf;
	unsigned short id;

	g_buf += 2;
	id = g_saveIdMapRev[saveId];
	AddRefToObject( id );
	return id;
}

void WriteBuffer( int len, const void *buf ) {
	char *dest;

	dest = (char *)TempMalloc( len );
	Com_Memcpy( dest, buf, len );
}

void ReadBuffer( char *buf, int len ) {
	Com_Memcpy( buf, g_buf, len );
	g_buf += len;
}

short Scr_ConvertThreadToSave( unsigned short id ) {
	if ( !id ) {
		return 0;
	}
	AddSaveObject( id );
	return g_saveIdMap[id];
}

/*
===========================
Scr_ConvertThreadFromLoad

The thread for a saved thread id, with a reference added.
===========================
*/
unsigned short Scr_ConvertThreadFromLoad( unsigned int handle ) {
	unsigned short saveId = (unsigned short)handle;
	unsigned short id;

	if ( !saveId ) {
		return 0;
	}
	id = g_saveIdMapRev[saveId];
	AddRefToObject( id );
	return id;
}

void WriteStack( const VariableStackBuffer *buf ) {
	unsigned short count = buf->size;
	const char *entry;
	int remaining;
	WriteShort( count );
	WriteInt( buf->time );
	WriteCodepos( buf->pos );
	WriteId( buf->localId );
	entry = (const char *)buf + SCR_STACKBUFFER_HEADER;
	if ( !count ) return;
	remaining = count;
	do {
		unsigned char type = (unsigned char)*entry++;
		VariableUnion value = *(const VariableUnion *)entry;
		entry += sizeof( VariableUnion );
		DoSaveEntryInternal( type, value );
	} while ( --remaining );
}

VariableStackBuffer *ReadStack( void ) {
	VariableStackBuffer *buf;
	unsigned short       count;
	int                  codePos;
	char                *entry;
	int                  i;

	count = *(unsigned short *)g_buf;
	g_buf += 2;

	i = count;
	buf = (VariableStackBuffer *)MT_Alloc(
			SCR_STACKENTRY_SIZE * i + SCR_STACKBUFFER_HEADER, 1 );
	buf->size = count;

	buf->time = *(unsigned int *)g_buf;
	g_buf += 4;

	codePos = *(const int *)g_buf;
	g_buf += 4;
	buf->pos = codePos >= 0 ? (const char *)(scr_programBuffer + codePos) : NULL;

	buf->localId = ReadId();

	entry = (char *)buf + SCR_STACKBUFFER_HEADER;
	if ( count ) do {
		VariableValue value;

		DoLoadEntryInternal( &value );
		*entry++ = (char)value.type;
		*(VariableUnion *)entry = value.u;
		entry += sizeof( VariableUnion );
	} while ( --i );
	return buf;
}

void AddSaveStack( const VariableStackBuffer *buf ) {
	const char *entry = (const char *)buf;
	unsigned short count;
	int remaining;
	AddSaveObject( ((const VariableStackBuffer *)entry)->localId );
	count = ((const VariableStackBuffer *)entry)->size;
	entry += SCR_STACKBUFFER_HEADER;
	if ( !count ) return;
	remaining = count;
	do {
		unsigned char type = (unsigned char)*entry++;
		VariableUnion value = *(const VariableUnion *)entry;
		entry += sizeof( VariableUnion );
		AddSaveEntry( type, value );
	} while ( --remaining );
}

void AddSaveEntry( unsigned char type, VariableUnion u ) {
	switch ( type ) {
	case VAR_OBJECT:
		AddSaveObject( u.halfword.lo );
		break;
	case VAR_STACK:
		AddSaveStack( u.stackValue );
		break;
	}
}

void AddSaveEntry( VariableValueInternal *node ) {
	AddSaveEntry( (unsigned char)VAR_TYPE( node ), node->u );
}

float Scr_GetEntryUsage( unsigned char type, VariableUnion u ) {
	if ( type == VAR_OBJECT ) {
		VariableValueInternal *node = &scrVarNodes[u.halfword.lo];
		if ( VAR_TYPE( node ) == VAR_ARRAY ) {
			float usage = Scr_GetObjectUsage( u.halfword.lo );
			return usage / ((float)VAR_REFCOUNT( node ) + 1.0f);
		}
	}
	return 0.0f;
}

/*
===================
Scr_GetEntryUsage
===================
*/
float Scr_GetEntryUsage( VariableValueInternal *node ) {
	return Scr_GetEntryUsage( (unsigned char)VAR_TYPE( node ), node->u ) + 1.0f;
}

void DoSaveEntryInternal( unsigned char type, VariableUnion u ) {
	WriteByte( (char)type );

	switch ( type & VAR_STATUS_TYPE_MASK ) {
	case VAR_STRING:
	case VAR_ISTRING:
		WriteString( u.stringValue );
		break;
	case VAR_VECTOR:
		WriteVector( u.vectorValue );
		break;
	case VAR_FLOAT:
		WriteFloat( u.floatValue );
		break;
	case VAR_INTEGER:
		WriteInt( u.intValue );
		break;
	case VAR_ANIMATION:
		WriteInt( (int)u.uintValue );
		break;
	case VAR_CODEPOS:
	case VAR_FUNCTION:
		WriteCodepos( u.codePosValue );
		break;
	case VAR_OBJECT:
		WriteId( u.halfword.lo );
		break;
	case VAR_STACK:
		WriteStack( u.stackValue );
		break;
	default:
		break;
	}
}

void DoSaveEntry( VariableValue *value, unsigned int name, bool bIntern ) {
	DoSaveEntryInternal( (unsigned char)value->type, value->u );

	if ( bIntern && name < VAR_NAME_OBJECT_LIMIT ) {
		if ( name < VAR_NAME_OBJECT_BASE ) {
			WriteByte( 2 );
			WriteString( (unsigned short)name );
		} else {
			WriteByte( 3 );
			WriteId( (unsigned short)name );
		}
		return;
	}

	if ( name < VAR_NAME_OBJECT_BASE ) {
		WriteByte( 0 );
		WriteShort( (unsigned short)name );
	} else {
		WriteByte( 1 );
		WriteInt( (int)name );
	}
}

void DoLoadEntryInternal( VariableValue *value ) {
	unsigned char type = (unsigned char)ReadByte();

	value->type = type;

	switch ( type & VAR_STATUS_TYPE_MASK ) {
	case VAR_STRING:
	case VAR_ISTRING:
		value->u.stringValue = (unsigned short)ReadString();
		break;
	case VAR_VECTOR:
		value->u.vectorValue = (const float *)ReadVector();
		break;
	case VAR_FLOAT:
		value->u.floatValue = ReadFloat();
		break;
	case VAR_INTEGER:
		value->u.intValue = ReadInt();
		break;
	case VAR_ANIMATION:
		value->u.intValue = ReadInt();
		break;
	case VAR_CODEPOS:
	case VAR_FUNCTION:
		value->u.codePosValue = (const char *)ReadCodepos();
		break;
	case VAR_OBJECT:
		value->u.halfword.lo = ReadId();
		break;
	case VAR_STACK:
		value->u.stackValue = ReadStack();
		break;
	default:
		break;
	}
}

unsigned int DoLoadEntry( VariableValue *value ) {
	unsigned char   tag;
	unsigned int    name;

	DoLoadEntryInternal( value );

	tag = (unsigned char)*g_buf;
	g_buf += 1;

	switch ( tag ) {
	case 0:
		name = (unsigned short)ReadShort();
		break;
	case 1:
		name = *(unsigned int *)g_buf;
		g_buf += 4;
		break;
	case 2:
		name = (unsigned short)ReadString();
		break;
	case 3:
		name = (unsigned short)ReadId() + VAR_NAME_OBJECT_BASE;
		break;
	default:
		name = 0;
		break;
	}
	return name;
}

void AddSaveObject( unsigned short id ) {
	unsigned short *saveMap = g_saveIdMap;
	while ( !saveMap[id] ) {
		VariableValueInternal *node;
		int parentType;
		unsigned char isArray;
		unsigned short child;
		++g_savecount;
		saveMap[id] = g_savecount;
		g_saveIdMapRev[g_savecount] = id;
		node = &scrVarNodes[id];
		parentType = VAR_TYPE( node );
		isArray = parentType == VAR_ARRAY;
		for ( child = FindNextSibling( id ); child; child = FindNextSibling( child ) ) {
			VariableValueInternal *entry = &scrVarNodes[child];
			if ( isArray ) {
				unsigned int name = VAR_NAME( entry );
				if ( name >= VAR_NAME_OBJECT_BASE && name < VAR_NAME_OBJECT_LIMIT ) AddSaveObject( (unsigned short)name );
			}
			AddSaveEntry( (unsigned char)VAR_TYPE( entry ), entry->u );
		}
		saveMap = g_saveIdMap;
		if ( parentType != VAR_THREAD ) return;
		id = VAR_SELF( node );
	}
}

float Scr_GetEndonUsage( unsigned short id ) {
	unsigned short handle;
	unsigned short node;

	handle = FindVariableIndexInternal( g_pauseArrayId,
										id + VAR_NAME_OBJECT_BASE );
	node = scrVarIndirections[handle].id;
	if ( node ) {
		return Scr_GetObjectUsage( VAR_OBJECTID( &scrVarNodes[node] ) );
	}
	return 0.0f;
}

float Scr_GetObjectUsage( unsigned short id ) {
	float           usage;
	unsigned short  child;

	usage = 1.0f;
	for ( child = FindNextSibling( id ); child; child = FindNextSibling( child ) ) {
		usage += Scr_GetEntryUsage( &scrVarNodes[child] );
	}
	return usage;
}

float Scr_GetThreadUsage( const VariableStackBuffer *buf, float *endonUsage ) {
	int             size;
	const char     *pos;
	float           usage;

	size  = buf->size;
	pos   = (const char *)buf + SCR_STACKBUFFER_HEADER + SCR_STACKENTRY_SIZE * size;
	usage = Scr_GetObjectUsage( buf->localId );
	*endonUsage = Scr_GetEndonUsage( buf->localId );

	while ( size ) {
		unsigned char   type;
		VariableUnion   u;

		pos -= 4;
		u = *(const VariableUnion *)pos;
		pos--;
		type = (unsigned char)*pos;
		size--;
		if ( type != VAR_CODEPOS ) {
			usage += Scr_GetEntryUsage( type, u );
		} else {
			pos -= 4;
			u = *(const VariableUnion *)pos;
			pos--;
			size--;
			usage += Scr_GetObjectUsage( u.halfword.lo );
			*endonUsage += Scr_GetEndonUsage( u.halfword.lo );
		}
	}
	return usage;
}

void DoSaveObjectInfo( unsigned short id ) {
	VariableValueInternal  *node = &scrVarNodes[id];
	unsigned char           status;
	bool           bArray;
	unsigned short          count;
	unsigned short          child;

	status = (unsigned char)( node->status & 0x9F );
	WriteByte( (char)status );

	if ( ( status & VAR_STATUS_TYPE_MASK ) == VAR_THREAD ) {
		WriteId( VAR_SELF( node ) );
		SafeWriteString( (unsigned short)VAR_NAME( node ) );
	} else if ( ( status & VAR_STATUS_TYPE_MASK ) == VAR_ENTITY
			 || ( status & VAR_STATUS_TYPE_MASK ) == VAR_DEADENTITY ) {
		WriteShort( (short)VAR_ENTNUM( node ) );
		WriteShort( (short)VAR_NAME( node ) );
	}

	bArray = VAR_TYPE( node ) == VAR_ARRAY;

	count = 0;
	for ( child = FindNextSibling( id ); child; child = FindNextSibling( child ) ) {
		count++;
	}
	WriteShort( (short)count );

	for ( child = FindNextSibling( id ); child; child = FindNextSibling( child ) ) {
		VariableValueInternal  *entry = &scrVarNodes[child];
		VariableValue           value;

		value.type = (unsigned char)( entry->status & 0x9F );
		value.u    = entry->u;
		DoSaveEntry( &value, VAR_NAME( entry ), bArray );
	}
}

void DoLoadObjectInfo( unsigned short id ) {
	VariableValueInternal  *node = &scrVarNodes[id];
	int                     status;
	unsigned char           type;
	unsigned char           bArray;
	unsigned short          count;
	int                     i;

	type = *(unsigned char *)g_buf;
	g_buf += 1;

	status = ( node->status & ~VAR_STATUS_TYPE_MASK ) | type;
	node->status = status;
	type &= VAR_STATUS_TYPE_MASK;
	if ( type == VAR_THREAD ) {
		unsigned short saveId;
		unsigned short self;

		saveId = *(unsigned short *)g_buf;
		g_buf += 2;
		self = g_saveIdMapRev[saveId];
		AddRefToObject( self );
		VAR_SELF( node ) = self;

		node->status |= (unsigned int)(unsigned short)SafeReadString()
						<< VAR_STATUS_NAME_SHIFT;
	} else if ( type == VAR_ENTITY || type == VAR_DEADENTITY ) {
		VAR_ENTNUM( node ) = ReadShort();
		node->status = status | (unsigned int)(unsigned short)ReadShort() << VAR_STATUS_NAME_SHIFT;
	} else if ( type == VAR_ARRAY ) {
		VAR_ARRAYSIZE( node ) = 0;
	}

	bArray = type == VAR_ARRAY ? qtrue : qfalse;

	count = (unsigned short)ReadShort();

	for ( i = count; i > 0; i-- ) {
		VariableValue   value;
		unsigned int    name;
		VariableValueInternal *entry;

		name  = DoLoadEntry( &value );
		entry = &scrVarNodes[ scrVarIndirections[ GetVariableIndexInternal( id, name ) ].id ];

		if ( bArray ) {
			if ( name < VAR_NAME_OBJECT_BASE ) {
				SL_RemoveRefToString( (unsigned short)name );
			} else if ( name < VAR_NAME_OBJECT_LIMIT ) {
				RemoveRefToObject( (unsigned short)name );
			}
		}

		entry->status |= (unsigned int)value.type;
		entry->u = value.u;
	}
}

void Scr_SavePre( int sys ) {
	unsigned int i;

	g_saveIdMap = (unsigned short *)Hunk_AllocateTempMemoryHighInternal( SCR_SAVE_IDMAP_SIZE );
	g_saveIdMapRev = (unsigned short *)Hunk_AllocateTempMemoryHighInternal( SCR_SAVE_IDMAP_SIZE );
	Com_Memset( g_saveIdMap, 0, SCR_SAVE_IDMAP_SIZE );

	g_savecount = 0;

	AddSaveObject( g_levelId );
	AddSaveObject( g_animId );
	AddSaveObject( g_timeArrayId );
	AddSaveObject( g_pauseArrayId );

	for ( i = 0; i < g_classmap_size; i++ ) {
		AddSaveObject( VAR_OBJECTID( &scrVarNodes[
			scrVarIndirections[ FindVariableIndexInternal( g_entMapId, i ) ].id ] ) );
		AddSaveObject( VAR_OBJECTID( &scrVarNodes[
			scrVarIndirections[ FindVariableIndexInternal( g_classMapId, i ) ].id ] ) );
	}

	AddSaveEntry( &scrVarNodes[g_gameId] );
}

void WriteGameEntry( void ) {
	DoSaveEntryInternal( (unsigned char)( scrVarNodes[g_gameId].status & 0x9F ),
						 scrVarNodes[g_gameId].u );
}

void ReadGameEntry( void ) {
	VariableValue value;

	g_gameId = AllocValue();
	DoLoadEntryInternal( &value );
	scrVarNodes[g_gameId].status |= (unsigned int)value.type;
	scrVarNodes[g_gameId].u = value.u;
}

void Scr_SavePost( void ) {
	unsigned int i;

	WriteInt( (int)g_time );
	WriteShort( (short)g_savecount );

	for ( i = 1; i <= g_savecount; i++ ) {
		DoSaveObjectInfo( g_saveIdMapRev[i] );
	}

	WriteGameEntry();

	WriteId( g_levelId );
	WriteId( g_animId );
	WriteId( g_timeArrayId );
	WriteId( g_pauseArrayId );

	for ( i = 0; i < g_classmap_size; i++ ) {
		WriteId( VAR_OBJECTID( &scrVarNodes[
			scrVarIndirections[ FindVariableIndexInternal( g_entMapId, i ) ].id ] ) );
	}
}

int Scr_SaveShutdown( void ) {
	return Hunk_ClearTempMemoryHigh();
}

void Scr_LoadPre( void ) {
	unsigned int    i;
	VariableValue   value;

	g_buf = (char *)Scr_LoadRead( 4 );
	g_buf = (char *)Scr_LoadRead( *(int *)g_buf );

	g_time = (unsigned int)ReadInt();
	g_savecount = (unsigned short)ReadShort();

	g_saveIdMap = (unsigned short *)Hunk_AllocateTempMemoryInternal( SCR_SAVE_IDMAP_SIZE );
	g_saveIdMapRev = (unsigned short *)Hunk_AllocateTempMemoryInternal(
						2 * (int)g_savecount + 2 );

	for ( i = 1; i <= g_savecount; i++ ) {
		unsigned short id = AllocObject();

		g_saveIdMapRev[i]  = id;
		g_saveIdMap[id] = (unsigned short)i;
	}

	for ( i = 1; i <= g_savecount; i++ ) {
		DoLoadObjectInfo( g_saveIdMapRev[i] );
	}

	ReadGameEntry();

	g_levelId      = ReadId();
	g_animId       = ReadId();
	g_timeArrayId        = ReadId();
	g_pauseArrayId = ReadId();

	value.type = VAR_OBJECT;
	for ( i = 0; i < g_classmap_size; i++ ) {
		value.u.halfword.lo = ReadId();
		SetVariableValue(
			scrVarIndirections[ FindVariableIndexInternal( g_entMapId, i ) ].id,
			&value );
	}
}

void Scr_LoadShutdown( void ) {
	unsigned int i;

	for ( i = 1; i <= g_savecount; i++ ) {
		RemoveRefToObject( g_saveIdMapRev[i] );
	}

	Hunk_FreeTempMemory( g_saveIdMapRev );
	Hunk_FreeTempMemory( g_saveIdMap );
}

short Scr_FindField( const char *name, int *typeOut ) {
	const char *cursor = g_fieldBuffer;

	while ( *cursor ) {
		unsigned int nameSize = strlen( cursor ) + 1;

		if ( !stricmp( name, cursor ) ) {
			unsigned short offset;
			int            type;

			cursor += nameSize;
			type = (int)(signed char)cursor[2];
			memcpy( &offset, cursor, sizeof( offset ) );
			*typeOut = type;
			return (short)offset;
		}
		cursor += nameSize + 3;
	}
	return 0;
}

static void Scr_AddFieldsForFile( const char *filename ) {
	fileHandle_t    f;
	int             length;
	char           *fileText;
	char           *parse;

	length = FS_FOpenFileByMode( filename, &f, FS_READ );
	if ( length < 0 ) {
		Com_Error( ERR_DROP, va( "\x15" "cannot find '%s'", filename ) );
	}

	fileText = (char *)Hunk_AllocateTempMemoryHighInternal( length + 1 );
	FS_Read( fileText, length, f );
	fileText[length] = '\0';
	FS_FCloseFile( f );

	parse = fileText;
	Com_BeginParseSession( "Scr_AddFields" );

	for ( ;; ) {
		char           *token;
		int             fieldType;
		unsigned int    nameSize;
		unsigned short  canonical;
		int             existingType;
		char           *record;
		int             i;

		token = Com_Parse( &parse );
		if ( parse == NULL ) {
			break;
		}

		if ( !strcmp( token, "float" ) ) {
			fieldType = VAR_FLOAT;
		} else if ( !strcmp( token, "int" ) ) {
			fieldType = VAR_INTEGER;
		} else if ( !strcmp( token, "string" ) ) {
			fieldType = VAR_STRING;
		} else {
			Com_Error( ERR_DROP, va( "\x15" "unknown type '%s' in '%s'", token, filename ) );
			return;
		}

		token = Com_Parse( &parse );
		if ( parse == NULL ) {
			Com_Error( ERR_DROP, va( "\x15" "missing field name in '%s'", filename ) );
		}

		nameSize = strlen( token ) + 1;
		for ( i = nameSize - 1; i >= 0; i-- ) {
			token[i] = (char)tolower( token[i] );
		}

		canonical = SL_FindCanonicalString( token );
		if ( !canonical ) {
			continue;
		}

		if ( Scr_FindField( token, &existingType ) ) {
			Com_Error( ERR_DROP, "\x15" "duplicate key '%s' in '%s'", token, filename );
		}

		record = (char *)TempMalloc( (int)nameSize + 3 );
		strcpy( record, token );
		record += nameSize;
		*(unsigned short *)record = canonical;
		record += 2;
		record[0] = (char)fieldType;
		record[1] = '\0';
	}

	Com_EndParseSession();
	Hunk_ClearTempMemoryHigh();
}

void Scr_AddFields( const char *path, const char *extension ) {
	char  **files;
	int     numfiles;
	int     i;
	char   *terminator;

	files = FS_ListFiles( path, extension, &numfiles );

	TempMemoryReset();
	g_fieldBuffer = (char *)Hunk_AllocLowInternal( 0 );
	g_fieldBuffer[0] = '\0';

	for ( i = 0; i < numfiles; i++ ) {
		char qpath[64];

		sprintf( qpath, "%s/%s", path, files[i] );
		Scr_AddFieldsForFile( qpath );
	}

	if ( files ) {
		FS_FreeFileList( files );
	}

	terminator  = (char *)TempMalloc( 1 );
	*terminator = '\0';
	Hunk_ConvertTempToPermLowInternal();
}

void Scr_FreeValue( unsigned short id ) {
	RemoveRefToObject( id );
}

int Scr_MakeValuePrimitive( unsigned short parentId ) {
	unsigned short          id;
	VariableValueInternal  *entryValue;
	unsigned int            status;
	unsigned int            name;

	if ( VAR_TYPE( &scrVarNodes[parentId] ) != VAR_ARRAY ) {
		return 0;
	}

	/* removing a child restarts the walk */
restart:
	for ( id = FindNextSibling( parentId ); id; id = FindNextSibling( id ) ) {
		entryValue = &scrVarNodes[id];
		status = entryValue->status;
		name = status >> VAR_STATUS_NAME_SHIFT;
		switch ( status & VAR_STATUS_TYPE_MASK ) {
		case VAR_CODEPOS:
		case VAR_FUNCTION:
		case VAR_STACK:
		case VAR_ANIMATION:
			RemoveVariable( parentId, name );
			goto restart;
		case VAR_OBJECT:
			if ( !Scr_MakeValuePrimitive( entryValue->u.halfword.lo ) ) {
				RemoveVariable( parentId, name );
				goto restart;
			}
			break;
		}
	}
	return 1;
}

void Scr_AllocGameVariable( void ) {
	if ( !g_gameId ) {
		g_gameId = AllocValue();
		SetEmptyArray( g_gameId );
	}
}

void Scr_FreeGameVariable( int bComplete ) {
	if ( bComplete ) {
		FreeValue( &scrVarNodes[ g_gameId ] );
		g_gameId = 0;
		return;
	}
	Scr_MakeValuePrimitive( VAR_OBJECTID( &scrVarNodes[ g_gameId ] ) );
}

unsigned int *Scr_GetChecksum( unsigned int *out ) {
	out[0] = scr_checksum;
	out[1] = scr_programLen;
	out[2] = scr_endScriptBuffer - scr_programBuffer;
	return out;
}
