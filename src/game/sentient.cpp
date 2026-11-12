// sentient.cpp -- the player and the actors as the actors see them: team,
// goal, enemy and the path nodes they hold

#include "g_local.h"

// the node types an actor can take cover at
#define COVER_NODE_TYPES    ( ( 1 << NODE_COVER_STAND ) | ( 1 << NODE_COVER_CROUCH ) | ( 1 << NODE_COVER_PRONE ) \
							| ( 1 << NODE_COVER_RIGHT ) | ( 1 << NODE_COVER_LEFT ) | ( 1 << NODE_COVER_WIDE_RIGHT ) \
							| ( 1 << NODE_COVER_WIDE_LEFT ) | ( 1 << NODE_CONCEALMENT_STAND ) \
							| ( 1 << NODE_CONCEALMENT_CROUCH ) | ( 1 << NODE_CONCEALMENT_PRONE ) | ( 1 << NODE_STACK ) )

#define PLAYER_TRAIL_SIZE   2

// where the player's eye was, sampled every g_playerTrailTime msec; the actors
// aim at a slightly old position
typedef struct {
	int lastTime;                   // level.time of the last sample
	int index;                      // the slot of the last sample
	vec3_t pos[PLAYER_TRAIL_SIZE];
	int time[PLAYER_TRAIL_SIZE];
} playerTrail_t;

static const float MIN_GOAL_RADIUS = 4.0f;
static const float CHAIN_POS_REACHED_DIST_SQRD = 64.0f * 64.0f;   // keeps the chain node while this close

static int iSentientFreeTime;       // decreases with each free, so the slot freed longest ago is the highest
static playerTrail_t playerTrail;

/*
=================
Sentient_Alloc

Takes a never used slot, else the one freed longest ago
=================
*/
sentient_t *Sentient_Alloc( void ) {
	int i;
	int iBest;
	int iBestTime;
	static const int iSlotBase[1] = { 2 };

	iBest = iSlotBase[0] - 3;
	iBestTime = 0x80000000;
	for ( i = 0; i < MAX_SENTIENTS; i++ ) {
		if ( level.sentients[i].iUseTime == -1 ) {
			iBest = i;
			break;
		}
		if ( level.sentients[i].iUseTime < 0 && level.sentients[i].iUseTime > iBestTime ) {
			iBest = i;
			iBestTime = level.sentients[i].iUseTime;
		}
	}

	if ( iBest < 0 ) {
		G_DPrintf( "Sentient allocation failed\n" );
		return NULL;
	}

	memset( &level.sentients[iBest], 0, sizeof( level.sentients[iBest] ) );
	level.sentients[iBest].iUseTime = level.time;
	return &level.sentients[iBest];
}

/*
=================
Sentient_Free
=================
*/
void Sentient_Free( sentient_t *self ) {
	const saveField_t *field;

	G_FreeEntityRefs( self->ent );
	Sentient_Dissociate( self );
	self->ent->sentient = NULL;

	for ( field = sentientSaveFields; field->type; field++ ) {
		switch ( field->type ) {
		case SF_STRING:
			Scr_SetString( ( unsigned short * )( ( byte * )self + field->ofs ), 0 );
			break;
		}
	}

	self->iUseTime = --iSentientFreeTime;
}

/*
=================
Sentient_Dissociate

Drops the enemy and the claimed nodes, and makes every other sentient forget
this one
=================
*/
void Sentient_Dissociate( sentient_t *self ) {
	team_t eTeam;
	sentient_t *other;

	Sentient_SetEnemy( self, NULL, qfalse );

	if ( self->pClaimedNode ) {
		Path_RelinquishNodePermanently( self->pClaimedNode, self );
		self->pClaimedNode = NULL;
	}
	Path_DissociateSentient( self );

	eTeam = self->eTeam;
	self->eTeam = TEAM_DEAD;

	other = Sentient_FirstSentient( -1 );
	while ( other ) {
		if ( other != self ) {
			Sentient_DissociateSentient( other, self, eTeam );
		}
		other = Sentient_NextSentient( other, -1 );
	}
}

/*
=================
Sentient_InheritGoal

A friend takes over the goal of the sentient it was following
=================
*/
void Sentient_InheritGoal( sentient_t *self, team_t eTeam, sentient_t *other ) {
	if ( self->eTeam == eTeam ) {
		self->pGoalEnt = other->pGoalEnt;
	} else {
		self->pGoalEnt = NULL;
	}
}

/*
=================
Sentient_DissociateSentient
=================
*/
void Sentient_DissociateSentient( sentient_t *self, sentient_t *other, team_t eTeam ) {
	actor_t *actor;

	actor = self->ent->actor;
	if ( actor ) {
		Actor_DissociateSentient( actor, other, eTeam );
	}

	if ( self->pGoalEnt && self->pGoalEnt->sentient == other ) {
		Sentient_InheritGoal( self, eTeam, other );
	}

	if ( self->pEnemy == other ) {
		self->pEnemy = NULL;
	}
}

/*
=================
Sentient_DissociateEntity
=================
*/
void Sentient_DissociateEntity( sentient_t *self, gentity_t *ent ) {
	if ( self->pGoalEnt == ent ) {
		self->pGoalEnt = NULL;
	}
}

/*
=================
Sentient_GetOrigin
=================
*/
void Sentient_GetOrigin( sentient_t *self, vec3_t vOriginOut ) {
	VectorCopy( self->ent->r.currentOrigin, vOriginOut );
}

/*
=================
Sentient_GetForwardDir
=================
*/
void __fastcall Sentient_GetForwardDir( sentient_t *self, vec3_t vDirOut ) {
	YawVectors( self->ent->r.currentAngles[1], vDirOut, NULL );
}

/*
=================
Sentient_GetVelocity
=================
*/
void Sentient_GetVelocity( sentient_t *self, vec3_t vVelOut ) {
	if ( self->ent->actor ) {
		VectorCopy( self->ent->actor->Physics.vVelocity, vVelOut );
	} else {
		VectorCopy( self->ent->client->ps.velocity, vVelOut );
	}
}

/*
=================
Sentient_GetCenter

The middle of the bounding box
=================
*/
void Sentient_GetCenter( sentient_t *self, vec3_t vCenterOut ) {
	VectorCopy( self->ent->r.currentOrigin, vCenterOut );
	if ( self->ent->actor ) {
		vCenterOut[2] = ( actorMaxs[2] - actorMins[2] ) * 0.5f + vCenterOut[2] + actorMins[2];
	} else {
		vCenterOut[2] = ( playerMaxs[2] - playerMins[2] ) * 0.5f + vCenterOut[2] + playerMins[2];
	}
}

/*
=================
Sentient_GetEyePosition
=================
*/
void Sentient_GetEyePosition( sentient_t *self, vec3_t vEyePosOut ) {
	actor_t *actor;

	actor = self->ent->actor;
	if ( actor ) {
		Actor_GetEyePosition( actor, vEyePosOut );
		return;
	}

	VectorCopy( self->ent->r.currentOrigin, vEyePosOut );
	vEyePosOut[2] += self->ent->client->ps.viewHeightCurrent;
	AddLeanToPosition( vEyePosOut, self->ent->client->ps.viewangles[1], self->ent->client->ps.leanf, 16.0f, 20.0f );
}

/*
=================
Sentient_GetHeadHeight

How far the top of the head is above the eye
=================
*/
float Sentient_GetHeadHeight( sentient_t *self ) {
	if ( self->ent->actor ) {
		return ( actorMaxs[2] - actorEyeHeight );
	}
	return ( playerMaxs[2] - self->ent->client->ps.standViewHeight );
}

/*
=================
Sentient_UpdateActualChainPos

The friendly chain node the sentient is at, once a frame
=================
*/
void Sentient_UpdateActualChainPos( sentient_t *self ) {
	vec3_t vOrigin;
	pathnode_t *node;

	if ( self->iActualChainPosTime == level.time ) {
		return;
	}
	self->iActualChainPosTime = level.time;

	Sentient_GetOrigin( self, vOrigin );
	node = Path_FindChainPos( vOrigin, self->pActualChainPos );
	if ( node ) {
		self->pActualChainPos = node;
	}
}

/*
=================
Sentient_UpdateDesiredChainPos

Picks the chain node to hold, iFollowMin..iFollowMax nodes ahead of the
sentient being followed
=================
*/
void __stdcall Sentient_UpdateDesiredChainPos( sentient_t *self, int iFollowMin, int iFollowMax ) {
	pathnode_t *pGoalChainPos;
	pathnode_t *pDesiredChainPos;
	pathnode_t *node;
	int iDepth;
	vec3_t vOrigin;

	if ( self->iDesiredChainPosTime == level.time && self->pDesiredChainPos
		 && Path_CanClaimChainNode( self->pDesiredChainPos, self ) ) {
		return;
	}
	self->iDesiredChainPosTime = level.time;

	Sentient_UpdateActualChainPos( self->pGoalEnt->sentient );
	pGoalChainPos = self->pGoalEnt->sentient->pActualChainPos;
	if ( !pGoalChainPos ) {
		G_Error( "Sentient %s at (%.0f %.0f %.0f) is following the sentient %s at (%.0f %.0f %.0f) that is not on a friendly chain\n",
				 SL_ConvertToString( self->ent->classname ),
				 self->ent->r.currentOrigin[0], self->ent->r.currentOrigin[1], self->ent->r.currentOrigin[2],
				 SL_ConvertToString( self->pGoalEnt->classname ),
				 self->pGoalEnt->r.currentOrigin[0], self->pGoalEnt->r.currentOrigin[1], self->pGoalEnt->r.currentOrigin[2] );
	}

	pDesiredChainPos = self->pDesiredChainPos;
	if ( pDesiredChainPos && pDesiredChainPos->wChainId == pGoalChainPos->wChainId ) {
		iDepth = pDesiredChainPos->wChainDepth - pGoalChainPos->wChainDepth;
		if ( iDepth >= iFollowMin && iDepth <= iFollowMax && Path_CanClaimChainNode( pDesiredChainPos, self ) ) {
			Sentient_GetOrigin( self, vOrigin );
			if ( VectorDistanceSquared( pDesiredChainPos->vOrigin, vOrigin ) <= CHAIN_POS_REACHED_DIST_SQRD ) {
				return;
			}
		}
	}

	node = Path_ChooseChainPos( pGoalChainPos, iFollowMin, iFollowMax, pDesiredChainPos, self,
								self->ent->actor->chainFallback );
	if ( !node
		 || ( node->vOrigin[0] == self->vGoalPos[0] && node->vOrigin[1] == self->vGoalPos[1]
			  && node->vOrigin[2] == self->vGoalPos[2] )
		 || Actor_ExistsPathToGoal( self->ent->actor, node->vOrigin ) ) {
		Sentient_SetDesiredChainNode( self, node );
	}
}

/*
=================
Sentient_NearestNode

The node the sentient is at, cached until invalidated; bNearestNodeBad is set
when no node in reach satisfies the clip planes
=================
*/
pathnode_t * __stdcall Sentient_NearestNode( sentient_t *self, float vClipNormal[][2], float *fClipDist, int iClipCount ) {
	vec3_t vOrigin;
	pathsort_t nodes[64];
	int iNodeCount;
	pathnode_t *node;

	if ( !self->bNearestNodeValid || !self->pNearestNode || !self->pNearestNode->wLinkCount ) {
		Sentient_GetOrigin( self, vOrigin );
		node = Path_NearestNodeNotCrossPlanes( vOrigin, nodes, 64, -2, 192.0f, vClipNormal, fClipDist, iClipCount,
											   &iNodeCount );
		if ( node ) {
			self->pNearestNode = node;
			self->bNearestNodeBad = qfalse;
		} else {
			if ( iNodeCount ) {
				self->pNearestNode = nodes[0].node;
			}
			self->bNearestNodeBad = qtrue;
		}
		self->bNearestNodeValid = qtrue;
	}
	return self->pNearestNode;
}

/*
=================
Sentient_InvalidateNearestNode
=================
*/
void Sentient_InvalidateNearestNode( sentient_t *self ) {
	self->bNearestNodeValid = qfalse;
}

/*
=================
Sentient_SetGoalFromTarget

The target is a position "x y z", an entity's targetname or a node's
targetname
=================
*/
void __stdcall Sentient_SetGoalFromTarget( sentient_t *self, unsigned short target ) {
	const char *targetString;
	const char *name;
	vec3_t vGoalPos;
	gentity_t *ent;
	pathnode_t *node;

	targetString = SL_ConvertToString( target );
	if ( targetString[0] == '-' || targetString[0] == '.' || isdigit( targetString[0] ) ) {
		if ( sscanf( targetString, "%f %f %f", &vGoalPos[0], &vGoalPos[1], &vGoalPos[2] ) == 3 ) {
			Sentient_SetGoalPos( self, vGoalPos );
		} else {
			Com_Printf( "^3WARNING: entity '%s' targets bad position '%s'\n",
						self->ent->targetname ? SL_ConvertToString( self->ent->targetname ) : "<noname>",
						targetString );
		}
		return;
	}

	ent = G_Find( NULL, FOFS( targetname ), target );
	if ( ent ) {
		if ( ent->classname == scr_const.info_player_deathmatch ) {
			ent = G_Find( NULL, FOFS( classname ), scr_const.player );
		}
		Sentient_SetGoalEntity( self, ent );
		return;
	}

	for ( node = Path_FirstNode( -1 ); node; node = Path_NextNode( node, -1 ) ) {
		if ( node->targetname == target ) {
			Sentient_SetGoalNode( self, node );
			return;
		}
	}

	if ( self->ent->targetname ) {
		name = SL_ConvertToString( self->ent->targetname );
	} else {
		name = "<noname>";
	}
	Com_Printf( "^3WARNING: entity '%s' couldn't find target '%s'\n", name, SL_ConvertToString( target ) );
}

/*
=================
Sentient_SetGoalEntity
=================
*/
void __stdcall Sentient_SetGoalEntity( sentient_t *self, gentity_t *ent ) {
	actor_t *actor;

	if ( ent == self->pGoalEnt ) {
		return;
	}

	actor = self->ent->actor;
	if ( actor ) {
		Actor_ClearPath( actor );
	}

	actor = self->ent->actor;
	if ( actor ) {
		VisCache_Flush( &actor->GoalVisCache );
		if ( ent->sentient ) {
			VisCache_Copy( &actor->GoalVisCache, &actor->sentientInfo[ent->sentient - level.sentients].VisCache );
		}
	}

	self->pGoalEnt = ent;
	Sentient_SetDesiredChainNode( self, NULL );
	Sentient_UpdateGoalPos( self );
}

/*
=================
Sentient_SetGoalNode

An actor that has an enemy takes cover at a cover node it is sent to
=================
*/
void Sentient_SetGoalNode( sentient_t *self, pathnode_t *node ) {
	actor_t *actor;

	Sentient_SetGoalPos( self, node->vOrigin );

	if ( !( ( 1 << node->type ) & COVER_NODE_TYPES ) ) {
		return;
	}

	actor = self->ent->actor;
	if ( !actor ) {
		return;
	}

	if ( !self->pEnemy ) {
		Actor_UpdateSight( actor );
		Actor_UpdateThreat( actor, qtrue );
		if ( !self->pEnemy ) {
			return;
		}
	}

	if ( !Actor_Cover_IsValidCover( actor, node ) ) {
		return;
	}

	Actor_SetState( actor, AIS_COVER );
	Sentient_ClaimNode( actor->sentient, node );
}

/*
=================
Sentient_SetGoalPos
=================
*/
void __stdcall Sentient_SetGoalPos( sentient_t *self, const vec3_t vGoalPos ) {
	actor_t *actor;

	Sentient_ClearGoalAngle( self );

	if ( vGoalPos[0] == self->vGoalPos[0] && vGoalPos[1] == self->vGoalPos[1] && vGoalPos[2] == self->vGoalPos[2] ) {
		return;
	}

	VectorCopy( vGoalPos, self->vGoalPos );
	self->pGoalEnt = NULL;
	Sentient_SetDesiredChainNode( self, NULL );

	actor = self->ent->actor;
	if ( actor ) {
		Actor_ClearPath( actor );
		VisCache_Flush( &actor->GoalVisCache );
		actor->bAtGoal = Actor_IsAtGoal( actor, GOAL_RADIUS_FULL );
	}
}

/*
=================
Sentient_UpdateGoalPos

Follows the goal entity; a friend is followed along the friendly chain
=================
*/
void Sentient_UpdateGoalPos( sentient_t *self ) {
	actor_t *actor;

	if ( self->pGoalEnt ) {
		actor = self->ent->actor;
		if ( self->pGoalEnt->sentient && actor
			 && self->pGoalEnt->sentient->eTeam != Sentient_EnemyTeam( self->eTeam )
			 && actor->followMin <= actor->followMax ) {
			if ( self->eTeam != TEAM_DEAD ) {
				Sentient_UpdateDesiredChainPos( self, actor->followMin, actor->followMax );
			}
			if ( self->pDesiredChainPos ) {
				VectorCopy( self->pDesiredChainPos->vOrigin, self->vGoalPos );
			}
			return;
		}

		if ( self->pGoalEnt->client ) {
			VectorCopy( self->pGoalEnt->client->ps.origin, self->vGoalPos );
			Sentient_SetDesiredChainNode( self, NULL );
		} else {
			VectorCopy( self->ent->r.currentOrigin, self->vGoalPos );
			Sentient_SetDesiredChainNode( self, NULL );
		}
	} else {
		Sentient_SetDesiredChainNode( self, NULL );
	}
}

/*
=================
Sentient_SetGoalRadius
=================
*/
void __stdcall Sentient_SetGoalRadius( sentient_t *self, float fRadius ) {
	if ( fRadius < MIN_GOAL_RADIUS ) {
		fRadius = MIN_GOAL_RADIUS;
	}
	self->fGoalRadius = fRadius;
	self->fGoalRadiusSqrd = fRadius * fRadius;
}

/*
=================
Sentient_SetGoalAngle
=================
*/
void __stdcall Sentient_SetGoalAngle( sentient_t *self, float fAngle ) {
	self->fGoalAngle = AngleNormalize360Accurate( fAngle );
}

/*
=================
Sentient_ClearGoalAngle
=================
*/
void Sentient_ClearGoalAngle( sentient_t *self ) {
	self->fGoalAngle = -1.0f;
}

/*
=================
Sentient_SetGoalAngleTolerance
=================
*/
void __stdcall Sentient_SetGoalAngleTolerance( sentient_t *self, float fTolerance ) {
	fTolerance = fabs( fTolerance );
	if ( 180.0f < fTolerance ) {
		self->fGoalAngleTolerance = 180.0f;
	} else {
		self->fGoalAngleTolerance = fTolerance;
	}
}

/*
=================
Sentient_HasGoalAngle
=================
*/
qboolean Sentient_HasGoalAngle( sentient_t *self ) {
	if ( self->fGoalAngle == -1.0f ) {
		return qfalse;
	}
	return qtrue;
}

/*
=================
Sentient_AngleSatisfiesGoal
=================
*/
qboolean __stdcall Sentient_AngleSatisfiesGoal( sentient_t *self, float fAngle ) {
	float fDelta;

	if ( !Sentient_HasGoalAngle( self ) ) {
		return qtrue;
	}

	fDelta = AngleSubtract( self->fGoalAngle, fAngle );
	if ( fDelta >= -self->fGoalAngleTolerance && fDelta <= self->fGoalAngleTolerance ) {
		return qtrue;
	}
	return qfalse;
}

/*
=================
Sentient_SetEnemy

With bNotify the team hears about the enemy once it has been held for a
second
=================
*/
void Sentient_SetEnemy( sentient_t *self, sentient_t *enemy, qboolean bNotify ) {
	actor_t *actor;

	if ( bNotify && self->iEnemyNotifyTime && level.time >= self->iEnemyNotifyTime ) {
		Actor_BroadcastPointEvent( self->ent, AI_EV_NEW_ENEMY, 1 << self->eTeam, self->ent->r.currentOrigin, 0 );
		self->iEnemyNotifyTime = 0;
	}

	if ( self->pEnemy == enemy ) {
		return;
	}

	if ( bNotify && self->iEnemyNotifyTime && self->pEnemy ) {
		Actor_BroadcastTeamEvent( self, AI_EV_NEW_ENEMY );
		self->iEnemyNotifyTime = 0;
	}

	if ( self->pEnemy ) {
		self->pEnemy->iAttackerCount--;
	}

	if ( enemy ) {
		enemy->iAttackerCount++;
		self->iEnemyNotifyTime = level.time + 1000;
	} else {
		self->iEnemyNotifyTime = 0;
	}

	self->pEnemy = enemy;

	if ( self->eTeam == TEAM_ALLIES ) {
		actor = self->ent->actor;
		if ( actor && actor->iSubStateHoldTime < level.time + 500 ) {
			actor->iSubStateHoldTime = level.time + 500;
		}
	}
}

/*
=================
Sentient_FirstSentient
=================
*/
sentient_t *Sentient_FirstSentient( int iTeamFlags ) {
	int i;

	for ( i = 0; i < MAX_SENTIENTS; i++ ) {
		if ( level.sentients[i].iUseTime >= 0 && ( ( 1 << level.sentients[i].eTeam ) & iTeamFlags ) ) {
			return &level.sentients[i];
		}
	}
	return NULL;
}

/*
=================
Sentient_NextSentient
=================
*/
sentient_t *Sentient_NextSentient( sentient_t *pPrevSentient, int iTeamFlags ) {
	int i;

	for ( i = pPrevSentient - level.sentients + 1; i < MAX_SENTIENTS; i++ ) {
		if ( level.sentients[i].iUseTime >= 0 && ( ( 1 << level.sentients[i].eTeam ) & iTeamFlags ) ) {
			return &level.sentients[i];
		}
	}
	return NULL;
}

/*
=================
Sentient_NameForTeam
=================
*/
const char *Sentient_NameForTeam( team_t eTeam ) {
	static const char *sentientTeamNames[] = { "invalid", "axis", "allies", "neutral", "dead" };

	return sentientTeamNames[eTeam];
}

/*
=================
Sentient_SetTeam
=================
*/
void Sentient_SetTeam( sentient_t *self, team_t eTeam ) {
	if ( self->eTeam != eTeam ) {
		self->eTeam = eTeam;
	}
}

/*
=================
Sentient_SetDesiredChainNode

A node with a radius also sets the goal radius
=================
*/
void Sentient_SetDesiredChainNode( sentient_t *self, pathnode_t *node ) {
	actor_t *actor;

	if ( self->pDesiredChainPos != node ) {
		if ( self->pClaimedNode && self->pClaimedNode == self->pDesiredChainPos ) {
			actor = self->ent->actor;
			if ( actor && actor->eSimulatedState[0] != AIS_COVER && actor->eSimulatedState[0] != AIS_GRENADE ) {
				Path_RelinquishNodeTemporarily( self->pClaimedNode, self );
				self->pClaimedNode = NULL;
			}
		}
		self->pDesiredChainPos = node;
	}

	if ( node && node->fRadius != 0 ) {
		Sentient_SetGoalRadius( self->ent->sentient, node->fRadius );
	}
}

/*
=================
Sentient_ClaimChainNode
=================
*/
void Sentient_ClaimChainNode( sentient_t *self ) {
	if ( self->pDesiredChainPos == self->pClaimedNode ) {
		return;
	}
	if ( !self->pDesiredChainPos ) {
		return;
	}
	if ( !Path_CanClaimChainNode( self->pDesiredChainPos, self ) ) {
		return;
	}
	Sentient_ClaimNode( self, self->pDesiredChainPos );
}

/*
=================
Sentient_ClaimNode
=================
*/
void Sentient_ClaimNode( sentient_t *self, pathnode_t *node ) {
	if ( self->pClaimedNode == node ) {
		return;
	}

	if ( self->pClaimedNode ) {
		Path_RelinquishNodeTemporarily( self->pClaimedNode, self );
	}
	self->pClaimedNode = node;
	if ( self->pClaimedNode ) {
		Path_ClaimNode( self->pClaimedNode, self );
	}
}

/*
=================
Sentient_NodeClaimRevoked
=================
*/
void __stdcall Sentient_NodeClaimRevoked( sentient_t *self, pathnode_t *node ) {
	Actor_NodeClaimRevoked( self->ent->actor );
}

/*
=================
Sentient_UpdatePlayerTrail
=================
*/
void Sentient_UpdatePlayerTrail( playerState_t *ps ) {
	vec3_t vEyePos;

	if ( level.time - playerTrail.lastTime <= g_playerTrailTime.integer ) {
		return;
	}

	playerTrail.lastTime = level.time;
	playerTrail.index = ( playerTrail.index + 1 ) % PLAYER_TRAIL_SIZE;
	Sentient_GetEyePosition( g_entities[ps->clientNum].sentient, vEyePos );
	VectorCopy( vEyePos, playerTrail.pos[playerTrail.index] );
	playerTrail.time[playerTrail.index] = level.time;
}

/*
=================
Sentient_WriteGlob
=================
*/
void Sentient_WriteGlob( void ) {
	trap_SaveWrite( &playerTrail, sizeof( playerTrail ) );
}

/*
=================
Sentient_ReadGlob
=================
*/
void Sentient_ReadGlob( void ) {
	G_LoadRead( &playerTrail, sizeof( playerTrail ) );
}

/*
=================
Sentient_GetTrailPos

The player's eye one sample ago; anyone else's eye now
=================
*/
void Sentient_GetTrailPos( sentient_t *self, vec3_t vPosOut, int *piTimeOut ) {
	int index;

	if ( self->ent->client ) {
		index = playerTrail.index - 1;
		if ( index < 0 ) {
			index = PLAYER_TRAIL_SIZE - 1;
		}
		VectorCopy( playerTrail.pos[index], vPosOut );
		*piTimeOut = playerTrail.time[index];
	} else {
		Sentient_GetEyePosition( self, vPosOut );
		*piTimeOut = level.time;
	}
}

/*
=================
G_InitSentients
=================
*/
void G_InitSentients( void ) {
	int i;

	memset( &playerTrail, 0, sizeof( playerTrail ) );
	iSentientFreeTime = -1;
	for ( i = 0; i < MAX_SENTIENTS; i++ ) {
		level.sentients[i].iUseTime = -1;
	}
}
