// cg_snapshot.c -- things that happen on snapshot transition,
// not necessarily every single rendered frame
//
// A snapshot is the playerstate and the numbers of the visible entities: the
// entity states are read from the local server with trap_GetEntityState.
// cg.nextSnap is never cleared; cg.nextSnap == cg.snap means there is no next frame.

#include <string.h>

#include "cg_local.h"

/*
==================
CG_ResetEntity

Promotes cent->nextState and restarts everything that must not interpolate
across the gap.
==================
*/
static void CG_ResetEntity( centity_t *cent ) {
	// a new entity in the slot: its events are not the old one's
	if ( cent->currentState.useCount != cent->nextState.useCount ) {
		cent->previousEventSequence = 0;
		cent->previousPreEventSequence = 0;
		VectorClear( cent->lightingOrigin );
	}

	cent->currentState = cent->nextState;
	cent->currentValid = qtrue;
	cent->bTrailMade = qfalse;

	BG_EvaluateTrajectory( &cent->nextState.pos, cg.time, cent->lerpOrigin );
	BG_EvaluateTrajectory( &cent->nextState.apos, cg.time, cent->lerpAngles );
}

/*
===============
CG_TransitionEntity

cent->nextState is moved to cent->currentState and events are fired
===============
*/
static void CG_TransitionEntity( centity_t *cent ) {
	cent->currentState = cent->nextState;
	cent->currentValid = qtrue;

	// check for events
	CG_CheckEvents( cent );
}

/*
==================
CG_SetInitialSnapshot

This will only happen on the very first snapshot.
All other times will use CG_TransitionSnapshot instead.
==================
*/
static void CG_SetInitialSnapshot( snapshot_t *snap ) {
	int i;
	centity_t   *cent;

	cg.infoScreenDone = qtrue;
	cg.snap = snap;
	cg.clientNum = snap->ps.clientNum;

	cg.time = snap->serverTime;
	cg.oldTime = cg.time;

	// every entity starts from the server's state
	for ( i = 0 ; i < MAX_GENTITIES ; i++ ) {
		cent = &cg_entities[i];
		cent->currentValid = qfalse;
		cent->currentState = *trap_GetEntityState( i );
	}

	for ( i = 0 ; i < snap->numEntities ; i++ ) {
		cg_entities[ snap->entities[ i ] ].currentValid = qtrue;
	}

	if ( cg_norender.integer ) {
		cg.fadeAlpha = 1.0f;
		cg.fadeStartTime = cg.time;
		cg.fadeDuration = 0;
		cg.fadeAlphaCurrent = 1.0f;
		trap_UI_Popup( "pregame" );
	}
}

/*
===================
CG_TransitionSnapshot

The transition point from snap to nextSnap has passed
===================
*/
static void CG_TransitionSnapshot( void ) {
	centity_t           *cent;
	snapshot_t          *oldFrame;
	playerState_t       *ops, *ps;
	int i;

	// clear the currentValid flag for all entities in the existing snapshot
	for ( i = 0 ; i < cg.snap->numEntities ; i++ ) {
		cg_entities[ cg.snap->entities[ i ] ].currentValid = qfalse;
	}

	// move nextSnap to snap and do the transitions
	oldFrame = cg.snap;
	cg.snap = cg.nextSnap;

	cent = &cg_entities[ cg.snap->ps.clientNum ];
	cent->currentState = cent->nextState;
	cent->currentValid = qtrue;

	for ( i = 0 ; i < cg.snap->numEntities ; i++ ) {
		CG_TransitionEntity( &cg_entities[ cg.snap->entities[ i ] ] );
	}

	// check for playerstate transition events
	ops = &oldFrame->ps;
	ps = &cg.snap->ps;
	if ( cg_nopredict.integer ) {
		CG_TransitionPlayerState( ps, ops );
	}
}

/*
===================
CG_SetNextSnap

A new snapshot has just been read in from the client system.
===================
*/
static void CG_SetNextSnap( snapshot_t *snap ) {
	int num;
	entityState_t       *es;
	centity_t           *cent;
	const char          *s;

	cg.nextSnap = snap;

	trap_DObjInvalidateSkels();
	CG_SetFrameInterpolation();

	// execute any server string commands before transitioning entities
	CG_ExecuteNewServerCommands( snap->serverCommandSequence );

	cent = &cg_entities[ snap->ps.clientNum ];
	BG_PlayerStateToEntityState( &snap->ps, &cent->nextState, qfalse );

	// a teleport, or our first frame: nothing to interpolate from
	if ( !cent->currentValid || ( ( cent->nextState.eFlags ^ cent->currentState.eFlags ) & EF_TELEPORT_BIT ) ) {
		cg.snap->ps = snap->ps;
		CG_ResetEntity( cent );
		VectorClear( cg.predictedError );
	}

	if ( snap->ps.viewmodelIndex > 0 ) {
		s = CG_ConfigString( CS_MODELS + snap->ps.viewmodelIndex );
		if ( s && s[0] ) {
			CG_UpdateHandViewmodels( s );
		}
	}

	for ( num = 0 ; num < snap->numEntities ; num++ ) {
		es = trap_GetEntityState( snap->entities[ num ] );
		cent = &cg_entities[ es->number ];
		cent->nextState = *es;

		// if this frame is a teleport, or the entity wasn't in the
		// previous frame, don't interpolate
		if ( !cent->currentValid || ( ( es->eFlags ^ cent->currentState.eFlags ) & EF_TELEPORT_BIT )
			 || cent->currentState.useCount != cent->nextState.useCount ) {
			CG_ResetEntity( cent );
		}
	}

	CG_BuildSolidList();

	for ( num = 0 ; num < snap->numEntities ; num++ ) {
		CG_CheckPreEvents( &cg_entities[ snap->entities[ num ] ] );
	}
}

/*
========================
CG_ReadNextSnapshot

This is the only place new snapshots are requested
This may increment cg.processedSnapshotNum multiple
times if the client system fails to return a
valid snapshot.
========================
*/
static snapshot_t *CG_ReadNextSnapshot( void ) {
	snapshot_t  *dest;

	if ( cg.latestSnapshotNum > cg.processedSnapshotNum + 1000 ) {
		CG_Printf( "WARNING: CG_ReadNextSnapshot: way out of range, %i > %i\n",
				   cg.latestSnapshotNum, cg.processedSnapshotNum );
	}

	while ( cg.processedSnapshotNum < cg.latestSnapshotNum ) {
		// decide which of the two slots to load it into
		if ( cg.snap == &cg.activeSnapshots[0] ) {
			dest = &cg.activeSnapshots[1];
		} else {
			dest = &cg.activeSnapshots[0];
		}

		// try to read the snapshot from the client system
		cg.processedSnapshotNum++;
		if ( trap_GetSnapshot( cg.processedSnapshotNum, dest ) ) {
			// nothing selected yet, so select the weapon in use
			if ( cg.snap && !cg_weaponSelect.integer && cg.snap->ps.weapon ) {
				trap_Cvar_SetVar( &cg_weaponSelect, va( "%i", cg.snap->ps.weapon ) );
				trap_Cvar_SetVar( &cg_weaponSelectTime, va( "%i", cg.time ) );
			}
			return dest;
		}
	}

	// nothing left to read
	return NULL;
}

/*
============
CG_ProcessSnapshots

We are trying to set up a renderable view, so determine
what the simulated time is, and try to get snapshots
both before and after that time if available.

If we don't have a valid cg.snap after exiting this function,
then a 3D game view cannot be rendered.  This should only happen
right after the initial connection.  After cg.snap has been valid
once, it will never turn invalid.
============
*/
void CG_ProcessSnapshots( void ) {
	snapshot_t      *snap;
	int n;

	// see what the latest snapshot the client system has is
	trap_GetCurrentSnapshotNumber( &n, &cg.latestSnapshotTime );
	if ( n != cg.latestSnapshotNum ) {
		if ( n < cg.latestSnapshotNum ) {
			// this should never happen
			CG_Error( "CG_ProcessSnapshots: n < cg.latestSnapshotNum" );
		}
		cg.latestSnapshotNum = n;
	}

	// the local server has a snapshot ready when the cgame starts
	if ( !cg.snap ) {
		snap = CG_ReadNextSnapshot();
		CG_SetInitialSnapshot( snap );
		CG_SetNextSnap( snap );
		CG_TransitionSnapshot();
		return;
	}

	CG_SetFrameInterpolation();

	// loop until we either have a valid nextSnap with a serverTime
	// greater than cg.time to interpolate towards, or we run
	// out of available snapshots
	do {
		// if we don't have a nextframe, try and read a new one in
		if ( cg.nextSnap == cg.snap ) {
			snap = CG_ReadNextSnapshot();

			// if we still don't have a nextframe, we will just have to
			// extrapolate
			if ( !snap ) {
				break;
			}

			if ( snap->serverTime - cg.snap->serverTime < 0 ) {
				CG_Error( "CG_ProcessSnapshots: Server time went backwards" );
			}

			CG_SetNextSnap( snap );
		}

		// if our time is < nextFrame's, we have a nice interpolating state
		if ( cg.time - cg.snap->serverTime >= 0 && cg.time - cg.nextSnap->serverTime < 0 ) {
			break;
		}

		// we have passed the transition from nextFrame to frame
		CG_TransitionSnapshot();
	} while ( 1 );
}
