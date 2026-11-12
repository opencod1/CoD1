// actor.cpp -- the AI characters: spawning and freeing, corpses, the state
// machine, thinking, movement along paths and orientation

#include <float.h>

#include "g_local.h"
#include "bg_local.h"

void G_TouchEnts( gentity_t *ent, int numtouch, const int *touchents );

// the threads of an aitype/<name>.gsc, found by the name of the actor's
// classname after "actor_"
typedef struct aitype_s {
	int main;                       // run on each actor as it finishes spawning
	int precache;                   // run once
	int spawner;                    // run on each actor spawner
} aitype_t;


static const float actorDefaultFovDot = 0.01f;
static const float actorDefaultMaxSightDist = 8192;
static const float actorDefaultVisibilityThreshold = 0.5f;
static const float actorDefaultGoalRadius = 384;
static const float actorDefaultPathEndRadius = 3;
static const float actorDefaultGoalAngleTolerance = 20;
static const float actorDefaultWalkDist = 128;
static const float actorDefaultInterval = 96;
static const float actorDefaultPersonalSpace = 40;
static const float actorDefaultGrenadeAwareness = 0.33f;
static const float actorLookPitchSpeed = 0.8f;      // degrees per msec
static const float actorLookYawSpeed = 0.8f;
static const float actorTurnSpeed = 0.4f;
static const float actorProneTurnSpeed = 0.036f;
static const float entInfoTextScale = 0.75f;
static const float actorDropToFloorLift = 1;
static const float actorDropToFloorDist = 128;
static const float actorRunSpeed = 190;             // units per second
static const float actorBlockedMoveFrac = 0.0625f;  // of the wished move squared: blocked below this
const float actorEyeHeight = 64;
extern const int actorDefaultHealth;
const int actorDefaultHealth = 100;
const vec3_t actorMins = { -15, -15, 0 };
const vec3_t actorMaxs = { 15, 15, 72 };

const ai_funcs_t AIFuncTable[AIS_COUNT] = {
	{ NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
	{ Actor_Cover_Start, Actor_Cover_Finish, Actor_Generic_Suspend, Actor_Generic_Resume, Actor_Cover_Think,
	  Actor_Generic_InterruptPoint, Actor_Generic_Touch, Actor_Cover_Pain, Actor_Cover_NodeClaimRevoked },
	{ Actor_Exposed_Start, Actor_Exposed_Finish, Actor_Generic_Suspend, Actor_Exposed_Resume, Actor_Exposed_Think,
	  Actor_Exposed_InterruptPoint, Actor_Generic_Touch, Actor_Generic_Pain, Actor_Exposed_NodeClaimRevoked },
	{ Actor_Turret_Start, Actor_Turret_Finish, Actor_Generic_Suspend, Actor_Generic_Resume, Actor_Turret_Think,
	  Actor_Generic_InterruptPoint, Actor_Turret_Touch, Actor_Turret_Pain, NULL },
	{ Actor_NonCombat_Start, Actor_NonCombat_Finish, Actor_NonCombat_Suspend, Actor_NonCombat_Resume,
	  Actor_NonCombat_Think, Actor_Generic_InterruptPoint, Actor_NonCombat_Touch, Actor_Generic_Pain,
	  Actor_NonCombat_NodeClaimRevoked },
	{ Actor_Grenade_Start, Actor_Grenade_Finish, Actor_Grenade_Suspend, Actor_Grenade_Resume, Actor_Grenade_Think,
	  Actor_Generic_InterruptPoint, Actor_Generic_Touch, Actor_Generic_Pain, Actor_Grenade_NodeClaimRevoked },
	{ Actor_Death_Start, Actor_Generic_Finish, Actor_Generic_Suspend, Actor_Generic_Resume, Actor_Death_Think,
	  Actor_Generic_InterruptPoint, Actor_Generic_Touch, Actor_Generic_Pain, NULL },
	{ Actor_Pain_Start, Actor_Pain_Finish, Actor_Generic_Suspend, Actor_Generic_Resume, Actor_Pain_Think,
	  Actor_Generic_InterruptPoint, Actor_Generic_Touch, Actor_Generic_Pain, NULL },
	{ Actor_CriticalSection_Start, Actor_Generic_Finish, Actor_Generic_Suspend, Actor_Generic_Resume,
	  Actor_CriticalSection_Think, Actor_Generic_InterruptPoint, Actor_Generic_Touch, Actor_Generic_Pain, NULL },
	{ Actor_ScriptedAnim_Start, Actor_ScriptedAnim_Finish, Actor_Generic_Suspend, Actor_Generic_Resume,
	  Actor_ScriptedAnim_Think, Actor_Generic_InterruptPoint, Actor_Generic_Touch, Actor_Generic_Pain, NULL },
	{ Actor_CustomAnim_Start, Actor_Generic_Finish, Actor_Generic_Suspend, Actor_Generic_Resume,
	  Actor_CustomAnim_Think, Actor_Generic_InterruptPoint, Actor_Generic_Touch, Actor_Generic_Pain, NULL },
	{ Actor_Negotiation_Start, Actor_Generic_Finish, Actor_Generic_Suspend, Actor_Generic_Resume,
	  Actor_Negotiation_Think, Actor_Generic_InterruptPoint, Actor_Generic_Touch, Actor_Generic_Pain, NULL },
};

// two queued transitions in a row collapse into this one; AIS_TRANSITION_NONE
// when they cancel out, -1 when they can't be combined
static const int AIStateTransitionMerge[4][4] = {
	{ -1, -1, -1, -1 },
	{ -1, AIS_TRANSITION_SET, -1, AIS_TRANSITION_POP },
	{ -1, AIS_TRANSITION_SET, -1, AIS_TRANSITION_NONE },
	{ -1, -1, AIS_TRANSITION_SET, -1 },
};

// the states that can be pushed, from AIS_PAIN on: the states on the stack
// that keep each from being pushed
static const ai_state_t AIStatePushBlockers[AIS_COUNT - AIS_PAIN][5] = {
	{ AIS_SCRIPTEDANIM, AIS_NEGOTIATION },                 // AIS_PAIN
	{ AIS_NEGOTIATION },                                    // AIS_CRITICAL_SECTION
	{ AIS_INVALID },                                        // AIS_SCRIPTEDANIM
	{ AIS_PAIN, AIS_NEGOTIATION },                          // AIS_CUSTOMANIM
	{ AIS_SCRIPTEDANIM },                                   // AIS_NEGOTIATION
};

// and the pushed states the push pops first
static const ai_state_t AIStatePushReplaces[AIS_COUNT - AIS_PAIN][5] = {
	{ AIS_PAIN, AIS_CRITICAL_SECTION },
	{ AIS_CRITICAL_SECTION },
	{ AIS_PAIN, AIS_CRITICAL_SECTION, AIS_SCRIPTEDANIM, AIS_CUSTOMANIM, AIS_NEGOTIATION },
	{ AIS_PAIN, AIS_CRITICAL_SECTION, AIS_SCRIPTEDANIM, AIS_CUSTOMANIM, AIS_NEGOTIATION },
	{ AIS_PAIN, AIS_CRITICAL_SECTION, AIS_SCRIPTEDANIM, AIS_CUSTOMANIM, AIS_NEGOTIATION },
};

static const float actorFaceEnemyPathDelay = 300;  // msec on a new path before a hidden enemy is faced through a node

static scr_anim_t actorRootAnim;

static int iActorFreeTime;          // decreases with each free, so the slot freed longest ago is the highest

/*
===============================================================================

SPAWNING AND FREEING

===============================================================================
*/

/*
===============
VisCache_Flush
===============
*/
void VisCache_Flush( vis_cache_t *pCache ) {
	memset( pCache, 0, sizeof( pCache ) );
}

/*
===============
VisCache_Copy
===============
*/
void VisCache_Copy( vis_cache_t *pCacheOut, const vis_cache_t *pCacheIn ) {
	*pCacheOut = *pCacheIn;
}

/*
===============
VisCache_Update
===============
*/
void __stdcall VisCache_Update( vis_cache_t *pCache, qboolean bVisible, float fVisibility ) {
	pCache->bVisible = bVisible;
	pCache->fVisibility = fVisibility;
	pCache->iLastUpdateTime = level.time;
	if ( bVisible ) {
		pCache->iLastVisTime = level.time;
	}
}

/*
===============
SentientInfo_Copy

The goal and enemy knowledge, but not the visibility
===============
*/
void SentientInfo_Copy( sentient_info_t *pTo, const sentient_info_t *pFrom ) {
	pTo->iLastAttackTime = 0;
	pTo->iUnattackableTime = 0;
	pTo->iLastKnownPosTime = pFrom->iLastKnownPosTime;
	VectorCopy( pFrom->vLastKnownPos, pTo->vLastKnownPos );
	pTo->bLastKnownNodeValid = pFrom->bLastKnownNodeValid;
	pTo->pLastKnownNode = pFrom->pLastKnownNode;
	VectorCopy( pFrom->vLastKnownFrom, pTo->vLastKnownFrom );
}

/*
===============
Actor_droptofloor
===============
*/
qboolean Actor_droptofloor( gentity_t *ent ) {
	vec3_t vEnd;
	vec3_t vMins;
	vec3_t vMaxs;
	trace_t trace;

	vEnd[0] = ent->r.currentOrigin[0];
	vEnd[1] = ent->r.currentOrigin[1];
	vEnd[2] = ent->r.currentOrigin[2];
	ent->r.currentOrigin[2] += actorDropToFloorLift;
	vEnd[2] -= actorDropToFloorDist;

	vMins[0] = actorMins[0];
	vMins[1] = actorMins[1];
	vMins[2] = actorMins[2];
	vMaxs[0] = actorMaxs[0];
	vMaxs[1] = actorMaxs[1];
	vMaxs[2] = vMins[2] + ( actorMaxs[0] - actorMins[0] );

	trap_TraceCapsule( &trace, ent->r.currentOrigin, vMins, vMaxs, vEnd, ENTITYNUM_NONE, MASK_ACTOR );
	if ( trace.startsolid ) {
		return qtrue;
	}

	VectorCopy( trace.endpos, ent->r.currentOrigin );
	return qfalse;
}

/*
===============
SP_actor
===============
*/
qboolean SP_actor( gentity_t *self ) {
	actor_t *actor;
	sentient_t *sentient;

	self->model = 0;

	if ( level.bActorSpawnDisabled || !g_spawnai.integer ) {
		G_FreeEntity( self );
		return qfalse;
	}

	if ( self->spawnflags & 1 ) {
		return SP_actor_spawner( self );
	}

	Actor_droptofloor( self );

	actor = Actor_Alloc();
	if ( !actor ) {
		if ( !( self->spawnflags & 2 ) ) {
			G_FreeEntity( self );
			return qfalse;
		}
		Actor_FreeExpendable();
		actor = Actor_Alloc();
		if ( !actor ) {
			G_FreeEntity( self );
			return qfalse;
		}
	}

	sentient = Sentient_Alloc();
	if ( !sentient ) {
		actor->iUseTime = --iActorFreeTime;
		G_FreeEntity( self );
		return qfalse;
	}

	self->nextthink = 0;
	self->think = THINK_NONE;
	self->touch = TOUCH_ACTOR;
	self->pain = PAIN_ACTOR;
	self->die = DIE_ACTOR;
	self->entinfo = ENTINFO_ACTOR;
	self->takedamage = qtrue;
	self->maxHealth = 100;
	self->health = 100;
	self->actor = actor;
	self->sentient = sentient;
	self->controller = CONTROLLER_ACTOR;
	self->s.eFlags = EF_CAPSULE;
	self->r.svFlags |= SVF_USE_CLIP_BOUNDS;
	self->flags |= FL_SUPPORTS_LINKTO | FL_SUPPORTS_ANIMSCRIPTED;
	VectorCopy( actorMins, self->r.mins );
	VectorCopy( actorMaxs, self->r.maxs );
	self->clipmask = MASK_ACTOR;
	self->r.contents = CONTENTS_ACTOR;
	self->s.eType = ET_ACTOR;
	G_SetOrigin( self, self->r.currentOrigin );

	actor->ent = self;
	actor->sentient = sentient;
	Actor_InitMove( actor );
	Actor_InitPath( actor );
	actor->eAllowedStances = 7;
	actor->accuracy = 0.2f;
	actor->accuracyStationaryMod = 1.0f;
	actor->fLastAccuracy = -6969.0f;
	actor->missCount = 4;
	actor->bDropWeapon = qtrue;
	actor->bDrawOnCompass = qtrue;
	actor->iHintString = -1;
	Actor_SetDesiredAngles( &actor->CodeOrient, self->r.currentAngles[0], self->r.currentAngles[1] );
	G_SetAngle( self, self->r.currentAngles );
	Actor_SetLookAngles( actor, self->r.currentAngles[0], self->r.currentAngles[1] );
	actor->fPathEndRadius = actorDefaultPathEndRadius;
	actor->fPathEndRadiusSqrd = actorDefaultPathEndRadius * actorDefaultPathEndRadius;
	Actor_ClearMoveHistory( actor );

	sentient->ent = self;
	Sentient_SetGoalRadius( sentient, actorDefaultGoalRadius );
	sentient->fGoalAngle = -1.0f;
	Sentient_SetGoalAngleTolerance( sentient, actorDefaultGoalAngleTolerance );
	sentient->eTeam = TEAM_NEUTRAL;
	sentient->iThreatBias = 0;
	sentient->fScariness = 1.0f;

	memset( &actor->ProneInfo, 0, sizeof( actor->ProneInfo ) );
	actor->fInvProneAnimLowPitch = 0;
	actor->fInvProneAnimHighPitch = 0;
	actor->fProneLastDiff = 0;
	Actor_InitLookAt( actor );

	trap_LinkEntity( self );
	return qtrue;
}

/*
===============
Actor_Alloc

Takes a never used slot, else the one freed longest ago
===============
*/
actor_t *Actor_Alloc( void ) {
	int i;
	int iBest;
	int iBestTime;
	actor_t *actor;

	iBest = -1;
	iBestTime = 0x80000000;
	for ( i = 0; i < MAX_ACTORS; i++ ) {
		if ( level.actors[i].iUseTime == -1 ) {
			iBest = i;
			break;
		}
		if ( level.actors[i].iUseTime < 0 && level.actors[i].iUseTime > iBestTime ) {
			iBest = i;
			iBestTime = level.actors[i].iUseTime;
		}
	}

	if ( iBest < 0 ) {
		G_DPrintf( "Actor allocation failed\n" );
		return NULL;
	}

	actor = &level.actors[iBest];
	memset( actor, 0, sizeof( *actor ) );
	actor->iUseTime = level.time;
	Actor_SetDefaults( actor );
	return &level.actors[iBest];
}

/*
===============
ActorCorpse_Free
===============
*/
void ActorCorpse_Free( gentity_t *self ) {
	g_scr_data.actorCorpseInfo[G_GetActorCorpseIndex( self )].entnum = -1;
}

/*
===============
Actor_Free
===============
*/
void Actor_Free( actor_t *actor ) {
	gentity_t *ent;
	int i;
	int entnum;
	actor_t *other;
	const saveField_t *field;

	ent = actor->ent;

	if ( actor->pTurret && &g_entities[actor->pTurret->r.ownerNum] == ent ) {
		Actor_DetachTurret( actor );
	}
	actor->pTurret = NULL;

	if ( actor->animScriptThread ) {
		if ( Scr_IsSystemActive( 1 ) ) {
			Scr_Notify( actor->ent, scr_const.killanimscript, 0 );
			Scr_FreeThread( actor->animScriptThread );
		}
		actor->animScriptThread = 0;
	}

	if ( actor->pGrenade && actor->pGrenade->activator == ent && ( actor->pGrenade->r.svFlags & SVF_NOCLIENT ) ) {
		G_FreeEntity( actor->pGrenade );
		actor->pGrenade = NULL;
	}

	entnum = ent->s.number;
	for ( i = 0; i < MAX_ACTORS; i++ ) {
		other = &level.actors[i];
		if ( other->iUseTime < 0 ) {
			continue;
		}
		if ( other->Path.wDodgeEntity == entnum ) {
			other->Path.wDodgeEntity = ENTITYNUM_NONE;
		}
		if ( other->Physics.iHitEntnum == entnum ) {
			other->Physics.iHitEntnum = ENTITYNUM_NONE;
		}
		if ( other->pCloseEnt == ent ) {
			other->pCloseEnt = NULL;
		}
		if ( other->pPileUpActor == actor ) {
			other->pPileUpActor = NULL;
			other->pPileUpEnt = NULL;
		}
	}

	Sentient_Dissociate( actor->sentient );
	ent->actor = NULL;
	Sentient_Free( actor->sentient );
	actor->sentient = NULL;

	for ( field = actorSaveFields; field->type; field++ ) {
		switch ( field->type ) {
		case SF_STRING:
			Scr_SetString( ( unsigned short * )( ( byte * )actor + field->ofs ), 0 );
			break;
		}
	}

	actor->iUseTime = --iActorFreeTime;
}

/*
===============
Actor_FreeExpendable

Makes room for a new actor: frees the farthest actor the player can't see,
else the farthest behind or beside the player, else the farthest
===============
*/
void Actor_FreeExpendable( void ) {
	gentity_t *player;
	actor_t *actor;
	actor_t *pBest;
	float fBestDistSqrd;
	float fDistSqrd;
	float fDot;
	vec3_t vEyePos;
	vec3_t vDelta;
	vec3_t vForward;

	if ( level.bSpawningFromBsp ) {
		Com_Error( ERR_DROP, "\x15too many actors in bsp file" );
	}

	player = G_Find( NULL, FOFS( classname ), scr_const.player );
	Sentient_GetEyePosition( player->sentient, vEyePos );

	fBestDistSqrd = 0;
	pBest = NULL;

	for ( actor = Actor_FirstActor( -1 ); actor; actor = Actor_NextActor( actor, -1 ) ) {
		if ( actor->ent->spawnflags & 4 ) {
			continue;
		}
		VectorSubtract( actor->ent->r.currentOrigin, vEyePos, vDelta );
		fDistSqrd = DotProduct( vDelta, vDelta );
		if ( fBestDistSqrd < fDistSqrd
			 && !PointCouldSeeSpawn( vEyePos, actor->ent->r.currentOrigin, player->s.number, actor->ent->s.number ) ) {
			fBestDistSqrd = fDistSqrd;
			pBest = actor;
		}
	}

	if ( !pBest ) {
		AngleVectors( player->client->ps.viewangles, vForward, NULL, NULL );
		for ( actor = Actor_FirstActor( -1 ); actor; actor = Actor_NextActor( actor, -1 ) ) {
			if ( actor->ent->spawnflags & 4 ) {
				continue;
			}
			VectorSubtract( actor->ent->r.currentOrigin, vEyePos, vDelta );
			if ( DotProduct( vForward, vDelta ) >= 0 ) {
				continue;
			}
			fDistSqrd = DotProduct( vDelta, vDelta );
			if ( fBestDistSqrd < fDistSqrd ) {
				fBestDistSqrd = fDistSqrd;
				pBest = actor;
			}
		}

		if ( !pBest ) {
			for ( actor = Actor_FirstActor( -1 ); actor; actor = Actor_NextActor( actor, -1 ) ) {
				if ( actor->ent->spawnflags & 4 ) {
					continue;
				}
				VectorSubtract( actor->ent->r.currentOrigin, vEyePos, vDelta );
				fDistSqrd = DotProduct( vDelta, vDelta );
				if ( fBestDistSqrd < fDistSqrd ) {
					fDot = DotProduct( vForward, vDelta );
					if ( fDot * fDot >= fDistSqrd * 0.5f ) {
						continue;
					}
					fBestDistSqrd = fDistSqrd;
					pBest = actor;
				}
			}

			if ( !pBest ) {
				AngleVectors( player->client->ps.viewangles, vForward, NULL, NULL );
				for ( actor = Actor_FirstActor( -1 ); actor; actor = Actor_NextActor( actor, -1 ) ) {
					if ( actor->ent->spawnflags & 4 ) {
						continue;
					}
					VectorSubtract( actor->ent->r.currentOrigin, vEyePos, vDelta );
					fDistSqrd = DotProduct( vDelta, vDelta );
					if ( fBestDistSqrd <= fDistSqrd ) {
						fBestDistSqrd = fDistSqrd;
						pBest = actor;
					}
				}

				if ( !pBest ) {
					G_Error( "Tried to force spawning of an AI when all AI slots are used by undeletable AI\n" );
				}
			}
		}
	}

	Scr_Notify( pBest->ent, scr_const.death, 0 );
	G_FreeEntity( pBest->ent );
}

// the ai_orient_mode_t names g_entinfo shows
const char *orientModeNames[] = {
	"ai_orient_invalid",
	"ai_orient_dont_change",
	"ai_orient_to_motion",
	"ai_orient_to_enemy",
	"ai_orient_to_enemy_or_motion",
	"ai_orient_to_goal",
};

/*
===============
G_InitActors
===============
*/
void G_InitActors( void ) {
	int i;

	actorRootAnim = g_scr_data.genericHumanRoot;
	iActorFreeTime = -1;
	for ( i = 0; i < MAX_ACTORS; i++ ) {
		level.actors[i].iUseTime = -1;
	}
}

/*
===============
G_GetActorIndex
===============
*/
int G_GetActorIndex( actor_t *actor ) {
	return actor - level.actors;
}

/*
===============
G_GetActorCorpseIndex
===============
*/
int G_GetActorCorpseIndex( gentity_t *ent ) {
	int i;
	int entnum;

	entnum = ent->s.number;
	for ( i = 0; i < MAX_ACTOR_CORPSES; i++ ) {
		if ( g_scr_data.actorCorpseInfo[i].entnum == entnum ) {
			return i;
		}
	}
	return 0;
}

/*
===============
G_GetFreeActorCorpseIndex

A free slot, else frees the corpse farthest from the player
===============
*/
static int G_GetFreeActorCorpseIndex( void ) {
	int i;
	int iBest;
	float fBestDistSqrd;
	float fDistSqrd;
	gentity_t *player;
	vec3_t vPlayerPos;

	fBestDistSqrd = -1.0f;
	iBest = 0;
	player = G_Find( NULL, FOFS( classname ), scr_const.player )->sentient->ent;
	VectorCopy( player->r.currentOrigin, vPlayerPos );

	for ( i = 0; i < level.actorCorpseCount; i++ ) {
		if ( g_scr_data.actorCorpseInfo[i].entnum == -1 ) {
			return i;
		}
		fDistSqrd = VectorDistanceSquared( level.gentities[g_scr_data.actorCorpseInfo[i].entnum].r.currentOrigin, vPlayerPos );
		if ( fBestDistSqrd < fDistSqrd ) {
			fBestDistSqrd = fDistSqrd;
			iBest = i;
		}
	}

	G_FreeEntity( &level.gentities[g_scr_data.actorCorpseInfo[iBest].entnum] );
	return iBest;
}

/*
===============
G_GetActorAnimTree
===============
*/
XAnimTree *G_GetActorAnimTree( actor_t *actor ) {
	return g_scr_data.actorXAnimTrees[actor - level.actors];
}

/*
===============
G_GetActorCorpseAnimTree
===============
*/
XAnimTree *G_GetActorCorpseAnimTree( gentity_t *ent ) {
	return g_scr_data.actorCorpseInfo[G_GetActorCorpseIndex( ent )].tree;
}

/*
===============================================================================

CORPSES

===============================================================================
*/

/*
===============
Actor_SetSingleCorpseAngle

The ground height under a corpse in front of and behind vOrigin along vDir,
and the pitch between the two; returns the average height
===============
*/
static float Actor_SetSingleCorpseAngle( int iEntNum, int iClipMask, const vec3_t vOrigin, const vec3_t vDir,
										 const vec3_t vGroundPos, float *pfAngle ) {
	vec3_t vStart;
	vec3_t vEnd;
	vec3_t vMins;
	vec3_t vMaxs;
	vec3_t vFront;
	vec3_t vBack;
	vec3_t vDelta;
	trace_t trace;

	vStart[0] = vOrigin[0];
	vStart[1] = vOrigin[1];
	vStart[2] = vOrigin[2] + 30.0f;
	vEnd[0] = vStart[0] + vDir[0] * 10.9f;
	vEnd[1] = vStart[1] + vDir[1] * 10.9f;
	vEnd[2] = vStart[2] + vDir[2] * 10.9f;
	vMins[0] = -4.0f;
	vMins[1] = -4.0f;
	vMins[2] = 0.0f;
	vMaxs[0] = 4.0f;
	vMaxs[1] = 4.0f;
	vMaxs[2] = 8.0f;
	trap_TraceCapsule( &trace, vStart, vMins, vMaxs, vEnd, iEntNum, iClipMask );
	VectorCopy( trace.endpos, vStart );
	vEnd[0] = trace.endpos[0];
	vEnd[1] = trace.endpos[1];
	vEnd[2] = vOrigin[2] - 30.0f;
	trap_TraceCapsule( &trace, vStart, vMins, vMaxs, vEnd, iEntNum, iClipMask );
	if ( !trace.startsolid && trace.fraction < 1.0f ) {
		VectorCopy( trace.endpos, vFront );
	} else {
		VectorCopy( vGroundPos, vFront );
	}

	vStart[0] = vOrigin[0];
	vStart[1] = vOrigin[1];
	vStart[2] = vOrigin[2] + 30.0f;
	vEnd[0] = vStart[0] - vDir[0] * 10.9f;
	vEnd[1] = vStart[1] - vDir[1] * 10.9f;
	vEnd[2] = vStart[2] - vDir[2] * 10.9f;
	trap_TraceCapsule( &trace, vStart, vMins, vMaxs, vEnd, iEntNum, iClipMask );
	VectorCopy( trace.endpos, vStart );
	vEnd[0] = trace.endpos[0];
	vEnd[1] = trace.endpos[1];
	vEnd[2] = vOrigin[2] - 30.0f;
	trap_TraceCapsule( &trace, vStart, vMins, vMaxs, vEnd, iEntNum, iClipMask );
	if ( !trace.startsolid && trace.fraction < 1.0f ) {
		VectorCopy( trace.endpos, vBack );
	} else {
		VectorCopy( vGroundPos, vBack );
	}

	if ( vFront[0] == vBack[0] && vFront[1] == vBack[1] && vFront[2] == vBack[2] ) {
		*pfAngle = 0;
	} else {
		VectorSubtract( vFront, vBack, vDelta );
		*pfAngle = AngleNormalize180( vectopitch( vDelta ) );
	}

	return ( vFront[2] + vGroundPos[2] + vBack[2] ) / 3.0f;
}

/*
===============
Actor_GetCorpseAngles
===============
*/
void Actor_GetCorpseAngles( int iEntNum, int iClipMask, const vec3_t vOrigin, float fYaw, float *pfPitch,
							float *pfRoll, float *pfHeight ) {
	vec3_t vStart;
	vec3_t vEnd;
	vec3_t vGroundPos;
	vec3_t vMins;
	vec3_t vMaxs;
	vec3_t vForward;
	vec3_t vRight;
	trace_t trace;
	float fHeight;
	float fPitchHeight;

	vStart[0] = vOrigin[0];
	vStart[1] = vOrigin[1];
	vStart[2] = vOrigin[2] + 30.0f;
	vEnd[0] = vOrigin[0];
	vEnd[1] = vOrigin[1];
	vEnd[2] = vOrigin[2] - 30.0f;
	vMins[0] = -4.0f;
	vMins[1] = -4.0f;
	vMins[2] = 0.0f;
	vMaxs[0] = 4.0f;
	vMaxs[1] = 4.0f;
	vMaxs[2] = 8.0f;
	trap_TraceCapsule( &trace, vStart, vMins, vMaxs, vEnd, iEntNum, iClipMask );
	if ( trace.fraction < 1.0f ) {
		VectorCopy( trace.endpos, vGroundPos );
	} else {
		VectorCopy( vEnd, vGroundPos );
	}

	YawVectors( fYaw, vForward, vRight );
	fPitchHeight = Actor_SetSingleCorpseAngle( iEntNum, iClipMask, vOrigin, vForward, vGroundPos, pfPitch );
	fHeight = ( Actor_SetSingleCorpseAngle( iEntNum, iClipMask, vOrigin, vRight, vGroundPos, pfRoll ) + fPitchHeight ) * 0.5f;

	if ( !pfHeight ) {
		return;
	}

	fHeight -= vOrigin[2];
	if ( fHeight < 0 ) {
		vStart[0] = vOrigin[0];
		vStart[1] = vOrigin[1];
		vStart[2] = vOrigin[2];
		vEnd[0] = vOrigin[0];
		vEnd[1] = vOrigin[1];
		vEnd[2] = vOrigin[2] - 1.0f;
		trap_TraceCapsule( &trace, vStart, actorMins, actorMaxs, vEnd, iEntNum, iClipMask );
		if ( trace.fraction == 1.0f ) {
			fHeight = 0;
		}
	}
	*pfHeight = fHeight;
}

/*
===============
Actor_OrientCorpseToGround

Pitches and rolls the corpse (or the dying actor) to the ground under it;
with bLerp it turns there gradually
===============
*/
void Actor_OrientCorpseToGround( gentity_t *self, qboolean bLerp ) {
	actor_prone_info_t *pInfo;
	int iClipMask;
	float fPitch;
	float fRoll;
	float fHeight;
	float fDelta;

	if ( self->s.eType == ET_ACTOR_CORPSE ) {
		pInfo = &g_scr_data.actorCorpseInfo[G_GetActorCorpseIndex( self )].proneInfo;
	} else {
		pInfo = &self->actor->ProneInfo;
	}

	if ( !pInfo->bCorpseOrientation ) {
		return;
	}

	iClipMask = self->clipmask & ~( CONTENTS_BODY | CONTENTS_NOSTUCK_MASK );
	if ( bLerp ) {
		Actor_GetCorpseAngles( self->s.number, iClipMask, self->r.currentOrigin, self->r.currentAngles[1], &fPitch,
							   &fRoll, &fHeight );

		// turn and settle a little each frame
		fDelta = AngleSubtract( fPitch, pInfo->fTorsoPitch );
		if ( fabs( fDelta ) > 6.0 ) {
			pInfo->fTorsoPitch += PM_FloatSign( fDelta ) * 6.0f;
		} else {
			pInfo->fTorsoPitch = fPitch;
		}

		fDelta = AngleSubtract( fRoll, pInfo->fWaistPitch );
		if ( fabs( fDelta ) > 6.0 ) {
			pInfo->fWaistPitch += PM_FloatSign( fDelta ) * 6.0f;
		} else {
			pInfo->fWaistPitch = fRoll;
		}

		fDelta = fHeight - pInfo->fBodyHeight;
		if ( fabs( fDelta ) > 0.6f ) {
			pInfo->fBodyHeight += PM_FloatSign( fDelta ) * 0.6f;
		} else {
			pInfo->fBodyHeight = fHeight;
		}
	} else {
		Actor_GetCorpseAngles( self->s.number, iClipMask, self->r.currentOrigin, self->r.currentAngles[1],
							   &pInfo->fTorsoPitch, &pInfo->fWaistPitch, &pInfo->fBodyHeight );
	}
}

/*
===============
Actor_BecomeCorpse
===============
*/
static void Actor_BecomeCorpse( gentity_t *self ) {
	actor_t *actor;
	int index;
	int iCorpse;
	qboolean bOrient;
	actorCorpseInfo_t *corpse;
	XAnimTree *tree;
	actor_prone_info_t proneInfo;

	actor = self->actor;
	index = G_GetActorIndex( actor );
	bOrient = BG_ActorIsProne( &actor->ProneInfo, level.time );
	proneInfo = actor->ProneInfo;
	if ( bOrient || actor->eAnimMode == AI_ANIM_NOPHYSICS || self->tagInfo ) {
		bOrient = qfalse;
	} else {
		bOrient = qtrue;
	}

	Actor_Free( actor );

	self->think = THINK_ACTOR_CORPSE;
	self->reached = REACHED_NONE;
	self->blocked = BLOCKED_NONE;
	self->touch = TOUCH_NONE;
	self->use = USE_NONE;
	self->pain = PAIN_NONE;
	self->die = DIE_NONE;
	self->entinfo = ENTINFO_MISC;
	self->controller = CONTROLLER_NONE;
	self->r.contents = CONTENTS_CORPSE;
	self->s.eType = ET_ACTOR_CORPSE;
	self->clipmask = MASK_ACTORSOLID;
	self->physicsObject = qtrue;
	G_SetOrigin( self, self->r.currentOrigin );
	self->s.pos.trType = TR_GRAVITY_PAUSED;

	iCorpse = G_GetFreeActorCorpseIndex();
	tree = g_scr_data.actorXAnimTrees[index];
	corpse = &g_scr_data.actorCorpseInfo[iCorpse];
	g_scr_data.actorXAnimTrees[index] = corpse->tree;
	corpse->tree = tree;
	corpse->entnum = self->s.number;

	Scr_Notify( self, scr_const.death, 0 );
	Scr_FreeEntityNum( self->s.number, 0 );
	G_DObjUpdate( self );

	corpse->proneInfo = proneInfo;
	if ( bOrient ) {
		if ( !corpse->proneInfo.bCorpseOrientation ) {
			corpse->proneInfo.fTorsoPitch = 0;
			corpse->proneInfo.fWaistPitch = 0;
			corpse->proneInfo.bCorpseOrientation = qtrue;
			corpse->proneInfo.iProneTime = level.time;
			corpse->proneInfo.iProneTrans = 500;
		}
		Actor_OrientCorpseToGround( self, qfalse );
	}

	trap_LinkEntity( self );
}

/*
===============================================================================

DEFAULTS

===============================================================================
*/

/*
===============
Actor_SetDefaultState
===============
*/
void Actor_SetDefaultState( actor_t *actor ) {
	actor->eState[0] = AIS_NONCOMBAT;
	actor->eSimulatedState[0] = AIS_NONCOMBAT;
}

/*
===============
Actor_SetDefaults
===============
*/
void Actor_SetDefaults( actor_t *actor ) {
	Actor_SetDefaultState( actor );
	actor->fovDot = actorDefaultFovDot;
	actor->fMaxSightDistSqrd = actorDefaultMaxSightDist * actorDefaultMaxSightDist;
	actor->fVisibilityThreshold = actorDefaultVisibilityThreshold;
	actor->iDefaultSightLatency = 250;
	actor->eTraverseMode = AI_TRAVERSE_NOGRAVITY;
	actor->CodeOrient.eMode = AI_ORIENT_DONT_CHANGE;
	actor->ScriptOrient.eMode = AI_ORIENT_INVALID;
	actor->iPacifistWait = 20000;
	actor->iSuppressionWait = 5000;
	actor->followMin = -5;
	actor->followMax = -1;
	actor->walkdist = actorDefaultWalkDist;
	actor->interval = actorDefaultInterval;
	actor->personalSpace = actorDefaultPersonalSpace;
	actor->grenadeAwareness = actorDefaultGrenadeAwareness;
	actor->reserved4 = 0;
	actor->reserved3 = 0;
}

/*
===============
Actor_FinishSpawning
===============
*/
void Actor_FinishSpawning( actor_t *self ) {
	gentity_t *ent;
	aitype_t *aitype;

	ent = self->ent;
	aitype = ( aitype_t * )trap_GetDataForFile( "aitype", SL_ConvertToString( ent->classname ) + 6, ".gsc" );
	Scr_FreeThread( Scr_ExecEntThread( ent, aitype->main, 0 ) );

	Sentient_SetGoalPos( self->sentient, ent->r.currentOrigin );
	Sentient_SetGoalAngle( self->sentient, self->ent->r.currentAngles[1] );
	if ( ent->target ) {
		Sentient_SetGoalFromTarget( self->sentient, ent->target );
	}

	Scr_FreeThread( Scr_ExecEntThread( ent, g_scr_data.anim.init.func, 0 ) );
	AIFuncTable[self->eState[0]].pfnStart( self, AIS_INVALID );

	ent->nextthink = level.time;
	ent->think = THINK_ACTOR;
}

/*
===============
Actor_FinishSpawningAll

Runs the aitype scripts once all the entities are spawned
===============
*/
void Actor_FinishSpawningAll( void ) {
	int i;
	gentity_t *ent;
	aitype_t *aitype;
	actor_t *actor;

	for ( i = 0, ent = g_entities; i < level.num_entities; i++, ent++ ) {
		if ( !ent->inuse ) {
			continue;
		}
		if ( ent->s.eType != ET_ACTOR && ent->s.eType != ET_ACTOR_SPAWNER ) {
			continue;
		}
		aitype = ( aitype_t * )trap_GetDataForFile( "aitype", SL_ConvertToString( ent->classname ) + 6, ".gsc" );
		if ( ent->s.eType == ET_ACTOR_SPAWNER ) {
			Scr_FreeThread( Scr_ExecEntThreadNum( ent->s.number, 0, aitype->spawner, 0 ) );
		}
		if ( aitype->precache ) {
			Scr_FreeThread( Scr_ExecThread( aitype->precache, 0 ) );
			aitype->precache = 0;
		}
	}

	for ( actor = Actor_FirstActor( -1 ); actor; actor = Actor_NextActor( actor, -1 ) ) {
		Actor_FinishSpawning( actor );
	}
}

/*
===============
Actor_DissociateSentient

Forgets other, which is being freed
===============
*/
void Actor_DissociateSentient( actor_t *self, sentient_t *other, team_t eOtherTeam ) {
	int i;
	sentient_t *sentient;

	VisCache_Flush( &self->sentientInfo[other - level.sentients].VisCache );

	for ( i = 0; i < MAX_SUPPRESSION_LINES; i++ ) {
		if ( self->Suppressant[i].pSuppressor == other ) {
			self->Suppressant[i].iTime = 0;
			self->Suppressant[i].pSuppressor = NULL;
			self->Suppressant[i].movementOnly = 0;
		}
	}

	if ( other == self->sentient->pEnemy ) {
		Sentient_SetEnemy( self->sentient, NULL, qfalse );
	}

	if ( other == self->pFavoriteEnemy ) {
		self->pFavoriteEnemy = NULL;
	}
}

/*
===============
Actor_DissociateEntity
===============
*/
void Actor_DissociateEntity( actor_t *self, gentity_t *ent ) {
	if ( self->pTurret == ent ) {
		if ( self->pTurret && &g_entities[self->pTurret->r.ownerNum] == self->ent ) {
			Actor_DetachTurret( self );
		}
		self->pTurret = NULL;
	}

	if ( self->pGrenade == ent ) {
		self->pGrenade = NULL;
	}
}

/*
===============
Actor_FirstActor
===============
*/
actor_t *Actor_FirstActor( int iTeamFlags ) {
	int i;

	for ( i = 0; i < MAX_ACTORS; i++ ) {
		if ( level.actors[i].iUseTime >= 0 && ( ( 1 << level.actors[i].sentient->eTeam ) & iTeamFlags ) ) {
			return &level.actors[i];
		}
	}
	return NULL;
}

/*
===============
Actor_NextActor
===============
*/
actor_t *Actor_NextActor( actor_t *pPrevActor, int iTeamFlags ) {
	int i;

	for ( i = pPrevActor - level.actors + 1; i < MAX_ACTORS; i++ ) {
		if ( level.actors[i].iUseTime >= 0 && ( ( 1 << level.actors[i].sentient->eTeam ) & iTeamFlags ) ) {
			return &level.actors[i];
		}
	}
	return NULL;
}

/*
===============================================================================

STATE MACHINE

===============================================================================
*/

/*
===============
Actor_StartState

A starting state can hand over to another one at once
===============
*/
static void __stdcall Actor_StartState( actor_t *self, ai_state_t eStartedState ) {
	int i;
	ai_state_t ePrevState;
	ai_state_t eState;

	if ( !self->stateLevel ) {
		self->iStateTime = level.time;
	}

	eState = eStartedState;
	i = 0;
	do {
		if ( ++i > AIS_COUNT ) {
			break;
		}
		ePrevState = self->eState[self->stateLevel];
		self->eState[self->stateLevel] = eState;
		eState = AIFuncTable[eState].pfnStart( self, ePrevState );
	} while ( eState );
}

/*
===============
Actor_FinishState
===============
*/
static void Actor_FinishState( actor_t *self, ai_state_t eNextState ) {
	AIFuncTable[self->eState[self->stateLevel]].pfnFinish( self, eNextState );
}

/*
===============
Actor_SuspendState
===============
*/
static void Actor_SuspendState( actor_t *self, ai_state_t eNextState ) {
	AIFuncTable[self->eState[self->stateLevel]].pfnSuspend( self, eNextState );
}

/*
===============
Actor_ResumeState
===============
*/
static void Actor_ResumeState( actor_t *self, ai_state_t ePrevState ) {
	ai_state_t eNextState;

	eNextState = AIFuncTable[self->eState[self->stateLevel]].pfnResume( self, ePrevState );
	if ( eNextState ) {
		Actor_FinishState( self, eNextState );
		Actor_StartState( self, eNextState );
	}
}

/*
===============
Actor_ThinkStateTransitions

Runs the queued state changes
===============
*/
static void Actor_ThinkStateTransitions( actor_t *self ) {
	int i;

	for ( i = 0; i < self->transitionCount; i++ ) {
		switch ( self->StateTransitions[i].eTransition ) {
		case AIS_TRANSITION_SET:
			Actor_FinishState( self, self->StateTransitions[i].eState );
			Actor_StartState( self, self->StateTransitions[i].eState );
			break;

		case AIS_TRANSITION_PUSH:
			Actor_SuspendState( self, self->StateTransitions[i].eState );
			self->stateLevel++;
			Actor_StartState( self, self->StateTransitions[i].eState );
			break;

		case AIS_TRANSITION_POP:
			Actor_FinishState( self, self->eState[self->stateLevel - 1] );
			self->stateLevel--;
			Actor_ResumeState( self, self->eState[self->stateLevel + 1] );
			break;
		}
	}

	self->transitionCount = 0;
	self->simulatedStateLevel = self->stateLevel;
	for ( i = 0; i <= self->stateLevel; i++ ) {
		self->eSimulatedState[i] = self->eState[i];
	}
}

/*
===============
Actor_NodeClaimRevoked

The sentient lost its claimed node: the states from the top of the stack down
get a chance to react
===============
*/
void Actor_NodeClaimRevoked( actor_t *self ) {
	int i;

	if ( self->sentient->pClaimedNode ) {
		for ( i = self->stateLevel; i >= 0; i-- ) {
			if ( AIFuncTable[self->eState[i]].pfnNodeClaimRevoked
				 && AIFuncTable[self->eState[i]].pfnNodeClaimRevoked( self ) ) {
				break;
			}
		}
	}

	if ( self->sentient->pDesiredChainPos ) {
		Sentient_SetDesiredChainNode( self->sentient, NULL );
	}
}

/*
===============
Actor_PreThink
===============
*/
void __stdcall Actor_PreThink( actor_t *self, qboolean bThreat ) {
	if ( self->pFavoriteEnemy ) {
		Actor_UpdateLastKnownPos( self, self->pFavoriteEnemy );
	}
	Actor_UpdateSight( self );
	Actor_UpdateThreat( self, bThreat );
}

/*
===============
Actor_PostThink
===============
*/
void Actor_PostThink( actor_t *self ) {
	Actor_UpdateAnimScript( self, qfalse );
	Actor_UpdateOriginAndAngles( self );
}

/*
===============
Actor_IsStateOnStack

On the stack the queued transitions will leave
===============
*/
qboolean Actor_IsStateOnStack( actor_t *self, ai_state_t eState ) {
	int i;

	for ( i = 0; i <= self->simulatedStateLevel; i++ ) {
		if ( self->eSimulatedState[i] == eState ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
===============
Actor_StateTransitionPending
===============
*/
qboolean Actor_StateTransitionPending( actor_t *self, ai_state_t eState ) {
	int i;

	for ( i = 0; i < self->transitionCount; i++ ) {
		if ( self->StateTransitions[i].eState == eState
			 && ( self->StateTransitions[i].eTransition == AIS_TRANSITION_SET
				  || self->StateTransitions[i].eTransition == AIS_TRANSITION_PUSH ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
===============
Actor_SimplifyStateTransitions

Merges the last two queued transitions while they combine; a dead actor
keeps only the first
===============
*/
static void Actor_SimplifyStateTransitions( actor_t *self ) {
	int eTransition;

	while ( self->transitionCount >= 2 ) {
		if ( !self->Physics.bIsAlive ) {
			self->transitionCount = 1;
			return;
		}

		eTransition = AIStateTransitionMerge[self->StateTransitions[self->transitionCount - 2].eTransition]
											[self->StateTransitions[self->transitionCount - 1].eTransition];
		if ( eTransition == -1 ) {
			return;
		}

		if ( !eTransition ) {
			self->transitionCount -= 2;
		} else {
			self->StateTransitions[self->transitionCount - 2].eTransition = ( ai_transition_t )eTransition;
			self->StateTransitions[self->transitionCount - 2].eState =
				self->StateTransitions[self->transitionCount - 1].eState;
			self->transitionCount--;
		}
	}
}

/*
===============
Actor_AllowedToPushState
===============
*/
static qboolean Actor_AllowedToPushState( actor_t *self, ai_state_t eState ) {
	int i;
	int j;

	for ( i = 1; i <= self->simulatedStateLevel; i++ ) {
		for ( j = 0; j < 5; j++ ) {
			if ( self->eSimulatedState[i] == AIStatePushBlockers[eState - AIS_PAIN][j] ) {
				return qfalse;
			}
		}
	}
	return qtrue;
}

/*
===============
Actor_PrepareToPushState

Pops the pushed states the new one replaces
===============
*/
static void Actor_PrepareToPushState( actor_t *self, ai_state_t eState ) {
	int i;
	int j;

	for ( i = 1; i <= self->simulatedStateLevel; i++ ) {
		for ( j = 0; j < 5; j++ ) {
			if ( self->eSimulatedState[i] == AIStatePushReplaces[eState - AIS_PAIN][j] ) {
				do {
					Actor_PopState( self );
				} while ( i <= self->simulatedStateLevel );
				return;
			}
		}
	}
}

/*
===============
Actor_SetState
===============
*/
void Actor_SetState( actor_t *self, ai_state_t eState ) {
	self->StateTransitions[self->transitionCount].eTransition = AIS_TRANSITION_SET;
	self->StateTransitions[self->transitionCount].eState = eState;
	self->transitionCount++;
	Actor_SimplifyStateTransitions( self );
	self->eSimulatedState[self->simulatedStateLevel] = eState;
}

/*
===============
Actor_PushState
===============
*/
qboolean Actor_PushState( actor_t *self, ai_state_t eState ) {
	if ( !Actor_AllowedToPushState( self, eState ) ) {
		return qfalse;
	}

	Actor_PrepareToPushState( self, eState );
	self->StateTransitions[self->transitionCount].eTransition = AIS_TRANSITION_PUSH;
	self->StateTransitions[self->transitionCount].eState = eState;
	self->transitionCount++;
	Actor_SimplifyStateTransitions( self );
	self->simulatedStateLevel++;
	self->eSimulatedState[self->simulatedStateLevel] = eState;
	return qtrue;
}

/*
===============
Actor_PopState
===============
*/
void Actor_PopState( actor_t *self ) {
	self->StateTransitions[self->transitionCount].eTransition = AIS_TRANSITION_POP;
	self->StateTransitions[self->transitionCount].eState = AIS_INVALID;
	self->transitionCount++;
	Actor_SimplifyStateTransitions( self );
	self->simulatedStateLevel--;
}

/*
===============
Actor_ForceState

Finishes the whole stack at once and sets eState in its place
===============
*/
void __stdcall Actor_ForceState( actor_t *self, ai_state_t eState ) {
	for ( ; self->stateLevel > 0; self->stateLevel-- ) {
		Actor_FinishState( self, eState );
	}

	self->transitionCount = 0;
	self->simulatedStateLevel = 0;
	Actor_SetState( self, eState );
}

/*
===============================================================================

THINKING

===============================================================================
*/

/*
===============
Actor_CallThink
===============
*/
static int Actor_CallThink( actor_t *self ) {
	gentity_t *ent;
	gentity_t *pCloseEnt;
	float fDistSqrd;
	float vDir[2];
	float vDelta[2];

	ent = self->ent;

	if ( self->transitionCount ) {
		Actor_ThinkStateTransitions( self );
	}

	pCloseEnt = self->pCloseEnt;
	if ( pCloseEnt ) {
		fDistSqrd = VectorDistanceSquared2D( ent->r.currentOrigin, pCloseEnt->r.currentOrigin );
		if ( fDistSqrd >= 1406.25f ) {
			if ( pCloseEnt->actor && pCloseEnt->actor->pCloseEnt == self->ent ) {
				pCloseEnt->actor->pCloseEnt = NULL;
			}
			self->pCloseEnt = NULL;
		} else if ( fDistSqrd >= 900.0f && !self->pPileUpActor ) {
			if ( ( self->eAnimMode == AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS || self->eAnimMode == AI_ANIM_MOVE_CODE )
				 && self->Path.wPathLen > 0 ) {
				Path_GetMovementDir2D( &self->Path, vDir );
				vDelta[0] = self->ent->r.currentOrigin[0] - pCloseEnt->r.currentOrigin[0];
				vDelta[1] = self->ent->r.currentOrigin[1] - pCloseEnt->r.currentOrigin[1];
				if ( vDir[1] * vDelta[1] + vDir[0] * vDelta[0] > 0 ) {
					self->eDesiredAnimMode = AI_ANIM_MOVE_CODE;
					self->pCloseEnt = NULL;
				}
			}
		}
	}

	return AIFuncTable[self->eState[self->stateLevel]].pfnThink( self );
}

/*
===============
Actor_CheckNotify

The notifies the animscripts wait on
===============
*/
static void Actor_CheckNotify( actor_t *self ) {
	sentient_t *sentient;
	pathnode_t *node;
	int nodenum;
	gentity_t *ent;

	if ( Actor_IsAtGoal( self, GOAL_RADIUS_FULL ) ) {
		sentient = self->sentient;
		self->bAtGoal = qtrue;
		if ( sentient->pClaimedNode || self->ScriptOrient.eMode || self->CodeOrient.eMode != AI_ORIENT_TO_GOAL
			 || Sentient_AngleSatisfiesGoal( sentient, self->ent->r.currentAngles[1] ) ) {
			Scr_Notify( self->ent, scr_const.goal, 0 );
		}
	} else {
		self->bAtGoal = qfalse;
	}

	if ( self->sentient->pEnemy ) {
		Scr_Notify( self->ent, scr_const.enemy, 0 );
		if ( self->sentientInfo[self->sentient->pEnemy - level.sentients].VisCache.bVisible ) {
			Scr_Notify( self->ent, scr_const.enemyvisible, 0 );
		} else {
			Scr_Notify( self->ent, scr_const.enemyhidden, 0 );
		}
		if ( self->eState[0] != AIS_EXPOSED || self->eSubState < 201 || self->eSubState > 210 ) {
			Scr_Notify( self->ent, scr_const.combat, 0 );
		}
	} else {
		Scr_Notify( self->ent, scr_const.noenemy, 0 );
		if ( self->eState[0] == AIS_NONCOMBAT ) {
			Scr_Notify( self->ent, scr_const.noncombat, 0 );
		}
	}

	if ( self->sentient->eTeam == TEAM_DEAD ) {
		Scr_Notify( self->ent, scr_const.death, 0 );
	}

	node = self->sentient->pClaimedNode;
	if ( node ) {
		nodenum = ( unsigned short )node->nodenum;
		Scr_AddEntity( self->ent );
		Scr_NotifyNum( nodenum, SCR_CLASS_PATHNODE, scr_const.claimed, 1 );
		ent = self->ent;
		if ( VectorDistanceSquared( ent->r.currentOrigin, node->vOrigin ) < 1.0f ) {
			Scr_AddEntity( ent );
			Scr_NotifyNum( nodenum, SCR_CLASS_PATHNODE, scr_const.occupied, 1 );
		}
	}
}

/*
===============
Actor_Think
===============
*/
void Actor_Think( gentity_t *self ) {
	actor_t *actor;
	sentient_t *sentient;
	sentient_t *goalSentient;
	int result;
	qboolean bMoved;

	if ( !g_ai.integer ) {
		self->nextthink = level.time + 50;
		return;
	}

	actor = self->actor;
	Actor_DecaySuppressionLines( actor );
	Sentient_UpdateGoalPos( self->sentient );

	sentient = self->sentient;
	if ( sentient->pGoalEnt ) {
		goalSentient = sentient->pGoalEnt->sentient;
		if ( goalSentient && goalSentient->eTeam == Sentient_EnemyTeam( sentient->eTeam ) ) {
			Actor_UpdateLastKnownPos( actor, goalSentient );
		}
	}

	do {
		result = Actor_CallThink( actor );
	} while ( result == 1 );

	bMoved = self->r.currentOrigin[0] != self->s.pos.trBase[0] || self->r.currentOrigin[1] != self->s.pos.trBase[1]
			 || self->r.currentOrigin[2] != self->s.pos.trBase[2] || self->r.currentAngles[0] != self->s.apos.trBase[0]
			 || self->r.currentAngles[1] != self->s.apos.trBase[1] || self->r.currentAngles[2] != self->s.apos.trBase[2];
	self->s.apos.trType = TR_INTERPOLATE;
	VectorCopy( self->r.currentAngles, self->s.apos.trBase );

	if ( bMoved ) {
		if ( BG_ActorIsProne( &actor->ProneInfo, level.time ) ) {
			Actor_UpdateProneInformation( actor, qtrue );
		}
		actor->sentient->bNearestNodeValid = qfalse;
		trap_LinkEntity( self );
		Actor_PostPhysics( &actor->Physics );
	} else if ( ( g_debugProneCheck.integer == 3 || g_debugProneCheck.integer == 4 )
				&& BG_ActorIsProne( &actor->ProneInfo, level.time ) ) {
		Actor_UpdateProneInformation( actor, qtrue );
	}

	Actor_UpdateLookAt( actor );

	if ( actor->delayedDeath && !Actor_IsStateOnStack( actor, AIS_NEGOTIATION )
		 && !Actor_IsStateOnStack( actor, AIS_SCRIPTEDANIM ) ) {
		G_Damage( self, NULL, NULL, NULL, self->r.currentOrigin, self->health + 1, 0, MOD_UNKNOWN, HITLOC_HEAD );
	}

	if ( result != 2 ) {
		Actor_CheckNotify( actor );
	} else {
		Actor_BecomeCorpse( self );
	}

	self->nextthink = level.time + 50;
}

/*
===============
Actor_CorpseThink
===============
*/
void Actor_CorpseThink( gentity_t *self ) {
	self->nextthink = level.time + 50;
	if ( self->tagInfo ) {
		G_GeneralLink( self );
	}
}

/*
===============
Actor_InterruptPoint
===============
*/
void Actor_InterruptPoint( actor_t *self ) {
	AIFuncTable[self->eState[self->stateLevel]].pfnInterruptPoint( self );
}

/*
===============
Actor_Touch
===============
*/
void Actor_Touch( gentity_t *self, gentity_t *other, int bTouched ) {
	AIFuncTable[self->actor->eState[self->actor->stateLevel]].pfnTouch( self->actor, other );
}

/*
===============
Actor_CheckArmor

While a scripted animation or a negotiation can't be interrupted, a deadly
blow leaves the actor at 1 health and kills it afterwards; returns the
damage absorbed
===============
*/
int Actor_CheckArmor( actor_t *self, int iDamage, int dflags ) {
	int iArmor;

	iArmor = 0;
	if ( iDamage >= self->ent->health && !self->allowDeath ) {
		if ( Actor_IsStateOnStack( self, AIS_SCRIPTEDANIM ) || Actor_IsStateOnStack( self, AIS_NEGOTIATION ) ) {
			iArmor = iDamage - self->ent->health + 1;
			self->delayedDeath = qtrue;
		}
	}
	return iArmor;
}

/*
===============
Actor_Pain
===============
*/
void Actor_Pain( gentity_t *self, gentity_t *attacker, int iDamage, const float *vPoint, int iMod,
				 const float *vDir, int hitLoc ) {
	actor_t *actor;

	actor = self->actor;
	actor->damageTaken = iDamage;
	actor->damageYaw = AngleNormalize180( vectoyaw( vDir ) - self->r.currentAngles[1] );
	VectorCopy( vDir, actor->damageDir );
	Scr_SetString( &actor->damageLocation, hitLocationConstStrings[hitLoc] );
	AIFuncTable[actor->eState[actor->stateLevel]].pfnPain( actor, attacker, iDamage, vPoint, iMod, vDir, hitLoc );

	self->enemy = attacker;
	if ( attacker->sentient ) {
		actor->sentientInfo[attacker->sentient - level.sentients].iLastAttackTime = level.time;
	}
	Actor_PushState( actor, AIS_PAIN );
}

/*
===============
Actor_Die
===============
*/
void Actor_Die( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage, int mod, int iWeapon,
				const float *vDir, int hitLoc ) {
	actor_t *actor;

	actor = self->actor;
	if ( actor->eState[actor->stateLevel] == AIS_DEATH ) {
		return;
	}

	actor->damageTaken = damage;
	VectorCopy( vDir, actor->damageDir );
	actor->damageYaw = AngleNormalize180( vectoyaw( vDir ) - self->r.currentAngles[1] );
	Scr_SetString( &actor->damageLocation, G_GetHitLocationString( hitLoc ) );
	Actor_ForceState( actor, AIS_DEATH );
	actor->Physics.bIsAlive = qfalse;
	self->enemy = attacker;
	Scr_SetString( &self->targetname, 0 );
}

/*
===============
Actor_EntInfo

g_entinfo: the actor's sight lines, goal and claimed node, and its state
printed over its head
===============
*/
void Actor_EntInfo( gentity_t *self ) {
	actor_t *actor;
	sentient_t *enemy;
	sentient_t *sentient;
	gentity_t *player;
	vis_cache_t *pCache;
	qboolean bDrawLines;
	float scale;
	float fDist;
	float fRange;
	float fLineHeight;
	float fFrac;
	const float *color;
	const char *name;
	const char *hit;
	int entnum;
	int i;
	vec3_t vEyePos;
	vec3_t vDir;
	vec3_t vEnemyEyePos;
	static int iBlinkTime;
	static vec4_t teamColors[TEAM_NUM_TEAMS] = {
		{ 1, 1, 1, 1 },
		{ 1, 0.4f, 0.4f, 1 },
		{ 0.5f, 0.5f, 1, 1 },
		{ 0, 1, 0, 1 },
		{ 0.5f, 0.5f, 0.5f, 1 },
	};
	static qboolean bBlink = qtrue;

	bDrawLines = qtrue;
	if ( !trap_DObjExists( self ) ) {
		return;
	}

	if ( g_entinfo.integer == 3 ) {
		bDrawLines = qfalse;
	}

	actor = self->actor;
	Actor_GetEyePosition( actor, vEyePos );

	if ( bDrawLines ) {
		enemy = self->sentient->pEnemy;
		if ( enemy ) {
			pCache = &actor->sentientInfo[enemy - level.sentients].VisCache;
			if ( !pCache->bVisible ) {
				color = colorRed;
			} else {
				color = colorGreen;
				if ( level.time - pCache->iLastUpdateTime > 250 ) {
					color = colorYellow;
				}
			}
			Sentient_GetEyePosition( enemy, vEnemyEyePos );
			G_DebugLine( vEyePos, vEnemyEyePos, color, 1, 0 );
		}
	}

	scale = g_entinfo_scale.value;
	player = G_Find( NULL, FOFS( classname ), scr_const.player );
	if ( player ) {
		vec3_t vDelta;

		VectorSubtract( player->client->ps.origin, self->r.currentOrigin, vDelta );
		fDist = VectorLength( vDelta );
		if ( g_entinfo_maxdist.value > 0 && fDist > g_entinfo_maxdist.value ) {
			return;
		}
		scale = fDist * scale * ( 1.0f / 384 );
	}

	if ( bDrawLines ) {
		G_DebugBox( self->r.absmin, self->r.absmax, colorMagenta, 1, 0 );
	}

	Actor_GetEyeDirection( actor, vDir );
	VectorMA( vEyePos, 48, vDir, vDir );
	if ( bDrawLines ) {
		G_DebugLine( vEyePos, vDir, colorBlue, 1, 0 );
	}

	// the orient mode's yaw and the desired angle
	{
		vec3_t vForward;
		float fYaw;

		if ( actor->ScriptOrient.eMode ) {
			fYaw = actor->ScriptOrient.fDesiredBodyYaw;
		} else {
			fYaw = actor->CodeOrient.fDesiredBodyYaw;
		}
		YawVectors( fYaw, vForward, NULL );
		VectorMA( vEyePos, 48, vForward, vForward );
		G_DebugLine( vEyePos, vForward, colorMagenta, 1, 0 );

		YawVectors( actor->fDesiredBodyYaw, vForward, NULL );
		VectorMA( vEyePos, 48, vForward, vForward );
		G_DebugLine( vEyePos, vForward, colorOrange, 1, 0 );
	}

	if ( bDrawLines ) {
		if ( actor->bDoLookAt || actor->fLookAtTurnAngle != 0 ) {
			vec4_t lineColor;
			vec3_t vDelta;
			vec3_t vLookAngles;
			vec3_t vEnd;
			float fYaw;

			fYaw = self->r.currentAngles[1];
			VectorSubtract( actor->vLookAtPos, vEyePos, vDelta );
			vectoangles( vDelta, vLookAngles );

			lineColor[0] = 1;
			lineColor[1] = 1;
			lineColor[2] = 0.25f;
			lineColor[3] = 0.5f;
			VectorCopy( actor->vLookAtPos, vEnd );
			vEnd[2] -= 2;
			G_DebugLine( vEyePos, vEnd, lineColor, 1, 0 );

			lineColor[3] = 0.75f;
			VectorSet( vEnd, 0, AngleNormalize360( fYaw - actor->fLookAtTurnAngle ), 0 );
			AngleVectors( vEnd, vDir, NULL, NULL );
			VectorMA( vEyePos, 20, vDir, vEnd );
			G_DebugLine( vEyePos, vEnd, lineColor, 1, 0 );

			lineColor[0] = 0.5f;
			lineColor[1] = 0.5f;
			lineColor[2] = 0;
			lineColor[3] = 0.75f;
			VectorSet( vEnd, 0, vLookAngles[1], 0 );
			AngleVectors( vEnd, vDir, NULL, NULL );
			VectorMA( vEyePos, 20, vDir, vEnd );
			G_DebugLine( vEyePos, vEnd, lineColor, 1, 0 );

			VectorSet( vEnd, 0, fYaw, 0 );
			AngleVectors( vEnd, vDir, NULL, NULL );
			VectorMA( vEyePos, 20, vDir, vEnd );
			G_DebugLine( vEyePos, vEnd, lineColor, 1, 0 );

			if ( AngleSubtract( fYaw, vLookAngles[1] ) > 0 ) {
				G_DebugArc( vEyePos, 16, vLookAngles[1], fYaw, lineColor, 1, 0 );
			} else {
				G_DebugArc( vEyePos, 16, fYaw, vLookAngles[1], lineColor, 1, 0 );
			}
		}

		if ( actor->pGrenade ) {
			G_DebugLine( vEyePos, actor->pGrenade->pos1, colorOrange, 1, 0 );
			G_DebugCircle( actor->pGrenade->pos1, qtrue, 8, colorOrange, 0, 0 );
			G_DebugCircle( actor->pGrenade->pos1, qtrue, actor->pGrenade->splashRadius, colorOrange, 0, 0 );
		}

		// the goal blinks
		{
			vec4_t goalColor;
			vec3_t vEnd;

			goalColor[3] = 1;
			if ( level.time > iBlinkTime ) {
				iBlinkTime = level.time + 1000;
				bBlink = !bBlink;
			}
			fFrac = ( float )( iBlinkTime - level.time ) / 1000;
			if ( bBlink ) {
				goalColor[0] = goalColor[1] = goalColor[2] = fFrac;
			} else {
				goalColor[0] = goalColor[1] = goalColor[2] = 1 - fFrac;
			}

			sentient = self->sentient;
			VectorCopy( sentient->vGoalPos, vEnd );
			vEnd[2] += 16;
			if ( !sentient->pDesiredChainPos ) {
				G_DebugLine( vEyePos, vEnd, goalColor, 0, 0 );
			}
			G_DebugCircle( vEnd, qtrue, self->sentient->fGoalRadius, goalColor, 1, 0 );
		}

		if ( self->sentient->pClaimedNode ) {
			G_DebugLine( vEyePos, self->sentient->pClaimedNode->vOrigin, colorBlue, 0, 0 );
		}
		sentient = self->sentient;
		if ( sentient->pClaimedNode && sentient->pDesiredChainPos ) {
			G_DebugLine( vEyePos, sentient->pDesiredChainPos->vOrigin, colorYellow, 0, 0 );
		} else if ( sentient->pDesiredChainPos ) {
			G_DebugLine( vEyePos, sentient->pDesiredChainPos->vOrigin, colorCyan, 0, 0 );
		}
	}

	// the text
	vEyePos[2] += scale * 120;
	if ( actor->sentient->eTeam >= TEAM_FREE && actor->sentient->eTeam < sizeof( teamColors ) / sizeof( teamColors[0] ) ) {
		color = teamColors[actor->sentient->eTeam];
	} else {
		color = colorYellow;
	}
	if ( self->targetname ) {
		name = SL_ConvertToString( self->targetname );
	} else {
		name = "<noname>";
	}
	trap_AddDebugString( vEyePos, color, entInfoTextScale * scale, va( "%i : %s : %i", self->s.number, name, self->health ) );

	enemy = actor->sentient->pEnemy;
	fRange = 0;
	if ( enemy ) {
		vec3_t vOrigin;
		vec3_t vEnemyOrigin;
		vec3_t vDelta;

		Sentient_GetOrigin( actor->sentient, vOrigin );
		Sentient_GetOrigin( enemy, vEnemyOrigin );
		VectorSubtract( vOrigin, vEnemyOrigin, vDelta );
		fRange = VectorLength( vDelta );
	}

	fLineHeight = scale * 12;
	vEyePos[2] -= fLineHeight;
	if ( enemy ) {
		color = colorRed;
	} else {
		color = colorYellow;
	}
	if ( actor->missCount ) {
		hit = "MISS";
	} else {
		hit = "HIT";
	}
	if ( !enemy ) {
		name = "no enemy";
	} else if ( enemy->ent->targetname ) {
		name = SL_ConvertToString( enemy->ent->targetname );
	} else {
		name = "<noname enemy>";
	}
	if ( !enemy ) {
		entnum = 0;
	} else {
		entnum = enemy->ent->s.number;
	}
	trap_AddDebugString( vEyePos, color, entInfoTextScale * scale, va( "%i : %s range: %.2f ac: %.2f %s %d", entnum, name, fRange,
															 actor->fLastAccuracy, hit, actor->missCount ) );

	vEyePos[2] -= fLineHeight;
	trap_AddDebugString( vEyePos, colorWhite, entInfoTextScale * scale,
						 va( "(%i)%i:%i = %s [%d] [%d]", actor->stateLevel, actor->eState[actor->stateLevel],
							 actor->eSubState, actor->pszDebugInfo, level.time - actor->iSubStateHoldTime,
							 level.time - actor->iSubStateTime ) );

	vEyePos[2] -= fLineHeight;
	if ( actor->pAnimScriptFunc ) {
		name = SL_ConvertToString( actor->pAnimScriptFunc->name );
	} else {
		name = "<none>";
	}
	trap_AddDebugString( vEyePos, colorWhite, entInfoTextScale * scale,
						 va( "script = %s  [%s]", name, SL_ConvertToString( actor->scriptState ) ) );

	vEyePos[2] -= fLineHeight;
	trap_AddDebugString( vEyePos, colorWhite, entInfoTextScale * scale,
						 va( "<-  %s [%s]", SL_ConvertToString( actor->lastScriptState ),
							 SL_ConvertToString( actor->stateChangeReason ) ) );

	vEyePos[2] -= fLineHeight;
	if ( actor->ScriptOrient.eMode && actor->ScriptOrient.eMode != actor->CodeOrient.eMode ) {
		color = colorRed;
	} else if ( actor->ScriptOrient.eMode ) {
		color = colorYellow;
	} else {
		color = colorGreen;
	}
	if ( actor->ScriptOrient.eMode ) {
		trap_AddDebugString( vEyePos, color, entInfoTextScale * scale,
							 va( "%s %s animscript oriented", orientModeNames[actor->ScriptOrient.eMode],
								 orientModeNames[actor->CodeOrient.eMode] ) );
	} else {
		trap_AddDebugString( vEyePos, color, entInfoTextScale * scale, orientModeNames[actor->CodeOrient.eMode] );
	}

	if ( actor->Path.wPathLen > 0 ) {
		vEyePos[2] -= fLineHeight;
		trap_AddDebugString( vEyePos, colorWhite, entInfoTextScale * scale, va( "has path" ) );
		if ( Actor_HasPath( actor ) && !Path_DistanceGreaterThan( &actor->Path, 128 ) ) {
			vEyePos[2] -= fLineHeight;
			trap_AddDebugString( vEyePos, colorWhite, entInfoTextScale * scale, va( "minDistForceFaceEnemy" ) );
		}
	}

	if ( Actor_IsSuppressed( actor ) ) {
		vEyePos[2] -= fLineHeight;
		trap_AddDebugString( vEyePos, colorRed, entInfoTextScale * scale, "Suppressed" );
	} else if ( Actor_IsMoveSuppressed( actor ) ) {
		vEyePos[2] -= fLineHeight;
		trap_AddDebugString( vEyePos, colorRed, entInfoTextScale * scale, "Move Suppressed" );
	}

	if ( actor->pPileUpActor ) {
		vEyePos[2] -= fLineHeight;
		trap_AddDebugString( vEyePos, colorWhite, entInfoTextScale * scale,
							 va( "blockee: %d, blocker: %d", actor->pPileUpActor->ent->s.number,
								 actor->pPileUpEnt->s.number ) );
	}

	if ( actor->pCloseEnt ) {
		vEyePos[2] -= fLineHeight;
		trap_AddDebugString( vEyePos, colorWhite, entInfoTextScale * scale, va( "close: %d", actor->pCloseEnt->s.number ) );
	}

	if ( actor->dontAvoidPlayer ) {
		vEyePos[2] -= fLineHeight;
		trap_AddDebugString( vEyePos, colorWhite, entInfoTextScale * scale, "dontavoidplayer" );
	}

	if ( !( actor->Physics.iTraceMask & CONTENTS_BODY ) ) {
		vEyePos[2] -= fLineHeight;
		trap_AddDebugString( vEyePos, colorWhite, entInfoTextScale * scale, "pushPlayer" );
	}
}

/*
===============================================================================

EYE AND MUZZLE

===============================================================================
*/

/*
===============
Actor_UpdateEyeInformation
===============
*/
void Actor_UpdateEyeInformation( actor_t *self ) {
	gentity_t *ent;
	float tagMatrix[4][4];

	if ( self->eyeInfo.iUpdateTime == level.time ) {
		return;
	}

	ent = self->ent;
	self->eyeInfo.iUpdateTime = level.time;
	if ( G_DObjGetWorldTagMatrix( ent, "BIP01 HEAD", tagMatrix[0] ) ) {
		VectorCopy( tagMatrix[3], self->eyeInfo.vPos );
		self->eyeInfo.vDir[0] = tagMatrix[1][0];
		self->eyeInfo.vDir[1] = tagMatrix[1][1];
		VectorNormalize2D( self->eyeInfo.vDir );
		self->eyeInfo.vDir[2] = 0;
	} else {
		Com_Printf( "Actor_UpdateEyeInformation: Actor dobj doesn't have BIP01 HEAD.\n" );
		self->eyeInfo.vPos[0] = self->ent->r.currentOrigin[0];
		self->eyeInfo.vPos[1] = self->ent->r.currentOrigin[1];
		self->eyeInfo.vPos[2] = self->ent->r.currentOrigin[2] + actorEyeHeight;
		VectorCopy( self->vLookForward, self->eyeInfo.vDir );
	}
}

/*
===============
Actor_GetEyePosition
===============
*/
void Actor_GetEyePosition( actor_t *self, vec3_t vEyePosOut ) {
	Actor_UpdateEyeInformation( self );
	VectorCopy( self->eyeInfo.vPos, vEyePosOut );
}

/*
===============
Actor_GetEyeDirection
===============
*/
void Actor_GetEyeDirection( actor_t *self, vec3_t vEyeDirOut ) {
	Actor_UpdateEyeInformation( self );
	VectorCopy( self->eyeInfo.vDir, vEyeDirOut );
}

/*
===============
Actor_GetEyeOffset
===============
*/
void __stdcall Actor_GetEyeOffset( actor_t *self, vec3_t vEyeOffsetOut ) {
	vEyeOffsetOut[0] = 0;
	vEyeOffsetOut[1] = 0;
	vEyeOffsetOut[2] = actorEyeHeight;
}

/*
===============
Actor_GetMuzzleInfo
===============
*/
qboolean __stdcall Actor_GetMuzzleInfo( actor_t *self, vec3_t vOriginOut, vec3_t vForwardOut ) {
	gentity_t *ent;
	int boneIndex;
	float tagMatrix[4][4];

	if ( self->muzzleInfo.iUpdateTime != level.time ) {
		ent = self->ent;
		boneIndex = trap_DObjGetBoneIndex( ent, "tag_flash" );
		if ( boneIndex >= 0 ) {
			G_DObjGetWorldBoneIndexMatrix( ent, boneIndex, tagMatrix[0] );
			self->muzzleInfo.iUpdateTime = level.time;
			VectorCopy( tagMatrix[3], self->muzzleInfo.vPos );
			VectorCopy( tagMatrix[0], self->muzzleInfo.vDir );
		} else {
			return qfalse;
		}
	}

	VectorCopy( self->muzzleInfo.vPos, vOriginOut );
	if ( vForwardOut ) {
		VectorCopy( self->muzzleInfo.vDir, vForwardOut );
	}
	return qtrue;
}

/*
===============
Actor_UpdateLastKnownPos
===============
*/
void Actor_UpdateLastKnownPos( actor_t *self, sentient_t *other ) {
	sentient_info_t *pInfo;

	pInfo = &self->sentientInfo[other - level.sentients];
	pInfo->iLastKnownPosTime = level.time;
	Sentient_GetOrigin( other, pInfo->vLastKnownPos );
	pInfo->bLastKnownNodeValid = other->bNearestNodeValid;
	pInfo->pLastKnownNode = other->pNearestNode;
	VectorCopy( self->ent->r.currentOrigin, pInfo->vLastKnownFrom );
}

/*
===============================================================================

MOVEMENT

===============================================================================
*/

/*
===============
Actor_InitMove
===============
*/
void Actor_InitMove( actor_t *self ) {
	gentity_t *ent;

	memset( &self->Physics, 0, sizeof( self->Physics ) );
	ent = self->ent;
	VectorClear( self->Physics.vOrigin );
	self->Physics.iEntNum = ent->s.number;
	self->Physics.ePhysicsType = 0;
	self->Physics.iMsec = 50;
	self->Physics.bIsAlive = qtrue;
	self->Physics.iTraceMask = MASK_ACTOR;
	self->Physics.iHitEntnum = ENTITYNUM_NONE;
	self->Physics.groundEntNum = ENTITYNUM_WORLD;
	VectorCopy( ent->r.mins, self->Physics.vMins );
	VectorCopy( ent->r.maxs, self->Physics.vMaxs );
}

/*
===============
Actor_IsDodgeEntity

Whether the path should go around the entity
===============
*/
static qboolean Actor_IsDodgeEntity( actor_t *self, int entnum ) {
	gentity_t *ent;

	ent = &level.gentities[entnum];
	if ( ent->sentient ) {
		return level.time < self->iTeamMoveDodgeTime;
	}
	if ( ent->flags & FL_PATHS_CONNECTED ) {
		return qfalse;
	}
	return self->Path.iPathTime > ent->iDisconnectTime;
}

/*
===============
Actor_PhysicsAndDodge

Moves along the path; an entity in the way that the path should go around is
dodged sideways along the blocking edge, twice at most
===============
*/
static qboolean Actor_PhysicsAndDodge( actor_t *self ) {
	vec3_t vVelocity;
	short groundEntNum;
	int iFootstepTime;
	qboolean bHasGroundPlane;
	float groundplaneSlope;
	int iDodge;
	int iHitEntnum;
	qboolean bBlocked;
	float *pDir;
	float vDelta[2];
	float fDodge;
	float fWishLength;
	int wPathLen;
	qboolean bAllowNegotiation;
	vec3_t vFinalGoal;

	VectorCopy( self->Physics.vVelocity, vVelocity );
	groundEntNum = self->Physics.groundEntNum;
	bHasGroundPlane = self->Physics.bHasGroundPlane;
	groundplaneSlope = self->Physics.groundplaneSlope;
	iFootstepTime = self->Physics.iFootstepTime;

	VectorCopy( self->ent->r.currentOrigin, self->Physics.vOrigin );
	if ( !Actor_Physics( &self->Physics ) ) {
		self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
		return qfalse;
	}

	if ( self->Physics.iHitEntnum == ENTITYNUM_NONE ) {
		self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
		return qtrue;
	}

	iDodge = 0;
	iHitEntnum = self->Physics.iHitEntnum;
	if ( !self->Physics.bHitStartSolid && Actor_IsDodgeEntity( self, iHitEntnum ) && Path_IsTrimmed( &self->Path ) ) {
		pDir = self->Path.pts[self->Path.wPathLen - 2].fDir2D;
		vDelta[0] = self->Path.vCurrPoint[0] - self->Physics.vHitOrigin[0];
		vDelta[1] = self->Path.vCurrPoint[1] - self->Physics.vHitOrigin[1];
		VectorNormalize2D( self->Physics.vHitNormal );
		fWishLength = (float)sqrt( self->Physics.vWishDelta[0] * self->Physics.vWishDelta[0]
								   + self->Physics.vWishDelta[1] * self->Physics.vWishDelta[1] ) * 0.75f;
		fDodge = fWishLength;
		if ( vDelta[0] * pDir[1] >= vDelta[1] * pDir[0] ) {
			if ( !( self->ent->flags & FL_DODGE_LEFT ) ) {
				self->Physics.vWishDelta[0] = -fDodge * self->Physics.vHitNormal[1];
				self->Physics.vWishDelta[1] = fDodge * self->Physics.vHitNormal[0];
			} else {
				self->Physics.vWishDelta[0] -= fDodge * self->Physics.vHitNormal[1] * 0.33f;
				self->Physics.vWishDelta[1] += fDodge * self->Physics.vHitNormal[0] * 0.33f;
			}
			iDodge = FL_DODGE_RIGHT;
		} else {
			if ( !( self->ent->flags & FL_DODGE_RIGHT ) ) {
				self->Physics.vWishDelta[0] = fDodge * self->Physics.vHitNormal[1];
				self->Physics.vWishDelta[1] = -( fDodge * self->Physics.vHitNormal[0] );
			} else {
				self->Physics.vWishDelta[0] += fDodge * self->Physics.vHitNormal[1] * 0.33f;
				self->Physics.vWishDelta[1] -= fDodge * self->Physics.vHitNormal[0] * 0.33f;
			}
			iDodge = FL_DODGE_LEFT;
		}

		VectorCopy( vVelocity, self->Physics.vVelocity );
		self->Physics.groundEntNum = groundEntNum;
		self->Physics.bHasGroundPlane = bHasGroundPlane;
		self->Physics.groundplaneSlope = groundplaneSlope;
		self->Physics.iFootstepTime = iFootstepTime;
		VectorCopy( self->ent->r.currentOrigin, self->Physics.vOrigin );
		if ( !Actor_Physics( &self->Physics ) ) {
			self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
			return qfalse;
		}

		if ( !self->Physics.bHitStartSolid && Actor_IsDodgeEntity( self, self->Physics.iHitEntnum ) ) {
			vDelta[0] = self->Path.vCurrPoint[0] - self->Physics.vHitOrigin[0];
			vDelta[1] = self->Path.vCurrPoint[1] - self->Physics.vHitOrigin[1];
			VectorNormalize2D( self->Physics.vHitNormal );
			fDodge = fWishLength * 0.75f;
			if ( vDelta[0] * pDir[1] >= vDelta[1] * pDir[0] ) {
				if ( !( self->ent->flags & FL_DODGE_LEFT ) ) {
					self->Physics.vWishDelta[0] = -fDodge * self->Physics.vHitNormal[1];
					self->Physics.vWishDelta[1] = fDodge * self->Physics.vHitNormal[0];
				} else {
					self->Physics.vWishDelta[0] -= fDodge * self->Physics.vHitNormal[1] * 0.33f;
					self->Physics.vWishDelta[1] += fDodge * self->Physics.vHitNormal[0] * 0.33f;
				}
				iDodge = FL_DODGE_RIGHT;
			} else {
				if ( !( self->ent->flags & FL_DODGE_RIGHT ) ) {
					self->Physics.vWishDelta[0] = fDodge * self->Physics.vHitNormal[1];
					self->Physics.vWishDelta[1] = -( fDodge * self->Physics.vHitNormal[0] );
				} else {
					self->Physics.vWishDelta[0] += fDodge * self->Physics.vHitNormal[1] * 0.33f;
					self->Physics.vWishDelta[1] -= fDodge * self->Physics.vHitNormal[0] * 0.33f;
				}
				iDodge = FL_DODGE_LEFT;
			}

			VectorCopy( vVelocity, self->Physics.vVelocity );
			self->Physics.groundEntNum = groundEntNum;
			self->Physics.bHasGroundPlane = bHasGroundPlane;
			self->Physics.groundplaneSlope = groundplaneSlope;
			self->Physics.iFootstepTime = iFootstepTime;
			VectorCopy( self->ent->r.currentOrigin, self->Physics.vOrigin );
			if ( !Actor_Physics( &self->Physics ) ) {
				self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
				return qfalse;
			}
		}
	}

	// switching sides counts as blocked
	if ( self->ent->flags & ( FL_DODGE_LEFT | FL_DODGE_RIGHT ) ) {
		bBlocked = iDodge && iDodge != ( self->ent->flags & ( FL_DODGE_LEFT | FL_DODGE_RIGHT ) );
		self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
	} else {
		bBlocked = qfalse;
	}
	self->ent->flags |= iDodge;

	if ( self->Physics.iHitEntnum != ENTITYNUM_NONE ) {
		if ( !bBlocked ) {
			bBlocked = Path_FailedLookahead( &self->Path );
			if ( !bBlocked ) {
				bBlocked = VectorDistanceSquared2D( self->Physics.vOrigin, self->ent->r.currentOrigin )
						   < actorBlockedMoveFrac * ( self->Physics.vWishDelta[0] * self->Physics.vWishDelta[0]
													  + self->Physics.vWishDelta[1] * self->Physics.vWishDelta[1] );
			}
		}

		if ( level.gentities[iHitEntnum].sentient || level.gentities[self->Physics.iHitEntnum].sentient ) {
			self->Path.wDodgeEntity = level.gentities[iHitEntnum].sentient ? iHitEntnum : self->Physics.iHitEntnum;
			if ( !self->Path.wDodgeCount ) {
				self->Path.wDodgeCount = -1;
			}
			if ( bBlocked ) {
				if ( !level.gentities[iHitEntnum].sentient ) {
					return qtrue;
				}
			} else {
				self->Physics.iHitEntnum = ENTITYNUM_NONE;
				return qtrue;
			}
		} else if ( bBlocked ) {
			vec3_t vStart;

			// look for another way to the same goal
			wPathLen = self->Path.wPathLen;
			bAllowNegotiation = Path_AllowsObstacleNegotiation( &self->Path );
			VectorCopy( self->Path.pts[0].vOrigPoint, vStart );
			VectorCopy( self->Path.vFinalGoal, vFinalGoal );
			Actor_ClearPath( self );
			Actor_FindPath( self, vStart, 0, qfalse, bAllowNegotiation );
			VectorCopy( vFinalGoal, self->Path.vFinalGoal );
			if ( wPathLen == self->Path.wPathLen ) {
				return qfalse;
			}
		}
	}

	self->Physics.iHitEntnum = iHitEntnum;
	return qtrue;
}

/*
===============
Actor_MoveAwayNoWorse

Whether the move got no closer to the other actors than 30 units, except
those already that close; flags those as close to this one
===============
*/
static qboolean Actor_MoveAwayNoWorse( actor_t *self ) {
	int i;
	actor_t *other;
	gentity_t *ent;
	qboolean bNoWorse;

	bNoWorse = qtrue;
	for ( i = 0; i < MAX_ACTORS; i++ ) {
		other = &level.actors[i];
		if ( other->iUseTime < 0 || other == self ) {
			continue;
		}
		ent = other->ent;
		if ( ent == self->pCloseEnt ) {
			continue;
		}
		if ( VectorDistanceSquared2D( self->Physics.vOrigin, ent->r.currentOrigin ) >= 900.0f ) {
			continue;
		}
		if ( VectorDistanceSquared2D( self->ent->r.currentOrigin, ent->r.currentOrigin ) < 900.0f ) {
			continue;   // already that close
		}
		if ( !other->pCloseEnt ) {
			other->pCloseEnt = self->ent;
		}
		bNoWorse = qfalse;
	}
	return bNoWorse;
}

/*
===============
Actor_PhysicsMoveAway

Steps away from pCloseEnt, dodging sideways when blocked
===============
*/
static qboolean Actor_PhysicsMoveAway( actor_t *self ) {
	vec3_t vVelocity;
	short groundEntNum;
	int iFootstepTime;
	qboolean bHasGroundPlane;
	float groundplaneSlope;
	gentity_t *pCloseEnt;
	float vAwayDir[2];
	float fDist;
	float fDistSqrd;
	float fDeltaSqrd;
	float fDelta;
	int iDodge;
	float rotation[2];
	vec3_t vDelta;

	pCloseEnt = self->pCloseEnt;
	VectorCopy( self->Physics.vVelocity, vVelocity );
	groundEntNum = self->Physics.groundEntNum;
	bHasGroundPlane = self->Physics.bHasGroundPlane;
	groundplaneSlope = self->Physics.groundplaneSlope;
	iFootstepTime = self->Physics.iFootstepTime;

	VectorCopy( self->ent->r.currentOrigin, self->Physics.vOrigin );
	vAwayDir[0] = self->Physics.vOrigin[0] - pCloseEnt->r.currentOrigin[0];
	vAwayDir[1] = self->Physics.vOrigin[1] - pCloseEnt->r.currentOrigin[1];
	fDist = VectorNormalize2D( vAwayDir );
	if ( fDist == 0 ) {
		vAwayDir[0] = 2.0f * ( ( float )rand() / 32768.0f ) - 1.0f;
		vAwayDir[1] = 2.0f * ( ( float )rand() / 32768.0f ) - 1.0f;
		VectorNormalize2D( vAwayDir );
	}
	fDistSqrd = fDist * fDist;

	Actor_GetAnimDeltas( self, rotation, vDelta );
	fDeltaSqrd = vDelta[0] * vDelta[0] + vDelta[1] * vDelta[1];
	if ( fDeltaSqrd < 2.2500002f ) {
		fDeltaSqrd = 2.2500002f;
	}
	fDelta = sqrt( fDeltaSqrd );
	self->Physics.vWishDelta[0] = fDelta * vAwayDir[0];
	self->Physics.vWishDelta[1] = fDelta * vAwayDir[1];
	if ( !Actor_Physics( &self->Physics ) ) {
		self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
		return qfalse;
	}

	if ( VectorDistanceSquared2D( self->Physics.vOrigin, pCloseEnt->r.currentOrigin ) > fDistSqrd ) {
		if ( VectorDistanceSquared2D( self->Physics.vOrigin, self->ent->r.currentOrigin ) > fDeltaSqrd * 0.25f
			 && Actor_MoveAwayNoWorse( self ) ) {
			self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
			return qtrue;
		}
	}

	if ( self->Physics.groundEntNum == ENTITYNUM_NONE ) {
		return qtrue;
	}

	if ( self->Physics.iHitEntnum != ENTITYNUM_NONE ) {
		VectorNormalize2D( self->Physics.vHitNormal );
		fDelta *= 0.75f;
		if ( vAwayDir[1] * self->Physics.vHitNormal[0] >= vAwayDir[0] * self->Physics.vHitNormal[1] ) {
			if ( !( self->ent->flags & FL_DODGE_LEFT ) ) {
				self->Physics.vWishDelta[0] = -fDelta * self->Physics.vHitNormal[1];
				self->Physics.vWishDelta[1] = fDelta * self->Physics.vHitNormal[0];
			} else {
				self->Physics.vWishDelta[0] -= fDelta * self->Physics.vHitNormal[1] * 0.33f;
				self->Physics.vWishDelta[1] += fDelta * self->Physics.vHitNormal[0] * 0.33f;
			}
			iDodge = FL_DODGE_RIGHT;
		} else {
			if ( !( self->ent->flags & FL_DODGE_RIGHT ) ) {
				self->Physics.vWishDelta[0] = fDelta * self->Physics.vHitNormal[1];
				self->Physics.vWishDelta[1] = -fDelta * self->Physics.vHitNormal[0];
			} else {
				self->Physics.vWishDelta[0] += fDelta * self->Physics.vHitNormal[1] * 0.33f;
				self->Physics.vWishDelta[1] -= fDelta * self->Physics.vHitNormal[0] * 0.33f;
			}
			iDodge = FL_DODGE_LEFT;
		}

		VectorCopy( vVelocity, self->Physics.vVelocity );
		self->Physics.groundEntNum = groundEntNum;
		self->Physics.bHasGroundPlane = bHasGroundPlane;
		self->Physics.groundplaneSlope = groundplaneSlope;
		self->Physics.iFootstepTime = iFootstepTime;
		VectorCopy( self->ent->r.currentOrigin, self->Physics.vOrigin );
		if ( !Actor_Physics( &self->Physics ) ) {
			self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
			return qfalse;
		}

		if ( VectorDistanceSquared2D( self->Physics.vOrigin, pCloseEnt->r.currentOrigin ) > fDistSqrd
			 && VectorDistanceSquared2D( self->Physics.vOrigin, self->ent->r.currentOrigin ) > fDeltaSqrd * 0.140625f
			 && Actor_MoveAwayNoWorse( self ) ) {
			self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
			self->ent->flags |= iDodge;
			return qtrue;
		}

		if ( self->Physics.iHitEntnum != ENTITYNUM_NONE ) {
			VectorNormalize2D( self->Physics.vHitNormal );
			fDelta *= 0.75f;
			if ( vAwayDir[1] * self->Physics.vHitNormal[0] >= vAwayDir[0] * self->Physics.vHitNormal[1] ) {
				if ( !( self->ent->flags & FL_DODGE_LEFT ) ) {
					self->Physics.vWishDelta[0] = -fDelta * self->Physics.vHitNormal[1];
					self->Physics.vWishDelta[1] = fDelta * self->Physics.vHitNormal[0];
				} else {
					self->Physics.vWishDelta[0] -= fDelta * self->Physics.vHitNormal[1] * 0.33f;
					self->Physics.vWishDelta[1] += fDelta * self->Physics.vHitNormal[0] * 0.33f;
				}
				iDodge = FL_DODGE_RIGHT;
			} else {
				if ( !( self->ent->flags & FL_DODGE_RIGHT ) ) {
					self->Physics.vWishDelta[0] = fDelta * self->Physics.vHitNormal[1];
					self->Physics.vWishDelta[1] = -fDelta * self->Physics.vHitNormal[0];
				} else {
					self->Physics.vWishDelta[0] += fDelta * self->Physics.vHitNormal[1] * 0.33f;
					self->Physics.vWishDelta[1] -= fDelta * self->Physics.vHitNormal[0] * 0.33f;
				}
				iDodge = FL_DODGE_LEFT;
			}

			VectorCopy( vVelocity, self->Physics.vVelocity );
			self->Physics.groundEntNum = groundEntNum;
			self->Physics.bHasGroundPlane = bHasGroundPlane;
			self->Physics.groundplaneSlope = groundplaneSlope;
			self->Physics.iFootstepTime = iFootstepTime;
			VectorCopy( self->ent->r.currentOrigin, self->Physics.vOrigin );
			if ( !Actor_Physics( &self->Physics ) ) {
				self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
				return qfalse;
			}

			if ( VectorDistanceSquared2D( self->Physics.vOrigin, pCloseEnt->r.currentOrigin ) > fDistSqrd
				 && VectorDistanceSquared2D( self->Physics.vOrigin, self->ent->r.currentOrigin ) > fDeltaSqrd * 0.0791015625f
				 && Actor_MoveAwayNoWorse( self ) ) {
				self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
				self->ent->flags |= iDodge;
				return qtrue;
			}
		}
	}

	// stay put
	self->Physics.iHitEntnum = pCloseEnt->s.number;
	if ( pCloseEnt->actor && !pCloseEnt->actor->pCloseEnt ) {
		pCloseEnt->actor->pCloseEnt = self->ent;
	}
	self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
	VectorClear( self->Physics.vVelocity );
	self->Physics.groundEntNum = groundEntNum;
	self->Physics.bHasGroundPlane = bHasGroundPlane;
	self->Physics.groundplaneSlope = groundplaneSlope;
	self->Physics.iFootstepTime = iFootstepTime;
	VectorCopy( self->ent->r.currentOrigin, self->Physics.vOrigin );
	return qtrue;
}

/*
===============
Actor_DoMove
===============
*/
void Actor_DoMove( actor_t *self ) {
	short groundEntNum;
	vec3_t vForward;
	vec3_t vRight;
	vec3_t vWishDelta;
	vec3_t vOrigin;
	pathsort_t nodes[64];
	int nodeCount;
	int i;
	pathnode_t *pBestNode;
	float fBestDistSqrd;
	float fDistSqrd;
	float fHeight;
	qboolean bMoved;

	groundEntNum = self->Physics.groundEntNum;

	// the wished move is in the actor's frame
	switch ( self->Physics.ePhysicsType ) {
	case 1:
		break;
	default:
		YawVectors( self->fDesiredBodyYaw, vForward, vRight );
		VectorCopy( self->Physics.vWishDelta, vWishDelta );
		VectorScale( vForward, vWishDelta[0], self->Physics.vWishDelta );
		VectorMA( self->Physics.vWishDelta, -vWishDelta[1], vRight, self->Physics.vWishDelta );
		self->Physics.vWishDelta[2] += vWishDelta[2];
		break;
	}

	self->Physics.fGravity = g_gravity.value;

	if ( self->eAnimMode == AI_ANIM_MOVE_CODE && self->Path.wPathLen > 0 ) {
		goto pathMove;
	}

	if ( self->eAnimMode == AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS && self->pCloseEnt ) {
		bMoved = Actor_PhysicsMoveAway( self );
		if ( !bMoved && self->Path.wPathLen > 0 ) {
			self->eAnimMode = AI_ANIM_MOVE_CODE;
pathMove:
			if ( !Actor_PhysicsAndDodge( self ) || self->sentient->bNearestNodeBad
				 || ( self->Path.lookaheadDir[2] > 4.0f && self->Physics.vWishDelta[2] > 0
					  && self->Physics.vOrigin[2] <= self->ent->r.currentOrigin[2] ) ) {
				// can't follow the path: go through
				VectorAdd( self->ent->r.currentOrigin, self->Physics.vWishDelta, self->Physics.vOrigin );
				self->Physics.vVelocity[2] = 0;
				self->Path.wDodgeEntity = ENTITYNUM_NONE;
				if ( self->Path.fLookaheadAmount < 64.0f ) {
					self->Path.fLookaheadAmount = 64.0f;
				}
			}
			goto done;
		}
	} else {
		self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
		VectorCopy( self->ent->r.currentOrigin, self->Physics.vOrigin );
		bMoved = Actor_Physics( &self->Physics );
	}

	if ( bMoved ) {
		goto done;
	}

	// stuck: settle on the height of the nearest node
	VectorCopy( self->ent->r.currentOrigin, vOrigin );
	nodeCount = Path_NodesInCylinder( self->ent->r.currentOrigin, 384.0f, 128.0f, nodes, 64, -1 );
	pBestNode = NULL;
	fBestDistSqrd = FLT_MAX;
	for ( i = 0; i < nodeCount; i++ ) {
		fDistSqrd = VectorDistanceSquared( vOrigin, nodes[i].node->vOrigin );
		if ( fBestDistSqrd < fDistSqrd ) {
			continue;
		}
		fBestDistSqrd = fDistSqrd;
		pBestNode = nodes[i].node;
	}

	if ( pBestNode ) {
		fHeight = pBestNode->vOrigin[2] - self->ent->r.currentOrigin[2];
		if ( fHeight > 8.0f ) {
			fHeight = 8.0f;
		} else if ( fHeight < 0 ) {
			if ( fHeight < -18.0f ) {
				fHeight = -8.0f;
			} else {
				fHeight = 0;
			}
		}
		self->Physics.vOrigin[0] = self->ent->r.currentOrigin[0];
		self->Physics.vOrigin[1] = self->ent->r.currentOrigin[1];
		self->Physics.vOrigin[2] = self->ent->r.currentOrigin[2] + fHeight;
		self->Physics.vVelocity[2] = 0;
	}

done:
	VectorCopy( self->Physics.vOrigin, self->ent->r.currentOrigin );
	self->Physics.ePhysicsType = 0;
	self->ent->s.groundEntityNum = self->Physics.groundEntNum;
	if ( groundEntNum != self->Physics.groundEntNum ) {
		Scr_Notify( self->ent, scr_const.groundEntChanged, 0 );
	}
}

/*
===============
Actor_UpdateProneInformation

Blends the prone anims for the ground pitch under the body
===============
*/
void Actor_UpdateProneInformation( actor_t *self, qboolean bDoProneCheck ) {
	XAnimTree *tree;
	float fDiff;
	float fLowWeight;
	float fLevelWeight;
	float fHighWeight;
	vec3_t vPos;

	if ( bDoProneCheck ) {
		self->bProneOK = BG_CheckProneValid( self->ent->s.number, self->ent->r.currentOrigin, actorMaxs[0], 24.0f,
											 self->ent->r.currentAngles[1], &self->ProneInfo.fBodyHeight,
											 &self->ProneInfo.fTorsoPitch, &self->ProneInfo.fWaistPitch, qtrue, qtrue,
											 NULL, trap_TraceCapsule, trap_Trace, qtrue );
	} else {
		self->fProneLastDiff = 360.0f;
	}

	fDiff = AngleSubtract( self->ProneInfo.fWaistPitch, self->ProneInfo.fTorsoPitch );
	if ( g_debugProneCheck.integer == 4 ) {
		fDiff = ( float )sin( ( self - level.actors ) + level.time * 0.004f ) * 45.0f;
	}

	if ( self->fProneLastDiff != fDiff ) {
		tree = g_scr_data.actorXAnimTrees[self - level.actors];
		fLowWeight = 0;
		fHighWeight = 0;
		if ( fDiff < 0 ) {
			fLowWeight = fDiff * self->fInvProneAnimLowPitch;
			if ( fLowWeight > 0.99f ) {
				fLowWeight = 0.99f;
			}
			fLevelWeight = 1.0f - fLowWeight;
		} else {
			fHighWeight = fDiff * self->fInvProneAnimHighPitch;
			if ( fHighWeight > 0.99f ) {
				fHighWeight = 0.99f;
			}
			fLevelWeight = 1.0f - fHighWeight;
		}
		trap_XAnimSetGoalWeight( tree, self->animProneLow, fLowWeight, 0.05f, 1.0f, 0, 0 );
		trap_XAnimSetGoalWeight( tree, self->animProneLevel, fLevelWeight, 0.05f, 1.0f, 0, 0 );
		trap_XAnimSetGoalWeight( tree, self->animProneHigh, fHighWeight, 0.05f, 1.0f, 0, 0 );
		self->fProneLastDiff = fDiff;

		if ( g_debugProneCheck.integer ) {
			vPos[0] = self->ent->r.currentOrigin[0];
			vPos[1] = self->ent->r.currentOrigin[1];
			vPos[2] = self->ent->r.currentOrigin[2] + 32.0f;
			trap_AddDebugString( vPos, colorWhite, 0.4f,
								 va( "%.1f(%.2f, %.2f,%.2f)", fDiff, fLowWeight, fLevelWeight, fHighWeight ) );
		}
	} else if ( g_debugProneCheck.integer ) {
		vPos[0] = self->ent->r.currentOrigin[0];
		vPos[1] = self->ent->r.currentOrigin[1];
		vPos[2] = self->ent->r.currentOrigin[2] + 32.0f;
		trap_AddDebugString( vPos, colorWhite, 0.4f, va( "%.1f", fDiff ) );
	}
}

/*
===============
actor_controller

Pitches and lowers the body of a prone actor
===============
*/
void actor_controller( gentity_t *self, int *partBits ) {
	actor_prone_info_t *pInfo;
	int boneIndex;
	float fFrac;
	DObjAnimMat *mat;

	pInfo = &self->actor->ProneInfo;
	if ( !BG_ActorIsProne( pInfo, level.time ) ) {
		return;
	}

	boneIndex = trap_DObjGetBoneIndex( self, "tag_origin" );
	if ( boneIndex < 0 ) {
		Com_Printf( "actor (entnum %d) does not have a tag_origin\n", self->s.number );
		return;
	}

	if ( !trap_DObjSetRotTransIndex( self, partBits, boneIndex ) ) {
		return;
	}

	fFrac = BG_GetActorProneFraction( pInfo, level.time );
	mat = &trap_DObjGetRotTransArray( self )[boneIndex];
	PitchToQuaternion( mat->quat, fFrac * pInfo->fTorsoPitch );
	mat->weight = 0;
	mat->trans[0] = 0;
	mat->trans[1] = 0;
	mat->trans[2] = fFrac * pInfo->fBodyHeight;
}

/*
===============================================================================

GOALS AND PATHS

===============================================================================
*/

/*
===============
compare_node_sort
===============
*/
static int compare_node_sort( const void *pe1, const void *pe2 ) {
	float fDiff;

	fDiff = ( ( const pathsort_t * )pe1 )->metric - ( ( const pathsort_t * )pe2 )->metric;
	if ( fDiff < 0 ) {
		return -1;
	}
	return fDiff > 0;
}

/*
===============
Actor_GetPotentialNodeList

The nodes around vOrigin the actor could take, best (lowest metric) last in
pPotentialNodes
===============
*/
void __stdcall Actor_GetPotentialNodeList( actor_t *self, int typeFlags, const vec3_t vOrigin, float fMaxDist, float fMaxHeight,
								 qboolean ( __fastcall *pfnFilter )( actor_t *self, const pathnode_t *node ),
								 float ( __fastcall *pfnMetric )( actor_t *self, const pathnode_t *node ) ) {
	pathsort_t nodes[256];
	int nodeCount;
	int validCount;
	int i;

	nodeCount = Path_NodesInCylinder( vOrigin, fMaxDist, fMaxHeight, nodes, 256, typeFlags );
	if ( pfnFilter ) {
		for ( validCount = 0; validCount < nodeCount; ) {
			if ( !pfnFilter( self, nodes[validCount].node ) || !Path_CanClaimNode( nodes[validCount].node, self->sentient ) ) {
				nodeCount--;
				nodes[validCount] = nodes[nodeCount];
			} else {
				nodes[validCount].metric = pfnMetric( self, nodes[validCount].node );
				validCount++;
			}
		}
	} else {
		for ( validCount = 0; validCount < nodeCount; ) {
			if ( !Path_CanClaimNode( nodes[validCount].node, self->sentient ) ) {
				nodeCount--;
				nodes[validCount] = nodes[nodeCount];
			} else {
				nodes[validCount].metric = pfnMetric( self, nodes[validCount].node );
				validCount++;
			}
		}
	}

	qsort( nodes, nodeCount, sizeof( nodes[0] ), compare_node_sort );

	if ( ( unsigned )nodeCount > 10 ) {
		nodeCount = 10;
	}
	for ( i = 0; i < nodeCount; i++ ) {
		self->pPotentialNodes[i] = nodes[nodeCount - 1 - i].node;
	}
	self->iPotentialNodeCount = nodeCount;
}

/*
===============
Actor_PointSatisfiesGoal
===============
*/
qboolean __stdcall Actor_PointSatisfiesGoal( actor_t *self, const vec3_t vPoint, float fGoalRadiusSqrd ) {
	sentient_t *sentient;
	vec3_t vDelta;

	sentient = self->sentient;
	VectorSubtract( vPoint, sentient->vGoalPos, vDelta );
	if ( vDelta[2] * vDelta[2] > 6400.0f ) {
		return qfalse;
	}
	if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] > fGoalRadiusSqrd ) {
		return qfalse;
	}
	return qtrue;
}

/*
===============
Actor_NodeSatisfiesGoal
===============
*/
qboolean Actor_NodeSatisfiesGoal( actor_t *self, const pathnode_t *node ) {
	sentient_t *sentient;
	vec3_t vDelta;

	sentient = self->sentient;
	VectorSubtract( node->vOrigin, sentient->vGoalPos, vDelta );
	if ( vDelta[2] * vDelta[2] > 6400.0f ) {
		return qfalse;
	}
	if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] > sentient->fGoalRadiusSqrd ) {
		return qfalse;
	}
	return qtrue;
}

/*
===============
Actor_UnclaimedNode

A node someone else may want: not the actor's own, unless it isn't standing
on it
===============
*/
qboolean __fastcall Actor_UnclaimedNode( actor_t *self, const pathnode_t *node ) {
	vec3_t vDelta;

	if ( node == self->sentient->pClaimedNode ) {
		return qfalse;
	}
	VectorSubtract( self->ent->r.currentOrigin, node->vOrigin, vDelta );
	if ( DotProduct( vDelta, vDelta ) < 256.0f ) {
		return qfalse;
	}
	return qtrue;
}

/*
===============
Actor_PickGoalRadius
===============
*/
static float __stdcall Actor_PickGoalRadius( actor_t *self, goalRadiusCheck eCheck ) {
	sentient_t *sentient;

	sentient = self->sentient;
	if ( sentient->pEnemy && self->eSimulatedState[0] != AIS_NONCOMBAT ) {
		return ( !self->pCloseEnt || sentient->fGoalRadius > 30.0f ) ? sentient->fGoalRadius : 30.0f;
	}

	// following a friend along a chain
	if ( sentient->pGoalEnt && sentient->pGoalEnt->sentient
		 && sentient->pGoalEnt->sentient->eTeam != Sentient_EnemyTeam( sentient->eTeam ) && sentient->pDesiredChainPos
		 && !self->goalRadiusOnly ) {
		return 0;
	}

	if ( eCheck == GOAL_RADIUS_FULL ) {
		return sentient->fGoalRadius;
	}
	return self->fPathEndRadius;
}

/*
===============
Actor_IsAtGoal
===============
*/
qboolean Actor_IsAtGoal( actor_t *self, goalRadiusCheck eCheck ) {
	float fRadius;
	sentient_t *sentient;
	vec3_t vFinalGoal;

	fRadius = Actor_PickGoalRadius( self, eCheck );
	if ( !Actor_PointSatisfiesGoal( self, self->ent->r.currentOrigin, fRadius * fRadius ) ) {
		return qfalse;
	}

	sentient = self->sentient;
	if ( self->Path.wPathLen > 0 ) {
		// the path still leads to the goal: it isn't reached until the path is short
		Path_GetFinalGoal( &self->Path, vFinalGoal );
		if ( vFinalGoal[0] == sentient->vGoalPos[0] && vFinalGoal[1] == sentient->vGoalPos[1]
			 && vFinalGoal[2] == sentient->vGoalPos[2]
			 && Path_DistanceGreaterThan( &self->Path, sentient->fGoalRadius + sentient->fGoalRadius ) ) {
			return qfalse;
		}
	}
	return qtrue;
}

/*
===============
Actor_FindPathToGoal
===============
*/
void __stdcall Actor_FindPathToGoal( actor_t *self, float fWithinDist, qboolean bSuppressable,
						   qboolean bAllowNegotiationLinks ) {
	float fRadius;
	sentient_t *sentient;
	vec3_t vDelta;

	if ( self->Path.wPathLen <= 0 ) {
		if ( level.gentities[self->Physics.iHitEntnum].sentient || level.time < self->iTeamMoveWaitTime ) {
			return;
		}
	}

	fRadius = Actor_PickGoalRadius( self, GOAL_RADIUS_PATH_END );
	sentient = self->sentient;
	VectorSubtract( sentient->vGoalPos, self->ent->r.currentOrigin, vDelta );
	if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] > fRadius * fRadius || vDelta[2] * vDelta[2] > 6400.0f ) {
		Actor_FindPath( self, sentient->vGoalPos, fWithinDist, bSuppressable, bAllowNegotiationLinks );
	}
}

/*
===============
Actor_ExistsPathToGoal
===============
*/
qboolean Actor_ExistsPathToGoal( actor_t *self, const vec3_t vGoalPos ) {
	float fRadius;
	sentient_t *sentient;
	vec3_t vDelta;
	path_t path;

	fRadius = Actor_PickGoalRadius( self, GOAL_RADIUS_PATH_END );
	VectorSubtract( vGoalPos, self->ent->r.currentOrigin, vDelta );
	if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] <= fRadius * fRadius && vDelta[2] * vDelta[2] <= 6400.0f ) {
		return qtrue;
	}

	sentient = self->sentient;
	if ( !sentient->pNearestNode ) {
		return qtrue;
	}

	Actor_CopyPath( self, &path );
	return Path_FindPathFrom( &path, sentient->eTeam, sentient->pNearestNode, self->ent->r.currentOrigin, vGoalPos,
							  qtrue );
}

/*
===============
Actor_SetPathEndRadius
===============
*/
void __stdcall Actor_SetPathEndRadius( actor_t *self, float fRadius ) {
	self->fPathEndRadius = fRadius;
	self->fPathEndRadiusSqrd = fRadius * fRadius;
}

/*
===============
Actor_FindPath
===============
*/
void __stdcall Actor_FindPath( actor_t *self, const vec3_t vGoalPos, float fWithinDist, qboolean bSuppressable,
					 qboolean bAllowNegotiationLinks ) {
	int iPlaneCount;
	pathnode_t *pNodeFrom;
	float fDist[MAX_SUPPRESSION_LINES];
	float vNormal[MAX_SUPPRESSION_LINES][2];

	if ( self->ent->tagInfo ) {
		Actor_ClearPath( self );
		return;
	}

	if ( Actor_HasPath( self ) ) {
		if ( !Path_NeedsReevaluation( &self->Path, vGoalPos, fWithinDist ) ) {
			return;
		}
		Actor_ClearPath( self );
	}

	if ( bSuppressable ) {
		iPlaneCount = Actor_GetSuppressionPlanes( self, vNormal, fDist );
	} else {
		iPlaneCount = 0;
	}

	pNodeFrom = Sentient_NearestNode( self->sentient, vNormal, fDist, iPlaneCount );
	if ( !pNodeFrom ) {
		return;
	}

	if ( iPlaneCount ) {
		Path_FindPathFromNotCrossPlanes( &self->Path, self->sentient->eTeam, pNodeFrom, self->ent->r.currentOrigin,
										 vGoalPos, vNormal, fDist, iPlaneCount, bAllowNegotiationLinks );
	} else {
		Path_FindPathFrom( &self->Path, self->sentient->eTeam, pNodeFrom, self->ent->r.currentOrigin, vGoalPos,
						   bAllowNegotiationLinks );
	}
}

/*
===============
Actor_FindPathToNode
===============
*/
qboolean __stdcall Actor_FindPathToNode( actor_t *self, pathnode_t *pNode, float fWithinDist, qboolean bSuppressable,
							   qboolean bAllowNegotiationLinks ) {
	qboolean bHadPath;
	path_t *pPath;
	int iPlaneCount;
	pathnode_t *pNodeFrom;
	int returnCount;
	float fDist[MAX_SUPPRESSION_LINES];
	float vNormal[MAX_SUPPRESSION_LINES][2];
	path_t path;
	pathsort_t nodes[64];

	bHadPath = self->Path.wPathLen > 0;
	if ( bHadPath ) {
		if ( !Path_NeedsReevaluation( &self->Path, pNode->vOrigin, fWithinDist ) ) {
			return qtrue;
		}
		pPath = &path;
	} else {
		pPath = &self->Path;
	}

	if ( bSuppressable ) {
		iPlaneCount = Actor_GetSuppressionPlanes( self, vNormal, fDist );
	} else {
		iPlaneCount = 0;
	}

	pNodeFrom = Sentient_NearestNode( self->sentient, vNormal, fDist, iPlaneCount );
	if ( !pNodeFrom ) {
		return qfalse;
	}

	if ( pNode->spawnflags & PNF_DONTLINK ) {
		pNode = Path_NearestNodeNotCrossPlanes( pNode->vOrigin, nodes, 64, -2, 192.0f, NULL, NULL, 0, &returnCount );
		if ( !pNode ) {
			return qfalse;
		}
	}

	if ( bHadPath ) {
		Actor_CopyPath( self, &path );
	}

	if ( iPlaneCount ) {
		Path_FindPathFromToNotCrossPlanes( pPath, self->sentient->eTeam, pNodeFrom, self->ent->r.currentOrigin, pNode,
										   pNode->vOrigin, vNormal, fDist, iPlaneCount, bAllowNegotiationLinks );
	} else {
		Path_FindPathFromTo( pPath, self->sentient->eTeam, pNodeFrom, self->ent->r.currentOrigin, pNode,
							 pNode->vOrigin, bAllowNegotiationLinks );
	}

	if ( pPath->wPathLen <= 0 ) {
		return qfalse;
	}

	if ( bHadPath ) {
		Actor_SetPath( self, &path );
	}
	return qtrue;
}

/*
===============
Actor_FindPathToSentient
===============
*/
void __stdcall Actor_FindPathToSentient( actor_t *self, sentient_t *pGoalSentient, float fWithinDist, qboolean bSuppressable,
							   qboolean bAllowNegotiationLinks ) {
	vec3_t vGoalPos;
	int iPlaneCount;
	pathnode_t *pNodeFrom;
	pathnode_t *pNodeTo;
	float fDist[MAX_SUPPRESSION_LINES];
	float vNormal[MAX_SUPPRESSION_LINES][2];

	Sentient_GetOrigin( pGoalSentient, vGoalPos );

	if ( self->Path.wPathLen > 0 ) {
		if ( !Path_NeedsReevaluation( &self->Path, vGoalPos, fWithinDist ) ) {
			return;
		}
		Actor_ClearPath( self );
	}

	if ( bSuppressable ) {
		iPlaneCount = Actor_GetSuppressionPlanes( self, vNormal, fDist );
	} else {
		iPlaneCount = 0;
	}

	pNodeFrom = Sentient_NearestNode( self->sentient, vNormal, fDist, iPlaneCount );
	if ( !pNodeFrom ) {
		return;
	}
	pNodeTo = Sentient_NearestNode( pGoalSentient, vNormal, fDist, iPlaneCount );
	if ( !pNodeTo ) {
		return;
	}

	if ( iPlaneCount ) {
		Path_FindPathFromToNotCrossPlanes( &self->Path, self->sentient->eTeam, pNodeFrom, self->ent->r.currentOrigin,
										   pNodeTo, vGoalPos, vNormal, fDist, iPlaneCount, bAllowNegotiationLinks );
	} else {
		Path_FindPathFromTo( &self->Path, self->sentient->eTeam, pNodeFrom, self->ent->r.currentOrigin, pNodeTo,
							 vGoalPos, bAllowNegotiationLinks );
	}
}

/*
===============
Actor_FindPathNear

A path to within the radius of vGoalPos
===============
*/
void __stdcall Actor_FindPathNear( actor_t *self, const vec3_t vGoalPos, float fGoalRadiusSqrd, qboolean bSuppressable,
						 qboolean bAllowNegotiationLinks ) {
	int iPlaneCount;
	float fDist[MAX_SUPPRESSION_LINES];
	float vNormal[MAX_SUPPRESSION_LINES][2];

	Actor_ClearPath( self );

	if ( bSuppressable ) {
		iPlaneCount = Actor_GetSuppressionPlanes( self, vNormal, fDist );
		if ( iPlaneCount ) {
			Path_FindPathNearNotCrossPlanes( &self->Path, self->sentient->eTeam, self->ent->r.currentOrigin, vGoalPos,
											 fGoalRadiusSqrd, vNormal, fDist, iPlaneCount, bAllowNegotiationLinks );
			return;
		}
	}

	Path_FindPathNear( &self->Path, self->sentient->eTeam, self->ent->r.currentOrigin, vGoalPos, fGoalRadiusSqrd,
					   bAllowNegotiationLinks );
}

/*
===============
Actor_FindPathInGoal

A path to vGoalPos that stays in the goal area
===============
*/
void __stdcall Actor_FindPathInGoal( actor_t *self, const vec3_t vGoalPos, float fWithinDist, qboolean bSuppressable,
						   qboolean bAllowNegotiationLinks ) {
	int iPlaneCount;
	pathnode_t *pNodeFrom;
	sentient_t *sentient;
	float fDist[MAX_SUPPRESSION_LINES];
	float vNormal[MAX_SUPPRESSION_LINES][2];

	if ( self->Path.wPathLen > 0 ) {
		if ( !Path_NeedsReevaluation( &self->Path, vGoalPos, fWithinDist ) ) {
			return;
		}
		Actor_ClearPath( self );
	}

	if ( bSuppressable ) {
		iPlaneCount = Actor_GetSuppressionPlanes( self, vNormal, fDist );
	} else {
		iPlaneCount = 0;
	}

	pNodeFrom = Sentient_NearestNode( self->sentient, vNormal, fDist, iPlaneCount );
	if ( !pNodeFrom ) {
		return;
	}

	sentient = self->sentient;
	if ( iPlaneCount ) {
		Path_FindPathFromInCylinderNotCrossPlanes( &self->Path, sentient->eTeam, pNodeFrom, self->ent->r.currentOrigin,
												   vGoalPos, sentient->vGoalPos, sentient->fGoalRadiusSqrd, 6400.0f,
												   vNormal, fDist, iPlaneCount, bAllowNegotiationLinks );
	} else {
		Path_FindPathFromInCylinder( &self->Path, sentient->eTeam, pNodeFrom, self->ent->r.currentOrigin, vGoalPos,
									 sentient->vGoalPos, sentient->fGoalRadiusSqrd, 6400.0f, bAllowNegotiationLinks );
	}
}

/*
===============
Actor_FindPathInGoalNear

A path to within the radius of vGoalPos that stays in the goal area
===============
*/
void __stdcall Actor_FindPathInGoalNear( actor_t *self, const vec3_t vGoalPos, float fGoalRadiusSqrd, qboolean bSuppressable,
							   qboolean bAllowNegotiationLinks ) {
	int iPlaneCount;
	float fDist[MAX_SUPPRESSION_LINES];
	float vNormal[MAX_SUPPRESSION_LINES][2];

	Actor_ClearPath( self );

	if ( bSuppressable ) {
		iPlaneCount = Actor_GetSuppressionPlanes( self, vNormal, fDist );
		if ( iPlaneCount ) {
			Path_FindPathInCylinderNearNotCrossPlanes( &self->Path, self->sentient->eTeam, self->ent->r.currentOrigin,
													   vGoalPos, self->sentient->vGoalPos,
													   self->sentient->fGoalRadiusSqrd, 6400.0f, fGoalRadiusSqrd,
													   vNormal, fDist, iPlaneCount, bAllowNegotiationLinks );
			return;
		}
	}

	Path_FindPathInCylinderNear( &self->Path, self->sentient->eTeam, self->ent->r.currentOrigin, vGoalPos,
								 self->sentient->vGoalPos, self->sentient->fGoalRadiusSqrd, 6400.0f, fGoalRadiusSqrd,
								 bAllowNegotiationLinks );
}

/*
===============
Actor_FindPathAway
===============
*/
void __stdcall Actor_FindPathAway( actor_t *self, const vec3_t vBadPos, float fMinSafeDist, qboolean bSuppressable,
						 qboolean bAllowNegotiationLinks ) {
	int iPlaneCount;
	float fDist[MAX_SUPPRESSION_LINES];
	float vNormal[MAX_SUPPRESSION_LINES][2];

	Actor_ClearPath( self );

	if ( bSuppressable ) {
		iPlaneCount = Actor_GetSuppressionPlanes( self, vNormal, fDist );
		if ( iPlaneCount ) {
			Path_FindPathAwayNotCrossPlanes( &self->Path, self->sentient->eTeam, self->ent->r.currentOrigin, vBadPos,
											 fMinSafeDist, vNormal, fDist, iPlaneCount, bAllowNegotiationLinks );
			return;
		}
	}

	Path_FindPathAway( &self->Path, self->sentient->eTeam, self->ent->r.currentOrigin, vBadPos, fMinSafeDist,
					   bAllowNegotiationLinks );
}

/*
===============
Actor_CopyPath
===============
*/
void Actor_CopyPath( actor_t *self, path_t *pPathOut ) {
	Path_Copy( pPathOut, &self->Path );
}

/*
===============
Actor_SetPath
===============
*/
void Actor_SetPath( actor_t *self, const path_t *pPath ) {
	Path_Copy( &self->Path, pPath );
}

/*
===============
Actor_BadPlacesChanged
===============
*/
void Actor_BadPlacesChanged( void ) {
	actor_t *actor;

	for ( actor = Actor_FirstActor( -1 ); actor; actor = Actor_NextActor( actor, -1 ) ) {
		if ( actor->Path.wPathLen > 0 && Path_ContainsBadPlaceLink( &actor->Path, actor->sentient->eTeam ) ) {
			Actor_ClearPath( actor );
		}
	}
}

/*
===============
Actor_HasPath
===============
*/
qboolean Actor_HasPath( actor_t *self ) {
	return Path_Exists( &self->Path );
}

/*
===============
Actor_InitPath
===============
*/
void Actor_InitPath( actor_t *self ) {
	Path_Begin( &self->Path );
	self->iTeamMoveDodgeTime = 0;
}

/*
===============
Actor_ClearPath
===============
*/
void Actor_ClearPath( actor_t *self ) {
	Path_AddTrimmedAmount( &self->Path, self->ent->r.currentOrigin );
	Path_Clear( &self->Path );
	self->iTeamMoveDodgeTime = 0;
}

/*
===============
Actor_GetFinalPathGoal
===============
*/
void Actor_GetFinalPathGoal( actor_t *self, vec3_t vGoalOut ) {
	Path_GetFinalGoal( &self->Path, vGoalOut );
}

/*
===============
Actor_GetAnimDeltas

The root motion of the animation this frame
===============
*/
void Actor_GetAnimDeltas( actor_t *self, float *rotation, vec3_t translation ) {
	trap_XAnimCalcDelta( g_scr_data.actorXAnimTrees[self - level.actors], actorRootAnim.index, rotation, translation,
						 self->bUseGoalWeight );
	if ( ai_debugAnimDeltas.integer == self->ent->s.number ) {
		G_Printf( "deltas = %g %g %g\n", translation[0], translation[1], translation[2] );
	}
}

/*
===============
Actor_PathEndActions

Starts the obstacle negotiation at its start node, and slows into the end of
a completed path
===============
*/
static void __stdcall Actor_PathEndActions( actor_t *self ) {
	float fScale;
	float fFrac;
	int iTimeLeft;
	float fNegotiationAngle;
	vec3_t vDelta;

	if ( !self->Path.iPathEndTime ) {
		if ( self->Physics.groundEntNum == ENTITYNUM_NONE ) {
			return;
		}
		if ( !( self->Path.flags & PF_ATTEMPTED_COMPLETE_LOOKAHEAD ) ) {
			return;
		}

		if ( self->Path.wNegotiationStartNode > 0 ) {
			VectorSubtract( self->Path.pts[self->Path.wNegotiationStartNode].vOrigPoint, self->ent->r.currentOrigin,
							vDelta );
			if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0]
				 <= DotProduct( self->Physics.vVelocity, self->Physics.vVelocity ) * 0.005f + 0.000001f
				 && Actor_PushState( self, AIS_NEGOTIATION ) ) {
				Path_GetObstacleNegotiationScript( &self->Path, &self->AnimScriptSpecific, &fNegotiationAngle );
				Actor_SetDesiredAngles( &self->CodeOrient, 0, fNegotiationAngle );
				self->CodeOrient.eMode = AI_ORIENT_DONT_CHANGE;
				VectorCopy( vDelta, self->Physics.vWishDelta );
			}
			return;
		}

		if ( !( self->Path.flags & PF_COMPLETE_LOOKAHEAD ) ) {
			return;
		}
	}

	VectorSubtract( self->Path.pts[self->Path.wNegotiationStartNode].vOrigPoint, self->ent->r.currentOrigin, vDelta );
	if ( !self->Path.iPathEndTime ) {
		if ( ( self->Physics.vVelocity[0] * self->Physics.vVelocity[0]
			   + self->Physics.vVelocity[1] * self->Physics.vVelocity[1] ) * 0.0625f
			 < vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] ) {
			return;
		}
		self->Path.iPathEndTime = level.time + 500;
	}

	if ( self->Physics.bHasGroundPlane ) {
		fScale = 1.0f / self->Physics.groundplaneSlope;
	} else {
		fScale = 1.0f;
	}

	iTimeLeft = self->Path.iPathEndTime - level.time;
	if ( iTimeLeft <= 0 ) {
		Actor_ClearPath( self );
		self->Physics.vWishDelta[0] = fScale * vDelta[0];
		self->Physics.vWishDelta[1] = fScale * vDelta[1];
		self->Physics.vWishDelta[2] = fScale * vDelta[2];
	} else {
		fFrac = 50.0f / iTimeLeft;
		fFrac = fFrac * ( 2.0f - fFrac ) * fScale;
		self->Physics.vWishDelta[0] = vDelta[0] * fFrac;
		self->Physics.vWishDelta[1] = vDelta[1] * fFrac;
		self->Physics.vWishDelta[2] = fFrac * vDelta[2];
	}
}

/*
===============
Actor_UpdateAnglesAndDelta

Turns the animation's root motion into the move for this frame
===============
*/
void Actor_UpdateAnglesAndDelta( actor_t *self ) {
	gentity_t *ent;
	float fYawChange;
	float fMoveDist;
	float rotation[2];
	vec3_t vDelta;

	ent = self->ent;
	switch ( self->eAnimMode ) {
	case AI_ANIM_MOVE_CODE:
		Actor_GetAnimDeltas( self, rotation, vDelta );
		self->Physics.ePhysicsType = 1;
		fMoveDist = sqrt( vDelta[0] * vDelta[0] + vDelta[1] * vDelta[1] );
		if ( self->pCloseEnt && fMoveDist < 1.5000001f ) {
			fMoveDist = 1.5000001f;
		}
		Path_GetMovementDelta( &self->Path, ent->r.currentOrigin, fMoveDist, self->Physics.vWishDelta,
							   Actor_IsDodgeEntity( self, self->Physics.iHitEntnum ) );
		Actor_AddMoveHistory( self, fMoveDist );
		Actor_PathEndActions( self );
		fYawChange = 0;
		if ( ai_showPaths.integer ) {
			Path_DebugDraw( &self->Path, ent->r.currentOrigin, qtrue );
		}
		break;

	case AI_ANIM_USE_POS_DELTAS:
		Actor_GetAnimDeltas( self, rotation, vDelta );
		self->Physics.ePhysicsType = 2;
		self->Physics.vWishDelta[0] = vDelta[0];
		self->Physics.vWishDelta[1] = vDelta[1];
		self->Physics.vWishDelta[2] = 0;
		fYawChange = 0;
		break;

	case AI_ANIM_USE_ANGLE_DELTAS:
		Actor_GetAnimDeltas( self, rotation, vDelta );
		VectorClear( self->Physics.vWishDelta );
		self->Physics.ePhysicsType = 1;
		fYawChange = RotationToYaw( rotation );
		break;

	case AI_ANIM_USE_BOTH_DELTAS:
		Actor_GetAnimDeltas( self, rotation, vDelta );
		self->Physics.ePhysicsType = 2;
		self->Physics.vWishDelta[0] = vDelta[0];
		self->Physics.vWishDelta[1] = vDelta[1];
		self->Physics.vWishDelta[2] = 0;
		fYawChange = RotationToYaw( rotation );
		break;

	case AI_ANIM_USE_BOTH_DELTAS_NOCLIP:
		Actor_GetAnimDeltas( self, rotation, self->Physics.vWishDelta );
		self->Physics.ePhysicsType = 3;
		fYawChange = RotationToYaw( rotation );
		break;

	case AI_ANIM_USE_BOTH_DELTAS_NOGRAVITY:
		Actor_GetAnimDeltas( self, rotation, self->Physics.vWishDelta );
		self->Physics.ePhysicsType = 4;
		fYawChange = RotationToYaw( rotation );
		break;

	case AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS:
		if ( self->Path.wPathLen > 0 ) {
			Path_UpdateLookahead( &self->Path, ent->r.currentOrigin, Actor_IsDodgeEntity( self, self->Physics.iHitEntnum ),
								  0 );
			Actor_AddStationaryMoveHistory( self );
		}
		self->Physics.ePhysicsType = 1;
		VectorClear( self->Physics.vWishDelta );
		fYawChange = 0;
		if ( ai_showPaths.integer == 2 ) {
			Path_DebugDraw( &self->Path, ent->r.currentOrigin, qtrue );
		}
		break;

	default:
		fYawChange = 0;
		break;
	}

	if ( ai_debugAnimDeltas.integer == ent->s.number ) {
		G_Printf( "yawChange = %g\n", fYawChange );
	}

	if ( fYawChange != 0 ) {
		Actor_ChangeAngles( self, 0, fYawChange );
	}
	Actor_DecideOrientation( self );
	Actor_UpdateBodyAngle( self );
	Actor_UpdateLookAngles( self );
}

/*
===============
Actor_UpdateOriginAndAngles
===============
*/
void Actor_UpdateOriginAndAngles( actor_t *self ) {
	gentity_t *ent;

	ent = self->ent;
	if ( self->eAnimMode != AI_ANIM_NOPHYSICS ) {
		if ( ent->tagInfo ) {
			// carried along by what it's linked to
			G_SetFixedLink( ent, 1 );
			if ( self->eAnimMode == AI_ANIM_MOVE_CODE ) {
				self->eAnimMode = AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS;
				Actor_ClearPath( self );
			}
			Actor_UpdateAnglesAndDelta( self );
			VectorClear( self->Physics.vVelocity );
			VectorClear( self->Physics.vWishDelta );
			G_CalcTagAxis( ent, qtrue );
		} else {
			Actor_UpdateAnglesAndDelta( self );
			Actor_DoMove( self );
			G_TouchEnts( ent, self->Physics.iNumTouch, self->Physics.iTouchEnts );
		}
	}

	if ( self->eAnimMode != AI_ANIM_MOVE_CODE ) {
		self->Path.iPathEndTime = 0;
	}

	G_DoTouchTriggers( self->ent, self->ent->r.currentOrigin );
	G_TouchVehicles( self->ent, self->ent->r.currentOrigin );
}

/*
===============
Actor_PredictOriginAndAngles
===============
*/
void Actor_PredictOriginAndAngles( actor_t *self ) {
	gentity_t *ent;

	ent = self->ent;
	Actor_UpdateAnglesAndDelta( self );
	Actor_DoMove( self );
	trap_DObjInitServerTime( ent, 0.05f );
}

/*
===============
Actor_PredictAnim
===============
*/
void Actor_PredictAnim( actor_t *self ) {
	gentity_t *ent;

	ent = self->ent;
	Scr_AddInt( trap_DObjUpdateServerTime( ent, 0.05f, Scr_GetInt( 0 ) ) );
}

/*
===============
Actor_StealClaimNode

self takes the node other has claimed
===============
*/
void Actor_StealClaimNode( sentient_t *self, sentient_t *other ) {
	pathnode_t *node;

	node = other->pClaimedNode;
	if ( !node ) {
		return;
	}

	if ( self->pClaimedNode ) {
		Path_RelinquishNodePermanently( self->pClaimedNode, self );
	}
	Path_ForceClaimNode( node, self );
	self->pClaimedNode = node;
	self->pDesiredChainPos = node;
}

/*
===============
Actor_AtClaimNode
===============
*/
qboolean Actor_AtClaimNode( actor_t *self ) {
	pathnode_t *node;
	float fDelta;

	if ( self->ScriptOrient.eMode ) {
		return qtrue;
	}

	node = self->sentient->pClaimedNode;
	if ( !node ) {
		return qfalse;
	}

	fDelta = node->vOrigin[2] - self->ent->r.currentOrigin[2];
	if ( fDelta * fDelta < 6400.0f && VectorDistanceSquared2D( node->vOrigin, self->ent->r.currentOrigin ) < 4.0f ) {
		return qtrue;
	}
	return qfalse;
}

/*
===============
Actor_CheckCollisions

The first actor overlapping this one becomes its close entity; an actor
standing still only minds those blocked by a sentient
===============
*/
void Actor_CheckCollisions( actor_t *self ) {
	int i;
	actor_t *other;
	qboolean bStationary;
	float fDelta;
	vec3_t vOrigin;

	if ( self->pCloseEnt ) {
		return;
	}

	VectorCopy( self->ent->r.currentOrigin, vOrigin );
	bStationary = self->pAnimScriptFunc == &g_scr_data.anim.grenade_cower;
	if ( !bStationary ) {
		bStationary = Actor_AtClaimNode( self );
	}

	for ( i = 0; i < MAX_ACTORS; i++ ) {
		other = &level.actors[i];
		if ( other->iUseTime < 0 || other == self ) {
			continue;
		}
		fDelta = vOrigin[2] - other->sentient->ent->r.currentOrigin[2];
		if ( fDelta * fDelta >= 6400.0f ) {
			continue;
		}
		if ( VectorDistanceSquared2D( vOrigin, other->sentient->ent->r.currentOrigin ) >= 900.0f ) {
			continue;
		}
		if ( !bStationary || level.gentities[other->Physics.iHitEntnum].sentient ) {
			self->pCloseEnt = other->ent;
			return;
		}
	}
}

/*
===============
Actor_UpdatePileUp

Follows the actors blocking each other to the head of the pile; its blocker
holds up this actor too while it waits
===============
*/
static void Actor_UpdatePileUp( actor_t *self ) {
	actor_t *pPileUpActor;
	int iWaitTime;

	if ( self->eAnimMode != AI_ANIM_MOVE_CODE && self->eAnimMode != AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS ) {
		self->pPileUpActor = NULL;
		self->pPileUpEnt = NULL;
		return;
	}

	if ( self->pPileUpActor == self ) {
		return;
	}

	// follow the chain to the actor at its head (the one that points at itself)
	pPileUpActor = self;
	do {
		pPileUpActor = pPileUpActor->pPileUpActor;
		if ( !pPileUpActor ) {
			self->pPileUpActor = NULL;
			self->pPileUpEnt = NULL;
			return;
		}
	} while ( pPileUpActor->pPileUpActor != pPileUpActor );

	iWaitTime = pPileUpActor->iTeamMoveWaitTime;
	if ( level.time >= pPileUpActor->ent->nextthink ) {
		iWaitTime += 50;
	}
	if ( level.time >= iWaitTime || self->ent == pPileUpActor->pPileUpEnt ) {
		self->pPileUpActor = NULL;
		self->pPileUpEnt = NULL;
	} else {
		self->pPileUpActor = pPileUpActor;
		self->pPileUpEnt = pPileUpActor->pPileUpEnt;
	}
}

/*
===============
Actor_GetTeamMoveStatus

Moving along the path among the other sentients: 0 keep moving, 1 stop and
wait, 2 walk. Dodges a blocker sideways when it can, joins a pile-up when the
blocker is waiting itself
===============
*/
int __stdcall Actor_GetTeamMoveStatus( actor_t *self, qboolean bUseInterval ) {
	path_t *pPath;
	sentient_t *other;
	sentient_t *pBlocker;
	sentient_t *pMover;
	actor_t *actor;
	actor_t *pBlockerActor;
	int iFriendFlags;
	int iStatus;
	int iRejoinNode;
	int iDodgeEntity;
	int iMask;
	qboolean bNoLookahead;
	qboolean bUseLookahead;
	bool bEnemy;
	bool bTouching;
	bool bMoving;
	bool bPileUpHead;
	bool bWaiting;
	bool bCheckPileUp;
	float fMoveDistSqrd;
	float fInvMoveDistSqrd;
	float fIntervalSqrd;
	float fWalkDistSqrd;
	float fCheckDistSqrd;
	float fMaxDistSqrd;
	float fMoverDistSqrd;
	float fGoalRadiusSqrd;
	float fForwardBias;
	float fDistSqrd;
	float fDot;
	float fScale;
	float fDelta;
	float fBlockerGoalDistSqrd;
	float vMoveDir[2];
	float vOtherMove[2];
	float vDelta[2];
	float vDir[2];
	float vPerp[2];
	float vForwardStart[2];
	float vMoverMove[2];
	vec3_t vOrigin;
	vec3_t vOtherPos;
	vec3_t vDodgeStart;
	vec3_t vDodgeEnd;
	vec3_t vTraceEnd;

	Actor_UpdatePileUp( self );

	if ( level.time < self->iTeamMoveWaitTime ) {
		return 1;
	}

	if ( self->pCloseEnt ) {
		self->iTeamMoveWaitTime = level.time + 50;
		return 1;
	}

	VectorCopy( self->ent->r.currentOrigin, vOrigin );
	pPath = &self->Path;
	vMoveDir[0] = self->Physics.vWishDelta[0] * 20.0f;
	vMoveDir[1] = self->Physics.vWishDelta[1] * 20.0f;
	fMoveDistSqrd = vMoveDir[1] * vMoveDir[1] + vMoveDir[0] * vMoveDir[0];
	if ( fMoveDistSqrd < 1.0f ) {
		Path_GetMovementDir2D( pPath, vMoveDir );
		if ( vMoveDir[0] == 0 && vMoveDir[1] == 0 ) {
			if ( !Path_UsesObstacleNegotiation( &self->Path ) ) {
				Actor_ClearPath( self );
				return 1;
			}
			return 0;
		}
		vMoveDir[0] = actorRunSpeed * vMoveDir[0];
		vMoveDir[1] = actorRunSpeed * vMoveDir[1];
		fMoveDistSqrd = actorRunSpeed * actorRunSpeed;
	}

	fInvMoveDistSqrd = 1.0f / fMoveDistSqrd;
	iStatus = 0;
	iFriendFlags = ~( 1 << Sentient_EnemyTeam( self->sentient->eTeam ) );

	if ( bUseInterval ) {
		fIntervalSqrd = self->interval;
		fWalkDistSqrd = fIntervalSqrd * 0.5f;
		if ( fWalkDistSqrd < 37.5f ) {
			fWalkDistSqrd = 37.5f;
			if ( fIntervalSqrd < 30.0f ) {
				fIntervalSqrd = 30.0f;
			}
		}
		fIntervalSqrd = fIntervalSqrd * fIntervalSqrd;
		fWalkDistSqrd = fWalkDistSqrd * fWalkDistSqrd;
	} else {
		fIntervalSqrd = 900.0f;
		fWalkDistSqrd = 1406.25f;
	}

	fMaxDistSqrd = fIntervalSqrd > fMoveDistSqrd ? fIntervalSqrd : fMoveDistSqrd;

	fGoalRadiusSqrd = self->personalSpace < self->sentient->fGoalRadius ? self->personalSpace : self->sentient->fGoalRadius;
	if ( fGoalRadiusSqrd < 30.0f ) {
		fGoalRadiusSqrd = 30.0f;
	}
	fGoalRadiusSqrd = fGoalRadiusSqrd * fGoalRadiusSqrd;

	bMoving = self->Physics.vVelocity[0] * self->Physics.vVelocity[0]
			  + self->Physics.vVelocity[1] * self->Physics.vVelocity[1] >= 1.0f;
	bPileUpHead = self->pPileUpActor == self;
	bWaiting = self->bAtGoal || self->pPileUpActor;

	fCheckDistSqrd = fMaxDistSqrd;
	pBlocker = NULL;
	fMoverDistSqrd = fIntervalSqrd;
	pMover = NULL;
	bNoLookahead = Path_FailedLookahead( pPath );
	if ( self->eAnimMode == AI_ANIM_MOVE_CODE ) {
		fForwardBias = fMoveDistSqrd * ( 0.1f * 0.1f );
	} else {
		fForwardBias = 0;
	}

	for ( other = level.sentients; other < level.sentients + MAX_SENTIENTS; other++ ) {
		if ( other->iUseTime < 0 ) {
			continue;
		}
		bEnemy = !( iFriendFlags & ( 1 << other->eTeam ) );
		actor = other->ent->actor;
		if ( actor && ( bEnemy || other == self->sentient ) ) {
			continue;
		}

		VectorCopy( other->ent->s.pos.trBase, vOtherPos );
		fDelta = vOrigin[2] - vOtherPos[2];
		if ( fDelta * fDelta >= 6400.0f ) {
			continue;
		}
		vDelta[0] = vOtherPos[0] - vOrigin[0];
		vDelta[1] = vOtherPos[1] - vOrigin[1];
		fDistSqrd = vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0];
		if ( fDistSqrd >= fCheckDistSqrd ) {
			continue;
		}

		fDot = vDelta[1] * vMoveDir[1] + vDelta[0] * vMoveDir[0] - fForwardBias;
		if ( fDot <= 0
			 && vDelta[1] * pPath->forwardLookaheadDir2D[1] + vDelta[0] * pPath->forwardLookaheadDir2D[0] <= 0
			 && !bNoLookahead ) {
			continue;
		}

		bTouching = fDistSqrd < 900.0f;
		if ( actor ) {
			Actor_UpdatePileUp( actor );
			if ( !actor->pPileUpActor && !actor->pCloseEnt ) {
				vOtherMove[0] = actor->Physics.vWishDelta[0] * 20.0f;
				vOtherMove[1] = actor->Physics.vWishDelta[1] * 20.0f;
			} else {
				vOtherMove[1] = 0;
				vOtherMove[0] = 0;
			}
			if ( bTouching && !self->pCloseEnt && level.gentities[actor->Physics.iHitEntnum].sentient ) {
				self->pCloseEnt = actor->ent;
			}
		} else {
			if ( !( self->Physics.iTraceMask & CONTENTS_BODY ) ) {
				continue;
			}
			if ( bEnemy ) {
				goto checkBlocker;
			}
			vOtherMove[0] = other->ent->client->ps.velocity[0];
			vOtherMove[1] = other->ent->client->ps.velocity[1];
		}

		if ( !bPileUpHead && vOtherMove[1] * vOtherMove[1] + vOtherMove[0] * vOtherMove[0] >= 1.0f ) {
			// a moving sentient
			if ( fDistSqrd >= fMoverDistSqrd ) {
				continue;
			}
			if ( vOtherMove[1] * vMoveDir[1] + vOtherMove[0] * vMoveDir[0] < 0 ) {
				if ( bWaiting || ( !bMoving && bTouching ) ) {
					goto mover;
				}
				if ( self->ent->s.number <= other->ent->s.number ) {
					continue;
				}
			} else {
				if ( fDot + fForwardBias <= 0 ) {
					continue;
				}
				if ( actor && self->ent->s.number > other->ent->s.number
					 && vOtherMove[1] * vDelta[1] + vOtherMove[0] * vDelta[0] < fForwardBias ) {
					continue;
				}
mover:
				fMoverDistSqrd = fDistSqrd;
				pMover = other;
				vMoverMove[0] = vOtherMove[0];
				vMoverMove[1] = vOtherMove[1];
				continue;
			}
		}

checkBlocker:
		if ( bNoLookahead ) {
			goto blocker;
		}

		fDot = fDot * fInvMoveDistSqrd;
		fScale = -fDot;
		vPerp[0] = fScale * vMoveDir[0] + vDelta[0];
		vPerp[1] = fScale * vMoveDir[1] + vDelta[1];
		if ( other->ent->s.number == pPath->wDodgeEntity ) {
			if ( bWaiting ) {
				if ( ( pPath->wDodgeCount || ( pPath->flags & PF_LOOKAHEAD_GROWING ) ) && !Path_CompleteLookahead( pPath )
					 && pPath->fLookaheadDist < sqrt( fDistSqrd ) + 37.5f ) {
					goto blocker;
				}
			} else if ( self->eAnimMode == AI_ANIM_MOVE_CODE && level.time < self->iTeamMoveDodgeTime ) {
				if ( fDot <= 0 || vPerp[1] * vPerp[1] + vPerp[0] * vPerp[0] >= 900.0f ) {
					continue;
				}
				goto ahead;
			}
		}

		if ( vPerp[1] * vPerp[1] + vPerp[0] * vPerp[0] >= 1406.25f ) {
			if ( fDistSqrd >= 3600.0f ) {
				continue;
			}
			if ( !Path_GetForwardStartPos( pPath, vOrigin, vForwardStart ) ) {
				continue;
			}
			vDelta[0] = vOtherPos[0] - vForwardStart[0];
			vDelta[1] = vOtherPos[1] - vForwardStart[1];
			goto forward;
		}

		if ( fDot <= 0 ) {
			if ( fDistSqrd >= 3600.0f ) {
				continue;
			}
			if ( !Path_GetForwardStartPos( pPath, vOrigin, vForwardStart ) ) {
				goto blocker;
			}
			vDelta[0] = vOtherPos[0] - vForwardStart[0];
			vDelta[1] = vOtherPos[1] - vForwardStart[1];
			goto forward;
		}

ahead:
		if ( !Path_GetForwardStartPos( pPath, vOrigin, vForwardStart ) ) {
			goto blocker;
		}
		vDelta[0] = vOtherPos[0] - vForwardStart[0];
		vDelta[1] = vOtherPos[1] - vForwardStart[1];
		if ( vDelta[1] * vMoveDir[1] + vDelta[0] * vMoveDir[0] <= 0 ) {
			goto blocker;
		}

forward:
		fDot = vDelta[1] * pPath->forwardLookaheadDir2D[1] + vDelta[0] * pPath->forwardLookaheadDir2D[0];
		if ( fDot <= 0 ) {
			continue;
		}
		fScale = -fDot;
		vPerp[0] = fScale * pPath->forwardLookaheadDir2D[0] + vDelta[0];
		vPerp[1] = fScale * pPath->forwardLookaheadDir2D[1] + vDelta[1];
		if ( vPerp[1] * vPerp[1] + vPerp[0] * vPerp[0] >= 900.0f ) {
			continue;
		}

blocker:
		fCheckDistSqrd = fDistSqrd;
		pBlocker = other;
	}

	if ( pMover && fMoverDistSqrd < fCheckDistSqrd ) {
		if ( !pMover->ent->actor || vMoverMove[1] * vMoveDir[1] + vMoverMove[0] * vMoveDir[0] < 0 ) {
			self->iTeamMoveWaitTime = level.time + 500;
			return 1;
		}
		if ( pMover->ent->actor->pAnimScriptFunc == &g_scr_data.anim.run ) {
			iStatus = 2;
		} else if ( pMover->ent->actor->pAnimScriptFunc == &g_scr_data.anim.walk && fMoverDistSqrd >= fWalkDistSqrd ) {
			iStatus = 2;
		} else {
			fCheckDistSqrd = fMoverDistSqrd;
			pBlocker = pMover;
		}
	}

	self->pPileUpActor = NULL;
	self->pPileUpEnt = NULL;

	if ( !pBlocker || ai_noDodge.integer ) {
		if ( !bNoLookahead && pMover && vMoverMove[1] * vMoverMove[1] + vMoverMove[0] * vMoverMove[0] < fMoveDistSqrd ) {
			if ( !pPath->wDodgeCount ) {
				pPath->wDodgeCount = -1;
			}
			pPath->wDodgeEntity = pMover->ent->s.number;
			return 0;
		}

		if ( pPath->wDodgeCount ) {
			if ( pPath->wDodgeEntity != ENTITYNUM_NONE
				 && VectorDistanceSquared2D( level.gentities[pPath->wDodgeEntity].r.currentOrigin, vOrigin ) < 3600.0f ) {
				return iStatus;
			}
			if ( pPath->wDodgeCount < 0 ) {
				pPath->wDodgeCount = 0;
			}
		}
		if ( pPath->wDodgeEntity != ENTITYNUM_NONE ) {
			pPath->wDodgeEntity = ENTITYNUM_NONE;
			if ( self->eAnimMode != AI_ANIM_MOVE_CODE && level.time >= self->iTeamMoveDodgeTime ) {
				return 1;
			}
		}
		self->iTeamMoveDodgeTime = 0;
		return iStatus;
	}

	if ( pPath->wDodgeEntity != pBlocker->ent->s.number ) {
		self->iTeamMoveDodgeTime = 0;
		if ( pPath->wDodgeCount < 0 ) {
			pPath->wDodgeCount = 0;
		}
		pPath->wDodgeEntity = pBlocker->ent->s.number;
	}

	if ( !( iFriendFlags & ( 1 << pBlocker->eTeam ) ) ) {
		// an enemy in the way
		if ( fCheckDistSqrd >= 1406.25f ) {
			return iStatus;
		}
		if ( self->sentient->pEnemy == pBlocker ) {
			Actor_ClearPath( self );
		}
		self->iTeamMoveWaitTime = level.time + 500;
		return 1;
	}

	pBlockerActor = pBlocker->ent->actor;
	bCheckPileUp = false;
	VectorCopy( pBlocker->ent->r.currentOrigin, vOtherPos );
	if ( self->eAnimMode != AI_ANIM_MOVE_CODE ) {
		if ( !( pPath->flags & PF_LOOKAHEAD_GROWING ) || ( pPath->fLookaheadDist < 60.0f && !Path_CompleteLookahead( pPath ) ) ) {
			bCheckPileUp = true;
		}
	} else {
		if ( !( pPath->flags & PF_LOOKAHEAD_GROWING ) && pPath->fLookaheadDist < 60.0f && !Path_CompleteLookahead( pPath ) ) {
			bCheckPileUp = true;
		}
	}

	if ( bCheckPileUp ) {
checkPileUp:
		if ( pBlockerActor && pBlockerActor->pPileUpActor && pBlockerActor->pPileUpActor != self
			 && pBlockerActor->pPileUpEnt != self->ent && self->eState[self->stateLevel] != AIS_GRENADE ) {
			// join the blocker's pile-up
			if ( pPath->wDodgeCount < 0 ) {
				pPath->wDodgeCount = 0;
			}
			self->pPileUpActor = pBlockerActor->pPileUpActor;
			self->pPileUpEnt = pBlockerActor->pPileUpEnt;
			self->iTeamMoveWaitTime = level.time + 500;
			self->iTeamMoveDodgeTime = 0;
			return 1;
		}

		if ( !pBlockerActor || ( pBlockerActor->bAtGoal && pBlockerActor->pPileUpEnt != self->ent ) ) {
			// the blocker holds a spot in the goal
			if ( self->eAnimMode != AI_ANIM_MOVE_CODE || fCheckDistSqrd < 1406.25f ) {
				fDelta = vOtherPos[2] - self->sentient->vGoalPos[2];
				if ( fDelta * fDelta < 6400.0f ) {
					fBlockerGoalDistSqrd = VectorDistanceSquared2D( vOtherPos, self->sentient->vGoalPos );
					if ( fBlockerGoalDistSqrd < fGoalRadiusSqrd
						 && ( !pBlockerActor
							  || fBlockerGoalDistSqrd < VectorDistanceSquared2D( vOrigin, self->sentient->vGoalPos ) ) ) {
						if ( pPath->wDodgeCount < 0 ) {
							pPath->wDodgeCount = 0;
						}
						self->pPileUpActor = self;
						self->pPileUpEnt = pBlocker->ent;
						self->iTeamMoveWaitTime = level.time + 500;
						self->iTeamMoveDodgeTime = 0;
						return 1;
					}
				}
			}
		}
	}

	if ( level.time < self->iTeamMoveDodgeTime ) {
		return iStatus;
	}

	// the path node to rejoin after the dodge
	iRejoinNode = pPath->wPathLen - pPath->wDodgeCount - 1;
	if ( iRejoinNode > pPath->lookaheadNextNode ) {
		iRejoinNode = pPath->lookaheadNextNode;
	}
	if ( iRejoinNode == pPath->wPathLen - 1 ) {
		if ( VectorDistanceSquared2D( pPath->vCurrPoint, vOrigin ) >= fCheckDistSqrd ) {
			goto rejoin;
		}
		iRejoinNode--;
	}
	for ( ; iRejoinNode >= pPath->wNegotiationStartNode; iRejoinNode-- ) {
		if ( VectorDistanceSquared2D( pPath->pts[iRejoinNode].vOrigPoint, vOrigin ) >= fCheckDistSqrd ) {
			break;
		}
	}

rejoin:
	bUseLookahead = pPath->fLookaheadDistToNextNode != 0 && (float)sqrt( fCheckDistSqrd ) + 37.5f <= pPath->fLookaheadDist;
	if ( !bUseLookahead && iRejoinNode < pPath->wNegotiationStartNode ) {
		goto noDodge;
	}

	// try to pass the blocker on either side
	vDir[0] = vMoveDir[0];
	vDir[1] = vMoveDir[1];
	VectorNormalize2D( vDir );
	vPerp[0] = vDir[1];
	vPerp[1] = -vDir[0];
	vDodgeStart[0] = vOtherPos[0] - vDir[0] * 37.5f;
	vDodgeStart[1] = vOtherPos[1] - vDir[1] * 37.5f;
	vDodgeStart[2] = vOtherPos[2];
	vDodgeStart[0] = vPerp[0] * 37.5f + vDodgeStart[0];
	vDodgeStart[1] = vPerp[1] * 37.5f + vDodgeStart[1];
	vDodgeEnd[0] = vDir[0] * 75.0f + vDodgeStart[0];
	vDodgeEnd[1] = vDir[1] * 75.0f + vDodgeStart[1];
	vDodgeEnd[2] = vOtherPos[2];

	if ( pBlockerActor ) {
		iDodgeEntity = pBlockerActor->ent->s.number;
		iMask = self->Physics.iTraceMask | 4;
	} else {
		iDodgeEntity = ENTITYNUM_NONE;
		iMask = self->Physics.iTraceMask | CONTENTS_ACTOR | 4;
	}

	if ( fCheckDistSqrd < 1406.25f ) {
		vDelta[0] = vOtherPos[0] - vOrigin[0];
		vDelta[1] = vOtherPos[1] - vOrigin[1];
		if ( VectorNormalize2D( vDelta ) < 37.5f ) {
			vTraceEnd[0] = vOtherPos[0] - vDelta[0] * 37.5f;
			vTraceEnd[1] = vOtherPos[1] - vDelta[1] * 37.5f;
			vTraceEnd[2] = vOtherPos[2];
			Path_PredictionTrace( vOrigin, vTraceEnd, iDodgeEntity, self->ent->s.number, iMask, vOrigin );
		}
	}

	if ( !Path_AttemptDodge( pPath, vOrigin, vDodgeStart, vDodgeEnd, iRejoinNode, iDodgeEntity, self->ent->s.number,
							 iMask, bUseLookahead ) ) {
		vDodgeStart[0] -= vPerp[0] * 75.0f;
		vDodgeStart[1] -= vPerp[1] * 75.0f;
		vDodgeEnd[0] -= vPerp[0] * 75.0f;
		vDodgeEnd[1] -= vPerp[1] * 75.0f;
		if ( !Path_AttemptDodge( pPath, vOrigin, vDodgeStart, vDodgeEnd, iRejoinNode, iDodgeEntity, self->ent->s.number,
								 iMask, bUseLookahead ) ) {
			goto noDodge;
		}
	}
	self->iTeamMoveDodgeTime = level.time + 1000;
	if ( self->eAnimMode != AI_ANIM_MOVE_CODE ) {
		return 1;
	}
	return iStatus;

noDodge:
	if ( pBlockerActor && ( self->eSubState == 214 || self->eSubState == 215 ) && pBlockerActor->eSubState != 214
		 && pBlockerActor->eSubState != 215 ) {
		goto stillBlocked;
	}
	if ( fCheckDistSqrd >= 1406.25f ) {
		if ( self->eAnimMode == AI_ANIM_MOVE_CODE ) {
			return iStatus;
		}
		if ( fCheckDistSqrd >= 3600.0f && ( pPath->fLookaheadDist >= 60.0f || Path_CompleteLookahead( pPath ) ) ) {
			goto stillBlocked;
		}
	}

	if ( pPath->wDodgeCount < 0 ) {
		if ( pPath->fLookaheadDist < 60.0f && !Path_CompleteLookahead( pPath ) ) {
			goto keepDodging;
		}
	} else if ( !pPath->wDodgeCount && pBlockerActor ) {
		if ( ( pBlockerActor->bAtGoal && pBlockerActor->eAnimMode == AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS )
			 || pBlockerActor->eState[pBlockerActor->stateLevel] == AIS_SCRIPTEDANIM
			 || pBlockerActor->eState[pBlockerActor->stateLevel] == AIS_CUSTOMANIM ) {
			goto stillBlocked;
		}
	}

	if ( level.time / 500 % 4 ) {
		goto wait;
	}
	if ( pPath->wDodgeCount < 0 ) {
keepDodging:
		if ( pBlockerActor
			 && ( pBlockerActor->eAnimMode == AI_ANIM_MOVE_CODE
				  || pBlockerActor->eAnimMode == AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS
				  || pBlockerActor->eState[pBlockerActor->stateLevel] == AIS_SCRIPTEDANIM
				  || pBlockerActor->eState[pBlockerActor->stateLevel] == AIS_CUSTOMANIM ) ) {
			goto stillBlocked;
		}
		pPath->wDodgeCount = 0;
	} else if ( !pPath->wDodgeCount && !bNoLookahead ) {
		pPath->wDodgeCount = -1;
	} else {
		Actor_ClearPath( self );
	}

wait:
	if ( !pBlockerActor || pBlockerActor->pPileUpEnt != self->ent ) {
		self->pPileUpActor = self;
		self->pPileUpEnt = pBlocker->ent;
	}
	self->iTeamMoveWaitTime = level.time + 500;
	return 1;

stillBlocked:
	self->iTeamMoveDodgeTime = level.time + 1000;
	if ( self->eAnimMode == AI_ANIM_MOVE_CODE ) {
		return iStatus;
	}
	if ( bCheckPileUp ) {
		return 1;
	}
	iStatus = 1;
	goto checkPileUp;
}

/*
===============
Actor_MoveAlongPathWithTeam
===============
*/
void __stdcall Actor_MoveAlongPathWithTeam( actor_t *self, qboolean bRun, qboolean bUseInterval ) {
	switch ( Actor_GetTeamMoveStatus( self, bUseInterval ) ) {
	case 1:
		Actor_AnimStop( self, &g_scr_data.anim.stop );
		break;
	case 2:
		bRun = qfalse;
		// fall through
	case 0:
		if ( bRun ) {
			Actor_AnimTryRun( self, &g_scr_data.anim.stop );
		} else {
			Actor_AnimTryWalk( self, &g_scr_data.anim.stop );
		}
		break;
	}
}

/*
===============
Actor_PathEncroachesPoint2D
===============
*/
qboolean __stdcall Actor_PathEncroachesPoint2D( actor_t *self, const vec3_t vPoint, float fRadiusSqrd ) {
	return Path_EncroachesPoint2D( &self->Path, self->ent->r.currentOrigin, vPoint, fRadiusSqrd );
}

/*
===============
Actor_ClipPathToGoal
===============
*/
void Actor_ClipPathToGoal( actor_t *self ) {
	if ( !Path_ClipToCylinder( &self->Path, self->sentient->vGoalPos, self->sentient->fGoalRadius, 80.0f ) ) {
		Actor_ClearPath( self );
	}
}

/*
===============
Actor_BeginTrimPath
===============
*/
qboolean Actor_BeginTrimPath( actor_t *self ) {
	return Path_BeginTrim( &self->Path, &self->TrimInfo );
}

/*
===============
Actor_TrimPathToAttack
===============
*/
int Actor_TrimPathToAttack( actor_t *self ) {
	vec3_t vEyePos;

	Sentient_GetEyePosition( self->sentient->pEnemy, vEyePos );
	return Path_TrimToSeePoint( &self->Path, &self->TrimInfo, self, self->fMaxSightDistSqrd,
								self->sentient->pEnemy->ent->s.number, vEyePos );
}

/*
===============================================================================

ANGLES

===============================================================================
*/

/*
===============
Actor_SetDesiredLookAngles
===============
*/
void __stdcall Actor_SetDesiredLookAngles( ai_orient_t *pOrient, float fPitch, float fYaw ) {
	pOrient->fDesiredLookPitch = AngleMod( fPitch );
	pOrient->fDesiredLookYaw = AngleMod( fYaw );
}

/*
===============
Actor_SetDesiredBodyAngle
===============
*/
void __stdcall Actor_SetDesiredBodyAngle( ai_orient_t *pOrient, float fAngle ) {
	pOrient->fDesiredBodyYaw = AngleMod( fAngle );
}

/*
===============
Actor_SetDesiredAngles
===============
*/
void __stdcall Actor_SetDesiredAngles( ai_orient_t *pOrient, float fPitch, float fYaw ) {
	Actor_SetDesiredLookAngles( pOrient, fPitch, fYaw );
	pOrient->fDesiredBodyYaw = pOrient->fDesiredLookYaw;
}

/*
===============
Actor_SetLookAngles
===============
*/
void __stdcall Actor_SetLookAngles( actor_t *self, float fPitch, float fYaw ) {
	vec3_t vAngles;

	self->fLookPitch = AngleMod( fPitch );
	vAngles[0] = self->fLookPitch;
	self->fLookYaw = AngleMod( fYaw );
	vAngles[1] = self->fLookYaw;
	vAngles[2] = 0;
	AngleVectors( vAngles, self->vLookForward, self->vLookRight, self->vLookUp );
}

/*
===============
Actor_SetBodyAngle
===============
*/
void __stdcall Actor_SetBodyAngle( actor_t *self, float fAngle ) {
	gentity_t *ent;

	ent = self->ent;
	ent->r.currentAngles[0] = 0;
	ent->r.currentAngles[1] = AngleMod( fAngle );
	ent->r.currentAngles[2] = 0;
}

/*
===============
Actor_ChangeAngles

Turns everything by the same amount
===============
*/
void __stdcall Actor_ChangeAngles( actor_t *self, float fPitch, float fYaw ) {
	Actor_SetDesiredAngles( &self->CodeOrient, self->CodeOrient.fDesiredLookPitch + fPitch,
							self->CodeOrient.fDesiredBodyYaw + fYaw );
	Actor_SetDesiredAngles( &self->ScriptOrient, self->ScriptOrient.fDesiredLookPitch + fPitch,
							self->ScriptOrient.fDesiredBodyYaw + fYaw );
	Actor_SetBodyAngle( self, self->ent->r.currentAngles[1] + fYaw );
	Actor_SetLookAngles( self, self->fLookPitch + fPitch, self->fLookYaw + fYaw );
}

/*
===============
Actor_UpdateLookAngles
===============
*/
void Actor_UpdateLookAngles( actor_t *self ) {
	ai_orient_t *pOrient;
	float fDelta;
	float fPitch;

	if ( self->ScriptOrient.eMode ) {
		pOrient = &self->ScriptOrient;
	} else {
		pOrient = &self->CodeOrient;
	}

	fDelta = AngleSubtract( pOrient->fDesiredLookPitch, self->fLookPitch );
	if ( fDelta > actorLookPitchSpeed * 50 ) {
		fDelta = actorLookPitchSpeed * 50;
	} else if ( fDelta < actorLookPitchSpeed * -50 ) {
		fDelta = actorLookPitchSpeed * -50;
	}
	fPitch = fDelta + self->fLookPitch;

	fDelta = AngleSubtract( pOrient->fDesiredLookYaw, self->fLookYaw );
	if ( fDelta > actorLookYawSpeed * 50 ) {
		fDelta = actorLookYawSpeed * 50;
	} else if ( fDelta < actorLookYawSpeed * -50 ) {
		fDelta = actorLookYawSpeed * -50;
	}

	Actor_SetLookAngles( self, fPitch, fDelta + self->fLookYaw );
}

/*
===============
Actor_UpdateBodyAngle

Turns the body toward the desired yaw, slowly while prone
===============
*/
void Actor_UpdateBodyAngle( actor_t *self ) {
	float fDelta;
	float fSpeed;

	if ( self->ScriptOrient.eMode ) {
		self->fDesiredBodyYaw = self->ScriptOrient.fDesiredBodyYaw;
	} else {
		self->fDesiredBodyYaw = self->CodeOrient.fDesiredBodyYaw;
	}

	fDelta = AngleSubtract( self->fDesiredBodyYaw, self->ent->r.currentAngles[1] );
	if ( BG_ActorIsProne( &self->ProneInfo, level.time ) ) {
		fSpeed = actorProneTurnSpeed;
	} else {
		fSpeed = actorTurnSpeed;
	}

	if ( fDelta > fSpeed * 50 ) {
		fDelta = fSpeed * 50;
	} else if ( fDelta < fSpeed * -50 ) {
		fDelta = fSpeed * -50;
	}

	Actor_SetBodyAngle( self, fDelta + self->ent->r.currentAngles[1] );
}

/*
===============================================================================

MOVE HISTORY

===============================================================================
*/

/*
===============
Actor_ClearMoveHistory
===============
*/
#pragma auto_inline( off )
void Actor_ClearMoveHistory( actor_t *self ) {
	int i;

	for ( i = 0; i < MAX_MOVE_HISTORY; i++ ) {
		self->moveHistory[i][0] = 0;
		self->moveHistory[i][1] = 0;
	}
	self->moveHistoryIndex = 0;
}
#pragma auto_inline( on )

/*
===============
Actor_GetMoveHistoryAverage
===============
*/
void Actor_GetMoveHistoryAverage( actor_t *self, float *vDirOut ) {
	int i;

	vDirOut[1] = 0;
	vDirOut[0] = 0;
	vDirOut[2] = 0;
	for ( i = 0; i < MAX_MOVE_HISTORY; i++ ) {
		vDirOut[0] += self->moveHistory[i][0];
		vDirOut[1] += self->moveHistory[i][1];
	}
}

/*
===============
Actor_UpdateMoveHistory

Weighs the entries down by age and moves on to the next slot
===============
*/
static void Actor_UpdateMoveHistory( actor_t *self ) {
	int i;
	int index;
	float fCount;
	float fScale;

	index = self->moveHistoryIndex;
	fCount = 1;
	for ( i = index + 1; i < MAX_MOVE_HISTORY; i++ ) {
		fScale = fCount;
		fCount += 1;
		fScale = fScale / fCount;
		self->moveHistory[i][0] *= fScale;
		self->moveHistory[i][1] *= fScale;
	}
	for ( i = 0; i < index; i++ ) {
		fScale = fCount;
		fCount += 1;
		fScale = fScale / fCount;
		self->moveHistory[i][0] *= fScale;
		self->moveHistory[i][1] *= fScale;
	}

	self->moveHistoryIndex = ( index + 1 ) % MAX_MOVE_HISTORY;
}

/*
===============
Actor_AddMoveHistory

The faster the move, the more of the forward lookahead direction
===============
*/
void __stdcall Actor_AddMoveHistory( actor_t *self, float fMoveDist ) {
	int index;
	float fFrac;
	float vDir[2];

	index = self->moveHistoryIndex;
	fFrac = ( fMoveDist * 20 - actorRunSpeed * 0.5f ) / ( actorRunSpeed * 0.5f );
	if ( fFrac <= 0 ) {
		self->moveHistory[index][0] = self->Path.lookaheadDir[0];
		self->moveHistory[index][1] = self->Path.lookaheadDir[1];
	} else if ( fFrac >= 1.0f ) {
		self->moveHistory[index][0] = self->Path.forwardLookaheadDir2D[0];
		self->moveHistory[index][1] = self->Path.forwardLookaheadDir2D[1];
	} else {
		vDir[0] = fFrac * self->Path.forwardLookaheadDir2D[0];
		vDir[1] = fFrac * self->Path.forwardLookaheadDir2D[1];
		vDir[0] += ( 1.0f - fFrac ) * self->Path.lookaheadDir[0];
		vDir[1] += ( 1.0f - fFrac ) * self->Path.lookaheadDir[1];
		VectorNormalize2D( vDir );
		self->moveHistory[index][0] = vDir[0];
		self->moveHistory[index][1] = vDir[1];
	}
	Actor_UpdateMoveHistory( self );
}

/*
===============
Actor_AddStationaryMoveHistory

Turning in place adds a little of the lookahead direction each frame
===============
*/
void Actor_AddStationaryMoveHistory( actor_t *self ) {
	if ( level.time / 50 % 10 ) {
		self->moveHistory[self->moveHistoryIndex][0] += self->Path.lookaheadDir[0] * 0.1f;
		self->moveHistory[self->moveHistoryIndex][1] += self->Path.lookaheadDir[1] * 0.1f;
	} else {
		Actor_UpdateMoveHistory( self );
		self->moveHistory[self->moveHistoryIndex][0] = self->Path.lookaheadDir[0] * 0.1f;
		self->moveHistory[self->moveHistoryIndex][1] = self->Path.lookaheadDir[1] * 0.1f;
	}
}

/*
===============================================================================

ORIENTATION

===============================================================================
*/

/*
===============
Actor_FaceVector
===============
*/
void __stdcall Actor_FaceVector( ai_orient_t *pOrient, const vec3_t vDir, float fYawOffset ) {
	vec3_t vAngles;

	vectoangles( vDir, vAngles );
	Actor_SetDesiredAngles( pOrient, vAngles[0], vAngles[1] + fYawOffset );
}

/*
===============
Actor_FaceMotion
===============
*/
static void __fastcall Actor_FaceMotion( actor_t *self, ai_orient_t *pOrient ) {
	vec3_t vDir;
	vec3_t vForward;

	if ( !Actor_HasPath( self ) ) {
		return;
	}

	if ( self->eAnimMode != AI_ANIM_MOVE_CODE && self->eAnimMode != AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS ) {
		return;
	}
	if ( self->eAnimMode == AI_ANIM_MOVE_CODE && Path_CompleteLookahead( &self->Path )
		 && self->Path.fLookaheadDist < 60.0f ) {
		return;
	}

	Actor_GetMoveHistoryAverage( self, vDir );
	if ( vDir[0] == 0 && vDir[1] == 0 ) {
		return;
	}

	if ( self->eAnimMode == AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS ) {
		// turning in place: only once well off
		VectorNormalize2D( vDir );
		YawVectors( pOrient->fDesiredBodyYaw, vForward, NULL );
		if ( vForward[1] * vDir[1] + vForward[0] * vDir[0] >= 0.9f ) {
			return;
		}
	}

	Actor_FaceVector( pOrient, vDir, 0 );
}

/*
===============
Actor_FaceLikelyEnemyPath

No enemy: face the way the nearest likely enemy would come from
===============
*/
static void __stdcall Actor_FaceLikelyEnemyPath( actor_t *self, ai_orient_t *pOrient ) {
	team_t eEnemyTeam;
	int iTeamFlags;
	sentient_t *other;
	sentient_t *pBest;
	pathnode_t *node;
	float fDistSqrd;
	float fBestDistSqrd;
	vec3_t vOrigin;
	vec3_t vDelta;
	vec3_t vAngles;

	eEnemyTeam = Sentient_EnemyTeam( self->sentient->eTeam );
	if ( !eEnemyTeam ) {
		return;
	}

	iTeamFlags = 1 << eEnemyTeam;
	pBest = NULL;
	fBestDistSqrd = FLT_MAX;
	for ( other = Sentient_FirstSentient( iTeamFlags ); other; other = Sentient_NextSentient( other, iTeamFlags ) ) {
		Sentient_GetOrigin( other, vOrigin );
		VectorSubtract( vOrigin, self->ent->r.currentOrigin, vDelta );
		fDistSqrd = DotProduct( vDelta, vDelta );
		if ( other->ent->client ) {
			fDistSqrd *= 0.25f;
		}
		if ( fBestDistSqrd > fDistSqrd ) {
			fBestDistSqrd = fDistSqrd;
			pBest = other;
		}
	}

	if ( !pBest ) {
		return;
	}

	node = Path_FindFacingNode( NULL, self->sentient, pBest );
	if ( !node ) {
		return;
	}

	VectorSubtract( node->vOrigin, self->ent->r.currentOrigin, vDelta );
	if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] >= 1.0f ) {
		vectoangles( vDelta, vAngles );
		Actor_SetDesiredAngles( pOrient, vAngles[0], vAngles[1] );
	}
}

/*
===============
Actor_FaceEnemy

The enemy, or where it was last seen going when it's hidden
===============
*/
static void __stdcall Actor_FaceEnemy( actor_t *self, ai_orient_t *pOrient ) {
	sentient_t *sentient;
	sentient_t *enemy;
	sentient_info_t *pInfo;
	pathnode_t *node;
	vec3_t vDelta;

	sentient = self->sentient;
	enemy = sentient->pEnemy;
	if ( !enemy ) {
		Actor_FaceLikelyEnemyPath( self, pOrient );
		return;
	}

	pInfo = &self->sentientInfo[enemy - level.sentients];
	if ( !pInfo->VisCache.bVisible && self->Path.iPathTime + actorFaceEnemyPathDelay < level.time
		 && level.time - pInfo->VisCache.iLastUpdateTime > 500
		 && ( node = Path_FindFacingNode( pInfo, sentient, enemy ) ) != NULL ) {
		// lost sight of it a while ago: look where it would come from
		VectorSubtract( node->vOrigin, self->ent->r.currentOrigin, vDelta );
		if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] >= 1.0f ) {
			Actor_FaceVector( pOrient, vDelta, pOrient->fYawOffset );
		}
		return;
	}

	Sentient_GetOrigin( self->sentient->pEnemy, vDelta );
	VectorSubtract( vDelta, self->ent->r.currentOrigin, vDelta );
	if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] >= 1.0f ) {
		Actor_FaceVector( pOrient, vDelta, pOrient->fYawOffset );
	}
}

/*
===============
Actor_FaceEnemyOrMotion
===============
*/
static void __stdcall Actor_FaceEnemyOrMotion( actor_t *self, ai_orient_t *pOrient ) {
	sentient_t *enemy;
	vec3_t vDir;
	vec3_t vEnemyPos;

	if ( self->sentient->eTeam == TEAM_ALLIES && self->sentient->pEnemy && self->eSubState != 211
		 && Actor_CanSeeEnemy( self, 1000 ) == 0 ) {
		Actor_FaceMotion( self, pOrient );
		return;
	}

	if ( self->Path.wPathLen > 0 && ( self->Physics.vVelocity[0] != 0 || self->Physics.vVelocity[1] != 0 ) ) {
		enemy = self->sentient->pEnemy;
		if ( !enemy || ( self->eSubState != 211 && Actor_CanSeeSentient( self, enemy, 1000 ) == 0 ) ) {
			Actor_FaceMotion( self, pOrient );
			return;
		}
		Sentient_GetOrigin( self->sentient->pEnemy, vEnemyPos );
		VectorSubtract( vEnemyPos, self->ent->r.currentOrigin, vDir );
		VectorNormalize( vDir );
		if ( Path_MayFaceEnemy( &self->Path, vDir, self->ent->r.currentOrigin ) ) {
			Actor_FaceEnemy( self, pOrient );
		} else {
			Actor_FaceMotion( self, pOrient );
		}
		return;
	}

	Actor_FaceEnemy( self, pOrient );
}

/*
===============
Actor_DecideOrientation
===============
*/
void Actor_DecideOrientation( actor_t *self ) {
	ai_orient_t *pOrient;

	if ( self->ScriptOrient.eMode ) {
		pOrient = &self->ScriptOrient;
	} else {
		pOrient = &self->CodeOrient;
	}

	switch ( pOrient->eMode ) {
	case AI_ORIENT_TO_MOTION:
		Actor_FaceMotion( self, pOrient );
		break;
	case AI_ORIENT_TO_ENEMY:
		Actor_FaceEnemy( self, pOrient );
		break;
	case AI_ORIENT_TO_ENEMY_OR_MOTION:
		Actor_FaceEnemyOrMotion( self, pOrient );
		break;
	case AI_ORIENT_TO_GOAL:
		Actor_SetDesiredAngles( pOrient, 0, self->sentient->fGoalAngle );
		break;
	}
}

/*
===============
Actor_SetOrientMode
===============
*/
void Actor_SetOrientMode( actor_t *self, ai_orient_mode_t eMode ) {
	self->CodeOrient.eMode = eMode;
}

/*
===============================================================================

COMPASS FRIENDLIES

===============================================================================
*/

/*
===============
G_GetActorFriendlyIndex

The actor slot of an ally the compass shows, else -1
===============
*/
int G_GetActorFriendlyIndex( int entnum ) {
	gentity_t *ent;

	if ( !level.bDrawCompassFriendlies ) {
		return -1;
	}

	ent = &g_entities[entnum];
	if ( !ent->actor || !ent->actor->bDrawOnCompass || ent->sentient->eTeam != TEAM_ALLIES ) {
		return -1;
	}
	return ent->actor - level.actors;
}

/*
===============
G_GetClientActorFriendlyIndex
===============
*/
int G_GetClientActorFriendlyIndex( int entnum ) {
	int index;

	index = level.actorInfoIndex[entnum];
	if ( !level.actorFriendlyValid[index] ) {
		return -1;
	}
	return index;
}

/*
===============
G_GetFriendlyIndexActor
===============
*/
gentity_t *G_GetFriendlyIndexActor( int index ) {
	return level.actors[index].ent;
}

/*
===============
G_GetNonPVSFriendlyInfo

The next ally after lastEntNum the client can't see, packed for the compass:
the friendly index, the offset from origin in 4 unit steps and the yaw
===============
*/
int G_GetNonPVSFriendlyInfo( const vec3_t origin, int lastEntNum ) {
	int i;
	int iStart;
	int index;
	int iPos[2];
	float fScale[2];
	float vDelta[2];
	gentity_t *other;
	float fYaw;
	int packed;

	if ( !level.bDrawCompassFriendlies ) {
		return 0;
	}

	if ( lastEntNum == ENTITYNUM_NONE ) {
		iStart = 0;
	} else {
		iStart = lastEntNum + 1;
	}

	for ( i = 0; i < level.num_entities; i++ ) {
		other = &g_entities[( i + iStart ) % level.num_entities];
		if ( !other->inuse ) {
			continue;
		}
		if ( G_GetActorFriendlyIndex( other->s.number ) == -1 ) {
			continue;
		}
		if ( trap_InSnapshot( origin, other->s.number ) ) {
			continue;
		}

		index = G_GetActorFriendlyIndex( other->s.number );
		vDelta[0] = other->r.currentOrigin[0] - origin[0];
		vDelta[1] = other->r.currentOrigin[1] - origin[1];
		iPos[0] = ( int )( vDelta[0] + 0.5f );
		iPos[1] = ( int )( vDelta[1] + 0.5f );

		// scale down into the compass range
		fScale[0] = 1.0f;
		fScale[1] = 1.0f;
		if ( iPos[0] > 1024 ) {
			fScale[0] = 1024.0f / iPos[0];
		} else if ( iPos[0] < -1022 ) {
			fScale[0] = -1022.0f / iPos[0];
		}
		if ( iPos[1] > 1024 ) {
			fScale[1] = 1024.0f / iPos[1];
		} else if ( iPos[1] < -1022 ) {
			fScale[1] = -1022.0f / iPos[1];
		}
		if ( fScale[0] < 1.0f || fScale[1] < 1.0f ) {
			if ( fScale[0] < fScale[1] ) {
				iPos[1] = ( int )( iPos[1] * fScale[0] );
			} else if ( fScale[1] < fScale[0] ) {
				iPos[0] = ( int )( iPos[0] * fScale[1] );
			}
		}

		if ( iPos[0] > 1024 ) {
			iPos[0] = 1024;
		} else if ( iPos[0] < -1022 ) {
			iPos[0] = -1022;
		}
		if ( iPos[1] > 1024 ) {
			iPos[1] = 1024;
		} else if ( iPos[1] < -1022 ) {
			iPos[1] = -1022;
		}

		fYaw = other->r.currentAngles[YAW];
		packed = ( ( ( ( iPos[1] + 2 ) / 4 + 255 ) << 15 ) & 0xff8000 ) | ( ( ( ( iPos[0] + 2 ) / 4 + 255 ) << 6 ) & 0x7fc0 );
		return packed | ( ( int )( fYaw * ( 256.0f / 360.0f ) ) << 24 ) | ( index & 0x3f );
	}
	return 0;
}
