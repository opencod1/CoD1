// g_syscalls.cpp -- the game module's system calls into the engine

#include "g_local.h"

static int ( QDECL * syscall )( int arg, ... ) = ( int ( QDECL * )( int, ... ) ) - 1;

extern "C" void dllEntry( int ( QDECL *syscallptr )( int arg, ... ) ) {
	syscall = syscallptr;
}

float IntAsFloat( int x ) {
	int intTemp;
	intTemp = x;
	return *(float *)&intTemp;
}

int PASSFLOAT( float x ) {
	float floatTemp;
	floatTemp = x;
	return *(int *)&floatTemp;
}


void    trap_Printf( const char *fmt ) {
	syscall( G_PRINT, fmt );
}

void    trap_Error( const char *fmt ) {
	syscall( G_ERROR, fmt );
}

void    trap_Error_Localized( const char *fmt ) {
	syscall( G_ERROR_LOCALIZED, fmt );
}

void    trap_Endgame( void ) {
	syscall( G_END_GAME );
}

int     trap_Milliseconds( void ) {
	return syscall( G_MILLISECONDS );
}

int     trap_Argc( void ) {
	return syscall( G_ARGC );
}

void    trap_Argv( int n, char *buffer, int bufferLength ) {
	syscall( G_ARGV, n, buffer, bufferLength );
}

void    *trap_Hunk_AllocInternal( int size ) {
	return (void *)syscall( G_HUNK_ALLOC_INTERNAL, size );
}

void    *trap_Hunk_AllocLowInternal( int size ) {
	return (void *)syscall( G_HUNK_ALLOC_LOW_INTERNAL, size );
}

void    *trap_Hunk_AllocAlignInternal( int size, int align ) {
	return (void *)syscall( G_HUNK_ALLOC_ALIGN_INTERNAL, size, align );
}

void    *trap_Hunk_AllocLowAlignInternal( int size, int align ) {
	return (void *)syscall( G_HUNK_ALLOC_LOW_ALIGN_INTERNAL, size, align );
}

void    *trap_Hunk_AllocateTempMemoryInternal( int size ) {
	return (void *)syscall( G_HUNK_ALLOCATE_TEMP_MEMORY_INTERNAL, size );
}

void    trap_Hunk_FreeTempMemoryInternal( void *buf ) {
	syscall( G_HUNK_FREE_TEMP_MEMORY_INTERNAL, buf );
}

void    trap_Hunk_ClearToMarkLow( void ) {
	syscall( G_HUNK_CLEAR_TO_MARK_LOW );
}

int     trap_FS_FOpenFile( const char *qpath, fileHandle_t *f, fsMode_t mode ) {
	return syscall( G_FS_FOPEN_FILE, qpath, f, mode );
}

void    trap_FS_Read( void *buffer, int len, fileHandle_t f ) {
	syscall( G_FS_READ, buffer, len, f );
}

int     trap_FS_Write( const void *buffer, int len, fileHandle_t f ) {
	return syscall( G_FS_WRITE, buffer, len, f );
}

void    trap_InitSave( void ) {
	syscall( G_INIT_SAVE );
}

void    trap_ShutdownSave( void ) {
	syscall( G_SHUTDOWN_SAVE );
}

int     trap_SaveWrite( const void *buffer, int len ) {
	return syscall( G_SAVE_WRITE, buffer, len );
}

int     trap_GetBuildNumber( void ) {
	return syscall( G_GET_BUILD_NUMBER );
}

int     trap_SaveEffects( void ) {
	return syscall( G_SAVE_EFFECTS );
}

int     trap_RestoreEffects( unsigned char *buf, int len ) {
	return syscall( G_RESTORE_EFFECTS, buf, len );
}

int     trap_SaveSounds( void ) {
	return syscall( G_SAVE_SOUNDS );
}

void    trap_RestoreSounds( void *buf, int len ) {
	syscall( G_RESTORE_SOUNDS, buf, len );
}

int     trap_SaveGameMessages( void ) {
	return syscall( G_SAVE_GAME_MESSAGES );
}

int     trap_RestoreGameMessages( void *buf, int len ) {
	return syscall( G_RESTORE_GAME_MESSAGES, buf, len );
}

int     trap_SaveCgameState( void ) {
	return syscall( G_SAVE_CGAME_STATE );
}

int     trap_RestoreCgameState( void *buf, int len ) {
	return syscall( G_RESTORE_CGAME_STATE, buf, len );
}

void    trap_FS_Rename( const char *from, const char *to ) {
	syscall( G_FS_RENAME, from, to );
}

void    trap_FS_FCloseFile( fileHandle_t f ) {
	syscall( G_FS_FCLOSE_FILE, f );
}

void    trap_FS_CopyFiles( const char *from, const char *to ) {
	syscall( G_FS_COPY_FILES, from, to );
}

void    trap_FS_DeleteFile( const char *filename ) {
	syscall( G_FS_DELETE_FILE, filename );
}

int     trap_FS_GetFileList( const char *path, const char *extension, char *listbuf, int bufsize ) {
	return syscall( G_FS_GETFILELIST, path, extension, listbuf, bufsize );
}

void    trap_SendConsoleCommand( int exec_when, const char *text ) {
	syscall( G_SEND_CONSOLE_COMMAND, exec_when, text );
}

void    trap_Cvar_Register( vmCvar_t *cvar, const char *var_name, const char *value, int flags ) {
	syscall( G_CVAR_REGISTER, cvar, var_name, value, flags );
}

void    trap_Cvar_Update( vmCvar_t *cvar ) {
	syscall( G_CVAR_UPDATE, cvar );
}

void    trap_Cvar_Set( const char *var_name, const char *value ) {
	syscall( G_CVAR_SET, var_name, value );
}

void    trap_Cvar_SetVar( vmCvar_t *cvar, const char *value ) {
	syscall( G_CVAR_VM_SET, cvar, value );
}

int     trap_Cvar_VariableIntegerValue( const char *var_name ) {
	return syscall( G_CVAR_VARIABLE_INTEGER_VALUE, var_name );
}

float   trap_Cvar_VariableValue( const char *var_name ) {
	float value;

	syscall( G_CVAR_VARIABLE_VALUE, var_name, &value );
	return value;
}

void    trap_Cvar_VariableStringBuffer( const char *var_name, char *buffer, int bufsize ) {
	syscall( G_CVAR_VARIABLE_STRING_BUFFER, var_name, buffer, bufsize );
}

void    trap_LocateGameData( gentity_t *gEnts, int numGEntities, int sizeofGEntity_t,
							 gclient_t *clients, int sizeofGClient ) {
	syscall( G_LOCATE_GAME_DATA, gEnts, numGEntities, sizeofGEntity_t, clients, sizeofGClient );
}

void    trap_LocateGamePersistentData( void *data, int size ) {
	syscall( G_LOCATE_GAME_PERSISTENT_DATA, data, size );
}

void    trap_SendServerCommand( int clientNum, const char *text ) {
	syscall( G_SEND_SERVER_COMMAND, clientNum, text );
}

void    trap_SetConfigstring( int num, const char *string ) {
	syscall( G_SET_CONFIGSTRING, num, string );
}

void    trap_GetConfigstring( int num, char *buffer, int bufferSize ) {
	syscall( G_GET_CONFIGSTRING, num, buffer, bufferSize );
}

const char *trap_GetConfigstringConst( int num ) {
	return (const char *)syscall( G_GET_CONFIGSTRING_CONST, num );
}

void    trap_GetServerinfo( char *buffer, int bufferSize ) {
	syscall( G_GET_SERVERINFO, buffer, bufferSize );
}

void    trap_SetBrushModel( gentity_t *ent ) {
	syscall( G_SET_BRUSH_MODEL, ent );
}

void    trap_Trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs,
					const vec3_t end, int passEntityNum, int contentmask ) {
	syscall( G_TRACE, results, start, mins, maxs, end, passEntityNum, contentmask );
}

void    trap_TraceCapsule( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs,
						   const vec3_t end, int passEntityNum, int contentmask ) {
	syscall( G_TRACE_CAPSULE, results, start, mins, maxs, end, passEntityNum, contentmask );
}

void    trap_SightTrace( int *hitOut, const vec3_t start, const vec3_t mins, const vec3_t maxs,
						 const vec3_t end, int passEntityNum, int passOwnerNum, int contentmask ) {
	syscall( G_SIGHT_TRACE, hitOut, start, mins, maxs, end, passEntityNum, passOwnerNum, contentmask );
}

void    trap_SightTraceCapsule( int *hitOut, const vec3_t start, const vec3_t mins, const vec3_t maxs,
								const vec3_t end, int passEntityNum, int passOwnerNum, int contentmask ) {
	syscall( G_SIGHT_TRACE_CAPSULE, hitOut, start, mins, maxs, end, passEntityNum, passOwnerNum, contentmask );
}

int     trap_SightTraceToEntity( const vec3_t start, const vec3_t mins, const vec3_t maxs,
								 const vec3_t end, int entityNum, int contentmask ) {
	return syscall( G_SIGHT_TRACE_TO_ENTITY, start, mins, maxs, end, entityNum, contentmask );
}

void    trap_CM_BoxTrace( trace_t *results, const vec3_t start, const vec3_t end,
						  const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask ) {
	syscall( G_CM_BOX_TRACE, results, start, end, mins, maxs, model, brushmask );
}

void    trap_CM_CapsuleTrace( trace_t *results, const vec3_t start, const vec3_t end,
							  const vec3_t mins, const vec3_t maxs, clipHandle_t model, int brushmask ) {
	syscall( G_CM_CAPSULE_TRACE, results, start, end, mins, maxs, model, brushmask );
}

int     trap_CM_BoxSightTrace( const vec3_t start, const vec3_t end, const vec3_t mins,
							   const vec3_t maxs, clipHandle_t model, int brushmask ) {
	return syscall( G_CM_BOX_SIGHT_TRACE, start, end, mins, maxs, model, brushmask );
}

int     trap_CM_CapsuleSightTrace( const vec3_t start, const vec3_t end, const vec3_t mins,
								   const vec3_t maxs, clipHandle_t model, int brushmask ) {
	return syscall( G_CM_CAPSULE_SIGHT_TRACE, start, end, mins, maxs, model, brushmask );
}

void    trap_LocationalTrace( trace_t *results, const vec3_t start, const vec3_t end,
							  int passEntityNum, int contentmask, const byte *dobjTracePartState ) {
	syscall( G_LOCATIONAL_TRACE, results, start, end, passEntityNum, contentmask, dobjTracePartState );
}

int     trap_PointContents( const vec3_t point, int passEntityNum, int contentmask ) {
	return syscall( G_POINT_CONTENTS, point, passEntityNum, contentmask );
}

int     trap_InPVS( const vec3_t p1, const vec3_t p2 ) {
	return syscall( G_IN_PVS, p1, p2 );
}

int     trap_InPVSIgnorePortals( const vec3_t p1, const vec3_t p2 ) {
	return syscall( G_IN_PVS_IGNORE_PORTALS, p1, p2 );
}

int     trap_InSnapshot( const vec3_t origin, int entityNum ) {
	return syscall( G_IN_SNAPSHOT, origin, entityNum );
}

void    trap_AdjustAreaPortalState( gentity_t *ent, qboolean open ) {
	syscall( G_ADJUST_AREA_PORTAL_STATE, ent, open );
}

int     trap_AreasConnected( int area1, int area2 ) {
	return syscall( G_AREAS_CONNECTED, area1, area2 );
}

void    trap_LinkEntity( gentity_t *ent ) {
	syscall( G_LINKENTITY, ent );
}

void    trap_UnlinkEntity( gentity_t *ent ) {
	syscall( G_UNLINKENTITY, ent );
}

int     trap_EntitiesInBox( const vec3_t mins, const vec3_t maxs, int *entityList,
							int maxcount, int contentmask ) {
	return syscall( G_ENTITIES_IN_BOX, mins, maxs, entityList, maxcount, contentmask );
}

int     trap_EntityContact( const vec3_t mins, const vec3_t maxs, const gentity_t *ent ) {
	return syscall( G_ENTITY_CONTACT, mins, maxs, ent );
}

int     trap_EntityContactCapsule( const vec3_t mins, const vec3_t maxs, const gentity_t *ent ) {
	return syscall( G_ENTITY_CONTACT_CAPSULE, mins, maxs, ent );
}

void    trap_GetUsercmd( int clientNum, usercmd_t *cmd ) {
	syscall( G_GET_USERCMD, clientNum, cmd );
}

void    trap_SetNextUsercmdButtonsAndWeapons( int clientNum, int buttons, int weapon ) {
	syscall( G_SET_NEXT_USERCMD_BUTTONS_AND_WEAPONS, clientNum, buttons, weapon );
}

qboolean trap_GetEntityToken( char *buffer, int bufferSize ) {
	return syscall( G_GET_ENTITY_TOKEN, buffer, bufferSize );
}

void    trap_AddDebugString( const vec3_t origin, const vec3_t color, float scale, const char *text ) {
	syscall( G_ADD_DEBUG_STRING, origin, color, PASSFLOAT( scale ), text );
}

void    trap_AddDebugLine( const vec3_t start, const vec3_t end, const vec3_t color,
						   int depthTest, int duration ) {
	syscall( G_ADD_DEBUG_LINE, start, end, color, depthTest, duration );
}

int     trap_RealTime( void *qtime ) {
	return syscall( G_REAL_TIME, qtime );
}

void    trap_SnapVector( float *v ) {
	syscall( G_SNAPVECTOR, v );
}

int     trap_Com_SoundAliasString( const char *name ) {
	return syscall( G_SOUND_ALIAS_STRING, name );
}

int     trap_Com_PickSoundAlias( const char *name ) {
	return syscall( G_PICK_SOUND_ALIAS, name );
}

int     trap_Com_SoundAliasIndex( void *alias ) {
	return syscall( G_SOUND_ALIAS_INDEX, alias );
}

int     trap_SurfaceTypeFromName( const char *name ) {
	return syscall( G_SURFACE_TYPE_FROM_NAME, name );
}

const char *trap_SurfaceTypeToName( int surfaceType ) {
	return (const char *)syscall( G_SURFACE_TYPE_TO_NAME, surfaceType );
}

void    *trap_Z_MallocInternal( int size ) {
	return (void *)syscall( G_Z_MALLOC_INTERNAL, size );
}

void    trap_Z_FreeInternal( void *ptr ) {
	syscall( G_Z_FREE_INTERNAL, ptr );
}

void    trap_SavePathLump( const void *data, int size ) {
	syscall( G_SAVE_PATH_LUMP, data, size );
}

int     trap_ReadPaths( void **data ) {
	return syscall( G_READ_PATHS, data );
}

void    trap_FreePaths( void ) {
	syscall( G_FREE_PATHS );
}

XAnimTree *trap_XAnimCreateTree( XAnim *anims ) {
	return (XAnimTree *)syscall( G_XANIM_CREATE_TREE, anims );
}

XAnimTree *trap_XAnimCreateSmallTree( XAnim *anims ) {
	return (XAnimTree *)syscall( G_XANIM_CREATE_SMALL_TREE, anims );
}

void    trap_XAnimFreeSmallTree( XAnimTree *tree ) {
	syscall( G_XANIM_FREE_SMALL_TREE, tree );
}

XModel  *trap_XModelGet( const char *name ) {
	return (XModel *)syscall( G_XMODEL_GET, name );
}

void    trap_DObjCreate( DObjModel *models, unsigned short modelCount, XAnimTree *tree,
						 int handle, unsigned short scrNotifyId ) {
	syscall( G_DOBJ_CREATE, models, modelCount, tree, handle, scrNotifyId );
}

void    trap_SafeDObjFree( int handle, unsigned int releaseTree ) {
	syscall( G_SAFE_DOBJ_FREE, handle, releaseTree );
}

qboolean trap_DObjExists( gentity_t *ent ) {
	return syscall( G_DOBJ_EXISTS, ent->s.number );
}

XAnim   *trap_XAnimGetAnims( const XAnimTree *tree ) {
	return (XAnim *)syscall( G_XANIM_GET_ANIMS, tree );
}

scr_anim_t trap_XAnimGetRoot( const XAnimTree *tree ) {
	scr_anim_t anim;

	anim.index = 0;
	anim.tree = (unsigned short)Scr_GetAnimsIndex( (XAnim *)syscall( G_XANIM_GET_ANIMS, tree ) );
	return anim;
}

void    trap_XAnimClearTreeGoalWeights( XAnimTree *tree, scr_anim_t anim, float goalWeight ) {
	syscall( G_XANIM_CLEAR_TREE_GOAL_WEIGHTS, tree, anim.index, PASSFLOAT( goalWeight ) );
}

void    trap_XAnimClearGoalWeight( XAnimTree *tree, int animIndex, float goalWeight ) {
	syscall( G_XANIM_CLEAR_GOAL_WEIGHT, tree, (unsigned short)animIndex, PASSFLOAT( goalWeight ) );
}

void    trap_XAnimClearTreeGoalWeightsStrict( XAnimTree *tree, scr_anim_t anim, float goalWeight ) {
	syscall( G_XANIM_CLEAR_TREE_GOAL_WEIGHTS_STRICT, tree, anim.index, PASSFLOAT( goalWeight ) );
}

void    trap_XAnimSetCompleteGoalWeightKnob( XAnimTree *tree, unsigned short animIndex, float goalWeight,
											 float goalTime, float rate, unsigned short notifyIndex, int notifyFlags ) {
	syscall( G_XANIM_SET_COMPLETE_GOAL_WEIGHT_KNOB, tree, animIndex, PASSFLOAT( goalWeight ), PASSFLOAT( goalTime ),
			 PASSFLOAT( rate ), notifyIndex, notifyFlags );
}

// returns 1 if childAnim is not an ancestor of anim, 2 if a flagged anim would have no weight
int     trap_XAnimSetCompleteGoalWeightKnobAll( XAnimTree *tree, scr_anim_t anim,
												scr_anim_t childAnim, float goalWeight,
												float goalTime, float rate,
												unsigned short notifyIndex, int notifyFlags ) {
	return syscall( G_XANIM_SET_COMPLETE_GOAL_WEIGHT_KNOB_ALL, tree, anim.index, childAnim.index, PASSFLOAT( goalWeight ),
			 PASSFLOAT( goalTime ), PASSFLOAT( rate ), notifyIndex, notifyFlags );
}

void    trap_XAnimSetAnimRate( XAnimTree *tree, scr_anim_t anim, float rate ) {
	syscall( G_XANIM_SET_ANIM_RATE, tree, anim.index, PASSFLOAT( rate ) );
}

void    trap_XAnimSetTime( XAnimTree *tree, int animIndex, float time ) {
	syscall( G_XANIM_SET_TIME, tree, (unsigned short)animIndex, PASSFLOAT( time ) );
}

void    trap_XAnimSetGoalWeightKnob( XAnimTree *tree, scr_anim_t anim, float goalWeight,
									 float goalTime, float rate, unsigned short notifyIndex, int notifyFlags ) {
	syscall( G_XANIM_SET_GOAL_WEIGHT_KNOB, tree, anim.index, PASSFLOAT( goalWeight ), PASSFLOAT( goalTime ),
			 PASSFLOAT( rate ), notifyIndex, notifyFlags );
}

void    trap_XAnimClearTree( XAnimTree *tree ) {
	syscall( G_XANIM_CLEAR_TREE, tree );
}

int     trap_XAnimHasTime( scr_anim_t anim ) {
	return syscall( G_XANIM_HAS_TIME, anim.tree, anim.index );
}

int     trap_XAnimIsPrimitive( scr_anim_t anim ) {
	return syscall( G_XANIM_IS_PRIMITIVE, anim.tree, anim.index );
}

float   trap_XAnimGetLengthSeconds( scr_anim_t anim ) {
	return IntAsFloat( syscall( G_XANIM_GET_LENGTH_SECONDS, anim.tree, anim.index ) );
}

void    trap_XAnimSetCompleteGoalWeight( XAnimTree *tree, scr_anim_t anim, float goalWeight,
										 float goalTime, float rate, unsigned short notifyIndex,
										 int notifyFlags ) {
	syscall( G_XANIM_SET_COMPLETE_GOAL_WEIGHT, tree, anim.index, PASSFLOAT( goalWeight ),
			 PASSFLOAT( goalTime ), PASSFLOAT( rate ), notifyIndex, notifyFlags );
}

void    trap_XAnimSetGoalWeight( XAnimTree *tree, scr_anim_t anim, float goalWeight,
								 float goalTime, float rate, unsigned short notifyIndex,
								 int notifyFlags ) {
	syscall( G_XANIM_SET_GOAL_WEIGHT, tree, anim.index, PASSFLOAT( goalWeight ),
			 PASSFLOAT( goalTime ), PASSFLOAT( rate ), notifyIndex, notifyFlags );
}

void    trap_XAnimCalcAbsDelta( XAnimTree *tree, scr_anim_t anim, float *deltaRot, float *deltaMove ) {
	syscall( G_XANIM_CALC_ABS_DELTA, tree, anim.index, deltaRot, deltaMove );
}

void    trap_XAnimCalcDelta( XAnimTree *tree, unsigned short animIndex, float *deltaPos,
							 void *deltaQuat, int animIndexEnd ) {
	syscall( G_XANIM_CALC_DELTA, tree, animIndex, deltaPos, deltaQuat, animIndexEnd );
}

void    trap_XAnimGetRelDelta( scr_anim_t anim, float *deltaRot, float *deltaMove,
							   float startTime, float endTime ) {
	syscall( G_XANIM_GET_REL_DELTA, anim.tree, anim.index, deltaRot, deltaMove,
			 PASSFLOAT( startTime ), PASSFLOAT( endTime ) );
}

void    trap_XAnimGetAbsDelta( scr_anim_t anim, float *deltaPos, void *deltaQuat, float time ) {
	syscall( G_XANIM_GET_ABS_DELTA, anim.tree, anim.index, deltaPos, deltaQuat,
			 PASSFLOAT( time ) );
}

int     trap_XAnimIsLooped( scr_anim_t anim ) {
	return syscall( G_XANIM_IS_LOOPED, anim.tree, anim.index );
}

int     trap_XAnimNotetrackExists( scr_anim_t anim, unsigned short notetrack ) {
	return syscall( G_XANIM_NOTETRACK_EXISTS, anim.tree, anim.index, notetrack );
}

float   trap_XAnimGetTime( XAnimTree *tree, scr_anim_t anim ) {
	return IntAsFloat( syscall( G_XANIM_GET_TIME, tree, anim.index ) );
}

float   trap_XAnimGetWeight( XAnimTree *tree, scr_anim_t anim ) {
	return IntAsFloat( syscall( G_XANIM_GET_WEIGHT, tree, anim.index ) );
}

void    trap_DObjDumpInfo( gentity_t *ent ) {
	syscall( G_DOBJ_DUMP_INFO, ent->s.number );
}

qboolean trap_DObjCreateSkelForBone( gentity_t *ent, int boneIndex ) {
	return syscall( G_DOBJ_CREATE_SKEL_FOR_BONE, ent->s.number, boneIndex );
}

qboolean trap_DObjCreateSkelForBones( gentity_t *ent, const int *partBits ) {
	return syscall( G_DOBJ_CREATE_SKEL_FOR_BONES, ent->s.number, partBits );
}

int     trap_DObjUpdateServerTime( gentity_t *ent, float serverTime, int stopOnNotetrack ) {
	return syscall( G_DOBJ_UPDATE_SERVER_TIME, ent->s.number,
					PASSFLOAT( serverTime ), stopOnNotetrack );
}

void    trap_DObjInitServerTime( gentity_t *ent, float serverTime ) {
	syscall( G_DOBJ_INIT_SERVER_TIME, ent->s.number,
			 PASSFLOAT( serverTime ) );
}

void    trap_DObjGetHierarchyBits( gentity_t *ent, int boneIndex, int *partBits ) {
	syscall( G_DOBJ_GET_HIERARCHY_BITS, ent->s.number, boneIndex, partBits );
}

void    trap_DObjCalcAnim( gentity_t *ent, void *partBits ) {
	syscall( G_DOBJ_CALC_ANIM, ent->s.number, partBits );
}

void    trap_DObjCalcSkel( gentity_t *ent, void *partBits ) {
	syscall( G_DOBJ_CALC_SKEL, ent->s.number, partBits );
}

void    trap_XAnimLoadAnimTree( int tree ) {
	syscall( G_XANIM_LOAD_ANIM_TREE, tree );
}

void    trap_XAnimSaveAnimTree( XAnimTree *tree ) {
	syscall( G_XANIM_SAVE_ANIM_TREE, tree );
}

void    trap_XAnimCloneAnimTree( const XAnimTree *from, XAnimTree *to ) {
	syscall( G_XANIM_CLONE_ANIM_TREE, from, to );
}

int     trap_DObjNumBones( gentity_t *ent ) {
	return syscall( G_DOBJ_NUM_BONES, ent->s.number );
}

int     trap_DObjGetBoneIndex( gentity_t *ent, const char *boneName ) {
	return syscall( G_DOBJ_GET_BONE_INDEX, ent->s.number, boneName );
}

float   *trap_DObjGetMatrixArray( gentity_t *ent ) {
	return (float *)syscall( G_DOBJ_GET_MATRIX_ARRAY, ent->s.number );
}

void    trap_DObjDisplayAnim( gentity_t *ent ) {
	syscall( G_DOBJ_DISPLAY_ANIM, ent->s.number );
}

int     trap_XAnimHasFinished( XAnimTree *tree, scr_anim_t anim ) {
	return syscall( G_XANIM_HAS_FINISHED, tree, anim.index );
}

int     trap_XAnimGetNumChildren( scr_anim_t anim ) {
	return syscall( G_XANIM_GET_NUM_CHILDREN, anim.tree, anim.index );
}

scr_anim_t trap_XAnimGetChildAt( scr_anim_t anim, int childIndex ) {
	anim.index = (unsigned short)syscall( G_XANIM_GET_CHILD_AT, anim.tree, anim.index, childIndex );
	return anim;
}

int     trap_XModelNumBones( XModel *model ) {
	return syscall( G_XMODEL_NUM_BONES, model );
}

unsigned short *trap_XModelGetBoneNames( XModel *model ) {
	return (unsigned short *)syscall( G_XMODEL_GET_BONE_NAMES, model );
}

DObjAnimMat *trap_DObjGetRotTransArray( gentity_t *ent ) {
	return (DObjAnimMat *)syscall( G_DOBJ_GET_ROT_TRANS_ARRAY, ent->s.number );
}

qboolean trap_DObjSetRotTransIndex( gentity_t *ent, const int *partBits, int boneIndex ) {
	return syscall( G_DOBJ_SET_ROT_TRANS_INDEX, ent->s.number,
					partBits, boneIndex );
}

qboolean trap_DObjSetControlRotTransIndex( gentity_t *ent, const int *partBits, int boneIndex ) {
	return syscall( G_DOBJ_SET_CONTROL_ROT_TRANS_INDEX, ent->s.number,
					partBits, boneIndex );
}

void    trap_DObjGetBounds( gentity_t *ent, float *mins, float *maxs ) {
	syscall( G_DOBJ_GET_BOUNDS, ent->s.number, mins, maxs );
}

const char *trap_XAnimGetAnimName( scr_anim_t anim ) {
	return (const char *)syscall( G_XANIM_GET_ANIM_NAME, anim.tree, anim.index );
}

XAnimTree *trap_DObjGetTree( gentity_t *ent ) {
	return (XAnimTree *)syscall( G_DOBJ_GET_TREE, ent->s.number );
}

unsigned int trap_XAnimGetAnimTreeSize( XAnim *anims ) {
	return syscall( G_XANIM_GET_ANIM_TREE_SIZE, anims );
}

void    trap_TransferDObjs( void ) {
	syscall( G_TRANSFER_DOBJS );
}

void    *trap_GetWeaponInfoMemory( int size, int *pPrevOwner ) {
	return (void *)syscall( G_GET_WEAPON_INFO_MEMORY, size, pPrevOwner );
}

void    trap_FreeWeaponInfoMemory( int iSource ) {
	syscall( G_FREE_WEAPON_INFO_MEMORY, iSource );
}

void    trap_ResetEntityParsePoint( void ) {
	syscall( G_RESET_ENTITY_PARSE_POINT );
}

void    trap_SetDataForFile( const char *dir, const char *name, const char *ext, void *data ) {
	syscall( G_SET_DATA_FOR_FILE, dir, name, ext, data );
}

void    *trap_GetDataForFile( const char *dir, const char *name, const char *ext ) {
	return (void *)syscall( G_GET_DATA_FOR_FILE, dir, name, ext );
}

int     trap_GetKeyBinding( const char *command, const char **key1, const char **key2 ) {
	return syscall( G_GET_KEY_BINDING, command, key1, key2 );
}

void    trap_IgnorePrecacheErrors( void ) {
	syscall( G_IGNORE_PRECACHE_ERRORS );
}

void    trap_SaveViewModelAnimTrees( void ) {
	syscall( G_SAVE_VIEWMODEL_ANIM_TREES );
}

void    trap_LoadViewModelAnimTrees( void ) {
	syscall( G_LOAD_VIEWMODEL_ANIM_TREES );
}

void    trap_SaveWeaponInfo( void ) {
	syscall( G_SAVE_WEAPON_INFO );
}

void    trap_LoadWeaponInfo( void ) {
	syscall( G_LOAD_WEAPON_INFO );
}

void    trap_SaveCEntity( int entnum ) {
	syscall( G_SAVE_CENTITY, entnum );
}

void    trap_LoadCEntity( int entnum ) {
	syscall( G_LOAD_CENTITY, entnum );
}

int     trap_CompressZLIB( unsigned char *dest, int *destLen, const unsigned char *source, int sourceLen ) {
	return syscall( G_COMPRESS_ZLIB, dest, destLen, source, sourceLen );
}

int     trap_UnCompressZLIB( unsigned char *dest, int *destLen, const unsigned char *source, int sourceLen ) {
	return syscall( G_UNCOMPRESS_ZLIB, dest, destLen, source, sourceLen );
}
