// g_client_script_cmd.cpp

#include "g_local.h"

/*
==============
GET_PLAYER_ENTITY

Makes sure the method was called on a player.  Scr_Error does not return.
==============
*/
#define GET_PLAYER_ENTITY( ent, entnum ) \
	do { \
		if ( ( entnum ) < MAX_GENTITIES ) { \
			( ent ) = &g_entities[( entnum )]; \
			if ( !( ent )->client ) { \
				Scr_Error( va( "entity %i is not a player", ( entnum ) ) ); \
			} \
		} else { \
			Scr_Error( va( "%i is not a valid entity number", ( entnum ) ) ); \
			( ent ) = NULL; \
		} \
	} while ( 0 )

/*
==============
PlayerCmd_giveWeapon

Give the player a weapon along with its starting ammo
==============
*/
void PlayerCmd_giveWeapon( unsigned int entnum ) {
	gentity_t   *ent;
	int weapon;
	qboolean hadWeapon;
	int count;

	GET_PLAYER_ENTITY( ent, entnum );

	weapon = (byte)BG_GetWeaponIndexForName( Scr_GetString( 0 ) );

	hadWeapon = Com_BitCheck( ent->client->ps.weapons, weapon );

	if ( !BG_GetEmptySlotForWeapon( &ent->client->ps, weapon ) ) {
		Scr_ParamError( 0, "Can not give player weapon without having an empty weapon slot\n" );
	}

	BG_GivePlayerWeapon( &ent->client->ps, weapon );

	count = BG_GetInfoForWeapon( weapon )->startAmmo
			- ent->client->ps.ammo[BG_AmmoForWeapon( weapon )];
	if ( count > 0 ) {
		Add_Ammo( ent, weapon, count, !hadWeapon );
	}
}

/*
==============
PlayerCmd_takeWeapon

Take a weapon and its ammo away from the player
==============
*/
void PlayerCmd_takeWeapon( unsigned int entnum ) {
	gentity_t   *ent;
	int weapon;

	GET_PLAYER_ENTITY( ent, entnum );

	weapon = (byte)BG_GetWeaponIndexForName( Scr_GetString( 0 ) );

	ent->client->ps.ammo[BG_AmmoForWeapon( weapon )] = 0;
	ent->client->ps.ammoclip[BG_ClipForWeapon( weapon )] = 0;

	BG_TakePlayerWeapon( &ent->client->ps, weapon );
}

/*
==============
PlayerCmd_takeAllWeapons

Take every weapon and all ammo away from the player
==============
*/
void PlayerCmd_takeAllWeapons( unsigned int entnum ) {
	gentity_t   *ent;
	int i;

	GET_PLAYER_ENTITY( ent, entnum );

	ent->client->ps.weapon = 0;

	for ( i = 1; i <= BG_GetNumWeapons(); i++ ) {
		ent->client->ps.ammo[BG_AmmoForWeapon( i )] = 0;
		ent->client->ps.ammoclip[BG_ClipForWeapon( i )] = 0;
		BG_TakePlayerWeapon( &ent->client->ps, i );
	}
}

/*
==============
PlayerCmd_getCurrentWeapon

Returns the name of the weapon in hand, or "none"
==============
*/
void PlayerCmd_getCurrentWeapon( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( (int)ent->client->ps.weapon > 0 ) {
		Scr_AddString( BG_GetInfoForWeapon( ent->client->ps.weapon )->szInternalName );
	} else {
		Scr_AddString( "none" );
	}
}

/*
==============
PlayerCmd_hasWeapon

Returns true if the player has the named weapon
==============
*/
void PlayerCmd_hasWeapon( unsigned int entnum ) {
	gentity_t   *ent;
	int weapon;

	GET_PLAYER_ENTITY( ent, entnum );

	weapon = (byte)BG_GetWeaponIndexForName( Scr_GetString( 0 ) );

	if ( Com_BitCheck( ent->client->ps.weapons, weapon ) ) {
		Scr_AddBool( qtrue );
	} else {
		Scr_AddBool( qfalse );
	}
}

/*
==============
PlayerCmd_switchToWeapon

Switch to the named weapon if the player has it, returns true if so
==============
*/
void PlayerCmd_switchToWeapon( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *weaponName;
	int weapon;

	GET_PLAYER_ENTITY( ent, entnum );

	weaponName = Scr_GetString( 0 );
	weapon = BG_GetWeaponIndexForName( weaponName );
	if ( !weapon ) {
		Scr_ParamError( 0, va( "unknown weapon '%s'", weaponName ) );
	}

	if ( Com_BitCheck( ent->client->ps.weapons, weapon ) ) {
		BG_SelectWeaponIndex( weapon );
		Scr_AddBool( qtrue );
	} else {
		Scr_AddBool( qfalse );
	}
}

/*
==============
PlayerCmd_giveStartAmmo

Top up the named weapon's ammo to its starting amount
==============
*/
void PlayerCmd_giveStartAmmo( unsigned int entnum ) {
	gentity_t   *ent;
	int weapon;
	int count;

	GET_PLAYER_ENTITY( ent, entnum );

	weapon = (byte)BG_GetWeaponIndexForName( Scr_GetString( 0 ) );

	if ( Com_BitCheck( ent->client->ps.weapons, weapon ) ) {
		count = BG_GetInfoForWeapon( weapon )->startAmmo
				- ent->client->ps.ammo[BG_AmmoForWeapon( weapon )];
		if ( count > 0 ) {
			Add_Ammo( ent, weapon, count, qfalse );
		}
	}
}

/*
==============
PlayerCmd_giveMaxAmmo

Top up the named weapon's ammo to the maximum for its ammo type
==============
*/
void PlayerCmd_giveMaxAmmo( unsigned int entnum ) {
	gentity_t   *ent;
	int weapon;
	const weaponFileInfo_t  *weapInfo;
	int count;

	GET_PLAYER_ENTITY( ent, entnum );

	weapon = (byte)BG_GetWeaponIndexForName( Scr_GetString( 0 ) );

	if ( Com_BitCheck( ent->client->ps.weapons, weapon ) ) {
		weapInfo = BG_GetInfoForWeapon( weapon );
		count = BG_GetAmmoTypeMax( weapInfo->ammoIndex )
				- ent->client->ps.ammo[weapInfo->ammoIndex];
		if ( count > 0 ) {
			Add_Ammo( ent, weapon, count, qfalse );
		}
	}
}

/*
==============
PlayerCmd_getFractionStartAmmo

Returns the named weapon's ammo as a fraction of its starting amount
==============
*/
void PlayerCmd_getFractionStartAmmo( unsigned int entnum ) {
	gentity_t   *ent;
	int weapon;
	int ammo;

	GET_PLAYER_ENTITY( ent, entnum );

	weapon = (byte)BG_GetWeaponIndexForName( Scr_GetString( 0 ) );

	if ( Com_BitCheck( ent->client->ps.weapons, weapon ) ) {
		if ( BG_GetInfoForWeapon( weapon )->startAmmo < 1 ) {
			Scr_AddFloat( 1.0 );
			return;
		}

		ammo = ent->client->ps.ammo[BG_AmmoForWeapon( weapon )];
		if ( ammo < 1 ) {
			Scr_AddFloat( 0 );
			return;
		}

		Scr_AddFloat( ammo / (float)BG_GetInfoForWeapon( weapon )->startAmmo );
	} else {
		Scr_AddFloat( 1.0 );
	}
}

/*
==============
PlayerCmd_getFractionMaxAmmo

Returns the named weapon's ammo as a fraction of the maximum
==============
*/
void PlayerCmd_getFractionMaxAmmo( unsigned int entnum ) {
	gentity_t   *ent;
	int weapon;
	int clipIndex;
	int ammoIndex;

	GET_PLAYER_ENTITY( ent, entnum );

	weapon = (byte)BG_GetWeaponIndexForName( Scr_GetString( 0 ) );

	if ( Com_BitCheck( ent->client->ps.weapons, weapon ) ) {
		// a clip-only weapon's ammo is its clip
		if ( BG_WeaponIsClipOnly( weapon ) ) {
			clipIndex = BG_ClipForWeapon( weapon );
			if ( BG_GetAmmoClipSize( clipIndex ) < 1 ) {
				Scr_AddFloat( 1.0f );
				return;
			}

			if ( ent->client->ps.ammoclip[clipIndex] < 1 ) {
				Scr_AddFloat( 0 );
				return;
			}

			Scr_AddFloat( (float)ent->client->ps.ammoclip[clipIndex] / BG_GetAmmoClipSize( clipIndex ) );
		} else {
			ammoIndex = BG_AmmoForWeapon( weapon );
			if ( BG_GetAmmoTypeMax( ammoIndex ) < 1 ) {
				Scr_AddFloat( 1.0f );
				return;
			}

			if ( ent->client->ps.ammo[ammoIndex] < 1 ) {
				Scr_AddFloat( 0 );
				return;
			}

			Scr_AddFloat( (float)ent->client->ps.ammo[ammoIndex] / BG_GetAmmoTypeMax( ammoIndex ) );
		}
	} else {
		Scr_AddFloat( 1.0f );
	}
}

/*
==============
PlayerCmd_setOrigin

Move the player without lerping
==============
*/
void PlayerCmd_setOrigin( unsigned int entnum ) {
	gentity_t   *ent;
	vec3_t origin;

	GET_PLAYER_ENTITY( ent, entnum );

	Scr_GetVector( 0, origin );
	SetClientOrigin( ent, origin );
}

void PlayerCmd_SetVelocity( unsigned int entnum ) {
	gentity_t   *ent;
	vec3_t velocity;

	GET_PLAYER_ENTITY( ent, entnum );

	Scr_GetVector( 0, velocity );
	VectorCopy( velocity, ent->client->ps.velocity );
}

/*
==============
PlayerCmd_setAngles

Set the player's view angles
==============
*/
void PlayerCmd_setAngles( unsigned int entnum ) {
	gentity_t   *ent;
	vec3_t angles;

	GET_PLAYER_ENTITY( ent, entnum );

	Scr_GetVector( 0, angles );
	SetClientViewAngle( ent, angles );
}

/*
==============
PlayerCmd_useButtonPressed

Returns 1 if the use button is held
==============
*/
void PlayerCmd_useButtonPressed( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( ent->client->buttons & BUTTON_ACTIVATE ) {
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}

/*
==============
PlayerCmd_attackButtonPressed

Returns 1 if the attack button is held
==============
*/
void PlayerCmd_attackButtonPressed( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( ent->client->buttons & BUTTON_ATTACK ) {
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}

/*
==============
PlayerCmd_meleeButtonPressed

Returns 1 if the melee button is held
==============
*/
void PlayerCmd_meleeButtonPressed( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( ent->client->buttons & BUTTON_MELEE ) {
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}

/*
==============
PlayerCmd_isOnGround

Returns 1 if the player is standing on something
==============
*/
void PlayerCmd_isOnGround( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( ent->client->ps.groundEntityNum != ENTITYNUM_NONE ) {
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}

/*
==============
PlayerCmd_SetViewmodel

Set the player's first person weapon model
==============
*/
void PlayerCmd_SetViewmodel( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	ent->client->ps.viewmodelIndex = G_ModelIndex( Scr_GetString( 0 ) );
}

void PlayerCmd_AllowStand( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( Scr_GetBool( 0 ) ) {
		ent->client->ps.pm_flags &= ~PMF_NO_STAND;
	} else {
		ent->client->ps.pm_flags |= PMF_NO_STAND;
	}
}

void PlayerCmd_AllowCrouch( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( Scr_GetBool( 0 ) ) {
		ent->client->ps.pm_flags &= ~PMF_NO_CROUCH;
	} else {
		ent->client->ps.pm_flags |= PMF_NO_CROUCH;
	}
}

void PlayerCmd_AllowProne( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( Scr_GetBool( 0 ) ) {
		ent->client->ps.pm_flags &= ~PMF_NO_PRONE;
	} else {
		ent->client->ps.pm_flags |= PMF_NO_PRONE;
	}
}

void PlayerCmd_AllowLeanLeft( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( Scr_GetBool( 0 ) ) {
		ent->client->ps.pm_flags &= ~PMF_NO_LEAN_LEFT;
	} else {
		ent->client->ps.pm_flags |= PMF_NO_LEAN_LEFT;
	}
}

void PlayerCmd_AllowLeanRight( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( Scr_GetBool( 0 ) ) {
		ent->client->ps.pm_flags &= ~PMF_NO_LEAN_RIGHT;
	} else {
		ent->client->ps.pm_flags |= PMF_NO_LEAN_RIGHT;
	}
}

/*
==============
PlayerCmd_OpenMenu

Open a script menu on the player's screen, returns 1 if sent
==============
*/
void PlayerCmd_OpenMenu( unsigned int entnum ) {
	gentity_t   *ent;
	int menuIndex;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( ent->client->sess.connected == CON_CONNECTED ) {
		menuIndex = GScr_GetScriptMenuIndex( Scr_GetString( 0 ) );
		trap_SendServerCommand( entnum, va( "popupopen %i", menuIndex ) );
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}

/*
==============
PlayerCmd_OpenMenuNoMouse

Open a script menu without the mouse cursor, returns 1 if sent
==============
*/
void PlayerCmd_OpenMenuNoMouse( unsigned int entnum ) {
	gentity_t   *ent;
	int menuIndex;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( ent->client->sess.connected == CON_CONNECTED ) {
		menuIndex = GScr_GetScriptMenuIndex( Scr_GetString( 0 ) );
		trap_SendServerCommand( entnum, va( "popupopen %i 1", menuIndex ) );
		Scr_AddInt( 1 );
	} else {
		Scr_AddInt( 0 );
	}
}

/*
==============
PlayerCmd_CloseMenu

Close the player's script menu
==============
*/
void PlayerCmd_CloseMenu( unsigned int entnum ) {
	trap_SendServerCommand( entnum, "popupclose" );
}

/*
==============
PlayerCmd_FreezeControls

Freeze or unfreeze the player's controls
==============
*/
void PlayerCmd_FreezeControls( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	ent->client->bFrozen = Scr_GetBool( 0 );
}

/*
==============
PlayerCmd_SetReverb

Set the reverb room type, wet level and fade time for the player
==============
*/
void PlayerCmd_SetReverb( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *roomType;
	float wetLevel;
	float fadeTime;

	GET_PLAYER_ENTITY( ent, entnum );

	fadeTime = 0;
	wetLevel = 0.5f;

	switch ( Scr_GetNumParam() ) {
	case 3:
		fadeTime = Scr_GetFloat( 2 );
	case 2:
		wetLevel = Scr_GetFloat( 1 );
	case 1:
		roomType = Scr_GetString( 0 );
		trap_SendServerCommand( entnum, va( "reverb \"%s\" %g %g", roomType, wetLevel, fadeTime ) );
		break;
	default:
		Scr_Error( "USAGE: player setReverb(\"roomtype\", wetlevel = 0.5, fadetime = 1);\n"
				   "wetlevel is a float from 0 (no effect) to 1 (full effect), "
				   "fadetime is in sec and just modifies wetlevel\n" );
		break;
	}
}

/*
==============
ScrCmd_IsLookingAt

Returns 1 if the player is looking at the given entity
==============
*/
void ScrCmd_IsLookingAt( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	Scr_AddInt( ent->client->pLookatEnt == Scr_GetEntity( 0 ) );
}

/*
==============
ScrCmd_PlayLocalSound

Play a sound alias only this player hears
==============
*/
void ScrCmd_PlayLocalSound( unsigned int entnum ) {
	gentity_t   *ent;
	const char  *aliasName;

	GET_PLAYER_ENTITY( ent, entnum );

	aliasName = Scr_GetString( 0 );
	if ( !trap_Com_SoundAliasString( aliasName ) ) {
		Scr_ParamError( 0, va( "unknown sound alias '%s'", aliasName ) );
	}

	trap_SendServerCommand( entnum, va( "ls %i", G_SoundAliasIndex( aliasName ) ) );
}

void ScrCmd_SetAutoPickup( unsigned int entnum ) {
	gentity_t   *ent;

	GET_PLAYER_ENTITY( ent, entnum );

	if ( Scr_GetBool( 0 ) ) {
		ent->client->noAutoPickup = qfalse;
	} else {
		ent->client->noAutoPickup = qtrue;
	}
}

/*
==============
PlayerCmd_GetWeaponSlotWeapon

Returns the name of the weapon in a weapon slot, or "none"
==============
*/
void PlayerCmd_GetWeaponSlotWeapon( unsigned int entnum ) {
	gentity_t   *ent;
	unsigned short name;
	int slot;
	int weapon;

	GET_PLAYER_ENTITY( ent, entnum );

	name = Scr_GetConstString( 0 );
	slot = BG_GetWeaponSlotForName( SL_ConvertToString( name ) );
	if ( !slot ) {
		Scr_ParamError( 0, va( "Unknown weaponslot name %s. Valid weaponslots are "
							   "\"primary\", \"primaryb\", \"pistol\", \"grenade\", and \"smokegrenade\"",
							   SL_ConvertToString( name ) ) );
	}

	weapon = ent->client->ps.weaponslots[slot];
	if ( !weapon ) {
		Scr_AddConstString( scr_const.none );
	} else {
		Scr_AddString( BG_GetInfoForWeapon( weapon )->szInternalName );
	}
}

/*
==============
PlayerCmd_SetWeaponSlotWeapon

Put a weapon in a weapon slot, replacing the one there
==============
*/
void PlayerCmd_SetWeaponSlotWeapon( unsigned int entnum ) {
	gentity_t   *ent;
	unsigned short name;
	int slot;
	const char  *weaponName;
	int weapon;
	int oldWeapon;
	qboolean moveToPrimaryB;
	const char *actualSlotName;
	const char *requestedSlotName;

	moveToPrimaryB = qfalse;

	GET_PLAYER_ENTITY( ent, entnum );

	name = Scr_GetConstString( 0 );
	slot = BG_GetWeaponSlotForName( SL_ConvertToString( name ) );
	if ( !slot ) {
		Scr_ParamError( 0, va( "Unknown weaponslot name %s. Valid weaponslots are "
							   "\"primary\", \"primaryb\", \"pistol\", \"grenade\", and \"smokegrenade\"",
							   SL_ConvertToString( name ) ) );
	}

	weaponName = Scr_GetString( 1 );
	if ( !Q_stricmp( weaponName, "none" ) ) {
		weapon = 0;
	} else {
		const weaponFileInfo_t *info;

		weapon = (byte)BG_GetWeaponIndexForName( weaponName );
		if ( !weapon ) {
			Scr_ParamError( 1, va( "Unknown weapon %s.", weaponName ) );
		}

		/* primary and primaryb hold the same class of weapon */
		info = BG_GetInfoForWeapon( weapon );
		if ( info->weaponSlot != slot
			 && ( ( info->weaponSlot != WEAPSLOT_PRIMARY && info->weaponSlot != WEAPSLOT_PRIMARYB )
				  || ( slot != WEAPSLOT_PRIMARY && slot != WEAPSLOT_PRIMARYB ) ) ) {
			requestedSlotName = BG_GetWeaponSlotNameForIndex( (weapSlot_t)slot );
			actualSlotName = BG_GetWeaponSlotNameForIndex( info->weaponSlot );
			Scr_ParamError( 1, va( "Weapon %s goes in the %s weaponslot, not the %s weaponslot.",
								   weaponName, actualSlotName,
								   requestedSlotName ) );
		}
	}

	oldWeapon = ent->client->ps.weaponslots[slot];
	if ( oldWeapon ) {
		BG_TakePlayerWeapon( &ent->client->ps, oldWeapon );
	}

	if ( weapon ) {
		/* BG_GivePlayerWeapon fills the first free slot, so a primaryb with an
		   empty primary lands in the wrong one and has to be moved across */
		if ( slot == WEAPSLOT_PRIMARYB && !ent->client->ps.weaponslots[WEAPSLOT_PRIMARY] ) {
			moveToPrimaryB = qtrue;
		}

		BG_GivePlayerWeapon( &ent->client->ps, weapon );

		if ( moveToPrimaryB ) {
			ent->client->ps.weaponslots[WEAPSLOT_PRIMARYB] =
				ent->client->ps.weaponslots[WEAPSLOT_PRIMARY];
			ent->client->ps.weaponslots[WEAPSLOT_PRIMARY] = 0;
		}
	}
}

/*
==============
PlayerCmd_GetWeaponSlotAmmo

Returns the ammo of the weapon in a slot (the clip for clip-only weapons)
==============
*/
void PlayerCmd_GetWeaponSlotAmmo( unsigned int entnum ) {
	gentity_t   *ent;
	unsigned short name;
	int slot;
	int weapon;

	GET_PLAYER_ENTITY( ent, entnum );

	name = Scr_GetConstString( 0 );
	slot = BG_GetWeaponSlotForName( SL_ConvertToString( name ) );
	if ( !slot ) {
		Scr_ParamError( 0, va( "Unknown weaponslot name %s. Valid weaponslots are "
							   "\"primary\", \"primaryb\", \"pistol\", \"grenade\", and \"smokegrenade\"",
							   SL_ConvertToString( name ) ) );
	}

	weapon = ent->client->ps.weaponslots[slot];
	if ( !weapon ) {
		Scr_AddInt( 0 );
		return;
	}

	if ( BG_WeaponIsClipOnly( weapon ) ) {
		Scr_AddInt( ent->client->ps.ammoclip[BG_ClipForWeapon( weapon )] );
	} else {
		Scr_AddInt( ent->client->ps.ammo[BG_AmmoForWeapon( weapon )] );
	}
}

/*
==============
PlayerCmd_SetWeaponSlotAmmo

Set the ammo of the weapon in a slot (the clip for clip-only weapons)
==============
*/
void PlayerCmd_SetWeaponSlotAmmo( unsigned int entnum ) {
	gentity_t   *ent;
	unsigned short name;
	int slot;
	int ammo;
	int weapon;
	const weaponFileInfo_t  *weapInfo;
	int index;

	GET_PLAYER_ENTITY( ent, entnum );

	name = Scr_GetConstString( 0 );
	slot = BG_GetWeaponSlotForName( SL_ConvertToString( name ) );
	if ( !slot ) {
		Scr_ParamError( 0, va( "Unknown weaponslot name %s. Valid weaponslots are "
							   "\"primary\", \"primaryb\", \"pistol\", \"grenade\", and \"smokegrenade\"",
							   SL_ConvertToString( name ) ) );
	}

	ammo = Scr_GetInt( 1 );

	weapon = ent->client->ps.weaponslots[slot];
	if ( !weapon ) {
		return;
	}

	weapInfo = BG_GetInfoForWeapon( weapon );
	if ( weapInfo->clipOnly ) {
		index = weapInfo->clipIndex;
		if ( index ) {
			if ( ammo < 0 ) {
				ammo = 0;
			} else if ( ammo > BG_GetAmmoClipSize( index ) ) {
				ammo = BG_GetAmmoClipSize( index );
			}
			ent->client->ps.ammoclip[index] = ammo;
		}
	} else {
		index = weapInfo->ammoIndex;
		if ( index ) {
			if ( ammo < 0 ) {
				ammo = 0;
			} else if ( ammo > BG_GetAmmoTypeMax( index ) ) {
				ammo = BG_GetAmmoTypeMax( index );
			}
			ent->client->ps.ammo[index] = ammo;
		}
	}
}

/*
==============
PlayerCmd_GetWeaponSlotClipAmmo

Returns the ammo in the clip of the weapon in a slot
==============
*/
void PlayerCmd_GetWeaponSlotClipAmmo( unsigned int entnum ) {
	gentity_t   *ent;
	unsigned short name;
	int slot;
	int weapon;
	int clipIndex;

	GET_PLAYER_ENTITY( ent, entnum );

	name = Scr_GetConstString( 0 );
	slot = BG_GetWeaponSlotForName( SL_ConvertToString( name ) );
	if ( !slot ) {
		Scr_ParamError( 0, va( "Unknown weaponslot name %s. Valid weaponslots are "
							   "\"primary\", \"primaryb\", \"pistol\", \"grenade\", and \"smokegrenade\"",
							   SL_ConvertToString( name ) ) );
	}

	weapon = ent->client->ps.weaponslots[slot];
	if ( !weapon ) {
		Scr_AddInt( 0 );
		return;
	}

	clipIndex = BG_ClipForWeapon( weapon );
	if ( !clipIndex ) {
		Scr_AddInt( 0 );
		return;
	}

	Scr_AddInt( ent->client->ps.ammoclip[clipIndex] );
}

/*
==============
PlayerCmd_SetWeaponSlotClipAmmo

Set the ammo in the clip of the weapon in a slot
==============
*/
void PlayerCmd_SetWeaponSlotClipAmmo( unsigned int entnum ) {
	gentity_t   *ent;
	unsigned short name;
	int slot;
	int ammo;
	int weapon;
	int clipIndex;

	GET_PLAYER_ENTITY( ent, entnum );

	name = Scr_GetConstString( 0 );
	slot = BG_GetWeaponSlotForName( SL_ConvertToString( name ) );
	if ( !slot ) {
		Scr_ParamError( 0, va( "Unknown weaponslot name %s. Valid weaponslots are "
							   "\"primary\", \"primaryb\", \"pistol\", \"grenade\", and \"smokegrenade\"",
							   SL_ConvertToString( name ) ) );
	}

	ammo = Scr_GetInt( 1 );

	weapon = ent->client->ps.weaponslots[slot];
	if ( !weapon ) {
		Scr_AddInt( 0 );
		return;
	}

	clipIndex = BG_ClipForWeapon( weapon );
	if ( clipIndex ) {
		if ( ammo < 0 ) {
			ammo = 0;
		}
		if ( ammo > BG_GetAmmoClipSize( clipIndex ) ) {
			ammo = BG_GetAmmoClipSize( clipIndex );
		}
		ent->client->ps.ammoclip[clipIndex] = ammo;
	}
}

static const BuiltinMethodDef player_methods[] = {
	{ "giveweapon",             PlayerCmd_giveWeapon },
	{ "takeweapon",             PlayerCmd_takeWeapon },
	{ "takeallweapons",         PlayerCmd_takeAllWeapons },
	{ "getcurrentweapon",       PlayerCmd_getCurrentWeapon },
	{ "hasweapon",              PlayerCmd_hasWeapon },
	{ "switchtoweapon",         PlayerCmd_switchToWeapon },
	{ "givestartammo",          PlayerCmd_giveStartAmmo },
	{ "givemaxammo",            PlayerCmd_giveMaxAmmo },
	{ "getfractionstartammo",   PlayerCmd_getFractionStartAmmo },
	{ "getfractionmaxammo",     PlayerCmd_getFractionMaxAmmo },
	{ "setorigin",              PlayerCmd_setOrigin },
	{ "setvelocity",            PlayerCmd_SetVelocity },
	{ "setplayerangles",        PlayerCmd_setAngles },
	{ "usebuttonpressed",       PlayerCmd_useButtonPressed },
	{ "attackbuttonpressed",    PlayerCmd_attackButtonPressed },
	{ "meleebuttonpressed",     PlayerCmd_meleeButtonPressed },
	{ "isonground",             PlayerCmd_isOnGround },
	{ "setviewmodel",           PlayerCmd_SetViewmodel },
	{ "allowstand",             PlayerCmd_AllowStand },
	{ "allowcrouch",            PlayerCmd_AllowCrouch },
	{ "allowprone",             PlayerCmd_AllowProne },
	{ "allowleanleft",          PlayerCmd_AllowLeanLeft },
	{ "allowleanright",         PlayerCmd_AllowLeanRight },
	{ "openmenu",               PlayerCmd_OpenMenu },
	{ "openmenunomouse",        PlayerCmd_OpenMenuNoMouse },
	{ "closemenu",              PlayerCmd_CloseMenu },
	{ "freezecontrols",         PlayerCmd_FreezeControls },
	{ "setreverb",              PlayerCmd_SetReverb },
	{ "islookingat",            ScrCmd_IsLookingAt },
	{ "playlocalsound",         ScrCmd_PlayLocalSound },
	{ "setautopickup",          ScrCmd_SetAutoPickup },
	{ "getweaponslotweapon",    PlayerCmd_GetWeaponSlotWeapon },
	{ "setweaponslotweapon",    PlayerCmd_SetWeaponSlotWeapon },
	{ "getweaponslotammo",      PlayerCmd_GetWeaponSlotAmmo },
	{ "setweaponslotammo",      PlayerCmd_SetWeaponSlotAmmo },
	{ "getweaponslotclipammo",  PlayerCmd_GetWeaponSlotClipAmmo },
	{ "setweaponslotclipammo",  PlayerCmd_SetWeaponSlotClipAmmo },
};

/*
==============
Player_GetMethod

Resolves a method name for Scr_GetMethod and points *pName at the
table's own copy of the string
==============
*/
BuiltinMethod Player_GetMethod( const char **pName ) {
	unsigned int i;

	for ( i = 0; i < sizeof( player_methods ) / sizeof( player_methods[0] ); i++ ) {
		if ( !strcmp( *pName, player_methods[i].actionString ) ) {
			*pName = player_methods[i].actionString;
			return player_methods[i].actionFunc;
		}
	}

	return NULL;
}
