// actor_negotiation.cpp -- AIS_NEGOTIATION: a negotiation node's animscript
// carries the actor over an obstacle on its path

#include "g_local.h"

/*
=================
Actor_Negotiation_Start
=================
*/
ai_state_t __fastcall Actor_Negotiation_Start( actor_t *self, ai_state_t ePrevState ) {
	self->CodeOrient.eMode = AI_ORIENT_DONT_CHANGE;
	self->eTraverseMode = AI_TRAVERSE_NOGRAVITY;
	return AIS_INVALID;
}

/*
=================
Actor_Negotiation_Think
=================
*/
int __fastcall Actor_Negotiation_Think( actor_t *self ) {
	ai_animmode_t eAnimMode;

	eAnimMode = AI_ANIM_USE_BOTH_DELTAS_NOGRAVITY;
	if ( self->eTraverseMode == AI_TRAVERSE_GRAVITY ) {
		eAnimMode = AI_ANIM_USE_BOTH_DELTAS;
	} else if ( self->eTraverseMode == AI_TRAVERSE_NOCLIP ) {
		eAnimMode = AI_ANIM_USE_BOTH_DELTAS_NOCLIP;
	}
	Actor_AnimSpecific( self, &self->AnimScriptSpecific, eAnimMode, qtrue );
	Actor_UpdateAnimScript( self, qtrue );

	if ( self->animScriptThread && Scr_IsThreadAlive( self->animScriptThread ) ) {
		self->pszDebugInfo = "negotiation";
		Actor_PreThink( self, qtrue );
		Actor_UpdateOriginAndAngles( self );
		return 0;
	}

	// over the obstacle: path on to the goal from here
	Actor_ClearPath( self );
	self->Path.flags |= PF_KEEP_LOOKAHEAD;
	Actor_FindPath( self, self->Path.vFinalGoal, 0, qfalse, qtrue );
	self->Path.flags |= PF_KEEP_LOOKAHEAD;
	Actor_PopState( self );
	return 1;
}
