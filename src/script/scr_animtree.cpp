extern "C" {
#include "../qcommon/qcommon.h"
}
#include "../xanim/xanim_local.h"

#include <ctype.h>
#include <string.h>

#define SCR_ANIMTREE_POOL_COUNT     2       /* g_xanim_user selects one */
#define SCR_ANIMTREE_SLOTS          128

int             g_xanim_num[SCR_ANIMTREE_POOL_COUNT];
unsigned short  g_using_xanim_lookup[SCR_ANIMTREE_POOL_COUNT * SCR_ANIMTREE_SLOTS];
extern "C" {
XAnim          *g_xanim_lookup[SCR_ANIMTREE_POOL_COUNT * SCR_ANIMTREE_SLOTS];
}


#define SCR_ANIMTREE_AT( slot ) \
	g_xanim_lookup[ SCR_ANIMTREE_SLOTS * g_xanim_user + (slot) ]
#define SCR_ANIMTREE_NAME_AT( slot ) \
	g_using_xanim_lookup[ SCR_ANIMTREE_SLOTS * g_xanim_user + (slot) ]

#define XAnimLoadFile XAnimPrecache

/* the animtree being loaded */
unsigned short g_animtree_node;

static const char  *g_start;
static char        *g_pos;

#define SCR_ANIM_PROP_LOOPSYNC      0x01
#define SCR_ANIM_PROP_NONLOOPSYNC   0x02
#define SCR_ANIM_PROP_COMPLETE      0x08

static const char *propertyNames[3] = {
	"loopsync", "nonloopsync", "complete"
};

#define SCR_ANIMTREE_CHILD_ANIMS    0
#define SCR_ANIMTREE_CHILD_TREE     1

#define SCR_ANIMTREE_NAME_TYPE      4

#include "scr_local.h"
extern "C" {
qboolean g_bAnimCheck;
}
int g_animTreeIndex;

/* the per-frame com_animCheck latch */
void SetAnimCheck( int result ) {
	g_bAnimCheck = (qboolean)result;
}

void AnimTreeCompileError( const char *message ) {
	const char *errorPos = Com_GetLastTokenPos();

	Com_EndParseSession();
	CompileError( (unsigned int)( errorPos - g_start ), "%s", message );
}

unsigned int GetAnimTreeParseProperties( void ) {
	unsigned int flags = 0;

	for ( ;; ) {
		const char     *token = Com_ParseOnLine( &g_pos );
		unsigned int    i;

		if ( !token[0] ) {
			return flags;
		}

		for ( i = 0; i < 3; i++ ) {
			if ( !stricmp( token, propertyNames[i] ) ) {
				break;
			}
		}

		switch ( i ) {
		case 0:  flags |= SCR_ANIM_PROP_LOOPSYNC;    break;
		case 1:  flags |= SCR_ANIM_PROP_NONLOOPSYNC; break;
		case 2:  flags |= SCR_ANIM_PROP_COMPLETE;    break;
		default: AnimTreeCompileError( "unknown anim property" ); break;
		}
	}
}

void Scr_EmitAnimationInternal( char *animRef, unsigned short animName,
										   unsigned short tree, unsigned int sourcePos ) {
	unsigned short  handle;
	VariableValue  *stored;
	VariableValue   value;

	if ( g_developer_statement ) {
		CompileError( sourcePos, "cannot reference animation from /# ... #/ comment" );
		return;
	}

	handle = FindVariable( tree, animName );
	if ( !handle ) {
		handle = GetVariable( tree, animName );
		*(unsigned int *)animRef = 0;
		value.type = VAR_CODEPOS;
		value.u.pointerValue = animRef;
		SetVariableValue( handle, &value );
		return;
	}
	stored = GetVariableValueAddress( handle );
	*(unsigned int *)animRef = (unsigned int)stored->u.pointerValue;
	stored->u.pointerValue = animRef;
}

void Scr_EmitAnimation( char *animRef, unsigned short animName, unsigned int sourcePos ) {
	if ( !g_animTreeNames ) {
		CompileError( sourcePos, "#using_animtree was not specified" );
		return;
	}
	Scr_EmitAnimationInternal( animRef, animName, g_animTreeNames, sourcePos );
}

unsigned char AnimTreeParseInternal( unsigned short parentHandle,
									 unsigned short treeHandle,
									 bool addEmptyVoid,
									 bool addLoopingVoid,
									 bool forceLoadedChildren ) {
	unsigned short  animName;
	unsigned short  animNode;
	unsigned int    properties;
	unsigned char   missingFromTree;
	unsigned char   hitEndOfFile;
	const char     *token;
	VariableValue   value;

	value.type = VAR_INTEGER;
	animName = 0;
	animNode = 0;
	properties = 0;
	missingFromTree = qfalse;

	for ( ;; ) {
		token = Com_Parse( &g_pos );
		if ( g_pos == NULL ) {
			hitEndOfFile = qtrue;
			break;
		}

		if ( Scr_IsIdentifier( token ) ) {
			if ( missingFromTree ) {
				RemoveVariable( parentHandle, animName );
			}

			animName = SL_GetLowercaseString_( token, SCR_STRING_USER_CANONICAL, SCR_ANIMTREE_NAME_TYPE );
			if ( FindVariable( parentHandle, animName ) ) {
				AnimTreeCompileError( "duplicate animation" );
			}
			animNode = GetVariable( parentHandle, animName );

			missingFromTree = !forceLoadedChildren
						   && !FindVariable( treeHandle, animName )
						   && !g_bAnimCheck;

			properties = 0;
			token = Com_ParseOnLine( &g_pos );
			if ( !token[0] ) {
				continue;
			}
			if ( Scr_IsIdentifier( token ) ) {
				AnimTreeCompileError( "FIXME: aliases not yet implemented" );
			}
			if ( token[0] != ':' || token[1] ) {
				AnimTreeCompileError( "bad token" );
			}

			properties = GetAnimTreeParseProperties();
			token = Com_Parse( &g_pos );
			if ( token[0] != '{' || token[1] ) {
				AnimTreeCompileError(
					"properties cannot be applied to primitive animations" );
			}
		}

		if ( token[0] == '{' ) {
			unsigned short  childArray;

			if ( token[1] ) {
				AnimTreeCompileError( "bad token" );
			}
			token = Com_ParseOnLine( &g_pos );
			if ( token[0] ) {
				AnimTreeCompileError( "token not allowed after '{'" );
			}
			if ( !animNode ) {
				AnimTreeCompileError( "no animation specified for this block" );
			}

			childArray = GetArray( animNode );


			if ( AnimTreeParseInternal( childArray, treeHandle,
										missingFromTree ? qfalse : qtrue,
										( properties & SCR_ANIM_PROP_LOOPSYNC ) ? qtrue : qfalse,
										forceLoadedChildren || ( ( properties & 0x08 ) && !missingFromTree ) ) ) {
				AnimTreeCompileError( "unexpected end of file" );
			}

			if ( GetArraySize( childArray ) ) {
				value.u.intValue = (int)properties;
				SetVariableValue( GetArrayVariable( childArray, 0 ), &value );
			} else {
				RemoveVariable( parentHandle, animName );
			}

			animNode        = 0;
			missingFromTree = qfalse;
			continue;
		}

		if ( token[0] == '}' ) {
			if ( token[1] ) {
				AnimTreeCompileError( "bad token" );
			}
			token = Com_ParseOnLine( &g_pos );
			if ( token[0] ) {
				AnimTreeCompileError( "token not allowed after '}'" );
			}
			hitEndOfFile = qfalse;
			break;
		}

		AnimTreeCompileError( "bad token" );
	}

	if ( missingFromTree ) {
		RemoveVariable( parentHandle, animName );
	}

	if ( addEmptyVoid && GetArraySize( parentHandle ) == 0 ) {
		const char     *voidName = addLoopingVoid ? "void_loop" : "void";
		unsigned short  handle;

		handle = SL_GetString_( voidName, 0, SCR_ANIMTREE_NAME_TYPE );
		GetVariable( parentHandle, handle );
		SL_RemoveRefToString( handle );
	}

	return hitEndOfFile;
}

void Scr_AnimTreeParse( const char *source, unsigned short parentHandle,
						unsigned short treeHandle ) {
	Com_BeginParseSession( "Scr_AnimTreeParse" );
	g_pos = (char *)source;
	g_start = source;

	if ( !AnimTreeParseInternal( parentHandle, treeHandle, qtrue, qfalse, qfalse ) ) {
		AnimTreeCompileError( "bad token" );
	}
	Com_EndParseSession();
}

void *Hunk_AllocXAnimPrecache( int size ) {
	return (void *)Hunk_AllocAlignInternal( size, 4 );
}

int Scr_GetAnimTreeSize( unsigned short handle ) {
	unsigned short  child;
	int             nodeCount = 0;

	for ( child = FindNextSibling( handle ); child != 0; child = FindNextSibling( child ) ) {
		if ( GetVariableName( child ) >= VAR_NAME_OBJECT_BASE ) {
			continue;
		}
		if ( GetVarType( child ) == VAR_OBJECT ) {
			nodeCount += Scr_GetAnimTreeSize( FindObject( child ) );
		} else {
			nodeCount++;
		}
	}

	if ( nodeCount ) {
		nodeCount++;
	}
	return nodeCount;
}

void ConnectScriptToAnim( unsigned short unresolvedRoot, int nodeIndex,
						  unsigned short treeName, unsigned short animName,
						  int treeIndex ) {
	unsigned short  handle;
	VariableValue  *stored;
	scr_anim_t    anim;
	char           *ref;
	char           *next;

	handle = FindVariable( unresolvedRoot, animName );
	if ( !handle ) {
		return;
	}

	stored = GetVariableValueAddress( handle );
	if ( stored->u.pointerValue == NULL ) {
		Com_Error( ERR_DROP, "\x15" "duplicate animation '%s' in 'animtrees/%s.atr'",
				   SL_ConvertToString( animName ), SL_ConvertToString( treeName ) );
	}

	anim.index = (unsigned short)nodeIndex;
	anim.tree  = (unsigned short)treeIndex;
	for ( ref = (char *)stored->u.pointerValue; ref != NULL; ref = next ) {
		next = *(char **)ref;
		*(scr_anim_t *)ref = anim;
	}
	stored->u.pointerValue = NULL;
}

int Scr_GetAnimsIndex( XAnim *anims ) {
	int     slot;
	XAnim **trees = &g_xanim_lookup[ SCR_ANIMTREE_SLOTS * g_xanim_user ];

	for ( slot = g_xanim_num[ g_xanim_user ]; slot != 0; slot-- ) {
		if ( trees[slot] == anims ) {
			break;
		}
	}
	return slot;
}

XAnim *Scr_GetAnims( int slot ) {
	return SCR_ANIMTREE_AT( slot );
}

unsigned int Scr_CreateAnimationTree( unsigned short sourceHandle,
									  unsigned short unresolvedRoot,
									  XAnim *tree,
									  unsigned int firstChildIndex,
									  const char *nodeName,
									  unsigned int nodeIndex,
									  unsigned short treeName,
									  int treeIndex ) {
	unsigned short   child;
	unsigned int     childCount = 0;
	unsigned short   properties;
	unsigned short   propertyHandle;

	for ( child = FindNextSibling( sourceHandle ); child != 0; child = FindNextSibling( child ) ) {
		if ( GetVariableName( child ) < VAR_NAME_OBJECT_BASE ) {
			childCount++;
		}
	}

	propertyHandle = FindArrayVariable( sourceHandle, 0 );
	if ( propertyHandle ) {
		properties = (unsigned short)GetVariableValueAddress( propertyHandle )->u.intValue;
	} else {
		properties = 0;
	}

	scr_checksum = properties + 31u * ( childCount + 31u *
						  ( firstChildIndex + 31u * ( nodeIndex + 31u * scr_checksum ) ) );

	/* nodeIndex then becomes the running child index and firstChildIndex the next
	   free node */
	XAnimBlend( tree, (unsigned short)nodeIndex, 0, (unsigned short)firstChildIndex,
						(unsigned short)childCount, properties );

	nodeIndex = firstChildIndex;
	firstChildIndex += childCount;

	for ( child = FindNextSibling( sourceHandle ); child != 0; child = FindNextSibling( child ) ) {
		unsigned int    name = GetVariableName( child );
		unsigned short  animName;

		if ( name >= VAR_NAME_OBJECT_BASE ) {
			continue;
		}
		animName = (unsigned short)name;

		ConnectScriptToAnim( unresolvedRoot, (int)nodeIndex, treeName, animName,
							 treeIndex );

		if ( GetVarType( child ) == VAR_OBJECT ) {
			firstChildIndex = Scr_CreateAnimationTree(
									FindObject( child ), unresolvedRoot, tree,
									firstChildIndex, SL_ConvertToString( animName ),
									nodeIndex, treeName, treeIndex );
		} else {
			scr_checksum = nodeIndex + 31u * scr_checksum;
			XAnimCreate( SL_ConvertToString( animName ), tree,
							  (unsigned short)nodeIndex );
		}
		nodeIndex++;
	}

	return firstChildIndex;
}

void Scr_CheckAnimsDefined( unsigned short unresolvedRoot, unsigned short treeName ) {
	unsigned short child;

	for ( child = FindNextSibling( unresolvedRoot ); child != 0;
		  child = FindNextSibling( child ) ) {
		unsigned short  animName;
		const char     *codePos;
		char           *message;

		animName = (unsigned short)GetVariableName( child );
		if ( GetVariableValueAddress( child )->u.pointerValue == NULL ) {
			continue;
		}

		message  = va( "animation '%s' not defined in anim tree '%s'",
					   SL_ConvertToString( animName ),
					   SL_ConvertToString( treeName ) );

		codePos = GetVariableValueAddress( child )->u.codePosValue;
		if ( Scr_IsInOpcodeMemory( codePos ) || Scr_IsInOpcodeBuffer( codePos ) ) {
			CompileError2( codePos, "%s", message );
		} else {
			Com_Error( ERR_DROP, "\x15%s", message );
		}
	}
}

void Scr_PrecacheAnimationTree( unsigned short animsId ) {
	unsigned short  id;
	unsigned int    name;

	for ( id = FindNextSibling( animsId ); id != 0; id = FindNextSibling( id ) ) {
		name = scrVarNodes[id].status >> VAR_STATUS_NAME_SHIFT;
		if ( name >= VAR_NAME_OBJECT_BASE ) {
			continue;
		}

		if ( ( scrVarNodes[id].status & VAR_STATUS_TYPE_MASK ) == VAR_OBJECT ) {
			Scr_PrecacheAnimationTree( scrVarNodes[id].u.halfword.lo );
		} else {
			XAnimLoadFile( SL_ConvertToString( (unsigned short)name ),
						   Hunk_AllocXAnimPrecache );
		}
	}
}

unsigned short Scr_UsingTreeInternal( const char *name, int *slot ) {
	unsigned short  canonical;
	unsigned short  entryNode;
	unsigned short  object;
	unsigned short *names;
	int             count;
	int             i;

	canonical = Scr_CreateCanonicalFilename( name );

	entryNode = FindVariable( g_animtrees, canonical );
	if ( !entryNode ) {
		entryNode = GetVariable( g_animtrees, canonical );
		object    = GetObject( entryNode );

		count = g_xanim_num[ g_xanim_user ] + 1;
		g_xanim_num[ g_xanim_user ] = count;
		SCR_ANIMTREE_NAME_AT( count ) = entryNode;
		*slot = count;
	} else {
		object = FindObject( entryNode );
		*slot  = 0;
		names  = &g_using_xanim_lookup[ SCR_ANIMTREE_SLOTS * g_xanim_user ];
		for ( i = 1; i <= g_xanim_num[ g_xanim_user ]; i++ ) {
			if ( names[i] == entryNode ) {
				*slot = i;
				break;
			}
		}
	}

	object = GetArray( GetVariable( object, 0 ) );
	SL_RemoveRefToString( canonical );
	return object;
}

void Scr_UsingTree( const char *name, unsigned int sourcePos ) {
	if ( !Scr_IsIdentifier( name ) ) {
		CompileError( sourcePos, "bad anim tree name" );
		return;
	}

	g_animTreeNames = Scr_UsingTreeInternal( name, &g_animTreeIndex );
}

bool Scr_LoadAnimTreeInternal( const char *animTreeName,
										unsigned short parentHandle,
										unsigned short treeHandle ) {
	char            filename[64];
	const char     *savedSourcePos;
	const char     *savedFilename;
	char           *source;

	sprintf( filename, "animtrees/%s.atr", animTreeName );

	savedSourcePos = (const char *)g_sourceBuf;

	source = (char *)Scr_AddSourceBuffer( filename, 0, 0 );
	if ( !source ) {
		return qfalse;
	}

	savedFilename = (const char *)g_scriptfilename;
	g_scriptfilename = (int)filename;

	Scr_AnimTreeParse( source, parentHandle, treeHandle );

	g_scriptfilename = (int)savedFilename;
	g_sourceBuf      = (int)savedSourcePos;
	Hunk_ClearTempMemoryHigh();
	return GetArraySize( parentHandle ) != 0 ? qtrue : qfalse;
}

void Scr_LoadAnimTreeAtIndex( int treeIndex, void *( *allocFn )( int ) ) {
	unsigned short   treeRecord;
	unsigned short   treeName;
	unsigned short   treeData;
	unsigned short   sourceHandle;
	unsigned short   unresolvedRoot;
	unsigned short   rootName;
	int              nodeCount;
	fileData_t      *asset;
	const char      *name;
	XAnim      *tree;
	VariableValue    value;

	treeRecord = SCR_ANIMTREE_NAME_AT( treeIndex );
	treeName   = (unsigned short)GetVariableName( treeRecord );
	treeData   = FindObject( treeRecord );

	if ( FindVariable( treeData, SCR_ANIMTREE_CHILD_TREE ) ) {
		return;
	}

	sourceHandle = FindVariable( treeData, SCR_ANIMTREE_CHILD_ANIMS );
	if ( !sourceHandle ) {
		SCR_ANIMTREE_AT( treeIndex ) = 0;
		return;
	}

	unresolvedRoot = FindObject( sourceHandle );

	g_animtree_node = Scr_AllocArray();

	if ( !Scr_LoadAnimTreeInternal( SL_ConvertToString( treeName ),
									g_animtree_node, unresolvedRoot ) ) {
		RemoveVariable( g_animtrees, treeName );
		RemoveRefToObject( g_animtree_node );
		g_animtree_node = 0;
		SCR_ANIMTREE_AT( treeIndex ) = 0;
		return;
	}

	nodeCount = Scr_GetAnimTreeSize( g_animtree_node );

	asset = FS_GetDataForFile( "animtrees", SL_ConvertToString( treeName ), ".atr" );
	name  = asset ? asset->name : "(savegame)";

	tree = (XAnim *)allocFn( 8 * nodeCount + 8 );
	tree->debugName      = name;
	tree->size = nodeCount;

	rootName = SL_GetString_( "root", 0, SCR_ANIMTREE_NAME_TYPE );
	ConnectScriptToAnim( unresolvedRoot, SCR_ANIMTREE_CHILD_ANIMS, treeName, rootName,
						 treeIndex );
	SL_RemoveRefToString( rootName );

	Scr_CreateAnimationTree( g_animtree_node, unresolvedRoot, tree,
							 SCR_ANIMTREE_CHILD_TREE, "root", SCR_ANIMTREE_CHILD_ANIMS,
							 treeName, treeIndex );
	Scr_CheckAnimsDefined( unresolvedRoot, treeName );
	Scr_PrecacheAnimationTree( g_animtree_node );

	RemoveVariable( treeData, SCR_ANIMTREE_CHILD_ANIMS );
	RemoveRefToObject( g_animtree_node );
	g_animtree_node = 0;

	value.type           = VAR_CODEPOS;
	value.u.pointerValue = tree;
	SetVariableValue( GetVariable( treeData, SCR_ANIMTREE_CHILD_TREE ), &value );

	XAnimSetupSyncNodes( tree );

	SCR_ANIMTREE_AT( treeIndex ) = tree;
}

scr_animtree_t Scr_FindAnimTree( const char *name ) {
	unsigned short  canonical;
	unsigned short  entryNode;
	unsigned short  treeNode;
	scr_animtree_t  tree;

	canonical = Scr_CreateCanonicalFilename( name );
	entryNode = scrVarIndirections[
		FindVariableIndexInternal( (unsigned short)g_animtrees, canonical ) ].id;
	SL_RemoveRefToString( canonical );

	tree.anims = NULL;
	if ( !entryNode ) {
		return tree;
	}
	treeNode = scrVarIndirections[
		FindVariableIndexInternal( scrVarNodes[entryNode].u.halfword.lo, 1 ) ].id;
	if ( !treeNode ) {
		return tree;
	}
	tree.anims = (XAnim *)scrVarNodes[treeNode].u.pointerValue;
	return tree;
}

void Scr_FindAnim( const char *treeName, const char *animName, scr_anim_t *animRef ) {
	unsigned short  animHandle;
	int             treeIndex;

	animHandle = SL_GetLowercaseString_( animName, 0, SCR_ANIMTREE_NAME_TYPE );
	Scr_EmitAnimationInternal( (char *)animRef, animHandle,
							   Scr_UsingTreeInternal( treeName, &treeIndex ), 0 );
	SL_RemoveRefToString( animHandle );
}
