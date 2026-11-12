// actor_script_cmd.cpp -- the script methods of the actors

#include "g_local.h"

// teleports shorter than this skip the player visibility checks
static const float teleportNearDistSqrd = 10 * 10;
// teleports longer than this toggle EF_TELEPORT_BIT so the client snaps
static const float teleportFarDistSqrd = 128 * 128;
// mayMoveToPoint looks for the ground this far above and below the point
static const float mayMoveTraceHeight = 128;

#define FL_OBSTACLE         0x00004000  // getHitEntType / getGroundEntType call it an "obstacle"

// the state beginPrediction saves and endPrediction restores
struct actor_prediction_s {
	ai_animmode_t eAnimMode;
	ai_animmode_t eDesiredAnimMode;
	ai_animmode_t eScriptSetAnimMode;
	byte bUseGoalWeight;
	byte bDesiredUseGoalWeight;
	actor_physics_t Physics;
	ai_orient_t ScriptOrient;
	ai_orient_t CodeOrient;
	float fDesiredBodyYaw;
	vec3_t vOrigin;
	vec3_t vAngles;
	vec3_t vLookForward;
	vec3_t vLookRight;
	vec3_t vLookUp;
};

/*
===============
Actor_Get
===============
*/
static actor_t *Actor_Get( unsigned int entnum ) {
	if ( entnum >= MAX_GENTITIES || !g_entities[entnum].actor ) {
		Scr_ObjectError( "not an actor" );
		return NULL;
	}
	return g_entities[entnum].actor;
}

/*
===============
ActorCmd_StartScriptedAnim
===============
*/
static void ActorCmd_StartScriptedAnim( unsigned int entnum ) {
	Actor_Get( entnum );
	if ( Scr_GetNumParam() > 6 ) {
		Scr_Error( "too many parameters" );
	}
	ScrCmd_animscriptedInternal( entnum, qfalse );
}

/*
===============
ActorCmd_Shoot
===============
*/
static void ActorCmd_Shoot( unsigned int entnum ) {
	actor_t *actor;
	float fAccuracyMod;
	vec3_t vTargetPos;

	actor = Actor_Get( entnum );
	fAccuracyMod = 1.0f;
	if ( Scr_GetNumParam() == 1 ) {
		fAccuracyMod = Scr_GetFloat( 0 );
	}
	if ( Scr_GetNumParam() < 2 ) {
		Actor_Shoot( actor, fAccuracyMod, NULL, qtrue );
		return;
	}
	Scr_GetVector( 1, vTargetPos );
	Actor_Shoot( actor, fAccuracyMod, vTargetPos, qtrue );
}

/*
===============
ActorCmd_Melee
===============
*/
static void ActorCmd_Melee( unsigned int entnum ) {
	Actor_Melee( Actor_Get( entnum ) );
}

/*
===============
ActorCmd_InterruptPoint
===============
*/
static void ActorCmd_InterruptPoint( unsigned int entnum ) {
	Actor_InterruptPoint( Actor_Get( entnum ) );
}

/*
===============
ActorCmd_SetAimAnims

down, level and up, twice
===============
*/
static void ActorCmd_SetAimAnims( unsigned int entnum ) {
	actor_t *actor;
	XAnimTree *tree;

	actor = Actor_Get( entnum );
	tree = G_GetActorAnimTree( actor );
	actor->aimAnims[0] = Scr_GetAnim( 0, tree );
	actor->aimAnims[1] = Scr_GetAnim( 1, tree );
	actor->aimAnims[2] = Scr_GetAnim( 2, tree );
	actor->aimAnims[3] = Scr_GetAnim( 3, tree );
	actor->aimAnims[4] = Scr_GetAnim( 4, tree );
	actor->aimAnims[5] = Scr_GetAnim( 5, tree );
}

/*
===============
ActorCmd_AimAtPos

Blends the aim anims for the pitch to vPos; returns the blend time
===============
*/
static void ActorCmd_AimAtPos( unsigned int entnum ) {
	actor_t *actor;
	vec3_t vPos;
	vec3_t vTarget;
	vec3_t vEyePos;
	vec3_t vDir;
	float fDown;
	float fLevel;
	float fUp;
	float fPitch;
	XAnimTree *tree;

	actor = Actor_Get( entnum );
	fDown = 0;
	fUp = 0;
	Scr_GetVector( 0, vPos );
	VectorCopy( vPos, vTarget );
	Sentient_GetEyePosition( actor->sentient, vEyePos );
	VectorSubtract( vTarget, vEyePos, vDir );
	VectorNormalize( vDir );
	fPitch = -vDir[2];
	if ( fPitch < 0.0f ) {
		fUp = -fPitch;
		fLevel = 1.0f - fUp;
	} else {
		fDown = fPitch;
		fLevel = 1.0f - fPitch;
	}

	tree = G_GetActorAnimTree( actor );
	trap_XAnimSetCompleteGoalWeight( tree, actor->aimAnims[0], fDown, 0.1f, 1.0f, 0, 0 );
	trap_XAnimSetCompleteGoalWeight( tree, actor->aimAnims[1], fLevel, 0.1f, 1.0f, 0, 0 );
	trap_XAnimSetCompleteGoalWeight( tree, actor->aimAnims[2], fUp, 0.1f, 1.0f, 0, 0 );
	trap_XAnimSetGoalWeight( tree, actor->aimAnims[3], fDown, 0.1f, 1.0f, 0, 0 );
	trap_XAnimSetGoalWeight( tree, actor->aimAnims[4], fLevel, 0.1f, 1.0f, 0, 0 );
	trap_XAnimSetGoalWeight( tree, actor->aimAnims[5], fUp, 0.1f, 1.0f, 0, 0 );
	Scr_AddFloat( 0.1f );
}

/*
===============
ActorCmd_EnterProne
===============
*/
static void ActorCmd_EnterProne( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( ( actor->fInvProneAnimLowPitch == 0.0f && actor->fInvProneAnimHighPitch == 0.0f )
		 || !actor->animProneLow.index || !actor->animProneLevel.index || !actor->animProneHigh.index ) {
		Scr_Error( "Must call SetProneAnimNodes before calling EnterProne" );
	}
	G_ActorEnterProne( actor, (int)( Scr_GetFloat( 0 ) * 1000.0f ) );
}

/*
===============
ActorCmd_ExitProne
===============
*/
static void ActorCmd_ExitProne( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	G_ActorExitProne( actor, (int)( Scr_GetFloat( 0 ) * 1000.0f ) );
}

/*
===============
ActorCmd_SetProneAnimNodes
===============
*/
static void ActorCmd_SetProneAnimNodes( unsigned int entnum ) {
	actor_t *actor;
	XAnimTree *tree;

	actor = Actor_Get( entnum );
	tree = G_GetActorAnimTree( actor );
	actor->fInvProneAnimLowPitch = 1.0f / Scr_GetFloat( 0 );
	actor->fInvProneAnimHighPitch = 1.0f / Scr_GetFloat( 1 );
	actor->animProneLow = Scr_GetAnim( 2, tree );
	actor->animProneLevel = Scr_GetAnim( 3, tree );
	actor->animProneHigh = Scr_GetAnim( 4, tree );
	if ( actor->fInvProneAnimLowPitch >= 0.0f ) {
		Scr_Error( "Down angle (parameter 1) must be set to be less than 0." );
	}
	if ( actor->fInvProneAnimHighPitch <= 0.0f ) {
		Scr_Error( "Up angle (parameter 2) must be set to be greater than 0." );
	}
}

/*
===============
ActorCmd_UpdateProne
===============
*/
static void ActorCmd_UpdateProne( unsigned int entnum ) {
	actor_t *actor;
	XAnimTree *tree;
	scr_anim_t animProne;
	scr_anim_t animTransition;
	float fGoalWeight;
	float fGoalTime;
	float fRate;

	actor = Actor_Get( entnum );
	if ( !BG_ActorIsProne( &actor->ProneInfo, level.time ) ) {
		return;
	}

	tree = G_GetActorAnimTree( actor );
	animProne = Scr_GetAnim( 0, tree );
	animTransition = Scr_GetAnim( 1, tree );
	fGoalWeight = Scr_GetFloat( 2 );
	fGoalTime = Scr_GetFloat( 3 );
	fRate = Scr_GetFloat( 4 );
	trap_XAnimSetCompleteGoalWeight( tree, animProne, fGoalWeight, fGoalTime, fRate, 0, 0 );
	trap_XAnimSetCompleteGoalWeight( tree, animTransition, fGoalWeight, fGoalTime, fRate, 0, 0 );
	Actor_UpdateProneInformation( actor, qfalse );
}

/*
===============
ActorCmd_SetLookAtAnimNodes
===============
*/
static void ActorCmd_SetLookAtAnimNodes( unsigned int entnum ) {
	actor_t *actor;
	XAnimTree *tree;
	scr_anim_t animStraight;
	scr_anim_t animLeft;

	actor = Actor_Get( entnum );
	tree = G_GetActorAnimTree( actor );
	animStraight = Scr_GetAnim( 0, tree );
	animLeft = Scr_GetAnim( 1, tree );
	Actor_SetLookAtAnimNodes( actor, animStraight, animLeft, Scr_GetAnim( 2, tree ) );
}

/*
===============
ActorCmd_SetLookAt
===============
*/
static void ActorCmd_SetLookAt( unsigned int entnum ) {
	actor_t *actor;
	vec3_t vPosition;
	float fTurnAccel;

	fTurnAccel = 0;
	actor = Actor_Get( entnum );
	if ( !actor->bLookAtSetup ) {
		Scr_Error( "LookAt Called without setLookAtAnimNodes being called first." );
	}
	Scr_GetVector( 0, vPosition );
	if ( Scr_GetNumParam() > 1 ) {
		fTurnAccel = Scr_GetFloat( 1 );
	}
	Actor_SetLookAt( actor, vPosition, fTurnAccel );
}

/*
===============
ActorCmd_SetLookAtYawLimits
===============
*/
static void ActorCmd_SetLookAtYawLimits( unsigned int entnum ) {
	actor_t *actor;
	float fYawLimit;
	float fAnimYawLimit;

	actor = Actor_Get( entnum );
	fYawLimit = Scr_GetFloat( 1 );
	fAnimYawLimit = Scr_GetFloat( 0 );
	Actor_SetLookAtYawLimits( actor, fAnimYawLimit, fYawLimit, Scr_GetFloat( 2 ) );
}

/*
===============
ActorCmd_StopLookAt
===============
*/
static void ActorCmd_StopLookAt( unsigned int entnum ) {
	actor_t *actor;
	float fTurnAccel;

	fTurnAccel = 0;
	actor = Actor_Get( entnum );
	if ( Scr_GetNumParam() ) {
		fTurnAccel = Scr_GetFloat( 0 );
	}
	Actor_StopLookAt( actor, fTurnAccel );
}

/*
===============
ActorCmd_CanShoot

canShoot( pos [, muzzle offset] )
===============
*/
static void ActorCmd_CanShoot( unsigned int entnum ) {
	actor_t *actor;
	vec3_t vTarget;
	vec3_t vMuzzle;
	vec3_t vOffset;
	qboolean bCanShoot;

	actor = Actor_Get( entnum );
	Scr_GetVector( 0, vTarget );
	if ( !Actor_GetMuzzleInfo( actor, vMuzzle, NULL ) ) {
		Scr_Error( va( "Couldn't find %s in entity %d", "tag_flash", actor->ent->s.number ) );
	}
	if ( Scr_GetNumParam() > 1 ) {
		Scr_GetVector( 1, vOffset );
		VectorAdd( vMuzzle, vOffset, vMuzzle );
	}

	bCanShoot = Actor_CanShootFrom( actor, vTarget, vMuzzle );
	if ( ai_ShowCanshootChecks.integer ) {
		if ( bCanShoot ) {
			trap_AddDebugLine( vTarget, vMuzzle, colorGreen, 0, 30 );
		} else {
			trap_AddDebugLine( vTarget, vMuzzle, colorRed, 0, 30 );
		}
	}
	Scr_AddInt( bCanShoot );
}

/*
===============
ActorCmd_CanSee

canSee( entity [, max latency in seconds] )
===============
*/
static void ActorCmd_CanSee( unsigned int entnum ) {
	actor_t *actor;
	gentity_t *ent;
	int iMaxLatency;
	float fVisibility;

	actor = Actor_Get( entnum );
	ent = Scr_GetEntity( 0 );
	if ( !ent ) {
		fVisibility = 0;
	} else if ( ent->sentient ) {
		if ( Scr_GetNumParam() > 1 ) {
			iMaxLatency = (int)( Scr_GetFloat( 0 ) * 1000.0f );
		} else {
			iMaxLatency = actor->iDefaultSightLatency;
		}
		fVisibility = Actor_CanSeeSentient( actor, ent->sentient, iMaxLatency );
	} else {
		fVisibility = Actor_CanSeeEntity( actor, ent );
	}
	Scr_AddFloat( fVisibility );
}

/*
===============
ActorCmd_CanSeeEnemy
===============
*/
static void ActorCmd_CanSeeEnemy( unsigned int entnum ) {
	actor_t *actor;
	int iMaxLatency;
	float fVisibility;

	actor = Actor_Get( entnum );
	if ( !actor->sentient->pEnemy ) {
		fVisibility = 0;
	} else {
		if ( Scr_GetNumParam() > 0 ) {
			iMaxLatency = (int)( Scr_GetFloat( 0 ) * 1000.0f );
		} else {
			iMaxLatency = actor->iDefaultSightLatency;
		}
		fVisibility = Actor_CanSeeSentient( actor, actor->sentient->pEnemy, iMaxLatency );
	}
	Scr_AddFloat( fVisibility );
}

/*
===============
ActorCmd_CantAttackFromCover
===============
*/
static void ActorCmd_CantAttackFromCover( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( actor->eState[0] != AIS_COVER && actor->eSimulatedState[0] != AIS_COVER ) {
		G_DPrintf( "^3WARNING: cantAttackFromCover called while not doing cover behavior.  This is usually caused by a "
				   "cover script keeping the AI in the cover script through critical sections after an earlier "
				   "cantAttackFromCover call made the AI decide that cover was no longer the appropriate behavior.  "
				   "cantAttackFromCover returns 0 to script to indicate that the AI is going to be changing behaviors." );
		Scr_AddInt( 0 );
		return;
	}
	Scr_AddInt( Actor_Cover_FindNewCover( actor ) );
}

/*
===============
ActorCmd_DropWeapon

dropWeapon( weapon, "left" / "right", speed )
===============
*/
static void ActorCmd_DropWeapon( unsigned int entnum ) {
	actor_t *actor;
	const char *weaponName;
	unsigned short hand;
	float fSpeed;
	int weapon;
	const char *tagName;
	gentity_t *item;
	vec3_t vDir;

	actor = Actor_Get( entnum );
	weaponName = Scr_GetString( 0 );
	if ( !Q_stricmp( weaponName, "none" ) ) {
		return;
	}

	hand = Scr_GetConstString( 1 );
	fSpeed = Scr_GetFloat( 2 );
	weapon = BG_GetWeaponIndexForName( weaponName );
	if ( !weapon ) {
		Scr_Error( va( "unknown weapon '%s' in dropWeapon", weaponName ) );
	}

	if ( hand == scr_const.left ) {
		tagName = "tag_weapon_left";
	} else if ( hand == scr_const.right ) {
		tagName = "tag_weapon_right";
	} else {
		tagName = NULL;
	}

	item = Drop_Weapon( actor->ent, weapon, tagName );
	if ( fSpeed != 0.0f ) {
		// thrown away from the middle of the body
		vDir[0] = actor->ent->r.currentOrigin[0];
		vDir[1] = actor->ent->r.currentOrigin[1];
		vDir[2] = ( actor->ent->r.maxs[2] - actor->ent->r.mins[2] ) * 0.5f + actor->ent->r.currentOrigin[2];
		vDir[0] = item->r.currentOrigin[0] - vDir[0];
		vDir[1] = item->r.currentOrigin[1] - vDir[1];
		vDir[2] = item->r.currentOrigin[2] - vDir[2] + 2.0f;
		VectorNormalize( vDir );
		VectorScale( vDir, fSpeed, item->s.pos.trDelta );
		item->s.pos.trTime = level.time;
	} else {
		VectorClear( item->s.pos.trDelta );
		item->s.pos.trTime = level.time;
	}
}

/*
===============
EdgesCrissCross2D

Do the segments a0-a1 and b0-b1 cross
===============
*/
static qboolean EdgesCrissCross2D( const float *a0, const float *a1, const float *b0, const float *b1 ) {
	float fSide0;
	float fSide1;

	fSide0 = ( a0[0] - b0[0] ) * ( b0[1] - b1[1] ) + ( a0[1] - b0[1] ) * ( b1[0] - b0[0] );
	fSide1 = ( a1[0] - b0[0] ) * ( b0[1] - b1[1] ) + ( a1[1] - b0[1] ) * ( b1[0] - b0[0] );
	if ( fSide0 * fSide1 >= 0 ) {
		return qfalse;
	}

	fSide0 = ( b0[0] - a0[0] ) * ( a0[1] - a1[1] ) + ( b0[1] - a0[1] ) * ( a1[0] - a0[0] );
	fSide1 = ( b1[0] - a0[0] ) * ( a0[1] - a1[1] ) + ( b1[1] - a0[1] ) * ( a1[0] - a0[0] );
	if ( fSide0 * fSide1 >= 0 ) {
		return qfalse;
	}
	return qtrue;
}

/*
===============
ActorCmd_MayMoveToPoint

In the goal, not across a teammate's line of fire, and reachable
===============
*/
static void ActorCmd_MayMoveToPoint( unsigned int entnum ) {
	actor_t *actor;
	sentient_t *other;
	int iTeamFlags;
	vec3_t vPoint;
	vec3_t vTraceEnd;
	vec3_t vOtherPos;
	vec3_t vEnemyPos;

	actor = Actor_Get( entnum );
	Scr_GetVector( 0, vPoint );

	if ( !Actor_PointSatisfiesGoal( actor, vPoint, actor->sentient->fGoalRadiusSqrd ) ) {
		Scr_AddInt( 0 );
		return;
	}

	iTeamFlags = 1 << actor->sentient->eTeam;
	for ( other = Sentient_FirstSentient( iTeamFlags ); other; other = Sentient_NextSentient( other, iTeamFlags ) ) {
		if ( other == actor->sentient || !other->pEnemy ) {
			continue;
		}
		Sentient_GetOrigin( other, vOtherPos );
		Sentient_GetOrigin( other->pEnemy, vEnemyPos );
		if ( EdgesCrissCross2D( actor->ent->r.currentOrigin, vPoint, vOtherPos, vEnemyPos ) ) {
			Scr_AddInt( 0 );
			return;
		}
	}

	// room to stand at the point, and a clear walk there
	{
		vec3_t vOrigin;
		vec3_t vEnd;
		vec3_t vStart;
		trace_t trace;

		Sentient_GetOrigin( actor->sentient, vOrigin );
		vStart[0] = vPoint[0];
		vStart[1] = vPoint[1];
		vStart[2] = vPoint[2] + mayMoveTraceHeight;
		vEnd[0] = vPoint[0];
		vEnd[1] = vPoint[1];
		vEnd[2] = vPoint[2] - mayMoveTraceHeight;
		trap_Trace( &trace, vStart, NULL, NULL, vEnd, entnum, actor->Physics.iTraceMask | 0x6000 );
		if ( trace.allsolid ) {
			Scr_AddInt( 0 );
			return;
		}
		if ( !Path_PredictionTrace( vOrigin, vPoint, ENTITYNUM_NONE, entnum, actor->Physics.iTraceMask | 0x4004, vTraceEnd ) ) {
			Scr_AddInt( 0 );
			return;
		}
		Scr_AddInt( 1 );
	}
}

/*
===============
ActorCmd_Teleport

teleport( origin [, angles] ); far moves must be out of the player's sight
===============
*/
static void ActorCmd_Teleport( unsigned int entnum ) {
	actor_t *actor;
	gentity_t *ent;
	gentity_t *player;
	vec3_t vOrigin;
	vec3_t vAngles;
	float *pAngles;
	vec3_t vEyePos;
	float fDistSqrd;

	actor = Actor_Get( entnum );
	ent = actor->ent;
	pAngles = NULL;
	Scr_GetVector( 0, vOrigin );
	if ( Scr_GetNumParam() > 1 ) {
		Scr_GetVector( 1, vAngles );
		pAngles = vAngles;
	}

	if ( !level.bSpawningFromBsp ) {
		fDistSqrd = VectorDistanceSquared( vOrigin, ent->r.currentOrigin );
		if ( fDistSqrd > teleportNearDistSqrd ) {
			player = G_Find( NULL, FOFS( classname ), scr_const.player );
			Sentient_GetEyePosition( player->sentient, vEyePos );
			if ( PointCouldSeeSpawn( vEyePos, vOrigin, player->s.number, entnum ) ) {
				Com_DPrintf( "Teleport failed because player could see goal pos.\n" );
				Scr_AddInt( 0 );
				return;
			}
			if ( PointCouldSeeSpawn( vEyePos, ent->r.currentOrigin, player->s.number, entnum ) ) {
				Com_DPrintf( "Teleport failed because player could see actor.\n" );
				Scr_AddInt( 0 );
				return;
			}
			if ( fDistSqrd > teleportFarDistSqrd ) {
				ent->s.eFlags ^= EF_TELEPORT_BIT;
			}
		} else {
			if ( Actor_HasPath( actor ) && actor->Path.iPathEndTime ) {
				Com_DPrintf( "Teleport failed because actor in mid-stopping.\n" );
				Scr_AddInt( 0 );
				return;
			}
		}
	}

	VectorCopy( vOrigin, ent->s.pos.trBase );
	ent->s.pos.trType = TR_STATIONARY;
	ent->s.pos.trTime = 0;
	ent->s.pos.trDuration = 0;
	VectorClear( ent->s.pos.trDelta );
	VectorCopy( vOrigin, ent->r.currentOrigin );
	VectorClear( actor->Physics.vVelocity );
	VectorClear( actor->Physics.vWishDelta );

	if ( pAngles ) {
		VectorCopy( pAngles, ent->s.apos.trBase );
		ent->s.apos.trType = TR_STATIONARY;
		ent->s.apos.trTime = 0;
		ent->s.apos.trDuration = 0;
		VectorClear( ent->s.apos.trDelta );
		VectorCopy( pAngles, ent->r.currentAngles );
		Actor_SetDesiredAngles( &actor->CodeOrient, ent->r.currentAngles[0], ent->r.currentAngles[1] );
		Actor_SetLookAngles( actor, ent->r.currentAngles[0], ent->r.currentAngles[1] );
	}

	Actor_ClearPath( actor );
	if ( actor->eAnimMode == AI_ANIM_MOVE_CODE ) {
		actor->eAnimMode = AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS;
	}
	Sentient_InvalidateNearestNode( actor->sentient );
	Scr_AddInt( 1 );
}

/*
===============
ActorCmd_EnterCriticalSection
===============
*/
static void ActorCmd_EnterCriticalSection( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( ai_NoCriticalSections.integer > 0 ) {
		return;
	}

	if ( Actor_IsStateOnStack( actor, AIS_CRITICAL_SECTION ) ) {
		Scr_Error( va( "enterCriticalSection: AI %i is already in the critical section '%s'\n", entnum,
					   SL_ConvertToString( actor->criticalSectionName ) ) );
	}

	Actor_PushState( actor, AIS_CRITICAL_SECTION );
	if ( Scr_GetNumParam() > 0 ) {
		Scr_SetString( &actor->criticalSectionName, Scr_GetConstString( 0 ) );
	} else {
		Scr_SetString( &actor->criticalSectionName, actor->pAnimScriptFunc->name );
	}
}

/*
===============
ActorCmd_LeaveCriticalSection
===============
*/
static void ActorCmd_LeaveCriticalSection( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( ai_NoCriticalSections.integer > 0 ) {
		return;
	}

	if ( actor->eSimulatedState[actor->simulatedStateLevel] == AIS_CRITICAL_SECTION ) {
		Actor_PopState( actor );
	} else {
		G_DPrintf( "leaveCriticalSection called for actor %i while not in a critical section\n", entnum );
	}
}

/*
===============
ActorCmd_IsInCriticalSection
===============
*/
static void ActorCmd_IsInCriticalSection( unsigned int entnum ) {
	Scr_AddInt( Actor_IsStateOnStack( Actor_Get( entnum ), AIS_CRITICAL_SECTION ) );
}

/*
===============
ActorCmd_ApproxPathDist
===============
*/
static void ActorCmd_ApproxPathDist( unsigned int entnum ) {
	Scr_AddFloat( Path_ApproxDist( &Actor_Get( entnum )->Path ) );
}

/*
===============
ActorCmd_IsPathDirect
===============
*/
static void ActorCmd_IsPathDirect( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( Path_Exists( &actor->Path ) ) {
		Scr_AddInt( Path_CompleteLookahead( &actor->Path ) );
	} else {
		Scr_AddInt( 0 );
	}
}

/*
===============
ActorCmd_AllowedStances
===============
*/
static void ActorCmd_AllowedStances( unsigned int entnum ) {
	actor_t *actor;
	int numParam;
	int i;
	unsigned short stance;

	actor = Actor_Get( entnum );
	numParam = Scr_GetNumParam();
	if ( numParam < 1 ) {
		Scr_Error( "no stances given in allowedStances()\n" );
	}

	actor->eAllowedStances = 0;
	for ( i = 0; i < numParam; i++ ) {
		stance = Scr_GetConstString( i );
		if ( stance == scr_const.stand ) {
			actor->eAllowedStances |= STANCE_STAND;
		} else if ( stance == scr_const.crouch ) {
			actor->eAllowedStances |= STANCE_CROUCH;
		} else if ( stance == scr_const.prone ) {
			actor->eAllowedStances |= STANCE_PRONE;
		} else {
			Scr_Error( va( "invalid stance '%s' in allowedStances()\n", SL_ConvertToString( stance ) ) );
		}
	}

	if ( !actor->eAllowedStances ) {
		actor->eAllowedStances = STANCE_ANY;
		Scr_Error( "no allowed stances given" );
	}
}

/*
===============
ActorCmd_IsStanceAllowed

The path's or the claimed node's stances, if any of them is allowed
===============
*/
static void ActorCmd_IsStanceAllowed( unsigned int entnum ) {
	actor_t *actor;
	unsigned short stanceString;
	int stance;
	int stances;
	int allowed;
	pathnode_t *node;
	vec3_t vDelta;

	actor = Actor_Get( entnum );
	stanceString = Scr_GetConstString( 0 );
	stance = 0;
	if ( stanceString == scr_const.stand ) {
		stance = STANCE_STAND;
	} else if ( stanceString == scr_const.crouch ) {
		stance = STANCE_CROUCH;
	} else if ( stanceString == scr_const.prone ) {
		stance = STANCE_PRONE;
	} else {
		Scr_Error( va( "invalid stance '%s' in isStanceAllowed()\n", SL_ConvertToString( stanceString ) ) );
	}

	stances = STANCE_ANY;
	if ( Actor_HasPath( actor ) ) {
		stances = Path_AllowedStancesForPath( &actor->Path );
	} else {
		node = actor->sentient->pClaimedNode;
		if ( node ) {
			VectorSubtract( node->vOrigin, actor->ent->r.currentOrigin, vDelta );
			if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < 2 * 2 && vDelta[2] * vDelta[2] > 80 * 80 ) {
				stances = Path_AllowedStancesForNode( node );
			}
		}
	}

	allowed = stances & actor->eAllowedStances;
	if ( !allowed ) {
		allowed = actor->eAllowedStances;
	}
	if ( allowed & stance ) {
		Scr_AddInt( 1 );
		return;
	}
	Scr_AddInt( 0 );
}

/*
===============
ActorCmd_Reacquire
===============
*/
static void ActorCmd_Reacquire( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( actor->eState[0] == AIS_EXPOSED && actor->eSubState == 200 ) {
		Actor_Exposed_StartReacquire( actor, qtrue );
	}
}

/*
===============
ActorCmd_IsSuppressed
===============
*/
static void ActorCmd_IsSuppressed( unsigned int entnum ) {
	Scr_AddInt( Actor_IsSuppressed( Actor_Get( entnum ) ) );
}

/*
===============
ActorCmd_CheckGrenadeThrow

checkGrenadeThrow( hand offset, method ); returns the toss velocity
===============
*/
static void ActorCmd_CheckGrenadeThrow( unsigned int entnum ) {
	actor_t *actor;
	unsigned short method;
	vec3_t vOffset;
	vec3_t vOrigin;
	qboolean bValid;

	actor = Actor_Get( entnum );
	Scr_GetVector( 0, vOffset );
	method = Scr_GetConstString( 1 );
	if ( !actor->sentient->pEnemy || actor->iGrenadeAmmo <= 0 ) {
		return;
	}

	VectorCopy( actor->ent->r.currentOrigin, vOrigin );
	bValid = Actor_Grenade_CheckToss( actor, vOrigin, vOffset, method, actor->vGrenadeTossPos, actor->vGrenadeTossVel,
									  qfalse );
	actor->bGrenadeTossValid = bValid;
	if ( bValid ) {
		Scr_SetString( &actor->GrenadeTossMethod, method );
		VectorCopy( vOffset, actor->vGrenadeTossOffset );
		Scr_AddVector( actor->vGrenadeTossVel );
	}
}

/*
===============
ActorCmd_ThrowGrenade
===============
*/
static void ActorCmd_ThrowGrenade( unsigned int entnum ) {
	actor_t *actor;
	vec3_t vStart;
	vec3_t vVelocity;

	actor = Actor_Get( entnum );
	if ( actor->ent->health <= 0 ) {
		actor->bGrenadeTossValid = qfalse;
		Scr_SetString( &actor->GrenadeTossMethod, 0 );
		return;
	}

	if ( !actor->pGrenade && !actor->bGrenadeTossValid ) {
		Scr_ErrorWithDialogMessage(
			"cannot call 'throwGrenade' before calling 'checkGrenadeThrow' except in grenade return scripts", "" );
	}

	if ( !Actor_Grenade_CheckToss( actor, actor->ent->r.currentOrigin, actor->vGrenadeTossOffset,
								   actor->GrenadeTossMethod, vStart, vVelocity, qtrue ) ) {
		VectorCopy( actor->vGrenadeTossPos, vStart );
		VectorCopy( actor->vGrenadeTossVel, vVelocity );
	}

	if ( actor->pGrenade ) {
		// a grenade thrown back
		Actor_Grenade_Detach( actor );
		VectorCopy( vStart, actor->pGrenade->s.pos.trBase );
		VectorCopy( vStart, actor->pGrenade->r.currentOrigin );
		VectorCopy( vVelocity, actor->pGrenade->s.pos.trDelta );
		actor->pGrenade->parent = actor->ent;
		actor->pGrenade->r.ownerNum = actor->ent->s.number;
		trap_LinkEntity( actor->pGrenade );
	} else {
		fire_grenade( actor->ent, vStart, vVelocity, actor->iGrenadeWeaponIndex, 5000 );
		if ( actor->iGrenadeAmmo > 0 ) {
			actor->iGrenadeAmmo--;
		}
	}

	actor->bGrenadeTossValid = qfalse;
	Scr_SetString( &actor->GrenadeTossMethod, 0 );
}

/*
===============
ActorCmd_PickUpGrenade
===============
*/
static void ActorCmd_PickUpGrenade( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( actor->pGrenade ) {
		Actor_Grenade_Attach( actor );
	}
}

/*
===============
ActorCmd_UseTurret
===============
*/
static void ActorCmd_UseTurret( unsigned int entnum ) {
	actor_t *actor;
	gentity_t *pTurret;

	actor = Actor_Get( entnum );
	pTurret = Scr_GetEntity( 0 );
	if ( !pTurret->pTurretInfo ) {
		Scr_ParamError( 0, "can only use a turret" );
	}
	Scr_AddBool( Actor_UseTurret( actor, pTurret ) );
}

/*
===============
ActorCmd_StopUseTurret
===============
*/
static void ActorCmd_StopUseTurret( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( actor->pTurret && &g_entities[actor->pTurret->r.ownerNum] == actor->ent ) {
		Actor_DetachTurret( actor );
	}
	actor->pTurret = NULL;
}

/*
===============
ActorCmd_CanUseTurret
===============
*/
static void ActorCmd_CanUseTurret( unsigned int entnum ) {
	actor_t *actor;
	gentity_t *pTurret;

	actor = Actor_Get( entnum );
	pTurret = Scr_GetEntity( 0 );
	if ( !pTurret->pTurretInfo ) {
		Scr_ParamError( 0, "can only use a turret" );
	}
	Scr_AddBool( turret_canuse( actor, pTurret ) );
}

/*
===============
ActorCmd_TraverseMode
===============
*/
static void ActorCmd_TraverseMode( unsigned int entnum ) {
	actor_t *actor;
	unsigned short mode;

	actor = Actor_Get( entnum );
	mode = Scr_GetConstString( 0 );
	if ( mode == scr_const.gravity ) {
		actor->eTraverseMode = AI_TRAVERSE_GRAVITY;
	} else if ( mode == scr_const.nogravity ) {
		actor->eTraverseMode = AI_TRAVERSE_NOGRAVITY;
	} else if ( mode == scr_const.noclip ) {
		actor->eTraverseMode = AI_TRAVERSE_NOCLIP;
	} else {
		Scr_Error( "traverseMode must be 'gravity', 'nogravity', or 'noclip'\n" );
	}
}

/*
===============
ActorCmd_AnimMode
===============
*/
static void ActorCmd_AnimMode( unsigned int entnum ) {
	actor_t *actor;
	unsigned short mode;

	actor = Actor_Get( entnum );
	mode = Scr_GetConstString( 0 );
	if ( mode == scr_const.nophysics ) {
		actor->eScriptSetAnimMode = AI_ANIM_NOPHYSICS;
		actor->ent->flags |= FL_NO_AI_PHYSICS;
		return;
	}

	actor->ent->flags &= ~FL_NO_AI_PHYSICS;
	if ( mode == scr_const.gravity ) {
		actor->eScriptSetAnimMode = AI_ANIM_USE_BOTH_DELTAS;
	} else if ( mode == scr_const.nogravity ) {
		actor->eScriptSetAnimMode = AI_ANIM_USE_BOTH_DELTAS_NOGRAVITY;
	} else if ( mode == scr_const.angle_deltas ) {
		actor->eScriptSetAnimMode = AI_ANIM_USE_ANGLE_DELTAS;
	} else if ( mode == scr_const.none ) {
		actor->eScriptSetAnimMode = AI_ANIM_UNKNOWN;
	} else {
		Scr_Error( "animMode must be 'gravity', 'nogravity', 'nophysics', 'none'\n" );
	}
}

/*
===============
ActorCmd_OrientMode
===============
*/
static void ActorCmd_OrientMode( unsigned int entnum ) {
	actor_t *actor;
	unsigned short mode;

	actor = Actor_Get( entnum );
	mode = Scr_GetConstString( 0 );
	actor->ScriptOrient.fYawOffset = 0;
	if ( mode == scr_const.face_angle ) {
		actor->ScriptOrient.eMode = AI_ORIENT_DONT_CHANGE;
		Actor_SetDesiredAngles( &actor->ScriptOrient, 0, Scr_GetFloat( 1 ) );
	} else if ( mode == scr_const.face_current ) {
		actor->ScriptOrient.eMode = AI_ORIENT_DONT_CHANGE;
		actor->ScriptOrient.fDesiredBodyYaw = actor->fDesiredBodyYaw;
	} else if ( mode == scr_const.face_direction ) {
		vec3_t vDir;
		vec3_t vAngles;

		actor->ScriptOrient.eMode = AI_ORIENT_DONT_CHANGE;
		Scr_GetVector( 1, vDir );
		vectoangles( vDir, vAngles );
		Actor_SetDesiredAngles( &actor->ScriptOrient, vAngles[0], vAngles[1] );
	} else if ( mode == scr_const.face_enemy ) {
		actor->ScriptOrient.eMode = AI_ORIENT_TO_ENEMY;
	} else if ( mode == scr_const.face_enemy_or_motion ) {
		actor->ScriptOrient.eMode = AI_ORIENT_TO_ENEMY_OR_MOTION;
	} else if ( mode == scr_const.face_enemy_with_offset ) {
		actor->ScriptOrient.eMode = AI_ORIENT_TO_ENEMY;
		actor->ScriptOrient.fYawOffset = Scr_GetFloat( 1 );
	} else if ( mode == scr_const.face_goal ) {
		actor->ScriptOrient.eMode = AI_ORIENT_TO_GOAL;
	} else if ( mode == scr_const.face_motion ) {
		actor->ScriptOrient.eMode = AI_ORIENT_TO_MOTION;
	} else if ( mode == scr_const.face_point ) {
		vec3_t vPoint;
		vec3_t vDelta;

		actor->ScriptOrient.eMode = AI_ORIENT_DONT_CHANGE;
		Scr_GetVector( 1, vPoint );
		VectorSubtract( vPoint, actor->ent->r.currentOrigin, vDelta );
		Actor_FaceVector( &actor->ScriptOrient, vDelta, 0 );
	} else if ( mode == scr_const.face_default ) {
		actor->ScriptOrient.eMode = AI_ORIENT_INVALID;
	} else {
		Scr_Error( "orientMode must be 'face angle', 'face current', 'face direction', 'face enemy', 'face enemy or "
				   "motion', 'face enemy with offset', 'face goal', 'face motion', 'face point', or 'face default'\n"
				   "'face direction' and 'face point' take a second argument that is a vector giving the way to face\n"
				   "'face angle' and 'face enemy with offset' take a second argument that is a yaw angle\n" );
	}
}

/*
===============
ActorCmd_GetMotionAngle

The direction of motion relative to the facing
===============
*/
static void ActorCmd_GetMotionAngle( unsigned int entnum ) {
	actor_t *actor;
	float vDir[2];
	float fYaw;
	float fAngle;

	actor = Actor_Get( entnum );
	if ( Actor_HasPath( actor ) ) {
		Path_GetMovementDir2D( &actor->Path, vDir );
		fYaw = vectoyaw( vDir );
		fAngle = AngleSubtract( fYaw, actor->ent->r.currentAngles[1] );
	} else if ( DotProduct( actor->Physics.vVelocity, actor->Physics.vVelocity ) > 1.0f ) {
		fYaw = vectoyaw( actor->Physics.vVelocity );
		fAngle = AngleSubtract( fYaw, actor->ent->r.currentAngles[1] );
	} else {
		fAngle = 0;
	}
	Scr_AddFloat( fAngle );
}

/*
===============
ActorCmd_SetTurretAnim
===============
*/
static void ActorCmd_SetTurretAnim( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	actor->turretAnim = Scr_GetAnim( 0, G_GetActorAnimTree( actor ) );
}

/*
===============
ActorCmd_GetTurret
===============
*/
static void ActorCmd_GetTurret( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( actor->pTurret && &g_entities[actor->pTurret->r.ownerNum] == actor->ent ) {
		Scr_AddEntity( actor->pTurret );
	}
}

/*
===============
ActorCmd_BeginPrediction

Saves what a predicted move changes
===============
*/
static void ActorCmd_BeginPrediction( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( level.iPredictionCount ) {
		Scr_Error( "beginPrediction already called" );
	}
	level.iPredictionCount++;

	trap_XAnimCloneAnimTree( G_GetActorAnimTree( actor ), g_scr_data.predictionTree );
	g_scr_data.predictionSave->eAnimMode = actor->eAnimMode;
	g_scr_data.predictionSave->eDesiredAnimMode = actor->eDesiredAnimMode;
	g_scr_data.predictionSave->eScriptSetAnimMode = actor->eScriptSetAnimMode;
	g_scr_data.predictionSave->bUseGoalWeight = actor->bUseGoalWeight;
	g_scr_data.predictionSave->bDesiredUseGoalWeight = actor->bDesiredUseGoalWeight;
	g_scr_data.predictionSave->Physics = actor->Physics;
	g_scr_data.predictionSave->ScriptOrient = actor->ScriptOrient;
	g_scr_data.predictionSave->CodeOrient = actor->CodeOrient;
	g_scr_data.predictionSave->fDesiredBodyYaw = actor->fDesiredBodyYaw;
	VectorCopy( actor->ent->r.currentOrigin, g_scr_data.predictionSave->vOrigin );
	VectorCopy( actor->ent->r.currentAngles, g_scr_data.predictionSave->vAngles );
	VectorCopy( actor->vLookForward, g_scr_data.predictionSave->vLookForward );
	VectorCopy( actor->vLookRight, g_scr_data.predictionSave->vLookRight );
	VectorCopy( actor->vLookUp, g_scr_data.predictionSave->vLookUp );
}

/*
===============
ActorCmd_EndPrediction
===============
*/
static void ActorCmd_EndPrediction( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( --level.iPredictionCount ) {
		Scr_Error( "endPrediction already called" );
	}

	trap_XAnimCloneAnimTree( g_scr_data.predictionTree, G_GetActorAnimTree( actor ) );
	trap_XAnimClearTree( g_scr_data.predictionTree );
	actor->eAnimMode = g_scr_data.predictionSave->eAnimMode;
	actor->eDesiredAnimMode = g_scr_data.predictionSave->eDesiredAnimMode;
	actor->eScriptSetAnimMode = g_scr_data.predictionSave->eScriptSetAnimMode;
	actor->bUseGoalWeight = g_scr_data.predictionSave->bUseGoalWeight;
	actor->bDesiredUseGoalWeight = g_scr_data.predictionSave->bDesiredUseGoalWeight;
	actor->Physics = g_scr_data.predictionSave->Physics;
	actor->ScriptOrient = g_scr_data.predictionSave->ScriptOrient;
	actor->CodeOrient = g_scr_data.predictionSave->CodeOrient;
	actor->fDesiredBodyYaw = g_scr_data.predictionSave->fDesiredBodyYaw;
	VectorCopy( g_scr_data.predictionSave->vOrigin, actor->ent->r.currentOrigin );
	VectorCopy( g_scr_data.predictionSave->vAngles, actor->ent->r.currentAngles );
	VectorCopy( g_scr_data.predictionSave->vLookForward, actor->vLookForward );
	VectorCopy( g_scr_data.predictionSave->vLookRight, actor->vLookRight );
	VectorCopy( g_scr_data.predictionSave->vLookUp, actor->vLookUp );
}

/*
===============
ActorCmd_LerpPosition

lerpPosition( origin, angles ) for an actor in "nophysics" anim mode
===============
*/
static void ActorCmd_LerpPosition( unsigned int entnum ) {
	actor_t *actor;
	gentity_t *ent;
	vec3_t vOrigin;
	vec3_t vAngles;

	actor = Actor_Get( entnum );
	if ( actor->eScriptSetAnimMode != AI_ANIM_NOPHYSICS ) {
		Scr_Error( "cannot lerp position if animMode is not 'nophysics'" );
	}

	ent = actor->ent;
	Scr_GetVector( 0, vOrigin );
	Scr_GetVector( 1, vAngles );
	VectorCopy( vAngles, ent->r.currentAngles );
	Actor_SetDesiredAngles( &actor->CodeOrient, ent->r.currentAngles[0], ent->r.currentAngles[1] );
	VectorSubtract( vOrigin, ent->r.currentOrigin, actor->Physics.vVelocity );
	VectorClear( actor->Physics.vWishDelta );
	VectorScale( actor->Physics.vVelocity, 20.0f, actor->Physics.vVelocity );
	VectorCopy( vOrigin, ent->r.currentOrigin );
	actor->Physics.groundEntNum = ENTITYNUM_NONE;
}

/*
===============
ActorCmd_PredictOriginAndAngles
===============
*/
static void ActorCmd_PredictOriginAndAngles( unsigned int entnum ) {
	actor_t *actor;
	gentity_t *ent;

	actor = Actor_Get( entnum );
	if ( actor->ent->tagInfo ) {
		Scr_Error( "cannot predict when linked to an entity" );
	}
	if ( actor->eScriptSetAnimMode == AI_ANIM_NOPHYSICS ) {
		Scr_Error( "cannot predict when using no physics" );
	}

	if ( actor->eScriptSetAnimMode ) {
		actor->eAnimMode = actor->eScriptSetAnimMode;
	} else {
		actor->eAnimMode = AI_ANIM_USE_BOTH_DELTAS;
	}
	ent = actor->ent;
	actor->bUseGoalWeight = qtrue;
	Actor_UpdateAnglesAndDelta( actor );
	Actor_DoMove( actor );
	trap_DObjInitServerTime( ent, 0.05f );
}

/*
===============
ActorCmd_PredictAnim
===============
*/
static void ActorCmd_PredictAnim( unsigned int entnum ) {
	gentity_t *ent;

	ent = Actor_Get( entnum )->ent;
	Scr_AddInt( trap_DObjUpdateServerTime( ent, 0.05f, Scr_GetInt( 0 ) ) );
}

/*
===============
Actor_GetEntType
===============
*/
static void Actor_GetEntType( int entnum ) {
	unsigned short type;

	if ( entnum == ENTITYNUM_NONE ) {
		Scr_AddConstString( scr_const.none );
		return;
	}
	type = ( level.gentities[entnum].flags & FL_OBSTACLE ) ? scr_const.obstacle : scr_const.world;
	Scr_AddConstString( type );
}

/*
===============
ActorCmd_GetHitEntType
===============
*/
static void ActorCmd_GetHitEntType( unsigned int entnum ) {
	Actor_GetEntType( Actor_Get( entnum )->Physics.iHitEntnum );
}

/*
===============
ActorCmd_GetHitYaw
===============
*/
static void ActorCmd_GetHitYaw( unsigned int entnum ) {
	actor_t *actor;
	vec3_t vDir;

	actor = Actor_Get( entnum );
	if ( actor->Physics.iHitEntnum == ENTITYNUM_NONE ) {
		Scr_Error( "nothing was hit" );
	}
	vDir[0] = -actor->Physics.vHitNormal[0];
	vDir[1] = -actor->Physics.vHitNormal[1];
	vDir[2] = 0;
	Scr_AddFloat( vectoyaw( vDir ) );
}

/*
===============
ActorCmd_GetGroundEntType
===============
*/
static void ActorCmd_GetGroundEntType( unsigned int entnum ) {
	Actor_GetEntType( (unsigned short)Actor_Get( entnum )->Physics.groundEntNum );
}

/*
===============
ActorCmd_IsDeflected
===============
*/
static void ActorCmd_IsDeflected( unsigned int entnum ) {
	Scr_AddInt( Actor_Get( entnum )->Physics.bStuck );
}

/*
===============
ActorCmd_trackScriptState
===============
*/
static void ActorCmd_trackScriptState( unsigned int entnum ) {
	actor_t *actor;
	const char *msg;

	actor = Actor_Get( entnum );
	if ( Scr_GetNumParam() != 2 ) {
		Scr_Error( "trackScriptState newStateName, reasonForTransition" );
	}

	Scr_SetString( &actor->lastScriptState, actor->scriptState );
	Scr_SetString( &actor->scriptState, Scr_GetConstString( 0 ) );
	Scr_SetString( &actor->stateChangeReason, Scr_GetConstString( 1 ) );
	if ( actor->scriptState == actor->lastScriptState ) {
		msg = va( "trackScriptState should only be called on script state transitions.  Called for state %s from state %s.",
				  SL_ConvertToString( actor->scriptState ), SL_ConvertToString( actor->lastScriptState ) );
		Scr_ErrorWithDialogMessage( msg, "" );
	}
}

/*
===============
ActorCmd_DumpHistory
===============
*/
static void ActorCmd_DumpHistory( unsigned int entnum ) {
	Actor_Get( entnum );
}

/*
===============
ScrCmd_animcustom

animcustom( function ): the actor runs the function as its animscript
===============
*/
static void ScrCmd_animcustom( unsigned int entnum ) {
	actor_t *actor;
	int func;

	actor = Actor_Get( entnum );
	func = ( (int ( * )( unsigned int ))Scr_GetFunc )( 0 );
	if ( Actor_PushState( actor, AIS_CUSTOMANIM ) ) {
		actor->AnimScriptSpecific.func = func;
		Scr_SetString( &actor->AnimScriptSpecific.name, scr_const.custom );
	}
}

/*
===============
ScrCmd_CanAttackEnemyNode
===============
*/
static void ScrCmd_CanAttackEnemyNode( unsigned int entnum ) {
	actor_t *actor;
	pathnode_t *pNode;
	pathnode_t *pEnemyNode;

	actor = Actor_Get( entnum );
	if ( !actor->sentient->pEnemy ) {
		Scr_AddInt( 0 );
		return;
	}

	pNode = Sentient_NearestNode( actor->sentient, NULL, NULL, 0 );
	pEnemyNode = Sentient_NearestNode( actor->sentient->pEnemy, NULL, NULL, 0 );
	if ( pNode && pEnemyNode ) {
		if ( pNode == pEnemyNode
			 || Path_NodeNumsVisible( Path_ConvertNodeToIndex( pNode ), Path_ConvertNodeToIndex( pEnemyNode ) ) ) {
			Scr_AddInt( 1 );
			return;
		}
	}
	Scr_AddInt( 0 );
}

/*
===============
ScrCmd_GetStandingNode
===============
*/
static void ScrCmd_GetStandingNode( unsigned int entnum ) {
	actor_t *actor;
	pathnode_t *node;

	actor = Actor_Get( entnum );
	node = Sentient_NearestNode( actor->sentient, NULL, NULL, 0 );
	if ( node ) {
		actor->pStandingNode = node;
		Scr_AddPathnode( node );
	} else {
		actor->pStandingNode = NULL;
		Scr_AddUndefined();
	}
}

/*
===============
ScrCmd_GetNegotiationEndPos
===============
*/
static void ScrCmd_GetNegotiationEndPos( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( !Actor_HasPath( actor ) ) {
		Scr_AddVector( actor->ent->r.currentOrigin );
		return;
	}
	if ( !actor->Path.wNegotiationStartNode ) {
		Scr_AddVector( actor->ent->r.currentOrigin );
		return;
	}
	Scr_AddVector( g_path.nodes[actor->Path.pts[actor->Path.wNegotiationStartNode - 1].iNodeNum].vOrigin );
}

/*
===============
ActorCmd_CheckProne

checkProne( origin, yaw, skip the initial trace )
===============
*/
static void ActorCmd_CheckProne( unsigned int entnum ) {
	vec3_t vOrigin;
	float fYaw;
	qboolean bSkipInitialTrace;

	Actor_Get( entnum );
	Scr_GetVector( 0, vOrigin );
	fYaw = Scr_GetFloat( 1 );
	bSkipInitialTrace = Scr_GetBool( 2 );
	Scr_AddBool( BG_CheckProneValid( entnum, vOrigin, actorMaxs[0], 24.0f, fYaw, NULL, NULL, NULL,
									 bSkipInitialTrace, qtrue, NULL, trap_TraceCapsule, trap_Trace, qtrue ) );
}

/*
===============
ActorCmd_PushPlayer

pushPlayer( on ): whether the actor walks through the player
===============
*/
static void ActorCmd_PushPlayer( unsigned int entnum ) {
	actor_t *actor;

	actor = Actor_Get( entnum );
	if ( Scr_GetBool( 0 ) ) {
		actor->Physics.iTraceMask &= ~CONTENTS_BODY;
	} else {
		actor->Physics.iTraceMask |= CONTENTS_BODY;
	}
}

static const BuiltinMethodDef actorMethods[] = {
	{ "startscriptedanim",      ActorCmd_StartScriptedAnim },
	{ "shoot",                  ActorCmd_Shoot },
	{ "melee",                  ActorCmd_Melee },
	{ "interruptpoint",         ActorCmd_InterruptPoint },
	{ "setaimanims",            ActorCmd_SetAimAnims },
	{ "aimatpos",               ActorCmd_AimAtPos },
	{ "enterprone",             ActorCmd_EnterProne },
	{ "exitprone",              ActorCmd_ExitProne },
	{ "setproneanimnodes",      ActorCmd_SetProneAnimNodes },
	{ "updateprone",            ActorCmd_UpdateProne },
	{ "setlookatanimnodes",     ActorCmd_SetLookAtAnimNodes },
	{ "setlookat",              ActorCmd_SetLookAt },
	{ "setlookatyawlimits",     ActorCmd_SetLookAtYawLimits },
	{ "stoplookat",             ActorCmd_StopLookAt },
	{ "canshoot",               ActorCmd_CanShoot },
	{ "cansee",                 ActorCmd_CanSee },
	{ "canseeenemy",            ActorCmd_CanSeeEnemy },
	{ "cantattackfromcover",    ActorCmd_CantAttackFromCover },
	{ "dropweapon",             ActorCmd_DropWeapon },
	{ "maymovetopoint",         ActorCmd_MayMoveToPoint },
	{ "teleport",               ActorCmd_Teleport },
	{ "entercriticalsection",   ActorCmd_EnterCriticalSection },
	{ "leavecriticalsection",   ActorCmd_LeaveCriticalSection },
	{ "isincriticalsection",    ActorCmd_IsInCriticalSection },
	{ "approxpathdist",         ActorCmd_ApproxPathDist },
	{ "ispathdirect",           ActorCmd_IsPathDirect },
	{ "allowedstances",         ActorCmd_AllowedStances },
	{ "isstanceallowed",        ActorCmd_IsStanceAllowed },
	{ "reacquire",              ActorCmd_Reacquire },
	{ "issuppressed",           ActorCmd_IsSuppressed },
	{ "checkgrenadethrow",      ActorCmd_CheckGrenadeThrow },
	{ "throwgrenade",           ActorCmd_ThrowGrenade },
	{ "pickupgrenade",          ActorCmd_PickUpGrenade },
	{ "useturret",              ActorCmd_UseTurret },
	{ "stopuseturret",          ActorCmd_StopUseTurret },
	{ "canuseturret",           ActorCmd_CanUseTurret },
	{ "traversemode",           ActorCmd_TraverseMode },
	{ "animmode",               ActorCmd_AnimMode },
	{ "orientmode",             ActorCmd_OrientMode },
	{ "getmotionangle",         ActorCmd_GetMotionAngle },
	{ "setturretanim",          ActorCmd_SetTurretAnim },
	{ "getturret",              ActorCmd_GetTurret },
	{ "beginprediction",        ActorCmd_BeginPrediction },
	{ "endprediction",          ActorCmd_EndPrediction },
	{ "lerpposition",           ActorCmd_LerpPosition },
	{ "predictoriginandangles", ActorCmd_PredictOriginAndAngles },
	{ "predictanim",            ActorCmd_PredictAnim },
	{ "gethitenttype",          ActorCmd_GetHitEntType },
	{ "gethityaw",              ActorCmd_GetHitYaw },
	{ "getgroundenttype",       ActorCmd_GetGroundEntType },
	{ "isdeflected",            ActorCmd_IsDeflected },
	{ "trackscriptstate",       ActorCmd_trackScriptState },
	{ "dumphistory",            ActorCmd_DumpHistory },
	{ "animcustom",             ScrCmd_animcustom },
	{ "canattackenemynode",     ScrCmd_CanAttackEnemyNode },
	{ "getstandingnode",        ScrCmd_GetStandingNode },
	{ "getnegotiationendpos",   ScrCmd_GetNegotiationEndPos },
	{ "checkprone",             ActorCmd_CheckProne },
	{ "pushplayer",             ActorCmd_PushPlayer }
};

/*
===============
Actor_GetMethod
===============
*/
BuiltinMethod Actor_GetMethod( const char **pName ) {
	int i;

	for ( i = 0; i < sizeof( actorMethods ) / sizeof( actorMethods[0] ); i++ ) {
		if ( !strcmp( *pName, actorMethods[i].actionString ) ) {
			*pName = actorMethods[i].actionString;
			return actorMethods[i].actionFunc;
		}
	}

	return NULL;
}

/*
===============
PositiveOrZero
===============
*/
int PositiveOrZero( int x ) {
	return x & ~( x >> 31 );
}
