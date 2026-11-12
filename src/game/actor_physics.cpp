// actor_physics.cpp -- the actors' own movement: a ground trace and a slide
// move like the player's pmove, on an actor_physics_t

#include "g_local.h"

#define AIPHYS_OVERCLIP             1.001f
#define AIPHYS_MAX_CLIP_PLANES      5
#define AIPHYS_STEPSIZE             18.0f
#define AIPHYS_MIN_WALK_NORMAL      0.7f
#define AIPHYS_FOOTSTEP_TIME        500

// the state of one move, like pmove's pml_t
typedef struct actor_physics_local_s {
	float frametime;
	qboolean walking;
	qboolean groundPlane;
	trace_t groundTrace;
	float impactSpeed;
	vec3_t previous_origin;
	vec3_t previous_velocity;
	int tracemask;
} actor_physics_local_t;

actor_physics_local_t g_aiPhysLocal;
actor_physics_t *g_aiPhys;
int c_aiPhys;

/*
=================
AIPhys_AddTouchEnt
=================
*/
static void AIPhys_AddTouchEnt( int entityNum ) {
	int i;

	if ( entityNum == ENTITYNUM_WORLD ) {
		return;
	}
	if ( g_aiPhys->iNumTouch == 32 ) {
		return;
	}

	// see if it is already added
	for ( i = 0; i < g_aiPhys->iNumTouch; i++ ) {
		if ( g_aiPhys->iTouchEnts[i] == entityNum ) {
			return;
		}
	}

	// add it
	g_aiPhys->iTouchEnts[g_aiPhys->iNumTouch] = entityNum;
	g_aiPhys->iNumTouch++;
}

/*
=================
AIPhys_ClipVelocity

Slide off of the impacting surface; walkable ground keeps the speed
=================
*/
static void AIPhys_ClipVelocity( float *in, float *normal, float *out, float overbounce ) {
	float backoff;

	if ( normal[2] >= AIPHYS_MIN_WALK_NORMAL && in[0] * in[0] + in[1] * in[1] >= in[2] * in[2] ) {
		out[2] = -( in[0] * normal[0] ) - normal[1] * in[1];
		out[0] = in[0] * normal[2];
		out[1] = in[1] * normal[2];
		return;
	}

	backoff = DotProduct( in, normal );
	if ( backoff < 0 ) {
		backoff *= overbounce;
	} else {
		backoff /= overbounce;
	}
	out[0] = in[0] - normal[0] * backoff;
	out[1] = in[1] - normal[1] * backoff;
	out[2] = in[2] - normal[2] * backoff;
}

/*
=================
AIPhys_SlideMove

0 if the move was not clipped, 2 if stuck in a solid from the start
=================
*/
static int AIPhys_SlideMove( int gravity ) {
	int bumpcount, numbumps;
	vec3_t dir;
	float d;
	int numplanes;
	vec3_t planes[AIPHYS_MAX_CLIP_PLANES];
	vec3_t primal_velocity;
	vec3_t clipVelocity;
	int i, j, k;
	trace_t trace;
	vec3_t end;
	float time_left;
	float into;
	vec3_t endVelocity;
	vec3_t endClipVelocity;

	numbumps = 4;

	VectorCopy( g_aiPhys->vVelocity, primal_velocity );

	if ( gravity ) {
		VectorCopy( g_aiPhys->vVelocity, endVelocity );
		endVelocity[2] -= g_aiPhysLocal.frametime * g_aiPhys->fGravity;
		g_aiPhys->vVelocity[2] = ( endVelocity[2] + g_aiPhys->vVelocity[2] ) * 0.5f;
		primal_velocity[2] = endVelocity[2];
		if ( g_aiPhysLocal.groundPlane ) {
			// slide along the ground plane
			AIPhys_ClipVelocity( g_aiPhys->vVelocity, g_aiPhysLocal.groundTrace.normal, g_aiPhys->vVelocity,
								 AIPHYS_OVERCLIP );
		}
	}

	time_left = g_aiPhysLocal.frametime;

	// never turn against the ground plane
	if ( g_aiPhysLocal.groundPlane ) {
		numplanes = 1;
		VectorCopy( g_aiPhysLocal.groundTrace.normal, planes[0] );
	} else {
		numplanes = 0;
	}

	// never turn against original velocity
	VectorNormalize2( g_aiPhys->vVelocity, planes[numplanes] );
	numplanes++;

	for ( bumpcount = 0; bumpcount < numbumps; bumpcount++ ) {
		// calculate position we are trying to move to
		VectorMA( g_aiPhys->vOrigin, time_left, g_aiPhys->vVelocity, end );

		// see if we can make it there
		trap_TraceCapsule( &trace, g_aiPhys->vOrigin, g_aiPhys->vMins, g_aiPhys->vMaxs, end, g_aiPhys->iEntNum,
						   g_aiPhysLocal.tracemask );

		if ( trace.fraction > 0 ) {
			// actually covered some distance
			VectorCopy( trace.endpos, g_aiPhys->vOrigin );
			if ( trace.fraction == 1.0f ) {
				break;      // moved the entire distance
			}
		} else if ( trace.startsolid ) {
			// trapped in a solid
			g_aiPhys->vVelocity[2] = 0;
			if ( !bumpcount && g_aiPhysLocal.groundTrace.startsolid ) {
				return 2;
			}
			if ( g_aiPhys->iHitEntnum == ENTITYNUM_NONE ) {
				g_aiPhys->iHitEntnum = trace.entityNum;
				g_aiPhys->vHitOrigin[0] = g_aiPhys->vOrigin[0];
				g_aiPhys->vHitOrigin[1] = g_aiPhys->vOrigin[1];
				g_aiPhys->bHitStartSolid = 1;
			}
			return 1;
		}

		g_aiPhys->bStuck = 1;
		if ( trace.normal[2] < AIPHYS_MIN_WALK_NORMAL && g_aiPhys->iHitEntnum == ENTITYNUM_NONE
			 && ( trace.normal[0] != 0 || trace.normal[1] != 0 ) ) {
			g_aiPhys->iHitEntnum = trace.entityNum;
			g_aiPhys->vHitOrigin[0] = g_aiPhys->vOrigin[0];
			g_aiPhys->vHitOrigin[1] = g_aiPhys->vOrigin[1];
			g_aiPhys->vHitNormal[0] = trace.normal[0];
			g_aiPhys->vHitNormal[1] = trace.normal[1];
			g_aiPhys->bHitStartSolid = 0;
		}

		// save entity for contact
		AIPhys_AddTouchEnt( trace.entityNum );

		time_left -= time_left * trace.fraction;

		if ( numplanes >= AIPHYS_MAX_CLIP_PLANES ) {
			// this shouldn't really happen
			VectorClear( g_aiPhys->vVelocity );
			return 1;
		}

		//
		// if this is the same plane we hit before, nudge velocity
		// out along it, which fixes some epsilon issues with
		// non-axial planes
		//
		for ( i = 0; i < numplanes; i++ ) {
			if ( DotProduct( trace.normal, planes[i] ) > 0.99 ) {
				VectorAdd( trace.normal, g_aiPhys->vVelocity, g_aiPhys->vVelocity );
				break;
			}
		}
		if ( i < numplanes ) {
			continue;
		}
		VectorCopy( trace.normal, planes[numplanes] );
		numplanes++;

		//
		// modify velocity so it parallels all of the clip planes
		//

		// find a plane that it enters
		for ( i = 0; i < numplanes; i++ ) {
			into = DotProduct( g_aiPhys->vVelocity, planes[i] );
			if ( into >= 0.1 ) {
				continue;       // move doesn't interact with the plane
			}

			// see how hard we are hitting things
			if ( -into > g_aiPhysLocal.impactSpeed ) {
				g_aiPhysLocal.impactSpeed = -into;
			}

			// slide along the plane
			AIPhys_ClipVelocity( g_aiPhys->vVelocity, planes[i], clipVelocity, AIPHYS_OVERCLIP );

			// slide along the plane
			AIPhys_ClipVelocity( endVelocity, planes[i], endClipVelocity, AIPHYS_OVERCLIP );

			// see if there is a second plane that the new move enters
			for ( j = 0; j < numplanes; j++ ) {
				if ( j == i ) {
					continue;
				}
				if ( DotProduct( clipVelocity, planes[j] ) >= 0.1 ) {
					continue;       // move doesn't interact with the plane
				}

				// try clipping the move to the plane
				AIPhys_ClipVelocity( clipVelocity, planes[j], clipVelocity, AIPHYS_OVERCLIP );
				AIPhys_ClipVelocity( endClipVelocity, planes[j], endClipVelocity, AIPHYS_OVERCLIP );

				// see if it goes back into the first clip plane
				if ( DotProduct( clipVelocity, planes[i] ) >= 0 ) {
					continue;
				}

				// slide the original velocity along the crease
				CrossProduct( planes[i], planes[j], dir );
				VectorNormalize( dir );
				d = DotProduct( dir, g_aiPhys->vVelocity );
				VectorScale( dir, d, clipVelocity );

				CrossProduct( planes[i], planes[j], dir );
				VectorNormalize( dir );
				d = DotProduct( dir, endVelocity );
				VectorScale( dir, d, endClipVelocity );

				// see if there is a third plane the new move enters
				for ( k = 0; k < numplanes; k++ ) {
					if ( k == i || k == j ) {
						continue;
					}
					if ( DotProduct( clipVelocity, planes[k] ) >= 0.1 ) {
						continue;       // move doesn't interact with the plane
					}

					// stop dead at a tripple plane interaction
					VectorClear( g_aiPhys->vVelocity );
					return 1;
				}
			}

			// if we have fixed all interactions, try another move
			if ( g_aiPhys->iHitEntnum == ENTITYNUM_NONE ) {
				dir[0] = clipVelocity[0] - g_aiPhys->vVelocity[0];
				dir[1] = clipVelocity[1] - g_aiPhys->vVelocity[1];
				if ( dir[0] != 0 || dir[1] != 0 ) {
					g_aiPhys->iHitEntnum = trace.entityNum;
					g_aiPhys->vHitOrigin[0] = g_aiPhys->vOrigin[0];
					g_aiPhys->vHitOrigin[1] = g_aiPhys->vOrigin[1];
					g_aiPhys->vHitNormal[0] = dir[0];
					g_aiPhys->vHitNormal[1] = dir[1];
					g_aiPhys->bHitStartSolid = 0;
				}
			}
			VectorCopy( clipVelocity, g_aiPhys->vVelocity );
			VectorCopy( endClipVelocity, endVelocity );
			break;
		}
	}

	if ( gravity ) {
		VectorCopy( endVelocity, g_aiPhys->vVelocity );
	}

	return bumpcount != 0;
}

/*
=================
AIPhys_StepSlideMove

qfalse if the actor is stuck in a solid
=================
*/
static qboolean AIPhys_StepSlideMove( int gravity ) {
	vec3_t start_o, start_v;
	vec3_t down, up;
	trace_t trace;
	int iResult;

	VectorCopy( g_aiPhys->vOrigin, start_o );
	VectorCopy( g_aiPhys->vVelocity, start_v );

	iResult = AIPhys_SlideMove( gravity );
	if ( !iResult ) {
		return qtrue;       // we got exactly where we wanted to go first try
	}
	if ( iResult == 2 ) {
		return qfalse;
	}

	if ( g_aiPhys->vVelocity[2] > 0 && !g_aiPhysLocal.walking ) {
		down[0] = start_o[0];
		down[1] = start_o[1];
		down[2] = start_o[2] - AIPHYS_STEPSIZE;
		trap_TraceCapsule( &trace, start_o, g_aiPhys->vMins, g_aiPhys->vMaxs, down, g_aiPhys->iEntNum,
						   g_aiPhysLocal.tracemask );
		// never step up when you still have up velocity
		if ( trace.fraction == 1.0f || trace.normal[2] < AIPHYS_MIN_WALK_NORMAL ) {
			return qtrue;
		}
	}

	up[0] = start_o[0];
	up[1] = start_o[1];
	up[2] = start_o[2] + AIPHYS_STEPSIZE;

	// test the player position if they were a stepheight higher
	trap_TraceCapsule( &trace, start_o, g_aiPhys->vMins, g_aiPhys->vMaxs, up, g_aiPhys->iEntNum,
					   g_aiPhysLocal.tracemask );
	if ( trace.allsolid ) {
		return qtrue;       // can't step up
	}

	// try slidemove from this position
	g_aiPhys->iHitEntnum = ENTITYNUM_NONE;
	VectorCopy( trace.endpos, g_aiPhys->vOrigin );
	VectorCopy( start_v, g_aiPhys->vVelocity );
	if ( AIPhys_SlideMove( gravity ) == 2 ) {
		return qfalse;
	}

	// push down the final amount
	VectorCopy( g_aiPhys->vOrigin, down );
	down[2] += ( start_o[2] - trace.endpos[2] );
	trap_TraceCapsule( &trace, g_aiPhys->vOrigin, g_aiPhys->vMins, g_aiPhys->vMaxs, down, g_aiPhys->iEntNum,
					   g_aiPhysLocal.tracemask );
	if ( !trace.startsolid ) {
		VectorCopy( trace.endpos, g_aiPhys->vOrigin );
	}
	if ( trace.fraction < 1.0 ) {
		AIPhys_ClipVelocity( g_aiPhys->vVelocity, trace.normal, g_aiPhys->vVelocity, AIPHYS_OVERCLIP );
	}
	return qtrue;
}

/*
=================
AIPhys_AirMove
=================
*/
static qboolean AIPhys_AirMove( void ) {
	if ( g_aiPhysLocal.groundPlane ) {
		AIPhys_ClipVelocity( g_aiPhys->vVelocity, g_aiPhysLocal.groundTrace.normal, g_aiPhys->vVelocity,
							 AIPHYS_OVERCLIP );
	}
	return AIPhys_StepSlideMove( 1 );
}

/*
=================
AIPhys_WalkMove
=================
*/
static qboolean AIPhys_WalkMove( void ) {
	float vel;
	float vDir[2];

	g_aiPhys->vVelocity[0] = g_aiPhys->vWishDelta[0] * ( 1.0f / g_aiPhysLocal.frametime );
	g_aiPhys->vVelocity[1] = g_aiPhys->vWishDelta[1] * ( 1.0f / g_aiPhysLocal.frametime );
	g_aiPhys->vVelocity[2] = 0;

	vel = VectorLength( g_aiPhys->vVelocity );
	vDir[0] = g_aiPhys->vVelocity[0];
	vDir[1] = g_aiPhys->vVelocity[1];

	// slide along the ground plane
	AIPhys_ClipVelocity( g_aiPhys->vVelocity, g_aiPhysLocal.groundTrace.normal, g_aiPhys->vVelocity,
						 AIPHYS_OVERCLIP );

	// don't decrease velocity when going up or down a slope
	if ( vDir[0] * g_aiPhys->vVelocity[0] + vDir[1] * g_aiPhys->vVelocity[1] > 0 ) {
		VectorNormalize( g_aiPhys->vVelocity );
		VectorScale( g_aiPhys->vVelocity, vel, g_aiPhys->vVelocity );
	}

	// don't do anything if standing still
	if ( !g_aiPhys->vVelocity[0] && !g_aiPhys->vVelocity[1] && g_aiPhysLocal.groundPlane ) {
		return qtrue;
	}
	return AIPhys_StepSlideMove( 0 );
}

/*
=================
AIPhys_NoClipMove
=================
*/
static void AIPhys_NoClipMove( void ) {
	VectorAdd( g_aiPhys->vOrigin, g_aiPhys->vWishDelta, g_aiPhys->vOrigin );
}

/*
=================
AIPhys_NoGravityMove
=================
*/
static void AIPhys_NoGravityMove( void ) {
	VectorScale( g_aiPhys->vWishDelta, 1.0f / g_aiPhysLocal.frametime, g_aiPhys->vVelocity );
	AIPhys_SlideMove( 0 );
}

/*
=================
AIPhys_GroundTrace
=================
*/
static void AIPhys_GroundTrace( void ) {
	vec3_t start;
	vec3_t point;
	float fDown;
	trace_t trace;

	start[0] = g_aiPhys->vOrigin[0];
	start[1] = g_aiPhys->vOrigin[1];
	point[0] = g_aiPhys->vOrigin[0];
	point[1] = g_aiPhys->vOrigin[1];
	start[2] = g_aiPhys->vOrigin[2] + 0.25f;
	if ( g_aiPhys->vVelocity[2] <= 0 && g_aiPhys->groundEntNum != ENTITYNUM_NONE ) {
		fDown = AIPHYS_STEPSIZE;
	} else {
		fDown = 0.25f;
	}
	point[2] = g_aiPhys->vOrigin[2] - fDown;

	trap_TraceCapsule( &trace, start, g_aiPhys->vMins, g_aiPhys->vMaxs, point, g_aiPhys->iEntNum,
					   g_aiPhysLocal.tracemask );
	g_aiPhysLocal.groundTrace = trace;

	if ( trace.startsolid ) {
		if ( trace.contents & CONTENTS_BODY ) {
			// standing in an actor: ignore bodies
			AIPhys_AddTouchEnt( trace.entityNum );
			g_aiPhysLocal.tracemask &= ~CONTENTS_BODY;
			trap_TraceCapsule( &trace, start, g_aiPhys->vMins, g_aiPhys->vMaxs, point, g_aiPhys->iEntNum,
							   g_aiPhysLocal.tracemask );
			g_aiPhysLocal.groundTrace = trace;
		}
		if ( trace.startsolid ) {
			trap_TraceCapsule( &trace, g_aiPhys->vOrigin, g_aiPhys->vMins, g_aiPhys->vMaxs, point,
							   g_aiPhys->iEntNum, g_aiPhysLocal.tracemask );
			g_aiPhysLocal.groundTrace = trace;
			if ( trace.startsolid ) {
				g_aiPhys->groundEntNum = trace.entityNum;
				g_aiPhysLocal.groundPlane = qfalse;
				g_aiPhysLocal.walking = qtrue;
				return;
			}
		}
	}

	// if the trace didn't hit anything, we are in free fall
	if ( trace.fraction == 1.0 ) {
		g_aiPhys->groundEntNum = ENTITYNUM_NONE;
		g_aiPhysLocal.groundPlane = qfalse;
		g_aiPhysLocal.walking = qfalse;
		return;
	}

	// check if getting thrown off the ground
	if ( g_aiPhys->vVelocity[2] > 0 && DotProduct( g_aiPhys->vVelocity, trace.normal ) > 10.0f ) {
		g_aiPhys->groundEntNum = ENTITYNUM_NONE;
		g_aiPhysLocal.groundPlane = qfalse;
		g_aiPhysLocal.walking = qfalse;
		return;
	}

	// slopes that are too steep will not be considered onground
	if ( trace.normal[2] < AIPHYS_MIN_WALK_NORMAL ) {
		g_aiPhys->groundEntNum = ENTITYNUM_NONE;
		g_aiPhysLocal.groundPlane = qtrue;
		g_aiPhysLocal.walking = qfalse;
		if ( g_aiPhys->iHitEntnum == ENTITYNUM_NONE && ( trace.normal[0] != 0 || trace.normal[1] != 0 ) ) {
			g_aiPhys->iHitEntnum = trace.entityNum;
			g_aiPhys->vHitOrigin[0] = g_aiPhys->vOrigin[0];
			g_aiPhys->vHitOrigin[1] = g_aiPhys->vOrigin[1];
			g_aiPhys->vHitNormal[0] = trace.normal[0];
			g_aiPhys->vHitNormal[1] = trace.normal[1];
			g_aiPhys->bHitStartSolid = 0;
		}
		return;
	}

	if ( trace.endpos[2] < g_aiPhys->vOrigin[2] ) {
		g_aiPhys->vOrigin[2] = trace.endpos[2];
	}
	g_aiPhysLocal.groundPlane = qtrue;
	g_aiPhysLocal.walking = qtrue;
	g_aiPhys->groundEntNum = trace.entityNum;
	AIPhys_AddTouchEnt( trace.entityNum );
}

/*
=================
AIPhys_Footsteps

The enemies hear the steps
=================
*/
void AIPhys_Footsteps( void ) {
	int iFootstepTime;
	gentity_t *ent;

	iFootstepTime = g_aiPhys->iFootstepTime;
	g_aiPhys->iFootstepTime = 0;
	if ( g_aiPhys->groundEntNum == ENTITYNUM_NONE ) {
		return;
	}
	if ( g_aiPhys->ePhysicsType != 1 && g_aiPhys->ePhysicsType != 2 ) {
		return;
	}
	g_aiPhys->iFootstepTime = iFootstepTime + g_aiPhys->iMsec;
	if ( g_aiPhys->iFootstepTime >= AIPHYS_FOOTSTEP_TIME ) {
		ent = &level.gentities[g_aiPhys->iEntNum];
		Actor_BroadcastPointEvent( ent, AI_EV_FOOTSTEP, 1 << Sentient_EnemyTeam( ent->sentient->eTeam ),
								   g_aiPhys->vOrigin, 0 );
		g_aiPhys->iFootstepTime %= AIPHYS_FOOTSTEP_TIME;
	}
}

/*
=================
AIPhys_FoliageSounds
=================
*/
void AIPhys_FoliageSounds( void ) {
	trace_t trace;
	vec3_t mins, maxs;
	float vVel[2];
	float speed;
	float frac;
	int interval;

	vVel[0] = g_aiPhys->vVelocity[0];
	vVel[1] = g_aiPhys->vVelocity[1];
	speed = sqrt( vVel[0] * vVel[0] + vVel[1] * vVel[1] );
	if ( speed < bg_foliagesnd_minspeed.integer ) {
		if ( bg_foliagesnd_resetinterval.integer + g_aiPhys->iFoliageSoundTime < level.time ) {
			g_aiPhys->iFoliageSoundTime = 0;
		}
		return;
	}

	frac = ( speed - bg_foliagesnd_minspeed.integer )
		   / ( bg_foliagesnd_maxspeed.integer - bg_foliagesnd_minspeed.integer );
	if ( frac > 1.0f ) {
		frac = 1.0f;
	}

	interval = (int)( ( bg_foliagesnd_fastinterval.integer - bg_foliagesnd_slowinterval.integer ) * frac
					  + bg_foliagesnd_slowinterval.integer );
	if ( g_aiPhys->iFoliageSoundTime + interval >= level.time ) {
		return;
	}

	VectorScale( g_aiPhys->vMins, 0.75f, mins );
	VectorScale( g_aiPhys->vMaxs, 0.75f, maxs );
	maxs[2] = g_aiPhys->vMaxs[2] * 0.9f;

	trap_TraceCapsule( &trace, g_aiPhys->vOrigin, mins, maxs, g_aiPhys->vOrigin, g_aiPhys->iEntNum,
					   CONTENTS_FOLIAGE );
	if ( trace.startsolid ) {
		G_AddEvent( &g_entities[g_aiPhys->iEntNum], EV_FOLIAGE_SOUND, 0 );
		g_aiPhys->iFoliageSoundTime = level.time;
	}
}

/*
=================
Actor_Physics

qfalse if the actor is stuck
=================
*/
qboolean Actor_Physics( actor_physics_t *pPhys ) {
	qboolean bResult;

	g_aiPhys = pPhys;
	pPhys->iHitEntnum = ENTITYNUM_NONE;
	pPhys->iNumTouch = 0;
	pPhys->bStuck = 0;

	if ( g_aiPhys->groundEntNum == ENTITYNUM_WORLD && pPhys->vWishDelta[0] == vec3_origin[0]
		 && pPhys->vWishDelta[1] == vec3_origin[1] && pPhys->vWishDelta[2] == vec3_origin[2] ) {
		VectorClear( pPhys->vVelocity );
		return qtrue;
	}

	c_aiPhys++;

	memset( &g_aiPhysLocal, 0, sizeof( g_aiPhysLocal ) );
	g_aiPhysLocal.tracemask = pPhys->iTraceMask;

	// save old org in case we get stuck
	VectorCopy( pPhys->vOrigin, g_aiPhysLocal.previous_origin );

	// save old velocity for crashlanding
	VectorCopy( pPhys->vVelocity, g_aiPhysLocal.previous_velocity );

	g_aiPhysLocal.frametime = pPhys->iMsec * 0.001f;

	pPhys->bHasGroundPlane = qfalse;
	pPhys->groundplaneSlope = 0;

	if ( g_aiPhys->ePhysicsType == 3 ) {
		AIPhys_NoClipMove();
		return qtrue;
	}
	if ( g_aiPhys->ePhysicsType == 4 ) {
		AIPhys_NoGravityMove();
		return qtrue;
	}

	AIPhys_GroundTrace();
	if ( g_aiPhysLocal.walking ) {
		bResult = AIPhys_WalkMove();
	} else {
		bResult = AIPhys_AirMove();
	}

	if ( g_aiPhysLocal.groundPlane && g_aiPhysLocal.groundTrace.normal[2] >= AIPHYS_MIN_WALK_NORMAL ) {
		g_aiPhys->bHasGroundPlane = qtrue;
		g_aiPhys->groundplaneSlope = g_aiPhysLocal.groundTrace.normal[2];
		g_aiPhys->iSurfaceType = ( g_aiPhysLocal.groundTrace.surfaceFlags >> 20 ) & 0x1f;
		return bResult;
	}
	g_aiPhys->iSurfaceType = 0;
	return bResult;
}

/*
=================
Actor_PostPhysics
=================
*/
void Actor_PostPhysics( actor_physics_t *pPhys ) {
	g_aiPhys = pPhys;
	if ( pPhys->bIsAlive ) {
		AIPhys_Footsteps();
	}
	AIPhys_FoliageSounds();
}
