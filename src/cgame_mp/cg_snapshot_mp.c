// cg_snapshot_mp.c -- things that happen on snapshot transition,
// not necessarily every single rendered frame
//
// cg.nextSnap is never cleared; cg.nextSnap == cg.snap means there is no next frame.

#include <string.h>

#include "cg_local.h"

// corpse inherits the client's live anim tree instead of restarting it
#define EF_CORPSE_KEEPANIM          0x00000800

#define SNAPFLAG_SERVERCOUNT        4

/*
==================
CG_ResetEntity

Promotes cent->nextState and restarts everything that must not interpolate
across the gap.
==================
*/
static void CG_ResetEntity( centity_t *cent ) {
	clientInfo_t    *ci;
	clientInfo_t    *corpse;
	int num;
	void            *corpseTree;

	VectorClear( cent->lightingOrigin );
	cent->currentValid = qtrue;
	cent->bTrailMade = qfalse;

	cent->currentState = cent->nextState;

	BG_EvaluateTrajectory( &cent->nextState.pos, cg.time, cent->lerpOrigin );
	BG_EvaluateTrajectory( &cent->nextState.apos, cg.time, cent->lerpAngles );

	switch ( cent->nextState.eType ) {
	case 0:
	case 4:
		cent->previousEventSequence = 0;
		cent->previousPreEventSequence = 0;
		break;

	case ET_PLAYER:
		cent->previousEventSequence = cent->nextState.eventSequence;
		cent->previousPreEventSequence = cent->nextState.eventSequence;

		// hand the live view state to the animation layer before it is zeroed
		ci = &bgs.clientinfo[ cent->currentState.clientNum ];
		ci->lerpMoveDir = cent->nextState.angles2[1];
		ci->lerpLean = cent->nextState.leanf;
		ci->playerAngles[0] = cent->lerpAngles[0];
		ci->playerAngles[1] = cent->lerpAngles[1];
		ci->playerAngles[2] = cent->lerpAngles[2];

		cent->lerpAngles[0] = 0;
		cent->lerpAngles[2] = 0;

		CG_ResetPlayerEntity( cent );
		break;

	case ET_PLAYER_CORPSE:
		// freeze a copy of the client's animation record on the corpse
		num = cent->currentState.number - MAX_CLIENTS;
		ci = &bgs.clientinfo[ cent->currentState.clientNum ];
		corpse = &cgs.corpseinfo[num];
		corpseTree = corpse->pXAnimTree;

		if ( cent->currentState.eFlags & EF_CORPSE_KEEPANIM ) {
			*corpse = *ci;
			corpse->pXAnimTree = corpseTree;
			trap_XAnimCloneAnimTree( ci->pXAnimTree, corpseTree );
			cent->previousEventSequence = 0;
			cent->previousPreEventSequence = 0;
		} else {
			// keep the record of a corpse that already belongs to this client
			if ( !corpse->model[0] || corpse->clientNum != ci->clientNum ) {
				*corpse = *ci;
				corpse->pXAnimTree = corpseTree;
			}
			cent->previousEventSequence = cent->nextState.eventSequence;
			cent->previousPreEventSequence = cent->nextState.eventSequence;
		}
		corpse->dobjDirty = qtrue;
		break;

	default:
		cent->previousEventSequence = cent->nextState.eventSequence;
		cent->previousPreEventSequence = cent->nextState.eventSequence;
		break;
	}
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

This will only happen on the very first snapshot, or on a server restart.
All other times will use CG_TransitionSnapshot instead.
==================
*/
static void CG_SetInitialSnapshot( snapshot_t *snap ) {
	int i;

	cg.snap = snap;

	cg.time = snap->serverTime;
	bg.time = cg.time;
	cg.oldTime = cg.time;

	for ( i = 0 ; i < MAX_GENTITIES ; i++ ) {
		cg_entities[i].currentValid = qfalse;
	}

	trap_MSS_FadeAllSounds( 1.0f, 0 );

	// set our local weapon selection pointer to
	// what the server has indicated the current weapon is
	CG_Respawn();
}

/*
===================
CG_TransitionSnapshot

The transition point from snap to nextSnap has passed
===================
*/
static void CG_TransitionSnapshot( void ) {
	centity_t           *cent;
	clientInfo_t        *ci;
	const clientState_t     *cs;
	snapshot_t          *oldFrame;
	playerState_t       *ops, *ps;
	XAnimTree                *animTree;
	int i;

	// clear the currentValid flag for all entities in the existing snapshot
	for ( i = 0 ; i < cg.snap->numEntities ; i++ ) {
		cg_entities[ cg.snap->entities[ i ].number ].currentValid = qfalse;
	}

	// clear the clientInfo of anyone who was in the old frame but is not
	// in the new one
	for ( i = 0 ; i < cg.snap->numClients ; i++ ) {
		cs = &cg.snap->clients[ i ];
		ci = &bgs.clientinfo[ cs->clientNum ];

		if ( ci->nextValid ) {
			ci->nextValid = qfalse;
		} else {
			animTree = ci->pXAnimTree;
			memset( ci, 0, sizeof( clientInfo_t ) );
			ci->pXAnimTree = animTree;

			CG_SafeDObjFree( cs->clientNum );
		}
	}

	// move nextSnap to snap and do the transitions
	oldFrame = cg.snap;
	cg.snap = cg.nextSnap;

	if ( cg.snap->ps.pm_flags & ( PMF_FOLLOW | PMF_INWORLD ) ) {
		cent = &cg_entities[ cg.snap->ps.clientNum ];
		cent->currentState = cent->nextState;
		cent->currentValid = qtrue;
	}

	for ( i = 0 ; i < cg.snap->numEntities ; i++ ) {
		cent = &cg_entities[ cg.snap->entities[ i ].number ];
		CG_TransitionEntity( cent );
	}

	ops = &oldFrame->ps;
	ps = &cg.snap->ps;

	// if we are not doing client side movement prediction for any
	// reason, then the client events and view changes will be issued now
	if ( cg.demoPlayback || ( cg.snap->ps.pm_flags & PMF_FOLLOW )
		 || cg_nopredict.integer || g_synchronousClients.integer ) {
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
	int i;
	entityState_t       *es;
	centity_t           *cent;
	clientInfo_t        *ci;
	const clientState_t     *cs;
	const char          *s;

	cg.nextSnap = snap;

	trap_DObjInvalidateSkels();
	CG_SetFrameInterpolation();

	// execute any server string commands before transitioning entities
	CG_ExecuteNewServerCommands( snap->serverCommandSequence );

	for ( num = 0 ; num < snap->numClients ; num++ ) {
		cs = &snap->clients[ num ];
		ci = &bgs.clientinfo[ cs->clientNum ];

		// remember the team from before this snapshot, for the obituaries
		ci->oldteam = ci->infoValid ? ci->team : cs->team;
		ci->infoValid = qtrue;
		ci->nextValid = qtrue;
		ci->clientNum = cs->clientNum;
		ci->team = cs->team;

		if ( strcmp( ci->name, cs->name ) ) {
			if ( ci->name[0] ) {
				CG_GameMessage( va( "%s^7 %s %s", ci->name,
									CG_SafeTranslateString( "CGAME_PLAYERRENAMES" ),
									cs->name ) );
			}
			Q_strncpyz( ci->name, cs->name, sizeof( ci->name ) );
		}

		s = CG_ConfigString( CS_MODELS + cs->modelindex );
		if ( strcmp( ci->model, s ) ) {
			Q_strncpyz( ci->model, s, sizeof( ci->model ) );
			ci->dobjDirty = 1;
		}

		for ( i = 0 ; i < MAX_ATTACHED_MODELS ; i++ ) {
			s = CG_ConfigString( CS_MODELS + cs->attachModelIndex[i] );
			if ( strcmp( ci->attachModelNames[i], s ) ) {
				Q_strncpyz( ci->attachModelNames[i], s, sizeof( ci->attachModelNames[i] ) );
				ci->dobjDirty = 1;
			}

			s = CG_ConfigString( CS_TAGS + cs->attachTagIndex[i] );
			if ( strcmp( ci->attachTagNames[i], s ) ) {
				Q_strncpyz( ci->attachTagNames[i], s, sizeof( ci->attachTagNames[i] ) );
				ci->dobjDirty = 1;
			}
		}
	}

	CG_UpdateHandViewmodels( CG_ConfigString( CS_MODELS + snap->ps.viewmodelIndex ) );

	cg.identifyClientNum = snap->ps.stats[STAT_IDENT_CLIENT_NUM];
	cg.identifyClientHealth = snap->ps.stats[STAT_IDENT_CLIENT_HEALTH];

	// if changing follow mode, don't interpolate
	if ( snap->ps.clientNum != cg.snap->ps.clientNum ) {
		cg_entities[ cg.snap->ps.clientNum ].currentValid = qfalse;
	}

	if ( snap->ps.pm_flags & ( PMF_FOLLOW | PMF_INWORLD ) ) {
		cent = &cg_entities[ snap->ps.clientNum ];
		BG_PlayerStateToEntityState( &snap->ps, &cent->nextState, qfalse );

		if ( cg.mapRestart
			 || snap->ps.stats[STAT_SPAWN_COUNT] != cg.snap->ps.stats[STAT_SPAWN_COUNT]
			 || snap->ps.clientNum != cg.snap->ps.clientNum ) {
			cg.snap->ps = snap->ps;
			CG_ResetEntity( cent );
			CG_Respawn();
		} else if ( !cent->currentValid
					|| ( ( cent->nextState.eFlags ^ cent->currentState.eFlags ) & EF_TELEPORT_BIT ) ) {
			cg.snap->ps = snap->ps;
			CG_ResetEntity( cent );
			// a teleport will not cause an error decay
			VectorClear( cg.predictedError );
		}
	} else {
		if ( cg.mapRestart
			 || snap->ps.stats[STAT_SPAWN_COUNT] != cg.snap->ps.stats[STAT_SPAWN_COUNT]
			 || snap->ps.clientNum != cg.snap->ps.clientNum ) {
			cg.snap->ps = snap->ps;
			CG_Respawn();
		}
	}

	// check for extrapolation errors
	for ( num = 0 ; num < snap->numEntities ; num++ ) {
		es = &snap->entities[num];
		cent = &cg_entities[ es->number ];

		cent->nextState = *es;

		// if this frame is a teleport, or the entity wasn't in the
		// previous frame, don't interpolate
		if ( !cent->currentValid
			 || ( ( es->eFlags ^ cent->currentState.eFlags ) & EF_TELEPORT_BIT ) ) {
			CG_ResetEntity( cent );
		}
	}

	for ( num = 0 ; num < snap->numClients ; num++ ) {
		cs = &snap->clients[ num ];
		cent = &cg_entities[ cs->clientNum ];

		CG_UpdatePlayerDObj( cent );
	}

	// sort out solid entities
	CG_BuildSolidList();

	for ( num = 0 ; num < snap->numEntities ; num++ ) {
		CG_CheckPreEvents( &cg_entities[ snap->entities[num].number ] );
	}
}

/*
========================
CG_ReadNextSnapshot

This is the only place new snapshots are requested
This may increment cgs.processedSnapshotNum multiple
times if the client system fails to return a
valid snapshot.
========================
*/
static snapshot_t *CG_ReadNextSnapshot( void ) {
	qboolean r;
	snapshot_t  *dest;

	if ( cg.latestSnapshotNum > cgs.processedSnapshotNum + 1000 ) {
		CG_Printf( "WARNING: CG_ReadNextSnapshot: way out of range, %i > %i\n",
				   cg.latestSnapshotNum, cgs.processedSnapshotNum );
	}

	while ( cgs.processedSnapshotNum < cg.latestSnapshotNum ) {
		// decide which of the two slots to load it into
		if ( cg.snap == &cg.activeSnapshots[0] ) {
			dest = &cg.activeSnapshots[1];
		} else {
			dest = &cg.activeSnapshots[0];
		}

		// try to read the snapshot from the client system
		cgs.processedSnapshotNum++;
		r = trap_GetSnapshot( cgs.processedSnapshotNum, dest );

		// if it succeeded, return
		if ( r ) {
			CG_AddLagometerSnapshotInfo( dest );
			return dest;
		}

		// a GetSnapshot will return failure if the snapshot
		// never arrived, or is so old that its entities
		// have been shoved off the end of the circular
		// buffer in the client system.

		// record as a dropped packet
		CG_AddLagometerSnapshotInfo( NULL );

		// If there are additional snapshots, continue trying to read them.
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

	bg.latestSnapshotTime = cg.latestSnapshotTime;

	// If we have yet to receive a snapshot, check for it.
	// Once we have gotten the first snapshot, cg.snap will
	// always have valid data for the rest of the game
	while ( !cg.snap ) {
		snap = CG_ReadNextSnapshot();
		if ( !snap ) {
			// we can't continue until we get a snapshot
			return;
		}

		// set our weapon selection to what
		// the playerstate is currently using
		if ( !( snap->snapFlags & SNAPFLAG_NOT_ACTIVE ) ) {
			CG_SetInitialSnapshot( snap );
			CG_SetNextSnap( snap );
			CG_TransitionSnapshot();
		}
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

			// server has been restarted
			if ( ( snap->snapFlags ^ cg.snap->snapFlags ) & SNAPFLAG_SERVERCOUNT ) {
				CG_SetInitialSnapshot( snap );
				CG_SetNextSnap( snap );
				CG_TransitionSnapshot();
				continue;
			}

			// if time went backwards, we have a level restart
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

	if ( cg.time - cg.snap->serverTime < 0 ) {
		// this can happen right after a vid_restart
		cg.time = cg.snap->serverTime;
		bg.time = cg.time;
	}
}
