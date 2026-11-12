// g_active.cpp -- per-client think and end-of-frame processing

#include "g_local.h"
#include "bg_local.h"

#define VectorCompare( a,b )        ( (a)[0]==(b)[0] && (a)[1]==(b)[1] && (a)[2]==(b)[2] )

// what a dead player collides with: not the bodies
#define MASK_DEADSOLID          0x00810011

qboolean    BG_PlayerTouchesItem( playerState_t *ps, entityState_t *item, int atTime );

// trigger contents an entity of each kind can set off
#define CONTENTS_TRIGGER_VEHICLE    0x00000008
#define CONTENTS_TRIGGER_AXIS       0x00040000
#define CONTENTS_TRIGGER_ALLIES     0x00080000
#define CONTENTS_TRIGGER_NEUTRAL    0x00100000
#define CONTENTS_TRIGGER_NONSENTIENT 0x00400000
#define CONTENTS_VEHICLE            0x00800000

/*
===============
P_DamageFeedback

Called just before a snapshot is sent to the given player.
Totals up all damage and generates both the player_state_t
damage values to that client for pain blends and kicks, and
global pain sound events for all clients.
===============
*/
void P_DamageFeedback( gentity_t *player ) {
	gclient_t   *client;
	float count;
	vec3_t angles;
	int percent;

	client = player->client;
	if ( client->ps.pm_type >= PM_DEAD ) {
		return;
	}

	// total points of damage shot at the player this frame
	if ( client->damage_blood <= 0 ) {
		return;
	}
	if ( client->sess.maxHealth <= 0 ) {
		return;
	}

	percent = 100 * client->damage_blood / client->sess.maxHealth;
	if ( percent > 127 ) {
		percent = 127;
	}
	count = percent;

	client->ps.aimSpreadScale += count;
	if ( client->ps.aimSpreadScale > 255.0f ) {
		client->ps.aimSpreadScale = 255.0f;
	}

	// world damage (falling, slime, etc) uses a special code
	// to make the blend blob centered instead of positional
	if ( client->damage_fromWorld ) {
		client->ps.damagePitch = 255;
		client->ps.damageYaw = 255;
		client->damage_fromWorld = qfalse;
	} else {
		vectoangles( client->damage_from, angles );
		client->ps.damagePitch = angles[PITCH] * ( 256.0f / 360.0f );
		client->ps.damageYaw = angles[YAW] * ( 256.0f / 360.0f );
	}

	// play an apropriate pain sound
	if ( level.time > player->pain_debounce_time && !( player->flags & FL_GODMODE ) ) {
		int healthPercent = (int)( client->ps.stats[STAT_HEALTH]
								   / (float)client->ps.stats[STAT_MAX_HEALTH] * 100.0f );
		if ( healthPercent < 0 ) {
			healthPercent = 0;
		} else if ( healthPercent > 100 ) {
			healthPercent = 100;
		}
		G_AddEvent( player, EV_PAIN, healthPercent );
		player->pain_debounce_time = level.time + 700;
	}

	client->ps.damageEvent++;   // always increment this since we do multiple view damage anims
	client->ps.damageCount = percent;

	//
	// clear totals
	//
	client->damage_blood = 0;
}

void G_SetClientSound( gentity_t *ent ) {
	ent->s.loopSound = 0;
}

/*
==============
G_TouchEnts

Run the touch callbacks of every entity pmove bumped into.
==============
*/
void G_TouchEnts( gentity_t *ent, int numtouch, int *touchents ) {
	int i, j;
	gentity_t   *other;

	for ( i = 0 ; i < numtouch ; i++ ) {
		for ( j = 0 ; j < i ; j++ ) {
			if ( touchents[j] == touchents[i] ) {
				break;
			}
		}
		if ( j != i ) {
			continue;   // duplicated
		}
		other = &g_entities[ touchents[i] ];

		if ( Scr_IsSystemActive( 1 ) ) {
			Scr_AddEntityNum( other->s.number, 0 );
			Scr_NotifyNum( ent->s.number, 0, scr_const.touch, 1 );
			Scr_AddEntityNum( ent->s.number, 0 );
			Scr_NotifyNum( other->s.number, 0, scr_const.touch, 1 );
		}

		if ( ent->touch ) {
			g_touchFuncs[ent->touch]( ent, other, qtrue );
		}

		if ( other->touch ) {
			g_touchFuncs[other->touch]( other, ent, qtrue );
		}
	}
}

/*
==============
ClientImpacts
==============
*/
void ClientImpacts( gentity_t *ent, pmove_t *pm ) {
	G_TouchEnts( ent, pm->numtouch, pm->touchents );
}

/*
============
G_TouchVehicles

Find all vehicles that ent's current position touches.
============
*/
static const vec3_t touchVehicleRange = { 40, 40, 52 };

void G_TouchVehicles( gentity_t *ent, const vec3_t origin ) {
	int i, num;
	int touch[MAX_GENTITIES];
	gentity_t   *hit;
	vec3_t mins, maxs;

	if ( ent->tagInfo ) {
		return;
	}

	VectorSubtract( origin, touchVehicleRange, mins );
	VectorAdd( touchVehicleRange, origin, maxs );

	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES, CONTENTS_VEHICLE );

	// can't use ent->absmin, because that has a one unit pad
	VectorAdd( ent->r.mins, origin, mins );
	VectorAdd( ent->r.maxs, origin, maxs );

	for ( i = 0 ; i < num ; i++ ) {
		hit = &g_entities[touch[i]];

		if ( hit->s.eType != ET_VEHICLE ) {
			continue;
		}
		if ( !hit->r.bmodel ) {
			continue;
		}
		if ( !hit->touch && !ent->touch ) {
			continue;
		}
		if ( !trap_EntityContactCapsule( mins, maxs, hit ) ) {
			continue;
		}

		if ( Scr_IsSystemActive( 1 ) ) {
			Scr_AddEntityNum( ent->s.number, 0 );
			Scr_NotifyNum( hit->s.number, 0, scr_const.touch, 1 );
			Scr_AddEntityNum( hit->s.number, 0 );
			Scr_NotifyNum( ent->s.number, 0, scr_const.touch, 1 );
		}

		if ( hit->touch ) {
			g_touchFuncs[hit->touch]( hit, ent, qtrue );
		}

		if ( ent->actor && ent->touch ) {
			g_touchFuncs[ent->touch]( ent, hit, qtrue );
		}
	}
}

/*
============
G_DoTouchTriggers

Find all trigger entities that ent's current position touches.
============
*/
static const vec3_t touchTriggerRange = { 40, 40, 52 };

void G_DoTouchTriggers( gentity_t *ent, const vec3_t origin ) {
	int i, num;
	int touch[MAX_GENTITIES];
	gentity_t   *hit;
	vec3_t mins, maxs;
	int mask;

	if ( ent->scr_vehicle ) {
		mask = CONTENTS_TRIGGER_VEHICLE;
	} else if ( !ent->sentient ) {
		mask = CONTENTS_TRIGGER_NONSENTIENT;
	} else if ( ent->client ) {
		mask = CONTENTS_TRIGGER;
	} else if ( ent->sentient->eTeam == TEAM_AXIS ) {
		mask = CONTENTS_TRIGGER_AXIS;
	} else if ( ent->sentient->eTeam == TEAM_ALLIES ) {
		mask = CONTENTS_TRIGGER_ALLIES;
	} else if ( ent->sentient->eTeam == TEAM_NEUTRAL ) {
		mask = CONTENTS_TRIGGER_NEUTRAL;
	} else {
		return;
	}

	VectorSubtract( origin, touchTriggerRange, mins );
	VectorAdd( touchTriggerRange, origin, maxs );

	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES, mask );

	// can't use ent->absmin, because that has a one unit pad
	VectorAdd( ent->r.mins, origin, mins );
	VectorAdd( ent->r.maxs, origin, maxs );

	for ( i = 0 ; i < num ; i++ ) {
		hit = &g_entities[touch[i]];

		if ( !hit->touch && !ent->touch ) {
			continue;
		}

		// use seperate code for determining if an item is picked up
		// so you don't have to actually contact its bounding box
		if ( hit->s.eType == ET_ITEM ) {
			if ( !ent->client || !BG_PlayerTouchesItem( &ent->client->ps, &hit->s, level.time ) ) {
				continue;
			}
		} else if ( !trap_EntityContactCapsule( mins, maxs, hit ) ) {
			continue;
		}

		if ( Scr_IsSystemActive( 1 ) ) {
			Scr_AddEntityNum( ent->s.number, 0 );
			Scr_NotifyNum( hit->s.number, 0, scr_const.touch, 1 );
			Scr_AddEntityNum( hit->s.number, 0 );
			Scr_NotifyNum( ent->s.number, 0, scr_const.touch, 1 );
		}

		if ( hit->touch ) {
			g_touchFuncs[hit->touch]( hit, ent, qtrue );
		}

		if ( ent->actor && ent->touch ) {
			g_touchFuncs[ent->touch]( ent, hit, qtrue );
		}
	}
}

/*
================
ClientEvents

Events will be passed on to the clients for presentation,
but any server game effects are handled here
================
*/
void ClientEvents( gentity_t *ent, int oldEventSequence ) {
	int i;
	int event;
	int eventParm;
	gclient_t   *client;
	float ratio;
	sentient_t  *sentient;
	team_t enemyTeam;
	int teamFlags;
	vec3_t origin;

	client = ent->client;

	if ( oldEventSequence < client->ps.eventSequence - MAX_EVENTS ) {
		oldEventSequence = client->ps.eventSequence - MAX_EVENTS;
	}

	for ( i = oldEventSequence; i < client->ps.eventSequence; i++ ) {
		event = client->ps.events[i & ( MAX_EVENTS - 1 )];
		eventParm = client->ps.eventParms[i & ( MAX_EVENTS - 1 )];

		if ( event >= EV_LANDING_PAIN_DEFAULT && event < EV_FOLIAGE_SOUND ) {
			// not in the player model
			if ( ent->s.eType != ET_PLAYER ) {
				return;
			}
			if ( eventParm >= 100 ) {
				ratio = 1.1f;
			} else {
				ratio = eventParm * 0.01f;
			}
			if ( ratio != 0.0f ) {
				ratio *= client->ps.stats[STAT_MAX_HEALTH];
				ent->pain_debounce_time = level.time + 200;
				G_Damage( ent, NULL, NULL, NULL, NULL, (int)ratio, 0, MOD_FALLING, HITLOC_NONE );
			}
			continue;
		}

		switch ( event ) {
		case EV_FIRE_WEAPON:
		case EV_FIRE_WEAPONB:
		case EV_FIRE_WEAPON_LASTSHOT:
		case EV_FIRE_WEAPON_MG42:
		case EV_FIRE_QUADBARREL_1:
		case EV_FIRE_QUADBARREL_2:
			FireWeapon( ent );
			break;

		case EV_FIRE_MELEE:
			FireWeaponMelee( ent );
			break;

		case EV_GRENADE_SUICIDE:
			if ( ent->client && !( ent->flags & FL_GODMODE ) ) {
				ent->health = 0;
				ent->client->ps.stats[STAT_HEALTH] = 0;
				player_die( ent, ent, ent, 100000, MOD_SUICIDE, 0, NULL, HITLOC_NONE );
			}
			break;

		case EV_FOLIAGE_SOUND:
			break;

		default:
			// the AI hears footsteps that aren't crouched or aiming
			if ( ent->client->ps.pm_flags & PMF_DUCKED ) {
				break;
			}
			if ( ent->client->sess.cmd.buttons & BUTTON_ADS ) {
				break;
			}
			if ( !( ( event >= EV_FOOTSTEP_RUN_DEFAULT && event < EV_FOOTSTEP_WALK_DEFAULT )
					|| ( event >= EV_FOOTSTEP_WALK_DEFAULT && event < EV_FOOTSTEP_PRONE_DEFAULT )
					|| ( event >= EV_JUMP_DEFAULT && event < EV_LANDING_DEFAULT )
					|| ( event >= EV_LANDING_DEFAULT && event < EV_LANDING_PAIN_DEFAULT )
					|| ( event >= EV_LANDING_PAIN_DEFAULT && event < EV_FOLIAGE_SOUND ) ) ) {
				break;
			}
			sentient = ent->sentient;
			if ( !sentient ) {
				break;
			}
			enemyTeam = Sentient_EnemyTeam( sentient->eTeam );
			if ( !enemyTeam ) {
				break;
			}
			teamFlags = 1 << enemyTeam;
			Sentient_GetOrigin( sentient, origin );
			if ( event >= EV_FOOTSTEP_WALK_DEFAULT && event < EV_FOOTSTEP_PRONE_DEFAULT ) {
				Actor_BroadcastPointEvent( ent, AI_EV_FOOTSTEP_LITE, teamFlags, origin, 0 );
			} else {
				Actor_BroadcastPointEvent( ent, AI_EV_FOOTSTEP, teamFlags, origin, 0 );
			}
			break;
		}
	}
}

/*
==============
Client_ClaimNode

The player claims the path node he stands on, so the actors keep off it.
==============
*/
void Client_ClaimNode( gentity_t *ent ) {
	pathnode_t  *node;
	gentity_t   *lookat;
	vec3_t origin;

	node = Sentient_NearestNode( ent->sentient, NULL, NULL, 0 );

	origin[0] = ent->sentient->ent->r.currentOrigin[0];
	origin[1] = ent->sentient->ent->r.currentOrigin[1];

	if ( node && VectorDistanceSquared2D( node->vOrigin, origin ) > 1024 ) {
		node = NULL;
	}

	if ( node == ent->sentient->pClaimedNode ) {
		return;
	}

	if ( ent->sentient->pClaimedNode ) {
		lookat = ent->client->pLookatEnt;
		if ( lookat && lookat->actor && !lookat->sentient->pClaimedNode ) {
			Path_RelinquishNodeTemporarily( ent->sentient->pClaimedNode, ent->sentient );
		} else {
			Path_RelinquishNodePermanently( ent->sentient->pClaimedNode, ent->sentient );
		}
		ent->sentient->pClaimedNode = NULL;
	}

	if ( !node ) {
		return;
	}

	if ( node->pOwner ) {
		origin[0] = node->pOwner->ent->r.currentOrigin[0];
		origin[1] = node->pOwner->ent->r.currentOrigin[1];
		if ( VectorDistanceSquared2D( origin, node->vOrigin ) < 1024 ) {
			return;
		}
	}

	Path_ForceClaimNode( node, ent->sentient );
	ent->sentient->pClaimedNode = node;
}

/*
==============
ClientThink_real

This will be called once for each client frame, which will
usually be a couple times for each server frame on fast clients.
==============
*/
void ClientThink_real( gentity_t *ent ) {
	gclient_t   *client;
	pmove_t pm;
	int oldEventSequence;
	int msec;
	usercmd_t   *ucmd;

	client = ent->client;

	// don't think if the client is not yet connected (and thus not yet spawned in)
	if ( client->sess.connected != CON_CONNECTED ) {
		return;
	}

	ucmd = &client->sess.cmd;

	// sanity check the command time to prevent speedup cheating
	if ( ucmd->serverTime > level.time + 200 ) {
		ucmd->serverTime = level.time + 200;
	}
	if ( ucmd->serverTime < level.time - 1000 ) {
		ucmd->serverTime = level.time - 1000;
	}

	msec = ucmd->serverTime - client->ps.commandTime;
	if ( msec < 1 ) {
		if ( msec >= -100 ) {
			return;
		}
		client->ps.commandTime = ucmd->serverTime - 100;
	}

	if ( pmove_msec.integer < 8 ) {
		trap_Cvar_Set( "pmove_msec", "8" );
	} else if ( pmove_msec.integer > 33 ) {
		trap_Cvar_Set( "pmove_msec", "33" );
	}

	if ( pmove_fixed.integer || client->sess.pmoveFixed ) {
		ucmd->serverTime = ( ( ucmd->serverTime + pmove_msec.integer - 1 ) / pmove_msec.integer )
						   * pmove_msec.integer;
	}

	if ( client->bFrozen ) {
		client->ps.pm_flags |= PMF_IGNORE_INPUT;
	} else {
		client->ps.pm_flags &= ~PMF_IGNORE_INPUT;
	}

	if ( client->noclip ) {
		client->ps.pm_type = PM_NOCLIP;
	} else if ( client->ufo ) {
		client->ps.pm_type = PM_UFO;
	} else if ( client->ps.stats[STAT_HEALTH] <= 0 ) {
		client->ps.pm_type = ent->tagInfo ? PM_DEAD_LINKED : PM_DEAD;
	} else {
		client->ps.pm_type = ent->tagInfo ? PM_NORMAL_LINKED : PM_NORMAL;
	}

	client->ps.gravity = g_gravity.integer;
	client->ps.speed = g_speed.integer;

	client->currentAimSpreadScale = client->ps.aimSpreadScale * ( 1.0f / 255.0f );

	oldEventSequence = client->ps.eventSequence;

	// set up for pmove
	memset( &pm, 0, sizeof( pm ) );
	pm.ps = &client->ps;
	pm.cmd = *ucmd;
	pm.oldcmd = client->sess.oldcmd;
	if ( client->ps.pm_type >= PM_DEAD ) {
		pm.tracemask = MASK_DEADSOLID;
	} else {
		pm.tracemask = ent->clipmask;
	}
	pm.debugLevel = g_debugMove.integer;
	pm.pointcontents = trap_PointContents;
	pm.trace = trap_TraceCapsule;
	pm.trace2 = trap_TraceCapsule;
	pm.trace3 = trap_TraceCapsule;
	pm.pmove_fixed = pmove_fixed.integer | client->sess.pmoveFixed;
	pm.pmove_msec = pmove_msec.integer;

	VectorCopy( client->ps.origin, client->oldOrigin );

	Pmove( &pm );

	if ( client->ps.eFlags & EF_CAPSULE ) {
		ent->r.svFlags |= SVF_CAPSULE;
	} else {
		ent->r.svFlags &= ~SVF_CAPSULE;
	}

	// standing on another client: slide off
	if ( ent->client->ps.groundEntityNum >= 0 && ent->client->ps.groundEntityNum < MAX_CLIENTS_SP
		 && VectorLength( ent->client->ps.velocity ) < 200 ) {
		ent->client->ps.velocity[0] += crandom() * 100;
		ent->client->ps.velocity[1] += crandom() * 100;
		ent->client->ps.velocity[2] += 200;
	}

	// save results of pmove
	if ( ent->client->ps.eventSequence != oldEventSequence ) {
		ent->r.eventTime = level.time;
	}

	BG_PlayerStateToEntityStateExtrapolate( &ent->client->ps, &ent->s, ent->client->ps.commandTime, qtrue );

	// use the snapped origin for linking so it matches client predicted versions
	VectorCopy( ent->s.pos.trBase, ent->r.currentOrigin );
	VectorCopy( pm.mins, ent->r.mins );
	VectorCopy( pm.maxs, ent->r.maxs );

	ent->waterlevel = pm.waterlevel;
	ent->watertype = pm.watertype;

	// execute client events
	ClientEvents( ent, oldEventSequence );

	// link entity now, after any personal teleporters have been used
	trap_LinkEntity( ent );

	if ( !VectorCompare( client->ps.origin, client->oldOrigin ) ) {
		ent->sentient->bNearestNodeValid = qfalse;
	}

	if ( !ent->client->noclip && !ent->client->ufo && ent->client->ps.pm_type < PM_DEAD ) {
		G_DoTouchTriggers( ent, ent->client->ps.origin );
		G_TouchVehicles( ent, ent->client->ps.origin );
	}

	// NOTE: now copy the exact origin over otherwise clients can be snapped into solid
	VectorCopy( ent->client->ps.origin, ent->r.currentOrigin );

	VectorClear( ent->r.currentAngles );
	ent->r.currentAngles[YAW] = ent->client->ps.viewangles[YAW];

	// touch other objects
	ClientImpacts( ent, &pm );

	if ( level.time >= client->lastTouchTime + 500 ) {
		client->lastPushedTime = level.time;
	}

	// save results of triggers and client events
	if ( ent->client->ps.eventSequence != oldEventSequence ) {
		ent->r.eventTime = level.time;
	}

	// swap and latch button actions
	client->oldbuttons = client->buttons;
	client->buttons = ucmd->buttons;
	client->latched_buttons = client->buttons & ~client->oldbuttons;
	client->oldwbuttons = client->wbuttons;
	client->wbuttons = ucmd->wbuttons;
	client->latched_wbuttons = client->wbuttons & ~client->oldwbuttons;

	// the gun angles the client predicted
	client->fGunPitch = ucmd->gunAimValues[0];
	client->fGunYaw = ucmd->gunAimValues[1];
	client->vGunOffset[0] = ucmd->gunAimValues[2];
	client->vGunOffset[1] = ucmd->gunAimValues[3];
	client->vGunOffset[2] = ucmd->gunAimValues[4];

	// activate is a latched event (occurs on keydown only)
	if ( client->latched_buttons & BUTTON_ACTIVATE ) {
		Cmd_Activate_f( ent );
	}
	if ( client->buttons & BUTTON_ACTIVATE ) {
		Cmd_HoldUseActivate_f( ent );
	}

	if ( client->ps.pm_type >= PM_DEAD ) {
		if ( level.time > client->respawnTime ) {
			respawn( ent );
		}
		return;
	}

	Client_ClaimNode( ent );
}

/*
==================
ClientThink

A new command has arrived from the client
==================
*/
void ClientThink( int clientNum ) {
	gentity_t *ent;

	ent = g_entities + clientNum;
	ent->client->sess.oldcmd = ent->client->sess.cmd;
	trap_GetUsercmd( clientNum, &ent->client->sess.cmd );

	// mark the time we got info, so we can display the
	// phone jack if they don't get any for a while
	ent->client->lastCmdTime = level.time;

	ClientThink_real( ent );

	if ( ent->client->ps.leanf != 0 ) {
		G_UpdateHeadHitEnt( ent );
	} else {
		G_RemoveHeadHitEnt( ent );
	}
}

/*
==================
G_RunClient
==================
*/
void G_RunClient( gentity_t *ent ) {
}

/*
==============
ClientEndFrame

Called at the end of each server frame for each connected client
A fast client will have multiple ClientThink for each ClientEdFrame,
while a slow client may have multiple ClientEndFrame between ClientThink.
==============
*/
void ClientEndFrame( gentity_t *ent ) {
	sentient_t  *sentient;
	pathnode_t  *node;
	vec3_t origin;
	vec3_t viewpos;

	if ( ent->client->ps.eFlags & EF_TURRET_ACTIVE ) {
		turret_think_client( &level.gentities[ent->client->ps.viewlocked_entNum] );
	}

	G_VehicleClientThink();

	if ( !ent->client->noclip && !ent->client->ufo ) {
		if ( ent->tagInfo ) {
			if ( ent->client->ps.stats[STAT_HEALTH] > 0 ) {
				ent->client->ps.pm_type = PM_NORMAL_LINKED;
			} else {
				ent->client->ps.pm_type = PM_DEAD_LINKED;
			}
			G_SetPlayerFixedLink( ent );
			VectorCopy( ent->r.currentOrigin, ent->client->ps.origin );
		} else if ( ent->client->ps.pm_type == PM_NORMAL_LINKED
					|| ent->client->ps.pm_type == PM_DEAD_LINKED ) {
			// the unlinked type is the one before it
			ent->client->ps.pm_type = (pmtype_t)( ent->client->ps.pm_type - 1 );
		}
	}

	// keep the chain position the actors follow the player along up to date
	sentient = ent->sentient;
	if ( sentient->iActualChainPosTime != level.time ) {
		sentient->iActualChainPosTime = level.time;
		VectorCopy( sentient->ent->r.currentOrigin, origin );
		node = Path_FindChainPos( origin, sentient->pActualChainPos );
		if ( node ) {
			sentient->pActualChainPos = node;
		}
	}

	if ( ent->client->ps.commandTime && level.time > 500 ) {
		G_CheckForPreventFriendlyFire( ent );
		G_CheckForCursorHints( ent );
	}

	// burn from lava, etc
	P_DamageFeedback( ent );

	// add the EF_CONNECTION flag if we haven't gotten commands recently
	if ( level.time - ent->client->lastCmdTime > 1000 ) {
		ent->s.eFlags |= EF_CONNECTION;
	} else {
		ent->s.eFlags &= ~EF_CONNECTION;
	}

	ent->client->ps.stats[STAT_HEALTH] = ent->health;   // FIXME: get rid of ent->health...

	ent->s.loopSound = 0;
	BG_PlayerStateToEntityStateExtrapolate( &ent->client->ps, &ent->s, ent->client->ps.commandTime, qtrue );

	// a cooking grenade warns the actors around
	if ( bg_weaponInfo[ent->client->ps.weapon]->weaponType == WEAPTYPE_GRENADE
		 && ent->client->ps.grenadeTimeLeft && ent->client->ps.grenadeTimeLeft < 3000 ) {
		Actor_BroadcastPointEvent( ent, AI_EV_GRENADE_COOK, 0, ent->client->ps.origin, 0 );
	}

	VectorCopy( ent->client->ps.origin, viewpos );
	viewpos[2] += ent->client->ps.viewHeightCurrent;
	G_AddLean( ent, viewpos );

	ent->client->ps.iCompassFriendInfo = G_GetNonPVSFriendlyInfo( viewpos, ent->client->compassFriendEnt );
	if ( ent->client->ps.iCompassFriendInfo ) {
		ent->client->compassFriendEnt = level.actors[ent->client->ps.iCompassFriendInfo & 63].ent->s.number;
	} else {
		ent->client->compassFriendEnt = ENTITYNUM_NONE;
	}

	ent->client->ps.iCompassTankInfo = G_GetNonPVSTankInfo( viewpos, ent->client->compassTankEnt );
	if ( ent->client->ps.iCompassTankInfo ) {
		ent->client->compassTankEnt = G_GetTankEntNum( ent->client->ps.iCompassTankInfo & 63 );
	} else {
		ent->client->compassTankEnt = ENTITYNUM_NONE;
	}
}
