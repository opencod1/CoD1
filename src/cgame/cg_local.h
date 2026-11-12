// cg_local.h -- local definitions for the single player client game module

// The entire cgame module is unloaded and reloaded on each level change,
// so there is NO persistant data between levels on the client side.
// If you absolutely need something stored, it can either be kept
// by the server in the server stored userinfos, or stashed in a cvar.

#ifndef __CG_LOCAL_H__
#define __CG_LOCAL_H__

#include "../universal/q_shared.h"
#include "tr_types.h"
#include "../game/bg_public.h"

#define VectorLength2D( v ) ( (float)sqrt( (v)[0] * (v)[0] + (v)[1] * (v)[1] ) )

#include "cg_public.h"

/*
=============================================================================

        CGAME-PRIVATE TYPES

=============================================================================
*/

#define MAX_LOCAL_ENTITIES      128
#define MAX_MARK_POLYS          1024
#define MAX_VERTS_ON_POLY       10
// corpse entities are numbered from MAX_CLIENTS
#define MAX_CORPSES             8
#define MAX_MODELS              256
// the collision model's inline model limit
#define MAX_SUBMODELS           512
#define MAX_FX                  64
#define MAX_SHELLSHOCK_PARMS    16
#define TEAMCHAT_HEIGHT         8
#define TEAMCHAT_WIDTH          90
#define FADE_TIME               100
// number of surface types
#define SURF_TYPE_NUM           23

#define CMD_BACKUP              64
#define DAMAGE_TIME             500
#define LAG_SAMPLES             128
#define STEP_TIME               100
#define SNAPFLAG_NOT_ACTIVE     2       // snapshot used during connection and for zombies
#define SOLID_BMODEL            0xFFFFFF    // entityState_t.solid of an inline model

#define PMF_NO_FRIENDLY_WARNING 0x00800000  // hides the friendly fire warning

// the message over the scene (CG_DrawFriendOverlay)
#define CS_FRIENDOVERLAY_TEXT   12          // "none" or empty: no overlay
#define CS_FRIENDOVERLAY_FADE   13          // 0..1
#define CS_FRIENDOVERLAY_STRING 14          // localized second line
#define MAX_CLIENTS_SP          4           // the single player server's client slots

#define SMALLCHAR_WIDTH         8
#define SMALLCHAR_HEIGHT        16
#define BIGCHAR_WIDTH           16
#define BIGCHAR_HEIGHT          16

// an objective, from its CS_OBJECTIVES configstring
typedef struct {
	int state;                              // 4 = current
	vec3_t origin;                          // the compass points at it
	char string[1024];
	int changeTime;                         // when it became current, or its ring changed; -1 none
	int ring;
} cg_objective_t;

typedef struct centity_s centity_t;

// centity_t have a direct corespondence with gentity_t in the game, but
// only the entityState_t is directly communicated to the cgame
struct centity_s {
	entityState_t currentState;             // from cg.frame
	entityState_t nextState;                // from cg.nextFrame, if available

	qboolean currentValid;                  // true if cg.frame holds this entity
	qboolean bMuzzleFlash;                  // set by CG_FireWeapon, consumed by CG_AddPlayerWeapon
	int previousEventSequence;
	int previousPreEventSequence;
	qboolean bTrailMade;                    // missile trail effect started
	int miscTime;

	// exact interpolated position of entity on this frame
	vec3_t lerpOrigin;
	vec3_t lerpAngles;
	vec3_t lightingOrigin;
	int dl_time;
};

//======================================================================

// local entities are created as a result of events or predicted actions,
// and live independantly from all server transmitted entities

typedef struct markPoly_s {
	struct markPoly_s *prevMark;
	struct markPoly_s *nextMark;
	int time;
	qhandle_t markShader;
	qboolean alphaFade;                     // fade alpha instead of rgb
	float color[4];
	poly_t poly;
	polyVert_t verts[MAX_VERTS_ON_POLY];
	int duration;
} markPoly_t;

typedef enum {
	LE_FADE_RGB,
	LE_SCALE_FADE,
	LE_MOVING_TRACER
} leType_t;

typedef struct localEntity_s {
	struct localEntity_s *prev;
	struct localEntity_s *next;
	leType_t leType;
	int leFlags;
	int endTime;
	float lifeRate;                         // 1.0 / (endTime - startTime)
	trajectory_t pos;
	float color[4];
	float radius;
	refEntity_t refEntity;
} localEntity_t;

//======================================================================

typedef struct score_t {
	int client;
	int score;
	int ping;
	int deaths;
	int team;
	int hStatusIcon;
} score_t;

// one camera shake in flight
typedef struct cameraShake_t {
	int time;
	float scale;
	float length;
	float radius;
	vec3_t src;
	float size;                             // the lowest shake is replaced first
	float rumbleScale;
} cameraShake_t;

// sound channels; the cg_shock_volume_* cvars are indexed by these
typedef enum {
	SND_CHANNEL_AUTO,
	SND_CHANNEL_MENU,
	SND_CHANNEL_BODY,
	SND_CHANNEL_ITEM,
	SND_CHANNEL_WEAPON,
	SND_CHANNEL_VOICE,
	SND_CHANNEL_LOCAL,
	SND_CHANNEL_MUSIC,
	SND_CHANNEL_ANNOUNCER,
	SND_CHANNEL_SHELLSHOCK,
	SND_CHANNEL_COUNT
} sndChannel_t;

// one shellshock type, set up from the cg_shock_* cvars
typedef struct shellshock_parms_t {
	int         lerpTime;                   // cg_shock_viewKickFadeTime: the view kick fades out over it
	float       viewKickFreq;               // 0.001 / cg_shock_viewKickPeriod
	float       viewKickRadius;
	int         screenBlendFadeTime;
	int         screenBlendTime;
	qboolean    soundEnabled;
	int         soundFadeInTime;
	int         soundFadeOutTime;
	float       soundWetLevel;
	char        soundRoomType[16];
	float       soundVolume[SND_CHANNEL_COUNT];     // indexed by sndChannel_t
	int         soundModEndDelay;
	int         soundLoopFadeTime;
	int         soundLoopEndDelay;
	qboolean    mouseEnabled;
	int         mouseFadeTime;
	float       mouseSensitivityScale;
	float       mouseMaxPitchSpeed;
	float       mouseMaxYawSpeed;
} shellshock_parms_t;

// the active shellshock, driven by ps.shellshockIndex / shellshockTime / shellshockDuration
typedef struct shellshock_t {
	shellshock_parms_t *parms;               // &cgs.shellshockParms[ps.shellshockIndex]
	int startTime;
	int duration;
	int loopEndTime;
	float sensitivity;
	float viewDelta[2];
	int hasSavedScreen;
} shellshock_t;

// each item has an associated itemInfo_t that contains media references
// necessary to present the item and its effects
typedef struct itemInfo_t {
	qboolean registered;
	qhandle_t models[MAX_ITEM_MODELS];
	qhandle_t icons[MAX_ITEM_ICONS];
	const char *pickupSound;
	const char *ammoPickupSound;
} itemInfo_t;

// each weapon has an associated weaponInfo_t that contains media
// references necessary to present the weapon and its effects; the shared
// weapon definition is bg_weaponInfo[weapon]
typedef struct weaponInfo_s {
	DObj            *viewModelDObj;
	float           viewModelAnimRates[21];
	char            handModel[64];
	int             iPrevAnim;
	qboolean        hasAnimTree;            // the view model DObj had an anim tree when the game was saved
	qboolean        registered;
	gitem_t        *item;
	const char     *pszTranslatedDisplayName;
	const char     *pszTranslatedModename;
	const char     *pszTranslatedAIOverlayDescription;
	qhandle_t       worldModel;
	int             viewFlashEffect;
	int             worldFlashEffect;
	vec3_t          weaponMidpoint;         // so it will rotate centered instead of by tag
	const char     *missileSound;
	const char     *pullbackSound;
	const char     *flashSound;
	const char     *flashEchoSound;
	const char     *lastShotSound;
	const char     *rechamberSound;
	const char     *reloadSound;
	const char     *reloadEmptySound;
	const char     *reloadStartSound;
	const char     *reloadEndSound;
	const char     *raiseSound;
	const char     *altSwitchSound;
	const char     *putawaySound;
	const char     *noteTrackSoundA;
	const char     *noteTrackSoundB;
	const char     *noteTrackSoundC;
	const char     *noteTrackSoundD;
	qhandle_t       weaponIcon[2];
	qhandle_t       ammoIcon;
	qhandle_t       hudIcon;
	qhandle_t       modeIcon;
	qhandle_t       ammoHudIcon;
	qhandle_t       missileModel;
	void            ( *missileTrailFunc )( centity_t *cent, const struct weaponInfo_s *wi );
	float           missileDlight;
	vec3_t          missileDlightColor;
	int             missileRenderfx;
	int             shellEjectEffect;
	int             lastShotEjectEffect;
	int             projExplosionEffect;
	const char     *projExplosionSound;
	int             projTrailEffect;
	float           trailRadius;
	float           wiTrailTime;
	qhandle_t       reticleCenter;
	qhandle_t       reticleSide;
	qhandle_t       adsOverlayShader;
	vec3_t          vPositionOrg[2];
	vec3_t          vPositionAng[2];
} weaponInfo_t;

// the local player's weapon position state
typedef struct playerEntity_t {
	float fLastWeaponPosFrac;
	qboolean bPositionToADS;                // moving into ADS
	int reserved1;
	byte reserved2[28];
	vec3_t vPositionLastOrg;
	vec3_t vBaseAngles;                     // the last CG_CalculateWeaponPosition_BaseAngles result
	float fLastIdleFactor;
	vec3_t vLastMoveOrg;
	vec3_t vLastMoveAng;
} playerEntity_t;

// one damage direction indicator
typedef struct viewDamage_t {
	int time;
	int duration;
	float yaw;
} viewDamage_t;

// one compass blip
typedef struct compassactor_t {
	int iLastUpdate;                // cg.time when this entry was refreshed
	vec3_t origin;                  // world x, world y, yaw
} compassactor_t;

#define MAX_COMPASS_ACTORS      32
#define MAX_COMPASS_TANKS       32

//======================================================================

// all cg.stepTime, cg.landTime, etc are set to cg.time when the action
// occurs, and they will have visible effects for some msec after

typedef struct {
	int clientFrame;                        // incremented each frame
	int clientNum;
	qboolean levelShot;                     // taking a level menu screenshot
	int cubemapShot;                        // /r_cubemapshot face, 0 = none
	int cubemapSize;                        // edge length of the face
	int serverCommandSequence;              // reliable command stream counter
	int processedSnapshotNum;               // the number of snapshots cgame has requested

	// there are only one or two snapshot_t that are relevent at a time
	int latestSnapshotNum;                  // the number of snapshots the client system has received
	int latestSnapshotTime;                 // the time from latestSnapshotNum, so we don't need to read the snapshot yet
	qboolean infoScreenDone;                // no loading screen: the first snapshot is in, or a savegame restarted the level
	snapshot_t      *snap;                  // cg.snap->serverTime <= cg.time
	snapshot_t      *nextSnap;              // cg.nextSnap->serverTime > cg.time, or NULL
	snapshot_t activeSnapshots[2];

	float frameInterpolation;               // (float)( cg.time - cg.frame->serverTime ) / (cg.nextFrame->serverTime - cg.frame->serverTime)
	int frametime;                          // cg.time - cg.oldTime
	int animFrametime;                      // msec the client advances the DObj animations this frame
	int time;                               // this is the time value that the client is rendering at
	int oldTime;                            // time at last frame, used for missile trails and prediction checking
	int physicsTime;                        // either cg.snap->time or cg.nextSnap->time
	qboolean renderingThirdPerson;          // during deaths, chasecams, etc

	// prediction state
	playerState_t predictedPlayerState;
	centity_t predictedPlayerEntity;

	playerEntity_t playerEntity;
	weaponFileInfo_t    *weaponInfo;            // bg_weaponInfo[ps.weapon]
	qboolean validPPS;                      // clear until the first call to CG_PredictPlayerState
	int predictedErrorTime;
	vec3_t predictedError;
	int eventSequence;
	float stepChange;                       // for stair up smoothing
	int stepTime;
	float landChange;                       // for landing hard
	int landTime;
	// auto rotating items
	vec3_t autoAnglesSlow;
	vec3_t autoAxisSlow[3];
	vec3_t autoAngles;
	vec3_t autoAxis[3];
	vec3_t autoAnglesFast;
	vec3_t autoAxisFast[3];

	// view rendering
	refdef_t refdef;
	vec3_t refdefViewAngles;                // will be converted to refdef.viewaxis
	// weapon sway state
	vec3_t swayViewAngles;
	vec3_t swayAngles;
	vec3_t swayOffset;

	// zoom key
	int reserved1;
	int zoomTime;
	float zoomSensitivity;                  // fov_x / cg_fov, the mouse sensitivity scale
	float zoomval;

	// vehicle view
	qboolean vehicleViewReset;              // the vehicle view starts over next frame
	vec3_t vehicleInvAxis[3];               // the transposed tag_player axis of the last frame
	int reserved2;

	// scoreboard
	qboolean showScores;
	qboolean scoreBoardShowing;
	int scoreFadeTime;
	char killerName[32];
	int reserved3[2];

	// centerprinting
	int centerPrintTime;
	int centerPrintCharWidth;
	int centerPrintY;
	char centerPrint[MAX_STRING_CHARS];
	int centerPrintLines;

	// fade in/out
	int fadeTime;
	float fadeRate;                         // 1 / duration; 0 disables
	vec4_t fadeColor1;
	vec4_t fadeColor2;

	// the exit hint fades in when it is first shown
	int exitStatsTime;
	int exitStatsFade;

	// low ammo warning state
	int lowAmmoWarning;

	// crosshair client ID
	int crosshairClientNum;
	int crosshairClientTime;
	int crosshairPowerupNum;
	int crosshairPowerupTime;

	// cursorhints
	int cursorHintIcon;
	int cursorHintTime;
	int cursorHintFade;
	int cursorHintValue;
	int cursorHintString;

	// powerup active flashing
	int powerupActive;
	int powerupTime;

	// attacking player
	int attackerTime;
	int voiceTime;

	int itemPickup;
	int itemPickupTime;
	int itemPickupBlendTime;                // the pulse around the crosshair is timed seperately
	int reserved4[2];
	float fWeapSelectFrac[6];                // per-slot fade fractions
	int iWeapSelectLastDrawTime;           // cg.time of the previous CG_DrawWeaponSelect

	// damage direction indicators
	viewDamage_t viewDamage[8];

	int damageTime;                         // last time any kind of damage was recieved
	int damageIndex;                        // slot that was filled in
	float damageX;
	float damageY;
	float viewFade;                         // black screen alpha, cleared every frame by CG_AddLocalEntities
	int grenLastTime;
	qboolean nomarks;                       // suppresses CG_ImpactMark (EV_ROCKET_EXPLODE_NOMARKS)

	// status bar head
	float headYaw;
	float headEndPitch;
	float headEndYaw;
	int headEndTime;
	float headStartPitch;
	float headStartYaw;
	int headStartTime;

	// view movement
	int v_dmg_time;
	float v_dmg_pitch;
	float v_dmg_roll;

	// temp working variables for player view
	float fBobCycle;                         // bob phase in radians
	float xyspeed;
	int nextOrbitTime;

	// development tool
	refEntity_t testModelEntity;
	char testModelName[MAX_QPATH];

	qboolean testGun;
	// /fxTest console command state
	char testFxName[64];
	vec3_t testFxPos;
	int testFxTime;
	int testFxRespawnTime;                      // respawn interval in msec, 0 = once
	vec3_t kick_angles;                     // weapon kicks
	vec3_t kick_origin;
	float vKickScatter[2];
	float vNewKickScatterChange[2];
	float vKickScatterLerp;
	float vKickScatterFrac;
	int iLastKickScatterDir;
	float vLastCompensationViewAngles[2];
	float vKickCompensation[2];
	float vKickCompensationCentering[2];
	qboolean bManualKickCompensation[2];
	// view model placement
	float gunPitch;
	float gunYaw;
	float gunXOfs;                          // ADS world offset
	float gunYOfs;
	float gunZOfs;
	// the weapon recoil state, carried between frames
	vec3_t vGunOffset;
	vec3_t vGunSpeed;
	vec3_t bobAngles;                       // CG_CalculateWeaponPosition_BobOffset's angles
	vec3_t viewModelOrigin;                 // view weapon placement
	vec3_t viewModelAxis[3];
	qboolean cameraMode;                    // if rendering from a camera

	cameraShake_t cameraShake[4];
	float cameraShakePhase;
	float rumbleScale;

	// compass
	float compassNorthYaw;
	float compassYaw;
	float compassSpeed;
	float compPointerYaw;
	float compPointerSpeed;

	// screen fading
	float fadeAlpha;
	float fadeAlphaCurrent;
	int fadeStartTime;
	int fadeDuration;

	compassactor_t compassActors[MAX_COMPASS_ACTORS];
	compassactor_t compassTanks[MAX_COMPASS_TANKS];
	cg_objective_t objectives[CS_OBJECTIVES_COUNT];

	shellshock_t shellshock;

	// /cg_shellshock
	struct {
		int time;
		int duration;
	} testShock;
} cg_t;

//======================================================================

// all of the model, shader, and sound references that are
// loaded at gamestate time are stored in cgMedia_t
// Other media that can be tied to weapons are stored in weaponInfo_t
typedef struct cgMedia_t {
	qhandle_t whiteShader;
	qhandle_t hudSoftLineShader;
	qhandle_t hudSoftLineHShader;
	qhandle_t hudFriendlyFire;
	qhandle_t railCoreShader;
	qhandle_t tracerShader;
	qhandle_t backTileShader;
	qhandle_t hudNoWeaponIcon;
	// cursor hint icons, indexed by cg.cursorHintIcon (see HINT_*)
	qhandle_t hintShaders[HINT_ICON_COUNT];
	qhandle_t hudStanceStand;
	qhandle_t hudStanceCrouch;
	qhandle_t hudStanceProne;
	qhandle_t hudStanceFlash;
	qhandle_t hudObjective;
	qhandle_t hudObjectiveUp;
	qhandle_t hudObjectiveDown;
	qhandle_t hudObjectiveRing;
	qhandle_t hudHitDirection;
	qhandle_t shadowMarkShader;
	qhandle_t flareShader;

	// sounds
	const char *gibSound;
	const char *gibBounceSound;
	const char *noAmmoSound;
	const char *landDmgSound;
	const char *deathSound;
	// surface type tables, indexed by the trace's surfaceType
	const char *grenadeBounceSound[SURF_TYPE_NUM];
	const char *grenadeExplodeSound[SURF_TYPE_NUM];
	const char *rocketExplodeSound[SURF_TYPE_NUM];
	const char *molotovExplodeSound[SURF_TYPE_NUM];
	const char *bulletHitSmallSound[SURF_TYPE_NUM];
	const char *bulletHitLargeSound[SURF_TYPE_NUM];
	const char *stepRunSound[SURF_TYPE_NUM];
	const char *stepWalkSound[SURF_TYPE_NUM];
	const char *stepProneSound[SURF_TYPE_NUM];
	const char *landSound[SURF_TYPE_NUM];

	const char *runningEquipmentSound;
	const char *walkingEquipmentSound;
	const char *foliageMovement;
	const char *bulletWhizby;
	const char *meleeSwingLarge;
	const char *meleeSwingSmall;
	const char *meleeHit;
	const char *gameMessageSound;
	const char *objectiveCompleteSound;
	const char *playerWaterIn;
	const char *playerWaterOut;
	const char *debrisBounce;
	const char *grenadePulse[4];
	const char *spotlightSpark;
	const char *flameSound;
	const char *flameBlowSound;
	const char *flameStreamSound;
	const char *flameCrackSound;
	const char *playerBoneBounce;
	const char *debrisHitPlayer;
	const char *flamebarrelBounce;
	qhandle_t checkbox_clear;
	qhandle_t checkbox_checked;
	qhandle_t checkbox_fail;

	// impact effect tables, indexed by surface type
	int bulletSmallNormalEffects[SURF_TYPE_NUM];
	int bulletSmallReflectEffects[SURF_TYPE_NUM];
	int bulletLargeNormalEffects[SURF_TYPE_NUM];
	int bulletLargeReflectEffects[SURF_TYPE_NUM];
	int grenadeBounceEffects[SURF_TYPE_NUM];
	int grenadeExplodeEffects[SURF_TYPE_NUM];
	int rocketExplodeEffects[SURF_TYPE_NUM];
	int molotovExplodeNormalEffects[SURF_TYPE_NUM];
	int molotovExplodeReflectEffects[SURF_TYPE_NUM];
	int fxNoBloodFleshHit;
} cgMedia_t;

// The client game static (cgs) structure hold everything
// loaded or calculated from the gamestate.  It will NOT
// be cleared when a tournement restart is done, allowing
// all clients to begin playing instantly
typedef struct {
	glconfig_t glconfig;                    // rendering configuration
	float screenXScale;                     // derived from glconfig
	float screenYScale;
	float screenXBias;
	qboolean localServer;                   // detected on startup by checking sv_running
	int reserved1;
	int maxclients;
	char mapname[64];

	//
	// locally derived information from gamestate
	//
	qhandle_t gameModels[MAX_MODELS];
	int fxs[MAX_FX];
	shellshock_parms_t shellshockParms[MAX_SHELLSHOCK_PARMS];

	int numInlineModels;
	qhandle_t inlineDrawModel[MAX_SUBMODELS];
	vec3_t inlineModelMidpoints[MAX_SUBMODELS];

	// read by the menu system
	int cursorX;
	int cursorY;
	byte reserved2[12];

	// media
	cgMedia_t media;
} cgs_t;

/*
=============================================================================

        GLOBALS

=============================================================================
*/

extern cg_t cg;
extern cgs_t cgs;
extern centity_t cg_entities[MAX_GENTITIES];
// cgame's per-weapon media; the shared definitions are bg_weaponInfo[]
extern weaponInfo_t cg_weapons[MAX_WEAPONS];
extern itemInfo_t cg_items[MAX_ITEMS];
extern markPoly_t cg_markPolys[MAX_MARK_POLYS];
extern localEntity_t cg_localEntities[MAX_LOCAL_ENTITIES];

/*
=============================================================================

        CVARS

=============================================================================
*/

extern vmCvar_t cg_drawTimer;
extern vmCvar_t cg_hudObjectiveNumRings;
extern vmCvar_t cg_hudObjectiveRingTime;
extern vmCvar_t cg_hudObjectiveRingSize;
extern vmCvar_t cl_run;
extern vmCvar_t cg_gun_rot_p;
extern vmCvar_t cg_gun_rot_y;
extern vmCvar_t cg_gun_rot_r;
extern vmCvar_t cg_gun_rot_rate;
extern vmCvar_t cg_gun_rot_minspeed;
extern vmCvar_t cg_bobWeaponAmplitude;
extern vmCvar_t cg_bobWeaponRollAmplitude;
extern vmCvar_t cg_bobWeaponMax;
extern vmCvar_t cg_bobWeaponLag;
extern vmCvar_t cg_viewKickScale;
extern vmCvar_t cg_viewKickMax;
extern vmCvar_t cg_drawpaused;
extern vmCvar_t g_reloading;
extern vmCvar_t com_dumpingdxf;
extern vmCvar_t cg_shock_viewKickFadeTime;
extern vmCvar_t cg_deadscreen_backdrop;
extern vmCvar_t cg_deadscreen_levelname;
extern vmCvar_t cg_victoryscreen_backdrop;
extern vmCvar_t cg_victoryscreen_levelname;
extern vmCvar_t cg_ignore;
extern vmCvar_t cg_drawGun;
extern vmCvar_t cg_cursorHints;
extern vmCvar_t cg_hintFadeTime;
extern vmCvar_t cg_fov;
extern vmCvar_t cg_viewsize;
extern vmCvar_t cg_letterbox;
extern vmCvar_t cg_stereoSeparation;
extern vmCvar_t cg_shadows;
extern vmCvar_t cg_draw2D;
extern vmCvar_t cg_drawStatus;
extern vmCvar_t cg_drawFPS;
extern vmCvar_t cg_drawSoundOverlay;
extern vmCvar_t cg_drawScriptUsage;
extern vmCvar_t cg_drawShader;
extern vmCvar_t cg_drawSnapshot;
extern vmCvar_t cg_drawCrosshair;
extern vmCvar_t cg_hudAlpha;
extern vmCvar_t cg_hudCompassSize;
extern vmCvar_t cg_hudCompassMaxRange;
extern vmCvar_t cg_hudCompassMinRange;
extern vmCvar_t cg_hudCompassMinRadius;
extern vmCvar_t cg_hudCompassSpringyPointers;
extern vmCvar_t cg_hudObjectiveMinHeight;
extern vmCvar_t cg_hudObjectiveMaxHeight;
extern vmCvar_t cg_hudObjectiveMaxRange;
extern vmCvar_t cg_hudObjectiveMinAlpha;
extern vmCvar_t cg_hudStanceFlash_r;
extern vmCvar_t cg_hudStanceFlash_g;
extern vmCvar_t cg_hudStanceFlash_b;
extern vmCvar_t cg_hudStanceHintPrints;
extern vmCvar_t cg_hudDamageIconWidth;
extern vmCvar_t cg_hudDamageIconHeight;
extern vmCvar_t cg_hudDamageIconOffset;
extern vmCvar_t cg_hudDamageIconTime;
extern vmCvar_t cg_hudDamageIconInScope;
extern vmCvar_t cg_weaponCycleDelay;
extern vmCvar_t cg_weaponSelect;
extern vmCvar_t cg_crosshairAlpha;
extern vmCvar_t cg_crosshairAlphaMin;
extern vmCvar_t cg_crosshairDynamic;
extern vmCvar_t cg_crosshairNoGun;
extern vmCvar_t cg_brass;
extern vmCvar_t cg_marks;
extern vmCvar_t cg_railTrailTime;
extern vmCvar_t cg_gunX;
extern vmCvar_t cg_gunY;
extern vmCvar_t cg_gunZ;
extern vmCvar_t cg_gun_move_f;
extern vmCvar_t cg_gun_move_r;
extern vmCvar_t cg_gun_move_u;
extern vmCvar_t cg_gun_ofs_f;
extern vmCvar_t cg_gun_ofs_r;
extern vmCvar_t cg_gun_ofs_u;
extern vmCvar_t cg_gun_move_rate;
extern vmCvar_t cg_gun_move_minspeed;
extern vmCvar_t cg_centertime;
extern vmCvar_t cg_bobAmplitudeStanding;
extern vmCvar_t cg_bobAmplitudeDucked;
extern vmCvar_t cg_bobAmplitudeProne;
extern vmCvar_t cg_bobMax;
extern vmCvar_t cg_skybox;
extern vmCvar_t cg_debugevents;
extern vmCvar_t cg_errordecay;
extern vmCvar_t cg_nopredict;
extern vmCvar_t cg_showmiss;
extern vmCvar_t cg_footsteps;
extern vmCvar_t cg_tracerchance;
extern vmCvar_t cg_tracerwidth;
extern vmCvar_t cg_tracerSpeed;
extern vmCvar_t cg_tracerlength;
extern vmCvar_t cg_thirdPersonRange;
extern vmCvar_t cg_thirdPersonAngle;
extern vmCvar_t cg_thirdPerson;
extern vmCvar_t cg_weaponSelectTime;
extern vmCvar_t cg_stats;
extern vmCvar_t cg_timescale;                   // registered as "timescale"
extern vmCvar_t pmove_fixed;
extern vmCvar_t pmove_msec;
extern vmCvar_t cg_hudFiles;
extern vmCvar_t cl_stance;
extern vmCvar_t cl_stanceTemp;
extern vmCvar_t cl_paused;
extern vmCvar_t cg_norender;
extern vmCvar_t cg_dumpAnims;
extern vmCvar_t cg_developer;                   // registered as "developer"
extern vmCvar_t con_minicon;
extern vmCvar_t cg_version;                     // registered as "version"
extern vmCvar_t cg_subtitles;
extern vmCvar_t cg_subtitleMinTime;
extern vmCvar_t cg_subtitleWidth;
extern vmCvar_t cg_gameMessageWidth;
extern vmCvar_t cg_gameBoldMessageWidth;
extern vmCvar_t cl_languagewarnings;
extern vmCvar_t cl_languagewarningsaserrors;
extern vmCvar_t cg_r_optimize;                  // registered as "r_optimize"
extern vmCvar_t cg_r_optimizeXModels;           // registered as "r_optimizeXModels"
extern vmCvar_t bg_viewheight_standing;
extern vmCvar_t bg_viewheight_crouched;
extern vmCvar_t bg_viewheight_prone;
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
extern vmCvar_t cg_shock_screenBlendTime;
extern vmCvar_t cg_shock_screenBlendFadeTime;
extern vmCvar_t cg_shock_viewKickPeriod;
extern vmCvar_t cg_shock_viewKickRadius;
extern vmCvar_t cg_shock_sound;
extern vmCvar_t cg_shock_soundFadeInTime;
extern vmCvar_t cg_shock_soundFadeOutTime;
extern vmCvar_t cg_shock_soundLoopFadeTime;
extern vmCvar_t cg_shock_soundLoopEndDelay;
extern vmCvar_t cg_shock_soundRoomType;
extern vmCvar_t cg_shock_soundWetLevel;
extern vmCvar_t cg_shock_soundModEndDelay;
extern vmCvar_t cg_shock_volume_auto;
extern vmCvar_t cg_shock_volume_menu;
extern vmCvar_t cg_shock_volume_weapon;
extern vmCvar_t cg_shock_volume_voice;
extern vmCvar_t cg_shock_volume_item;
extern vmCvar_t cg_shock_volume_body;
extern vmCvar_t cg_shock_volume_local;
extern vmCvar_t cg_shock_volume_music;
extern vmCvar_t cg_shock_volume_announcer;
extern vmCvar_t cg_shock_volume_shellshock;
extern vmCvar_t cg_shock_mouse;
extern vmCvar_t cg_shock_mouse_maxpitchspeed;
extern vmCvar_t cg_shock_mouse_maxyawspeed;
extern vmCvar_t cg_shock_mouse_sensitivityscale;
extern vmCvar_t cg_shock_mouse_fadeTime;
extern vmCvar_t cg_blood;

/*
=============================================================================

        PROTOTYPES

=============================================================================
*/

//
// q_shared.c, q_parse.c, com_math.c
//
int         Q_stricmp( const char *s1, const char *s2 );
int         Q_stricmpn( const char *s1, const char *s2, int n );
int         Q_strncmp( const char *s1, const char *s2, int n );
char       *Q_strlwr( char *s1 );
char       *Q_CleanStr( char *string );
void        Q_strncpyz( char *dest, const char *src, int destsize );
int         Q_ftol( float f );
int  QDECL  Com_sprintf( char *dest, int size, const char *fmt, ... );
char       *va( const char *format, ... );
float       Com_Clamp( float min, float max, float value );
char       *Info_ValueForKey( const char *s, const char *key );
void        Com_BeginParseSession( const char *name );
void        Com_EndParseSession( void );
void        Com_SetCSV( qboolean enabled );
char       *Com_Parse( char **data_p );
char       *Com_ParseExt( char **data_p, qboolean allowLineBreaks );
char       *Com_ParseOnLine( char **data_p );
void        Com_SkipRestOfLine( int unused, char **data_p );
void        Com_UngetToken( void );
int         Com_Compress( char *data_p );

void        AnglesToAxis( const vec3_t angles, vec3_t axis[3] );
void        YawToAxis( float yaw, vec3_t axis[3] );
void        AxisClear( vec3_t axis[3] );
void        AxisCopy( vec3_t in[3], vec3_t out[3] );
void        CrossProduct( const vec3_t v1, const vec3_t v2, vec3_t cross );
void        PerpendicularVector( vec3_t dst, const vec3_t src );
void        ByteToDir( int b, vec3_t dir );
float       LerpAngle( float from, float to, float frac );
float       AngleSubtract( float a1, float a2 );
void        Axis4ToAngles( const float matrix[3][4], vec3_t angles );
float       AngleNormalize360( float angle );
float       AngleNormalize180( float angle );
int         PM_FloatIsNegative( float value );
int         PM_FloatSign( float value );
void        SinCos( float radians, float *sinOut, float *cosOut );
vec_t       VectorNormalize2( const vec3_t v, vec3_t out );
vec_t       VectorNormalize2D( float *v );
double      VectorDistance( const vec3_t p1, const vec3_t p2 );
float       vectoyaw( const vec3_t vec );
float       vectosignedyaw( const vec3_t vec );
float       RotationToYaw( const float v[2] );
void        VectorAngleMultiply( vec3_t v, float degrees );
void        RotatePointAroundVector( vec3_t dst, const vec3_t dir, const vec3_t point,
								     float degrees );
void        AddLeanToPosition( float *pos, float yaw, float leanFrac, float leanDist, float scale );
void        QuatMultiply( const float b[4], const float a[4], float out[4] );
void        MatrixMultiply( const vec3_t in1[3], const vec3_t in2[3], vec3_t out[3] );
void        MatrixMultiply43( const float in1[4][3], const float in2[4][3], float out[4][3] );
void        AxisToAngles( const float axis[4][3], vec3_t angles );
void        DObjSkel2MatrixMultiply43( const float *boneMatrix, const float *mat43, float *out );

//
// cg_compass.c
//
void        CG_DrawCompassFriendlies( float *rect, qhandle_t shader, const float *color );
void        CG_DrawCompassTanks( float *rect, qhandle_t shader, const float *color );

//
// cg_consolecmds.c
//
qboolean    CG_ConsoleCommand( void );
void        CG_InitConsoleCommands( void );

//
// cg_draw.c
//
void        CG_DrawScriptUsage( void );
void        CG_CenterPrint( const char *str, int y, int charWidth );
void        CG_StartCamera( const char *name, qboolean startBlack );
void        CG_StopCamera( void );
void        CG_TestModel_f( void );
void        CG_TestGun_f( void );
void        CG_TestModelNextFrame_f( void );
void        CG_TestModelPrevFrame_f( void );
void        CG_ParseObjectiveChange( int num );
void        CG_MapInit( qboolean restart );
void        CG_RegisterServerShaders( void );
void        CG_CheckForCursorHints( void );
void        CG_Fade( int r, int g, int b, int a, int startTime, int duration );
void        CG_DrawSoundOverlay( void );
void        CG_StartShakeCamera( float amplitude, int duration, const vec3_t origin,
								 float radius );
void        CG_ShakeCamera( void );
void        CG_DrawSavedScreenBlend( void );
void        CG_DrawActive( int stereoView );

//
// cg_drawtools.c
//
void        CG_AdjustFrom640( float *x, float *y, float *w, float *h );
void        CG_NorthDirectionChanged( void );
void        G_AdjustCoordinates( float *x, float *y );
void        CG_FillRect( float x, float y, float width, float height, const float *color );
void        CG_FillRectGradient( float x, float y, float width, float height,
								 const float *color, const float *gradcolor, int gradientType );
void        CG_FilledBar( float x, float y, float w, float h, const float *startColor,
						  float *endColor, const float *bgColor, float frac, int flags );
void        CG_HorizontalPercentBar( float x, float y, float width, float height, float percent );
void        CG_DrawSides( float x, float y, float w, float h, float size );
void        CG_DrawTopBottom( float x, float y, float w, float h, float size );
void        CG_DrawRect( float x, float y, float width, float height, float size, const float *color );
void        CG_DrawPic( float x, float y, float width, float height, qhandle_t hShader );
void        CG_DrawRotatedPic( float x, float y, float width, float height, float angle,
							   qhandle_t hShader );
void        CG_DrawRotatedQuadPic( float x, float y, const float *verts, const float *texCoords,
								   float angle, qhandle_t hShader );
void        CG_DrawStringExt( float x, float y, const char *string, const float *setColor,
							  qboolean forceColor, qboolean shadow, float charWidth,
							  float charHeight, int maxChars, qboolean virtualScreen );
void        CG_DrawBigString( float x, float y, const char *s, float alpha );
void        CG_DrawBigStringColor( float x, float y, const char *s, const float *color );
void        CG_DrawSmallString( float x, float y, const char *s, float alpha );
void        CG_DrawSmallStringColor( float x, float y, const char *s, const float *color );
int         Q_DrawStrlen( const char *str );
void        CG_TileClear( void );
float      *CG_FadeColor( int startMsec, int totalMsec );
float      *CG_TeamColor( int team );
void        CG_GetColorForHealth( int health, int armor, vec4_t hcolor );
void        CG_ColorForHealth( vec4_t hcolor );
void        CG_UpdateCompassOrientation( void );
void        CG_UpdateCompPointerOrientation( void );
void        CG_DebugBox( const vec3_t mins, const vec3_t maxs, const float *color, int depthTest, int duration );
void        CG_DebugCircleEx( const vec3_t dir, const vec3_t org, float radius, const float *color,
							  int depthTest, int duration );
void        CG_DebugArc( const vec3_t org, float radius, float startAngle, float endAngle,
						 const float *color, int depthTest, int duration );

//
// cg_effects.c
//
void        CG_RegisterImpactEffects( void );

//
// cg_ent.c
//
void        CG_Beam( centity_t *cent );
void        CG_AdjustPositionForMover( const vec3_t in, int moverNum, int fromTime, int toTime,
									   vec3_t out, vec3_t outDeltaAngles );
void        CG_AddCEntity( centity_t *cent );
void        CG_SetFrameInterpolation( void );
void        CG_AddPacketEntities( void );
void        CG_DObjUpdateInfo( DObj *obj );
void        CG_DObjSetLocalTagInternal( DObj *obj, const vec3_t origin, const vec3_t angles,
										int boneIndex );
qboolean    CG_DObjSetLocalTag( DObj *obj, int *partBits, const char *tagName,
								const vec3_t origin, const vec3_t angles );
qboolean    CG_DObjSetControlTagAngles( DObj *obj, int *partBits, const char *tagName,
										const vec3_t angles );
float      *CG_DObjGetLocalTagMatrix( DObj *obj, const char *tagName, centity_t *cent );
qboolean    CG_DObjGetWorldTagMatrix( DObj *obj, const char *tagName, centity_t *cent,
									  float *outMatrix );
qboolean    CG_DObjGetViewModelTagMatrix( DObj *obj, const char *tagName, float *outMatrix );
void        CG_CalcEntityLerpPositions( centity_t *cent );
void        CG_DoControllers( centity_t *cent, int *partBits );
void        CG_DObjCalcPose( centity_t *cent, DObj *obj, int *partBits );
void        CG_DObjCalcBone( DObj *obj, int boneIndex, centity_t *cent );
void        CG_DObjCalcBoneGeneric( int entityNum, int boneIndex );
void        CG_ProcessEntity( centity_t *cent );
void        CG_SaveEntity( centity_t *cent );
void        CG_LoadEntity( centity_t *cent );

//
// cg_actor.c
//
void        CG_Actor_DoControllers( centity_t *cent, int *partBits );
void        CG_Actor( centity_t *cent );
void        CG_ActorSpawner( centity_t *cent );
void        CG_Vehicle_DoControllers( centity_t *cent, int *partBits );
void        CG_Vehicle( centity_t *cent );

//
// cg_event.c
//
// predicted is qtrue for playerstate events, qfalse for entity events
void        CG_EntityEvent( centity_t *cent, int event, qboolean predicted );
void        CG_CheckEvents( centity_t *cent );
void        CG_CheckPreEvents( centity_t *cent );

//
// cg_hudelem.c
//
void        CG_DrawHudElems( void );

//
// cg_info.c
//
void        CG_DrawInformation( void );

//
// cg_localents.c
//
void            CG_InitLocalEntities( void );
void            CG_FreeLocalEntity( localEntity_t *le );
localEntity_t  *CG_AllocLocalEntity( void );
void            CG_AddLocalEntities( void );
extern int      localEntCount;

//
// cg_main.c
//
int         vmMain( int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5,
					int arg6, int arg7, int arg8, int arg9, int arg10, int arg11 );
void        CG_RegisterCvars( void );
void        CG_UpdateCvars( void );
int         CG_CrosshairPlayer( void );
void QDECL  CG_Printf( const char *msg, ... );
void QDECL  CG_Error( const char *msg, ... );
void        CG_GameMessage( const char *msg );
void        CG_BoldGameMessage( const char *msg );
void QDECL  Com_Error( int level, const char *error, ... );
void QDECL  Com_Printf( const char *msg, ... );
void QDECL  Com_DPrintf( const char *msg, ... );
const char *CG_Argv( int arg );
const char *CG_ConfigString( int index );
void        CG_StartAmbient( void );
void        CG_PlayClientSoundAliasByName( const char *name );
void        CG_PlayEntitySoundAliasByName( int entnum, const char *name );
// returns the sound's length in msec
int         CG_PlaySoundAliasByName( const char *name, int entnum, const vec3_t origin );
void        CG_ParseMenu( const char *menuFile, int loadMode );
qboolean    CG_Load_Menu( char **p, int loadMode );
void        CG_LoadMenus( const char *menuFile, int loadMode );
const char *CG_SafeTranslateString_Internal( const char *reference, const char *domain );
const char *CG_SafeTranslateString( const char *reference );
const char *CG_SafeTranslateHudElemString( int index );
void        CG_Init( void );
void        CG_Shutdown( void );
int         CG_GetKeyBinding( const char *command, const char **keyName, const char **binding );
char        *CG_GetMenuBuffer( const char *filename );
void        CG_ConfigStringModifiedInternal( int num );

//
// cg_marks.c
//
void        CG_InitMarkPolys( void );
void        CG_FreeMarkPoly( markPoly_t *le );
markPoly_t *CG_AllocMark( int expireTime );
void        CG_AddMarks( void );
void        CG_ImpactMark( qhandle_t markShader, const vec3_t origin, const vec3_t dir,
						   float orientation, float red, float green, float blue, float alpha,
						   qboolean alphaFade, float radius, qboolean temporary, int duration );

//
// cg_newDraw.c
//
int         BG_GetWeaponForInfo( const weaponFileInfo_t *weaponInfo );
void        CG_SetPrintString( int type, const char *p );
float       CG_GetValue( int ownerDraw, int type );
qboolean    CG_OwnerDrawVisible( int flags );
const char *CG_GetKillerText( void );
// cgDC.ownerDrawItem
void        CG_OwnerDraw( float x, float y, float w, float h, float text_x, float text_y,
						  int ownerDraw, int ownerDrawFlags, int align, float special,
						  int font, float scale, vec4_t color, qhandle_t shader, int textStyle );
void        CG_MouseEvent( int x, int y );
void        CG_EventHandling( int type );
void        CG_KeyEvent( int key, qboolean down );
void        CG_ShowResponseHead( void );
void        CG_RunMenuScript( char **args );

//
// cg_playerstate.c
//
void        CG_CheckAmmo( void );
void        CG_DamageFeedback( int yawByte, int pitchByte, int damage );
void        CG_Respawn( void );
void        CG_CheckPlayerstateEvents( playerState_t *ps, playerState_t *ops );
void        CG_TransitionPlayerState( playerState_t *ps, playerState_t *ops );

//
// cg_predict.c
//
void        CG_BuildSolidList( void );
void        CG_Trace( trace_t *result, const vec3_t start, const vec3_t mins, const vec3_t maxs,
                      const vec3_t end, int skipNumber, int mask );
void        CG_TraceCapsule( trace_t *result, const vec3_t start, const vec3_t mins,
                             const vec3_t maxs, const vec3_t end, int skipNumber, int mask );
int         CG_PointContents( const vec3_t point, int passEntityNum, int contentMask );
void        CG_PredictPlayerState( void );

//
// cg_scoreboard.c
//
qboolean    CG_DrawScoreboard( void );

//
// cg_servercmds.c
//
void        CG_ParseServerinfo( void );
void        CG_CloseScriptMenu( void );
void        CG_ExecuteNewServerCommands( int latestSequence );

//
// cg_shellshock.c
//
void        CG_PerturbCamera( void );
qboolean    CG_DrawShellShockSavedScreenBlend( shellshock_parms_t *parmsIn,
											 int startTime, int duration );
qboolean    CG_SaveShellShockCvars( const char *name );
int         CG_LoadShellShockCvars( const char *name );
void        CG_SetShellShockParmsFromCvars( shellshock_parms_t *parms );
void        CG_EndShellShockSound( void );
void        CG_EndShellShockMouse( void );
void        CG_EndShellShockCamera( void );
void        CG_EndShellShock( void );
void        CG_UpdateShellShockSound( shellshock_parms_t *parms, int msec, int duration );
void        CG_UpdateShellShockMouse( shellshock_parms_t *parms, int msec, int duration );
void        CG_UpdateShellShockCamera( shellshock_parms_t *parms, int msec, int duration );
void        CG_UpdateShellShock( int startTime, shellshock_parms_t *parms, int duration );
void        CG_UpdateShellShockSavedScreenBlend( shellshock_parms_t *parms, int startTime,
												 int duration );

//
// cg_snapshot.c
//
void        CG_ProcessSnapshots( void );

//
// cg_syscalls.c -- system traps
// These functions are how the cgame communicates with the main game system
//
int         PASSFLOAT( float x );

// print message on the local console
void trap_Print( const char *fmt );

// abort the game
void trap_Error( const char *fmt );

void trap_GameMessage( const char *msg, int width );
void trap_BoldGameMessage( const char *msg, int width );
void trap_Subtitle( const char *msg, int duration, int channel );

// milliseconds should only be used for performance tuning, never
// for anything game related.  Get time from the CG_DrawActiveFrame parameter
int trap_Milliseconds( void );

// console variable interaction
void trap_Cvar_Register( vmCvar_t *cvar, const char *var_name, const char *value, int flags );
void trap_Cvar_Update( vmCvar_t *cvar );
void trap_Cvar_Set( const char *var_name, const char *value );
void trap_Cvar_SetVar( vmCvar_t *cvar, const char *var_name );
void trap_Cvar_VariableStringBuffer( const char *var_name, char *buffer, int bufsize );

// ServerCommand and ConsoleCommand parameter access
int trap_Argc( void );
void trap_Argv( int n, char *buffer, int bufferLength );
void trap_Args( char *buffer, int bufferLength );

// filesystem access
// returns length of file
int trap_FS_FOpenFile( const char *qpath, fileHandle_t *f, fsMode_t mode );
void trap_FS_Read( void *buffer, int len, fileHandle_t f );
void trap_FS_Write( const void *buffer, int len, fileHandle_t f );
void trap_FS_FCloseFile( fileHandle_t f );
int trap_FS_GetFileList( const char *path, const char *extension, char *listbuf, int bufsize );

int trap_Com_SaveCvarsToBuffer( const char **cvars, int numCvars, char *buffer, int size );
int trap_Com_LoadCvarsFromBuffer( const char **cvars, int numCvars, char *buffer, const char *text );

// add commands to the local console as if they were typed in
// for map changing, etc.  The command is not executed immediately,
// but will be executed in order the next time console commands
// are processed
void trap_SendConsoleCommand( const char *text );

// register a command name so the console can perform command completion.
// FIXME: replace this with a normal console command "defineCommand"?
void trap_AddCommand( const char *cmdName );

// send a string to the server over the network
void trap_SendClientCommand( const char *s );

// force a screen update, only used during gamestate load
void trap_UpdateScreen( void );

void trap_DrawNotifyLines( int x, int yStart, float alpha, int orientation );
void trap_DrawBoldMessages( int x, int yStart, float alpha, int orientation );
void trap_DrawMiniConsole( int x, int yStart, float alpha );
void trap_DrawSubtitles( int x, int yStart, float alpha, int orientation );

// model collision
void trap_CM_LoadMap( const char *mapname );
int trap_CM_NumInlineModels( void );
int trap_CM_InlineModel( int index );  // 0 = world, 1+ = bmodels
int trap_CM_TempBoxModel( const vec3_t mins, const vec3_t maxs, int contents );
int trap_CM_TempCapsuleModel( const vec3_t mins, const vec3_t maxs, int contents );
int trap_CM_PointContents( const vec3_t p, clipHandle_t model );
int trap_CM_TransformedPointContents( const vec3_t p, clipHandle_t model, const vec3_t origin, const vec3_t angles );
void trap_CM_BoxTrace( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask );
void trap_CM_TransformedBoxTrace( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask, const vec3_t origin, const vec3_t angles );
void trap_CM_CapsuleTrace( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask );
void trap_CM_TransformedCapsuleTrace( trace_t *results, const vec3_t start, const vec3_t end, const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask, const vec3_t origin, const vec3_t angles );

// Returns the projection of a polygon onto the solid brushes in the world
int trap_R_MarkFragments( int numPoints, const vec3_t *points, const vec3_t projection,
						  const vec3_t normal, float radius, int maxPoints, polyVert_t *pointBuffer,
						  int maxFragments, markFragment_t *fragmentBuffer, qhandle_t markShader );

void trap_R_LoadWorldMap( const char *mapname );
void trap_R_FinishLoadingModels( void );
void trap_R_SetIgnorePrecacheErrors( int ignore );

// all media should be registered during level startup to prevent
// hitches during gameplay
qhandle_t trap_R_RegisterModel( const char *name, int arg2 ); // returns rgb axis if not found
int trap_R_GetShaderFromModel( int modelHandle, int surfaceIndex );
XModel *trap_R_GetXModelByHandle( qhandle_t hModel );
qhandle_t trap_R_RegisterShader( const char *name, int arg2 ); // returns all white if not found
qhandle_t trap_R_RegisterShaderNoMip( const char *name, int arg2 );  // returns all white if not found

int trap_R_RegisterFont( const char *name, int pointSize, int font, int imageTrack );
int trap_R_Text_Width( const char *text, int font, float scale, int limit );
int trap_R_Text_Height( int font, float scale );
void trap_R_Text_Paint( float x, float y, int font, float scale, const float *color,
						const char *text, float adjust, int limit, int style );
void trap_R_Text_PaintWithCursor( float x, float y, int font, float scale, const float *color,
								  const char *text, int cursorPos, char cursor, int limit,
								  int style );

const char *trap_SE_TranslateReference( const char *reference );
const char *trap_SE_LocalizeMessage( const char *msg, const char *reference );
int trap_SE_PrintStrlen( const char *text );
int trap_SE_ReadCharFromString( const unsigned char **text, int *advance );

// a scene is built up by calls to R_ClearScene and the various R_Add functions.
// Nothing is drawn until R_RenderScene is called.
void trap_R_ClearScene( void );
void trap_R_AddRefEntityToScene( const refEntity_t *re );

// polys are intended for simple wall marks, not really for doing
// significant construction
void trap_R_AddPolyToScene( qhandle_t hShader, int numVerts, const polyVert_t *verts );
void trap_R_AddPolysToScene( qhandle_t hShader, int numVerts, const polyVert_t *verts, int numPolys );
void trap_R_AddLightToScene( const vec3_t org, float intensity, float r, float g, float b );
void trap_R_AddCoronaToScene( const vec3_t org, float r, float g, float b, float scale, int id, int visible );
void trap_R_SetFog( int fogvar, int var1, int var2, float r, float g, float b, float density );
void trap_R_RenderScene( const refdef_t *fd );
void trap_R_SaveScreen( void );
void trap_R_BlendSavedScreen( int blend );
void trap_R_SetColor( const float *rgba ); // NULL = 1,1,1,1
void trap_R_DrawStretchPic( float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader );
void trap_R_DrawStretchPicGradient( float x, float y, float w, float h, float s1, float t1, float s2, float t2, int hShader, const float *gradientColor, int gradientType );
void trap_R_DrawStretchPicRotate( float x, float y, float w, float h, float s1, float t1, float s2, float t2, float angle, int hShader );
void trap_R_DrawQuadPic( const float *verts, const float *texCoords, int hShader );
void trap_R_ModelBounds( qhandle_t model, vec3_t mins, vec3_t maxs );
void trap_R_TrackStatistics( trStatistics_t *stats );
int trap_R_PickShader( const float *start, const float *dir, char *shaderName, char *surfaceNames, char *contentsNames, int size );

// The glconfig_t will not change during the life of a cgame.
// If it needs to change, the entire cgame will be restarted, because
// all the qhandle_t are then invalid.
void trap_GetGlconfig( glconfig_t *vidConfig );

// the gamestate should be grabbed at startup, and whenever a
// configstring changes

// cgame will poll each frame to see if a newer snapshot has arrived
// that it is interested in.  The time is returned seperately so that
// snapshot latency can be calculated.
void trap_GetCurrentSnapshotNumber( int *snapshotNumber, int *serverTime );

// a snapshot get can fail if the snapshot (or the entties it holds) is so
// old that it has fallen out of the client system queue
int trap_GetSnapshot( int snapshotNumber, snapshot_t *snapshot );

// retrieve a text command from the server stream
// the current snapshot will hold the number of the most recent command
// qfalse can be returned if the client system handled the command
// argc() / argv() can be used to examine the parameters of the command
int trap_GetServerCommand( int serverCommandNumber );

// returns the most recent command number that can be passed to GetUserCmd
// this will always be at least one higher than the number in the current
// snapshot, and it may be quite a few higher if it is a fast computer on
// a lagged connection
int trap_GetCurrentCmdNumber( void );

int trap_GetUserCmd( int cmdNumber, usercmd_t *ucmd );
void trap_SetUserCmdAimValues( float aim0, float aim1, float aim2, float aim3, float aim4 );
void trap_SetUserCmdInShellshock( int inShellshock );

// aids for VM testing
void trap_PrintInt( const char *s, int i );
void trap_PrintFloat( const char *s, float f );

int trap_MemoryRemaining( void );
int trap_Key_IsDown( int keynum );
int trap_Key_GetCatcher( void );
void trap_Key_SetCatcher( int catcher );
int trap_Key_GetKey( const char *binding );
int trap_PC_AddGlobalDefine( char *define );
int trap_PC_LoadSource( const char *filename );
int trap_PC_FreeSource( int handle );
int trap_PC_ReadToken( int handle, pc_token_t *pc_token );
int trap_PC_SourceFileAndLine( int handle, char *filename, int *line );
void trap_Com_LoadSoundAliases( const char *mapname );
const char *trap_Com_SoundAliasString( const char *alias );
const char *trap_Com_PickSoundAlias( const char *alias );
const char *trap_Com_GetSoundAlias( int index );
int trap_MSS_PlaySoundAlias( const char *alias, int entnum, const float *origin, int timeOffset );
void trap_MSS_PlayBlendedSoundAliases( const char *alias1, const char *alias2, float blend, int entnum, const float *origin, int timeOffset );
int trap_SurfaceTypeFromName( const char *name );
const char *trap_SurfaceTypeToName( int surfaceType );
int trap_RealTime( int *qtime );
void trap_SnapVector( float *v );
int trap_CIN_PlayCinematic( const char *arg0, int xpos, int ypos, int width, int height, int bits );
int trap_CIN_StopCinematic( int handle );
int trap_CIN_RunCinematic( int handle );
void trap_CIN_DrawCinematic( int handle );
void trap_CIN_SetExtents( int handle, int x, int y, int w, int h );
int trap_R_GetEntityToken( char *buffer, int bufferSize );
int trap_hunkUsed( void );
int trap_UI_LoadMenu( const char *menuname );
int trap_UI_Popup( const char *menuname );
void trap_UI_ClosePopup( const char *menuname );
void trap_XAnimPrecache( const char *animName );
XAnim *trap_XAnimCreateAnims( const char *name, int size );
void trap_XAnimCreate( XAnim *anims, unsigned short animIndex, const char *animName );
XAnimTree *trap_XAnimCreateTree( XAnim *anims );
void trap_XAnimBlend( XAnim *anims, int animIndex, const char *animName, unsigned short firstChild, unsigned short numChildren, unsigned short flags );
void trap_DObjFree( DObj *obj );
void trap_XAnimClearGoalWeight( XAnimTree *tree, int animIndex, float goalTime );
void trap_XAnimClearTreeGoalWeights( XAnimTree *tree, int animIndex, float goalWeight );
void trap_XAnimSetCompleteGoalWeightKnob( XAnimTree *tree, unsigned short animIndex, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
void trap_XAnimSetCompleteGoalWeightKnobAll( XAnimTree *tree, scr_anim_t anim, scr_anim_t rootAnim, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
void trap_XAnimSetGoalWeight( XAnimTree *tree, unsigned short animIndex, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
void trap_XAnimSetCompleteGoalWeight( XAnimTree *tree, scr_anim_t anim, float goalWeight, float goalTime, float rate, unsigned short notifyIndex, int notifyFlags );
void trap_XAnimSetAnimRate( XAnimTree *tree, scr_anim_t anim, float rate );
int trap_XAnimIsLooped( scr_anim_t anim );
int trap_XAnimIsLooping( XAnim *anims, int animIndex );
void trap_XAnimSetTime( XAnimTree *tree, int animIndex, float time );
float trap_XAnimGetTime( XAnimTree *tree, scr_anim_t anim );
float trap_XAnimGetWeight( XAnimTree *tree, scr_anim_t anim );
void trap_DObjInvalidateSkels( void );
void trap_DObjUpdateInfo( DObj *obj, float dtime );
int trap_DObjGetClientNotifyList( XAnimNotify_t **notifiesOut );
void trap_DObjCalcAnim( DObj *obj, const int *partBits );
void trap_DObjDisplayAnim( DObj *obj );
void trap_XAnimCalcDelta( XAnimTree *tree, unsigned short animIndex, float *deltaRot, float *deltaMove, int animIndexEnd );
void trap_XAnimCalcAbsDelta( XAnimTree *tree, int animIndex, float *deltaRot, float *deltaMove );
void trap_XAnimGetRelDelta( scr_anim_t anim, float *deltaRot, float *deltaMove,
							float startTime, float endTime );
void trap_XAnimGetAbsDelta( scr_anim_t anim, float *deltaRot, float *deltaMove, float time );
void *trap_DObjGetMatrixArray( DObj *obj );
// the matrix of one bone
#define DOBJ_BONEMATRIX( base, boneIndex )  ( (float *)( (byte *)( base ) + ( ( boneIndex ) << 6 ) ) )
DObjAnimMat *trap_DObjGetRotTransArray( DObj *obj );
int trap_DObjSetRotTransIndex( DObj *obj, const int *partBits, int boneIndex );
int trap_DObjSetControlRotTransIndex( DObj *obj, const int *partBits, int boneIndex );
const char *trap_XAnimGetAnimName( scr_anim_t anim );
DObj *trap_GetDObj( int handle );
void trap_DObjCreate( DObjModel *models, unsigned short modelCount, XAnimTree *tree, int handle );
void trap_SafeDObjFree( int handle, int localClientNum );
int trap_XAnimGetAnims( const int *p );
int trap_DObjCreateSkelForBone( DObj *obj, int boneIndex );
int trap_DObjCreateSkelForBones( DObj *obj, const int *partBits );
void trap_DObjGetHierarchyBits( DObj *obj, int boneIndex, int *partBits );
void trap_DObjCalcSkel( DObj *obj, const int *partBits );
int trap_DObjNumBones( DObj *obj );
int trap_DObjGetBoneIndex( DObj *obj, const char *tagName );
const char *trap_DObjGetBoneName( DObj *obj, int boneIndex );
XAnimTree *trap_DObjGetTree( DObj *obj );
int trap_XAnimIsPrimitive( scr_anim_t anim );
int trap_XAnimGetLength( XAnim *anims, unsigned short animIndex );
int trap_XAnimHasFinished( XAnimTree *tree, int animIndex );
int trap_XAnimGetAnimTreeSize( XAnim *anims );
void trap_XAnimCloneAnimTree( const XAnimTree *from, XAnimTree *to );
void trap_DObjDumpInfo( DObj *obj );
void trap_StatMon_Warning( int type, int duration, const char *material );
void trap_GetStatsArray( const statmonitor_t **statsOut, int *countOut );
void *trap_Z_MallocInternal( int size );
void trap_Z_FreeInternal( void *ptr );
void trap_AddDebugLine( const vec3_t start, const vec3_t end, const vec3_t color,
						int depthTest, int duration );
void *trap_GetWeaponInfoMemory( int size, int *pPrevOwner );
void trap_FreeWeaponInfoMemory( int slot );
void *trap_Hunk_AllocInternal( int size );  // 32-byte aligned
void *trap_Hunk_AllocLowInternal( int size );  // 32-byte aligned
void *trap_Hunk_AllocAlignInternal( int size, int alignment );
void *trap_Hunk_AllocLowAlignInternal( int size, int align );
int trap_GetNumScriptVars( void );
int trap_GetNumScriptThreads( void );
int trap_GetStringUsage( void );
void trap_MSS_SetListener( int clientNum, const vec3_t origin, vec3_t axis[3] );
void trap_MSS_UpdateLoopingSounds( void );
void trap_MSS_StopSounds( int flags );
void trap_MSS_PlayMusicAlias( const char *alias );
void trap_MSS_StopMusic( int fadeTime );
void trap_MSS_PlayAmbientAlias( const char *alias, int fadeTime );
void trap_MSS_FadeAllSounds( float volume, int fadeTime );
void trap_MSS_FadeSelectSounds( const float *channelVolumes, int fadeTime );
void trap_MSS_SetEnvironmentEffects( const char *roomType, float dryLevel, int fadeTime );
int trap_MSS_GetSoundOverlay( int mode, mssOverlay_t *channels, int maxChannels, int *cpuOut );
void trap_SetUserCmdValue( int userCmdValue, int holdableValue, float sensitivityScale );
void trap_Key_GetBindingBuf( int keynum, char *buf, int buflen );
void trap_Key_SetBinding( int keynum, const char *binding );
void trap_Key_KeynumToStringBuf( int keynum, char *buf, int buflen );
int trap_FX_RegisterEffect( const char *name );
int trap_FX_GetBoneIndex( int entityNum, const char *boneName );
void trap_FX_PlaySimpleEffect( const char *name, const vec3_t origin );
void trap_FX_PlayEffect( const char *name, const vec3_t origin, const vec3_t dir );
void trap_FX_PlaySimpleEffectID( int id, const vec3_t origin );
void trap_FX_PlayEffectID( int id, const vec3_t origin, const vec3_t dir );
void trap_FX_PlayEntityEffectID( int id, const vec3_t origin, vec3_t axis[3], const int *boltInfo );
void trap_FX_AddScheduledEffects( void );
int trap_FX_InitSystem( void );
int trap_FX_FreeSystem( void );
int trap_FX_FreeActive( void );
void trap_FX_AdjustTime( int time );
void trap_FX_AdjustCamera( const refdef_t *refdef );
void trap_CapTurnRate( float maxPitchSpeed, float maxYawSpeed );

//
// cg_view.c
//
void        CG_FxSetTestPosition( void );
void        CG_FxRestart( void );
void        CG_FxTest( void );
float       CG_CalcVerticalBob( float bobCycle, float speed, float bobMax );
float       CG_CalcHorizontalBob( float bobCycle, float speed, float bobMax );
void        CG_DrawActiveFrame( int serverTime, int stereoView, int demoPlayback,
								int cubemapShot, int cubemapSize, int animFrametime );

//
// cg_weapons.c
//
void        CG_RegisterWeapon( int weaponNum );
void        CG_UpdateHandViewmodels( const char *handModel );
void        CG_SaveViewModelAnimTrees( void );
void        CG_LoadViewModelAnimTrees( void );
void        CG_SaveWeaponInfo( void );
void        CG_LoadWeaponInfo( void );
void        CG_FreeWeapons( void );
void        CG_RegisterItemVisuals( int itemNum );
void        CG_RegisterItems( void );
void        CG_AddPlayerWeapon( refEntity_t *parent, playerState_t *ps, centity_t *cent,
								int drawGun );
void        CG_AddViewWeapon( playerState_t *ps );
void        CG_DrawWeaponSelect( void );
void        CG_AltWeapon_f( void );
void        CG_NextWeapon_f( void );
void        CG_PrevWeapon_f( void );
void        CG_Weapon_f( void );
void        CG_WeaponSlot_f( void );
void        CG_CycleWeap( qboolean next, qboolean checkAmmo );
void        BG_SelectWeaponIndex( int weapon );
void        CG_OutOfAmmoChange( void );
void        CG_RailTrail( int type, const vec3_t end, const vec3_t start );
void        CG_FireWeapon( centity_t *cent, entityState_t *es, int event, int tagIndex );
void        CG_EjectWeaponBrass( entityState_t *es, int event );
void        CG_SpawnTracer( const vec3_t start, const vec3_t end );
void        CG_DrawTracer( const vec3_t start, const vec3_t end );
void        CG_BulletHitEvent( int entityNum, const vec3_t origin, int surfaceType, int event,
							   const vec3_t dir, const vec3_t dir2 );
void        CG_BulletHitClientEvent( int entityNum, const vec3_t origin, int surfaceType,
									 int event );

// single player traps
void trap_FS_CopyFile( const char *from, const char *to );
int trap_SaveWrite( const void *buffer, int len );
int trap_LoadRead( void *buffer, int len );
void trap_R_SetCullDist( float dist );
const char *trap_GetConfigString( int index );
void trap_XAnimClearTree( XAnimTree *tree );
void trap_XAnimClearChildGoalWeights( XAnimTree *tree, int animIndex, float goalTime );
int trap_XAnimLoadAnimTree( XAnimTree *tree );
int trap_XAnimSaveAnimTree( XAnimTree *tree );
void trap_DObjCreateBuf( DObjModel *models, unsigned short numModels, XAnimTree *tree, void *buf );
int trap_DObjGetAllocSkelSize( DObj *obj );
int trap_XModelGetBasePose( XModel *model, int boneIndex, void *out );
int trap_DObjGetBoneInfo( DObj *obj, void *info );
qboolean trap_loadCamera( int camNum, const char *name );
void trap_startCamera( int camNum, int time );
void trap_stopCamera( int camNum );
qboolean trap_getCameraInfo( int camNum, int time, float *origin, float *angles, float *fov );
actor_prone_info_t *trap_GetActorProneInfo( int entityNum );
int trap_GetActorFriendlyIndex( int entityNum );
int trap_GetServerSnapTime( void );
int trap_Path_NextNodeOfType( int node, int type );
void trap_Path_NodePosition( int node, vec3_t out );
void trap_Path_NodeAngles( int node, vec3_t out );
void trap_FX_PlayEntityEffect( const char *name, const vec3_t origin, vec3_t axis[3], const int *boltInfo );
int trap_Reserved1( int arg );
int trap_Reserved2( int arg );
int trap_Reserved3( int arg );
int trap_Reserved4( int arg );
int trap_GetTankIndex( int entityNum );
entityState_t *trap_GetEntityState( int entityNum );
void trap_Cmd_ExecuteText( int exec_when, const char *text );
void trap_SetViewAngles( const vec3_t angles );
void trap_SV_SmoothFrame( void );

#endif  // __CG_LOCAL_H__
