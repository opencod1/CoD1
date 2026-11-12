// pathnode.h -- the path node network the actors move on, the links between
// nodes, actor paths and bad places

#ifndef __PATHNODE_H__
#define __PATHNODE_H__

#define PATH_MAX_NODES              2048
#define PATH_MAX_POINTS             32      // points in an actor path
#define PATH_MAX_TOTAL_LINKS        0x20000

// pathnode spawnflags
#define PNF_DONTLINK                0x0001  // linked to no other node
#define PNF_NOTCHAIN                0x0002  // not part of a friendly chain
#define PNF_DONTSTAND               0x0004
#define PNF_DONTCROUCH              0x0008
#define PNF_DONTPRONE               0x0010
#define PNF_ANGLEVALID              0x8000  // "angles" was given

// what blocks an actor
#define MASK_ACTORSOLID             0x00820011

struct sentient_s;
struct actor_s;

// node types; the names are the "type" pathnode property
typedef enum nodeType {
	NODE_BADNODE,
	NODE_PATHNODE,
	NODE_COVER_STAND,
	NODE_COVER_CROUCH,
	NODE_COVER_PRONE,
	NODE_COVER_RIGHT,
	NODE_COVER_LEFT,
	NODE_COVER_WIDE_RIGHT,
	NODE_COVER_WIDE_LEFT,
	NODE_CONCEALMENT_STAND,
	NODE_CONCEALMENT_CROUCH,
	NODE_CONCEALMENT_PRONE,
	NODE_STACK,
	NODE_REACQUIRE,
	NODE_BALCONY,
	NODE_SCRIPTED,
	NODE_NEGOTIATION_BEGIN,
	NODE_NEGOTIATION_END,

	NODE_NUMTYPES
} nodeType;

// a link from one node to another
typedef struct pathlink_s {
	unsigned short nodeNum;         // the node linked to
	byte disconnectCount;           // > 0 while an entity blocks the link
	byte negotiationLink;           // the link starts an obstacle negotiation
	byte ubBadPlaceCount[4];        // per team: bad places over the link
	float fDist;
} pathlink_t;

#define PATH_VERSION                7       // of the saved path lump
#define PATH_MAX_LINK_INFOS         2048    // links the entities can disconnect at once

// a link an entity disconnected; the records of one entity form a circular
// list, record 0 heads the list of the free records
typedef struct pathlinkinfo_s {
	unsigned short from;            // the node the link leaves
	unsigned short to;              // the node it reaches
	unsigned short prev;
	unsigned short next;
} pathlinkinfo_t;

typedef struct pathnode_s {
	// claims and per-team state
	struct sentient_s *pOwner;      // the sentient that claimed the node
	int iFreeTime;                  // the claim lapses at this time; 0x7fffffff while held
	int iValidTime[3];              // per team (TEAM_AXIS..): invalid until this time
	int dangerousNodeTime[3];       // per team: unsafe until this time
	short wLinkCount;               // connected links, the first of Links
	short wOverlapCount;            // claims through an overlapping node
	nodeType type;
	unsigned short nodenum;         // index in the spawn order
	unsigned short spawnflags;
	unsigned short targetname;
	unsigned short script_noteworthy;
	unsigned short target;
	unsigned short animscript;
	int animscriptfunc;             // the negotiation script's function handle
	vec3_t vOrigin;
	float fAngle;
	float fRadius;
	short wOverlapNode[2];          // nodes at the same position
	short wChainId;                 // friendly chain
	short wChainDepth;
	short wChainParent;
	short totalLinkCount;           // links, connected or not
	pathlink_t *Links;

	// path search
	int iSearchFrame;
	struct pathnode_s *pNextOpen;
	struct pathnode_s *pPrevOpen;
	struct pathnode_s *pParent;
	float fCost;
	float fHeuristic;
} pathnode_t;

// the node bsp Path_NodesInCylinder walks
typedef struct pathnode_tree_nodes_s {
	pathnode_t **nodes;
	int nodeCount;
} pathnode_tree_nodes_t;

typedef struct pathnode_tree_s {
	int axis;                       // < 0 for a leaf
	float dist;
	union {
		struct pathnode_tree_s *child[2];
		pathnode_tree_nodes_t s;
	} u;
} pathnode_tree_t;

// a node found by Path_NodesInCylinder, with its 2D distance squared
typedef struct pathsort_s {
	pathnode_t *node;
	float metric;
} pathsort_t;

// one point of an actor path
typedef struct pathpoint_s {
	vec3_t vOrigPoint;
	float fDir2D[2];
	float fOrigLength;
	int iNodeNum;
} pathpoint_t;

typedef struct path_s {
	pathpoint_t pts[PATH_MAX_POINTS];
	short wPathLen;
	short wOrigPathLen;
	short wDodgeCount;
	short wNegotiationStartNode;
	short lookaheadNextNode;
	short wDodgeEntity;
	vec3_t vFinalGoal;
	vec3_t lookaheadDir;
	float forwardLookaheadDir2D[2];
	float fLookaheadDist;
	float fLookaheadAmount;
	float fLookaheadDistToNextNode;
	int flags;                      // PF_*
	int iPathTime;                  // level.time the path was generated
	team_t eTeam;                   // the bad places it avoids
	float fCurrLength;
	vec3_t vCurrPoint;
	int iPathEndTime;               // Actor_PathEndActions eases into the end until this time
} path_t;

// path_t flags
#define PF_COMPLETE_LOOKAHEAD       0x01    // the lookahead reaches the end of the path
#define PF_LOOKAHEAD_GROWING        0x02    // the last prediction trace succeeded
#define PF_TRUNCATED                0x04    // the path was longer than PATH_MAX_POINTS
#define PF_ALLOW_NEGOTIATION        0x10
#define PF_LOST                     0x20    // the actor strayed too far from the path
#define PF_ATTEMPTED_COMPLETE_LOOKAHEAD 0x40
#define PF_KEEP_LOOKAHEAD           0x80

// Path_BeginTrim / Path_TrimToSeePoint state
typedef struct path_trim_s {
	int iIndex;
	int iDelta;
} path_trim_t;

#define PATH_MAX_BADPLACES          32

// bad place types
#define BADPLACE_FREE               0
#define BADPLACE_ARC                1

typedef struct badplace_parms_s {
	vec3_t origin;
	float radius;
	float halfheight;
	float angle0;                   // the arc, in degrees: 0 .. 360 for a cylinder
	float angle1;
} badplace_parms_t;

typedef struct badplace_s {
	int endtime;                    // 0x7fffffff for a named place without duration
	unsigned short name;            // const string, 0 when free
	byte type;                      // BADPLACE_*
	byte teamflags;                 // 1 << team
	badplace_parms_t parms;
} badplace_t;

extern badplace_t g_badplaces[PATH_MAX_BADPLACES];

// the node network
typedef struct pathData_s {
	int nodeCount;
	int chainNodeCount;             // the chain nodes are sorted first
	pathnode_t nodes[PATH_MAX_NODES];
	unsigned short nodeIndexForNodenum[PATH_MAX_NODES]; // nodes[] index of a script node number
	pathnode_t **treeNodes;         // the nodes in the order of the leaves
	pathnode_tree_t *nodeTree;
} pathData_t;

extern pathData_t g_path;
extern const char *nodeStringTable[NODE_NUMTYPES];

//
// pathnode.cpp
//
void        Path_Init( void );
void        Path_Shutdown( void );
int         Path_NodeCount( void );
pathnode_t  *Path_ConvertIndexToNode( int index );
int         Path_ConvertNodeToIndex( const pathnode_t *node );
void        Path_InitPaths( void );
qboolean    Path_LoadPaths( void );
void        Path_SavePaths( void );
void        Path_ConnectPaths( void );
void        Path_AutoDisconnectPaths( void );
void        Path_BuildChains( void );
void        Path_DrawDebug( void );
int         Path_NodesInCylinder( const vec3_t origin, float maxDist, float maxHeight,
								  pathsort_t *nodes, int maxNodes, int typeFlags );
pathnode_t  *Path_NearestNode( const vec3_t vOrigin, pathsort_t *nodes, int maxNodes, int typeFlags,
							   float fMaxDist, int *returnCount );
pathnode_t  *Path_NearestNodeNotCrossPlanes( const vec3_t vOrigin, pathsort_t *nodes, int maxNodes, int typeFlags,
											 float fMaxDist, const float ( *vNormal )[2], const float *fDist,
											 int iPlaneCount, int *returnCount );
pathnode_t  *Path_FindChainPos( const vec3_t vOrigin, pathnode_t *pPrevChainPos );
pathnode_t  *Path_ChooseChainPos( pathnode_t *pGoalChainPos, int iFollowMin, int iFollowMax,
								  pathnode_t *pPrevChainPos, struct sentient_s *pSentient, int iChainFallback );
void        Path_DrawDebugNode( const pathnode_t *node );
int         Path_NodesVisible( const pathnode_t *node0, const pathnode_t *node1 );
qboolean    Path_NodeNumsVisible( int nodeNum0, int nodeNum1 );
qboolean    Path_ExpandedNodeNumsVisible( int nodeNum0, int nodeNum1 );
qboolean    Path_IsBadPlaceLink( int fromNodeNum, int toNodeNum, team_t eTeam );
pathnode_t  *Path_FirstNode( int typeFlags );
pathnode_t  *Path_NextNode( pathnode_t *prevNode, int typeFlags );
qboolean    Path_CanClaimNode( pathnode_t *node, struct sentient_s *claimer );
qboolean    Path_CanClaimChainNode( pathnode_t *node, struct sentient_s *claimer );
void        Path_ClaimNode( pathnode_t *node, struct sentient_s *claimer );
void        Path_ForceClaimNode( pathnode_t *node, struct sentient_s *claimer );
void        Path_RelinquishNodePermanently( pathnode_t *node, struct sentient_s *claimer );
void        Path_RelinquishNodeTemporarily( pathnode_t *node, struct sentient_s *claimer );
void        Path_MarkNodeInvalid( pathnode_t *node, team_t eTeam );
void        Path_MarkNodeValid( pathnode_t *node, team_t eTeam );
void        Path_MarkNodeUnsafe( pathnode_t *node, team_t eTeam );
qboolean    Path_IsNodeUnsafe( pathnode_t *node, team_t eTeam );
void        Path_DissociateSentient( struct sentient_s *sentient );
int         Path_AllowedStancesForNode( pathnode_t *node );
int         Path_NextNodeOfType( int startNode, const char *type );
void        Path_NodePosition( int node, float *out );
void        Path_NodeAngles( int node, float *out );
int         Path_SaveIndex( const pathnode_t *node );
pathnode_t  *Path_LoadNode( int index );
void        Path_ConnectPathsForEntity( gentity_t *ent );
void        Path_DisconnectPathsForEntity( gentity_t *ent );
void        Path_AttachSentientToChainNode( struct sentient_s *pSentient, unsigned short targetname );
void        Path_UpdateArcBadPlaceCount( badplace_parms_t *parms, int teamflags, int delta );
void        SP_spawn_node( int type );
void        G_DropPathnodesToFloor( void );
void        G_FreePathnodesScriptInfo( void );
void        GScr_AddFieldsForPathnode( void );
void        GScr_SetDynamicPathnodeField( pathnode_t *node, unsigned short fieldnum );
void        Scr_GetPathnodeField( unsigned int index, unsigned int fieldnum );
void        Scr_SetPathnodeField( unsigned int index, unsigned int fieldnum );
void        Scr_AddPathnode( pathnode_t *node );
pathnode_t  *Scr_GetPathnode( unsigned int index );
void        Scr_GetNode( void );
void        Scr_GetNodeArray( void );
void        Scr_GetAllNodes( void );

#endif  // __PATHNODE_H__
