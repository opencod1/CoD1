// g_trigger.cpp -- trigger entities; a trigger notifies its script object
// (G_Trigger) instead of firing targets

#include "g_local.h"

#define VectorCompare( a,b )        ( (a)[0]==(b)[0] && (a)[1]==(b)[1] && (a)[2]==(b)[2] )


/* contents a trigger is linked with; InitSentientTrigger narrows them to the
 * kinds of toucher its spawnflags name */
#define CONTENTS_TRIGGER_DAMAGE     0x00400000
#define MASK_TRIGGER                0x405C0008

/* trigger_damage counts damage down from this; every activation resets it. */
#define TRIGGER_DAMAGE_HEALTH       32000


/*
==============
G_Trigger

Notifies the script that self was triggered by other.  The notify is queued
in level.pendingTriggerList for G_RunFrame; when the list is full it is sent
right away.
==============
*/
void G_Trigger( gentity_t *self, gentity_t *other ) {
	trigger_info_t *watch;

	if ( !Scr_IsSystemActive( 1 ) ) {
		return;
	}

	if ( level.pendingTriggerListSize == MAX_TRIGGER_LIST ) {
		Scr_AddEntity( other );
		Scr_Notify( self, scr_const.trigger, 1 );
		return;
	}

	watch = &level.pendingTriggerList[level.pendingTriggerListSize++];
	watch->entnum = self->s.number;
	watch->otherEntnum = other->s.number;
	watch->useCount = self->s.useCount;
	watch->otherUseCount = other->s.useCount;
}

void InitTrigger( gentity_t *self ) {
	if ( !VectorCompare( self->r.currentAngles, vec3_origin ) ) {
		G_SetMovedir( self->r.currentAngles, self->movedir );
	}

	trap_SetBrushModel( self );

	self->r.contents = MASK_TRIGGER;        // replaces the contents from trap_SetBrushModel
	self->r.svFlags = SVF_NOCLIENT;
	self->s.eFlags |= EF_NONSOLID_BMODEL;
}

/*
==============
InitSentientTrigger

Narrows a trigger's contents to the kinds of toucher its spawnflags name.
==============
*/
void InitSentientTrigger( gentity_t *self ) {
	self->r.contents = 0;

	if ( !( self->spawnflags & 8 ) ) {
		self->r.contents = CONTENTS_TRIGGER;
	}
	if ( self->spawnflags & 1 ) {
		self->r.contents |= 0x40000;
	}
	if ( self->spawnflags & 2 ) {
		self->r.contents |= 0x80000;
	}
	if ( self->spawnflags & 4 ) {
		self->r.contents |= 0x100000;
	}
	if ( self->spawnflags & 16 ) {
		self->r.contents |= 8;
	}
}

// the wait time has passed, so set back up for another activation
void multi_wait( gentity_t *ent ) {
	ent->nextthink = 0;
}

// the trigger was just activated
// ent->activator should be set to the activator so it can be held through a delay
// so wait for the delay time before firing
void multi_trigger( gentity_t *ent, gentity_t *activator ) {
	ent->activator = activator;

	if ( ent->think == THINK_GENERALLINK || ent->nextthink ) {
		return;     // can't retrigger until the wait is over
	}

	if ( ent->wait > 0 ) {
		ent->think = THINK_MULTI_WAIT;
		ent->nextthink = level.time - (int)( ( ent->wait + ent->random * crandom() ) * -1000.0f );
	} else {
		// we can't just remove (self) here, because this is a touch function
		// called while looping through area links...
		ent->touch = TOUCH_NONE;
		ent->nextthink = level.time + FRAMETIME;
		ent->think = THINK_FREEENTITY;
	}
}

void Use_Multi( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	multi_trigger( ent, activator );
}

void Touch_Multi( gentity_t *self, gentity_t *other, int touchMode ) {
	G_Trigger( self, other );
	multi_trigger( self, other );
}

/*QUAKED trigger_multiple (.5 .5 .5) ?
"wait" : Seconds between triggerings, 0.5 default, -1 = one time only.
"random"	wait variance, default is 0
Variable sized repeatable trigger.
so, the basic time between firing is a random time between
(wait - random) and (wait + random)
*/
void SP_trigger_multiple( gentity_t *ent ) {
	G_SpawnFloat( "wait", "0.5", &ent->wait );
	G_SpawnFloat( "random", "0", &ent->random );

	if ( ent->random >= ent->wait && ent->wait >= 0 ) {
		ent->random = ent->wait - FRAMETIME;
		G_Printf( "trigger_multiple has random >= wait\n" );
	}

	ent->touch = TOUCH_MULTI;
	ent->use = USE_MULTI;

	InitTrigger( ent );
	InitSentientTrigger( ent );
	trap_LinkEntity( ent );
}

/*QUAKED trigger_friendlychain (.5 .5 .5) ?
Puts the friendly that touches it on the friendly chain node it targets.
*/
void Touch_FriendlyChain( gentity_t *self, gentity_t *other, int touched ) {
	Path_AttachSentientToChainNode( other->sentient, self->target );
	G_Trigger( self, other );
}

void SP_trigger_friendlychain( gentity_t *ent ) {
	ent->touch = TOUCH_FRIENDLYCHAIN;

	if ( !ent->target ) {
		G_Error( "trigger_friendlychain must target a friendly chain node" );
	}

	InitTrigger( ent );
	InitSentientTrigger( ent );
	trap_LinkEntity( ent );
}

/*QUAKED trigger_hurt (.5 .5 .5) ? START_OFF - SILENT NO_PROTECTION SLOW ONCE
Any entity that touches this will be hurt.
It does dmg points of damage each server frame
Targeting the trigger will toggle its on / off state.

SILENT			supresses playing the sound
SLOW			changes the damage rate to once per second
NO_PROTECTION	*nothing* stops the damage

"dmg"			default 5 (whole numbers only)

"life"	time this brush will exist if value is zero will live for ever ei 0.5 sec 2.sec
default is zero

the entity must be used first before it will count down its life
*/
void hurt_touch( gentity_t *self, gentity_t *other, int touchMode ) {
	int dflags;

	if ( !other->takedamage ) {
		return;
	}

	// NOT_AI
	if ( ( self->spawnflags & 2 ) && other->actor ) {
		return;
	}

	if ( self->timestamp > level.time ) {
		return;
	}

	G_Trigger( self, other );

	if ( self->spawnflags & 16 ) {
		self->timestamp = level.time + 1000;
	} else {
		self->timestamp = level.time + FRAMETIME;
	}

	// play sound
	if ( !( self->spawnflags & 4 ) ) {
		G_PlaySoundAliasAtPoint( other->r.currentOrigin, self->noise_index );
	}

	if ( self->spawnflags & 8 ) {
		dflags = 0x20;
	} else {
		dflags = 0;
	}
	G_Damage( other, self, self, NULL, NULL, self->damage, dflags, MOD_TRIGGER_HURT, HITLOC_NONE );

	if ( self->spawnflags & 32 ) {
		self->touch = TOUCH_NONE;
	}
}

void hurt_think( gentity_t *ent ) {
	ent->nextthink = level.time + FRAMETIME;

	if ( level.time > ent->wait ) {
		G_FreeEntity( ent );
	}
}

void hurt_use( gentity_t *self, gentity_t *other, gentity_t *activator ) {
	if ( self->touch ) {
		self->touch = TOUCH_NONE;
	} else {
		self->touch = TOUCH_HURT;
	}

	if ( self->delay ) {
		self->nextthink = level.time + 50;
		self->think = THINK_HURT;
		self->wait = level.time + ( self->delay * 1000 );
	}
}

/*
==============
SP_trigger_hurt
==============
*/
void SP_trigger_hurt( gentity_t *self ) {
	char    *life;
	float   dalife;

	InitTrigger( self );

	self->noise_index = G_SoundAliasIndex( "world_hurt_me" );

	if ( !self->damage ) {
		self->damage = 5;
	}

	self->r.contents = MASK_TRIGGER;

	self->use = USE_HURT;

	// link in to the world if starting active
	if ( !( self->spawnflags & 1 ) ) {
		self->touch = TOUCH_HURT;
	}

	G_SpawnString( "life", "0", &life );
	dalife = atof( life );
	self->delay = dalife;
}

/*QUAKED trigger_once (.5 .5 .5) ?
Once triggered, this entity is destroyed
(you can actually do the same thing with trigger_multiple with a wait of -1)
*/
void SP_trigger_once( gentity_t *ent ) {
	ent->wait   = -1;           // this will remove itself after one use
	ent->touch = TOUCH_MULTI;
	ent->use = USE_MULTI;

	InitTrigger( ent );
	InitSentientTrigger( ent );
	trap_LinkEntity( ent );
}

/*
==============================================================================

trigger_damage

A brush that responds to weapon damage instead of touch.  Its spawnflags are
the means of death it does NOT respond to.

==============================================================================
*/

/*
==============
Respond_trigger_damage
==============
*/
qboolean Respond_trigger_damage( gentity_t *ent, int mod ) {
	if ( ( ent->spawnflags & 1 ) && mod == MOD_PISTOL_BULLET ) {
		return qfalse;
	}
	if ( ( ent->spawnflags & 2 ) && mod == MOD_RIFLE_BULLET ) {
		return qfalse;
	}
	if ( ( ent->spawnflags & 4 ) && mod >= MOD_GRENADE && mod <= MOD_PROJECTILE_SPLASH ) {
		return qfalse;
	}
	if ( ent->spawnflags & 8 ) {
		switch ( mod ) {
		case MOD_MORTAR:
		case MOD_MORTAR_SPLASH:
		case MOD_DYNAMITE:
		case MOD_DYNAMITE_SPLASH:
		case MOD_AIRSTRIKE:
		case MOD_EXPLOSIVE:
			return qfalse;
		}
	}
	if ( ent->spawnflags & 16 ) {
		switch ( mod ) {
		case MOD_GRENADE_SPLASH:
		case MOD_PROJECTILE_SPLASH:
		case MOD_MORTAR_SPLASH:
		case MOD_DYNAMITE_SPLASH:
			return qfalse;
		}
	}
	if ( ( ent->spawnflags & 32 ) && mod == MOD_MELEE ) {
		return qfalse;
	}
	if ( ( ent->spawnflags & 64 ) && mod == MOD_LAVA ) {
		return qfalse;
	}
	if ( ent->spawnflags & 256 ) {
		switch ( mod ) {
		case MOD_UNKNOWN:
		case MOD_KICKED:
		case MOD_GRABBER:
		case MOD_WATER:
		case MOD_SLIME:
		case MOD_CRUSH:
		case MOD_TELEFRAG:
		case MOD_FALLING:
		case MOD_SUICIDE:
		case MOD_TRIGGER_HURT:
			return qfalse;
		}
	}

	return qtrue;
}

/*
==============
Activate_trigger_damage

A mod of -1 is a use: the trigger is activated without notifying the script.
==============
*/
void Activate_trigger_damage( gentity_t *ent, gentity_t *other, int damage, int mod ) {
	if ( ent->nextthink && ent->think != THINK_GENERALLINK ) {
		return;
	}

	if ( ent->key > 0 && damage < ent->key ) {
		return;         // below the "threshold"
	}

	if ( !Respond_trigger_damage( ent, mod ) ) {
		return;
	}

	if ( ent->count && TRIGGER_DAMAGE_HEALTH - ent->health < ent->count ) {
		return;         // has not accumulated enough damage yet
	}

	ent->activator = other;

	if ( mod != -1 ) {
		G_Trigger( ent, other );
	}

	if ( ent->think != THINK_GENERALLINK ) {
		if ( ent->wait > 0 ) {
			ent->think = THINK_MULTI_WAIT;
			ent->nextthink = level.time - (int)( ( ent->wait + ent->random * crandom() ) * -1000.0f );
		} else {
			ent->touch = TOUCH_NONE;
			ent->nextthink = level.time + FRAMETIME;
			ent->think = THINK_FREEENTITY;
		}
	}

	ent->health = TRIGGER_DAMAGE_HEALTH;
}

void Use_trigger_damage( gentity_t *self, gentity_t *other, gentity_t *activator ) {
	Activate_trigger_damage( self, other, self->count + 1, -1 );
}

void Pain_trigger_damage( gentity_t *self, gentity_t *attacker, int damage, const float *point,
						  int mod, const float *dir, int hitLoc ) {
	Activate_trigger_damage( self, attacker, damage, mod );

	if ( !self->count ) {
		self->health = TRIGGER_DAMAGE_HEALTH;
	}
}

void Die_trigger_damage( gentity_t *self, gentity_t *inflictor, gentity_t *attacker, int damage,
						 int mod, int weapon, const float *dir, int hitLoc ) {
	Activate_trigger_damage( self, attacker, damage, mod );

	if ( !self->count ) {
		self->health = TRIGGER_DAMAGE_HEALTH;
	}
}

/*QUAKED trigger_damage (.5 .5 .5) ?
"wait"			seconds between triggerings, 0.5 default
"random"		wait variance, default is 0
"accumulate"	total damage needed before it fires, 0 = fire on any hit
"threshold"	minimum damage of a single hit, 0 = any
*/
void SP_trigger_damage( gentity_t *ent ) {
	G_SpawnFloat( "wait", "0.5", &ent->wait );
	G_SpawnFloat( "random", "0", &ent->random );

	if ( ent->random >= ent->wait && ent->wait >= 0 ) {
		ent->random = ent->wait - FRAMETIME;
		G_Printf( "trigger_damage has random >= wait\n" );
	}

	G_SpawnInt( "accumulate", "0", &ent->count );
	G_SpawnInt( "threshold", "0", &ent->key );

	ent->health = TRIGGER_DAMAGE_HEALTH;
	ent->takedamage = 1;

	ent->use = USE_TRIGGER_DAMAGE;
	ent->pain = PAIN_TRIGGER_DAMAGE;
	ent->die = DIE_TRIGGER_DAMAGE;

	InitTrigger( ent );
	trap_LinkEntity( ent );
}

/*
==============
G_CheckHitTriggerDamage

Fires every trigger_damage brush the shot passed through.
==============
*/
void G_CheckHitTriggerDamage( gentity_t *attacker, const vec3_t start, const vec3_t end,
							  int damage, int mod ) {
	vec3_t mins, maxs;
	int entityList[MAX_GENTITIES];
	int numListedEntities;
	gentity_t *ent;
	int i;

	VectorCopy( start, mins );
	VectorCopy( start, maxs );
	AddPointToBounds( end, mins, maxs );

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES,
											CONTENTS_TRIGGER_DAMAGE );

	for ( i = 0; i < numListedEntities; i++ ) {
		ent = &g_entities[entityList[i]];

		if ( ent->classname != scr_const.trigger_damage ) {
			continue;
		}
		if ( !trap_SightTraceToEntity( start, vec3_origin, vec3_origin, end, ent->s.number, -1 ) ) {
			continue;
		}

		Scr_AddEntity( attacker );
		Scr_AddInt( damage );
		Scr_Notify( ent, scr_const.damage, 2 );

		Activate_trigger_damage( ent, attacker, damage, mod );

		if ( !ent->count ) {
			ent->health = TRIGGER_DAMAGE_HEALTH;
		}
	}
}

/*
==============
G_GrenadeTouchTriggerDamage

As G_CheckHitTriggerDamage, for a grenade: only triggers that have
FL_GRENADE_TOUCH_DAMAGE set are fired.
==============
*/
void G_GrenadeTouchTriggerDamage( gentity_t *attacker, const vec3_t start, const vec3_t end,
								  int damage, int mod ) {
	vec3_t mins, maxs;
	int entityList[MAX_GENTITIES];
	int numListedEntities;
	gentity_t *ent;
	int i;

	VectorCopy( start, mins );
	VectorCopy( start, maxs );
	AddPointToBounds( end, mins, maxs );

	numListedEntities = trap_EntitiesInBox( mins, maxs, entityList, MAX_GENTITIES,
											CONTENTS_TRIGGER_DAMAGE );

	for ( i = 0; i < numListedEntities; i++ ) {
		ent = &g_entities[entityList[i]];

		if ( ent->classname != scr_const.trigger_damage ) {
			continue;
		}
		if ( !( ent->flags & FL_GRENADE_TOUCH_DAMAGE ) ) {
			continue;
		}
		if ( !trap_SightTraceToEntity( start, vec3_origin, vec3_origin, end, ent->s.number, -1 ) ) {
			continue;
		}

		Scr_AddEntity( attacker );
		Scr_AddInt( damage );
		Scr_Notify( ent, scr_const.damage, 2 );

		Activate_trigger_damage( ent, attacker, damage, mod );

		if ( !ent->count ) {
			ent->health = TRIGGER_DAMAGE_HEALTH;
		}
	}
}

/*QUAKED trigger_lookat (.5 .5 .5) ?
Notified by G_CheckForPreventFriendlyFire when a player aims through it.
*/
void SP_trigger_lookat( gentity_t *ent ) {
	trap_SetBrushModel( ent );

	ent->r.contents = 0x20000000;
	ent->r.svFlags = SVF_NOCLIENT;
	ent->s.eFlags |= EF_NONSOLID_BMODEL;

	trap_LinkEntity( ent );
}
