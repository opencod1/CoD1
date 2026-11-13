/*
 * tr_bsp.c -- loads and prepares a map file for scene rendering.
 *
 * The lightmaps are packed into atlases and the surfaces go into vertex buffers;
 * the visibility data is cells, portals, AABB trees, cull groups and occluders.
 */

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "../qcommon/qcommon.h"
#include "tr_local.h"

byte *bspImageBase;
world_t s_worldData;

/* ------------------------------------------------------------------------- *
 *  Constants.
 * ------------------------------------------------------------------------- */
#define LIGHTMAP_SIZE            512      /* one source lightmap is 512x512 */
#define MAX_MAP_CORONAS          512
#define MAX_SPAWN_VARS           64       /* key/value pairs per entity */
#define SPAWN_VAR_CHARS            2048     /* key and value field sizes */
#define R_WORLD_SHADER_USAGE       8        /* R_FindShader "usage" for world faces */
#define R_CORONA_SHADER_USAGE      4

/* Static-vertex memory sources (shaderBuild_t::storageMode). */
#define VMEM_PRIMARY               1
#define VMEM_SECONDARY             2
#define VMEM_HUNK                  3

#define SHADER_OPT_BLOCK_MASK      0x3FF5F900   /* needsFlags that block optimization */

#define SHADER_SORT_PORTAL_BITS    1065353216 /* 1.0f as int -- shader->sort for portals */

/* where a source lightmap went in the merged atlases: which atlas, and the
 * sub-rect shift/scale */
typedef struct {
	short index;
	float shift[2];
	float scale[2];
} r_lightmapMerge_t;

/* Per-shader cursor shared by BeginShaderSurfaces and its BuildOptimizedSurface
 * calls. */
typedef struct {
	int          optimized;
	int          vertexBytes;
	int          firstVertex;
	int          storageMode;
	shader_t *shader;
} shaderBuild_t;

/* Interleaved vertex in the optimized world VBO stream. */
typedef struct {
	float  texCoord[2];
	float  lightmapCoord[2];
	byte   color[4];
	vec3_t position;
} interleavedVertex_t;

/* One parsed spawn-var record; record 0 is the classname pair. */
typedef struct {
	char key[SPAWN_VAR_CHARS];
	char value[SPAWN_VAR_CHARS];
} entityPair_t;

/*
===========================
R_ColorShiftLightingBytes

Overbright-scale one RGBA lightmap texel, renormalizing so the brightest
channel is preserved when the scale would overflow 255.
===========================
*/
void R_ColorShiftLightingBytes( byte *in, byte *out ) {
	int shift, r, g, b;

	shift = 1 - tr.overbrightBits;
	r = in[0] << shift;
	g = in[1] << shift;
	b = in[2] << shift;

	if ( (r | g | b) > 255 ) {
		int max;

		max = r > g ? r : g;
		max = max > b ? max : b;
		r = r * 255 / max;
		g = g * 255 / max;
		b = b * 255 / max;
	}
	out[0] = r;
	out[1] = g;
	out[2] = b;
	out[3] = in[3];
}

/*
============================
R_BuildLightmapMergability

Decide which source lightmaps go together in an atlas, the ones with the most
vertexes in shaders they share.  Fills atlasDimensions (in tiles) and
lightmapOrder, returns the number of source lightmaps.
============================
*/
int R_BuildLightmapMergability( lump_t *surfaceLump, int (*atlasDimensions)[2], int *lightmapOrder ) {
	dsurface_t *diskSurfaces;
	int              surfaceCount;
	int              originalLightmapCount;
	int              shaderIndex;
	int              lightmapNum;
	int              i;
	int              j;
	int              width;
	int              height;
	int              atlasCount;
	int              assignedCount;
	int              capacity;
	int              bestI;
	int              bestJ;
	int              slot;
	int              scratch[MAX_LIGHTMAPS];         /* per-shader vertex totals, then assigned markers */
	int              affinity[MAX_LIGHTMAPS][MAX_LIGHTMAPS];

	diskSurfaces = (dsurface_t *)(bspImageBase + surfaceLump->fileofs);
	if ( surfaceLump->filelen % sizeof( *diskSurfaces ) )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	surfaceCount = surfaceLump->filelen / sizeof( *diskSurfaces );

	originalLightmapCount = 0;
	for ( i = 0; i < surfaceCount; i++ ) {
#ifdef SINGLEPLAYER
		lightmapNum = LittleLong( diskSurfaces[i].lightmapNum );
		if ( originalLightmapCount <= lightmapNum )
			originalLightmapCount = lightmapNum + 1;
#else
		if ( originalLightmapCount <= diskSurfaces[i].lightmapNum )
			originalLightmapCount = diskSurfaces[i].lightmapNum + 1;
#endif
	}

	memset( scratch, 0, sizeof( scratch ) );
	memset( affinity, 0, sizeof( affinity ) );

	for ( shaderIndex = 0; shaderIndex < s_worldData.numShaders; shaderIndex++ ) {
		for ( i = 0; i < surfaceCount; i++ ) {
			if ( LittleLong( diskSurfaces[i].shaderNum ) == shaderIndex ) {
				lightmapNum = LittleLong( diskSurfaces[i].lightmapNum );
				if ( lightmapNum >= 0 )
					scratch[lightmapNum] += LittleLong( diskSurfaces[i].numVerts );
			}
		}

		for ( i = 0; i < originalLightmapCount; i++ ) {
			if ( !scratch[i] )
				continue;
			for ( j = i + 1; j < originalLightmapCount; j++ ) {
				if ( !scratch[j] )
					continue;
				affinity[i][j] += scratch[i] + scratch[j];
				if ( affinity[i][j] < 0 )
					affinity[i][j] = 0x7FFFFFFF;
				affinity[j][i] = affinity[i][j];
			}
			scratch[i] = 0;
		}
	}

	memset( scratch, 0, sizeof( scratch ) );

	atlasCount = 0;
	width = glConfig.maxTextureSize / LIGHTMAP_SIZE;
	height = glConfig.maxTextureSize / LIGHTMAP_SIZE;
	for ( assignedCount = 0; assignedCount < originalLightmapCount; atlasCount++ ) {
		while ( width * height > originalLightmapCount - assignedCount ) {
			if ( width >= height )
				width >>= 1;
			else
				height >>= 1;
		}

		capacity = width * height;
		if ( capacity >= 2 ) {
			/* strongest remaining pair */
			bestI = -1;
			bestJ = -1;
			for ( i = 0; i < originalLightmapCount; i++ ) {
				if ( scratch[i] )
					continue;
				for ( j = i + 1; j < originalLightmapCount; j++ ) {
					if ( !scratch[j] && (bestI < 0 || affinity[i][j] > affinity[bestI][bestJ]) ) {
						bestI = i;
						bestJ = j;
					}
				}
			}
			lightmapOrder[assignedCount++] = bestJ;
			lightmapOrder[assignedCount++] = bestI;
			scratch[bestJ] = 1;
			scratch[bestI] = 1;

			/* then grow the group by the lightmap closest to all of it */
			for ( slot = 2; slot < capacity; slot++ ) {
				for ( i = 0; i < originalLightmapCount; i++ ) {
					affinity[bestI][i] += affinity[bestJ][i];
					affinity[i][bestI] = affinity[bestI][i];
				}
				bestJ = -1;
				for ( i = 0; i < originalLightmapCount; i++ ) {
					if ( !scratch[i] && (bestJ < 0 || affinity[bestI][i] > affinity[bestI][bestJ]) )
						bestJ = i;
				}
				lightmapOrder[assignedCount++] = bestJ;
				scratch[bestJ] = 1;
			}
		} else {
			for ( i = 0; i < originalLightmapCount; i++ ) {
				if ( !scratch[i] ) {
					lightmapOrder[assignedCount++] = i;
					scratch[i] = 1;
					break;
				}
			}
		}

		atlasDimensions[atlasCount][0] = width;
		atlasDimensions[atlasCount][1] = height;
	}

	ri.Printf( PRINT_ALL, "%i merged lightmaps from %i original lightmaps\n", atlasCount, originalLightmapCount );
	return originalLightmapCount;
}

/*
=================
R_CopyLightmap

Overbright-copy one 512x512 source lightmap into the atlas at (col,row),
setting alpha to 255.
=================
*/
void R_CopyLightmap( byte *dst, byte *src, int destCol, int destRow, int atlasWidth ) {
	int row;
	int col;

	dst += 4 * (destCol + atlasWidth * destRow);
	for ( row = 0; row < LIGHTMAP_SIZE; ++row ) {
		for ( col = 0; col < LIGHTMAP_SIZE; ++col ) {
			R_ColorShiftLightingBytes( src, dst );
			dst[3] = -1;
			src += 3;
			dst += 4;
		}
		dst += 4 * atlasWidth - 4 * LIGHTMAP_SIZE;
	}
}

/*
=================
R_LoadLightmaps

Pack the source lightmaps into atlases and upload them.
=================
*/
void R_LoadLightmaps( lump_t *lightmapLump, lump_t *surfaceLump, r_lightmapMerge_t *placements ) {
	byte  *buf;
	int    len;
	int    originalLightmapCount;
	int    imageBytes;
	byte  *image;
	int    i;
	short  atlasIndex;
	int    consumed;
	short  tile;
	int    lightmapIndex;
	int    tileX;
	int    tileY;
	float invWidth;
	float invHeight;
	image_t     *lightmapImage;
	int    imageWidth;
	int    imageHeight;
	char  *name;
	int    atlasDimensions[MAX_LIGHTMAPS][2];
	int    lightmapOrder[MAX_LIGHTMAPS];

	len = lightmapLump->filelen;
	buf = (byte *)(bspImageBase + lightmapLump->fileofs);

	R_SyncRenderThread();

	originalLightmapCount = R_BuildLightmapMergability( surfaceLump, atlasDimensions, lightmapOrder );
	if ( len && 786432 * originalLightmapCount != len )   /* 512*512*3 per source lightmap */
		ri.Error( ERR_DROP, "\x15" "R_LoadLightmaps: incorrect lightmap lump size" );
	if ( r_fullbright->integer )
		len = 0;

	imageBytes = (atlasDimensions[0][0] * atlasDimensions[0][1]) << 20;   /* w*h * (512*512*4) */
	image = (byte *)ri.Hunk_AllocateTempMemory( imageBytes );
	if ( !len ) {
		for ( i = 0; i < imageBytes; i += 4 ) {
			image[i + 0] = tr.identityLightByte;
			image[i + 1] = tr.identityLightByte;
			image[i + 2] = tr.identityLightByte;
			image[i + 3] = 255;
		}
	}

	for ( atlasIndex = 0, consumed = 0; consumed < originalLightmapCount;
	      consumed += atlasDimensions[atlasIndex][0] * atlasDimensions[atlasIndex][1], atlasIndex++ ) {
		imageWidth = atlasDimensions[atlasIndex][0] << 9;
		imageHeight = atlasDimensions[atlasIndex][1] << 9;
		for ( tile = 0; tile < atlasDimensions[atlasIndex][0] * atlasDimensions[atlasIndex][1]; tile++ ) {
			lightmapIndex = lightmapOrder[tile + consumed];
			tileX = tile % atlasDimensions[atlasIndex][0];
			tileY = tile / atlasDimensions[atlasIndex][0];
			if ( len )
				R_CopyLightmap( image, buf + 786432 * lightmapIndex, tileX << 9, tileY << 9, imageWidth );

			invWidth = 1.0f / (float)atlasDimensions[atlasIndex][0];
			invHeight = 1.0f / (float)atlasDimensions[atlasIndex][1];
			placements[lightmapIndex].index = atlasIndex;
			placements[lightmapIndex].scale[0] = invWidth;
			placements[lightmapIndex].scale[1] = invHeight;
			placements[lightmapIndex].shift[0] = tileX * invWidth;
			placements[lightmapIndex].shift[1] = tileY * invHeight;
		}

		name = va( "*lightmap%d", atlasIndex );
		lightmapImage = R_AllocImage( name, GL_TEXTURE_2D, imageWidth, imageHeight, IMAGE_FLAG_LIGHTMAP | IMAGE_FLAG_CLAMP_S | IMAGE_FLAG_CLAMP_T, 3 );
		if ( !R_CreateImageInternal( lightmapImage, 0, image, GL_TEXTURE_2D, GL_RGBA ) ) {
			R_FreeImage( lightmapImage );
			lightmapImage = 0;
		}
		tr.lightmaps[atlasIndex] = lightmapImage;
	}
	tr.numLightmaps = atlasIndex;
	ri.Hunk_FreeTempMemory( image );
}

shader_t *ShaderForShaderNum( short shaderNum, short lightmapNum, int imageTrack ) {
	shader_t        *shader;
	dshader_t *dsh;

#ifdef SINGLEPLAYER
	shaderNum = LittleShort( shaderNum );
#endif
	if ( shaderNum < 0 || shaderNum >= s_worldData.numShaders )
		ri.Error( ERR_DROP, "\x15" "ShaderForShaderNum: bad num %i", shaderNum );
	dsh = &s_worldData.shaders[shaderNum];

	shader = R_FindShader( dsh->shader, lightmapNum, 1, imageTrack );
	if ( (shader->flags & SHADER_DEFAULTED) != 0 )
		return tr.defaultShader;
	return shader;
}

/*
=========================
LittleVertices_T2T2C4V3

Copy a disk surface's vertices into the mesh surface's arrays, with the lightmap
coords moved into the atlas, and generate its tangents and bitangents if it has
any.
=========================
*/
void LittleVertices_T2T2C4V3( const drawVert_t *vertices, srfTriangles_t *surface, int vertexCount,
                                     r_lightmapMerge_t *placement, int firstVertex ) {
	int i;

	for ( i = 0; i < vertexCount; ++i ) {
		if ( surface->normals ) {
			surface->normals[i][0] = LittleFloat( vertices[i].normal[0] );
			surface->normals[i][1] = LittleFloat( vertices[i].normal[1] );
			surface->normals[i][2] = LittleFloat( vertices[i].normal[2] );
		}
		surface->texCoords[i][0] = LittleFloat( vertices[i].st[0] );
		surface->texCoords[i][1] = LittleFloat( vertices[i].st[1] );
		surface->lightmapCoords[i][0] = LittleFloat( vertices[i].lightmap[0] );
		surface->lightmapCoords[i][1] = LittleFloat( vertices[i].lightmap[1] );
		if ( placement ) {
			surface->lightmapCoords[i][0] = placement->scale[0] * surface->lightmapCoords[i][0] + placement->shift[0];
			surface->lightmapCoords[i][1] = placement->scale[1] * surface->lightmapCoords[i][1] + placement->shift[1];
		}
		surface->colors[i][0] = vertices[i].color[0];
		surface->colors[i][1] = vertices[i].color[1];
		surface->colors[i][2] = vertices[i].color[2];
		surface->colors[i][3] = vertices[i].color[3];
		surface->positions[i][0] = LittleFloat( vertices[i].xyz[0] );
		surface->positions[i][1] = LittleFloat( vertices[i].xyz[1] );
		surface->positions[i][2] = LittleFloat( vertices[i].xyz[2] );
		AddPointToBounds( surface->positions[i], surface->bounds[0], surface->bounds[1] );
	}

	if ( !surface->tangents || !surface->bitangents || !surface->normals )
		return;

	tess.numVertexes = surface->numVerts;
	tess.numIndexes = surface->numIndexes;
	tess.stageTangentsValid = 0;
	tess.stageBitangentsValid = 0;
	tess.requiresVertexBasis = 1;
	Com_Memcpy( tess.normal, surface->normals, surface->numVerts * sizeof( vec3_t ) );
	Com_Memcpy( tess.texCoords[0], surface->texCoords, 8 * surface->numVerts );
	Com_Memcpy( tess.xyz, surface->positions, surface->numVerts * sizeof( vec3_t ) );
	for ( i = 0; i < surface->numIndexes; ++i )
		tess.indexes[i] = surface->indexes[i] - firstVertex;
	RB_CalcTangentSpace();
	Com_Memcpy( surface->tangents, tess.stageTangents, surface->numVerts * sizeof( vec3_t ) );
	Com_Memcpy( surface->bitangents, tess.stageBitangents, surface->numVerts * sizeof( vec3_t ) );
	tess.numVertexes = 0;
	tess.numIndexes = 0;
	tess.stageTangentsValid = 0;
	tess.stageBitangentsValid = 0;
	tess.requiresVertexBasis = 0;
}

/*
=======================================
OptimizeVertices_T2T2C4V3_GenericOrNV

Interleave the mesh surface's arrays into the destination VBO stream in
place (software / NV back ends).
=======================================
*/
void OptimizeVertices_T2T2C4V3_GenericOrNV( srfTriangles_t *surface, interleavedVertex_t *vertices ) {
	int i;

	for ( i = 0; i < surface->numVerts; ++i ) {
		vertices[i].texCoord[0] = surface->texCoords[i][0];
		vertices[i].texCoord[1] = surface->texCoords[i][1];
		vertices[i].lightmapCoord[0] = surface->lightmapCoords[i][0];
		vertices[i].lightmapCoord[1] = surface->lightmapCoords[i][1];
		vertices[i].color[0] = surface->colors[i][0];
		vertices[i].color[1] = surface->colors[i][1];
		vertices[i].color[2] = surface->colors[i][2];
		vertices[i].color[3] = surface->colors[i][3];
		vertices[i].position[0] = surface->positions[i][0];
		vertices[i].position[1] = surface->positions[i][1];
		vertices[i].position[2] = surface->positions[i][2];
	}
}

/*
===============================
OptimizeVertices_T2T2C4V3_ATI

Interleave the mesh surface's arrays into a temp buffer and upload it to the
ATI object buffer.
===============================
*/
int OptimizeVertices_T2T2C4V3_ATI( srfTriangles_t *surface, int objectBuffer, int vertexOffset ) {
	int                  vertexBytes = 32 * surface->numVerts;
	interleavedVertex_t *vertices = (interleavedVertex_t *)ri.Hunk_AllocateTempMemory( vertexBytes );
	int                  i;

	for ( i = 0; i < surface->numVerts; ++i ) {
		vertices[i].texCoord[0] = surface->texCoords[i][0];
		vertices[i].texCoord[1] = surface->texCoords[i][1];
		vertices[i].lightmapCoord[0] = surface->lightmapCoords[i][0];
		vertices[i].lightmapCoord[1] = surface->lightmapCoords[i][1];
		vertices[i].color[0] = surface->colors[i][0];
		vertices[i].color[1] = surface->colors[i][1];
		vertices[i].color[2] = surface->colors[i][2];
		vertices[i].color[3] = surface->colors[i][3];
		vertices[i].position[0] = surface->positions[i][0];
		vertices[i].position[1] = surface->positions[i][1];
		vertices[i].position[2] = surface->positions[i][2];
	}
	qglUpdateObjectBufferATI( objectBuffer, vertexOffset, vertexBytes, vertices, GL_PRESERVE_ATI );
	return ri.Hunk_FreeTempMemory( vertices );
}

/*
===============================
OptimizeVertices_T2T2C4V3_ARB

Interleave the mesh surface's arrays into a temp buffer and upload it into
the ARB vertex buffer.
===============================
*/
int OptimizeVertices_T2T2C4V3_ARB( srfTriangles_t *surface, int vertexBuffer, int vertexOffset ) {
	int                  vertexBytes = 32 * surface->numVerts;
	interleavedVertex_t *vertices = (interleavedVertex_t *)ri.Hunk_AllocateTempMemory( vertexBytes );
	int                  i;

	for ( i = 0; i < surface->numVerts; ++i ) {
		vertices[i].texCoord[0] = surface->texCoords[i][0];
		vertices[i].texCoord[1] = surface->texCoords[i][1];
		vertices[i].lightmapCoord[0] = surface->lightmapCoords[i][0];
		vertices[i].lightmapCoord[1] = surface->lightmapCoords[i][1];
		vertices[i].color[0] = surface->colors[i][0];
		vertices[i].color[1] = surface->colors[i][1];
		vertices[i].color[2] = surface->colors[i][2];
		vertices[i].color[3] = surface->colors[i][3];
		vertices[i].position[0] = surface->positions[i][0];
		vertices[i].position[1] = surface->positions[i][1];
		vertices[i].position[2] = surface->positions[i][2];
	}
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, vertexBuffer );
	qglBufferSubDataARB( GL_ARRAY_BUFFER_ARB, vertexOffset, vertexBytes, vertices );
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
	return ri.Hunk_FreeTempMemory( vertices );
}

/*
=====================================
R_RefreshOptimizedWorldSurfaces_ARB

Re-upload every ARB-optimized world surface (used when the GL context's
buffers were lost).
=====================================
*/
void R_RefreshOptimizedWorldSurfaces_ARB( void ) {
	int i;

	for ( i = 0; i < tr.world->numsurfaces; ++i ) {
		srfTriangles_t *mesh = (srfTriangles_t *)tr.world->surfaces[i].data;

		if ( mesh->surfaceType == SF_OPTIMIZED_ARB ) {
			int firstVertex = mesh->indexes[0];
			int j;

			for ( j = 1; j < mesh->numIndexes; ++j ) {
				if ( firstVertex > mesh->indexes[j] )
					firstVertex = mesh->indexes[j];
			}
			OptimizeVertices_T2T2C4V3_ARB( mesh,
			    tr.world->surfaces[i].shader->optimizedVertexStorage,
			    32 * firstVertex );
		}
	}
}

/*
================================================
R_IncrementalRefreshOptimizedWorldSurfaces_ARB

Refresh one ARB-optimized world surface per call, round-robin.
================================================
*/
void R_IncrementalRefreshOptimizedWorldSurfaces_ARB( void ) {
	int start;

	if ( !tr.world )
		return;

	start = tr.worldRefreshSurfaceIndex;
	while ( 1 ) {
		srfTriangles_t *mesh;

		++tr.worldRefreshSurfaceIndex;
		if ( tr.worldRefreshSurfaceIndex == tr.world->numsurfaces )
			tr.worldRefreshSurfaceIndex = 0;
		if ( tr.worldRefreshSurfaceIndex == start )
			return;

		mesh = (srfTriangles_t *)tr.world->surfaces[tr.worldRefreshSurfaceIndex].data;
		if ( mesh->surfaceType == SF_OPTIMIZED_ARB ) {
			int firstVertex = mesh->indexes[0];
			int j;

			for ( j = 1; j < mesh->numIndexes; ++j ) {
				if ( firstVertex > mesh->indexes[j] )
					firstVertex = mesh->indexes[j];
			}
			OptimizeVertices_T2T2C4V3_ARB( mesh,
			    tr.world->surfaces[tr.worldRefreshSurfaceIndex].shader->optimizedVertexStorage,
			    32 * firstVertex );
			return;
		}
	}
}

/*
=================
AdjustColors

Run the shader's first stage color generator over the mesh surface's vertex
colors (baking rgbGen/alphaGen into the stored colors).
=================
*/
void AdjustColors( srfTriangles_t *surface, msurface_t *worldSurface ) {
	tess.numVertexes = surface->numVerts;
	memcpy( tess.vertexColors, surface->colors, 4 * surface->numVerts );
	RB_ComputeColors( worldSurface->shader->stages[0] );
	memcpy( surface->colors, tess.svars.colors, 4 * surface->numVerts );
	tess.numVertexes = 0;
}

/*
===================
CanOptimizeShader

True if every stage that isn't per light uses both texture units and the same
rgbGen/alphaGen as the first one.
===================
*/
int CanOptimizeShader( const shader_t *shader ) {
	int          i;

	if ( !r_optimizeWorld->integer
	  || !r_optimize->integer
	  || (shader->flags & SHADER_DEFAULTED) != 0
	  || (shader->needsFlags & SHADER_OPT_BLOCK_MASK) != 0
	  || !shader->numUnfoggedPasses
	  || *(int *)&shader->sort == SHADER_SORT_PORTAL_BITS ) {
		return 0;
	}

	for ( i = 0; i < shader->numUnfoggedPasses; ++i ) {
		if ( (shader->stages[i]->flags & SHADER_STAGE_PER_LIGHT) != 0 )
			continue;
		if ( shader->stages[i]->bundle[0].textureEnvMode == 0
		  || shader->stages[i]->bundle[1].textureEnvMode == 0
		  || shader->stages[i]->rgbGen != shader->stages[0]->rgbGen
		  || shader->stages[i]->alphaGen != shader->stages[0]->alphaGen ) {
			return 0;
		}
	}
	return 1;
}

/*
=====================
BeginShaderSurfaces

Choose the vertex storage for a shader's world surfaces, for BuildOptimizedSurface.
=====================
*/
void BeginShaderSurfaces( shader_t *shader, int vertexCount, shaderBuild_t *build ) {
	if ( vertexCount >= 0x10000 ) {
		ri.Error( ERR_DROP, "\x15" "surface with shader %s has more than 65,536 vertices\n", shader );
		return;
	}

	build->optimized = CanOptimizeShader( shader );
	build->vertexBytes = 32 * vertexCount;

	if ( build->optimized ) {
		shader->optimizedBackend = SF_OPTIMIZED_GENERIC;
		if ( glConfig.ARBVertexBufferObject ) {
			shader->optimizedVertexStorage = R_CreateBufferARB( GL_ARRAY_BUFFER_ARB, build->vertexBytes, 0, GL_STATIC_DRAW_ARB );
			if ( shader->optimizedVertexStorage ) {
				shader->optimizedBackend = SF_OPTIMIZED_ARB;
				build->storageMode = tr.vertexStorageMode;
			}
		} else if ( glConfig.NVVertexArrayRange ) {
			shader->optimizedBackend = SF_OPTIMIZED_NV;
			build->storageMode = R_AllocMemoryNV( VMEM_PRIMARY, build->vertexBytes, (void **)&shader->optimizedVertexStorage );
		} else if ( glConfig.ATIVertexArrayObject ) {
			build->storageMode = R_AllocMemoryATI( VMEM_SECONDARY, build->vertexBytes, &shader->optimizedVertexStorageOffset );
			if ( build->storageMode == VMEM_SECONDARY || build->storageMode == VMEM_PRIMARY ) {
				shader->optimizedBackend = SF_OPTIMIZED_ATI;
				if ( build->storageMode == VMEM_SECONDARY )
					shader->optimizedVertexStorage = tr.staticVertexMemorySecondary.memory;
				else
					shader->optimizedVertexStorage = tr.staticVertexMemoryPrimary.memory;
				build->storageMode = VMEM_HUNK;
			}
		}

		if ( shader->optimizedBackend == SF_OPTIMIZED_GENERIC ) {
			build->storageMode = VMEM_HUNK;
			shader->optimizedVertexStorage = (unsigned int)ri.Hunk_Alloc( build->vertexBytes );
		}
	} else {
		shader->optimizedBackend = SF_TRIANGLES;
		build->storageMode = tr.vertexStorageMode;
	}
	build->shader = shader;
	build->firstVertex = 0;
}

/*
=======================
BuildOptimizedSurface

Build the mesh surface of a triangle soup and put its vertices into the storage
BeginShaderSurfaces chose.
=======================
*/
int BuildOptimizedSurface( msurface_t *worldSurface, shaderBuild_t *build, r_lightmapMerge_t *placement,
                                  int vertexCount, const drawVert_t *vertices, int indexCount, unsigned short *indices ) {
	int            canOptimize = CanOptimizeShader( worldSurface->shader );
	int            headerBytes = 2 * indexCount + 72;
	srfTriangles_t *surface = NULL;
	int            vec3Bytes = 12 * vertexCount;
	int            vec2Bytes = 8 * vertexCount;
	int            tangentBytes = 3 * vec3Bytes;
	int            i;

	surface = (srfTriangles_t *)ri.Hunk_Alloc( tangentBytes + 2 * vec2Bytes + 4 * vertexCount + vec3Bytes + headerBytes );
	surface->tangents = (vec3_t *)((byte *)surface + headerBytes);
	surface->bitangents = (vec3_t *)((byte *)surface->tangents + vec3Bytes);
	surface->normals = (vec3_t *)((byte *)surface->bitangents + vec3Bytes);
	surface->positions = (vec3_t *)((byte *)surface + tangentBytes + headerBytes);
	surface->texCoords = (float (*)[2])(surface->positions + vertexCount);
	surface->lightmapCoords = (float (*)[2])((byte *)surface->texCoords + vec2Bytes);
	surface->colors = (byte (*)[4])((byte *)surface->lightmapCoords + vec2Bytes);

	surface->surfaceType = worldSurface->shader->optimizedBackend;
	surface->storageMode = build->storageMode;
	surface->numVerts = vertexCount;
	surface->numIndexes = indexCount;
	ClearBounds( surface->bounds[0], surface->bounds[1] );

	if ( LittleShort( indices[0] ) )
		ri.Error( ERR_DROP, "\x15" "First index is not 0 in triangle soup surface" );
	for ( i = 0; i < indexCount; ++i ) {
		if ( (short)LittleShort( surface->indexes[i] ) >= vertexCount )
			ri.Error( ERR_DROP, "\x15" "Bad index in triangle soup surface" );
		surface->indexes[i] = LittleShort( indices[i] ) + (unsigned short)build->firstVertex;
	}

	LittleVertices_T2T2C4V3( vertices, surface, vertexCount, placement, build->firstVertex );

	if ( canOptimize && worldSurface->shader->numUnfoggedPasses )
		AdjustColors( surface, worldSurface );

	switch ( surface->surfaceType ) {
		case SF_OPTIMIZED_GENERIC:
			OptimizeVertices_T2T2C4V3_GenericOrNV( surface, (interleavedVertex_t *)worldSurface->shader->optimizedVertexStorage
			                                                   + build->firstVertex );
			break;
		case SF_OPTIMIZED_ARB:
			OptimizeVertices_T2T2C4V3_ARB( surface, worldSurface->shader->optimizedVertexStorage,
			                               32 * build->firstVertex );
			break;
		case SF_OPTIMIZED_ATI:
			OptimizeVertices_T2T2C4V3_ATI( surface, worldSurface->shader->optimizedVertexStorage,
			                               worldSurface->shader->optimizedVertexStorageOffset
			                                  + 32 * build->firstVertex );
			break;
		case SF_OPTIMIZED_NV:
			OptimizeVertices_T2T2C4V3_GenericOrNV( surface, (interleavedVertex_t *)worldSurface->shader->optimizedVertexStorage
			                                                   + build->firstVertex );
			break;
	}

	surface->bounds[0][0] -= worldSurface->shader->boundsExpansion;
	surface->bounds[0][1] -= worldSurface->shader->boundsExpansion;
	surface->bounds[0][2] -= worldSurface->shader->boundsExpansion;
	surface->bounds[1][0] += worldSurface->shader->boundsExpansion;
	surface->bounds[1][1] += worldSurface->shader->boundsExpansion;
	surface->bounds[1][2] += worldSurface->shader->boundsExpansion;

	if ( build->optimized )
		build->firstVertex += vertexCount;
	worldSurface->data = (surfaceType_t *)surface;
	return 1;
}

/*
===================
ParseTriangleSoup

Resolve one disk surface's shader (honoring r_singleShader) and build its
optimized world surface.
===================
*/
void ParseTriangleSoup( const dsurface_t *diskSurface, shaderBuild_t *build, r_lightmapMerge_t *placements,
                              const drawVert_t *vertexBase, msurface_t *worldSurface, unsigned short *indexBase ) {
	short             lightmapNum = LittleShort( diskSurface->lightmapNum );
	int               vertexCount;
#ifdef SINGLEPLAYER
	int               indexCount;
#endif
	r_lightmapMerge_t *placement;

	worldSurface->shader = build->shader;
	if ( r_singleShader->integer ) {
		if ( (worldSurface->shader->flags & SHADER_SKY) == 0 )
			worldSurface->shader = tr.defaultShader;
	}

	vertexCount = LittleShort( diskSurface->numVerts );
#ifdef SINGLEPLAYER
	indexCount = LittleShort( diskSurface->numIndexes );
#endif
	if ( lightmapNum >= 0 )
		placement = &placements[lightmapNum];
	else
		placement = 0;

#ifdef SINGLEPLAYER
	BuildOptimizedSurface( worldSurface, build, placement, vertexCount,
	                       &vertexBase[LittleLong( diskSurface->firstVert )], indexCount,
	                       &indexBase[LittleLong( diskSurface->firstIndex )] );
#else
	{ BuildOptimizedSurface( worldSurface, build, placement,
	                             vertexCount,
	                             &vertexBase[diskSurface->firstVert],
	                             diskSurface->numIndexes,
	                             &indexBase[diskSurface->firstIndex] ); return; }
#endif
}

/*
=================
R_LoadSurfaces

Load the surfaces by shader and lightmap atlas, so the ones that share both end up
in one vertex buffer.  The sky surfaces are kept for R_AddSkySurfacesDPVS.
=================
*/
int R_LoadSurfaces( lump_t *surfaceLump, lump_t *vertexLump, lump_t *indexLump, r_lightmapMerge_t *placements ) {
	dsurface_t *diskSurfaces;
	const drawVert_t *vertexBase;
	unsigned short   *indexBase;
	int               surfaceCount;
	msurface_t       *out;
	int              *groupMarkers;
	int               groupMarker;
	shader_t             *skyShader;
	short             shaderIndex;
	short             lightmapIndex;
	int               i;
	shaderBuild_t     build;
	MSG               msg;

	diskSurfaces = (dsurface_t *)(bspImageBase + surfaceLump->fileofs);
	if ( (surfaceLump->filelen & 0xF) != 0 )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	surfaceCount = (unsigned int)surfaceLump->filelen >> 4;
	vertexBase = (const drawVert_t *)(bspImageBase + vertexLump->fileofs);
	if ( vertexLump->filelen % sizeof( *vertexBase ) )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	indexBase = (unsigned short *)(bspImageBase + indexLump->fileofs);
	if ( (indexLump->filelen & 1) != 0 )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );

	s_worldData.numsurfaces = surfaceCount;
	if ( !surfaceCount )
		ri.Error( ERR_DROP, "\x15" "LoadMap: no surfaces in %s", &s_worldData );

	s_worldData.surfaces = (msurface_t *)ri.Hunk_Alloc( s_worldData.numsurfaces * sizeof( msurface_t ) );
	out = s_worldData.surfaces;
	groupMarkers = (int *)ri.Hunk_AllocateTempMemory( surfaceCount * sizeof( *groupMarkers ) );
	memset( groupMarkers, 0, surfaceCount * sizeof( *groupMarkers ) );

	groupMarker = 0;
	skyShader = 0;
	for ( shaderIndex = 0; shaderIndex < s_worldData.numShaders; ++shaderIndex ) {
		for ( lightmapIndex = -1; lightmapIndex < tr.numLightmaps; ++lightmapIndex ) {
			int totalVerts;
			int selectedCount;

			++groupMarker;
			totalVerts = 0;
			selectedCount = 0;
			for ( i = 0; i < surfaceCount; ++i ) {
				short mappedLightmap;

				if ( LittleShort( diskSurfaces[i].shaderNum ) != shaderIndex )
					continue;
				mappedLightmap = LittleShort( diskSurfaces[i].lightmapNum );
				if ( mappedLightmap >= 0 )
					mappedLightmap = placements[mappedLightmap].index;
				if ( mappedLightmap != lightmapIndex )
					continue;

				totalVerts += LittleLong( diskSurfaces[i].numVerts );
				++selectedCount;
				groupMarkers[i] = groupMarker;
			}

			if ( totalVerts ) {
				shader_t *shader;

				shader = ShaderForShaderNum( shaderIndex, lightmapIndex, R_WORLD_SHADER_USAGE );
				BeginShaderSurfaces( shader, totalVerts, &build );

				if ( shader->optimalStageIteratorFunc == RB_StageIteratorSky ) {
					if ( lightmapIndex != -1 )
						ri.Error( ERR_DROP, "\x15" "sky shader '%s' has a lightmap\n", shader );
					if ( skyShader )
						ri.Error( ERR_DROP, "\x15" "more than one sky shader: at least '%s' and '%s'\n", shader, skyShader );
					skyShader = shader;
					s_worldData.skySurfaces = (msurface_t **)ri.Hunk_Alloc( selectedCount * sizeof( msurface_t * ) );
				}

				for ( i = 0; i < surfaceCount; ++i ) {
					if ( groupMarkers[i] != groupMarker )
						continue;
#ifdef SINGLEPLAYER
					ParseTriangleSoup( &diskSurfaces[i], &build, placements, vertexBase, &out[i], indexBase );
#else
					{
						short             lightmapNum;
						int               vertexCount;
						int               indexCount;
						r_lightmapMerge_t *placement;

						lightmapNum = diskSurfaces[i].lightmapNum;
						out[i].shader = build.shader;
						if ( r_singleShader->integer && (out[i].shader->flags & SHADER_SKY) == 0 )
							out[i].shader = tr.defaultShader;
						vertexCount = diskSurfaces[i].numVerts;
						indexCount = diskSurfaces[i].numIndexes;
						if ( lightmapNum >= 0 )
							placement = &placements[lightmapNum];
						else
							placement = 0;
						BuildOptimizedSurface( &out[i], &build, placement, vertexCount,
						                       &vertexBase[diskSurfaces[i].firstVert], indexCount,
						                       &indexBase[diskSurfaces[i].firstIndex] );
					}
#endif
					if ( shader->optimalStageIteratorFunc == RB_StageIteratorSky )
						s_worldData.skySurfaces[s_worldData.skySurfaceCount++] = &out[i];
				}
			}
		}

		/* keep the window responsive and the display awake */
		if ( PeekMessageA( &msg, 0, WM_POWERBROADCAST, WM_POWERBROADCAST, 0 ) ) {
			if ( GetMessageA( &msg, 0, WM_POWERBROADCAST, WM_POWERBROADCAST ) > 0 ) {
				TranslateMessage( &msg );
				DispatchMessageA( &msg );
			}
		}
		SetThreadExecutionState( ES_DISPLAY_REQUIRED );
	}
	return ri.Hunk_FreeTempMemory( groupMarkers );
}

/*
=================
R_LoadSubmodels

Create one renderer model named "*n" per BSP brush model, each owning its
contiguous world-surface span.
=================
*/
void R_LoadSubmodels( lump_t *l ) {
	dmodel_t *in;
	bmodel_t       *out;
	int             i, j, count;

	in = (dmodel_t *)(bspImageBase + l->fileofs);
	if ( l->filelen % sizeof( *in ) )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	count = l->filelen / sizeof( *in );

	s_worldData.bmodels = out = (bmodel_t *)ri.Hunk_Alloc( count * sizeof( *out ) );

	for ( i = 0; i < count; i++, in++, out++ ) {
		model_t *model;

		model = R_AllocModel();
		model->type = MOD_BRUSH;
		model->bmodel = out;
		Com_sprintf( model->name, sizeof( model->name ), "*%d", i );

		for ( j = 0; j < 3; j++ ) {
			out->bounds[0][j] = LittleFloat( in->mins[j] );
			out->bounds[1][j] = LittleFloat( in->maxs[j] );
		}

		out->firstSurface = s_worldData.surfaces + LittleLong( in->firstSurface );
		out->numSurfaces = LittleLong( in->numSurfaces );
	}
}

/*
====================
R_SetParentAndCell

Recursively set each node's parent and derive its DPVS cell: an internal node
inherits a concrete cell only when both subtrees resolve to the same cell.
====================
*/
void R_SetParentAndCell( mnode_t *node, mnode_t *parent ) {
	node->parent = parent;
	if ( node->contents != CONTENTS_NODE )
		return;
	R_SetParentAndCell( node->u.node.children[0], node );
	R_SetParentAndCell( node->u.node.children[1], node );
	node->cellIndex = -2;
	if ( node->u.node.children[0]->cellIndex == node->u.node.children[1]->cellIndex )
		node->cellIndex = node->u.node.children[0]->cellIndex;
}

/*
=====================
R_LoadNodesAndLeafs

A sun light that leads a leaf's lights is taken out of them (hasSunLight).
=====================
*/
void R_LoadNodesAndLeafs( lump_t *nodeLump, lump_t *leafLump ) {
	int            i, j, p;
	dnode_t *in;
	dleaf_t *inLeaf;
	mnode_t       *out;
	int            numNodes, numLeafs;

	in = (dnode_t *)(bspImageBase + nodeLump->fileofs);
	if ( nodeLump->filelen % sizeof( dnode_t ) || leafLump->filelen % sizeof( dleaf_t ) )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	numNodes = nodeLump->filelen / sizeof( dnode_t );
	numLeafs = leafLump->filelen / sizeof( dleaf_t );

	out = (mnode_t *)ri.Hunk_Alloc( (numNodes + numLeafs) * sizeof( *out ) );
	s_worldData.nodes = out;
	s_worldData.numnodes = numNodes + numLeafs;
	s_worldData.numDecisionNodes = numNodes;

	/* load nodes */
	for ( i = 0; i < numNodes; i++, in++, out++ ) {
#ifdef SINGLEPLAYER
		p = LittleLong( in->planeNum );
		out->u.node.plane = ri.CM_GetPlaneNum( p );
#else
		out->u.node.plane = ri.CM_GetPlaneNum( LittleLong( in->planeNum ) );
#endif
		out->contents = CONTENTS_NODE;

		for ( j = 0; j < 2; j++ ) {
			p = LittleLong( in->children[j] );
			if ( p >= 0 )
				out->u.node.children[j] = s_worldData.nodes + p;
			else
				out->u.node.children[j] = s_worldData.nodes + numNodes + (-1 - p);
		}
	}

	/* load leafs: cell, cluster and the indexed-light span, with a leading
	 * sun light split off */
	inLeaf = (dleaf_t *)(bspImageBase + leafLump->fileofs);
	for ( i = 0; i < numLeafs; i++, inLeaf++, out++ ) {
#ifdef SINGLEPLAYER
		out->cellIndex = inLeaf->cellNum;
		out->u.leaf.cluster = LittleLong( inLeaf->cluster );
#else
		out->cellIndex = LittleLong( inLeaf->cellNum );
		out->u.leaf.cluster = LittleLong( inLeaf->cluster );
#endif
		if ( out->u.leaf.cluster >= s_worldData.numClusters )
			s_worldData.numClusters = out->u.leaf.cluster + 1;

		out->u.leaf.firstLightIndex = LittleLong( inLeaf->firstLightIndex );
		out->u.leaf.lightCount = LittleLong( inLeaf->numLights );
		out->u.leaf.hasSunLight = 0;
		if ( out->u.leaf.lightCount && s_worldData.lightIndexes[out->u.leaf.firstLightIndex] < 0 ) {
			out->u.leaf.firstLightIndex++;
			out->u.leaf.lightCount--;
			out->u.leaf.hasSunLight = 1;
		}
		if ( out->u.leaf.lightCount > 15 )
			ri.Error( ERR_DROP, "\x15" "R_LoadNodesAndLeafs: too many lights in leaf. The map needs to be recompiled." );
	}

	/* chain descendants */
	R_SetParentAndCell( s_worldData.nodes, 0 );
}

/*
=================
R_LoadShaders

Copy the disk shader table into the world data.
=================
*/
void R_LoadShaders( lump_t *shaderLump ) {
	dshader_t *diskShaders = (dshader_t *)(bspImageBase + shaderLump->fileofs);
	dshader_t *out;
	int              count;
	int              i;

	if ( shaderLump->filelen % sizeof( *diskShaders ) )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	count = shaderLump->filelen / sizeof( *diskShaders );

	out = (dshader_t *)ri.Hunk_Alloc( count * sizeof( *out ) );
	s_worldData.shaders = out;
	s_worldData.numShaders = count;
	memcpy( out, diskShaders, count * sizeof( *out ) );

	for ( i = 0; i < count; ++i ) {
		out[i].surfaceFlags = LittleLong( out[i].surfaceFlags );
		out[i].contentFlags = LittleLong( out[i].contentFlags );
	}
}

extern const vec3_t s_luminanceWeights;

/*
=================
R_LoadLights

Set up the lights by their type and remember the sun light.
=================
*/
void R_LoadLights( lump_t *lightLump ) {
	bspDiskLight_t *diskLights = (bspDiskLight_t *)(bspImageBase + lightLump->fileofs);
	dlight_t       *lights;
	int             count;
	int             i;

	if ( lightLump->filelen % sizeof( *diskLights ) )
		ri.Error( ERR_DROP, "\x15" "R_LoadLights: funny lump size in %s", &s_worldData );
	count = lightLump->filelen / sizeof( *diskLights );

	lights = (dlight_t *)ri.Hunk_Alloc( count * sizeof( *lights ) );
	s_worldData.sunLight = NULL;
	s_worldData.lights = lights;
	s_worldData.lightCount = count;

	for ( i = count; i > 0; --i, ++diskLights, ++lights ) {
		bspDiskLight_t *disk = diskLights;
		dlight_t       *light = lights;
		vec3_t          color;
		float           scale;

		light->type = LittleLong( disk->type );
		color[0] = LittleFloat( disk->color[0] ) * tr.identityLight;
		color[1] = LittleFloat( disk->color[1] ) * tr.identityLight;
		color[2] = LittleFloat( disk->color[2] ) * tr.identityLight;
		light->intensity = DotProduct( color, s_luminanceWeights );
		scale = light->intensity;
		if ( scale != 0.0f )
			scale = 1.0f / scale;
		VectorScale( color, scale, light->color );

		if ( light->type == R_LIGHT_TYPE_SUN ) {
			light->ambient[0] = 0.0f;
			light->ambient[1] = 0.0f;
			light->ambient[2] = 0.0f;
			light->ambient[3] = 0.0f;
			Vector4Copy( s_worldData.sunDiffuseColor, light->diffuse );
#ifdef SINGLEPLAYER
			light->intensity = ( (float)( light->diffuse[1] * s_luminanceWeights[1] ) + light->diffuse[2] * s_luminanceWeights[2] + light->diffuse[0] * s_luminanceWeights[0] );
#else
			light->intensity = ( ( light->diffuse[0] * s_luminanceWeights[0] + light->diffuse[2] * s_luminanceWeights[2] )
			                   + light->diffuse[1] * s_luminanceWeights[1] );
#endif
			s_worldData.sunLight = light;
			s_worldData.diffuseSunIntensity = DotProduct( s_worldData.diffuseSunColor, s_luminanceWeights );
		} else {
			light->ambient[3] = 1.0f;
			light->diffuse[3] = 1.0f;
			VectorScale( color, 0.1f, light->ambient );
			VectorScale( color, 0.8f, light->diffuse );
		}

		light->specular[0] = 0.0f;
		light->specular[1] = 0.0f;
		light->specular[2] = 0.0f;
		light->specular[3] = 1.0f;
		light->constantAttenuation = 0.0f;
		light->linearAttenuation = 0.0f;
		light->quadraticAttenuation = 0.0f;
		light->spotCutoff = 180.0f;
		light->spotExponent = 0.0f;

		switch ( light->type ) {
			case 1:
				light->position[0] = LittleFloat( disk->direction[0] );
				light->position[1] = LittleFloat( disk->direction[1] );
				light->position[2] = LittleFloat( disk->direction[2] );
				light->position[3] = 0.0f;
				light->constantAttenuation = 1.0f;
				break;
			case 2:
				light->position[0] = LittleFloat( disk->position[0] );
				light->position[1] = LittleFloat( disk->position[1] );
				light->position[2] = LittleFloat( disk->position[2] );
				light->position[3] = 1.0f;
				light->quadraticAttenuation = 1.0f;
				break;
			case 3:
				light->position[0] = LittleFloat( disk->position[0] );
				light->position[1] = LittleFloat( disk->position[1] );
				light->position[2] = LittleFloat( disk->position[2] );
				light->position[3] = 1.0f;
				light->linearAttenuation = LittleFloat( disk->params.linearPoint.linearAttenuation );
				break;
			case 4:
				light->position[0] = LittleFloat( disk->position[0] );
				light->position[1] = LittleFloat( disk->position[1] );
				light->position[2] = LittleFloat( disk->position[2] );
				light->position[3] = 1.0f;
				light->quadraticAttenuation = LittleFloat( disk->params.customPoint.quadraticAttenuation );
				light->constantAttenuation = LittleFloat( disk->params.customPoint.constantAttenuation );
				break;
			case 5:
				light->position[0] = LittleFloat( disk->position[0] );
				light->position[1] = LittleFloat( disk->position[1] );
				light->position[2] = LittleFloat( disk->position[2] );
				light->position[3] = 1.0f;
				light->quadraticAttenuation = 1.0f;
				light->spotDirection[0] = -LittleFloat( disk->direction[0] );
				light->spotDirection[1] = -LittleFloat( disk->direction[1] );
				light->spotDirection[2] = -LittleFloat( disk->direction[2] );
				light->spotCutoff = acos( disk->params.spot.cutoffCos ) * ( 180.0 / M_PI );
				light->spotExponent = (double)LittleLong( disk->params.spot.exponent );
				break;
			case 7:
				light->position[0] = LittleFloat( disk->position[0] );
				light->position[1] = LittleFloat( disk->position[1] );
				light->position[2] = LittleFloat( disk->position[2] );
				light->position[3] = 1.0f;
				light->quadraticAttenuation = LittleFloat( disk->params.customSpot.quadraticAttenuation );
				light->constantAttenuation = LittleFloat( disk->params.customSpot.constantAttenuation );
				light->spotDirection[0] = -LittleFloat( disk->direction[0] );
				light->spotDirection[1] = -LittleFloat( disk->direction[1] );
				light->spotDirection[2] = -LittleFloat( disk->direction[2] );
				light->spotCutoff = acos( disk->params.customSpot.cutoffCos ) * ( 180.0 / M_PI );
				light->spotExponent = (double)LittleLong( disk->params.customSpot.exponent );
				break;
			default:
				break;
		}
	}
}

void R_LoadLightIndexes( lump_t *lightIndexLump ) {
	const unsigned short    *diskIndexes = (const unsigned short *)(bspImageBase + lightIndexLump->fileofs);
	int             count;
	unsigned short          *result;
	int             i;

	if ( (lightIndexLump->filelen & 1) != 0 )
		ri.Error( ERR_DROP, "\x15" "R_LoadLightIndexes: funny lump size in %s", &s_worldData );
	count = (unsigned int)lightIndexLump->filelen >> 1;

	result = (unsigned short *)ri.Hunk_Alloc( count * sizeof( *result ) );
	s_worldData.lightIndexes = (short *)result;
	s_worldData.lightIndexCount = count;
	for ( i = 0; i < count; ++i )
		result[i] = LittleShort( diskIndexes[i] );
}

/*
=====================
R_LoadLightVisCache

Restore the precompiled leaf/light visibility cache when the lump is present.
=====================
*/
void R_LoadLightVisCache( lump_t *lightVisLump ) {
	const lightVisDiskSlot_t *buffer = (const lightVisDiskSlot_t *)(bspImageBase + lightVisLump->fileofs);
	int     result = lightVisLump->filelen;

	if ( result > 0 ) {
		result = R_InitLightVisCacheFromBuffer( buffer, result );
		if ( !result )
			ri.Error( ERR_DROP, "\x15" "R_LoadLightVisCache: funny lump size in %s", &s_worldData );
	}
	return;
}

/*
=================
R_ValueForKey

Return an entity's value for a key (case-insensitive), searching from pair 1
since pair 0 is always the classname.
=================
*/
char *R_ValueForKey( int pairCount, const char *key, entityPair_t *pairs ) {
	int           i;

	for ( i = 1; i < pairCount; ++i ) {
		if ( !_stricmp( pairs[i].key, key ) )
			return pairs[i].value;
	}
	return 0;
}

float R_FloatForKey( const char *key, entityPair_t *pairs, int pairCount, float defaultValue ) {
	const char *value = R_ValueForKey( pairCount, key, pairs );
	if ( !value )
		return defaultValue;
	return atof( value );
}

int R_VectorForKey( const char *key, entityPair_t *pairs, int pairCount, float *out, const char *defaultValue ) {
	int         found = 1;
	const char *value = R_ValueForKey( pairCount, key, pairs );

	if ( !value ) {
		found = 0;
		value = defaultValue;
	}
	sscanf( value, "%f %f %f", out, out + 1, out + 2 );
	return found;
}

/*
=================
R_LoadMiscModel

Spawn a static model for one misc_model entity (origin, angles, scale and
precalculated lighting), skipping shadow-blob models.
=================
*/
void R_LoadMiscModel( int pairCount, entityPair_t *pairs ) {
	char   *model;
	float   angle;
	float   angles[3];
	float   origin[3];
	float   scale[3];
	float   lightingPrecalc[3];

	if ( !R_VectorForKey( "origin", pairs, pairCount, origin, "0 0 0" ) )
		ri.Error( ERR_DROP, "\x15" "R_LoadMiscModel: no origin specified\n" );

	model = R_ValueForKey( pairCount, "model", pairs );
	if ( !model )
		ri.Error( ERR_DROP, "\x15" "R_LoadMiscModel: no model specified in misc_model at (%.0f %.0f %.0f)\n",
		          origin[0], origin[1], origin[2] );

	if ( !_strnicmp( model, "xmodel/shadow_", 14 ) )
		return;

	angle = R_FloatForKey( "angle", pairs, pairCount, 0.0f );
	if ( angle != 0.0f ) {
		angles[1] = angle;
		angles[0] = 0;
		angles[2] = 0;
	} else {
		R_VectorForKey( "angles", pairs, pairCount, angles, "0 0 0" );
	}

	if ( !R_VectorForKey( "modelscale_vec", pairs, pairCount, scale, "1 1 1" ) ) {
		angle = R_FloatForKey( "modelscale", pairs, pairCount, 1.0f );
		scale[0] = angle;
		scale[1] = angle;
		scale[2] = angle;
	}

	R_VectorForKey( "lightingPrecalc", pairs, pairCount, lightingPrecalc, "1 1 1" );

	R_CreateStaticModel( &s_worldData, model, origin, angles, scale, lightingPrecalc );
}

/*
=================
R_LoadCorona

Parse one corona entity into the world corona table.
=================
*/
void R_LoadCorona( int pairCount, entityPair_t *pairs ) {
	dpvsCorona_t *corona;
	float        scale;
	float        color[3];

	if ( s_worldData.coronaCount >= MAX_MAP_CORONAS )
		ri.Error( ERR_DROP, va( "\x15" "MAX_MAP_CORONAS(%i) exceeded", MAX_MAP_CORONAS ) );

	corona = &s_worldData.coronas[s_worldData.coronaCount++];
	corona->shader = R_FindShader( "flareShader", -1, 1, R_CORONA_SHADER_USAGE );
	R_VectorForKey( "origin", pairs, pairCount, corona->origin, "0 0 0" );

	scale = R_FloatForKey( "scale", pairs, pairCount, 1.0f );
	if ( scale <= 0.0f )
		ri.Error( ERR_DROP, "\x15" "corona scale must be > 0" );
	corona->scale = scale * 25.5f;
	corona->zCutoff = R_FloatForKey( "zcutoff", pairs, pairCount, -0.15f );
	corona->zFadeOut = R_FloatForKey( "zfadeout", pairs, pairCount, -0.25f );

	R_VectorForKey( "dl_color", pairs, pairCount, color, "1 1 1" );
	corona->color[0] = (byte)min( 255.0f, max( 0.0f, (float)color[0] * 255.0f ) );
	corona->color[1] = (byte)min( 255.0f, max( 0.0f, (float)color[1] * 255.0f ) );
	corona->color[2] = (byte)min( 255.0f, max( 0.0f, (float)color[2] * 255.0f ) );
	corona->color[3] = 255;
}

/*
=================
R_LoadEntities

Read the lighting keys of the worldspawn and spawn the misc_models and coronas.
=================
*/
void R_LoadEntities( lump_t *entityLump ) {
	char   *data_p;
	char   *token;
	char    ambientKey[SPAWN_VAR_CHARS];
	char    ambientValue[SPAWN_VAR_CHARS];
	int     tempCoronas[4096];
	entityPair_t pairs[MAX_SPAWN_VARS];
	float   ambient;
	float   entityAmbientColor[3];
	float   diffuseFraction;
	float   sunColor[3];
	float   sunDiffuseColor[3];
	int     haveSunDiffuse;
	float   sunlight;
	float   sunDirection[3];
	float   sunScale;
	int     pairCount;

	data_p = (char *)(bspImageBase + entityLump->fileofs);
	s_worldData.entityString = (char *)ri.Hunk_Alloc( entityLump->filelen + 1 );
	strcpy( s_worldData.entityString, data_p );
	s_worldData.entityParsePoint = s_worldData.entityString;

	token = Com_Parse( &data_p );
	if ( !*token || *token != '{' )
		return;

	ambient = 0;
	haveSunDiffuse = 0;
	sunlight = 1.0f;
	diffuseFraction = 0.5f;
	VectorClear( entityAmbientColor );
	VectorClear( sunColor );
	VectorClear( sunDiffuseColor );

	while ( 1 ) {
		token = Com_Parse( &data_p );
		if ( !*token || *token == '}' )
			break;
		Q_strncpyz( ambientKey, token, 2048 );

		token = Com_Parse( &data_p );
		if ( !*token || *token == '}' )
			break;
		Q_strncpyz( ambientValue, token, 2048 );

		if ( !Q_stricmp( ambientKey, "ambient" ) ) {
			ambient = atof( ambientValue );
			if ( ambient > 2.0f ) {
				ri.Printf( PRINT_ALL, "^3WARNING: ambient too big, assuming it uses the old 0-255 scale instead of the proper 0-1 scale (value = '%s')\n",
				           ambientValue );
				ambient = ambient * ( 4.0f / 255.0f );
			}
		} else if ( !Q_stricmp( ambientKey, "_color" ) ) {
			sscanf( ambientValue, "%f %f %f", &entityAmbientColor[0], &entityAmbientColor[1], &entityAmbientColor[2] );
		} else if ( !Q_stricmp( ambientKey, "diffuseFraction" ) ) {
			diffuseFraction = atof( ambientValue );
		} else if ( !Q_stricmp( ambientKey, "suncolor" ) ) {
			sscanf( ambientValue, "%f %f %f", &sunColor[0], &sunColor[1], &sunColor[2] );
			ColorNormalize( sunColor, sunColor );
		} else if ( !Q_stricmp( ambientKey, "sundiffusecolor" ) ) {
			sscanf( ambientValue, "%f %f %f", &sunDiffuseColor[0], &sunDiffuseColor[1], &sunDiffuseColor[2] );
			ColorNormalize( sunDiffuseColor, sunDiffuseColor );
			haveSunDiffuse = 1;
		} else if ( !Q_stricmp( ambientKey, "sunlight" ) ) {
			sunlight = atof( ambientValue );
		} else if ( !Q_stricmp( ambientKey, "sundirection" ) ) {
			sscanf( ambientValue, "%f %f %f", &sunDirection[0], &sunDirection[1], &sunDirection[2] );
			AngleVectors( sunDirection, (float *)&tr.sunDirection, 0, 0 );
		}
	}

	s_worldData.entityAmbientBase[3] = 1.0f;
	if ( ambient != 0.0f && ColorNormalize( entityAmbientColor, entityAmbientColor ) != 0.0f ) {
		VectorScale( entityAmbientColor, tr.identityLight * ambient, s_worldData.entityAmbientBase );
		qglLightModelfv( GL_LIGHT_MODEL_AMBIENT, s_worldData.entityAmbientBase );
	}
	if ( !haveSunDiffuse ) {
		sunDiffuseColor[0] = sunColor[0];
		sunDiffuseColor[1] = sunColor[1];
		sunDiffuseColor[2] = sunColor[2];
	}

	s_worldData.sunDiffuseColor[3] = 1.0f;
	s_worldData.diffuseSunColor[3] = 1.0f;
	s_worldData.coronas = (dpvsCorona_t *)tempCoronas;
	s_worldData.coronaCount = 0;
	sunScale = (sunlight - ambient) * tr.identityLight;
	VectorScale( sunColor, ((float)1.0f - diffuseFraction) * sunScale, s_worldData.sunDiffuseColor );
	VectorScale( sunDiffuseColor, sunScale * diffuseFraction, s_worldData.diffuseSunColor );

	while ( 1 ) {
		token = Com_Parse( &data_p );
		if ( !*token || *token != '{' )
			break;

		pairs[0].key[0] = 0;
		pairCount = 1;
		while ( 1 ) {
			token = Com_Parse( &data_p );
			if ( !*token || *token == '}' )
				break;
			if ( !strcmp( token, "classname" ) ) {
				strcpy( pairs[0].key, token );
				strcpy( pairs[0].value, Com_Parse( &data_p ) );
			} else {
				if ( pairCount == MAX_SPAWN_VARS )
					ri.Error( ERR_DROP, "\x15" "R_LoadEntities: MAX_SPAWN_VARS (%i) reached\n", MAX_SPAWN_VARS );
				strcpy( pairs[pairCount].key, token );
				strcpy( pairs[pairCount].value, Com_Parse( &data_p ) );
				++pairCount;
			}
		}

		if ( !pairs[0].key[0] )
			ri.Error( ERR_DROP, "\x15" "R_LoadEntities: entity without a classname\n" );
		if ( !_stricmp( pairs[0].value, "misc_model" ) )
			R_LoadMiscModel( pairCount, pairs );
		else if ( !_stricmp( pairs[0].value, "corona" ) )
			R_LoadCorona( pairCount, pairs );
	}

	if ( s_worldData.coronaCount ) {
		s_worldData.coronas = (dpvsCorona_t *)ri.Hunk_Alloc( s_worldData.coronaCount * sizeof( dpvsCorona_t ) );
		Com_Memcpy( s_worldData.coronas, tempCoronas, s_worldData.coronaCount * sizeof( dpvsCorona_t ) );
	} else {
		s_worldData.coronas = NULL;
	}
}

/*
==================
R_GetEntityToken

Hand out one entity token at a time from the copied entity string, rewinding
to the start once exhausted.
==================
*/
int R_GetEntityToken( char *buffer, int bufferSize ) {
	char *token;

	if ( parseInfo->ungetReady ) {
		parseInfo->ungetReady = qfalse;
		s_worldData.entityParsePoint = parseInfo->backup_text;
		parseInfo->lines = parseInfo->backup_lines;
	}
	token = Com_ParseExt( &s_worldData.entityParsePoint, qtrue );
	Q_strncpyz( buffer, token, bufferSize );
	if ( s_worldData.entityParsePoint && *token )
		return 1;
	s_worldData.entityParsePoint = s_worldData.entityString;
	return 0;
}

/*
============================
R_FinishLoadingAABBTrees_r

Set up a node's children and bounds.  Returns the next free node index.
============================
*/
int R_FinishLoadingAABBTrees_r( dpvsAabbTree_t *tree, int nextTreeIndex ) {
	int              i;

	ClearBounds( tree->mins, tree->maxs );

	if ( !tree->childCount ) {
		for ( i = 0; i < tree->surfaceCount; ++i ) {
			srfTriangles_t *data = (srfTriangles_t *)tree->surfaces[i].data;
			ExpandBounds( data->bounds[0], tree->mins, data->bounds[1], tree->maxs );
		}
	} else {
		tree->children = &s_worldData.aabbTrees[nextTreeIndex];
		nextTreeIndex += tree->childCount;
		for ( i = 0; i < tree->childCount; ++i ) {
			nextTreeIndex = R_FinishLoadingAABBTrees_r( &tree->children[i], nextTreeIndex );
			ExpandBounds( tree->children[i].mins, tree->mins, tree->children[i].maxs, tree->maxs );
		}
	}
	return nextTreeIndex;
}

/*
=================
R_LoadAABBTrees

Load the per-cell surface AABB trees; the disk records encode child ownership
by depth-first order, resolved by R_FinishLoadingAABBTrees_r.
=================
*/
void R_LoadAABBTrees( lump_t *aabbTreeLump ) {
	bspDiskAabbTree_t *diskTrees = (bspDiskAabbTree_t *)(bspImageBase + aabbTreeLump->fileofs);
	dpvsAabbTree_t   *trees;
	int                count;
	int                result;
	int                i;

	if ( aabbTreeLump->filelen % sizeof( *diskTrees ) )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	count = aabbTreeLump->filelen / sizeof( *diskTrees );

	trees = (dpvsAabbTree_t *)ri.Hunk_Alloc( count * sizeof( *trees ) );
	s_worldData.aabbTrees = trees;
	s_worldData.aabbTreeCount = count;
	for ( i = 0; i < count; ++i ) {
		trees[i].surfaces = &s_worldData.surfaces[LittleLong( diskTrees[i].firstSurface )];
		trees[i].surfaceCount = LittleLong( diskTrees[i].surfaceCount );
		trees[i].childCount = LittleLong( diskTrees[i].childCount );
	}

	for ( result = 0; result < count; result = R_FinishLoadingAABBTrees_r( s_worldData.aabbTrees + result, result + 1 ) )
		;
	return;
}

/*
=================
R_LoadCells

Load the DPVS cells, resolving each disk index into a pointer.
The portal index is left as a byte offset for R_LoadPortals to resolve once
the portal table exists.
=================
*/
void R_LoadCells( lump_t *cellLump ) {
	bspDiskCell_t *diskCells = (bspDiskCell_t *)(bspImageBase + cellLump->fileofs);
	dpvsCell_t   *cells;
	int            count;
	int            result;
	int            i;

	if ( cellLump->filelen % sizeof( *diskCells ) )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	count = cellLump->filelen / sizeof( *diskCells );

	cells = (dpvsCell_t *)ri.Hunk_Alloc( count * sizeof( dpvsCell_t ) );
	s_worldData.cells = cells;
	s_worldData.cellCount = count;
	for ( i = 0; i < count; ++i ) {
		cells[i].mins[0] = LittleFloat( diskCells[i].mins[0] );
		cells[i].mins[1] = LittleFloat( diskCells[i].mins[1] );
		cells[i].mins[2] = LittleFloat( diskCells[i].mins[2] );
		cells[i].maxs[0] = LittleFloat( diskCells[i].maxs[0] );
		cells[i].maxs[1] = LittleFloat( diskCells[i].maxs[1] );
		cells[i].maxs[2] = LittleFloat( diskCells[i].maxs[2] );
		cells[i].aabbTree = &s_worldData.aabbTrees[LittleLong( diskCells[i].aabbTreeIndex )];
		cells[i].portals = &s_worldData.portals[LittleLong( diskCells[i].firstPortal )];
		cells[i].portalCount = LittleLong( diskCells[i].portalCount );
		cells[i].cullGroups = &s_worldData.cullGroupIndexes[LittleLong( diskCells[i].firstCullGroup )];
		cells[i].cullGroupCount = LittleLong( diskCells[i].cullGroupCount );
		cells[i].occluders = &s_worldData.occluderIndexes[LittleLong( diskCells[i].firstOccluder )];
		cells[i].occluderCount = LittleLong( diskCells[i].occluderCount );
	}
	return;
}

void R_LoadPortalVerts( lump_t *portalVertexLump ) {
	vec3_t *diskVerts = (vec3_t *)(bspImageBase + portalVertexLump->fileofs);
	vec3_t *verts;
	int     count;
	int     i;

	if ( portalVertexLump->filelen % sizeof( *diskVerts ) )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	count = portalVertexLump->filelen / sizeof( *diskVerts );

	verts = (vec3_t *)ri.Hunk_Alloc( count * sizeof( *verts ) );
	s_worldData.portalVerts = verts;
	for ( i = 0; i < count; ++i ) {
		verts[i][0] = LittleFloat( diskVerts[i][0] );
		verts[i][1] = LittleFloat( diskVerts[i][1] );
		verts[i][2] = LittleFloat( diskVerts[i][2] );
	}
}

/*
=================
R_LoadPortals

Load the DPVS portals (plane, destination cell, and vertex span), then patch
each cell's first-portal byte offset into a real portal pointer.
=================
*/
void R_LoadPortals( lump_t *portalLump ) {
	bspDiskPortal_t *diskPortals = (bspDiskPortal_t *)(bspImageBase + portalLump->fileofs);
	dpvsPortal_t   *portals;
	int              count;
	int              i;

	if ( (portalLump->filelen & 0xF) != 0 )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	count = (unsigned int)portalLump->filelen >> 4;

	portals = (dpvsPortal_t *)ri.Hunk_Alloc( count * sizeof( *portals ) );
	s_worldData.portals = portals;
	s_worldData.portalCount = count;
	for ( i = 0; i < count; ++i ) {
		dpvsPlane_t *plane = &portals[i].plane;
		cplane_t       *collisionPlane = ri.CM_GetPlaneNum( LittleLong( diskPortals[i].planeIndex ) );

		portals[i].plane.normal[0] = collisionPlane->normal[0];
		portals[i].plane.normal[1] = collisionPlane->normal[1];
		portals[i].plane.normal[2] = collisionPlane->normal[2];
		portals[i].plane.distance = collisionPlane->dist;
		R_SetPlaneSidesDPVS( plane );
		portals[i].cell = &s_worldData.cells[LittleLong( diskPortals[i].cellIndex )];
		portals[i].vertices = &s_worldData.portalVerts[LittleLong( diskPortals[i].firstPortalVertex )];
		portals[i].vertexCount = LittleLong( diskPortals[i].portalVertexCount );
		portals[i].recursionActive = 0;
	}

	/* the cells were loaded first, with their portals still as offsets from zero */
	for ( i = 0; i < s_worldData.cellCount; ++i )
		s_worldData.cells[i].portals = &s_worldData.portals[(int)s_worldData.cells[i].portals / 36];
}

void R_LoadCullGroups( lump_t *l ) {
	bspDiskCullGroup_t *in;
	dpvsCullGroup_t   *out;
	int                 count;
	int                 i, j;

	in = (bspDiskCullGroup_t *)(bspImageBase + l->fileofs);
	if ( l->filelen % sizeof( *in ) )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	count = l->filelen / sizeof( *in );

	out = (dpvsCullGroup_t *)ri.Hunk_Alloc( count * sizeof( *out ) );
	s_worldData.cullGroups = out;
	s_worldData.cullGroupCount = count;
	for ( i = 0; i < count; i++ ) {
		for ( j = 0; j < 3; j++ ) {
			out[i].mins[j] = LittleFloat( in[i].mins[j] );
			out[i].maxs[j] = LittleFloat( in[i].maxs[j] );
		}
		out[i].surfaces = &s_worldData.surfaces[LittleLong( in[i].firstSurface )];
		out[i].surfaceCount = LittleLong( in[i].surfaceCount );
	}
}

void R_LoadCullGroupIndexes( lump_t *indexLump ) {
	const int          *diskIndexes = (const int *)(bspImageBase + indexLump->fileofs);
	dpvsCullGroup_t  **result;
	int                 count;
	int                 i;

	if ( (indexLump->filelen & 3) != 0 )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	count = (unsigned int)indexLump->filelen >> 2;

	result = (dpvsCullGroup_t **)ri.Hunk_Alloc( count * sizeof( *result ) );
	s_worldData.cullGroupIndexes = result;
	s_worldData.cullGroupIndexCount = count;
	for ( i = 0; i < count; ++i )
		result[i] = &s_worldData.cullGroups[LittleLong( diskIndexes[i] )];
}

/*
=================
R_LoadOccluders

The occluders' planes, edges and vertexes come from the plane-index, edge and
portal-vertex lumps.
=================
*/
void R_LoadOccluders( lump_t *occluderLumpArg, lump_t *planeIndexLumpArg, lump_t *edgeLumpArg ) {
	lump_t                *planeIndexLump = planeIndexLumpArg;
	lump_t                *occluderLump = occluderLumpArg;
	lump_t                *edgeLump = edgeLumpArg;
	bspDiskOccluder_t     *diskOccluders;
	const int             *diskPlaneIndexes;
	bspDiskOccluderEdge_t *diskEdges;
	dpvsOccluder_t       *occluders;
	dpvsPlane_t        *planes;
	dpvsOccluderEdge_t   *edges;
	int                    count;
	int                    i;
	int                    j;

	diskOccluders = (bspDiskOccluder_t *)(bspImageBase + occluderLump->fileofs);
	if ( occluderLump->filelen % sizeof( *diskOccluders ) )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	count = occluderLump->filelen / sizeof( *diskOccluders );
	occluders = (dpvsOccluder_t *)ri.Hunk_Alloc( count * sizeof( *occluders ) );

	diskPlaneIndexes = (const int *)(bspImageBase + planeIndexLump->fileofs);
	if ( (planeIndexLump->filelen & 3) != 0 )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	planes = (dpvsPlane_t *)ri.Hunk_Alloc( 20 * ((unsigned int)planeIndexLump->filelen >> 2) );

	diskEdges = (bspDiskOccluderEdge_t *)(bspImageBase + edgeLump->fileofs);
	if ( (edgeLump->filelen & 3) != 0 )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	{
		unsigned int edgeCount = edgeLump->filelen / sizeof( *diskEdges );
		edges = (dpvsOccluderEdge_t *)ri.Hunk_Alloc( edgeCount * sizeof( *edges ) );
	}

	s_worldData.occluders = occluders;
	s_worldData.occluderCount = count;
	for ( i = 0; i < count; ++i ) {
		dpvsOccluder_t   *occluder = &occluders[i];
		int                firstPlane;

		occluder->planeCount = LittleShort( diskOccluders[i].planeCount );
		firstPlane = LittleLong( diskOccluders[i].firstPlane );
		occluder->planes = &planes[firstPlane];
		for ( j = 0; j < occluder->planeCount; ++j ) {
			cplane_t *collisionPlane =
			    ri.CM_GetPlaneNum( LittleLong( diskPlaneIndexes[firstPlane + j] ) );
			VectorCopy( collisionPlane->normal, occluder->planes[j].normal );
			occluder->planes[j].distance = collisionPlane->dist;
			R_SetPlaneSidesDPVS( &occluder->planes[j] );
		}

		occluder->vertices = &s_worldData.portalVerts[LittleLong( diskOccluders[i].firstPortalVertex )];
		occluder->vertexCount = LittleLong( diskOccluders[i].portalVertexCount );
		occluder->edgeCount = LittleShort( diskOccluders[i].edgeCount );
		occluder->edges = &edges[LittleLong( diskOccluders[i].firstEdge )];
		for ( j = 0; j < occluder->edgeCount; ++j ) {
			bspDiskOccluderEdge_t *diskEdge = &diskEdges[j];
			occluder->edges[j].planes[0] = &occluder->planes[diskEdge->planeIndex[0]];
			occluder->edges[j].planes[1] = &occluder->planes[diskEdge->planeIndex[1]];
			occluder->edges[j].vertices[0] = &occluder->vertices[diskEdge->vertexIndex[0]];
			occluder->edges[j].vertices[1] = &occluder->vertices[diskEdge->vertexIndex[1]];
		}

		occluder->activePlaneCount = 0;
		occluder->activePlanes = 0;
	}
}

void R_LoadOccluderIndexes( lump_t *indexLump ) {
	const short     *diskIndexes = (const short *)(bspImageBase + indexLump->fileofs);
	dpvsOccluder_t **result;
	int              count;
	int              i;

	if ( (indexLump->filelen & 1) != 0 )
		ri.Error( ERR_DROP, "\x15" "LoadMap: funny lump size in %s", &s_worldData );
	count = (unsigned int)indexLump->filelen >> 1;

	result = (dpvsOccluder_t **)ri.Hunk_Alloc( count * sizeof( *result ) );
	s_worldData.occluderIndexes = result;
	s_worldData.occluderIndexCount = count;
	for ( i = 0; i < count; ++i )
		result[i] = &s_worldData.occluders[LittleShort( diskIndexes[i] )];
	return;
}

/*
=================
RE_LoadWorldMap

Called directly from cgame
=================
*/
int RE_LoadWorldMap( const char *name, unsigned int *checksum ) {
	void        *buffer;
	dheader_t *header;
	int          fileLength;
	byte           *hunkStart;
	unsigned int k;
	r_lightmapMerge_t placements[MAX_LIGHTMAPS];

	drawskyboxportal = 0;
	if ( tr.worldMapLoaded )
		ri.Error( ERR_DROP, "\x15" "ERROR: attempted to redundantly load world map\n" );
	R_InitStaticModelCache();

	/* default sun direction */
	tr.sunDirection[0] = 0.45f;
	tr.sunDirection[1] = 0.3f;
	tr.sunDirection[2] = 0.9f;
	R_FlushSun();
	tr.sunName[0] = 0;
	/* invalidate the fogs */
	glfogsettings[1].registered = 0;
	glfogsettings[2].registered = 0;
	glfogsettings[3].registered = 0;
	glfogsettings[5].registered = 0;
	glfogsettings[7].registered = 0;
	glfogsettings[4].registered = 0;
	VectorNormalize( (float *)&tr.sunDirection );
	tr.worldMapLoaded = 1;

	fileLength = ri.FS_ReadFile( name, &buffer );
	if ( !buffer )
		ri.Error( ERR_DROP, "\x15" "RE_LoadWorldMap: %s not found", name );
	if ( checksum )
		*checksum = Com_BlockChecksum( buffer, fileLength );

	tr.world = NULL;
	memset( &s_worldData, 0, sizeof( s_worldData ) );
	Q_strncpyz( (char *)&s_worldData, name, 64 );
	Q_strncpyz( s_worldData.baseName, Com_SkipPath( s_worldData.name ), 64 );
	Com_StripExtension( s_worldData.baseName, s_worldData.baseName );

	R_SetSkyBox( &s_worldData.skyBox );
	hunkStart = (byte *)ri.Hunk_Alloc( 0 );
	header = (dheader_t *)buffer;
	bspImageBase = buffer;
#ifdef SINGLEPLAYER
	k = LittleLong( header->version );
	if ( k != BSP_VERSION )
		ri.Error( ERR_DROP, va( "EXE_ERR_WRONG_MAP_VERSION_NUM\x15%s\x15(%i \x14" "EXE_ERR_SHOULD_BE\x15 %i)",
		               name, k, BSP_VERSION ) );
#else
	if ( header->version != BSP_VERSION )
		ri.Error( ERR_DROP, va( "EXE_ERR_WRONG_MAP_VERSION_NUM\x15%s\x15(%i \x14" "EXE_ERR_SHOULD_BE\x15 %i)",
		               name, header->version, BSP_VERSION ) );
#endif

	/* swap all the lumps */
	for ( k = 0; k < sizeof( dheader_t ) / 4; ++k )
		((int *)header)[k] = LittleLong( ((int *)header)[k] );

	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	R_LoadShaders( &header->lumps[LUMP_SHADERS] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	R_LoadLightmaps( &header->lumps[LUMP_LIGHTMAPS], &header->lumps[LUMP_SURFACES], placements );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	ri.Printf( PRINT_ALL, "Loading surfaces...\n" );
	R_LoadSurfaces( &header->lumps[LUMP_SURFACES], &header->lumps[LUMP_DRAWVERTS],
	                &header->lumps[LUMP_DRAWINDEXES], placements );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	ri.Printf( PRINT_ALL, "Loading cull groups...\n" );
	R_LoadCullGroups( &header->lumps[LUMP_CULLGROUPS] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	R_LoadCullGroupIndexes( &header->lumps[LUMP_CULLGROUPINDEXES] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	ri.Printf( PRINT_ALL, "Loading visibility info...\n" );
	R_LoadPortalVerts( &header->lumps[LUMP_PORTALVERTS] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	R_LoadOccluders( &header->lumps[LUMP_OCCLUDERS], &header->lumps[LUMP_OCCLUDERPLANEINDEXES],
	                 &header->lumps[LUMP_OCCLUDEREDGES] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	R_LoadOccluderIndexes( &header->lumps[LUMP_OCCLUDERINDEXES] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	R_LoadAABBTrees( &header->lumps[LUMP_AABBTREES] );
	R_LoadCells( &header->lumps[LUMP_CELLS] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	R_LoadPortals( &header->lumps[LUMP_PORTALS] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	R_LoadLightIndexes( &header->lumps[LUMP_LIGHTINDEXES] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	R_LoadNodesAndLeafs( &header->lumps[LUMP_NODES], &header->lumps[LUMP_LEAFS] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	ri.Printf( PRINT_ALL, "Loading models and entities...\n" );
	R_LoadSubmodels( &header->lumps[LUMP_MODELS] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	R_LoadEntities( &header->lumps[LUMP_ENTITIES] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );
	ri.Printf( PRINT_ALL, "Loading lights...\n" );
	R_LoadLights( &header->lumps[LUMP_LIGHTS] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );

	R_LoadLightVisCache( &header->lumps[LUMP_LIGHTVISCACHE] );
	ri.Cmd_ExecuteText( 0, "updatescreen\n" );

	s_worldData.dataSize = (byte *)ri.Hunk_Alloc( 0 ) - hunkStart;
	tr.world = &s_worldData;
	if ( r_vc_compile->integer )
		R_PrecalcLightVisCache( checksum );
	R_InitLightVisHistory();
	if ( tr.sunName[0] )
		R_LoadSunThroughCvars( tr.sunName );
	return ri.FS_FreeFile( buffer );
}
#ifndef SINGLEPLAYER

/*
====================
R_SwapBspShort
====================
*/
void R_SwapBspShort( void ) {
}

/*
====================
R_SwapBspLong
====================
*/
void R_SwapBspLong( void ) {
}

/*
====================
R_SwapBspFloat
====================
*/
float R_SwapBspFloat( float f ) {
	return f;
}
#endif
