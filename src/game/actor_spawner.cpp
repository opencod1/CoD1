// actor_spawner.cpp -- actor spawners: entities that turn into actors when
// the script asks

#include "g_local.h"

// the points of an actor's box the player must not see
static const vec3_t spawnTestPoints[] = {
	{ 0.5f, 0.5f, 0.8f },
	{ 0.5f, 0.5f, 0.5f },
	{ 0.5f, 0.5f, 0.2f },
	{ 0, 0, 1 },
	{ 0, 1, 1 },
	{ 1, 1, 1 },
	{ 1, 0, 1 },
	{ 1, 0, 0 },
	{ 1, 1, 0 },
	{ 0, 1, 0 },
	{ 0, 0, 0 }
};

/*
===============
PointCouldSeeSpawn

Could an eye at vEyePos see an actor standing at vSpawnPos
===============
*/
qboolean PointCouldSeeSpawn( const vec3_t vEyePos, const vec3_t vSpawnPos, int iIgnoreEnt1, int iIgnoreEnt2 ) {
	int i;
	int hit;
	vec3_t vPoint;
	vec3_t vDelta;

	VectorSubtract( vEyePos, vSpawnPos, vDelta );
	if ( ( vDelta[2] * vDelta[2] + vDelta[1] * vDelta[1] + vDelta[0] * vDelta[0] ) * ( 0.828f * 0.828f ) > level.fFogOpaqueDistSqrd ) {
		return qfalse;
	}

	hit = 0;
	for ( i = 0; i < sizeof( spawnTestPoints ) / sizeof( spawnTestPoints[0] ); i++ ) {
		vPoint[0] = ( actorMaxs[0] - actorMins[0] ) * spawnTestPoints[i][0] + vSpawnPos[0] + actorMins[0];
		vPoint[1] = ( actorMaxs[1] - actorMins[1] ) * spawnTestPoints[i][1] + vSpawnPos[1] + actorMins[1];
		vPoint[2] = ( actorMaxs[2] - actorMins[2] ) * spawnTestPoints[i][2] + vSpawnPos[2] + actorMins[2];
		trap_SightTrace( &hit, vEyePos, NULL, NULL, vPoint, iIgnoreEnt1, iIgnoreEnt2, CONTENTS_SOLID );
		if ( !hit ) {
			return qtrue;
		}
	}

	return qfalse;
}

/*
===============
SpawnActor

Unless bForce, refuses spawns the player would notice
===============
*/
gentity_t *SpawnActor( gentity_t *spawner, unsigned short targetname, qboolean bForce ) {
	gentity_t *ent;
	gentity_t *player;
	vec3_t vEyePos;
	sentient_t *sentient;
	actor_t *self;
	actor_t *other;
	int iTeamFlags;
	int i;

	if ( ai_disableSpawn.integer ) {
		Com_DPrintf( "Attempted spawn prevented by ai_disableSpawn.\n" );
		return NULL;
	}

	if ( !spawner->count ) {
		return NULL;
	}

	if ( !bForce ) {
		if ( SpotWouldTelefrag( spawner ) ) {
			G_DPrintf( "^3couldn't spawn from %s because spawnpoint would telefrag\n",
					   spawner->targetname ? SL_ConvertToString( spawner->targetname ) : "<unnamed>" );
			return NULL;
		}

		if ( !level.bSpawningFromBsp ) {
			player = G_Find( NULL, FOFS( classname ), scr_const.player );
			Sentient_GetEyePosition( player->sentient, vEyePos );
			if ( PointCouldSeeSpawn( vEyePos, spawner->r.currentOrigin, player->s.number, spawner->s.number ) ) {
				G_DPrintf( "^3couldn't spawn from %s because player can see spawnpoint\n",
						   spawner->targetname ? SL_ConvertToString( spawner->targetname ) : "<unnamed>" );
				return NULL;
			}
		}
	}

	ent = G_Spawn();
	G_DuplicateEntityFields( ent, spawner );
	Scr_CopyEntityNum( spawner->s.number, ent->s.number, 0 );
	Scr_SetString( &ent->targetname, targetname );
	ent->spawnflags &= ~1;
	if ( !SP_actor( ent ) ) {
		G_DPrintf( "^3couldn't spawn from %s because there are no free actors\n",
				   spawner->targetname ? SL_ConvertToString( spawner->targetname ) : "<unnamed>" );
		return NULL;
	}

	if ( !( spawner->spawnflags & 8 ) ) {
		for ( sentient = Sentient_FirstSentient( -1 ); sentient; sentient = Sentient_NextSentient( sentient, -1 ) ) {
			Actor_UpdateLastKnownPos( ent->actor, sentient );
		}
	}

	Actor_FinishSpawning( ent->actor );

	// learn what the team knows
	self = ent->actor;
	iTeamFlags = 1 << ent->sentient->eTeam;
	for ( other = Actor_FirstActor( iTeamFlags ); other; other = Actor_NextActor( other, iTeamFlags ) ) {
		if ( self == other ) {
			continue;
		}
		for ( i = 0; i < MAX_SENTIENTS; i++ ) {
			if ( self->sentientInfo[i].iLastKnownPosTime < other->sentientInfo[i].iLastKnownPosTime ) {
				SentientInfo_Copy( &self->sentientInfo[i], &other->sentientInfo[i] );
			}
		}
	}

	Actor_UpdateSight( self );
	Actor_UpdateThreat( self, qtrue );

	Scr_AddEntity( ent );
	Scr_Notify( spawner, scr_const.spawned, 1 );

	if ( spawner->count > 0 ) {
		spawner->count--;
	}

	return ent;
}

/*
===============
G_DropActorSpawnersToFloor
===============
*/
void G_DropActorSpawnersToFloor( void ) {
	int i;
	gentity_t *ent;
	vec3_t vOrigin;
	int contents[MAX_GENTITIES];

	// the doors and other dynamic path blockers don't count
	for ( i = 0; i < level.num_entities; i++ ) {
		if ( level.gentities[i].inuse ) {
			contents[i] = level.gentities[i].r.contents;
			if ( level.gentities[i].flags & FL_DYNAMICPATH ) {
				level.gentities[i].r.contents = 0;
			}
		}
	}

	for ( i = 0; i < level.num_entities; i++ ) {
		ent = &level.gentities[i];
		if ( ent->inuse && ent->s.eType == ET_ACTOR_SPAWNER ) {
			VectorCopy( ent->r.currentOrigin, vOrigin );
			if ( Actor_droptofloor( ent ) ) {
				G_Printf( "^3Spawner at (%g %g %g) is in solid\n", vOrigin[0], vOrigin[1], vOrigin[2] );
				ent->r.svFlags &= ~SVF_NOCLIENT;
			}
		}
	}

	for ( i = 0; i < level.num_entities; i++ ) {
		if ( level.gentities[i].inuse ) {
			level.gentities[i].r.contents = contents[i];
		}
	}
}

/*
===============
SP_actor_spawner

A spawner spawns once unless it has a "count" key
===============
*/
qboolean SP_actor_spawner( gentity_t *self ) {
	int i;

	self->clipmask = 0;
	self->r.contents = 0;
	self->r.svFlags = SVF_NOCLIENT;
	self->s.eType = ET_ACTOR_SPAWNER;
	self->timestamp = -1;
	self->key = 0;

	if ( !self->count ) {
		self->count = 1;
		for ( i = 0; i < level.numSpawnVars; i++ ) {
			if ( !Q_stricmp( level.spawnVars[i][0], "count" ) ) {
				self->count = 0;
				break;
			}
		}
	}

	return qtrue;
}
