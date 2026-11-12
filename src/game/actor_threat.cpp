// actor_threat.cpp -- picking the enemy: every known enemy gets a threat
// score, the highest becomes the actor's enemy

#include "g_local.h"

#define THREAT_NONE         0x80000000  // never an enemy

static const float threatNearDistSqrd = 64 * 64;
static const float threatDistScale = 0.00125f;  // the threat of an enemy at distance 0

/*
===============
Actor_FlagEnemyUnattackable
===============
*/
void Actor_FlagEnemyUnattackable( actor_t *self ) {
	self->sentientInfo[self->sentient->pEnemy - level.sentients].iUnattackableTime = 0x7fffffff;
}

/*
===============
Actor_ForgetEnemy
===============
*/
void Actor_ForgetEnemy( actor_t *self ) {
	self->sentientInfo[self->sentient->pEnemy - level.sentients].iLastKnownPosTime = 0;
}

/*
===============
Actor_CaresAboutInfo

News about a sentient the actor saw a moment ago changes nothing
===============
*/
qboolean __stdcall Actor_CaresAboutInfo( actor_t *self, sentient_t *pOther ) {
	sentient_info_t *pInfo;

	pInfo = &self->sentientInfo[pOther - level.sentients];
	if ( pInfo->iUnattackableTime > level.time ) {
		return qtrue;
	}
	if ( pInfo->iLastKnownPosTime > 0 && level.time - pInfo->iLastKnownPosTime < 2000 ) {
		return qfalse;
	}
	return qtrue;
}

/*
===============
Actor_ThreatFromScariness
===============
*/
int __stdcall Actor_ThreatFromScariness( float fScariness ) {
	int iThreat;

	iThreat = (int)( fScariness * -100.0f );
	if ( iThreat < -500 ) {
		return -500;
	}
	if ( iThreat > 1000 ) {
		return 1000;
	}
	return iThreat;
}

/*
===============
Actor_ThreatFromDistance
===============
*/
int __fastcall Actor_ThreatFromDistance( float fDist ) {
	if ( fDist >= 2000.0f ) {
		return 0;
	}
	return Q_ftol( ( 2000.0f - fDist ) * ( 2000.0f - fDist ) * threatDistScale );
}

/*
===============
Actor_UpdateSingleThreat
===============
*/
static int __stdcall Actor_UpdateSingleThreat( actor_t *self, sentient_t *pOther ) {
	sentient_info_t *pInfo;
	float fDist;
	float fScariness;
	qboolean bVisible;
	qboolean bAware;
	qboolean bFriendlyTimeOut;
	vec3_t vOrigin;
	pathnode_t *pNode;
	pathnode_t *pOtherNode;
	int iThreat;
	int iAttackerCount;
	int iAttackerThreat;
	sentient_t *pEnemy;

	bFriendlyTimeOut = qfalse;
	pInfo = &self->sentientInfo[pOther - level.sentients];
	if ( self->pacifist ) {
		if ( !pInfo->iLastAttackTime || level.time - pInfo->iLastAttackTime >= self->iPacifistWait ) {
			return THREAT_NONE;
		}
	}

	fDist = ( VectorDistance( self->ent->r.currentOrigin, pInfo->vLastKnownPos ) );
	bVisible = pInfo->VisCache.bVisible;
	bAware = bVisible;
	if ( !bAware ) {
		if ( self->sentient->eTeam == TEAM_ALLIES && pOther == self->sentient->pEnemy ) {
			// a friendly keeps after an enemy that is near where it was last seen
			vec3_t vDelta;

			Sentient_GetOrigin( pOther, vOrigin );
			VectorSubtract( pInfo->vLastKnownPos, vOrigin, vDelta );
			if ( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < threatNearDistSqrd ) {
				pNode = Sentient_NearestNode( self->sentient, NULL, NULL, 0 );
				pOtherNode = Sentient_NearestNode( pOther, NULL, NULL, 0 );
				if ( pNode && pOtherNode
					 && ( pNode == pOtherNode
						  || Path_NodeNumsVisible( Path_ConvertNodeToIndex( pNode ), Path_ConvertNodeToIndex( pOtherNode ) ) ) ) {
					bAware = qtrue;
				} else {
					bFriendlyTimeOut = level.time - pInfo->iLastKnownPosTime < 10000;
				}
			} else {
				bFriendlyTimeOut = level.time - pInfo->iLastKnownPosTime < 10000;
			}
		} else {
			bAware = level.time - pInfo->iLastKnownPosTime < 5000;
		}
	}

	if ( bAware || bFriendlyTimeOut ) {
		fScariness = Sentient_GetScarinessForDistance( self->sentient, pOther, fDist );
		fScariness -= Sentient_GetScarinessForDistance( pOther, self->sentient, fDist );
	} else {
		fScariness = 0;
	}

	iThreat = pOther->iThreatBias;
	if ( bVisible ) {
		iThreat += 1000;
	} else if ( bAware ) {
		iThreat += 700;
	} else if ( bFriendlyTimeOut ) {
		iThreat += 400;
	}
	iThreat += Actor_ThreatFromScariness( fScariness ) + Actor_ThreatFromDistance( fDist );

	// enemies others already fight are worth less
	pEnemy = self->sentient->pEnemy;
	if ( pOther == pEnemy ) {
		iAttackerCount = pOther->iAttackerCount - 1;
	} else {
		iAttackerCount = pOther->iAttackerCount;
	}
	if ( self->sentient->eTeam != TEAM_ALLIES ) {
		iAttackerThreat = -100 * iAttackerCount;
		iThreat += iAttackerThreat <= -400 ? -400 : iAttackerThreat;
	}

	// stick with the current enemy
	if ( pOther == pEnemy ) {
		if ( self->sentient->eTeam == TEAM_ALLIES && bAware ) {
			iThreat += 1000;
		} else if ( self->sentient->eTeam == TEAM_ALLIES && bFriendlyTimeOut ) {
			iThreat += 500;
		} else {
			iThreat += 100;
		}
	}

	if ( ai_debugThreat.integer == self->ent->s.number ) {
		G_DPrintf( "%s ent %i, threat %i: dist %.0f, scary %.2f, atk %i posTime %i", pOther == pEnemy ? "^1" : "^7",
				   pOther->ent->s.number, iThreat, fDist, fScariness, iAttackerCount, pInfo->iLastKnownPosTime );
		if ( bVisible ) {
			G_DPrintf( ", vis" );
		} else if ( bAware ) {
			G_DPrintf( ", aware" );
		} else if ( bFriendlyTimeOut ) {
			G_DPrintf( ", friendlyTimeOut" );
		}
		if ( pOther == self->sentient->pEnemy ) {
			G_DPrintf( ", cur" );
		}
		G_DPrintf( "\n" );
	}

	return iThreat;
}

/*
===============
Actor_UpdateThreat

Picks the most threatening enemy.  The favorite enemy always wins;
enemies flagged unattackable only count when bAllowUnattackable, and lose
to any attackable one.
===============
*/
void __stdcall Actor_UpdateThreat( actor_t *self, qboolean bAllowUnattackable ) {
	team_t eEnemyTeam;
	int iTeamFlags;
	int iBestThreat;
	int iThreat;
	sentient_t *pBestEnemy;
	sentient_t *pOther;
	sentient_info_t *pInfo;
	qboolean bUnattackable;
	vec3_t vDelta;

	eEnemyTeam = Sentient_EnemyTeam( self->sentient->eTeam );
	if ( !eEnemyTeam ) {
		return;
	}
	iTeamFlags = 1 << eEnemyTeam;

	if ( ai_debugThreat.integer == self->ent->s.number ) {
		Com_DPrintf( "------------------------------------------------------------\n" );
	}

	iBestThreat = -0x7fffffff;
	pBestEnemy = NULL;
	for ( pOther = Sentient_FirstSentient( iTeamFlags ); pOther; pOther = Sentient_NextSentient( pOther, iTeamFlags ) ) {
		pInfo = &self->sentientInfo[pOther - level.sentients];
		if ( pInfo->iLastKnownPosTime <= 0 ) {
			continue;
		}
		if ( pOther->ent->flags & FL_NOTARGET ) {
			continue;
		}
		if ( pOther->bIgnoreMe ) {
			continue;
		}

		if ( self->sentient->eTeam == TEAM_ALLIES && pOther == self->sentient->pEnemy
			 && ( VectorSubtract( pInfo->vLastKnownFrom, self->ent->r.currentOrigin, vDelta ),
				  vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] < threatNearDistSqrd ) ) {
			bUnattackable = qfalse;
		} else {
			bUnattackable = pInfo->iUnattackableTime > level.time;
			if ( bUnattackable && !bAllowUnattackable ) {
				continue;
			}
		}

		iThreat = Actor_UpdateSingleThreat( self, pOther );
		if ( iThreat == THREAT_NONE ) {
			continue;
		}

		if ( iBestThreat < iThreat || ( bAllowUnattackable && !bUnattackable ) || pOther == self->pFavoriteEnemy ) {
			if ( pOther == self->pFavoriteEnemy ) {
				iBestThreat = 0x7ffffffe;
			} else {
				iBestThreat = iThreat;
			}
			pBestEnemy = pOther;
			bAllowUnattackable = bUnattackable;
		}
	}

	if ( pBestEnemy != self->sentient->pEnemy ) {
		self->iPotentialNodeCount = 0;
	}

	Sentient_SetEnemy( self->sentient, pBestEnemy, qtrue );
}

/*
===============
Actor_CanAttackAll

Clears every unattackable flag
===============
*/
void Actor_CanAttackAll( actor_t *self ) {
	team_t eEnemyTeam;
	int iTeamFlags;
	sentient_t *pOther;

	eEnemyTeam = Sentient_EnemyTeam( self->sentient->eTeam );
	if ( !eEnemyTeam ) {
		return;
	}
	iTeamFlags = 1 << eEnemyTeam;

	for ( pOther = Sentient_FirstSentient( iTeamFlags ); pOther; pOther = Sentient_NextSentient( pOther, iTeamFlags ) ) {
		self->sentientInfo[pOther - level.sentients].iUnattackableTime = 0;
	}
}
