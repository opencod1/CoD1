// sv_game.c -- interface to the game dll

#include "server.h"

#include <string.h>
#include <stdlib.h>
#include <math.h>

#include "../xanim/xanim_local.h"
#include "../script/scr_local.h"
#include "../universal/com_sndalias.h"
#include "../EffectsCore/Fxexport.h"
#include "../client/cl_refapi.h"

#define SV_XANIM_POOL_SERVER    1

#define LUMP_GAME_SAVE          31      // the bsp lump the game stores its saved state in

// the client and sound systems the game reaches through the server
int CL_SaveMessages( void *buffer, int size );
int CL_RestoreMessages( void *buffer, int size );
int CL_SaveCgameState( void *buffer, int size );
int CL_RestoreCgameState( void *buffer, int size );
int CL_GetKeyBinding( const char *command, const char **keyName, const char **binding );
void CL_SetUsercmdButtonsWeapons( int buttons, int wbuttons, int weapon );
void CL_SaveViewModelAnimTrees( void );
void CL_LoadViewModelAnimTrees( void );
void CL_SaveWeaponInfo( void );
void CL_LoadWeaponInfo( void );
void CL_SaveCEntity( int entnum );
void CL_LoadCEntity( int entnum );
void Com_TransferDObjs( void );
int CM_LoadLump( int lump, void **data );
void CM_FreeLump( void );
void MSS_RestoreEventually( int size, int *data );
int Hunk_HideTempMemory( void );
int Hunk_ShowTempMemory( int lowUsed );
unsigned int compress2( int source, int dest, int sourceLen, int *destLen, unsigned int level );
int uncompress( unsigned char *dest, unsigned long *destLen, const unsigned char *source, unsigned long sourceLen );

int sv_saveHunkLow = -1;            // hunk_low.permanent while a save is being written
int bSV_AllowedAllocSkel;           // the game may allocate skeletons in temp memory


int SV_NumForGentity( sharedEntity_t *ent ) {
	int num;

	num = ( (byte *)ent - (byte *)sv.gentities ) / sv.gentitySize;

	return num;
}

sharedEntity_t *SV_GentityNum( int num ) {
	sharedEntity_t *ent;

	ent = (sharedEntity_t *)( (byte *)sv.gentities + sv.gentitySize * ( num ) );

	return ent;
}

playerState_t *SV_GameClientNum( int num ) {
	playerState_t   *ps;

	ps = (playerState_t *)( (byte *)sv.gameClients + sv.gameClientSize * ( num ) );

	return ps;
}

svEntity_t  *SV_SvEntityForGentity( sharedEntity_t *gEnt ) {
	if ( !gEnt || gEnt->s.number < 0 || gEnt->s.number >= MAX_GENTITIES ) {
		Com_Error( ERR_DROP, "\x15SV_SvEntityForGentity: bad gEnt" );
	}
	return &sv.svEntities[ gEnt->s.number ];
}

sharedEntity_t *SV_GEntityForSvEntity( svEntity_t *svEnt ) {
	int num;

	num = svEnt - sv.svEntities;
	return SV_GentityNum( num );
}

/*
===============
SV_GameSendServerCommand

Sends a command string to a client
===============
*/
void SV_GameSendServerCommand( int clientNum, const char *text ) {
	if ( clientNum == -1 ) {
		SV_SendServerCommand( NULL, "%s", text );
	} else {
		if ( clientNum < 0 || clientNum >= MAX_CLIENTS_SP ) {
			return;
		}
		SV_SendServerCommand( svs.clients + clientNum, "%s", text );
	}
}

/*
=================
SV_SetBrushModel

sets mins and maxs for inline bmodels
=================
*/
void SV_SetBrushModel( sharedEntity_t *ent ) {
	clipHandle_t h;
	vec3_t mins, maxs;

	h = CM_InlineModel( ent->s.index );
	CM_ModelBounds( h, mins, maxs );
	VectorCopy( mins, ent->r.mins );
	VectorCopy( maxs, ent->r.maxs );
	ent->r.bmodel = qtrue;

	ent->r.contents = -1;       // we don't know exactly what is in the brushes

	SV_LinkEntity( ent );       // FIXME: remove
}

/*
=================
SV_inPVS

Also checks portalareas so that doors block sight
=================
*/
qboolean SV_inPVS( const vec3_t p1, const vec3_t p2 ) {
	int leafnum;
	int cluster;
	int area1, area2;
	byte    *mask;

	leafnum = CM_PointLeafnum( p1 );
	cluster = CM_LeafCluster( leafnum );
	area1 = CM_LeafArea( leafnum );
	mask = CM_ClusterPVS( cluster );

	leafnum = CM_PointLeafnum( p2 );
	cluster = CM_LeafCluster( leafnum );
	area2 = CM_LeafArea( leafnum );
	if ( mask && ( !( mask[cluster >> 3] & ( 1 << ( cluster & 7 ) ) ) ) ) {
		return qfalse;
	}
	if ( !CM_AreasConnected( area1, area2 ) ) {
		return qfalse;      // a door blocks sight
	}
	return qtrue;
}

/*
=================
SV_inSnapshot

Whether an entity would be in a snapshot taken from the origin
=================
*/
qboolean SV_inSnapshot( const vec3_t origin, int entityNum ) {
	sharedEntity_t   *ent;
	svEntity_t     *svEnt;
	int svFlags;
	int leafnum;
	int cluster;
	int area;
	int numClusters;
	int lastCluster;
	int i;
	int testCluster;
	byte        *mask;

	ent = SV_GentityNum( entityNum );

	// never send entities that aren't linked in
	if ( !ent->r.linked ) {
		return qfalse;
	}

	svFlags = ent->r.svFlags;
	if ( svFlags & SVF_NOCLIENT ) {
		return qfalse;
	}

	// broadcast entities are always sent
	if ( svFlags & SVF_BROADCAST ) {
		return qtrue;
	}
	if ( ent->r.eventTime ) {
		return qtrue;
	}

	svEnt = SV_SvEntityForGentity( ent );

	numClusters = svEnt->numClusters;
	if ( !numClusters ) {
		return qtrue;
	}

	leafnum = CM_PointLeafnum( origin );
	area = CM_LeafArea( leafnum );
	cluster = CM_LeafCluster( leafnum );
	mask = CM_ClusterPVS( cluster );

	// ignore if not touching a PV leaf
	// check area
	if ( !CM_AreasConnected( area, svEnt->areanum ) ) {
		// doors can legally straddle two areas, so
		// we may need to check another one
		if ( !CM_AreasConnected( area, svEnt->areanum2 ) ) {
			return qfalse;      // blocked by a door
		}
	}

	testCluster = 0;
	for ( i = 0 ; i < numClusters ; i++ ) {
		testCluster = svEnt->clusternums[i];
		if ( mask[testCluster >> 3] & ( 1 << ( testCluster & 7 ) ) ) {
			break;
		}
	}

	// if we haven't found it to be visible,
	// check overflow clusters that coudln't be stored
	if ( i == numClusters ) {
		lastCluster = svEnt->lastCluster;
		if ( lastCluster ) {
			for ( ; testCluster <= lastCluster ; testCluster++ ) {
				if ( mask[testCluster >> 3] & ( 1 << ( testCluster & 7 ) ) ) {
					break;
				}
			}
			if ( testCluster == lastCluster ) {
				return qfalse;  // not visible
			}
		} else {
			return qfalse;
		}
	}

	return qtrue;
}

/*
=================
SV_inPVSIgnorePortals

Does NOT check portalareas
=================
*/
qboolean SV_inPVSIgnorePortals( const vec3_t p1, const vec3_t p2 ) {
	int leafnum;
	int cluster;
	byte    *mask;

	leafnum = CM_PointLeafnum( p1 );
	cluster = CM_LeafCluster( leafnum );
	mask = CM_ClusterPVS( cluster );

	leafnum = CM_PointLeafnum( p2 );
	cluster = CM_LeafCluster( leafnum );

	if ( mask && ( !( mask[cluster >> 3] & ( 1 << ( cluster & 7 ) ) ) ) ) {
		return qfalse;
	}

	return qtrue;
}

/*
========================
SV_AdjustAreaPortalState
========================
*/
void SV_AdjustAreaPortalState( sharedEntity_t *ent, qboolean open ) {
	svEntity_t  *svEnt;

	svEnt = SV_SvEntityForGentity( ent );
	if ( svEnt->areanum2 == -1 ) {
		return;
	}
	CM_AdjustAreaPortalState( svEnt->areanum, svEnt->areanum2, open );
}

/*
==================
SV_EntityContact
==================
*/
qboolean SV_EntityContact( const vec3_t mins, const vec3_t maxs, const sharedEntity_t *gEnt, int capsule ) {
	clipHandle_t ch;
	trace_t trace;

	// check for exact collision
	ch = SV_ClipHandleForEntity( (sharedEntity_t *)gEnt );

	trace.fraction = 1.0f;
	CM_TransformedBoxTrace( &trace, vec3_origin, vec3_origin, mins, maxs,
							ch, -1, gEnt->r.currentOrigin, gEnt->r.currentAngles, capsule );

	return trace.startsolid;
}

/*
===============
SV_GetServerinfo
===============
*/
void SV_GetServerinfo( char *buffer, int bufferSize ) {
	if ( bufferSize < 1 ) {
		Com_Error( ERR_DROP, "\x15SV_GetServerinfo: bufferSize == %i", bufferSize );
	}
	Q_strncpyz( buffer, Cvar_InfoString( CVAR_SERVERINFO ), bufferSize );
}

void *SV_Hunk_AllocInternal( int size ) {
	if ( sv.state != SS_LOADING ) {
		Com_Error( ERR_DROP, "\x15trap_Hunk_Alloc can only be called in "
							 "G_InitGame and the first few frames of G_RunFrame\n" );
	}
	return Hunk_AllocInternal( size );
}

void *SV_Hunk_AllocLowInternal( int size ) {
	if ( sv.state != SS_LOADING ) {
		Com_Error( ERR_DROP, "\x15trap_Hunk_AllocLow can only be called in "
							 "G_InitGame and the first few frames of G_RunFrame\n" );
	}
	return Hunk_AllocLowInternal( size );
}

void *SV_Hunk_AllocAlignInternal( int size, int align ) {
	if ( sv.state != SS_LOADING ) {
		Com_Error( ERR_DROP, "\x15trap_Hunk_AllocAlign can only be called in "
							 "G_InitGame and the first few frames of G_RunFrame\n" );
	}
	return Hunk_AllocAlignInternal( size, align );
}

void *SV_Hunk_AllocLowAlignInternal( int size, int align ) {
	if ( sv.state != SS_LOADING ) {
		Com_Error( ERR_DROP, "\x15trap_Hunk_AllocLowAlign can only be called in "
							 "G_InitGame and the first few frames of G_RunFrame\n" );
	}
	return Hunk_AllocLowAlignInternal( size, align );
}

void *SV_Hunk_AllocateTempMemoryInternal( int size ) {
	return Hunk_AllocateTempMemoryInternal( size );
}

void SV_Hunk_FreeTempMemoryInternal( void *buf ) {
	Hunk_FreeTempMemory( buf );
}

/*
===============
SV_LocateGameData
===============
*/
void SV_LocateGameData( sharedEntity_t *gEnts, int numGEntities, int sizeofGEntity_t,
						playerState_t *clients, int sizeofGameClient ) {
	sv.gentities = gEnts;
	sv.gentitySize = sizeofGEntity_t;
	sv.num_entities = numGEntities;

	sv.gameClients = clients;
	sv.gameClientSize = sizeofGameClient;
}

/*
===============
SV_LocateGamePersistentData

The game hands over its persistent data block; the copy kept over a map restart is
given back in it.
===============
*/
void SV_LocateGamePersistentData( void *data, int size ) {
	if ( sv.persistentData ) {
		memcpy( data, sv.persistentData, size );
		Z_FreeInternal( sv.persistentData );
	}
	sv.persistentData = data;
	sv.persistentDataSize = size;
}

/*
===============
SV_GetUsercmd
===============
*/
void SV_GetUsercmd( int clientNum, usercmd_t *cmd ) {
	if ( clientNum < 0 || clientNum >= MAX_CLIENTS_SP ) {
		Com_Error( ERR_DROP, "\x15SV_GetUsercmd: bad clientNum:%i", clientNum );
	}
	*cmd = svs.clients[clientNum].lastUsercmd;
}

void SV_SetUsercmdButtonsWeapons( int buttons, int wbuttons, int weapon ) {
	if ( !com_cl_running->integer ) {
		return;
	}
	CL_SetUsercmdButtonsWeapons( buttons, wbuttons, weapon );
}

static int  FloatAsInt( float f ) {
	int temp;

	*(float *)&temp = f;

	return temp;
}

/*
===============
SV_InitSave

The game's save is written to temp memory, kept above the permanent mark.
===============
*/
void SV_InitSave( void ) {
	sv_saveHunkLow = Hunk_HideTempMemory();
	TempMemoryReset();
}

void SV_ShutdownSave( void ) {
	Hunk_ClearTempMemory();
	Hunk_ShowTempMemory( sv_saveHunkLow );
	sv_saveHunkLow = -1;
}

void *SV_SaveWrite( const void *data, int len ) {
	return memcpy( TempMalloc( len ), data, len );
}

void *SV_XModelGet( const char *name ) {
	if ( _strnicmp( name, "xmodel", 6 )
		 || ( name[6] != '/' && name[6] != '\\' ) ) {
		Com_Error( ERR_DROP, "\x15" "bad model name '%s'", name );
	}

	return (void *)XModelPrecache( name + 7, 0, Hunk_AllocXModelPrecache, 0 );
}

void SV_DObjDumpInfo( int gentNum ) {
	DObj  *obj;

	if ( !com_developer->integer ) {
		return;
	}

	obj = Com_GetServerDObj( gentNum );
	if ( !obj ) {
		Com_Printf( "no model.\n" );
	} else {
		DObjDumpInfo( obj );
	}
}

qboolean SV_DObjCreateSkelForBone( int entityNum, int boneIndex ) {
	DObj    *obj;
	DSkel *storage;
	int size;

	obj = Com_GetServerDObj( entityNum );

	if ( DObjSkelExists( obj, com_skelTimeStamp ) ) {
		return DObjSkelIsBoneUpToDate( obj, boneIndex );
	}

	size = DObjGetAllocSkelSize( obj );
	storage = (DSkel *)Hunk_AllocateTempMemoryInternal( size );
	DObjCreateSkel( storage, obj );

	return qfalse;
}

static qboolean SV_DObjCreateSkelForBones( int entityNum, const int *partBits ) {
	DObj    *obj;
	DSkel *storage;
	int size;

	obj = Com_GetServerDObj( entityNum );

	if ( DObjSkelExists( obj, com_skelTimeStamp ) ) {
		return DObjSkelAreBonesUpToDate( obj, partBits );
	}

	size = DObjGetAllocSkelSize( obj );
	storage = (DSkel *)Hunk_AllocateTempMemoryInternal( size );
	DObjCreateSkel( storage, obj );

	return qfalse;
}

int SV_DObjUpdateServerTime( int entityNum, int stopOnNotetrack, float serverTime ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	if ( !obj ) {
		return 0;
	}
	return DObjUpdateServerInfo( obj, serverTime, stopOnNotetrack );
}

void SV_DObjInitServerTime( int entityNum, float serverTime ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	if ( !obj ) {
		return;
	}

	DObjInitServerTime( obj, serverTime );
}

void SV_DObjGetHierarchyBits( int entityNum, int boneIndex, unsigned int *partBits ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	DObjGetHierarchyBits( boneIndex, obj, partBits );
}

void SV_DObjCalcAnim( int entityNum, unsigned int *partBits ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	DObjCalcAnim( obj, partBits );
}

void SV_DObjCalcSkel( int entityNum, const unsigned int *partBits ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	DObjCalcSkel( partBits, obj );
}

static int SV_DObjNumBones( int entityNum ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	return DObjNumBones( obj );
}

static int SV_DObjGetBoneIndex( int entityNum, const char *partName ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	if ( !obj ) {
		return -1;
	}

	return DObjGetBoneIndex( partName, obj );
}

static void *SV_DObjGetMatrixArray( int entityNum ) {
	DObj  *obj = Com_GetServerDObj( entityNum );

	return DObjGetMatrixArray( obj, 0 );
}

void SV_DObjDisplayAnim( int entityNum ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	if ( !obj ) {
		return;
	}

	DObjDisplayAnim( obj );
}

static void *SV_DObjGetRotTransArray( int entityNum ) {
	DObj  *obj = Com_GetServerDObj( entityNum );

	return DObjGetRotTransArray( obj );
}

qboolean SV_DObjSetRotTransIndex( int entityNum, int boneIndex, const int *partBits ) {
	return DObjSetRotTransIndex( Com_GetServerDObj( entityNum ),
								  (const unsigned char *)partBits, boneIndex );
}

qboolean SV_DObjSetControlRotTransIndex( int entityNum, int boneIndex,
										 const int *partBits ) {
	return DObjSetControlRotTransIndex( Com_GetServerDObj( entityNum ),
										 (const unsigned char *)partBits, boneIndex );
}

void SV_DObjGetBounds( int entityNum, vec3_t mins, vec3_t maxs ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	DObjGetBounds( obj, mins, maxs );
}

static int SV_DObjGetTree( int entityNum ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	return (int)DObjGetTree( obj );
}

void SV_ResetEntityParsePoint( void ) {
	sv.entityParsePoint = CM_EntityString();
}

void SV_SetDataForFile( const char *dir, const char *name, const char *ext, void *data ) {
	fileData_t *fileData;

	fileData = FS_GetDataForFile( dir, name, ext );
	if ( fileData ) {
		fileData->data = data;
	}
}

void *SV_GetDataForFile( const char *dir, const char *name, const char *ext ) {
	fileData_t *fileData;

	fileData = FS_GetDataForFile( dir, name, ext );
	if ( !fileData ) {
		return NULL;
	}
	return fileData->data;
}

/*
===============
SV_FX_Save

The client systems save into temp memory after the game's own data.
===============
*/
int SV_FX_Save( void ) {
	unsigned char *buffer;
	int size;

	buffer = TempMalloc( 0 );
	size = FX_Save( buffer, Hunk_MemoryRemaining() );
	TempMalloc( size );
	return size;
}

int SV_MSS_Save( void ) {
	byte *buffer;
	int size;
	int remaining;

	buffer = TempMalloc( 0 );
	remaining = Hunk_MemoryRemaining();
	size = MSS_Save( remaining, buffer );
	TempMalloc( size );
	return size;
}

int SV_SaveGameMessages( void ) {
	byte *buffer;
	int size;

	buffer = TempMalloc( 0 );
	size = CL_SaveMessages( buffer, Hunk_MemoryRemaining() );
	TempMalloc( size );
	return size;
}

int SV_SaveCgameState( void ) {
	byte *buffer;
	int size;

	buffer = TempMalloc( 0 );
	size = CL_SaveCgameState( buffer, Hunk_MemoryRemaining() );
	TempMalloc( size );
	return size;
}

#define VMF( x )    ( (float *)args )[x]

/*
====================
SV_GameSystemCalls

The module is making a system call
====================
*/
int SV_GameSystemCalls( int *args ) {
	switch ( args[0] ) {
	case G_PRINT:
		Com_Printf( "%s", (const char *)args[1] );
		return 0;
	case G_ERROR:
		Com_Error( ERR_DROP, "\x15%s", (const char *)args[1] );
	case G_ERROR_LOCALIZED:
		Com_Error( ERR_DROP, "%s", (const char *)args[1] );
	case G_END_GAME:
		Com_Error( ERR_AUTOUPDATE, "endgame" );
	case G_MILLISECONDS:
		return Sys_Milliseconds();
	case G_CVAR_REGISTER:
		Cvar_Register( (vmCvar_t *)args[1], (const char *)args[2], (const char *)args[3], args[4] );
		return 0;
	case G_CVAR_UPDATE:
		Cvar_Update( (vmCvar_t *)args[1] );
		return 0;
	case G_CVAR_SET:
		Cvar_Set( (const char *)args[1], (const char *)args[2] );
		return 0;
	case G_CVAR_VM_SET:
		Cvar_VMSet( (vmCvar_t *)args[1], (const char *)args[2] );
		return 0;
	case G_CVAR_VARIABLE_INTEGER_VALUE:
		return Cvar_VariableIntegerValue( (const char *)args[1] );
	case G_CVAR_VARIABLE_VALUE:
		*(float *)args[2] = Cvar_VariableValue( (const char *)args[1] );
		return 0;
	case G_CVAR_VARIABLE_STRING_BUFFER:
		Cvar_VariableStringBuffer( (const char *)args[1], (char *)args[2], args[3] );
		return 0;
	case G_ARGC:
		return Cmd_Argc();
	case G_ARGV:
		Cmd_ArgvBuffer( args[1], (char *)args[2], args[3] );
		return 0;
	case G_HUNK_ALLOC_INTERNAL:
		return (int)SV_Hunk_AllocInternal( args[1] );
	case G_HUNK_ALLOC_LOW_INTERNAL:
		return (int)SV_Hunk_AllocLowInternal( args[1] );
	case G_HUNK_ALLOC_ALIGN_INTERNAL:
		return (int)SV_Hunk_AllocAlignInternal( args[1], args[2] );
	case G_HUNK_ALLOC_LOW_ALIGN_INTERNAL:
		return (int)SV_Hunk_AllocLowAlignInternal( args[1], args[2] );
	case G_HUNK_ALLOCATE_TEMP_MEMORY_INTERNAL:
		return (int)SV_Hunk_AllocateTempMemoryInternal( args[1] );
	case G_HUNK_FREE_TEMP_MEMORY_INTERNAL:
		SV_Hunk_FreeTempMemoryInternal( (void *)args[1] );
		return 0;
	case G_HUNK_CLEAR_TO_MARK_LOW:
		Hunk_ClearToMarkLow();
		return 0;
	case G_FS_FOPEN_FILE:
		return FS_FOpenFileByMode( (const char *)args[1], (fileHandle_t *)args[2], (fsMode_t)args[3] );
	case G_FS_READ:
		FS_Read( (void *)args[1], args[2], args[3] );
		return 0;
	case G_FS_WRITE:
		return FS_Write( (const void *)args[1], args[2], args[3] );
	case G_INIT_SAVE:
		SV_InitSave();
		return 0;
	case G_SHUTDOWN_SAVE:
		SV_ShutdownSave();
		return 0;
	case G_SAVE_WRITE:
		return (int)SV_SaveWrite( (const void *)args[1], args[2] );
	case G_GET_BUILD_NUMBER:
		return (int)getBuildNumber();
	case G_SAVE_EFFECTS:
		return SV_FX_Save();
	case G_RESTORE_EFFECTS:
		return FX_Restore( (unsigned char *)args[1], args[2] );
	case G_SAVE_SOUNDS:
		return SV_MSS_Save();
	case G_RESTORE_SOUNDS:
		MSS_RestoreEventually( args[2], (int *)args[1] );
		return 0;
	case G_SAVE_GAME_MESSAGES:
		return SV_SaveGameMessages();
	case G_RESTORE_GAME_MESSAGES:
		return CL_RestoreMessages( (void *)args[1], args[2] );
	case G_SAVE_CGAME_STATE:
		return SV_SaveCgameState();
	case G_RESTORE_CGAME_STATE:
		return CL_RestoreCgameState( (void *)args[1], args[2] );
	case G_FS_RENAME:
		FS_Rename( (const char *)args[1], (const char *)args[2] );
		return 0;
	case G_FS_FCLOSE_FILE:
		FS_FCloseFile( args[1] );
		return 0;
	case G_FS_COPY_FILES:
		FS_Copyfiles( (const char *)args[1], (const char *)args[2] );
		return 0;
	case G_FS_DELETE_FILE:
		FS_Delete( (const char *)args[1] );
		return 0;
	case G_FS_GETFILELIST:
		return FS_GetFileList( (const char *)args[1], (const char *)args[2], (char *)args[3], args[4] );
	case G_SEND_CONSOLE_COMMAND:
		Cbuf_ExecuteText( args[1], (const char *)args[2] );
		return 0;
	case G_LOCATE_GAME_DATA:
		SV_LocateGameData( (sharedEntity_t *)args[1], args[2], args[3], (playerState_t *)args[4], args[5] );
		return 0;
	case G_LOCATE_GAME_PERSISTENT_DATA:
		SV_LocateGamePersistentData( (void *)args[1], args[2] );
		return 0;
	case G_SEND_SERVER_COMMAND:
		SV_GameSendServerCommand( args[1], (const char *)args[2] );
		return 0;
	case G_LINKENTITY:
		SV_LinkEntity( (sharedEntity_t *)args[1] );
		return 0;
	case G_UNLINKENTITY:
		SV_UnlinkEntity( (sharedEntity_t *)args[1] );
		return 0;
	case G_ENTITIES_IN_BOX:
		return CM_AreaEntities( (const float *)args[1], (const float *)args[2], (int *)args[3], args[4], args[5] );
	case G_ENTITY_CONTACT:
		return SV_EntityContact( (const float *)args[1], (const float *)args[2], (const sharedEntity_t *)args[3], qfalse );
	case G_ENTITY_CONTACT_CAPSULE:
		return SV_EntityContact( (const float *)args[1], (const float *)args[2], (const sharedEntity_t *)args[3], qtrue );
	case G_TRACE:
		SV_Trace( (trace_t *)args[1], (const float *)args[2], (const float *)args[3], (const float *)args[4], (const float *)args[5], args[6], args[7], qfalse, qfalse, NULL, qfalse );
		return 0;
	case G_TRACE_CAPSULE:
		SV_Trace( (trace_t *)args[1], (const float *)args[2], (const float *)args[3], (const float *)args[4], (const float *)args[5], args[6], args[7], qtrue, qfalse, NULL, qfalse );
		return 0;
	case G_SIGHT_TRACE:
		SV_SightTrace( (int *)args[1], (const float *)args[2], (const float *)args[3], (const float *)args[4], (const float *)args[5], args[6], args[7], args[8], qfalse );
		return 0;
	case G_SIGHT_TRACE_CAPSULE:
		SV_SightTrace( (int *)args[1], (const float *)args[2], (const float *)args[3], (const float *)args[4], (const float *)args[5], args[6], args[7], args[8], qtrue );
		return 0;
	case G_SIGHT_TRACE_TO_ENTITY:
		return SV_SightTraceToEntity( (const float *)args[1], (const float *)args[2], (const float *)args[3], (const float *)args[4], args[5], args[6], qtrue );
	case G_CM_BOX_TRACE:
		CM_BoxTrace( (trace_t *)args[1], (const float *)args[2], (const float *)args[3], (const float *)args[4], (const float *)args[5], args[6], args[7], qfalse );
		return 0;
	case G_CM_CAPSULE_TRACE:
		CM_BoxTrace( (trace_t *)args[1], (const float *)args[2], (const float *)args[3], (const float *)args[4], (const float *)args[5], args[6], args[7], qtrue );
		return 0;
	case G_CM_BOX_SIGHT_TRACE:
		return CM_BoxSightTrace( 0, (const float *)args[1], (const float *)args[2], (const float *)args[3], (const float *)args[4], args[5], args[6], qfalse );
	case G_CM_CAPSULE_SIGHT_TRACE:
		return CM_BoxSightTrace( 0, (const float *)args[1], (const float *)args[2], (const float *)args[3], (const float *)args[4], args[5], args[6], qtrue );
	case G_LOCATIONAL_TRACE:
		SV_Trace( (trace_t *)args[1], (const float *)args[2], NULL, NULL, (const float *)args[3], args[4], args[5], qfalse, qtrue, (const byte *)args[6], qtrue );
		return 0;
	case G_POINT_CONTENTS:
		return SV_PointContents( (const float *)args[1], args[2], args[3] );
	case G_SET_BRUSH_MODEL:
		SV_SetBrushModel( (sharedEntity_t *)args[1] );
		return 0;
	case G_IN_PVS:
		return SV_inPVS( (const float *)args[1], (const float *)args[2] );
	case G_IN_PVS_IGNORE_PORTALS:
		return SV_inPVSIgnorePortals( (const float *)args[1], (const float *)args[2] );
	case G_IN_SNAPSHOT:
		return SV_inSnapshot( (const float *)args[1], args[2] );
	case G_SET_CONFIGSTRING:
		SV_SetConfigstring( args[1], (const char *)args[2] );
		return 0;
	case G_GET_CONFIGSTRING:
		SV_GetConfigstring( args[1], (char *)args[2], args[3] );
		return 0;
	case G_GET_CONFIGSTRING_CONST:
		return (int)SV_GetConfigstringConst( args[1] );
	case G_GET_SERVERINFO:
		SV_GetServerinfo( (char *)args[1], args[2] );
		return 0;
	case G_ADJUST_AREA_PORTAL_STATE:
		SV_AdjustAreaPortalState( (sharedEntity_t *)args[1], args[2] );
		return 0;
	case G_AREAS_CONNECTED:
		return CM_AreasConnected( args[1], args[2] );
	case G_GET_USERCMD:
		SV_GetUsercmd( args[1], (usercmd_t *)args[2] );
		return 0;
	case G_SET_NEXT_USERCMD_BUTTONS_AND_WEAPONS:
		SV_SetUsercmdButtonsWeapons( args[1], args[2], args[3] );
		return 0;
	case G_GET_ENTITY_TOKEN:
	{
		const char  *s;

		s = Com_Parse( &sv.entityParsePoint );
		Q_strncpyz( (char *)args[1], s, args[2] );
		if ( !sv.entityParsePoint && !s[0] ) {
			return qfalse;
		} else {
			return qtrue;
		}
	}
	case G_REAL_TIME:
		return Com_RealTime( (qtime_t *)args[1] );
	case G_SNAPVECTOR:
		Sys_SnapVector( (float *)args[1] );
		return 0;
	case G_SOUND_ALIAS_STRING:
	{
		snd_alias_t *alias = Com_FindSoundAlias( (const char *)args[1], SND_LOCALE_LOCALIZED );

		if ( !alias ) {
			return 0;
		}
		return (int)alias->name;
	}
	case G_PICK_SOUND_ALIAS:
		return (int)Com_PickSoundAlias( (const char *)args[1], SND_LOCALE_LOCALIZED );
	case G_SOUND_ALIAS_INDEX:
		return Com_SoundAliasIndex( (const snd_alias_t *)args[1], SND_LOCALE_LOCALIZED );
	case G_SURFACE_TYPE_FROM_NAME:
		return Com_SurfaceTypeFromName( (const char *)args[1] );
	case G_SURFACE_TYPE_TO_NAME:
		return (int)Com_SurfaceTypeToName( args[1] );

	case G_MEMSET:
		memset( (void *)args[1], args[2], args[3] );
		return 0;
	case G_MEMCPY:
		memcpy( (void *)args[1], (const void *)args[2], args[3] );
		return 0;
	case G_STRNCPY:
		return (int)strncpy( (char *)args[1], (const char *)args[2], args[3] );
	case G_SIN:
		return FloatAsInt( (float)sin( VMF( 1 ) ) );
	case G_COS:
		return FloatAsInt( (float)cos( VMF( 1 ) ) );
	case G_ATAN2:
		return FloatAsInt( (float)atan2( VMF( 1 ), VMF( 2 ) ) );
	case G_SQRT:
		return FloatAsInt( (float)sqrt( VMF( 1 ) ) );
	case G_MATRIXMULTIPLY:
		MatrixMultiply( (float (*)[3])args[1], (float (*)[3])args[2], (float (*)[3])args[3] );
		return 0;
	case G_ANGLEVECTORS:
		AngleVectors( (const float *)args[1], (float *)args[2], (float *)args[3], (float *)args[4] );
		return 0;
	case G_PERPENDICULARVECTOR:
		PerpendicularVector( (float *)args[1], (const float *)args[2] );
		return 0;
	case G_FLOOR:
		return FloatAsInt( (float)floor( VMF( 1 ) ) );
	case G_CEIL:
		return FloatAsInt( (float)ceil( VMF( 1 ) ) );

	case G_ADD_DEBUG_STRING:
		CL_AddDebugString( (const float *)args[1], (const float *)args[2], VMF( 3 ), (const char *)args[4], 1 );
		return 0;
	case G_ADD_DEBUG_LINE:
		CL_AddDebugLine( (const float *)args[1], (const float *)args[2], (const float *)args[3], args[4], args[5], 1 );
		return 0;
	case G_Z_MALLOC_INTERNAL:
		return (int)Z_MallocInternal( args[1] );
	case G_Z_FREE_INTERNAL:
		Z_FreeInternal( (void *)args[1] );
		return 0;
	case G_SAVE_PATH_LUMP:
		CM_SaveLump( LUMP_GAME_SAVE, (const void *)args[1], args[2], (unsigned int *)&sv.checksumFeed );
		return 0;
	case G_READ_PATHS:
		return CM_LoadLump( LUMP_GAME_SAVE, (void **)args[1] );
	case G_FREE_PATHS:
		CM_FreeLump();
		return 0;

	case G_XANIM_CREATE_TREE:
		return (int)Com_XAnimCreateTree( (void *)args[1] );
	case G_XANIM_CREATE_SMALL_TREE:
		return (int)Com_XAnimCreateSmallTree( (void *)args[1] );
	case G_XANIM_FREE_SMALL_TREE:
		Com_XAnimFreeSmallTree( (void *)args[1] );
		return 0;
	case G_XMODEL_GET:
		return (int)SV_XModelGet( (const char *)args[1] );
	case G_DOBJ_CREATE:
		Com_ServerDObjCreate( (void *)args[1], (unsigned short)args[2], (void *)args[3], args[4], (unsigned short)args[5] );
		return 0;
	case G_DOBJ_EXISTS:
		return Com_GetServerDObj( args[1] ) != NULL;
	case G_SAFE_DOBJ_FREE:
		Com_SafeServerDObjFree( args[1], args[2] );
		return 0;
	case G_XANIM_GET_ANIMS:
		return (int)XAnimGetAnims( (XAnimTree *)args[1] );
	case G_XANIM_CLEAR_TREE_GOAL_WEIGHTS:
		XAnimClearTreeGoalWeights( args[2], (XAnimTree *)args[1], VMF( 3 ) );
		return 0;
	case G_XANIM_CLEAR_GOAL_WEIGHT:
		XAnimClearGoalWeight( (XAnimTree *)args[1], args[2], VMF( 3 ) );
		return 0;
	case G_XANIM_CLEAR_TREE_GOAL_WEIGHTS_STRICT:
		XAnimClearTreeGoalWeightsStrict( (XAnimTree *)args[1], args[2], VMF( 3 ) );
		return 0;
	case G_XANIM_SET_COMPLETE_GOAL_WEIGHT_KNOB:
		XAnimSetCompleteGoalWeightKnob( (XAnimTree *)args[1], args[2], VMF( 3 ), VMF( 4 ), VMF( 5 ), (short)args[6], 0, args[7] );
		return 0;
	case G_XANIM_SET_COMPLETE_GOAL_WEIGHT_KNOB_ALL:
		return XAnimSetCompleteGoalWeightKnobAll( args[2], (XAnimTree *)args[1], args[3], VMF( 4 ), VMF( 5 ), VMF( 6 ), (short)args[7], 0, args[8] );
	case G_XANIM_SET_ANIM_RATE:
		XAnimSetAnimRate( (XAnimTree *)args[1], args[2], VMF( 3 ) );
		return 0;
	case G_XANIM_SET_TIME:
		XAnimSetTime( (XAnimTree *)args[1], args[2], VMF( 3 ) );
		return 0;
	case G_XANIM_SET_GOAL_WEIGHT_KNOB:
		XAnimSetGoalWeightKnob( (XAnimTree *)args[1], args[2], VMF( 3 ), VMF( 4 ), VMF( 5 ), (short)args[6], 0, args[7] );
		return 0;
	case G_XANIM_CLEAR_TREE:
		XAnimClearTree( (XAnimTree *)args[1] );
		return 0;
	case G_XANIM_HAS_TIME:
		return XAnimHasTime( Scr_GetAnims( args[1] ), args[2] );
	case G_XANIM_IS_PRIMITIVE:
		return XAnimIsPrimitive( Scr_GetAnims( args[1] ), args[2] );
	case G_XANIM_GET_LENGTH_SECONDS:
		return FloatAsInt( XAnimGetLength( Scr_GetAnims( args[1] ), args[2] ) );
	case G_XANIM_SET_COMPLETE_GOAL_WEIGHT:
		XAnimSetCompleteGoalWeight( (XAnimTree *)args[1], args[2], VMF( 3 ), VMF( 4 ), VMF( 5 ), (short)args[6], 0, args[7] );
		return 0;
	case G_XANIM_SET_GOAL_WEIGHT:
		XAnimSetGoalWeight( 0, (short)args[6], (XAnimTree *)args[1], args[2], VMF( 3 ), VMF( 4 ), VMF( 5 ), args[7] );
		return 0;
	case G_XANIM_CALC_ABS_DELTA:
		XAnimCalcAbsDelta( (XAnimTree *)args[1], args[2], (float *)args[3], (float *)args[4] );
		return 0;
	case G_XANIM_CALC_DELTA:
		XAnimCalcDelta( (XAnimTree *)args[1], args[2], (float *)args[3], (float *)args[4], args[5] );
		return 0;
	case G_XANIM_GET_REL_DELTA:
		XAnimGetRelDelta( Scr_GetAnims( args[1] ), args[2], (float *)args[4], (float *)args[3], VMF( 5 ), VMF( 6 ) );
		return 0;
	case G_XANIM_GET_ABS_DELTA:
		XAnimGetAbsDelta( Scr_GetAnims( args[1] ), args[2], (float *)args[4], (float *)args[3], VMF( 5 ) );
		return 0;
	case G_XANIM_IS_LOOPED:
		return XAnimIsLooped( Scr_GetAnims( args[1] ), args[2] );
	case G_XANIM_NOTETRACK_EXISTS:
		return XAnimNotetrackExists( Scr_GetAnims( args[1] ), args[2], (unsigned short)args[3] );
	case G_XANIM_GET_TIME:
		return FloatAsInt( XAnimGetTime( (XAnimTree *)args[1], args[2] ) );
	case G_XANIM_GET_WEIGHT:
		return FloatAsInt( XAnimGetWeight( (XAnimTree *)args[1], args[2] ) );
	case G_DOBJ_DUMP_INFO:
		SV_DObjDumpInfo( args[1] );
		return 0;
	case G_DOBJ_CREATE_SKEL_FOR_BONE:
		return SV_DObjCreateSkelForBone( args[1], args[2] );
	case G_DOBJ_CREATE_SKEL_FOR_BONES:
		return SV_DObjCreateSkelForBones( args[1], (const int *)args[2] );
	case G_DOBJ_UPDATE_SERVER_TIME:
		return SV_DObjUpdateServerTime( args[1], args[3], VMF( 2 ) );
	case G_DOBJ_INIT_SERVER_TIME:
		SV_DObjInitServerTime( args[1], VMF( 2 ) );
		return 0;
	case G_DOBJ_GET_HIERARCHY_BITS:
		SV_DObjGetHierarchyBits( args[1], args[2], (unsigned int *)args[3] );
		return 0;
	case G_DOBJ_CALC_ANIM:
		SV_DObjCalcAnim( args[1], (unsigned int *)args[2] );
		return 0;
	case G_DOBJ_CALC_SKEL:
		SV_DObjCalcSkel( args[1], (const unsigned int *)args[2] );
		return 0;
	case G_XANIM_LOAD_ANIM_TREE:
		XAnimLoadAnimTree( (XAnimTree *)args[1] );
		return 0;
	case G_XANIM_SAVE_ANIM_TREE:
		XAnimSaveAnimTree( (XAnimTree *)args[1] );
		return 0;
	case G_XANIM_CLONE_ANIM_TREE:
		XAnimCloneAnimTree( (const XAnimTree *)args[1], (XAnimTree *)args[2] );
		return 0;
	case G_DOBJ_NUM_BONES:
		return SV_DObjNumBones( args[1] );
	case G_DOBJ_GET_BONE_INDEX:
		return SV_DObjGetBoneIndex( args[1], (const char *)args[2] );
	case G_DOBJ_GET_MATRIX_ARRAY:
		return (int)SV_DObjGetMatrixArray( args[1] );
	case G_DOBJ_DISPLAY_ANIM:
		SV_DObjDisplayAnim( args[1] );
		return 0;
	case G_XANIM_HAS_FINISHED:
		return XAnimHasFinished( (XAnimTree *)args[1], args[2] );
	case G_XANIM_GET_NUM_CHILDREN:
		return XAnimGetNumChildren( Scr_GetAnims( args[1] ), args[2] );
	case G_XANIM_GET_CHILD_AT:
		return XAnimGetChildAt( Scr_GetAnims( args[1] ), args[2], args[3] );
	case G_XMODEL_NUM_BONES:
		return XModelNumBones( (const XModel *)args[1] );
	case G_XMODEL_GET_BONE_NAMES:
		return (int)XModelBoneNames( (const XModel *)args[1] );
	case G_DOBJ_GET_ROT_TRANS_ARRAY:
		return (int)SV_DObjGetRotTransArray( args[1] );
	case G_DOBJ_SET_ROT_TRANS_INDEX:
		return SV_DObjSetRotTransIndex( args[1], args[3], (const int *)args[2] );
	case G_DOBJ_SET_CONTROL_ROT_TRANS_INDEX:
		return SV_DObjSetControlRotTransIndex( args[1], args[3], (const int *)args[2] );
	case G_DOBJ_GET_BOUNDS:
		SV_DObjGetBounds( args[1], (float *)args[2], (float *)args[3] );
		return 0;
	case G_XANIM_GET_ANIM_NAME:
		return (int)XAnimGetAnimName( Scr_GetAnims( args[1] ), args[2] );
	case G_DOBJ_GET_TREE:
		return SV_DObjGetTree( args[1] );
	case G_XANIM_GET_ANIM_TREE_SIZE:
		return XAnimGetAnimTreeSize( (const XAnim *)args[1] );
	case G_TRANSFER_DOBJS:
		Com_TransferDObjs();
		return 0;
	case G_GET_WEAPON_INFO_MEMORY:
		return (int)Com_GetWeaponInfoMemory( args[1], (int *)args[2], 1 );
	case G_FREE_WEAPON_INFO_MEMORY:
		Com_FreeWeaponInfoMemory( 1, args[1] );
		return 0;
	case G_RESET_ENTITY_PARSE_POINT:
		SV_ResetEntityParsePoint();
		return 0;
	case G_SET_DATA_FOR_FILE:
		SV_SetDataForFile( (const char *)args[1], (const char *)args[2], (const char *)args[3], (void *)args[4] );
		return 0;
	case G_GET_DATA_FOR_FILE:
		return (int)SV_GetDataForFile( (const char *)args[1], (const char *)args[2], (const char *)args[3] );
	case G_GET_KEY_BINDING:
		return CL_GetKeyBinding( (const char *)args[1], (const char **)args[2], (const char **)args[3] );
	case G_IGNORE_PRECACHE_ERRORS:
		re.SetIgnorePrecacheErrors( qtrue );
		return 0;
	case G_SAVE_VIEWMODEL_ANIM_TREES:
		CL_SaveViewModelAnimTrees();
		return 0;
	case G_LOAD_VIEWMODEL_ANIM_TREES:
		CL_LoadViewModelAnimTrees();
		return 0;
	case G_SAVE_WEAPON_INFO:
		CL_SaveWeaponInfo();
		return 0;
	case G_LOAD_WEAPON_INFO:
		CL_LoadWeaponInfo();
		return 0;
	case G_SAVE_CENTITY:
		CL_SaveCEntity( args[1] );
		return 0;
	case G_LOAD_CENTITY:
		CL_LoadCEntity( args[1] );
		return 0;
	case G_COMPRESS_ZLIB:
		return compress2( args[3], args[1], args[4], (int *)args[2], 1 );
	case G_UNCOMPRESS_ZLIB:
		return uncompress( (unsigned char *)args[1], (unsigned long *)args[2], (const unsigned char *)args[3], args[4] );

	default:
		Com_Error( ERR_DROP, "\x15" "Bad game system trap: %i", args[0] );
		return -1;
	}
}

/*
===============
SV_ShutdownGameProgs

Called every time a map changes
===============
*/
void SV_ShutdownGameProgs( void ) {
	if ( !vm ) {
		return;
	}
	XAnimSetUser( SV_XANIM_POOL_SERVER );
	VM_Call( vm, GAME_SHUTDOWN, qfalse );
	VM_Free( vm );
	vm = NULL;

	Com_UnloadSoundAliases( SND_LOCALE_LOCALIZED );
}

/*
==================
SV_InitGameVM

Called for both a full init and a restart
==================
*/
int SV_InitGameVM( qboolean restart, qboolean loadgame ) {
	int i;
	int result;

	// start the entity parsing at the beginning
	sv.entityParsePoint = CM_EntityString();

	Scr_NearHook( (void *)VM_Call( vm, GAME_SCRIPT_FAR_HOOK, Scr_NearHook( NULL ) ) );

	// use the current msec count for a random seed
	// init for this gamestate
	Sys_LoadingKeepAlive();
	result = VM_Call( vm, GAME_INIT, Com_Milliseconds(), restart, loadgame, sv.checksumFeed );
	Sys_LoadingKeepAlive();

	// clear all gentity pointers that might still be set from
	// a previous level
	for ( i = 0 ; i < MAX_CLIENTS_SP ; i++ ) {
		svs.clients[i].gentity = NULL;
	}

	return result;
}

/*
===================
SV_RestartGameProgs

Called on a map_restart, but not on a normal map change
===================
*/
int SV_RestartGameProgs( qboolean loadgame ) {
	void *data;

	// the game's persistent data survives the restart in a copy
	data = Z_MallocInternal( sv.persistentDataSize );
	memcpy( data, sv.persistentData, sv.persistentDataSize );
	sv.persistentData = data;

	VM_Call( vm, GAME_SHUTDOWN, loadgame );
	return SV_InitGameVM( qtrue, loadgame );
}

/*
===============
SV_InitGameProgs

Called on a normal map change, not on a map_restart
===============
*/
void SV_InitGameProgs( qboolean loadgame ) {
	// load the dll
	vm = VM_Create( "game", SV_GameSystemCalls );
	if ( !vm ) {
		Com_Error( ERR_FATAL, "\x15VM_Create on game failed" );
	}

	sv.persistentDataSize = 0;
	sv.persistentData = NULL;
	Hunk_SetMarkLow();

	SV_InitGameVM( qfalse, loadgame );
}

/*
====================
SV_GameCommand

See if the current console command is claimed by the game
====================
*/
qboolean SV_GameCommand( void ) {
	if ( sv.state != SS_GAME ) {
		return qfalse;
	}

	XAnimSetUser( SV_XANIM_POOL_SERVER );
	return VM_Call( vm, GAME_CONSOLE_COMMAND );
}

/*
====================
SV_CheckLoadLevel

The game finishes loading a level, from a savegame when loadgame is set
====================
*/
void SV_CheckLoadLevel( qboolean loadgame ) {
	if ( !++com_skelTimeStamp ) {
		com_skelTimeStamp = 1;
	}
	bSV_AllowedAllocSkel = 1;
	VM_Call( vm, GAME_LOAD_LEVEL, loadgame, sv.checksumFeed );
	bSV_AllowedAllocSkel = 0;
	Hunk_ClearTempMemory();

	sv_gameTime = VM_Call( vm, GAME_GET_TIME );
	sv.timeResidual = FRAMETIME - 1;
}

void SV_SetCheckSum( int checksum ) {
	sv.checksumFeed = checksum;
}
