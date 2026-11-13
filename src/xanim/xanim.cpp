extern "C" {
#include "../qcommon/qcommon.h"
}
#include <malloc.h>

#include "xanim_local.h"
#include "../script/scr_local.h"

// the animation files are little endian
float g_syncDtime;
float g_syncTime;
int g_len;
int g_numModels;
XModel **g_models;
DObj *g_obj;
int g_size;
int g_animPartBits[4];
int g_ignorePartBits[4];
unsigned short g_syncNewTimeCount;
unsigned short g_syncOldTimeCount;
unsigned short g_syncTimeCount;
unsigned short xanim_notifyEntId;
unsigned short g_end;
int g_bUseGoalWeight;
unsigned char g_bAbs;
XAnimTree *g_tree;
extern "C" {
int g_notifyListSize;
int g_xanim_user;   /* XAnim pool selector */
}
float g_dtime;


float g_syncNewTime;
float g_syncOldTime;

unsigned short xanim_pendingFilesHandle;
int g_info_usage;
int g_info_high_usage;
XAnimInfo g_info[2048];

#define XANIM_LANE(h)   ( g_info[h].states[g_xanim_user] )

/* multiplayer counts the infos of each tree, so there the free takes the tree */
#ifdef SINGLEPLAYER
#define XAnimFreeTreeInfo( tree, handle )   XAnimFreeInfo( handle )
#else
#define XAnimFreeTreeInfo( tree, handle )   XAnimFreeInfo( tree, handle )
#endif


extern "C" {
XAnimNotify_t g_notifyList[128];
}

#define XANIM_FILENAME_STRING_TYPE   7

extern int XAnimSetGoalWeightInternal( unsigned int nodeIndex, float weight, float blendTime,
                               float rate, bool force,
                               unsigned short notifyName,
                               unsigned short notifyType );

extern void XAnimUpdateServerNotify( unsigned int node );
extern void XAnimUpdateSyncTime( unsigned int nodeIndex, int forceClear );
extern void XAnimEnsureGoalWeightParent( unsigned int node, float blendTime );

extern void ReadQuat2( short *packed, short *out );

#define XANIM_REMAP_PREFIX          16
#define XANIM_REMAP_SENTINEL        127
#define XANIM_REMAP_STRING_TYPE     11

int XAnimGetTreeHighMemUsage() {
	return 68 * g_info_high_usage;
}

int XAnimGetTreeMemUsage() {
	return 68 * g_info_usage;
}

void XAnimInit() {
	int     node;

	for ( node = 0; node < 2048; ++node ) {
		g_info[node].prev = (unsigned short)( ( node + 2047 ) % 2048 );
		g_info[node].next = (unsigned short)( ( node + 1 ) % 2048 );
	}

	g_info[0].states[0].time = 0.0f;
	g_info[0].states[0].oldTime = 0.0f;
	g_info[0].states[1].time = 0.0f;
	g_info[0].states[1].oldTime = 0.0f;
	g_info[0].states[0].timeCount = 0;
	g_info[0].states[0].oldTimeCount = 0;
	g_info[0].states[1].timeCount = 0;
	g_info[0].states[1].oldTimeCount = 0;

	g_end = SL_GetString_( "end", 0, 3 );

	g_info_usage = 1;
	g_info_high_usage = 1;
}

void XAnimShutdown( void ) {
	if ( g_end ) {
		SL_RemoveRefToString( g_end );
		g_end = 0;
	}
}


void XAnimBeginLoadFiles( void ) {
	VariableValueInternal *node;

	node = AllocVariable();
	node->status = 111;
	node->u.halfword.lo = 0;
	node->u.halfword.hi = 0;

	xanim_pendingFilesHandle = (unsigned short)( node - scrVarNodes );
}

void XAnimLoadPendingFiles( void *( *allocFn )( int ) ) {
	unsigned short id;

	for ( id = FindNextSibling( xanim_pendingFilesHandle ); id; id = FindNextSibling( id ) ) {
		XAnimPrecache( SL_ConvertToString( (unsigned short)GetVariableName( id ) ), allocFn );
	}

	RemoveRefToObject( xanim_pendingFilesHandle );
	xanim_pendingFilesHandle = 0;
}

void XAnimFreeMemory( fileData_t *file ) {
	XAnimParts      *parts = (XAnimParts *)file->data;
	unsigned short  *partNameHandles;
	unsigned short  *names;
	XAnimNotifyInfo *notify;
	int              partNameCount;
	int              i;

	if ( (unsigned short)xanim_pendingFilesHandle ) {
		unsigned short nameHandle;

		nameHandle = SL_GetLowercaseString_( file->name, 0, XANIM_FILENAME_STRING_TYPE );
		GetVariableIndexInternal( (unsigned short)xanim_pendingFilesHandle, nameHandle );
		SL_RemoveRefToString( nameHandle );
	}

	partNameHandles = (unsigned short *)parts->names;
	partNameCount   = (short)partNameHandles[0];
	names           = partNameHandles + 1;

	for ( i = 0; i < partNameCount; ++i ) {
		SL_RemoveRefToString( names[i] );
	}

	notify = parts->notify;
	if ( notify != 0 ) {
		while ( notify->name != 0 ) {
			SL_RemoveRefToString( notify->name );
			++notify;
		}
	}
}

char *ReadNoteTracks( const char *animName, char *pos, XAnimParts *parts,
                          void *( *alloc )( int ) ) {
	int              count;
	int              i;
	char            *namePtr;
	XAnimNotifyInfo *notify;
	int              frame;

	count   = *(unsigned char *)pos;
	namePtr = pos + 1;
	notify  = (XAnimNotifyInfo *)alloc( 8 * count + 10 );

	parts->notify = notify;

	for ( i = 0; i < count; ++i ) {
		notify->name = SL_GetString_( namePtr, 0, 3 );
		namePtr += strlen( namePtr ) + 1;
		frame = *(unsigned short *)namePtr;
		namePtr += 2;

		notify->time = parts->numframes
		                   ? (float)frame / parts->numframes
		                   : 0.0f;
		++notify;
	}

	notify->name      = SL_GetString_( "end", 0, 3 );
	notify->time = 1.0f;
	( notify + 1 )->name = 0;

	return namePtr;
}

/* Loads and unpacks xanim/<animName> into an XAnimParts record. */
void XAnimPrecache( const char *animName, void *( *alloc )( int ) ) {
	fileData_t *fileData = FS_GetDataForFile( "xanim", animName, "" );

	if ( !fileData ) {
		Com_Error( ERR_DROP, "\025Cannot precache 'xanim/%s'.", animName );
		return;
	}

	if ( !fileData->data ) {
		char                 Buffer[1024];
		void                *Block;
		unsigned char       *pos;
		int                  version;
		unsigned short       numFrames;
		unsigned short       fileFrames;
		short                partCount;
		unsigned short      *partNameHandles;
		unsigned short      *partNames;
		unsigned char        flags;
		short                frameRate;
		unsigned char        looped;
		unsigned char        hasDeltaMotion;
		unsigned char        smallIndices;
		XAnimParts          *parts;
		XAnimDeltaPart *stream;
		int                  bitsetBytes;
		const char          *negateBits;
		char                *isSmallBits;
		unsigned short       rotCount;
		unsigned short       transCount;
		int                  partIndex;
		int                  i;
		int                  w;
		short                quat[4];
		float                trans[3];

		sprintf( Buffer, "xanim/%s", animName );
		if ( FS_ReadFile( Buffer, &Block ) < 0 ) {
			Com_Error( ERR_DROP, "\025Cannot find 'xanim/%s'.", animName );
			return;
		}

		pos     = (unsigned char *)Block;
		version = LittleShort( *(short *)pos );
		pos    += 2;
		if ( version != 14 ) {
			FS_FreeFile( Block );
			Com_Error( ERR_DROP, "\025xanim '%s' out of date (version %d, expecting %d)",
			           animName, version, 14 );
			return;
		}

		fileFrames = LittleShort( *(unsigned short *)pos );
		pos      += 2;
		partCount = LittleShort( *(short *)pos );
		pos      += 2;

		partNameHandles    = (unsigned short *)alloc( 2 * partCount + 2 );
		partNames          = partNameHandles + 1;
		partNameHandles[0] = (unsigned short)partCount;

		flags          = *pos;
		pos           += 1;
		looped         = flags & 1;
		hasDeltaMotion = ( flags >> 1 ) & 1;
		frameRate      = *(short *)pos;
		pos           += 2;
#ifdef SINGLEPLAYER
		frameRate      = LittleShort( frameRate );
#endif

		parts                  = (XAnimParts *)alloc( 32 );
		parts->names = (XModelPartNameTable *)partNameHandles;
		parts->framerate       = (float)frameRate;
		parts->bLoop          = looped;
		parts->bDelta  = hasDeltaMotion;

		if ( looped )
			numFrames = fileFrames + 1;
		else
			numFrames = fileFrames;
		smallIndices              = numFrames <= 0x100;
		parts->numframes = (unsigned short)( numFrames - 1 );
		parts->frequency = parts->numframes ? parts->framerate / parts->numframes : 0.0f;

		if ( hasDeltaMotion ) {
			XAnimDeltaPart *dm = (XAnimDeltaPart *)alloc( 8 );

			parts->deltaPart = dm;

			rotCount = *(unsigned short *)pos;
			pos     += 2;
			if ( !rotCount ) {
				dm->quat = 0;
			} else if ( rotCount == 1 ) {
				ReadQuat2( (short *)pos, quat );
				pos += 2;
				dm->quat = (XAnimDeltaKeys *)alloc( 8 );
				dm->quat->quat[0] = quat[0];
				dm->quat->quat[1] = quat[1];
				dm->quat->size = 0;
			} else {
				if ( rotCount < numFrames ) {
					if ( smallIndices ) {
						dm->quat = (XAnimDeltaKeys *)alloc( rotCount + 7 );
						memcpy( dm->quat->indices, pos, rotCount );
						pos += rotCount;
					} else {
						dm->quat = (XAnimDeltaKeys *)alloc( 2 * rotCount + 6 );
						memcpy( dm->quat->indices, pos, 2 * rotCount );
						pos += 2 * rotCount;
					}
				} else {
					dm->quat = (XAnimDeltaKeys *)alloc( 8 );
				}
				dm->quat->frames = alloc( 4 * rotCount );
				ReadQuat2( (short *)pos, quat );
				( (short (*)[2])dm->quat->frames )[0][0] = quat[0];
				pos += 2;
				( (short (*)[2])dm->quat->frames )[0][1] = quat[1];
				for ( i = 1; i < rotCount; ++i ) {
					ReadQuat2( (short *)pos, quat );
					( (short (*)[2])dm->quat->frames )[i][0] = quat[0];
					( (short (*)[2])dm->quat->frames )[i][1] = quat[1];
					pos += 2;
				}
				for ( i = 1; i < rotCount; ++i ) {
					short *prev = ( (short (*)[2])dm->quat->frames )[i - 1];
					short *cur  = ( (short (*)[2])dm->quat->frames )[i];

					if ( cur[0] * prev[0] + cur[1] * prev[1] < 0 ) {
						cur[0] = -cur[0];
						cur[1] = -cur[1];
					}
				}
				dm->quat->size = rotCount - 1;
			}

			transCount = *(unsigned short *)pos;
			pos     += 2;
			if ( !transCount ) {
				dm->trans = 0;
			} else if ( transCount == 1 ) {
				VectorCopy( (float *)pos, trans );
				pos += 12;
				dm->trans = (XAnimDeltaKeys *)alloc( 16 );
				dm->trans->x = trans[0];
				dm->trans->y = trans[1];
				dm->trans->z = trans[2];
				dm->trans->size = 0;
			} else {
				if ( transCount < numFrames ) {
					if ( smallIndices ) {
						dm->trans = (XAnimDeltaKeys *)alloc( transCount + 7 );
						memcpy( dm->trans->indices, pos, transCount );
						pos += transCount;
					} else {
						dm->trans = (XAnimDeltaKeys *)alloc( 2 * transCount + 6 );
						memcpy( dm->trans->indices, pos, 2 * transCount );
						pos += 2 * transCount;
					}
				} else {
					dm->trans = (XAnimDeltaKeys *)alloc( 8 );
				}
				dm->trans->frames = alloc( 12 * transCount );
				for ( i = 0; i < transCount; ++i ) {
					( (float (*)[3])dm->trans->frames )[i][0] = ( (float *)pos )[0];
					( (float (*)[3])dm->trans->frames )[i][1] = ( (float *)pos )[1];
					( (float (*)[3])dm->trans->frames )[i][2] = ( (float *)pos )[2];
					pos += 12;
				}
				dm->trans->size = transCount - 1;
			}
		}

		bitsetBytes = ( ( partCount - 1 ) >> 3 ) + 1;
		negateBits  = (const char *)pos;
		pos        += bitsetBytes;
		isSmallBits = (char *)alloc( bitsetBytes );
		memcpy( isSmallBits, pos, bitsetBytes );
		pos += bitsetBytes;
		parts->simpleQuatBits = (unsigned char *)isSmallBits;

		for ( i = 0; i < partCount; ++i ) {
			unsigned int len = (unsigned int)strlen( (const char *)pos ) + 1;

			partNames[i] = SL_GetStringOfLen( (const char *)pos, 0, len, 9 );
			pos += len;
		}

		_alloca( 8 * partCount );
		_alloca( 12 * partCount );
		parts->parts = (XAnimDeltaPart *)alloc( partCount * sizeof( XAnimDeltaPart ) );

		for ( partIndex = 0; partIndex < partCount; ++partIndex ) {
			unsigned char negateFirst;
			unsigned char smallRotation;

			negateFirst   = ( negateBits[partIndex >> 3] & ( 1 << ( partIndex & 7 ) ) ) != 0;
			smallRotation = ( isSmallBits[partIndex >> 3] & ( 1 << ( partIndex & 7 ) ) ) != 0;
			stream        = &parts->parts[partIndex];
			rotCount = *(unsigned short *)pos;
			pos     += 2;
			if ( !rotCount ) {
				stream->quat = 0;
			} else if ( rotCount == 1 ) {
				if ( smallRotation ) {
					quat[0] = LittleShort( *(short *)pos );
					{
						int dist = 1073676289 - quat[0] * quat[0];
						if ( dist > 0 )
							w = (int)(unsigned int)floor( sqrt( (double)dist ) + 0.5 );
						else
							w = 0;
					}
					quat[1] = (short)w;
					pos    += 2;
					if ( negateFirst ) {
						quat[0] = -quat[0];
						quat[1] = -quat[1];
					}
					stream->quat = (XAnimDeltaKeys *)alloc( 8 );
					stream->quat->quat[0] = quat[0];
					stream->quat->quat[1] = quat[1];
				} else {
					ReadQuat( (const short *)pos, quat );
					pos += 6;
					if ( negateFirst ) {
						quat[0] = -quat[0];
						quat[1] = -quat[1];
						quat[2] = -quat[2];
						quat[3] = -quat[3];
					}
					stream->quat = (XAnimDeltaKeys *)alloc( 10 );
					stream->quat->quat[0] = quat[0];
					stream->quat->quat[1] = quat[1];
					stream->quat->quatZ = quat[2];
					stream->quat->quatW = quat[3];
				}
				stream->quat->size = 0;
			} else {
				if ( rotCount < numFrames ) {
					if ( smallIndices ) {
						stream->quat = (XAnimDeltaKeys *)alloc( rotCount + 7 );
						memcpy( stream->quat->indices, pos, rotCount );
						pos += rotCount;
					} else {
						stream->quat = (XAnimDeltaKeys *)alloc( 2 * rotCount + 6 );
						memcpy( stream->quat->indices, pos, 2 * rotCount );
						pos += 2 * rotCount;
					}
				} else {
					stream->quat = (XAnimDeltaKeys *)alloc( 8 );
				}
				if ( smallRotation ) {
					stream->quat->frames = alloc( 4 * rotCount );
					quat[0] = LittleShort( *(short *)pos );
					{
						int dist = 1073676289 - quat[0] * quat[0];
						if ( dist > 0 )
							w = (int)(unsigned int)floor( sqrt( (double)dist ) + 0.5 );
						else
							w = 0;
					}
					quat[1] = (short)w;
					pos    += 2;
					if ( negateFirst ) {
						quat[0] = -quat[0];
						quat[1] = -quat[1];
					}
					( (short (*)[2])stream->quat->frames )[0][0] = quat[0];
					( (short (*)[2])stream->quat->frames )[0][1] = quat[1];
					for ( i = 1; i < rotCount; ++i ) {
						quat[0] = LittleShort( *(short *)pos );
						{
							int dist = 1073676289 - quat[0] * quat[0];
							if ( dist > 0 )
								w = (int)(unsigned int)floor( sqrt( (double)dist ) + 0.5 );
							else
								w = 0;
						}
						quat[1] = (short)w;
						( (short (*)[2])stream->quat->frames )[i][0] = quat[0];
						pos += 2;
						( (short (*)[2])stream->quat->frames )[i][1] = quat[1];
					}
					for ( i = 1; i < rotCount; ++i ) {
						short *prev = ( (short (*)[2])stream->quat->frames )[i - 1];
						short *cur  = ( (short (*)[2])stream->quat->frames )[i];

						if ( cur[0] * prev[0] + cur[1] * prev[1] < 0 ) {
							cur[0] = -cur[0];
							cur[1] = -cur[1];
						}
					}
				} else {
					stream->quat->frames = alloc( 8 * rotCount );
					ReadQuat( (const short *)pos, quat );
					pos += 6;
					if ( negateFirst ) {
						quat[0] = -quat[0];
						quat[1] = -quat[1];
						quat[2] = -quat[2];
						quat[3] = -quat[3];
					}
					( (short (*)[4])stream->quat->frames )[0][0] = quat[0];
					( (short (*)[4])stream->quat->frames )[0][1] = quat[1];
					( (short (*)[4])stream->quat->frames )[0][2] = quat[2];
					( (short (*)[4])stream->quat->frames )[0][3] = quat[3];
					for ( i = 1; i < rotCount; ++i ) {
						ReadQuat( (const short *)pos, quat );
						( (short (*)[4])stream->quat->frames )[i][0] = quat[0];
						( (short (*)[4])stream->quat->frames )[i][1] = quat[1];
						( (short (*)[4])stream->quat->frames )[i][2] = quat[2];
						( (short (*)[4])stream->quat->frames )[i][3] = quat[3];
						pos += 6;
					}
					for ( i = 1; i < rotCount; ++i ) {
						short *prev = ( (short (*)[4])stream->quat->frames )[i - 1];
						short *cur  = ( (short (*)[4])stream->quat->frames )[i];

						if ( cur[0] * prev[0] + cur[1] * prev[1] + cur[2] * prev[2] + cur[3] * prev[3] < 0 ) {
							cur[0] = -cur[0];
							cur[1] = -cur[1];
							cur[2] = -cur[2];
							cur[3] = -cur[3];
						}
					}
				}
				stream->quat->size = rotCount - 1;
			}

			transCount = *(unsigned short *)pos;
			pos     += 2;
			if ( !transCount ) {
				stream->trans = 0;
			} else if ( transCount == 1 ) {
				VectorCopy( (float *)pos, trans );
				pos += 12;
				stream->trans = (XAnimDeltaKeys *)alloc( 16 );
				stream->trans->x = trans[0];
				stream->trans->y = trans[1];
				stream->trans->z = trans[2];
				stream->trans->size = 0;
			} else {
				if ( transCount < numFrames ) {
					if ( smallIndices ) {
						stream->trans = (XAnimDeltaKeys *)alloc( transCount + 7 );
						memcpy( stream->trans->indices, pos, transCount );
						pos += transCount;
					} else {
						stream->trans = (XAnimDeltaKeys *)alloc( 2 * transCount + 6 );
						memcpy( stream->trans->indices, pos, 2 * transCount );
						pos += 2 * transCount;
					}
				} else {
					stream->trans = (XAnimDeltaKeys *)alloc( 8 );
				}
				stream->trans->frames = alloc( 12 * transCount );
				for ( i = 0; i < transCount; ++i ) {
					( (float (*)[3])stream->trans->frames )[i][0] = ( (float *)pos )[0];
					( (float (*)[3])stream->trans->frames )[i][1] = ( (float *)pos )[1];
					( (float (*)[3])stream->trans->frames )[i][2] = ( (float *)pos )[2];
					pos += 12;
				}
				stream->trans->size = transCount - 1;
			}
		}

		ReadNoteTracks( animName, (char *)pos, parts, alloc );

		FS_FreeFile( Block );

		fileData->data          = parts;
		fileData->clearCallback = XAnimFreeMemory;
	}
}

void XAnimCreate( const char *animName, XAnim *tree, unsigned short index ) {
	fileData_t *result;
	XAnimEntry *entry;

	result = FS_GetDataForFile( "xanim", animName, "" );
	if ( !result ) {
		Com_Error( ERR_DROP, "\025Cannot find 'xanim/%s'", animName );
		return;
	}
	entry = &tree->entries[index];
	entry->numAnims = 0;
	entry->u.parts = result;
}

unsigned short *XAnimBlend(
		XAnim *tree,
		unsigned short index,
		int unused,
		unsigned short firstChildIndex,
		unsigned short childCount,
		unsigned short flags ) {
	XAnimEntry     *entry  = &tree->entries[index];
	unsigned short *result = (unsigned short *)entry;
	int             i;

	entry->numAnims               = childCount;
	entry->u.s.flags           = flags;
	entry->u.s.children = firstChildIndex;

	for ( i = 0; i < (int)childCount; ++i ) {
		int childSlot = i + entry->u.s.children;

		tree->entries[childSlot].parent = index;
	}
	return result;
}

XAnim *XAnimCreateAnims( int nodeCount, const char *name, void *( *alloc )( int ) ) {
	XAnim *tree = (XAnim *)alloc( 8 * nodeCount + 8 );

	tree->debugName      = name;
	tree->size = nodeCount;
	return tree;
}

/*
 * XAnimFreeTree has to work out the same size as XAnimCreateTree.
 */

XAnimTree *XAnimCreateTree( XAnim *sourceTree, void *( *alloc )( int ) ) {
	int n = sourceTree->size;
	XAnimTreeLayout layout;
	int size;
	XAnimTree *tree;

#ifdef SINGLEPLAYER
	layout.headerSize = 2 * n + 8;
#else
	layout.headerSize = 2 * n + 12;
#endif
	layout.remapCount = 3 * n + 1;
	size = layout.headerSize + 2 * layout.remapCount;
	tree = (XAnimTree *)alloc( size );

	Com_Memset( tree, 0, size );
	tree->anims = sourceTree;
	return tree;
}

int XAnimFreeTree( XAnimTree *tree, int ( *copy )( XAnimTree *, int ) ) {
	int n = tree->anims->size;
	XAnimTreeLayout layout;   /* see XAnimCreateTree */

#ifdef SINGLEPLAYER
	layout.headerSize = 2 * n + 8;
#else
	layout.headerSize = 2 * n + 12;
#endif
	layout.remapCount = 3 * n + 1;
	return copy( tree, layout.headerSize + 2 * layout.remapCount );
}

XAnim *XAnimGetAnims( XAnimTree *tree ) {
	return tree->anims;
}

short XAnimSetModel( XAnimEntry *entry, XModel **models, int numModels ) {
	unsigned char        *remap;
	const XModelPartNameTable *animPartNameTable;
	const unsigned short *animPartNames;
	int                   animPartCount;
	unsigned int          remapSize;
	int                   sourcePart;
	int                   modelIndex;
	int                   i;

	animPartNameTable = ((XAnimParts *)entry->u.parts->data)->names;
	animPartCount = animPartNameTable->count;
	animPartNames = animPartNameTable->handles;
	remapSize     = (unsigned int)( animPartCount + XANIM_REMAP_PREFIX );
	remap = (unsigned char *)_alloca( remapSize );

	memset( remap, 0, XANIM_REMAP_PREFIX );
	for ( i = animPartCount - 1; i >= 0; --i ) {
		remap[XANIM_REMAP_PREFIX + i] = XANIM_REMAP_SENTINEL;
	}

	sourcePart = 0;
	for ( modelIndex = 0; modelIndex < numModels; ++modelIndex ) {
		const XModelPartNameTable *modelParts;
		int                            modelPartCount;
		int                            modelPart;
		const unsigned short          *handles;

		modelParts = models[modelIndex]->info->parts->data->hierarchy->names;
		modelPartCount = modelParts->count;
		handles        = modelParts->handles;

		for ( modelPart = 0; modelPart < modelPartCount;
		      ++modelPart, ++sourcePart ) {
			unsigned short modelPartName = handles[modelPart];
			int            animPart;

			for ( animPart = animPartCount - 1; animPart >= 0; --animPart ) {
				if ( modelPartName != animPartNames[animPart] ) {
					continue;
				}
				if ( remap[XANIM_REMAP_PREFIX + animPart] == XANIM_REMAP_SENTINEL ) {
					remap[XANIM_REMAP_PREFIX + animPart] = (unsigned char)sourcePart;
					remap[sourcePart >> 3] |= 1 << ( sourcePart & 7 );
				}
				break;
			}
		}
	}

	return (short)SL_GetStringOfLen( (const char *)remap, 0, remapSize,
	                                   XANIM_REMAP_STRING_TYPE );
}

int XAnimFindByteKey( float frameFrac, const unsigned char *keys, int targetKey, int keyCount ) {
	int lo  = 0;
	int mid = (int)( (float)keyCount * frameFrac );

	if ( targetKey < keys[mid] ) {
		keyCount = mid;
		for ( ;; ) {
			mid = ( lo + keyCount ) / 2;
			if ( targetKey < keys[mid] ) {
				keyCount = mid;
				continue;
			}
			if ( targetKey < keys[mid + 1] )
				return mid;
			--keyCount;
			lo = mid + 1;
			if ( targetKey >= keys[keyCount] )
				return keyCount;
		}
	}

	if ( targetKey < keys[mid + 1] )
		return mid;
	lo = mid + 1;
	for ( ;; ) {
		mid = ( lo + keyCount ) / 2;
		if ( targetKey < keys[mid] ) {
			++lo;
			keyCount = mid;
			if ( targetKey < keys[lo] )
				return lo - 1;
			continue;
		}
		if ( targetKey < keys[mid + 1] )
			return mid;
		lo = mid + 1;
	}
}

int XAnimFindShortKey( float frameFrac, const unsigned short *keys, int targetKey, int keyCount ) {
	int lo  = 0;
	int mid = (int)( (float)keyCount * frameFrac );

	if ( targetKey < keys[mid] ) {
		keyCount = mid;
		for ( ;; ) {
			mid = ( lo + keyCount ) / 2;
			if ( targetKey < keys[mid] ) {
				keyCount = mid;
				continue;
			}
			if ( targetKey < keys[mid + 1] )
				return mid;
			--keyCount;
			lo = mid + 1;
			if ( targetKey >= keys[keyCount] )
				return keyCount;
		}
	}

	if ( targetKey < keys[mid + 1] )
		return mid;
	lo = mid + 1;
	for ( ;; ) {
		mid = ( lo + keyCount ) / 2;
		if ( targetKey < keys[mid] ) {
			++lo;
			keyCount = mid;
			if ( targetKey < keys[lo] )
				return lo - 1;
			continue;
		}
		if ( targetKey < keys[mid + 1] )
			return mid;
		lo = mid + 1;
	}
}

void XAnimCalcPartsSmallIndices( XAnimParts *parts, const unsigned char *remap,
                        float frameFrac, float weight, DObjAnimMat *matArray ) {
	float       rotScale      = weight * ( 1.0f / 32767.0f );
	int         numFrames     = parts->numframes;
	float       time          = numFrames * frameFrac;
	int         frameIndex    = (int)time;
	const char *rot2Bits      = (const char *)parts->simpleQuatBits;
	int         animPartCount = parts->names->count;
	int         partIndex;
	int         key;

	for ( partIndex = 0; partIndex < animPartCount; ++partIndex ) {
		int                   bone = remap[partIndex];
		const XAnimDeltaPart *part;
		const XAnimDeltaKeys *quat;
		const XAnimDeltaKeys *trans;
		DObjAnimMat          *mat;

		if ( ((const char *)g_ignorePartBits)[bone >> 3] & (1 << (bone & 7)) )
			continue;

		mat  = &matArray[bone];
		part = &parts->parts[partIndex];
		quat = part->quat;

		if ( rot2Bits[partIndex >> 3] & (1 << (partIndex & 7)) ) {
			/* only z and w are stored */
			if ( quat ) {
				int quatSize = quat->size;

				if ( !quatSize ) {
					mat->quat[2] += ( (const short *)&quat->frames )[0] * rotScale;
					mat->quat[3] += ( (const short *)&quat->frames )[1] * rotScale;
				} else {
					const short (*frames)[2];
					float         keyFrac;
					int           cur;
					int           delta;

					if ( quatSize < numFrames ) {
						key     = XAnimFindByteKey( frameFrac, quat->indices, frameIndex, quatSize );
						keyFrac = ( time - quat->indices[key] ) / ( quat->indices[key + 1] - quat->indices[key] );
					} else {
						key     = frameIndex;
						keyFrac = time - frameIndex;
					}
					frames = (const short (*)[2])quat->frames;
					cur   = frames[key][0];
					delta = frames[key + 1][0] - cur;
					mat->quat[2] += (float)( delta * keyFrac + cur ) * rotScale;
					cur   = frames[key][1];
					delta = frames[key + 1][1] - cur;
					mat->quat[3] += (float)( delta * keyFrac + cur ) * rotScale;
				}
			} else {
				mat->quat[3] += weight;
			}
		} else {
			int quatSize = quat->size;

			if ( !quatSize ) {
				mat->quat[0] += ( (const short *)&quat->frames )[0] * rotScale;
				mat->quat[1] += ( (const short *)&quat->frames )[1] * rotScale;
				mat->quat[2] += ( (const short *)&quat->frames )[3] * rotScale;
				mat->quat[3] += ( (const short *)&quat->frames )[4] * rotScale;
			} else {
				const short (*frames)[4];
				float         keyFrac;

				if ( quatSize < numFrames ) {
					key     = XAnimFindByteKey( frameFrac, quat->indices, frameIndex, quatSize );
					keyFrac = ( time - quat->indices[key] ) / ( quat->indices[key + 1] - quat->indices[key] );
				} else {
					key     = frameIndex;
					keyFrac = time - frameIndex;
				}
				frames = (const short (*)[4])quat->frames;
				mat->quat[0] += (float)( ( frames[key + 1][0] - frames[key][0] ) * keyFrac + frames[key][0] ) * rotScale;
				mat->quat[1] += (float)( ( frames[key + 1][1] - frames[key][1] ) * keyFrac + frames[key][1] ) * rotScale;
				mat->quat[2] += (float)( ( frames[key + 1][2] - frames[key][2] ) * keyFrac + frames[key][2] ) * rotScale;
				mat->quat[3] += (float)( ( frames[key + 1][3] - frames[key][3] ) * keyFrac + frames[key][3] ) * rotScale;
			}
		}

		trans = part->trans;
		if ( trans ) {
			int transSize = trans->size;

			if ( !transSize ) {
				mat->trans[0] += weight * trans->x;
				mat->trans[1] += weight * trans->y;
				mat->trans[2] += weight * trans->z;
			} else {
				const float (*frames)[3];
				float         keyFrac;

				if ( transSize < numFrames ) {
					key     = XAnimFindByteKey( frameFrac, trans->indices, frameIndex, transSize );
					keyFrac = ( time - trans->indices[key] ) / ( trans->indices[key + 1] - trans->indices[key] );
				} else {
					key     = frameIndex;
					keyFrac = time - frameIndex;
				}
				frames = (const float (*)[3])trans->frames;
				mat->trans[0] += ( ( frames[key + 1][0] - frames[key][0] ) * keyFrac + frames[key][0] ) * weight;
				mat->trans[1] += ( ( frames[key + 1][1] - frames[key][1] ) * keyFrac + frames[key][1] ) * weight;
				mat->trans[2] += ( ( frames[key + 1][2] - frames[key][2] ) * keyFrac + frames[key][2] ) * weight;
			}
		}

		mat->weight += weight;
	}
}

void XAnimCalcPartsLargeIndices( XAnimParts *parts, const unsigned char *remap,
                        float frameFrac, float weight, DObjAnimMat *matArray ) {
	float       rotScale      = weight * ( 1.0f / 32767.0f );
	int         numFrames     = parts->numframes;
	float       time          = numFrames * frameFrac;
	int         frameIndex    = (int)time;
	const char *rot2Bits      = (const char *)parts->simpleQuatBits;
	int         animPartCount = parts->names->count;
	int         partIndex;
	int         key;

	for ( partIndex = 0; partIndex < animPartCount; ++partIndex ) {
		int                   bone = remap[partIndex];
		const XAnimDeltaPart *part;
		const XAnimDeltaKeys *quat;
		const XAnimDeltaKeys *trans;
		DObjAnimMat          *mat;

		if ( ((const char *)g_ignorePartBits)[bone >> 3] & (1 << (bone & 7)) )
			continue;

		mat  = &matArray[bone];
		part = &parts->parts[partIndex];
		quat = part->quat;

		if ( rot2Bits[partIndex >> 3] & (1 << (partIndex & 7)) ) {
			/* only z and w are stored */
			if ( quat ) {
				int quatSize = quat->size;

				if ( !quatSize ) {
					mat->quat[2] += ( (const short *)&quat->frames )[0] * rotScale;
					mat->quat[3] += ( (const short *)&quat->frames )[1] * rotScale;
				} else {
					const short (*frames)[2];
					float         keyFrac;
					int           cur;
					int           delta;

					if ( quatSize < numFrames ) {
						key     = XAnimFindShortKey( frameFrac, (const unsigned short *)quat->indices, frameIndex, quatSize );
						keyFrac = ( time - ( (const unsigned short *)quat->indices )[key] ) / ( ( (const unsigned short *)quat->indices )[key + 1] - ( (const unsigned short *)quat->indices )[key] );
					} else {
						key     = frameIndex;
						keyFrac = time - frameIndex;
					}
					frames = (const short (*)[2])quat->frames;
					cur   = frames[key][0];
					delta = frames[key + 1][0] - cur;
					mat->quat[2] += (float)( delta * keyFrac + cur ) * rotScale;
					cur   = frames[key][1];
					delta = frames[key + 1][1] - cur;
					mat->quat[3] += (float)( delta * keyFrac + cur ) * rotScale;
				}
			} else {
				mat->quat[3] += weight;
			}
		} else {
			int quatSize = quat->size;

			if ( !quatSize ) {
				mat->quat[0] += ( (const short *)&quat->frames )[0] * rotScale;
				mat->quat[1] += ( (const short *)&quat->frames )[1] * rotScale;
				mat->quat[2] += ( (const short *)&quat->frames )[3] * rotScale;
				mat->quat[3] += ( (const short *)&quat->frames )[4] * rotScale;
			} else {
				const short (*frames)[4];
				float         keyFrac;

				if ( quatSize < numFrames ) {
					key     = XAnimFindShortKey( frameFrac, (const unsigned short *)quat->indices, frameIndex, quatSize );
					keyFrac = ( time - ( (const unsigned short *)quat->indices )[key] ) / ( ( (const unsigned short *)quat->indices )[key + 1] - ( (const unsigned short *)quat->indices )[key] );
				} else {
					key     = frameIndex;
					keyFrac = time - frameIndex;
				}
				frames = (const short (*)[4])quat->frames;
				mat->quat[0] += (float)( ( frames[key + 1][0] - frames[key][0] ) * keyFrac + frames[key][0] ) * rotScale;
				mat->quat[1] += (float)( ( frames[key + 1][1] - frames[key][1] ) * keyFrac + frames[key][1] ) * rotScale;
				mat->quat[2] += (float)( ( frames[key + 1][2] - frames[key][2] ) * keyFrac + frames[key][2] ) * rotScale;
				mat->quat[3] += (float)( ( frames[key + 1][3] - frames[key][3] ) * keyFrac + frames[key][3] ) * rotScale;
			}
		}

		trans = part->trans;
		if ( trans ) {
			int transSize = trans->size;

			if ( !transSize ) {
				mat->trans[0] += weight * trans->x;
				mat->trans[1] += weight * trans->y;
				mat->trans[2] += weight * trans->z;
			} else {
				const float (*frames)[3];
				float         keyFrac;

				if ( transSize < numFrames ) {
					key     = XAnimFindShortKey( frameFrac, (const unsigned short *)trans->indices, frameIndex, transSize );
					keyFrac = ( time - ( (const unsigned short *)trans->indices )[key] ) / ( ( (const unsigned short *)trans->indices )[key + 1] - ( (const unsigned short *)trans->indices )[key] );
				} else {
					key     = frameIndex;
					keyFrac = time - frameIndex;
				}
				frames = (const float (*)[3])trans->frames;
				mat->trans[0] += ( ( frames[key + 1][0] - frames[key][0] ) * keyFrac + frames[key][0] ) * weight;
				mat->trans[1] += ( ( frames[key + 1][1] - frames[key][1] ) * keyFrac + frames[key][1] ) * weight;
				mat->trans[2] += ( ( frames[key + 1][2] - frames[key][2] ) * keyFrac + frames[key][2] ) * weight;
			}
		}

		mat->weight += weight;
	}
}

void XAnimCalcNonLoopEnd( XAnimParts *parts, const unsigned char *remap, float weight, DObjAnimMat *matArray ) {
	float rotScale    = weight * ( 1.0f / 32767.0f );
	int   animPartCount = parts->names->count;
	const char *rot2Bits=(const char*)parts->simpleQuatBits;

	int   i;

	for ( i = 0; i < animPartCount; ++i ) {
		int bone = remap[i];

		if ( ( (1 << (bone & 7)) & ((const char *)g_ignorePartBits)[bone >> 3] ) != 0 )
			continue;

		{
			const XAnimDeltaPart  *stream = &parts->parts[i];
			const XAnimDeltaKeys  *quat   = stream->quat;
			DObjAnimMat            *mat   = &matArray[bone];
			float                   wRaw;
			float                   wDelta;


			if ( rot2Bits[i >> 3] & (1 << (i & 7)) ) {
				if ( quat ) {
					unsigned short keyCount = quat->size;

					if ( !keyCount ) {
						mat->quat[2] += (double)quat->quat[0] * rotScale;
						wRaw = quat->quat[1];
					} else {
						const short *data = ( (const short (*)[2])quat->frames )[keyCount];
						mat->quat[2] += (double)data[0] * rotScale;
						wRaw = data[1];
					}
					wDelta = wRaw * rotScale;
				} else {
					wDelta = weight;
				}
			} else {
				unsigned short keyCount = quat->size;

				if ( !keyCount ) {
					mat->quat[0] += (double)quat->quat[0] * rotScale;
					mat->quat[1] += (double)quat->quat[1] * rotScale;
					mat->quat[2] += (double)quat->quatZ * rotScale;
					wRaw = quat->quatW;
				} else {
					const short *data = ( (const short (*)[4])quat->frames )[keyCount];
					mat->quat[0] += (double)data[0] * rotScale;
					mat->quat[1] += (double)data[1] * rotScale;
					mat->quat[2] += (double)data[2] * rotScale;
					wRaw = data[3];
				}
				wDelta = wRaw * rotScale;
			}

			mat->quat[3] += wDelta;

			{
				const XAnimDeltaKeys *trans = stream->trans;

				if ( trans ) {
					unsigned short keyCount = trans->size;

					if ( !keyCount ) {
						mat->trans[0] += weight * trans->x;
						mat->trans[1] += weight * trans->y;
						mat->trans[2] += weight * trans->z;
					} else {
						const float *data = ( (const float (*)[3])trans->frames )[keyCount];
						mat->trans[0] += weight * data[0];
						mat->trans[1] += weight * data[1];
						mat->trans[2] += weight * data[2];
					}
				}
				mat->weight += weight;
			}
		}
	}
}

DObjAnimMat *XAnimClearData( DObjAnimMat *mats ) {
	int partCount = g_size;
	int i;

	for ( i = 0; i < partCount; ++i, ++mats ) {
		if ( ( (1 << (i & 7)) & ((const char *)g_ignorePartBits)[i >> 3] ) == 0 ) {
			mats->quat[0]  = 0.0f;
			mats->quat[1]  = 0.0f;
			mats->quat[2]  = 0.0f;
			mats->quat[3]  = 0.0f;
			mats->weight   = 0.0f;
			mats->trans[2] = 0.0f;
			mats->trans[1] = 0.0f;
			mats->trans[0] = 0.0f;
		}
	}
	return mats;
}

void XAnimCalcData( fileData_t *leafAsset, XAnimToXModel *animToModel, float weight,
                        DObjAnimMat *animMats, float frameFrac ) {
	XAnimParts    *parts;
	unsigned int bits;


	bits=animToModel->partBits[0];
	bits &= ~g_ignorePartBits[0];
	g_animPartBits[0] |= bits;
	bits=animToModel->partBits[1];
	bits &= ~g_ignorePartBits[1];
	g_animPartBits[1] |= bits;
	bits=animToModel->partBits[2];
	bits &= ~g_ignorePartBits[2];
	g_animPartBits[2] |= bits;
	bits=animToModel->partBits[3];
	bits &= ~g_ignorePartBits[3];
	g_animPartBits[3] |= bits;

	parts = (XAnimParts *)leafAsset->data;

	if ( frameFrac == 1.0f || !parts->numframes ) {
		XAnimCalcNonLoopEnd( parts, animToModel->boneIndex, weight, animMats ); return; }
	if ( parts->numframes < 0x100u ) {
		XAnimCalcPartsSmallIndices( parts, animToModel->boneIndex, frameFrac, weight, animMats ); return; }
	XAnimCalcPartsLargeIndices( parts, animToModel->boneIndex, frameFrac, weight, animMats );
}


void XAnimCalcDeltaParts( XAnimParts *parts, float *rotDelta, float *transDelta, float time ) {
	int                   numFrames = parts->numframes;
	float                 frameTime;
	float                 frameFrac;
	int                   frameIndex;
	const XAnimDeltaPart *deltaPart;
	const XAnimDeltaKeys *quat;
	const XAnimDeltaKeys *trans;
	const short         (*quatFrames)[2];

	if ( time != 1.0f && numFrames ) {
		frameTime  = (float)numFrames * time;
		frameFrac  = frameTime;
		frameIndex = (int)frameTime;
		deltaPart  = parts->deltaPart;
		if ( numFrames < 256 ) {
			const XAnimDeltaKeys *quat;
			const XAnimDeltaKeys *trans;
			int                   quatSize;
			int                   quatKey;
			float                 quatFrac;
			int                   transSize;
			int                   transKey;
			float                 transFrac;
			const short         (*quatFrames)[2];
			const float         (*transFrames)[3];

			quat = deltaPart->quat;
			if ( quat ) {
				quatSize = quat->size;
				if ( !quatSize ) {
					rotDelta[0] = ( (const short *)&quat->frames )[0];
					rotDelta[1] = ( (const short *)&quat->frames )[1];
				} else {
					if ( quatSize < numFrames ) {
						quatKey  = XAnimFindByteKey( time, quat->indices, frameIndex, quatSize );
						quatFrac = ( (float)frameFrac - quat->indices[quatKey] )
						         / ( quat->indices[quatKey + 1] - quat->indices[quatKey] );
					} else {
						quatKey  = frameIndex;
						quatFrac = (float)frameFrac - frameIndex;
					}
					quatFrames  = (const short (*)[2])quat->frames;
					rotDelta[0] = ( quatFrames[quatKey + 1][0] - quatFrames[quatKey][0] ) * quatFrac
					            + quatFrames[quatKey][0];
					rotDelta[1] = ( quatFrames[quatKey + 1][1] - quatFrames[quatKey][1] ) * quatFrac
					            + quatFrames[quatKey][1];
				}
			} else {
				rotDelta[0] = 0.0f;
				rotDelta[1] = 32767.0f;
			}

			trans = deltaPart->trans;
			if ( trans ) {
				transSize = trans->size;
				if ( !transSize ) {
					transDelta[0] = ( (const float *)trans )[0];
					transDelta[1] = ( (const float *)trans )[2];
					transDelta[2] = ( (const float *)trans )[3];
				} else {
					if ( transSize < numFrames ) {
						transKey  = XAnimFindByteKey( time, trans->indices, frameIndex, transSize );
						transFrac = ( (float)frameFrac - trans->indices[transKey] )
						          / ( trans->indices[transKey + 1] - trans->indices[transKey] );
					} else {
						transKey  = frameIndex;
						transFrac = (float)frameFrac - frameIndex;
					}
					transFrames   = (const float (*)[3])trans->frames;
					transDelta[0] = ( transFrames[transKey + 1][0] - transFrames[transKey][0] ) * transFrac
					              + transFrames[transKey][0];
					transDelta[1] = ( transFrames[transKey + 1][1] - transFrames[transKey][1] ) * transFrac
					              + transFrames[transKey][1];
					transDelta[2] = ( transFrames[transKey + 1][2] - transFrames[transKey][2] ) * transFrac
					              + transFrames[transKey][2];
				}
			} else {
				transDelta[0] = transDelta[1] = transDelta[2] = 0.0f;
			}
		} else {
			const XAnimDeltaKeys *quat;
			const XAnimDeltaKeys *trans;
			int                   quatSize;
			int                   quatKey;
			float                 quatFrac;
			int                   transSize;
			int                   transKey;
			float                 transFrac;
			const short         (*quatFrames)[2];
			const float         (*transFrames)[3];

			quat = deltaPart->quat;
			if ( quat ) {
				quatSize = quat->size;
				if ( !quatSize ) {
					rotDelta[0] = ( (const short *)&quat->frames )[0];
					rotDelta[1] = ( (const short *)&quat->frames )[1];
				} else {
					if ( quatSize < numFrames ) {
						quatKey  = XAnimFindShortKey( time, (const unsigned short *)quat->indices, frameIndex, quatSize );
						quatFrac = ( (float)frameFrac - ( (const unsigned short *)quat->indices )[quatKey] )
						         / ( ( (const unsigned short *)quat->indices )[quatKey + 1]
						           - ( (const unsigned short *)quat->indices )[quatKey] );
					} else {
						quatKey  = frameIndex;
						quatFrac = (float)frameFrac - frameIndex;
					}
					quatFrames  = (const short (*)[2])quat->frames;
					rotDelta[0] = ( quatFrames[quatKey + 1][0] - quatFrames[quatKey][0] ) * quatFrac
					            + quatFrames[quatKey][0];
					rotDelta[1] = ( quatFrames[quatKey + 1][1] - quatFrames[quatKey][1] ) * quatFrac
					            + quatFrames[quatKey][1];
				}
			} else {
				rotDelta[0] = 0.0f;
				rotDelta[1] = 32767.0f;
			}

			trans = deltaPart->trans;
			if ( trans ) {
				transSize = trans->size;
				if ( !transSize ) {
					transDelta[0] = ( (const float *)trans )[0];
					transDelta[1] = ( (const float *)trans )[2];
					transDelta[2] = ( (const float *)trans )[3];
				} else {
					if ( transSize < numFrames ) {
						transKey  = XAnimFindShortKey( time, (const unsigned short *)trans->indices, frameIndex, transSize );
						transFrac = ( (float)frameFrac - ( (const unsigned short *)trans->indices )[transKey] )
						          / ( ( (const unsigned short *)trans->indices )[transKey + 1]
						            - ( (const unsigned short *)trans->indices )[transKey] );
					} else {
						transKey  = frameIndex;
						transFrac = (float)frameFrac - frameIndex;
					}
					transFrames   = (const float (*)[3])trans->frames;
					transDelta[0] = ( transFrames[transKey + 1][0] - transFrames[transKey][0] ) * transFrac
					              + transFrames[transKey][0];
					transDelta[1] = ( transFrames[transKey + 1][1] - transFrames[transKey][1] ) * transFrac
					              + transFrames[transKey][1];
					transDelta[2] = ( transFrames[transKey + 1][2] - transFrames[transKey][2] ) * transFrac
					              + transFrames[transKey][2];
				}
			} else {
				transDelta[0] = transDelta[1] = transDelta[2] = 0.0f;
			}
		}
	} else {
		/* time 1.0, or a single-frame animation: the last key of each part */
		deltaPart = parts->deltaPart;
		quat      = deltaPart->quat;
		if ( quat ) {
			unsigned short lastKey = quat->size;

			if ( !lastKey ) {
				rotDelta[0] = ( (const short *)&quat->frames )[0];
				rotDelta[1] = ( (const short *)&quat->frames )[1];
			} else {
				quatFrames  = (const short (*)[2])quat->frames;
				rotDelta[0] = quatFrames[lastKey][0];
				rotDelta[1] = quatFrames[lastKey][1];
			}
		} else {
			rotDelta[0] = 0.0f;
			rotDelta[1] = 32767.0f;
		}

		trans = deltaPart->trans;
		if ( trans ) {
			unsigned short lastKey = trans->size;

			if ( !lastKey ) {
				transDelta[0] = ( (const float *)trans )[0];
				transDelta[1] = ( (const float *)trans )[2];
				transDelta[2] = ( (const float *)trans )[3];
			} else {
				const float *last = ( (const float (*)[3])trans->frames )[lastKey];

				transDelta[0] = last[0];
				transDelta[1] = last[1];
				transDelta[2] = last[2];
			}
		} else {
			transDelta[0] = transDelta[1] = transDelta[2] = 0.0f;
		}
	}
}

void TransformToQuatRefFrame( float *quat, float *vec ) {
	float q0sq = (float)quat[0] * quat[0];
	float q1sq = (float)quat[1] * quat[1];
	float len2 = q1sq + q0sq;

	if ( len2 != 0.0f ) {
		float s     = 2.0f / len2;
		float  sq0sq = s * q0sq;
		float sq0q1 = (float)quat[1] * quat[0] * s;
		float v0new = ( 1.0f - (float)sq0sq ) * vec[0] + sq0q1 * vec[1];

		vec[1] = vec[1] - (sq0q1 * vec[0] + sq0sq * vec[1]);
		vec[0] = v0new;
	}
}

void XAnimCalcRelDeltaParts( XAnimParts *parts, float weight, float *result, float time0, float time1 ) {
	const XAnimDeltaKeys *trans;
	float transZ;
	float scale;
	float rot0[2];
	float rot1[2];
	float trans0[3];
	float trans1[3];
	float delta[3];

	XAnimCalcDeltaParts( parts, rot0, trans0, time0 );
	XAnimCalcDeltaParts( parts, rot1, trans1, time1 );
	if ( parts->bLoop && time1 < time0
		&& (trans = parts->deltaPart->trans) != NULL ) {
		/* the animation wrapped: add the whole-cycle translation */
		unsigned short lastKey = trans->size;

		if ( !lastKey ) {
			trans1[0] = trans1[0] + trans->x;
			trans1[1] = trans1[1] + trans->y;
			transZ = (float)trans1[2] + trans->z;
		} else {
			const float *last = ((const float (*)[3])trans->frames)[lastKey];

			trans1[0] = trans1[0] + last[0];
			trans1[1] = trans1[1] + last[1];
			transZ = (float)trans1[2] + last[2];
		}
	} else {
		transZ = trans1[2];
	}
	scale = (float)weight * ( 1.0f / ( 32767.0f * 32767.0f ) );
	result[0] = (rot1[0] * rot0[1] - rot1[1] * rot0[0]) * scale + result[0];
	result[1] = (rot0[1] * rot1[1] + rot1[0] * rot0[0]) * scale + result[1];
	delta[0] = trans1[0] - trans0[0];
	delta[1] = trans1[1] - trans0[1];
	delta[2] = transZ - trans0[2];
	TransformToQuatRefFrame( rot1, delta );
	result[2] = weight + result[2];
	result[3] = delta[0] * weight + result[3];
	result[4] = delta[1] * weight + result[4];
	result[5] = delta[2] * weight + result[5];
}

void XAnimCalcAbsDeltaParts( XAnimParts *parts, float weight, float *result_acc, float time ) {
	float scale;
	float rot[2];
	float trans[3];

	XAnimCalcDeltaParts( parts, rot, trans, time );
	scale = (float)weight * ( 1.0f / 32767.0f );
	result_acc[0] = rot[0] * scale + result_acc[0];
	result_acc[1] = rot[1] * scale + result_acc[1];
	result_acc[2] = weight + result_acc[2];
	result_acc[3] = trans[0] * weight + result_acc[3];
	result_acc[4] = trans[1] * weight + result_acc[4];
	result_acc[5] = trans[2] * weight + result_acc[5];
}

void XAnimClearServerInfo( XAnimInfo *node ) {
	unsigned short handle = node->notifyName;

	if ( handle ) {
		SL_RemoveRefToString( handle );
	}
}

#ifdef SINGLEPLAYER
int XAnimFreeInfo( unsigned short infoIndex )
#else
void XAnimFreeInfo( XAnimTree *tree, unsigned short infoIndex )
#endif
{
	XAnimInfo      *node = &g_info[infoIndex];
	unsigned short  handle = node->notifyName;

	if ( handle ) {
		SL_RemoveRefToString( handle );
	}

	/* node 0 heads the free list */
	node->prev = 0;
	node->next = g_info[0].next;
	g_info[g_info[0].next].prev = infoIndex;
	g_info[0].next = infoIndex;
	--g_info_usage;
#ifdef SINGLEPLAYER
	return g_info_usage;
#else
	--tree->info_usage;
#endif
}

float XAnimGetAverageRateFrequency( unsigned int nodeIndex ) {
		XAnimEntry    *entry;
	int            childCount;
	int            i;
	unsigned short childHandle;
	XAnimInfo     *child;
	float          weight;
	float          childFreq;
	float          weightSum;
	float          freqSum;

	entry      = &g_tree->anims->entries[nodeIndex];
	childCount = entry->numAnims;
	if ( !childCount )
		return ((XAnimParts *)entry->u.parts->data)->frequency;

	weightSum = 0.0f;
	freqSum   = 0.0f;
	for ( i = 0; i < childCount; ++i ) {
		childHandle = g_tree->infoArray[entry->u.s.children + i];
		if ( childHandle ) {
			child  = &g_info[childHandle];
			weight = child->states[g_xanim_user].weight;
			if ( weight != 0.0f ) {
				childFreq = XAnimGetAverageRateFrequency( entry->u.s.children + i );
				if ( childFreq != 0.0f ) {
					weightSum += weight;
					freqSum   += childFreq * child->states[g_xanim_user].rate * weight;
				}
			}
		}
	}

	if ( weightSum != 0.0f )
		return freqSum / weightSum;
	return 0.0f;
}

bool XAnimUpdateInfoNoWeightClient( unsigned int nodeIndex ) {
	unsigned short handle;
	XAnimInfo     *node;
	int            childCount;
	XAnimEntry    *entry;
	int            i;
	unsigned char  anyChildAlive;

	handle = g_tree->infoArray[nodeIndex];
	if ( !handle )
		return 0;

	node = &g_info[handle];
	node->states[0].goalTime = 0.0f;
	node->states[0].weight = node->states[0].goalWeight;

	entry = &g_tree->anims->entries[nodeIndex];
	childCount = entry->numAnims;

	if ( !childCount ) {
		if ( node->states[0].weight == 0.0f
		  && node->states[0].goalWeight == 0.0f
		  && node->states[1].weight == 0.0f
		  && node->states[1].goalWeight == 0.0f ) {
			XAnimFreeTreeInfo( g_tree, handle );
			g_tree->infoArray[nodeIndex] = 0;
			return 0;
		}
		return 1;
	}

	anyChildAlive = 0;
	for ( i = 0; i < childCount; ++i ) {
		if ( XAnimUpdateInfoNoWeightClient( i + entry->u.s.children ) )
			anyChildAlive = 1;
	}
	if ( anyChildAlive )
		return 1;
	if ( node->states[0].weight == 0.0f
	  && node->states[0].goalWeight == 0.0f
	  && node->states[1].weight == 0.0f
	  && node->states[1].goalWeight == 0.0f ) {
		XAnimFreeTreeInfo( g_tree, handle );
		g_tree->infoArray[nodeIndex] = 0;
		return 0;
	}
	return 1;
}

int XAnimGetNextNotifyTime( XAnimEntry *entry, XAnimInfo *info, float time ) {
	XAnimParts      *parts   = (XAnimParts *)entry->u.parts->data;
	int              addr    = 0;
	float            bestFrac = 2.0f;
	XAnimNotifyInfo *n;

	for ( n = parts->notify; n->name; ++n ) {
		float frac = n->time;

		if ( !( frac < time ) && frac < bestFrac ) {
			addr     = (int)n;
			bestFrac = frac;
		}
	}
	return (addr - (int)parts->notify) >> 3;
}

float XAnimGetNotifyFracLeaf( float notifyTime ) {
	int cycles;

	if ( g_syncTime == 1.0f )
		return 1.0f;

	if ( g_syncNewTime < g_syncTime ) {
		if ( g_syncNewTime > notifyTime ) {
			cycles = ( (short)g_syncTimeCount - (short)g_syncOldTimeCount + 1 );
			return ( cycles + ( notifyTime - g_syncOldTime ) ) / g_syncDtime;
		}
		if ( g_syncTime <= notifyTime ) {
			cycles = ( (short)g_syncTimeCount - (short)g_syncOldTimeCount );
			return ( cycles + ( notifyTime - g_syncOldTime ) ) / g_syncDtime;
		}
	} else {
		if ( ( g_syncNewTime > notifyTime || g_syncNewTime == 1.0f )
			&& g_syncTime <= notifyTime ) {
			cycles = ( (short)g_syncTimeCount - (short)g_syncOldTimeCount );
			return ( cycles + ( notifyTime - g_syncOldTime ) ) / g_syncDtime;
		}
	}
	return 1.0f;
}

float XAnimGetNotifyFracServer( XAnimInfo *node, XAnimEntry *entry ) {
	short notifyIndex;
	float   frac;

	if ( !xanim_notifyEntId || !node->notifyName )
		return 1.0f;

	if ( entry->numAnims ) {
		if ( !node->notifyChild )
			return XAnimGetNotifyFracLeaf( 1.0f );
		entry = &( (XAnimTree *)g_tree )->anims->entries[ node->notifyChild ];
	}

	notifyIndex = node->notifyIndex;
	if ( notifyIndex >= 0 )
		frac = ((XAnimParts *)entry->u.parts->data)->notify[notifyIndex].time;
	else
		frac = 1.0f;
	return XAnimGetNotifyFracLeaf( frac );
}


void XAnimAddClientNotify( XAnimInfo *info, XAnimEntry *entry, unsigned short name, float timeFrac, unsigned short notify ) {
	int                  i;
	XAnimNotify_t *slot;

	for ( i = g_notifyListSize - 1; i >= 0; i-- ) {
		XAnimNotify_t *src = &g_notifyList[i];
		if ( timeFrac >= src->timeFrac )
			break;
		src[1] = *src;
	}
	slot = &g_notifyList[i + 1];

	slot->name         = SL_ConvertToString( name );
	slot->timeFrac     = timeFrac;
	slot->type = notify;

	++g_notifyListSize;
}

void XAnimSetClientTime( XAnimInfo *node, XAnimEntry *entry, unsigned short notify ) {
	XAnimParts      *parts;
	XAnimNotifyInfo *cursor;

	node->states[0].oldTime       = g_syncOldTime;
	node->states[0].oldTimeCount = g_syncOldTimeCount;
	node->states[0].time          = g_syncNewTime;
	node->states[0].timeCount    = g_syncNewTimeCount;

	if ( !notify )
		return;
	if ( g_syncDtime == 0.0f )
		return;

	g_syncTime  = g_syncOldTime;
	g_syncTimeCount = g_syncOldTimeCount;

	if ( g_syncOldTime == 1.0f ) {
		XAnimAddClientNotify( node, entry, g_end, XAnimGetNotifyFracLeaf( 1.0f ), notify );
		return;
	}

	if ( entry->numAnims ) {
		if ( g_syncNewTime < g_syncOldTime || g_syncNewTime == 1.0f )
			XAnimAddClientNotify( node, entry, g_end, XAnimGetNotifyFracLeaf( 1.0f ), notify );
		return;
	}

	parts  = (XAnimParts *)entry->u.parts->data;
	cursor = &parts->notify[(unsigned short)XAnimGetNextNotifyTime( entry, node, g_syncOldTime )];

	if ( g_syncNewTime < g_syncOldTime ) {
		/* the step wrapped past the end of the animation */
		if ( g_syncNewTime > cursor->time ) {
			do {
				XAnimAddClientNotify( node, entry, cursor->name, XAnimGetNotifyFracLeaf( cursor->time ), notify );
				++cursor;
			} while ( cursor->name && g_syncNewTime > cursor->time );
			return;
		}
		if ( g_syncOldTime > cursor->time )
			return;
		do {
			XAnimAddClientNotify( node, entry, cursor->name, XAnimGetNotifyFracLeaf( cursor->time ), notify );
			++cursor;
		} while ( cursor->name );
		for ( cursor = parts->notify; g_syncNewTime > cursor->time; cursor += 2 )
			XAnimAddClientNotify( node, entry, cursor->name, XAnimGetNotifyFracLeaf( cursor->time ), notify );
		return;
	}

	if ( g_syncNewTime == 1.0f ) {
		if ( g_syncOldTime > cursor->time )
			return;
		do {
			XAnimAddClientNotify( node, entry, cursor->name, XAnimGetNotifyFracLeaf( cursor->time ), notify );
			++cursor;
		} while ( cursor->name );
		return;
	}

	if ( g_syncNewTime <= cursor->time || g_syncOldTime > cursor->time )
		return;
	do {
		XAnimAddClientNotify( node, entry, cursor->name, XAnimGetNotifyFracLeaf( cursor->time ), notify );
		++cursor;
	} while ( cursor->name && g_syncNewTime > cursor->time );
}

void XAnimUpdateClientInfoSyncInternal( unsigned int nodeIndex, bool syncFlag ) {
	unsigned short handle;
	XAnimInfo     *node;
	XAnimEntry    *entry;
	int            childCount;
	float          newWeight;
	unsigned char  anyChildAlive;
	int            i;

	handle = g_tree->infoArray[nodeIndex];
	if ( !handle )
		return;

	node = &g_info[handle];
	if ( node->states[0].goalWeight == 0.0f )
		syncFlag = 0;

	if ( g_dtime + 0.001f > node->states[0].goalTime ) {
		node->states[0].weight            = node->states[0].goalWeight;
		node->states[0].goalTime = 0.0f;
	} else {
		newWeight = ( node->states[0].goalWeight - node->states[0].weight )
		          / node->states[0].goalTime * g_dtime
		          + node->states[0].weight;
		node->states[0].weight = newWeight;
		if ( newWeight < ( 0.001f * 0.001f ) )
			node->states[0].weight = node->states[0].goalWeight * 0.001f;
		node->states[0].goalTime -= g_dtime;
	}

	entry = &g_tree->anims->entries[nodeIndex];
	XAnimSetClientTime( node, entry, syncFlag ? node->notifyType : (unsigned short)0 );
	childCount = entry->numAnims;

	if ( !childCount ) {
		if ( node->states[0].weight == 0.0f
		  && node->states[0].goalWeight == 0.0f
		  && node->states[1].weight == 0.0f
		  && node->states[1].goalWeight == 0.0f ) {
			XAnimFreeTreeInfo( g_tree, handle );
			g_tree->infoArray[nodeIndex] = childCount;
		}
		return;
	}

	if ( node->states[0].weight == 0.0f && node->states[0].goalWeight == 0.0f ) {
		anyChildAlive = 0;
		for ( i = 0; i < childCount; ++i ) {
			if ( XAnimUpdateInfoNoWeightClient( i + entry->u.s.children ) )
				anyChildAlive = 1;
		}
		if ( !anyChildAlive
		  && node->states[1].weight == 0.0f
		  && node->states[1].goalWeight == 0.0f ) {
			XAnimFreeTreeInfo( g_tree, handle );
			g_tree->infoArray[nodeIndex] = 0;
		}
	} else {
		for ( i = 0; i < childCount; ++i )
			XAnimUpdateClientInfoSyncInternal( i + entry->u.s.children, syncFlag );
	}
}

void XAnimUpdateClientInfoInternal( unsigned int nodeIndex, float dtime, bool notify ) {
	unsigned short handle;
	XAnimInfo     *node;
	XAnimEntry    *entry;
	XAnimParts    *parts;
	int            childCount;
	float          newWeight;
	float          newTime;
	unsigned short cycle;
	unsigned char  anyChildAlive;
	int            i;

	handle = g_tree->infoArray[nodeIndex];
	if ( !handle )
		return;

	node = &g_info[handle];
	if ( node->states[0].goalWeight == 0.0f )
		notify = 0;

	if ( g_dtime + 0.001f > node->states[0].goalTime ) {
		node->states[0].weight            = node->states[0].goalWeight;
		node->states[0].goalTime = 0.0f;
	} else {
		newWeight = ( node->states[0].goalWeight - node->states[0].weight )
		          / node->states[0].goalTime * g_dtime
		          + node->states[0].weight;
		node->states[0].weight = newWeight;
		if ( newWeight < ( 0.001f * 0.001f ) )
			node->states[0].weight = node->states[0].goalWeight * 0.001f;
		node->states[0].goalTime -= g_dtime;
	}

	entry      = &g_tree->anims->entries[nodeIndex];
	childCount = entry->numAnims;

	if ( !childCount ) {
		if ( node->states[0].weight == 0.0f && node->states[0].goalWeight == 0.0f ) {
			if ( node->states[1].weight == 0.0f && node->states[1].goalWeight == 0.0f ) {
				XAnimFreeTreeInfo( g_tree, handle );
				g_tree->infoArray[nodeIndex] = childCount;
			}
			return;
		}

		parts   = (XAnimParts *)entry->u.parts->data;
		dtime   = parts->frequency * node->states[0].rate * dtime;
		newTime = dtime + node->states[0].time;
		cycle   = node->states[0].timeCount;
		if ( newTime >= 1.0f ) {
			if ( !parts->bLoop ) {
				newTime = 1.0f;
			} else {
				do {
					newTime = newTime - 1.0f;
					++cycle;
				} while ( newTime >= 1.0f );
			}
		}

		g_syncDtime     = dtime;
		g_syncOldTime    = node->states[0].time;
		g_syncOldTimeCount   = node->states[0].timeCount;
		g_syncNewTime  = newTime;
		g_syncNewTimeCount = cycle;
		XAnimSetClientTime( node, entry, notify ? node->notifyType : (unsigned short)0 );
		return;
	}

	if ( node->states[0].weight == 0.0f && node->states[0].goalWeight == 0.0f ) {
		anyChildAlive = 0;
		for ( i = 0; i < childCount; ++i ) {
			if ( XAnimUpdateInfoNoWeightClient( i + entry->u.s.children ) )
				anyChildAlive = 1;
		}
		if ( !anyChildAlive
		  && node->states[1].weight == 0.0f
		  && node->states[1].goalWeight == 0.0f ) {
			XAnimFreeTreeInfo( g_tree, handle );
			g_tree->infoArray[nodeIndex] = 0;
		}
	} else if ( entry->u.s.flags & 3 ) {
		dtime   = XAnimGetAverageRateFrequency( nodeIndex ) * node->states[0].rate * dtime;
		newTime = dtime + node->states[0].time;
		cycle   = node->states[0].timeCount;
		if ( newTime >= 1.0f ) {
			if ( entry->u.s.flags & 2 ) {
				newTime = 1.0f;
			} else {
				do {
					newTime = newTime - 1.0f;
					++cycle;
				} while ( newTime >= 1.0f );
			}
		}

		g_syncDtime     = dtime;
		g_syncOldTime    = node->states[0].time;
		g_syncOldTimeCount   = node->states[0].timeCount;
		g_syncNewTime  = newTime;
		g_syncNewTimeCount = cycle;
		XAnimSetClientTime( node, entry, notify ? node->notifyType : (unsigned short)0 );

		g_syncOldTime    = node->states[0].oldTime;
		g_syncOldTimeCount   = node->states[0].oldTimeCount;
		g_syncNewTime  = node->states[0].time;
		g_syncNewTimeCount = node->states[0].timeCount;

		for ( i = 0; i < childCount; ++i )
			XAnimUpdateClientInfoSyncInternal( i + entry->u.s.children, notify );
	} else {
		dtime = dtime * node->states[0].rate;
		for ( i = 0; i < childCount; ++i )
			XAnimUpdateClientInfoInternal( i + entry->u.s.children, dtime, notify );
	}
}

void XAnimTranfer( unsigned int nodeIndex ) {
	XAnimTree        *tree   = (XAnimTree *)g_tree;
	unsigned short    handle = tree->infoArray[nodeIndex];
	XAnimInfo        *node;
	const XAnimEntry *entry;
	int               numChildren;
	int               i;

	if ( !handle )
		return;

	node = &g_info[handle];
	node->states[0].time                     = node->states[1].oldTime;
	node->states[0].timeCount               = node->states[1].oldTimeCount;
	node->states[0].goalWeight             = node->states[1].goalWeight;
	node->states[0].rate                = node->states[1].rate;
	node->states[0].goalTime = node->states[1].goalTime;
	node->states[0].weight            = node->states[1].weight;

	entry       = &tree->anims->entries[nodeIndex];
	numChildren = entry->numAnims;
	for ( i = 0; i < numChildren; ++i )
		XAnimTranfer( entry->u.s.children + i );
}

bool XAnimUpdateOldServerTimeNoWeight( unsigned int nodeIndex ) {
	unsigned short handle;
	XAnimInfo     *node;
	int            childCount;
	XAnimEntry    *entry;
	int            i;
	unsigned char  anyChildAlive;

	handle = g_tree->infoArray[nodeIndex];
	if ( !handle )
		return 0;

	node = &g_info[handle];
	node->states[1].goalTime = 0.0f;
	node->states[1].weight = node->states[1].goalWeight;

	entry = &g_tree->anims->entries[nodeIndex];
	childCount = entry->numAnims;

	if ( !childCount ) {
		if ( node->states[1].weight == 0.0f
		  && node->states[1].goalWeight == 0.0f
		  && node->states[0].weight == 0.0f
		  && node->states[0].goalWeight == 0.0f ) {
			XAnimFreeTreeInfo( g_tree, handle );
			g_tree->infoArray[nodeIndex] = 0;
			return 0;
		}
		return 1;
	}

	anyChildAlive = 0;
	for ( i = 0; i < childCount; ++i ) {
		if ( XAnimUpdateOldServerTimeNoWeight( i + entry->u.s.children ) )
			anyChildAlive = 1;
	}
	if ( anyChildAlive )
		return 1;
	if ( node->states[1].weight == 0.0f
	  && node->states[1].goalWeight == 0.0f
	  && node->states[0].weight == 0.0f
	  && node->states[0].goalWeight == 0.0f ) {
		XAnimFreeTreeInfo( g_tree, handle );
		g_tree->infoArray[nodeIndex] = 0;
		return 0;
	}
	return 1;
}

void XAnimUpdateOldServerTime( unsigned int nodeIndex ) {
	unsigned short handle;
	XAnimInfo     *node;
	XAnimEntry    *entry;
	int            childCount;
	int            i;
	unsigned char  anyChildAlive;
	float          newWeight;

	handle = g_tree->infoArray[nodeIndex];
	if ( !handle )
		return;

	node = &g_info[handle];
	node->states[1].oldTime       = node->states[1].time;
	node->states[1].oldTimeCount = node->states[1].timeCount;

	if ( g_dtime + 0.001f > node->states[1].goalTime ) {
		node->states[1].weight            = node->states[1].goalWeight;
		node->states[1].goalTime = 0.0f;
	} else {
		newWeight = ( node->states[1].goalWeight - node->states[1].weight )
		          / node->states[1].goalTime * g_dtime
		          + node->states[1].weight;
		node->states[1].weight = newWeight;
		if ( newWeight < ( 0.001f * 0.001f ) )
			node->states[1].weight = node->states[1].goalWeight * 0.001f;
		node->states[1].goalTime -= g_dtime;
	}

	entry      = &g_tree->anims->entries[nodeIndex];
	childCount = entry->numAnims;

	if ( !childCount ) {
		if ( node->states[1].weight == 0.0f
		  && node->states[1].goalWeight == 0.0f
		  && node->states[0].weight == 0.0f
		  && node->states[0].goalWeight == 0.0f ) {
			XAnimFreeTreeInfo( g_tree, handle );
			g_tree->infoArray[nodeIndex] = 0;
		}
		return;
	}

	if ( node->states[1].weight == 0.0f && node->states[1].goalWeight == 0.0f ) {
		anyChildAlive = 0;
		for ( i = 0; i < childCount; ++i ) {
			if ( XAnimUpdateOldServerTimeNoWeight( i + entry->u.s.children ) )
				anyChildAlive = 1;
		}
		if ( !anyChildAlive
		  && node->states[0].weight == 0.0f
		  && node->states[0].goalWeight == 0.0f ) {
			XAnimFreeTreeInfo( g_tree, handle );
			g_tree->infoArray[nodeIndex] = 0;
		}
	} else {
		for ( i = 0; i < childCount; ++i )
			XAnimUpdateOldServerTime( i + entry->u.s.children );
	}
}

void XAnimClearServerNotify( XAnimInfo *node ) {
	unsigned short handle = node->notifyName;

	if ( handle ) {
		SL_RemoveRefToString( handle );
		node->notifyName = 0;
	}
	node->notifyIndex = -1;
}

void NotifyServerNotetrack( unsigned short notifyName, unsigned short entId,
                         unsigned short notifyId ) {
	Scr_AddConstString( notifyName );
	Scr_NotifyId( entId, notifyId, 1 );
}

float XAnimGetServerNotifyFracSyncTotal( XAnimInfo *node, XAnimEntry *entry ) {
	float          frac;
	int            childCount;
	int            i;
	unsigned short childHandle;
	XAnimInfo     *childNode;
	float          childFrac;

	frac = XAnimGetNotifyFracServer( node, entry );
	childCount = entry->numAnims;
	for ( i = 0; i < childCount; ++i ) {
		childHandle = g_tree->infoArray[entry->u.s.children + i];
		if ( childHandle ) {
			childNode = &g_info[childHandle];
			if ( childNode->states[1].weight != 0.0f
			  && childNode->states[1].goalWeight != 0.0f ) {
				childFrac = XAnimGetServerNotifyFracSyncTotal( childNode, &g_tree->anims->entries[entry->u.s.children + i] );
				if ( childFrac < frac )
					frac = childFrac;
			}
		}
	}
	return frac;
}

float XAnimFindServerNoteTrack( unsigned int nodeIndex, float dtime ) {
	unsigned short handle;
	XAnimInfo     *node;
	XAnimState    *state;
	XAnimEntry    *entry;
	int            childCount;
	float          newTime;
	unsigned short cycle;
	unsigned short newCycle;
	unsigned short baseCycle;

	handle = g_tree->infoArray[nodeIndex];
	if ( !handle )
		return 1.0f;
	node  = &g_info[handle];
	state = &node->states[1];

	if ( state->weight == 0.0f || state->goalWeight == 0.0f )
		return 1.0f;

	entry      = &g_tree->anims->entries[nodeIndex];
	childCount = entry->numAnims;

	if ( !childCount ) {
		XAnimParts *parts = (XAnimParts *)entry->u.parts->data;

		dtime = parts->frequency * state->rate * dtime;
		if ( dtime == 0.0f )
			return 1.0f;

		newTime  = dtime + state->oldTime;
		cycle    = state->oldTimeCount;
		newCycle = cycle;
		if ( !parts->bLoop ) {
			if ( newTime >= 1.0f )
				newTime = 1.0f;
		} else {
			for ( ; newTime >= 1.0f; ++newCycle )
				newTime = newTime - 1.0f;
		}

		baseCycle = state->timeCount;
		if ( (float)( (short)newCycle - (short)baseCycle ) < state->time - newTime )
			return 1.0f;

		g_syncDtime    = dtime;
		g_syncOldTime   = state->oldTime;
		g_syncOldTimeCount  = cycle;
		g_syncNewTime = newTime;
		g_syncTime  = state->time;
		g_syncTimeCount = baseCycle;
		return XAnimGetNotifyFracServer( node, entry );
	}

	if ( entry->u.s.flags & 3 ) {
		dtime = XAnimGetAverageRateFrequency( nodeIndex ) * state->rate * dtime;
		if ( dtime == 0.0f )
			return 1.0f;

		newTime  = dtime + state->oldTime;
		cycle    = state->oldTimeCount;
		newCycle = cycle;
		if ( entry->u.s.flags & 2 ) {
			if ( newTime >= 1.0f )
				newTime = 1.0f;
		} else {
			for ( ; newTime >= 1.0f; ++newCycle )
				newTime = newTime - 1.0f;
		}

		baseCycle = state->timeCount;
		if ( (float)( (short)newCycle - (short)baseCycle ) < state->time - newTime )
			return 1.0f;

		g_syncDtime    = dtime;
		g_syncOldTime   = state->oldTime;
		g_syncOldTimeCount  = cycle;
		g_syncNewTime = newTime;
		g_syncTime  = state->time;
		g_syncTimeCount = baseCycle;
		return XAnimGetServerNotifyFracSyncTotal( node, entry );
	} else {
		float minFrac;
		float childFrac;
		int   i;

		dtime = dtime * state->rate;
		if ( dtime == 0.0f )
			return 1.0f;

		minFrac = 1.0f;
		for ( i = 0; i < childCount; ++i ) {
			childFrac = XAnimFindServerNoteTrack( i + entry->u.s.children, dtime );
			if ( childFrac < minFrac )
				minFrac = childFrac;
		}
		return minFrac;
	}
}

void XAnimProcessServerNotify( XAnimInfo *node, XAnimEntry *entry ) {
	XAnimParts      *parts;
	XAnimNotifyInfo *cursor;

	if ( !xanim_notifyEntId || !node->notifyName )
		return;

	if ( g_syncOldTime == 1.0f ) {
		Scr_AddConstString( g_end );
		Scr_NotifyId( xanim_notifyEntId, node->notifyName, 1 );
		return;
	}

	if ( entry->numAnims ) {
		if ( !node->notifyChild ) {
			if ( g_syncNewTime < g_syncOldTime || g_syncNewTime == 1.0f ) {
				Scr_AddConstString( g_end );
				Scr_NotifyId( xanim_notifyEntId, node->notifyName, 1 );
			}
			return;
		}
		entry = &g_tree->anims->entries[node->notifyChild];
	}

	parts  = (XAnimParts *)entry->u.parts->data;
	cursor = &parts->notify[node->notifyIndex];

	if ( g_syncNewTime < g_syncOldTime ) {
		/* the step wrapped past the end of the animation */
		if ( g_syncNewTime > cursor->time ) {
			do {
				NotifyServerNotetrack( cursor->name, xanim_notifyEntId, node->notifyName );
				++cursor;
			} while ( cursor->name && g_syncNewTime > cursor->time );
			node->notifyIndex = XAnimGetNextNotifyTime( entry, node, g_syncNewTime );
			return;
		} else {
			if ( g_syncOldTime > cursor->time )
				return;
			do {
				NotifyServerNotetrack( cursor->name, xanim_notifyEntId, node->notifyName );
				++cursor;
			} while ( cursor->name );
			for ( cursor = parts->notify; g_syncNewTime > cursor->time; ++cursor )
				NotifyServerNotetrack( cursor->name, xanim_notifyEntId, node->notifyName );
			node->notifyIndex = XAnimGetNextNotifyTime( entry, node, g_syncNewTime );
			return;
		}
	} else {
		if ( g_syncNewTime == 1.0f ) {
			if ( g_syncOldTime > cursor->time )
				return;
			do {
				NotifyServerNotetrack( cursor->name, xanim_notifyEntId, node->notifyName );
				++cursor;
			} while ( cursor->name );
			return;
		}
		if ( g_syncNewTime <= cursor->time || g_syncOldTime > cursor->time )
			return;
		do {
			NotifyServerNotetrack( cursor->name, xanim_notifyEntId, node->notifyName );
			++cursor;
		} while ( cursor->name && g_syncNewTime > cursor->time );
		node->notifyIndex = XAnimGetNextNotifyTime( entry, node, g_syncNewTime );
	}
}

void XAnimProcessServerNotify_r( XAnimInfo *node, XAnimEntry *entry ) {
	int            i;
	int            childIndex;
	unsigned short childHandle;
	XAnimInfo     *childNode;

	XAnimProcessServerNotify( node, entry );

	for ( i = 0; i < entry->numAnims; ++i ) {
		childIndex  = entry->u.s.children + i;
		childHandle = g_tree->infoArray[childIndex];
		if ( childHandle ) {
			childNode = &g_info[childHandle];
			if ( childNode->states[1].weight != 0.0f
			  && childNode->states[1].goalWeight != 0.0f ) {
				XAnimProcessServerNotify_r( childNode,
					&g_tree->anims->entries[childIndex] );
			}
		}
	}
}

void XAnimUpdateServerInfoSyncInternal( unsigned int nodeIndex ) {
	XAnimTree      *tree = (XAnimTree *)g_tree;
	unsigned short  handle = tree->infoArray[nodeIndex];
	XAnimState     *state;
	XAnimEntry     *entry;
	int             child;

	if ( !handle ) {
		return;
	}

	state             = &g_info[handle].states[1];
	state->time       = g_syncNewTime;
	state->timeCount = g_syncNewTimeCount;

	entry = &tree->anims->entries[nodeIndex];
	for ( child = 0; child < (int)entry->numAnims; ++child ) {
		XAnimUpdateServerInfoSyncInternal( entry->u.s.children + child );
	}
}

void XAnimUpdateServerInfoInternal( unsigned int nodeIndex, float dtime, bool notify ) {
	unsigned short handle;
	XAnimInfo     *node;
	XAnimState    *state;
	XAnimEntry    *entry;
	XAnimParts    *parts;
	int            childCount;
	float          newTime;
	short          cycle;
	short          baseCycle;
	int            i;

	handle = g_tree->infoArray[nodeIndex];
	if ( !handle )
		return;

	node  = &g_info[handle];
	state = &node->states[1];
	if ( state->weight == 0.0f )
		return;
	if ( state->goalWeight == 0.0f )
		notify = 0;

	entry      = &g_tree->anims->entries[nodeIndex];
	childCount = entry->numAnims;

	if ( !childCount ) {
		parts   = (XAnimParts *)entry->u.parts->data;
		newTime = parts->frequency * state->rate * dtime + state->oldTime;
		cycle   = state->oldTimeCount;
		if ( !parts->bLoop ) {
			if ( newTime >= 1.0f )
				newTime = 1.0f;
			else if ( newTime <= 0.0f )
				return;
		} else {
			while ( newTime < 0.0f ) {
				newTime = newTime + 1.0f;
				--cycle;
			}
			while ( newTime >= 1.0f ) {
				newTime = newTime - 1.0f;
				++cycle;
			}
		}

		baseCycle = state->timeCount;
		if ( (float)( cycle - baseCycle ) < state->time - newTime )
			return;
		if ( notify ) {
			g_syncNewTime = newTime;
			g_syncOldTime   = state->time;
			g_syncOldTimeCount  = baseCycle;
			XAnimProcessServerNotify( node, entry );
		}
		state->timeCount = cycle;
		state->time       = newTime;
		return;
	}

	if ( entry->u.s.flags & 3 ) {
		newTime = XAnimGetAverageRateFrequency( nodeIndex ) * state->rate * dtime
				+ state->oldTime;
		cycle   = state->oldTimeCount;
		if ( entry->u.s.flags & 2 ) {
			if ( newTime >= 1.0f )
				newTime = 1.0f;
			else if ( newTime <= 0.0f )
				return;
		} else {
			while ( newTime < 0.0f ) {
				newTime = newTime + 1.0f;
				--cycle;
			}
			while ( newTime >= 1.0f ) {
				newTime = newTime - 1.0f;
				++cycle;
			}
		}

		baseCycle = state->timeCount;
		if ( (float)( cycle - baseCycle ) < state->time - newTime )
			return;
		g_syncNewTime = newTime;
		if ( notify ) {
			g_syncOldTime  = state->time;
			g_syncOldTimeCount = baseCycle;
			XAnimProcessServerNotify_r( node, entry );
		}
		g_syncNewTimeCount = cycle;
		XAnimUpdateServerInfoSyncInternal( nodeIndex );
		return;
	}

	dtime = dtime * state->rate;
	for ( i = 0; i < childCount; ++i )
		XAnimUpdateServerInfoInternal( i + entry->u.s.children, dtime, notify );
}

#define XANIM_EVAL_SKIP(i)  ( ( ((const char *)g_ignorePartBits)[(i) >> 3] \
                                & ( 1 << ( (i) & 7 ) ) ) != 0 )

void XAnimCalc( unsigned int nodeIndex, float weight, DObjAnimMat *part,
                         bool clear, bool normalize ) {
	XAnim          *source = g_tree->anims;
	XAnimEntry     *entry;
	DObjAnimMat    *blendParts;
	int             childCount;
	int             firstChild;
	int             secondChild;
	float           firstWeight;
	float           secondWeight;
	unsigned short  handle;
	int             i;

	entry      = &source->entries[nodeIndex];
	childCount = entry->numAnims;

	if ( !childCount ) {
		if ( clear )
			XAnimClearData( part );

		{
			unsigned char *remapGeneration = g_obj->animToModel
			                               + 2 * g_tree->anims->size;

			if ( !((unsigned short *)g_obj->animToModel)[nodeIndex] ) {
				remapGeneration[nodeIndex + 1] = remapGeneration[0];
				((unsigned short *)g_obj->animToModel)[nodeIndex] =
					(unsigned short)XAnimSetModel( entry, g_models, g_numModels );
			} else if ( remapGeneration[nodeIndex + 1] != remapGeneration[0] ) {
				remapGeneration[nodeIndex + 1] = remapGeneration[0];
				SL_RemoveRefToStringOfLen(
					((unsigned short *)g_obj->animToModel)[nodeIndex],
					(int)((XAnimParts *)entry->u.parts->data)->names->count
						+ XANIM_REMAP_PREFIX );
				((unsigned short *)g_obj->animToModel)[nodeIndex] =
					(unsigned short)XAnimSetModel( entry, g_models, g_numModels );
			}
		}

		XAnimCalcData( entry->u.parts,
		               (XAnimToXModel *)SL_ConvertToString(
		                   ((unsigned short *)g_obj->animToModel)[nodeIndex] ),
		               weight,
		               part,
		               XANIM_LANE( g_tree->infoArray[nodeIndex] ).time );
		return;
	}

	for ( firstChild = 0; firstChild < childCount; ++firstChild ) {
		handle = g_tree->infoArray[firstChild + entry->u.s.children];
		if ( handle && ( firstWeight = XANIM_LANE( handle ).weight ) != 0.0f )
			goto foundFirst;
	}
	if ( clear )
		XAnimClearData( part );
	return;

foundFirst:
	for ( secondChild = firstChild + 1; secondChild < childCount; ++secondChild ) {
		handle = g_tree->infoArray[secondChild + entry->u.s.children];
		if ( handle && ( secondWeight = XANIM_LANE( handle ).weight ) != 0.0f )
			goto blend;
	}

	/* exactly one active child */
	XAnimCalc( firstChild + entry->u.s.children, weight, part, clear, normalize );
	return;

blend:
	if ( clear )
		blendParts = part;
	else
		blendParts = (DObjAnimMat *)_alloca( g_len );

	XAnimCalc( firstChild + entry->u.s.children, firstWeight, blendParts, 1, 1 );
	XAnimCalc( secondChild + entry->u.s.children, secondWeight, blendParts, 0, 1 );

	for ( ++secondChild; secondChild < childCount; ++secondChild ) {
		handle = g_tree->infoArray[secondChild + entry->u.s.children];
		if ( handle && ( secondWeight = XANIM_LANE( handle ).weight ) != 0.0f )
			XAnimCalc( secondChild + entry->u.s.children, secondWeight, blendParts, 0, 1 );
	}

	if ( !normalize ) {
		for ( i = 0; i < g_size; ++i, ++part ) {
			if ( !XANIM_EVAL_SKIP( i ) && part->weight != 0.0f ) {
				float scale = 1.0f / part->weight;

				part->quat[0]  = (float)( scale * part->quat[0] );
				part->quat[1]  = (float)( scale * part->quat[1] );
				part->quat[2]  = (float)( scale * part->quat[2] );
				part->quat[3]  = (float)( scale * part->quat[3] );
				part->trans[0] = (float)( scale * part->trans[0] );
				part->trans[1] = (float)( scale * part->trans[1] );
				part->trans[2] = (float)( scale * part->trans[2] );
			}
		}
	} else if ( clear ) {
		for ( i = 0; i < g_size; ++i, ++part ) {
			float lengthSq;

			if ( XANIM_EVAL_SKIP( i ) ) {
				continue;
			}

			{
				float w = part->quat[3], z = part->quat[2], y = part->quat[1], x = part->quat[0];

				lengthSq = w * w;
				lengthSq += y * y;
				lengthSq += x * x;
				lengthSq += z * z;
			}
			if ( lengthSq != 0.0f ) {
				float scale = weight / (float)sqrt( lengthSq );

				part->quat[0] = (float)( scale * part->quat[0] );
				part->quat[1] = (float)( scale * part->quat[1] );
				part->quat[2] = (float)( scale * part->quat[2] );
				part->quat[3] = (float)( scale * part->quat[3] );
			}

			if ( part->weight != 0.0f ) {
				float scale = weight / part->weight;

				part->weight   = weight;
				part->trans[0] = (float)( scale * part->trans[0] );
				part->trans[1] = (float)( scale * part->trans[1] );
				part->trans[2] = (float)( scale * part->trans[2] );
			}
		}
	} else {
		for ( i = 0; i < g_size; ++i, ++part, ++blendParts ) {
			float lengthSq;

			if ( XANIM_EVAL_SKIP( i ) ) {
				continue;
			}

			lengthSq = blendParts->quat[3] * blendParts->quat[3]
			         + blendParts->quat[1] * blendParts->quat[1]
			         + blendParts->quat[0] * blendParts->quat[0]
			         + blendParts->quat[2] * blendParts->quat[2];
			if ( lengthSq != 0.0f ) {
				float scale = weight / (float)sqrt( lengthSq );

				part->quat[0] = (float)( scale * blendParts->quat[0] + part->quat[0] );
				part->quat[1] = (float)( scale * blendParts->quat[1] + part->quat[1] );
				part->quat[2] = (float)( scale * blendParts->quat[2] + part->quat[2] );
				part->quat[3] = (float)( scale * blendParts->quat[3] + part->quat[3] );
			}

			if ( blendParts->weight != 0.0f ) {
				float scale = weight / blendParts->weight;

				part->weight  += weight;
				part->trans[0] = (float)( scale * blendParts->trans[0] + part->trans[0] );
				part->trans[1] = (float)( scale * blendParts->trans[1] + part->trans[1] );
				part->trans[2] = (float)( scale * blendParts->trans[2] + part->trans[2] );
			}
		}
	}
}


void XAnimDisplay( XAnimTree *tree, unsigned int nodeIndex, int depth ) {
	unsigned short  handle;
	XAnimEntry     *entry;
	XAnimInfo      *info;
	XAnimState     *state;
	int             childCount;
	int             i;

	handle = tree->infoArray[nodeIndex];
	if ( handle == 0 ) {
		return;
	}

	entry      = &tree->anims->entries[nodeIndex];
	childCount = entry->numAnims;
	info       = &g_info[handle];
	state      = &info->states[g_xanim_user];

	if ( state->weight == 0.0f ) {
		return;
	}

	for ( i = depth; i > 0; --i ) {
		Com_Printf( " " );
	}

	if ( childCount == 0 ) {
		const fileData_t *fileData = entry->u.parts;
		XAnimParts *parts    = (XAnimParts *)fileData->data;
		float       elapsed  = state->time - state->oldTime;
		float       realTimeDelta;

		if ( elapsed < 0.0f ) {
			elapsed += 1.0f;
		}
		if ( parts->frequency != 0.0f )
			realTimeDelta = elapsed / parts->frequency;
		else
			realTimeDelta = 0.0f;

		if ( g_xanim_user && info->notifyName != 0 ) {
			float frac;

			if ( info->notifyIndex >= 0 ) {
				frac = parts->notify[info->notifyIndex].time;
			} else {
				frac = 1.0f;
			}
			Com_Printf(
				"(name) %s: (weight) %f -> %f, (time) %f -> %f, "
				"(realtimedelta) %f, '%s' (%f)\n",
				fileData->name,
				state->weight, state->goalWeight,
				state->oldTime, state->time, realTimeDelta,
				SL_ConvertToString( info->notifyName ), frac );
		} else {
			Com_Printf(
				"(name) %s: (weight) %f -> %f, (time) %f -> %f, "
				"(realtimedelta) %f\n",
				fileData->name,
				state->weight, state->goalWeight,
				state->oldTime, state->time, realTimeDelta );
		}
	} else {
		if ( g_xanim_user && info->notifyName != 0 ) {
			if ( XAnimHasTime( tree->anims, nodeIndex ) ) {
				if ( !info->notifyChild ) {
					Com_Printf(
						"(index) %d: (weight) %f -> %f, (time) %f -> %f, '%s'\n",
						nodeIndex, state->weight, state->goalWeight,
						state->oldTime, state->time,
						SL_ConvertToString( info->notifyName ) );
				} else {
					float frac;

					if ( info->notifyIndex >= 0 ) {
						XAnimParts *parts = (XAnimParts *)tree->anims->entries[info->notifyChild].u.parts->data;

						frac = parts->notify[info->notifyIndex].time;
					} else {
						frac = 1.0f;
					}
					Com_Printf(
						"(index) %d: (weight) %f -> %f, (time) %f -> %f, '%s', (%f)\n",
						nodeIndex, state->weight, state->goalWeight,
						state->oldTime, state->time,
						SL_ConvertToString( info->notifyName ), frac );
				}
			} else {
				Com_Printf( "(index) %d: (weight) %f -> %f, '%s'\n",
				            nodeIndex, state->weight, state->goalWeight,
				            SL_ConvertToString( info->notifyName ) );
			}
		} else if ( XAnimHasTime( tree->anims, nodeIndex ) ) {
			Com_Printf( "(index) %d: (weight) %f -> %f, (time) %f -> %f\n",
			            nodeIndex, state->weight, state->goalWeight,
			            state->oldTime, state->time );
		} else {
			Com_Printf( "(index) %d: (weight) %f -> %f\n",
			            nodeIndex, state->weight, state->goalWeight );
		}

		for ( i = 0; i < childCount; ++i ) {
			XAnimDisplay( tree, entry->u.s.children + i, depth + 1 );
		}
	}
}

void XAnimCalcDeltaTree( XAnimTree *tree, unsigned int nodeIndex, float weight,
                         float *delta, bool isFirst, bool isChild ) {
	XAnimEntry *entry      = &tree->anims->entries[nodeIndex];
	int         childCount = entry->numAnims;
	int         first;
	int         second;
	float       firstWeight;
	float       secondWeight;
	float      *out;
	float       lengthSq;
	float       scale;
	float       scratch[6];

	if ( childCount == 0 ) {
		XAnimParts     *parts;
		XAnimState     *state;
		unsigned short  handle;

		if ( isFirst ) {
			delta[0] = 0.0f;
			delta[1] = 0.0f;
			delta[2] = 0.0f;
			delta[3] = 0.0f;
			delta[4] = 0.0f;
			delta[5] = 0.0f;
		}

		parts = (XAnimParts *)entry->u.parts->data;
		if ( !parts->bDelta ) {
			return;
		}

		handle = tree->infoArray[nodeIndex];
		if ( handle == 0 ) {
			return;
		}
		state = &XANIM_LANE( handle );

		if ( g_bAbs ) {
			XAnimCalcAbsDeltaParts( parts, weight, delta, state->time );
		} else {
			XAnimCalcRelDeltaParts( parts, weight, delta, state->oldTime, state->time );
		}
		return;
	}

	for ( first = 0; first < childCount; ++first ) {
		unsigned short handle;

		handle = tree->infoArray[entry->u.s.children + first];
		if ( handle ) {
			XAnimState *state = &XANIM_LANE( handle );

			firstWeight = !g_bUseGoalWeight ? state->weight : state->goalWeight;
			if ( firstWeight != 0.0f ) {
				goto foundFirst;
			}
		}
	}
	if ( isFirst ) {
		delta[0] = 0.0f;
		delta[1] = 0.0f;
		delta[2] = 0.0f;
		delta[3] = 0.0f;
		delta[4] = 0.0f;
		delta[5] = 0.0f;
	}
	return;

foundFirst:

	for ( second = first + 1; second < childCount; ++second ) {
		unsigned short handle;

		handle = tree->infoArray[entry->u.s.children + second];
		if ( handle ) {
			XAnimState *state = &XANIM_LANE( handle );

			secondWeight = !g_bUseGoalWeight ? state->weight : state->goalWeight;
			if ( secondWeight != 0.0f ) {
				goto foundSecond;
			}
		}
	}
	XAnimCalcDeltaTree( tree, entry->u.s.children + first, weight, delta, isFirst, isChild );
	return;

foundSecond:

	out = isFirst ? delta : scratch;

	XAnimCalcDeltaTree( tree, entry->u.s.children + first,  firstWeight,  out, 1, 1 );
	XAnimCalcDeltaTree( tree, entry->u.s.children + second, secondWeight, out, 0, 1 );

	for ( ++second; second < childCount; ++second ) {
		unsigned short handle;

		handle = tree->infoArray[entry->u.s.children + second];

		if ( handle ) {
			XAnimState *state = &XANIM_LANE( handle );

			secondWeight = !g_bUseGoalWeight ? state->weight : state->goalWeight;
			if ( secondWeight != 0.0f ) {
				XAnimCalcDeltaTree( tree, entry->u.s.children + second, secondWeight, out, 0, 1 );
			}
		}
	}

	if ( !isChild ) {
		if ( delta[2] == 0.0f ) {
			return;
		}
		scale    = 1.0f / delta[2];
		delta[3] = (float)( scale * delta[3] );
		delta[4] = (float)( scale * delta[4] );
		delta[5] = (float)( scale * delta[5] );
		return;
	}

	if ( isFirst ) {
		lengthSq = (double)delta[0] * delta[0] + (double)delta[1] * delta[1];
		if ( lengthSq != 0.0f ) {
			scale = weight / (float)sqrt( lengthSq );

			delta[0] = (float)( scale * delta[0] );
			delta[1] = (float)( scale * delta[1] );
		}

		if ( delta[2] == 0.0f ) {
			return;
		}
		scale    = (double)weight / delta[2];
		delta[2] = weight;
		delta[3] = (float)( scale * delta[3] );
		delta[4] = (float)( scale * delta[4] );
		delta[5] = (float)( scale * delta[5] );
		return;
	}

	lengthSq = (double)out[0] * out[0] + (double)out[1] * out[1];
	if ( lengthSq != 0.0f ) {
		scale = weight / (float)sqrt( lengthSq );

		delta[0] = (float)( scale * out[0] + delta[0] );
		delta[1] = (float)( scale * out[1] + delta[1] );
	}

	if ( out[2] == 0.0f ) {
		return;
	}
	scale     = (double)weight / out[2];
	delta[2] += weight;
	delta[3]  = (float)( scale * out[3] + delta[3] );
	delta[4]  = (float)( scale * out[4] + delta[4] );
	delta[5]  = (float)( scale * out[5] + delta[5] );
}

#ifdef SINGLEPLAYER
float XAnimGetLength( const XAnim *sourceTree, int nodeIndex )
#else
double XAnimGetLength( const XAnim *sourceTree, int nodeIndex )
#endif
{
	const fileData_t *leafAsset = sourceTree->entries[nodeIndex].u.parts;
	XAnimParts *parts     = (XAnimParts *)leafAsset->data;

#ifdef SINGLEPLAYER
	return (float)parts->numframes / parts->framerate;
#else
	return (double)parts->numframes / parts->framerate;
#endif
}

float XAnimGetTime( XAnimTree *tree, int nodeIndex ) {
	unsigned short handle = tree->infoArray[nodeIndex];

	return handle ? XANIM_LANE( handle ).time : 0.0f;
}

float XAnimGetWeight( XAnimTree *tree, int nodeIndex ) {
	unsigned short handle = tree->infoArray[nodeIndex];

	return handle ? XANIM_LANE( handle ).weight : 0.0f;
}

int XAnimHasFinished( XAnimTree *tree, int nodeIndex ) {
	unsigned short handle = tree->infoArray[nodeIndex];
	XAnimState    *lane;

	if ( !handle ) {
		return 1;
	}
	lane = &XANIM_LANE( handle );

	return lane->time < lane->oldTime
	  || lane->time == 1.0f
	  || (short)lane->timeCount > (short)lane->oldTimeCount;
}

int XAnimGetNumChildren( const XAnim *sourceTree, int nodeIndex ) {
	return sourceTree->entries[nodeIndex].numAnims;
}

int XAnimGetChildAt( const XAnim *sourceTree, int nodeIndex, int childIndex ) {
	return childIndex + sourceTree->entries[nodeIndex].u.s.children;
}

const char *XAnimGetAnimName( const XAnim *sourceTree, int nodeIndex ) {
	const XAnimEntry *entry = &sourceTree->entries[nodeIndex];

	if ( entry->numAnims )
		return "<non-leaf anim>";
	return entry->u.parts->name;
}

const char *XAnimGetAnimTreeDebugName( const XAnim *sourceTree ) {
	return sourceTree->debugName;
}

int XAnimGetAnimTreeSize( const XAnim *sourceTree ) {
	return sourceTree->size;
}

void DObjTransfer( DObj *dobj ) {
	XAnimTree *tree = dobj->tree;

	if ( tree ) {
		g_tree = tree;
		XAnimTranfer( 0 );
	}
}

void DObjInitServerTime( DObj *dobj, float serverTime ) {
	XAnimTree *tree = dobj->tree;

	if ( tree ) {
		g_dtime = serverTime;
		g_tree = tree;
		XAnimUpdateOldServerTime( 0 );
	}
}

void DObjUpdateClientInfo( DObj *dobj, float dtime ) {
	XAnimTree *tree;

	g_notifyListSize = 0;
	tree = dobj->tree;
	if ( tree ) {
		xanim_notifyEntId = dobj->entnum;
		g_tree = tree;
		g_dtime = dtime;
		XAnimUpdateClientInfoInternal( 0, dtime, 1 );
	}
}

int DObjUpdateServerInfo( DObj *dobj, float serverTime, int stopOnNotetrack ) {
	XAnimTree *tree;
	float frac;
	float clamped;

	tree = dobj->tree;
	if ( !tree )
		return 0;
	xanim_notifyEntId = dobj->entnum;
	g_tree = tree;

	if ( !stopOnNotetrack ) {
		XAnimUpdateServerInfoInternal( 0, serverTime, 0 );
		return 0;
	}

	frac = XAnimFindServerNoteTrack( 0, serverTime );
	if ( frac != 1.0f ) {
		clamped = frac * serverTime + 0.001f;
		if ( clamped <= serverTime ) {
			XAnimUpdateServerInfoInternal( 0, clamped, 1 );
			return 1;
		}
	}
	XAnimUpdateServerInfoInternal( 0, serverTime, 1 );
	return 0;
}

int DObjGetClientNotifyList( XAnimNotify_t **out ) {
	*out = g_notifyList;
	return g_notifyListSize;
}

void DObjCalcAnim( DObj *dobj, unsigned int *requestBits ) {
	DSkel *storage = dobj->skel;
	unsigned char allSkipped;
	int k;

	allSkipped = 1;
	for ( k = 0; k < 4; ++k ) {
		g_animPartBits[k] = ~requestBits[k] | storage->animPartBits[k];
		if ( ~g_animPartBits[k] )
			allSkipped = 0;
	}

	if ( !allSkipped ) {
		int bone;
		int i;
		DObjAnimMat *out;

				storage->animPartBits[0] |= requestBits[0];
		g_ignorePartBits[0] = g_animPartBits[0];
		storage->animPartBits[1] |= requestBits[1];
		g_ignorePartBits[1] = g_animPartBits[1];
		storage->animPartBits[2] |= requestBits[2];
		g_ignorePartBits[2] = g_animPartBits[2];
		storage->animPartBits[3] |= requestBits[3];
		g_ignorePartBits[3] = g_animPartBits[3];

		g_obj = dobj;
		g_tree = dobj->tree;
		g_numModels = dobj->numModels;
		g_models = dobj->models;
		g_size = dobj->numBones;

		out = (DObjAnimMat *)&storage->mat[dobj->numBones];

		if ( dobj->tree ) {
			g_len = 32 * dobj->numBones;
			((byte *)&g_ignorePartBits[3])[3] = ((byte *)&g_animPartBits[3])[3] | 0x80;
			XAnimCalc( 0, 1.0f, out, 1, 0 );
		}

		bone = 0;
		for ( i = 0; i < g_numModels; ++i ) {
			const XModelPartsData *partsData = g_models[i]->info->parts->data;
			const short *basePose;
			int   j;

			for ( j = partsData->numRootBones; j; --j ) {
				if ( ( (1 << (bone & 7)) & ((char *)g_animPartBits)[bone >> 3] ) == 0 ) {
					out->quat[0]  = 0.0f;
					out->quat[1]  = 0.0f;
					out->quat[2]  = 0.0f;
					out->quat[3]  = 1.0f;
					out->trans[2] = 0.0f;
					out->trans[1] = 0.0f;
					out->trans[0] = 0.0f;
				}
				++out;
				++bone;
			}

			basePose = (const short *)partsData->quats;
			for ( j = partsData->hierarchy->names->count - partsData->numRootBones; j; --j ) {
				if ( ( (1 << (bone & 7)) & ((char *)g_animPartBits)[bone >> 3] ) == 0 ) {
					out->quat[0]  = (float)basePose[0] * ( 1.0f / 32767.0f );
					out->quat[1]  = (float)basePose[1] * ( 1.0f / 32767.0f );
					out->quat[2]  = (float)basePose[2] * ( 1.0f / 32767.0f );
					out->quat[3]  = (float)basePose[3] * ( 1.0f / 32767.0f );
					out->trans[2] = 0.0f;
					out->trans[1] = 0.0f;
					out->trans[0] = 0.0f;
				}
				++out;
				++bone;
				basePose += 4;
			}
		}
		return;
	}
	return;
}

void DObjDisplayAnim( DObj *dobj ) {
	XAnimTree *tree = dobj->tree;

	if ( !tree ) {
		Com_Printf( "NO TREE\n" );
		return;
	}
	XAnimDisplay( tree, 0, 0 );
	Com_Printf( "\n" );
}

/*
 * delta[6] as filled by XAnimCalcDeltaTree / XAnimCalc*DeltaParts:
 *   delta[0..1]  2D facing delta (cos, sin); reset to (0,1) when degenerate
 *   delta[2]     unused
 *   delta[3..5]  translation delta
 */

void XAnimCalcDelta( XAnimTree *tree, int node, float *dirDelta,
                                 float *posDelta, int deltaRootNode ) {
	float delta[6];

	g_bUseGoalWeight = deltaRootNode;
	g_bAbs = 0;
	XAnimCalcDeltaTree( tree, node, 1.0f, delta, 1, 0 );
	if ( delta[0] == 0.0f
		|| delta[1] == 0.0f ) {
		dirDelta[0] = 0.0f;
		dirDelta[1] = 1.0f;
	} else {
		dirDelta[0] = delta[0];
		dirDelta[1] = delta[1];
	}
	posDelta[0] = delta[3];
	posDelta[1] = delta[4];
	posDelta[2] = delta[5];
}

void XAnimCalcAbsDelta( XAnimTree *tree, int node, float *dirDelta, float *posDelta ) {
	float delta[6];

	g_bAbs = 1;
	g_bUseGoalWeight = 1;
	XAnimCalcDeltaTree( tree, node, 1.0f, delta, 1, 0 );
	if ( delta[0] == 0.0f
		&& delta[1] == 0.0f ) {
		dirDelta[0] = 0.0f;
		dirDelta[1] = 1.0f;
	} else {
		dirDelta[0] = delta[0];
		dirDelta[1] = delta[1];
	}
	posDelta[0] = delta[3];
	posDelta[1] = delta[4];
	posDelta[2] = delta[5];
}

/*
 * XAnimGetRelDelta and XAnimGetAbsDelta take the *source* animtree (XAnim) directly
 * and evaluate one leaf node's delta at explicit sample times.  A non-leaf node, or
 * an animation without a delta, yields the degenerate delta.
 */

void XAnimGetRelDelta( const XAnim *sourceTree, int node, float *posDelta,
                                        float *dirDelta, float time0, float time1 ) {
	XAnimParts  *parts;
	float        delta[6];

	if ( !sourceTree->entries[node].numAnims ) {
		parts = (XAnimParts *)sourceTree->entries[node].u.parts->data;
		if ( parts->bDelta ) {
			delta[0] = 0.0f;
			delta[1] = 0.0f;
			delta[2] = 0.0f;
			delta[3] = 0.0f;
			delta[4] = 0.0f;
			delta[5] = 0.0f;
			XAnimCalcRelDeltaParts( parts, 1.0f, delta, time0, time1 );
			if ( delta[0] == 0.0f && delta[1] == 0.0f ) {
				dirDelta[0] = 0.0f;
				dirDelta[1] = 1.0f;
			} else {
				dirDelta[0] = delta[0];
				dirDelta[1] = delta[1];
			}
			posDelta[0] = delta[3];
			posDelta[1] = delta[4];
			posDelta[2] = delta[5];
			return;
		}
	}

	dirDelta[0] = 0.0f;
	dirDelta[1] = 1.0f;
	posDelta[0] = 0.0f;
	posDelta[1] = 0.0f;
	posDelta[2] = 0.0f;
}

void XAnimGetAbsDelta( const XAnim *sourceTree, int node, float *posDelta, float *dirDelta, float time ) {
	XAnimParts *parts;
	float       delta[6];

	if ( !sourceTree->entries[node].numAnims ) {
		parts = (XAnimParts *)sourceTree->entries[node].u.parts->data;
		if ( parts->bDelta ) {
			delta[0] = 0.0f;
			delta[1] = 0.0f;
			delta[2] = 0.0f;
			delta[3] = 0.0f;
			delta[4] = 0.0f;
			delta[5] = 0.0f;
			XAnimCalcAbsDeltaParts( parts, 1.0f, delta, time );
			if ( delta[0] == 0.0f && delta[1] == 0.0f ) {
				dirDelta[0] = 0.0f;
				dirDelta[1] = 1.0f;
			} else {
				dirDelta[0] = delta[0];
				dirDelta[1] = delta[1];
			}
			posDelta[0] = delta[3];
			posDelta[1] = delta[4];
			posDelta[2] = delta[5];
			return;
		}
	}

	dirDelta[0] = 0.0f;
	dirDelta[1] = 1.0f;
	posDelta[0] = 0.0f;
	posDelta[1] = 0.0f;
	posDelta[2] = 0.0f;
}

XAnimInfo *XAnimAllocInfo( XAnimTree *tree, unsigned int nodeIndex ) {
	unsigned short handle;
#ifndef SINGLEPLAYER
	unsigned short next;
#endif

	handle = g_info[0].next;
	if ( !g_info[0].next ) {
		Com_Error( ERR_DROP, "\x15" "exceeded maximum number of anim info" );
		return NULL;
	}

	++g_info_usage;
	if ( g_info_usage > g_info_high_usage ) {
		g_info_high_usage = g_info_usage;
	}
#ifdef SINGLEPLAYER
	g_info[0].next = g_info[g_info[0].next].next;
	g_info[g_info[0].next].prev = 0;
#else
	++tree->info_usage;

	next = g_info[handle].next;
	g_info[0].next = next;
	g_info[next].prev = 0;
#endif
	tree->infoArray[nodeIndex] = handle;
	return &g_info[handle];
}

bool XAnimHasEffectiveParentWeight( XAnimTree *tree, unsigned int nodeIndex ) {
	while ( nodeIndex ) {
		nodeIndex = tree->anims->entries[nodeIndex].parent;

		if ( XANIM_LANE( tree->infoArray[nodeIndex] ).weight == 0.0f ) {
			return 0;
		}
	}
	return 1;
}

bool XAnimHasEffectiveChildWeight( XAnimTree *tree, unsigned int nodeIndex ) {
	unsigned short  handle;
	XAnimEntry     *entry;
	int             childCount;
	int             i;

	handle = tree->infoArray[nodeIndex];
	if ( handle == 0 ) {
		return 0;
	}
	if ( XANIM_LANE( handle ).weight == 0.0f ) {
		return 0;
	}

	entry      = &tree->anims->entries[nodeIndex];
	childCount = entry->numAnims;
	if ( childCount == 0 ) {
		return 1;
	}

	for ( i = 0; i < childCount; ++i ) {
		if ( XAnimHasEffectiveChildWeight( tree, entry->u.s.children + i ) ) {
			return 1;
		}
	}
	return 0;
}

int XAnimHasEffectiveWeight( XAnimTree *tree, unsigned int node ) {
	return XAnimHasEffectiveParentWeight( tree, node )
			&& XAnimHasEffectiveChildWeight( tree, node );
}

void XAnimClearGoalWeight( XAnimTree *tree, int node, float blendTime ) {
	unsigned short handle = tree->infoArray[node];

	if ( handle ) {
		XAnimInfo  *info = &g_info[handle];
		XAnimState *lane = &info->states[g_xanim_user];

		if ( !XAnimHasEffectiveWeight( tree, node ) ) {
			lane->weight = 0.0f;
			lane->goalTime = 0.0f;
			lane->goalWeight = 0.0f;
		} else if ( lane->goalWeight != 0.0f ) {
			lane->goalWeight = 0.0f;
			lane->goalTime = blendTime;
		} else if ( lane->goalTime > blendTime ) {
			lane->goalTime = blendTime;
		}
		if ( g_xanim_user )
			XAnimClearServerNotify( info );
	}
}

void XAnimClearTreeGoalWeights_r( XAnimTree *tree, unsigned int node, float blendTime ) {
	if ( tree->infoArray[node] ) {
		XAnimEntry *entry;
		int         childCount;
		int         i;

		XAnimClearGoalWeight( tree, node, blendTime );

		entry      = &tree->anims->entries[node];
		childCount = entry->numAnims;
		for ( i = 0; i < childCount; ++i )
			XAnimClearTreeGoalWeights_r( tree, entry->u.s.children + i, blendTime );
	}
}

void XAnimClearTreeGoalWeights( int node, XAnimTree *tree, float blendTime ) {
	if ( blendTime < 0.001f )
		blendTime = 0.0f;
	XAnimClearTreeGoalWeights_r( tree, node, blendTime );
}

void XAnimClearTreeGoalWeightsStrict( XAnimTree *tree, int node, float blendTime ) {
	XAnimEntry *entry;
	int         childCount;
	int         i;

	if ( blendTime < 0.001f )
		blendTime = 0.0f;

	entry      = &tree->anims->entries[node];
	childCount = entry->numAnims;
	for ( i = 0; i < childCount; ++i )
		XAnimClearTreeGoalWeights_r( tree, entry->u.s.children + i, blendTime );
}

void XAnimClearGoalWeightKnobInternal( XAnimTree *tree, unsigned int nodeIndex, float goalWeight,
                         float blendFactor ) {
	XAnimEntry *parentEntry;
	int         siblingCount;
	int         i;
	float       maxWeight;
	float       blendTime;
	float       blendProduct;

	if ( nodeIndex == 0 ) {
		return;
	}

	maxWeight=0.0f;
	parentEntry  = &tree->anims->entries[
	                   tree->anims->entries[nodeIndex].parent];
	siblingCount = parentEntry->numAnims;


	for ( i = 0; i < siblingCount; ++i ) {
		int            sibling = parentEntry->u.s.children + i;
		unsigned short handle  = tree->infoArray[parentEntry->u.s.children + i];
		float          weight  = handle ? XANIM_LANE( handle ).weight
		                                : 0.0f;
		float          candidate;

		if ( sibling == nodeIndex ) {
			union { float f; unsigned int u; } bits;

			bits.f    = goalWeight - weight;
			bits.u   &= 0x7FFFFFFF;
			candidate = bits.f;
		} else {
			candidate = weight;
		}

		if ( candidate > maxWeight ) {
			maxWeight = candidate;
		}
	}

	blendProduct = (float)maxWeight * blendFactor;
	blendTime    = (float)blendProduct;
	if ( blendProduct < 0.001f ) {
		blendTime = 0.0f;
	}

	for ( i = 0; i < siblingCount; ++i ) {
		if ( parentEntry->u.s.children + i != nodeIndex ) {
			XAnimClearGoalWeight( tree, parentEntry->u.s.children + i, blendTime );
		}
	}
}

void XAnimSetCompleteGoalWeightKnob( XAnimTree *tree, int node, float weight,
                                    float blendTime, float rate,
                                    short notifyName, short notifyType,
                                    int animFlags ) {
	if ( weight < 0.001f )
		weight = 0.0f;
	XAnimClearGoalWeightKnobInternal( tree, node, weight, blendTime );
	XAnimSetCompleteGoalWeight( tree, node, weight, blendTime, rate,
	                            notifyName, notifyType, animFlags );
}

int XAnimSetCompleteGoalWeightKnobAll( int node, XAnimTree *tree, int stopNode,
                                   float weight, float blendTime, float rate,
                                   short notifyName, short notifyType,
                                   int animFlags ) {
	int        result;
	int        cur;

	g_tree = tree;
	if ( weight < 0.001f )
		weight = 0.0f;

	XAnimClearGoalWeightKnobInternal( tree, node, weight, blendTime );
	result = XAnimSetGoalWeightInternal( node, weight, blendTime, rate, 0,
	                                 notifyName, notifyType );
	XAnimEnsureGoalWeightParent( node, blendTime );
	XAnimUpdateSyncTime( node, animFlags );
	if ( g_xanim_user )
		XAnimUpdateServerNotify( node );
	cur = node;
	while ( cur ) {
		cur = tree->anims->entries[cur].parent;
		if ( cur == stopNode )
			return result;

		XAnimClearGoalWeightKnobInternal( tree, cur, 1.0f, blendTime );
		XAnimSetGoalWeightInternal( cur, 1.0f, blendTime, 1.0f, 0, 0, 0 );
		XAnimUpdateSyncTime( cur, animFlags );
		if ( g_xanim_user )
			XAnimUpdateServerNotify( cur );
	}
	return 1;
}


int XAnimSetGoalWeightKnob( XAnimTree *tree, int node, float weight,
                                   float blendTime, float rate,
                                   short notifyName, short notifyType,
                                   int animFlags ) {
	if ( weight < 0.001f )
		weight = 0.0f;
	XAnimClearGoalWeightKnobInternal( tree, node, weight, blendTime );
	return XAnimSetGoalWeight( notifyType, notifyName, tree, node,
	                                      weight, blendTime, rate, animFlags );
}

void XAnimClearChildGoalWeights( XAnimTree *tree, int node, float blendTime ) {
	XAnimEntry *entry;
	int         childCount;
	int         i;

	if ( blendTime < 0.001f )
		blendTime = 0.0f;

	entry      = &tree->anims->entries[node];
	childCount = entry->numAnims;
	for ( i = 0; i < childCount; ++i )
		XAnimClearGoalWeight( tree, entry->u.s.children + i, blendTime );
}

void XAnimClearTreeWeights( XAnimTree *tree, unsigned int node ) {
	unsigned short handle = tree->infoArray[node];

	if ( handle ) {
		XAnimEntry *entry      = &tree->anims->entries[node];
		int         childCount = entry->numAnims;
		int         i;

		for ( i = 0; i < childCount; ++i )
			XAnimClearTreeWeights( tree, entry->u.s.children + i );

		XAnimFreeTreeInfo( tree, handle );
		tree->infoArray[node] = 0;
	}
}

void XAnimClearTree( XAnimTree *tree ) {
	unsigned short *table;
	int             nodeCount;
	int             tableIndex;
	int             size;
	int             i;

	XAnimClearTreeWeights( tree, 0 );

	nodeCount = tree->anims->size;
	table     = &tree->infoArray[nodeCount];
	size      = 3 * nodeCount + 1;

	for ( tableIndex = 0; tableIndex < 2; ++tableIndex ) {
		for ( i = tree->anims->size - 1; i >= 0; --i ) {
			unsigned short handle = table[i];

			if ( handle ) {
				XAnimParts *parts = (XAnimParts *)tree->anims->entries[i].u.parts->data;

				SL_RemoveRefToStringOfLen(
					handle,
					(unsigned int)( (int)parts->names->count + 16 ) );
				table[i] = 0;
			}
		}
		table = (unsigned short *)( (char *)&tree->infoArray[nodeCount] + size );
	}
}

void XAnimInitServerTime( XAnimInfo *info ) {
	XAnimState *state = &info->states[1];

	state->time          = 0.0f;
	state->timeCount    = 0;
	state->oldTime       = 0.0f;
	state->oldTimeCount = 0;
}

void XAnimInitClientTime( XAnimInfo *info ) {
	XAnimState *state = &info->states[0];

	state->time          = 0.0f;
	state->timeCount    = 0;
	state->oldTime       = 0.0f;
	state->oldTimeCount = 0;
}

int XAnimGetDescendantWithGreatestWeight( unsigned int node ) {
	XAnimEntry *entry;
	int         childCount;
	int         best;
	int         leaf;
	int         i;
	float       bestWeight;
	float       weight;

	entry      = &g_tree->anims->entries[node];
	if ( !entry->numAnims )
		return node;

	bestWeight = 0.0f;
	best       = 0;
	childCount = entry->numAnims;
	for ( i = 0; i < childCount; ++i ) {
		weight = XANIM_LANE( g_tree->infoArray[entry->u.s.children + i] ).goalWeight;
		if ( !( weight <= bestWeight ) ) {
			leaf = XAnimGetDescendantWithGreatestWeight( entry->u.s.children + i );
			if ( leaf ) {
				bestWeight = weight;
				best       = leaf;
			}
		}
	}
	return best;
}


int XAnimSetGoalWeightInternal( unsigned int nodeIndex, float weight, float blendTime,
                        float rate, bool force, unsigned short notifyName,
                        unsigned short notifyType ) {
	XAnimInfo      *node;
	unsigned short  handle;
	float           weightDelta;
	float           blendRemaining;
	int             slot;

	handle = g_tree->infoArray[nodeIndex];
	if ( !handle ) {
		if ( weight == 0.0f && !force ) {
			return 0;
		}
		node = XAnimAllocInfo( g_tree, nodeIndex );
		Com_Memset( node->states, 0, 2 * sizeof( XAnimState ) );
		node->notifyName       = 0;
		node->notifyIndex      = -1;
		node->notifyChild = 0;
		node->notifyType       = 0;
	} else {
		node = &g_info[handle];
		if ( g_xanim_user && node->notifyName ) {
			SL_RemoveRefToString( node->notifyName );
		}
	}

	if ( nodeIndex == 0 ) {
		weight    = 1.0f;
		blendTime = 0.0f;
		rate      = 1.0f;
	}

	slot = g_xanim_user;

	node->states[slot].goalWeight             = weight;
	weightDelta = weight - node->states[slot].weight;
	weightDelta = CM_Q_fabs( weightDelta );

	blendRemaining                              = (float)weightDelta * blendTime;
	node->states[slot].goalTime = (float)blendRemaining;

	if ( blendRemaining < 0.001f ) {
		node->states[slot].goalTime = 0.0f;
		node->states[slot].weight            = weight;
	} else if ( node->states[slot].weight == 0.0f ) {
		node->states[slot].weight = weight * 0.001f;
	}
	node->states[slot].rate = rate;

	if ( slot ) {
		XAnimEntry *entry;

		node->notifyName = notifyName;
		if ( notifyName ) {
			SL_AddRefToString( notifyName );
		}
		node->notifyIndex = -1;
		entry = &g_tree->anims->entries[nodeIndex];

		if ( !notifyName || entry->numAnims == 0
		  || ( entry->u.s.flags & 3 ) == 0 ) {
			node->notifyChild = 0;
			return 0;
		}

		node->notifyChild = (unsigned short)XAnimGetDescendantWithGreatestWeight( nodeIndex );
		if ( !node->notifyChild ) {
			return 2;
		}
	} else {
		node->notifyType = notifyType;
	}
	return 0;
}

void XAnimSetAnimRateInternal( unsigned int nodeIndex, float rate ) {
	XAnimTree     *tree = g_tree;
	unsigned short handle = tree->infoArray[nodeIndex];

	XANIM_LANE( handle ).rate = rate;
}

/*
 * A parent's flags: 1 and 2 if its subtree has to play in sync, looping or
 * nonlooping, and 4 on the one the sync was specified for.
 */

void XAnimFillInSyncNodes_r( XAnim *source, unsigned int node, unsigned char isFirst ) {
	XAnimEntry *entry=&source->entries[node];
	int childCount=entry->numAnims;
	int syncFlag;
	int i;
	char result;
	if ( !childCount ) {
		const fileData_t *leafAsset=entry->u.parts;
		if ( ((XAnimParts *)leafAsset->data)->bLoop != (unsigned char)isFirst ) {
			if ( (unsigned char)isFirst ) {
				Com_Error( ERR_DROP, "\x15" "animation '%s' in '%s' cannot be sync looping and nonlooping", leafAsset->name, source->debugName );
				return;
			}
			Com_Error( ERR_DROP, "\x15" "animation '%s' in '%s' cannot be sync nonlooping and looping", leafAsset->name, source->debugName );
		}
		return;
	}
	if ( entry->u.s.flags & 3 ) {
		int depth=0;
		do {
			entry=&source->entries[entry->u.s.children];
			++depth;
		} while ( entry->numAnims );
		Com_Error( ERR_DROP, "\x15" "duplicate specification of animation sync in '%s', %d nodes above '%s'", source->debugName, depth, entry->u.parts->name );
	}
	syncFlag=((unsigned char)isFirst == 0)+1;
	entry->u.s.flags |= (unsigned short)syncFlag;
	for ( i=0;i<childCount;++i )
		XAnimFillInSyncNodes_r( source, entry->u.s.children+i, isFirst );
	return;
}

void XAnimSetupSyncNodes_r( XAnim *source, unsigned int node ) {
	int           childCount;
	int           syncFlags;
	unsigned char isLooping;
	int           i;

	childCount = source->entries[node].numAnims;
	if ( !childCount )
		return;

	syncFlags = source->entries[node].u.s.flags & 3;
	if ( syncFlags ) {
		if ( syncFlags == 3 )
			Com_Error( ERR_DROP, "\x15" "animation cannot be sync looping and sync nonlooping" );
		source->entries[node].u.s.flags |= 4;
		isLooping = syncFlags == 1;
		for ( i = 0; i < childCount; ++i )
			XAnimFillInSyncNodes_r( source, source->entries[node].u.s.children + i, isLooping );
	} else {
		for ( i = 0; i < childCount; ++i )
			XAnimSetupSyncNodes_r( source, source->entries[node].u.s.children + i );
	}
}

void XAnimSetupSyncNodes( XAnim *source ) {
	XAnimSetupSyncNodes_r( source, 0 );
}

int XAnimHasTime( const XAnim *tree, unsigned int index ) {
	const XAnimEntry *entry=&tree->entries[index];
	return entry->numAnims==0 || (entry->u.s.flags&3)!=0;
}

int XAnimIsPrimitive( XAnim *anims, int animIndex ) {
	return anims->entries[animIndex].numAnims == 0;
}

void XAnimSetTime( XAnimTree *tree, int node, float time ) {
	unsigned short handle = tree->infoArray[node];

	if ( handle ) {
		XAnimState *lane = &XANIM_LANE( handle );

		lane->time          = time;
		lane->timeCount    = 0;
		lane->oldTime       = time;
		lane->oldTimeCount = 0;
	}
}

void XAnimCopyTimes( XAnimInfo *src, XAnimInfo *dst ) {
	int slot = g_xanim_user;

	dst->states[slot].time          = src->states[slot].time;
	dst->states[slot].timeCount    = src->states[slot].timeCount;
	dst->states[slot].oldTime       = src->states[slot].oldTime;
	dst->states[slot].oldTimeCount = src->states[slot].oldTimeCount;
}

int XAnimSetUser( int slot ) {
	g_xanim_user = slot;
	return slot;
}

void XAnimUpdateServerNotify( unsigned int node ) {
	XAnimInfo  *info = &g_info[g_tree->infoArray[node]];
	XAnimEntry *entry;

	if ( !info->notifyName ) {
		return;
	}

	if ( info->states[1].time == 1.0f ) {
		info->notifyIndex = -1;
		return;
	}

	entry = &g_tree->anims->entries[node];
	if ( entry->numAnims != 0 ) {
		if ( !info->notifyChild ) {
			return;
		}
		entry = &g_tree->anims->entries[info->notifyChild];
	}

	info->notifyIndex = (short)XAnimGetNextNotifyTime( entry, info, info->states[1].time );
}

void XAnimUpdateSyncTimeChildren( unsigned int node, XAnimInfo *src ) {
	XAnimTree  *tree       = g_tree;
	XAnimEntry *entry      = &tree->anims->entries[node];
	int         childCount = entry->numAnims;
	int         i;

	for ( i = 0; i < entry->numAnims; ++i ) {
		int            child  = entry->u.s.children + i;
		unsigned short handle = g_tree->infoArray[child];

		if ( handle ) {
			int         slot = g_xanim_user;
			XAnimInfo *dst=&g_info[handle];

			dst->states[slot].time          = src->states[slot].time;
			dst->states[slot].timeCount    = src->states[slot].timeCount;
			dst->states[slot].oldTime       = src->states[slot].oldTime;
			dst->states[slot].oldTimeCount = src->states[slot].oldTimeCount;

			if ( slot )
				XAnimUpdateServerNotify( child );
			XAnimUpdateSyncTimeChildren( child, src );
		}
	}
}

/* Walks up from nodeIndex to the nearest parent with flag 4; re-seeds its timing,
   pushes it down its subtree, then copies it back up the chain below it. */
void XAnimUpdateSyncTime( unsigned int nodeIndex, int forceClear ) {
	XAnimTree  *tree = g_tree;
	int         walk = nodeIndex;
	XAnimInfo  *info;
	XAnimEntry *entry;

	while ( walk ) {
		entry = &tree->anims->entries[walk];
		info  = &g_info[tree->infoArray[walk]];
		if ( entry->numAnims && ( entry->u.s.flags & 4 ) ) {
			goto found;
		}
		walk = entry->parent;
	}

	if ( !tree->anims->entries[nodeIndex].numAnims ) {
		if ( forceClear
		  || !XAnimHasEffectiveParentWeight( tree, nodeIndex )
		  || !XAnimHasEffectiveChildWeight( tree, nodeIndex ) ) {
			if ( !g_xanim_user ) {
				XAnimInitClientTime( &g_info[tree->infoArray[nodeIndex]] );
			} else {
				XAnimInitServerTime( &g_info[tree->infoArray[nodeIndex]] );
			}
		}
	}
	return;

found:
	if ( forceClear
	  || !XAnimHasEffectiveParentWeight( tree, walk )
	  || !XAnimHasEffectiveChildWeight( tree, walk ) ) {
		if ( !g_xanim_user ) {
			XAnimInitClientTime( info );
		} else {
			XAnimInitServerTime( info );
		}
	}

	XAnimUpdateSyncTimeChildren( nodeIndex, info );

	if ( nodeIndex == walk ) {
		return;
	}
	do {
		XAnimInfo *dst;

		XAnimCopyTimes( info, &g_info[tree->infoArray[nodeIndex]] );
		if ( g_xanim_user ) {
			dst = &g_info[tree->infoArray[nodeIndex]];
			if ( dst->notifyName ) {
				if ( dst->states[1].time == 1.0f ) {
					dst->notifyIndex = -1;
				} else {
					entry = &tree->anims->entries[nodeIndex];
					if ( entry->numAnims == 0 || dst->notifyChild ) {
						if ( entry->numAnims != 0 ) {
							entry = &tree->anims->entries[dst->notifyChild];
						}
						dst->notifyIndex = (short)XAnimGetNextNotifyTime( entry, dst, dst->states[1].time );
					}
				}
			}
		}
		nodeIndex = tree->anims->entries[nodeIndex].parent;
	} while ( nodeIndex != walk );
}

void XAnimEnsureGoalWeightParent( unsigned int node, float blendTime ) {
	XAnimTree *tree;

	while ( node ) {
		tree = g_tree;
		node = tree->anims->entries[node].parent;
		if ( tree->infoArray[node] )   /* already seeded -- stop climbing */
			break;
		XAnimSetGoalWeightInternal( node, 0.0f, blendTime, 1.0f, 1, 0, 0 );
	}
}

int XAnimSetGoalWeight( short notifyType, unsigned short notifyName,
                                           XAnimTree *tree, int node, float weight,
                                           float blendTime, float rate, int animFlags ) {
	int result;

	g_tree = tree;
	if ( weight < 0.001f )
		weight = 0.0f;
	result = XAnimSetGoalWeightInternal( node, weight, blendTime, rate, 0,
	                                 notifyName, notifyType );
	XAnimEnsureGoalWeightParent( node, blendTime );
	XAnimUpdateSyncTime( node, animFlags );
	if ( g_xanim_user )
		XAnimUpdateServerNotify( node );
	return result;
}

void XAnimSetAnimRate( XAnimTree *tree, int node, float rate ) {
	unsigned short handle;

	handle = tree->infoArray[node];
	g_tree = tree;
	XANIM_LANE( handle ).rate = rate;
}

int XAnimIsLooped( const XAnim *sourceTree, int node ) {
	const XAnimEntry *entry = &sourceTree->entries[node];

	if ( entry->numAnims )
		return entry->u.s.flags & 1;
	return ((XAnimParts *)entry->u.parts->data)->bLoop;
}

int XAnimNotetrackExists( const XAnim *tree, unsigned int index, unsigned short name ) {
	XAnimParts *parts=(XAnimParts *)tree->entries[index].u.parts->data;
	XAnimNotifyInfo *note=parts->notify;
	if ( !note )return 0;
	while ( note->name ) { if ( note->name==name )return 1; ++note; }
	return 0;
}

void XAnimSetCompleteGoalWeight( XAnimTree *tree, int node, float weight,
                            float blendTime, float rate, unsigned short notifyName,
                            short notifyType, int animFlags ) {
	int ancestor;

	g_tree = tree;
	if ( weight < 0.001f ) {
		weight = 0.0f;
	}

	XAnimSetGoalWeightInternal( node, weight, blendTime, rate, 0,
	            notifyName, notifyType );

	ancestor = node;
	while ( ancestor ) {
		unsigned short handle;

		ancestor = tree->anims->entries[ancestor].parent;
		handle   = tree->infoArray[ancestor];
		if ( !handle || XANIM_LANE( handle ).goalWeight == 0.0f ) {
			XAnimSetGoalWeightInternal( ancestor, 1.0f, blendTime, 1.0f, 0, 0, 0 );
		}
	}

	XAnimUpdateSyncTime( node, animFlags );
	if ( g_xanim_user ) {
		XAnimUpdateServerNotify( node );
	}
}

/*
 * The order of the fields in a savegame is not the one in the structure.
 */

void XAnimLoadAnimState( XAnimState *state ) {
	state->time=ReadFloat();
	state->oldTime=ReadFloat();
	state->timeCount=ReadShort();
	state->oldTimeCount=ReadShort();
	state->goalWeight=ReadFloat();
	state->rate=ReadFloat();
	state->goalTime=ReadFloat();
	state->weight=ReadFloat();
}

void XAnimSaveAnimState( XAnimState *state ) {
	WriteFloat( state->time );
	WriteFloat( state->oldTime );
	WriteShort( state->timeCount );
	WriteShort( state->oldTimeCount );
	WriteFloat( state->goalWeight );
	WriteFloat( state->rate );
	WriteFloat( state->goalTime );
	WriteFloat( state->weight );
}

void XAnimLoadAnimInfo( XAnimInfo *info ) {
	info->notifyIndex=ReadShort();
	info->notifyChild=ReadShort();
	info->notifyType=ReadShort();
	info->notifyName=ReadByte()?ReadString():(short)0;
	XAnimLoadAnimState( &info->states[0] );
	XAnimLoadAnimState( &info->states[1] );
}

void XAnimSaveAnimInfo( XAnimInfo *info ) {
	WriteShort( info->notifyIndex );
	WriteShort( info->notifyChild );
	WriteShort( info->notifyType );
	if ( info->notifyName ) {WriteByte( 1 );WriteString( info->notifyName );} else WriteByte( 0 );
	XAnimSaveAnimState( &info->states[0] );
	XAnimSaveAnimState( &info->states[1] );
}

void XAnimCloneAnimInfo( XAnimInfo *dst, XAnimInfo *src ) {
	memcpy( dst, src, sizeof( *dst ) );

	if ( dst->notifyName )
		SL_AddRefToString( dst->notifyName );
}

unsigned int XAnimLoadAnimTree( XAnimTree *tree ) {
	unsigned int   bitmapBytes;
	char          *bitmap;
	int            savedReadPos;
	unsigned int   nodeCount;
	int            i;

	bitmapBytes  = ( ( (unsigned int)tree->anims->size - 1 ) >> 3 ) + 1;
	bitmap       = (char *)alloca( bitmapBytes );
	savedReadPos = (int)g_buf;
	Com_Memcpy( bitmap, (const void *)g_buf, bitmapBytes );
	nodeCount    = tree->anims->size;
	g_buf = (char *)( savedReadPos + bitmapBytes );

	for ( i = 0; i < nodeCount; ++i ) {
		if ( ( bitmap[i >> 3] & (1 << (i & 7)) ) != 0 ) {
			XAnimInfo *info = XAnimAllocInfo( tree, i );
			XAnimLoadAnimInfo( info );
		}
		nodeCount = tree->anims->size;
	}
	return nodeCount;
}

void XAnimSaveAnimTree( XAnimTree *tree ) {
	unsigned int   bitmapBytes;
	unsigned char *bitmap;
	int            i;
	int            newPos;
	char          *dst;

	bitmapBytes = ( ( (unsigned int)tree->anims->size - 1 ) >> 3 ) + 1;
	bitmap = (unsigned char *)alloca( bitmapBytes );
	Com_Memset( bitmap, 0, bitmapBytes );

	for ( i = 0; i < (unsigned int)tree->anims->size; i++ )
		if ( tree->infoArray[i] )
			bitmap[i >> 3] |= 1 << ( i & 7 );

	newPos = currentPos + bitmapBytes;
	dst    = (char *)Hunk_ReallocateTempMemory( newPos ) + currentPos;
	currentPos = newPos;
	Com_Memcpy( dst, bitmap, bitmapBytes );

	for ( i = 0; i < (unsigned int)tree->anims->size; i++ )
		if ( tree->infoArray[i] )
			XAnimSaveAnimInfo( &g_info[ tree->infoArray[i] ] );
}

void XAnimCloneAnimTree( const XAnimTree *from, XAnimTree *to ) {
	int            nodeCount;
	int            i;
	unsigned short srcHandle;
	XAnimInfo     *dst;

	nodeCount = from->anims->size;

	for ( i = 0 ; i < nodeCount ; i++ ) {
		srcHandle = from->infoArray[i];

		if ( !srcHandle ) {
			if ( to->infoArray[i] ) {
				XAnimFreeTreeInfo( to, to->infoArray[i] );
				to->infoArray[i] = 0;
			}
			continue;
		}

		if ( !to->infoArray[i] ) {
			dst = XAnimAllocInfo( to, i );
		} else {
			dst = &g_info[ to->infoArray[i] ];
			if ( dst->notifyName ) {
				SL_RemoveRefToString( dst->notifyName );
			}
		}

		memcpy( dst, &g_info[srcHandle], sizeof( XAnimInfo ) );

		if ( dst->notifyName ) {
			SL_AddRefToString( dst->notifyName );
		}
	}
}
#ifndef SINGLEPLAYER

/*
====================
XAnim_SwapShort
====================
*/
void XAnim_SwapShort( void ) {
}
#endif
