// actor_exposed.cpp -- AIS_EXPOSED: the actor fights in the open; when it
// loses sight of its enemy it steps aside, tries a reacquire node and paths
// toward the enemy until it can shoot again

#include "g_local.h"

#define COVER_NODE_TYPES    ( ( 1 << NODE_COVER_STAND ) | ( 1 << NODE_COVER_CROUCH ) | ( 1 << NODE_COVER_PRONE ) \
							| ( 1 << NODE_COVER_RIGHT ) | ( 1 << NODE_COVER_LEFT ) | ( 1 << NODE_COVER_WIDE_RIGHT ) \
							| ( 1 << NODE_COVER_WIDE_LEFT ) | ( 1 << NODE_CONCEALMENT_STAND ) \
							| ( 1 << NODE_CONCEALMENT_CROUCH ) | ( 1 << NODE_CONCEALMENT_PRONE ) | ( 1 << NODE_STACK ) )

// how far the reacquire sidesteps go
static const struct {
	float fSmall;
	float fLarge;
	float fLarger;
} reacquireStepDist = { 32, 64, 96 };

/*
=================
Actor_Exposed_StartReacquire

The enemy is out of sight: start looking for it
=================
*/
void Actor_Exposed_StartReacquire( actor_t *self, qboolean bAllowCover ) {
	if ( bAllowCover == qtrue
		 && self->sentientInfo[self->sentient->pEnemy - level.sentients].iUnattackableTime > level.time ) {
		Actor_SetState( self, AIS_COVER );
	}
	Actor_SetSubState( self, 202 );
}

/*
=================
Actor_Exposed_NextReacquire
=================
*/
static void Actor_Exposed_NextReacquire( actor_t *self ) {
	Actor_SetSubState( self, self->eSubState + 1 );
}

/*
=================
Actor_Exposed_Combat
=================
*/
static void Actor_Exposed_Combat( actor_t *self ) {
	gentity_t *pCloseEnt;

	Actor_ClearPath( self );
	self->CodeOrient.eMode = AI_ORIENT_TO_ENEMY;
	Actor_AnimCombat( self );

	// two actors waiting on each other give up
	pCloseEnt = self->pCloseEnt;
	if ( pCloseEnt ) {
		if ( !pCloseEnt->actor
			 || ( pCloseEnt->actor->Physics.vVelocity[0] == 0 && pCloseEnt->actor->Physics.vVelocity[1] == 0 ) ) {
			if ( pCloseEnt->actor && pCloseEnt->actor->pCloseEnt == self->ent
				 && !( VectorDistanceSquared2D( self->ent->r.currentOrigin, pCloseEnt->r.currentOrigin ) < 900 ) ) {
				pCloseEnt->actor->pCloseEnt = NULL;
				self->pCloseEnt = NULL;
			} else {
				Actor_AnimStop( self, &g_scr_data.anim.combat );
			}
		}
	}

	if ( Actor_CanSeeEnemy( self, 2000 ) == 0 ) {
		if ( self->sentient->eTeam == TEAM_ALLIES
			 && level.time - self->sentientInfo[self->sentient->pEnemy - level.sentients].VisCache.iLastVisTime < 10000 ) {
			if ( Actor_Cover_FindCoverNearSelf( self, 0 ) ) {
				Actor_SetState( self, AIS_COVER );
				return;
			}
			Actor_Exposed_StartReacquire( self, qtrue );
			return;
		}
		Actor_Exposed_StartReacquire( self, qtrue );
	}

	if ( Actor_Cover_FindCoverNearSelf( self, -1 ) ) {
		Actor_SetState( self, AIS_COVER );
	}
}

/*
=================
Actor_Exposed_CommonReacquire

Back to combat once the enemy can be shot
=================
*/
static bool Actor_Exposed_CommonReacquire( actor_t *self ) {
	self->CodeOrient.eMode = AI_ORIENT_TO_ENEMY_OR_MOTION;
	Actor_AnimReacquire( self );

	if ( Actor_CanSeeEnemy( self, self->iDefaultSightLatency ) == 0
		 || !Actor_CanShootEnemy( self ) ) {
		return false;
	}

	Actor_ClearPath( self );
	Actor_SetSubState( self, 200 );
	Actor_Exposed_Combat( self );
	return true;
}

/*
=================
Actor_Exposed_Start
=================
*/
ai_state_t __fastcall Actor_Exposed_Start( actor_t *self, ai_state_t ePrevState ) {
	if ( !self->sentient->pEnemy ) {
		Actor_UpdateSight( self );
		Actor_UpdateThreat( self, qtrue );
		if ( !self->sentient->pEnemy ) {
			return AIS_NONCOMBAT;
		}
	}

	// coming out of cover: don't look for more right away
	if ( ePrevState != AIS_COVER ) {
		if ( Actor_Cover_FindCoverNearSelf( self, 0 ) ) {
			return AIS_COVER;
		}
	} else {
		self->iPotentialNodeTime = level.time;
	}

	if ( Actor_CanSeeEnemy( self, self->iDefaultSightLatency ) != 0 ) {
		Actor_SetSubState( self, 200 );
	} else {
		Actor_Exposed_StartReacquire( self, qfalse );
	}
	return AIS_INVALID;
}

/*
=================
Actor_Exposed_Finish

Keeps a cover node when going to cover
=================
*/
void __fastcall Actor_Exposed_Finish( actor_t *self, ai_state_t eNextState ) {
	if ( self->sentient->pClaimedNode
		 && ( eNextState != AIS_COVER || !( ( 1 << self->sentient->pClaimedNode->type ) & COVER_NODE_TYPES ) ) ) {
		Sentient_ClaimNode( self->sentient, NULL );
	}
}

/*
=================
Actor_Exposed_Suspend
=================
*/
void __fastcall Actor_Exposed_Suspend( actor_t *self, ai_state_t eNextState ) {
	if ( eNextState != AIS_CRITICAL_SECTION ) {
		Actor_Exposed_Finish( self, eNextState );
	}
}

/*
=================
Actor_Exposed_Resume
=================
*/
ai_state_t __fastcall Actor_Exposed_Resume( actor_t *self, ai_state_t ePrevState ) {
	if ( ePrevState != AIS_CRITICAL_SECTION ) {
		return Actor_Exposed_Start( self, ePrevState );
	}
	return AIS_INVALID;
}

/*
=================
Actor_Exposed_ShouldMoveToGoal
=================
*/
static int Actor_Exposed_ShouldMoveToGoal( actor_t *self ) {
	if ( !self->bAtGoal ) {
		Actor_FindPathToGoal( self, 0, qtrue, qtrue );
		if ( self->Path.wPathLen > 0 ) {
			return 1;
		}
	}
	return 0;
}

/*
=================
Actor_Exposed_DecideSubState
=================
*/
static int Actor_Exposed_DecideSubState( actor_t *self ) {
	sentient_t *sentient;

	// a new chain node to go to
	if ( self->eSubState == 215 || self->eSubState == 214 ) {
		sentient = self->sentient;
		if ( sentient->pDesiredChainPos && sentient->pDesiredChainPos != sentient->pClaimedNode ) {
			Sentient_ClaimNode( sentient, NULL );
			Actor_SetSubState( self, 200 );
			self->iMoveCheckTime = 0;
			Actor_ClearPath( self );
		}
	}

	if ( level.time > self->iMoveCheckTime && self->Path.wPathLen <= 0 ) {
		if ( level.time == self->iUseTime ) {
			self->iMoveCheckTime = level.time + 50;
		} else {
			self->iMoveCheckTime = level.time + 2999;
		}

		switch ( Actor_Exposed_ShouldMoveToGoal( self ) ) {
		case 1:
			Actor_SetSubState( self, 214 );
			break;
		case 2:
			Actor_SetState( self, AIS_COVER );
			return 1;
		}
	}
	return 0;
}

/*
=================
Actor_Exposed_GetNodeMetric
=================
*/
static float __fastcall Actor_Exposed_GetNodeMetric( actor_t *self, const pathnode_t *node ) {
	return VectorDistanceSquared( node->vOrigin, self->ent->r.currentOrigin );
}

/*
=================
Actor_Exposed_Reacquire_ReacquireNode

Paths to a reacquire node the enemy can see
=================
*/
static void Actor_Exposed_Reacquire_ReacquireNode( actor_t *self ) {
	pathnode_t *node;
	vec3_t vPoint;
	vec3_t vEnemyEyePos;

	if ( Actor_Exposed_CommonReacquire( self ) ) {
		return;
	}

	if ( self->iSubStateTime ) {
		self->iSubStateTime = 0;
		Actor_GetPotentialNodeList( self, 1 << NODE_REACQUIRE, self->sentient->vGoalPos, self->sentient->fGoalRadius,
									80, NULL, Actor_Exposed_GetNodeMetric );
	}

	if ( self->iPotentialNodeCount ) {
		self->iPotentialNodeCount--;
		node = self->pPotentialNodes[self->iPotentialNodeCount];
		if ( Path_CanClaimNode( node, self->sentient ) ) {
			VectorCopy( node->vOrigin, vPoint );
			vPoint[2] += actorEyeHeight;
			Sentient_GetEyePosition( self->sentient->pEnemy, vEnemyEyePos );
			if ( Actor_CanSeePointFrom( self, vPoint, vEnemyEyePos, 0, self->sentient->pEnemy->ent->s.number ) != 0
				 && Actor_FindPathToNode( self, node, 0, qtrue, qtrue ) ) {
				Sentient_ClaimNode( self->sentient, node );
				self->iPotentialNodeCount = 0;
				Actor_SetSubState( self, 211 );
			}
		}
	} else {
		Actor_Exposed_NextReacquire( self );
	}
}

/*
=================
Actor_Exposed_Reacquire_Step

Steps fDist to either side of the enemy's line of sight
=================
*/
static void __fastcall Actor_Exposed_Reacquire_Step( actor_t *self, float fYaw, float fDist ) {
	// the side the reacquire step tries first is random
	static const float reacquireStepSide[2] = { -1, 1 };
	sentient_t *pEnemy;
	vec3_t vEnemyEyePos;
	vec3_t vRight;
	vec3_t vDir;
	vec3_t vEyePos;
	vec3_t vOrigin;
	int iSide;
	int i;
	float fStep;
	vec3_t vPoint;
	vec3_t vEnd;
	vec3_t vHit;

	if ( Actor_Exposed_CommonReacquire( self ) ) {
		return;
	}

	pEnemy = self->sentient->pEnemy;
	Sentient_GetEyePosition( pEnemy, vEnemyEyePos );
	YawVectors( fYaw, vRight, NULL );

	Sentient_GetOrigin( self->sentient->pEnemy, vDir );
	VectorSubtract( vDir, self->ent->r.currentOrigin, vDir );
	if ( vDir[1] * vDir[1] + vDir[0] * vDir[0] <= 1.0f ) {
		Actor_Exposed_NextReacquire( self );
		return;
	}

	VectorNormalize2D( vDir );
	Perp2D( vRight, vDir );
	Actor_GetEyePosition( self, vEyePos );
	VectorCopy( self->ent->r.currentOrigin, vOrigin );

	iSide = rand() & 1;
	for ( i = 0; i < 2; i++ ) {
		fStep = fDist * reacquireStepSide[iSide ^ i];
		vPoint[0] = vEyePos[0] + vRight[0] * fStep;
		vPoint[1] = vEyePos[1] + vRight[1] * fStep;
		vPoint[2] = vEyePos[2];

		if ( ai_debugCoverEntityNum.integer == self->ent->s.number ) {
			vec4_t color;

			color[0] = color[1] = color[2] = color[3] = 1;
			G_DebugLine( vPoint, vEnemyEyePos, color, 0, 30 );
			G_DebugLine( vPoint, self->sentient->pEnemy->ent->r.currentOrigin, colorRed, 0, 30 );
			G_DebugLine( vPoint, self->ent->r.currentOrigin, colorBlue, 0, 30 );
		}

		if ( Actor_CanSeePointFrom( self, vPoint, vEnemyEyePos, self->fMaxSightDistSqrd, pEnemy->ent->s.number ) == 0 ) {
			continue;
		}

		vEnd[0] = vOrigin[0] + vRight[0] * fStep;
		vEnd[1] = vOrigin[1] + vRight[1] * fStep;
		vEnd[2] = vOrigin[2];
		if ( !Path_PredictionTrace( vOrigin, vEnd, ENTITYNUM_NONE, ENTITYNUM_NONE, self->Physics.iTraceMask | 4,
									vHit ) ) {
			continue;
		}

		if ( !Actor_PointSatisfiesGoal( self, vHit, self->sentient->fGoalRadiusSqrd ) ) {
			continue;
		}
		Actor_FindPath( self, vHit, 0, qtrue, qfalse );
		if ( !Actor_HasPath( self ) ) {
			continue;
		}
		Actor_SetSubState( self, 211 );
		Actor_SetOrientMode( self, AI_ORIENT_TO_ENEMY );
		return;
	}

	Actor_Exposed_NextReacquire( self );
}

/*
=================
Actor_Exposed_Reacquire_DirectPath
=================
*/
static void Actor_Exposed_Reacquire_DirectPath( actor_t *self ) {
	sentient_t *pEnemy;
	vec3_t vEnemyPos;

	if ( Actor_Exposed_CommonReacquire( self ) ) {
		return;
	}

	pEnemy = self->sentient->pEnemy;
	VectorCopy( pEnemy->ent->r.currentOrigin, vEnemyPos );
	Actor_FindPathToSentient( self, pEnemy, 0, qtrue, qtrue );
	if ( !Actor_PointSatisfiesGoal( self, vEnemyPos, self->sentient->fGoalRadiusSqrd ) ) {
		Actor_ClipPathToGoal( self );
	}

	Actor_SetSubState( self, 207 );
	if ( !Actor_BeginTrimPath( self ) ) {
		Actor_SetSubState( self, 208 );
	}
}

/*
=================
Actor_Exposed_Reacquire_ProximatePath
=================
*/
static void Actor_Exposed_Reacquire_ProximatePath( actor_t *self ) {
	vec3_t vEnemyPos;
	float fDistSqrd;
	float fMaxDistSqrd;

	if ( Actor_Exposed_CommonReacquire( self ) ) {
		return;
	}

	Sentient_GetOrigin( self->sentient->pEnemy, vEnemyPos );
	fDistSqrd = VectorDistanceSquared( self->ent->r.currentOrigin, vEnemyPos ) * 0.25f;
	fMaxDistSqrd = self->fMaxSightDistSqrd * 0.0625f;
	if ( fDistSqrd > fMaxDistSqrd ) {
		fDistSqrd = fMaxDistSqrd;
	}
	Actor_FindPathInGoalNear( self, vEnemyPos, fDistSqrd, qtrue, qtrue );

	Actor_SetSubState( self, 209 );
	if ( !Actor_BeginTrimPath( self ) ) {
		Actor_SetSubState( self, 210 );
	}
}

/*
=================
Actor_Exposed_Reacquire_TrimPath

Walks the path until the enemy can be attacked from it
=================
*/
static void Actor_Exposed_Reacquire_TrimPath( actor_t *self ) {
	if ( Actor_Exposed_CommonReacquire( self ) ) {
		return;
	}

	if ( Actor_TrimPathToAttack( self ) ) {
		return;
	}

	if ( self->Path.wPathLen > 0 ) {
		self->CodeOrient.eMode = AI_ORIENT_TO_ENEMY_OR_MOTION;
		Actor_MoveAlongPathWithTeam( self, qtrue, qfalse );
		Actor_SetSubState( self, 211 );
	} else {
		Actor_Exposed_NextReacquire( self );
	}
}

/*
=================
Actor_Exposed_Reacquire_Last

Nothing worked: give up on the enemy
=================
*/
static void Actor_Exposed_Reacquire_Last( actor_t *self ) {
	Sentient_ClaimNode( self->sentient, NULL );

	if ( self->sentient->eTeam == TEAM_AXIS ) {
		Actor_AnimStop( self, &g_scr_data.anim.reacquire );
	} else {
		Actor_AnimStop( self, &g_scr_data.anim.stop );
	}

	if ( Actor_CanSeeEnemyEx( self, 0, self->fMaxSightDistSqrd, 0 ) == 0 ) {
		Actor_FlagEnemyUnattackable( self );
	}

	if ( self->sentient->eTeam == TEAM_ALLIES && self->sentient->pEnemy
		 && Actor_CanSeeEnemy( self, 1000 ) == 0 ) {
		Actor_SetState( self, AIS_NONCOMBAT );
	} else if ( self->pCloseEnt || Actor_CanSeeEnemy( self, 1000 ) == 0 ) {
		Actor_Exposed_StartReacquire( self, qfalse );
	} else {
		Actor_SetSubState( self, 200 );
	}
}

/*
=================
Actor_Exposed_Reacquire_Move
=================
*/
static void __stdcall Actor_Exposed_Reacquire_Move( actor_t *self ) {
	qboolean bHasPath;

	bHasPath = self->Path.wPathLen > 0;
	if ( Actor_CanSeeEnemy( self, self->iDefaultSightLatency ) == 0
		 || !Actor_CanShootEnemy( self ) ) {
		if ( bHasPath ) {
			self->CodeOrient.eMode = AI_ORIENT_TO_ENEMY_OR_MOTION;
			Actor_MoveAlongPathWithTeam( self, qtrue, qfalse );
		} else {
			Actor_Exposed_Reacquire_Last( self );
		}
	} else {
		Sentient_ClaimNode( self->sentient, NULL );
		Actor_ClearPath( self );
		Actor_SetSubState( self, 200 );
		Actor_Exposed_Combat( self );
	}
}

/*
=================
Actor_Exposed_MoveToGoal_Start
=================
*/
static int __stdcall Actor_Exposed_MoveToGoal_Start( actor_t *self ) {
	if ( !Actor_HasPath( self ) ) {
		Actor_SetOrientMode( self, AI_ORIENT_DONT_CHANGE );
		if ( !Actor_Exposed_ShouldMoveToGoal( self ) ) {
			Actor_AnimReacquire( self );
			Actor_Exposed_StartReacquire( self, qtrue );
			return 0;
		}
		return 1;
	}

	// claim the chain node on the way
	Sentient_ClaimChainNode( self->sentient );

	Actor_SetOrientMode( self, AI_ORIENT_TO_ENEMY_OR_MOTION );
	self->iTeamMoveWaitTime = 0;
	Actor_MoveAlongPathWithTeam( self, qtrue, qtrue );
	if ( self->pCloseEnt ) {
		Actor_ClearPath( self );
	}
	Actor_SetSubState( self, 215 );
	return 1;
}

/*
=================
Actor_Exposed_MoveToGoal_Move
=================
*/
static int Actor_Exposed_MoveToGoal_Move( actor_t *self ) {
	sentient_t *sentient;

	sentient = self->sentient;
	if ( ( ( sentient->eTeam != TEAM_ALLIES || !sentient->pEnemy
			 || Actor_CanSeeSentient( self, sentient->pEnemy, 1000 ) != 0 ) && self->bAtGoal )
		 || self->pPileUpActor ) {
		if ( self->sentient->eTeam == TEAM_ALLIES && self->sentient->pEnemy
			 && Actor_CanSeeEnemy( self, 1000 ) == 0 ) {
			Actor_SetSubState( self, 202 );
			Actor_AnimReacquire( self );
			return 0;
		}
		Sentient_ClaimNode( self->sentient, NULL );
		Actor_SetSubState( self, 200 );
		Actor_Exposed_Combat( self );
		return 0;
	}

	if ( self->Path.wPathLen > 0 || Actor_Exposed_ShouldMoveToGoal( self ) ) {
		self->CodeOrient.eMode = AI_ORIENT_TO_ENEMY_OR_MOTION;
		Actor_MoveAlongPathWithTeam( self, qtrue, qtrue );
		if ( self->pCloseEnt ) {
			Actor_ClearPath( self );
		}
		return 0;
	}

	// at the goal
	Sentient_ClaimNode( self->sentient, NULL );
	if ( self->sentient->eTeam == TEAM_ALLIES && self->sentient->pEnemy
		 && Actor_CanSeeEnemy( self, 1000 ) == 0 ) {
		Actor_SetSubState( self, 202 );
		Actor_AnimReacquire( self );
		return 0;
	}
	Actor_SetSubState( self, 200 );
	Actor_Exposed_Combat( self );
	return 0;
}

/*
=================
Actor_Exposed_Think
=================
*/
int __fastcall Actor_Exposed_Think( actor_t *self ) {
	self->pszDebugInfo = "exposed";

	if ( self->pGrenade ) {
		Actor_SetState( self, AIS_GRENADE );
		return 1;
	}

	if ( self->pTurret ) {
		if ( !self->pTurret->active ) {
			Actor_SetState( self, AIS_TURRET );
			return 1;
		}
		self->pTurret = NULL;
	}

	Actor_PreThink( self, qtrue );

	if ( !self->sentient->pEnemy ) {
		Actor_SetState( self, AIS_NONCOMBAT );
		return 1;
	}

	if ( Actor_Exposed_DecideSubState( self ) ) {
		return 1;
	}

	switch ( self->eSubState ) {
	case 200:
		self->pszDebugInfo = "exposed_combat";
		Actor_Exposed_Combat( self );
		break;
	case 205:
		self->pszDebugInfo = "exposed_reacquire_node";
		Actor_Exposed_Reacquire_ReacquireNode( self );
		break;
	case 206:
		self->pszDebugInfo = "exposed_reacquire_directpath";
		Actor_Exposed_Reacquire_DirectPath( self );
		break;
	case 207:
		self->pszDebugInfo = "exposed_reacquire_directpath_trim";
		Actor_Exposed_Reacquire_TrimPath( self );
		break;
	case 208:
		self->pszDebugInfo = "exposed_reacquire_proximatepath";
		Actor_Exposed_Reacquire_ProximatePath( self );
		break;
	case 209:
		self->pszDebugInfo = "exposed_reacquire_proximatepath_trim";
		Actor_Exposed_Reacquire_TrimPath( self );
		break;
	case 210:
		self->pszDebugInfo = "exposed_reacquire_last";
		Actor_Exposed_Reacquire_Last( self );
		break;
	case 202:
		self->pszDebugInfo = "exposed_reacquire_sidestep_small";
		Actor_Exposed_Reacquire_Step( self, self->fDesiredBodyYaw + 90, reacquireStepDist.fSmall );
		break;
	case 203:
		self->pszDebugInfo = "exposed_reacquire_sidestep_large";
		Actor_Exposed_Reacquire_Step( self, self->fDesiredBodyYaw + 90, reacquireStepDist.fLarge );
		break;
	case 204:
		self->pszDebugInfo = "exposed_reacquire_sidestep_larger";
		Actor_Exposed_Reacquire_Step( self, self->fDesiredBodyYaw + 90, reacquireStepDist.fLarger );
		break;
	case 211:
		self->pszDebugInfo = "exposed_reacquire_move";
		Actor_Exposed_Reacquire_Move( self );
		break;
	case 214:
		self->pszDebugInfo = "exposed_movetogoal_start";
		if ( Actor_Exposed_MoveToGoal_Start( self ) == 2 ) {
			return 1;
		}
		break;
	case 215:
		self->pszDebugInfo = "exposed_movetogoal_move";
		if ( Actor_Exposed_MoveToGoal_Move( self ) ) {
			return 1;
		}
		break;
	default:
		break;
	}

	Actor_PostThink( self );
	return 0;
}

/*
=================
Actor_Exposed_InterruptPoint

Takes cover found on the way, else keeps the path
=================
*/
void __fastcall Actor_Exposed_InterruptPoint( actor_t *self ) {
	path_t path;

	if ( !self->sentient->pEnemy || self->simulatedStateLevel ) {
		return;
	}

	Actor_CopyPath( self, &path );
	if ( Actor_Cover_FindCoverNearSelf( self, 0 ) ) {
		Actor_SetState( self, AIS_COVER );
	} else if ( self->Path.wPathLen <= 0 ) {
		Actor_SetPath( self, &path );
	}
}

/*
=================
Actor_Exposed_NodeClaimRevoked
=================
*/
int __fastcall Actor_Exposed_NodeClaimRevoked( actor_t *self ) {
	Sentient_ClaimNode( self->sentient, NULL );
	Actor_ClearPath( self );
	if ( self->eSimulatedState[0] == AIS_EXPOSED && self->eSubState == 211 ) {
		Actor_Exposed_StartReacquire( self, qtrue );
	}
	return 1;
}
