// g_weapon.cpp -- player weapon fire

#include "g_local.h"

#define MASK_SHOT               0x0280E031

// a rifle round goes on through the body it hit
#define DAMAGE_PASSTHRU         0x00000040

/*
==============
Weapon_Melee
==============
*/
void Weapon_Melee( weaponParms *fireInfo, gentity_t *self ) {
	vec3_t end;
	trace_t tr;
	gentity_t   *tent;
	gentity_t   *traceEnt;
	int damage;

	VectorMA( fireInfo->muzzleTrace, 64.0f, fireInfo->forward, end );

	if ( ( ( g_debugBullets.integer & 1 ) && self->actor ) || g_debugBullets.integer >= 5 ) {
		tent = G_TempEntity( fireInfo->muzzleTrace, EV_RAILTRAIL );
		VectorCopy( end, tent->s.origin2 );
		if ( self->sentient && self->sentient->eTeam == TEAM_AXIS ) {
			tent->s.dmgFlags = 1;
		}
	}

	trap_LocationalTrace( &tr, fireInfo->muzzleTrace, end, self->s.number, MASK_SHOT,
						  bulletPriorityMap );

	damage = BG_GetInfoForWeapon( self->s.weapon )->meleeDamage;
	G_CheckHitTriggerDamage( self, fireInfo->muzzleTrace, tr.endpos, damage, MOD_MELEE );

	if ( tr.surfaceFlags & SURF_NOIMPACT ) {
		return;
	}
	if ( tr.fraction == 1.0f ) {
		return;
	}

	traceEnt = &g_entities[tr.entityNum];

	if ( traceEnt->client || traceEnt->actor ) {
		tent = G_TempEntity( tr.endpos, EV_MELEE_HIT );
	} else {
		tent = G_TempEntity( tr.endpos, EV_MELEE_MISS );
	}
	tent->s.otherEntityNum = tr.entityNum;
	tent->s.eventParm = DirToByte( tr.normal );
	tent->s.weapon = self->s.weapon;

	if ( tr.entityNum == ENTITYNUM_WORLD ) {
		return;
	}
	if ( !traceEnt->takedamage ) {
		return;
	}

	G_Damage( traceEnt, self, self, fireInfo->forward, tr.endpos, damage + rand() % 5,
			  0, MOD_MELEE, tr.partGroup );
}

/*
======================
SnapVectorTowards

Round a vector to integers for more efficient network transmission, but make
sure that it rounds towards a given point rather than blindly truncating.
This prevents it from truncating into a wall.
======================
*/
void SnapVectorTowards( vec3_t v, const vec3_t to ) {
}

/*
==============
Bullet_Endpos
	find target end position for bullet trace based on entities weapon and accuracy
==============
*/
void Bullet_Endpos( float spread, vec3_t end, const weaponParms *fireInfo ) {
	float r, u;
	float spreadDist;
	float rs, us;

	spreadDist = (float)( tan( DEG2RAD( spread ) ) ) * 8192.0f;
	gunrandom( &r, &u );
	rs = r * spreadDist;
	us = u * spreadDist;

	VectorMA( fireInfo->muzzleTrace, 8192.0f, fireInfo->forward, end );

	VectorMA( end, rs, fireInfo->right, end );

	VectorMA( end, us, fireInfo->up, end );
}

/*
==============
Bullet_Fire
==============
*/
void Bullet_Fire( weaponParms *fireInfo, gentity_t *self, gentity_t *attacker,
				  float spread, int damage ) {
	vec3_t end;
	int passEntNum;
	int ownerNum;

	Bullet_Endpos( spread, end, fireInfo );

	if ( !self ) {
		ownerNum = ENTITYNUM_WORLD;
		passEntNum = ENTITYNUM_WORLD;
	} else {
		ownerNum = self->s.number;
		passEntNum = self->s.number;
	}

	Bullet_Fire_Extended( passEntNum, attacker, fireInfo->muzzleTrace, end, damage, 0, fireInfo,
						  ownerNum );
}

/*
==============
Bullet_Fire_Extended

A bullet from start to end that ignores passEntNum.  It goes on through glass
and through bodies it does not stop in, ownerNum is the shooter the impact
effects are credited to.
==============
*/
void Bullet_Fire_Extended( int passEntNum, gentity_t *attacker, vec3_t start, vec3_t end,
						   int damage, int depth, const weaponParms *fireInfo, int ownerNum ) {
	trace_t tr;
	gentity_t   *tent;
	gentity_t   *traceEnt;
	gentity_t   *tent2;
	gclient_t   *client;
	vec3_t dir;
	float dot;
	int mod;
	int dflags;
	int teamFlags;

	dflags = 0;

	if ( depth > 12 ) {
		Com_Printf( "Bullet_Fire_Extended: Too many resursions, bullet aborted\n" );
		return;
	}

	if ( fireInfo->weapInfo->rifleBullet ) {
		mod = MOD_RIFLE_BULLET;
		dflags = DAMAGE_PASSTHRU;
	} else {
		mod = MOD_PISTOL_BULLET;
	}

	trap_LocationalTrace( &tr, start, end, passEntNum, MASK_SHOT,
						  fireInfo->weapInfo->rifleBullet ? riflePriorityMap
														  : bulletPriorityMap );

	// let the actors hear it
	if ( attacker && attacker->sentient ) {
		teamFlags = 1 << Sentient_EnemyTeam( attacker->sentient->eTeam );
		Actor_BroadcastPointEvent( attacker, AI_EV_GUNSHOT, teamFlags, start, 0 );
		if ( attacker->client ) {
			Actor_BroadcastLineEvent( attacker, AI_EV_BULLET, teamFlags | ( 1 << attacker->sentient->eTeam ), start, tr.endpos, 0 );
		} else {
			Actor_BroadcastLineEvent( attacker, AI_EV_BULLET, teamFlags, start, tr.endpos, 0 );
		}
	}

	if ( ( ( g_debugBullets.integer & 1 ) && attacker->actor ) || g_debugBullets.integer >= 5 ) {
		tent = G_TempEntity( start, EV_RAILTRAIL );
		VectorCopy( tr.endpos, tent->s.origin2 );
		if ( attacker->sentient && attacker->sentient->eTeam == TEAM_AXIS ) {
			tent->s.dmgFlags = 1;
		}
	}

	G_CheckHitTriggerDamage( attacker, start, tr.endpos, damage, mod );

	traceEnt = &g_entities[tr.entityNum];

	if ( g_debugBullets.integer <= -2 ) {
		vec3_t boxMin, boxMax;

		VectorCopy( traceEnt->r.currentOrigin, boxMin );
		VectorCopy( traceEnt->r.currentOrigin, boxMax );
		VectorAdd( boxMin, traceEnt->r.mins, boxMin );
		VectorAdd( boxMax, traceEnt->r.maxs, boxMax );
		tent = G_TempEntity( boxMin, EV_RAILTRAIL );
		VectorCopy( boxMax, tent->s.origin2 );
		tent->s.dmgFlags = 2;
	}

	// the impact effect is drawn along the reflected shot direction
	VectorSubtract( end, start, dir );
	VectorNormalize( dir );
	dot = DotProduct( dir, tr.normal ) * -2.0f;
	VectorMA( dir, dot, tr.normal, dir );

	if ( !( tr.surfaceFlags & SURF_SKY ) ) {
		if ( !traceEnt->sentient || !attacker->actor || traceEnt->sentient->eTeam != attacker->sentient->eTeam ) {
			if ( traceEnt->sentient && !tr.surfaceFlags ) {
				tr.surfaceFlags = SURF_TYPE_FLESH << SURF_TYPE_SHIFT;
			}
			tent = G_TempEntity( tr.endpos, (int)EV_BULLET_HIT_SMALL + ( fireInfo->weapInfo->rifleBullet != 0 ) );
			tent->s.eventParm = DirToByte( tr.normal );
			tent->s.scale = DirToByte( dir );
			tent->s.surfType = SURF_TYPE( tr.surfaceFlags );
			tent->s.otherEntityNum = ownerNum;

			// the player who was hit gets his own effect
			if ( traceEnt->client ) {
				tent2 = G_TempEntity( tr.endpos, (int)EV_BULLET_HIT_CLIENT_SMALL + ( fireInfo->weapInfo->rifleBullet != 0 ) );
				tent2->s.surfType = SURF_TYPE( tr.surfaceFlags );
				tent2->s.otherEntityNum = ownerNum;
				tent2->r.svFlags = SVF_SINGLECLIENT;
				tent2->r.singleClient = traceEnt->client->ps.clientNum;
				tent->r.svFlags |= SVF_NOTSINGLECLIENT;
				tent->r.singleClient = traceEnt->client->ps.clientNum;
			}
		}
	}

	if ( tr.contents & CONTENTS_GLASS ) {
		vec3_t fwd;
		float fwdDot;
		float scale;

		// come out the far side, further along the more oblique the hit was
		VectorSubtract( end, start, fwd );
		VectorNormalize( fwd );
		fwdDot = -_DotProduct( fwd, tr.normal );
		if ( fwdDot >= 0.125f ) {
			scale = 0.25f / fwdDot;
		} else {
			scale = 0;
		}
		VectorMA( tr.endpos, scale, fwd, start );
		Bullet_Fire_Extended( passEntNum, attacker, start, end, damage, depth + 1, fireInfo, ownerNum );
		return;
	}

	if ( !traceEnt->takedamage ) {
		return;
	}

	// an actor shooting from a vehicle goes through it
	if ( attacker->actor && attacker->tagInfo && attacker->tagInfo->parent == traceEnt ) {
		G_DPrintf( "^3AI Shooting through vehicle\n" );
		Bullet_Fire_Extended( traceEnt->s.number, attacker, tr.endpos, end, damage, depth + 1,
							  fireInfo, ownerNum );
		return;
	}

	if ( traceEnt->sentient && attacker->actor
		 && traceEnt->sentient->eTeam == attacker->sentient->eTeam ) {
		G_DPrintf( "^3Ignoring AI shooting teammate\n" );
		Bullet_Fire_Extended( traceEnt->s.number, attacker, tr.endpos, end, damage, depth + 1,
							  fireInfo, ownerNum );
		return;
	}

	// a shot that only grazes the side of a player goes on past him
	client = traceEnt->client;
	if ( client ) {
		vec3_t delta;
		vec3_t right;
		float dist;

		VectorSubtract( tr.endpos, client->ps.origin, delta );
		right[0] = fireInfo->forward[1];
		right[1] = -fireInfo->forward[0];
		right[2] = 0;
		VectorNormalize( right );
		dist = _DotProduct( right, delta );

		if ( g_debugBullets.integer >= 5 ) {
			vec3_t pos;

			pos[0] = client->ps.origin[0];
			pos[1] = client->ps.origin[1];
			pos[2] = tr.endpos[2];
			tent = G_TempEntity( pos, EV_RAILTRAIL );
			VectorSet( tent->s.origin2, 8, 0, 0 );
			tent->s.dmgFlags = 5;
		}

		if ( PM_FloatAbs( dist ) > 8 ) {
			Bullet_Fire_Extended( traceEnt->s.number, attacker, tr.endpos, end, damage, depth + 1,
								  fireInfo, ownerNum );
			return;
		}
	}

	G_Damage( traceEnt, attacker, attacker, fireInfo->forward, tr.endpos, damage, dflags,
			  mod, tr.partGroup );

	// a rifle round carries half its damage out the back of a body
	if ( traceEnt->sentient && ( dflags & DAMAGE_PASSTHRU ) && damage / 2 > 0 ) {
		Bullet_Fire_Extended( traceEnt->s.number, attacker, tr.endpos, end, damage / 2, depth + 1,
							  fireInfo, ownerNum );
	}
}

/*
==============
weapon_grenadelauncher_fire
==============
*/
gentity_t *weapon_grenadelauncher_fire( gentity_t *self, int weapon,
										const weaponParms *fireInfo ) {
	gentity_t   *grenade;
	vec3_t dir;
	float dot;

	dir[0] = fireInfo->weapInfo->projectileSpeed * fireInfo->forward[0];
	dir[1] = fireInfo->weapInfo->projectileSpeed * fireInfo->forward[1];
	dir[2] = fireInfo->weapInfo->projectileSpeed * fireInfo->forward[2]
			 + fireInfo->weapInfo->projectileSpeedUp;

	grenade = fire_grenade( self, fireInfo->muzzleTrace, dir, weapon, 5000 );

	// add whatever the thrower's own velocity contributes along the throw
	VectorNormalize( dir );
	dot = DotProduct( dir, self->client->ps.velocity );
	grenade->s.pos.trDelta[0] += dir[0] * dot;
	grenade->s.pos.trDelta[1] += dir[1] * dot;
	grenade->s.pos.trDelta[2] += dot * dir[2];

	return grenade;
}

/*
==============
Weapon_RocketLauncher_Fire
==============
*/
void Weapon_RocketLauncher_Fire( gentity_t *ent, const weaponParms *fireInfo, float spread ) {
	vec3_t dir;
	vec3_t start;
	float r, u;
	float spreadDist;
	float rs, us;

	spreadDist = (float)( tan( DEG2RAD( spread ) ) ) * 16.0f;
	gunrandom( &r, &u );
	rs = r * spreadDist;
	us = u * spreadDist;

	VectorScale( fireInfo->forward, 16.0f, dir );

	VectorMA( dir, rs, fireInfo->right, dir );

	VectorMA( dir, us, fireInfo->up, dir );

	VectorNormalize( dir );

	VectorCopy( fireInfo->muzzleTrace, start );
	fire_rocket( ent, start, dir );

	if ( ent->client ) {
		ent->client->ps.velocity[0] -= fireInfo->forward[0] * 64.0f;
		ent->client->ps.velocity[1] -= fireInfo->forward[1] * 64.0f;
		ent->client->ps.velocity[2] -= fireInfo->forward[2] * 64.0f;
	}
}

qboolean LogAccuracyHit( gentity_t *target, gentity_t *attacker ) {
	if ( !target->takedamage ) {
		return qfalse;
	}

	if ( target == attacker ) {
		return qfalse;
	}

	if ( !target->client ) {
		return qfalse;
	}
	if ( !attacker->client ) {
		return qfalse;
	}

	if ( target->client->ps.stats[STAT_HEALTH] <= 0 ) {
		return qfalse;
	}

	return qtrue;
}

/*
===============
CalcMuzzlePoint

set muzzle location relative to pivoting eye
===============
*/
void CalcMuzzlePoint( gentity_t *ent, vec3_t muzzlePoint ) {
	VectorCopy( ent->r.currentOrigin, muzzlePoint );
	muzzlePoint[2] += ent->client->ps.viewHeightCurrent;
	G_AddLean( ent, muzzlePoint );

	VectorAdd( muzzlePoint, ent->client->vGunOffset, muzzlePoint );
}

void CalcMuzzlePoints( weaponParms *fireInfo, gentity_t *ent ) {
	vec3_t angles;

	angles[2] = ent->client->ps.viewangles[ROLL];
	angles[0] = ent->client->fGunPitch;
	angles[1] = ent->client->fGunYaw;

	AngleVectors( angles, fireInfo->forward, fireInfo->right, fireInfo->up );
	CalcMuzzlePoint( ent, fireInfo->muzzleTrace );
}

/*
===============
FireWeapon
===============
*/
void FireWeapon( gentity_t *ent ) {
	weaponParms fireInfo;
	float spread;
	float spreadFrac;
	float minSpread;

	if ( ( ent->client->ps.eFlags & ( EF_TURRET_ACTIVE | EF_VEHICLE_ACTIVE ) ) && ent->active ) {
		return;
	}

	fireInfo.weapInfo = BG_GetInfoForWeapon( ent->s.weapon );

	CalcMuzzlePoints( &fireInfo, ent );

	spreadFrac = ent->client->currentAimSpreadScale;
	if ( ent->client->ps.fWeaponPosFrac == 1.0f ) {
		spread = ( fireInfo.weapInfo->hipSpreadMax - fireInfo.weapInfo->adsSpread )
				 * spreadFrac + fireInfo.weapInfo->adsSpread;
	} else {
		minSpread = BG_GetMinSpreadForWeapon( level.time, &ent->client->ps, ent->s.weapon );
		spread = ( fireInfo.weapInfo->hipSpreadMax - minSpread ) * spreadFrac + minSpread;
	}

	if ( fireInfo.weapInfo->weaponType == WEAPTYPE_BULLET ) {
		Bullet_Fire( &fireInfo, ent, ent, spread, fireInfo.weapInfo->damage );
	} else if ( fireInfo.weapInfo->weaponType == WEAPTYPE_GRENADE ) {
		weapon_grenadelauncher_fire( ent, ent->s.weapon, &fireInfo );
	} else if ( fireInfo.weapInfo->weaponType == WEAPTYPE_PROJECTILE ) {
		Weapon_RocketLauncher_Fire( ent, &fireInfo, spread );
	} else {
		G_Error( "Unknown weapon type %i for %s\n", fireInfo.weapInfo->weaponType,
				 fireInfo.weapInfo->szInternalName );
	}
}

/*
===============
FireWeaponMelee
===============
*/
void FireWeaponMelee( gentity_t *ent ) {
	weaponParms fireInfo;

	if ( ( ent->client->ps.eFlags & ( EF_TURRET_ACTIVE | EF_VEHICLE_ACTIVE ) ) && ent->active ) {
		return;
	}

	fireInfo.weapInfo = BG_GetInfoForWeapon( ent->s.weapon );

	AngleVectors( ent->client->ps.viewangles, fireInfo.forward, fireInfo.right, fireInfo.up );
	CalcMuzzlePoint( ent, fireInfo.muzzleTrace );

	Weapon_Melee( &fireInfo, ent );
}
