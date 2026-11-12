// actor_critical.cpp -- AIS_CRITICAL_SECTION: enterCriticalSection() keeps the
// running animscript going until leaveCriticalSection(), or 10 seconds

#include "g_local.h"

/*
=================
Actor_CriticalSection_Start
=================
*/
ai_state_t __fastcall Actor_CriticalSection_Start( actor_t *self, ai_state_t ePrevState ) {
	self->iCriticalSectionTime = level.time;
	return AIS_INVALID;
}

/*
=================
Actor_CriticalSection_Think
=================
*/
int __fastcall Actor_CriticalSection_Think( actor_t *self ) {
	int iTime;

	iTime = level.time - self->iCriticalSectionTime;
	if ( iTime > 10000 ) {
		G_DPrintf( "^2Aborting critical section '%s' for actor %i: %.1f seconds exceeded\n",
				   SL_ConvertToString( self->criticalSectionName ), self->ent->s.number, 10000 * 0.001f );
		Actor_PopState( self );
		return 1;
	}

	if ( iTime > 7500 ) {
		G_DPrintf( "^1WARNING: critical section '%s' for actor %i: %.1f seconds exceeded\n",
				   SL_ConvertToString( self->criticalSectionName ), self->ent->s.number, 7500 * 0.001f );
	} else if ( iTime > 5000 ) {
		G_DPrintf( "^3WARNING: critical section '%s' for actor %i: %.1f seconds exceeded\n",
				   SL_ConvertToString( self->criticalSectionName ), self->ent->s.number, 5000 * 0.001f );
	} else if ( iTime > 2500 ) {
		G_DPrintf( "^4WARNING: critical section '%s' for actor %i: %.1f seconds exceeded\n",
				   SL_ConvertToString( self->criticalSectionName ), self->ent->s.number, 2500 * 0.001f );
	}

	self->pszDebugInfo = "critical section";
	Actor_PreThink( self, qtrue );

	// keep the animscript that is running
	Actor_AnimDontChange( self );
	if ( self->eDesiredAnimMode == AI_ANIM_MOVE_CODE && self->Path.wPathLen <= 0 ) {
		self->eDesiredAnimMode = AI_ANIM_USE_BOTH_DELTAS_ZONLY_PHYSICS;
		G_DPrintf( "^4Path movement animation in critical section when path expired; running in place\n" );
	}
	Actor_PostThink( self );
	return 0;
}
