// g_animscripted.cpp -- animscripted(): an entity driven by the deltas of one animation

#include "g_local.h"

/*
==============
G_Animscripted

Start ent playing anim from origin / angles, the deltas of the animation
moving it from there.  A death plant puts the start and the end of the
animation on the ground, and tilts the corpse to the slope it ends up on.
==============
*/
void G_Animscripted( gentity_t *ent, const vec3_t origin, const vec3_t angles, scr_anim_t anim,
					 scr_anim_t root, unsigned short notifyName, qboolean bDeathPlant ) {
	actor_t *actor;
	qboolean bLookAt;
	XAnimTree *tree;
	animscripted_t *scripted;
	vec3_t start;
	vec3_t end;
	trace_t trace;
	vec3_t flatAngles;
	float rot[2];
	vec3_t trans;
	float fDist;
	vec3_t vOrigin;
	vec3_t vAngles;
	vec3_t axis[3];
	vec3_t outAxis[4];
	float fStraightWeight;
	float fWeight;
	scr_anim_t rootAnim;
	float fYaw;

	if ( !( ent->flags & FL_SUPPORTS_ANIMSCRIPTED ) ) {
		Scr_ObjectError( va( "entity (classname: '%s') does not currently support animscripted",
							 SL_ConvertToString( ent->classname ) ) );
	}

	actor = ent->actor;
	if ( actor && actor->fLookAtTurnAngle != 0 && actor->bLookAtSetup ) {
		bLookAt = qtrue;
	} else {
		bLookAt = qfalse;
	}

	tree = GScr_GetEntAnimTree( ent );

	scripted = ent->scripted;
	if ( !scripted ) {
		scripted = (animscripted_t *)MT_Alloc( sizeof( animscripted_t ), 17 );
		ent->scripted = scripted;
	}

	scripted->anim = anim;
	scripted->bStarted = qfalse;
	scripted->root = root;
	scripted->bDeathPlant = bDeathPlant;

	if ( bDeathPlant == qtrue ) {
		// start on the ground
		VectorCopy( origin, start );
		VectorCopy( origin, end );
		start[2] += 36;
		end[2] -= 18;
		trap_TraceCapsule( &trace, start, actorMins, actorMaxs, end, ent->s.number, 0x820011 );
		if ( trace.fraction < 1.0f ) {
			VectorCopy( trace.endpos, scripted->axis[3] );
		} else {
			VectorCopy( origin, scripted->axis[3] );
		}
		scripted->fHeightOfs = 0;

		// the slope of the ground is lerped in, so start level
		VectorCopy( angles, flatAngles );
		flatAngles[PITCH] = 0;
		AnglesToAxis( flatAngles, scripted->axis );

		// find the ground where the animation ends
		trap_XAnimGetAbsDelta( anim, rot, trans, 1.0f );
		fDist = VectorLength( trans );
		MatrixTransformVector43( trans, (const float *)scripted->axis, vOrigin );
		fYaw = RotationToYaw( rot );
		YawToAxis( fYaw, axis );
		MatrixMultiply( axis, scripted->axis, outAxis );
		AxisToAngles( outAxis, vAngles );

		VectorCopy( vOrigin, start );
		VectorCopy( vOrigin, end );
		start[2] = vOrigin[2] + ( fDist + 128 );
		end[2] = vOrigin[2] - ( fDist + 128 );
		trap_TraceCapsule( &trace, start, actorMins, actorMaxs, end, ent->s.number, 0x820011 );
		if ( trace.fraction < 1.0f ) {
			Actor_GetCorpseAngles( ent->s.number, 0x820011, trace.endpos, vAngles[1],
								   &scripted->fEndPitch, &scripted->fEndRoll, NULL );
		} else {
			scripted->fEndPitch = 0;
			scripted->fEndRoll = 0;
		}

		// a short animation tilts as it plays, a long one over the first second
		if ( trap_XAnimGetLengthSeconds( anim ) < 1.0f ) {
			scripted->fOrientLerp = -1.0f;
		} else {
			scripted->fOrientLerp = 0;
		}
	} else {
		VectorCopy( origin, scripted->axis[3] );
		AnglesToAxis( angles, scripted->axis );
	}

	if ( bLookAt ) {
		// hold the head where it is looking
		fStraightWeight = trap_XAnimGetWeight( tree, actor->animLookAtStraight );
		fWeight = trap_XAnimGetWeight( tree, actor->animLookAtLeft );
		if ( fWeight > 0 ) {
			trap_XAnimSetGoalWeightKnob( tree, actor->animLookAtLeft, fWeight, 0.2f, 1.0f, 0, 0 );
		} else {
			fWeight = trap_XAnimGetWeight( tree, actor->animLookAtRight );
			if ( fWeight > 0 ) {
				trap_XAnimSetGoalWeightKnob( tree, actor->animLookAtRight, fWeight, 0.2f, 1.0f, 0, 0 );
			}
		}
		trap_XAnimSetCompleteGoalWeight( tree, actor->animLookAtStraight, fStraightWeight, 0.2f, 1.0f, 0, 0 );

		// clearing the whole tree would clear the look-at too
		rootAnim = trap_XAnimGetRoot( tree );
		if ( root.index != rootAnim.index ) {
			trap_XAnimClearTreeGoalWeightsStrict( tree, root, 0.2f );
		}
	} else {
		trap_XAnimClearTreeGoalWeightsStrict( tree, root, 0.2f );
	}

	trap_XAnimSetCompleteGoalWeight( tree, anim, 1.0f, 0.2f, 1.0f, notifyName, !trap_XAnimIsLooped( anim ) );

	// where the first frame puts the entity
	trap_XAnimCalcAbsDelta( tree, anim, rot, trans );
	MatrixTransformVector43( trans, (const float *)scripted->axis, vOrigin );
	fYaw = RotationToYaw( rot );
	YawToAxis( fYaw, axis );
	MatrixMultiply( axis, scripted->axis, outAxis );
	AxisToAngles( outAxis, vAngles );

	// ease in from where the entity is now
	VectorSubtract( ent->r.currentOrigin, vOrigin, scripted->originError );
	AnglesSubtract( ent->r.currentAngles, vAngles, scripted->anglesError );
}

/*
==============
G_ReduceOriginError

Ease the origin left over from the start of the animation in, at 300 units
per second.
==============
*/
void G_ReduceOriginError( float *origin, float *originError, float maxChange ) {
	float lengthSq;
	float scale;

	lengthSq = DotProduct( originError, originError );
	if ( lengthSq == 0 ) {
		return;
	}

	scale = 1.0f - maxChange * 300.0f / (float)sqrt( lengthSq );
	if ( scale > 0 ) {
		VectorScale( originError, scale, originError );
		VectorAdd( origin, originError, origin );
	} else {
		VectorClear( originError );
	}
}

/*
==============
G_ReduceAnglesError

Ease the angles left over from the start of the animation in, at rate
degrees per second.
==============
*/
void G_ReduceAnglesError( float *angles, float *anglesError, float frameTime, float rate ) {
	float maxChange;
	int i;

	maxChange = frameTime * rate;

	for ( i = 0 ; i < 3 ; i++ ) {
		if ( anglesError[i] == 0 ) {
			continue;
		}

		if ( anglesError[i] > maxChange ) {
			anglesError[i] -= maxChange;
			angles[i] = AngleNormalize360Accurate( anglesError[i] + angles[i] );
		} else if ( -maxChange > anglesError[i] ) {
			anglesError[i] += maxChange;
			angles[i] = AngleNormalize360Accurate( anglesError[i] + angles[i] );
		} else {
			anglesError[i] = 0;
		}
	}
}

/*
==============
G_Animscripted_Think

Place the entity where the animation's delta has taken it, then let the
animation finish.
==============
*/
void G_Animscripted_Think( gentity_t *ent ) {
	animscripted_t *scripted;
	XAnimTree *tree;
	vec3_t origin;
	vec3_t angles;
	float rot[2];
	vec3_t trans;
	vec3_t axis[3];
	vec3_t outAxis[4];
	vec3_t start;
	vec3_t end;
	trace_t trace;
	float lerp;
	float fYaw;
	vec3_t parentAxis[4];
	vec3_t localAxis[4];
	vec3_t linkedAxis[4];

	scripted = ent->scripted;
	if ( !scripted ) {
		return;
	}

	tree = G_GetEntAnimTree( ent );
	if ( !tree || !scripted->anim.index ) {
		MT_Free( scripted, sizeof( animscripted_t ) );
		ent->scripted = NULL;
		return;
	}

	trap_XAnimCalcAbsDelta( tree, scripted->anim, rot, trans );
	MatrixTransformVector43( trans, (const float *)scripted->axis, origin );
	fYaw = RotationToYaw( rot );
	YawToAxis( fYaw, axis );
	MatrixMultiply( axis, scripted->axis, outAxis );
	AxisToAngles( outAxis, angles );

	if ( scripted->bDeathPlant == qtrue ) {
		VectorCopy( origin, start );
		start[2] = origin[2] + scripted->fHeightOfs + 18;
		VectorCopy( origin, end );
		end[2] = scripted->fHeightOfs - 18 + origin[2];

		trap_TraceCapsule( &trace, start, actorMins, actorMaxs, end, ent->s.number, 0x820011 );
		if ( trace.fraction < 1.0f ) {
			scripted->fHeightOfs = trace.endpos[2] - origin[2];
			VectorCopy( trace.endpos, origin );
		}

		if ( scripted->fOrientLerp < 0 ) {
			lerp = trap_XAnimGetTime( tree, scripted->anim );
		} else {
			scripted->fOrientLerp += 0.05f;
			if ( scripted->fOrientLerp > 1.0f ) {
				scripted->fOrientLerp = 1.0f;
			}
			lerp = scripted->fOrientLerp;
		}

		angles[0] += lerp * scripted->fEndPitch;
		angles[2] += lerp * scripted->fEndRoll;
	}

	G_ReduceOriginError( origin, scripted->originError, 0.05f );
	G_ReduceAnglesError( angles, scripted->anglesError, 0.05f, ent->anglelerprate );

	if ( ent->tagInfo ) {
		G_CalcTagParentRelAxis( ent, parentAxis );
		VectorCopy( origin, localAxis[3] );
		AnglesToAxis( angles, localAxis );
		MatrixMultiply43( localAxis, parentAxis, linkedAxis );
		VectorCopy( linkedAxis[3], ent->r.currentOrigin );
		AxisToAngles( linkedAxis, ent->r.currentAngles );
		G_CalcTagAxis( ent, qfalse );
	} else {
		VectorCopy( origin, ent->r.currentOrigin );
		VectorCopy( angles, ent->r.currentAngles );
	}

	if ( !scripted->bStarted ) {
		scripted->bStarted = qtrue;
		return;
	}

	if ( trap_XAnimHasFinished( tree, scripted->anim ) ) {
		trap_XAnimSetCompleteGoalWeight( tree, scripted->anim, 1.0f, 0.2f, 1.0f, 0, 0 );
		scripted->anim.index = 0;
		scripted->anim.tree = 0;
	}
}

/*
==============
GScr_GetStartOrigin

getStartOrigin( origin, angles, anim ): where the animation has to start for
it to end up at origin / angles.
==============
*/
void GScr_GetStartOrigin( void ) {
	vec3_t origin;
	vec3_t angles;
	scr_anim_t anim;
	float rot[2];
	vec3_t trans;
	vec3_t axis[4];
	vec3_t startOrigin;

	Scr_GetVector( 0, origin );
	Scr_GetVector( 1, angles );
	anim = Scr_GetAnim( 2, NULL );

	trap_XAnimGetAbsDelta( anim, rot, trans, 0 );

	VectorCopy( origin, axis[3] );
	AnglesToAxis( angles, axis );
	MatrixTransformVector43( trans, (const float *)axis, startOrigin );

	Scr_AddVector( startOrigin );
}

/*
==============
GScr_GetStartAngles

getStartAngles( origin, angles, anim )
==============
*/
void GScr_GetStartAngles( void ) {
	vec3_t origin;
	vec3_t angles;
	scr_anim_t anim;
	float rot[2];
	vec3_t trans;
	vec3_t axis[4];
	vec3_t rotAxis[3];
	vec3_t startAxis[3];
	vec3_t startAngles;

	Scr_GetVector( 0, origin );
	Scr_GetVector( 1, angles );
	anim = Scr_GetAnim( 2, NULL );

	trap_XAnimGetAbsDelta( anim, rot, trans, 0 );

	VectorCopy( origin, axis[3] );
	AnglesToAxis( angles, axis );
	YawToAxis( RotationToYaw( rot ), rotAxis );
	MatrixMultiply( rotAxis, axis, startAxis );
	AxisToAngles( startAxis, startAngles );

	Scr_AddVector( startAngles );
}

/*
==============
GScr_GetCycleOriginOffset

getCycleOriginOffset( angles, anim ): how far one cycle of the animation
moves, in the world axis the angles give.
==============
*/
void GScr_GetCycleOriginOffset( void ) {
	vec3_t angles;
	scr_anim_t anim;
	vec3_t axis[4];
	float rot[2];
	vec3_t start;
	vec3_t end;
	vec3_t delta;
	vec3_t offset;

	Scr_GetVector( 0, angles );
	anim = Scr_GetAnim( 1, NULL );

	AnglesToAxis( angles, axis );

	trap_XAnimGetAbsDelta( anim, rot, start, 0 );
	trap_XAnimGetAbsDelta( anim, rot, end, 1.0f );

	VectorSubtract( end, start, delta );
	MatrixTransformVector( delta, (float *)axis, offset );

	Scr_AddVector( offset );
}
