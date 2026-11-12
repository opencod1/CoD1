// cg_predict.c -- this file generates cg.predictedPlayerState by either
// interpolating between snapshots from the server or locally predicting
// ahead the client's movement.

#include <string.h>
#include <math.h>

#include "cg_local.h"

// actors are solid to the player
#define CONTENTS_ACTOR          0x00004000

void        PM_UpdateViewAngles( playerState_t *ps, const usercmd_t *cmd,
								 void ( *trace )( trace_t *results, const vec3_t start,
												  const vec3_t mins, const vec3_t maxs,
												  const vec3_t end, int passEntityNum,
												  int contentMask ) );

static pmove_t cg_pmove;

static int cg_numSolidEntities;
static centity_t   *cg_solidEntities[MAX_ENTITIES_IN_SNAPSHOT];
static int cg_numTriggerEntities;
static centity_t   *cg_triggerEntities[MAX_ENTITIES_IN_SNAPSHOT];

/*
====================
CG_BuildSolidList

When a new cg.nextSnap has been set, this function builds a sublist
of the entities that are actually solid, to make for more
efficient collision detection
====================
*/
void CG_BuildSolidList( void ) {
	int i;
	centity_t   *cent;
	snapshot_t  *snap;
	entityState_t   *ent;

	cg_numSolidEntities = 0;
	cg_numTriggerEntities = 0;

	snap = cg.nextSnap;

	for ( i = 0 ; i < snap->numEntities ; i++ ) {
		cent = &cg_entities[ snap->entities[ i ] ];
		ent = &cent->currentState;

		// RF, dont clip again non-solid bmodels
		if ( cent->nextState.solid == SOLID_BMODEL && ( cent->nextState.eFlags & EF_NONSOLID_BMODEL ) ) {
			continue;
		}

		if ( ent->eType == ET_ITEM ) {
			cg_triggerEntities[cg_numTriggerEntities] = cent;
			cg_numTriggerEntities++;
			continue;
		}

		if ( cent->nextState.solid ) {
			cg_solidEntities[cg_numSolidEntities] = cent;
			cg_numSolidEntities++;
			continue;
		}
	}
}

/*
====================
CG_ClipMoveToEntities
====================
*/
static void CG_ClipMoveToEntities( const vec3_t start, const vec3_t mins, const vec3_t maxs,
								   const vec3_t end, int skipNumber, int mask, int capsule,
								   trace_t *tr ) {
	int i, x, zd, zu;
	int contents;
	trace_t trace;
	entityState_t   *ent;
	clipHandle_t cmodel;
	vec3_t bmins, bmaxs;
	vec3_t origin, angles;
	centity_t   *cent;

	for ( i = 0 ; i < cg_numSolidEntities ; i++ ) {
		cent = cg_solidEntities[ i ];
		ent = &cent->currentState;

		if ( ent->number == skipNumber ) {
			continue;
		}

		if ( ent->solid == SOLID_BMODEL ) {
			// special value for bmodel
			cmodel = trap_CM_InlineModel( ent->index );
			BG_EvaluateTrajectory( &cent->currentState.apos, cg.physicsTime, angles );
			BG_EvaluateTrajectory( &cent->currentState.pos, cg.physicsTime, origin );
		} else {
			// encoded bbox
			x = ( ent->solid & 255 );
			zd = ( ( ent->solid >> 8 ) & 255 );
			zu = ( ( ent->solid >> 16 ) & 255 ) - 32;

			bmins[0] = bmins[1] = -(float)x;
			bmaxs[0] = bmaxs[1] = x;
			bmins[2] = -(float)zd;
			bmaxs[2] = zu;

			// the trace only sees this entity if its own contents are in the mask
			switch ( ent->eType ) {
			case ET_PLAYER:
				contents = CONTENTS_BODY;
				break;
			case ET_ACTOR:
				contents = CONTENTS_ACTOR;
				break;
			case ET_ACTOR_CORPSE:
				contents = CONTENTS_CORPSE;
				break;
			default:
				contents = CONTENTS_SOLID;
				break;
			}
			if ( !( mask & contents ) ) {
				continue;
			}

			// MrE: use bbox or capsule
			if ( ent->eFlags & EF_CAPSULE ) {
				cmodel = trap_CM_TempCapsuleModel( bmins, bmaxs, contents );
			} else {
				cmodel = trap_CM_TempBoxModel( bmins, bmaxs, contents );
			}
			VectorCopy( vec3_origin, angles );
			VectorCopy( cent->lerpOrigin, origin );
		}
		// MrE: use bbox of capsule
		if ( capsule ) {
			trap_CM_TransformedCapsuleTrace( &trace, start, end,
											 mins, maxs, cmodel, mask, origin, angles );
		} else {
			trap_CM_TransformedBoxTrace( &trace, start, end,
										 mins, maxs, cmodel, mask, origin, angles );
		}

		if ( trace.allsolid || trace.fraction < tr->fraction ) {
			trace.entityNum = ent->number;
			*tr = trace;
		} else if ( trace.startsolid ) {
			tr->startsolid = qtrue;
		}
		if ( tr->allsolid ) {
			return;
		}
	}
}

/*
================
CG_Trace
================
*/
void    CG_Trace( trace_t *result, const vec3_t start, const vec3_t mins, const vec3_t maxs,
				  const vec3_t end, int skipNumber, int mask ) {
	trace_t t;

	trap_CM_BoxTrace( &t, start, end, mins, maxs, 0, mask );
	t.entityNum = t.fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
	// check all other solid models
	CG_ClipMoveToEntities( start, mins, maxs, end, skipNumber, mask, qfalse, &t );

	*result = t;
}

/*
================
CG_TraceCapsule
================
*/
void    CG_TraceCapsule( trace_t *result, const vec3_t start, const vec3_t mins, const vec3_t maxs,
						 const vec3_t end, int skipNumber, int mask ) {
	trace_t t;

	trap_CM_CapsuleTrace( &t, start, end, mins, maxs, 0, mask );
	t.entityNum = t.fraction != 1.0 ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
	// check all other solid models
	CG_ClipMoveToEntities( start, mins, maxs, end, skipNumber, mask, qtrue, &t );

	*result = t;
}

/*
================
CG_PointContents
================
*/
int     CG_PointContents( const vec3_t point, int passEntityNum, int contentMask ) {
	int i;
	entityState_t   *ent;
	centity_t   *cent;
	clipHandle_t cmodel;
	int contents;

	contents = trap_CM_PointContents( point, 0 );

	for ( i = 0 ; i < cg_numSolidEntities ; i++ ) {
		cent = cg_solidEntities[ i ];

		ent = &cent->currentState;

		if ( ent->number == passEntityNum ) {
			continue;
		}

		if ( ent->solid != SOLID_BMODEL ) { // special value for bmodel
			continue;
		}

		cmodel = trap_CM_InlineModel( ent->index );
		if ( !cmodel ) {
			continue;
		}

		contents |= trap_CM_TransformedPointContents( point, cmodel,
													 cent->lerpOrigin, cent->lerpAngles );
	}

	return contents & contentMask;
}

/*
========================
CG_InterpolatePlayerState

Generates cg.predictedPlayerState by interpolating between
cg.snap->ps and cg.nextSnap->ps
========================
*/
static void CG_InterpolatePlayerState( qboolean grabAngles ) {
	float f;
	int i;
	playerState_t   *out;
	snapshot_t      *prev, *next;

	out = &cg.predictedPlayerState;
	prev = cg.snap;
	next = cg.nextSnap;

	*out = cg.nextSnap->ps;

	cg.weaponInfo = BG_GetInfoForWeapon( cg.predictedPlayerState.weapon );

	// if we are still allowing local input, short circuit the view angles
	if ( grabAngles ) {
		usercmd_t cmd;
		int cmdNum;

		cmdNum = trap_GetCurrentCmdNumber();
		trap_GetUserCmd( cmdNum, &cmd );

		PM_UpdateViewAngles( out, &cmd, CG_TraceCapsule );
	}

	if ( next->serverTime <= prev->serverTime ) {
		return;
	}

	f = (float)( cg.time - prev->serverTime ) / ( next->serverTime - prev->serverTime );

	i = next->ps.bobCycle;
	if ( i < prev->ps.bobCycle ) {
		i += 256;       // handle wraparound
	}
	out->bobCycle = prev->ps.bobCycle + (int)( f * ( i - prev->ps.bobCycle ) );

	out->aimSpreadScale = prev->ps.aimSpreadScale +
						  f * ( next->ps.aimSpreadScale - prev->ps.aimSpreadScale );

	for ( i = 0 ; i < 3 ; i++ ) {
		out->origin[i] = prev->ps.origin[i] + f * ( next->ps.origin[i] - prev->ps.origin[i] );
		if ( !grabAngles ) {
			out->viewangles[i] = LerpAngle(
				prev->ps.viewangles[i], next->ps.viewangles[i], f );
		}
		out->velocity[i] = prev->ps.velocity[i] +
						   f * ( next->ps.velocity[i] - prev->ps.velocity[i] );
		out->linkAngles[i] = LerpAngle( prev->ps.linkAngles[i], next->ps.linkAngles[i], f );
	}
}

/*
=================
CG_PredictPlayerState_Internal

Generates cg.predictedPlayerState for the current cg.time
cg.predictedPlayerState is guaranteed to be valid after exiting.

For demo playback, this will be an interpolation between two valid
playerState_t.

For normal gameplay, it will be the result of predicted usercmd_t on
top of the most recent playerState_t received from the server.

Each new snapshot will usually have one or more new usercmd over the last,
but we simulate all unacknowledged commands each time, not just the new ones.
This means that on an internet connection, quite a few pmoves may be issued
each frame.

We detect prediction errors and allow them to be decayed off over several frames
to ease the jerk.
=================
*/
static void CG_PredictPlayerState_Internal( void ) {
	int cmdNum, current;
	playerState_t oldPlayerState;
	qboolean moved;
	usercmd_t latestCmd;
	vec3_t deltaAngles;

	// the first prediction starts from the snapshot's playerstate
	if ( !cg.validPPS ) {
		cg.validPPS = qtrue;
		cg.predictedPlayerState = cg.snap->ps;
		cg.weaponInfo = BG_GetInfoForWeapon( cg.predictedPlayerState.weapon );
	}

	// non-predicting local movement will grab the latest angles
	if ( cg_nopredict.integer ) {
		CG_InterpolatePlayerState( qtrue );
		return;
	}

	// prepare for pmove
	cg_pmove.trace = CG_TraceCapsule;
	cg_pmove.trace2 = CG_TraceCapsule;
	cg_pmove.trace3 = CG_TraceCapsule;
	cg_pmove.ps = &cg.predictedPlayerState;
	cg_pmove.pointcontents = CG_PointContents;

	if ( cg.predictedPlayerState.pm_type >= PM_DEAD ) {
		cg_pmove.tracemask = MASK_CLIENTSOLID & ~CONTENTS_BODY;
	} else {
		cg_pmove.tracemask = MASK_CLIENTSOLID | CONTENTS_NOSTUCK_MASK;
	}

	current = trap_GetCurrentCmdNumber();

	// get the latest command so we can know which commands are from previous map_restarts
	if ( !trap_GetUserCmd( current, &latestCmd ) ) {
		return;
	}

	// save the state before the pmove so we can detect transitions
	oldPlayerState = cg.predictedPlayerState;

	// get the most recent information we have, even if
	// the server time is beyond our current cg.time,
	// because predicted player positions are going to
	// be ahead of everything else anyway
	cg.predictedPlayerState = cg.nextSnap->ps;
	cg.physicsTime = cg.nextSnap->serverTime;

	// a linked player is placed by the server
	if ( cg.predictedPlayerState.pm_type == PM_NORMAL_LINKED || cg.predictedPlayerState.pm_type == PM_DEAD_LINKED ) {
		CG_InterpolatePlayerState( qfalse );
	}

	cg.weaponInfo = BG_GetInfoForWeapon( cg.predictedPlayerState.weapon );

	if ( pmove_msec.integer < 8 ) {
		trap_Cvar_SetVar( &pmove_msec, "8" );
	} else if ( pmove_msec.integer > 33 )     {
		trap_Cvar_SetVar( &pmove_msec, "33" );
	}

	cg_pmove.pmove_fixed = pmove_fixed.integer;
	cg_pmove.pmove_msec = pmove_msec.integer;

	// run cmds
	moved = qfalse;
	for ( cmdNum = current - CMD_BACKUP + 1 ; cmdNum <= current ; cmdNum++ ) {
		// get the command
		if ( !trap_GetUserCmd( cmdNum, &cg_pmove.cmd ) ) {
			continue;
		}

		if ( cg_pmove.pmove_fixed ) {
			PM_UpdateViewAngles( cg_pmove.ps, &cg_pmove.cmd, CG_TraceCapsule );
		}

		// don't do anything if the time is before the snapshot player time
		if ( cg_pmove.cmd.serverTime <= cg.predictedPlayerState.commandTime ) {
			continue;
		}

		// don't do anything if the command was from a previous map_restart
		if ( cg_pmove.cmd.serverTime > latestCmd.serverTime ) {
			continue;
		}

		// get the previous command
		if ( !trap_GetUserCmd( cmdNum - 1, &cg_pmove.oldcmd ) ) {
			continue;
		}

		// check for a prediction error from last frame
		// on a lan, this will often be the exact value
		// from the snapshot, but on a wan we will have
		// to predict several commands to get to the point
		// we want to compare
		if ( cg.predictedPlayerState.commandTime == oldPlayerState.commandTime ) {
			vec3_t delta;
			float len;
			vec3_t adjusted;
			float lenUnrounded;

			CG_AdjustPositionForMover( cg.predictedPlayerState.origin,
									   cg.predictedPlayerState.groundEntityNum,
									   cg.physicsTime, cg.oldTime, adjusted, deltaAngles );
			// RF, add the deltaAngles (fixes jittery view while riding trains)
			cg.predictedPlayerState.delta_angles[YAW] += ANGLE2SHORT( deltaAngles[YAW] );

			if ( cg_showmiss.integer ) {
				if ( oldPlayerState.origin[0] != adjusted[0]
					 || oldPlayerState.origin[1] != adjusted[1]
					 || oldPlayerState.origin[2] != adjusted[2] ) {
					CG_Printf( "prediction error\n" );
				}
			}
			VectorSubtract( oldPlayerState.origin, adjusted, delta );
			lenUnrounded = sqrt( ( oldPlayerState.origin[2] - adjusted[2] ) * delta[2]
								 + delta[1] * delta[1]
								 + delta[0] * delta[0] );
			len = lenUnrounded;
			if ( lenUnrounded > 0.1f ) {
				if ( cg_showmiss.integer ) {
					CG_Printf( "Prediction miss: %f\n", len );
				}
				if ( cg_errordecay.integer ) {
					int t;
					float f;

					t = cg.time - cg.predictedErrorTime;
					f = ( cg_errordecay.value - t ) / cg_errordecay.value;
					if ( f < 0 ) {
						f = 0;
					}
					if ( f > 0 && cg_showmiss.integer ) {
						CG_Printf( "Double prediction decay: %f\n", f );
					}
					VectorScale( cg.predictedError, f, cg.predictedError );
				} else {
					VectorClear( cg.predictedError );
				}
				cg.predictedErrorTime = cg.oldTime;
				VectorAdd( cg.predictedError, delta, cg.predictedError );
			}
		}

		if ( cg_pmove.pmove_fixed ) {
			cg_pmove.cmd.serverTime = ( ( cg_pmove.cmd.serverTime + pmove_msec.integer - 1 )
										/ pmove_msec.integer ) * pmove_msec.integer;
		}

		// if we are not rendering, ignore all input
		if ( cg_norender.integer ) {
			cg_pmove.cmd.buttons = 0;
			cg_pmove.cmd.wbuttons &= WBUTTON_PRONE | WBUTTON_CROUCH;
			cg_pmove.cmd.forwardmove = 0;
			cg_pmove.cmd.rightmove = 0;
			cg_pmove.cmd.upmove = 0;
			VectorCopy( cg_pmove.oldcmd.angles, cg_pmove.cmd.angles );
			if ( cg_pmove.cmd.serverTime - cg.predictedPlayerState.commandTime > 1 ) {
				cg_pmove.cmd.serverTime = cg.predictedPlayerState.commandTime + 1;
			}
		}

		Pmove( &cg_pmove );

		moved = qtrue;
	}

	if ( cg_showmiss.integer > 1 ) {
		CG_Printf( "[%i : %i] ", cg_pmove.cmd.serverTime, cg.time );
	}

	if ( !moved ) {
		if ( cg_showmiss.integer ) {
			CG_Printf( "no prediction run\n" );
		}
		return;
	}

	// adjust for the movement of the groundentity
	CG_AdjustPositionForMover( cg.predictedPlayerState.origin,
							   cg.predictedPlayerState.groundEntityNum,
							   cg.physicsTime, cg.time,
							   cg.predictedPlayerState.origin, deltaAngles );

	// fire events and other transition triggered things
	CG_TransitionPlayerState( &cg.predictedPlayerState, &oldPlayerState );

	cg.weaponInfo = BG_GetInfoForWeapon( cg.predictedPlayerState.weapon );
}

/*
=================
CG_PredictPlayerState

Runs the prediction, then puts the local client's entity at the predicted
position.
=================
*/
void CG_PredictPlayerState( void ) {
	centity_t   *cent;

	CG_PredictPlayerState_Internal();

	cent = &cg_entities[ cg.predictedPlayerState.clientNum ];
	VectorCopy( cg.predictedPlayerState.origin, cent->lerpOrigin );
	BG_EvaluateTrajectory( &cent->currentState.apos, cg.time, cent->lerpAngles );
}
