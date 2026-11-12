// g_missile.cpp -- grenade and rocket movement, bouncing and impacts

#include "g_local.h"

/* entityState_t.eFlags */
#define EF_BOUNCE                   0x01000000
#define EF_BOUNCE_HALF              0x02000000

/* set by fire_rocket */
#define EF_ROCKET                   0x00010000

/* entityShared_t.svFlags a live missile is spawned with */
#define SVF_MISSILE                 ( SVF_USE_CURRENT_ORIGIN | SVF_BROADCAST )

#define MASK_MISSILESHOT            0x0280E091

/*
================
G_MissileLandAngles

The angles of the missile at the moment of impact.  forceAngles is set when it
has come to rest, otherwise the pitch spin is changed for the bounce.
================
*/
void G_MissileLandAngles( gentity_t *ent, trace_t *trace, vec3_t angles, qboolean forceAngles ) {
	int impactTime;
	float landPitch;
	float pitchDelta;
	float pitchDeltaAbs;

	impactTime = level.previousTime
				 + (int)( ( level.time - level.previousTime ) * trace->fraction );
	BG_EvaluateTrajectory( &ent->s.apos, impactTime, angles );

	if ( trace->normal[2] > 0.1f ) {
		landPitch = PitchForYawOnNormal( angles[1], trace->normal );
		pitchDelta = AngleSubtract( landPitch, angles[0] );
		pitchDeltaAbs = fabs( pitchDelta );

		if ( !forceAngles ) {
			VectorCopy( angles, ent->s.apos.trBase );
			ent->s.apos.trTime = impactTime;
			if ( pitchDeltaAbs < 80.0f ) {
				ent->s.apos.trDelta[0] = ent->s.apos.trDelta[0] * ( rand() / 32768.0f * 0.3f + 0.85f ) * -1.0f;
			} else {
				ent->s.apos.trDelta[0] *= rand() / 32768.0f * 0.3f + 0.85f;
			}
		}

		angles[0] = AngleNormalize180( angles[0] );
		if ( forceAngles || pitchDeltaAbs < 45.0f ) {
			// upside down, half a turn further
			if ( fabs( angles[0] ) > 90.0 ) {
				angles[0] = SHORT2ANGLE( (int)( landPitch * ( 65536.0f / 360.0f ) + 32768.0f ) & 65535 );
			} else {
				angles[0] = AngleNormalize360( landPitch );
			}
		} else if ( pitchDeltaAbs < 80.0f ) {
			angles[0] = AngleNormalize360( angles[0] + pitchDelta * 0.25f );
		} else {
			angles[0] = AngleNormalize360( angles[0] );
		}
	} else if ( !forceAngles ) {
		ent->s.apos.trDelta[0] = AngleNormalize360( ( rand() & 0x7F ) - 0x3F
													+ ent->s.apos.trDelta[0] );
	}
}

/*
================
G_BounceMissile

Returns qtrue when the bounce was hard enough to be heard.
================
*/
qboolean G_BounceMissile( gentity_t *ent, trace_t *trace ) {
	vec3_t velocity;
	vec3_t delta;
	vec3_t nudge;
	vec3_t angles;
	float dot;
	float speed;
	int inWater;
	int impactTime;

	inWater = trap_PointContents( ent->r.currentOrigin, -1, CONTENTS_WATER );

	impactTime = level.previousTime
				 + (int)( ( level.time - level.previousTime ) * trace->fraction );
	BG_EvaluateTrajectoryDelta( &ent->s.pos, impactTime, velocity );

	// reflect the velocity on the trace plane
	dot = DotProduct( velocity, trace->normal );
	VectorMA( velocity, -2 * dot, trace->normal, ent->s.pos.trDelta );

	if ( trace->normal[2] > 0.7 ) {
		ent->s.groundEntityNum = trace->entityNum;
	}

	if ( ent->s.eFlags & EF_BOUNCE_HALF ) {
		if ( inWater || ( trace->contents & ( CONTENTS_BODY | CONTENTS_NOSTUCK_MASK ) ) ) {
			VectorScale( ent->s.pos.trDelta, 0.125f, ent->s.pos.trDelta );
		} else if ( ent->s.eFlags & EF_BOUNCE ) {
			// both flags marked, do a third type of bounce
			VectorScale( ent->s.pos.trDelta, 0.5f, ent->s.pos.trDelta );
		} else {
			VectorScale( ent->s.pos.trDelta, 0.5f, ent->s.pos.trDelta );
		}

		// check for stop
		if ( trace->normal[2] > 0.7 ) {
			speed = VectorLength( ent->s.pos.trDelta );
			if ( speed < 20 ) {
				G_SetOrigin( ent, ent->r.currentOrigin );
				G_MissileLandAngles( ent, trace, angles, qtrue );
				G_SetAngle( ent, angles );
				return qfalse;
			}
		}
	}

	VectorScale( trace->normal, 0.1f, nudge );
	if ( nudge[2] > 0 ) {
		nudge[2] = 0;
	}
	VectorAdd( ent->r.currentOrigin, nudge, ent->r.currentOrigin );
	VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );
	ent->s.pos.trTime = level.time;

	G_MissileLandAngles( ent, trace, angles, qfalse );
	VectorCopy( angles, ent->s.apos.trBase );
	ent->s.apos.trTime = level.time;

	Actor_GrenadeBounced( ent, &level.gentities[trace->entityNum] );

	if ( inWater ) {
		return qfalse;
	}

	VectorSubtract( ent->s.pos.trDelta, velocity, delta );
	return VectorLength( delta ) > 100;
}

/*
================
G_MissileImpact

The missile hit something: bounce it, or blow it up.  oldOrigin is where it
was at the start of this frame, for the molotov's splash direction.
================
*/
void G_MissileImpact( gentity_t *ent, trace_t *trace, vec3_t impactDir, vec3_t oldOrigin ) {
	const weaponFileInfo_t *weapDef;
	gentity_t   *other;
	gentity_t   *attacker;
	qboolean hitClient;
	vec3_t velocity;
	vec3_t dir;
	float dot;

	hitClient = qfalse;
	other = &g_entities[trace->entityNum];
	weapDef = BG_GetInfoForWeapon( ent->s.weapon );

	if ( ent->methodOfDeath != MOD_GRENADE && ent->r.ownerNum != ENTITYNUM_NONE ) {
		Actor_BroadcastLineEvent( &g_entities[ent->r.ownerNum], AI_EV_PROJECTILE_IMPACT, 0,
								  g_entities[ent->r.ownerNum].s.pos.trBase, trace->endpos, 0 );
	}

	// bouncing missiles that hit something they cannot hurt just bounce
	if ( !other->takedamage && ( ent->s.eFlags & ( EF_BOUNCE | EF_BOUNCE_HALF ) ) ) {
		if ( G_BounceMissile( ent, trace ) && !trace->startsolid ) {
			if ( ent->classname == scr_const.flamebarrel ) {
				G_AddEvent( ent, EV_FLAMEBARREL_BOUNCE, 0 );
			} else {
				G_AddEvent( ent, EV_GRENADE_BOUNCE, SURF_TYPE( trace->surfaceFlags ) );
			}
		}
		if ( !weapDef->projImpactExplode ) {
			return;
		}
	}

	if ( other->takedamage ) {
		if ( ent->damage ) {
			if ( LogAccuracyHit( other, &g_entities[ent->r.ownerNum] ) ) {
				hitClient = qtrue;
			}

			BG_EvaluateTrajectoryDelta( &ent->s.pos, level.time, velocity );
			if ( VectorLength( velocity ) == 0 ) {
				velocity[2] = 1;        // stepped on a grenade
			}

			if ( ent->r.ownerNum != ENTITYNUM_NONE ) {
				attacker = &g_entities[ent->r.ownerNum];
			} else {
				attacker = NULL;
			}

			G_Damage( other, ent, attacker, velocity, ent->r.currentOrigin, ent->damage,
					  0, ent->methodOfDeath, HITLOC_NONE );
		}

		if ( !weapDef->projImpactExplode ) {
			G_BounceMissile( ent, trace );
			return;
		}
	}

	if ( ent->damage ) {
		if ( ent->r.ownerNum != ENTITYNUM_NONE ) {
			attacker = &g_entities[ent->r.ownerNum];
		} else {
			attacker = &g_entities[ENTITYNUM_WORLD];
		}
		G_CheckHitTriggerDamage( attacker, ent->r.currentOrigin, trace->endpos,
								 ent->damage, ent->methodOfDeath );
	}

	// a hit on flesh or on a tagged part leaves no impact mark
	hitClient = ( hitClient || trace->partName );

	if ( weapDef->projExplosionType == WEAPPROJEXP_GRENADE ) {
		G_AddEvent( ent, EV_GRENADE_EXPLODE, DirToByte( trace->normal ) );
	} else if ( weapDef->projExplosionType == WEAPPROJEXP_ROCKET ) {
		G_AddEvent( ent, (int)EV_ROCKET_EXPLODE + ( hitClient != 0 ), DirToByte( trace->normal ) );
	} else if ( weapDef->projExplosionType == WEAPPROJEXP_MOLOTOV ) {
		G_AddEvent( ent, (int)EV_MOLOTOV_EXPLODE + ( hitClient != 0 ), DirToByte( trace->normal ) );
		if ( trace->fraction < 1.0f ) {
			// the splash goes off along the reflection of the flight
			VectorSubtract( ent->r.currentOrigin, oldOrigin, dir );
			VectorNormalize( dir );
			dot = dir[0] * trace->normal[0] + ( dir[1] * trace->normal[1] + dir[2] * trace->normal[2] );
			VectorMA( dir, -2 * dot, trace->normal, dir );
		} else {
			VectorCopy( trace->normal, dir );
		}
		ent->s.scale = DirToByte( dir );
	} else {
		G_AddEvent( ent, (int)EV_CUSTOM_EXPLODE + ( hitClient != 0 ), DirToByte( trace->normal ) );
	}

	ent->s.surfType = SURF_TYPE( trace->surfaceFlags );
	ent->r.eventFlags |= FREE_AFTER_EVENT;
	ent->s.eType = ET_GENERAL;

	G_SetOrigin( ent, trace->endpos );

	if ( ent->splashDamage ) {
		G_RadiusDamage( trace->endpos, ent->parent, ent->splashDamage,
						ent->splashMinDamage, ent->splashRadius, other,
						ent->splashMethodOfDeath );
	}

	trap_LinkEntity( ent );
}

/*
==============
Concussive_think
==============
*/
void Concussive_think( gentity_t *ent ) {
	gentity_t   *player;
	vec3_t delta;
	vec3_t dir;
	vec3_t kvel;

	if ( level.time > ent->delay ) {
		ent->think = THINK_FREEENTITY;
	}
	ent->nextthink = level.time + 100;

	player = G_Find( NULL, FOFS( classname ), scr_const.player );
	if ( !player ) {
		return;
	}

	VectorSubtract( player->r.currentOrigin, ent->r.currentOrigin, delta );
	if ( VectorLength( delta ) > 512 ) {
		return;
	}

	// shake the player
	VectorSet( dir, 0, 0, 1 );
	VectorScale( dir, 24, kvel );
	VectorAdd( player->client->ps.velocity, kvel, player->client->ps.velocity );

	if ( !player->client->ps.pm_time ) {
		player->client->ps.pm_time = 50;
		player->client->ps.pm_flags |= PMF_TIME_KNOCKBACK;
	}
}

/*
==============
Concussive_fx
	shake the player
	caused by explosives (grenades/dynamite/etc.)
==============
*/
void Concussive_fx( void ) {
}

/*
================
G_ExplodeMissile

Explode a missile without an impact
================
*/
void G_ExplodeMissile( gentity_t *ent ) {
	const weaponFileInfo_t *weapDef;
	gentity_t   *holder;
	vec3_t origin;
	vec3_t oldOrigin;
	vec3_t end;
	vec3_t dir;
	trace_t tr;
	float tagMatrix[4][4];
	int boneIndex;
	int splashDamage;
	float dot;

	VectorCopy( ent->r.currentOrigin, oldOrigin );
	weapDef = BG_GetInfoForWeapon( ent->s.weapon );

	holder = ent->activator;
	if ( holder && holder->actor && ( ent->r.svFlags & SVF_NOCLIENT ) ) {
		// still in an actor's hand: go off at the hand
		boneIndex = trap_DObjGetBoneIndex( holder, "tag_weapon_right" );
		if ( boneIndex >= 0 ) {
			G_DObjGetWorldBoneIndexMatrix( holder, boneIndex, tagMatrix[0] );
		}
		G_SetOrigin( ent, tagMatrix[3] );
		ent->r.svFlags &= ~SVF_NOCLIENT;
		G_EntDetach( ent->activator, weapDef->worldModel, "tag_weapon_right" );
	} else {
		BG_EvaluateTrajectory( &ent->s.pos, level.time, origin );
		G_SetOrigin( ent, origin );
	}

	Actor_DissociateGrenade( ent );

	ent->s.eType = ET_GENERAL;
	ent->s.eFlags |= EF_NODRAW;
	ent->flags |= FL_NODRAW;
	ent->r.svFlags |= SVF_BROADCAST;

	if ( ent->classname == scr_const.flamebarrel ) {
		ent->r.eventFlags |= FREE_AFTER_EVENT;
	} else {
		// find the surface underneath so the explosion mark picks the right decal
		VectorCopy( ent->r.currentOrigin, end );
		end[2] -= 16;
		trap_Trace( &tr, ent->r.currentOrigin, vec3_origin, vec3_origin, end, ent->s.number, MASK_SOLID );

		if ( weapDef->projExplosionType == WEAPPROJEXP_GRENADE ) {
			G_AddEvent( ent, EV_GRENADE_EXPLODE, DirToByte( tr.normal ) );
		} else if ( weapDef->projExplosionType == WEAPPROJEXP_ROCKET ) {
			G_AddEvent( ent, EV_ROCKET_EXPLODE, DirToByte( tr.normal ) );
		} else if ( weapDef->projExplosionType == WEAPPROJEXP_MOLOTOV ) {
			G_AddEvent( ent, EV_MOLOTOV_EXPLODE, DirToByte( tr.normal ) );
			if ( tr.fraction < 1.0f ) {
				VectorSubtract( ent->r.currentOrigin, oldOrigin, dir );
				VectorNormalize( dir );
				dot = DotProduct( tr.normal, dir ) * -2;
				VectorMA( dir, dot, tr.normal, dir );
			} else {
				VectorCopy( tr.normal, dir );
			}
			ent->s.scale = DirToByte( dir );
		} else {
			G_AddEvent( ent, EV_CUSTOM_EXPLODE, DirToByte( tr.normal ) );
		}

		if ( trap_PointContents( ent->r.currentOrigin, -1, CONTENTS_WATER ) ) {
			ent->s.surfType = SURF_TYPE_WATER;
		} else {
			ent->s.surfType = SURF_TYPE( tr.surfaceFlags );
		}

		ent->r.eventFlags |= FREE_AFTER_EVENT;

		splashDamage = ent->splashDamage;
		if ( splashDamage ) {
			G_RadiusDamage( ent->r.currentOrigin, ent->parent, splashDamage, ent->splashMinDamage,
							ent->splashRadius, ent, ent->splashMethodOfDeath );
		}
	}

	trap_LinkEntity( ent );
}

void G_MissileDie( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage,
				   int mod, int weapon, const float *dir, int hitLoc ) {
	if ( inflictor == self ) {
		return;
	}

	self->takedamage = qfalse;
	self->think = THINK_EXPLODEMISSILE;
	self->nextthink = level.time + 10;
}

/*
================
G_RunMissile
================
*/
void G_RunMissile( gentity_t *ent ) {
	vec3_t origin;
	vec3_t end;
	vec3_t dir;
	trace_t tr;
	gentity_t   *tent;
	int hitNum;
	int contents;

	if ( ent->methodOfDeath == MOD_GRENADE ) {
		// tell the actors about it every half second
		if ( level.time - ent->timestamp >= 500 ) {
			Actor_BroadcastPointEvent( ent, AI_EV_GRENADE_PING, -1, ent->r.currentOrigin, 0 );
			ent->timestamp = level.time;
		}
	} else {
		Actor_BroadcastPointEvent( ent, AI_EV_PROJECTILE_PING, -1, ent->r.currentOrigin, 0 );
	}

	VectorCopy( ent->r.currentOrigin, origin );

	// get the current position
	BG_EvaluateTrajectory( &ent->s.pos, level.time, end );

	VectorSubtract( end, ent->r.currentOrigin, dir );
	if ( VectorNormalize( dir ) < 0.001f ) {
		G_RunThink( ent );
		return;
	}

	// a fast-falling missile also collides with the water surface, so it can
	// raise a splash before it carries on underneath
	if ( fabs( ent->s.pos.trDelta[2] ) > 30.0
		 && !trap_PointContents( ent->r.currentOrigin, -1, CONTENTS_WATER ) ) {
		trap_LocationalTrace( &tr, ent->r.currentOrigin, end, ent->r.ownerNum,
							  ent->clipmask | CONTENTS_WATER, bulletPriorityMap );
	} else {
		trap_LocationalTrace( &tr, ent->r.currentOrigin, end, ent->r.ownerNum,
							  ent->clipmask, bulletPriorityMap );
	}

	if ( ( tr.surfaceFlags & ( SURF_TYPE_MASK << SURF_TYPE_SHIFT ) )
		 == ( SURF_TYPE_WATER << SURF_TYPE_SHIFT ) ) {
		VectorNormalize2( ent->s.pos.trDelta, dir );
		if ( dir[2] < 0 ) {
			dir[2] *= -1.0f;
		}

		tent = G_TempEntity( ent->r.currentOrigin, EV_BULLET_HIT_SMALL );
		tent->s.eventParm = DirToByte( tr.normal );
		tent->s.scale = DirToByte( dir );
		tent->s.surfType = SURF_TYPE( tr.surfaceFlags );
		tent->s.otherEntityNum = ent->s.number;

		// and now for real
		trap_LocationalTrace( &tr, ent->r.currentOrigin, end, ent->r.ownerNum,
							  ent->clipmask, bulletPriorityMap );
	}

	// a grenade is allowed through anything flagged for it
	if ( ent->methodOfDeath == MOD_GRENADE ) {
		hitNum = tr.entityNum;
		if ( g_entities[hitNum].flags & FL_NO_GRENADE_BOUNCE ) {
			contents = g_entities[hitNum].r.contents;
			g_entities[hitNum].r.contents = 0;
			trap_LocationalTrace( &tr, ent->r.currentOrigin, end, ent->r.ownerNum,
								  ent->clipmask, bulletPriorityMap );
			g_entities[hitNum].r.contents = contents;
		}
	}

	if ( g_debugBullets.integer >= 5 ) {
		tent = G_TempEntity( ent->r.currentOrigin, EV_RAILTRAIL );
		VectorCopy( tr.endpos, tent->s.origin2 );
	}

	VectorCopy( tr.endpos, ent->r.currentOrigin );
	if ( tr.startsolid ) {
		tr.fraction = 0;
	}

	// a resting bouncer is dropped onto whatever is under it
	if ( ( ent->s.eFlags & ( EF_BOUNCE | EF_BOUNCE_HALF ) )
		 && ( tr.fraction == 1.0f || ( tr.fraction < 1.0f && tr.normal[2] > 0.7f ) ) ) {
		VectorCopy( ent->r.currentOrigin, end );
		end[2] -= 1.5f;
		trap_LocationalTrace( &tr, ent->r.currentOrigin, end, ent->r.ownerNum,
							  ent->clipmask, bulletPriorityMap );
		if ( tr.fraction != 1.0f ) {
			ent->s.pos.trBase[2] += ( tr.endpos[2] + 1.5f ) - ent->r.currentOrigin[2];
			VectorCopy( tr.endpos, ent->r.currentOrigin );
			ent->r.currentOrigin[2] += 1.5f;
		}
	}

	trap_LinkEntity( ent );

	if ( ent->methodOfDeath == MOD_GRENADE ) {
		G_GrenadeTouchTriggerDamage( ent, origin, ent->r.currentOrigin, ent->splashDamage,
									 MOD_GRENADE );
	}

	if ( tr.fraction != 1.0f ) {
		if ( tr.surfaceFlags & SURF_NOIMPACT ) {
			G_FreeEntity( ent );
			return;
		}

		G_MissileImpact( ent, &tr, dir, origin );
		if ( ent->s.eType != ET_MISSILE ) {
			// the missile exploded and turned into something else
			return;
		}
	} else if ( VectorLength( ent->s.pos.trDelta ) != 0 ) {
		ent->s.groundEntityNum = ENTITYNUM_NONE;
	}

	G_RunThink( ent );
}

/*
================
G_PredictBounceMissile

G_BounceMissile on a copy of the trajectory, for G_PredictMissile.
================
*/
void G_PredictBounceMissile( gentity_t *ent, trajectory_t *pos, trace_t *trace, int hitTime ) {
	vec3_t velocity;
	vec3_t origin;
	vec3_t nudge;
	float dot;

	BG_EvaluateTrajectory( pos, hitTime, origin );
	BG_EvaluateTrajectoryDelta( pos, hitTime, velocity );

	// reflect the velocity on the trace plane
	dot = DotProduct( velocity, trace->normal );
	VectorMA( velocity, -2 * dot, trace->normal, pos->trDelta );

	if ( ent->s.eFlags & EF_BOUNCE_HALF ) {
		if ( ent->s.eFlags & EF_BOUNCE ) {
			// both flags marked, do a third type of bounce
			VectorScale( pos->trDelta, 0.5f, pos->trDelta );
		} else {
			VectorScale( pos->trDelta, 0.5f, pos->trDelta );
		}

		// check for stop
		if ( trace->normal[2] > 0.7f && VectorLength( pos->trDelta ) < 20 ) {
			VectorCopy( trace->endpos, pos->trBase );
			pos->trType = TR_STATIONARY;
			pos->trTime = 0;
			pos->trDuration = 0;
			VectorClear( pos->trDelta );
			return;
		}
	}

	VectorScale( trace->normal, 0.1f, nudge );
	if ( nudge[2] > 0 ) {
		nudge[2] = 0;
	}
	VectorAdd( origin, nudge, pos->trBase );
	pos->trTime = hitTime;
}

/*
================
G_PredictMissile

Runs the missile forward for up to duration msec without moving it.  Returns
the time it would come to rest or explode, and where, or 0 if it would be
removed on the way.
================
*/
int G_PredictMissile( gentity_t *ent, int duration, vec3_t endPos, qboolean allowBounce,
					  int *explodeTime ) {
	trajectory_t pos;
	gentity_t backup;
	vec3_t origin;
	vec3_t end;
	trace_t tr;
	int time;
	int hitTime;

	pos = ent->s.pos;
	BG_EvaluateTrajectory( &pos, level.time, origin );
	backup = *ent;
	*explodeTime = ent->nextthink;

	for ( time = level.time + 100 ; time < level.time + duration ; time += 100 ) {
		BG_EvaluateTrajectory( &pos, time, end );
		trap_LocationalTrace( &tr, origin, end, ent->r.ownerNum, ent->clipmask, bulletPriorityMap );
		VectorCopy( tr.endpos, origin );

		if ( tr.startsolid ) {
			*ent = backup;
			return 0;
		}

		if ( tr.fraction == 1.0f || ( tr.fraction < 1.0f && tr.normal[2] > 0.7f ) ) {
			// in the air or on flat ground: keep going until it rests on something
			VectorCopy( origin, end );
			end[2] -= 1.5f;
			trap_LocationalTrace( &tr, origin, end, ent->r.ownerNum, ent->clipmask, bulletPriorityMap );
			if ( tr.fraction == 1.0f ) {
				continue;
			}
			pos.trBase[2] += ( tr.endpos[2] + 1.5f ) - origin[2];
			VectorCopy( tr.endpos, origin );
			origin[2] += 1.5f;
		}

		if ( tr.surfaceFlags & SURF_NOIMPACT ) {
			*ent = backup;
			return 0;
		}

		if ( allowBounce && ( ent->s.eFlags & ( EF_BOUNCE | EF_BOUNCE_HALF ) ) ) {
			hitTime = time - (int)( tr.fraction * -100.0f ) - 100;
			G_PredictBounceMissile( ent, &pos, &tr, hitTime );
			pos.trTime = time;
			if ( pos.trType != TR_STATIONARY ) {
				continue;
			}
		}

		*explodeTime = time;
		break;
	}

	VectorCopy( origin, endPos );
	*ent = backup;

	if ( allowBounce && ( ent->s.eFlags & ( EF_BOUNCE | EF_BOUNCE_HALF ) ) ) {
		return ent->nextthink;
	}

	return time;
}

/*
=================
fire_grenade

The grenade explodes fuseTime msec from now, unless the thrower cooked it.
=================
*/
gentity_t *fire_grenade( gentity_t *self, const vec3_t start, const vec3_t dir, int weapon,
						 int fuseTime ) {
	gentity_t   *grenade;
	const weaponFileInfo_t  *weapInfo;

	grenade = G_Spawn();

	if ( self->client && self->client->ps.grenadeTimeLeft ) {
		grenade->nextthink = level.time + self->client->ps.grenadeTimeLeft;
		self->client->ps.grenadeTimeLeft = 0;       // reset the grenade timer
	} else {
		grenade->nextthink = level.time + fuseTime;
	}

	grenade->think = THINK_EXPLODEMISSILE;
	grenade->s.eType = ET_MISSILE;
	grenade->r.svFlags = SVF_MISSILE;
	grenade->s.weapon = weapon;
	grenade->r.ownerNum = self->s.number;
	grenade->parent = self;

	weapInfo = BG_GetInfoForWeapon( weapon );
	Scr_SetString( &grenade->classname, scr_const.grenade );

	grenade->damage = weapInfo->damage;
	grenade->splashDamage = weapInfo->explosionInnerDamage;
	grenade->splashMinDamage = weapInfo->explosionOuterDamage;
	grenade->splashRadius = weapInfo->explosionRadius;
	grenade->methodOfDeath = MOD_GRENADE;
	grenade->splashMethodOfDeath = MOD_GRENADE_SPLASH;
	grenade->s.eFlags = EF_BOUNCE | EF_BOUNCE_HALF;
	grenade->clipmask = MASK_MISSILESHOT;

	grenade->s.pos.trType = TR_GRAVITY;
	grenade->s.pos.trTime = level.time;
	VectorCopy( start, grenade->s.pos.trBase );
	VectorCopy( dir, grenade->s.pos.trDelta );

	grenade->s.apos.trType = TR_LINEAR;
	grenade->s.apos.trTime = level.time;
	vectoangles( dir, grenade->s.apos.trBase );
	grenade->s.apos.trBase[0] = AngleNormalize360( grenade->s.apos.trBase[0] - 120 );
	grenade->s.apos.trDelta[0] = flrand( -45, 45 ) + 720;
	grenade->s.apos.trDelta[1] = 0;
	grenade->s.apos.trDelta[2] = flrand( -45, 45 ) + 360;

	VectorCopy( start, grenade->r.currentOrigin );
	VectorCopy( grenade->s.apos.trBase, grenade->r.currentAngles );

	G_SetModel( grenade, weapInfo->projectileModel );
	G_DObjUpdate( grenade );

	return grenade;
}

/*
=================
fire_rocket
=================
*/
gentity_t *fire_rocket( gentity_t *self, const vec3_t start, vec3_t dir ) {
	gentity_t   *bolt;
	const weaponFileInfo_t  *weapInfo;

	VectorNormalize( dir );

	weapInfo = BG_GetInfoForWeapon( self->s.weapon );

	bolt = G_Spawn();
	Scr_SetString( &bolt->classname, scr_const.rocket );
	bolt->nextthink = level.time + 30000;
	bolt->think = THINK_EXPLODEMISSILE;
	bolt->s.eType = ET_MISSILE;
	bolt->r.svFlags = SVF_MISSILE;
	bolt->s.eFlags |= EF_ROCKET;
	bolt->s.weapon = self->s.weapon;
	bolt->r.ownerNum = self->s.number;
	bolt->parent = self;
	bolt->damage = weapInfo->damage;
	bolt->splashDamage = weapInfo->explosionInnerDamage;
	bolt->splashMinDamage = weapInfo->explosionOuterDamage;
	bolt->splashRadius = weapInfo->explosionRadius;
	bolt->methodOfDeath = MOD_PROJECTILE;
	bolt->splashMethodOfDeath = MOD_PROJECTILE_SPLASH;
	bolt->clipmask = MASK_MISSILESHOT;

	bolt->s.pos.trType = TR_LINEAR;
	bolt->s.pos.trTime = level.time - 50;       // move a bit on the very first frame
	VectorCopy( start, bolt->s.pos.trBase );
	VectorScale( dir, weapInfo->projectileSpeed, bolt->s.pos.trDelta );

	VectorCopy( start, bolt->r.currentOrigin );

	vectoangles( dir, bolt->r.currentAngles );
	G_SetAngle( bolt, bolt->r.currentAngles );

	if ( weapInfo->projectileModel[0] ) {
		bolt->model = G_ModelIndex( weapInfo->projectileModel );
	} else {
		bolt->model = 0;
	}
	G_DObjUpdate( bolt );

	return bolt;
}
