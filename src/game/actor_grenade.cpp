// actor_grenade.cpp -- grenade tosses, and the AIS_GRENADE state: fleeing a
// live grenade or throwing it back

#include "g_local.h"

#define MAX_GRENADE_HINTS       128
#define MASK_GRENADE_TOSS       0x0280e091

// grenade response steps (eSubState)
#define AIS_GRENADE_FLEE        600
#define AIS_GRENADE_TAKECOVER   601
#define AIS_GRENADE_COWER       602
#define AIS_GRENADE_COMBAT      603
#define AIS_GRENADE_COVERATTACK 604
#define AIS_GRENADE_ACQUIRE     605
#define AIS_GRENADE_THROWBACK   606

// a grenade is dangerous within its splash radius times this
static const float grenadeSafeDistScale = 1.2f;
// 600 units per second
static const float grenadeMaxSpeedSqrd = 600 * 600;
// a toss aims this fraction of the way short of the target
static const float grenadeAimShortFrac = 0.25f;
// a hint toss has to land this close to the target
static const float grenadeHintLandDistSqrd = 192 * 192;
// a grenade further than this is not picked up to be thrown back
static const float grenadeReturnMaxDist = 96;
// how close to the grenade the actor has to get to pick it up
static const float grenadePickupDistSqrd = 4 * 4;
static const float grenadePickupHeight = 32;

static vec3_t vDesperateTossOrigin;
static vec3_t grenadeHints[MAX_GRENADE_HINTS];

/*
=================
SP_info_grenade_hint

A spot the actors can bank a grenade toss off; the entity itself goes away
=================
*/
void SP_info_grenade_hint( gentity_t *self ) {
	if ( level.grenadeHintCount >= sizeof( grenadeHints ) / sizeof( grenadeHints[0] ) ) {
		G_Error( "MAX_GRENADE_HINTS (%i) exceeded\n", MAX_GRENADE_HINTS );
	}
	VectorCopy( self->r.currentOrigin, grenadeHints[level.grenadeHintCount] );
	level.grenadeHintCount++;
	G_FreeEntity( self );
}

/*
=================
Actor_Grenade_IsValidTrajectory

Traces the arc from vFrom with vVelocity in boxes that cover its sag, and
checks it comes down at vGoal
=================
*/
qboolean __stdcall Actor_Grenade_IsValidTrajectory( actor_t *self, const vec3_t vFrom, const vec3_t vVelocity,
										  const vec3_t vGoal ) {
	vec3_t mins;
	vec3_t maxs;
	float fInvGravity;
	float fTimeUp;
	float fHalfTimeUp;
	float fDisc;
	float fTimeDown;
	float fHalfTimeDown;
	float fTimeMid;
	float fTimeTotal;
	float fDrop;
	int hit;
	vec3_t vQuarter;
	vec3_t vPeak;
	vec3_t vMid;
	trace_t trace;
	sentient_t *sentient;

	VectorSet( mins, -1.0f, -1.0f, -1.0f );
	VectorSet( maxs, 1.0f, 1.0f, 1.0f );

	if ( vVelocity[2] > 0 ) {
		fInvGravity = 1.0f / g_gravity.value;
		fTimeUp = fInvGravity * vVelocity[2];
		fHalfTimeUp = fTimeUp * 0.5f;
		fDisc = fInvGravity * ( vFrom[2] - vGoal[2] ) * 2 + fTimeUp * fTimeUp;
		if ( fDisc <= 0 ) {
			return qfalse;
		}
		fTimeDown = sqrt( fDisc );
		fHalfTimeDown = fTimeDown * 0.5f;
	} else {
		fTimeUp = 0;
		fHalfTimeUp = 0;
		fDisc = ( vFrom[2] - vGoal[2] ) * g_gravity.value * 2 + vVelocity[2] * vVelocity[2];
		if ( fDisc <= 0 ) {
			return qfalse;
		}
		fTimeDown = ( sqrt( fDisc ) + vVelocity[2] ) / g_gravity.value;
		fHalfTimeDown = fTimeDown * 0.5f;
	}
	fTimeMid = fHalfTimeDown + fTimeUp;
	fTimeTotal = fTimeMid + fHalfTimeDown;

	if ( PM_FloatAbs( fTimeTotal * vVelocity[0] + vFrom[0] - vGoal[0] ) > 0.1f ) {
		return qfalse;
	}
	if ( PM_FloatAbs( fTimeTotal * vVelocity[1] + vFrom[1] - vGoal[1] ) > 0.1f ) {
		return qfalse;
	}

	hit = 0;
	if ( fTimeUp > 0 ) {
		fDrop = g_gravity.value * fHalfTimeUp * fHalfTimeUp;
		maxs[2] = 0.125f * fDrop + 1.0f;
		vQuarter[0] = fHalfTimeUp * vVelocity[0] + vFrom[0];
		vQuarter[1] = fHalfTimeUp * vVelocity[1] + vFrom[1];
		vQuarter[2] = fDrop * 1.5f + vFrom[2];
		trap_SightTrace( &hit, vFrom, mins, maxs, vQuarter, self->ent->s.number, ENTITYNUM_NONE, MASK_GRENADE_TOSS );
		if ( hit ) {
			return qfalse;
		}

		vPeak[0] = fTimeUp * vVelocity[0] + vFrom[0];
		vPeak[1] = fTimeUp * vVelocity[1] + vFrom[1];
		vPeak[2] = g_gravity.value * fTimeUp * fTimeUp * 0.5f + vFrom[2];
		trap_SightTrace( &hit, vQuarter, mins, maxs, vPeak, self->ent->s.number, ENTITYNUM_NONE, MASK_GRENADE_TOSS );
		if ( hit ) {
			return qfalse;
		}
	} else {
		VectorCopy( vFrom, vPeak );
	}

	maxs[2] = g_gravity.value * fHalfTimeDown * fHalfTimeDown * 0.125f + 1.0f;
	vMid[0] = fTimeMid * vVelocity[0] + vFrom[0];
	vMid[1] = fTimeMid * vVelocity[1] + vFrom[1];
	vMid[2] = ( vVelocity[2] - g_gravity.value * fTimeMid * 0.5f ) * fTimeMid + vFrom[2];
	trap_SightTrace( &hit, vPeak, mins, maxs, vMid, self->ent->s.number, ENTITYNUM_NONE, MASK_GRENADE_TOSS );
	if ( hit ) {
		return qfalse;
	}

	trap_Trace( &trace, vMid, mins, maxs, vGoal, self->ent->s.number, MASK_GRENADE_TOSS );
	if ( trace.fraction == 1.0f ) {
		return qtrue;
	}
	if ( trace.entityNum != ENTITYNUM_WORLD ) {
		return qfalse;
	}
	sentient = level.gentities[trace.entityNum].sentient;
	if ( !sentient || sentient->eTeam != Sentient_EnemyTeam( self->sentient->eTeam ) ) {
		return qfalse;
	}
	return qtrue;
}

/*
=================
Actor_Grenade_GetTossPositions

The hand position for a toss from vOrigin towards vTargetPos, and the point
to aim for
=================
*/
void __stdcall Actor_Grenade_GetTossPositions( const vec3_t vOrigin, const vec3_t vOffset, const vec3_t vTargetPos,
									 vec3_t vStartOut, vec3_t vTargetOut ) {
	vec3_t vDir;
	vec3_t vDelta;
	float fScale;

	vDir[0] = vOrigin[0] - vTargetPos[0];
	vDir[1] = vOrigin[1] - vTargetPos[1];
	VectorNormalize2D( vDir );

	vStartOut[0] = vDir[0] * vOffset[0] + vOrigin[0] - vDir[1] * vOffset[1];
	vStartOut[1] = vDir[1] * vOffset[0] + vDir[0] * vOffset[1] + vOrigin[1];
	vStartOut[2] = vOrigin[2] + vOffset[2];

	fScale = 1.0f - grenadeAimShortFrac;
	VectorSubtract( vTargetPos, vStartOut, vDelta );
	VectorScale( vDelta, fScale, vDelta );
	VectorAdd( vStartOut, vDelta, vTargetOut );
}

/*
=================
Actor_Grenade_CheckMaximumEnergyToss

The toss at the highest speed, flat or lobbed
=================
*/
qboolean __stdcall Actor_Grenade_CheckMaximumEnergyToss( actor_t *self, const vec3_t vFrom, const vec3_t vTargetPos,
											   qboolean bLob, vec3_t vVelOut ) {
	vec3_t vDelta;
	float fA;
	float fDisc;
	float fTime;

	VectorSubtract( vTargetPos, vFrom, vDelta );
	fA = grenadeMaxSpeedSqrd - g_gravity.value * vDelta[2];
	fDisc = fA * fA - DotProduct( vDelta, vDelta ) * g_gravity.value * g_gravity.value;
	if ( fDisc < 0 ) {
		return qfalse;
	}

	if ( bLob ) {
		fTime = ( sqrt( ( fA + sqrt( fDisc ) ) * 2 ) / g_gravity.value );
	} else {
		fTime = ( sqrt( ( fA - sqrt( fDisc ) ) * 2 ) / g_gravity.value );
	}

	vVelOut[0] = 1.0f / fTime * vDelta[0];
	vVelOut[1] = vDelta[1] * ( 1.0f / fTime );
	vVelOut[2] = 1.0f / fTime * vDelta[2] + g_gravity.value * fTime * 0.5f;
	return Actor_Grenade_IsValidTrajectory( self, vFrom, vVelOut, vTargetPos );
}

/*
=================
Actor_Grenade_CheckMinimumEnergyToss
=================
*/
qboolean Actor_Grenade_CheckMinimumEnergyToss( actor_t *self, const vec3_t vFrom, const vec3_t vTargetPos,
											   vec3_t vVelOut ) {
	vec3_t vDelta;
	float fDist;
	float fTime;

	VectorSubtract( vTargetPos, vFrom, vDelta );
	fDist = VectorLength( vDelta );
	if ( ( fDist + vDelta[2] ) * g_gravity.value > grenadeMaxSpeedSqrd ) {
		return qfalse;
	}

	fTime = sqrt( fDist / g_gravity.value * 2 );
	vVelOut[0] = 1.0f / fTime * vDelta[0];
	vVelOut[1] = vDelta[1] * ( 1.0f / fTime );
	vVelOut[2] = 1.0f / fTime * vDelta[2] + g_gravity.value * fTime * 0.5f;
	return Actor_Grenade_IsValidTrajectory( self, vFrom, vVelOut, vTargetPos );
}

/*
=================
Actor_Grenade_CheckGrenadeHintToss

A toss that goes through a grenade hint on the way and still lands near the
target
=================
*/
qboolean __stdcall Actor_Grenade_CheckGrenadeHintToss( actor_t *self, const vec3_t vFrom, const vec3_t vTargetPos,
											 vec3_t vVelOut ) {
	int i;
	vec3_t vDelta;
	vec3_t vHintDelta;
	vec3_t vLand;
	float vLandDelta[2];
	float fDist2D;
	float fHintDist2D;
	float fHintHeight;
	float fRise;
	float fDen;
	float fScale;
	float fSpeed2D;
	float fVelZ;

	if ( !level.grenadeHintCount ) {
		return qfalse;
	}

	VectorSubtract( vTargetPos, vFrom, vDelta );
	fDist2D = sqrt( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] );

	for ( i = 0; i < level.grenadeHintCount; i++ ) {
		VectorSubtract( grenadeHints[i], vFrom, vHintDelta );
		if ( DotProduct( vHintDelta, vDelta ) < 0 ) {
			continue;
		}

		fHintDist2D = VectorNormalize2D( vHintDelta );
		if ( fHintDist2D >= fDist2D || fHintDist2D == 0 ) {
			continue;
		}

		fHintHeight = vHintDelta[2];
		vLand[2] = vTargetPos[2];
		vHintDelta[2] = 0;
		vLand[0] = vHintDelta[0] * fDist2D + vFrom[0];
		vLand[1] = vHintDelta[1] * fDist2D + vFrom[1];
		vLandDelta[0] = vTargetPos[0] - vLand[0];
		vLandDelta[1] = vTargetPos[1] - vLand[1];
		if ( vLandDelta[1] * vLandDelta[1] + vLandDelta[0] * vLandDelta[0] > grenadeHintLandDistSqrd ) {
			continue;
		}

		fRise = fHintHeight * fDist2D;
		fDen = fHintDist2D * vDelta[2] - fRise;
		if ( fDen >= 0 ) {
			continue;
		}

		fScale = g_gravity.value / fDen * -0.5f;
		fSpeed2D = sqrt( ( fDist2D - fHintDist2D ) * fScale * fHintDist2D * fDist2D );
		fVelZ = fScale * ( ( fRise * fDist2D - fHintDist2D * fHintDist2D * vDelta[2] ) / fSpeed2D );
		if ( fVelZ * fVelZ + fSpeed2D * fSpeed2D > grenadeMaxSpeedSqrd ) {
			continue;
		}

		vVelOut[0] = fSpeed2D * vHintDelta[0];
		vVelOut[1] = fSpeed2D * vHintDelta[1];
		vVelOut[2] = fVelZ;
		if ( Actor_Grenade_IsValidTrajectory( self, vFrom, vVelOut, vLand ) ) {
			return qtrue;
		}
	}
	return qfalse;
}

/*
=================
compare_desperate_hints

qsort: the hints nearest vDesperateTossOrigin first
=================
*/
static int compare_desperate_hints( const void *a, const void *b ) {
	float fDistA;
	float fDistB;
	float dx;
	float dy;
	float dz;

	dx = ( (const float *)a )[0] - vDesperateTossOrigin[0];
	dy = ( (const float *)a )[1] - vDesperateTossOrigin[1];
	dz = ( (const float *)a )[2] - vDesperateTossOrigin[2];
	fDistA = dz * dz + dy * dy + dx * dx;
	dx = ( (const float *)b )[0] - vDesperateTossOrigin[0];
	dy = ( (const float *)b )[1] - vDesperateTossOrigin[1];
	dz = ( (const float *)b )[2] - vDesperateTossOrigin[2];
	fDistB = dz * dz + dy * dy + dx * dx;
	if ( fDistA < fDistB ) {
		return -1;
	}
	return fDistA > fDistB;
}

/*
=================
Actor_Grenade_CheckDesperateToss

Any grenade hint that can be hit, the nearest first
=================
*/
static qboolean __stdcall Actor_Grenade_CheckDesperateToss( actor_t *self, const float *vFrom, float *vVelOut ) {
	int i;

	if ( level.grenadeHintCount > 0 ) {
		VectorCopy( vFrom, vDesperateTossOrigin );
		qsort( grenadeHints, level.grenadeHintCount, sizeof( grenadeHints[0] ), compare_desperate_hints );

		for ( i = 0; i < level.grenadeHintCount; i++ ) {
			if ( Actor_Grenade_CheckMaximumEnergyToss( self, vFrom, grenadeHints[i], qfalse, vVelOut ) ) {
				return qtrue;
			}
		}
	}
	return qfalse;
}

/*
=================
Actor_Grenade_CheckToss

A toss at where the enemy will be, by the method checkGrenadeThrow named
=================
*/
qboolean __stdcall Actor_Grenade_CheckToss( actor_t *self, const vec3_t vOrigin, const vec3_t vOffset,
								  unsigned short method, vec3_t vStartOut, vec3_t vVelOut, qboolean bRecheck ) {
	sentient_t *enemy;
	vec3_t vEnemyPos;
	vec3_t vEnemyVel;
	vec3_t vTargetPos;
	vec3_t vAimPos;
	qboolean bValid;

	enemy = self->sentient->pEnemy;
	if ( !enemy ) {
		return qfalse;
	}
	if ( g_gravity.value <= 0 ) {
		return qfalse;
	}
	if ( self->pGrenade && !bRecheck ) {
		return qfalse;
	}

	VectorCopy( enemy->ent->r.currentOrigin, vEnemyPos );
	Sentient_GetVelocity( enemy, vEnemyVel );
	VectorAdd( vEnemyVel, vEnemyPos, vTargetPos );
	if ( !Actor_Grenade_IsSafeTarget( self, self->iGrenadeWeaponIndex, vTargetPos ) ) {
		return qfalse;
	}

	Actor_Grenade_GetTossPositions( vOrigin, vOffset, vTargetPos, vStartOut, vAimPos );
	if ( method == scr_const.min_energy ) {
		bValid = Actor_Grenade_CheckMinimumEnergyToss( self, vStartOut, vAimPos, vVelOut );
	} else if ( method == scr_const.min_time ) {
		bValid = Actor_Grenade_CheckMaximumEnergyToss( self, vStartOut, vAimPos, qfalse, vVelOut );
	} else if ( method == scr_const.max_time ) {
		bValid = Actor_Grenade_CheckMaximumEnergyToss( self, vStartOut, vAimPos, qtrue, vVelOut );
	} else {
		Scr_Error( va( "checkGrenadeThrow: method must be 'min energy', 'min time', or 'max time' - value passed in was %s",
					   SL_ConvertToString( method ) ) );
		bValid = qfalse;
	}
	if ( !bValid ) {
		bValid = Actor_Grenade_CheckGrenadeHintToss( self, vStartOut, vAimPos, vVelOut );
	}
	return bValid;
}

/*
=================
Actor_Grenade_IsSafeTarget

No friendly is near the target
=================
*/
qboolean __stdcall Actor_Grenade_IsSafeTarget( actor_t *self, int iWeaponIndex, const vec3_t vTargetPos ) {
	float fSafeDist;
	int iTeamFlags;
	sentient_t *sentient;
	vec3_t vOrigin;
	vec3_t vDelta;

	fSafeDist = bg_weaponInfo[iWeaponIndex]->explosionRadius * grenadeSafeDistScale;
	iTeamFlags = ~( 1 << Sentient_EnemyTeam( self->sentient->eTeam ) );
	for ( sentient = Sentient_FirstSentient( iTeamFlags ); sentient; sentient = Sentient_NextSentient( sentient, iTeamFlags ) ) {
		Sentient_GetOrigin( sentient, vOrigin );
		VectorSubtract( vTargetPos, vOrigin, vDelta );
		if ( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] <= fSafeDist ) {
			return qfalse;
		}
	}
	return qtrue;
}

/*
=================
Actor_PredictGrenadeLandPos

Where a live grenade will come to rest, once per bounce
=================
*/
static void Actor_PredictGrenadeLandPos( gentity_t *pGrenade ) {
	int iClipMask;
	int iLandTime;
	vec3_t vLandPos;

	if ( pGrenade->pos1[0] != vec3_origin[0] || pGrenade->pos1[1] != vec3_origin[1]
		 || pGrenade->pos1[2] != vec3_origin[2] ) {
		return;
	}

	iClipMask = pGrenade->clipmask;
	pGrenade->clipmask = iClipMask & ~( CONTENTS_BODY | CONTENTS_NOSTUCK_MASK );
	pGrenade->bMissileLandPredicted = G_PredictMissile( pGrenade, pGrenade->nextthink - level.time, vLandPos, qtrue,
												 &iLandTime );
	if ( !pGrenade->bMissileLandPredicted ) {
		VectorCopy( pGrenade->r.currentOrigin, pGrenade->pos1 );
		pGrenade->iMissileLandTime = level.time;
	} else {
		VectorCopy( vLandPos, pGrenade->pos1 );
		pGrenade->iMissileLandTime = iLandTime;
	}
	pGrenade->clipmask = iClipMask;
}

/*
=================
Actor_Grenade_IsPointSafe
=================
*/
qboolean Actor_Grenade_IsPointSafe( actor_t *self, const vec3_t vPoint ) {
	gentity_t *pGrenade;
	float fSafeDist;
	int hit;
	vec3_t vStart;
	vec3_t vEnd;
	float dx;
	float dy;
	float dz;

	pGrenade = self->pGrenade;
	fSafeDist = pGrenade->splashRadius * grenadeSafeDistScale;
	dx = vPoint[0] - pGrenade->pos1[0];
	dy = vPoint[1] - pGrenade->pos1[1];
	dz = vPoint[2] - pGrenade->pos1[2];
	if ( dz * dz + dy * dy + dx * dx > fSafeDist * fSafeDist ) {
		return qtrue;
	}

	vStart[0] = pGrenade->pos1[0];
	vStart[1] = pGrenade->pos1[1];
	vStart[2] = pGrenade->pos1[2] + 36.0f;
	vEnd[0] = vPoint[0];
	vEnd[1] = vPoint[1];
	vEnd[2] = vPoint[2] + 36.0f;
	hit = 0;
	trap_SightTrace( &hit, vStart, vec3_origin, vec3_origin, vEnd, self->ent->s.number, ENTITYNUM_NONE, MASK_SOLID );
	return hit != 0;
}

/*
=================
Actor_Grenade_AttemptEscape

Runs to the goal if that is away from the grenade, else away from it, to
cover if there is an enemy
=================
*/
static void __stdcall Actor_Grenade_AttemptEscape( actor_t *self, int bReevaluate ) {
	gentity_t *pGrenade;
	gentity_t *thrower;
	float fSafeDist;
	vec3_t vToGrenade;
	vec3_t vToGoal;
	path_t savedPath;

	if ( self->pGrenade->activator == self->ent ) {
		self->pGrenade->activator = NULL;
	}

	pGrenade = self->pGrenade;
	fSafeDist = pGrenade->splashRadius * grenadeSafeDistScale;
	if ( !bReevaluate && Actor_HasPath( self )
		 && !Path_EncroachesPoint2D( &self->Path, self->ent->r.currentOrigin, pGrenade->pos1, fSafeDist * fSafeDist ) ) {
		Actor_SetSubState( self, AIS_GRENADE_FLEE );
		return;
	}

	VectorSubtract( pGrenade->pos1, self->ent->r.currentOrigin, vToGrenade );
	VectorSubtract( self->sentient->vGoalPos, self->ent->r.currentOrigin, vToGoal );
	if ( DotProduct( vToGoal, vToGrenade ) < 0 && Actor_Grenade_IsPointSafe( self, self->sentient->vGoalPos ) ) {
		Actor_FindPathToGoal( self, 0, qtrue, qtrue );
		if ( Actor_HasPath( self ) ) {
			Actor_SetSubState( self, AIS_GRENADE_FLEE );
			return;
		}
	}

	Actor_FindPathAway( self, self->pGrenade->pos1, fSafeDist, qtrue, qtrue );
	if ( !Actor_HasPath( self ) && Actor_IsSuppressed( self ) ) {
		Actor_FindPathAway( self, self->pGrenade->pos1, fSafeDist, qfalse, qtrue );
	}

	if ( Actor_HasPath( self ) ) {
		// the thrower becomes the enemy
		if ( !self->sentient->pEnemy ) {
			thrower = self->pGrenade->parent;
			if ( thrower && thrower->sentient && thrower->sentient != self->sentient ) {
				Actor_UpdateLastKnownPos( self, thrower->sentient );
				Sentient_SetEnemy( self->sentient, self->pGrenade->parent->sentient, qtrue );
			}
		}

		if ( self->sentient->pEnemy ) {
			Actor_CopyPath( self, &savedPath );
			if ( Actor_Cover_FindCoverFromPoint( self, self->pGrenade->pos1, fSafeDist ) ) {
				Actor_SetSubState( self, AIS_GRENADE_TAKECOVER );
				return;
			}
			Actor_SetPath( self, &savedPath );
		}
		Actor_SetSubState( self, AIS_GRENADE_FLEE );
	} else {
		Actor_SetSubState( self, AIS_GRENADE_COWER );
	}
}

/*
=================
Actor_Grenade_AttemptReturn

Runs to the grenade to throw it back at its thrower
=================
*/
static qboolean __stdcall Actor_Grenade_AttemptReturn( actor_t *self ) {
	gentity_t *pGrenade;
	sentient_t *thrower;
	sentient_t *sentient;
	vec3_t vOffset;
	vec3_t vTargetPos;
	vec3_t vDir;
	vec3_t vPickupPos;
	vec3_t vStart;
	vec3_t vAimPos;
	qboolean bValid;

	pGrenade = self->pGrenade;
	VectorSet( vOffset, 0, 0, 60.0f );
	if ( !pGrenade->parent || !pGrenade->parent->sentient ) {
		return qfalse;
	}
	thrower = pGrenade->parent->sentient;
	sentient = self->sentient;
	if ( thrower->eTeam != Sentient_EnemyTeam( sentient->eTeam ) ) {
		return qfalse;
	}

	VectorCopy( thrower->ent->r.currentOrigin, vTargetPos );
	vDir[0] = self->ent->r.currentOrigin[0] - pGrenade->pos1[0];
	vDir[1] = self->ent->r.currentOrigin[1] - pGrenade->pos1[1];
	if ( VectorNormalize2D( vDir ) > grenadeReturnMaxDist ) {
		return qfalse;
	}

	// pick it up from the side away from the enemy
	if ( sentient->pEnemy ) {
		Sentient_GetOrigin( sentient->pEnemy, vDir );
		vDir[0] = pGrenade->pos1[0] - vDir[0];
		vDir[1] = pGrenade->pos1[1] - vDir[1];
		VectorNormalize2D( vDir );
	}
	vPickupPos[0] = vDir[0] * 32.0f + pGrenade->pos1[0];
	vPickupPos[1] = vDir[1] * 32.0f + pGrenade->pos1[1];
	vPickupPos[2] = pGrenade->pos1[2];

	Actor_Grenade_GetTossPositions( vPickupPos, vOffset, vTargetPos, vStart, vAimPos );
	bValid = Actor_Grenade_CheckMaximumEnergyToss( self, vStart, vAimPos, qfalse, vDir );
	if ( !bValid ) {
		bValid = Actor_Grenade_CheckDesperateToss( self, vStart, vDir );
	}
	if ( !bValid ) {
		return qfalse;
	}

	Actor_FindPath( self, vPickupPos, 0, qtrue, qfalse );
	if ( !Actor_HasPath( self ) ) {
		return qfalse;
	}

	self->bGrenadeTossValid = qtrue;
	Scr_SetString( &self->GrenadeTossMethod, scr_const.min_time );
	VectorCopy( vStart, self->vGrenadeTossPos );
	VectorCopy( vDir, self->vGrenadeTossVel );
	VectorCopy( vOffset, self->vGrenadeTossOffset );
	if ( self->pGrenade->activator != self->ent ) {
		self->pGrenade->nextthink += 1000;
		self->pGrenade->activator = self->ent;
		Actor_SetSubState( self, AIS_GRENADE_ACQUIRE );
	}
	return qtrue;
}

/*
=================
Actor_Grenade_DecideResponse
=================
*/
static void Actor_Grenade_DecideResponse( actor_t *self ) {
	if ( self->pGrenade->activator || self->bGrenadeTossValid || !Actor_Grenade_AttemptReturn( self ) ) {
		Actor_Grenade_AttemptEscape( self, qfalse );
	}
}

/*
=================
Actor_Grenade_ReevaluateResponse
=================
*/
static void Actor_Grenade_ReevaluateResponse( actor_t *self ) {
	const float *vPos;
	vec3_t vGoal;

	if ( self->pGrenade->activator == self->ent || ( !self->pGrenade->activator && !self->bGrenadeTossValid ) ) {
		if ( Actor_Grenade_AttemptReturn( self ) ) {
			return;
		}
		self->pGrenade->activator = NULL;
	}

	if ( self->sentient->pClaimedNode ) {
		vPos = self->sentient->pClaimedNode->vOrigin;
	} else if ( self->Path.wPathLen > 0 ) {
		VectorCopy( self->Path.vFinalGoal, vGoal );
		vPos = vGoal;
	} else {
		vPos = self->ent->r.currentOrigin;
	}

	if ( !Actor_Grenade_IsPointSafe( self, vPos ) ) {
		Actor_Grenade_AttemptEscape( self, qtrue );
	}
}

/*
=================
Actor_GrenadePing

A grenade landed nearby: the actor notices it, by its grenadeawareness
=================
*/
void Actor_GrenadePing( actor_t *self, gentity_t *pGrenade ) {
	sentient_t *thrower;
	vec3_t vOrigin;

	if ( self->pGrenade ) {
		return;
	}
	if ( rand() > self->grenadeAwareness * 32767.0f ) {
		return;
	}

	self->pGrenade = pGrenade;
	if ( pGrenade->parent ) {
		thrower = pGrenade->parent->sentient;
		if ( thrower && thrower->eTeam == Sentient_EnemyTeam( self->sentient->eTeam ) ) {
			Scr_AddEntity( pGrenade );
			Scr_Notify( self->ent, scr_const.grenade_danger, 1 );
		}
	}

	Actor_PredictGrenadeLandPos( pGrenade );
	Sentient_GetOrigin( self->sentient, vOrigin );
	if ( Actor_Grenade_IsPointSafe( self, vOrigin ) ) {
		self->pGrenade = NULL;
	}
}

/*
=================
Actor_GrenadeBounced

A grenade bounced off a body: predict again and let the actors fleeing it
think again
=================
*/
void Actor_GrenadeBounced( gentity_t *pGrenade, gentity_t *pHitEnt ) {
	actor_t *actor;

	if ( !( pHitEnt->r.contents & ( CONTENTS_BODY | CONTENTS_NOSTUCK_MASK ) ) ) {
		return;
	}

	VectorClear( pGrenade->pos1 );
	Actor_PredictGrenadeLandPos( pGrenade );
	for ( actor = Actor_FirstActor( -1 ); actor; actor = Actor_NextActor( actor, -1 ) ) {
		if ( actor->pGrenade == pGrenade && actor->eSimulatedState[0] == AIS_GRENADE ) {
			Actor_Grenade_ReevaluateResponse( actor );
		}
	}
}

/*
=================
Actor_DissociateGrenade
=================
*/
void Actor_DissociateGrenade( gentity_t *pGrenade ) {
	actor_t *actor;

	for ( actor = Actor_FirstActor( -1 ); actor; actor = Actor_NextActor( actor, -1 ) ) {
		if ( actor->pGrenade == pGrenade ) {
			actor->pGrenade = NULL;
		}
	}
	pGrenade->activator = NULL;
}

/*
=================
Actor_Grenade_Attach

The actor picks the grenade up into its right hand
=================
*/
void Actor_Grenade_Attach( actor_t *self ) {
	const char *worldModel;

	worldModel = bg_weaponInfo[self->pGrenade->s.weapon]->worldModel;
	G_EntDetach( self->ent, worldModel, "tag_weapon_right" );
	G_EntAttach( self->ent, worldModel, "tag_weapon_right" );
	self->CodeOrient.eMode = AI_ORIENT_TO_ENEMY;
	self->pGrenade->s.pos.trType = TR_STATIONARY;
	self->pGrenade->r.svFlags |= SVF_NOCLIENT;
	self->pGrenade->parent = self->ent;
}

/*
=================
Actor_Grenade_Detach

The grenade drops from the actor's hand
=================
*/
void Actor_Grenade_Detach( actor_t *self ) {
	float tagMat[4][4];

	G_EntDetach( self->ent, bg_weaponInfo[self->pGrenade->s.weapon]->worldModel, "tag_weapon_right" );
	G_DObjGetWorldTagMatrix( self->ent, "tag_weapon_right", tagMat[0] );
	VectorCopy( tagMat[3], self->pGrenade->r.currentOrigin );
	VectorCopy( tagMat[3], self->pGrenade->s.pos.trBase );
	VectorClear( self->pGrenade->s.pos.trDelta );
	self->pGrenade->s.pos.trTime = level.time;
	self->pGrenade->s.pos.trType = TR_GRAVITY;
	self->pGrenade->r.svFlags &= ~SVF_NOCLIENT;
	self->pGrenade->activator = NULL;
	VectorClear( self->pGrenade->pos1 );
}

/*
=================
Actor_Grenade_DropIfHeld
=================
*/
void Actor_Grenade_DropIfHeld( actor_t *self ) {
	if ( self->pGrenade && self->pGrenade->activator == self->ent ) {
		if ( self->pGrenade->r.svFlags & SVF_NOCLIENT ) {
			Actor_Grenade_Detach( self );
			trap_LinkEntity( self->pGrenade );
		}
		self->pGrenade->activator = NULL;
	}
}

/*
=================
Actor_Grenade_Start
=================
*/
ai_state_t __fastcall Actor_Grenade_Start( actor_t *self, ai_state_t ePrevState ) {
	if ( !self->pGrenade ) {
		return AIS_COVER;
	}
	Actor_Grenade_DecideResponse( self );
	return AIS_INVALID;
}

/*
=================
Actor_Grenade_Finish
=================
*/
void __fastcall Actor_Grenade_Finish( actor_t *self, ai_state_t eNextState ) {
	sentient_t *sentient;

	if ( eNextState != AIS_COVER ) {
		sentient = self->sentient;
		if ( sentient->pClaimedNode ) {
			Path_RelinquishNodeTemporarily( sentient->pClaimedNode, sentient );
			sentient->pClaimedNode = NULL;
		}
	}
	Actor_Grenade_DropIfHeld( self );
}

/*
=================
Actor_Grenade_Suspend
=================
*/
void __fastcall Actor_Grenade_Suspend( actor_t *self, ai_state_t eNextState ) {
	Actor_Grenade_DropIfHeld( self );
}

/*
=================
Actor_Grenade_Resume
=================
*/
ai_state_t __fastcall Actor_Grenade_Resume( actor_t *self, ai_state_t ePrevState ) {
	return (ai_state_t)( self->pGrenade == NULL );
}

/*
=================
Actor_Grenade_Cower
=================
*/
static void Actor_Grenade_Cower( actor_t *self ) {
	self->CodeOrient.eMode = AI_ORIENT_DONT_CHANGE;
	Actor_AnimStop( self, &g_scr_data.anim.grenade_cower );
}

/*
=================
Actor_Grenade_Combat

Out of the blast: fight from here
=================
*/
static void Actor_Grenade_Combat( actor_t *self ) {
	gentity_t *pCloseEnt;
	actor_t *other;

	if ( !self->sentient->pEnemy ) {
		Actor_SetSubState( self, AIS_GRENADE_COWER );
		Actor_Grenade_Cower( self );
		return;
	}

	Actor_SetOrientMode( self, AI_ORIENT_TO_ENEMY );
	pCloseEnt = self->pCloseEnt;
	if ( pCloseEnt ) {
		other = pCloseEnt->actor;
		if ( !other || ( other->Physics.vVelocity[0] == 0 && other->Physics.vVelocity[1] == 0 ) ) {
			if ( !pCloseEnt->actor || other->pCloseEnt != self->ent
				 || VectorDistanceSquared2D( self->ent->r.currentOrigin, pCloseEnt->r.currentOrigin ) < 900.0f ) {
				Actor_AnimStop( self, &g_scr_data.anim.combat );
				return;
			}
			pCloseEnt->actor->pCloseEnt = NULL;
			self->pCloseEnt = NULL;
		}
	}
	Actor_AnimCombat( self );
}

/*
=================
Actor_Grenade_CoverAttack
=================
*/
static void Actor_Grenade_CoverAttack( actor_t *self ) {
	if ( !self->sentient->pEnemy ) {
		Actor_SetSubState( self, AIS_GRENADE_COWER );
		Actor_Grenade_Cower( self );
		return;
	}
	self->CodeOrient.eMode = AI_ORIENT_TO_ENEMY;
	Actor_AnimSpecific( self, self->pAttackScriptFunc, AI_ANIM_USE_BOTH_DELTAS, true );
}

/*
=================
Actor_Grenade_Flee
=================
*/
static int __stdcall Actor_Grenade_Flee( actor_t *self ) {
	if ( self->Path.wPathLen <= 0 ) {
		if ( Actor_Grenade_IsPointSafe( self, self->ent->r.currentOrigin ) ) {
			Actor_SetSubState( self, AIS_GRENADE_COMBAT );
			Actor_Grenade_Combat( self );
		} else {
			Actor_SetSubState( self, AIS_GRENADE_COWER );
			Actor_Grenade_Cower( self );
		}
		return 0;
	}

	self->CodeOrient.eMode = AI_ORIENT_TO_ENEMY_OR_MOTION;
	self->bAtGoal = qfalse;
	self->iTeamMoveWaitTime = 0;
	Actor_MoveAlongPathWithTeam( self, qtrue, qfalse );
	if ( self->pCloseEnt || self->pPileUpActor ) {
		Actor_ClearPath( self );
	}
	return 0;
}

/*
=================
Actor_Grenade_TakeCover
=================
*/
static int __stdcall Actor_Grenade_TakeCover( actor_t *self ) {
	if ( self->Path.wPathLen <= 0 ) {
		Actor_Cover_PickAttackScript( self, self->sentient->pClaimedNode );
		if ( self->pAttackScriptFunc && Actor_Grenade_IsPointSafe( self, self->ent->r.currentOrigin ) ) {
			Actor_SetSubState( self, AIS_GRENADE_COVERATTACK );
			Actor_Grenade_CoverAttack( self );
			return 0;
		}
		Actor_SetSubState( self, AIS_GRENADE_COWER );
		Actor_Grenade_Cower( self );
		return 0;
	}

	self->CodeOrient.eMode = AI_ORIENT_TO_ENEMY_OR_MOTION;
	self->bAtGoal = qfalse;
	self->iTeamMoveWaitTime = 0;
	Actor_MoveAlongPathWithTeam( self, qtrue, qfalse );
	if ( self->pCloseEnt || self->pPileUpActor ) {
		Actor_ClearPath( self );
	}
	return 0;
}

/*
=================
Actor_Grenade_ThrowBack

Runs the grenade return script until it ends
=================
*/
static int Actor_Grenade_ThrowBack( actor_t *self ) {
	Actor_AnimSpecific( self, &g_scr_data.anim.grenade_return_throw, AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS, true );
	Actor_UpdateAnimScript( self, qtrue );
	if ( self->animScriptThread && Scr_IsThreadAlive( self->animScriptThread ) ) {
		Actor_UpdateOriginAndAngles( self );
		return 0;
	}

	Actor_SetState( self, AIS_EXPOSED );
	if ( self->pGrenade && self->pGrenade->activator == self->ent && ( self->pGrenade->r.svFlags & SVF_NOCLIENT ) ) {
		Scr_Error( va( "ai classname '%s' at (%g %g %g) finished the grenade return script without throwing a grenade",
					   SL_ConvertToString( self->ent->classname ), self->ent->r.currentOrigin[0],
					   self->ent->r.currentOrigin[1], self->ent->r.currentOrigin[2] ) );
	}
	return 1;
}

/*
=================
Actor_Grenade_Acquire

Runs to the grenade, then turns to it and starts the throw
=================
*/
static int Actor_Grenade_Acquire( actor_t *self ) {
	actor_t *other;
	gentity_t *ent;
	vec3_t vGoal;
	vec3_t vDir;

	if ( self->pPileUpEnt ) {
		Actor_Grenade_AttemptEscape( self, qtrue );
		other = self->pPileUpEnt->actor;
		if ( other && other->pGrenade == self->pGrenade && other->eSimulatedState[0] == AIS_GRENADE ) {
			Actor_Grenade_ReevaluateResponse( other );
		}
		if ( self->eSubState == AIS_GRENADE_ACQUIRE ) {
			Actor_SetSubState( self, AIS_GRENADE_COWER );
		}
		return 1;
	}

	if ( self->Physics.iHitEntnum != ENTITYNUM_NONE ) {
		Actor_Grenade_AttemptEscape( self, qtrue );
		if ( self->eSubState == AIS_GRENADE_ACQUIRE ) {
			Actor_SetSubState( self, AIS_GRENADE_COWER );
		}
		return 1;
	}

	if ( !Actor_HasPath( self ) ) {
		Actor_Grenade_ReevaluateResponse( self );
		if ( !Actor_HasPath( self ) ) {
			if ( self->eSubState == AIS_GRENADE_ACQUIRE ) {
				Actor_SetSubState( self, AIS_GRENADE_COWER );
			}
			return 1;
		}

		Actor_GetFinalPathGoal( self, vGoal );
		if ( VectorDistanceSquared2D( self->ent->r.currentOrigin, vGoal ) > grenadePickupDistSqrd ) {
			return 1;
		}
		ent = self->ent;
		if ( fabs( ent->r.currentOrigin[2] - vGoal[2] ) > grenadePickupHeight ) {
			if ( self->eSubState == AIS_GRENADE_ACQUIRE ) {
				Actor_Grenade_AttemptEscape( self, qtrue );
			}
			return 1;
		}

		VectorSubtract( self->pGrenade->pos1, ent->r.currentOrigin, vDir );
		Actor_FaceVector( &self->CodeOrient, vDir, 0 );
		Actor_SetOrientMode( self, AI_ORIENT_DONT_CHANGE );
		Actor_SetSubState( self, AIS_GRENADE_THROWBACK );
		return Actor_Grenade_ThrowBack( self );
	}

	Actor_SetOrientMode( self, AI_ORIENT_TO_ENEMY_OR_MOTION );
	Actor_AnimRun( self, &g_scr_data.anim.grenade_return_throw );
	Actor_PostThink( self );
	return 0;
}

/*
=================
Actor_Grenade_Think
=================
*/
int __fastcall Actor_Grenade_Think( actor_t *self ) {
	if ( !self->pGrenade ) {
		Actor_SetState( self, AIS_COVER );
		return 1;
	}

	Actor_PreThink( self, qtrue );

	switch ( self->eSubState ) {
	case AIS_GRENADE_FLEE:
		self->pszDebugInfo = "grenade_flee";
		if ( Actor_Grenade_Flee( self ) == 1 ) {
			return 1;
		}
		break;
	case AIS_GRENADE_TAKECOVER:
		self->pszDebugInfo = "grenade_takecover";
		if ( Actor_Grenade_TakeCover( self ) == 1 ) {
			return 1;
		}
		break;
	case AIS_GRENADE_COWER:
		self->pszDebugInfo = "grenade_cower";
		Actor_Grenade_Cower( self );
		break;
	case AIS_GRENADE_COMBAT:
		self->pszDebugInfo = "grenade_combat";
		Actor_Grenade_Combat( self );
		break;
	case AIS_GRENADE_COVERATTACK:
		self->pszDebugInfo = "grenade_coverattack";
		Actor_Grenade_CoverAttack( self );
		break;
	case AIS_GRENADE_ACQUIRE:
		self->pszDebugInfo = "grenade_acquire";
		return Actor_Grenade_Acquire( self );
	case AIS_GRENADE_THROWBACK:
		self->pszDebugInfo = "grenade_throwback";
		return Actor_Grenade_ThrowBack( self );
	}

	Actor_PostThink( self );
	return 0;
}

/*
=================
Actor_Grenade_NodeClaimRevoked
=================
*/
int __fastcall Actor_Grenade_NodeClaimRevoked( actor_t *self ) {
	pathnode_t *node;

	node = self->sentient->pClaimedNode;
	Sentient_ClaimNode( self->sentient, NULL );
	Path_MarkNodeInvalid( node, self->sentient->eTeam );

	if ( self->eSubState == AIS_GRENADE_TAKECOVER || self->eSubState == AIS_GRENADE_COVERATTACK ) {
		if ( self->pGrenade ) {
			Actor_Grenade_AttemptEscape( self, qtrue );
		}
	}
	return 1;
}
