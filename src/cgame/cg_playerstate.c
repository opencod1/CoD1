// cg_playerstate.c -- this file acts on changes in a new playerState_t
// With normal play, this will be done after local prediction, but when
// following another player or playing back a demo, it will be checked
// when the snapshot transitions like all the other entities

#include <string.h>
#include <stdlib.h>

#include "cg_local.h"

// ps.eFlags bit the server toggles to start the client's event list over
#define EF_EVENTS_RESET             0x00000004

#define MAX_DAMAGE_INDICATORS       8


/*
==============
CG_CheckAmmo

If the ammo has gone low enough to generate the warning, play a sound
==============
*/
void CG_CheckAmmo( void ) {
	int i;
	int total;
	int weapons[MAX_WEAPONS / ( sizeof( int ) * 8 )];

	// see about how many seconds of ammo we have remaining
	memcpy( weapons, cg.snap->ps.weapons, sizeof( weapons ) );

	if ( !weapons[0] && !weapons[1] ) { // (SA) we start out with no weapons, so don't make a click on startup
		return;
	}

	total = 0;

	// weapon 0 is "none"
	for ( i = 1 ; i < BG_GetNumWeapons() ; i++ ) {
		if ( !( weapons[0] & ( 1 << i ) ) ) {
			continue;
		}

		total += cg.snap->ps.ammo[ BG_AmmoForWeapon( i ) ] * 1000;

		if ( total >= 5000 ) {
			cg.lowAmmoWarning = 0;
			return;
		}
	}

	if ( !cg.lowAmmoWarning ) {
		// play a sound on this transition
		CG_PlayClientSoundAliasByName( cgs.media.noAmmoSound );
	}

	if ( total == 0 ) {
		cg.lowAmmoWarning = 2;
	} else {
		cg.lowAmmoWarning = 1;
	}
}

/*
==============
CG_DamageFeedback
==============
*/
void CG_DamageFeedback( int yawByte, int pitchByte, int damage ) {
	float kick;
	vec3_t dir;
	vec3_t angles;
	float yaw, pitch;
	int i;
	int slot;

	// show the attacking player's head and name in corner
	cg.attackerTime = cg.time;

	kick = damage * cg_viewKickScale.value;

	if ( kick < 5 ) {
		kick = 5;
	} else if ( kick > cg_viewKickMax.value ) {
		kick = cg_viewKickMax.value;
	}

	// if yaw and pitch are both 255, make the damage always centered (falling, etc)
	if ( yawByte == 255 && pitchByte == 255 ) {
		cg.v_dmg_roll = 0;
		cg.v_dmg_pitch = -kick;
	} else {
		// positional
		pitch = pitchByte / 255.0f * 360;
		yaw = yawByte / 255.0f * 360;

		angles[PITCH] = pitch;
		angles[YAW] = yaw;
		angles[ROLL] = 0;

		AngleVectors( angles, dir, NULL, NULL );
		VectorNegate( dir, dir );

		cg.v_dmg_roll = DotProduct( dir, cg.refdef.viewaxis[1] ) * kick;
		cg.v_dmg_pitch = -( DotProduct( dir, cg.refdef.viewaxis[0] ) * kick );

		// replace the oldest direction indicator
		slot = 0;
		for ( i = 1 ; i < MAX_DAMAGE_INDICATORS ; i++ ) {
			if ( cg.viewDamage[i].time < cg.viewDamage[slot].time ) {
				slot = i;
			}
		}

		cg.viewDamage[slot].time = cg.snap->serverTime;
		cg.viewDamage[slot].duration = cg_hudDamageIconTime.integer;
		cg.viewDamage[slot].yaw = AngleNormalize360( ( rand() / 32768.0f - 0.5f ) * 20.0f + yaw );
	}

	cg.v_dmg_time = cg.time + DAMAGE_TIME;
	cg.damageTime = cg.snap->serverTime;
}

/*
================
CG_Respawn

A respawn happened this snapshot
================
*/
void CG_Respawn( void ) {
	// no step or landing offsets carried over
	cg.landTime = -1;
	cg.stepTime = -1;
	cg.vehicleViewReset = qtrue;
}

/*
==============
CG_CheckPlayerstateEvents
==============
*/
void CG_CheckPlayerstateEvents( playerState_t *ps, playerState_t *ops ) {
	int i;
	int event;
	int oldEventSequence;
	int oldEvents[MAX_EVENTS];
	centity_t   *cent;

	if ( ( ps->eFlags ^ ops->eFlags ) & EF_EVENTS_RESET ) {
		oldEventSequence = 0;
		memset( oldEvents, 0, sizeof( oldEvents ) );
	} else {
		oldEventSequence = ops->eventSequence;
		memcpy( oldEvents, ops->events, sizeof( oldEvents ) );
	}

	cent = &cg.predictedPlayerEntity;

	// go through the predictable events buffer
	for ( i = ps->eventSequence - MAX_EVENTS ; i != ps->eventSequence ; i++ ) {
		// if we have a new predictable event
		if ( i - oldEventSequence >= 0
			 // or the server told us to play another event instead of a predicted event we already issued
			 // or something the server told us changed our prediction causing a different event
			 || ( oldEventSequence - i < MAX_EVENTS && ps->events[i & ( MAX_EVENTS - 1 )] != oldEvents[i & ( MAX_EVENTS - 1 )] ) ) {
			event = ps->events[ i & ( MAX_EVENTS - 1 ) ];
			cent->currentState.eventParm = ps->eventParms[ i & ( MAX_EVENTS - 1 ) ];
			CG_EntityEvent( cent, event, qtrue );

			cg.eventSequence++;
		}
	}
}

/*
===============
CG_TransitionPlayerState
===============
*/
void CG_TransitionPlayerState( playerState_t *ps, playerState_t *ops ) {
	// damage events (player is getting wounded)
	if ( ps->damageEvent != ops->damageEvent && ps->damageCount ) {
		CG_DamageFeedback( ps->damageYaw, ps->damagePitch, ps->damageCount );
	}

	// check for going low on ammo
	CG_CheckAmmo();

	// run events
	CG_CheckPlayerstateEvents( ps, ops );
}
