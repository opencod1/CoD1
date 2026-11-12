// actor_generic.cpp -- the default state handlers of AIFuncTable

#include "g_local.h"

/*
=================
Actor_Generic_Init
=================
*/
void __fastcall Actor_Generic_Init( actor_t *self ) {
}

/*
=================
Actor_Generic_Finish
=================
*/
void __fastcall Actor_Generic_Finish( actor_t *self, ai_state_t eNextState ) {
}

/*
=================
Actor_Generic_Suspend

A state without its own suspend handler finishes
=================
*/
void __fastcall Actor_Generic_Suspend( actor_t *self, ai_state_t eNextState ) {
	AIFuncTable[self->eState[self->stateLevel]].pfnFinish( self, eNextState );
}

/*
=================
Actor_Generic_Resume

A state without its own resume handler starts over
=================
*/
ai_state_t __fastcall Actor_Generic_Resume( actor_t *self, ai_state_t ePrevState ) {
	return AIFuncTable[self->eState[self->stateLevel]].pfnStart( self, ePrevState );
}

/*
=================
Actor_Generic_InterruptPoint
=================
*/
void __fastcall Actor_Generic_InterruptPoint( actor_t *self ) {
	G_DPrintf( "^3WARNING: Actor_Generic_InterruptPoint was called... is this intended?\n" );
}

/*
=================
Actor_Generic_Pain
=================
*/
void __fastcall Actor_Generic_Pain( actor_t *self, gentity_t *pAttacker, int iDamage, const float *vPoint,
									int iMod, const float *vDir, int hitLoc ) {
}

/*
=================
Actor_Generic_Touch

Bumping into the player drops the current path
=================
*/
void __fastcall Actor_Generic_Touch( actor_t *self, gentity_t *pOther ) {
	if ( pOther->s.number == self->Physics.iHitEntnum && level.gentities[self->Physics.iHitEntnum].client ) {
		Actor_ClearPath( self );
	}
}
