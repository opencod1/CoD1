// g_scr_main.cpp -- the game module's script builtins, methods and constants

#include "g_local.h"

/*
==============================================================================

SCRIPT SYSTEM IMPORTS

Scr_FarHook copies the script system's exports over these pointers, so they
have to stay together and in this order.

==============================================================================
*/

/* the callbacks Scr_FarHook returns to the script system */
void ( *scr_gameExports[5] )( void );

#pragma bss_seg( ".bss$scri000" )
int         ( *Scr_GetBool )( unsigned int num );
#pragma bss_seg( ".bss$scri001" )
int         ( *Scr_GetInt )( unsigned int num );
#pragma bss_seg( ".bss$scri002" )
scr_anim_t  ( *Scr_GetAnim )( unsigned int num, void *anims );
#pragma bss_seg( ".bss$scri003" )
void        *( *Scr_GetAnimTree )( unsigned int num );
#pragma bss_seg( ".bss$scri004" )
float       ( *Scr_GetFloat )( unsigned int num );
#pragma bss_seg( ".bss$scri005" )
const char  *( *Scr_GetString )( unsigned int num );
#pragma bss_seg( ".bss$scri006" )
unsigned short ( *Scr_GetConstString )( unsigned int num );
#pragma bss_seg( ".bss$scri007" )
const char  *( *Scr_GetDebugString )( unsigned int num );
#pragma bss_seg( ".bss$scri008" )
const char  *( *Scr_GetIString )( unsigned int num );
#pragma bss_seg( ".bss$scri009" )
void        ( *Scr_GetConstIString )();
#pragma bss_seg( ".bss$scri010" )
void        ( *Scr_GetVector )( unsigned int num, vec3_t out );
#pragma bss_seg( ".bss$scri011" )
int         ( *Scr_GetFunc )( unsigned int num );
#pragma bss_seg( ".bss$scri012" )
int         ( *Scr_GetType )( unsigned int num );
#pragma bss_seg( ".bss$scri013" )
int         ( *Scr_GetPointerType )( unsigned int num );
#pragma bss_seg( ".bss$scri014" )
unsigned int ( *Scr_GetEntityNum )( unsigned int num, int *classnum );
#pragma bss_seg( ".bss$scri015" )
unsigned int ( *Scr_GetNumParam )( void );
#pragma bss_seg( ".bss$scri016" )
void        ( *Scr_AddBool )( int value );
#pragma bss_seg( ".bss$scri017" )
void        ( *Scr_AddInt )( int value );
#pragma bss_seg( ".bss$scri018" )
void        ( *Scr_AddFloat )( float value );
#pragma bss_seg( ".bss$scri019" )
void        ( *Scr_AddAnim )( scr_anim_t anim );
#pragma bss_seg( ".bss$scri020" )
void        ( *Scr_AddUndefined )( void );
#pragma bss_seg( ".bss$scri021" )
void        ( *Scr_AddEntityNum )( int entnum, int classnum );
#pragma bss_seg( ".bss$scri022" )
void        ( *Scr_AddStruct )( void );
#pragma bss_seg( ".bss$scri023" )
void        ( *Scr_AddString )( const char *string );
#pragma bss_seg( ".bss$scri024" )
void        ( *Scr_AddIString )( const char *string );
#pragma bss_seg( ".bss$scri025" )
void        ( *Scr_AddConstString )( unsigned short id );
#pragma bss_seg( ".bss$scri026" )
void        ( *Scr_AddVector )( const float *value );
#pragma bss_seg( ".bss$scri027" )
void        ( *Scr_AddObject )( unsigned short id );
#pragma bss_seg( ".bss$scri028" )
void        ( *Scr_AddArray )( void );
#pragma bss_seg( ".bss$scri029" )
void        ( *Scr_AddArrayStringIndexed )( unsigned short id );
#pragma bss_seg( ".bss$scri030" )
void        ( *Scr_MakeArray )( void );
#pragma bss_seg( ".bss$scri031" )
void        ( *Scr_BeginLoadScripts )( void );
#pragma bss_seg( ".bss$scri032" )
void        ( *Scr_BeginLoadAnimTrees )();
#pragma bss_seg( ".bss$scri033" )
void        ( *Scr_EndLoadScripts )( void );
#pragma bss_seg( ".bss$scri034" )
void        ( *Scr_EndLoadAnimTrees )( void );
#pragma bss_seg( ".bss$scri035" )
void        ( *Scr_PrecacheAnimTrees )( void *( *allocFn )( int size ) );
#pragma bss_seg( ".bss$scri036" )
void        ( *Scr_FreeScripts )( int bComplete );
#pragma bss_seg( ".bss$scri037" )
void        ( *Scr_FreeGameVariable )( int bComplete );
#pragma bss_seg( ".bss$scri038" )
void        ( *Scr_ShutdownSystem )( int bComplete );
#pragma bss_seg( ".bss$scri039" )
int         ( *Scr_IsSystemActive )( int bComplete );
#pragma bss_seg( ".bss$scri040" )
void        ( *Scr_AddExecThread )();
#pragma bss_seg( ".bss$scri041" )
void        ( *Scr_AddExecEntThreadNum )( int entnum, int classnum, int handle, unsigned int paramcount );
#pragma bss_seg( ".bss$scri042" )
unsigned short ( *Scr_ExecThread )( unsigned int handle, unsigned int paramcount );
#pragma bss_seg( ".bss$scri043" )
unsigned short ( *Scr_ExecEntThreadNum )( int entnum, int classnum, int handle, unsigned int paramcount );
#pragma bss_seg( ".bss$scri044" )
int         ( *Scr_IsThreadAlive )( unsigned short thread );
#pragma bss_seg( ".bss$scri045" )
void        ( *Scr_Error )( const char *error );
#pragma bss_seg( ".bss$scri046" )
void        ( *Scr_ErrorWithDialogMessage )( const char *error, const char *dialogMessage );
#pragma bss_seg( ".bss$scri047" )
void        ( *Scr_ParamError )( unsigned int num, const char *error );
#pragma bss_seg( ".bss$scri048" )
void        ( *Scr_ObjectError )( const char *error );
#pragma bss_seg( ".bss$scri049" )
void        ( *Scr_SetDynamicEntityField )( int entnum, int classnum, unsigned short fieldnum );
#pragma bss_seg( ".bss$scri050" )
void        ( *Scr_FreeEntityNum )( int entnum, int classnum );
#pragma bss_seg( ".bss$scri051" )
unsigned short ( *Scr_GetEntityId )( int entnum, int classnum );
#pragma bss_seg( ".bss$scri052" )
void        ( *Scr_SetClassMap )( scr_classStruct_t *classMap, unsigned int count );
#pragma bss_seg( ".bss$scri053" )
void        ( *Scr_RemoveClassMap )( void );
#pragma bss_seg( ".bss$scri054" )
void        ( *Scr_Reserved1 )();
#pragma bss_seg( ".bss$scri055" )
void        ( *Scr_Reserved2 )();
#pragma bss_seg( ".bss$scri056" )
void        ( *Scr_AddClassField )( unsigned short classnum, const char *name, unsigned short fieldnum );
#pragma bss_seg( ".bss$scri057" )
void        ( *Scr_AddFields )( const char *path, const char *extension );
#pragma bss_seg( ".bss$scri058" )
unsigned short ( *Scr_FindField )( const char *name, int *type );
#pragma bss_seg( ".bss$scri059" )
int         ( *Scr_GetOffset )( unsigned short classnum, const char *name );
#pragma bss_seg( ".bss$scri060" )
void        ( *Scr_CopyEntityNum )( int sourceEntnum, int destEntnum, int classnum );
#pragma bss_seg( ".bss$scri061" )
void        ( *Scr_Init )();
#pragma bss_seg( ".bss$scri062" )
void        ( *Scr_Shutdown )();
#pragma bss_seg( ".bss$scri063" )
void        ( *Scr_Abort )();
#pragma bss_seg( ".bss$scri064" )
void        ( *Scr_SetLoading )( int loading );
#pragma bss_seg( ".bss$scri065" )
void        ( *Scr_AllocGameVariable )( int classnum, int time );
#pragma bss_seg( ".bss$scri066" )
void        ( *Scr_InitSystem )( void );
#pragma bss_seg( ".bss$scri067" )
void        ( *Scr_GetChecksum )();
#pragma bss_seg( ".bss$scri068" )
void        ( *Scr_HasSourceFiles )();
#pragma bss_seg( ".bss$scri069" )
void        ( *Scr_SaveSource )();
#pragma bss_seg( ".bss$scri070" )
void        ( *Scr_LoadSource )();
#pragma bss_seg( ".bss$scri071" )
void        ( *Scr_SkipSource )();
#pragma bss_seg( ".bss$scri072" )
void        ( *Scr_SavePre )();
#pragma bss_seg( ".bss$scri073" )
void        ( *Scr_SavePost )();
#pragma bss_seg( ".bss$scri074" )
void        ( *Scr_SaveShutdown )();
#pragma bss_seg( ".bss$scri075" )
void        ( *Scr_Reserved3 )();
#pragma bss_seg( ".bss$scri076" )
void        ( *Scr_LoadPre )();
#pragma bss_seg( ".bss$scri077" )
void        ( *Scr_LoadShutdown )();
#pragma bss_seg( ".bss$scri078" )
void        ( *Scr_Reserved4 )();
#pragma bss_seg( ".bss$scri079" )
int         ( *Scr_LoadScript )( const char *scriptName );
#pragma bss_seg( ".bss$scri080" )
void        *( *Scr_FindAnimTree )( const char *treeName );
#pragma bss_seg( ".bss$scri081" )
void        ( *Scr_FindAnim )( const char *treeName, const char *animName, scr_anim_t *anim );
#pragma bss_seg( ".bss$scri082" )
int         ( *Scr_GetFunctionHandle )( const char *scriptName, const char *label );
#pragma bss_seg( ".bss$scri083" )
void        ( *Scr_FreeThread )( unsigned short thread );
#pragma bss_seg( ".bss$scri084" )
void        ( *Scr_ConvertThreadToSave )();
#pragma bss_seg( ".bss$scri085" )
void        ( *Scr_ConvertThreadFromLoad )();
#pragma bss_seg( ".bss$scri086" )
void        ( *Scr_SetString )( unsigned short *dest, unsigned short id );
#pragma bss_seg( ".bss$scri087" )
unsigned short ( *Scr_AllocString )( const char *string, unsigned int user );
#pragma bss_seg( ".bss$scri088" )
void        ( *Scr_NotifyNum )( int entnum, int classnum, unsigned short event, unsigned int paramcount );
#pragma bss_seg( ".bss$scri089" )
void        ( *Scr_NotifyId )();
#pragma bss_seg( ".bss$scri090" )
const char  *( *SL_ConvertToStringImport )( unsigned short id );
#pragma bss_seg( ".bss$scri091" )
unsigned short ( *SL_GetString )( const char *string, unsigned int user );
#pragma bss_seg( ".bss$scri092" )
unsigned short ( *SL_GetLowercaseString )( const char *string, unsigned int user );
#pragma bss_seg( ".bss$scri093" )
unsigned short ( *SL_FindLowercaseString )( const char *string );
#pragma bss_seg( ".bss$scri094" )
void        ( *Scr_CreateCanonicalFilename )();
#pragma bss_seg( ".bss$scri095" )
void        ( *Scr_SetTime )( int time );
#pragma bss_seg( ".bss$scri096" )
void        ( *Scr_RunCurrentThreads )( void );
#pragma bss_seg( ".bss$scri097" )
void        ( *Scr_ResetTimeout )( void );
#pragma bss_seg( ".bss$scri098" )
int         ( *Scr_GetAnimsIndex )( XAnim *anims );
#pragma bss_seg( ".bss$scri099" )
void        ( *Scr_GetAnims )();
#pragma bss_seg( ".bss$scri100" )
void        *( *MT_Alloc )( int size, int type );
#pragma bss_seg( ".bss$scri101" )
void        ( *MT_Free )( void *p, int size );
#pragma bss_seg()

scr_const_t scr_const;

scr_data_t g_scr_data;

#define g_scriptedInitFunc      ( g_scr_data.scriptedInitFunc )
#define g_genericHumanAnims     ( g_scr_data.generic_human )
#define g_genericHumanRoot      ( g_scr_data.genericHumanRoot )

// script class names
static const char *scr_classnames[SCR_CLASS_NUM] = { "entity", "hudelem", "pathnode", "vehiclenode" };

/* bulletTrace content masks, with and without characters. */
#define MASK_BULLET_CHARACTERS      0x0280E031
#define MASK_BULLET                 0x00802031

/*
 * Message types, named in the errors of Scr_ConstructMessageString.
 */
typedef enum messageType_e {
	MESSAGE_GAME,
	MESSAGE_OBJECTIVE,
	MESSAGE_CVAR_VALUE,
	MESSAGE_HINT_STRING
} messageType_t;

/* The markers the client splits a message on. */
#define MSG_TOKEN_LOCALIZED         20
#define MSG_TOKEN_RAW               21
#define MSG_TOKEN_RESERVED          22

/* the hint names the "cursorhint" spawn key takes */
extern char *hintStrings[];

/* all the cursor hints, the weapon and ammo hints included */
#define HINT_SEARCH_MAX             139

/* objective configstring "state" values */
typedef enum {
	OBJST_EMPTY,
	OBJST_ACTIVE,
	OBJST_INVISIBLE,
	OBJST_DONE,
	OBJST_CURRENT,
	OBJST_FAILED,
	OBJST_NUMSTATES
} objectiveState_t;

/* cgame reads the far clip distance from this configstring */
#define CS_CULLDIST                 9

/* entityState_t.eFlags: lockLightVis() */
#define EF_LOCK_LIGHT_VIS           0x00010000

/* r.contents a makeFakeAI() script_model gets */
#define CONTENTS_FAKEACTOR          0x00008000

#define level_drawCompassFriendlies ( level.bDrawCompassFriendlies )

/* what Scr_GetAnimTree returns */
typedef struct scr_animtree_s {
	XAnim *anims;
} scr_animtree_t;

/*
=============
SCR_CHECK_TURRET

Raises a script error when a turret method is called on something else.
=============
*/
#define SCR_CHECK_TURRET( ent ) \
	if ( !( ent )->pTurretInfo ) { \
		Scr_Error( va( "entity type '%s' is not a turret", SL_ConvertToString( ( ent )->classname ) ) ); \
	}


/*
=============
GScr_AllocString

Interns a string owned by the game module.
=============
*/
unsigned short GScr_AllocString( const char *string ) {
	return Scr_AllocString( string, 1 );
}

/*
=============
GScr_LoadConsts

Interns every string the game code compares script values against.
=============
*/
void GScr_LoadConsts( void ) {
	scr_const.active = GScr_AllocString( "active" );
	scr_const.angle_deltas = GScr_AllocString( "angle deltas" );
	scr_const.animdone = GScr_AllocString( "animdone" );
	scr_const.bodyque = GScr_AllocString( "bodyque" );
	scr_const.claimed = GScr_AllocString( "claimed" );
	scr_const.combat = GScr_AllocString( "combat" );
	scr_const.count = GScr_AllocString( "count" );
	scr_const.crouch = GScr_AllocString( "crouch" );
	scr_const.crowbar = GScr_AllocString( "crowbar" );
	scr_const.current = GScr_AllocString( "current" );
	scr_const.damage = GScr_AllocString( "damage" );
	scr_const.death = GScr_AllocString( "death" );
	scr_const.deathplant = GScr_AllocString( "deathplant" );
	scr_const.disconnected = GScr_AllocString( "disconnected" );
	scr_const.dlight = GScr_AllocString( "dlight" );
	scr_const.done = GScr_AllocString( "done" );
	scr_const.empty = GScr_AllocString( "empty" );
	scr_const.enemy = GScr_AllocString( "enemy" );
	scr_const.enemyhidden = GScr_AllocString( "enemyhidden" );
	scr_const.enemyvisible = GScr_AllocString( "enemyvisible" );
	scr_const.entity = GScr_AllocString( "entity" );
	scr_const.failed = GScr_AllocString( "failed" );
	scr_const.flamebarrel = GScr_AllocString( "flamebarrel" );
	scr_const.face_angle = GScr_AllocString( "face angle" );
	scr_const.face_current = GScr_AllocString( "face current" );
	scr_const.face_default = GScr_AllocString( "face default" );
	scr_const.face_direction = GScr_AllocString( "face direction" );
	scr_const.face_enemy = GScr_AllocString( "face enemy" );
	scr_const.face_enemy_or_motion = GScr_AllocString( "face enemy or motion" );
	scr_const.face_enemy_with_offset = GScr_AllocString( "face enemy with offset" );
	scr_const.face_goal = GScr_AllocString( "face goal" );
	scr_const.face_motion = GScr_AllocString( "face motion" );
	scr_const.face_point = GScr_AllocString( "face point" );
	scr_const.fraction = GScr_AllocString( "fraction" );
	scr_const.func_door = GScr_AllocString( "func_door" );
	scr_const.func_door_rotating = GScr_AllocString( "func_door_rotating" );
	scr_const.func_rotating = GScr_AllocString( "func_rotating" );
	scr_const.func_tramcar = GScr_AllocString( "func_tramcar" );
	scr_const.goal = GScr_AllocString( "goal" );
	scr_const.gravity = GScr_AllocString( "gravity" );
	scr_const.grenade = GScr_AllocString( "grenade" );
	scr_const.grenade_danger = GScr_AllocString( "grenade danger" );
	scr_const.info_notnull = GScr_AllocString( "info_notnull" );
	scr_const.info_player_deathmatch = GScr_AllocString( "info_player_deathmatch" );
	scr_const.invisible = GScr_AllocString( "invisible" );
	scr_const.key1 = GScr_AllocString( "key1" );
	scr_const.key2 = GScr_AllocString( "key2" );
	scr_const.killanimscript = GScr_AllocString( "killanimscript" );
	scr_const.left = GScr_AllocString( "left" );
	scr_const.max_time = GScr_AllocString( "max time" );
	scr_const.menuresponse = GScr_AllocString( "menuresponse" );
	scr_const.min_energy = GScr_AllocString( "min energy" );
	scr_const.min_time = GScr_AllocString( "min time" );
	scr_const.mortar = GScr_AllocString( "mortar" );
	scr_const.movedone = GScr_AllocString( "movedone" );
	scr_const.movesuppressed = GScr_AllocString( "movesuppressed" );
	scr_const.noclass = GScr_AllocString( "noclass" );
	scr_const.noclip = GScr_AllocString( "noclip" );
	scr_const.noenemy = GScr_AllocString( "noenemy" );
	scr_const.nogravity = GScr_AllocString( "nogravity" );
	scr_const.noncombat = GScr_AllocString( "noncombat" );
	scr_const.normal = GScr_AllocString( "normal" );
	scr_const.occupied = GScr_AllocString( "occupied" );
	scr_const.pain = GScr_AllocString( "pain" );
	scr_const.pickup = GScr_AllocString( "pickup" );
	scr_const.player = GScr_AllocString( "player" );
	scr_const.position = GScr_AllocString( "position" );
	scr_const.prone = GScr_AllocString( "prone" );
	scr_const.reached_end_node = GScr_AllocString( "reached_end_node" );
	scr_const.reached_wait_node = GScr_AllocString( "reached_wait_node" );
	scr_const.reached_wait_speed = GScr_AllocString( "reached_wait_speed" );
	scr_const.right = GScr_AllocString( "right" );
	scr_const.rocket = GScr_AllocString( "rocket" );
	scr_const.rotatedone = GScr_AllocString( "rotatedone" );
	scr_const.sound_blend = GScr_AllocString( "sound_blend" );
	scr_const.script_brushmodel = GScr_AllocString( "script_brushmodel" );
	scr_const.script_model = GScr_AllocString( "script_model" );
	scr_const.script_origin = GScr_AllocString( "script_origin" );
	scr_const.script_vehicle = GScr_AllocString( "script_vehicle" );
	scr_const.script_vehicle_corpse = GScr_AllocString( "script_vehicle_corpse" );
	scr_const.script_vehicle_collmap = GScr_AllocString( "script_vehicle_collmap" );
	scr_const.front_left = GScr_AllocString( "front_left" );
	scr_const.front_right = GScr_AllocString( "front_right" );
	scr_const.back_left = GScr_AllocString( "back_left" );
	scr_const.back_right = GScr_AllocString( "back_right" );
	scr_const.middle_left = GScr_AllocString( "middle_left" );
	scr_const.middle_right = GScr_AllocString( "middle_right" );
	scr_const.scriptcamera = GScr_AllocString( "scriptcamera" );
	scr_const.spawned = GScr_AllocString( "spawned" );
	scr_const.stand = GScr_AllocString( "stand" );
	scr_const.suppressed = GScr_AllocString( "suppressed" );
	scr_const.surfacetype = GScr_AllocString( "surfacetype" );
	scr_const.tag_engine1 = GScr_AllocString( "tag_engine1" );
	scr_const.tag_engine2 = GScr_AllocString( "tag_engine2" );
	scr_const.target_location = GScr_AllocString( "target_location" );
	scr_const.target_script_trigger = GScr_AllocString( "target_script_trigger" );
	scr_const.tempEntity = GScr_AllocString( "tempEntity" );
	scr_const.muzzleEntity = GScr_AllocString( "muzzleEntity" );
	scr_const.touch = GScr_AllocString( "touch" );
	scr_const.trigger = GScr_AllocString( "trigger" );
	scr_const.trigger_use = GScr_AllocString( "trigger_use" );
	scr_const.trigger_damage = GScr_AllocString( "trigger_damage" );
	scr_const.trigger_lookat = GScr_AllocString( "trigger_lookat" );
	scr_const.truck_cam = GScr_AllocString( "truck_cam" );
	scr_const.turret_fire = GScr_AllocString( "turret_fire" );
	scr_const.turret_on_target = GScr_AllocString( "turret_on_target" );
	scr_const.turret_on_vistarget = GScr_AllocString( "turret_on_vistarget" );
	scr_const.xmodel_airborne = GScr_AllocString( "xmodel/airborne" );
	scr_const.xmodel_wehrmacht = GScr_AllocString( "xmodel/wehrmacht" );
	scr_const.worldspawn = GScr_AllocString( "worldspawn" );
	scr_const.auto_ai = GScr_AllocString( "auto_ai" );
	scr_const.auto_nonai = GScr_AllocString( "auto_nonai" );
	scr_const.manual = GScr_AllocString( "manual" );
	scr_const.manual_ai = GScr_AllocString( "manual_ai" );
	scr_const.turretstatechange = GScr_AllocString( "turretstatechange" );
	scr_const.turretownerchange = GScr_AllocString( "turretownerchange" );
	scr_const.nophysics = GScr_AllocString( "nophysics" );
	scr_const.none = GScr_AllocString( "none" );
	scr_const.obstacle = GScr_AllocString( "obstacle" );
	scr_const.world = GScr_AllocString( "world" );
	scr_const.groundEntChanged = GScr_AllocString( "groundEntChanged" );
	scr_const.custom = GScr_AllocString( "<custom>" );
}

/*
=============
Scr_LoadLevel

Runs the level script's main().
=============
*/
void Scr_LoadLevel( void ) {
	if ( g_scr_data.levelscript ) {
		Scr_FreeThread( Scr_ExecThread( g_scr_data.levelscript, 0 ) );
	}
}

/*
=============
GScr_LoadScriptAndLabel

Loads a script and returns the handle of one of its functions.  A missing
script or label is fatal if mandatory is set.
=============
*/
int GScr_LoadScriptAndLabel( const char *scriptName, const char *label, qboolean mandatory ) {
	int handle;

	if ( !Scr_LoadScript( scriptName ) && mandatory ) {
		G_Error( "Could not find script '%s'", scriptName );
	}

	handle = Scr_GetFunctionHandle( scriptName, label );
	if ( !handle && mandatory ) {
		G_Error( "Could not find label '%s' in script '%s'", label, scriptName );
	}

	return handle;
}

/*
=============
GScr_LoadLevelScript

The level script is maps/<mapname>.gsc; a multiplayer map has none.
=============
*/
void GScr_LoadLevelScript( void ) {
	char scriptName[64];
	vmCvar_t mapname;

	trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );

	if ( !Q_stricmpn( mapname.string, "mp/", 3 ) || !Q_stricmpn( mapname.string, "mp\\", 3 ) ) {
		g_scr_data.levelscript = 0;
		return;
	}

	Q_strncpyz( scriptName, "maps/", sizeof( scriptName ) );
	Q_strcat( scriptName, sizeof( scriptName ), mapname.string );

	Scr_LoadScript( scriptName );
	g_scr_data.levelscript = Scr_GetFunctionHandle( scriptName, "main" );
}

/*
=============
GScr_LoadScriptsAndAnimsForEntities

Walks the entity string once before spawning: every AI type gets its script
loaded (main, precache and spawner threads, kept with the file data), every
negotiation node its traversal animscript, and every turret its anim trees.
=============
*/
void GScr_LoadScriptsAndAnimsForEntities( void ) {
	char *classname;
	char *animscript;
	const char *aitype;
	int *aitypeScripts;
	char filename[1024];

	if ( !G_ParseSpawnVars() ) {
		G_Error( "GScr_LoadScriptsAndAnimsForEntities: no entities" );
	}

	while ( G_ParseSpawnVars() ) {
		G_SpawnString( "classname", "", &classname );

		if ( !_strnicmp( classname, "actor_", 6 ) ) {
			aitype = classname + 6;
			if ( trap_GetDataForFile( "aitype", aitype, ".gsc" ) ) {
				continue;
			}

			sprintf( filename, "aitype/%s", aitype );
			aitypeScripts = (int *)trap_Hunk_AllocLowInternal( 3 * sizeof( int ) );
			aitypeScripts[0] = GScr_LoadScriptAndLabel( filename, "main", qtrue );
			aitypeScripts[1] = GScr_LoadScriptAndLabel( filename, "precache", qtrue );
			aitypeScripts[2] = GScr_LoadScriptAndLabel( filename, "spawner", qtrue );
			trap_SetDataForFile( "aitype", aitype, ".gsc", aitypeScripts );
		} else if ( !Q_stricmp( classname, "node_negotiation_begin" ) ) {
			G_SpawnString( "animscript", "", &animscript );
			if ( !*animscript ) {
				continue;
			}

			sprintf( filename, "animscripts/traverse/%s", animscript );
			trap_SetDataForFile( "animscripts/traverse", animscript, ".gsc",
								 (void *)GScr_LoadScriptAndLabel( filename, "main", qtrue ) );
		} else if ( !_stricmp( classname, "misc_mg42" ) || !_stricmp( classname, "misc_turret" ) ) {
			SP_turret_XAnimPrecache( classname );
		}
	}

	trap_ResetEntityParsePoint();
}

XAnim *GScr_FindAnimTree( const char *filename, qboolean bEnforceExists ) {
	XAnim *anims;

	anims = (XAnim *)Scr_FindAnimTree( filename );
	if ( !anims && bEnforceExists ) {
		G_Error( "Could not find animation tree '%s'", filename );
	}

	return anims;
}

void GScr_FindAnims( void ) {
	Scr_FindAnim( "generic_human", "root", &g_genericHumanRoot );
}

void GScr_FindAnimTrees( void ) {
	g_genericHumanAnims = GScr_FindAnimTree( "generic_human", qtrue );
}

/*
=============
GScr_LoadSingleAnimScript

animscripts/<name>.gsc's main thread.
=============
*/
void GScr_LoadSingleAnimScript( scr_animscript_t *pAnimScript, const char *name ) {
	const char *filename;

	filename = va( "animscripts/%s", name );
	pAnimScript->func = GScr_LoadScriptAndLabel( filename, "main", qtrue );
	pAnimScript->name = Scr_AllocString( name, 1 );
}

void GScr_LoadAnimScripts( void ) {
	GScr_LoadSingleAnimScript( &g_scr_data.anim.combat, "combat" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.concealment_crouch, "concealment_crouch" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.concealment_prone, "concealment_prone" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.concealment_stand, "concealment_stand" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.cover_crouch, "cover_crouch" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.cover_left, "cover_left" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.cover_prone, "cover_prone" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.cover_right, "cover_right" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.cover_stand, "cover_stand" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.cover_wide_left, "cover_wide_left" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.cover_wide_right, "cover_wide_right" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.death, "death" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.grenade_return_throw, "grenade_return_throw" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.init, "init" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.pain, "pain" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.reacquire, "reacquire" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.run, "run" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.scripted, "scripted" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.stop, "stop" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.grenade_cower, "grenade_cower" );
	GScr_LoadSingleAnimScript( &g_scr_data.anim.walk, "walk" );

	g_scriptedInitFunc = GScr_LoadScriptAndLabel( "animscripts/scripted", "init", qtrue );
}

void GScr_PostLoadScripts( void ) {
	int classnum;

	for ( classnum = 0 ; classnum < SCR_CLASS_NUM ; classnum++ ) {
		g_scr_data.classMap[classnum].name = scr_classnames[classnum];
	}
	Scr_SetClassMap( g_scr_data.classMap, SCR_CLASS_NUM );

	GScr_AddFieldsForEntity();
	GScr_AddFieldsForHudElems();
	GScr_AddFieldsForPathnode();
	GScr_AddFieldsForVehicleNode();
	GScr_AddFieldsForRadiant();
}

/*
=============
Hunk_AllocXAnimCreate

Allocator for the precached anim trees.
=============
*/
void *Hunk_AllocXAnimCreate( int size ) {
	return trap_Hunk_AllocLowInternal( size );
}

void GScr_LoadScripts( void ) {
	Scr_BeginLoadScripts();

	GScr_LoadAnimScripts();
	GScr_LoadLevelScript();
	GScr_LoadScriptsAndAnimsForEntities();
	GScr_PostLoadScripts();

	Scr_EndLoadScripts();

	GScr_FindAnims();
	Scr_PrecacheAnimTrees( Hunk_AllocXAnimCreate );
	GScr_FindAnimTrees();
	Scr_EndLoadAnimTrees();
}

/*
=============
GScr_FreeScripts

Releases the class map registered when the scripts were loaded.
=============
*/
void GScr_FreeScripts( void ) {
	Scr_RemoveClassMap();
}

/*
=============
GetEntity

Returns the entity a method was called on, or raises a script error if it is
not an entity.
=============
*/
gentity_t *GetEntity( unsigned int entnum ) {
	if ( entnum < MAX_GENTITIES ) {
		return &g_entities[entnum];
	}
	Scr_ObjectError( "not an entity" );
	return NULL;
}

/*
=============
GetPlayerEntity

As GetEntity, but the entity must be a player.
=============
*/
gentity_t *GetPlayerEntity( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *targetname;

	ent = GetEntity( entnum );

	if ( !ent->client ) {
		if ( ent->targetname ) {
			targetname = SL_ConvertToString( ent->targetname );
		} else {
			targetname = "<undefined>";
		}
		Scr_Error( va( "only valid on players; called on entity %i at %.0f %.0f %.0f classname %s targetname %s\n",
					   entnum, ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2],
					   SL_ConvertToString( ent->classname ), targetname ) );
	}

	return ent;
}

/*
=============
print

Prints the parameters to the console.
=============
*/
void print( void ) {
	int i;
	int paramcount;

	if ( g_NoScriptSpam.integer ) {
		return;
	}

	paramcount = Scr_GetNumParam();
	for ( i = 0; i < paramcount; i++ ) {
		Com_Printf( "%s", Scr_GetDebugString( i ) );
	}
}

/*
=============
println

Prints the parameters to the console, followed by a newline.
=============
*/
void println( void ) {
	if ( g_NoScriptSpam.integer ) {
		return;
	}

	print();
	Com_Printf( "\n" );
}

/*
=============
Scr_LocalizationError

Raises a localization error.
=============
*/
void Scr_LocalizationError( const char *error ) {
	Com_Error( ERR_LOCALIZATION, error );
}

/*
=============
Scr_ConstructMessageString

Joins the script parameters from firstParam on into one client message,
prefixing each run with the marker that says whether the client should look it
up in the localization table or print it verbatim.
=============
*/
void Scr_ConstructMessageString( int firstParam, char *string, int maxLen, int msgType ) {
	const char  *typeName;
	const char  *token;
	const char  *msg;
	int paramIndex;
	int paramCount;
	int i;
	int len;
	int total;
	int markerLen;
	int hasLetters;
	int rawPending;

	rawPending = 1;
	switch ( msgType ) {
	case MESSAGE_GAME:
		typeName = "Game Message";
		break;
	case MESSAGE_OBJECTIVE:
		typeName = "Objective String";
		break;
	case MESSAGE_CVAR_VALUE:
		typeName = "Cvar Value";
		break;
	case MESSAGE_HINT_STRING:
		typeName = "Hint String";
		break;
	default:
		typeName = "BAD";
		break;
	}

	total = 0;
	string[0] = 0;

	paramCount = Scr_GetNumParam();
	for ( paramIndex = firstParam; paramIndex < paramCount; paramIndex++ ) {
		markerLen = 0;
		if ( Scr_GetType( paramIndex ) == VAR_LOCALIZED_STRING ) {
			token = Scr_GetIString( paramIndex );
			len = strlen( token );

			if ( len > 1 ) {
				for ( i = 0; i < len; i++ ) {
					if ( !isalnum( token[i] ) && token[i] != '_' ) {
						msg = va( "Illegal localized string reference: %s (must contain only alpha-numeric characters and underscores",
								  token );
						Scr_ParamError( paramIndex, msg );
					}
				}
			}

			if ( total ) {
				markerLen = 1;
			}
			if ( total + markerLen + len >= maxLen ) {
				msg = va( "%s is too long. Max length is %i\n", typeName, maxLen );
				Scr_ParamError( paramIndex, msg );
			}
			if ( markerLen ) {
				string[total] = MSG_TOKEN_LOCALIZED;
				string[total + 1] = 0;
				total += markerLen;
			}
			rawPending = 1;
		} else {
			hasLetters = 0;
			token = Scr_GetString( paramIndex );
			len = strlen( token );

			for ( i = 0; i < len; i++ ) {
				if ( token[i] == MSG_TOKEN_LOCALIZED || token[i] == MSG_TOKEN_RAW
					 || token[i] == MSG_TOKEN_RESERVED ) {
					msg = va( "bad escape character (%i) present in string", token[i] );
					Scr_ParamError( paramIndex, msg );
				}
				if ( isalpha( token[i] ) ) {
					if ( !hasLetters && g_languagewarnings.integer ) {
						if ( g_languagewarningsaserrors.integer ) {
							Scr_LocalizationError( va( "non-localized %s strings are not allowed to have letters in them: \"%s\"",
													   typeName, token ) );
						} else {
							Com_Printf( "^3WARNING: Non-localized %s string is not allowed to have letters in it. Must be changed over to a localized string: \"%s\"\n",
										typeName, token );
						}
					}
					hasLetters = 1;
				}
			}

			if ( hasLetters ) {
				if ( total ) {
					markerLen = 1;
				}
			} else if ( rawPending ) {
				markerLen = 1;
			}

			if ( total + markerLen + len >= maxLen ) {
				msg = va( "%s is too long. Max length is %i\n", typeName, maxLen );
				Scr_ParamError( paramIndex, msg );
			}
			if ( hasLetters ) {
				if ( markerLen ) {
					string[total] = MSG_TOKEN_LOCALIZED;
					string[total + 1] = 0;
					total += markerLen;
				}
			} else if ( markerLen ) {
				string[total] = MSG_TOKEN_RAW;
				string[total + 1] = 0;
				total += markerLen;
			}
			rawPending = 0;
		}

		for ( i = 0; i < len; i++ ) {
			if ( (byte)token[i] >= 0x01 && (byte)token[i] <= 0x1F ) {
				msg = va( "Illegal character '%c'(ascii %i) in %s: %s\n",
						  token[i], (byte)token[i], token, typeName );
				Scr_ParamError( paramIndex, msg );
			}
		}

		strcpy( &string[total], token );
		total += len;
	}

	if ( rawPending ) {
		string[total] = MSG_TOKEN_RAW;
		string[total + 1] = 0;
	}
}

/*
=============
Scr_MakeGameMessage

Builds a message from the script parameters and sends it to every client as
the given server command.
=============
*/
void Scr_MakeGameMessage( const char *cmd ) {
	char string[MAX_STRING_CHARS];

	Scr_ConstructMessageString( 0, string, sizeof( string ), MESSAGE_GAME );
	trap_SendServerCommand( -1, va( "%s \"%s\"", cmd, string ) );
}

/*
=============
iprintln

Prints a message in the game message area.
=============
*/
void iprintln( void ) {
	Scr_MakeGameMessage( "gm" );
}

/*
=============
iprintlnbold

Prints a bold message in the center of the screen.
=============
*/
void iprintlnbold( void ) {
	Scr_MakeGameMessage( "gmb" );
}

/*
=============
GScr_print3d

print3d( origin, text [, rgb [, alpha [, scale]]] )

Draws debug text in the world.
=============
*/
void GScr_print3d( void ) {
	const char  *text;
	vec3_t origin;
	vec4_t color;
	vec3_t rgb;
	float scale;

	scale = 1.0;
	color[0] = 1.0;
	color[1] = 1.0;
	color[2] = 1.0;
	color[3] = 1.0;

	switch ( Scr_GetNumParam() ) {
	default:
		scale = Scr_GetFloat( 4 );
	/* fall through */
	case 4:
		color[3] = Scr_GetFloat( 3 );
	/* fall through */
	case 3:
		Scr_GetVector( 2, rgb );
		VectorCopy( rgb, color );
	/* fall through */
	case 2:
		break;
	}

	text = Scr_GetString( 1 );
	Scr_GetVector( 0, origin );

	trap_AddDebugString( origin, color, scale, text );
}

/*
=============
GScr_line

line( start, end [, rgb [, alpha [, depthTest]]] )

Draws a debug line.
=============
*/
void GScr_line( void ) {
	vec3_t start;
	vec3_t end;
	vec4_t color;
	vec3_t rgb;
	int depthTest;

	depthTest = 0;
	color[0] = 1.0;
	color[1] = 1.0;
	color[2] = 1.0;
	color[3] = 1.0;

	switch ( Scr_GetNumParam() ) {
	default:
		depthTest = Scr_GetInt( 4 );
	/* fall through */
	case 4:
		color[3] = Scr_GetFloat( 3 );
	/* fall through */
	case 3:
		Scr_GetVector( 2, rgb );
		VectorCopy( rgb, color );
	/* fall through */
	case 2:
		break;
	}

	Scr_GetVector( 1, end );
	Scr_GetVector( 0, start );

	trap_AddDebugLine( start, end, color, depthTest, 0 );
}

/*
=============
GScr_Assert

Script asserts are disabled.
=============
*/
void GScr_Assert( void ) {
}

/*
=============
GScr_IsDefined

Returns true if the parameter is defined.
=============
*/
void GScr_IsDefined( void ) {
	int type;

	type = Scr_GetType( 0 );
	if ( type == VAR_OBJECT ) {
		/* a dead thread / entity / object reads as undefined */
		Scr_AddInt( Scr_GetPointerType( 0 ) < VAR_DEAD_THREAD );
	} else {
		Scr_AddInt( type != VAR_UNDEFINED );
	}
}

void GScr_IsAlive( void ) {
	gentity_t *ent;

	if ( Scr_GetType( 0 ) == VAR_OBJECT && Scr_GetPointerType( 0 ) == VAR_ENTITY ) {
		ent = Scr_GetEntity( 0 );
		if ( ent->actor ) {
			if ( ent->actor->Physics.bIsAlive ) {
				Scr_AddInt( 1 );
				return;
			}
		} else if ( ent->health > 0 ) {
			Scr_AddInt( 1 );
			return;
		}
	}

	Scr_AddInt( 0 );
}

/*
=============
GScr_IsPlayer

Returns true if the parameter is a player entity.
=============
*/
void GScr_IsPlayer( void ) {
	if ( Scr_GetType( 0 ) == VAR_OBJECT && Scr_GetPointerType( 0 ) == VAR_ENTITY
		 && Scr_GetEntity( 0 )->client ) {
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}

void GScr_IsAI( void ) {
	if ( Scr_GetType( 0 ) == VAR_OBJECT && Scr_GetPointerType( 0 ) == VAR_ENTITY && Scr_GetEntity( 0 )->actor ) {
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}

void GScr_IsSentient( void ) {
	if ( Scr_GetType( 0 ) == VAR_OBJECT && Scr_GetPointerType( 0 ) == VAR_ENTITY && Scr_GetEntity( 0 )->sentient ) {
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}

/*
=============
GScr_GetCvar

Returns a cvar's value as a string.
=============
*/
void GScr_GetCvar( void ) {
	char value[MAX_STRING_CHARS];

	trap_Cvar_VariableStringBuffer( Scr_GetString( 0 ), value, sizeof( value ) );
	Scr_AddString( value );
}

/*
=============
GScr_GetCvarInt

Returns a cvar's value as an integer.
=============
*/
void GScr_GetCvarInt( void ) {
	Scr_AddInt( trap_Cvar_VariableIntegerValue( Scr_GetString( 0 ) ) );
}

/*
=============
GScr_GetCvarFloat

Returns a cvar's value as a float.
=============
*/
void GScr_GetCvarFloat( void ) {
	Scr_AddFloat( trap_Cvar_VariableValue( Scr_GetString( 0 ) ) );
}

/*
=============
GScr_SetCvar

Sets a cvar, creating it if needed.  A localized string value is expanded
first.
=============
*/
void GScr_SetCvar( void ) {
	const char  *name;
	const char  *value;
	char message[MAX_STRING_CHARS];
	char cleaned[MAX_STRING_CHARS];
	int i;
	char c;

	name = Scr_GetString( 0 );

	if ( Scr_GetType( 1 ) == VAR_LOCALIZED_STRING ) {
		Scr_ConstructMessageString( 1, message, sizeof( message ), MESSAGE_CVAR_VALUE );
		value = message;
	} else {
		value = Scr_GetString( 1 );
	}

	for ( i = 0; i < 0x2000; i++ ) {
		if ( !value[i] ) {
			break;
		}
		c = Q_CleanCharacter( value[i] );
		cleaned[i] = c;
		if ( c == '"' ) {
			cleaned[i] = '\'';
		}
	}

	trap_Cvar_Register( NULL, name, value, CVAR_UNSAFE );
	trap_Cvar_Set( name, value );
}

/*
=============
GScr_GetTime

Returns level.time in milliseconds.
=============
*/
void GScr_GetTime( void ) {
	Scr_AddInt( level.time );
}

static const char *difficultyNames[] = { "easy", "medium", "hard", "fu" };

void GScr_GetDifficulty( void ) {
	Scr_AddString( difficultyNames[g_gameskill.integer] );
}

/*
=============
Scr_GetEntByNum

Returns the entity with the given number, or nothing if that slot is free.
=============
*/
void Scr_GetEntByNum( void ) {
	unsigned int entnum;
	gentity_t   *ent;

	entnum = Scr_GetInt( 0 );
	if ( entnum >= MAX_GENTITIES ) {
		return;
	}

	ent = GetEntity( entnum );
	if ( ent->inuse ) {
		Scr_AddEntity( ent );
	}
}

/*
=============
Scr_GetTeamFlags

The team names from parameter i on, as a mask of 1 << team.
=============
*/
static int Scr_GetTeamFlags( unsigned int i, const char *func ) {
	int teamflags;
	const char *team;

	teamflags = 0;

	for ( ; i < Scr_GetNumParam() ; i++ ) {
		team = Scr_GetString( i );
		if ( !_stricmp( team, "axis" ) ) {
			teamflags |= 1 << TEAM_AXIS;
		} else if ( !_stricmp( team, "allies" ) ) {
			teamflags |= 1 << TEAM_ALLIES;
		} else if ( !_stricmp( team, "neutral" ) ) {
			teamflags |= 1 << TEAM_NEUTRAL;
		} else {
			Scr_Error( va( "unknown team '%s' in %s (should be axis, allies, or neutral)", team, func ) );
		}
	}

	return teamflags;
}

void Scr_GetAIArray( void ) {
	int teamflags;
	actor_t *actor;

	teamflags = Scr_GetTeamFlags( 0, "getai" );
	if ( !teamflags ) {
		teamflags = ( 1 << TEAM_AXIS ) | ( 1 << TEAM_ALLIES ) | ( 1 << TEAM_NEUTRAL );
	}

	Scr_MakeArray();

	actor = Actor_FirstActor( teamflags );
	if ( actor ) {
		Scr_AddEntity( actor->ent );
		Scr_AddArray();
		for ( actor = Actor_NextActor( actor, teamflags ) ; actor ; actor = Actor_NextActor( actor, teamflags ) ) {
			Scr_AddEntity( actor->ent );
			Scr_AddArray();
		}
	}
}

void Scr_GetSpawnerArray( void ) {
	int i;

	if ( Scr_GetNumParam() ) {
		Scr_Error( "cannot call getspawnerarray with parameters" );
	}

	Scr_MakeArray();

	for ( i = 0 ; i < level.num_entities ; i++ ) {
		if ( level.gentities[i].inuse && level.gentities[i].s.eType == ET_ACTOR_SPAWNER ) {
			Scr_AddEntity( &level.gentities[i] );
			Scr_AddArray();
		}
	}
}

void Scr_GetSpawnerTeamArray( void ) {
	int teamflags;
	int i;

	teamflags = Scr_GetTeamFlags( 0, "getspawnerteamarray" );
	if ( !teamflags ) {
		Scr_Error( "no team was specified - use getspawnerarray instead" );
	}

	Scr_MakeArray();

	for ( i = 0 ; i < level.num_entities ; i++ ) {
		if ( level.gentities[i].inuse && level.gentities[i].s.eType == ET_ACTOR_SPAWNER
			 && ( teamflags & ( 1 << level.gentities[i].key ) ) ) {
			Scr_AddEntity( &level.gentities[i] );
			Scr_AddArray();
		}
	}
}

/*
=============
Scr_GetWeaponModel

Returns a weapon's world model name.
=============
*/
void Scr_GetWeaponModel( void ) {
	const char  *name;
	int weapon;

	name = Scr_GetString( 0 );
	weapon = BG_GetWeaponIndexForName( name );
	if ( !weapon ) {
		if ( name[0] && Q_stricmp( name, "none" ) ) {
			Com_Printf( va( "unknown weapon '%s' in getWeaponModel\n", name ) );
		}
		Scr_AddString( "" );
		return;
	}

	Scr_AddString( BG_GetInfoForWeapon( weapon )->worldModel );
}

/*
=============
Scr_GetWeaponClassname

Returns a weapon's Radiant classname, checking its alternate modes too.
=============
*/
void Scr_GetWeaponClassname( void ) {
	const char  *name;
	int weapon;
	int i;

	name = Scr_GetString( 0 );
	weapon = BG_GetWeaponIndexForName( name );

	if ( !weapon ) {
		if ( name[0] && Q_stricmp( name, "none" ) ) {
			Com_Printf( va( "unknown weapon '%s' in getWeaponClassname\n", name ) );
		}
		Scr_AddUndefined();
		return;
	}

	/* walk the alt-weapon ring until one of them carries a Radiant name */
	i = weapon;
	do {
		if ( BG_GetInfoForWeapon( i )->radiantName[0] ) {
			Scr_AddString( BG_GetInfoForWeapon( i )->radiantName );
			return;
		}
		i = BG_GetInfoForWeapon( i )->altWeaponIndex;
	} while ( i && i != weapon );

	Com_Printf( va( "^3WARNING^7: no Radiant name found for weapon '%s' in getWeaponClassname\n", name ) );
	Scr_AddUndefined();
}

/*
=============
GScr_GetAnimLength

Returns a primitive animation's length in seconds.
=============
*/
void GScr_GetAnimLength( void ) {
	scr_anim_t anim;

	anim = Scr_GetAnim( 0, NULL );
	if ( !trap_XAnimIsPrimitive( anim ) ) {
		Scr_ParamError( 0, "non-primitive animation has no concept of length" );
	}
	Scr_AddFloat( trap_XAnimGetLengthSeconds( anim ) );
}

/*
=============
GScr_AnimHasNotetrack

Returns true if the animation has the named notetrack.
=============
*/
void GScr_AnimHasNotetrack( void ) {
	scr_anim_t anim;
	unsigned short notetrack;

	anim = Scr_GetAnim( 0, NULL );
	notetrack = Scr_GetConstString( 1 );
	Scr_AddBool( trap_XAnimNotetrackExists( anim, notetrack ) );
}

void GScr_GetBrushModelCenter( void ) {
	Scr_Error( "Depricated - use GetOrigin.\n" );
}

void GScr_GetKeyBinding( void ) {
	const char *command;
	const char *key1;
	const char *key2;
	int count;

	command = Scr_GetString( 0 );
	count = trap_GetKeyBinding( command, &key1, &key2 );

	Scr_MakeArray();
	Scr_AddIString( key1 );
	Scr_AddArrayStringIndexed( scr_const.key1 );
	Scr_AddIString( key2 );
	Scr_AddArrayStringIndexed( scr_const.key2 );
	Scr_AddInt( count );
	Scr_AddArrayStringIndexed( scr_const.count );
}

/*
=============
GScr_Spawn

spawn( classname, origin [, spawnflags] )

Spawns an entity and returns it.
=============
*/
void GScr_Spawn( void ) {
	unsigned short classname;
	vec3_t origin;
	int spawnflags;
	gentity_t   *ent;

	classname = Scr_GetConstString( 0 );
	Scr_GetVector( 1, origin );

	if ( Scr_GetNumParam() > 2 ) {
		spawnflags = Scr_GetInt( 2 );
	} else {
		spawnflags = 0;
	}

	ent = G_Spawn();
	Scr_SetString( &ent->classname, classname );
	VectorCopy( origin, ent->r.currentOrigin );
	ent->spawnflags = spawnflags;

	if ( G_CallSpawnEntity( ent ) ) {
		Scr_AddEntity( ent );
	} else {
		Scr_Error( va( "unable to spawn \"%s\" entity", SL_ConvertToString( classname ) ) );
	}
}

/*
=============
GScr_SpawnVehicle

spawnVehicle( model, targetname, vehicletype, origin, angles )
=============
*/
void GScr_SpawnVehicle( void ) {
	const char      *modelName;
	unsigned short targetname;
	unsigned short vehicleType;
	vec3_t origin;
	vec3_t angles;
	gentity_t       *ent;

	modelName = Scr_GetString( 0 );
	targetname = Scr_GetConstString( 1 );
	vehicleType = Scr_GetConstString( 2 );
	Scr_GetVector( 3, origin );
	Scr_GetVector( 4, angles );

	ent = G_Spawn();
	Scr_SetString( &ent->classname, scr_const.script_vehicle );
	G_SetModel( ent, modelName );
	Scr_SetString( &ent->targetname, targetname );
	VectorCopy( origin, ent->r.currentOrigin );
	VectorCopy( angles, ent->r.currentAngles );

	G_SpawnVehicle( ent, SL_ConvertToString( vehicleType ), qfalse );
	Scr_AddEntity( ent );
}

/*
=============
GScr_SpawnTurret

spawnTurret( classname, origin, weaponinfo )
=============
*/
void GScr_SpawnTurret( void ) {
	unsigned short classname;
	vec3_t origin;
	const char      *weaponName;
	gentity_t       *ent;

	classname = Scr_GetConstString( 0 );
	Scr_GetVector( 1, origin );
	weaponName = Scr_GetString( 2 );

	ent = G_Spawn();
	Scr_SetString( &ent->classname, classname );
	VectorCopy( origin, ent->r.currentOrigin );

	G_SpawnTurret( ent, weaponName );
	Scr_AddEntity( ent );
}

void GScr_PrecacheTurret( void ) {
	const char  *weaponName;
	int weapon;

	weaponName = Scr_GetString( 0 );

	if ( !level.initializing ) {
		Scr_Error( "precacheTurret must be called before any wait statements in the level script\n" );
	}

	weapon = BG_GetWeaponIndexForName( weaponName );
	if ( weapon ) {
		RegisterItem( weapon, qtrue );
	}
}

/*
=============
ScrCmd_attach

Attaches a model to the entity, optionally at a tag.
=============
*/
void ScrCmd_attach( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *modelName;
	const char  *tagName;

	ent = GetEntity( entnum );

	modelName = Scr_GetString( 0 );
	if ( Scr_GetNumParam() >= 2 ) {
		tagName = Scr_GetString( 1 );
	} else {
		tagName = "";
	}

	if ( G_EntDetach( ent, modelName, tagName ) ) {
		Scr_Error( va( "model '%s' already attached to tag '%s'", modelName, tagName ) );
	}

	if ( !G_EntAttach( ent, modelName, tagName ) ) {
		Scr_Error( "maximum attached models exceeded" );
	}
}

/*
=============
ScrCmd_detach

Removes an attached model.  If it is not attached, the current attachments are
listed before the error.
=============
*/
void ScrCmd_detach( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *modelName;
	const char  *tagName;
	unsigned short tag;
	int i;

	ent = GetEntity( entnum );

	modelName = Scr_GetString( 0 );
	if ( Scr_GetNumParam() >= 2 ) {
		tagName = Scr_GetString( 1 );
	} else {
		tagName = "";
	}

	if ( G_EntDetach( ent, modelName, tagName ) ) {
		return;
	}

	Com_Printf( "Current attachments:\n" );
	for ( i = 0; i < MAX_ENT_ATTACHED_MODELS; i++ ) {
		if ( !ent->attachModelIndex[i] ) {
			continue;
		}
		tag = ent->attachTagNames[i];
		if ( !tag ) {
			continue;
		}
		Com_Printf( "model: '%s', tag: '%s'\n",
					G_ModelName( ent->attachModelIndex[i] ),
					SL_ConvertToString( tag ) );
	}

	Scr_Error( va( "failed to detach model '%s' from tag '%s'", modelName, tagName ) );
}

/*
=============
ScrCmd_detachAll

Removes every attached model.
=============
*/
void ScrCmd_detachAll( unsigned int entnum ) {
	G_EntDetachAll( GetEntity( entnum ) );
}

/*
=============
ScrCmd_GetAttachSize

Returns the number of attached models.
=============
*/
void ScrCmd_GetAttachSize( unsigned int entnum ) {
	gentity_t   *ent;
	int i;

	ent = GetEntity( entnum );

	for ( i = 0; i < MAX_ENT_ATTACHED_MODELS; i++ ) {
		if ( !ent->attachModelIndex[i] ) {
			break;
		}
	}

	Scr_AddInt( i );
}

/*
=============
ScrCmd_GetAttachModelName

Returns the model name of an attachment.
=============
*/
void ScrCmd_GetAttachModelName( unsigned int entnum ) {
	gentity_t   *ent;
	unsigned int index;

	ent = GetEntity( entnum );

	index = Scr_GetInt( 0 );
	if ( index >= MAX_ENT_ATTACHED_MODELS || !ent->attachModelIndex[index] ) {
		Scr_ParamError( 0, "bad index" );
	}

	Scr_AddString( G_ModelName( ent->attachModelIndex[index] ) );
}

/*
=============
ScrCmd_GetAttachTagName

Returns the tag name of an attachment.
=============
*/
void ScrCmd_GetAttachTagName( unsigned int entnum ) {
	gentity_t   *ent;
	unsigned int index;

	ent = GetEntity( entnum );

	index = Scr_GetInt( 0 );
	if ( index >= MAX_ENT_ATTACHED_MODELS || !ent->attachModelIndex[index] ) {
		Scr_ParamError( 0, "bad index" );
	}

	Scr_AddConstString( ent->attachTagNames[index] );
}

/*
=============
ScrCmd_LinkTo

Links the entity to a parent entity, optionally at a tag with an origin and
angles offset.
=============
*/
void ScrCmd_LinkTo( unsigned int entnum ) {
	gentity_t   *ent;
	gentity_t   *parent;
	const char  *tagName;
	int numParam;
	vec3_t originOffset;
	vec3_t anglesOffset;
	const char  *msg;

	ent = GetEntity( entnum );

	if ( Scr_GetType( 0 ) != VAR_OBJECT || Scr_GetPointerType( 0 ) != VAR_ENTITY ) {
		Scr_ParamError( 0, "not an entity" );
	}

	if ( !( ent->flags & FL_SUPPORTS_LINKTO ) ) {
		msg = va( "entity (classname: '%s', type: '%s') does not currently support linkTo",
				  SL_ConvertToString( ent->classname ), G_GetEntityTypeName( ent ) );
		Scr_ObjectError( msg );
	}

	parent = Scr_GetEntity( 0 );

	numParam = Scr_GetNumParam();
	if ( numParam >= 2 ) {
		tagName = Scr_GetString( 1 );
	} else {
		tagName = "";
	}

	if ( numParam <= 2 ) {
		if ( G_EntLinkTo( ent, parent, tagName ) ) {
			return;
		}
	} else {
		Scr_GetVector( 2, originOffset );
		Scr_GetVector( 3, anglesOffset );
		if ( G_EntLinkToWithOffset( ent, parent, tagName, originOffset, anglesOffset ) ) {
			return;
		}
	}

	/* the link failed -- work out which of the three reasons it was */
	if ( !trap_DObjExists( parent ) ) {
		if ( !parent->model ) {
			Scr_Error( "failed to link entity since parent has no model" );
		}
		Scr_Error( va( "failed to link entity since parent model '%s' is invalid",
					   G_ModelName( parent->model ) ) );
	}

	if ( tagName[0] ) {
		if ( trap_DObjGetBoneIndex( parent, tagName ) < 0 ) {
			trap_DObjDumpInfo( parent );
			Scr_Error( va( "failed to link entity since tag '%s' does not exist in parent model '%s'",
						   tagName, G_ModelName( parent->model ) ) );
		}
	}

	Scr_Error( "failed to link entity due to link cycle" );
}

/*
=============
ScrCmd_PlayerLinkTo

player playerLinkTo( parent [, tag [, viewFraction]] )
=============
*/
void ScrCmd_PlayerLinkTo( unsigned int entnum ) {
	gentity_t   *ent;
	gentity_t   *parent;
	const char  *tagName;
	int numParam;
	vec3_t viewFrac;

	ent = GetEntity( entnum );

	if ( Scr_GetType( 0 ) != VAR_OBJECT || Scr_GetPointerType( 0 ) != VAR_ENTITY ) {
		Scr_ParamError( 0, "not an entity" );
	}

	if ( !ent->client ) {
		Scr_ObjectError( "not a player entity" );
	}

	parent = Scr_GetEntity( 0 );

	numParam = Scr_GetNumParam();
	if ( numParam >= 2 ) {
		tagName = Scr_GetString( 1 );
	} else {
		tagName = "";
	}

	if ( numParam >= 3 ) {
		Scr_GetVector( 2, viewFrac );
		VectorCopy( viewFrac, ent->client->linkAnglesFrac );
	} else {
		VectorClear( ent->client->linkAnglesFrac );
	}

	if ( !G_EntLinkTo( ent, parent, tagName ) ) {
		Scr_Error( "failed to link entity due to link cycle" );
	}
}

/*
=============
ScrCmd_Unlink

Breaks the entity's link to its parent.
=============
*/
void ScrCmd_Unlink( unsigned int entnum ) {
	G_EntUnlink( GetEntity( entnum ) );
}

/*
=============
ScrCmd_EnableLinkTo

Allows linkTo on a general entity that does not support it by default.
=============
*/
void ScrCmd_EnableLinkTo( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );

	if ( ent->flags & FL_SUPPORTS_LINKTO ) {
		Scr_ObjectError( "entity already has linkTo enabled" );
	}

	if ( ent->s.eType != ET_GENERAL || ent->physicsObject
		 || ( ( ent->nextthink || ent->think )
			  && _stricmp( SL_ConvertToString( ent->classname ), "trigger_multiple" ) ) ) {
		Scr_ObjectError( va( "entity (classname: '%s', type: '%s') does not currently support enableLinkTo",
							 SL_ConvertToString( ent->classname ), G_GetEntityTypeName( ent ) ) );
	}

	ent->nextthink = level.time;
	ent->think = THINK_GENERALLINK;
	ent->flags |= FL_SUPPORTS_LINKTO;
}

/*
=============
ScrCmd_dospawn

spawner dospawn( [targetname] )
=============
*/
void ScrCmd_dospawn( unsigned int entnum ) {
	gentity_t       *ent;
	gentity_t       *spawned;
	unsigned short targetname;
	const char      *name;

	ent = GetEntity( entnum );

	if ( ent->s.eType != ET_ACTOR_SPAWNER ) {
		if ( ent->targetname ) {
			name = SL_ConvertToString( ent->targetname );
		} else {
			name = "<unnamed>";
		}
		Scr_Error( va( "dospawn can only be called on actor spawners\nattempted to call dospawn on entity with name '%s' of type '%s' at (%.0f %.0f %.0f)\n",
					   name, SL_ConvertToString( ent->classname ),
					   ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2] ) );
	}

	if ( ent->timestamp >= level.time ) {
		return;
	}

	targetname = 0;
	if ( Scr_GetNumParam() == 1 ) {
		targetname = Scr_GetConstString( 0 );
	}

	spawned = SpawnActor( ent, targetname, qfalse );
	if ( spawned ) {
		ent->timestamp = level.time;
		Scr_AddEntity( spawned );
	}
}

/*
=============
ScrCmd_StalingradSpawn

As dospawn, but the actor is spawned even where the player can see it.
=============
*/
void ScrCmd_StalingradSpawn( unsigned int entnum ) {
	gentity_t       *ent;
	gentity_t       *spawned;
	unsigned short targetname;
	const char      *name;

	ent = GetEntity( entnum );

	if ( ent->s.eType != ET_ACTOR_SPAWNER ) {
		if ( ent->targetname ) {
			name = SL_ConvertToString( ent->targetname );
		} else {
			name = "<unnamed>";
		}
		Scr_Error( va( "dospawn can only be called on actor spawners\nattempted to call dospawn on entity with name '%s' of type '%s' at (%.0f %.0f %.0f)\n",
					   name, SL_ConvertToString( ent->classname ),
					   ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2] ) );
	}

	if ( ent->timestamp >= level.time ) {
		return;
	}

	targetname = 0;
	if ( Scr_GetNumParam() == 1 ) {
		targetname = Scr_GetConstString( 0 );
	}

	spawned = SpawnActor( ent, targetname, qtrue );
	if ( spawned ) {
		ent->timestamp = level.time;
		Scr_AddEntity( spawned );
	}
}

void ScrCmd_GetOrigin( unsigned int entnum ) {
	gentity_t   *ent;
	vec3_t origin;

	ent = GetEntity( entnum );

	if ( ent->r.bmodel ) {
		VectorAdd( ent->r.absmin, ent->r.absmax, origin );
		VectorScale( origin, 0.5f, origin );
	} else {
		VectorCopy( ent->r.currentOrigin, origin );
	}

	Scr_AddVector( origin );
}

void ScrCmd_GetStance( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );

	if ( ent->client ) {
		if ( ent->client->ps.pm_flags & PMF_PRONE ) {
			Scr_AddConstString( scr_const.prone );
		} else if ( ent->client->ps.pm_flags & PMF_DUCKED ) {
			Scr_AddConstString( scr_const.crouch );
		} else {
			Scr_AddConstString( scr_const.stand );
		}
	} else {
		Scr_Error( "GetStance is only defined for players." );
	}
}

/*
=============
ScrCmd_MagicGrenade

actor MagicGrenade( origin, targetPos [, fuseSeconds] )

Throws a grenade from origin at targetPos without the actor animating, using
the first toss that gets there.
=============
*/
void ScrCmd_MagicGrenade( unsigned int entnum ) {
	gentity_t   *ent;
	actor_t     *actor;
	vec3_t vec;
	vec3_t vOrigin;
	vec3_t vTargetPos;
	vec3_t vTarget;
	vec3_t vOffset;
	vec3_t vVelocity;
	int fuseTime;

	ent = GetEntity( entnum );
	actor = ent->actor;

	if ( actor ) {
		VectorClear( vOffset );

		if ( Scr_GetNumParam() != 2 && Scr_GetNumParam() != 3 ) {
			Scr_Error( "<actor> MagicGrenade <origin> <target position> [time to blow (seconds)].\n" );
		}

		Scr_GetVector( 0, vec );
		VectorCopy( vec, vOrigin );
		Scr_GetVector( 1, vec );
		VectorCopy( vec, vTargetPos );

		Actor_Grenade_GetTossPositions( vOrigin, vOffset, vTargetPos, vOrigin, vTarget );

		if ( !Actor_Grenade_CheckMinimumEnergyToss( actor, vOrigin, vTarget, vVelocity )
			 && !Actor_Grenade_CheckMaximumEnergyToss( actor, vOrigin, vTarget, qfalse, vVelocity )
			 && !Actor_Grenade_CheckMaximumEnergyToss( actor, vOrigin, vTarget, qtrue, vVelocity )
			 && !Actor_Grenade_CheckGrenadeHintToss( actor, vOrigin, vTarget, vVelocity ) ) {
			Com_DPrintf( "MagicGrenade: None of the methods worked (probably distance or blocked)...need a good failsafe or remove this print?\n" );
			return;
		}

		if ( Scr_GetNumParam() == 3 ) {
			fuseTime = (int)( Scr_GetFloat( 2 ) * 1000 );
		} else {
			fuseTime = 5000;
		}

		fire_grenade( ent, vOrigin, vVelocity, actor->iGrenadeWeaponIndex, fuseTime );
	} else {
		Scr_Error( "MagicGrenade only supports actors.\n" );
	}
}

/*
=============
ScrCmd_MagicGrenadeManual

actor MagicGrenadeManual( origin, velocity [, fuseSeconds] )
=============
*/
void ScrCmd_MagicGrenadeManual( unsigned int entnum ) {
	gentity_t   *ent;
	actor_t     *actor;
	vec3_t vec;
	vec3_t vOrigin;
	vec3_t vVelocity;
	int fuseTime;

	ent = GetEntity( entnum );
	actor = ent->actor;

	if ( actor ) {
		if ( Scr_GetNumParam() != 2 && Scr_GetNumParam() != 3 ) {
			Scr_Error( "<actor> MagicGrenadeManual <origin> <velocity> [time To Blow (seconds)].\n" );
		}

		Scr_GetVector( 0, vec );
		VectorCopy( vec, vOrigin );
		Scr_GetVector( 1, vec );
		VectorCopy( vec, vVelocity );

		if ( Scr_GetNumParam() == 3 ) {
			fuseTime = (int)( Scr_GetFloat( 2 ) * 1000 );
		} else {
			fuseTime = 5000;
		}

		fire_grenade( ent, vOrigin, vVelocity, actor->iGrenadeWeaponIndex, fuseTime );
	} else {
		Scr_Error( "MagicGrenadeManual only supports actors.\n" );
	}
}

void Scr_BulletTracer( void ) {
	vec3_t start;
	vec3_t end;
	gentity_t *tent;

	Scr_GetVector( 0, start );
	Scr_GetVector( 1, end );

	tent = G_TempEntity( start, EV_BULLET_TRACER );
	VectorCopy( end, tent->s.origin2 );
}

/*
=============
Scr_MagicBullet

magicBullet( weaponName, sourceLoc, destLoc )
=============
*/
void Scr_MagicBullet( void ) {
	const char  *weaponName;
	int weapon;
	vec3_t vec;
	vec3_t start;
	vec3_t dir;
	weaponParms wp;
	const weaponFileInfo_t *weapInfo;
	gentity_t   *tent;

	if ( Scr_GetNumParam() != 3 ) {
		Scr_Error( "MagicBullet weaponName sourceLoc destLoc.\n" );
	}

	weaponName = Scr_GetString( 0 );
	weapon = BG_GetWeaponIndexForName( weaponName );
	if ( !weapon ) {
		Scr_Error( va( "MagicBullet called with unknown weapon name %s\n", weaponName ) );
	}

	Scr_GetVector( 1, vec );
	VectorCopy( vec, start );
	Scr_GetVector( 2, vec );

	weapInfo = bg_weaponInfo[weapon];
	wp.weapInfo = weapInfo;
	VectorSubtract( vec, start, dir );
	VectorCopy( start, wp.muzzleTrace );
	VectorNormalize( dir );
	VectorCopy( dir, wp.forward );

	if ( weapInfo->weaponType == WEAPTYPE_BULLET ) {
		Bullet_Fire( &wp, NULL, &g_entities[ENTITYNUM_WORLD], 0, weapInfo->damage );

		tent = G_TempEntity( start, EV_FIRE_WEAPON );
		tent->s.weapon = weapon;
	} else if ( weapInfo->weaponType == WEAPTYPE_GRENADE ) {
		Scr_Error( "MagicBullet only handle weapons of type bullet currently.\n" );
	}
}

void GScr_IsFiringTurret( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	Scr_AddBool( ent->pTurretInfo->state != 0 );
}

/*
=============
GScr_SetFriendlyChain

sentient SetFriendlyChain( node )
=============
*/
void GScr_SetFriendlyChain( unsigned int entnum ) {
	gentity_t   *ent;
	pathnode_t  *node;

	ent = GetEntity( entnum );

	if ( !ent->sentient ) {
		Scr_Error( "Entity must be sentient.\n" );
	}

	if ( Scr_GetNumParam() != 1 ) {
		Scr_Error( "sentient SetFriendlyChain <node>, where <none> is on a friendly chain.\n" );
	}

	node = Scr_GetPathnode( 0 );
	if ( node->wChainId < 1 ) {
		Scr_Error( "Node is not a friendly chain node.\n" );
	}

	ent->sentient->pActualChainPos = node;

	if ( !ent->client ) {
		Sentient_SetDesiredChainNode( ent->sentient, node );
	}
}

/*
=============
GScr_GetTagInternal

The world matrix of the tag named by parameter 0.  The last lookup is cached
for the rest of the frame, since scripts usually ask for the origin and the
angles of the same tag back to back.
=============
*/
static float *GScr_GetTagInternal( unsigned int entnum ) {
	gentity_t   *ent;

	if ( entnum == level.cachedTagMat.entnum && level.time == level.cachedTagMat.time
		 && Scr_GetConstString( 0 ) == level.cachedTagMat.name ) {
		return &level.cachedTagMat.tagMat[0][0];
	}

	ent = GetEntity( entnum );

	if ( !trap_DObjExists( ent ) ) {
		Scr_ObjectError( va( "entity has no model defined (classname '%s')", SL_ConvertToString( ent->classname ) ) );
	}

	if ( !G_DObjGetWorldTagMatrix( ent, Scr_GetString( 0 ), &level.cachedTagMat.tagMat[0][0] ) ) {
		int model;
		const char *tagName;

		trap_DObjDumpInfo( ent );
		model = ent->model;
		tagName = Scr_GetString( 0 );
		Scr_ParamError( 0, va( "tag '%s' does not exist in model '%s' (or any attached submodels)",
							   tagName, G_ModelName( model ) ) );
	}

	level.cachedTagMat.entnum = entnum;
	level.cachedTagMat.time = level.time;
	Scr_SetString( &level.cachedTagMat.name, Scr_GetConstString( 0 ) );

	return &level.cachedTagMat.tagMat[0][0];
}

void GScr_GetTagOrigin( unsigned int entnum ) {
	Scr_AddVector( GScr_GetTagInternal( entnum ) + 12 );
}

void GScr_GetTagAngles( unsigned int entnum ) {
	vec3_t angles;

	float *tagMat;

	tagMat = GScr_GetTagInternal( entnum );
	Axis4ToAngles( (const float ( * )[4])tagMat, angles );
	Scr_AddVector( angles );
}

void ScrCmd_GetEye( unsigned int entnum ) {
	gentity_t   *ent;
	vec3_t eye;
	const char  *msg;

	ent = GetEntity( entnum );

	if ( !ent->sentient ) {
		msg = va( "getEye must be called on an AI or player, not on a '%s'", SL_ConvertToString( ent->classname ) );
		Scr_Error( msg );
	}

	Sentient_GetEyePosition( ent->sentient, eye );
	Scr_AddVector( eye );
}

/*
=============
ScrCmd_UseBy

Notifies "trigger" and fires the entity's use function as if the given entity
had activated it.
=============
*/
void ScrCmd_UseBy( unsigned int entnum ) {
	gentity_t   *ent;
	gentity_t   *other;

	ent = GetEntity( entnum );

	other = Scr_GetEntity( 0 );

	Scr_AddEntity( other );
	Scr_Notify( ent, scr_const.trigger, 1 );

	if ( ent->use ) {
		g_useFuncs[ent->use]( ent, other, other );
	}
}

/*
=============
ScrCmd_IsTouching

Returns true if the entity's bounds touch the other entity.
=============
*/
void ScrCmd_IsTouching( unsigned int entnum ) {
	gentity_t   *self;
	gentity_t   *other;
	vec3_t mins;
	vec3_t maxs;
	vec3_t otherMins;
	vec3_t otherMaxs;

	self = GetEntity( entnum );

	/*
	 * The entity the contact trap tests has to be the brush model, so when the
	 * object is one the two entities trade places.
	 */
	if ( self->r.bmodel ) {
		self = Scr_GetEntity( 0 );
		other = GetEntity( entnum );
	} else {
		other = Scr_GetEntity( 0 );
	}

	VectorAdd( self->r.mins, self->r.currentOrigin, mins );
	VectorAdd( self->r.maxs, self->r.currentOrigin, maxs );

	if ( self->r.bmodel && other->r.bmodel ) {
		VectorAdd( other->r.mins, other->r.currentOrigin, otherMins );
		VectorAdd( other->r.maxs, other->r.currentOrigin, otherMaxs );

		if ( !( mins[0] < otherMaxs[0] ) && !( mins[1] < otherMaxs[1] ) && !( mins[2] < otherMaxs[2] )
			 && !( otherMins[0] < maxs[0] ) && !( otherMins[1] < maxs[1] ) && !( otherMins[2] < maxs[2] ) ) {
			Scr_AddInt( 0 );
			return;
		}
	} else {
		if ( self->r.svFlags & SVF_CAPSULE ) {
			if ( !trap_EntityContactCapsule( mins, maxs, other ) ) {
				Scr_AddInt( 0 );
				return;
			}
		} else {
			if ( !trap_EntityContact( mins, maxs, other ) ) {
				Scr_AddInt( 0 );
				return;
			}
		}
	}

	Scr_AddInt( 1 );
}

/*
=============
ScrCmd_LockDoor

A locked door blocks the paths through it unless it is open.
=============
*/
void ScrCmd_LockDoor( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );
	if ( ent->classname == scr_const.func_door_rotating || ent->classname == scr_const.func_door ) {
		ent->key = 1;
		UpdatePaths( ent );
	}
}

void ScrCmd_UnlockDoor( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );
	if ( ent->classname == scr_const.func_door_rotating || ent->classname == scr_const.func_door ) {
		ent->key = 0;
		UpdatePaths( ent );
	}
}

/*
=============
ScrCmd_IsDoorLocked

Returns true if the entity is a locked door.
=============
*/
void ScrCmd_IsDoorLocked( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );
	if ( ( ent->classname == scr_const.func_door_rotating || ent->classname == scr_const.func_door )
		 && ent->key ) {
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}

/*
=============
ScrCmd_PlaySound

entity playsound( alias [, notifyString [, stoppable]] )
=============
*/
void ScrCmd_PlaySound( unsigned int entnum ) {
	gentity_t       *ent;
	const char      *alias;
	byte index;
	unsigned short notifyString;
	int stoppable;

	ent = GetEntity( entnum );

	alias = Scr_GetString( 0 );
	if ( !trap_Com_SoundAliasString( alias ) ) {
		Scr_ParamError( 0, va( "unknown sound alias '%s'", alias ) );
	}

	index = G_SoundAliasIndex( alias );
	ent->r.svFlags = ( ent->r.svFlags & ~SVF_NOCLIENT ) | SVF_BROADCAST;

	stoppable = 0;
	notifyString = 0;

	switch ( Scr_GetNumParam() ) {
	case 3:
		stoppable = Scr_GetInt( 2 );
	// fall through
	case 2:
		notifyString = Scr_GetConstString( 1 );
	// fall through
	case 1:
		break;
	default:
		Scr_Error( "USAGE: playsound(<aliasname>, <optional notification string>, <optional stoppable flag>\n  The sound alias name is required.\n  The notification string is optional; if present, the sound will notify this string on this entity when done.\n  The stoppable flag is also optional; if present and true, then this sound can be interrupted by another playsound command with notification string.  It is a script error for a playsound that does not have this flag set to get interrupted by another playsound with notify, or for a playsound with notify that does not have this flag set to interrupt another playsound with notify." );
		return;
	}

	if ( !index ) {
		return;
	}

	if ( !notifyString ) {
		G_AddEvent( ent, EV_SOUND_ALIAS, index );
		return;
	}

	G_AddEvent( ent, EV_SOUND_ALIAS_NOTIFY, index );
	G_RegisterSoundWait( ent, index, notifyString, stoppable );
}

/*
=============
ScrCmd_PlayLoopSound

Starts a looping sound alias on the entity.
=============
*/
void ScrCmd_PlayLoopSound( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *alias;
	byte index;

	ent = GetEntity( entnum );

	alias = Scr_GetString( 0 );
	if ( !trap_Com_SoundAliasString( alias ) ) {
		Scr_ParamError( 0, va( "unknown sound alias '%s'", alias ) );
	}

	index = G_SoundAliasIndex( alias );
	ent->r.svFlags = ( ent->r.svFlags & ~SVF_NOCLIENT ) | SVF_BROADCAST;
	ent->s.loopSound = index;
}

/*
=============
ScrCmd_StopLoopSound

Stops the entity's looping sound.
=============
*/
void ScrCmd_StopLoopSound( unsigned int entnum ) {
	GetEntity( entnum )->s.loopSound = 0;
}

void ScrCmd_IsWaitingOnSound( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	Scr_AddInt( ent->snd_wait.notifyString != 0 );
}

/*
=============
ScrCmd_Delete

Notifies "death" and frees the entity.  Player entities cannot be deleted.
=============
*/
void ScrCmd_Delete( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );

	if ( ent->client ) {
		Scr_Error( "Cannot delete a client entity" );
	}

	Scr_Notify( ent, scr_const.death, 0 );
	G_FreeEntity( ent );
}

/*
=============
ScrCmd_SetModel

Sets the entity's model; an empty name clears it.
=============
*/
void ScrCmd_SetModel( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *modelName;

	ent = GetEntity( entnum );
	modelName = Scr_GetString( 0 );

	G_SetModel( ent, modelName );

	G_DObjUpdate( ent );
	trap_LinkEntity( ent );
}

/*
=============
ScrCmd_GetNormalHealth

Returns the entity's health as a fraction of max health.
=============
*/
void ScrCmd_GetNormalHealth( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );

	if ( ent->client ) {
		if ( ent->health ) {
			Scr_AddFloat( (float)ent->health / ent->client->sess.maxHealth );
		} else {
			Scr_AddFloat( 0 );
		}
	} else if ( ent->maxHealth ) {
		Scr_AddFloat( (float)ent->health / ent->maxHealth );
	} else {
		Scr_AddFloat( 0 );
		Com_Printf( "WARNING: GetNormalHealth called on entity with 0 maxHealth.\n" );
	}
}

/*
=============
ScrCmd_SetNormalHealth

Sets health as a fraction of max health.
=============
*/
void ScrCmd_SetNormalHealth( unsigned int entnum ) {
	gentity_t   *ent;
	float normalHealth;
	int newHealth;

	ent = GetEntity( entnum );

	normalHealth = Scr_GetFloat( 0 );
	if ( normalHealth > 1.0f ) {
		normalHealth = 1.0f;
	} else if ( normalHealth <= 0 ) {
		Scr_Error( va( "setNormalHealth must be greater than 0 (tried to set %g on ent %i, name %s)\n",
					   normalHealth, ent->s.number,
					   ent->targetname ? SL_ConvertToString( ent->targetname ) : "<not set>" ) );
	}

	if ( ent->client ) {
		newHealth = Q_ftol( ent->client->sess.maxHealth * normalHealth );
	} else if ( ent->maxHealth > 0 ) {
		if ( ent->health <= 0 ) {
			G_DPrintf( "^2Cannot setNormalHealth on dead entities (health %i, max %i, ent %i, name %s)\n",
					   ent->health, ent->maxHealth, ent->s.number,
					   ent->targetname ? SL_ConvertToString( ent->targetname ) : "<not set>" );
		}
		newHealth = Q_ftol( ent->maxHealth * normalHealth );
	} else {
		Scr_Error( va( "entity's max health must be greater than 0 to call setNormalHealth (ent %i, name %s)\n",
					   ent->s.number, ent->targetname ? SL_ConvertToString( ent->targetname ) : "<not set>" ) );
		return;
	}

	if ( newHealth < 1 ) {
		newHealth = 1;
	}
	ent->health = newHealth;
}

/*
=============
ScrCmd_DoDamage

entity DoDamage( damage, sourcePosition )
=============
*/
void ScrCmd_DoDamage( unsigned int entnum ) {
	gentity_t   *ent;
	float damage;
	vec3_t vec;
	vec3_t point;
	vec3_t dir;
	float       *pDir;

	if ( Scr_GetNumParam() != 2 ) {
		Scr_Error( "DoDamage damageAmount sourceVec\n" );
	}

	ent = GetEntity( entnum );

	damage = Scr_GetFloat( 0 );
	Scr_GetVector( 1, vec );
	VectorCopy( vec, point );

	if ( ent->client ) {
		VectorSubtract( ent->client->ps.origin, point, dir );
	} else {
		VectorSubtract( ent->r.currentOrigin, point, dir );
	}

	if ( VectorNormalize( dir ) == 0 ) {
		pDir = NULL;
	} else {
		pDir = dir;
	}

	G_Damage( ent, NULL, NULL, pDir, point, (int)damage, 0, MOD_UNKNOWN, HITLOC_HEAD );
}

/*
=============
ScrCmd_Show

Makes the entity visible again.
=============
*/
void ScrCmd_Show( unsigned int entnum ) {
	GetEntity( entnum )->flags &= ~FL_NODRAW;
}

/*
=============
ScrCmd_Hide

Stops the entity from being drawn.
=============
*/
void ScrCmd_Hide( unsigned int entnum ) {
	GetEntity( entnum )->flags |= FL_NODRAW;
}

/*
=============
ScrCmd_SetContents

Sets the entity's contents and returns the previous value.
=============
*/
void ScrCmd_SetContents( unsigned int entnum ) {
	gentity_t   *ent;
	int contents;

	ent = GetEntity( entnum );
	contents = Scr_GetInt( 0 );

	Scr_AddInt( ent->r.contents );
	ent->r.contents = contents;

	trap_LinkEntity( ent );
}

void GScr_DisconnectPaths( unsigned int entnum ) {
	gentity_t *ent;
	const char *msg;

	ent = GetEntity( entnum );

	if ( !Path_IsDynamicBlockingEntity( ent ) ) {
		if ( ent->classname == scr_const.script_brushmodel ) {
			Scr_Error( "script_brushmodel must have DYNAMICPATH set to disconnect paths" );
		}
		msg = va( "entity of type '%s' cannot disconnect paths", SL_ConvertToString( ent->classname ) );
		Scr_Error( msg );
	}

	Path_DisconnectPathsForEntity( ent );
}

void GScr_ConnectPaths( unsigned int entnum ) {
	gentity_t *ent;
	const char *msg;

	ent = GetEntity( entnum );

	if ( !Path_IsDynamicBlockingEntity( ent ) ) {
		if ( ent->classname == scr_const.script_brushmodel ) {
			Scr_Error( "script_brushmodel must have DYNAMICPATH set to connect paths" );
		}
		msg = va( "entity of type '%s' cannot connect paths", SL_ConvertToString( ent->classname ) );
		Scr_Error( msg );
	}

	Path_ConnectPathsForEntity( ent );
}

void GScr_StartFiring( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	ent->pTurretInfo->flags |= TURRET_FIRING;
}

void GScr_StopFiring( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	ent->pTurretInfo->flags &= ~TURRET_FIRING;
}

void GScr_ShootTurret( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	turret_shoot( ent );
}

/*
=============
GScr_SetMode

turret setMode( "auto_ai" | "manual" | "manual_ai" | "auto_nonai" )
=============
*/
void GScr_SetMode( unsigned int entnum ) {
	gentity_t       *ent;
	turretInfo_t    *turret;
	unsigned short mode;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	turret = ent->pTurretInfo;
	mode = Scr_GetConstString( 0 );

	if ( mode == scr_const.auto_ai ) {
		turret->flags |= TURRET_AI | TURRET_AUTO;
	} else if ( mode == scr_const.manual ) {
		turret->flags &= ~( TURRET_AI | TURRET_AUTO );
	} else if ( mode == scr_const.manual_ai ) {
		turret->flags = ( turret->flags & ~TURRET_AUTO ) | TURRET_AI;
	} else if ( mode == scr_const.auto_nonai ) {
		turret->flags = ( turret->flags & ~TURRET_AI ) | TURRET_AUTO;
	} else {
		Scr_Error( "unknown mode" );
	}
}

void GScr_GetTurretOwner( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	if ( ent->active ) {
		Scr_AddEntity( &g_entities[ent->r.ownerNum] );
	}
}

void GScr_SetTargetEntity( unsigned int entnum ) {
	gentity_t *ent;
	const char *msg;

	ent = GetEntity( entnum );
	if ( !ent->pTurretInfo ) {
		msg = va( "entity type '%s' is not a turret", SL_ConvertToString( ent->classname ) );
		Scr_Error( msg );
	}

	ent->pTurretInfo->manualTarget = Scr_GetEntity( 0 );
}

void GScr_ClearTargetEntity( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	ent->pTurretInfo->manualTarget = NULL;
}

void GScr_SetTurretTeam( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *team;

	team = Scr_GetString( 0 );

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	if ( !_stricmp( team, "axis" ) ) {
		ent->pTurretInfo->eTeam = TEAM_AXIS;
	} else if ( !_stricmp( team, "allies" ) ) {
		ent->pTurretInfo->eTeam = TEAM_ALLIES;
	} else {
		Scr_Error( va( "unknown team '%s', should be 'axis' or 'allies'\n", team ) );
	}
}

void GScr_MakeTurretUsable( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	ent->pTurretInfo->flags |= TURRET_PLAYERUSABLE;
}

void GScr_MakeTurretUnusable( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	ent->pTurretInfo->flags &= ~TURRET_PLAYERUSABLE;
}

void GScr_SetTurretAccuracy( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	ent->pTurretInfo->accuracy = Scr_GetFloat( 0 );
}

void GScr_GetTurretTarget( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );
	SCR_CHECK_TURRET( ent );

	if ( ent->pTurretInfo->target && ( ent->pTurretInfo->flags & TURRET_TARGETPOS ) ) {
		Scr_AddEntity( ent->pTurretInfo->target );
	}
}

/*
=============
GScr_SetCursorHint

Sets the cursor hint shown when a player looks at the entity.
=============
*/
void GScr_SetCursorHint( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *name;
	int i;

	ent = GetEntity( entnum );
	name = Scr_GetString( 0 );

	if ( ent->classname == scr_const.trigger_use && !Q_strcasecmp( (char *)name, "HINT_INHERIT" ) ) {
		ent->s.dmgFlags = HINT_INHERIT;
		return;
	}

	for ( i = 1; i < HINT_SEARCH_MAX; i++ ) {
		if ( !hintStrings[i] ) {
			break;
		}
		if ( !Q_strcasecmp( (char *)name, hintStrings[i] ) ) {
			ent->s.dmgFlags = i;
			return;
		}
	}

	Com_Printf( "List of valid hint type strings\n" );
	if ( ent->classname == scr_const.trigger_use ) {
		Com_Printf( "HINT_INHERIT (for trigger_use entities only)\n" );
	}
	for ( i = 1; i < HINT_SEARCH_MAX; i++ ) {
		if ( !hintStrings[i] ) {
			break;
		}
		Com_Printf( "%s\n", hintStrings[i] );
	}

	Scr_Error( va( "%s is not a valid hint type. See above for list of valid hint types\n", name ) );
}

/*
=============
G_GetHintStringIndex

Interns one hint string in the CS_HINTSTRINGS block, reusing a slot that
already holds it.  Returns qfalse (and -1) when the block is full.
=============
*/
qboolean G_GetHintStringIndex( int *index, const char *string ) {
	int i;
	char cs[MAX_STRING_CHARS];

	for ( i = 0; i < CS_HINTSTRINGS_COUNT; i++ ) {
		trap_GetConfigstring( CS_HINTSTRINGS + i, cs, sizeof( cs ) );

		if ( !cs[0] ) {
			trap_SetConfigstring( CS_HINTSTRINGS + i, string );
			*index = i;
			return qtrue;
		}

		if ( !strcmp( string, cs ) ) {
			*index = i;
			return qtrue;
		}
	}

	*index = -1;
	return qfalse;
}

/*
=============
GScr_SetHintString

Sets the hint string shown for a trigger_use or an actor.
=============
*/
void GScr_SetHintString( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *hint;
	char string[MAX_STRING_CHARS];
	int index;
	const char  *msg;

	ent = GetEntity( entnum );

	if ( ent->classname != scr_const.trigger_use && !ent->actor ) {
		Scr_Error( "The setHintString command only works on trigger_use entities and actors.\n" );
	}

	if ( Scr_GetType( 0 ) == VAR_STRING ) {
		hint = Scr_GetString( 0 );
		if ( !Q_stricmp( hint, "" ) ) {
			if ( ent->classname == scr_const.trigger_use ) {
				ent->s.scale = HINT_STRING_NONE;
			} else {
				ent->actor->iHintString = -1;
			}
			return;
		}
	}

	Scr_ConstructMessageString( 0, string, sizeof( string ), MESSAGE_HINT_STRING );

	if ( !G_GetHintStringIndex( &index, string ) ) {
		msg = va( "Too many different hintstring values. Max allowed is %i different strings",
				  CS_HINTSTRINGS_COUNT );
		Scr_Error( msg );
	}

	if ( ent->classname == scr_const.trigger_use ) {
		ent->s.scale = (byte)index;
	} else {
		ent->actor->iHintString = index;
	}
}

/*
=============
G_InitObjectives

Clears every objective configstring.
=============
*/
void G_InitObjectives( void ) {
	int i;

	for ( i = 0; i < CS_OBJECTIVES_COUNT; i++ ) {
		trap_SetConfigstring( CS_OBJECTIVES + i, NULL );
	}
}

/*
=============
PrintObjectiveUpdate

Tells the clients an objective changed, at most once every 100 msec.
=============
*/
static qboolean PrintObjectiveUpdate( unsigned short state ) {
	if ( level.objectiveUpdateTime > level.time ) {
		return qfalse;
	}

	if ( state == scr_const.active || state == scr_const.current ) {
		trap_SendServerCommand( -1, va( "obj_update \"GAME_OBJECTIVESUPDATED\"" ) );
	} else if ( state == scr_const.done ) {
		trap_SendServerCommand( -1, va( "obj_complete \"GAME_OBJECTIVECOMPLETED\"" ) );
	} else if ( state == scr_const.failed ) {
		trap_SendServerCommand( -1, va( "obj_update \"GAME_OBJECTIVEFAILED\"" ) );
	} else {
		return qfalse;
	}

	level.objectiveUpdateTime = level.time + 100;
	return qtrue;
}

/*
=============
ObjectiveStateIndexFromString

Maps an objective state name to its OBJST_ value.  Returns qfalse for an
unknown name.
=============
*/
qboolean ObjectiveStateIndexFromString( int *outState, unsigned short stateName ) {
	if ( stateName == scr_const.empty ) {
		*outState = OBJST_EMPTY;
	} else if ( stateName == scr_const.active ) {
		*outState = OBJST_ACTIVE;
	} else if ( stateName == scr_const.invisible ) {
		*outState = OBJST_INVISIBLE;
	} else if ( stateName == scr_const.done ) {
		*outState = OBJST_DONE;
	} else if ( stateName == scr_const.current ) {
		*outState = OBJST_CURRENT;
	} else if ( stateName == scr_const.failed ) {
		*outState = OBJST_FAILED;
	} else {
		*outState = OBJST_EMPTY;
		return qfalse;
	}

	return qtrue;
}

/*
=============
Scr_Objective_Add

objective_add( index, state [, string [, position]] )
=============
*/
void Scr_Objective_Add( void ) {
	int numParam;
	int index;
	int stateIndex;
	unsigned short state;
	const char      *str;
	int len;
	int i;
	vec3_t org;
	char cs[MAX_STRING_CHARS];

	numParam = Scr_GetNumParam();
	if ( numParam < 2 ) {
		Scr_Error( "objective_add needs at least the first two parameters out of its parameter list of: index state [string] [position]\n" );
	}

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= CS_OBJECTIVES_COUNT ) {
		Scr_Error( va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
					   index, CS_OBJECTIVES_COUNT - 1 ) );
	}

	trap_GetConfigstring( CS_OBJECTIVES + index, cs, sizeof( cs ) );

	state = Scr_GetConstString( 1 );
	if ( !ObjectiveStateIndexFromString( &stateIndex, state ) ) {
		Scr_Error( va( "Illegal objective state \"%s\". Valid states are \"empty\", \"active\", \"invisible\", \"done\", \"current\", \"failed\"\n",
					   Scr_GetString( 1 ) ) );
	}
	Info_SetValueForKey( cs, "state", va( "%i", stateIndex ) );

	if ( numParam > 2 ) {
		if ( Scr_GetType( 2 ) == VAR_LOCALIZED_STRING ) {
			str = Scr_GetIString( 2 );
			len = strlen( str );

			if ( len > 1 ) {
				for ( i = 0; i < len; i++ ) {
					if ( !isalnum( str[i] ) && str[i] != '_' ) {
						Scr_ParamError( 2, va( "Illegal localized string reference: %s (must contain only alpha-numeric characters and underscores",
											   str ) );
					}
				}
			}
		} else {
			str = Scr_GetString( 2 );
			len = strlen( str );

			for ( i = 0; i < len; i++ ) {
				if ( isalpha( str[i] ) ) {
					Com_Printf( "^3WARNING: Non-localized objective string is not allowed to have letters in it. Must be changed over to a localized string. Support for regular strings with letters WILL be removed: \"%s\"\n",
								str );
					Com_Printf( "^1IMPORTANT: This warning will become a script error in a few days!\n" );
					break;
				}
				if ( str[i] == MSG_TOKEN_LOCALIZED || str[i] == MSG_TOKEN_RAW ) {
					Scr_ParamError( 2, va( "bad escape character (%i) present in string", str[i] ) );
				}
			}
		}

		if ( len >= MAX_STRING_CHARS ) {
			Scr_Error( va( "Objective strings is too long (> %i): %s\n", MAX_STRING_CHARS - 1, str ) );
		}

		if ( strchr( str, '"' ) || strchr( str, ';' ) || strchr( str, '\\' ) ) {
			Scr_Error( va( "Objective strings can not have a \", a ;, or a \\ in them. Illegal objective string: %s\n", str ) );
		}

		for ( i = 0; i < len; i++ ) {
			if ( ( (byte)str[i] >= 0x01 && (byte)str[i] <= 0x1F ) || (byte)str[i] >= 0x7F ) {
				Scr_Error( va( "Illegal character '%c'(ascii %i) in objective string: %s\n",
							   str[i], (byte)str[i], str ) );
			}
		}

		Info_SetValueForKey( cs, "str", str );

		if ( numParam > 3 ) {
			Scr_GetVector( 3, org );
			Info_SetValueForKey( cs, "org", va( "%i %i %i", (int)org[0], (int)org[1], (int)org[2] ) );
		}
	}

	trap_SetConfigstring( CS_OBJECTIVES + index, cs );
	PrintObjectiveUpdate( state );
}

/*
=============
Scr_Objective_Delete

objective_delete( index )
=============
*/
void Scr_Objective_Delete( void ) {
	int index;
	char cs[4];

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= CS_OBJECTIVES_COUNT ) {
		Scr_Error( va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
					   index, CS_OBJECTIVES_COUNT - 1 ) );
	}

	trap_GetConfigstring( CS_OBJECTIVES + index, cs, sizeof( cs ) );
	cs[0] = 0;
	trap_SetConfigstring( CS_OBJECTIVES + index, cs );
}

/*
=============
Scr_Objective_State

objective_state( index, state )
=============
*/
void Scr_Objective_State( void ) {
	int index;
	int stateIndex;
	unsigned short state;
	char cs[MAX_STRING_CHARS];

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= CS_OBJECTIVES_COUNT ) {
		Scr_Error( va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
					   index, CS_OBJECTIVES_COUNT - 1 ) );
	}

	trap_GetConfigstring( CS_OBJECTIVES + index, cs, sizeof( cs ) );

	state = Scr_GetConstString( 1 );
	state = Scr_GetConstString( 1 );
	if ( !ObjectiveStateIndexFromString( &stateIndex, state ) ) {
		Scr_Error( va( "Illegal objective state \"%s\". Valid states are \"empty\", \"active\", \"invisible\", \"done\", \"current\", \"failed\"\n",
					   Scr_GetString( 1 ) ) );
	}

	Info_SetValueForKey( cs, "state", va( "%i", stateIndex ) );
	trap_SetConfigstring( CS_OBJECTIVES + index, cs );

	PrintObjectiveUpdate( state );
}

/*
=============
Scr_Objective_String_Internal

objective_string( index, string ): replaces the objective's text.
=============
*/
static void Scr_Objective_String_Internal( qboolean printMessage ) {
	int index;
	int len;
	int i;
	const char  *stateString;
	unsigned short state;
	char str[MAX_STRING_CHARS];
	char cs[MAX_STRING_CHARS];

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= CS_OBJECTIVES_COUNT ) {
		Scr_Error( va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
					   index, CS_OBJECTIVES_COUNT - 1 ) );
	}

	trap_GetConfigstring( CS_OBJECTIVES + index, cs, sizeof( cs ) );

	Scr_ConstructMessageString( 1, str, sizeof( str ), MESSAGE_OBJECTIVE );

	len = strlen( str );
	if ( len >= MAX_STRING_CHARS ) {
		Scr_Error( va( "Objective strings is too long (> %i): %s\n", MAX_STRING_CHARS - 1, str ) );
	}

	if ( strchr( str, '"' ) || strchr( str, ';' ) || strchr( str, '\\' ) ) {
		Scr_Error( va( "Objective strings can not have a \", a ;, or a \\ in them. Illegal objective string: %s\n", str ) );
	}

	for ( i = 0; i < len; i++ ) {
		if ( ( (byte)str[i] >= 0x01 && (byte)str[i] <= 0x1F
			   && str[i] != MSG_TOKEN_LOCALIZED && str[i] != MSG_TOKEN_RAW )
			 || (byte)str[i] >= 0x7F ) {
			Scr_Error( va( "Illegal character '%c'(ascii %i) in objective string: %s\n",
						   str[i], (byte)str[i], str ) );
		}
	}

	Info_SetValueForKey( cs, "str", str );
	trap_SetConfigstring( CS_OBJECTIVES + index, cs );

	stateString = Info_ValueForKey( cs, "state" );
	switch ( !*stateString ? 0 : atoi( stateString ) ) {
	case OBJST_EMPTY:
		state = scr_const.empty;
		break;
	case OBJST_ACTIVE:
		state = scr_const.active;
		break;
	case OBJST_INVISIBLE:
		state = scr_const.invisible;
		break;
	case OBJST_DONE:
		state = scr_const.done;
		break;
	case OBJST_CURRENT:
		state = scr_const.current;
		break;
	case OBJST_FAILED:
		state = scr_const.failed;
		break;
	default:
		return;
	}

	if ( printMessage ) {
		PrintObjectiveUpdate( state );
	}
}

void Scr_Objective_String( void ) {
	Scr_Objective_String_Internal( qtrue );
}

void Scr_Objective_String_NoMessage( void ) {
	Scr_Objective_String_Internal( qfalse );
}

/*
=============
Scr_Objective_Position

objective_position( index, position )
=============
*/
void Scr_Objective_Position( void ) {
	int index;
	vec3_t org;
	char cs[MAX_STRING_CHARS];

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= CS_OBJECTIVES_COUNT ) {
		Scr_Error( va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
					   index, CS_OBJECTIVES_COUNT - 1 ) );
	}

	trap_GetConfigstring( CS_OBJECTIVES + index, cs, sizeof( cs ) );

	Scr_GetVector( 1, org );
	Info_SetValueForKey( cs, "org", va( "%i %i %i", (int)org[0], (int)org[1], (int)org[2] ) );

	trap_SetConfigstring( CS_OBJECTIVES + index, cs );
}

/*
=============
Scr_Objective_Current

objective_current( index [, index ...] )

Makes the listed objectives current; any other current objective goes back to
active.
=============
*/
void Scr_Objective_Current( void ) {
	int numParam;
	int index;
	int i;
	const char  *stateString;
	int stateIndex;
	int selected[CS_OBJECTIVES_COUNT];
	char cs[MAX_STRING_CHARS];

	numParam = Scr_GetNumParam();
	memset( selected, 0, sizeof( selected ) );

	for ( i = 0; i < numParam; i++ ) {
		index = Scr_GetInt( i );
		if ( index < 0 || index >= CS_OBJECTIVES_COUNT ) {
			Scr_Error( va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
						   index, CS_OBJECTIVES_COUNT - 1 ) );
		}
		selected[index] = 1;
	}

	for ( i = 0; i < CS_OBJECTIVES_COUNT; i++ ) {
		trap_GetConfigstring( CS_OBJECTIVES + i, cs, sizeof( cs ) );

		stateString = Info_ValueForKey( cs, "state" );
		stateIndex = !*stateString ? 0 : atoi( stateString );

		if ( selected[i] ) {
			if ( stateIndex != OBJST_CURRENT ) {
				Info_SetValueForKey( cs, "state", va( "%i", OBJST_CURRENT ) );
				trap_SetConfigstring( CS_OBJECTIVES + i, cs );
			}
		} else if ( stateIndex == OBJST_CURRENT ) {
			Info_SetValueForKey( cs, "state", va( "%i", OBJST_ACTIVE ) );
			trap_SetConfigstring( CS_OBJECTIVES + i, cs );
		}
	}

	PrintObjectiveUpdate( scr_const.current );
}

/*
=============
Scr_Objective_Ring

objective_ring( index ): toggles the ring drawn around the objective.
=============
*/
void Scr_Objective_Ring( void ) {
	int index;
	char cs[MAX_STRING_CHARS];
	const char *ring;

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= CS_OBJECTIVES_COUNT ) {
		Scr_Error( va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
					   index, CS_OBJECTIVES_COUNT - 1 ) );
	}

	trap_GetConfigstring( CS_OBJECTIVES + index, cs, sizeof( cs ) );
	ring = Info_ValueForKey( cs, "ring" );
	Info_SetValueForKey( cs, "ring", va( "%i", !( !*ring ? 0 : atoi( ring ) ) ) );
	trap_SetConfigstring( CS_OBJECTIVES + index, cs );
}

/*
=============
Scr_BulletTrace

bullettrace( start, end, hitCharacters, ignoreEnt )

Returns an array with the trace's fraction, position, entity, normal and
surfacetype.
=============
*/
void Scr_BulletTrace( void ) {
	vec3_t start;
	vec3_t end;
	vec3_t dir;
	trace_t trace;
	int passEntityNum;
	int contentmask;

	passEntityNum = ENTITYNUM_NONE;
	contentmask = MASK_BULLET_CHARACTERS;

	Scr_GetVector( 0, start );
	Scr_GetVector( 1, end );

	if ( !Scr_GetBool( 2 ) ) {
		contentmask = MASK_BULLET;
	}

	if ( Scr_GetType( 3 ) == VAR_OBJECT && Scr_GetPointerType( 3 ) == VAR_ENTITY ) {
		passEntityNum = Scr_GetEntity( 3 )->s.number;
	}

	trap_LocationalTrace( &trace, start, end, passEntityNum, contentmask, bulletPriorityMap );

	Scr_MakeArray();

	Scr_AddFloat( trace.fraction );
	Scr_AddArrayStringIndexed( scr_const.fraction );

	Scr_AddVector( trace.endpos );
	Scr_AddArrayStringIndexed( scr_const.position );

	if ( trace.entityNum == ENTITYNUM_NONE || trace.entityNum == ENTITYNUM_WORLD ) {
		Scr_AddUndefined();
	} else {
		Scr_AddEntity( &g_entities[trace.entityNum] );
	}
	Scr_AddArrayStringIndexed( scr_const.entity );

	if ( trace.fraction < 1.0f ) {
		Scr_AddVector( trace.normal );
		Scr_AddArrayStringIndexed( scr_const.normal );

		Scr_AddString( trap_SurfaceTypeToName( SURF_TYPE( trace.surfaceFlags ) ) );
		Scr_AddArrayStringIndexed( scr_const.surfacetype );
	} else {
		VectorSubtract( end, start, dir );
		VectorNormalize( dir );

		Scr_AddVector( dir );
		Scr_AddArrayStringIndexed( scr_const.normal );

		Scr_AddConstString( scr_const.none );
		Scr_AddArrayStringIndexed( scr_const.surfacetype );
	}
}

/*
=============
Scr_RandomInt

Returns a random integer from 0 up to, but not including, range.
=============
*/
void Scr_RandomInt( void ) {
	int range;

	range = Scr_GetInt( 0 );
	if ( range <= 0 ) {
		Com_Printf( "RandomInt parm: %d  ", range );
		Scr_Error( "RandomInt parm must be positive integer.\n" );
		return;
	}

	holdrand = 214013 * holdrand + 2531011;
	Scr_AddInt( (int)( range * ( (unsigned int)holdrand >> 17 ) ) >> 15 );
}

/*
=============
Scr_RandomFloat

Returns a random float between 0 and range.
=============
*/
void Scr_RandomFloat( void ) {
	float range;

	range = Scr_GetFloat( 0 );
	Scr_AddFloat( flrand( 0.0f, range ) );
}

/*
=============
Scr_RandomIntRange

Returns a random integer from min up to, but not including, max.
=============
*/
void Scr_RandomIntRange( void ) {
	int min;
	int max;

	min = Scr_GetInt( 0 );
	max = Scr_GetInt( 1 );

	if ( max <= min ) {
		Com_Printf( "RandomIntRange parms: %d %d ", min, max );
		Scr_Error( "RandomIntRange range must be positive integer.\n" );
	}

	holdrand = 214013 * holdrand + 2531011;
	Scr_AddInt( min + ( (int)( ( max - min ) * ( (unsigned int)holdrand >> 17 ) ) >> 15 ) );
}

/*
=============
Scr_RandomFloatRange

Returns a random float between min and max.
=============
*/
void Scr_RandomFloatRange( void ) {
	float min;
	float max;

	min = Scr_GetFloat( 0 );
	max = Scr_GetFloat( 1 );

	if ( max <= min ) {
		Com_Printf( "Scr_RandomFloatRange parms: %d %d ", min, max );
		Scr_Error( "Scr_RandomFloatRange range must be positive float.\n" );
	}

	Scr_AddFloat( flrand( min, max ) );
}

/*
=============
GScr_sin

Returns the sine of an angle in degrees.
=============
*/
void GScr_sin( void ) {
	float result;

	result = sin( DEG2RAD( Scr_GetFloat( 0 ) ) );
	Scr_AddFloat( result );
}

/*
=============
GScr_cos

Returns the cosine of an angle in degrees.
=============
*/
void GScr_cos( void ) {
	float result;

	result = cos( DEG2RAD( Scr_GetFloat( 0 ) ) );
	Scr_AddFloat( result );
}

/*
=============
GScr_tan

Returns the tangent of an angle in degrees.
=============
*/
void GScr_tan( void ) {
	float s;
	float c;

	SinCos( DEG2RAD( Scr_GetFloat( 0 ) ), &s, &c );

	if ( c == 0.0f ) {
		Scr_Error( "divide by 0" );
	}

	Scr_AddFloat( s / c );
}

/*
=============
GScr_asin

Returns the arcsine in degrees.
=============
*/
void GScr_asin( void ) {
	float value;
	float degrees;

	value = Scr_GetFloat( 0 );
	if ( value < -1.0f || value > 1.0f ) {
		Scr_Error( va( "%g out of range", value ) );
	}

	degrees = (float)( asin( value ) ) * 180.0f;
	Scr_AddFloat( degrees * ( 1.0f / M_PI ) );
}

/*
=============
GScr_acos

Returns the arccosine in degrees.
=============
*/
void GScr_acos( void ) {
	float value;
	float degrees;

	value = Scr_GetFloat( 0 );
	if ( value < -1.0f || value > 1.0f ) {
		Scr_Error( va( "%g out of range", value ) );
	}

	degrees = (float)( acos( value ) ) * 180.0f;
	Scr_AddFloat( degrees * ( 1.0f / M_PI ) );
}

/*
=============
GScr_atan

Returns the arctangent in degrees.
=============
*/
void GScr_atan( void ) {
	float degrees;
	float result;

	degrees = (float)( atan( Scr_GetFloat( 0 ) ) ) * 180.0f;
	result = degrees * ( 1.0f / M_PI );
	Scr_AddFloat( result );
}

/*
=============
Scr_Distance

Returns the distance between two points.
=============
*/
void Scr_Distance( void ) {
	vec3_t a;
	vec3_t b;
	float dist;

	Scr_GetVector( 0, a );
	Scr_GetVector( 1, b );

	dist = ( VectorDistance( a, b ) );
	Scr_AddFloat( dist );
}

/*
=============
Scr_DistanceSquared

Returns the squared distance between two points.
=============
*/
void Scr_DistanceSquared( void ) {
	vec3_t a;
	vec3_t b;

	Scr_GetVector( 0, a );
	Scr_GetVector( 1, b );

	Scr_AddFloat( VectorDistanceSquared( a, b ) );
}

/*
=============
Scr_Length

Returns the length of a vector.
=============
*/
void Scr_Length( void ) {
	vec3_t v;

	Scr_GetVector( 0, v );
	Scr_AddFloat( VectorLength( v ) );
}

/*
=============
Scr_LengthSquared

Returns the squared length of a vector.
=============
*/
void Scr_LengthSquared( void ) {
	vec3_t v;

	Scr_GetVector( 0, v );
	Scr_AddFloat( DotProduct( v, v ) );
}

/*
=============
Scr_Closer

closer( org, a, b )

Returns true if a is closer to org than b is.
=============
*/
void Scr_Closer( void ) {
	vec3_t org;
	vec3_t a;
	vec3_t b;
	float da;
	float db;

	Scr_GetVector( 0, org );
	Scr_GetVector( 1, a );
	Scr_GetVector( 2, b );

	da = VectorDistanceSquared( a, org );
	db = VectorDistanceSquared( b, org );
	Scr_AddInt( da < db );
}

/*
=============
Scr_VectorDot

Returns the dot product of two vectors.
=============
*/
void Scr_VectorDot( void ) {
	vec3_t a;
	vec3_t b;

	Scr_GetVector( 0, a );
	Scr_GetVector( 1, b );

	Scr_AddFloat( DotProduct( a, b ) );
}

/*
=============
Scr_VectorNormalize

Returns the vector scaled to unit length.
=============
*/
void Scr_VectorNormalize( void ) {
	vec3_t v;
	vec3_t out;

	Scr_GetVector( 0, v );

	VectorCopy( v, out );
	VectorNormalize( out );

	Scr_AddVector( out );
}

/*
=============
Scr_VectorToAngles

Returns the angles of a direction vector.
=============
*/
void Scr_VectorToAngles( void ) {
	vec3_t v;
	vec3_t angles;

	Scr_GetVector( 0, v );
	vectoangles( v, angles );
	Scr_AddVector( angles );
}

/*
=============
Scr_AnglesToUp

Returns the up vector for a set of angles.
=============
*/
void Scr_AnglesToUp( void ) {
	vec3_t angles;
	vec3_t up;

	Scr_GetVector( 0, angles );
	AngleVectors( angles, NULL, NULL, up );
	Scr_AddVector( up );
}

/*
=============
Scr_AnglesToRight

Returns the right vector for a set of angles.
=============
*/
void Scr_AnglesToRight( void ) {
	vec3_t angles;
	vec3_t right;

	Scr_GetVector( 0, angles );
	AngleVectors( angles, NULL, right, NULL );
	Scr_AddVector( right );
}

/*
=============
Scr_AnglesToForward

Returns the forward vector for a set of angles.
=============
*/
void Scr_AnglesToForward( void ) {
	vec3_t angles;
	vec3_t forward;

	Scr_GetVector( 0, angles );
	AngleVectors( angles, forward, NULL, NULL );
	Scr_AddVector( forward );
}

/*
=============
Scr_MusicPlay

Starts a music alias on every client.
=============
*/
void Scr_MusicPlay( void ) {
	const char *alias;

	alias = Scr_GetString( 0 );
	if ( !trap_Com_SoundAliasString( alias ) ) {
		Scr_ParamError( 0, va( "unknown sound alias '%s'", alias ) );
	}

	trap_SendServerCommand( -1, va( "mu_play %s", alias ) );
}

/*
=============
Scr_MusicStop

Stops the music on every client, optionally fading it out over the given
seconds.
=============
*/
void Scr_MusicStop( void ) {
	int fadeTime;

	switch ( Scr_GetNumParam() ) {
	case 0:
		fadeTime = 0;
		break;
	case 1:
		fadeTime = Q_ftol( Scr_GetFloat( 0 ) * 1000.0f );
		break;
	default:
		Scr_Error( va( "USAGE: musicStop([fadetime]);\n" ) );
		return;
	}

	if ( fadeTime < 0 ) {
		Scr_Error( va( "musicStop: fade time must be >= 0\n" ) );
	}

	trap_SendServerCommand( -1, va( "mu_stop %i", fadeTime ) );
}

/*
=============
Scr_SoundFade

Fades the sound volume on every client.
=============
*/
void Scr_SoundFade( void ) {
	float volume;
	int fadeTime;

	volume = Scr_GetFloat( 0 );
	if ( Scr_GetNumParam() > 1 ) {
		fadeTime = (int)( Scr_GetFloat( 1 ) * 1000.0f );
	} else {
		fadeTime = 0;
	}

	trap_SendServerCommand( -1, va( "snd_fade %f %i\n", volume, fadeTime ) );
}

/*
=============
Scr_PrecacheModel

Registers a model.  Only valid while the level is spawning.
=============
*/
void Scr_PrecacheModel( void ) {
	if ( !level.initializing ) {
		Scr_Error( "precacheModel must be called before any wait statements in the level script\n" );
	}
	G_ModelIndex( Scr_GetString( 0 ) );
}

/*
=============
Scr_PrecacheShellShock

Registers a shellshock.  Only valid while the level is spawning.
=============
*/
void Scr_PrecacheShellShock( void ) {
	if ( !level.initializing ) {
		Scr_Error( "precacheShellShock must be called before any wait statements in the level script\n" );
	}
	G_ShellShockIndex( Scr_GetString( 0 ) );
}

/*
=============
Scr_PrecacheItem

Registers an item.  Only valid while the level is spawning.
=============
*/
void Scr_PrecacheItem( void ) {
	const char  *name;
	gitem_t     *item;

	if ( !level.initializing ) {
		Scr_Error( "precacheItem must be called before any wait statements in the level script\n" );
	}

	name = Scr_GetString( 0 );
	item = BG_FindItem( name );
	if ( !item ) {
		Scr_ParamError( 0, va( "unknown item '%s'", name ) );
	}

	RegisterItem( item - bg_itemlist, qtrue );
}

/*
=============
Scr_PrecacheShader

Registers a shader.  Only valid while the level is spawning.
=============
*/
void Scr_PrecacheShader( void ) {
	const char  *name;

	if ( !level.initializing ) {
		Scr_Error( "precacheShader must be called before any wait statements in the gametype or level script\n" );
	}

	name = Scr_GetString( 0 );
	if ( !name[0] ) {
		Scr_ParamError( 0, "Shader name string is empty" );
	}

	G_ShaderIndex( name );
}

/*
=============
Scr_PrecacheString

Registers a localized string.  Only valid while the level is spawning.
=============
*/
void Scr_PrecacheString( void ) {
	const char  *name;

	if ( !level.initializing ) {
		Scr_Error( "precacheString must be called before any wait statements in the gametype or level script\n" );
	}

	name = Scr_GetIString( 0 );
	if ( name[0] ) {
		G_LocalizedStringIndex( name );
	}
}

/*
=============
Scr_AmbientPlay

Starts an ambient sound alias, optionally fading it in over the given seconds.
=============
*/
void Scr_AmbientPlay( void ) {
	int numParam;
	int fadeTime;
	const char  *alias;

	fadeTime = 0;
	numParam = Scr_GetNumParam();

	switch ( numParam ) {
	case 1:
		break;
	case 2:
		fadeTime = Q_ftol( Scr_GetFloat( 1 ) * 1000.0f );
		break;
	default:
		Scr_Error( va( "USAGE: ambientPlay(alias_name, <fadetime>);\n" ) );
		return;
	}

	alias = Scr_GetString( 0 );
	if ( !alias[0] ) {
		Scr_Error( va( "ambientPlay: alias name cannot be the empty string... use stop or fade version\n" ) );
	}
	if ( fadeTime < 0 ) {
		Scr_Error( va( "ambientPlay: fade time must be >= 0\n" ) );
	}
	if ( !trap_Com_SoundAliasString( alias ) ) {
		Scr_ParamError( 0, va( "unknown sound alias '%s'", alias ) );
	}

	trap_SetConfigstring( CS_MUSIC, va( "n\\%s\\t\\%i", alias, level.time + fadeTime ) );
}

/*
=============
Scr_AmbientStop

Stops the ambient sound, optionally fading it out over the given seconds.
=============
*/
void Scr_AmbientStop( void ) {
	int fadeTime;

	switch ( Scr_GetNumParam() ) {
	case 0:
		fadeTime = 0;
		break;
	case 1:
		fadeTime = Q_ftol( Scr_GetFloat( 0 ) * 1000.0f );
		break;
	default:
		Scr_Error( va( "USAGE: ambientStop(<fadetime>);\n" ) );
		return;
	}

	if ( fadeTime < 0 ) {
		Scr_Error( va( "ambientStop: fade time must be >= 0\n" ) );
	}

	trap_SetConfigstring( CS_MUSIC, va( "t\\%i", level.time + fadeTime ) );
}

/*
=============
Scr_SaveGame

saveGame( name [, description [, screenshot]] )

Queues an autosave; "levelstart" saves under the map's own name.
=============
*/
void Scr_SaveGame( void ) {
	const char  *saveName;
	const char  *description;
	const char  *screenShotName;
	int len;
	vmCvar_t mapname;
	vmCvar_t campaign;
	char filename[MAX_QPATH];
	char screenShot[MAX_QPATH];

	description = "";

	if ( g_entities[0].health <= 0 ) {
		return;
	}

	trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );

	saveName = Scr_GetString( 0 );
	len = strlen( saveName );
	if ( !len ) {
		saveName = "auto";
	}

	if ( Scr_GetNumParam() > 1 ) {
		description = Scr_GetIString( 1 );
	}

	if ( Scr_GetNumParam() > 2 ) {
		screenShotName = Scr_GetString( 2 );
	} else {
		trap_Cvar_Register( &campaign, "ui_campaign", "american", CVAR_ARCHIVE );
		Com_sprintf( screenShot, sizeof( screenShot ), "levelshots/loadscreen/loading_%s.tga", campaign.string );
		screenShotName = screenShot;
	}

	if ( !Q_stricmp( saveName, "levelstart" ) ) {
		Com_sprintf( filename, sizeof( filename ), "autosave\\%s", mapname.string );
	} else {
		Com_sprintf( filename, sizeof( filename ), "autosave\\%s-%s", mapname.string, saveName );
	}

	trap_SendConsoleCommand( EXEC_APPEND, va( "savegame %s \"%s\" \"%s\"\n", filename, description, screenShotName ) );
}

/*
=============
GScr_RadiusDamage

radiusdamage( origin, radius, maxDamage, minDamage )

Explosive damage inflicted by the world.
=============
*/
void GScr_RadiusDamage( void ) {
	vec3_t origin;
	float radius;
	float damage;
	float minDamage;

	Scr_GetVector( 0, origin );
	radius = Scr_GetFloat( 1 );
	damage = Scr_GetFloat( 2 );
	minDamage = Scr_GetFloat( 3 );

	level.bPlayerIgnoreRadiusDamage = level.bPlayerIgnoreRadiusDamageLatched;
	G_RadiusDamage( origin, &g_entities[ENTITYNUM_WORLD], damage, minDamage, radius, NULL, MOD_EXPLOSIVE );
	level.bPlayerIgnoreRadiusDamage = 0;
}

/*
=============
GScr_SetPlayerIgnoreRadiusDamage

Sets whether radiusdamage() leaves players unharmed.
=============
*/
void GScr_SetPlayerIgnoreRadiusDamage( void ) {
	level.bPlayerIgnoreRadiusDamageLatched = Scr_GetBool( 0 );
}

/*
=============
GScr_ChangeLevel

changeLevel( mapname [, persistent [, exitTime]] )
=============
*/
void GScr_ChangeLevel( void ) {
	gentity_t   *player;
	const char  *mapname;

	player = G_Find( NULL, FOFS( classname ), scr_const.player );
	if ( player->health <= 0 || g_reloading.integer ) {
		return;
	}

	switch ( Scr_GetNumParam() ) {
	default:
		level.exitTime = Q_ftol( Scr_GetFloat( 2 ) * 1000 );
		if ( level.exitTime < 0 ) {
			Scr_ParamError( 1, "exitTime cannot be negative" );
		}
	// fall through
	case 2:
		level.savePersist = Scr_GetInt( 1 );
	// fall through
	case 1:
		break;
	}

	mapname = Scr_GetString( 0 );

	if ( Scr_GetNumParam() > 2 && g_changelevel_time.value >= 0 ) {
		level.exitTime = Q_ftol( g_changelevel_time.value * 1000 );
	}

	if ( !Q_stricmp( mapname, "gamefinished" ) ) {
		level.bGameFinished = qtrue;
	}

	level.bChangeLevel = qtrue;
	strncpy( level.nextMap, mapname, sizeof( level.nextMap ) - 1 );
	level.nextMap[sizeof( level.nextMap ) - 1] = 0;

	if ( level.savePersist ) {
		G_SavePersistent( mapname );
	}
}

void GScr_MissionSuccess( void ) {
	if ( Scr_GetNumParam() > 2 ) {
		Scr_Error( "missionSuccess only takes two parameters: missionSuccess(nextMap, persistent)\n" );
	}

	GScr_ChangeLevel();
	level.bMissionSuccess = qtrue;
}

void GScr_MissionFailed( void ) {
	gentity_t *player;

	player = G_Find( NULL, FOFS( classname ), scr_const.player );
	if ( player ) {
		respawn( player );
		level.bMissionFailed = qtrue;
	}
}

/*
=============
GScr_Cinematic

cinematic( name [, unused [, exitTime]] )
=============
*/
void GScr_Cinematic( void ) {
	const char *name;

	if ( g_reloading.integer ) {
		return;
	}

	switch ( Scr_GetNumParam() ) {
	default:
		level.exitTime = Q_ftol( Scr_GetFloat( 2 ) * 1000 );
		if ( level.exitTime < 0 ) {
			Scr_ParamError( 1, "exitTime cannot be negative" );
		}
	// fall through
	case 1:
		break;
	}

	name = Scr_GetString( 0 );

	if ( Scr_GetNumParam() > 2 && g_changelevel_time.value >= 0 ) {
		level.exitTime = Q_ftol( g_changelevel_time.value * 1000 );
	}

	level.bChangeLevel = qtrue;
	strncpy( level.nextMap, name, sizeof( level.nextMap ) - 1 );
	level.nextMap[sizeof( level.nextMap ) - 1] = 0;
	level.bMissionSuccess = qtrue;
}

/*
=============
GScr_Earthquake

earthquake( scale, duration, origin, radius )
=============
*/
void GScr_Earthquake( void ) {
	float scale;
	int duration;
	vec3_t origin;
	float radius;
	gentity_t   *tent;

	scale = Scr_GetFloat( 0 );
	duration = Q_ftol( Scr_GetFloat( 1 ) * 1000.0f );
	Scr_GetVector( 2, origin );
	radius = Scr_GetFloat( 3 );

	tent = G_TempEntity( origin, EV_EARTHQUAKE );
	tent->s.angles2[0] = scale;
	tent->s.time = duration;
	tent->s.angles2[1] = radius;
}

void GScr_DrawCompassFriendlies( void ) {
	level_drawCompassFriendlies = Scr_GetBool( 0 );
}

void GScr_WeaponFireTime( void ) {
	int weapon;

	weapon = BG_GetWeaponIndexForName( Scr_GetString( 0 ) );
	if ( !weapon ) {
		Scr_AddFloat( 0 );
		return;
	}

	Scr_AddFloat( bg_weaponInfo[weapon]->fireTime * 0.001f );
}

void GScr_WeaponClipSize( void ) {
	int weapon;

	weapon = BG_GetWeaponIndexForName( Scr_GetString( 0 ) );
	if ( !weapon ) {
		Scr_AddInt( 0 );
		return;
	}

	Scr_AddInt( bg_ammoClipSizes[bg_weaponInfo[weapon]->clipIndex] );
}

void GScr_WeaponIsSemiAuto( void ) {
	int weapon;

	weapon = BG_GetWeaponIndexForName( Scr_GetString( 0 ) );
	if ( !weapon ) {
		Scr_AddInt( 0 );
		return;
	}

	Scr_AddInt( bg_weaponInfo[weapon]->semiAuto );
}

void GScr_WeaponIsBoltAction( void ) {
	int weapon;

	weapon = BG_GetWeaponIndexForName( Scr_GetString( 0 ) );
	if ( !weapon ) {
		Scr_AddInt( 0 );
		return;
	}

	Scr_AddInt( bg_weaponInfo[weapon]->boltAction );
}

void GScr_WeaponType( void ) {
	int weapon;

	weapon = BG_GetWeaponIndexForName( Scr_GetString( 0 ) );
	if ( !weapon ) {
		Scr_AddString( "none" );
		return;
	}

	Scr_AddString( BG_GetWeaponTypeName( bg_weaponInfo[weapon]->weaponType ) );
}

/*
=============
GScr_GetMoveDelta

getmovedelta( anim [, startTime [, endTime]] )

Returns the translation an animation applies between two fractions of its
length.
=============
*/
void GScr_GetMoveDelta( void ) {
	int numParam;
	float startTime;
	float endTime;
	scr_anim_t anim;
	vec3_t delta;
	float quat[2];

	numParam = Scr_GetNumParam();
	startTime = 0.0f;
	endTime = 1.0f;

	switch ( numParam ) {
	case 1:
		break;
	default:
		endTime = Scr_GetFloat( 2 );
		if ( endTime < 0.0f || endTime > 1.0f ) {
			Scr_ParamError( 2, "end time must be between 0 and 1" );
		}
	/* fall through */
	case 2:
		startTime = Scr_GetFloat( 1 );
		if ( startTime < 0.0f || startTime > 1.0f ) {
			Scr_ParamError( 1, "start time must be between 0 and 1" );
		}
		break;
	}

	anim = Scr_GetAnim( 0, NULL );
	trap_XAnimGetRelDelta( anim, quat, delta, startTime, endTime );

	Scr_AddVector( delta );
}

/*
=============
GScr_GetAngleDelta

As getmovedelta, but returns the change in yaw.
=============
*/
void GScr_GetAngleDelta( void ) {
	int numParam;
	float startTime;
	float endTime;
	scr_anim_t anim;
	vec3_t delta;
	float quat[2];

	numParam = Scr_GetNumParam();
	startTime = 0.0f;
	endTime = 1.0f;

	switch ( numParam ) {
	case 1:
		break;
	default:
		endTime = Scr_GetFloat( 2 );
		if ( endTime < 0.0f || endTime > 1.0f ) {
			Scr_ParamError( 2, "end time must be between 0 and 1" );
		}
	/* fall through */
	case 2:
		startTime = Scr_GetFloat( 1 );
		if ( startTime < 0.0f || startTime > 1.0f ) {
			Scr_ParamError( 1, "start time must be between 0 and 1" );
		}
		break;
	}

	anim = Scr_GetAnim( 0, NULL );
	trap_XAnimGetRelDelta( anim, quat, delta, startTime, endTime );

	Scr_AddFloat( RotationToYaw( quat ) );
}

/*
=============
Scr_LoadFX

Registers an effect and returns its id.
=============
*/
void Scr_LoadFX( void ) {
	int index;

	index = G_EffectIndex( Scr_GetString( 0 ) );
	if ( !index && !level.initializing ) {
		Scr_Error( "loadFx must be called before any wait statements in the level script, or on an already loaded effect\n" );
	}

	Scr_AddInt( index );
}

/*
=============
Scr_PlayFX

playfx( id, origin [, forward] )

Plays a one-shot effect.
=============
*/
void Scr_PlayFX( void ) {
	int effectId;
	vec3_t origin;
	vec3_t forward;
	float len;
	gentity_t   *tent;
	char cs[MAX_STRING_CHARS];

	if ( Scr_GetNumParam() < 2 || Scr_GetNumParam() > 3 ) {
		Scr_Error( "USAGE: playFx <effect id from loadFx> <vector position of effect> <optional forward vector>" );
	}

	effectId = Scr_GetInt( 0 );
	Scr_GetVector( 1, origin );

	if ( Scr_GetNumParam() == 3 ) {
		Scr_GetVector( 2, forward );
		len = VectorNormalize( forward );
		if ( len == 0.0f ) {
			if ( effectId ) {
				trap_GetConfigstring( CS_EFFECTS + effectId, cs, sizeof( cs ) );
			} else {
				strcpy( cs, "not successfully loaded" );
			}
			Scr_Error( va( "playFx called with (0 0 0) forward direction (effect = %s)\n", cs ) );
		}

		tent = G_TempEntity( origin, EV_PLAY_FX_DIR );
		tent->s.eventParm = (byte)effectId;
		tent->s.scale = DirToByte( forward );
		tent->s.angles2[0] = len;
	} else {
		G_TempEntity( origin, EV_PLAY_FX )->s.eventParm = (byte)effectId;
	}
}

/*
=============
Scr_PlayFXOnTag

playfxontag( id, entity, tag )

Plays an effect at a tag on the entity's model.
=============
*/
void Scr_PlayFXOnTag( void ) {
	int effectId;
	gentity_t   *ent;
	const char  *tagName;

	if ( Scr_GetNumParam() != 3 ) {
		Scr_Error( "USAGE: playFxOnTag <effect id from loadFx> <entity> <tag name>" );
	}

	effectId = Scr_GetInt( 0 );
	if ( effectId <= 0 || effectId >= CS_EFFECTS_COUNT ) {
		Scr_ParamError( 0, va( "effect id %i is invalid\n", effectId ) );
	}

	ent = Scr_GetEntity( 1 );

	if ( !ent->model ) {
		Scr_ParamError( 1, "cannot play fx on entity with no model" );
	}

	tagName = Scr_GetString( 2 );
	if ( strchr( tagName, '"' ) ) {
		Scr_ParamError( 2, "cannot use \" characters in tag names\n" );
	}

	if ( trap_DObjGetBoneIndex( ent, tagName ) < 0 ) {
		trap_DObjDumpInfo( ent );
		Scr_ParamError( 2, va( "tag '%s' does not exist on entity with model '%s'",
							   tagName, G_ModelName( ent->model ) ) );
	}

	/* the effect and the tag are sent as one configstring */
	G_AddEvent( ent, EV_PLAY_FX_ON_TAG,
				G_FindConfigstringIndex( va( "%02d%s", effectId, tagName ),
										 CS_FX, CS_FX_COUNT, qtrue, NULL ) );
}

/*
=============
Scr_PlayLoopedFX

playloopedfx( id, repeatDelay, origin [, cullDist [, forward]] )

Spawns and returns an entity that keeps repeating an effect.
=============
*/
void Scr_PlayLoopedFX( void ) {
	int effectId;
	int numParam;
	int repeatDelay;
	float cullDist;
	vec3_t origin;
	vec3_t forward;
	gentity_t   *ent;
	char cs[MAX_STRING_CHARS];

	if ( Scr_GetNumParam() < 3 || Scr_GetNumParam() > 5 ) {
		Scr_Error( "USAGE: playLoopedFx <effect id from loadFx> <repeat delay> <vector position of effect> <optional cull distance (0 = never cull)> <optional forward vector>" );
	}

	VectorClear( forward );
	cullDist = 0.0;

	effectId = Scr_GetInt( 0 );

	numParam = Scr_GetNumParam();
	switch ( numParam ) {
	case 5:
		Scr_GetVector( 4, forward );
		if ( VectorNormalize( forward ) == 0.0f ) {
			if ( effectId ) {
				trap_GetConfigstring( CS_EFFECTS + effectId, cs, sizeof( cs ) );
			} else {
				strcpy( cs, "not successfully loaded" );
			}
			Scr_Error( va( "playLoopedFx called with (0 0 0) forward direction (effect = %s)\n", cs ) );
		}
		/* fallthrough */
	case 4:
		cullDist = Scr_GetFloat( 3 );
		break;
	}

	Scr_GetVector( 2, origin );
	repeatDelay = Q_ftol( Scr_GetFloat( 1 ) * 1000.0f );

	ent = G_Spawn();
	ent->r.svFlags |= SVF_BROADCAST;
	ent->s.eType = ET_LOOP_FX;
	ent->s.scale = (byte)effectId;

	G_SetOrigin( ent, origin );

	VectorCopy( forward, ent->s.origin2 );
	ent->s.angles2[0] = cullDist;
	ent->s.angles2[1] = repeatDelay;

	trap_LinkEntity( ent );
	Scr_AddEntity( ent );
}

/*
=============
Scr_SetFog

Validates and sets the fog for setcullfog and setexpfog.
=============
*/
void Scr_SetFog( const char *cmdName, float nearDist, float farDist, float density,
				 float red, float green, float blue, float transitionTime ) {
	if ( nearDist < 0.0f ) {
		Scr_Error( va( "%s: near distance must be >= 0", cmdName ) );
	}
	if ( farDist <= nearDist ) {
		Scr_Error( va( "%s: near distance must be less than far distance", cmdName ) );
	}
	if ( red < 0.0f || red > 1.0f || green < 0.0f || green > 1.0f || blue < 0.0f || blue > 1.0f ) {
		Scr_Error( va( "%s: red/green/blue color components must be in the range [0, 1]", cmdName ) );
	}
	if ( transitionTime < 0.0f ) {
		Scr_Error( va( "%s: transition time must be >= 0 seconds", cmdName ) );
	}

	// a savegame being loaded brings its own fog
	if ( level.bSpawningFromBsp != 2 ) {
		G_setfog( va( "%g %g %g %g %g %g %.0f", nearDist, farDist, density,
					  red, green, blue, transitionTime * 1000.0f ) );
	}
}

/*
=============
Scr_SetLinearFog

setcullfog( near, far, red, green, blue, transitionTime )
=============
*/
void Scr_SetLinearFog( void ) {
	float nearDist;
	float farDist;
	float red;
	float green;
	float blue;
	float transitionTime;

	if ( Scr_GetNumParam() != 6 ) {
		Scr_Error( "USAGE: setCullFog(near distance, far distance, red, green, blue, transition time);\n" );
	}

	nearDist = Scr_GetFloat( 0 );
	farDist = Scr_GetFloat( 1 );
	red = Scr_GetFloat( 2 );
	green = Scr_GetFloat( 3 );
	blue = Scr_GetFloat( 4 );
	transitionTime = Scr_GetFloat( 5 );

	Scr_SetFog( "setCullFog", nearDist, farDist, 1.0, red, green, blue, transitionTime );
}

/*
=============
Scr_SetExponentialFog

setexpfog( density, red, green, blue, transitionTime )
=============
*/
void Scr_SetExponentialFog( void ) {
	float density;
	float red;
	float green;
	float blue;
	float transitionTime;

	if ( Scr_GetNumParam() != 5 ) {
		Scr_Error( "USAGE: setExpFog(density, red, green, blue, transition time);\n"
				   "Density must be greater than 0 and less than 1, and typically less than .001.  For example, .0002 means the fog gets .02%% more dense for every 1 unit of distance (about 1%% thicker every 50 units of distance)\n" );
	}

	density = Scr_GetFloat( 0 );
	red = Scr_GetFloat( 1 );
	green = Scr_GetFloat( 2 );
	blue = Scr_GetFloat( 3 );
	transitionTime = Scr_GetFloat( 4 );

	if ( density <= 0.0f || density >= 1.0f ) {
		Scr_Error( "setExpFog: distance must be greater than 0 and less than 1" );
	}

	Scr_SetFog( "setExpFog", 0.0, 1.0, density, red, green, blue, transitionTime );
}

void Scr_SetCullDist( void ) {
	if ( Scr_GetNumParam() != 1 ) {
		Scr_Error( "USAGE: setCullDist(distance);\n" );
	}

	trap_SetConfigstring( CS_CULLDIST, va( "%g", Scr_GetFloat( 0 ) ) );
}

void Scr_BadPlace_Delete( void ) {
	if ( Scr_GetNumParam() != 1 ) {
		Scr_Error( "USAGE: badplace_delete(name)\nIt is okay to delete a bad place name that doesn't exist.\nIt is not okay to delete the special name \"\".\n" );
		return;
	}

	if ( !*Scr_GetString( 0 ) ) {
		Scr_Error( "badplace_delete called with name \"\"" );
		return;
	}

	Path_RemoveBadPlace( Scr_GetConstString( 0 ) );
}

/*
=============
Scr_BadPlace_Cylinder

badplace_cylinder( name, duration, origin, radius, height, team [, team ...] )
=============
*/
void Scr_BadPlace_Cylinder( void ) {
	unsigned short name;
	int duration;
	badplace_parms_t parms;

	if ( Scr_GetNumParam() < 6 ) {
		Scr_Error( "USAGE: badplace_cylinder(name, duration, origin, radius, height, team [, team ...])\nIf name is not \"\", the bad place can be moved or deleted by using the unique name.\nIf duration > 0, the bad place will automatically delete itself after this time.\nIf duration <= 0, the bad place must have a name and will last until manually deleted.\nYou must specify at least one team for which this place is bad, but can give several.\nThe allowed teams are 'axis', 'allies', and 'neutral'.\n" );
		return;
	}

	if ( *Scr_GetString( 0 ) ) {
		name = Scr_GetConstString( 0 );
	} else {
		name = 0;
	}

	duration = Q_rint( Scr_GetFloat( 1 ) * 1000 );
	Scr_GetVector( 2, parms.origin );
	parms.radius = Scr_GetFloat( 3 );
	parms.halfheight = Scr_GetFloat( 4 ) * 0.5f;
	parms.angle0 = 0;
	parms.angle1 = 360;

	Path_MakeArcBadPlace( name, duration, Scr_GetTeamFlags( 5, "badplace_cylinder" ), &parms );
}

/*
=============
Scr_BadPlace_Arc

badplace_arc( name, duration, origin, radius, height, direction, right angle, left angle, team [, team ...] )
=============
*/
void Scr_BadPlace_Arc( void ) {
	unsigned short name;
	int duration;
	badplace_parms_t parms;
	vec3_t dir;
	float yaw;

	if ( Scr_GetNumParam() < 9 ) {
		Scr_Error( "USAGE: badplace_arc(name, duration, origin, radius, height, direction, right angle, left angle, team [, team ...])\nIf name is not \"\", the bad place can be moved or deleted by using the unique name.\nIf duration > 0, the bad place will automatically delete itself after this time.\nIf duration <= 0, the bad place must have a name and will last until manually deleted.\nThe direction vector is used to give a reference frame for the left and right angles.\nThe left angle and right angle are both positive angles (eg, \"45, 45\" will give a 90 degree arc).\nYou must specify at least one team for which this place is bad, but can give several.\nThe allowed teams are 'axis', 'allies', and 'neutral'.\n" );
		return;
	}

	if ( *Scr_GetString( 0 ) ) {
		name = Scr_GetConstString( 0 );
	} else {
		name = 0;
	}

	duration = Q_rint( Scr_GetFloat( 1 ) * 1000 );
	Scr_GetVector( 2, parms.origin );
	parms.radius = Scr_GetFloat( 3 );
	parms.halfheight = Scr_GetFloat( 4 ) * 0.5f;
	Scr_GetVector( 5, dir );
	yaw = vectoyaw( dir );

	parms.angle0 = yaw - Scr_GetFloat( 6 );
	if ( parms.angle0 > yaw ) {
		Scr_Error( "left angle < 0 in badplace_arc\n" );
	}

	parms.angle1 = yaw + Scr_GetFloat( 7 );
	if ( parms.angle1 < yaw ) {
		Scr_Error( "right angle < 0 in badplace_arc\n" );
	}

	if ( parms.angle1 - parms.angle0 >= 360 ) {
		parms.angle0 = 0;
		parms.angle1 = 360;
	} else {
		parms.angle0 = AngleNormalize360Accurate( parms.angle0 );
		parms.angle1 = AngleNormalize360Accurate( parms.angle1 );
	}

	Path_MakeArcBadPlace( name, duration, Scr_GetTeamFlags( 8, "badplace_arc" ), &parms );
}

void Scr_Prof_Begin( void ) {
}

void Scr_Prof_End( void ) {
}

/*
=============
GScr_GetNumParts

Returns the number of bones in a model.
=============
*/
void GScr_GetNumParts( void ) {
	XModel      *model;

	model = trap_XModelGet( Scr_GetString( 0 ) );
	Scr_AddInt( trap_XModelNumBones( model ) );
}

/*
=============
GScr_GetPartName

Returns the name of one bone in a model.
=============
*/
void GScr_GetPartName( void ) {
	XModel      *model;
	unsigned int index;
	unsigned int numBones;
	unsigned short name;

	model = trap_XModelGet( Scr_GetString( 0 ) );
	index = Scr_GetInt( 1 );

	numBones = trap_XModelNumBones( model );
	if ( index >= numBones ) {
		Scr_ParamError( 1, va( "index out of range (0 - %d)", numBones - 1 ) );
	}

	name = trap_XModelGetBoneNames( model )[index];
	if ( !name ) {
		Scr_ParamError( 0, "bad model" );
	}

	Scr_AddConstString( name );
}

/*
=============
GScr_GetEntAnimTree

The anim tree of an entity a script anim method was called on.
=============
*/
XAnimTree *GScr_GetEntAnimTree( gentity_t *ent ) {
	XAnimTree *tree;

	tree = G_GetEntAnimTree( ent );
	if ( !tree ) {
		Scr_Error( va( "entity of type '%s', classname '%s', origin (%f, %f, %f) does not have an animation tree",
					   G_GetEntityTypeName( ent ), SL_ConvertToString( ent->classname ),
					   ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2] ) );
	}

	return tree;
}

/*
=============
ScrCmd_animscriptedInternal

entity animscripted( notifyname, origin, angles, anim [, mode [, root]] )

An actor runs the scripted animscript (unless called from it), anything else
plays the animation directly.
=============
*/
void ScrCmd_animscriptedInternal( unsigned int entnum, qboolean bDelayed ) {
	gentity_t       *ent;
	actor_t         *actor;
	XAnimTree       *tree;
	scr_anim_t anim;
	scr_anim_t root;
	unsigned short mode;
	unsigned short notifyName;
	vec3_t origin;
	vec3_t angles;
	const char      *targetname;

	ent = GetEntity( entnum );
	tree = GScr_GetEntAnimTree( ent );

	root.tree = 0;
	root.index = 0;
	mode = 0;

	if ( Scr_GetNumParam() > 4 ) {
		mode = Scr_GetConstString( 4 );
		if ( mode != scr_const.normal && mode != scr_const.deathplant ) {
			Scr_Error( va( "Illegal mode %s for animScripted. Valid modes are normal and deathplant",
						   SL_ConvertToString( mode ) ) );
		}

		if ( Scr_GetNumParam() > 5 ) {
			root = Scr_GetAnim( 5, tree );
		}
	}

	anim = Scr_GetAnim( 3, tree );
	Scr_GetVector( 2, angles );
	Scr_GetVector( 1, origin );
	notifyName = Scr_GetConstString( 0 );

	actor = ent->actor;
	if ( actor && ent->health <= 0 ) {
		if ( ent->targetname ) {
			targetname = SL_ConvertToString( ent->targetname );
		} else {
			targetname = "<undefined>";
		}
		Scr_Error( va( "tried to play a scripted animation on a dead AI; entity %i team %s origin %g %g %g targetname %s classname %s\n",
					   ent->s.number, Sentient_NameForTeam( ent->sentient->eTeam ),
					   ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2],
					   targetname, SL_ConvertToString( ent->classname ) ) );
	}

	if ( actor && bDelayed ) {
		Actor_PushState( actor, AIS_SCRIPTEDANIM );

		if ( ent->scripted && ent->scripted->anim.index ) {
			trap_XAnimSetCompleteGoalWeight( tree, ent->scripted->anim, 1.0f, 0.2f, 1.0f, 0, 0 );
		}

		if ( !root.tree ) {
			Scr_AddUndefined();
		} else {
			Scr_AddAnim( root );
		}

		if ( !mode ) {
			Scr_AddUndefined();
		} else {
			Scr_AddConstString( mode );
		}

		Scr_AddAnim( anim );
		Scr_AddVector( angles );
		Scr_AddVector( origin );
		Scr_AddConstString( notifyName );
		Scr_FreeThread( Scr_ExecEntThread( ent, g_scriptedInitFunc, 6 ) );
	} else {
		if ( !root.tree ) {
			root = trap_XAnimGetRoot( tree );
		}

		G_Animscripted( ent, origin, angles, anim, root, notifyName, mode == scr_const.deathplant );
	}

	if ( !actor || bDelayed ) {
		tagInfo_t *tagInfo;

		tagInfo = ent->tagInfo;
		if ( tagInfo ) {
			vec3_t parentAxis[4];

			G_CalcTagParentAxis( ent, parentAxis );
			MatrixInverseOrthogonal43( parentAxis[0], tagInfo->parentInvAxis[0] );
		}
	}
}

void ScrCmd_stopanimscripted( unsigned int entnum ) {
	gentity_t       *ent;
	actor_t         *actor;
	animscripted_t  *scripted;

	ent = GetEntity( entnum );

	actor = ent->actor;
	if ( actor && actor->eSimulatedState[actor->simulatedStateLevel] == AIS_SCRIPTEDANIM ) {
		Actor_PopState( actor );
	}

	scripted = ent->scripted;
	if ( !scripted ) {
		return;
	}

	if ( scripted->anim.index ) {
		XAnimTree *tree;

		tree = GScr_GetEntAnimTree( ent );
		trap_XAnimSetCompleteGoalWeight( tree, scripted->anim, 1.0f, 0.2f, 1.0f, 0, 0 );
	}

	MT_Free( scripted, sizeof( *scripted ) );
	ent->scripted = NULL;
}

void ScrCmd_animscripted( unsigned int entnum ) {
	if ( Scr_GetNumParam() > 6 ) {
		Scr_Error( "too many parameters" );
	}

	ScrCmd_animscriptedInternal( entnum, qtrue );
}

void GScr_ClearAnim( unsigned int entnum ) {
	XAnimTree *tree;

	tree = GScr_GetEntAnimTree( GetEntity( entnum ) );
	trap_XAnimClearTreeGoalWeights( tree, Scr_GetAnim( 0, tree ), Scr_GetFloat( 1 ) );
}

/*
=============
GScr_SetAnimKnobInternal

entity setAnimKnob( anim [, weight [, goalTime [, rate]]] )
=============
*/
static void GScr_SetAnimKnobInternal( unsigned int entnum, int bRestart ) {
	gentity_t *ent;
	XAnimTree *tree;
	scr_anim_t anim;
	float rate;
	float goalTime;
	float weight;

	ent = GetEntity( entnum );

	rate = 1.0f;
	goalTime = 0.2f;
	weight = 1.0f;

	tree = GScr_GetEntAnimTree( ent );

	switch ( Scr_GetNumParam() ) {
	default:
		Scr_Error( "too many parameters" );
	case 4:
		rate = Scr_GetFloat( 3 );
		if ( rate < 0 ) {
			Scr_ParamError( 3, "must set nonnegative rate" );
		}
	case 3:
		goalTime = Scr_GetFloat( 2 );
		if ( goalTime < 0 ) {
			Scr_ParamError( 2, "must set nonnegative goal time" );
		}
	case 2:
		weight = Scr_GetFloat( 1 );
		if ( weight < 0 ) {
			Scr_ParamError( 1, "must set nonnegative weight" );
		}
	case 1:
		break;
	}

	anim = Scr_GetAnim( 0, tree );
	trap_XAnimSetCompleteGoalWeightKnob( tree, anim.index, weight, goalTime, rate, 0, bRestart );
}

void GScr_SetAnimKnob( unsigned int entnum ) {
	GScr_SetAnimKnobInternal( entnum, 0 );
}

void GScr_SetAnimKnobRestart( unsigned int entnum ) {
	GScr_SetAnimKnobInternal( entnum, 1 );
}

/*
=============
GScr_SetAnimKnobAllInternal

entity setAnimKnobAll( anim, root [, weight [, goalTime [, rate]]] )
=============
*/
static void GScr_SetAnimKnobAllInternal( unsigned int entnum, int bRestart ) {
	gentity_t *ent;
	XAnimTree *tree;
	scr_anim_t anim;
	scr_anim_t root;
	float rate;
	float goalTime;
	float weight;

	ent = GetEntity( entnum );

	rate = 1.0f;
	goalTime = 0.2f;
	weight = 1.0f;

	tree = GScr_GetEntAnimTree( ent );

	switch ( Scr_GetNumParam() ) {
	default:
		Scr_Error( "incorrect number of parameters" );
	case 5:
		rate = Scr_GetFloat( 4 );
		if ( rate < 0 ) {
			Scr_ParamError( 4, "must set nonnegative rate" );
		}
	case 4:
		goalTime = Scr_GetFloat( 3 );
		if ( goalTime < 0 ) {
			Scr_ParamError( 3, "must set nonnegative goal time" );
		}
	case 3:
		weight = Scr_GetFloat( 2 );
		if ( weight < 0 ) {
			Scr_ParamError( 2, "must set nonnegative weight" );
		}
	case 2:
		break;
	}

	root = Scr_GetAnim( 1, tree );
	anim = Scr_GetAnim( 0, tree );

	if ( root.tree != anim.tree ) {
		Scr_Error( "root anim is not in the same anim tree" );
	}

	if ( root.index == anim.index ) {
		Scr_Error( "root anim is not an ancestor of the anim" );
	}

	if ( trap_XAnimSetCompleteGoalWeightKnobAll( tree, anim, root, weight, goalTime, rate, 0, bRestart ) ) {
		Scr_Error( "root anim is not an ancestor of the anim" );
	}
}

void GScr_SetAnimKnobAll( unsigned int entnum ) {
	GScr_SetAnimKnobAllInternal( entnum, 0 );
}

void GScr_SetAnimKnobAllRestart( unsigned int entnum ) {
	GScr_SetAnimKnobAllInternal( entnum, 1 );
}

/*
=============
GScr_SetAnimInternal

entity setAnim( anim [, weight [, goalTime [, rate]]] )
=============
*/
static void GScr_SetAnimInternal( unsigned int entnum, int bRestart ) {
	gentity_t *ent;
	XAnimTree *tree;
	scr_anim_t anim;
	float rate;
	float goalTime;
	float weight;

	ent = GetEntity( entnum );

	rate = 1.0f;
	goalTime = 0.2f;
	weight = 1.0f;

	tree = GScr_GetEntAnimTree( ent );

	switch ( Scr_GetNumParam() ) {
	default:
		Scr_Error( "too many parameters" );
	case 4:
		rate = Scr_GetFloat( 3 );
		if ( rate < 0 ) {
			Scr_ParamError( 3, "must set nonnegative rate" );
		}
	case 3:
		goalTime = Scr_GetFloat( 2 );
		if ( goalTime < 0 ) {
			Scr_ParamError( 2, "must set nonnegative goal time" );
		}
	case 2:
		weight = Scr_GetFloat( 1 );
		if ( weight < 0 ) {
			Scr_ParamError( 1, "must set nonnegative weight" );
		}
	case 1:
		break;
	}

	anim = Scr_GetAnim( 0, tree );
	trap_XAnimSetCompleteGoalWeight( tree, anim, weight, goalTime, rate, 0, bRestart );
}

void GScr_SetAnim( unsigned int entnum ) {
	GScr_SetAnimInternal( entnum, 0 );
}

void GScr_SetAnimRestart( unsigned int entnum ) {
	GScr_SetAnimInternal( entnum, 1 );
}

void GScr_GetAnimTime( unsigned int entnum ) {
	XAnimTree *tree;
	scr_anim_t anim;

	tree = GScr_GetEntAnimTree( GetEntity( entnum ) );
	anim = Scr_GetAnim( 0, tree );

	if ( !trap_XAnimHasTime( anim ) ) {
		Scr_ParamError( 0, "blended nonsynchronized animation has no concept of time" );
	}

	Scr_AddFloat( trap_XAnimGetTime( tree, anim ) );
}

/*
=============
GScr_SetFlaggedAnimKnobInternal

entity setFlaggedAnimKnob( notifyname, anim [, weight [, goalTime [, rate]]] )
=============
*/
static void GScr_SetFlaggedAnimKnobInternal( unsigned int entnum, int bRestart ) {
	gentity_t *ent;
	XAnimTree *tree;
	scr_anim_t anim;
	unsigned short notifyName;
	float rate;
	float goalTime;
	float weight;

	ent = GetEntity( entnum );

	rate = 1.0f;
	goalTime = 0.2f;
	weight = 1.0f;

	tree = GScr_GetEntAnimTree( ent );

	switch ( Scr_GetNumParam() ) {
	default:
		Scr_Error( "too many parameters" );
	case 5:
		rate = Scr_GetFloat( 4 );
		if ( rate < 0 ) {
			Scr_ParamError( 4, "must set nonnegative rate" );
		}
	case 4:
		goalTime = Scr_GetFloat( 3 );
		if ( goalTime < 0 ) {
			Scr_ParamError( 3, "must set nonnegative goal time" );
		}
	case 3:
		weight = Scr_GetFloat( 2 );
		if ( weight <= 0 ) {
			Scr_ParamError( 2, "must set positive weight" );
		}
	case 2:
		break;
	}

	anim = Scr_GetAnim( 1, tree );
	notifyName = Scr_GetConstString( 0 );

	if ( !trap_XAnimHasTime( anim ) ) {
		Scr_ParamError( 1, "blended nonsynchronized animation has no concept of time" );
	}

	trap_XAnimSetCompleteGoalWeightKnob( tree, anim.index, weight, goalTime, rate, notifyName, bRestart );
}

void GScr_SetFlaggedAnimKnob( unsigned int entnum ) {
	GScr_SetFlaggedAnimKnobInternal( entnum, 0 );
}

void GScr_SetFlaggedAnimKnobRestart( unsigned int entnum ) {
	GScr_SetFlaggedAnimKnobInternal( entnum, 1 );
}

/*
=============
GScr_SetFlaggedAnimKnobAllInternal

entity setFlaggedAnimKnobAll( notifyname, anim, root [, weight [, goalTime [, rate]]] )
=============
*/
static void GScr_SetFlaggedAnimKnobAllInternal( unsigned int entnum, int bRestart ) {
	gentity_t *ent;
	XAnimTree *tree;
	scr_anim_t anim;
	scr_anim_t root;
	unsigned short notifyName;
	float rate;
	float goalTime;
	float weight;
	int result;

	ent = GetEntity( entnum );

	rate = 1.0f;
	goalTime = 0.2f;
	weight = 1.0f;

	tree = GScr_GetEntAnimTree( ent );

	switch ( Scr_GetNumParam() ) {
	default:
		Scr_Error( "incorrect number of parameters" );
	case 6:
		rate = Scr_GetFloat( 5 );
		if ( rate < 0 ) {
			Scr_ParamError( 5, "must set nonnegative rate" );
		}
	case 5:
		goalTime = Scr_GetFloat( 4 );
		if ( goalTime < 0 ) {
			Scr_ParamError( 4, "must set nonnegative goal time" );
		}
	case 4:
		weight = Scr_GetFloat( 3 );
		if ( weight <= 0 ) {
			Scr_ParamError( 3, "must set positive weight" );
		}
	case 3:
		break;
	}

	root = Scr_GetAnim( 2, tree );
	anim = Scr_GetAnim( 1, tree );
	notifyName = Scr_GetConstString( 0 );

	if ( !trap_XAnimHasTime( anim ) ) {
		Scr_ParamError( 1, "blended nonsynchronized animation has no concept of time" );
	}

	if ( root.tree != anim.tree ) {
		Scr_Error( "root anim is not in the same anim tree" );
	}

	if ( root.index == anim.index ) {
		Scr_Error( "root anim is not an ancestor of the anim" );
	}

	result = trap_XAnimSetCompleteGoalWeightKnobAll( tree, anim, root, weight, goalTime, rate, notifyName, bRestart );
	if ( result ) {
		if ( result == 1 ) {
			Scr_Error( "root anim is not an ancestor of the anim" );
		}
		Scr_Error( "cannot flag anim since it has 0 effective goal weight" );
	}
}

void GScr_SetFlaggedAnimKnobAll( unsigned int entnum ) {
	GScr_SetFlaggedAnimKnobAllInternal( entnum, 0 );
}

void GScr_SetFlaggedAnimKnobAllRestart( unsigned int entnum ) {
	GScr_SetFlaggedAnimKnobAllInternal( entnum, 1 );
}

/*
=============
GScr_SetFlaggedAnimInternal

entity setFlaggedAnim( notifyname, anim [, weight [, goalTime [, rate]]] )
=============
*/
static void GScr_SetFlaggedAnimInternal( unsigned int entnum, int bRestart ) {
	gentity_t *ent;
	XAnimTree *tree;
	scr_anim_t anim;
	unsigned short notifyName;
	float rate;
	float goalTime;
	float weight;

	ent = GetEntity( entnum );

	rate = 1.0f;
	goalTime = 0.2f;
	weight = 1.0f;

	tree = GScr_GetEntAnimTree( ent );

	switch ( Scr_GetNumParam() ) {
	default:
		Scr_Error( "too many parameters" );
	case 5:
		rate = Scr_GetFloat( 4 );
		if ( rate < 0 ) {
			Scr_ParamError( 4, "must set nonnegative rate" );
		}
	case 4:
		goalTime = Scr_GetFloat( 3 );
		if ( goalTime < 0 ) {
			Scr_ParamError( 3, "must set nonnegative goal time" );
		}
	case 3:
		weight = Scr_GetFloat( 2 );
		if ( weight <= 0 ) {
			Scr_ParamError( 2, "must set positive weight" );
		}
	case 2:
		break;
	}

	anim = Scr_GetAnim( 1, tree );
	notifyName = Scr_GetConstString( 0 );

	if ( !trap_XAnimHasTime( anim ) ) {
		Scr_ParamError( 1, "blended nonsynchronized animation has no concept of time" );
	}

	trap_XAnimSetCompleteGoalWeight( tree, anim, weight, goalTime, rate, notifyName, bRestart );
}

void GScr_SetFlaggedAnim( unsigned int entnum ) {
	GScr_SetFlaggedAnimInternal( entnum, 0 );
}

void GScr_SetFlaggedAnimRestart( unsigned int entnum ) {
	GScr_SetFlaggedAnimInternal( entnum, 1 );
}

/*
=============
G_SetAnimTree

Gives the entity a small anim tree over the given animations, or takes its
tree away when there is none.  The old tree is freed at the end of the frame.
=============
*/
static void G_SetAnimTree( gentity_t *ent, scr_animtree_t *pAnimTree ) {
	XAnimTree *tree;

	tree = ent->pAnimTree;

	if ( pAnimTree ) {
		if ( tree && trap_XAnimGetAnims( tree ) == pAnimTree->anims ) {
			return;
		}
		ent->pAnimTree = trap_XAnimCreateSmallTree( pAnimTree->anims );
	} else {
		if ( !tree ) {
			return;
		}
		ent->pAnimTree = NULL;
	}

	G_DObjUpdate( ent );

	if ( tree ) {
		G_DelayFreeAnimTree( tree );
	}
}

void GScr_UseAnimTree( unsigned int entnum ) {
	gentity_t       *ent;
	scr_animtree_t animTree;

	ent = GetEntity( entnum );
	animTree.anims = (XAnim *)Scr_GetAnimTree( 0 );

	if ( G_GetEntAnimTree( ent ) != ent->pAnimTree ) {
		Scr_Error( va( "cannot change the animtree of classname '%s'", SL_ConvertToString( ent->classname ) ) );
	}

	if ( trap_XAnimGetAnimTreeSize( animTree.anims ) > 32 ) {
		Scr_ParamError( 0, "Cannot dynamically use an anim tree of size greater than 32" );
	}

	G_SetAnimTree( ent, &animTree );
}

void GScr_StopUseAnimTree( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );

	if ( G_GetEntAnimTree( ent ) != ent->pAnimTree ) {
		Scr_Error( va( "cannot change the animtree of classname '%s'", SL_ConvertToString( ent->classname ) ) );
	}

	G_SetAnimTree( ent, NULL );
}

void GScr_DumpAnims( unsigned int entnum ) {
	trap_DObjDisplayAnim( GetEntity( entnum ) );
}

/*
=============
GScr_ShellShock

Applies a precached shellshock to a player for the given seconds.
=============
*/
void GScr_ShellShock( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *name;
	int index;
	int duration;
	char cs[MAX_STRING_CHARS];

	ent = GetPlayerEntity( entnum );

	if ( Scr_GetNumParam() != 2 ) {
		Scr_Error( "USAGE: <player> shellshock(<shellshockname>, <duration>)\n" );
	}

	name = Scr_GetString( 0 );

	for ( index = 1; index < CS_SHELLSHOCKS_COUNT; index++ ) {
		trap_GetConfigstring( CS_SHELLSHOCKS + index, cs, sizeof( cs ) );
		if ( !_stricmp( cs, name ) ) {
			duration = Q_ftol( Scr_GetFloat( 1 ) * 1000.0f );
			if ( duration < 0 || duration > 60000 ) {
				Scr_ParamError( 1, va( "duration %g should be >= 0 and <= 60", duration * 0.001f ) );
			}

			ent->client->ps.shellshockIndex = index;
			ent->client->ps.shellshockTime = level.time;
			ent->client->ps.shellshockDuration = duration;
			return;
		}
	}

	Scr_Error( va( "shellshock '%s' was not precached\n", name ) );
}

/*
=============
GScr_StopShellShock

Ends a player's shellshock.
=============
*/
void GScr_StopShellShock( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetPlayerEntity( entnum );

	if ( Scr_GetNumParam() ) {
		Scr_Error( "USAGE: <player> stopshellshock()\n" );
	}

	ent->client->ps.shellshockIndex = 0;
	ent->client->ps.shellshockTime = 0;
	ent->client->ps.shellshockDuration = 0;
}

/*
=============
GScr_ViewKick

viewkick( force, source )

Kicks a player's view as if hit from source.
=============
*/
void GScr_ViewKick( unsigned int entnum ) {
	gentity_t   *ent;
	vec3_t source;

	ent = GetPlayerEntity( entnum );

	if ( Scr_GetNumParam() != 2 ) {
		Scr_Error( "USAGE: <player> viewkick <force 0-127> <source position>\n" );
	}

	ent->client->damage_blood = ( ent->maxHealth * Scr_GetInt( 0 ) + 50 ) / 100;
	if ( ent->client->damage_blood < 0 ) {
		Scr_Error( va( "viewkick: damage %g < 0\n", Scr_GetFloat( 0 ) ) );
	}

	Scr_GetVector( 1, source );
	VectorSubtract( ent->client->ps.origin, source, ent->client->damage_from );
}

void GScr_GetEntnum( unsigned int entnum ) {
	Scr_AddInt( entnum );
}

void GScr_LockLightVis( unsigned int entnum ) {
	GetEntity( entnum )->s.eFlags |= EF_LOCK_LIGHT_VIS;
}

void GScr_UnlockLightVis( unsigned int entnum ) {
	GetEntity( entnum )->s.eFlags &= ~EF_LOCK_LIGHT_VIS;
}

/*
=============
GScr_Launch

entity launch( initialVelocity ): throws the entity under gravity.
=============
*/
void GScr_Launch( unsigned int entnum ) {
	gentity_t   *ent;
	vec3_t velocity;

	if ( Scr_GetNumParam() != 1 ) {
		Scr_Error( "USAGE: entity launch initialVelocity \n" );
	}

	ent = GetEntity( entnum );
	Scr_GetVector( 0, velocity );

	ent->s.pos.trTime = level.time;
	ent->s.pos.trType = TR_GRAVITY;
	VectorCopy( velocity, ent->s.pos.trDelta );
	ent->physicsObject = qtrue;
}

/*
=============
GScr_SetSoundBlend

sound_blend setSoundBlend( alias0, alias1, lerp )
=============
*/
void GScr_SetSoundBlend( unsigned int entnum ) {
	gentity_t   *ent;
	int alias0;
	int alias1;
	float lerp;

	ent = GetEntity( entnum );

	if ( ent->s.eType != ET_SOUND_BLEND ) {
		Scr_Error( "Entity is not a sound_blend\n" );
	}

	alias0 = G_SoundAliasIndex( Scr_GetString( 0 ) );
	alias1 = G_SoundAliasIndex( Scr_GetString( 1 ) );
	lerp = Scr_GetFloat( 2 );

	if ( lerp < 0 || lerp > 1 ) {
		Scr_Error( "Lerp must be between 0.0f and 1.0f\n" );
	}

	G_SetSoundBlend( ent, alias0, alias1, lerp );
}

/*
=============
GScr_LocalToWorldCoords

Transforms a point from the entity's local space into world space.
=============
*/
void GScr_LocalToWorldCoords( unsigned int entnum ) {
	gentity_t   *ent;
	vec3_t local;
	vec3_t world;
	vec3_t right;
	vec3_t axis[3];     /* forward, left, up */

	ent = GetEntity( entnum );

	Scr_GetVector( 0, local );
	AngleVectors( ent->r.currentAngles, axis[0], right, axis[2] );

	VectorSubtract( vec3_origin, right, axis[1] );

	world[0] = axis[1][0] * local[1] + local[0] * axis[0][0] + local[2] * axis[2][0];
	world[1] = axis[1][1] * local[1] + local[0] * axis[0][1] + local[2] * axis[2][1];
	world[2] = axis[1][2] * local[1] + local[0] * axis[0][2] + local[2] * axis[2][2];

	_VectorAdd( world, ent->r.currentOrigin, world );

	Scr_AddVector( world );
}

void GScr_GetEntityNumber( unsigned int entnum ) {
	Scr_AddInt( entnum );
}

/*
=============
GScr_EnableGrenadeTouchDamage

Lets a grenade touching a trigger_damage set it off.
=============
*/
void GScr_EnableGrenadeTouchDamage( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );
	if ( ent->classname != scr_const.trigger_damage ) {
		Scr_Error( "Currently on supported on damage triggers" );
	}
	ent->flags |= FL_GRENADE_TOUCH_DAMAGE;
}

/*
=============
GScr_DisableGrenadeTouchDamage

Stops grenades touching a trigger_damage from setting it off.
=============
*/
void GScr_DisableGrenadeTouchDamage( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );
	if ( ent->classname != scr_const.trigger_damage ) {
		Scr_Error( "Currently on supported on damage triggers" );
	}
	ent->flags &= ~FL_GRENADE_TOUCH_DAMAGE;
}

/*
=============
GScr_EnableGrenadeBounce

Lets grenades bounce off the entity.
=============
*/
void GScr_EnableGrenadeBounce( unsigned int entnum ) {
	GetEntity( entnum )->flags &= ~FL_NO_GRENADE_BOUNCE;
}

/*
=============
GScr_DisableGrenadeBounce

Stops grenades from bouncing off the entity.
=============
*/
void GScr_DisableGrenadeBounce( unsigned int entnum ) {
	GetEntity( entnum )->flags |= FL_NO_GRENADE_BOUNCE;
}

/*
=============
GScr_MakeFakeAI

script_model makeFakeAI(): gives the model an actor's box so it can be shot
like one.
=============
*/
void GScr_MakeFakeAI( unsigned int entnum ) {
	gentity_t *ent;

	ent = GetEntity( entnum );

	if ( ent->s.eType != ET_SCRIPTMOVER || !( ent->flags & FL_SUPPORTS_ANIMSCRIPTED ) ) {
		Scr_Error( "makeFakeAI must be applied to a script_model" );
	}

	ent->r.svFlags &= ~( SVF_USE_CLIP_BOUNDS | SVF_USE_MODEL_BOUNDS );
	ent->s.eFlags |= EF_CAPSULE;
	VectorCopy( actorMins, ent->r.mins );
	VectorCopy( actorMaxs, ent->r.maxs );
	ent->r.contents |= CONTENTS_FAKEACTOR;

	trap_LinkEntity( ent );
}

void GScr_SetSpawnerTeam( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *team;

	ent = GetEntity( entnum );

	if ( ent->s.eType != ET_ACTOR_SPAWNER ) {
		Scr_Error( "setspawnerteam can only be applied to AI spawners" );
	}

	team = Scr_GetString( 0 );

	if ( !_stricmp( team, "axis" ) ) {
		ent->key = TEAM_AXIS;
	} else if ( !_stricmp( team, "allies" ) ) {
		ent->key = TEAM_ALLIES;
	} else if ( !_stricmp( team, "neutral" ) ) {
		ent->key = TEAM_NEUTRAL;
	} else {
		Scr_ParamError( 0, va( "unknown team '%s', should be axis, allies, or neutral", team ) );
	}
}

/*
=============
GScr_PrecacheMenu

Adds a menu to the CS_MENUS configstrings.
=============
*/
void GScr_PrecacheMenu( void ) {
	const char  *name;
	char cs[MAX_STRING_CHARS];
	int i;

	if ( !level.initializing ) {
		Scr_Error( "precacheMenu must be called before any wait statements in the level script\n" );
	}

	name = Scr_GetString( 0 );

	for ( i = 0; i < CS_MENUS_COUNT; i++ ) {
		trap_GetConfigstring( CS_MENUS + i, cs, sizeof( cs ) );
		if ( !Q_stricmp( cs, name ) ) {
			Com_DPrintf( "Script tried to precache the menu '%s' more than once\n", name );
			return;
		}
	}

	for ( i = 0; i < CS_MENUS_COUNT; i++ ) {
		trap_GetConfigstring( CS_MENUS + i, cs, sizeof( cs ) );
		if ( !cs[0] ) {
			break;
		}
	}

	if ( i == CS_MENUS_COUNT ) {
		Scr_Error( va( "Too many menus precached. Max allowed menus is %i", CS_MENUS_COUNT ) );
	}

	trap_SetConfigstring( CS_MENUS + i, name );
}

/*
=============
GScr_GetScriptMenuIndex

Returns a precached menu's index; an unknown menu is a script error.
=============
*/
int GScr_GetScriptMenuIndex( const char *name ) {
	char cs[MAX_STRING_CHARS];
	int i;

	for ( i = 0; i < CS_MENUS_COUNT; i++ ) {
		trap_GetConfigstring( CS_MENUS + i, cs, sizeof( cs ) );
		if ( !Q_stricmp( cs, name ) ) {
			return i;
		}
	}

	Scr_Error( va( "Menu '%s' was not precached\n", name ) );
	return 0;
}

/*
==============================================================================

BUILTIN FUNCTIONS AND METHODS

==============================================================================
*/

typedef struct {
	const char      *actionString;
	BuiltinFunction actionFunc;
	int type;
} BuiltinFunctionDef;

void Scr_Import_AddStruct( void );
void Scr_Import_ResetTimeout( void );

static BuiltinFunctionDef functions[] = {
	{ "print",                           print,                               1 },
	{ "println",                         println,                             1 },
	{ "iprintln",                        iprintln,                            0 },
	{ "iprintlnbold",                    iprintlnbold,                        0 },
	{ "print3d",                         GScr_print3d,                        0 },
	{ "line",                            GScr_line,                           0 },
	{ "getent",                          Scr_GetEnt,                          0 },
	{ "getentarray",                     Scr_GetEntArray,                     0 },
	{ "getnode",                         Scr_GetNode,                         0 },
	{ "getnodearray",                    Scr_GetNodeArray,                    0 },
	{ "getallnodes",                     Scr_GetAllNodes,                     0 },
	{ "getvehiclenode",                  GScr_GetVehicleNode,                 0 },
	{ "getvehiclenodearray",             GScr_GetVehicleNodeArray,            0 },
	{ "getallvehiclenodes",              GScr_GetAllVehicleNodes,             0 },
	{ "getnumvehicles",                  GScr_GetNumVehicles,                 0 },
	{ "precachevehicle",                 GScr_PrecacheVehicle,                0 },
	{ "precacheturret",                  GScr_PrecacheTurret,                 0 },
	{ "spawn",                           GScr_Spawn,                          0 },
	{ "spawnvehicle",                    GScr_SpawnVehicle,                   0 },
	{ "spawnturret",                     GScr_SpawnTurret,                    0 },
	{ "spawnstruct",                     Scr_Import_AddStruct,                0 },
	{ "assert",                          GScr_Assert,                         1 },
	{ "isdefined",                       GScr_IsDefined,                      0 },
	{ "isalive",                         GScr_IsAlive,                        0 },
	{ "isplayer",                        GScr_IsPlayer,                       0 },
	{ "isai",                            GScr_IsAI,                           0 },
	{ "issentient",                      GScr_IsSentient,                     0 },
	{ "getcvar",                         GScr_GetCvar,                        0 },
	{ "getcvarint",                      GScr_GetCvarInt,                     0 },
	{ "getcvarfloat",                    GScr_GetCvarFloat,                   0 },
	{ "setcvar",                         GScr_SetCvar,                        0 },
	{ "gettime",                         GScr_GetTime,                        0 },
	{ "getdifficulty",                   GScr_GetDifficulty,                  0 },
	{ "getentbynum",                     Scr_GetEntByNum,                     0 },
	{ "getaiarray",                      Scr_GetAIArray,                      0 },
	{ "getspawnerarray",                 Scr_GetSpawnerArray,                 0 },
	{ "getspawnerteamarray",             Scr_GetSpawnerTeamArray,             0 },
	{ "getweaponmodel",                  Scr_GetWeaponModel,                  0 },
	{ "getweaponclassname",              Scr_GetWeaponClassname,              0 },
	{ "getanimlength",                   GScr_GetAnimLength,                  0 },
	{ "animhasnotetrack",                GScr_AnimHasNotetrack,               0 },
	{ "getbrushmodelcenter",             GScr_GetBrushModelCenter,            0 },
	{ "getkeybinding",                   GScr_GetKeyBinding,                  0 },
	{ "objective_add",                   Scr_Objective_Add,                   0 },
	{ "objective_delete",                Scr_Objective_Delete,                0 },
	{ "objective_state",                 Scr_Objective_State,                 0 },
	{ "objective_string",                Scr_Objective_String,                0 },
	{ "objective_string_nomessage",      Scr_Objective_String_NoMessage,      0 },
	{ "objective_position",              Scr_Objective_Position,              0 },
	{ "objective_current",               Scr_Objective_Current,               0 },
	{ "objective_ring",                  Scr_Objective_Ring,                  0 },
	{ "bullettrace",                     Scr_BulletTrace,                     0 },
	{ "getstartorigin",                  GScr_GetStartOrigin,                 0 },
	{ "getstartangles",                  GScr_GetStartAngles,                 0 },
	{ "getcycleoriginoffset",            GScr_GetCycleOriginOffset,           0 },
	{ "getmovedelta",                    GScr_GetMoveDelta,                   0 },
	{ "getangledelta",                   GScr_GetAngleDelta,                  0 },
	{ "randomint",                       Scr_RandomInt,                       0 },
	{ "randomfloat",                     Scr_RandomFloat,                     0 },
	{ "randomintrange",                  Scr_RandomIntRange,                  0 },
	{ "randomfloatrange",                Scr_RandomFloatRange,                0 },
	{ "sin",                             GScr_sin,                            0 },
	{ "cos",                             GScr_cos,                            0 },
	{ "tan",                             GScr_tan,                            0 },
	{ "asin",                            GScr_asin,                           0 },
	{ "acos",                            GScr_acos,                           0 },
	{ "atan",                            GScr_atan,                           0 },
	{ "distance",                        Scr_Distance,                        0 },
	{ "distancesquared",                 Scr_DistanceSquared,                 0 },
	{ "length",                          Scr_Length,                          0 },
	{ "lengthsquared",                   Scr_LengthSquared,                   0 },
	{ "closer",                          Scr_Closer,                          0 },
	{ "vectordot",                       Scr_VectorDot,                       0 },
	{ "vectornormalize",                 Scr_VectorNormalize,                 0 },
	{ "vectortoangles",                  Scr_VectorToAngles,                  0 },
	{ "anglestoup",                      Scr_AnglesToUp,                      0 },
	{ "anglestoright",                   Scr_AnglesToRight,                   0 },
	{ "anglestoforward",                 Scr_AnglesToForward,                 0 },
	{ "musicplay",                       Scr_MusicPlay,                       0 },
	{ "musicstop",                       Scr_MusicStop,                       0 },
	{ "soundfade",                       Scr_SoundFade,                       0 },
	{ "ambientplay",                     Scr_AmbientPlay,                     0 },
	{ "ambientstop",                     Scr_AmbientStop,                     0 },
	{ "precachemodel",                   Scr_PrecacheModel,                   0 },
	{ "precacheshellshock",              Scr_PrecacheShellShock,              0 },
	{ "precacheitem",                    Scr_PrecacheItem,                    0 },
	{ "precacheshader",                  Scr_PrecacheShader,                  0 },
	{ "precachestring",                  Scr_PrecacheString,                  0 },
	{ "precachemenu",                    GScr_PrecacheMenu,                   0 },
	{ "savegame",                        Scr_SaveGame,                        0 },
	{ "loadfx",                          Scr_LoadFX,                          0 },
	{ "playfx",                          Scr_PlayFX,                          0 },
	{ "playfxontag",                     Scr_PlayFXOnTag,                     0 },
	{ "playloopedfx",                    Scr_PlayLoopedFX,                    0 },
	{ "setcullfog",                      Scr_SetLinearFog,                    0 },
	{ "setexpfog",                       Scr_SetExponentialFog,               0 },
	{ "setculldist",                     Scr_SetCullDist,                     0 },
	{ "radiusdamage",                    GScr_RadiusDamage,                   0 },
	{ "setplayerignoreradiusdamage",     GScr_SetPlayerIgnoreRadiusDamage,    0 },
	{ "changelevel",                     GScr_ChangeLevel,                    0 },
	{ "missionsuccess",                  GScr_MissionSuccess,                 0 },
	{ "missionfailed",                   GScr_MissionFailed,                  0 },
	{ "cinematic",                       GScr_Cinematic,                      0 },
	{ "earthquake",                      GScr_Earthquake,                     0 },
	{ "drawcompassfriendlies",           GScr_DrawCompassFriendlies,          0 },
	{ "bullettracer",                    Scr_BulletTracer,                    0 },
	{ "magicbullet",                     Scr_MagicBullet,                     0 },
	{ "prof_begin",                      Scr_Prof_Begin,                      0 },
	{ "prof_end",                        Scr_Prof_End,                        0 },
	{ "getnumparts",                     GScr_GetNumParts,                    0 },
	{ "getpartname",                     GScr_GetPartName,                    0 },
	{ "weaponfiretime",                  GScr_WeaponFireTime,                 0 },
	{ "weaponclipsize",                  GScr_WeaponClipSize,                 0 },
	{ "weaponissemiauto",                GScr_WeaponIsSemiAuto,               0 },
	{ "weaponisboltaction",              GScr_WeaponIsBoltAction,             0 },
	{ "weapontype",                      GScr_WeaponType,                     0 },
	{ "badplace_delete",                 Scr_BadPlace_Delete,                 0 },
	{ "badplace_cylinder",               Scr_BadPlace_Cylinder,               0 },
	{ "badplace_arc",                    Scr_BadPlace_Arc,                    0 },
	{ "newhudelem",                      GScr_NewHudElem,                     0 },
	{ "resettimeout",                    Scr_Import_ResetTimeout,             0 },
};

static const BuiltinMethodDef methods[] = {
	{ "animscripted",                    ScrCmd_animscripted },
	{ "stopanimscripted",                ScrCmd_stopanimscripted },
	{ "attach",                          ScrCmd_attach },
	{ "detach",                          ScrCmd_detach },
	{ "detachall",                       ScrCmd_detachAll },
	{ "getattachsize",                   ScrCmd_GetAttachSize },
	{ "getattachmodelname",              ScrCmd_GetAttachModelName },
	{ "getattachtagname",                ScrCmd_GetAttachTagName },
	{ "linkto",                          ScrCmd_LinkTo },
	{ "playerlinkto",                    ScrCmd_PlayerLinkTo },
	{ "unlink",                          ScrCmd_Unlink },
	{ "enablelinkto",                    ScrCmd_EnableLinkTo },
	{ "dospawn",                         ScrCmd_dospawn },
	{ "stalingradspawn",                 ScrCmd_StalingradSpawn },
	{ "getorigin",                       ScrCmd_GetOrigin },
	{ "geteye",                          ScrCmd_GetEye },
	{ "useby",                           ScrCmd_UseBy },
	{ "istouching",                      ScrCmd_IsTouching },
	{ "lockdoor",                        ScrCmd_LockDoor },
	{ "unlockdoor",                      ScrCmd_UnlockDoor },
	{ "isdoorlocked",                    ScrCmd_IsDoorLocked },
	{ "playsound",                       ScrCmd_PlaySound },
	{ "playloopsound",                   ScrCmd_PlayLoopSound },
	{ "stoploopsound",                   ScrCmd_StopLoopSound },
	{ "iswaitingonsound",                ScrCmd_IsWaitingOnSound },
	{ "delete",                          ScrCmd_Delete },
	{ "setmodel",                        ScrCmd_SetModel },
	{ "getnormalhealth",                 ScrCmd_GetNormalHealth },
	{ "setnormalhealth",                 ScrCmd_SetNormalHealth },
	{ "dodamage",                        ScrCmd_DoDamage },
	{ "show",                            ScrCmd_Show },
	{ "hide",                            ScrCmd_Hide },
	{ "setcontents",                     ScrCmd_SetContents },
	{ "disconnectpaths",                 GScr_DisconnectPaths },
	{ "connectpaths",                    GScr_ConnectPaths },
	{ "startfiring",                     GScr_StartFiring },
	{ "stopfiring",                      GScr_StopFiring },
	{ "shootturret",                     GScr_ShootTurret },
	{ "setmode",                         GScr_SetMode },
	{ "getturretowner",                  GScr_GetTurretOwner },
	{ "settargetentity",                 GScr_SetTargetEntity },
	{ "cleartargetentity",               GScr_ClearTargetEntity },
	{ "setturretteam",                   GScr_SetTurretTeam },
	{ "maketurretusable",                GScr_MakeTurretUsable },
	{ "maketurretunusable",              GScr_MakeTurretUnusable },
	{ "setturretaccuracy",               GScr_SetTurretAccuracy },
	{ "getturrettarget",                 GScr_GetTurretTarget },
	{ "setcursorhint",                   GScr_SetCursorHint },
	{ "sethintstring",                   GScr_SetHintString },
	{ "clearanim",                       GScr_ClearAnim },
	{ "setanimknob",                     GScr_SetAnimKnob },
	{ "setanimknobrestart",              GScr_SetAnimKnobRestart },
	{ "setanimknoball",                  GScr_SetAnimKnobAll },
	{ "setanimknoballrestart",           GScr_SetAnimKnobAllRestart },
	{ "setanim",                         GScr_SetAnim },
	{ "setanimrestart",                  GScr_SetAnimRestart },
	{ "getanimtime",                     GScr_GetAnimTime },
	{ "setflaggedanimknob",              GScr_SetFlaggedAnimKnob },
	{ "setflaggedanimknobrestart",       GScr_SetFlaggedAnimKnobRestart },
	{ "setflaggedanimknoball",           GScr_SetFlaggedAnimKnobAll },
	{ "setflaggedanimknoballrestart",    GScr_SetFlaggedAnimKnobAllRestart },
	{ "setflaggedanim",                  GScr_SetFlaggedAnim },
	{ "setflaggedanimrestart",           GScr_SetFlaggedAnimRestart },
	{ "useanimtree",                     GScr_UseAnimTree },
	{ "stopuseanimtree",                 GScr_StopUseAnimTree },
	{ "dumpanims",                       GScr_DumpAnims },
	{ "getstance",                       ScrCmd_GetStance },
	{ "magicgrenade",                    ScrCmd_MagicGrenade },
	{ "magicgrenademanual",              ScrCmd_MagicGrenadeManual },
	{ "isfiringturret",                  GScr_IsFiringTurret },
	{ "setfriendlychain",                GScr_SetFriendlyChain },
	{ "gettagorigin",                    GScr_GetTagOrigin },
	{ "gettagangles",                    GScr_GetTagAngles },
	{ "shellshock",                      GScr_ShellShock },
	{ "stopshellshock",                  GScr_StopShellShock },
	{ "viewkick",                        GScr_ViewKick },
	{ "getentnum",                       GScr_GetEntnum },
	{ "locklightvis",                    GScr_LockLightVis },
	{ "unlocklightvis",                  GScr_UnlockLightVis },
	{ "launch",                          GScr_Launch },
	{ "setsoundblend",                   GScr_SetSoundBlend },
	{ "localtoworldcoords",              GScr_LocalToWorldCoords },
	{ "getentitynumber",                 GScr_GetEntityNumber },
	{ "enablegrenadetouchdamage",        GScr_EnableGrenadeTouchDamage },
	{ "disablegrenadetouchdamage",       GScr_DisableGrenadeTouchDamage },
	{ "enablegrenadebounce",             GScr_EnableGrenadeBounce },
	{ "disablegrenadebounce",            GScr_DisableGrenadeBounce },
	{ "makefakeai",                      GScr_MakeFakeAI },
	{ "setspawnerteam",                  GScr_SetSpawnerTeam },
};

/*
=============
Scr_GetFunction

Looks up a builtin function by name.
=============
*/
BuiltinFunction Scr_GetFunction( const char **pName, int *pDeveloper ) {
	int i;

	for ( i = 0; i < sizeof( functions ) / sizeof( functions[0] ); i++ ) {
		if ( !strcmp( *pName, functions[i].actionString ) ) {
			*pName = functions[i].actionString;
			*pDeveloper = functions[i].type;
			return functions[i].actionFunc;
		}
	}

	return NULL;
}

/*
=============
BuiltIn_GetMethod

Looks up a method in the generic entity method table.
=============
*/
BuiltinMethod BuiltIn_GetMethod( const char **pName ) {
	int i;

	for ( i = 0; i < sizeof( methods ) / sizeof( methods[0] ); i++ ) {
		if ( !strcmp( *pName, methods[i].actionString ) ) {
			*pName = methods[i].actionString;
			return methods[i].actionFunc;
		}
	}

	return NULL;
}

/*
=============
Scr_GetMethod

Looks up a builtin method by name, asking the actor, sentient, player,
script entity, vehicle and hud elem tables before the generic one.
=============
*/
BuiltinMethod Scr_GetMethod( const char **pName, int *pDeveloper ) {
	BuiltinMethod method;

	*pDeveloper = 0;

	method = Actor_GetMethod( pName );
	if ( method ) {
		return method;
	}

	method = Sentient_GetMethod( pName );
	if ( method ) {
		return method;
	}

	method = Player_GetMethod( pName );
	if ( method ) {
		return method;
	}

	method = ScriptEnt_GetMethod( pName );
	if ( method ) {
		return method;
	}

	method = ScriptVehicle_GetMethod( pName );
	if ( method ) {
		return method;
	}

	method = HudElem_GetMethod( pName );
	if ( method ) {
		return method;
	}

	return BuiltIn_GetMethod( pName );
}

/*
=============
Scr_SetOrigin

Field setter for "origin".  Actors have to be teleported instead.
=============
*/
void Scr_SetOrigin( gentity_t *ent, int fieldnum ) {
	vec3_t origin;

	if ( ent->actor ) {
		Scr_Error( "cannot directly set the origin on AI.  Use the teleport command instead.\n" );
	}

	Scr_GetVector( 0, origin );
	G_SetOrigin( ent, origin );

	if ( ent->sentient ) {
		ent->sentient->bNearestNodeValid = qfalse;
	}

	if ( ent->r.linked ) {
		trap_LinkEntity( ent );
	}
}

/*
=============
Scr_SetAngles

Field setter for "angles".  Actors have to be teleported instead.
=============
*/
void Scr_SetAngles( gentity_t *ent, int fieldnum ) {
	vec3_t angles;

	if ( ent->actor ) {
		Scr_Error( "cannot directly set the angles on AI.  Use the teleport command instead.\n" );
	}

	Scr_GetVector( 0, angles );
	G_SetAngle( ent, angles );
}

/*
=============
Scr_SetHealth

Field setter for "health"; it also becomes the max health.  A dead entity
keeps its health.
=============
*/
void Scr_SetHealth( gentity_t *ent, int fieldnum ) {
	int health;

	health = Scr_GetInt( 0 );

	if ( health <= 0 ) {
		Scr_Error( va( "self.health must be greater than 0 (tried to set %i on ent %i, name %s)\n",
					   health, ent->s.number,
					   ent->targetname ? SL_ConvertToString( ent->targetname ) : "<not set>" ) );
	}

	if ( ent->health <= 0 && ent->maxHealth ) {
		G_DPrintf( "^2Cannot set health on dead entities (health %i, max %i, ent %i, name %s)\n",
				   ent->health, ent->maxHealth, ent->s.number,
				   ent->targetname ? SL_ConvertToString( ent->targetname ) : "<not set>" );
		return;
	}

	ent->maxHealth = health;
	ent->health = health;
}
