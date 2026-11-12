// g_save.cpp -- savegames: the encoding of the saved structures and the save
// and load passes over the level

#include "g_local.h"
#include "bg_local.h"

#define SAVE_VERSION               0x11a

// the records of the links the entities disconnected
#define level_pathLinkInfoArray     ( level.pathLinkInfoArray )
// the model index a savegame's model index loads as
#define level_modelRemap            ( level.modelRemap )
#define level_drawCompassFriendlies ( level.bDrawCompassFriendlies )


// short names for g_scr_data fields
#define g_actorXAnimTrees           ( g_scr_data.actorXAnimTrees )
#define g_actorCorpseInfo           ( g_scr_data.actorCorpseInfo )

// the animscripts an SF_ANIMSCRIPT field indexes: the named ones, then the turret weapon ones
#define g_animScriptList            ( (scr_animscript_t *)&g_scr_data.anim )
#define NUM_ANIMSCRIPTS             ( ( sizeof( scr_animscripts_t ) + sizeof( g_scr_data.weaponScripts ) ) / sizeof( scr_animscript_t ) )

short Scr_Import_ConvertThreadToSave( unsigned short thread );
unsigned short Scr_Import_ConvertThreadFromLoad( unsigned short handle );

// a part of a structure G_ReadStruct keeps from the structure in memory
typedef struct {
	int ofs;
	int len;
} ignoreField_t;

void        G_WriteStruct( const saveField_t *fields, byte *original, byte *temp, int size, byte *buffer, int bufferSize );
void        G_ReadStruct( const saveField_t *fields, const ignoreField_t *ignoreFields, byte *original, int size,
						  byte *buffer, int bufferSize, byte *temp, int tempSize );

// the savegame file's header, read before the level is spawned
typedef struct {
	qboolean hasScriptSource;       // the script source follows the header
	qboolean scriptsChanged;        // the scripts differ from the ones that were saved
	int fileLen;                    // bytes left in the file
	fileHandle_t f;
	char filename[64];
	unsigned int scriptChecksum[3];
} saveHeader_t;

// the rest of the header and the uncompressed savegame
typedef struct {
	int levelTime;
	byte *buffer;                   // the uncompressed savegame
	int entitiesOfs;                // in buffer
	int scriptOfs;                  // in buffer
	char campaign[256];
	char screenShotName[64];
	char description[256];
} saveHeader2_t;

// both parts of the savegame's header
static struct {
	saveHeader_t header;
	saveHeader2_t header2;
} saveHeaders;
static byte *saveFileBuffer;        // the savegame file as it was read
// the savegame being loaded and the bytes still to read
static struct {
	qboolean loading;
	byte *pos;
	byte *end;
} loadBuf;

#define EFOFS( x )                  ( (int)&( ( (gentity_t *)0 )->x ) )
#define CFOFS( x )                  ( (int)&( ( (gclient_t *)0 )->x ) )
#define AFOFS( x )                  ( (int)&( ( (actor_t *)0 )->x ) )
#define SFOFS( x )                  ( (int)&( ( (sentient_t *)0 )->x ) )
#define VFOFS( x )                  ( (int)&( ( (scr_vehicle_t *)0 )->x ) )
#define TFOFS( x )                  ( (int)&( ( (turretInfo_t *)0 )->x ) )

const saveField_t gentitySaveFields[] = {
	{ EFOFS( client ),                  SF_CLIENT },
	{ EFOFS( actor ),                   SF_ACTOR },
	{ EFOFS( sentient ),                SF_SENTIENT },
	{ EFOFS( scr_vehicle ),             SF_VEHICLE },
	{ EFOFS( pTurretInfo ),             SF_TURRETINFO },
	{ EFOFS( classname ),               SF_STRING },
	{ EFOFS( model ),                   SF_MODELINDEX },
	{ EFOFS( parent ),                  SF_ENTITY },
	{ EFOFS( nextTrain ),               SF_ENTITY },
	{ EFOFS( prevTrain ),               SF_ENTITY },
	{ EFOFS( message ),                 SF_STRING },
	{ EFOFS( target ),                  SF_STRING },
	{ EFOFS( targetname ),              SF_STRING },
	{ EFOFS( team ),                    SF_STRING },
	{ EFOFS( chain ),                   SF_ENTITY },
	{ EFOFS( enemy ),                   SF_ENTITY },
	{ EFOFS( activator ),               SF_ENTITY },
	{ EFOFS( teamchain ),               SF_ENTITY },
	{ EFOFS( teammaster ),              SF_ENTITY },
	{ EFOFS( item ),                    SF_ITEM },
	{ EFOFS( spawnitem ),               SF_STRING },
	{ EFOFS( track ),                   SF_STRING },
	{ EFOFS( groupname ),               SF_STRING },
	{ EFOFS( exportName ),              SF_STRING },
	{ EFOFS( script_noteworthy ),       SF_STRING },
	{ EFOFS( attachModelIndex[0] ),     SF_MODELINDEX },
	{ EFOFS( attachModelIndex[1] ),     SF_MODELINDEX },
	{ EFOFS( attachModelIndex[2] ),     SF_MODELINDEX },
	{ EFOFS( attachModelIndex[3] ),     SF_MODELINDEX },
	{ EFOFS( attachModelIndex[4] ),     SF_MODELINDEX },
	{ EFOFS( attachModelIndex[5] ),     SF_MODELINDEX },
	{ EFOFS( attachModelIndex[6] ),     SF_MODELINDEX },
	{ EFOFS( attachTagNames[0] ),       SF_STRING },
	{ EFOFS( attachTagNames[1] ),       SF_STRING },
	{ EFOFS( attachTagNames[2] ),       SF_STRING },
	{ EFOFS( attachTagNames[3] ),       SF_STRING },
	{ EFOFS( attachTagNames[4] ),       SF_STRING },
	{ EFOFS( attachTagNames[5] ),       SF_STRING },
	{ EFOFS( attachTagNames[6] ),       SF_STRING },
	{ EFOFS( pAnimTree ),               SF_ANIMTREE },
	{ EFOFS( tagInfo ),                 SF_TAGINFO },
	{ EFOFS( scripted ),                SF_ANIMSCRIPTED },
	{ EFOFS( tagChildren ),             SF_ENTITY },
	{ EFOFS( snd_wait.notifyString ),   SF_STRING },
	{ 0,                                SF_NONE }
};

const saveField_t gclientSaveFields[] = {
	{ CFOFS( pHeadHitEnt ),             SF_ENTITY },
	{ CFOFS( pLookatEnt ),              SF_ENTITY },
	{ CFOFS( ps.viewmodelIndex ),       SF_MODELINDEX },
	{ 0,                                SF_NONE }
};

#define SENTIENTINFO_FIELD( i )     { AFOFS( sentientInfo[i].pLastKnownNode ), SF_PATHNODE }

const saveField_t actorSaveFields[] = {
	{ AFOFS( ent ),                     SF_ENTITY },
	{ AFOFS( sentient ),                SF_SENTIENT },
	{ AFOFS( animScriptThread ),        SF_THREAD },
	{ AFOFS( AnimScriptSpecific.name ), SF_STRING },
	{ AFOFS( pAnimScriptFunc ),         SF_ANIMSCRIPT },
	{ AFOFS( pDesiredAnimScriptFunc ),  SF_ANIMSCRIPT },
	{ AFOFS( pLastAnimScriptFunc ),     SF_ANIMSCRIPT },
	{ AFOFS( pAttackScriptFunc ),       SF_ANIMSCRIPT },
	{ AFOFS( pPotentialNodes[0] ),      SF_PATHNODE },
	{ AFOFS( pPotentialNodes[1] ),      SF_PATHNODE },
	{ AFOFS( pPotentialNodes[2] ),      SF_PATHNODE },
	{ AFOFS( pPotentialNodes[3] ),      SF_PATHNODE },
	{ AFOFS( pPotentialNodes[4] ),      SF_PATHNODE },
	{ AFOFS( pPotentialNodes[5] ),      SF_PATHNODE },
	{ AFOFS( pPotentialNodes[6] ),      SF_PATHNODE },
	{ AFOFS( pPotentialNodes[7] ),      SF_PATHNODE },
	{ AFOFS( pPotentialNodes[8] ),      SF_PATHNODE },
	{ AFOFS( pPotentialNodes[9] ),      SF_PATHNODE },
	SENTIENTINFO_FIELD( 0 ),
	SENTIENTINFO_FIELD( 1 ),
	SENTIENTINFO_FIELD( 2 ),
	SENTIENTINFO_FIELD( 3 ),
	SENTIENTINFO_FIELD( 4 ),
	SENTIENTINFO_FIELD( 5 ),
	SENTIENTINFO_FIELD( 6 ),
	SENTIENTINFO_FIELD( 7 ),
	SENTIENTINFO_FIELD( 8 ),
	SENTIENTINFO_FIELD( 9 ),
	SENTIENTINFO_FIELD( 10 ),
	SENTIENTINFO_FIELD( 11 ),
	SENTIENTINFO_FIELD( 12 ),
	SENTIENTINFO_FIELD( 13 ),
	SENTIENTINFO_FIELD( 14 ),
	SENTIENTINFO_FIELD( 15 ),
	SENTIENTINFO_FIELD( 16 ),
	SENTIENTINFO_FIELD( 17 ),
	SENTIENTINFO_FIELD( 18 ),
	SENTIENTINFO_FIELD( 19 ),
	SENTIENTINFO_FIELD( 20 ),
	SENTIENTINFO_FIELD( 21 ),
	SENTIENTINFO_FIELD( 22 ),
	SENTIENTINFO_FIELD( 23 ),
	SENTIENTINFO_FIELD( 24 ),
	SENTIENTINFO_FIELD( 25 ),
	SENTIENTINFO_FIELD( 26 ),
	SENTIENTINFO_FIELD( 27 ),
	SENTIENTINFO_FIELD( 28 ),
	SENTIENTINFO_FIELD( 29 ),
	SENTIENTINFO_FIELD( 30 ),
	SENTIENTINFO_FIELD( 31 ),
	SENTIENTINFO_FIELD( 32 ),
	SENTIENTINFO_FIELD( 33 ),
	SENTIENTINFO_FIELD( 34 ),
	SENTIENTINFO_FIELD( 35 ),
	{ AFOFS( Suppressant[0].pSuppressor ), SF_SENTIENT },
	{ AFOFS( Suppressant[1].pSuppressor ), SF_SENTIENT },
	{ AFOFS( Suppressant[2].pSuppressor ), SF_SENTIENT },
	{ AFOFS( Suppressant[3].pSuppressor ), SF_SENTIENT },
	{ AFOFS( criticalSectionName ),     SF_STRING },
	{ AFOFS( damageLocation ),          SF_STRING },
	{ AFOFS( properName ),              SF_STRING },
	{ AFOFS( weaponName ),              SF_STRING },
	{ AFOFS( pFavoriteEnemy ),          SF_SENTIENT },
	{ AFOFS( pGrenade ),                SF_ENTITY },
	{ AFOFS( GrenadeTossMethod ),       SF_STRING },
	{ AFOFS( pTurret ),                 SF_ENTITY },
	{ AFOFS( scriptState ),             SF_STRING },
	{ AFOFS( lastScriptState ),         SF_STRING },
	{ AFOFS( stateChangeReason ),       SF_STRING },
	{ AFOFS( pCloseEnt ),               SF_ENTITY },
	{ AFOFS( pPileUpActor ),            SF_ACTOR },
	{ AFOFS( pPileUpEnt ),              SF_ENTITY },
	{ AFOFS( pStandingNode ),           SF_PATHNODE },
	{ AFOFS( anim_pose ),               SF_STRING },
	{ 0,                                SF_NONE }
};

const saveField_t sentientSaveFields[] = {
	{ SFOFS( ent ),                     SF_ENTITY },
	{ SFOFS( pGoalEnt ),                SF_ENTITY },
	{ SFOFS( pEnemy ),                  SF_SENTIENT },
	{ SFOFS( pClaimedNode ),            SF_PATHNODE },
	{ SFOFS( pActualChainPos ),         SF_PATHNODE },
	{ SFOFS( pDesiredChainPos ),        SF_PATHNODE },
	{ SFOFS( pNearestNode ),            SF_PATHNODE },
	{ 0,                                SF_NONE }
};

static const saveField_t pathnodeSaveFields[] = {
	{ (int)&( (pathnode_t *)0 )->pOwner, SF_SENTIENT },
	{ 0,                                SF_NONE }
};

static const saveField_t badplaceSaveFields[] = {
	{ (int)&( (badplace_t *)0 )->name,  SF_STRING },
	{ 0,                                SF_NONE }
};

static const ignoreField_t gentityIgnoreFields[] = {
	{ 0, 0 }
};

static const ignoreField_t gclientIgnoreFields[] = {
	{ 0, 0 }
};

// what G_SavePersistent carries over to the next level
static const ignoreField_t persEntityFields[] = {
	{ EFOFS( health ),                  sizeof( int ) },
	{ EFOFS( maxHealth ),               sizeof( int ) },
	{ 0, 0 }
};

static const ignoreField_t persClientFields[] = {
	{ CFOFS( ps.stats ),                sizeof( ( (gclient_t *)0 )->ps.stats ) },
	{ 0, 0 }
};

static const saveField_t tagInfoSaveFields[] = {
	{ (int)&( (tagInfo_t *)0 )->parent, SF_ENTITY },
	{ (int)&( (tagInfo_t *)0 )->next,   SF_ENTITY },
	{ (int)&( (tagInfo_t *)0 )->name,   SF_STRING },
	{ 0,                                SF_NONE }
};

static const saveField_t animscriptedSaveFields[] = {
	{ 0,                                SF_NONE }
};

static const saveField_t vehicleSaveFields[] = {
	{ VFOFS( pathPos.switchNode[0].name ),   SF_STRING },
	{ VFOFS( pathPos.switchNode[0].target ), SF_STRING },
	{ VFOFS( pathPos.switchNode[1].name ),   SF_STRING },
	{ VFOFS( pathPos.switchNode[1].target ), SF_STRING },
	{ 0,                                SF_NONE }
};

static const saveField_t turretSaveFields[] = {
	{ TFOFS( target ),                  SF_ENTITY },
	{ TFOFS( manualTarget ),            SF_ENTITY },
	{ TFOFS( targetSentient ),          SF_SENTIENT },
	{ 0,                                SF_NONE }
};

/*
==============
Scr_FreeFields

Releases the strings of a structure
==============
*/
void Scr_FreeFields( const saveField_t *fields, byte *base ) {
	const saveField_t *field;

	for ( field = fields; field->type; field++ ) {
		switch ( field->type ) {
		case SF_STRING:
			Scr_SetString( (unsigned short *)( base + field->ofs ), 0 );
			break;
		}
	}
}

void Scr_FreeEntityFields( gentity_t *ent ) {
	Scr_FreeFields( gentitySaveFields, (byte *)ent );
}

void Scr_FreeActorFields( actor_t *actor ) {
	Scr_FreeFields( actorSaveFields, (byte *)actor );
}

void Scr_FreeSentientFields( sentient_t *sentient ) {
	Scr_FreeFields( sentientSaveFields, (byte *)sentient );
}

/*
==============
G_SaveWriteError
==============
*/
void G_SaveWriteError( void ) {
	G_Error_Localized( "GAME_SAVE_INSUFFICIENT_FREE_DISK" );
}

/*
==============
G_LoadRead

Reads from the savegame being loaded; a NULL buffer skips
==============
*/
void G_LoadRead( void *buffer, int len ) {
	byte *newPos;

	newPos = loadBuf.pos + len;
	if ( newPos > loadBuf.end ) {
		G_Error( va( "G_LoadRead: read overrun, pos: %d, end: %d", len, loadBuf.end - loadBuf.pos ) );
	}
	if ( buffer ) {
		memcpy( buffer, loadBuf.pos, len );
	}
	loadBuf.pos = newPos;
}

/*
==============
Scr_LoadRead

Returns where the bytes are in the savegame and skips them
==============
*/
int Scr_LoadRead( int len ) {
	byte *pos;
	byte *newPos;

	newPos = loadBuf.pos + len;
	if ( newPos > loadBuf.end ) {
		G_Error( va( "Scr_LoadRead: read overrun, pos: %d, end: %d", len, loadBuf.end - loadBuf.pos ) );
	}
	pos = loadBuf.pos;
	loadBuf.pos = newPos;
	return (int)pos;
}

/*
==============
WriteCStyleString
==============
*/
void WriteCStyleString( const char *s, int maxlen ) {
	int len;

	len = strlen( s );
	if ( maxlen <= 256 ) {
		trap_SaveWrite( &len, 1 );
	} else {
		trap_SaveWrite( &len, 2 );
	}
	trap_SaveWrite( s, len );
}

/*
==============
ReadCStyleString
==============
*/
void ReadCStyleString( char *s, int maxlen ) {
	int len;

	len = 0;
	if ( maxlen <= 256 ) {
		G_LoadRead( &len, 1 );
	} else {
		G_LoadRead( &len, 2 );
	}
	if ( len >= maxlen ) {
		Com_Error( ERR_DROP, "GAME_ERR_SAVEGAME_BAD" );
	}
	G_LoadRead( s, len );
	s[len] = 0;
}

/*
==============
WriteWeaponIndex

Weapons are saved by name, the weapon indexes change with the weapon files
==============
*/
void WriteWeaponIndex( int weapon ) {
	if ( weapon ) {
		WriteCStyleString( BG_GetInfoForWeapon( weapon )->szInternalName, 256 );
	} else {
		WriteCStyleString( "", 256 );
	}
}

/*
==============
ReadWeaponIndex
==============
*/
byte ReadWeaponIndex( void ) {
	char name[256];

	ReadCStyleString( name, sizeof( name ) );
	if ( !name[0] ) {
		return 0;
	}
	return BG_GetWeaponIndexForName( name );
}

/*
==============
WriteItemIndex
==============
*/
void WriteItemIndex( int index ) {
	gitem_t *item;

	if ( index ) {
		item = &bg_itemlist[index];
		if ( item->giType == IT_WEAPON ) {
			WriteWeaponIndex( index );
		} else {
			WriteCStyleString( item->pickup_name, 256 );
		}
	} else {
		WriteCStyleString( "", 256 );
	}
}

/*
==============
ReadItemIndex
==============
*/
int ReadItemIndex( void ) {
	char name[256];
	gitem_t *item;

	ReadCStyleString( name, sizeof( name ) );
	if ( !name[0] ) {
		return 0;
	}
	item = BG_FindItem( name );
	if ( !item ) {
		return 0;
	}
	return item - bg_itemlist;
}

/*
==============
WriteVehicleIndex
==============
*/
void WriteVehicleIndex( short index ) {
	WriteCStyleString( G_GetVehicleInfoName( index ), 256 );
}

/*
==============
ReadVehicleIndex
==============
*/
short ReadVehicleIndex( void ) {
	char name[256];

	ReadCStyleString( name, sizeof( name ) );
	return G_GetVehicleInfoIndex( name );
}

/*
==============
WriteField1

Converts a field of the copy of a structure to its saved form
==============
*/
void WriteField1( const saveField_t *field, byte *base, byte *original ) {
	void *p;
	int len;
	int index;

	p = (void *)( base + field->ofs );
	switch ( field->type ) {
	case SF_STRING:
		if ( *(unsigned short *)p ) {
			len = strlen( SL_ConvertToString( *(unsigned short *)p ) ) + 1;
		} else {
			len = 0;
		}
		if ( len > 0xffff ) {
			G_Error( "WriteField1: string length %i > 65535", len );
		}
		*(unsigned short *)p = len;
		break;
	case SF_ENTITY:
		if ( !*(gentity_t **)p ) {
			index = 0;
		} else {
			index = *(gentity_t **)p - g_entities + 1;
		}
		if ( index > MAX_GENTITIES || index < 0 ) {
			G_Error( "WriteField1: entity out of range (%i)", index );
		}
		*(int *)p = index;
		break;
	case SF_CLIENT:
		if ( !*(gclient_t **)p ) {
			index = 0;
		} else {
			index = *(gclient_t **)p - level.clients + 1;
		}
		if ( index > MAX_CLIENTS_SP || index < 0 ) {
			G_Error( "WriteField1: client out of range (%i)", index );
		}
		*(int *)p = index;
		break;
	case SF_ITEM:
		if ( !*(gitem_t **)p ) {
			index = -1;
		} else {
			index = *(gitem_t **)p - bg_itemlist;
		}
		*(int *)p = index;
		break;
	case SF_ACTOR:
		if ( !*(actor_t **)p ) {
			index = 0;
		} else {
			index = *(actor_t **)p - level.actors + 1;
		}
		if ( index > MAX_ACTORS || index < 0 ) {
			G_Error( "WriteField1: actor out of range (%i)", index );
		}
		*(int *)p = index;
		break;
	case SF_SENTIENT:
		if ( !*(sentient_t **)p ) {
			index = 0;
		} else {
			index = *(sentient_t **)p - level.sentients + 1;
		}
		if ( index > MAX_SENTIENTS || index < 0 ) {
			G_Error( "WriteField1: sentient out of range (%i)", index );
		}
		*(int *)p = index;
		break;
	case SF_VEHICLE:
		if ( !*(scr_vehicle_t **)p ) {
			index = 0;
		} else {
			index = *(scr_vehicle_t **)p - level.vehicles + 1;
		}
		if ( index > MAX_VEHICLES || index < 0 ) {
			G_Error( "WriteField1: vehicle out of range (%i)", index );
		}
		*(int *)p = index;
		break;
	case SF_TURRETINFO:
		if ( !*(turretInfo_t **)p ) {
			index = 0;
		} else {
			index = *(turretInfo_t **)p - level.turrets + 1;
		}
		if ( (unsigned)index > MAX_TURRETS ) {
			G_Error( "WriteField1: turret out of range (%i)", index );
		}
		*(int *)p = index;
		break;
	case SF_THREAD:
		*(unsigned short *)p = Scr_Import_ConvertThreadToSave( *(unsigned short *)p );
		break;
	case SF_ANIMSCRIPT:
		if ( !*(scr_animscript_t **)p ) {
			index = 0;
		} else if ( *(scr_animscript_t **)p == &( (actor_t *)original )->AnimScriptSpecific ) {
			index = -1;
		} else {
			index = *(scr_animscript_t **)p - g_animScriptList + 1;
		}
		*(int *)p = index;
		break;
	case SF_PATHNODE:
		*(int *)p = Path_SaveIndex( *(pathnode_t **)p );
		break;
	case SF_ANIMTREE:
		if ( *(XAnimTree **)p ) {
			*(int *)p = Scr_GetAnimsIndex( trap_XAnimGetAnims( *(XAnimTree **)p ) );
		} else {
			*(int *)p = 0;
		}
		break;
	case SF_TAGINFO:
		*(int *)p = *(tagInfo_t **)p != NULL;
		break;
	case SF_ANIMSCRIPTED:
		*(int *)p = *(animscripted_t **)p != NULL;
		break;
	case SF_MODELINDEX:
		break;
	default:
		G_Error( "WriteField1: unknown field type" );
		break;
	}
}

/*
==============
WriteField2

Writes what a field points to after the structure
==============
*/
void WriteField2( const saveField_t *field, byte *base ) {
	void *p;

	p = (void *)( base + field->ofs );
	switch ( field->type ) {
	case SF_STRING:
		if ( *(unsigned short *)p ) {
			trap_SaveWrite( SL_ConvertToString( *(unsigned short *)p ), strlen( SL_ConvertToString( *(unsigned short *)p ) ) + 1 );
		}
		break;
	case SF_TAGINFO:
		if ( *(tagInfo_t **)p ) {
			tagInfo_t tagInfo;
			byte buffer[2 * sizeof( tagInfo_t )];

			tagInfo = **(tagInfo_t **)p;
			G_WriteStruct( tagInfoSaveFields, *(byte **)p, (byte *)&tagInfo, sizeof( tagInfo_t ), buffer, sizeof( buffer ) );
		}
		break;
	case SF_ANIMSCRIPTED:
		if ( *(animscripted_t **)p ) {
			animscripted_t scripted;
			byte buffer[2 * sizeof( animscripted_t )];

			scripted = **(animscripted_t **)p;
			G_WriteStruct( animscriptedSaveFields, *(byte **)p, (byte *)&scripted, sizeof( animscripted_t ), buffer, sizeof( buffer ) );
		}
		break;
	}
}

/*
==============
ReadField

Converts a field of a loaded structure back from its saved form
==============
*/
void ReadField( const saveField_t *field, byte *base, byte *original ) {
	void *p;
	int len;
	int index;

	p = (void *)( base + field->ofs );
	switch ( field->type ) {
	case SF_STRING:
		len = *(unsigned short *)p;
		if ( !len ) {
			*(unsigned short *)p = 0;
		} else {
			char string[0x10000];

			G_LoadRead( string, len );
			*(unsigned short *)p = SL_GetString( string, 0 );
		}
		break;
	case SF_ENTITY:
		index = *(int *)p;
		if ( index > MAX_GENTITIES || index < 0 ) {
			G_Error( "ReadField: entity out of range (%i)", index );
		}
		if ( index ) {
			*(gentity_t **)p = &g_entities[index - 1];
		} else {
			*(gentity_t **)p = NULL;
		}
		break;
	case SF_CLIENT:
		index = *(int *)p;
		if ( index > MAX_CLIENTS_SP || index < 0 ) {
			G_Error( "ReadField: client out of range (%i)", index );
		}
		if ( index ) {
			*(gclient_t **)p = &level.clients[index - 1];
		} else {
			*(gclient_t **)p = NULL;
		}
		break;
	case SF_ITEM:
		index = *(int *)p;
		if ( index == -1 ) {
			*(gitem_t **)p = NULL;
		} else {
			*(gitem_t **)p = &bg_itemlist[index];
		}
		break;
	case SF_ACTOR:
		index = *(int *)p;
		if ( index > MAX_ACTORS || index < 0 ) {
			G_Error( "ReadField: actor out of range (%i)", index );
		}
		if ( index ) {
			*(actor_t **)p = &level.actors[index - 1];
		} else {
			*(actor_t **)p = NULL;
		}
		break;
	case SF_SENTIENT:
		index = *(int *)p;
		if ( index > MAX_SENTIENTS || index < 0 ) {
			G_Error( "ReadField: sentient out of range (%i)", index );
		}
		if ( index ) {
			*(sentient_t **)p = &level.sentients[index - 1];
		} else {
			*(sentient_t **)p = NULL;
		}
		break;
	case SF_VEHICLE:
		index = *(int *)p;
		if ( index > MAX_VEHICLES || index < 0 ) {
			G_Error( "ReadField: vehicle out of range (%i)", index );
		}
		if ( index ) {
			*(scr_vehicle_t **)p = &level.vehicles[index - 1];
		} else {
			*(scr_vehicle_t **)p = NULL;
		}
		break;
	case SF_TURRETINFO:
		index = *(int *)p;
		if ( (unsigned)index > MAX_TURRETS ) {
			G_Error( "ReadField: turret out of range (%i)", index );
		}
		if ( index ) {
			*(turretInfo_t **)p = &level.turrets[index - 1];
		} else {
			*(turretInfo_t **)p = NULL;
		}
		break;
	case SF_THREAD:
		*(unsigned short *)p = Scr_Import_ConvertThreadFromLoad( *(unsigned short *)p );
		break;
	case SF_ANIMSCRIPT:
		index = *(int *)p;
		if ( index > (int)NUM_ANIMSCRIPTS || index < -1 ) {
			G_Error( "ReadField: animscript out of range (%i)", index );
		}
		if ( !index ) {
			*(scr_animscript_t **)p = NULL;
		} else if ( index == -1 ) {
			*(scr_animscript_t **)p = &( (actor_t *)original )->AnimScriptSpecific;
		} else {
			*(scr_animscript_t **)p = &g_animScriptList[index - 1];
		}
		break;
	case SF_PATHNODE:
		*(pathnode_t **)p = Path_LoadNode( *(int *)p );
		break;
	case SF_ANIMTREE:
		if ( *(int *)p ) {
			*(XAnimTree **)p = trap_XAnimCreateSmallTree( ( (XAnim * ( * )( int index ))Scr_GetAnims )( *(int *)p ) );
		} else {
			*(XAnimTree **)p = NULL;
		}
		break;
	case SF_TAGINFO:
		if ( *(int *)p ) {
			tagInfo_t tagInfo;
			byte buffer[2 * sizeof( tagInfo_t )];

			*(tagInfo_t **)p = (tagInfo_t *)MT_Alloc( sizeof( tagInfo_t ), 16 );
			G_ReadStruct( tagInfoSaveFields, NULL, *(byte **)p, sizeof( tagInfo_t ), buffer, sizeof( buffer ), (byte *)&tagInfo, sizeof( tagInfo ) );
		}
		break;
	case SF_ANIMSCRIPTED:
		if ( *(int *)p ) {
			animscripted_t scripted;
			byte buffer[2 * sizeof( animscripted_t )];

			*(animscripted_t **)p = (animscripted_t *)MT_Alloc( sizeof( animscripted_t ), 16 );
			G_ReadStruct( animscriptedSaveFields, NULL, *(byte **)p, sizeof( animscripted_t ), buffer, sizeof( buffer ), (byte *)&scripted, sizeof( scripted ) );
		}
		break;
	case SF_MODELINDEX:
		*(byte *)p = level_modelRemap[*(byte *)p];
		break;
	default:
		G_Error( "ReadField: unknown field type" );
		break;
	}
}

/*
==============
G_Save_Encode

Run length encodes the zeros of a structure
==============
*/
int G_Save_Encode( byte *raw, byte *out, int rawsize, int outsize ) {
	int rawcount, oldrawcount, outcount;
	int mode;
	byte count;

	rawcount = 0;
	outcount = 0;
	while ( rawcount < rawsize ) {
		oldrawcount = rawcount;
		// is this a non-zero run?
		if ( raw[rawcount] ) {
			mode = 1;
		} else {
			mode = 0;
		}
		count = 0;
		while ( rawcount < rawsize && ( raw[rawcount] != 0 ) == mode && count < 0x7f ) {
			rawcount++;
			count++;
		}
		// write the count, followed by data if required
		out[outcount] = count;
		// if not zeros, set the sign bit
		if ( !mode ) {
			out[outcount] |= 0x80;
			outcount++;
		} else {
			outcount++;
			// write the non-zero data
			memcpy( out + outcount, raw + oldrawcount, count );
			outcount += count;
		}
	}
	return outcount;
}

/*
==============
G_EncodeAndWrite
==============
*/
void G_EncodeAndWrite( byte *raw, byte *out, int rawsize, int outsize ) {
	int length;

	length = G_Save_Encode( raw, out, rawsize, outsize );
	trap_SaveWrite( &length, sizeof( length ) );
	trap_SaveWrite( out, length );
}

/*
==============
G_WriteStruct

temp is a copy of original that the fields are converted in
==============
*/
void G_WriteStruct( const saveField_t *fields, byte *original, byte *temp, int size, byte *buffer, int bufferSize ) {
	const saveField_t *field;

	for ( field = fields; field->type; field++ ) {
		WriteField1( field, temp, original );
	}

	G_EncodeAndWrite( temp, buffer, size, bufferSize );

	for ( field = fields; field->type; field++ ) {
		WriteField2( field, original );
	}
}

/*
==============
G_Save_Decode
==============
*/
void G_Save_Decode( byte *in, int insize, byte *out, int outsize ) {
	int incount, outcount;
	byte count;

	incount = 0;
	outcount = 0;
	while ( incount < insize ) {
		// read the count
		count = in[incount++];
		// if it's negative, zero it out
		if ( count & 0x80 ) {
			count &= 0x7f;
			memset( out + outcount, 0, count );
			outcount += count;
		} else {
			// copy the data from "in"
			memcpy( out + outcount, in + incount, count );
			outcount += count;
			incount += count;
		}
	}
}

/*
==============
G_ReadAndDecode
==============
*/
void G_ReadAndDecode( byte *buffer, int bufferSize, byte *out, int outsize ) {
	int size;

	G_LoadRead( &size, sizeof( size ) );
	if ( size > bufferSize ) {
		G_Error( "G_LoadGame: encoded chunk is greater than buffer" );
	}
	G_LoadRead( buffer, size );
	G_Save_Decode( buffer, size, out, outsize );
}

/*
==============
G_ReadStruct

The structure is decoded into temp, converted, and copied over original;
the ignored fields keep their value in original
==============
*/
void G_ReadStruct( const saveField_t *fields, const ignoreField_t *ignoreFields, byte *original, int size,
				   byte *buffer, int bufferSize, byte *temp, int tempSize ) {
	const saveField_t *field;
	const ignoreField_t *ignore;

	G_ReadAndDecode( buffer, bufferSize, temp, tempSize );

	for ( field = fields; field->type; field++ ) {
		ReadField( field, temp, original );
	}

	if ( ignoreFields ) {
		for ( ignore = ignoreFields; ignore->len; ignore++ ) {
			memcpy( temp + ignore->ofs, original + ignore->ofs, ignore->len );
		}
	}

	memcpy( original, temp, size );
}

/*
==============
WriteClient
==============
*/
void WriteClient( gclient_t *cl ) {
	gclient_t temp;
	byte buffer[2 * sizeof( gclient_t )];
	char string[256];

	temp = *cl;

	// the events are not saved
	memset( temp.ps.events, 0, sizeof( temp.ps.events ) );
	temp.ps.eventSequence = 0;
	temp.ps.oldEventSequence = 0;
	temp.ps.entityEventSequence = 0;
	memset( temp.ps.eventParms, 0, sizeof( temp.ps.eventParms ) );

	G_WriteStruct( gclientSaveFields, (byte *)cl, (byte *)&temp, sizeof( gclient_t ), buffer, sizeof( buffer ) );

	trap_SaveWrite( &cl->sess.cmd.buttons, 1 );
	trap_SaveWrite( &cl->sess.cmd.wbuttons, 1 );
	WriteWeaponIndex( cl->sess.cmd.weapon );

	WriteCStyleString( cg_weaponSelect.string, 256 );
	WriteCStyleString( cg_weaponSelectTime.string, 256 );
	WriteCStyleString( cl_run.string, 256 );
	WriteCStyleString( cl_stance.string, 256 );

	trap_Cvar_VariableStringBuffer( "cg_deadscreen_backdrop", string, sizeof( string ) );
	WriteCStyleString( string, 256 );
	trap_Cvar_VariableStringBuffer( "cg_deadscreen_levelname", string, sizeof( string ) );
	WriteCStyleString( string, 256 );
	trap_Cvar_VariableStringBuffer( "cg_victoryscreen_backdrop", string, sizeof( string ) );
	WriteCStyleString( string, 256 );
	trap_Cvar_VariableStringBuffer( "cg_victoryscreen_levelname", string, sizeof( string ) );
	WriteCStyleString( string, 256 );
}

/*
==============
ReadClient
==============
*/
void ReadClient( gclient_t *cl, int size ) {
	gclient_t temp;
	byte buffer[2 * sizeof( gclient_t )];
	char string[256];
	gentity_t *ent;

	G_ReadStruct( gclientSaveFields, gclientIgnoreFields, (byte *)cl, size, buffer, sizeof( buffer ), (byte *)&temp, sizeof( temp ) );

	cl->ps.pm_flags |= PMF_LIMIT_CATCHUP;
	cl->ps.pm_time = 1000;

	ent = &g_entities[cl->ps.clientNum];
	trap_GetUsercmd( ent->client - level.clients, &ent->client->sess.cmd );
	SetClientViewAngle( ent, ent->client->ps.viewangles );

	G_LoadRead( &cl->sess.cmd.buttons, 1 );
	G_LoadRead( &cl->sess.cmd.wbuttons, 1 );
	cl->sess.cmd.weapon = ReadWeaponIndex();
	trap_SetNextUsercmdButtonsAndWeapons( cl->sess.cmd.buttons, cl->sess.cmd.wbuttons, cl->sess.cmd.weapon );

	ReadCStyleString( string, sizeof( string ) );
	trap_Cvar_SetVar( &cg_weaponSelect, string );
	ReadCStyleString( string, sizeof( string ) );
	trap_Cvar_SetVar( &cg_weaponSelectTime, string );
	ReadCStyleString( string, sizeof( string ) );
	trap_Cvar_SetVar( &cl_run, string );
	ReadCStyleString( string, sizeof( string ) );
	trap_Cvar_SetVar( &cl_stance, string );
	ReadCStyleString( string, sizeof( string ) );
	trap_Cvar_SetVar( &cg_deadscreen_backdrop, string );
	ReadCStyleString( string, sizeof( string ) );
	trap_Cvar_SetVar( &cg_deadscreen_levelname, string );
	ReadCStyleString( string, sizeof( string ) );
	trap_Cvar_SetVar( &cg_victoryscreen_backdrop, string );
	ReadCStyleString( string, sizeof( string ) );
	trap_Cvar_SetVar( &cg_victoryscreen_levelname, string );
}

/*
==============
WriteEntityDisconnectedLinks
==============
*/
void WriteEntityDisconnectedLinks( gentity_t *ent ) {
	int i;

	i = ent->pathLinkInfo;
	if ( !i ) {
		return;
	}
	do {
		trap_SaveWrite( &level_pathLinkInfoArray[i], sizeof( pathlinkinfo_t ) );
		i = level_pathLinkInfoArray[i].next;
	} while ( i != ent->pathLinkInfo );
}

/*
==============
ReadEntityDisconnectedLinks

Disconnects the links again and takes their records off the free list
==============
*/
void ReadEntityDisconnectedLinks( gentity_t *ent ) {
	int i;
	int j;
	pathlinkinfo_t info;
	pathnode_t *node;
	unsigned short prev;
	unsigned short next;

	i = ent->pathLinkInfo;
	if ( !i ) {
		return;
	}
	do {
		G_LoadRead( &info, sizeof( info ) );
		node = &g_path.nodes[info.from];
		for ( j = node->totalLinkCount - 1; node->Links[j].nodeNum != info.to; j-- ) {
		}
		node->Links[j].disconnectCount++;
		prev = level_pathLinkInfoArray[i].prev;
		next = level_pathLinkInfoArray[i].next;
		level_pathLinkInfoArray[prev].next = next;
		level_pathLinkInfoArray[next].prev = prev;
		level_pathLinkInfoArray[i] = info;
		i = level_pathLinkInfoArray[i].next;
	} while ( i != ent->pathLinkInfo );
}

/*
==============
WriteEntity
==============
*/
void WriteEntity( gentity_t *ent ) {
	gentity_t temp;
	byte buffer[2 * sizeof( gentity_t )];

	temp = *ent;
	G_WriteStruct( gentitySaveFields, (byte *)ent, (byte *)&temp, sizeof( gentity_t ), buffer, sizeof( buffer ) );

	if ( ent->s.weapon ) {
		WriteWeaponIndex( ent->s.weapon );
	}

	WriteEntityDisconnectedLinks( ent );

	trap_SaveCEntity( ent->s.number );
}

/*
==============
ReadEntity
==============
*/
void ReadEntity( gentity_t *ent, int size ) {
	gentity_t backup;
	gentity_t temp;
	byte buffer[2 * sizeof( gentity_t )];

	backup = *ent;

	G_ReadStruct( gentitySaveFields, gentityIgnoreFields, (byte *)ent, size, buffer, sizeof( buffer ), (byte *)&temp, sizeof( temp ) );

	if ( ent->r.linked ) {
		trap_LinkEntity( ent );
	} else {
		trap_UnlinkEntity( ent );
	}

	// the area portals follow the doors
	if ( ent->s.eType == ET_MOVER && ( !backup.inuse || backup.s.eType != ET_MOVER || ent->moverState != backup.moverState ) ) {
		if ( ent->teammaster == ent || !ent->teammaster ) {
			if ( ent->moverState == MOVER_POS1ROTATE || ent->moverState == MOVER_POS1 ) {
				trap_AdjustAreaPortalState( ent, qfalse );
			} else if ( backup.inuse && backup.s.eType == ET_MOVER ) {
				temp = *ent;
				*ent = backup;
				trap_LinkEntity( ent );
				trap_AdjustAreaPortalState( ent, qtrue );
				*ent = temp;
				trap_LinkEntity( ent );
			}
		}
	}

	if ( ent->s.number == 0 ) {
		trap_Cvar_Set( "cg_yougotMail", "0" );
	}

	if ( ent->s.weapon ) {
		ent->s.weapon = ReadWeaponIndex();
	}

	ReadEntityDisconnectedLinks( ent );

	trap_LoadCEntity( ent->s.number );
}

/*
==============
WriteActor
==============
*/
void WriteActor( actor_t *actor ) {
	int inuse;

	inuse = actor->iUseTime >= 0;
	trap_SaveWrite( &inuse, 1 );
	if ( inuse ) {
		actor_t temp;
		byte buffer[2 * sizeof( actor_t )];

		temp = *actor;
		G_WriteStruct( actorSaveFields, (byte *)actor, (byte *)&temp, sizeof( actor_t ), buffer, sizeof( buffer ) );
	}
}

/*
==============
ReadActor
==============
*/
void ReadActor( actor_t *actor, int size ) {
	int inuse;
	actor_t temp;
	byte buffer[2 * sizeof( actor_t )];

	inuse = 0;
	G_LoadRead( &inuse, 1 );
	if ( !inuse ) {
		actor->iUseTime = -1;
		return;
	}

	G_ReadStruct( actorSaveFields, NULL, (byte *)actor, size, buffer, sizeof( buffer ), (byte *)&temp, sizeof( temp ) );
	actor->pszDebugInfo = "";
}

/*
==============
WriteSentient
==============
*/
void WriteSentient( sentient_t *sentient ) {
	int inuse;

	inuse = sentient->iUseTime >= 0;
	trap_SaveWrite( &inuse, 1 );
	if ( inuse ) {
		sentient_t temp;
		byte buffer[2 * sizeof( sentient_t )];

		temp = *sentient;
		G_WriteStruct( sentientSaveFields, (byte *)sentient, (byte *)&temp, sizeof( sentient_t ), buffer, sizeof( buffer ) );
	}
}

/*
==============
ReadSentient
==============
*/
void ReadSentient( sentient_t *sentient, int size ) {
	int inuse;
	sentient_t temp;
	byte buffer[2 * sizeof( sentient_t )];

	inuse = 0;
	G_LoadRead( &inuse, 1 );
	if ( !inuse ) {
		sentient->iUseTime = -1;
		return;
	}

	G_ReadStruct( sentientSaveFields, NULL, (byte *)sentient, size, buffer, sizeof( buffer ), (byte *)&temp, sizeof( temp ) );
}

/*
==============
WriteVehicle
==============
*/
void WriteVehicle( scr_vehicle_t *vehicle ) {
	scr_vehicle_t temp;
	byte buffer[2 * sizeof( scr_vehicle_t )];
	int inuse;

	temp = *vehicle;
	inuse = vehicle->entNum != ENTITYNUM_NONE;
	trap_SaveWrite( &inuse, sizeof( inuse ) );
	if ( inuse ) {
		G_WriteStruct( vehicleSaveFields, (byte *)vehicle, (byte *)&temp, sizeof( scr_vehicle_t ), buffer, sizeof( buffer ) );
		WriteVehicleIndex( vehicle->infoIdx );
	}
}

/*
==============
ReadVehicle
==============
*/
void ReadVehicle( scr_vehicle_t *vehicle, int size ) {
	scr_vehicle_t temp;
	byte buffer[2 * sizeof( scr_vehicle_t )];
	int inuse;

	inuse = 0;
	G_LoadRead( &inuse, sizeof( inuse ) );
	if ( inuse ) {
		G_ReadStruct( vehicleSaveFields, NULL, (byte *)vehicle, sizeof( scr_vehicle_t ), buffer, sizeof( buffer ), (byte *)&temp, sizeof( temp ) );
		vehicle->infoIdx = ReadVehicleIndex();
	}
}

/*
==============
WriteTurretInfo
==============
*/
void WriteTurretInfo( turretInfo_t *turretInfo ) {
	turretInfo_t temp;
	byte buffer[2 * sizeof( turretInfo_t )];
	int inuse;

	temp = *turretInfo;
	inuse = turretInfo->inuse;
	trap_SaveWrite( &inuse, sizeof( inuse ) );
	if ( inuse ) {
		G_WriteStruct( turretSaveFields, (byte *)turretInfo, (byte *)&temp, sizeof( turretInfo_t ), buffer, sizeof( buffer ) );
	}
}

/*
==============
ReadTurretInfo
==============
*/
void ReadTurretInfo( turretInfo_t *turretInfo, int size ) {
	turretInfo_t temp;
	byte buffer[2 * sizeof( turretInfo_t )];
	int inuse;

	inuse = 0;
	G_LoadRead( &inuse, sizeof( inuse ) );
	if ( inuse ) {
		G_ReadStruct( turretSaveFields, NULL, (byte *)turretInfo, sizeof( turretInfo_t ), buffer, sizeof( buffer ), (byte *)&temp, sizeof( temp ) );
	}
}

// the part of a path node that changes while the level runs
#define PATHNODE_SAVE_SIZE          ( (int)&( (pathnode_t *)0 )->type )

/*
==============
WritePathNodes

The claims of the nodes and the order of their links: the connected links
are kept first
==============
*/
void WritePathNodes( void ) {
	pathnode_t *node;
	byte temp[PATHNODE_SAVE_SIZE];
	byte buffer[2 * PATHNODE_SAVE_SIZE];
	int i;
	int nodeNum;

	for ( node = Path_FirstNode( -1 ); node; node = Path_NextNode( node, -1 ) ) {
		memcpy( temp, node, PATHNODE_SAVE_SIZE );
		G_WriteStruct( pathnodeSaveFields, (byte *)node, temp, PATHNODE_SAVE_SIZE, buffer, sizeof( buffer ) );

		if ( node->wLinkCount != node->totalLinkCount ) {
			for ( i = 0; i < node->wLinkCount; i++ ) {
				nodeNum = node->Links[i].nodeNum;
				trap_SaveWrite( &nodeNum, sizeof( nodeNum ) );
			}
		}
	}
}

/*
==============
ReadPathNodes
==============
*/
void ReadPathNodes( void ) {
	pathnode_t *node;
	byte temp[PATHNODE_SAVE_SIZE];
	byte buffer[2 * PATHNODE_SAVE_SIZE];
	int i;
	int j;
	int nodeNum;
	pathlink_t link;

	for ( node = Path_FirstNode( -1 ); node; node = Path_NextNode( node, -1 ) ) {
		G_ReadStruct( pathnodeSaveFields, NULL, (byte *)node, PATHNODE_SAVE_SIZE, buffer, sizeof( buffer ), temp, sizeof( temp ) );

		if ( node->wLinkCount != node->totalLinkCount ) {
			for ( i = 0; i < node->wLinkCount; i++ ) {
				G_LoadRead( &nodeNum, sizeof( nodeNum ) );
				for ( j = node->totalLinkCount - 1; node->Links[j].nodeNum != nodeNum; j-- ) {
				}
				link = node->Links[j];
				node->Links[j] = node->Links[i];
				node->Links[i] = link;
			}
		}
	}
}

/*
==============
WriteBadPlaces
==============
*/
void WriteBadPlaces( void ) {
	int i;
	badplace_t *place;
	badplace_t temp;
	byte buffer[2 * sizeof( badplace_t )];

	for ( i = 0, place = g_badplaces; i < PATH_MAX_BADPLACES; i++, place++ ) {
		temp = *place;
		G_WriteStruct( badplaceSaveFields, (byte *)place, (byte *)&temp, sizeof( badplace_t ), buffer, sizeof( buffer ) );
	}
}

/*
==============
ReadBadPlaces
==============
*/
void ReadBadPlaces( void ) {
	unsigned int i;
	badplace_t temp;
	byte buffer[2 * sizeof( badplace_t )];

	for ( i = 0; i < PATH_MAX_BADPLACES; i++ ) {
		temp = g_badplaces[i];
		G_ReadStruct( badplaceSaveFields, NULL, (byte *)&g_badplaces[i], sizeof( badplace_t ), buffer, sizeof( buffer ), (byte *)&temp, sizeof( temp ) );
		if ( g_badplaces[i].type != BADPLACE_FREE ) {
			Path_UpdateBadPlaceCount( &g_badplaces[i], 1 );
		}
	}
}

/*
==============
WriteTime
==============
*/
void WriteTime( void ) {
	qtime_t tm;

	trap_RealTime( &tm );
	trap_SaveWrite( &tm.tm_sec, sizeof( tm.tm_sec ) );
	trap_SaveWrite( &tm.tm_min, sizeof( tm.tm_min ) );
	trap_SaveWrite( &tm.tm_hour, sizeof( tm.tm_hour ) );
	trap_SaveWrite( &tm.tm_mday, sizeof( tm.tm_mday ) );
	trap_SaveWrite( &tm.tm_mon, sizeof( tm.tm_mon ) );
	trap_SaveWrite( &tm.tm_year, sizeof( tm.tm_year ) );
	trap_SaveWrite( &tm.tm_wday, sizeof( tm.tm_wday ) );
	trap_SaveWrite( &tm.tm_yday, sizeof( tm.tm_yday ) );
	trap_SaveWrite( &tm.tm_isdst, sizeof( tm.tm_isdst ) );
}

/*
==============
ReadTime
==============
*/
void ReadTime( qtime_t *tm ) {
	G_LoadRead( &tm->tm_sec, sizeof( tm->tm_sec ) );
	G_LoadRead( &tm->tm_min, sizeof( tm->tm_min ) );
	G_LoadRead( &tm->tm_hour, sizeof( tm->tm_hour ) );
	G_LoadRead( &tm->tm_mday, sizeof( tm->tm_mday ) );
	G_LoadRead( &tm->tm_mon, sizeof( tm->tm_mon ) );
	G_LoadRead( &tm->tm_year, sizeof( tm->tm_year ) );
	G_LoadRead( &tm->tm_wday, sizeof( tm->tm_wday ) );
	G_LoadRead( &tm->tm_yday, sizeof( tm->tm_yday ) );
	G_LoadRead( &tm->tm_isdst, sizeof( tm->tm_isdst ) );
}

/*
==============
G_Save_TimeStr
==============
*/
char *G_Save_TimeStr( void ) {
	qtime_t tm;

	trap_RealTime( &tm );
	return va( "%2i:%s%i:%s%i %s",
			   1 + ( tm.tm_hour + 11 ) % 12,    // 12 hour format
			   tm.tm_min > 9 ? "" : "0",         // minute padding
			   tm.tm_min,
			   tm.tm_sec > 9 ? "" : "0",         // second padding
			   tm.tm_sec,
			   tm.tm_hour < 12 ? "am" : "pm" );
}

static const char *monthStr[12] = {
	"JAN",
	"FEB",
	"MAR",
	"APR",
	"MAY",
	"JUN",
	"JUL",
	"AUG",
	"SEP",
	"OCT",
	"NOV",
	"DEC",
};

/*
==============
G_Save_DateStr
==============
*/
char *G_Save_DateStr( void ) {
	qtime_t tm;

	trap_RealTime( &tm );
	return va( "%s %i, %i", monthStr[tm.tm_mon], tm.tm_mday, 1900 + tm.tm_year );
}

/*
==============
G_SaveConfigstrings
==============
*/
void G_SaveConfigstrings( int start, int count ) {
	int i;
	char string[1024];

	for ( i = 0; i < count; i++ ) {
		trap_GetConfigstring( start + i, string, sizeof( string ) );
		WriteCStyleString( string, sizeof( string ) );
	}
}

/*
==============
G_LoadConfigstrings
==============
*/
void G_LoadConfigstrings( int start, int count ) {
	int i;
	char string[1024];

	for ( i = 0; i < count; i++ ) {
		ReadCStyleString( string, sizeof( string ) );
		trap_SetConfigstring( start + i, string );
	}
}

/*
==============
G_LoadModelPrecacheList

The models are precached again, their indexes can change
==============
*/
void G_LoadModelPrecacheList( void ) {
	int i;
	char string[1024];

	for ( i = 0; i < CS_MODELS_COUNT; i++ ) {
		ReadCStyleString( string, sizeof( string ) );
		level_modelRemap[i] = string[0] ? G_ModelIndex( string ) : 0;
	}
}

/*
==============
G_SaveItems
==============
*/
void G_SaveItems( void ) {
	int *count;
	int i;

	// the count is filled in below
	i = 0;
	count = (int *)trap_SaveWrite( &i, sizeof( i ) );
	for ( i = 1; i < bg_numItems; i++ ) {
		if ( itemRegistered[i] ) {
			WriteItemIndex( i );
			( *count )++;
		}
	}
}

/*
==============
G_SaveGame

The header is written as is, the rest of the savegame is compressed
==============
*/
int G_SaveGame( const char *name, const char *description, const char *screenShot, int checksum ) {
	gentity_t *ent;
	gclient_t *client;
	int placeholder;
	char cleanName[64];
	int i;
	qboolean internal;
	vmCvar_t mapname;
	vmCvar_t campaign;
	const char *buildNumber;
	unsigned int scriptChecksum[3];
	int hasScriptSource;
	char screenShotName[64];
	char mapnameUpper[256];
	char defaultDescription[64];
	char timeString[64];
	char healthString[64];
	char difficulty[64];
	char fullDescription[256];
	int time;
	int minutes;
	int seconds;
	int health;
	byte *base;
	byte *start;
	byte *scriptStart;
	byte *end;
	int *uncompressedSize;
	int *entitiesOfs;
	int *scriptOfs;
	int *scriptSize;
	int *size;
	byte *compressed;
	int uncompressedLen;
	int headerLen;
	int totalLen;
	char tempShotName[64];
	char shotPath[64];
	fileHandle_t f;
	byte *blank;
	int len;

	placeholder = 0x12345678;

	G_DPrintf( "G_SaveGame '%s' '%s'\n", name, description ? description : "" );

	if ( !name ) {
		name = "current";
	}

	for ( i = 0; i < strlen( name ); i++ ) {
		if ( name[i] == '/' ) {
			cleanName[i] = '-';
		} else if ( Q_isnamechar( name[i] ) || name[i] == '\\' ) {
			cleanName[i] = name[i];
		} else {
			G_Printf( "G_SaveGame: '%s'.  Invalid character (%c) in filename. Must use alphanumeric characters only.\n", name, name[i] );
			return 0;
		}
	}
	cleanName[i] = 0;

	if ( !Q_stricmpn( cleanName, "internal", 8 ) && ( cleanName[8] == '/' || cleanName[8] == '\\' ) ) {
		internal = qtrue;
	} else {
		internal = qfalse;
		if ( g_entities[0].health <= 0 ) {
			G_Printf( "G_SaveGame: Can not same the game while dead.\n" );
			return 0;
		}
	}

	trap_InitSave();
	base = (byte *)trap_SaveWrite( NULL, 0 );

	// the header
	i = SAVE_VERSION;
	trap_SaveWrite( &i, sizeof( i ) );

	trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );
	WriteCStyleString( mapname.string, 256 );

	buildNumber = (const char *)trap_GetBuildNumber();
	WriteCStyleString( buildNumber, 256 );

	trap_SaveWrite( &checksum, sizeof( checksum ) );

	( (void ( * )( unsigned int *out ))Scr_GetChecksum )( scriptChecksum );
	trap_SaveWrite( scriptChecksum, sizeof( scriptChecksum ) );

	hasScriptSource = ( (int ( * )( void ))Scr_HasSourceFiles )();
	trap_SaveWrite( &hasScriptSource, sizeof( hasScriptSource ) );

	trap_Cvar_Register( &campaign, "ui_campaign", "american", CVAR_ARCHIVE );
	WriteCStyleString( campaign.string, 256 );

	if ( screenShot ) {
		if ( screenShot[0] && screenShot[0] != ' ' && strlen( screenShot ) < sizeof( screenShotName ) ) {
			strcpy( screenShotName, screenShot );
		} else {
			Com_sprintf( screenShotName, sizeof( screenShotName ), "levelshots/%s.tga", mapname.string );
		}
		WriteCStyleString( screenShotName, 256 );
	} else {
		Com_sprintf( screenShotName, sizeof( screenShotName ), "save/%s.jpg", cleanName );
		WriteCStyleString( screenShotName, 256 );
	}

	trap_SaveWrite( &level.time, sizeof( level.time ) );

	// the description the menus show
	time = level.time;
	if ( time < 3600000 ) {
		minutes = time / 1000 / 60;
	} else {
		minutes = time % 3600000 / 1000 / 60;
	}

	strncpy( mapnameUpper, mapname.string, sizeof( mapnameUpper ) - 1 );
	mapnameUpper[sizeof( mapnameUpper ) - 1] = 0;
	for ( i = 0; i < strlen( mapnameUpper ); i++ ) {
		mapnameUpper[i] = toupper( mapnameUpper[i] );
	}

	memset( fullDescription, 0, sizeof( fullDescription ) );

	if ( !description ) {
		Com_sprintf( defaultDescription, sizeof( defaultDescription ), "\x15%s", mapnameUpper );
		description = defaultDescription;
	}

	trap_Cvar_VariableStringBuffer( "svg_timestring", timeString, sizeof( timeString ) );
	if ( !strlen( timeString ) ) {
		Com_sprintf( timeString, sizeof( timeString ), "GAME_LEVELTIME" );
	}
	trap_Cvar_VariableStringBuffer( "svg_healthstring", healthString, sizeof( healthString ) );
	if ( !strlen( healthString ) ) {
		Com_sprintf( healthString, sizeof( healthString ), "GAME_HEALTH" );
	}

	if ( g_entities[0].health && g_entities[0].client->sess.maxHealth ) {
		health = (int)( (float)( g_entities[0].health * 100 ) / g_entities[0].client->sess.maxHealth );
		if ( health < 1 ) {
			health = 1;
		} else if ( health > 100 ) {
			health = 100;
		}
	} else {
		health = 1;
	}

	switch ( g_gameskill.integer ) {
	case 0:
		strcpy( difficulty, "GAME_DIFFICULTY_EASY" );
		break;
	case 1:
		strcpy( difficulty, "GAME_DIFFICULTY_MEDIUM" );
		break;
	case 2:
		strcpy( difficulty, "GAME_DIFFICULTY_HARD" );
		break;
	case 3:
		strcpy( difficulty, "GAME_DIFFICULTY_FU" );
		break;
	default:
		strcpy( difficulty, "GAME_DIFFICULTY_UNKNOWN" );
		break;
	}

	seconds = time / 1000;
	Com_sprintf( fullDescription, sizeof( fullDescription ), "%s\x15\n\x14%s\x15: %s\n\x14%s\x15\n\x14%s\x15: %i",
				 description, timeString,
				 va( "%2i:%s%i:%s%i", seconds / 60 / 60, minutes > 9 ? "" : "0", minutes, seconds % 60 > 9 ? "" : "0", seconds % 60 ),
				 difficulty, healthString, health );
	WriteCStyleString( fullDescription, 256 );

	WriteTime();

	uncompressedSize = (int *)trap_SaveWrite( &placeholder, sizeof( placeholder ) );

	// the compressed part
	start = (byte *)trap_SaveWrite( NULL, 0 );
	entitiesOfs = (int *)trap_SaveWrite( &placeholder, sizeof( placeholder ) );
	scriptOfs = (int *)trap_SaveWrite( &placeholder, sizeof( placeholder ) );

	if ( hasScriptSource ) {
		( (void ( * )( int ( * )( const void *, int ) ))Scr_SaveSource )( trap_SaveWrite );
	}

	G_SaveItems();
	G_SaveConfigstrings( CS_MODELS, CS_MODELS_COUNT );
	G_SaveConfigstrings( CS_EFFECTS, CS_EFFECTS_COUNT );
	G_SaveConfigstrings( CS_FX, CS_FX_COUNT );
	G_SaveConfigstrings( CS_SOUNDS, CS_SOUNDS_COUNT );
	G_SaveConfigstrings( CS_SHADERS, CS_SHADERS_COUNT );
	G_SaveConfigstrings( CS_LOCALIZED_STRINGS, CS_LOCALIZED_STRINGS_COUNT );

	trap_SaveWrite( &level.bPlayerIgnoreRadiusDamageLatched, sizeof( level.bPlayerIgnoreRadiusDamageLatched ) );

	size = (int *)trap_SaveWrite( &placeholder, sizeof( placeholder ) );
	*size = trap_SaveEffects();

	G_SaveConfigstrings( CS_MUSIC, 1 );
	G_SaveConfigstrings( CS_OBJECTIVES, CS_OBJECTIVES_COUNT );

	trap_SaveWrite( g_hudelems, sizeof( g_hudelems ) );
	trap_SaveWrite( &level.fFogOpaqueDist, sizeof( level.fFogOpaqueDist ) );
	trap_SaveWrite( &level.fFogOpaqueDistSqrd, sizeof( level.fFogOpaqueDistSqrd ) );

	G_SaveConfigstrings( 9, 1 );

	trap_SaveWrite( &level_drawCompassFriendlies, sizeof( level_drawCompassFriendlies ) );
	trap_SaveWrite( &g_gameskill.integer, sizeof( g_gameskill.integer ) );
	trap_SaveWrite( &g_player_maxhealth.integer, sizeof( g_player_maxhealth.integer ) );
	Sentient_WriteGlob();

	size = (int *)trap_SaveWrite( &placeholder, sizeof( placeholder ) );
	*size = trap_SaveSounds();
	size = (int *)trap_SaveWrite( &placeholder, sizeof( placeholder ) );
	*size = trap_SaveGameMessages();
	size = (int *)trap_SaveWrite( &placeholder, sizeof( placeholder ) );
	*size = trap_SaveCgameState();

	// the entities
	*entitiesOfs = (byte *)trap_SaveWrite( NULL, 0 ) - start;

	( (void ( * )( int ))Scr_SavePre )( 1 );

	WritePathNodes();
	WriteBadPlaces();

	trap_SaveWrite( &level.num_entities, sizeof( level.num_entities ) );
	i = sizeof( gentity_t );
	trap_SaveWrite( &i, sizeof( i ) );
	for ( i = 0; i < MAX_GENTITIES; i++ ) {
		ent = &g_entities[i];
		if ( !ent->inuse ) {
			continue;
		}
		trap_SaveWrite( &i, sizeof( i ) );
		WriteEntity( ent );
	}
	i = -1;
	trap_SaveWrite( &i, sizeof( i ) );

	i = sizeof( gclient_t );
	trap_SaveWrite( &i, sizeof( i ) );
	for ( i = 0; i < MAX_CLIENTS_SP; i++ ) {
		client = &level.clients[i];
		if ( client->sess.connected != CON_CONNECTED ) {
			continue;
		}
		trap_SaveWrite( &i, sizeof( i ) );
		WriteClient( client );
	}
	i = -1;
	trap_SaveWrite( &i, sizeof( i ) );

	i = sizeof( actor_t );
	trap_SaveWrite( &i, sizeof( i ) );
	for ( i = 0; i < MAX_ACTORS; i++ ) {
		WriteActor( &level.actors[i] );
	}

	i = sizeof( sentient_t );
	trap_SaveWrite( &i, sizeof( i ) );
	for ( i = 0; i < MAX_SENTIENTS; i++ ) {
		WriteSentient( &level.sentients[i] );
	}

	i = sizeof( scr_vehicle_t );
	trap_SaveWrite( &i, sizeof( i ) );
	for ( i = 0; i < MAX_VEHICLES; i++ ) {
		WriteVehicle( &level.vehicles[i] );
	}

	i = sizeof( turretInfo_t );
	trap_SaveWrite( &i, sizeof( i ) );
	for ( i = 0; i < MAX_TURRETS; i++ ) {
		WriteTurretInfo( &level.turrets[i] );
	}

	for ( i = 0; i < MAX_ACTOR_CORPSES; i++ ) {
		trap_SaveWrite( &g_actorCorpseInfo[i].entnum, sizeof( g_actorCorpseInfo[i].entnum ) );
		if ( g_actorCorpseInfo[i].entnum != -1 ) {
			trap_SaveWrite( &g_actorCorpseInfo[i].proneInfo, sizeof( g_actorCorpseInfo[i].proneInfo ) );
		}
	}

	trap_SaveWrite( &level.pendingTriggerListSize, sizeof( level.pendingTriggerListSize ) );
	trap_SaveWrite( level.pendingTriggerList, level.pendingTriggerListSize * sizeof( level.pendingTriggerList[0] ) );

	trap_SaveWeaponInfo();

	// the script variables and the anim trees
	scriptStart = (byte *)trap_SaveWrite( NULL, 0 );
	*scriptOfs = scriptStart - start;
	scriptSize = (int *)trap_SaveWrite( &placeholder, sizeof( placeholder ) );

	( (void ( * )( int ))Scr_SavePost )( level.time );

	for ( i = 0; i < MAX_ACTORS; i++ ) {
		trap_XAnimSaveAnimTree( g_actorXAnimTrees[i] );
	}
	for ( i = 0; i < MAX_ACTOR_CORPSES; i++ ) {
		trap_XAnimSaveAnimTree( g_actorCorpseInfo[i].tree );
	}
	for ( i = 0; i < MAX_GENTITIES; i++ ) {
		ent = &g_entities[i];
		if ( ent->inuse && ent->pAnimTree ) {
			trap_XAnimSaveAnimTree( ent->pAnimTree );
		}
	}

	trap_SaveViewModelAnimTrees();

	Scr_SaveShutdown();

	end = (byte *)trap_SaveWrite( NULL, 0 );
	*scriptSize = end - scriptStart - 4;

	// compress everything after the header
	*uncompressedSize = end - start;
	headerLen = start - base;
	uncompressedLen = end - start;
	{
		int compressedLen;

		compressedLen = uncompressedLen - (int)( uncompressedLen * -0.001f ) + 13;
		compressed = (byte *)trap_Hunk_AllocateTempMemoryInternal( compressedLen );
		if ( trap_CompressZLIB( compressed, &compressedLen, start, uncompressedLen ) ) {
			Com_Error( ERR_DROP, "\x15G_SaveGame: compress failed!!!\n" );
		}
		Com_Printf( "G_SaveGame: Compressed %lu bytes into %lu bytes\n", uncompressedLen, compressedLen );

		Com_sprintf( screenShotName, sizeof( screenShotName ), "save\\temp.svg" );
		if ( trap_FS_FOpenFile( screenShotName, &f, FS_WRITE ) < 0 ) {
			G_Error( "G_SaveGame: cannot open file for saving" );
		}
		trap_FS_Write( base, headerLen, f );
		trap_FS_Write( compressed, compressedLen, f );
		totalLen = headerLen + compressedLen;
	}
	trap_Hunk_FreeTempMemoryInternal( compressed );
	trap_FS_FCloseFile( f );
	trap_ShutdownSave();

	len = trap_FS_FOpenFile( screenShotName, &f, FS_READ );
	trap_FS_FCloseFile( f );
	if ( len != totalLen ) {
		G_SaveWriteError();
		return 0;
	}

	// reserve room for the screen shot
	if ( !screenShot ) {
		Com_sprintf( tempShotName, sizeof( tempShotName ), "save/temp.jpg" );
		if ( trap_FS_FOpenFile( tempShotName, &f, FS_WRITE ) < 0 ) {
			G_Error( "G_SaveGame: cannot open file for saving" );
		}
		blank = (byte *)trap_Hunk_AllocateTempMemoryInternal( 256 * 1024 );
		memset( blank, 0, 256 * 1024 );
		trap_FS_Write( blank, 256 * 1024, f );
		trap_FS_FCloseFile( f );
		trap_Hunk_FreeTempMemoryInternal( blank );

		len = trap_FS_FOpenFile( tempShotName, &f, FS_READ );
		trap_FS_FCloseFile( f );
		if ( len != 0x40000 ) {
			G_SaveWriteError();
			return 0;
		}
	}

	// an autosave and a savegame of the same name don't coexist
	if ( !Q_stricmpn( cleanName, "autosave", 8 ) && ( cleanName[8] == '/' || cleanName[8] == '\\' ) ) {
		Com_sprintf( mapnameUpper, MAX_QPATH, "save\\%s.svg", &cleanName[9] );
	} else {
		Com_sprintf( mapnameUpper, MAX_QPATH, "save\\autosave\\%s.svg", cleanName );
	}
	trap_FS_DeleteFile( mapnameUpper );

	Com_sprintf( mapnameUpper, MAX_QPATH, "save\\%s.svg", cleanName );
	trap_FS_Rename( screenShotName, mapnameUpper );
	len = trap_FS_FOpenFile( mapnameUpper, &f, FS_READ );
	trap_FS_FCloseFile( f );
	if ( len != totalLen ) {
		G_SaveWriteError();
		return 0;
	}

	if ( !screenShot ) {
		Com_sprintf( shotPath, sizeof( shotPath ), "save\\%s.jpg", cleanName );
		trap_FS_Rename( tempShotName, shotPath );
		len = trap_FS_FOpenFile( shotPath, &f, FS_READ );
		trap_FS_FCloseFile( f );
		if ( len != 0x40000 ) {
			G_SaveWriteError();
			return 0;
		}

		// the client takes the screen shot
		Com_sprintf( shotPath, sizeof( shotPath ), "save/%s.jpg", cleanName );
		trap_FS_DeleteFile( shotPath );
		Com_sprintf( tempShotName, sizeof( tempShotName ), "save/%s", cleanName );
		trap_SendServerCommand( -1, va( "saveshot %s", tempShotName ) );
	}

	if ( internal ) {
		trap_Cvar_Set( "g_internalSaveGame", mapnameUpper );
	} else {
		trap_Cvar_Set( "g_internalSaveGame", "" );
		trap_Cvar_Set( "g_lastSaveGame", mapnameUpper );
	}

	return 1;
}

/*
==============
G_DObjUpdateAllEntities
==============
*/
void G_DObjUpdateAllEntities( void ) {
	int i;
	gentity_t *ent;

	for ( i = 0, ent = g_entities; i < level.num_entities; i++, ent++ ) {
		if ( ent->inuse ) {
			G_DObjUpdate( ent );
		}
	}
}

/*
==============
G_LoadHeader

Opens the savegame and reads the uncompressed header
==============
*/
void G_LoadHeader( saveHeader_t *header, qboolean checkScripts, int checksum ) {
	int version;
	byte len;
	char mapname[256];
	char buildNumber[256];
	unsigned int scriptChecksum[3];

	trap_Cvar_VariableStringBuffer( "g_internalSaveGame", header->filename, sizeof( header->filename ) );
	if ( header->filename[0] ) {
		trap_Cvar_Set( "g_internalSaveGame", "" );
	} else {
		trap_Cvar_VariableStringBuffer( "g_lastSaveGame", header->filename, sizeof( header->filename ) );
	}

	header->fileLen = trap_FS_FOpenFile( header->filename, &header->f, FS_READ );
	if ( header->fileLen < 0 ) {
		G_Error( "G_LoadGame: savegame '%s' not found", header->filename );
	}

	trap_FS_Read( &version, sizeof( version ), header->f );
	header->fileLen -= sizeof( version );

	trap_FS_Read( &len, sizeof( len ), header->f );
	trap_FS_Read( mapname, len, header->f );
	mapname[len] = 0;

	if ( abs( version ) >= 0x106 ) {
		trap_FS_Read( &len, sizeof( len ), header->f );
		trap_FS_Read( buildNumber, len, header->f );
		buildNumber[len] = 0;
		Com_Printf( "Save game build number: %s\n", buildNumber );
	}

	if ( version != SAVE_VERSION ) {
		trap_FS_FCloseFile( header->f );
		G_Error( "G_LoadGame: savegame '%s' is wrong version (%i, should be %i)", header->filename, version, SAVE_VERSION );
	}

	// the bsp checksum
	trap_FS_Read( &version, sizeof( version ), header->f );
	header->fileLen -= sizeof( version );
	if ( version != checksum ) {
		trap_FS_FCloseFile( header->f );
		G_Error( "G_LoadGame: the bsp file has changed since the game was saved" );
	}

	trap_FS_Read( header->scriptChecksum, sizeof( header->scriptChecksum ), header->f );
	header->fileLen -= sizeof( header->scriptChecksum );

	if ( checkScripts ) {
		( (void ( * )( unsigned int *out ))Scr_GetChecksum )( scriptChecksum );
		header->scriptsChanged = ( scriptChecksum[0] == header->scriptChecksum[0] && scriptChecksum[1] == header->scriptChecksum[1]
								   && scriptChecksum[2] == header->scriptChecksum[2] ) ? qfalse : qtrue;
	} else {
		header->scriptsChanged = qfalse;
	}

	trap_FS_Read( &header->hasScriptSource, sizeof( header->hasScriptSource ), header->f );
	header->fileLen -= sizeof( header->hasScriptSource );

	if ( header->scriptsChanged && !header->hasScriptSource ) {
		trap_FS_FCloseFile( header->f );
		G_Error( "G_LoadGame: savegame '%s' was saved with different script files", header->filename );
	}
}

/*
==============
G_LoadHeader2

Reads the rest of the header from the savegame buffer and uncompresses the
savegame
==============
*/
void G_LoadHeader2( saveHeader2_t *header ) {
	qtime_t tm;
	int uncompressedLen;
	int compressedLen;
	byte *compressed;
	byte *buffer;

	compressed = NULL;

	ReadCStyleString( header->campaign, sizeof( header->campaign ) );
	trap_Cvar_Set( "ui_campaign", header->campaign );

	ReadCStyleString( header->screenShotName, sizeof( header->screenShotName ) );
	G_LoadRead( &header->levelTime, sizeof( header->levelTime ) );
	ReadCStyleString( header->description, sizeof( header->description ) );

	ReadTime( &tm );

	G_LoadRead( &uncompressedLen, sizeof( uncompressedLen ) );
	compressedLen = loadBuf.end - loadBuf.pos;
	compressed = loadBuf.pos;
	{
		int len;

		len = uncompressedLen;
		buffer = (byte *)trap_Z_MallocInternal( uncompressedLen );
		if ( trap_UnCompressZLIB( buffer, &len, compressed, compressedLen ) || len != uncompressedLen ) {
			trap_Z_FreeInternal( buffer );
			Com_Error( ERR_DROP, "\x15G_LoadGame: decompress failed!!!\n" );
		}
		Com_Printf( "G_loadGame: Uncompressed %lu bytes into %lu bytes\n", compressedLen, len );

		header->buffer = buffer;
		loadBuf.pos = buffer;
		loadBuf.end = header->buffer + len;
	}

	G_LoadRead( &header->entitiesOfs, sizeof( header->entitiesOfs ) );
	G_LoadRead( &header->scriptOfs, sizeof( header->scriptOfs ) );
}

/*
==============
G_LoadItems
==============
*/
void G_LoadItems( void ) {
	int count;
	int i;
	int index;

	G_LoadRead( &count, sizeof( count ) );
	for ( i = 0; i < count; i++ ) {
		index = ReadItemIndex();
		if ( index ) {
			RegisterItem( index, qtrue );
		}
	}
}

/*
==============
G_PreLoadGame

Reads the header and the script source before the level is spawned;
returns qfalse when the scripts are loaded from the savegame
==============
*/
qboolean G_PreLoadGame( qboolean loadingRestart, int checksum ) {
	qboolean loadSource;

	loadBuf.loading = qtrue;

	G_LoadHeader( &saveHeaders.header, loadingRestart, checksum );

	saveHeaders.header2.buffer = (byte *)trap_Z_MallocInternal( saveHeaders.header.fileLen );
	trap_FS_Read( saveHeaders.header2.buffer, saveHeaders.header.fileLen, saveHeaders.header.f );
	trap_FS_FCloseFile( saveHeaders.header.f );

	loadBuf.pos = saveHeaders.header2.buffer;
	loadBuf.end = saveHeaders.header2.buffer + saveHeaders.header.fileLen;
	saveFileBuffer = saveHeaders.header2.buffer;
	saveHeaders.header2.buffer = NULL;

	G_LoadHeader2( &saveHeaders.header2 );

	// a restart keeps the scripts unless they changed
	loadSource = saveHeaders.header.hasScriptSource && ( !loadingRestart || saveHeaders.header.scriptsChanged );
	if ( loadSource ) {
		if ( loadingRestart ) {
			G_ClearLowHunk();
		}
		( (void ( * )( void ( * )( void *, int ) ))Scr_LoadSource )( G_LoadRead );
	} else if ( saveHeaders.header.hasScriptSource ) {
		( (void ( * )( void ( * )( void *, int ) ))Scr_SkipSource )( G_LoadRead );
	}

	loadBuf.loading = qfalse;
	return !loadSource;
}

/*
==============
G_InitLoadGame

Precaches what the savegame used; returns whether the models changed
==============
*/
int G_InitLoadGame( int checksum ) {
	loadBuf.loading = qtrue;
	level.modelsChanged = qfalse;

	G_LoadItems();
	G_LoadModelPrecacheList();
	G_LoadConfigstrings( CS_EFFECTS, CS_EFFECTS_COUNT );
	G_LoadConfigstrings( CS_FX, CS_FX_COUNT );
	G_LoadConfigstrings( CS_SOUNDS, CS_SOUNDS_COUNT );
	G_LoadConfigstrings( CS_SHADERS, CS_SHADERS_COUNT );
	G_LoadConfigstrings( CS_LOCALIZED_STRINGS, CS_LOCALIZED_STRINGS_COUNT );

	loadBuf.loading = qfalse;
	return level.modelsChanged;
}

/*
==============
G_LoadGame
==============
*/
void G_LoadGame( int checksum ) {
	unsigned int scriptChecksum[3];
	int size;
	byte *buffer;
	int index;
	int i;
	gclient_t *cl;

	( (void ( * )( unsigned int *out ))Scr_GetChecksum )( scriptChecksum );
	if ( scriptChecksum[0] != saveHeaders.header.scriptChecksum[0] || scriptChecksum[1] != saveHeaders.header.scriptChecksum[1]
		 || scriptChecksum[2] != saveHeaders.header.scriptChecksum[2] ) {
		G_Error( "G_LoadGame: savegame '%s' was saved with different script files", saveHeaders.header.filename );
	}

	loadBuf.loading = qtrue;
	level.initializing = qtrue;

	if ( trap_Cvar_VariableValue( "cg_norender" ) != 0 ) {
		trap_Cvar_Set( "cg_norender", "2" );
	}

	level.time = saveHeaders.header2.levelTime;

	G_LoadRead( &level.bPlayerIgnoreRadiusDamageLatched, sizeof( level.bPlayerIgnoreRadiusDamageLatched ) );

	G_LoadRead( &size, sizeof( size ) );
	buffer = (byte *)trap_Hunk_AllocateTempMemoryInternal( size );
	G_LoadRead( buffer, size );
	trap_RestoreEffects( buffer, size );
	trap_Hunk_FreeTempMemoryInternal( buffer );

	G_LoadConfigstrings( CS_MUSIC, 1 );
	G_LoadConfigstrings( CS_OBJECTIVES, CS_OBJECTIVES_COUNT );

	G_LoadRead( g_hudelems, sizeof( g_hudelems ) );
	G_LoadRead( &level.fFogOpaqueDist, sizeof( level.fFogOpaqueDist ) );
	G_LoadRead( &level.fFogOpaqueDistSqrd, sizeof( level.fFogOpaqueDistSqrd ) );

	G_LoadConfigstrings( 9, 1 );

	G_LoadRead( &level_drawCompassFriendlies, sizeof( level_drawCompassFriendlies ) );

	G_LoadRead( &size, sizeof( size ) );
	trap_Cvar_Set( "g_gameskill", va( "%i", size ) );
	G_LoadRead( &size, sizeof( size ) );
	trap_Cvar_Set( "g_player_maxhealth", va( "%i", size ) );
	Sentient_ReadGlob();

	G_LoadRead( &size, sizeof( size ) );
	buffer = (byte *)trap_Hunk_AllocateTempMemoryInternal( size );
	G_LoadRead( buffer, size );
	trap_RestoreSounds( buffer, size );
	trap_Hunk_FreeTempMemoryInternal( buffer );

	G_LoadRead( &size, sizeof( size ) );
	buffer = (byte *)trap_Hunk_AllocateTempMemoryInternal( size );
	G_LoadRead( buffer, size );
	trap_RestoreGameMessages( buffer, size );
	trap_Hunk_FreeTempMemoryInternal( buffer );

	G_LoadRead( &size, sizeof( size ) );
	buffer = (byte *)trap_Hunk_AllocateTempMemoryInternal( size );
	G_LoadRead( buffer, size );
	trap_RestoreCgameState( buffer, size );
	trap_Hunk_FreeTempMemoryInternal( buffer );

	if ( loadBuf.pos != saveHeaders.header2.buffer + saveHeaders.header2.entitiesOfs ) {
		G_Error( "G_LoadGame: read underrun" );
	}

	// the script variables and the anim trees
	loadBuf.pos = saveHeaders.header2.buffer + saveHeaders.header2.scriptOfs;
	( (void ( * )( int, int ))Scr_LoadPre )( 1, level.time );

	for ( i = 0; i < MAX_ACTORS; i++ ) {
		trap_XAnimLoadAnimTree( (int)g_actorXAnimTrees[i] );
	}
	for ( i = 0; i < MAX_ACTOR_CORPSES; i++ ) {
		trap_XAnimLoadAnimTree( (int)g_actorCorpseInfo[i].tree );
	}

	if ( loadBuf.pos != loadBuf.end ) {
		G_Error( "G_LoadGame: read underrun" );
	}

	// the entities
	loadBuf.pos = saveHeaders.header2.buffer + saveHeaders.header2.entitiesOfs;

	ReadPathNodes();
	ReadBadPlaces();

	G_LoadRead( &level.num_entities, sizeof( level.num_entities ) );
	G_LoadRead( &index, sizeof( index ) );
	size = index;
	while ( 1 ) {
		G_LoadRead( &index, sizeof( index ) );
		if ( index < 0 ) {
			break;
		}
		if ( index >= MAX_GENTITIES ) {
			G_Error( "G_LoadGame: entitynum out of range (%i, MAX = %i)", index, MAX_GENTITIES );
		}
		ReadEntity( &g_entities[index], size );
	}

	// rebuild the free list
	level.firstFreeEnt = NULL;
	level.lastFreeEnt = NULL;
	for ( index = MAX_CLIENTS_SP; index < level.num_entities; index++ ) {
		if ( g_entities[index].inuse ) {
			continue;
		}
		if ( level.lastFreeEnt ) {
			level.lastFreeEnt->nextFree = &g_entities[index];
		} else {
			level.firstFreeEnt = &g_entities[index];
		}
		level.lastFreeEnt = &g_entities[index];
		level.lastFreeEnt->nextFree = NULL;
	}

	G_LoadRead( &index, sizeof( index ) );
	size = index;
	while ( 1 ) {
		G_LoadRead( &index, sizeof( index ) );
		if ( index < 0 ) {
			break;
		}
		if ( index > MAX_CLIENTS_SP ) {
			G_Error( "G_LoadGame: clientnum out of range" );
		}
		cl = &level.clients[index];
		if ( cl->sess.connected == CON_DISCONNECTED ) {
			G_Error( "G_LoadGame: client mis-match in savegame" );
		}
		ReadClient( cl, size );
	}

	G_LoadRead( &size, sizeof( size ) );
	for ( i = 0; i < MAX_ACTORS; i++ ) {
		ReadActor( &level.actors[i], size );
	}

	G_LoadRead( &size, sizeof( size ) );
	for ( i = 0; i < MAX_SENTIENTS; i++ ) {
		ReadSentient( &level.sentients[i], size );
	}

	G_LoadRead( &size, sizeof( size ) );
	for ( i = 0; i < MAX_VEHICLES; i++ ) {
		ReadVehicle( &level.vehicles[i], size );
	}

	G_LoadRead( &size, sizeof( size ) );
	for ( i = 0; i < MAX_TURRETS; i++ ) {
		ReadTurretInfo( &level.turrets[i], size );
	}

	for ( i = 0; i < MAX_ACTOR_CORPSES; i++ ) {
		G_LoadRead( &g_actorCorpseInfo[i].entnum, sizeof( g_actorCorpseInfo[i].entnum ) );
		if ( g_actorCorpseInfo[i].entnum != -1 ) {
			G_LoadRead( &g_actorCorpseInfo[i].proneInfo, sizeof( g_actorCorpseInfo[i].proneInfo ) );
		}
	}

	level.actorCorpseCount = 64;

	G_LoadRead( &level.pendingTriggerListSize, sizeof( level.pendingTriggerListSize ) );
	G_LoadRead( level.pendingTriggerList, level.pendingTriggerListSize * sizeof( level.pendingTriggerList[0] ) );

	trap_LoadWeaponInfo();

	for ( index = 0; index < MAX_GENTITIES; index++ ) {
		if ( g_entities[index].inuse && g_entities[index].pAnimTree ) {
			trap_XAnimLoadAnimTree( (int)g_entities[index].pAnimTree );
		}
	}

	trap_LoadViewModelAnimTrees();

	Scr_LoadShutdown();

	trap_Z_FreeInternal( saveHeaders.header2.buffer );
	if ( saveFileBuffer ) {
		trap_Z_FreeInternal( saveFileBuffer );
		saveFileBuffer = NULL;
	}

	if ( loadBuf.pos != saveHeaders.header2.buffer + saveHeaders.header2.scriptOfs ) {
		saveHeaders.header2.buffer = NULL;
		G_Error( "G_LoadGame: read underrun" );
	}
	saveHeaders.header2.buffer = NULL;
	loadBuf.pos = NULL;
	loadBuf.end = NULL;

	trap_LocateGameData( level.gentities, level.num_entities, sizeof( gentity_t ), level.clients, sizeof( gclient_t ) );

	G_DObjUpdateAllEntities();

	loadBuf.loading = qfalse;
	level.initializing = qfalse;
}

/*
==============
G_LoadErrorCleanup

Frees what a failed load left behind; returns qtrue if a load was running
==============
*/
qboolean G_LoadErrorCleanup( void ) {
	if ( saveHeaders.header2.buffer ) {
		trap_Z_FreeInternal( saveHeaders.header2.buffer );
		saveHeaders.header2.buffer = NULL;
	}
	if ( saveFileBuffer ) {
		trap_Z_FreeInternal( saveFileBuffer );
		saveFileBuffer = NULL;
	}

	if ( !loadBuf.loading ) {
		return qfalse;
	}

	loadBuf.loading = qfalse;
	loadBuf.pos = NULL;
	loadBuf.end = NULL;
	return qtrue;
}

/*
==============
PersWriteClient

The player's stats, weapons and ammo; weapons and ammo go by name
==============
*/
static void PersWriteClient( gclient_t *cl ) {
	const ignoreField_t *field;
	int count;
	int i;

	for ( field = persClientFields; field->len; field++ ) {
		trap_SaveWrite( (byte *)cl + field->ofs, field->len );
	}

	WriteWeaponIndex( cl->ps.weapon );

	for ( i = 1, count = 0; i <= BG_GetNumWeapons(); i++ ) {
		if ( Com_BitCheck( cl->ps.weapons, i ) ) {
			count++;
		}
	}
	trap_SaveWrite( &count, sizeof( count ) );
	for ( i = 1; i <= BG_GetNumWeapons(); i++ ) {
		if ( Com_BitCheck( cl->ps.weapons, i ) ) {
			WriteWeaponIndex( i );
		}
	}

	for ( i = 1, count = 0; i <= BG_GetNumWeapons(); i++ ) {
		if ( Com_BitCheck( cl->ps.weaponrechamber, i ) ) {
			count++;
		}
	}
	trap_SaveWrite( &count, sizeof( count ) );
	for ( i = 1; i <= BG_GetNumWeapons(); i++ ) {
		if ( Com_BitCheck( cl->ps.weaponrechamber, i ) ) {
			WriteWeaponIndex( i );
		}
	}

	for ( i = 0; i < sizeof( cl->ps.weaponslots ); i++ ) {
		WriteWeaponIndex( cl->ps.weaponslots[i] );
	}

	for ( i = 1; i < BG_GetNumAmmoTypes(); i++ ) {
		if ( cl->ps.ammo[i] ) {
			trap_SaveWrite( &cl->ps.ammo[i], sizeof( cl->ps.ammo[i] ) );
			WriteCStyleString( BG_GetAmmoTypeName( i ), 256 );
		}
	}
	i = 0;
	trap_SaveWrite( &i, sizeof( i ) );

	for ( i = 1; i < BG_GetNumAmmoClips(); i++ ) {
		if ( cl->ps.ammoclip[i] ) {
			trap_SaveWrite( &cl->ps.ammoclip[i], sizeof( cl->ps.ammoclip[i] ) );
			WriteCStyleString( BG_GetAmmoClipName( i ), 256 );
		}
	}
	i = 0;
	trap_SaveWrite( &i, sizeof( i ) );
}

/*
==============
PersReadClient
==============
*/
static void PersReadClient( gclient_t *cl ) {
	const ignoreField_t *field;
	char name[256];
	int count;
	int value;
	int weapon;
	int index;
	int i;

	for ( field = persClientFields; field->len; field++ ) {
		G_LoadRead( (byte *)cl + field->ofs, field->len );
	}

	cl->ps.weapon = ReadWeaponIndex();

	cl->ps.weapons[0] = 0;
	cl->ps.weapons[1] = 0;
	G_LoadRead( &count, sizeof( count ) );
	for ( i = 0; i < count; i++ ) {
		weapon = ReadWeaponIndex();
		Com_BitSet( cl->ps.weapons, weapon );
		RegisterItem( weapon, qtrue );
	}

	cl->ps.weaponrechamber[0] = 0;
	cl->ps.weaponrechamber[1] = 0;
	G_LoadRead( &count, sizeof( count ) );
	for ( i = 0; i < count; i++ ) {
		weapon = ReadWeaponIndex();
		Com_BitSet( cl->ps.weaponrechamber, weapon );
		RegisterItem( weapon, qtrue );
	}

	for ( i = 0; i < 8; i++ ) {
		cl->ps.weaponslots[i] = ReadWeaponIndex();
	}

	for ( i = 0; i < BG_GetNumAmmoTypes(); i++ ) {
		cl->ps.ammo[i] = 0;
	}
	while ( 1 ) {
		G_LoadRead( &value, sizeof( value ) );
		if ( !value ) {
			break;
		}
		ReadCStyleString( name, sizeof( name ) );
		index = BG_GetAmmoTypeForName( name );
		if ( index ) {
			cl->ps.ammo[index] = value;
		}
	}

	for ( i = 0; i < BG_GetNumAmmoClips(); i++ ) {
		cl->ps.ammoclip[i] = 0;
	}
	while ( 1 ) {
		G_LoadRead( &value, sizeof( value ) );
		if ( !value ) {
			break;
		}
		ReadCStyleString( name, sizeof( name ) );
		index = BG_GetAmmoClipForName( name );
		if ( index ) {
			cl->ps.ammoclip[index] = value;
		}
	}
}

static void PersWriteEntity( gentity_t *ent ) {
	const ignoreField_t *field;

	for ( field = persEntityFields; field->len; field++ ) {
		trap_SaveWrite( (byte *)ent + field->ofs, field->len );
	}
}

static void PersReadEntity( gentity_t *ent ) {
	const ignoreField_t *field;

	for ( field = persEntityFields; field->len; field++ ) {
		G_LoadRead( (byte *)ent + field->ofs, field->len );
	}
}

/*
==============
G_SavePersistent

Write what the player carries into the next level to save\current.psw,
by way of save\temp.psw so a full disk can't leave half a file behind.
persid ties the file to this run of the game.
==============
*/
void G_SavePersistent( const char *mapname ) {
	byte *base;
	int persid;
	int size;
	char name[64];
	fileHandle_t f;

	trap_InitSave();
	base = (byte *)trap_SaveWrite( NULL, 0 );

	trap_SaveWrite( mapname, 64 );

	persid = trap_Milliseconds() + ( rand() & 0xffff );
	trap_SaveWrite( &persid, sizeof( persid ) );
	trap_Cvar_Set( "persid", va( "%i", persid ) );

	PersWriteEntity( g_entities );
	PersWriteClient( level.clients );

	size = (byte *)trap_SaveWrite( NULL, 0 ) - base;

	Com_sprintf( name, sizeof( name ), "save\\temp.psw" );
	if ( trap_FS_FOpenFile( name, &f, FS_WRITE ) < 0 ) {
		G_Error( "G_SavePersistent: cannot open '%s' for saving", name );
	}
	trap_FS_Write( base, size, f );
	trap_FS_FCloseFile( f );
	trap_ShutdownSave();

	// only replace the old file once all of the new one made it to disk
	Com_sprintf( name, sizeof( name ), "save\\temp.psw" );
	if ( trap_FS_FOpenFile( name, &f, FS_READ ) != size ) {
		trap_FS_FCloseFile( f );
		G_Error_Localized( "GAME_SAVE_INSUFFICIENT_FREE_DISK" );
		return;
	}
	trap_FS_FCloseFile( f );

	trap_FS_Rename( "save\\temp.psw", "save\\current.psw" );

	Com_sprintf( name, sizeof( name ), "save\\current.psw" );
	if ( trap_FS_FOpenFile( name, &f, FS_READ ) < size ) {
		trap_FS_FCloseFile( f );
		G_Error_Localized( "GAME_SAVE_INSUFFICIENT_FREE_DISK" );
	} else {
		trap_FS_FCloseFile( f );
	}
}

/*
==============
G_LoadPersistent

Pick up what G_SavePersistent wrote, if it was for this map and this run
==============
*/
void G_LoadPersistent( void ) {
	fileHandle_t f;
	vmCvar_t mapname;
	char savedMapname[64];
	byte *buffer;
	int persid;
	int len;

	len = trap_FS_FOpenFile( "save\\current.psw", &f, FS_READ );
	if ( len < 0 ) {
		return;
	}

	trap_FS_Read( savedMapname, 64, f );
	trap_Cvar_Register( &mapname, "mapname", "", CVAR_SERVERINFO | CVAR_ROM );
	if ( Q_strcasecmp( mapname.string, savedMapname ) ) {
		trap_FS_FCloseFile( f );
		return;
	}

	trap_FS_Read( &persid, sizeof( persid ), f );
	len -= 64 + sizeof( persid );
	if ( persid != trap_Cvar_VariableIntegerValue( "persid" ) ) {
		trap_FS_FCloseFile( f );
	} else {
		buffer = (byte *)trap_Hunk_AllocateTempMemoryInternal( len );
		loadBuf.pos = buffer;
		loadBuf.end = buffer + len;
		trap_FS_Read( buffer, len, f );
		trap_FS_FCloseFile( f );

		PersReadEntity( g_entities );
		PersReadClient( level.clients );

		trap_Hunk_FreeTempMemoryInternal( buffer );

		if ( loadBuf.pos != loadBuf.end ) {
			G_Error( "G_LoadPersistent: read underrun" );
		}
		loadBuf.pos = NULL;
		loadBuf.end = NULL;

		trap_Cvar_Set( "persid", "0" );
	}
}
