// actor_noncombat.cpp -- AIS_NONCOMBAT: no enemy; the actor goes to its goal
// and waits there

#include "g_local.h"

/*
=================
Actor_NonCombat_Start
=================
*/
ai_state_t __fastcall Actor_NonCombat_Start( actor_t *self, ai_state_t ePrevState ) {
	Actor_ClearPath( self );
	Actor_SetSubState( self, 500 );
	self->iSubStateHoldTime = level.time + 2000;
	return AIS_INVALID;
}

/*
=================
Actor_NonCombat_Finish
=================
*/
void __fastcall Actor_NonCombat_Finish( actor_t *self, ai_state_t eNextState ) {
	sentient_t *sentient;

	sentient = self->sentient;
	if ( sentient->pClaimedNode ) {
		Path_RelinquishNodeTemporarily( sentient->pClaimedNode, sentient );
		sentient->pClaimedNode = NULL;
	}
}

/*
=================
Actor_NonCombat_Suspend
=================
*/
void __fastcall Actor_NonCombat_Suspend( actor_t *self, ai_state_t eNextState ) {
}

/*
=================
Actor_NonCombat_Resume
=================
*/
ai_state_t __fastcall Actor_NonCombat_Resume( actor_t *self, ai_state_t ePrevState ) {
	return AIS_INVALID;
}

/*
=================
Actor_NonCombat_Think
=================
*/
int __fastcall Actor_NonCombat_Think( actor_t *self ) {
	qboolean bFaceGoal;
	vec3_t vGoal;
	pathnode_t *node;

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

	if ( self->sentient->pEnemy ) {
		// allies only fight an enemy they can see or take cover from
		if ( self->sentient->eTeam == TEAM_ALLIES ) {
			if ( Actor_Cover_FindCoverNearSelf( self, 0 ) ) {
				Actor_SetState( self, AIS_EXPOSED );
				return 1;
			}
			if ( Actor_CanSeeEnemy( self, self->iDefaultSightLatency ) != 0 ) {
				Actor_SetState( self, AIS_EXPOSED );
				return 1;
			}
		} else {
			Actor_SetState( self, AIS_EXPOSED );
			return 1;
		}
	}

	Sentient_ClaimChainNode( self->sentient );
	if ( Actor_HasPath( self ) || ( !self->goalRadiusOnly && !Actor_IsAtGoal( self, GOAL_RADIUS_PATH_END ) )
		 || ( self->goalRadiusOnly && !Actor_IsAtGoal( self, GOAL_RADIUS_FULL ) ) ) {
		Actor_FindPathToGoal( self, 25, qtrue, qtrue );
	}

	bFaceGoal = qfalse;
	if ( Actor_HasPath( self ) ) {
		self->pszDebugInfo = "noncombat_move";
		Actor_GetFinalPathGoal( self, vGoal );
		VectorSubtract( self->ent->r.currentOrigin, vGoal, vGoal );
		Actor_MoveAlongPathWithTeam( self,
			vGoal[2] * vGoal[2] + vGoal[1] * vGoal[1] + vGoal[0] * vGoal[0] >= self->walkdist * self->walkdist,
			qtrue );
	} else {
		self->pszDebugInfo = "noncombat_stop";
		if ( !self->bAtGoal ) {
			Actor_NodeClaimRevoked( self );
			if ( ai_badPathSpam.integer ) {
				Com_Printf( "AI (entity %d, origin %.1f %.1f %.1f) couldn't find path to goal.\n",
							self->ent->s.number, self->ent->r.currentOrigin[0], self->ent->r.currentOrigin[1],
							self->ent->r.currentOrigin[2] );
			}
		} else {
			node = self->sentient->pClaimedNode;
			if ( node && ( node->spawnflags & 0x8000 ) ) {
				Actor_SetDesiredBodyAngle( &self->CodeOrient, node->fAngle );
				Sentient_SetGoalAngle( self->sentient, self->sentient->pClaimedNode->fAngle );
			}
			bFaceGoal = Sentient_HasGoalAngle( self->sentient );
		}
		Actor_AnimStop( self, &g_scr_data.anim.stop );
	}

	if ( bFaceGoal ) {
		Actor_SetOrientMode( self, AI_ORIENT_TO_GOAL );
	} else if ( !self->bAtGoal ) {
		Actor_SetOrientMode( self, AI_ORIENT_TO_MOTION );
	} else {
		Actor_SetOrientMode( self, AI_ORIENT_TO_ENEMY_OR_MOTION );
	}
	Actor_PostThink( self );
	return 0;
}

/*
=================
Actor_NonCombat_Touch
=================
*/
void __fastcall Actor_NonCombat_Touch( actor_t *self, gentity_t *pOther ) {
	if ( pOther->sentient ) {
		Actor_UpdateLastKnownPos( self, pOther->sentient );
	}
}

/*
=================
Actor_NonCombat_NodeClaimRevoked
=================
*/
int __fastcall Actor_NonCombat_NodeClaimRevoked( actor_t *self ) {
	vec3_t vGoal;
	pathnode_t *node;
	sentient_t *sentient;

	if ( self->Path.wPathLen > 0 ) {
		Actor_GetFinalPathGoal( self, vGoal );
		node = self->sentient->pClaimedNode;
		if ( vGoal[0] == node->vOrigin[0] && vGoal[1] == node->vOrigin[1] && vGoal[2] == node->vOrigin[2] ) {
			Actor_ClearPath( self );
		}
	}

	sentient = self->sentient;
	if ( sentient->pClaimedNode ) {
		Path_RelinquishNodeTemporarily( sentient->pClaimedNode, sentient );
		sentient->pClaimedNode = NULL;
	}
	return 1;
}
