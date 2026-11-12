// g_cmds.cpp -- client console commands

#include <float.h>

#include "g_local.h"

// the contents of the vehicle the player is in
#define CONTENTS_VEHICLE        0x00200000

/*
==================
isWeapon
==================
*/
qboolean isWeapon( gentity_t *ent ) {
	if ( ent->s.eType == ET_ITEM && bg_itemlist[ent->item - bg_itemlist].giType == IT_WEAPON ) {
		return qtrue;
	}

	return qfalse;
}

/*
==================
CheatsOk
==================
*/
qboolean CheatsOk( gentity_t *ent ) {
	if ( !g_cheats.integer ) {
		trap_SendServerCommand( ent - g_entities, va( "print \"GAME_CHEATSNOTENABLED\"" ) );
		return qfalse;
	}
	if ( ent->health <= 0 ) {
		trap_SendServerCommand( ent - g_entities, va( "print \"GAME_MUSTBEALIVECOMMAND\"" ) );
		return qfalse;
	}
	return qtrue;
}

/*
==================
ConcatArgs
==================
*/
char *ConcatArgs( int start ) {
	int i, c, tlen;
	static char line[MAX_STRING_CHARS];
	int len;
	char arg[MAX_STRING_CHARS];

	len = 0;
	c = trap_Argc();
	for ( i = start ; i < c ; i++ ) {
		trap_Argv( i, arg, sizeof( arg ) );
		tlen = strlen( arg );
		if ( len + tlen >= MAX_STRING_CHARS - 1 ) {
			break;
		}
		memcpy( line + len, arg, tlen );
		len += tlen;

		if ( i != c - 1 ) {
			line[len] = ' ';
			len++;
		}
	}

	line[len] = 0;

	return line;
}

/*
==================
SanitizeString

Remove case and control characters
==================
*/
void SanitizeString( char *in, char *out ) {
	while ( *in ) {
		if ( *in == 27 ) {
			in += 2;        // skip color code
			continue;
		}
		if ( *in < 32 ) {
			in++;
			continue;
		}
		*out++ = tolower( *in++ );
	}
	*out = 0;
}

/*
==================
G_setfog

Takes the fog string: near far density r g b time
==================
*/
void G_setfog( const char *fogString ) {
	float fogNear, fogFar, fogScalar, fogTime;
	vec3_t fogColor;

	trap_SendServerCommand( -1, va( "fog %s", fogString ) );

	level.fFogOpaqueDist = FLT_MAX;
	level.fFogOpaqueDistSqrd = FLT_MAX;

	if ( sscanf( fogString, "%f %f %f %f %f %f %f", &fogNear, &fogFar, &fogScalar,
				 &fogColor[0], &fogColor[1], &fogColor[2], &fogTime ) == 7
		 && fogScalar >= 1.0f ) {
		level.fFogOpaqueDist = fogFar * 0.828f;
		level.fFogOpaqueDistSqrd = level.fFogOpaqueDist * level.fFogOpaqueDist;
	}
}

/*
==================
Cmd_Fogswitch_f
==================
*/
void Cmd_Fogswitch_f( void ) {
	G_setfog( ConcatArgs( 1 ) );
}

/*
==================
Cmd_SetSoundLength_f

The client tells the game how long a sound alias it played with a
notify lasts: sl <entnum> <msec>
==================
*/
void Cmd_SetSoundLength_f( void ) {
	char buffer[256];
	int entnum;
	int duration;

	if ( trap_Argc() != 3 ) {
		G_Error( "'sl' client command received with %i parameters instead of 2", trap_Argc() );
		return;
	}

	trap_Argv( 1, buffer, sizeof( buffer ) );
	entnum = atoi( buffer );
	trap_Argv( 2, buffer, sizeof( buffer ) );
	duration = atoi( buffer );

	if ( entnum < 0 || entnum >= MAX_GENTITIES ) {
		G_Error( "'sl' client command received with entnum %i", entnum );
		return;
	}

	if ( level.gentities[entnum].snd_wait.duration < duration ) {
		level.gentities[entnum].snd_wait.duration = duration;
	}
}

/*
==================
Cmd_Give_f

Give items to a client
==================
*/
void Cmd_Give_f( gentity_t *ent ) {
	char        *name;
	gitem_t     *it;
	int i;
	qboolean give_all;
	gentity_t   *it_ent;
	int amount;
	const char  *classname;

	if ( !CheatsOk( ent ) ) {
		return;
	}

	// check for an amount (like "give health 30")
	amount = atoi( ConcatArgs( 2 ) );

	name = ConcatArgs( 1 );
	if ( !name || !strlen( name ) ) {
		return;
	}

	if ( Q_stricmp( name, "all" ) == 0 ) {
		give_all = qtrue;
	} else {
		give_all = qfalse;
	}

	if ( give_all || Q_stricmpn( name, "health", 6 ) == 0 ) {
		if ( amount ) {
			ent->health += amount;
		} else {
			ent->client->ps.stats[STAT_MAX_HEALTH] = g_player_maxhealth.integer;
			ent->health = g_player_maxhealth.integer;
		}
		if ( !give_all ) {
			return;
		}
	}

	if ( give_all || Q_stricmp( name, "weapons" ) == 0 ) {
		trap_IgnorePrecacheErrors();
		level.initializing = qtrue;
		for ( i = 1 ; i <= bg_numWeapons ; i++ ) {
			BG_GivePlayerWeapon( &ent->client->ps, i );
		}
		level.initializing = qfalse;
		if ( !give_all ) {
			return;
		}
	}

	if ( give_all || Q_stricmpn( name, "ammo", 4 ) == 0 ) {
		if ( amount ) {
			if ( ent->client->ps.weapon ) {
				Add_Ammo( ent, ent->client->ps.weapon, amount, qtrue );
			}
		} else {
			for ( i = 1 ; i <= bg_numWeapons ; i++ ) {
				Add_Ammo( ent, i, 998, qtrue );
			}
		}
		if ( !give_all ) {
			return;
		}
	}

	if ( Q_stricmpn( name, "allammo", 7 ) == 0 && amount ) {
		for ( i = 1 ; i <= bg_numWeapons ; i++ ) {
			Add_Ammo( ent, i, amount, qtrue );
		}
		return;
	}

	if ( give_all ) {
		return;
	}

	// spawn a specific item right on the player
	it = BG_FindItem( name );
	if ( !it ) {
		return;
	}

	level.initializing = qtrue;

	it_ent = G_Spawn();
	VectorCopy( ent->r.currentOrigin, it_ent->r.currentOrigin );
	classname = it->classname;
	Scr_SetString( &it_ent->classname, 0 );
	it_ent->classname = SL_GetString( classname, 0 );
	G_SpawnItem( it_ent, it );

	it_ent->active = qtrue;
	Touch_Item( it_ent, ent, 1 );
	it_ent->active = qfalse;

	if ( it_ent->inuse ) {
		G_FreeEntity( it_ent );
	}

	level.initializing = qfalse;
}

/*
==================
Cmd_Take_f

Take items from a client
==================
*/
void Cmd_Take_f( gentity_t *ent ) {
	char        *name;
	int i;
	int weapon;
	qboolean take_all;
	int amount;

	if ( !CheatsOk( ent ) ) {
		return;
	}

	amount = atoi( ConcatArgs( 2 ) );

	name = ConcatArgs( 1 );
	if ( !name || !strlen( name ) ) {
		return;
	}

	if ( Q_stricmp( name, "all" ) == 0 ) {
		take_all = qtrue;
	} else {
		take_all = qfalse;
	}

	if ( take_all || Q_stricmpn( name, "health", 6 ) == 0 ) {
		if ( amount ) {
			ent->health -= amount;
			if ( ent->health < 1 ) {
				ent->health = 1;
			}
		} else {
			ent->health = 1;
		}
		if ( !take_all ) {
			return;
		}
	}

	if ( take_all || Q_stricmp( name, "weapons" ) == 0 ) {
		for ( i = 1 ; i <= bg_numWeapons ; i++ ) {
			BG_TakePlayerWeapon( &ent->client->ps, i );
			ent->client->ps.ammo[ BG_AmmoForWeapon( i ) ] = 0;
			ent->client->ps.ammoclip[ BG_ClipForWeapon( i ) ] = 0;
		}
		if ( ent->client->ps.weapon ) {
			ent->client->ps.weapon = 0;
			BG_SelectWeaponIndex( 0 );
		}
		if ( !take_all ) {
			return;
		}
	}

	if ( take_all || Q_stricmpn( name, "ammo", 4 ) == 0 ) {
		if ( amount ) {
			weapon = ent->client->ps.weapon;
			if ( weapon ) {
				ent->client->ps.ammo[ BG_AmmoForWeapon( weapon ) ] -= amount;
				if ( ent->client->ps.ammo[ BG_AmmoForWeapon( weapon ) ] < 0 ) {
					ent->client->ps.ammoclip[ BG_ClipForWeapon( weapon ) ] +=
						ent->client->ps.ammo[ BG_AmmoForWeapon( weapon ) ];
					ent->client->ps.ammo[ BG_AmmoForWeapon( weapon ) ] = 0;
					if ( ent->client->ps.ammoclip[ BG_ClipForWeapon( weapon ) ] < 0 ) {
						ent->client->ps.ammoclip[ BG_ClipForWeapon( weapon ) ] = 0;
					}
				}
			}
		} else {
			for ( i = 1 ; i <= bg_numWeapons ; i++ ) {
				ent->client->ps.ammo[ BG_AmmoForWeapon( i ) ] = 0;
				ent->client->ps.ammoclip[ BG_ClipForWeapon( i ) ] = 0;
			}
		}
		if ( !take_all ) {
			return;
		}
	}

	if ( Q_stricmpn( name, "allammo", 7 ) == 0 && amount ) {
		for ( i = 1 ; i <= bg_numWeapons ; i++ ) {
			ent->client->ps.ammo[ BG_AmmoForWeapon( i ) ] -= amount;
			if ( ent->client->ps.ammo[ BG_AmmoForWeapon( i ) ] < 0 ) {
				ent->client->ps.ammoclip[ BG_ClipForWeapon( i ) ] +=
					ent->client->ps.ammo[ BG_AmmoForWeapon( i ) ];
				ent->client->ps.ammo[ BG_AmmoForWeapon( i ) ] = 0;
				if ( ent->client->ps.ammoclip[ BG_ClipForWeapon( i ) ] < 0 ) {
					ent->client->ps.ammoclip[ BG_ClipForWeapon( i ) ] = 0;
				}
			}
		}
	}
}

/*
==================
Cmd_God_f

Sets client to godmode

argv(0) god
==================
*/
void Cmd_God_f( gentity_t *ent ) {
	const char  *msg;

	if ( !CheatsOk( ent ) ) {
		return;
	}

	ent->flags ^= FL_GODMODE;
	if ( !( ent->flags & FL_GODMODE ) ) {
		msg = "GAME_GODMODEOFF";
	} else {
		msg = "GAME_GODMODEON";
	}

	trap_SendServerCommand( ent - g_entities, va( "print \"%s\"", msg ) );
}

/*
==================
Cmd_Notarget_f

Sets client to notarget

argv(0) notarget
==================
*/
void Cmd_Notarget_f( gentity_t *ent ) {
	const char  *msg;

	if ( !CheatsOk( ent ) ) {
		return;
	}

	ent->flags ^= FL_NOTARGET;
	if ( !( ent->flags & FL_NOTARGET ) ) {
		msg = "GAME_NOTARGETOFF";
	} else {
		msg = "GAME_NOTARGETON";
	}

	trap_SendServerCommand( ent - g_entities, va( "print \"%s\"", msg ) );
}

/*
==================
Cmd_Noclip_f

argv(0) noclip
==================
*/
void Cmd_Noclip_f( gentity_t *ent ) {
	const char  *msg;

	if ( !CheatsOk( ent ) ) {
		return;
	}

	if ( ent->client->noclip ) {
		msg = "GAME_NOCLIPOFF";
	} else {
		msg = "GAME_NOCLIPON";
	}
	ent->client->noclip = !ent->client->noclip;

	trap_SendServerCommand( ent - g_entities, va( "print \"%s\"", msg ) );
}

/*
==================
Cmd_UFO_f

argv(0) ufo
==================
*/
void Cmd_UFO_f( gentity_t *ent ) {
	const char  *msg;

	if ( !CheatsOk( ent ) ) {
		return;
	}

	if ( ent->client->ufo ) {
		msg = "GAME_UFOOFF";
	} else {
		msg = "GAME_UFOON";
	}
	ent->client->ufo = !ent->client->ufo;

	trap_SendServerCommand( ent - g_entities, va( "print \"%s\"", msg ) );
}

/*
=================
Cmd_Kill_f
=================
*/
void Cmd_Kill_f( gentity_t *ent ) {
	if ( g_reloading.integer ) {
		return;
	}

	ent->flags &= ~FL_GODMODE;
	ent->client->ps.stats[STAT_HEALTH] = ent->health = 0;
	player_die( ent, ent, ent, 100000, MOD_SUICIDE, 0, NULL, HITLOC_NONE );
}

/*
==================
Cmd_Where_f
==================
*/
void Cmd_Where_f( gentity_t *ent ) {
	if ( !ent->client ) {
		return;
	}

	trap_SendServerCommand( ent - g_entities, va( "print \"\x15%s\"", vtos( ent->client->ps.origin ) ) );
}

/*
==================
G_HasFreeHand

Empty handed, or holding a one-handed weapon that is not being reloaded
==================
*/
qboolean G_HasFreeHand( gentity_t *ent ) {
	if ( !ent->client ) {
		return qfalse;
	}

	if ( !ent->s.weapon ) {
		return qtrue;
	}

	if ( ent->client->ps.weaponstate == WEAPON_RELOADING ) {
		return qfalse;
	}

	if ( BG_GetInfoForWeapon( ent->client->sess.cmd.weapon )->twoHanded ) {
		return qfalse;
	}
	return qtrue;
}

/*
=================
Cmd_SetViewpos_f
=================
*/
void Cmd_SetViewpos_f( gentity_t *ent ) {
	vec3_t origin, angles;
	char buffer[MAX_TOKEN_CHARS];
	int i;

	if ( !g_cheats.integer ) {
		trap_SendServerCommand( ent - g_entities, "print \"GAME_CHEATSNOTENABLED\"" );
		return;
	}
	if ( trap_Argc() != 5 ) {
		trap_SendServerCommand( ent - g_entities, "print \"GAME_USAGE\x15: setviewpos x y z yaw\n\"" );
		return;
	}

	angles[PITCH] = angles[ROLL] = 0;
	for ( i = 0 ; i < 3 ; i++ ) {
		trap_Argv( i + 1, buffer, sizeof( buffer ) );
		origin[i] = atof( buffer );
	}

	trap_Argv( 4, buffer, sizeof( buffer ) );
	angles[YAW] = atof( buffer );

	SetClientOrigin( ent, origin );
	SetClientViewAngle( ent, angles );
	trap_LinkEntity( ent );
}

/*
=================
Cmd_JumpToNode_f
=================
*/
void Cmd_JumpToNode_f( gentity_t *ent ) {
	vec3_t angles;
	char buffer[MAX_TOKEN_CHARS];
	int nodenum;
	pathnode_t  *node;

	if ( !g_cheats.integer ) {
		trap_SendServerCommand( ent - g_entities, "print \"GAME_CHEATSNOTENABLED\"" );
		return;
	}
	if ( trap_Argc() != 2 ) {
		trap_SendServerCommand( ent - g_entities, "print \"GAME_USAGE\x15: jumptonode nodenum\n\"" );
		return;
	}

	trap_Argv( 1, buffer, sizeof( buffer ) );
	nodenum = atoi( buffer );
	if ( nodenum < 0 || nodenum >= g_path.nodeCount ) {
		trap_SendServerCommand( ent - g_entities, va( "print \"\x15nodenum must be >= 0 and < %i\n\"", g_path.nodeCount ) );
		return;
	}

	node = &g_path.nodes[nodenum];
	angles[PITCH] = 0;
	angles[YAW] = node->fAngle;
	angles[ROLL] = 0;

	SetClientOrigin( ent, node->vOrigin );
	SetClientViewAngle( ent, angles );
	trap_LinkEntity( ent );
}

/*
=================
Cmd_InterruptCamera_f
=================
*/
void Cmd_InterruptCamera_f( gentity_t *ent ) {
}

/*
=================
Cmd_HoldUseActivate_f

The use key was held on a weapon long enough to pick it up
=================
*/
qboolean Cmd_HoldUseActivate_f( gentity_t *ent ) {
	gentity_t   *other;
	gclient_t   *client;

	if ( !Scr_IsSystemActive( qtrue ) ) {
		return qfalse;
	}

	client = ent->client;
	if ( client->useHoldEntity != ENTITYNUM_NONE ) {
		other = &g_entities[client->useHoldEntity];
		if ( !isWeapon( other ) ) {
			return qfalse;
		}

		if ( level.time - client->useHoldTime <= g_useholdtime.integer ) {
			return qfalse;
		}

		client->useHoldEntity = ENTITYNUM_NONE;

		Scr_AddEntity( ent );
		Scr_Notify( other, scr_const.touch, 1 );

		if ( !other->touch ) {
			return qfalse;
		}

		other->active = qtrue;
		g_touchFuncs[other->touch]( other, ent, 0 );
		return qtrue;
	}

	return qfalse;
}

/*
=================
Cmd_Activate_f
=================
*/
qboolean Cmd_Activate_f( gentity_t *ent ) {
	gentity_t   *other;
	gclient_t   *client;
	unsigned short entNum;
	qboolean found;

	found = qtrue;

	if ( !Scr_IsSystemActive( qtrue ) ) {
		return qfalse;
	}

	ent->client->useHoldEntity = ENTITYNUM_NONE;

	// get out of a vehicle
	client = ent->client;
	if ( client && ( client->ps.eFlags & EF_VEHICLE_ACTIVE ) && ent->r.ownerNum != ENTITYNUM_NONE ) {
		other = &g_entities[ent->r.ownerNum];
		if ( other->r.contents & CONTENTS_VEHICLE ) {
			g_useFuncs[other->use]( other, ent, ent );
			return qtrue;
		}
	}

	if ( ent->active ) {
		ent->active = ( client->ps.eFlags & EF_TURRET_ACTIVE ) ? 2 : 0;
		return qtrue;
	}

	entNum = client->ps.serverCursorHintTrace.entityNum;
	if ( entNum == ENTITYNUM_NONE ) {
		return qfalse;
	}
	other = &g_entities[entNum];

	if ( other->actor ) {
		Scr_AddEntity( ent );
		Scr_Notify( other, scr_const.trigger, 1 );
		return qtrue;
	}

	if ( other->classname ) {
		if ( other->classname == scr_const.func_door
			 || other->classname == scr_const.func_door_rotating ) {
			G_TryDoor( other, ent, ent );
		} else if ( other->classname == scr_const.trigger_use ) {
			Scr_AddEntity( ent );
			Scr_Notify( other, scr_const.trigger, 1 );
			g_useFuncs[other->use]( other, ent, ent );
		} else if ( other->s.eType == ET_VEHICLE ) {
			if ( !G_IsVehicleUsable( other, ent ) ) {
				return qfalse;
			}
			g_useFuncs[other->use]( other, ent, ent );
		} else if ( other->s.eType == ET_ITEM ) {
			// a weapon is picked up by holding the use key
			if ( isWeapon( other ) ) {
				client->useHoldEntity = other->s.number;
				ent->client->useHoldTime = level.time;
				return qfalse;
			}
			Scr_AddEntity( ent );
			Scr_Notify( other, scr_const.touch, 1 );
			if ( other->touch ) {
				other->active = qtrue;
				g_touchFuncs[other->touch]( other, ent, 0 );
			} else {
				found = qfalse;
			}
		} else if ( other->s.eType == ET_TURRET ) {
			if ( !G_IsTurretUsable( other, ent ) ) {
				return qfalse;
			}
			g_useFuncs[other->use]( other, ent, ent );
		} else if ( other->classname == scr_const.script_brushmodel ) {
			Scr_AddEntity( ent );
			Scr_Notify( other, scr_const.trigger, 1 );
			if ( other->use ) {
				g_useFuncs[other->use]( other, ent, ent );
			} else {
				found = qfalse;
			}
		}
	}

	return found;
}

/*
=================
Cmd_SetSpawnPoint_f
=================
*/
void Cmd_SetSpawnPoint_f( gentity_t *ent ) {
	char arg[MAX_STRING_CHARS];
	int spawnIndex;

	if ( trap_Argc() != 2 ) {
		return;
	}

	trap_Argv( 1, arg, sizeof( arg ) );
	spawnIndex = atoi( arg );
}

/*
=================
Cmd_DropWeapon_f
=================
*/
void Cmd_DropWeapon_f( gentity_t *ent ) {
	if ( !g_developer.integer || !g_cheats.integer ) {
		return;
	}

	if ( Drop_Weapon( ent, ent->s.weapon, 0 ) ) {
		G_AddEvent( ent, EV_NOAMMO, 0 );
	}
}

/*
=================
Cmd_MenuResponse_f
=================
*/
void Cmd_MenuResponse_f( gentity_t *ent ) {
	char menu[MAX_STRING_CHARS];
	char response[MAX_STRING_CHARS];
	int menuIndex;

	if ( trap_Argc() != 3 ) {
		menu[0] = 0;
		strcpy( response, "bad" );
	} else {
		trap_Argv( 1, menu, sizeof( menu ) );
		menuIndex = atoi( menu );
		if ( menuIndex >= 0 && menuIndex < CS_MENUS_COUNT ) {
			trap_GetConfigstring( menuIndex + CS_MENUS, menu, sizeof( menu ) );
		}

		trap_Argv( 2, response, sizeof( response ) );
	}

	Scr_AddString( response );
	Scr_AddString( menu );
	Scr_Notify( ent, scr_const.menuresponse, 2 );
}

/*
=================
ClientCommand
=================
*/
void ClientCommand( int clientNum ) {
	gentity_t   *ent;
	char cmd[MAX_STRING_CHARS];

	ent = g_entities + clientNum;
	if ( !ent->client ) {
		return;     // not fully in game yet
	}

	trap_Argv( 0, cmd, sizeof( cmd ) );

	if ( Q_stricmp( cmd, "fogswitch" ) == 0 ) {
		Cmd_Fogswitch_f();
	} else if ( Q_stricmp( cmd, "mr" ) == 0 ) {
		Cmd_MenuResponse_f( ent );
	} else if ( Q_stricmp( cmd, "sl" ) == 0 ) {
		Cmd_SetSoundLength_f();
	} else if ( Q_stricmp( cmd, "give" ) == 0 ) {
		Cmd_Give_f( ent );
	} else if ( Q_stricmp( cmd, "take" ) == 0 ) {
		Cmd_Take_f( ent );
	} else if ( Q_stricmp( cmd, "god" ) == 0 ) {
		Cmd_God_f( ent );
	} else if ( Q_stricmp( cmd, "notarget" ) == 0 ) {
		Cmd_Notarget_f( ent );
	} else if ( Q_stricmp( cmd, "noclip" ) == 0 ) {
		Cmd_Noclip_f( ent );
	} else if ( Q_stricmp( cmd, "ufo" ) == 0 ) {
		Cmd_UFO_f( ent );
	} else if ( Q_stricmp( cmd, "kill" ) == 0 ) {
		Cmd_Kill_f( ent );
	} else if ( Q_stricmp( cmd, "where" ) == 0 ) {
		Cmd_Where_f( ent );
	} else if ( Q_stricmp( cmd, "cameraInterrupt" ) == 0 ) {
		Cmd_InterruptCamera_f( ent );
	} else if ( Q_stricmp( cmd, "setviewpos" ) == 0 ) {
		Cmd_SetViewpos_f( ent );
	} else if ( Q_stricmp( cmd, "jumptonode" ) == 0 ) {
		Cmd_JumpToNode_f( ent );
	} else if ( Q_stricmp( cmd, "setspawnpt" ) == 0 ) {
		Cmd_SetSpawnPoint_f( ent );
	} else if ( Q_stricmp( cmd, "ai" ) == 0 && CheatsOk( ent ) ) {
		Cmd_AI_f();
	} else if ( Q_stricmp( cmd, "dropweapon" ) == 0 ) {
		Cmd_DropWeapon_f( ent );
	} else {
		trap_SendServerCommand( clientNum, va( "print \"GAME_UNKNOWNCLIENTCOMMAND\x15%s\"", cmd ) );
	}
}
