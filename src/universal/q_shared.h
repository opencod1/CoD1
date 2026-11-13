// q_shared.h -- included first by ALL program modules.
// A user mod should never modify this file

#ifndef __Q_SHARED_H__
#define __Q_SHARED_H__

#include <stddef.h>

// __inline, for a function other units call as well: newer compilers keep no
// out-of-line copy of one for them, so there it is an ordinary function
#if _MSC_VER > 1300
#define Q_EXTERN_INLINE
#else
#define Q_EXTERN_INLINE __inline
#endif

#define MAX_QPATH               64      // max length of a quake game pathname
#define MAX_NAME_LENGTH         32      // max length of a client name

// the game guarantees that no string from the network will ever
// exceed MAX_STRING_CHARS
#define MAX_STRING_CHARS        1024    // max length of a string passed to Cmd_TokenizeString
#define MAX_TOKEN_CHARS         1024    // max length of an individual token

#define MAX_INFO_STRING         1024

typedef unsigned char byte;

// the single player game module is C++, which won't assign an int to an enum
#if defined( __cplusplus ) && defined( GAMEDLL )
typedef int qboolean;
enum { qfalse, qtrue };
#else
typedef enum qboolean_e {
	qfalse,
	qtrue,
} qboolean;
#endif

// parameters to the main Error routine
typedef enum errorParm_e {
	ERR_FATAL,                  // exit the entire game with a popup window
	ERR_DROP,                   // print to console and disconnect from game
	ERR_SERVERDISCONNECT,       // don't kill server
	ERR_DISCONNECT,             // client disconnected from the server
	ERR_NEED_CD,                // pop up the need-cd dialog
	ERR_AUTOUPDATE,
	ERR_SCRIPT,                 // Com_Error demotes these two to ERR_DROP
	ERR_LOCALIZATION,
} errorParm_t;

/*
==============================================================

MATHLIB

==============================================================
*/

typedef float vec_t;
typedef float vec3_t[3];
typedef float vec4_t[4];

#ifndef M_PI
#define M_PI        3.14159265358979323846f // matches value in gcc v2 math.h
#endif

extern const vec3_t vec3_origin;

extern const vec4_t g_color_table[8];

#define DotProduct( x,y )           ( (x)[0]*(y)[0] + (x)[1]*(y)[1] + (x)[2]*(y)[2] )
#define VectorSubtract( a,b,c )     ( (c)[0]=(a)[0]-(b)[0],(c)[1]=(a)[1]-(b)[1],(c)[2]=(a)[2]-(b)[2] )
#define VectorAdd( a,b,c )          ( (c)[0]=(a)[0]+(b)[0],(c)[1]=(a)[1]+(b)[1],(c)[2]=(a)[2]+(b)[2] )
#define VectorCopy( a,b )           ( (b)[0]=(a)[0],(b)[1]=(a)[1],(b)[2]=(a)[2] )
#define VectorScale( v,s,o )        ( (o)[0]=(v)[0]*(s),(o)[1]=(v)[1]*(s),(o)[2]=(v)[2]*(s) )
#define VectorMA( v,s,b,o )         ( (o)[0]=(v)[0]+(b)[0]*(s),(o)[1]=(v)[1]+(b)[1]*(s),(o)[2]=(v)[2]+(b)[2]*(s) )
#define VectorClear( a )            ( (a)[0]=(a)[1]=(a)[2]=0 )
#define VectorNegate( a,b )         ( (b)[0]=-(a)[0],(b)[1]=-(a)[1],(b)[2]=-(a)[2] )
#define VectorSet( v, x, y, z )     ( (v)[0]=(x),(v)[1]=(y),(v)[2]=(z) )
#define Vector4Copy( a,b )          ( (b)[0]=(a)[0],(b)[1]=(a)[1],(b)[2]=(a)[2],(b)[3]=(a)[3] )

#define SnapVector( v ) {v[0] = ( (int)( v[0] ) ); v[1] = ( (int)( v[1] ) ); v[2] = ( (int)( v[2] ) );}

#define random()    ( rand() * ( 1.0f / 32768.0f ) )
#define crandom()   ( 2.0f * random() - 1.0f )

#define ANGLE2SHORT( x )  ( (int)( ( x ) * ( 65536 / 360.0f ) ) & 65535 )
#define SHORT2ANGLE( x )  ( ( x ) * ( 360.0f / 65536 ) )

void CrossProduct( const vec3_t v1, const vec3_t v2, vec3_t cross );
vec_t VectorLength( const vec3_t v );
vec_t VectorNormalize( vec3_t v );
void AngleVectors( const vec3_t angles, vec3_t forward, vec3_t right, vec3_t up );
void SinCos( float radians, float *sinOut, float *cosOut );
#ifndef SINGLEPLAYER
float __fsqrt( float number );
#endif

qboolean Com_BitCheck( const int array[], int bitNum );
float GetLeanFraction( float f );
float UnGetLeanFraction( float f );
void AddLeanToPosition( float *pos, float yaw, float leanFrac, float leanDist, float scale );

/*
==============================================================

COLLISION DETECTION

==============================================================
*/

// plane_t structure
// !!! if this is changed, it must be changed in asm code too !!!
typedef struct {
	vec3_t origin;
	vec3_t axis[3];
} orientation_t;

typedef struct cplane_t {
	vec3_t normal;
	float dist;
	byte type;                      // for fast side tests: 0,1,2 = axial, 3 = nonaxial
	byte signbits;                  // signx + (signy<<1) + (signz<<2), used as lookup during collision
	byte pad[2];
} cplane_t;

// a trace is returned when a box is swept through the world
typedef struct trace_t {
	float fraction;                 // time completed, 1.0 = didn't hit anything
	vec3_t endpos;                  // final position
	vec3_t normal;                  // surface normal at impact, transformed to world space
	int surfaceFlags;               // surface hit
	int contents;                   // contents on other side of surface hit
	int material;
	unsigned short entityNum;       // entity the contacted surface is a part of
	unsigned short partName;
	unsigned short partGroup;
	byte allsolid;
	byte startsolid;                // if true, the initial point was in a solid area
} trace_t;

// trace->entityNum can also be 0 to (MAX_GENTITIES-1)
// or ENTITYNUM_NONE, ENTITYNUM_WORLD

/*
=============================================================================

						HANDLES AND FILE ACCESS

=============================================================================
*/

typedef int qhandle_t;
typedef int sfxHandle_t;
typedef int clipHandle_t;
typedef int fileHandle_t;

// 64-bit integers for global rankings interface
typedef struct {
	byte b0, b1, b2, b3, b4, b5, b6, b7;
} qint64;
// mode parm for FS_FOpenFile
typedef enum fsMode_t {
	FS_READ,
	FS_WRITE,
	FS_APPEND,
	FS_APPEND_SYNC,
} fsMode_t;

typedef enum fsOrigin_t {
	FS_SEEK_CUR,
	FS_SEEK_END,
	FS_SEEK_SET,
} fsOrigin_t;

/*
==========================================================

CVARS (console variables)

Many variables can be used for cheating purposes, so when
cheats is zero, force all unspecified variables to their
default values.
==========================================================
*/

typedef int cvarHandle_t;

typedef enum cvarFlags_e {
	CVAR_ARCHIVE             = 0x1,     // set to cause it to be saved to vars.rc
	                                    // used for system variables, not for player
	                                    // specific configurations
	CVAR_USERINFO            = 0x2,     // sent to server on connect or change
	CVAR_SERVERINFO          = 0x4,     // sent in response to front end requests
	CVAR_SYSTEMINFO          = 0x8,     // these cvars will be duplicated on all clients
	CVAR_INIT                = 0x10,    // don't allow change from console at all,
	                                    // but can be set from the command line
	CVAR_LATCH               = 0x20,    // will only change when C code next does
	                                    // a Cvar_Get(), so it can't be changed
	                                    // without proper initialization.  modified
	                                    // will be set, even though the value hasn't
	                                    // changed yet
	CVAR_ROM                 = 0x40,    // display only, cannot be set by user at all
	CVAR_USER_CREATED        = 0x80,    // created by a set command
	CVAR_TEMP                = 0x100,   // can be set even when cheats are disabled, but is not archived
	CVAR_CHEAT               = 0x200,   // can not be changed if cheats are disabled
	CVAR_NORESTART           = 0x400,   // do not clear when a cvar_restart is issued
	CVAR_WOLFINFO            = 0x800,   // like userinfo, but for multiplayer info
	CVAR_UNSAFE              = 0x1000,
	CVAR_SERVERINFO_NOUPDATE = 0x2000,
} cvarFlags_t;

enum {
	MAX_CVAR_VALUE_STRING = 0x100,
	MAX_CVAR_NAME_LENGTH  = 0x40,
	MAX_CVARS             = 0x400,
};

// the modules that run in the virtual machine can't access the cvar_t directly,
// so they must ask for structured updates
typedef struct {
	cvarHandle_t handle;
	int modificationCount;
	float value;
	int integer;
	char string[MAX_CVAR_VALUE_STRING];
} vmCvar_t;

// nothing outside the Cvar_*() functions should modify these fields!
typedef struct cvar_s {
	char            *name;
	char            *string;
	char            *resetString;       // cvar_restart will reset to this value
	char            *latchedString;     // for CVAR_LATCH vars
	cvarFlags_t flags;
	qboolean modified;                  // set each time the cvar is changed
	int modificationCount;              // incremented each time the cvar is changed
	float value;                        // atof( string )
	int integer;                        // atoi( string )
	struct cvar_s   *next;
	struct cvar_s   *hashNext;
} cvar_t;

/*
=============================================================================

						CONFIGSTRINGS

=============================================================================
*/

enum {
	MAX_CONFIGSTRINGS = 0x800,
};

#define MAX_CLIENTS             64      // absolute limit

// bit field limits
#ifdef SINGLEPLAYER
#define GENTITYNUM_BITS         11      // the client reads the local server's entities
#else
#define GENTITYNUM_BITS         10      // don't need to send any more
#endif
#define MAX_GENTITIES           ( 1 << GENTITYNUM_BITS )

// entitynums are communicated with GENTITY_BITS, so any reserved
// values thatare going to be communcated over the net need to
// also be in this range
#define ENTITYNUM_NONE          ( MAX_GENTITIES - 1 )
#define ENTITYNUM_WORLD         ( MAX_GENTITIES - 2 )

/*
=============================================================================

						PLAYER STATE

=============================================================================
*/

typedef enum pmtype_t {
	PM_NORMAL,          // can accelerate and turn
	PM_NORMAL_LINKED,
	PM_NOCLIP,          // noclip movement
	PM_UFO,
#ifdef SINGLEPLAYER
	PM_DEAD,            // no acceleration or turning, but free falling
	PM_DEAD_LINKED,
#else
	PM_SPECTATOR,       // still run into walls
	PM_INTERMISSION,    // no movement or status bar
	PM_DEAD,            // no acceleration or turning, but free falling
	PM_DEAD_LINKED,
#endif
} pmtype_t;

typedef enum weaponstate_t {
	WEAPON_READY,
	WEAPON_RAISING,
	WEAPON_DROPPING,
	WEAPON_FIRING,
	WEAPON_RECHAMBERING,
	WEAPON_RELOADING,
	WEAPON_RELOADING_INTERUPT,
	WEAPON_RELOAD_START,
	WEAPON_RELOAD_START_INTERUPT,
	WEAPON_RELOAD_END,
	WEAPON_MELEE_INIT,
	WEAPON_MELEE_FIRE,
	WEAPONSTATES_NUM,
} weaponstate_t;

// usercmd_t is sent to the server each client frame
typedef struct usercmd_t {
	int serverTime;
	byte buttons;                   // console, chat, ads, attack, use
	byte wbuttons;                  // lean left, lean right, reload
	byte weapon;
	byte flags;
	int angles[3];
	signed char forwardmove;
	signed char rightmove;
	signed char upmove;
#ifdef SINGLEPLAYER
	float gunAimValues[5];      // gun pitch, yaw and x/y/z offset, from the cgame
#endif
} usercmd_t;

typedef struct objective_t {
	int state;
	vec3_t origin;
	int entNum;
	int teamNum;
	int icon;
} objective_t;

// the server writes a hud element color as one packed int; the client reads
// it a byte at a time
typedef union hudelem_color_t {
	struct {
		byte r;
		byte g;
		byte b;
		byte a;
	};
	int rgba;
} hudelem_color_t;

typedef enum {
	HE_TYPE_FREE,
	HE_TYPE_TEXT,
	HE_TYPE_VALUE,
	HE_TYPE_SHADER,
	HE_TYPE_TIMER_DOWN,
	HE_TYPE_TIMER_UP,
	HE_TYPE_TENTHS_TIMER_DOWN,
	HE_TYPE_TENTHS_TIMER_UP,
	HE_TYPE_CLOCK_DOWN,
	HE_TYPE_CLOCK_UP
} he_type_t;

// a script-created HUD element as it is sent in playerState_t.hud
typedef struct hudelem_t {
	he_type_t type;                       // HE_TYPE_FREE = free slot
	int x;
	int y;
	float fontScale;
	int font;
	int alignX;
	int alignY;
	hudelem_color_t color;
	hudelem_color_t fromColor;      // fadeOverTime source color
	int fadeStartTime;
	int fadeTime;
	int label;                      // localized string index
	int width;
	int height;
	int shaderIndex;
	int fromWidth;
	int fromHeight;
	int scaleStartTime;
	int scaleTime;
	int fromX;
	int fromY;
	int moveStartTime;
	int moveTime;
	int time;                       // when a timer runs out
	int duration;                   // setClock's total clock time
	float value;
	int text;                       // localized string index
	float sort;
} hudelem_t;

typedef struct hudElemState_t {
	hudelem_t current[31];
	hudelem_t archival[31];
} hudElemState_t;

// playerState_t is the information needed by both the client and server
// to predict player motion and actions
// nothing outside of pmove should modify these, or some degree of prediction error
// will occur

// you can't add anything to this without modifying the code in msg.c

// playerState_t is a full superset of entityState_t as it is used by players,
// so if a playerState_t is transmitted, the entityState_t can be fully derived
// from it.
#ifdef SINGLEPLAYER
#define MAX_HUDELEMENTS     256
#endif
typedef struct playerState_s {
	int commandTime;                // cmd->serverTime of last executed command
	pmtype_t pm_type;
	int bobCycle;                   // for view bobbing and footstep generation
	int pm_flags;                   // ducked, jump_held, etc
	int pm_time;
	vec3_t origin;
	vec3_t velocity;
	int weaponTime;
	int weaponDelay;                // for weapons that don't fire immediately when 'fire' is hit (grenades, venom, ...)
	int grenadeTimeLeft;            // for delayed grenade throwing.  this is set to a #define for grenade
	                                // lifetime when the attack button goes down, then when attack is released
	                                // this is the amount of time left before the grenade goes off (or if it
	                                // gets to 0 while in players hand, it explodes)
	int iFoliageSoundTime;
	int gravity;
	float leanf;                    // amount of 'lean' when player is looking around corner
	int speed;
	int delta_angles[3];            // add to command angles to get view direction
	                                // changed by spawns, rotating objects, and teleporters
	int groundEntityNum;            // ENTITYNUM_NONE = in air
	vec3_t vLadderVec;
	int jumpTime;
	float fJumpPeak;
#ifndef SINGLEPLAYER
	int legsTimer;                  // don't change low priority animations until this runs out
	int legsAnim;                   // mask off ANIM_TOGGLEBIT
	int torsoTimer;                 // don't change low priority animations until this runs out
	int torsoAnim;                  // mask off ANIM_TOGGLEBIT
#endif
	int movementDir;                // a number 0 to 7 that represents the reletive angle
	                                // of movement to the view angle (axial and diagonals)
	                                // when at rest, the value will remain unchanged
	                                // used to twist the legs during strafing
	int eFlags;                     // copied to entityState_t->eFlags
	int eventSequence;              // pmove generated events
	int events[4];
	int eventParms[4];
	int oldEventSequence;           // so we can see which events have been added since we last converted to entityState_t
	int clientNum;                  // ranges from 0 to MAX_CLIENTS-1

	// weapon info
	unsigned int weapon;            // copied to entityState_t->weapon
	weaponstate_t weaponstate;
	float fWeaponPosFrac;
	int viewmodelIndex;
	vec3_t viewangles;              // for fixed views
	int viewHeightTarget;
	float viewHeightCurrent;
	int viewHeightLerpTime;
	int viewHeightLerpTarget;
	int viewHeightLerpDown;
	float viewHeightLerpPosAdj;

	// damage feedback
	int damageEvent;                // when it changes, latch the other parms
	int damageYaw;
	int damagePitch;
	int damageCount;
#ifdef SINGLEPLAYER
	int stats[4];
#else
	int stats[6];
#endif
	int ammo[64];                   // total amount of ammo
	int ammoclip[64];               // ammo in clip
	int weapons[2];                 // 64 bits for weapons held
	char weaponslots[8];
	int weaponrechamber[2];

	// allow for individual bounding boxes
	vec3_t mins;
	vec3_t maxs;
	int proneViewHeight;
	int crouchViewHeight;
	int standViewHeight;
	int deadViewHeight;

	// variable movement speed
	float walkSpeedScale;
	float runSpeedScale;
	float proneSpeedScale;
	float crouchSpeedScale;
	float strafeSpeedScale;
	float backSpeedScale;
	float leanSpeedScale;
	float proneDirection;
	float proneDirectionPitch;
	float proneTorsoPitch;

	// view locking for mg42
	int viewlocked;
	int viewlocked_entNum;
#ifdef SINGLEPLAYER
	vec3_t linkAngles;
#endif
	float friction;
	int gunfx;
	int serverCursorHint;           // what type of cursor hint the server is dictating
	int serverCursorHintVal;        // a value (0-255) associated with the above
	int serverCursorHintString;
	trace_t serverCursorHintTrace;  // not communicated over net, but used to store the current server-side cursorhint trace
	int iCompassFriendInfo;
#ifdef SINGLEPLAYER
	int iCompassTankInfo;
#endif
	float fTorsoHeight;
	float fTorsoPitch;
	float fWaistPitch;
	int entityEventSequence;
	int weapAnim;
	float aimSpreadScale;
	int shellshockIndex;
	int shellshockTime;
	int shellshockDuration;
#ifdef SINGLEPLAYER
	hudelem_t hud[MAX_HUDELEMENTS];
#else
	objective_t objective[16];
	hudElemState_t hud;
	int ping;                       // server to game info for scoreboard
	int deltaTime;
#endif
} playerState_t;

/*
=============================================================================

						PARSER

	The state of the parse in progress is public, as the renderer
	reads it directly.

=============================================================================
*/

typedef struct parseInfo_t {
	char token[1024];
	int lines;
	qboolean ungetReady;
	qboolean spaceDelimited;
	qboolean csv;
	qboolean negativeNumbers;
	int backup_lines;
	char            *backup_text;
	char parseFile[64];
} parseInfo_t;

// a saved parse position
typedef struct {
	int lines;
	const char *text;               // the saved *data_p
	qboolean ungetToken;
	int backup_lines;
	const char *backup_text;
} com_parse_mark_t;

//
// field tables for ParseConfigStringToStruct
//
typedef struct cspField_t {
	const char *szName;
	int iOffset;
	int iFieldType;
} cspField_t;

//
// the precompiler's token, handed to the modules by PC_ReadTokenHandle
//
#define MAX_TOKENLENGTH         1024

typedef struct pc_token_s {
	int type;
	int subtype;
	int intvalue;
	float floatvalue;
	char string[MAX_TOKENLENGTH];
} pc_token_t;

/*
=============================================================================

						ENTITY STATE

=============================================================================
*/

#define MAX_GAMESTATE_CHARS     16000

// models attached to an entity or client by tag
#define MAX_ATTACHED_MODELS     6

typedef struct gameState_t {
	int stringOffsets[MAX_CONFIGSTRINGS];
	char stringData[MAX_GAMESTATE_CHARS];
	int dataCount;
} gameState_t;

typedef enum trType_e {
	TR_STATIONARY,
	TR_INTERPOLATE,         // non-parametric, but interpolate between snapshots
	TR_LINEAR,
	TR_LINEAR_STOP,
	TR_SINE,                // value = base + sin( time / duration ) * delta
	TR_GRAVITY,
	TR_GRAVITY_LOW,
	TR_GRAVITY_FLOAT,       // super low grav with no gravity acceleration (floating feathers/fabric/leaves/...)
	TR_GRAVITY_PAUSED,      // has stopped, but will still do a short trace to see if it should be switched back to TR_GRAVITY
	TR_ACCELERATE,          // trDelta is the ultimate speed
	TR_DECCELERATE          // trDelta is the starting speed
} trType_t;

typedef struct trajectory_t {
	trType_t trType;
	int trTime;
	int trDuration;                 // if non 0, trTime + trDuration = stop time
	vec3_t trBase;
	vec3_t trDelta;                 // velocity, etc
} trajectory_t;

#define MAX_EVENTS              4       // max events per frame before we drop event

// entityState_t is the information conveyed from the server
// in an update message about entities that the client will
// need to render in some way
// Different eTypes may use the information in different ways
// The messages are delta compressed, so it doesn't really matter if
// the structure size is fairly large
//
// NOTE: all fields in here must be 32 bits (or those within sub-structures)
typedef struct entityState_s {
#ifdef SINGLEPLAYER
	// single player sends entity numbers only: cgame reads the server's entities directly
	byte eType;                     // entityType_t
	byte loopSound;                 // constantly loop this sound
	byte surfType;
	byte weapon;                    // determines weapon and flash model, etc
	byte eventParm;
	byte scale;
	unsigned short number;          // entity index
	unsigned short otherEntityNum;  // shotgun sources, etc
	unsigned short groundEntityNum; // ENTITYNUM_NONE = in air
	unsigned short index;           // item, model or inline model index
	short reserved;
#else
	int number;                     // entity index
	int eType;                      // entityType_t
#endif
	int eFlags;
	trajectory_t pos;               // for calculating position
	trajectory_t apos;              // for calculating angles
	int time;
	int time2;
	vec3_t origin2;
	vec3_t angles2;
#ifdef SINGLEPLAYER
	int constantLight;              // r + (g<<8) + (b<<16) + (intensity<<24)
	int solid;                      // for client side prediction, trap_linkentity sets this properly
	int eventSequence;              // pmove generated events
	byte events[MAX_EVENTS];
	byte eventParms[MAX_EVENTS];
	float leanf;
	int dmgFlags;                   // to pass along additional information for damage effects
	int useCount;                   // a new value means a new entity in the slot
#else
	int otherEntityNum;             // shotgun sources, etc
	int attackerEntityNum;
	int groundEntityNum;            // -1 = in air
	int constantLight;              // r + (g<<8) + (b<<16) + (intensity<<24)
	int loopSound;                  // constantly loop this sound
	int surfType;
	int index;
	int clientNum;                  // 0 to (MAX_CLIENTS - 1), for players and corpses
	int iHeadIcon;
	int iHeadIconTeam;
	int solid;                      // for client side prediction, trap_linkentity sets this properly
	int eventParm;
	int eventSequence;              // pmove generated events
	int events[MAX_EVENTS];
	int eventParms[MAX_EVENTS];
	int weapon;                     // determines weapon and flash model, etc
	int legsAnim;                   // mask off ANIM_TOGGLEBIT
	int torsoAnim;                  // mask off ANIM_TOGGLEBIT
	float leanf;
	int scale;
	int dmgFlags;                   // to pass along additional information for damage effects for players/ Also used for cursorhints for non-player entities
	int animMovetype;               // clients can't derive movetype of other clients for anim scripting system
	float fTorsoHeight;
	float fTorsoPitch;
	float fWaistPitch;
#endif
} entityState_t;

// the per-client information the server sends along with each snapshot
typedef struct clientState_s {
	int clientNum;
	int team;
	int modelindex;                 // CS_MODELS index
	int attachModelIndex[MAX_ATTACHED_MODELS];  // CS_MODELS indexes
	int attachTagIndex[MAX_ATTACHED_MODELS];    // CS_TAGS indexes
	char name[MAX_NAME_LENGTH];
} clientState_t;

typedef enum {
	CA_DISCONNECTED,                // not talking to a server
#ifdef SINGLEPLAYER
	CA_LOADING,                     // the local server is loading a level
#else
	CA_CONNECTING,                  // sending request packets to the server
	CA_CHALLENGING,                 // sending challenge packets to the server
	CA_CONNECTED,                   // netchan_t established, getting gamestate
	CA_LOADING,                     // only during cgame initialization, never during main loop
	CA_PRIMED,                      // got gamestate, waiting for first frame
#endif
	CA_ACTIVE,                      // game views should be displayed
	CA_CINEMATIC,                   // playing a cinematic or a static pic, not connected to a server
#ifdef SINGLEPLAYER
	CA_LOGO,
	CA_PRIMED                       // cgame is up, waiting for the first snapshot
#else
	CA_LOGO
#endif
} connstate_t;

// real time
typedef struct qtime_s {
	int tm_sec;                     // seconds after the minute - [0,59]
	int tm_min;                     // minutes after the hour - [0,59]
	int tm_hour;                    // hours since midnight - [0,23]
	int tm_mday;                    // day of the month - [1,31]
	int tm_mon;                     // months since January - [0,11]
	int tm_year;                    // years since 1900
	int tm_wday;                    // days since Sunday - [0,6]
	int tm_yday;                    // days since January 1 - [0,365]
	int tm_isdst;                   // daylight savings time flag
} qtime_t;

// script animation handle: anim tree and index into it
typedef struct scr_anim_s {
	unsigned short index;
	unsigned short tree;
} scr_anim_t;

// one bone of a DObj's pose
typedef struct DObjAnimMat_s {
	vec4_t quat;
	float weight;                   // accumulated contribution weight
	vec3_t trans;
} DObjAnimMat;

// one entry of the model list handed to DObjCreate
typedef struct DObjModel_s {
	struct XModel_s *model;
	const char *tagName;            // bone of the parent model to attach to, NULL for the base model
	short negativeModelIndex;       // the game's negated model index, the client's model handle
#ifndef SINGLEPLAYER
	qboolean ignoreCollision;
#endif
} DObjModel;

// a deferred animation notify, handed to the cgame by DObjGetClientNotifyList
typedef struct XAnimNotify_s {
	const char *name;
	unsigned short type;
	float timeFrac;
} XAnimNotify_t;

// the table Scr_SetClassMap is handed by the game module: a field-map object
// handle and a name per entry
typedef struct scr_classStruct_s {
	unsigned short id;
	const char *name;
} scr_classStruct_t;

// one performance warning icon, handed to the cgame by StatMon_GetStatsArray
typedef struct statmonitor_s {
	int endtime;
	qhandle_t material;
} statmonitor_t;

// one line of cg_drawSoundOverlay, filled by MSS_GetSoundOverlay
typedef struct {
	const char *name;
	float vol;
	float rvol;
	int hz;
	float pit;
} mssOverlay_t;

#ifdef SINGLEPLAYER
#ifdef __cplusplus
// q_shared.c's color constants: a const definition has internal linkage in C++
// unless this declaration is in view
extern const vec4_t colorBlack;
extern const vec4_t colorRed;
extern const vec4_t colorGreen;
extern const vec4_t colorLtGreen;
extern const vec4_t colorBlue;
extern const vec4_t colorYellow;
extern const vec4_t colorLtYellow;
extern const vec4_t colorMdYellow;
extern const vec4_t colorMagenta;
extern const vec4_t colorCyan;
extern const vec4_t colorLtCyan;
extern const vec4_t colorMdCyan;
extern const vec4_t colorDkCyan;
extern const vec4_t colorWhite;
extern const vec4_t colorLtGrey;
extern const vec4_t colorMdGrey;
extern const vec4_t colorDkGrey;
extern const vec4_t colorOrange;
extern const vec4_t colorLtOrange;
#endif
#endif
#endif  /* __Q_SHARED_H__ */
