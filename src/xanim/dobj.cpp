extern "C" {
#include "../qcommon/qcommon.h"
}


#include "../script/scr_local.h"
#include "xanim_local.h"
extern "C" {
unsigned short g_empty;
}


#define DOBJ_TRACE_REMAP_PREFIX     16
#define DOBJ_TRACE_REMAP_STRING_TYPE 12
#define DOBJ_CHILD_PARENT_NONE      0xFF

#define DOBJ_BIT_SET(bits,i)    ( ((unsigned char *)(bits))[(i) >> 3] \
                                  |= (unsigned char)(1 << ((i) & 7)) )

short DObjInit() {
	short result;
	int nameBuf[5];

	Com_Memset( nameBuf, 0, 20 );
	result = SL_GetStringOfLen( (char *)nameBuf, 0, 0x11u, 12 );
	g_empty = result;
	return result;
}

void DObjShutdown( void ) {
	if ( g_empty ) {
		SL_RemoveRefToStringOfLen( g_empty, 0x11 );
		g_empty = 0;
	}
}

void ConvertQuatToMat( const float *quat, float *mat ) {
	float  xx;
	float  yy;
	float  zz;
	float  lengthSq;
	float  scale2;
	float  xx2;
	float  yy2;
	float  zz2;
	float  xs;
	float  xy;
	float  xz;
	float  wx;
	float  ys;
	float  yz;
	float  wy;
	float  wz;

	xx = quat[0] * quat[0];
	yy = quat[1] * quat[1];
	zz = quat[2] * quat[2];
	lengthSq = quat[3] * quat[3] + zz + yy + xx;
	/* Degenerate (zero-length) quaternion -> identity. */
	if ( lengthSq != 0.0f ) {
		scale2 = 2.0f / lengthSq;
		xx2 = xx * scale2;
		yy2 = scale2 * yy;
		zz2 = scale2 * zz;
		xs  = scale2 * quat[0];
		xy  = xs * quat[1];
		xz  = xs * quat[2];
		wx  = xs * quat[3];
		ys  = scale2 * quat[1];
		yz  = ys * quat[2];
		wy  = ys * quat[3];
		wz  = quat[3] * quat[2] * scale2;
		mat[3]  = 0.0f;
		mat[7]  = 0.0f;
		mat[11] = 0.0f;
		mat[0]  = 1.0f - ( zz2 + yy2 );
		mat[1]  = wz + xy;
		mat[2]  = xz - wy;
		mat[4]  = xy - wz;
		mat[5]  = 1.0f - ( zz2 + xx2 );
		mat[6]  = yz + wx;
		mat[8]  = wy + xz;
		mat[9]  = yz - wx;
		mat[10] = 1.0f - ( yy2 + xx2 );
	} else {
		mat[0]  = 1.0f;
		mat[1]  = 0.0f;
		mat[2]  = 0.0f;
		mat[4]  = 0.0f;
		mat[5]  = 1.0f;
		mat[6]  = 0.0f;
		mat[8]  = 0.0f;
		mat[9]  = 0.0f;
		mat[10] = 1.0f;
		mat[3]  = 0.0f;
		mat[7]  = 0.0f;
		mat[11] = 0.0f;
	}
}


void DObjDumpInfo( DObj *dobj ) {
	int i;
	int boneBase;
	int numModels;
	int numBones;

	if ( !dobj ) {
		Com_Printf( "No Dobj\n" );
		return;
	}

	Com_Printf( "\nModels:\n" );
	numModels = dobj->numModels;
	boneBase  = 0;
	for ( i = 0; i < numModels; ++i ) {
		const XModel *model = dobj->models[i];

		Com_Printf( "%d: '%s'\n", boneBase, model->name );
		boneBase += model->info->parts->data->hierarchy->names->count;
	}

	Com_Printf( "\nBones:\n" );
	numBones = dobj->numBones;
	for ( i = 0; i < numBones; ++i ) {
		Com_Printf( "Bone %d: '%s'\n", i, DObjGetBoneName( dobj, i ) );
	}

	if ( dobj->duplicateParts ) {
		const unsigned char *pair;

		Com_Printf( "\nPart duplicates:\n" );
		pair = (const unsigned char *)
		           SL_ConvertToString( dobj->duplicateParts )
		       + DOBJ_TRACE_REMAP_PREFIX;

		while ( pair[0] ) {
			Com_Printf( "%d ('%s') -> %d ('%s')\n",
			            pair[0] - 1, DObjGetBoneName( dobj, pair[0] - 1 ),
			            pair[1] - 1, DObjGetBoneName( dobj, pair[1] - 1 ) );
			pair += 2;
		}
	} else {
		Com_Printf( "\nNo part duplicates.\n" );
	}

	Com_Printf( "\n" );
}

#ifndef SINGLEPLAYER
int DObjIgnoreCollision( DObj *dobj, int modelIndex ) {
	return ( dobj->ignoreCollision & ( 1 << modelIndex ) ) != 0;
}
#endif

void DObjMatrixTransformVector43InPlace( float *vec, float *mat ) {
	float outX;
	float outY;
	float outZ;

	outX = mat[8] * vec[2] + mat[4] * vec[1] + vec[0] * mat[0] + mat[12];
	outY = mat[9] * vec[2] + mat[5] * vec[1] + mat[1] * vec[0] + mat[13];
	outZ = mat[10] * vec[2] + mat[6] * vec[1] + mat[2] * vec[0] + mat[14];
	vec[2] = outZ;
	vec[0] = outX;
	vec[1] = outY;
}

__inline void DObjQuatMultiplyIntoFirst( float *q, float *by ) {
	float temp[3];

	temp[0] = q[3] * by[0] + by[1] * q[2] + by[3] * q[0] - by[2] * q[1];
	temp[1] = by[3] * q[1] - by[0] * q[2] + q[3] * by[1] + by[2] * q[0];
	temp[2] = by[3] * q[2] + q[1] * by[0] - by[1] * q[0] + q[3] * by[2];
	q[3] = by[3] * q[3] - q[0] * by[0] - q[1] * by[1] - by[2] * q[2];
	q[0] = temp[0];
	q[1] = temp[1];
	q[2] = temp[2];
}

__inline void DObjQuatMultiplyIntoSecond( float *by, float *q ) {
	float temp[3];

	temp[0] = by[3] * q[0] + q[1] * by[2] + q[3] * by[0] - q[2] * by[1];
	temp[1] = q[3] * by[1] - q[0] * by[2] + by[3] * q[1] + q[2] * by[0];
	temp[2] = q[3] * by[2] + by[1] * q[0] - q[1] * by[0] + by[3] * q[2];
	q[3] = q[3] * by[3] - by[0] * q[0] - by[1] * q[1] - q[2] * by[2];
	q[0] = temp[0];
	q[1] = temp[1];
	q[2] = temp[2];
}

int DObjGetBoneIndexInternal( DObj *dobj, unsigned short nameHandle ) {
	int childIndex;
	int partBase = 0;

	for ( childIndex = 0; childIndex < (int)dobj->numModels; ++childIndex ) {
		XModel *model     = dobj->models[childIndex];
		int     localPart = XModelGetBoneIndex( model, nameHandle );

		if ( localPart >= 0 )
			return partBase + localPart;
		partBase += model->info->parts->data->hierarchy->names->count;
	}
	return -1;
}

extern "C" void *_alloca( unsigned int );
void DObjCreateDuplicateParts( DObj *dobj ) {
	unsigned char *remap=(unsigned char*)_alloca( 2*dobj->numBones+DOBJ_TRACE_REMAP_PREFIX+1 );
	unsigned int         remapOffset;
	int                  partBase;
	int                  childIndex;
	XModelPartNameTable *names;

	Com_Memset( remap, 0, DOBJ_TRACE_REMAP_PREFIX );

	partBase    = dobj->models[0]->info->parts->data->hierarchy->names->count;
	remapOffset = DOBJ_TRACE_REMAP_PREFIX;

	childIndex = 1;
	while ( childIndex < (int)dobj->numModels ) {
		XModel *model = dobj->models[childIndex];

		if ( dobj->modelParents[childIndex] == DOBJ_CHILD_PARENT_NONE ) {
			int localPart;
			int numParts;
			unsigned char remappedRootPart;

			names    = model->info->parts->data->hierarchy->names;
			numParts = names->count;
			remappedRootPart = 0;
			for ( localPart = 0; localPart < numParts; ++localPart ) {
				int target = DObjGetBoneIndexInternal( dobj, names->handles[localPart] );
				int source = localPart + partBase;

				if ( target != source ) {
					if ( localPart == 0 ) {
						remappedRootPart = 1;
					}
					remap[remapOffset] = (unsigned char)( source + 1 );
					DOBJ_BIT_SET( remap, source );
					++remapOffset;
					remap[remapOffset] = (unsigned char)( target + 1 );
					++remapOffset;
				}
			}

			if ( !remappedRootPart ) {
				Com_Printf( "WARNING: Attempting to meld model, but root part "
				            "'%s' of model '%s' not found in model '%s' or any "
				            "of its descendants\n",
				            SL_ConvertToString( names->handles[0] ),
				            model->name,
				            dobj->models[0]->name );
			}
		}

		++childIndex;
		partBase += model->info->parts->data->hierarchy->names->count;
	}

	if ( remapOffset > DOBJ_TRACE_REMAP_PREFIX ) {
		remap[remapOffset] = 0;
		dobj->duplicateParts =
			SL_GetStringOfLen( (const char *)remap, 0, remapOffset + 1,
			                   DOBJ_TRACE_REMAP_STRING_TYPE );
	} else {
		dobj->duplicateParts = g_empty;
	}
}

void DObjGetHierarchyBits( int boneIndex, DObj *dobj, unsigned int *partBits ) {
	const char              *traceRemap;
	const unsigned char     *parentPartDeltas;
	XModelPartsData         *parts;
	XModel                  *model;
	int                      childBases[8];
	int                      childIndex;
	int                      offset;
	int                      numModels;
	int                      localPart;
	int                      slot;
	const unsigned char     *pair;

	memset( partBits, 0, 16 );
	numModels = dobj->numModels;

	if ( !dobj->duplicateParts ) {
		DObjCreateDuplicateParts( dobj );
	}
	traceRemap = SL_ConvertToString( dobj->duplicateParts );

	childBases[0] = 0;
	childIndex    = 0;
	slot          = 0;
	parts         = dobj->models[0]->info->parts->data;
	offset      = parts->hierarchy->names->count;

	while ( offset <= boneIndex ) {
		++childIndex;
		++slot;
		if ( childIndex == numModels ) {
			return;
		}
		model = dobj->models[childIndex];
		childBases[slot] = offset;
		parts    = model->info->parts->data;
		offset = childBases[childIndex] + parts->hierarchy->names->count;
	}

	parentPartDeltas = parts->hierarchy->parentList;

	for ( ;; ) {
		localPart = boneIndex - childBases[childIndex];

		for ( ;; ) {
			DOBJ_BIT_SET( partBits, boneIndex );

			if ( !( traceRemap[boneIndex >> 3] & ( 1 << ( boneIndex & 7 ) ) ) ) {
				offset = localPart - parts->numRootBones;
				if ( offset >= 0 ) {
					boneIndex -= parentPartDeltas[offset];
					break;
				}
				boneIndex = dobj->modelParents[childIndex];
				if ( boneIndex == DOBJ_CHILD_PARENT_NONE ) {
					return;
				}
			} else {
				for ( pair = (const unsigned char *)traceRemap + DOBJ_TRACE_REMAP_PREFIX;
				      boneIndex != (int)pair[0] - 1; pair += 2 ) {
				}
				boneIndex = (int)pair[1] - 1;
			}

			do {
				--childIndex;
				localPart = boneIndex - childBases[childIndex];
			} while ( localPart < 0 );

			parts            = dobj->models[childIndex]->info->parts->data;
			parentPartDeltas = parts->hierarchy->parentList;
		}
	}
}

void DObjCompleteHierarchyBits( DObj *dobj, unsigned char *partBits ) {
	const char              *traceRemap;
	const unsigned char     *parentPartDeltas;
	XModelPartsData         *parts;
	int                      childBases[8];
	int                      childIndex;
	int                      offset;
	int                      boneIndex;
	int                      localPart;
	int                      parentPart;
	int                      bit;
	int                      slot;
	const unsigned char     *pair;

	boneIndex = (int)dobj->numBones - 1;

	if ( !dobj->duplicateParts ) {
		DObjCreateDuplicateParts( dobj );
	}
	traceRemap = SL_ConvertToString( dobj->duplicateParts );

	childBases[0] = 0;
	childIndex    = 0;
	slot          = 0;
	parts         = dobj->models[0]->info->parts->data;
	offset      = parts->hierarchy->names->count;

	while ( offset <= boneIndex ) {
		++childIndex;
		++slot;
		childBases[slot] = offset;
		parts    = dobj->models[childIndex]->info->parts->data;
		offset = childBases[childIndex]
		         + parts->hierarchy->names->count;
	}
	parentPartDeltas = parts->hierarchy->parentList;

	for ( ;; ) {
		localPart = boneIndex - childBases[childIndex];
		if ( localPart < 0 ) {
			--childIndex;
			if ( childIndex < 0 ) {
				return;
			}
			parts            = dobj->models[childIndex]->info->parts->data;
			parentPartDeltas = parts->hierarchy->parentList;
			continue;
		}

		bit = 1 << ( boneIndex & 7 );
		if ( !partBits[boneIndex >> 3] & bit ) {
			--boneIndex;
			continue;
		}

		if ( !( traceRemap[boneIndex >> 3] & bit ) ) {
			offset = localPart - parts->numRootBones;
			if ( offset >= 0 ) {
				parentPart = boneIndex - parentPartDeltas[offset];
			} else {
				parentPart = dobj->modelParents[childIndex];
				if ( parentPart == DOBJ_CHILD_PARENT_NONE ) {
					--boneIndex;
					continue;
				}
			}
		} else {
			for ( pair = (const unsigned char *)traceRemap + DOBJ_TRACE_REMAP_PREFIX;
			      boneIndex != (int)pair[0] - 1; pair += 2 ) {
			}
			parentPart = (int)pair[1] - 1;
		}

		DOBJ_BIT_SET( partBits, parentPart );
		--boneIndex;
	}
}

int DObjSkelIsBoneUpToDate( DObj *dobj, int boneIndex ) {
	DSkel *storage = dobj->skel;
	return ( ((const char *)storage->skelPartBits)[boneIndex >> 3]
	         & ( 1 << ( boneIndex & 7 ) ) ) != 0;
}

int DObjSkelAreBonesUpToDate( DObj *dobj, const int *partBits ) {
	DSkel *storage = dobj->skel;
	int               i;

	for ( i = 0; i < 4; i++ ) {
		if ( partBits[i] & ~storage->skelPartBits[i] )
			return 0;
	}
	return 1;
}

void DObjCalcSkel( const unsigned int *partBits, DObj *dobj ) {
	DSkel    *storage;
	unsigned int         blockedOrNotRequested[4];
	unsigned int         buildBits[4];
	unsigned int         skipQuatBits[4];
	const unsigned char *traceRemap;
	const unsigned char *remapPair;
	const unsigned char *remapStart;
	DObjSkelMat         *matrices;
	DObjSkelMat         *matrix;
	DObjAnimMat         *evalParts;
	DObjAnimMat         *evalPart;
	int                  word;
	int                  childIndex;
	int                  childCount;
	int                  globalPart;
	unsigned char        allBlocked;
	XModelPartsData     *parts;

	storage     = dobj->skel;
	allBlocked  = 1;

	for ( word = 0; word < 4; ++word ) {
		blockedOrNotRequested[word] = storage->skelPartBits[word] | ~partBits[word];
		if ( ~blockedOrNotRequested[word] ) {
			allBlocked = 0;
		}
	}
	if ( allBlocked ) {
		return;
	}

	if ( !dobj->duplicateParts ) {
		DObjCreateDuplicateParts( dobj );
	}
	traceRemap = (const unsigned char *)
	                 SL_ConvertToString( dobj->duplicateParts );
	remapStart = traceRemap + DOBJ_TRACE_REMAP_PREFIX;

	for ( word = 0; word < 4; ++word ) {
		storage->skelPartBits[word] |= partBits[word];
		buildBits[word]    = storage->controlPartBits[word] & ~blockedOrNotRequested[word];
		skipQuatBits[word] = ( (const unsigned int *)traceRemap )[word] | blockedOrNotRequested[word] | buildBits[word];
	}

	remapPair  = remapStart;

	for ( word = 0; word < 4; ++word ) {
		buildBits[word] |= ~skipQuatBits[word];
	}

	matrices   = storage->mat;
	childCount = dobj->numModels;
	evalParts  = (DObjAnimMat *)&matrices[dobj->numBones];
	globalPart = 0;

	evalPart = evalParts;
	for ( childIndex = 0; childIndex < childCount; ++childIndex ) {
		const unsigned char *parentPartDeltas;
		const DObjAnimMat   *duplicate;
		unsigned char        parentPart;
		int                  remaining;
		int                  byteIndex;
		int                  bit;

		parts      = dobj->models[childIndex]->info->parts->data;
		parentPart = dobj->modelParents[childIndex];

		if ( parentPart == DOBJ_CHILD_PARENT_NONE ) {
			for ( remaining = parts->numRootBones; remaining; --remaining ) {
				byteIndex = globalPart >> 3;
				bit       = 1 << ( globalPart & 7 );
				if ( !( ( (const char *)buildBits )[byteIndex] & bit )
				  && globalPart == remapPair[0] - 1 ) {
					remapPair += 2;
					if ( !( ( (const char *)blockedOrNotRequested )[byteIndex] & bit ) ) {
						duplicate = &evalParts[remapPair[-1] - 1];
						evalPart->quat[0] = duplicate->quat[0];
						evalPart->quat[1] = duplicate->quat[1];
						evalPart->quat[2] = duplicate->quat[2];
						evalPart->quat[3] = duplicate->quat[3];
					}
				}
				++evalPart;
				++globalPart;
			}
		} else {
			DObjAnimMat *parentEvalPart = &evalParts[parentPart];

			for ( remaining = parts->numRootBones; remaining; --remaining ) {
				byteIndex = globalPart >> 3;
				bit       = 1 << ( globalPart & 7 );
				if ( !( ( (const char *)skipQuatBits )[byteIndex] & bit ) ) {
					DObjQuatMultiplyIntoFirst( evalPart->quat, parentEvalPart->quat );
				} else if ( ( (const char *)buildBits )[byteIndex] & bit ) {
					DObjQuatMultiplyIntoSecond( parentEvalPart->quat, evalPart->quat );
				}
				++evalPart;
				++globalPart;
			}
		}

		parentPartDeltas = parts->hierarchy->parentList;
		if ( parts->hierarchy->names->count - parts->numRootBones ) {
			remaining = parts->hierarchy->names->count - parts->numRootBones;
			do {
				byteIndex = globalPart >> 3;
				bit       = 1 << ( globalPart & 7 );
				if ( !( ( (const char *)skipQuatBits )[byteIndex] & bit ) ) {
					DObjQuatMultiplyIntoFirst( evalPart->quat, ( evalPart - *parentPartDeltas )->quat );
				} else if ( ( (const char *)buildBits )[byteIndex] & bit ) {
					DObjQuatMultiplyIntoSecond( ( evalPart - *parentPartDeltas )->quat, evalPart->quat );
				} else if ( globalPart == remapPair[0] - 1 ) {
					remapPair += 2;
					if ( !( ( (const char *)blockedOrNotRequested )[byteIndex] & bit ) ) {
						duplicate = &evalParts[remapPair[-1] - 1];
						evalPart->quat[0] = duplicate->quat[0];
						evalPart->quat[1] = duplicate->quat[1];
						evalPart->quat[2] = duplicate->quat[2];
						evalPart->quat[3] = duplicate->quat[3];
					}
				}
				++evalPart;
				++parentPartDeltas;
				++globalPart;
			} while ( --remaining );
		}
	}

	remapPair  = remapStart;
	matrix     = matrices;
	evalPart   = evalParts;
	globalPart = 0;

	for ( childIndex = 0; childIndex < childCount; ++childIndex ) {
		const unsigned char *parentPartDeltas;
		float              (*baseTranslations)[3];
		float               *vec;
		int                  rootPartCount;
		int                  partCount;
		unsigned char        parentPart;
		int                  remaining;
		int                  byteIndex;
		int                  bit;

		parts      = dobj->models[childIndex]->info->parts->data;
		parentPart = dobj->modelParents[childIndex];

		if ( parentPart == DOBJ_CHILD_PARENT_NONE ) {
			for ( remaining = parts->numRootBones; remaining; --remaining ) {
				byteIndex = globalPart >> 3;
				bit       = 1 << ( globalPart & 7 );
				if ( ( (const char *)buildBits )[byteIndex] & bit ) {
					ConvertQuatToMat( evalPart->quat, (float *)matrix );
					matrix->origin[0] = evalPart->trans[0];
					matrix->origin[1] = evalPart->trans[1];
					matrix->origin[2] = evalPart->trans[2];
					matrix->origin[3]     = 0.0f;
				} else if ( globalPart == remapPair[0] - 1 ) {
					remapPair += 2;
					if ( !( ( (const char *)blockedOrNotRequested )[byteIndex] & bit ) ) {
						int duplicatePart = remapPair[-1] - 1;
						const DObjAnimMat *duplicate = &evalParts[duplicatePart];
						const DObjSkelMat *duplicateMatrix = &matrices[duplicatePart];

						evalPart->trans[0] = duplicate->trans[0];
						evalPart->trans[1] = duplicate->trans[1];
						evalPart->trans[2] = duplicate->trans[2];
						*matrix = *duplicateMatrix;
					}
				}
				++evalPart;
				++matrix;
				++globalPart;
			}
		} else {
			DObjSkelMat *parentMatrix = &matrices[parentPart];
			float       *mat;

			for ( remaining = parts->numRootBones; remaining; --remaining ) {
				byteIndex = globalPart >> 3;
				bit       = 1 << ( globalPart & 7 );
				if ( ( (const char *)buildBits )[byteIndex] & bit ) {
					ConvertQuatToMat( evalPart->quat, (float *)matrix );
					vec = evalPart->trans;
					mat = (float *)parentMatrix;
					DObjMatrixTransformVector43InPlace( vec, mat );
					matrix->origin[0] = evalPart->trans[0];
					matrix->origin[1] = evalPart->trans[1];
					matrix->origin[2] = evalPart->trans[2];
					matrix->origin[3]     = 0.0f;
				}
				++evalPart;
				++matrix;
				++globalPart;
			}
		}

		rootPartCount    = parts->numRootBones;
		partCount        = parts->hierarchy->names->count;
		baseTranslations = parts->trans;
		parentPartDeltas = parts->hierarchy->parentList;
		for ( remaining = partCount - rootPartCount;
		      remaining; --remaining ) {
			byteIndex = globalPart >> 3;
			bit       = 1 << ( globalPart & 7 );
			if ( ( (const char *)buildBits )[byteIndex] & bit ) {
				ConvertQuatToMat( evalPart->quat, (float *)matrix );
				evalPart->trans[0] = ( *baseTranslations )[0] + evalPart->trans[0];
				evalPart->trans[1] = ( *baseTranslations )[1] + evalPart->trans[1];
				evalPart->trans[2] = ( *baseTranslations )[2] + evalPart->trans[2];
				{
					float *mat = (float *)( matrix - *parentPartDeltas );

					vec = evalPart->trans;
					DObjMatrixTransformVector43InPlace( vec, mat );
				}
				matrix->origin[0] = evalPart->trans[0];
				matrix->origin[1] = evalPart->trans[1];
				matrix->origin[2] = evalPart->trans[2];
				matrix->origin[3]     = 0.0f;
			} else if ( globalPart == remapPair[0] - 1 ) {
				remapPair += 2;
				if ( !( ( (const char *)blockedOrNotRequested )[byteIndex] & bit ) ) {
					int duplicatePart = remapPair[-1] - 1;
					const DObjAnimMat *duplicate = &evalParts[duplicatePart];
					const DObjSkelMat *duplicateMatrix = &matrices[duplicatePart];

					evalPart->trans[0] = duplicate->trans[0];
					evalPart->trans[1] = duplicate->trans[1];
					evalPart->trans[2] = duplicate->trans[2];
					*matrix = *duplicateMatrix;
				}
			}
			++baseTranslations;
			++evalPart;
			++matrix;
			++parentPartDeltas;
			++globalPart;
		}
	}
}


DObjSkelMat *DObjGetMatrixArray( DObj *dobj, int childIndex ) {
	DSkel *storage = dobj->skel;

	return &storage->mat[dobj->matOffset[childIndex]];
}


void DObjCreate( const DObjModel *models, unsigned short modelCount, XAnimTree *tree,
                          DObj *dobj, unsigned short scrNotifyId ) {
	int modelIndex;
	int childIndex;
	int numBones;
	int total;
	const DObjModel *modelList;


	dobj->tree                = tree;
	dobj->skel          = 0;
	dobj->timeStamp         = 0;
	dobj->entnum          = scrNotifyId;
	dobj->duplicateParts = 0;
#ifndef SINGLEPLAYER
	dobj->ignoreCollision = 0;
#endif

	if ( tree ) {
		int            nodeCount = tree->anims->size;
		XAnimTreeLayout layout;
		unsigned char *remapTable;
		unsigned char  generation;

#ifdef SINGLEPLAYER
		layout.headerSize = 2 * nodeCount + 8;
#else
		layout.headerSize = 2 * nodeCount + 12;
#endif
		layout.remapCount = 3 * nodeCount + 1;
		dobj->animToModel = (unsigned char *)tree + layout.headerSize
		                     + tree->partRemapTableSelector * layout.remapCount;
		remapTable = dobj->animToModel;
		generation = remapTable[2 * nodeCount] + 1;
		if ( !generation ) {
			generation = 1;
			Com_Memset( &remapTable[2 * nodeCount + 1], 0, nodeCount );
		}
		remapTable[2 * nodeCount] = generation;
		tree->partRemapTableSelector = 1 - tree->partRemapTableSelector;
	} else {
		dobj->animToModel = 0;
	}


	childIndex = 0;
	numBones   = 0;

	modelList = models;
	for ( modelIndex = 0; modelIndex < (int)modelCount; ++modelIndex ) {
		const XModel *model = (const XModel *)modelList[modelIndex].model;
		const char   *tagName;

		dobj->models[childIndex]              = (XModel *)model;
		dobj->modelParents[childIndex] = DOBJ_CHILD_PARENT_NONE;
		dobj->childModelIndices[childIndex]      = modelList[modelIndex].negativeModelIndex;
		dobj->matOffset[childIndex]   = (unsigned char)numBones;
#ifndef SINGLEPLAYER
		if ( modelList[modelIndex].ignoreCollision ) {
			dobj->ignoreCollision |= 1 << modelIndex;
		}
#endif

		if ( modelIndex && ( tagName = modelList[modelIndex].tagName ) != 0 && *tagName ) {
			unsigned short tagHandle = SL_FindString( tagName );
			int            j;

			if ( tagHandle ) {
				for ( j = 0; j < childIndex; ++j ) {
					int boneIndex = XModelGetBoneIndex( dobj->models[j], tagHandle );

					if ( boneIndex >= 0 ) {
						dobj->modelParents[childIndex] =
							(unsigned char)( boneIndex + dobj->matOffset[j] );
						goto foundParent;
					}
				}
			}
			Com_Printf( "WARNING: Part '%s' not found in model '%s' or any of "
			            "its descendants\n",
			            tagName, dobj->models[0]->name );
			continue;
		}
foundParent:
		total = numBones + XModelNumBones( model );
		if ( total >= 128 ) {
			Com_Error( ERR_DROP, "\025dobj for xmodel '%s' has more than %d bones",
			           dobj->models[0]->name, 127 );
			break;
		}
		numBones = total;
		++childIndex;
	}

	dobj->numModels = (unsigned char)childIndex;
	dobj->numBones  = (unsigned char)numBones;
}

void DObjFree( DObj *dobj, unsigned int releaseTree ) {
	XAnimTree      *tree;

	tree = dobj->tree;
	if ( tree ) {
		if ( releaseTree ) {
			XAnimClearTree( tree );
		}
		tree->partRemapTableSelector =
			( dobj->animToModel
			  != (unsigned char *)&tree->infoArray[tree->anims->size] );
		dobj->animToModel = 0;
		dobj->tree           = 0;
	}

	if ( dobj->duplicateParts ) {
		if ( dobj->duplicateParts
		     != g_empty ) {
			SL_RemoveRefToStringOfLen(
				dobj->duplicateParts,
				(unsigned int)strlen( GetRefString( dobj->duplicateParts )->str
				                      + DOBJ_TRACE_REMAP_PREFIX )
					+ DOBJ_TRACE_REMAP_PREFIX + 1 );
		}
		dobj->duplicateParts = 0;
	}
}

int DObjGetAllocSkelSize( DObj *dobj ) {
	return (int)sizeof( DObjSkelMat ) * dobj->numBones
	     + (int)sizeof( DObjAnimMat ) * dobj->numBones
	     + 48;
}

int DObjSkelExists( DObj *dobj, int skelCacheKey ) {
	if ( dobj->timeStamp == skelCacheKey )
		return dobj->skel != 0;
	dobj->timeStamp    = skelCacheKey;
	dobj->reserved        = 0;
	dobj->skel     = 0;
	return 0;
}

int DObjSkelExistsConst( DObj *dobj, int skelCacheKey ) {
	return dobj->timeStamp == skelCacheKey && dobj->skel != 0;
}

void DObjCreateSkel( DSkel *s, DObj *dobj ) {
	int i;

	dobj->skel = s;
	for ( i = 0; i < 4; i++ ) {
		s->animPartBits[i] = 0;
		s->controlPartBits[i] = 0;
		s->skelPartBits[i] = 0;
	}
}

int DObjGetNumModels( DObj *dobj ) {
	return dobj->numModels;
}

#ifdef SINGLEPLAYER
XModel *DObjGetModel( DObj *dobj, int childIndex )
#else
int DObjGetModel( DObj *dobj, int childIndex )
#endif
{
#ifdef SINGLEPLAYER
	return dobj->models[childIndex];
#else
	return (int)dobj->models[childIndex];
#endif
}

void DObjGetBounds( DObj *dobj, float *mins, float *maxs ) {
	XModelGetBounds( dobj->models[0], mins, maxs );
}

DObjAnimMat *DObjGetRotTransArray( DObj *dobj ) {
	DSkel *storage = dobj->skel;

	return (DObjAnimMat *)&storage->mat[dobj->numBones];
}

void DObjGetBoneInfo( XBoneInfo **out, DObj *dobj ) {
	int childIndex;

	for ( childIndex = 0; childIndex < (int)dobj->numModels; ++childIndex ) {
		XModelPartsData *parts = dobj->models[childIndex]->info->parts->data;
		int               count = parts->hierarchy->names->count;
		int               localPart;

		for ( localPart = 0; localPart < count; ++localPart, ++out ) {
			*out = &parts->boneInfo[localPart];
		}
	}
}

int DObjSetRotTransIndex( DObj *dobj, const unsigned char *partBits, int boneIndex ) {
	int byteI = boneIndex >> 3;
	int mask  = 1 << (boneIndex & 7);
	DSkel *storage;

	if ( (((const char *)partBits)[byteI] & mask) == 0 )
		return 0;
	storage = dobj->skel;
	if ( (((char *)storage->skelPartBits)[byteI] & mask) != 0 )
		return 0;
	((unsigned char *)storage->animPartBits)[byteI] |= (unsigned char)mask;
	return 1;
}

int DObjSetControlRotTransIndex( DObj *dobj, const unsigned char *partBits, int boneIndex ) {
	int byteI = boneIndex >> 3;
	int mask  = 1 << (boneIndex & 7);
	DSkel *storage;

	if ( (((const char *)partBits)[byteI] & mask) == 0 )
		return 0;
	storage = dobj->skel;
	if ( (((char *)storage->skelPartBits)[byteI] & mask) != 0 )
		return 0;
	((unsigned char *)storage->controlPartBits)[byteI]   |= (unsigned char)mask;
	((unsigned char *)storage->animPartBits)[byteI] |= (unsigned char)mask;
	return 1;
}

int DObjGetNumSurfaces( DObj *dobj, const int *lodIndices ) {
	int childIndex;
	int result = 0;

	for ( childIndex = (int)dobj->numModels - 1; childIndex >= 0; --childIndex ) {
		int lod = lodIndices[childIndex];

		if ( lod >= 0 ) {
			const XModelInfo  *info  = dobj->models[childIndex]->info;
			const XModelSurfs *surfs = info->lodInfo[lod].surfs;

			if ( surfs ) {
				result += surfs->surfs->surfaceCount;
			}
		}
	}
	return result;
}

XSurface *DObjGetSurface( int childIndex, DObj *dobj, int surfaceIndex, const int *lodIndices ) {
	const XModelInfo *info = dobj->models[childIndex]->info;
	int               lod  = lodIndices[childIndex];

	return info->lodInfo[lod].surfs->surfs->surfaces[surfaceIndex];
}

const char *DObjGetSurfaceName( int childIndex, DObj *dobj,
                                       int surfaceIndex, const int *lodIndices ) {
	unsigned short handle;

	handle = dobj->models[childIndex]->info->lodInfo[lodIndices[childIndex]].surfNames[surfaceIndex];

	if ( handle ) {
		return SL_ConvertToString( handle );
	}
	return "DEFAULT";
}

extern "C" void DObjGetSurfaces( unsigned int *partBits, DObj *dobj, DSurface *out,
                        const int *lodIndices ) {
	int childIndex;
	int childCount;

	Com_Memset( partBits, 0, 16 );

	childCount = dobj->numModels;
	for ( childIndex = 0; childIndex < childCount; ++childIndex ) {
		int           lod;
		const XModel *model;
		const XModelSurfs *surfsField;
		int           boneCount;
		const XModelSurfsData *surfsHdr;
		int           surfaceCount;
		XSurface    **surfaces;
		int           childBaseBit;
		int           extraWords;
		int           destWord;
		int           shift;
		int           i;
		int           k;
		int           dest;

		lod = lodIndices[childIndex];
		if ( lod < 0 )
			continue;

		model      = dobj->models[childIndex];
		surfsField = model->info->lodInfo[lod].surfs;
		if ( !surfsField )
			continue;

		boneCount    = model->info->parts->data->hierarchy->names->count;
		extraWords   = ( boneCount - 1 ) >> 5;
		surfsHdr     = surfsField->surfs;
		surfaceCount = surfsHdr->surfaceCount;
		childBaseBit = dobj->matOffset[childIndex];
		surfaces     = surfsHdr->surfaces;
		destWord     = childBaseBit >> 5;
		shift        = childBaseBit & 0x1F;

		if ( shift ) {
			int carryShift = 32 - shift;

			for ( i = 0; i < surfaceCount; ++i, ++out, ++surfaces ) {
				out->subMatIndex = (short)i;
				out->modelIndex   = (short)childIndex;

				partBits[destWord] |= (*surfaces)->partBits[0] << shift;
				dest = destWord + 1;
				for ( k = 0; k < extraWords; ++k ) {
					partBits[dest] |= ( (*surfaces)->partBits[k] >> carryShift ) | ( (*surfaces)->partBits[k + 1] << shift );
					++dest;
				}
				partBits[dest] |= (*surfaces)->partBits[k] >> carryShift;
			}
		} else {
			for ( i = 0; i < surfaceCount; ++i, ++out, ++surfaces ) {
				out->subMatIndex = (short)i;
				out->modelIndex   = (short)childIndex;
				dest = destWord;
				for ( k = 0; k <= extraWords; ++k ) {
					partBits[dest] |= (*surfaces)->partBits[k];
					++dest;
				}
			}
		}
	}
	return;
}

int DObjGetBoneIndex( const char *tagName, DObj *dobj ) {
	unsigned short handle = SL_FindLowercaseString( tagName );

	if ( handle )
		return DObjGetBoneIndexInternal( dobj, handle );
	return -1;
}

const char *DObjGetBoneName( DObj *dobj, int boneIndex ) {
	XModelPartNameTable *names;
	int                  base;
	int                  childIndex;
	int                  childCount;
	int                  localIndex;
	XModel              *model;

	childCount = dobj->numModels;
	base       = 0;
	for ( childIndex = 0; childIndex < childCount; ++childIndex ) {
		model      = dobj->models[childIndex];
		names      = model->info->parts->data->hierarchy->names;
		localIndex = boneIndex - base;
		if ( localIndex < names->count ) {
			return SL_ConvertToString( names->handles[localIndex] );
		}
		base += model->info->parts->data->hierarchy->names->count;
	}
	return 0;
}

XAnimTree *DObjGetTree( DObj *dobj ) {
	return dobj->tree;
}

// true if any child model failed to load and is showing the default model
int DObjBad( DObj *dobj ) {
	int childIndex;

	for ( childIndex = (int)dobj->numModels - 1; childIndex >= 0; --childIndex ) {
		if ( XModelBad( dobj->models[childIndex] ) )
			return 1;
	}
	return 0;
}

int DObjNumBones( DObj *dobj ) {
	return dobj->numBones;
}

void LocalMatrixTransformVector43( const float *vec, const DObjSkelMat *mat, float *out ) {
	out[0] = mat->axis[2][0] * vec[2] + mat->axis[1][0] * vec[1] + vec[0] * mat->axis[0][0] + mat->origin[0];
	out[1] = mat->axis[0][1] * vec[0] + mat->axis[2][1] * vec[2] + mat->axis[1][1] * vec[1] + mat->origin[1];
	out[2] = mat->axis[0][2] * vec[0] + mat->axis[2][2] * vec[2] + mat->axis[1][2] * vec[1] + mat->origin[2];
}

void LocalInvMatrixTransformVector43( const float *point, const DObjSkelMat *mat, float *out ) {
	float dx;
	float dy;
	float dz;

	dx = point[0] - mat->origin[0];
	dy = point[1] - mat->origin[1];
	dz = point[2] - mat->origin[2];
	out[0] = dz * mat->axis[0][2] + dy * mat->axis[0][1] + dx * mat->axis[0][0];
	out[1] = dz * mat->axis[1][2] + dy * mat->axis[1][1] + dx * mat->axis[1][0];
	out[2] = dz * mat->axis[2][2] + dy * mat->axis[2][1] + dx * mat->axis[2][0];
}

void DObjTraceline( DObjTrace *trace, DObj *dobj, const float *start,
                         const float *end, const unsigned char *partState ) {
	unsigned short       remappedPartStateIndices[128];
	float                delta[3];
	float                invLenSq;
	const unsigned char *remapPair;
	DObjSkelMat         *basePose;
	unsigned int         bestPriority;
	int                  globalPart;
	int                  childIndex;
	int                  hitAxis;
	float                hitSign;

	VectorSubtract( end, start, delta );
	invLenSq = 1.0f / DotProduct( delta, delta );

	basePose = DObjGetMatrixArray( dobj, 0 );

	trace->surfaceFlags = 0;
	trace->startsolid   = 0;
	trace->allsolid     = 0;
	trace->partName     = 0;
	trace->partGroup    = 0;
	VectorClear( trace->normal );

	bestPriority = 2;
	remapPair = (const unsigned char *)
	                SL_ConvertToString( dobj->duplicateParts )
	          + DOBJ_TRACE_REMAP_PREFIX;
	globalPart = 0;
	hitAxis    = -1;
	hitSign    = 0.0f;

	for ( childIndex = 0; childIndex < (int)dobj->numModels; ++childIndex ) {
		XModelPartsData     *parts;
		XModelPartNameTable *names;
		int                  numParts;
		int                  localPart;
#ifndef SINGLEPLAYER
		unsigned int         ignore;
#endif

		parts    = dobj->models[childIndex]->info->parts->data;
		names    = parts->hierarchy->names;
		numParts = names->count;
#ifndef SINGLEPLAYER
		ignore   = ( 1 << childIndex ) & dobj->ignoreCollision;
#endif

		for ( localPart = 0; localPart < numParts; ++localPart, ++basePose, ++globalPart ) {
			unsigned short  partStateIndex;
			unsigned int    partPriority;
			XBoneInfo *part;
			const float    *m;
			float           dx;
			float           dy;
			float           dz;
			float           center[3];
			float           startToCenter[3];
			float           offset[3];
			float           projection;
			float           distSq;
			float           radiusDelta;
			float           localStart[3];
			float           localEnd[3];
			float           enter;
			float           exitFrac;
			float           sign;
			const float    *bounds;
			unsigned char   startInside;
			unsigned char   endInside;
			int             axis;

			partStateIndex = parts->partClassification[localPart];
			partPriority   = partState[partStateIndex];

			if ( globalPart == remapPair[0] - 1 ) {
				remapPair += 2;
				if ( partPriority == 1 ) {
					partStateIndex = remappedPartStateIndices[remapPair[-1] - 1];
					partPriority   = partState[partStateIndex];
				}
			} else if ( partPriority == 1 ) {
				int rootPartCount = parts->numRootBones;

				if ( localPart < rootPartCount ) {
					unsigned char parentPart = dobj->modelParents[childIndex];

					if ( parentPart != DOBJ_CHILD_PARENT_NONE ) {
						partStateIndex = remappedPartStateIndices[parentPart];
					} else {
						partStateIndex = 0;
					}
				} else {
					int parentDelta = parts->hierarchy->parentList[localPart - rootPartCount];

					partStateIndex = remappedPartStateIndices[globalPart - parentDelta];
				}
				partPriority = partState[partStateIndex];
			}

			remappedPartStateIndices[globalPart] = partStateIndex;

#ifndef SINGLEPLAYER
			/* models attached with ignoreCollision are not traced against */
			if ( ignore ) {
				continue;
			}
#endif
			part = &parts->boneInfo[localPart];
			if ( part->radiusSquared == 0.0f ) {
				continue;
			}
			if ( bestPriority > partPriority ) {
				continue;
			}

			m = (const float *)basePose;
			LocalMatrixTransformVector43( part->offset, basePose, center );
			VectorSubtract( start, center, startToCenter );
			projection = -DotProduct( startToCenter, delta ) * invLenSq;
			if ( projection < 1.0f ) {
				if ( projection > 0.0f ) {
					VectorMA( startToCenter, projection, delta, offset );
					distSq = DotProduct( offset, offset );
				} else {
					distSq = DotProduct( startToCenter, startToCenter );
				}
			} else {
				VectorSubtract( end, center, offset );
				distSq = DotProduct( offset, offset );
			}

			radiusDelta = part->radiusSquared - distSq;
			if ( radiusDelta <= 0.0f ) {
				continue;
			}
			if ( bestPriority == partPriority
			  && projection - (float)sqrt( radiusDelta * invLenSq ) >= trace->fraction ) {
				continue;
			}

			dx = start[0] - m[12];
			dy = start[1] - m[13];
			dz = start[2] - m[14];
#ifdef SINGLEPLAYER
			localStart[0] = ( dx * m[0] + dy * m[1] ) + dz * m[2];
			localStart[1] = ( dz * m[6] + dy * m[5] ) + dx * m[4];
			localStart[2] = ( dz * m[10] + dy * m[9] ) + dx * m[8];
#else
			localStart[0] = ( dx * m[0] + dz * m[2] ) + dy * m[1];
			localStart[1] = ( dy * m[5] + dx * m[4] ) + dz * m[6];
			localStart[2] = ( dy * m[9] + dx * m[8] ) + dz * m[10];
#endif
			dx = end[0] - m[12];
			dy = end[1] - m[13];
			dz = end[2] - m[14];
#ifdef SINGLEPLAYER
			localEnd[0] = ( dx * m[0] + dy * m[1] ) + dz * m[2];
			localEnd[1] = ( dz * m[6] + dy * m[5] ) + dx * m[4];
			localEnd[2] = ( dz * m[10] + dy * m[9] ) + dx * m[8];
#else
			localEnd[0] = ( dx * m[0] + dz * m[2] ) + dy * m[1];
			localEnd[1] = ( dy * m[5] + dx * m[4] ) + dz * m[6];
			localEnd[2] = ( dy * m[9] + dx * m[8] ) + dz * m[10];
#endif

			enter       = 0.0f;
			exitFrac    = trace->fraction;
			startInside = 1;
			endInside   = 1;
			sign        = -1.0f;
			bounds      = part->bounds[0];

			for ( ;; ) {
				for ( axis = 0; axis < 3; ++axis ) {
					float  startDist = ( localStart[axis] - bounds[axis] ) * sign;
					float endDist   = ( localEnd[axis] - bounds[axis] ) * sign;
					float denom;

					if ( startDist > 0.0f ) {
						if ( endDist > 0.0f ) {
							goto nextPart;
						}
						startInside = 0;
						denom = startDist - endDist;
						if ( enter * denom < startDist ) {
							enter = startDist / denom;
							if ( enter >= exitFrac ) {
								goto nextPart;
							}
							hitSign = sign;
							hitAxis = axis;
						}
					} else if ( endDist > 0.0f ) {
						endInside = 0;
						denom = startDist - endDist;
						if ( exitFrac * denom < startDist ) {
							exitFrac = startDist / denom;
							if ( enter >= exitFrac ) {
								goto nextPart;
							}
						}
					}
				}
				if ( sign == 1.0f ) {
					break;
				}
				sign   = 1.0f;
				bounds += 3;
			}

			if ( startInside ) {
				trace->startsolid = 1;
				if ( endInside ) {
					trace->allsolid  = 1;
					trace->fraction  = 0.0f;
					trace->partName  = names->handles[localPart];
					trace->partGroup = partStateIndex;
					VectorClear( trace->normal );
					return;
				}
				continue;
			}

			if ( bestPriority == partPriority ) {
				if ( enter >= trace->fraction ) {
					continue;
				}
			} else {
				bestPriority = partPriority;
			}

			trace->fraction  = enter;
			trace->partName  = names->handles[localPart];
			trace->partGroup = partStateIndex;
			VectorScale( basePose->axis[hitAxis], hitSign, trace->normal );
nextPart:
			;
		}
	}
}

// traces against the geometry of every model that has the contents, and records the name of the bone that was hit
void DObjGeomTraceline( DObjTrace *trace, DObj *dobj, float *start, float *end, int contentmask ) {
	trace_t        work;
	const DObjSkelMat *basePose;
	XModelPartNameTable *partNames;
	int            i;
	int            hit;
	float initialFraction;

	basePose = &dobj->skel->mat[dobj->matOffset[0]];

	initialFraction=trace->fraction;
	trace->partName    = 0;
	trace->partGroup   = 0;
	trace->startsolid  = 0;
	trace->allsolid    = 0;
	work.surfaceFlags = 0;
	VectorClear( work.normal );

	work.fraction=initialFraction;
	for ( i = 0; i < (int)dobj->numModels; i++ ) {
		partNames = dobj->models[i]->info->parts->data->hierarchy->names;
		hit = XModelTraceLine( dobj->models[i], &work, basePose, start, end, contentmask );
		if ( hit >= 0 )
			trace->partName = partNames->handles[hit];
		basePose += partNames->count;
	}

	trace->fraction     = work.fraction;
	trace->surfaceFlags = work.surfaceFlags;
	trace->normal[0]    = work.normal[0];
	trace->normal[1]    = work.normal[1];
	trace->normal[2]    = work.normal[2];
}

int DObjGetLodForDist( DObj *dobj, int childIndex, float distance ) {
	return XModelGetLodForDist( dobj->models[childIndex], distance );
}

int DObjHasContents( DObj *dobj, int contentsMask ) {
	int childIndex;

	for ( childIndex = 0; childIndex < (int)dobj->numModels; ++childIndex ) {
		const XModelInfo *info = dobj->models[childIndex]->info;

		if ( contentsMask & info->contents )
			return 1;
	}
	return 0;
}
