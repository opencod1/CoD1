// g_actor_prone.cpp -- the actors' prone state: going down, getting up and the
// prone info the client game reads for actors and their corpses

#include "g_local.h"

/*
=================
G_GetActorProneInfo
=================
*/
actor_prone_info_t *G_GetActorProneInfo( actor_t *actor ) {
	return &actor->ProneInfo;
}

/*
=================
G_GetActorProneInfoFromEntNum
=================
*/
actor_prone_info_t *G_GetActorProneInfoFromEntNum( int entnum ) {
	gentity_t *ent;

	ent = &g_entities[entnum];
	if ( !ent->actor ) {
		if ( ent->s.eType == ET_ACTOR_CORPSE ) {
			return &g_scr_data.actorCorpseInfo[G_GetActorCorpseIndex( ent )].proneInfo;
		}
		return NULL;
	}
	return G_GetActorProneInfo( ent->actor );
}

/*
=================
G_GetClientActorProneInfoFromEntNum
=================
*/
actor_prone_info_t *G_GetClientActorProneInfoFromEntNum( int entnum ) {
	return &level.actorProneInfo[level.actorInfoIndex[entnum]];
}

/*
=================
G_InitActorProneInfo
=================
*/
void G_InitActorProneInfo( actor_t *actor ) {
	memset( &actor->ProneInfo, 0, sizeof( actor->ProneInfo ) );
}

/*
=================
G_ActorEnterProne
=================
*/
void G_ActorEnterProne( actor_t *actor, int iTransTime ) {
	float fFrac;

	if ( BG_ActorIsProne( &actor->ProneInfo, level.time ) ) {
		if ( actor->ProneInfo.iProneTrans && iTransTime != actor->ProneInfo.iProneTrans ) {
			// turn the current transition around
			fFrac = BG_GetActorProneFraction( &actor->ProneInfo, level.time );
			if ( fFrac < 1.0f ) {
				actor->ProneInfo.iProneTime = level.time - (int)( iTransTime * fFrac );
			}
			actor->ProneInfo.iProneTrans = iTransTime;
		}
		return;
	}

	actor->ProneInfo.bCorpseOrientation = qfalse;
	actor->ProneInfo.iProneTime = level.time;
	actor->ProneInfo.iProneTrans = iTransTime;
	actor->bProneOK = BG_CheckProneValid( actor->ent->s.number, actor->ent->r.currentOrigin, actorMaxs[0], 24.0f,
		actor->ent->r.currentAngles[1], &actor->ProneInfo.fBodyHeight, &actor->ProneInfo.fTorsoPitch,
		&actor->ProneInfo.fWaistPitch, qfalse, qtrue, NULL, trap_TraceCapsule, trap_Trace, qtrue );
}

/*
=================
G_ActorExitProne
=================
*/
void G_ActorExitProne( actor_t *actor, int iTransTime ) {
	float fFrac;

	if ( !BG_ActorIsProne( &actor->ProneInfo, level.time ) ) {
		return;
	}

	if ( actor->ProneInfo.iProneTrans && iTransTime != actor->ProneInfo.iProneTrans ) {
		// turn the current transition around
		fFrac = BG_GetActorProneFraction( &actor->ProneInfo, level.time );
		actor->ProneInfo.iProneTime = level.time - (int)( iTransTime * fFrac );
	} else {
		actor->ProneInfo.iProneTime = level.time;
	}
	actor->ProneInfo.iProneTrans = -iTransTime;
}
