// pathnode.cpp -- the path node network: spawning and linking the nodes, the
// node claims, the friendly chains and the node debug display

#include <float.h>
#include <malloc.h>

#include "g_local.h"

// gentity_t fields of the entities that block paths
#define ent_pathLinkInfo( ent )     ( ( ent )->pathLinkInfo )
#define ent_pathDisconnectTime( ent )   ( ( ent )->iDisconnectTime )

#define COVER_NODE_TYPES    ( ( 1 << NODE_COVER_STAND ) | ( 1 << NODE_COVER_CROUCH ) | ( 1 << NODE_COVER_PRONE ) \
							| ( 1 << NODE_COVER_RIGHT ) | ( 1 << NODE_COVER_LEFT ) | ( 1 << NODE_COVER_WIDE_RIGHT ) \
							| ( 1 << NODE_COVER_WIDE_LEFT ) | ( 1 << NODE_CONCEALMENT_STAND ) \
							| ( 1 << NODE_CONCEALMENT_CROUCH ) | ( 1 << NODE_CONCEALMENT_PRONE ) | ( 1 << NODE_STACK ) )

// the time a node stays invalid, unsafe or held after it was given up
#define NODE_INVALID_TIME           5000

// the node colors of the debug display
static const vec4_t nodeColors[NODE_NUMTYPES] = {
	{ 1.0f, 0.0f, 0.0f, 1.0f },     // NODE_BADNODE
	{ 1.0f, 0.0f, 1.0f, 1.0f },     // NODE_PATHNODE
	{ 0.0f, 0.54f, 0.66f, 1.0f },   // NODE_COVER_STAND
	{ 0.0f, 0.93f, 0.72f, 1.0f },   // NODE_COVER_CROUCH
	{ 0.0f, 0.6f, 0.46f, 1.0f },    // NODE_COVER_PRONE
	{ 0.85f, 0.85f, 0.1f, 1.0f },   // NODE_COVER_RIGHT
	{ 1.0f, 0.7f, 0.0f, 1.0f },     // NODE_COVER_LEFT
	{ 0.75f, 0.75f, 0.0f, 1.0f },   // NODE_COVER_WIDE_RIGHT
	{ 0.75f, 0.53f, 0.38f, 1.0f },  // NODE_COVER_WIDE_LEFT
	{ 0.0f, 0.0f, 1.0f, 1.0f },     // NODE_CONCEALMENT_STAND
	{ 0.0f, 0.0f, 0.75f, 1.0f },    // NODE_CONCEALMENT_CROUCH
	{ 0.0f, 0.0f, 0.5f, 1.0f },     // NODE_CONCEALMENT_PRONE
	{ 0.87f, 0.0f, 0.41f, 1.0f },   // NODE_STACK
	{ 0.52f, 0.52f, 0.6f, 1.0f },   // NODE_REACQUIRE
	{ 0.5f, 0.5f, 0.0f, 1.0f },     // NODE_BALCONY
	{ 0.72f, 0.72f, 0.83f, 1.0f },  // NODE_SCRIPTED
	{ 0.5f, 0.6f, 0.5f, 1.0f },     // NODE_NEGOTIATION_BEGIN
	{ 0.6f, 0.5f, 0.5f, 1.0f },     // NODE_NEGOTIATION_END
};

// the path ai_debugFindPath finds
static int debugPathFlags;          // 1: the start is set, 2: the goal is set
static vec3_t debugPathStart;
static vec3_t debugPathGoal;


pathData_t g_path;

static path_t *g_debugPath;         // the path ai_debugFindPath finds
static byte *g_pathSaveBuffer;      // Path_SavePaths' lump while it is written

const char *nodeStringTable[NODE_NUMTYPES] = {
	"BAD NODE",
	"Path",
	"Cover Stand",
	"Cover Crouch",
	"Cover Prone",
	"Cover Right",
	"Cover Left",
	"Cover Wide Right",
	"Cover Wide Left",
	"Conceal Stand",
	"Conceal Crouch",
	"Conceal Prone",
	"Stack",
	"Reacquire",
	"Balcony",
	"Scripted",
	"Begin",
	"End",
};

static void Path_GetType( pathnode_t *node, int fieldnum );

#define NOFS( x )           ( (int)&( ( (pathnode_t *)0 )->x ) )

pathnode_field_t pathnodeFields[] = {
	{ "targetname",         NOFS( targetname ),         F_STRING,       NULL },
	{ "target",             NOFS( target ),             F_STRING,       NULL },
	{ "animscript",         NOFS( animscript ),         F_STRING,       NULL },
	{ "script_noteworthy",  NOFS( script_noteworthy ),  F_STRING,       NULL },
	{ "origin",             NOFS( vOrigin ),            F_VECTOR,       NULL },
	{ "angles",             NOFS( fAngle ),             F_VECTORHACK,   NULL },
	{ "radius",             NOFS( fRadius ),            F_FLOAT,        NULL },
	{ "spawnflags",         NOFS( spawnflags ),         F_SHORT,        NULL },
	{ "type",               NOFS( type ),               F_INT,          Path_GetType },
	{ NULL }
};

// the spawnflags a node type always clears
static const int nodeTypeClearedFlags[NODE_NUMTYPES] = {
	0,                      // NODE_BADNODE
	0,                      // NODE_PATHNODE
	PNF_DONTSTAND,          // NODE_COVER_STAND
	PNF_DONTCROUCH,         // NODE_COVER_CROUCH
	PNF_DONTPRONE,          // NODE_COVER_PRONE
	0,                      // NODE_COVER_RIGHT
	0,                      // NODE_COVER_LEFT
	0,                      // NODE_COVER_WIDE_RIGHT
	0,                      // NODE_COVER_WIDE_LEFT
	PNF_DONTSTAND,          // NODE_CONCEALMENT_STAND
	PNF_DONTCROUCH,         // NODE_CONCEALMENT_CROUCH
	PNF_DONTPRONE,          // NODE_CONCEALMENT_PRONE
	0,                      // NODE_STACK
	0,                      // NODE_REACQUIRE
	PNF_DONTSTAND,          // NODE_BALCONY
	0,                      // NODE_SCRIPTED
	PNF_DONTLINK,           // NODE_NEGOTIATION_BEGIN
	PNF_DONTLINK,           // NODE_NEGOTIATION_END
};

/*
=================
Path_ReadOnly
=================
*/
void Path_ReadOnly( int fieldnum ) {
	Scr_Error( va( "pathnode property '%s' is read-only\n", pathnodeFields[fieldnum].name ) );
}

/*
=================
Path_SetNonNegativeFloat
=================
*/
void Path_SetNonNegativeFloat( pathnode_t *node, int fieldnum ) {
	float fValue;

	fValue = Scr_GetFloat( 0 );
	if ( fValue < 0 ) {
		fValue = 0;
		if ( node->targetname ) {
			Scr_Error( va( "pathnode property '%s' must be non-negative\n", pathnodeFields[fieldnum].name ) );
		} else {
			Scr_Error( va( "pathnode property '%s' must be non-negative for pathnode '%s'\n",
						   pathnodeFields[fieldnum].name, SL_ConvertToString( node->targetname ) ) );
		}
	}
	*(float *)( (byte *)node + pathnodeFields[fieldnum].ofs ) = fValue;
}

/*
=================
Path_GetType
=================
*/
static void Path_GetType( pathnode_t *node, int fieldnum ) {
	Scr_AddString( nodeStringTable[node->type] );
}

/*
=================
Scr_SetPathnodeField
=================
*/
void Scr_SetPathnodeField( unsigned int index, unsigned int fieldnum ) {
	Path_ReadOnly( fieldnum );
}

/*
=================
Scr_GetPathnodeField
=================
*/
void Scr_GetPathnodeField( unsigned int index, unsigned int fieldnum ) {
	pathnode_t *node;
	const pathnode_field_t *f;

	node = &g_path.nodes[g_path.nodeIndexForNodenum[index]];
	f = &pathnodeFields[fieldnum];
	if ( f->getter ) {
		f->getter( node, fieldnum );
	} else {
		Scr_GetGenericField( node, f->type, f->ofs );
	}
}

/*
=================
G_SetPathnodeScriptVariable
=================
*/
static void G_SetPathnodeScriptVariable( const char *key, const char *value, pathnode_t *node ) {
	unsigned short fieldnum;
	int type;
	float f;

	fieldnum = Scr_FindField( key, &type );
	if ( !fieldnum ) {
		return;
	}

	switch ( type ) {
	case VAR_STRING:
		Scr_AddString( value );
		break;
	case VAR_FLOAT:
		f = atof( value );
		Scr_AddFloat( f );
		break;
	case VAR_INTEGER:
		Scr_AddInt( atoi( value ) );
		break;
	default:
		return;
	}

	GScr_SetDynamicPathnodeField( node, fieldnum );
}

/*
=================
GScr_SetDynamicPathnodeField
=================
*/
void GScr_SetDynamicPathnodeField( pathnode_t *node, unsigned short fieldnum ) {
	Scr_SetDynamicEntityField( node->nodenum, SCR_CLASS_PATHNODE, fieldnum );
}

/*
=================
G_ParsePathnodeField
=================
*/
static void G_ParsePathnodeField( const char *key, const char *value, pathnode_t *node ) {
	const pathnode_field_t *f;
	byte *b;
	float v[3];

	for ( f = pathnodeFields; f->name; f++ ) {
		if ( !Q_stricmp( f->name, key ) ) {
			b = (byte *)node;

			switch ( f->type ) {
			case F_STRING:
				Scr_SetString( (unsigned short *)( b + f->ofs ), 0 );
				*(unsigned short *)( b + f->ofs ) = G_NewString( value );
				break;
			case F_VECTOR:
				sscanf( value, "%f %f %f", &v[0], &v[1], &v[2] );
				( (float *)( b + f->ofs ) )[0] = v[0];
				( (float *)( b + f->ofs ) )[1] = v[1];
				( (float *)( b + f->ofs ) )[2] = v[2];
				break;
			case F_INT:
				*(int *)( b + f->ofs ) = atoi( value );
				break;
			case F_SHORT:
				*(short *)( b + f->ofs ) = atoi( value );
				break;
			case F_BYTE:
				*(byte *)( b + f->ofs ) = atoi( value );
				break;
			case F_FLOAT:
				*(float *)( b + f->ofs ) = atof( value );
				break;
			case F_VECTORHACK:
				sscanf( value, "%f %f %f", &v[0], &v[1], &v[2] );
				*(float *)( b + f->ofs ) = AngleNormalize360Accurate( v[1] );
				break;
			default:
				break;
			}
			return;
		}
	}

	G_SetPathnodeScriptVariable( key, value, node );
}

/*
=================
G_ParsePathnodeFields
=================
*/
static void G_ParsePathnodeFields( pathnode_t *node ) {
	int i;

	node->fAngle = -1;
	for ( i = 0; i < level.numSpawnVars; i++ ) {
		G_ParsePathnodeField( level.spawnVars[i][0], level.spawnVars[i][1], node );
	}

	if ( node->fAngle == -1 ) {
		node->fAngle = 0;
	} else {
		node->spawnflags |= PNF_ANGLEVALID;
	}
}

/*
=================
node_droptofloor
=================
*/
static void node_droptofloor( pathnode_t *node ) {
	vec3_t vOrigin;
	vec3_t vEnd;
	vec3_t mins;
	vec3_t maxs;
	trace_t trace;

	VectorCopy( node->vOrigin, vOrigin );
	VectorCopy( node->vOrigin, vEnd );
	node->vOrigin[2] += 1.0f;
	vEnd[2] -= 256.0f;

	// a box as tall as it is wide finds the floor under the node
	VectorCopy( actorMins, mins );
	VectorCopy( actorMaxs, maxs );
	maxs[2] = mins[2] + ( actorMaxs[0] - actorMins[0] );

	trap_TraceCapsule( &trace, node->vOrigin, mins, maxs, vEnd, ENTITYNUM_NONE, MASK_ACTORSOLID );
	if ( trace.startsolid || trace.allsolid ) {
		G_Printf( "^3WARNING: Pathnode (%s) at (%g %g %g) is in solid\n", nodeStringTable[node->type],
				  vOrigin[0], vOrigin[1], vOrigin[2] );
		node->type = NODE_BADNODE;
	} else if ( trace.fraction == 1.0f ) {
		G_Printf( "^3WARNING: Pathnode (%s) at (%g %g %g) is floating\n", nodeStringTable[node->type],
				  vOrigin[0], vOrigin[1], vOrigin[2] );
		node->type = NODE_BADNODE;
	} else {
		trap_TraceCapsule( &trace, trace.endpos, actorMins, actorMaxs, trace.endpos, ENTITYNUM_NONE, MASK_ACTORSOLID );
		if ( trace.startsolid || trace.allsolid ) {
			G_Printf( "^3WARNING: Pathnode (%s) at (%g %g %g) is in solid\n", nodeStringTable[node->type],
					  vOrigin[0], vOrigin[1], vOrigin[2] );
			node->type = NODE_BADNODE;
		}
	}

	VectorCopy( trace.endpos, node->vOrigin );
}

/*
=================
G_DropPathnodesToFloor
=================
*/
void G_DropPathnodesToFloor( void ) {
	int i;
	int contents[MAX_GENTITIES];

	// the entities that only block paths dynamically don't hold the nodes up
	for ( i = 0; i < level.num_entities; i++ ) {
		if ( level.gentities[i].inuse ) {
			contents[i] = level.gentities[i].r.contents;
			if ( level.gentities[i].flags & FL_DYNAMICPATH ) {
				level.gentities[i].r.contents = 0;
			}
		}
	}

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node_droptofloor( &g_path.nodes[i] );
	}

	for ( i = 0; i < level.num_entities; i++ ) {
		if ( level.gentities[i].inuse ) {
			level.gentities[i].r.contents = contents[i];
		}
	}
}

/*
=================
SP_spawn_node
=================
*/
void SP_spawn_node( int type ) {
	static int iExcessNodes;
	pathnode_t *node;
	const char *pszScript;

	if ( !g_spawnai.integer ) {
		return;
	}

	if ( (unsigned)g_path.nodeCount >= PATH_MAX_NODES ) {
		iExcessNodes++;
		Com_Printf( "PATH_MAX_NODES (%i) exceeded.  Nodecount: %d\n", PATH_MAX_NODES, g_path.nodeCount + iExcessNodes );
		return;
	}

	node = &g_path.nodes[g_path.nodeCount];
	memset( node, 0, sizeof( *node ) );
	node->nodenum = g_path.nodeCount;
	g_path.nodeIndexForNodenum[g_path.nodeCount] = g_path.nodeCount;
	G_ParsePathnodeFields( node );

	node->spawnflags &= ~nodeTypeClearedFlags[type];
	if ( type == NODE_NEGOTIATION_BEGIN ) {
		node->spawnflags |= PNF_NOTCHAIN;
		if ( !node->animscript ) {
			G_Printf( "^3WARNING: Pathnode (%s) at (%g %g %g) has no animscript specified\n", nodeStringTable[node->type],
					  node->vOrigin[0], node->vOrigin[1], node->vOrigin[2] );
			type = NODE_BADNODE;
		} else {
			pszScript = SL_ConvertToString( node->animscript );
			node->animscriptfunc = (int)trap_GetDataForFile( "animscripts/traverse", pszScript, ".gsc" );
			if ( !node->animscriptfunc ) {
				G_Printf( "^3WARNING: Pathnode (%s) at (%g %g %g) cannot find animscript '%s'\n", nodeStringTable[node->type],
						  node->vOrigin[0], node->vOrigin[1], node->vOrigin[2], pszScript );
				type = NODE_BADNODE;
			}
		}
	} else if ( type == NODE_NEGOTIATION_END ) {
		node->spawnflags |= PNF_NOTCHAIN;
	}

	if ( !( ~node->spawnflags & ( PNF_DONTSTAND | PNF_DONTCROUCH | PNF_DONTPRONE ) ) ) {
		G_Printf( "^1node at %s has no allowed stances; allowing all instead\n", vtos( node->vOrigin ) );
		node->spawnflags &= ~( PNF_DONTSTAND | PNF_DONTCROUCH | PNF_DONTPRONE );
	}

	node->type = (nodeType)type;
	g_path.nodeCount++;
}

/*
=================
GScr_AddFieldsForPathnode
=================
*/
void GScr_AddFieldsForPathnode( void ) {
	const pathnode_field_t *f;
	unsigned short classnum;

	classnum = g_scr_data.classMap[SCR_CLASS_PATHNODE].id;
	for ( f = pathnodeFields; f->name; f++ ) {
		switch ( f->type ) {
		case F_INT:
		case F_SHORT:
		case F_BYTE:
		case F_FLOAT:
		case F_STRING:
		case F_VECTOR:
		case F_ENTITY:
		case F_ACTOR:
		case F_SENTIENT:
		case F_PATHNODE:
		case F_VECTORHACK:
			Scr_AddClassField( classnum, f->name, f - pathnodeFields );
			break;
		default:
			break;
		}
	}
}

/*
=================
Scr_FreePathnodeFields
=================
*/
static void Scr_FreePathnodeFields( pathnode_t *node ) {
	const pathnode_field_t *f;

	for ( f = pathnodeFields; f->name; f++ ) {
		if ( f->type == F_STRING ) {
			Scr_SetString( (unsigned short *)( (byte *)node + f->ofs ), 0 );
		}
	}
}

/*
=================
Scr_FreePathnode
=================
*/
static void Scr_FreePathnode( pathnode_t *node ) {
	Scr_FreePathnodeFields( node );
	Scr_FreeEntityNum( node->nodenum, SCR_CLASS_PATHNODE );
}

/*
=================
Scr_AddPathnode
=================
*/
void Scr_AddPathnode( pathnode_t *node ) {
	Scr_AddEntityNum( node->nodenum, SCR_CLASS_PATHNODE );
}

/*
=================
Scr_GetNode
=================
*/
void Scr_GetNode( void ) {
	unsigned short value;
	const char *key;
	int offset;
	const pathnode_field_t *f;
	pathnode_t *node;
	pathnode_t *pFound;

	value = Scr_GetConstString( 0 );
	key = Scr_GetString( 1 );
	offset = Scr_GetOffset( g_scr_data.classMap[SCR_CLASS_PATHNODE].id, key );
	if ( offset < 0 ) {
		return;
	}

	f = &pathnodeFields[offset];
	if ( f->type != F_STRING ) {
		Scr_ParamError( 1, "key is not internally a string" );
	}

	pFound = NULL;
	for ( node = g_path.nodes; node < &g_path.nodes[g_path.nodeCount]; node++ ) {
		if ( *(unsigned short *)( (byte *)node + f->ofs ) && *(unsigned short *)( (byte *)node + f->ofs ) == value ) {
			if ( pFound ) {
				Scr_Error( "getnode used with more than one node" );
			}
			pFound = node;
		}
	}

	if ( pFound ) {
		Scr_AddPathnode( pFound );
	}
}

/*
=================
Scr_GetNodeArray
=================
*/
void Scr_GetNodeArray( void ) {
	unsigned short value;
	const char *key;
	int offset;
	const pathnode_field_t *f;
	pathnode_t *node;

	value = Scr_GetConstString( 0 );
	key = Scr_GetString( 1 );
	offset = Scr_GetOffset( g_scr_data.classMap[SCR_CLASS_PATHNODE].id, key );
	if ( offset < 0 ) {
		return;
	}

	f = &pathnodeFields[offset];
	if ( f->type != F_STRING ) {
		Scr_ParamError( 1, "key is not internally a string" );
	}

	Scr_MakeArray();
	for ( node = g_path.nodes; node < &g_path.nodes[g_path.nodeCount]; node++ ) {
		if ( *(unsigned short *)( (byte *)node + f->ofs ) && *(unsigned short *)( (byte *)node + f->ofs ) == value ) {
			Scr_AddPathnode( node );
			Scr_AddArray();
		}
	}
}

/*
=================
Scr_GetAllNodes
=================
*/
void Scr_GetAllNodes( void ) {
	int i;

	Scr_MakeArray();
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		Scr_AddPathnode( &g_path.nodes[i] );
		Scr_AddArray();
	}
}

/*
=================
Scr_GetPathnode
=================
*/
pathnode_t *Scr_GetPathnode( unsigned int index ) {
	unsigned int entnum;
	int classnum;

	entnum = Scr_GetEntityNum( index, &classnum );
	if ( classnum == SCR_CLASS_PATHNODE && entnum < (unsigned)g_path.nodeCount ) {
		return &g_path.nodes[g_path.nodeIndexForNodenum[entnum]];
	}

	Scr_ParamError( index, "not a pathnode" );
	return NULL;
}

/*
=================
G_FreePathnodesScriptInfo
=================
*/
void G_FreePathnodesScriptInfo( void ) {
	pathnode_t *node;

	Path_ShutdownBadPlaces();
	Path_InitBadPlaces();

	for ( node = g_path.nodes; node < &g_path.nodes[g_path.nodeCount]; node++ ) {
		Scr_FreeEntityNum( node->nodenum, SCR_CLASS_PATHNODE );
	}
}

/*
=================
Path_CompareNodesIncreasing

The nodes with links first, nearest first
=================
*/
static int Path_CompareNodesIncreasing( const void *ps1, const void *ps2 ) {
	const pathsort_t *s1;
	const pathsort_t *s2;

	s1 = (const pathsort_t *)ps1;
	s2 = (const pathsort_t *)ps2;
	if ( !s1->node->wLinkCount ) {
		if ( s2->node->wLinkCount ) {
			return 1;
		}
	} else if ( !s2->node->wLinkCount ) {
		return -1;
	}

	if ( s1->metric < s2->metric ) {
		return -1;
	}
	return 1;
}

/*
=================
Path_CompareNodesDecreasing
=================
*/
int Path_CompareNodesDecreasing( const void *ps1, const void *ps2 ) {
	if ( ( (const pathsort_t *)ps1 )->metric > ( (const pathsort_t *)ps2 )->metric ) {
		return -1;
	}
	return 1;
}

/*
=================
Path_ConvertNodeToIndex
=================
*/
int Path_ConvertNodeToIndex( const pathnode_t *node ) {
	return node - g_path.nodes;
}

/*
=================
Path_ConvertIndexToNode
=================
*/
pathnode_t *Path_ConvertIndexToNode( int index ) {
	return &g_path.nodes[index];
}

/*
=================
Path_NodeCount
=================
*/
int Path_NodeCount( void ) {
	return g_path.nodeCount;
}

/*
=================
Path_Init
=================
*/
void Path_Init( void ) {
	g_path.nodeCount = 0;
	g_debugPath = NULL;
	g_pathSaveBuffer = NULL;
	Path_InitBadPlaces();
}

/*
=================
Path_Shutdown
=================
*/
void Path_Shutdown( void ) {
	pathnode_t *node;

	Path_ShutdownBadPlaces();
	Path_InitBadPlaces();

	for ( node = g_path.nodes; node < &g_path.nodes[g_path.nodeCount]; node++ ) {
		Scr_FreePathnode( node );
	}
	g_path.nodeCount = 0;

	if ( g_debugPath ) {
		trap_Z_FreeInternal( g_debugPath );
		g_debugPath = NULL;
	}
	if ( g_pathSaveBuffer ) {
		trap_Z_FreeInternal( g_pathSaveBuffer );
		g_pathSaveBuffer = NULL;
	}
}

/*
=================
Path_IsNegotiationLink
=================
*/
qboolean Path_IsNegotiationLink( pathnode_t *pNodeFrom, pathnode_t *pNodeTo ) {
	return pNodeFrom->type == NODE_NEGOTIATION_BEGIN && pNodeTo->type == NODE_NEGOTIATION_END
		   && pNodeFrom->target == pNodeTo->targetname;
}

/*
=================
Path_CanLinkNodes

Walks an actor from one node to the other
=================
*/
static qboolean Path_CanLinkNodes( pathnode_t *pNodeFrom, pathnode_t *pNodeTo, float *pfDist, int *pbNegotiation ) {
	vec3_t vDelta;
	float vDir[2];
	float fDistSqrd;
	int i;
	actor_physics_t phys;

	if ( Path_IsNegotiationLink( pNodeFrom, pNodeTo ) ) {
		*pbNegotiation = 1;
		*pfDist = 0;
		return qtrue;
	}

	VectorSubtract( pNodeTo->vOrigin, pNodeFrom->vOrigin, vDelta );
	if ( vDelta[2] < -128 || vDelta[2] > 128 ) {
		return qfalse;
	}
	if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] > 256 * 256 ) {
		return qfalse;
	}

	vDir[0] = pNodeTo->vOrigin[0] - pNodeFrom->vOrigin[0];
	vDir[1] = pNodeTo->vOrigin[1] - pNodeFrom->vOrigin[1];
	*pfDist = VectorNormalize2D( vDir );
	*pbNegotiation = 0;

	VectorCopy( pNodeFrom->vOrigin, phys.vOrigin );
	VectorClear( phys.vVelocity );
	phys.groundEntNum = ENTITYNUM_WORLD;
	phys.vWishDelta[0] = vDir[0] * 4;
	phys.vWishDelta[1] = vDir[1] * 4;
	phys.vWishDelta[2] = 0;
	phys.bIsAlive = 1;
	phys.iEntNum = ENTITYNUM_NONE;
	phys.ePhysicsType = 1;
	phys.fGravity = g_gravity.value;
	phys.iMsec = 50;
	VectorCopy( actorMins, phys.vMins );
	VectorCopy( actorMaxs, phys.vMaxs );
	phys.vMins[0] -= 0.5f;
	phys.vMins[1] -= 0.5f;
	phys.vMaxs[0] += 0.5f;
	phys.vMaxs[1] += 0.5f;
	phys.iTraceMask = MASK_ACTORSOLID | CONTENTS_BODY;

	for ( i = 0; i < 96; i++ ) {
		fDistSqrd = VectorDistanceSquared2D( phys.vOrigin, pNodeTo->vOrigin );
		if ( fDistSqrd > 16 ) {
			if ( !Actor_Physics( &phys ) || phys.iHitEntnum != ENTITYNUM_NONE ) {
				return qfalse;
			}
		} else {
			// the last step ends on the node
			fDistSqrd = sqrt( fDistSqrd );
			phys.vWishDelta[0] = fDistSqrd * vDir[0];
			phys.vWishDelta[1] = fDistSqrd * vDir[1];
			if ( !Actor_Physics( &phys ) || phys.iHitEntnum != ENTITYNUM_NONE ) {
				return qfalse;
			}
			return PM_FloatAbs( phys.vOrigin[2] - pNodeTo->vOrigin[2] ) <= 18;
		}
	}

	return qfalse;
}

/*
=================
Path_AttemptLink
=================
*/
static void Path_AttemptLink( pathnode_t *pNodeFrom, pathnode_t *pNodeTo, pathlink_t *pLinks, int iMaxLinks ) {
	float fDist;
	int bNegotiation;
	pathlink_t *link;

	if ( !Path_CanLinkNodes( pNodeFrom, pNodeTo, &fDist, &bNegotiation ) ) {
		return;
	}

	if ( pNodeFrom->totalLinkCount >= iMaxLinks ) {
		Com_Error( ERR_DROP, "\x15PATH_MAX_TOTAL_LINKS (%i) exceeded", PATH_MAX_TOTAL_LINKS );
	}

	link = &pLinks[pNodeFrom->totalLinkCount++];
	link->nodeNum = pNodeTo - g_path.nodes;
	link->fDist = fDist;
	link->disconnectCount = 0;
	link->negotiationLink = bNegotiation;
}

/*
=================
NodeVisCacheEntry
=================
*/
int NodeVisCacheEntry( int i, int j ) {
	return i * g_path.nodeCount + j;
}

/*
=================
ExpandedNodeVisCacheEntry
=================
*/
int ExpandedNodeVisCacheEntry( int i, int j ) {
	return ( i - 1 ) * g_path.nodeCount + j;
}

/*
=================
Path_GetExpandedNodeNums_r

The nodes within fDist along the links
=================
*/
static int Path_GetExpandedNodeNums_r( int nodeNum, float fDist, int *nodeNums, int count ) {
	pathnode_t *node;
	int i, j;
	int linkNodeNum;

	node = &g_path.nodes[nodeNum];
	for ( i = 0; i < node->totalLinkCount; i++ ) {
		if ( node->Links[i].fDist > fDist ) {
			continue;
		}
		linkNodeNum = node->Links[i].nodeNum;
		for ( j = 0; j < count; j++ ) {
			if ( nodeNums[j] == linkNodeNum ) {
				goto alreadyListed;
			}
		}
		nodeNums[count] = linkNodeNum;
		count = Path_GetExpandedNodeNums_r( linkNodeNum, fDist - node->Links[i].fDist, nodeNums, count + 1 );
alreadyListed:
		;
	}

	return count;
}

/*
=================
Path_CheckExpandedNodeVis
=================
*/
static qboolean Path_CheckExpandedNodeVis( int ( *nodeNums )[PATH_MAX_NODES], int *counts, byte *nodeVis ) {
	int i, j;
	int entry;

	for ( i = 0; i < counts[0]; i++ ) {
		for ( j = 0; j < counts[1]; j++ ) {
			if ( nodeNums[0][i] == nodeNums[1][j] ) {
				return qtrue;
			}
			if ( nodeNums[0][i] < nodeNums[1][j] ) {
				entry = NodeVisCacheEntry( nodeNums[0][i], nodeNums[1][j] );
			} else {
				entry = NodeVisCacheEntry( nodeNums[1][j], nodeNums[0][i] );
			}
			if ( nodeVis[entry >> 3] & ( 1 << ( entry & 7 ) ) ) {
				return qtrue;
			}
		}
	}

	return qfalse;
}

// how far beside a cover node an actor steps out to shoot
static const float nodeAttackDist = 44;

// the yaw a cover node is attacked from, relative to the node's angle
static const float nodeAttackYaw[NODE_NUMTYPES] = {
	0,          // NODE_BADNODE
	0,          // NODE_PATHNODE
	0,          // NODE_COVER_STAND
	0,          // NODE_COVER_CROUCH
	0,          // NODE_COVER_PRONE
	-90,        // NODE_COVER_RIGHT
	90,         // NODE_COVER_LEFT
	-90,        // NODE_COVER_WIDE_RIGHT
	90,         // NODE_COVER_WIDE_LEFT
	0,          // NODE_CONCEALMENT_STAND
	0,          // NODE_CONCEALMENT_CROUCH
	0,          // NODE_CONCEALMENT_PRONE
	0,          // NODE_STACK
	0,          // NODE_REACQUIRE
	0,          // NODE_BALCONY
	0,          // NODE_SCRIPTED
	0,          // NODE_NEGOTIATION_BEGIN
	0,          // NODE_NEGOTIATION_END
};

/*
=================
GetNodeAttackPoint

Where an actor at the node shoots from
=================
*/
static void GetNodeAttackPoint( const pathnode_t *node, float *vAttackPoint ) {
	float fCos, fSin;

	if ( ( ( 1 << node->type ) & COVER_NODE_TYPES ) && ( node->spawnflags & PNF_ANGLEVALID )
		 && nodeAttackYaw[node->type] != 0 ) {
		SinCos( ( node->fAngle + nodeAttackYaw[node->type] ) * ( M_PI / 180 ), &fSin, &fCos );
		vAttackPoint[0] = nodeAttackDist * fCos + node->vOrigin[0];
		vAttackPoint[1] = nodeAttackDist * fSin + node->vOrigin[1];
		vAttackPoint[2] = actorEyeHeight + node->vOrigin[2];
	} else {
		vAttackPoint[0] = node->vOrigin[0];
		vAttackPoint[1] = node->vOrigin[1];
		vAttackPoint[2] = actorEyeHeight + node->vOrigin[2];
	}
}

/*
=================
Path_BuildNodeVis

Which nodes see each other, and which are near nodes that do
=================
*/
static int Path_BuildNodeVis( byte *nodeVis ) {
	int visBytes;
	int i, j;
	int entry;
	vec3_t vPos0;
	vec3_t vPos1;
	int nodeNums[2][PATH_MAX_NODES];
	int counts[2];
	int nodesDone;
	int totalSteps;
	int pct;
	int lastPct;

	G_Printf( "Building node vis...\n" );

	visBytes = ( g_path.nodeCount * ( g_path.nodeCount - 1 ) + 7 ) / 8;
	memset( nodeVis, 0, visBytes );

	// both passes count towards the progress
	totalSteps = 2 * g_path.nodeCount;
	nodesDone = 0;
	lastPct = 0;
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		GetNodeAttackPoint( &g_path.nodes[i], vPos0 );
		for ( j = i + 1; j < g_path.nodeCount; j++ ) {
			GetNodeAttackPoint( &g_path.nodes[j], vPos1 );
			if ( !trap_CM_BoxSightTrace( vPos0, vPos1, vec3_origin, vec3_origin, 0, MASK_AI_VISIBLE ) ) {
				entry = NodeVisCacheEntry( i, j );
				nodeVis[entry >> 3] |= 1 << ( entry & 7 );
				entry = ExpandedNodeVisCacheEntry( j, i );
				nodeVis[entry >> 3] |= 1 << ( entry & 7 );
			}
		}
		nodesDone++;
		pct = 5 * ( 20 * nodesDone / totalSteps );
		if ( pct != lastPct ) {
			lastPct = pct;
			G_Printf( "%d%%\n", pct );
		}
	}

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		nodeNums[0][0] = i;
		counts[0] = Path_GetExpandedNodeNums_r( i, 256, nodeNums[0], 1 );
		for ( j = i + 1; j < g_path.nodeCount; j++ ) {
			entry = ExpandedNodeVisCacheEntry( j, i );
			if ( nodeVis[entry >> 3] & ( 1 << ( entry & 7 ) ) ) {
				continue;
			}
			nodeNums[1][0] = j;
			counts[1] = Path_GetExpandedNodeNums_r( j, 256, nodeNums[1], 1 );
			if ( Path_CheckExpandedNodeVis( nodeNums, counts, nodeVis ) ) {
				nodeVis[entry >> 3] |= 1 << ( entry & 7 );
			}
		}
		nodesDone++;
		pct = 5 * ( 20 * nodesDone / totalSteps );
		if ( pct != lastPct ) {
			lastPct = pct;
			G_Printf( "%d%%\n", pct );
		}
	}

	G_Printf( "Building node vis done.\n" );

	return visBytes;
}

/*
=================
Path_BuildNodeBsp_r
=================
*/
static pathnode_tree_t *Path_BuildNodeBsp_r( pathnode_t **nodes, int count ) {
	pathnode_tree_t *tree;
	float mins[2];
	float maxs[2];
	int i;
	int axis;
	int left;
	int right;
	pathnode_t *temp;

	tree = (pathnode_tree_t *)trap_Hunk_AllocAlignInternal( sizeof( *tree ), 16 );
	if ( count < 4 ) {
		tree->axis = -1;
		tree->u.s.nodes = nodes;
		tree->u.s.nodeCount = count;
		return tree;
	}

	mins[0] = maxs[0] = nodes[0]->vOrigin[0];
	mins[1] = maxs[1] = nodes[0]->vOrigin[1];
	for ( i = 1; i < count; i++ ) {
		if ( mins[0] > nodes[i]->vOrigin[0] ) {
			mins[0] = nodes[i]->vOrigin[0];
		} else if ( maxs[0] < nodes[i]->vOrigin[0] ) {
			maxs[0] = nodes[i]->vOrigin[0];
		}
		if ( mins[1] > nodes[i]->vOrigin[1] ) {
			mins[1] = nodes[i]->vOrigin[1];
		} else if ( maxs[1] < nodes[i]->vOrigin[1] ) {
			maxs[1] = nodes[i]->vOrigin[1];
		}
	}

	axis = maxs[1] - mins[1] > maxs[0] - mins[0];
	tree->axis = axis;
	if ( maxs[axis] - mins[axis] <= 192 ) {
		tree->axis = -1;
		tree->u.s.nodes = nodes;
		tree->u.s.nodeCount = count;
		return tree;
	}

	tree->dist = ( maxs[axis] + mins[axis] ) * 0.5f;

	left = 0;
	right = count - 1;
	while ( 1 ) {
		while ( nodes[left]->vOrigin[tree->axis] < tree->dist ) {
			left++;
		}
		while ( nodes[right]->vOrigin[tree->axis] > tree->dist ) {
			right--;
		}
		if ( left >= right ) {
			break;
		}
		temp = nodes[left];
		nodes[left] = nodes[right];
		nodes[right] = temp;
		left++;
		right--;
	}

	// keep the nodes on the plane from making the halves uneven
	while ( 2 * left < count && nodes[left]->vOrigin[tree->axis] == tree->dist ) {
		left++;
	}
	while ( 2 * left > count && nodes[left - 1]->vOrigin[tree->axis] == tree->dist ) {
		left--;
	}

	tree->u.child[0] = Path_BuildNodeBsp_r( nodes, left );
	tree->u.child[1] = Path_BuildNodeBsp_r( &nodes[left], count - left );
	return tree;
}

// the search Path_NodesInCylinder_r runs
static struct {
	vec3_t origin;
	float maxDist;
	float maxDistSqrd;
	float maxHeightSqrd;
	int typeFlags;
	pathsort_t *nodes;
	int maxNodes;
	int nodeCount;
} nodesInCylinder;

/*
=================
Path_NodesInCylinder_r
=================
*/
static void Path_NodesInCylinder_r( pathnode_tree_t *tree ) {
	float dist;
	int i;
	pathnode_t **nodes;
	pathnode_t *node;
	float fDistSqrd;
	float fDeltaZ;

	while ( tree->axis >= 0 ) {
		dist = nodesInCylinder.origin[tree->axis] - tree->dist;
		if ( dist <= nodesInCylinder.maxDist ) {
			Path_NodesInCylinder_r( tree->u.child[0] );
		}
		if ( !( -nodesInCylinder.maxDist <= dist ) ) {
			return;
		}
		tree = tree->u.child[1];
	}

	nodes = tree->u.s.nodes;
	for ( i = 0; i < tree->u.s.nodeCount; i++ ) {
		node = nodes[i];
		fDistSqrd = ( node->vOrigin[1] - nodesInCylinder.origin[1] ) * ( node->vOrigin[1] - nodesInCylinder.origin[1] )
					+ ( node->vOrigin[0] - nodesInCylinder.origin[0] ) * ( node->vOrigin[0] - nodesInCylinder.origin[0] );
		if ( fDistSqrd <= nodesInCylinder.maxDistSqrd && ( ( 1 << node->type ) & nodesInCylinder.typeFlags )
			 && ( !( node->spawnflags & PNF_DONTLINK ) || ( nodesInCylinder.typeFlags & ( 1 << NODE_BADNODE ) ) ) ) {
			fDeltaZ = node->vOrigin[2] - nodesInCylinder.origin[2];
			if ( fDeltaZ * fDeltaZ > nodesInCylinder.maxHeightSqrd ) {
				continue;
			}
			if ( nodesInCylinder.nodeCount == nodesInCylinder.maxNodes ) {
				return;
			}
			nodesInCylinder.nodes[nodesInCylinder.nodeCount].node = node;
			nodesInCylinder.nodes[nodesInCylinder.nodeCount].metric = fDistSqrd;
			nodesInCylinder.nodeCount++;
		}
	}
}

/*
=================
Path_NodesInCylinder
=================
*/
int Path_NodesInCylinder( const vec3_t origin, float maxDist, float maxHeight, pathsort_t *nodes, int maxNodes,
						  int typeFlags ) {
	if ( !g_path.nodeTree ) {
		return 0;
	}

	VectorCopy( origin, nodesInCylinder.origin );
	nodesInCylinder.maxDist = maxDist;
	nodesInCylinder.maxDistSqrd = maxDist * maxDist;
	nodesInCylinder.maxHeightSqrd = maxHeight * maxHeight;
	nodesInCylinder.typeFlags = typeFlags;
	nodesInCylinder.nodes = nodes;
	nodesInCylinder.maxNodes = maxNodes;
	nodesInCylinder.nodeCount = 0;
	Path_NodesInCylinder_r( g_path.nodeTree );
	return nodesInCylinder.nodeCount;
}

/*
=================
Path_MakePathDataPermanent

Copies the links and the vis data to the hunk and builds the node bsp
=================
*/
static void Path_MakePathDataPermanent( pathlink_t *links, int totalLinkCount, byte *nodeVis, int nodeVisBytes ) {
	int i;
	int size;
	int linkCount;
	byte vis[( PATH_MAX_NODES * ( PATH_MAX_NODES - 1 ) + 7 ) / 8];

	size = totalLinkCount * sizeof( pathlink_t );
	if ( !level.pathLinks ) {
		level.pathLinks = (pathlink_t *)trap_Hunk_AllocInternal( size );
	}
	memcpy( level.pathLinks, links, size );

	linkCount = 0;
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		if ( g_path.nodes[i].totalLinkCount ) {
			g_path.nodes[i].Links = &level.pathLinks[linkCount];
			linkCount += g_path.nodes[i].totalLinkCount;
		}
	}

	if ( !nodeVis ) {
		nodeVisBytes = Path_BuildNodeVis( vis );
		nodeVis = vis;
	}
	if ( !level.pathVis ) {
		level.pathVis = (byte *)trap_Hunk_AllocInternal( nodeVisBytes );
	}
	memcpy( level.pathVis, nodeVis, nodeVisBytes );

	if ( !g_path.treeNodes ) {
		g_path.treeNodes = (pathnode_t **)trap_Hunk_AllocInternal( g_path.nodeCount * sizeof( pathnode_t * ) );
		for ( i = 0; i < g_path.nodeCount; i++ ) {
			g_path.treeNodes[i] = &g_path.nodes[i];
		}
		g_path.nodeTree = Path_BuildNodeBsp_r( g_path.treeNodes, g_path.nodeCount );
	}
}

/*
=================
Path_IsDynamicBlockingEntity
=================
*/
int Path_IsDynamicBlockingEntity( gentity_t *ent ) {
	return ent->flags & FL_DYNAMICPATH;
}

/*
=================
Path_IsBadPlaceLink
=================
*/
qboolean Path_IsBadPlaceLink( int fromNodeNum, int toNodeNum, team_t eTeam ) {
	pathnode_t *node;
	int i;

	node = &g_path.nodes[fromNodeNum];
	for ( i = 0; i < node->totalLinkCount; i++ ) {
		if ( node->Links[i].nodeNum == toNodeNum ) {
			return node->Links[i].ubBadPlaceCount[eTeam] != 0;
		}
	}
	return qfalse;
}

/*
=================
Path_ConnectPaths
=================
*/
void Path_ConnectPaths( void ) {
	int i, j;
	pathnode_t *node;
	int linkableCount;
	int totalLinkCount;
	int nodesDone;
	int pct;
	int lastPct;
	int contents[MAX_GENTITIES];
	pathlink_t links[PATH_MAX_TOTAL_LINKS];

	G_Printf( "Connecting paths...\n" );

	if ( level.pathLinks ) {
		Com_Error( ERR_DROP, "\x15" "Cannot calculate paths on a map_restart" );
	}
	if ( (unsigned)g_path.nodeCount >= PATH_MAX_NODES ) {
		G_Error( "PATH_MAX_NODES (%i) exceeded.  Check log for nodecount\n", PATH_MAX_NODES );
	}

	// the entities that only block paths dynamically don't break links
	for ( i = 0; i < level.num_entities; i++ ) {
		if ( level.gentities[i].inuse ) {
			contents[i] = level.gentities[i].r.contents;
			if ( level.gentities[i].flags & FL_DYNAMICPATH ) {
				level.gentities[i].r.contents = 0;
			}
		}
	}

	linkableCount = 0;
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		if ( ( g_path.nodes[i].spawnflags & PNF_DONTLINK ) || !g_path.nodes[i].type ) {
			continue;
		}
		linkableCount++;
	}

	totalLinkCount = 0;
	nodesDone = 0;
	lastPct = 0;
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		if ( ( node->spawnflags & PNF_DONTLINK ) || !node->type ) {
			continue;
		}

		for ( j = 0; j < g_path.nodeCount; j++ ) {
			if ( ( g_path.nodes[j].spawnflags & PNF_DONTLINK ) || !g_path.nodes[j].type || i == j ) {
				continue;
			}
			Path_AttemptLink( node, &g_path.nodes[j], &links[totalLinkCount], PATH_MAX_TOTAL_LINKS - totalLinkCount );
		}
		totalLinkCount += node->totalLinkCount;

		if ( !g_path.nodes[i].totalLinkCount ) {
			G_Printf( "^1ERROR: Pathnode (%s) at (%g %g %g) has no connections leaving it\n", nodeStringTable[node->type],
					  node->vOrigin[0], node->vOrigin[1], node->vOrigin[2] );
		}

		nodesDone++;
		pct = 5 * ( 20 * nodesDone / linkableCount );
		if ( pct != lastPct ) {
			lastPct = pct;
			G_Printf( "%d%%\n", pct );
		}
	}

	G_Printf( "Connecting paths done.\n" );

	Path_MakePathDataPermanent( links, totalLinkCount, NULL, 0 );

	for ( i = 0; i < level.num_entities; i++ ) {
		if ( level.gentities[i].inuse ) {
			level.gentities[i].r.contents = contents[i];
		}
	}
}

/*
=================
Path_SavePaths

Writes the links and the run length encoded vis data to the bsp's path lump
=================
*/
void Path_SavePaths( void ) {
	int i, j;
	int totalLinkCount;
	int visBytes;
	byte *p;
	pathnode_t *node;
	pathlink_t *link;

	if ( !g_path.nodeCount ) {
		return;
	}

	G_Printf( "Saving paths...\n" );

	totalLinkCount = 0;
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		totalLinkCount += g_path.nodes[i].totalLinkCount;
	}
	visBytes = ( g_path.nodeCount * ( g_path.nodeCount - 1 ) + 7 ) / 8;

	g_pathSaveBuffer = (byte *)trap_Z_MallocInternal( sizeof( int ) + sizeof( short ) + g_path.nodeCount * sizeof( short )
		+ totalLinkCount * ( sizeof( short ) + sizeof( float ) ) + 2 * visBytes );
	p = g_pathSaveBuffer;

	*(int *)p = LittleLong( PATH_VERSION );
	p += sizeof( int );
	*(short *)p = LittleShort( g_path.nodeCount );
	p += sizeof( short );

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		*(short *)p = LittleShort( node->totalLinkCount );
		p += sizeof( short );
		for ( j = 0; j < node->totalLinkCount; j++ ) {
			link = &node->Links[j];
			*(short *)p = LittleShort( link->nodeNum );
			p += sizeof( short );
			*(float *)p = LittleFloat( link->fDist );
			p += sizeof( float );
		}
	}

	// a byte >= 0 is a run of zeros followed by one byte, a byte < 0 a run of bytes
	for ( i = 0; i < visBytes; ) {
		if ( i + 1 < visBytes && !level.pathVis[i] ) {
			j = i + 1;
			while ( j < visBytes - 1 && !level.pathVis[j] && j - i < 127 ) {
				j++;
			}
			*p++ = j - i;
			*p++ = level.pathVis[j];
			i = j + 1;
			continue;
		}
		for ( j = i + 1; j < visBytes && j - i < 127; j++ ) {
			if ( !level.pathVis[j] && ( j + 1 == visBytes || j - i >= 126 || !level.pathVis[j + 1] ) ) {
				break;
			}
		}
		*p++ = ~( j - i );
		for ( ; i < j; i++ ) {
			*p++ = level.pathVis[i];
		}
	}

	trap_SavePathLump( g_pathSaveBuffer, p - g_pathSaveBuffer );
	trap_Z_FreeInternal( g_pathSaveBuffer );
	g_pathSaveBuffer = NULL;

	G_Printf( "Saving paths done.\n" );
}

/*
=================
Path_LoadPaths

Reads the bsp's path lump; qfalse if it is missing or out of date
=================
*/
qboolean Path_LoadPaths( void ) {
	void *buffer;
	byte *data;
	int i, j;
	signed char c;
	int totalLinkCount;
	int visBytes;
	pathnode_t *node;
	pathlink_t *link;
	byte vis[( PATH_MAX_NODES * ( PATH_MAX_NODES - 1 ) + 7 ) / 8];
	pathlink_t links[PATH_MAX_TOTAL_LINKS];

	if ( !g_path.nodeCount ) {
		return qtrue;
	}

	if ( !trap_ReadPaths( &buffer ) ) {
		return qfalse;
	}
	data = (byte *)buffer;

	if ( LittleLong( *(int *)data ) != PATH_VERSION ) {
		trap_FreePaths();
		return qfalse;
	}
	data += sizeof( int );

	if ( g_path.nodeCount != LittleShort( *(short *)data ) ) {
		Com_Error( ERR_DROP, "\x15Path node count mismatch in bsp file. Recompile the map to fix." );
	}
	data += sizeof( short );

	totalLinkCount = 0;
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		node->totalLinkCount = LittleShort( *(short *)data );
		data += sizeof( short );
		for ( j = 0; j < node->totalLinkCount; j++ ) {
			link = &links[totalLinkCount + j];
			link->nodeNum = LittleShort( *(short *)data );
			data += sizeof( short );
			link->fDist = LittleFloat( *(float *)data );
			data += sizeof( float );
			link->disconnectCount = 0;
			link->negotiationLink = Path_IsNegotiationLink( node, &g_path.nodes[link->nodeNum] );
		}
		totalLinkCount += node->totalLinkCount;
	}

	visBytes = ( g_path.nodeCount * ( g_path.nodeCount - 1 ) + 7 ) / 8;
	for ( i = 0; i < visBytes; ) {
		c = *data++;
		if ( c & 0x80 ) {
			// a run of ~c bytes
			j = ~c;
			do {
				vis[i++] = *data++;
			} while ( --j );
		} else {
			memset( &vis[i], 0, c );
			i += c;
			vis[i++] = *data++;
		}
	}

	trap_FreePaths();

	Path_MakePathDataPermanent( links, totalLinkCount, vis, visBytes );
	return qtrue;
}

/*
=================
Path_InitLinkCounts
=================
*/
static void Path_InitLinkCounts( void ) {
	int i, j;
	pathnode_t *node;

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		node->wLinkCount = node->totalLinkCount;
		for ( j = 0; j < node->totalLinkCount; j++ ) {
			node->Links[j].ubBadPlaceCount[0] = 0;
			node->Links[j].ubBadPlaceCount[1] = 0;
			node->Links[j].ubBadPlaceCount[2] = 0;
			node->Links[j].ubBadPlaceCount[3] = 0;
		}
	}
}

/*
=================
Path_InitLinkInfoArray
=================
*/
static void Path_InitLinkInfoArray( void ) {
	int i;

	if ( !level.pathLinkInfoArray ) {
		level.pathLinkInfoArray = (pathlinkinfo_t *)trap_Hunk_AllocInternal( PATH_MAX_LINK_INFOS * sizeof( pathlinkinfo_t ) );
	}

	// all the records are free
	for ( i = 0; i < PATH_MAX_LINK_INFOS; i++ ) {
		level.pathLinkInfoArray[i].prev = i ? i - 1 : PATH_MAX_LINK_INFOS - 1;
		level.pathLinkInfoArray[i].next = i != PATH_MAX_LINK_INFOS - 1 ? i + 1 : 0;
	}
}

/*
=================
Path_AutoDisconnectPaths
=================
*/
void Path_AutoDisconnectPaths( void ) {
	int i;

	for ( i = 0; i < level.num_entities; i++ ) {
		if ( level.gentities[i].inuse && ( level.gentities[i].flags & FL_DYNAMICPATH )
			 && ( level.gentities[i].flags & FL_AUTODISCONNECTPATHS ) ) {
			Path_DisconnectPathsForEntity( &level.gentities[i] );
		}
	}
}

/*
=================
Path_FindOverlappingNodes
=================
*/
static void Path_FindOverlappingNodes( void ) {
	int i, j;
	int errors;
	vec3_t vDelta;
	vec3_t vMaxs;
	pathnode_t *other;

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		g_path.nodes[i].wOverlapNode[0] = -1;
		g_path.nodes[i].wOverlapNode[1] = -1;
	}

	errors = 0;
	VectorSubtract( actorMaxs, actorMins, vMaxs );
	vMaxs[0] += 1;
	vMaxs[1] += 1;
	vMaxs[2] += 1;
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		for ( j = 0; j < i; j++ ) {
			other = &g_path.nodes[j];
			VectorSubtract( g_path.nodes[i].vOrigin, other->vOrigin, vDelta );
			if ( vDelta[0] < -vMaxs[0] || vDelta[0] > vMaxs[0] || -vMaxs[1] > vDelta[1] || vDelta[1] > vMaxs[1]
				 || -vMaxs[2] > vDelta[2] || vDelta[2] > vMaxs[2] ) {
				continue;
			}

			if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < 1 && !( ( g_path.nodes[i].spawnflags | other->spawnflags ) & PNF_DONTLINK ) ) {
				G_Printf( "ERROR:  Duplicate linking nodes at %f %f %f.  Removed dupe node or set DONTLINK.\n",
						  g_path.nodes[i].vOrigin[0], g_path.nodes[i].vOrigin[1], g_path.nodes[i].vOrigin[2] );
				errors++;
			}

			if ( g_path.nodes[i].wOverlapNode[0] < 0 ) {
				g_path.nodes[i].wOverlapNode[0] = j;
			} else if ( g_path.nodes[i].wOverlapNode[1] < 0 ) {
				g_path.nodes[i].wOverlapNode[1] = j;
			} else {
				G_Printf( "WARNING: node at %s overlaps more than 2 other nodes\n", vtos( g_path.nodes[i].vOrigin ) );
				errors++;
			}

			if ( other->wOverlapNode[0] < 0 ) {
				other->wOverlapNode[0] = i;
			} else if ( other->wOverlapNode[1] < 0 ) {
				other->wOverlapNode[1] = i;
			} else {
				G_Printf( "WARNING: node at %s overlaps more than 2 other nodes\n", vtos( other->vOrigin ) );
				errors++;
			}
		}
	}

	if ( errors ) {
		if ( g_ignorePathErrors.integer ) {
			level.bActorSpawnDisabled = 1;
		} else {
			Com_Error( ERR_DROP, "\x15%d duplicate/overlap node errors.  Check log for list to fix.\n", errors );
		}
	}
}

/*
=================
Path_InitPaths
=================
*/
void Path_InitPaths( void ) {
	Path_BuildChains();

	level.bPathsInitialized = 1;
	level.bActorSpawnDisabled = 0;

	if ( g_connectpaths.integer ) {
		Path_ConnectPaths();
		Path_SavePaths();
		level.bPathsValid = 1;
		if ( g_connectpaths.integer == 2 ) {
			trap_SendConsoleCommand( EXEC_APPEND, "quit\n" );
		} else {
			trap_Cvar_Set( "g_connectpaths", "0" );
		}
	} else {
		level.bPathsValid = Path_LoadPaths();
	}

	Path_InitLinkCounts();
	Path_InitLinkInfoArray();
	Path_FindOverlappingNodes();
}

/*
=================
Path_BuildChain_r
=================
*/
static void Path_BuildChain_r( pathnode_t *node, short wChainId, short wChainDepth ) {
	int i;
	pathnode_t *child;

	node->wChainId = wChainId;
	node->wChainDepth = wChainDepth;
	if ( !node->target ) {
		return;
	}

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		child = &g_path.nodes[i];
		if ( child->targetname != node->target ) {
			continue;
		}
		if ( node == child ) {
			G_Error( "node '%s' targets itself\n", SL_ConvertToString( node->targetname ) );
		}
		if ( !( child->spawnflags & PNF_NOTCHAIN ) ) {
			Path_BuildChain_r( child, wChainId, wChainDepth ? wChainDepth + 1 : 0 );
		}
	}
}

/*
=================
compare_pathnodes

The chain nodes first, each chain in depth order
=================
*/
static int compare_pathnodes( const void *pe1, const void *pe2 ) {
	const pathnode_t *e1;
	const pathnode_t *e2;
	short diff;

	e1 = (const pathnode_t *)pe1;
	e2 = (const pathnode_t *)pe2;

	diff = e2->wChainId - e1->wChainId;
	if ( diff ) {
		return diff;
	}
	diff = e1->wChainDepth - e2->wChainDepth;
	if ( diff ) {
		return diff;
	}
	diff = e1->wChainParent - e2->wChainParent;
	if ( diff ) {
		return diff;
	}
	return e2->type - e1->type;
}

/*
=================
Path_BuildChains

Links the friendly chains: the nodes target the next node of their chain
=================
*/
void Path_BuildChains( void ) {
	short i;
	short j;
	short wChainId;
	pathnode_t *node;
	pathnode_t *other;
	int badCount;

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		node->wChainParent = -1;
		if ( !node->targetname || ( node->spawnflags & PNF_NOTCHAIN ) ) {
			continue;
		}
		for ( j = 0; j < g_path.nodeCount; j++ ) {
			other = &g_path.nodes[j];
			if ( other->target != node->targetname ) {
				continue;
			}
			if ( node->wChainParent >= 0 ) {
				G_Error( "multiple nodes target node with name '%s'\n", SL_ConvertToString( node->targetname ) );
			}
			if ( i == j ) {
				G_Error( "node with name '%s' targets itself\n", SL_ConvertToString( node->targetname ) );
			}
			node->wChainParent = j;
			other->wChainId = -1;
		}
	}

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		for ( j = 0; node->wChainParent >= 0 && j < g_path.nodeCount; j++ ) {
			if ( node->wChainParent == i ) {
				G_Error( "found chain loop including node with name '%s'\n", SL_ConvertToString( node->targetname ) );
			}
			node = &g_path.nodes[node->wChainParent];
		}
	}

	// the chains start at the nodes that target a node but that no node targets
	wChainId = 1;
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		if ( node->wChainId < 0 && node->wChainParent < 0 ) {
			if ( node->spawnflags & PNF_NOTCHAIN ) {
				Path_BuildChain_r( node, 0, 0 );
			} else {
				Path_BuildChain_r( node, wChainId++, 1 );
			}
		}
	}

	qsort( g_path.nodes, g_path.nodeCount, sizeof( pathnode_t ), compare_pathnodes );
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		g_path.nodeIndexForNodenum[g_path.nodes[i].nodenum] = i;
	}

	// the parents moved with the sort
	badCount = 0;
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		if ( !g_path.nodes[i].wChainId ) {
			break;
		}
		if ( g_path.nodes[i].wChainParent >= 0 ) {
			for ( j = i - 1; g_path.nodes[j].target != g_path.nodes[i].targetname; j-- ) {
			}
			g_path.nodes[i].wChainParent = j;
		}
		if ( g_path.nodes[i].type == NODE_BADNODE ) {
			badCount++;
			G_Printf( "^1Error: bad node in friendly chain at (%g %g %g)\n",
					  g_path.nodes[i].vOrigin[0], g_path.nodes[i].vOrigin[1], g_path.nodes[i].vOrigin[2] );
		}
	}
	g_path.chainNodeCount = i;

	if ( badCount ) {
		level.bActorSpawnDisabled = 1;
	}
}

/*
=================
Path_DrawDebugNoLinks
=================
*/
static void Path_DrawDebugNoLinks( const pathnode_t *node ) {
	static const vec3_t vAxis[2] = { { 0.866025403f, 0.5f, 0 }, { -0.5f, 0.866025403f, 0 } };
	static const float fSize = 8;
	vec3_t vOrigin;
	vec3_t vStart;
	vec3_t vEnd;

	VectorCopy( node->vOrigin, vOrigin );
	vOrigin[2] += actorMins[2] + 1.0f;

	VectorMA( vOrigin, fSize, vAxis[0], vStart );
	VectorMA( vOrigin, -fSize, vAxis[0], vEnd );
	G_DebugLine( vStart, vEnd, colorRed, 0, 0 );

	VectorMA( vOrigin, fSize, vAxis[1], vStart );
	VectorMA( vOrigin, -fSize, vAxis[1], vEnd );
	G_DebugLine( vStart, vEnd, colorRed, 0, 0 );
}

/*
=================
Path_DrawDebugLink

Two-way links are drawn once, one-way links get an arrow
=================
*/
static void Path_DrawDebugLink( const pathnode_t *node, int i, bool bShowAll ) {
	const pathlink_t *link;
	const pathnode_t *other;
	vec3_t vStart;
	vec3_t vEnd;
	vec3_t vMid;
	vec3_t vDir;
	vec3_t vArrow0;
	vec3_t vArrow1;
	int linkCount;
	int j;
	int k;
	int badFlags;
	const float *color;

	link = &node->Links[i];
	other = &g_path.nodes[link->nodeNum];

	VectorCopy( node->vOrigin, vStart );
	vStart[2] += 16;
	VectorCopy( other->vOrigin, vEnd );
	vEnd[2] += 16;

	linkCount = bShowAll ? other->totalLinkCount : other->wLinkCount;
	for ( j = 0; j < linkCount; j++ ) {
		if ( &g_path.nodes[other->Links[j].nodeNum] == node ) {
			if ( node - other <= 0 ) {
				return;
			}

			badFlags = 0;
			for ( k = 3; k >= 0; k-- ) {
				if ( node->Links[i].ubBadPlaceCount[k] ) {
					badFlags |= 1;
					break;
				}
			}
			for ( k = 3; k >= 0; k-- ) {
				if ( other->Links[j].ubBadPlaceCount[k] ) {
					badFlags |= 2;
					break;
				}
			}

			if ( !badFlags ) {
				color = colorCyan;
			} else if ( badFlags == 3 ) {
				color = colorYellow;
			} else {
				color = colorBlue;
			}
			G_DebugLine( vStart, vEnd, color, 1, 0 );

			// a bad place in one direction only
			if ( badFlags == 1 || badFlags == 2 ) {
				VectorAdd( vStart, vEnd, vMid );
				VectorScale( vMid, 0.5f, vMid );
				VectorSubtract( vStart, vEnd, vDir );
				VectorNormalize( vDir );
				if ( badFlags == 1 ) {
					VectorNegate( vDir, vDir );
				}
				VectorMA( vMid, 8, vDir, vArrow0 );
				VectorCopy( vArrow0, vArrow1 );
				vArrow0[2] += 8;
				vArrow1[2] -= 8;
				G_DebugLine( vArrow0, vMid, colorBlue, 1, 0 );
				G_DebugLine( vArrow1, vMid, colorBlue, 1, 0 );
			}
			return;
		}
	}

	for ( k = 3; k >= 0; k-- ) {
		if ( node->Links[i].ubBadPlaceCount[k] ) {
			break;
		}
	}
	G_DebugLine( vStart, vEnd, k < 0 ? colorRed : colorMagenta, 1, 0 );

	VectorAdd( vStart, vEnd, vMid );
	VectorScale( vMid, 0.5f, vMid );
	VectorSubtract( vStart, vEnd, vDir );
	VectorNormalize( vDir );
	VectorMA( vMid, 8, vDir, vArrow0 );
	VectorCopy( vArrow0, vArrow1 );
	vArrow0[2] += 8;
	vArrow1[2] -= 8;
	G_DebugLine( vArrow0, vMid, colorRed, 0, 0 );
	G_DebugLine( vArrow1, vMid, colorRed, 0, 0 );
}

/*
=================
Path_DrawDebugNode
=================
*/
void Path_DrawDebugNode( const pathnode_t *node ) {
	vec3_t mins;
	vec3_t maxs;
	vec3_t vCenter;
	vec3_t vEnd;
	vec3_t vTextPos;
	vec3_t vDelta;
	float fScale;
	gentity_t *player;

	mins[0] = node->vOrigin[0] - 16;
	mins[1] = node->vOrigin[1] - 16;
	mins[2] = node->vOrigin[2];
	maxs[0] = node->vOrigin[0] + 16;
	maxs[1] = node->vOrigin[1] + 16;
	maxs[2] = node->vOrigin[2] + 16;
	G_DebugBox( mins, maxs, nodeColors[node->type], 1, 0 );

	if ( node->spawnflags & PNF_ANGLEVALID ) {
		float fCos, fSin;

		SinCos( node->fAngle * ( M_PI / 180 ), &fSin, &fCos );
		VectorAdd( mins, maxs, vCenter );
		VectorScale( vCenter, 0.5f, vCenter );
		vEnd[0] = vCenter[0] + fCos * 16;
		vEnd[1] = vCenter[1] + fSin * 16;
		vEnd[2] = vCenter[2];
		G_DebugLine( vCenter, vEnd, nodeColors[node->type], 1, 0 );
	}

	vTextPos[0] = node->vOrigin[0];
	vTextPos[1] = node->vOrigin[1];
	vTextPos[2] = node->vOrigin[2] + 8;

	// keep the text readable from afar
	fScale = 1.0f;
	player = G_Find( NULL, FOFS( classname ), scr_const.player );
	if ( player ) {
		VectorSubtract( player->client->ps.origin, vTextPos, vDelta );
		vDelta[2] += player->client->ps.viewHeightCurrent;
		fScale = (float)sqrt( DotProduct( vDelta, vDelta ) ) * ( 1.0f / 450 );
	}
	trap_AddDebugString( vTextPos, colorYellow, fScale, nodeStringTable[node->type] );
}

/*
=================
Path_DrawDebugNearestNode
=================
*/
static void Path_DrawDebugNearestNode( const float *vOrigin, int iCount ) {
	pathsort_t nodes[300];
	int returnCount;
	pathnode_t *node;
	int i;

	node = Path_NearestNode( vOrigin, nodes, 300, -1, ai_showNodesDist.value, &returnCount );
	if ( !node ) {
		G_DebugCircle( vOrigin, qtrue, 192, colorRed, 1, 0 );
		return;
	}

	if ( ai_showNearestNode.integer == 1 ) {
		Path_DrawDebugNode( node );
		return;
	}

	for ( i = 0; i < returnCount; i++ ) {
		if ( i >= ai_showNearestNode.integer ) {
			break;
		}
		Path_DrawDebugNode( nodes[i].node );
	}
}

/*
=================
Path_DrawDebugFindPath
=================
*/
static void Path_DrawDebugFindPath( const float *vOrigin ) {
	if ( ai_debugFindPath.integer ) {
		if ( ai_debugFindPath.integer == 1 || ai_debugFindPath.integer == 4 || ai_debugFindPath.integer == 5 ) {
			VectorCopy( vOrigin, debugPathStart );
			debugPathFlags |= 1;
		} else if ( ai_debugFindPath.integer == 2 ) {
			VectorCopy( vOrigin, debugPathGoal );
			debugPathFlags |= 2;
		} else if ( ai_debugFindPath.integer != 3 ) {
			trap_Cvar_Set( "ai_debugFindPath", "0" );
			G_Printf( "^51 continuously copies your position to path start\n"
					  "2 continuously copies your position to path goal\n"
					  "3 doesn't change path start or path goal, but will still find a path\n"
					  "4 continuously moves through the path simulating AI movement\n"
					  "5 continuously moves through the path simulating AI movement, but continuously recalculates the path\n"
					  "0 resets start and end and disables path finding\n"
					  "While there are valid start and goal positions, it will find and draw a path\n" );
		}

		if ( debugPathFlags == 3 && ( debugPathStart[0] != debugPathGoal[0] || debugPathStart[1] != debugPathGoal[1]
									  || debugPathStart[2] != debugPathGoal[2] ) ) {
			if ( !g_debugPath ) {
				g_debugPath = (path_t *)trap_Z_MallocInternal( sizeof( path_t ) );
				Path_Begin( g_debugPath );
				Path_FindPath( g_debugPath, TEAM_FREE, debugPathStart, debugPathGoal, 1 );
			}

			if ( ai_debugFindPath.integer != 4 ) {
				if ( !Path_FindPath( g_debugPath, TEAM_FREE, debugPathStart, debugPathGoal, 1 )
					 || !Path_Exists( g_debugPath ) ) {
					return;
				}
				if ( ai_debugFindPath.integer != 4 && ai_debugFindPath.integer != 5 ) {
					Path_DebugDraw( g_debugPath, debugPathStart, 0 );
					return;
				}
			}
			Path_UpdateLookahead( g_debugPath, debugPathStart, 0, 0 );
			Path_DebugDraw( g_debugPath, debugPathStart, 1 );
		}
	} else {
		debugPathFlags = 0;
	}
}

/*
=================
Path_DrawFriendlyChain
=================
*/
static void Path_DrawFriendlyChain( void ) {
	gentity_t *player;
	pathnode_t *pChainPos;
	pathnode_t *node;
	sentient_t *pSentient;
	int iChainId;
	int i;

	player = G_Find( NULL, FOFS( classname ), scr_const.player );
	if ( !player ) {
		return;
	}

	if ( ai_showFriendlyChains.integer == 2 ) {
		pChainPos = Sentient_NearestNode( player->sentient, NULL, NULL, 0 );
	} else if ( ai_showFriendlyChains.integer == 1 ) {
		pChainPos = player->sentient->pActualChainPos;
	} else {
		return;
	}

	if ( !pChainPos ) {
		return;
	}
	iChainId = pChainPos->wChainId;
	if ( !iChainId ) {
		return;
	}

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		if ( node == player->sentient->pActualChainPos ) {
			Path_DrawDebugNode( node );
			trap_AddDebugString( node->vOrigin, colorWhite, 1.0f, va( "CURRENT %i", node->wChainDepth ) );
			if ( node->fRadius != 0 ) {
				G_DebugCircle( node->vOrigin, qtrue, node->fRadius, colorWhite, 1, 0 );
			}
		} else if ( node->wChainId == iChainId ) {
			Path_DrawDebugNode( node );
			trap_AddDebugString( node->vOrigin, colorWhite, 1.0f, va( "%i", node->wChainDepth ) );
			if ( node->fRadius != 0 ) {
				G_DebugCircle( node->vOrigin, qtrue, node->fRadius, colorWhite, 1, 0 );
			}
		}
	}

	for ( pSentient = Sentient_FirstSentient( 1 << TEAM_ALLIES ); pSentient;
		  pSentient = Sentient_NextSentient( pSentient, 1 << TEAM_ALLIES ) ) {
		vec3_t vEyePos;

		Sentient_GetEyePosition( pSentient, vEyePos );
		if ( pSentient->pDesiredChainPos ) {
			G_DebugLine( vEyePos, pSentient->pDesiredChainPos->vOrigin, colorCyan, 0, 0 );
		}
	}
}

/*
=================
Path_DrawVisData

Green: visible both ways, red: only in the expanded vis, yellow: only in the plain vis
=================
*/
static void Path_DrawVisData( void ) {
	gentity_t *player;
	pathnode_t *pNearestNode;
	pathnode_t *node;
	int i;

	player = G_Find( NULL, FOFS( classname ), scr_const.player );
	if ( !player ) {
		return;
	}

	pNearestNode = Sentient_NearestNode( player->sentient, NULL, NULL, 0 );
	if ( !pNearestNode ) {
		return;
	}

	Path_DrawDebugNode( pNearestNode );
	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		if ( node == pNearestNode ) {
			continue;
		}
		if ( ai_showVisData.integer == 2 && !( ( 1 << node->type ) & COVER_NODE_TYPES ) ) {
			continue;
		}
		if ( VectorDistance2D( pNearestNode->vOrigin, node->vOrigin ) > (float)ai_showVisDataDist.integer ) {
			continue;
		}

		if ( Path_ExpandedNodeNumsVisible( Path_ConvertNodeToIndex( pNearestNode ), Path_ConvertNodeToIndex( node ) )
			 && Path_NodeNumsVisible( Path_ConvertNodeToIndex( pNearestNode ), Path_ConvertNodeToIndex( node ) ) ) {
			Path_DrawDebugNode( node );
			G_DebugLine( pNearestNode->vOrigin, node->vOrigin, colorGreen, 0, 0 );
		} else if ( Path_ExpandedNodeNumsVisible( Path_ConvertNodeToIndex( pNearestNode ), Path_ConvertNodeToIndex( node ) ) ) {
			Path_DrawDebugNode( node );
			G_DebugLine( pNearestNode->vOrigin, node->vOrigin, colorRed, 0, 0 );
		} else if ( Path_NodeNumsVisible( Path_ConvertNodeToIndex( pNearestNode ), Path_ConvertNodeToIndex( node ) ) ) {
			Path_DrawDebugNode( node );
			G_DebugLine( pNearestNode->vOrigin, node->vOrigin, colorYellow, 0, 0 );
		}
	}
}

/*
=================
Path_DrawDebug
=================
*/
void Path_DrawDebug( void ) {
	pathnode_t *node;
	vec3_t vDelta;
	bool bShowAll;
	int linkCount;
	int i;
	int j;

	if ( !level.gentities->client ) {
		return;
	}

	if ( ai_showNodes.integer ) {
		for ( i = 0; i < g_path.nodeCount; i++ ) {
			node = &g_path.nodes[i];
			if ( ai_showNodesDist.value != 0 ) {
				VectorSubtract( node->vOrigin, level.gentities->client->ps.origin, vDelta );
				if ( DotProduct( vDelta, vDelta ) > ai_showNodesDist.value * ai_showNodesDist.value ) {
					continue;
				}
			}

			if ( ai_showNodes.integer == 2 || ai_showNodes.integer == 4 ) {
				trap_AddDebugString( node->vOrigin, colorWhite, 1.0f, va( "%i", i ) );
			}

			bShowAll = ai_showNodes.integer >= 3;
			linkCount = bShowAll ? node->totalLinkCount : node->wLinkCount;

			if ( !linkCount ) {
				Path_DrawDebugNoLinks( node );
				continue;
			}
			for ( j = 0; j < linkCount; j++ ) {
				Path_DrawDebugLink( node, j, bShowAll );
			}
		}
	}

	if ( ai_showNearestNode.integer ) {
		Path_DrawDebugNearestNode( level.gentities->client->ps.origin, ai_showNearestNode.integer );
	}
	if ( ai_debugFindPath.integer ) {
		Path_DrawDebugFindPath( level.gentities->client->ps.origin );
	}
	if ( ai_showFriendlyChains.integer ) {
		Path_DrawFriendlyChain();
	}
	if ( ai_showVisData.integer ) {
		Path_DrawVisData();
	}
}

/*
=================
Path_NodeNumsVisible

The vis is a bit per node pair, the lower node number first
=================
*/
qboolean Path_NodeNumsVisible( int nodeNum0, int nodeNum1 ) {
	int bitNum;

	if ( nodeNum0 < nodeNum1 ) {
		bitNum = nodeNum0 * g_path.nodeCount + nodeNum1;
	} else {
		bitNum = nodeNum1 * g_path.nodeCount + nodeNum0;
	}
	return level.pathVis && ( level.pathVis[bitNum >> 3] & ( 1 << ( bitNum & 7 ) ) );
}

/*
=================
Path_NodesVisible
=================
*/
int Path_NodesVisible( const pathnode_t *node0, const pathnode_t *node1 ) {
	if ( node0 == node1 ) {
		return qtrue;
	}
	return Path_NodeNumsVisible( node0 - g_path.nodes, node1 - g_path.nodes );
}

/*
=================
Path_ExpandedNodeNumsVisible

The expanded vis follows the plain vis, the higher node number first
=================
*/
qboolean Path_ExpandedNodeNumsVisible( int nodeNum0, int nodeNum1 ) {
	int bitNum;

	if ( nodeNum0 > nodeNum1 ) {
		bitNum = ( nodeNum0 - 1 ) * g_path.nodeCount + nodeNum1;
	} else {
		bitNum = ( nodeNum1 - 1 ) * g_path.nodeCount + nodeNum0;
	}
	return level.pathVis && ( level.pathVis[bitNum >> 3] & ( 1 << ( bitNum & 7 ) ) );
}

/*
=================
Path_NearestNode
=================
*/
pathnode_t *Path_NearestNode( const vec3_t vOrigin, pathsort_t *nodes, int maxNodes, int typeFlags,
							  float fMaxDist, int *returnCount ) {
	return Path_NearestNodeNotCrossPlanes( vOrigin, nodes, maxNodes, typeFlags, fMaxDist, NULL, NULL, 0, returnCount );
}

/*
=================
Path_NearestNodeNotCrossPlanes

The nearest node an actor at vOrigin can walk to in a straight line; the nodes
on the far side of a clip plane are only taken when no other one is
=================
*/
pathnode_t *Path_NearestNodeNotCrossPlanes( const vec3_t vOrigin, pathsort_t *nodes, int maxNodes, int typeFlags,
											float fMaxDist, const float ( *vNormal )[2], const float *fDist,
											int iPlaneCount, int *returnCount ) {
	int nodeCount;
	int i;
	int j;
	int hit;
	pathnode_t *node;
	pathnode_t **crossNodes;
	int crossCount;
	qboolean bCrossed;
	vec3_t mins;
	vec3_t maxs;

	nodeCount = Path_NodesInCylinder( vOrigin, fMaxDist, 64, nodes, maxNodes, typeFlags );
	qsort( nodes, nodeCount, sizeof( pathsort_t ), Path_CompareNodesIncreasing );

	// step over small obstacles
	mins[0] = actorMins[0];
	mins[1] = actorMins[1];
	mins[2] = actorMins[2] + 17;
	VectorCopy( actorMaxs, maxs );

	crossCount = 0;
	crossNodes = (pathnode_t **)_alloca( nodeCount * sizeof( *crossNodes ) );
	*returnCount = nodeCount;

	for ( i = 0; i < nodeCount; i++ ) {
		node = nodes[i].node;

		// standing on the node
		if ( node->vOrigin[0] + actorMins[0] - 1 < vOrigin[0] && node->vOrigin[0] + actorMaxs[0] + 1 > vOrigin[0]
			 && node->vOrigin[1] + actorMins[1] - 1 < vOrigin[1] && node->vOrigin[1] + actorMaxs[1] + 1 > vOrigin[1]
			 && node->vOrigin[2] + actorMins[2] - 1 < vOrigin[2] && node->vOrigin[2] + actorMaxs[2] + 1 > vOrigin[2] ) {
			return nodes[i].node;
		}

		// nodes across a plane are only taken if nothing else is reachable
		bCrossed = qfalse;
		for ( j = 0; j < iPlaneCount; j++ ) {
			if ( vNormal[j][0] * node->vOrigin[0] + vNormal[j][1] * node->vOrigin[1] > fDist[j] ) {
				bCrossed = qtrue;
				break;
			}
		}
		if ( bCrossed ) {
			crossNodes[crossCount++] = node;
			continue;
		}

		hit = 0;
		trap_SightTraceCapsule( &hit, vOrigin, mins, maxs, node->vOrigin, ENTITYNUM_NONE, ENTITYNUM_NONE,
								MASK_ACTORSOLID );
		if ( !hit ) {
			return nodes[i].node;
		}
	}

	for ( i = 0; i < crossCount; i++ ) {
		hit = 0;
		trap_SightTraceCapsule( &hit, vOrigin, mins, maxs, crossNodes[i]->vOrigin, ENTITYNUM_NONE, ENTITYNUM_NONE,
								MASK_ACTORSOLID );
		if ( !hit ) {
			return crossNodes[i];
		}
	}

	return NULL;
}

/*
=================
Path_FindChainPos

The nearest node of the chain pPrevChainPos is on
=================
*/
pathnode_t *Path_FindChainPos( const vec3_t vOrigin, pathnode_t *pPrevChainPos ) {
	pathnode_t *pBestNode;
	pathnode_t *node;
	short wChainId;
	float fBestDistSqrd;
	float fDistSqrd;
	vec3_t vDelta;
	int i;

	pBestNode = NULL;
	if ( pPrevChainPos ) {
		wChainId = pPrevChainPos->wChainId;
	} else {
		wChainId = 0;
	}

	fBestDistSqrd = FLT_MAX;
	for ( i = 0, node = g_path.nodes; i < g_path.chainNodeCount; i++, node++ ) {
		VectorSubtract( node->vOrigin, vOrigin, vDelta );
		if ( node->wChainId != wChainId ) {
			continue;
		}
		fDistSqrd = DotProduct( vDelta, vDelta );
		if ( fDistSqrd < fBestDistSqrd ) {
			fBestDistSqrd = fDistSqrd;
			pBestNode = node;
		}
	}

	return pBestNode;
}

/*
=================
Path_UpdateBestChainNode

The deepest node wins; among nodes of the same depth each has the same chance
=================
*/
void Path_UpdateBestChainNode( pathnode_t *node, pathnode_t **pBestNode, int *iBestCount ) {
	if ( *pBestNode ) {
		if ( node->wChainDepth == ( *pBestNode )->wChainDepth ) {
			( *iBestCount )++;
			if ( rand() * *iBestCount <= RAND_MAX ) {
				*pBestNode = node;
			}
			return;
		}
		if ( node->wChainDepth <= ( *pBestNode )->wChainDepth ) {
			return;
		}
	}

	*pBestNode = node;
	*iBestCount = 1;
}

/*
=================
Path_ChooseSubsequentChainNode_r
=================
*/
static pathnode_t *Path_ChooseSubsequentChainNode_r( int iMinDepth, int iMaxDepth, pathnode_t *pChainPos,
													 sentient_t *pSentient ) {
	pathnode_t *pBestNode;
	pathnode_t *pChildNode;
	pathnode_t *node;
	int iBestCount;
	int iDepthLimit;
	short nodeNum;
	short wChainId;
	int i;

	nodeNum = pChainPos - g_path.nodes;
	wChainId = pChainPos->wChainId;
	iDepthLimit = iMaxDepth;
	if ( iMaxDepth >= pChainPos->wChainDepth + 1 ) {
		iDepthLimit = pChainPos->wChainDepth + 1;
	}

	pBestNode = NULL;
	iBestCount = 0;
	for ( i = nodeNum + 1; i < g_path.chainNodeCount; i++ ) {
		node = &g_path.nodes[i];
		if ( node->wChainId != wChainId ) {
			break;
		}
		if ( node->wChainDepth > iDepthLimit ) {
			break;
		}
		if ( node->wChainParent != nodeNum ) {
			continue;
		}

		if ( node->wChainDepth < iMaxDepth ) {
			pChildNode = Path_ChooseSubsequentChainNode_r( iMinDepth, iMaxDepth, node, pSentient );
			if ( pChildNode ) {
				Path_UpdateBestChainNode( pChildNode, &pBestNode, &iBestCount );
			}
		}

		if ( ( node->wChainDepth == iMaxDepth || ( !pBestNode && node->wChainDepth >= iMinDepth ) )
			 && Path_CanClaimChainNode( node, pSentient ) ) {
			Path_UpdateBestChainNode( node, &pBestNode, &iBestCount );
		}
	}

	return pBestNode;
}

/*
=================
Path_ChooseAnyChainNodeIfDeadEnd
=================
*/
static pathnode_t *Path_ChooseAnyChainNodeIfDeadEnd( int iMinDepth, int iMaxDepth, pathnode_t *pChainPos,
													 sentient_t *pSentient ) {
	pathnode_t *pBestNode;
	pathnode_t *node;
	int iBestCount;
	short wChainId;
	int nodeNum;

	wChainId = pChainPos->wChainId;
	nodeNum = pChainPos - g_path.nodes;
	iBestCount = 0;
	pBestNode = NULL;
	for ( node = pChainPos + 1; node->wChainId == wChainId; node++ ) {
		if ( node->wChainDepth > iMaxDepth ) {
			break;
		}
		// not a dead end
		if ( node->wChainParent == (short)nodeNum ) {
			return NULL;
		}
		if ( node->wChainDepth >= iMinDepth && Path_CanClaimChainNode( node, pSentient ) ) {
			Path_UpdateBestChainNode( node, &pBestNode, &iBestCount );
		}
	}

	return pBestNode;
}

/*
=================
Path_ChoosePreviousChainNode
=================
*/
static pathnode_t *Path_ChoosePreviousChainNode( int iMinDepth, int iMaxDepth, pathnode_t *pChainPos,
												 sentient_t *pSentient ) {
	pathnode_t *node;
	sentient_t *other;

	node = pChainPos;
	while ( node->wChainDepth > iMaxDepth ) {
		if ( node->wChainParent < 0 ) {
			return NULL;
		}
		node = &g_path.nodes[node->wChainParent];
	}

	while ( node->wChainDepth >= iMinDepth ) {
		if ( node->pOwner == pSentient || level.time > node->iFreeTime ) {
			for ( other = Sentient_FirstSentient( 1 << TEAM_ALLIES ); other;
				  other = Sentient_NextSentient( other, 1 << TEAM_ALLIES ) ) {
				if ( other != pSentient && other->pDesiredChainPos == node ) {
					break;
				}
			}
			if ( !other ) {
				return node;
			}
		}
		if ( node->wChainParent < 0 ) {
			break;
		}
		node = &g_path.nodes[node->wChainParent];
	}

	return NULL;
}

/*
=================
Path_ChooseDesperationChainNode

The claimable node of the chain nearest to the depth range
=================
*/
static pathnode_t *Path_ChooseDesperationChainNode( int iMinDepth, int iMaxDepth, pathnode_t *pChainPos,
													sentient_t *pSentient ) {
	pathnode_t *pBestNode;
	pathnode_t *node;
	pathnode_t *pEnd;
	int iBestDist;
	int iDist;

	pBestNode = NULL;
	iBestDist = 0x7fffffff;
	pEnd = &g_path.nodes[g_path.chainNodeCount];
	for ( node = pChainPos; node != pEnd && node->wChainId == pChainPos->wChainId; node++ ) {
		if ( node->wChainDepth < iMinDepth ) {
			iDist = iMinDepth - node->wChainDepth;
		} else if ( node->wChainDepth > iMaxDepth ) {
			iDist = node->wChainDepth - iMaxDepth;
		} else {
			continue;
		}
		if ( iDist <= iBestDist && Path_CanClaimChainNode( node, pSentient ) ) {
			iBestDist = iDist;
			pBestNode = node;
			if ( iMaxDepth < node->wChainDepth ) {
				break;
			}
		}
	}

	return pBestNode;
}

/*
=================
Path_DesiredByFriendly
=================
*/
qboolean Path_DesiredByFriendly( const pathnode_t *node ) {
	sentient_t *pSentient;

	for ( pSentient = Sentient_FirstSentient( 1 << TEAM_ALLIES ); pSentient;
		  pSentient = Sentient_NextSentient( pSentient, 1 << TEAM_ALLIES ) ) {
		if ( pSentient->pDesiredChainPos == node ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
=================
Path_ChooseDesperationNewChainNode

A node of the chain someone else holds, that no friendly wants
=================
*/
static pathnode_t *Path_ChooseDesperationNewChainNode( int iMinDepth, int iMaxDepth, pathnode_t *pChainPos,
													   sentient_t *pSentient ) {
	pathnode_t *pBestNode;
	pathnode_t *node;
	pathnode_t *pEnd;
	int iBestDist;
	int iDist;

	pBestNode = NULL;
	iBestDist = 0x7fffffff;
	pEnd = &g_path.nodes[g_path.chainNodeCount];
	for ( node = pChainPos; node != pEnd && node->wChainId == pChainPos->wChainId; node++ ) {
		if ( level.time > node->iFreeTime ) {
			continue;
		}
		if ( node->wChainDepth < iMinDepth ) {
			iDist = iMinDepth - node->wChainDepth;
		} else if ( node->wChainDepth > iMaxDepth ) {
			iDist = node->wChainDepth - iMaxDepth;
		} else {
			iDist = 0;
		}
		if ( iDist <= iBestDist && !Path_DesiredByFriendly( node ) ) {
			iBestDist = iDist;
			pBestNode = node;
			if ( iMaxDepth < node->wChainDepth ) {
				break;
			}
		}
	}

	return pBestNode;
}

/*
=================
Path_ChooseChainPos

Picks the node of the chain pGoalChainPos is on that is iFollowMin to
iFollowMax nodes beyond it, preferring to stay at pPrevChainPos
=================
*/
pathnode_t *Path_ChooseChainPos( pathnode_t *pGoalChainPos, int iFollowMin, int iFollowMax,
								 pathnode_t *pPrevChainPos, sentient_t *pSentient, int iChainFallback ) {
	pathnode_t *node;
	int iMinDepth;
	int iMaxDepth;
	short wChainId;
	int bPrevValid;

	wChainId = pGoalChainPos->wChainId;
	iMinDepth = pGoalChainPos->wChainDepth + iFollowMin;
	iMaxDepth = pGoalChainPos->wChainDepth + iFollowMax;

	bPrevValid = pPrevChainPos && Path_CanClaimChainNode( pPrevChainPos, pSentient );

	if ( pPrevChainPos && pPrevChainPos->wChainId == wChainId ) {
		if ( bPrevValid && pPrevChainPos->wChainDepth == iMaxDepth ) {
			return pPrevChainPos;
		}

		if ( pPrevChainPos->wChainDepth < iMaxDepth ) {
			node = Path_ChooseSubsequentChainNode_r( iMinDepth, iMaxDepth, pPrevChainPos, pSentient );
			if ( node ) {
				return node;
			}
			node = Path_ChooseAnyChainNodeIfDeadEnd( iMinDepth, iMaxDepth, pPrevChainPos, pSentient );
			if ( node ) {
				return node;
			}
			if ( bPrevValid && pPrevChainPos->wChainDepth >= iMinDepth ) {
				return pPrevChainPos;
			}
		}

		if ( !iChainFallback ) {
			return pPrevChainPos;
		}

		if ( pPrevChainPos->wChainDepth >= iMinDepth ) {
			node = Path_ChoosePreviousChainNode( iMinDepth, iMaxDepth, pPrevChainPos, pSentient );
			if ( node ) {
				return node;
			}
		}
	}

	if ( iFollowMax > 0 ) {
		node = Path_ChooseSubsequentChainNode_r( iMinDepth, iMaxDepth, pGoalChainPos, pSentient );
		if ( node ) {
			return node;
		}
	}

	if ( iFollowMin <= 0 ) {
		node = Path_ChoosePreviousChainNode( iMinDepth, iMaxDepth, pGoalChainPos, pSentient );
		if ( node ) {
			return node;
		}
	}

	// back to the root of the chain
	while ( pGoalChainPos->wChainParent >= 0 ) {
		pGoalChainPos = &g_path.nodes[pGoalChainPos->wChainParent];
	}

	if ( pGoalChainPos->wChainDepth < iMaxDepth ) {
		node = Path_ChooseSubsequentChainNode_r( iMinDepth, iMaxDepth, pGoalChainPos, pSentient );
		if ( node ) {
			return node;
		}
	}

	if ( bPrevValid && pPrevChainPos->wChainId == wChainId ) {
		return pPrevChainPos;
	}

	node = Path_ChooseDesperationChainNode( iMinDepth, iMaxDepth, pGoalChainPos, pSentient );
	if ( node ) {
		return node;
	}
	if ( !pSentient->pDesiredChainPos ) {
		return Path_ChooseDesperationNewChainNode( iMinDepth, iMaxDepth, pGoalChainPos, pSentient );
	}
	return NULL;
}

/*
=================
Path_AttachSentientToChainNode

A friendly chain trigger moves the sentient to the chain node it targets
=================
*/
void Path_AttachSentientToChainNode( sentient_t *pSentient, unsigned short targetname ) {
	int i;

	if ( !g_spawnai.integer ) {
		return;
	}
	if ( pSentient->pActualChainPos && pSentient->pActualChainPos->targetname == targetname ) {
		return;
	}

	for ( i = 0; i < g_path.chainNodeCount; i++ ) {
		if ( g_path.nodes[i].targetname == targetname ) {
			pSentient->pActualChainPos = &g_path.nodes[i];
			return;
		}
	}

	for ( ; i < g_path.nodeCount; i++ ) {
		if ( g_path.nodes[i].targetname == targetname ) {
			G_Error( "Node '%s' is not part of a friendly chain\n", SL_ConvertToString( targetname ) );
		}
	}
	G_Error( "Friendly chain node '%s' does not exist\n", SL_ConvertToString( targetname ) );
}

/*
=================
Path_FirstNode
=================
*/
pathnode_t *Path_FirstNode( int typeFlags ) {
	int i;

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		if ( ( 1 << g_path.nodes[i].type ) & typeFlags ) {
			return &g_path.nodes[i];
		}
	}
	return NULL;
}

/*
=================
Path_NextNode
=================
*/
pathnode_t *Path_NextNode( pathnode_t *prevNode, int typeFlags ) {
	int i;

	for ( i = prevNode - g_path.nodes + 1; i < g_path.nodeCount; i++ ) {
		if ( ( 1 << g_path.nodes[i].type ) & typeFlags ) {
			return &g_path.nodes[i];
		}
	}
	return NULL;
}

/*
=================
Path_ChooseNodeWithField

A random node of the types whose string field at fieldofs is value and that
claimer can claim
=================
*/
pathnode_t *Path_ChooseNodeWithField( sentient_t *claimer, int typeFlags, int fieldofs, unsigned short value ) {
	pathnode_t *node;
	pathnode_t *pBestNode;
	int iCount;

	pBestNode = NULL;
	iCount = 0;
	for ( node = Path_FirstNode( typeFlags ); node; node = Path_NextNode( node, typeFlags ) ) {
		if ( *(unsigned short *)( (byte *)node + fieldofs ) != value ) {
			continue;
		}
		if ( claimer && node->pOwner != claimer
			 && ( level.time <= node->iValidTime[claimer->eTeam - 1] || level.time <= node->iFreeTime ) ) {
			continue;
		}
		if ( ++iCount * rand() <= RAND_MAX ) {
			pBestNode = node;
		}
	}
	return pBestNode;
}

/*
=================
Path_CanClaimNodeInternal
=================
*/
qboolean Path_CanClaimNodeInternal( const pathnode_t *node, sentient_t *claimer, int bCheckValid ) {
	if ( node->pOwner == claimer ) {
		return qtrue;
	}
	if ( bCheckValid && level.time <= node->iValidTime[claimer->eTeam - 1] ) {
		return qfalse;
	}
	if ( level.time > node->iFreeTime ) {
		return qtrue;
	}
	return qfalse;
}

/*
=================
Path_CanClaimChainNode

Also no other friendly may want the node
=================
*/
qboolean Path_CanClaimChainNode( pathnode_t *node, sentient_t *claimer ) {
	sentient_t *pSentient;

	if ( node->pOwner == claimer || level.time > node->iFreeTime ) {
		for ( pSentient = Sentient_FirstSentient( 1 << TEAM_ALLIES ); pSentient;
			  pSentient = Sentient_NextSentient( pSentient, 1 << TEAM_ALLIES ) ) {
			if ( pSentient != claimer && pSentient->pDesiredChainPos == node ) {
				break;
			}
		}
		if ( !pSentient ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
=================
Path_CanClaimNode
=================
*/
qboolean Path_CanClaimNode( pathnode_t *node, sentient_t *claimer ) {
	return Path_CanClaimNodeInternal( node, claimer, qtrue );
}

/*
=================
Path_ClaimNode

The nodes at the same position are held too
=================
*/
void Path_ClaimNode( pathnode_t *node, sentient_t *claimer ) {
	pathnode_t *overlap;

	node->pOwner = claimer;
	node->iFreeTime = 0x7fffffff;
	if ( node->wOverlapNode[0] >= 0 ) {
		overlap = &g_path.nodes[node->wOverlapNode[0]];
		overlap->wOverlapCount++;
		overlap->pOwner = NULL;
		overlap->iFreeTime = 0x7fffffff;
		if ( node->wOverlapNode[1] >= 0 ) {
			overlap = &g_path.nodes[node->wOverlapNode[1]];
			overlap->wOverlapCount++;
			overlap->pOwner = NULL;
			overlap->iFreeTime = 0x7fffffff;
		}
	}
}

/*
=================
Path_RevokeClaim
=================
*/
void Path_RevokeClaim( pathnode_t *node, sentient_t *claimer ) {
	if ( node->pOwner && node->pOwner != claimer && node->iFreeTime == 0x7fffffff ) {
		Actor_NodeClaimRevoked( node->pOwner->ent->actor );
	}
}

/*
=================
Path_ForceClaimNode
=================
*/
void Path_ForceClaimNode( pathnode_t *node, sentient_t *claimer ) {
	Path_RevokeClaim( node, claimer );
	if ( node->wOverlapNode[0] >= 0 ) {
		Path_RevokeClaim( &g_path.nodes[node->wOverlapNode[0]], claimer );
		if ( node->wOverlapNode[1] >= 0 ) {
			Path_RevokeClaim( &g_path.nodes[node->wOverlapNode[1]], claimer );
		}
	}

	node->pOwner = claimer;
	node->iFreeTime = 0x7fffffff;
	if ( node->wOverlapNode[0] >= 0 ) {
		g_path.nodes[node->wOverlapNode[0]].pOwner = NULL;
		g_path.nodes[node->wOverlapNode[0]].iFreeTime = 0x7fffffff;
		g_path.nodes[node->wOverlapNode[0]].wOverlapCount++;
		if ( node->wOverlapNode[1] >= 0 ) {
			g_path.nodes[node->wOverlapNode[1]].pOwner = NULL;
			g_path.nodes[node->wOverlapNode[1]].iFreeTime = 0x7fffffff;
			g_path.nodes[node->wOverlapNode[1]].wOverlapCount++;
		}
	}
}

/*
=================
Path_RelinquishNodePermanently
=================
*/
void Path_RelinquishNodePermanently( pathnode_t *node, sentient_t *claimer ) {
	pathnode_t *overlap;

	node->pOwner = NULL;
	node->iFreeTime = 0;
	if ( node->wOverlapNode[0] >= 0 ) {
		overlap = &g_path.nodes[node->wOverlapNode[0]];
		if ( !--overlap->wOverlapCount ) {
			overlap->iFreeTime = 0;
		}
		if ( node->wOverlapNode[1] >= 0 ) {
			overlap = &g_path.nodes[node->wOverlapNode[1]];
			if ( !--overlap->wOverlapCount ) {
				overlap->iFreeTime = 0;
			}
		}
	}
}

/*
=================
Path_RelinquishNodeTemporarily

The claimer keeps the node a while
=================
*/
void Path_RelinquishNodeTemporarily( pathnode_t *node, sentient_t *claimer ) {
	pathnode_t *overlap;

	node->iFreeTime = level.time + NODE_INVALID_TIME;
	if ( node->wOverlapNode[0] >= 0 ) {
		overlap = &g_path.nodes[node->wOverlapNode[0]];
		if ( !--overlap->wOverlapCount ) {
			overlap->pOwner = node->pOwner;
			overlap->iFreeTime = node->iFreeTime;
		}
		if ( node->wOverlapNode[1] >= 0 ) {
			overlap = &g_path.nodes[node->wOverlapNode[1]];
			if ( !--overlap->wOverlapCount ) {
				overlap->pOwner = node->pOwner;
				overlap->iFreeTime = node->iFreeTime;
			}
		}
	}
}

/*
=================
Path_MarkNodeInvalid

eTeam may not claim the node for a while
=================
*/
void Path_MarkNodeInvalid( pathnode_t *node, team_t eTeam ) {
	pathnode_t *overlap;

	if ( node->pOwner && node->pOwner->eTeam == eTeam ) {
		node->pOwner = NULL;
	}
	node->iValidTime[eTeam - 1] = level.time + NODE_INVALID_TIME;
	if ( node->wOverlapCount ) {
		return;
	}

	node->iFreeTime = 0;
	if ( node->wOverlapNode[0] >= 0 ) {
		overlap = &g_path.nodes[node->wOverlapNode[0]];
		if ( !overlap->wOverlapCount && overlap->iFreeTime < 0x7fffffff ) {
			if ( overlap->pOwner && overlap->pOwner->eTeam == eTeam ) {
				overlap->pOwner = NULL;
			}
			overlap->iFreeTime = 0;
		}
		if ( node->wOverlapNode[1] >= 0 ) {
			overlap = &g_path.nodes[node->wOverlapNode[1]];
			if ( !overlap->wOverlapCount && overlap->iFreeTime < 0x7fffffff ) {
				if ( overlap->pOwner && overlap->pOwner->eTeam == eTeam ) {
					overlap->pOwner = NULL;
				}
				overlap->iFreeTime = 0;
			}
		}
	}
}

/*
=================
Path_MarkNodeValid
=================
*/
void Path_MarkNodeValid( pathnode_t *node, team_t eTeam ) {
	node->iValidTime[eTeam - 1] = 0;
}

/*
=================
Path_MarkNodeUnsafe
=================
*/
void Path_MarkNodeUnsafe( pathnode_t *node, team_t eTeam ) {
	node->dangerousNodeTime[eTeam - 1] = level.time + NODE_INVALID_TIME;
}

/*
=================
Path_IsNodeUnsafe
=================
*/
qboolean Path_IsNodeUnsafe( pathnode_t *node, team_t eTeam ) {
	return node->dangerousNodeTime[eTeam - 1] > level.time;
}

/*
=================
Path_DissociateSentient
=================
*/
void Path_DissociateSentient( sentient_t *sentient ) {
	int i;

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		if ( g_path.nodes[i].pOwner == sentient ) {
			g_path.nodes[i].pOwner = NULL;
		}
	}
}

/*
=================
Path_AllowedStancesForNode
=================
*/
int Path_AllowedStancesForNode( pathnode_t *node ) {
	int stances;

	stances = STANCE_ANY;
	if ( node->spawnflags & PNF_DONTSTAND ) {
		stances &= ~STANCE_STAND;
	}
	if ( node->spawnflags & PNF_DONTCROUCH ) {
		stances &= ~STANCE_CROUCH;
	}
	if ( node->spawnflags & PNF_DONTPRONE ) {
		stances &= ~STANCE_PRONE;
	}
	return stances;
}

/*
=================
Path_NextNodeOfType

The next node of the named type, -1 for none
=================
*/
int Path_NextNodeOfType( int startNode, const char *type ) {
	int i;

	for ( i = startNode; i < g_path.nodeCount; i++ ) {
		if ( !Q_stricmp( type, nodeStringTable[g_path.nodes[i].type] ) ) {
			return i;
		}
	}
	return -1;
}

/*
=================
Path_NodePosition
=================
*/
void Path_NodePosition( int node, float *out ) {
	if ( node < 0 || node >= g_path.nodeCount ) {
		VectorClear( out );
		return;
	}
	VectorCopy( g_path.nodes[node].vOrigin, out );
}

/*
=================
Path_NodeAngles
=================
*/
void Path_NodeAngles( int node, float *out ) {
	if ( node < 0 || node >= g_path.nodeCount ) {
		VectorClear( out );
		return;
	}
	VectorClear( out );
	out[YAW] = g_path.nodes[node].fAngle;
}

/*
=================
Path_SaveIndex

0 for none
=================
*/
int Path_SaveIndex( const pathnode_t *node ) {
	if ( !node ) {
		return 0;
	}
	return node + 1 - g_path.nodes;
}

/*
=================
Path_LoadNode
=================
*/
pathnode_t *Path_LoadNode( int index ) {
	if ( index > g_path.nodeCount || index < 0 ) {
		G_Error( "Path_LoadNode: node out of range (%i)", index );
	}
	if ( !index ) {
		return NULL;
	}
	return &g_path.nodes[index - 1];
}

/*
=================
Path_DisconnectPath

The connected links are the first wLinkCount ones
=================
*/
void Path_DisconnectPath( pathnode_t *node, pathlink_t *link ) {
	pathlink_t temp;

	link->disconnectCount++;
	if ( !link->disconnectCount ) {
		Scr_Error( "too many disconnects on a single path link (overflow on disconnect count)" );
	}
	if ( link->disconnectCount > 1 ) {
		return;
	}

	node->wLinkCount--;
	temp = *link;
	*link = node->Links[node->wLinkCount];
	node->Links[node->wLinkCount] = temp;
}

/*
=================
Path_ConnectPath
=================
*/
void Path_ConnectPath( pathnode_t *node, pathlink_t *link ) {
	pathlink_t temp;

	link->disconnectCount--;
	if ( link->disconnectCount ) {
		return;
	}

	temp = *link;
	*link = node->Links[node->wLinkCount];
	node->Links[node->wLinkCount] = temp;
	node->wLinkCount++;
}

/*
=================
Path_ConnectPath
=================
*/
void Path_ConnectPath( pathnode_t *node, int nodeNum ) {
	int i;
	pathlink_t *link;

	for ( i = node->wLinkCount; i < node->totalLinkCount; i++ ) {
		link = &node->Links[i];
		if ( link->nodeNum == nodeNum ) {
			Path_ConnectPath( node, link );
			return;
		}
	}
}

/*
=================
Path_DisconnectPath

Records the link in the entity's list, to connect it again
=================
*/
void Path_DisconnectPath( gentity_t *ent, pathnode_t *node, pathlink_t *link ) {
	pathlinkinfo_t *info;
	unsigned short index;

	index = level.pathLinkInfoArray[0].next;
	if ( !index ) {
		Com_Error( ERR_DROP, "\x15Max number of disconnected paths exceeded" );
	}
	info = &level.pathLinkInfoArray[index];
	level.pathLinkInfoArray[0].next = info->next;
	level.pathLinkInfoArray[info->next].prev = 0;

	info->from = node - g_path.nodes;
	info->to = link->nodeNum;
	if ( !ent_pathLinkInfo( ent ) ) {
		ent_pathLinkInfo( ent ) = index;
		info->next = index;
		info->prev = index;
	} else {
		info->prev = ent_pathLinkInfo( ent );
		info->next = level.pathLinkInfoArray[ent_pathLinkInfo( ent )].next;
		level.pathLinkInfoArray[info->next].prev = index;
		level.pathLinkInfoArray[info->prev].next = index;
	}

	Path_DisconnectPath( node, link );
}

/*
=================
Path_ConnectPathsForEntity
=================
*/
void Path_ConnectPathsForEntity( gentity_t *ent ) {
	unsigned short index;
	unsigned short swap;
	pathlinkinfo_t *info;

	ent->flags |= FL_PATHS_CONNECTED;
	index = ent_pathLinkInfo( ent );
	if ( !index ) {
		return;
	}
	ent_pathLinkInfo( ent ) = 0;

	// give the entity's records back to the free list
	level.pathLinkInfoArray[level.pathLinkInfoArray[index].prev].next = 0;
	level.pathLinkInfoArray[level.pathLinkInfoArray[0].prev].next = index;
	swap = level.pathLinkInfoArray[0].prev;
	level.pathLinkInfoArray[0].prev = level.pathLinkInfoArray[index].prev;
	level.pathLinkInfoArray[index].prev = swap;

	for ( ; index; index = level.pathLinkInfoArray[index].next ) {
		info = &level.pathLinkInfoArray[index];
		Path_ConnectPath( &g_path.nodes[info->from], info->to );
	}
}

/*
=================
Path_DisconnectPathsForEntity

Disconnects the links the entity blocks
=================
*/
static const vec3_t mins = { -15, -15, 18 };
static const vec3_t maxs = { 15, 15, 72 };

void Path_DisconnectPathsForEntity( gentity_t *ent ) {
	int entnum;
	int i;
	int j;
	pathnode_t *node;
	pathlink_t *link;
	pathnode_t *other;
	vec3_t vOrigin;

	Path_ConnectPathsForEntity( ent );

	entnum = ent->s.number;
	ent->flags &= ~FL_PATHS_CONNECTED;
	ent_pathDisconnectTime( ent ) = level.time;

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		VectorCopy( node->vOrigin, vOrigin );
		for ( j = node->totalLinkCount - 1; j >= 0; j-- ) {
			link = &node->Links[j];
			other = &g_path.nodes[link->nodeNum];
			if ( trap_SightTraceToEntity( vOrigin, mins, maxs, other->vOrigin, entnum, MASK_ACTOR ) ) {
				Path_DisconnectPath( ent, node, link );
			}
		}
	}
}

/*
=================
Path_UpdateBadPlaceCountForLink
=================
*/
static void Path_UpdateBadPlaceCountForLink( pathlink_t *link, int teamflags, int delta ) {
	unsigned int i;
	int count;

	for ( i = 0; i < sizeof( link->ubBadPlaceCount ); i++ ) {
		if ( !( ( 1 << i ) & teamflags ) ) {
			continue;
		}
		count = link->ubBadPlaceCount[i] + delta;
		if ( count < 0 ) {
			Scr_Error( "Bad place underflow -- negative count" );
		} else if ( count > 255 ) {
			Scr_Error( "Bad place overflow -- count exceeds 255" );
		}
		link->ubBadPlaceCount[i] = count;
	}
}

/*
=================
Path_UpdateArcBadPlaceCount

Adds delta to the bad place counts of the links that cross the arc: a slice
of the cylinder between the directions angle0 and angle1
=================
*/
void Path_UpdateArcBadPlaceCount( badplace_parms_t *parms, int teamflags, int delta ) {
	vec3_t vNormal0;
	vec3_t vNormal1;
	vec3_t vMidDir;
	vec3_t vCentroid;
	vec3_t vDelta;
	vec3_t vOtherDelta;
	vec3_t vLinkDelta;
	float fArc;
	int bConvex;
	float fScale;
	float fCentroidDist;
	float fRadiusSqrd;
	float fHalfHeightSqrd;
	float fMaxDistSqrd;
	float fMaxHeightSqrd;
	float fDistSqrd;
	float fHeightSqrd;
	float fCentroidDistSqrd;
	float fOtherDistSqrd;
	float fNegHalfHeight;
	float fB;
	float fA;
	float fC;
	float fDisc;
	float fRoot;
	float t0;
	float t1;
	float z0;
	float z1;
	float d00;
	float d01;
	float d10;
	float d11;
	int i;
	int j;
	pathnode_t *node;
	pathnode_t *other;
	pathlink_t *link;

	// the planes of the arc's sides face inwards
	YawVectors( parms->angle0, NULL, vNormal0 );
	YawVectors( parms->angle1, NULL, vNormal1 );
	vNormal0[0] = -vNormal0[0];
	vNormal0[1] = -vNormal0[1];
	vNormal0[2] = vNormal0[0] * parms->origin[0] + vNormal0[1] * parms->origin[1];
	vNormal1[2] = vNormal1[0] * parms->origin[0] + vNormal1[1] * parms->origin[1];

	fArc = parms->angle1 - parms->angle0;
	if ( fArc < 0 ) {
		fArc += 360;
	}
	bConvex = fArc < 180;

	// the centroid of the arc
	YawVectors( fArc * 0.5f + parms->angle0, vMidDir, NULL );
	fScale = sin( fArc * ( M_PI / 360 ) ) / fArc * ( 240.0 / M_PI );
	fCentroidDist = fScale * parms->radius;
	vCentroid[0] = vMidDir[0] * fCentroidDist + parms->origin[0];
	vCentroid[1] = vMidDir[1] * fCentroidDist + parms->origin[1];

	fRadiusSqrd = parms->radius * parms->radius;
	fHalfHeightSqrd = parms->halfheight * parms->halfheight;
	fMaxDistSqrd = ( parms->radius + 256 ) * ( parms->radius + 256 );
	fMaxHeightSqrd = ( parms->halfheight + 128 ) * ( parms->halfheight + 128 );

	for ( i = 0; i < g_path.nodeCount; i++ ) {
		node = &g_path.nodes[i];
		VectorSubtract( node->vOrigin, parms->origin, vDelta );
		fDistSqrd = vDelta[0] * vDelta[0] + vDelta[1] * vDelta[1];
		if ( fDistSqrd >= fMaxDistSqrd ) {
			continue;
		}
		fHeightSqrd = vDelta[2] * vDelta[2];
		if ( fHeightSqrd >= fMaxHeightSqrd ) {
			continue;
		}

		fCentroidDistSqrd = VectorDistanceSquared2D( node->vOrigin, vCentroid );

		for ( j = 0; j < node->totalLinkCount; j++ ) {
			link = &node->Links[j];
			other = &g_path.nodes[link->nodeNum];
			VectorSubtract( other->vOrigin, parms->origin, vOtherDelta );
			fOtherDistSqrd = vOtherDelta[0] * vOtherDelta[0] + vOtherDelta[1] * vOtherDelta[1];

			// each link once, from the node nearer the centroid
			if ( VectorDistanceSquared2D( other->vOrigin, vCentroid ) > fCentroidDistSqrd ) {
				continue;
			}

			// above or below the cylinder
			if ( vDelta[2] >= parms->halfheight ) {
				if ( vOtherDelta[2] >= parms->halfheight ) {
					continue;
				}
			} else {
				fNegHalfHeight = -parms->halfheight;
				if ( vDelta[2] <= fNegHalfHeight && vOtherDelta[2] <= fNegHalfHeight ) {
					continue;
				}
			}

			// both ends outside the circle: the segment must cross it within the height
			if ( fDistSqrd > fRadiusSqrd && fOtherDistSqrd > fRadiusSqrd ) {
				VectorSubtract( other->vOrigin, node->vOrigin, vLinkDelta );
				fB = -( vLinkDelta[0] * vDelta[0] + vLinkDelta[1] * vDelta[1] );
				if ( fB <= 0 ) {
					continue;
				}
				fA = vLinkDelta[0] * vLinkDelta[0] + vLinkDelta[1] * vLinkDelta[1];
				fC = fDistSqrd - fRadiusSqrd;
				fDisc = fB * fB - fC * fA;
				if ( fDisc <= 0 ) {
					continue;
				}
				fRoot = sqrt( fDisc );
				t0 = ( fB - fRoot ) / fA;
				if ( t0 >= 1 ) {
					continue;
				}
				z0 = t0 * vLinkDelta[2] + vDelta[2];
				if ( z0 * z0 > fHalfHeightSqrd ) {
					t1 = ( fRoot + fB ) / fA;
					if ( t1 >= 1 ) {
						continue;
					}
					z1 = t1 * vLinkDelta[2] + vDelta[2];
					if ( z1 * z1 > fHalfHeightSqrd && z1 * z0 >= 0 ) {
						continue;
					}
				}
			}

			// outside the slice
			if ( parms->angle0 != 0 || parms->angle1 != 360 ) {
				d00 = vNormal0[0] * node->vOrigin[0] + vNormal0[1] * node->vOrigin[1] - vNormal0[2];
				d10 = vNormal1[0] * node->vOrigin[0] + vNormal1[1] * node->vOrigin[1] - vNormal1[2];
				d01 = vNormal0[0] * other->vOrigin[0] + vNormal0[1] * other->vOrigin[1] - vNormal0[2];
				d11 = vNormal1[0] * other->vOrigin[0] + vNormal1[1] * other->vOrigin[1] - vNormal1[2];
				if ( bConvex ) {
					if ( d00 < 0 && d01 < 0 ) {
						continue;
					}
					if ( d10 < 0 && d11 < 0 ) {
						continue;
					}
				} else {
					if ( d00 < 0 && d01 < 0 && d10 < 0 && d11 < 0 ) {
						continue;
					}
				}
			}

			Path_UpdateBadPlaceCountForLink( link, teamflags, delta );
		}
	}
}
