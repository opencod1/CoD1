// actor_suppression.cpp -- lines of fire that keep an actor in cover

#include "g_local.h"

/*
===============
Actor_PickNewSuppressantEntry

The suppressor's own entry, else the oldest one
===============
*/
static int __stdcall Actor_PickNewSuppressantEntry( actor_t *self, sentient_t *pSuppressor ) {
	int i;
	int iBest;

	iBest = 0;
	for ( i = 0; i < MAX_SUPPRESSION_LINES; i++ ) {
		if ( self->Suppressant[i].pSuppressor == pSuppressor ) {
			return i;
		}
		if ( self->Suppressant[i].iTime < self->Suppressant[iBest].iTime ) {
			iBest = i;
		}
	}

	return iBest;
}

/*
===============
Actor_AddSuppressionLine

A shot from vStart to vEnd went past the actor: the actor stays on its side
of the line.  Friendly fire only stops it from moving.
===============
*/
void __stdcall Actor_AddSuppressionLine( actor_t *self, sentient_t *pSuppressor, const float *vStart, const float *vEnd ) {
	int i;
	vec3_t vPlane;

	if ( !pSuppressor->ent->client && pSuppressor->eTeam != Sentient_EnemyTeam( self->sentient->eTeam ) ) {
		return;
	}

	i = Actor_PickNewSuppressantEntry( self, pSuppressor );
	Sentient_InvalidateNearestNode( self->sentient );
	self->Suppressant[i].iTime = level.time;
	self->Suppressant[i].pSuppressor = pSuppressor;

	vPlane[0] = vStart[1] - vEnd[1];
	vPlane[1] = vEnd[0] - vStart[0];
	vPlane[2] = vPlane[0] * vStart[0] + vPlane[1] * vStart[1];
	if ( vPlane[1] * self->ent->r.currentOrigin[1] + vPlane[0] * self->ent->r.currentOrigin[0] > vPlane[2] ) {
		vPlane[0] = -vPlane[0];
		vPlane[1] = -vPlane[1];
		vPlane[2] = -vPlane[2];
	}
	VectorCopy( vPlane, self->Suppressant[i].clipPlane );

	if ( self->sentient->eTeam == pSuppressor->eTeam ) {
		self->Suppressant[i].movementOnly = qtrue;
		if ( Actor_HasPath( self ) ) {
			Actor_ClearPath( self );
		}
		Scr_Notify( self->ent, scr_const.movesuppressed, 0 );
	} else {
		Scr_AddEntity( pSuppressor->ent );
		Scr_Notify( self->ent, scr_const.suppressed, 1 );
	}
}

/*
===============
Actor_DecaySuppressionLines
===============
*/
void Actor_DecaySuppressionLines( actor_t *self ) {
	int i;
	int iDelta;

	for ( i = 0; i < MAX_SUPPRESSION_LINES; i++ ) {
		iDelta = level.time - self->Suppressant[i].iTime;
		if ( ( self->Suppressant[i].movementOnly && iDelta >= 300 ) || iDelta >= self->iSuppressionWait ) {
			self->Suppressant[i].iTime = 0;
			Sentient_InvalidateNearestNode( self->sentient );
		}
	}
}

/*
===============
Actor_DissociateSuppressor
===============
*/
void Actor_DissociateSuppressor( actor_t *self, sentient_t *pSuppressor ) {
	int i;

	for ( i = 0; i < MAX_SUPPRESSION_LINES; i++ ) {
		if ( self->Suppressant[i].pSuppressor == pSuppressor ) {
			self->Suppressant[i].iTime = 0;
			self->Suppressant[i].pSuppressor = NULL;
			self->Suppressant[i].movementOnly = qfalse;
		}
	}
}

/*
===============
Actor_IsSuppressed
===============
*/
qboolean Actor_IsSuppressed( actor_t *self ) {
	int i;

	for ( i = 0; i < MAX_SUPPRESSION_LINES; i++ ) {
		if ( self->Suppressant[i].iTime && !self->Suppressant[i].movementOnly ) {
			return qtrue;
		}
	}

	return qfalse;
}

/*
===============
Actor_IsMoveSuppressed
===============
*/
qboolean Actor_IsMoveSuppressed( actor_t *self ) {
	int i;

	for ( i = 0; i < MAX_SUPPRESSION_LINES; i++ ) {
		if ( self->Suppressant[i].iTime && self->Suppressant[i].movementOnly ) {
			return qtrue;
		}
	}

	return qfalse;
}

/*
===============
Actor_GetSuppressionPlanes

The 2D planes the actor's paths may not cross; returns their count
===============
*/
int Actor_GetSuppressionPlanes( actor_t *self, float vNormalOut[][2], float *fDistOut ) {
	int i;
	int iPlaneCount;

	iPlaneCount = 0;
	for ( i = 0; i < MAX_SUPPRESSION_LINES; i++ ) {
		if ( self->Suppressant[i].iTime ) {
			vNormalOut[iPlaneCount][0] = self->Suppressant[i].clipPlane[0];
			vNormalOut[iPlaneCount][1] = self->Suppressant[i].clipPlane[1];
			fDistOut[iPlaneCount] = self->Suppressant[i].clipPlane[2];
			iPlaneCount++;
		}
	}

	return iPlaneCount;
}
