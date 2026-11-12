// g_misc.cpp -- misc entities: turrets, spawners, lights and models

#include <float.h>

#include "g_local.h"

turretInfo_t g_turrets[MAX_TURRETS];

// the anim script a turret weapon file names, kept per weapon index
#define TURRET_ANIMSCRIPT( weapon ) ( &g_scr_data.weaponScripts[weapon].func )

// how far an AI gunner still is from the gun's tag_player; flags 0x20 is set
// once it has been measured, and the gunner is settled when it reaches zero
#define TURRET_ORIGIN_ERROR( turret )   ( ( turret )->originError )

/*
==============
misc_EntInfo

g_entinfo: box the entity and print its number, targetname, health and
classname over it, sized by the distance to the player.
==============
*/
static const float miscEntInfoTextScale = 0.75f;

void misc_EntInfo( gentity_t *self ) {
	gentity_t   *player;
	float scale;
	float dist;
	const char  *name;
	vec3_t origin;
	vec4_t color;
	vec3_t delta;

	VectorAdd( self->r.absmin, self->r.absmax, origin );
	VectorScale( origin, 0.5f, origin );

	scale = g_entinfo_scale.value;

	color[0] = 0.5f;
	color[1] = 0.5f;
	color[2] = 0.5f;
	color[3] = 1.0f;

	// without a player the text keeps the plain scale
	player = G_Find( NULL, FOFS( classname ), scr_const.player );
	if ( player ) {
		VectorSubtract( player->client->ps.origin, self->r.currentOrigin, delta );
		dist = sqrt( DotProduct( delta, delta ) );

		if ( g_entinfo_maxdist.value > 0 && dist > g_entinfo_maxdist.value ) {
			return;
		}

		scale = dist * scale / 384;
	}

	G_DebugBox( self->r.absmin, self->r.absmax, colorMagenta, 1, 0 );

	if ( self->targetname ) {
		name = SL_ConvertToString( self->targetname );
	} else {
		name = "<noname>";
	}

	trap_AddDebugString( origin, color, miscEntInfoTextScale * scale,
						 va( "%i : %s : %i : %s", self->s.number, name, self->health,
							 SL_ConvertToString( self->classname ) ) );
}

/*QUAKED info_camp (0 0.5 0) (-4 -4 -4) (4 4 4)
Used as a positional target for calculations in the utilities (spotlights, etc), but removed during gameplay.
*/
void SP_info_camp( gentity_t *self ) {
	G_SetOrigin( self, self->r.currentOrigin );
}

/*QUAKED info_null (0 0.5 0) (-4 -4 -4) (4 4 4)
Used as a positional target for calculations in the utilities (spotlights, etc), but removed during gameplay.
*/
void SP_info_null( gentity_t *self ) {
	G_FreeEntity( self );
}

/*QUAKED info_notnull (0 0.5 0) (-4 -4 -4) (4 4 4)
Used as a positional target for in-game calculation, like jumppad targets.
target_position does the same thing
*/
void SP_info_notnull( gentity_t *self ) {
	G_SetOrigin( self, self->r.currentOrigin );
}

/*QUAKED info_notnull_big (0 0.5 0) (-16 -16 -16) (16 16 16)
An info_notnull that is easier to see in the editor.
*/
void SP_info_notnull_big( gentity_t *self ) {
	G_SetOrigin( self, self->r.currentOrigin );
}

/*QUAKED light (0 1 0) (-8 -8 -8) (8 8 8) nonlinear angle negative_spot negative_point q3map_non-dynamic
Non-displayed light.
"light" overrides the default 300 intensity.
Nonlinear checkbox gives inverse square falloff instead of linear
Angle adds light:surface angle calculations (only valid for "Linear" lights) (wolf)
Lights pointed at a target will be spotlights.
"radius" overrides the default 64 unit radius of a spotlight at the target point.
"fade" falloff/radius adjustment value. multiply the run of the slope by "fade" (1.0f default) (only valid for "Linear" lights) (wolf)
"q3map_non-dynamic" specifies that this light should not contribute to the world's 'light grid' and therefore will not light dynamic models in the game.(wolf)
*/
void SP_light( gentity_t *self ) {
	G_FreeEntity( self );
}

/*
=================================================================================

TELEPORTERS

=================================================================================
*/
void TeleportPlayer( gentity_t *player, vec3_t origin, vec3_t angles ) {
	SetClientOrigin( player, origin );
	SetClientViewAngle( player, angles );
	trap_LinkEntity( player );
}

/*QUAKED sound_blend (1 0 0) (-8 -8 -8) (8 8 8)
Blends between two looping sound aliases; the script sets them.
*/
void SP_sound_blend( gentity_t *ent ) {
	ent->r.contents = 0;
	ent->s.pos.trType = TR_STATIONARY;
	ent->s.apos.trType = TR_STATIONARY;
	ent->s.eventParm = 0;
	ent->s.scale = 0;
	ent->s.leanf = 0;
	ent->s.eType = ET_SOUND_BLEND;
	ent->r.svFlags |= SVF_BROADCAST;
}

gentity_t *G_SpawnSoundBlend( void ) {
	gentity_t   *ent;

	ent = G_Spawn();
	Scr_SetString( &ent->classname, scr_const.sound_blend );
	SP_sound_blend( ent );

	return ent;
}

void G_SetSoundBlend( gentity_t *ent, int alias0, int alias1, float lerp ) {
	ent->s.eventParm = alias0;
	ent->s.scale = alias1;
	ent->s.leanf = lerp;
	trap_LinkEntity( ent );
}

/*QUAKED misc_model (1 0 0) (-16 -16 -16) (16 16 16)
Turned into a static brush model by the utilities; removed at load.
*/
void SP_misc_model( gentity_t *ent ) {
	G_FreeEntity( ent );
}

/*
==============
use_corona
	so level designers can toggle them on/off
==============
*/
void use_corona( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	if ( ent->r.linked ) {
		trap_UnlinkEntity( ent );
	} else {
		ent->active = 0;
		trap_LinkEntity( ent );
	}
}

/*QUAKED corona (0 1 0) (-4 -4 -4) (4 4 4) START_OFF
Use color picker to set color or key "color".  values are 0.0-1.0 for each color (rgb).
"scale" will designate a multiplier to the default size.  (so 2.0 is 2xdefault size, 0.5 is half)
*/
void SP_corona( gentity_t *ent ) {
	G_FreeEntity( ent );
}

/*
=================================================================================

TURRETS

=================================================================================
*/

void G_InitTurrets( void ) {
	int i;

	for ( i = 0; i < MAX_TURRETS; i++ ) {
		g_turrets[i].inuse = 0;
	}

	level.turrets = g_turrets;
}

/*
==============
Turret_FillWeaponParms

Fill in the fire parameters for a shot from the barrel.  A player fires along his
view, from his tag pushed out to the flash; anything else fires straight out
of tag_flash along the barrel.
==============
*/
qboolean Turret_FillWeaponParms( gentity_t *self, gentity_t *player,
										weaponParms *fireInfo ) {
	float flashMat[4][4];
	float playerMat[4][4];
	vec3_t dir;
	vec3_t angles;
	float dist;

	if ( !G_DObjGetWorldTagMatrix( self, "tag_flash", (float *)flashMat ) ) {
		Com_Printf( "Couldn't find %s on turret (entity %d, classname '%s').\n",
					"tag_flash", self->s.number, SL_ConvertToString( self->classname ) );
		return qfalse;
	}

	if ( player->client ) {
		if ( !G_DObjGetWorldTagMatrix( self, "tag_player", (float *)playerMat ) ) {
			Com_Printf( "Couldn't find %s on turret (entity %d, classname '%s').\n",
						"tag_player", self->s.number, SL_ConvertToString( self->classname ) );
			return qfalse;
		}

		AngleVectors( player->client->ps.viewangles, fireInfo->forward, fireInfo->right,
					  fireInfo->up );

		VectorCopy( fireInfo->forward, fireInfo->gunForward );

		VectorSubtract( flashMat[3], playerMat[3], dir );
		dist = VectorNormalize( dir );

		VectorMA( playerMat[3], dist, fireInfo->forward, fireInfo->muzzleTrace );
	} else {
		angles[1] = self->r.currentAngles[1] + self->s.angles2[1];
		angles[2] = self->r.currentAngles[2];
		angles[0] = self->r.currentAngles[0] + self->s.angles2[2] + self->s.angles2[0];

		AngleVectors( angles, fireInfo->forward, fireInfo->right, fireInfo->up );

		VectorCopy( flashMat[0], fireInfo->gunForward );
		VectorCopy( flashMat[3], fireInfo->muzzleTrace );
	}

	return qtrue;
}

/*
==============
Fire_Lead

aiFire: an AI gunner's shot, pulled onto or off its target by the turret's
accuracy.
==============
*/
static void Fire_Lead( gentity_t *self, gentity_t *activator, int damage, int aiFire ) {
	weaponParms fireInfo;
	turretInfo_t *turret;
	gentity_t   *attacker;
	vec3_t dir;
	vec3_t delta;

	attacker = activator;
	if ( attacker == &g_entities[ENTITYNUM_NONE] ) {
		attacker = &g_entities[ENTITYNUM_WORLD];
	}

	if ( !Turret_FillWeaponParms( self, attacker, &fireInfo ) ) {
		return;
	}

	fireInfo.weapInfo = BG_GetInfoForWeapon( self->s.weapon );

	if ( aiFire ) {
		turret = self->pTurretInfo;

		VectorSubtract( turret->targetPos, fireInfo.muzzleTrace, delta );
		if ( DotProduct( fireInfo.forward, delta ) <= 0 ) {
			turret->flags |= TURRET_TARGETBEHIND;
		} else {
			turret->flags &= ~TURRET_TARGETBEHIND;
		}

		if ( random() >= turret->accuracy ) {
			Actor_MissTarget( &fireInfo, turret->targetPos, dir );
			if ( DotProduct( dir, fireInfo.forward ) > 0.995f ) {
				VectorCopy( dir, fireInfo.forward );
			}
		} else {
			Actor_HitTarget( &fireInfo, turret->targetPos, dir );
			if ( DotProduct( dir, fireInfo.forward ) > 0.995f ) {
				VectorCopy( dir, fireInfo.forward );
			}
		}
	}

	if ( fireInfo.weapInfo->weaponType == WEAPTYPE_BULLET ) {
		Bullet_Fire( &fireInfo, self, attacker, 0, damage );
	} else {
		Weapon_RocketLauncher_Fire( self, &fireInfo, 0 );
	}

	G_AddEvent( self, EV_FIRE_WEAPON_MG42, 0 );
}

/*
==============
clamp_playerbehindgun

Keep the gunner standing behind the barrel as it turns.
==============
*/
static void clamp_playerbehindgun( gentity_t *player, gentity_t *turret ) {
	vec3_t angles;
	vec3_t forward;
	vec3_t origin;

	angles[0] = turret->r.currentAngles[0] + turret->s.angles2[0];
	angles[1] = turret->r.currentAngles[1] + turret->s.angles2[1];

	AngleVectors( angles, forward, NULL, NULL );

	origin[0] = turret->r.currentOrigin[0] - forward[0] * 34;
	origin[1] = turret->r.currentOrigin[1] - forward[1] * 34;
	origin[2] = player->r.currentOrigin[2];

	trap_UnlinkEntity( player );

	VectorCopy( origin, player->client->ps.origin );
	BG_PlayerStateToEntityState( &player->client->ps, &player->s, qtrue );
	VectorCopy( player->client->ps.origin, player->r.currentOrigin );

	trap_LinkEntity( player );
}

static void turret_clientaim( gentity_t *player, gentity_t *turret ) {
	turretInfo_t *t;
	vec3_t angles;
	float aim[2];
	float diff;
	qboolean clamped;
	int i;

	t = turret->pTurretInfo;

	player->client->ps.viewlocked = 1;
	player->client->ps.viewlocked_entNum = turret->s.number;
	player->client->ps.gunfx = 0;

	clamped = qfalse;

	for ( i = 0; i < 2; i++ ) {
		aim[i] = AngleSubtract( player->client->ps.viewangles[i], turret->r.currentAngles[i] );

		if ( aim[i] > t->arcmax[i] ) {
			clamped = qtrue;
			aim[i] = t->arcmax[i];
		} else if ( aim[i] < t->arcmin[i] ) {
			clamped = qtrue;
			aim[i] = t->arcmin[i];
		}

		diff = AngleSubtract( aim[i], turret->s.angles2[i] );
		if ( fabs( diff ) > 15.0 ) {
			clamped = qtrue;
			if ( diff > 0 ) {
				aim[i] = turret->s.angles2[i] + 15.0f;
			} else {
				aim[i] = turret->s.angles2[i] - 15.0f;
			}
		}
	}

	turret->s.angles2[0] = aim[0];
	turret->s.angles2[1] = aim[1];
	turret->s.angles2[2] = 0;

	if ( t->flags & TURRET_TELEPORT ) {
		t->flags &= ~TURRET_TELEPORT;
		turret->s.eFlags ^= EF_TELEPORT_BIT;
	}

	if ( clamped ) {
		angles[2] = 0;
		angles[0] = aim[0] + turret->r.currentAngles[0];
		angles[1] = aim[1] + turret->r.currentAngles[1];
		SetClientViewAngle( player, angles );
	}
}

static void turret_shoot_internal( gentity_t *self, gentity_t *attacker ) {
	self->pTurretInfo->fireSndDelay =
		3 * BG_GetInfoForWeapon( self->s.weapon )->fireTime;

	if ( attacker->client ) {
		Fire_Lead( self, attacker, self->damage, 0 );
		attacker->client->ps.viewlocked = 2;
	} else {
		Fire_Lead( self, attacker, self->damage, ( self->pTurretInfo->flags >> 6 ) & 1 );
	}
}

static void turret_track( gentity_t *player, gentity_t *turret ) {
	turretInfo_t *t;
	const weaponFileInfo_t *weapon;

	t = turret->pTurretInfo;

	turret_clientaim( player, turret );
	clamp_playerbehindgun( player, turret );

	weapon = BG_GetInfoForWeapon( turret->s.weapon );

	player->client->ps.viewlocked = 1;

	t->fireTime -= TURRET_FRAMETIME;
	if ( t->fireTime <= 0 ) {
		t->fireTime = 0;

		if ( player->client->buttons & BUTTON_ATTACK ) {
			t->fireTime = weapon->fireTime;
			turret_shoot_internal( turret, player );
		}
	}
}

static void turret_UpdateSound( gentity_t *self ) {
	turretInfo_t *turret;

	turret = self->pTurretInfo;

	self->s.loopSound = 0;

	if ( turret->fireSndDelay > 0 ) {
		self->s.loopSound = turret->fireSnd;

		turret->fireSndDelay -= TURRET_FRAMETIME;
		if ( turret->fireSndDelay <= 0 && turret->stopSnd ) {
			self->s.loopSound = 0;
			G_PlaySoundAlias( self, turret->stopSnd );
		}
	}
}

void G_ClientStopUsingTurret( gentity_t *self ) {
	gentity_t *player;
	turretInfo_t *turret;

	player = &g_entities[self->r.ownerNum];
	turret = self->pTurretInfo;

	turret->fireSndDelay = 0;
	self->s.loopSound = 0;

	if ( turret->prevStance != -1 ) {
		if ( turret->prevStance == 2 ) {
			G_AddEvent( player, EV_STANCE_FORCE_PRONE, 0 );
		} else if ( turret->prevStance == 1 ) {
			G_AddEvent( player, EV_STANCE_FORCE_CROUCH, 0 );
		} else {
			G_AddEvent( player, EV_STANCE_FORCE_STAND, 0 );
		}
		turret->prevStance = -1;
	}

	TeleportPlayer( player, turret->userOrigin, player->r.currentAngles );

	player->client->ps.eFlags &= ~EF_TURRET_ACTIVE;
	player->client->ps.viewlocked = 0;
	player->client->ps.viewlocked_entNum = ENTITYNUM_NONE;
	player->active = 0;
	player->client->ps.gunfx = 0;

	self->r.ownerNum = ENTITYNUM_NONE;
	self->active = 0;

	turret->flags &= ~TURRET_TELEPORT;

	Scr_NotifyNum( self->s.number, SCR_CLASS_ENTITY, scr_const.turretownerchange, 0 );
}

void turret_think_client( gentity_t *self ) {
	gentity_t *player;

	player = &g_entities[self->r.ownerNum];

	if ( player->active != 1 || player->health <= 0 ) {
		G_ClientStopUsingTurret( self );
		return;
	}

	turret_track( player, self );
	turret_UpdateSound( self );
}

/*
==============
turret_UpdateTargetAngles

Step the barrel towards targetAngles, no faster than the weapon's turn rates
(or 200 deg/sec when driven without them).  s.angles2[2] carries the pitch
that has not been applied yet, so that the pitch can be re-clamped against
pitchCap after the step.  Returns true once nothing had to be limited.
==============
*/
static qboolean turret_UpdateTargetAngles( gentity_t *ent, const float *targetAngles,
										   int useWeaponRates ) {
	turretInfo_t *turret;
	float savePitch;
	float maxStep[2];
	float target;
	float diff;
	float newPitch;
	qboolean atRest;
	int i;

	turret = ent->pTurretInfo;

	savePitch = ent->s.angles2[0];
	ent->s.angles2[0] = ent->s.angles2[0] + ent->s.angles2[2];

	atRest = qtrue;

	if ( useWeaponRates ) {
		maxStep[0] = BG_GetInfoForWeapon( ent->s.weapon )->vertTurnSpeed;
		maxStep[1] = BG_GetInfoForWeapon( ent->s.weapon )->horTurnSpeed;
	} else {
		maxStep[0] = 200.0f;
		maxStep[1] = 200.0f;
	}

	if ( ( turret->flags & 0x200 ) && ( turret->flags & 0x100 ) && maxStep[0] < 360.0f ) {
		maxStep[0] = 360.0f;
	}

	for ( i = 0; i < 2; i++ ) {
		maxStep[i] *= 0.05f;

		diff = AngleSubtract( targetAngles[i], ent->s.angles2[i] );
		if ( diff > maxStep[i] ) {
			diff = maxStep[i];
			atRest = qfalse;
		} else if ( diff < -maxStep[i] ) {
			diff = -maxStep[i];
			atRest = qfalse;
		}

		ent->s.angles2[i] += diff;
	}

	ent->s.angles2[2] = target = ent->s.angles2[0];

	if ( turret->flags & 0x200 ) {
		if ( !( turret->flags & 0x400 ) ) {
			if ( ent->s.angles2[0] > turret->pitchCap ) {
				target = turret->pitchCap;
			} else {
				turret->flags &= ~0x100;
			}
		} else {
			if ( ent->s.angles2[0] < turret->pitchCap ) {
				target = turret->pitchCap;
			} else {
				turret->flags &= ~0x100;
			}
		}
	}

	diff = AngleSubtract( target, savePitch );
	if ( diff > maxStep[0] ) {
		diff = maxStep[0];
		atRest = qfalse;
	} else if ( diff < -maxStep[0] ) {
		diff = -maxStep[0];
		atRest = qfalse;
	}

	newPitch = savePitch + diff;
	ent->s.angles2[0] = newPitch;
	ent->s.angles2[2] -= newPitch;

	return atRest;
}

static qboolean turret_IsFiringInternal( int state ) {
	return state != 0;
}

qboolean turret_IsFiring( gentity_t *ent ) {
	return turret_IsFiringInternal( ent->pTurretInfo->state );
}

static void turret_SetState( gentity_t *ent, int state ) {
	turretInfo_t *turret;

	turret = ent->pTurretInfo;

	if ( turret_IsFiring( ent ) != turret_IsFiringInternal( state ) ) {
		Scr_NotifyNum( ent->s.number, SCR_CLASS_ENTITY, scr_const.turretstatechange, 0 );
	}

	turret->state = state;
}

void turret_ClearTargetEnt( gentity_t *ent ) {
	turretInfo_t *turret;

	turret = ent->pTurretInfo;

	turret->target = NULL;
	turret->flags &= ~( TURRET_HASTARGET | TURRET_TARGETPOS );

	turret_SetState( ent, 0 );
}

qboolean turret_ReturnToDefaultPos( gentity_t *ent, int useWeaponRates ) {
	float targetAngles[2];

	if ( useWeaponRates ) {
		targetAngles[0] = 0;
	} else {
		targetAngles[0] = ent->pTurretInfo->dropPitch;
	}
	targetAngles[1] = 0;

	return turret_UpdateTargetAngles( ent, targetAngles, useWeaponRates );
}

void turret_shoot( gentity_t *self ) {
	turret_shoot_internal( self, &g_entities[self->r.ownerNum] );
}

/*
==============
turret_CanTargetPoint

Is vPoint inside the turret's arcs?  Hands back the muzzle and the
pitch/yaw it would take relative to the turret.
==============
*/
qboolean turret_CanTargetPoint( gentity_t *self, const vec3_t vPoint, vec3_t vSourceOut, vec3_t vLocalAnglesOut ) {
	turretInfo_t *turret;
	float flashMat[4][4];
	vec3_t dir;
	vec3_t angles;
	int i;

	if ( !G_DObjGetWorldTagMatrix( self, "tag_flash", flashMat[0] ) ) {
		return qfalse;
	}

	VectorSubtract( vPoint, flashMat[3], dir );

	turret = self->pTurretInfo;

	vectosignedangles( dir, angles );

	for ( i = 0; i < 2; i++ ) {
		vLocalAnglesOut[i] = AngleSubtract( angles[i], self->r.currentAngles[i] );

		if ( vLocalAnglesOut[i] > turret->arcmax[i] ) {
			return qfalse;
		}
		if ( vLocalAnglesOut[i] < turret->arcmin[i] ) {
			return qfalse;
		}
	}

	VectorCopy( flashMat[3], vSourceOut );
	return qtrue;
}

/*
==============
turret_CanTargetSentient

Like turret_CanTargetPoint for a sentient.  The yaw is taken to its eyes;
for the pitch the eyes and the feet are both tried, eyes first while the
gun is firing.  When the arc falls between the two the turret aims level.
==============
*/
qboolean turret_CanTargetSentient( gentity_t *self, sentient_t *sentient, vec3_t vTargetOut,
								   vec3_t vSourceOut, vec3_t vLocalAnglesOut ) {
	turretInfo_t *turret;
	float flashMat[4][4];
	vec3_t dir;
	vec3_t angles;
	float pitch;
	qboolean bAboveMax;

	Sentient_GetEyePosition( sentient, vTargetOut );

	if ( !G_DObjGetWorldTagMatrix( self, "tag_flash", flashMat[0] ) ) {
		return qfalse;
	}

	VectorSubtract( vTargetOut, flashMat[3], dir );

	turret = self->pTurretInfo;

	vectosignedangles( dir, angles );

	pitch = AngleSubtract( angles[1], self->r.currentAngles[1] );
	vLocalAnglesOut[1] = pitch;
	if ( pitch > turret->arcmax[1] || pitch < turret->arcmin[1] ) {
		return qfalse;
	}

	VectorCopy( flashMat[3], vSourceOut );

	if ( turret->state != 1 ) {
		VectorSubtract( sentient->ent->r.currentOrigin, flashMat[3], dir );
		dir[2] += 2.0f;
		pitch = AngleSubtract( vectosignedpitch( dir ), self->r.currentAngles[0] );
		vLocalAnglesOut[0] = pitch;
		if ( pitch > turret->arcmax[0] ) {
			bAboveMax = qtrue;
		} else if ( pitch < turret->arcmin[0] ) {
			bAboveMax = qfalse;
		} else {
			vTargetOut[0] = sentient->ent->r.currentOrigin[0];
			vTargetOut[1] = sentient->ent->r.currentOrigin[1];
			vTargetOut[2] = sentient->ent->r.currentOrigin[2] + 2.0f;
			return qtrue;
		}

		pitch = AngleSubtract( angles[0], self->r.currentAngles[0] );
		vLocalAnglesOut[0] = pitch;
		if ( pitch > turret->arcmax[0] ) {
			if ( bAboveMax ) {
				return qfalse;
			}
			// the arc is between the eyes and the feet
			vLocalAnglesOut[0] = 0;
			vTargetOut[2] = flashMat[3][2];
			return qtrue;
		} else if ( pitch < turret->arcmin[0] ) {
			if ( !bAboveMax ) {
				return qfalse;
			}
			vLocalAnglesOut[0] = 0;
			vTargetOut[2] = flashMat[3][2];
			return qtrue;
		} else {
			return qtrue;
		}
	} else {
		// firing: stay on the eyes if they are in the arc
		pitch = AngleSubtract( angles[0], self->r.currentAngles[0] );
		vLocalAnglesOut[0] = pitch;
		if ( pitch > turret->arcmax[0] ) {
			bAboveMax = qtrue;
		} else if ( pitch < turret->arcmin[0] ) {
			bAboveMax = qfalse;
		} else {
			return qtrue;
		}

		VectorSubtract( sentient->ent->r.currentOrigin, flashMat[3], dir );
		dir[2] += 2.0f;
		pitch = AngleSubtract( vectosignedpitch( dir ), self->r.currentAngles[0] );
		vLocalAnglesOut[0] = pitch;
		if ( pitch > turret->arcmax[0] ) {
			if ( bAboveMax ) {
				return qfalse;
			}
			// the arc is between the eyes and the feet
			vLocalAnglesOut[0] = 0;
			vTargetOut[2] = flashMat[3][2];
			return qtrue;
		} else if ( pitch < turret->arcmin[0] ) {
			if ( !bAboveMax ) {
				return qfalse;
			}
			vLocalAnglesOut[0] = 0;
			vTargetOut[2] = flashMat[3][2];
			return qtrue;
		} else {
			vTargetOut[0] = sentient->ent->r.currentOrigin[0];
			vTargetOut[1] = sentient->ent->r.currentOrigin[1];
			vTargetOut[2] = sentient->ent->r.currentOrigin[2] + 2.0f;
			return qtrue;
		}
	}
}

/*
==============
turret_aimat_vector_internal

Step the fire state toward firing at target: start aiming (2) once the
barrel is near it or has had a moment, and fire (1) once it is inside a
fifth of a frame's turn.
==============
*/
static void turret_aimat_vector_internal( gentity_t *self, const vec3_t target, qboolean bCanFire,
										  const float *localAngles ) {
	turretInfo_t *turret;
	weaponFileInfo_t *weapInfo;

	turret = self->pTurretInfo;

	if ( bCanFire ) {
		switch ( turret->state ) {
		case 0:
			if ( level.time < turret->targetTime + 250 ) {
				if ( fabs( AngleSubtract( self->s.angles2[0] + self->s.angles2[2], localAngles[0] ) ) >= 5.0 ) {
					break;
				}
				if ( fabs( AngleSubtract( self->s.angles2[1], localAngles[1] ) ) >= 5.0 ) {
					break;
				}
			}
			turret_SetState( self, 2 );
		// fall through
		case 2:
			weapInfo = BG_GetInfoForWeapon( self->s.weapon );
			if ( fabs( AngleSubtract( self->s.angles2[0] + self->s.angles2[2], localAngles[0] ) )
				 < weapInfo->vertTurnSpeed * 0.2f
				 && fabs( AngleSubtract( self->s.angles2[1], localAngles[1] ) ) < weapInfo->horTurnSpeed * 0.2f ) {
				turret_SetState( self, 1 );
			}
			break;
		}
	} else {
		turret_SetState( self, 0 );
	}

	turret->flags |= TURRET_TARGETPOS;
	VectorCopy( target, turret->targetPos );
}

static qboolean turret_aimat_vector( gentity_t *self, const vec3_t target, qboolean bCanFire, float *localAngles ) {
	vec3_t vSource;

	if ( !turret_CanTargetPoint( self, target, vSource, localAngles ) ) {
		self->pTurretInfo->flags &= ~TURRET_TARGETPOS;
		return qfalse;
	}

	turret_aimat_vector_internal( self, target, bCanFire, localAngles );
	return qtrue;
}

void turret_SetTargetEnt( gentity_t *self, gentity_t *ent ) {
	turretInfo_t *turret;

	turret = self->pTurretInfo;

	if ( turret->target == ent ) {
		return;
	}

	turret->target = ent;
	turret->targetTime = level.time;
	turret->flags &= ~TURRET_HASTARGET;
}

/*
==============
turret_aimat_Sentient_Internal

For missTime msec after a new target is picked the gun walks its fire in
from a point off to the side of it.
==============
*/
static qboolean turret_aimat_Sentient_Internal( gentity_t *self, sentient_t *sentient, qboolean bCanFire,
												int missTime, float *localAngles ) {
	turretInfo_t *turret;
	float aimMat[4][4];
	vec3_t vTarget;
	vec3_t vMiss;
	float vSide[2];

	turret_SetTargetEnt( self, sentient->ent );

	if ( !turret_CanTargetSentient( self, sentient, vTarget, vMiss, localAngles ) ) {
		return qfalse;
	}

	turret = self->pTurretInfo;

	if ( missTime && level.time < turret->targetTime + missTime ) {
		if ( !( turret->flags & TURRET_HASTARGET ) ) {
			turret->flags |= TURRET_HASTARGET;

			if ( !G_DObjGetWorldTagMatrix( self, "tag_aim", aimMat[0] ) ) {
				return qfalse;
			}

			// pick the side of the target the barrel is already on
			vSide[0] = vTarget[1] - aimMat[3][1];
			vSide[1] = aimMat[3][0] - vTarget[0];
			VectorNormalize2D( vSide );
			vSide[0] *= 32.0f;
			vSide[1] *= 32.0f;

			if ( vSide[0] * aimMat[0][0] + vSide[1] * aimMat[0][1] >= 0 ) {
				vMiss[0] = vTarget[0] + vSide[0];
				vMiss[1] = vTarget[1] + vSide[1];
			} else {
				vMiss[0] = vTarget[0] - vSide[0];
				vMiss[1] = vTarget[1] - vSide[1];
			}

			vMiss[2] = sentient->ent->r.currentOrigin[2];
			if ( turret_aimat_vector( self, vMiss, bCanFire, localAngles ) ) {
				VectorCopy( vMiss, turret->missPos );
				return qtrue;
			}

			vMiss[2] = vTarget[2];
			if ( turret_aimat_vector( self, vMiss, bCanFire, localAngles ) ) {
				VectorCopy( vMiss, turret->missPos );
				return qtrue;
			}

			VectorCopy( vTarget, turret->missPos );
		} else if ( turret_aimat_vector( self, turret->missPos, bCanFire, localAngles ) ) {
			return qtrue;
		}
	}

	turret_aimat_vector_internal( self, vTarget, bCanFire, localAngles );
	return qtrue;
}

/*
==============
turret_aimat_Sentient

Aim at a sentient.  When the barrel is short of the pitch, angles2[2]
bends just the flash bone toward it, as far as eyes or feet need.
==============
*/
static qboolean turret_aimat_Sentient( gentity_t *self, sentient_t *sentient, qboolean bCanFire, int missTime ) {
	float flashMat[4][4];
	float localAngles[2];
	vec3_t vEyePos;
	vec3_t dir;
	float minPitch;
	float maxPitch;
	float temp;

	if ( !turret_aimat_Sentient_Internal( self, sentient, bCanFire, missTime, localAngles ) ) {
		return qfalse;
	}

	turret_UpdateTargetAngles( self, localAngles, qtrue );

	if ( self->s.angles2[2] == 0 ) {
		return qtrue;
	}

	Sentient_GetEyePosition( sentient, vEyePos );

	if ( !G_DObjGetWorldTagMatrix( self, "tag_flash", flashMat[0] ) ) {
		return qfalse;
	}

	VectorSubtract( vEyePos, flashMat[3], dir );
	minPitch = vectosignedpitch( dir );

	VectorSubtract( sentient->ent->r.currentOrigin, flashMat[3], dir );
	dir[2] += 2.0f;
	maxPitch = vectosignedpitch( dir );

	if ( minPitch > maxPitch ) {
		temp = maxPitch;
		maxPitch = minPitch;
		minPitch = temp;
	}

	if ( self->s.angles2[0] >= minPitch ) {
		if ( self->s.angles2[0] <= maxPitch ) {
			self->s.angles2[2] = 0;
		} else if ( maxPitch - self->s.angles2[0] > self->s.angles2[2] ) {
			self->s.angles2[2] = maxPitch - self->s.angles2[0];
		}
	} else if ( minPitch - self->s.angles2[0] < self->s.angles2[2] ) {
		self->s.angles2[2] = minPitch - self->s.angles2[0];
	}

	return qtrue;
}

static qboolean turret_aimat_Ent( gentity_t *self, gentity_t *ent, qboolean bCanFire ) {
	float localAngles[2];

	turret_SetTargetEnt( self, ent );

	if ( turret_aimat_vector( self, ent->r.currentOrigin, bCanFire, localAngles ) ) {
		turret_UpdateTargetAngles( self, localAngles, qtrue );
		return qtrue;
	}

	return qfalse;
}

/*
==============
turret_isTargetVisable

In range, in the arcs and with a clear line from the muzzle.
==============
*/
static qboolean turret_isTargetVisable( gentity_t *self, gentity_t *target, float *distSqrdOut ) {
	turretInfo_t *turret;
	vec3_t vTarget;
	vec3_t vSource;
	vec3_t localAngles;
	float distSqrd;
	int hit;

	turret = self->pTurretInfo;

	if ( target->client && G_IsPlayerDrivingVehicle( target ) ) {
		return qfalse;
	}

	distSqrd = VectorDistanceSquared( self->r.currentOrigin, target->r.currentOrigin );
	if ( distSqrd >= turret->maxRangeSquared ) {
		return qfalse;
	}

	if ( target->sentient ) {
		if ( !turret_CanTargetSentient( self, target->sentient, vTarget, vSource, localAngles ) ) {
			return qfalse;
		}
		Sentient_GetEyePosition( target->sentient, vTarget );
	} else {
		if ( !turret_CanTargetPoint( self, target->r.currentOrigin, vSource, localAngles ) ) {
			return qfalse;
		}
		VectorCopy( target->r.currentOrigin, vTarget );
	}

	hit = 0;
	trap_SightTrace( &hit, vSource, vec3_origin, vec3_origin, vTarget, self->s.number, target->s.number, 0x801003 );
	if ( hit ) {
		return qfalse;
	}

	if ( distSqrdOut ) {
		*distSqrdOut = distSqrd;
	}
	return qtrue;
}

/*
==============
turret_findBestTarget

Looks at one enemy sentient a frame, round robin, and takes it over the
current target if it is visible and nearer.
==============
*/
static sentient_t *turret_findBestTarget( gentity_t *self ) {
	turretInfo_t *turret;
	sentient_t *best;
	sentient_t *sentient;
	float distSqrd;
	int iTeamFlags;

	turret = self->pTurretInfo;
	best = NULL;

	if ( ( turret->flags & TURRET_TARGETPOS ) && turret->target && turret->target->sentient ) {
		if ( level.time <= turret->targetTime + 4000 ) {
			return turret->target->sentient;
		}

		best = turret->target->sentient;
		if ( best->bIgnoreMe || !turret_isTargetVisable( self, best->ent, &distSqrd ) ) {
			best = NULL;
		}
	}

	iTeamFlags = 1 << Sentient_EnemyTeam( turret->eTeam );

	if ( turret->lastSentient > -1 ) {
		sentient = Sentient_NextSentient( &level.sentients[turret->lastSentient], iTeamFlags );
	} else {
		sentient = Sentient_FirstSentient( iTeamFlags );
	}

	if ( sentient ) {
		turret->lastSentient = sentient - level.sentients;

		if ( sentient->bIgnoreMe ) {
			return best;
		}
		if ( !turret_isTargetVisable( self, sentient->ent, &distSqrd ) ) {
			return best;
		}
		if ( !best ) {
			return sentient;
		}
		if ( VectorDistanceSquared( self->r.currentOrigin, best->ent->r.currentOrigin ) > distSqrd ) {
			return sentient;
		}
		return best;
	}

	turret->lastSentient = -1;
	return best;
}

/*
==============
turret_think_auto_nonai

An automatic turret with nobody on it.
==============
*/
void turret_think_auto_nonai( gentity_t *self ) {
	turretInfo_t *turret;
	sentient_t *target;
	gentity_t *manualTarget;
	float targetAngles[2];

	turret = self->pTurretInfo;

	target = turret_findBestTarget( self );
	manualTarget = turret->manualTarget;

	if ( target ) {
		if ( turret_aimat_Sentient( self, target, qtrue, turret->convergenceTime ) ) {
			return;
		}
		if ( manualTarget == target->ent ) {
			manualTarget = NULL;    // just failed on it
		}
	}

	if ( manualTarget && turret_isTargetVisable( self, manualTarget, NULL ) ) {
		if ( manualTarget->sentient ) {
			if ( turret_aimat_Sentient( self, manualTarget->sentient, qtrue, turret->convergenceTime ) ) {
				return;
			}
		} else if ( turret_aimat_Ent( self, manualTarget, qtrue ) ) {
			return;
		}
	}

	turret_ClearTargetEnt( self );

	targetAngles[0] = 0;
	targetAngles[1] = 0;
	turret_UpdateTargetAngles( self, targetAngles, qtrue );
}

/*
==============
TURRET_GUNNER_CAN_SEE

The gunner has a fresh fix on the sentient and a clear line to its eyes.
Uses the caller's vEyePos, vTargetPos and hit.
==============
*/
#define TURRET_GUNNER_CAN_SEE( gunner, target, targetInfo ) \
	( level.time - ( targetInfo )->iLastKnownPosTime < 5000 \
	  && VectorDistanceSquared2D( ( target )->ent->r.currentOrigin, ( targetInfo )->vLastKnownPos ) < 4096 \
	  && ( Sentient_GetEyePosition( ( gunner )->sentient, vEyePos ), \
		   Sentient_GetEyePosition( ( target ), vTargetPos ), \
		   hit = 0, \
		   trap_SightTrace( &hit, vEyePos, vec3_origin, vec3_origin, vTargetPos, ( gunner )->ent->s.number, \
							( target )->ent->s.number, 0x801003 ), \
		   !hit ) )

/*
==============
turret_think_auto

An automatic turret with an AI gunner: the gunner's enemy, else the
turret's own target's last known position, else the script target.
Returns qfalse when the gunner should get off the gun.
==============
*/
qboolean turret_think_auto( gentity_t *self, actor_t *actor ) {
	turretInfo_t *turret;
	sentient_t *enemy;
	sentient_t *targetSentient;
	sentient_info_t *pInfo;
	sentient_info_t *targetInfo;
	gentity_t *manualTarget;
	qboolean bSettled;
	qboolean bInFront;
	vec3_t vDelta;
	vec3_t vForward;
	vec3_t vEyePos;
	vec3_t vTargetPos;
	int hit;
	float localAngles[2];
	float distSqrd;

	turret = self->pTurretInfo;

	if ( !( turret->flags & 0x20 ) || TURRET_ORIGIN_ERROR( turret )[0] || TURRET_ORIGIN_ERROR( turret )[1]
		 || TURRET_ORIGIN_ERROR( turret )[2] ) {
		turret_ReturnToDefaultPos( self, 0 );
		return qtrue;
	}

	enemy = actor->sentient->pEnemy;
	if ( ( turret->flags & 0x10 ) && turret->targetSentient ) {
		enemy = turret->targetSentient;
	}

	manualTarget = turret->manualTarget;
	bSettled = level.time - actor->iStateTime >= 1000;

	if ( !enemy ) {
		pInfo = NULL;
		if ( turret->targetSentient
			 && actor->sentientInfo[turret->targetSentient - level.sentients].iUnattackableTime <= level.time ) {
			turret->targetSentient = NULL;
		}
		Actor_CanAttackAll( actor );
	} else {
		pInfo = &actor->sentientInfo[enemy - level.sentients];
		pInfo->iUnattackableTime = level.time + 2000;

		VectorSubtract( enemy->ent->r.currentOrigin, self->r.currentOrigin, vDelta );
		distSqrd = DotProduct( vDelta, vDelta );

		if ( enemy->bIgnoreMe || !( distSqrd < turret->maxRangeSquared ) ) {
			pInfo = NULL;
		} else {
			if ( pInfo->VisCache.bVisible && turret_aimat_Sentient( self, enemy, qtrue, turret->convergenceTime ) ) {
				turret->flags &= ~0x10;
				pInfo->iUnattackableTime = 0;
				return qtrue;
			}

			if ( bSettled ) {

				AngleVectors( self->r.currentAngles, vForward, NULL, NULL );
				if ( DotProduct( vForward, vDelta ) >= 0 ) {
					bInFront = qtrue;
				} else {
					bInFront = qfalse;
				}

				targetSentient = turret->targetSentient;
				if ( ( !targetSentient || ( targetSentient != enemy
											&& actor->sentientInfo[targetSentient - level.sentients].iUnattackableTime <= level.time ) )
					 && ( pInfo->VisCache.bVisible || !bInFront )
					 && TURRET_GUNNER_CAN_SEE( actor, enemy, pInfo ) ) {
					turret->targetSentient = enemy;
					if ( distSqrd < 65536 ) {
						pInfo->iUnattackableTime = 0;
					}
				} else if ( turret->targetSentient ) {
					targetInfo = &actor->sentientInfo[turret->targetSentient - level.sentients];
					if ( level.time - targetInfo->iLastKnownPosTime < 5000 ) {
						if ( VectorDistanceSquared2D( turret->targetSentient->ent->r.currentOrigin, targetInfo->vLastKnownPos ) < 4096 ) {
							Sentient_GetEyePosition( actor->sentient, vEyePos );
							Sentient_GetEyePosition( turret->targetSentient, vTargetPos );
							hit = 0;
							trap_SightTrace( &hit, vEyePos, vec3_origin, vec3_origin, vTargetPos, actor->ent->s.number,
											 turret->targetSentient->ent->s.number, 0x801003 );
							if ( hit ) {
								turret->targetSentient = NULL;
							} else if ( turret->targetSentient == enemy ) {
								// the gunner sees it but the gun can't bear on it
								if ( !( turret->flags & 0x10 ) && bInFront ) {
									if ( !turret_ReturnToDefaultPos( self, qtrue ) ) {
										if ( distSqrd < 65536 ) {
											pInfo->iUnattackableTime = 0;
										}
										return qtrue;
									}
								}

								pInfo->iUnattackableTime = 0;
								return qfalse;
							}
						} else {
							turret->targetSentient = NULL;
						}
					} else {
						turret->targetSentient = NULL;
					}
				}
			}
		}

		if ( manualTarget == enemy->ent ) {
			manualTarget = NULL;
		}
	}

	// keep on where the current target was last seen
	if ( turret->target && turret->target->sentient ) {
		targetSentient = turret->target->sentient;
		pInfo = &actor->sentientInfo[targetSentient - level.sentients];

		if ( !targetSentient->bIgnoreMe && level.time - pInfo->iLastKnownPosTime < 5000 ) {
			// aim a little above the last known position
			vTargetPos[0] = pInfo->vLastKnownPos[0];
			vTargetPos[1] = pInfo->vLastKnownPos[1];
			if ( turret->flags & TURRET_TARGETPOS ) {
				vTargetPos[2] = turret->targetPos[2];
			} else {
				vTargetPos[2] = pInfo->vLastKnownPos[2] + 32.0f;
			}

			if ( turret_aimat_vector( self, vTargetPos, qtrue, localAngles ) ) {
				turret_UpdateTargetAngles( self, localAngles, qtrue );
				pInfo->iUnattackableTime = 0;
				if ( turret->targetSentient == targetSentient ) {
					turret->targetSentient = NULL;
				}
				return qtrue;
			}
		} else {
			pInfo->iLastKnownPosTime = 0;
		}
	} else if ( pInfo ) {
		pInfo->iLastKnownPosTime = 0;
	}

	if ( manualTarget
		 && VectorDistanceSquared( manualTarget->r.currentOrigin, self->r.currentOrigin ) < turret->maxRangeSquared ) {
		if ( !manualTarget->sentient ) {
			if ( Actor_CanSeePointEx( actor, manualTarget->r.currentOrigin, actor->fovDot, actor->fMaxSightDistSqrd, 0x7ff )
				 && turret_aimat_Ent( self, manualTarget, qtrue ) ) {
				return qtrue;
			}
		} else if ( actor->sentientInfo[manualTarget->sentient - level.sentients].VisCache.bVisible
					&& turret_aimat_Sentient( self, manualTarget->sentient, qtrue, turret->convergenceTime ) ) {
			return qtrue;
		}
	}

	if ( !pInfo || !pInfo->VisCache.bVisible ) {
		turret_ClearTargetEnt( self );
	}

	turret_ReturnToDefaultPos( self, qtrue );
	return qtrue;
}

/*
==============
turret_think_manual

A manual turret: fires only at the script's target.  An AI gunner switches
it to automatic while its enemy is close.
==============
*/
qboolean turret_think_manual( gentity_t *self, actor_t *actor ) {
	turretInfo_t *turret;
	sentient_t *enemy;
	gentity_t *target;
	qboolean bCanFire;
	float targetAngles[2];

	turret = self->pTurretInfo;

	if ( actor ) {
		if ( !( turret->flags & 0x20 ) || TURRET_ORIGIN_ERROR( turret )[0] || TURRET_ORIGIN_ERROR( turret )[1]
			 || TURRET_ORIGIN_ERROR( turret )[2] ) {
			turret_ReturnToDefaultPos( self, 0 );
			return qtrue;
		}

		if ( turret->targetSentient ) {
			return turret_think_auto( self, actor );
		}

		enemy = actor->sentient->pEnemy;
		if ( enemy
			 && VectorDistanceSquared( enemy->ent->r.currentOrigin, self->r.currentOrigin ) < turret->maxRangeSquared
			 && VectorDistanceSquared( enemy->ent->r.currentOrigin, actor->ent->r.currentOrigin ) < 65536 ) {
			return turret_think_auto( self, actor );
		}

		turret->flags &= ~0x10;
		if ( !enemy ) {
			Actor_CanAttackAll( actor );
		} else {
			actor->sentientInfo[enemy - level.sentients].iUnattackableTime = level.time + 2000;
		}
	}

	bCanFire = ( turret->flags & TURRET_FIRING ) != 0;
	target = turret->manualTarget;

	if ( target ) {
		if ( VectorDistanceSquared( self->r.currentOrigin, target->r.currentOrigin ) < turret->maxRangeSquared ) {
			if ( !target->sentient ) {
				turret_aimat_Ent( self, target, bCanFire );
				return qtrue;
			}
			if ( turret_aimat_Sentient( self, target->sentient, bCanFire, 0 ) ) {
				return qtrue;
			}
		}
	}

	if ( actor && target ) {
		targetAngles[0] = 0;
		targetAngles[1] = 0;
		turret_UpdateTargetAngles( self, targetAngles, qtrue );
		return qtrue;
	}

	turret_ClearTargetEnt( self );
	return qtrue;
}

void turret_think( gentity_t *self ) {
	turretInfo_t *turret;
	gentity_t *owner;
	actor_t *actor;

	turret = self->pTurretInfo;

	self->nextthink = level.time + TURRET_FRAMETIME;

	if ( self->tagInfo ) {
		G_GeneralLink( self );
	}

	owner = &g_entities[self->r.ownerNum];
	if ( owner->client ) {
		return;         // a gunner is driving it from ClientEndFrame instead
	}

	turret_UpdateSound( self );

	if ( ( turret->flags & TURRET_AUTO ) && !( turret->flags & TURRET_AI ) ) {
		turret_think_auto_nonai( self );
		return;
	}

	actor = owner->actor;
	if ( actor ) {
		if ( actor->eState[0] != AIS_TURRET ) {
			actor = NULL;
		} else if ( turret->flags & TURRET_AUTO ) {
			if ( !turret_think_auto( self, actor ) ) {
				Actor_StopUseTurret( actor );
			}
			return;
		}
	}

	if ( !actor && ( turret->flags & TURRET_AI ) ) {
		turret_ReturnToDefaultPos( self, 0 );
		return;
	}

	if ( !turret_think_manual( self, actor ) && actor ) {
		Actor_StopUseTurret( actor );
	}
}

/*
==============
turret_think_init

Find how far the barrel can drop before the stock hits something, and keep
that as the rest pitch.  Sweeps down in 3 degree steps from level, tracing
tag_aim to where tag_butt would end up at each one.
==============
*/
void turret_think_init( gentity_t *self ) {
	turretInfo_t *turret;
	vec3_t entMat[4];
	const float *aimMat;
	const float *buttMat;
	vec3_t angles;
	vec3_t axis[3];
	vec3_t delta, offset, start, end;
	trace_t trace;
	int aimBone, buttBone;
	int i;

	turret = self->pTurretInfo;

	self->think = THINK_TURRET;
	self->nextthink = level.time + TURRET_FRAMETIME;

	aimBone = trap_DObjGetBoneIndex( self, "tag_aim" );
	if ( aimBone < 0 ) {
		return;
	}
	aimMat = G_DObjGetLocalBoneIndexMatrix( self, aimBone );
	if ( !aimMat ) {
		return;
	}

	buttBone = trap_DObjGetBoneIndex( self, "tag_butt" );
	if ( buttBone < 0 ) {
		return;
	}
	buttMat = G_DObjGetLocalBoneIndexMatrix( self, buttBone );
	if ( !buttMat ) {
		return;
	}

	AnglesToAxis( self->r.currentAngles, entMat );
	VectorCopy( self->r.currentOrigin, entMat[3] );

	// the bone matrices are 4x4; the translation is the fourth row
	VectorSubtract( buttMat + 12, aimMat + 12, delta );

	MatrixTransformVector43( aimMat + 12, (const float *)entMat, start );

	for ( i = 0; i <= 30; i++ ) {
		angles[0] = i * -3.0f;
		angles[1] = 0;
		angles[2] = 0;

		AnglesToAxis( angles, axis );
		MatrixTransformVector( delta, (float *)axis, offset );

		VectorAdd( offset, aimMat + 12, offset );

		MatrixTransformVector43( offset, (const float *)entMat, end );

		trap_LocationalTrace( &trace, start, end, self->s.number, MASK_SOLID, bulletPriorityMap );
		if ( trace.fraction < 1.0f ) {
			turret->dropPitch = angles[0];
			return;
		}
	}
}

/*
==============
turret_canuse_auto

Whether an actor should stay on an automatic turret: no if its enemy is
near, freshly placed and out of the gun's reach, unless the enemy is behind
the gun and hidden from the muzzle.
==============
*/
static qboolean turret_canuse_auto( gentity_t *self, actor_t *actor ) {
	sentient_t *enemy;
	sentient_info_t *pInfo;
	float tagMat[4][4];
	vec3_t vDelta;
	vec3_t vEyePos;
	vec3_t vLocalAngles;
	vec3_t vForward;
	vec3_t vTarget;
	vec3_t vMuzzle;
	float vDir[2];
	int hit;

	enemy = actor->sentient->pEnemy;
	if ( !enemy ) {
		return qtrue;
	}

	pInfo = &actor->sentientInfo[enemy - level.sentients];
	if ( level.time - pInfo->iLastKnownPosTime >= 5000 ) {
		return qtrue;
	}

	VectorSubtract( enemy->ent->r.currentOrigin, self->r.currentOrigin, vDelta );
	if ( DotProduct( vDelta, vDelta ) >= self->pTurretInfo->maxRangeSquared ) {
		return qtrue;
	}
	if ( VectorDistanceSquared2D( enemy->ent->r.currentOrigin, pInfo->vLastKnownPos ) >= 4096 ) {
		return qtrue;
	}

	if ( pInfo->VisCache.bVisible ) {
		Sentient_GetEyePosition( enemy, vTarget );
		if ( turret_CanTargetSentient( self, enemy, vTarget, vMuzzle, vLocalAngles ) ) {
			return qtrue;
		}
	} else {
		AngleVectors( self->r.currentAngles, vForward, NULL, NULL );
		if ( DotProduct( vForward, vDelta ) >= 0 ) {
			return qtrue;
		}
	}

	if ( !G_DObjGetWorldTagMatrix( self, "tag_weapon", tagMat[0] ) ) {
		return qfalse;
	}
	vMuzzle[0] = tagMat[3][0];
	vMuzzle[1] = tagMat[3][1];

	if ( !G_DObjGetWorldTagMatrix( self, "tag_aim", tagMat[0] ) ) {
		return qfalse;
	}

	// a little out past the weapon, away from the pivot
	vDir[0] = vMuzzle[0] - tagMat[3][0];
	vDir[1] = vMuzzle[1] - tagMat[3][1];
	vMuzzle[2] = tagMat[3][2];
	VectorNormalize2D( vDir );
	vMuzzle[0] += vDir[0] * 30.0f;
	vMuzzle[1] += vDir[1] * 30.0f;

	Sentient_GetEyePosition( enemy, vEyePos );

	hit = 0;
	trap_SightTrace( &hit, vMuzzle, vec3_origin, vec3_origin, vEyePos, actor->ent->s.number, enemy->ent->s.number,
					 0x801003 );
	return hit != 0;
}

static qboolean turret_canuse_manual( gentity_t *self, actor_t *actor ) {
	sentient_t *enemy;

	// an enemy close to the gunner makes it an automatic turret
	enemy = actor->sentient->pEnemy;
	if ( !enemy ) {
		return qtrue;
	}
	if ( VectorDistanceSquared( enemy->ent->r.currentOrigin, actor->ent->r.currentOrigin ) >= 65536 ) {
		return qtrue;
	}

	return turret_canuse_auto( self, actor );
}

/*
==============
turret_canuse

Can the actor take (or keep) this turret?
==============
*/
qboolean turret_canuse( actor_t *actor, gentity_t *self ) {
	if ( actor->pTurret && &g_entities[actor->pTurret->r.ownerNum] == actor->ent ) {
		return qtrue;
	}

	if ( self->active ) {
		return qfalse;
	}

	if ( self->pTurretInfo->flags & TURRET_AUTO ) {
		return turret_canuse_auto( self, actor );
	}
	return turret_canuse_manual( self, actor );
}

/*
==============
turret_controller

DObj bone controller: aim the barrel bones by s.angles2.  tag_aim and
tag_aim_animated take the pitch/yaw pair; the flash bone takes the pitch that
turret_UpdateTargetAngles has not applied yet.
==============
*/
void turret_controller( gentity_t *self, int *partBits ) {
	vec3_t angles;

	angles[1] = self->s.angles2[1];
	angles[0] = self->s.angles2[0];
	angles[2] = 0;

	G_DObjSetControlTagAngles( self, partBits, "tag_aim", angles );
	G_DObjSetControlTagAngles( self, partBits, "tag_aim_animated", angles );

	angles[0] = self->s.angles2[2];
	angles[1] = 0;

	G_DObjSetControlTagAngles( self, partBits, "tag_flash", angles );
}

/*
==============
SP_turret_XAnimPrecache

Load the anim script the turret's weapon file names, for the AI gunner.
==============
*/
void SP_turret_XAnimPrecache( const char *classname ) {
	char        *weaponName;
	int weapon;
	const weaponFileInfo_t *weapInfo;

	G_SpawnString( "weaponinfo", "", &weaponName );

	weapon = BG_GetWeaponIndexForName( weaponName );
	if ( !weapon ) {
		Com_Error( ERR_DROP, "\x15" "could not find weapon info '%s' for %s", weaponName, classname );
	}

	weapInfo = BG_GetInfoForWeapon( weapon );
	if ( weapInfo->weaponClass != WEAPCLASS_TURRET ) {
		Com_Error( ERR_DROP, "\x15" "weapClass in weapon info '%s' for %s must be 'turret'",
				   weaponName, classname );
	}

	if ( *weapInfo->script ) {
		GScr_LoadSingleAnimScript( (scr_animscript_t *)TURRET_ANIMSCRIPT( weapon ), weapInfo->script );
	} else {
		TURRET_ANIMSCRIPT( weapon )[0] = 0;
		*(unsigned short *)&TURRET_ANIMSCRIPT( weapon )[1] = 0;
	}
}

/*
==============
turret_behind

Returns qtrue if the player is behind the gun, within its yaw arc.
==============
*/
static qboolean turret_behind( gentity_t *player, gentity_t *turret ) {
	turretInfo_t *t;
	float yaw;
	float halfArc;
	float angle;
	vec3_t dir;
	vec3_t delta;

	t = turret->pTurretInfo;

	yaw = turret->r.currentAngles[1] + t->arcmin[1];
	halfArc = ( PM_FloatAbs( t->arcmin[1] ) + PM_FloatAbs( t->arcmax[1] ) ) * 0.5f;
	YawVectors( AngleNormalize180( yaw + halfArc ), dir, NULL );
	VectorNormalize( dir );

	VectorSubtract( turret->r.currentOrigin, player->r.currentOrigin, delta );
	delta[2] = 0;
	VectorNormalize( delta );

	angle = Q_acos( DotProduct( dir, delta ) ) * 180.0f / M_PI;

	if ( angle > halfArc ) {
		return qfalse;
	}
	return qtrue;
}

void G_FreeTurret( gentity_t *self ) {
	gentity_t   *owner;
	actor_t     *actor;

	owner = &g_entities[self->r.ownerNum];
	if ( owner->client ) {
		G_ClientStopUsingTurret( self );
	} else {
		actor = owner->actor;
		if ( actor ) {
			if ( actor->pTurret && &g_entities[actor->pTurret->r.ownerNum] == actor->ent ) {
				Actor_DetachTurret( actor );
			}
			actor->pTurret = NULL;
		}
	}

	self->active = 0;
	self->pTurretInfo->inuse = 0;
	self->pTurretInfo = NULL;
}

qboolean G_IsTurretUsable( gentity_t *turret, gentity_t *player ) {
	if ( !( turret->pTurretInfo->flags & TURRET_PLAYERUSABLE ) || turret->active || !turret->pTurretInfo
		 || !turret->takedamage || !turret_behind( player, turret ) || player->client->ps.grenadeTimeLeft ) {
		return qfalse;
	}

	return player->client->ps.groundEntityNum != ENTITYNUM_NONE;
}

void turret_use( gentity_t *self, gentity_t *other, gentity_t *activator ) {
	turretInfo_t *turret;
	vec3_t angles;
	int i;

	turret = self->pTurretInfo;

	other->active = 1;
	self->active = 1;
	self->r.ownerNum = other->s.number;

	other->client->ps.viewlocked = 1;
	other->client->ps.viewlocked_entNum = self->s.number;

	turret->arcmin[1] = turret->initialYawMin;
	turret->arcmax[1] = turret->initialYawMax;

	turret->flags |= TURRET_TELEPORT;
	VectorCopy( other->r.currentOrigin, turret->userOrigin );

	if ( other->client->ps.pm_flags & PMF_PRONE ) {
		turret->prevStance = 2;
	} else if ( other->client->ps.pm_flags & PMF_DUCKED ) {
		turret->prevStance = 1;
	} else {
		turret->prevStance = 0;
	}

	if ( turret->stance == WEAPSTANCE_PRONE ) {
		other->client->ps.eFlags |= EF_TURRET_ACTIVE_PRONE;
		other->client->ps.eFlags &= ~EF_TURRET_ACTIVE_DUCK;
	} else if ( turret->stance == WEAPSTANCE_DUCK ) {
		other->client->ps.eFlags |= EF_TURRET_ACTIVE_DUCK;
		other->client->ps.eFlags &= ~EF_TURRET_ACTIVE_PRONE;
	} else {
		other->client->ps.eFlags |= EF_TURRET_ACTIVE;
	}

	VectorCopy( self->r.currentAngles, self->TargetAngles );

	for ( i = 0; i < 2; i++ ) {
		self->s.angles2[i] = AngleSubtract( other->client->ps.viewangles[i],
											self->r.currentAngles[i] );

		if ( self->s.angles2[i] > turret->arcmax[i] ) {
			self->s.angles2[i] = turret->arcmax[i];
		} else if ( self->s.angles2[i] < turret->arcmin[i] ) {
			self->s.angles2[i] = turret->arcmin[i];
		}
	}

	angles[2] = 0;
	angles[0] = self->r.currentAngles[0] + self->s.angles2[0];
	angles[1] = self->s.angles2[1] + self->r.currentAngles[1];
	SetClientViewAngle( other, angles );

	Scr_NotifyNum( self->s.number, SCR_CLASS_ENTITY, scr_const.turretownerchange, 0 );
}

void G_SpawnTurret( gentity_t *ent, const char *weaponName ) {
	turretInfo_t *turret;
	const weaponFileInfo_t *weapon;
	float convergenceTime;
	float maxRange;
	int i;

	for ( i = 0; i < MAX_TURRETS; i++ ) {
		turret = &g_turrets[i];
		if ( !turret->inuse ) {
			break;
		}
	}
	if ( i == MAX_TURRETS ) {
		Com_Error( ERR_DROP, "\x15" "G_SpawnTurret: max number of turrets (%d) exceeded",
				   MAX_TURRETS );
	}

	memset( turret, 0, sizeof( *turret ) );

	ent->pTurretInfo = turret;
	turret->inuse = 1;

	ent->s.weapon = BG_GetWeaponIndexForName( weaponName );
	if ( !ent->s.weapon ) {
		Com_Error( ERR_DROP, "\x15" "bad weaponinfo '%s' specified for turret", weaponName );
	}

	weapon = BG_GetInfoForWeapon( ent->s.weapon );

	if ( !level.initializing && !IsItemRegistered( ent->s.weapon ) ) {
		Scr_Error( va( "turret '%s' not precached", weaponName ) );
	}

	RegisterItem( ent->s.weapon, 1 );

	if ( *weapon->script && !*TURRET_ANIMSCRIPT( ent->s.weapon ) ) {
		Com_Error( ERR_DROP, "\x15" "cannot spawn turret '%s' which has a script, unless one instance placed in map",
				   weaponName );
	}

	turret->fireTime = 0;
	turret->stance = weapon->stance;
	turret->prevStance = -1;
	turret->fireSndDelay = 0;

	if ( weapon->loopFireSound && *weapon->loopFireSound ) {
		turret->fireSnd = G_SoundAliasIndex( weapon->loopFireSound );
	} else {
		turret->fireSnd = 0;
	}

	if ( weapon->stopFireSound && *weapon->stopFireSound ) {
		turret->stopSnd = G_SoundAliasIndex( weapon->stopFireSound );
	} else {
		turret->stopSnd = 0;
	}

	// the key wins if the map set it, otherwise the weapon file's arc; the
	// two "min" arcs are negated on the way in so that both pairs read
	// min <= 0 <= max
	if ( !G_SpawnFloat( "rightarc", "", &turret->arcmin[1] ) ) {
		turret->arcmin[1] = weapon->rightArc;
	}
	turret->arcmin[1] *= -1.0f;
	if ( turret->arcmin[1] > 0 ) {
		turret->arcmin[1] = 0;
	}
	turret->initialYawMin = turret->arcmin[1];

	if ( !G_SpawnFloat( "leftarc", "", &turret->arcmax[1] ) ) {
		turret->arcmax[1] = weapon->leftArc;
	}
	if ( turret->arcmax[1] < 0 ) {
		turret->arcmax[1] = 0;
	}
	turret->initialYawMax = turret->arcmax[1];

	if ( !G_SpawnFloat( "toparc", "", &turret->arcmin[0] ) ) {
		turret->arcmin[0] = weapon->topArc;
	}
	turret->arcmin[0] *= -1.0f;
	if ( turret->arcmin[0] > 0 ) {
		turret->arcmin[0] = 0;
	}

	if ( !G_SpawnFloat( "bottomarc", "", &turret->arcmax[0] ) ) {
		turret->arcmax[0] = weapon->bottomArc;
	}
	if ( turret->arcmax[0] < 0 ) {
		turret->arcmax[0] = 0;
	}

	if ( !G_SpawnFloat( "convergencetime", "", &convergenceTime ) ) {
		convergenceTime = weapon->convergenceTime;
	}
	if ( convergenceTime < 0 ) {
		convergenceTime = 0;
	}
	turret->convergenceTime = (int)( convergenceTime * 1000.0f + 0.5f );

	if ( !G_SpawnFloat( "maxrange", "", &maxRange ) ) {
		maxRange = weapon->maxRange;
	}
	turret->maxRangeSquared = ( maxRange > 0 ) ? maxRange * maxRange : FLT_MAX;

	turret->dropPitch = -90.0f;

	if ( !ent->health ) {
		ent->health = 100;
	}

	if ( !G_SpawnInt( "damage", "0", &ent->damage ) ) {
		ent->damage = weapon->damage;
	}
	if ( ent->damage < 0 ) {
		ent->damage = 0;
	}

	if ( !G_SpawnFloat( "accuracy", "1", &turret->accuracy ) ) {
		turret->accuracy = weapon->accuracy;
	}
	if ( turret->accuracy < 0 ) {
		turret->accuracy = 0;
	} else if ( turret->accuracy > 1.0f ) {
		turret->accuracy = 1.0f;
	}

	turret->flags = TURRET_AI | TURRET_AUTO | TURRET_PLAYERUSABLE;
	turret->state = 0;
	turret->lastSentient = -1;
	turret->eTeam = TEAM_NEUTRAL;

	ent->flags |= FL_SUPPORTS_LINKTO;
	ent->clipmask = CONTENTS_SOLID;
	ent->r.contents = 0x200004;
	ent->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	ent->s.eType = ET_TURRET;

	G_DObjUpdate( ent );

	VectorSet( ent->r.mins, -32, -32, 0 );
	VectorSet( ent->r.maxs, 32, 32, 56 );

	G_SetOrigin( ent, ent->r.currentOrigin );
	G_SetAngle( ent, ent->r.currentAngles );
	VectorClear( ent->s.angles2 );

	ent->think = THINK_TURRET_INIT;
	ent->nextthink = level.time + FRAMETIME;
	ent->controller = CONTROLLER_TURRET;
	ent->use = USE_TURRET;

	ent->s.apos.trType = TR_LINEAR_STOP;
	ent->takedamage = 1;
	ent->entinfo = ENTINFO_MISC;

	trap_LinkEntity( ent );
}

/*QUAKED turret (0 0 1) (-16 -16 0) (16 16 40)
"weaponinfo"	mandatory, the weapon file the mount fires
"toparc" "bottomarc" "leftarc" "rightarc"	override the weapon file's arcs
"damage"		override the weapon file's damage
*/
void SP_turret( gentity_t *ent ) {
	char *weaponName;

	if ( !G_SpawnString( "weaponinfo", "", &weaponName ) ) {
		Com_Error( ERR_DROP, "\x15" "no weaponinfo specified for turret" );
	}

	G_SpawnTurret( ent, weaponName );
}

/*
=================================================================================

misc_spawner

=================================================================================
*/

void misc_spawner_think( gentity_t *ent ) {
	gitem_t *item;

	item = BG_FindItem( SL_ConvertToString( ent->spawnitem ) );
	if ( !Drop_Item( ent, item, 0, 0 ) ) {
		G_Printf( "-----> WARNING <-------\n" );
		G_Printf( "misc_spawner used at %s failed to drop!\n", vtos( ent->r.currentOrigin ) );
	}
}

void misc_spawner_use( gentity_t *self, gentity_t *other, gentity_t *activator ) {
	self->think = THINK_MISC_SPAWNER;
	self->nextthink = level.time + FRAMETIME;
	trap_LinkEntity( self );
}

/*QUAKED misc_spawner (1 0 0) (-16 -16 -16) (16 16 16)
use the pickup name
  when this entity gets used it will spawn an item
that matches its spawnitem field
*/
void SP_misc_spawner( gentity_t *ent ) {
	if ( !ent->spawnitem ) {
		G_Printf( "-----> WARNING <-------\n" );
		G_Printf( "misc_spawner at loc %s has no spawnitem!\n", vtos( ent->r.currentOrigin ) );
		return;
	}

	ent->use = USE_MISC_SPAWNER;
	trap_LinkEntity( ent );
}
