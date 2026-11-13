/*
 * g_scr_main_mp.c -- the game module's script builtins, methods and constants,
 * and the script callbacks
 */

#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>

#include "g_local.h"

/* entityShared_t.svFlags. */
#define SVF_OBJECTIVE               0x00000010

/* bulletTrace content masks, with and without characters. */
#define MASK_BULLET_CHARACTERS      0x02802031
#define MASK_BULLET                 0x00802031

/* level.finished values. */
#define EXITREQUEST_NONE            0
#define EXITREQUEST_MAP_RESTART     1
#define EXITREQUEST_EXITLEVEL       2

/* level.manualNameChange values. */
#define CLIENTNAMEMODE_AUTO         0
#define CLIENTNAMEMODE_MANUAL       1

int         Q_strcasecmp( const char *s1, const char *s2 );
char        *Info_ValueForKey( const char *s, const char *key );
void        vectoangles( const vec3_t value1, vec3_t angles );
byte        DirToByte( const vec3_t dir );
float       RotationToYaw( const float *quat );
float       flrand( float lo, float hi );
char        Q_CleanCharacter( char c );
double      VectorDistance( const vec3_t p1, const vec3_t p2 );
vec_t       VectorDistanceSquared( const vec3_t p1, const vec3_t p2 );
void        _VectorAdd( const vec3_t veca, const vec3_t vecb, vec3_t out );
char        *Com_Parse( char **data_p );
char        *strlwr( char *string );
int         Q_ftol( float f );

void        BG_FindAnims( void );
void        BG_FindAnimTrees( void );
void        BG_FinalizePlayerAnims( void );
void        BG_LoadAnimTreeInstances( void );
byte        BG_GetWeaponIndexForName( const char *name );

/* a script builtin reads its parameters with the Scr_Get functions */
typedef void ( *BuiltinFunction )( void );

/* the hint names the "cursorhint" spawn key takes */
extern char *hintStrings[];

extern vmCvar_t g_NoScriptSpam;
extern vmCvar_t g_languagewarnings;
extern vmCvar_t g_languagewarningsaserrors;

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
void        ( *Scr_GetAnimTree )();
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
void        ( *Scr_GetFunc )();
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
void        ( *Scr_AddAnim )();
#pragma bss_seg( ".bss$scri020" )
void        ( *Scr_AddUndefined )( void );
#pragma bss_seg( ".bss$scri021" )
void        ( *Scr_AddEntityNum )( int entnum, int classnum );
#pragma bss_seg( ".bss$scri022" )
void        ( *Scr_AddStruct )( void );
#pragma bss_seg( ".bss$scri023" )
void        ( *Scr_AddString )( const char *string );
#pragma bss_seg( ".bss$scri024" )
void        ( *Scr_AddIString )();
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
void        ( *Scr_IsThreadAlive )();
#pragma bss_seg( ".bss$scri045" )
void        ( *Scr_Error )( const char *error );
#pragma bss_seg( ".bss$scri046" )
void        ( *Scr_ErrorWithDialogMessage )();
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

scr_data_t g_scr_data;

scr_const_t scr_const;

/* script class names */
static const char *scr_classnames[SCR_CLASS_NUM] = { "entity", "hudelem" };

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
	scr_const.air_strike = GScr_AllocString( "air strike" );
	scr_const.allies = GScr_AllocString( "allies" );
	scr_const.animdone = GScr_AllocString( "animdone" );
	scr_const.axis = GScr_AllocString( "axis" );
	scr_const.bodyque = GScr_AllocString( "bodyque" );
	scr_const.combat = GScr_AllocString( "combat" );
	scr_const.connected = GScr_AllocString( "connected" );
	scr_const.connecting = GScr_AllocString( "connecting" );
	scr_const.count = GScr_AllocString( "count" );
	scr_const.crouch = GScr_AllocString( "crouch" );
	scr_const.crowbar = GScr_AllocString( "crowbar" );
	scr_const.current = GScr_AllocString( "current" );
	scr_const.damage = GScr_AllocString( "damage" );
	scr_const.death = GScr_AllocString( "death" );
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
	scr_const.fraction = GScr_AllocString( "fraction" );
	scr_const.func_door = GScr_AllocString( "func_door" );
	scr_const.func_door_rotating = GScr_AllocString( "func_door_rotating" );
	scr_const.func_rotating = GScr_AllocString( "func_rotating" );
	scr_const.func_tramcar = GScr_AllocString( "func_tramcar" );
	scr_const.goal = GScr_AllocString( "goal" );
	scr_const.grenade = GScr_AllocString( "grenade" );
	scr_const.info_notnull = GScr_AllocString( "info_notnull" );
	scr_const.invisible = GScr_AllocString( "invisible" );
	scr_const.key1 = GScr_AllocString( "key1" );
	scr_const.key2 = GScr_AllocString( "key2" );
	scr_const.killanimscript = GScr_AllocString( "killanimscript" );
	scr_const.left = GScr_AllocString( "left" );
	scr_const.misc_flak = GScr_AllocString( "misc_flak" );
	scr_const.misc_mg42 = GScr_AllocString( "misc_mg42" );
	scr_const.misc_tagemitter = GScr_AllocString( "misc_tagemitter" );
	scr_const.mortar = GScr_AllocString( "mortar" );
	scr_const.movedone = GScr_AllocString( "movedone" );
	scr_const.noclass = GScr_AllocString( "noclass" );
	scr_const.noenemy = GScr_AllocString( "noenemy" );
	scr_const.noncombat = GScr_AllocString( "noncombat" );
	scr_const.normal = GScr_AllocString( "normal" );
	scr_const.pistol = GScr_AllocString( "pistol" );
	scr_const.plane_waypoint = GScr_AllocString( "plane_waypoint" );
	scr_const.player = GScr_AllocString( "player" );
	scr_const.position = GScr_AllocString( "position" );
	scr_const.primary = GScr_AllocString( "primary" );
	scr_const.primaryb = GScr_AllocString( "primaryb" );
	scr_const.prone = GScr_AllocString( "prone" );
	scr_const.right = GScr_AllocString( "right" );
	scr_const.rocket = GScr_AllocString( "rocket" );
	scr_const.rotatedone = GScr_AllocString( "rotatedone" );
	scr_const.script_brushmodel = GScr_AllocString( "script_brushmodel" );
	scr_const.script_model = GScr_AllocString( "script_model" );
	scr_const.script_origin = GScr_AllocString( "script_origin" );
	scr_const.scriptcamera = GScr_AllocString( "scriptcamera" );
	scr_const.spawned = GScr_AllocString( "spawned" );
	scr_const.spectator = GScr_AllocString( "spectator" );
	scr_const.stand = GScr_AllocString( "stand" );
	scr_const.surfacetype = GScr_AllocString( "surfacetype" );
	scr_const.tag_engine1 = GScr_AllocString( "tag_engine1" );
	scr_const.tag_engine2 = GScr_AllocString( "tag_engine2" );
	scr_const.target_location = GScr_AllocString( "target_location" );
	scr_const.target_script_trigger = GScr_AllocString( "target_script_trigger" );
	scr_const.tempEntity = GScr_AllocString( "tempEntity" );
	scr_const.muzzleEntity = GScr_AllocString( "muzzleEntity" );
	scr_const.smokegrenade = GScr_AllocString( "smokegrenade" );
	scr_const.touch = GScr_AllocString( "touch" );
	scr_const.trigger = GScr_AllocString( "trigger" );
	scr_const.trigger_use = GScr_AllocString( "trigger_use" );
	scr_const.trigger_damage = GScr_AllocString( "trigger_damage" );
	scr_const.trigger_lookat = GScr_AllocString( "trigger_lookat" );
	scr_const.truck_cam = GScr_AllocString( "truck_cam" );
	scr_const.xmodel = GScr_AllocString( "xmodel/airborne" );
	scr_const.wehrmacht = GScr_AllocString( "xmodel/wehrmacht" );
	scr_const.worldspawn = GScr_AllocString( "worldspawn" );
	scr_const.begin = GScr_AllocString( "begin" );
	scr_const.dynamite = GScr_AllocString( "dynamite" );
	scr_const.explosive_indicator = GScr_AllocString( "explosive_indicator" );
	scr_const.flamechunk = GScr_AllocString( "flamechunk" );
	scr_const.follow = GScr_AllocString( "follow" );
	scr_const.free = GScr_AllocString( "free" );
	scr_const.freed = GScr_AllocString( "freed" );
	scr_const.func_leaky = GScr_AllocString( "func_leaky" );
	scr_const.info_player_checkpoint = GScr_AllocString( "info_player_checkpoint" );
	scr_const.initialize = GScr_AllocString( "initialize" );
	scr_const.intermission = GScr_AllocString( "intermission" );
	scr_const.item_stamina_brandy = GScr_AllocString( "item_stamina_brandy" );
	scr_const.menuresponse = GScr_AllocString( "menuresponse" );
	scr_const.misc_gunner_gun = GScr_AllocString( "misc_gunner_gun" );
	scr_const.misc_gunner_ring = GScr_AllocString( "misc_gunner_ring" );
	scr_const.mp_info_player_deathmatch = GScr_AllocString( "mp_info_player_deathmatch" );
	scr_const.mp_info_player_intermission = GScr_AllocString( "mp_info_player_intermission" );
	scr_const.mp_team_alliedplayer_respawn = GScr_AllocString( "mp_team_alliedplayer_respawn" );
	scr_const.mp_team_alliedplayer_start = GScr_AllocString( "mp_team_alliedplayer_start" );
	scr_const.mp_team_axisplayer_respawn = GScr_AllocString( "mp_team_axisplayer_respawn" );
	scr_const.mp_team_axisplayer_start = GScr_AllocString( "mp_team_axisplayer_start" );
	scr_const.nail = GScr_AllocString( "nail" );
	scr_const.not = GScr_AllocString( "not" );
	scr_const.playing = GScr_AllocString( "playing" );
	scr_const.prox_mine = GScr_AllocString( "prox_mine" );
	scr_const.reset = GScr_AllocString( "reset" );
	scr_const.script_mover = GScr_AllocString( "script_mover" );
	scr_const.script_multiplayer = GScr_AllocString( "script_multiplayer" );
	scr_const.spear = GScr_AllocString( "spear" );
	scr_const.tag_hand = GScr_AllocString( "tag_hand" );
	scr_const.tag_rider = GScr_AllocString( "tag_rider" );
	scr_const.tag_ring = GScr_AllocString( "tag_ring" );
	scr_const.team_CTF_blueflag = GScr_AllocString( "team_CTF_blueflag" );
	scr_const.team_CTF_redflag = GScr_AllocString( "team_CTF_redflag" );
	scr_const.team_WOLF_checkpoint = GScr_AllocString( "team_WOLF_checkpoint" );
	scr_const.team_WOLF_objective = GScr_AllocString( "team_WOLF_objective" );
	scr_const.trigger_aidoor = GScr_AllocString( "trigger_aidoor" );
	scr_const.trigger_flagonly = GScr_AllocString( "trigger_flagonly" );
	scr_const.trigger_multiple = GScr_AllocString( "trigger_multiple" );
	scr_const.trigger_objective_info = GScr_AllocString( "trigger_objective_info" );
	scr_const.waiting_for_players = GScr_AllocString( "waiting_for_players" );
	scr_const.WP = GScr_AllocString( "WP" );
	scr_const.zombiespit = GScr_AllocString( "zombiespit" );
	scr_const.none = GScr_AllocString( "none" );
	scr_const.dead = GScr_AllocString( "dead" );
	scr_const.auto_change = GScr_AllocString( "auto_change" );
	scr_const.manual_change = GScr_AllocString( "manual_change" );
	scr_const.freelook = GScr_AllocString( "freelook" );
	scr_const.squad_alpha = GScr_AllocString( "squad_alpha" );
	scr_const.squad_bravo = GScr_AllocString( "squad_bravo" );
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
GScr_LoadGameTypeScript

Loads the current game type's script and the code callbacks in _callbacksetup.
=============
*/
void GScr_LoadGameTypeScript( void ) {
	char scriptName[64];

	Com_sprintf( scriptName, sizeof( scriptName ), "maps/mp/gametypes/%s", g_gametype.string );

	g_scr_data.gametype.main = GScr_LoadScriptAndLabel( scriptName, "main", qtrue );
	g_scr_data.gametype.startupgametype = GScr_LoadScriptAndLabel( "maps/mp/gametypes/_callbacksetup",
														  "CodeCallback_StartGameType", qtrue );
	g_scr_data.gametype.playerconnect = GScr_LoadScriptAndLabel( "maps/mp/gametypes/_callbacksetup",
														"CodeCallback_PlayerConnect", qtrue );
	g_scr_data.gametype.playerdisconnect = GScr_LoadScriptAndLabel( "maps/mp/gametypes/_callbacksetup",
														   "CodeCallback_PlayerDisconnect", qtrue );
	g_scr_data.gametype.playerdamage = GScr_LoadScriptAndLabel( "maps/mp/gametypes/_callbacksetup",
													   "CodeCallback_PlayerDamage", qtrue );
	g_scr_data.gametype.playerkilled = GScr_LoadScriptAndLabel( "maps/mp/gametypes/_callbacksetup",
													   "CodeCallback_PlayerKilled", qtrue );
}

/*
=============
GScr_LoadLevelScript

Loads maps/mp/<mapname>.gsc, if the map has one.
=============
*/
void GScr_LoadLevelScript( void ) {
	char scriptName[64];
	vmCvar_t mapname;

	trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );
	Com_sprintf( scriptName, sizeof( scriptName ), "maps/mp/%s", mapname.string );

	g_scr_data.levelscript = GScr_LoadScriptAndLabel( scriptName, "main", qfalse );
}

/*
=============
GScr_PostLoadScripts

Registers the script object classes and their fields.
=============
*/
void GScr_PostLoadScripts( void ) {
	g_scr_data.classMap[SCR_CLASS_ENTITY].name = scr_classnames[SCR_CLASS_ENTITY];
	g_scr_data.classMap[SCR_CLASS_HUDELEM].name = scr_classnames[SCR_CLASS_HUDELEM];
	Scr_SetClassMap( g_scr_data.classMap, SCR_CLASS_NUM );

	GScr_AddFieldsForEntity();
	GScr_AddFieldsForHudElems();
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

/*
=============
GScr_LoadScripts

Loads the game type and level scripts, then the player animation scripts and
anim trees.
=============
*/
void GScr_LoadScripts( void ) {
	/* filled in by BG_AnimParseAnimScript */
	int numAnims = 0;
	loadAnim_t animScriptBuffer[512];

	Scr_BeginLoadScripts();

	GScr_LoadGameTypeScript();
	GScr_LoadLevelScript();
	GScr_PostLoadScripts();

	Scr_EndLoadScripts();

	BG_FindAnims();
	BG_AnimParseAnimScript( &bgs.animScriptData, animScriptBuffer, &numAnims );
	Scr_PrecacheAnimTrees( Hunk_AllocXAnimCreate );
	BG_FindAnimTrees();
	Scr_EndLoadAnimTrees();
	BG_FinalizePlayerAnims();
	BG_LoadAnimTreeInstances();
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
void Scr_LocalizationError( int iParm, const char *error ) {
	Com_Error( ERR_LOCALIZATION, error );
}

/*
 * Message types, named in the errors of Scr_ConstructMessageString.
 */
typedef enum messageType_e {
	MESSAGE_GAME,
	MESSAGE_CVAR_VALUE,
	MESSAGE_HINT_STRING,
	MESSAGE_ANNOUNCEMENT,
	MESSAGE_CLIENT_CVAR,
	MESSAGE_CLIENT_CHAT
} messageType_t;

/* The markers the client splits a message on. */
#define MSG_TOKEN_LOCALIZED         20
#define MSG_TOKEN_RAW               21
#define MSG_TOKEN_RESERVED          22

/*
=============
Scr_ConstructMessageString

Joins the script parameters from firstParam on into one client message,
prefixing each run with the marker that says whether the client should look it
up in the localization table or print it verbatim.
=============
*/
void Scr_ConstructMessageString( int firstParam, int msgType, char *string, int maxLen ) {
	const char  *typeName;
	const char  *token;
	gentity_t   *ent;
	char        *dest;
	int paramIndex;
	int paramCount;
	int type;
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
	case MESSAGE_CVAR_VALUE:
		typeName = "Cvar Value";
		break;
	case MESSAGE_HINT_STRING:
		typeName = "Hint String";
		break;
	case MESSAGE_ANNOUNCEMENT:
		typeName = "Announcement String";
		break;
	case MESSAGE_CLIENT_CVAR:
		typeName = "Client Cvar Value";
		break;
	case MESSAGE_CLIENT_CHAT:
		typeName = "Client Chat Message";
		break;
	default:
		typeName = "BAD";
		break;
	}

	total = 0;
	string[0] = 0;

	paramCount = Scr_GetNumParam();
	for ( paramIndex = firstParam; paramIndex < paramCount; paramIndex++ ) {
		type = Scr_GetType( paramIndex );
		markerLen = 0;
		if ( type == VAR_LOCALIZED_STRING ) {
			token = Scr_GetIString( paramIndex );
			len = strlen( token );

			for ( i = 0; i < len; i++ ) {
				if ( !isalnum( token[i] ) && token[i] != '_' ) {
					Scr_Import_ParamError( paramIndex,
									va( "Illegal localized string reference: %s (must contain only alpha-numeric characters and underscores",
										token ) );
				}
			}

			if ( total ) {
				markerLen = 1;
			}
			if ( total + markerLen + len >= maxLen ) {
				Scr_Import_ParamError( paramIndex, va( "%s is too long. Max length is %i\n", typeName, maxLen ) );
			}
			if ( markerLen ) {
				string[total] = MSG_TOKEN_LOCALIZED;
				string[total + 1] = 0;
				total += markerLen;
			}
			rawPending = 1;
		} else if ( type == VAR_OBJECT && Scr_GetPointerType( paramIndex ) == VAR_ENTITY ) {
			ent = Scr_GetEntity( paramIndex );
			if ( !ent->client ) {
				Scr_Import_ParamError( paramIndex, "Entity is not a player" );
			}

			token = va( "%s^7", ent->client->sess.cs.name );
			len = strlen( token );

			if ( rawPending ) {
				markerLen = 1;
			}
			if ( total + markerLen + len >= maxLen ) {
				Scr_Import_ParamError( paramIndex, va( "%s is too long. Max length is %i\n", typeName, maxLen ) );
			}
			if ( markerLen ) {
				string[total] = MSG_TOKEN_RAW;
				string[total + 1] = 0;
				total += markerLen;
			}
			rawPending = 0;
		} else {
			hasLetters = 0;
			token = Scr_GetString( paramIndex );
			len = strlen( token );

			for ( i = 0; i < len; i++ ) {
				if ( token[i] == MSG_TOKEN_LOCALIZED || token[i] == MSG_TOKEN_RAW
					 || token[i] == MSG_TOKEN_RESERVED ) {
					Scr_Import_ParamError( paramIndex,
									va( "bad escape character (%i) present in string", token[i] ) );
				}
				if ( isalpha( token[i] ) ) {
					if ( !hasLetters && g_languagewarnings.integer ) {
						if ( g_languagewarningsaserrors.integer ) {
							Scr_LocalizationError( paramIndex, va( "non-localized %s strings are not allowed to have letters in them: \"%s\"",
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
			} else {
				if ( rawPending ) {
					markerLen = 1;
				}
			}

			if ( total + markerLen + len >= maxLen ) {
				Scr_Import_ParamError( paramIndex, va( "%s is too long. Max length is %i\n", typeName, maxLen ) );
			}
			if ( hasLetters ) {
				if ( markerLen ) {
					string[total] = MSG_TOKEN_LOCALIZED;
					string[total + 1] = 0;
					total += markerLen;
				}
			} else {
				if ( markerLen ) {
					string[total] = MSG_TOKEN_RAW;
					string[total + 1] = 0;
					total += markerLen;
				}
			}
			rawPending = 0;
		}

		// control and high characters are printed as dots
		dest = &string[total];
		for ( i = 0; i < len; i++ ) {
			if ( ( (byte)token[i] >= 0x01 && (byte)token[i] <= 0x1F ) || (byte)token[i] >= 0x7F ) {
				dest[i] = '.';
			} else {
				dest[i] = token[i];
			}
		}
		dest[i] = 0;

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

Builds a message from the script parameters and sends it to clientNum (-1 for
everyone) as the given server command.
=============
*/
void Scr_MakeGameMessage( int clientNum, const char *command ) {
	char string[MAX_STRING_CHARS];

	Scr_ConstructMessageString( 0, MESSAGE_GAME, string, sizeof( string ) );
	trap_SendServerCommand( clientNum, 0, va( "%s \"%s\"", command, string ) );
}

/*
=============
iprintln

Prints a message in the game message area of every client.
=============
*/
void iprintln( void ) {
	Scr_MakeGameMessage( -1, "f" );
}

/*
=============
iprintlnbold

Prints a bold message in the center of every client's screen.
=============
*/
void iprintlnbold( void ) {
	Scr_MakeGameMessage( -1, "g" );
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

/*
=============
GScr_IsAlive

Returns true if the parameter is an entity with health above zero.
=============
*/
void GScr_IsAlive( void ) {
	if ( Scr_GetType( 0 ) != VAR_OBJECT ) {
		Scr_AddInt( 0 );
		return;
	}

	if ( Scr_GetPointerType( 0 ) != VAR_ENTITY ) {
		Scr_AddInt( 0 );
		return;
	}

	if ( Scr_GetEntity( 0 )->health > 0 ) {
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
	qboolean serverInfo;

	name = Scr_GetString( 0 );

	if ( Scr_GetType( 1 ) == VAR_LOCALIZED_STRING ) {
		Scr_ConstructMessageString( 1, MESSAGE_CVAR_VALUE, message, sizeof( message ) );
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

	serverInfo = Scr_GetNumParam() >= 3 && Scr_GetBool( 2 );

	trap_Cvar_Register( NULL, name, value, serverInfo ? ( CVAR_UNSAFE | CVAR_SERVERINFO_NOUPDATE ) : CVAR_UNSAFE );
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

/*
=============
GScr_GetBrushModelCenter

Returns the center of an entity's absolute bounds.
=============
*/
void GScr_GetBrushModelCenter( void ) {
	gentity_t   *ent;
	vec3_t center;

	ent = Scr_GetEntity( 0 );

	VectorAdd( ent->r.absmin, ent->r.absmax, center );
	VectorScale( center, 0.5f, center );

	Scr_AddVector( center );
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
GScr_SpawnTurret

spawnturret( classname, origin, weaponinfo )

Spawns a turret using the given weapon and returns it.
=============
*/
void GScr_SpawnTurret( void ) {
	unsigned short classname;
	vec3_t origin;
	const char  *weaponName;
	gentity_t   *ent;

	classname = Scr_GetConstString( 0 );
	Scr_GetVector( 1, origin );
	weaponName = Scr_GetString( 2 );

	ent = G_Spawn();
	Scr_SetString( &ent->classname, classname );
	VectorCopy( origin, ent->r.currentOrigin );

	G_SpawnTurret( weaponName, ent );

	Scr_AddEntity( ent );
}

/*
=============
GScr_PrecacheTurret

Registers a turret weapon.  Only valid while the level is spawning.
=============
*/
void GScr_PrecacheTurret( void ) {
	const char  *weaponName;
	int weaponIndex;

	weaponName = Scr_GetString( 0 );

	if ( !level.initializing ) {
		Scr_Error( "precacheTurret must be called before any wait statements in the level script\n" );
	}

	weaponIndex = BG_GetWeaponIndexForName( weaponName );
	if ( weaponIndex ) {
		RegisterItem( weaponIndex, qtrue );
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
	qboolean ignoreCollision;

	ent = GetEntity( entnum );

	modelName = Scr_GetString( 0 );
	if ( Scr_GetNumParam() >= 2 ) {
		tagName = Scr_GetString( 1 );
	} else {
		tagName = "";
	}

	if ( Scr_GetNumParam() >= 3 ) {
		ignoreCollision = Scr_GetBool( 2 );
	} else {
		ignoreCollision = qfalse;
	}

	if ( G_EntDetach( ent, modelName, tagName ) ) {
		Scr_Error( va( "model '%s' already attached to tag '%s'", modelName, tagName ) );
	}

	if ( !G_EntAttach( ent, modelName, tagName, ignoreCollision ) ) {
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
	for ( i = 0; i < MAX_ATTACHED_MODELS; i++ ) {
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

	for ( i = 0; i < MAX_ATTACHED_MODELS; i++ ) {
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
	if ( index >= MAX_ATTACHED_MODELS || !ent->attachModelIndex[index] ) {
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
	if ( index >= MAX_ATTACHED_MODELS || !ent->attachModelIndex[index] ) {
		Scr_ParamError( 0, "bad index" );
	}

	Scr_AddConstString( ent->attachTagNames[index] );
}

/*
=============
ScrCmd_GetAttachIgnoreCollision

Returns whether an attachment is left out of collision.
=============
*/
void ScrCmd_GetAttachIgnoreCollision( unsigned int entnum ) {
	gentity_t   *ent;
	unsigned int index;

	ent = GetEntity( entnum );

	index = Scr_GetInt( 0 );
	if ( index >= MAX_ATTACHED_MODELS || !ent->attachModelIndex[index] ) {
		Scr_ParamError( 0, "bad index" );
	}

	Scr_AddBool( ( ent->attachIgnoreCollision & ( 1 << index ) ) != 0 );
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

	ent = GetEntity( entnum );

	if ( Scr_GetType( 0 ) != VAR_OBJECT || Scr_GetPointerType( 0 ) != VAR_ENTITY ) {
		Scr_ParamError( 0, "not an entity" );
	}

	if ( !( ent->flags & FL_SUPPORTS_LINKTO ) ) {
		Scr_ObjectError( va( "entity (classname: '%s') does not currently support linkTo",
							 SL_ConvertToString( ent->classname ) ) );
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
			  && stricmp( SL_ConvertToString( ent->classname ), "trigger_multiple" ) ) ) {
		Scr_ObjectError( va( "entity (classname: '%s') does not currently support enableLinkTo",
							 SL_ConvertToString( ent->classname ) ) );
	}

	ent->nextthink = level.time;
	ent->think = Think_GeneralLink;
	ent->flags |= FL_SUPPORTS_LINKTO;
}

/*
=============
ScrCmd_GetOrigin

Returns the entity's current origin.
=============
*/
void ScrCmd_GetOrigin( unsigned int entnum ) {
	gentity_t   *ent;
	vec3_t origin;

	ent = GetEntity( entnum );

	VectorCopy( ent->r.currentOrigin, origin );

	Scr_AddVector( origin );
}

/*
=============
ScrCmd_GetStance

Returns "prone", "crouch" or "stand" for a player.
=============
*/
void ScrCmd_GetStance( unsigned int entnum ) {
	gentity_t   *ent;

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
ScrCmd_GetEye

Returns a point 40 units above the entity's origin.
=============
*/
void ScrCmd_GetEye( unsigned int entnum ) {
	gentity_t   *ent;
	vec3_t eye;

	ent = GetEntity( entnum );

	VectorCopy( ent->r.currentOrigin, eye );
	eye[2] += 40.0f;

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
		ent->use( ent, other, other );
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

Locks a func_door or func_door_rotating.
=============
*/
void ScrCmd_LockDoor( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );
	if ( ent->classname == scr_const.func_door_rotating || ent->classname == scr_const.func_door ) {
		ent->key = 1;
	}
}

/*
=============
ScrCmd_UnlockDoor

Unlocks a func_door or func_door_rotating.
=============
*/
void ScrCmd_UnlockDoor( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );
	if ( ent->classname == scr_const.func_door_rotating || ent->classname == scr_const.func_door ) {
		ent->key = 0;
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

Plays a sound alias on the entity for every client.
=============
*/
void ScrCmd_PlaySound( unsigned int entnum ) {
	gentity_t   *ent;
	int alias;

	ent = GetEntity( entnum );
	alias = G_SoundAliasIndex( Scr_GetString( 0 ) );

	ent->r.broadcastTime = level.time + 300;

	G_PlaySoundAlias( ent, alias );
}

/*
=============
ScrCmd_PlayLoopSound

Starts a looping sound alias on the entity.
=============
*/
void ScrCmd_PlayLoopSound( unsigned int entnum ) {
	gentity_t   *ent;
	int index;

	ent = GetEntity( entnum );
	index = G_SoundAliasIndex( Scr_GetString( 0 ) );

	ent->r.broadcastTime = -1;
	ent->s.loopSound = index;
}

/*
=============
ScrCmd_StopLoopSound

Stops the entity's looping sound.
=============
*/
void ScrCmd_StopLoopSound( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );

	ent->r.broadcastTime = level.time + 300;
	ent->s.loopSound = 0;
}

/*
=============
ScrCmd_Delete

Notifies "death" and frees the entity shortly after.  Player entities cannot
be deleted.
=============
*/
void ScrCmd_Delete( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );

	if ( ent->client ) {
		Scr_Error( "Cannot delete a client entity" );
	}

	Scr_AddEntity( ent );
	Scr_Notify( ent, scr_const.death, 1 );

	trap_UnlinkEntity( ent );

	ent->use = NULL;
	ent->touch = NULL;
	ent->think = G_FreeEntity;
	ent->nextthink = level.time + 100;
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

Returns a player's health as a fraction of max health, or the raw health of
any other entity.
=============
*/
void ScrCmd_GetNormalHealth( unsigned int entnum ) {
	gentity_t   *ent;

	ent = GetEntity( entnum );

	if ( ent->client ) {
		if ( ent->health ) {
			Scr_AddFloat( ent->health / (double)ent->client->sess.maxHealth );
		} else {
			Scr_AddFloat( 0.0 );
		}
	} else {
		Scr_AddFloat( ent->health );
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
	float frac;
	int health;

	ent = GetEntity( entnum );

	frac = Scr_GetFloat( 0 );
	if ( frac > 1.0f ) {
		frac = 1.0f;
	}

	if ( ent->client ) {
		health = (int)( ent->client->sess.maxHealth * frac );
	} else if ( ent->maxHealth ) {
		health = (int)( ent->maxHealth * frac );
	} else {
		health = (int)frac;
	}

	if ( health <= 0 ) {
		Com_Printf( "ERROR: Cannot setnormalhealth to 0 or below.\n" );
	} else {
		ent->health = health;
	}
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

/*
 * The cursor hint is sent in s.dmgFlags and the index of its string in
 * s.scale, HINT_STRING_NONE for none.
 */

/* all the cursor hints, the weapon and ammo hints included */
#define HINT_SEARCH_MAX             138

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

	if ( ent->classname == scr_const.trigger_use && !Q_strcasecmp( name, "HINT_INHERIT" ) ) {
		ent->s.dmgFlags = HINT_INHERIT;
		return;
	}

	for ( i = 1; i < HINT_SEARCH_MAX; i++ ) {
		if ( !hintStrings[i] ) {
			break;
		}
		if ( !Q_strcasecmp( name, hintStrings[i] ) ) {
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

Sets the hint string shown for a trigger_use.
=============
*/
void GScr_SetHintString( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *hint;
	char string[MAX_STRING_CHARS];
	int index;

	ent = GetEntity( entnum );

	if ( ent->classname != scr_const.trigger_use ) {
		Scr_Error( "The setHintString command only works on trigger_use entities.\n" );
	}

	if ( Scr_GetType( 0 ) == VAR_STRING ) {
		hint = Scr_GetString( 0 );
		if ( hint && !Q_stricmp( hint, "" ) ) {
			ent->s.scale = HINT_STRING_NONE;
			return;
		}
	}

	Scr_ConstructMessageString( 0, MESSAGE_HINT_STRING, string, sizeof( string ) );

	if ( !G_GetHintStringIndex( &index, string ) ) {
		Scr_Error( va( "Too many different hintstring values. Max allowed is %i different strings",
					   CS_HINTSTRINGS_COUNT ) );
	}

	ent->s.scale = (unsigned char)index;
}

/*
=============
GScr_GetEntityNumber

Returns the entity's number.
=============
*/
void GScr_GetEntityNumber( unsigned int entnum ) {
	Scr_AddInt( GetEntity( entnum )->s.number );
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
G_InitObjectives

Clears every objective slot.
=============
*/
void G_InitObjectives( void ) {
	int i;

	for ( i = 0; i < MAX_OBJECTIVES; i++ ) {
		ClearObjective( &level.objectives[i] );
	}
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
	} else if ( stateName == scr_const.invisible ) {
		*outState = OBJST_INVISIBLE;
	} else if ( stateName == scr_const.current ) {
		*outState = OBJST_CURRENT;
	} else {
		*outState = OBJST_EMPTY;
		return qfalse;
	}

	return qtrue;
}

/*
=============
ClearObjective_OnEntity

Detaches the objective from the entity it was following.
=============
*/
void ClearObjective_OnEntity( objective_t *objective ) {
	gentity_t   *ent;

	if ( objective->entNum != ENTITYNUM_NONE ) {
		ent = &g_entities[objective->entNum];
		if ( ent->inuse ) {
			ent->r.svFlags &= ~SVF_OBJECTIVE;
		}
		objective->entNum = ENTITYNUM_NONE;
	}
}

/*
=============
ClearObjective

Resets an objective slot to empty.
=============
*/
void ClearObjective( objective_t *objective ) {
	objective->state = OBJST_EMPTY;
	objective->origin[2] = 0.0;
	objective->origin[1] = 0.0;
	objective->origin[0] = 0.0;
	objective->entNum = ENTITYNUM_NONE;
	objective->teamNum = TEAM_FREE;
	objective->icon = 0;
}

/*
=============
SetObjectiveIcon

Sets the objective's icon from the shader name in script parameter paramIndex.
=============
*/
void SetObjectiveIcon( unsigned int paramIndex, objective_t *objective ) {
	const char  *name;
	int i;

	name = Scr_GetString( paramIndex );

	i = 0;
	if ( name[0] ) {
		do {
			if ( name[i] <= 31 || name[i] >= 127 ) {
				Scr_ParamError( 3, va( "Illegal character '%c'(ascii %i) in objective icon name: %s\n",
									   name[i], (byte)name[i], name ) );
			}
		} while ( name[++i] );

		if ( i >= 64 ) {
			Scr_ParamError( 3, va( "Objective icon name is too long (> %i): %s\n", 63, name ) );
		}
	}

	objective->icon = G_ShaderIndex( name );
}

/*
=============
Scr_Objective_Add

objective_add( index, state [, position [, icon]] )
=============
*/
void Scr_Objective_Add( void ) {
	int paramCount;
	int index;
	objective_t *objective;
	unsigned short stateName;
	int state;

	paramCount = Scr_GetNumParam();
	if ( paramCount < 2 ) {
		Scr_Error( "objective_add needs at least the first two parameters out of its parameter list of: index state [string] [position]\n" );
	}

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= MAX_OBJECTIVES ) {
		Scr_ParamError( 0, va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
							   index, MAX_OBJECTIVES - 1 ) );
	}
	objective = &level.objectives[index];

	ClearObjective_OnEntity( objective );

	stateName = Scr_GetConstString( 1 );
	if ( !ObjectiveStateIndexFromString( &state, stateName ) ) {
		Scr_ParamError( 1, va( "Illegal objective state \"%s\". Valid states are \"empty\", \"invisible\", \"current\"\n",
							   SL_ConvertToString( stateName ) ) );
	}
	objective->state = state;

	if ( paramCount >= 3 ) {
		Scr_GetVector( 2, objective->origin );
		SnapVector( objective->origin );
		objective->entNum = ENTITYNUM_NONE;

		if ( paramCount >= 4 ) {
			SetObjectiveIcon( 3, objective );
		}
	}

	objective->teamNum = TEAM_FREE;
}

/*
=============
Scr_Objective_Delete

objective_delete( index )
=============
*/
void Scr_Objective_Delete( void ) {
	int index;

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= MAX_OBJECTIVES ) {
		Scr_ParamError( 0, va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
							   index, MAX_OBJECTIVES - 1 ) );
	}
	ClearObjective_OnEntity( &level.objectives[index] );
	ClearObjective( &level.objectives[index] );
}

/*
=============
Scr_Objective_State

objective_state( index, state )
=============
*/
void Scr_Objective_State( void ) {
	int index;
	objective_t *objective;
	unsigned short stateName;
	int state;

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= MAX_OBJECTIVES ) {
		Scr_ParamError( 0, va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
							   index, MAX_OBJECTIVES - 1 ) );
	}
	objective = &level.objectives[index];

	stateName = Scr_GetConstString( 1 );
	if ( !ObjectiveStateIndexFromString( &state, stateName ) ) {
		Scr_ParamError( 1, va( "Illegal objective state \"%s\". Valid states are \"empty\", \"invisible\", \"current\"\n",
							   Scr_GetString( 1 ) ) );
	}
	objective->state = state;

	if ( state == OBJST_EMPTY || state == OBJST_INVISIBLE ) {
		ClearObjective_OnEntity( objective );
	}
}

/*
=============
Scr_Objective_Icon

objective_icon( index, icon )
=============
*/
void Scr_Objective_Icon( void ) {
	int index;

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= MAX_OBJECTIVES ) {
		Scr_ParamError( 0, va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
							   index, MAX_OBJECTIVES - 1 ) );
	}

	SetObjectiveIcon( 1, &level.objectives[index] );
}

/*
=============
Scr_Objective_Position

objective_position( index, position )
=============
*/
void Scr_Objective_Position( void ) {
	int index;
	objective_t *objective;

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= MAX_OBJECTIVES ) {
		Scr_ParamError( 0, va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
							   index, MAX_OBJECTIVES - 1 ) );
	}
	objective = &level.objectives[index];

	ClearObjective_OnEntity( objective );

	Scr_GetVector( 1, objective->origin );
	SnapVector( objective->origin );
}

/*
=============
Scr_Objective_OnEntity

objective_onentity( index, entity )

The objective follows the entity.
=============
*/
void Scr_Objective_OnEntity( void ) {
	int index;
	objective_t *objective;
	gentity_t   *ent;

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= MAX_OBJECTIVES ) {
		Scr_ParamError( 0, va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
							   index, MAX_OBJECTIVES - 1 ) );
	}
	objective = &level.objectives[index];

	ClearObjective_OnEntity( objective );

	ent = Scr_GetEntity( 1 );

	ent->r.svFlags |= SVF_OBJECTIVE;
	objective->entNum = ent->s.number;
}

/*
=============
Scr_Objective_Current

objective_current( [index, ...] )

The listed objectives become current; any other current objective goes back
to active.
=============
*/
void Scr_Objective_Current( void ) {
	int paramCount;
	int paramIndex;
	int index;
	int selected[MAX_OBJECTIVES];
	int i;
	objective_t *objective;

	paramCount = Scr_GetNumParam();
	memset( selected, 0, sizeof( selected ) );

	for ( paramIndex = 0; paramIndex < paramCount; paramIndex++ ) {
		index = Scr_GetInt( paramIndex );
		if ( index < 0 || index >= MAX_OBJECTIVES ) {
			Scr_ParamError( paramIndex,
							va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
								index, MAX_OBJECTIVES - 1 ) );
		}
		selected[index] = 1;
	}

	for ( i = 0; i < MAX_OBJECTIVES; i++ ) {
		objective = &level.objectives[i];
		if ( selected[i] ) {
			objective->state = OBJST_CURRENT;
		} else if ( objective->state == OBJST_CURRENT ) {
			objective->state = OBJST_ACTIVE;
		}
	}
}

/*
=============
GScr_Objective_Team

objective_team( index, team )

Shows the objective to one team only ("none" for both).
=============
*/
void GScr_Objective_Team( void ) {
	int index;
	objective_t *objective;
	unsigned short teamName;

	index = Scr_GetInt( 0 );
	if ( index < 0 || index >= MAX_OBJECTIVES ) {
		Scr_ParamError( 0, va( "index %i is an illegal objective index. Valid indexes are 0 to %i\n",
							   index, MAX_OBJECTIVES - 1 ) );
	}
	objective = &level.objectives[index];

	teamName = Scr_GetConstString( 1 );
	if ( teamName == scr_const.allies ) {
		objective->teamNum = TEAM_ALLIES;
	} else if ( teamName == scr_const.axis ) {
		objective->teamNum = TEAM_AXIS;
	} else if ( teamName == scr_const.none ) {
		objective->teamNum = TEAM_FREE;
	} else {
		Scr_ParamError( 1, va( "Illegal team string '%s'. Must be allies, axis, or none.",
							   SL_ConvertToString( teamName ) ) );
	}
}

/*
=============
GScr_LogPrint

Writes the parameters to the game log.
=============
*/
void GScr_LogPrint( void ) {
	char string[MAX_STRING_CHARS];
	const char  *token;
	int i;
	int paramCount;
	int len;
	int total;

	string[0] = 0;
	total = 0;
	paramCount = Scr_GetNumParam();

	for ( i = 0; i < paramCount; i++ ) {
		token = Scr_GetString( i );
		len = strlen( token );
		if ( total + len >= MAX_STRING_CHARS ) {
			break;
		}
		strcat( string, token );
		total += len;
	}

	G_LogPrintf( string );
}

/*
=============
GScr_WorldEntNumber

Returns the world entity number.
=============
*/
void GScr_WorldEntNumber( void ) {
	Scr_AddInt( ENTITYNUM_WORLD );
}

/*
=============
GScr_Obituary

obituary( victim, attacker, weapon, meansOfDeath )

Sends a kill message to every client.
=============
*/
void GScr_Obituary( void ) {
	const char  *weaponName;
	int weapon;
	int mod;
	gentity_t   *tent;
	gentity_t   *self;
	gentity_t   *attacker;

	weaponName = Scr_GetString( 2 );
	weapon = BG_GetWeaponIndexForName( weaponName );
	mod = G_IndexForMeansOfDeath( Scr_GetString( 3 ) );

	self = Scr_GetEntity( 0 );

	tent = G_TempEntity( vec3_origin, EV_OBITUARY );
	tent->s.otherEntityNum = self->s.number;

	if ( Scr_GetType( 1 ) == VAR_OBJECT && Scr_GetPointerType( 1 ) == VAR_ENTITY ) {
		attacker = Scr_GetEntity( 1 );
		tent->s.attackerEntityNum = attacker->s.number;
	} else {
		tent->s.attackerEntityNum = ENTITYNUM_WORLD;
	}

	tent->r.svFlags = SVF_BROADCAST;

	/* these are shown by means of death, not by weapon */
	if ( mod == MOD_MELEE || mod == MOD_HEAD_SHOT || mod == MOD_SUICIDE || mod == MOD_FALLING
		 || mod == MOD_CRUSH || mod == MOD_WATER || mod == MOD_SLIME ) {
		tent->s.eventParm = mod | MOD_FLAG;
	} else {
		tent->s.eventParm = weapon;
	}
}

/*
=============
GScr_positionWouldTelefrag

Returns true if a player standing at the position would overlap a living
player.
=============
*/
void GScr_positionWouldTelefrag( void ) {
	vec3_t origin;
	vec3_t mins;
	vec3_t maxs;
	int entityList[MAX_GENTITIES];
	int num;
	int i;
	gentity_t   *ent;

	Scr_GetVector( 0, origin );

	VectorAdd( playerMins, origin, mins );
	VectorAdd( playerMaxs, origin, maxs );

	num = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES, CONTENTS_BODY );

	for ( i = 0; i < num; i++ ) {
		ent = &g_entities[entityList[i]];
		if ( ent->client && ent->client->ps.pm_type < PM_DEAD ) {
			Scr_AddInt( 1 );
			return;
		}
	}

	Scr_AddInt( 0 );
}

/*
=============
GScr_getStartTime

Returns level.startTime.
=============
*/
void GScr_getStartTime( void ) {
	Scr_AddInt( level.startTime );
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
=============
GScr_PrecacheStatusIcon

Adds a scoreboard status icon to the CS_STATUSICONS configstrings.
=============
*/
void GScr_PrecacheStatusIcon( void ) {
	const char  *name;
	char cs[MAX_STRING_CHARS];
	int i;

	name = Scr_GetString( 0 );

	for ( i = 0; i < CS_STATUSICONS_COUNT; i++ ) {
		trap_GetConfigstring( CS_STATUSICONS + i, cs, sizeof( cs ) );
		if ( !Q_stricmp( cs, name ) ) {
			Com_DPrintf( "Script tried to precache the player status icon '%s' more than once\n", name );
			return;
		}
	}

	for ( i = 0; i < CS_STATUSICONS_COUNT; i++ ) {
		trap_GetConfigstring( CS_STATUSICONS + i, cs, sizeof( cs ) );
		if ( !cs[0] ) {
			break;
		}
	}

	if ( i == CS_STATUSICONS_COUNT ) {
		Scr_Error( va( "Too many player status icons precached. Max allowed is %i",
					   CS_STATUSICONS_COUNT ) );
	}

	trap_SetConfigstring( CS_STATUSICONS + i, name );
}

/*
=============
GScr_GetStatusIconIndex

The index is one-based: slot i lives in configstring CS_STATUSICONS + i, and
zero means "no icon".
=============
*/
int GScr_GetStatusIconIndex( const char *name ) {
	char cs[MAX_STRING_CHARS];
	int i;

	if ( !name[0] ) {
		return 0;
	}

	for ( i = 0; i < CS_STATUSICONS_COUNT; i++ ) {
		trap_GetConfigstring( CS_STATUSICONS + i, cs, sizeof( cs ) );
		if ( !Q_stricmp( cs, name ) ) {
			return i + 1;
		}
	}

	Scr_Error( va( "Status icon '%s' was not precached\n", name ) );
	return 0;
}

/*
=============
GScr_PrecacheHeadIcon

Adds a head icon to the CS_HEADICONS configstrings.
=============
*/
void GScr_PrecacheHeadIcon( void ) {
	const char  *name;
	char cs[MAX_STRING_CHARS];
	int i;

	name = Scr_GetString( 0 );

	for ( i = 0; i < CS_HEADICONS_COUNT; i++ ) {
		trap_GetConfigstring( CS_HEADICONS + i, cs, sizeof( cs ) );
		if ( !Q_stricmp( cs, name ) ) {
			Com_DPrintf( "Script tried to precache the player head icon '%s' more than once\n", name );
			return;
		}
	}

	for ( i = 0; i < CS_HEADICONS_COUNT; i++ ) {
		trap_GetConfigstring( CS_HEADICONS + i, cs, sizeof( cs ) );
		if ( !cs[0] ) {
			break;
		}
	}

	if ( i == CS_HEADICONS_COUNT ) {
		Scr_Error( va( "Too many player head icons precached. Max allowed is %i",
					   CS_HEADICONS_COUNT ) );
	}

	trap_SetConfigstring( CS_HEADICONS + i, name );
}

/*
=============
GScr_GetHeadIconIndex

As GScr_GetStatusIconIndex, for head icons.
=============
*/
int GScr_GetHeadIconIndex( const char *name ) {
	char cs[MAX_STRING_CHARS];
	int i;

	if ( !name[0] ) {
		return 0;
	}

	for ( i = 0; i < CS_HEADICONS_COUNT; i++ ) {
		trap_GetConfigstring( CS_HEADICONS + i, cs, sizeof( cs ) );
		if ( !Q_stricmp( cs, name ) ) {
			return i + 1;
		}
	}

	Scr_Error( va( "Head icon '%s' was not precached\n", name ) );
	return 0;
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

	dist = VectorDistance( a, b );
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
	trap_SendServerCommand( -1, 1, va( "o %s", Scr_GetString( 0 ) ) );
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

	trap_SendServerCommand( -1, 1, va( "p %i", fadeTime ) );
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

	trap_SendServerCommand( -1, 1, va( "q %f %i\n", volume, fadeTime ) );
}

/*
=============
Scr_PrecacheModel

Registers a model.  Only valid while the level is spawning.
=============
*/
void Scr_PrecacheModel( void ) {
	if ( !level.initializing ) {
		Scr_Error( "precacheModel must be called before any wait statements in the gametype or level script\n" );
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
		Scr_Error( "precacheShellShock must be called before any wait statements in the gametype or level script\n" );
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
		Scr_Error( "precacheItem must be called before any wait statements in the gametype or level script\n" );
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
Scr_GrenadeExplosionEffect

Plays a grenade explosion at a point, along with its concussion effect.
=============
*/
void Scr_GrenadeExplosionEffect( void ) {
	vec3_t origin;
	vec3_t up;
	vec3_t start;
	vec3_t end;
	trace_t trace;
	gentity_t   *tent;

	Scr_GetVector( 0, origin );
	VectorCopy( origin, start );
	start[2] += 1.0f;

	tent = G_TempEntity( start, EV_GRENADE_EXPLODE );

	VectorSet( up, 0.0, 0.0, 1.0 );
	tent->s.eventParm = DirToByte( up );

	VectorCopy( start, end );
	end[2] -= 17.0f;

	trap_Trace( &trace, start, vec3_origin, vec3_origin, end, ENTITYNUM_NONE, MASK_SOLID );
	tent->s.surfType = SURF_TYPE( trace.surfaceFlags );

	Concussive_fx( start );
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
	G_RadiusDamage( origin, NULL, &g_entities[ENTITYNUM_WORLD], damage, minDamage, radius, NULL, MOD_EXPLOSIVE );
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
		Scr_Error( "loadFx must be called before any wait statements in the gametype or level script, or on an already loaded effect\n" );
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
	gentity_t   *tent;
	char cs[MAX_STRING_CHARS];

	if ( Scr_GetNumParam() < 2 || Scr_GetNumParam() > 3 ) {
		Scr_Error( "USAGE: playFx <effect id from loadFx> <vector position of effect> <optional forward vector>" );
	}

	effectId = Scr_GetInt( 0 );
	Scr_GetVector( 1, origin );

	if ( Scr_GetNumParam() == 3 ) {
		Scr_GetVector( 2, forward );
		if ( VectorNormalize( forward ) == 0.0f ) {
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

	G_setfog( va( "%g %g %g %g %g %g %.0f", nearDist, farDist, density,
				  red, green, blue, transitionTime * 1000.0f ) );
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

/*
=============
GScr_IsPlayerNumber

Returns true if the number is a valid client number.
=============
*/
void GScr_IsPlayerNumber( void ) {
	int num;

	num = Scr_GetInt( 0 );
	if ( num < 0 || num >= MAX_CLIENTS ) {
		Scr_AddInt( 0 );
	} else {
		Scr_AddInt( 1 );
	}
}

/*
=============
GScr_SetWinningPlayer

The winner is kept in the CS_SCORES info string as the client number plus one,
0 for nobody.
=============
*/
void GScr_SetWinningPlayer( void ) {
	gentity_t   *ent;
	int winner;
	char cs[MAX_STRING_CHARS];
	const char  *value;
	const char  *old;

	ent = Scr_GetEntity( 0 );

	winner = ent->s.number + 1;

	trap_GetConfigstring( CS_SCORES, cs, sizeof( cs ) );
	value = va( "%i", winner );
	old = Info_ValueForKey( cs, "winner" );

	if ( !old || !value || Q_stricmp( old, value ) ) {
		Info_SetValueForKey( cs, "winner", value );
		trap_SetConfigstring( CS_SCORES, cs );
	}
}

/*
=============
GScr_SetWinningTeam

-2 is allies, -1 is axis, 0 is a draw.
=============
*/
void GScr_SetWinningTeam( void ) {
	unsigned short teamName;
	int winner;
	char cs[MAX_STRING_CHARS];
	const char  *value;
	const char  *old;

	teamName = Scr_GetConstString( 0 );

	if ( teamName == scr_const.allies ) {
		winner = -2;
	} else if ( teamName == scr_const.axis ) {
		winner = -1;
	} else if ( teamName == scr_const.none ) {
		winner = 0;
	} else {
		Scr_ParamError( 0, va( "Illegal team string '%s'. Must be allies, axis, or none.",
							   SL_ConvertToString( teamName ) ) );
		return;
	}

	trap_GetConfigstring( CS_SCORES, cs, sizeof( cs ) );
	value = va( "%i", winner );
	old = Info_ValueForKey( cs, "winner" );

	if ( !old || !value || Q_stricmp( old, value ) ) {
		Info_SetValueForKey( cs, "winner", value );
		trap_SetConfigstring( CS_SCORES, cs );
	}
}

/*
=============
GScr_Announcement

Prints an announcement on every client.
=============
*/
void GScr_Announcement( void ) {
	char string[MAX_STRING_CHARS];

	Scr_ConstructMessageString( 0, MESSAGE_ANNOUNCEMENT, string, sizeof( string ) );
	trap_SendServerCommand( -1, 0, va( "c \"%s\" 2", string ) );
}

/*
=============
GScr_ClientAnnouncement

Prints an announcement on one client.
=============
*/
void GScr_ClientAnnouncement( void ) {
	gentity_t   *ent;
	char string[MAX_STRING_CHARS];

	ent = Scr_GetEntity( 0 );

	Scr_ConstructMessageString( 1, MESSAGE_ANNOUNCEMENT, string, sizeof( string ) );
	trap_SendServerCommand( ent->s.number, 0, va( "c \"%s\" 2", string ) );
}

/*
=============
GScr_GetTeamScore

Returns the allies or axis team score.
=============
*/
void GScr_GetTeamScore( void ) {
	unsigned short teamName;

	teamName = Scr_GetConstString( 0 );

	if ( teamName != scr_const.allies && teamName != scr_const.axis ) {
		Scr_Error( va( "Illegal team string '%s'. Must be allies, or axis.",
					   SL_ConvertToString( teamName ) ) );
	}

	Scr_AddInt( teamName == scr_const.allies ? level.teamScores[TEAM_ALLIES]
											 : level.teamScores[TEAM_AXIS] );
}

/*
=============
GScr_SetTeamScore

Sets the allies or axis team score.
=============
*/
void GScr_SetTeamScore( void ) {
	unsigned short teamName;
	int score;

	teamName = Scr_GetConstString( 0 );
	if ( teamName != scr_const.allies && teamName != scr_const.axis ) {
		Scr_Error( va( "Illegal team string '%s'. Must be allies, or axis.",
					   SL_ConvertToString( teamName ) ) );
	}

	score = Scr_GetInt( 1 );

	if ( teamName == scr_const.allies ) {
		level.teamScores[TEAM_ALLIES] = score;
		trap_SetConfigstring( CS_TEAMSCORE_ALLIES, va( "%i", score ) );
	} else {
		level.teamScores[TEAM_AXIS] = score;
		trap_SetConfigstring( CS_TEAMSCORE_AXIS, va( "%i", score ) );
	}

	level.bUpdateScoresForIntermission = 1;
}

/*
=============
GScr_SetClientNameMode

Sets whether name changes take effect at once ("auto_change") or wait for
updateclientnames ("manual_change").
=============
*/
void GScr_SetClientNameMode( void ) {
	unsigned short mode;

	mode = Scr_GetConstString( 0 );
	if ( mode == scr_const.auto_change ) {
		level.manualNameChange = CLIENTNAMEMODE_AUTO;
	} else if ( mode == scr_const.manual_change ) {
		level.manualNameChange = CLIENTNAMEMODE_MANUAL;
	} else {
		Scr_Error( "Unknown mode" );
	}
}

/*
=============
GScr_UpdateClientNames

Applies the pending name change of every connected client.
=============
*/
void GScr_UpdateClientNames( void ) {
	int i;
	gclient_t   *client;
	char saved[32];

	if ( level.manualNameChange == CLIENTNAMEMODE_AUTO ) {
		Scr_Error( "Only works in [manual_change] mode" );
	}

	client = level.clients;
	for ( i = 0; i < level.maxclients; i++, client++ ) {
		if ( client->sess.connected == CON_CONNECTED && strcmp( client->sess.cs.name, client->sess.newnetname ) ) {
			Q_strncpyz( saved, client->sess.cs.name, sizeof( saved ) );
			Q_strncpyz( client->sess.cs.name, client->sess.newnetname, sizeof( client->sess.cs.name ) );
			ClientUserinfoChanged( i );
		}
	}
}

/*
=============
GScr_GetTeamPlayersAlive

Returns the number of living players on a team.
=============
*/
void GScr_GetTeamPlayersAlive( void ) {
	unsigned short teamName;
	team_t team;
	int count;
	int i;
	gentity_t   *ent;

	teamName = Scr_GetConstString( 0 );

	if ( teamName != scr_const.allies && teamName != scr_const.axis ) {
		Scr_Error( va( "Illegal team string '%s'. Must be allies, or axis.",
					   SL_ConvertToString( teamName ) ) );
	}

	if ( teamName == scr_const.allies ) {
		team = TEAM_ALLIES;
	} else {
		team = TEAM_AXIS;
	}

	count = 0;
	for ( i = 0; i < g_maxclients.integer; i++ ) {
		ent = &g_entities[i];
		if ( ent->inuse && ent->client->sess.cs.team == team && ent->health > 0 ) {
			count++;
		}
	}

	Scr_AddInt( count );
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
		if ( !stricmp( cs, name ) ) {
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

/*
=============
GScr_SetRightArc

Limits how far right the turret can turn, in degrees.
=============
*/
void GScr_SetRightArc( unsigned int entnum ) {
	turretInfo_t    *turretInfo;

	turretInfo = GetEntity( entnum )->pTurretInfo;
	if ( !turretInfo ) {
		Scr_Error( "entity is not a turret" );
	}

	turretInfo->arcmin[1] = -Scr_GetFloat( 0 );
	if ( turretInfo->arcmin[1] > 0 ) {
		turretInfo->arcmin[1] = 0;
	}
}

/*
=============
GScr_SetLeftArc

Limits how far left the turret can turn, in degrees.
=============
*/
void GScr_SetLeftArc( unsigned int entnum ) {
	turretInfo_t    *turretInfo;

	turretInfo = GetEntity( entnum )->pTurretInfo;
	if ( !turretInfo ) {
		Scr_Error( "entity is not a turret" );
	}

	turretInfo->arcmax[1] = Scr_GetFloat( 0 );
	if ( turretInfo->arcmax[1] < 0 ) {
		turretInfo->arcmax[1] = 0;
	}
}

/*
=============
GScr_SetTopArc

Limits how far up the turret can pitch, in degrees.
=============
*/
void GScr_SetTopArc( unsigned int entnum ) {
	turretInfo_t    *turretInfo;

	turretInfo = GetEntity( entnum )->pTurretInfo;
	if ( !turretInfo ) {
		Scr_Error( "entity is not a turret" );
	}

	turretInfo->arcmin[0] = -Scr_GetFloat( 0 );
	if ( turretInfo->arcmin[0] > 0 ) {
		turretInfo->arcmin[0] = 0;
	}
}

/*
=============
GScr_SetBottomArc

Limits how far down the turret can pitch, in degrees.
=============
*/
void GScr_SetBottomArc( unsigned int entnum ) {
	turretInfo_t    *turretInfo;

	turretInfo = GetEntity( entnum )->pTurretInfo;
	if ( !turretInfo ) {
		Scr_Error( "entity is not a turret" );
	}

	turretInfo->arcmax[0] = Scr_GetFloat( 0 );
	if ( turretInfo->arcmax[0] < 0 ) {
		turretInfo->arcmax[0] = 0;
	}
}

/*
=============
GScr_PlaceSpawnPoint

Drops the spawn point onto the floor and warns if it ends up in solid.
=============
*/
void GScr_PlaceSpawnPoint( unsigned int entnum ) {
	gentity_t   *ent;
	trace_t trace;
	vec3_t start;
	vec3_t end;

	ent = GetEntity( entnum );

	VectorCopy( ent->r.currentOrigin, start );
	VectorCopy( ent->r.currentOrigin, end );
	end[2] += 128.0f;
	trap_TraceCapsule( &trace, start, playerMins, playerMaxs, end, ent->s.number, MASK_CLIENTSOLID );

	VectorCopy( trace.endpos, start );
	VectorCopy( trace.endpos, end );
	end[2] -= 262144.0f;
	trap_TraceCapsule( &trace, start, playerMins, playerMaxs, end, ent->s.number, MASK_CLIENTSOLID );

	ent->s.groundEntityNum = trace.entityNum;

	VectorCopy( trace.endpos, start );
	trap_TraceCapsule( &trace, start, playerMins, playerMaxs, start, ent->s.number, MASK_CLIENTSOLID );

	if ( trace.allsolid ) {
		Com_Printf( "WARNING: Spawn point entity %i is in solid at (%i, %i, %i)\n",
					ent->s.number, (int)ent->r.currentOrigin[0], (int)ent->r.currentOrigin[1],
					(int)ent->r.currentOrigin[2] );
	}

	G_SetOrigin( ent, trace.endpos );
}

/*
=============
GScr_MapRestart

map_restart( [savepersist] )
=============
*/
void GScr_MapRestart( void ) {
	if ( level.finished != EXITREQUEST_NONE ) {
		Scr_Error( level.finished == EXITREQUEST_MAP_RESTART
				   ? "map_restart already called" : "exitlevel already called" );
	}
	level.finished = EXITREQUEST_MAP_RESTART;

	level.savepersist = 0;
	if ( Scr_GetNumParam() ) {
		level.savepersist = Scr_GetInt( 0 );
	}

	trap_SendConsoleCommand( EXEC_APPEND, "map_restart\n" );
}

/*
=============
GScr_ExitLevel

exitlevel( [savepersist] )

Ends the level and moves on to the next map.
=============
*/
void GScr_ExitLevel( void ) {
	if ( level.finished != EXITREQUEST_NONE ) {
		Scr_Error( level.finished == EXITREQUEST_MAP_RESTART
				   ? "map_restart already called" : "exitlevel already called" );
	}
	level.finished = EXITREQUEST_EXITLEVEL;

	level.savepersist = 0;
	if ( Scr_GetNumParam() ) {
		level.savepersist = Scr_GetInt( 0 );
	}

	ExitLevel();
}

/*
=============
GScr_AddTestClient

Adds a bot client and returns its entity.
=============
*/
void GScr_AddTestClient( void ) {
	gentity_t   *ent;

	ent = trap_AddTestClient();
	if ( ent ) {
		Scr_AddEntity( ent );
	}
}

/*
=============
GScr_MakeCvarServerInfo

Registers a cvar so that it shows in the server info.
=============
*/
void GScr_MakeCvarServerInfo( void ) {
	const char  *name;
	const char  *value;
	char message[MAX_STRING_CHARS];
	char cleaned[MAX_STRING_CHARS];
	int i;
	char c;

	name = Scr_GetString( 0 );

	if ( Scr_GetType( 1 ) == VAR_LOCALIZED_STRING ) {
		Scr_ConstructMessageString( 1, MESSAGE_CVAR_VALUE, message, sizeof( message ) );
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

	trap_Cvar_Register( NULL, name, value, CVAR_WOLFINFO );
}

/*
=============
GScr_SetArchive

Turns the server's snapshot archive (used by the killcam) on or off.
=============
*/
void GScr_SetArchive( void ) {
	trap_SetArchive( Scr_GetBool( 0 ) );
}

/*
=============
Scr_Prof_Begin

Script profiling is disabled.
=============
*/
void Scr_Prof_Begin( void ) {
}

/*
=============
Scr_Prof_End
=============
*/
void Scr_Prof_End( void ) {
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
	{ "print",                          print,                              1 },
	{ "println",                        println,                            1 },
	{ "iprintln",                       iprintln,                           0 },
	{ "iprintlnbold",                   iprintlnbold,                       0 },
	{ "print3d",                        GScr_print3d,                       0 },
	{ "line",                           GScr_line,                          0 },
	{ "getent",                         Scr_GetEnt,                         0 },
	{ "getentarray",                    Scr_GetEntArray,                    0 },
	{ "spawn",                          GScr_Spawn,                         0 },
	{ "spawnturret",                    GScr_SpawnTurret,                   0 },
	{ "precacheturret",                 GScr_PrecacheTurret,                0 },
	{ "spawnstruct",                    Scr_Import_AddStruct,               0 },
	{ "assert",                         GScr_Assert,                        1 },
	{ "isdefined",                      GScr_IsDefined,                     0 },
	{ "isalive",                        GScr_IsAlive,                       0 },
	{ "getcvar",                        GScr_GetCvar,                       0 },
	{ "getcvarint",                     GScr_GetCvarInt,                    0 },
	{ "getcvarfloat",                   GScr_GetCvarFloat,                  0 },
	{ "setcvar",                        GScr_SetCvar,                       0 },
	{ "gettime",                        GScr_GetTime,                       0 },
	{ "getentbynum",                    Scr_GetEntByNum,                    0 },
	{ "getweaponmodel",                 Scr_GetWeaponModel,                 0 },
	{ "getweaponclassname",             Scr_GetWeaponClassname,             0 },
	{ "getanimlength",                  GScr_GetAnimLength,                 0 },
	{ "animhasnotetrack",               GScr_AnimHasNotetrack,              0 },
	{ "getbrushmodelcenter",            GScr_GetBrushModelCenter,           0 },
	{ "objective_add",                  Scr_Objective_Add,                  0 },
	{ "objective_delete",               Scr_Objective_Delete,               0 },
	{ "objective_state",                Scr_Objective_State,                0 },
	{ "objective_icon",                 Scr_Objective_Icon,                 0 },
	{ "objective_position",             Scr_Objective_Position,             0 },
	{ "objective_onentity",             Scr_Objective_OnEntity,             0 },
	{ "objective_current",              Scr_Objective_Current,              0 },
	{ "bullettrace",                    Scr_BulletTrace,                    0 },
	{ "getmovedelta",                   GScr_GetMoveDelta,                  0 },
	{ "getangledelta",                  GScr_GetAngleDelta,                 0 },
	{ "randomint",                      Scr_RandomInt,                      0 },
	{ "randomfloat",                    Scr_RandomFloat,                    0 },
	{ "randomintrange",                 Scr_RandomIntRange,                 0 },
	{ "randomfloatrange",               Scr_RandomFloatRange,               0 },
	{ "sin",                            GScr_sin,                           0 },
	{ "cos",                            GScr_cos,                           0 },
	{ "tan",                            GScr_tan,                           0 },
	{ "asin",                           GScr_asin,                          0 },
	{ "acos",                           GScr_acos,                          0 },
	{ "atan",                           GScr_atan,                          0 },
	{ "distance",                       Scr_Distance,                       0 },
	{ "distancesquared",                Scr_DistanceSquared,                0 },
	{ "length",                         Scr_Length,                         0 },
	{ "lengthsquared",                  Scr_LengthSquared,                  0 },
	{ "closer",                         Scr_Closer,                         0 },
	{ "vectordot",                      Scr_VectorDot,                      0 },
	{ "vectornormalize",                Scr_VectorNormalize,                0 },
	{ "vectortoangles",                 Scr_VectorToAngles,                 0 },
	{ "anglestoup",                     Scr_AnglesToUp,                     0 },
	{ "anglestoright",                  Scr_AnglesToRight,                  0 },
	{ "anglestoforward",                Scr_AnglesToForward,                0 },
	{ "musicplay",                      Scr_MusicPlay,                      0 },
	{ "musicstop",                      Scr_MusicStop,                      0 },
	{ "soundfade",                      Scr_SoundFade,                      0 },
	{ "ambientplay",                    Scr_AmbientPlay,                    0 },
	{ "ambientstop",                    Scr_AmbientStop,                    0 },
	{ "precachemodel",                  Scr_PrecacheModel,                  0 },
	{ "precacheshellshock",             Scr_PrecacheShellShock,             0 },
	{ "precacheitem",                   Scr_PrecacheItem,                   0 },
	{ "precacheshader",                 Scr_PrecacheShader,                 0 },
	{ "precachestring",                 Scr_PrecacheString,                 0 },
	{ "loadfx",                         Scr_LoadFX,                         0 },
	{ "playfx",                         Scr_PlayFX,                         0 },
	{ "playfxontag",                    Scr_PlayFXOnTag,                    0 },
	{ "playloopedfx",                   Scr_PlayLoopedFX,                   0 },
	{ "setcullfog",                     Scr_SetLinearFog,                   0 },
	{ "setexpfog",                      Scr_SetExponentialFog,              0 },
	{ "grenadeexplosioneffect",         Scr_GrenadeExplosionEffect,         0 },
	{ "radiusdamage",                   GScr_RadiusDamage,                  0 },
	{ "setplayerignoreradiusdamage",    GScr_SetPlayerIgnoreRadiusDamage,   0 },
	{ "getnumparts",                    GScr_GetNumParts,                   0 },
	{ "getpartname",                    GScr_GetPartName,                   0 },
	{ "earthquake",                     GScr_Earthquake,                    0 },
	{ "newhudelem",                     GScr_NewHudElem,                    0 },
	{ "newclienthudelem",               GScr_NewClientHudElem,              0 },
	{ "newteamhudelem",                 GScr_NewTeamHudElem,                0 },
	{ "resettimeout",                   Scr_Import_ResetTimeout,            0 },
	{ "isplayer",                       GScr_IsPlayer,                      0 },
	{ "isplayernumber",                 GScr_IsPlayerNumber,                0 },
	{ "setwinningplayer",               GScr_SetWinningPlayer,              0 },
	{ "setwinningteam",                 GScr_SetWinningTeam,                0 },
	{ "announcement",                   GScr_Announcement,                  0 },
	{ "clientannouncement",             GScr_ClientAnnouncement,            0 },
	{ "getteamscore",                   GScr_GetTeamScore,                  0 },
	{ "setteamscore",                   GScr_SetTeamScore,                  0 },
	{ "setclientnamemode",              GScr_SetClientNameMode,             0 },
	{ "updateclientnames",              GScr_UpdateClientNames,             0 },
	{ "getteamplayersalive",            GScr_GetTeamPlayersAlive,           0 },
	{ "objective_team",                 GScr_Objective_Team,                0 },
	{ "logprint",                       GScr_LogPrint,                      0 },
	{ "worldentnumber",                 GScr_WorldEntNumber,                0 },
	{ "obituary",                       GScr_Obituary,                      0 },
	{ "positionwouldtelefrag",          GScr_positionWouldTelefrag,         0 },
	{ "getstarttime",                   GScr_getStartTime,                  0 },
	{ "precachemenu",                   GScr_PrecacheMenu,                  0 },
	{ "precachestatusicon",             GScr_PrecacheStatusIcon,            0 },
	{ "precacheheadicon",               GScr_PrecacheHeadIcon,              0 },
	{ "map_restart",                    GScr_MapRestart,                    0 },
	{ "exitlevel",                      GScr_ExitLevel,                     0 },
	{ "addtestclient",                  GScr_AddTestClient,                 0 },
	{ "makecvarserverinfo",             GScr_MakeCvarServerInfo,            0 },
	{ "setarchive",                     GScr_SetArchive,                    0 },
	{ "prof_begin",                     Scr_Prof_Begin,                     0 },
	{ "prof_end",                       Scr_Prof_End,                       0 }
};

static BuiltinMethodDef scr_methods[] = {
	{ "attach",                         ScrCmd_attach },
	{ "detach",                         ScrCmd_detach },
	{ "detachall",                      ScrCmd_detachAll },
	{ "getattachsize",                  ScrCmd_GetAttachSize },
	{ "getattachmodelname",             ScrCmd_GetAttachModelName },
	{ "getattachtagname",               ScrCmd_GetAttachTagName },
	{ "getattachignorecollision",       ScrCmd_GetAttachIgnoreCollision },
	{ "linkto",                         ScrCmd_LinkTo },
	{ "unlink",                         ScrCmd_Unlink },
	{ "enablelinkto",                   ScrCmd_EnableLinkTo },
	{ "getorigin",                      ScrCmd_GetOrigin },
	{ "getstance",                      ScrCmd_GetStance },
	{ "geteye",                         ScrCmd_GetEye },
	{ "useby",                          ScrCmd_UseBy },
	{ "istouching",                     ScrCmd_IsTouching },
	{ "lockdoor",                       ScrCmd_LockDoor },
	{ "unlockdoor",                     ScrCmd_UnlockDoor },
	{ "isdoorlocked",                   ScrCmd_IsDoorLocked },
	{ "playsound",                      ScrCmd_PlaySound },
	{ "playloopsound",                  ScrCmd_PlayLoopSound },
	{ "stoploopsound",                  ScrCmd_StopLoopSound },
	{ "delete",                         ScrCmd_Delete },
	{ "setmodel",                       ScrCmd_SetModel },
	{ "getnormalhealth",                ScrCmd_GetNormalHealth },
	{ "setnormalhealth",                ScrCmd_SetNormalHealth },
	{ "show",                           ScrCmd_Show },
	{ "hide",                           ScrCmd_Hide },
	{ "setcontents",                    ScrCmd_SetContents },
	{ "setcursorhint",                  GScr_SetCursorHint },
	{ "sethintstring",                  GScr_SetHintString },
	{ "shellshock",                     GScr_ShellShock },
	{ "stopshellshock",                 GScr_StopShellShock },
	{ "viewkick",                       GScr_ViewKick },
	{ "localtoworldcoords",             GScr_LocalToWorldCoords },
	{ "setrightarc",                    GScr_SetRightArc },
	{ "setleftarc",                     GScr_SetLeftArc },
	{ "settoparc",                      GScr_SetTopArc },
	{ "setbottomarc",                   GScr_SetBottomArc },
	{ "getentitynumber",                GScr_GetEntityNumber },
	{ "enablegrenadetouchdamage",       GScr_EnableGrenadeTouchDamage },
	{ "disablegrenadetouchdamage",      GScr_DisableGrenadeTouchDamage },
	{ "enablegrenadebounce",            GScr_EnableGrenadeBounce },
	{ "disablegrenadebounce",           GScr_DisableGrenadeBounce },
	{ "placespawnpoint",                GScr_PlaceSpawnPoint }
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

	for ( i = 0; i < sizeof( scr_methods ) / sizeof( scr_methods[0] ); i++ ) {
		if ( !strcmp( *pName, scr_methods[i].actionString ) ) {
			*pName = scr_methods[i].actionString;
			return scr_methods[i].actionFunc;
		}
	}

	return NULL;
}

/*
=============
Scr_GetMethod

Looks up a builtin method by name, checking the player, script entity and
hud elem tables before the generic one.
=============
*/
BuiltinMethod Scr_GetMethod( const char **pName, int *pDeveloper ) {
	BuiltinMethod method;

	*pDeveloper = 0;

	method = Player_GetMethod( pName );
	if ( method ) {
		return method;
	}

	method = ScriptEnt_GetMethod( pName );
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

Field setter for "origin": moves the entity and relinks it.
=============
*/
void Scr_SetOrigin( gentity_t *ent, int fieldnum ) {
	vec3_t origin;

	Scr_GetVector( 0, origin );

	G_SetOrigin( ent, origin );

	if ( ent->r.linked ) {
		trap_LinkEntity( ent );
	}
}

/*
=============
Scr_SetAngles

Field setter for "angles".
=============
*/
void Scr_SetAngles( gentity_t *ent, int fieldnum ) {
	vec3_t angles;

	Scr_GetVector( 0, angles );

	G_SetAngle( ent, angles );
}

/*
=============
Scr_SetHealth

Field setter for "health".  Non-player entities get the same max health.
=============
*/
void Scr_SetHealth( gentity_t *ent, int fieldnum ) {
	int health;

	health = Scr_GetInt( 0 );
	ent->health = health;

	if ( ent->client ) {
		ent->client->ps.stats[STAT_HEALTH] = health;
	} else {
		ent->maxHealth = health;
	}
}

/*
=============
GScr_AddVector

Pushes a vector, or undefined for NULL.
=============
*/
void GScr_AddVector( const float *value ) {
	if ( value ) {
		Scr_AddVector( value );
	} else {
		Scr_AddUndefined();
	}
}

/*
=============
GScr_AddEntity

Pushes an entity, or undefined for NULL.
=============
*/
void GScr_AddEntity( gentity_t *ent ) {
	if ( ent ) {
		Scr_AddEntity( ent );
	} else {
		Scr_AddUndefined();
	}
}

/*
=============
Scr_ParseGameTypeList

Builds the game type list from maps/mp/gametypes: one entry per .gsc that does
not start with an underscore, with the display name and the team flag taken
from the matching .txt.
=============
*/
void Scr_ParseGameTypeList( void ) {
	char fileList[4096];
	char buffer[MAX_STRING_CHARS];
	char        *text;
	const char  *token;
	const char  *name;
	char        *ext;
	fileHandle_t f;
	int numFiles;
	int count;
	int i;
	int len;
	int fileLen;

	count = 0;
	memset( g_scr_data.gametype.list, 0, sizeof( g_scr_data.gametype.list ) );

	numFiles = trap_FS_GetFileList( "maps/mp/gametypes", "gsc", fileList, sizeof( fileList ) );
	name = fileList;

	for ( i = 0; i < numFiles; i++ ) {
		len = strlen( name );

		if ( name[0] == '_' ) {
			name += len + 1;
			continue;
		}

		ext = (char *)&name[len - 4];
		if ( !Q_stricmp( ext, ".gsc" ) ) {
			*ext = 0;
		}

		if ( count == MAX_GAMETYPES ) {
			G_Printf( "Too many game type scripts found! Only loading the first %i\n",
					  MAX_GAMETYPES - 1 );
			break;
		}

		g_scr_data.gametype.list[count].pszScript = trap_Hunk_AllocLowInternal( strlen( name ) );
		strcpy( g_scr_data.gametype.list[count].pszScript, name );
		strlwr( g_scr_data.gametype.list[count].pszScript );

		fileLen = trap_FS_FOpenFile( va( "maps/mp/gametypes/%s.txt", name ), &f, FS_READ );

		if ( fileLen <= 0 || fileLen >= MAX_STRING_CHARS ) {
			if ( fileLen <= 0 ) {
				Com_Printf( "WARNING: Could not load GameType description file %s for gametype %s\n",
							va( "maps/mp/gametypes/%s.txt", name ), name );
			} else {
				Com_Printf( "WARNING: GameType description file %s is too big to load.\n",
							va( "maps/mp/gametypes/%s.txt", name ) );
			}
			g_scr_data.gametype.list[count].pszName = g_scr_data.gametype.list[count].pszScript;
			g_scr_data.gametype.list[count].bTeamBased = 0;
		} else {
			memset( buffer, 0, sizeof( buffer ) );
			trap_FS_Read( buffer, fileLen, f );

			text = buffer;
			token = Com_Parse( &text );
			g_scr_data.gametype.list[count].pszName = trap_Hunk_AllocLowInternal( strlen( token ) );
			strcpy( g_scr_data.gametype.list[count].pszName, token );

			token = Com_Parse( &text );
			if ( token && !Q_stricmp( token, "team" ) ) {
				g_scr_data.gametype.list[count].bTeamBased = 1;
			} else {
				g_scr_data.gametype.list[count].bTeamBased = 0;
			}
		}

		if ( fileLen > 0 ) {
			trap_FS_FCloseFile( f );
		}

		count++;
		name += len + 1;
	}

	g_scr_data.gametype.iNumGameTypes = count;
}

/*
=============
Scr_GetGameTypeNameForScript

Returns the game type's display name, or NULL for an unknown game type.
=============
*/
const char *Scr_GetGameTypeNameForScript( const char *gameType ) {
	int i;

	for ( i = 0; i < g_scr_data.gametype.iNumGameTypes; i++ ) {
		if ( !Q_stricmp( g_scr_data.gametype.list[i].pszScript, gameType ) ) {
			return g_scr_data.gametype.list[i].pszName;
		}
	}

	return NULL;
}

/*
=============
Scr_IsValidGameType
=============
*/
qboolean Scr_IsValidGameType( const char *gameType ) {
	return Scr_GetGameTypeNameForScript( gameType ) != NULL;
}

/*
=============
Scr_LoadGameType

Runs the game type script's main().
=============
*/
void Scr_LoadGameType( void ) {
	Scr_FreeThread( Scr_ExecThread( g_scr_data.gametype.main, 0 ) );
}

/*
=============
Scr_StartupGameType

Calls CodeCallback_StartGameType.
=============
*/
void Scr_StartupGameType( void ) {
	Scr_FreeThread( Scr_ExecThread( g_scr_data.gametype.startupgametype, 0 ) );
}

/*
=============
Scr_PlayerConnect

Calls CodeCallback_PlayerConnect on the player.
=============
*/
void Scr_PlayerConnect( gentity_t *ent ) {

	Scr_FreeThread( Scr_ExecEntThread( ent, g_scr_data.gametype.playerconnect, 0 ) );
}

/*
=============
Scr_PlayerDisconnect

Calls CodeCallback_PlayerDisconnect on the player.
=============
*/
void Scr_PlayerDisconnect( gentity_t *ent ) {

	Scr_FreeThread( Scr_ExecEntThread( ent, g_scr_data.gametype.playerdisconnect, 0 ) );
}

/*
=============
Scr_PlayerDamage

CodeCallback_PlayerDamage( eInflictor, eAttacker, iDamage, iDFlags,
                           sMeansOfDeath, sWeapon, vPoint, vDir, sHitLoc )
=============
*/
void Scr_PlayerDamage( gentity_t *self, gentity_t *inflictor, gentity_t *attacker,
					   int damage, int dflags, int mod, int weapon, const vec3_t point,
					   const vec3_t dir, int hitLoc ) {

	Scr_AddConstString( G_GetHitLocationString( hitLoc ) );

	GScr_AddVector( dir );
	GScr_AddVector( point );

	Scr_AddString( BG_GetInfoForWeapon( weapon )->szInternalName );

	if ( mod >= 0 && mod < sizeof( modNames ) / sizeof( modNames[0] ) ) {
		Scr_AddString( modNames[mod] );
	} else {
		Scr_AddString( "badMOD" );
	}

	Scr_AddInt( dflags );
	Scr_AddInt( damage );

	GScr_AddEntity( attacker );
	GScr_AddEntity( inflictor );

	Scr_FreeThread( Scr_ExecEntThread( self, g_scr_data.gametype.playerdamage, 9 ) );
}

/*
=============
Scr_PlayerKilled

CodeCallback_PlayerKilled( eInflictor, eAttacker, iDamage, sMeansOfDeath,
                           sWeapon, vDir, sHitLoc )
=============
*/
void Scr_PlayerKilled( gentity_t *self, gentity_t *inflictor, gentity_t *attacker,
					   int damage, int mod, int weapon, const float *dir, int hitLoc ) {

	Scr_AddConstString( G_GetHitLocationString( hitLoc ) );

	GScr_AddVector( dir );

	Scr_AddString( BG_GetInfoForWeapon( weapon )->szInternalName );

	if ( mod >= 0 && mod < sizeof( modNames ) / sizeof( modNames[0] ) ) {
		Scr_AddString( modNames[mod] );
	} else {
		Scr_AddString( "badMOD" );
	}

	Scr_AddInt( damage );

	GScr_AddEntity( attacker );
	GScr_AddEntity( inflictor );

	Scr_FreeThread( Scr_ExecEntThread( self, g_scr_data.gametype.playerkilled, 7 ) );
}

/*
=============
Scr_LoadRead

Multiplayer has no savegames, so there is nothing to read.
=============
*/
int Scr_LoadRead( int len ) {
	return 0;
}
