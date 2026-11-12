// actor_events.cpp -- sounds and sights the actors hear about: footsteps,
// gunfire, pain, bullets going past

#include "g_local.h"

typedef struct ai_event_def_s {
	const char *name;
	float fDefaultRadiusSqrd;
} ai_event_def_t;

static const ai_event_def_t aiEventDefs[AI_EV_MAX_EVENTS] = {
	{ NULL,                 0 },
	{ NULL,                 0 },
	{ "footstep",           512 * 512 },
	{ "footsteplite",       256 * 256 },
	{ "new_enemy",          1024 * 1024 },
	{ "pain",               512 * 512 },
	{ "death",              1024 * 1024 },
	{ "grenade_cook",       512 * 512 },
	{ "grenade_ping",       512 * 512 },
	{ "projectile_ping",    512 * 512 },
	{ "gunshot",            2048 * 2048 },
	{ "explosion",          4096 * 4096 },
	{ "door_open",          512 * 512 },
	{ "door_kick",          1024 * 1024 },
	{ NULL,                 0 },
	{ NULL,                 0 },
	{ "bullet",             128 * 128 },
	{ "projectile_impact",  512 * 512 },
	{ NULL,                 0 }
};

/*
===============
Actor_EventDefaultRadiusSqrd
===============
*/
float Actor_EventDefaultRadiusSqrd( ai_event_t event ) {
	return aiEventDefs[event].fDefaultRadiusSqrd;
}

/*
===============
Actor_NameForEvent
===============
*/
const char *Actor_NameForEvent( ai_event_t event ) {
	return aiEventDefs[event].name;
}

/*
===============
Actor_EventForName
===============
*/
ai_event_t Actor_EventForName( const char *name ) {
	int i;

	for ( i = 0; i < sizeof( aiEventDefs ) / sizeof( aiEventDefs[0] ); i++ ) {
		if ( aiEventDefs[i].name && !Q_stricmp( name, aiEventDefs[i].name ) ) {
			return (ai_event_t)i;
		}
	}

	return AI_EV_BAD;
}

/*
===============
Actor_GetPerfectInfo
===============
*/
void Actor_GetPerfectInfo( actor_t *self, sentient_t *pOther ) {
	Actor_UpdateLastKnownPos( self, pOther );
}

/*
===============
Actor_WasAttackedBy
===============
*/
void __stdcall Actor_WasAttackedBy( actor_t *self, sentient_t *pOther ) {
	self->sentientInfo[pOther - level.sentients].iLastAttackTime = level.time;
}

/*
===============
Actor_BroadcastTeamEvent

Tells the sentient's own team
===============
*/
void __stdcall Actor_BroadcastTeamEvent( sentient_t *self, ai_event_t event ) {
	Actor_BroadcastPointEvent( self->ent, event, 1 << self->eTeam, self->ent->r.currentOrigin, 0 );
}

/*
===============
Actor_BroadcastPointEvent

With no team flags the originator's enemies hear it; a radius of 0 uses the
event's default
===============
*/
void __stdcall Actor_BroadcastPointEvent( gentity_t *originator, ai_event_t event, int iTeamFlags,
								const vec3_t vPoint, float fRadiusSqrd ) {
	actor_t *actor;
	vec3_t vDelta;
	float fDistSqrd;
	team_t eEnemyTeam;

	if ( !iTeamFlags ) {
		if ( !originator->sentient ) {
			return;
		}
		eEnemyTeam = Sentient_EnemyTeam( originator->sentient->eTeam );
		if ( !eEnemyTeam ) {
			return;
		}
		iTeamFlags = 1 << eEnemyTeam;
	}

	if ( fRadiusSqrd == 0.0f ) {
		fRadiusSqrd = Actor_EventDefaultRadiusSqrd( event );
	}

	for ( actor = Actor_FirstActor( iTeamFlags ); actor; actor = Actor_NextActor( actor, iTeamFlags ) ) {
		VectorSubtract( actor->ent->r.currentOrigin, vPoint, vDelta );
		fDistSqrd = vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0];
		if ( fDistSqrd <= fRadiusSqrd ) {
			Actor_ReceivePointEvent( actor, originator, event, vPoint, fDistSqrd, fRadiusSqrd );
		}
	}
}

/*
===============
Actor_BroadcastLineEvent

Reaches the actors near the segment from vStart to vEnd
===============
*/
void __stdcall Actor_BroadcastLineEvent( gentity_t *originator, ai_event_t event, int iTeamFlags,
							   const vec3_t vStart, const vec3_t vEnd, float fRadiusSqrd ) {
	actor_t *actor;
	team_t eEnemyTeam;
	vec3_t vDir;
	float fLengthSqrd;
	float fDot;
	vec3_t vClosest;
	vec3_t vDelta;
	float fDistSqrd;

	if ( !iTeamFlags ) {
		if ( !originator->sentient ) {
			return;
		}
		eEnemyTeam = Sentient_EnemyTeam( originator->sentient->eTeam );
		if ( !eEnemyTeam ) {
			return;
		}
		iTeamFlags = 1 << eEnemyTeam;
	}

	if ( fRadiusSqrd == 0.0f ) {
		fRadiusSqrd = Actor_EventDefaultRadiusSqrd( event );
	}

	VectorSubtract( vEnd, vStart, vDir );
	fLengthSqrd = vDir[2] * vDir[2] + vDir[1] * vDir[1] + vDir[0] * vDir[0];

	for ( actor = Actor_FirstActor( iTeamFlags ); actor; actor = Actor_NextActor( actor, iTeamFlags ) ) {
		VectorSubtract( actor->ent->r.currentOrigin, vStart, vDelta );
		fDot = vDelta[2] * vDir[2] + vDelta[1] * vDir[1] + vDelta[0] * vDir[0];
		if ( fDot >= 0.0f ) {
			if ( fDot > fLengthSqrd ) {
				VectorCopy( vEnd, vClosest );
			} else {
				fDot = fDot / fLengthSqrd;
				VectorMA( vStart, fDot, vDir, vClosest );
			}
			VectorSubtract( actor->ent->r.currentOrigin, vClosest, vDelta );
			fDistSqrd = vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0];
			if ( fDistSqrd <= fRadiusSqrd ) {
				Actor_ReceiveLineEvent( actor, originator, event, vStart, vEnd, vClosest, fDistSqrd, fRadiusSqrd );
			}
		}
	}
}

/*
===============
Actor_EventFootstep
===============
*/
static void __stdcall Actor_EventFootstep( actor_t *self, sentient_t *originator, const float *vPoint ) {
	Actor_GetPerfectInfo( self, originator );
}

/*
===============
Actor_EventNewEnemy

A teammate saw an enemy: take over what it knows if it is newer
===============
*/
static void Actor_EventNewEnemy( actor_t *self, sentient_t *originator ) {
	actor_t *pOther;
	int i;

	pOther = originator->ent->actor;
	if ( pOther ) {
		i = originator->pEnemy - level.sentients;
		if ( self->sentientInfo[i].iLastKnownPosTime < pOther->sentientInfo[i].iLastKnownPosTime ) {
			self->sentientInfo[i].iLastAttackTime = 0;
			self->sentientInfo[i].iUnattackableTime = 0;
			self->sentientInfo[i].iLastKnownPosTime = pOther->sentientInfo[i].iLastKnownPosTime;
			VectorCopy( pOther->sentientInfo[i].vLastKnownPos, self->sentientInfo[i].vLastKnownPos );
			self->sentientInfo[i].bLastKnownNodeValid = pOther->sentientInfo[i].bLastKnownNodeValid;
			self->sentientInfo[i].pLastKnownNode = pOther->sentientInfo[i].pLastKnownNode;
			VectorCopy( pOther->sentientInfo[i].vLastKnownFrom, self->sentientInfo[i].vLastKnownFrom );
		}
	} else {
		Actor_GetPerfectInfo( self, originator->pEnemy );
	}
}

/*
===============
Actor_EventPain
===============
*/
static void __stdcall Actor_EventPain( actor_t *self, sentient_t *pCasualty, sentient_t *pAttacker ) {
	Actor_WasAttackedBy( self, pAttacker );
	Actor_GetPerfectInfo( self, pAttacker );
}

/*
===============
Actor_EventDeath
===============
*/
static void __stdcall Actor_EventDeath( actor_t *self, sentient_t *pCasualty, sentient_t *pAttacker ) {
	Actor_GetPerfectInfo( self, pAttacker );
}

/*
===============
Actor_EventGrenadePing
===============
*/
static void Actor_EventGrenadePing( actor_t *self, gentity_t *originator, const float *vPoint ) {
	Actor_GrenadePing( self, originator );
}

/*
===============
Actor_EventGunshot
===============
*/
static void __stdcall Actor_EventGunshot( actor_t *self, sentient_t *originator, const float *vPoint ) {
	Actor_GetPerfectInfo( self, originator );
}

/*
===============
Actor_EventExplosion
===============
*/
static void Actor_EventExplosion( actor_t *self, gentity_t *originator, const float *vPoint ) {
}

/*
===============
Actor_EventBullet
===============
*/
static void __stdcall Actor_EventBullet( actor_t *self, gentity_t *originator, const float *vStart, const float *vEnd,
							   const float *vClosest, float fDistSqrd, float fRadiusSqrd,
							   PARM_SUPPRESSION suppression ) {
	if ( !originator->sentient ) {
		return;
	}

	Actor_WasAttackedBy( self, originator->sentient );
	Actor_GetPerfectInfo( self, originator->sentient );
	if ( suppression == SUPPRESS ) {
		Actor_AddSuppressionLine( self, originator->sentient, vStart, vEnd );
	}
}

/*
===============
Actor_ReceivePointEvent
===============
*/
void __stdcall Actor_ReceivePointEvent( actor_t *self, gentity_t *originator, ai_event_t event, const vec3_t vPoint,
							  float fDistSqrd, float fRadiusSqrd ) {
	sentient_t *pOther;

	switch ( event ) {
	case AI_EV_FOOTSTEP:
	case AI_EV_FOOTSTEP_LITE:
		pOther = originator->sentient;
		if ( !Actor_CaresAboutInfo( self, pOther ) ) {
			break;
		}
		// a gunner only listens for enemies it lost track of recently
		if ( Actor_IsUsingTurret( self ) && *(int *)( (byte *)self->pTurret->pTurretInfo + 4 ) && pOther
			 && level.time - self->sentientInfo[pOther - level.sentients].iLastKnownPosTime >= 3000 ) {
			break;
		}
		Actor_EventFootstep( self, pOther, vPoint );
		break;
	case AI_EV_NEW_ENEMY:
		Actor_EventNewEnemy( self, originator->sentient );
		break;
	case AI_EV_PAIN:
		pOther = originator->enemy->sentient;
		if ( pOther && Actor_CaresAboutInfo( self, pOther ) ) {
			Actor_EventPain( self, originator->sentient, pOther );
		}
		break;
	case AI_EV_DEATH:
		pOther = originator->enemy->sentient;
		if ( pOther && Actor_CaresAboutInfo( self, pOther ) ) {
			Actor_EventDeath( self, originator->sentient, pOther );
		}
		break;
	case AI_EV_GRENADE_COOK:
		Com_Printf( "AI_EV_GRENADE_COOK not yet handled\n" );
		break;
	case AI_EV_GRENADE_PING:
	case AI_EV_PROJECTILE_PING:
		Actor_EventGrenadePing( self, originator, vPoint );
		break;
	case AI_EV_GUNSHOT:
		pOther = originator->sentient;
		if ( Actor_CaresAboutInfo( self, pOther ) ) {
			Actor_EventGunshot( self, pOther, vPoint );
		}
		break;
	case AI_EV_EXPLOSION:
		Actor_EventExplosion( self, originator, vPoint );
		break;
	case AI_EV_DOOR_OPEN:
		Com_Printf( "AI_EV_DOOR_OPEN not yet handled\n" );
		break;
	case AI_EV_DOOR_KICK:
		Com_Printf( "AI_EV_DOOR_KICK not yet handled\n" );
		break;
	default:
		break;
	}
}

/*
===============
Actor_ReceiveLineEvent
===============
*/
void __stdcall Actor_ReceiveLineEvent( actor_t *self, gentity_t *originator, ai_event_t event, const vec3_t vStart,
							 const vec3_t vEnd, const vec3_t vClosest, float fDistSqrd, float fRadiusSqrd ) {
	switch ( event ) {
	case AI_EV_BULLET:
		Actor_EventBullet( self, originator, vStart, vEnd, vClosest, fDistSqrd, fRadiusSqrd, SUPPRESS );
		break;
	case AI_EV_PROJECTILE_IMPACT:
		Actor_EventBullet( self, originator, vStart, vEnd, vClosest, fDistSqrd, fRadiusSqrd, DONT_SUPPRESS );
		break;
	default:
		break;
	}
}
