/*
 * FxPrimitives.h -- the effect primitives (CEffect and the classes derived from it),
 * the bolt frames they follow and the FxMemMgr pools they are allocated from.
 */
#if !defined(FX_SYSTEM_H_INC)
	#include "FxSystem.h"
#endif

#ifndef FX_PRIMITIVES_H_INC
#define FX_PRIMITIVES_H_INC

#define MAX_EFFECTS            1800

/* Generic group flags, used by the parser, then converted to the specific flags */
#define FX_PARM_MASK           0xC     /* masks off any transition types that use a parm */
#define FX_GENERIC_MASK        0xF
#define FX_LINEAR              0x1
#define FX_RAND                0x2
#define FX_NONLINEAR           0x4
#define FX_WAVE                0x8
#define FX_CLAMP               0xC

/* Primitive flags: a four-bit group for each animated value... */
#define FX_ALPHA_SHIFT         0
#define FX_ALPHA_LINEAR        0x00000001
#define FX_ALPHA_RAND          0x00000002
#define FX_ALPHA_NONLINEAR     0x00000004
#define FX_ALPHA_WAVE          0x00000008
#define FX_ALPHA_CLAMP         0x0000000C
#define FX_ALPHA_PARM_MASK     0x0000000C

#define FX_RGB_SHIFT            4
#define FX_RGB_LINEAR          0x00000010
#define FX_RGB_RAND            0x00000020
#define FX_RGB_NONLINEAR       0x00000040
#define FX_RGB_WAVE            0x00000080
#define FX_RGB_CLAMP           0x000000C0
#define FX_RGB_PARM_MASK       0x000000C0

#define FX_SIZE_SHIFT           8
#define FX_SIZE_LINEAR         0x00000100
#define FX_SIZE_RAND           0x00000200
#define FX_SIZE_NONLINEAR      0x00000400
#define FX_SIZE_WAVE           0x00000800
#define FX_SIZE_CLAMP          0x00000C00
#define FX_SIZE_PARM_MASK      0x00000C00

#define FX_LENGTH_SHIFT         12
#define FX_LENGTH_LINEAR       0x00001000
#define FX_LENGTH_RAND         0x00002000
#define FX_LENGTH_NONLINEAR    0x00004000
#define FX_LENGTH_WAVE         0x00008000
#define FX_LENGTH_CLAMP        0x0000C000
#define FX_LENGTH_PARM_MASK    0x0000C000

#define FX_SIZE2_SHIFT          16
#define FX_SIZE2_LINEAR        0x00010000
#define FX_SIZE2_RAND          0x00020000
#define FX_SIZE2_NONLINEAR     0x00040000
#define FX_SIZE2_WAVE          0x00080000
#define FX_SIZE2_CLAMP         0x000C0000
#define FX_SIZE2_PARM_MASK     0x000C0000

/* ... and the features */
#define FX_DEPTH_HACK          0x00100000
#define FX_RELATIVE            0x00200000
#define FX_SET_SHADER_TIME     0x00400000
#define FX_CONTINUAL_LIGHTING  0x00800000
#define FX_ATTACHED_MODEL      0x01000000
#define FX_APPLY_PHYSICS       0x02000000
#define FX_USE_BBOX            0x04000000
#define FX_USE_ALPHA           0x08000000
#define FX_EMIT_FX             0x10000000
#define FX_DEATH_RUNS_FX       0x20000000
#define FX_KILL_ON_IMPACT      0x40000000
#define FX_IMPACT_RUNS_FX      0x80000000

/* Lightning flags, duplicates of existing flags that lightning does not use in that context */
#define FX_TAPER               0x01000000
#define FX_BRANCH              0x02000000
#define FX_GROW                0x04000000

/* The arena every effects pool takes its blocks from. */
extern unsigned char fxMemBlocks[0x200000];

/* The arena is handed out in fixed-size blocks; the pool template below is what
 * the FX classes' operators new / delete allocate from. */
#define FX_BLOCK_SIZE       0x8000
#define FX_ARENA_SIZE       0x200000
#define FX_BLOCK_ELEMENTS   ( FX_BLOCK_SIZE - 16 )   /* the bytes ahead of the block header */

typedef struct FxMemBlock
{
	unsigned char          storage[FX_BLOCK_ELEMENTS];
	int                    freeCount;
	void                  *freeList;
	struct FxMemBlock  *next;
	struct FxMemBlock  *prev;
} FxMemBlock;

void      FxMem_Init( void );
FxMemBlock *FxMem_ClaimBlock( FxMemBlock *prev, int count, unsigned long elemSize );
void FxMem_ReleaseBlock( FxMemBlock *block );
void FxMem_UnlinkBlock( FxMemBlock *block );
void FxMem_FreeElem( char *element );

/* The block pool for one element type: a list of arena blocks, each cut into
 * elements of that type.  Every class that allocates from the arena keeps its
 * pool as the static member gmMemMgr. */
template<class T> struct FxMemPool
{
	int            mElementsPerBlock;
	FxMemBlock *mHeadBlock;
	FxMemPool() { mElementsPerBlock = (int)floor( (double)( FX_BLOCK_ELEMENTS / sizeof( T ) ) ); mHeadBlock = 0; }
	/* Pop a free element of the first block that has one (that block becomes the head), else claim a
	 * new block; the element is cleared. */
	void *Alloc( unsigned int size )
	{
		FxMemBlock  *block;
		void          **node;

		for ( block = mHeadBlock; block; block = block->next )
		{
			if ( block->freeList )
			{
				if ( block != mHeadBlock )
					MakeBlockCurrent( (int)block );
				goto pop;
			}
		}
		block = FxMem_ClaimBlock( mHeadBlock, mElementsPerBlock, size );
		if ( !block )
			return NULL;
		mHeadBlock = block;
	pop:
		node            = (void **)block->freeList;
		block->freeList = *node;
		block->freeCount--;
		Com_Memset( node, 0, sizeof( T ) );
		return node;
	}
	/* Push the element back on its block's free list; a block that has become completely free is
	 * released to the arena unless it is the head with nothing usable behind it. */
	void Free( void *element )
	{
		FxMemBlock *block;
		int            count;
		FxMemBlock *cur;
		FxMemBlock *nxt;

		block = (FxMemBlock *)( (char *)&fxMemBlocks
		                          + ( ( (char *)element - (char *)&fxMemBlocks ) & 0xFFFF8000 ) );
		*(void **)element = block->freeList;
		block->freeList   = element;
		count             = ++block->freeCount;

		cur = mHeadBlock;
		if ( !cur->freeList )
		{
			MakeBlockCurrent( (int)block );
			return;
		}

		if ( count >= mElementsPerBlock )
		{
			if ( block == cur )
			{
				nxt = block->next;
				if ( !nxt || !nxt->freeCount )
					return;
				mHeadBlock = nxt;
			}
			FxMem_ReleaseBlock( block );
		}
	}
	/* Unlink the block and splice it in ahead of the head block. */
	void MakeBlockCurrent( int blockAddr )
	{
		FxMemBlock *block = (FxMemBlock *)blockAddr;

		if ( block->prev )
			block->prev->next = block->next;
		if ( block->next )
			block->next->prev = block->prev;

		block->next = 0;
		block->prev = 0;
		block->next = mHeadBlock;
		mHeadBlock->prev = block;
		mHeadBlock = block;
	}
};

#ifdef SINGLEPLAYER
#else
#endif
class CTrail;
class CFlash;
#ifdef SINGLEPLAYER
class CCylinder;
class CElectricity;
class CTail;
class CLine;
class CEmitter;
class CEffect;
class CParticle;
class COrientedParticle;
class CLight;
class CPoly;
#else
class CPoly;
class CElectricity;
class CCylinder;
class CEffect;
class COrientedParticle;
class CEmitter;
class CLine;
class CParticle;
class CLight;
class CTail;
#endif

/* A bolt is the DObj and bone a primitive is attached to.  CFxBoltFrame
 * caches that bone's orientation and is shared by every primitive on the
 * same bolt. */
struct SFxBoltInfo
{
	int            dobjHandle;
	int            boneIndex;

	SFxBoltInfo &operator=( const SFxBoltInfo &src )   { dobjHandle = src.dobjHandle; boneIndex = src.boneIndex; return *this; }
};

struct CFxBoltFramePtr;
struct CFxBoltFrame
{
	mutable int    mRefCount;
	int            mSkelTimeStamp;      /* com_skelTimeStamp of the cached orientation */
	orientation_t  mOrientation;
	CFxBoltFrame  *mNext;               /* g_mFrameList list */
	SFxBoltInfo    mBolt;
	static CFxBoltFrame *g_mFrameList;  /* the cache */
	static FxMemPool<CFxBoltFrame> gmMemMgr;

	CFxBoltFrame( const SFxBoltInfo *key );
	void AddRef()                                       { mRefCount++; }
	static CFxBoltFramePtr Acquire( const SFxBoltInfo *info );
	void Release() const;
	const orientation_t *GetOrientation();
	static void *operator new( unsigned int size )      { return gmMemMgr.Alloc( size ); }
	static void  operator delete( void *element )       { gmMemMgr.Free( element ); }
};

/* A counted reference to a CFxBoltFrame: null by default, released by its
 * destructor. */
struct CFxBoltFramePtr
{
	CFxBoltFrame  *frame;

	CFxBoltFramePtr()                                   { frame = 0; }
	CFxBoltFramePtr( CFxBoltFrame *f )                  { f->AddRef(); frame = f; }
	~CFxBoltFramePtr()
	{
		if ( frame )
			frame->Release();
	}
	void operator=( const CFxBoltFramePtr &src )
	{
		CFxBoltFrame *newRef;

		if ( frame != src.frame )
		{
			if ( frame )
			{
				frame->Release();
				frame = 0;
			}
			newRef = src.frame;
			if ( src.frame )
			{
				newRef->AddRef();
				frame = newRef;
			}
		}
	}
	void operator=( CFxBoltFrame *f )
	{
		if ( frame != f )
		{
			if ( frame )
				frame->Release();
			f->AddRef();
			frame = f;
		}
	}
	void Archive( CFxArchive &ar );
	CFxBoltFrame *Get()                                 { return frame; }
	int IsValid()                                       { return frame != 0; }
};

/* One registered model: its name, its DObj and the next registration in the
 * gmpFirstModel list. */
struct CFxModel
{
	char           mName[64];
	DObj           mDObj;
	CFxModel      *mNext;
	static CFxModel *gmpFirstModel;
	static FxMemPool<CFxModel> gmMemMgr;

	static void *operator new( unsigned int size )        { return gmMemMgr.Alloc( size ); }
	static void  operator delete( void *element )         { gmMemMgr.Free( element ); }
	static DObj *Register( const char *name );
	static void DObjForHandle();
	static char *NameForDObj( DObj *model );
	static void Clean();
};

/* The base class of the primitives: what the effect list needs to update,
 * cull, draw, save and free any of them. */
class CEffect
{
public:
	CEffect();
	virtual ~CEffect();
	virtual void Die();
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	static void  operator delete( void *element )      { gmMemMgr.Free( element ); }
	/* setters */
	void SetSTScale( float s, float t )     { mRefEnt.shaderTexCoord[0] = s; mRefEnt.shaderTexCoord[1] = t; }
	void SetMin( const float *min )         { if ( min ) { VectorCopy( min, mMin ); } else { VectorClear( mMin ); } }
	void SetMax( const float *max )         { if ( max ) { VectorCopy( max, mMax ); } else { VectorClear( mMax ); } }
	void SetFlags( int flags )              { mFlags = flags; }
	void ClearFlags( int flags )            { mFlags &= ~flags; }
	void SetOrigin1( const float *org )     { if ( org ) { VectorCopy( org, mOrigin1 ); } else { VectorClear( mOrigin1 ); } }
	void SetTimeEnd( int time )             { mTimeEnd = time; }
	void SetImpactFxID( int id )            { mImpactFxID = id; }
	void SetDeathFxID( int id )             { mDeathFxID = id; }
	void SetTimeStart( int msec );
protected:
	float          mOrigin1[3];
	int            mTimeStart;
	int            mTimeEnd;
	int            mFlags;
	float          mMin[3];
	float          mMax[3];
	int            mImpactFxID;
	int            mDeathFxID;
	refEntity_t    mRefEnt;
public:
	CFxBoltFramePtr mBoltFrame;
private:
	static FxMemPool<CEffect> gmMemMgr;
};

/* A four-point patch drawn as two triangles. */
class CTrail : public CEffect
{
/* a special case: all of the trail is public */
public:
	typedef struct
	{
		vec3_t     origin;

		/* very specific case, we can modulate the color and the alpha */
		vec3_t     rgb;
		vec3_t     destrgb;
		vec3_t     curRGB;

		float      alpha;
		float      destAlpha;
		float      curAlpha;

		/* allow interpolating the st coords so the texture maps properly as
		 * the segment progresses through its life */
		float      ST[2];
		float      destST[2];
		float      curST[2];
	} TVert;

	CTrail()                                     {}
	virtual ~CTrail()                            {}
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	static FxMemPool<CTrail> gmMemMgr;
	static void *operator new( unsigned int elemSize )   { return gmMemMgr.Alloc( elemSize ); }
	static void  operator delete( void *element )        { gmMemMgr.Free( element ); }
	TVert          mVerts[4];
	int            mShader;
};

class CLight : public CEffect
{
public:
	CLight();
	virtual ~CLight();
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	void SetSizeStart( float sz )               { mSizeStart = sz; }
	void SetSizeEnd( float sz )                 { mSizeEnd = sz; }
	void SetSizeParm( float parm )              { mSizeParm = parm; }
	void SetRGBStart( const float *rgb )        { if ( rgb ) { VectorCopy( rgb, mRGBStart ); } else { VectorClear( mRGBStart ); } }
	void SetRGBEnd( const float *rgb )          { if ( rgb ) { VectorCopy( rgb, mRGBEnd ); } else { VectorClear( mRGBEnd ); } }
	void SetRGBParm( float parm )               { mRGBParm = parm; }
	static void *operator new( unsigned int elemSize )   { return gmMemMgr.Alloc( elemSize ); }
	static void  operator delete( void *element );
protected:
	void UpdateSize();
	void UpdateRGB();
	float          mSizeStart;
	float          mSizeEnd;
	float          mSizeParm;
	float          mRGBStart[3];
	float          mRGBEnd[3];
	float          mRGBParm;
private:
	static FxMemPool<CLight> gmMemMgr;
};

/* A CLight drawn as a sprite in front of the view; it shares CLight's pool. */
class CFlash : public CLight
{
public:
	CFlash()                                    {}
	virtual ~CFlash()                           {}
	virtual bool Update();
	virtual void Draw();
	virtual bool Cull()                         { return 0; }
	void SetShader( int sh )                    { mRefEnt.customShader = sh; }
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	void Init();
};

class CParticle : public CEffect
{
public:
	CParticle();
	virtual ~CParticle();
	virtual void Die();
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	static void *operator new( unsigned int elemSize );
	static void  operator delete( void *element );
	void SetShader( int shader );
	void SetVel( const float *vec );
	void SetAccel( const float *vec );
	void SetSizeStart( float value );
	void SetSizeEnd( float value );
	void SetSizeParm( float value );
	void SetSize2Start( float value );
	void SetSize2End( float value );
	void SetSize2Parm( float value );
	void SetRGBStart( const float *vec );
	void SetRGBEnd( const float *vec );
	void SetRGBParm( float value );
	void SetAlphaStart( float value );
	void SetAlphaEnd( float value );
	void SetAlphaParm( float value );
	void SetRotation( float value );
	void SetRotationDelta( float value );
	void SetElasticity( float value );
protected:
	bool UpdateOrigin();
	void UpdateVelocity();
	void UpdateSize();
	void UpdateSize2();
	void UpdateRGB();
	void UpdateAlpha();
	void UpdateRotation();
	float          mVel[3];
	float          mAccel[3];
	float          mSizeStart;
	float          mSizeEnd;
	float          mSizeParm;
	float          mSize2Start;
	float          mSize2End;
	float          mSize2Parm;
	float          mRGBStart[3];
	float          mRGBEnd[3];
	float          mRGBParm;
	float          mAlphaStart;
	float          mAlphaEnd;
	float          mAlphaParm;
	float          mRotationDelta;
	float          mElasticity;
private:
	static FxMemPool<CParticle> gmMemMgr;
};

class CLine : public CParticle
{
public:
	CLine();
	virtual ~CLine();
	virtual void Die();
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	static void *operator new( unsigned int elemSize );
	static void  operator delete( void *element );
	void SetOrigin2( const float *origin );
protected:
	float          mOrigin2[3];
private:
	static FxMemPool<CLine> gmMemMgr;
};

/* A lightning bolt between two points. */
class CElectricity : public CLine
{
public:
	CElectricity();
	virtual ~CElectricity();
	virtual void Die();
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	static void *operator new( unsigned int elemSize );
	static void  operator delete( void *element );
	void SetChaos( float value );
	void Initialize();
protected:
	float          mChaos;
	unsigned char  mBoltState[384];
private:
	static FxMemPool<CElectricity> gmMemMgr;
};

class COrientedParticle : public CParticle
{
public:
	COrientedParticle();
	virtual ~COrientedParticle();
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	static void *operator new( unsigned int elemSize );
	static void  operator delete( void *element );
	void SetNormal( const float *normal );
protected:
	float          mNormal[3];
private:
	static FxMemPool<COrientedParticle> gmMemMgr;
};

class CTail : public CParticle
{
public:
	CTail();
	virtual ~CTail();
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	static void *operator new( unsigned int elemSize );
	static void  operator delete( void *element );
	void SetLengthStart( float value );
	void SetLengthEnd( float value );
	void SetLengthParm( float value );
protected:
	void UpdateLength();
	void CalcNewEndpoint();
	float          mOldOrigin[3];
	float          mLengthStart;
	float          mLengthEnd;
	float          mLengthParm;
	float          mLength;
private:
	static FxMemPool<CTail> gmMemMgr;
};

/* A CTail drawn as a cylinder; its normal is kept in mRefEnt.axis[0]. */
class CCylinder : public CTail
{
public:
	CCylinder();
	virtual ~CCylinder();
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	static void *operator new( unsigned int elemSize );
	static void  operator delete( void *element );
	void SetSize2Start( float value );
	void SetSize2End( float value );
	void SetSize2Parm( float value );
	void SetNormal( const float *normal );
private:
	static FxMemPool<CCylinder> gmMemMgr;
};

class CEmitter : public CParticle
{
public:
	CEmitter();
	virtual ~CEmitter();
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	static void *operator new( unsigned int elemSize );
	static void  operator delete( void *element );
	void SetModel( DObj *model );
	void SetAngles( const float *vec );
	void SetAngleDelta( const float *vec );
	void SetEmitterFxID( int fxId );
	void SetDensity( float value );
	void SetVariance( float value );
	void SetOldTime( int msec );
	void SetLastOrg( const float *vec );
	void SetLastVel( const float *vec );
	void SetLastBoltOrg( const float *vec );
	void SetLightingOrigin( const float *vec );
	void RandomizeDensity();
protected:
	void UpdateAngles();
	float          mOldOrigin[3];       /* origin at the last emit */
	float          mOldVelocity[3];     /* velocity at the last emit */
	float          mLastBoltOrigin[3];  /* bolt origin at the last emit */
	int            mOldTime;            /* time of the last emit */
	float          mStepDistance;       /* density +- variance, re-rolled per emit */
	float          mAngles[3];
	float          mAngleDelta[3];
	int            mEmitterFxID;
	float          mDensity;
	float          mVariance;
private:
	static FxMemPool<CEmitter> gmMemMgr;
};

#define MAX_CPOLY_VERTS        5

/* A small rotating polygon. */
class CPoly : public CParticle
{
public:
	CPoly();
	virtual ~CPoly();
	virtual bool Update();
	virtual bool Cull();
	virtual void Draw();
	virtual char TypeID();
	virtual void Archive( CFxArchive &archive );
	static void *operator new( unsigned int elemSize );
	static void  operator delete( void *element );
	void SetNumVerts( int numVerts );
	void SetRot( const float *vec );
	void SetMotionTimeStamp( int msec );
	void Rotate();
	void PolyInit();
protected:
	int            mCount;              /* number of verts */
	float          mRotDelta[3];        /* rotation rate */
	int            mTimeStamp;          /* when it starts to move */
public:
	float          mOrg[MAX_CPOLY_VERTS][3];
	float          mST[MAX_CPOLY_VERTS][2];
private:
	static FxMemPool<CPoly> gmMemMgr;
};

#endif // FX_PRIMITIVES_H_INC
