/*
 * Types and state shared by dobj.cpp, xanim.cpp and xmodel.cpp.
 */

#ifndef __XANIM_LOCAL_H__
#define __XANIM_LOCAL_H__

#ifdef __cplusplus
extern "C" {
#endif

struct fileData_s;

typedef struct DObjSkelMat_s {
	float axis[3][4];
	float origin[4];
} DObjSkelMat;

typedef struct DSkel {
	unsigned int animPartBits[4];
	unsigned int controlPartBits[4];
	unsigned int skelPartBits[4];
	DObjSkelMat  mat[1];             /* [partCount] */
} DSkel;

typedef struct XAnimEntry {
	unsigned short numAnims;   /* 0 == leaf */
	unsigned short parent;
	union {
		struct fileData_s *parts;   /* when numAnims == 0 */
		struct {
			unsigned short flags;
			unsigned short children;
		} s;
	} u;
} XAnimEntry;

typedef struct XAnim_s {
	const char *debugName;
	int         size;
	XAnimEntry  entries[1];  /* [size] */
} XAnim;

typedef struct XAnimTree_s {
	XAnim         *anims;
#ifndef SINGLEPLAYER
	int            info_usage;       /* XAnimInfo nodes allocated for this tree */
#endif
	int            partRemapTableSelector; /* DObjCreate toggles 0<->1 */
	unsigned short infoArray[1];     /* [nodeCount] */
} XAnimTree;

/* a tree's size is headerSize + 2 * remapCount: the two remap tables follow the node handles */
typedef struct XAnimTreeLayout_s {
	int headerSize;
	int remapCount;
} XAnimTreeLayout;

typedef struct XAnimState {
	float          time;
	float          oldTime;
	unsigned short timeCount;
	unsigned short oldTimeCount;
	float          goalTime;
	float          goalWeight;
	float          weight;
	float          rate;
} XAnimState;

typedef struct XAnimInfo {
	unsigned short notifyChild;
	short          notifyIndex;      /* -1 == no pending notify */
	unsigned short notifyName;       /* script string handle */
	unsigned short notifyType;
	unsigned short prev;
	unsigned short next;         /* node 0's is the free-list head */
	XAnimState     states[2];
} XAnimInfo;

typedef struct XAnimNotifyInfo {
	unsigned short name;
	float          time;
} XAnimNotifyInfo;

typedef struct XModelPartNameTable_s {
	short          count;
	unsigned short handles[1];       /* count entries */
} XModelPartNameTable;

/* an animation's parts in a model's terms, kept as a script string: the model parts it
   drives, then a model part for each of its parts */
typedef struct XAnimToXModel {
	unsigned int  partBits[4];
	unsigned char boneIndex[1];   /* [part count] */
} XAnimToXModel;

/* One part's track.  With a single key (size 0) the key is kept inline instead of frames. */
typedef struct XAnimDeltaKeys_s {
	union {
		void  *frames;           /* short[2], short[4] or float[3] per key */
		short  quat[2];          /* the inline rotation's first two shorts */
		float  x;                /* the inline translation */
	};
	unsigned short size;         /* last key index */
	union {
		unsigned char indices[2];   /* frame numbers: bytes, or shorts when numFrames >= 256 */
		short         quatZ;
	};
	union {
		short quatW;
		float y;
	};
	float z;
} XAnimDeltaKeys;

typedef struct XAnimDeltaPart_s {
	XAnimDeltaKeys *trans;   /* float[3] frames */
	XAnimDeltaKeys *quat;    /* short frames */
} XAnimDeltaPart;

typedef struct XAnimParts {
	unsigned short       numframes;
	unsigned char        bLoop;
	unsigned char        bDelta;
	float                framerate;
	float                frequency;
	XModelPartNameTable *names;
	XAnimDeltaPart      *parts;          /* [count] */
	XAnimNotifyInfo     *notify;
	XAnimDeltaPart      *deltaPart;
	unsigned char       *simpleQuatBits;
} XAnimParts;

/* one DObjGetSurfaces output entry: child slot, surface index in that child's LOD */
typedef struct DSurface_s {
	short modelIndex;
	short subMatIndex;
} DSurface;

typedef struct DObj_s {
	XAnimTree        *tree;
	DSkel *skel;
	int               timeStamp;
	unsigned char    *animToModel;            /* into the XAnimTree's remap tail */
	unsigned short    reserved;
	unsigned short    entnum;
	unsigned short    duplicateParts;
	unsigned char     numModels;
	unsigned char     numBones;                 /* total bones, < 128 */
#ifndef SINGLEPLAYER
	unsigned int      ignoreCollision;          /* bit per model: DObjModel.ignoreCollision */
#endif
	struct XModel_s  *models[8];
	short             childModelIndices[8];
	unsigned char     modelParents[8]; /* 0xFF == unparented */
	unsigned char     matOffset[8];
} DObj;


typedef struct XBoneHierarchy {
	XModelPartNameTable *names;
	unsigned char        parentList[4];/* partCount-numRootBones entries */
} XBoneHierarchy;

typedef struct XBoneInfo_s {
	float bounds[2][3];
	float offset[3];
	float radiusSquared;
} XBoneInfo;

typedef struct XModelPartsData_s {
	XBoneHierarchy *hierarchy;
	short           numRootBones;
	XBoneInfo *boneInfo;
	short         (*quats)[4];          /* packed quat */
	float         (*trans)[3];
	unsigned char  *partClassification;
} XModelPartsData;

typedef struct XModelParts_s {
	const char      *name;
	XModelPartsData *data;
	void           ( *freeData )( struct fileData_s * );
} XModelParts;

typedef struct XSimpleBlendInfo_s {
	float        offset[3];
	unsigned int boneOffset;
} XSimpleBlendInfo;

typedef struct XBlendInfo_s {
	XSimpleBlendInfo blend;
	float            boneWeight;
} XBlendInfo;

typedef struct XSurfaceRigidVert_s {
	float normal[3];
	float offset[3];
} XSurfaceRigidVert;

typedef struct XVertexInfo_s {
	float            normal[3];
	int              numWeights;
	XSimpleBlendInfo blend;
	float            boneWeight;
} XVertexInfo;

typedef struct {
	unsigned int vertexBuffer;  /* GL_ARRAY_BUFFER name */
	unsigned int indexBuffer;   /* GL_ELEMENT_ARRAY_BUFFER name */
} xoptArbBuffers_t;
typedef struct {
	int   poolType;  /* 1=primary 2=secondary 3=hunk */
	void *base;      /* interleaved vertex data */
} xoptNvBuffer_t;
typedef struct {
	int          type;          /* always 3 */
	unsigned int arrayObject;   /* ATI array-object name */
	unsigned int vertexOffset;  /* index bytes + base offset */
	unsigned int indexOffset;   /* base offset */
} xoptAtiBuffer_t;

typedef struct XSurface_s {
	unsigned char   tileMode;
	short           vertCount;
	short           triCount;
	short           boneOffset;   /* bone * 0x40, or -1 */
	unsigned int    partBits[4];       /* 128-bit bone-use mask */
	XBlendInfo *weightedPoints;
	unsigned short (*triIndices)[3];
	void           *verts;         /* rigid verts or blend stream */
	float         (*texCoords)[2];
	xoptArbBuffers_t *optimizedDataARB;
	xoptAtiBuffer_t  *optimizedDataATI;
	xoptNvBuffer_t   *optimizedDataNV;
} XSurface;

typedef struct XModelSurfsData_s {
	struct XModelSurfsData_s *next;     /* clone list */
	short           surfaceCount;
	XSurface      **surfaces;
} XModelSurfsData;

typedef struct XModelSurfs_s {
	const char      *name;
	XModelSurfsData *surfs;
	void           ( *freeData )( struct fileData_s * );
} XModelSurfs;

typedef struct XModelLodInfo {
	float           dist;
	const char     *filename;
	short           numsurfs;
	unsigned short *surfNames;
	XModelSurfs    *surfs;
} XModelLodInfo;

typedef struct XModelCollTriPlane_s {
	float normal[3];
	float distance;
} XModelCollTriPlane;

typedef struct XModelCollTri_s {
	XModelCollTriPlane planes[3];
} XModelCollTri;

typedef struct XModelCollSurf_s {
	XModelCollTri *collTris;
	int            numCollTris;
	float          mins[3];
	float          maxs[3];
	int            boneIdx;
	int            contents;
	int            surfaceFlags;
} XModelCollSurf;

typedef struct XModelInfo_s {
	XModelParts *parts;
	XModelLodInfo     lodInfo[3];
	XModelCollSurf   *collSurfs;
	int               numCollSurfs;
	int               contents;
	float             mins[3];
	float             maxs[3];
	short             numLods;
	short             collLod;
} XModelInfo;

typedef struct XModel_s {
	const char *name;
	XModelInfo *info;
	void      ( *freeData )( struct fileData_s * );
} XModel;

typedef void *( *XModelAllocFn )( int size );

void DObjCalcAnim( DObj *dobj, unsigned int *requestBits );
void DObjCalcSkel( const unsigned int *partBits, DObj *dobj );
void DObjCreate( const DObjModel *models, unsigned short modelCount, XAnimTree *tree, DObj *dobj, unsigned short scrNotifyId );
void DObjDumpInfo( DObj *dobj );
int DObjIgnoreCollision( DObj *dobj, int modelIndex );
void DObjFree( DObj *dobj, unsigned int releaseTree );
void XAnimCreate( const char *animName, XAnim *tree, unsigned short index );
void XAnimPrecache( const char *animName, void *( *alloc )( int ) );
int XModelExists( const char *name );
void DObjGetHierarchyBits( int boneIndex, DObj *dobj, unsigned int *partBits );
void DObjGetBoneInfo( XBoneInfo **out, DObj *dobj );
int DObjSetRotTransIndex( DObj *dobj, const unsigned char *partBits, int boneIndex );
int DObjSetControlRotTransIndex( DObj *dobj, const unsigned char *partBits, int boneIndex );
int DObjGetBoneIndex( const char *tagName, DObj *dobj );
const char *DObjGetBoneName( DObj *dobj, int boneIndex );
unsigned short *XAnimBlend( XAnim *tree, unsigned short index, int unused, unsigned short firstChildIndex, unsigned short childCount, unsigned short flags );
XAnim *XAnimCreateAnims( int nodeCount, const char *name, void *( *alloc )( int ) );
XAnimTree *XAnimCreateTree( XAnim *sourceTree, void *( *alloc )( int ) );
int XAnimFreeTree( XAnimTree *tree, int ( *copy )( XAnimTree *, int ) );
float XAnimGetTime( XAnimTree *tree, int nodeIndex );
float XAnimGetWeight( XAnimTree *tree, int nodeIndex );
int XAnimHasFinished( XAnimTree *tree, int nodeIndex );
const char *XAnimGetAnimName( const XAnim *sourceTree, int nodeIndex );
void DObjUpdateClientInfo( DObj *dobj, float dtime );
void DObjDisplayAnim( DObj *dobj );
void XAnimCalcDelta( XAnimTree *tree, int node, float *dirDelta, float *posDelta, int deltaRootNode );
void XAnimCalcAbsDelta( XAnimTree *tree, int node, float *dirDelta, float *posDelta );
void XAnimGetRelDelta( const XAnim *sourceTree, int node, float *posDelta, float *dirDelta, float time0, float time1 );
void XAnimGetAbsDelta( const XAnim *sourceTree, int node, float *posDelta, float *dirDelta, float time );
void XAnimClearGoalWeight( XAnimTree *tree, int node, float blendTime );
void XAnimClearTreeGoalWeights( int node, XAnimTree *tree, float blendTime );
void XAnimClearTreeGoalWeightsStrict( XAnimTree *tree, int node, float blendTime );
void XAnimSetCompleteGoalWeightKnob( XAnimTree *tree, int node, float weight, float blendTime, float rate, short notifyName, short notifyType, int animFlags );
int XAnimSetCompleteGoalWeightKnobAll( int node, XAnimTree *tree, int stopNode, float weight, float blendTime, float rate, short notifyName, short notifyType, int animFlags );
void XAnimClearChildGoalWeights( XAnimTree *tree, int node, float blendTime );
void XAnimSetTime( XAnimTree *tree, int node, float time );
int XAnimSetGoalWeight( short notifyType, unsigned short notifyName, XAnimTree *tree, int node, float weight, float blendTime, float rate, int animFlags );
void XAnimSetAnimRate( XAnimTree *tree, int node, float rate );
int XAnimIsLooped( const XAnim *sourceTree, int node );
void XAnimSetCompleteGoalWeight( XAnimTree *tree, int node, float weight, float blendTime, float rate, unsigned short notifyName, short notifyType, int animFlags );
void XAnimCloneAnimTree( const XAnimTree *from, XAnimTree *to );
int DObjNumBones( DObj *dobj );
int DObjUpdateServerInfo( DObj *dobj, float serverTime, int stopOnNotetrack );
int XAnimSetGoalWeightKnob( XAnimTree *tree, int node, float weight, float blendTime, float rate, short notifyName, short notifyType, int animFlags );
void XAnimClearTree( XAnimTree *tree );
int XAnimHasTime( const XAnim *tree, unsigned int index );
int XAnimIsPrimitive( XAnim *anims, int animIndex );
int XAnimNotetrackExists( const XAnim *tree, unsigned int index, unsigned short name );
unsigned int XAnimLoadAnimTree( XAnimTree *tree );
void XAnimSaveAnimTree( XAnimTree *tree );
XModel *XModelPrecache( const char *name, int loadSurfaces, XModelAllocFn alloc, XModelAllocFn allocMesh );
int XModelGetNumLods( const XModel *model );
void XModelGetBounds( const XModel *model, float *mins, float *maxs );
int DObjGetLodForDist( DObj *dobj, int childIndex, float distance );
const char *XAnimGetAnimTreeDebugName( const XAnim *sourceTree );
int XAnimGetAnimTreeSize( const XAnim *sourceTree );
int XAnimGetNumChildren( const XAnim *sourceTree, int nodeIndex );
int XAnimGetChildAt( const XAnim *sourceTree, int nodeIndex, int childIndex );
int DObjSkelExists( DObj *dobj, int skelCacheKey );
int DObjSkelIsBoneUpToDate( DObj *dobj, int boneIndex );
int DObjSkelAreBonesUpToDate( DObj *dobj, const int *partBits );
int XModelNumBones( const XModel *model );
int XModelGetContents( const XModel *model );
int XModelTraceLine( const XModel *model, trace_t *results, const DObjSkelMat *basePose, const float *start, const float *end, int contentmask );
int XModelGetStaticBounds( const XModel *model, const float *axis, float *mins, float *maxs );
void XModelGetBasePose( XModel *model, DObjSkelMat *basePose );
int XModelGetLodForDist( const XModel *model, float distance );
int XModelGetBoneIndex( const XModel *model, unsigned short name );
XAnimTree *DObjGetTree( DObj *dobj );
int DObjHasContents( DObj *dobj, int contentsMask );

/* script/scr_animtree.cpp: 128 animtree handles per xanim pool */
extern XAnim *g_xanim_lookup[256];


/* xanim.cpp */
extern int g_notifyListSize;

/* script/scr_memorytree.cpp: the script string arena base */
extern int mt_buffer;

/* the result of a DObj trace, in model space; the server turns it into a
   trace_t */
typedef struct DObjTrace_s {
	float          fraction;
	int            surfaceFlags;
	float          normal[3];
	unsigned short partName;
	unsigned short partGroup;
	unsigned char  startsolid;
	unsigned char  allsolid;
} DObjTrace;

/* dobj.cpp */
void DObjGetBounds( DObj *dobj, float *mins, float *maxs );
void DObjTraceline( DObjTrace *trace, DObj *dobj, const float *start, const float *end, const unsigned char *partState );
void DObjGeomTraceline( DObjTrace *trace, DObj *dobj, float *start, float *end, int contentmask );

void XAnimInit( void );
void XAnimShutdown( void );
void DObjShutdown( void );

/* scr_animtree.cpp */
void *Hunk_AllocXAnimPrecache( int size );

extern XAnimNotify_t g_notifyList[128];

/* common.c */
extern DObj objBuf[];
void *Com_XAnimCreateTree( void *anims );
void *Com_XAnimCreateSmallTree( void *anims );
DObj *Com_GetClientDObj( int handle );
DObj *Com_GetServerDObj( int handle );
void Com_ClientDObjCreate( const DObjModel *models, unsigned short modelCount, XAnimTree *tree, int handle, unsigned short scrNotifyId );
void Com_ServerDObjCreate( const DObjModel *models, unsigned short modelCount, XAnimTree *tree, int handle, unsigned short scrNotifyId );

/* xmodel.cpp */
void XModelClearData( unsigned int rangeEnd, unsigned int rangeStart );

/* dobj.cpp */
short DObjInit();
void ConvertQuatToMat( const float *quat, float *mat );
void DObjCompleteHierarchyBits( DObj *dobj, unsigned char *partBits );
DObjSkelMat *DObjGetMatrixArray( DObj *dobj, int childIndex );
int DObjGetAllocSkelSize( DObj *dobj );
int DObjSkelExistsConst( DObj *dobj, int skelCacheKey );
void DObjCreateSkel( DSkel *s, DObj *dobj );
int DObjGetNumModels( DObj *dobj );
#ifdef SINGLEPLAYER
XModel *DObjGetModel( DObj *dobj, int childIndex );
#else
int DObjGetModel( DObj *dobj, int childIndex );
#endif
DObjAnimMat *DObjGetRotTransArray( DObj *dobj );
int DObjGetNumSurfaces( DObj *dobj, const int *lodIndices );
XSurface *DObjGetSurface( int childIndex, DObj *dobj, int surfaceIndex, const int *lodIndices );
const char *DObjGetSurfaceName( int childIndex, DObj *dobj, int surfaceIndex, const int *lodIndices );
int DObjBad( DObj *dobj );

/* xanim.cpp */
XAnim *XAnimGetAnims( XAnimTree *tree );
#ifdef SINGLEPLAYER
float XAnimGetLength( const XAnim *sourceTree, int nodeIndex );
#else
double XAnimGetLength( const XAnim *sourceTree, int nodeIndex );
#endif
void DObjTransfer( DObj *dobj );
void DObjInitServerTime( DObj *dobj, float serverTime );
int DObjGetClientNotifyList( XAnimNotify_t **out );

/* xmodel.cpp */
void XAnimSetupSyncNodes( XAnim *source );
int XAnimSetUser( int slot );
void XModelEnforceExist( int enforce );
int XModelBad( const XModel *model );
void XModelSetOptimize( int result );
void ReadQuat( const short *packed, short *out );
unsigned short *XModelBoneNames( const XModel *model );
int XModelGetSurfaces( int lodIndex, const XModel *model, XSurface ***surfaces );
const char *XModelGetSurfaceName( int lodIndex, const XModel *model, int surfaceIndex );
XSurface *XSurfaceCloneSurface( const XSurface *surface, XModelAllocFn alloc );
int XSurfaceGetNumVerts( const XSurface *surface );
int XSurfaceGetNumTris( const XSurface *surface );
int XSurfaceTileMode( const XSurface *surface );
void XSurfaceGetTris( unsigned int out, int surfacePtr, unsigned short indexOffset );
void *XSurfaceGetBlendInfoArray( const XSurface *surface );
float *XSurfaceGetTexCoordArray( const XSurface *surface );
XBlendInfo *XSurfaceGetVertexInfoArray( const XSurface *surface );
int XSurfaceGetBoneIndex( const XSurface *surface );
void XSurfaceRemapTextureCoordinates( XSurface *surface, const float *scale, const float *offset, int sourceUIndex, int sourceVIndex );
const char *XModelGetName( const XModel *model );
void XSurfaceGetVerts( const XSurface *surface, const char *matrixBase, float *positionsOut, float *texCoordsOut, float *normalsOut );
void XModelSetTestLods( int lodIndex, float distance );
void XModelSetTestLodDist( float distance );

#ifdef __cplusplus
}

/* C++ linkage, for the script and xanim code only */
extern int g_info_usage;
extern int g_info_high_usage;
extern unsigned short g_end;   /* the "end" notify string handle */
extern int g_bUseGoalWeight;
extern unsigned char g_bAbs;
extern XAnimTree *g_tree;
extern float g_dtime;   /* the delta time of the current update */
int DObjGetBoneIndexInternal( DObj *dobj, unsigned short nameHandle );
void XAnimUpdateOldServerTime( unsigned int nodeIndex );
int XAnimGetNextNotifyTime( XAnimEntry *entry, XAnimInfo *info, float time );
void XAnimCalcRelDeltaParts( XAnimParts *parts, float weight, float *result, float time0, float time1 );
#ifdef SINGLEPLAYER
int XAnimFreeInfo( unsigned short infoIndex );
#else
void XAnimFreeInfo( XAnimTree *tree, unsigned short infoIndex );
#endif
void XAnimCalcAbsDeltaParts( XAnimParts *parts, float weight, float *result_acc, float time );
void XAnimClearServerNotify( XAnimInfo *node );
void XAnimSetupSyncNodes_r( XAnim *source, unsigned int node );
#endif

#endif /* __XANIM_LOCAL_H__ */
