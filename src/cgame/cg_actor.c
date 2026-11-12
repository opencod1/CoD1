// cg_actor.c -- actors drawn from the local server's entities
// The game owns the actor DObjs; the client game only bends them over while
// they lie prone, and draws them with a blob shadow.

#include "cg_local.h"

extern const vec4_t colorRed;

void            PitchToQuaternion( float q[4], float degrees );
void            RollToQuaternion( float degrees, float q[4] );

#define SHADOW_DISTANCE         128

/*
===============
CG_Actor_DoControllers

Tilt tag_origin with the actor's prone transition
===============
*/
void CG_Actor_DoControllers( centity_t *cent, int *partBits ) {
	DObj                *obj;
	actor_prone_info_t  *pInfo;
	DObjAnimMat         *rotTrans;
	int                 boneIndex;
	float               fraction;
	vec4_t              pitch, roll;

	obj = trap_GetDObj( cent->currentState.number );
	pInfo = trap_GetActorProneInfo( cent->currentState.number );
	if ( !pInfo ) {
		return;
	}
	if ( !BG_ActorIsProne( pInfo, cg.time ) && !pInfo->bCorpseOrientation ) {
		return;
	}

	boneIndex = trap_DObjGetBoneIndex( obj, "tag_origin" );
	if ( boneIndex < 0 ) {
		Com_Printf( "actor (entnum %d) does not have a tag_origin\n", cent->currentState.number );
		return;
	}

	if ( !trap_DObjSetRotTransIndex( obj, partBits, boneIndex ) ) {
		return;
	}

	rotTrans = &trap_DObjGetRotTransArray( obj )[boneIndex];

	fraction = BG_GetActorProneFraction( pInfo, cg.time );
	if ( pInfo->bCorpseOrientation ) {
		PitchToQuaternion( pitch, fraction * pInfo->fTorsoPitch );
		RollToQuaternion( fraction * pInfo->fWaistPitch, roll );
		QuatMultiply( roll, pitch, rotTrans->quat );
		rotTrans->weight = 0;
		rotTrans->trans[0] = 0;
		rotTrans->trans[1] = 0;
		rotTrans->trans[2] = fraction * pInfo->fBodyHeight;
	} else {
		PitchToQuaternion( rotTrans->quat, fraction * pInfo->fTorsoPitch );
		rotTrans->weight = 0;
		rotTrans->trans[0] = 0;
		rotTrans->trans[1] = 0;
		rotTrans->trans[2] = fraction * pInfo->fBodyHeight;
	}
}

/*
===============
CG_ActorShadow

Returns qfalse if the actor is too high above the ground for a shadow
===============
*/
static qboolean CG_ActorShadow( centity_t *cent ) {
	vec3_t      end, mins = { -15, -15, 0 }, maxs = { 15, 15, 2 };
	trace_t     trace;
	float       alpha;

	if ( !cg_shadows.integer ) {
		return qfalse;
	}

	// send a trace down from the actor to the ground
	VectorCopy( cent->lerpOrigin, end );
	end[2] -= SHADOW_DISTANCE;

	trap_CM_BoxTrace( &trace, cent->lerpOrigin, end, mins, maxs, 0, MASK_CLIENTSOLID | CONTENTS_NOSTUCK_MASK );

	// no shadow if too high
	if ( trace.fraction == 1.0 || trace.startsolid || trace.allsolid ) {
		return qfalse;
	}

	if ( cg_shadows.integer != 1 ) {
		return qtrue;
	}

	// fade the shadow out with height
	alpha = 1.0f - trace.fraction;

	CG_ImpactMark( cgs.media.shadowMarkShader, trace.endpos, trace.normal,
				   cent->lerpAngles[YAW], alpha, alpha, alpha, 1, qfalse, 24, qtrue, 0 );

	return qtrue;
}

/*
===============
CG_Actor
===============
*/
void CG_Actor( centity_t *cent ) {
	refEntity_t     ent;
	DObj            *obj;
	vec3_t          lightingOrigin;

	if ( cent->currentState.eFlags & EF_NODRAW ) {
		return;
	}

	obj = trap_GetDObj( cent->currentState.number );
	if ( !obj ) {
		return;
	}

	memset( &ent, 0, sizeof( ent ) );

	VectorCopy( cent->lerpOrigin, lightingOrigin );
	VectorCopy( cent->lerpOrigin, ent.origin );
	lightingOrigin[2] += 32.0f;
	VectorCopy( lightingOrigin, ent.lightingOrigin );
	ent.renderfx = RF_LIGHTING_ORIGIN;
	VectorCopy( ent.origin, ent.oldorigin );

	AnglesToAxis( cent->lerpAngles, ent.axis );

	ent.reType = RT_DOBJ;
	ent.dobj = obj;
	ent.owner = cent;

	if ( cent->currentState.eFlags & 0x80 ) {
		ent.renderfx |= 0x20;
	}

	trap_R_AddRefEntityToScene( &ent );

	CG_ActorShadow( cent );
}

/*
===============
CG_ActorSpawner

Spawners are drawn as a debug box the size of an actor
===============
*/
void CG_ActorSpawner( centity_t *cent ) {
	vec3_t mins, maxs;

	VectorCopy( cent->lerpOrigin, mins );
	mins[0] -= 16;
	mins[1] -= 16;
	VectorCopy( cent->lerpOrigin, maxs );
	maxs[0] += 16;
	maxs[1] += 16;
	maxs[2] += 72;

	CG_DebugBox( mins, maxs, colorRed, qtrue, 0 );
}
