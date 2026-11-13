#include <float.h>
#include <malloc.h>

extern "C" {
#include "../qcommon/qcommon.h"
}

#include "xanim_local.h"
#include "../script/scr_local.h"

struct XModelSurfsData_s;
extern "C" void XModelOptimize( struct XModelSurfsData_s *modelSurfs, void *( *alloc )( int size ) );

typedef struct XStripInfo_s {
	int             stripCount;
	const unsigned char  *stripVertexCounts;
	const unsigned short *stripIndices;
} XStripInfo;

typedef struct XModelConfigEntry {
	char            filename[1024];
	float           dist;
} XModelConfigEntry;

typedef struct XModelConfig {
	XModelConfigEntry entries[3];
	float           mins[3];
	float           maxs[3];
	int             collLod;
} XModelConfig;

#define XMODEL_ASSET_VERSION    14
#define XMODEL_LOD_COUNT        3
#define XMODEL_MAX_BONES        127
#define XMODEL_NO_SINGLE_BONE   (-1)

#define XMODEL_BONE_MATRIX_SHIFT    6

/* the default model */
typedef struct XModelDefault {
	XModelPartNameTable         partNameTable;
	XBoneHierarchy     hierarchy;
	XSurface                    surfaces[1];
	XSurface                   *surfacePtrs[1];
	XModelInfo                  collision;
	XModelPartsData             modelParts;
	XModelSurfsData             modelSurf;
	XBoneInfo              boneInfo;
	XModel                      modelEntry;
	XModelParts            partsEntry;
	XModelSurfs                 surfsEntry;
	XSurfaceRigidVert           rigidVerts[3];
	float                       texCoords[3][2];
	unsigned short              unreferenced;
	unsigned short              triangle[3];
	unsigned char               partClassification[1];
	unsigned short              surfNames[1];
} XModelDefault;

extern "C" {
XModelDefault               g_default;
}


extern "C" {
float                           g_testLodDist;
unsigned char                   g_bUseTestLods;
int                             xmodel_animCheck;
int                             g_EnforceExist = 1;        /* cl_xmodelcheck, latched */
XModelLodInfo                   g_testLods[XMODEL_LOD_COUNT];
}

static XModelSurfsData         *xmodel_surfsCloneList;

void XModelExpandQuatToAxis( float *quat );

void XModelEnforceExist( int enforce ) {
	g_EnforceExist = enforce;
}

int XModelBad( const XModel *model ) {
	return model->info == &g_default.collision;
}

void XModelSetOptimize( int result ) {
	xmodel_animCheck=result;
}

void ReadQuat( const short *packed, short *out ) {
	int x, y, z;
	int lenSq;
	short w;

	out[0] = LittleShort( packed[0] );
	out[1] = LittleShort( packed[1] );
	out[2] = LittleShort( packed[2] );
	x = out[0];
	y = out[1];
	z = out[2];
	lenSq = 1073676289 - z * z - y * y - x * x;
	if ( lenSq > 0 )
		w = (short)floor( sqrt( (double)lenSq ) + 0.5 );
	else
		w = 0;
	out[3] = w;
	if ( 0 ) XModelBad( 0 );
}

void ReadQuat2( short *packed, short *out ) {
	short x = LittleShort( packed[0] );
	int lenSq;
	short w;

	out[0] = x;
	lenSq = 1073676289 - x * x;
	if ( lenSq > 0 )
		w = (short)floor( sqrt( (double)lenSq ) + 0.5 );
	else
		w = 0;
	out[1] = w;
	if ( 0 ) XModelBad( 0 );
}

__inline void XModelExpandQuatToAxis( float *quat ) {
	float x2, y2, z2;
	float lengthSq, scale, xx, yy, zz, x, y, xy, zw;
	float xz, xw, yz, yw;

	x2 = quat[0] * quat[0];
	y2 = quat[1] * quat[1];
	z2 = quat[2] * quat[2];
	lengthSq = quat[3] * quat[3] + z2 + y2 + x2;
	if ( lengthSq != 0.0f ) {
		scale = 2.0f / lengthSq;
		xx = x2 * scale;
		yy = scale * y2;
		zz = scale * z2;
		x  = scale * quat[0];
		xy = x * quat[1];
		xz = (float)(x * quat[2]);
		xw = (float)(x * quat[3]);
		y  = scale * quat[1];
		yz = (float)(y * quat[2]);
		yw = (float)(y * quat[3]);
		zw = quat[3] * quat[2] * scale;

		quat[0]  = (float)(1.0f - (zz + yy));
		quat[1]  = (float)(zw + xy);
		quat[2]  = xz - yw;
		quat[4]  = (float)(xy - zw);
		quat[5]  = (float)(1.0f - (zz + xx));
		quat[6]  = yz + xw;
		quat[8]  = yw + xz;
		quat[9]  = yz - xw;
		quat[10] = (float)(1.0f - (yy + xx));
	} else {
		quat[0]  = 1.0f; quat[1] = 0.0f; quat[2]  = 0.0f;
		quat[4]  = 0.0f; quat[5] = 1.0f; quat[6]  = 0.0f;
		quat[8]  = 0.0f; quat[9] = 0.0f; quat[10] = 1.0f;
	}
}

void XModelSurfsFree( fileData_t *file ) {
	(void)file;
}

void XModelPartsFree( fileData_t *file ) {
	const XModelPartNameTable *table =
		((XModelPartsData *)file->data)->hierarchy->names;
	const unsigned short *handles = table->handles;
	int count = table->count;
	int i;

	for ( i = 0; i < count; ++i )
		SL_RemoveRefToString( handles[i] );
}

void XModelFree( fileData_t *file ) {
	XModelInfo *info = (XModelInfo *)file->data;
	int lodIndex;
	int i;

	for ( lodIndex = 0; lodIndex < XMODEL_LOD_COUNT; ++lodIndex ) {
		if ( !info->lodInfo[lodIndex].surfNames )
			continue;
		for ( i = 0; i < info->lodInfo[lodIndex].numsurfs; ++i )
			SL_RemoveRefToString( info->lodInfo[lodIndex].surfNames[i] );
		info->lodInfo[lodIndex].surfNames = 0;
	}
}

static void ReadBlend( XSurface *surface, XSimpleBlendInfo *blend,
                       char *&pos ) {
	short boneIndex;

	boneIndex = LittleShort( *(const short *)pos );

	((unsigned char *)surface->partBits)[boneIndex >> 3] |=
		(unsigned char)(1u << (boneIndex & 7));
	blend->boneOffset = (unsigned int)(boneIndex << XMODEL_BONE_MATRIX_SHIFT);

	pos += 2;
	blend->offset[0] = LittleFloat( *(const float *)pos ); pos += 4;
	blend->offset[1] = LittleFloat( *(const float *)pos ); pos += 4;
	blend->offset[2] = LittleFloat( *(const float *)pos ); pos += 4;
}

static void XSurfaceUnstrip( XStripInfo *strips, unsigned short *triangleIndices ) {
	unsigned short (*triangles)[3]=(unsigned short (*)[3])triangleIndices;
	const unsigned short *stripIndex=strips->stripIndices;
	unsigned short vertices[3];
	int strip;
	for ( strip=0;strip<strips->stripCount;++strip ) {
		int vertexCount=strips->stripVertexCounts[strip];
		int stripVertex;
		vertices[0]=stripIndex[0];vertices[1]=stripIndex[1];vertices[2]=stripIndex[2];stripIndex+=3;
		if ( vertices[0]!=vertices[1]&&vertices[0]!=vertices[2]&&vertices[1]!=vertices[2] ) {(*triangles)[0]=vertices[0];(*triangles)[1]=vertices[1];(*triangles)[2]=vertices[2];++triangles;}
		for ( stripVertex=3;stripVertex<vertexCount; ) {
			vertices[0]=vertices[2];vertices[2]=*stripIndex++;
			if ( vertices[0]!=vertices[1]&&vertices[0]!=vertices[2]&&vertices[1]!=vertices[2] ) {(*triangles)[0]=vertices[0];(*triangles)[1]=vertices[1];(*triangles)[2]=vertices[2];++triangles;}
			if ( ++stripVertex>=vertexCount )break;
			vertices[1]=vertices[2];vertices[2]=*stripIndex++;
			if ( vertices[0]!=vertices[1]&&vertices[0]!=vertices[2]&&vertices[1]!=vertices[2] ) {(*triangles)[0]=vertices[0];(*triangles)[1]=vertices[1];(*triangles)[2]=vertices[2];++triangles;}
			++stripVertex;
		}
	}
}

static void XModelReadSurface( XSurface *surface, char *&pos,
                               XModelAllocFn alloc ) {
	int singleBoneIndex;
	int weightedPointCount;
#ifdef SINGLEPLAYER
	int compactWeightedVertexCount;
#else
	short compactWeightedVertexCount;
#endif
	int totalStripIndices;
	int stripScan;
	unsigned short *stripIndexOut;
	unsigned char *blendCursor;
	XSurfaceRigidVert *rigidVertex;
	float (*texCoords)[2];
	XBlendInfo *weighted;
	XStripInfo strips;
	short triangleAllocCount;
	int i;
	int j;

	surface->tileMode = *pos;              pos += 1;
	surface->vertCount = LittleShort( *(const short *)pos );   pos += 2;
	surface->triCount = LittleShort( *(const short *)pos ); pos += 2;
	strips.stripCount = LittleShort( *(const short *)pos );             pos += 2;
	singleBoneIndex = LittleShort( *(const short *)pos );        pos += 2;

	Com_Memset( surface->partBits, 0, 16 );

	if ( singleBoneIndex == XMODEL_NO_SINGLE_BONE ) {
		weightedPointCount = LittleShort( *(const short *)pos );         pos += 2;
		compactWeightedVertexCount = LittleShort( *(const short *)pos ); pos += 2;
		surface->boneOffset = XMODEL_NO_SINGLE_BONE;
		surface->verts =
#ifdef SINGLEPLAYER
			alloc( 4 * (9 * surface->vertCount - compactWeightedVertexCount) );
#else
			alloc( 4 * (9 * (int)surface->vertCount - (int)compactWeightedVertexCount) );
#endif
		surface->weightedPoints =
			(XBlendInfo *)alloc( (int)weightedPointCount * sizeof( XBlendInfo ) );
		surface->texCoords = (float (*)[2])alloc( 8 * (int)surface->vertCount );
	} else {
		surface->boneOffset =
			(short)(singleBoneIndex << XMODEL_BONE_MATRIX_SHIFT);
		((unsigned char *)surface->partBits)[singleBoneIndex >> 3] |=
			(unsigned char)(1u << (singleBoneIndex & 7));
		weightedPointCount = 0;
		surface->verts = alloc( 24 * (int)surface->vertCount );
		surface->weightedPoints = 0;
		surface->texCoords = (float (*)[2])alloc( 8 * (int)surface->vertCount );
	}

	totalStripIndices = 0;
	stripScan = 0;
	for ( j = 0; j < strips.stripCount; ++j ) {
		unsigned char n = pos[stripScan];

		totalStripIndices += n;
		stripScan += 1 + 2 * (int)n;
	}

	strips.stripVertexCounts = (unsigned char *)alloca( (size_t)strips.stripCount );
	strips.stripIndices = (unsigned short *)alloca( (size_t)(2 * totalStripIndices) );

	stripIndexOut = (unsigned short *)strips.stripIndices;
	for ( j = 0; j < strips.stripCount; ++j ) {
		unsigned char n = *pos;

		((unsigned char *)strips.stripVertexCounts)[j] = n;
		pos += 1;
		memcpy( stripIndexOut, pos, (size_t)(2 * (int)n) );
		pos += 2 * (int)n;
		stripIndexOut += n;
	}

	blendCursor = (unsigned char *)surface->verts;
	texCoords   = surface->texCoords;
	for ( i = 0; i < surface->vertCount; ++i ) {
		XVertexInfo *vert = (XVertexInfo *)blendCursor;

		vert->normal[0] = LittleFloat( *(const float *)pos ); pos += 4;
		vert->normal[1] = LittleFloat( *(const float *)pos ); pos += 4;
		vert->normal[2] = LittleFloat( *(const float *)pos ); pos += 4;
		(*texCoords)[0] = LittleFloat( *(const float *)pos ); pos += 4;
		(*texCoords)[1] = LittleFloat( *(const float *)pos ); pos += 4;

		if ( singleBoneIndex == XMODEL_NO_SINGLE_BONE ) {
			vert->numWeights = LittleShort( *(const short *)pos ); pos += 2;

			ReadBlend( surface, &vert->blend, pos );

			if ( vert->numWeights ) {
				vert->boneWeight = LittleFloat( *(const float *)pos ); pos += 4;
				blendCursor += 36;
			} else {
				blendCursor += 32;
			}
			++texCoords;
		} else {
			rigidVertex = (XSurfaceRigidVert *)blendCursor;
			rigidVertex->offset[0] = LittleFloat( *(const float *)pos ); pos += 4;
			rigidVertex->offset[1] = LittleFloat( *(const float *)pos ); pos += 4;
			rigidVertex->offset[2] = LittleFloat( *(const float *)pos ); pos += 4;
			blendCursor += 24;
			++texCoords;
		}
	}

	weighted = surface->weightedPoints;
	for ( i = 0; i < weightedPointCount; ++i ) {
		ReadBlend( surface, &weighted->blend, pos );
		weighted->boneWeight = LittleFloat( *(const float *)pos );
		pos += 4;
		++weighted;
	}

	triangleAllocCount=surface->triCount;
	if ( (triangleAllocCount & 1)!=0 ) {
		surface->triCount=++triangleAllocCount;
		surface->triIndices=(unsigned short (*)[3])alloc( 6*(int)triangleAllocCount );
		XSurfaceUnstrip( &strips, surface->triIndices[0] );
		surface->triIndices[surface->triCount-1][0]=surface->triIndices[surface->triCount-2][2];
		surface->triIndices[surface->triCount-1][1]=surface->triIndices[surface->triCount-2][2];
		surface->triIndices[surface->triCount-1][2]=surface->triIndices[surface->triCount-2][2];
	} else {
		surface->triIndices=(unsigned short (*)[3])alloc( 6*(int)triangleAllocCount );
		XSurfaceUnstrip( &strips, surface->triIndices[0] );
	}
}

static void XModelCreateDefaultSurface( XSurface *surface ) {
	XSurfaceRigidVert *verts;
	float (*texCoords)[2];
	int i;

	surface->triCount = 1;
	surface->vertCount = 3;
	Com_Memset( surface->partBits, 0, 16 );
	surface->verts = g_default.rigidVerts;
	surface->texCoords = g_default.texCoords;
	surface->boneOffset = 0;
	surface->weightedPoints = 0;
	surface->triIndices = (unsigned short (*)[3])g_default.triangle;
	g_default.triangle[0] = 0;
	g_default.triangle[1] = 1;
	g_default.triangle[2] = 2;

	verts = (XSurfaceRigidVert *)surface->verts;
	texCoords = surface->texCoords;
	for ( i = 0; i < surface->vertCount; ++i ) {
		verts->normal[0] = 1.0f;
		verts->normal[1] = 0.0f;
		verts->normal[2] = 0.0f;
		(*texCoords)[0] = 0.0f;
		(*texCoords)[1] = 0.0f;
		verts->offset[0] = 0.0f;
		verts->offset[1] = 0.0f;
		verts->offset[2] = 0.0f;
		++verts;
		++texCoords;
	}
}

static XModelParts *XModelCreateDefaultParts( void ) {
	g_default.modelParts.quats = 0;
	g_default.modelParts.trans = 0;
	g_default.partClassification[0] = 0;
	g_default.partNameTable.handles[0] = 0;
	g_default.partNameTable.count = 1;
	g_default.partsEntry.freeData = 0;
	g_default.hierarchy.names = &g_default.partNameTable;
	g_default.modelParts.hierarchy = &g_default.hierarchy;
	g_default.modelParts.numRootBones = 1;
	g_default.modelParts.partClassification = g_default.partClassification;

	g_default.boneInfo.bounds[0][0] = -16.0f;
	g_default.boneInfo.bounds[0][1] = -16.0f;
	g_default.boneInfo.bounds[0][2] = -16.0f;
	g_default.boneInfo.bounds[1][0] =  16.0f;
	g_default.boneInfo.bounds[1][1] =  16.0f;
	g_default.boneInfo.bounds[1][2] =  16.0f;
	g_default.modelParts.boneInfo = &g_default.boneInfo;

	g_default.partsEntry.data = &g_default.modelParts;
	g_default.partsEntry.name = "DEFAULT";
	return &g_default.partsEntry;
}

static XModelSurfs *XModelCreateDefaultSurfs( void ) {
	g_default.modelSurf.surfaceCount = 1;
	g_default.surfacePtrs[0] = &g_default.surfaces[0];
	g_default.modelSurf.surfaces = g_default.surfacePtrs;
	XModelCreateDefaultSurface( &g_default.surfaces[0] );

	g_default.surfsEntry.surfs = &g_default.modelSurf;
	g_default.surfsEntry.freeData = 0;
	g_default.surfsEntry.name = "DEFAULT";
	return &g_default.surfsEntry;
}

void XModelCreateDefault( XModel *entry ) {
	int lodIndex;

	g_default.collision.parts = XModelCreateDefaultParts();

	for ( lodIndex = 0; lodIndex < XMODEL_LOD_COUNT; ++lodIndex ) {
		g_default.collision.lodInfo[lodIndex].surfs = 0;
		g_default.collision.lodInfo[lodIndex].filename = "";
		g_default.collision.lodInfo[lodIndex].dist = 0.0f;
		g_default.collision.lodInfo[lodIndex].numsurfs = 1;
		g_default.collision.lodInfo[lodIndex].surfNames = g_default.surfNames;
		memset( g_default.surfNames, 0, sizeof( g_default.surfNames ) );
	}

	g_default.collision.lodInfo[0].surfs = XModelCreateDefaultSurfs();
	entry->freeData = 0;
	entry->info = &g_default.collision;
	g_default.collision.numLods = 1;
	g_default.collision.collLod = 0;
}

XModel *XModelCreateDefault( void ) {
	XModelCreateDefault( &g_default.modelEntry );
	g_default.modelEntry.name = "DEFAULT";
	return &g_default.modelEntry;
}

static XModelSurfs *XModelSurfsCloneSurfs( const XModelSurfs *entry,
                                           XModelAllocFn alloc ) {
	XModelSurfsData *clone = (XModelSurfsData *)alloc( 12 );
	XModelSurfs *asset;

	clone->surfaceCount = entry->surfs->surfaceCount;
	clone->surfaces = (XSurface **)alloc( (int)clone->surfaceCount * sizeof( XSurface * ) );
	Com_Memcpy( clone->surfaces, entry->surfs->surfaces,
	            (int)clone->surfaceCount * sizeof( XSurface * ) );

	clone->next = xmodel_surfsCloneList;
	xmodel_surfsCloneList = clone;

	asset = (XModelSurfs *)alloc( 12 );
	asset->surfs = clone;
	asset->freeData = XModelSurfsFree;
	asset->name = entry->name;
	return asset;
}

XModelSurfs *XModelSurfsPrecache( const char *name, XModelAllocFn alloc ) {
	XModelSurfs *entry;
	void *fileBuffer;
	char *cursor;
	XModelSurfsData *surfs;
	XSurface *surfaces;
	int version;
	short surfaceCount;
	int i;
	char path[1024];

	entry = (XModelSurfs *)FS_GetDataForFile( "xmodelsurfs", name, "" );
	if ( !entry ) {
		if ( g_EnforceExist ) {
			Com_Error( ERR_DROP,
			           "\x15" "Cannot precache 'xmodelsurfs/%s'.\n"
			           "you may need to get latest and run converter to fix",
			           name );
			return 0;
		}
		Com_Printf( "ERROR: Cannot precache 'xmodelsurfs/%s'", name );
		return 0;
	}

	if ( entry->surfs )
		return XModelSurfsCloneSurfs( entry, alloc );

	sprintf( path, "xmodelsurfs/%s", name );
	if ( FS_ReadFile( path, &fileBuffer ) < 0 ) {
		Com_Error( ERR_DROP, "\x15" "Cannot find 'xmodelsurfs/%s'.", name );
		return 0;
	}

	cursor = (char *)fileBuffer;
	version = LittleShort( *(const short *)cursor );
	cursor += 2;
	if ( version != XMODEL_ASSET_VERSION ) {
		FS_FreeFile( fileBuffer );
		Com_Error( ERR_DROP,
		           "\x15" "xmodelsurfs '%s' out of date (version %d, expecting %d)",
		           name, version, XMODEL_ASSET_VERSION );
		return 0;
	}

	surfaceCount = LittleShort( *(const short *)cursor );
	cursor += 2;

	surfs = (XModelSurfsData *)alloc( 12 );
	surfs->surfaceCount = surfaceCount;
	surfs->surfaces = (XSurface **)alloc( (int)surfaceCount * sizeof( XSurface * ) );
	surfaces = (XSurface *)alloc( (int)surfaceCount * sizeof( XSurface ) );

	for ( i = 0; i < surfaceCount; ++i ) {
		surfs->surfaces[i] = &surfaces[i];
		XModelReadSurface( surfs->surfaces[i], cursor, alloc );
	}

	FS_FreeFile( fileBuffer );

	entry->surfs = surfs;
	entry->freeData = XModelSurfsFree;
	surfs->next = xmodel_surfsCloneList;
	xmodel_surfsCloneList = surfs;
	return entry;
}

XModelParts *XModelPartsPrecache( const char *name, XModelAllocFn alloc ) {
	XModelParts *entry;
	void *fileBuffer;
	char *cursor;
	XModelPartNameTable *table;
	unsigned short *names;
	XBoneHierarchy *slot;
	unsigned char *parentList;
	XModelPartsData *parts;
	XBoneInfo *partColls;
	short (*rotation)[4];
	float (*translation)[3];
	int version;
	short childPartCount;
	short rootPartCount;
	short totalPartCount;
	int i;
	vec3_t diff;
	char path[1024];

	entry = (XModelParts *)FS_GetDataForFile( "xmodelparts", name, "" );
	if ( !entry ) {
		if ( g_EnforceExist ) {
			Com_Error( ERR_DROP,
			           "\x15" "Cannot precache 'xmodelparts/%s'.\n"
			           "you may need to get latest and run converter to fix",
			           name );
			return 0;
		}
		Com_Printf( "ERROR: Cannot precache 'xmodelparts/%s'", name );
		return 0;
	}

	if ( entry->data )
		return entry;

	sprintf( path, "xmodelparts/%s", name );
	if ( FS_ReadFile( path, &fileBuffer ) < 0 ) {
		Com_Error( ERR_DROP, "\x15" "Cannot find 'xmodelparts/%s'.", name );
		return 0;
	}

	cursor = (char *)fileBuffer;
	version = LittleShort( *(const short *)cursor );
	cursor += 2;
	if ( version != XMODEL_ASSET_VERSION ) {
		FS_FreeFile( fileBuffer );
		Com_Error( ERR_DROP,
		           "\x15" "xmodelparts '%s' out of date (version %d, expecting %d)",
		           name, version, XMODEL_ASSET_VERSION );
		return 0;
	}

	childPartCount = LittleShort( *(const short *)cursor );
	cursor += 2;
	rootPartCount = LittleShort( *(const short *)cursor );
	cursor += 2;
	totalPartCount = childPartCount + rootPartCount;

	table = (XModelPartNameTable *)alloc( 2 * totalPartCount + 2 );
	table->count = totalPartCount;
	names = table->handles;
	if ( totalPartCount >= XMODEL_MAX_BONES + 1 ) {
		Com_Error( ERR_DROP, "\x15" "xmodel '%s' has more than %d bones",
		           name, XMODEL_MAX_BONES );
		return 0;
	}

	slot = (XBoneHierarchy *)alloc( childPartCount + 7 );
	slot->names = table;
	parentList = slot->parentList;

	parts = (XModelPartsData *)alloc( 24 * childPartCount + 104 );
	parts->hierarchy = slot;
	parts->quats = (short (*)[4])(parts + 1);
	parts->trans = childPartCount
		? (float (*)[3])(parts->quats + childPartCount) : 0;
	parts->partClassification = (unsigned char *)alloc( totalPartCount );
	parts->numRootBones = rootPartCount;

	partColls = (XBoneInfo *)alloc( totalPartCount * sizeof( XBoneInfo ) );

	rotation    = parts->quats;
	translation = parts->trans;
	i = rootPartCount;
	while ( i < totalPartCount ) {
		int parentIndex = *(unsigned char *)cursor++;
		*parentList = (unsigned char)(i - parentIndex);
		VectorCopy( (const float *)cursor, *translation );
		cursor += 12;
		(*translation)[0] = LittleFloat( (*translation)[0] );
		(*translation)[1] = LittleFloat( (*translation)[1] );
		(*translation)[2] = LittleFloat( (*translation)[2] );
		ReadQuat( (const short *)cursor, *rotation );
		cursor += 6;
		++i;
		++rotation;
		++translation;
		++parentList;
	}

	for ( i = 0; i < totalPartCount; ++i ) {
		XBoneInfo *coll = &partColls[i];
		float *maxs = coll->bounds[1];
		float *center = coll->offset;
		size_t nameLength = strlen( (const char *)cursor )+1;

		names[i] = (unsigned short)
			SL_GetStringOfLen( (const char *)cursor, 0, nameLength, 10 );
		cursor += nameLength;

#ifdef SINGLEPLAYER
		VectorCopy( (const float *)cursor, coll->bounds[0] );
		cursor += 12;
		coll->bounds[0][0] = LittleFloat( coll->bounds[0][0] );
		coll->bounds[0][1] = LittleFloat( coll->bounds[0][1] );
		coll->bounds[0][2] = LittleFloat( coll->bounds[0][2] );
		VectorCopy( (const float *)cursor, maxs );
		cursor += 12;
		maxs[0] = LittleFloat( maxs[0] );
		maxs[1] = LittleFloat( maxs[1] );
		maxs[2] = LittleFloat( maxs[2] );
#else
		VectorCopy( (const float *)cursor, coll->bounds[0] );
		coll->bounds[0][0] = LittleFloat( coll->bounds[0][0] );
		coll->bounds[0][1] = LittleFloat( coll->bounds[0][1] );
		coll->bounds[0][2] = LittleFloat( coll->bounds[0][2] );
		cursor += 12;
		VectorCopy( (const float *)cursor, maxs );
		maxs[0] = LittleFloat( maxs[0] );
		maxs[1] = LittleFloat( maxs[1] );
		maxs[2] = LittleFloat( maxs[2] );
		cursor += 12;
#endif

		center[0] = maxs[0] + coll->bounds[0][0];
		center[1] = maxs[1] + coll->bounds[0][1];
		center[2] = maxs[2] + coll->bounds[0][2];
		center[0] = center[0] * 0.5f;
		center[1] = center[1] * 0.5f;
		center[2] = center[2] * 0.5f;

		VectorSubtract( maxs, center, diff );
		coll->radiusSquared = diff[2] * diff[2] + diff[1] * diff[1] + diff[0] * diff[0];
	}

	memcpy( parts->partClassification, cursor, (size_t)totalPartCount );
	FS_FreeFile( fileBuffer );

	parts->boneInfo = partColls;
	entry->data = parts;
	entry->freeData = XModelPartsFree;
	return entry;
}

static char *XModelLoadConfigFile( const char *name,
                                                 char *cursor,
                                                 XModelConfig *config ) {
	int version;
	int lodIndex;

	version = LittleShort( *(const short *)cursor );
	cursor += 2;
	if ( version != XMODEL_ASSET_VERSION ) {
		Com_Error( ERR_DROP,
		           "\x15" "xmodel '%s' out of date (version %d, expecting %d)",
		           name, version, XMODEL_ASSET_VERSION );
		return 0;
	}

	config->mins[0] = LittleFloat( *(const float *)cursor ); cursor += 4;
	config->mins[1] = LittleFloat( *(const float *)cursor ); cursor += 4;
	config->mins[2] = LittleFloat( *(const float *)cursor ); cursor += 4;
	config->maxs[0] = LittleFloat( *(const float *)cursor ); cursor += 4;
	config->maxs[1] = LittleFloat( *(const float *)cursor ); cursor += 4;
	config->maxs[2] = LittleFloat( *(const float *)cursor ); cursor += 4;

	for ( lodIndex = 0; lodIndex < XMODEL_LOD_COUNT; ++lodIndex ) {
		config->entries[lodIndex].dist = LittleFloat( *(const float *)cursor );
		cursor += 4;
		strcpy( config->entries[lodIndex].filename, (const char *)cursor );
		cursor += strlen( (const char *)cursor ) + 1;
	}

	config->collLod = LittleLong( *(const int *)cursor );
	cursor += 4;
	return cursor;
}

static char *XModelLoadCollData( char *cursor,
                                               XModelInfo *info,
                                               XModelAllocFn alloc ) {
	int surfaceIndex;

	info->numCollSurfs = LittleLong( *(const int *)cursor );
	cursor += 4;
	info->contents = 0;

	if ( !info->numCollSurfs ) {
		info->collSurfs = 0;
		return cursor;
	}

	info->collSurfs = (XModelCollSurf *)alloc( info->numCollSurfs * sizeof( XModelCollSurf ) );

	for ( surfaceIndex = 0; surfaceIndex < info->numCollSurfs; ++surfaceIndex ) {
		XModelCollSurf *surf = &info->collSurfs[surfaceIndex];
		int triIndex;

		surf->numCollTris = LittleLong( *(const int *)cursor );
		cursor += 4;
		surf->collTris = (XModelCollTri *)alloc( surf->numCollTris * sizeof( XModelCollTri ) );

		for ( triIndex = 0; triIndex < surf->numCollTris; ++triIndex ) {
			XModelCollTri *tri = &surf->collTris[triIndex];
#ifdef SINGLEPLAYER
			tri->planes[0].normal[0]=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[0].normal[1]=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[0].normal[2]=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[0].distance=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[1].normal[0]=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[1].normal[1]=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[1].normal[2]=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[1].distance=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[2].normal[0]=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[2].normal[1]=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[2].normal[2]=LittleFloat( *(const float *)cursor );cursor+=4;
			tri->planes[2].distance=LittleFloat( *(const float *)cursor );cursor+=4;
#else
			int planeIndex;

			for ( planeIndex = 0; planeIndex < 3; ++planeIndex ) {
				tri->planes[planeIndex].normal[0]=*(const float *)cursor;cursor+=4;
				tri->planes[planeIndex].normal[1]=*(const float *)cursor;cursor+=4;
				tri->planes[planeIndex].normal[2]=*(const float *)cursor;cursor+=4;
				tri->planes[planeIndex].distance=*(const float *)cursor;cursor+=4;
			}
#endif
		}

		surf->mins[0]=LittleFloat( *(const float *)cursor ) - 0.001f;cursor+=4;
		surf->mins[1]=LittleFloat( *(const float *)cursor ) - 0.001f;cursor+=4;
		surf->mins[2]=LittleFloat( *(const float *)cursor ) - 0.001f;cursor+=4;
		surf->maxs[0]=LittleFloat( *(const float *)cursor ) + 0.001f;cursor+=4;
		surf->maxs[1]=LittleFloat( *(const float *)cursor ) + 0.001f;cursor+=4;
		surf->maxs[2]=LittleFloat( *(const float *)cursor ) + 0.001f;cursor+=4;
		surf->boneIdx=LittleLong( *(const int *)cursor );cursor+=4;
		surf->contents=LittleLong( *(const int *)cursor ) & 0xDFFF7FFB;cursor+=4;
		surf->surfaceFlags=LittleLong( *(const int *)cursor );cursor+=4;
		info->contents |= surf->contents;
	}

	return cursor;
}

int XModelExists( const char *name ) {
	return FS_GetDataForFile( "xmodel", name, "" ) != 0;
}

XModel *XModelPrecache( const char *name, int loadSurfaces,
                               XModelAllocFn alloc, XModelAllocFn allocMesh ) {
	XModel *entry;
	XModelInfo *info;
	void *fileBuffer;
	char *cursor;
	char *namePool;
	int nameBytes;
	int nameLengths[XMODEL_LOD_COUNT];
	int lodIndex;
	int i;
	XModelConfig config;
	char path[1024];

	entry = (XModel *)FS_GetDataForFile( "xmodel", name, "" );
	if ( !entry ) {
		if ( g_EnforceExist ) {
			Com_Error( ERR_DROP,
			           "\x15" "Cannot precache 'xmodel/%s'.\n"
			           "you may need to get latest and run converter to fix",
			           name );
			return 0;
		}
		Com_Printf( "ERROR: Cannot precache 'xmodel/%s'", name );
		return XModelCreateDefault();
	}

	info = entry->info;
	if ( !info ) {
		sprintf( path, "xmodel/%s", name );
		if ( FS_ReadFile( path, &fileBuffer ) < 0 ) {
			Com_Error( ERR_DROP, "\x15" "Cannot find 'xmodel/%s'.", name );
			return 0;
		}

		cursor = XModelLoadConfigFile( name, (char *)fileBuffer, &config );
		if ( !cursor ) {
			FS_FreeFile( fileBuffer );
			return 0;
		}

		nameBytes = 0;
		for ( lodIndex = 0; lodIndex < XMODEL_LOD_COUNT; ++lodIndex ) {
			nameLengths[lodIndex] = (int)strlen( config.entries[lodIndex].filename ) + 1;
			nameBytes += nameLengths[lodIndex];
		}

		info = (XModelInfo *)alloc( nameBytes + sizeof( XModelInfo ) );
		cursor = XModelLoadCollData( cursor, info, alloc );

		info->numLods = 0;
		namePool = (char *)(info + 1);
		for ( lodIndex = 0; lodIndex < XMODEL_LOD_COUNT; ++lodIndex ) {
			strcpy( namePool, config.entries[lodIndex].filename );
			info->lodInfo[lodIndex].filename = namePool;

			if ( *namePool ) {
				++info->numLods;
				info->lodInfo[lodIndex].numsurfs = *(const short *)cursor;
				cursor += 2;
				info->lodInfo[lodIndex].surfNames =
					(unsigned short *)alloc( 2 * info->lodInfo[lodIndex].numsurfs );
				for ( i = 0; i < info->lodInfo[lodIndex].numsurfs; ++i ) {
					const char *surfName = (const char *)cursor;

					cursor += strlen( surfName ) + 1;
					info->lodInfo[lodIndex].surfNames[i] = (unsigned short)
						SL_GetString_( surfName, 0, 8 );
				}
			} else {
				info->lodInfo[lodIndex].surfNames = 0;
			}

			info->lodInfo[lodIndex].dist = config.entries[lodIndex].dist;
			namePool += nameLengths[lodIndex];
		}

		FS_FreeFile( fileBuffer );

		info->mins[0] = config.mins[0];
		info->mins[1] = config.mins[1];
		info->mins[2] = config.mins[2];
		info->maxs[0] = config.maxs[0];
		info->maxs[1] = config.maxs[1];
		info->maxs[2] = config.maxs[2];
		info->collLod = (short)config.collLod;

		entry->info = info;
		entry->freeData = XModelFree;
		info->lodInfo[0].surfs = 0;
		info->lodInfo[1].surfs = 0;
		info->lodInfo[2].surfs = 0;
	} else if ( info == &g_default.collision ) {
		return entry;
	}

	info->parts = XModelPartsPrecache( info->lodInfo[0].filename, alloc );
	if ( info->parts ) {
		if ( loadSurfaces ) {
			for ( lodIndex = 0; lodIndex < XMODEL_LOD_COUNT; ++lodIndex ) {
				XModelLodInfo *lod = &info->lodInfo[lodIndex];
				XModelSurfs *surfs;

				if ( !*lod->filename )
					break;
				surfs = XModelSurfsPrecache( lod->filename, alloc );
				lod->surfs = surfs;
				if ( !surfs ) {
					XModelFree( (fileData_t *)entry );
					XModelCreateDefault( entry );
					return entry;
				}
				if ( xmodel_animCheck && loadSurfaces == 2 )
					XModelOptimize( (struct XModelSurfsData_s *)surfs->surfs, allocMesh );
			}
		}
	} else {
		XModelFree( (fileData_t *)entry );
		XModelCreateDefault( entry );
	}

	return entry;
}

void XModelClearData( unsigned int rangeEnd, unsigned int rangeStart ) {
	XModelSurfsData **link = &xmodel_surfsCloneList;
	XModelSurfsData *surfs = xmodel_surfsCloneList;

	while ( surfs ) {
		if ( (unsigned int)surfs < rangeStart || (unsigned int)surfs >= rangeEnd ) {
			int i;

			for ( i = 0; i < surfs->surfaceCount; ++i ) {
				XSurface *surface = surfs->surfaces[i];

				if ( surface ) {
					unsigned int nv = (unsigned int)surface->optimizedDataNV;
					unsigned int ati;

					if ( nv >= rangeStart && nv < rangeEnd )
						surface->optimizedDataNV = 0;
					ati = (unsigned int)surface->optimizedDataATI;
					if ( ati >= rangeStart && ati < rangeEnd )
						surface->optimizedDataATI = 0;
				}
			}
			link = &surfs->next;
		} else {
			*link = surfs->next;
		}
		surfs = surfs->next;
	}
}

int XModelNumBones( const XModel *model ) {
	return model->info->parts->data->hierarchy->names->count;
}

unsigned short *XModelBoneNames( const XModel *model ) {
	return model->info->parts->data->hierarchy->names->handles;
}

int XModelGetBoneIndex( const XModel *model, unsigned short name ) {
	const XModelPartNameTable *table =
		model->info->parts->data->hierarchy->names;
	const unsigned short *handles = table->handles;
	int partIndex;

	for ( partIndex = table->count - 1; partIndex >= 0; --partIndex ) {
		if ( name == handles[partIndex] )
			break;
	}
	return partIndex;
}

/*
=================
XModelGetBounds
=================
*/
void XModelGetBounds( const XModel *model, float *mins, float *maxs ) {
	const float *mn = model->info->mins;
	const float *mx = model->info->maxs;

	mins[0] = mn[0];
	mins[1] = mn[1];
	mins[2] = mn[2];
	maxs[0] = mx[0];
	maxs[1] = mx[1];
	maxs[2] = mx[2];
}

int XModelGetSurfaces( int lodIndex, const XModel *model,
                              XSurface ***surfaces ) {
	const XModelSurfsData *surfs = model->info->lodInfo[lodIndex].surfs->surfs;

	*surfaces = surfs->surfaces;
	return model->info->lodInfo[lodIndex].surfs->surfs->surfaceCount;
}

const char *XModelGetSurfaceName( int lodIndex, const XModel *model,
                                         int surfaceIndex ) {
	unsigned short handle =
		model->info->lodInfo[lodIndex].surfNames[surfaceIndex];

	if ( handle )
		return SL_ConvertToString( handle );
	return "DEFAULT";
}

XSurface *XSurfaceCloneSurface( const XSurface *surface,
                                       XModelAllocFn alloc ) {
	XSurface *clone = (XSurface *)alloc( sizeof( XSurface ) );

	memcpy( clone, surface, sizeof( *clone ) );
	clone->optimizedDataATI = 0;
	clone->optimizedDataNV = 0;

	clone->texCoords = (float (*)[2])alloc( 8 * clone->vertCount );
	Com_Memcpy( clone->texCoords, surface->texCoords, 8 * clone->vertCount );
	return clone;
}

int XSurfaceGetNumVerts( const XSurface *surface ) {
	return surface->vertCount;
}

int XSurfaceGetNumTris( const XSurface *surface ) {
	return surface->triCount;
}

int XSurfaceTileMode( const XSurface *surface ) {
	return surface->tileMode;
}

void XSurfaceGetTris( unsigned int out, int surfacePtr,
                              unsigned short indexOffset ) {
	XSurface *surface = (XSurface *)surfacePtr;

	if ( indexOffset ) {
		/* add the offset to two indices at once */
		unsigned int        addBoth = indexOffset | ( indexOffset << 16 );
		const unsigned int *src = (const unsigned int *)surface->triIndices;
		unsigned int       *dst = (unsigned int *)out;
		int                 pairs = surface->triCount >> 1; /* 2 tris are 3 pairs of indices */

		do {
			*dst++ = *src++ + addBoth;
			*dst++ = *src++ + addBoth;
			*dst++ = *src++ + addBoth;
			--pairs;
		} while ( pairs );
	} else {
		memcpy( (void *)out, surface->triIndices, 6 * surface->triCount );
	}
}

void *XSurfaceGetBlendInfoArray( const XSurface *surface ) {
	return surface->verts;
}

float *XSurfaceGetTexCoordArray( const XSurface *surface ) {
	return (float *)surface->texCoords;
}

XBlendInfo *XSurfaceGetVertexInfoArray( const XSurface *surface ) {
	return surface->weightedPoints;
}

int XSurfaceGetBoneIndex( const XSurface *surface ) {
	return surface->boneOffset;
}

void XSurfaceRemapTextureCoordinates( XSurface *surface,
                                             const float *scale,
                                             const float *offset,
                                             int sourceUIndex, int sourceVIndex ) {
	float *texCoords = surface->texCoords[0];
	int i;

	for ( i = surface->vertCount; i; --i ) {
		float sourceU = texCoords[sourceUIndex];
		float sourceV = texCoords[sourceVIndex];

		texCoords[0] = sourceU * scale[0] + offset[0];
		texCoords[1] = sourceV * scale[1] + offset[1];
		texCoords += 2;
	}
}

const char *XModelGetName( const XModel *model ) {
	return model->name;
}

int XModelGetContents( const XModel *model ) {
	return model->info->contents;
}

void XSurfaceTransformPoint43( const float *point,
                                      const DObjSkelMat *matrix, float *out ) {
	out[0] = matrix->axis[2][0] * point[2] + matrix->axis[1][0] * point[1]
	       + point[0] * matrix->axis[0][0] + matrix->origin[0];
	out[1] = matrix->axis[0][1] * point[0] + matrix->axis[2][1] * point[2]
	       + matrix->axis[1][1] * point[1] + matrix->origin[1];
	out[2] = matrix->axis[0][2] * point[0] + matrix->axis[2][2] * point[2]
	       + matrix->axis[1][2] * point[1] + matrix->origin[2];
}

void XSurfaceAccumulateWeightedPoint43( const float *point, float *out,
                                               const DObjSkelMat *matrix,
                                               float weight ) {
	out[0] += (( matrix->axis[1][0] * point[1] + matrix->axis[2][0] * point[2] )
	         + point[0] * matrix->axis[0][0] + matrix->origin[0]) * weight;
	out[1] += (matrix->axis[1][1] * point[1] + matrix->axis[2][1] * point[2]
	         + matrix->axis[0][1] * point[0] + matrix->origin[1]) * weight;
	out[2] += (matrix->axis[1][2] * point[1] + matrix->axis[2][2] * point[2]
	         + matrix->axis[0][2] * point[0] + matrix->origin[2]) * weight;
}

void XSurfaceTransformNormal43( const float *normal,
                                       const DObjSkelMat *matrix, float *out ) {
	out[0] = matrix->axis[2][0] * normal[2] + matrix->axis[1][0] * normal[1]
	       + matrix->axis[0][0] * normal[0];
	out[1] = matrix->axis[0][1] * normal[0] + matrix->axis[2][1] * normal[2]
	       + matrix->axis[1][1] * normal[1];
	out[2] = matrix->axis[0][2] * normal[0] + matrix->axis[2][2] * normal[2]
	       + matrix->axis[1][2] * normal[1];
}

void XSurfaceTransformVectorRows43( const float *vector,
                                           const DObjSkelMat *matrix, float *out ) {
	out[0] = matrix->axis[0][1] * vector[1] + matrix->axis[0][2] * vector[2]
	       + vector[0] * matrix->axis[0][0];
	out[1] = matrix->axis[1][0] * vector[0] + matrix->axis[1][1] * vector[1]
	       + matrix->axis[1][2] * vector[2];
	out[2] = matrix->axis[2][0] * vector[0] + matrix->axis[2][1] * vector[1]
	       + matrix->axis[2][2] * vector[2];
}

/*
==================
XSurfaceGetVerts

Software-skins one XSurface into caller buffers: texCoordsOut (optional raw
copy), positionsOut (xyz positions) and normalsOut (optional xyz normals),
using the DObjSkelMat[] at matrixBase (boneOffset is a byte offset).
Rigid surfaces use one bone matrix; blended surfaces (boneOffset == -1)
transform by each vertex's primary bone and accumulate additive weights.
==================
*/
void XSurfaceGetVerts( const XSurface *surface, const char *matrixBase, float *positionsOut,
                               float *texCoordsOut, float *normalsOut ) {
	const char *vertexData;
	int         boneMatrixOffset;
	int         vertIndex;

	vertexData       = (const char *)XSurfaceGetBlendInfoArray( surface );
	boneMatrixOffset = XSurfaceGetBoneIndex( surface );
	if ( texCoordsOut )
		memcpy( texCoordsOut, XSurfaceGetTexCoordArray( surface ), 8 * XSurfaceGetNumVerts( surface ) );

	if ( boneMatrixOffset != -1 ) {
		const DObjSkelMat       *mat  = (const DObjSkelMat *)( matrixBase + boneMatrixOffset );

		for ( vertIndex = XSurfaceGetNumVerts( surface ); vertIndex; --vertIndex ) {
			if ( normalsOut ) {
				XSurfaceTransformNormal43( ((const XSurfaceRigidVert *)vertexData)->normal, mat, normalsOut );
				normalsOut += 3;
			}
			XSurfaceTransformPoint43( ((const XSurfaceRigidVert *)vertexData)->offset, mat, positionsOut );
			vertexData += sizeof( XSurfaceRigidVert );
			positionsOut += 3;
		}
	} else {
		const XBlendInfo *weighted = XSurfaceGetVertexInfoArray( surface );

		for ( vertIndex = XSurfaceGetNumVerts( surface ); vertIndex; --vertIndex ) {
			const XVertexInfo *vert = (const XVertexInfo *)vertexData;
			int                      additiveCount;

			if ( normalsOut ) {
				{
					const DObjSkelMat *nm = (const DObjSkelMat *)( matrixBase + vert->blend.boneOffset );
					XSurfaceTransformNormal43( vert->normal, nm, normalsOut );
				}
				normalsOut += 3;
			}
			{
				const DObjSkelMat *pm = (const DObjSkelMat *)( matrixBase + vert->blend.boneOffset );
				const float *pp = vert->blend.offset;
				positionsOut[0] = ( pm->axis[1][0] * pp[1] + pm->axis[2][0] * pp[2] ) + *(volatile const float *)&pp[0] * pm->axis[0][0] + pm->origin[0];
				positionsOut[1] = ( pm->axis[0][1] * pp[0] + pm->axis[1][1] * pp[1] ) + pm->axis[2][1] * pp[2] + pm->origin[1];
				positionsOut[2] = ( pm->axis[0][2] * pp[0] + pm->axis[1][2] * pp[1] ) + pm->axis[2][2] * pp[2] + pm->origin[2];
			}
			additiveCount = vert->numWeights;
			if ( !additiveCount ) {
				vertexData += sizeof( XVertexInfo ) - sizeof( float );
			} else {
				{
					float *out = positionsOut;
					out[0] *= vert->boneWeight;
					out[1] *= vert->boneWeight;
					out[2] *= vert->boneWeight;
				}
				do {
					{
						const DObjSkelMat *am = (const DObjSkelMat *)( matrixBase + weighted->blend.boneOffset );
						const float *ap = weighted->blend.offset;
						float aw = weighted->boneWeight;
						positionsOut[0] += ( ( am->axis[1][0] * ap[1] + am->axis[2][0] * ap[2] ) + ap[0] * am->axis[0][0] + am->origin[0] ) * aw;
						positionsOut[1] += ( ( am->axis[0][1] * ap[0] + am->axis[2][1] * ap[2] ) + am->axis[1][1] * ap[1] + am->origin[1] ) * aw;
						positionsOut[2] += ( ( am->axis[0][2] * ap[0] + am->axis[2][2] * ap[2] ) + am->axis[1][2] * ap[1] + am->origin[2] ) * aw;
					}
					--additiveCount;
					++weighted;
				} while ( additiveCount );
				vertexData += sizeof( XVertexInfo );
			}
			positionsOut += 3;
		}
	}
}

int XModelGetNumLods( const XModel *model ) {
	return model->info->numLods;
}

int XModelGetCollisionLod( const XModel *model ) {
	return model->info->collLod;
}

void XModelSetTestLods( int lodIndex, float distance ) {
	if ( lodIndex == 0 )
		g_bUseTestLods = (unsigned char)(distance >= 0.0f);
	if ( distance < 0.0f )
		distance = 0.0f;
	g_testLods[lodIndex].dist = distance;
}

void XModelSetTestLodDist( float distance ) {
	if ( distance > 0.0f )
		g_testLodDist = distance;
	else
		g_testLodDist = 0.0f;
}

int XModelGetLodForDist( const XModel *model, float distance ) {
	const XModelLodInfo *lod;
	int lodCount;
	int lodIndex;

	if ( !g_bUseTestLods )
		lod = model->info->lodInfo;
	else
		lod = g_testLods;

	if ( g_testLodDist != 0.0f )
		distance = g_testLodDist;

	lodCount = model->info->numLods;
	for ( lodIndex = 0; lodIndex < lodCount; ++lodIndex, ++lod ) {
		if ( lod->dist == 0.0f )
			return lodIndex;
		if ( distance < lod->dist )
			return lodIndex;
	}
	return -1;
}

extern "C" void QuatMultiply( const float *, const float *, float * );

void XModelGetBasePose( XModel *model, DObjSkelMat *basePose ) {
	const XModelPartsData *parts = model->info->parts->data;
	const XBoneHierarchy *slot = parts->hierarchy;
	const unsigned char *deltas = slot->parentList;
	const short (*rotation)[4] = parts->quats;
	const float (*translation)[3] = parts->trans;
	int totalPartCount = slot->names->count;
	DObjSkelMat *pose = basePose;
	float *origin;
	int i;
	float q[4];

	for ( i = parts->numRootBones; i; --i ) {
		pose->axis[0][0] = 0.0f;
		pose->axis[0][1] = 0.0f;
		pose->axis[0][2] = 0.0f;
		pose->axis[0][3] = 1.0f;
		++pose;
	}

	for ( i = totalPartCount - parts->numRootBones; i; --i ) {
		q[0] = (float)(*rotation)[0] * 0.000030518509f;
		q[1] = (float)(*rotation)[1] * 0.000030518509f;
		q[2] = (float)(*rotation)[2] * 0.000030518509f;
		q[3] = (float)(*rotation)[3] * 0.000030518509f;
		QuatMultiply( q, pose[-*deltas].axis[0], pose->axis[0] );
		++rotation;
		++pose;
		++deltas;
	}

	for ( i = parts->numRootBones; i; --i ) {
		basePose->axis[0][0] = 1.0f; basePose->axis[0][1] = 0.0f; basePose->axis[0][2] = 0.0f;
		basePose->axis[1][0] = 0.0f; basePose->axis[1][1] = 1.0f; basePose->axis[1][2] = 0.0f;
		basePose->axis[2][0] = 0.0f; basePose->axis[2][1] = 0.0f; basePose->axis[2][2] = 1.0f;
		basePose->origin[2] = 0.0f;
		basePose->origin[1] = 0.0f;
		basePose->origin[0] = 0.0f;
		++basePose;
	}

	deltas = slot->parentList;
	for ( i = totalPartCount - parts->numRootBones; i; --i ) {
		const DObjSkelMat *parent;

		XModelExpandQuatToAxis( (float *)basePose );
		parent = basePose - *deltas;

		origin = basePose->origin;
		origin[0] = parent->axis[2][0] * (*translation)[2] + parent->axis[1][0] * (*translation)[1] + (*translation)[0] * parent->axis[0][0] + parent->origin[0];
		origin[1] = ( parent->axis[2][1] * (*translation)[2] + parent->axis[1][1] * (*translation)[1] ) + parent->axis[0][1] * (*translation)[0] + parent->origin[1];
		origin[2] = ( parent->axis[2][2] * (*translation)[2] + parent->axis[1][2] * (*translation)[1] ) + parent->axis[0][2] * (*translation)[0] + parent->origin[2];
		++basePose;
		++translation;
		++deltas;
	}
}

void LocalInvMatrixTransformVector43( const float *point, const DObjSkelMat *mat, float *out );

int XModelTraceLine(
		const XModel      *model,
		trace_t           *results,
		const DObjSkelMat *basePose,
		const float  *start,
		const float  *end,
		int           contentmask ) {
	const XModelInfo          *info;
	const XModelCollSurf      *surf;
	const XModelCollTri       *tris;
	const XModelCollTri       *tri;
	const DObjSkelMat         *m;
	int                        surfIndex;
	int                        numTris, triIndex;
	int                        boneIndex, hitBone;
	float                      localStart[3];
	float                      localEnd[3];
	float                      delta[3];
	float                      mid[3];
	float                      dEndX, dStartX, denom, fracX, t, mid2X, uX, vX;
	float                      dStart, dEnd, frac, u;
	float                      fraction;
	float                      normal[3];
	const float               *hitNormal;

	hitBone = -1;
	info    = model->info;
	for ( surfIndex = 0; surfIndex < info->numCollSurfs; surfIndex++ ) {
		surf = &info->collSurfs[surfIndex];

		if ( ( surf->contents & contentmask ) == 0 )
			continue;

		fraction  = results->fraction;
		boneIndex = surf->boneIdx;
		m         = &basePose[boneIndex];

		LocalInvMatrixTransformVector43( start, m, localStart );
		LocalInvMatrixTransformVector43( end, m, localEnd );

		delta[0] = localEnd[0] - localStart[0];
		delta[1] = localEnd[1] - localStart[1];
		delta[2] = localEnd[2] - localStart[2];

		if ( CM_TraceBox( localStart, localEnd, surf->mins, surf->maxs,
		                  fraction ) != qfalse )
			continue;

		numTris = surf->numCollTris;
		tris    = surf->collTris;

		for ( triIndex = 0; triIndex < surf->numCollTris; ++triIndex ) {
			tri = &surf->collTris[triIndex];

			dEndX = localEnd[0] * tri->planes[0].normal[0] + localEnd[2] * tri->planes[0].normal[2]
			      + localEnd[1] * tri->planes[0].normal[1] - tri->planes[0].distance;
			if ( dEndX >= 0.0f )
				continue;
			dEnd = (float)dEndX;

			dStartX = localStart[0] * tri->planes[0].normal[0] + localStart[2] * tri->planes[0].normal[2]
			        + localStart[1] * tri->planes[0].normal[1] - tri->planes[0].distance;
			if ( dStartX <= 0.0f )
				continue;
			dStart = (float)dStartX;

			fracX = ( dStart - 0.125f ) / ( dStart - dEnd );
			if ( fracX >= results->fraction )
				continue;
			frac = (float)fracX;

			t      = dStart / ( dStart - dEnd );
			mid[0] = (float)( delta[0] * t + localStart[0] );
			mid[1] = (float)( delta[1] * t + localStart[1] );
			mid2X  = t * delta[2] + localStart[2];
			mid[2] = (float)mid2X;

			uX = mid[2] * tri->planes[1].normal[2] + (float)mid[1] * tri->planes[1].normal[1]
			   + (float)mid[0] * tri->planes[1].normal[0] - tri->planes[1].distance;
			if ( uX < -0.001f )
				continue;
			u = (float)uX;
			if ( u > 1.001f )
				continue;

			vX = (float)mid[2] * tri->planes[2].normal[2] + (float)mid[1] * tri->planes[2].normal[1]
			   + (float)mid[0] * tri->planes[2].normal[0] - tri->planes[2].distance;
			if ( vX < -0.001f || u + vX > 1.001f )
				continue;

			results->startsolid   = qfalse;
			results->allsolid     = qfalse;
			results->fraction     = frac;
			results->surfaceFlags = surf->surfaceFlags;
			results->contents     = surf->contents;
			hitBone               = boneIndex;
			results->normal[0]    = tri->planes[0].normal[0];
			results->normal[1]    = tri->planes[0].normal[1];
			results->normal[2]    = tri->planes[0].normal[2];
		}
	}

	if ( hitBone < 0 )
		return -1;

	m         = &basePose[hitBone];
	hitNormal = results->normal;
	XSurfaceTransformNormal43( hitNormal, m, normal );
	VectorCopy( normal, results->normal );

	return hitBone;
}

extern "C" float *MatrixTransformVector( const float *in, float *m, float *out );

int XModelGetStaticBounds( const XModel *model, const float *axis, float *mins,
                                   float *maxs ) {
	const XModelInfo *info = model->info;
	int   surfIndex;
	int   i;
	float corner[3];
	float transformed[3];

	if ( !info->numCollSurfs )
		return 0;

	mins[0] = FLT_MAX;
	mins[1] = FLT_MAX;
	mins[2] = FLT_MAX;
	maxs[0] = -FLT_MAX;
	maxs[1] = -FLT_MAX;
	maxs[2] = -FLT_MAX;

	for ( surfIndex = 0; surfIndex < info->numCollSurfs; ++surfIndex ) {
		const XModelCollSurf *surf = &info->collSurfs[surfIndex];

		/* Rotate all 8 corners of the surface's expanded AABB and grow bounds. */
		for ( i = 0; i < 8; ++i ) {
			corner[0] = ( i & 1 ) ? surf->mins[0] : surf->maxs[0];
			corner[1] = ( i & 2 ) ? surf->mins[1] : surf->maxs[1];
			corner[2] = ( i & 4 ) ? surf->mins[2] : surf->maxs[2];
			MatrixTransformVector( corner, (float *)axis, transformed );

			if ( mins[0] > transformed[0] )
				mins[0] = transformed[0];
			if ( maxs[0] < transformed[0] )
				maxs[0] = transformed[0];
			if ( mins[1] > transformed[1] )
				mins[1] = transformed[1];
			if ( maxs[1] < transformed[1] )
				maxs[1] = transformed[1];
			if ( mins[2] > transformed[2] )
				mins[2] = transformed[2];
			if ( maxs[2] < transformed[2] )
				maxs[2] = transformed[2];
		}
	}
	return 1;
}
#ifndef SINGLEPLAYER

/*
====================
XModel_SwapShort
====================
*/
void XModel_SwapShort( void ) {
}

/*
====================
XModel_SwapLong
====================
*/
void XModel_SwapLong( void ) {
}

/*
====================
XModel_SwapFloat
====================
*/
float XModel_SwapFloat( float f ) {
	return f;
}
#endif
