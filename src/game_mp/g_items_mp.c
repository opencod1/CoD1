// g_items_mp.c -- items are any object that a player can touch to gain some effect.
// Pickup will return the number of seconds until they should respawn.

#include <stdlib.h>
#include <string.h>

#include "g_local.h"

#define RESPAWN_AMMO            40

// spawnflags
#define ITEM_SUSPENDED          1
#define ITEM_WEAPON_RESPAWN     8

// contents of an item that can be picked up, when it spawns and after a respawn
#define ITEM_CONTENTS           0x407C0108
#define ITEM_CONTENTS_RESPAWN   0x407C0008
#define MASK_ITEM               0x00000411
#define MASK_ITEM_CLIP          0x00000491
#define MASK_DROPPED_ITEM       0x00000081

#define ITEM_RADIUS             15

// size of level.droppedWeaponCue
#define MAX_ITEM_CUE            32

int Q_ftol( float f );
void AxisToAngles( vec3_t axis[3], vec3_t angles );
void Axis4ToAngles( const float *axis, vec3_t angles );
vec_t VectorDistanceSquared( const vec3_t p1, const vec3_t p2 );

extern vmCvar_t g_maxDroppedWeapons;

extern vmCvar_t g_weaponRespawn;
extern vmCvar_t g_weaponAmmoPools;

qboolean itemRegistered[MAX_ITEMS];

/*
==============
Fill_Clip
	push reserve ammo into available space in the clip
==============
*/
void Fill_Clip( playerState_t *ps, int weapon ) {
	int ammoIndex;
	int clipIndex;
	int ammomove;

	ammoIndex = BG_AmmoForWeapon( weapon );
	clipIndex = BG_ClipForWeapon( weapon );

	if ( weapon <= 0 || weapon > BG_GetNumWeapons() ) {
		return;
	}

	ammomove = BG_GetAmmoClipSize( clipIndex ) - ps->ammoclip[clipIndex];

	if ( ammomove > ps->ammo[ammoIndex] ) {
		ammomove = ps->ammo[ammoIndex];
	}

	if ( ammomove ) {
		ps->ammo[ammoIndex] -= ammomove;
		ps->ammoclip[clipIndex] += ammomove;
	}
}

/*
==============
Add_Ammo
	Try to always add ammo here unless you have specific needs

	fillClip will push the ammo straight through into the clip and leave the rest in reserve.
	Returns how much of the count was actually added.
==============
*/
int Add_Ammo( gentity_t *ent, int weapon, int count, qboolean fillClip ) {
	int ammoIndex;
	int clipIndex;
	int oldAmmo;
	int oldClip;
	int overflow;
	qboolean clipOnly;

	ammoIndex = BG_AmmoForWeapon( weapon );
	clipIndex = BG_ClipForWeapon( weapon );

	oldAmmo = ent->client->ps.ammo[ammoIndex];
	oldClip = ent->client->ps.ammoclip[clipIndex];
	ent->client->ps.ammo[ammoIndex] = oldAmmo + count;

	clipOnly = qfalse;
	if ( BG_WeaponIsClipOnly( weapon ) ) {
		BG_GivePlayerWeapon( &ent->client->ps, weapon );
		clipOnly = qtrue;
	}

	if ( fillClip || clipOnly ) {
		Fill_Clip( &ent->client->ps, weapon );
	}

	if ( clipOnly ) {
		ent->client->ps.ammo[ammoIndex] = 0;
	} else {
		if ( ent->client->ps.ammo[ammoIndex] > BG_GetAmmoTypeMax( ammoIndex ) ) {
			ent->client->ps.ammo[ammoIndex] = BG_GetAmmoTypeMax( ammoIndex );
		}
	}

	if ( ent->client->ps.ammoclip[clipIndex] > BG_GetAmmoClipSize( clipIndex ) ) {
		ent->client->ps.ammoclip[clipIndex] = BG_GetAmmoClipSize( clipIndex );
	}

	if ( BG_GetInfoForWeapon( weapon )->iSharedAmmoCapIndex >= 0 ) {
		overflow = BG_GetMaxPickupableAmmo( &ent->client->ps, weapon );
		if ( overflow < 0 ) {
			if ( BG_WeaponIsClipOnly( weapon ) ) {
				ent->client->ps.ammoclip[clipIndex] += overflow;
				if ( ent->client->ps.ammoclip[clipIndex] <= 0 ) {
					ent->client->ps.ammoclip[clipIndex] = 0;
					BG_TakePlayerWeapon( &ent->client->ps, weapon );
					return 0;
				}
			} else {
				ent->client->ps.ammo[ammoIndex] += overflow;
				if ( ent->client->ps.ammo[ammoIndex] < 0 ) {
					ent->client->ps.ammo[ammoIndex] = 0;
				}
			}
		}
	}

	return ( ent->client->ps.ammoclip[clipIndex] - oldClip )
		 + ( ent->client->ps.ammo[ammoIndex] - oldAmmo );
}

/*
==============
Pickup_Ammo
==============
*/
int Pickup_Ammo( gentity_t *ent, gentity_t *other, int touchMode ) {
	int quantity;
	int added;

	quantity = ent->count;
	if ( !quantity ) {
		quantity = ent->item->quantity;
	}

	added = Add_Ammo( other, ent->item->giTag, quantity, qfalse );
	if ( !added ) {
		return 0;
	}

	if ( BG_WeaponIsClipOnly( ent->item->giTag ) ) {
		trap_SendServerCommand( other - g_entities, 0,
								va( "f \"GAME_PICKUP_CLIPONLY_AMMO\x14%s\"", BG_GetInfoForWeapon( ent->item->giTag )->displayName ) );
	} else {
		trap_SendServerCommand( other - g_entities, 0,
								va( "f \"GAME_PICKUP_AMMO\x14%s\"", BG_GetInfoForWeapon( ent->item->giTag )->displayName ) );
	}

	Scr_AddEntity( other );
	Scr_Notify( ent, scr_const.trigger, 1 );

	return RESPAWN_AMMO;
}

//======================================================================

/*
==============
Pickup_Weapon
	event is set to EV_AMMO_PICKUP when the player already has the weapon
	and only takes the ammo.
==============
*/
int Pickup_Weapon( gentity_t *ent, gentity_t *other, int *event, int touchMode ) {
	int weapon;
	weaponFileInfo_t *weapInfo;
	gentity_t *dropped;
	int reserveCount;
	int clipCount;
	int clipSize;
	int currentWeapon;
	int currentSlot;
	int slot;
	int slotWeapon;
	int hasWeapon;
	int min;
	int max;
	int added;
	int total;
	vec3_t origin;

	dropped = NULL;
	weapon = ent->item->giTag;
	weapInfo = BG_GetInfoForWeapon( weapon );

	// how much reserve ammo the pickup carries
	if ( ent->count < 0 ) {
		reserveCount = 0;
	} else {
		if ( !ent->count ) {
			max = weapInfo->dropAmmoMax;
			min = weapInfo->dropAmmoMin;
			if ( max < min ) {
				max = weapInfo->dropAmmoMin;
				min = weapInfo->dropAmmoMax;
			}
			if ( !max && !min ) {
				clipSize = BG_GetAmmoClipSize( weapInfo->clipIndex );
				ent->count = Q_ftol( ( random() + 1.0f ) * ( clipSize - 1 ) * 0.5f ) + 1;
			} else if ( max < 0 ) {
				ent->count = 0;
			} else {
				if ( max != min ) {
					total = min + rand() % ( max - min );
				} else {
					total = min;
				}
				ent->count = total;
				if ( ent->count <= 0 ) {
					ent->count = 0;
				}
			}
		}
		max = BG_GetAmmoTypeMax( BG_AmmoForWeapon( weapon ) );
		if ( ent->count > max ) {
			ent->count = max;
		}
		reserveCount = ent->count;
	}

	// and how much is in its magazine
	if ( ent->count2 < 0 ) {
		clipCount = 0;
	} else {
		if ( !ent->count2 ) {
			if ( ent->count < 0 ) {
				ent->count2 = 0;
			} else {
				ent->count2 = BG_GetAmmoClipSize( BG_ClipForWeapon( weapon ) );
				if ( ent->count2 > ent->count ) {
					ent->count2 = ent->count;
				}
				ent->count -= ent->count2;
				reserveCount = ent->count;
			}
		}
		clipSize = BG_GetAmmoClipSize( BG_ClipForWeapon( weapon ) );
		if ( ent->count2 > clipSize ) {
			ent->count2 = clipSize;
		}
		clipCount = ent->count2;
	}

	hasWeapon = Com_BitCheck( other->client->ps.weapons, weapon );
	if ( !hasWeapon ) {
		currentWeapon = other->client->ps.weapon;
		if ( currentWeapon ) {
			if ( !Com_BitCheck( other->client->ps.weapons, currentWeapon ) ) {
				return 0;
			}
			if ( !BG_IsPlayerWeaponInSlot( &other->client->ps, currentWeapon, qtrue )
				 && !BG_GetStackSlotForWeapon( &other->client->ps, currentWeapon,
											   BG_GetInfoForWeapon( other->client->ps.weapon )->weaponSlot )
				 && !BG_GetEmptySlotForWeapon( &other->client->ps, weapon ) ) {
				Com_Printf( "WARNING: cannot swap out a debug weapon (can result from too many weapons given to the player)\n" );
				return 0;
			}
		}

		if ( !BG_GetEmptySlotForWeapon( &other->client->ps, weapon ) ) {
			currentWeapon = other->client->ps.weapon;
			currentSlot = BG_GetInfoForWeapon( currentWeapon )->weaponSlot;

			if ( !BG_GetStackSlotForWeapon( &other->client->ps, weapon, currentSlot ) ) {
				// no room: something has to go
				if ( weapInfo->weaponSlot == currentSlot ) {
					dropped = Drop_Weapon( other, currentWeapon, NULL );
				} else if ( weapInfo->weaponSlot == WEAPSLOT_PISTOL
							|| weapInfo->weaponSlot == WEAPSLOT_GRENADE
							|| weapInfo->weaponSlot == WEAPSLOT_SMOKEGRENADE ) {
					dropped = Drop_Weapon( other, other->client->ps.weaponslots[ weapInfo->weaponSlot ], NULL );
				} else {
					for ( slot = WEAPSLOT_PRIMARY ; slot <= WEAPSLOT_PRIMARYB ; slot++ ) {
						slotWeapon = other->client->ps.weaponslots[slot];
						if ( !other->client->ps.ammo[ BG_AmmoForWeapon( weapon ) ]
							 && !other->client->ps.ammoclip[ BG_ClipForWeapon( weapon ) ] ) {
							dropped = Drop_Weapon( other, slotWeapon, NULL );
							break;
						}
					}
					if ( slot > WEAPSLOT_PRIMARYB ) {
						trap_SendServerCommand( other - g_entities, 0,
												va( "f \"GAME_CANT_GET_PRIMARY_WEAP_MESSAGE\"" ) );
						return 0;
					}
				}

				if ( !dropped ) {
					return 0;
				}

				// leave the replacement where the pickup was
				VectorCopy( ent->r.currentOrigin, origin );
				G_SetOrigin( dropped, origin );
				G_SetAngle( dropped, ent->r.currentAngles );
				trap_LinkEntity( dropped );
			}
		}

		BG_GivePlayerWeapon( &other->client->ps, weapon );
		if ( !touchMode ) {
			trap_SendServerCommand( other - g_entities, 1, va( "a %i", weapon ) );
		}
	}
	if ( hasWeapon ) {
		// already carrying it: this is an ammo pickup
		*event = EV_AMMO_PICKUP;
		reserveCount += clipCount;
		added = Add_Ammo( other, weapon, reserveCount, qfalse );
		if ( added ) {
			if ( BG_WeaponIsClipOnly( weapon ) ) {
				trap_SendServerCommand( other - g_entities, 0,
										va( "f \"GAME_PICKUP_CLIPONLY_AMMO\x14%s\"", weapInfo->displayName ) );
			} else {
				trap_SendServerCommand( other - g_entities, 0,
										va( "f \"GAME_PICKUP_AMMO\x14%s\"", weapInfo->displayName ) );
			}
		}
		if ( added != reserveCount ) {
			ent->count -= added;
			if ( ent->count <= 0 ) {
				ent->count2 += ent->count;
				ent->count = -1;
				if ( ent->count2 <= 0 ) {
					ent->count2 = -1;
				}
			}
			// something is left in the pool, so leave the item in the world
			if ( ( ent->count > 0 || ent->count2 > 0 ) && g_weaponAmmoPools.integer ) {
				return 0;
			}
		}
	} else {
		if ( clipCount >= 0 ) {
			if ( clipCount > BG_GetAmmoClipSize( BG_ClipForWeapon( weapon ) ) ) {
				reserveCount += clipCount - BG_GetAmmoClipSize( BG_ClipForWeapon( weapon ) );
				clipCount = BG_GetAmmoClipSize( BG_ClipForWeapon( weapon ) );
			}
			other->client->ps.ammoclip[ BG_ClipForWeapon( weapon ) ] = clipCount;
		}
		Add_Ammo( other, weapon, reserveCount, clipCount == -1 );
	}

	if ( dropped ) {
		Scr_AddEntity( dropped );
	} else {
		Scr_AddUndefined();
	}
	Scr_AddEntity( other );
	Scr_Notify( ent, scr_const.trigger, 2 );

	return !( ent->spawnflags & ITEM_WEAPON_RESPAWN ) ? -1 : g_weaponRespawn.integer;
}

//======================================================================

/*
==============
Pickup_Health
	item->quantity is a percentage of the player's maximum health, not an
	absolute amount.
==============
*/
int Pickup_Health( gentity_t *ent, gentity_t *other ) {
	int max;
	int maxHealth;
	int quantity = 0;
	int oldHealth;
	int health;
	int oldPercent = 0;
	int newPercent;

	if ( ent->item->quantity == 5 || ent->item->quantity == 100 ) {
		maxHealth = other->client->ps.stats[STAT_MAX_HEALTH];
		max = 2 * maxHealth;
	} else {
		maxHealth = other->client->ps.stats[STAT_MAX_HEALTH];
		max = maxHealth;
	}

	quantity = ent->count;
	if ( !quantity ) {
		quantity = ent->item->quantity;
	}

	oldHealth = other->health;
	health = oldHealth - (int)( (float)maxHealth * quantity * -0.01f );
	other->health = health;

	if ( health > max ) {
		other->health = max;
	} else {
		maxHealth = other->client->ps.stats[STAT_MAX_HEALTH];

		newPercent = (int)( 100 * health / (float)maxHealth );
		if ( newPercent < 1 ) {
			newPercent = 1;
		} else if ( newPercent > 100 ) {
			newPercent = 100;
		}

		oldPercent = (int)( 100 * oldHealth / (float)maxHealth );
		if ( oldPercent < 1 ) {
			oldPercent = 1;
		}
		oldPercent += quantity;
		if ( oldPercent > 100 ) {
			oldPercent = 100;
		}

		if ( newPercent != oldPercent ) {
			other->health = oldPercent * maxHealth / 100;
		}
	}

	other->client->ps.stats[STAT_HEALTH] = other->health;

	trap_SendServerCommand( other - g_entities, 0,
							va( "f \"GAME_PICKUP_HEALTH\x15%i\"", quantity ) );

	Scr_AddEntity( other );
	Scr_Notify( ent, scr_const.trigger, 1 );

	return -1;
}

//======================================================================

/*
===============
RespawnItem
===============
*/
void RespawnItem( gentity_t *ent ) {
	// randomly select from teamed entities
	if ( ent->team ) {
		gentity_t   *master;
		int count;
		int choice;

		if ( !ent->teammaster ) {
			G_Error( "RespawnItem: bad teammaster" );
		}
		master = ent->teammaster;

		for ( count = 0, ent = master; ent; ent = ent->teamchain, count++ )
			;

		choice = rand() % count;

		for ( count = 0, ent = master; count < choice; ent = ent->teamchain, count++ )
			;
	}

	ent->r.contents = ITEM_CONTENTS_RESPAWN;
	ent->flags &= ~FL_NODRAW;
	ent->r.svFlags &= ~SVF_NOCLIENT;
	trap_LinkEntity( ent );

	// play the normal respawn sound only to nearby clients
	G_AddEvent( ent, EV_ITEM_RESPAWN, 0 );

	ent->nextthink = 0;
}

/*
==============
Touch_Item_Auto
	touching an item activates it; Touch_Item alone only fires for +activate.
==============
*/
void Touch_Item_Auto( gentity_t *ent, gentity_t *other, int touchMode ) {
	ent->active = qtrue;
	Touch_Item( ent, other, touchMode );
}

/*
===============
Touch_Item
===============
*/
void Touch_Item( gentity_t *ent, gentity_t *other, int touchMode ) {
	int respawn;
	int makenoise = EV_ITEM_PICKUP;
	int weapon;
	weaponFileInfo_t *weapInfo;
	char name[64];

	// only activated items can be picked up
	if ( !ent->active ) {
		return;
	}
	ent->active = qfalse;

	if ( !other->client ) {
		return;
	}
	if ( other->health < 1 ) {
		return;     // dead people can't pickup
	}

	// the same pickup rules are used for client side and server side
	if ( !BG_CanItemBeGrabbed( &ent->s, &other->client->ps, touchMode ) ) {
		// tell the toucher why he cannot have it, but not for his own drop
		if ( touchMode ) {
			return;
		}
		if ( ent->s.clientNum == other->s.number ) {
			return;
		}
		switch ( ent->item->giType ) {
		case IT_WEAPON:
			weapon = ent->item->giTag;
			if ( Com_BitCheck( other->client->ps.weapons, weapon ) ) {
				weapInfo = BG_GetInfoForWeapon( weapon );
				trap_SendServerCommand( other - g_entities, 0,
										va( "f \"GAME_PICKUP_CANTCARRYMOREAMMO\x14%s\"",
											weapInfo->displayName ) );
				return;
			}

			weapInfo = BG_GetInfoForWeapon( weapon );
			switch ( weapInfo->weaponSlot ) {
			case WEAPSLOT_PRIMARY:
			case WEAPSLOT_PRIMARYB:
				trap_SendServerCommand( other - g_entities, 0,
										va( "f \"GAME_CANT_GET_PRIMARY_WEAP_MESSAGE\"" ) );
				break;
			case WEAPSLOT_PISTOL:
				trap_SendServerCommand( other - g_entities, 0,
										va( "f \"GAME_CANT_GET_PISTOL_WEAP_MESSAGE\"" ) );
				break;
			case WEAPSLOT_GRENADE:
				trap_SendServerCommand( other - g_entities, 0,
										va( "f \"GAME_CANT_GET_GRENADE_WEAP_MESSAGE\"" ) );
				break;
			case WEAPSLOT_SMOKEGRENADE:
				trap_SendServerCommand( other - g_entities, 0,
										va( "f \"GAME_CANT_GET_SMOKER_WEAP_MESSAGE\"" ) );
				break;
			default:
				break;
			}
			break;
		}
		return;
	}

	Q_strncpyz( name, other->client->sess.cs.name, sizeof( name ) );
	Q_CleanStr( name );

	if ( ent->item->giType == IT_WEAPON ) {
		G_LogPrintf( "Weapon;%d;%d;%s;%s\n", trap_GetGuid( other->s.number ), other->s.number, name,
					 BG_GetInfoForWeapon( ent->item->giTag )->szInternalName );
	} else {
		G_LogPrintf( "Item;%d;%d;%s;%s\n", trap_GetGuid( other->s.number ), other->s.number, name,
					 ent->item->classname );
	}

	// call the item-specific pickup function
	switch ( ent->item->giType ) {
	case IT_WEAPON:
		respawn = Pickup_Weapon( ent, other, &makenoise, touchMode );
		break;
	case IT_AMMO:
		respawn = Pickup_Ammo( ent, other, touchMode );
		break;
	case IT_HEALTH:
		respawn = Pickup_Health( ent, other );
		break;
	default:
		return;
	}

	if ( !respawn ) {
		return;
	}

	// play sounds
	if ( ent->noise_index ) {
		// a sound was specified on the entity, so play that one and send the
		// pickup as the quiet variant
		makenoise = EV_ITEM_PICKUP_QUIET;
		G_PlaySoundAlias( other, ent->noise_index );
	}

	// send the pickup event
	if ( other->client->sess.predictItemPickup ) {
		G_AddPredictableEvent( other, makenoise, ent->s.index );
	} else {
		G_AddEvent( other, makenoise, ent->s.index );
	}

	// wait of -1 will not respawn
	if ( ent->wait == -1 ) {
		ent->flags |= FL_NODRAW;
		ent->s.eFlags |= EF_NODRAW;
		ent->r.contents = 0;
		ent->unlinkAfterEvent = qtrue;
		return;
	}

	// non zero wait overrides respawn time
	if ( ent->wait ) {
		respawn = ent->wait;
	}

	// random can be used to vary the respawn time
	if ( ent->random ) {
		respawn += (int)( crandom() * ent->random );
		if ( respawn < 1 ) {
			respawn = 1;
		}
	}

	// dropped items will not respawn
	if ( ent->flags & FL_DROPPED_ITEM ) {
		ent->freeAfterEvent = qtrue;
	}

	// picked up items still stay around, they just don't draw anything, so
	// respawnable items can be placed on movers
	ent->r.svFlags |= SVF_NOCLIENT;
	ent->flags |= FL_NODRAW;
	ent->r.contents = 0;

	// a negative respawn time means never respawn this item, but don't delete it
	if ( respawn <= 0 ) {
		ent->nextthink = 0;
		ent->think = NULL;
	} else {
		ent->nextthink = level.time + respawn * 1000;
		ent->think = RespawnItem;
	}

	if ( ent->flags & FL_DROPPED_ITEM ) {
		ent->think = G_FreeEntity;
		ent->nextthink = level.time + 100;
	}

	trap_LinkEntity( ent );
}

/*
================
GetFreeCueSpot

Pick a slot of the dropped-item cue.  An empty slot wins; otherwise the item
whose nearest player is furthest away is scheduled to be freed and its slot is
reused.
================
*/
int GetFreeCueSpot( void ) {
	gentity_t *ent;
	float len;
	float dist;
	float farthest;
	int farthestSpot;
	int maxCue;
	int i;
	int j;

	farthestSpot = 0;
	farthest = -1.0f;

	maxCue = g_maxDroppedWeapons.integer;
	if ( maxCue < 1 ) {
		maxCue = 1;
	} else if ( maxCue > MAX_ITEM_CUE ) {
		maxCue = MAX_ITEM_CUE;
	}

	for ( i = 0 ; i < maxCue ; i++ ) {
		ent = level.droppedWeaponCue[i];
		if ( !ent ) {
			return i;
		}

		dist = 999999.0f * 999999.0f;
		for ( j = 0 ; j < level.maxclients ; j++ ) {
			if ( level.clients[j].sess.connected != CON_CONNECTED ) {
				continue;
			}
			if ( level.clients[j].sess.sessionState != STATE_PLAYING ) {
				continue;
			}
			len = VectorDistanceSquared( g_entities[j].r.currentOrigin, ent->r.currentOrigin );
			if ( len < dist ) {
				dist = len;
			}
		}

		if ( dist > farthest ) {
			farthest = dist;
			farthestSpot = i;
		}
	}

	ent = level.droppedWeaponCue[farthestSpot];
	ent->think = G_FreeEntity;
	ent->nextthink = level.time + 1;

	return farthestSpot;
}

/*
================
DroppedItemClearOwner
================
*/
void DroppedItemClearOwner( gentity_t *ent ) {
	ent->s.clientNum = ENTITYNUM_WORLD;
}

/*
================
LaunchItem

Spawns an item and tosses it forward
================
*/
gentity_t *LaunchItem( gitem_t *item, const vec3_t origin, const vec3_t velocity, int ownerNum ) {
	gentity_t   *dropped;
	int itemIndex;

	itemIndex = item - bg_itemlist;
	RegisterItem( itemIndex, qtrue );

	dropped = G_Spawn();

	level.droppedWeaponCue[ GetFreeCueSpot() ] = dropped;

	dropped->s.eType = ET_ITEM;
	dropped->s.index = itemIndex;       // store item number in index

	G_SetConstString( &dropped->classname, item->classname );
	dropped->item = item;

	if ( item->giType == IT_WEAPON ) {
		VectorSet( dropped->r.mins, -1, -1, -1 );
		VectorSet( dropped->r.maxs, 1, 1, 1 );
	} else {
		VectorSet( dropped->r.mins, -1, -1, 0 );
		VectorSet( dropped->r.maxs, 1, 1, 2 );
	}

	dropped->r.svFlags |= SVF_CAPSULE;
	dropped->s.eFlags |= EF_CAPSULE;
	dropped->r.contents = ITEM_CONTENTS;
	dropped->clipmask = MASK_DROPPED_ITEM;
	dropped->s.clientNum = ownerNum;

	G_SetModel( dropped, item->world_model[0] );
	G_DObjUpdate( dropped );

	dropped->touch = Touch_Item_Auto;

	G_SetOrigin( dropped, origin );
	dropped->s.pos.trType = TR_GRAVITY;
	dropped->s.pos.trTime = level.time;
	VectorCopy( velocity, dropped->s.pos.trDelta );

	// the dropper keeps ownership just long enough to get clear of it
	dropped->think = DroppedItemClearOwner;
	dropped->nextthink = level.time + 1000;

	dropped->flags = FL_DROPPED_ITEM;

	trap_LinkEntity( dropped );

	return dropped;
}

/*
================
Drop_Item

Spawns an item and tosses it forward
================
*/
gentity_t *Drop_Item( gentity_t *ent, gitem_t *item, float angle, qboolean novelocity ) {
	vec3_t velocity;
	vec3_t angles;
	vec3_t origin;

	VectorCopy( ent->r.currentAngles, angles );
	angles[YAW] += angle;
	angles[PITCH] = 0;  // always forward

	if ( novelocity ) {
		VectorClear( velocity );
	} else {
		AngleVectors( angles, velocity, NULL, NULL );
		VectorScale( velocity, 150, velocity );
		velocity[2] += 200 + ( 2.0f * ( rand() / 32768.0f ) - 1.0f ) * 50;
	}

	VectorCopy( ent->r.currentOrigin, origin );
	origin[2] += ( ent->r.maxs[2] - ent->r.mins[2] ) * 0.5f;

	return LaunchItem( item, origin, velocity, ent->s.number );
}

/*
================
Drop_Weapon

Tosses a weapon forward, from one of ent's tags if there is a tagName.
A player's ammo for the weapon goes with it; without a client the ammo is rolled
from the weapon's dropAmmoMin and dropAmmoMax.
================
*/
gentity_t *Drop_Weapon( gentity_t *ent, int weapon, const char *tagName ) {
	gclient_t *client;
	gitem_t *item;
	gentity_t *dropped;
	int ammoIndex;
	int clipIndex;
	int ammoCount;
	int clipCount;
	int clipSize;
	int min;
	int max;
	vec3_t spin;

	item = &bg_itemlist[weapon];
	client = ent->client;

	if ( client && !Com_BitCheck( client->ps.weapons, weapon ) ) {
		BG_TakePlayerWeapon( &client->ps, weapon );
		return NULL;
	}

	ammoIndex = BG_AmmoForWeapon( weapon );
	clipIndex = BG_ClipForWeapon( weapon );

	if ( BG_WeaponIsClipOnly( weapon ) && !client->ps.ammoclip[clipIndex] ) {
		BG_TakePlayerWeapon( &client->ps, weapon );
		return NULL;
	}

	dropped = Drop_Item( ent, item, 0, qfalse );

	if ( ent->client ) {
		ammoCount = ent->client->ps.ammo[ammoIndex];
		ent->client->ps.ammo[ammoIndex] = 0;
		clipCount = ent->client->ps.ammoclip[clipIndex];
		ent->client->ps.ammoclip[clipIndex] = 0;
		BG_TakePlayerWeapon( &ent->client->ps, weapon );
	} else {
		max = BG_GetInfoForWeapon( weapon )->dropAmmoMax;
		min = BG_GetInfoForWeapon( weapon )->dropAmmoMin;
		if ( max < min ) {
			max = BG_GetInfoForWeapon( weapon )->dropAmmoMin;
			min = BG_GetInfoForWeapon( weapon )->dropAmmoMax;
		}
		if ( !max && !min ) {
			clipSize = BG_GetAmmoClipSize( clipIndex );
			ammoCount = Q_ftol( ( random() + 1.0f ) * ( clipSize - 1 ) * 0.5f ) + 1;
			clipCount = Q_ftol( ( random() * 0.5f + 0.25f ) * ammoCount );
			ammoCount -= clipCount;
		} else if ( max < 0 ) {
			ammoCount = 0;
			clipCount = 0;
		} else {
			if ( max != min ) {
				ammoCount = min + rand() % ( max - min );
			} else {
				ammoCount = min;
			}
			if ( ammoCount <= 0 ) {
				ammoCount = 0;
				clipCount = 0;
			} else {
				clipSize = BG_GetAmmoClipSize( clipIndex );
				if ( clipSize ) {
					clipCount = rand() % clipSize;
				} else {
					clipCount = 0;
				}
				if ( clipCount >= ammoCount ) {
					clipCount = ammoCount;
					ammoCount = 0;
				} else {
					ammoCount -= clipCount;
				}
			}
		}
	}

	dropped->count = ammoCount;
	dropped->count2 = clipCount;
	if ( !ammoCount ) {
		dropped->count = -1;
	}
	if ( !clipCount ) {
		dropped->count2 = -1;
	}

	if ( tagName ) {
		float tagMatrix[16];

		if ( G_DObjGetWorldTagMatrix( ent, tagName, tagMatrix ) ) {
			vec3_t start;
			vec3_t angles;
			trace_t tr;

			VectorAdd( ent->r.mins, ent->r.maxs, start );
			VectorScale( start, 0.5f, start );
			VectorAdd( start, ent->r.currentOrigin, start );

			// trace from the middle of the entity to the tag
			trap_TraceCapsule( &tr, start, dropped->r.mins, dropped->r.maxs,
							   &tagMatrix[12], ent->s.number, MASK_ITEM );

			VectorCopy( tr.endpos, dropped->s.pos.trBase );
			VectorCopy( dropped->s.pos.trBase, dropped->r.currentOrigin );
			dropped->s.pos.trTime = level.time;

			Axis4ToAngles( tagMatrix, angles );
		}

		G_SetAngle( dropped, ent->r.currentAngles );

		VectorSet( spin, crandom() * 50, crandom() * 40, crandom() * 60 );
		dropped->s.apos.trType = TR_LINEAR;
		dropped->s.apos.trTime = level.time;
		VectorCopy( spin, dropped->s.apos.trDelta );
	}

	return dropped;
}

/*
================
Use_Item

Respawn the item
================
*/
void Use_Item( gentity_t *ent, gentity_t *other, gentity_t *activator ) {
	RespawnItem( ent );
}

//======================================================================

/*
================
FinishSpawningItem

Traces down to find where an item should rest, instead of letting them
free fall from their spawn points, and lays it flat on what it landed on.
================
*/
void FinishSpawningItem( gentity_t *ent ) {
	trace_t tr;
	vec3_t dest;
	vec3_t mins;
	vec3_t maxs;

	if ( ent->spawnflags & ITEM_SUSPENDED ) {
		G_SetOrigin( ent, ent->r.currentOrigin );
	} else {
		if ( ent->item->giType == IT_WEAPON ) {
			VectorSet( mins, -1, -1, -1 );
			VectorSet( maxs, 1, 1, 1 );
		} else {
			VectorSet( mins, -1, -1, 0 );
			VectorSet( maxs, 1, 1, 2 );
		}

		ent->r.svFlags |= SVF_CAPSULE;
		ent->s.eFlags |= EF_CAPSULE;

		VectorSet( dest, ent->r.currentOrigin[0], ent->r.currentOrigin[1],
				   ent->r.currentOrigin[2] - 4096 );
		trap_TraceCapsule( &tr, ent->r.currentOrigin, mins, maxs, dest, ent->s.number, MASK_ITEM );

		if ( tr.startsolid ) {
			vec3_t start;

			VectorCopy( ent->r.currentOrigin, start );
			start[2] -= ITEM_RADIUS;

			VectorSet( dest, ent->r.currentOrigin[0], ent->r.currentOrigin[1],
					   ent->r.currentOrigin[2] - 4096 );
			trap_TraceCapsule( &tr, start, mins, maxs, dest, ent->s.number, MASK_ITEM );
		}

		if ( tr.startsolid ) {
			const char *classname;

			classname = SL_ConvertToString( ent->classname );
			G_Printf( "FinishSpawningItem: %s startsolid at %s\n",
					  classname, vtos( ent->r.currentOrigin ) );
			G_FreeEntity( ent );
			return;
		}

		// allow to ride movers
		ent->s.groundEntityNum = tr.entityNum;
		G_SetOrigin( ent, tr.endpos );

		if ( tr.fraction < 1.0f ) {
			vec3_t axis[3];
			vec3_t angles;

			VectorCopy( tr.normal, axis[2] );
			AngleVectors( ent->r.currentAngles, axis[0], NULL, NULL );
			CrossProduct( axis[2], axis[0], axis[1] );
			CrossProduct( axis[1], axis[2], axis[0] );
			AxisToAngles( axis, angles );
			if ( bg_itemlist[ ent->s.index ].giType == IT_WEAPON ) {
				angles[ROLL] += 90;
			}
			G_SetAngle( ent, angles );
		}
	}

	trap_LinkEntity( ent );
}

/*
==============
ClearRegisteredItems
==============
*/
void ClearRegisteredItems( void ) {
	memset( itemRegistered, 0, sizeof( itemRegistered ) );

	// item 0 is always registered
	itemRegistered[0] = qtrue;
}

/*
===============
SaveRegisteredItems

Write the needed items to a config string so the client will know which ones to
precache.  The set is packed four items to a hexadecimal digit.
===============
*/
void SaveRegisteredItems( void ) {
	char string[MAX_ITEMS + 1];
	int i;
	int n;
	int bit;
	int nibble;

	level.bRegisterItems = qfalse;

	n = 0;
	nibble = 0;
	bit = 0;
	for ( i = 0 ; i < BG_NUM_ITEMS ; i++ ) {
		if ( IsItemRegistered( i ) ) {
			nibble += 1 << bit;
		}
		if ( ++bit == 4 ) {
			string[n++] = nibble + ( nibble < 10 ? '0' : 'a' - 10 );
			nibble = 0;
			bit = 0;
		}
	}
	if ( bit ) {
		string[n++] = nibble + ( nibble < 10 ? '0' : 'a' - 10 );
	}
	string[n] = 0;

	trap_SetConfigstring( CS_ITEMS, string );
}

/*
===============
RegisterItem

The item and its models will be added to the precache list.
===============
*/
void RegisterItem( int itemIndex, qboolean updateConfigString ) {
	const char *name;
	weaponFileInfo_t *weapInfo;
	int weapon;

	if ( IsItemRegistered( itemIndex ) ) {
		return;
	}

	if ( !level.initializing ) {
		name = bg_itemlist[itemIndex].pickup_name;
		if ( ( !name || !*name ) && itemIndex <= BG_GetNumWeapons() ) {
			name = BG_GetInfoForWeapon( itemIndex )->szInternalName;
		}
		if ( !name || !*name ) {
			name = "<<unknown>>";
		}
		Scr_Error( va( "game tried to register the item '%s' after initialization finished\n", name ) );
	}

	itemRegistered[itemIndex] = qtrue;

	if ( bg_itemlist[itemIndex].giType == IT_WEAPON ) {
		// register every weapon of the alt chain, not just this one
		weapon = itemIndex;
		do {
			itemRegistered[weapon] = qtrue;
			weapInfo = BG_GetInfoForWeapon( weapon );
			G_ModelIndex( weapInfo->worldModel );
			G_ModelIndex( weapInfo->projectileModel );
			weapon = weapInfo->altWeaponIndex;
		} while ( weapon && weapon != itemIndex );
	} else {
		if ( bg_itemlist[itemIndex].world_model[0] ) {
			G_ModelIndex( bg_itemlist[itemIndex].world_model[0] );
		}
		if ( bg_itemlist[itemIndex].world_model[1] ) {
			G_ModelIndex( bg_itemlist[itemIndex].world_model[1] );
		}
	}

	if ( updateConfigString ) {
		level.bRegisterItems = qtrue;
	}
}

/*
===============
IsItemRegistered
===============
*/
qboolean IsItemRegistered( int itemIndex ) {
	return itemRegistered[itemIndex];
}

/*
============
G_SpawnItem

Sets the clipping size and plants the object on the floor.

Items can't be immediately dropped to floor, because they might be on an entity
that hasn't spawned yet.
============
*/
void G_SpawnItem( gentity_t *ent, gitem_t *item ) {
	char    *noise;

	G_SpawnFloat( "random", "0", &ent->random );
	G_SpawnFloat( "wait", "0", &ent->wait );

	RegisterItem( item - bg_itemlist, qfalse );
	ent->item = item;

	G_SetModel( ent, item->world_model[0] );

	if ( G_SpawnString( "noise", 0, &noise ) ) {
		ent->noise_index = G_SoundAliasIndex( noise );
	}

	ent->physicsBounce = 0;

	if ( item->giType == IT_WEAPON ) {
		VectorSet( ent->r.mins, -1, -1, -1 );
		VectorSet( ent->r.maxs, 1, 1, 1 );
	} else {
		VectorSet( ent->r.mins, -1, -1, 0 );
		VectorSet( ent->r.maxs, 1, 1, 2 );
	}

	ent->r.svFlags |= SVF_CAPSULE;
	ent->s.eFlags |= EF_CAPSULE;
	ent->r.contents = ITEM_CONTENTS;

	ent->touch = Touch_Item_Auto;
	ent->s.eType = ET_ITEM;
	ent->s.index = ent->item - bg_itemlist;     // store item number in index
	G_DObjUpdate( ent );

	ent->s.clientNum = ENTITYNUM_WORLD;
	ent->use = Use_Item;
	ent->flags |= FL_SUPPORTS_LINKTO;

	if ( level.spawning ) {
		// some movers spawn on the second frame, so delay item spawns until
		// the third frame so they can ride trains
		G_SetAngle( ent, ent->r.currentAngles );
		ent->nextthink = level.time + 200;
		ent->think = FinishSpawningItem;
	} else {
		if ( !( ent->spawnflags & ITEM_SUSPENDED ) ) {
			ent->s.groundEntityNum = ENTITYNUM_NONE;
			if ( item->giType == IT_WEAPON ) {
				ent->r.currentAngles[ROLL] += 90;
			}
		}
		G_SetAngle( ent, ent->r.currentAngles );
		G_SetOrigin( ent, ent->r.currentOrigin );
		trap_LinkEntity( ent );
	}
}

/*
================
G_BounceItem
================
*/
void G_BounceItem( gentity_t *ent, trace_t *trace ) {
	vec3_t axis[3];
	float dot;
	int hitTime;

	{
		vec3_t velocity;

		// reflect the velocity on the trace plane
		hitTime = level.previousTime + (int)( ( level.time - level.previousTime ) * trace->fraction );
		BG_EvaluateTrajectoryDelta( &ent->s.pos, hitTime, velocity );
		dot = DotProduct( velocity, trace->normal );
		VectorMA( velocity, -2 * dot, trace->normal, ent->s.pos.trDelta );
	}

	// cut the velocity to keep from bouncing forever
	VectorScale( ent->s.pos.trDelta, ent->physicsBounce, ent->s.pos.trDelta );

	if ( trace->startsolid ) {
		vec3_t end;

		// squeezed into something: drop it straight out instead
		VectorCopy( ent->r.currentOrigin, end );
		end[2] -= 128;
		VectorClear( ent->s.pos.trDelta );
		if ( ent->s.eFlags & EF_CAPSULE ) {
			trap_TraceCapsule( trace, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, end,
							   ent->s.number, MASK_ITEM );
		} else {
			trap_Trace( trace, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, end,
						ent->s.number, MASK_ITEM );
		}
	}

	// check for stop
	if ( trace->normal[2] > 0 && ent->s.pos.trDelta[2] < 40 ) {
		vec3_t angles;
		float lift;

		lift = ( ( rand() / 32768.0f ) + 1.0f ) * 0.5f;
		trace->endpos[2] += lift;     // make sure it is off ground
		G_SetOrigin( ent, trace->endpos );
		ent->s.groundEntityNum = trace->entityNum;

		// lay it flat on the surface it settled against
		VectorCopy( trace->normal, axis[2] );
		AngleVectors( ent->r.currentAngles, axis[0], NULL, NULL );
		CrossProduct( axis[2], axis[0], axis[1] );
		CrossProduct( axis[1], axis[2], axis[0] );
		AxisToAngles( axis, angles );
		if ( bg_itemlist[ ent->s.index ].giType == IT_WEAPON ) {
			angles[ROLL] += 90;
		}
		G_SetAngle( ent, angles );
		trap_LinkEntity( ent );
		return;
	}

	VectorAdd( ent->r.currentOrigin, trace->normal, ent->r.currentOrigin );
	VectorCopy( ent->r.currentOrigin, ent->s.pos.trBase );
	ent->s.pos.trTime = level.time;
}

/*
================
G_RunItem
================
*/
void G_RunItem( gentity_t *ent ) {
	vec3_t origin;
	trace_t tr;
	int contents;
	int mask;

	// if groundentity has been set to -1, it may have been pushed off an edge
	if ( ent->s.groundEntityNum == ENTITYNUM_NONE ) {
		if ( ent->s.pos.trType != TR_GRAVITY ) {
			ent->s.pos.trType = TR_GRAVITY;
			ent->s.pos.trTime = level.time;
		}
	}

	if ( ent->s.pos.trType == TR_STATIONARY || ent->s.pos.trType == TR_GRAVITY_PAUSED ) {
		// check think function
		G_RunThink( ent );
		return;
	}

	// get current position
	BG_EvaluateTrajectory( &ent->s.pos, level.time, origin );

	// trace a line from the previous position to the current position
	if ( ent->clipmask ) {
		mask = ent->clipmask;
	} else {
		mask = MASK_ITEM_CLIP;
	}
	if ( ent->s.eFlags & EF_CAPSULE ) {
		trap_TraceCapsule( &tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, origin,
						   ent->r.ownerNum, mask );
	} else {
		trap_Trace( &tr, ent->r.currentOrigin, ent->r.mins, ent->r.maxs, origin,
					ent->r.ownerNum, mask );
	}

	VectorCopy( tr.endpos, ent->r.currentOrigin );

	if ( tr.startsolid ) {
		tr.fraction = 0;
	}

	trap_LinkEntity( ent );     // FIXME: avoid this for stationary?

	// check think function
	G_RunThink( ent );

	if ( !ent->inuse ) {
		return;
	}
	if ( tr.fraction == 1 ) {
		return;
	}

	// if it is in a nodrop volume, remove it
	contents = trap_PointContents( ent->r.currentOrigin, -1, CONTENTS_NODROP );
	if ( contents ) {
		G_FreeEntity( ent );
		return;
	}

	G_BounceItem( ent, &tr );
}
