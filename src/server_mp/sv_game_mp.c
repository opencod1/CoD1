#include "server.h"

#include <string.h>
#include <stdlib.h>
#include <math.h>
#include <float.h>

#include "../xanim/xanim_local.h"
#include "../script/scr_local.h"

#define SVF_VISIBILITY_BYPASS       0x00000018

#include "../universal/com_sndalias.h"


#define SV_XANIM_POOL_SERVER    1


extern qboolean SV_GetArchivedClientInfo( int clientNum, int *pArchiveTime, playerState_t *ps,
										  clientState_t *cs );


int SV_NumForGentity( sharedEntity_t *gent ) {
	return (int)( ( (byte *)gent - (byte *)sv.gentities ) / sv.gentitySize );
}

sharedEntity_t *SV_GentityNum( int num ) {
	return (sharedEntity_t *)( (byte *)sv.gentities + sv.gentitySize * num );
}

playerState_t *SV_GameClientNum( int clientNum ) {
	return (playerState_t *)( (byte *)sv.gameClients
							  + sv.gameClientSize * clientNum );
}

svEntity_t *SV_SvEntityForGentity( sharedEntity_t *gent ) {
	if ( !gent || gent->s.number < 0 || gent->s.number >= MAX_GENTITIES ) {
		Com_Error( ERR_DROP, "\x15SV_SvEntityForGentity: bad gEnt" );
	}
	return &sv.svEntities[gent->s.number];
}

sharedEntity_t *SV_GEntityForSvEntity( svEntity_t *svEnt ) {
	return SV_GentityNum( (int)( svEnt - sv.svEntities ) );
}

void SV_GameSendServerCommand( int clientNum, int reliable, const char *command ) {
	if ( clientNum == -1 ) {
		SV_SendServerCommand( NULL, reliable, "%s", command );
		return;
	}

	if ( clientNum < 0 || clientNum >= sv_maxclients->integer ) {
		return;
	}

	SV_SendServerCommand( &svs.clients[clientNum], reliable, "%s", command );
}

void SV_GameDropClient( int clientNum, const char *reason ) {
	if ( clientNum < 0 || clientNum >= sv_maxclients->integer ) {
		return;
	}
	SV_DropClient( &svs.clients[clientNum], reason );
}

void SV_SetBrushModel( sharedEntity_t *gent ) {
	clipHandle_t h;
	vec3_t mins, maxs;

	h = CM_InlineModel( gent->s.index );
	CM_ModelBounds( h, mins, maxs );
	VectorCopy( mins, gent->r.mins );
	VectorCopy( maxs, gent->r.maxs );

	gent->r.bmodel = 1;
	gent->r.contents = -1;

	SV_LinkEntity( gent );
}

qboolean SV_inPVS( const vec3_t p1, const vec3_t p2 ) {
	int leafnum;
	int cluster;
	int area1;
	int area2;
	byte    *mask;

	leafnum = CM_PointLeafnum( p1 );
	cluster = CM_LeafCluster( leafnum );
	area1 = CM_LeafArea( leafnum );
	mask = CM_ClusterPVS( cluster );

	leafnum = CM_PointLeafnum( p2 );
	cluster = CM_LeafCluster( leafnum );
	area2 = CM_LeafArea( leafnum );

	if ( mask && !( mask[cluster >> 3] & ( 1 << ( cluster & 7 ) ) ) ) {
		return qfalse;
	}
	if ( !CM_AreasConnected( area1, area2 ) ) {
		return qfalse;
	}
	return qtrue;
}

qboolean SV_inSnapshot( const vec3_t origin, int entityNum ) {
	sharedEntity_t   *gent;
	svEntity_t     *svEnt;
	int svFlags;
	int leafnum;
	int cluster;
	int area;
	int lastCluster;
	int i;
	int testCluster;
	byte        *mask;
	float fogOpaqueDistSqrd;

	gent = SV_GentityNum( entityNum );

	if ( !gent->r.linked ) {
		return qfalse;
	}

	svFlags = gent->r.svFlags;
	if ( svFlags & SVF_NOCLIENT ) {
		return qfalse;
	}
	if ( ( svFlags & SVF_VISIBILITY_BYPASS ) || gent->r.broadcastTime ) {
		return qtrue;
	}

	svEnt = SV_SvEntityForGentity( gent );

	leafnum = CM_PointLeafnum( origin );
	area = CM_LeafArea( leafnum );

	if ( !CM_AreasConnected( area, svEnt->areanum )
		 && !CM_AreasConnected( area, svEnt->areanum2 ) ) {
		return qfalse;
	}

	if ( !svEnt->numClusters ) {
		return qfalse;
	}

	cluster = CM_LeafCluster( leafnum );
	mask = CM_ClusterPVS( cluster );

	testCluster = 0;
	for ( i = 0 ; i < svEnt->numClusters ; i++ ) {
		testCluster = svEnt->clusternums[i];
		if ( mask[testCluster >> 3] & ( 1 << ( testCluster & 7 ) ) ) {
			break;
		}
	}

	if ( i == svEnt->numClusters ) {
		lastCluster = svEnt->lastCluster;
		if ( !lastCluster ) {
			return qfalse;
		}
		for ( ; testCluster <= lastCluster ; testCluster++ ) {
			if ( mask[testCluster >> 3] & ( 1 << ( testCluster & 7 ) ) ) {
				break;
			}
		}
		if ( testCluster == lastCluster ) {
			return qfalse;
		}
	}

	// entities beyond the fog are not seen
	*(int *)&fogOpaqueDistSqrd = VM_Call( vm, GAME_GET_FOG_OPAQUE_DISTSQRD );
	if ( fogOpaqueDistSqrd == FLT_MAX ) {
		return qtrue;
	}
	return !BoxDistSqrdExceeds( gent->r.absmin, gent->r.absmax, origin, fogOpaqueDistSqrd );
}

qboolean SV_inPVSIgnorePortals( const vec3_t p1, const vec3_t p2 ) {
	int leafnum;
	int cluster;
	byte    *mask;

	leafnum = CM_PointLeafnum( p1 );
	cluster = CM_LeafCluster( leafnum );
	mask = CM_ClusterPVS( cluster );

	leafnum = CM_PointLeafnum( p2 );
	cluster = CM_LeafCluster( leafnum );

	if ( mask && !( mask[cluster >> 3] & ( 1 << ( cluster & 7 ) ) ) ) {
		return qfalse;
	}
	return qtrue;
}

void SV_AdjustAreaPortalState( sharedEntity_t *gent, qboolean open ) {
	svEntity_t *svEnt;

	svEnt = SV_SvEntityForGentity( gent );

	if ( svEnt->areanum2 == -1 ) {
		return;
	}

	CM_AdjustAreaPortalState( svEnt->areanum,
							  svEnt->areanum2, open );
}

qboolean SV_EntityContact( sharedEntity_t *gent, const vec3_t mins, const vec3_t maxs, int capsule ) {
	clipHandle_t ch;
	trace_t trace;

	ch = SV_ClipHandleForEntity( gent );

	trace.fraction = 1.0f;
	CM_TransformedBoxTrace( &trace, vec3_origin, vec3_origin, mins, maxs,
							ch, -1, gent->r.currentOrigin,
							gent->r.currentAngles, capsule );

	return trace.startsolid;
}

void SV_GetServerinfo( char *buffer, int bufferSize ) {
	if ( bufferSize < 1 ) {
		Com_Error( ERR_DROP, "\x15SV_GetServerinfo: bufferSize == %i", bufferSize );
	}
	Q_strncpyz( buffer, Cvar_InfoString( CVAR_SERVERINFO | CVAR_SERVERINFO_NOUPDATE ), bufferSize );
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

void SV_LocateGameData( sharedEntity_t *gEnts, int numGEntities, int sizeofGEntity,
						playerState_t *clients, int sizeofGameClient ) {
	sv.gentities = gEnts;
	sv.gentitySize = sizeofGEntity;
	sv.num_entities = numGEntities;
	sv.gameClients = clients;
	sv.gameClientSize = sizeofGameClient;
}

void SV_GetUsercmd( int clientNum, usercmd_t *cmd ) {
	if ( clientNum < 0 || clientNum >= sv_maxclients->integer ) {
		Com_Error( ERR_DROP, "\x15SV_GetUsercmd: bad clientNum:%i", clientNum );
	}
	*cmd = svs.clients[clientNum].lastUsercmd;
}

static int FloatAsInt( float f ) {
	int temp;

	*(float *)&temp = f;

	return temp;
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

/* returns qtrue if the bone is already in this frame's skeleton */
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

/* the same for a set of bones */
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

static void *SV_DObjGetRotTransArray( int entityNum ) {
	DObj  *obj = Com_GetServerDObj( entityNum );

	return DObjGetRotTransArray( obj );
}

void SV_DObjDisplayAnim( int entityNum ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	if ( !obj ) {
		return;
	}

	DObjDisplayAnim( obj );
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

/*
=================
SV_DObjGetTree
=================
*/
static int SV_DObjGetTree( int entityNum ) {
	DObj  *obj;

	obj = Com_GetServerDObj( entityNum );
	return (int)DObjGetTree( obj );
}

/*
=========================
LocalMatrixTransformVector43
=========================
*/
void LocalMatrixTransformVector43( const vec3_t in, const float m[], vec3_t out ) {
	out[0] = m[8] * in[2] + m[4] * in[1] + in[0] * m[0] + m[12];
	out[1] = m[1] * in[0] + m[9] * in[2] + m[5] * in[1] + m[13];
	out[2] = m[2] * in[0] + m[10] * in[2] + m[6] * in[1] + m[14];
}

/* the 12 edges of a box: two corners each, picking the mins or the maxs
   value of every axis */
static int sv_dobjBoundsEdges[72] = {
	0,0,0,  1,0,0,
	0,0,0,  0,1,0,
	1,1,0,  1,0,0,
	1,1,0,  0,1,0,
	0,0,1,  1,0,1,
	0,0,1,  0,1,1,
	1,1,1,  1,0,1,
	1,1,1,  0,1,1,
	0,0,0,  0,0,1,
	1,0,0,  1,0,1,
	0,1,0,  0,1,1,
	1,1,0,  1,1,1
};

/*
==========================
SV_XModelDebugBoxes

Draws the collision box of every part of the entity's DObj
==========================
*/
extern void *_alloca( unsigned int size );


void SV_XModelDebugBoxes( int entityNum ) {
	DObj      *obj;
	sharedEntity_t   *ent;
	XBoneInfo **table;
	const float *mats;
	const float *bounds;
	const int   *edge = sv_dobjBoundsEdges;
	vec4_t      color;
	vec3_t      axis[3];
	vec3_t      corner, pt;
	vec3_t      start, end;
	int         numModels;
	int         i, n, p, e;

	obj = Com_GetServerDObj( entityNum );
	table = (XBoneInfo **)_alloca( DObjNumBones( obj ) * sizeof( *table ) );
	DObjGetBoneInfo( table, obj );
	mats = (const float *)&obj->skel->mat[obj->matOffset[0]];

	color[0] = 1.0f;
	color[1] = 1.0f;
	color[2] = 1.0f;
	color[3] = 0.0f;

	ent = SV_GentityNum( entityNum );
	AnglesToAxis( ent->r.currentAngles, axis );

	i = 0;
	numModels = obj->numModels;
	for ( i = 0 ; i < numModels ; i++ ) {
		if ( DObjIgnoreCollision( obj, i ) ) {
			continue;
		}

		n = obj->models[i]->info->parts->data->hierarchy->names->count;
		for ( p = 0 ; p < n ; p++, mats += 16, table++ ) {
			bounds = (const float *)*table;
			edge = sv_dobjBoundsEdges;

			for ( e = 0 ; e < 12 ; e++ ) {
				corner[0] = bounds[edge[0] * 3 + 0];
				corner[1] = bounds[edge[1] * 3 + 1];
				corner[2] = bounds[edge[2] * 3 + 2];
				LocalMatrixTransformVector43( corner, mats, pt );
				MatrixTransformVector( pt, axis[0], start );
				VectorAdd( start, ent->r.currentOrigin, start );
				edge += 3;

				corner[0] = bounds[edge[0] * 3 + 0];
				corner[1] = bounds[edge[1] * 3 + 1];
				corner[2] = bounds[edge[2] * 3 + 2];
				LocalMatrixTransformVector43( corner, mats, pt );
				MatrixTransformVector( pt, axis[0], end );
				VectorAdd( end, ent->r.currentOrigin, end );

				edge += 3;

				CL_AddDebugLine( start, end, color, 0, 0, 1 );
			}
		}
	}
}

qboolean SV_MapExists( const char *name ) {
	const char *filename;

	filename = va( "maps/mp/%s.bsp", SV_GetMapBaseName( name ) );
	return FS_ReadFile( filename, NULL ) >= 0;
}

void SV_ResetEntityParsePoint( void ) {
	sv.entityParsePoint = CM_EntityString();
}

#define VMF( x )    ( (float *)args )[x]

int SV_GameSystemCalls( int *args ) {
	switch ( args[0] ) {

	case G_PRINT:
		Com_Printf( "%s", (const char *)args[1] );
		return 0;

	case G_ERROR:
		Com_Error( ERR_DROP, "\x15%s", (const char *)args[1] );
		/* Com_Error does not return */

	case G_ERROR_LOCALIZED:
		Com_Error( ERR_DROP, "%s", (const char *)args[1] );

	case G_MILLISECONDS:
		return Sys_Milliseconds();

	case G_CVAR_REGISTER:
		Cvar_Register( (vmCvar_t *)args[1], (const char *)args[2],
					   (const char *)args[3], args[4] );
		return 0;

	case G_CVAR_UPDATE:
		Cvar_Update( (vmCvar_t *)args[1] );
		return 0;

	case G_CVAR_SET:
		Cvar_Set( (const char *)args[1], (const char *)args[2] );
		return 0;

	case G_CVAR_VARIABLE_INTEGER_VALUE:
		return Cvar_VariableIntegerValue( (const char *)args[1] );

	case G_CVAR_VARIABLE_VALUE:
		*(float *)args[2] = Cvar_VariableValue( (const char *)args[1] );
		return 0;

	case G_CVAR_VARIABLE_STRING_BUFFER:
		Cvar_VariableStringBuffer( (const char *)args[1], (char *)args[2],
								   args[3] );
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

	case G_FS_FOPEN_FILE:
		return FS_FOpenFileByMode( (const char *)args[1],
								   (fileHandle_t *)args[2], (fsMode_t)args[3] );

	case G_FS_READ:
		FS_Read( (void *)args[1], args[2], args[3] );
		return 0;

	case G_FS_WRITE:
		return FS_Write( (const void *)args[1], args[2], args[3] );

	case G_FS_RENAME:
		FS_Rename( (const char *)args[1], (const char *)args[2] );
		return 0;

	case G_FS_FCLOSE_FILE:
		FS_FCloseFile( args[1] );
		return 0;

	case G_FS_GETFILELIST:
		return FS_GetFileList( (const char *)args[1], (const char *)args[2],
							   (char *)args[3], args[4] );

	case G_MAP_EXISTS:
		return SV_MapExists( (const char *)args[1] );

	case G_SEND_CONSOLE_COMMAND:
		Cbuf_ExecuteText( args[1], (const char *)args[2] );
		return 0;

	case G_LOCATE_GAME_DATA:
		SV_LocateGameData( (sharedEntity_t *)args[1], args[2], args[3],
						   (playerState_t *)args[4], args[5] );
		return 0;

	case G_GET_GUID:
		if ( args[1] < 0 || args[1] >= sv_maxclients->integer ) {
			return 0;
		}
		return svs.clients[args[1]].guid;

	case G_DROP_CLIENT:
		SV_GameDropClient( args[1], (const char *)args[2] );
		return 0;

	case G_SEND_SERVER_COMMAND:
		SV_GameSendServerCommand( args[1], args[2], (const char *)args[3] );
		return 0;

	case G_LINKENTITY:
		SV_LinkEntity( (sharedEntity_t *)args[1] );
		return 0;

	case G_UNLINKENTITY:
		SV_UnlinkEntity( (sharedEntity_t *)args[1] );
		return 0;

	case G_ENTITIES_IN_BOX:
		return CM_AreaEntities( (const float *)args[1], (const float *)args[2],
								(int *)args[3], args[4], args[5] );

	case G_ENTITY_CONTACT:
		return SV_EntityContact( (sharedEntity_t *)args[3], (const float *)args[1],
								 (const float *)args[2], 0 );

	case G_ENTITY_CONTACT_CAPSULE:
		return SV_EntityContact( (sharedEntity_t *)args[3], (const float *)args[1],
								 (const float *)args[2], 1 );

	case G_TRACE:
		SV_Trace( (trace_t *)args[1], (const float *)args[2],
				  (const float *)args[3], (const float *)args[4],
				  (const float *)args[5], args[6], args[7], 0, 0, NULL, 0 );
		return 0;

	case G_TRACE_CAPSULE:
		SV_Trace( (trace_t *)args[1], (const float *)args[2],
				  (const float *)args[3], (const float *)args[4],
				  (const float *)args[5], args[6], args[7], 1, 0, NULL, 0 );
		return 0;

	case G_SIGHT_TRACE:
		SV_SightTrace( (int *)args[1], (const float *)args[2],
					   (const float *)args[3], (const float *)args[4],
					   (const float *)args[5], args[6], args[7], args[8], 0 );
		return 0;

	case G_SIGHT_TRACE_CAPSULE:
		SV_SightTrace( (int *)args[1], (const float *)args[2],
					   (const float *)args[3], (const float *)args[4],
					   (const float *)args[5], args[6], args[7], args[8], 1 );
		return 0;

	case G_SIGHT_TRACE_TO_ENTITY:
		return SV_SightTraceToEntity( (const float *)args[1],
									  (const float *)args[2],
									  (const float *)args[3],
									  (const float *)args[4],
									  args[5], args[6], 1 );

	case G_CM_BOX_TRACE:
		CM_BoxTrace( (trace_t *)args[1], (const float *)args[2],
					 (const float *)args[3], (const float *)args[4],
					 (const float *)args[5], args[6], args[7], 0 );
		return 0;

	case G_CM_CAPSULE_TRACE:
		CM_BoxTrace( (trace_t *)args[1], (const float *)args[2],
					 (const float *)args[3], (const float *)args[4],
					 (const float *)args[5], args[6], args[7], 1 );
		return 0;

	case G_CM_BOX_SIGHT_TRACE:
		return CM_BoxSightTrace( 0, (const float *)args[1],
								 (const float *)args[2],
								 (const float *)args[3],
								 (const float *)args[4], args[5], args[6], 0 );

	case G_CM_CAPSULE_SIGHT_TRACE:
		return CM_BoxSightTrace( 0, (const float *)args[1],
								 (const float *)args[2],
								 (const float *)args[3],
								 (const float *)args[4], args[5], args[6], 1 );

	case G_LOCATIONAL_TRACE:
		SV_Trace( (trace_t *)args[1], (const float *)args[2],
				  NULL, NULL, (const float *)args[3], args[4], args[5],
				  0, 1, (const byte *)args[6], 1 );
		return 0;

	case G_POINT_CONTENTS:
		return SV_PointContents( (const float *)args[1], args[2], args[3] );

	case G_SET_BRUSH_MODEL:
		SV_SetBrushModel( (sharedEntity_t *)args[1] );
		return 0;

	case G_IN_PVS:
		return SV_inPVS( (const float *)args[1], (const float *)args[2] );

	case G_IN_PVS_IGNORE_PORTALS:
		return SV_inPVSIgnorePortals( (const float *)args[1],
									  (const float *)args[2] );

	case G_IN_SNAPSHOT:
		return SV_inSnapshot( (const float *)args[1], args[2] );

	case G_SET_CONFIGSTRING:
		SV_SetConfigstring( args[1], (const char *)args[2] );
		return 0;

	case G_GET_CONFIGSTRING:
		SV_GetConfigstring( args[1], (char *)args[2], args[3] );
		return 0;

	case G_GET_CONFIGSTRING_CONST:
		return (int)SV_GetConfigstringConstPtr( args[1] );

	case G_IS_LOCAL_CLIENT:
		return NET_IsLocalAddress( svs.clients[args[1]].netchan.remoteAddress );

	case G_GET_CLIENT_PING:
		return svs.clients[args[1]].ping;

	case G_SET_USERINFO:
		SV_SetUserinfo( args[1], (const char *)args[2] );
		return 0;

	case G_GET_USERINFO:
		SV_GetUserinfo( args[1], (char *)args[2], args[3] );
		return 0;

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

	case G_GET_ENTITY_TOKEN:
	{
		char        *token;
		int size;
		char        *buffer;

		token = Com_Parse( (char **)&sv.entityParsePoint );
		size = args[2];
		buffer = (char *)args[1];
		Q_strncpyz( buffer, token, size );

		if ( !sv.entityParsePoint && !token[0] ) {
			return 0;
		}
		return 1;
	}

	case G_REAL_TIME:
		return Com_RealTime( (qtime_t *)args[1] );

	case G_SNAPVECTOR:
		Sys_SnapVector( (float *)args[1] );
		return 0;

	case G_SOUND_ALIAS_STRING:
	{
		snd_alias_t *alias = Com_FindSoundAlias( (const char *)args[1], 2 );

		return alias ? (int)alias->name : 0;
	}

	case G_PICK_SOUND_ALIAS:
		return (int)Com_PickSoundAlias( (const char *)args[1], 2 );

	case G_SOUND_ALIAS_INDEX:
		return Com_SoundAliasIndex( (const snd_alias_t *)args[1], 2 );

	case G_SURFACE_TYPE_FROM_NAME:
		return Com_SurfaceTypeFromName( (const char *)args[1] );

	case G_SURFACE_TYPE_TO_NAME:
		return (int)Com_SurfaceTypeToName( args[1] );

	case G_ADD_TEST_CLIENT:
		return SV_AddTestClient();

	case G_GET_ARCHIVED_CLIENT_INFO:
		return SV_GetArchivedClientInfo( args[1], (int *)args[2], (playerState_t *)args[3],
										 (clientState_t *)args[4] );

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
		return FloatAsInt( (float)atan2( VMF( 1 ),
											 VMF( 2 ) ) );

	case G_SQRT:
		return FloatAsInt( (float)sqrt( VMF( 1 ) ) );

	case G_MATRIXMULTIPLY:
		MatrixMultiply( (float (*)[3])args[1], (float (*)[3])args[2],
						(float (*)[3])args[3] );
		return 0;

	case G_ANGLEVECTORS:
		AngleVectors( (const float *)args[1], (float *)args[2],
					  (float *)args[3], (float *)args[4] );
		return 0;

	case G_PERPENDICULARVECTOR:
		PerpendicularVector( (float *)args[1], (const float *)args[2] );
		return 0;

	case G_FLOOR:
		return FloatAsInt( (float)floor( VMF( 1 ) ) );

	case G_CEIL:
		return FloatAsInt( (float)ceil( VMF( 1 ) ) );

	case G_ADD_DEBUG_STRING:
		CL_AddDebugString( (const float *)args[1], (const float *)args[2],
						   VMF( 3 ), (const char *)args[4], 1 );
		return 0;

	case G_ADD_DEBUG_LINE:
		CL_AddDebugLine( (const float *)args[1], (const float *)args[2],
						 (const float *)args[3], args[4], args[5], 1 );
		return 0;

	case G_SET_ARCHIVE:
		SV_EnableArchivedSnapshot( args[1] );
		return 0;

	case G_Z_MALLOC_INTERNAL:
		return (int)Z_MallocInternal( args[1] );

	case G_Z_FREE_INTERNAL:
		Z_FreeInternal( (void *)args[1] );
		return 0;

	case G_XANIM_CREATE_TREE:
		return (int)Com_XAnimCreateTree( (void *)args[1] );

	case G_XANIM_CREATE_SMALL_TREE:
		return (int)Com_XAnimCreateSmallTree( (void *)args[1] );

	case G_XANIM_FREE_SMALL_TREE:
		Com_XAnimFreeSmallTree( (void *)args[1] );
		return 0;

	case G_XMODEL_EXISTS:
		return XModelExists( (const char *)args[1] );

	case G_XMODEL_GET:
		return (int)SV_XModelGet( (const char *)args[1] );

	case G_DOBJ_CREATE:
		Com_ServerDObjCreate( (void *)args[1], (unsigned short)args[2],
							  (void *)args[3], args[4],
							  (unsigned short)args[5] );
		return 0;

	case G_DOBJ_EXISTS:
		return Com_GetServerDObj( args[1] ) != NULL;

	case G_SAFE_DOBJ_FREE:
		Com_SafeServerDObjFree( args[1], args[2] );
		return 0;

	case G_XANIM_GET_ANIMS:
		return *(int *)args[1];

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
		XAnimSetCompleteGoalWeightKnob( (XAnimTree *)args[1], args[2], VMF( 3 ), VMF( 4 ),
					VMF( 5 ), (short)args[6], 0, args[7] );
		return 0;

	case G_XANIM_SET_COMPLETE_GOAL_WEIGHT_KNOB_ALL:
		return XAnimSetCompleteGoalWeightKnobAll( args[2], (XAnimTree *)args[1], args[3],
						   VMF( 4 ), VMF( 5 ),
						   VMF( 6 ), (short)args[7], 0, args[8] );

	case G_XANIM_SET_ANIM_RATE:
		XAnimSetAnimRate( (XAnimTree *)args[1], args[2], VMF( 3 ) );
		return 0;

	case G_XANIM_SET_TIME:
		XAnimSetTime( (XAnimTree *)args[1], args[2], VMF( 3 ) );
		return 0;

	case G_XANIM_SET_GOAL_WEIGHT_KNOB:
		XAnimSetGoalWeightKnob( (XAnimTree *)args[1], args[2], VMF( 3 ), VMF( 4 ),
					VMF( 5 ), (short)args[6], 0, args[7] );
		return 0;

	case G_XANIM_CLEAR_TREE:
		XAnimClearTree( (XAnimTree *)args[1] );
		return 0;

	case G_XANIM_HAS_TIME:
		return XAnimHasTime( Scr_GetAnims( args[1] ), args[2] );

	case G_XANIM_IS_PRIMITIVE:
		return XAnimIsPrimitive( Scr_GetAnims( args[1] ), args[2] );

	case G_XANIM_GET_LENGTH:
		return (int)( (float)XAnimGetLength( (const XAnim *)args[1], args[2] ) * 1000.0f );

	case G_XANIM_GET_LENGTH_SECONDS:
		return FloatAsInt( (float)XAnimGetLength( Scr_GetAnims( args[1] ), args[2] ) );

	case G_XANIM_SET_COMPLETE_GOAL_WEIGHT:
		XAnimSetCompleteGoalWeight( (XAnimTree *)args[1], args[2], VMF( 3 ),
					VMF( 4 ), VMF( 5 ),
					(short)args[6], 0, args[7] );
		return 0;

	case G_XANIM_SET_GOAL_WEIGHT:
		XAnimSetGoalWeight( 0, (short)args[6], (XAnimTree *)args[1], args[2],
					VMF( 3 ), VMF( 4 ), VMF( 5 ),
					args[7] );
		return 0;

	case G_XANIM_CALC_ABS_DELTA:
		XAnimCalcAbsDelta( (XAnimTree *)args[1], args[2], (float *)args[3],
					(float *)args[4] );
		return 0;

	case G_XANIM_CALC_DELTA:
		XAnimCalcDelta( (XAnimTree *)args[1], args[2], (float *)args[3], (float *)args[4],
					args[5] );
		return 0;

	case G_XANIM_GET_REL_DELTA:
		XAnimGetRelDelta( Scr_GetAnims( args[1] ), args[2], (float *)args[4],
					(float *)args[3], VMF( 5 ),
					VMF( 6 ) );
		return 0;

	case G_XANIM_GET_ABS_DELTA:
		XAnimGetAbsDelta( Scr_GetAnims( args[1] ), args[2], (float *)args[4], (float *)args[3], VMF( 5 ) );
		return 0;

	case G_XANIM_IS_LOOPED:
		return XAnimIsLooped( Scr_GetAnims( args[1] ), args[2] );

	case G_XANIM_NOTETRACK_EXISTS:
		return XAnimNotetrackExists( Scr_GetAnims( args[1] ), args[2],
									   (unsigned short)args[3] );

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
		return SV_DObjUpdateServerTime( args[1], args[3],
										VMF( 2 ) );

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
		return SV_DObjSetControlRotTransIndex( args[1], args[3],
											   (const int *)args[2] );

	case G_XANIM_GET_ANIM_NAME:
		return (int)XAnimGetAnimName( Scr_GetAnims( args[1] ), args[2] );

	case G_DOBJ_GET_TREE:
		return SV_DObjGetTree( args[1] );

	case G_XANIM_GET_ANIM_TREE_SIZE:
		return XAnimGetAnimTreeSize( (const XAnim *)args[1] );

	case G_XMODEL_DEBUG_BOXES:
		SV_XModelDebugBoxes( args[1] );
		return 0;

	case G_GET_WEAPON_INFO_MEMORY:
		return (int) Com_GetWeaponInfoMemory( args[1], (int *)args[2], 1 );

	case G_FREE_WEAPON_INFO_MEMORY:
		Com_FreeWeaponInfoMemory( 1, args[1] );
		return 0;

	case G_FREE_CLIENT_SCRIPT_PERS:
		SV_FreeClientScriptPers();
		return 0;

	case G_RESET_ENTITY_PARSE_POINT:
		sv.entityParsePoint = CM_EntityString();
		return 0;

	default:
		Com_Error( ERR_DROP, "\x15" "Bad game system trap: %i", args[0] );
		return -1;
	}
}

void SV_ShutdownGameProgs( void ) {
	Com_UnloadSoundAliases( SND_LOCALE_LOCALIZED );

	if ( !vm ) {
		return;
	}

	XAnimSetUser( SV_XANIM_POOL_SERVER );
	VM_Call( vm, GAME_SHUTDOWN, qfalse );
	Hunk_ClearToMarkLow();

	VM_Free( vm );
	vm = NULL;
}

void SV_InitGameVM( qboolean restart, int matchState ) {
	void    *engineCallbacks;
	void    *gameCallbacks;
	int i;

	sv.entityParsePoint = CM_EntityString();

	engineCallbacks = Scr_NearHook( NULL );
	gameCallbacks = (void *)VM_Call( vm, GAME_SCRIPT_FAR_HOOK, engineCallbacks );
	Scr_NearHook( gameCallbacks );

	Sys_LoadingKeepAlive();
	VM_Call( vm, GAME_INIT, svs.gameTime, Com_Milliseconds(), restart, matchState );
	Sys_LoadingKeepAlive();

	for ( i = 0 ; i < sv_maxclients->integer ; i++ ) {
		svs.clients[i].gentity = NULL;
	}

	if ( com_dedicated->integer ) {
		Com_CvarDump( 4 );
	}
}

void SV_RestartGameProgs( int matchState ) {
	VM_Call( vm, GAME_SHUTDOWN, qtrue );
	Hunk_ClearToMarkLow();

	SV_InitGameVM( qtrue, matchState );
}

void SV_InitGameProgs( int matchState ) {
	int apiVersion;

	vm = VM_Create( "game", SV_GameSystemCalls );
	if ( !vm ) {
		Com_Error( ERR_FATAL, "\x15VM_Create on game failed" );
	}

	apiVersion = VM_Call( vm, GAME_GETAPIVERSION );
	if ( apiVersion != GAME_API_VERSION ) {
		Com_Error( ERR_FATAL, "\x15game is version %d, expected %d", apiVersion, GAME_API_VERSION );
	}

	Hunk_SetMarkLow();

	SV_InitGameVM( qfalse, matchState );
}

qboolean SV_GameCommand( void ) {
	if ( sv.state != SS_GAME ) {
		return qfalse;
	}

	XAnimSetUser( SV_XANIM_POOL_SERVER );
	return VM_Call( vm, GAME_CONSOLE_COMMAND_SV );
}
