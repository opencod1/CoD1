#include <math.h>

#if !defined(FX_SCHEDULER_H_INC)
	#include "FxScheduler.h"
#endif

/* The primitives' pools. */
FxMemPool<CFxBoltFrame>      CFxBoltFrame::gmMemMgr;
FxMemPool<CFxModel>          CFxModel::gmMemMgr;
FxMemPool<CEffect>           CEffect::gmMemMgr;
FxMemPool<CTrail>             CTrail::gmMemMgr;
FxMemPool<CLight>            CLight::gmMemMgr;
FxMemPool<CParticle>         CParticle::gmMemMgr;
FxMemPool<CLine>             CLine::gmMemMgr;
FxMemPool<CElectricity>      CElectricity::gmMemMgr;
FxMemPool<COrientedParticle> COrientedParticle::gmMemMgr;
FxMemPool<CTail>             CTail::gmMemMgr;
FxMemPool<CCylinder>         CCylinder::gmMemMgr;
FxMemPool<CEmitter>          CEmitter::gmMemMgr;
FxMemPool<CPoly>            CPoly::gmMemMgr;
CFxBoltFrame *CFxBoltFrame::g_mFrameList;
CFxModel     *CFxModel::gmpFirstModel;


void CLight::operator delete( void *element )
{
	gmMemMgr.Free( element );
}

void CParticle::operator delete( void *element )
{
	gmMemMgr.Free( element );
}

void CLine::operator delete( void *element )
{
	gmMemMgr.Free( element );
}

void CElectricity::operator delete( void *element )
{
	gmMemMgr.Free( element );
}

void COrientedParticle::operator delete( void *element )
{
	gmMemMgr.Free( element );
}

void CTail::operator delete( void *element )
{
	gmMemMgr.Free( element );
}

void CCylinder::operator delete( void *element )
{
	gmMemMgr.Free( element );
}

void CEmitter::RandomizeDensity()
{
	float randomFraction;

	randomFraction = random();
	mStepDistance = (randomFraction + randomFraction - 1.0f) * mVariance + mDensity;
}

void CEmitter::operator delete( void *element )
{
	gmMemMgr.Free( element );
}

void CPoly::operator delete( void *element )
{
	gmMemMgr.Free( element );
}

char CFxArchive::IsReading()
{
	return reading;
}

int CFxArchive::ReadInt()
{
	int value;

	ReadData( (byte *)&value, 4 );
	return value;
}

void CFxArchive::WriteInt( int value )
{
	WriteData( (byte *)&value, 4 );
}

void CFxArchive::Value_int( int *value )
{
	if ( reading )
		ReadData( (byte *)value, 4 );
	else
		WriteData( (byte *)value, 4 );
}

void CFxArchive::Value_float( float *value )
{
	if ( reading )
		ReadData( (byte *)value, 4 );
	else
		WriteData( (byte *)value, 4 );
}

void CFxArchive::Value_vec3( float *value )
{
	if ( reading )
		ReadData( (byte *)value, 12 );
	else
		WriteData( (byte *)value, 12 );
}

/* Scale a vec3 of floats by 255 and store as clamped [0,255] bytes. */
void ClampVec( float *dat, byte *res )
{
	int i;
	int r;

	for ( i = 0; i < 3; ++i )
	{
		r = (int)( dat[i] * 255.0f );
		if ( r < 0 )
			r = 0;
		else if ( r > 255 )
			r = 255;
		res[i] = (byte)r;
	}
}

/* Find the cached bolt-frame whose key matches, or allocate and link a fresh
 * one; return a counted reference to it. */
CFxBoltFramePtr CFxBoltFrame::Acquire( const SFxBoltInfo *info )
{
	CFxBoltFrame *frame;

	for ( frame = CFxBoltFrame::g_mFrameList; frame; frame = frame->mNext )
	{
		if ( frame->mBolt.dobjHandle == info->dobjHandle && frame->mBolt.boneIndex == info->boneIndex )
			return CFxBoltFramePtr( frame );
	}
	return CFxBoltFramePtr( new CFxBoltFrame( info ) );
}

void CFxBoltFrame::Release() const
{
	CFxBoltFrame **link;

	if ( --mRefCount != 0 )
		return;

	for ( link = &CFxBoltFrame::g_mFrameList; *link; link = &(*link)->mNext )
	{
		if ( *link == this )
		{
			*link = mNext;
			break;
		}
	}
	delete this;
}

/* Return the bolt-frame's cached orientation, refreshing it from the skeleton
 * if stale; 0 if the bone is invalid. */
const orientation_t *CFxBoltFrame::GetOrientation()
{
	if ( mBolt.dobjHandle < 0 )
		return 0;
	if ( mSkelTimeStamp != com_skelTimeStamp )
	{
		mSkelTimeStamp = com_skelTimeStamp;
		if ( !FX_GetBoneOrientation( &mBolt, &mOrientation ) )
		{
			mBolt.dobjHandle = -1;
			mBolt.boneIndex = -1;
			return 0;
		}
	}
	return &mOrientation;
}

/* Initialize a bolt-frame node for key and push it onto the cache list. */
CFxBoltFrame::CFxBoltFrame( const SFxBoltInfo *key )
{
	mRefCount = 0;
	mSkelTimeStamp = 0;
	mBolt = *key;
	mNext = g_mFrameList;
	g_mFrameList = this;
}

/* Save/load the bolt-frame pointer as its key pair (dobj handle, bone
 * index), or a single -1 for a null pointer. */
void CFxBoltFramePtr::Archive( CFxArchive &ar )
{
	int          tmp;
	SFxBoltInfo  key;

	if ( ar.reading )
	{
		ar.ReadData( (byte *)&tmp, 4 );
		key.dobjHandle = tmp;
		if ( tmp >= 0 )
		{
			ar.ReadData( (byte *)&tmp, 4 );
			key.boneIndex = tmp;
			*this = CFxBoltFrame::Acquire( &key );
		}
		else
		{
			*this = (CFxBoltFrame *)0;
		}
	}
	else if ( IsValid() )
	{
		ar.WriteInt( Get()->mBolt.dobjHandle );
		ar.WriteInt( Get()->mBolt.boneIndex );
	}
	else
	{
		ar.WriteInt( -1 );
	}
}

void *FxModelAlloc(int size)
{
	return Hunk_AllocInternal( size );
}

DObj *CFxModel::Register( const char *name )
{
	CFxModel       *rec;
	CFxModel       *node;
	XModel         *model;
	DSkel *storage;
	unsigned short  handle;
	int             i;
	DObj           *dobj;
	DObjModel       dobjModel;
	int             partBits[4];

#ifdef SINGLEPLAYER
	if ( _strnicmp( name, "xmodel/", 7 ) )
		return 0;

	for ( rec = CFxModel::gmpFirstModel; rec; rec = rec->mNext )
	{
		if ( !stricmp( name, rec->mName ) )
			return &rec->mDObj;
	}

	node = new CFxModel;
	if ( !node )
		return 0;

	model = XModelPrecache( name + 7, 2, (XModelAllocFn)FxModelAlloc, (XModelAllocFn)FxModelAlloc );
	if ( !model )
	{
		delete node;
		return 0;
	}
	dobjModel.model = model;
	dobjModel.tagName = 0;
	handle = (unsigned short)re_RegisterModel( name, 9 );
	dobjModel.negativeModelIndex = handle;
	if ( !handle )
	{
		delete node;
		return 0;
	}
	dobj = &node->mDObj;
	DObjCreate( &dobjModel, 1, 0, dobj, 0 );

	storage = (DSkel *)Hunk_AllocInternal( 96 * dobj->numBones + 48 );
	dobj->skel = storage;
	for ( i = 0; i < 4; ++i )
	{
		storage->animPartBits[i] = 0;
		storage->controlPartBits[i] = 0;
		storage->skelPartBits[i] = 0;
	}

	memset( partBits, 0xFF, sizeof( partBits ) );
	DObjCalcAnim( dobj, (unsigned int *)partBits );
	DObjCalcSkel( (const unsigned int *)partBits, dobj );

	strcpy( node->mName, name );
	node->mNext = CFxModel::gmpFirstModel;
	CFxModel::gmpFirstModel = node;
	return dobj;
#else
	if ( !_strnicmp( name, "xmodel/", 7 ) )
	{
		for ( rec = CFxModel::gmpFirstModel; rec; rec = rec->mNext )
		{
			if ( !stricmp( name, rec->mName ) )
				return &rec->mDObj;
		}

		node = new CFxModel;
		if ( node )
		{
			model = XModelPrecache( name + 7, 2, (XModelAllocFn)FxModelAlloc, (XModelAllocFn)FxModelAlloc );
			if ( !model )
			{
				delete node;
				return 0;
			}
			dobjModel.model = model;
			dobjModel.tagName = 0;
			handle = (unsigned short)re_RegisterModel( name, 9 );
			dobjModel.negativeModelIndex = handle;
			if ( !handle )
			{
				delete node;
				return 0;
			}
			dobjModel.ignoreCollision = qfalse;
			dobj = &node->mDObj;
			DObjCreate( &dobjModel, 1, 0, dobj, 0 );

			storage = (DSkel *)Hunk_AllocInternal( 96 * dobj->numBones + 48 );
			dobj->skel = storage;
			for ( i = 0; i < 4; ++i )
			{
				storage->animPartBits[i] = 0;
				storage->controlPartBits[i] = 0;
				storage->skelPartBits[i] = 0;
			}

			memset( partBits, 0xFF, sizeof( partBits ) );
			DObjCalcAnim( dobj, (unsigned int *)partBits );
			DObjCalcSkel( (const unsigned int *)partBits, dobj );

			strcpy( node->mName, name );
			node->mNext = CFxModel::gmpFirstModel;
			CFxModel::gmpFirstModel = node;
			return dobj;
		}
	}

	return 0;
#endif
}

void CFxModel::DObjForHandle()
{
	;
}

char *CFxModel::NameForDObj( DObj *model )
{
	if ( !model )
		return "";
	return (char *)model - offsetof( CFxModel, mDObj );
}

/* Free every registered CFxModel: destroy its DObj and return the node
 * to the pool. */
void CFxModel::Clean()
{
	CFxModel *rec;

	while ( ( rec = CFxModel::gmpFirstModel ) != 0 )
	{
		CFxModel::gmpFirstModel = rec->mNext;
		DObjFree( &rec->mDObj, 1 );
		delete rec;
	}
}

CEffect::CEffect()
{
}

CEffect::~CEffect()
{
}

void CEffect::Die()
{
	;
}

bool CEffect::Cull()
{
	return 0;
}

void CEffect::Draw()
{
	;
}

bool CEffect::Update()
{
	/* game pausing can cause dumb time things to happen, so kill the effect in this instance */
	if ( mTimeStart > theFxHelper.mTime )
		return 0;
	return 1;
}

char CEffect::TypeID()
{
	return 0;
}

void CEffect::Archive( CFxArchive &archive )
{
	FX_AR_FIELD( archive, mOrigin1 );
	FX_AR_FIELD( archive, mTimeStart );
	FX_AR_FIELD( archive, mTimeEnd );
	FX_AR_FIELD( archive, mFlags );
	FX_AR_FIELD( archive, mMin );
	FX_AR_FIELD( archive, mMax );

	/* the effect handles archive as int16 indices into the per-archive remap table */
	archive.ArchiveEffectID( &mImpactFxID );
	archive.ArchiveEffectID( &mDeathFxID );

	FX_AR_FIELD( archive, mRefEnt );

	archive.ArchiveShader( &mRefEnt.customShader );
	archive.ArchiveModel( &mRefEnt.dobj );

	mBoltFrame.Archive( archive );
}

CParticle::CParticle()
{
	mRefEnt.reType = RT_SPRITE;
}

CParticle::~CParticle()
{
}

/* On death, if the "spawn death fx" flag is set (and not suppressed), spawn the
 * death effect at the particle origin along a random unit direction. */
void CParticle::Die()
{
	int   flags;
	float norm[3];

	flags = mFlags;
	if ( ( flags & FX_DEATH_RUNS_FX ) && !( flags & FX_KILL_ON_IMPACT ) )
	{
		VectorSet( norm, crandom(),
		                crandom(),
		                crandom() );
		VectorNormalize( norm );
		theFxScheduler.PlayEffect( mDeathFxID, mOrigin1, norm );
	}
}

bool CParticle::Cull()
{
	return theFxHelper.CullSphere( mRefEnt.origin, mRefEnt.radius );
}

void CParticle::Draw()
{
	if ( mFlags & FX_DEPTH_HACK )
		mRefEnt.renderfx |= RF_DEPTHHACK;
	theFxHelper.AddFxToScene( &mRefEnt );
}

bool CParticle::Update()
{
	const orientation_t *orient;

	if ( mTimeStart > theFxHelper.mTime )
		return 0;
	if ( UpdateOrigin() == false )
		return 0;

	if ( mBoltFrame.IsValid() )
	{
		orient = mBoltFrame.Get()->GetOrientation();
		if ( !orient )
			return 0;
		OrientationPosToWorldPos( orient, mOrigin1, mRefEnt.origin );
	}
	else
	{
		VectorCopy( mOrigin1, mRefEnt.origin );
	}

	UpdateSize();
	UpdateSize2();
	UpdateRGB();
	UpdateAlpha();
	UpdateRotation();
	return 1;
}

bool CParticle::UpdateOrigin()
{
	CFxBoltFrame *bolt;
	const orientation_t  *orient;
	float   ftime;
	float   time2;
	float   new_origin[3];
	float   startWorld[3];
	float   endWorld[3];
	trace_t trace;
	int     flags;
	float   normal[3];
	float   dot;

	UpdateVelocity();

	ftime  = theFxHelper.mFrameTime * 0.001f;
	time2  = ftime * ftime * 0.5f;

	new_origin[0] = time2 * mAccel[0] + ftime * mVel[0] + mOrigin1[0];
	new_origin[1] = time2 * mAccel[1] + ftime * mVel[1] + mOrigin1[1];
	new_origin[2] = time2 * mAccel[2] + ftime * mVel[2] + mOrigin1[2];

	if ( !( mFlags & FX_APPLY_PHYSICS ) )
		goto STORE;

	bolt   = mBoltFrame.Get();
	if ( bolt )
	{
		do
		{
			orient = 0;
			if ( bolt->mBolt.dobjHandle < 0 )
				break;
			if ( bolt->mSkelTimeStamp != com_skelTimeStamp )
			{
				bolt->mSkelTimeStamp = com_skelTimeStamp;
				if ( !FX_GetBoneOrientation( &bolt->mBolt, &bolt->mOrientation ) )
				{
					bolt->mBolt.dobjHandle = -1;
					bolt->mBolt.boneIndex = -1;
					break;
				}
			}
			orient = &bolt->mOrientation;
		}
		while ( 0 );
		if ( !orient )
			return 0;

		startWorld[0] = ( (float)( mOrigin1[2] * orient->axis[2][0] ) + orient->axis[0][0] * mOrigin1[0] )
		              + mOrigin1[1] * orient->axis[1][0] + orient->origin[0];
		startWorld[1] = ( ( ( (float)( mOrigin1[0] * orient->axis[0][1] ) + mOrigin1[2] * orient->axis[2][1] ) )
		              + mOrigin1[1] * orient->axis[1][1] ) + orient->origin[1];
		startWorld[2] = ( ( ( mOrigin1[2] * orient->axis[2][2] ) ) + mOrigin1[1] * orient->axis[1][2] )
		              + orient->axis[0][2] * mOrigin1[0] + orient->origin[2];

		endWorld[0] = ( ( (float)( new_origin[2] * orient->axis[2][0] ) + new_origin[0] * orient->axis[0][0] )
		            + new_origin[1] * orient->axis[1][0] ) + orient->origin[0];
		endWorld[1] = ( ( (float)( new_origin[0] * orient->axis[0][1] ) + new_origin[2] * orient->axis[2][1] )
		            + new_origin[1] * orient->axis[1][1] ) + orient->origin[1];
		endWorld[2] = ( ( (float)( new_origin[0] * orient->axis[0][2] ) + new_origin[2] * orient->axis[2][2] )
		            + new_origin[1] * orient->axis[1][2] ) + orient->origin[2];
	}
	else
	{
		orient = 0;
		VectorCopy( mOrigin1, startWorld );
		VectorCopy( new_origin, endWorld );
	}

	trace.fraction = 1.0f;
	if ( mFlags & FX_USE_BBOX )
		CM_Trace( &trace, startWorld, endWorld,
		          mMin, mMax,
#ifdef SINGLEPLAYER
		          0, vec3_origin, 1, 0, 0 );
#else
		          0, 1, 0, 0 );
#endif
	else
		CM_Trace( &trace, startWorld, endWorld, 0, 0,
#ifdef SINGLEPLAYER
		          0, vec3_origin, 1, 0, 0 );
#else
		          0, 1, 0, 0 );
#endif

	trace.entityNum = ENTITYNUM_WORLD;
	if ( trace.fraction == 1.0 )
		trace.entityNum = ENTITYNUM_NONE;

	if ( !( trace.fraction < 1.0f ) || trace.startsolid || trace.allsolid )
	{
STORE:
		VectorCopy( new_origin, mOrigin1 );
		return 1;
	}

	if ( mFlags & FX_IMPACT_RUNS_FX )
		theFxScheduler.PlayEffect( mImpactFxID, trace.endpos, trace.normal );

	flags = mFlags;
	if ( flags & FX_KILL_ON_IMPACT )
		return 0;

	if ( mBoltFrame.IsValid() )
		OrientationDirFromWorldDir( orient, trace.normal, normal );
	else
		VectorCopy( trace.normal, normal );

	/* set the velocity: bounce off the plane, scaled by the elasticity */
	VectorMA( mVel, trace.fraction * ftime, mAccel, mVel );
	dot = ( mVel[1] * normal[1] + mVel[2] * normal[2] ) + mVel[0] * normal[0];
	VectorMA( mVel, -2.0f * dot, normal, mVel );
	VectorScale( mVel, mElasticity, mVel );

	if ( trace.normal[2] > 0.0f )
	{
		if ( mVel[2] < 4.0f )
		{
			VectorClear( mVel );
			VectorClear( mAccel );
			mFlags = flags & ~( FX_IMPACT_RUNS_FX | FX_APPLY_PHYSICS );
		}
	}

	mOrigin1[0]  = ( new_origin[0] - mOrigin1[0] )  * trace.fraction + mOrigin1[0];
	mOrigin1[1]  = ( new_origin[1] - mOrigin1[1] )  * trace.fraction + mOrigin1[1];
	mOrigin1[2] = ( new_origin[2] - mOrigin1[2] ) * trace.fraction + mOrigin1[2];
	return 1;
}

void CParticle::UpdateVelocity()
{
	VectorMA( mVel, theFxHelper.mFrameTime * 0.001f, mAccel, mVel );
}

void CParticle::UpdateSize()
{
	int    flags = mFlags;
	int    mode;
	float  perc1 = 1.0f;
	float  mTimeF;
	float perc2   = 1.0f;

	if ( flags & FX_SIZE_LINEAR )
		perc1 = 1.0f - (float)( theFxHelper.mTime - mTimeStart ) / ( mTimeEnd - mTimeStart );

	mode = flags & FX_SIZE_PARM_MASK;
	if ( mode == FX_SIZE_NONLINEAR )
	{
		mTimeF = (float)theFxHelper.mTime;
		if ( theFxHelper.mTime > mSizeParm )
			perc2 = 1.0f - ( mTimeF - mSizeParm )
			           / ( (float)mTimeEnd - mSizeParm );
		if ( flags & FX_SIZE_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}
	else if ( mode == FX_SIZE_WAVE )
	{
		perc1 = cos( (float)( theFxHelper.mTime - mTimeStart ) * mSizeParm ) * perc1;
	}
	else if ( mode == FX_SIZE_CLAMP )
	{
		if ( theFxHelper.mTime < mSizeParm )
			perc2 = ( mSizeParm - (float)theFxHelper.mTime )
			     / ( mSizeParm - (float)mTimeStart );
		else
			perc2 = 0.0f;
		if ( flags & FX_SIZE_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}

	if (flags & FX_SIZE_RAND)
	{
		perc1 = random() * perc1;
	}

	mRefEnt.radius = ( 1.0f - perc1 ) * mSizeEnd + perc1 * mSizeStart;
}

void CParticle::UpdateSize2()
{
	int    flags = mFlags;
	int    mode;
	float  perc1 = 1.0f;
	float  mTimeF;
	float perc2   = 1.0f;

	if ( flags & FX_SIZE2_LINEAR )
		perc1 = 1.0f - (float)( theFxHelper.mTime - mTimeStart ) / ( mTimeEnd - mTimeStart );

	mode = flags & FX_SIZE2_PARM_MASK;
	if ( mode == FX_SIZE2_NONLINEAR )
	{
		mTimeF = (float)theFxHelper.mTime;
		if ( theFxHelper.mTime > mSize2Parm )
			perc2 = 1.0f - ( mTimeF - mSize2Parm )
			           / ( (float)mTimeEnd - mSize2Parm );
		if ( flags & FX_SIZE2_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}
	else if ( mode == FX_SIZE2_WAVE )
	{
		perc1 = cos( (float)( theFxHelper.mTime - mTimeStart ) * mSize2Parm ) * perc1;
	}
	else if ( mode == FX_SIZE2_CLAMP )
	{
		if ( theFxHelper.mTime < mSize2Parm )
			perc2 = ( mSize2Parm - (float)theFxHelper.mTime )
			     / ( mSize2Parm - (float)mTimeStart );
		else
			perc2 = 0.0f;
		if ( flags & FX_SIZE2_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}

	if (flags & FX_SIZE2_RAND)
	{
		perc1 = random() * perc1;
	}

	mRefEnt.backlerp = ( 1.0f - perc1 ) * mSize2End + perc1 * mSize2Start;
}

/* Blend the particle RGB between its end color and start color by a fade
 * fraction selected from the flags, then write the result as clamped bytes.
 * Fade modes mirror CParticle::UpdateSize. */
void CParticle::UpdateRGB()
{
	int    flags;
	int    mode;
	float perc2;
	float  perc1;
	float  scaleTmp;

	float  res[3];

	flags = mFlags;
	perc2 = 1.0f;
	perc1 = 1.0f;

	if ( flags & FX_RGB_LINEAR )
		perc1 = 1.0f - (float)( theFxHelper.mTime - mTimeStart )
		            / ( mTimeEnd - mTimeStart );

	mode = flags & FX_RGB_PARM_MASK;
	if ( mode == FX_RGB_NONLINEAR )
	{
		if ( theFxHelper.mTime > mRGBParm )
		{
			scaleTmp = (float)theFxHelper.mTime;
			perc2 = 1.0f - ( scaleTmp - mRGBParm )
			            / ( (float)mTimeEnd - mRGBParm );
		}
		if ( flags & FX_RGB_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}
	else if ( mode == FX_RGB_WAVE )
	{
		perc1 = cos( (float)( theFxHelper.mTime - mTimeStart ) * mRGBParm ) * perc1;
	}
	else if ( mode == FX_RGB_CLAMP )
	{
		if ((float)theFxHelper.mTime < mRGBParm)
			perc2 = ( mRGBParm - (float)theFxHelper.mTime )
			      / ( mRGBParm - (float)mTimeStart );
		else
			perc2 = 0.0f;
		if ( flags & FX_RGB_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}

	if (flags & FX_RGB_RAND)
	{
		float fraction = random();
		perc1 = fraction * perc1;
	}

	VectorScale( mRGBStart, perc1, res );
	perc1 = 1.0f - perc1;
	VectorMA( res, perc1, mRGBEnd, res );
	ClampVec( res, mRefEnt.shaderRGBA );
}

void CParticle::UpdateAlpha()
{
	int    flags = mFlags;
	int    mode;
	float perc1 = 1.0f;
	float  perc2   = 1.0f;
	float  alpha;
	int    r, g, b;

	if ( flags & FX_ALPHA_LINEAR )
		perc1 = 1.0f - (float)( theFxHelper.mTime - mTimeStart )
		             / ( mTimeEnd - mTimeStart );

	mode = flags & FX_ALPHA_PARM_MASK;
	if ( mode == FX_ALPHA_NONLINEAR )
	{
		if ( theFxHelper.mTime > mAlphaParm )
			perc2 = 1.0f - ( (float)theFxHelper.mTime - mAlphaParm ) / ( (float)mTimeEnd - mAlphaParm );
		perc1 = ( flags & FX_ALPHA_LINEAR ) ? ( perc1 + perc2 ) * 0.5f : perc2;
	}
	else if ( mode == FX_ALPHA_WAVE )
	{
		perc1 = perc1 * cos( (float)( theFxHelper.mTime - mTimeStart ) * mAlphaParm );
	}
	else if ( mode == FX_ALPHA_CLAMP )
	{
		if ( theFxHelper.mTime < mAlphaParm )
			perc2 = ( mAlphaParm - (float)theFxHelper.mTime ) / ( mAlphaParm - (float)mTimeStart );
		else
			perc2 = 0.0f;
		perc1 = ( flags & FX_ALPHA_LINEAR ) ? ( perc1 + perc2 ) * 0.5f : perc2;
	}

	alpha = ( 1.0f - perc1 ) * mAlphaEnd + perc1 * mAlphaStart;
	if ( alpha < 0.0f )
		alpha = 0.0f;
	else if ( alpha > 1.0f )
		alpha = 1.0f;

	if (flags & FX_ALPHA_RAND)
	{
		float fraction = random();
		alpha = fraction * alpha;
	}

	if ( mFlags & FX_USE_ALPHA )
	{
		mRefEnt.shaderRGBA[3] = (byte)( alpha * 255.0f );
	}
	else
	{
		r = mRefEnt.shaderRGBA[0];
		g = mRefEnt.shaderRGBA[1];
		b = mRefEnt.shaderRGBA[2];
		mRefEnt.shaderRGBA[0] = (byte)( r * alpha );
		mRefEnt.shaderRGBA[1] = (byte)( g * alpha );
		mRefEnt.shaderRGBA[2] = (byte)( b * alpha );
		mRefEnt.shaderRGBA[3] = 0xFF;
	}
}

void CParticle::UpdateRotation()
{
	mRefEnt.rotation = theFxHelper.mFrameTime * mRotationDelta * 0.01f + mRefEnt.rotation;
	mRotationDelta = (1.0f - theFxHelper.mFrameTime * 0.00065f) * mRotationDelta;
}

char CParticle::TypeID()
{
	return 1;
}

void CParticle::Archive( CFxArchive &archive )
{
	CEffect::Archive( archive );
	FX_AR_FIELD( archive, mVel );
	FX_AR_FIELD( archive, mAccel );
	FX_AR_FIELD( archive, mSizeStart );
	FX_AR_FIELD( archive, mSizeEnd );
	FX_AR_FIELD( archive, mSizeParm );
	FX_AR_FIELD( archive, mSize2Start );
	FX_AR_FIELD( archive, mSize2End );
	FX_AR_FIELD( archive, mSize2Parm );
	FX_AR_FIELD( archive, mRGBStart );
	FX_AR_FIELD( archive, mRGBEnd );
	FX_AR_FIELD( archive, mRGBParm );
	FX_AR_FIELD( archive, mAlphaStart );
	FX_AR_FIELD( archive, mAlphaEnd );
	FX_AR_FIELD( archive, mAlphaParm );
	FX_AR_FIELD( archive, mRotationDelta );
	FX_AR_FIELD( archive, mElasticity );
}

COrientedParticle::COrientedParticle()
{
	mRefEnt.reType = RT_ORIENTED_QUAD;
}

COrientedParticle::~COrientedParticle()
{
}

bool COrientedParticle::Cull()
{
	return theFxHelper.CullSphere( mRefEnt.origin, mRefEnt.radius );
}

void COrientedParticle::Draw()
{
	if ( mFlags & FX_DEPTH_HACK )
		mRefEnt.renderfx |= RF_DEPTHHACK;
	theFxHelper.AddFxToScene( &mRefEnt );
}

bool COrientedParticle::Update()
{
	CFxBoltFrame *bolt;
	const orientation_t  *orient;

	if ( mTimeStart > theFxHelper.mTime )
		return 0;
	if ( UpdateOrigin() == false )
		return 0;
	UpdateSize();
	UpdateSize2();
	UpdateRGB();
	UpdateAlpha();

	bolt = mBoltFrame.Get();
	UpdateRotation();

	if ( bolt )
	{
		orient = bolt->GetOrientation();
		if ( !orient )
			return 0;
		OrientationPosToWorldPos( orient, mOrigin1, mRefEnt.origin );
		OrientationDirToWorldDir( orient, mNormal, mRefEnt.axis[0] );
		return 1;
	}
	else
	{
		VectorCopy( mOrigin1, mRefEnt.origin );
		mRefEnt.axis[0][0] = mNormal[0];
		mRefEnt.axis[0][1] = mNormal[1];
		mRefEnt.axis[0][2] = mNormal[2];
		return 1;
	}
}

char COrientedParticle::TypeID()
{
	return 8;
}

void COrientedParticle::Archive( CFxArchive &archive )
{
	CParticle::Archive( archive );
	FX_AR_FIELD( archive, mNormal );
}

CLine::CLine()
{
	mRefEnt.reType = RT_LINE;
}

CLine::~CLine()
{
}

void CLine::Die()
{
	;
}

bool CLine::Cull()
{
	return theFxHelper.CullCylinder( mRefEnt.origin, mRefEnt.oldorigin, mRefEnt.radius, mRefEnt.radius );
}

void CLine::Draw()
{
	if ( mFlags & FX_DEPTH_HACK )
		mRefEnt.renderfx |= RF_DEPTHHACK;
	theFxHelper.AddFxToScene( &mRefEnt );
}

bool CLine::Update()
{
	const orientation_t *orient;

	if ( mTimeStart > theFxHelper.mTime )
		return 0;

	if ( mBoltFrame.IsValid() )
	{
		orient = mBoltFrame.Get()->GetOrientation();
		if ( !orient )
			return 0;
		OrientationPosToWorldPos( orient, mOrigin1,   mRefEnt.origin );
		OrientationPosToWorldPos( orient, mOrigin2, mRefEnt.oldorigin );
	}
	else
	{
		VectorCopy( mOrigin1, mRefEnt.origin );
		VectorCopy( mOrigin2, mRefEnt.oldorigin );
	}

	UpdateSize();
	UpdateRGB();
	UpdateAlpha();
	return 1;
}

char CLine::TypeID()
{
	return 2;
}

void CLine::Archive( CFxArchive &archive )
{
	CParticle::Archive( archive );
	FX_AR_FIELD( archive, mOrigin2 );
}

CElectricity::CElectricity()
{
	mRefEnt.reType = RT_ELECTRICITY;
}

CElectricity::~CElectricity()
{
}

void CElectricity::Die()
{
	;
}

bool CElectricity::Cull()
{
	return 0;
}

void CElectricity::Initialize()
{
	int flags;
	float fraction = random();

	mRefEnt.frame = (int)(fraction * 1265536.0f);
	mRefEnt.rotation  = (float)( theFxHelper.mRealTime + mTimeEnd - mTimeStart );

	flags = mFlags;
	if ( flags & FX_DEPTH_HACK )
		mRefEnt.renderfx |= RF_DEPTHHACK;
	if ( flags & FX_BRANCH )
		mRefEnt.renderfx |= RF_FORKED;
	if ( flags & FX_TAPER )
		mRefEnt.renderfx |= RF_TAPERED;
	if ( flags & FX_GROW )
		mRefEnt.renderfx |= RF_GROW;
}

void CElectricity::Draw()
{
	mRefEnt.fireRiseDir[0] = mChaos;
	mRefEnt.fireRiseDir[1] = (float)( mTimeEnd - mTimeStart );
	theFxHelper.AddFxToScene( &mRefEnt );
}

bool CElectricity::Update()
{
	const orientation_t *orient;

	if ( mTimeStart > theFxHelper.mTime )
		return 0;

	UpdateSize();
	UpdateRGB();
	UpdateAlpha();

	if ( mBoltFrame.IsValid() )
	{
		orient = mBoltFrame.Get()->GetOrientation();
		if ( !orient )
			return 0;
		OrientationPosToWorldPos( orient, mOrigin1,   mRefEnt.origin );
		OrientationPosToWorldPos( orient, mOrigin2, mRefEnt.oldorigin );
	}
	else
	{
		VectorCopy( mOrigin1, mRefEnt.origin );
		VectorCopy( mOrigin2, mRefEnt.oldorigin );
	}
	return 1;
}

char CElectricity::TypeID()
{
	return 9;
}

void CElectricity::Archive( CFxArchive &archive )
{
	CParticle::Archive( archive );
	FX_AR_FIELD( archive, mOrigin2 );
	FX_AR_FIELD( archive, mChaos );
	FX_AR_FIELD( archive, mBoltState );
}

CTail::CTail()
{
	mRefEnt.reType = RT_LINE;
}

CTail::~CTail()
{
}

bool CTail::Cull()
{
	return theFxHelper.CullCylinder( mRefEnt.origin, mRefEnt.oldorigin, mRefEnt.radius, mRefEnt.radius );
}

void CTail::Draw()
{
	if ( mFlags & FX_DEPTH_HACK )
		mRefEnt.renderfx |= RF_DEPTHHACK;
	theFxHelper.AddFxToScene( &mRefEnt );
}

bool CTail::Update()
{
	const orientation_t *boltOrient;

	if ( mTimeStart > theFxHelper.mTime )
		return 0;
	VectorCopy( mOrigin1, mOldOrigin );
	if ( UpdateOrigin() == false )
		return 0;
	if ( mBoltFrame.IsValid() )
	{
		boltOrient = mBoltFrame.Get()->GetOrientation();
		if ( !boltOrient )
			return 0;
		OrientationPosToWorldPos( boltOrient, mOrigin1, mRefEnt.origin );
	}
	else
	{
		VectorCopy( mOrigin1, mRefEnt.origin );
	}
	UpdateSize();
	UpdateLength();
	UpdateRGB();
	UpdateAlpha();
	CalcNewEndpoint();
	return 1;
}

void CTail::UpdateLength()
{
	int    flags = mFlags;
	int    mode;
	float  perc1 = 1.0f;
	float  mTimeF;
	float perc2   = 1.0f;

	if ( flags & FX_LENGTH_LINEAR )
		perc1 = 1.0f - (float)( theFxHelper.mTime - mTimeStart ) / ( mTimeEnd - mTimeStart );

	mode = flags & FX_LENGTH_PARM_MASK;
	if ( mode == FX_LENGTH_NONLINEAR )
	{
		mTimeF = (float)theFxHelper.mTime;
		if ( theFxHelper.mTime > mLengthParm )
			perc2 = 1.0f - ( mTimeF - mLengthParm )
			           / ( (float)mTimeEnd - mLengthParm );
		if ( flags & FX_LENGTH_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}
	else if ( mode == FX_LENGTH_WAVE )
	{
		perc1 = cos( (float)( theFxHelper.mTime - mTimeStart ) * mLengthParm ) * perc1;
	}
	else if ( mode == FX_LENGTH_CLAMP )
	{
		if ( theFxHelper.mTime < mLengthParm )
			perc2 = ( mLengthParm - (float)theFxHelper.mTime )
			     / ( mLengthParm - (float)mTimeStart );
		else
			perc2 = 0.0f;
		if ( flags & FX_LENGTH_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}

	if (flags & FX_LENGTH_RAND)
	{
		perc1 = random() * perc1;
	}

	mLength = ( 1.0f - perc1 ) * mLengthEnd + perc1 * mLengthStart;
}

void CTail::CalcNewEndpoint()
{
	CFxBoltFrame *bolt;
	const orientation_t  *orient;
	float  temp[3];
	float x, y, z;

	VectorSubtract( mOldOrigin, mOrigin1, temp );
	VectorNormalize( temp );

	bolt = mBoltFrame.Get();
	if (bolt)
	{
		if (bolt->mBolt.dobjHandle < 0)
			goto no_orientation;
		if (bolt->mSkelTimeStamp != com_skelTimeStamp)
		{
			bolt->mSkelTimeStamp = com_skelTimeStamp;
			if (!FX_GetBoneOrientation(&bolt->mBolt, &bolt->mOrientation))
			{
				bolt->mBolt.dobjHandle = -1;
				bolt->mBolt.boneIndex = -1;
				goto no_orientation;
			}
		}
		orient = &bolt->mOrientation;
		goto transform_endpoint;
no_orientation:
		orient = 0;
transform_endpoint:
		x = temp[0] * mLength + mOrigin1[0];
		y = temp[1] * mLength + mOrigin1[1];
		z = temp[2] * mLength + mOrigin1[2];

		mRefEnt.oldorigin[0] = z * orient->axis[2][0]  + y * orient->axis[1][0]  + x * orient->axis[0][0]  + orient->origin[0];
		mRefEnt.oldorigin[1] = z * orient->axis[2][1] + y * orient->axis[1][1]  + x * orient->axis[0][1]  + orient->origin[1];
		mRefEnt.oldorigin[2] = z * orient->axis[2][2] + y * orient->axis[1][2]  + x * orient->axis[0][2]  + orient->origin[2];
		return;
	}

	VectorMA( mOrigin1, mLength, temp, mRefEnt.oldorigin );
}

char CTail::TypeID()
{
	return 3;
}

void CTail::Archive( CFxArchive &archive )
{
	CParticle::Archive( archive );
	FX_AR_FIELD( archive, mOldOrigin );
	FX_AR_FIELD( archive, mLengthStart );
	FX_AR_FIELD( archive, mLengthEnd );
	FX_AR_FIELD( archive, mLengthParm );
	FX_AR_FIELD( archive, mLength );
}

CCylinder::CCylinder()
{
	mRefEnt.reType = RT_CYLINDER;
}

CCylinder::~CCylinder()
{
}

bool CCylinder::Cull()
{
	return theFxHelper.CullCylinder( mRefEnt.origin, mRefEnt.oldorigin, mRefEnt.backlerp, mRefEnt.radius );
}

void CCylinder::Draw()
{
	if ( mFlags & FX_DEPTH_HACK )
		mRefEnt.renderfx |= RF_DEPTHHACK;
	theFxHelper.AddFxToScene( &mRefEnt );
}

bool CCylinder::Update()
{
	const orientation_t *orient;
	float        pos[3];

	if ( mTimeStart > theFxHelper.mTime )
		return 0;

	UpdateSize();
	UpdateSize2();
	UpdateLength();
	UpdateRGB();
	UpdateAlpha();

	if ( mBoltFrame.IsValid() )
	{
		orient = mBoltFrame.Get()->GetOrientation();
		if ( !orient )
			return 0;
		OrientationPosToWorldPos( orient, mOrigin1, mRefEnt.origin );
		VectorMA( mOrigin1, mLength, mRefEnt.axis[0], pos );
		OrientationPosToWorldPos( orient, pos, mRefEnt.oldorigin );
	}
	else
	{
		VectorCopy( mOrigin1, mRefEnt.origin );

		VectorMA( mOrigin1, mLength, mRefEnt.axis[0], mRefEnt.oldorigin );
	}
	return 1;
}

char CCylinder::TypeID()
{
	return 4;
}

void CCylinder::Archive( CFxArchive &archive )
{
	CTail::Archive( archive );
}

CEmitter::CEmitter()
{
	mRefEnt.reType = RT_DOBJ;
}

CEmitter::~CEmitter()
{
}

bool CEmitter::Cull()
{
	return 0;
}

void CEmitter::Draw()
{
	if ( mFlags & FX_ATTACHED_MODEL )
		theFxHelper.AddFxToScene( &mRefEnt );
}

#pragma optimize( "p", on )
bool CEmitter::Update()
{
	const orientation_t  *orient;
	const orientation_t  *boneOrient;
	CFxBoltFrame *bolt;
	vec3_t       oldOrigin;
	vec3_t       boltVel;
	vec3_t       scaledAxis[3];
	vec3_t       lastPos;
	vec3_t       org;
	vec3_t       worldOrigin;
	vec3_t       v;
	float        vx, vy, vz;
	float        ax, ay, az;
	int          i;
	int          t;
	int          dif;
	int          overshoot;
	float        dt;
	float        step;
	float        stepSq;
	float        ftime;
	float        tc;
	float        time2;
	float        tq;
	float        t2, t3, t4;
	float        velSq, velDotAccel, accelSq;
	float        denom;
	float        num;

	orient = 0;
	if ( mTimeStart > theFxHelper.mTime )
		return 0;
	VectorCopy( mOrigin1, oldOrigin );
	if ( UpdateOrigin() == false )
		return 0;

	/* not moving: damp the spin */
	if ( oldOrigin[0] == mOrigin1[0]
		&& oldOrigin[1] == mOrigin1[1]
		&& oldOrigin[2] == mOrigin1[2] )
	{
		VectorScale( mAngleDelta, 0.7f, mAngleDelta );
	}
	UpdateAngles();
	UpdateSize();

	if ( mBoltFrame.frame )
	{
		orient = mBoltFrame.frame->GetOrientation();
		if ( !orient )
			return 0;
	}

	if ( mFlags & FX_ATTACHED_MODEL )
	{
		if ( mBoltFrame.frame )
		{
			OrientationPosToWorldPos( orient, mOrigin1, mRefEnt.origin );
			for ( i = 0; i < 3; i++ )
			{
				scaledAxis[i][0] = mRefEnt.axis[i][0] * mRefEnt.radius;
				scaledAxis[i][1] = mRefEnt.axis[i][1] * mRefEnt.radius;
				scaledAxis[i][2] = mRefEnt.axis[i][2] * mRefEnt.radius;
				OrientationDirToWorldDir( orient, scaledAxis[i], mRefEnt.axis[i] );
			}
			*(int *)&mRefEnt.nonNormalizedAxes = *(int *)&mRefEnt.radius;

			/* bolt velocity since the last emit */
			if ( mOldTime < theFxHelper.mTime )
			{
				VectorSubtract( orient->origin, mLastBoltOrigin, boltVel );
				dt = (float)( theFxHelper.mTime - mOldTime ) * 0.001f;
				VectorScale( boltVel, dt, boltVel );
			}
			else
			{
				VectorClear( boltVel );
			}
		}
		else
		{
			*(int *)&mRefEnt.origin[0] = *(int *)&mOrigin1[0];
			*(int *)&mRefEnt.origin[1] = *(int *)&mOrigin1[1];
			*(int *)&mRefEnt.origin[2] = *(int *)&mOrigin1[2];
			VectorScale( mRefEnt.axis[0], mRefEnt.radius, mRefEnt.axis[0] );
			VectorScale( mRefEnt.axis[1], mRefEnt.radius, mRefEnt.axis[1] );
			VectorScale( mRefEnt.axis[2], mRefEnt.radius, mRefEnt.axis[2] );
			*(int *)&mRefEnt.nonNormalizedAxes = *(int *)&mRefEnt.radius;
		}
	}

	if ( mFlags & FX_EMIT_FX )
	{
		/* emit one effect every mStepDistance units traveled, in 12 ms steps */
		step = mStepDistance;
		t = mOldTime;
		dif = 0;
		stepSq = step * step;
		while ( t < theFxHelper.mTime )
		{
			dif += 12;
			ftime = (float)dif * 0.001f;
			*(int *)&tc = *(int *)&ftime;
			time2 = tc * tc * 0.5f;
			bolt = mBoltFrame.frame;
			VectorAdd( mLastBoltOrigin, mOldOrigin, lastPos );
			org[0] = tc * mOldVelocity[0] + time2 * mAccel[0] + mOldOrigin[0];
			org[1] = tc * mOldVelocity[1] + time2 * mAccel[1] + mOldOrigin[1];
			org[2] = tc * mOldVelocity[2] + time2 * mAccel[2] + mOldOrigin[2];
			if ( bolt )
			{
				VectorMA( org, tc, boltVel, org );
			}
			VectorSubtract( lastPos, org, oldOrigin );
			if ( DotProduct( oldOrigin, oldOrigin ) < stepSq )
			{
				t += 12;
				continue;
			}

			/* far enough: play the effect here */
			if ( bolt )
			{
				boneOrient = bolt->GetOrientation();
				worldOrigin[0] = org[2] * boneOrient->axis[2][0] + org[1] * boneOrient->axis[1][0] + org[0] * boneOrient->axis[0][0] + boneOrient->origin[0];
				worldOrigin[1] = org[2] * boneOrient->axis[2][1] + org[1] * boneOrient->axis[1][1] + org[0] * boneOrient->axis[0][1] + boneOrient->origin[1];
				worldOrigin[2] = org[2] * boneOrient->axis[2][2] + org[1] * boneOrient->axis[1][2] + org[0] * boneOrient->axis[0][2] + boneOrient->origin[2];
				theFxScheduler.PlayEffect( mEmitterFxID, worldOrigin, mRefEnt.axis, &mBoltFrame.frame->mBolt );
			}
			else
			{
				theFxScheduler.PlayEffect( mEmitterFxID, org, mRefEnt.axis, 0 );
			}

			/* time at which the step distance was actually reached: solve
			 * |vel*t + accel*t^2/2|^2 = step^2 with one Newton step */
			vz = mOldVelocity[2];
			vy = mOldVelocity[1];
			vx = mOldVelocity[0];
			az = mAccel[2];
			ay = mAccel[1];
			ax = mAccel[0];
			velSq = vx * vx + vy * vy + vz * vz;
			*(int *)&tq = *(int *)&ftime;
			velDotAccel = ( mOldVelocity[2] * mAccel[2]
			              + mOldVelocity[1] * mAccel[1] )
			            + mOldVelocity[0] * mAccel[0];
			accelSq = ax * ax + ay * ay + az * az;
			t2 = tq * tq;
			t3 = t2 * tq;
			t4 = t3 * tq;
			denom = ( t3 * accelSq + t2 * velDotAccel * 3.0f ) + ( tq * velSq + tq * velSq );
			if ( denom != 0.0f )
			{
				num = t4 * accelSq * 0.25f + t3 * velDotAccel + t2 * velSq - stepSq;
				overshoot = FastRound( num / denom * 1000.0f );
				dif -= overshoot;
				if ( dif < t - mOldTime )
					dif = t - mOldTime;
				ftime = (float)dif * 0.001f;
				*(int *)&tc = *(int *)&ftime;
				time2 = tc * tc * 0.5f;
				org[0] = (float)( tc * mOldVelocity[0] ) + time2 * mAccel[0] + mOldOrigin[0];
				org[1] = (float)( tc * mOldVelocity[1] ) + time2 * mAccel[1] + mOldOrigin[1];
				org[2] = (float)( tc * mOldVelocity[2] ) + time2 * mAccel[2] + mOldOrigin[2];
			}

			VectorMA( mOldVelocity, ftime, mAccel, v );
			VectorCopy( org, mOldOrigin );
			VectorCopy( v, mOldVelocity );
			VectorMA( mLastBoltOrigin, ftime, boltVel, mLastBoltOrigin );
			mOldTime += dif;
			dif = 0;
			t = mOldTime;

			/* next step distance: density +- variance */
			mStepDistance = ( (float)rand() / 32768.0f * 2.0f - 1.0f ) * mVariance + mDensity;
			step = mStepDistance;
			stepSq = step * step;
		}
	}
	return 1;
}

#pragma optimize( "p", off )
#pragma optimize( "p", on )
void CEmitter::UpdateAngles()
{
	VectorMA( mAngles, (float)theFxHelper.mFrameTime * 0.01f, mAngleDelta, mAngles );

	AnglesToAxis( mAngles, mRefEnt.axis );
}
#pragma optimize( "p", off )

char CEmitter::TypeID()
{
	return 5;
}

void CEmitter::Archive( CFxArchive &archive )
{
	CParticle::Archive( archive );
	FX_AR_FIELD( archive, mOldOrigin );
	FX_AR_FIELD( archive, mOldVelocity );
	FX_AR_FIELD( archive, mLastBoltOrigin );
	FX_AR_FIELD( archive, mOldTime );
	FX_AR_FIELD( archive, mStepDistance );
	FX_AR_FIELD( archive, mAngles );
	FX_AR_FIELD( archive, mAngleDelta );

	/* the emitter's effect handle archives as an int16 index into the per-archive remap table */
	archive.ArchiveEffectID( &mEmitterFxID );

	FX_AR_FIELD( archive, mDensity );
	FX_AR_FIELD( archive, mVariance );

	if ( !mRefEnt.dobj )
		mFlags &= ~FX_ATTACHED_MODEL;
}

CLight::CLight()
{
}

CLight::~CLight()
{
}

bool CLight::Cull()
{
	return theFxHelper.CullSphere( mRefEnt.origin, mRefEnt.radius );
}

void CLight::Draw()
{
	theFxHelper.AddLightToScene( mRefEnt.origin, mRefEnt.radius, mRefEnt.lightingOrigin[0], mRefEnt.lightingOrigin[1], mRefEnt.lightingOrigin[2] );
}

bool CLight::Update()
{
	const orientation_t *orient;

	if ( mTimeStart > theFxHelper.mTime )
		return 0;

	UpdateSize();
	UpdateRGB();

	if ( mBoltFrame.IsValid() )
	{
		orient = mBoltFrame.Get()->GetOrientation();
		if ( !orient )
			return 0;
		OrientationPosToWorldPos( orient, mOrigin1, mRefEnt.origin );
	}
	else
	{
		VectorCopy( mOrigin1, mRefEnt.origin );
	}
	return 1;
}

void CLight::UpdateSize()
{
	int    flags = mFlags;
	int    mode;
	float  perc1 = 1.0f;
	float  mTimeF;
	float perc2   = 1.0f;

	if ( flags & FX_SIZE_LINEAR )
		perc1 = 1.0f - (float)( theFxHelper.mTime - mTimeStart ) / ( mTimeEnd - mTimeStart );

	mode = flags & FX_SIZE_PARM_MASK;
	if ( mode == FX_SIZE_NONLINEAR )
	{
		mTimeF = (float)theFxHelper.mTime;
		if ( theFxHelper.mTime > mSizeParm )
			perc2 = 1.0f - ( mTimeF - mSizeParm )
			           / ( (float)mTimeEnd - mSizeParm );
		if ( flags & FX_SIZE_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}
	else if ( mode == FX_SIZE_WAVE )
	{
		perc1 = cos( (float)( theFxHelper.mTime - mTimeStart ) * mSizeParm ) * perc1;
	}
	else if ( mode == FX_SIZE_CLAMP )
	{
		if ( theFxHelper.mTime < mSizeParm )
			perc2 = ( mSizeParm - (float)theFxHelper.mTime )
			     / ( mSizeParm - (float)mTimeStart );
		else
			perc2 = 0.0f;
		if ( flags & FX_SIZE_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}

	if (flags & FX_SIZE_RAND)
	{
		perc1 = random() * perc1;
	}

	mRefEnt.radius = ( 1.0f - perc1 ) * mSizeEnd + perc1 * mSizeStart;
}

void CLight::UpdateRGB()
{
	int    flags;
	int    mode;
	float perc2;
	float  perc1;
	float  scaleTmp;

	float  rgb[3];

	flags = mFlags;
	perc2 = 1.0f;
	perc1 = 1.0f;

	if ( flags & FX_RGB_LINEAR )
		perc1 = 1.0f - (float)( theFxHelper.mTime - mTimeStart )
		            / ( mTimeEnd - mTimeStart );

	mode = flags & FX_RGB_PARM_MASK;
	if ( mode == FX_RGB_NONLINEAR )
	{
		if ( theFxHelper.mTime > mRGBParm )
		{
			scaleTmp = (float)theFxHelper.mTime;
			perc2 = 1.0f - ( scaleTmp - mRGBParm )
			            / ( (float)mTimeEnd - mRGBParm );
		}
		if ( flags & FX_RGB_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}
	else if ( mode == FX_RGB_WAVE )
	{
		perc1 = cos( (float)( theFxHelper.mTime - mTimeStart ) * mRGBParm ) * perc1;
	}
	else if ( mode == FX_RGB_CLAMP )
	{
		if ((float)theFxHelper.mTime < mRGBParm)
			perc2 = ( mRGBParm - (float)theFxHelper.mTime )
			      / ( mRGBParm - (float)mTimeStart );
		else
			perc2 = 0.0f;
		if ( flags & FX_RGB_LINEAR )
			perc2 = ( perc2 + perc1 ) * 0.5f;
		perc1 = perc2;
	}

	if (flags & FX_RGB_RAND)
	{
		float fraction = random();
		perc1 = fraction * perc1;
	}

	VectorScale( mRGBStart, perc1, rgb );
	perc1 = 1.0f - perc1;
	VectorMA( rgb, perc1, mRGBEnd, mRefEnt.lightingOrigin );
}

char CLight::TypeID()
{
	return 11;
}

void CLight::Archive( CFxArchive &archive )
{
	CEffect::Archive( archive );
	FX_AR_FIELD( archive, mSizeStart );
	FX_AR_FIELD( archive, mSizeEnd );
	FX_AR_FIELD( archive, mSizeParm );
	FX_AR_FIELD( archive, mRGBStart );
	FX_AR_FIELD( archive, mRGBEnd );
	FX_AR_FIELD( archive, mRGBParm );
}

bool CTrail::Cull()
{
	return 0;
}

/* Draws the patch as two triangles; each vertex's color is its rgb scaled
 * by its alpha. */
void CTrail::Draw()
{
	polyVert_t  verts[3];
	vec3_t        color;
	TVert  *pt = mVerts;

	VectorCopy( pt[0].origin, verts[0].xyz );
	VectorCopy( pt[1].origin, verts[1].xyz );
	VectorCopy( pt[3].origin, verts[2].xyz );
	VectorScale( pt[0].curRGB, pt[0].curAlpha, color );
	verts[0].modulate[0] = color[0];
	verts[0].modulate[1] = color[1];
	verts[0].modulate[2] = color[2];
	VectorScale( pt[1].curRGB, pt[1].curAlpha, color );
	verts[1].modulate[0] = color[0];
	verts[1].modulate[1] = color[1];
	verts[1].modulate[2] = color[2];
	VectorScale( pt[3].curRGB, pt[3].curAlpha, color );
	verts[2].modulate[0] = color[0];
	verts[2].modulate[1] = color[1];
	verts[2].modulate[2] = color[2];
	verts[0].st[0] = pt[0].curST[0];
	verts[0].st[1] = pt[0].curST[1];
	verts[1].st[0] = pt[1].curST[0];
	verts[1].st[1] = pt[1].curST[1];
	verts[2].st[0] = pt[3].curST[0];
	verts[2].st[1] = pt[3].curST[1];
	theFxHelper.AddPolyToScene( mShader, 3, verts );

	VectorCopy( pt[3].origin, verts[0].xyz );
	VectorCopy( pt[2].origin, verts[1].xyz );
	VectorCopy( pt[1].origin, verts[2].xyz );
	VectorScale( pt[3].curRGB, pt[3].curAlpha, color );
	verts[0].modulate[0] = color[0];
	verts[0].modulate[1] = color[1];
	verts[0].modulate[2] = color[2];
	VectorScale( pt[2].curRGB, pt[2].curAlpha, color );
	verts[1].modulate[0] = color[0];
	verts[1].modulate[1] = color[1];
	verts[1].modulate[2] = color[2];
	VectorScale( pt[1].curRGB, pt[1].curAlpha, color );
	verts[2].modulate[0] = color[0];
	verts[2].modulate[1] = color[1];
	verts[2].modulate[2] = color[2];
	verts[0].st[0] = pt[3].curST[0];
	verts[0].st[1] = pt[3].curST[1];
	verts[1].st[0] = pt[2].curST[0];
	verts[1].st[1] = pt[2].curST[1];
	verts[2].st[0] = pt[1].curST[0];
	verts[2].st[1] = pt[1].curST[1];
	theFxHelper.AddPolyToScene( mShader, 3, verts );
}

bool CTrail::Update()
{
	int    startTime;
	int    endTime;
	float  perc;
	float  inv;
	float  alpha;
	float  scale;
	int    t;

	startTime = mTimeStart;
	if ( startTime > theFxHelper.mTime )
		return 0;
	endTime = mTimeEnd;
	perc = (float)( endTime - theFxHelper.mTime ) / ( endTime - startTime );
	inv = 1.0f - perc;
	for ( t = 0; t < 4; t++ )
	{
		alpha = inv * mVerts[t].destAlpha + perc * mVerts[t].alpha;
		mVerts[t].curAlpha = alpha;
		if ( alpha < 0.0f )
			mVerts[t].curAlpha = 0.0f;
		mVerts[t].curRGB[0] = ( perc * mVerts[t].rgb[0] ) + inv * mVerts[t].destrgb[0];
		mVerts[t].curRGB[1] = ( perc * mVerts[t].rgb[1] ) + inv * mVerts[t].destrgb[1];
		mVerts[t].curRGB[2] = ( perc * mVerts[t].rgb[2] ) + inv * mVerts[t].destrgb[2];
		scale = ( perc * mVerts[t].ST[0] ) + inv * mVerts[t].destST[0];
		mVerts[t].curST[0] = scale;
		if ( scale > 1.0f )
			mVerts[t].curST[0] = 1.0f;
		mVerts[t].curST[1] = ( perc * mVerts[t].ST[1] ) + inv * mVerts[t].destST[1];
	}
	return 1;
}

char CTrail::TypeID()
{
	return 14;
}

void CTrail::Archive( CFxArchive &archive )
{
	CEffect::Archive( archive );
	FX_AR_FIELD( archive, mVerts );

	if ( archive.reading )
		mShader = archive.ReadShader();
	else
		archive.WriteShader( mShader );
}

CPoly::CPoly()
{
}

CPoly::~CPoly()
{
}

bool CPoly::Cull()
{
	return theFxHelper.CullSphere( mOrigin1, mRefEnt.radius );
}

void CPoly::Draw()
{
	polyVert_t verts[MAX_CPOLY_VERTS];
	int i;

	for ( i = 0; i < mCount; i++ )
	{
		VectorAdd( mOrg[i], mOrigin1, verts[i].xyz );
		verts[i].modulate[0] = mRefEnt.shaderRGBA[0];
		verts[i].modulate[1] = mRefEnt.shaderRGBA[1];
		verts[i].modulate[2] = mRefEnt.shaderRGBA[2];
		verts[i].modulate[3] = mRefEnt.shaderRGBA[3];
		{
			float *st = verts[i].st;
			float *src = mST[i];
			st[0] = src[0];
			st[1] = src[1];
		}
	}
	theFxHelper.AddPolyToScene( mRefEnt.customShader, mCount, verts );
}

/* Rotates the verts about the poly's origin by this frame's share of
 * mRotDelta. */
extern "C" void VectorRotate( vec3_t in, vec3_t matrix[3], vec3_t out );
void CPoly::Rotate()
{
	vec3_t temp[MAX_CPOLY_VERTS];
	vec3_t rot[3];
	float  ft, ft2, rad;
	float  cosX, cosZ, sinX, sinZ;
	int    i;

	/* rotate around Z (yaw) ... */
	ft  = (float)theFxHelper.mFrameTime;
	rad = (float)( ( ( ft * mRotDelta[1] * 0.01f ) * M_PI ) / 180.0f );
	SinCos( rad, &sinZ, &cosZ );
	/* ... then around X (pitch) */
	ft2  = (float)theFxHelper.mFrameTime;
	rad = (float)( ( ( ft2 * mRotDelta[0] * 0.01f ) * M_PI ) / 180.0f );
	SinCos( rad, &sinX, &cosX );

	rot[0][0] = cosZ;
	rot[1][0] = -sinZ;
	rot[2][0] = 0;
	rot[0][1] = cosX * sinZ;
	rot[1][1] = cosX * cosZ;
	rot[2][1] = -sinX;
	rot[0][2] = sinX * sinZ;
	rot[1][2] = sinX * cosZ;
	rot[2][2] = cosX;

	/* multiply the rotation matrix by each of the offset verts to get their new position */
	for ( i = 0; i < mCount; i++ )
	{
		VectorRotate( mOrg[i], rot, temp[i] );
		VectorCopy( temp[i], mOrg[i] );
	}
}

bool CPoly::Update()
{
	float oldX;
	float oldY;
	float oldZ;

	if ( mTimeStart > theFxHelper.mTime )
		return 0;
	UpdateRGB();
	UpdateAlpha();
	if ( theFxHelper.mTime > mTimeStamp )
	{
		oldX = mOrigin1[0];
		oldY = mOrigin1[1];
		oldZ = mOrigin1[2];
		if ( UpdateOrigin() == false )
			return 0;
		Rotate();
		/* not moving: damp the spin */
		if ( oldX == mOrigin1[0] && oldY == mOrigin1[1] && oldZ == mOrigin1[2] )
		{
			mRotDelta[0] = (1.0f - theFxHelper.mFrameTime * ( 0.65f * 0.01f )) * mRotDelta[0];
			mRotDelta[1] = (1.0f - theFxHelper.mFrameTime * ( 0.65f * 0.01f )) * mRotDelta[1];
			mRotDelta[2] = (1.0f - theFxHelper.mFrameTime * ( 0.65f * 0.01f )) * mRotDelta[2];
		}
	}
	return 1;
}

/* Recenter the points on their midpoint (kept as the origin for physics)
 * and record the bounding radius. */
void CPoly::PolyInit()
{
	int   i;
	float dist;
	float maxDist;

	if ( mCount < 3 )
		return;

	float org[3] = { 0, 0, 0 };
	for ( i = 0; i < mCount; i++ )
		VectorAdd( org, mOrg[i], org );

	VectorScale( org, 1.0f / mCount, org );
	VectorCopy( org, mOrigin1 );

	maxDist = 0.0f;
	for ( i = 0; i < mCount; i++ )
	{
		VectorSubtract( mOrg[i], mOrigin1, mOrg[i] );
		dist = DotProduct( mOrg[i], mOrg[i] );
		if ( maxDist < dist )
			maxDist = dist;
	}
	mRefEnt.radius = sqrt( maxDist );
}

char CPoly::TypeID()
{
	return 15;
}

void CPoly::Archive( CFxArchive &archive )
{
	CParticle::Archive( archive );
	FX_AR_FIELD( archive, mCount );
	FX_AR_FIELD( archive, mRotDelta );
	FX_AR_FIELD( archive, mTimeStamp );
	FX_AR_FIELD( archive, mOrg );
	FX_AR_FIELD( archive, mST );
}

bool CFlash::Update()
{
	UpdateRGB();
	return 1;
}

void CFlash::Init()
{
	float dis;
	float mod;
	float scale;
	float dif[3];

	/* Fade this light by distance from and angle to the view point. */
	VectorSubtract( mOrigin1, theFxHelper.mCamera.origin, dif );
	dis = VectorNormalize(dif);
	mod = theFxHelper.mCamera.planes[0].normal[2] * dif[2] + theFxHelper.mCamera.planes[0].normal[1] * dif[1] + theFxHelper.mCamera.planes[0].normal[0] * dif[0];
	if ( dis > 600.0f || ( mod < 0.5f && dis > 100.0f ) )
		mod = 0.0f;
	else if ( mod < 0.5f && dis <= 100.0f )
		mod = mod + 1.1f;
	scale = mod * (1.0f - dis * dis / ( 600.0f * 600.0f ));
	VectorScale( mRGBStart, scale, mRGBStart );
	VectorScale( mRGBEnd, scale, mRGBEnd );
}

void CFlash::Draw()
{
	int     i;
	double  g255;
	__int64 gByte;
	double  b255;

	mRefEnt.reType = RT_SPRITE;

	/* clamp the RGB color to [0,1] */
	for ( i = 0; i < 3; i++ )
	{
		if ( mRefEnt.lightingOrigin[i] > 1.0f )
			mRefEnt.lightingOrigin[i] = 1.0f;
		else if ( mRefEnt.lightingOrigin[i] < 0.0f )
			mRefEnt.lightingOrigin[i] = 0.0f;
	}

	/* pack the clamped color into the byte RGBA */
	mRefEnt.shaderRGBA[0] = mRefEnt.lightingOrigin[0] * 255.0f;
	mRefEnt.shaderRGBA[1] = mRefEnt.lightingOrigin[1] * 255.0f;
	mRefEnt.shaderRGBA[2] = mRefEnt.lightingOrigin[2] * 255.0f;
	mRefEnt.shaderRGBA[3] = 255;

	/* place the sprite 8 units in front of the view point */
	VectorCopy( theFxHelper.mCamera.origin, mRefEnt.origin );
	VectorMA( mRefEnt.origin, 8.0f, theFxHelper.mCamera.planes[0].normal, mRefEnt.origin );
	mRefEnt.radius = 12.0f;
	mRefEnt.backlerp = 12.0f;
	theFxHelper.AddFxToScene( &mRefEnt );
}

char CFlash::TypeID()
{
	return 13;
}

void CFlash::Archive( CFxArchive &archive )
{
	CLight::Archive( archive );
}

void CEffect::SetTimeStart( int time )
{
	mTimeStart = time;
	mRefEnt.shaderTime = time * 0.001f;   /* seconds */
}
