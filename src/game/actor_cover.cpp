// actor_cover.cpp -- AIS_COVER: the actor claims a cover node near its goal,
// runs to it and attacks from it with the node type's animscript

#include <float.h>

#include "g_local.h"

// the node types an actor takes cover at
#define COVER_NODE_TYPES    ( ( 1 << NODE_COVER_STAND ) | ( 1 << NODE_COVER_CROUCH ) | ( 1 << NODE_COVER_PRONE ) \
							| ( 1 << NODE_COVER_RIGHT ) | ( 1 << NODE_COVER_LEFT ) | ( 1 << NODE_COVER_WIDE_RIGHT ) \
							| ( 1 << NODE_COVER_WIDE_LEFT ) | ( 1 << NODE_CONCEALMENT_STAND ) \
							| ( 1 << NODE_CONCEALMENT_CROUCH ) | ( 1 << NODE_CONCEALMENT_PRONE ) | ( 1 << NODE_STACK ) )

static const float fCoverPathEnemyDistSqrd = 32400.0f;   // how close the path may pass an enemy
static const float fCoverFromPointDist = 589824.0f;
static const float fCoverFromPointHeight = 80.0f;

// node metric scales: lower is better
static const float fCoverStandScale = 1.0f;
static const float fCoverCrouchScale = 1.0f;
static const float fCoverProneScale = 1.0f;
static const float fConcealmentStandScale = 4.0f;
static const float fConcealmentCrouchScale = 3.0f;
static const float fConcealmentProneScale = 2.0f;
static const float fCoverCornerScale = 0.4f;
static const float fCoverWideCornerScale = 0.5f;
static const float fChainNodeScale = 0.3f;
static const float fSuppressedScale = 9.0f;
static const float fDangerousNodeBias = 262144.0f;

static int __fastcall Actor_Cover_RunToCover( actor_t *self );

/*
=================
Actor_Cover_PickAttackScript

Picks the node type's attack script if the enemy is within the node's arc,
NULL if not; returns qfalse for a node that isn't cover
=================
*/
qboolean __stdcall Actor_Cover_PickAttackScript( actor_t *self, pathnode_t *node ) {
	scr_animscript_t *pAttackScript;
	float fMinYaw;
	float fMaxYaw;
	float fMinDistSqrd;
	vec3_t vDelta;
	float fYaw;

	switch ( node->type ) {
	case NODE_COVER_STAND:
		pAttackScript = &g_scr_data.anim.cover_stand;
		fMinYaw = 315;
		fMaxYaw = 45;
		fMinDistSqrd = 81225;
		break;
	case NODE_COVER_CROUCH:
		pAttackScript = &g_scr_data.anim.cover_crouch;
		fMinYaw = 315;
		fMaxYaw = 45;
		fMinDistSqrd = 81225;
		break;
	case NODE_COVER_PRONE:
		pAttackScript = &g_scr_data.anim.cover_prone;
		fMinYaw = 330;
		fMaxYaw = 30;
		fMinDistSqrd = 640000;
		break;
	case NODE_COVER_RIGHT:
		pAttackScript = &g_scr_data.anim.cover_right;
		fMinYaw = 315;
		fMaxYaw = 30;
		fMinDistSqrd = 81225;
		break;
	case NODE_COVER_LEFT:
		pAttackScript = &g_scr_data.anim.cover_left;
		fMinYaw = 330;
		fMaxYaw = 45;
		fMinDistSqrd = 81225;
		break;
	case NODE_COVER_WIDE_RIGHT:
		pAttackScript = &g_scr_data.anim.cover_wide_right;
		fMinYaw = 315;
		fMaxYaw = 30;
		fMinDistSqrd = 81225;
		break;
	case NODE_COVER_WIDE_LEFT:
		pAttackScript = &g_scr_data.anim.cover_wide_left;
		fMinYaw = 330;
		fMaxYaw = 45;
		fMinDistSqrd = 81225;
		break;
	case NODE_CONCEALMENT_STAND:
		pAttackScript = &g_scr_data.anim.concealment_stand;
		fMinYaw = 315;
		fMaxYaw = 45;
		fMinDistSqrd = 81225;
		break;
	case NODE_CONCEALMENT_CROUCH:
		pAttackScript = &g_scr_data.anim.concealment_crouch;
		fMinYaw = 315;
		fMaxYaw = 45;
		fMinDistSqrd = 81225;
		break;
	case NODE_CONCEALMENT_PRONE:
		pAttackScript = &g_scr_data.anim.concealment_prone;
		fMinYaw = 330;
		fMaxYaw = 30;
		fMinDistSqrd = 81225;
		break;
	default:
		self->pAttackScriptFunc = NULL;
		return qfalse;
	}

	if ( self->sentient->pEnemy ) {
		Sentient_GetOrigin( self->sentient->pEnemy, vDelta );
	} else {
		VectorCopy( self->pGrenade->pos1, vDelta );
	}
	VectorSubtract( vDelta, node->vOrigin, vDelta );

	if ( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < fMinDistSqrd ) {
		self->pAttackScriptFunc = NULL;
		return qtrue;
	}

	fYaw = atan2( vDelta[1], vDelta[0] ) * ( 180.0 / M_PI );
	fYaw = AngleNormalize360( fYaw - node->fAngle );
	if ( fMinYaw > fMaxYaw ) {
		if ( fYaw < fMinYaw && fYaw > fMaxYaw ) {
			self->pAttackScriptFunc = NULL;
			return qtrue;
		}
	} else if ( fYaw < fMinYaw || fYaw > fMaxYaw ) {
		self->pAttackScriptFunc = NULL;
		return qtrue;
	}

	self->pAttackScriptFunc = pAttackScript;
	return qtrue;
}

/*
=================
Actor_Cover_GetNodeMetric

Distance squared from the search point, scaled by the node type
=================
*/
static float __fastcall Actor_Cover_GetNodeMetric( actor_t *self, const pathnode_t *node ) {
	float fScale;
	sentient_t *sentient;
	pathnode_t *pChainNode;
	int i;
	const float *vPlane;
	float fBias;
	vec3_t vDelta;

	switch ( node->type ) {
	case NODE_COVER_STAND:
		fScale = fCoverStandScale;
		break;
	case NODE_COVER_CROUCH:
		fScale = fCoverCrouchScale;
		break;
	case NODE_COVER_PRONE:
		fScale = fCoverProneScale;
		break;
	case NODE_COVER_RIGHT:
	case NODE_COVER_LEFT:
		fScale = fCoverCornerScale;
		break;
	case NODE_COVER_WIDE_RIGHT:
	case NODE_COVER_WIDE_LEFT:
		fScale = fCoverWideCornerScale;
		break;
	case NODE_CONCEALMENT_STAND:
		fScale = fConcealmentStandScale;
		break;
	case NODE_CONCEALMENT_CROUCH:
		fScale = fConcealmentCrouchScale;
		break;
	case NODE_CONCEALMENT_PRONE:
		fScale = fConcealmentProneScale;
		break;
	default:
		return FLT_MAX;
	}

	sentient = self->sentient;
	pChainNode = sentient->pDesiredChainPos;
	if ( node == pChainNode ) {
		fScale *= fChainNodeScale;
	}

	// a node behind a line of suppressing fire is worse
	for ( i = 0; i < MAX_SUPPRESSION_LINES; i++ ) {
		vPlane = self->Suppressant[i].clipPlane;
		if ( self->Suppressant[i].iTime > 0 && vPlane[0] * node->vOrigin[0] + vPlane[1] * node->vOrigin[1] > vPlane[2] ) {
			fScale *= fSuppressedScale;
		}
	}

	fBias = 0;
	if ( node->dangerousNodeTime[sentient->eTeam - 1] > level.time ) {
		fBias = fDangerousNodeBias;
	}
	if ( pChainNode ) {
		VectorSubtract( node->vOrigin, pChainNode->vOrigin, vDelta );
		fBias -= 2 * ( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] );
	}

	VectorSubtract( node->vOrigin, self->vCoverOrigin, vDelta );
	return fScale * ( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] + fBias );
}

/*
=================
Actor_Cover_IsValidCover

The node is claimable, can attack, and the path to it doesn't pass the enemy
=================
*/
qboolean __stdcall Actor_Cover_IsValidCover( actor_t *self, pathnode_t *node ) {
	pathnode_t *pEnemyNode;
	vec3_t vDelta;
	float fDistSqrdZ;
	sentient_t *sentient;
	team_t eEnemyTeam;
	int iTeamFlags;
	sentient_t *other;
	sentient_t *pEnemy;
	vec3_t vEnemyPos;
	float fDistSqrd;

	if ( !Path_CanClaimNode( node, self->sentient ) ) {
		return qfalse;
	}

	if ( Actor_Cover_PickAttackScript( self, node ) && !self->pAttackScriptFunc ) {
		return qfalse;
	}

	// a node the enemy can't see can't be attacked from
	if ( self->sentientInfo[self->sentient->pEnemy - level.sentients].iUnattackableTime <= level.time ) {
		pEnemyNode = Sentient_NearestNode( self->sentient->pEnemy, NULL, NULL, 0 );
		if ( pEnemyNode && pEnemyNode != node
			 && !Path_ExpandedNodeNumsVisible( Path_ConvertNodeToIndex( node ), Path_ConvertNodeToIndex( pEnemyNode ) ) ) {
			return qfalse;
		}
	}

	VectorSubtract( self->ent->r.currentOrigin, node->vOrigin, vDelta );
	fDistSqrdZ = vDelta[2] * vDelta[2];
	if ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] + fDistSqrdZ > 1.0f ) {
		if ( !Actor_FindPathToNode( self, node, 0, qtrue, qtrue ) ) {
			return qfalse;
		}

		// a path along the friendly chain is fine
		sentient = self->sentient;
		if ( sentient->pDesiredChainPos && ( ( 1 << sentient->pDesiredChainPos->type ) & COVER_NODE_TYPES ) ) {
			return qtrue;
		}

		eEnemyTeam = Sentient_EnemyTeam( sentient->eTeam );
		if ( !eEnemyTeam ) {
			pEnemy = sentient->pEnemy;
			VectorCopy( pEnemy->ent->r.currentOrigin, vEnemyPos );
			vDelta[0] = self->ent->r.currentOrigin[0] - vEnemyPos[0];
			vDelta[1] = self->ent->r.currentOrigin[1] - vEnemyPos[1];
			fDistSqrd = ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] + fDistSqrdZ ) * 0.5f > fCoverPathEnemyDistSqrd ? ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] + fDistSqrdZ ) * 0.5f : fCoverPathEnemyDistSqrd;
			if ( Path_EncroachesPoint2D( &self->Path, self->ent->r.currentOrigin, vEnemyPos, fDistSqrd ) ) {
				Actor_ClearPath( self );
				return qfalse;
			}
			return qtrue;
		}

		// keep away from every enemy known to be near
		iTeamFlags = 1 << eEnemyTeam;
		for ( other = Sentient_FirstSentient( iTeamFlags ); other; other = Sentient_NextSentient( other, iTeamFlags ) ) {
			if ( other != sentient->pEnemy
				 && level.time - self->sentientInfo[other - level.sentients].iLastKnownPosTime > 5000 ) {
				continue;
			}
			VectorCopy( other->ent->r.currentOrigin, vEnemyPos );
			vDelta[0] = self->ent->r.currentOrigin[0] - vEnemyPos[0];
			vDelta[1] = self->ent->r.currentOrigin[1] - vEnemyPos[1];
			fDistSqrd = ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] + fDistSqrdZ ) * 0.5f > fCoverPathEnemyDistSqrd ? ( vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] + fDistSqrdZ ) * 0.5f : fCoverPathEnemyDistSqrd;
			if ( Path_EncroachesPoint2D( &self->Path, self->ent->r.currentOrigin, vEnemyPos, fDistSqrd ) ) {
				Actor_ClearPath( self );
				return qfalse;
			}
		}
		return qtrue;
	}

	Actor_ClearPath( self );
	return qtrue;
}

/*
=================
Actor_Cover_FindCoverNearSelf

Tries the next node of the potential cover list near the goal; a new list is
searched once iSearchInterval msec passed since the last (-1: never)
=================
*/
qboolean Actor_Cover_FindCoverNearSelf( actor_t *self, int iSearchInterval ) {
	pathnode_t *node;

	if ( self->Path.wPathLen <= 0
		 && ( level.gentities[self->Physics.iHitEntnum].sentient || level.time < self->iTeamMoveWaitTime ) ) {
		self->iPotentialNodeCount = 0;
		return qfalse;
	}

	if ( !self->iPotentialNodeCount ) {
		if ( iSearchInterval == -1 || level.time - self->iPotentialNodeTime < iSearchInterval ) {
			return qfalse;
		}
		VectorCopy( self->ent->r.currentOrigin, self->vCoverOrigin );
		Actor_GetPotentialNodeList( self, COVER_NODE_TYPES, self->sentient->vGoalPos, self->sentient->fGoalRadius,
									80, NULL, Actor_Cover_GetNodeMetric );
	}
	self->iPotentialNodeTime = level.time;

	if ( !self->iPotentialNodeCount ) {
		return qfalse;
	}

	self->iPotentialNodeCount--;
	node = self->pPotentialNodes[self->iPotentialNodeCount];
	if ( Actor_Cover_IsValidCover( self, node ) ) {
		Sentient_ClaimNode( self->sentient, node );
		self->iPotentialNodeCount = 0;
		return qtrue;
	}

	if ( self->sentient->pClaimedNode == node ) {
		Sentient_ClaimNode( self->sentient, NULL );
	}
	if ( Path_CanClaimNode( node, self->sentient ) ) {
		Path_MarkNodeInvalid( node, self->sentient->eTeam );
	}
	return qfalse;
}

/*
=================
Actor_Cover_PickPotentialCoverNode
=================
*/
static qboolean Actor_Cover_PickPotentialCoverNode( actor_t *self ) {
	pathnode_t *node;

	while ( self->iPotentialNodeCount ) {
		self->iPotentialNodeCount--;
		node = self->pPotentialNodes[self->iPotentialNodeCount];
		if ( Actor_Cover_IsValidCover( self, node ) ) {
			Sentient_ClaimNode( self->sentient, node );
			self->iPotentialNodeCount = 0;
			return qtrue;
		}

		if ( self->sentient->pClaimedNode == node ) {
			Sentient_ClaimNode( self->sentient, NULL );
		}
		if ( Path_CanClaimNode( node, self->sentient ) ) {
			Path_MarkNodeInvalid( node, self->sentient->eTeam );
		}
	}
	return qfalse;
}

/*
=================
Actor_Cover_NodeSafeFromPoint

A node far enough from vCoverOrigin, or hidden from it
=================
*/
static qboolean __fastcall Actor_Cover_NodeSafeFromPoint( actor_t *self, const pathnode_t *node ) {
	vec3_t vDelta;
	float fDistSqrd;

	fDistSqrd = VectorDistanceSquared( node->vOrigin, self->vCoverOrigin );
	if ( 2 * self->fCoverSafeDistSqrd < fDistSqrd ) {
		return qfalse;
	}
	if ( fDistSqrd > self->fCoverSafeDistSqrd ) {
		return qtrue;
	}
	if ( self->fCoverSafeDistSqrd * 0.25f > fDistSqrd ) {
		return qfalse;
	}

	VectorCopy( node->vOrigin, vDelta );
	vDelta[2] += 36;
	if ( Actor_CanSeePointFrom( self, vDelta, self->vCoverOrigin, 0, ENTITYNUM_NONE ) != 0 ) {
		return qfalse;
	}
	return qtrue;
}

/*
=================
Actor_Cover_FindCoverFromPoint

Cover at least fMinSafeDist from vPoint, or hidden from it
=================
*/
qboolean __stdcall Actor_Cover_FindCoverFromPoint( actor_t *self, const vec3_t vPoint, float fMinSafeDist ) {
	self->vCoverOrigin[0] = vPoint[0];
	self->vCoverOrigin[1] = vPoint[1];
	self->vCoverOrigin[2] = vPoint[2] + 36;
	self->fCoverSafeDistSqrd = fMinSafeDist * fMinSafeDist;
	Actor_GetPotentialNodeList( self, COVER_NODE_TYPES, self->ent->r.currentOrigin, fCoverFromPointDist,
								fCoverFromPointHeight, Actor_Cover_NodeSafeFromPoint, Actor_Cover_GetNodeMetric );
	return Actor_Cover_PickPotentialCoverNode( self );
}

/*
=================
Actor_Cover_IsAtCover
=================
*/
static qboolean Actor_Cover_IsAtCover( actor_t *self ) {
	vec3_t vDelta;

	VectorSubtract( self->ent->r.currentOrigin, self->sentient->pClaimedNode->vOrigin, vDelta );
	if ( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < 9 ) {
		return qtrue;
	}
	return qfalse;
}

/*
=================
Actor_Cover_Start
=================
*/
ai_state_t __fastcall Actor_Cover_Start( actor_t *self, ai_state_t ePrevState ) {
	sentient_t *sentient;
	vec3_t vGoal;
	pathnode_t *node;

	sentient = self->sentient;
	if ( !sentient->pEnemy ) {
		Actor_UpdateSight( self );
		Actor_UpdateThreat( self, qtrue );
		sentient = self->sentient;
		if ( !sentient->pEnemy ) {
			Sentient_ClaimNode( sentient, NULL );
			return AIS_NONCOMBAT;
		}
	}

	if ( !sentient->pClaimedNode ) {
		while ( !Actor_Cover_FindCoverNearSelf( self, 0 ) ) {
			if ( !self->iPotentialNodeCount ) {
				// no cover: fight in the open, or forget an enemy that can't be attacked
				if ( self->sentient->eTeam != TEAM_AXIS
					 && self->sentientInfo[self->sentient->pEnemy - level.sentients].iUnattackableTime > level.time ) {
					Actor_ForgetEnemy( self );
					return AIS_NONCOMBAT;
				}
				return AIS_EXPOSED;
			}
		}
	}

	if ( ePrevState == AIS_CRITICAL_SECTION ) {
		return AIS_INVALID;
	}

	if ( Actor_Cover_IsAtCover( self ) ) {
		Actor_SetSubState( self, 101 );
		self->CodeOrient.eMode = AI_ORIENT_DONT_CHANGE;
		Actor_SetDesiredAngles( &self->CodeOrient, 0, self->sentient->pClaimedNode->fAngle );
		return AIS_INVALID;
	}

	if ( self->Path.wPathLen <= 0 || ( Actor_GetFinalPathGoal( self, vGoal ), node = self->sentient->pClaimedNode,
									   vGoal[0] != node->vOrigin[0] || vGoal[1] != node->vOrigin[1]
									   || vGoal[2] != node->vOrigin[2] ) ) {
		node = self->sentient->pClaimedNode;
		if ( !Actor_FindPathToNode( self, node, 0, qfalse, qtrue ) ) {
			node->iValidTime[self->sentient->eTeam - 1] = 0;
			Sentient_ClaimNode( self->sentient, node );
		}
	}
	Actor_SetSubState( self, 100 );
	return AIS_INVALID;
}

/*
=================
Actor_Cover_Finish
=================
*/
void __fastcall Actor_Cover_Finish( actor_t *self, ai_state_t eNextState ) {
	if ( eNextState != AIS_CRITICAL_SECTION ) {
		Sentient_ClaimNode( self->sentient, NULL );
	}
}

/*
=================
Actor_Cover_Attack
=================
*/
static int __fastcall Actor_Cover_Attack( actor_t *self, bool bForceCheck ) {
	if ( bForceCheck || level.time - self->iCoverCheckTime >= 250 ) {
		if ( !Actor_NodeSatisfiesGoal( self, self->sentient->pClaimedNode ) ) {
			// the goal moved away from the node
			Actor_SetState( self, AIS_COVER );
			Actor_AnimReacquire( self );
			Actor_SetOrientMode( self, AI_ORIENT_TO_ENEMY );
			return 0;
		}
		Actor_Cover_PickAttackScript( self, self->sentient->pClaimedNode );
		self->iCoverCheckTime = level.time;
	}

	if ( !self->pAttackScriptFunc ) {
		if ( !Actor_Cover_FindNewCover( self ) ) {
			Actor_SetState( self, AIS_EXPOSED );
			return 1;
		}
		if ( Actor_HasPath( self ) ) {
			return Actor_Cover_RunToCover( self );
		}
	}

	Actor_AnimSpecific( self, self->pAttackScriptFunc, AI_ANIM_USE_ANGLE_DELTAS, qtrue );
	Actor_SetOrientMode( self, AI_ORIENT_DONT_CHANGE );
	return 0;
}

/*
=================
Actor_Cover_FindNewCover

Cover the enemy can be attacked from, other than the claimed node
=================
*/
qboolean Actor_Cover_FindNewCover( actor_t *self ) {
	sentient_t *sentient;
	pathnode_t *pOldNode;

	if ( !self->sentient->pClaimedNode ) {
		return qfalse;
	}

	sentient = self->sentient;
	if ( self->eSimulatedState[0] == self->eState[0] && self->eState[0] == AIS_COVER && sentient->pEnemy ) {
		pOldNode = self->sentient->pClaimedNode;
		Actor_GetPotentialNodeList( self, COVER_NODE_TYPES, sentient->vGoalPos, sentient->fGoalRadius, 80,
									Actor_UnclaimedNode, Actor_Cover_GetNodeMetric );
		// try the list until a node is claimed or it runs out
		if ( self->iPotentialNodeCount && !Actor_Cover_FindCoverNearSelf( self, 0 ) ) {
			do {
			} while ( self->iPotentialNodeCount && !Actor_Cover_FindCoverNearSelf( self, 0 ) );
		}

		if ( pOldNode != self->sentient->pClaimedNode ) {
			if ( Actor_FindPathToNode( self, self->sentient->pClaimedNode, 0, qfalse, qtrue ) ) {
				Actor_SetSubState( self, 100 );
			}
			return qtrue;
		}

		Actor_Cover_PickAttackScript( self, self->sentient->pClaimedNode );
		if ( self->pAttackScriptFunc ) {
			return qtrue;
		}
		Actor_SetState( self, AIS_EXPOSED );
	}
	return qfalse;
}

/*
=================
Actor_Cover_RunToCover
=================
*/
static int __fastcall Actor_Cover_RunToCover( actor_t *self ) {
	if ( !Actor_HasPath( self ) ) {
		if ( Actor_Cover_IsAtCover( self ) ) {
			Actor_SetSubState( self, 101 );
			Actor_SetOrientMode( self, AI_ORIENT_DONT_CHANGE );
			Actor_SetDesiredAngles( &self->CodeOrient, 0, self->sentient->pClaimedNode->fAngle );
			return Actor_Cover_Attack( self, true );
		}
		Actor_SetState( self, AIS_COVER );
		return 1;
	}

	if ( level.time - self->iCoverCheckTime >= 2500 && !Actor_Cover_IsAtCover( self ) ) {
		if ( !Actor_Cover_IsValidCover( self, self->sentient->pClaimedNode ) ) {
			Actor_SetState( self, AIS_COVER );
			return 1;
		}
		self->iCoverCheckTime = level.time;
	}

	Actor_SetOrientMode( self, AI_ORIENT_TO_ENEMY_OR_MOTION );
	Actor_MoveAlongPathWithTeam( self, qtrue, qfalse );

	// bumped into the enemy's sight on the way
	if ( self->pCloseEnt && Actor_CanSeeEnemy( self, self->iDefaultSightLatency ) != 0 ) {
		Actor_SetState( self, AIS_EXPOSED );
		return 1;
	}
	return 0;
}

/*
=================
Actor_Cover_Think
=================
*/
int __fastcall Actor_Cover_Think( actor_t *self ) {
	int iResult;

	self->pszDebugInfo = "cover";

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

	switch ( self->eSubState ) {
	case 100:
		self->pszDebugInfo = "cover_runto";
		iResult = Actor_Cover_RunToCover( self );
		break;
	case 101:
		self->pszDebugInfo = "cover_attack";
		iResult = Actor_Cover_Attack( self, false );
		break;
	case 102:
	case 103:
	case 104:
		iResult = 0;
		break;
	default:
		iResult = 0;
		break;
	}

	if ( iResult != 1 ) {
		Actor_PostThink( self );
	}
	return iResult;
}

/*
=================
Actor_Cover_Pain

An axis cover node the allies hit becomes dangerous
=================
*/
void __fastcall Actor_Cover_Pain( actor_t *self, gentity_t *pAttacker, int iDamage, const float *vPoint,
								  int iMod, const float *vDir, int hitLoc ) {
	if ( self->sentient->eTeam == TEAM_AXIS && ( !pAttacker->sentient || pAttacker->sentient->eTeam != TEAM_AXIS )
		 && self->sentient->pClaimedNode ) {
		self->sentient->pClaimedNode->dangerousNodeTime[TEAM_AXIS - 1] = level.time + 5000;
	}
}

/*
=================
Actor_Cover_NodeClaimRevoked
=================
*/
int __fastcall Actor_Cover_NodeClaimRevoked( actor_t *self ) {
	Sentient_ClaimNode( self->sentient, NULL );
	if ( self->eSimulatedState[self->simulatedStateLevel] == AIS_COVER ) {
		Actor_SetState( self, AIS_COVER );
	}
	return 1;
}
