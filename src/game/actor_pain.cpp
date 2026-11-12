// actor_pain.cpp -- AIS_PAIN: the pain animscript plays out

#include "g_local.h"

/*
=================
Actor_Pain_Start
=================
*/
ai_state_t __fastcall Actor_Pain_Start( actor_t *self, ai_state_t ePrevState ) {
	self->iPainTime = level.time;
	Actor_ClearPath( self );
	Actor_AnimPain( self );
	Actor_AnimForceRestart( self );
	return AIS_INVALID;
}

/*
=================
Actor_Pain_Finish

The team hears the pain if the attacker wasn't told yet
=================
*/
void __fastcall Actor_Pain_Finish( actor_t *self, ai_state_t eNextState ) {
	if ( self->ent->enemy ) {
		Actor_BroadcastTeamEvent( self->sentient, AI_EV_PAIN );
		self->ent->enemy = NULL;
	}
}

/*
=================
Actor_Pain_Think
=================
*/
int __fastcall Actor_Pain_Think( actor_t *self ) {
	self->pszDebugInfo = "pain";

	if ( level.time > self->iPainTime && !Actor_IsAnimScriptAlive( self ) ) {
		Actor_PopState( self );
		return 1;
	}

	Scr_Notify( self->ent, scr_const.pain, 0 );
	if ( self->ent->enemy && level.time - self->iPainTime >= 500 ) {
		Actor_BroadcastTeamEvent( self->sentient, AI_EV_PAIN );
		self->ent->enemy = NULL;
	}

	Actor_PreThink( self, qtrue );

	Actor_SetOrientMode( self, AI_ORIENT_DONT_CHANGE );
	Actor_AnimPain( self );
	Actor_PostThink( self );
	return 0;
}
