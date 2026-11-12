#include "cm_local.h"


clipMap_t cm;
byte *cmod_base;

cvar_t *cm_noCurves;
cvar_t *cm_playerCurveClip;

static unsigned int cm_lastChecksum;

static void *cm_lumpData;

#ifndef SINGLEPLAYER
// read in place
#undef LittleFloat
#define LittleFloat( l )    ( l )
#endif

static void CMod_LoadShaders( lump_t *l ) {
	dshader_t *in;
	int count;

	in = (dshader_t *)( cmod_base + l->fileofs );
	if ( l->filelen % sizeof( dshader_t ) ) {
		Com_Error( ERR_DROP, "\x15" "CMod_LoadShaders: funny lump size" );
	}
	count = l->filelen / sizeof( dshader_t );
	if ( count < 1 ) {
		Com_Error( ERR_DROP, "\x15" "Map with no shaders" );
	}

	cm.shaders = (dshader_t *)Hunk_AllocInternal( sizeof( dshader_t ) * count + sizeof( dshader_t ) ) + 1;
	cm.numShaders = count;

	Com_Memcpy( cm.shaders, in, count * sizeof( dshader_t ) );
#ifdef SINGLEPLAYER
	if ( LittleLong( 1 ) != 1 ) {
		dshader_t *out;
		int i;

		out = cm.shaders;
		for ( i = 0; i < count; i++, out++ ) {
			out->contentFlags = LittleLong( out->contentFlags );
			out->surfaceFlags = LittleLong( out->surfaceFlags );
		}
	}
#endif
}

static void CMod_LoadSubmodels( lump_t *l ) {
	const float *in;
	cmodel_t *out;
	int *indexes;
	int count, i, j, n;

	in = (const float *)( cmod_base + l->fileofs );
	if ( (unsigned int)l->filelen % 48 ) {
		Com_Error( ERR_DROP, "\x15" "CMod_LoadSubmodels: funny lump size" );
	}
	count = (unsigned int)l->filelen / 48;
	if ( count < 1 ) {
		Com_Error( ERR_DROP, "\x15" "Map with no models" );
	}

	cm.cmodels = (cmodel_t *)Hunk_AllocInternal( count * sizeof( cmodel_t ) );
	cm.numSubModels = count;

	if ( count > MAX_SUBMODELS ) {
		Com_Error( ERR_DROP, "\x15" "MAX_SUBMODELS exceeded" );
	}

	for ( i = 0; i < count; i++, in += 12 ) {
		const int *ini = (const int *)in;

		out = &cm.cmodels[i];

#ifdef SINGLEPLAYER
		// spread the mins / maxs by a pixel
		for ( j = 0; j < 3; j++ ) {
			out->mins[j] = LittleFloat( in[j] ) - 1.0f;
			out->maxs[j] = LittleFloat( in[3 + j] ) + 1.0f;
		}
#else
		out->mins[0] = in[0] - 1.0f;
		out->maxs[0] = in[3] + 1.0f;
		out->mins[1] = in[1] - 1.0f;
		out->maxs[1] = in[4] + 1.0f;
		out->mins[2] = in[2] - 1.0f;
		out->maxs[2] = in[5] + 1.0f;
#endif

		if ( i == 0 ) {
			continue;
		}

		n = LittleLong( ini[11] );
		out->leaf.numLeafBrushes = (unsigned short)n;
		if ( (unsigned short)n != n ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadSubmodels: numLeafBrushes exceeded" );
		}

		indexes = (int *)Hunk_AllocInternal( n * sizeof( int ) );
		out->leaf.firstLeafBrush = indexes - cm.leafbrushes;
		for ( j = 0; j < n; j++ ) {
			indexes[j] = LittleLong( ini[10] ) + j;
		}

		n = LittleLong( ini[9] );
		out->leaf.numLeafSurfaces = (unsigned short)n;
		if ( (unsigned short)n != n ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadSubmodels: numLeafSurfaces exceeded" );
		}
		n = LittleLong( ini[8] );
		out->leaf.firstLeafSurface = (unsigned short)n;
		if ( (unsigned short)n != n ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadSubmodels: firstLeafSurface exceeded" );
		}
	}
}

static void CMod_LoadNodes( lump_t *l ) {
	const int *in;
	cNode_t *out;
	int count, i, j, child;

	in = (const int *)( cmod_base + l->fileofs );
	if ( (unsigned int)l->filelen % 36 ) {
		Com_Error( ERR_DROP, "\x15" "MOD_LoadBmodel: funny lump size" );
	}
	count = (unsigned int)l->filelen / 36;
	if ( count < 1 ) {
		Com_Error( ERR_DROP, "\x15" "Map has no nodes" );
	}

	cm.nodes = (cNode_t *)Hunk_AllocInternal( count * sizeof( cNode_t ) );
	cm.numNodes = count;

	out = cm.nodes;
	for ( i = 0; i < count; i++, out++, in += 9 ) {
		out->plane = cm.planes + LittleLong( in[0] );
		for ( j = 0; j < 2; j++ ) {
			child = LittleLong( in[1 + j] );
			out->children[j] = (short)child;
			if ( (short)child != child ) {
				Com_Error( ERR_DROP, "\x15" "CMod_LoadNodes: children exceeded" );
			}
		}
	}
}

static void CMod_LoadBrushes( lump_t *brushLump, lump_t *sidesLump ) {
	const short *in;
	const int *sideIn;
	cbrush_t *out;
	cbrushside_t *side;
	int numBrushes, numsides;
	int i, axis, end, shaderNum;

	in = (const short *)( cmod_base + brushLump->fileofs );
	if ( brushLump->filelen & 3 ) {
		Com_Error( ERR_DROP, "\x15" "CMod_LoadBrushes: funny lump size" );
	}
	numBrushes = (unsigned int)brushLump->filelen >> 2;

	sideIn = (const int *)( cmod_base + sidesLump->fileofs );
	if ( sidesLump->filelen & 7 ) {
		Com_Error( ERR_DROP, "\x15" "CMod_LoadBrushes: funny lump size" );
	}

	numsides = ( (unsigned int)sidesLump->filelen >> 3 ) - 6 * numBrushes;
	if ( numsides < 0 ) {
		Com_Error( ERR_DROP, "\x15" "CMod_LoadBrushes: bad side count" );
	}

	cm.brushsides = numsides ? (cbrushside_t *)Hunk_AllocInternal( numsides * sizeof( cbrushside_t ) ) : NULL;
	side = cm.brushsides;
	cm.numBrushSides = numsides;

	cm.brushes = (cbrush_t *)Hunk_AllocInternal( ( numBrushes + 1 ) * sizeof( cbrush_t ) );
	cm.numBrushes = numBrushes;

	out = cm.brushes;

	for ( i = 0; i < numBrushes; i++, out++, in += 2 ) {
		out->numsides = LittleLong( in[0] ) - 6;
		if ( out->numsides < 0 ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadBrushes: brush has less than 6 sides" );
		}
		out->sides = out->numsides ? side : NULL;

		for ( axis = 0; axis < 3; axis++ ) {
			for ( end = 0; end < 2; end++, sideIn += 2 ) {
#ifdef SINGLEPLAYER
				( &out->mins[0] )[end * 3 + axis] = LittleFloat( *(const float *)&sideIn[0] );

				shaderNum = LittleLong( sideIn[1] );
#else
				( &out->mins[0] )[end * 3 + axis] = *(const float *)&sideIn[0];

				shaderNum = sideIn[1];
#endif
				if ( shaderNum < 0 || shaderNum >= cm.numShaders ) {
					Com_Error( ERR_DROP, "\x15" "CMod_LoadBrushes: bad shaderNum: %i",
							   shaderNum );
				}
				out->axialShaderNum[end * 3 + axis] = (short)shaderNum;
				if ( (short)shaderNum != shaderNum ) {
					Com_Error( ERR_DROP, "\x15" "CMod_LoadBrushes: axialShaderNum exceeded" );
				}
			}
		}

		{
			int n;
			for ( n = 0; n < out->numsides; n++, side++, sideIn += 2 ) {
				side->plane = cm.planes + LittleLong( sideIn[0] );
				side->shaderNum = LittleLong( sideIn[1] );
				if ( side->shaderNum < 0 || side->shaderNum >= cm.numShaders ) {
					Com_Error( ERR_DROP, "\x15" "CMod_LoadBrushes: bad shaderNum: %i",
							   side->shaderNum );
				}
			}
		}

		shaderNum = LittleLong( in[1] );
		if ( shaderNum < 0 || shaderNum >= cm.numShaders ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadBrushes: bad shaderNum: %i", shaderNum );
		}
		out->contents = cm.shaders[shaderNum].contentFlags & 0xDFFF7FFB;
	}
}

static void CMod_LoadLeafs( lump_t *l ) {
	const int *in;
	cLeaf_t *out;
	int count, i;
	int cellValue, clusterValue, areaValue, brushCountValue, firstSurfaceValue, surfaceCountValue;

	in = (const int *)( cmod_base + l->fileofs );
	if ( (unsigned int)l->filelen % 36 ) {
		Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafs: funny lump size" );
	}
	count = (unsigned int)l->filelen / 36;
	if ( count < 1 ) {
		Com_Error( ERR_DROP, "\x15" "Map with no leafs" );
	}

	cm.leafs = (cLeaf_t *)Hunk_AllocInternal( count * sizeof( cLeaf_t ) );
	cm.numLeafs = count;

	out = cm.leafs;
	for ( i = 0; i < count; i++, in += 9, out++ ) {
		cellValue = in[6];
		out->cellnum = (short)cellValue;
		if ( (short)cellValue != cellValue ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafs: cellnum exceeded" );
		}
		clusterValue = LittleLong( in[0] );
		out->cluster = (short)clusterValue;
		if ( (short)clusterValue != clusterValue ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafs: cluster exceeded" );
		}
		areaValue = LittleLong( in[1] );
		out->area = (short)areaValue;
		if ( (short)areaValue != areaValue ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafs: area exceeded" );
		}
		out->firstLeafBrush = LittleLong( in[4] );
		brushCountValue = LittleLong( in[5] );
		out->numLeafBrushes = (unsigned short)brushCountValue;
		if ( (unsigned short)brushCountValue != brushCountValue ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafs: numLeafBrushes exceeded" );
		}
		firstSurfaceValue = LittleLong( in[2] );
		out->firstLeafSurface = (unsigned short)firstSurfaceValue;
		if ( (unsigned short)firstSurfaceValue != firstSurfaceValue ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafs: firstLeafSurface exceeded" );
		}
		surfaceCountValue = LittleLong( in[3] );
		out->numLeafSurfaces = (unsigned short)surfaceCountValue;
		if ( (unsigned short)surfaceCountValue != surfaceCountValue ) {
			Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafs: numLeafSurfaces exceeded" );
		}

		if ( clusterValue >= cm.numClusters ) {
			cm.numClusters = clusterValue + 1;
		}
		if ( areaValue >= cm.numAreas ) {
			cm.numAreas = areaValue + 1;
		}
	}

	cm.areas = (cArea_t *)Hunk_AllocInternal( cm.numAreas * sizeof( cArea_t ) );
	cm.areaPortals = (int *)Hunk_AllocInternal( cm.numAreas * cm.numAreas * sizeof( int ) );
}

static void CMod_LoadPlanes( lump_t *l ) {
	const float *in;
	cplane_t *out;
	int count;
	int i;
	byte bits;
	int j;

	in = (const float *)( cmod_base + l->fileofs );
	if ( l->filelen & 15 ) {
		Com_Error( ERR_DROP, "\x15" "MOD_LoadBmodel: funny lump size" );
	}
	count = (unsigned int)l->filelen >> 4;
	if ( count < 1 ) {
		Com_Error( ERR_DROP, "\x15" "Map with no planes" );
	}

	cm.planes = (cplane_t *)Hunk_AllocInternal( count * sizeof( cplane_t ) );
	cm.numPlanes = count;

	out = cm.planes;
	for ( i = 0; i < count; i++, in += 4, out++ ) {
		bits = 0;
		for ( j = 0; j < 3; j++ ) {
			out->normal[j] = LittleFloat( in[j] );
			if ( out->normal[j] < 0 ) {
				bits |= 1 << j;
			}
		}

		out->dist = LittleFloat( in[3] );
		out->type = ( out->normal[0] == 1.0 ? 0 : ( out->normal[1] == 1.0 ? 1 : ( out->normal[2] == 1.0 ? 2 : 3 ) ) );
		out->signbits = bits;
	}
}

static void CMod_LoadLeafBrushes( lump_t *l ) {
	const int *in;
	int *out;
	int count, i;

	in = (const int *)( cmod_base + l->fileofs );
	if ( l->filelen & 3 ) {
		Com_Error( ERR_DROP, "\x15" "MOD_LoadBmodel: funny lump size" );
	}
	count = (unsigned int)l->filelen >> 2;

	cm.leafbrushes = (int *)Hunk_AllocInternal( count * sizeof( int ) + sizeof( int ) );
	cm.numLeafBrushes = count;

	out = cm.leafbrushes;
	for ( i = 0; i < count; i++, in++, out++ ) {
#ifdef SINGLEPLAYER
		*out = LittleLong( *in );
#else
		*out = *in;
#endif
	}
}

static void CMod_LoadLeafSurfaces( lump_t *l ) {
	const int *in;
	int *out;
	int count, i;

	in = (const int *)( cmod_base + l->fileofs );
	if ( l->filelen & 3 ) {
		Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafSurfaces: funny lump size" );
	}
	count = (unsigned int)l->filelen >> 2;

	cm.leafsurfaces = (int *)Hunk_AllocInternal( count * sizeof( int ) );
	cm.numLeafSurfaces = count;

	out = cm.leafsurfaces;
	for ( i = 0; i < count; i++, in++, out++ ) {
#ifdef SINGLEPLAYER
		*out = LittleLong( *in );
#else
		*out = *in;
#endif
	}
}

#define MAX_TERRAIN_VERTS       0x2000
#define MAX_TERRAIN_INDEXES     0xC000

static void CMod_LoadLeafCurvesAndTerrain( lump_t *surfLump, lump_t *vertLump,
										   lump_t *indexLump ) {
	const dcollisionsurface_t *in;
	const float *verts;
	const short *indexes;
	cPatch_t *out;
	int count, i, j, n;
	vec3_t points[MAX_TERRAIN_VERTS];
	short heightIndexes[MAX_TERRAIN_INDEXES];

	in = (const dcollisionsurface_t *)( cmod_base + surfLump->fileofs );
	if ( surfLump->filelen & 15 ) {
		Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafpatchesAndTerrain: funny lump size" );
	}
	count = (unsigned int)surfLump->filelen >> 4;

	verts = (const float *)( cmod_base + vertLump->fileofs );
	if ( (unsigned int)vertLump->filelen % 12 ) {
		Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafpatchesAndTerrain: funny lump size" );
	}

	indexes = (const short *)( cmod_base + indexLump->fileofs );
	if ( indexLump->filelen & 1 ) {
		Com_Error( ERR_DROP, "\x15" "CMod_LoadLeafpatchesAndTerrain: funny lump size" );
	}

	cm.numPatches = count;
	cm.patches = (cPatch_t *)Hunk_AllocInternal( count * sizeof( cPatch_t ) );

	out = cm.patches;
	for ( i = 0; i < count; i++, in++, out++ ) {
#ifdef SINGLEPLAYER
		n = LittleShort( in->materialIndex );
#else
		n = ( in->materialIndex );
#endif
		out->checkcount = 0;
		out->shaderNum = n;
		out->contents = cm.shaders[n].contentFlags;

		if ( in->isTerrain ) {
			const float *src;
			int numVerts;

			numVerts = LittleShort( in->a );
			if ( (unsigned int)numVerts > MAX_TERRAIN_VERTS ) {
				Com_Error( ERR_DROP,
						   "\x15" "CMod_LoadLeafpatchesAndTerrain: more than %i verts in terrain\n",
						   MAX_TERRAIN_VERTS );
			}
			src = verts + 3 * LittleLong( in->firstIndex );
			for ( j = 0; j < numVerts; j++, src += 3 ) {
				points[j][0] = LittleFloat( src[0] );
				points[j][1] = LittleFloat( src[1] );
				points[j][2] = LittleFloat( src[2] );
			}

			n = LittleShort( in->b );
			if ( (unsigned int)n > MAX_TERRAIN_INDEXES ) {
				Com_Error( ERR_DROP,
						   "\x15" "CMod_LoadLeafpatchesAndTerrain: more than %i indexes in terrain\n",
						   MAX_TERRAIN_INDEXES );
			}
			{
#ifdef SINGLEPLAYER
				const short *isrc = indexes + LittleLong( in->secondIndex );
				for ( j = 0; j < n; j++, isrc++ ) {
					heightIndexes[j] = LittleShort( *isrc );
				}
#else
				const short *isrc = indexes + in->secondIndex;
				for ( j = 0; j < n; j++ ) {
					heightIndexes[j] = ( isrc[j] );
				}
#endif
			}

			out->pc = NULL;
			out->tc = CM_GenerateTerrainCollide( n, heightIndexes,
												 numVerts, points,
												 &out->mins );
		} else {
			const float *src;
			int width, height;
			int maxError;

			width = LittleShort( in->a );
			height = LittleShort( in->b );
			n = width * height;
			if ( (unsigned int)n > MAX_TERRAIN_VERTS ) {
				Com_Error( ERR_DROP,
						   "\x15" "CMod_LoadLeafpatchesAndTerrain: more than %i verts in curve\n",
						   MAX_TERRAIN_VERTS );
			}
			src = verts + 3 * LittleLong( in->secondIndex );
			for ( j = 0; j < n; j++, src += 3 ) {
				points[j][0] = LittleFloat( src[0] );
				points[j][1] = LittleFloat( src[1] );
				points[j][2] = LittleFloat( src[2] );
			}

			maxError = LittleLong( in->firstIndex );
			out->pc = CM_GeneratePatchCollide( width, height, maxError,
												   points, &out->mins );
			out->tc = NULL;
		}

		if ( ( count & 3 ) == 3 ) {
			Sys_LoadingKeepAlive();
		}
	}
}

static void CMod_LoadEntityString( lump_t *l ) {
	const byte *entitySource; int entityOffset; cm.entityString = (char *)Hunk_AllocInternal( l->filelen );
	cm.numEntityChars = l->filelen;
	entitySource=cmod_base; entityOffset=l->fileofs; Com_Memcpy( cm.entityString, entitySource + entityOffset, l->filelen );
}

static void CMod_LoadVisibility( lump_t *l ) {
	const int *in;
	unsigned int len;

	len = l->filelen;
	if ( !len ) {
		cm.clusterBytes = ( cm.numClusters + 31 ) & ~31;
		cm.visibility = (byte *)Hunk_AllocInternal( cm.clusterBytes );
		Com_Memset( cm.visibility, 255, cm.clusterBytes );
		return;
	}

	in = (const int *)( cmod_base + l->fileofs );
	cm.vised = qtrue;
	cm.visibility = (byte *)Hunk_AllocInternal( len );
	cm.numClusters = LittleLong( in[0] );
	cm.clusterBytes = LittleLong( in[1] );
	Com_Memcpy( cm.visibility, in + 2, len - 8 );
}

void CM_LoadMap( const char *name, qboolean clientload, int *checksum ) {
	dheader_t header;
	char mapName[MAX_QPATH];
	void *buf;
	int length;
	int i;

	if ( !name || !name[0] ) {
		Com_Error( ERR_DROP, "\x15" "CM_LoadMap: NULL name" );
	}

	Q_strncpyz( mapName, name, 64 );

	cm_noCurves = Cvar_Get( "cm_noCurves", "0", CVAR_CHEAT );
	cm_playerCurveClip = Cvar_Get( "cm_playerCurveClip", "1", CVAR_CHEAT | CVAR_ARCHIVE );

	Com_DPrintf( "CM_LoadMap( %s, %i )\n", mapName, clientload );

	if ( clientload && com_sv_running->integer ) {
		*checksum = cm_lastChecksum;
		return;
	}

	Com_Memset( &cm, 0, sizeof( cm ) );

	length = FS_ReadFile( mapName, &buf );
	if ( !buf ) {
		Com_Error( ERR_DROP, va( "EXE_ERR_COULDNT_LOAD\x15%s", mapName ) );
	}

	cm_lastChecksum = Com_BlockChecksum( buf, length );
	*checksum = cm_lastChecksum;

	header = *(dheader_t *)buf;
	for ( i = 0; i < sizeof( dheader_t ) / 4; i++ ) {
		( (int *)&header )[i] = LittleLong( ( (int *)&header )[i] );
	}

	if ( header.version != BSP_VERSION ) {
		Com_Error( ERR_DROP, va(
			"EXE_ERR_WRONG_MAP_VERSION_NUM\x15%s\x15(%i \x14" "EXE_ERR_SHOULD_BE\x15 %i)",
			mapName, header.version, BSP_VERSION ) );
	}

	cmod_base = (byte *)buf;

	CMod_LoadShaders( &header.lumps[LUMP_SHADERS] );
	CMod_LoadPlanes( &header.lumps[LUMP_PLANES] );
	CMod_LoadBrushes( &header.lumps[LUMP_BRUSHES], &header.lumps[LUMP_BRUSHSIDES] );
	CMod_LoadNodes( &header.lumps[LUMP_NODES] );
	CMod_LoadLeafs( &header.lumps[LUMP_LEAFS] );
	CMod_LoadLeafBrushes( &header.lumps[LUMP_LEAFBRUSHES] );
	CMod_LoadLeafSurfaces( &header.lumps[LUMP_LEAFSURFACES] );
	CMod_LoadLeafCurvesAndTerrain( &header.lumps[LUMP_COLLISIONSURFACES],
								   &header.lumps[LUMP_COLLISIONVERTS],
								   &header.lumps[LUMP_COLLISIONINDEX] );
	CMod_LoadSubmodels( &header.lumps[LUMP_MODELS] );
	CMod_LoadVisibility( &header.lumps[LUMP_VISIBILITY] );
	CMod_LoadEntityString( &header.lumps[LUMP_ENTITIES] );

	FS_FreeFile( buf );

	CM_InitBoxHull();
	CM_FloodAreaConnections();
	CM_ClearWorld();
	CM_LoadStaticModels();

	if ( !clientload ) {
		Q_strncpyz( cm.name, mapName, 64 );
	}
}

void CM_SaveLump( int lump, const void *data, int length, unsigned int *checksum ) {
	dheader_t header;
	void *buf;
	byte *out;
	qboolean wasReadOnly;
	size_t total;
	int ofs, i;

	FS_ReadFile( cm.name, &buf );
	if ( !buf ) {
		Com_Error( ERR_DROP, va( "EXE_ERR_COULDNT_LOAD\x15%s", cm.name ) );
	}

	header = *(dheader_t *)buf;
	for ( i=0;i<sizeof( dheader_t )/4;i++ ) { ((int *)&header)[i]=LittleLong( ((int *)&header)[i] ); }

	total = sizeof( dheader_t );
	for ( i = 0; i < HEADER_LUMPS; i++ ) {
		if ( i == lump ) {
			header.lumps[i].filelen = length;
		}
		total += ( header.lumps[i].filelen + 3 ) & ~3;
	}

	out = (byte *)Z_MallocInternal( total );

	ofs = sizeof( dheader_t );
	for ( i = 0; i < HEADER_LUMPS; i++ ) {
		if ( header.lumps[i].filelen ) {
			const void *src;

			if ( i != lump ) {
				src = (const byte *)buf + header.lumps[i].fileofs;
			} else {
				src = data;
			}
			Com_Memcpy( out + ofs, src, header.lumps[i].filelen );
		}
		header.lumps[i].fileofs = ofs;
		ofs += ( header.lumps[i].filelen + 3 ) & ~3;
	}

	for ( i=0;i<sizeof( dheader_t )/4;i++ ) { ((int *)&header)[i]=LittleLong( ((int *)&header)[i] ); }
	Com_Memcpy( out, &header, sizeof( dheader_t ) );

	wasReadOnly = FS_MakeReadOnly( cm.name, qfalse );
	FS_WriteFile( cm.name, out, ofs );

	if ( wasReadOnly ) {
		FS_MakeReadOnly( cm.name, qtrue );
	}

	if ( checksum ) {
		*checksum = Com_BlockChecksum( out, ofs );
	}

	Z_FreeInternal( out );
	FS_FreeFile( buf );
}

int CM_LoadLump( int lump, void **data ) {
	dheader_t header;
	fileHandle_t f;
	int len;
	int i;

	fs_loadingMode = 1;
	FS_FOpenFileRead( cm.name, &f, qfalse );
	if ( !f ) {
		Com_Error( ERR_DROP, va( "EXE_ERR_COULDNT_LOAD\x15%s", cm.name ) );
	}

	FS_Read( &header, sizeof( dheader_t ), f );
	for ( i = 0; i < sizeof( dheader_t ) / 4; i++ ) {
		( (int *)&header )[i] = LittleLong( ( (int *)&header )[i] );
	}

	len = header.lumps[lump].filelen;
	if ( !len ) {
		FS_FCloseFile( f );
		return 0;
	}

	FS_Seek( f, header.lumps[lump].fileofs - sizeof( dheader_t ), FS_SEEK_CUR );
	cm_lumpData = Hunk_AllocateTempMemoryInternal( len );
	FS_Read( cm_lumpData, len, f );
	FS_FCloseFile( f );

	*data = cm_lumpData;
	return len;
}


void CM_FreeLump( void ) {
	Hunk_FreeTempMemory( cm_lumpData );
}

cmodel_t *CM_ClipHandleToModel( clipHandle_t handle ) {
	if ( handle < 0 ) {
		Com_Error( ERR_DROP, "\x15" "CM_ClipHandleToModel: bad handle %i", handle );
	}
	if ( handle < cm.numSubModels ) {
		return &cm.cmodels[handle];
	}
	if ( handle == BOX_MODEL_HANDLE || handle == CAPSULE_MODEL_HANDLE ) {
		return &cm.box_model;
	}
	if ( handle < MAX_SUBMODELS ) {
		Com_Error( ERR_DROP, "\x15" "CM_ClipHandleToModel: bad handle %i < %i < %i",
				   cm.numSubModels, handle, MAX_SUBMODELS );
	}
	Com_Error( ERR_DROP, "\x15" "CM_ClipHandleToModel: bad handle %i",
			   handle + MAX_SUBMODELS );

	return NULL;
}

clipHandle_t CM_InlineModel( int index ) {
	if ( index < 0 || index >= cm.numSubModels ) {
		Com_Error( ERR_DROP, "\x15" "CM_InlineModel: bad number" );
	}
	return index;
}

int CM_NumClusters( void ) {
	return cm.numClusters;
}

int CM_NumInlineModels( void ) {
	return cm.numSubModels;
}

const char *CM_EntityString( void ) {
	return cm.entityString;
}

int CM_LeafCluster( int leafnum ) {
	return cm.leafs[leafnum].cluster;
}

int CM_LeafArea( int leafnum ) {
	return cm.leafs[leafnum].area;
}

void CM_InitBoxHull( void ) {
	int i;

	cm.box_brush = &cm.brushes[cm.numBrushes];
	cm.box_brush->numsides = 0;
	cm.box_brush->sides = NULL;
	cm.box_brush->contents = -1;
	cm.box_brush->axialShaderNum[0] = -1;
	cm.box_brush->axialShaderNum[1] = -1;
	cm.box_brush->axialShaderNum[2] = -1;
	cm.box_brush->axialShaderNum[3] = -1;
	cm.box_brush->axialShaderNum[4] = -1;
	cm.box_brush->axialShaderNum[5] = -1;

	cm.box_model.leaf.numLeafBrushes = 1;
	cm.box_model.leaf.firstLeafBrush = cm.numLeafBrushes;
	cm.leafbrushes[cm.numLeafBrushes] = cm.numBrushes;
}

clipHandle_t CM_TempBoxModel( const vec3_t mins, const vec3_t maxs,
							  int contents, qboolean capsule ) {
	VectorCopy( mins, cm.box_model.mins );
	VectorCopy( maxs, cm.box_model.maxs );

	VectorCopy( mins, cm.box_brush->mins );
	VectorCopy( maxs, cm.box_brush->maxs );
	cm.box_brush->contents = contents;

	return capsule ? CAPSULE_MODEL_HANDLE : BOX_MODEL_HANDLE;
}

int CM_TempBoxModelContents( int contents ) {
	( void )contents;
	return cm.box_brush->contents;
}

void CM_ModelBounds( clipHandle_t model, vec3_t mins, vec3_t maxs ) {
	cmodel_t *cmod;

	cmod = CM_ClipHandleToModel( model );
	VectorCopy( cmod->mins, mins );
	VectorCopy( cmod->maxs, maxs );
}
