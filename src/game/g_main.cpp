// g_main.cpp -- the game module's entry point, frame and level management

#include <float.h>

#include "g_local.h"
#include "bg_local.h"

// the friendly overlay: the friendly the player looks at
#define CS_FRIENDLY_NAME        12
#define CS_FRIENDLY_HEALTH      13
#define CS_FRIENDLY_WEAPON      14

// the friendly in the line of fire won't step aside for the player
#define PMF_FRIENDLY_BLOCKING   0x00800000


// short names for g_scr_data fields
#define g_actorAnims        ( g_scr_data.generic_human )
#define g_actorXAnimTrees   ( g_scr_data.actorXAnimTrees )
#define g_actorCorpseInfo   ( g_scr_data.actorCorpseInfo )
#define g_predictionTree    ( g_scr_data.predictionTree )
#define g_predictionSave    ( g_scr_data.predictionSave )

// short names for level fields
#define level_pathsInitialized      ( level.bPathsInitialized )
#define level_pathsValid            ( level.bPathsValid )
#define level_spawningFromBsp       ( level.bSpawningFromBsp )
#define level_predictionCount       ( level.iPredictionCount )
#define level_drawCompassFriendlies ( level.bDrawCompassFriendlies )
#define level_compassIndex          ( level.actorInfoIndex )
#define level_proneInfo             ( level.actorProneInfo )
#define level_actorFriendlyValid    ( level.actorFriendlyValid )
#define level_compassTankValid      ( level.compassTankValid )

void        BG_SetupWeaponInfo( void );
void        GScr_LoadScripts( void );
void        G_InitObjectives( void );
void        G_LoadPersistent( void );
qboolean    G_PreLoadGame( qboolean loadingRestart, int checksum );
int         G_InitLoadGame( int checksum );
void        G_LoadGame( int checksum );
qboolean    G_LoadErrorCleanup( void );

typedef struct {
	gentity_t   *ent;
	float score;
} useList_t;

level_locals_t level;

gentity_t g_entities[MAX_GENTITIES];
gclient_t g_clients[MAX_CLIENTS_SP];
sentient_t g_sentients[MAX_SENTIENTS];
actor_t g_actors[MAX_ACTORS];

vmCvar_t g_cheats;
vmCvar_t g_gameskill;
vmCvar_t g_reloading;
vmCvar_t g_speed;
vmCvar_t g_gravity;
vmCvar_t g_knockback;
vmCvar_t g_weaponRespawn;
vmCvar_t g_weaponAmmoPools;
vmCvar_t g_debugMove;
vmCvar_t g_debugProneCheck;
vmCvar_t g_debugProneCheckDepthCheck;
vmCvar_t g_debugDamage;
vmCvar_t g_debugBullets;
vmCvar_t g_vehicleDrawPath;
vmCvar_t g_vehicleDebug;
vmCvar_t g_vehicleTexScrollScale;
vmCvar_t g_listEntity;
vmCvar_t g_developer;
vmCvar_t pmove_fixed;
vmCvar_t pmove_msec;
vmCvar_t g_entinfo;
vmCvar_t g_entinfo_maxdist;
vmCvar_t g_entinfo_scale;
vmCvar_t g_drawEntBBoxes;
vmCvar_t g_ai;
vmCvar_t g_spawnai;
vmCvar_t ai_corpseCount;
vmCvar_t ai_showNodes;
vmCvar_t ai_showNodesDist;
vmCvar_t ai_showNearestNode;
vmCvar_t ai_showFriendlyChains;
vmCvar_t ai_showVisData;
vmCvar_t ai_showVisDataDist;
vmCvar_t ai_debugCoverEntityNum;
vmCvar_t ai_showBadPlaces;
vmCvar_t ai_showDodge;
vmCvar_t ai_noDodge;
vmCvar_t ai_debugMayMove;
vmCvar_t ai_showPaths;
vmCvar_t ai_debugFindPath;
vmCvar_t ai_debugAnimDeltas;
vmCvar_t ai_ShowCanshootChecks;
vmCvar_t ai_debugThreat;
vmCvar_t ai_badPathSpam;
vmCvar_t ai_playerNearAccuracy;
vmCvar_t ai_playerNearRange;
vmCvar_t ai_playerFarAccuracy;
vmCvar_t ai_playerFarRange;
vmCvar_t com_dumpingdxf;
vmCvar_t bg_viewheight_standing;
vmCvar_t bg_viewheight_crouched;
vmCvar_t bg_viewheight_prone;
vmCvar_t bg_duck2prone_time;
vmCvar_t bg_prone2duck_time;
vmCvar_t bg_ladder_yawcap;
vmCvar_t bg_prone_yawcap;
vmCvar_t bg_prone_softyawedge;
vmCvar_t bg_foliagesnd_minspeed;
vmCvar_t bg_foliagesnd_maxspeed;
vmCvar_t bg_foliagesnd_slowinterval;
vmCvar_t bg_foliagesnd_fastinterval;
vmCvar_t bg_foliagesnd_resetinterval;
vmCvar_t bg_fallDamageMinHeight;
vmCvar_t bg_fallDamageMaxHeight;
vmCvar_t bg_debugWeaponAnim;
vmCvar_t bg_debugWeaponState;
vmCvar_t g_bounds_width;
vmCvar_t g_bounds_height_standing;
vmCvar_t g_player_maxhealth;
vmCvar_t g_NoScriptSpam;
vmCvar_t g_connectpaths;
vmCvar_t g_ignorePathErrors;
vmCvar_t g_playerTrailTime;
vmCvar_t g_accuracyStanceProneMod;
vmCvar_t g_accuracyStanceCrouchMod;
vmCvar_t g_dumpAnims;
vmCvar_t ai_NoCriticalSections;
vmCvar_t ai_disableSpawn;
vmCvar_t cg_weaponSelect;
vmCvar_t cg_weaponSelectTime;
vmCvar_t cl_stance;
vmCvar_t cl_run;
vmCvar_t cg_deadscreen_backdrop;
vmCvar_t cg_deadscreen_levelname;
vmCvar_t cg_victoryscreen_backdrop;
vmCvar_t cg_victoryscreen_levelname;
vmCvar_t g_changelevel_time;
vmCvar_t g_lastSaveGame;
vmCvar_t g_internalSaveGame;
vmCvar_t g_friendlyfireDist;
vmCvar_t g_friendlyfireUseDist;
vmCvar_t g_friendlyfireUseTime;
vmCvar_t g_useholdtime;
vmCvar_t g_useGear;
vmCvar_t g_languagewarnings;
vmCvar_t g_languagewarningsaserrors;

typedef struct {
	vmCvar_t    *vmCvar;
	char        *cvarName;
	char        *defaultString;
	int cvarFlags;
	int modificationCount;          // for tracking changes
	qboolean trackChange;           // track this variable, and announce if changed
} cvarTable_t;

static cvarTable_t gameCvarTable[] = {
	{ &g_cheats,                     "sv_cheats",                     "",              0, 0, qfalse },
	{ NULL,                          "gamename",                      "main",          CVAR_SERVERINFO | CVAR_ROM, 0, qfalse },
	{ NULL,                          "gamedate",                      "Mar  2 2004",   CVAR_ROM, 0, qfalse },
	{ NULL,                          "sv_mapname",                    "",              CVAR_SERVERINFO | CVAR_ROM, 0, qfalse },
	{ &g_gameskill,                  "g_gameskill",                   "1",             CVAR_SERVERINFO | CVAR_LATCH | CVAR_ROM, 0, qfalse },
	{ &g_reloading,                  "g_reloading",                   "0",             CVAR_ROM, 0, qfalse },
	{ &g_speed,                      "g_speed",                       "190",           0, 0, qtrue },
	{ &g_gravity,                    "g_gravity",                     "800",           0, 0, qtrue },
	{ &g_knockback,                  "g_knockback",                   "1000",          0, 0, qtrue },
	{ &g_weaponRespawn,              "g_weaponrespawn",               "5",             0, 0, qtrue },
	{ &g_weaponAmmoPools,            "g_weaponAmmoPools",             "0",             0, 0, qtrue },
	{ &g_debugMove,                  "g_debugMove",                   "0",             0, 0, qfalse },
	{ &g_debugProneCheck,            "g_debugProneCheck",             "0",             0, 0, qfalse },
	{ &g_debugProneCheckDepthCheck,  "g_debugProneCheckDepthCheck",   "1",             0, 0, qfalse },
	{ &g_debugDamage,                "g_debugDamage",                 "0",             0, 0, qfalse },
	{ &g_debugBullets,               "g_debugBullets",                "0",             CVAR_CHEAT, 0, qfalse },
	{ &g_vehicleDrawPath,            "g_vehicleDrawPath",             "0",             CVAR_CHEAT, 0, qfalse },
	{ &g_vehicleDebug,               "g_vehicleDebug",                "0",             CVAR_CHEAT, 0, qfalse },
	{ &g_vehicleTexScrollScale,      "g_vehicleTexScrollScale",       "0",             CVAR_CHEAT, 0, qfalse },
	{ &g_listEntity,                 "g_listEntity",                  "0",             0, 0, qfalse },
	{ &g_developer,                  "developer",                     "0",             CVAR_TEMP, 0, qfalse },
	{ &pmove_fixed,                  "pmove_fixed",                   "0",             CVAR_SYSTEMINFO, 0, qfalse },
	{ &pmove_msec,                   "pmove_msec",                    "8",             CVAR_SYSTEMINFO, 0, qfalse },
	{ &g_entinfo,                    "g_entinfo",                     "0",             CVAR_CHEAT, 0, qfalse },
	{ &g_entinfo_maxdist,            "g_entinfo_maxdist",             "2048",          CVAR_CHEAT, 0, qfalse },
	{ &g_entinfo_scale,              "g_entinfo_scale",               "1",             CVAR_CHEAT, 0, qfalse },
	{ &g_drawEntBBoxes,              "g_drawEntBBoxes",               "0",             CVAR_CHEAT, 0, qfalse },
	{ &g_ai,                         "g_ai",                          "1",             CVAR_CHEAT, 0, qfalse },
	{ &g_spawnai,                    "g_spawnai",                     "1",             CVAR_LATCH | CVAR_CHEAT, 0, qfalse },
	{ &ai_corpseCount,               "ai_corpseCount",                "5",             CVAR_ARCHIVE, 0, qfalse },
	{ &ai_showNodes,                 "ai_showNodes",                  "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_showNodesDist,             "ai_showNodesDist",              "384",           CVAR_CHEAT, 0, qfalse },
	{ &ai_showNearestNode,           "ai_showNearestNode",            "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_showFriendlyChains,        "ai_showFriendlyChains",         "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_showVisData,               "ai_showVisData",                "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_showVisDataDist,           "ai_showVisDataDist",            "1000",          CVAR_CHEAT, 0, qfalse },
	{ &ai_debugCoverEntityNum,       "ai_debugCoverEntityNum",        "-6969",         CVAR_CHEAT, 0, qfalse },
	{ &ai_showBadPlaces,             "ai_showBadPlaces",              "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_showDodge,                 "ai_showDodge",                  "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_noDodge,                   "ai_noDodge",                    "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_debugMayMove,              "ai_debugMayMove",               "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_showPaths,                 "ai_showPaths",                  "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_debugFindPath,             "ai_debugFindPath",              "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_debugAnimDeltas,           "ai_debugAnimDeltas",            "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_ShowCanshootChecks,        "ai_ShowCanshootChecks",         "0",             CVAR_ARCHIVE, 0, qfalse },
	{ &ai_debugThreat,               "ai_debugThreat",                "0",             CVAR_CHEAT, 0, qfalse },
	{ &ai_badPathSpam,               "ai_badPathSpam",                "0",             CVAR_ARCHIVE, 0, qfalse },
	{ &ai_playerNearAccuracy,        "ai_playerNearAccuracy",         "0.5",           0, 0, qfalse },
	{ &ai_playerNearRange,           "ai_playerNearRange",            "800",           0, 0, qfalse },
	{ &ai_playerFarAccuracy,         "ai_playerFarAccuracy",          "0.1",           0, 0, qfalse },
	{ &ai_playerFarRange,            "ai_playerFarRange",             "2000",          0, 0, qfalse },
	{ &com_dumpingdxf,               "com_dumpingdxf",                "0",             0, 0, qfalse },
	{ &bg_viewheight_standing,       "bg_viewheight_standing",        "60",            CVAR_CHEAT, 0, qfalse },
	{ &bg_viewheight_crouched,       "bg_viewheight_crouched",        "40",            CVAR_CHEAT, 0, qfalse },
	{ &bg_viewheight_prone,          "bg_viewheight_prone",           "11",            CVAR_CHEAT, 0, qfalse },
	{ &bg_duck2prone_time,           "bg_duck2prone_time",            "400",           CVAR_CHEAT, 0, qfalse },
	{ &bg_prone2duck_time,           "bg_prone2duck_time",            "400",           CVAR_CHEAT, 0, qfalse },
	{ &bg_ladder_yawcap,             "bg_ladder_yawcap",              "100",           CVAR_CHEAT, 0, qfalse },
	{ &bg_prone_yawcap,              "bg_prone_yawcap",               "85",            CVAR_CHEAT, 0, qfalse },
	{ &bg_prone_softyawedge,         "bg_prone_softyawedge",          "1",             CVAR_CHEAT, 0, qfalse },
	{ &bg_foliagesnd_minspeed,       "bg_foliagesnd_minspeed",        "40",            CVAR_CHEAT, 0, qfalse },
	{ &bg_foliagesnd_maxspeed,       "bg_foliagesnd_maxspeed",        "180",           CVAR_CHEAT, 0, qfalse },
	{ &bg_foliagesnd_slowinterval,   "bg_foliagesnd_slowinterval",    "1500",          CVAR_CHEAT, 0, qfalse },
	{ &bg_foliagesnd_fastinterval,   "bg_foliagesnd_fastinterval",    "500",           CVAR_CHEAT, 0, qfalse },
	{ &bg_foliagesnd_resetinterval,  "bg_foliagesnd_resetinterval",   "500",           CVAR_CHEAT, 0, qfalse },
	{ &bg_fallDamageMinHeight,       "bg_fallDamageMinHeight",        "256",           CVAR_SYSTEMINFO | CVAR_CHEAT, 0, qfalse },
	{ &bg_fallDamageMaxHeight,       "bg_fallDamageMaxHeight",        "480",           CVAR_SYSTEMINFO | CVAR_CHEAT, 0, qfalse },
	{ &bg_debugWeaponAnim,           "bg_debugWeaponAnim",            "0",             CVAR_CHEAT, 0, qfalse },
	{ &bg_debugWeaponState,          "bg_debugWeaponState",           "0",             CVAR_CHEAT, 0, qfalse },
	{ &g_bounds_width,               "g_bounds_width",                "30",            CVAR_CHEAT, 0, qfalse },
	{ &g_bounds_height_standing,     "g_bounds_height_standing",      "70",            CVAR_CHEAT, 0, qfalse },
	{ &g_player_maxhealth,           "g_player_maxhealth",            "600",           CVAR_LATCH | CVAR_ROM, 0, qfalse },
	{ &g_NoScriptSpam,               "g_no_script_spam",              "0",             0, 0, qfalse },
	{ &g_connectpaths,               "g_connectpaths",                "0",             0, 0, qfalse },
	{ &g_ignorePathErrors,           "g_ignorePathErrors",            "0",             CVAR_TEMP, 0, qfalse },
	{ &g_playerTrailTime,            "g_playerTrailTime",             "500",           CVAR_CHEAT, 0, qfalse },
	{ &g_accuracyStanceProneMod,     "g_accuracyStanceProneMod",      "0.5",           CVAR_CHEAT, 0, qfalse },
	{ &g_accuracyStanceCrouchMod,    "g_accuracyStanceCrouchMod",     "0.75",          CVAR_CHEAT, 0, qfalse },
	{ &g_dumpAnims,                  "g_dumpAnims",                   "-1",            CVAR_CHEAT, 0, qfalse },
	{ &ai_NoCriticalSections,        "ai_NoCriticalSections",         "1",             CVAR_TEMP, 0, qfalse },
	{ &ai_disableSpawn,              "ai_disableSpawn",               "0",             CVAR_CHEAT, 0, qfalse },
	{ &cg_weaponSelect,              "cg_weaponSelect",               "0",             CVAR_ROM, 0, qfalse },
	{ &cg_weaponSelectTime,          "cg_weaponSelectTime",           "0",             CVAR_ROM, 0, qfalse },
	{ &cl_stance,                    "cl_stance",                     "0",             0, 0, qfalse },
	{ &cl_run,                       "cl_run",                        "1",             0, 0, qfalse },
	{ &cg_deadscreen_backdrop,       "cg_deadscreen_backdrop",        "",              0, 0, qfalse },
	{ &cg_deadscreen_levelname,      "cg_deadscreen_levelname",       "",              0, 0, qfalse },
	{ &cg_victoryscreen_backdrop,    "cg_victoryscreen_backdrop",     "",              0, 0, qfalse },
	{ &cg_victoryscreen_levelname,   "cg_victoryscreen_levelname",    "",              0, 0, qfalse },
	{ &g_changelevel_time,           "g_changelevel_time",            "4",             0, 0, qfalse },
	{ &g_lastSaveGame,               "g_lastSaveGame",                "",              CVAR_ARCHIVE, 0, qfalse },
	{ &g_internalSaveGame,           "g_internalSaveGame",            "",              CVAR_ROM, 0, qfalse },
	{ &g_friendlyfireDist,           "g_friendlyfireDist",            "256",           0, 0, qfalse },
	{ &g_friendlyfireUseDist,        "g_friendlyfireUseDist",         "256",           0, 0, qfalse },
	{ &g_friendlyfireUseTime,        "g_friendlyfireUseTime",         "500",           0, 0, qfalse },
	{ &g_useholdtime,                "g_useholdtime",                 "10",            CVAR_ARCHIVE, 0, qtrue },
	{ &g_useGear,                    "g_useGear",                     "1",             CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_languagewarnings,           "cl_languagewarnings",           "1",             0, 0, qfalse },
	{ &g_languagewarningsaserrors,   "cl_languagewarningsaserrors",   "0",             0, 0, qfalse },
};

static int gameCvarTableSize = sizeof( gameCvarTable ) / sizeof( gameCvarTable[0] );

#pragma warning( disable : 4035 )   // no return value

/*
================
rdtsc

The processor's cycle counter, low 32 bits; G_RunFrame's time budget
================
*/
int rdtsc( void ) {
	__asm push  edx
	__asm _emit 0x0F
	__asm _emit 0x31
	__asm pop   edx
}

#pragma warning( default : 4035 )

/*
================
vmMain

This is the only way control passes into the module.
================
*/
extern "C" int vmMain( int command, int arg0, int arg1, int arg2, int arg3 ) {
	int result;

	result = 0;

	switch ( command ) {
	case GAME_INIT:
		result = G_InitGame( arg0, arg1, arg2, arg3 );
		break;
	case GAME_SHUTDOWN:
		G_ShutdownGame( arg0 );
		break;
	case GAME_CLIENT_CONNECT:
		result = (int)ClientConnect( arg0 );
		break;
	case GAME_CLIENT_THINK:
		ClientThink( arg0 );
		break;
	case GAME_CLIENT_DISCONNECT:
		ClientDisconnect( arg0 );
		break;
	case GAME_CLIENT_BEGIN:
		ClientBegin( arg0 );
		break;
	case GAME_CLIENT_COMMAND:
		ClientCommand( arg0 );
		break;
	case GAME_CLIENT_SPAWN:
		G_LoadLevel( arg0 );
		break;
	case GAME_LOAD_LEVEL:
		G_CheckLoadGame( arg0, arg1 );
		break;
	case GAME_SAVE_GAME:
		result = G_SaveGame( (const char *)arg0, (const char *)arg1, (const char *)arg2, arg3 );
		break;
	case GAME_PRE_FRAME:
		G_RunPreFrame();
		break;
	case GAME_RUN_FRAME:
		G_RunFrame( arg0, arg1 );
		break;
	case GAME_CONSOLE_COMMAND:
		result = ConsoleCommand();
		break;
	case GAME_SCRIPT_FAR_HOOK:
		result = (int)Scr_FarHook( (void *)arg0 );
		break;
	case GAME_PATH_NEXT_NODE_OF_TYPE:
		result = Path_NextNodeOfType( arg0, (const char *)arg1 );
		break;
	case GAME_PATH_NODE_POSITION:
		Path_NodePosition( arg0, (float *)arg1 );
		break;
	case GAME_PATH_NODE_ANGLES:
		Path_NodeAngles( arg0, (float *)arg1 );
		break;
	case GAME_GET_ACTOR_PRONE_INFO:
		result = (int)G_GetClientActorProneInfoFromEntNum( arg0 );
		break;
	case GAME_GET_ACTOR_FRIENDLY_INDEX:
		result = G_GetClientActorFriendlyIndex( arg0 );
		break;
	case GAME_GET_SERVER_SNAP_TIME:
		result = level.sendClientMessagesTime;
		break;
	case GAME_GET_TANK_INDEX:
		result = G_GetClientTankIndex( arg0 );
		break;
	case GAME_DOBJ_CALC_POSE:
		G_DObjCalcPose( &level.gentities[arg0] );
		break;
	case GAME_GET_TIME:
		result = level.time;
		break;
	case GAME_LOAD_READ:
		G_LoadRead( (void *)arg0, arg1 );
		break;
	case GAME_PREPARE_SNAPSHOT:
		G_SendClientMessages();
		break;
	default:
		result = -1;
		break;
	}

	return result;
}

void QDECL G_Printf( const char *fmt, ... ) {
	va_list argptr;
	char text[1024];

	va_start( argptr, fmt );
	vsprintf( text, fmt, argptr );
	va_end( argptr );

	trap_Printf( text );
}

void QDECL G_DPrintf( const char *fmt, ... ) {
	va_list argptr;
	char text[1024];

	if ( !g_developer.integer ) {
		return;
	}

	va_start( argptr, fmt );
	vsprintf( text, fmt, argptr );
	va_end( argptr );

	trap_Printf( text );
}

void QDECL G_Error( const char *fmt, ... ) {
	va_list argptr;
	char text[1024];

	va_start( argptr, fmt );
	vsprintf( text, fmt, argptr );
	va_end( argptr );

	trap_Error( text );
}

// like G_Error, but without the "Error: " prefix so a localized string
// reaches the client as-is
void QDECL G_Error_Localized( const char *fmt, ... ) {
	va_list argptr;
	char text[1024];

	va_start( argptr, fmt );
	vsprintf( text, fmt, argptr );
	va_end( argptr );

	trap_Error_Localized( text );
}

/*
==============
G_EndGame
==============
*/
void G_EndGame( void ) {
	trap_Endgame();
}

/*
==============
G_UpdateFriendlyOverlay

The name, health and weapon of the friendly the player looks at
==============
*/
void G_UpdateFriendlyOverlay( gentity_t *ent ) {
	gentity_t   *other;
	float frac;

	other = ent->client->pLookatEnt;
	if ( !other || !other->actor || !other->actor->properName ) {
		trap_SetConfigstring( CS_FRIENDLY_NAME, va( "%s", "none" ) );
		return;
	}

	trap_SetConfigstring( CS_FRIENDLY_NAME, va( "%s", SL_ConvertToString( other->actor->properName ) ) );

	frac = (float)other->health / other->maxHealth;
	if ( frac > 1.0f ) {
		frac = 1.0f;
	}
	trap_SetConfigstring( CS_FRIENDLY_HEALTH, va( "%f", frac ) );

	trap_SetConfigstring( CS_FRIENDLY_WEAPON, va( "%s",
		BG_GetInfoForWeapon( BG_GetWeaponIndexForName( SL_ConvertToString( other->actor->weaponName ) ) )->AIOverlayDescription ) );
}

/*
==============
G_CompareActivateEntScores

qsort predicate: lowest score first, so the best-aimed candidate ends up at
index 0.
==============
*/
int QDECL G_CompareActivateEntScores( const void *a, const void *b ) {
	return (int)( ( (const useList_t *)a )->score - ( (const useList_t *)b )->score );
}

static const vec3_t activateRange = { 108, 108, 96 };

/*
==============
G_GetActivateEnt

Fill activateEnts with what the player could use, best first. Items the
player can't pick up and candidates behind something are sorted to the end
and not counted.
==============
*/
int G_GetActivateEnt( gentity_t *ent, useList_t *activateEnts ) {
	gclient_t   *client;
	gentity_t   *other;
	vec3_t forward, muzzle, mins, maxs, dir, center;
	int entityList[MAX_GENTITIES];
	int numListedEntities;
	int i, count, numHidden, numBlocked;
	float dist, dot, frac, score, maxDist;
	trace_t trace;
	float tagMatrix[4][4];

	count = 0;
	numHidden = 0;
	client = ent->client;

	AngleVectors( client->ps.viewangles, forward, NULL, NULL );

	CalcMuzzlePoint( ent, muzzle );

	VectorSubtract( muzzle, activateRange, mins );
	VectorAdd( muzzle, activateRange, maxs );

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES, 0x204000 );

	for ( i = 0; i < numListedEntities; i++ ) {
		other = &g_entities[entityList[i]];
		if ( ent == other ) {
			continue;
		}
		// items, anything the map marked usable, and usable actors
		if ( other->s.eType != ET_ITEM && !( other->r.contents & 0x200000 ) ) {
			if ( !other->actor || !other->actor->useable ) {
				continue;
			}
		}

		maxDist = 72;
		if ( other->s.eType == ET_VEHICLE ) {
			maxDist = 128;
		}

		VectorAdd( other->r.absmax, other->r.absmin, center );
		VectorScale( center, 0.5f, center );
		VectorSubtract( center, muzzle, dir );
		dist = VectorNormalize( dir );
		if ( dist > maxDist ) {
			continue;
		}

		dot = DotProduct( forward, dir );
		if ( dot <= 0 ) {
			continue;
		}
		if ( dot < 0.76f ) {
			continue;
		}

		frac = 1.0f - ( dot - 0.76f ) / ( 1.0f - 0.76f );
		score = frac * 144;
		activateEnts[count].score = score;
		if ( other->classname == scr_const.trigger_use ) {
			activateEnts[count].score = score - 144;
		}
		if ( other->s.eType == ET_ITEM && !BG_CanItemBeGrabbed( &other->s, &ent->client->ps, qfalse ) ) {
			activateEnts[count].score += 10000;
			numHidden++;
		}
		activateEnts[count].ent = other;
		activateEnts[count].score += dist;
		count++;
	}

	qsort( activateEnts, count, sizeof( activateEnts[0] ), G_CompareActivateEntScores );

	count -= numHidden;

	for ( numBlocked = 0; numBlocked < count; numBlocked++ ) {
		other = activateEnts[numBlocked].ent;

		VectorAdd( other->r.absmax, other->r.absmin, center );
		VectorScale( center, 0.5f, center );
		if ( other->s.eType == ET_TURRET && G_DObjGetWorldTagMatrix( other, "tag_aim", tagMatrix[0] ) ) {
			VectorCopy( tagMatrix[3], center );
		}

		trap_Trace( &trace, muzzle, vec3_origin, vec3_origin, center, client->ps.clientNum, MASK_SOLID );
		if ( trace.entityNum != ENTITYNUM_WORLD ) {
			break;
		}
		activateEnts[numBlocked].score += 100000;
	}

	qsort( activateEnts, count, sizeof( activateEnts[0] ), G_CompareActivateEntScores );

	return count - numBlocked;
}

/*
==============
G_CheckForCursorHints

The hint icon and string for what the player would use
==============
*/
void G_CheckForCursorHints( gentity_t *ent ) {
	gclient_t   *client;
	gentity_t   *other;
	gitem_t     *item;
	weaponFileInfo_t *weapInfo;
	useList_t activateEnts[MAX_GENTITIES];
	int numActivateEnts;
	int i;
	int hintType;
	int hintString;

	hintType = 0;

	client = ent->client;
	client->ps.serverCursorHint = 0;
	client->ps.serverCursorHintVal = 0;
	client->ps.serverCursorHintTrace.entityNum = ENTITYNUM_NONE;

	if ( ent->health <= 0 ) {
		return;
	}

	G_UpdateFriendlyOverlay( ent );

	if ( ent->active ) {
		return;
	}

	if ( g_reloading.integer == 4 ) {
		return;
	}

	client->ps.serverCursorHintString = -1;
	hintString = -1;
	client->ps.serverCursorHint = 0;
	client->ps.serverCursorHintVal = 0;

	numActivateEnts = G_GetActivateEnt( ent, activateEnts );
	if ( !numActivateEnts ) {
		return;
	}

	for ( i = 0; i < numActivateEnts; i++ ) {
		other = activateEnts[i].ent;
		client->ps.serverCursorHintTrace.entityNum = other->s.number;

		if ( other->s.number == ENTITYNUM_WORLD ) {
			if ( ( client->ps.serverCursorHintTrace.surfaceFlags & SURF_LADDER )
				 && !( client->ps.pm_flags & PMF_LADDER ) ) {
				hintType = HINT_LADDER;
			}
		} else if ( other->actor ) {
			if ( other->sentient
				 && ( other->sentient->eTeam == TEAM_ALLIES || other->sentient->eTeam == TEAM_NEUTRAL ) ) {
				hintType = HINT_FRIENDLY;
			}
			if ( other->actor->iHintString >= 0 ) {
				hintString = other->actor->iHintString;
			}
		} else {
			if ( other->s.eType == ET_GENERAL ) {
				if ( other->classname == scr_const.trigger_use ) {
					hintType = other->s.dmgFlags;
					if ( hintType && other->s.scale != HINT_STRING_NONE ) {
						hintString = other->s.scale;
					}
				}
			} else if ( other->s.eType == ET_TURRET ) {
				if ( !G_IsTurretUsable( other, ent ) ) {
					continue;
				}
				weapInfo = bg_weaponInfo[other->s.weapon];
				hintType = HINT_MG42;
				if ( *weapInfo->useHintString ) {
					hintString = weapInfo->iUseHintStringIndex;
				}
			} else if ( other->s.eType == ET_VEHICLE ) {
				if ( !G_IsVehicleUsable( other, ent ) ) {
					continue;
				}
				weapInfo = bg_weaponInfo[other->s.weapon];
				hintType = HINT_ACTIVATE;
				if ( *weapInfo->useHintString ) {
					hintString = weapInfo->iUseHintStringIndex;
				}
			} else if ( other->s.eType == ET_ITEM ) {
				item = &bg_itemlist[other->item - bg_itemlist];
				switch ( item->giType ) {
				case IT_WEAPON:
					hintType = item->giTag;
					if ( Com_BitCheck( ent->client->ps.weapons, hintType ) ) {
						hintType += HINT_AMMO_FIRST - 1;
					} else {
						hintType += HINT_WEAPON_FIRST - 1;
					}
					break;
				case IT_AMMO:
					hintType = item->giTag + HINT_AMMO_FIRST - 1;
					break;
				case IT_HEALTH:
					hintType = HINT_HEALTH;
					break;
				}
			} else if ( other->s.eType == ET_MOVER ) {
				if ( other->classname == scr_const.func_door_rotating ) {
					if ( other->moverState == MOVER_POS1ROTATE
						 || ( other->moverState == MOVER_POS2ROTATE && ( other->flags & FL_TOGGLE ) ) ) {
						hintType = HINT_DOOR;
						if ( other->key ) {
							hintType = HINT_DOOR_LOCKED;
						}
					}
				} else if ( other->classname == scr_const.func_door ) {
					if ( other->moverState == MOVER_POS1
						 || ( other->moverState == MOVER_POS2 && ( other->flags & FL_TOGGLE ) ) ) {
						hintType = HINT_DOOR;
						if ( other->key ) {
							hintType = HINT_DOOR_LOCKED;
						}
					}
				}
			}

			// the map's "cursorhint" overrides
			if ( other->s.dmgFlags > 0 && hintType ) {
				hintType = other->s.dmgFlags;
			}
		}

		client->ps.serverCursorHint = hintType;
		client->ps.serverCursorHintVal = 0;
		client->ps.serverCursorHintString = hintString;
		if ( !hintType ) {
			client->ps.serverCursorHintTrace.entityNum = ENTITYNUM_NONE;
		}
		return;
	}
}

/*
==============
G_CheckForPreventFriendlyFire

Hold the player's fire while a friendly is in the line of fire, and let
the friendly know so it can step aside
==============
*/
void G_CheckForPreventFriendlyFire( gentity_t *ent ) {
	gclient_t   *client;
	gentity_t   *other;
	actor_t     *actor;
	weaponParms wp;
	trace_t trace;
	vec3_t end;
	vec3_t delta;
	byte        *priorityMap;

	if ( !ent->client->pLookatEnt || !ent->client->pLookatEnt->actor ) {
		ent->sentient->pDesiredChainPos = NULL;
	}

	client = ent->client;
	client->ps.pm_flags &= ~( PMF_FRIENDLY_IN_SIGHT | PMF_FRIENDLY_BLOCKING );
	ent->client->pLookatEnt = NULL;

	if ( ent->active ) {
		if ( !Turret_FillWeaponParms( &g_entities[ent->client->ps.viewlocked_entNum], ent, &wp ) ) {
			return;
		}
	} else {
		CalcMuzzlePoints( &wp, ent );
	}

	if ( ent->client->ps.weapon && bg_weaponInfo[ent->client->ps.weapon]->rifleBullet ) {
		priorityMap = riflePriorityMap;
	} else {
		priorityMap = bulletPriorityMap;
	}

	VectorMA( wp.muzzleTrace, 8192, wp.forward, end );
	trap_LocationalTrace( &trace, wp.muzzleTrace, end, ent->s.number, 0x2280e001, priorityMap );

	if ( trace.entityNum >= ENTITYNUM_WORLD ) {
		return;
	}

	other = &g_entities[trace.entityNum];

	if ( other->r.contents & CONTENTS_ACTOR ) {
		if ( trace.surfaceFlags & 0x10 ) {
			return;
		}

		if ( other->sentient ) {
			if ( !( ( 1 << other->sentient->eTeam ) & ~( 1 << Sentient_EnemyTeam( ent->sentient->eTeam ) ) ) ) {
				return;
			}
		}

		ent->client->pLookatEnt = other;

		VectorSubtract( other->r.currentOrigin, wp.muzzleTrace, delta );
		if ( (float)sqrt( delta[2] * delta[2] + delta[1] * delta[1] + delta[0] * delta[0] ) < g_friendlyfireDist.value ) {
			client->ps.pm_flags |= PMF_FRIENDLY_IN_SIGHT;

			actor = other->actor;
			if ( actor && ( actor->dontAvoidPlayer || !( actor->Physics.iTraceMask & 0x2000000 ) ) ) {
				client->ps.pm_flags |= PMF_FRIENDLY_BLOCKING;
			}
		}
	} else if ( other->classname == scr_const.trigger_lookat ) {
		ent->client->pLookatEnt = other;
		G_Trigger( other, ent );
	}
}

/*
==============
G_Weapon_CheckFriendlyFireUse

Using a friendly that blocks the line of fire takes its spot
==============
*/
void G_Weapon_CheckFriendlyFireUse( playerState_t *ps ) {
	gentity_t   *ent;
	gclient_t   *client;
	gentity_t   *other;
	vec3_t delta;

	if ( ps->clientNum < 0 || ps->clientNum >= MAX_CLIENTS_SP ) {
		return;
	}

	ent = &g_entities[ps->clientNum];
	client = ent->client;
	other = client->pLookatEnt;
	if ( !other || !other->actor || other->health <= 0 ) {
		return;
	}

	if ( client->friendlyfireUseTime > level.time ) {
		return;
	}

	VectorSubtract( other->r.currentOrigin, ent->r.currentOrigin, delta );
	if ( (float)sqrt( delta[2] * delta[2] + delta[1] * delta[1] + delta[0] * delta[0] ) > g_friendlyfireUseDist.value ) {
		return;
	}

	client->friendlyfireUseTime = level.time + g_friendlyfireUseTime.integer;
	Actor_StealClaimNode( ent->sentient, ent->client->pLookatEnt->sentient );
	Scr_AddEntity( ent );
	Scr_Notify( ent->client->pLookatEnt, scr_const.trigger, 1 );
}

/*
================
G_FindTeams

Chain together all entities with a matching team field.
Entity teams are used for item groups and multi-entity mover groups.

All but the first will have the FL_TEAMSLAVE flag set and teammaster field set
All but the last will have the teamchain field set to the next one
================
*/
void G_FindTeams( void ) {
	int i, j;
	gentity_t   *e, *e2;
	int c, c2;

	c = 0;
	c2 = 0;
	for ( i = 1, e = g_entities + i ; i < level.num_entities ; i++, e++ ) {
		if ( !e->inuse ) {
			continue;
		}

		if ( !e->team ) {
			continue;
		}

		if ( e->flags & FL_TEAMSLAVE ) {
			continue;
		}

		if ( e->classname == scr_const.func_tramcar ) {
			if ( e->spawnflags & 8 ) { // leader
				e->teammaster = e;
			} else {
				continue;
			}
		} else {
			e->teammaster = e;
		}

		c++;
		c2++;
		for ( j = i + 1, e2 = e + 1 ; j < level.num_entities ; j++, e2++ ) {
			if ( !e2->inuse ) {
				continue;
			}
			if ( !e2->team ) {
				continue;
			}
			if ( e2->flags & FL_TEAMSLAVE ) {
				continue;
			}
			if ( e->team == e2->team ) {
				c2++;
				e2->teamchain = e->teamchain;
				e->teamchain = e2;
				e2->teammaster = e;
				e2->flags |= FL_TEAMSLAVE;

				if ( e2->classname == scr_const.func_tramcar ) {
					trap_UnlinkEntity( e2 );
				}
			}
		}
	}
}

/*
=================
G_RegisterCvars
=================
*/
void G_RegisterCvars( void ) {
	int i;
	cvarTable_t *cv;

	for ( i = 0, cv = gameCvarTable ; i < gameCvarTableSize ; i++, cv++ ) {
		trap_Cvar_Register( cv->vmCvar, cv->cvarName,
							cv->defaultString, cv->cvarFlags );
		if ( cv->vmCvar ) {
			cv->modificationCount = cv->vmCvar->modificationCount;
		}
	}

	// the end of level screens start out blank
	trap_Cvar_SetVar( &cg_deadscreen_backdrop, "" );
	trap_Cvar_SetVar( &cg_deadscreen_levelname, "" );
	trap_Cvar_SetVar( &cg_victoryscreen_backdrop, "" );
	trap_Cvar_SetVar( &cg_victoryscreen_levelname, "" );
}

/*
=================
G_FreeEntities
=================
*/
void G_FreeEntities( void ) {
	int i;
	gentity_t *e;

	for ( i = 0, e = g_entities ; i < level.num_entities ; i++, e++ ) {
		if ( e->inuse ) {
			G_FreeEntity( e );
		}
	}

	if ( g_entities[ENTITYNUM_WORLD].inuse ) {
		G_FreeEntity( &g_entities[ENTITYNUM_WORLD] );
	}

	if ( g_predictionTree ) {
		trap_XAnimClearTree( g_predictionTree );
	}

	trap_TransferDObjs();
	G_CleanupAnimTrees();
}

/*
=================
G_LoadAnimTreeInstances

The anim trees of the actors and their corpses, made once per level
=================
*/
void G_LoadAnimTreeInstances( void ) {
	XAnim *anims;
	int i;

	anims = g_actorAnims;

	for ( i = 0 ; i < MAX_ACTORS ; i++ ) {
		g_actorXAnimTrees[i] = trap_XAnimCreateTree( anims );
	}

	g_predictionTree = trap_XAnimCreateTree( anims );

	for ( i = 0 ; i < MAX_ACTOR_CORPSES ; i++ ) {
		g_actorCorpseInfo[i].tree = trap_XAnimCreateTree( anims );
		g_actorCorpseInfo[i].entnum = -1;
	}
}

/*
=================
G_UpdateActorCorpses

Free the corpses past a lowered ai_corpseCount
=================
*/
void G_UpdateActorCorpses( void ) {
	int count;
	int i;

	count = ai_corpseCount.integer;
	if ( count < 1 ) {
		count = 1;
	} else if ( count > MAX_ACTOR_CORPSES ) {
		count = MAX_ACTOR_CORPSES;
	}

	if ( count == level.actorCorpseCount ) {
		return;
	}

	for ( i = count ; i < level.actorCorpseCount ; i++ ) {
		if ( g_actorCorpseInfo[i].entnum >= 0 ) {
			G_FreeEntity( &level.gentities[g_actorCorpseInfo[i].entnum] );
			g_actorCorpseInfo[i].entnum = -1;
		}
	}

	level.actorCorpseCount = count;
}

/*
=================
G_ClearLowHunk
=================
*/
void G_ClearLowHunk( void ) {
	Scr_RemoveClassMap();
	Scr_FreeScripts( 1 );
	trap_FreeWeaponInfoMemory( 0 );
	trap_Hunk_ClearToMarkLow();
}

/*
============
G_InitGame

============
*/
int G_InitGame( int randomSeed, int restart, int savegame, int checksumFeed ) {
	qboolean loadingRestart;
	int i;

	loadingRestart = restart && savegame;

	Swap_Init();

	// set some level globals
	memset( &level, 0, sizeof( level ) );
	level.cachedTagMat.entnum = ENTITYNUM_NONE;
	level.initializing = qtrue;

	trap_LocateGamePersistentData( &level.pathLinks, sizeof( level.pathLinks ) + sizeof( level.pathLinkInfoArray ) + sizeof( level.pathVis ) );

	if ( savegame && !G_PreLoadGame( loadingRestart, checksumFeed ) ) {
		loadingRestart = qfalse;
	}

	if ( !loadingRestart ) {
		memset( &g_scr_data, 0, sizeof( g_scr_data ) );
		g_predictionSave = ( struct actor_prediction_s * )trap_Hunk_AllocLowInternal( 0x180 );
	}
	memset( g_predictionSave, 0, 0x180 );

	srand( randomSeed );
	Rand_Init( trap_Milliseconds() );

	G_RegisterCvars();

	trap_Cvar_SetVar( &cg_weaponSelect, va( "%i", 0 ) );
	trap_Cvar_SetVar( &cg_weaponSelectTime, "0" );
	trap_Cvar_SetVar( &cl_stance, "0" );
	trap_Cvar_SetVar( &cl_run, "1" );

	G_SetPlayerSize();

	BG_SetupWeaponInfo();
	G_ParseScrVehicleInfo();

	level.actorCorpseCount = ai_corpseCount.integer;
	if ( level.actorCorpseCount < 1 ) {
		level.actorCorpseCount = 1;
	} else if ( level.actorCorpseCount > MAX_ACTOR_CORPSES ) {
		level.actorCorpseCount = MAX_ACTOR_CORPSES;
	}

	if ( !loadingRestart ) {
		GScr_LoadScripts();
		G_LoadAnimTreeInstances();
	}

	GScr_LoadConsts();

	// initialize all entities for this game
	memset( g_entities, 0, sizeof( g_entities ) );
	g_entities[ENTITYNUM_NONE].flags |= FL_PATHS_CONNECTED;

	// initialize all clients for this game
	memset( g_clients, 0, sizeof( g_clients ) );

	level.gentities = g_entities;
	level.maxclients = MAX_CLIENTS_SP;
	level.clients = g_clients;
	level.sentients = g_sentients;
	level.actors = g_actors;

	G_InitSentients();
	G_InitActors();

	// set client fields on player ents
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		g_entities[i].client = level.clients + i;
	}

	// always leave room for the max number of clients,
	// even if they aren't all used, so numbers inside that
	// range are NEVER anything but clients
	level.num_entities = MAX_CLIENTS_SP;

	level.firstFreeEnt = NULL;
	level.lastFreeEnt = NULL;

	// let the server system know where the entites are
	trap_LocateGameData( level.gentities, level.num_entities, sizeof( gentity_t ),
						 level.clients, sizeof( gclient_t ) );

	G_ParseHitLocDmgTable();

	if ( !restart ) {
		ClearRegisteredItems();
	}

	Path_Init();
	G_InitVehiclePaths();
	G_InitScrVehicles();
	G_InitTurrets();

	level_spawningFromBsp = ( savegame != 0 ) + 1;
	G_SpawnEntitiesFromString();
	level_spawningFromBsp = 0;

	G_DropPathnodesToFloor();
	G_DropActorSpawnersToFloor();
	G_SetupVehiclePaths();
	G_SetupScrVehicles();

	// general initialization
	G_FindTeams();

	level.bRegisterItems = qtrue;
	G_SendClientMessages();

	level_drawCompassFriendlies = qtrue;

	level.fFogOpaqueDist = FLT_MAX;
	level.fFogOpaqueDistSqrd = FLT_MAX;

	G_InitObjectives();

	if ( savegame ) {
		i = G_InitLoadGame( checksumFeed );
	} else {
		i = 0;
	}

	level.initializing = qfalse;
	return i;
}

/*
=================
G_ShutdownGame
=================
*/
void G_ShutdownGame( int freeScripts ) {
	G_DPrintf( "ShutdownGame:\n" );
	G_DPrintf( "------------------------------------------------------------\n" );

	if ( !G_LoadErrorCleanup() ) {
		G_FreeEntities();
		HudElem_DestroyAll();
		Path_Shutdown();
		G_FreeScrVehicles();
		G_FreeVehiclePaths();
	}

	if ( Scr_IsSystemActive( 1 ) ) {
		Scr_SetString( &level.cachedTagMat.name, 0 );
		Scr_FreeGameVariable( freeScripts || !level.savePersist );
		Scr_ShutdownSystem( 1 );
	}

	if ( freeScripts ) {
		return;
	}

	G_ClearLowHunk();
}

//===================================================================

// this is only here so the functions in q_shared.c and bg_*.c can link

void QDECL Com_Error( int level, const char *error, ... ) {
	va_list argptr;
	char text[1024];

	va_start( argptr, error );
	vsprintf( text, error, argptr );
	va_end( argptr );

	G_Error( "%s", text );
}

void QDECL Com_Printf( const char *msg, ... ) {
	va_list argptr;
	char text[1024];

	va_start( argptr, msg );
	vsprintf( text, msg, argptr );
	va_end( argptr );

	G_Printf( "%s", text );
}

void QDECL Com_DPrintf( const char *msg, ... ) {
	va_list argptr;
	char text[1024];

	if ( !g_developer.integer ) {
		return;
	}

	va_start( argptr, msg );
	vsprintf( text, msg, argptr );
	va_end( argptr );

	G_Printf( "%s", text );
}

//===================================================================

/*
=================
G_ChangeLevel

Fade out and set g_reloading; G_CheckReloadStatus loads the next map once
the fade is done
=================
*/
void G_ChangeLevel( void ) {
	gentity_t *player;

	player = G_Find( NULL, FOFS( classname ), scr_const.player );
	if ( player->health <= 0 ) {
		return;
	}

	if ( g_reloading.integer ) {
		return;
	}

	trap_SendServerCommand( -1, va( "scr_fade 1 %i %i", level.time + 250, level.exitTime + 750 ) );
	trap_SendServerCommand( -1, va( "snd_fade 0 %d", level.exitTime + 1000 ) );
	level.reloadTime = level.time + level.exitTime + 1000;

	trap_Cvar_Set( "g_reloading", va( "%d", 4 ) );
	if ( level.bGameFinished ) {
		trap_Cvar_Set( "g_reloading", va( "%d", 16 ) );
	}
}

/*
=================
G_CheckReloadStatus
=================
*/
void G_CheckReloadStatus( void ) {
	if ( level.bChangeLevel ) {
		level.bChangeLevel = qfalse;
		G_ChangeLevel();
	}

	if ( !g_reloading.integer ) {
		return;
	}

	if ( !level.reloadTime || level.reloadTime >= level.time ) {
		return;
	}

	if ( level.bMissionSuccess ) {
		level.bMissionSuccess = qfalse;
		level.reloadTime = level.time + 50;
		if ( strstr( level.nextMap, ".roq" ) ) {
			trap_SendConsoleCommand( EXEC_APPEND, va( "cinematic %s 0 force\n", level.nextMap ) );
		} else {
			trap_SendServerCommand( -1, "openvictoryscreen" );
		}
		return;
	}

	if ( level.bMissionFailed ) {
		level.bMissionFailed = qfalse;
		level.reloadTime = level.time + 50;
		trap_SendServerCommand( -1, "opendeadscreen" );
		return;
	}

	if ( g_reloading.integer == 4 ) {
		trap_Cvar_Set( "g_reloading", va( "%d", 2 ) );
		if ( g_cheats.integer ) {
			trap_SendConsoleCommand( EXEC_APPEND, va( "spdevmap %s\n", level.nextMap ) );
		} else {
			trap_SendConsoleCommand( EXEC_APPEND, va( "spmap %s\n", level.nextMap ) );
		}
	} else if ( g_reloading.integer == 16 ) {
		trap_Endgame();
	} else {
		trap_SendServerCommand( -1, "opendeadscreen" );
	}
	level.reloadTime = 0;
}

/*
=================
G_RunThink

Runs thinking code for this frame if necessary
=================
*/
void G_RunThink( gentity_t *ent ) {
	int thinktime;

	thinktime = ent->nextthink;
	if ( thinktime <= 0 ) {
		return;
	}
	if ( thinktime > level.time ) {
		return;
	}

	ent->nextthink = 0;
	if ( !ent->think ) {
		G_Error( "NULL ent->think" );
	}
	g_thinkFuncs[ent->think]( ent );
}

/*
=================
ShowEntityInfo

g_entinfo 1 shows every linked entity's info, 2 only the one the player
looks at, kept up for five seconds after the player looks away
=================
*/
void ShowEntityInfo( void ) {
	static int entInfoTime;
	static int entInfoNum;
	gclient_t   *client;
	gentity_t   *ent;
	vec3_t forward, start, end;
	trace_t trace;
	int i;

	if ( !g_entinfo.integer ) {
		return;
	}

	if ( g_entinfo.integer >= 2 ) {
		client = g_entities[0].client;
		AngleVectors( client->ps.viewangles, forward, NULL, NULL );
		CalcMuzzlePoint( &g_entities[0], start );
		VectorMA( start, 16000, forward, end );

		trap_Trace( &trace, start, NULL, NULL, end, client->ps.clientNum, 0x4000 );

		if ( g_entities[trace.entityNum].entinfo ) {
			entInfoNum = trace.entityNum;
			entInfoTime = level.time;
		}
		if ( entInfoTime + 5000 <= level.time ) {
			return;
		}

		ent = &g_entities[entInfoNum];

		if ( ai_debugCoverEntityNum.integer > 0 ) {
			trap_Cvar_Set( "ai_debugCoverEntityNum", va( "%i", ent->s.number ) );
		}

		if ( ent->entinfo ) {
			g_entInfoFuncs[ent->entinfo]( ent );
		}
		return;
	}

	for ( i = 0, ent = g_entities ; i < level.num_entities ; i++, ent++ ) {
		if ( !ent->inuse ) {
			continue;
		}
		if ( !ent->r.linked ) {
			continue;
		}
		if ( !ent->entinfo ) {
			continue;
		}
		g_entInfoFuncs[ent->entinfo]( ent );
	}
}

/*
=================
G_DrawEntityBBoxes

g_drawEntBBoxes 1 / 2 draw the absolute bounds, 3 / 4 the bounds and the
origin; the odd values are depth tested
=================
*/
void G_DrawEntityBBoxes( void ) {
	gentity_t   *ent;
	vec3_t mins, maxs;
	vec4_t color;
	int i, j;

	if ( !g_drawEntBBoxes.integer ) {
		return;
	}

	color[0] = 1.0f;
	color[1] = 1.0f;
	color[2] = 1.0f;
	color[3] = 1.0f;

	for ( i = 0, ent = g_entities ; i < level.num_entities ; i++, ent++ ) {
		if ( !ent->inuse ) {
			continue;
		}

		switch ( g_drawEntBBoxes.integer ) {
		case 1:
		case 2:
			for ( j = 0 ; j < 3 ; j++ ) {
				mins[j] = ent->r.absmin[j];
				maxs[j] = ent->r.absmax[j];
			}
			break;
		case 3:
		case 4:
			for ( j = 0 ; j < 3 ; j++ ) {
				VectorCopy( ent->r.currentOrigin, mins );
				VectorCopy( ent->r.currentOrigin, maxs );
				mins[j] -= 4;
				maxs[j] += 4;
				trap_AddDebugLine( mins, maxs, color, g_drawEntBBoxes.integer & 1, 0 );
			}
			for ( j = 0 ; j < 3 ; j++ ) {
				mins[j] = ent->r.mins[j] + ent->r.currentOrigin[j];
				maxs[j] = ent->r.maxs[j] + ent->r.currentOrigin[j];
			}
			break;
		}

		G_DebugBox( mins, maxs, color, g_drawEntBBoxes.integer & 1, 0 );
	}
}

/*
=================
DebugDumpAnims
=================
*/
void DebugDumpAnims( void ) {
	if ( g_dumpAnims.integer >= 0 && g_dumpAnims.integer < MAX_GENTITIES ) {
		trap_DObjDisplayAnim( &level.gentities[g_dumpAnims.integer] );
	}
}

/*
=================
G_LoadLevel

Start the scripts once the level has spawned
=================
*/
void G_LoadLevel( int savegame ) {
	level.initializing = qtrue;

	Scr_AllocGameVariable( 1, level.time );
	Scr_SetLoading( 1 );
	Scr_InitSystem();

	G_LoadPersistent();

	Actor_FinishSpawningAll();
	Path_AutoDisconnectPaths();

	level_spawningFromBsp = ( savegame != 0 ) + 1;
	if ( g_scr_data.levelscript ) {
		Scr_FreeThread( Scr_ExecThread( g_scr_data.levelscript, 0 ) );
	}
	level_spawningFromBsp = 0;

	Scr_SetLoading( 0 );

	if ( !level.gentities[0].client->ps.viewmodelIndex ) {
		Com_Printf( "WARNING: no viewmodel specified for player, using default '%s'\n", "xmodel/viewmodel_hands_us" );
		level.gentities[0].client->ps.viewmodelIndex = G_ModelIndex( "xmodel/viewmodel_hands_us" );
	}

	level.initializing = qfalse;

	G_SendClientMessages();
}

/*
=================
G_CheckLoadGame
=================
*/
void G_CheckLoadGame( int loadGame, int checksum ) {
	trap_Cvar_Set( "g_reloading", "1" );

	if ( loadGame ) {
		G_FreeEntities();
		HudElem_DestroyAll();
		G_FreePathnodesScriptInfo();
		G_FreeVehiclePathsScriptInfo();

		if ( Scr_IsSystemActive( 1 ) ) {
			Scr_FreeGameVariable( 1 );
			Scr_ShutdownSystem( 1 );
		}

		G_LoadGame( checksum );

		trap_TransferDObjs();
		G_CleanupAnimTrees();
	}

	trap_SendServerCommand( -1, "snd_fade 1 0" );
	trap_SendServerCommand( -1, "scr_fade 0 0 0" );
	trap_Cvar_Set( "g_reloading", "0" );
}

/*
================
G_XAnimUpdateEnt

Advance one entity's animation tree, stopping at every notetrack so the
scripts attached to it get to run before the rest of the frame is stepped.
================
*/
void G_XAnimUpdateEnt( gentity_t *ent ) {
	while ( ent->inuse ) {
		if ( ent->flags & FL_NO_AI_PHYSICS ) {
			break;
		}
		if ( !trap_DObjUpdateServerTime( ent, 0.05f, qtrue ) ) {
			break;
		}
		Scr_RunCurrentThreads();
	}
}

/*
================
G_RunFrameForEntity
================
*/
void G_RunFrameForEntity( gentity_t *ent ) {
	int duration;

	if ( ent->processedFrame == level.framenum ) {
		return;
	}
	ent->processedFrame = level.framenum;

	// a playsound with a notify notifies once the sound is done
	if ( ent->snd_wait.notifyString ) {
		duration = ent->snd_wait.duration;
		if ( duration < 0 ) {
			duration = 5000;
		}
		if ( level.time - ent->snd_wait.basetime - duration >= 0 ) {
			Scr_NotifyNum( ent->s.number, 0, ent->snd_wait.notifyString, 0 );
			Scr_SetString( &ent->snd_wait.notifyString, 0 );
		}
	}

	// check EF_NODRAW status for non-clients
	if ( !ent->client ) {
		if ( ent->flags & FL_NODRAW ) {
			ent->s.eFlags |= EF_NODRAW;
		} else {
			ent->s.eFlags &= ~EF_NODRAW;
		}
	}

	// let the server know about bbox or capsule collision
	if ( ent->s.eFlags & EF_CAPSULE ) {
		ent->r.svFlags |= SVF_CAPSULE;
	} else {
		ent->r.svFlags &= ~SVF_CAPSULE;
	}

	// the axis show up as enemies
	if ( ent->sentient && ent->sentient->eTeam == TEAM_AXIS ) {
		ent->s.eFlags |= 0x80;
	}

	// clear events that are too old
	if ( ent->r.eventTime && level.time - ent->r.eventTime > EVENT_VALID_MSEC ) {
		if ( ent->r.eventFlags & FREE_AFTER_EVENT ) {
			// tempEntities or dropped items completely go away after their event
			G_FreeEntity( ent );
			return;
		}
		if ( ent->r.eventFlags & UNLINK_AFTER_EVENT ) {
			// items that will respawn will hide themselves after their pickup event
			ent->r.eventFlags &= ~UNLINK_AFTER_EVENT;
			trap_UnlinkEntity( ent );
		}
		ent->r.eventTime = 0;
	}

	if ( ent->s.eType == ET_MISSILE ) {
		G_RunMissile( ent );
		return;
	}

	if ( ent->s.eType == ET_ITEM ) {
		if ( ent->tagInfo ) {
			G_GeneralLink( ent );
			G_RunThink( ent );
			return;
		}
		G_RunItem( ent );
		return;
	}

	if ( ent->physicsObject ) {
		G_RunItem( ent );
		return;
	}

	if ( ent->s.eType == ET_MOVER || ent->s.eType == ET_SCRIPTMOVER ) {
		G_RunMover( ent );
		return;
	}

	if ( ent->client ) {
		G_RunClient( ent );
		return;
	}

	G_RunThink( ent );
}

/*
================
G_RunPreFrame
================
*/
void G_RunPreFrame( void ) {
	level.framenum++;
	level.previousTime = level.time;
	level.time += 50;
	level.frameState = 0;
}

/*
================
G_RunFrame

Advances the non-player objects in the world. Unless bComplete, each step
gives up once the cycle counter passes endTime, and the next call resumes
at level.frameState.
================
*/
void G_RunFrame( qboolean bComplete, int endTime ) {
	int i;
	cvarTable_t *cv;
	gentity_t   *ent;
	gentity_t   *other;
	trigger_info_t *trigger;
	actor_t     *actor;
	qboolean didTrigger;

	switch ( level.frameState ) {
	case 0:
		// get any cvar changes
		for ( i = 0, cv = gameCvarTable ; i < gameCvarTableSize ; i++, cv++ ) {
			if ( cv->vmCvar ) {
				trap_Cvar_Update( cv->vmCvar );

				if ( cv->modificationCount != cv->vmCvar->modificationCount ) {
					cv->modificationCount = cv->vmCvar->modificationCount;

					if ( cv->trackChange ) {
						trap_SendServerCommand( -1, va( "print \"GAME_SERVER\x15: %s \x14GAME_CHANGEDTO\x15 %s\"",
														cv->cvarName, cv->vmCvar->string ) );
					}
				}
			}
		}

		G_CheckReloadStatus();

		if ( level_pathsInitialized && !level_pathsValid && !( level.framenum % 100 ) && g_spawnai.integer ) {
			Com_Printf( "\n\nMap does not have paths generated.\nRun the game with \"g_connectpaths 1\" to generate paths.\nRun the game with \"g_connectpaths 2\" to generate paths and auto quit.\n" );
		}

		memset( level.pendingTriggerFrame, 0, sizeof( level.pendingTriggerFrame ) );
		level.triggerFrame = 0;
		level.frameState = 1;
		if ( !bComplete && rdtsc() - endTime >= 0 ) {
			return;
		}

	case 1:
		// notify the trigger touches, each trigger once a pass; touched again
		// it waits for the next pass so the scripts can run in between
		while ( 1 ) {
			didTrigger = qfalse;
			level.triggerFrame++;
			for ( i = 0 ; i < level.pendingTriggerListSize ; i++ ) {
				trigger = &level.pendingTriggerList[i];
				ent = &g_entities[trigger->entnum];
				if ( ent->s.useCount == trigger->useCount ) {
					other = &g_entities[trigger->otherEntnum];
					if ( other->s.useCount == trigger->otherUseCount ) {
						if ( level.pendingTriggerFrame[trigger->entnum] == level.triggerFrame ) {
							didTrigger = qtrue;
							continue;
						}
						level.pendingTriggerFrame[trigger->entnum] = level.triggerFrame;
						Scr_AddEntity( other );
						Scr_Notify( ent, scr_const.trigger, 1 );
					}
				}
				level.pendingTriggerListSize--;
				i--;
				*trigger = level.pendingTriggerList[level.pendingTriggerListSize];
			}
			Scr_RunCurrentThreads();
			if ( !didTrigger ) {
				break;
			}
			if ( !bComplete && rdtsc() - endTime >= 0 ) {
				return;
			}
		}

		level.pendingTriggerListSize = 0;
		level.frameEntnum = MAX_CLIENTS_SP;
		level.frameState = 2;
		if ( !bComplete && rdtsc() - endTime >= 0 ) {
			return;
		}

	case 2:
		for ( ent = &g_entities[level.frameEntnum] ; level.frameEntnum < (unsigned)level.num_entities ; level.frameEntnum++, ent++ ) {
			if ( !ent->inuse ) {
				continue;
			}
			trap_DObjInitServerTime( ent, 0.05f );
			if ( !bComplete && rdtsc() - endTime >= 0 ) {
				level.frameEntnum++;
				return;
			}
		}

		level.frameEntnum = MAX_CLIENTS_SP;
		level.frameState = 3;
		if ( !bComplete && rdtsc() - endTime >= 0 ) {
			return;
		}

	case 3:
		for ( ent = &g_entities[level.frameEntnum] ; level.frameEntnum < (unsigned)level.num_entities ; level.frameEntnum++, ent++ ) {
			while ( ent->inuse && !( ent->flags & FL_NO_AI_PHYSICS ) && trap_DObjUpdateServerTime( ent, 0.05f, qtrue ) ) {
				Scr_RunCurrentThreads();
				if ( !bComplete && rdtsc() - endTime >= 0 ) {
					return;
				}
			}
		}

		level.frameState = 4;
		if ( !bComplete && rdtsc() - endTime >= 0 ) {
			return;
		}

	case 4:
		Scr_SetTime( level.time );

		level.frameState = 5;
		if ( !bComplete && rdtsc() - endTime >= 0 ) {
			return;
		}

	case 5:
		if ( level.playerSizeWidth != g_bounds_width.value || level.playerSizeHeight != g_bounds_height_standing.value ) {
			level.playerSizeWidth = g_bounds_width.value;
			level.playerSizeHeight = g_bounds_height_standing.value;

			G_SetPlayerSize();

			for ( i = 0, ent = g_entities ; i < MAX_CLIENTS_SP ; i++, ent++ ) {
				if ( !ent->inuse ) {
					continue;
				}
				VectorCopy( playerMins, ent->r.mins );
				VectorCopy( playerMaxs, ent->r.maxs );
				VectorCopy( ent->r.mins, ent->client->ps.mins );
				VectorCopy( ent->r.maxs, ent->client->ps.maxs );
				trap_LinkEntity( ent );
			}
		}

		if ( level.viewHeightStanding != bg_viewheight_standing.value
			 || level.viewHeightCrouched != bg_viewheight_crouched.value
			 || level.viewHeightProne != bg_viewheight_prone.value ) {
			level.viewHeightStanding = bg_viewheight_standing.value;
			level.viewHeightCrouched = bg_viewheight_crouched.value;
			level.viewHeightProne = bg_viewheight_prone.value;

			for ( i = 0 ; i < MAX_CLIENTS_SP ; i++ ) {
				ent = &g_entities[i];
				if ( !ent->inuse ) {
					continue;
				}
				ent->client->ps.proneViewHeight = bg_viewheight_prone.integer;
				ent->client->ps.crouchViewHeight = bg_viewheight_crouched.integer;
				ent->client->ps.standViewHeight = bg_viewheight_standing.integer;
			}
		}

		Path_RunBadPlaces();

		level.frameEntnum = 0;
		level.frameState = 6;
		if ( !bComplete && rdtsc() - endTime >= 0 ) {
			return;
		}

	case 6:
		// go through all allocated objects
		for ( ent = &g_entities[level.frameEntnum] ; level.frameEntnum < (unsigned)level.num_entities ; level.frameEntnum++, ent++ ) {
			if ( !ent->inuse ) {
				continue;
			}
			// the entity it is linked to runs first
			if ( ent->tagInfo ) {
				G_RunFrameForEntity( ent->tagInfo->parent );
			}
			G_RunFrameForEntity( ent );
			if ( !bComplete && rdtsc() - endTime >= 0 ) {
				level.frameEntnum++;
				return;
			}
		}

		level.frameState = 7;
		if ( !bComplete && rdtsc() - endTime >= 0 ) {
			return;
		}

	default:
		if ( !bComplete ) {
			return;
		}

		if ( level_predictionCount ) {
			Com_Error( ERR_DROP, "\x15unmatching beginPrediction and endPrediction calls in script" );
		}

		// perform final fixups on the players
		for ( i = 0, ent = g_entities ; i < level.maxclients ; i++, ent++ ) {
			if ( ent->inuse ) {
				HudElem_UpdateClient( ent->client );
				ClientEndFrame( ent );
			}
		}

		G_UpdateActorCorpses();

		// the actors' snapshot position is where they ended up
		for ( i = 0 ; i < MAX_ACTORS ; i++ ) {
			actor = &level.actors[i];
			if ( actor->iUseTime >= 0 ) {
				ent = actor->ent;
				ent->s.pos.trType = TR_INTERPOLATE;
				VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );
			}
		}

		trap_TransferDObjs();
		G_CleanupAnimTrees();

		Path_DrawDebug();
		G_DrawVehiclePaths();
		G_DrawEntityBBoxes();

		if ( g_listEntity.integer ) {
			for ( i = 0 ; i < MAX_GENTITIES ; i++ ) {
				G_Printf( "%4i: %s\n", i, SL_ConvertToString( g_entities[i].classname ) );
			}
			trap_Cvar_Set( "g_listEntity", "0" );
		}

		ShowEntityInfo();
		DebugDumpAnims();
		break;
	}
}

/*
================
G_SendClientMessages

The compass and the friendly overlay data the clients read through the
GAME_GET_* exports
================
*/
void G_SendClientMessages( void ) {
	actor_t     *actor;
	actorCorpseInfo_t *corpse;
	scr_vehicle_t *vehicle;
	int i;

	level.sendClientMessagesTime = level.time;

	for ( i = 0 ; i < MAX_ACTORS ; i++ ) {
		actor = &level.actors[i];
		if ( actor->iUseTime < 0 ) {
			continue;
		}
		level_compassIndex[actor->ent->s.number] = i;
		level_proneInfo[i] = actor->ProneInfo;
		level_actorFriendlyValid[i] = G_GetActorFriendlyIndex( actor->ent->s.number ) != -1;
	}

	for ( i = 0 ; i < MAX_ACTOR_CORPSES ; i++ ) {
		corpse = &g_actorCorpseInfo[i];
		if ( corpse->entnum < 0 ) {
			continue;
		}
		level_compassIndex[corpse->entnum] = MAX_ACTORS + i;
		level_proneInfo[MAX_ACTORS + i] = corpse->proneInfo;
	}

	for ( i = 0 ; i < MAX_VEHICLES ; i++ ) {
		vehicle = &level.vehicles[i];
		if ( vehicle->entNum == ENTITYNUM_NONE ) {
			continue;
		}
		level_compassIndex[vehicle->entNum] = i;
		level_compassTankValid[i] = G_GetTankIndex( vehicle->entNum ) != -1;
	}

	if ( level.bRegisterItems ) {
		SaveRegisteredItems();
	}
}
