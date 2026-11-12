// actor_death.cpp -- AIS_DEATH: the death animscript plays, then the body
// becomes a corpse

#include "g_local.h"

/*
=================
Actor_Death_Start
=================
*/
ai_state_t __fastcall Actor_Death_Start( actor_t *self, ai_state_t ePrevState ) {
	if ( self->eAnimMode != AI_ANIM_NOPHYSICS && !self->ent->tagInfo
		 && !BG_ActorIsProne( &self->ProneInfo, level.time ) ) {
		// the corpse lies down along the ground
		self->ProneInfo.iProneTime = level.time;
		self->ProneInfo.bCorpseOrientation = qtrue;
		self->ProneInfo.iProneTrans = 500;
		self->ProneInfo.fTorsoPitch = 0;
		self->ProneInfo.fWaistPitch = 0;
		Actor_OrientCorpseToGround( self->ent, qfalse );
	}

	Actor_SetSubState( self, 400 );
	return AIS_INVALID;
}

/*
=================
Actor_Death_Cleanup

The actor stops being a sentient
=================
*/
static void Actor_Death_Cleanup( actor_t *self ) {
	Actor_BroadcastPointEvent( self->sentient->ent, AI_EV_DEATH, 1 << self->sentient->eTeam,
							   self->sentient->ent->r.currentOrigin, 0 );

	// let go of a grenade being thrown back
	if ( self->pGrenade && self->pGrenade->activator == self->ent ) {
		if ( self->pGrenade->r.svFlags & SVF_NOCLIENT ) {
			Actor_Grenade_Detach( self );
			trap_LinkEntity( self->pGrenade );
		}
		self->pGrenade->activator = NULL;
	}

	Sentient_Dissociate( self->sentient );
	Actor_ClearPath( self );
}

/*
=================
Actor_Death_Think
=================
*/
int __fastcall Actor_Death_Think( actor_t *self ) {
	self->pszDebugInfo = "death";

	if ( self->eSubState == 400 && level.time - self->iSubStateTime >= 750 ) {
		Actor_Death_Cleanup( self );
		Actor_SetSubState( self, 401 );
	}

	if ( self->pAnimScriptFunc == &g_scr_data.anim.death && !Actor_IsAnimScriptAlive( self ) ) {
		if ( self->eSubState == 400 ) {
			Actor_Death_Cleanup( self );
		}
		return 2;
	}

	self->CodeOrient.eMode = AI_ORIENT_DONT_CHANGE;
	Actor_AnimDeath( self );
	Actor_PostThink( self );

	if ( self->ProneInfo.bCorpseOrientation ) {
		Actor_OrientCorpseToGround( self->ent, qtrue );
	}

	if ( level.time >= self->iStateTime + 500 ) {
		self->ent->r.contents = CONTENTS_CORPSE;
		trap_LinkEntity( self->ent );
	}
	return 0;
}
