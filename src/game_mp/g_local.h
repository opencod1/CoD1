// g_local.h -- local definitions for game module

#ifndef __G_LOCAL_H__
#define __G_LOCAL_H__

#include "../universal/q_shared.h"
#include "g_public.h"
#include "bg_public.h"

// random number from 0 to 1
#undef random
#define random()    ( ( (float)rand() ) * ( 1.0f / 32768.0f ) )

// G_InitGame prints this plus the compile date
#define GAMEVERSION             "Call of Duty"
#define FRAMETIME               100     // msec

#define BODY_QUEUE_SIZE         8

#define MAX_SPAWN_VARS          64
#define MAX_SPAWN_VARS_CHARS    2048

// one per playerState_t.objective[] slot
#define MAX_OBJECTIVES          16

// level.objectives[].state
#define OBJST_EMPTY             0
#define OBJST_ACTIVE            1
#define OBJST_INVISIBLE         2
#define OBJST_CURRENT           4

// size of the level.pendingTriggerList queue
#define MAX_TRIGGER_LIST      256

#define EVENT_VALID_MSEC        300

// gentity->flags
#define FL_GODMODE              0x00000001
#define FL_NOTARGET             0x00000002
#define FL_TEAMSLAVE            0x00000004      // not the first on the team
#define FL_NO_KNOCKBACK         0x00000008
#define FL_DROPPED_ITEM         0x00000010
#define FL_TOGGLE               0x00000080      // ent is toggling (doors use this for ex.)
#define FL_SOFTACTIVATE         0x00000100      // ent has been activated while 'walking' (doors use this too for ex.)
#define FL_NODRAW               0x00001000      // set by hide(), sent to clients as EF_NODRAW
#define FL_SUPPORTS_LINKTO      0x00002000      // linkto() is allowed on this entity
#define FL_GRENADE_TOUCH_DAMAGE 0x00008000      // set by enableGrenadeTouchDamage()
#define FL_NO_GRENADE_BOUNCE    0x00010000      // missiles pass through it, set by disableGrenadeBounce()

// trap_SendConsoleCommand exec_when
#define EXEC_NOW                0       // don't return until completed
#define EXEC_INSERT             1       // insert at current position, but don't run yet
#define EXEC_APPEND             2       // add to end of the command buffer (normal case)

#define FOFS( x )               ( (int)&( ( (gentity_t *)0 )->x ) )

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

typedef enum sessionState_e {
	STATE_PLAYING,
	STATE_DEAD,
	STATE_SPECTATOR,
	STATE_INTERMISSION,
} sessionState_t;

typedef enum clientConnected_e {
	CON_DISCONNECTED,
	CON_CONNECTING,
	CON_CONNECTED,
} clientConnected_t;

typedef struct gclient_s gclient_t;
typedef struct tagInfo_s tagInfo_t;


struct gentity_s {
	entityState_t s;                        // communicated by server to clients
	entityShared_t r;                       // shared by both the server system and game

	// DO NOT MODIFY ANYTHING ABOVE THIS, THE SERVER
	// EXPECTS THE FIELDS IN THAT ORDER!
	//================================

	int worldflags;                         // worldspawn's spawnflags

	gclient_t       *client;                // NULL if not a client
	struct turretInfo_s *pTurretInfo;

	byte inuse;
	byte physicsObject;                     // if true, it can be pushed by movers and fall off edges

	// door sound aliases, set by DoorSetSounds
	byte soundPos1;                     // door_close_end
	byte sound1to2;                      // door_opening
	byte sound2to1;                      // door_closing
	byte soundPos2;                      // door_open_end
	byte soundLoop;                         // s.loopSound while a mover is moving
	byte sound2to3;                     // door_open_loop
	byte sound3to2;                    // door_close_loop
	byte soundPos3;                       // door_locked
	byte soundSoftopen;                 // door_opening_quiet
	byte soundSoftendo;                 // door_open_quiet_end
	byte soundSoftclose;                 // door_closing_quiet
	byte soundSoftendc;                // door_close_quiet_end
	byte noise_index;                       // pickup / hurt sound alias
	byte watertype;
	byte waterlevel;
	byte takedamage;
	byte active;
	byte nopickup;
	byte moverState;                        // moverState_t, stored as a byte
	byte model;                             // model index
	byte attachIgnoreCollision;             // bit i set: attached model i is not used for collision
	unsigned short classname;               // set in QuakeEd
	int spawnflags;                         // set in QuakeEd
	int flags;                              // FL_* variables
	int eventTime;                          // events will be cleared EVENT_VALID_MSEC after set
	qboolean freeAfterEvent;
	qboolean unlinkAfterEvent;
	float physicsBounce;                    // 1.0 = continuous bounce, 0.0 = no bounce
	int clipmask;                           // brushes with this content value will be collided against when moving
	int processedFrame;                       // so an entity is only run once per frame

	gentity_t       *parent;
	gentity_t       *nextTrain;             // also the target_location chain
	gentity_t       *prevTrain;

	vec3_t pos1;
	vec3_t pos2;
	vec3_t pos3;                            // also the damage point set by G_Damage

	unsigned short message;
	int timestamp;                          // trigger_hurt re-trigger time, etc
	float angle;                            // "degrees" key
	unsigned short target;
	unsigned short targetname;
	unsigned short team;                    // "teamname" key
	gentity_t       *target_ent;

	float speed;                            // also the "time" key
	float closespeed;                       // for movers that close at a different speed than they open
	vec3_t movedir;

	int gDuration;
	int gDurationBack;

	int nextthink;
	void ( *think )( gentity_t *self );
	void ( *reached )( gentity_t *self );                                   // movers call this when hitting endpoint
	void ( *blocked )( gentity_t *self, gentity_t *other );
	void ( *touch )( gentity_t *self, gentity_t *other, int touchMode );
	void ( *use )( gentity_t *self, gentity_t *other, gentity_t *activator );
	void ( *pain )( gentity_t *self, gentity_t *attacker, int damage, const float *point, int mod, const float *dir, int hitLoc );
	void ( *die )( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage, int mod, int weapon, const float *dir, int hitLoc );

	byte reserved1[4];
	void ( *controller )( gentity_t *self, unsigned int *partBits );        // DObj bone controller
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

	float harc;
	float varc;

	int missionLevel;                       // mission we are currently trying to complete

	qboolean is_dead;
	int start_size;
	int end_size;
	byte reserved2[4];
	unsigned short spawnitem;
	int count2;                          // rounds left in a dropped weapon's clip
	int grenadeExplodeTime;                 // we've caught a grenade, which was due to explode at this time
	int grenadeFired;                       // the grenade entity we last fired
	int mg42ClampTime;                      // time to wait before an AI decides to ditch the mg42
	unsigned short track;
	byte reserved3[4];

	tagInfo_t       *tagInfo;               // set while linked to another entity
	gentity_t       *tagChildren;           // head of the list of entities linked to this one
	byte attachModelIndex[MAX_ATTACHED_MODELS];
	unsigned short attachTagNames[MAX_ATTACHED_MODELS];       // const strings

	int useCount;                         // bumped by G_FreeEntity so stale references can be detected
	gentity_t       *nextFree;              // free list link

	int voiceChatSquelch;
	int voiceChatPreviousTime;
	int lastBurnedFrameNumber;
};

// client data that stays across respawns: this is the part of gclient_t
// that ClientSpawn() doesn't clear
typedef struct clientSession_t {
	sessionState_t sessionState;    // script field "sessionstate"
	int forceSpectatorClient;       // script field "spectatorclient"
	int status_icon;                 // script field "statusicon"
	int archiveTime;                // script field "archivetime"
	int score;                      // script field "score"
	int deaths;                     // script field "deaths"
	unsigned short scriptPersId;            // script field "pers", a script object
	clientConnected_t connected;
	usercmd_t cmd;                  // we would lose angles if not persistant
	usercmd_t oldcmd;               // previous command processed by pmove()
	qboolean localClient;           // true if "ip" info key is "localhost"
	qboolean predictItemPickup;     // based on cg_predictItems userinfo
	qboolean pmoveFixed;
	char newnetname[32];
	int handicap;                   // script field "handicap"
	int maxHealth;                  // script field "maxhealth"
	int maxSpeed;                   // script field "maxspeed"
	int enterTime;                  // level.time the client entered the game
	int connectTime;                // level.time the client first connected to the server
	int voteCount;                  // to prevent people from constantly calling votes
	int teamVoteCount;              // to prevent people from constantly calling votes
	int complaints;                 // number of complaints lodged against this client
	int complaintClient;            // able to lodge complaint against this client
	int complaintEndTime;           // until this time has expired
	int viewmodelIndex;                  // model index, setViewModel()
	int noSpectate;                 // bit per team the client may not spectate, allowSpectateTeam()
	qboolean teamInfo;              // send team overlay updates?
	unsigned short squad;           // script field "sessionsquad"
	clientState_t cs;               // what the server sends to other clients
} clientSession_t;

struct gclient_s {
	// ps MUST be the first element, because the server expects it
	playerState_t ps;               // communicated by server to clients

	// the rest of the structure is private to game
	clientSession_t sess;

	int spectatorClient;            // for chasecam and follow mode
	qboolean noclip;
	qboolean ufo;
	qboolean bFrozen;                // set by freezeControls()

	int lastCmdTime;                // level.time of last usercmd_t, for EF_CONNECTION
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
	// sum up damage over an entire frame, so
	// shotgun blasts give a single big kick
	int damage_blood;               // damage taken out of health
	vec3_t damage_from;             // origin for vector calculation
	qboolean damage_fromWorld;      // if true, don't use the damage_from vector
	int accurateCount;
	int accuracy_shots;             // total number of shots
	int accuracy_hits;              // total number of hits
	int inactivityTime;             // kick players when time > this
	qboolean inactivityWarning;     // qtrue if the five second warning has been given
	int switchTeamTime;             // time the player switched teams
	float currentAimSpreadScale;    // ps.aimSpreadScale / 255
	gentity_t       *persistantPowerup;
	int portalID;
	int dropWeaponTime;             // last time a weapon was dropped
	int sniperRifleFiredTime;       // last time a sniper rifle was fired (for muzzle flip effects)
	float sniperRifleMuzzleYaw;     // for time-dependent muzzle flip in multiplayer
	int reserved;
	int PCSpecialPickedUpCount;
	gentity_t       *pLookatEnt;     // isLookingAt() target
	int iLastCompassFriendlyInfoEnt;  // where G_GetNonPVSFriendlyInfo resumes its scan
	int compassPingTime;
	// view kick, sway and recoil state for the bg weapon code
	int damageTime;
	float v_dmg_roll;
	float v_dmg_pitch;
	vec3_t swayViewAngles;      // last frame's view angles; the delta drives the sway
	vec3_t swayOffset;
	vec3_t swayAngles;              // the smoothed sway angles
	vec3_t vLastMoveAng;
	float fLastIdleFactor;
	vec3_t vGunOffset;
	vec3_t vGunSpeed;
};

// gentity_t.pTurretInfo points at one of the fixed pool; G_SpawnTurret takes the
// first free slot and G_FreeTurret releases it
typedef struct turretInfo_s {
	int inuse;
	int flags;                      // 0x100/0x200/0x400 drive the pitch return, 0x800 toggles the teleport bit on the next aim
	int fireTime;          // msec until it can fire again
	float arcmin[2];                // pitch, yaw ("toparc", "rightarc"), <= 0
	float arcmax[2];                // pitch, yaw ("bottomarc", "leftarc"), >= 0
	float dropPitch;                // -90 until turret_think_init traces for it
	int stance;                    // weaponFileInfo_t.stance
	int prevStance;           // -1 none, 0 stand, 1 crouch, 2 prone
	int fireSndDelay;              // counts the sustained-fire loop down
	vec3_t userOrigin;           // where the player is put back
	float pitchCap;
	byte fireSnd;    // sound alias index
	byte stopSnd;    // sound alias index
} turretInfo_t;

// a trigger touch queued by G_Trigger and notified in G_RunFrame;
// the useCounts catch either entity being freed in between
typedef struct trigger_info_t {
	unsigned short entnum;          // the trigger
	unsigned short otherEntnum;     // the entity that touched it
	int useCount;                 // useCount of entnum when queued
	int otherUseCount;            // useCount of otherEntnum when queued
} trigger_info_t;

//
// this structure is cleared as each map is entered
//
typedef struct {
	gclient_t       *clients;       // [maxclients]

	gentity_t       *gentities;
	int gentitySize;
	int num_entities;               // current number, <= MAX_GENTITIES

	gentity_t       *firstFreeEnt;  // free list for G_Spawn / G_FreeEntity
	gentity_t       *lastFreeEnt;

	fileHandle_t logFile;
	qboolean initializing;              // qtrue while G_InitGame runs

	objective_t objectives[MAX_OBJECTIVES];

	// store latched cvars here that we want to get at often
	int maxclients;
	int framenum;
	int time;                       // in msec
	int previousTime;               // so movers can back up when blocked
	int frameTime;
	int startTime;                  // level.time the map was started

	int teamScores[TEAM_NUM_TEAMS];
	int lastTeamLocationTime;       // last time of client team location update
	int bUpdateScoresForIntermission;
	int manualNameChange;             // 0 = auto_change, 1 = manual_change
	int numConnectedClients;
	int sortedClients[MAX_CLIENTS]; // sorted by score

	// voting state
	char voteString[MAX_STRING_CHARS];
	char voteDisplayString[MAX_STRING_CHARS];
	int voteTime;                   // level.time vote was called
	int voteExecuteTime;            // time the vote is executed
	int voteYes;
	int voteNo;
	int numVotingClients;           // set by CalculateRanks

	// team voting state
	char teamVoteString[2][MAX_STRING_CHARS];
	int teamVoteTime[2];            // level.time vote was called
	int teamVoteYes[2];
	int teamVoteNo[2];

	// match timeouts (timeout / timein commands)
	char timeoutString[MAX_STRING_CHARS];   // CS_MATCHTIMEOUT_STRING
	int alliesTimeoutBank;          // msec of timeout the team has left
	int axisTimeoutBank;
	int alliesTimeouts;             // timeouts called, against g_timeoutsAllowed
	int axisTimeouts;
	int timeoutLength;              // msec the running timeout lasts, 0 if none
	int timeoutStartTime;           // trap_Milliseconds() the timeout began
	int timeoutRecoveryTime;        // trap_Milliseconds() the recovery period ends
	int timeoutTeam;                // the team that called it
	int timeoutReserved;

	// spawn variables
	qboolean spawning;   // the G_Spawn*() functions are valid
	int numSpawnVars;
	char            *spawnVars[MAX_SPAWN_VARS][2];  // key / value pairs
	int numSpawnVarChars;
	char spawnVarChars[MAX_SPAWN_VARS_CHARS];

	int savepersist;                 // set and read by the server through vmMain
	qboolean locationLinked;        // target_locations get linked
	gentity_t       *locationHead;  // head of the location list
	gentity_t *droppedWeaponCue[32];         // dropped item slots, see GetFreeCueSpot

	float fFogOpaqueDist;
	float fFogOpaqueDistSqrd;
	int remapCount;
	int currentPlayerClone;          // next body slot for G_SpawnPlayerClone

	trigger_info_t pendingTriggerList[MAX_TRIGGER_LIST];
	int pendingTriggerListSize;

	int finished;                // 0 none, 1 map_restart, 2 exitLevel
	int bPlayerIgnoreRadiusDamage;  // set while the script radiusDamage() runs
	int bPlayerIgnoreRadiusDamageLatched;   // set by setPlayerIgnoreRadiusDamage()

	// the cvar values last pushed for the player bounds and view heights
	float playerSizeWidth;
	float playerSizeHeight;
	float viewHeightStanding;
	float viewHeightCrouched;
	float viewHeightProne;
	int bRegisterItems;       // forces SaveRegisteredItems
} level_locals_t;

extern level_locals_t level;
extern gentity_t g_entities[MAX_GENTITIES];
extern gclient_t g_clients[MAX_CLIENTS];

//
// g_main_mp.c
//
int vmMain( int command, int arg0, int arg1, int arg2, int arg3 );
void G_Printf( const char *fmt, ... );
void G_DPrintf( const char *fmt, ... );
void G_Error( const char *fmt, ... );
void G_Error_Localized( const char *fmt, ... );
void G_CheckForCursorHints( gentity_t *ent );
void G_CheckForPreventFriendlyFire( gentity_t *ent );
void G_FindTeams( void );
void G_RegisterCvars( void );
void G_UpdateCvars( void );
void G_FreeEntities( void );
void G_InitGame( int levelTime, int randomSeed, int restart, int savepersist );
void G_ShutdownGame( int restart );
void Com_Error( int level, const char *error, ... );
void Com_Printf( const char *msg, ... );
void Com_DPrintf( const char *msg, ... );
void SendScoreboardMessageToAllIntermissionClients( void );
int SortRanks( const void *a, const void *b );
void CalculateRanks( void );
void ExitLevel( void );
void G_LogPrintf( const char *fmt, ... );
void CheckVote( void );
void CheckMatchTimeout( void );
qboolean G_IsInMatchTimeout( void );
void Cmd_MatchTimeout_f( gentity_t *ent );
void Cmd_MatchTimein_f( gentity_t *ent );
void G_UpdateObjectiveToClients( void );
void G_UpdateHudElemsToClients( void );
void G_RunThink( gentity_t *ent );
void DebugDumpAnims( void );
void G_XAnimUpdateEnt( gentity_t *ent );
void G_XAnimUpdate( void );
void G_RunFrameForEntity( gentity_t *ent );
void G_RunFrame( int levelTime );

// q_shared.c / com_shared.c
void Swap_Init( void );
int Com_sprintf( char *dest, int size, const char *fmt, ... );
char *va( const char *format, ... );
void Info_SetValueForKey( char *s, const char *key, const char *value );
qboolean Com_BitCheck( const int array[], int bitNum );
extern int holdrand;

// com_math.c
void QuatMultiply( const float b[4], const float a[4], float out[4] );

// g_client_mp.c
extern vec3_t playerMins;
extern vec3_t playerMaxs;

// bg_weapon.c / bg_misc.c
void BG_SetupWeaponInfo( void );
qboolean BG_CanItemBeGrabbed( const entityState_t *ent, const playerState_t *ps, int arg );

//
// g_syscalls_mp.c
//
void dllEntry( int ( QDECL *syscallptr )( int arg, ... ) );
float IntAsFloat( int x );
int PASSFLOAT( float x );
void trap_Printf( const char *fmt );
void trap_Error( const char *fmt );
void trap_Error_Localized( const char *fmt );
int trap_Milliseconds( void );
int trap_Argc( void );
void trap_Argv( int n, char *buffer, int bufferLength );
void *trap_Hunk_AllocInternal( int size );
void *trap_Hunk_AllocLowInternal( int size );
void *trap_Hunk_AllocAlignInternal( int size, int align );
void *trap_Hunk_AllocLowAlignInternal( int size, int align );
void *trap_Hunk_AllocateTempMemoryInternal( int size );
void trap_Hunk_FreeTempMemoryInternal( void *buf );
int trap_FS_FOpenFile( const char *qpath, fileHandle_t *f, fsMode_t mode );
void trap_FS_Read( void *buffer, int len, fileHandle_t f );
int trap_FS_Write( const void *buffer, int len, fileHandle_t f );
void trap_FS_Rename( const char *from, const char *to );
void trap_FS_FCloseFile( fileHandle_t f );
int trap_FS_GetFileList( const char *path, const char *extension, char *listbuf, int bufsize );
qboolean trap_MapExists( const char *mapname );
void trap_SendConsoleCommand( int exec_when, const char *text );
void trap_Cvar_Register( vmCvar_t *cvar, const char *var_name, const char *value, int flags );
void trap_Cvar_Update( vmCvar_t *cvar );
void trap_Cvar_Set( const char *var_name, const char *value );
int trap_Cvar_VariableIntegerValue( const char *var_name );
float trap_Cvar_VariableValue( const char *var_name );
void trap_Cvar_VariableStringBuffer( const char *var_name, char *buffer, int bufsize );
void trap_LocateGameData( gentity_t *gEnts, int numGEntities, int sizeofGEntity_t, playerState_t *clients, int sizeofGameClient );
int trap_GetGuid( int clientNum );
void trap_DropClient( int clientNum, const char *reason );
void trap_SendServerCommand( int clientNum, int reliable, const char *command );
void trap_SetConfigstring( int num, const char *string );
void trap_GetConfigstring( int num, char *buffer, int bufferSize );
const char *trap_GetConfigstringConst( int num );
qboolean trap_IsLocalClient( int clientNum );
int trap_GetClientPing( int clientNum );
void trap_GetUserinfo( int num, char *buffer, int bufferSize );
void trap_SetUserinfo( int num, const char *buffer );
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
qboolean trap_GetEntityToken( char *buffer, int bufferSize );
void trap_AddDebugString( const vec3_t origin, const vec3_t color, float scale, const char *text );
void trap_AddDebugLine( const vec3_t start, const vec3_t end, const vec3_t color, int depthTest, int duration );
void trap_SetArchive( qboolean enable );
int trap_RealTime( void *qtime );
void trap_SnapVector( float *v );
int trap_Com_SoundAliasString( const char *name );
int trap_Com_PickSoundAlias( const char *name );
int trap_Com_SoundAliasIndex( void *alias );
int trap_SurfaceTypeFromName( const char *name );
const char *trap_SurfaceTypeToName( int surfaceType );
void *trap_Z_MallocInternal( int size );
void trap_Z_FreeInternal( void *ptr );
gentity_t *trap_AddTestClient( void );
qboolean trap_GetArchivedClientInfo( int clientNum, int *archiveTime, playerState_t *ps, clientState_t *cs );
XAnimTree *trap_XAnimCreateTree( XAnim *anims );
XAnimTree *trap_XAnimCreateSmallTree( XAnim *anims );
void trap_XAnimFreeSmallTree( XAnimTree *tree );
int trap_XModelExists( const char *name );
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
void trap_XAnimSetCompleteGoalWeightKnobAll( XAnimTree *tree, scr_anim_t anim, scr_anim_t childAnim, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
void trap_XAnimSetAnimRate( XAnimTree *tree, scr_anim_t anim, float rate );
void trap_XAnimSetTime( XAnimTree *tree, int animIndex, float time );
void trap_XAnimSetGoalWeightKnob( XAnimTree *tree, unsigned short animIndex, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
void trap_XAnimClearTree( XAnimTree *tree );
int trap_XAnimHasTime( scr_anim_t anim );
int trap_XAnimIsPrimitive( scr_anim_t anim );
int trap_XAnimGetLength( XAnim *anims, unsigned short animIndex );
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
const char *trap_XAnimGetAnimName( scr_anim_t anim );
XAnimTree *trap_DObjGetTree( gentity_t *ent );
int trap_XAnimGetAnimTreeSize( XAnim *anims );
void trap_XModelDebugBoxes( gentity_t *ent );
void *trap_GetWeaponInfoMemory( int size, int *pPrevOwner );
void trap_FreeWeaponInfoMemory( int iSource );
void trap_FreeClientScriptPers( void );
void trap_ResetEntityParsePoint( void );

//
// g_utils_mp.c
//
// gentity_t.tagInfo, set up by linkto()
struct tagInfo_s {
	gentity_t       *parent;
	gentity_t       *next;                  // next sibling in parent->tagChildren
	unsigned short name;                    // const string, 0 for an untagged link
	int index;                              // bone index in the parent's DObj, -1 for none
	vec3_t axis[4];                         // three axis rows then the origin
	vec3_t parentInvAxis[4];
};

int         G_FindConfigstringIndex( const char *name, int start, int max, qboolean create,
									 const char *fieldname );
int         G_LocalizedStringIndex( const char *name );
int         G_ShaderIndex( const char *name );
int         G_ModelIndex( const char *name );
const char  *G_ModelName( int modelIndex );
int         G_TagIndex( const char *name );
int         G_EffectIndex( const char *name );
int         G_ShellShockIndex( const char *name );
byte        G_SoundAliasIndex( const char *name );
unsigned short G_GetGameId( gentity_t *ent );
void        G_DObjUpdate( gentity_t *ent );
void        G_SetModel( gentity_t *ent, const char *modelName );
qboolean    G_EntAttach( gentity_t *ent, const char *modelName, const char *tagName, qboolean ignoreCollision );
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
void        G_GeneralLink( gentity_t *ent );
void        Think_GeneralLink( gentity_t *ent );
void        G_SafeDObjFree( gentity_t *ent );
int         G_DObjUpdateServerTime( gentity_t *ent, int stopOnNotetrack );
qboolean    G_DObjSetLocalTag( gentity_t *ent, int *partBits, const char *tagName,
							   const vec3_t origin, const vec3_t angles );
qboolean    G_DObjSetControlTagAngles( gentity_t *ent, int *partBits, const char *tagName,
									   const vec3_t angles );
void        G_DObjCalcPose( gentity_t *ent );
void        G_DObjCalcBone( gentity_t *ent, int boneIndex );
float       *G_DObjGetLocalTagMatrix( gentity_t *ent, const char *tagName );
qboolean    G_DObjGetWorldTagMatrix( gentity_t *ent, const char *tagName, void *outMatrix );
gentity_t   *G_Find( gentity_t *from, int fieldofs, unsigned short match );
gentity_t   *G_FindStr( gentity_t *from, int fieldofs, const char *match );
gentity_t   *G_PickTarget( unsigned short targetname );
char        *vtos( const vec3_t v );
char        *vtosf( const vec3_t v );
void        G_SetMovedir( vec3_t angles, vec3_t movedir );
void        G_InitGentity( gentity_t *e );
gentity_t   *G_Spawn( void );
gentity_t   *G_SpawnPlayerClone( void );
void        G_FreeEntityRefs( gentity_t *ent );
void        G_FreeEntity( gentity_t *ent );
gentity_t   *G_TempEntity( const vec3_t origin, int event );
void        G_KillBox( gentity_t *ent );
void        G_AddPredictableEvent( gentity_t *ent, int event, int eventParm );
void        G_AddEvent( gentity_t *ent, int event, int eventParm );
void        G_PlaySoundAliasAtPoint( const vec3_t origin, byte alias );
void        G_PlaySoundAlias( gentity_t *ent, byte alias );
void        G_AnimScriptSound( int client, const char *name );
void        G_SetOrigin( gentity_t *ent, const vec3_t origin );
void        G_SetAngle( gentity_t *ent, const vec3_t angles );
qboolean    infront( gentity_t *self, gentity_t *other );
int         DebugLine( const vec3_t start, const vec3_t end, int color );
void        G_SetConstString( unsigned short *dest, const char *string );

//
// g_spawn_mp.c
//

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

// field types for fields[], clientFields[] and hudelemFields[].
// F_VECTOR_Y keeps only the y of a vector; reading it gives { 0, y, 0 }
typedef enum {
	F_INT,
	F_FLOAT,
	F_CSTRING,              // char[] stored in place
	F_STRING,               // const string, an unsigned short
	F_VECTOR,
	F_ENTITY,               // gentity_t * in memory
	F_VECTOR_Y,
	F_OBJECT,               // script object, an unsigned short
	F_MODEL,                // model index, a byte
	F_IGNORE
} fieldtype_t;

// one row of clientFields[]; unlike field_t it has a getter as well
// as a setter
typedef struct client_fields_s client_fields_t;
typedef void ( *ScriptCallbackClient )( gclient_t *client, gclient_t *self, const client_fields_t *field );

struct client_fields_s {
	const char *name;
	int ofs;
	fieldtype_t type;
	ScriptCallbackClient setter;       // NULL falls through to Scr_SetGenericField
	ScriptCallbackClient getter;       // NULL falls through to Scr_GetGenericField
};

// a script field number with both mask bits set is a client field;
// the remaining bits index clientFields[]
#define CLIENT_FIELD_MASK       0x0000C000
#define CLIENT_FIELD_INDEX_MASK 0xFFFF3FFF

// game side hud element: the networked part, and the part that never reaches a client
typedef struct game_hudelem_s {
	hudelem_t elem;

	// server side only, never copied into ps.hud
	int clientNum;                  // ENTITYNUM_NONE = shown to everyone
	int team;                       // 0 = shown to every team
	qboolean archived;              // selects ps.hud.archival over .current
} game_hudelem_t;

qboolean G_SpawnString( const char *key, const char *defaultString, char **out );
qboolean G_SpawnFloat( const char *key, const char *defaultString, float *out );
qboolean G_SpawnInt( const char *key, const char *defaultString, int *out );
qboolean G_SpawnVector( const char *key, const char *defaultString, float *out );
void GScr_FieldError( gentity_t *ent, const char *error );
void G_ParseEntityFields( gentity_t *ent );
void G_DuplicateEntityFields( gentity_t *dest, gentity_t *source );
void G_DuplicateScriptFields( gentity_t *dest, gentity_t *source );
void G_CallSpawn( void );
qboolean G_CallSpawnEntity( gentity_t *ent );
void GScr_AddFieldsForEntity( void );
void GScr_AddFieldsForRadiant( void );
void Scr_SetEntityField( int entnum, unsigned int fieldnum );
void Scr_SetGenericField( void *base, int type, int ofs );
void Scr_SetObjectField( int classnum, int objectNum, int fieldnum );
void Scr_GetEntityField( int entnum, unsigned int fieldnum );
void Scr_GetGenericField( void *base, int type, int ofs );
void Scr_GetObjectField( int classnum, int objectNum, int fieldnum );
void Scr_FreeEntityConstStrings( gentity_t *ent );
void Scr_FreeEntity( gentity_t *ent );
void Scr_AddEntity( gentity_t *ent );
gentity_t *Scr_GetEntity( unsigned int num );
void Scr_FreeHudElem( game_hudelem_t *elem );
void Scr_AddHudElem( game_hudelem_t *elem );
game_hudelem_t *Scr_GetHudElem( unsigned int num );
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

// q_shared.c
int Q_stricmp( const char *s1, const char *s2 );

// g_main_mp.c
extern vmCvar_t g_motd;

//
// g_client_mp.c
//
void        SetClientViewAngle( gentity_t *ent, const vec3_t angle );
void        ClientUserinfoChanged( int clientNum );
const char  *ClientConnect( int clientNum, unsigned int scriptId );
void        ClientBegin( int clientNum );
void        ClientSpawn( gentity_t *ent, const vec3_t origin, const vec3_t angles );
void        ClientDisconnect( int clientNum );
void        G_SetPlayerSize( void );
void        G_AddLean( gentity_t *ent, vec3_t pos );
int         G_GetNonPVSFriendlyInfo( gentity_t *ent, const vec3_t origin, int lastEntNum );

//
// g_client_fields_mp.c
//
void GScr_AddFieldsForClient( unsigned short classnum );
void Scr_SetClientField( gclient_t *client, unsigned int fieldnum );
void Scr_GetClientField( gclient_t *client, unsigned int fieldnum );

//
// g_client_script_cmd_mp.c
//

// script methods get the number of the entity they were called on
typedef void ( *BuiltinMethod )( unsigned int entnum );

typedef struct {
	const char *actionString;
	BuiltinMethod actionFunc;
} BuiltinMethodDef;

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
void        PlayerCmd_setAngles( unsigned int entnum );
void        PlayerCmd_useButtonPressed( unsigned int entnum );
void        PlayerCmd_attackButtonPressed( unsigned int entnum );
void        PlayerCmd_meleeButtonPressed( unsigned int entnum );
void        PlayerCmd_isOnGround( unsigned int entnum );
void        PlayerCmd_pingPlayer( unsigned int entnum );
void        PlayerCmd_SetViewmodel( unsigned int entnum );
void        PlayerCmd_GetViewmodel( unsigned int entnum );
void        PlayerCmd_allowComplaint( unsigned int entnum );
void        PlayerCmd_showScoreboard( unsigned int entnum );
void        PlayerCmd_setSpawnWeapon( unsigned int entnum );
void        PlayerCmd_dropItem( unsigned int entnum );
void        PlayerCmd_finishPlayerDamage( unsigned int entnum );
void        PlayerCmd_Suicide( unsigned int entnum );
void        PlayerCmd_OpenMenu( unsigned int entnum );
void        PlayerCmd_OpenMenuNoMouse( unsigned int entnum );
void        PlayerCmd_CloseMenu( unsigned int entnum );
qboolean    WeaponSlotsNotValid( gentity_t *ent );
void        PlayerCmd_GetWeaponSlotWeapon( unsigned int entnum );
void        PlayerCmd_SetWeaponSlotWeapon( unsigned int entnum );
void        PlayerCmd_GetWeaponSlotAmmo( unsigned int entnum );
void        PlayerCmd_SetWeaponSlotAmmo( unsigned int entnum );
void        PlayerCmd_GetWeaponSlotClipAmmo( unsigned int entnum );
void        PlayerCmd_SetWeaponSlotClipAmmo( unsigned int entnum );
void        iclientprintln( unsigned int entnum );
void        iclientprintlnbold( unsigned int entnum );
void        PlayerCmd_spawn( unsigned int entnum );
void        PlayerCmd_setEnterTime( unsigned int entnum );
void        BodyEnd( gentity_t *ent );
void        PlayerCmd_ClonePlayer( unsigned int entnum );
void        PlayerCmd_SetClientCvar( unsigned int entnum );
void        PlayerCmd_FreezeControls( unsigned int entnum );
void        PlayerCmd_SetReverb( unsigned int entnum );
void        ScrCmd_IsLookingAt( unsigned int entnum );
void        ScrCmd_PlayLocalSound( unsigned int entnum );
void        PlayerCmd_SayAll( unsigned int entnum );
void        PlayerCmd_SayTeam( unsigned int entnum );
BuiltinMethod Player_GetMethod( const char **pName );

//
// g_active_mp.c
//
void        P_DamageFeedback( gentity_t *player );
void        G_SetClientSound( gentity_t *ent );
void        ClientImpacts( gentity_t *ent, pmove_t *pm );
void        G_TouchTriggers( gentity_t *ent );
void        SpectatorThink( gentity_t *ent, usercmd_t *ucmd );
qboolean    ClientInactivityTimer( gclient_t *client );
void        ClientIntermissionThink( gentity_t *ent );
void        ClientEvents( gentity_t *ent, int oldEventSequence );
void        G_SetClientContents( gentity_t *ent );
void        ClientThink_real( gentity_t *ent, usercmd_t *ucmd );
void        ClientThink( int clientNum );
void        G_RunClient( gentity_t *ent );
void        IntermissionClientEndFrame( gentity_t *ent );
void        SpectatorClientEndFrame( gentity_t *ent );
int         GetFollowPlayerState( int clientNum, playerState_t *ps );
qboolean    G_ClientCanSpectateTeam( gclient_t *client, int team );
qboolean    StuckInClient( gentity_t *ent );
void        G_PlayerController( gentity_t *self, unsigned int *partBits );
void        ClientEndFrame( gentity_t *ent );
void        G_PlayerEvent( int clientNum, int event );


//
// g_cmds_mp.c
//
void        DeathmatchScoreboardMessage( gentity_t *ent );
void        Cmd_Score_f( gentity_t *ent );
qboolean    CheatsOk( gentity_t *ent );
char        *ConcatArgs( int start );
int         ClientNumberFromString( gentity_t *to, char *s );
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
void        StopFollowing( gentity_t *ent );
qboolean    Cmd_FollowCycle_f( gentity_t *ent, int dir );
qboolean    G_IsPlaying( gentity_t *ent );
void        G_SayTo( gentity_t *ent, gentity_t *other, int mode, int color,
					 const char *name, const char *message );
void        G_Say( gentity_t *ent, gentity_t *target, int mode, const char *chatText );
void        Cmd_Say_f( gentity_t *ent, int mode, qboolean arg0 );
void        G_VoiceTo( gentity_t *ent, gentity_t *other, int mode, const char *id,
					   qboolean voiceonly );
void        G_Voice( gentity_t *ent, gentity_t *target, int mode, const char *id,
					 qboolean voiceonly );
void        Cmd_Voice_f( gentity_t *ent, int mode, qboolean arg0, qboolean voiceonly );
void        Cmd_Where_f( gentity_t *ent );
void        Cmd_CallVote_f( gentity_t *ent );
void        Cmd_Vote_f( gentity_t *ent );
void        Cmd_SetViewpos_f( gentity_t *ent );
qboolean    Cmd_Activate_f( gentity_t *ent );
void        Cmd_EntityCount_f( gentity_t *ent );
void        Cmd_MenuResponse_f( gentity_t *ent );
void        ClientCommand( int clientNum );

// q_shared.c
int         Q_stricmpn( const char *s1, const char *s2, int n );
void        Q_strncpyz( char *dest, const char *src, int destsize );
void        Q_CleanStr( char *string );
void        AddLeanToPosition( vec3_t pos, float yaw, float leanFrac,
							   float leanAngle, float leanDist );

// g_main_mp.c
extern vmCvar_t g_cheats;                               // "sv_cheats"
extern vmCvar_t g_dedicated;                            // "dedicated"
extern vmCvar_t g_gametype;
extern vmCvar_t g_allowVote;
extern vmCvar_t g_allowVoteMapRestart;
extern vmCvar_t g_allowVoteMapRotate;
extern vmCvar_t g_allowVoteTypeMap;
extern vmCvar_t g_allowVoteMap;
extern vmCvar_t g_allowVoteGameType;
extern vmCvar_t g_allowVoteKick;
extern vmCvar_t g_allowVoteClientKick;
extern vmCvar_t g_allowVoteTempBanUser;
extern vmCvar_t g_allowVoteTempBanClient;
extern vmCvar_t g_allowVoteDrawFriend;
extern vmCvar_t g_allowVoteKillCam;
extern vmCvar_t g_allowVoteFriendlyFire;
extern vmCvar_t g_complaintlimit;
extern vmCvar_t g_voiceChatsAllowed;
extern vmCvar_t g_deadChat;
extern vmCvar_t g_timeoutsAllowed;
extern vmCvar_t g_timeoutLength;
extern vmCvar_t g_timeoutRecovery;
extern vmCvar_t g_timeoutBank;

//
// g_combat_mp.c
//

extern const char *modNames[MOD_NUM_MODS];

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

// damage flags, passed on to the script as iDFlags
#define DAMAGE_RADIUS               0x00000001  // damage was indirect
#define DAMAGE_NO_ARMOR             0x00000002  // armour does not protect from this damage
#define DAMAGE_NO_KNOCKBACK         0x00000004  // do not affect velocity, just view angles
#define DAMAGE_NO_PROTECTION        0x00000008  // armor, shields, invulnerability, and godmode have no effect
#define DAMAGE_NO_TEAM_PROTECTION   0x00000010  // armor, shields, invulnerability, and godmode have no effect
#define DAMAGE_PASSTHRU             0x00000020  // bullet went through something first

void        G_ParseHitLocDmgTable( void );
void        AddScore( gentity_t *ent, int score );
void        LookAtKiller( gentity_t *self, gentity_t *inflictor, gentity_t *attacker );
int         G_IndexForMeansOfDeath( const char *name );
void        player_die( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage,
						int mod, int weapon, const float *dir, int hitLoc );
void        G_DamageClient( gentity_t *targ, gentity_t *inflictor, gentity_t *attacker,
							const vec3_t dir, const vec3_t point, int damage, int dflags,
							int mod, int hitLoc );
void        G_Damage( gentity_t *targ, gentity_t *inflictor, gentity_t *attacker,
					  const vec3_t dir, const vec3_t point, int damage, int dflags,
					  int mod, int hitLoc );
float       CanDamage( gentity_t *targ, const vec3_t origin );
qboolean    G_RadiusDamage( const vec3_t origin, gentity_t *inflictor, gentity_t *attacker,
							float damage, float minDamage, float radius, gentity_t *ignore,
							int mod );
unsigned short G_GetHitLocationString( int hitLoc );
int         G_GetHitLocationIndexFromString( unsigned short name );

//
// g_items_mp.c
//
extern qboolean itemRegistered[];

void        Fill_Clip( playerState_t *ps, int weapon );
int         Add_Ammo( gentity_t *ent, int weapon, int count, qboolean fillClip );
int         Pickup_Ammo( gentity_t *ent, gentity_t *other, int touchMode );
int         Pickup_Weapon( gentity_t *ent, gentity_t *other, int *event, int touchMode );
int         Pickup_Health( gentity_t *ent, gentity_t *other );
void        RespawnItem( gentity_t *ent );
void        Touch_Item_Auto( gentity_t *ent, gentity_t *other, int touchMode );
void        Touch_Item( gentity_t *ent, gentity_t *other, int touchMode );
int         GetFreeCueSpot( void );
void        DroppedItemClearOwner( gentity_t *ent );
gentity_t   *LaunchItem( gitem_t *item, const vec3_t origin, const vec3_t velocity, int ownerNum );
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

//
// g_missile_mp.c
//
void        G_MissileLandAngles( gentity_t *ent, trace_t *trace, vec3_t angles,
								 qboolean forceAngles );
qboolean    G_BounceMissile( gentity_t *ent, trace_t *trace );
void        G_MissileImpact( gentity_t *ent, trace_t *trace, vec3_t dir );
void        Concussive_think( gentity_t *ent );
gentity_t   *Concussive_fx( const vec3_t origin );
void        G_ExplodeMissile( gentity_t *ent );
void        G_MissileDie( gentity_t *self, gentity_t *inflictor, gentity_t *attacker,
						  int damage, int mod, int weapon, const float *dir, int hitLoc );
void        G_RunMissile( gentity_t *ent );
gentity_t   *fire_grenade( gentity_t *self, const vec3_t start, const vec3_t dir, int weapon );
gentity_t   *fire_rocket( gentity_t *self, const vec3_t start, vec3_t dir );

//
// g_weapon_mp.c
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
void        Bullet_Fire_Extended( gentity_t *passEnt, gentity_t *attacker, vec3_t start,
								  vec3_t end, int damage, int depth,
								  const weaponParms *fireInfo, gentity_t *owner );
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
// g_mover_mp.c
//
gentity_t   *G_TestEntityPosition( gentity_t *ent, const vec3_t origin );
void        G_CreateRotationMatrix( const vec3_t angles, vec3_t matrix[3] );
void        G_TransposeMatrix( const vec3_t matrix[3], vec3_t transpose[3] );
void        G_RotatePoint( vec3_t point, const vec3_t matrix[3] );
qboolean    G_TryPushingEntity( gentity_t *check, gentity_t *pusher, vec3_t move, vec3_t amove );
qboolean    G_MoverPush( gentity_t *pusher, vec3_t move, vec3_t amove, gentity_t **obstacle );
void        G_MoverTeam( gentity_t *ent );
void        G_RunMover( gentity_t *ent );
void        SetMoverState( gentity_t *ent, moverState_t moverState, int time );
void        MatchTeam( gentity_t *teamLeader, int moverState, int time );
void        MatchTeamReverseAngleOnSlaves( gentity_t *teamLeader, int moverState, int time );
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
void        SP_func_leaky( gentity_t *ent );
void        SP_func_static( gentity_t *ent );
void        Use_Func_Rotate( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        SP_func_rotating( gentity_t *ent );
void        SP_func_bobbing( gentity_t *ent );
void        SP_func_pendulum( gentity_t *ent );
void        SP_func_door_rotating( gentity_t *ent );
void        use_trigger_use( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        trigger_use( gentity_t *ent );
void        G_Activate( gentity_t *ent, gentity_t *activator );

//
// g_scr_mover_mp.c
//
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

//
// g_trigger_mp.c
//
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
void        explosive_indicator_think( gentity_t *ent );
void        SP_trigger_lookat( gentity_t *ent );

//
// g_misc_mp.c
//
void        SP_info_camp( gentity_t *self );
void        SP_info_null( gentity_t *self );
void        SP_info_notnull( gentity_t *self );
void        SP_light( gentity_t *self );
void        TeleportPlayer( gentity_t *player, vec3_t origin, vec3_t angles );
void        SP_misc_teleporter_dest( gentity_t *ent );
void        SP_misc_model( gentity_t *ent );
void        use_corona( gentity_t *ent, gentity_t *other, gentity_t *activator );
void        SP_corona( gentity_t *ent );
void        G_InitTurrets( void );
void        G_PlayerTurretPositionAndBlend( gentity_t *player, gentity_t *turret );
void        G_ClientStopUsingTurret( gentity_t *self );
void        turret_think_client( gentity_t *self );
void        turret_think( gentity_t *self );
void        turret_think_init( gentity_t *self );
void        turret_controller( gentity_t *self, unsigned int *partBits );
void        G_FreeTurret( gentity_t *self );
qboolean    G_IsTurretUsable( gentity_t *turret, gentity_t *player );
void        turret_use( gentity_t *self, gentity_t *other, gentity_t *activator );
void        G_SpawnTurret( const char *weaponName, gentity_t *ent );
void        SP_turret( gentity_t *ent );
void        misc_spawner_think( gentity_t *ent );
void        misc_spawner_use( gentity_t *self, gentity_t *other, gentity_t *activator );
void        SP_misc_spawner( gentity_t *ent );
void        miscGunnerEnemyScan( gentity_t *self );

//
// g_team_mp.c
//
void        target_location_linkup( gentity_t *ent );
void        SP_target_location( gentity_t *self );
qboolean    OnSameTeam( gentity_t *ent1, gentity_t *ent2 );
qboolean    InSameSquad( gentity_t *ent1, gentity_t *ent2 );
gentity_t   *Team_GetLocation( gentity_t *ent );
qboolean    Team_GetLocationMsg( gentity_t *ent, char *loc, int loclen );
void        TeamplayInfoMessage( gentity_t *ent );
void        CheckTeamStatus( void );

// g_main_mp.c
extern vmCvar_t g_maxclients;                    // "sv_maxclients"

//
// g_hud_mp.c
//

// HudElem_UpdateClient flags: which of the two ps.hud arrays to rebuild
#define HE_UPDATE_ARCHIVAL      0x0001
#define HE_UPDATE_CURRENT       0x0002

void        HudElem_ClientDisconnect( gentity_t *ent );
void        HudElem_DestroyAll( void );
void        Scr_GetHudElemField( int elemnum, int fieldnum );
void        Scr_SetHudElemField( int elemnum, int fieldnum );
void        Scr_FreeHudElemConstStrings( game_hudelem_t *elem );
void        GScr_NewHudElem( void );
void        GScr_NewClientHudElem( void );
void        GScr_NewTeamHudElem( void );
void        GScr_AddFieldsForHudElems( void );
BuiltinMethod        HudElem_GetMethod( const char **pName );
void        HudElem_UpdateClient( gclient_t *client, int entNum, int flags );

extern game_hudelem_t g_hudelems[];


//
// g_svcmds_mp.c
//
qboolean    G_FilterPacket( char *from );
void        G_ProcessIPBans( void );
void        Svcmd_EntityList_f( void );
gclient_t   *ClientForString( const char *s );
qboolean    ConsoleCommand( void );

// g_main_mp.c
extern vmCvar_t g_banIPs;
extern vmCvar_t g_filterBan;

//
// g_scr_main_mp.c
//

// script object classes
#define SCR_CLASS_ENTITY            0
#define SCR_CLASS_HUDELEM           1
#define SCR_CLASS_NUM               2

#define MAX_GAMETYPES               32

typedef struct {
	char            *pszScript;     // the script's file name, lowercased
	char            *pszName;       // first token of the .txt, or the script name
	int bTeamBased;                 // second token is "team"
} gameTypeScript_t;

typedef struct {
	unsigned int levelscript;
	unsigned int gametypescript;
	struct {
		unsigned int main;
		unsigned int startupgametype;   // CodeCallback_StartGameType
		unsigned int playerconnect;     // CodeCallback_PlayerConnect
		unsigned int playerdisconnect;  // CodeCallback_PlayerDisconnect
		unsigned int playerdamage;      // CodeCallback_PlayerDamage
		unsigned int playerkilled;      // CodeCallback_PlayerKilled
		int iNumGameTypes;
		gameTypeScript_t list[MAX_GAMETYPES];
	} gametype;
	scr_classStruct_t classMap[SCR_CLASS_NUM];
	byte pad[12];
} scr_data_t;

extern scr_data_t g_scr_data;

// interned script strings, allocated by GScr_LoadConsts
typedef struct {
	unsigned short active;
	unsigned short air_strike;
	unsigned short allies;
	unsigned short animdone;
	unsigned short axis;
	unsigned short bodyque;
	unsigned short combat;
	unsigned short connected;
	unsigned short connecting;
	unsigned short count;
	unsigned short current;
	unsigned short crouch;
	unsigned short crowbar;
	unsigned short damage;
	unsigned short death;
	unsigned short disconnected;
	unsigned short dlight;
	unsigned short done;
	unsigned short empty;
	unsigned short enemy;
	unsigned short enemyhidden;
	unsigned short enemyvisible;
	unsigned short entity;
	unsigned short failed;
	unsigned short flamebarrel;
	unsigned short fraction;
	unsigned short func_door;
	unsigned short func_door_rotating;
	unsigned short func_rotating;
	unsigned short func_tramcar;
	unsigned short goal;
	unsigned short grenade;
	unsigned short info_notnull;
	unsigned short invisible;
	unsigned short key1;
	unsigned short key2;
	unsigned short killanimscript;
	unsigned short left;
	unsigned short misc_flak;
	unsigned short misc_mg42;
	unsigned short misc_tagemitter;
	unsigned short mortar;
	unsigned short movedone;
	unsigned short noclass;
	unsigned short noenemy;
	unsigned short noncombat;
	unsigned short normal;
	unsigned short pistol;
	unsigned short plane_waypoint;
	unsigned short player;
	unsigned short position;
	unsigned short primary;
	unsigned short primaryb;
	unsigned short prone;
	unsigned short right;
	unsigned short rocket;
	unsigned short rotatedone;
	unsigned short script_brushmodel;
	unsigned short script_model;
	unsigned short script_origin;
	unsigned short scriptcamera;
	unsigned short spawned;
	unsigned short spectator;
	unsigned short stand;
	unsigned short surfacetype;
	unsigned short tag_engine1;
	unsigned short tag_engine2;
	unsigned short target_location;
	unsigned short target_script_trigger;
	unsigned short tempEntity;
	unsigned short muzzleEntity;
	unsigned short smokegrenade;
	unsigned short touch;
	unsigned short trigger;
	unsigned short trigger_use;
	unsigned short trigger_damage;
	unsigned short trigger_lookat;
	unsigned short truck_cam;
	unsigned short worldspawn;
	unsigned short xmodel;
	unsigned short wehrmacht;
	unsigned short begin;
	unsigned short dynamite;
	unsigned short explosive_indicator;
	unsigned short flamechunk;
	unsigned short follow;
	unsigned short free;
	unsigned short freed;
	unsigned short func_leaky;
	unsigned short info_player_checkpoint;
	unsigned short initialize;
	unsigned short intermission;
	unsigned short item_stamina_brandy;
	unsigned short menuresponse;
	unsigned short misc_gunner_gun;
	unsigned short misc_gunner_ring;
	unsigned short mp_info_player_deathmatch;
	unsigned short mp_info_player_intermission;
	unsigned short mp_team_alliedplayer_respawn;
	unsigned short mp_team_alliedplayer_start;
	unsigned short mp_team_axisplayer_respawn;
	unsigned short mp_team_axisplayer_start;
	unsigned short nail;
	unsigned short not;
	unsigned short playing;
	unsigned short prox_mine;
	unsigned short reset;
	unsigned short script_mover;
	unsigned short script_multiplayer;
	unsigned short spear;
	unsigned short tag_hand;
	unsigned short tag_rider;
	unsigned short tag_ring;
	unsigned short team_CTF_blueflag;
	unsigned short team_CTF_redflag;
	unsigned short team_WOLF_checkpoint;
	unsigned short team_WOLF_objective;
	unsigned short trigger_aidoor;
	unsigned short trigger_flagonly;
	unsigned short trigger_multiple;
	unsigned short trigger_objective_info;
	unsigned short waiting_for_players;
	unsigned short WP;
	unsigned short zombiespit;
	unsigned short none;
	unsigned short dead;
	unsigned short auto_change;
	unsigned short manual_change;
	unsigned short freelook;
	unsigned short squad_alpha;
	unsigned short squad_bravo;
} scr_const_t;

extern scr_const_t scr_const;

// script VM imports, filled in by Scr_FarHook
extern int         ( *Scr_GetBool )( unsigned int num );
extern int         ( *Scr_GetInt )( unsigned int num );
extern scr_anim_t  ( *Scr_GetAnim )( unsigned int num, void *anims );
extern void        ( *Scr_GetAnimTree )();
extern float       ( *Scr_GetFloat )( unsigned int num );
extern const char  *( *Scr_GetString )( unsigned int num );
extern unsigned short ( *Scr_GetConstString )( unsigned int num );
extern const char  *( *Scr_GetDebugString )( unsigned int num );
extern const char  *( *Scr_GetIString )( unsigned int num );
extern void        ( *Scr_GetConstIString )();
extern void        ( *Scr_GetVector )( unsigned int num, vec3_t out );
extern void        ( *Scr_GetFunc )();
extern int         ( *Scr_GetType )( unsigned int num );
extern int         ( *Scr_GetPointerType )( unsigned int num );
extern unsigned int ( *Scr_GetEntityNum )( unsigned int num, int *classnum );
extern unsigned int ( *Scr_GetNumParam )( void );
extern void        ( *Scr_AddBool )( int value );
extern void        ( *Scr_AddInt )( int value );
extern void        ( *Scr_AddFloat )( float value );
extern void        ( *Scr_AddAnim )();
extern void        ( *Scr_AddUndefined )( void );
extern void        ( *Scr_AddEntityNum )( int entnum, int classnum );
extern void        ( *Scr_AddStruct )( void );
extern void        ( *Scr_AddString )( const char *string );
extern void        ( *Scr_AddIString )();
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
extern void        ( *Scr_IsThreadAlive )();
extern void        ( *Scr_Error )( const char *error );
extern void        ( *Scr_ErrorWithDialogMessage )();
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

// g_scr_import_mp.c
void        Scr_Import_ParamError( unsigned int num, const char *error );

const char *SL_ConvertToString( unsigned short id );

struct objective_t;

void        GScr_LoadConsts( void );
void        Scr_LoadLevel( void );
int         GScr_LoadScriptAndLabel( const char *scriptName, const char *label,
                                     qboolean mandatory );
void        GScr_LoadGameTypeScript( void );
void        GScr_LoadLevelScript( void );
void        GScr_PostLoadScripts( void );
void        *Hunk_AllocXAnimCreate( int size );
void        GScr_LoadScripts( void );
void        GScr_FreeScripts( void );
gentity_t   *GetEntity( unsigned int entnum );
gentity_t   *GetPlayerEntity( unsigned int entnum );
unsigned short GScr_AllocString( const char *string );
void        Scr_LocalizationError( int iParm, const char *error );
void        Scr_ConstructMessageString( int firstParam, int msgType, char *string,
                                        int maxLen );
void        Scr_MakeGameMessage( int clientNum, const char *command );
qboolean    G_GetHintStringIndex( int *index, const char *string );
void        G_InitObjectives( void );
qboolean    ObjectiveStateIndexFromString( int *outState, unsigned short stateName );
void        ClearObjective_OnEntity( objective_t *objective );
void        ClearObjective( objective_t *objective );
void        SetObjectiveIcon( unsigned int paramIndex, objective_t *objective );
int         GScr_GetScriptMenuIndex( const char *name );
int         GScr_GetStatusIconIndex( const char *name );
int         GScr_GetHeadIconIndex( const char *name );
void        Scr_SetFog( const char *cmdName, float nearDist, float farDist, float density,
                        float red, float green, float blue, float transitionTime );
void        Scr_SetOrigin( gentity_t *ent, int fieldnum );
void        Scr_SetAngles( gentity_t *ent, int fieldnum );
void        Scr_SetHealth( gentity_t *ent, int fieldnum );
void        GScr_AddVector( const float *value );
void        GScr_AddEntity( gentity_t *ent );
void        Scr_ParseGameTypeList( void );
// returns the display name of a gametype, NULL if it is not a valid one
const char  *Scr_GetGameTypeNameForScript( const char *gameType );
qboolean    Scr_IsValidGameType( const char *gameType );
void        Scr_LoadGameType( void );
void        Scr_StartupGameType( void );
void        Scr_PlayerConnect( gentity_t *ent );
void        Scr_PlayerDisconnect( gentity_t *ent );
void        Scr_PlayerKilled( gentity_t *self, gentity_t *inflictor, gentity_t *attacker,
                              int damage, int mod, int weapon, const float *dir, int hitLoc );
int         Scr_LoadRead( int len );
void        *Scr_FarHook( void *scrImports );

//
// g_debug_mp.c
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

// com_math.c
vec_t       VectorNormalize2( const vec3_t v, vec3_t out );
void        PerpendicularVector( vec3_t dst, const vec3_t src );

#endif
