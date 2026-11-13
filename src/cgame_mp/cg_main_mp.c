// cg_main_mp.c -- initialization and primary entry point for cgame

#include "cg_local.h"
#include "../ui_mp/ui_shared.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void        BG_SetupWeaponInfo( void );

cg_t cg;
cgs_t cgs;
centity_t cg_entities[MAX_GENTITIES];
weaponInfo_t cg_weapons[MAX_WEAPONS];
itemInfo_t cg_items[MAX_ITEMS];

displayContextDef_t cgDC;

vmCvar_t cg_ignore;
vmCvar_t cg_drawGun;
vmCvar_t cg_cursorHints;
vmCvar_t cg_hintFadeTime;
vmCvar_t cg_fov;
vmCvar_t cg_viewsize;
vmCvar_t cg_letterbox;
vmCvar_t cg_stereoSeparation;
vmCvar_t cg_shadows;
vmCvar_t cg_draw2D;
vmCvar_t cg_drawStatus;
vmCvar_t cg_drawFPS;
vmCvar_t cg_drawSoundOverlay;
vmCvar_t cg_drawScriptUsage;
vmCvar_t cg_drawShader;
vmCvar_t cg_drawSnapshot;
vmCvar_t cg_drawCrosshair;
vmCvar_t cg_drawCrosshairNames;
vmCvar_t cg_drawCrosshairPickups;
vmCvar_t cg_drawRewards;
vmCvar_t cg_hudAlpha;
vmCvar_t cg_hudCompassSize;
vmCvar_t cg_hudCompassMaxRange;
vmCvar_t cg_hudCompassMinRange;
vmCvar_t cg_hudCompassMinRadius;
vmCvar_t cg_hudCompassSpringyPointers;
vmCvar_t cg_hudObjectiveMinHeight;
vmCvar_t cg_hudObjectiveMaxHeight;
vmCvar_t cg_hudObjectiveMaxRange;
vmCvar_t cg_hudObjectiveMinAlpha;
vmCvar_t cg_hudStanceFlash_r;
vmCvar_t cg_hudStanceFlash_g;
vmCvar_t cg_hudStanceFlash_b;
vmCvar_t cg_hudStanceHintPrints;
vmCvar_t cg_hudDamageIconWidth;
vmCvar_t cg_hudDamageIconHeight;
vmCvar_t cg_hudDamageIconOffset;
vmCvar_t cg_hudDamageIconTime;
vmCvar_t cg_hudDamageIconInScope;
vmCvar_t cg_weaponCycleDelay;
vmCvar_t cg_weaponSelect;
vmCvar_t cg_crosshairAlpha;
vmCvar_t cg_crosshairAlphaMin;
vmCvar_t cg_crosshairDynamic;
vmCvar_t cg_crosshairNoGun;
vmCvar_t cg_brass;
vmCvar_t cg_marks;
vmCvar_t cg_lagometer;
vmCvar_t cg_railTrailTime;
vmCvar_t cg_gunX;
vmCvar_t cg_gunY;
vmCvar_t cg_gunZ;
vmCvar_t cg_gun_move_f;
vmCvar_t cg_gun_move_r;
vmCvar_t cg_gun_move_u;
vmCvar_t cg_gun_ofs_f;
vmCvar_t cg_gun_ofs_r;
vmCvar_t cg_gun_ofs_u;
vmCvar_t cg_gun_move_rate;
vmCvar_t cg_gun_move_minspeed;
vmCvar_t cg_centertime;
vmCvar_t cg_bobAmplitudeStanding;
vmCvar_t cg_bobAmplitudeDucked;
vmCvar_t cg_bobAmplitudeProne;
vmCvar_t cg_bobMax;
vmCvar_t cg_skybox;
vmCvar_t cg_debugProneCheck;
vmCvar_t cg_debugProneCheckDepthCheck;
vmCvar_t cg_debugposition;
vmCvar_t cg_debugevents;
vmCvar_t cg_errordecay;
vmCvar_t cg_nopredict;
vmCvar_t cg_noplayeranims;
vmCvar_t cg_showmiss;
vmCvar_t cg_footsteps;
vmCvar_t cg_tracerchance;
vmCvar_t cg_tracerwidth;
vmCvar_t cg_tracerSpeed;
vmCvar_t cg_tracerlength;
vmCvar_t cg_thirdPersonRange;
vmCvar_t cg_thirdPersonAngle;
vmCvar_t cg_thirdPerson;
vmCvar_t cg_chatTime;
vmCvar_t cg_chatHeight;
vmCvar_t cg_predictItems;
vmCvar_t cg_drawTeamOverlay;
vmCvar_t cg_stats;
vmCvar_t cg_timescale;
vmCvar_t pmove_fixed;
vmCvar_t pmove_msec;
vmCvar_t cg_hudFiles;
vmCvar_t cl_stance;
vmCvar_t cl_stanceTemp;
vmCvar_t cg_noTaunt;
vmCvar_t cg_voiceSpriteTime;
vmCvar_t cg_teamChatsOnly;
vmCvar_t cg_noVoiceChats;
vmCvar_t cg_noVoiceText;
vmCvar_t cl_paused;
vmCvar_t g_synchronousClients;
vmCvar_t cg_currentSelectedPlayer;
vmCvar_t cg_currentSelectedPlayerName;
vmCvar_t cg_deadbodyque;
vmCvar_t cg_gametype;
vmCvar_t cg_norender;
vmCvar_t cg_animState;
vmCvar_t cl_waitForFire;
vmCvar_t cg_dumpAnims;
vmCvar_t cg_autoscreenshot;
vmCvar_t cg_autodemo;
vmCvar_t cg_showdemoname;
vmCvar_t cg_developer;
vmCvar_t con_minicon;
vmCvar_t cg_version;
vmCvar_t cg_subtitles;
vmCvar_t cg_subtitleMinTime;
vmCvar_t cg_subtitleWidth;
vmCvar_t cg_gameMessageWidth;
vmCvar_t cg_gameBoldMessageWidth;
vmCvar_t cl_languagewarnings;
vmCvar_t cl_languagewarningsaserrors;
vmCvar_t cg_objectiveText;
vmCvar_t cg_scoreboardScrollStep;
vmCvar_t cg_descriptiveText;
vmCvar_t cg_r_optimize;
vmCvar_t cg_r_optimizeXModels;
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
vmCvar_t cg_shock_screenBlendTime;
vmCvar_t cg_shock_screenBlendFadeTime;
vmCvar_t cg_shock_viewKickPeriod;
vmCvar_t cg_shock_viewKickRadius;
vmCvar_t cg_shock_sound;
vmCvar_t cg_shock_soundFadeInTime;
vmCvar_t cg_shock_soundFadeOutTime;
vmCvar_t cg_shock_soundLoopFadeTime;
vmCvar_t cg_shock_soundLoopEndDelay;
vmCvar_t cg_shock_soundRoomType;
vmCvar_t cg_shock_soundWetLevel;
vmCvar_t cg_shock_soundModEndDelay;
vmCvar_t cg_shock_volume_auto;
vmCvar_t cg_shock_volume_menu;
vmCvar_t cg_shock_volume_weapon;
vmCvar_t cg_shock_volume_voice;
vmCvar_t cg_shock_volume_item;
vmCvar_t cg_shock_volume_body;
vmCvar_t cg_shock_volume_local;
vmCvar_t cg_shock_volume_music;
vmCvar_t cg_shock_volume_announcer;
vmCvar_t cg_shock_volume_shellshock;
vmCvar_t cg_shock_mouse;
vmCvar_t cg_shock_mouse_maxpitchspeed;
vmCvar_t cg_shock_mouse_maxyawspeed;
vmCvar_t cg_shock_mouse_sensitivityscale;
vmCvar_t cg_shock_mouse_fadeTime;
vmCvar_t cg_debuganim;
vmCvar_t bg_swingSpeed;
vmCvar_t cg_blood;
vmCvar_t cl_serverloadmap;
vmCvar_t cl_serverloadgametype;
vmCvar_t cl_serverloadwaiting;

typedef struct cvarTable_t {
	vmCvar_t    *vmCvar;
	char        *cvarName;
	char        *defaultString;
	int cvarFlags;
} cvarTable_t;

cvarTable_t cvarTable[] = {
	{ &cg_ignore, "cg_ignore", "0", 0 },  // used for debugging
	{ &cg_drawGun, "cg_drawGun", "1", CVAR_ARCHIVE | CVAR_CHEAT },
	{ &cg_cursorHints, "cg_cursorHints", "3", CVAR_ARCHIVE },
	{ &cg_hintFadeTime, "cg_hintFadeTime", "100", CVAR_ARCHIVE },
	{ &cg_fov, "cg_fov", "80", CVAR_ARCHIVE | CVAR_CHEAT },
	{ &cg_viewsize, "cg_viewsize", "100", CVAR_ARCHIVE },
	{ &cg_letterbox, "cg_letterbox", "0", CVAR_TEMP },
	{ &cg_stereoSeparation, "cg_stereoSeparation", "0.4", CVAR_ARCHIVE },
	{ &cg_shadows, "cg_shadows", "0", CVAR_ARCHIVE | CVAR_CHEAT },
	{ &cg_draw2D, "cg_draw2D", "1", CVAR_CHEAT },
	{ &cg_drawStatus, "cg_drawStatus", "1", CVAR_ARCHIVE },
	{ &cg_drawFPS, "cg_drawFPS", "0", CVAR_ARCHIVE },
	{ &cg_drawSoundOverlay, "cg_drawSoundOverlay", "0", 0 },
	{ &cg_drawScriptUsage, "cg_drawScriptUsage", "0", 0 },
	{ &cg_drawShader, "cg_drawShader", "0", CVAR_CHEAT },
	{ &cg_drawSnapshot, "cg_drawSnapshot", "0", CVAR_ARCHIVE },
	{ &cg_drawCrosshair, "cg_drawCrosshair", "1", CVAR_ARCHIVE },
	{ &cg_drawCrosshairNames, "cg_drawCrosshairNames", "1", CVAR_ARCHIVE },
	{ &cg_drawCrosshairPickups, "cg_drawCrosshairPickups", "1", CVAR_ARCHIVE },
	{ &cg_drawRewards, "cg_drawRewards", "1", CVAR_ARCHIVE },
	{ &cg_hudAlpha, "cg_hudAlpha", "1.0", CVAR_ARCHIVE },
	{ &cg_hudCompassSize, "cg_hudCompassSize", "1.0", CVAR_ARCHIVE },
	{ &cg_hudCompassMaxRange, "cg_hudCompassMaxRange", "1024", CVAR_ARCHIVE },
	{ &cg_hudCompassMinRange, "cg_hudCompassMinRange", "0", CVAR_ARCHIVE },
	{ &cg_hudCompassMinRadius, "cg_hudCompassMinRadius", "0", CVAR_ARCHIVE },
	{ &cg_hudCompassSpringyPointers, "cg_hudCompassSpringyPointers", "0", CVAR_ARCHIVE },
	{ &cg_hudObjectiveMinHeight, "cg_hudObjectiveMinHeight", "-70", CVAR_ARCHIVE },
	{ &cg_hudObjectiveMaxHeight, "cg_hudObjectiveMaxHeight", "70", CVAR_ARCHIVE },
	{ &cg_hudObjectiveMaxRange, "cg_hudObjectiveMaxRange", "2048", CVAR_ARCHIVE },
	{ &cg_hudObjectiveMinAlpha, "cg_hudObjectiveMinAlpha", "1", CVAR_ARCHIVE },
	{ &cg_hudStanceFlash_r, "cg_hudStanceFlash_r", "1.0", 0 },
	{ &cg_hudStanceFlash_g, "cg_hudStanceFlash_g", "1.0", 0 },
	{ &cg_hudStanceFlash_b, "cg_hudStanceFlash_b", "0.3", 0 },
	{ &cg_hudStanceHintPrints, "cg_hudStanceHintPrints", "0", CVAR_ARCHIVE },
	{ &cg_hudDamageIconWidth, "cg_hudDamageIconWidth", "128", CVAR_ARCHIVE },
	{ &cg_hudDamageIconHeight, "cg_hudDamageIconHeight", "64", CVAR_ARCHIVE },
	{ &cg_hudDamageIconOffset, "cg_hudDamageIconOffset", "32", CVAR_ARCHIVE },
	{ &cg_hudDamageIconTime, "cg_hudDamageIconTime", "2000", CVAR_ARCHIVE },
	{ &cg_hudDamageIconInScope, "cg_hudDamageIconInScope", "0", CVAR_ARCHIVE | CVAR_CHEAT },
	{ &cg_weaponCycleDelay, "cg_weaponCycleDelay", "0", CVAR_ARCHIVE },
	{ &cg_weaponSelect, "cg_weaponSelect", "0", CVAR_ROM },
	{ &cg_crosshairAlpha, "cg_crosshairAlpha", "1.0", CVAR_ARCHIVE },
	{ &cg_crosshairAlphaMin, "cg_crosshairAlphaMin", "0.7", CVAR_ARCHIVE },
	{ &cg_crosshairDynamic, "cg_crosshairDynamic", "0", CVAR_ARCHIVE },
	{ &cg_crosshairNoGun, "cg_crosshairNoGun", "gfx/reticle/hud@center_ads.tga", CVAR_ARCHIVE },
	{ &cg_brass, "cg_brass", "1", CVAR_ARCHIVE },
	{ &cg_marks, "cg_marks", "1", CVAR_ARCHIVE },
	{ &cg_lagometer, "cg_lagometer", "0", CVAR_ARCHIVE },
	{ &cg_railTrailTime, "cg_railTrailTime", "400", CVAR_ARCHIVE },
	{ &cg_gunX, "cg_gunX", "0", CVAR_CHEAT },
	{ &cg_gunY, "cg_gunY", "0", CVAR_CHEAT },
	{ &cg_gunZ, "cg_gunZ", "0", CVAR_CHEAT },
	{ &cg_gun_move_f, "cg_gun_move_f", "0", CVAR_CHEAT },
	{ &cg_gun_move_r, "cg_gun_move_r", "0", CVAR_CHEAT },
	{ &cg_gun_move_u, "cg_gun_move_u", "0", CVAR_CHEAT },
	{ &cg_gun_ofs_f, "cg_gun_ofs_f", "0", CVAR_CHEAT },
	{ &cg_gun_ofs_r, "cg_gun_ofs_r", "0", CVAR_CHEAT },
	{ &cg_gun_ofs_u, "cg_gun_ofs_u", "0", CVAR_CHEAT },
	{ &cg_gun_move_rate, "cg_gun_move_rate", "0", CVAR_CHEAT },
	{ &cg_gun_move_minspeed, "cg_gun_move_minspeed", "0", CVAR_CHEAT },
	{ &cg_centertime, "cg_centertime", "5", CVAR_CHEAT },
	{ &cg_skybox, "cg_skybox", "1", CVAR_CHEAT },
	{ &cg_debugProneCheck, "cg_debugProneCheck", "0", CVAR_CHEAT },
	{ &cg_debugProneCheckDepthCheck, "cg_debugProneCheckDepthCheck", "1", CVAR_CHEAT },
	{ &cg_debugposition, "cg_debugposition", "0", CVAR_CHEAT },
	{ &cg_debugevents, "cg_debugevents", "0", CVAR_CHEAT },
	{ &cg_errordecay, "cg_errordecay", "100", 0 },
	{ &cg_nopredict, "cg_nopredict", "0", 0 },
	{ &cg_noplayeranims, "cg_noplayeranims", "0", CVAR_CHEAT },
	{ &cg_showmiss, "cg_showmiss", "0", 0 },
	{ &cg_footsteps, "cg_footsteps", "1", CVAR_CHEAT },
	{ &cg_tracerchance, "cg_tracerchance", "0.4", CVAR_CHEAT },
	{ &cg_tracerwidth, "cg_tracerwidth", "0.8", CVAR_CHEAT },
	{ &cg_tracerSpeed, "cg_tracerSpeed", "4500", CVAR_CHEAT },
	{ &cg_tracerlength, "cg_tracerlength", "160", CVAR_CHEAT },
	{ &cg_thirdPersonRange, "cg_thirdPersonRange", "120", CVAR_CHEAT },
	{ &cg_thirdPersonAngle, "cg_thirdPersonAngle", "0", CVAR_CHEAT },
	{ &cg_thirdPerson, "cg_thirdPerson", "0", CVAR_CHEAT },
	{ &cg_chatTime, "cg_chatTime", "12000", CVAR_ARCHIVE },
	{ &cg_chatHeight, "cg_chatHeight", "8", CVAR_ARCHIVE },
	{ &cg_predictItems, "cg_predictItems", "1", CVAR_ARCHIVE },
	{ &cg_drawTeamOverlay, "cg_drawTeamOverlay", "2", CVAR_ARCHIVE },
	{ &cg_stats, "cg_stats", "0", 0 },
	{ &cg_timescale, "timescale", "1", CVAR_CHEAT },
	{ &pmove_fixed, "pmove_fixed", "0", 0 },
	{ &pmove_msec, "pmove_msec", "8", 0 },
	{ &cg_hudFiles, "cg_hudFiles", "ui_mp/hud.txt", 0 },
	{ &cl_stance, "cl_stance", "0", CVAR_TEMP },
	{ &cl_stanceTemp, "cl_stanceTemp", "0", CVAR_TEMP },
	{ &cg_noTaunt, "cg_noTaunt", "0", CVAR_ARCHIVE },
	{ &cg_voiceSpriteTime, "cg_voiceSpriteTime", "6000", CVAR_ARCHIVE },
	{ &cg_teamChatsOnly, "cg_teamChatsOnly", "0", CVAR_ARCHIVE },
	{ &cg_noVoiceChats, "cg_noVoiceChats", "0", CVAR_ARCHIVE },
	{ &cg_noVoiceText, "cg_noVoiceText", "0", CVAR_ARCHIVE },
	{ &cl_paused, "cl_paused", "0", CVAR_ROM },
	{ &g_synchronousClients, "g_synchronousClients", "0", 0 },
	{ &cg_currentSelectedPlayer, "cg_currentSelectedPlayer", "0", CVAR_ARCHIVE },
	{ &cg_currentSelectedPlayerName, "cg_currentSelectedPlayerName", "", CVAR_ARCHIVE },
	{ &cg_deadbodyque, "cg_deadbodyque", "32", CVAR_ARCHIVE },
	{ &cg_gametype, "g_gametype", "dm", 0 },
	{ &cg_norender, "cg_norender", "0", 0 },
	{ &cg_animState, "cg_animState", "0", CVAR_CHEAT },
	{ &cl_waitForFire, "cl_waitForFire", "0", CVAR_ROM },
	{ &cg_dumpAnims, "cg_dumpAnims", "-1", CVAR_CHEAT },
	{ &cg_autoscreenshot, "cg_autoscreenshot", "0", CVAR_ARCHIVE },
	{ &cg_autodemo, "cg_autodemo", "0", CVAR_ARCHIVE },
	{ &cg_showdemoname, "cg_showdemoname", "1", CVAR_ARCHIVE },
	{ &cg_developer, "developer", "0", CVAR_TEMP },
	{ &con_minicon, "con_minicon", "0", CVAR_ARCHIVE },
	{ &cg_version, "version", "0", CVAR_TEMP },
	{ &cg_subtitles, "cg_subtitles", "1", CVAR_ARCHIVE },
	{ &cg_subtitleMinTime, "cg_subtitleMinTime", "3", CVAR_ARCHIVE },
	{ &cg_subtitleWidth, "cg_subtitleWidth", "80", CVAR_ARCHIVE },
	{ &cg_gameMessageWidth, "cg_gameMessageWidth", "70", CVAR_ARCHIVE },
	{ &cg_gameBoldMessageWidth, "cg_gameBoldMessageWidth", "60", CVAR_ARCHIVE },
	{ &cl_languagewarnings, "cl_languagewarnings", "0", 0 },
	{ &cl_languagewarningsaserrors, "cl_languagewarningsaserrors", "0", 0 },
	{ &cg_objectiveText, "cg_objectiveText", "", 0 },
	{ &cg_scoreboardScrollStep, "cg_scoreboardScrollStep", "3", CVAR_ARCHIVE },
	{ &cg_descriptiveText, "cg_descriptiveText", "1", CVAR_ARCHIVE },
	{ &cg_r_optimize, "r_optimize", "1", CVAR_LATCH },
	{ &cg_r_optimizeXModels, "r_optimizeXModels", "1", CVAR_LATCH },
	{ &bg_viewheight_standing, "bg_viewheight_standing", "60", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &bg_viewheight_crouched, "bg_viewheight_crouched", "40", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &bg_viewheight_prone, "bg_viewheight_prone", "11", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &bg_ladder_yawcap, "bg_ladder_yawcap", "100", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &bg_prone_yawcap, "bg_prone_yawcap", "85", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &bg_foliagesnd_minspeed, "bg_foliagesnd_minspeed", "40", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &bg_foliagesnd_maxspeed, "bg_foliagesnd_maxspeed", "180", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &bg_foliagesnd_slowinterval, "bg_foliagesnd_slowinterval", "1500", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &bg_foliagesnd_fastinterval, "bg_foliagesnd_fastinterval", "500", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &bg_foliagesnd_resetinterval, "bg_foliagesnd_resetinterval", "500", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &bg_fallDamageMinHeight, "bg_fallDamageMinHeight", "256", CVAR_SYSTEMINFO | CVAR_CHEAT },
	{ &bg_fallDamageMaxHeight, "bg_fallDamageMaxHeight", "480", CVAR_SYSTEMINFO | CVAR_CHEAT },
	{ &bg_debugWeaponAnim, "bg_debugWeaponAnim", "0", CVAR_CHEAT },
	{ &bg_debugWeaponState, "bg_debugWeaponState", "0", CVAR_CHEAT },
	{ &cg_bobAmplitudeStanding, "cg_bobAmplitudeStanding", "0.007", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &cg_bobAmplitudeDucked, "cg_bobAmplitudeDucked", "0.0075", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &cg_bobAmplitudeProne, "cg_bobAmplitudeProne", "0.03", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &cg_bobMax, "cg_bobMax", "8", CVAR_CHEAT | CVAR_WOLFINFO },
	{ &cg_shock_screenBlendTime, "cg_shock_screenBlendTime", "0.4", CVAR_CHEAT },
	{ &cg_shock_screenBlendFadeTime, "cg_shock_screenBlendFadeTime", "1", CVAR_CHEAT },
	{ &cg_shock_viewKickPeriod, "cg_shock_viewKickPeriod", ".75", CVAR_CHEAT },
	{ &cg_shock_viewKickRadius, "cg_shock_viewKickRadius", ".05", CVAR_CHEAT },
	{ &cg_shock_sound, "cg_shock_sound", "1", CVAR_CHEAT },
	{ &cg_shock_soundFadeInTime, "cg_shock_soundFadeInTime", "0.25", CVAR_CHEAT },
	{ &cg_shock_soundFadeOutTime, "cg_shock_soundFadeOutTime", "2.5", CVAR_CHEAT },
	{ &cg_shock_soundLoopFadeTime, "cg_shock_soundLoopFadeTime", "1.5", CVAR_CHEAT },
	{ &cg_shock_soundLoopEndDelay, "cg_shock_soundLoopEndDelay", "-3.0", CVAR_CHEAT },
	{ &cg_shock_soundRoomType, "cg_shock_soundRoomType", "underwater", CVAR_CHEAT },
	{ &cg_shock_soundWetLevel, "cg_shock_soundWetLevel", "0.5", CVAR_CHEAT },
	{ &cg_shock_soundModEndDelay, "cg_shock_soundModEndDelay", "2", CVAR_CHEAT },
	{ &cg_shock_volume_auto, "cg_shock_volume_auto", "0.1", CVAR_CHEAT },
	{ &cg_shock_volume_menu, "cg_shock_volume_menu", "1.0", CVAR_CHEAT },
	{ &cg_shock_volume_weapon, "cg_shock_volume_weapon", "0.5", CVAR_CHEAT },
	{ &cg_shock_volume_voice, "cg_shock_volume_voice", "0.2", CVAR_CHEAT },
	{ &cg_shock_volume_item, "cg_shock_volume_item", "0.1", CVAR_CHEAT },
	{ &cg_shock_volume_body, "cg_shock_volume_body", "0.1", CVAR_CHEAT },
	{ &cg_shock_volume_local, "cg_shock_volume_local", "1.0", CVAR_CHEAT },
	{ &cg_shock_volume_music, "cg_shock_volume_music", "1.0", CVAR_CHEAT },
	{ &cg_shock_volume_announcer, "cg_shock_volume_announcer", "1.0", CVAR_CHEAT },
	{ &cg_shock_volume_shellshock, "cg_shock_volume_shellshock", "1.0", CVAR_CHEAT },
	{ &cg_shock_mouse, "cg_shock_mouse", "1", CVAR_CHEAT },
	{ &cg_shock_mouse_maxpitchspeed, "cg_shock_mouse_maxpitchspeed", "90", CVAR_CHEAT },
	{ &cg_shock_mouse_maxyawspeed, "cg_shock_mouse_maxyawspeed", "90", CVAR_CHEAT },
	{ &cg_shock_mouse_sensitivityscale, "cg_shock_mouse_sensitivityscale", "0.5", CVAR_CHEAT },
	{ &cg_shock_mouse_fadeTime, "cg_shock_mouse_fadeTime", "2", CVAR_CHEAT },
	{ &cg_debuganim, "cg_debuganim", "0", CVAR_CHEAT },
	{ &bg_swingSpeed, "bg_swingSpeed", "0.2", CVAR_CHEAT },
	{ &cg_blood, "cg_blood", "1", CVAR_ARCHIVE },
	{ &cl_serverloadmap, "cl_serverloadmap", "", CVAR_ROM },
	{ &cl_serverloadgametype, "cl_serverloadgametype", "", CVAR_ROM },
	{ &cl_serverloadwaiting, "cl_serverloadwaiting", "0", CVAR_ROM }
};

static const int cvarTableSize = sizeof( cvarTable ) / sizeof( cvarTable[0] );

/*
================
CG_GetDObjOrientation

DObj handles below MAX_GENTITIES are entities; the next MAX_CLIENTS are
view-model DObjs, which all use the view-model placement.
================
*/
void CG_GetDObjOrientation( int entnum, vec3_t origin, vec3_t axis[3] ) {
	centity_t *cent;

	if ( entnum >= 0 && entnum < MAX_GENTITIES ) {
		cent = &cg_entities[entnum];
		VectorCopy( cent->lerpOrigin, origin );
		AnglesToAxis( cent->lerpAngles, axis );
	} else if ( entnum >= MAX_GENTITIES && entnum - MAX_GENTITIES < MAX_CLIENTS ) {
		VectorCopy( cg.viewModelOrigin, origin );
		AxisCopy( cg.viewModelAxis, axis );
	}
}

/*
================
CG_GetEntityOrientation
================
*/
void CG_GetEntityOrientation( int entnum, vec3_t origin, vec3_t axis[3] ) {
	VectorCopy( cg_entities[entnum].lerpOrigin, origin );
	AnglesToAxis( cg_entities[entnum].lerpAngles, axis );
}

/*
================
CG_SaveState
CG_RestoreState

The cgame half of a client state save / restore; returns the number of
bytes used.  The cgame stores nothing.
================
*/
int CG_SaveState( void *buffer, int size ) {
	return 0;
}

int CG_RestoreState( void *buffer, int size ) {
	return 0;
}

/*
================
vmMain

This is the only way control passes into the module.
================
*/
int vmMain( int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5,
			int arg6, int arg7, int arg8, int arg9, int arg10, int arg11 ) {
	int result;

	result = 0;
	switch ( command ) {
	case CG_GETAPIVERSION:
		return CG_API_VERSION;
	case CG_DRAW_ACTIVE_FRAME:
		CG_DrawActiveFrame( arg0, arg1, arg2, arg3, arg4, arg5 );
		break;
	case CG_INIT:
		CG_Init( arg0, arg1, arg2 );
		break;
	case CG_SHUTDOWN:
		CG_Shutdown();
		break;
	case CG_CONSOLE_COMMAND:
		result = CG_ConsoleCommand();
		break;
	case CG_PROFILE_DRAW_TRAP:
		// arg3 is the drop shadow flag
		CG_DrawStringExt( arg0, arg1, (const char *)arg2, NULL,
						  qfalse, arg3, arg4, arg5, arg6, qtrue );
		break;
	case CG_CROSSHAIR_PLAYER:
		result = CG_CrosshairPlayer();
		break;
	case CG_KEY_EVENT:
		break;
	case CG_CHECK_EXEC_KEY:
		result = CG_KeyInterceptEvent( arg0, arg1 );
		break;
	case CG_MOUSE_EVENT:
		cgDC.cursorx = cgs.cursorX;
		cgDC.cursory = cgs.cursorY;
		break;
	case CG_EVENT_HANDLING:
		break;
	case CG_GET_GAME_MODEL:
		result = cgs.gameModels[arg0];
		break;
	case CG_DOBJ_CALC_POSE:
		CG_DObjCalcPose( (centity_t *)arg0, (DObj *)arg1, (int *)arg2 );
		break;
	case CG_DOBJ_CALC_BONE:
		CG_DObjCalcBoneGeneric( arg0, arg1 );
		break;
	case CG_GET_DOBJ_ORIENTATION:
		CG_GetDObjOrientation( arg0, (float *)arg1, (vec3_t *)arg2 );
		break;
	case CG_GET_ENTITY_ORIENTATION:
		CG_GetEntityOrientation( arg0, (float *)arg1, (vec3_t *)arg2 );
		break;
	case CG_IMPACT_MARK:
		CG_ImpactMark( arg0, (const float *)arg1, (const float *)arg2, *(float *)&arg3,
					   *(float *)&arg4, *(float *)&arg5, *(float *)&arg6,
					   *(float *)&arg7, arg8, *(float *)&arg9, arg10, arg11 );
		break;
	case CG_SCRIPT_HOOK:
		result = (int)Scr_FarHook( (const void *)arg0 );
		break;
	case CG_SAVE_STATE:
		result = CG_SaveState( (void *)arg0, arg1 );
		break;
	case CG_RESTORE_STATE:
		result = CG_RestoreState( (void *)arg0, arg1 );
		break;
	default:
		CG_Error( "vmMain: unknown command %i", command );
		result = -1;
		break;
	}
	return result;
}

/*
=================
CG_RegisterCvars
=================
*/
void CG_RegisterCvars( void ) {
	int i;
	cvarTable_t *cv;
	char var[MAX_STRING_CHARS];

	for ( i = 0, cv = cvarTable ; i < cvarTableSize ; i++, cv++ ) {
		trap_Cvar_Register( cv->vmCvar, cv->cvarName, cv->defaultString, cv->cvarFlags );
	}

	// see if we are also running the server on this machine
	trap_Cvar_VariableStringBuffer( "sv_running", var, sizeof( var ) );
	cgs.localServer = atoi( var );

	trap_Cvar_Set( "cl_stance", "0" );
	trap_Cvar_Set( "cl_run", "1" );
	trap_Cvar_Set( "cg_objectiveText", "" );
}

/*
=================
CG_UpdateCvars
=================
*/
void CG_UpdateCvars( void ) {
	int i;
	cvarTable_t *cv;

	for ( i = 0, cv = cvarTable ; i < cvarTableSize ; i++, cv++ ) {
		trap_Cvar_Update( cv->vmCvar );
	}
}

/*
===============
CG_CrosshairPlayer
===============
*/
int CG_CrosshairPlayer( void ) {
	if ( cg.time > ( cg.crosshairClientTime + 1000 ) ) {
		return -1;
	}
	return cg.crosshairClientNum;
}

void QDECL CG_Printf( const char *msg, ... ) {
	va_list argptr;
	char text[MAX_STRING_CHARS];

	va_start( argptr, msg );
	vsprintf( text, msg, argptr );
	va_end( argptr );

	trap_Print( text );
}

void QDECL CG_Error( const char *msg, ... ) {
	va_list argptr;
	char text[MAX_STRING_CHARS];

	va_start( argptr, msg );
	vsprintf( text, msg, argptr );
	va_end( argptr );

	trap_Error( text );
}

void CG_GameMessage( const char *msg ) {
	trap_GameMessage( msg, cg_gameMessageWidth.integer );
}

void CG_BoldGameMessage( const char *msg ) {
	trap_BoldGameMessage( msg, cg_gameBoldMessageWidth.integer );
}

/*
===============
CG_DeathMessage
===============
*/
void CG_DeathMessage( const char *attacker, const float *attackerColor, const char *victim,
					   const float *victimColor, const char *icon, float iconWidth,
					   float iconHeight, const float *iconColor ) {
	trap_DeathMessage( attacker, attackerColor, victim, victimColor, icon,
					   iconWidth, iconHeight, iconColor );
}

// this is only here so the functions in q_shared.c and bg_*.c can link (FIXME)

void QDECL Com_Error( int level, const char *error, ... ) {
	va_list argptr;
	char text[MAX_STRING_CHARS];

	va_start( argptr, error );
	vsprintf( text, error, argptr );
	va_end( argptr );

	CG_Error( "%s", text );
}

void QDECL Com_Printf( const char *msg, ... ) {
	va_list argptr;
	char text[MAX_STRING_CHARS];

	va_start( argptr, msg );
	vsprintf( text, msg, argptr );
	va_end( argptr );

	CG_Printf( "%s", text );
}

void QDECL Com_DPrintf( const char *msg, ... ) {
	va_list argptr;
	char text[MAX_STRING_CHARS];

	if ( !cg_developer.integer ) {
		return;
	}

	va_start( argptr, msg );
	vsprintf( text, msg, argptr );
	va_end( argptr );

	CG_Printf( "%s", text );
}

/*
================
CG_Argv
================
*/
const char *CG_Argv( int arg ) {
	static char buffer[MAX_STRING_CHARS];

	trap_Argv( arg, buffer, sizeof( buffer ) );

	return buffer;
}

/*
=================
CG_RegisterSurfaceTypeSounds

One alias per surface type, "<baseName>_<surfaceName>".
=================
*/
static void CG_RegisterSurfaceTypeSounds( const char *baseName, const char **table ) {
	int i;
	char name[256];

	for ( i = 0 ; i < 23 ; i++ ) {
		sprintf( name, "%s_%s", baseName, trap_SurfaceTypeToName( i ) );
		table[i] = trap_Com_SoundAliasString( name );
	}
}

/*
=================
CG_RegisterSounds

called during a precache command
=================
*/
static void CG_RegisterSounds( void ) {
	// voice commands
	CG_LoadVoiceChats();

	cgs.media.announceGermanTwoMinutes = trap_Com_SoundAliasString( "mp_announce_g_twominutes" );
	cgs.media.announceAlliedTwoMinutes = trap_Com_SoundAliasString( "mp_announce_a_twominutes" );
	cgs.media.announceGermanThirtySeconds = trap_Com_SoundAliasString( "mp_announce_g_thirtyseconds" );
	cgs.media.announceAlliedThirtySeconds = trap_Com_SoundAliasString( "mp_announce_a_thirtyseconds" );

	cgs.media.gibSound = trap_Com_SoundAliasString( "player_gib" );
	cgs.media.gibBounceSound = trap_Com_SoundAliasString( "player_gib_bounce" );
	cgs.media.flamebarrelBounce = trap_Com_SoundAliasString( "flamebarrel_bounce" );
	cgs.media.noAmmoSound = trap_Com_SoundAliasString( "player_out_of_ammo" );
	cgs.media.talkSound = trap_Com_SoundAliasString( "player_talk" );
	cgs.media.landDmgSound = trap_Com_SoundAliasString( "land_damage" );
	cgs.media.playerWaterIn = trap_Com_SoundAliasString( "player_water_in" );
	cgs.media.playerWaterOut = trap_Com_SoundAliasString( "player_water_out" );
	cgs.media.grenadePulse[0] = trap_Com_SoundAliasString( "player_grenade_pulse_0" );
	cgs.media.grenadePulse[1] = trap_Com_SoundAliasString( "player_grenade_pulse_1" );
	cgs.media.grenadePulse[2] = trap_Com_SoundAliasString( "player_grenade_pulse_2" );
	cgs.media.grenadePulse[3] = trap_Com_SoundAliasString( "player_grenade_pulse_3" );
	cgs.media.debrisBounce = trap_Com_SoundAliasString( "debris_bounce" );
	cgs.media.debrisHitPlayer = trap_Com_SoundAliasString( "debris_hit_player" );
	cgs.media.flameSound = trap_Com_SoundAliasString( "flame_sound" );
	cgs.media.flameBlowSound = trap_Com_SoundAliasString( "flame_blow_sound" );
	cgs.media.flameStreamSound = trap_Com_SoundAliasString( "flame_stream_sound" );
	cgs.media.flameCrackSound = trap_Com_SoundAliasString( "flame_crack_sound" );
	cgs.media.playerBoneBounce = trap_Com_SoundAliasString( "player_bone_bounce" );

	CG_RegisterSurfaceTypeSounds( "grenade_bounce", cgs.media.grenadeBounceSound );
	CG_RegisterSurfaceTypeSounds( "grenade_explode", cgs.media.grenadeExplodeSound );
	CG_RegisterSurfaceTypeSounds( "rocket_explode", cgs.media.rocketExplodeSound );
	CG_RegisterSurfaceTypeSounds( "bullet_small", cgs.media.bulletHitSmallSound );
	CG_RegisterSurfaceTypeSounds( "bullet_large", cgs.media.bulletHitLargeSound );
	CG_RegisterSurfaceTypeSounds( "step_run", cgs.media.stepRunSound );
	CG_RegisterSurfaceTypeSounds( "step_walk", cgs.media.stepWalkSound );
	CG_RegisterSurfaceTypeSounds( "step_prone", cgs.media.stepProneSound );
	CG_RegisterSurfaceTypeSounds( "land", cgs.media.landSound );

	cgs.media.runningEquipmentSound = trap_Com_SoundAliasString( "gear_rattle_run" );
	cgs.media.walkingEquipmentSound = trap_Com_SoundAliasString( "gear_rattle_walk" );
	cgs.media.foliageMovement = trap_Com_SoundAliasString( "movement_foliage" );
	cgs.media.bulletWhizby = trap_Com_SoundAliasString( "whizby" );
	cgs.media.meleeSwingLarge = trap_Com_SoundAliasString( "melee_swing_large" );
	cgs.media.meleeSwingSmall = trap_Com_SoundAliasString( "melee_swing_small" );
	cgs.media.meleeHit = trap_Com_SoundAliasString( "melee_hit" );
	cgs.media.gameMessageSound = trap_Com_SoundAliasString( "game_message" );
	cgs.media.objectiveCompleteSound = trap_Com_SoundAliasString( "objective_complete" );
	cgs.media.spotlightSpark = trap_Com_SoundAliasString( "spotlight_spark" );
}

/*
=================
CG_RegisterGraphics

This function may execute for a couple of minutes with a slow disk.
=================
*/
static void CG_RegisterGraphics( void ) {
	int i;
	const char *modelName;
	const char *fxName;
	const char *shellShockName;
	static const char *sb_nums[11] = {
		"gfx/2d/numbers/zero_32b",
		"gfx/2d/numbers/one_32b",
		"gfx/2d/numbers/two_32b",
		"gfx/2d/numbers/three_32b",
		"gfx/2d/numbers/four_32b",
		"gfx/2d/numbers/five_32b",
		"gfx/2d/numbers/six_32b",
		"gfx/2d/numbers/seven_32b",
		"gfx/2d/numbers/eight_32b",
		"gfx/2d/numbers/nine_32b",
		"gfx/2d/numbers/minus_32b"
	};

	Com_Printf( "^5---------- Fx System Initialization ---------\n" );
	trap_FX_InitSystem();
	Com_Printf( "^5----- Fx System Initialization Complete -----\n" );

	// precache status bar pics
	CG_LoadingString( " - textures" );

	for ( i = 0 ; i < 11 ; i++ ) {
		cgs.media.numberShaders[i] = trap_R_RegisterShader( sb_nums[i], 5 );
	}

	cgs.media.disconnectShader = trap_R_RegisterShader( "gfx/2d/net.tga", 5 );
	cgs.media.lagometerShader = trap_R_RegisterShader( "lagometer", 5 );
	cgs.media.connectionShader = trap_R_RegisterShader( "headiconDisconnected", 5 );
	cgs.media.youInKillCamShader = trap_R_RegisterShader( "headiconYouInKillCam", 5 );

	// precache only
	trap_R_RegisterShader( "killIconMelee", 5 );
	trap_R_RegisterShader( "killIconSuicide", 5 );
	trap_R_RegisterShader( "killIconFalling", 5 );
	trap_R_RegisterShader( "killIconCrush", 5 );
	trap_R_RegisterShader( "killIconDrown", 5 );
	trap_R_RegisterShader( "killIconSlime", 5 );
	trap_R_RegisterShader( "killIconDied", 5 );

	cgs.media.tracerShader = trap_R_RegisterShader( "gfx/misc/tracer", 4 );
	cgs.media.selectShader = trap_R_RegisterShader( "gfx/2d/select", 5 );
	cgs.media.hintShaders[HINT_ACTIVATE] = trap_R_RegisterShader( "hintActivate", 5 );
	cgs.media.hintShaders[HINT_NOACTIVATE] = trap_R_RegisterShader( "hintNoActivate", 5 );
	cgs.media.hintShaders[HINT_DOOR] = trap_R_RegisterShader( "hintDoor", 5 );
	cgs.media.hintShaders[HINT_DOOR_LOCKED] = trap_R_RegisterShader( "hintNoDoor", 5 );
	cgs.media.hintShaders[HINT_MG42] = trap_R_RegisterShader( "hintMg42", 5 );
	cgs.media.hintShaders[HINT_HEALTH] = trap_R_RegisterShader( "hintHealth", 5 );
	cgs.media.hintShaders[HINT_LADDER] = trap_R_RegisterShader( "hintLadder", 5 );
	cgs.media.hintShaders[HINT_FRIENDLY] = trap_R_RegisterShader( "hintFriendly", 5 );
	cgs.media.hudStanceStand = trap_R_RegisterShader( "hudStanceStand", 5 );
	cgs.media.hudStanceCrouch = trap_R_RegisterShader( "hudStanceCrouch", 5 );
	cgs.media.hudStanceProne = trap_R_RegisterShader( "hudStanceProne", 5 );
	cgs.media.hudStanceFlash = trap_R_RegisterShader( "hudStanceFlash", 5 );
	cgs.media.hudObjective = trap_R_RegisterShader( "hudObjective", 5 );
	cgs.media.hudObjectiveUp = trap_R_RegisterShader( "hudObjectiveUp", 5 );
	cgs.media.hudObjectiveDown = trap_R_RegisterShader( "hudObjectiveDown", 5 );
	cgs.media.objectiveFriendly = trap_R_RegisterShader( "gfx/hud/hud@objective_friendly.tga", 5 );
	cgs.media.objectiveFriendlyChat = trap_R_RegisterShader( "gfx/hud/hud@objective_friendly_chat.tga", 5 );
	cgs.media.hudHitDirection = trap_R_RegisterShader( "hudHitDirection", 5 );

	cgs.media.checkbox_clear = trap_R_RegisterShaderNoMip( "ui/assets/checkbox_clear", 5 );
	cgs.media.checkbox_checked = trap_R_RegisterShaderNoMip( "ui/assets/checkbox_checked", 5 );
	cgs.media.checkbox_fail = trap_R_RegisterShaderNoMip( "ui/assets/checkbox_fail", 5 );

	cgs.media.backTileShader = trap_R_RegisterShader( "gfx/2d/backtile", 5 );
	cgs.media.hudNoWeaponIcon = trap_R_RegisterShader( "hudNoWeaponIcon", 5 );
	cgs.media.flareShader = trap_R_RegisterShader( "flareShader", 4 );
	cgs.media.teamStatusBar = trap_R_RegisterShader( "hudColorBar", 5 );
	cgs.media.hudAlliedIcon = trap_R_RegisterShader( "hudAlliedIcon", 5 );
	cgs.media.hudAxisIcon = trap_R_RegisterShader( "hudAxisIcon", 5 );

	CG_LoadingString( " - models" );

	cgs.media.voiceChatShader = trap_R_RegisterShader( "headiconVoiceChat", 2 );
	cgs.media.balloonShader = trap_R_RegisterShader( "headiconTalkBalloon", 2 );
	cgs.media.railCoreShader = trap_R_RegisterShader( "railCore", 1 );

	CG_RegisterScoreboardGraphics();

	memset( cg_items, 0, sizeof( cg_items ) );
	memset( cg_weapons, 0, sizeof( cg_weapons ) );

	CG_LoadingString( " - items" );

	CG_RegisterItems();

	// wall marks
	cgs.media.shadowMarkShader = trap_R_RegisterShader( "markShadow", 4 );
	cgs.media.wakeMarkShader = trap_R_RegisterShader( "wake", 4 );

	CG_LoadingString( " - inline models" );

	// register the inline models
	cgs.numInlineModels = trap_CM_NumInlineModels();
	for ( i = 1 ; i < cgs.numInlineModels ; i++ ) {
		char name[10];
		vec3_t mins, maxs;
		int j;

		Com_sprintf( name, sizeof( name ), "*%i", i );
		cgs.inlineDrawModel[i] = trap_R_RegisterModel( name, 7 );
		trap_R_ModelBounds( cgs.inlineDrawModel[i], mins, maxs );
		for ( j = 0 ; j < 3 ; j++ ) {
			cgs.inlineModelMidpoints[i][j] =
				mins[j] + 0.5 * ( maxs[j] - mins[j] );
		}
	}

	CG_LoadingString( " - server models" );

	// register all the server specified models
	for ( i = 1 ; i < MAX_MODELS ; i++ ) {
		modelName = CG_ConfigString( CS_MODELS + i );
		if ( !modelName[0] ) {
			break;
		}
		cgs.gameModels[i] = trap_R_RegisterModel( modelName, 7 );
	}

	for ( i = 1 ; i < MAX_FX ; i++ ) {
		fxName = CG_ConfigString( CS_EFFECTS + i );
		if ( !fxName[0] ) {
			break;
		}
		cgs.fxs[i] = trap_FX_RegisterEffect( fxName );
	}

	for ( i = 1 ; i < MAX_SHELLSHOCK_PARMS ; i++ ) {
		shellShockName = CG_ConfigString( CS_SHELLSHOCKS + i );
		if ( !shellShockName[0] ) {
			break;
		}
		if ( !CG_LoadShellShockCvars( shellShockName ) ) {
			CG_Error( "couldn't register shell shock '%s' -- see console\n", shellShockName );
		}
		CG_SetShellShockParmsFromCvars( &cgs.shellshockParms[i] );
	}

	CG_RegisterImpactEffects();

	cgs.media.fxNoBloodFleshHit =
		trap_FX_RegisterEffect( "fx/impacts/flesh_hit_noblood.efx" );

	CG_LoadingString( " - game media done" );
}

/*
================
CG_ConfigString
================
*/
const char *CG_ConfigString( int index ) {
	if ( index < 0 || index >= MAX_CONFIGSTRINGS ) {
		CG_Error( "CG_ConfigString: bad index: %i", index );
	}
	return cgs.gameState.stringData + cgs.gameState.stringOffsets[index];
}

/*
================
CG_StartAmbient
================
*/
void CG_StartAmbient( void ) {
	const char *info;
	const char *alias;
	int t;

	info = CG_ConfigString( CS_MUSIC );
	alias = trap_Com_PickSoundAlias( Info_ValueForKey( info, "n" ) );

	t = atoi( Info_ValueForKey( info, "t" ) ) - cg.time;
	if ( t < 0 || !cg.time ) {
		t = 0;
	}

	trap_MSS_PlayAmbientAlias( alias, t );
}

void CG_PlayClientSoundAliasByName( const char *name ) {
	CG_PlaySoundAliasByName( name, cg.snap->ps.clientNum, cg.snap->ps.origin );
}

void CG_PlayEntitySoundAliasByName( int entnum, const char *name ) {
	CG_PlaySoundAliasByName( name, entnum, cg_entities[entnum].currentState.pos.trBase );
}

/*
================
CG_PlaySoundAliasByName

Returns the length of the sound in milliseconds, and posts the alias' subtitle
if it has one.
================
*/
int CG_PlaySoundAliasByName( const char *name, int entnum, const vec3_t origin ) {
	const char *alias;
	int msec;

	alias = trap_Com_PickSoundAlias( name );
	if ( !alias ) {
		return 0;
	}

	msec = trap_MSS_PlaySoundAlias( alias, entnum, origin, 0 );

	// the third member of a sound alias is its subtitle
	if ( msec && ( (const char **)alias )[2] ) {
		trap_Subtitle( ( (const char **)alias )[2], Q_ftol( cg_subtitleMinTime.value * 1000 ) > msec
					   ? Q_ftol( cg_subtitleMinTime.value * 1000 ) : msec,
					   cg_subtitleWidth.integer );
	}

	return msec;
}

//
// ==============================
// new hud stuff ( mission pack )
// ==============================
//
/*
=================
CG_Asset_Parse
=================
*/
static qboolean CG_Asset_Parse( int handle, int loadMode ) {
	pc_token_t token;
	const char *tempStr;

	if ( !trap_PC_ReadToken( handle, &token ) ) {
		return qfalse;
	}
	if ( Q_stricmp( token.string, "{" ) != 0 ) {
		return qfalse;
	}

	while ( 1 ) {
		if ( !trap_PC_ReadToken( handle, &token ) ) {
			return qfalse;
		}

		if ( Q_stricmp( token.string, "}" ) == 0 ) {
			return qtrue;
		}

		// font
		if ( Q_stricmp( token.string, "font" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			cgDC.registerFont( tempStr, pointSize, &cgDC.Assets.textFont, loadMode );
			continue;
		}

		// smallFont
		if ( Q_stricmp( token.string, "smallFont" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			cgDC.registerFont( tempStr, pointSize, &cgDC.Assets.smallFont, loadMode );
			continue;
		}

		// bigfont
		if ( Q_stricmp( token.string, "bigfont" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			cgDC.registerFont( tempStr, pointSize, &cgDC.Assets.bigFont, loadMode );
			continue;
		}

		// extrabigfont
		if ( Q_stricmp( token.string, "extrabigfont" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			cgDC.registerFont( tempStr, pointSize, &cgDC.Assets.extraBigFont, loadMode );
			continue;
		}

		// boldFont
		if ( Q_stricmp( token.string, "boldFont" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			cgDC.registerFont( tempStr, pointSize, &cgDC.Assets.boldFont, loadMode );
			continue;
		}

		// consoleFont
		if ( Q_stricmp( token.string, "consoleFont" ) == 0 ) {
			int pointSize;
			if ( !PC_String_Parse( handle, &tempStr ) || !PC_Int_Parse( handle, &pointSize ) ) {
				return qfalse;
			}
			cgDC.registerFont( tempStr, pointSize, &cgDC.Assets.consoleFont, loadMode );
			continue;
		}

		// gradientbar
		if ( Q_stricmp( token.string, "gradientbar" ) == 0 ) {
			if ( !PC_String_Parse( handle, &tempStr ) ) {
				return qfalse;
			}
			cgDC.Assets.gradientBar = trap_R_RegisterShaderNoMip( tempStr, loadMode );
			continue;
		}

		// enterMenuSound
		if ( Q_stricmp( token.string, "menuEnterSound" ) == 0 ) {
			if ( !PC_String_Parse( handle, &tempStr ) ) {
				return qfalse;
			}
			cgDC.Assets.menuEnterSound = (sfxHandle_t)trap_Com_SoundAliasString( tempStr );
			continue;
		}

		// exitMenuSound
		if ( Q_stricmp( token.string, "menuExitSound" ) == 0 ) {
			if ( !PC_String_Parse( handle, &tempStr ) ) {
				return qfalse;
			}
			cgDC.Assets.menuExitSound = (sfxHandle_t)trap_Com_SoundAliasString( tempStr );
			continue;
		}

		// itemFocusSound
		if ( Q_stricmp( token.string, "itemFocusSound" ) == 0 ) {
			if ( !PC_String_Parse( handle, &tempStr ) ) {
				return qfalse;
			}
			cgDC.Assets.itemFocusSound = (sfxHandle_t)trap_Com_SoundAliasString( tempStr );
			continue;
		}

		// menuBuzzSound
		if ( Q_stricmp( token.string, "menuBuzzSound" ) == 0 ) {
			if ( !PC_String_Parse( handle, &tempStr ) ) {
				return qfalse;
			}
			cgDC.Assets.menuBuzzSound = (sfxHandle_t)trap_Com_SoundAliasString( tempStr );
			continue;
		}

		if ( Q_stricmp( token.string, "cursor" ) == 0 ) {
			if ( !PC_String_Parse( handle, &cgDC.Assets.cursorStr ) ) {
				return qfalse;
			}
			cgDC.Assets.cursor = trap_R_RegisterShaderNoMip( cgDC.Assets.cursorStr, loadMode );
			continue;
		}

		if ( Q_stricmp( token.string, "fadeClamp" ) == 0 ) {
			if ( !PC_Float_Parse( handle, &cgDC.Assets.fadeClamp ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "fadeCycle" ) == 0 ) {
			if ( !PC_Int_Parse( handle, &cgDC.Assets.fadeCycle ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "fadeAmount" ) == 0 ) {
			if ( !PC_Float_Parse( handle, &cgDC.Assets.fadeAmount ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "fadeInAmount" ) == 0 ) {
			if ( !PC_Float_Parse( handle, &cgDC.Assets.fadeInAmount ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "shadowX" ) == 0 ) {
			if ( !PC_Float_Parse( handle, &cgDC.Assets.shadowX ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "shadowY" ) == 0 ) {
			if ( !PC_Float_Parse( handle, &cgDC.Assets.shadowY ) ) {
				return qfalse;
			}
			continue;
		}

		if ( Q_stricmp( token.string, "shadowColor" ) == 0 ) {
			if ( !PC_Color_Parse( handle, &cgDC.Assets.shadowColor ) ) {
				return qfalse;
			}
			cgDC.Assets.shadowFadeClamp = cgDC.Assets.shadowColor[3];
			continue;
		}
	}
}

/*
=================
CG_ParseMenu
=================
*/
void CG_ParseMenu( const char *menuFile, int loadMode ) {
	pc_token_t token;
	int handle;

	handle = trap_PC_LoadSource( menuFile );
	if ( !handle ) {
		handle = trap_PC_LoadSource( "ui_mp/testhud.menu" );
	}
	if ( !handle ) {
		return;
	}

	while ( 1 ) {
		if ( !trap_PC_ReadToken( handle, &token ) ) {
			break;
		}

		if ( token.string[0] == '}' ) {
			break;
		}

		if ( Q_stricmp( token.string, "assetGlobalDef" ) == 0 ) {
			if ( CG_Asset_Parse( handle, loadMode ) ) {
				continue;
			} else {
				break;
			}
		}

		if ( Q_stricmp( token.string, "menudef" ) == 0 ) {
			// start a new menu
			Menu_New( handle, loadMode );
		}
	}
	trap_PC_FreeSource( handle );
}

/*
=================
CG_Load_Menu
=================
*/
qboolean CG_Load_Menu( char **p, int loadMode ) {
	char *token;

	token = Com_Parse( p );

	if ( token[0] != '{' ) {
		return qfalse;
	}

	while ( 1 ) {
		token = Com_Parse( p );

		if ( token == NULL ) {
			return qfalse;
		}

		if ( Q_stricmp( token, "}" ) == 0 ) {
			return qtrue;
		}

		if ( !token[0] ) {
			return qfalse;
		}

		CG_ParseMenu( token, loadMode );
	}
}

/*
=================
CG_LoadMenus
=================
*/
void CG_LoadMenus( const char *menuFile, int loadMode ) {
	char *token;
	char *p;
	int len, start;
	fileHandle_t f;
	static char fileText[MAX_MENUDEFFILE];

	start = trap_Milliseconds();

	len = trap_FS_FOpenFile( menuFile, &f, FS_READ );
	if ( !f ) {
		trap_Error( va( "^3menu file not found: %s, using default\n", menuFile ) );
		len = trap_FS_FOpenFile( "ui_mp/hud.txt", &f, FS_READ );
		if ( !f ) {
			trap_Error( va( "^1default menu file not found: ui/hud.txt, unable to continue!\n", menuFile ) );
		}
	}

	if ( len >= MAX_MENUDEFFILE ) {
		trap_Error( va( "^1menu file too large: %s is %i, max allowed is %i", menuFile, len, MAX_MENUDEFFILE ) );
		trap_FS_FCloseFile( f );
		return;
	}

	trap_FS_Read( fileText, len, f );
	fileText[len] = 0;
	trap_FS_FCloseFile( f );

	Com_Compress( fileText );

	Menu_Reset();
	p = fileText;

	while ( 1 ) {
		token = Com_Parse( &p );
		if ( !token || token[0] == 0 || token[0] == '}' ) {
			break;
		}

		if ( Q_stricmp( token, "}" ) == 0 ) {
			break;
		}

		if ( Q_stricmp( token, "loadmenu" ) == 0 ) {
			if ( CG_Load_Menu( &p, loadMode ) ) {
				continue;
			} else {
				break;
			}
		}
	}

	Com_Printf( "UI menu load time = %d milli seconds\n", trap_Milliseconds() - start );
}

static qboolean CG_OwnerDrawHandleKey( int ownerDraw, int flags, float *special, int key ) {
	return qfalse;
}

static int CG_FeederCount( float feederID ) {
	int i, count;

	count = 0;
	if ( feederID == 5 ) {                  // FEEDER_REDTEAM_LIST
		for ( i = 0 ; i < cg.numScores ; i++ ) {
			if ( cg.scores[i].team == TEAM_AXIS ) {
				count++;
			}
		}
	} else if ( feederID == 6 ) {            // FEEDER_BLUETEAM_LIST
		for ( i = 0 ; i < cg.numScores ; i++ ) {
			if ( cg.scores[i].team == TEAM_ALLIES ) {
				count++;
			}
		}
	} else if ( feederID == 11 ) {           // FEEDER_SCOREBOARD
		return cg.numScores;
	}

	return count;
}

static const char *CG_FeederItemText( float feederID, int index, int column, qhandle_t *handle ) {
	return "";
}

static qhandle_t CG_FeederItemImage( float feederID, int index ) {
	return 0;
}

static void CG_FeederSelection( float feederID, int index ) {
}

static float CG_Cvar_Get( const char *cvar ) {
	char buff[128];

	memset( buff, 0, sizeof( buff ) );
	trap_Cvar_VariableStringBuffer( cvar, buff, sizeof( buff ) );
	return atof( buff );
}

static int CG_OwnerDrawWidth( int ownerDraw, int font, float scale ) {
	const char *s;

	switch ( ownerDraw ) {
	case 39:
		return trap_R_Text_Width( CG_GameTypeString(), font, scale, 0 );
	case 50:
		s = CG_GetKillerText();
		return trap_R_Text_Width( s, font, scale, 0 );
	}
	return 0;
}

static int CG_PlayCinematic( const char *name, float x, float y, float w, float h ) {
	return trap_CIN_PlayCinematic( name, x, y, w, h, 2 );
}

static void CG_StopCinematic( int handle ) {
	trap_CIN_StopCinematic( handle );
}

static void CG_DrawCinematic( int handle, float x, float y, float w, float h ) {
	trap_CIN_SetExtents( handle, x, y, w, h );
	trap_CIN_DrawCinematic( handle );
}

static void CG_RunCinematicFrame( int handle ) {
	trap_CIN_RunCinematic( handle );
}

/*
================
CG_SafeTranslateString_Internal

Localizes a string reference, flagging it as unlocalized when it has
no translation and cl_languagewarnings is set.
================
*/
const char *CG_SafeTranslateString_Internal( const char *reference, const char *domain ) {
	static char translated[MAX_STRING_CHARS];
	const char *localized;

	localized = trap_SE_TranslateReference( reference );
	if ( localized ) {
		return localized;
	}

	if ( cl_languagewarnings.integer ) {
		if ( cl_languagewarningsaserrors.integer ) {
			Com_Error( ERR_LOCALIZATION, "Could not translate %s string \"%s\"", domain, reference );
		} else {
			Com_Printf( "^3WARNING: Could not translate %s string \"%s\"\n", domain, reference );
		}
		strcpy( translated, "^1UNLOCALIZED(^7" );
		strcat( translated, reference );
		strcat( translated, "^1)^7" );
		return translated;
	}

	strcpy( translated, reference );
	return translated;
}

const char *CG_SafeTranslateString( const char *reference ) {
	return CG_SafeTranslateString_Internal( reference, "cgame" );
}

const char *CG_SafeTranslateHudElemString( int index ) {
	if ( !index ) {
		return "";
	}
	return CG_TranslateMessage( CG_ConfigString( index + CS_LOCALIZED_STRINGS ), "hudelem string" );
}

/*
================
CG_TranslateMessage

Localizes src, then replaces the first "[{command}]" marker with the localized
name of the key bound to command.  The brackets themselves are kept.
================
*/
const char *CG_TranslateMessage( const char *src, const char *reference ) {
	static char buf[2][MAX_STRING_CHARS];
	static int index;
	char command[MAX_STRING_CHARS];
	const char *s;
	const char *start, *end;
	char *keyName;
	char *p;
	int i, keyLen;
	char c, n;

	s = trap_SE_LocalizeMessage( src, reference );

	start = NULL;
	i = 0;
	c = s[0];
	while ( c ) {
		n = s[i + 1];
		if ( !n || !s[i + 2] || !s[i + 3] || !s[i + 4] ) {
			break;
		}
		if ( c == '[' && n == '{' ) {
			start = &s[i];
			break;
		}
		c = s[++i];
	}
	if ( !start ) {
		return s;
	}

	end = NULL;
	for ( ; s[i] ; i++ ) {
		if ( !s[i] || !s[i + 1] ) {
			break;
		}
		if ( s[i] == '}' && s[i + 1] == ']' ) {
			end = &s[i];
			break;
		}
	}
	if ( !end ) {
		return s;
	}

	Q_strncpyz( command, start + 2, ( end - start ) - 1 );

	Controls_GetConfig();
	if ( !GetKeyBindingLocalizedString( command, &keyName ) ) {
		return s;
	}
	keyLen = strlen( keyName );

	index ^= 1;
	p = buf[index];

	while ( s[i] ) {
		i++;
	}

	if ( keyLen + i - ( end - start ) >= MAX_STRING_CHARS ) {
		Com_Printf( "String too long to add key binding: %s\n", s );
		return s;
	}

	Q_strncpyz( p, s, start - s + 2 );
	p += start - s + 1;
	Q_strncpyz( p, keyName, keyLen + 1 );
	p += keyLen;
	Q_strncpyz( p, end + 1, sizeof( buf[index] ) - ( p - buf[index] ) );

	return buf[index];
}

/*
=================
CG_LoadHudMenu
=================
*/
static void CG_LoadHudMenu( void ) {
	char buff[MAX_STRING_CHARS];
	const char *hudSet;

	cgDC.registerShaderNoMip = &trap_R_RegisterShaderNoMip;
	cgDC.setColor = &trap_R_SetColor;
	cgDC.drawHandlePic = &CG_DrawPic;
	cgDC.drawStretchPic = &trap_R_DrawStretchPic;
	cgDC.drawText = &trap_R_Text_Paint;
	cgDC.textWidth = &trap_R_Text_Width;
	cgDC.textHeight = &trap_R_Text_Height;
	cgDC.translateReference = &trap_SE_TranslateReference;
	cgDC.safeTranslateString = &CG_SafeTranslateString;
	cgDC.translatedMessage = &CG_TranslateMessage;
	cgDC.registerModel = &trap_R_RegisterModel;
	cgDC.modelBounds = &trap_R_ModelBounds;
	cgDC.fillRect = &CG_FillRect;
	cgDC.drawRect = &CG_DrawRect;
	cgDC.drawSides = &CG_DrawSides;
	cgDC.drawTopBottom = &CG_DrawTopBottom;
	cgDC.clearScene = &trap_R_ClearScene;
	cgDC.addRefEntityToScene = &trap_R_AddRefEntityToScene;
	cgDC.renderScene = &trap_R_RenderScene;
	cgDC.registerFont = ( int ( * )( const char *, int, fontInfo_t *, int ) )&trap_R_RegisterFont;
	cgDC.ownerDrawItem = &CG_OwnerDraw;
	cgDC.getValue = &CG_GetValue;
	cgDC.ownerDrawVisible = &CG_OwnerDrawVisible;
	cgDC.runScript = &CG_RunMenuScript;
	cgDC.getTeamColor = &CG_GetTeamColor;
	cgDC.setCVar = &trap_Cvar_Set;
	cgDC.getCVarString = &trap_Cvar_VariableStringBuffer;
	cgDC.getCVarValue = &CG_Cvar_Get;
	cgDC.configString = &CG_ConfigString;
	cgDC.drawTextWithCursor = &trap_R_Text_PaintWithCursor;
	cgDC.playClientSoundAliasByName = &CG_PlayClientSoundAliasByName;
	cgDC.ownerDrawHandleKey = &CG_OwnerDrawHandleKey;
	cgDC.feederCount = &CG_FeederCount;
	cgDC.feederItemImage = &CG_FeederItemImage;
	cgDC.feederItemText = &CG_FeederItemText;
	cgDC.feederSelection = &CG_FeederSelection;
	cgDC.setBinding = &trap_Key_SetBinding;
	cgDC.getBindingBuf = &trap_Key_GetBindingBuf;
	cgDC.keynumToStringBuf = &trap_Key_KeynumToStringBuf;
	cgDC.Error = &Com_Error;
	cgDC.Print = &Com_Printf;
	cgDC.ownerDrawWidth = &CG_OwnerDrawWidth;
	cgDC.registerSound = (int (*)( const char * ))&trap_Com_SoundAliasString;
	cgDC.playCinematic = &CG_PlayCinematic;
	cgDC.stopCinematic = &CG_StopCinematic;
	cgDC.drawCinematic = &CG_DrawCinematic;
	cgDC.runCinematicFrame = &CG_RunCinematicFrame;

	Init_Display( &cgDC );

	Menu_Reset();

	trap_Cvar_Set( "cg_hudFiles", "ui_mp/hud.txt" ); // we need to hardwire for wolfMP

	trap_Cvar_VariableStringBuffer( "cg_hudFiles", buff, sizeof( buff ) );
	hudSet = buff;
	if ( hudSet[0] == '\0' ) {
		hudSet = "ui_mp/hud.txt";
	}

	CG_LoadMenus( hudSet, 5 );
}

/*
=================
CG_AssetCache
=================
*/
static void CG_AssetCache( void ) {
	cgDC.Assets.gradientBar = trap_R_RegisterShaderNoMip( "ui/assets/gradientbar2.tga", 2 );
	cgDC.Assets.scrollBar = trap_R_RegisterShaderNoMip( "ui/assets/scrollbar.tga", 2 );
	cgDC.Assets.scrollBarArrowDown = trap_R_RegisterShaderNoMip( "ui/assets/scrollbar_arrow_dwn_a.tga", 2 );
	cgDC.Assets.scrollBarArrowUp = trap_R_RegisterShaderNoMip( "ui/assets/scrollbar_arrow_up_a.tga", 2 );
	cgDC.Assets.scrollBarArrowLeft = trap_R_RegisterShaderNoMip( "ui/assets/scrollbar_arrow_left.tga", 2 );
	cgDC.Assets.scrollBarArrowRight = trap_R_RegisterShaderNoMip( "ui/assets/scrollbar_arrow_right.tga", 2 );
	cgDC.Assets.scrollBarThumb = trap_R_RegisterShaderNoMip( "ui/assets/scrollbar_thumb.tga", 2 );
	cgDC.Assets.sliderBar = trap_R_RegisterShaderNoMip( "ui/assets/slider2.tga", 2 );
	cgDC.Assets.sliderThumb = trap_R_RegisterShaderNoMip( "ui/assets/sliderbutt_1.tga", 2 );
}

/*
=================
CG_InitVote

Picks up a vote already in progress.
=================
*/
static void CG_InitVote( void ) {
	cgs.voteTime = atoi( CG_ConfigString( CS_VOTE_TIME ) );
	if ( cgs.voteTime ) {
		cgs.voteTime += trap_Milliseconds();
	}
	cgs.voteYes = atoi( CG_ConfigString( CS_VOTE_YES ) );
	cgs.voteNo = atoi( CG_ConfigString( CS_VOTE_NO ) );
	Q_strncpyz( cgs.voteString,
				trap_SE_LocalizeMessage( CG_ConfigString( CS_VOTE_STRING ), "vote string" ),
				sizeof( cgs.voteString ) );
}

/*
=================
CG_InitMatchTimeout

Picks up a match timeout already in progress.
=================
*/
static void CG_InitMatchTimeout( void ) {
	cgs.matchTimeoutNoCountdown = qfalse;
	if ( cg_timescale.integer == 1 ) {
		cgs.matchTimeoutTime = 0;
		return;
	}
	cgs.matchTimeoutTime = atoi( CG_ConfigString( CS_MATCHTIMEOUT_TIME ) );
	if ( cgs.matchTimeoutTime ) {
		cgs.matchTimeoutNoCountdown = qtrue;
		cgs.matchTimeoutTime += trap_Milliseconds();
	}
	Q_strncpyz( cgs.matchTimeoutString,
				trap_SE_LocalizeMessage( CG_ConfigString( CS_MATCHTIMEOUT_STRING ), "timeout string" ),
				sizeof( cgs.matchTimeoutString ) );
}

/*
=================
CG_Init

Called after every level change or subsystem restart
Will perform callbacks to make the loading info screen update.
=================
*/
void CG_Init( int serverMessageNum, int serverCommandSequence, int clientNum ) {
	const char *s;

	// clear everything
	memset( &cgs, 0, sizeof( cgs ) );
	memset( &cg, 0, sizeof( cg ) );
	memset( cg_entities, 0, sizeof( cg_entities ) );
	memset( cg_weapons, 0, sizeof( cg_weapons ) );
	memset( cg_items, 0, sizeof( cg_items ) );

	memset( &bgs, 0, sizeof( bgs ) );

	memset( &bg, 0, sizeof( bg ) );

	// RF, init the anim scripting
	bgs.animScriptData.soundIndex = (int (*)( const char * ))trap_Com_SoundAliasString;
	bgs.animScriptData.playSound = CG_PlayEntitySoundAliasByName;

	cg.clientNum = clientNum;

	cgs.processedSnapshotNum = serverMessageNum;
	cgs.serverCommandSequence = serverCommandSequence;

	// load a few needed things before we do any screen updates
	cgs.media.whiteShader = trap_R_RegisterShader( "white", 5 );
	cgs.media.hudSoftLineShader = trap_R_RegisterShader( "hudSoftLine", 5 );
	cgs.media.hudSoftLineHShader = trap_R_RegisterShader( "hudSoftLineH", 5 );

	CG_RegisterCvars();

	CG_InitConsoleCommands();

	// get the rendering configuration from the client system
	trap_GetGlconfig( &cgs.glconfig );
	cgs.screenXScale = cgs.glconfig.vidWidth / 640.0f;
	cgs.screenYScale = cgs.glconfig.vidHeight / 480.0f;

	// get the gamestate from the client system
	trap_GetGameState( &cgs.gameState );

	// check version
	s = CG_ConfigString( CS_GAME_VERSION );
	if ( strcmp( s, "cod" ) ) {
		CG_Error( "Client/Server game mismatch: %s/%s", "cod", s );
	}

	s = CG_ConfigString( CS_LEVEL_START_TIME );
	cgs.levelStartTime = atoi( s );

	// pick a direction for smoke drift on the client
	cgs.smokeWindDir = crandom();

	CG_ParseServerinfo();
	CG_ParseWolfinfo();

	BG_SetupWeaponInfo();
	CGScr_LoadAnimTrees();

	// load the new map
	CG_LoadingString( "collision map" );

	trap_CM_LoadMap( cgs.mapname );

	String_Init();

	CG_LoadingString( "graphics" );

	memset( &cg.refdef, 0, sizeof( cg.refdef ) );
	trap_R_ClearScene();

	CG_LoadingString( cgs.mapname );

	trap_R_LoadWorldMap( cgs.mapname );

	CG_LoadingString( "sound aliases" );

	trap_Com_LoadSoundAliases( cgs.mapname );

	CG_LoadingString( "sounds" );

	CG_RegisterSounds();

	CG_LoadingString( "game media" );

	CG_RegisterGraphics();

	CG_LoadingString( "clients" );

	CG_AssetCache();
	CG_LoadHudMenu();      // load new hud stuff

	CG_InitLocalEntities();
	CG_InitMarkPolys();

	// remove the last loading update
	cg.infoScreenText[0] = 0;

	// Make sure we have update values (scores)
	CG_SetConfigValues();

	CG_LoadingString( "" );

	CG_NorthDirectionChanged();

	trap_R_FinishLoadingModels();

	trap_MSS_StopSounds( 0 );

	CG_StartAmbient();

	CG_InitVote();
	CG_InitMatchTimeout();
}

/*
=================
CG_Shutdown

Called before every level change or subsystem restart
=================
*/
void CG_Shutdown( void ) {
	trap_R_TrackStatistics( NULL );
	trap_MSS_FadeAllSounds( 1.0f, 0 );

	CG_FreeWeapons();
	CG_FreeClientDObjInfo();
	CG_FreeEntityDObjInfo();

	trap_FreeWeaponInfoMemory( 0 );
}
