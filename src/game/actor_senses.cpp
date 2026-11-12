// actor_senses.cpp -- what an actor can see and shoot at

#include "g_local.h"

// how far a gunner notices what its turret cannot aim at
static const float turretNoticeDist = 512;

// an enemy and how urgently the actor should look at it
typedef struct sentient_sort_s {
	sentient_t *sentient;
	float metric;
} sentient_sort_t;

/*
===============
Actor_CanSeePointFrom
===============
*/
float __stdcall Actor_CanSeePointFrom( actor_t *self, const vec3_t vStart, const vec3_t vEnd, float fMaxDistSqrd,
							 int iIgnoreEntNum ) {
	vec3_t vDelta;
	float fDistSqrd;
	int hit;

	if ( fMaxDistSqrd != 0.0f ) {
		VectorSubtract( vEnd, vStart, vDelta );
		fDistSqrd = vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0];
		if ( fDistSqrd > fMaxDistSqrd || fDistSqrd > level.fFogOpaqueDistSqrd ) {
			return 0;
		}
	}

	self->iTraceCount++;
	hit = 0;
	trap_SightTrace( &hit, vStart, vec3_origin, vec3_origin, vEnd, self->ent->s.number, iIgnoreEntNum,
					 MASK_AI_VISIBLE );
	if ( hit ) {
		return 0;
	}
	return 1.0f;
}

/*
===============
PointInFovAndRange
===============
*/
qboolean __stdcall PointInFovAndRange( const vec3_t vEyePos, const vec3_t vPoint, const vec3_t vEyeDir,
									float fovDot, float fMaxDistSqrd ) {
	vec3_t vDelta;
	float fDistSqrd;
	float fDot;

	VectorSubtract( vPoint, vEyePos, vDelta );
	fDistSqrd = vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0];
	if ( fMaxDistSqrd != 0.0f && ( fDistSqrd > fMaxDistSqrd || fDistSqrd > level.fFogOpaqueDistSqrd ) ) {
		return qfalse;
	}
	if ( fovDot != 0.0f ) {
		fDot = vDelta[2] * vEyeDir[2] + vDelta[1] * vEyeDir[1] + vDelta[0] * vEyeDir[0];
		if ( fDot < 0.0f || fDot * fDot < fDistSqrd * fovDot * fovDot ) {
			return qfalse;
		}
	}
	return qtrue;
}

/*
===============
Actor_CanSeePoint
===============
*/
float __stdcall Actor_CanSeePoint( actor_t *self, const vec3_t vPoint ) {
	return Actor_CanSeePointEx( self, vPoint, self->fovDot, self->fMaxSightDistSqrd, ENTITYNUM_NONE );
}

/*
===============
Actor_CanSeeEntityPoint

A point on ent, which doesn't block the view
===============
*/
float __stdcall Actor_CanSeeEntityPoint( actor_t *self, const vec3_t vPoint, gentity_t *ent ) {
	return Actor_CanSeePointEx( self, vPoint, self->fovDot, self->fMaxSightDistSqrd, ent->s.number );
}

/*
===============
Actor_CanSeePointExInternal
===============
*/
static float __stdcall Actor_CanSeePointExInternal( actor_t *self, int *pHit, const vec3_t vPoint, float fovDot,
										  float fMaxDistSqrd, int iIgnoreEntNum, float *vEyePos ) {
	vec3_t vEyeDir;
	vec3_t vDelta;
	float fDistSqrd;
	float fDot;

	if ( fovDot != 0.0f || fMaxDistSqrd != 0.0f ) {
		Actor_GetEyeDirection( self, vEyeDir );
		VectorSubtract( vPoint, vEyePos, vDelta );
		fDistSqrd = vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0];
		if ( fMaxDistSqrd != 0.0f && ( fDistSqrd > fMaxDistSqrd || fDistSqrd > level.fFogOpaqueDistSqrd ) ) {
			return 0;
		}
		if ( fovDot != 0.0f ) {
			fDot = vDelta[2] * vEyeDir[2] + vDelta[1] * vEyeDir[1] + vDelta[0] * vEyeDir[0];
			if ( fDot < 0.0f || fDot * fDot < fDistSqrd * fovDot * fovDot ) {
				return 0;
			}
		}
	}

	self->iTraceCount++;
	trap_SightTrace( pHit, vEyePos, vec3_origin, vec3_origin, vPoint, self->ent->s.number, iIgnoreEntNum,
					 MASK_AI_VISIBLE );
	if ( *pHit ) {
		return 0;
	}
	return 1.0f;
}

/*
===============
Actor_CanSeePointEx

A gunner looks from its turret
===============
*/
float __stdcall Actor_CanSeePointEx( actor_t *self, const vec3_t vPoint, float fovDot, float fMaxDistSqrd,
						   int iIgnoreEntNum ) {
	vec3_t vEyePos;
	float vAngles[2];
	int hit;

	if ( !self->pTurret || &g_entities[self->pTurret->r.ownerNum] != self->ent
		 || !turret_CanTargetPoint( self->pTurret, vPoint, vEyePos, vAngles ) ) {
		Actor_GetEyePosition( self, vEyePos );
	}

	hit = 0;
	return Actor_CanSeePointExInternal( self, &hit, vPoint, fovDot, fMaxDistSqrd, iIgnoreEntNum, vEyePos );
}

/*
===============
Actor_CanSeeEntity
===============
*/
float __stdcall Actor_CanSeeEntity( actor_t *self, gentity_t *ent ) {
	return Actor_CanSeeEntityEx( self, ent, self->fovDot, self->fMaxSightDistSqrd );
}

/*
===============
Actor_CanSeeEntityNoFov
===============
*/
float Actor_CanSeeEntityNoFov( actor_t *self, gentity_t *ent ) {
	return Actor_CanSeeEntityEx( self, ent, 0, self->fMaxSightDistSqrd );
}

/*
===============
Actor_CanSeeEntityEx

Updates the sentient's vis cache, the goal's, and what the other actor
knows of this one
===============
*/
float __stdcall Actor_CanSeeEntityEx( actor_t *self, gentity_t *ent, float fovDot, float fMaxDistSqrd ) {
	sentient_t *sentient;
	sentient_info_t *pInfo;
	vec3_t vTargetPos;
	vec3_t vEyePos;
	float fVisibility;
	float fov;
	qboolean bVisible;
	bool bUpdateCache;

	sentient = ent->sentient;
	if ( sentient ) {
		float vAngles[2];

		pInfo = &self->sentientInfo[sentient - level.sentients];
		Sentient_GetEyePosition( sentient, vTargetPos );
		if ( !Actor_IsUsingTurret( self ) ) {
			Actor_UpdateEyeInformation( self );
			VectorCopy( self->eyeInfo.vPos, vEyePos );
		} else if ( !turret_CanTargetPoint( self->pTurret, vTargetPos, vEyePos, vAngles )
					&& !turret_CanTargetSentient( self->pTurret, sentient, vTargetPos, vEyePos, vAngles ) ) {
			// a gunner notices what its turret cannot aim at only when it is close
			if ( level.time - pInfo->iLastKnownPosTime >= 1000
				 && VectorDistanceSquared2D( vTargetPos, self->ent->r.currentOrigin ) >= turretNoticeDist * turretNoticeDist ) {
				return 0;
			}
			Actor_GetEyePosition( self, vEyePos );
		}

		// the enemy is tracked all around
		fov = fovDot;
		if ( self->sentient->pEnemy == sentient || self->pFavoriteEnemy == sentient ) {
			fov = 0;
		}
		fVisibility = Actor_CanSeePointExInternal( self, &pInfo->VisCache.iTraceHit, vTargetPos, fov, fMaxDistSqrd,
												   ent->s.number, vEyePos );
	} else {
		VectorAdd( ent->r.mins, ent->r.maxs, vTargetPos );
		VectorScale( vTargetPos, 0.5f, vTargetPos );
		pInfo = NULL;
		fVisibility = Actor_CanSeePointEx( self, vTargetPos, fovDot, fMaxDistSqrd, ent->s.number );
	}

	// only a result the actor's own senses would give updates the caches
	if ( fVisibility > 0.0f ) {
		bUpdateCache = fovDot >= self->fovDot && fMaxDistSqrd <= self->fMaxSightDistSqrd;
	} else {
		bUpdateCache = fovDot <= self->fovDot && fMaxDistSqrd >= self->fMaxSightDistSqrd;
	}

	if ( bUpdateCache ) {
		if ( ent == self->sentient->pGoalEnt ) {
			VisCache_Update( &self->GoalVisCache, fVisibility >= self->fVisibilityThreshold, fVisibility );
		}

		if ( sentient ) {
			bVisible = fVisibility >= self->fVisibilityThreshold;
			VisCache_Update( &pInfo->VisCache, bVisible, fVisibility );
			if ( bVisible ) {
				if ( !self->pTurret || &g_entities[self->pTurret->r.ownerNum] != self->ent ) {
					pInfo->iUnattackableTime = 0;
				}
				Actor_UpdateLastKnownPos( self, sentient );
			}

			// seeing works both ways
			if ( ent->actor && fVisibility > 0.0f && !Actor_IsUsingTurret( self ) && !Actor_IsUsingTurret( ent->actor ) ) {
				vec3_t vOtherEyePos;

				Actor_GetEyePosition( self, vOtherEyePos );
				pInfo = &ent->actor->sentientInfo[self->sentient - level.sentients];
				bVisible = fVisibility >= ent->actor->fVisibilityThreshold;
				VisCache_Update( &pInfo->VisCache, bVisible, fVisibility );
				if ( bVisible ) {
					pInfo->iUnattackableTime = 0;
					Actor_UpdateLastKnownPos( ent->actor, self->sentient );
				}
			}
		}
	}

	return fVisibility;
}

/*
===============
Actor_CanSeeSentient

The cached result if it is at most iMaxLatency msec old
===============
*/
float __stdcall Actor_CanSeeSentient( actor_t *self, sentient_t *other, int iMaxLatency ) {
	sentient_info_t *pInfo;

	pInfo = &self->sentientInfo[other - level.sentients];
	if ( pInfo->VisCache.iLastUpdateTime && pInfo->VisCache.iLastUpdateTime + iMaxLatency >= level.time ) {
		return pInfo->VisCache.fVisibility;
	}
	return Actor_CanSeeEntity( self, other->ent );
}

/*
===============
Actor_CanSeeSentientNoFov
===============
*/
float Actor_CanSeeSentientNoFov( actor_t *self, sentient_t *other ) {
	return Actor_CanSeeEntityNoFov( self, other->ent );
}

/*
===============
Actor_CanSeeEnemy
===============
*/
float Actor_CanSeeEnemy( actor_t *self, int iMaxLatency ) {
	return Actor_CanSeeSentient( self, self->sentient->pEnemy, iMaxLatency );
}

/*
===============
Actor_CanSeeEnemyNoFov
===============
*/
float Actor_CanSeeEnemyNoFov( actor_t *self ) {
	return Actor_CanSeeSentientNoFov( self, self->sentient->pEnemy );
}

/*
===============
Actor_CanSeeGoal
===============
*/
float Actor_CanSeeGoal( actor_t *self, int iMaxLatency ) {
	sentient_t *sentient;

	if ( self->GoalVisCache.iLastUpdateTime && self->GoalVisCache.iLastUpdateTime + iMaxLatency >= level.time ) {
		return self->GoalVisCache.fVisibility;
	}

	sentient = self->sentient;
	if ( sentient->pGoalEnt ) {
		return Actor_CanSeeEntityEx( self, sentient->pGoalEnt, self->fovDot, self->fMaxSightDistSqrd );
	}
	if ( sentient->vGoalPos[0] == vec3_origin[0] && sentient->vGoalPos[1] == vec3_origin[1]
		 && sentient->vGoalPos[2] == vec3_origin[2] ) {
		return Actor_CanSeePoint( self, sentient->vGoalPos );
	}
	return 0;
}

/*
===============
Actor_CanSeeSentientEx

A cached sighting from a wider test still counts
===============
*/
float __stdcall Actor_CanSeeSentientEx( actor_t *self, sentient_t *other, float fovDot, float fMaxDistSqrd, int iMaxLatency ) {
	vis_cache_t *pCache;

	pCache = &self->sentientInfo[other - level.sentients].VisCache;
	if ( pCache->iLastUpdateTime && pCache->iLastUpdateTime + iMaxLatency >= level.time && pCache->fVisibility > 0.0f
		 && fovDot <= self->fovDot && fMaxDistSqrd <= self->fMaxSightDistSqrd ) {
		return pCache->fVisibility;
	}
	return Actor_CanSeeEntityEx( self, other->ent, fovDot, fMaxDistSqrd );
}

/*
===============
Actor_CanSeeEnemyEx
===============
*/
float __stdcall Actor_CanSeeEnemyEx( actor_t *self, float fovDot, float fMaxDistSqrd, int iMaxLatency ) {
	sentient_t *pEnemy;

	pEnemy = self->sentient->pEnemy;
	if ( !pEnemy ) {
		return 0;
	}
	return Actor_CanSeeSentientEx( self, pEnemy, fovDot, fMaxDistSqrd, iMaxLatency );
}

/*
===============
Actor_CanSeeGoalEx
===============
*/
float __stdcall Actor_CanSeeGoalEx( actor_t *self, float fovDot, float fMaxDistSqrd, int iMaxLatency ) {
	sentient_t *sentient;

	if ( self->GoalVisCache.iLastUpdateTime && self->GoalVisCache.iLastUpdateTime + iMaxLatency >= level.time
		 && self->GoalVisCache.fVisibility > 0.0f && fovDot <= self->fovDot && fMaxDistSqrd <= self->fMaxSightDistSqrd ) {
		return self->GoalVisCache.fVisibility;
	}

	sentient = self->sentient;
	if ( sentient->pGoalEnt ) {
		return Actor_CanSeeEntityEx( self, sentient->pGoalEnt, fovDot, fMaxDistSqrd );
	}
	if ( sentient->vGoalPos[0] == vec3_origin[0] && sentient->vGoalPos[1] == vec3_origin[1]
		 && sentient->vGoalPos[2] == vec3_origin[2] ) {
		return Actor_CanSeePointEx( self, sentient->vGoalPos, fovDot, fMaxDistSqrd, ENTITYNUM_NONE );
	}
	return 0;
}

/*
===============
Actor_CanShootFrom

Would a shot from vFrom reach vTarget, or hit an enemy on the way
===============
*/
qboolean Actor_CanShootFrom( actor_t *self, const vec3_t vTarget, const vec3_t vFrom ) {
	trace_t trace;
	sentient_t *sentient;
	vec3_t vDelta;

	VectorSubtract( vFrom, vTarget, vDelta );
	if ( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] > level.fFogOpaqueDistSqrd ) {
		return qfalse;
	}

	trap_Trace( &trace, vFrom, NULL, NULL, vTarget, self->ent->s.number, MASK_AI_SHOT );
	if ( trace.fraction == 1.0f ) {
		return qtrue;
	}
	if ( !trace.startsolid ) {
		sentient = g_entities[trace.entityNum].sentient;
		if ( sentient && sentient->eTeam != self->sentient->eTeam ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
===============
Actor_CanShootEnemy
===============
*/
qboolean Actor_CanShootEnemy( actor_t *self ) {
	vec3_t vTarget;
	vec3_t vMuzzle;

	Sentient_GetEyePosition( self->sentient->pEnemy, vTarget );
	vTarget[2] -= 16.0f;
	if ( !Actor_GetMuzzleInfo( self, vMuzzle, NULL ) ) {
		return qfalse;
	}
	return Actor_CanShootFrom( self, vTarget, vMuzzle );
}

/*
===============
compare_sentient_sort

The metrics are never negative: their bits sort like ints
===============
*/
static int compare_sentient_sort( const void *pe1, const void *pe2 ) {
	return *(const int *)&( (const sentient_sort_t *)pe2 )->metric
		   - *(const int *)&( (const sentient_sort_t *)pe1 )->metric;
}

/*
===============
Actor_UpdateSight

Tests the enemies in order of near and long unseen, until one costs a
sight trace
===============
*/
void __stdcall Actor_UpdateSight( actor_t *self ) {
	team_t eEnemyTeam;
	int iTeamFlags;
	sentient_t *other;
	sentient_sort_t sorted[MAX_SENTIENTS];
	int count;
	int i;
	int iTime;
	int iTraceCount;
	vis_cache_t *pCache;
	vec3_t vDelta;

	eEnemyTeam = Sentient_EnemyTeam( self->sentient->eTeam );
	if ( !eEnemyTeam ) {
		return;
	}
	iTeamFlags = 1 << eEnemyTeam;

	count = 0;
	for ( other = Sentient_FirstSentient( iTeamFlags ); other; other = Sentient_NextSentient( other, iTeamFlags ) ) {
		Sentient_GetOrigin( other, vDelta );
		VectorSubtract( vDelta, self->ent->r.currentOrigin, vDelta );
		iTime = PositiveOrZero( level.time - self->sentientInfo[other - level.sentients].VisCache.iLastUpdateTime - 100 );
		sorted[count].sentient = other;
		sorted[count].metric = __fsqrt( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] ) * iTime;
		count++;
	}

	if ( count > 1 ) {
		qsort( sorted, count, sizeof( sorted[0] ), compare_sentient_sort );
	}

	iTraceCount = self->iTraceCount;
	for ( i = 0; i < count; i++ ) {
		pCache = &self->sentientInfo[sorted[i].sentient - level.sentients].VisCache;
		if ( !pCache->iLastUpdateTime || pCache->iLastUpdateTime < level.time ) {
			Actor_CanSeeEntityEx( self, sorted[i].sentient->ent, self->fovDot, self->fMaxSightDistSqrd );
		}
		if ( self->iTraceCount != iTraceCount ) {
			break;
		}
	}
}
