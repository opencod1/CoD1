// actor_fields.cpp -- the actor script fields and the "ai" console command

#include "g_local.h"

// a field the "ai" command and the scripts can read and write
typedef struct actor_fields_s {
	const char *name;
	int ofs;
	fieldtype_t type;
	void ( *setter )( actor_t *self, byte *base, const struct actor_fields_s *field );
	void ( *getter )( actor_t *self, byte *base, const struct actor_fields_s *field );
} actor_fields_t;

// "list" and "delete" are commands, not values
#define F_AI_COMMAND        ( (fieldtype_t)( F_MODEL + 1 ) )

#define AFOFS( x )          ( (int)&( ( (actor_t *)0 )->x ) )
#define SFOFS( x )          ( (int)&( ( (sentient_t *)0 )->x ) )

static void ActorScr_Clamp_0_1( actor_t *self, byte *base, const actor_fields_t *field );
static void ActorScr_ReadOnly( actor_t *self, byte *base, const actor_fields_t *field );
static void ActorScr_SetGoalRadius( actor_t *self, byte *base, const actor_fields_t *field );
static void ActorScr_SetTime( actor_t *self, byte *base, const actor_fields_t *field );
static void ActorScr_GetTime( actor_t *self, byte *base, const actor_fields_t *field );
static void ActorScr_SetWeapon( actor_t *self, byte *base, const actor_fields_t *field );
static void ActorScr_GetWeapon( actor_t *self, byte *base, const actor_fields_t *field );
static void ActorScr_GetGroundType( actor_t *self, byte *base, const actor_fields_t *field );
static void ActorScr_SetAnimPos( actor_t *self, byte *base, const actor_fields_t *field );

static const actor_fields_t aiCommands[] = {
	{ "list",                   -1,                                 F_AI_COMMAND,   NULL,                       NULL },
	{ "delete",                 -1,                                 F_AI_COMMAND,   NULL,                       NULL }
};

static const actor_fields_t actorFields[] = {
	{ "accuracy",               AFOFS( accuracy ),                  F_FLOAT,        NULL,                       NULL },
	{ "accuracystationarymod",  AFOFS( accuracyStationaryMod ),     F_FLOAT,        NULL,                       NULL },
	{ "lookforward",            AFOFS( vLookForward ),              F_VECTOR,       ActorScr_ReadOnly,          NULL },
	{ "lookright",              AFOFS( vLookRight ),                F_VECTOR,       ActorScr_ReadOnly,          NULL },
	{ "lookup",                 AFOFS( vLookUp ),                   F_VECTOR,       ActorScr_ReadOnly,          NULL },
	{ "fovcosine",              AFOFS( fovDot ),                    F_FLOAT,        ActorScr_Clamp_0_1,         NULL },
	{ "maxsightdistsqrd",       AFOFS( fMaxSightDistSqrd ),         F_FLOAT,        NULL,                       NULL },
	{ "visibilitythreshold",    AFOFS( fVisibilityThreshold ),      F_FLOAT,        ActorScr_Clamp_0_1,         NULL },
	{ "defaultsightlatency",    AFOFS( iDefaultSightLatency ),      F_INT,          NULL,                       NULL },
	{ "followmin",              AFOFS( followMin ),                 F_INT,          NULL,                       NULL },
	{ "followmax",              AFOFS( followMax ),                 F_INT,          NULL,                       NULL },
	{ "chainfallback",          AFOFS( chainFallback ),             F_SHORT,        NULL,                       NULL },
	{ "interval",               AFOFS( interval ),                  F_FLOAT,        NULL,                       NULL },
	{ "personalspace",          AFOFS( personalSpace ),             F_FLOAT,        NULL,                       NULL },
	{ "damagetaken",            AFOFS( damageTaken ),               F_INT,          ActorScr_ReadOnly,          NULL },
	{ "damagedir",              AFOFS( damageDir ),                 F_VECTOR,       ActorScr_ReadOnly,          NULL },
	{ "damageyaw",              AFOFS( damageYaw ),                 F_INT,          ActorScr_ReadOnly,          NULL },
	{ "damagelocation",         AFOFS( damageLocation ),            F_STRING,       ActorScr_ReadOnly,          NULL },
	{ "proneok",                AFOFS( bProneOK ),                  F_INT,          ActorScr_ReadOnly,          NULL },
	{ "walkdist",               AFOFS( walkdist ),                  F_FLOAT,        NULL,                       NULL },
	{ "desiredangle",           AFOFS( fDesiredBodyYaw ),           F_FLOAT,        ActorScr_ReadOnly,          NULL },
	{ "bravery",                AFOFS( bravery ),                   F_FLOAT,        NULL,                       NULL },
	{ "pacifist",               AFOFS( pacifist ),                  F_INT,          NULL,                       NULL },
	{ "pacifistwait",           AFOFS( iPacifistWait ),             F_INT,          ActorScr_SetTime,           ActorScr_GetTime },
	{ "suppressionwait",        AFOFS( iSuppressionWait ),          F_INT,          ActorScr_SetTime,           ActorScr_GetTime },
	{ "name",                   AFOFS( properName ),                F_STRING,       NULL,                       NULL },
	{ "weapon",                 AFOFS( weaponName ),                F_STRING,       NULL,                       NULL },
	{ "dontavoidplayer",        AFOFS( dontAvoidPlayer ),           F_INT,          NULL,                       NULL },
	{ "grenadeawareness",       AFOFS( grenadeAwareness ),          F_FLOAT,        ActorScr_Clamp_0_1,         NULL },
	{ "grenade",                AFOFS( pGrenade ),                  F_ENTITY,       ActorScr_ReadOnly,          NULL },
	{ "grenadeweapon",          AFOFS( iGrenadeWeaponIndex ),       F_INT,          ActorScr_SetWeapon,         ActorScr_GetWeapon },
	{ "grenadeammo",            AFOFS( iGrenadeAmmo ),              F_INT,          NULL,                       NULL },
	{ "favoriteenemy",          AFOFS( pFavoriteEnemy ),            F_SENTIENT,     NULL,                       NULL },
	{ "allowdeath",             AFOFS( allowDeath ),                F_INT,          NULL,                       NULL },
	{ "useable",                AFOFS( useable ),                   F_BYTE,         NULL,                       NULL },
	{ "goalradiusonly",         AFOFS( goalRadiusOnly ),            F_BYTE,         NULL,                       NULL },
	{ "dropweapon",             AFOFS( bDropWeapon ),               F_INT,          NULL,                       NULL },
	{ "drawoncompass",          AFOFS( bDrawOnCompass ),            F_INT,          NULL,                       NULL },
	{ "scriptstate",            AFOFS( scriptState ),               F_STRING,       ActorScr_ReadOnly,          NULL },
	{ "lastscriptstate",        AFOFS( lastScriptState ),           F_STRING,       ActorScr_ReadOnly,          NULL },
	{ "statechangereason",      AFOFS( stateChangeReason ),         F_STRING,       ActorScr_ReadOnly,          NULL },
	{ "groundtype",             AFOFS( Physics.iSurfaceType ),      F_STRING,       ActorScr_ReadOnly,          ActorScr_GetGroundType },
	{ "anim_pose",              AFOFS( anim_pose ),                 F_STRING,       ActorScr_SetAnimPos,        NULL },
	{ NULL }
};

// the actor's sentient, for the "ai" command only
static const actor_fields_t actorSentientFields[] = {
	{ "threatbias",             SFOFS( iThreatBias ),               F_INT,          NULL,                       NULL },
	{ "scariness",              SFOFS( fScariness ),                F_FLOAT,        NULL,                       NULL },
	{ "node",                   SFOFS( pClaimedNode ),              F_PATHNODE,     ActorScr_ReadOnly,          NULL },
	{ "chainnode",              SFOFS( pDesiredChainPos ),          F_PATHNODE,     ActorScr_ReadOnly,          NULL },
	{ "goalradius",             SFOFS( fGoalRadius ),               F_FLOAT,        ActorScr_SetGoalRadius,     NULL },
	{ "enemy",                  SFOFS( pEnemy ),                    F_SENTIENT,     ActorScr_ReadOnly,          NULL },
	{ "goalentity",             SFOFS( pGoalEnt ),                  F_SENTIENT,     ActorScr_ReadOnly,          NULL },
	{ "ignoreme",               SFOFS( bIgnoreMe ),                 F_INT,          NULL,                       NULL },
	{ "goalentity",             SFOFS( pGoalEnt ),                  F_ENTITY,       ActorScr_ReadOnly,          NULL },
	{ NULL }
};

// the actor's entity, for the "ai" command only
static const actor_fields_t actorEntityFields[] = {
	{ "health",                 FOFS( health ),                     F_INT,          NULL,                       NULL },
	{ "maxhealth",              FOFS( maxHealth ),                  F_INT,          NULL,                       NULL },
	{ "targetname",             FOFS( targetname ),                 F_STRING,       NULL,                       NULL },
	{ "classname",              FOFS( classname ),                  F_STRING,       ActorScr_ReadOnly,          NULL },
	{ "spawnflags",             FOFS( spawnflags ),                 F_INT,          NULL,                       NULL },
	{ "model",                  FOFS( model ),                      F_MODEL,        ActorScr_ReadOnly,          NULL },
	{ "takedamage",             FOFS( takedamage ),                 F_INT,          NULL,                       NULL },
	{ NULL }
};

/*
===============
BaseForFields

The structure a field table's offsets are relative to
===============
*/
static byte *BaseForFields( actor_t *self, const actor_fields_t *fields ) {
	if ( fields == actorFields ) {
		return (byte *)self;
	}
	if ( fields == actorSentientFields ) {
		return (byte *)self->sentient;
	}
	if ( fields == actorEntityFields ) {
		return (byte *)self->ent;
	}

	Com_Error( ERR_DROP, "\x15" "BaseForFields: invalid fields[]" );
	return NULL;
}

/*
===============
FindFieldForName
===============
*/
static const actor_fields_t *FindFieldForName( const actor_fields_t *fields, const char *name ) {
	int i;

	for ( i = 0; fields[i].name; i++ ) {
		if ( !Q_stricmp( name, fields[i].name ) ) {
			return &fields[i];
		}
	}

	return NULL;
}

/*
===============
ActorScr_Clamp_0_1
===============
*/
static void ActorScr_Clamp_0_1( actor_t *self, byte *base, const actor_fields_t *field ) {
	float value;

	value = Scr_GetFloat( 0 );
	if ( value > 1.0f ) {
		Scr_Error( va( "actor field %s clamped from %g to 1\n", field->name, value ) );
		value = 1.0f;
	} else if ( value < 0.0f ) {
		Scr_Error( va( "actor field %s clamped from %g to 0\n", field->name, value ) );
		value = 0.0f;
	}

	*(float *)( base + field->ofs ) = value;
}

/*
===============
ActorScr_ReadOnly
===============
*/
static void ActorScr_ReadOnly( actor_t *self, byte *base, const actor_fields_t *field ) {
	Scr_Error( va( "actor field %s is read-only\n", field->name ) );
}

/*
===============
ActorScr_SetGoalRadius
===============
*/
static void ActorScr_SetGoalRadius( actor_t *self, byte *base, const actor_fields_t *field ) {
	Sentient_SetGoalRadius( self->sentient, Scr_GetFloat( 0 ) );
}

/*
===============
ActorScr_SetTime

Scripts give seconds, the actor keeps msec
===============
*/
static void ActorScr_SetTime( actor_t *self, byte *base, const actor_fields_t *field ) {
	*(int *)( base + field->ofs ) = Q_ftol( Scr_GetFloat( 0 ) * 1000.0f );
}

/*
===============
ActorScr_GetTime
===============
*/
static void ActorScr_GetTime( actor_t *self, byte *base, const actor_fields_t *field ) {
	Scr_AddFloat( *(int *)( base + field->ofs ) * 0.001f );
}

/*
===============
ActorScr_SetWeapon
===============
*/
static void ActorScr_SetWeapon( actor_t *self, byte *base, const actor_fields_t *field ) {
	*(int *)( base + field->ofs ) = BG_GetWeaponIndexForName( Scr_GetString( 0 ) );
}

/*
===============
ActorScr_GetWeapon
===============
*/
static void ActorScr_GetWeapon( actor_t *self, byte *base, const actor_fields_t *field ) {
	weaponFileInfo_t *weapon;

	weapon = bg_weaponInfo[*(int *)( base + field->ofs )];
	if ( weapon ) {
		Scr_AddString( weapon->szInternalName );
	}
}

/*
===============
ActorScr_GetGroundType
===============
*/
static void ActorScr_GetGroundType( actor_t *self, byte *base, const actor_fields_t *field ) {
	if ( self->Physics.iSurfaceType ) {
		Scr_AddString( trap_SurfaceTypeToName( self->Physics.iSurfaceType ) );
	}
}

/*
===============
ActorScr_SetAnimPos

The prone pose can only be entered and left through EnterProne / ExitProne
===============
*/
static void ActorScr_SetAnimPos( actor_t *self, byte *base, const actor_fields_t *field ) {
	unsigned short pose;
	qboolean bProne;
	const char *func;
	const char *msg;

	pose = Scr_GetConstString( 0 );
	bProne = BG_ActorGoalIsProne( &self->ProneInfo );
	if ( ( pose == scr_const.prone ) == bProne ) {
		Scr_SetString( &self->anim_pose, pose );
		return;
	}

	if ( bProne ) {
		func = "ExitProne";
	} else {
		func = "EnterProne";
	}
	msg = va( "entnum %d is attempting to change anim_pose from \"%s\" to \"%s\" but %s was not called",
			  self->ent->s.number, SL_ConvertToString( self->anim_pose ), SL_ConvertToString( pose ), func );
	Scr_ErrorWithDialogMessage( msg, "" );
}

/*
===============
PrintFieldUsage
===============
*/
static void PrintFieldUsage( const actor_fields_t *fields ) {
	int i;
	const char *type;

	for ( i = 0; fields[i].name; i++ ) {
		switch ( fields[i].type ) {
		case F_INT:
			type = "int";
			break;
		case F_SHORT:
			type = "short";
			break;
		case F_BYTE:
			type = "byte";
			break;
		case F_FLOAT:
			type = "float";
			break;
		case F_STRING:
			type = "string";
			break;
		case F_VECTOR:
			type = "vector";
			break;
		case F_ENTITY:
			type = "entnum";
			break;
		case F_ACTOR:
			type = "actor";
			break;
		case F_SENTIENT:
			type = "sentient";
			break;
		case F_CLIENT:
			type = "clientnum";
			break;
		case F_PATHNODE:
			type = "pathnode";
			break;
		case F_MODEL:
			type = "string";
			break;
		default:
			continue;
		}
		G_Printf( "^5  %-20s: %s\n", fields[i].name, type );
	}
}

/*
===============
Cmd_AI_PrintUsage
===============
*/
static void Cmd_AI_PrintUsage( void ) {
	G_Printf( "^5USAGE: ai (!)target field (value), or ai (!) target [list/delete]\n" );
	G_Printf( "^5target can be an entity number, a targetname, a QUAKED classname,\n"
			  "    'all', 'axis', 'allies', or 'neutral'\n" );
	G_Printf( "^5if ! immediately precedes target, it uses AI that don't match target\n" );
	G_Printf( "^5field can be one of:\n" );
	PrintFieldUsage( actorFields );
	PrintFieldUsage( actorSentientFields );
	PrintFieldUsage( actorEntityFields );
}

/*
===============
Cmd_AI_DisplayInfo
===============
*/
static void Cmd_AI_DisplayInfo( actor_t *actor ) {
	G_Printf( "ent %i (%-7s) %-24s", actor->ent->s.number, Sentient_NameForTeam( actor->sentient->eTeam ),
			  SL_ConvertToString( actor->ent->classname ) );
	if ( actor->ent->targetname ) {
		G_Printf( " targetname %s", SL_ConvertToString( actor->ent->targetname ) );
	}
	G_Printf( "\n" );
}

/*
===============
Cmd_AI_Delete
===============
*/
static void Cmd_AI_Delete( actor_t *actor ) {
	Scr_Notify( actor->ent, scr_const.death, 0 );
	actor->ent->think = THINK_FREEENTITY;
}

/*
===============
Cmd_AI_DisplayValue
===============
*/
static void Cmd_AI_DisplayValue( int entnum, byte *base, const actor_fields_t *field ) {
	gentity_t *ent;
	int num;
	unsigned short targetname;
	pathnode_t *node;

	if ( field->getter == ActorScr_GetTime ) {
		G_Printf( "ent %i: %s = %g\n", entnum, field->name, *(int *)( base + field->ofs ) * 0.001f );
		return;
	}

	switch ( field->type ) {
	case F_INT:
		G_Printf( "ent %i: %s = %i\n", entnum, field->name, *(int *)( base + field->ofs ) );
		break;
	case F_SHORT:
		G_Printf( "ent %i: %s = %i\n", entnum, field->name, *(short *)( base + field->ofs ) );
		break;
	case F_BYTE:
		G_Printf( "ent %i: %s = %i\n", entnum, field->name, *(byte *)( base + field->ofs ) );
		break;
	case F_FLOAT:
		G_Printf( "ent %i: %s = %g\n", entnum, field->name, *(float *)( base + field->ofs ) );
		break;
	case F_STRING:
		G_Printf( "ent %i: %s = %s\n", entnum, field->name,
				  *(unsigned short *)( base + field->ofs ) ? SL_ConvertToString( *(unsigned short *)( base + field->ofs ) ) : "<undefined>" );
		break;
	case F_VECTOR:
		G_Printf( "ent %i: %s = %g %g %g\n", entnum, field->name, ( (float *)( base + field->ofs ) )[0],
				  ( (float *)( base + field->ofs ) )[1], ( (float *)( base + field->ofs ) )[2] );
		break;
	case F_ENTITY:
		ent = *(gentity_t **)( base + field->ofs );
		if ( !ent ) {
			G_Printf( "ent %i: %s = (null)\n", entnum, field->name );
			break;
		}
		num = ent - level.gentities;
		targetname = level.gentities[num].targetname;
		G_Printf( "ent %i: %s = %i (targetname %s)\n", entnum, field->name, num,
				  targetname ? SL_ConvertToString( targetname ) : "<undefined>" );
		break;
	case F_ACTOR:
		if ( !*(actor_t **)( base + field->ofs ) ) {
			G_Printf( "ent %i: %s = (null)\n", entnum, field->name );
			break;
		}
		num = ( *(actor_t **)( base + field->ofs ) )->ent->s.number;
		targetname = level.gentities[num].targetname;
		G_Printf( "ent %i: %s = %i (targetname %s)\n", entnum, field->name, num,
				  targetname ? SL_ConvertToString( targetname ) : "<undefined>" );
		break;
	case F_SENTIENT:
		if ( !*(sentient_t **)( base + field->ofs ) ) {
			G_Printf( "ent %i: %s = (null)\n", entnum, field->name );
			break;
		}
		num = ( *(sentient_t **)( base + field->ofs ) )->ent->s.number;
		targetname = level.gentities[num].targetname;
		G_Printf( "ent %i: %s = %i (targetname %s)\n", entnum, field->name, num,
				  targetname ? SL_ConvertToString( targetname ) : "<undefined>" );
		break;
	case F_CLIENT:
		G_Printf( "ent %i: %s = client %i\n", entnum, field->name, *(gclient_t **)( base + field->ofs ) - level.clients );
		break;
	case F_PATHNODE:
		node = *(pathnode_t **)( base + field->ofs );
		if ( node ) {
			G_Printf( "ent %i: %s = node %i\n", entnum, field->name, Path_ConvertNodeToIndex( node ) );
		} else {
			G_Printf( "ent %i: %s = (null)\n", entnum, field->name );
		}
		break;
	case F_MODEL:
		G_Printf( "ent %i: %s = %s\n", entnum, field->name, trap_GetConfigstringConst( CS_MODELS + *( base + field->ofs ) ) );
		break;
	default:
		break;
	}
}

/*
===============
Cmd_AI_SetValue
===============
*/
static void Cmd_AI_SetValue( int argc, byte *base, const actor_fields_t *field ) {
	char buffer[256];
	int i;
	vec3_t vec;

	if ( field->setter == ActorScr_ReadOnly ) {
		G_Printf( "^1%s is read-only\n", field->name );
		return;
	}

	if ( field->setter == ActorScr_SetTime ) {
		if ( argc != 4 ) {
			Cmd_AI_PrintUsage();
			return;
		}
		trap_Argv( 3, buffer, sizeof( buffer ) );
		*(int *)( base + field->ofs ) = Q_ftol( (float)atof( buffer ) * 1000.0f );
		return;
	}

	switch ( field->type ) {
	case F_INT:
		if ( argc != 4 ) {
			Cmd_AI_PrintUsage();
			return;
		}
		trap_Argv( 3, buffer, sizeof( buffer ) );
		*(int *)( base + field->ofs ) = atoi( buffer );
		break;
	case F_SHORT:
		if ( argc != 4 ) {
			Cmd_AI_PrintUsage();
			return;
		}
		trap_Argv( 3, buffer, sizeof( buffer ) );
		*(short *)( base + field->ofs ) = atoi( buffer );
		break;
	case F_BYTE:
		if ( argc != 4 ) {
			Cmd_AI_PrintUsage();
			return;
		}
		trap_Argv( 3, buffer, sizeof( buffer ) );
		base[field->ofs] = atoi( buffer );
		break;
	case F_FLOAT:
		if ( argc != 4 ) {
			Cmd_AI_PrintUsage();
			return;
		}
		trap_Argv( 3, buffer, sizeof( buffer ) );
		*(float *)( base + field->ofs ) = atof( buffer );
		break;
	case F_STRING:
	case F_MODEL:
		G_Printf( "cannot set strings from console\n" );
		break;
	case F_VECTOR:
		if ( argc != 6 ) {
			Cmd_AI_PrintUsage();
			return;
		}
		for ( i = 0; i < 3; i++ ) {
			trap_Argv( i + 3, buffer, sizeof( buffer ) );
			vec[i] = atof( buffer );
			( (float *)( base + field->ofs ) )[i] = vec[i];
		}
		break;
	case F_ENTITY:
		G_Printf( "cannot set entities from console\n" );
		break;
	case F_CLIENT:
		G_Printf( "cannot set clients from console\n" );
		break;
	case F_ACTOR:
		G_Printf( "cannot set actors from console\n" );
		break;
	case F_SENTIENT:
		G_Printf( "cannot set sentients from console\n" );
		break;
	case F_PATHNODE:
		G_Printf( "cannot set pathnodes from console\n" );
		break;
	default:
		break;
	}
}

/*
===============
Cmd_AI_Dispatch
===============
*/
static void Cmd_AI_Dispatch( int argc, actor_t *actor, const actor_fields_t *fields, const actor_fields_t *field ) {
	if ( field == &aiCommands[0] ) {
		Cmd_AI_DisplayInfo( actor );
		return;
	}
	if ( field == &aiCommands[1] ) {
		Cmd_AI_Delete( actor );
		return;
	}

	if ( argc == 3 ) {
		Cmd_AI_DisplayValue( actor->ent->s.number, BaseForFields( actor, fields ), field );
	} else {
		Cmd_AI_SetValue( argc, BaseForFields( actor, fields ), field );
	}
}

/*
===============
Cmd_AI_EntityNumber
===============
*/
static void Cmd_AI_EntityNumber( int argc, const actor_fields_t *fields, const actor_fields_t *field,
								 const char *target, int bInvert ) {
	int entnum;
	actor_t *actor;

	entnum = atoi( target );
	if ( bInvert ) {
		for ( actor = Actor_FirstActor( -1 ); actor; actor = Actor_NextActor( actor, -1 ) ) {
			if ( actor->ent->s.number != entnum ) {
				Cmd_AI_Dispatch( argc, actor, fields, field );
			}
		}
		return;
	}

	if ( entnum < 0 || entnum >= MAX_GENTITIES ) {
		Cmd_AI_PrintUsage();
		G_Printf( "^1%i is not a valid entity number\n", entnum );
		return;
	}

	actor = level.gentities[entnum].actor;
	if ( !actor ) {
		Cmd_AI_PrintUsage();
		G_Printf( "^1entity number %i is not an actor\n", entnum );
		return;
	}
	Cmd_AI_Dispatch( argc, actor, fields, field );
}

/*
===============
Cmd_AI_Team
===============
*/
static void Cmd_AI_Team( int argc, const actor_fields_t *fields, const actor_fields_t *field,
						 int iTeamFlags, int bInvert ) {
	actor_t *actor;

	if ( bInvert ) {
		iTeamFlags = ~iTeamFlags;
	}

	for ( actor = Actor_FirstActor( iTeamFlags ); actor; actor = Actor_NextActor( actor, iTeamFlags ) ) {
		Cmd_AI_Dispatch( argc, actor, fields, field );
	}
}

/*
===============
Cmd_AI_Name

A classname when it starts with "actor_", else a targetname
===============
*/
static void Cmd_AI_Name( int argc, const actor_fields_t *fields, const actor_fields_t *field,
						 const char *name, int bInvert ) {
	int ofs;
	unsigned short string;
	actor_t *actor;

	if ( strnicmp( name, "actor_", 6 ) ) {
		ofs = FOFS( targetname );
	} else {
		ofs = FOFS( classname );
	}

	string = SL_GetString( name, 0 );
	for ( actor = Actor_FirstActor( -1 ); actor; actor = Actor_NextActor( actor, -1 ) ) {
		if ( ( *(unsigned short *)( (byte *)actor->ent + ofs ) == string ) == !bInvert ) {
			Cmd_AI_Dispatch( argc, actor, fields, field );
		}
	}
	Scr_SetString( &string, 0 );
}

/*
===============
Cmd_AI_f

ai (!)target field (value)
===============
*/
void Cmd_AI_f( void ) {
	int argc;
	int bInvert;
	const actor_fields_t *fields;
	const actor_fields_t *field;
	char fieldName[256];
	char targetBuf[256];
	char *target;

	bInvert = 0;
	argc = trap_Argc();
	if ( argc < 3 ) {
		Cmd_AI_PrintUsage();
		return;
	}

	trap_Argv( 2, fieldName, sizeof( fieldName ) );
	if ( !Q_stricmp( fieldName, "list" ) ) {
		field = &aiCommands[0];
		fields = NULL;
	} else if ( !Q_stricmp( fieldName, "delete" ) ) {
		field = &aiCommands[1];
		fields = NULL;
	} else {
		fields = actorFields;
		field = FindFieldForName( fields, fieldName );
		if ( !field ) {
			fields = actorSentientFields;
			field = FindFieldForName( fields, fieldName );
			if ( !field ) {
				fields = actorEntityFields;
				field = FindFieldForName( fields, fieldName );
				if ( !field ) {
					Cmd_AI_PrintUsage();
					G_Printf( "^1%s is not an actor or entity field\n", fieldName );
					return;
				}
			}
		}
	}

	trap_Argv( 1, targetBuf, sizeof( targetBuf ) );
	target = targetBuf;
	if ( targetBuf[0] == '!' ) {
		bInvert = 1;
		target = &targetBuf[1];
	}

	if ( isdigit( *target ) ) {
		Cmd_AI_EntityNumber( argc, fields, field, target, bInvert );
	} else if ( !Q_stricmp( target, "all" ) ) {
		Cmd_AI_Team( argc, fields, field, -1, bInvert );
	} else if ( !Q_stricmp( target, "axis" ) ) {
		Cmd_AI_Team( argc, fields, field, 1 << TEAM_AXIS, bInvert );
	} else if ( !Q_stricmp( target, "allies" ) ) {
		Cmd_AI_Team( argc, fields, field, 1 << TEAM_ALLIES, bInvert );
	} else if ( !Q_stricmp( target, "neutral" ) ) {
		Cmd_AI_Team( argc, fields, field, 1 << TEAM_NEUTRAL, bInvert );
	} else {
		Cmd_AI_Name( argc, fields, field, target, bInvert );
	}
}

/*
===============
GScr_AddFieldsForActor
===============
*/
void GScr_AddFieldsForActor( unsigned short classnum ) {
	const actor_fields_t *field;

	for ( field = actorFields; field->name; field++ ) {
		switch ( field->type ) {
		case F_INT:
		case F_SHORT:
		case F_BYTE:
		case F_FLOAT:
		case F_STRING:
		case F_VECTOR:
		case F_ENTITY:
		case F_ACTOR:
		case F_SENTIENT:
		case F_PATHNODE:
		case F_MODEL:
			Scr_AddClassField( classnum, field->name, ( field - actorFields ) | ACTOR_FIELD_MASK );
			break;
		default:
			break;
		}
	}
}

/*
===============
Scr_SetActorField
===============
*/
void Scr_SetActorField( actor_t *self, int fieldnum ) {
	const actor_fields_t *field;

	field = &actorFields[fieldnum];
	if ( field->setter ) {
		field->setter( self, (byte *)self, field );
	} else {
		Scr_SetGenericField( self, field->type, field->ofs );
	}
}

/*
===============
Scr_GetActorField
===============
*/
void Scr_GetActorField( actor_t *self, int fieldnum ) {
	const actor_fields_t *field;

	field = &actorFields[fieldnum];
	if ( field->getter ) {
		field->getter( self, (byte *)self, field );
	} else {
		Scr_GetGenericField( self, field->type, field->ofs );
	}
}
