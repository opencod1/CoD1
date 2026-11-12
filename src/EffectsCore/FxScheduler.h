/*
 * FxScheduler.h -- the effect templates parsed from the .efx files and the
 * scheduler that plays them (theFxScheduler).  The effects sources all include it.
 */
#if !defined(FX_UTIL_H_INC)
	#include "FxUtil.h"
#endif

#ifndef FX_SCHEDULER_H_INC
#define FX_SCHEDULER_H_INC

#define FX_MAX_EFFECTS             128     /* how many effects the system can store */
#define FX_MAX_EFFECT_COMPONENTS   24      /* how many primitives an effect can hold */
#define FX_MAX_PRIM_NAME           32

/* Spawn flags */
#define FX_ORG_ON_SPHERE         0x00000001
#define FX_AXIS_FROM_SPHERE      0x00000002
#define FX_ORG_ON_CYLINDER       0x00000004
#define FX_ORG2_FROM_TRACE       0x00000010
#define FX_TRACE_IMPACT_FX       0x00000020
#define FX_ORG2_IS_OFFSET        0x00000040
#define FX_CHEAP_ORG_CALC        0x00000100
#define FX_CHEAP_ORG2_CALC       0x00000200
#define FX_VEL_IS_ABSOLUTE       0x00000400
#define FX_ACCEL_IS_ABSOLUTE     0x00000800
#define FX_RAND_ROT_AROUND_FWD   0x00001000
#define FX_EVEN_DISTRIBUTION     0x00002000
#define FX_RGB_COMPONENT_INTERP  0x00004000
#define FX_AFFECTED_BY_WIND      0x00010000
#define FX_SND_LESS_ATTENUATION  0x00020000

#define FX_EFFECT_ID_FIRST                     1

/* random numbers for CMediaHandles::GetHandle and CFxRange */
extern "C" float flrand( float lo, float hi );
extern "C" int irand( int lo, int hi );

/* A list of shader, sound, model or effect handles; GetHandle picks one at random. */
class CMediaHandles
{
private:
	std::vector<int> mMediaList;
#if defined( _ITERATOR_DEBUG_LEVEL ) && _ITERATOR_DEBUG_LEVEL == 0
	int            mPad;                /* newer STLs' release vector is 12 bytes */
#endif

public:
	void AddHandle( int item )  { mMediaList.push_back( item ); }
	int  GetHandle()
	{
		if ( mMediaList.size() == 0 )
			return 0;
		return mMediaList[irand( 0, mMediaList.size() )];
	}
	void operator=( const CMediaHandles &that );
};

/* A [min, max] pair; GetVal picks a random value between the two. */
class CFxRange
{
private:
	float          mMin;
	float          mMax;

public:
	CFxRange()                                { mMin = 0; mMax = 0; }
	void  SetRange( float min, float max )    { mMin = min; mMax = max; }
	void  operator=( const CFxRange &that )   { mMin = that.mMin; mMax = that.mMax; }
	float GetMax()                            { return mMax; }
	float GetMin()                            { return mMin; }
	float GetVal( float percent )             { return ( mMax - mMin ) * percent + mMin; }
	/* Random value in [mMin, mMax]. */
	float GetVal()
	{
		if ( mMin == mMax )
			return mMin;
		return flrand( mMin, mMax );
	}
	int   GetRoundedVal()
	{
		if ( mMin == mMax )
			return (int)mMin;
		return (int)( (float)( flrand( mMin, mMax ) ) + 0.5f );
	}
};

/* The primitive types of an effect file. */
enum EPrimType
{
	None = 0,
	Particle,
	Line,
	Tail,
	Cylinder,
	Emitter,
	Sound,
	Decal,
	OrientedParticle,
	Electricity,
	FxRunner,
	Light,
	CameraShake,
	ScreenFlash
};

/* One primitive of an effect, as parsed from the .efx file. */
class CPrimitiveTemplate
{
public:
	bool           mCopy;
	int            mRefCount;
	char           mName[FX_MAX_PRIM_NAME];
	char           mMaterialImpact[32];
	EPrimType      mType;
	CFxRange       mSpawnDelay;
	CFxRange       mSpawnCount;
	CFxRange       mLife;
	int            mCullRange;
	CMediaHandles  mMediaHandles;
	CMediaHandles  mImpactFxHandles;
	CMediaHandles  mDeathFxHandles;
	CMediaHandles  mEmitterFxHandles;
	CMediaHandles  mPlayFxHandles;
	int            mFlags;
	int            mSpawnFlags;
	bool           mNonUniformScale;
	float          mMin[3];
	float          mMax[3];
	CFxRange       mOrigin1X, mOrigin1Y, mOrigin1Z;
	CFxRange       mOrigin2X, mOrigin2Y, mOrigin2Z;
	CFxRange       mRadius;
	CFxRange       mHeight;
	CFxRange       mWindModifier;
	CFxRange       mRotation;
	CFxRange       mRotationDelta;
	CFxRange       mAngle1, mAngle2, mAngle3;
	CFxRange       mAngle1Delta, mAngle2Delta, mAngle3Delta;
	CFxRange       mVelX, mVelY, mVelZ;
	CFxRange       mAccelX, mAccelY, mAccelZ;
	CFxRange       mGravity;
	CFxRange       mDensity;
	CFxRange       mVariance;
	CFxRange       mRedStart, mGreenStart, mBlueStart;
	CFxRange       mRedEnd, mGreenEnd, mBlueEnd;
	CFxRange       mRGBParm;
	CFxRange       mAlphaStart;
	CFxRange       mAlphaEnd;
	CFxRange       mAlphaParm;
	CFxRange       mSizeStart;
	CFxRange       mSizeEnd;
	CFxRange       mSizeParm;
	CFxRange       mSize2Start;
	CFxRange       mSize2End;
	CFxRange       mSize2Parm;
	CFxRange       mLengthStart;
	CFxRange       mLengthEnd;
	CFxRange       mLengthParm;
	CFxRange       mTexCoordS;
	CFxRange       mTexCoordT;
	CFxRange       mElasticity;
	CPrimitiveTemplate();
	/* nothing to do: the handle lists free themselves */
	~CPrimitiveTemplate()                       { }
	void *operator new( unsigned int size )     { return gmMemMgr.Alloc( size ); }
	void  operator delete( void *element )      { gmMemMgr.Free( element ); }
	void operator=( const CPrimitiveTemplate &that );
	void Copy( CPrimitiveTemplate *dst );
	bool ParseFloat( const char *val, float *min, float *max );
	bool ParseVector( const char *val, vec3_t min, vec3_t max );
	bool ParseGroupFlags( const char *val, int *flags );
	bool ParseMin( const char *val );
	bool ParseMax( const char *val );
	bool ParseLife( const char *val );
	bool ParseDelay( const char *val );
	bool ParseCount( const char *val );
	bool ParseElasticity( const char *val );
	bool ParseOrigin1( const char *val );
	bool ParseOrigin2( const char *val );
	bool ParseRadius( const char *val );
	bool ParseHeight( const char *val );
	bool ParseWindModifier( const char *val );
	bool ParseRotation( const char *val );
	bool ParseRotationDelta( const char *val );
	bool ParseAngle( const char *val );
	bool ParseAngleDelta( const char *val );
	bool ParseVelocity( const char *val );
	bool ParseFlags( const char *val );
	bool ParseSpawnFlags( const char *val );
	bool ParseAcceleration( const char *val );
	bool ParseGravity( const char *val );
	bool ParseDensity( const char *val );
	bool ParseVariance( const char *val );
	bool ParseRGBStart( const char *val );
	bool ParseRGBEnd( const char *val );
	bool ParseRGBParm( const char *val );
	bool ParseRGBFlags( const char *val );
	bool ParseAlphaStart( const char *val );
	bool ParseAlphaEnd( const char *val );
	bool ParseAlphaParm( const char *val );
	bool ParseAlphaFlags( const char *val );
	bool ParseSizeStart( const char *val );
	bool ParseSizeEnd( const char *val );
	bool ParseSizeParm( const char *val );
	bool ParseSizeFlags( const char *val );
	bool ParseSize2Start( const char *val );
	bool ParseSize2End( const char *val );
	bool ParseSize2Parm( const char *val );
	bool ParseSize2Flags( const char *val );
	bool ParseLengthStart( const char *val );
	bool ParseLengthEnd( const char *val );
	bool ParseLengthParm( const char *val );
	bool ParseLengthFlags( const char *val );
	bool ParseShaders( CGPValue *grp );
	bool ParseSounds( CGPValue *grp );
	bool ParseModels( CGPValue *grp );
	bool ParseImpactFxStrings( CGPValue *grp );
	bool ParseDeathFxStrings( CGPValue *grp );
	bool ParseEmitterFxStrings( CGPValue *grp );
	bool ParsePlayFxStrings( CGPValue *grp );
	bool ParseRGB( CGPGroup *grp );
	bool ParseAlpha( CGPGroup *grp );
	bool ParseSize( CGPGroup *grp );
	bool ParseSize2( CGPGroup *grp );
	bool ParseLength( CGPGroup *grp );
	bool ParseMaterialImpact( const char *val );
	bool ParsePrimitive( CGPGroup *grp );
private:
	static FxMemPool<CPrimitiveTemplate> gmMemMgr;
};

/* One registered effect. */
struct SEffectTemplate
{
	bool           mInUse;
	bool           mCopy;
	char           mEffectName[MAX_QPATH];
	int            mPrimitiveCount;
	CPrimitiveTemplate *mPrimitives[FX_MAX_EFFECT_COMPONENTS];

	void operator=( const SEffectTemplate &that );
};

class CFxScheduler
{
private:
	/* A primitive waiting out its spawn delay; allocated from its own
	 * pool. */
	struct SScheduledEffect
	{
		int            mEffectID;
		int            mPrimitiveIndex;
		int            mStartTime;
		SFxBoltInfo    mBolt;
		float          mOrigin[3];
		float          mAxis[3][3];

		static FxMemPool<SScheduledEffect> gmMemMgr;

		bool  operator<=( int time ) const          { return mStartTime <= time; }
		void *operator new( unsigned int size )     { return gmMemMgr.Alloc( size ); }
		void  operator delete( void *element )      { gmMemMgr.Free( element ); }
		void Archive( CFxArchive &ar );
	};

	/* this makes looking up the index based on the string name much easier */
	typedef std::map<std::string, int>      TEffectID;
	typedef std::list<SScheduledEffect *>   TScheduledEffect;

	/* effects */
	SEffectTemplate     mEffectTemplates[FX_MAX_EFFECTS];
	TEffectID           mEffectIDs;    /* if you only have the unique effect name, you'll have to use this to get the ID */

	/* list of scheduled effects that will need to be created at the correct time */
	TScheduledEffect    mFxSchedule;

	SEffectTemplate *GetNewEffectTemplate( int *id, const char *file );

	void AddPrimitiveToEffect( SEffectTemplate *fx, CPrimitiveTemplate *prim );
	int  ParseEffect( const char *file, CGPGroup *base );

	void CreateEffect( CPrimitiveTemplate *fx, const SFxBoltInfo *bolt, const float *origin, const float (*axis)[3], int lateTime );

public:
	CFxScheduler();
	~CFxScheduler();

	int  RegisterEffect( const char *file, bool bHasCorrectPath = false );

	void PlayEffect( int id, const float *origin );
	void PlayEffect( int id, const float *origin, const float *forward );
	void PlayEffect( int id, const float *origin, const float (*axis)[3], const SFxBoltInfo *bolt );
	void PlayEffect( const char *file, const float *origin );
	void PlayEffect( const char *file, const float *origin, const float *forward );
	void PlayEffect( const char *file, const float *origin, const float (*axis)[3], const SFxBoltInfo *bolt );

	void AddScheduledEffects();

	int  NumScheduledFx();
	void Clean( bool bRemoveTemplates = true, int idToPreserve = 0 );

	SEffectTemplate *GetEffectCopy( int fxHandle, int *newHandle );
	SEffectTemplate *GetEffectCopy( char *file, int *newHandle );

	CPrimitiveTemplate *GetPrimitiveCopy( SEffectTemplate *effectCopy, char *componentName );

	void Archive( CFxArchive &ar );
};
/* The one scheduler. */
extern CFxScheduler theFxScheduler;

#endif // FX_SCHEDULER_H_INC
