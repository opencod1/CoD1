// g_utils.cpp -- misc utility functions for game module

#include "g_local.h"
#include "bg_local.h"

#define MAXCHOICES                  32

#define VectorCompare( a,b )        ( (a)[0]==(b)[0] && (a)[1]==(b)[1] && (a)[2]==(b)[2] )

// the XModel of every model configstring index
static XModel *s_modelIndexXModels[CS_MODELS_COUNT];

static const char *entityTypeNames[] = {
	"ET_GENERAL",
	"ET_PLAYER",
	"ET_ITEM",
	"ET_MISSILE",
	"ET_MOVER",
	"ET_PORTAL",
	"ET_INVISIBLE",
	"ET_SCRIPTMOVER",
	"ET_SOUND_BLEND",
	"ET_LOOP_FX",
	"ET_MG42",
	"ET_ACTOR",
	"ET_ACTOR_SPAWNER",
	"ET_ACTOR_CORPSE",
	"ET_VEHICLE",
	"ET_VEHICLE_CORPSE",
	"ET_VEHICLE_COLLMAP"
};

/*
=========================================================================

model / sound configstring indexes

=========================================================================
*/

/*
================
G_FindConfigstringIndex

================
*/
int G_FindConfigstringIndex( const char *name, int start, int max, qboolean create,
							 const char *fieldname ) {
	int i;
	const char  *s;

	if ( !name || !name[0] ) {
		return 0;
	}

	for ( i = 1 ; i < max ; i++ ) {
		s = trap_GetConfigstringConst( start + i );
		if ( !s[0] ) {
			break;
		}
		if ( !_stricmp( s, name ) ) {
			return i;
		}
	}

	if ( !create ) {
		if ( fieldname ) {
			Scr_Error( va( "%s \"%s\" not precached", fieldname, name ) );
		}
		return 0;
	}

	if ( i == max ) {
		G_Error( "G_FindConfigstringIndex: overflow" );
	}

	trap_SetConfigstring( start + i, name );

	if ( start == CS_MODELS || start == CS_EFFECTS ) {
		level.modelsChanged = qtrue;
	}

	return i;
}

int G_LocalizedStringIndex( const char *name ) {
	if ( !name[0] ) {
		return 0;
	}

	return G_FindConfigstringIndex( name, CS_LOCALIZED_STRINGS, CS_LOCALIZED_STRINGS_COUNT,
									level.initializing, "localized string" );
}

int G_ShaderIndex( const char *name ) {
	return G_FindConfigstringIndex( name, CS_SHADERS, CS_SHADERS_COUNT,
									level.initializing, "shader" );
}

/*
================
G_ModelIndex

As G_FindConfigstringIndex, but also gets the XModel.  A model that was not
precached is a script error.
================
*/
int G_ModelIndex( const char *name ) {
	int i;
	const char  *s;

	if ( !name[0] ) {
		return 0;
	}

	for ( i = 1 ; i < CS_MODELS_COUNT ; i++ ) {
		s = trap_GetConfigstringConst( CS_MODELS + i );
		if ( !s[0] ) {
			break;
		}
		if ( !_stricmp( s, name ) ) {
			return i;
		}
	}

	if ( !level.initializing ) {
		Scr_Error( va( "model '%s' not precached", name ) );
	}

	if ( i == CS_MODELS_COUNT ) {
		G_Error( "G_ModelIndex: overflow" );
	}

	s_modelIndexXModels[i] = trap_XModelGet( name );
	trap_SetConfigstring( CS_MODELS + i, name );

	level.modelsChanged = qtrue;

	return i;
}

XModel *G_GetModel( int modelIndex ) {
	return s_modelIndexXModels[modelIndex];
}

const char *G_ModelName( int modelIndex ) {
	return trap_GetConfigstringConst( CS_MODELS + modelIndex );
}

int G_EffectIndex( const char *name ) {
	return G_FindConfigstringIndex( name, CS_EFFECTS, CS_EFFECTS_COUNT,
									level.initializing, "effect" );
}

int G_ShellShockIndex( const char *name ) {
	return G_FindConfigstringIndex( name, CS_SHELLSHOCKS, CS_SHELLSHOCKS_COUNT, qtrue, NULL );
}

byte G_SoundAliasIndex( const char *name ) {
	return G_FindConfigstringIndex( name, CS_SOUNDS, CS_SOUNDS_COUNT, qtrue, NULL );
}

unsigned short G_GetGameId( gentity_t *ent ) {
	int entnum;

	entnum = ent->s.number;
	return Scr_GetEntityId( entnum, SCR_CLASS_ENTITY );
}

XAnimTree *G_GetEntAnimTree( gentity_t *ent ) {
	switch ( ent->s.eType ) {
	case ET_ACTOR:
		return G_GetActorAnimTree( ent->actor );
	case ET_ACTOR_CORPSE:
		return G_GetActorCorpseAnimTree( ent );
	default:
		return ent->pAnimTree;
	}
}

void G_UpdateTags( gentity_t *ent, qboolean updateBoneIndex ) {
	if ( ent->scr_vehicle ) {
		G_UpdateVehicleTags( ent );
	}
	G_UpdateTagInfoOfChildren( ent, updateBoneIndex );
}

/*
================
G_DObjUpdate

Rebuild the entity's DObj from its model, its attach slots and its anim tree.
================
*/
void G_DObjUpdate( gentity_t *ent ) {
	DObjModel models[MAX_ENT_ATTACHED_MODELS + 1];
	unsigned short gameId;
	XAnimTree *tree;
	int modelCount;
	int modelIndex;
	int i;

	G_SafeDObjFree( ent );

	modelIndex = ent->model;
	if ( !modelIndex ) {
		G_UpdateTags( ent, qfalse );
		return;
	}

	gameId = G_GetGameId( ent );
	tree = G_GetEntAnimTree( ent );

	models[0].model = G_GetModel( modelIndex );
	models[0].tagName = NULL;
	models[0].negativeModelIndex = -modelIndex;
	modelCount = 1;

	for ( i = 0 ; i < MAX_ENT_ATTACHED_MODELS ; i++ ) {
		modelIndex = ent->attachModelIndex[i];
		if ( !modelIndex ) {
			continue;
		}
		models[modelCount].model = G_GetModel( modelIndex );
		models[modelCount].tagName = SL_ConvertToString( ent->attachTagNames[i] );
		models[modelCount].negativeModelIndex = -modelIndex;
		modelCount++;
	}

	trap_DObjCreate( models, modelCount, tree, ent->s.number, gameId );

	G_UpdateTags( ent, qtrue );
}

void G_SetModel( gentity_t *ent, const char *modelName ) {
	if ( !modelName[0] ) {
		ent->model = 0;
		return;
	}

	ent->model = G_ModelIndex( modelName );
}

qboolean G_EntAttach( gentity_t *ent, const char *modelName, const char *tagName ) {
	int i;

	for ( i = 0 ; i < MAX_ENT_ATTACHED_MODELS ; i++ ) {
		if ( !ent->attachModelIndex[i] ) {
			ent->attachModelIndex[i] = G_ModelIndex( modelName );
			ent->attachTagNames[i] = SL_GetLowercaseString( tagName, 0 );
			G_DObjUpdate( ent );
			return qtrue;
		}
	}

	return qfalse;
}

qboolean G_EntDetach( gentity_t *ent, const char *modelName, const char *tagName ) {
	unsigned short tagId;
	int i;

	tagId = SL_FindLowercaseString( tagName );
	if ( !tagId ) {
		return qfalse;
	}

	i = 0;
	while ( ent->attachTagNames[i] != tagId
			|| _stricmp( G_ModelName( ent->attachModelIndex[i] ), modelName ) ) {
		if ( ++i >= MAX_ENT_ATTACHED_MODELS ) {
			return qfalse;
		}
	}

	ent->attachModelIndex[i] = 0;
	Scr_SetString( &ent->attachTagNames[i], 0 );

	for ( ; i < MAX_ENT_ATTACHED_MODELS - 1 ; i++ ) {
		ent->attachModelIndex[i] = ent->attachModelIndex[i + 1];
		ent->attachTagNames[i] = ent->attachTagNames[i + 1];
	}

	ent->attachModelIndex[i] = 0;
	ent->attachTagNames[i] = 0;

	G_DObjUpdate( ent );

	return qtrue;
}

void G_EntDetachAll( gentity_t *ent ) {
	int i;

	for ( i = 0 ; i < MAX_ENT_ATTACHED_MODELS ; i++ ) {
		ent->attachModelIndex[i] = 0;
		Scr_SetString( &ent->attachTagNames[i], 0 );
	}

	G_DObjUpdate( ent );
}

/*
================
G_EntLinkToInternal

Build the link record.  Refuses a link that would close a cycle, and a tagged
link whose tag is not a bone of the parent's DObj.
================
*/
static qboolean G_EntLinkToInternal( gentity_t *child, gentity_t *parent, const char *tagName ) {
	int parentTagIndex;
	vec3_t parentAxis[4];
	gentity_t           *ancestor;
	tagInfo_t    *tagInfo;

	G_EntUnlink( child );

	if ( tagName[0] ) {
		if ( !trap_DObjExists( parent ) ) {
			return qfalse;
		}
		parentTagIndex = trap_DObjGetBoneIndex( parent, tagName );
		if ( parentTagIndex < 0 ) {
			return qfalse;
		}
	} else {
		parentTagIndex = -1;
	}

	for ( ancestor = parent ; ; ancestor = ancestor->tagInfo->parent ) {
		if ( ancestor == child ) {
			return qfalse;
		}
		if ( !ancestor->tagInfo ) {
			break;
		}
	}

	tagInfo = (tagInfo_t *)MT_Alloc( sizeof( tagInfo_t ), 16 );
	tagInfo->parent = parent;
	tagInfo->name = tagName[0] ? SL_GetLowercaseString( tagName, 0 ) : 0;
	tagInfo->next = parent->tagChildren;
	tagInfo->index = parentTagIndex;
	memset( tagInfo->axis, 0, sizeof( tagInfo->axis ) );
	parent->tagChildren = child;
	child->tagInfo = tagInfo;

	if ( child->scripted ) {
		G_CalcTagParentAxis( child, parentAxis );
		MatrixInverseOrthogonal43( (const float *)parentAxis, (float *)tagInfo->parentInvAxis );
	} else {
		memset( tagInfo->parentInvAxis, 0, sizeof( tagInfo->parentInvAxis ) );
	}

	return qtrue;
}

qboolean G_EntLinkTo( gentity_t *child, gentity_t *parent, const char *tagName ) {
	if ( !G_EntLinkToInternal( child, parent, tagName ) ) {
		return qfalse;
	}

	G_CalcTagAxis( child, qfalse );

	return qtrue;
}

qboolean G_EntLinkToWithOffset( gentity_t *child, gentity_t *parent, const char *tagName,
								const vec3_t originOffset, const vec3_t anglesOffset ) {
	tagInfo_t    *tagInfo;

	if ( !G_EntLinkToInternal( child, parent, tagName ) ) {
		return qfalse;
	}

	tagInfo = child->tagInfo;
	AnglesToAxis( anglesOffset, tagInfo->axis );
	VectorCopy( originOffset, tagInfo->axis[3] );

	return qtrue;
}

/*
================
G_EntUnlink

Freeze the entity where the link left it, then drop it out of its parent's
child list.
================
*/
void G_EntUnlink( gentity_t *ent ) {
	tagInfo_t    *tagInfo;
	animscripted_t      *scripted;
	gentity_t           *prev;
	gentity_t           *child;
	vec3_t axis[4];
	vec3_t worldAxis[4];
	vec3_t invAxis[3];
	vec3_t errorAxis[4];

	tagInfo = ent->tagInfo;
	if ( !tagInfo ) {
		return;
	}

	// an animscripted entity keeps going from where the link left it
	scripted = ent->scripted;
	if ( scripted ) {
		G_CalcTagParentRelAxis( ent, axis );
		MatrixTranspose( (const float *)axis, (float *)invAxis );
		MatrixMultiply43( scripted->axis, axis, worldAxis );
		AxisCopy( worldAxis, scripted->axis );
		VectorCopy( worldAxis[3], scripted->axis[3] );
		VectorCopy( scripted->originError, errorAxis[3] );
		MatrixTransformVector( errorAxis[3], (float *)axis, scripted->originError );
		AnglesToAxis( scripted->anglesError, errorAxis );
		MatrixMultiply( invAxis, errorAxis, worldAxis );
		MatrixMultiply( worldAxis, axis, errorAxis );
		AxisToSignedAngles( errorAxis, scripted->anglesError );
	}

	G_SetOrigin( ent, ent->r.currentOrigin );
	G_SetAngle( ent, ent->r.currentAngles );

	prev = NULL;
	for ( child = tagInfo->parent->tagChildren ; child != ent ;
		  child = child->tagInfo->next ) {
		prev = child;
	}

	if ( prev ) {
		prev->tagInfo->next = tagInfo->next;
	} else {
		tagInfo->parent->tagChildren = tagInfo->next;
	}

	ent->tagInfo = NULL;
	Scr_SetString( &tagInfo->name, 0 );
	MT_Free( tagInfo, sizeof( tagInfo_t ) );
}

qboolean G_EntIsLinkedTo( gentity_t *child, gentity_t *parent ) {
	tagInfo_t    *tagInfo;

	tagInfo = child->tagInfo;

	return (qboolean)( tagInfo && tagInfo->parent == parent );
}

/*
================
G_UpdateTagInfo

The parent's DObj was rebuilt, so the cached bone index is stale.  A link whose
tag no longer exists is dropped.
================
*/
void G_UpdateTagInfo( gentity_t *ent, qboolean updateBoneIndex ) {
	tagInfo_t    *tagInfo;

	tagInfo = ent->tagInfo;

	if ( tagInfo->name ) {
		if ( updateBoneIndex ) {
			tagInfo->index = trap_DObjGetBoneIndex( tagInfo->parent,
															  SL_ConvertToString( tagInfo->name ) );
			if ( tagInfo->index >= 0 ) {
				return;
			}
		}
		G_EntUnlink( ent );
	} else {
		tagInfo->index = -1;
	}
}

void G_UpdateTagInfoOfChildren( gentity_t *parent, qboolean updateBoneIndex ) {
	gentity_t   *child;
	gentity_t   *nextChild;

	for ( child = parent->tagChildren ; child ; child = nextChild ) {
		nextChild = child->tagInfo->next;
		G_UpdateTagInfo( child, updateBoneIndex );
	}
}

/*
================
G_CalcTagParentAxis

The world transform of whatever the child hangs off: the parent itself for an
untagged link, otherwise the parent's tagged bone.
================
*/
void G_CalcTagParentAxis( gentity_t *child, vec3_t *outAxis ) {
	tagInfo_t    *tagInfo;
	gentity_t           *parent;
	vec3_t parentAxis[4];

	tagInfo = child->tagInfo;
	parent = tagInfo->parent;

	if ( tagInfo->index >= 0 ) {
		AnglesToAxis( parent->r.currentAngles, parentAxis );
		VectorCopy( parent->r.currentOrigin, parentAxis[3] );

		G_DObjCalcBone( parent, tagInfo->index );
		DObjSkelMatrixMultiply43( (float *)( tagInfo->index * 64
								  + (int)trap_DObjGetMatrixArray( parent ) ), (float *)parentAxis, (float *)outAxis );
	} else {
		AnglesToAxis( parent->r.currentAngles, outAxis );
		VectorCopy( parent->r.currentOrigin, outAxis[3] );
	}
}

void G_CalcTagParentRelAxis( gentity_t *child, vec3_t *outAxis ) {
	tagInfo_t    *tagInfo;
	vec3_t parentAxis[4];

	tagInfo = child->tagInfo;
	G_CalcTagParentAxis( child, parentAxis );
	MatrixMultiply43( tagInfo->parentInvAxis, parentAxis, outAxis );
}

/*
================
G_CalcTagAxis

Record where the entity currently sits relative to its link parent.  With
useLinkedAngles the origin is left alone and only the rotation is captured.
================
*/
void G_CalcTagAxis( gentity_t *ent, int useLinkedAngles ) {
	tagInfo_t    *tagInfo;
	vec3_t inverseParentAxis[4];
	vec3_t parentAxis[4];
	vec3_t localAxis[4];

	G_CalcTagParentAxis( ent, parentAxis );
	AnglesToAxis( ent->r.currentAngles, localAxis );
	tagInfo = ent->tagInfo;

	if ( useLinkedAngles ) {
		MatrixTranspose( (const float *)parentAxis, (float *)inverseParentAxis );
		MatrixMultiply( localAxis, inverseParentAxis, tagInfo->axis );
	} else {
		MatrixInverseOrthogonal43( (const float *)parentAxis, (float *)inverseParentAxis );
		VectorCopy( ent->r.currentOrigin, localAxis[3] );
		MatrixMultiply43( localAxis, inverseParentAxis, tagInfo->axis );
	}
}

/*
================
G_SetFixedLink

Drive the entity from its stored relative transform.  Mode 0 takes the whole
transform, 1 takes the origin plus the yaw, 2 takes the origin only.
================
*/
void G_SetFixedLink( gentity_t *ent, int mode ) {
	tagInfo_t    *tagInfo;
	vec3_t parentAxis[4];
	vec3_t linkedAxis[4];

	G_CalcTagParentAxis( ent, parentAxis );
	tagInfo = ent->tagInfo;

	switch ( mode ) {
	case 0:
		MatrixMultiply43( tagInfo->axis, parentAxis, linkedAxis );
		VectorCopy( linkedAxis[3], ent->r.currentOrigin );
		AxisToAngles( linkedAxis, ent->r.currentAngles );
		break;
	case 1:
		MatrixMultiply43( tagInfo->axis, parentAxis, linkedAxis );
		VectorCopy( linkedAxis[3], ent->r.currentOrigin );
		ent->r.currentAngles[1] = vectoyaw( linkedAxis[0] );
		break;
	case 2:
		MatrixTransformVector43( tagInfo->axis[3], (const float *)parentAxis, linkedAxis[3] );
		VectorCopy( linkedAxis[3], ent->r.currentOrigin );
		break;
	}
}

/*
================
G_SetPlayerFixedLink

A player linked with playerLinkTo(): the origin follows the link, and the
view turns with the parent by the fraction the script asked for.
================
*/
void G_SetPlayerFixedLink( gentity_t *ent ) {
	vec3_t parentAxis[4];
	vec3_t linkedAxis[4];
	vec3_t angles;
	vec3_t deltaAngles;
	vec3_t viewOffset;
	vec3_t origin;

	G_CalcTagParentAxis( ent, parentAxis );
	MatrixMultiply43( ent->tagInfo->axis, parentAxis, linkedAxis );
	AxisToAngles( linkedAxis, angles );

	deltaAngles[0] = AngleSubtract( angles[0], ent->client->prevLinkAngles[0] );
	deltaAngles[1] = AngleSubtract( angles[1], ent->client->prevLinkAngles[1] );
	deltaAngles[2] = AngleSubtract( angles[2], ent->client->prevLinkAngles[2] );
	VectorCopy( angles, ent->client->prevLinkAngles );

	deltaAngles[0] *= ent->client->linkAnglesFrac[0];
	deltaAngles[1] *= ent->client->linkAnglesFrac[1];
	deltaAngles[2] *= ent->client->linkAnglesFrac[2];
	VectorAdd( ent->client->ps.linkAngles, deltaAngles, ent->client->ps.linkAngles );

	// the eye sits on the tag, the origin is the eye height below it
	VectorSet( viewOffset, 0, 0, ent->client->ps.viewHeightCurrent );
	MatrixTransformVector43( viewOffset, linkedAxis[0], origin );
	origin[2] -= ent->client->ps.viewHeightCurrent;

	G_SetOrigin( ent, origin );
	ent->s.pos.trType = TR_INTERPOLATE;
	trap_LinkEntity( ent );
}

/*
================
G_GeneralLink

Per-frame follow for a linked entity: recompute the world transform and push it
out through the trajectories so the clients interpolate it.
================
*/
void G_GeneralLink( gentity_t *ent ) {
	G_SetFixedLink( ent, 0 );

	G_SetOrigin( ent, ent->r.currentOrigin );
	G_SetAngle( ent, ent->r.currentAngles );

	ent->s.pos.trType = TR_INTERPOLATE;
	ent->s.apos.trType = TR_INTERPOLATE;

	trap_LinkEntity( ent );
}

void Think_GeneralLink( gentity_t *ent ) {
	ent->nextthink = level.time + 50;

	if ( ent->tagInfo ) {
		G_GeneralLink( ent );
	}
}

void G_SafeDObjFree( gentity_t *ent ) {
	trap_SafeDObjFree( ent->s.number, qfalse );
}

int G_DObjUpdateServerTime( gentity_t *ent, int stopOnNotetrack ) {
	return trap_DObjUpdateServerTime( ent, 0.05f, stopOnNotetrack );
}

/*
================
G_DObjSetLocalTagInternal

Overwrite one bone of the pose with an explicit origin/angles.
================
*/
void G_DObjSetLocalTagInternal( gentity_t *ent, const vec3_t origin, const vec3_t angles,
								int boneIndex ) {
	DObjAnimMat *rotTrans;
	float roll;
	vec4_t yaw;
	vec4_t pitch;
	vec4_t rollQuat;
	vec4_t pitchYaw;

	rotTrans = &trap_DObjGetRotTransArray( ent )[boneIndex];

	YawToQuaternion( yaw, angles[1] );
	PitchToQuaternion( pitch, angles[0] );
	roll = angles[2];
	RollToQuaternion( roll, rollQuat );

	QuatMultiply( pitch, yaw, pitchYaw );
	QuatMultiply( rollQuat, pitchYaw, rotTrans->quat );

	rotTrans->weight = 0.0f;
	VectorCopy( origin, rotTrans->trans );
}

qboolean G_DObjSetLocalBoneIndex( gentity_t *ent, int *partBits, int boneIndex,
								  const vec3_t origin, const vec3_t angles ) {
	if ( !trap_DObjSetRotTransIndex( ent, partBits, boneIndex ) ) {
		return qfalse;
	}

	G_DObjSetLocalTagInternal( ent, origin, angles, boneIndex );

	return qtrue;
}

qboolean G_DObjSetLocalTag( gentity_t *ent, int *partBits, const char *tagName,
							const vec3_t origin, const vec3_t angles ) {
	int boneIndex;

	boneIndex = trap_DObjGetBoneIndex( ent, tagName );
	if ( boneIndex < 0 ) {
		return qfalse;
	}

	if ( !trap_DObjSetRotTransIndex( ent, partBits, boneIndex ) ) {
		return qfalse;
	}

	G_DObjSetLocalTagInternal( ent, origin, angles, boneIndex );

	return qtrue;
}

qboolean G_DObjSetControlTagAngles( gentity_t *ent, int *partBits, const char *tagName,
									const vec3_t angles ) {
	int boneIndex;

	boneIndex = trap_DObjGetBoneIndex( ent, tagName );
	if ( boneIndex < 0 ) {
		return qfalse;
	}

	if ( !trap_DObjSetControlRotTransIndex( ent, partBits, boneIndex ) ) {
		return qfalse;
	}

	G_DObjSetLocalTagInternal( ent, vec3_origin, angles, boneIndex );

	return qtrue;
}

void G_DObjCalcPose( gentity_t *ent ) {
	int partBits[4];

	memset( partBits, 255, sizeof( partBits ) );

	if ( trap_DObjCreateSkelForBones( ent, partBits ) ) {
		return;
	}

	trap_DObjCalcAnim( ent, partBits );
	if ( ent->controller ) {
		g_controllerFuncs[ent->controller]( ent, partBits );
	}
	trap_DObjCalcSkel( ent, partBits );
}

void G_DObjCalcBone( gentity_t *ent, int boneIndex ) {
	int partBits[4];

	if ( trap_DObjCreateSkelForBone( ent, boneIndex ) ) {
		return;
	}

	trap_DObjGetHierarchyBits( ent, boneIndex, partBits );
	trap_DObjCalcAnim( ent, partBits );
	if ( ent->controller ) {
		g_controllerFuncs[ent->controller]( ent, partBits );
	}
	trap_DObjCalcSkel( ent, partBits );
}

float *G_DObjGetLocalBoneIndexMatrix( gentity_t *ent, int boneIndex ) {
	G_DObjCalcBone( ent, boneIndex );

	return trap_DObjGetMatrixArray( ent ) + boneIndex * 16;
}

void G_DObjGetWorldBoneIndexMatrix( gentity_t *ent, int boneIndex, float *outMatrix ) {
	float *matrixArray;
	vec3_t entityAxis[4];

	G_DObjCalcBone( ent, boneIndex );
	matrixArray = trap_DObjGetMatrixArray( ent );

	AnglesToAxis( ent->r.currentAngles, entityAxis );
	VectorCopy( ent->r.currentOrigin, entityAxis[3] );
	DObjSkel2MatrixMultiply43( &matrixArray[boneIndex * 16], (float *)entityAxis, outMatrix );
}

float *G_DObjGetLocalTagMatrix( gentity_t *ent, const char *tagName ) {
	int boneIndex;

	boneIndex = trap_DObjGetBoneIndex( ent, tagName );
	if ( boneIndex < 0 ) {
		return NULL;
	}

	return G_DObjGetLocalBoneIndexMatrix( ent, boneIndex );
}

qboolean G_DObjGetWorldTagMatrix( gentity_t *ent, const char *tagName, float *outMatrix ) {
	int boneIndex;

	boneIndex = trap_DObjGetBoneIndex( ent, tagName );
	if ( boneIndex < 0 ) {
		return qfalse;
	}

	G_DObjGetWorldBoneIndexMatrix( ent, boneIndex, outMatrix );

	return qtrue;
}

/*
=============
G_Find

Searches all active entities for the next one that holds
the matching const string at fieldofs (use the FOFS() macro) in the structure.

Searches beginning at the entity after from, or the beginning if NULL
NULL will be returned if the end of the list is reached.
=============
*/
gentity_t *G_Find( gentity_t *from, int fieldofs, unsigned short match ) {
	unsigned short s;

	if ( !from ) {
		from = g_entities;
	} else {
		from++;
	}

	for ( ; from < &g_entities[level.num_entities] ; from++ ) {
		if ( !from->inuse ) {
			continue;
		}
		s = *( unsigned short * )( (byte *)from + fieldofs );
		if ( !s ) {
			continue;
		}
		if ( s == match ) {
			return from;
		}
	}

	return NULL;
}

/*
=============
G_PickTarget

Selects a random entity from among the targets
=============
*/
gentity_t *G_PickTarget( unsigned short targetname ) {
	gentity_t   *ent = NULL;
	int num_choices = 0;
	gentity_t   *choice[MAXCHOICES];

	if ( !targetname ) {
		return NULL;
	}

	while ( 1 ) {
		ent = G_Find( ent, FOFS( targetname ), targetname );
		if ( !ent ) {
			break;
		}
		choice[num_choices++] = ent;
		if ( num_choices == MAXCHOICES ) {
			break;
		}
	}

	if ( !num_choices ) {
		G_Printf( "G_PickTarget: target %s not found\n", SL_ConvertToString( targetname ) );
		return NULL;
	}

	return choice[rand() % num_choices];
}

/*
=============
VectorToString

This is just a convenience function
for printing vectors
=============
*/
char *vtos( const vec3_t v ) {
	static int index;
	static char str[8][32];
	char    *s;

	// use an array so that multiple vtos won't collide
	s = str[index];
	index = ( index + 1 ) & 7;

	Com_sprintf( s, 32, "(%i %i %i)", (int)v[0], (int)v[1], (int)v[2] );

	return s;
}

char *vtosf( const vec3_t v ) {
	static int index;
	static char str[8][64];
	char    *s;

	s = str[index];
	index = ( index + 1 ) & 7;

	Com_sprintf( s, 64, "(%f %f %f)", v[0], v[1], v[2] );

	return s;
}

/*
===============
G_SetMovedir

The editor only specifies a single value for angles (yaw),
but we have special constants to generate an up or down direction.
Angles will be cleared, because it is being used to represent a direction
instead of an orientation.
===============
*/
static vec3_t VEC_UP        = { 0, -1, 0 };
static vec3_t MOVEDIR_UP    = { 0, 0, 1 };
static vec3_t VEC_DOWN      = { 0, -2, 0 };
static vec3_t MOVEDIR_DOWN  = { 0, 0, -1 };

void G_SetMovedir( vec3_t angles, vec3_t movedir ) {
	if ( VectorCompare( angles, VEC_UP ) ) {
		VectorCopy( MOVEDIR_UP, movedir );
	} else if ( VectorCompare( angles, VEC_DOWN ) ) {
		VectorCopy( MOVEDIR_DOWN, movedir );
	} else {
		AngleVectors( angles, movedir, NULL, NULL );
	}

	VectorClear( angles );
}

void G_InitGentity( gentity_t *e ) {
	e->inuse = qtrue;
	Scr_SetString( &e->classname, scr_const.noclass );
	e->s.number = e - g_entities;
	e->r.ownerNum = ENTITYNUM_NONE;
	e->r.eventFlags = 0;
	e->r.eventTime = 0;
	e->anglelerprate = 540.0f;
}

/*
=================
G_Spawn

Either finds a free entity, or allocates a new one.

  The slots from 0 to MAX_CLIENTS-1 are always reserved for clients, and will
never be used by anything else.

Try to avoid reusing an entity that was recently freed, because it
can cause the client to think the entity morphed into something else
instead of being removed and recreated, which can cause interpolated
angles and bad trails.
=================
*/
gentity_t *G_Spawn( void ) {
	gentity_t   *e;
	int i;

	if ( !level.firstFreeEnt ) {
		if ( level.num_entities == MAX_GENTITIES - 2 ) {
			for ( i = 0 ; i < level.num_entities ; i++ ) {
				G_Printf( "%4i: '%s', origin: %f %f %f\n", i,
						  g_entities[i].classname ? SL_ConvertToString( g_entities[i].classname ) : "",
						  g_entities[i].r.currentOrigin[0],
						  g_entities[i].r.currentOrigin[1],
						  g_entities[i].r.currentOrigin[2] );
			}
			G_Error( "G_Spawn: no free entities" );
		}

		e = &level.gentities[level.num_entities];
		level.num_entities++;
		trap_LocateGameData( level.gentities, level.num_entities, sizeof( gentity_t ),
							 level.clients, sizeof( gclient_t ) );
	} else {
		e = level.firstFreeEnt;
		level.firstFreeEnt = level.firstFreeEnt->nextFree;
		if ( !level.firstFreeEnt ) {
			level.lastFreeEnt = NULL;
		}
		e->nextFree = NULL;
	}

	G_InitGentity( e );

	return e;
}

void G_FreeEntityRefs( gentity_t *ent ) {
	gentity_t   *e;
	turretInfo_t *turret;
	actor_t     *actor;
	int entnum;
	int i;

	entnum = ent->s.number;

	for ( i = 0 ; i < level.num_entities ; i++ ) {
		e = &g_entities[i];
		if ( !e->inuse ) {
			continue;
		}
		turret = e->pTurretInfo;
		if ( turret ) {
			if ( turret->manualTarget == ent ) {
				turret->manualTarget = NULL;
			}
			if ( turret->target == ent ) {
				turret->target = NULL;
			}
			if ( turret->targetSentient == ent->sentient ) {
				turret->targetSentient = NULL;
			}
		}
		if ( e->parent == ent ) {
			e->parent = NULL;
		}
		if ( e->r.ownerNum == entnum ) {
			e->r.ownerNum = ENTITYNUM_NONE;
		}
		if ( e->s.groundEntityNum == entnum ) {
			e->s.groundEntityNum = ENTITYNUM_NONE;
		}
	}

	for ( i = 0 ; i < MAX_ACTORS ; i++ ) {
		actor = &level.actors[i];
		if ( actor->iUseTime < 0 ) {
			continue;
		}
		if ( actor->pPileUpEnt == ent ) {
			actor->pPileUpActor = NULL;
			actor->pPileUpEnt = NULL;
		}
	}

	for ( i = 0 ; i < MAX_CLIENTS_SP ; i++ ) {
		e = &g_entities[i];
		if ( !e->inuse ) {
			continue;
		}
		if ( e->client->pLookatEnt == ent ) {
			e->client->pLookatEnt = NULL;
		}
	}

	G_FreeVehicleRefs( ent );
}

void G_EntUnlinkFree( gentity_t *ent ) {
	if ( ent->scripted ) {
		MT_Free( ent->scripted, sizeof( animscripted_t ) );
		ent->scripted = NULL;
	}

	G_EntUnlink( ent );
}

void G_FreeEntity( gentity_t *ent ) {
	XAnimTree   *tree;
	actor_t     *actor;
	sentient_t  *sentient;
	int useCount;

	if ( ent->flags & FL_DYNAMICPATH ) {
		Path_ConnectPathsForEntity( ent );
	}

	G_EntUnlinkFree( ent );
	while ( ent->tagChildren ) {
		G_EntUnlinkFree( ent->tagChildren );
	}

	trap_UnlinkEntity( ent );       // unlink from world
	trap_SafeDObjFree( ent->s.number, qfalse );

	// the anim tree may still be in use this frame
	if ( ent->pAnimTree ) {
		G_DelayFreeAnimTree( ent->pAnimTree );
		ent->pAnimTree = NULL;
	} else {
		tree = G_GetEntAnimTree( ent );
		if ( tree ) {
			G_DelayClearAnimTree( tree );
		}
	}

	if ( ent->actor ) {
		Actor_Free( ent->actor );
	}

	if ( ent->sentient ) {
		Sentient_Free( ent->sentient );
	} else {
		G_FreeEntityRefs( ent );

		for ( actor = Actor_FirstActor( -1 ) ; actor ; actor = Actor_NextActor( actor, -1 ) ) {
			if ( actor->pTurret == ent ) {
				if ( actor->pTurret && &g_entities[actor->pTurret->r.ownerNum] == actor->ent ) {
					Actor_DetachTurret( actor );
				}
				actor->pTurret = NULL;
			}
			if ( actor->pGrenade == ent ) {
				actor->pGrenade = NULL;
			}
		}

		for ( sentient = Sentient_FirstSentient( -1 ) ; sentient ; sentient = Sentient_NextSentient( sentient, -1 ) ) {
			if ( sentient->pGoalEnt == ent ) {
				sentient->pGoalEnt = NULL;
			}
		}
	}

	if ( ent->s.eType == ET_ACTOR_CORPSE ) {
		ActorCorpse_Free( ent );
	}

	if ( ent->pTurretInfo ) {
		G_FreeTurret( ent );
	}

	if ( ent->scr_vehicle ) {
		G_FreeVehicle( ent );
	}

	Scr_FreeEntity( ent );

	useCount = ent->s.useCount;

	memset( ent, 0, sizeof( gentity_t ) );

	if ( ent - level.gentities >= MAX_CLIENTS_SP ) {
		if ( level.lastFreeEnt ) {
			level.lastFreeEnt->nextFree = ent;
		} else {
			level.firstFreeEnt = ent;
		}
		level.lastFreeEnt = ent;
		ent->nextFree = NULL;
	}

	ent->s.useCount = useCount + 1;
}

/*
=================
G_TempEntity

Spawns an event entity that will be auto-removed
The origin will be snapped to save net bandwidth, so care
must be taken if the origin is right on a surface (snap towards start vector first)
=================
*/
gentity_t *G_TempEntity( const vec3_t origin, int event ) {
	gentity_t   *e;
	vec3_t snapped;

	e = G_Spawn();
	e->s.eType = ET_EVENTS + event;

	Scr_SetString( &e->classname, scr_const.tempEntity );
	e->r.eventFlags = FREE_AFTER_EVENT;
	e->r.eventTime = level.time;

	VectorCopy( origin, snapped );
	G_SetOrigin( e, snapped );

	trap_LinkEntity( e );

	return e;
}

void G_AddPredictableEvent( gentity_t *ent, int event, int eventParm ) {
	if ( !ent->client ) {
		return;
	}

	BG_AddPredictableEventToPlayerstate( event, eventParm, &ent->client->ps );
}

/*
===============
G_AddEvent

Adds an event+parm and twiddles the event counter
===============
*/
void G_AddEvent( gentity_t *ent, int event, int eventParm ) {
	// clients need to add the event in playerState_t instead of entityState_t
	if ( ent->client ) {
		ent->client->ps.events[ent->client->ps.eventSequence & 3] = (byte)event;
		ent->client->ps.eventParms[ent->client->ps.eventSequence & 3] = (byte)eventParm;
		ent->client->ps.eventSequence++;
	} else {
		ent->s.events[ent->s.eventSequence & 3] = event;
		ent->s.eventParms[ent->s.eventSequence & 3] = eventParm;
		ent->s.eventSequence++;
	}

	ent->r.eventTime = level.time;
}

/*
===============
G_RegisterSoundWait

The entity is notified with notifyString when the sound alias ends.  A new
wait replaces an older one, which must be stoppable unless the same notify
is asked for again.
===============
*/
void G_RegisterSoundWait( gentity_t *ent, int index, unsigned short notifyString, int stoppable ) {
	char aliasName[MAX_STRING_CHARS];
	char oldAliasName[MAX_STRING_CHARS];
	const char *targetname;

	if ( ent->snd_wait.notifyString ) {
		Scr_NotifyNum( ent->s.number, SCR_CLASS_ENTITY, ent->snd_wait.notifyString, 0 );
		if ( !ent->snd_wait.stoppable || !stoppable ) {
			trap_GetConfigstring( CS_SOUNDS + ent->snd_wait.index, oldAliasName, sizeof( oldAliasName ) );
			trap_GetConfigstring( CS_SOUNDS + index, aliasName, sizeof( aliasName ) );
			if ( ent->targetname ) {
				targetname = SL_ConvertToString( ent->targetname );
			} else {
				targetname = "<undefined>";
			}
			Scr_Error( va( "issued a second playsound with notification string before the first finished on entity %i classname %s targetname %s location %g %g %g old string %s alias %s at time %i new string %s alias %s at time %i\n",
						   ent->s.number, SL_ConvertToString( ent->classname ), targetname,
						   ent->r.currentOrigin[0], ent->r.currentOrigin[1], ent->r.currentOrigin[2],
						   SL_ConvertToString( ent->snd_wait.notifyString ), oldAliasName, ent->snd_wait.basetime,
						   SL_ConvertToString( notifyString ), aliasName, level.time ) );
		}
	}

	Scr_SetString( &ent->snd_wait.notifyString, notifyString );
	ent->snd_wait.index = index;
	ent->snd_wait.basetime = level.time;
	ent->snd_wait.duration = -1;
	ent->snd_wait.stoppable = stoppable;
}

void G_PlaySoundAliasAtPoint( const vec3_t origin, byte alias ) {
	gentity_t   *te;

	if ( !alias ) {
		return;
	}

	te = G_TempEntity( origin, EV_SOUND_ALIAS );
	te->s.eventParm = alias;
}

void G_PlaySoundAliasWithNotify( gentity_t *ent, byte alias, unsigned short notifyString, int stoppable ) {
	if ( !alias ) {
		return;
	}

	if ( !notifyString ) {
		G_AddEvent( ent, EV_SOUND_ALIAS, alias );
		return;
	}

	G_AddEvent( ent, EV_SOUND_ALIAS_NOTIFY, alias );
	G_RegisterSoundWait( ent, alias, notifyString, stoppable );
}

void G_PlaySoundAlias( gentity_t *ent, byte alias ) {
	if ( !alias ) {
		return;
	}

	G_AddEvent( ent, EV_SOUND_ALIAS, alias );
}

//==============================================================================

/*
================
G_SetOrigin

Sets the pos trajectory for a fixed position
================
*/
void G_SetOrigin( gentity_t *ent, const vec3_t origin ) {
	VectorCopy( origin, ent->s.pos.trBase );
	ent->s.pos.trType = TR_STATIONARY;
	ent->s.pos.trTime = 0;
	ent->s.pos.trDuration = 0;
	VectorClear( ent->s.pos.trDelta );

	VectorCopy( origin, ent->r.currentOrigin );
}

void G_SetAngle( gentity_t *ent, const vec3_t angles ) {
	VectorCopy( angles, ent->s.apos.trBase );
	ent->s.apos.trType = TR_STATIONARY;
	ent->s.apos.trTime = 0;
	ent->s.apos.trDuration = 0;
	VectorClear( ent->s.apos.trDelta );

	VectorCopy( angles, ent->r.currentAngles );
}

void G_SetConstString( unsigned short *dest, const char *string ) {
	Scr_SetString( dest, 0 );
	*dest = SL_GetString( string, 0 );
}

const char *G_GetEntityTypeName( gentity_t *ent ) {
	return entityTypeNames[ent->s.eType];
}

void G_DelayFreeAnimTree( XAnimTree *tree ) {
	if ( level.delayFreeAnimTreeSize >= sizeof( level.delayFreeAnimTree ) / sizeof( level.delayFreeAnimTree[0] ) ) {
		Com_Error( ERR_DROP, "\x15level.delayFreeAnimTree size exceeded" );
	}
	level.delayFreeAnimTree[level.delayFreeAnimTreeSize++] = tree;
}

void G_DelayClearAnimTree( XAnimTree *tree ) {
	if ( level.delayClearAnimTreeSize >= sizeof( level.delayClearAnimTree ) / sizeof( level.delayClearAnimTree[0] ) ) {
		Com_Error( ERR_DROP, "\x15level.delayClearAnimTree size exceeded" );
	}
	level.delayClearAnimTree[level.delayClearAnimTreeSize++] = tree;
}

/*
================
G_CleanupAnimTrees

End of frame: free and clear the anim trees released during it.
================
*/
void G_CleanupAnimTrees( void ) {
	XAnimTree *tree;
	int i;

	for ( i = 0 ; i < level.delayFreeAnimTreeSize ; i++ ) {
		tree = level.delayFreeAnimTree[i];
		trap_XAnimClearTree( tree );
		trap_XAnimFreeSmallTree( tree );
	}
	level.delayFreeAnimTreeSize = 0;

	for ( i = 0 ; i < level.delayClearAnimTreeSize ; i++ ) {
		trap_XAnimClearTree( level.delayClearAnimTree[i] );
	}
	level.delayClearAnimTreeSize = 0;
}
