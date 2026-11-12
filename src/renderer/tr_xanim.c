/*
 * tr_xanim.c -- animated models: adding their surfaces to the view, and
 * transforming the rigid and weighted ones by the bone matrices of the DObj.
 */

#include <malloc.h>
#include "../qcommon/qcommon.h"
#include "tr_local.h"

#ifdef SINGLEPLAYER
#define R_DebugTransformVector( in, m, out )    LocalMatrixTransformVector44( in, m, out )
#endif


int R_CullModel( int unused, trRefEntity_t *entity ) {
	if ( !r_drawXModels->integer )
		return CULL_OUT;
	return entity->cullState;
}

/*
=====================
R_AddEntityDrawSurf

Add a surface of an xmodel entity, with the backend that can draw it, and its
stencil shadow.
=====================
*/
cvar_t *R_AddEntityDrawSurf( XSurface *surf, shader_t *shader, DObj *dobj, int childIndex ) {
	xmodelDrawSurf_t *ds;
	int               storage;
	cvar_t           *result;

	storage = tr.vertexStorageMode;
	ds = &tr.refdef.entitySurfaces[tr.refdef.entitySurfaceCount];
	if ( surf->boneOffset == -1 ) {
		ds->surfaceType = (sys_hasSSE != 0) + SF_XMODEL_WEIGHT;
		goto emit;
	}
	ds->surfaceType = (sys_hasSSE != 0) + SF_XMODEL_RIGID;
	if ( (shader->needsFlags & 0x3FF7FC00) == 0 ) {
		if ( surf->optimizedDataARB ) {
			ds->surfaceType = SF_XMODEL_RIGID_ARB;
			storage = tr.vertexStorageMode;
			goto emit;
		}
		if ( surf->optimizedDataNV ) {
			ds->surfaceType = SF_XMODEL_RIGID_NV;
			storage = *(int *)surf->optimizedDataNV;
		} else {
			if ( !surf->optimizedDataATI )
				goto emit;
			ds->surfaceType = SF_XMODEL_RIGID_ATI;
			storage = *(int *)surf->optimizedDataATI;
		}
	}
emit:
	ds->dobj = dobj;
	ds->surf = surf;
	ds->childIndex = childIndex;
	if ( tr.refdef.numDrawSurfs < 0x10000 ) {
		tr.refdef.drawSurfs[tr.refdef.numDrawSurfs].sort =
				tr.shiftedEntityNum | (((storage << 12) | shader->sortedIndex) << QSORT_SHADERNUM_SHIFT) | 4;
		tr.refdef.drawSurfs[tr.refdef.numDrawSurfs].surface = (surfaceType_t *)ds;
		++tr.refdef.numDrawSurfs;
	}
	result = r_shadows;
	++tr.refdef.entitySurfaceCount;
	if ( r_shadows->integer == 2 && shader->sort == 5.0f ) { /* SS_OPAQUE */
		R_AddDrawSurf( storage, tr.shadowShader, (surfaceType_t *)ds, 0, 0, 0 );
		return (cvar_t *)++tr.refdef.entitySurfaceCount;
	}
	return result;
}

/*
====================
R_DObjGetSurfIndex

Map a DObj child slot to a model handle.  A negative table entry is the
negated handle of a game-supplied model.
====================
*/
int R_DObjGetSurfIndex( DObj *dobj, int childSlot ) {
	short handle = dobj->childModelIndices[childSlot];
	int   index = handle;

	if ( index >= 0 )
		return index;
	return (short)ri.CG_GetGameModel( -handle );
}

/*
=========================
RB_TransformRigidVertex

Transform a rigid vertex position + normal by one bone matrix.
=========================
*/
void RB_TransformRigidVertex(
		float *position,
		float *normal,
		float *matrix,
		float *outPos,
		float *outNormal ) {
	outPos[0]    = position[1] * matrix[4] + position[0] * matrix[0]  + matrix[8]  * position[2] + matrix[12];
	outPos[1]    = position[1] * matrix[5] + matrix[9]  * position[2] + matrix[1]  * position[0] + matrix[13];
	outPos[2]    = position[1] * matrix[6] + matrix[10] * position[2] + matrix[2]  * position[0] + matrix[14];
	outNormal[0] = normal[1]   * matrix[4] + normal[0]  * matrix[0]   + normal[2]  * matrix[8];
	outNormal[1] = matrix[1]   * normal[0] + matrix[9]  * normal[2]   + normal[1]  * matrix[5];
	outNormal[2] = matrix[2]   * normal[0] + matrix[10] * normal[2]   + matrix[6]  * normal[1];
}

#ifdef SINGLEPLAYER
/*
=========================
LocalMatrixTransformVector44

A point through a 4x4 bone matrix, for the model debug boxes and axes.
=========================
*/
static void LocalMatrixTransformVector44( const vec3_t in, const float m[16], vec3_t out ) {
	out[0] = m[8] * in[2] + m[4] * in[1] + m[0] * in[0] + m[12];
	out[1] = m[1] * in[0] + m[9] * in[2] + m[5] * in[1] + m[13];
	out[2] = m[2] * in[0] + m[10] * in[2] + m[6] * in[1] + m[14];
}

#endif
/*
============================
RB_AccumulateWeightedPoint

Add one weighted bone influence to an already-transformed vertex position.
============================
*/
void RB_AccumulateWeightedPoint( float *point, float weight, float *matrix, float *outPos ) {
	outPos[0] = (matrix[4] * point[1] + matrix[8]  * point[2] + point[0] * matrix[0] + matrix[12]) * weight + outPos[0];
	outPos[1] = (matrix[5] * point[1] + matrix[9]  * point[2] + matrix[1] * point[0] + matrix[13]) * weight + outPos[1];
	outPos[2] = (matrix[6] * point[1] + matrix[10] * point[2] + matrix[2] * point[0] + matrix[14]) * weight + outPos[2];
}

static int s_boneBoxEdges[12][6] = {
	{ 0,0,0,  1,0,0 },
	{ 0,0,0,  0,1,0 },
	{ 1,1,0,  1,0,0 },
	{ 1,1,0,  0,1,0 },
	{ 0,0,1,  1,0,1 },
	{ 0,0,1,  0,1,1 },
	{ 1,1,1,  1,0,1 },
	{ 1,1,1,  0,1,1 },
	{ 0,0,0,  0,0,1 },
	{ 1,0,0,  1,0,1 },
	{ 0,1,0,  0,1,1 },
	{ 1,1,0,  1,1,1 }
};

/*
====================
R_XModelDebugBoxes

Draw the oriented bounding box of every DObj part whose bit is set in the
part mask, transformed by that part's bone matrix then the entity frame.
====================
*/
void R_XModelDebugBoxes( trRefEntity_t *ent, const char *partMask ) {
	DObj        *dobj;
	int          partCount;
	float      **partTable;
	float       *boneMat;
	const int  (*edge)[3];
	float        color[4];
	float        corner[3];
	float        pos[3];
	float        start[3];
	float        end[3];
	int          part;
	int          e;

	dobj = ent->e.dobj;
	partCount = dobj->numBones;
	partTable = (float **)alloca( 4 * partCount );
	DObjGetBoneInfo( (XBoneInfo **)partTable, dobj );
	boneMat = (float *)((ent->e.dobj->matOffset[0] << 6) + (int)ent->e.dobj->skel + 48);
	color[0] = 1.0f;
	color[1] = 1.0f;
	color[2] = 1.0f;
	color[3] = 0.0f;
	for ( part = 0; part < partCount; ++part, ++partTable ) {
		if ( (partMask[part >> 3] & (1 << (part & 7))) != 0 ) {
			const float (*box)[3] = (const float (*)[3])*partTable;

			edge = (const int (*)[3])s_boneBoxEdges;
			for ( e = 0; e < 12; ++e ) {
				/* each edge is two corner selectors: 0 = mins, 1 = maxs per axis */
				corner[0] = box[(*edge)[0]][0];
				corner[1] = box[(*edge)[1]][1];
				corner[2] = box[(*edge)[2]][2];
#ifdef SINGLEPLAYER
				R_DebugTransformVector( corner, &boneMat[16 * part], pos );
#else
				LocalMatrixTransformVector43( corner, &boneMat[16 * part], pos );
#endif
				MatrixTransformVector( pos, ent->e.axis, start );
				VectorAdd( start, ent->e.origin, start );
				++edge;
				corner[0] = box[(*edge)[0]][0];
				corner[1] = box[(*edge)[1]][1];
				corner[2] = box[(*edge)[2]][2];
				++edge;
#ifdef SINGLEPLAYER
				R_DebugTransformVector( corner, &boneMat[16 * part], pos );
#else
				LocalMatrixTransformVector43( corner, &boneMat[16 * part], pos );
#endif
				MatrixTransformVector( pos, ent->e.axis, end );
				VectorAdd( end, ent->e.origin, end );

				CL_AddDebugLine( start, end, color, 0, 0, 0 );
			}
		}
	}
}

/*
===================
R_XModelDebugAxes

Draw the X/Y/Z axes (red/green/blue, length 6) of every DObj part whose bit
is set in the part mask, in the part's bone frame then the entity frame.
===================
*/
void R_XModelDebugAxes( trRefEntity_t *ent, const char *partMask ) {
	DObj  *dobj;
	int    partCount;
	float *boneMat;
	float  axes[3][3];
	float  color[4];
	float  pos[3];
	float  start[3];
	float  end[3];
	int    part;
	int    axis;

	axes[0][0] = 6.0f;
	axes[0][1] = 0.0f;
	axes[0][2] = 0.0f;
	axes[1][0] = 0.0f;
	axes[1][1] = 6.0f;
	axes[1][2] = 0.0f;
	axes[2][0] = 0.0f;
	axes[2][1] = 0.0f;
	axes[2][2] = 6.0f;
	dobj = ent->e.dobj;
	partCount = dobj->numBones;
	boneMat = (float *)((dobj->matOffset[0] << 6) + (int)dobj->skel + 48);
	for ( part = 0; part < partCount; ++part ) {
		if ( (partMask[part >> 3] & (1 << (part & 7))) != 0 ) {
			for ( axis = 0; axis < 3; ++axis ) {
				color[0] = color[1] = color[2] = 0.0f;
				color[3] = 0.0f;
				color[axis] = 1.0f;

#ifdef SINGLEPLAYER
				R_DebugTransformVector( vec3_origin, &boneMat[16 * part], pos );
#else
				LocalMatrixTransformVector43( vec3_origin, &boneMat[16 * part], pos );
#endif
				MatrixTransformVector( pos, ent->e.axis, start );
				VectorAdd( start, ent->e.origin, start );

#ifdef SINGLEPLAYER
				R_DebugTransformVector( axes[axis], &boneMat[16 * part], pos );
#else
				LocalMatrixTransformVector43( axes[axis], &boneMat[16 * part], pos );
#endif
				MatrixTransformVector( pos, ent->e.axis, end );
				VectorAdd( end, ent->e.origin, end );

				CL_AddDebugLine( start, end, color, 0, 0, 0 );
			}
		}
	}
}

void R_XModelDebug( trRefEntity_t *ent, const unsigned char *partMask ) {
	int drew = 0;

	if ( !_stricmp( r_xdebug->string, "boxes" ) || !_stricmp( r_xdebug->string, "both" ) ) {
		drew = 1;
		R_XModelDebugBoxes( ent, (const char *)partMask );
	}
	if ( !_stricmp( r_xdebug->string, "axes" ) || !_stricmp( r_xdebug->string, "both" ) ) {
		drew = 1;
		R_XModelDebugAxes( ent, (const char *)partMask );
	}
	if ( !drew ) {
		Cvar_Set( "r_xdebug", "" );
		Com_Printf( "boxes - show bounding boxes\n" );
		Com_Printf( "axes - show axes\n" );
		Com_Printf( "both - show bounding boxes and axes\n" );
	}
}

/*
=====================
R_AddXModelSurfaces

Add an xmodel entity's surfaces to the draw lists.  With the default model it
only draws its boxes and axes, for developers.
=====================
*/
void R_AddXModelSurfaces( trRefEntity_t *ent ) {
	DObj           *dobj;
	int             skipDrawSurfs;
	int             childCount;
	int            *lods;
	int             surfaceCount;
	DSurface *surfList;
	int             partBits[4];
	float           lodDist;
	int             triCount;
	int             vertCount;
	int             needsLighting;
	int             childIndex;
	int             model;
	shader_t       *shader;
	XSurface       *surf;
	int             i;

	if ( (ent->e.renderfx & RF_THIRD_PERSON) != 0 && !tr.viewParms.isPortal )
		skipDrawSurfs = 1;
	else
		skipDrawSurfs = 0;

	dobj = ent->e.dobj;
	if ( !r_drawXModels->integer || ent->cullState == CULL_OUT )
		return;

	childCount = dobj->numModels;
	lods = (int *)alloca( 4 * childCount );
	lodDist = R_GetLodDist( &ent->e );
	for ( i = 0; i < childCount; ++i )
		lods[i] = XModelGetLodForDist( dobj->models[i], lodDist );

	surfaceCount = DObjGetNumSurfaces( dobj, lods );
	if ( surfaceCount + tr.refdef.entitySurfaceCount > MAX_ENTSURFS ) {
		if ( com_developer->integer )
			ri.Printf( PRINT_ALL, "WARNING: MAX_ENTSURFS exceeded\n" );
		return;
	}

	surfList = (DSurface *)alloca( 4 * surfaceCount );
	DObjGetSurfaces( partBits, dobj, surfList, lods );
	if ( ((int)ent->e.owner) ) {
		DObjCompleteHierarchyBits( dobj, (unsigned char *)partBits );
		ri.CG_DObjCalcPose( ent->e.owner, dobj, partBits );
	}

	/* a child using the default ("bad") collision model draws debug geometry only */
	if ( DObjBad( dobj ) ) {
		if ( com_developer->integer ) {
			R_XModelDebugBoxes( ent, (const char *)partBits );
			R_XModelDebugAxes( ent, (const char *)partBits );
		}
		return;
	}

	/* emit one entity draw surf per surface */
	needsLighting = 0;
	triCount = 0;
	vertCount = 0;
	for ( i = 0; i < surfaceCount; ++i ) {
		childIndex = surfList[i].modelIndex;
		model = R_DObjGetSurfIndex( dobj, childIndex );
		if ( model ) {
			shader = R_GetShaderByHandle(
			           tr.models[model]->shaderHandles[lods[childIndex]][surfList[i].subMatIndex] );
			if ( (shader->lightingFlags & SHADER_LIGHTING_ENTITY_MASK) != 0 )
				needsLighting = 1;
			if ( !skipDrawSurfs ) {
				surf = dobj->models[surfList[i].modelIndex]->info->lodInfo[lods[surfList[i].modelIndex]].surfs->surfs->surfaces[surfList[i].subMatIndex];
				R_AddEntityDrawSurf( surf, shader, dobj, surfList[i].modelIndex );
				triCount  += surf->triCount;
				vertCount += surf->vertCount;
			}
		}
	}

	if ( r_showtricounts->integer && (ent->e.renderfx & 0x18) == 0 ) {
		if ( r_showtricounts->integer == 2 )
			R_AddScaledDebugString( ent->e.origin, colorWhite, va( "%i", vertCount ) );
		else
			R_AddScaledDebugString( ent->e.origin, colorWhite, va( "%i", triCount ) );
	} else if ( r_showsurfcounts->integer && (ent->e.renderfx & 0x18) == 0 ) {
		/* count surfaces whose shader handle no earlier surface already used */
		int uniqueCount = 1;

		for ( i = 1; i < surfaceCount; ++i ) {
			int modelJ = surfList[i].modelIndex;
			int handleJ = R_DObjGetSurfIndex( dobj, modelJ );

			if ( handleJ ) {
				unsigned short **shJ = tr.models[handleJ]->shaderHandles;
				int              k;

				for ( k = 0; k < i; ++k ) {
					int modelK = surfList[k].modelIndex;
					int handleK = R_DObjGetSurfIndex( dobj, modelK );

					if ( handleK ) {
						unsigned short **shK = tr.models[handleK]->shaderHandles;

						if ( shJ[lods[modelJ]][surfList[i].subMatIndex] == shK[lods[modelK]][surfList[k].subMatIndex] )
							break;
					}
				}
				if ( i == k )
					++uniqueCount;
			}
		}
		R_AddScaledDebugString( ent->e.origin, colorWhite, va( "%i/%i", uniqueCount, surfaceCount ) );
	}

	if ( *r_xdebug->string )
		R_XModelDebug( ent, (const unsigned char *)partBits );
	if ( (!skipDrawSurfs || r_shadows->integer > 1) && needsLighting )
		R_SetupEntityLighting( ent, &tr.refdef );
}

/*
==================================
RB_SetModelMatrixForRigidSurface

Compose a rigid surface's bone matrix with backEnd.or.modelMatrix
and load it, so the fixed-function pipeline draws the surface's VBO in place.
==================================
*/
void RB_SetModelMatrixForRigidSurface( xmodelDrawSurf_t *ds ) {
	XSurface      *surf = ds->surf;
	DObj          *dobj = ds->dobj;
	const float   *bone;
	const GLfloat *mm;
	GLfloat        m[16];

	bone = (const float *)(surf->boneOffset
	                       + (dobj->matOffset[ds->childIndex] << 6)
	                       + (int)dobj->skel + 48);
	mm = backEnd.or.modelMatrix;
	m[0]  = mm[0] * bone[0]  + mm[8]  * bone[2]  + mm[4]  * bone[1];
	m[1]  = mm[1] * bone[0]  + mm[9]  * bone[2]  + mm[5]  * bone[1];
	m[2]  = mm[2] * bone[0]  + mm[10] * bone[2]  + mm[6]  * bone[1];
	m[3]  = 0.0f;
	m[4]  = mm[0] * bone[4]  + mm[4]  * bone[5]  + mm[8]  * bone[6];
	m[5]  = mm[1] * bone[4]  + mm[5]  * bone[5]  + mm[9]  * bone[6];
	m[6]  = mm[2] * bone[4]  + mm[6]  * bone[5]  + mm[10] * bone[6];
	m[7]  = 0.0f;
	m[8]  = mm[0] * bone[8]  + mm[4]  * bone[9]  + mm[8]  * bone[10];
	m[9]  = mm[1] * bone[8]  + mm[5]  * bone[9]  + mm[9]  * bone[10];
	m[10] = mm[2] * bone[8]  + mm[6]  * bone[9]  + mm[10] * bone[10];
	m[11] = 0.0f;
	m[12] = mm[0] * bone[12] + mm[4]  * bone[13] + mm[8]  * bone[14] + mm[12];
	m[13] = mm[1] * bone[12] + mm[5]  * bone[13] + mm[9]  * bone[14] + mm[13];
	m[14] = mm[2] * bone[12] + mm[6]  * bone[13] + mm[10] * bone[14] + mm[14];
	m[15] = 1.0f;
	qglLoadMatrixf( m );
}

/*
=======================
RB_SurfaceXModelRigid

Tessellate a rigid (single-bone) XModel surface: copy tex coords, then
transform each vertex by the surface's bone matrix.
=======================
*/
void RB_SurfaceXModelRigid( xmodelDrawSurf_t *ds ) {
	DObj              *dobj = ds->dobj;
	XSurface          *surf = ds->surf;
	int                vertexCount = surf->vertCount;
	int                indexCount = 3 * surf->triCount;
	unsigned short     baseVertex;
	XSurfaceRigidVert *vert;
	float             *xyz;
	float             *nrm;
	const float       *matrix;
	int                remaining;

	RB_CheckOverflow( vertexCount, indexCount );
	baseVertex = tess.numVertexes;
	tess.numVertexes += vertexCount;
	XSurfaceGetTris( (int)((char *)tess.indexes + 2 * tess.numIndexes), (int)surf, baseVertex );
	tess.numIndexes += indexCount;
	xyz = tess.xyz + 3 * baseVertex;
	nrm = tess.normal + 3 * baseVertex;
	vert = (XSurfaceRigidVert *)surf->verts;
	Com_Memcpy( (char *)tess.texCoords[0] + 8 * baseVertex, surf->texCoords, 8 * vertexCount );
	matrix = (const float *)(surf->boneOffset
	                         + (dobj->matOffset[ds->childIndex] << 6)
	                         + (int)dobj->skel + 48);
	remaining = vertexCount;
	while ( remaining ) {
		RB_TransformRigidVertex( vert->offset, vert->normal, (float *)matrix, xyz, nrm );
		++vert;
		xyz += 3;
		nrm += 3;
		--remaining;
	}
}

void RB_SurfaceXModelRigidSSE( xmodelDrawSurf_t *ds ) {
	XSurface                *surf = ds->surf;
	DObj                    *dobj = ds->dobj;
	int                      vertexCount = surf->vertCount;
	int                      indexCount = 3 * surf->triCount;
	unsigned short           baseVertex;
	const XSurfaceRigidVert *vert;
	const float             *m;
	float                   *xyz;
	float                   *nrm;

	RB_CheckOverflow( vertexCount, indexCount );
	baseVertex = tess.numVertexes;
	tess.numVertexes += vertexCount;
	XSurfaceGetTris( (int)((char *)tess.indexes + 2 * tess.numIndexes), (int)surf, baseVertex );
	tess.numIndexes += indexCount;
	xyz = tess.xyz + 3 * baseVertex;
	nrm = tess.normal + 3 * baseVertex;
	vert = (const XSurfaceRigidVert *)surf->verts;
	Com_Memcpy( (char *)tess.texCoords[0] + 8 * baseVertex, surf->texCoords, 8 * vertexCount );
	m = (const float *)(surf->boneOffset
	                    + (dobj->matOffset[ds->childIndex] << 6)
	                    + (int)dobj->skel + 48);
	/* movups stores 16 bytes, so every vertex spills into the next one's x */
	__asm
	{
		mov       eax, m
		movaps    xmm4, [eax]
		movaps    xmm5, [eax+10h]
		movaps    xmm6, [eax+20h]
		movaps    xmm7, [eax+30h]
		mov       esi, xyz
		mov       edi, nrm
		mov       ecx, vertexCount
		mov       edx, vert
	rigidVertLoop:
		prefetchnta [edx+80h]
		movss     xmm0, [edx+0Ch]
		movss     xmm1, [edx]
		shufps    xmm0, xmm0, 0
		shufps    xmm1, xmm1, 0
		mulps     xmm0, xmm4
		mulps     xmm1, xmm4
		movss     xmm2, [edx+10h]
		movss     xmm3, [edx+4]
		shufps    xmm2, xmm2, 0
		shufps    xmm3, xmm3, 0
		mulps     xmm2, xmm5
		mulps     xmm3, xmm5
		addps     xmm0, xmm2
		addps     xmm1, xmm3
		movss     xmm2, [edx+14h]
		movss     xmm3, [edx+8]
		add       edx, 18h
		shufps    xmm2, xmm2, 0
		shufps    xmm3, xmm3, 0
		mulps     xmm2, xmm6
		mulps     xmm3, xmm6
		addps     xmm0, xmm2
		addps     xmm1, xmm3
		movups    [edi], xmm1
		add       edi, 0Ch
		addps     xmm0, xmm7
		movups    [esi], xmm0
		add       esi, 0Ch
		dec       ecx
		jne       rigidVertLoop
	}
}

/*
==========================
RB_SurfaceXModelRigidARB

Draw a rigid XModel surface from its ARB vertex buffer object.
==========================
*/
int RB_SurfaceXModelRigidARB( xmodelDrawSurf_t *ds ) {
	XSurface      *surf;
	unsigned int  *arb;
	int            stageCount;
	int            i;
	int            result;
	int            texEnv[4];
	shaderStage_t *stage;
	GLsizei        count;

	if ( r_logFile->integer ) {
		char *msg = va(
		         "--- RB_SurfaceXModelRigidARB( %s ), model: %s ---\n",
		         tess.shader->name,
		         XModelGetName( ds->dobj->models[ds->childIndex] ) );
		GLimp_LogComment( msg );
	}
	RB_SetModelMatrixForRigidSurface( ds );
	surf = ds->surf;
	arb = (unsigned int *)surf->optimizedDataARB;
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_NORMAL_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, arb[0] );
	qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, arb[1] );
	qglNormalPointer( GL_FLOAT, 32, (const GLvoid *)8 );
	qglVertexPointer( 3, GL_FLOAT, 32, (const GLvoid *)0x14 );
	stageCount = tess.shader->numUnfoggedPasses;
	texEnv[0] = 0;
	i = 0;
	if ( stageCount > 0 ) {
		do {
			stage = tess.xstages[i];
			GL_State( stage->stateBits );
			RB_SetupMultitexture( stage, (GLvoid **)texEnv, 32 );
			count = 3 * surf->triCount;
			backEnd.pc.c_totalIndexes += count;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, count, GL_UNSIGNED_SHORT, 0 );
			++i;
		} while ( i < tess.shader->numUnfoggedPasses );
	}
	if ( r_showtris->integer ) {
		if ( (r_showtris->integer & 1) != 0 )
			qglDepthRange( 0.0, 0.1f );
		stage = tr.showTrisShader->stages[0];
		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 32 );
		if ( r_showtris->integer >= 5 ) {
			unsigned int color;   /* packed RGBA */

			RB_ChooseSurfaceCountColor( 3 * surf->triCount, (byte *)&color );
			qglColor4ubv( (const GLubyte *)&color );
		} else {
			qglColor3f( tr.identityLight, 0.0f, tr.identityLight );
		}
		count = 3 * surf->triCount;
		backEnd.pc.c_totalIndexes += count;
		++backEnd.pc.c_drawCalls;
		qglDrawElements( GL_TRIANGLES, count, GL_UNSIGNED_SHORT, 0 );
		qglDepthRange( 0.0, 1.0 );
	}
	qglBindBufferARB( GL_ELEMENT_ARRAY_BUFFER_ARB, 0 );
	qglBindBufferARB( GL_ARRAY_BUFFER_ARB, 0 );
	qglLoadMatrixf( backEnd.or.modelMatrix );
	GLimp_LogComment( "----------\n" );
	backEnd.pc.c_indexes += surf->triCount + 2 * surf->triCount;
	result = surf->vertCount;
	backEnd.pc.c_vertexes += result;
	return result;
}

/*
==========================
RB_SurfaceXModelRigidATI

Draw a rigid XModel surface through the ATI vertex-array-object path.
==========================
*/
void RB_SurfaceXModelRigidATI( xmodelDrawSurf_t *ds ) {
	XSurface      *surf;
	unsigned int  *ati;
	int            i;
	GLsizei        count;
	const GLvoid  *indices;

	if ( r_logFile->integer ) {
		char *msg = va(
		         "--- RB_SurfaceXModelRigidATI( %s ), model: %s ---\n",
		         tess.shader->name,
		         XModelGetName( ds->dobj->models[ds->childIndex] ) );
		GLimp_LogComment( msg );
	}
	RB_EndMultitexture();
	RB_SetModelMatrixForRigidSurface( ds );
	surf = ds->surf;
	ati = (unsigned int *)surf->optimizedDataATI;
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_NORMAL_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
	qglArrayObjectATI( GL_TEXTURE_COORD_ARRAY, 2, GL_FLOAT, 32, ati[1], ati[2] );
	qglArrayObjectATI( GL_NORMAL_ARRAY, 3, GL_FLOAT, 32, ati[1], ati[2] + 8 );
	qglArrayObjectATI( GL_VERTEX_ARRAY, 3, GL_FLOAT, 32, ati[1], ati[2] + 20 );
	if ( glConfig.ATIElementArray ) {
		qglEnableClientState( GL_ELEMENT_ARRAY_ATI );
		for ( i = 0; i < tess.shader->numUnfoggedPasses; ++i ) {
			GL_State( tess.shader->stages[i]->stateBits );
			GL_Bind( RB_GetAnimatedImage( glState.currenttmu, &tess.shader->stages[i]->bundle[0] ) );
			qglArrayObjectATI( GL_ELEMENT_ARRAY_ATI, 1, GL_UNSIGNED_SHORT, 0, ati[1], ati[3] );
			count = 3 * surf->triCount;
			backEnd.pc.c_totalIndexes += count;
			++backEnd.pc.c_drawCalls;
			qglDrawElementArrayATI( GL_TRIANGLES, count );
		}
		if ( r_showtris->integer ) {
			if ( (r_showtris->integer & 1) != 0 )
				qglDepthRange( 0.0, 0.1f );
			GL_State( tr.showTrisShader->stages[0]->stateBits );
			GL_Bind( RB_GetAnimatedImage( glState.currenttmu, &tr.showTrisShader->stages[0]->bundle[0] ) );
			if ( r_showtris->integer >= 5 ) {
				unsigned int color;   /* packed RGBA */

				RB_ChooseSurfaceCountColor( 3 * surf->triCount, (byte *)&color );
				qglColor4ubv( (const GLubyte *)&color );
			} else {
				qglColor3f( tr.identityLight, 0.0f, tr.identityLight );
			}
			indices = (const GLvoid *)surf->triIndices;
			count = 3 * surf->triCount;
			backEnd.pc.c_totalIndexes += count;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, count, GL_UNSIGNED_SHORT, indices );
			qglDepthRange( 0.0, 1.0 );
		}
		qglDisableClientState( GL_ELEMENT_ARRAY_ATI );
	} else {
		for ( i = 0; i < tess.shader->numUnfoggedPasses; ++i ) {
			GL_State( tess.shader->stages[i]->stateBits );
			GL_Bind( RB_GetAnimatedImage( glState.currenttmu, &tess.shader->stages[i]->bundle[0] ) );
			indices = (const GLvoid *)surf->triIndices;
			count = 3 * surf->triCount;
			backEnd.pc.c_totalIndexes += count;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, count, GL_UNSIGNED_SHORT, indices );
		}
		if ( r_showtris->integer ) {
			if ( (r_showtris->integer & 1) != 0 )
				qglDepthRange( 0.0, 0.1f );
			GL_State( tr.showTrisShader->stages[0]->stateBits );
			GL_Bind( RB_GetAnimatedImage( glState.currenttmu, &tr.showTrisShader->stages[0]->bundle[0] ) );
			if ( r_showtris->integer >= 5 ) {
				unsigned int color;   /* packed RGBA */

				RB_ChooseSurfaceCountColor( 3 * surf->triCount, (byte *)&color );
				qglColor4ubv( (const GLubyte *)&color );
			} else {
				qglColor3f( tr.identityLight, 0.0f, tr.identityLight );
			}
			indices = (const GLvoid *)surf->triIndices;
			count = 3 * surf->triCount;
			backEnd.pc.c_totalIndexes += count;
			++backEnd.pc.c_drawCalls;
			qglDrawElements( GL_TRIANGLES, count, GL_UNSIGNED_SHORT, indices );
			qglDepthRange( 0.0, 1.0 );
		}
	}
	qglLoadMatrixf( backEnd.or.modelMatrix );
	GLimp_LogComment( "----------\n" );
	backEnd.pc.c_indexes += surf->triCount + 2 * surf->triCount;
	backEnd.pc.c_vertexes += surf->vertCount;
}

/*
=========================
RB_SurfaceXModelRigidNV

Draw a rigid XModel surface through the NV vertex-array-range path.
=========================
*/
void RB_SurfaceXModelRigidNV( xmodelDrawSurf_t *ds ) {
	XSurface      *surf;
	unsigned int  *nv;
	int            i;
	int            texEnv[4];
	shaderStage_t *stage;
	GLsizei        count;
	const GLvoid  *indices;

	if ( r_logFile->integer ) {
		char *msg = va(
		         "--- RB_SurfaceXModelRigidNV( %s ), model: %s ---\n",
		         tess.shader->name,
		         XModelGetName( ds->dobj->models[ds->childIndex] ) );
		GLimp_LogComment( msg );
	}
	RB_SetModelMatrixForRigidSurface( ds );
	surf = ds->surf;
	nv = (unsigned int *)surf->optimizedDataNV;
	RB_SetIteratorFog();
	GL_Cull( tess.shader->cullType );
	GL_ClientState( GLS_CLIENT_TEXCOORD_ARRAY0 | GLS_CLIENT_NORMAL_ARRAY | GLS_CLIENT_VERTEX_ARRAY );
	qglNormalPointer( GL_FLOAT, 32, (const GLvoid *)(nv[1] + 8) );
	qglVertexPointer( 3, GL_FLOAT, 32, (const GLvoid *)(nv[1] + 20) );
	texEnv[0] = nv[1];
	for ( i = 0; i < tess.shader->numUnfoggedPasses; ++i ) {
		stage = tess.xstages[i];
		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 32 );
		indices = (const GLvoid *)surf->triIndices;
		count = 3 * surf->triCount;
		backEnd.pc.c_totalIndexes += count;
		++backEnd.pc.c_drawCalls;
		qglDrawElements( GL_TRIANGLES, count, GL_UNSIGNED_SHORT, indices );
	}
	if ( r_showtris->integer ) {
		if ( (r_showtris->integer & 1) != 0 )
			qglDepthRange( 0.0, 0.1f );
		stage = tr.showTrisShader->stages[0];
		GL_State( stage->stateBits );
		RB_SetupMultitexture( stage, (GLvoid **)texEnv, 32 );
		if ( r_showtris->integer >= 5 ) {
			unsigned int color;   /* packed RGBA */

			RB_ChooseSurfaceCountColor( 3 * surf->triCount, (byte *)&color );
			qglColor4ubv( (const GLubyte *)&color );
		} else {
			qglColor3f( tr.identityLight, 0.0f, tr.identityLight );
		}
		indices = (const GLvoid *)surf->triIndices;
		count = 3 * surf->triCount;
		backEnd.pc.c_totalIndexes += count;
		++backEnd.pc.c_drawCalls;
		qglDrawElements( GL_TRIANGLES, count, GL_UNSIGNED_SHORT, indices );
		qglDepthRange( 0.0, 1.0 );
	}
	qglLoadMatrixf( backEnd.or.modelMatrix );
	GLimp_LogComment( "----------\n" );
	backEnd.pc.c_indexes += surf->triCount + 2 * surf->triCount;
	backEnd.pc.c_vertexes += surf->vertCount;
}

/*
========================
RB_SurfaceXModelWeight

Tessellate a weighted (skinned) XModel surface: transform each vertex by its
primary bone, then add every additive bone influence.  A blend vertex with
additive weights is longer than one without.
========================
*/
void RB_SurfaceXModelWeight( xmodelDrawSurf_t *ds ) {
	DObj          *dobj = ds->dobj;
	XSurface      *surf = ds->surf;
	int            vertexCount = surf->vertCount;
	int            indexCount = 3 * surf->triCount;
	unsigned short baseVertex;
	char          *vert;
	char          *wpt;
	float         *xyz;
	float         *nrm;
	int            mbase;
	int            remaining;

	RB_CheckOverflow( vertexCount, indexCount );
	baseVertex = tess.numVertexes;
	tess.numVertexes += vertexCount;
	XSurfaceGetTris( (int)((char *)tess.indexes + 2 * tess.numIndexes), (int)surf, baseVertex );
	tess.numIndexes += indexCount;
	nrm = tess.normal + 3 * baseVertex;
	xyz = tess.xyz + 3 * baseVertex;
	vert = (char *)surf->verts;
	Com_Memcpy( (char *)tess.texCoords[0] + 8 * baseVertex, surf->texCoords, 8 * vertexCount );
	mbase = (dobj->matOffset[ds->childIndex] << 6) + (int)dobj->skel + 48;
	wpt = (char *)surf->weightedPoints;
	if ( vertexCount ) {
		remaining = vertexCount;
		do {
			XVertexInfo *bv = (XVertexInfo *)vert;

			RB_TransformRigidVertex( bv->blend.offset, bv->normal, (float *)(mbase + bv->blend.boneOffset), xyz, nrm );
			if ( !bv->numWeights ) {
				vert += 32;
			} else {
				int w = bv->numWeights;

				xyz[0] = bv->boneWeight * xyz[0];
				xyz[1] = bv->boneWeight * xyz[1];
				xyz[2] = bv->boneWeight * xyz[2];
				do {
					XBlendInfo *wp = (XBlendInfo *)wpt;
					const float           *am = (const float *)(mbase + wp->blend.boneOffset);
					const float           *q  = wp->blend.offset;
					float                  aw = wp->boneWeight;

					xyz[0] = ((am[8] * q[2] + am[4] * q[1]) + q[0] * am[0] + am[12]) * aw + xyz[0];
					xyz[1] = ((am[1] * q[0] + am[9] * q[2]) + am[5] * q[1] + am[13]) * aw + xyz[1];
					xyz[2] = ((am[2] * q[0] + am[10] * q[2]) + am[6] * q[1] + am[14]) * aw + xyz[2];
					--w;
					wpt += 20;
				} while ( w );
				vert += 36;
			}
			xyz += 3;
			nrm += 3;
		} while ( --remaining );
	}
}

void RB_SurfaceXModelWeightSSE( xmodelDrawSurf_t *ds ) {
	XSurface      *surf = ds->surf;
	DObj          *dobj = ds->dobj;
	int            vertexCount = surf->vertCount;
	int            indexCount = 3 * surf->triCount;
	unsigned short baseVertex;
	char          *vert;
	char          *wpt;
	int            mbase;
	float         *xyz;
	float         *nrm;

	RB_CheckOverflow( vertexCount, indexCount );
	baseVertex = tess.numVertexes;
	tess.numVertexes += vertexCount;
	XSurfaceGetTris( (int)((char *)tess.indexes + 2 * tess.numIndexes), (int)surf, baseVertex );
	tess.numIndexes += indexCount;
	xyz = tess.xyz + 3 * baseVertex;
	nrm = tess.normal + 3 * baseVertex;
	vert = (char *)surf->verts;
	Com_Memcpy( (char *)tess.texCoords[0] + 8 * baseVertex, surf->texCoords, 8 * vertexCount );
	mbase = (dobj->matOffset[ds->childIndex] << 6) + (int)dobj->skel + 48;
	wpt = (char *)surf->weightedPoints;
	/* movups stores 16 bytes, so every vertex spills into the next one's x */
	__asm
	{
		mov       edi, vert
	weightVertLoop:
		prefetchnta [edi+80h]
		mov       eax, [edi+1Ch]
		mov       edx, mbase
		lea       esi, [edi+10h]
		add       edx, eax
		movss     xmm0, [esi]
		movaps    xmm6, [edx]
		movss     xmm3, [edi]
		shufps    xmm0, xmm0, 0
		shufps    xmm3, xmm3, 0
		mulps     xmm0, xmm6
		movss     xmm1, [esi+4]
		mulps     xmm3, xmm6
		movss     xmm4, [edi+4]
		movaps    xmm7, [edx+10h]
		shufps    xmm1, xmm1, 0
		shufps    xmm4, xmm4, 0
		mulps     xmm1, xmm7
		movss     xmm2, [esi+8]
		mulps     xmm4, xmm7
		movss     xmm5, [edi+8]
		addps     xmm0, xmm1
		addps     xmm3, xmm4
		movaps    xmm6, [edx+20h]
		shufps    xmm2, xmm2, 0
		movaps    xmm7, [edx+30h]
		shufps    xmm5, xmm5, 0
		mulps     xmm2, xmm6
		addps     xmm0, xmm7
		mulps     xmm5, xmm6
		addps     xmm0, xmm2
		addps     xmm3, xmm5
		mov       esi, nrm
		movups    [esi], xmm3
		add       esi, 0Ch
		mov       ecx, [edi+0Ch]
		mov       nrm, esi
		test      ecx, ecx
		je        weightNoBlend
		movss     xmm1, [edi+20h]
		mov       esi, wpt
		shufps    xmm1, xmm1, 0
		mulps     xmm0, xmm1
	weightBlendLoop:
		movss     xmm3, [esi]
		mov       eax, [esi+0Ch]
		mov       edx, mbase
		movss     xmm4, [esi+4]
		add       edx, eax
		movaps    xmm6, [edx]
		shufps    xmm3, xmm3, 0
		movaps    xmm7, [edx+10h]
		shufps    xmm4, xmm4, 0
		mulps     xmm3, xmm6
		movss     xmm5, [esi+8]
		movaps    xmm6, [edx+20h]
		mulps     xmm4, xmm7
		shufps    xmm5, xmm5, 0
		movaps    xmm7, [edx+30h]
		mulps     xmm5, xmm6
		addps     xmm3, xmm4
		movss     xmm1, [esi+10h]
		addps     xmm3, xmm5
		addps     xmm3, xmm7
		shufps    xmm1, xmm1, 0
		mulps     xmm3, xmm1
		dec       ecx
		lea       esi, [esi+14h]
		addps     xmm0, xmm3
		jne       weightBlendLoop
		mov       wpt, esi
		add       edi, 4
	weightNoBlend:
		mov       esi, xyz
		mov       eax, vertexCount
		add       edi, 20h
		movups    [esi], xmm0
		add       esi, 0Ch
		dec       eax
		mov       xyz, esi
		mov       vertexCount, eax
		jne       weightVertLoop
	}
}
