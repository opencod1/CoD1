// g_misc_mp.c -- info_* spawns, teleporters, misc_spawner and the
// player-operated turrets

#include <stdlib.h>
#include <string.h>
#include <math.h>

#include "bg_public.h"
#include "g_local.h"

// offsets into a DObj bone matrix
#define DOBJ_TAG_AXIS               0
#define DOBJ_TAG_ORIGIN             12

// msec between turret thinks
#define TURRET_FRAMETIME            50

#define MAX_TURRETS                 32

// gentity_t.pTurretInfo points at one of the fixed pool; G_SpawnTurret takes the
// first free slot and G_FreeTurret releases it
typedef struct turretInfo_s {
	int inuse;
	int flags;                      // 0x100/0x200/0x400 drive the pitch return, 0x800 toggles the teleport bit on the next aim
	int fireTime;          // msec until it can fire again
	float arcmin[2];                // pitch, yaw ("toparc", "rightarc"), <= 0
	float arcmax[2];                // pitch, yaw ("bottomarc", "leftarc"), >= 0
	float dropPitch;                // -90 until turret_think_init traces for it
	int stance;                    // weaponFileInfo_t.stance
	int prevStance;           // -1 none, 0 stand, 1 crouch, 2 prone
	int fireSndDelay;              // counts the sustained-fire loop down
	vec3_t userOrigin;           // where the player is put back
	float pitchCap;
	byte fireSnd;    // sound alias index
	byte stopSnd;    // sound alias index
} turretInfo_t;

turretInfo_t g_turrets[MAX_TURRETS];

byte BG_GetWeaponIndexForName( const char *name );

float AngleSubtract( float a1, float a2 );
float AngleNormalize180( float angle );
void AnglesToAxis( const vec3_t angles, vec3_t axis[3] );
void AxisToAngles( vec3_t axis[3], vec3_t angles );
void MatrixTransformVector43( const vec3_t in, const void *mat, vec3_t out );
float *MatrixTransformVector( const vec3_t in, float m[9], vec3_t out );
void MatrixMultiply43( const void *in0, const void *in1, void *out );
float vectosignedyaw( const vec3_t vec );
void YawVectors( float yaw, vec3_t forward, vec3_t right );
float Q_acos( float c );
vec_t VectorDistance( const vec3_t p1, const vec3_t p2 );
void VectorAngleMultiply( vec3_t v, float degrees );
float RotationToYaw( const float v[2] );
void YawToAxis( float yaw, vec3_t axis[3] );


void G_SwapShort( void ) {
}


void G_SwapLong( void ) {
}


// unused
float G_SwapFloat( float f ) {
	return f;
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
	gentity_t   *tent;
	qboolean linked;

	// use temp events at source and destination to prevent the effect
	// from getting dropped by a second player event
	if ( G_IsPlaying( player ) ) {
		tent = G_TempEntity( player->client->ps.origin, EV_PLAYER_TELEPORT_OUT );
		tent->s.clientNum = player->s.clientNum;

		tent = G_TempEntity( origin, EV_PLAYER_TELEPORT_IN );
		tent->s.clientNum = player->s.clientNum;
	}

	linked = player->r.linked;

	// unlink to make sure it can't possibly interfere with anything
	trap_UnlinkEntity( player );

	VectorCopy( origin, player->client->ps.origin );
	player->client->ps.origin[2] += 1;

	if ( !( player->client->ps.eFlags | EF_TURRET_ACTIVE ) ) {
		// spit the player out
		AngleVectors( angles, player->client->ps.velocity, NULL, NULL );
		VectorScale( player->client->ps.velocity, 400, player->client->ps.velocity );
		player->client->ps.pm_time = 160;       // hold time
		player->client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
	}

	// toggle the teleport bit so the client knows to not lerp
	player->client->ps.eFlags ^= EF_TELEPORT_BIT;

	// set angles
	SetClientViewAngle( player, angles );

	// save results of pmove
	BG_PlayerStateToEntityState( &player->client->ps, &player->s, qtrue );

	// use the precise origin for linking
	VectorCopy( player->client->ps.origin, player->r.currentOrigin );

	if ( linked ) {
		trap_LinkEntity( player );
	}
}


/*QUAKED misc_teleporter_dest (1 0 0) (-32 -32 -24) (32 32 -16)
Point teleporters at these.
Now that we don't have teleport destination pads, this is just
an info_notnull
*/
void SP_misc_teleporter_dest( gentity_t *ent ) {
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
}


/*
==============
Turret_FillWeaponParms

Fill in the fire parameters for a shot from the barrel.  The muzzle is as far
out from the player tag as the flash tag is.
==============
*/
static qboolean Turret_FillWeaponParms( gentity_t *self, gentity_t *player,
										weaponParms *fireInfo ) {
	float flashMat[4][4];
	float playerMat[4][4];
	vec3_t dir;
	float dist;

	if ( !G_DObjGetWorldTagMatrix( self, "tag_flash", flashMat ) ) {
		Com_Printf( "Couldn't find %s on turret (entity %d, classname '%s').\n",
					"tag_flash", self->s.number, SL_ConvertToString( self->classname ) );
		return qfalse;
	}

	if ( !G_DObjGetWorldTagMatrix( self, "tag_player", playerMat ) ) {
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

	return qtrue;
}


static void Fire_Lead( gentity_t *self, gentity_t *attacker, int damage, int unused ) {
	weaponParms fireInfo;

	if ( attacker == &g_entities[ENTITYNUM_NONE] ) {
		attacker = &g_entities[ENTITYNUM_WORLD];
	}

	if ( !Turret_FillWeaponParms( self, attacker, &fireInfo ) ) {
		return;
	}

	fireInfo.weapInfo = BG_GetInfoForWeapon( self->s.weapon );

	if ( fireInfo.weapInfo->weaponType == WEAPTYPE_BULLET ) {
		Bullet_Fire( &fireInfo, self, attacker, 0, damage );
	} else {
		Weapon_RocketLauncher_Fire( self, &fireInfo, 0 );
	}

	G_AddEvent( self, EV_FIRE_WEAPON_MG42, 0 );
}


// Drive one goal weight at the rate that closes the gap in one server frame.
#define SET_TURRET_GOAL_WEIGHT( animTree, anim, weight ) \
	{ \
		float       sgw_rate; \
		float       sgw_time; \
		sgw_rate = fabs( trap_XAnimGetWeight( ( animTree ), ( anim ) ) - ( weight ) ) \
				   * ( 1000.0f / level.frameTime ); \
		if ( sgw_rate > 0 ) { \
			sgw_time = 1.0f / sgw_rate; \
		} else { \
			sgw_time = 0; \
		} \
		trap_XAnimSetGoalWeight( ( animTree ), ( anim ), ( weight ), sgw_time, 1.0f, 0, 0 ); \
	}

/*
==============
G_PlayerTurretPositionAndBlend

Stand the gunner where his turret animation puts him.

The animation's children are the heights he can be at, from the lowest up, and
the children of those are the yaw steps.  The two heights and the two yaw steps
he is between are blended together, and the movement of the blend is his new
origin and facing relative to tag_weapon.
==============
*/
void G_PlayerTurretPositionAndBlend( gentity_t *player, gentity_t *turret ) {
	clientInfo_t        *ci;
	const weaponFileInfo_t  *weapInfo;
	XAnimTree           *animTree;
	const float         *weaponMat;
	scr_anim_t rootAnim;
	scr_anim_t childAnim;
	scr_anim_t grandChildAnim;
	scr_anim_t nextGrandChildAnim;
	vec3_t turretMat[4];
	vec3_t barrelMat[4];
	vec3_t playerMat[4];
	trace_t tr;
	vec3_t start, end;
	float deltaRot[2];
	vec3_t deltaMove;
	float weaponYaw;
	float alongUp, targetAlongUp;
	float frac, lastFrac;
	float lastAlongUp, blend;
	float yawPos;
	float delta[3];
	int yawIndex, lastYawIndex;
	int i, numRootChildren, numChildren;
	XAnim *anims;
	double moveUp;

	ci = &bgs.clientinfo[player->s.clientNum];

	if ( !ci->legs.animationNumber ) {
		return;
	}
	if ( !ci->legs.animation ) {
		return;
	}
	if ( !( ci->legs.animation->flags & ANIMFL_TURRET ) ) {
		return;
	}

	weaponMat = G_DObjGetLocalTagMatrix( turret, "tag_weapon" );
	if ( !weaponMat ) {
		Com_Printf( "WARNING: aborting player positioning on turret since 'tag_weapon' does not exist\n" );
		return;
	}

	animTree = ci->pXAnimTree;
	weapInfo = BG_GetInfoForWeapon( turret->s.weapon );
	anims = bgs.animScriptData.animTree;
	rootAnim.tree = (unsigned short)Scr_GetAnimsIndex( anims );
	rootAnim.index = ci->legs.animationNumber & ~ANIM_TOGGLEBIT;

	weaponYaw = vectosignedyaw( &weaponMat[DOBJ_TAG_AXIS] );

	AnglesToAxis( turret->r.currentAngles, turretMat );
	VectorCopy( turret->r.currentOrigin, turretMat[3] );

	// height of the player above the turret and above tag_weapon
	VectorSubtract( player->r.currentOrigin, turretMat[3], delta );
	alongUp = DotProduct( delta, turretMat[2] );
	targetAlongUp = alongUp - weaponMat[DOBJ_TAG_ORIGIN + 2];

	trap_XAnimClearTreeGoalWeightsStrict( animTree, rootAnim, 0.0f );

	numRootChildren = trap_XAnimGetNumChildren( rootAnim );

	lastAlongUp = 0;
	lastFrac = 0;
	lastYawIndex = 0;
	nextGrandChildAnim.index = 0;
	nextGrandChildAnim.tree = 0;

	if ( !numRootChildren ) {
		Com_Error( ERR_DROP, "\x15" "Player anim '%s' has no children",
				   trap_XAnimGetAnimName( rootAnim ) );
	}

	i = 0;
	do {
		childAnim = trap_XAnimGetChildAt( rootAnim, i );
		trap_XAnimSetGoalWeight( animTree, childAnim, 1.0f, 1.0f, 1.0f, 0, 0 );

		numChildren = trap_XAnimGetNumChildren( childAnim );
		if ( !numChildren ) {
			Com_Error( ERR_DROP, "\x15" "Player anim '%s' has no children",
					   trap_XAnimGetAnimName( childAnim ) );
		}

		// the yaw steps are animHorRotateInc degrees apart, to either side of center
		yawPos = numChildren * 0.5f - weaponYaw / weapInfo->animHorRotateInc;
		if ( yawPos < 0 ) {
			yawPos = 0;
		} else if ( yawPos >= numChildren - 1 ) {
			yawPos = numChildren - 1;
		}

		yawIndex = (int)yawPos;
		frac = yawPos - yawIndex;

		grandChildAnim = trap_XAnimGetChildAt( childAnim, yawIndex );
		trap_XAnimSetGoalWeight( animTree, grandChildAnim, 1.0f - frac,
								 1.0f, 1.0f, 0, 0 );

		if ( frac != 0 ) {
			nextGrandChildAnim = trap_XAnimGetChildAt( childAnim, yawIndex + 1 );
			trap_XAnimSetGoalWeight( animTree, nextGrandChildAnim, frac,
									 1.0f, 1.0f, 0, 0 );
		}

		trap_XAnimCalcAbsDelta( animTree, childAnim, deltaRot, deltaMove );

		moveUp = deltaMove[2];
		if ( (float)moveUp >= targetAlongUp ) {
			break;
		}

		lastAlongUp = deltaMove[2];
		lastFrac = frac;
		lastYawIndex = yawIndex;
	} while ( ++i < numRootChildren );

	trap_XAnimClearTreeGoalWeightsStrict( animTree, rootAnim, 0.0f );

	SET_TURRET_GOAL_WEIGHT( animTree, grandChildAnim, 1.0f - frac );
	if ( frac != 0 ) {
		SET_TURRET_GOAL_WEIGHT( animTree, nextGrandChildAnim, frac );
	}

	if ( i != 0 && i != numRootChildren ) {
		// blend with the height below
		blend = ( targetAlongUp - lastAlongUp ) / ( deltaMove[2] - lastAlongUp );
		SET_TURRET_GOAL_WEIGHT( animTree, childAnim, blend );

		childAnim = trap_XAnimGetChildAt( rootAnim, i - 1 );
		SET_TURRET_GOAL_WEIGHT( animTree, childAnim, 1.0f - blend );

		grandChildAnim = trap_XAnimGetChildAt( childAnim, lastYawIndex );
		SET_TURRET_GOAL_WEIGHT( animTree, grandChildAnim, 1.0f - lastFrac );

		if ( lastFrac != 0 ) {
			grandChildAnim = trap_XAnimGetChildAt( childAnim, lastYawIndex + 1 );
			SET_TURRET_GOAL_WEIGHT( animTree, grandChildAnim, lastFrac );
		}
	} else {
		// above or below all of them, nothing to blend with
		if ( !G_DObjGetLocalTagMatrix( turret, "tag_aim" ) ) {
			Com_Printf( "WARNING: aborting player positioning on turret since 'tag_aim' does not exist\n" );
			return;
		}

		SET_TURRET_GOAL_WEIGHT( animTree, childAnim, 1.0f );
	}

	trap_XAnimCalcAbsDelta( animTree, rootAnim, deltaRot, deltaMove );

	// from tag_weapon to the turret, keeping the height of the player
	VectorAngleMultiply( deltaMove, weaponYaw );
	barrelMat[3][2] = alongUp;
	barrelMat[3][0] = deltaMove[0] + weaponMat[DOBJ_TAG_ORIGIN + 0];
	barrelMat[3][1] = deltaMove[1] + weaponMat[DOBJ_TAG_ORIGIN + 1];

	YawToAxis( RotationToYaw( deltaRot ) + weaponYaw, barrelMat );

	MatrixMultiply43( barrelMat, turretMat, playerMat );

	VectorCopy( playerMat[3], player->client->ps.origin );

	// don't let the player end up inside of something
	VectorCopy( player->client->ps.origin, start );
	VectorCopy( player->client->ps.origin, end );
	start[2] = turret->r.currentOrigin[2];

	trap_Trace( &tr, start, NULL, NULL, end, player->s.number, MASK_CLIENTSOLID );
	if ( tr.fraction < 1.0f ) {
		player->client->ps.origin[2] = tr.endpos[2];
	}

	BG_PlayerStateToEntityState( &player->client->ps, &player->s, qtrue );

	VectorCopy( player->client->ps.origin, player->r.currentOrigin );
	AxisToAngles( playerMat, player->r.currentAngles );

	trap_LinkEntity( player );
}


/*
==============
turret_clientaim

Aim the barrel (s.angles2) along the gunner's view, clamped to the turret's arcs.
==============
*/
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

	if ( t->flags & 0x800 ) {
		t->flags &= ~0x800;
		turret->s.eFlags ^= EF_TELEPORT_BIT;
	}

	if ( clamped ) {
		angles[2] = 0;
		angles[0] = aim[0] + turret->r.currentAngles[0];
		angles[1] = aim[1] + turret->r.currentAngles[1];
		SetClientViewAngle( player, angles );
	}
}


static void turret_shoot_internal( gentity_t *self, gentity_t *player ) {
	self->pTurretInfo->fireSndDelay =
		3 * BG_GetInfoForWeapon( self->s.weapon )->fireTime;

	if ( player->client ) {
		Fire_Lead( self, player, self->damage, 0 );
		player->client->ps.viewlocked = 2;
	}
}


static void turret_track( gentity_t *player, gentity_t *turret ) {
	turretInfo_t *t;
	const weaponFileInfo_t *weapon;

	t = turret->pTurretInfo;

	turret_clientaim( player, turret );
	G_PlayerTurretPositionAndBlend( player, turret );

	weapon = BG_GetInfoForWeapon( turret->s.weapon );

	player->client->ps.viewlocked = 1;
	turret->s.eFlags &= ~EF_FIRING;

	t->fireTime -= TURRET_FRAMETIME;
	if ( t->fireTime <= 0 ) {
		t->fireTime = 0;

		if ( player->client->buttons & BUTTON_ATTACK ) {
			t->fireTime = weapon->fireTime;
			turret_shoot_internal( turret, player );
			turret->s.eFlags |= EF_FIRING;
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
	player->s.otherEntityNum = 0;

	self->active = 0;
	self->r.ownerNum = ENTITYNUM_NONE;

	turret->flags &= ~0x800;
}


void turret_think_client( gentity_t *self ) {
	gentity_t *player;

	player = &g_entities[self->r.ownerNum];

	if ( player->active != 1 || player->client->sess.sessionState != STATE_PLAYING ) {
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
	double newPitch;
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


void turret_think( gentity_t *self ) {
	self->nextthink = level.time + TURRET_FRAMETIME;

	if ( self->tagInfo ) {
		G_GeneralLink( self );
	}

	if ( g_entities[self->r.ownerNum].client ) {
		return;         // a gunner is driving it from ClientEndFrame instead
	}

	turret_UpdateSound( self );
	self->s.eFlags &= ~EF_FIRING;

	turret_ReturnToDefaultPos( self, 0 );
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

	self->think = turret_think;
	self->nextthink = level.time + TURRET_FRAMETIME;

	aimBone = trap_DObjGetBoneIndex( self, "tag_aim" );
	if ( aimBone < 0 ) {
		return;
	}
	G_DObjCalcBone( self, aimBone );
	aimMat = trap_DObjGetMatrixArray( self ) + 16 * aimBone;
	if ( !aimMat ) {
		return;
	}

	buttBone = trap_DObjGetBoneIndex( self, "tag_butt" );
	if ( buttBone < 0 ) {
		return;
	}
	G_DObjCalcBone( self, buttBone );
	buttMat = trap_DObjGetMatrixArray( self ) + 16 * buttBone;
	if ( !buttMat ) {
		return;
	}

	AnglesToAxis( self->r.currentAngles, entMat );
	VectorCopy( self->r.currentOrigin, entMat[3] );

	/* the bone matrices are 4x4; the translation is the fourth row */
	VectorSubtract( buttMat + 12, aimMat + 12, delta );

	MatrixTransformVector43( aimMat + 12, entMat, start );

	for ( i = 0; i <= 30; i++ ) {
		angles[0] = i * -3.0f;
		angles[1] = 0;
		angles[2] = 0;

		AnglesToAxis( angles, axis );
		MatrixTransformVector( delta, (float *)axis, offset );

		VectorAdd( offset, aimMat + 12, offset );

		MatrixTransformVector43( offset, entMat, end );

		trap_LocationalTrace( &trace, start, end, self->s.number, MASK_SOLID, bulletPriorityMap );
		if ( trace.fraction < 1.0f ) {
			turret->dropPitch = angles[0];
			return;
		}
	}
}


/*
==============
turret_controller

DObj bone controller: aim the barrel bones by s.angles2.  tag_aim and
tag_aim_animated take the pitch/yaw pair; the flash bone takes the pitch that
turret_UpdateTargetAngles has not applied yet.
==============
*/
void turret_controller( gentity_t *self, unsigned int *partBits ) {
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


float PM_FloatAbs( float value );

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
	if ( g_entities[self->r.ownerNum].client ) {
		G_ClientStopUsingTurret( self );
	}

	self->active = 0;
	self->pTurretInfo->inuse = 0;
	self->pTurretInfo = NULL;
}


qboolean G_IsTurretUsable( gentity_t *turret, gentity_t *player ) {
	if ( turret->active || !turret->pTurretInfo || !turret->takedamage
		 || !turret_behind( player, turret ) || player->client->ps.grenadeTimeLeft ) {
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

	turret->flags |= 0x800;
	VectorCopy( other->r.currentOrigin, turret->userOrigin );

	other->s.otherEntityNum = self->s.number;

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
}


void G_SpawnTurret( const char *weaponName, gentity_t *ent ) {
	turretInfo_t *turret;
	const weaponFileInfo_t *weapon;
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

	/* the key wins if the map set it, otherwise the weapon file's arc; the
	   two "min" arcs are negated on the way in so that both pairs read
	   min <= 0 <= max */
	if ( !G_SpawnFloat( "rightarc", "", &turret->arcmin[1] ) ) {
		turret->arcmin[1] = weapon->rightArc;
	}
	turret->arcmin[1] *= -1.0f;
	if ( turret->arcmin[1] > 0 ) {
		turret->arcmin[1] = 0;
	}

	if ( !G_SpawnFloat( "leftarc", "", &turret->arcmax[1] ) ) {
		turret->arcmax[1] = weapon->leftArc;
	}
	if ( turret->arcmax[1] < 0 ) {
		turret->arcmax[1] = 0;
	}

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

	turret->flags = 3;

	ent->clipmask = CONTENTS_SOLID;
	ent->r.contents = 0x200004;
	ent->r.svFlags = SVF_USE_CURRENT_ORIGIN;
	ent->s.eType = ET_TURRET;
	ent->flags |= FL_SUPPORTS_LINKTO;

	G_DObjUpdate( ent );

	VectorSet( ent->r.mins, -32, -32, 0 );
	VectorSet( ent->r.maxs, 32, 32, 56 );

	G_SetOrigin( ent, ent->r.currentOrigin );
	G_SetAngle( ent, ent->r.currentAngles );
	VectorClear( ent->s.angles2 );

	ent->think = turret_think_init;
	ent->nextthink = level.time + FRAMETIME;
	ent->controller = turret_controller;
	ent->use = turret_use;

	ent->s.apos.trType = TR_LINEAR_STOP;
	ent->takedamage = 1;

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

	G_SpawnTurret( weaponName, ent );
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
	self->think = misc_spawner_think;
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

	ent->use = misc_spawner_use;
	trap_LinkEntity( ent );
}


/*
==============
miscGunnerEnemyScan

Take the first live client inside the gunner's radius as its enemy.
==============
*/
void miscGunnerEnemyScan( gentity_t *self ) {
	gentity_t *ent;

	for ( ent = g_entities; ent < &g_entities[level.maxclients]; ent++ ) {
		if ( !ent->inuse ) {
			continue;
		}
		if ( ent->health < 0 ) {
			continue;
		}

		if ( VectorDistance( self->r.currentOrigin, ent->r.currentOrigin ) > self->radius ) {
			continue;
		}

		self->enemy = ent;
		return;
	}
}
