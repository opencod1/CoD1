// g_public.h -- game module information visible to server

#ifndef __G_PUBLIC_H__
#define __G_PUBLIC_H__

#include "../universal/q_shared.h"

#ifndef QDECL
#define QDECL   __cdecl
#endif

typedef struct entityShared_t {
	qboolean linked;                // qfalse if not in any good cluster

	int svFlags;                    // SVF_NOCLIENT, SVF_BROADCAST, etc
	int singleClient;               // only send to this client when SVF_SINGLECLIENT is set
	int broadcastTime;              // send to all connected clients until this time; -1 = always

	qboolean bmodel;                // if false, assume an explicit mins / maxs bounding box
									// only set by trap_SetBrushModel
	vec3_t mins;
	vec3_t maxs;
	int contents;                   // CONTENTS_TRIGGER, CONTENTS_SOLID, CONTENTS_BODY, etc
									// a non-solid entity should set to 0

	vec3_t absmin;                  // derived from mins/maxs and origin + rotation
	vec3_t absmax;

	// currentOrigin will be used for all collision detection and world linking.
	// it will not necessarily be the same as the trajectory evaluation for the current
	// time, because each entity must be moved one at a time after time is advanced
	// to avoid simultanious collision issues
	vec3_t currentOrigin;
	vec3_t currentAngles;

	// when a trace call is made and passEntityNum != ENTITYNUM_NONE,
	// an ent will be excluded from testing if:
	// ent->s.number == passEntityNum	(don't interact with self)
	// ent->s.ownerNum = passEntityNum	(don't interact with your own missiles)
	// entity[ent->s.ownerNum].ownerNum = passEntityNum	(don't interact with other missiles from owner)
	int ownerNum;
	int eventTime;
} entityShared_t;

// the server looks at a sharedEntity, which is the start of the game's gentity_t structure
typedef struct {
	entityState_t s;                // communicated by server to clients
	entityShared_t r;               // shared by both the server system and game
} sharedEntity_t;

// entity->r.svFlags
// the server does not know how to interpret most of the values
// in entityStates (level eType), so the game must explicitly flag
// special server behaviors
#define SVF_NOCLIENT            0x00000001  // don't send entity to clients, even if it has effects
#define SVF_BROADCAST           0x00000008  // send to all connected clients
#define SVF_USE_CURRENT_ORIGIN  0x00000080  // entity->r.currentOrigin instead of entity->s.origin
											// for link position (missiles and movers)
#define SVF_CAPSULE             0x00000200  // use capsule for collision detection
#define SVF_SINGLECLIENT        0x00000800  // only send to a single client (entityShared_t->singleClient)
#define SVF_NOTSINGLECLIENT     0x00002000  // send entity to everyone but one client
											// (entityShared_t->singleClient)

typedef struct gentity_s gentity_t;

//===============================================================

//
// system traps provided by the main engine
//
typedef enum {
	//============== general Quake services ==================

	G_PRINT,                            // ( const char *string );
	// print message on the local console
	G_ERROR,                            // ( const char *string );
	// abort the game
	G_ERROR_LOCALIZED,
	G_MILLISECONDS,                     // ( void );
	// get current time for profiling reasons
	// this should NOT be used for any game related tasks,
	// because it is not journaled

	// console variable interaction
	G_CVAR_REGISTER,                    // ( vmCvar_t *vmCvar, const char *varName, const char *defaultValue, int flags );
	G_CVAR_UPDATE,                      // ( vmCvar_t *vmCvar );
	G_CVAR_SET,                         // ( const char *var_name, const char *value );
	G_CVAR_VARIABLE_INTEGER_VALUE,      // ( const char *var_name );
	G_CVAR_VARIABLE_VALUE,
	G_CVAR_VARIABLE_STRING_BUFFER,      // ( const char *var_name, char *buffer, int bufsize );
	G_ARGC,                             // ( void );
	// ClientCommand and ServerCommand parameter access
	G_ARGV,                             // ( int n, char *buffer, int bufferLength );
	G_HUNK_ALLOC_INTERNAL,
	G_HUNK_ALLOC_LOW_INTERNAL,
	G_HUNK_ALLOC_ALIGN_INTERNAL,
	G_HUNK_ALLOC_LOW_ALIGN_INTERNAL,
	G_HUNK_ALLOCATE_TEMP_MEMORY_INTERNAL,
	G_HUNK_FREE_TEMP_MEMORY_INTERNAL,
	G_FS_FOPEN_FILE,                    // ( const char *qpath, fileHandle_t *file, fsMode_t mode );
	G_FS_READ,                          // ( void *buffer, int len, fileHandle_t f );
	G_FS_WRITE,                         // ( const void *buffer, int len, fileHandle_t f );
	G_FS_RENAME,
	G_FS_FCLOSE_FILE,                   // ( fileHandle_t f );
	G_SEND_CONSOLE_COMMAND,             // ( int exec_when, const char *text );
	// add commands to the console as if they were typed in
	// for map changing, etc

	//=========== server specific functionality =============

	G_LOCATE_GAME_DATA,                 // ( gentity_t *gEnts, int numGEntities, int sizeofGEntity_t,
	//							playerState_t *clients, int sizeofGameClient );
	// the game needs to let the server system know where and how big the gentities
	// are, so it can look at them directly without going through an interface
	G_GET_GUID,                         // ( int clientNum );
	G_DROP_CLIENT,                      // ( int clientNum, const char *reason );
	// kick a client off the server with a message
	G_SEND_SERVER_COMMAND,              // ( int clientNum, int reliable, const char *command );
	// reliably sends a command string to be interpreted by the given
	// client.  If clientNum is -1, it will be sent to all clients
	G_SET_CONFIGSTRING,                 // ( int num, const char *string );
	// config strings hold all the index strings, and various other information
	// that is reliably communicated to all clients
	// All of the current configstrings are sent to clients when
	// they connect, and changes are sent to all connected clients.
	// All confgstrings are cleared at each level start.
	G_GET_CONFIGSTRING,                 // ( int num, char *buffer, int bufferSize );
	G_GET_CONFIGSTRING_CONST,
	G_IS_LOCAL_CLIENT,                  // ( int clientNum );
	G_GET_CLIENT_PING,                  // ( int clientNum );
	G_GET_USERINFO,                     // ( int num, char *buffer, int bufferSize );
	// userinfo strings are maintained by the server system, so they
	// are persistant across level loads, while all other game visible
	// data is completely reset
	G_SET_USERINFO,                     // ( int num, const char *buffer );
	G_GET_SERVERINFO,                   // ( char *buffer, int bufferSize );
	// the serverinfo info string has all the cvars visible to server browsers
	G_SET_BRUSH_MODEL,                  // ( gentity_t *ent );
	// sets mins and maxs based on the brushmodel name
	G_TRACE,                            // ( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentmask );
	// collision detection against all linked entities
	G_TRACE_CAPSULE,                    // ( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentmask );
	// collision detection using capsule against all linked entities
	G_SIGHT_TRACE,
	G_SIGHT_TRACE_CAPSULE,
	G_SIGHT_TRACE_TO_ENTITY,
	G_CM_BOX_TRACE,
	G_CM_CAPSULE_TRACE,
	G_CM_BOX_SIGHT_TRACE,
	G_CM_CAPSULE_SIGHT_TRACE,
	G_LOCATIONAL_TRACE,
	G_POINT_CONTENTS,                   // ( const vec3_t point, int passEntityNum, int contentmask );
	// point contents against all linked entities
	G_IN_PVS,                           // ( const vec3_t p1, const vec3_t p2 );
	G_IN_PVS_IGNORE_PORTALS,            // ( const vec3_t p1, const vec3_t p2 );
	G_IN_SNAPSHOT,
	G_ADJUST_AREA_PORTAL_STATE,         // ( gentity_t *ent, qboolean open );
	G_AREAS_CONNECTED,                  // ( int area1, int area2 );
	G_LINKENTITY,                       // ( gentity_t *ent );
	// an entity will never be sent to a client or used for collision
	// if it is not passed to linkentity.  If the size, position, or
	// solidity changes, it must be relinked.
	G_UNLINKENTITY,                     // ( gentity_t *ent );
	// call before removing an interactive entity
	G_ENTITIES_IN_BOX,                  // ( const vec3_t mins, const vec3_t maxs, int *list, int maxcount, int contentmask );
	// EntitiesInBox will return brush models based on their bounding box,
	// so exact determination must still be done with EntityContact
	G_ENTITY_CONTACT,                   // ( const vec3_t mins, const vec3_t maxs, const gentity_t *ent );
	// perform an exact check against inline brush models of non-square shape
	G_GET_USERCMD,                      // ( int clientNum, usercmd_t *cmd )
	G_GET_ENTITY_TOKEN,                 // qboolean ( char *buffer, int bufferSize )
	// Retrieves the next string token from the entity spawn text, returning
	// false when all tokens have been parsed.
	// This should only be done at GAME_INIT time.
	G_FS_GETFILELIST,
	G_MAP_EXISTS,                       // ( const char *mapname );
	G_REAL_TIME,
	G_SNAPVECTOR,
	G_ENTITY_CONTACT_CAPSULE,           // ( const vec3_t mins, const vec3_t maxs, const gentity_t *ent );
	// perform an exact check against inline brush models of non-square shape
	G_SOUND_ALIAS_STRING,
	G_PICK_SOUND_ALIAS,
	G_SOUND_ALIAS_INDEX,
	G_SURFACE_TYPE_FROM_NAME,
	G_SURFACE_TYPE_TO_NAME,
	G_ADD_TEST_CLIENT,
	G_GET_ARCHIVED_CLIENT_INFO,
	G_ADD_DEBUG_STRING,
	G_ADD_DEBUG_LINE,
	G_SET_ARCHIVE,
	G_Z_MALLOC_INTERNAL,
	G_Z_FREE_INTERNAL,
	G_XANIM_CREATE_TREE,
	G_XANIM_CREATE_SMALL_TREE,
	G_XANIM_FREE_SMALL_TREE,
	G_XMODEL_EXISTS,
	G_XMODEL_GET,
	G_DOBJ_CREATE,
	G_DOBJ_EXISTS,
	G_SAFE_DOBJ_FREE,
	G_XANIM_GET_ANIMS,
	G_XANIM_GET_ROOT,
	G_XANIM_CLEAR_TREE_GOAL_WEIGHTS,
	G_XANIM_CLEAR_GOAL_WEIGHT,
	G_XANIM_CLEAR_TREE_GOAL_WEIGHTS_STRICT,
	G_XANIM_SET_COMPLETE_GOAL_WEIGHT_KNOB,
	G_XANIM_SET_COMPLETE_GOAL_WEIGHT_KNOB_ALL,
	G_XANIM_SET_ANIM_RATE,
	G_XANIM_SET_TIME,
	G_XANIM_SET_GOAL_WEIGHT_KNOB,
	G_XANIM_CLEAR_TREE,
	G_XANIM_HAS_TIME,
	G_XANIM_IS_PRIMITIVE,
	G_XANIM_GET_LENGTH,
	G_XANIM_GET_LENGTH_SECONDS,
	G_XANIM_SET_COMPLETE_GOAL_WEIGHT,
	G_XANIM_SET_GOAL_WEIGHT,
	G_XANIM_CALC_ABS_DELTA,
	G_XANIM_CALC_DELTA,
	G_XANIM_GET_REL_DELTA,
	G_XANIM_GET_ABS_DELTA,
	G_XANIM_IS_LOOPED,
	G_XANIM_NOTETRACK_EXISTS,
	G_XANIM_GET_TIME,
	G_XANIM_GET_WEIGHT,
	G_DOBJ_DUMP_INFO,
	G_DOBJ_CREATE_SKEL_FOR_BONE,
	G_DOBJ_CREATE_SKEL_FOR_BONES,
	G_DOBJ_UPDATE_SERVER_TIME,
	G_DOBJ_INIT_SERVER_TIME,
	G_DOBJ_GET_HIERARCHY_BITS,
	G_DOBJ_CALC_ANIM,
	G_DOBJ_CALC_SKEL,
	G_XANIM_LOAD_ANIM_TREE,
	G_XANIM_SAVE_ANIM_TREE,
	G_XANIM_CLONE_ANIM_TREE,
	G_DOBJ_NUM_BONES,
	G_DOBJ_GET_BONE_INDEX,
	G_DOBJ_GET_MATRIX_ARRAY,
	G_DOBJ_DISPLAY_ANIM,
	G_XANIM_HAS_FINISHED,
	G_XANIM_GET_NUM_CHILDREN,
	G_XANIM_GET_CHILD_AT,
	G_XMODEL_NUM_BONES,
	G_XMODEL_GET_BONE_NAMES,
	G_DOBJ_GET_ROT_TRANS_ARRAY,
	G_DOBJ_SET_ROT_TRANS_INDEX,
	G_DOBJ_SET_CONTROL_ROT_TRANS_INDEX,
	G_XANIM_GET_ANIM_NAME,
	G_DOBJ_GET_TREE,
	G_XANIM_GET_ANIM_TREE_SIZE,
	G_XMODEL_DEBUG_BOXES,
	G_GET_WEAPON_INFO_MEMORY,
	G_FREE_WEAPON_INFO_MEMORY,
	G_FREE_CLIENT_SCRIPT_PERS,
	G_RESET_ENTITY_PARSE_POINT,
	// math and memory functions
	G_MEMSET = 200,
	G_MEMCPY,
	G_STRNCPY,
	G_SIN,
	G_COS,
	G_ATAN2,
	G_SQRT,
	G_MATRIXMULTIPLY,
	G_ANGLEVECTORS,
	G_PERPENDICULARVECTOR,
	G_FLOOR,
	G_CEIL
} gameImport_t;

#define GAME_API_VERSION    5

//
// functions exported by the game subsystem
//
typedef enum {
	GAME_GETAPIVERSION = 1,         // system reserved

	GAME_INIT,
	// init and shutdown will be called every single level
	// The game should call G_GET_ENTITY_TOKEN to parse through all the
	// entity configuration text and spawn gentities.
	GAME_SHUTDOWN,
	GAME_CLIENT_CONNECT,
	// return NULL if the client is allowed to connect, otherwise return
	// a text string with the reason for denial
	GAME_CLIENT_BEGIN,
	GAME_CLIENT_USERINFO_CHANGED,
	GAME_CLIENT_DISCONNECT,
	GAME_CLIENT_COMMAND,
	GAME_CLIENT_THINK,
	GAME_GET_CLIENT_INFO,
	GAME_UPDATE_CVARS,
	GAME_RUN_FRAME,
	GAME_CONSOLE_COMMAND_SV,
	// ConsoleCommand will be called when a command has been issued
	// that is not recognized as a builtin function.
	// The game can issue trap_argc() / trap_argv() commands to get the command
	// and parameters.  Return qfalse if the game doesn't recognize it as a command.
	GAME_SCRIPT_FAR_HOOK,
	GAME_DOBJ_CALC_POSE,
	GAME_IS_VALID_WEAPON,
	GAME_SET_SAVE_PERSIST,
	GAME_GET_SAVE_PERSIST,
	GAME_GET_CLIENT_STATE,
	GAME_GET_ARCHIVE_TIME,
	GAME_SET_ARCHIVE_TIME,
	GAME_GET_CLIENT_SCORE,
	GAME_GET_FOG_OPAQUE_DISTSQRD    // level.fFogOpaqueDistSqrd, a float passed as an int
} gameExport_t;

#endif  // __G_PUBLIC_H__
