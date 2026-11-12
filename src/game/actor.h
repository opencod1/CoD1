// actor.h -- the AI characters: state machine, senses, movement and the
// script interface

#ifndef __ACTOR_H__
#define __ACTOR_H__

#include "pathnode.h"
#include "sentient.h"

#define MAX_ACTORS                  32
#define MAX_AI_STATE_LEVEL          6
#define MAX_AI_STATE_TRANSITIONS    13
#define MAX_SUPPRESSION_LINES       4
#define MAX_MOVE_HISTORY            10
#define MAX_POTENTIAL_NODES         10

// the behavior states; each has a row in AIFuncTable
typedef enum ai_state_e {
	AIS_INVALID,
	AIS_COVER,
	AIS_EXPOSED,
	AIS_TURRET,
	AIS_NONCOMBAT,
	AIS_GRENADE,
	AIS_DEATH,
	AIS_PAIN,
	AIS_CRITICAL_SECTION,
	AIS_SCRIPTEDANIM,
	AIS_CUSTOMANIM,
	AIS_NEGOTIATION,

	AIS_COUNT
} ai_state_t;

// a queued change of the state stack
typedef enum ai_transition_e {
	AIS_TRANSITION_NONE,
	AIS_TRANSITION_SET,     // replace the top state
	AIS_TRANSITION_PUSH,
	AIS_TRANSITION_POP
} ai_transition_t;

typedef struct ai_transition_cmd_s {
	ai_transition_t eTransition;
	ai_state_t eState;
} ai_transition_cmd_t;

// how the animscript's animation moves the actor; "animmode" sets the script's own
typedef enum ai_animmode_e {
	AI_ANIM_UNKNOWN,                        // "none"
	AI_ANIM_MOVE_CODE,                      // the code moves along the path
	AI_ANIM_USE_POS_DELTAS,
	AI_ANIM_USE_ANGLE_DELTAS,               // "angle deltas"
	AI_ANIM_USE_BOTH_DELTAS,                // "gravity"
	AI_ANIM_USE_BOTH_DELTAS_NOCLIP,
	AI_ANIM_USE_BOTH_DELTAS_NOGRAVITY,      // "nogravity"
	AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS,
	AI_ANIM_NOPHYSICS                       // "nophysics"
} ai_animmode_t;

// "traverseMode"
typedef enum ai_traverse_mode_e {
	AI_TRAVERSE_INVALID,
	AI_TRAVERSE_GRAVITY,
	AI_TRAVERSE_NOGRAVITY,
	AI_TRAVERSE_NOCLIP
} ai_traverse_mode_t;

struct actor_s;

// a state's handlers: Start / Resume return the state to switch to instead,
// AIS_INVALID to stay; Think returns nonzero to think again (the state changed);
// NodeClaimRevoked returns nonzero once a state handled the lost node
typedef struct ai_funcs_s {
	ai_state_t ( __fastcall *pfnStart )( struct actor_s *self, ai_state_t ePrevState );
	void ( __fastcall *pfnFinish )( struct actor_s *self, ai_state_t eNextState );
	void ( __fastcall *pfnSuspend )( struct actor_s *self, ai_state_t eNextState );
	ai_state_t ( __fastcall *pfnResume )( struct actor_s *self, ai_state_t ePrevState );
	int ( __fastcall *pfnThink )( struct actor_s *self );
	void ( __fastcall *pfnInterruptPoint )( struct actor_s *self );
	void ( __fastcall *pfnTouch )( struct actor_s *self, gentity_t *pOther );
	void ( __fastcall *pfnPain )( struct actor_s *self, gentity_t *pAttacker, int iDamage, const float *vPoint,
								  int iMod, const float *vDir, int hitLoc );
	int ( __fastcall *pfnNodeClaimRevoked )( struct actor_s *self );
} ai_funcs_t;

// the actor's own movement physics (AIPhys_*)
typedef struct actor_physics_s {
	vec3_t vOrigin;
	vec3_t vVelocity;
	short groundEntNum;
	short reserved1;
	int iFootstepTime;              // msec walked since the last footstep event
	qboolean bHasGroundPlane;       // the ground normal is walkable
	float groundplaneSlope;         // the ground normal's z
	int iSurfaceType;
	vec3_t vWishDelta;
	int bIsAlive;                   // footstep sounds
	int iEntNum;
	int ePhysicsType;               // 3 noclip, 4 no gravity
	float fGravity;                 // g_gravity, set each move
	int iMsec;
	vec3_t vMins;
	vec3_t vMaxs;
	int iTraceMask;
	int iFoliageSoundTime;          // level.time of the last foliage sound
	int iNumTouch;
	int iTouchEnts[32];
	int iHitEntnum;
	float vHitOrigin[2];            // where the move was blocked
	float vHitNormal[2];
	byte bHitStartSolid;            // the hit was a start solid trace: no normal
	byte bStuck;
	byte reserved2;
	byte reserved3;
} actor_physics_t;

// ai_orient_t eMode
typedef enum ai_orient_mode_e {
	AI_ORIENT_INVALID,      // "face default": the code's own
	AI_ORIENT_DONT_CHANGE,
	AI_ORIENT_TO_MOTION,
	AI_ORIENT_TO_ENEMY,
	AI_ORIENT_TO_ENEMY_OR_MOTION,
	AI_ORIENT_TO_GOAL
} ai_orient_mode_t;

// how the actor turns; "orientMode" sets the script's own
typedef struct ai_orient_s {
	int eMode;
	float fDesiredLookPitch;
	float fDesiredLookYaw;
	float fDesiredBodyYaw;
	float fYawOffset;               // "face enemy with offset"
} ai_orient_t;

// a bone position and direction, worked out once a frame
typedef struct ai_cached_info_s {
	int iUpdateTime;
	vec3_t vPos;
	vec3_t vDir;
} ai_cached_info_t;

// a cached visibility test
typedef struct vis_cache_s {
	byte bVisible;                  // fVisibility reached the actor's visibilitythreshold
	float fVisibility;              // 0 hidden .. 1 in plain sight
	int iLastUpdateTime;
	int iLastVisTime;
	int iTraceHit;                  // the sight trace's hit state, kept between tests
} vis_cache_t;

// what an actor knows about a sentient
typedef struct sentient_info_s {
	vis_cache_t VisCache;
	int iLastAttackTime;            // level.time of its last attack on the actor
	int iLastKnownPosTime;          // 0 once forgotten
	int iUnattackableTime;          // Actor_FlagEnemyUnattackable; cleared when seen
	vec3_t vLastKnownPos;
	pathnode_t *pLastKnownNode;
	int bLastKnownNodeValid;
	vec3_t vLastKnownFrom;          // where the actor was then
} sentient_info_t;

// a line of fire that suppresses the actor
typedef struct ai_suppression_s {
	int iTime;
	sentient_t *pSuppressor;
	float clipPlane[3];             // 2D normal and distance
	int movementOnly;
} ai_suppression_t;

typedef struct actor_s {
	gentity_t *ent;
	sentient_t *sentient;
	ai_state_t eState[MAX_AI_STATE_LEVEL]; // the state stack
	int stateLevel;                        // top of eState
	int iStateTime;                        // level.time the bottom state started
	int eSubState;                         // the state's own step: 1xx cover, 2xx exposed, 6xx grenade
	int iSubStateTime;                     // the sub-state starts; cleared once its first think ran
	int iCoverCheckTime;                   // the cover node and attack script were last checked
	int iSubStateHoldTime;                 // no new sub-state is decided before this
	ai_transition_cmd_t StateTransitions[MAX_AI_STATE_TRANSITIONS]; // queued for Actor_ThinkStateTransitions
	int transitionCount;
	ai_state_t eSimulatedState[MAX_AI_STATE_LEVEL]; // the stack once the queued transitions run
	int simulatedStateLevel;
	int iPainTime;
	int iCriticalSectionTime;              // level.time the critical section began
	unsigned short criticalSectionName;    // enterCriticalSection( name )
	byte reserved1[2];
	qboolean allowDeath;
	qboolean delayedDeath;                 // killed once the scripted anim / negotiation ends
	float accuracy;
	float accuracyStationaryMod;
	int missCount;                         // shots at the enemy since the last hit
	int reserved2;
	float fLastAccuracy;                   // the last shot's chance to hit
	int iLastShotTime;                     // one shot or melee per frame
	unsigned short properName;             // "name"
	unsigned short weaponName;             // "weapon"
	int iTraceCount;                       // sight traces run
	float fLookPitch;
	float fLookYaw;
	vec3_t vLookForward;
	vec3_t vLookRight;
	vec3_t vLookUp;
	ai_orient_t CodeOrient;                // how the state wants the actor to turn
	ai_orient_t ScriptOrient;              // "orientMode"; cleared by an animscript restart
	float fDesiredBodyYaw;                 // "desiredangle"
	int reserved3;
	int reserved4;
	scr_anim_t aimAnims[6];                // "setAimAnims": down, level, up, then three more
	scr_anim_t animProneLow;               // "setProneAnimNodes"
	scr_anim_t animProneLevel;
	scr_anim_t animProneHigh;
	unsigned short anim_pose;
	byte reserved5[2];
	float fInvProneAnimLowPitch;           // 1 / the down angle of "setProneAnimNodes"
	float fInvProneAnimHighPitch;
	float fProneLastDiff;                  // the pitch the prone anims were last blended for
	qboolean bProneOK;
	actor_prone_info_t ProneInfo;
	ai_cached_info_t eyeInfo;              // the head bone, Actor_UpdateEyeInformation
	ai_cached_info_t muzzleInfo;           // tag_flash, Actor_GetMuzzleInfo
	qboolean bDoLookAt;                    // "setlookat" until "stoplookat"
	vec3_t vLookAtPos;
	float fLookAtTurnAngle;                // the head's yaw off the body
	float fLookAtTurnSpeed;
	float fLookAtTurnAccel;
	qboolean bLookAtSetup;                 // "setlookatanimnodes" gave the anims
	float fLookAtAnimYawLimit;
	float fLookAtYawLimit;
	scr_anim_t animLookAtStraight;
	scr_anim_t animLookAtLeft;
	scr_anim_t animLookAtRight;
	int iLookAtBlendEndTime;               // the yaw limits blend to new values until this time
	float fLookAtAnimBlendRate;
	float fLookAtLimitBlendRate;
	int damageTaken;
	int damageYaw;
	vec3_t damageDir;
	unsigned short damageLocation;
	byte reserved6[2];
	int eAllowedStances;                   // "allowedStances": 1 stand, 2 crouch, 4 prone
	unsigned short animScriptThread;       // the running animscript's thread
	byte reserved7[2];
	scr_animscript_t *pAnimScriptFunc;     // the running animscript
	scr_animscript_t *pDesiredAnimScriptFunc; // asked for this think (Actor_Anim*)
	scr_animscript_t AnimScriptSpecific;   // the animcustom script
	ai_traverse_mode_t eTraverseMode;
	byte bForceAnimScriptRestart;          // restart even if the script didn't change
	byte reserved8[3];
	scr_animscript_t *pLastAnimScriptFunc; // last think's pDesiredAnimScriptFunc
	ai_animmode_t eLastAnimMode;           // last think's eDesiredAnimMode
	ai_animmode_t eAnimMode;
	ai_animmode_t eDesiredAnimMode;
	ai_animmode_t eScriptSetAnimMode;      // "animMode"
	byte bUseGoalWeight;                   // the anim deltas follow the goal weights
	byte bDesiredUseGoalWeight;
	byte reserved9[2];
	actor_physics_t Physics;
	path_t Path;
	float fPathEndRadius;                  // Actor_SetPathEndRadius: how close the path's end must be reached
	float fPathEndRadiusSqrd;
	float walkdist;
	path_trim_t TrimInfo;                  // Actor_BeginTrimPath / Actor_TrimPathToAttack
	int followMin;
	int followMax;
	float interval;
	float personalSpace;
	int iTeamMoveWaitTime;                 // no new path to the goal before this
	int iTeamMoveDodgeTime;                // other sentients are dodged until this
	struct actor_s *pPileUpActor;          // head of the pile-up the actor waits in
	gentity_t *pPileUpEnt;
	int iMoveCheckTime;
	int reserved10;
	qboolean dontAvoidPlayer;
	short chainFallback;
	byte goalRadiusOnly;
	byte bAtGoal;                          // Actor_IsAtGoal at the last notify
	pathnode_t *pStandingNode;             // "getStandingNode"
	float bravery;
	qboolean pacifist;
	int iPacifistWait;                     // msec
	pathnode_t *pPotentialNodes[MAX_POTENTIAL_NODES]; // Actor_GetPotentialNodeList, best last
	int iPotentialNodeCount;
	int iPotentialNodeTime;                // the list was last searched
	scr_animscript_t *pAttackScriptFunc;   // Actor_Cover_PickAttackScript's pick
	float fVisibilityThreshold;
	float fovDot;                          // "fovcosine"
	float fMaxSightDistSqrd;
	int iDefaultSightLatency;
	vis_cache_t GoalVisCache;              // the goal entity
	sentient_info_t sentientInfo[MAX_SENTIENTS]; // what the actor knows of each sentient
	sentient_t *pFavoriteEnemy;
	ai_suppression_t Suppressant[MAX_SUPPRESSION_LINES];
	int iSuppressionWait;                  // msec
	float grenadeAwareness;
	gentity_t *pGrenade;
	int iGrenadeWeaponIndex;               // "grenadeweapon"
	unsigned short GrenadeTossMethod;      // "min energy" / "min time" / "max time"
	byte reserved11[2];
	qboolean bGrenadeTossValid;            // checkGrenadeThrow / a grenade return found a toss
	int iGrenadeAmmo;
	vec3_t vGrenadeTossPos;                // the hand position the toss starts from
	vec3_t vGrenadeTossOffset;             // checkGrenadeThrow's hand offset
	vec3_t vGrenadeTossVel;
	vec3_t vCoverOrigin;                   // the point cover is picked against
	float fCoverSafeDistSqrd;              // Actor_Cover_FindCoverFromPoint's minimum distance
	int iUseTime;                          // level.time it was allocated; < 0 once freed, -1 never used
	gentity_t *pTurret;
	scr_anim_t turretAnim;                 // "setturretanim": the anim with the turret yaw blends
	byte useable;
	byte reserved12[3];
	qboolean bDropWeapon;
	qboolean bDrawOnCompass;
	int iHintString;
	unsigned short scriptState;
	unsigned short lastScriptState;
	unsigned short stateChangeReason;
	byte reserved13[2];
	gentity_t *pCloseEnt;                  // an entity the actor is touching and working its way around
	int moveHistoryIndex;
	float moveHistory[MAX_MOVE_HISTORY][2];
	const char *pszDebugInfo;              // the state name the debug display shows
} actor_t;

// a state moves on to its next step
__inline void Actor_SetSubState( actor_t *self, int eSubState ) {
	self->eSubState = eSubState;
	self->iSubStateTime = level.time + 50;
	self->iSubStateHoldTime = level.time + 550;
}

extern const ai_funcs_t AIFuncTable[AIS_COUNT];

// which goal radius Actor_IsAtGoal checks
typedef enum goalRadiusCheck {
	GOAL_RADIUS_PATH_END,       // close enough to stop: the path end radius
	GOAL_RADIUS_FULL            // anywhere in the goal radius
} goalRadiusCheck;

// what an actor collides with; a corpse uses MASK_ACTORSOLID
#define CONTENTS_ACTOR              0x00004000
#define MASK_ACTOR                  ( MASK_ACTORSOLID | CONTENTS_BODY )

// ent->flags of an actor sidestepping the entity in its way (Actor_PhysicsAndDodge)
#define FL_DODGE_LEFT               0x00000004
#define FL_DODGE_RIGHT              0x00000008

//
// actor.cpp
//
void        __stdcall VisCache_Update( vis_cache_t *pCache, qboolean bVisible, float fVisibility );
void        VisCache_Flush( vis_cache_t *pCache );
void        VisCache_Copy( vis_cache_t *pCacheOut, const vis_cache_t *pCacheIn );
void        SentientInfo_Copy( sentient_info_t *pTo, const sentient_info_t *pFrom );
qboolean    Actor_droptofloor( gentity_t *ent );
void        Actor_FinishSpawning( actor_t *self );
actor_t     *Actor_Alloc( void );
void        ActorCorpse_Free( gentity_t *self );
void        Actor_Free( actor_t *actor );
void        Actor_FreeExpendable( void );
void        G_InitActors( void );
int         G_GetActorIndex( actor_t *actor );
int         G_GetActorCorpseIndex( gentity_t *ent );
void        Actor_GetCorpseAngles( int iEntNum, int iClipMask, const vec3_t vOrigin, float fYaw, float *pfPitch,
								   float *pfRoll, float *pfHeight );
void        Actor_OrientCorpseToGround( gentity_t *self, qboolean bLerp );
void        Actor_SetDefaultState( actor_t *actor );
void        Actor_SetDefaults( actor_t *actor );
void        Actor_FinishSpawningAll( void );
void        Actor_DissociateSentient( actor_t *self, sentient_t *other, team_t eOtherTeam );
void        Actor_DissociateEntity( actor_t *self, gentity_t *ent );
actor_t     *Actor_FirstActor( int iTeamFlags );
actor_t     *Actor_NextActor( actor_t *pPrevActor, int iTeamFlags );
void        Actor_NodeClaimRevoked( actor_t *self );
void        __stdcall Actor_PreThink( actor_t *self, qboolean bThreat );
void        Actor_PostThink( actor_t *self );
qboolean    Actor_StateTransitionPending( actor_t *self, ai_state_t eState );
qboolean    Actor_IsStateOnStack( actor_t *self, ai_state_t eState );
void        Actor_SetState( actor_t *self, ai_state_t eState );
qboolean    Actor_PushState( actor_t *self, ai_state_t eState );
void        Actor_PopState( actor_t *self );
void        __stdcall Actor_ForceState( actor_t *self, ai_state_t eState );
qboolean    SP_actor( gentity_t *self );
XAnimTree   *G_GetActorAnimTree( actor_t *actor );
XAnimTree   *G_GetActorCorpseAnimTree( gentity_t *ent );
void        Actor_Think( gentity_t *self );
void        Actor_CorpseThink( gentity_t *self );
void        Actor_InterruptPoint( actor_t *self );
void        Actor_Touch( gentity_t *self, gentity_t *other, int bTouched );
int         Actor_CheckArmor( actor_t *self, int iDamage, int dflags );
void        Actor_Pain( gentity_t *self, gentity_t *attacker, int iDamage, const float *vPoint,
						int iMod, const float *vDir, int hitLoc );
void        Actor_Die( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage,
					   int mod, int iWeapon, const float *vDir, int hitLoc );
void        Actor_EntInfo( gentity_t *self );
void        Actor_GetEyePosition( actor_t *self, vec3_t vEyePosOut );
void        Actor_GetEyeDirection( actor_t *self, vec3_t vEyeDirOut );
void        __stdcall Actor_GetEyeOffset( actor_t *self, vec3_t vEyeOffsetOut );
void        Actor_UpdateAnglesAndDelta( actor_t *self );
void        Actor_DoMove( actor_t *self );
qboolean    __stdcall Actor_GetMuzzleInfo( actor_t *self, vec3_t vOriginOut, vec3_t vForwardOut );
void        Actor_UpdateEyeInformation( actor_t *self );
void        __stdcall Actor_FaceVector( ai_orient_t *pOrient, const vec3_t vDir, float fYawOffset );
int         __stdcall Actor_GetTeamMoveStatus( actor_t *self, qboolean bUseInterval );
qboolean    Actor_NodeSatisfiesGoal( actor_t *self, const pathnode_t *node );
qboolean    __fastcall Actor_UnclaimedNode( actor_t *self, const pathnode_t *node );
void        __stdcall Actor_GetPotentialNodeList( actor_t *self, int typeFlags, const vec3_t vOrigin, float fMaxDist,
										float fMaxHeight,
										qboolean ( __fastcall *pfnFilter )( actor_t *self, const pathnode_t *node ),
										float ( __fastcall *pfnMetric )( actor_t *self, const pathnode_t *node ) );
qboolean    __stdcall Actor_FindPathToNode( actor_t *self, pathnode_t *pNode, float fWithinDist, qboolean bSuppressable,
								  qboolean bAllowNegotiationLinks );
void        __stdcall Actor_FindPathToSentient( actor_t *self, sentient_t *pGoalSentient, float fWithinDist,
									  qboolean bSuppressable, qboolean bAllowNegotiationLinks );
void        __stdcall Actor_FindPathNear( actor_t *self, const vec3_t vGoalPos, float fGoalRadiusSqrd, qboolean bSuppressable,
								qboolean bAllowNegotiationLinks );
void        __stdcall Actor_FindPathInGoal( actor_t *self, const vec3_t vGoalPos, float fWithinDist, qboolean bSuppressable,
								  qboolean bAllowNegotiationLinks );
void        __stdcall Actor_FindPathInGoalNear( actor_t *self, const vec3_t vGoalPos, float fGoalRadiusSqrd,
									  qboolean bSuppressable, qboolean bAllowNegotiationLinks );
void        Actor_CopyPath( actor_t *self, path_t *pPathOut );
void        Actor_SetPath( actor_t *self, const path_t *pPath );
void        __stdcall Actor_FindPath( actor_t *self, const vec3_t vGoalPos, float fWithinDist, qboolean bSuppressable,
							qboolean bAllowNegotiationLinks );
void        __stdcall Actor_FindPathToGoal( actor_t *self, float fWithinDist, qboolean bSuppressable,
								  qboolean bAllowNegotiationLinks );
void        __stdcall Actor_FindPathAway( actor_t *self, const vec3_t vBadPos, float fMinSafeDist, qboolean bSuppressable,
								qboolean bAllowNegotiationLinks );
void        __stdcall Actor_SetPathEndRadius( actor_t *self, float fRadius );
qboolean    __stdcall Actor_PointSatisfiesGoal( actor_t *self, const vec3_t vPoint, float fGoalRadiusSqrd );
void        Actor_UpdateLastKnownPos( actor_t *self, sentient_t *other );
void        Actor_InitMove( actor_t *self );
void        Actor_GetAnimDeltas( actor_t *self, float *rotation, vec3_t translation );
void        Actor_UpdateProneInformation( actor_t *self, qboolean bDoProneCheck );
void        actor_controller( gentity_t *self, int *partBits );
qboolean    Actor_IsAtGoal( actor_t *self, goalRadiusCheck eCheck );
qboolean    Actor_ExistsPathToGoal( actor_t *self, const vec3_t vGoalPos );
void        Actor_GetFinalPathGoal( actor_t *self, vec3_t vGoalOut );
qboolean    Actor_BeginTrimPath( actor_t *self );
qboolean    Actor_TrimPathToAttack( actor_t *self );
void        Actor_ClipPathToGoal( actor_t *self );
void        __stdcall Actor_MoveAlongPathWithTeam( actor_t *self, qboolean bRun, qboolean bUseInterval );
qboolean    __stdcall Actor_PathEncroachesPoint2D( actor_t *self, const vec3_t vPoint, float fRadiusSqrd );
void        __stdcall Actor_SetDesiredBodyAngle( ai_orient_t *pOrient, float fAngle );
void        Actor_InitPath( actor_t *self );
void        Actor_ClearPath( actor_t *self );
qboolean    Actor_HasPath( actor_t *self );
void        Actor_BadPlacesChanged( void );
void        Actor_UpdateOriginAndAngles( actor_t *self );
void        Actor_PredictOriginAndAngles( actor_t *self );
void        Actor_PredictAnim( actor_t *self );
void        Actor_StealClaimNode( sentient_t *self, sentient_t *other );
qboolean    Actor_AtClaimNode( actor_t *self );
void        Actor_CheckCollisions( actor_t *self );
void        __stdcall Actor_SetDesiredLookAngles( ai_orient_t *pOrient, float fPitch, float fYaw );
void        __stdcall Actor_SetDesiredAngles( ai_orient_t *pOrient, float fPitch, float fYaw );
void        __stdcall Actor_SetLookAngles( actor_t *self, float fPitch, float fYaw );
void        __stdcall Actor_SetBodyAngle( actor_t *self, float fAngle );
void        __stdcall Actor_ChangeAngles( actor_t *self, float fPitch, float fYaw );
void        Actor_UpdateLookAngles( actor_t *self );
void        Actor_UpdateBodyAngle( actor_t *self );
void        Actor_ClearMoveHistory( actor_t *self );
void        Actor_GetMoveHistoryAverage( actor_t *self, float *vDirOut );
void        __stdcall Actor_AddMoveHistory( actor_t *self, float fMoveDist );
void        Actor_AddStationaryMoveHistory( actor_t *self );
void        Actor_DecideOrientation( actor_t *self );
void        Actor_SetOrientMode( actor_t *self, ai_orient_mode_t eMode );
int         G_GetActorFriendlyIndex( int entnum );
int         G_GetClientActorFriendlyIndex( int entnum );
gentity_t   *G_GetFriendlyIndexActor( int index );
int         G_GetNonPVSFriendlyInfo( const vec3_t origin, int lastEntNum );

extern const float actorEyeHeight;      // the eye above the origin (Actor_GetEyeOffset)
extern const vec3_t actorMins;
extern const vec3_t actorMaxs;

//
// actor_aim.cpp
//
void        Actor_FillWeaponParms( actor_t *self, weaponParms *wp );
void        Actor_HitTarget( weaponParms *wp, const vec3_t vTargetPos, vec3_t vDirOut );
void        Actor_MissTarget( weaponParms *wp, const vec3_t vTargetPos, vec3_t vDirOut );
void        Actor_Shoot( actor_t *self, float fAccuracyMod, const vec3_t vTargetPos, qboolean bAmmoLeft );
void        Actor_Melee( actor_t *self );
float       Sentient_GetScarinessForDistance( sentient_t *self, sentient_t *enemy, float fDist );

//
// actor_animscript.cpp / actor_animscripted.cpp
//
void        __stdcall Actor_InitAnim( actor_t *self );
qboolean    Actor_IsAnimScriptAlive( actor_t *self );
qboolean    Actor_DoesAnimScriptExist( actor_t *self );
void        Actor_KillAnimScript( actor_t *self );
void        __stdcall Actor_UpdateAnimScript( actor_t *self, bool bScripted );
void        Actor_AnimDontChange( actor_t *self );
void        Actor_AnimForceRestart( actor_t *self );
void        Actor_AnimStop( actor_t *self, scr_animscript_t *pAnimScriptFunc );
void        __stdcall Actor_AnimWalk( actor_t *self, scr_animscript_t *pAnimScriptFunc );
void        __stdcall Actor_AnimTryWalk( actor_t *self, scr_animscript_t *pAnimScriptFunc );
void        __stdcall Actor_AnimRun( actor_t *self, scr_animscript_t *pAnimScriptFunc );
void        __stdcall Actor_AnimTryRun( actor_t *self, scr_animscript_t *pAnimScriptFunc );
void        Actor_AnimCombat( actor_t *self );
void        Actor_AnimReacquire( actor_t *self );
void        Actor_AnimPain( actor_t *self );
void        Actor_AnimDeath( actor_t *self );
void        __stdcall Actor_AnimSpecific( actor_t *self, scr_animscript_t *pAnimScriptFunc, ai_animmode_t eAnimMode,
								qboolean bUseGoalWeight );
void        Actor_AnimScripted( actor_t *self );
ai_state_t  __fastcall Actor_ScriptedAnim_Start( actor_t *self, ai_state_t ePrevState );
void        __fastcall Actor_ScriptedAnim_Finish( actor_t *self, ai_state_t eNextState );
int         __fastcall Actor_ScriptedAnim_Think( actor_t *self );
ai_state_t  __fastcall Actor_CustomAnim_Start( actor_t *self, ai_state_t ePrevState );
int         __fastcall Actor_CustomAnim_Think( actor_t *self );

//
// actor_badplace.cpp
//
void        Path_UpdateBadPlaceCount( badplace_t *place, int delta );
void        Path_RemoveBadPlace( unsigned short name );
void        Path_MakeArcBadPlace( unsigned short name, int duration, int teamflags, badplace_parms_t *parms );
void        Path_InitBadPlaces( void );
void        Path_ShutdownBadPlaces( void );
void        Path_RunBadPlaces( void );

//
// actor_cover.cpp
//
qboolean    __stdcall Actor_Cover_FindCoverFromPoint( actor_t *self, const vec3_t vPoint, float fMinSafeDist );
qboolean    Actor_Cover_FindCoverNearSelf( actor_t *self, int iSearchInterval );
qboolean    __stdcall Actor_Cover_IsValidCover( actor_t *self, pathnode_t *node );
qboolean    Actor_Cover_FindNewCover( actor_t *self );
qboolean    __stdcall Actor_Cover_PickAttackScript( actor_t *self, pathnode_t *node );
ai_state_t  __fastcall Actor_Cover_Start( actor_t *self, ai_state_t ePrevState );
void        __fastcall Actor_Cover_Finish( actor_t *self, ai_state_t eNextState );
int         __fastcall Actor_Cover_Think( actor_t *self );
void        __fastcall Actor_Cover_Pain( actor_t *self, gentity_t *pAttacker, int iDamage, const float *vPoint,
									 int iMod, const float *vDir, int hitLoc );
int         __fastcall Actor_Cover_NodeClaimRevoked( actor_t *self );

//
// actor_critical.cpp
//
ai_state_t  __fastcall Actor_CriticalSection_Start( actor_t *self, ai_state_t ePrevState );
int         __fastcall Actor_CriticalSection_Think( actor_t *self );

//
// actor_death.cpp
//
ai_state_t  __fastcall Actor_Death_Start( actor_t *self, ai_state_t ePrevState );
int         __fastcall Actor_Death_Think( actor_t *self );

//
// actor_events.cpp
//
typedef enum ai_event_e {
	AI_EV_BAD,
	AI_EV_FIRST_POINT_EVENT,
	AI_EV_FOOTSTEP,
	AI_EV_FOOTSTEP_LITE,
	AI_EV_NEW_ENEMY,
	AI_EV_PAIN,
	AI_EV_DEATH,
	AI_EV_GRENADE_COOK,
	AI_EV_GRENADE_PING,
	AI_EV_PROJECTILE_PING,
	AI_EV_GUNSHOT,
	AI_EV_EXPLOSION,
	AI_EV_DOOR_OPEN,
	AI_EV_DOOR_KICK,
	AI_EV_LAST_POINT_EVENT,
	AI_EV_FIRST_LINE_EVENT,
	AI_EV_BULLET,
	AI_EV_PROJECTILE_IMPACT,
	AI_EV_LAST_LINE_EVENT,

	AI_EV_MAX_EVENTS
} ai_event_t;

// whether a bullet event adds a suppression line
typedef enum {
	SUPPRESS,
	DONT_SUPPRESS
} PARM_SUPPRESSION;

float       Actor_EventDefaultRadiusSqrd( ai_event_t event );
const char  *Actor_NameForEvent( ai_event_t event );
ai_event_t  Actor_EventForName( const char *name );
void        Actor_GetPerfectInfo( actor_t *self, sentient_t *pOther );
void        __stdcall Actor_WasAttackedBy( actor_t *self, sentient_t *pOther );
void        __stdcall Actor_BroadcastTeamEvent( sentient_t *self, ai_event_t event );
void        __stdcall Actor_BroadcastPointEvent( gentity_t *originator, ai_event_t event, int iTeamFlags,
									   const vec3_t vPoint, float fRadiusSqrd );
void        __stdcall Actor_BroadcastLineEvent( gentity_t *originator, ai_event_t event, int iTeamFlags,
									  const vec3_t vStart, const vec3_t vEnd, float fRadiusSqrd );
void        __stdcall Actor_ReceivePointEvent( actor_t *self, gentity_t *originator, ai_event_t event, const vec3_t vPoint,
									 float fDistSqrd, float fRadiusSqrd );
void        __stdcall Actor_ReceiveLineEvent( actor_t *self, gentity_t *originator, ai_event_t event, const vec3_t vStart,
									const vec3_t vEnd, const vec3_t vClosest, float fDistSqrd, float fRadiusSqrd );

//
// actor_exposed.cpp
//
ai_state_t  __fastcall Actor_Exposed_Start( actor_t *self, ai_state_t ePrevState );
void        __fastcall Actor_Exposed_Finish( actor_t *self, ai_state_t eNextState );
ai_state_t  __fastcall Actor_Exposed_Resume( actor_t *self, ai_state_t ePrevState );
int         __fastcall Actor_Exposed_Think( actor_t *self );
void        Actor_Exposed_StartReacquire( actor_t *self, qboolean bAllowCover );
void        __fastcall Actor_Exposed_Suspend( actor_t *self, ai_state_t eNextState );
void        __fastcall Actor_Exposed_InterruptPoint( actor_t *self );
int         __fastcall Actor_Exposed_NodeClaimRevoked( actor_t *self );

//
// actor_fields.cpp
//
void        Cmd_AI_f( void );
void        GScr_AddFieldsForActor( unsigned short classnum );
void        Scr_SetActorField( actor_t *self, int fieldnum );
void        Scr_GetActorField( actor_t *self, int fieldnum );

//
// actor_generic.cpp
//
void        __fastcall Actor_Generic_Init( actor_t *self );
void        __fastcall Actor_Generic_Finish( actor_t *self, ai_state_t eNextState );
void        __fastcall Actor_Generic_Suspend( actor_t *self, ai_state_t eNextState );
ai_state_t  __fastcall Actor_Generic_Resume( actor_t *self, ai_state_t ePrevState );
void        __fastcall Actor_Generic_InterruptPoint( actor_t *self );
void        __fastcall Actor_Generic_Pain( actor_t *self, gentity_t *pAttacker, int iDamage,
										   const float *vPoint, int iMod, const float *vDir, int hitLoc );
void        __fastcall Actor_Generic_Touch( actor_t *self, gentity_t *pOther );

//
// actor_grenade.cpp
//
void        SP_info_grenade_hint( gentity_t *self );
qboolean    __stdcall Actor_Grenade_IsValidTrajectory( actor_t *self, const vec3_t vFrom, const vec3_t vVelocity,
											 const vec3_t vGoal );
void        __stdcall Actor_Grenade_GetTossPositions( const vec3_t vOrigin, const vec3_t vOffset, const vec3_t vTargetPos,
											vec3_t vStartOut, vec3_t vTargetOut );
qboolean    __stdcall Actor_Grenade_CheckMaximumEnergyToss( actor_t *self, const vec3_t vFrom, const vec3_t vTargetPos,
												  qboolean bLob, vec3_t vVelOut );
qboolean    Actor_Grenade_CheckMinimumEnergyToss( actor_t *self, const vec3_t vFrom, const vec3_t vTargetPos,
												  vec3_t vVelOut );
qboolean    __stdcall Actor_Grenade_CheckGrenadeHintToss( actor_t *self, const vec3_t vFrom, const vec3_t vTargetPos,
												vec3_t vVelOut );
qboolean    __stdcall Actor_Grenade_CheckToss( actor_t *self, const vec3_t vOrigin, const vec3_t vOffset,
									 unsigned short method, vec3_t vStartOut, vec3_t vVelOut, qboolean bRecheck );
qboolean    __stdcall Actor_Grenade_IsSafeTarget( actor_t *self, int iWeaponIndex, const vec3_t vTargetPos );
qboolean    Actor_Grenade_IsPointSafe( actor_t *self, const vec3_t vPoint );
void        Actor_GrenadePing( actor_t *self, gentity_t *pGrenade );
void        Actor_GrenadeBounced( gentity_t *pGrenade, gentity_t *pHitEnt );
void        Actor_DissociateGrenade( gentity_t *pGrenade );
void        Actor_Grenade_Attach( actor_t *self );
void        Actor_Grenade_Detach( actor_t *self );
void        Actor_Grenade_DropIfHeld( actor_t *self );
ai_state_t  __fastcall Actor_Grenade_Start( actor_t *self, ai_state_t ePrevState );
void        __fastcall Actor_Grenade_Finish( actor_t *self, ai_state_t eNextState );
void        __fastcall Actor_Grenade_Suspend( actor_t *self, ai_state_t eNextState );
ai_state_t  __fastcall Actor_Grenade_Resume( actor_t *self, ai_state_t ePrevState );
int         __fastcall Actor_Grenade_Think( actor_t *self );
int         __fastcall Actor_Grenade_NodeClaimRevoked( actor_t *self );

//
// actor_lookat.cpp
//
void        Actor_InitLookAt( actor_t *self );
void        Actor_SetLookAtAnimNodes( actor_t *self, scr_anim_t animStraight, scr_anim_t animLeft,
									  scr_anim_t animRight );
void        Actor_SetLookAt( actor_t *self, const vec3_t vPosition, float fTurnAccel );
void        Actor_SetLookAtYawLimits( actor_t *self, float fAnimYawLimit, float fYawLimit,
									  float fBlendTime );
void        Actor_StopLookAt( actor_t *self, float fTurnAccel );
void        Actor_UpdateLookAt( actor_t *self );

//
// actor_navigation.cpp
//
float       Path_GetPathDir( float *delta, const float *vFrom, const float *vTo );
void        Path_AddTrimmedAmount( path_t *pPath, const vec3_t vStartPos );
void        __stdcall Path_UpdateLookahead( path_t *pPath, const float *vStartPos, int bReduceLookaheadAmount,
								  int bSubtractTrimmedAmount );
int         __stdcall Path_FindPath( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vGoalPos,
						   int bAllowNegotiationLinks );
int         __stdcall Path_FindPathFrom( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom, const float *vStartPos,
							   const float *vGoalPos, int bAllowNegotiationLinks );
int         __stdcall Path_FindPathFromTo( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom, const float *vStartPos,
								 pathnode_t *pNodeTo, const float *vGoalPos, int bAllowNegotiationLinks );
int         __stdcall Path_FindPathNotCrossPlanes( path_t *pPath, team_t eTeam, const float *vStartPos,
										 const float *vGoalPos, const float ( *vNormal )[2], const float *fDist,
										 int iPlaneCount, int bAllowNegotiationLinks );
int         __stdcall Path_FindPathFromNotCrossPlanes( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom,
											 const float *vStartPos, const float *vGoalPos,
											 const float ( *vNormal )[2], const float *fDist, int iPlaneCount,
											 int bAllowNegotiationLinks );
int         __stdcall Path_FindPathFromToNotCrossPlanes( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom,
											   const float *vStartPos, pathnode_t *pNodeTo, const float *vGoalPos,
											   const float ( *vNormal )[2], const float *fDist, int iPlaneCount,
											   int bAllowNegotiationLinks );
int         __stdcall Path_FindPathAway( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vAwayFromPos,
							   float fDistAway, int bAllowNegotiationLinks );
int         __stdcall Path_FindPathFromAway( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom, const float *vStartPos,
								   const float *vAwayFromPos, float fDistAway, int bAllowNegotiationLinks );
int         __stdcall Path_FindPathAwayNotCrossPlanes( path_t *pPath, team_t eTeam, const float *vStartPos,
											 const float *vAwayFromPos, float fDistAway,
											 const float ( *vNormal )[2], const float *fDist, int iPlaneCount,
											 int bAllowNegotiationLinks );
int         __stdcall Path_FindPathFromAwayNotCrossPlanes( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom,
												 const float *vStartPos, const float *vAwayFromPos, float fDistAway,
												 const float ( *vNormal )[2], const float *fDist, int iPlaneCount,
												 int bAllowNegotiationLinks );
int         __stdcall Path_FindPathNear( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vGoalPos,
							   float fGoalRadiusSqrd, int bAllowNegotiationLinks );
int         __stdcall Path_FindPathNearNotCrossPlanes( path_t *pPath, team_t eTeam, const float *vStartPos,
											 const float *vGoalPos, float fGoalRadiusSqrd,
											 const float ( *vNormal )[2], const float *fDist, int iPlaneCount,
											 int bAllowNegotiationLinks );
int         __stdcall Path_FindPathInCylinderNear( path_t *pPath, team_t eTeam, const float *vStartPos, const float *vGoalPos,
										 const float *vCylinderPos, float fCylinderRadiusSqrd,
										 float fCylinderHalfHeightSqrd, float fGoalRadiusSqrd,
										 int bAllowNegotiationLinks );
int         __stdcall Path_FindPathInCylinderNearNotCrossPlanes( path_t *pPath, team_t eTeam, const float *vStartPos,
													   const float *vGoalPos, const float *vCylinderPos,
													   float fCylinderRadiusSqrd, float fCylinderHalfHeightSqrd,
													   float fGoalRadiusSqrd, const float ( *vNormal )[2],
													   const float *fDist, int iPlaneCount,
													   int bAllowNegotiationLinks );
int         __stdcall Path_FindPathFromInCylinder( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom, const float *vStartPos,
										 const float *vGoalPos, const float *vCylinderPos, float fCylinderRadiusSqrd,
										 float fCylinderHalfHeightSqrd, int bAllowNegotiationLinks );
int         __stdcall Path_FindPathFromInCylinderNotCrossPlanes( path_t *pPath, team_t eTeam, pathnode_t *pNodeFrom,
													   const float *vStartPos, const float *vGoalPos,
													   const float *vCylinderPos, float fCylinderRadiusSqrd,
													   float fCylinderHalfHeightSqrd, const float ( *vNormal )[2],
													   const float *fDist, int iPlaneCount,
													   int bAllowNegotiationLinks );
pathnode_t  * __stdcall Path_FindFacingNode( sentient_info_t *pInfo, sentient_t *self, sentient_t *enemy );
int         __stdcall Path_ClipToCylinder( path_t *pPath, const float *vOrigin, float fRadius, float fHalfHeight );
int         Path_BeginTrim( path_t *pPath, path_trim_t *pTrim );
int         __stdcall Path_TrimToSeePoint( path_t *pPath, path_trim_t *pTrim, actor_t *self, float fMaxDistSqrd,
								 int iIgnoreEntNum, const float *vEyePos );
void        Path_Copy( path_t *pDest, const path_t *pSrc );
void        Path_Begin( path_t *pPath );
void        Path_Clear( path_t *pPath );
qboolean    Path_Exists( const path_t *pPath );
int         Path_CompleteLookahead( const path_t *pPath );
qboolean    Path_AttemptedCompleteLookahead( const path_t *pPath );
qboolean    Path_UsesObstacleNegotiation( const path_t *pPath );
qboolean    Path_AllowsObstacleNegotiation( const path_t *pPath );
void        __stdcall Path_GetObstacleNegotiationScript( const path_t *pPath, scr_animscript_t *pAnimScript, float *pfAngle );
void        Path_GetFinalGoal( const path_t *pPath, vec3_t vGoalOut );
qboolean    __stdcall Path_NeedsReevaluation( const path_t *pPath, const vec3_t vGoalPos, float fGoalRadiusSqrd );
void        __stdcall Path_GetMovementDelta( path_t *pPath, const float *vStartPos, float fMoveDist, float *vDeltaOut,
								   int bReduceLookaheadAmount );
void        Path_GetMovementDir2D( const path_t *pPath, float *vDirOut );
qboolean    __stdcall Path_EncroachesPoint2D( const path_t *pPath, const float *vStartPos, const float *vPoint,
									float fRadiusSqrd );
qboolean    __stdcall Path_DistanceGreaterThan( const path_t *pPath, float fDist );
qboolean    Path_FailedLookahead( const path_t *pPath );
qboolean    __stdcall Path_PredictionTrace( const float *vStartPos, const float *vEndPos, int iDodgeEntity, int entityIgnore,
								  int mask, float *vTraceEndPos );
qboolean    Path_IsTrimmed( const path_t *pPath );
qboolean    Path_GetForwardStartPos( const path_t *pPath, const float *vStartPos, float *vForwardStartPos );
void        Path_DebugDraw( const path_t *pPath, const float *vStartPos, int bDrawLookahead );
void        __stdcall Path_CalcDanger( const path_t *pPath, actor_t *self, float *fDanger );
float       Path_GetMaxDanger( const path_t *pPath, actor_t *self );
int         Path_TrimToSafety( path_t *pPath, actor_t *self );
float       Path_ApproxDist( const path_t *pPath );
int         Path_AllowedStancesForPath( const path_t *pPath );
qboolean    __stdcall Path_AttemptDodge( path_t *pPath, const float *vStartPos, const float *vDodgeStart,
							   const float *vDodgeEnd, int iRejoinNode, int iDodgeEntity, int entityIgnore,
							   int mask, int bUseLookahead );
qboolean    Path_MayFaceEnemy( const path_t *pPath, const float *vEnemyDir, const float *vOrigin );
qboolean    __stdcall Path_ContainsBadPlaceLink( const path_t *pPath, team_t eTeam );

//
// actor_negotiation.cpp
//
ai_state_t  __fastcall Actor_Negotiation_Start( actor_t *self, ai_state_t ePrevState );
int         __fastcall Actor_Negotiation_Think( actor_t *self );

//
// actor_noncombat.cpp
//
ai_state_t  __fastcall Actor_NonCombat_Start( actor_t *self, ai_state_t ePrevState );
void        __fastcall Actor_NonCombat_Finish( actor_t *self, ai_state_t eNextState );
void        __fastcall Actor_NonCombat_Suspend( actor_t *self, ai_state_t eNextState );
ai_state_t  __fastcall Actor_NonCombat_Resume( actor_t *self, ai_state_t ePrevState );
int         __fastcall Actor_NonCombat_Think( actor_t *self );
void        __fastcall Actor_NonCombat_Touch( actor_t *self, gentity_t *pOther );
int         __fastcall Actor_NonCombat_NodeClaimRevoked( actor_t *self );

//
// actor_pain.cpp
//
ai_state_t  __fastcall Actor_Pain_Start( actor_t *self, ai_state_t ePrevState );
void        __fastcall Actor_Pain_Finish( actor_t *self, ai_state_t eNextState );
int         __fastcall Actor_Pain_Think( actor_t *self );

//
// actor_physics.cpp
//
extern actor_physics_t *g_aiPhys;   // the physics AIPhys_* run on
void        AIPhys_Footsteps( void );
void        AIPhys_FoliageSounds( void );
qboolean    Actor_Physics( actor_physics_t *pPhys );
void        Actor_PostPhysics( actor_physics_t *pPhys );

//
// actor_script_cmd.cpp
//
#define STANCE_STAND        1
#define STANCE_CROUCH       2
#define STANCE_PRONE        4
#define STANCE_ANY          ( STANCE_STAND | STANCE_CROUCH | STANCE_PRONE )

BuiltinMethod Actor_GetMethod( const char **pName );
int         PositiveOrZero( int x );

//
// actor_senses.cpp
//
#define MASK_AI_VISIBLE             0x0280D003  // what blocks an actor's sight
#define MASK_AI_SHOT                0x0200C061  // what blocks an actor's shot

float       __stdcall Actor_CanSeePointFrom( actor_t *self, const vec3_t vStart, const vec3_t vEnd, float fMaxDistSqrd,
								   int iIgnoreEntNum );
float       __stdcall Actor_CanSeePoint( actor_t *self, const vec3_t vPoint );
float       __stdcall Actor_CanSeeEntityPoint( actor_t *self, const vec3_t vPoint, gentity_t *ent );
float       __stdcall Actor_CanSeePointEx( actor_t *self, const vec3_t vPoint, float fovDot, float fMaxDistSqrd,
								 int iIgnoreEntNum );
float       __stdcall Actor_CanSeeEntity( actor_t *self, gentity_t *ent );
float       Actor_CanSeeEntityNoFov( actor_t *self, gentity_t *ent );
float       __stdcall Actor_CanSeeEntityEx( actor_t *self, gentity_t *ent, float fovDot, float fMaxDistSqrd );
float       __stdcall Actor_CanSeeSentient( actor_t *self, sentient_t *other, int iMaxLatency );
float       Actor_CanSeeSentientNoFov( actor_t *self, sentient_t *other );
float       Actor_CanSeeEnemy( actor_t *self, int iMaxLatency );
float       Actor_CanSeeEnemyNoFov( actor_t *self );
float       Actor_CanSeeGoal( actor_t *self, int iMaxLatency );
float       __stdcall Actor_CanSeeSentientEx( actor_t *self, sentient_t *other, float fovDot, float fMaxDistSqrd, int iMaxLatency );
float       __stdcall Actor_CanSeeEnemyEx( actor_t *self, float fovDot, float fMaxDistSqrd, int iMaxLatency );
float       __stdcall Actor_CanSeeGoalEx( actor_t *self, float fovDot, float fMaxDistSqrd, int iMaxLatency );
qboolean    Actor_CanShootFrom( actor_t *self, const vec3_t vTarget, const vec3_t vFrom );
qboolean    Actor_CanShootEnemy( actor_t *self );
void        __stdcall Actor_UpdateSight( actor_t *self );

//
// actor_spawner.cpp
//
qboolean    PointCouldSeeSpawn( const vec3_t vEyePos, const vec3_t vSpawnPos, int iIgnoreEnt1, int iIgnoreEnt2 );
gentity_t   *SpawnActor( gentity_t *spawner, unsigned short targetname, qboolean bForce );
void        G_DropActorSpawnersToFloor( void );
qboolean    SP_actor_spawner( gentity_t *self );

//
// actor_suppression.cpp
//
void        __stdcall Actor_AddSuppressionLine( actor_t *self, sentient_t *pSuppressor, const float *vStart, const float *vEnd );
void        Actor_DecaySuppressionLines( actor_t *self );
void        Actor_DissociateSuppressor( actor_t *self, sentient_t *pSuppressor );
qboolean    Actor_IsSuppressed( actor_t *self );
qboolean    Actor_IsMoveSuppressed( actor_t *self );
int         Actor_GetSuppressionPlanes( actor_t *self, float vNormalOut[][2], float *fDistOut );

//
// actor_threat.cpp
//
void        Actor_FlagEnemyUnattackable( actor_t *self );
void        Actor_ForgetEnemy( actor_t *self );
qboolean    __stdcall Actor_CaresAboutInfo( actor_t *self, sentient_t *pOther );
int         __stdcall Actor_ThreatFromScariness( float fScariness );
int         __fastcall Actor_ThreatFromDistance( float fDist );
void        __stdcall Actor_UpdateThreat( actor_t *self, qboolean bAllowUnattackable );
void        Actor_CanAttackAll( actor_t *self );

//
// actor_turret.cpp
//
ai_state_t  __fastcall Actor_Turret_Start( actor_t *self, ai_state_t ePrevState );
void        __fastcall Actor_Turret_Finish( actor_t *self, ai_state_t eNextState );
int         __fastcall Actor_Turret_Think( actor_t *self );
void        __fastcall Actor_Turret_Touch( actor_t *self, gentity_t *pOther );
void        __fastcall Actor_Turret_Pain( actor_t *self, gentity_t *pAttacker, int iDamage, const float *vPoint,
									  int iMod, const float *vDir, int hitLoc );
qboolean    Actor_IsUsingTurret( actor_t *self );
qboolean    Actor_UseTurret( actor_t *self, gentity_t *pTurret );
void        Actor_StopUseTurret( actor_t *self );
void        Actor_DetachTurret( actor_t *self );

//
// g_actor_prone.cpp
//
actor_prone_info_t *G_GetActorProneInfo( actor_t *actor );
actor_prone_info_t *G_GetActorProneInfoFromEntNum( int entnum );
void        G_InitActorProneInfo( actor_t *actor );
void        G_ActorEnterProne( actor_t *actor, int iTransTime );
void        G_ActorExitProne( actor_t *actor, int iTransTime );

#endif  // __ACTOR_H__
