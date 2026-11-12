// actor_animscripted.cpp -- the scripted and custom animation states

#include "g_local.h"

/*
=================
Actor_ScriptedAnim_Start
=================
*/
ai_state_t __fastcall Actor_ScriptedAnim_Start( actor_t *self, ai_state_t ePrevState ) {
	Actor_ClearPath( self );
	self->bForceAnimScriptRestart = qtrue;
	return AIS_INVALID;
}

/*
=================
Actor_ScriptedAnim_Finish
=================
*/
void __fastcall Actor_ScriptedAnim_Finish( actor_t *self, ai_state_t eNextState ) {
	gentity_t *ent;

	ent = self->ent;
	if ( ent->scripted ) {
		MT_Free( ent->scripted, sizeof( animscripted_t ) );
		ent->scripted = NULL;
	}
}

/*
=================
Actor_ScriptedAnim_Think

The animscripted() animation moves the actor
=================
*/
int __fastcall Actor_ScriptedAnim_Think( actor_t *self ) {
	gentity_t *ent;

	self->pszDebugInfo = "animscripted";
	Actor_AnimScripted( self );
	Actor_UpdateAnimScript( self, !self->bForceAnimScriptRestart );

	if ( Actor_DoesAnimScriptExist( self ) && Actor_IsAnimScriptAlive( self ) ) {
		ent = self->ent;
		G_Animscripted_Think( ent );
		if ( !ent->scripted ) {
			Actor_PopState( self );
			return 1;
		}

		Actor_PreThink( self, qtrue );
		Actor_SetDesiredAngles( &self->CodeOrient, ent->r.currentAngles[0], ent->r.currentAngles[1] );
		VectorClear( self->Physics.vVelocity );
		VectorClear( self->Physics.vWishDelta );
		G_DoTouchTriggers( self->ent, self->ent->r.currentOrigin );
		G_TouchVehicles( self->ent, self->ent->r.currentOrigin );
		return 0;
	}

	if ( self->eSimulatedState[self->simulatedStateLevel] == AIS_SCRIPTEDANIM ) {
		Actor_PopState( self );
	}
	return 1;
}

/*
=================
Actor_CustomAnim_Start
=================
*/
ai_state_t __fastcall Actor_CustomAnim_Start( actor_t *self, ai_state_t ePrevState ) {
	Actor_ClearPath( self );
	self->bForceAnimScriptRestart = qtrue;
	return AIS_INVALID;
}

/*
=================
Actor_CustomAnim_Think

The animcustom script runs until it ends
=================
*/
int __fastcall Actor_CustomAnim_Think( actor_t *self ) {
	self->pszDebugInfo = "animcustom";
	Actor_AnimSpecific( self, &self->AnimScriptSpecific, AI_ANIM_USE_BOTH_DELTAS, qtrue );
	Actor_UpdateAnimScript( self, !self->bForceAnimScriptRestart );

	if ( Actor_DoesAnimScriptExist( self ) && Actor_IsAnimScriptAlive( self ) ) {
		Actor_PreThink( self, qtrue );
		Actor_UpdateOriginAndAngles( self );
		return 0;
	}

	Actor_PopState( self );
	return 1;
}
