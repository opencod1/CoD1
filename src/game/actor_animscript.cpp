// actor_animscript.cpp -- the animscript thread that animates an actor: the
// states ask for a script and an anim mode every think, Actor_UpdateAnimScript
// restarts the thread when the script changes

#include "g_local.h"

/*
=================
Actor_InitAnim
=================
*/
void __stdcall Actor_InitAnim( actor_t *self ) {
}

/*
=================
Actor_IsAnimScriptAlive
=================
*/
qboolean Actor_IsAnimScriptAlive( actor_t *self ) {
	unsigned short thread;

	thread = self->animScriptThread;
	return Scr_IsThreadAlive( thread ) != 0;
}

/*
=================
Actor_DoesAnimScriptExist
=================
*/
qboolean Actor_DoesAnimScriptExist( actor_t *self ) {
	return self->animScriptThread != 0;
}

/*
=================
Actor_KillAnimScript
=================
*/
void Actor_KillAnimScript( actor_t *self ) {
	if ( !self->animScriptThread ) {
		return;
	}

	if ( Scr_IsSystemActive( 1 ) ) {
		Scr_Notify( self->ent, scr_const.killanimscript, 0 );
		Scr_FreeThread( self->animScriptThread );
	}
	self->animScriptThread = 0;
}

/*
=================
Actor_UpdateAnimScript

Starts the animscript the state asked for this think, if it isn't the one
running already
=================
*/
void __stdcall Actor_UpdateAnimScript( actor_t *self, bool bScripted ) {
	if ( self->eAnimMode != self->eDesiredAnimMode ) {
		self->eAnimMode = self->eDesiredAnimMode;
		if ( self->eAnimMode == AI_ANIM_MOVE_CODE ) {
			Actor_ClearMoveHistory( self );
			self->ent->flags &= ~( FL_DODGE_LEFT | FL_DODGE_RIGHT );
		}
	}
	self->bUseGoalWeight = self->bDesiredUseGoalWeight;

	if ( self->bForceAnimScriptRestart || self->pAnimScriptFunc != self->pDesiredAnimScriptFunc ) {
		self->bForceAnimScriptRestart = qfalse;
		self->ScriptOrient.eMode = 0;
		self->bGrenadeTossValid = qfalse;
		self->eScriptSetAnimMode = AI_ANIM_UNKNOWN;
		self->ent->flags &= ~FL_NO_AI_PHYSICS;

		// a new script ends the critical section
		if ( self->eSimulatedState[self->simulatedStateLevel] == AIS_CRITICAL_SECTION ) {
			Actor_PopState( self );
		}

		Actor_KillAnimScript( self );
		Scr_SetString( &self->scriptState, 0 );
		Scr_SetString( &self->stateChangeReason, 0 );

		self->pAnimScriptFunc = self->pDesiredAnimScriptFunc;
		Scr_SetTime( level.previousTime );
		self->animScriptThread = Scr_ExecEntThread( self->ent, self->pDesiredAnimScriptFunc->func, 0 );
		G_XAnimUpdateEnt( self->ent );
		Scr_SetTime( level.time );
	}

	self->pLastAnimScriptFunc = self->pDesiredAnimScriptFunc;
	self->eLastAnimMode = self->eDesiredAnimMode;
	self->pDesiredAnimScriptFunc = NULL;
	self->eDesiredAnimMode = AI_ANIM_UNKNOWN;
}

/*
=================
Actor_AnimDontChange
=================
*/
void Actor_AnimDontChange( actor_t *self ) {
	self->pDesiredAnimScriptFunc = self->pAnimScriptFunc;
	self->eDesiredAnimMode = self->eAnimMode;
	self->bDesiredUseGoalWeight = self->bUseGoalWeight;
}

/*
=================
Actor_AnimForceRestart
=================
*/
void Actor_AnimForceRestart( actor_t *self ) {
	self->bForceAnimScriptRestart = qtrue;
}

/*
=================
Actor_AnimMoveAway

Walks out of the way while still moving, else plays the script
=================
*/
void __stdcall Actor_AnimMoveAway( actor_t *self, scr_animscript_t *pAnimScriptFunc ) {
	self->pDesiredAnimScriptFunc = self->Physics.vVelocity[0] * self->Physics.vVelocity[0]
									 + self->Physics.vVelocity[1] * self->Physics.vVelocity[1] < 1.0f
								   ? pAnimScriptFunc : &g_scr_data.anim.walk;
	self->eDesiredAnimMode = AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS;
	self->bDesiredUseGoalWeight = qfalse;
}

/*
=================
Actor_AnimStop
=================
*/
void Actor_AnimStop( actor_t *self, scr_animscript_t *pAnimScriptFunc ) {
	Actor_CheckCollisions( self );
	if ( !self->pCloseEnt ) {
		self->pDesiredAnimScriptFunc = pAnimScriptFunc;
		self->eDesiredAnimMode = AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS;
		self->bDesiredUseGoalWeight = qfalse;
	} else {
		Actor_AnimMoveAway( self, pAnimScriptFunc );
	}
}

/*
=================
Actor_AnimWalk
=================
*/
void __stdcall Actor_AnimWalk( actor_t *self, scr_animscript_t *pAnimScriptFunc ) {
	if ( self->Path.iPathEndTime && self->Path.iPathEndTime - level.time < 200 ) {
		self->pDesiredAnimScriptFunc = pAnimScriptFunc;
	} else {
		self->pDesiredAnimScriptFunc = &g_scr_data.anim.walk;
	}
	self->eDesiredAnimMode = AI_ANIM_MOVE_CODE;
	self->bDesiredUseGoalWeight = qfalse;
}

/*
=================
Actor_AnimTryWalk
=================
*/
void __stdcall Actor_AnimTryWalk( actor_t *self, scr_animscript_t *pAnimScriptFunc ) {
	if ( !self->pCloseEnt ) {
		Actor_AnimWalk( self, pAnimScriptFunc );
	} else {
		Actor_AnimMoveAway( self, &g_scr_data.anim.stop );
	}
}

/*
=================
Actor_AnimRun
=================
*/
void __stdcall Actor_AnimRun( actor_t *self, scr_animscript_t *pAnimScriptFunc ) {
	if ( self->Path.iPathEndTime && self->Path.iPathEndTime - level.time < 200 ) {
		self->pDesiredAnimScriptFunc = pAnimScriptFunc;
	} else {
		self->pDesiredAnimScriptFunc = &g_scr_data.anim.run;
	}
	self->eDesiredAnimMode = AI_ANIM_MOVE_CODE;
	self->bDesiredUseGoalWeight = qfalse;
}

/*
=================
Actor_AnimTryRun
=================
*/
void __stdcall Actor_AnimTryRun( actor_t *self, scr_animscript_t *pAnimScriptFunc ) {
	if ( !self->pCloseEnt ) {
		Actor_AnimRun( self, pAnimScriptFunc );
	} else {
		Actor_AnimMoveAway( self, &g_scr_data.anim.stop );
	}
}

/*
=================
Actor_AnimCombat
=================
*/
void Actor_AnimCombat( actor_t *self ) {
	self->pDesiredAnimScriptFunc = &g_scr_data.anim.combat;
	self->eDesiredAnimMode = AI_ANIM_USE_BOTH_DELTAS;
	self->bDesiredUseGoalWeight = qfalse;
}

/*
=================
Actor_AnimReacquire
=================
*/
void Actor_AnimReacquire( actor_t *self ) {
	if ( self->ent->sentient->eTeam == TEAM_ALLIES && self->pLastAnimScriptFunc ) {
		self->pDesiredAnimScriptFunc = self->pLastAnimScriptFunc;
	} else {
		self->pDesiredAnimScriptFunc = &g_scr_data.anim.reacquire;
	}
	self->eDesiredAnimMode = AI_ANIM_USE_POS_DELTAS;
	self->bDesiredUseGoalWeight = qfalse;
}

/*
=================
Actor_AnimPain
=================
*/
void Actor_AnimPain( actor_t *self ) {
	self->pDesiredAnimScriptFunc = &g_scr_data.anim.pain;
	self->eDesiredAnimMode = AI_ANIM_USE_BOTH_DELTAS;
	self->bDesiredUseGoalWeight = qfalse;
}

/*
=================
Actor_AnimDeath
=================
*/
void Actor_AnimDeath( actor_t *self ) {
	Actor_AnimSpecific( self, &g_scr_data.anim.death, AI_ANIM_USE_BOTH_DELTAS, qfalse );
}

/*
=================
Actor_AnimSpecific

The script's "animMode" overrides the mode
=================
*/
void __stdcall Actor_AnimSpecific( actor_t *self, scr_animscript_t *pAnimScriptFunc, ai_animmode_t eAnimMode,
						 qboolean bUseGoalWeight ) {
	self->pDesiredAnimScriptFunc = pAnimScriptFunc;
	if ( self->eScriptSetAnimMode ) {
		self->eDesiredAnimMode = self->eScriptSetAnimMode;
	} else {
		self->eDesiredAnimMode = eAnimMode;
	}
	self->bDesiredUseGoalWeight = bUseGoalWeight;
}

/*
=================
Actor_AnimScripted
=================
*/
void Actor_AnimScripted( actor_t *self ) {
	self->pDesiredAnimScriptFunc = &g_scr_data.anim.scripted;
	self->eDesiredAnimMode = AI_ANIM_USE_BOTH_DELTAS;
	self->bDesiredUseGoalWeight = true;
}
