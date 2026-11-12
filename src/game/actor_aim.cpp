// actor_aim.cpp -- actor shooting: accuracy, aimed hits and near misses,
// melee

#include "g_local.h"

// how much of the player the shooter can see scales the accuracy
static const float fTwoPointsVisibleScale = 0.8f;
static const float fOnePointVisibleScale = 0.5f;

// misses go up to this far below the top of the head
static const float fMissHeadRange = -44.0f;

static int missSeed = 6969;

// -1 to 1
#define AIM_CRANDOM()   ( 2.0f * ( (float)rand() / 32768.0f ) - 1.0f )

/*
=================
Actor_GetAccuracyFraction
=================
*/
static float Actor_GetAccuracyFraction( actor_t *self, sentient_t *enemy, float fDist,
										const weaponFileInfo_t *weapInfo ) {
	if ( fDist < weapInfo->aiEffectiveRange ) {
		return 1.0f;
	}
	if ( fDist > weapInfo->aiMissRange ) {
		return 0;
	}
	return 1.0f - ( fDist - weapInfo->aiEffectiveRange ) / ( weapInfo->aiMissRange - weapInfo->aiEffectiveRange );
}

/*
=================
LateralMovementFactor

How fast the enemy moves across the line of fire
=================
*/
static float LateralMovementFactor( actor_t *self, sentient_t *enemy ) {
	vec3_t vTrailPos;
	int iTrailTime;
	int iDeltaTime;
	vec3_t vEyePos;
	vec3_t vMove;
	vec3_t vDir;
	vec3_t vOrigin;
	float fDist;

	Sentient_GetTrailPos( enemy, vTrailPos, &iTrailTime );
	iDeltaTime = level.time - iTrailTime;

	Sentient_GetEyePosition( enemy, vEyePos );
	VectorSubtract( vTrailPos, vEyePos, vMove );
	fDist = VectorNormalize( vMove );
	if ( fDist < 0.01 ) {
		return 0;
	}

	Sentient_GetOrigin( self->sentient, vOrigin );
	VectorSubtract( vEyePos, vOrigin, vDir );
	VectorNormalize( vDir );
	return ( 1.0f - (float)fabs( DotProduct( vDir, vMove ) ) )
		   * ( fDist / ( iDeltaTime * enemy->ent->client->ps.speed * 0.001f ) );
}

/*
=================
Actor_GetAdjustedAccuracy
=================
*/
static float Actor_GetAdjustedAccuracy( actor_t *self, sentient_t *enemy, float fDist,
										const weaponFileInfo_t *weapInfo, float *pfMissFrac ) {
	float fAccuracy;
	float fStationary;
	float fMoving;
	float fScale;
	gclient_t *client;

	fScale = 1.0f;
	if ( fDist < weapInfo->aiEffectiveRange ) {
		*pfMissFrac = 0;
	} else {
		if ( fDist < weapInfo->aiMissRange ) {
			*pfMissFrac = ( fDist - weapInfo->aiEffectiveRange ) / ( weapInfo->aiMissRange - weapInfo->aiEffectiveRange );
		} else {
			*pfMissFrac = fDist / weapInfo->aiMissRange;
		}
	}

	if ( *pfMissFrac > 0 ) {
		fAccuracy = 1.0f - fDist / ( weapInfo->aiMissRange * 3.0f );
		if ( fAccuracy < 0 ) {
			fAccuracy = 0;
		}
	} else {
		fAccuracy = 1.0f;
	}
	fAccuracy *= self->accuracyStationaryMod;

	if ( enemy->ent->client ) {
		fStationary = 1.0f - LateralMovementFactor( self, enemy );
	} else {
		fStationary = 0;
	}

	fMoving = ( 1.0f - *pfMissFrac ) * self->accuracy;
	if ( fMoving < 0 ) {
		fMoving = 0;
	}
	fAccuracy = fStationary * fAccuracy + ( 1.0f - fStationary ) * fMoving;

	client = enemy->ent->client;
	if ( client ) {
		vec3_t vEyePos;
		vec3_t vFeetPos;
		vec3_t vMidPos;
		int iVisible;

		if ( client->ps.pm_flags & PMF_PRONE ) {
			fScale = g_accuracyStanceProneMod.value;
		} else if ( client->ps.pm_flags & PMF_DUCKED ) {
			fScale = g_accuracyStanceCrouchMod.value;
		}

		// how much of the enemy can be seen: feet, middle and eyes
		iVisible = 0;
		VectorCopy( enemy->ent->client->ps.origin, vFeetPos );
		Sentient_GetEyePosition( enemy, vEyePos );
		VectorSubtract( vFeetPos, vEyePos, vMidPos );
		VectorMA( vEyePos, 0.5f, vMidPos, vMidPos );

		if ( Actor_CanSeeEntityPoint( self, vFeetPos, enemy->ent ) != 0 ) {
			iVisible++;
		}
		if ( Actor_CanSeeEntityPoint( self, vMidPos, enemy->ent ) != 0 ) {
			iVisible++;
		}
		if ( Actor_CanSeeEntityPoint( self, vEyePos, enemy->ent ) != 0 ) {
			iVisible++;
		}

		if ( iVisible == 2 ) {
			fScale = fTwoPointsVisibleScale * fScale;
		} else if ( iVisible == 1 ) {
			fScale = fOnePointVisibleScale * fScale;
		} else if ( iVisible == 0 ) {
			fScale = 0.1f;
		}
	}

	fAccuracy = fScale * fAccuracy;
	if ( enemy->ent->client && ( g_gameskill.integer == 0 || g_gameskill.integer == 1 ) ) {
		fAccuracy *= 0.5f;
	}
	return fAccuracy;
}

/*
=================
Actor_CheckDefiniteHit
=================
*/
static qboolean Actor_CheckDefiniteHit( actor_t *self, weaponParms *wp, float *pfMissFrac,
										float fAccuracyMod ) {
	vec3_t vEyePos;
	vec3_t vOrigin;
	vec3_t vEnemyOrigin;
	vec3_t vDelta;
	float fAccuracy;

	Sentient_GetEyePosition( self->sentient->pEnemy, vEyePos );
	Sentient_GetOrigin( self->sentient, vOrigin );
	Sentient_GetOrigin( self->sentient->pEnemy, vEnemyOrigin );
	VectorSubtract( vOrigin, vEnemyOrigin, vDelta );
	fAccuracy = Actor_GetAdjustedAccuracy( self, self->sentient->pEnemy,
										   sqrt( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] ),
										   wp->weapInfo, pfMissFrac ) * fAccuracyMod;
	self->fLastAccuracy = fAccuracy;
	return random() < fAccuracy;
}

/*
=================
Actor_FillWeaponParms
=================
*/
void Actor_FillWeaponParms( actor_t *self, weaponParms *wp ) {
	VectorCopy( self->vLookForward, wp->forward );
	VectorCopy( self->vLookRight, wp->right );
	VectorCopy( self->vLookUp, wp->up );
	if ( !Actor_GetMuzzleInfo( self, wp->muzzleTrace, wp->gunForward ) ) {
		Actor_GetEyePosition( self, wp->muzzleTrace );
		VectorCopy( wp->forward, wp->gunForward );
	}
}

/*
=================
Actor_HitSentient

Aims at the enemy's head, give or take a little
=================
*/
static void Actor_HitSentient( weaponParms *wp, sentient_t *enemy ) {
	vec3_t vPos;
	vec3_t vDir;
	vec3_t vSide;
	float fHeadHeight;
	float fOffset;

	Sentient_GetEyePosition( enemy, vPos );
	fHeadHeight = Sentient_GetHeadHeight( enemy );

	VectorSubtract( vPos, wp->muzzleTrace, vDir );
	VectorNormalize( vDir );
	CrossProduct( vDir, wp->up, vSide );
	VectorNormalize( vSide );

	if ( enemy->ent->client ) {
		fOffset = AIM_CRANDOM() * 8.0f;
		VectorMA( vPos, fOffset, vSide, vPos );
	} else {
		vPos[0] += AIM_CRANDOM() * actorMaxs[1] * vSide[0];
		vPos[1] += AIM_CRANDOM() * actorMaxs[1] * vSide[1];
		vPos[2] += AIM_CRANDOM() * actorMaxs[1] * vSide[2];
	}

	fOffset = (float)rand() / 32768.0f * fMissHeadRange + fHeadHeight;
	VectorMA( vPos, fOffset, wp->up, vPos );

	VectorSubtract( vPos, wp->muzzleTrace, wp->forward );
	VectorNormalize( wp->forward );
}

/*
=================
Actor_HitTarget
=================
*/
void Actor_HitTarget( weaponParms *wp, const vec3_t vTargetPos, vec3_t vDirOut ) {
	vec3_t vPos;
	vec3_t vSide;

	VectorSubtract( vTargetPos, wp->muzzleTrace, vPos );
	VectorNormalize( vPos );
	CrossProduct( vPos, wp->up, vSide );
	VectorNormalize( vSide );

	VectorMA( vTargetPos, AIM_CRANDOM() * 8.0f, vSide, vPos );
	VectorMA( vPos, AIM_CRANDOM() * 8.0f, wp->up, vPos );

	VectorSubtract( vPos, wp->muzzleTrace, vDirOut );
	VectorNormalize( vDirOut );
}

/*
=================
Actor_HitEnemy
=================
*/
static void Actor_HitEnemy( actor_t *self, weaponParms *wp ) {
	self->missCount = 0;
	Actor_HitSentient( wp, self->sentient->pEnemy );
}

/*
=================
Actor_MissSentient

Aims past the enemy: beside the player's head, or well to the side of an actor
=================
*/
static void Actor_MissSentient( weaponParms *wp, float fMissFrac, sentient_t *enemy ) {
	static float fMissOffset = 6969.0f;
	gentity_t *ent;
	vec3_t vPos;
	vec3_t vDir;
	vec3_t vSide;
	float fBack;

	ent = enemy->ent;
	if ( fMissOffset == 6969.0f ) {
		fMissOffset = sqrt( ( actorMaxs[1] * actorMaxs[1] + actorMaxs[1] * actorMaxs[1] ) * 3.0f );
	}

	Sentient_GetEyePosition( enemy, vPos );
	VectorSubtract( vPos, wp->muzzleTrace, vDir );
	VectorNormalize( vDir );
	CrossProduct( vDir, wp->up, vSide );
	VectorNormalize( vSide );

	if ( ent->client ) {
		int iSign;
		float fSide;
		float fUp;

		iSign = RandomFloat( &missSeed ) > 0.5 ? 1 : -1;
		fSide = (float)iSign * ( ( RandomFloat( &missSeed ) + 1.0f ) * 8.0f );
		fBack = -( playerMaxs[0] + 1.0f );
		VectorMA( vPos, fBack, vDir, vPos );
		VectorMA( vPos, fSide, vSide, vPos );
		fUp = (float)rand() / 32768.0f * fMissHeadRange + Sentient_GetHeadHeight( enemy );
		VectorMA( vPos, fUp, wp->up, vPos );
	} else {
		int iSign;
		float fSide;
		float fUp;

		iSign = RandomFloat( &missSeed ) > 0.5 ? 1 : -1;
		fSide = (float)iSign * fMissOffset;
		fBack = -( playerMaxs[0] + 1.0f );
		VectorMA( vPos, fBack, vDir, vPos );
		VectorMA( vPos, fSide, vSide, vPos );
		fUp = AIM_CRANDOM() * 12.0f;
		VectorMA( vPos, fUp, wp->up, vPos );
	}

	VectorSubtract( vPos, wp->muzzleTrace, wp->forward );
	VectorNormalize( wp->forward );
}

/*
=================
Actor_MissTarget
=================
*/
void Actor_MissTarget( weaponParms *wp, const vec3_t vTargetPos, vec3_t vDirOut ) {
	static float fMissOffset = 6969.0f;
	vec3_t vPos;
	vec3_t vDir;
	vec3_t vSide;
	int iSign;
	float fSide;
	float fBack;
	float fUp;

	if ( fMissOffset == 6969.0f ) {
		fMissOffset = sqrt( ( actorMaxs[1] * actorMaxs[1] + actorMaxs[1] * actorMaxs[1] ) * 3.0f );
	}

	VectorSubtract( vTargetPos, wp->muzzleTrace, vDir );
	VectorNormalize( vDir );
	CrossProduct( vDir, wp->up, vSide );
	VectorNormalize( vSide );

	iSign = RandomFloat( &missSeed ) > 0.5 ? 1 : -1;
	fSide = (float)iSign * fMissOffset;
	fBack = -( playerMaxs[0] + 1.0f );
	VectorMA( vTargetPos, fBack, vDir, vPos );
	VectorMA( vPos, fSide, vSide, vPos );
	fUp = AIM_CRANDOM() * 12.0f;
	VectorMA( vPos, fUp, wp->up, vPos );

	VectorSubtract( vPos, wp->muzzleTrace, vDirOut );
	VectorNormalize( vDirOut );
}

/*
=================
Actor_MissEnemy
=================
*/
static void Actor_MissEnemy( actor_t *self, weaponParms *wp, float fMissFrac ) {
	self->missCount++;
	Actor_MissSentient( wp, fMissFrac, self->sentient->pEnemy );
}

/*
=================
Actor_ShootNoEnemy
=================
*/
static void Actor_ShootNoEnemy( actor_t *self, weaponParms *wp ) {
	VectorCopy( wp->gunForward, wp->forward );
}

/*
=================
Actor_ShootPos
=================
*/
static void Actor_ShootPos( actor_t *self, weaponParms *wp, const float *vPos ) {
	VectorSubtract( vPos, wp->muzzleTrace, wp->forward );
	VectorNormalize( wp->forward );
}

/*
=================
Actor_ClampShot

Keeps the shot within 15 degrees of the gun
=================
*/
static void Actor_ClampShot( actor_t *self, weaponParms *wp ) {
	float fDot;
	vec3_t vAxis;
	vec3_t vDir;

	fDot = DotProduct( wp->gunForward, wp->forward );
	if ( fabs( fDot ) < 0.9659199714660645 ) {
		CrossProduct( wp->gunForward, wp->forward, vAxis );
		VectorNormalize( vAxis );
		RotatePointAroundVector( vDir, vAxis, wp->gunForward, 15.0f );
		VectorCopy( vDir, wp->forward );
	}
}

/*
=================
Actor_Shoot
=================
*/
void Actor_Shoot( actor_t *self, float fAccuracyMod, const vec3_t vTargetPos, qboolean bAmmoLeft ) {
	gentity_t *ent;
	float fMissFrac;
	int iWeapon;
	weaponParms wp;
	sentient_t *sentient;

	fMissFrac = 0;
	ent = self->ent;
	if ( self->iLastShotTime == level.time ) {
		return;
	}
	self->iLastShotTime = level.time;

	iWeapon = BG_GetWeaponIndexForName( SL_ConvertToString( self->weaponName ) );
	wp.weapInfo = bg_weaponInfo[iWeapon];
	Actor_FillWeaponParms( self, &wp );

	if ( vTargetPos ) {
		Actor_ShootPos( self, &wp, vTargetPos );
	} else if ( !self->sentient->pEnemy ) {
		Actor_ShootNoEnemy( self, &wp );
	} else {
		sentient = self->sentient;
		Actor_BroadcastPointEvent( sentient->ent, AI_EV_NEW_ENEMY, 1 << sentient->eTeam, sentient->ent->r.currentOrigin, 0 );
		if ( Actor_CheckDefiniteHit( self, &wp, &fMissFrac, fAccuracyMod ) ) {
			Actor_HitEnemy( self, &wp );
		} else {
			Actor_MissEnemy( self, &wp, fMissFrac );
		}
	}
	Actor_ClampShot( self, &wp );

	ent->s.weapon = iWeapon;
	if ( wp.weapInfo->weaponType == WEAPTYPE_BULLET ) {
		Bullet_Fire( &wp, ent, ent, 0, wp.weapInfo->damage );
		if ( !bAmmoLeft ) {
			G_AddEvent( ent, EV_FIRE_WEAPON_LASTSHOT, 0 );
		} else {
			G_AddEvent( ent, EV_FIRE_WEAPON, 0 );
		}
	} else if ( wp.weapInfo->weaponType == WEAPTYPE_PROJECTILE ) {
		Weapon_RocketLauncher_Fire( ent, &wp, 0 );
		G_AddEvent( ent, EV_FIRE_WEAPON, 0 );
	}
}

/*
=================
Actor_Melee
=================
*/
void Actor_Melee( actor_t *self ) {
	gentity_t *ent;
	int iWeapon;
	weaponParms wp;
	vec3_t vEnemyPos;

	ent = self->ent;
	if ( self->iLastShotTime == level.time ) {
		return;
	}
	self->iLastShotTime = level.time;

	iWeapon = BG_GetWeaponIndexForName( SL_ConvertToString( self->weaponName ) );
	wp.weapInfo = bg_weaponInfo[iWeapon];
	Actor_FillWeaponParms( self, &wp );
	Actor_UpdateEyeInformation( self );
	VectorCopy( self->eyeInfo.vPos, wp.muzzleTrace );
	if ( self->sentient->pEnemy ) {
		Sentient_GetEyePosition( self->sentient->pEnemy, vEnemyPos );
		VectorSubtract( vEnemyPos, wp.muzzleTrace, wp.forward );
		VectorNormalize( wp.forward );
	}

	ent->s.weapon = iWeapon;
	Weapon_Melee( &wp, self->ent );
}

/*
=================
Sentient_GetScarinessForDistance

How dangerous self is to enemy at this distance
=================
*/
float Sentient_GetScarinessForDistance( sentient_t *self, sentient_t *enemy, float fDist ) {
	if ( self->ent->actor ) {
		return Actor_GetAccuracyFraction( self->ent->actor, enemy, fDist,
										  BG_GetInfoForWeapon( BG_GetWeaponIndexForName( SL_ConvertToString( self->ent->actor->weaponName ) ) ) )
			   * self->fScariness;
	}

	if ( fDist < ai_playerNearRange.value ) {
		return ai_playerNearAccuracy.value * 5.0f;
	}
	if ( fDist > ai_playerFarRange.value ) {
		return ai_playerFarAccuracy.value * 5.0f;
	}
	return ( ( fDist - ai_playerNearRange.value ) / ( ai_playerFarRange.value - ai_playerNearRange.value )
			 * ( ai_playerFarAccuracy.value - ai_playerNearAccuracy.value ) + ai_playerNearAccuracy.value ) * 5.0f;
}
