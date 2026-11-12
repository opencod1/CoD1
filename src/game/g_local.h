// g_local.h -- local definitions for game module

#ifndef __G_LOCAL_H__
#define __G_LOCAL_H__

#include <ctype.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../universal/q_shared.h"
#include "g_public.h"
#include "bg_public.h"

// trap_SendConsoleCommand exec_when
#define EXEC_NOW                0       // don't return until completed
#define EXEC_INSERT             1       // insert at current position, but don't run yet
#define EXEC_APPEND             2       // add to end of the command buffer (normal case)

typedef struct gclient_s gclient_t;
typedef struct tagInfo_s tagInfo_t;

#define FRAMETIME               100     // msec

// entityShared_t.eventFlags: what G_RunFrameForEntity does once the event has gone out
#define FREE_AFTER_EVENT        0x1
#define UNLINK_AFTER_EVENT      0x2
#define EVENT_VALID_MSEC        200

#define FOFS( x )               ( (int)&( ( (gentity_t *)0 )->x ) )

#define MAX_ENT_ATTACHED_MODELS 7       // attachModelIndex / attachTagNames slots

// gentity_t->flags
#define FL_GODMODE              0x00000001
#define FL_NOTARGET             0x00000002
#define FL_TEAMSLAVE            0x00000010  // not the first on the team
#define FL_TOGGLE               0x00000080  // ent is toggling (doors use this for ex.)
#define FL_SOFTACTIVATE         0x00000100  // ent has been activated while 'walking' (doors use this too for ex.)
#define FL_NODRAW               0x00000400  // an exploded missile or a picked up item, until it is freed
#define FL_HARDACTIVATE         0x00000800  // a soft activation is ignored
#define FL_DYNAMICPATH          0x00001000  // the paths through it follow its state (G_FreeEntity, SetMoverState)
#define FL_AUTODISCONNECTPATHS  0x00002000  // a dynamic path entity that starts out disconnecting its paths
#define FL_PATHS_CONNECTED      0x00004000  // none of its path links is disconnected
#define FL_NO_AI_PHYSICS        0x00010000  // animMode( "nophysics" )
#define FL_SUPPORTS_LINKTO      0x00008000  // linkto() is allowed on this entity
#define FL_GRENADE_TOUCH_DAMAGE 0x00040000  // set by enableGrenadeTouchDamage()
#define FL_SUPPORTS_ANIMSCRIPTED 0x00020000 // animscripted() is allowed on this entity
#define FL_NO_GRENADE_BOUNCE    0x00080000  // grenades pass through it, set by disableGrenadeBounce()

// movers are things like doors, plats, buttons, etc
typedef enum moverState_e {
	MOVER_POS1,
	MOVER_POS2,
	MOVER_POS3,
	MOVER_1TO2,
	MOVER_2TO1,
	MOVER_2TO3,
	MOVER_3TO2,
	MOVER_POS1ROTATE,
	MOVER_POS2ROTATE,
	MOVER_1TO2ROTATE,
	MOVER_2TO1ROTATE,
} moverState_t;

//
// entity callbacks
//
// An entity does not hold function pointers: each callback is an index
// into its table in g_entity_funcs.cpp, so a savegame can write it as is.
// Index 0 is no callback.
//
enum {
	THINK_NONE,
	THINK_ACTOR_CORPSE,             // Actor_CorpseThink
	THINK_ACTOR,                    // Actor_Think
	THINK_BODYSINK,                 // BodySink
	THINK_CONCUSSIVE,               // Concussive_think
	THINK_FINISHSETUPSPAWNPOINT,    // G_FinishSetupSpawnPoint
	THINK_FINISHSPAWNINGITEM,       // FinishSpawningItem
	THINK_FINISHSPAWNINGKEYEDMOVER, // finishSpawningKeyedMover
	THINK_EXPLODEMISSILE,           // G_ExplodeMissile
	THINK_FREEENTITY,               // G_FreeEntity
	THINK_GOTOPOS3,                 // GotoPos3
	THINK_HURT,                     // hurt_think
	THINK_TURRET,                   // turret_think
	THINK_TURRET_INIT,              // turret_think_init
	THINK_MISC_SPAWNER,             // misc_spawner_think
	THINK_MULTI_WAIT,               // multi_wait
	THINK_RESPAWNITEM,              // RespawnItem
	THINK_RETURNTOPOS1,             // ReturnToPos1
	THINK_RETURNTOPOS1ROTATE,       // ReturnToPos1Rotate
	THINK_RETURNTOPOS2,             // ReturnToPos2
	THINK_SCR_VEHICLE_INIT,         // Scr_Vehicle_Init
	THINK_SCR_VEHICLE,              // Scr_Vehicle_Think
	THINK_MATCHTEAM,                // Think_MatchTeam
	THINK_SPAWNNEWDOORTRIGGER,      // Think_SpawnNewDoorTrigger
	THINK_SPAWNNEWAUTODOORTRIGGER,  // Think_SpawnNewAutoDoorTrigger
	THINK_GENERALLINK,              // Think_GeneralLink

	THINK_COUNT
};

enum {
	REACHED_NONE,
	REACHED_BINARYMOVER,            // Reached_BinaryMover
	REACHED_SCRIPTMOVER,            // Reached_ScriptMover

	REACHED_COUNT
};

enum {
	BLOCKED_NONE,
	BLOCKED_DOOR,                   // Blocked_Door
	BLOCKED_DOORROTATE,             // Blocked_DoorRotate

	BLOCKED_COUNT
};

enum {
	TOUCH_NONE,
	TOUCH_ACTOR,                    // Actor_Touch
	TOUCH_CLIENT,                   // Client_Touch
	TOUCH_HURT,                     // hurt_touch
	TOUCH_SCR_VEHICLE,              // Scr_Vehicle_Touch
	TOUCH_FRIENDLYCHAIN,            // Touch_FriendlyChain
	TOUCH_ITEM,                     // Touch_Item
	TOUCH_ITEM_AUTO,                // Touch_Item_Auto
	TOUCH_DOORTRIGGER,              // Touch_DoorTrigger
	TOUCH_MULTI,                    // Touch_Multi

	TOUCH_COUNT
};

enum {
	USE_NONE,
	USE_HURT,                       // hurt_use
	USE_MISC_SPAWNER,               // misc_spawner_use
	USE_SCR_VEHICLE,                // Scr_Vehicle_Use
	USE_TURRET,                     // turret_use
	USE_BINARYMOVER,                // Use_BinaryMover
	USE_CORONA,                     // use_corona
	USE_FUNC_ROTATE,                // Use_Func_Rotate
	USE_ITEM,                       // Use_Item
	USE_MULTI,                      // Use_Multi
	USE_TRIGGER_DAMAGE,             // Use_trigger_damage
	USE_STATIC,                     // Use_Static
	USE_TRIGGER_USE,                // use_trigger_use

	USE_COUNT
};

enum {
	PAIN_NONE,
	PAIN_ACTOR,                     // Actor_Pain
	PAIN_HEADHITENT,                // HeadHitEnt_Pain
	PAIN_SCR_VEHICLE,               // Scr_Vehicle_Pain
	PAIN_STATIC,                    // Static_Pain
	PAIN_TRIGGER_DAMAGE,            // Pain_trigger_damage

	PAIN_COUNT
};

enum {
	DIE_NONE,
	DIE_ACTOR,                      // Actor_Die
	DIE_HEADHITENT,                 // HeadHitEnt_Die
	DIE_PLAYER,                     // player_die
	DIE_SCR_VEHICLE,                // Scr_Vehicle_Die
	DIE_TRIGGER_DAMAGE,             // Die_trigger_damage

	DIE_COUNT
};

enum {
	ENTINFO_NONE,
	ENTINFO_ACTOR,                  // Actor_EntInfo
	ENTINFO_MISC,                   // misc_EntInfo

	ENTINFO_COUNT
};

enum {
	CONTROLLER_NONE,
	CONTROLLER_TURRET,              // turret_controller
	CONTROLLER_SCR_VEHICLE,         // Scr_Vehicle_Controller
	CONTROLLER_ACTOR,               // actor_controller

	CONTROLLER_COUNT
};

extern void ( *g_thinkFuncs[THINK_COUNT] )( gentity_t *self );
extern void ( *g_reachedFuncs[REACHED_COUNT] )( gentity_t *self );
extern void ( *g_blockedFuncs[BLOCKED_COUNT] )( gentity_t *self, gentity_t *other );
extern void ( *g_touchFuncs[TOUCH_COUNT] )( gentity_t *self, gentity_t *other, int touched );
extern void ( *g_useFuncs[USE_COUNT] )( gentity_t *self, gentity_t *other, gentity_t *activator );
extern void ( *g_painFuncs[PAIN_COUNT] )( gentity_t *self, gentity_t *attacker, int damage,
										  const float *point, int mod, const float *dir, int hitLoc );
extern void ( *g_dieFuncs[DIE_COUNT] )( gentity_t *self, gentity_t *inflictor, gentity_t *attacker,
										int damage, int mod, int weapon, const float *dir, int hitLoc );
extern void ( *g_entInfoFuncs[ENTINFO_COUNT] )( gentity_t *self );
extern void ( *g_controllerFuncs[CONTROLLER_COUNT] )( gentity_t *self, int *partBits );

// the callbacks in the tables
void        BodySink( gentity_t *ent );
void        G_FinishSetupSpawnPoint( gentity_t *ent );
void        Client_Touch( gentity_t *self, gentity_t *other, int touched );
void        Touch_FriendlyChain( gentity_t *self, gentity_t *other, int touched );
void        HeadHitEnt_Pain( gentity_t *self, gentity_t *attacker, int damage, const float *point,
							 int mod, const float *dir, int hitLoc );
void        HeadHitEnt_Die( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage,
							int mod, int weapon, const float *dir, int hitLoc );
void        misc_EntInfo( gentity_t *self );
void        Scr_Vehicle_Init( gentity_t *self );
void        Scr_Vehicle_Think( gentity_t *self );
void        Scr_Vehicle_Touch( gentity_t *self, gentity_t *other, int touched );
void        Scr_Vehicle_Use( gentity_t *self, gentity_t *other, gentity_t *activator );
void        Scr_Vehicle_Pain( gentity_t *self, gentity_t *attacker, int damage, const float *point,
							  int mod, const float *dir, int hitLoc );
void        Scr_Vehicle_Die( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage,
							 int mod, int weapon, const float *dir, int hitLoc );
void        Scr_Vehicle_Controller( gentity_t *self, int *partBits );
void        turret_controller( gentity_t *self, int *partBits );

// a playsound with a notify: the entity is notified when the alias ends
typedef struct snd_wait_s {
	unsigned short notifyString;    // const string, 0 when nothing is waiting
	short index;                    // sound alias configstring index
	int basetime;                   // level.time the sound started
	int duration;                   // msec, -1 until known
	qboolean stoppable;
} snd_wait_t;

//============================================================================

struct gentity_s {
	entityState_t s;                // communicated by server to clients
	entityShared_t r;               // shared by both the server system and game

	// DO NOT MODIFY ANYTHING ABOVE THIS, THE SERVER
	// EXPECTS THE FIELDS IN THAT ORDER!
	//================================

	struct gclient_s        *client;            // NULL if not a client
	struct actor_s          *actor;             // NULL if not an actor
	struct sentient_s       *sentient;          // the player or an actor
	struct scr_vehicle_s    *scr_vehicle;       // script_vehicle
	struct turretInfo_s     *pTurretInfo;       // misc_turret / misc_mg42

	byte inuse;
	byte physicsObject;                     // if true, it can be pushed by movers and fall off edges

	// door sound aliases, set by DoorSetSounds
	byte soundPos1;                         // door_close_end
	byte sound1to2;                         // door_opening
	byte sound2to1;                         // door_closing
	byte soundPos2;                         // door_open_end
	byte soundLoop;                         // s.loopSound while a mover is moving
	byte sound2to3;                         // door_open_loop
	byte sound3to2;                         // door_close_loop
	byte soundPos3;                         // door_locked
	byte soundSoftopen;                     // door_opening_quiet
	byte soundSoftendo;                     // door_open_quiet_end
	byte soundSoftclose;                    // door_closing_quiet
	byte soundSoftendc;                     // door_close_quiet_end
	byte noise_index;                       // pickup / hurt sound alias
	byte watertype;
	byte waterlevel;
	byte takedamage;
	byte active;
	byte nopickup;
	byte moverState;                        // moverState_t, stored as a byte
	byte model;                             // model index
	unsigned short classname;               // set in QuakeEd
	int spawnflags;                         // set in QuakeEd
	int flags;                              // FL_* variables
	float physicsBounce;                    // 1.0 = continuous bounce, 0.0 = no bounce
	int clipmask;                           // brushes with this content value will be collided against when moving
	int processedFrame;                     // so an entity is only run once per frame

	gentity_t       *parent;
	gentity_t       *nextTrain;             // also the target_location chain
	gentity_t       *prevTrain;

	vec3_t pos1;
	vec3_t pos2;
	vec3_t pos3;                            // also the damage point set by G_Damage

	unsigned short message;
	int timestamp;                          // body queue / spawn time
	float angle;                            // "degrees" key
	unsigned short target;
	unsigned short targetname;
	unsigned short team;                    // "teamname" key

	float speed;                            // also the "time" key
	float closespeed;                       // for movers that close at a different speed than they open
	vec3_t movedir;

	int gDuration;
	int gDurationBack;

	int nextthink;
	int think;                              // THINK_*
	int reached;                            // REACHED_*: movers call this when hitting endpoint
	int blocked;                            // BLOCKED_*
	int touch;                              // TOUCH_*
	int use;                                // USE_*
	int pain;                               // PAIN_*
	int die;                                // DIE_*
	int entinfo;                            // ENTINFO_*: the g_entinfo display
	int controller;                         // CONTROLLER_*: DObj bone controller

	int pain_debounce_time;
	int fly_sound_debounce_time;            // wind tunnel
	int last_move_time;

	int health;
	int maxHealth;

	int damage;                             // "dmg" key
	int splashDamage;
	int splashMinDamage;
	int splashRadius;
	int methodOfDeath;
	int splashMethodOfDeath;

	int count;                              // also the "shard" key

	gentity_t       *chain;
	gentity_t       *enemy;                 // the last attacker, set by G_Damage
	gentity_t       *activator;
	gentity_t       *teamchain;             // next entity in team
	gentity_t       *teammaster;            // master of the team

	// timing variables
	float wait;
	float random;

	int radius;
	float delay;

	int TargetFlag;
	float duration;
	vec3_t rotate;                          // also the damage direction set by G_Damage
	vec3_t TargetAngles;

	gitem_t         *item;                  // for bonus items

	vec3_t dl_color;                        // "color" / "_color" keys

	int key;
	int reserved1;
	int start_size;
	int end_size;
	unsigned short spawnitem;
	int reserved2;
	int reserved3;
	int reserved4;
	int count2;                             // rounds left in a dropped weapon's clip
	int bMissileLandPredicted;              // G_PredictMissile found where this grenade lands (pos1)
	int iMissileLandTime;                   // and when
	unsigned short track;
	unsigned short groupname;               // "groupname" key
	unsigned short exportName;              // "export" key
	unsigned short script_noteworthy;

	snd_wait_t snd_wait;

	tagInfo_t       *tagInfo;               // set while linked to another entity
	gentity_t       *tagChildren;           // head of the list of entities linked to this one
	struct animscripted_s   *scripted;      // set while an animscripted() runs
	byte attachModelIndex[MAX_ENT_ATTACHED_MODELS];
	unsigned short attachTagNames[MAX_ENT_ATTACHED_MODELS];  // const strings
	unsigned short pathLinkInfo;            // head of the path links this entity disconnected
	int iDisconnectTime;                    // level.time of the last Path_DisconnectPathsForEntity
	float anglelerprate;                    // "anglelerprate" key
	XAnimTree       *pAnimTree;             // useAnimTree()
	gentity_t       *nextFree;              // free list link
};

// a link to a parent entity's tag, set by linkto() / attach
struct tagInfo_s {
	gentity_t       *parent;
	gentity_t       *next;                  // next sibling in parent->tagChildren
	unsigned short name;                    // const string, 0 for an untagged link
	int index;                              // bone index in the parent's DObj, -1 for none
	vec3_t axis[4];                         // three axis rows then the origin
	vec3_t parentInvAxis[4];
};

typedef enum {
	CON_DISCONNECTED,
	CON_CONNECTING,
	CON_CONNECTED
} clientConnected_t;

// client data that stays across respawns: this is the part of gclient_t
// that ClientSpawn() doesn't clear
typedef struct {
	clientConnected_t connected;
	usercmd_t cmd;                  // we would lose angles if not persistant
	usercmd_t oldcmd;               // previous command processed by pmove()
	qboolean pmoveFixed;            // pmove_fixed for this client alone
	int maxHealth;                  // from g_player_maxhealth, when connecting
} clientSession_t;

struct gclient_s {
	// ps MUST be the first element, because the server expects it
	playerState_t ps;               // communicated by server to clients

	// the rest of the structure is private to game
	clientSession_t sess;
	qboolean noclip;
	qboolean ufo;
	qboolean bFrozen;               // set by freezeControls()

	int lastCmdTime;                // level.time of last usercmd_t
	int buttons;
	int oldbuttons;
	int latched_buttons;
	int wbuttons;
	int oldwbuttons;
	int latched_wbuttons;
	vec3_t oldOrigin;

	// the angles the weapon is fired along
	float fGunPitch;
	float fGunYaw;
	vec3_t vGunOffset;              // the client's gun offset from the eye (usercmd), CalcMuzzlePoint

	// sum up damage over an entire frame, so
	// shotgun blasts give a single big kick
	int damage_blood;               // damage taken out of health
	vec3_t damage_from;             // origin for vector calculation
	qboolean damage_fromWorld;      // if true, don't use the damage_from vector
	int respawnTime;                // can respawn when time > this
	float currentAimSpreadScale;    // ps.aimSpreadScale / 255
	gentity_t       *pHeadHitEnt;   // the head hit box entity, G_UpdateHeadHitEnt
	gentity_t       *pLookatEnt;    // isLookingAt() target
	int friendlyfireUseTime;        // no friendly-fire use (pushing a friendly) before this, g_friendlyfireUseTime
	int compassFriendEnt;           // the actor ps.iCompassFriendInfo shows, ClientEndFrame
	int compassTankEnt;             // the vehicle ps.iCompassTankInfo shows, ClientEndFrame
	vec3_t prevLinkAngles;          // G_SetPlayerFixedLink
	vec3_t linkAnglesFrac;          // playerLinkTo() view fraction
	int lastPushedTime;             // level.time an actor last pushed us, Client_Touch
	int lastTouchTime;              // level.time an actor last touched us, Client_Touch
	int useHoldEntity;              // the entity a held use activates
	int useHoldTime;
	qboolean noAutoPickup;          // setAutoPickup( false ): touching an item does not pick it up
};

//============================================================================

// a script builtin takes no arguments and reads its parameters off the VM
// stack; a method is handed the object it was called on
typedef void ( *BuiltinFunction )( void );
typedef void ( *BuiltinMethod )( unsigned int entnum );

typedef struct {
	const char *actionString;
	BuiltinMethod actionFunc;
} BuiltinMethodDef;

// the type of a spawn key or script field: how the value is stored
typedef enum {
	F_INT,
	F_SHORT,
	F_BYTE,
	F_FLOAT,
	F_STRING,               // const string, an unsigned short
	F_VECTOR,
	F_ENTITY,               // gentity_t * in memory
	F_ACTOR,                // actor_t *, reached through its entity
	F_SENTIENT,             // sentient_t *, reached through its entity
	F_CLIENT,
	F_PATHNODE,             // pathnode_t *
	F_VECTORHACK,           // only the yaw, read as ( 0, f, 0 )
	F_MODEL,                // model index, a byte
	F_IGNORE
} fieldtype_t;

// script object classes
#define SCR_CLASS_ENTITY            0
#define SCR_CLASS_HUDELEM           1
#define SCR_CLASS_PATHNODE          2
#define SCR_CLASS_VEHICLENODE       3
#define SCR_CLASS_NUM               4

// a script field number of an entity with one of these masks belongs to the
// entity's actor, sentient or client; the remaining bits index that table
#define CLIENT_FIELD_MASK       0x0000C000
#define ACTOR_FIELD_MASK        0x00008000
#define SENTIENT_FIELD_MASK     0x00004000
#define CLIENT_FIELD_INDEX_MASK 0xFFFF3FFF

// an animscripts/<name>.gsc main thread; GScr_LoadAnimScripts fills the list in
// g_scr_data
typedef struct scr_animscript_s {
	int func;
	unsigned short name;
} scr_animscript_t;

typedef struct scr_animscripts_s {
	scr_animscript_t combat;
	scr_animscript_t concealment_crouch;
	scr_animscript_t concealment_prone;
	scr_animscript_t concealment_stand;
	scr_animscript_t cover_crouch;
	scr_animscript_t cover_left;
	scr_animscript_t cover_prone;
	scr_animscript_t cover_right;
	scr_animscript_t cover_stand;
	scr_animscript_t cover_wide_left;
	scr_animscript_t cover_wide_right;
	scr_animscript_t death;
	scr_animscript_t grenade_return_throw;
	scr_animscript_t init;
	scr_animscript_t pain;
	scr_animscript_t reacquire;
	scr_animscript_t run;
	scr_animscript_t scripted;
	scr_animscript_t stop;
	scr_animscript_t grenade_cower;
	scr_animscript_t walk;
} scr_animscripts_t;

// an actor's anim tree moves to a corpse slot when it dies
#define MAX_ACTOR_CORPSES           64

typedef struct actorCorpseInfo_s {
	XAnimTree *tree;
	int entnum;                     // -1 for a free slot
	actor_prone_info_t proneInfo;
} actorCorpseInfo_t;

typedef struct {
	int levelscript;                // the level script's main function
	int scriptedInitFunc;           // animscripts/scripted::init
	XAnim *generic_human;           // the actors' anim tree
	scr_anim_t genericHumanRoot;    // its root anim
	scr_animscripts_t anim;         // the animscripts/<name>.gsc main threads
	scr_animscript_t weaponScripts[63];     // the animscript an actor runs on a turret, by weapon
	scr_classStruct_t classMap[SCR_CLASS_NUM];
	XAnimTree *actorXAnimTrees[32];         // [MAX_ACTORS]
	actorCorpseInfo_t actorCorpseInfo[MAX_ACTOR_CORPSES];
	XAnimTree *predictionTree;              // the actor's tree while a prediction runs
	struct actor_prediction_s *predictionSave;  // the actor's state before the prediction
} scr_data_t;

extern scr_data_t g_scr_data;

#define MAX_SPAWN_VARS          64
#define MAX_SPAWN_VARS_CHARS    2048

#define MAX_TRIGGER_LIST        256     // queued trigger touches, see G_Trigger
#define MAX_DELAY_FREE_ANIMTREES    1024
#define MAX_DELAY_CLEAR_ANIMTREES   128

// a trigger touch queued by G_Trigger and notified in G_RunFrame;
// the useCounts catch either entity being freed in between
typedef struct trigger_info_t {
	unsigned short entnum;          // the trigger
	unsigned short otherEntnum;     // the entity that touched it
	int useCount;                   // useCount of entnum when queued
	int otherUseCount;              // useCount of otherEntnum when queued
} trigger_info_t;

// the world matrix of the tag the last gettagorigin / gettagangles asked for,
// reused while the same entity asks for the same tag in the same frame
typedef struct cached_tag_mat_s {
	int time;
	int entnum;
	unsigned short name;            // const string
	float tagMat[4][4];
} cached_tag_mat_t;

//
// this structure is cleared as each map is entered
//
typedef struct {
	gclient_t *clients;             // [maxclients]
	gentity_t *gentities;
	int gentitySize;
	int num_entities;               // current number, <= MAX_GENTITIES

	gentity_t *firstFreeEnt;        // free list for G_Spawn / G_FreeEntity
	gentity_t *lastFreeEnt;

	struct sentient_s       *sentients;     // [MAX_SENTIENTS]
	struct actor_s          *actors;        // [MAX_ACTORS]
	struct scr_vehicle_s    *vehicles;      // [MAX_VEHICLES]
	struct turretInfo_s     *turrets;       // [MAX_TURRETS]

	qboolean initializing;          // don't warn about precaching during spawning
	int modelsChanged;              // a model or effect configstring was added

	// store latched cvars here that we want to get at often
	int maxclients;
	int framenum;
	int time;                       // in msec
	int previousTime;               // so movers can back up when blocked
	int sendClientMessagesTime;     // level.time of the last G_SendClientMessages
	int reserved1;
	int actorCorpseCount;           // corpse slots in use, ai_corpseCount
	qboolean spawning;              // the G_Spawn*() functions are valid

	// spawn variables
	int numSpawnVars;
	char *spawnVars[MAX_SPAWN_VARS][2];    // key / value pairs
	int numSpawnVarChars;
	char spawnVarChars[MAX_SPAWN_VARS_CHARS];

	int reloadTime;                 // level.time to reload the last save after dying, 0 for none
	int objectiveUpdateTime;        // no objective update print before this
	int droppedWeaponCue[32];       // dropped item slots, see GetFreeCueSpot

	// changeLevel() / missionSuccess() / missionFailed() / cinematic()
	qboolean bChangeLevel;          // go to nextMap once exitTime has passed
	qboolean bGameFinished;         // nextMap is "gamefinished"
	qboolean bMissionSuccess;
	qboolean bMissionFailed;
	int exitTime;                   // msec
	qboolean savePersist;           // carry the player's state over to nextMap
	char nextMap[1024];

	float fFogOpaqueDist;
	float fFogOpaqueDistSqrd;
	qboolean bActorSpawnDisabled;   // the path data has errors: SP_actor spawns nothing
	qboolean bPathsInitialized;     // set by Path_InitPaths
	qboolean bPathsValid;           // the paths were connected or loaded
	int grenadeHintCount;           // info_grenade_hint entities
	int reserved2;
	int iSearchFrame;               // bumped by every path search, stored in the nodes it opens
	int bSpawningFromBsp;           // the map's entities are spawning: 1, or 2 from a savegame
	int iPredictionCount;           // beginPrediction() nesting
	qboolean bDrawCompassFriendlies;    // the compass shows the friendlies

	int bPlayerIgnoreRadiusDamage;          // set while the script radiusDamage() runs
	int bPlayerIgnoreRadiusDamageLatched;   // set by setPlayerIgnoreRadiusDamage()

	// G_RunFrame pushes these to the players when the cvars change
	float playerSizeWidth;          // g_bounds_width
	float playerSizeHeight;         // g_bounds_height_standing
	float viewHeightStanding;       // bg_viewheight_standing
	float viewHeightCrouched;       // bg_viewheight_crouched
	float viewHeightProne;          // bg_viewheight_prone

	// where a G_RunFrame that ran out of time resumes
	int frameState;
	byte triggerFrame;              // pass of the trigger notify loop
	int frameEntnum;

	int bRegisterItems;             // forces SaveRegisteredItems
	cached_tag_mat_t cachedTagMat;  // the last gettagorigin / gettagangles lookup
	// the path data, kept by the server across a map_restart (trap_LocateGamePersistentData)
	struct pathlink_s       *pathLinks;             // all node links
	struct pathlinkinfo_s   *pathLinkInfoArray;     // the links entities have disconnected
	byte                    *pathVis;               // the node visibility bits

	trigger_info_t pendingTriggerList[MAX_TRIGGER_LIST];
	int pendingTriggerListSize;
	byte pendingTriggerFrame[MAX_GENTITIES];    // the triggerFrame each trigger was last notified in

	// anim trees are released at the end of the frame, after the
	// entities that still reference them have run
	int delayFreeAnimTreeSize;
	XAnimTree *delayFreeAnimTree[MAX_DELAY_FREE_ANIMTREES];
	int delayClearAnimTreeSize;
	XAnimTree *delayClearAnimTree[MAX_DELAY_CLEAR_ANIMTREES];

	// per-client actor information G_SendClientMessages builds for the cgame
	byte actorInfoIndex[MAX_GENTITIES];         // index into actorProneInfo, 0 for none
	actor_prone_info_t actorProneInfo[96];      // the actors and the actor corpses
	byte actorFriendlyValid[32];
	byte compassTankValid[32];
	byte modelRemap[256];
} level_locals_t;

extern level_locals_t level;
extern gentity_t g_entities[MAX_GENTITIES];

extern vmCvar_t g_developer;

//
// g_active.cpp
//
void        ClientThink( int clientNum );
void        G_SendClientMessages( void );
void        ClientThink_real( gentity_t *ent );
void        G_TouchEnts( gentity_t *ent, int numtouch, int *touchents );
void        G_TouchVehicles( gentity_t *ent, const vec3_t origin );
void        G_DoTouchTriggers( gentity_t *ent, const vec3_t origin );
void        Client_ClaimNode( gentity_t *ent );
void        ClientEndFrame( gentity_t *ent );
void        G_CheckForPreventFriendlyFire( gentity_t *ent );
void        G_CheckForCursorHints( gentity_t *ent );

//
// g_client.cpp
//
const char  *ClientConnect( int clientNum );
void        ClientBegin( int clientNum );
void        ClientDisconnect( int clientNum );
void        G_SetupSpawnPoint( gentity_t *ent );
qboolean    SpotWouldTelefrag( gentity_t *spot );
gentity_t   *SelectSpawnPoint( const vec3_t avoidPoint, vec3_t origin, vec3_t angles );
gentity_t   *SelectInitialSpawnPoint( vec3_t origin, vec3_t angles );
int         Client_GetPushed( gentity_t *self, gentity_t *other );
void        respawn( gentity_t *ent );
void        ClientSpawn( gentity_t *ent );
void        G_UpdateHeadHitEnt( gentity_t *ent );
void        G_RemoveHeadHitEnt( gentity_t *ent );

extern vmCvar_t bg_viewheight_prone;
extern vmCvar_t bg_viewheight_crouched;
extern vmCvar_t bg_viewheight_standing;

//
// g_cmds.cpp
//
void        ClientCommand( int clientNum );

// script variable types, as Scr_GetType / Scr_GetPointerType return them
typedef enum scriptVarType_e {
	VAR_UNDEFINED,
	VAR_STRING,
	VAR_LOCALIZED_STRING,
	VAR_VECTOR,
	VAR_FLOAT,
	VAR_INTEGER,
	VAR_CODEPOS,
	VAR_OBJECT,
	VAR_KEY_VALUE,
	VAR_FUNCTION,
	VAR_STACK,
	VAR_ANIMATION,
	VAR_THREAD,
	VAR_ENTITY,
	VAR_STRUCT,
	VAR_ARRAY,
	VAR_DEAD_THREAD,
	VAR_DEAD_ENTITY,
	VAR_DEAD_OBJECT,

	VAR_COUNT
} scriptVarType_t;

// hit locations
typedef enum hitLocation_e {
	HITLOC_NONE,
	HITLOC_HELMET,
	HITLOC_HEAD,
	HITLOC_NECK,
	HITLOC_TORSO_UPPER,
	HITLOC_TORSO_LOWER,
	HITLOC_R_ARM_UPPER,
	HITLOC_L_ARM_UPPER,
	HITLOC_R_ARM_LOWER,
	HITLOC_L_ARM_LOWER,
	HITLOC_R_HAND,
	HITLOC_L_HAND,
	HITLOC_R_LEG_UPPER,
	HITLOC_L_LEG_UPPER,
	HITLOC_R_LEG_LOWER,
	HITLOC_L_LEG_LOWER,
	HITLOC_R_FOOT,
	HITLOC_L_FOOT,
	HITLOC_GUN,

	HITLOC_NUM,
} hitLocation_t;

extern float g_fHitLocDamageMult[HITLOC_NUM];
extern unsigned short hitLocationConstStrings[HITLOC_NUM];

//
// g_weapon.cpp
//

struct weaponFileInfo_t;

// the fire parameters FireWeapon builds and passes down the fire path
typedef struct weaponParms {
	vec3_t forward;
	vec3_t right;
	vec3_t up;
	vec3_t muzzleTrace;                   // muzzle point
	vec3_t gunForward;
	const struct weaponFileInfo_t   *weapInfo;
} weaponParms;

// hit location priority maps for trap_LocationalTrace
extern byte bulletPriorityMap[HITLOC_NUM];
extern byte riflePriorityMap[HITLOC_NUM];

void        Weapon_Melee( weaponParms *fireInfo, gentity_t *self );
void        SnapVectorTowards( vec3_t v, const vec3_t to );
void        Bullet_Endpos( float spread, vec3_t end, const weaponParms *fireInfo );
void        Bullet_Fire( weaponParms *fireInfo, gentity_t *self, gentity_t *attacker,
						 float spread, int damage );
void        Bullet_Fire_Extended( int passEntNum, gentity_t *attacker, vec3_t start,
								  vec3_t end, int damage, int depth,
								  const weaponParms *fireInfo, int ownerNum );
gentity_t   *weapon_grenadelauncher_fire( gentity_t *self, int weapon,
										  const weaponParms *fireInfo );
void        Weapon_RocketLauncher_Fire( gentity_t *ent, const weaponParms *fireInfo,
										float spread );
qboolean    LogAccuracyHit( gentity_t *target, gentity_t *attacker );
void        CalcMuzzlePoint( gentity_t *ent, vec3_t muzzlePoint );
void        CalcMuzzlePoints( weaponParms *fireInfo, gentity_t *ent );
void        FireWeapon( gentity_t *ent );
void        FireWeaponMelee( gentity_t *ent );

//
// g_debug.cpp
//
void        G_DebugLine( const vec3_t start, const vec3_t end, const vec3_t color,
						 int depthTest, int duration );
void        G_DebugBox( const vec3_t mins, const vec3_t maxs, const vec3_t color,
						int depthTest, int duration );
void        G_DebugCircle( const vec3_t org, qboolean flat, float radius, const vec3_t color,
						   int depthTest, int duration );
void        G_DebugCircleEx( const vec3_t dir, const vec3_t org, float radius, const vec3_t color,
							 int depthTest, int duration );
void        G_DebugArc( const vec3_t org, float radius, float startAngle, float endAngle,
						const vec3_t color, int depthTest, int duration );
int         Q_rint( float in );

//
// g_hud.cpp
//
// game side hud element; the whole element is copied into each client's ps.hud
typedef struct game_hudelem_s {
	hudelem_t elem;
} game_hudelem_t;

#define MAX_HUDELEMS            256

extern game_hudelem_t g_hudelems[MAX_HUDELEMS];

void        HudElem_DestroyAll( void );
void        Scr_GetHudElemField( int elemnum, int fieldnum );
void        Scr_SetHudElemField( int elemnum, int fieldnum );
void        Scr_FreeHudElemConstStrings( game_hudelem_t *elem );
void        GScr_NewHudElem( void );
void        GScr_AddFieldsForHudElems( void );
BuiltinMethod HudElem_GetMethod( const char **pName );
void        HudElem_UpdateClient( gclient_t *client );

//
// g_main.cpp
//
void QDECL  G_Printf( const char *fmt, ... );
void QDECL  G_DPrintf( const char *fmt, ... );
void QDECL  G_Error( const char *fmt, ... );
void QDECL  G_Error_Localized( const char *fmt, ... );
void QDECL  Com_DPrintf( const char *msg, ... );

// the game cvars
extern vmCvar_t g_speed;
extern vmCvar_t g_gravity;
extern vmCvar_t g_debugMove;
extern vmCvar_t g_debugProneCheck;
extern vmCvar_t g_debugProneCheckDepthCheck;
extern vmCvar_t g_listEntity;
extern vmCvar_t pmove_fixed;
extern vmCvar_t pmove_msec;
extern vmCvar_t g_entinfo;
extern vmCvar_t g_drawEntBBoxes;
extern vmCvar_t g_ai;
extern vmCvar_t g_spawnai;
extern vmCvar_t ai_corpseCount;
extern vmCvar_t ai_showNodes;
extern vmCvar_t ai_showNodesDist;
extern vmCvar_t ai_showNearestNode;
extern vmCvar_t ai_showFriendlyChains;
extern vmCvar_t ai_showVisData;
extern vmCvar_t ai_showVisDataDist;
extern vmCvar_t ai_debugCoverEntityNum;
extern vmCvar_t ai_showBadPlaces;
extern vmCvar_t ai_showDodge;
extern vmCvar_t ai_noDodge;
extern vmCvar_t ai_debugMayMove;
extern vmCvar_t ai_showPaths;
extern vmCvar_t ai_debugFindPath;
extern vmCvar_t ai_debugAnimDeltas;
extern vmCvar_t ai_ShowCanshootChecks;
extern vmCvar_t ai_debugThreat;
extern vmCvar_t ai_badPathSpam;
extern vmCvar_t ai_playerNearAccuracy;
extern vmCvar_t ai_playerNearRange;
extern vmCvar_t ai_playerFarAccuracy;
extern vmCvar_t ai_playerFarRange;
extern vmCvar_t com_dumpingdxf;
extern vmCvar_t bg_duck2prone_time;
extern vmCvar_t bg_prone2duck_time;
extern vmCvar_t bg_ladder_yawcap;
extern vmCvar_t bg_prone_yawcap;
extern vmCvar_t bg_prone_softyawedge;
extern vmCvar_t bg_foliagesnd_minspeed;
extern vmCvar_t bg_foliagesnd_maxspeed;
extern vmCvar_t bg_foliagesnd_slowinterval;
extern vmCvar_t bg_foliagesnd_fastinterval;
extern vmCvar_t bg_foliagesnd_resetinterval;
extern vmCvar_t bg_fallDamageMinHeight;
extern vmCvar_t bg_fallDamageMaxHeight;
extern vmCvar_t bg_debugWeaponAnim;
extern vmCvar_t bg_debugWeaponState;
extern vmCvar_t g_connectpaths;
extern vmCvar_t g_ignorePathErrors;
extern vmCvar_t g_playerTrailTime;
extern vmCvar_t g_accuracyStanceProneMod;
extern vmCvar_t g_accuracyStanceCrouchMod;
extern vmCvar_t g_dumpAnims;
extern vmCvar_t ai_NoCriticalSections;
extern vmCvar_t ai_disableSpawn;
extern vmCvar_t g_changelevel_time;
extern vmCvar_t g_lastSaveGame;
extern vmCvar_t g_internalSaveGame;
extern vmCvar_t g_friendlyfireDist;
extern vmCvar_t g_friendlyfireUseDist;
extern vmCvar_t g_friendlyfireUseTime;
extern vmCvar_t g_useGear;
extern vmCvar_t g_languagewarnings;
extern vmCvar_t g_languagewarningsaserrors;
void        G_EndGame( void );
void        G_UpdateFriendlyOverlay( gentity_t *ent );
void        G_Weapon_CheckFriendlyFireUse( playerState_t *ps );
void        G_FindTeams( void );
void        G_RegisterCvars( void );
void        G_FreeEntities( void );
void        G_LoadAnimTreeInstances( void );
void        G_UpdateActorCorpses( void );
void        G_ClearLowHunk( void );
int         G_InitGame( int randomSeed, int restart, int savegame, int checksumFeed );
void        G_ShutdownGame( int freeScripts );
void        G_ChangeLevel( void );
void        G_CheckReloadStatus( void );
void        ShowEntityInfo( void );
void        G_DrawEntityBBoxes( void );
void        DebugDumpAnims( void );
void        G_LoadLevel( int savegame );
void        G_CheckLoadGame( int loadGame, int checksum );
void        G_XAnimUpdateEnt( gentity_t *ent );
void        G_RunFrameForEntity( gentity_t *ent );
void        G_RunPreFrame( void );
void        G_RunThink( gentity_t *ent );
void        G_RunFrame( qboolean bComplete, int endTime );

extern vmCvar_t g_entinfo_scale;
extern vmCvar_t g_entinfo_maxdist;

//
// g_misc.cpp
//
#define MAX_TURRETS             32

// msec between turret thinks
#define TURRET_FRAMETIME        50

// turretInfo_t.flags
#define TURRET_AI               0x0001  // an AI gunner works it
#define TURRET_AUTO             0x0002  // picks its own targets
#define TURRET_FIRING           0x0004  // startFiring() .. stopFiring()
#define TURRET_HASTARGET        0x0008
#define TURRET_TARGETPOS        0x0040  // targetPos is being aimed at
#define TURRET_TARGETBEHIND     0x0080  // the last aimed shot went behind the muzzle
#define TURRET_TELEPORT         0x0800  // toggle EF_TELEPORT_BIT on the next aim
#define TURRET_PLAYERUSABLE     0x1000

// gentity_t.pTurretInfo points at one of the fixed pool (level.turrets);
// G_SpawnTurret takes the first free slot and G_FreeTurret releases it
typedef struct turretInfo_s {
	int inuse;
	int state;                      // 0 idle, 1 firing, 2 aiming; turretstatechange
	unsigned int flags;             // TURRET_*; 0x100/0x200/0x400 drive the pitch return
	int fireTime;                   // msec until it can fire again
	gentity_t   *manualTarget;      // setTargetEntity() from the script
	gentity_t   *target;            // the entity being aimed at
	vec3_t targetPos;
	int targetTime;                 // level.time target was set
	vec3_t missPos;                 // walked in from while convergenceTime runs
	float arcmin[2];                // pitch, yaw ("toparc", "rightarc"), <= 0
	float arcmax[2];                // pitch, yaw ("bottomarc", "leftarc"), >= 0
	float initialYawMin;            // arcmin[1] as spawned
	float initialYawMax;            // arcmax[1] as spawned
	float dropPitch;                // -90 until turret_think_init traces for it
	int convergenceTime;            // msec
	float maxRangeSquared;
	struct sentient_s   *targetSentient;
	int stance;                     // weaponFileInfo_t.stance
	int prevStance;                 // -1 none, 0 stand, 1 crouch, 2 prone
	int fireSndDelay;               // counts the sustained-fire loop down
	float accuracy;                 // 0 .. 1
	vec3_t userOrigin;              // where the player is put back
	int lastSentient;               // turret_findBestTarget's round robin, -1 to restart
	team_t eTeam;                   // setTurretTeam()
	vec3_t originError;             // a gunner's animscripted offset, worked off by G_ReduceOriginError
	vec3_t anglesError;
	float pitchCap;
	byte fireSnd;                   // sound alias index
	byte stopSnd;                   // sound alias index
} turretInfo_t;

extern turretInfo_t g_turrets[MAX_TURRETS];

void        SP_info_camp( gentity_t *self );
gentity_t   *G_SpawnSoundBlend( void );
void        G_SetSoundBlend( gentity_t *ent, int alias0, int alias1, float lerp );
qboolean    turret_IsFiring( gentity_t *ent );
void        turret_ClearTargetEnt( gentity_t *ent );
qboolean    turret_ReturnToDefaultPos( gentity_t *ent, int useWeaponRates );
void        turret_shoot( gentity_t *self );
void        turret_SetTargetEnt( gentity_t *self, gentity_t *ent );
void        turret_think_auto_nonai( gentity_t *self );
qboolean    turret_think_auto( gentity_t *self, struct actor_s *actor );
qboolean    turret_think_manual( gentity_t *self, struct actor_s *actor );
void        SP_turret_XAnimPrecache( const char *classname );

void        SetClientOrigin( gentity_t *ent, const vec3_t origin );
float       PM_FloatAbs( float value );

// actor_turret.cpp, actor_aim.cpp
void        Actor_StopUseTurret( struct actor_s *self );
void        Actor_DetachTurret( struct actor_s *self );
void        Actor_HitTarget( weaponParms *wp, const float *target, float *forward );
void        Actor_MissTarget( weaponParms *wp, const float *target, float *forward );

// g_scr_main.cpp
void        GScr_LoadSingleAnimScript( struct scr_animscript_s *pAnimScript, const char *name );

//
// g_save.cpp
//
// how a savegame converts a field of a saved structure
typedef enum {
	SF_NONE,
	SF_STRING,              // const string
	SF_ENTITY,              // gentity_t *
	SF_ITEM,                // gitem_t *
	SF_CLIENT,              // gclient_t *
	SF_ACTOR,               // actor_t *
	SF_SENTIENT,            // sentient_t *
	SF_VEHICLE,             // scr_vehicle_t *
	SF_TURRETINFO,          // turretInfo_t *
	SF_THREAD,              // script thread
	SF_ANIMSCRIPT,
	SF_PATHNODE,            // pathnode_t *
	SF_ANIMTREE,            // XAnim *
	SF_TAGINFO,             // tagInfo_t *, saved after the structure
	SF_ANIMSCRIPTED,        // animscripted_t *, saved after the structure
	SF_MODELINDEX           // saved as is
} saveFieldtype_t;

typedef struct {
	int ofs;
	saveFieldtype_t type;
} saveField_t;

extern const saveField_t gentitySaveFields[];
extern const saveField_t gclientSaveFields[];
extern const saveField_t actorSaveFields[];
extern const saveField_t sentientSaveFields[];

// name is the savegame's file name; a NULL screenShot has the client take one
int         G_SaveGame( const char *name, const char *description, const char *screenShot, int checksum );
void        G_LoadRead( void *buffer, int len );
void        G_SaveWriteError( void );
void        Scr_FreeActorFields( struct actor_s *actor );
void        Scr_FreeSentientFields( struct sentient_s *sentient );

// the cvars the savegame keeps
extern vmCvar_t g_gameskill;
extern vmCvar_t cg_weaponSelect;
extern vmCvar_t cg_weaponSelectTime;
extern vmCvar_t cl_run;
extern vmCvar_t cl_stance;
extern vmCvar_t cg_deadscreen_backdrop;
extern vmCvar_t cg_deadscreen_levelname;
extern vmCvar_t cg_victoryscreen_backdrop;
extern vmCvar_t cg_victoryscreen_levelname;

// spawn functions
void        SP_info_player_start( gentity_t *ent );
void        SP_info_notnull_big( gentity_t *self );
void        SP_trigger_friendlychain( gentity_t *ent );
void        SP_props_skyportal( gentity_t *ent );
void        SP_sound_blend( gentity_t *ent );
void        SP_script_vehicle( gentity_t *ent );
void        SP_script_vehicle_collmap( gentity_t *ent );

// the pathnode script fields (pathnode.cpp)
typedef struct pathnode_field_s {
	const char *name;
	int ofs;
	fieldtype_t type;
	void ( *getter )( struct pathnode_s *node, int fieldnum );
} pathnode_field_t;
extern pathnode_field_t pathnodeFields[];

// g_client_fields.cpp
typedef struct client_fields_s client_fields_t;
typedef void ( *ScriptCallbackClient )( gclient_t *client, gclient_t *self, const client_fields_t *field );

// one row of clientFields[]; unlike field_t it has a getter as well
// as a setter
struct client_fields_s {
	const char *name;
	int ofs;
	fieldtype_t type;
	ScriptCallbackClient setter;    // NULL falls through to Scr_SetGenericField
	ScriptCallbackClient getter;    // NULL falls through to Scr_GetGenericField
};

void        GScr_AddFieldsForClient( unsigned short classnum );
void        Scr_SetClientField( gclient_t *client, int fieldnum );
void        Scr_GetClientField( gclient_t *client, int fieldnum );

// g_vehicle_path.cpp

// the script object id of a class: g_scr_data.classMap[classnum].id
#define SCR_CLASSMAP_ID( classnum ) \
	( ( (scr_classStruct_t *)( (byte *)g_scr_data.classMap + ( classnum ) * sizeof( scr_classStruct_t ) ) )->id )

// a point on a vehicle path, an info_vehicle_node(_rotate)
typedef struct vehicle_node_t {
	unsigned short name;            // "targetname"
	unsigned short target;          // "target", the next node
	short index;                    // node number, also the script object number
	int rotate;                     // info_vehicle_node_rotate: the vehicle takes the node angles
	float speed;                    // "speed", units per second; < 0 when not given
	float lookAhead;                // "lookahead", seconds; < 0 when not given
	vec3_t origin;
	vec3_t dir;                     // normalized, to the next node
	vec3_t angles;                  // M_PI in every component when not given
	float length;                   // to the next node
	short nextIdx;                  // -1 for none
	short prevIdx;
} vehicle_node_t;

typedef struct {
	const char *name;
	int ofs;
	fieldtype_t type;
} vehicle_node_field_t;

#define VNFOFS( x )             ( (int)&( ( (vehicle_node_t *)0 )->x ) )

// where a vehicle is along its path
typedef struct vehicle_pathpos_t {
	short nodeIdx;                  // the node the current segment starts at
	short endOfPath;
	float frac;                     // along the segment
	float speed;
	float lookAhead;
	float slide;                    // 1 keeps the node angles, 0 follows the path
	vec3_t origin;
	vec3_t angles;
	vec3_t lookPos;
	vehicle_node_t switchNode[2];   // a switch node and the node it replaces
} vehicle_pathpos_t;

extern vmCvar_t g_vehicleDrawPath;

void        SP_info_vehicle_node( int rotate );
void        Scr_GetVehicleNodeField( int nodeIndex, int fieldnum );
void        G_InitVehiclePaths( void );
void        G_FreeVehiclePaths( void );
void        G_FreeVehiclePathsScriptInfo( void );
void        G_SetupVehiclePaths( void );
void        G_DrawVehiclePaths( void );
void        G_VehInitPathPos( vehicle_pathpos_t *vpp );
void        G_VehFreePathPos( vehicle_pathpos_t *vpp );
void        G_VehSetUpPathPos( vehicle_pathpos_t *vpp, short nodeIdx );
int         G_VehUpdatePathPos( vehicle_pathpos_t *vpp, short reportNode );
void        G_VehSetSwitchNode( vehicle_pathpos_t *vpp, short srcNodeIdx, short dstNodeIdx );
short       GScr_GetVehicleNodeIndex( unsigned int paramIndex );
void        GScr_AddFieldsForVehicleNode( void );
void        GScr_GetVehicleNode( void );
void        GScr_GetVehicleNodeArray( void );
void        GScr_GetAllVehicleNodes( void );
float       AngleNormalize360Accurate( float angle );
// com_math.c
vec_t       _DotProduct( const vec3_t v1, const vec3_t v2 );
void        _VectorAdd( const vec3_t veca, const vec3_t vecb, vec3_t out );

// g_scr_main.cpp
void        Scr_SetOrigin( gentity_t *ent, int fieldnum );
void        Scr_SetAngles( gentity_t *ent, int fieldnum );
void        Scr_SetHealth( gentity_t *ent, int fieldnum );

// g_save.cpp
void        Scr_FreeEntityFields( gentity_t *ent );
void        G_SavePersistent( const char *mapname );

//
// g_actor_prone.cpp
//
actor_prone_info_t *G_GetClientActorProneInfoFromEntNum( int entnum );

//
// g_scr_vehicle.cpp
//
#define MAX_VEHICLES            32
#define MAX_VEHICLE_INFO        32      // one per vehicles/ file
#define VEH_MAX_WHEELS          6
#define VEH_MAX_FLASH_TAGS      4

#define MPH_TO_UPS              17.6f   // miles per hour to units per second

typedef enum {
	VEH_4WHEEL,
	VEH_TANK,
	VEH_PLANE,
	VEH_BOAT,
	VEH_ARTILLERY,

	VEH_NUM_TYPES
} vehicleType_t;

// a vehicles/ file
typedef struct vehicle_info_t {
	char name[64];
	short type;                     // vehicleType_t
	qboolean steerWheels;
	qboolean texureScroll;
	qboolean quadBarrel;            // the turret fires two flashes at a time, alternating pairs
	qboolean bulletDamage;
	qboolean grenadeDamage;
	qboolean projectileDamage;
	float texureScrollScale;
	float maxSpeed;                 // units per second, given in mph
	float accel;
	float rotRate;
	float rotAccel;
	float maxBodyPitch;
	float maxBodyRoll;
	float collisionDamage;
	float collisionSpeed;
	float suspensionTravel;
	char turretWeapon[64];
	float turretHorizSpanLeft;
	float turretHorizSpanRight;
	float turretVertSpanUp;
	float turretVertSpanDown;
	float turretRotRate;
	char sndNames[6][64];           // low / high idle, low / high engine, turret spin / stop
	byte sndIndices[6];
	float engineSndSpeed;
} vehicle_info_t;

// the vehicle body as the physics moves it
typedef struct vehicle_physic_t {
	vec3_t origin;
	vec3_t prevOrigin;
	vec3_t angles;
	vec3_t prevAngles;
	vec3_t vel;                     // world space
	vec3_t localVel;                // forward, left, up
	vec3_t rotVel;
	float wheelZVel[VEH_MAX_WHEELS];
	float wheelZPos[VEH_MAX_WHEELS];
	int wheelSurfType[VEH_MAX_WHEELS];
} vehicle_physic_t;

// how a path vehicle picks its speed
enum {
	VEH_SPEED_PATH,                 // the path node speeds
	VEH_SPEED_SET,                  // setspeed()
	VEH_SPEED_RESUME                // resumespeed(): back to the path speed
};

// turret rotation, for the spin / stop sounds
enum {
	VEH_TURRET_STILL,
	VEH_TURRET_STOPPED,
	VEH_TURRET_MOVING
};

typedef struct scr_vehicle_s {
	vehicle_pathpos_t pathPos;
	vehicle_physic_t phys;
	int entNum;                     // ENTITYNUM_NONE for a free slot
	short infoIdx;
	short waitNode;                 // notify "reached_wait_node" when passing it
	float waitSpeed;                // notify "reached_wait_speed" when crossing it, < 0 for none
	int fireTime;                   // msec until the turret can fire again
	qboolean altBarrel;             // quad barrel: fire the second pair next
	int turretState;
	qboolean onCompass;
	float barrelLength;             // tag_barrel to tag_flash
	qboolean turretBlocked;         // the barrel is inside something
	int speedMode;
	float targetSpeed;
	float speedAccel;
	float pathTime;                 // path updates owed, at the path speed
	qboolean hasTarget;
	int targetEnt;
	vec3_t targetOrigin;
	vec3_t targetOffset;            // from targetEnt
	float joltDir[2];               // body pitch, roll
	float joltTime;
	float joltWave;                 // degrees
	float joltSpeed;                // the max speed while jolted
	float joltDecel;
	qboolean engineSndOn;
	int idleSndEnt;                 // sound blend entities
	int engineSndEnt;
	float idleSndLerp;
	float engineSndLerp;
	int playerBone;                 // tag_player
	int detachBone;                 // tag_detach
	int popoutBone;                 // tag_popout
	int bodyBone;                   // tag_body
	int turretBone;                 // tag_turret
	int barrelBone;                 // tag_barrel
	int flashBones[VEH_MAX_FLASH_TAGS];
	int wheelBones[VEH_MAX_WHEELS];
	int targetBlocked;              // the turret can't see targetEnt
} scr_vehicle_t;

extern vmCvar_t g_vehicleDebug;
extern vmCvar_t g_vehicleTexScrollScale;

void        Axis4ToAngles( const float matrix[3][4], vec3_t angles );

void        G_ParseScrVehicleInfo( void );
void        G_InitScrVehicles( void );
void        G_SetupScrVehicles( void );
void        G_FreeScrVehicles( void );
void        G_SpawnVehicle( gentity_t *ent, const char *vehicleType, qboolean levelSpawn );
void        G_FreeVehicle( gentity_t *ent );
void        G_FreeVehicleRefs( gentity_t *ent );
void        G_VehicleClientThink( void );
short       G_GetVehicleInfoIndex( const char *name );
const char  *G_GetVehicleInfoName( short index );
void        GScr_GetNumVehicles( void );
void        GScr_PrecacheVehicle( void );
gentity_t   *G_IsVehicleUnusable( gentity_t *player );
void        G_VehiclePopOut( gentity_t *player );
int         G_GetTankIndex( int entnum );
int         G_GetClientTankIndex( int entnum );
int         G_GetTankEntNum( int tankIndex );
int         G_GetNonPVSTankInfo( const vec3_t origin, int lastEntnum );
BuiltinMethod ScriptVehicle_GetMethod( const char **pName );

//
// g_spawn.cpp
//
void        Scr_SetGenericField( void *base, int type, int ofs );
void        Scr_GetGenericField( void *base, int type, int ofs );
void        Scr_FreeHudElem( game_hudelem_t *elem );
void        Scr_AddHudElem( game_hudelem_t *elem );
game_hudelem_t *Scr_GetHudElem( unsigned int num );

//
// g_svcmds.cpp
//
qboolean    ConsoleCommand( void );

//
// g_utils.cpp
//
int         G_FindConfigstringIndex( const char *name, int start, int max, qboolean create,
									 const char *fieldname );
int         G_LocalizedStringIndex( const char *name );
int         G_ShaderIndex( const char *name );
int         G_ModelIndex( const char *name );
XModel      *G_GetModel( int modelIndex );
const char  *G_ModelName( int modelIndex );
int         G_EffectIndex( const char *name );
int         G_ShellShockIndex( const char *name );
void        G_DObjCalcPose( gentity_t *ent );


//
// g_syscalls.cpp
//
float       IntAsFloat( int x );
int         PASSFLOAT( float x );

void trap_Printf( const char *fmt );
void trap_Error( const char *fmt );
void trap_Error_Localized( const char *fmt );
void trap_Endgame( void );
int trap_Milliseconds( void );
int trap_Argc( void );
void trap_Argv( int n, char *buffer, int bufferLength );
void *trap_Hunk_AllocInternal( int size );
void *trap_Hunk_AllocLowInternal( int size );
void *trap_Hunk_AllocAlignInternal( int size, int align );
void *trap_Hunk_AllocLowAlignInternal( int size, int align );
void *trap_Hunk_AllocateTempMemoryInternal( int size );
void trap_Hunk_FreeTempMemoryInternal( void *buf );
void trap_Hunk_ClearToMarkLow( void );
int trap_FS_FOpenFile( const char *qpath, fileHandle_t *f, fsMode_t mode );
void trap_FS_Read( void *buffer, int len, fileHandle_t f );
int trap_FS_Write( const void *buffer, int len, fileHandle_t f );
void trap_InitSave( void );
void trap_ShutdownSave( void );
int trap_SaveWrite( const void *buffer, int len );
int trap_GetBuildNumber( void );
int trap_SaveEffects( void );
int trap_RestoreEffects( unsigned char *buf, int len );
int trap_SaveSounds( void );
void trap_RestoreSounds( void *buf, int len );
int trap_SaveGameMessages( void );
int trap_RestoreGameMessages( void *buf, int len );
int trap_SaveCgameState( void );
int trap_RestoreCgameState( void *buf, int len );
void trap_FS_Rename( const char *from, const char *to );
void trap_FS_FCloseFile( fileHandle_t f );
void trap_FS_CopyFiles( const char *from, const char *to );
void trap_FS_DeleteFile( const char *filename );
int trap_FS_GetFileList( const char *path, const char *extension, char *listbuf, int bufsize );
void trap_SendConsoleCommand( int exec_when, const char *text );
void trap_Cvar_Register( vmCvar_t *cvar, const char *var_name, const char *value, int flags );
void trap_Cvar_Update( vmCvar_t *cvar );
void trap_Cvar_Set( const char *var_name, const char *value );
void trap_Cvar_SetVar( vmCvar_t *cvar, const char *value );
int trap_Cvar_VariableIntegerValue( const char *var_name );
float trap_Cvar_VariableValue( const char *var_name );
void trap_Cvar_VariableStringBuffer( const char *var_name, char *buffer, int bufsize );
void trap_LocateGameData( gentity_t *gEnts, int numGEntities, int sizeofGEntity_t, gclient_t *clients, int sizeofGClient );
void trap_LocateGamePersistentData( void *data, int size );
void trap_SendServerCommand( int clientNum, const char *text );
void trap_SetConfigstring( int num, const char *string );
void trap_GetConfigstring( int num, char *buffer, int bufferSize );
const char *trap_GetConfigstringConst( int num );
void trap_GetServerinfo( char *buffer, int bufferSize );
void trap_SetBrushModel( gentity_t *ent );
void trap_Trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentmask );
void trap_TraceCapsule( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentmask );
void trap_SightTrace( int *hitOut, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int passOwnerNum, int contentmask );
void trap_SightTraceCapsule( int *hitOut, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int passOwnerNum, int contentmask );
int trap_SightTraceToEntity( const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int entityNum, int contentmask );
void trap_CM_BoxTrace( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask );
void trap_CM_CapsuleTrace( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask );
int trap_CM_BoxSightTrace( const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask );
int trap_CM_CapsuleSightTrace( const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask );
void trap_LocationalTrace( trace_t *results, const vec3_t start, const vec3_t end, int passEntityNum, int contentmask, const byte *dobjTracePartState );
int trap_PointContents( const vec3_t point, int passEntityNum, int contentmask );
int trap_InPVS( const vec3_t p1, const vec3_t p2 );
int trap_InPVSIgnorePortals( const vec3_t p1, const vec3_t p2 );
int trap_InSnapshot( const vec3_t origin, int entityNum );
void trap_AdjustAreaPortalState( gentity_t *ent, qboolean open );
int trap_AreasConnected( int area1, int area2 );
void trap_LinkEntity( gentity_t *ent );
void trap_UnlinkEntity( gentity_t *ent );
int trap_EntitiesInBox( const vec3_t mins, const vec3_t maxs, int *entityList, int maxcount, int contentmask );
int trap_EntityContact( const vec3_t mins, const vec3_t maxs, const gentity_t *ent );
int trap_EntityContactCapsule( const vec3_t mins, const vec3_t maxs, const gentity_t *ent );
void trap_GetUsercmd( int clientNum, usercmd_t *cmd );
void trap_SetNextUsercmdButtonsAndWeapons( int clientNum, int buttons, int weapon );
qboolean trap_GetEntityToken( char *buffer, int bufferSize );
void trap_AddDebugString( const vec3_t origin, const vec3_t color, float scale, const char *text );
void trap_AddDebugLine( const vec3_t start, const vec3_t end, const vec3_t color, int depthTest, int duration );
int trap_RealTime( void *qtime );
void trap_SnapVector( float *v );
int trap_Com_SoundAliasString( const char *name );
int trap_Com_PickSoundAlias( const char *name );
int trap_Com_SoundAliasIndex( void *alias );
int trap_SurfaceTypeFromName( const char *name );
const char *trap_SurfaceTypeToName( int surfaceType );
void *trap_Z_MallocInternal( int size );
void trap_Z_FreeInternal( void *ptr );
void trap_SavePathLump( const void *data, int size );
int trap_ReadPaths( void **data );
void trap_FreePaths( void );
XAnimTree *trap_XAnimCreateTree( XAnim *anims );
XAnimTree *trap_XAnimCreateSmallTree( XAnim *anims );
void trap_XAnimFreeSmallTree( XAnimTree *tree );
XModel *trap_XModelGet( const char *name );
void trap_DObjCreate( DObjModel *models, unsigned short modelCount, XAnimTree *tree, int handle, unsigned short scrNotifyId );
void trap_SafeDObjFree( int handle, unsigned int releaseTree );
qboolean trap_DObjExists( gentity_t *ent );
XAnim *trap_XAnimGetAnims( const XAnimTree *tree );
scr_anim_t trap_XAnimGetRoot( const XAnimTree *tree );
void trap_XAnimClearTreeGoalWeights( XAnimTree *tree, scr_anim_t anim, float goalWeight );
void trap_XAnimClearGoalWeight( XAnimTree *tree, int animIndex, float goalWeight );
void trap_XAnimClearTreeGoalWeightsStrict( XAnimTree *tree, scr_anim_t anim, float goalWeight );
void trap_XAnimSetCompleteGoalWeightKnob( XAnimTree *tree, unsigned short animIndex, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
int trap_XAnimSetCompleteGoalWeightKnobAll( XAnimTree *tree, scr_anim_t anim, scr_anim_t childAnim, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
void trap_XAnimSetAnimRate( XAnimTree *tree, scr_anim_t anim, float rate );
void trap_XAnimSetTime( XAnimTree *tree, int animIndex, float time );
void trap_XAnimSetGoalWeightKnob( XAnimTree *tree, scr_anim_t anim, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
void trap_XAnimClearTree( XAnimTree *tree );
int trap_XAnimHasTime( scr_anim_t anim );
int trap_XAnimIsPrimitive( scr_anim_t anim );
float trap_XAnimGetLengthSeconds( scr_anim_t anim );
void trap_XAnimSetCompleteGoalWeight( XAnimTree *tree, scr_anim_t anim, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
void trap_XAnimSetGoalWeight( XAnimTree *tree, scr_anim_t anim, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
void trap_XAnimCalcAbsDelta( XAnimTree *tree, scr_anim_t anim, float *deltaRot, float *deltaMove );
void trap_XAnimCalcDelta( XAnimTree *tree, unsigned short animIndex, float *deltaPos, void *deltaQuat, int animIndexEnd );
void trap_XAnimGetRelDelta( scr_anim_t anim, float *deltaRot, float *deltaMove, float startTime, float endTime );
void trap_XAnimGetAbsDelta( scr_anim_t anim, float *deltaPos, void *deltaQuat, float time );
int trap_XAnimIsLooped( scr_anim_t anim );
int trap_XAnimNotetrackExists( scr_anim_t anim, unsigned short notetrack );
float trap_XAnimGetTime( XAnimTree *tree, scr_anim_t anim );
float trap_XAnimGetWeight( XAnimTree *tree, scr_anim_t anim );
void trap_DObjDumpInfo( gentity_t *ent );
qboolean trap_DObjCreateSkelForBone( gentity_t *ent, int boneIndex );
qboolean trap_DObjCreateSkelForBones( gentity_t *ent, const int *partBits );
int trap_DObjUpdateServerTime( gentity_t *ent, float serverTime, int stopOnNotetrack );
void trap_DObjInitServerTime( gentity_t *ent, float serverTime );
void trap_DObjGetHierarchyBits( gentity_t *ent, int boneIndex, int *partBits );
void trap_DObjCalcAnim( gentity_t *ent, void *partBits );
void trap_DObjCalcSkel( gentity_t *ent, void *partBits );
void trap_XAnimLoadAnimTree( int tree );
void trap_XAnimSaveAnimTree( XAnimTree *tree );
void trap_XAnimCloneAnimTree( const XAnimTree *from, XAnimTree *to );
int trap_DObjNumBones( gentity_t *ent );
int trap_DObjGetBoneIndex( gentity_t *ent, const char *boneName );
float *trap_DObjGetMatrixArray( gentity_t *ent );
void trap_DObjDisplayAnim( gentity_t *ent );
int trap_XAnimHasFinished( XAnimTree *tree, scr_anim_t anim );
int trap_XAnimGetNumChildren( scr_anim_t anim );
scr_anim_t trap_XAnimGetChildAt( scr_anim_t anim, int childIndex );
int trap_XModelNumBones( XModel *model );
unsigned short *trap_XModelGetBoneNames( XModel *model );
DObjAnimMat *trap_DObjGetRotTransArray( gentity_t *ent );
qboolean trap_DObjSetRotTransIndex( gentity_t *ent, const int *partBits, int boneIndex );
qboolean trap_DObjSetControlRotTransIndex( gentity_t *ent, const int *partBits, int boneIndex );
void trap_DObjGetBounds( gentity_t *ent, float *mins, float *maxs );
const char *trap_XAnimGetAnimName( scr_anim_t anim );
XAnimTree *trap_DObjGetTree( gentity_t *ent );
unsigned int trap_XAnimGetAnimTreeSize( XAnim *anims );
void trap_TransferDObjs( void );
void *trap_GetWeaponInfoMemory( int size, int *pPrevOwner );
void trap_FreeWeaponInfoMemory( int iSource );
void trap_ResetEntityParsePoint( void );
void trap_SetDataForFile( const char *dir, const char *name, const char *ext, void *data );
void *trap_GetDataForFile( const char *dir, const char *name, const char *ext );
int trap_GetKeyBinding( const char *command, const char **key1, const char **key2 );
void trap_IgnorePrecacheErrors( void );
void trap_SaveViewModelAnimTrees( void );
void trap_LoadViewModelAnimTrees( void );
void trap_SaveWeaponInfo( void );
void trap_LoadWeaponInfo( void );
void trap_SaveCEntity( int entnum );
void trap_LoadCEntity( int entnum );
int trap_CompressZLIB( unsigned char *dest, int *destLen, const unsigned char *source, int sourceLen );
int trap_UnCompressZLIB( unsigned char *dest, int *destLen, const unsigned char *source, int sourceLen );

// script VM imports, filled in by Scr_FarHook
extern int         ( *Scr_GetBool )( unsigned int num );
extern int         ( *Scr_GetInt )( unsigned int num );
extern scr_anim_t  ( *Scr_GetAnim )( unsigned int num, void *anims );
extern void        *( *Scr_GetAnimTree )( unsigned int num );
extern float       ( *Scr_GetFloat )( unsigned int num );
extern const char  *( *Scr_GetString )( unsigned int num );
extern unsigned short ( *Scr_GetConstString )( unsigned int num );
extern const char  *( *Scr_GetDebugString )( unsigned int num );
extern const char  *( *Scr_GetIString )( unsigned int num );
extern void        ( *Scr_GetConstIString )();
extern void        ( *Scr_GetVector )( unsigned int num, vec3_t out );
extern int         ( *Scr_GetFunc )( unsigned int num );
extern int         ( *Scr_GetType )( unsigned int num );
extern int         ( *Scr_GetPointerType )( unsigned int num );
extern unsigned int ( *Scr_GetEntityNum )( unsigned int num, int *classnum );
extern unsigned int ( *Scr_GetNumParam )( void );
extern void        ( *Scr_AddBool )( int value );
extern void        ( *Scr_AddInt )( int value );
extern void        ( *Scr_AddFloat )( float value );
extern void        ( *Scr_AddAnim )( scr_anim_t anim );
extern void        ( *Scr_AddUndefined )( void );
extern void        ( *Scr_AddEntityNum )( int entnum, int classnum );
extern void        ( *Scr_AddStruct )( void );
extern void        ( *Scr_AddString )( const char *string );
extern void        ( *Scr_AddIString )( const char *string );
extern void        ( *Scr_AddConstString )( unsigned short id );
extern void        ( *Scr_AddVector )( const float *value );
extern void        ( *Scr_AddObject )( unsigned short id );
extern void        ( *Scr_AddArray )( void );
extern void        ( *Scr_AddArrayStringIndexed )( unsigned short id );
extern void        ( *Scr_MakeArray )( void );
extern void        ( *Scr_BeginLoadScripts )( void );
extern void        ( *Scr_BeginLoadAnimTrees )();
extern void        ( *Scr_EndLoadScripts )( void );
extern void        ( *Scr_EndLoadAnimTrees )( void );
extern void        ( *Scr_PrecacheAnimTrees )( void *( *allocFn )( int size ) );
extern void        ( *Scr_FreeScripts )( int bComplete );
extern void        ( *Scr_FreeGameVariable )( int bComplete );
extern void        ( *Scr_ShutdownSystem )( int bComplete );
extern int         ( *Scr_IsSystemActive )( int bComplete );
extern void        ( *Scr_AddExecThread )();
extern void        ( *Scr_AddExecEntThreadNum )( int entnum, int classnum, int handle, unsigned int paramcount );
extern unsigned short ( *Scr_ExecThread )( unsigned int handle, unsigned int paramcount );
extern unsigned short ( *Scr_ExecEntThreadNum )( int entnum, int classnum, int handle, unsigned int paramcount );
extern int         ( *Scr_IsThreadAlive )( unsigned short thread );
extern void        ( *Scr_Error )( const char *error );
extern void        ( *Scr_ErrorWithDialogMessage )( const char *error, const char *dialogMessage );
extern void        ( *Scr_ParamError )( unsigned int num, const char *error );
extern void        ( *Scr_ObjectError )( const char *error );
extern void        ( *Scr_SetDynamicEntityField )( int entnum, int classnum, unsigned short fieldnum );
extern void        ( *Scr_FreeEntityNum )( int entnum, int classnum );
extern unsigned short ( *Scr_GetEntityId )( int entnum, int classnum );
extern void        ( *Scr_SetClassMap )( scr_classStruct_t *classMap, unsigned int count );
extern void        ( *Scr_RemoveClassMap )( void );
extern void        ( *Scr_Reserved1 )();
extern void        ( *Scr_Reserved2 )();
extern void        ( *Scr_AddClassField )( unsigned short classnum, const char *name, unsigned short fieldnum );
extern void        ( *Scr_AddFields )( const char *path, const char *extension );
extern unsigned short ( *Scr_FindField )( const char *name, int *type );
extern int         ( *Scr_GetOffset )( unsigned short classnum, const char *name );
extern void        ( *Scr_CopyEntityNum )( int sourceEntnum, int destEntnum, int classnum );
extern void        ( *Scr_Init )();
extern void        ( *Scr_Shutdown )();
extern void        ( *Scr_Abort )();
extern void        ( *Scr_SetLoading )( int loading );
extern void        ( *Scr_AllocGameVariable )( int classnum, int time );
extern void        ( *Scr_InitSystem )( void );
extern void        ( *Scr_GetChecksum )();
extern void        ( *Scr_HasSourceFiles )();
extern void        ( *Scr_SaveSource )();
extern void        ( *Scr_LoadSource )();
extern void        ( *Scr_SkipSource )();
extern void        ( *Scr_SavePre )();
extern void        ( *Scr_SavePost )();
extern void        ( *Scr_SaveShutdown )();
extern void        ( *Scr_Reserved3 )();
extern void        ( *Scr_LoadPre )();
extern void        ( *Scr_LoadShutdown )();
extern void        ( *Scr_Reserved4 )();
extern int         ( *Scr_LoadScript )( const char *scriptName );
extern void        *( *Scr_FindAnimTree )( const char *treeName );
extern void        ( *Scr_FindAnim )( const char *treeName, const char *animName, scr_anim_t *anim );
extern int         ( *Scr_GetFunctionHandle )( const char *scriptName, const char *label );
extern void        ( *Scr_FreeThread )( unsigned short thread );
extern void        ( *Scr_ConvertThreadToSave )();
extern void        ( *Scr_ConvertThreadFromLoad )();
extern void        ( *Scr_SetString )( unsigned short *dest, unsigned short id );
extern unsigned short ( *Scr_AllocString )( const char *string, unsigned int user );
extern void        ( *Scr_NotifyNum )( int entnum, int classnum, unsigned short event, unsigned int paramcount );
extern void        ( *Scr_NotifyId )();
extern const char  *( *SL_ConvertToStringImport )( unsigned short id );
extern unsigned short ( *SL_GetString )( const char *string, unsigned int user );
extern unsigned short ( *SL_GetLowercaseString )( const char *string, unsigned int user );
extern unsigned short ( *SL_FindLowercaseString )( const char *string );
extern void        ( *Scr_CreateCanonicalFilename )();
extern void        ( *Scr_SetTime )( int time );
extern void        ( *Scr_RunCurrentThreads )( void );
extern void        ( *Scr_ResetTimeout )( void );
extern int         ( *Scr_GetAnimsIndex )( XAnim *anims );
extern void        ( *Scr_GetAnims )();
extern void        *( *MT_Alloc )( int size, int type );
extern void        ( *MT_Free )( void *p, int size );

const char *SL_ConvertToString( unsigned short id );

typedef struct scr_const_s {
	unsigned short active;
	unsigned short angle_deltas;
	unsigned short animdone;
	unsigned short bodyque;
	unsigned short claimed;
	unsigned short combat;
	unsigned short count;
	unsigned short current;
	unsigned short crouch;
	unsigned short crowbar;
	unsigned short damage;
	unsigned short death;
	unsigned short deathplant;
	unsigned short disconnected;
	unsigned short dlight;
	unsigned short done;
	unsigned short empty;
	unsigned short enemy;
	unsigned short enemyhidden;
	unsigned short enemyvisible;
	unsigned short entity;
	unsigned short face_angle;
	unsigned short face_current;
	unsigned short face_default;
	unsigned short face_direction;
	unsigned short face_enemy;
	unsigned short face_enemy_or_motion;
	unsigned short face_enemy_with_offset;
	unsigned short face_goal;
	unsigned short face_motion;
	unsigned short face_point;
	unsigned short fraction;
	unsigned short failed;
	unsigned short flamebarrel;
	unsigned short func_door;
	unsigned short func_door_rotating;
	unsigned short func_rotating;
	unsigned short func_tramcar;
	unsigned short goal;
	unsigned short gravity;
	unsigned short grenade;
	unsigned short grenade_danger;
	unsigned short info_notnull;
	unsigned short info_player_deathmatch;
	unsigned short invisible;
	unsigned short key1;
	unsigned short key2;
	unsigned short killanimscript;
	unsigned short left;
	unsigned short max_time;
	unsigned short menuresponse;
	unsigned short min_energy;
	unsigned short min_time;
	unsigned short mortar;
	unsigned short movedone;
	unsigned short movesuppressed;
	unsigned short noclass;
	unsigned short noclip;
	unsigned short noenemy;
	unsigned short nogravity;
	unsigned short noncombat;
	unsigned short normal;
	unsigned short occupied;
	unsigned short pain;
	unsigned short pickup;
	unsigned short player;
	unsigned short position;
	unsigned short prone;
	unsigned short reached_end_node;
	unsigned short reached_wait_node;
	unsigned short reached_wait_speed;
	unsigned short right;
	unsigned short rocket;
	unsigned short rotatedone;
	unsigned short sound_blend;
	unsigned short script_brushmodel;
	unsigned short script_model;
	unsigned short script_origin;
	unsigned short script_vehicle;
	unsigned short script_vehicle_corpse;
	unsigned short script_vehicle_collmap;
	unsigned short front_left;
	unsigned short front_right;
	unsigned short back_left;
	unsigned short back_right;
	unsigned short middle_left;
	unsigned short middle_right;
	unsigned short scriptcamera;
	unsigned short spawned;
	unsigned short stand;
	unsigned short suppressed;
	unsigned short surfacetype;
	unsigned short tag_engine1;
	unsigned short tag_engine2;
	unsigned short target_location;
	unsigned short target_script_trigger;
	unsigned short tempEntity;
	unsigned short muzzleEntity;
	unsigned short touch;
	unsigned short trigger;
	unsigned short trigger_use;
	unsigned short trigger_damage;
	unsigned short trigger_lookat;
	unsigned short truck_cam;
	unsigned short turret_fire;
	unsigned short turret_on_target;
	unsigned short turret_on_vistarget;
	unsigned short worldspawn;
	unsigned short xmodel_airborne;
	unsigned short xmodel_wehrmacht;
	unsigned short auto_ai;
	unsigned short auto_nonai;
	unsigned short manual;
	unsigned short manual_ai;
	unsigned short turretstatechange;
	unsigned short turretownerchange;
	unsigned short nophysics;
	unsigned short none;
	unsigned short obstacle;
	unsigned short world;
	unsigned short groundEntChanged;
	unsigned short custom;
} scr_const_t;

extern scr_const_t scr_const;

unsigned short GScr_AllocString( const char *string );
void        GScr_LoadConsts( void );


BuiltinFunction Scr_GetFunction( const char **pName, int *pDeveloper );
BuiltinMethod Scr_GetMethod( const char **pName, int *pDeveloper );
void        Scr_SetObjectField( int classnum, int objectNum, int fieldnum );
void        Scr_GetObjectField( int classnum, int objectNum, int fieldnum );
int         Scr_LoadRead( int len );
void        *Scr_FarHook( void *scrImports );

// q_shared.c, q_parse.c
float Com_Clamp( float min, float max, float value );
char *Com_SkipPath( char *pathname );
void Com_StripExtension( const char *in, char *out );
void Com_StripFilename( char *in, char *out );
void Com_DefaultExtension( char *path, int maxSize, const char *extension );
void Com_BeginParseSession( const char *name );
void Com_EndParseSession( void );
void Com_ResetParseSessions( void );
char *Com_Parse( char **data_p );
char *Com_ParseExt( char **data_p, qboolean allowLineBreaks );
qboolean Com_BitCheck( const int array[], int bitNum );
void Com_BitSet( int array[], int bitNum );
void Com_BitClear( int array[], int bitNum );

void Swap_Init( void );
short BigShort( short l );
short LittleShort( short l );
int BigLong( int l );
int LittleLong( int l );
float BigFloat( float l );
float LittleFloat( float l );

int Q_isprint( int c );
int Q_islower( int c );
int Q_isupper( int c );
int Q_isalpha( int c );
int Q_isnumeric( int c );
int Q_isalphanumeric( int c );
int Q_isnamechar( int c );
char *Q_strrchr( const char *string, int c );
void Q_strncpyz( char *dest, const char *src, int destsize );
int Q_stricmpn( const char *s1, const char *s2, int n );
int Q_strncmp( const char *s1, const char *s2, int n );
int Q_stricmp( const char *s1, const char *s2 );
char *Q_strlwr( char *s1 );
char *Q_strupr( char *s1 );
void Q_strcat( char *dest, int size, const char *src );
char *Q_CleanStr( char *string );
char Q_CleanCharacter( char c );
int Q_strncasecmp( char *s1, char *s2, int n );
int Q_strcasecmp( char *s1, char *s2 );
int QDECL Com_sprintf( char *dest, int size, const char *fmt, ... );
char *QDECL va( char *format, ... );
float *tv( float x, float y, float z );

char *Info_ValueForKey( const char *s, const char *key );
void Info_NextPair( const char **head, char *key, char *value );
void Info_RemoveKey( char *s, const char *key );
void Info_RemoveKey_Big( char *s, const char *key );
qboolean Info_Validate( const char *s );
void Info_SetValueForKey( char *s, const char *key, const char *value );
void Info_SetValueForKey_Big( char *s, const char *key, const char *value );

float GetLeanFraction( float f );
float UnGetLeanFraction( float f );
void AddLeanToPosition( float *pos, float yaw, float leanFrac, float leanDist, float scale );
void OrientationPosToWorldPos( const orientation_t *orient, const float *pos, float *out );
void OrientationDirToWorldDir( const orientation_t *orient, const float *dir, float *out );
void OrientationPosFromWorldPos( const orientation_t *orient, const float *worldPos, float *out );
void OrientationDirFromWorldDir( const orientation_t *orient, const float *worldDir, float *out );

// com_math.c
float __fsqrt( float number );
void SinCos( float radians, float *sinOut, float *cosOut );
void SinCos_double( double radians, double *sinOut, double *cosOut );
int Q_log2( int val );
float Q_acos( float c );
signed char ClampChar( int i );
signed short ClampShort( int i );

int RandomInt( int *seed );
float RandomFloat( int *seed );
float CRandomFloat( int *seed );
void gunrandom( float *outX, float *outY );

byte DirToByte( vec3_t dir );
void ByteToDir( int b, vec3_t dir );

int VectorCompare( const vec3_t v1, const vec3_t v2 );
vec_t VectorDistance( const vec3_t p1, const vec3_t p2 );
vec_t VectorDistanceSquared( const vec3_t p1, const vec3_t p2 );
vec_t VectorDistance2D( const vec3_t p1, const vec3_t p2 );
vec_t VectorDistanceSquared2D( const vec3_t p1, const vec3_t p2 );
void Perp2D( vec3_t out, const vec3_t in );
vec_t VectorNormalize2D( float *v );
vec_t VectorNormalize4D( vec4_t v );
void VectorNormalizeFast( vec3_t v );
vec_t VectorNormalize2( const vec3_t v, vec3_t out );
void VectorInverse( vec3_t v );
void Vector4Scale( const vec4_t in, vec_t scale, vec4_t out );
vec_t VectorMax( const vec3_t v );
void _Vector5Add( const float *a, const float *b, float *out );
void _Vector5Scale( const float *in, float scale, float *out );
void _Vector53Copy( const vec3_t in, vec3_t out );
void VectorRotate( vec3_t in, vec3_t matrix[3], vec3_t out );
void PerpendicularVector( vec3_t dst, const vec3_t src );
void RotatePointAroundVector( vec3_t dst, const vec3_t dir, const vec3_t point,
							  float degrees );
void RotateAroundDirection( vec3_t axis[3], float yaw );
void MakeNormalVectors( const vec3_t forward, vec3_t right, vec3_t up );

float vectoyaw( const vec3_t vec );
float vectosignedyaw( const vec3_t vec );
float vectopitch( const vec3_t vec );
float vectosignedpitch( const vec3_t vec );
void vectoangles( const vec3_t value1, vec3_t angles );
void vectosignedangles( const vec3_t value1, vec3_t angles );

void MatrixMultiply( float in1[3][3], float in2[3][3], float out[3][3] );
float AngleMod( float a );
float LerpAngle( float from, float to, float frac );
float AngleSubtract( float a1, float a2 );
void AnglesSubtract( const vec3_t v1, const vec3_t v2, vec3_t v3 );
float AngleNormalize360( float angle );
float AngleNormalize180( float angle );
float AngleDelta( float angle1, float angle2 );
float RadiusFromBounds( const vec3_t mins, const vec3_t maxs );
void ClearBounds( vec3_t mins, vec3_t maxs );
void AddPointToBounds( const vec3_t v, vec3_t mins, vec3_t maxs );
void AxisClear( vec3_t axis[3] );
void AxisCopy( vec3_t in[3], vec3_t out[3] );
void AnglesToAxis( const vec3_t angles, vec3_t axis[3] );
void YawVectors( float yaw, vec3_t forward, vec3_t right );
void YawToAxis( float yaw, vec3_t axis[3] );
void VectorAngleMultiply( vec3_t v, float degrees );
void AxisToAngles( const vec3_t axis[3], vec3_t angles );
void AxisToSignedAngles( const vec3_t axis[3], vec3_t angles );
void MatrixTransformVector43( const vec3_t in, const float m[], vec3_t out );
void MatrixInverseOrthogonal43( const float in[12], float out[12] );
void MatrixMultiply43( const float in1[4][3], const float in2[4][3], float out[4][3] );
float *DObjSkelMatrixMultiply43( const float in2[16], float in1[12], float out[12] );
float *DObjSkel2MatrixMultiply43( const float in2[16], float in1[12], float out[16] );
float *MatrixTransposeTransformVector( const vec3_t in, float m[12], vec3_t out );
void QuatMultiply( const float b[4], const float a[4], float out[4] );
void PitchToQuaternion( float q[4], float degrees );
void YawToQuaternion( float q[4], float degrees );
void RollToQuaternion( float degrees, float q[4] );
void MatrixMultiplyEquals( const float left[3][3], float inout[3][3] );
void MatrixMultiply34( const float left[3][4], const float right[3][4], float out[3][4] );
void MatrixTranspose( const float in[9], float out[9] );
float *MatrixTransformVector( const vec3_t in, float m[9], vec3_t out );
void QuatToMatrix( float quatAndMatrix[9] );
float RotationToYaw( const float v[2] );

qboolean PlaneFromPoints( vec4_t plane, const vec3_t a, const vec3_t b, const vec3_t c );
void ProjectPointOnPlane( vec3_t dst, const vec3_t p, const vec3_t normal );
int BoxOnPlaneSide( const vec3_t emins, const vec3_t emaxs, cplane_t *p );

void VectorRotateAngles( const vec3_t in, const vec3_t angles, vec3_t out );
void VectorPolar( vec3_t out, float radius, float angle );
float PitchForYawOnNormal( float yawDegrees, const vec3_t vec );

void Rand_Init( int seed );
float flrand( float lo, float hi );
int irand( int lo, int hi );
extern int holdrand;


//
// g_animscripted.cpp
//
// the state of an animscripted() run, hung off gentity_t.scripted
typedef struct animscripted_s {
	vec3_t axis[4];                 // where the animation starts: three axis rows then the origin
	vec3_t originError;             // eased out over time by G_ReduceOriginError
	vec3_t anglesError;             // eased out over time by G_ReduceAnglesError
	scr_anim_t anim;                // 0 once it has finished
	scr_anim_t root;                // the node the animation took over
	qboolean bStarted;              // the first G_Animscripted_Think has run
	qboolean bDeathPlant;           // "deathplant": keep the corpse on the ground
	float fHeightOfs;               // ground plant: height of the ground under the origin
	float fEndPitch;                // ground plant: the corpse angles lerped in
	float fEndRoll;
	float fOrientLerp;              // -1 until the deathplant lerp starts
} animscripted_t;

void        G_Animscripted( gentity_t *ent, const vec3_t origin, const vec3_t angles, scr_anim_t anim,
							scr_anim_t root, unsigned short notifyName, qboolean bDeathPlant );
void        G_Animscripted_Think( gentity_t *ent );
void        G_ReduceOriginError( float *origin, float *originError, float maxChange );
void        G_ReduceAnglesError( float *angles, float *anglesError, float frameTime, float rate );
void        ScrCmd_animscriptedInternal( unsigned int entnum, qboolean bDelayed );
void        GScr_GetStartOrigin( void );
void        GScr_GetStartAngles( void );
void        GScr_GetCycleOriginOffset( void );

//
// g_scr_vehicle.cpp
//
void        G_UpdateVehicleTags( gentity_t *ent );
qboolean    G_IsVehicleImmune( gentity_t *ent, int mod );
qboolean    G_IsPlayerDrivingVehicle( gentity_t *player );

//
// g_utils.cpp
//
XAnimTree   *G_GetEntAnimTree( gentity_t *ent );
XAnimTree   *GScr_GetEntAnimTree( gentity_t *ent );
void        G_UpdateTags( gentity_t *ent, qboolean updateBoneIndex );
void        G_SetPlayerFixedLink( gentity_t *ent );
qboolean    G_DObjSetLocalBoneIndex( gentity_t *ent, int *partBits, int boneIndex,
									 const vec3_t origin, const vec3_t angles );
float       *G_DObjGetLocalBoneIndexMatrix( gentity_t *ent, int boneIndex );
void        G_DObjGetWorldBoneIndexMatrix( gentity_t *ent, int boneIndex, float *outMatrix );
qboolean    G_DObjGetWorldTagMatrix( gentity_t *ent, const char *tagName, float *outMatrix );
void        G_EntUnlinkFree( gentity_t *ent );
void        G_RegisterSoundWait( gentity_t *ent, int index, unsigned short notifyString, int stoppable );
void        G_PlaySoundAliasWithNotify( gentity_t *ent, byte alias, unsigned short notifyString, int stoppable );
const char  *G_GetEntityTypeName( gentity_t *ent );
void        G_DelayFreeAnimTree( XAnimTree *tree );
void        G_DelayClearAnimTree( XAnimTree *tree );
void        G_CleanupAnimTrees( void );
void        G_DObjSetLocalTagInternal( gentity_t *ent, const vec3_t origin, const vec3_t angles,
									   int boneIndex );
qboolean    G_DObjSetLocalTag( gentity_t *ent, int *partBits, const char *tagName,
							   const vec3_t origin, const vec3_t angles );
void        G_GeneralLink( gentity_t *ent );
void        Think_GeneralLink( gentity_t *ent );
void        G_SafeDObjFree( gentity_t *ent );
int         G_DObjUpdateServerTime( gentity_t *ent, int stopOnNotetrack );
void        G_AddPredictableEvent( gentity_t *ent, int event, int eventParm );

//
// g_client_script_cmd.cpp
//
void        PlayerCmd_giveWeapon( unsigned int entnum );
void        PlayerCmd_takeWeapon( unsigned int entnum );
void        PlayerCmd_takeAllWeapons( unsigned int entnum );
void        PlayerCmd_getCurrentWeapon( unsigned int entnum );
void        PlayerCmd_hasWeapon( unsigned int entnum );
void        PlayerCmd_switchToWeapon( unsigned int entnum );
void        PlayerCmd_giveStartAmmo( unsigned int entnum );
void        PlayerCmd_giveMaxAmmo( unsigned int entnum );
void        PlayerCmd_getFractionStartAmmo( unsigned int entnum );
void        PlayerCmd_getFractionMaxAmmo( unsigned int entnum );
void        PlayerCmd_setOrigin( unsigned int entnum );
void        PlayerCmd_SetVelocity( unsigned int entnum );
void        PlayerCmd_setAngles( unsigned int entnum );
void        PlayerCmd_useButtonPressed( unsigned int entnum );
void        PlayerCmd_attackButtonPressed( unsigned int entnum );
void        PlayerCmd_meleeButtonPressed( unsigned int entnum );
void        PlayerCmd_isOnGround( unsigned int entnum );
void        PlayerCmd_SetViewmodel( unsigned int entnum );
void        PlayerCmd_AllowStand( unsigned int entnum );
void        PlayerCmd_AllowCrouch( unsigned int entnum );
void        PlayerCmd_AllowProne( unsigned int entnum );
void        PlayerCmd_AllowLeanLeft( unsigned int entnum );
void        PlayerCmd_AllowLeanRight( unsigned int entnum );
void        PlayerCmd_OpenMenu( unsigned int entnum );
void        PlayerCmd_OpenMenuNoMouse( unsigned int entnum );
void        PlayerCmd_CloseMenu( unsigned int entnum );
void        PlayerCmd_FreezeControls( unsigned int entnum );
void        PlayerCmd_SetReverb( unsigned int entnum );
void        ScrCmd_IsLookingAt( unsigned int entnum );
void        ScrCmd_PlayLocalSound( unsigned int entnum );
void        ScrCmd_SetAutoPickup( unsigned int entnum );
void        PlayerCmd_GetWeaponSlotWeapon( unsigned int entnum );
void        PlayerCmd_SetWeaponSlotWeapon( unsigned int entnum );
void        PlayerCmd_GetWeaponSlotAmmo( unsigned int entnum );
void        PlayerCmd_SetWeaponSlotAmmo( unsigned int entnum );
void        PlayerCmd_GetWeaponSlotClipAmmo( unsigned int entnum );
void        PlayerCmd_SetWeaponSlotClipAmmo( unsigned int entnum );
BuiltinMethod Player_GetMethod( const char **pName );
int         BG_GetWeaponSlotForName( const char *name );
int         GScr_GetScriptMenuIndex( const char *name );

// g_utils.cpp
byte        G_SoundAliasIndex( const char *name );
unsigned short G_GetGameId( gentity_t *ent );
void        G_DObjUpdate( gentity_t *ent );
void        G_SetModel( gentity_t *ent, const char *modelName );
qboolean    G_EntAttach( gentity_t *ent, const char *modelName, const char *tagName );
qboolean    G_EntDetach( gentity_t *ent, const char *modelName, const char *tagName );
void        G_EntDetachAll( gentity_t *ent );
qboolean    G_EntLinkTo( gentity_t *child, gentity_t *parent, const char *tagName );
qboolean    G_EntLinkToWithOffset( gentity_t *child, gentity_t *parent, const char *tagName,
								   const vec3_t originOffset, const vec3_t anglesOffset );
void        G_EntUnlink( gentity_t *ent );
qboolean    G_EntIsLinkedTo( gentity_t *child, gentity_t *parent );
void        G_UpdateTagInfo( gentity_t *ent, qboolean updateBoneIndex );
void        G_UpdateTagInfoOfChildren( gentity_t *parent, qboolean updateBoneIndex );
void        G_CalcTagParentAxis( gentity_t *child, vec3_t *outAxis );
void        G_CalcTagParentRelAxis( gentity_t *child, vec3_t *outAxis );
void        G_CalcTagAxis( gentity_t *ent, int useLinkedAngles );
void        G_SetFixedLink( gentity_t *ent, int mode );
qboolean    G_DObjSetControlTagAngles( gentity_t *ent, int *partBits, const char *tagName,
									   const vec3_t angles );
void        G_DObjCalcBone( gentity_t *ent, int boneIndex );
float       *G_DObjGetLocalTagMatrix( gentity_t *ent, const char *tagName );
gentity_t   *G_Find( gentity_t *from, int fieldofs, unsigned short match );
gentity_t   *G_PickTarget( unsigned short targetname );
char        *vtos( const vec3_t v );
char        *vtosf( const vec3_t v );
void        G_SetMovedir( vec3_t angles, vec3_t movedir );
void        G_InitGentity( gentity_t *e );
gentity_t   *G_Spawn( void );
void        G_FreeEntityRefs( gentity_t *ent );
void        G_FreeEntity( gentity_t *ent );
gentity_t   *G_TempEntity( const vec3_t origin, int event );
void        G_AddEvent( gentity_t *ent, int event, int eventParm );
void        G_PlaySoundAliasAtPoint( const vec3_t origin, byte alias );
void        G_PlaySoundAlias( gentity_t *ent, byte alias );
void        G_SetOrigin( gentity_t *ent, const vec3_t origin );
void        G_SetAngle( gentity_t *ent, const vec3_t angles );
void        G_SetConstString( unsigned short *dest, const char *string );

// g_spawn.cpp
qboolean G_SpawnString( const char *key, const char *defaultString, char **out );
qboolean G_SpawnFloat( const char *key, const char *defaultString, float *out );
qboolean G_SpawnInt( const char *key, const char *defaultString, int *out );
qboolean G_SpawnVector( const char *key, const char *defaultString, float *out );
void GScr_FieldError( gentity_t *ent, const char *error );
unsigned short G_NewString( const char *string );
void G_ParseEntityFields( gentity_t *ent );
void G_DuplicateEntityFields( gentity_t *dest, gentity_t *source );
void G_DuplicateScriptFields( gentity_t *dest, gentity_t *source );
void G_CallSpawn( void );
qboolean G_CallSpawnEntity( gentity_t *ent );
void GScr_AddFieldsForEntity( void );
void GScr_AddFieldsForRadiant( void );
void Scr_SetEntityField( int entnum, unsigned int fieldnum );
void Scr_GetEntityField( int entnum, unsigned int fieldnum );
void Scr_FreeEntity( gentity_t *ent );
void Scr_AddEntity( gentity_t *ent );
gentity_t *Scr_GetEntity( unsigned int num );
unsigned short Scr_ExecEntThread( gentity_t *ent, int handle, unsigned int paramcount );
void Scr_AddExecEntThread( gentity_t *ent, int handle, unsigned int paramcount );
void Scr_Notify( gentity_t *ent, unsigned short event, unsigned int paramcount );
void Scr_GetEnt( void );
void Scr_GetEntArray( void );
void GScr_SetDynamicEntityField( gentity_t *ent, int fieldnum );
void G_SpawnGEntityFromSpawnVars( void );
qboolean G_ParseSpawnVars( void );
void SP_worldspawn( void );
void G_SpawnEntitiesFromString( void );

// g_client.cpp
void        SetClientViewAngle( gentity_t *ent, const vec3_t angle );
void        G_SetPlayerSize( void );
void        G_AddLean( gentity_t *ent, vec3_t pos );

// g_active.cpp
void        P_DamageFeedback( gentity_t *player );
void        G_SetClientSound( gentity_t *ent );
void        ClientImpacts( gentity_t *ent, pmove_t *pm );
void        ClientEvents( gentity_t *ent, int oldEventSequence );
void        G_RunClient( gentity_t *ent );

// g_cmds.cpp
qboolean    CheatsOk( gentity_t *ent );
char        *ConcatArgs( int start );
// takes the fog string
void        G_setfog( const char *fogString );
void        Cmd_Fogswitch_f( void );
void        Cmd_Give_f( gentity_t *ent );
void        Cmd_Take_f( gentity_t *ent );
void        Cmd_God_f( gentity_t *ent );
void        Cmd_Notarget_f( gentity_t *ent );
void        Cmd_Noclip_f( gentity_t *ent );
void        Cmd_UFO_f( gentity_t *ent );
void        Cmd_Kill_f( gentity_t *ent );
void        Cmd_Where_f( gentity_t *ent );
void        Cmd_SetViewpos_f( gentity_t *ent );
qboolean    Cmd_Activate_f( gentity_t *ent );
void        Cmd_MenuResponse_f( gentity_t *ent );
qboolean    isWeapon( gentity_t *ent );
void        SanitizeString( char *in, char *out );
void        Cmd_SetSoundLength_f( void );
qboolean    G_HasFreeHand( gentity_t *ent );
void        Cmd_JumpToNode_f( gentity_t *ent );
void        Cmd_InterruptCamera_f( gentity_t *ent );
qboolean    Cmd_HoldUseActivate_f( gentity_t *ent );
void        Cmd_SetSpawnPoint_f( gentity_t *ent );
void        Cmd_DropWeapon_f( gentity_t *ent );
void        BG_SelectWeaponIndex( int weapon );
qboolean    G_IsVehicleUsable( gentity_t *vehicle, gentity_t *player );
extern vmCvar_t g_cheats;                       // "sv_cheats"
extern vmCvar_t g_player_maxhealth;
extern vmCvar_t g_useholdtime;

// g_combat.cpp
#define DAMAGE_RADIUS               0x00000001  // damage was indirect
#define DAMAGE_NO_ARMOR             0x00000002  // armour does not protect from this damage
#define DAMAGE_NO_KNOCKBACK         0x00000008  // do not affect velocity, just view angles
#define DAMAGE_NO_TEAM_PROTECTION   0x00000010  // armor, shields, invulnerability, and godmode have no effect
#define DAMAGE_NO_PROTECTION        0x00000020  // armor, shields, invulnerability, and godmode have no effect

#define FL_NO_KNOCKBACK             0x00000020  // set when a client dies

extern vmCvar_t g_knockback;
extern vmCvar_t g_reloading;
extern vmCvar_t g_debugDamage;

void        G_ParseHitLocDmgTable( void );
void        TossClientItems( gentity_t *self );
void        LookAtKiller( gentity_t *self, gentity_t *inflictor, gentity_t *attacker );
int         CheckArmor( gentity_t *ent, int damage, int dflags );
void        player_die( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage,
						int mod, int weapon, const float *dir, int hitLoc );
void        G_Damage( gentity_t *targ, gentity_t *inflictor, gentity_t *attacker,
					  const vec3_t dir, const vec3_t point, int damage, int dflags,
					  int mod, int hitLoc );
qboolean    CanDamage( gentity_t *targ, const vec3_t origin );
qboolean    G_RadiusDamage( const vec3_t origin, gentity_t *attacker, float damage, float minDamage,
							float radius, gentity_t *ignore, int mod );
unsigned short G_GetHitLocationString( int hitLoc );

// g_items.cpp
extern vmCvar_t g_weaponRespawn;
extern vmCvar_t g_weaponAmmoPools;

qboolean    BG_CanItemBeGrabbed( const entityState_t *ent, const playerState_t *ps, qboolean onlyIfHave );

void        Fill_Clip( playerState_t *ps, int weapon );
int         Add_Ammo( gentity_t *ent, int weapon, int count, qboolean fillClip );
int         Pickup_Ammo( gentity_t *ent, gentity_t *other, int touchMode );
int         Pickup_Weapon( gentity_t *ent, gentity_t *other, int *event, int touchMode );
int         Pickup_Health( gentity_t *ent, gentity_t *other );
void        RespawnItem( gentity_t *ent );
void        Touch_Item_Auto( gentity_t *ent, gentity_t *other, int touchMode );
void        Touch_Item( gentity_t *ent, gentity_t *other, int touchMode );
int         GetFreeCueSpot( void );
gentity_t   *LaunchItem( gitem_t *item, const vec3_t origin, const vec3_t velocity );
gentity_t   *Drop_Item( gentity_t *ent, gitem_t *item, float angle, qboolean novelocity );
gentity_t   *Drop_Weapon( gentity_t *ent, int weapon, const char *tagName );
void        Use_Item( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        FinishSpawningItem( gentity_t *ent );
void        ClearRegisteredItems( void );
void        SaveRegisteredItems( void );
void        RegisterItem( int itemIndex, qboolean updateConfigString );
qboolean    IsItemRegistered( int itemIndex );
void        G_SpawnItem( gentity_t *ent, gitem_t *item );
void        G_BounceItem( gentity_t *ent, trace_t *trace );
void        G_RunItem( gentity_t *ent );

// g_missile.cpp
void        G_MissileLandAngles( gentity_t *ent, trace_t *trace, vec3_t angles,
								 qboolean forceAngles );
qboolean    G_BounceMissile( gentity_t *ent, trace_t *trace );
void        G_MissileImpact( gentity_t *ent, trace_t *trace, vec3_t dir, vec3_t oldOrigin );
void        Concussive_think( gentity_t *ent );
void        Concussive_fx( void );
void        G_ExplodeMissile( gentity_t *ent );
void        G_MissileDie( gentity_t *self, gentity_t *inflictor, gentity_t *attacker,
						  int damage, int mod, int weapon, const float *dir, int hitLoc );
void        G_RunMissile( gentity_t *ent );
void        G_PredictBounceMissile( gentity_t *ent, trajectory_t *pos, trace_t *trace, int hitTime );
int         G_PredictMissile( gentity_t *ent, int duration, vec3_t endPos, qboolean allowBounce,
							  int *explodeTime );
gentity_t   *fire_grenade( gentity_t *self, const vec3_t start, const vec3_t dir, int weapon,
						   int fuseTime );
gentity_t   *fire_rocket( gentity_t *self, const vec3_t start, vec3_t dir );

extern vmCvar_t g_debugBullets;

// g_mover.cpp
gentity_t   *G_TestEntityPosition( gentity_t *ent, const vec3_t origin );
void        G_CreateRotationMatrix( const vec3_t angles, vec3_t matrix[3] );
void        G_TransposeMatrix( const vec3_t matrix[3], vec3_t transpose[3] );
void        G_RotatePoint( vec3_t point, const vec3_t matrix[3] );
qboolean    G_TryPushingEntity( gentity_t *check, gentity_t *pusher, vec3_t move, vec3_t amove );
qboolean    G_MoverPush( gentity_t *pusher, vec3_t move, vec3_t amove, gentity_t **obstacle );
void        G_MoverTeam( gentity_t *ent );
void        G_RunMover( gentity_t *ent );
void        SetMoverState( gentity_t *ent, moverState_t moverState, int time );
void        UpdatePaths( gentity_t *ent );
void        MatchTeam( gentity_t *teamLeader, moverState_t moverState, int time );
void        MatchTeamReverseAngleOnSlaves( gentity_t *teamLeader, moverState_t moverState, int time );
void        ReturnToPos1( gentity_t *ent );
void        ReturnToPos2( gentity_t *ent );
void        GotoPos3( gentity_t *ent );
void        ReturnToPos1Rotate( gentity_t *ent );
void        Reached_BinaryMover( gentity_t *ent );
qboolean    IsBinaryMoverBlocked( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        Use_BinaryMover( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        InitMover( gentity_t *ent );
void        InitMoverRotate( gentity_t *ent );
void        Blocked_Door( gentity_t *ent, gentity_t *other );
void        Blocked_DoorRotate( gentity_t *ent, gentity_t *other );
void        Touch_DoorTrigger( gentity_t *ent, gentity_t *other, int touchMode );
gentity_t   *Think_SpawnNewDoorTriggerInternal( gentity_t *ent );
void        Think_SpawnNewDoorTrigger( gentity_t *ent );
void        DoorRotateStartOpen( gentity_t *ent );
void        Think_SpawnNewAutoDoorTrigger( gentity_t *ent );
void        Think_MatchTeam( gentity_t *ent );
void        finishSpawningKeyedMover( gentity_t *ent );
void        Door_reverse_sounds( gentity_t *ent );
void        DoorSetSounds( gentity_t *ent, qboolean isRotating );
void        G_TryDoor( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        SP_func_door( gentity_t *ent );
void        Use_Static( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        Static_Pain( gentity_t *ent, gentity_t *attacker, int damage, const float *point,
						 int mod, const float *dir, int hitLoc );
void        SP_func_static( gentity_t *ent );
void        Use_Func_Rotate( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        SP_func_rotating( gentity_t *ent );
void        SP_func_bobbing( gentity_t *ent );
void        SP_func_pendulum( gentity_t *ent );
void        SP_func_door_rotating( gentity_t *ent );
void        use_trigger_use( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        trigger_use( gentity_t *ent );

// g_scr_mover.cpp
void        Reached_ScriptMover( gentity_t *ent );
void        InitScriptMover( gentity_t *ent );
void        SP_script_brushmodel( gentity_t *ent );
void        SP_script_model( gentity_t *ent );
void        SP_script_origin( gentity_t *ent );
void        ScriptEntCmd_MoveTo( unsigned int entnum );
void        ScriptEntCmd_GravityMove( unsigned int entnum );
void        ScriptEntCmd_MoveX( unsigned int entnum );
void        ScriptEntCmd_MoveY( unsigned int entnum );
void        ScriptEntCmd_MoveZ( unsigned int entnum );
void        ScriptEntCmd_RotateTo( unsigned int entnum );
void        ScriptEntCmd_RotatePitch( unsigned int entnum );
void        ScriptEntCmd_RotateYaw( unsigned int entnum );
void        ScriptEntCmd_RotateRoll( unsigned int entnum );
void        ScriptEntCmd_RotateVelocity( unsigned int entnum );
void        ScriptEntCmd_Solid( unsigned int entnum );
void        ScriptEntCmd_NotSolid( unsigned int entnum );

BuiltinMethod ScriptEnt_GetMethod( const char **pName );

// g_trigger.cpp
void        G_Trigger( gentity_t *self, gentity_t *other );
void        InitTrigger( gentity_t *self );
void        InitSentientTrigger( gentity_t *self );
void        multi_wait( gentity_t *ent );
void        multi_trigger( gentity_t *ent, gentity_t *activator );
void        Use_Multi( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        Touch_Multi( gentity_t *self, gentity_t *other, int touchMode );
void        SP_trigger_multiple( gentity_t *ent );
void        hurt_touch( gentity_t *self, gentity_t *other, int touchMode );
void        hurt_think( gentity_t *ent );
void        hurt_use( gentity_t *self, gentity_t *other, gentity_t *activator );
void        SP_trigger_hurt( gentity_t *self );
void        SP_trigger_once( gentity_t *ent );
qboolean    Respond_trigger_damage( gentity_t *ent, int mod );
void        Activate_trigger_damage( gentity_t *ent, gentity_t *other, int damage, int mod );
void        Use_trigger_damage( gentity_t *self, gentity_t *other, gentity_t *activator );
void        Pain_trigger_damage( gentity_t *self, gentity_t *attacker, int damage,
								 const float *point, int mod, const float *dir, int hitLoc );
void        Die_trigger_damage( gentity_t *self, gentity_t *inflictor, gentity_t *attacker,
								int damage, int mod, int weapon, const float *dir, int hitLoc );
void        SP_trigger_damage( gentity_t *ent );
void        G_CheckHitTriggerDamage( gentity_t *attacker, const vec3_t start, const vec3_t end,
									 int damage, int mod );
void        G_GrenadeTouchTriggerDamage( gentity_t *attacker, const vec3_t start, const vec3_t end,
										 int damage, int mod );
void        SP_trigger_lookat( gentity_t *ent );

// g_misc.cpp
void        SP_info_null( gentity_t *self );
void        SP_info_notnull( gentity_t *self );
void        SP_light( gentity_t *self );
void        TeleportPlayer( gentity_t *player, vec3_t origin, vec3_t angles );
void        SP_misc_model( gentity_t *ent );
void        use_corona( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        SP_corona( gentity_t *ent );
void        G_InitTurrets( void );
void        G_ClientStopUsingTurret( gentity_t *self );
void        turret_think_client( gentity_t *self );
void        turret_think( gentity_t *self );
void        turret_think_init( gentity_t *self );
void        G_FreeTurret( gentity_t *self );
qboolean    Turret_FillWeaponParms( gentity_t *self, gentity_t *player, weaponParms *fireInfo );
qboolean    turret_canuse( struct actor_s *actor, gentity_t *self );
qboolean    turret_CanTargetPoint( gentity_t *self, const vec3_t vPoint, vec3_t vSourceOut, vec3_t vLocalAnglesOut );
qboolean    turret_CanTargetSentient( gentity_t *self, struct sentient_s *sentient, vec3_t vTargetOut,
									  vec3_t vSourceOut, vec3_t vLocalAnglesOut );
qboolean    G_IsTurretUsable( gentity_t *turret, gentity_t *player );
void        turret_use( gentity_t *self, gentity_t *other, gentity_t *activator );
void        G_SpawnTurret( gentity_t *ent, const char *weaponName );
void        SP_turret( gentity_t *ent );
void        misc_spawner_think( gentity_t *ent );
void        misc_spawner_use( gentity_t *self, gentity_t *other, gentity_t *activator );
void        SP_misc_spawner( gentity_t *ent );

byte BG_GetWeaponIndexForName( const char *name );
void QDECL Com_Error( int level, const char *error, ... );
void QDECL Com_Printf( const char *msg, ... );
int Q_ftol( float f );
void ScriptEnt_MoveAxis( unsigned int entnum, int axis );
void ScriptEnt_RotateAxis( unsigned int entnum, int axis );
extern vmCvar_t g_NoScriptSpam;
extern vmCvar_t g_bounds_height_standing;
extern vmCvar_t g_bounds_width;
extern qboolean itemRegistered[MAX_ITEMS];
extern vec3_t playerMaxs;
extern vec3_t playerMins;
int Path_IsDynamicBlockingEntity( gentity_t *ent );

#include "actor.h"

#endif
