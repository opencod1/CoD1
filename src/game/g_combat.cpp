// g_combat.cpp -- damage, death and hit locations

#include "g_local.h"


#define MASK_ALL                    ( -1 )

// entityState_t.eFlags of an actor whose helmet came off
#define EF_NOHELMET                 0x00002000
#define MASK_CANDAMAGE              0x0280E091

// lowest health G_Damage leaves a dead entity with
#define GIB_HEALTH                  -999

// cspField_t float type
#define PARSE_FIELD_FLOAT           6

/*
============================================================================

HIT LOCATIONS AND MEANS OF DEATH

============================================================================
*/

// also the keys of the hitloc damage table
static const char *hitLocationNames[HITLOC_NUM] = {
	"none",
	"helmet",
	"head",
	"neck",
	"torso_upper",
	"torso_lower",
	"right_arm_upper",
	"left_arm_upper",
	"right_arm_lower",
	"left_arm_lower",
	"right_hand",
	"left_hand",
	"right_leg_upper",
	"left_leg_upper",
	"right_leg_lower",
	"left_leg_lower",
	"right_foot",
	"left_foot",
	"gun"
};

float g_fHitLocDamageMult[HITLOC_NUM];
unsigned short hitLocationConstStrings[HITLOC_NUM];

// hit location priorities for trap_LocationalTrace; a rifle favors the head
// and torso over the limbs
byte bulletPriorityMap[HITLOC_NUM] = {
	1,
	3, 3, 3, 3, 3, 3, 3, 3, 3,
	3, 3, 3, 3, 3, 3, 3, 3,
	0
};

byte riflePriorityMap[HITLOC_NUM] = {
	1,
	9, 9, 9, 8, 7, 6, 6, 6, 6,
	5, 5, 4, 4, 4, 4, 3, 3,
	0
};

/*
==================
G_HitLocStrcpy

String field callback for ParseConfigStringToStruct
==================
*/
static void G_HitLocStrcpy( void *dest, const char *src ) {
	strcpy( (char *)dest, src );
}

/*
==================
G_ParseHitLocDmgTable
==================
*/
void G_ParseHitLocDmgTable( void ) {
	cspField_t fields[HITLOC_NUM];
	char buffer[8192];
	const char  *path = "info/ai_lochit_dmgtable";
	const char  *magic = "LOCDMGTABLE";
	fileHandle_t f;
	int len;
	int magicLen;
	int i;

	magicLen = strlen( magic );

	for ( i = 0 ; i < HITLOC_NUM ; i++ ) {
		g_fHitLocDamageMult[i] = 1.0;
		fields[i].szName = hitLocationNames[i];
		fields[i].iOffset = i * sizeof( float );
		fields[i].iFieldType = PARSE_FIELD_FLOAT;
		hitLocationConstStrings[i] = GScr_AllocString( hitLocationNames[i] );
	}

	g_fHitLocDamageMult[HITLOC_GUN] = 0;

	len = trap_FS_FOpenFile( path, &f, FS_READ );
	if ( len <= 0 ) {
		Com_Error( ERR_DROP, "\x15" "Could not load hitloc damage table %s\n", path );
		return;
	}

	trap_FS_Read( buffer, magicLen, f );
	buffer[magicLen] = 0;
	if ( strncmp( buffer, magic, magicLen ) ) {
		Com_Error( ERR_DROP, "\x15" "\"%s\" does not appear to be a hitloc damage table\n", path );
		return;
	}

	len -= magicLen;
	if ( len >= 8192 ) {
		Com_Error( ERR_DROP, "\x15" "\"%s\" Is too long of a hitloc damage table to parse\n", path );
		return;
	}

	trap_FS_Read( buffer, len, f );
	buffer[len] = 0;
	trap_FS_FCloseFile( f );

	if ( !Info_Validate( buffer ) ) {
		Com_Error( ERR_DROP, "\x15" "\"%s\" is not a valid hitloc damage table\n", path );
		return;
	}

	if ( !ParseConfigStringToStruct( fields, g_fHitLocDamageMult, HITLOC_NUM, buffer,
									 0, NULL, G_HitLocStrcpy ) ) {
		G_Error( "Error parsing hitloc damage table %s\n", path );
	}
}

// means of death names, as the script sees them
const char *modNames[MOD_NUM_MODS] = {
	"MOD_UNKNOWN",
	"MOD_PISTOL_BULLET",
	"MOD_RIFLE_BULLET",
	"MOD_GRENADE",
	"MOD_GRENADE_SPLASH",
	"MOD_PROJECTILE",
	"MOD_PROJECTILE_SPLASH",
	"MOD_MELEE",
	"MOD_HEAD_SHOT",
	"MOD_MORTAR",
	"MOD_MORTAR_SPLASH",
	"MOD_KICKED",
	"MOD_GRABBER",
	"MOD_DYNAMITE",
	"MOD_DYNAMITE_SPLASH",
	"MOD_AIRSTRIKE",
	"MOD_WATER",
	"MOD_SLIME",
	"MOD_LAVA",
	"MOD_CRUSH",
	"MOD_TELEFRAG",
	"MOD_FALLING",
	"MOD_SUICIDE",
	"MOD_TRIGGER_HURT",
	"MOD_EXPLOSIVE"
};

/*
=================
TossClientItems

Drops the weapon the player was holding when killed
=================
*/
void TossClientItems( gentity_t *self ) {
	gitem_t     *item;
	int weapon;
	gentity_t   *drop;
	vec3_t forward;

	weapon = self->s.weapon;

	AngleVectors( self->r.currentAngles, forward, NULL, NULL );

	// make a special check to see if they are changing to a new
	// weapon.  Without this, a client can pick up a weapon, be killed,
	// and not drop the weapon because their weapon change hasn't
	// completed yet
	if ( self->client->ps.weaponstate == WEAPON_DROPPING ) {
		weapon = self->client->sess.cmd.weapon;
	}

	if ( !Com_BitCheck( self->client->ps.weapons, weapon ) ) {
		return;
	}

	if ( weapon <= 0 || weapon > bg_numWeapons ) {
		return;
	}

	if ( !self->client->ps.ammo[BG_AmmoForWeapon( weapon )] ) {
		return;
	}

	// a turret gunner drops nothing
	if ( self->client->ps.eFlags & EF_TURRET_ACTIVE ) {
		return;
	}

	item = &bg_itemlist[weapon];

	drop = Drop_Item( self, item, 0, qfalse );
	if ( drop ) {
		drop->nextthink = 0;
	}
}

/*
==================
LookAtKiller
==================
*/
void LookAtKiller( gentity_t *self, gentity_t *inflictor, gentity_t *attacker ) {
	vec3_t dir;

	if ( attacker && attacker != self ) {
		VectorSubtract( attacker->r.currentOrigin, self->r.currentOrigin, dir );
	} else if ( inflictor && inflictor != self ) {
		VectorSubtract( inflictor->r.currentOrigin, self->r.currentOrigin, dir );
	} else {
		self->client->ps.stats[STAT_DEAD_YAW] = self->r.currentAngles[YAW];
		return;
	}

	self->client->ps.stats[STAT_DEAD_YAW] = vectoyaw( dir );
}

/*
==================
player_die
==================
*/
void player_die( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage,
				 int mod, int weapon, const float *dir, int hitLoc ) {
	if ( self->client->ps.pm_type >= PM_DEAD ) {
		return;
	}

	Scr_AddEntity( attacker );
	Scr_Notify( self, scr_const.death, 1 );

	if ( self->client->ps.pm_type == PM_NORMAL_LINKED ) {
		self->client->ps.pm_type = PM_DEAD_LINKED;
	} else {
		self->client->ps.pm_type = PM_DEAD;
	}

	self->enemy = attacker;

	// don't drop the weapon where it can't be picked up again
	if ( !( trap_PointContents( self->r.currentOrigin, -1, CONTENTS_NODROP ) ) ) {
		TossClientItems( self );
	}

	self->takedamage = qtrue;               // can still be gibbed

	self->r.contents = CONTENTS_CORPSE;
	self->s.weapon = 0;

	self->r.currentAngles[PITCH] = 0;
	self->r.currentAngles[ROLL] = 0;

	LookAtKiller( self, inflictor, attacker );

	VectorCopy( self->r.currentAngles, self->client->ps.viewangles );

	self->s.loopSound = 0;

	self->r.maxs[2] = 16;

	// don't allow respawn until the death anim is done
	self->client->respawnTime = level.time + 1700;

	G_AddEvent( self, EV_DEATH, 0 );

	self->die = DIE_NONE;

	trap_LinkEntity( self );
}

/*
================
CheckArmor

Only an actor wears armor
================
*/
int CheckArmor( gentity_t *ent, int damage, int dflags ) {
	if ( !damage ) {
		return 0;
	}

	if ( ent->actor ) {
		return Actor_CheckArmor( ent->actor, damage, dflags );
	}

	return 0;
}

/*
============
G_Damage

targ		entity that is being damaged
inflictor	entity that is causing the damage
attacker	entity that caused the inflictor to damage targ
	example: targ=monster, inflictor=rocket, attacker=player

dir			direction of the attack
point		point at which the damage is being inflicted
damage		amount of damage being inflicted
dflags		these flags are used to control how G_Damage works
mod			means of death
hitLoc		hit location, scales the damage taken by actors

inflictor, attacker, dir, and point can be NULL for environmental effects
============
*/
void G_Damage( gentity_t *targ, gentity_t *inflictor, gentity_t *attacker, const vec3_t dir,
			   const vec3_t point, int damage, int dflags, int mod, int hitLoc ) {
	gclient_t   *client;
	int take;
	int asave;
	int knockback;
	float knockbackScale;
	vec3_t localdir;

	if ( !targ->takedamage ) {
		return;
	}

	// nothing is hurt while the level reloads
	if ( g_reloading.integer ) {
		return;
	}

	if ( targ->scr_vehicle && G_IsVehicleImmune( targ, mod ) ) {
		return;
	}

	client = targ->client;
	if ( client ) {
		// the player takes less from explosives
		if ( mod >= MOD_GRENADE && mod <= MOD_PROJECTILE_SPLASH ) {
			damage = damage * 0.75f;
		}
		if ( G_IsPlayerDrivingVehicle( targ ) ) {
			return;
		}
	}

	if ( targ->actor ) {
		// a helmet that came off leaves the head
		if ( ( targ->s.eFlags & EF_NOHELMET ) && hitLoc == HITLOC_HELMET ) {
			hitLoc = HITLOC_HEAD;
		}
		damage = damage * g_fHitLocDamageMult[hitLoc];
	}

	if ( !inflictor ) {
		inflictor = &g_entities[ENTITYNUM_WORLD];
	}
	if ( !attacker ) {
		attacker = &g_entities[ENTITYNUM_WORLD];
	}

	// shootable doors / buttons don't actually have any health
	if ( targ->s.eType == ET_MOVER ) {
		if ( targ->use && !targ->moverState ) {
			Scr_AddEntity( attacker );
			Scr_Notify( targ, scr_const.trigger, 1 );
			g_useFuncs[targ->use]( targ, inflictor, attacker );
		}
		return;
	}

	if ( client ) {
		if ( client->noclip || client->ufo ) {
			return;
		}
	}

	if ( !dir ) {
		dflags |= DAMAGE_NO_KNOCKBACK;
	} else {
		VectorNormalize2( dir, localdir );
	}

	// a prone or crouching player is harder to push
	knockbackScale = 0.05f;
	if ( client ) {
		if ( client->ps.pm_flags & PMF_PRONE ) {
			knockbackScale = 0.01f;
		} else if ( client->ps.pm_flags & PMF_DUCKED ) {
			knockbackScale = 0.025f;
		}
	}
	knockback = damage * knockbackScale;
	if ( knockback > 60 ) {
		knockback = 60;
	}
	if ( targ->flags & FL_NO_KNOCKBACK ) {
		knockback = 0;
	}

	// figure momentum add, even if the damage won't be taken
	if ( !( dflags & DAMAGE_NO_KNOCKBACK ) && knockback && client ) {
		vec3_t kvel;
		float mass;

		mass = 250;

		VectorScale( localdir, g_knockback.value * (float)knockback / mass, kvel );
		VectorAdd( targ->client->ps.velocity, kvel, targ->client->ps.velocity );

		// a self-inflicted explosion lifts less
		if ( targ == attacker && ( mod == MOD_PROJECTILE || mod == MOD_PROJECTILE_SPLASH
								   || mod == MOD_GRENADE || mod == MOD_GRENADE_SPLASH ) ) {
			targ->client->ps.velocity[2] *= 0.25;
		}

		// set the timer so that the other client can't cancel
		// out the movement immediately
		if ( !targ->client->ps.pm_time ) {
			int t;

			t = knockback * 2;
			if ( t < 50 ) {
				t = 50;
			}
			if ( t > 200 ) {
				t = 200;
			}
			targ->client->ps.pm_time = t;
			targ->client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
		}
	}

	// check for godmode
	if ( targ->flags & FL_GODMODE ) {
		return;
	}

	if ( damage < 1 ) {
		damage = 1;
	}
	take = damage;

	// save some from armor
	asave = CheckArmor( targ, take, dflags );
	take -= asave;

	if ( g_debugDamage.integer ) {
		G_Printf( "client:%i health:%i damage:%i armor:%i\n", targ->s.number, targ->health, take, asave );
	}

	// add to the damage inflicted on a player this frame
	// the total will be turned into screen blends and view angle kicks
	// at the end of the frame
	if ( client ) {
		client->damage_blood += take;
		if ( dir ) {
			VectorCopy( localdir, client->damage_from );
			client->damage_fromWorld = qfalse;
		} else {
			VectorCopy( targ->r.currentOrigin, client->damage_from );
			client->damage_fromWorld = qtrue;
		}
	}

	// do the damage
	if ( take ) {
		targ->health -= take;

		Scr_AddEntity( attacker );
		Scr_AddInt( take );
		Scr_Notify( targ, scr_const.damage, 2 );

		if ( targ->health <= 0 ) {
			if ( client ) {
				targ->flags |= FL_NO_KNOCKBACK;
			}

			if ( targ->health < GIB_HEALTH ) {
				targ->health = GIB_HEALTH;
			}

			if ( !client ) {
				Scr_AddEntity( attacker );
				Scr_Notify( targ, scr_const.death, 1 );
			}

			targ->enemy = attacker;
			if ( targ->die ) {
				g_dieFuncs[targ->die]( targ, inflictor, attacker, take, mod, inflictor->s.weapon,
									   localdir, hitLoc );
			}

			if ( !targ->inuse ) {
				return;
			}
		} else if ( targ->pain ) {
			if ( dir ) {
				VectorCopy( localdir, targ->rotate );
				VectorCopy( point, targ->pos3 );
			} else {
				VectorClear( targ->rotate );
				VectorClear( targ->pos3 );
			}
			g_painFuncs[targ->pain]( targ, attacker, take, point, mod, localdir, hitLoc );
		}

		if ( targ->client ) {
			targ->client->ps.stats[STAT_HEALTH] = targ->health;
		}
	}
}

/*
============
CanDamage

Returns qtrue if an explosion at origin can see any of five points spread
across the target.
============
*/
qboolean CanDamage( gentity_t *targ, const vec3_t origin ) {
	vec3_t dest[5];
	vec3_t dir, perp;
	vec3_t eyePos;
	trace_t tr;
	float halfHeight;
	float side;
	int i;

	side = 15;

	if ( targ->sentient ) {
		if ( targ->client ) {
			side = 8;
		}

		Sentient_GetEyePosition( targ->sentient, eyePos );

		halfHeight = ( eyePos[2] - targ->r.currentOrigin[2] ) * 0.5f;

		dir[2] = 0;
		dir[0] = origin[0] - targ->r.currentOrigin[0];
		dir[1] = origin[1] - targ->r.currentOrigin[1];
		VectorNormalize( dir );

		perp[0] = -dir[1];
		perp[1] = dir[0];
		perp[2] = dir[2];

		VectorAdd( eyePos, targ->r.currentOrigin, dest[0] );
		VectorScale( dest[0], 0.5f, dest[0] );

		VectorMA( dest[0], side, perp, dest[1] );
		dest[1][2] += halfHeight;
		VectorMA( dest[0], side, perp, dest[2] );
		dest[2][2] -= halfHeight;
		VectorMA( dest[0], -side, perp, dest[3] );
		dest[3][2] += halfHeight;
		VectorMA( dest[0], -side, perp, dest[4] );
		dest[4][2] -= halfHeight;
	} else {
		// use the midpoint of the bounds instead of the origin, because
		// bmodels may have their origin is 0,0,0
		VectorAdd( targ->r.absmin, targ->r.absmax, dest[0] );
		VectorScale( dest[0], 0.5f, dest[0] );

		// this should probably check in the plane of projection,
		// rather than in world coordinate, and also include Z
		VectorCopy( dest[0], dest[1] );
		dest[1][0] += 15;
		dest[1][1] += 15;
		VectorCopy( dest[0], dest[2] );
		dest[2][0] += 15;
		dest[2][1] -= 15;
		VectorCopy( dest[0], dest[3] );
		dest[3][0] -= 15;
		dest[3][1] += 15;
		VectorCopy( dest[0], dest[4] );
		dest[4][0] -= 15;
		dest[4][1] -= 15;
	}

	for ( i = 0 ; i < 5 ; i++ ) {
		trap_LocationalTrace( &tr, dest[i], origin, targ->s.number, MASK_CANDAMAGE,
							  bulletPriorityMap );
		if ( tr.fraction == 1.0 ) {
			return qtrue;
		}
	}

	return qfalse;
}

/*
============
G_RadiusDamage
============
*/
qboolean G_RadiusDamage( const vec3_t origin, gentity_t *attacker, float damage, float minDamage,
						 float radius, gentity_t *ignore, int mod ) {
	float points, dist;
	gentity_t   *ent;
	int entityList[MAX_GENTITIES];
	int numListedEntities;
	vec3_t mins, maxs;
	vec3_t v;
	vec3_t dir;
	qboolean hitClient;
	float boxRadius;
	int i, e;

	hitClient = qfalse;

	if ( !attacker ) {
		return qfalse;
	}

	if ( radius < 1 ) {
		radius = 1;
	}

	// radius * sqrt(2) for bounding box enlargement --
	// bounding box was checking against radius / sqrt(2) if collision is along box plane
	boxRadius = radius * 1.41421356f;
	for ( i = 0 ; i < 3 ; i++ ) {
		mins[i] = origin[i] - boxRadius;
		maxs[i] = origin[i] + boxRadius;
	}

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES, MASK_ALL );

	for ( e = 0 ; e < numListedEntities ; e++ ) {
		ent = &g_entities[entityList[e]];

		if ( ent == ignore ) {
			continue;
		}
		if ( !ent->takedamage ) {
			continue;
		}

		// find the distance from the edge of the bounding box
		if ( !ent->r.bmodel ) {
			VectorSubtract( ent->r.currentOrigin, origin, v );
		} else {
			for ( i = 0 ; i < 3 ; i++ ) {
				if ( origin[i] < ent->r.absmin[i] ) {
					v[i] = ent->r.absmin[i] - origin[i];
				} else if ( origin[i] > ent->r.absmax[i] ) {
					v[i] = origin[i] - ent->r.absmax[i];
				} else {
					v[i] = 0;
				}
			}
		}

		dist = VectorLength( v );
		if ( dist >= radius ) {
			continue;
		}
		if ( ent->client && level.bPlayerIgnoreRadiusDamage ) {
			continue;
		}

		points = minDamage + ( 1.0f - dist / radius ) * ( damage - minDamage );

		if ( CanDamage( ent, origin ) ) {
			if ( LogAccuracyHit( ent, attacker ) ) {
				hitClient = qtrue;
			}
			VectorSubtract( ent->r.currentOrigin, origin, dir );
			// push the center of mass higher than the origin so players
			// get knocked into the air more
			dir[2] += 24;
			G_Damage( ent, NULL, attacker, dir, origin, (int)points,
					  DAMAGE_RADIUS | DAMAGE_NO_KNOCKBACK, mod, HITLOC_NONE );
		}
	}

	return hitClient;
}

/*
==================
G_GetHitLocationString
==================
*/
unsigned short G_GetHitLocationString( int hitLoc ) {
	return hitLocationConstStrings[hitLoc];
}
