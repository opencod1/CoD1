// g_main_mp.c -- game module entry point, cvars and the per-frame loop

#include "g_local.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

level_locals_t level;

typedef struct {
	vmCvar_t    *vmCvar;
	char        *cvarName;
	char        *defaultString;
	int cvarFlags;
	int modificationCount;          // for tracking changes
	qboolean trackChange;           // track this variable, and announce if changed
} cvarTable_t;

gentity_t g_entities[MAX_GENTITIES];
gclient_t g_clients[MAX_CLIENTS];

// a candidate of the activate search, sorted by score (lowest first)
typedef struct {
	gentity_t   *ent;
	float score;
} useList_t;

// half-extents of the activate search box
static const vec3_t activateRange = { 192.0f, 192.0f, 96.0f };

vmCvar_t g_cheats;
vmCvar_t g_gametype;
vmCvar_t g_maxclients;
vmCvar_t g_synchronousClients;
vmCvar_t g_intermissionDelay;
vmCvar_t g_log;
vmCvar_t g_logSync;
vmCvar_t g_password;
vmCvar_t g_banIPs;
vmCvar_t g_dedicated;
vmCvar_t g_speed;
vmCvar_t g_gravity;
vmCvar_t g_knockback;
vmCvar_t g_weaponRespawn;
vmCvar_t g_weaponAmmoPools;
vmCvar_t g_maxDroppedWeapons;
vmCvar_t g_inactivity;
vmCvar_t g_debugMove;
vmCvar_t g_debugProneCheck;
vmCvar_t g_debugProneCheckDepthCheck;
vmCvar_t g_debugDamage;
vmCvar_t g_debugAlloc;
vmCvar_t g_debugBullets;
vmCvar_t g_motd;
vmCvar_t g_allowVote;
vmCvar_t g_allowVoteMapRestart;
vmCvar_t g_allowVoteMapRotate;
vmCvar_t g_allowVoteTypeMap;
vmCvar_t g_allowVoteMap;
vmCvar_t g_allowVoteGameType;
vmCvar_t g_allowVoteKick;
vmCvar_t g_allowVoteClientKick;
vmCvar_t g_allowVoteTempBanUser;
vmCvar_t g_allowVoteTempBanClient;
vmCvar_t g_allowVoteDrawFriend;
vmCvar_t g_allowVoteKillCam;
vmCvar_t g_allowVoteFriendlyFire;
vmCvar_t g_listEntity;
vmCvar_t ui_allowVote;
vmCvar_t ui_allowVoteMapRestart;
vmCvar_t ui_allowVoteMapRotate;
vmCvar_t ui_allowVoteTypeMap;
vmCvar_t ui_allowVoteMap;
vmCvar_t ui_allowVoteGameType;
vmCvar_t ui_allowVoteKick;
vmCvar_t ui_allowVoteClientKick;
vmCvar_t ui_allowVoteTempBanUser;
vmCvar_t ui_allowVoteTempBanClient;
vmCvar_t ui_allowVoteDrawFriend;
vmCvar_t ui_allowVoteKillCam;
vmCvar_t ui_allowVoteFriendlyFire;
vmCvar_t scr_drawfriend;
vmCvar_t scr_friendlyfire;
vmCvar_t scr_killcam;
vmCvar_t ui_drawfriend;
vmCvar_t ui_friendlyfire;
vmCvar_t ui_killcam;
vmCvar_t g_complaintlimit;
vmCvar_t g_voiceChatsAllowed;
vmCvar_t g_deadChat;
vmCvar_t g_developer;
vmCvar_t g_ScoresBanner_Allies;
vmCvar_t g_ScoresBanner_Axis;
vmCvar_t g_ScoresBanner_None;
vmCvar_t g_ScoresBanner_Spectators;
vmCvar_t g_TeamName_Allies;
vmCvar_t g_TeamName_Axis;
vmCvar_t g_TeamColor_Allies;
vmCvar_t g_TeamColor_Axis;
vmCvar_t g_smoothClients;
vmCvar_t pmove_fixed;
vmCvar_t pmove_msec;
vmCvar_t g_scriptMainMenu;
vmCvar_t bg_viewheight_standing;
vmCvar_t bg_viewheight_crouched;
vmCvar_t bg_viewheight_prone;
vmCvar_t bg_ladder_yawcap;
vmCvar_t bg_prone_yawcap;
vmCvar_t bg_foliagesnd_minspeed;
vmCvar_t bg_foliagesnd_maxspeed;
vmCvar_t bg_foliagesnd_slowinterval;
vmCvar_t bg_foliagesnd_fastinterval;
vmCvar_t bg_foliagesnd_resetinterval;
vmCvar_t bg_fallDamageMinHeight;
vmCvar_t bg_fallDamageMaxHeight;
vmCvar_t bg_debugWeaponAnim;
vmCvar_t bg_debugWeaponState;
vmCvar_t cg_bobAmplitudeStanding;
vmCvar_t cg_bobAmplitudeDucked;
vmCvar_t cg_bobAmplitudeProne;
vmCvar_t cg_bobMax;
vmCvar_t g_bounds_width;
vmCvar_t g_bounds_height_standing;
vmCvar_t g_NoScriptSpam;
vmCvar_t g_debugShowHit;
vmCvar_t g_debugLocDamage;
vmCvar_t bg_debugAnim;
vmCvar_t bg_swingSpeed;
vmCvar_t g_useGear;
vmCvar_t g_languagewarnings;
vmCvar_t g_languagewarningsaserrors;
vmCvar_t g_dumpAnims;
vmCvar_t g_autoscreenshot;
vmCvar_t g_autodemo;
vmCvar_t g_timeoutsAllowed;
vmCvar_t g_timeoutBank;
vmCvar_t g_timeoutLength;
vmCvar_t g_timeoutRecovery;
vmCvar_t ui_timeoutsAllowed;
vmCvar_t ui_timeoutBank;
vmCvar_t ui_timeoutLength;
vmCvar_t ui_timeoutRecovery;

static cvarTable_t gameCvarTable[] = {
	{ &g_cheats,                    "sv_cheats",                   "",                                 0, 0, qfalse },
	{ NULL,                         "gamename",                    "Call of Duty",                     CVAR_SERVERINFO | CVAR_ROM, 0, qfalse },
	{ NULL,                         "gamedate",                    "Nov 10 2004",                      CVAR_ROM, 0, qfalse },
	{ NULL,                         "sv_mapname",                  "",                                 CVAR_SERVERINFO | CVAR_ROM, 0, qfalse },
	{ &g_gametype,                  "g_gametype",                  "dm",                               CVAR_SERVERINFO | CVAR_LATCH, 0, qfalse },
	{ &g_maxclients,                "sv_maxclients",               "20",                               CVAR_ARCHIVE | CVAR_SERVERINFO | CVAR_LATCH, 0, qfalse },
	{ &g_synchronousClients,        "g_synchronousClients",        "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &g_intermissionDelay,         "g_intermissionDelay",         "1000",                             0, 0, qfalse },
	{ &g_log,                       "g_log",                       "games_mp.log",                     CVAR_ARCHIVE, 0, qfalse },
	{ &g_logSync,                   "g_logSync",                   "0",                                CVAR_ARCHIVE, 0, qfalse },
	{ &g_password,                  "g_password",                  "",                                 0, 0, qfalse },
	{ &g_banIPs,                    "g_banIPs",                    "",                                 CVAR_ARCHIVE, 0, qfalse },
	{ &g_dedicated,                 "dedicated",                   "0",                                0, 0, qfalse },
	{ &g_speed,                     "g_speed",                     "190",                              0, 0, qtrue },
	{ &g_gravity,                   "g_gravity",                   "800",                              0, 0, qtrue },
	{ &g_knockback,                 "g_knockback",                 "1000",                             0, 0, qtrue },
	{ &g_weaponRespawn,             "g_weaponrespawn",             "5",                                0, 0, qtrue },
	{ &g_weaponAmmoPools,           "g_weaponAmmoPools",           "0",                                0, 0, qtrue },
	{ &g_maxDroppedWeapons,         "g_maxDroppedWeapons",         "16",                               0, 0, qfalse },
	{ &g_inactivity,                "g_inactivity",                "0",                                0, 0, qtrue },
	{ &g_debugMove,                 "g_debugMove",                 "0",                                0, 0, qfalse },
	{ &g_debugProneCheck,           "g_debugProneCheck",           "0",                                0, 0, qfalse },
	{ &g_debugProneCheckDepthCheck, "g_debugProneCheckDepthCheck", "1",                                0, 0, qfalse },
	{ &g_debugDamage,               "g_debugDamage",               "0",                                CVAR_CHEAT, 0, qfalse },
	{ &g_debugAlloc,                "g_debugAlloc",                "0",                                0, 0, qfalse },
	{ &g_debugBullets,              "g_debugBullets",              "0",                                CVAR_CHEAT, 0, qfalse },
	{ &g_motd,                      "g_motd",                      "",                                 0, 0, qfalse },
	{ &g_allowVote,                 "g_allowVote",                 "1",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteMapRestart,       "g_allowVoteMapRestart",       "1",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteMapRotate,        "g_allowVoteMapRotate",        "1",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteTypeMap,          "g_allowVoteTypeMap",          "1",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteMap,              "g_allowVoteMap",              "1",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteGameType,         "g_allowVoteGameType",         "1",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteKick,             "g_allowVoteKick",             "0",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteClientKick,       "g_allowVoteClientKick",       "0",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteTempBanUser,      "g_allowVoteTempBanUser",      "0",                                CVAR_ARCHIVE, 0, qfalse },
	{ &g_allowVoteTempBanClient,    "g_allowVoteTempBanClient",    "0",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteDrawFriend,       "g_allowVoteDrawFriend",       "0",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteKillCam,          "g_allowVoteKillCam",          "0",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_allowVoteFriendlyFire,     "g_allowVoteFriendlyFire",     "0",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_listEntity,                "g_listEntity",                "0",                                0, 0, qfalse },
	{ &ui_allowVote,                "ui_allowVote",                "1",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteMapRestart,      "ui_allowVoteMapRestart",      "1",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteMapRotate,       "ui_allowVoteMapRotate",       "1",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteTypeMap,         "ui_allowVoteTypeMap",         "1",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteMap,             "ui_allowVoteMap",             "1",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteGameType,        "ui_allowVoteGameType",        "1",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteKick,            "ui_allowVoteKick",            "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteClientKick,      "ui_allowVoteClientKick",      "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteTempBanUser,     "ui_allowVoteTempBanUser",     "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteTempBanClient,   "ui_allowVoteTempBanClient",   "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteDrawFriend,      "ui_allowVoteDrawFriend",      "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteKillCam,         "ui_allowVoteKillCam",         "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_allowVoteFriendlyFire,    "ui_allowVoteFriendlyFire",    "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &scr_drawfriend,              "scr_drawfriend",              "0",                                CVAR_ARCHIVE | CVAR_ROM, 0, qfalse },
	{ &scr_friendlyfire,            "scr_friendlyfire",            "0",                                CVAR_ARCHIVE | CVAR_ROM, 0, qfalse },
	{ &scr_killcam,                 "scr_killcam",                 "1",                                CVAR_ARCHIVE | CVAR_ROM, 0, qfalse },
	{ &ui_drawfriend,               "ui_drawfriend",               "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_friendlyfire,             "ui_friendlyfire",             "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_killcam,                  "ui_killcam",                  "1",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &g_complaintlimit,            "g_complaintlimit",            "3",                                CVAR_ARCHIVE, 0, qtrue },
	{ &g_voiceChatsAllowed,         "g_voiceChatsAllowed",         "4",                                CVAR_ARCHIVE, 0, qfalse },
	{ &g_deadChat,                  "g_deadChat",                  "0",                                CVAR_ARCHIVE, 0, qfalse },
	{ &g_developer,                 "developer",                   "0",                                CVAR_TEMP, 0, qfalse },
	{ &g_ScoresBanner_Allies,       "g_ScoresBanner_Allies",       "gfx/hud/hud@mpflag_american.tga",  CVAR_WOLFINFO, 0, qfalse },
	{ &g_ScoresBanner_Axis,         "g_ScoresBanner_Axis",         "gfx/hud/hud@mpflag_german.tga",    CVAR_WOLFINFO, 0, qfalse },
	{ &g_ScoresBanner_None,         "g_ScoresBanner_None",         "gfx/hud/hud@mpflag_none.tga",      CVAR_WOLFINFO, 0, qfalse },
	{ &g_ScoresBanner_Spectators,   "g_ScoresBanner_Spectators",   "gfx/hud/hud@mpflag_spectator.tga", CVAR_WOLFINFO, 0, qfalse },
	{ &g_TeamName_Allies,           "g_TeamName_Allies",           "GAME_ALLIES",                      CVAR_WOLFINFO, 0, qfalse },
	{ &g_TeamName_Axis,             "g_TeamName_Axis",             "GAME_AXIS",                        CVAR_WOLFINFO, 0, qfalse },
	{ &g_TeamColor_Allies,          "g_TeamColor_Allies",          "0.5 0.5 1",                        CVAR_WOLFINFO, 0, qfalse },
	{ &g_TeamColor_Axis,            "g_TeamColor_Axis",            "1 0.5 0.5",                        CVAR_WOLFINFO, 0, qfalse },
	{ &g_smoothClients,             "g_smoothClients",             "1",                                0, 0, qfalse },
	{ &pmove_fixed,                 "pmove_fixed",                 "0",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &pmove_msec,                  "pmove_msec",                  "8",                                CVAR_SYSTEMINFO, 0, qfalse },
	{ &g_scriptMainMenu,            "g_scriptMainMenu",            "",                                 0, 0, qfalse },
	{ &bg_viewheight_standing,      "bg_viewheight_standing",      "60",                               CVAR_WOLFINFO, 0, qfalse },
	{ &bg_viewheight_crouched,      "bg_viewheight_crouched",      "40",                               CVAR_WOLFINFO, 0, qfalse },
	{ &bg_viewheight_prone,         "bg_viewheight_prone",         "11",                               CVAR_WOLFINFO, 0, qfalse },
	{ &bg_ladder_yawcap,            "bg_ladder_yawcap",            "100",                              CVAR_WOLFINFO, 0, qfalse },
	{ &bg_prone_yawcap,             "bg_prone_yawcap",             "85",                               CVAR_WOLFINFO, 0, qfalse },
	{ &bg_foliagesnd_minspeed,      "bg_foliagesnd_minspeed",      "40",                               CVAR_WOLFINFO, 0, qfalse },
	{ &bg_foliagesnd_maxspeed,      "bg_foliagesnd_maxspeed",      "180",                              CVAR_WOLFINFO, 0, qfalse },
	{ &bg_foliagesnd_slowinterval,  "bg_foliagesnd_slowinterval",  "1500",                             CVAR_WOLFINFO, 0, qfalse },
	{ &bg_foliagesnd_fastinterval,  "bg_foliagesnd_fastinterval",  "500",                              CVAR_WOLFINFO, 0, qfalse },
	{ &bg_foliagesnd_resetinterval, "bg_foliagesnd_resetinterval", "500",                              CVAR_WOLFINFO, 0, qfalse },
	{ &bg_fallDamageMinHeight,      "bg_fallDamageMinHeight",      "256",                              CVAR_SYSTEMINFO | CVAR_CHEAT, 0, qfalse },
	{ &bg_fallDamageMaxHeight,      "bg_fallDamageMaxHeight",      "480",                              CVAR_SYSTEMINFO | CVAR_CHEAT, 0, qfalse },
	{ &bg_debugWeaponAnim,          "bg_debugWeaponAnim",          "0",                                CVAR_CHEAT, 0, qfalse },
	{ &bg_debugWeaponState,         "bg_debugWeaponState",         "0",                                CVAR_CHEAT, 0, qfalse },
	{ &cg_bobAmplitudeStanding,     "cg_bobAmplitudeStanding",     "0.007",                            CVAR_WOLFINFO, 0, qfalse },
	{ &cg_bobAmplitudeDucked,       "cg_bobAmplitudeDucked",       "0.0075",                           CVAR_WOLFINFO, 0, qfalse },
	{ &cg_bobAmplitudeProne,        "cg_bobAmplitudeProne",        "0.03",                             CVAR_WOLFINFO, 0, qfalse },
	{ &cg_bobMax,                   "cg_bobMax",                   "8",                                CVAR_WOLFINFO, 0, qfalse },
	{ &g_bounds_width,              "g_bounds_width",              "30",                               CVAR_CHEAT, 0, qfalse },
	{ &g_bounds_height_standing,    "g_bounds_height_standing",    "70",                               CVAR_CHEAT, 0, qfalse },
	{ &g_NoScriptSpam,              "g_no_script_spam",            "0",                                0, 0, qfalse },
	{ &g_debugShowHit,              "g_debugShowHit",              "0",                                CVAR_CHEAT, 0, qfalse },
	{ &g_debugLocDamage,            "g_debugLocDamage",            "0",                                CVAR_CHEAT, 0, qfalse },
	{ &bg_debugAnim,                "g_debuganim",                 "0",                                CVAR_CHEAT, 0, qfalse },
	{ &bg_swingSpeed,               "bg_swingSpeed",               "0.2",                              CVAR_CHEAT, 0, qfalse },
	{ &g_useGear,                   "g_useGear",                   "1",                                CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_languagewarnings,          "cl_languagewarnings",         "0",                                0, 0, qfalse },
	{ &g_languagewarningsaserrors,  "cl_languagewarningsaserrors", "0",                                0, 0, qfalse },
	{ &g_dumpAnims,                 "g_dumpAnims",                 "-1",                               CVAR_CHEAT, 0, qfalse },
	{ &g_autoscreenshot,            "g_autoscreenshot",            "0",                                CVAR_ARCHIVE, 0, qfalse },
	{ &g_autodemo,                  "g_autodemo",                  "0",                                CVAR_ARCHIVE, 0, qfalse },
	{ &g_timeoutsAllowed,           "g_timeoutsallowed",           "0",                                CVAR_ARCHIVE | CVAR_SERVERINFO | CVAR_LATCH, 0, qfalse },
	{ &g_timeoutBank,               "g_timeoutBank",               "180000",                           CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_timeoutLength,             "g_timeoutlength",             "90000",                            CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &g_timeoutRecovery,           "g_timeoutRecovery",           "10000",                            CVAR_ARCHIVE | CVAR_LATCH, 0, qfalse },
	{ &ui_timeoutsAllowed,          "ui_timeoutsAllowed",          "180000",                           CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_timeoutBank,              "ui_timeoutBank",              "180000",                           CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_timeoutLength,            "ui_timeoutLength",            "90000",                            CVAR_SYSTEMINFO, 0, qfalse },
	{ &ui_timeoutRecovery,          "ui_timeoutRecovery",          "10000",                            CVAR_SYSTEMINFO, 0, qfalse },
};

static int gameCvarTableSize = sizeof( gameCvarTable ) / sizeof( gameCvarTable[0] );


/*
================
vmMain

This is the only way control passes into the module.
================
*/
int vmMain( int command, int arg0, int arg1, int arg2, int arg3 ) {
	int result;

	result = 0;

	switch ( command ) {
	case GAME_GETAPIVERSION:
		return GAME_API_VERSION;
	case GAME_INIT:
		G_InitGame( arg0, arg1, arg2, arg3 );
		break;
	case GAME_SHUTDOWN:
		G_ShutdownGame( arg0 );
		break;
	case GAME_CLIENT_CONNECT:
		result = (int)ClientConnect( arg0, arg1 );
		break;
	case GAME_CLIENT_THINK:
		ClientThink( arg0 );
		break;
	case GAME_GET_CLIENT_INFO:
		result = GetFollowPlayerState( arg0, (playerState_t *)arg1 );
		break;
	case GAME_CLIENT_USERINFO_CHANGED:
		ClientUserinfoChanged( arg0 );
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
	case GAME_UPDATE_CVARS:
		G_UpdateCvars();
		break;
	case GAME_RUN_FRAME:
		G_RunFrame( arg0 );
		break;
	case GAME_CONSOLE_COMMAND_SV:
		result = ConsoleCommand();
		break;
	case GAME_SCRIPT_FAR_HOOK:
		result = (int)Scr_FarHook( (void *)arg0 );
		break;
	case GAME_DOBJ_CALC_POSE:
		G_DObjCalcPose( &level.gentities[arg0] );
		break;
	case GAME_IS_VALID_WEAPON:
		result = arg0 >= 0 && arg0 <= BG_GetNumWeapons();
		break;
	case GAME_SET_SAVE_PERSIST:
		level.savepersist = arg0;
		break;
	case GAME_GET_SAVE_PERSIST:
		result = level.savepersist;
		break;
	case GAME_GET_CLIENT_STATE:
		result = (int)&level.clients[arg0].sess.cs;
		break;
	case GAME_GET_ARCHIVE_TIME:
		result = level.clients[arg0].sess.archiveTime;
		break;
	case GAME_SET_ARCHIVE_TIME:
		level.clients[arg0].sess.archiveTime = arg1;
		break;
	case GAME_GET_CLIENT_SCORE:
		result = level.clients[arg0].sess.score;
		break;
	case GAME_GET_FOG_OPAQUE_DISTSQRD:
		result = *(int *)&level.fFogOpaqueDistSqrd;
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
G_CompareActivateEntScores

qsort predicate: lowest score first, so the best-aimed candidate ends up at
index 0.
==============
*/
int QDECL G_CompareActivateEntScores( const void *a, const void *b ) {
	return (int)( ( (const useList_t *)a )->score - ( (const useList_t *)b )->score );
}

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
	float dist, dot, frac;
	trace_t trace;
	float tagMatrix[4][4];

	count = 0;
	numHidden = 0;
	client = ent->client;

	AngleVectors( client->ps.viewangles, forward, NULL, NULL );

	CalcMuzzlePoint( ent, muzzle );

	VectorSubtract( muzzle, activateRange, mins );
	VectorAdd( muzzle, activateRange, maxs );

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES, 0x200000 );

	for ( i = 0; i < numListedEntities; i++ ) {
		other = &g_entities[entityList[i]];
		if ( ent == other ) {
			continue;
		}
		// items and anything the map marked usable
		if ( other->s.eType != ET_ITEM && !( other->r.contents & 0x200000 ) ) {
			continue;
		}

		VectorAdd( other->r.absmax, other->r.absmin, center );
		VectorScale( center, 0.5f, center );
		VectorSubtract( center, muzzle, dir );
		dist = VectorNormalize( dir );
		if ( dist > 128.0f ) {
			continue;
		}

		dot = DotProduct( forward, dir );
		if ( dot <= 0.0f ) {
			continue;
		}
		if ( dot < 0.76f ) {
			continue;
		}

		frac = 1.0f - ( dot - 0.76f ) / ( 1.0f - 0.76f );
		activateEnts[count].score = frac * 256.0f;
		if ( other->s.eType == ET_ITEM && !BG_CanItemBeGrabbed( &other->s, &ent->client->ps, 0 ) ) {
			activateEnts[count].score += 10000.0f;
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
		if ( other->s.eType == ET_TURRET && G_DObjGetWorldTagMatrix( other, "tag_aim", tagMatrix ) ) {
			VectorCopy( tagMatrix[3], center );
		}

		trap_Trace( &trace, muzzle, vec3_origin, vec3_origin, center,
					client->ps.clientNum, MASK_SOLID );
		if ( trace.entityNum != ENTITYNUM_WORLD ) {
			break;
		}
		activateEnts[numBlocked].score += 100000.0f;
	}

	qsort( activateEnts, count, sizeof( activateEnts[0] ), G_CompareActivateEntScores );

	return count - numBlocked;
}

/*
==============
G_CheckForCursorHints

	server-side because there's info we want to show that the client
	just doesn't know about.  (door keys, turret use strings, items, etc.)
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

	client = ent->client;
	client->ps.serverCursorHint = 0;
	client->ps.serverCursorHintVal = 0;
	client->ps.serverCursorHintTrace.entityNum = ENTITYNUM_NONE;

	if ( ent->health <= 0 || ent->active ) {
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

	hintType = 0;
	for ( i = 0; i < numActivateEnts; i++ ) {
		other = activateEnts[i].ent;
		client->ps.serverCursorHintTrace.entityNum = other->s.number;

		if ( other->s.number == ENTITYNUM_WORLD ) {
			if ( ( client->ps.serverCursorHintTrace.surfaceFlags & SURF_LADDER )
				 && !( client->ps.pm_flags & PMF_LADDER ) ) {
				hintType = HINT_LADDER;
			}
		} else if ( !other->client ) {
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
				weapInfo = BG_GetInfoForWeapon( other->s.weapon );
				hintType = HINT_MG42;
				if ( *weapInfo->useHintString ) {
					hintString = weapInfo->iUseHintStringIndex;
				}
			} else if ( other->s.eType == ET_ITEM ) {
				item = &bg_itemlist[other->item - bg_itemlist];
				switch ( item->giType ) {
				case IT_WEAPON:
					hintType = item->giTag;
					if ( Com_BitCheck( ent->client->ps.weapons, item->giTag ) ) {
						hintType += HINT_AMMO_FIRST - 1;
					} else {
						hintType += HINT_WEAPON_FIRST - 1;
					}
					break;
				case IT_AMMO:
					hintType = item->giTag + ( HINT_AMMO_FIRST - 1 );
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

Triggers the trigger_lookat the player is aiming at
==============
*/
void G_CheckForPreventFriendlyFire( gentity_t *ent ) {
	gentity_t   *other;
	trace_t trace;
	const byte  *partState;
	vec3_t end;
	weaponParms fireInfo;

	ent->client->pLookatEnt = NULL;
	if ( ent->active ) {
		return;
	}

	CalcMuzzlePoints( &fireInfo, ent );

	if ( ent->client->ps.weapon && BG_GetInfoForWeapon( ent->client->ps.weapon )->rifleBullet ) {
		partState = riflePriorityMap;
	} else {
		partState = bulletPriorityMap;
	}

	VectorMA( fireInfo.muzzleTrace, 8192.0f, fireInfo.forward, end );

	trap_LocationalTrace( &trace, fireInfo.muzzleTrace, end, ent->s.number, 0x20000001, partState );
	if ( trace.entityNum >= ENTITYNUM_WORLD ) {
		return;
	}

	trap_LocationalTrace( &trace, fireInfo.muzzleTrace, end, ent->s.number, 0x22802001, partState );
	if ( trace.entityNum >= ENTITYNUM_WORLD ) {
		return;
	}

	other = &g_entities[trace.entityNum];
	if ( other->classname != scr_const.trigger_lookat ) {
		return;
	}

	ent->client->pLookatEnt = other;
	G_Trigger( other, ent );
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
	gentity_t   *e, *e2;
	int i, j;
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

	G_Printf( "%i teams with %i entities\n", c, c2 );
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

	if ( !Scr_IsValidGameType( g_gametype.string ) ) {
		G_Printf( "g_gametype %s is not a valid gametype, defaulting to dm\n", g_gametype.string );
		trap_Cvar_Set( "g_gametype", "dm" );
		trap_Cvar_Update( &g_gametype );
	}
}

/*
=================
G_UpdateCvars
=================
*/
void G_UpdateCvars( void ) {
	int i;
	cvarTable_t *cv;

	for ( i = 0, cv = gameCvarTable ; i < gameCvarTableSize ; i++, cv++ ) {
		if ( cv->vmCvar ) {
			trap_Cvar_Update( cv->vmCvar );

			if ( cv->modificationCount != cv->vmCvar->modificationCount ) {
				cv->modificationCount = cv->vmCvar->modificationCount;

				if ( cv->trackChange ) {
					trap_SendServerCommand( -1, 0, va( "e \"GAME_SERVER\x15: %s \x14GAME_CHANGEDTO\x15 %s\"",
													   cv->cvarName, cv->vmCvar->string ) );
				}
			}
		}
	}
}


/*
=================
G_SetUICvars

Mirror the server settings the ui menus show into their ui_ cvars
=================
*/
void G_SetUICvars( void ) {
	char buffer[256];

	trap_Cvar_VariableStringBuffer( "g_allowvote", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowvote", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteMapRestart", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteMapRestart", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteMapRotate", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteMapRotate", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteTypeMap", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteTypeMap", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteMap", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteMap", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteGameType", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteGameType", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteKick", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteKick", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteClientKick", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteClientKick", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteTempBanUser", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteTempBanUser", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteTempBanClient", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteTempBanClient", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteDrawFriend", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteDrawFriend", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteKillCam", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteKillCam", buffer );
	trap_Cvar_VariableStringBuffer( "g_allowVoteFriendlyFire", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_allowVoteFriendlyFire", buffer );
	trap_Cvar_VariableStringBuffer( "scr_drawfriend", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_drawfriend", buffer );
	trap_Cvar_VariableStringBuffer( "scr_friendlyfire", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_friendlyfire", buffer );
	trap_Cvar_VariableStringBuffer( "scr_killcam", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_killcam", buffer );
	trap_Cvar_VariableStringBuffer( "g_timeoutsAllowed", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_timeoutsAllowed", buffer );
	trap_Cvar_VariableStringBuffer( "g_timeoutBank", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_timeoutBank", buffer );
	trap_Cvar_VariableStringBuffer( "g_timeoutLength", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_timeoutLength", buffer );
	trap_Cvar_VariableStringBuffer( "g_timeoutRecovery", buffer, sizeof( buffer ) );
	trap_Cvar_Set( "ui_timeoutRecovery", buffer );
}

/*
=================
G_FreeEntities
=================
*/
void G_FreeEntities( void ) {
	int i;
	gentity_t   *ent;

	for ( i = 0, ent = g_entities ; i < level.num_entities ; i++, ent++ ) {
		if ( ent->inuse ) {
			G_FreeEntity( ent );
		}
	}

	if ( g_entities[ENTITYNUM_WORLD].inuse ) {
		G_FreeEntity( &g_entities[ENTITYNUM_WORLD] );
	}
}


/*
============
G_InitGame

============
*/
void G_InitGame( int levelTime, int randomSeed, int restart, int savepersist ) {
	int i;
	char serverinfo[MAX_STRING_CHARS];
	char css[MAX_STRING_CHARS];

	Swap_Init();

	G_Printf( "------- Game Initialization -------\n" );
	G_Printf( "gamename: %s\n", GAMEVERSION );
	G_Printf( "gamedate: %s\n", "Nov 10 2004" );

	srand( randomSeed );
	holdrand = trap_Milliseconds();

	Scr_ParseGameTypeList();

	if ( !restart || !savepersist ) {
		G_RegisterCvars();
	}

	G_ProcessIPBans();

	playerMins[1] = g_bounds_width.value * -0.5f;
	((unsigned int *)playerMins)[0] = ((unsigned int *)playerMins)[1];
	playerMaxs[1] = g_bounds_width.value * 0.5f;
	((unsigned int *)playerMaxs)[0] = ((unsigned int *)playerMaxs)[1];
	playerMaxs[2] = g_bounds_height_standing.value;

	// set some level globals
	memset( &level, 0, sizeof( level ) );

	memset( &bg, 0, sizeof( bg ) );
	memset( &bgs, 0, sizeof( bgs ) );

	level.alliesTimeoutBank = g_timeoutBank.integer;
	level.axisTimeoutBank = g_timeoutBank.integer;

	level.initializing = qtrue;
	level.time = levelTime;
	level.startTime = levelTime;

	// init the anim scripting
	bgs.animScriptData.soundIndex = trap_Com_SoundAliasString;
	bgs.animScriptData.playSound = G_AnimScriptSound;

	if ( g_log.string[0] ) {
		if ( g_logSync.integer ) {
			trap_FS_FOpenFile( g_log.string, &level.logFile, FS_APPEND_SYNC );
		} else {
			trap_FS_FOpenFile( g_log.string, &level.logFile, FS_APPEND );
		}
		if ( !level.logFile ) {
			G_Printf( "WARNING: Couldn't open logfile: %s\n", g_log.string );
		} else {
			trap_GetServerinfo( serverinfo, sizeof( serverinfo ) );
			G_LogPrintf( "------------------------------------------------------------\n" );
			G_LogPrintf( "InitGame: %s\n", serverinfo );
		}
	} else {
		G_Printf( "Not logging to disk.\n" );
	}

	BG_SetupWeaponInfo();
	GScr_LoadScripts();
	GScr_LoadConsts();

	trap_GetConfigstring( CS_SCORES, css, sizeof( css ) );
	Info_SetValueForKey( css, "winner", "0" );
	trap_SetConfigstring( CS_SCORES, css );

	// initialize all entities for this game
	memset( g_entities, 0, sizeof( g_entities ) );
	level.gentities = g_entities;

	// initialize all clients for this game
	level.maxclients = g_maxclients.integer;
	memset( g_clients, 0, sizeof( g_clients ) );
	level.clients = g_clients;

	// set client fields on player ents
	for ( i = 0 ; i < level.maxclients ; i++ ) {
		g_entities[i].client = level.clients + i;
	}

	// always leave room for the max number of clients,
	// even if they aren't all used, so numbers inside that
	// range are NEVER anything but clients
	level.num_entities = MAX_CLIENTS + BODY_QUEUE_SIZE;

	level.firstFreeEnt = NULL;
	level.lastFreeEnt = NULL;

	// let the server system know where the entites are
	trap_LocateGameData( g_entities, level.num_entities, sizeof( gentity_t ),
						 &level.clients[0].ps, sizeof( gclient_t ) );

	G_ParseHitLocDmgTable();

	if ( !restart ) {
		ClearRegisteredItems();
	}

	G_InitTurrets();

	// parse the key/value pairs and spawn gentities
	G_SpawnEntitiesFromString();

	// general initialization
	G_FindTeams();

	G_SetUICvars();

	SaveRegisteredItems();

	G_setfog( "0" );

	G_InitObjectives();

	G_Printf( "-----------------------------------\n" );

	Scr_AllocGameVariable( 1, level.time );

	Scr_SetLoading( qtrue );
	Scr_InitSystem();

	Scr_LoadGameType();

	Scr_LoadLevel();

	Scr_StartupGameType();

	level.initializing = qfalse;            // any future calls to G_Spawn*() will be errors
}

/*
=================
G_ShutdownGame
=================
*/
void G_ShutdownGame( int restart ) {
	if ( restart ) {
		G_Printf( "==== RestartGame ====\n" );
	} else {
		G_Printf( "==== ShutdownGame ====\n" );
	}

	if ( level.logFile ) {
		if ( restart ) {
			G_LogPrintf( "RestartGame:\n" );
		} else {
			G_LogPrintf( "ShutdownGame:\n" );
		}
		G_LogPrintf( "------------------------------------------------------------\n" );
		trap_FS_FCloseFile( level.logFile );
	}

	G_FreeEntities();
	HudElem_DestroyAll();

	if ( Scr_IsSystemActive( 1 ) ) {
		if ( !level.savepersist ) {
			trap_FreeClientScriptPers();
		}
		Scr_FreeGameVariable( level.savepersist == 0 );
		Scr_ShutdownSystem( 1 );
	}

	GScr_FreeScripts();
	Scr_FreeScripts( 1 );

	trap_FreeWeaponInfoMemory( 0 );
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

/*
========================================================================

PLAYER COUNTING / SCORE SORTING

========================================================================
*/

/*
========================
SendScoreboardMessageToAllIntermissionClients
========================
*/
void SendScoreboardMessageToAllIntermissionClients( void ) {
	int i;

	if ( !level.bUpdateScoresForIntermission ) {
		return;
	}

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		if ( level.clients[ i ].sess.connected == CON_CONNECTED
			 && level.clients[ i ].ps.pm_type == PM_INTERMISSION ) {
			DeathmatchScoreboardMessage( g_entities + i );
		}
	}

	level.bUpdateScoresForIntermission = 0;
}

/*
=============
SortRanks

=============
*/
int QDECL SortRanks( const void *a, const void *b ) {
	gclient_t   *ca, *cb;

	ca = &level.clients[*(int *)a];
	cb = &level.clients[*(int *)b];

	// sort connecting clients last
	if ( ca->sess.connected == CON_CONNECTING ) {
		return 1;
	}
	if ( cb->sess.connected == CON_CONNECTING ) {
		return -1;
	}

	// then spectators, in client order
	if ( ca->sess.cs.team == TEAM_SPECTATOR && cb->sess.cs.team == TEAM_SPECTATOR ) {
		if ( ca < cb ) {
			return -1;
		}
		if ( ca > cb ) {
			return 1;
		}
		return 0;
	}
	if ( ca->sess.cs.team == TEAM_SPECTATOR ) {
		return 1;
	}
	if ( cb->sess.cs.team == TEAM_SPECTATOR ) {
		return -1;
	}

	// then sort by score, and by fewest deaths within a tie
	if ( ca->sess.score > cb->sess.score ) {
		return -1;
	}
	if ( ca->sess.score < cb->sess.score ) {
		return 1;
	}
	if ( ca->sess.deaths < cb->sess.deaths ) {
		return -1;
	}
	if ( ca->sess.deaths > cb->sess.deaths ) {
		return 1;
	}
	return 0;
}

/*
============
CalculateRanks

Recalculates the score ranks of all players
This will be called on every client connect, begin, disconnect, death,
and team change.
============
*/
void CalculateRanks( void ) {
	int i;

	level.numConnectedClients = 0;
	level.numVotingClients = 0;         // don't count bots

	for ( i = 0; i < level.maxclients; i++ ) {
		if ( level.clients[i].sess.connected ) {
			level.sortedClients[level.numConnectedClients] = i;
			level.numConnectedClients++;

			if ( level.clients[i].sess.cs.team != TEAM_SPECTATOR
				 && level.clients[i].sess.connected == CON_CONNECTED ) {
				level.numVotingClients++;
			}
		}
	}

	qsort( level.sortedClients, level.numConnectedClients,
		   sizeof( level.sortedClients[0] ), SortRanks );

	level.bUpdateScoresForIntermission = 1;
}

/*
=============
ExitLevel

When the intermission has been exited, the server is either killed
or moved to a new level based on the map rotation
=============
*/
void ExitLevel( void ) {
	int i;
	gclient_t *cl;

	trap_SendConsoleCommand( EXEC_APPEND, "map_rotate\n" );

	// reset all the scores so we don't enter the intermission again
	level.teamScores[TEAM_AXIS] = 0;
	level.teamScores[TEAM_ALLIES] = 0;
	for ( i = 0 ; i < g_maxclients.integer ; i++ ) {
		cl = level.clients + i;
		if ( cl->sess.connected != CON_CONNECTED ) {
			continue;
		}
		cl->sess.score = 0;
	}

	// change all client states to connecting, so the early players into the
	// next level will know the others aren't done reconnecting
	for ( i = 0 ; i < g_maxclients.integer ; i++ ) {
		if ( level.clients[i].sess.connected == CON_CONNECTED ) {
			level.clients[i].sess.connected = CON_CONNECTING;
		}
	}

	G_LogPrintf( "ExitLevel: executed\n" );
}

/*
=================
G_LogPrintf

Print to the logfile with a time stamp if it is open
=================
*/
void QDECL G_LogPrintf( const char *fmt, ... ) {
	va_list argptr;
	char string[1024];
	char string2[1024];
	int min, tens, sec;

	if ( !level.logFile ) {
		return;
	}

	va_start( argptr, fmt );
	vsprintf( string2, fmt, argptr );
	va_end( argptr );

	sec = level.time / 1000;

	min = sec / 60;
	sec -= min * 60;
	tens = sec / 10;
	sec -= tens * 10;

	Com_sprintf( string, sizeof( string ), "%3i:%i%i %s", min, tens, sec, string2 );

	trap_FS_Write( string, strlen( string ), level.logFile );
}

/*
==================
CheckVote
==================
*/
void CheckVote( void ) {
	int needed;

	if ( level.voteExecuteTime && level.voteExecuteTime < trap_Milliseconds() ) {
		level.voteExecuteTime = 0;
		trap_SendConsoleCommand( EXEC_APPEND, va( "%s\n", level.voteString ) );
	}
	if ( !level.voteTime ) {
		return;
	}
	if ( trap_Milliseconds() - level.voteTime >= 0 ) {
		trap_SendServerCommand( -1, 0, "e \"GAME_VOTEFAILED\"" );
	} else {
		needed = level.numVotingClients / 2 + 1;
		if ( level.voteYes >= needed ) {
			// execute the command, then remove the vote
			trap_SendServerCommand( -1, 0, "e \"GAME_VOTEPASSED\"" );
			level.voteExecuteTime = trap_Milliseconds() + 3000;
		} else if ( level.voteNo > level.numVotingClients - needed ) {
			// same behavior as a timeout
			trap_SendServerCommand( -1, 0, "e \"GAME_VOTEFAILED\"" );
		} else {
			// still waiting for a majority
			return;
		}
	}
	level.voteTime = 0;
	trap_SetConfigstring( CS_VOTE_TIME, "" );
}


/*
==================
CheckMatchTimeout

Run out the timeout clock, then the recovery period that follows it
==================
*/
void CheckMatchTimeout( void ) {
	if ( level.timeoutRecoveryTime && level.timeoutRecoveryTime < trap_Milliseconds() ) {
		level.timeoutRecoveryTime = 0;
		trap_SetConfigstring( CS_MATCHTIMEOUT_TIME, "" );
		trap_Cvar_Set( "timescale", "1" );
		return;
	}

	if ( !level.timeoutLength ) {
		return;
	}
	if ( level.timeoutLength + level.timeoutStartTime > trap_Milliseconds() ) {
		return;
	}

	Com_sprintf( level.timeoutString, sizeof( level.timeoutString ), "PATCH_1_5_TIMEOUT_ENDING\x15" );

	if ( level.timeoutTeam == TEAM_ALLIES ) {
		level.alliesTimeoutBank -= level.timeoutLength;
	} else {
		level.axisTimeoutBank -= level.timeoutLength;
	}
	level.timeoutLength = 0;
	level.timeoutRecoveryTime = trap_Milliseconds() + g_timeoutRecovery.integer;

	trap_SetConfigstring( CS_MATCHTIMEOUT_TIME, va( "%i", g_timeoutRecovery.integer ) );
	trap_SetConfigstring( CS_MATCHTIMEOUT_STRING, level.timeoutString );
	trap_SendServerCommand( -1, 0, "e \"PATCH_1_5_TIMEOUT_EXPIRED\"" );
}

/*
==================
G_UpdateObjectiveToClients
==================
*/
void G_UpdateObjectiveToClients( void ) {
	int i, j;
	gentity_t   *ent;
	gclient_t   *client;
	int team;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		ent = &level.gentities[i];
		if ( !ent->inuse ) {
			continue;
		}
		client = ent->client;
		team = client->sess.cs.team;

		for ( j = 0 ; j < MAX_OBJECTIVES ; j++ ) {
			if ( level.objectives[j].state
				 && ( !level.objectives[j].teamNum || level.objectives[j].teamNum == team ) ) {
				client->ps.objective[j] = level.objectives[j];
			} else {
				client->ps.objective[j].state = OBJST_EMPTY;
			}
		}
	}
}

/*
==================
G_UpdateHudElemsToClients
==================
*/
void G_UpdateHudElemsToClients( void ) {
	int i;
	gentity_t   *ent;

	for ( i = 0 ; i < level.maxclients ; i++ ) {
		ent = &level.gentities[i];
		if ( ent->inuse ) {
			HudElem_UpdateClient( ent->client, ent->s.number,
								  HE_UPDATE_ARCHIVAL | HE_UPDATE_CURRENT );
		}
	}
}

/*
=============
G_RunThink

Runs thinking code for this frame if necessary
=============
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
	ent->think( ent );
}

/*
================
DebugDumpAnims
================
*/
void DebugDumpAnims( void ) {
	int entnum;

	entnum = g_dumpAnims.integer;
	if ( entnum < 0 || entnum >= MAX_GENTITIES ) {
		return;
	}
	trap_DObjDisplayAnim( &level.gentities[entnum] );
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
		if ( ent->flags & 0x4000 ) {
			break;
		}
		if ( !G_DObjUpdateServerTime( ent, qtrue ) ) {
			break;
		}
		Scr_RunCurrentThreads();
	}
}

/*
================
G_XAnimUpdate
================
*/
void G_XAnimUpdate( void ) {
	int i;
	gentity_t   *ent;

	for ( i = 0, ent = g_entities ; i < level.num_entities ; i++, ent++ ) {
		if ( ent->inuse ) {
			trap_DObjInitServerTime( ent, level.frameTime * 0.001f );
		}
	}

	for ( i = 0, ent = g_entities ; i < level.num_entities ; i++, ent++ ) {
		G_XAnimUpdateEnt( ent );
	}
}

/*
================
G_RunFrameForEntity
================
*/
void G_RunFrameForEntity( gentity_t *ent ) {
	if ( ent->processedFrame == level.framenum ) {
		return;
	}
	ent->processedFrame = level.framenum;

	// check EF_NODRAW status for non-clients
	if ( !ent->client ) {
		if ( ent->flags & FL_NODRAW ) {
			ent->s.eFlags |= EF_NODRAW;
		} else {
			ent->s.eFlags &= ~EF_NODRAW;
		}
	}

	// clear events that are too old
	if ( level.time - ent->eventTime > EVENT_VALID_MSEC ) {
		if ( ent->freeAfterEvent ) {
			// tempEntities or dropped items completely go away after their event
			G_FreeEntity( ent );
			return;
		}
		if ( ent->unlinkAfterEvent ) {
			// items that will respawn will hide themselves after their pickup event
			ent->unlinkAfterEvent = qfalse;
			trap_UnlinkEntity( ent );
		}
	}

	// let the server know about bbox or capsule collision
	if ( ent->s.eFlags & EF_CAPSULE ) {
		ent->r.svFlags |= SVF_CAPSULE;
	} else {
		ent->r.svFlags &= ~SVF_CAPSULE;
	}

	// temporary entities don't think
	if ( ent->freeAfterEvent ) {
		return;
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
G_RunFrame

Advances the non-player objects in the world
================
*/
void G_RunFrame( int levelTime ) {
	int i, j;
	gentity_t   *ent;
	gentity_t   *trigger, *other;
	trigger_info_t *nw;
	byte notified[MAX_GENTITIES];
	byte pass;
	qboolean again;

	level.framenum++;
	level.previousTime = level.time;
	level.time = levelTime;
	level.frameTime = level.time - level.previousTime;

	bg.time = levelTime;
	bg.latestSnapshotTime = levelTime;
	bg.frametime = level.frameTime;

	// get any cvar changes
	G_UpdateCvars();

	// notify the trigger touches, each trigger once a pass; touched again
	// it waits for the next pass so the scripts can run in between
	memset( notified, 0, sizeof( notified ) );
	pass = 0;
	do {
		again = qfalse;
		pass++;
		for ( i = 0 ; i < level.pendingTriggerListSize ; i++ ) {
			nw = &level.pendingTriggerList[i];
			trigger = &g_entities[nw->entnum];
			if ( trigger->useCount == nw->useCount ) {
				other = &g_entities[nw->otherEntnum];
				if ( other->useCount == nw->otherUseCount ) {
					if ( notified[nw->entnum] == pass ) {
						again = qtrue;
						continue;
					}
					notified[nw->entnum] = pass;
					Scr_AddEntity( other );
					Scr_Notify( trigger, scr_const.trigger, 1 );
				}
			}

			level.pendingTriggerListSize--;
			i--;
			*nw = level.pendingTriggerList[level.pendingTriggerListSize];
		}
		Scr_RunCurrentThreads();
	} while ( again );

	level.pendingTriggerListSize = 0;

	G_XAnimUpdate();

	Scr_SetTime( level.time );

	// update the players if the bounds cvars changed
	if ( level.playerSizeWidth != g_bounds_width.value
		 || level.playerSizeHeight != g_bounds_height_standing.value ) {
		level.playerSizeWidth = g_bounds_width.value;
		level.playerSizeHeight = g_bounds_height_standing.value;

		playerMins[0] = playerMins[1] = g_bounds_width.value * -0.5f;
		playerMaxs[0] = playerMaxs[1] = g_bounds_width.value * 0.5f;
		playerMaxs[2] = g_bounds_height_standing.value;

		for ( i = 0, ent = g_entities ; i < MAX_CLIENTS ; i++, ent++ ) {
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

		for ( i = 0, ent = g_entities ; i < MAX_CLIENTS ; i++, ent++ ) {
			if ( ent->inuse ) {
				ent->client->ps.proneViewHeight = bg_viewheight_prone.integer;
				ent->client->ps.crouchViewHeight = bg_viewheight_crouched.integer;
				ent->client->ps.standViewHeight = bg_viewheight_standing.integer;
			}
		}
	}

	//
	// go through all allocated objects
	//
	for ( i = 0, ent = g_entities ; i < level.num_entities ; i++, ent++ ) {
		if ( !ent->inuse ) {
			continue;
		}
		// the entity it is linked to runs first
		if ( ent->tagInfo ) {
			G_RunFrameForEntity( ent->tagInfo->parent );
		}
		G_RunFrameForEntity( ent );
	}

	G_UpdateObjectiveToClients();
	G_UpdateHudElemsToClients();

	// perform final fixups on the players
	for ( i = 0, ent = g_entities ; i < level.maxclients ; i++, ent++ ) {
		if ( ent->inuse ) {
			ClientEndFrame( ent );
		}
	}

	// update to team status?
	CheckTeamStatus();

	// cancel vote if timed out
	CheckVote();

	CheckMatchTimeout();

	SendScoreboardMessageToAllIntermissionClients();

	if ( g_listEntity.integer ) {
		for ( j = 0 ; j < MAX_GENTITIES ; j++ ) {
			G_Printf( "%4i: %s\n", j, SL_ConvertToString( g_entities[j].classname ) );
		}
		trap_Cvar_Set( "g_listEntity", "0" );
	}

	if ( level.bRegisterItems ) {
		SaveRegisteredItems();
	}

	DebugDumpAnims();
}
