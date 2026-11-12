// g_mover.cpp -- brush movers: doors, rotating and bobbing entities

#include "g_local.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* entityState_t.eFlags */
#define EF_MOVER_STOP           0x04000000      // will push otherwise

/* entityState_t.dmgFlags values, also used by GScr_SetCursorHint */
char *hintStrings[] = {
	"",                  // HINT_NONE
	"HINT_NONE",     // actually HINT_FORCENONE, but since this is being specified in the ent, the designer actually means HINT_FORCENONE
	"HINT_ACTIVATE",
	"HINT_NOACTIVATE",
	"HINT_DOOR",
	"HINT_DOOR_LOCKED",
	"HINT_MG42",
	"HINT_HEALTH",
	"HINT_LADDER",
	"HINT_EXIT",
	"HINT_FRIENDLY"
};

/*
===============================================================================

PUSHMOVE

===============================================================================
*/

typedef struct {
	gentity_t   *ent;
	vec3_t origin;
	float deltayaw;
} pushed_t;
pushed_t pushed[MAX_GENTITIES], *pushed_p;

/*
============
G_TestEntityPosition

============
*/
gentity_t *G_TestEntityPosition( gentity_t *ent, const vec3_t origin ) {
	trace_t tr;
	int mask;

	if ( ent->clipmask ) {
		// corpses aren't important
		if ( ent->r.contents == CONTENTS_CORPSE ) {
			return NULL;
		}
		mask = ent->clipmask;
	} else {
		mask = MASK_SOLID;
	}

	if ( ent->s.eType == ET_MISSILE ) {
		trap_Trace( &tr, origin, ent->r.mins, ent->r.maxs, origin, ent->r.ownerNum, mask );
	} else {
		trap_Trace( &tr, origin, ent->r.mins, ent->r.maxs, origin, ent->s.number, mask );
	}

	if ( tr.startsolid ) {
		return &g_entities[ tr.entityNum ];
	}

	return NULL;
}

/*
================
G_CreateRotationMatrix
================
*/
void G_CreateRotationMatrix( const vec3_t angles, vec3_t matrix[3] ) {
	AngleVectors( angles, matrix[0], matrix[1], matrix[2] );
	VectorInverse( matrix[1] );
}

/*
================
G_TransposeMatrix
================
*/
void G_TransposeMatrix( const vec3_t matrix[3], vec3_t transpose[3] ) {
	int i, j;

	for ( i = 0; i < 3; i++ ) {
		for ( j = 0; j < 3; j++ ) {
			transpose[i][j] = matrix[j][i];
		}
	}
}

/*
================
G_RotatePoint
================
*/
void G_RotatePoint( vec3_t point, const vec3_t matrix[3] ) {
	vec3_t tvec;

	VectorCopy( point, tvec );
	point[0] = DotProduct( matrix[0], tvec );
	point[1] = DotProduct( matrix[1], tvec );
	point[2] = DotProduct( matrix[2], tvec );
}

/*
==================
G_TryPushingEntity

Returns qfalse if the move is blocked
==================
*/
qboolean G_TryPushingEntity( gentity_t *check, gentity_t *pusher, vec3_t move, vec3_t amove ) {
	vec3_t org, org2, move2;
	vec3_t matrix[3], transpose[3];
	vec3_t pos;
	float x, fx, y, fy, z, fz;
#define JITTER_INC  4
#define JITTER_MAX  ( check->r.maxs[0] / 2.0 )

	// EF_MOVER_STOP will just stop when contacting another entity
	// instead of pushing it, but entities can still ride on top of it
	if ( ( pusher->s.eFlags & EF_MOVER_STOP ) &&
		 check->s.groundEntityNum != pusher->s.number ) {
		return qfalse;
	}

	// try moving the contacted entity
	VectorAdd( check->r.currentOrigin, move, pos );

	// figure movement due to the pusher's amove
	G_CreateRotationMatrix( amove, transpose );
	G_TransposeMatrix( (const vec3_t *)transpose, matrix );
	VectorSubtract( pos, pusher->r.currentOrigin, org );
	VectorCopy( org, org2 );
	G_RotatePoint( org2, (const vec3_t *)matrix );
	VectorSubtract( org2, org, move2 );
	VectorAdd( pos, move2, pos );

	if ( !G_TestEntityPosition( check, pos ) ) {
		// pushed ok
		// may have pushed them off an edge
		if ( check->s.groundEntityNum != pusher->s.number ) {
			check->s.groundEntityNum = ENTITYNUM_NONE;
		}
		VectorCopy( pos, check->r.currentOrigin );
		VectorCopy( pos, check->s.pos.trBase );
		if ( check->client ) {
			// make sure the client's view rotates when on a rotating mover
			check->client->ps.delta_angles[YAW] += ANGLE2SHORT( amove[YAW] );
			VectorCopy( pos, check->client->ps.origin );
		} else if ( check->actor ) {
			Actor_SetDesiredBodyAngle( &check->actor->CodeOrient, check->actor->CodeOrient.fDesiredBodyYaw + amove[YAW] );
			Actor_SetDesiredBodyAngle( &check->actor->ScriptOrient, check->actor->ScriptOrient.fDesiredBodyYaw + amove[YAW] );
		}
		pushed_p++;
		return qtrue;
	}

	// RF, if still not valid, move them around to see if we can find a good spot
	if ( JITTER_MAX > JITTER_INC ) {
		VectorCopy( pos, org );
		for ( z = 0; z < JITTER_MAX; z += JITTER_INC )
			for ( fz = -z; fz <= z; fz += 2 * z ) {
				for ( x = JITTER_INC; x < JITTER_MAX; x += JITTER_INC )
					for ( fx = -x; fx <= x; fx += 2 * x ) {
						for ( y = JITTER_INC; y < JITTER_MAX; y += JITTER_INC )
							for ( fy = -y; fy <= y; fy += 2 * y ) {
								VectorSet( move2, fx, fy, fz );
								VectorAdd( org, move2, org2 );

								//
								// do the test
								if ( !G_TestEntityPosition( check, org2 ) ) {
									// pushed ok
									if ( check->s.groundEntityNum != pusher->s.number ) {
										check->s.groundEntityNum = ENTITYNUM_NONE;
									}
									VectorCopy( org2, check->r.currentOrigin );
									VectorCopy( org2, check->s.pos.trBase );
									if ( check->client ) {
										check->client->ps.delta_angles[YAW] += ANGLE2SHORT( amove[YAW] );
										VectorCopy( org2, check->client->ps.origin );
									} else if ( check->actor ) {
										Actor_SetDesiredBodyAngle( &check->actor->CodeOrient,
																   check->actor->CodeOrient.fDesiredBodyYaw + amove[YAW] );
										Actor_SetDesiredBodyAngle( &check->actor->ScriptOrient,
																   check->actor->ScriptOrient.fDesiredBodyYaw + amove[YAW] );
									}
									pushed_p++;
									return qtrue;
								}
							}
					}
				if ( !fz ) {
					break;
				}
			}
	}

	// if it is ok to leave in the old position, do it
	// this is only relevent for riding entities, not pushed
	// Sliding trapdoors can cause this.
	if ( !G_TestEntityPosition( check, check->r.currentOrigin ) ) {
		check->s.groundEntityNum = ENTITYNUM_NONE;
		return qtrue;
	}

	// blocked
	return qfalse;
}

/*
============
G_MoverPush

Objects need to be moved back on a failed push,
otherwise riders would continue to slide.
If qfalse is returned, *obstacle will be the blocking entity
============
*/
qboolean G_MoverPush( gentity_t *pusher, vec3_t move, vec3_t amove, gentity_t **obstacle ) {
	int i, e;
	gentity_t   *check;
	vec3_t mins, maxs;
	int entityList[MAX_GENTITIES];
	int moveList[MAX_GENTITIES];
	int listedEntities, moveEntities;
	vec3_t totalMins, totalMaxs;

	*obstacle = NULL;

	// mins/maxs are the bounds at the destination
	// totalMins / totalMaxs are the bounds for the entire move
	if ( pusher->r.currentAngles[0] || pusher->r.currentAngles[1] || pusher->r.currentAngles[2]
		 || amove[0] || amove[1] || amove[2] ) {
		float radius;

		radius = RadiusFromBounds( pusher->r.mins, pusher->r.maxs );
		for ( i = 0; i < 3; i++ ) {
			mins[i] = pusher->r.currentOrigin[i] - radius + move[i];
			maxs[i] = pusher->r.currentOrigin[i] + move[i] + radius;
			totalMins[i] = pusher->r.currentOrigin[i] - radius;
			totalMaxs[i] = pusher->r.currentOrigin[i] + radius;
		}
	} else {
		for ( i = 0 ; i < 3 ; i++ ) {
			mins[i] = pusher->r.absmin[i] + move[i];
			maxs[i] = pusher->r.absmax[i] + move[i];
		}

		VectorCopy( pusher->r.absmin, totalMins );
		VectorCopy( pusher->r.absmax, totalMaxs );
	}
	for ( i = 0; i < 3; i++ ) {
		if ( move[i] > 0 ) {
			totalMaxs[i] += move[i];
		} else {
			totalMins[i] += move[i];
		}
	}

	// unlink the pusher so we don't get it in the entityList
	trap_UnlinkEntity( pusher );

	// everything that can be pushed
	listedEntities = trap_EntitiesInBox( totalMins, totalMaxs, entityList, MAX_GENTITIES, 0x0600C180 );

	// move the pusher to it's final position
	VectorAdd( pusher->r.currentOrigin, move, pusher->r.currentOrigin );
	VectorAdd( pusher->r.currentAngles, amove, pusher->r.currentAngles );
	trap_LinkEntity( pusher );

	moveEntities = 0;
	// see if any solid entities are inside the final position
	for ( e = 0 ; e < listedEntities ; e++ ) {
		check = &g_entities[ entityList[ e ] ];

		// only push items, players and actors
		if ( check->s.eType != ET_MISSILE && check->s.eType != ET_ITEM && check->s.eType != ET_PLAYER
			 && check->s.eType != ET_ACTOR && check->s.eType != ET_ACTOR_CORPSE && !check->physicsObject ) {
			continue;
		}

		// if the entity is standing on the pusher, it will definitely be moved
		if ( check->s.groundEntityNum != pusher->s.number ) {
			// see if the ent needs to be tested
			if ( check->r.absmin[0] >= maxs[0]
				 || check->r.absmin[1] >= maxs[1]
				 || check->r.absmin[2] >= maxs[2]
				 || check->r.absmax[0] <= mins[0]
				 || check->r.absmax[1] <= mins[1]
				 || check->r.absmax[2] <= mins[2] ) {
				continue;
			}
			// see if the ent's bbox is inside the pusher's final position
			// this does allow a fast moving object to pass through a thin entity...
			if ( G_TestEntityPosition( check, check->r.currentOrigin ) != pusher ) {
				continue;
			}
		}

		moveList[moveEntities++] = entityList[e];
	}

	// unlink all to be moved entities so they cannot get stuck in each other
	for ( e = 0; e < moveEntities; e++ ) {
		check = &g_entities[ moveList[e] ];

		trap_UnlinkEntity( check );
	}

	for ( e = 0; e < moveEntities; e++ ) {
		check = &g_entities[ moveList[e] ];

		// save off the old position
		pushed_p->ent = check;
		VectorCopy( check->r.currentOrigin, pushed_p->origin );
		pushed_p->deltayaw = amove[YAW];

		// the entity needs to be pushed
		if ( G_TryPushingEntity( check, pusher, move, amove ) ) {
			// link it in now so nothing else tries to clip into us
			trap_LinkEntity( check );
			continue;
		}

		// the move was blocked by an entity

		// items and corpses never block
		if ( check->s.eType == ET_ITEM || check->s.eType == ET_ACTOR_CORPSE ) {
			trap_LinkEntity( check );
			continue;
		}

		// bobbing entities are instant-kill and never get blocked
		if ( pusher->s.pos.trType == TR_SINE || pusher->s.apos.trType == TR_SINE ) {
			G_Damage( check, pusher, pusher, NULL, NULL, 99999, 0, MOD_CRUSH, HITLOC_NONE );
			continue;
		}

		// save off the obstacle so we can call the block function (crush, etc)
		*obstacle = check;

		// movement failed
		return qfalse;
	}

	// link all entities at their final position
	for ( e = 0; e < moveEntities; e++ ) {
		check = &g_entities[ moveList[e] ];

		trap_LinkEntity( check );
	}
	// movement was successfull
	return qtrue;
}

/*
=================
G_MoverTeam
=================
*/
void G_MoverTeam( gentity_t *ent ) {
	vec3_t move, amove;
	gentity_t   *part, *obstacle, *check;
	pushed_t    *p;
	vec3_t origin, angles;

	obstacle = NULL;

	// make sure all team slaves can move before commiting
	// any moves or calling any think functions
	// if the move is blocked, all moved objects will be backed out
	pushed_p = pushed;
	for ( part = ent ; part ; part = part->teamchain ) {
		// get current position
		BG_EvaluateTrajectory( &part->s.pos, level.time, origin );
		BG_EvaluateTrajectory( &part->s.apos, level.time, angles );
		VectorSubtract( origin, part->r.currentOrigin, move );
		VectorSubtract( angles, part->r.currentAngles, amove );

		if ( !G_MoverPush( part, move, amove, &obstacle ) ) {
			break;  // move was blocked
		}
	}

	if ( part ) {
		// move back any entities we already moved
		// go backwards, so if the same entity was pushed
		// twice, it goes back to the original position
		for ( p = pushed_p - 1 ; p >= pushed ; p-- ) {
			check = p->ent;
			VectorCopy( p->origin, check->r.currentOrigin );
			VectorCopy( p->origin, check->s.pos.trBase );
			if ( check->client ) {
				check->client->ps.delta_angles[YAW] -= ANGLE2SHORT( p->deltayaw );
				VectorCopy( p->origin, check->client->ps.origin );
			} else if ( check->actor ) {
				Actor_SetDesiredBodyAngle( &check->actor->CodeOrient, check->actor->CodeOrient.fDesiredBodyYaw - p->deltayaw );
				Actor_SetDesiredBodyAngle( &check->actor->ScriptOrient, check->actor->ScriptOrient.fDesiredBodyYaw - p->deltayaw );
			}
			trap_LinkEntity( check );
		}

		// go back to the previous position
		for ( part = ent ; part ; part = part->teamchain ) {
			part->s.pos.trTime += level.time - level.previousTime;
			part->s.apos.trTime += level.time - level.previousTime;
			BG_EvaluateTrajectory( &part->s.pos, level.time, part->r.currentOrigin );
			BG_EvaluateTrajectory( &part->s.apos, level.time, part->r.currentAngles );
			trap_LinkEntity( part );
		}

		// if the pusher has a "blocked" function, call it
		if ( ent->blocked ) {
			g_blockedFuncs[ent->blocked]( ent, obstacle );
		}
		return;
	}

	// the move succeeded: the actors that were pushed need new paths
	for ( p = pushed_p - 1 ; p >= pushed ; p-- ) {
		check = p->ent;
		if ( check->actor ) {
			Actor_ClearPath( check->actor );
			check->actor->sentient->bNearestNodeValid = qfalse;
		}
	}

	for ( part = ent ; part ; part = part->teamchain ) {
		// call the reached function if time is at or past end point

		// opening/closing sliding door
		if ( part->s.pos.trType != TR_STATIONARY ) {
			if ( level.time >= part->s.pos.trTime + part->s.pos.trDuration ) {
				if ( part->reached ) {
					g_reachedFuncs[part->reached]( part );
				}
			}
		}
		// opening or closing rotating door
		if ( part->s.apos.trType != TR_STATIONARY ) {
			if ( level.time >= part->s.apos.trTime + part->s.apos.trDuration ) {
				if ( part->reached ) {
					g_reachedFuncs[part->reached]( part );
				}
			}
		}
	}
}

/*
================
G_RunMover

================
*/
void G_RunMover( gentity_t *ent ) {
	// an animscripted mover follows its animation
	if ( ent->scripted ) {
		G_Animscripted_Think( ent );

		G_SetOrigin( ent, ent->r.currentOrigin );
		G_SetAngle( ent, ent->r.currentAngles );
		trap_LinkEntity( ent );

		if ( ent->scripted ) {
			ent->s.pos.trType = TR_INTERPOLATE;
			ent->s.apos.trType = TR_INTERPOLATE;

			G_RunThink( ent );
			return;
		}
	}

	if ( ent->tagInfo ) {
		G_GeneralLink( ent );
	} else if ( ent->flags & FL_TEAMSLAVE ) {
		// if not a team captain, don't do anything, because
		// the captain will handle everything
		// FIXME
		// hack to fix problem of tram car slaves being linked
		// after being unlinked in G_FindTeams
		if ( ent->r.linked && ent->classname == scr_const.func_tramcar ) {
			trap_UnlinkEntity( ent );
		} else if ( ent->r.linked && ent->classname == scr_const.func_rotating ) {
			trap_UnlinkEntity( ent );
		}
		return;
	}
	// if stationary at one of the positions, don't move anything
	else if ( ent->s.pos.trType != TR_STATIONARY || ent->s.apos.trType != TR_STATIONARY ) {
		G_MoverTeam( ent );
	}

	// check think function
	G_RunThink( ent );
}

/*
============================================================================

GENERAL MOVERS

Doors, plats, and buttons are all binary (two position) movers
Pos1 is "at rest", pos2 is "activated"
============================================================================
*/

/*
===============
SetMoverState
===============
*/
void SetMoverState( gentity_t *ent, moverState_t moverState, int time ) {
	vec3_t delta;
	float f;
	qboolean soft;

	soft = ( ent->flags & FL_SOFTACTIVATE );
	if ( ent->flags & FL_HARDACTIVATE ) {
		soft = qfalse;
	}

	ent->moverState     = moverState;
	ent->s.pos.trTime   = time;
	ent->s.apos.trTime  = time;
	switch ( moverState ) {
	case MOVER_POS1:
		VectorCopy( ent->pos1, ent->s.pos.trBase );
		ent->s.pos.trType = TR_STATIONARY;
		ent->active = qfalse;
		break;
	case MOVER_POS2:
		VectorCopy( ent->pos2, ent->s.pos.trBase );
		ent->s.pos.trType = TR_STATIONARY;
		break;

	case MOVER_POS3:
		VectorCopy( ent->pos3, ent->s.pos.trBase );
		ent->s.pos.trType = TR_STATIONARY;
		break;

	case MOVER_2TO3:
		VectorCopy( ent->pos2, ent->s.pos.trBase );
		VectorSubtract( ent->pos3, ent->pos2, delta );
		f = 1000.0f / ent->s.pos.trDuration;
		VectorScale( delta, f, ent->s.pos.trDelta );
		ent->s.pos.trType = TR_LINEAR_STOP;
		break;
	case MOVER_3TO2:
		VectorCopy( ent->pos3, ent->s.pos.trBase );
		VectorSubtract( ent->pos2, ent->pos3, delta );
		f = 1000.0f / ent->s.pos.trDuration;
		VectorScale( delta, f, ent->s.pos.trDelta );
		ent->s.pos.trType = TR_LINEAR_STOP;
		break;

	case MOVER_1TO2:        // opening
		VectorCopy( ent->pos1, ent->s.pos.trBase );
		VectorSubtract( ent->pos2, ent->pos1, delta );
		ent->s.pos.trDuration = ent->gDuration;
		f = 1000.0f / ent->s.pos.trDuration;
		VectorScale( delta, f, ent->s.pos.trDelta );
		ent->s.pos.trType = TR_LINEAR_STOP;
		break;
	case MOVER_2TO1:        // closing
		VectorCopy( ent->pos2, ent->s.pos.trBase );
		VectorSubtract( ent->pos1, ent->pos2, delta );
		if ( ent->closespeed ) {                        // handle doors with different close speeds
			ent->s.pos.trDuration = ent->gDurationBack;
			f = 1000.0f / ent->gDurationBack;
		} else {
			ent->s.pos.trDuration = ent->gDuration;
			f = 1000.0f / ent->s.pos.trDuration;
		}
		VectorScale( delta, f, ent->s.pos.trDelta );
		ent->s.pos.trType = TR_LINEAR_STOP;
		break;

	case MOVER_POS1ROTATE:      // at close
		VectorCopy( ent->r.currentAngles, ent->s.apos.trBase );
		ent->s.apos.trType = TR_STATIONARY;
		break;
	case MOVER_POS2ROTATE:      // at open
		VectorCopy( ent->r.currentAngles, ent->s.apos.trBase );
		ent->s.apos.trType = TR_STATIONARY;
		break;
	case MOVER_1TO2ROTATE:      // opening
		VectorClear( ent->s.apos.trBase );              // set base to start position {0,0,0}

		if ( soft ) {
			f = 500.0f / ent->gDuration;         // 1/2 speed when soft opened
			ent->s.apos.trDuration = ent->gDuration * 2;
		} else {
			f = 1000.0f / ent->gDuration;
			ent->s.apos.trDuration = ent->gDuration;
		}
		VectorScale( ent->rotate, f * ent->angle, ent->s.apos.trDelta );
		ent->s.apos.trType = TR_LINEAR_STOP;
		break;
	case MOVER_2TO1ROTATE:      // closing
		VectorScale( ent->rotate, ent->angle, ent->s.apos.trBase );      // set base to end position
		// (soft closes at 1/2 speed)
		f = 1000.0f / ent->gDuration;
		ent->s.apos.trDuration = ent->gDuration;
		if ( soft ) {
			ent->s.apos.trDuration *= 2;
			f *= 0.5f;
		}
		VectorScale( ent->s.apos.trBase, -f, ent->s.apos.trDelta );
		ent->s.apos.trType = TR_LINEAR_STOP;
		ent->active = qfalse;
		break;
	}

	BG_EvaluateTrajectory( &ent->s.pos, level.time, ent->r.currentOrigin );

	// RF, added this for bats, but this is safe for all movers, since if they
	// aren't solid, and aren't visible to the client, they don't need to be linked
	if ( !( ent->r.svFlags & SVF_NOCLIENT ) || ( ent->r.contents ) ) {
		trap_LinkEntity( ent );
	}

	UpdatePaths( ent );
}

/*
================
UpdatePaths

A dynamic path door blocks the paths through it unless it is closed and
unlocked.
================
*/
void UpdatePaths( gentity_t *ent ) {
	if ( !( ent->flags & FL_DYNAMICPATH ) ) {
		return;
	}

	switch ( ent->moverState ) {
	case MOVER_POS1ROTATE:
		if ( !ent->key ) {
			break;
		}
		// fall through
	case MOVER_POS2ROTATE:
		Path_DisconnectPathsForEntity( ent );
		return;
	}
	Path_ConnectPathsForEntity( ent );
}

/*
================
MatchTeam

All entities in a mover team will move from pos1 to pos2
in the same amount of time
================
*/
void MatchTeam( gentity_t *teamLeader, moverState_t moverState, int time ) {
	gentity_t       *slave;

	for ( slave = teamLeader ; slave ; slave = slave->teamchain ) {

		// pass along flags for how door was activated
		if ( teamLeader->flags & FL_SOFTACTIVATE ) {
			slave->flags |= FL_SOFTACTIVATE;
		}

		SetMoverState( slave, moverState, time );
	}
}

/*
MatchTeamReverseAngleOnSlaves

the activator was blocking the door so reverse its direction
*/
void MatchTeamReverseAngleOnSlaves( gentity_t *teamLeader, moverState_t moverState, int time ) {
	gentity_t       *slave;

	for ( slave = teamLeader ; slave ; slave = slave->teamchain ) {
		// reverse open dir for teamLeader and all slaves
		slave->angle *= -1;

		// pass along flags for how door was activated
		if ( teamLeader->flags & FL_SOFTACTIVATE ) {
			slave->flags |= FL_SOFTACTIVATE;
		}

		SetMoverState( slave, moverState, time );
	}
}

/*
================
ReturnToPos1
================
*/
void ReturnToPos1( gentity_t *ent ) {
	MatchTeam( ent, MOVER_2TO1, level.time );

	// play starting sound
	G_PlaySoundAlias( ent, ent->sound2to1 );

	// set looping sound
	ent->s.loopSound = ent->sound3to2;
}

/*
================
ReturnToPos2
================
*/
void ReturnToPos2( gentity_t *ent ) {
	MatchTeam( ent, MOVER_3TO2, level.time );

	// looping sound
	ent->s.loopSound = ent->soundLoop;

	// starting sound
	G_PlaySoundAlias( ent, ent->sound3to2 );
}

/*
================
GotoPos3
================
*/
void GotoPos3( gentity_t *ent ) {
	MatchTeam( ent, MOVER_2TO3, level.time );

	// looping sound
	ent->s.loopSound = ent->soundLoop;

	// starting sound
	G_PlaySoundAlias( ent, ent->sound2to3 );
}

/*
================
ReturnToPos1Rotate
	closing
================
*/
void ReturnToPos1Rotate( gentity_t *ent ) {
	qboolean inPVS = qfalse;
	gentity_t   *player;

	MatchTeam( ent, MOVER_2TO1ROTATE, level.time );

	player = G_Find( NULL, FOFS( classname ), scr_const.player );

	if ( player ) {
		inPVS = trap_InPVS( player->r.currentOrigin, ent->r.currentOrigin );
	}

	// play starting sound
	if ( inPVS ) {
		if ( ( ent->flags & FL_SOFTACTIVATE ) && !( ent->flags & FL_HARDACTIVATE ) ) {
			G_PlaySoundAlias( ent, ent->soundSoftclose );
		} else {
			G_PlaySoundAlias( ent, ent->sound2to1 );
		}
	}

	ent->s.loopSound = ent->sound3to2;
}

/*
================
Reached_BinaryMover
================
*/
void Reached_BinaryMover( gentity_t *ent ) {
	qboolean soft = qfalse;

	// stop the looping sound
	ent->s.loopSound = 0;

	if ( ent->flags & FL_SOFTACTIVATE ) {
		soft = qtrue;
	}
	if ( ent->flags & FL_HARDACTIVATE ) {
		soft = qfalse;
	}

	if ( ent->moverState == MOVER_1TO2 ) {
		// reached pos2
		SetMoverState( ent, MOVER_POS2, level.time );

		// play sound
		if ( soft ) {
			G_PlaySoundAlias( ent, ent->soundSoftendo );
		} else {
			G_PlaySoundAlias( ent, ent->soundPos2 );
		}

		if ( !ent->activator ) {
			ent->activator = ent;
		}

		if ( ent->flags & FL_TOGGLE ) {
			ent->active = qfalse;
			ent->think = THINK_RETURNTOPOS1;
			ent->nextthink = 0;
			return;
		}

		// return to pos1 after a delay
		if ( ent->wait != -1000 ) {
			ent->think = THINK_RETURNTOPOS1;
			ent->nextthink = level.time + (int)ent->wait;
		}
	} else if ( ent->moverState == MOVER_2TO1 ) {
		// reached pos1
		SetMoverState( ent, MOVER_POS1, level.time );

		// play sound
		if ( soft ) {
			G_PlaySoundAlias( ent, ent->soundSoftendc );
		} else {
			G_PlaySoundAlias( ent, ent->soundPos1 );
		}

		// close areaportals
		if ( ent->teammaster == ent || !ent->teammaster ) {
			trap_AdjustAreaPortalState( ent, qfalse );
		}
	} else if ( ent->moverState == MOVER_1TO2ROTATE ) {
		// reached pos2
		SetMoverState( ent, MOVER_POS2ROTATE, level.time );

		// play sound
		if ( soft ) {
			G_PlaySoundAlias( ent, ent->soundSoftendo );
		} else {
			G_PlaySoundAlias( ent, ent->soundPos2 );
		}

		if ( !ent->activator ) {
			ent->activator = ent;
		}

		if ( ent->flags & FL_TOGGLE ) {
			ent->active = qfalse;
			ent->nextthink = 0;
			ent->think = THINK_RETURNTOPOS1ROTATE;
			return;
		}

		// return to pos1 after a delay
		if ( ent->wait != -1000 ) {
			ent->think = THINK_RETURNTOPOS1ROTATE;
			ent->nextthink = level.time + (int)ent->wait;
		}
	} else if ( ent->moverState == MOVER_2TO1ROTATE ) {
		// reached pos1
		SetMoverState( ent, MOVER_POS1ROTATE, level.time );

		// to stop sound from being requested if not in pvs anoying bug
		{
			qboolean inPVS = qfalse;
			gentity_t *player;

			player = G_Find( NULL, FOFS( classname ), scr_const.player );

			if ( player ) {
				inPVS = trap_InPVS( player->r.currentOrigin, ent->r.currentOrigin );
			}

			// play sound
			if ( inPVS ) {
				if ( soft ) {
					G_PlaySoundAlias( ent, ent->soundSoftendc );
				} else {
					G_PlaySoundAlias( ent, ent->soundPos1 );
				}
			}
		}

		// clear the 'soft' flag
		ent->flags &= ~FL_SOFTACTIVATE;

		// close areaportals
		if ( ent->teammaster == ent || !ent->teammaster ) {
			trap_AdjustAreaPortalState( ent, qfalse );
		}
	} else {
		G_Error( "Reached_BinaryMover: bad moverState" );
	}
}

/*
================
IsBinaryMoverBlocked
================
*/
qboolean IsBinaryMoverBlocked( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	vec3_t dir, angles;
	vec3_t pos;
	vec3_t vec;
	float dot;
	vec3_t forward;

	if ( ent->classname != scr_const.func_door_rotating ) {
		return qfalse;
	}

	if ( ent->spawnflags & 32 ) {
		return qfalse;
	}

	VectorAdd( ent->r.absmin, ent->r.absmax, pos );
	VectorScale( pos, 0.5f, pos );

	VectorSubtract( pos, ent->r.currentOrigin, dir );
	vectoangles( dir, angles );

	if ( ent->rotate[YAW] ) {
		angles[YAW] += ent->angle;
	} else if ( ent->rotate[PITCH] ) {
		angles[PITCH] += ent->angle;
	}

	AngleVectors( angles, forward, NULL, NULL );

	VectorSubtract( activator->r.currentOrigin, pos, vec );

	VectorNormalize( vec );
	dot = DotProduct( vec, forward );

	if ( dot >= 0 ) {
		return qtrue;
	} else {
		return qfalse;
	}
}

/*
================
Use_BinaryMover
================
*/
void Use_BinaryMover( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	qboolean soft = qfalse;
	qboolean isblocked = qfalse;
	qboolean nosound = qfalse;

	if ( ent->flags & FL_SOFTACTIVATE ) {
		soft = qtrue;
	}
	if ( ent->flags & FL_HARDACTIVATE ) {
		soft = qfalse;
	}

	if ( level.time <= 4000 ) { // hack.  don't play door sounds if in the first /four/ seconds of game
		nosound = qtrue;
	}

	// only the master should be used
	if ( ent->flags & FL_TEAMSLAVE ) {

		// pass along flags for how door was activated
		if ( soft ) {
			ent->teammaster->flags |= FL_SOFTACTIVATE;
		}

		Use_BinaryMover( ent->teammaster, other, activator );
		return;
	}

	// only check for blocking when opening, otherwise the door has no choice
	if ( ent->moverState == MOVER_POS1 || ent->moverState == MOVER_POS1ROTATE ) {
		isblocked = IsBinaryMoverBlocked( ent, other, activator );
	}

	if ( isblocked ) {
		// start moving 50 msec later, becase if this was player
		// triggered, level.time hasn't been advanced yet
		MatchTeamReverseAngleOnSlaves( ent, MOVER_1TO2ROTATE, level.time + 50 );

		// starting sound
		if ( !nosound ) {
			if ( soft ) {
				G_PlaySoundAlias( ent, ent->soundSoftopen );
			} else {
				// the actors hear a door being opened
				if ( activator && activator->sentient ) {
					Actor_BroadcastPointEvent( activator, AI_EV_DOOR_OPEN, 0, ent->r.currentOrigin, 0 );
				}
				G_PlaySoundAlias( ent, ent->sound1to2 );
			}
		}

		ent->s.loopSound = 0;

		// looping sound
		if ( !nosound ) {
			ent->s.loopSound = ent->sound2to3;
		}

		// open areaportal
		if ( ent->teammaster == ent || !ent->teammaster ) {
			trap_AdjustAreaPortalState( ent, qtrue );
		}
		return;
	}

	ent->activator = activator;

	if ( ent->nextTrain && ent->nextTrain->wait == -1 && ent->nextTrain->count == 1 ) {
		ent->nextTrain->count = 0;
		return;
	}

	if ( ent->moverState == MOVER_POS1 ) {

		// start moving 50 msec later, becase if this was player
		// triggered, level.time hasn't been advanced yet
		MatchTeam( ent, MOVER_1TO2, level.time + 50 );

		// play starting sound
		if ( !nosound ) {
			G_PlaySoundAlias( ent, ent->sound1to2 );
		}

		ent->s.loopSound = 0;

		// set looping sound
		if ( !nosound ) {
			ent->s.loopSound = ent->sound2to3;
		}

		// open areaportal
		if ( ent->teammaster == ent || !ent->teammaster ) {
			trap_AdjustAreaPortalState( ent, qtrue );
		}
		return;
	}

	if ( ent->moverState == MOVER_POS1ROTATE ) {

		MatchTeam( ent, MOVER_1TO2ROTATE, level.time + 50 );

		// play starting sound
		if ( !nosound ) {
			if ( soft ) {
				G_PlaySoundAlias( ent, ent->soundSoftopen );
			} else {
				// the actors hear a door being opened
				if ( activator && activator->sentient ) {
					Actor_BroadcastPointEvent( activator, AI_EV_DOOR_OPEN, 0, ent->r.currentOrigin, 0 );
				}
				G_PlaySoundAlias( ent, ent->sound1to2 );
			}
		}

		ent->s.loopSound = 0;

		// set looping sound
		if ( !nosound ) {
			ent->s.loopSound = ent->sound2to3;
		}

		// open areaportal
		if ( ent->teammaster == ent || !ent->teammaster ) {
			trap_AdjustAreaPortalState( ent, qtrue );
		}
		return;
	}

	// if all the way up, just delay before coming down
	if ( ent->moverState == MOVER_POS2 ) {
		if ( ent->flags & FL_TOGGLE ) {
			ent->nextthink = level.time + 50;
			return;
		}

		if ( ent->wait != -1000 ) {
			ent->nextthink = level.time + (int)ent->wait;
		}
		return;
	}

	// if all the way up, just delay before coming down
	if ( ent->moverState == MOVER_POS2ROTATE ) {
		if ( ent->flags & FL_TOGGLE ) {
			ent->nextthink = level.time + 50;   // do it *now* for toggles
		} else {
			ent->nextthink = level.time + (int)ent->wait;
		}
		return;
	}

	// only partway down before reversing
	if ( ent->moverState == MOVER_2TO1 ) {
		Blocked_Door( ent, NULL );

		if ( !nosound ) {
			G_PlaySoundAlias( ent, ent->sound1to2 );
		}
		return;
	}

	// only partway up before reversing
	if ( ent->moverState == MOVER_1TO2 ) {
		Blocked_Door( ent, NULL );

		if ( !nosound ) {
			G_PlaySoundAlias( ent, ent->sound2to1 );
		}
		return;
	}

	// only partway closed before reversing
	if ( ent->moverState == MOVER_2TO1ROTATE ) {
		Blocked_DoorRotate( ent, NULL );

		if ( !nosound ) {
			G_PlaySoundAlias( ent, ent->sound1to2 );
		}
		return;
	}

	// only partway open before reversing
	if ( ent->moverState == MOVER_1TO2ROTATE ) {
		Blocked_DoorRotate( ent, NULL );

		if ( !nosound ) {
			if ( soft ) {
				G_PlaySoundAlias( ent, ent->soundSoftclose );
			} else {
				G_PlaySoundAlias( ent, ent->sound2to1 );
			}
		}
		return;
	}
}

/*
================
InitMover

"pos1", "pos2", and "speed" should be set before calling,
so the movement delta can be calculated
================
*/
void InitMover( gentity_t *ent ) {
	vec3_t move;
	float distance;
	float light;
	vec3_t color;
	qboolean lightSet, colorSet;
	char        *sound;

	// if the "loopsound" key is set, use a constant looping sound when moving
	if ( G_SpawnString( "noise", "100", &sound ) ) {
		ent->s.loopSound = G_SoundAliasIndex( sound );
	}

	// if the "color" or "light" keys are set, setup constantLight
	lightSet = G_SpawnFloat( "light", "100", &light );
	colorSet = G_SpawnVector( "color", "1 1 1", color );
	if ( lightSet || colorSet ) {
		int r, g, b, i;

		r = color[0] * 255;
		if ( r > 255 ) {
			r = 255;
		}
		g = color[1] * 255;
		if ( g > 255 ) {
			g = 255;
		}
		b = color[2] * 255;
		if ( b > 255 ) {
			b = 255;
		}
		i = light * 0.25f;
		if ( i > 255 ) {
			i = 255;
		}
		ent->s.constantLight = r | ( g << 8 ) | ( b << 16 ) | ( i << 24 );
	}

	if ( ent->classname == scr_const.func_rotating ) {
		ent->use = USE_FUNC_ROTATE;
		ent->reached = REACHED_NONE; // rotating can never reach
	} else {
		ent->use = USE_BINARYMOVER;
		ent->reached = REACHED_BINARYMOVER;
	}

	ent->moverState = MOVER_POS1;
	ent->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	ent->s.eType = ET_MOVER;

	VectorCopy( ent->pos1, ent->r.currentOrigin );
	trap_LinkEntity( ent );

	ent->s.pos.trType = TR_STATIONARY;
	VectorCopy( ent->pos1, ent->s.pos.trBase );

	// calculate time to reach second position from speed
	VectorSubtract( ent->pos2, ent->pos1, move );
	distance = VectorLength( move );
	if ( !ent->speed ) {
		ent->speed = 100;
	}

	// open time based on speed
	ent->s.pos.trDuration = distance * 1000 / ent->speed;
	if ( ent->s.pos.trDuration <= 0 ) {
		ent->s.pos.trDuration = 1;
	}
	ent->gDurationBack = ent->gDuration = ent->s.pos.trDuration;

	// close time based on speed
	if ( ent->closespeed ) {
		ent->gDurationBack = distance * 1000 / ent->closespeed;
		if ( ent->gDurationBack <= 0 ) {
			ent->gDurationBack = 1;
		}
	}
}

/*
================
InitMoverRotate

"pos1", "pos2", and "speed" should be set before calling,
so the movement delta can be calculated
================
*/
void InitMoverRotate( gentity_t *ent ) {
	float light;
	vec3_t color;
	qboolean lightSet, colorSet;

	// if the "color" or "light" keys are set, setup constantLight
	lightSet = G_SpawnFloat( "light", "100", &light );
	colorSet = G_SpawnVector( "color", "1 1 1", color );
	if ( lightSet || colorSet ) {
		int r, g, b, i;

		r = color[0] * 255;
		if ( r > 255 ) {
			r = 255;
		}
		g = color[1] * 255;
		if ( g > 255 ) {
			g = 255;
		}
		b = color[2] * 255;
		if ( b > 255 ) {
			b = 255;
		}
		i = light / 4;
		if ( i > 255 ) {
			i = 255;
		}
		ent->s.constantLight = r | ( g << 8 ) | ( b << 16 ) | ( i << 24 );
	}

	ent->use = USE_BINARYMOVER;

	if ( !( ent->spawnflags & 64 ) ) { // STAYOPEN
		ent->reached = REACHED_BINARYMOVER;
	}

	ent->moverState = MOVER_POS1ROTATE;
	ent->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	ent->s.eType = ET_MOVER;
	trap_LinkEntity( ent );

	ent->s.pos.trType = TR_STATIONARY;
	VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );

	if ( !ent->speed ) {
		ent->speed = 100;
	}

	ent->s.apos.trDuration = ent->speed;
	if ( ent->s.apos.trDuration <= 0 ) {
		ent->s.apos.trDuration = 1;
	}

	// store 'real' durations so doors can be opened/closed at different speeds
	ent->gDuration = ent->gDurationBack = ent->s.apos.trDuration;
}

/*
===============================================================================

DOOR

A use can be triggered either by a touch function, by being shot, or by being
targeted by another entity.

===============================================================================
*/

/*
================
Blocked_Door
================
*/
void Blocked_Door( gentity_t *ent, gentity_t *other ) {
	gentity_t *slave;
	int time;

	// remove anything other than a sentient; crush a chair
	if ( other ) {
		if ( !other->sentient ) {
			if ( other->s.eType == ET_MOVER && strstr( SL_ConvertToString( other->classname ), "chair" ) ) {
				G_Damage( other, ent, ent, NULL, NULL, 99999, 0, MOD_CRUSH, HITLOC_NONE );
				return;
			}
			G_FreeEntity( other );
			return;
		}

		if ( ent->damage ) {
			G_Damage( other, ent, ent, NULL, NULL, ent->damage, 0, MOD_CRUSH, HITLOC_NONE );
		}
	}

	if ( ent->spawnflags & 4 ) {
		return;     // crushers don't reverse
	}

	// reverse direction
	for ( slave = ent ; slave ; slave = slave->teamchain ) {
		time = level.time - ( slave->s.pos.trDuration - ( level.time - slave->s.pos.trTime ) );

		if ( slave->moverState == MOVER_1TO2 ) {
			SetMoverState( slave, MOVER_2TO1, time );
		} else {
			SetMoverState( slave, MOVER_1TO2, time );
		}
		trap_LinkEntity( slave );
	}
}

/*
================
Blocked_DoorRotate
================
*/
void Blocked_DoorRotate( gentity_t *ent, gentity_t *other ) {
	gentity_t       *slave;
	int time;

	// remove anything other than a sentient
	if ( other ) {
		if ( !other->sentient ) {
			G_FreeEntity( other );
			return;
		}

		if ( other->health <= 0 ) {
			G_Damage( other, ent, ent, NULL, NULL, 99999, 0, MOD_CRUSH, HITLOC_NONE );
		}

		if ( ent->damage ) {
			G_Damage( other, ent, ent, NULL, NULL, ent->damage, 0, MOD_CRUSH, HITLOC_NONE );
		}
	}

	for ( slave = ent ; slave ; slave = slave->teamchain ) {
		// RF, trying to fix "stuck in door" bug
		time = level.time - ( slave->s.apos.trDuration - ( level.time - slave->s.apos.trTime ) );

		if ( slave->moverState == MOVER_1TO2ROTATE ) {
			SetMoverState( slave, MOVER_2TO1ROTATE, time );
		} else {
			SetMoverState( slave, MOVER_1TO2ROTATE, time );
		}
		trap_LinkEntity( slave );
	}
}

/*
================
Touch_DoorTrigger
================
*/
void Touch_DoorTrigger( gentity_t *ent, gentity_t *other, int touchMode ) {
	// the door went away
	if ( !ent->parent ) {
		ent->touch = TOUCH_NONE;
		ent->nextthink = level.time + FRAMETIME;
		ent->think = THINK_FREEENTITY;
		return;
	}

	if ( !ent->parent->key ) {
		if ( ent->parent->moverState == MOVER_POS1
			 || ent->parent->moverState == MOVER_POS1ROTATE
			 || ent->parent->moverState == MOVER_2TO1ROTATE ) {
			Use_BinaryMover( ent->parent, ent, other );
		}
	}
}

/*
======================
Think_SpawnNewDoorTriggerInternal

All of the parts of a door have been spawned, so create
a trigger that encloses all of them
======================
*/
gentity_t *Think_SpawnNewDoorTriggerInternal( gentity_t *ent ) {
	gentity_t       *other;
	vec3_t mins, maxs;
	int i, best;

	// set all of the slaves as shootable
	for ( other = ent ; other ; other = other->teamchain ) {
		other->takedamage = qtrue;
	}

	// find the bounds of everything on the team
	VectorCopy( ent->r.absmin, mins );
	VectorCopy( ent->r.absmax, maxs );

	for ( other = ent->teamchain ; other ; other = other->teamchain ) {
		AddPointToBounds( other->r.absmin, mins, maxs );
		AddPointToBounds( other->r.absmax, mins, maxs );
	}

	// find the thinnest axis, which will be the one we expand
	best = 0;
	for ( i = 1 ; i < 3 ; i++ ) {
		if ( maxs[i] - mins[i] < maxs[best] - mins[best] ) {
			best = i;
		}
	}
	maxs[best] += 120;
	mins[best] -= 120;

	// create a trigger with this size
	other = G_Spawn();
	VectorCopy( mins, other->r.mins );
	VectorCopy( maxs, other->r.maxs );
	other->parent = ent;
	other->r.contents = CONTENTS_TRIGGER;
	other->touch = TOUCH_DOORTRIGGER;
	trap_LinkEntity( other );

	MatchTeam( ent, (moverState_t)ent->moverState, level.time );

	return other;
}

/*
======================
Think_SpawnNewDoorTrigger
======================
*/
void Think_SpawnNewDoorTrigger( gentity_t *ent ) {
	Think_SpawnNewDoorTriggerInternal( ent );
}

/*
======================
DoorRotateStartOpen
	START_OPEN rotating doors spawn already swung open and close on their own
======================
*/
void DoorRotateStartOpen( gentity_t *ent ) {
	ent->think = THINK_RETURNTOPOS1ROTATE;

	ent->r.currentAngles[YAW] += ent->angle;

	SetMoverState( ent, MOVER_POS2ROTATE, level.time );

	// open areaportal
	if ( ent->teammaster == ent || !ent->teammaster ) {
		trap_AdjustAreaPortalState( ent, qtrue );
	}
}

/*
======================
Think_SpawnNewAutoDoorTrigger
======================
*/
void Think_SpawnNewAutoDoorTrigger( gentity_t *ent ) {
	Think_SpawnNewDoorTriggerInternal( ent )->r.contents = 0x1c0000;

	if ( ent->spawnflags & 1 ) {    // START_OPEN
		DoorRotateStartOpen( ent );
	}
}

/*
======================
Think_MatchTeam
======================
*/
void Think_MatchTeam( gentity_t *ent ) {
	MatchTeam( ent, (moverState_t)ent->moverState, level.time );
}

/*
==============
finishSpawningKeyedMover
==============
*/
void finishSpawningKeyedMover( gentity_t *ent ) {
	gentity_t       *slave;

	ent->nextthink = level.time + FRAMETIME;

	if ( !( ent->flags & FL_TEAMSLAVE ) ) {
		if ( ent->takedamage ) {                                    // non touch/shoot doors
			ent->think = THINK_MATCHTEAM;
		} else if ( ent->classname == scr_const.func_door_rotating ) {
			ent->think = THINK_SPAWNNEWAUTODOORTRIGGER;
		} else if ( ent->spawnflags & 8 ) {
			ent->think = THINK_SPAWNNEWDOORTRIGGER;
		} else {
			ent->think = THINK_MATCHTEAM;
		}

		// slaves have been marked as FL_TEAMSLAVE now, so they won't
		// finish their think on their own.  So set keys for teamed doors
		for ( slave = ent ; slave ; slave = slave->teamchain ) {
			if ( slave == ent ) {
				continue;
			}

			slave->key = ent->key;
		}
	}
}

/*
==============
Door_reverse_sounds
	The door has been marked as "START_OPEN" which means the open/closed
	positions have been swapped.
	This swaps the sounds around as well
==============
*/
void Door_reverse_sounds( gentity_t *ent ) {
	byte stemp;

	stemp = ent->sound1to2;
	ent->sound1to2 = ent->sound2to1;
	ent->sound2to1 = stemp;

	stemp = ent->soundPos1;
	ent->soundPos1 = ent->soundPos2;
	ent->soundPos2 = stemp;

	stemp = ent->sound2to3;
	ent->sound2to3 = ent->sound3to2;
	ent->sound3to2 = stemp;

	stemp = ent->soundSoftopen;
	ent->soundSoftopen = ent->soundSoftclose;
	ent->soundSoftclose = stemp;

	stemp = ent->soundSoftendo;
	ent->soundSoftendo = ent->soundSoftendc;
	ent->soundSoftendc = stemp;
}

/*
==============
DoorSetSounds
	get the sound alias indexes for the various door sounds
	(used by SP_func_door() and SP_func_door_rotating() )
==============
*/
void DoorSetSounds( gentity_t *ent, qboolean isRotating ) {
	ent->sound1to2       = G_SoundAliasIndex( "door_opening" );
	ent->soundPos2       = G_SoundAliasIndex( "door_open_end" );
	ent->sound2to1       = G_SoundAliasIndex( "door_closing" );
	ent->soundPos1      = G_SoundAliasIndex( "door_close_end" );
	ent->sound2to3      = G_SoundAliasIndex( "door_open_loop" );
	ent->sound3to2     = G_SoundAliasIndex( "door_close_loop" );
	ent->soundPos3        = G_SoundAliasIndex( "door_locked" );

	ent->soundSoftopen  = G_SoundAliasIndex( "door_opening_quiet" );
	ent->soundSoftendo  = G_SoundAliasIndex( "door_open_quiet_end" );
	ent->soundSoftclose  = G_SoundAliasIndex( "door_closing_quiet" );
	ent->soundSoftendc = G_SoundAliasIndex( "door_close_quiet_end" );
}

/*
==============
G_TryDoor
	seemed better to have this isolated.  this way i can get func_invisible_user's using the
	regular rules of doors.
==============
*/
void G_TryDoor( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	qboolean walking = qfalse;
	qboolean alert = qfalse;

	walking = ( ent->flags & FL_SOFTACTIVATE );

	if ( ent->s.apos.trType == TR_STATIONARY && ent->s.pos.trType == TR_STATIONARY ) {
		if ( ent->active == qfalse ) {
			if ( ent->key ) {   // door locked
				G_PlaySoundAlias( ent, ent->soundPos3 );
				return;
			}

			Scr_AddEntity( activator );
			Scr_Notify( ent, scr_const.trigger, 1 );

			if ( ent->teammaster && ent->team && ent != ent->teammaster ) {
				ent->teammaster->active = qtrue;
				if ( walking ) {
					ent->teammaster->flags |= FL_SOFTACTIVATE;      // no noise generated
				} else {
					alert = qtrue;
				}

				Use_BinaryMover( ent->teammaster, activator, activator );
			} else {
				ent->active = qtrue;
				if ( walking ) {
					ent->flags |= FL_SOFTACTIVATE;      // no noise
				} else {
					alert = qtrue;
				}

				Use_BinaryMover( ent, activator, activator );
			}

			// the AI hears a door being opened
			if ( ( ent->flags & FL_HARDACTIVATE ) || alert ) {
				Actor_BroadcastPointEvent( activator, AI_EV_DOOR_OPEN, 0, ent->r.currentOrigin, 0 );
			}
		}
	}
}

/*QUAKED func_door (0 .5 .8) ? START_OPEN TOGGLE CRUSHER TOUCH
TOGGLE      wait in both the start and end states for a trigger event.
START_OPEN  the door to moves to its destination when spawned, and operate in reverse.  It is used to temporarily or permanently close off an area when triggered (not useful for touch or takedamage doors).

"key"       if set, the door is locked
"angle"	    determines the opening direction
"speed"	    movement speed (400 default)
"closespeed" optional different movement speed for door closing
"wait"      wait before returning (2 default, -1 = never return)
"lip"       lip remaining at end of move (8 default)
"dmg"       damage to inflict when blocked (2 default)
"color"     constantLight color
"light"     constantLight radius
"health"    if set, the door must be shot open
"team"		team name.  other doors with same team name will open/close in syncronicity
*/
void SP_func_door( gentity_t *ent ) {
	vec3_t abs_movedir;
	float distance;
	vec3_t size;
	float lip;
	int key;
	int health;

	DoorSetSounds( ent, qfalse );

	ent->blocked = BLOCKED_DOOR;

	// default speed of 400
	if ( !ent->speed ) {
		ent->speed = 400;
	}

	// default wait of 2 seconds
	if ( !ent->wait ) {
		ent->wait = 2;
	}
	ent->wait *= 1000;

	// door keys.  only the presence of a key is kept, not its number
	ent->key = G_SpawnInt( "key", "", &key ) != 0;

	// default lip of 8 units
	G_SpawnFloat( "lip", "8", &lip );

	// default damage of 2 points
	G_SpawnInt( "dmg", "2", &ent->damage );

	// first position at start
	VectorCopy( ent->r.currentOrigin, ent->pos1 );

	// calculate second position
	trap_SetBrushModel( ent );
	G_SetMovedir( ent->r.currentAngles, ent->movedir );
	abs_movedir[0] = fabs( ent->movedir[0] );
	abs_movedir[1] = fabs( ent->movedir[1] );
	abs_movedir[2] = fabs( ent->movedir[2] );
	VectorSubtract( ent->r.maxs, ent->r.mins, size );
	distance = DotProduct( abs_movedir, size ) - lip;
	VectorMA( ent->pos1, distance, ent->movedir, ent->pos2 );

	if ( ent->spawnflags & 1 ) {    // START_OPEN - reverse position 1 and 2
		vec3_t temp;
		float tempf;

		VectorCopy( ent->pos2, temp );
		VectorCopy( ent->r.currentOrigin, ent->pos2 );
		VectorCopy( temp, ent->pos1 );

		// swap speeds if door has 'closespeed'
		if ( ent->closespeed ) {
			tempf = ent->speed;
			ent->speed = ent->closespeed;
			ent->closespeed = tempf;
		}

		// swap sounds
		Door_reverse_sounds( ent );
	}

	// TOGGLE
	if ( ent->spawnflags & 2 ) {
		ent->flags |= FL_TOGGLE;
	}

	InitMover( ent );

	if ( !( ent->flags & FL_TEAMSLAVE ) ) {
		G_SpawnInt( "health", "0", &health );
		if ( health ) {
			ent->takedamage = qtrue;
		}
	}

	ent->nextthink = level.time + FRAMETIME;
	ent->think = THINK_FINISHSPAWNINGKEYEDMOVER;
}

/*
==============
Use_Static
	toggle hide or show (including collisions) this entity
==============
*/
void Use_Static( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	if ( ent->r.linked ) {
		trap_UnlinkEntity( ent );
	} else {
		trap_LinkEntity( ent );
	}
}

/*
==============
Static_Pain
==============
*/
void Static_Pain( gentity_t *ent, gentity_t *attacker, int damage, const float *point,
				  int mod, const float *dir, int hitLoc ) {
	if ( ent->spawnflags & 4 ) {
		if ( level.time > ent->wait + ent->delay + rand() % 1000 + 500 ) {
			ent->wait = level.time;
		}
		return;
	}

	if ( level.time > ent->wait + ent->delay + rand() % 1000 + 500 ) {
		ent->wait = level.time;
	}
}

/*QUAKED func_static (0 .5 .8) ? start_invis pain painEFX
A bmodel that just sits there, doing nothing.  Can be used for conditional walls and models.
"color"		constantLight color
"light"		constantLight radius
"start_invis" will start the entity as non-existant
If targeted, it will toggle existance when triggered

When using pain you will need to specify the delay time
value of 1 = 1 sec 2 = 2 sec so on...
default is 1 sec you can use decimals
*/
void SP_func_static( gentity_t *ent ) {
	int health;

	trap_SetBrushModel( ent );
	InitMover( ent );
	VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );
	ent->use = USE_STATIC;

	if ( ent->spawnflags & 1 ) {
		trap_UnlinkEntity( ent );
	}

	if ( !( ent->flags & FL_TEAMSLAVE ) ) {
		G_SpawnInt( "health", "0", &health );
		if ( health ) {
			ent->takedamage = qtrue;
		}
	}

	if ( ent->spawnflags & 2 || ent->spawnflags & 4 ) {
		if ( !ent->delay ) {
			ent->delay = 1000;
		} else {
			ent->delay *= 1000;
		}

		ent->takedamage = qtrue;
		ent->health = 9999;

		if ( !ent->count ) {
			ent->count = 4;
		}
	}
}

/*QUAKED func_rotating (0 .5 .8) ? START_ON STARTINVIS X_AXIS Y_AXIS
You need to have an origin brush as part of this entity.  The center of that brush will be
the point around which it is rotated. It will rotate around the Z axis by default.  You can
check either the X_AXIS or Y_AXIS box to change that.

"speed"		determines how fast it moves; default value is 100.
"dmg"		damage to inflict when blocked (2 default)
"color"		constantLight color
"light"		constantLight radius
*/
void Use_Func_Rotate( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	if ( ent->spawnflags & 4 ) {
		ent->s.apos.trDelta[2] = ent->speed;
	} else if ( ent->spawnflags & 8 ) {
		ent->s.apos.trDelta[0] = ent->speed;
	} else {
		ent->s.apos.trDelta[1] = ent->speed;
	}

	if ( ent->spawnflags & 2 ) {
		ent->flags &= ~FL_TEAMSLAVE;
	}

	trap_LinkEntity( ent );
}

void SP_func_rotating( gentity_t *ent ) {
	if ( !ent->speed ) {
		ent->speed = 100;
	}

	// set the axis of rotation
	ent->s.apos.trType = TR_LINEAR;

	if ( ent->spawnflags & 1 ) {
		if ( ent->spawnflags & 4 ) {
			ent->s.apos.trDelta[2] = ent->speed;
		} else if ( ent->spawnflags & 8 ) {
			ent->s.apos.trDelta[0] = ent->speed;
		} else {
			ent->s.apos.trDelta[1] = ent->speed;
		}
	}

	if ( !ent->damage ) {
		ent->damage = 2;
	}

	trap_SetBrushModel( ent );
	InitMover( ent );

	VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );

	if ( ent->spawnflags & 2 ) {
		ent->flags |= FL_TEAMSLAVE;
		trap_UnlinkEntity( ent );
	} else {
		trap_LinkEntity( ent );
	}
}

/*
===============================================================================

BOBBING

===============================================================================
*/

/*QUAKED func_bobbing (0 .5 .8) ? X_AXIS Y_AXIS
Normally bobs on the Z axis
"height"	amplitude of bob (32 default)
"speed"		seconds to complete a bob cycle (4 default)
"phase"		the 0.0 to 1.0 offset in the cycle to start at
"dmg"		damage to inflict when blocked (2 default)
"color"		constantLight color
"light"		constantLight radius
*/
void SP_func_bobbing( gentity_t *ent ) {
	float height;
	float phase;

	G_SpawnFloat( "speed", "4", &ent->speed );
	G_SpawnFloat( "height", "32", &height );
	G_SpawnInt( "dmg", "2", &ent->damage );
	G_SpawnFloat( "phase", "0", &phase );

	trap_SetBrushModel( ent );
	InitMover( ent );

	VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );

	ent->s.pos.trDuration = ent->speed * 1000;
	ent->s.pos.trTime = ent->s.pos.trDuration * phase;
	ent->s.pos.trType = TR_SINE;

	// set the axis of bobbing
	if ( ent->spawnflags & 1 ) {
		ent->s.pos.trDelta[0] = height;
	} else if ( ent->spawnflags & 2 ) {
		ent->s.pos.trDelta[1] = height;
	} else {
		ent->s.pos.trDelta[2] = height;
	}
}

/*QUAKED func_pendulum (0 .5 .8) ?
You need to have an origin brush as part of this entity.
Pendulums always swing north / south on unrotated models.  Add an angles field to the model to allow rotation in other directions.
Pendulum frequency is a physical constant based on the length of the beam and gravity.
"speed"		the number of degrees each way the pendulum swings, (30 default)
"phase"		the 0.0 to 1.0 offset in the cycle to start at
"dmg"		damage to inflict when blocked (2 default)
"color"		constantLight color
"light"		constantLight radius
*/
void SP_func_pendulum( gentity_t *ent ) {
	float freq;
	float length;
	float phase;
	float speed;

	G_SpawnFloat( "speed", "30", &speed );
	G_SpawnInt( "dmg", "2", &ent->damage );
	G_SpawnFloat( "phase", "0", &phase );

	trap_SetBrushModel( ent );

	// find pendulum length
	length = fabs( ent->r.mins[2] );
	if ( length < 8 ) {
		length = 8;
	}

	freq = 1 / ( M_PI * 2 ) * (float)( sqrt( g_gravity.value / ( 3 * length ) ) );

	ent->s.pos.trDuration = ( 1000 / freq );

	InitMover( ent );

	VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );
	VectorCopy( ent->r.currentAngles, ent->s.apos.trBase );

	ent->s.apos.trDuration = 1000 / freq;
	ent->s.apos.trTime = ent->s.apos.trDuration * phase;
	ent->s.apos.trType = TR_SINE;
	ent->s.apos.trDelta[2] = speed;
}

/*QUAKED func_door_rotating (0 .5 .8) ? START_OPEN TOGGLE X_AXIS Y_AXIS REVERSE FORCE STAYOPEN
You need to have an origin brush as part of this entity.  The center of that brush will be
the point around which it is rotated. It will rotate around the Z axis by default.  You can
check either the X_AXIS or Y_AXIS box to change that (only one axis allowed. If both X and Y
are checked, the default of Z will be used).
FORCE		door opens even if blocked

"key"       if set, the door is locked
"degrees"   determines how many degrees it will turn (90 default)
"speed"     how many milliseconds it will take to open (1000 default)
"wait"      wait before returning (2 default, -1 = never return)
"color"     constantLight color
"light"     constantLight radius
"health"    if set, the door must be shot open
"team"		team name.  other doors with same team name will open/close in syncronicity
*/
void SP_func_door_rotating( gentity_t *ent ) {
	int key;
	int health;

	if ( ent->spawnflags & 1 ) {    // START_OPEN implies TOGGLE
		ent->spawnflags |= 2;
	}
	ent->spawnflags &= ~64;

	DoorSetSounds( ent, qtrue );

	// set the duration
	if ( !ent->speed ) {
		ent->speed = 1000;
	}

	// degrees door will open
	if ( !ent->angle ) {
		ent->angle = 90;
	}

	// reverse direction
	if ( ent->spawnflags & 16 ) {
		ent->angle *= -1;
	}

	// TOGGLE
	if ( ent->spawnflags & 2 ) {
		ent->flags |= FL_TOGGLE;
	}

	// door keys
	ent->key = G_SpawnInt( "key", "", &key ) != 0;

	// set the rotation axis
	VectorClear( ent->rotate );
	if ( ( ent->spawnflags & ( 4 | 8 ) ) == ( 4 | 8 ) ) {
		ent->rotate[1] = 1;
	} else if ( ent->spawnflags & 4 ) {
		ent->rotate[2] = 1;
	} else if ( ent->spawnflags & 8 ) {
		ent->rotate[0] = 1;
	} else {
		ent->rotate[1] = 1;
	}

	if ( VectorLength( ent->rotate ) > 1 ) { // check that rotation is only set for one axis
		G_Error( "Too many axis marked in func_door_rotating entity.  Only choose one axis of rotation. (defaulting to standard door rotation)" );
		VectorClear( ent->rotate );
		ent->rotate[1] = 1;
	}

	if ( !ent->wait ) {
		ent->wait = 2;
	}
	ent->wait *= 1000;

	trap_SetBrushModel( ent );

	InitMoverRotate( ent );

	if ( !( ent->flags & FL_TEAMSLAVE ) ) {
		G_SpawnInt( "health", "0", &health );
		if ( health ) {
			ent->takedamage = qtrue;
		}
	}

	// the paths through the door follow its state
	ent->flags |= FL_DYNAMICPATH;

	ent->nextthink = level.time + FRAMETIME;
	ent->think = THINK_FINISHSPAWNINGKEYEDMOVER;

	ent->blocked = BLOCKED_DOORROTATE;
}

/*
===============================================================================

TRIGGER_USE

===============================================================================
*/

void use_trigger_use( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	if ( level.time > ent->wait ) {
		ent->wait = level.time + ent->delay;

		if ( !other->client ) {
			if ( ent->spawnflags & 1 ) {
				ent->spawnflags &= ~1;
			} else {
				ent->spawnflags |= 1;
			}
		}
	}
}

/*QUAKED trigger_use (.5 .5 .5) ?
"cursorhint"	one of the HINT_ names
"hintstring"	the localized string shown while the player is looking at it
*/
void trigger_use( gentity_t *ent ) {
	char        *s;
	char buffer[MAX_STRING_CHARS];
	int i;

	trap_SetBrushModel( ent );
	trap_LinkEntity( ent );

	ent->delay *= 1000;

	ent->s.pos.trType = TR_STATIONARY;
	VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );

	ent->r.contents = 0x00200000;       /* trigger_use's own content bit */
	ent->r.svFlags = SVF_NOCLIENT;
	ent->use = USE_TRIGGER_USE;

	ent->s.dmgFlags = HINT_ACTIVATE;

	if ( G_SpawnString( "cursorhint", "", &s ) ) {
		if ( !Q_strcasecmp( s, "HINT_INHERIT" ) ) {
			ent->s.dmgFlags = HINT_INHERIT;
		} else {
			for ( i = 1 ; i < sizeof( hintStrings ) / sizeof( hintStrings[0] ) ; i++ ) {
				if ( !Q_strcasecmp( s, hintStrings[i] ) ) {
					ent->s.dmgFlags = i;
					break;
				}
			}
		}
	}

	ent->s.scale = HINT_STRING_NONE;

	if ( G_SpawnString( "hintstring", "", &s ) ) {
		for ( i = 0 ; i < CS_HINTSTRINGS_COUNT ; i++ ) {
			trap_GetConfigstring( CS_HINTSTRINGS + i, buffer, sizeof( buffer ) );
			if ( !buffer[0] ) {
				trap_SetConfigstring( CS_HINTSTRINGS + i, s );
				ent->s.scale = (byte)i;
				break;
			}
			if ( !strcmp( s, buffer ) ) {
				ent->s.scale = (byte)i;
				break;
			}
		}

		if ( i == CS_HINTSTRINGS_COUNT ) {
			Com_Error( ERR_DROP, "\x15" "Too many different hintstring key values on trigger_use entities. Max allowed is %i different strings", CS_HINTSTRINGS_COUNT );
		}
	}
}
