// bg_actor.c -- actor prone state, shared by the game and the client game

#include "bg_public.h"

/*
=================
BG_ActorIsProne

Ends a finished prone transition: a transition out of prone clears the prone state
=================
*/
qboolean BG_ActorIsProne( actor_prone_info_t *pInfo, int iCurrentTime ) {
	if ( pInfo->iProneTime && !pInfo->bCorpseOrientation ) {
		if ( pInfo->iProneTrans ) {
			if ( pInfo->iProneTrans < 0 ) {
				if ( pInfo->iProneTime - pInfo->iProneTrans < iCurrentTime ) {
					pInfo->iProneTime = 0;
					return qfalse;
				}
			} else if ( pInfo->iProneTrans + pInfo->iProneTime < iCurrentTime ) {
				pInfo->iProneTrans = 0;
			}
		}
		return qtrue;
	}
	return qfalse;
}

/*
=================
BG_ActorGoalIsProne
=================
*/
qboolean BG_ActorGoalIsProne( actor_prone_info_t *pInfo ) {
	if ( pInfo->iProneTime && !pInfo->bCorpseOrientation && pInfo->iProneTrans >= 0 ) {
		return qtrue;
	}
	return qfalse;
}

/*
=================
BG_GetActorProneFraction

0 standing, 1 prone, in between while the actor goes down or gets up
=================
*/
float BG_GetActorProneFraction( actor_prone_info_t *pInfo, int iCurrentTime ) {
	if ( !pInfo->iProneTime ) {
		return 0;
	}
	if ( !pInfo->iProneTrans ) {
		return 1.0f;
	}
	if ( pInfo->iProneTrans < 0 ) {
		if ( pInfo->iProneTime - pInfo->iProneTrans < iCurrentTime ) {
			pInfo->iProneTime = 0;
			return 0;
		}
		return 1.0f - (float)( iCurrentTime - pInfo->iProneTime ) / -pInfo->iProneTrans;
	}
	if ( pInfo->iProneTrans + pInfo->iProneTime < iCurrentTime ) {
		pInfo->iProneTrans = 0;
		return 1.0f;
	}
	return (float)( iCurrentTime - pInfo->iProneTime ) / pInfo->iProneTrans;
}
