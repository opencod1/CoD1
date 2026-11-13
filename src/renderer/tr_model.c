/*
 * tr_model.c -- model loading and caching
 */

#include <float.h>
#include <malloc.h>
#include "../qcommon/qcommon.h"
#include "tr_local.h"

/* one (shader,surface) tex-coord remap record used by R_FixupXModelTexCoords */
typedef struct {
	shader_t *sourceShader;
	XSurface *sourceSurface;
	XSurface *remappedSurface;
} xsurfaceRemap_t;

model_t *R_GetModelByHandle( qhandle_t handle ) {
	return tr.models[handle];
}

XModel *RE_GetXModelByHandle( int handle ) {
	return tr.models[handle]->xmodel;
}


/*
===================
R_GetXModelBounds

The bounds of a DObj's surfaces along axis, inverted if it has the default model.
===================
*/
void R_GetXModelBounds( vec3_t axis[3], DObj *dobj, float *mins, float *maxs ) {
	int       surfaceCount;
	DSurface *surfaceRefs;
	int       partBits[4];
	int       lodIndex;
	int       i;
	float     positionsOut[3 * 8192];

	/* a child uses the default ("bad") model -> infinite/inverted bounds */
	if ( DObjBad( dobj ) ) {
		mins[0] = -FLT_MAX;
		mins[1] = -FLT_MAX;
		mins[2] = -FLT_MAX;
		maxs[0] = FLT_MAX;
		maxs[1] = FLT_MAX;
		maxs[2] = FLT_MAX;
		return;
	}

	mins[0] = FLT_MAX;
	mins[1] = FLT_MAX;
	mins[2] = FLT_MAX;
	maxs[0] = -FLT_MAX;
	maxs[1] = -FLT_MAX;
	maxs[2] = -FLT_MAX;

	lodIndex = 0;
	surfaceCount = DObjGetNumSurfaces( dobj, &lodIndex );
	surfaceRefs = (DSurface *)_alloca( surfaceCount * sizeof( DSurface ) );
	DObjGetSurfaces( partBits, dobj, surfaceRefs, &lodIndex );

	for ( i = 0; i < surfaceCount; ++i ) {
		const char *boneMat;
		XSurface *surf;
		int       vertexCount;
		int       j;
		int       k;
		const float *v;

		boneMat = (const char *)( ( dobj->matOffset[surfaceRefs[i].modelIndex] << 6 ) + (int)dobj->skel + 48 );
		surf = DObjGetSurface( surfaceRefs[i].modelIndex, dobj, surfaceRefs[i].subMatIndex, &lodIndex );
		vertexCount = XSurfaceGetNumVerts( surf );
		XSurfaceGetVerts( surf, boneMat, positionsOut, 0, 0 );

		for ( j = 0; j < vertexCount; ++j ) {
			v = &positionsOut[3 * j + 2];
			for ( k = 0; k < 3; ++k ) {
				float t = v[-2] * axis[0][k] + positionsOut[3 * j + 1] * axis[1][k] + v[0] * axis[2][k];
				if ( mins[k] > t ) mins[k] = t;
				if ( maxs[k] < t ) maxs[k] = t;
			}
		}
	}
}

void Hunk_AllocR_LoadXSkin( int size ) {
	Hunk_AllocInternal( size );
}

void Hunk_AllocR_LoadXSkinMesh( int size ) {
	Hunk_AllocInternal( size );
}

/*
=================
R_LoadXModel

Precache the XModel and look up the shader of each surface, "skins/<name>".  A
remapped shader is replaced by its target, a defaulted one by 0.
=================
*/
int R_LoadXModel( model_t *model, const char *name, int imageTrack ) {
	XModel          *xmodel;
	XModelInfo      *info;
	int              lodCount;
	int              totalSurfaceCount;
	unsigned short **shaderHandles;
	unsigned short  *surfaceHandle;
	int              lodIndex;
	char             shaderName[MAX_QPATH];

	if ( !tr.modelsFinishedLoading ) {
		tr.delayedImageGroup = ++tr.delayedImageGroupSequence;
	} else if ( r_errorOnConflicts->integer && !tr.ignorePrecacheErrorCount ) {
		ri.Error( ERR_DROP, "\x15" "model '%s' not precached\n", name );
	}

	xmodel = (XModel *)XModelPrecache(
	           name,
	           2,
	           (XModelAllocFn)Hunk_AllocXModelPrecache,
	           (XModelAllocFn)Hunk_AllocXModelPrecacheMesh );
	info = xmodel->info;
	lodCount = info->numLods;

	totalSurfaceCount = 0;
	for ( lodIndex = 0; lodIndex < lodCount; ++lodIndex )
		totalSurfaceCount += info->lodInfo[lodIndex].surfs->surfs->surfaceCount;

	shaderHandles = (unsigned short **)Hunk_AllocInternal( 2 * (totalSurfaceCount + 2 * lodCount) );
	surfaceHandle = (unsigned short *)&shaderHandles[lodCount];

	for ( lodIndex = 0; lodIndex < lodCount; ++lodIndex ) {
		XModelSurfsData *surfs        = xmodel->info->lodInfo[lodIndex].surfs->surfs;
		int              surfaceCount = surfs->surfaceCount;
		XSurface       **surfaces     = surfs->surfaces;
		int              surfaceIndex;

		shaderHandles[lodIndex] = surfaceHandle;
		surfaceHandle += surfaceCount;
		for ( surfaceIndex = 0; surfaceIndex < surfaceCount; ++surfaceIndex ) {
			unsigned short  nameIndex;
			const char     *surfaceName;
			char           *dst;
			char            c;
			shader_t       *shader;
			int             handle;

			strcpy( shaderName, "skins/" );
			nameIndex = xmodel->info->lodInfo[lodIndex].surfNames[surfaceIndex];
			if ( nameIndex )
				surfaceName = (const char *)(mt_buffer + 8 * nameIndex + 4);
			else
				surfaceName = "DEFAULT";
			dst = &shaderName[6];
			do {
				c = *surfaceName++;
				*dst++ = c;
			} while ( c );

			if ( tr.delayedImageGroup ) {
				tr.delayedImageGroupTriCount = surfaces[surfaceIndex]->triCount;
				tr.delayedImageGroupTileMode = surfaces[surfaceIndex]->tileMode;
			}

			shader = R_FindShader( shaderName, -1, 1, imageTrack );
			if ( shader->flags & SHADER_REMAPPED ) {
				ri.Printf( PRINT_WARNING, "WARNING: model '%s' not precached, bad texturing will result on some surfaces\n", name );
				shader = shader->remappedShader;
			}
			handle = !(shader->flags & SHADER_DEFAULTED) ? shader->index : 0;
			shaderHandles[lodIndex][surfaceIndex] = (unsigned short)handle;
		}
	}

	model->xmodel        = xmodel;
	model->type          = MOD_XMODEL;
	model->shaderHandles = shaderHandles;
	tr.delayedImageGroup         = 0;
	tr.delayedImageGroupTriCount = 0;
	return 0;
}

/*
========================
compare_xsurface_remap

qsort comparator: order by source surface, then source shader.
========================
*/
int compare_xsurface_remap( const void *a, const void *b ) {
	const xsurfaceRemap_t *remapA = (const xsurfaceRemap_t *)a;
	const xsurfaceRemap_t *remapB = (const xsurfaceRemap_t *)b;
	int result;

	result = (int)remapA->sourceSurface - (int)remapB->sourceSurface;
	if ( !result )
		result = remapA->sourceShader - remapB->sourceShader;
	return result;
}


/*
========================
R_FixupXModelTexCoords

Move the texture coordinates of surfaces with remapped shaders onto the texture
sheets.  A surface used with more than one shader is cloned for each.
========================
*/

void R_FixupXModelTexCoords( void ) {
	xsurfaceRemap_t remaps[65536];
	int        remapCount;
	int        modelIndex;
	model_t   *model;
	int        lodCount;
	int        lodIndex;
	int        surfaceCount;
	XSurface **surfaces;
	int        surfaceIndex;
	shader_t  *sourceShader;
	int        k;
	int        i;

	remapCount = 0;

	/* pass 1: collect unique (sourceShader, sourceSurface) pairs */
	for ( modelIndex = 1; modelIndex < tr.numModels; ++modelIndex ) {
		model = tr.models[modelIndex];
		if ( !model->xmodel )
			continue;

		lodCount = XModelGetNumLods( model->xmodel );
		for ( lodIndex = 0; lodIndex < lodCount; ++lodIndex ) {
			surfaceCount = XModelGetSurfaces( lodIndex, model->xmodel, &surfaces );
			for ( surfaceIndex = 0; surfaceIndex < surfaceCount; ++surfaceIndex ) {
				int handle = model->shaderHandles[lodIndex][surfaceIndex];

				if ( !handle )
					continue;

				sourceShader = tr.shaders[handle];
				if ( !( sourceShader->flags & SHADER_REMAPPED ) )
					sourceShader = 0;

				if ( remapCount == 0x10000 )
					ri.Error( ERR_DROP, "\x15" "More than %i xmodel surfaces need to be remapped\n"
					            "You may need to set r_optimizeTextures temporarily to 0\n"
					            "Eventually you want to use fewer unique model surfaces\n", 0x10000 );

				for ( k = 0; k < remapCount; ++k ) {
					if ( remaps[k].sourceSurface == surfaces[surfaceIndex]
						&& remaps[k].sourceShader == sourceShader )
						goto alreadyListed;
				}

				remaps[remapCount].sourceShader    = sourceShader;
				remaps[remapCount].sourceSurface   = surfaces[surfaceIndex];
				remaps[remapCount].remappedSurface = 0;
				++remapCount;
alreadyListed:
				;
			}
		}
	}

	if ( !remapCount )
		return;

	qsort_m( remaps, remapCount, sizeof( remaps[0] ), compare_xsurface_remap );

	/* pass 2: clone shared surfaces and remap their texture coordinates */
	for ( i = 0; i < remapCount; ++i ) {
		if ( i < remapCount && remaps[i + 1].sourceSurface == remaps[i].sourceSurface )
			remaps[i].remappedSurface = XSurfaceCloneSurface( remaps[i].sourceSurface, (XModelAllocFn)Hunk_AllocXModelPrecacheMesh );
		else
			remaps[i].remappedSurface = remaps[i].sourceSurface;

		if ( remaps[i].sourceShader ) {
			float scale[2];
			float offset[2];
			int   sourceU;
			int   sourceV;

			R_SetupTextureCoordinateRemap( remaps[i].sourceShader, scale, offset, &sourceU, &sourceV );
			XSurfaceRemapTextureCoordinates( remaps[i].remappedSurface, scale, offset, sourceU, sourceV );
		}
	}

	/* pass 3: point each surface at its remapped copy and fix shader handles */
	for ( modelIndex = 1; modelIndex < tr.numModels; ++modelIndex ) {
		model = tr.models[modelIndex];
		if ( !model->xmodel )
			continue;

		lodCount = XModelGetNumLods( model->xmodel );
		for ( lodIndex = 0; lodIndex < lodCount; ++lodIndex ) {
			surfaceCount = XModelGetSurfaces( lodIndex, model->xmodel, &surfaces );
			for ( surfaceIndex = 0; surfaceIndex < surfaceCount; ++surfaceIndex ) {
				int handle = model->shaderHandles[lodIndex][surfaceIndex];

				if ( !handle )
					continue;

				sourceShader = tr.shaders[handle];
				if ( !( sourceShader->flags & SHADER_REMAPPED ) )
					sourceShader = 0;
				else
					handle = sourceShader->remappedShader->index;
				model->shaderHandles[lodIndex][surfaceIndex] = (unsigned short)handle;

				for ( k = 0; k < remapCount; ++k ) {
					if ( remaps[k].sourceShader == sourceShader
						&& remaps[k].sourceSurface == surfaces[surfaceIndex] ) {
						surfaces[surfaceIndex] = remaps[k].remappedSurface;
						break;
					}
				}
			}
		}
	}
}

model_t *R_AllocModel( void ) {
	model_t *mod;

	if ( tr.numModels == 2048 )
		return 0;
	mod = (model_t *)ri.Hunk_Alloc( 96 );
	mod->index = tr.numModels;
	tr.models[tr.numModels++] = mod;
	return mod;
}

/*
==================
RE_RegisterModel

Loads in a model for the given name

Zero will be returned if the model fails to load.
An entry will be retained for failed models as an
optimization to prevent disk rescanning if they are
asked for again.
==================
*/
#ifdef SINGLEPLAYER
qhandle_t RE_RegisterModel( const char *name, int imageTrack ) {
	model_t *model;
	int      handle;
	char     firstChar;

	if ( !name || !*name )
		return 0;
	if ( strlen( name ) >= 0x40 ) {
		Com_Printf( "Model name exceeds MAX_QPATH\n" );
		return 0;
	}

	for ( handle = 1; handle < tr.numModels; ++handle ) {
		model = tr.models[handle];
		if ( !Q_stricmp( model->name, name ) ) {
			if ( model->type == MOD_BAD )
				return 0;
			return handle;
		}
	}

	model = R_AllocModel();
	if ( !model ) {
		ri.Printf( PRINT_WARNING, "RE_RegisterModel: R_AllocModel() failed for '%s'\n", name );
		return 0;
	}
	Q_strncpyz( model->name, name, 64 );
	R_SyncRenderThread();
	model->numLods = 0;
	if ( !_strnicmp( name, "xmodel", 6 ) ) {
		firstChar = name[6];
		if ( firstChar == '/' || firstChar == '\\' ) {
			R_LoadXModel( model, name + 7, imageTrack );
			return model->index;
		}
	}
	model->type = MOD_BAD;
	return 0;
}
#else
qhandle_t RE_RegisterModel( const char *name, int imageTrack ) {
	model_t    *model;
	int         handle;
	char        localName[MAX_QPATH];
	const char *src;
	char       *dst;
	char        c;

	if ( !name || !*name )
		return 0;
	if ( strlen( name ) >= 0x40 ) {
		Com_Printf( "Model name exceeds MAX_QPATH\n" );
		return 0;
	}

	/* the cache key uses forward slashes */
	src = name;
	dst = localName;
	do {
		c = *src;
		if ( c == '\\' )
			c = '/';
		*dst = c;
		src++;
		dst++;
	} while ( c );

	for ( handle = 1; handle < tr.numModels; ++handle ) {
		model = tr.models[handle];
		if ( !Q_stricmp( model->name, localName ) ) {
			if ( model->type == MOD_BAD )
				return 0;
			return handle;
		}
	}

	model = R_AllocModel();
	if ( !model ) {
		ri.Printf( PRINT_WARNING, "RE_RegisterModel: R_AllocModel() failed for '%s'\n", localName );
		return 0;
	}
	Q_strncpyz( model->name, localName, 64 );
	R_SyncRenderThread();
	model->numLods = 0;
	if ( !_strnicmp( localName, "xmodel/", 7 ) ) {
		R_LoadXModel( model, localName + 7, imageTrack );
		return model->index;
	}
	model->type = MOD_BAD;
	return 0;
}
#endif


/*
===================
R_OptimizeXModelSurfaces

When r_optimize is on, optimize each XModel's rigid surfaces into GPU vertex
buffers.  A surface is optimized when it is "large" or its shader handle is
unique within the LOD.
===================
*/
static void R_OptimizeXModelSurfaces( void ) {
	int largeSurface[1024];
	int modelIndex;

	if ( !r_optimize->integer || r_optimizeXModels->integer <= 0 )
		return;

	for ( modelIndex = 1; modelIndex < tr.numModels; ++modelIndex ) {
		model_t *model = tr.models[modelIndex];
		int      lodCount;
		int      lodIndex;

		if ( !model->xmodel )
			continue;

		lodCount = XModelGetNumLods( model->xmodel );
		for ( lodIndex = 0; lodIndex < lodCount; ++lodIndex ) {
			XSurface **surfaces;
			int        surfaceCount = XModelGetSurfaces( lodIndex, model->xmodel, &surfaces );
			int        surfaceIndex;

			for ( surfaceIndex = 0; surfaceIndex < surfaceCount; ++surfaceIndex ) {
				largeSurface[surfaceIndex] = 0;
				if ( model->shaderHandles[lodIndex][surfaceIndex]
					&& XSurfaceGetNumVerts( surfaces[surfaceIndex] ) >= r_optimizeXModels->integer )
					largeSurface[surfaceIndex] = 1;
			}

			for ( surfaceIndex = 0; surfaceIndex < surfaceCount; ++surfaceIndex ) {
				int       handle = model->shaderHandles[lodIndex][surfaceIndex];

				if ( !handle )
					continue;

				if ( !largeSurface[surfaceIndex] ) {
					int other;
					for ( other = 0; other < surfaceCount; ++other ) {
						/* a duplicate handle keeps this surface unoptimized */
						if ( other != surfaceIndex && model->shaderHandles[lodIndex][other] == handle
							&& !largeSurface[surfaceIndex] )
							goto nextSurface;
					}
				}

				XSurfaceOptimize( surfaces[surfaceIndex], (int (*)(int))Hunk_AllocXModelPrecacheMesh );
nextSurface:
				;
			}
		}
	}
	xmodel_animCheck = 1;
}

/*
========================
RE_FinishLoadingModels

Finalize the registered models: load delayed images, merge sheet shaders,
finish static models, fix up tex coords, then optimize the XModels.
========================
*/
void RE_FinishLoadingModels( void ) {
	R_LoadDelayedImages();
	tr.modelsFinishedLoading = 1;
	R_MergeShadersForImageSheets();
	R_FinishLoadingStaticModels();
	R_FixupXModelTexCoords();
	R_OptimizeXModelSurfaces();
}

int RE_SetIgnorePrecacheErrors( int ignore ) {
	if ( ignore )
		return ++tr.ignorePrecacheErrorCount;
	else
		return --tr.ignorePrecacheErrorCount;
}

int RE_GetIgnorePrecacheErrors( void ) {
	return tr.ignorePrecacheErrorCount != 0;
}

/*
======================
RE_BeginRegistration

Queues an empty pic, because the first stretch pic is never drawn.
======================
*/
void RE_BeginRegistration( glconfig_t *glConfigOut ) {
	backEndData_t *frame;
	unsigned int used;
	unsigned int result;
	int         *cmd;
	char        *shader;

	R_Init();
	*glConfigOut=glConfig;
	R_SyncRenderThread();
	frame = backEndData;
	tr.viewCluster = -1;
	RE_ClearFlares();
	RE_ClearScene();
	tr.registered = 1;
	used = frame->commands.used;
	result = used + 40;
	if ( result <= 0x3FFF8 ) {
		cmd = (int *)(frame->commands.cmds - 40 + result);
		frame->commands.used = result;
		if ( cmd ) {
			cmd[0] = 2;                    /* RC_STRETCH_PIC */
			if ( tr.numShaders <= 0 ) {
				ri.Printf( PRINT_WARNING, "R_GetShaderByHandle: out of range hShader '%d'\n", 0 );
				shader = (char *)tr.defaultShader;
			} else {
				shader = (char *)tr.shaders[0];
			}
			cmd[1] = (int)shader;
			result = 1065353216;           /* 1.0f */
			cmd[2] = 0;
			cmd[3] = 0;
			cmd[4] = 0;
			cmd[5] = 0;
			cmd[6] = 0;
			cmd[7] = 0;
			cmd[8] = 1065353216;           /* 1.0f */
			cmd[9] = 1065353216;           /* 1.0f */
		}
	}
	return;
}

void R_ModelInit( void ) {
	model_t *mod;

	tr.numModels = 0;
	mod = (model_t *)ri.Hunk_Alloc( 96 );
	mod->index = tr.numModels;
	tr.models[tr.numModels++] = mod;
	mod->type = MOD_BAD;
}

/*
=================
R_ModelBounds

Bounding box of a brush model; non-brush models report an all-zero box.
=================
*/
void R_ModelBounds( qhandle_t handle, float *mins, float *maxs ) {
	model_t *model = tr.models[handle];

	if ( model->bmodel ) {
		mins[0] = model->bmodel->bounds[0][0];
		mins[1] = model->bmodel->bounds[0][1];
		mins[2] = model->bmodel->bounds[0][2];
		maxs[0] = model->bmodel->bounds[1][0];
		maxs[1] = model->bmodel->bounds[1][1];
		maxs[2] = model->bmodel->bounds[1][2];
		return;
	}
	mins[0] = mins[1] = mins[2] = 0;
	maxs[0] = maxs[1] = maxs[2] = 0;
}

/*
======================
R_RefreshXModels_ARB

Refresh every XModel surface's ARB vertex buffer.
======================
*/
void R_RefreshXModels_ARB( int refreshFlags ) {
	int        modelIndex;
	int        lodIndex;
	int        lodCount;
	int        surfaceIndex;
	int        surfaceCount;
	XSurface **surfaces;

	for ( modelIndex = 0; modelIndex < tr.numModels; modelIndex++ ) {
		if ( !tr.models[modelIndex]->xmodel )
			continue;
		lodCount = XModelGetNumLods( tr.models[modelIndex]->xmodel );
		for ( lodIndex = 0; lodIndex < lodCount; lodIndex++ ) {
			surfaceCount = XModelGetSurfaces( lodIndex, tr.models[modelIndex]->xmodel, &surfaces );
			for ( surfaceIndex = 0; surfaceIndex < surfaceCount; surfaceIndex++ )
				XSurfaceRefresh_ARB( surfaces[surfaceIndex], refreshFlags );
		}
	}
}

/*
=================================
R_IncrementalRefreshXModels_ARB

Refresh at most one XModel surface per call, advancing the persistent
(model, LOD, surface) cursor.
=================================
*/
void R_IncrementalRefreshXModels_ARB( int refreshFlags ) {
	int        startModel;
	int        surfaceCount;
	int        lodCount;
	XSurface **surfaces;

nextLod:
	if ( tr.models[tr.xmodelRefreshModelIndex]->xmodel ) {
		surfaceCount = XModelGetSurfaces( tr.xmodelRefreshLodIndex, tr.models[tr.xmodelRefreshModelIndex]->xmodel, &surfaces );
		if ( ++tr.xmodelRefreshSurfaceIndex < surfaceCount ) {
			XSurfaceRefresh_ARB( surfaces[tr.xmodelRefreshSurfaceIndex], refreshFlags );
			return;
		}
		tr.xmodelRefreshSurfaceIndex = 0;
		lodCount = XModelGetNumLods( tr.models[tr.xmodelRefreshModelIndex]->xmodel );
		if ( ++tr.xmodelRefreshLodIndex < lodCount )
			goto nextLod;
	}

	tr.xmodelRefreshLodIndex = 0;
	startModel = tr.xmodelRefreshModelIndex;
	do {
		if ( ++tr.xmodelRefreshModelIndex >= tr.numModels )
			tr.xmodelRefreshModelIndex = 0;
		if ( tr.xmodelRefreshModelIndex == startModel )
			return;
	} while ( !tr.models[tr.xmodelRefreshModelIndex]->xmodel );
	goto nextLod;
}
