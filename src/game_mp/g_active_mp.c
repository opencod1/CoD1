// g_active_mp.c -- per-client think and end-of-frame processing

#include <string.h>
#include <math.h>

#include "g_local.h"

// set for a live player in the world, cleared for a dead one
#define SVF_VISIBLE_PLAYER          0x00000002

// content masks for dead players and spectators
#define MASK_DEADSOLID              0x00810011
#define MASK_SPECTATORSOLID         0x00800011

// everything G_TouchTriggers gathers (CONTENTS_TRIGGER and friends)
#define MASK_TRIGGERSEARCH          0x405C0008

void        vectoangles( const vec3_t value1, vec3_t angles );
void        AnglesToAxis( const vec3_t angles, vec3_t axis[3] );
void        AxisToAngles( const vec3_t axis[3], vec3_t angles );
void        MatrixMultiply( const vec3_t in1[3], const vec3_t in2[3], vec3_t out[3] );
float       VectorNormalize2D( vec3_t v );

#define Vec2Length( v )     ( (float)sqrt( ( v )[0] * ( v )[0] + ( v )[1] * ( v )[1] ) )

qboolean    BG_PlayerTouchesItem( playerState_t *ps, entityState_t *item, int atTime );
void        BG_CalculateWeaponAngles( weaponState_t *state, vec3_t angles );
void        BG_CalculateWeaponPosition_Sway( const playerState_t *ps, vec3_t swayViewAngles,
                                         vec3_t swayOffset, vec3_t swayAngles, float scale, int msec );

extern vmCvar_t g_inactivity;
extern vmCvar_t g_speed;
extern vmCvar_t g_gravity;
extern vmCvar_t g_synchronousClients;
extern vmCvar_t g_debugMove;
extern vmCvar_t g_smoothClients;
extern vmCvar_t pmove_fixed;
extern vmCvar_t pmove_msec;
extern vmCvar_t g_debugLocDamage;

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
	vec3_t axis[3];
	float kick;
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

	kick = count * 0.2f;
	if ( kick < 5.0f ) {
		kick = 5.0f;
	} else if ( kick > 90.0f ) {
		kick = 90.0f;
	}

	// world damage (falling, slime, etc) uses a special code
	// to make the blend blob centered instead of positional
	if ( client->damage_fromWorld ) {
		client->v_dmg_roll = 0.0f;
		client->v_dmg_pitch = -kick;
		client->ps.damagePitch = 255;
		client->ps.damageYaw = 255;
		client->damage_fromWorld = qfalse;
	} else {
		vectoangles( client->damage_from, angles );
		AnglesToAxis( client->ps.viewangles, axis );
		client->v_dmg_roll = -( DotProduct( axis[1], client->damage_from ) * kick );
		client->v_dmg_pitch = DotProduct( axis[0], client->damage_from ) * kick;
		client->ps.damagePitch = (int)( angles[PITCH] * ( 256.0f / 360.0f ) );
		client->ps.damageYaw = (int)( angles[YAW] * ( 256.0f / 360.0f ) );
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
	client->damageTime = level.time - 20;
	client->ps.damageCount = percent;

	//
	// clear totals
	//
	client->damage_blood = 0;
}

/*
===============
G_SetClientSound
===============
*/
void G_SetClientSound( gentity_t *ent ) {
	ent->s.loopSound = 0;
}

/*
==============
ClientImpacts

Run the touch callbacks and the script touch notifies for everything Pmove
bumped into.
==============
*/
void ClientImpacts( gentity_t *ent, pmove_t *pm ) {
	int i, j;
	gentity_t   *other;

	for ( i = 0; i < pm->numtouch; i++ ) {
		for ( j = 0; j < i; j++ ) {
			if ( pm->touchents[j] == pm->touchents[i] ) {
				break;
			}
		}
		if ( j != i ) {
			continue;       // duplicated
		}

		other = &g_entities[pm->touchents[i]];

		if ( Scr_IsSystemActive( 1 ) ) {
			Scr_AddEntity( other );
			Scr_Notify( ent, scr_const.touch, 1 );
			Scr_AddEntity( ent );
			Scr_Notify( other, scr_const.touch, 1 );
		}

		if ( other->touch ) {
			other->touch( other, ent, 1 );
		}

		if ( ent->touch ) {
			ent->touch( ent, other, 1 );
		}
	}
}

/*
============
G_TouchTriggers

Find all trigger entities that ent's current position touches.
============
*/
void G_TouchTriggers( gentity_t *ent ) {
	int i, num;
	int touch[MAX_GENTITIES];
	gentity_t   *hit;
	vec3_t mins, maxs;
	static vec3_t range = { 40, 40, 52 };

	if ( !ent->client ) {
		return;
	}

	// dead clients don't activate triggers!
	if ( ent->client->ps.pm_type > PM_NORMAL_LINKED ) {
		return;
	}

	VectorSubtract( ent->client->ps.origin, range, mins );
	VectorAdd( ent->client->ps.origin, range, maxs );

	num = trap_EntitiesInBox( mins, maxs, touch, MAX_GENTITIES, MASK_TRIGGERSEARCH );

	// can't use ent->absmin, because that has a one unit pad
	VectorAdd( ent->client->ps.origin, ent->r.mins, mins );
	VectorAdd( ent->client->ps.origin, ent->r.maxs, maxs );

	for ( i = 0; i < num; i++ ) {
		hit = &g_entities[touch[i]];

		if ( !hit->touch && !ent->touch ) {
			continue;
		}

		// use seperate code for determining if an item is picked up
		// so you don't have to actually contact its bounding box
		if ( hit->s.eType == ET_ITEM ) {
			if ( !BG_PlayerTouchesItem( &ent->client->ps, &hit->s, level.time ) ) {
				continue;
			}
		} else {
			if ( !trap_EntityContact( mins, maxs, hit ) ) {
				continue;
			}
		}

		if ( Scr_IsSystemActive( 1 ) ) {
			Scr_AddEntity( ent );
			Scr_Notify( hit, scr_const.touch, 1 );
			Scr_AddEntity( hit );
			Scr_Notify( ent, scr_const.touch, 1 );
		}

		if ( hit->touch ) {
			hit->touch( hit, ent, 1 );
		}
	}
}

/*
=================
SpectatorThink
=================
*/
void SpectatorThink( gentity_t *ent, usercmd_t *ucmd ) {
	pmove_t pm;
	gclient_t   *client;

	client = ent->client;

	client->oldbuttons = client->buttons;
	client->buttons = client->sess.cmd.buttons;
	client->oldwbuttons = client->wbuttons;
	client->wbuttons = client->sess.cmd.wbuttons;

	if ( client->sess.forceSpectatorClient < 0 && G_ClientCanSpectateTeam( client, TEAM_NUM_TEAMS )
		 && client->spectatorClient >= 0
		 && ( ( client->buttons ^ client->oldbuttons ) & BUTTON_ADS ) ) {
		StopFollowing( ent );
	}

	// attack button cycles through spectators
	if ( ( client->buttons & BUTTON_ATTACK ) && !( client->oldbuttons & BUTTON_ATTACK ) ) {
		Cmd_FollowCycle_f( ent, 1 );
	} else if ( ( client->buttons & BUTTON_MELEE )
				&& !( client->oldbuttons & BUTTON_MELEE ) ) {
		Cmd_FollowCycle_f( ent, -1 );
	}

	if ( client->ps.pm_flags & PMF_FOLLOW ) {
		return;
	}

	client->ps.pm_type = PM_SPECTATOR;
	// faster than normal, unless free look is not allowed
	if ( G_ClientCanSpectateTeam( client, TEAM_NUM_TEAMS ) ) {
		client->ps.speed = 400;
	} else {
		client->ps.speed = 0;
	}

	// set up for pmove
	memset( &pm, 0, sizeof( pm ) );
	pm.ps = &client->ps;
	pm.cmd = *ucmd;
	pm.tracemask = MASK_SPECTATORSOLID;   // spectators can fly through bodies
	pm.trace = trap_TraceCapsule;
	pm.trace2 = trap_TraceCapsule;
	pm.trace3 = trap_TraceCapsule;
	pm.pointcontents = trap_PointContents;

	Pmove( &pm );

	// save results of pmove
	VectorCopy( client->ps.origin, ent->r.currentOrigin );

	trap_UnlinkEntity( ent );
}

/*
=================
ClientInactivityTimer

Returns qfalse if the client is dropped
=================
*/
qboolean ClientInactivityTimer( gclient_t *client ) {
	if ( !g_inactivity.integer ) {
		// give everyone some time, so if the operator sets g_inactivity during
		// gameplay, everyone isn't kicked
		client->inactivityTime = level.time + 60000;
		client->inactivityWarning = qfalse;
	} else if ( client->sess.cmd.forwardmove || client->sess.cmd.rightmove
				|| client->sess.cmd.upmove || ( client->sess.cmd.buttons & BUTTON_ATTACK ) ) {
		client->inactivityTime = level.time + g_inactivity.integer * 1000;
		client->inactivityWarning = qfalse;
	} else if ( !client->sess.localClient ) {
		if ( level.time > client->inactivityTime ) {
			trap_DropClient( client - level.clients, "GAME_DROPPEDFORINACTIVITY" );
			return qfalse;
		}
		if ( level.time > client->inactivityTime - 10000 && !client->inactivityWarning ) {
			client->inactivityWarning = qtrue;
			trap_SendServerCommand( client - level.clients, 0,
									"c \"GAME_INACTIVEDROPWARNING\"" );
		}
	}
	return qtrue;
}

/*
====================
ClientIntermissionThink
====================
*/
void ClientIntermissionThink( gentity_t *ent ) {
	gclient_t   *client;

	client = ent->client;

	// swap and latch button actions
	client->oldbuttons = client->buttons;
	client->buttons = client->sess.cmd.buttons;
	client->oldwbuttons = client->wbuttons;
	client->wbuttons = client->sess.cmd.wbuttons;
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
	int weapon;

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
			FireWeapon( ent );
			break;

		case EV_FIRE_MELEE:
			FireWeaponMelee( ent );
			break;

		case EV_DROPWEAPON:
			weapon = ent->client->ps.weapon;
			if ( weapon && Com_BitCheck( ent->client->ps.weapons, weapon ) ) {
				Drop_Weapon( ent, weapon, "tag_weapon_right" );
			}
			break;

		default:
			break;
		}
	}
}

/*
==============
G_SetClientContents
==============
*/
void G_SetClientContents( gentity_t *ent ) {
	if ( ent->client->noclip ) {
		ent->r.contents = 0;
	} else if ( ent->client->ufo ) {
		ent->r.contents = 0;
	} else if ( ent->client->sess.sessionState == STATE_DEAD ) {
		ent->r.contents = 0;
	} else {
		ent->r.contents = CONTENTS_BODY;
	}
}

/*
==============
ClientThink_real

This will be called once for each client frame, which will
usually be a couple times for each server frame on fast clients.

If "g_synchronousClients 1" is set, this will be called exactly
once for each server frame, which makes for smooth demo recording.
==============
*/
void ClientThink_real( gentity_t *ent, usercmd_t *ucmd ) {
	gclient_t   *client;
	pmove_t pm;
	int oldEventSequence;
	int msec;
	viewState_t viewState;
	weaponState_t weaponState;
	vec3_t angles;
	vec3_t aimAngles;
	vec3_t weaponAxis[3], aimAxis[3], axis[3];

	client = ent->client;

	// don't think if the client is not yet connected (and thus not yet spawned in)
	if ( client->sess.connected != CON_CONNECTED ) {
		return;
	}

	// sanity check the command time to prevent speedup cheating
	if ( ucmd->serverTime > level.time + 200 ) {
		ucmd->serverTime = level.time + 200;
	}
	if ( ucmd->serverTime < level.time - 1000 ) {
		ucmd->serverTime = level.time - 1000;
	}

	msec = ucmd->serverTime - client->ps.commandTime;
	// following others may result in bad times, but we still want
	// to check for follow toggles
	if ( msec < 1 && client->ps.clientNum == ent - g_entities ) {
		return;
	}
	if ( msec > 200 ) {
		msec = 200;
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

	//
	// check for exiting intermission
	//
	if ( client->sess.sessionState == STATE_INTERMISSION ) {
		ClientIntermissionThink( ent );
		return;
	}

	// spectators don't do much
	if ( client->sess.sessionState == STATE_SPECTATOR ) {
		SpectatorThink( ent, ucmd );
		return;
	}

	// check for inactivity timer, but never drop the local client of a non-dedicated server
	if ( !ClientInactivityTimer( client ) ) {
		return;
	}

	oldEventSequence = client->ps.eventSequence;

	// set up for pmove
	memset( &pm, 0, sizeof( pm ) );
	pm.ps = &client->ps;
	pm.cmd = *ucmd;
	pm.oldcmd = client->sess.oldcmd;
	if ( client->ps.pm_type >= PM_DEAD ) {
		pm.tracemask = MASK_DEADSOLID;
	} else {
		pm.tracemask = MASK_CLIENTSOLID;
	}
	pm.pointcontents = trap_PointContents;
	pm.trace = trap_TraceCapsule;
	pm.trace2 = trap_TraceCapsule;
	pm.trace3 = trap_TraceCapsule;
	pm.debugLevel = g_debugMove.integer;
	pm.pmove_fixed = pmove_fixed.integer | client->sess.pmoveFixed;
	pm.pmove_msec = pmove_msec.integer;

	VectorCopy( client->ps.origin, client->oldOrigin );

	// swap and latch button actions
	client->oldbuttons = client->buttons;
	client->buttons = client->sess.cmd.buttons;
	client->latched_buttons = client->buttons & ~client->oldbuttons;
	client->oldwbuttons = client->wbuttons;
	client->wbuttons = client->sess.cmd.wbuttons;
	client->latched_wbuttons = client->wbuttons & ~client->oldwbuttons;

	// work out the view and weapon angles as the client does
	viewState.ps = &client->ps;
	viewState.damageTime = client->damageTime;
	viewState.time = level.time;
	viewState.v_dmg_pitch = client->v_dmg_pitch;
	viewState.v_dmg_roll = client->v_dmg_roll;
	viewState.xyspeed = BG_GetSpeed( &client->ps, level.time );

	BG_CalculateViewAngles( &viewState, angles );

	aimAngles[PITCH] = angles[PITCH] + client->ps.viewangles[PITCH];
	aimAngles[YAW] = angles[YAW] + client->ps.viewangles[YAW];
	aimAngles[ROLL] = angles[ROLL] + client->ps.viewangles[ROLL];

	BG_CalculateWeaponPosition_Sway( &client->ps, client->swayViewAngles, client->swayOffset,
	                                 client->swayAngles, 1.0f, msec );

	weaponState.ps = &client->ps;
	weaponState.xyspeed = viewState.xyspeed;
	weaponState.frametime = msec * 0.001f;
	VectorCopy( client->vLastMoveAng, weaponState.vLastMoveAng );
	weaponState.fLastIdleFactor = client->fLastIdleFactor;
	weaponState.time = viewState.time;
	weaponState.damageTime = client->damageTime;
	weaponState.v_dmg_pitch = client->v_dmg_pitch;
	weaponState.v_dmg_roll = client->v_dmg_roll;
	VectorCopy( client->vGunOffset, weaponState.vGunOffset );
	VectorCopy( client->vGunSpeed, weaponState.vGunSpeed );
	VectorCopy( client->swayAngles, weaponState.swayAngles );

	BG_CalculateWeaponAngles( &weaponState, angles );

	// an aim-down-sight weapon aims along the gun, not along the view
	if ( BG_IsAimDownSightWeapon( weaponState.ps->weapon ) && weaponState.ps->fWeaponPosFrac != 0.0f ) {
		AnglesToAxis( angles, weaponAxis );
		AnglesToAxis( aimAngles, aimAxis );
		// weapon offset first, then the view
		MatrixMultiply( weaponAxis, aimAxis, axis );
		AxisToAngles( axis, aimAngles );
	}

	VectorCopy( weaponState.vLastMoveAng, client->vLastMoveAng );
	client->fLastIdleFactor = weaponState.fLastIdleFactor;
	VectorCopy( weaponState.vGunOffset, client->vGunOffset );
	VectorCopy( weaponState.vGunSpeed, client->vGunSpeed );

	client->fGunPitch = aimAngles[PITCH];
	client->fGunYaw = aimAngles[YAW];

	Pmove( &pm );

	// set animMovetype to 1 if ducking
	if ( ent->client->ps.pm_flags & PMF_DUCKED ) {
		ent->s.animMovetype = 1;
	} else {
		ent->s.animMovetype = 0;
	}

	// save results of pmove
	if ( ent->client->ps.eventSequence != oldEventSequence ) {
		ent->eventTime = level.time;
		ent->r.eventTime = level.time;
	}

	if ( g_smoothClients.integer ) {
		BG_PlayerStateToEntityStateExtrapolate( &ent->client->ps, &ent->s, ent->client->ps.commandTime, qtrue );
	} else {
		BG_PlayerStateToEntityState( &ent->client->ps, &ent->s, qtrue );
	}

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

	if ( !ent->client->noclip ) {
		G_TouchTriggers( ent );
	}

	// NOTE: now copy the exact origin over otherwise clients can be snapped into solid
	VectorCopy( ent->client->ps.origin, ent->r.currentOrigin );

	VectorClear( ent->r.currentAngles );
	ent->r.currentAngles[YAW] = ent->client->ps.viewangles[YAW];

	// touch other objects
	ClientImpacts( ent, &pm );

	// save results of triggers and client events
	if ( ent->client->ps.eventSequence != oldEventSequence ) {
		ent->eventTime = level.time;
	}

	// activate is a latched event (occurs on keydown only)
	if ( client->latched_buttons & BUTTON_ACTIVATE ) {
		Cmd_Activate_f( ent );
	}
}

/*
==================
ClientThink

A new command has arrived from the client
==================
*/
void ClientThink( int clientNum ) {
	gentity_t   *ent;

	ent = g_entities + clientNum;

	ent->client->sess.oldcmd = ent->client->sess.cmd;
	trap_GetUsercmd( clientNum, &ent->client->sess.cmd );

	// mark the time we got info, so we can display the
	// phone jack if they don't get any for a while
	ent->client->lastCmdTime = level.time;

	if ( !g_synchronousClients.integer ) {
		ClientThink_real( ent, &ent->client->sess.cmd );
	}
}

/*
==================
G_RunClient
==================
*/
void G_RunClient( gentity_t *ent ) {
	if ( g_synchronousClients.integer ) {
		ent->client->sess.cmd.serverTime = level.time;
		ClientThink_real( ent, &ent->client->sess.cmd );
	}

	if ( ent->client->noclip ) {
		return;
	}

	if ( ent->tagInfo ) {
		if ( ent->client->sess.sessionState == STATE_DEAD ) {
			ent->client->ps.pm_type = PM_DEAD_LINKED;
		} else {
			ent->client->ps.pm_type = PM_NORMAL_LINKED;
		}

		G_SetFixedLink( ent, 2 );

		G_SetOrigin( ent, ent->r.currentOrigin );
		G_SetAngle( ent, ent->r.currentAngles );
		ent->s.pos.trType = TR_INTERPOLATE;
		ent->s.apos.trType = TR_INTERPOLATE;

		trap_LinkEntity( ent );

		VectorCopy( ent->r.currentOrigin, ent->client->ps.origin );
	} else if ( ent->client->ps.pm_type == PM_NORMAL_LINKED
				|| ent->client->ps.pm_type == PM_DEAD_LINKED ) {
		ent->client->ps.pm_type--;
	}
}

/*
==================
IntermissionClientEndFrame
==================
*/
void IntermissionClientEndFrame( gentity_t *ent ) {
	gclient_t   *client;

	client = ent->client;

	ent->r.svFlags = ( ent->r.svFlags & ~( SVF_NOCLIENT | SVF_VISIBLE_PLAYER ) ) | SVF_NOCLIENT;
	ent->takedamage = qfalse;
	ent->r.contents = 0;

	client->ps.pm_flags &= ~( PMF_INWORLD | PMF_SPECTATOR_FOLLOW | PMF_SPECTATOR_FREE );
	client->ps.pm_type = PM_INTERMISSION;
	client->ps.eFlags &= ~( EF_TALK | EF_FIRING );
	client->ps.viewmodelIndex = 0;
	ent->s.eType = ET_INVISIBLE;
}

/*
==================
SpectatorClientEndFrame

A spectator has the archived playerState of the client he is following, with his
own EF_VOTED bit.
==================
*/
void SpectatorClientEndFrame( gentity_t *ent ) {
	gclient_t   *client;
	clientState_t cs;
	playerState_t archived;
	int savedEFlags;

	client = ent->client;

	ent->r.svFlags = ( ent->r.svFlags & ~SVF_VISIBLE_PLAYER ) | SVF_NOCLIENT;
	ent->takedamage = qfalse;
	ent->r.contents = 0;

	client->ps.pm_flags &= ~PMF_INWORLD;
	ent->s.eType = ET_INVISIBLE;
	client->ps.viewmodelIndex = 0;
	client->fGunPitch = 0.0f;
	client->fGunYaw = 0.0f;

	if ( client->sess.forceSpectatorClient >= 0 ) {
		client->spectatorClient = client->sess.forceSpectatorClient;

		while ( 1 ) {
			if ( client->sess.archiveTime < 0 ) {
				client->sess.archiveTime = 0;
			}
			if ( trap_GetArchivedClientInfo( client->sess.forceSpectatorClient,
											 &client->sess.archiveTime, &archived, &cs )
				 && G_ClientCanSpectateTeam( client, cs.team ) ) {
				goto found;
			}
			if ( !client->sess.archiveTime ) {
				client->sess.forceSpectatorClient = -1;
				client->spectatorClient = -1;
				break;
			}
			client->sess.archiveTime -= 50;
		}
	}

	// a spectator that may not look around freely has to follow someone
	if ( client->spectatorClient < 0 && !G_ClientCanSpectateTeam( client, TEAM_NUM_TEAMS ) ) {
		Cmd_FollowCycle_f( ent, 1 );
	}

	if ( client->spectatorClient >= 0
		 && trap_GetArchivedClientInfo( client->spectatorClient,
										&client->sess.archiveTime, &archived, &cs )
		 && G_ClientCanSpectateTeam( client, cs.team ) ) {
found:
		savedEFlags = archived.eFlags ^ ( ( archived.eFlags ^ client->ps.eFlags ) & EF_VOTED );

		client->ps = archived;

		HudElem_UpdateClient( client, ent->s.number, HE_UPDATE_CURRENT );

		client->ps.eFlags = savedEFlags;
		client->ps.pm_flags = ( client->ps.pm_flags & ~PMF_INWORLD ) | PMF_FOLLOW;

		if ( client->sess.forceSpectatorClient >= 0 ) {
			client->ps.pm_flags &= ~( PMF_SPECTATOR_FOLLOW | PMF_SPECTATOR_FREE );
		} else {
			client->ps.pm_flags |= PMF_SPECTATOR_FOLLOW;
			if ( G_ClientCanSpectateTeam( client, TEAM_NUM_TEAMS ) ) {
				client->ps.pm_flags |= PMF_SPECTATOR_FREE;
			} else {
				client->ps.pm_flags &= ~PMF_SPECTATOR_FREE;
			}
		}
		return;
	}

	StopFollowing( ent );

	client->ps.pm_flags &= ~PMF_SPECTATOR_FREE;
	if ( G_ClientCanSpectateTeam( client, TEAM_ALLIES )
		 || G_ClientCanSpectateTeam( client, TEAM_AXIS )
		 || G_ClientCanSpectateTeam( client, TEAM_FREE ) ) {
		client->ps.pm_flags |= PMF_SPECTATOR_FOLLOW;
	} else {
		client->ps.pm_flags &= ~PMF_SPECTATOR_FOLLOW;
	}
}

/*
==================
G_ClientCanSpectateTeam
==================
*/
qboolean G_ClientCanSpectateTeam( gclient_t *client, int team ) {
	return ( client->sess.noSpectate & ( 1 << team ) ) == 0;
}


/*
==================
GetFollowPlayerState

Copy a client's playerState for the snapshot archive, without the current hud.
==================
*/
int GetFollowPlayerState( int clientNum, playerState_t *ps ) {
	gclient_t   *client;

	client = g_entities[clientNum].client;

	if ( !( client->ps.pm_flags & PMF_INWORLD ) ) {
		return qfalse;
	}

	*ps = client->ps;
	memset( ps->hud.current, 0, sizeof( ps->hud.current ) );

	return qtrue;
}

/*
==================
StuckInClient

Two live clients stuck in one another get pushed apart along the line between
them
==================
*/
qboolean StuckInClient( gentity_t *ent ) {
	int i;
	gentity_t   *other;
	float dir[2];
	float normal[2];
	float radius;
	float speed, otherSpeed;

	if ( !( ent->client->ps.pm_flags & PMF_INWORLD ) ) {
		return qfalse;
	}
	if ( ent->client->sess.sessionState != STATE_PLAYING ) {
		return qfalse;
	}
	if ( ent->r.contents != CONTENTS_BODY && ent->r.contents != CONTENTS_CORPSE ) {
		return qfalse;
	}

	other = g_entities;
	for ( i = 0; i < level.maxclients; i++, other++ ) {
		if ( !other->inuse ) {
			continue;
		}
		if ( !( other->client->ps.pm_flags & PMF_INWORLD ) ) {
			continue;
		}
		if ( other->client->sess.sessionState != STATE_PLAYING ) {
			continue;
		}
		if ( other == ent ) {
			continue;
		}
		if ( !other->client ) {
			continue;
		}
		if ( other->health <= 0 ) {
			continue;
		}
		if ( other->r.contents != CONTENTS_BODY && other->r.contents != CONTENTS_CORPSE ) {
			continue;
		}

		if ( other->r.absmin[0] > ent->r.absmax[0] || other->r.absmax[0] < ent->r.absmin[0]
			 || other->r.absmin[1] > ent->r.absmax[1] || other->r.absmax[1] < ent->r.absmin[1]
			 || other->r.absmin[2] > ent->r.absmax[2] || other->r.absmax[2] < ent->r.absmin[2] ) {
			continue;
		}

		if ( ent->r.svFlags & SVF_CAPSULE ) {
			if ( other->r.svFlags & SVF_CAPSULE ) {
				dir[0] = other->r.currentOrigin[0] - ent->r.currentOrigin[0];
				dir[1] = other->r.currentOrigin[1] - ent->r.currentOrigin[1];
				radius = other->r.maxs[0];
				radius += ent->r.maxs[0];
				if ( dir[1] * dir[1] + dir[0] * dir[0] > radius * radius ) {
					continue;
				}
			} else {
				dir[0] = other->r.currentOrigin[0] - ent->r.currentOrigin[0];
				dir[1] = other->r.currentOrigin[1] - ent->r.currentOrigin[1];
				normal[0] = dir[0];
				normal[1] = dir[1];
				VectorNormalize2D( normal );
				dir[0] += normal[0] * ( ent->r.maxs[0] * -1.0f );
				dir[1] += normal[1] * ( ent->r.maxs[0] * -1.0f );
				if ( fabs( dir[0] ) > other->r.maxs[0] && fabs( dir[1] ) > other->r.maxs[1] ) {
					continue;
				}
			}
		} else if ( other->r.svFlags & SVF_CAPSULE ) {
			dir[0] = ent->r.currentOrigin[0] - other->r.currentOrigin[0];
			dir[1] = ent->r.currentOrigin[1] - other->r.currentOrigin[1];
			normal[0] = dir[0];
			normal[1] = dir[1];
			VectorNormalize2D( normal );
			dir[0] += normal[0] * ( other->r.maxs[0] * -1.0f );
			dir[1] += normal[1] * ( other->r.maxs[0] * -1.0f );
			if ( fabs( dir[0] ) > ent->r.maxs[0] && fabs( dir[1] ) > ent->r.maxs[1] ) {
				continue;
			}
		}

		dir[0] = other->r.currentOrigin[0] - ent->r.currentOrigin[0];
		dir[1] = other->r.currentOrigin[1] - ent->r.currentOrigin[1];
		// jitter the push so two players on the same spot still separate
		dir[0] += crandom();
		dir[1] += crandom();
		VectorNormalize2D( dir );

		if ( Vec2Length( other->client->ps.velocity ) > 0.0f ) {
			otherSpeed = other->client->ps.speed;
		} else {
			otherSpeed = 0.0f;
		}
		if ( Vec2Length( ent->client->ps.velocity ) > 0.0f ) {
			speed = ent->client->ps.speed;
		} else {
			speed = 0.0f;
		}
		if ( otherSpeed < 0.0001f && speed < 0.0001f ) {
			otherSpeed = other->client->ps.speed;
			speed = ent->client->ps.speed;
		}

		other->client->ps.velocity[0] = dir[0] * otherSpeed;
		other->client->ps.velocity[1] = dir[1] * otherSpeed;
		other->client->ps.pm_time = 300;
		other->client->ps.pm_flags |= PMF_TIME_LAND;

		speed = -speed;
		ent->client->ps.velocity[0] = dir[0] * speed;
		ent->client->ps.velocity[1] = dir[1] * speed;
		ent->client->ps.pm_time = 300;
		ent->client->ps.pm_flags |= PMF_TIME_LAND;

		return qtrue;
	}

	return qfalse;
}

/*
==============
G_PlayerController

gentity_t.controller for a player
==============
*/
void G_PlayerController( gentity_t *self, unsigned int *partBits ) {
	BG_Player_DoControllers( self, &self->s, (int *)partBits, &bgs.clientinfo[self->s.clientNum] );
}

/*
==============
ClientEndFrame

Called at the end of each server frame for each connected client
A fast client will have multiple ClientThink for each ClientEndFrame,
while a slow client may have multiple ClientEndFrame between ClientThink.
==============
*/
void ClientEndFrame( gentity_t *ent ) {
	gclient_t   *client;
	clientInfo_t *ci;
	const char  *name;
	const char  *tagName;
	qboolean dobjChanged;
	int i;
	int info;
	vec3_t origin;

	client = ent->client;
	ci = NULL;

	ent->controller = NULL;
	client->ps.deltaTime = 0;

	if ( client->sess.connected != CON_CONNECTED ) {
		return;
	}

	if ( client->sess.sessionState == STATE_INTERMISSION ) {
		IntermissionClientEndFrame( ent );
		return;
	}

	if ( client->sess.sessionState == STATE_SPECTATOR ) {
		SpectatorClientEndFrame( ent );
		return;
	}

	if ( client->ps.clientNum != ent->s.number ) {
		vec3_t spawnOrigin;
		vec3_t spawnAngles;
		// the playerState still belongs to whoever this client was following:
		// put him back in the world
		VectorCopy( client->ps.origin, spawnOrigin );
		VectorSet( spawnAngles, 0, client->ps.viewangles[YAW], 0 );
		ClientSpawn( ent, spawnOrigin, spawnAngles );
		return;
	}

	ent->takedamage = qtrue;
	ent->r.svFlags = ( ent->r.svFlags & ~SVF_NOCLIENT ) | SVF_VISIBLE_PLAYER;
	client->ps.pm_flags = ( client->ps.pm_flags & ~( PMF_SPECTATOR_FOLLOW | PMF_SPECTATOR_FREE ) ) | PMF_INWORLD;
	client->ps.viewmodelIndex = client->sess.viewmodelIndex;

	G_SetClientContents( ent );

	client->dropWeaponTime = 0;
	if ( client->compassPingTime <= level.time ) {
		client->ps.eFlags &= ~EF_COMPASS_MARK;
	}

	if ( client->noclip ) {
		client->ps.pm_type = PM_NOCLIP;
	} else if ( client->ufo ) {
		client->ps.pm_type = PM_UFO;
	} else if ( client->sess.sessionState == STATE_DEAD ) {
		client->ps.pm_type = ent->tagInfo ? PM_DEAD_LINKED : PM_DEAD;
		ent->r.svFlags = ( ent->r.svFlags & ~( SVF_NOCLIENT | SVF_VISIBLE_PLAYER ) )
						 | SVF_NOCLIENT;
		ent->takedamage = qfalse;
	} else {
		client->ps.pm_type = ent->tagInfo ? PM_NORMAL_LINKED : PM_NORMAL;
	}

	client->ps.gravity = (int)g_gravity.value;
	client->ps.speed = (int)g_speed.value;
	client->currentAimSpreadScale = client->ps.aimSpreadScale * ( 1.0 / 255.0 );

	G_CheckForPreventFriendlyFire( ent );
	G_CheckForCursorHints( ent );

	// apply all the damage taken this frame
	P_DamageFeedback( ent );

	// add the EF_CONNECTION flag if we haven't gotten commands recently
	if ( level.time - client->lastCmdTime > 1000 ) {
		ent->s.eFlags |= EF_CONNECTION;
	} else {
		ent->s.eFlags &= ~EF_CONNECTION;
	}

	client->ps.stats[STAT_HEALTH] = ent->health;

	G_SetClientSound( ent );

	// set the latest infor
	if ( g_smoothClients.integer ) {
		BG_PlayerStateToEntityStateExtrapolate( &client->ps, &ent->s,
												client->ps.commandTime, qtrue );
	} else {
		BG_PlayerStateToEntityState( &client->ps, &ent->s, qtrue );
	}

	if ( ent->health > 0 && StuckInClient( ent ) ) {
		ent->r.contents = CONTENTS_CORPSE;
	}

	VectorCopy( client->ps.origin, origin );
	origin[2] += client->ps.viewHeightCurrent;
	G_AddLean( ent, origin );

	info = G_GetNonPVSFriendlyInfo( ent, origin, client->iLastCompassFriendlyInfoEnt );
	client->ps.iCompassFriendInfo = info;
	if ( info ) {
		client->iLastCompassFriendlyInfoEnt = info & 0x3F;
		if ( g_entities[info & 0x3F].s.eFlags & EF_COMPASS_MARK ) {
			client->ps.eFlags |= EF_COMPASS_MARK_FRIEND;
		} else {
			client->ps.eFlags &= ~EF_COMPASS_MARK_FRIEND;
		}
	} else {
		client->iLastCompassFriendlyInfoEnt = ENTITYNUM_NONE;
	}

	if ( ent->s.eType == ET_PLAYER ) {
		ci = &bgs.clientinfo[ent->s.clientNum];

		ent->controller = G_PlayerController;

		ci->lerpMoveDir = ent->s.angles2[YAW];
		ci->lerpLean = ent->s.leanf;
		ci->playerAngles[0] = client->ps.viewangles[PITCH];
		ci->playerAngles[1] = client->ps.viewangles[YAW];
		ci->playerAngles[2] = client->ps.viewangles[ROLL];

		dobjChanged = qfalse;

		name = G_ModelName( ent->model );
		client->sess.cs.modelindex = ent->model;
		if ( strcmp( ci->model, name ) ) {
			dobjChanged = qtrue;
			Q_strncpyz( ci->model, name, sizeof( ci->model ) );
		}

		for ( i = 0; i < MAX_ATTACHED_MODELS; i++ ) {
			if ( !ent->attachModelIndex[i] ) {
				ci->attachModelNames[i][0] = 0;
				ci->attachTagNames[i][0] = 0;
				client->sess.cs.attachModelIndex[i] = 0;
				client->sess.cs.attachTagIndex[i] = 0;
			} else {
				name = G_ModelName( ent->attachModelIndex[i] );
				client->sess.cs.attachModelIndex[i] = ent->attachModelIndex[i];
				if ( strcmp( ci->attachModelNames[i], name ) ) {
					dobjChanged = qtrue;
					Q_strncpyz( ci->attachModelNames[i], name,
								sizeof( ci->attachModelNames[i] ) );
				}

				tagName = SL_ConvertToString( ent->attachTagNames[i] );
				client->sess.cs.attachTagIndex[i] = G_TagIndex( tagName );
				if ( strcmp( ci->attachTagNames[i], tagName ) ) {
					dobjChanged = qtrue;
					Q_strncpyz( ci->attachTagNames[i], tagName,
								sizeof( ci->attachTagNames[i] ) );
				}
			}
		}

		if ( dobjChanged ) {
			G_SafeDObjFree( ent );
		}

		BG_UpdatePlayerDObj( ent, &ent->s, ci );
		BG_PlayerAnimation( ent, &ent->s, ci );

		if ( ( client->ps.pm_flags & PMF_INWORLD )
			 && ( client->ps.eFlags & EF_TURRET_ACTIVE ) ) {
			turret_think_client( &level.gentities[client->ps.viewlocked_entNum] );
		}

		if ( g_debugLocDamage.integer ) {
			if ( trap_DObjExists( ent ) ) {
				G_DObjCalcPose( ent );
				trap_XModelDebugBoxes( ent );
			}
		}
	}
}

/*
==============
G_PlayerEvent

The server keeps the shooter's gun kick in step with the client
==============
*/
void G_PlayerEvent( int clientNum, int event ) {
	gclient_t *client;
	vec3_t kickAVel;

	client = g_entities[clientNum].client;
	switch ( event ) {
	case EV_FIRE_WEAPON:
	case EV_FIRE_WEAPONB:
	case EV_FIRE_WEAPON_LASTSHOT:
	case EV_FIRE_WEAPON_MG42:
		BG_WeaponFireRecoil( &client->ps, client->vGunSpeed, kickAVel );
		break;
	}
}
