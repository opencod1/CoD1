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
	int eventFlags;                 // FREE_AFTER_EVENT / UNLINK_AFTER_EVENT, handled by the game
	int eventTime;              // time of a pending event, sent with EF_NODRAW when not visible
} entityShared_t;

// the server looks at a sharedEntity, which is the start of the game's gentity_t structure
typedef struct {
	entityState_t s;                // communicated by server to clients
	entityShared_t r;               // shared by both the server system and game
} sharedEntity_t;

// entity->s.eFlags the server sets
#define EF_NODRAW               0x00000100  // may have an event, but no model (unspawned items)

// entity->r.svFlags
// the server does not know how to interpret most of the values
// in entityStates (level eType), so the game must explicitly flag
// special server behaviors
#define SVF_NOCLIENT            0x00000001  // don't send entity to clients, even if it has effects
#define SVF_USE_CLIP_BOUNDS     0x00000008  // a DObj entity collides with the default clip box
#define SVF_USE_MODEL_BOUNDS    0x00000010  // a DObj entity collides with its model's bounds
#define SVF_BROADCAST           0x00000020  // send to all connected clients
#define SVF_USE_CURRENT_ORIGIN  0x00000080  // entity->r.currentOrigin instead of entity->s.origin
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
	G_PRINT,
	G_ERROR,
	G_ERROR_LOCALIZED,
	G_END_GAME,
	G_MILLISECONDS,
	G_CVAR_REGISTER,
	G_CVAR_UPDATE,
	G_CVAR_SET,
	G_CVAR_VM_SET,
	G_CVAR_VARIABLE_INTEGER_VALUE,
	G_CVAR_VARIABLE_VALUE,
	G_CVAR_VARIABLE_STRING_BUFFER,
	G_ARGC,
	G_ARGV,
	G_HUNK_ALLOC_INTERNAL,
	G_HUNK_ALLOC_LOW_INTERNAL,
	G_HUNK_ALLOC_ALIGN_INTERNAL,
	G_HUNK_ALLOC_LOW_ALIGN_INTERNAL,
	G_HUNK_ALLOCATE_TEMP_MEMORY_INTERNAL,
	G_HUNK_FREE_TEMP_MEMORY_INTERNAL,
	G_HUNK_CLEAR_TO_MARK_LOW,
	G_FS_FOPEN_FILE,
	G_FS_READ,
	G_FS_WRITE,
	G_INIT_SAVE,
	G_SHUTDOWN_SAVE,
	G_SAVE_WRITE,
	G_GET_BUILD_NUMBER,
	G_SAVE_EFFECTS,
	G_RESTORE_EFFECTS,
	G_SAVE_SOUNDS,
	G_RESTORE_SOUNDS,
	G_SAVE_GAME_MESSAGES,
	G_RESTORE_GAME_MESSAGES,
	G_SAVE_CGAME_STATE,
	G_RESTORE_CGAME_STATE,
	G_FS_RENAME,
	G_FS_FCLOSE_FILE,
	G_FS_COPY_FILES,
	G_FS_DELETE_FILE,
	G_FS_GETFILELIST,
	G_SEND_CONSOLE_COMMAND,
	G_LOCATE_GAME_DATA,
	G_LOCATE_GAME_PERSISTENT_DATA,
	G_SEND_SERVER_COMMAND,
	G_SET_CONFIGSTRING,
	G_GET_CONFIGSTRING,
	G_GET_CONFIGSTRING_CONST,
	G_GET_SERVERINFO,
	G_SET_BRUSH_MODEL,
	G_TRACE,
	G_TRACE_CAPSULE,
	G_SIGHT_TRACE,
	G_SIGHT_TRACE_CAPSULE,
	G_SIGHT_TRACE_TO_ENTITY,
	G_CM_BOX_TRACE,
	G_CM_CAPSULE_TRACE,
	G_CM_BOX_SIGHT_TRACE,
	G_CM_CAPSULE_SIGHT_TRACE,
	G_LOCATIONAL_TRACE,
	G_POINT_CONTENTS,
	G_IN_PVS,
	G_IN_PVS_IGNORE_PORTALS,
	G_IN_SNAPSHOT,
	G_ADJUST_AREA_PORTAL_STATE,
	G_AREAS_CONNECTED,
	G_LINKENTITY,
	G_UNLINKENTITY,
	G_ENTITIES_IN_BOX,
	G_ENTITY_CONTACT,
	G_GET_USERCMD,
	G_SET_NEXT_USERCMD_BUTTONS_AND_WEAPONS,
	G_GET_ENTITY_TOKEN,
	G_REAL_TIME,
	G_SNAPVECTOR,
	G_ENTITY_CONTACT_CAPSULE,
	G_SOUND_ALIAS_STRING,
	G_PICK_SOUND_ALIAS,
	G_SOUND_ALIAS_INDEX,
	G_SURFACE_TYPE_FROM_NAME,
	G_SURFACE_TYPE_TO_NAME,
	G_ADD_DEBUG_STRING,
	G_ADD_DEBUG_LINE,
	G_Z_MALLOC_INTERNAL,
	G_Z_FREE_INTERNAL,
	G_SAVE_PATH_LUMP,
	G_READ_PATHS,
	G_FREE_PATHS,
	G_XANIM_CREATE_TREE,
	G_XANIM_CREATE_SMALL_TREE,
	G_XANIM_FREE_SMALL_TREE,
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
	G_DOBJ_GET_BOUNDS,
	G_XANIM_GET_ANIM_NAME,
	G_DOBJ_GET_TREE,
	G_XANIM_GET_ANIM_TREE_SIZE,
	G_TRANSFER_DOBJS,
	G_GET_WEAPON_INFO_MEMORY,
	G_FREE_WEAPON_INFO_MEMORY,
	G_RESET_ENTITY_PARSE_POINT,
	G_SET_DATA_FOR_FILE,
	G_GET_DATA_FOR_FILE,
	G_GET_KEY_BINDING,
	G_IGNORE_PRECACHE_ERRORS,
	G_SAVE_VIEWMODEL_ANIM_TREES,
	G_LOAD_VIEWMODEL_ANIM_TREES,
	G_SAVE_WEAPON_INFO,
	G_LOAD_WEAPON_INFO,
	G_SAVE_CENTITY,
	G_LOAD_CENTITY,
	G_COMPRESS_ZLIB,
	G_UNCOMPRESS_ZLIB,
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

//
// functions exported by the game subsystem
//
typedef enum {
	GAME_INIT,
	// init and shutdown will be called every single level
	// The game should call G_GET_ENTITY_TOKEN to parse through all the
	// entity configuration text and spawn gentities.
	GAME_SHUTDOWN,
	GAME_CLIENT_CONNECT,
	GAME_CLIENT_BEGIN,
	GAME_CLIENT_DISCONNECT,
	GAME_CLIENT_COMMAND,
	GAME_CLIENT_THINK,
	GAME_CLIENT_SPAWN,
	GAME_LOAD_LEVEL,
	GAME_SAVE_GAME,
	GAME_PRE_FRAME,     // advances level.time by one server frame
	GAME_RUN_FRAME,
	GAME_CONSOLE_COMMAND,
	// ConsoleCommand will be called when a command has been issued
	// that is not recognized as a builtin function.
	// The game can issue trap_argc() / trap_argv() commands to get the command
	// and parameters.  Return qfalse if the game doesn't recognize it as a command.
	GAME_SCRIPT_FAR_HOOK,
	// the client game reaches these through the client
	GAME_PATH_NEXT_NODE_OF_TYPE,
	GAME_PATH_NODE_POSITION,
	GAME_PATH_NODE_ANGLES,
	GAME_GET_ACTOR_PRONE_INFO,
	GAME_GET_ACTOR_FRIENDLY_INDEX,
	GAME_GET_SERVER_SNAP_TIME,
	GAME_GET_TANK_INDEX,
	GAME_DOBJ_CALC_POSE,
	GAME_GET_TIME,      // level.time
	GAME_LOAD_READ,
	GAME_PREPARE_SNAPSHOT
} gameExport_t;

#endif  // __G_PUBLIC_H__
