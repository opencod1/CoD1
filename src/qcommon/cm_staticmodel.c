#include "cm_local.h"
#include "../xanim/xanim_local.h"

#include <malloc.h>


void *CM_Hunk_AllocXModel( int size ) {
	return Hunk_AllocInternal( size );
}

void *CM_Hunk_AllocXModelMesh( int size ) {
	return Hunk_AllocInternal( size );
}

void CM_CreateStaticModel( const char *name, cmStaticModel_t *sm,
						   const vec3_t origin, const vec3_t angles,
						   const vec3_t scale ) {
	vec3_t axis[3];

	if ( !name || !name[0] ) {
		Com_Error( ERR_DROP, "\x15" "Invalid static model name\n" );
	}
	if ( scale[0] == 0.0f ) {
		Com_Error( ERR_DROP, "\x15" "Static model [%s] has x scale of 0.0\n",
				   name );
	}
	if ( scale[1] == 0.0f ) {
		Com_Error( ERR_DROP, "\x15" "Static model [%s] has y scale of 0.0\n",
				   name );
	}
	if ( scale[2] == 0.0f ) {
		Com_Error( ERR_DROP, "\x15" "Static model [%s] has z scale of 0.0\n",
				   name );
	}

	sm->model = XModelPrecache( name, 1, CM_Hunk_AllocXModel,
								CM_Hunk_AllocXModelMesh );

	sm->origin[0] = origin[0];
	sm->origin[1] = origin[1];
	sm->origin[2] = origin[2];

	AnglesToAxis( angles, axis );
	VectorScale( axis[0], scale[0], axis[0] );
	VectorScale( axis[1], scale[1], axis[1] );
	VectorScale( axis[2], scale[2], axis[2] );

	MatrixInverse( axis[0], sm->inverseAxis[0] );

	if ( !XModelGetStaticBounds( sm->model, axis[0], sm->linkMins, sm->linkMaxs ) ) {
		return;
	}

	sm->linkMins[0] += origin[0];
	sm->linkMins[1] += origin[1];
	sm->linkMins[2] += origin[2];
	sm->linkMaxs[0] += origin[0];
	sm->linkMaxs[1] += origin[1];
	sm->linkMaxs[2] += origin[2];

	if ( XModelGetContents( sm->model ) ) {
		CM_LinkStaticModel( sm );
	}
}

void CM_LoadStaticModels( void ) {
	char *data_p;
	const char *token;
	/* key, value and modelName are three adjacent 64-byte arrays in that
	 * order, filled by unbounded copies, so a 64+ char token runs on into the
	 * next array.  Newer compilers lay the frame out differently, so they get
	 * one buffer with that layout. */
#if _MSC_VER > 1300
	char kvBuf[3 * 64];
	char *key = kvBuf;
	char *value = kvBuf + 64;
	char *modelName = kvBuf + 128;
#else
	char key[64];
	char value[64];
	char modelName[64];
#endif
	vec3_t origin, angles, scale;
	qboolean isStaticModel;
	int modelIndex;

	data_p = cm.entityString;
	cm.numStaticModels = 0;
	cm.staticModels = NULL;

	/* zeroed once, so the never-written tail of modelName is the same each run */
#if _MSC_VER > 1300
	Com_Memset( modelName, 0, 64 );
#endif

	for ( ;; ) {
		token = Com_Parse( &data_p );
		if ( !token[0] ) {
			break;
		}
		if ( token[0] != '{' ) {
			break;
		}
		isStaticModel = qfalse;

		for ( ;; ) {
			token = Com_Parse( &data_p );
			if ( !token[0] || token[0] == '}' ) {
				break;
			}
			strcpy( key, token );

			token = Com_Parse( &data_p );
			if ( !token[0] ) {
				break;
			}
			strcpy( value, token );

			if ( !_stricmp( key, "classname" ) &&
				 !_stricmp( value, "misc_model" ) ) {
				isStaticModel = qtrue;
			}
		}

		if ( isStaticModel ) {
			cm.numStaticModels++;
		}
	}

	if ( !cm.numStaticModels ) {
		return;
	}

	cm.staticModels = ( cmStaticModel_t * )
		CM_Hunk_AllocXModel( 84 * cm.numStaticModels );

	data_p = cm.entityString;
	modelIndex = 0;

	for ( ;; ) {
		token = Com_Parse( &data_p );
		if ( !token[0] ) {
			break;
		}
		if ( token[0] != '{' ) {
			break;
		}
		modelName[0] = 0;
		VectorClear( origin );
		VectorClear( angles );
		scale[0] = scale[1] = scale[2] = 1.0f;
		isStaticModel = qfalse;

		for ( ;; ) {
			token = Com_Parse( &data_p );
			if ( !token[0] || token[0] == '}' ) {
				break;
			}
			strcpy( key, token );

			token = Com_Parse( &data_p );
			if ( !token[0] ) {
				break;
			}
			strcpy( value, token );

			if ( !_stricmp( key, "classname" ) ) {
				if ( !_stricmp( value, "misc_model" ) ) {
					isStaticModel = qtrue;
				}
			} else if ( !_stricmp( key, "model" ) ) {
				strcpy( modelName, value );
			} else if ( !_stricmp( key, "origin" ) ) {
				sscanf( value, "%f %f %f",
						&origin[0], &origin[1], &origin[2] );
			} else if ( !_stricmp( key, "angles" ) ) {
				sscanf( value, "%f %f %f",
						&angles[0], &angles[1], &angles[2] );
			} else if ( !_stricmp( key, "modelscale_vec" ) ) {
				sscanf( value, "%f %f %f",
						&scale[0], &scale[1], &scale[2] );
			} else if ( !_stricmp( key, "modelscale" ) ) {
				scale[2] = ( float ) atof( value );
				scale[1] = scale[2];
				scale[0] = scale[2];
			}
		}

		if ( isStaticModel ) {
			CM_CreateStaticModel( modelName + 7, &cm.staticModels[modelIndex],
								  origin, angles, scale );
			modelIndex++;
		}
	}
}

void CM_TraceStaticModel( cmStaticModel_t *sm, trace_t *results,
						  const vec3_t start, const vec3_t end,
						  int contentmask ) {
	trace_t work;
	vec3_t localStart, localEnd;
	vec3_t d;
	DObjSkelMat *basePose;

	work.fraction = results->fraction;

	basePose = (DObjSkelMat *)_alloca( XModelNumBones( sm->model ) << 6 );
	XModelGetBasePose( sm->model, basePose );

	_VectorSubtract( start, sm->origin, d );
	localStart[0] = d[2] * sm->inverseAxis[2][0] + d[0] * sm->inverseAxis[0][0]
					+ d[1] * sm->inverseAxis[1][0];
	localStart[1] = d[2] * sm->inverseAxis[2][1] + d[0] * sm->inverseAxis[0][1]
					+ d[1] * sm->inverseAxis[1][1];
	localStart[2] = d[2] * sm->inverseAxis[2][2] + d[0] * sm->inverseAxis[0][2]
					+ d[1] * sm->inverseAxis[1][2];

	_VectorSubtract( end, sm->origin, d );
	localEnd[0] = d[2] * sm->inverseAxis[2][0] + d[0] * sm->inverseAxis[0][0]
				  + d[1] * sm->inverseAxis[1][0];
	localEnd[1] = d[2] * sm->inverseAxis[2][1] + d[0] * sm->inverseAxis[0][1]
				  + d[1] * sm->inverseAxis[1][1];
	localEnd[2] = d[2] * sm->inverseAxis[2][2] + d[0] * sm->inverseAxis[0][2]
				  + d[1] * sm->inverseAxis[1][2];

	if ( XModelTraceLine( sm->model, &work, basePose,
						  localStart, localEnd, contentmask ) < 0 ) {
		return;
	}

	work.entityNum = ENTITYNUM_WORLD;

	_VectorSubtract( end, start, d );
	work.endpos[0] = d[0] * work.fraction + start[0];
	work.endpos[1] = d[1] * work.fraction + start[1];
	work.endpos[2] = d[2] * work.fraction + start[2];

	/* rotate the normal */
	MatrixTransformVector33( work.normal, sm->inverseAxis[0], d );
	VectorNormalize( d );
	VectorCopy( d, work.normal );

	*results = work;
}
