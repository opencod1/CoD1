// g_client.cpp -- client connection and spawning

#include "g_local.h"

// the player only, set by ClientSpawn
#define FL_PLAYER               0x00004000

#define MAX_SPAWN_POINTS        128

// the player's capsule; the AI aims and traces against it too
vec3_t playerMins = { -15, -15, 0 };
vec3_t playerMaxs = { 15, 15, 72 };

/*
===========
G_FinishSetupSpawnPoint

Drop a spawn point to the floor, shortly after it spawned.
============
*/
void G_FinishSetupSpawnPoint( gentity_t *ent ) {
	trace_t trace;
	vec3_t start;
	vec3_t end;

	VectorCopy( ent->r.currentOrigin, start );
	VectorCopy( ent->r.currentOrigin, end );
	end[2] += 128.0f;
	trap_TraceCapsule( &trace, start, playerMins, playerMaxs, end, ent->s.number,
					   MASK_CLIENTSOLID | CONTENTS_NOSTUCK_MASK );

	VectorCopy( trace.endpos, start );
	VectorCopy( trace.endpos, end );
	end[2] -= 256.0f;
	trap_TraceCapsule( &trace, start, playerMins, playerMaxs, end, ent->s.number,
					   MASK_CLIENTSOLID | CONTENTS_NOSTUCK_MASK );

	ent->s.groundEntityNum = trace.entityNum;

	VectorCopy( trace.endpos, start );
	trap_TraceCapsule( &trace, start, playerMins, playerMaxs, start, ent->s.number,
					   MASK_CLIENTSOLID | CONTENTS_NOSTUCK_MASK );

	if ( trace.allsolid ) {
		Com_Printf( "WARNING: Spawn point entity %i is in solid at (%i, %i, %i)\n",
					ent->s.number, (int)ent->r.currentOrigin[0], (int)ent->r.currentOrigin[1],
					(int)ent->r.currentOrigin[2] );
	}

	G_SetOrigin( ent, trace.endpos );
}

/*
===========
G_SetupSpawnPoint
============
*/
void G_SetupSpawnPoint( gentity_t *ent ) {
	ent->nextthink = level.time + 200;
	ent->think = THINK_FINISHSETUPSPAWNPOINT;
}

/*QUAKED info_player_start (1 0 0) (-16 -16 -24) (16 16 32)
equivelant to info_player_deathmatch
*/
void SP_info_player_start( gentity_t *ent ) {
	Scr_SetString( &ent->classname, scr_const.info_player_deathmatch );
	G_SetupSpawnPoint( ent );
}

/*
=======================================================================

  SelectSpawnPoint

=======================================================================
*/

/*
================
SpotWouldTelefrag

================
*/
qboolean SpotWouldTelefrag( gentity_t *spot ) {
	int i, num;
	int touch[MAX_GENTITIES];
	gentity_t   *hit;
	vec3_t mins, maxs;

	VectorAdd( playerMins, spot->r.currentOrigin, mins );
	VectorAdd( playerMaxs, spot->r.currentOrigin, maxs );
	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES, CONTENTS_BODY | CONTENTS_NOSTUCK_MASK );

	for ( i = 0 ; i < num ; i++ ) {
		hit = &g_entities[touch[i]];
		if ( hit->client && hit->client->ps.pm_type < PM_DEAD ) {
			return qtrue;
		}
		if ( hit->actor && hit->health > 0 ) {
			return qtrue;
		}
	}

	return qfalse;
}

/*
================
SelectNearestDeathmatchSpawnPoint

Find the spot that we DON'T want to use
================
*/
gentity_t *SelectNearestDeathmatchSpawnPoint( const vec3_t from ) {
	gentity_t   *spot;
	vec3_t delta;
	float dist, nearestDist;
	gentity_t   *nearestSpot;

	nearestDist = 999999;
	nearestSpot = NULL;
	spot = NULL;

	while ( ( spot = G_Find( spot, FOFS( classname ), scr_const.info_player_deathmatch ) ) != NULL ) {

		VectorSubtract( spot->r.currentOrigin, from, delta );
		dist = VectorLength( delta );
		if ( dist < nearestDist ) {
			nearestDist = dist;
			nearestSpot = spot;
		}
	}

	return nearestSpot;
}

/*
================
SelectRandomDeathmatchSpawnPoint

go to a random point that doesn't telefrag
================
*/
gentity_t *SelectRandomDeathmatchSpawnPoint( void ) {
	gentity_t   *spot;
	int count;
	int selection;
	gentity_t   *spots[MAX_SPAWN_POINTS];

	count = 0;
	spot = NULL;

	while ( ( spot = G_Find( spot, FOFS( classname ), scr_const.info_player_deathmatch ) ) != NULL ) {
		if ( SpotWouldTelefrag( spot ) ) {
			continue;
		}
		spots[ count ] = spot;
		count++;
	}

	if ( !count ) { // no spots that won't telefrag
		return G_Find( NULL, FOFS( classname ), scr_const.info_player_deathmatch );
	}

	selection = rand() % count;
	return spots[ selection ];
}

/*
===========
SelectSpawnPoint

Chooses a player start, deathmatch start, etc
============
*/
gentity_t *SelectSpawnPoint( const vec3_t avoidPoint, vec3_t origin, vec3_t angles ) {
	gentity_t   *spot;
	gentity_t   *nearestSpot;

	nearestSpot = SelectNearestDeathmatchSpawnPoint( avoidPoint );

	spot = SelectRandomDeathmatchSpawnPoint();
	if ( spot == nearestSpot ) {
		// roll again if it would be real close to point of death
		spot = SelectRandomDeathmatchSpawnPoint();
		if ( spot == nearestSpot ) {
			// last try
			spot = SelectRandomDeathmatchSpawnPoint();
		}
	}

	// find a single player start spot
	if ( !spot ) {
		G_Error( "Couldn't find a spawn point" );
	}

	VectorCopy( spot->r.currentOrigin, origin );
	origin[2] += 9;
	VectorCopy( spot->r.currentAngles, angles );

	return spot;
}

/*
===========
SelectInitialSpawnPoint

Try to find a spawn point marked 'initial', otherwise
use normal spawn selection.
============
*/
gentity_t *SelectInitialSpawnPoint( vec3_t origin, vec3_t angles ) {
	gentity_t   *spot;

	spot = NULL;
	while ( ( spot = G_Find( spot, FOFS( classname ), scr_const.info_player_deathmatch ) ) != NULL ) {
		if ( spot->spawnflags & 1 ) {
			break;
		}
	}

	if ( !spot || SpotWouldTelefrag( spot ) ) {
		return SelectSpawnPoint( vec3_origin, origin, angles );
	}

	VectorCopy( spot->r.currentOrigin, origin );
	origin[2] += 9;
	VectorCopy( spot->r.currentAngles, angles );

	return spot;
}

/*
=======================================================================

BODYQUE

=======================================================================
*/

/*
=============
BodySink

After sitting around for five seconds, fall into the ground and dissapear
=============
*/
void BodySink( gentity_t *ent ) {
	if ( level.time - ent->timestamp > 6500 ) {
		// the body ques are never actually freed, they are just unlinked
		trap_UnlinkEntity( ent );
		ent->physicsObject = qfalse;
		return;
	}
	ent->nextthink = level.time + 100;
	ent->s.pos.trBase[2] -= 1;
}

//======================================================================

/*
==================
SetClientOrigin
==================
*/
void SetClientOrigin( gentity_t *ent, const vec3_t origin ) {
	VectorCopy( origin, ent->client->ps.origin );
	ent->client->ps.origin[2] += 1.0f;

	// toggle the teleport bit so the client knows to not lerp
	ent->client->ps.eFlags ^= EF_TELEPORT_BIT;

	BG_PlayerStateToEntityState( &ent->client->ps, &ent->s, qtrue );
	VectorCopy( ent->client->ps.origin, ent->r.currentOrigin );
}

/*
==================
SetClientViewAngle

==================
*/
void SetClientViewAngle( gentity_t *ent, const vec3_t angle ) {
	int cmdAngle;
	float diff;
	vec3_t newAngle;

	VectorCopy( angle, newAngle );

	if ( ( ent->client->ps.pm_flags & PMF_PRONE )
		 && !( ent->client->ps.eFlags & EF_TURRET_ACTIVE ) ) {

		diff = AngleDelta( ent->client->ps.proneDirection, newAngle[YAW] );
		diff = AngleNormalize180( diff );
		if ( diff > 45.0f || diff < -45.0f ) {
			if ( diff > 45.0f ) {
				diff -= 45.0f;
			} else {
				diff += 45.0f;
			}
			ent->client->ps.delta_angles[YAW] += ANGLE2SHORT( diff );
			if ( diff > 0.0f ) {
				newAngle[YAW] = AngleNormalize360( ent->client->ps.proneDirection - 45.0f );
			} else {
				newAngle[YAW] = AngleNormalize360( ent->client->ps.proneDirection + 45.0f );
			}
		}

		diff = AngleDelta( ent->client->ps.proneTorsoPitch, newAngle[PITCH] );
		diff = AngleNormalize180( diff );
		if ( diff > 45.0f || diff < -15.0f ) {
			if ( diff > 45.0f ) {
				diff -= 45.0f;
			} else {
				diff += 15.0f;
			}
			ent->client->ps.delta_angles[PITCH] += ANGLE2SHORT( diff );
			if ( diff > 0.0f ) {
				newAngle[PITCH] = AngleNormalize180( ent->client->ps.proneTorsoPitch - 45.0f );
			} else {
				newAngle[PITCH] = AngleNormalize180( ent->client->ps.proneTorsoPitch + 15.0f );
			}
		}
	}

	// set the delta angle
	cmdAngle = ANGLE2SHORT( newAngle[PITCH] );
	ent->client->ps.delta_angles[PITCH] = cmdAngle - ent->client->sess.cmd.angles[PITCH];
	cmdAngle = ANGLE2SHORT( newAngle[YAW] );
	ent->client->ps.delta_angles[YAW] = cmdAngle - ent->client->sess.cmd.angles[YAW];
	cmdAngle = ANGLE2SHORT( newAngle[ROLL] );
	ent->client->ps.delta_angles[ROLL] = cmdAngle - ent->client->sess.cmd.angles[ROLL];

	VectorCopy( newAngle, ent->r.currentAngles );
	VectorCopy( ent->r.currentAngles, ent->client->ps.viewangles );
}

/*
==================
Client_GetPushed

An actor walking into the player shoves him out of the way.
==================
*/
int Client_GetPushed( gentity_t *self, gentity_t *other ) {
	float dir[2];
	float dist;
	float push;

	if ( !( other->r.contents & CONTENTS_NOSTUCK_MASK ) ) {
		return 0;
	}

	if ( ( self->client->ps.eFlags & EF_TURRET_ACTIVE ) || self->tagInfo ) {
		return 0;
	}

	// keep getting pushed until the actor has left us alone for a while
	if ( level.time < self->client->lastTouchTime + 500
		 && level.time >= self->client->lastPushedTime + 1000 ) {
		return 1;
	}

	dir[0] = self->r.currentOrigin[0] - other->r.currentOrigin[0];
	dir[1] = self->r.currentOrigin[1] - other->r.currentOrigin[1];
	dist = dir[0] * dir[0] + dir[1] * dir[1];
	if ( dist >= 30 * 30 ) {
		return 0;
	}

	push = ( 30 - (float)sqrt( dist ) ) * 20;
	VectorNormalize2D( dir );
	self->client->ps.velocity[0] = dir[0] * push;
	self->client->ps.velocity[1] = dir[1] * push;
	return 1;
}

/*
==================
Client_Touch
==================
*/
void Client_Touch( gentity_t *self, gentity_t *other, int touched ) {
	actor_t *actor;

	if ( !Client_GetPushed( self, other ) ) {
		self->client->lastPushedTime = level.time;
	}
	self->client->lastTouchTime = level.time;

	actor = other->actor;
	if ( !actor ) {
		return;
	}
	if ( actor->pCloseEnt ) {
		return;
	}
	if ( actor->dontAvoidPlayer ) {
		return;
	}
	if ( !( actor->Physics.iTraceMask & CONTENTS_BODY ) ) {
		return;
	}

	if ( Actor_AtClaimNode( actor ) ) {
		// only take the node from an actor we are standing still against
		if ( VectorDistanceSquared2D( self->r.currentOrigin, self->client->oldOrigin ) >= 0.01f ) {
			return;
		}
		Actor_StealClaimNode( self->sentient, other->sentient );
	}

	if ( ( 1 << other->sentient->eTeam ) & ~( 1 << Sentient_EnemyTeam( self->sentient->eTeam ) ) ) {
		actor->pCloseEnt = self;
	}
}

/*
================
respawn

The player died: fade out and reload the level.
================
*/
void respawn( gentity_t *ent ) {
	if ( g_reloading.integer ) {
		return;
	}

	trap_SendServerCommand( -1, va( "scr_fade 1 %i 2000", level.time + 1000 ) );
	trap_Cvar_Set( "g_reloading", "1" );
	level.reloadTime = level.time + 2000;
	trap_SendServerCommand( -1, va( "snd_fade 0 %d", 2000 ) );
}

/*
===========
ClientConnect

Called when a player begins connecting to the server.
============
*/
const char *ClientConnect( int clientNum ) {
	gclient_t   *client;
	gentity_t   *ent;
	sentient_t  *sentient;

	Path_InitPaths();

	ent = &g_entities[ clientNum ];
	client = &level.clients[ clientNum ];

	memset( client, 0, sizeof( *client ) );

	client->sess.connected = CON_CONNECTING;

	client->sess.maxHealth = (int)( g_player_maxhealth.value + 0.5f );
	client->ps.stats[STAT_MAX_HEALTH] = client->sess.maxHealth;
	client->ps.clientNum = (unsigned short)clientNum;

	G_InitGentity( ent );
	ent->touch = TOUCH_CLIENT;
	ent->pain = PAIN_NONE;
	ent->client = client;

	sentient = Sentient_Alloc();
	if ( !sentient ) {
		G_Error( "No sentient for player.\n" );
	}
	ent->sentient = sentient;
	sentient->ent = ent;
	sentient->eTeam = TEAM_ALLIES;
	sentient->fScariness = 1.0f;

	client->ps.eFlags = EF_CAPSULE;
	ent->r.svFlags = SVF_CAPSULE;

	return NULL;
}

/*
===========
ClientBegin

called when a client has finished connecting, and is ready
to be placed into the level.
============
*/
void ClientBegin( int clientNum ) {
	gentity_t   *ent;
	gclient_t   *client;

	ent = g_entities + clientNum;
	client = level.clients + clientNum;

	client->sess.connected = CON_CONNECTED;

	// locate ent at a spawn point
	ClientSpawn( ent );
}

/*
===========
ClientSpawn

Called every time a client is placed fresh in the world:
after the first ClientBegin, and after each respawn
Initializes all non-persistant parts of playerState
============
*/
void ClientSpawn( gentity_t *ent ) {
	gclient_t   *client;
	vec3_t spawn_origin, spawn_angles;
	clientSession_t saved;
	int savedViewmodelIndex;
	int flags;

	client = ent->client;

	SelectInitialSpawnPoint( spawn_origin, spawn_angles );

	// toggle the teleport bit so the client knows to not lerp
	flags = ent->client->ps.eFlags & EF_TELEPORT_BIT;
	flags ^= EF_TELEPORT_BIT;

	// clear everything but the persistant data
	savedViewmodelIndex = client->ps.viewmodelIndex;
	saved = client->sess;

	memset( client, 0, sizeof( *client ) );

	client->sess = saved;
	client->ps.viewmodelIndex = savedViewmodelIndex;
	client->ps.stats[STAT_MAX_HEALTH] = client->sess.maxHealth;
	client->ps.eFlags = flags | EF_CAPSULE;

	ent->r.svFlags |= SVF_CAPSULE;
	ent->s.groundEntityNum = ENTITYNUM_NONE;
	ent->takedamage = qtrue;
	Scr_SetString( &ent->classname, scr_const.player );
	ent->r.contents = CONTENTS_BODY;
	ent->clipmask = MASK_CLIENTSOLID | CONTENTS_NOSTUCK_MASK;
	ent->die = DIE_PLAYER;
	ent->waterlevel = 0;
	ent->watertype = 0;
	ent->flags = FL_PLAYER | FL_SUPPORTS_LINKTO;

	VectorCopy( playerMins, ent->r.mins );
	VectorCopy( playerMaxs, ent->r.maxs );

	// setup the bounding boxes and viewheights for prediction
	VectorCopy( ent->r.mins, client->ps.mins );
	VectorCopy( ent->r.maxs, client->ps.maxs );

	client->ps.proneViewHeight = bg_viewheight_prone.integer;
	client->ps.crouchViewHeight = bg_viewheight_crouched.integer;
	client->ps.standViewHeight = bg_viewheight_standing.integer;
	client->ps.deadViewHeight = 8;
	client->ps.viewHeightTarget = bg_viewheight_standing.integer;
	client->ps.viewHeightCurrent = bg_viewheight_standing.integer;
	client->ps.viewHeightLerpTime = 0;
	client->ps.viewHeightLerpPosAdj = 0;

	client->ps.walkSpeedScale = 0.4f;
	client->ps.runSpeedScale = 1.0f;
	client->ps.proneSpeedScale = 0.15f;
	client->ps.crouchSpeedScale = 0.65f;
	client->ps.strafeSpeedScale = 0.8f;
	client->ps.backSpeedScale = 0.7f;
	client->ps.leanSpeedScale = 0.4f;
	client->ps.friction = 1.0f;

	ent->health = client->ps.stats[STAT_HEALTH] = client->ps.stats[STAT_MAX_HEALTH];

	G_SetOrigin( ent, spawn_origin );
	VectorCopy( spawn_origin, client->ps.origin );

	// the respawned flag will be cleared after the attack and jump keys come up
	client->ps.pm_flags |= PMF_RESPAWNED;

	trap_GetUsercmd( client - level.clients, &ent->client->sess.cmd );
	SetClientViewAngle( ent, spawn_angles );

	trap_LinkEntity( ent );

	// don't allow full run speed for a bit
	client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
	client->ps.pm_time = 100;

	client->respawnTime = level.time;
	client->latched_buttons = 0;
	client->latched_wbuttons = 0;
	VectorClear( client->prevLinkAngles );
	VectorClear( client->linkAnglesFrac );

	// run a client frame to drop exactly to the floor,
	// initialize animations and other things
	client->ps.commandTime = level.time - 100;
	ent->client->sess.cmd.serverTime = level.time;
	ClientThink( ent - g_entities );

	// positively link the client, even if the command times are weird
	BG_PlayerStateToEntityState( &client->ps, &ent->s, qtrue );
	VectorCopy( ent->client->ps.origin, ent->r.currentOrigin );
	trap_LinkEntity( ent );

	// run the presend to set anything else
	ClientEndFrame( ent );

	// clear entity state values
	BG_PlayerStateToEntityState( &client->ps, &ent->s, qtrue );
}

/*
===========
ClientDisconnect

Called when a player drops from the server.
Will not be called between levels.
============
*/
void ClientDisconnect( int clientNum ) {
	gentity_t   *ent;
	gclient_t   *client;

	client = level.clients + clientNum;
	ent = g_entities + clientNum;

	if ( client->sess.connected == CON_CONNECTED ) {
		TossClientItems( ent );
	}
	G_FreeEntity( ent );

	client->sess.connected = CON_DISCONNECTED;
}

/*
===========
G_SetPlayerSize

Set the player's bounding box from the g_bounds cvars.
============
*/
void G_SetPlayerSize( void ) {
	playerMins[1] = g_bounds_width.value * -0.5f;
	playerMins[0] = playerMins[1];
	playerMaxs[1] = g_bounds_width.value * 0.5f;
	playerMaxs[0] = playerMaxs[1];
	playerMaxs[2] = g_bounds_height_standing.value;
}

/*
===========
G_AddLean
============
*/
void G_AddLean( gentity_t *ent, vec3_t pos ) {
	AddLeanToPosition( pos, ent->client->ps.viewangles[YAW], ent->client->ps.leanf,
					   16.0f, 20.0f );
}

/*
===========
HeadHitEnt_Pain

The head hit box passes its damage on to the player.
============
*/
void HeadHitEnt_Pain( gentity_t *self, gentity_t *attacker, int damage, const float *point,
					  int mod, const float *dir, int hitLoc ) {
	gentity_t   *owner;

	self->health = 99999;

	owner = &g_entities[self->r.ownerNum];
	if ( owner->takedamage ) {
		G_Damage( owner, attacker, attacker, dir, point, damage, 0, mod, hitLoc );
	}
}

/*
===========
HeadHitEnt_Die
============
*/
void HeadHitEnt_Die( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage,
					 int mod, int weapon, const float *dir, int hitLoc ) {
	gentity_t   *owner;

	owner = &g_entities[self->r.ownerNum];

	self->health = 99999;

	if ( owner->takedamage ) {
		G_Damage( owner, attacker, attacker, dir, self->r.currentOrigin, damage, 0, mod, hitLoc );
	}
}

/*
===========
G_UpdateHeadHitEnt

Keep the head hit box on the player's eye, spawning it on first use.
============
*/
void G_UpdateHeadHitEnt( gentity_t *ent ) {
	vec3_t pos;
	gentity_t   *headHitEnt;

	VectorCopy( ent->r.currentOrigin, pos );
	pos[2] += ent->client->ps.viewHeightCurrent;
	G_AddLean( ent, pos );

	headHitEnt = ent->client->pHeadHitEnt;
	if ( !headHitEnt ) {
		ent->client->pHeadHitEnt = G_Spawn();
		headHitEnt = ent->client->pHeadHitEnt;

		VectorSet( headHitEnt->r.mins, -8, -8, -8 );
		VectorSet( headHitEnt->r.maxs, 8, 8, 8 );
		headHitEnt->r.contents = CONTENTS_CLIPSHOT | CONTENTS_MISSILECLIP;
		headHitEnt->r.ownerNum = ent->s.number;
		headHitEnt->pain = PAIN_HEADHITENT;
		headHitEnt->die = DIE_HEADHITENT;
		headHitEnt->health = 99999;
		headHitEnt->takedamage = qtrue;
	}

	G_SetOrigin( headHitEnt, pos );
	trap_LinkEntity( headHitEnt );
}

/*
===========
G_RemoveHeadHitEnt
============
*/
void G_RemoveHeadHitEnt( gentity_t *ent ) {
	gentity_t   *headHitEnt;

	headHitEnt = ent->client->pHeadHitEnt;
	if ( !headHitEnt ) {
		return;
	}

	headHitEnt->takedamage = qfalse;
	headHitEnt->r.contents = 0;
	headHitEnt->r.ownerNum = ENTITYNUM_NONE;
	headHitEnt->nextthink = level.time + 1;
	headHitEnt->think = THINK_FREEENTITY;
	ent->client->pHeadHitEnt = NULL;
}
