#include <math.h>

#if !defined(FX_SCHEDULER_H_INC)
	#include "FxScheduler.h"
#endif

#include "Fxexport.h"

// the cgame exports the effects code calls (the two cgames number them differently)
#ifdef SINGLEPLAYER
#define FX_CG_DOBJ_CALC_BONE            10
#define FX_CG_GET_DOBJ_ORIENTATION      11
#define FX_CG_IMPACT_MARK               13
#else
#define FX_CG_DOBJ_CALC_BONE            11
#define FX_CG_GET_DOBJ_ORIENTATION      12
#define FX_CG_IMPACT_MARK               14
#endif

#define PI      3.14159f

vec3_t WHITE = {1.0f, 1.0f, 1.0f};


/* One slot of the effect table, effectList. */
struct SEffectList
{
	CEffect       *mEffect;
	int            mKillTime;
	SEffectList   *mNext;               /* the free list */
};

extern "C" {
SEffectList effectList[MAX_EFFECTS];
SFxHelper theFxHelper;
}
int activeFx;
int drawnFx;
int fxInitialized;
SEffectList *nextValidEffect;

inline void CParticle::SetShader( int shader )
{
	mRefEnt.customShader = shader;
}

inline void CParticle::SetVel( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mVel );
	}
	else
	{
		VectorClear( mVel );
	}
}

inline void CParticle::SetAccel( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mAccel );
	}
	else
	{
		VectorClear( mAccel );
	}
}

inline void CParticle::SetSizeStart( float value )
{
	mSizeStart = value;
}

inline void CParticle::SetSizeEnd( float value )
{
	mSizeEnd = value;
}

inline void CParticle::SetSizeParm( float value )
{
	mSizeParm = value;
}

inline void CParticle::SetSize2Start( float value )
{
	mSize2Start = value;
}

inline void CParticle::SetSize2End( float value )
{
	mSize2End = value;
}

inline void CParticle::SetSize2Parm( float value )
{
	mSize2Parm = value;
}

inline void CParticle::SetRGBStart( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mRGBStart );
	}
	else
	{
		VectorClear( mRGBStart );
	}
}

inline void CParticle::SetRGBEnd( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mRGBEnd );
	}
	else
	{
		VectorClear( mRGBEnd );
	}
}

inline void CParticle::SetRGBParm( float value )
{
	mRGBParm = value;
}

inline void CParticle::SetAlphaStart( float value )
{
	mAlphaStart = value;
}

inline void CParticle::SetAlphaEnd( float value )
{
	mAlphaEnd = value;
}

inline void CParticle::SetAlphaParm( float value )
{
	mAlphaParm = value;
}

inline void CParticle::SetRotation( float value )
{
	mRefEnt.rotation = value;
}

inline void CParticle::SetRotationDelta( float value )
{
	mRotationDelta = value;
}

inline void CParticle::SetElasticity( float value )
{
	mElasticity = value;
}

void *CParticle::operator new( unsigned int elemSize )
{
	return gmMemMgr.Alloc( elemSize );
}

inline void CLine::SetOrigin2( const float *origin )
{
	VectorCopy( origin, mOrigin2 );
}

void *CLine::operator new( unsigned int elemSize )
{
	return gmMemMgr.Alloc( elemSize );
}

inline void CElectricity::SetChaos( float value )
{
	mChaos = value;
}

void *CElectricity::operator new( unsigned int elemSize )
{
	return gmMemMgr.Alloc( elemSize );
}

inline void COrientedParticle::SetNormal( const float *normal )
{
	VectorCopy( normal, mNormal );
}

void *COrientedParticle::operator new( unsigned int elemSize )
{
	return gmMemMgr.Alloc( elemSize );
}

inline void CTail::SetLengthStart( float value )
{
	mLengthStart = value;
}

inline void CTail::SetLengthEnd( float value )
{
	mLengthEnd = value;
}

inline void CTail::SetLengthParm( float value )
{
	mLengthParm = value;
}

void *CTail::operator new( unsigned int elemSize )
{
	return gmMemMgr.Alloc( elemSize );
}

inline void CCylinder::SetSize2Start( float value )
{
	mSize2Start = value;
}

inline void CCylinder::SetSize2End( float value )
{
	mSize2End = value;
}

inline void CCylinder::SetSize2Parm( float value )
{
	mSize2Parm = value;
}

inline void CCylinder::SetNormal( const float *normal )
{
	VectorCopy( normal, mRefEnt.axis[0] );
}

void *CCylinder::operator new( unsigned int elemSize )
{
	return gmMemMgr.Alloc( elemSize );
}

inline void CEmitter::SetModel( DObj *model )
{
	mRefEnt.dobj = model;
}

inline void CEmitter::SetAngles( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mAngles );
	}
	else
	{
		VectorClear( mAngles );
	}
}

inline void CEmitter::SetAngleDelta( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mAngleDelta );
	}
	else
	{
		VectorClear( mAngleDelta );
	}
}

inline void CEmitter::SetEmitterFxID( int fxId )
{
	mEmitterFxID = fxId;
}

inline void CEmitter::SetDensity( float value )
{
	mDensity = value;
}

inline void CEmitter::SetVariance( float value )
{
	mVariance = value;
}

inline void CEmitter::SetOldTime( int msec )
{
	mOldTime = msec;
}

inline void CEmitter::SetLastOrg( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mOldOrigin );
	}
	else
	{
		VectorClear( mOldOrigin );
	}
}

inline void CEmitter::SetLastVel( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mOldVelocity );
	}
	else
	{
		VectorClear( mOldVelocity );
	}
}

inline void CEmitter::SetLastBoltOrg( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mLastBoltOrigin );
	}
	else
	{
		VectorClear( mLastBoltOrigin );
	}
}

inline void CEmitter::SetLightingOrigin( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mRefEnt.lightingOrigin );
		mRefEnt.renderfx |= RF_LIGHTING_ORIGIN;
	}
}

void *CEmitter::operator new( unsigned int elemSize )
{
	return gmMemMgr.Alloc( elemSize );
}

inline void CPoly::SetNumVerts( int numVerts )
{
	mCount = numVerts;
}

inline void CPoly::SetRot( const float *vec )
{
	if ( vec )
	{
		VectorCopy( vec, mRotDelta );
	}
	else
	{
		VectorClear( mRotDelta );
	}
}

inline void CPoly::SetMotionTimeStamp( int msec )
{
	mTimeStamp = msec + theFxHelper.mTime;
}

void *CPoly::operator new( unsigned int elemSize )
{
	return gmMemMgr.Alloc( elemSize );
}

/* The archive's current offset into its buffer. */
int FX_ArchivePos( CFxArchive *ar )
{
	return ar->pos;
}

int CFxScheduler::NumScheduledFx()
{
	return mFxSchedule.size();
}

char FX_Free( bool templates )
{
	int i;

	delete effectList[0].mEffect;
	effectList[0].mEffect = 0;
	nextValidEffect = effectList;

	for ( i = 1; i < MAX_EFFECTS; i++ )
	{
		delete effectList[i].mEffect;
		effectList[i].mEffect = 0;
		effectList[i - 1].mNext = &effectList[i];
	}
	effectList[MAX_EFFECTS - 1].mNext = 0;
	activeFx = 0;
	CFxModel::Clean();
	theFxScheduler.Clean( templates );
	return 1;
}

void FX_Stop()
{
	int i;

	for ( i = 0; i < MAX_EFFECTS; i++ )
	{
		delete effectList[i].mEffect;
		effectList[i].mEffect = 0;
	}
	activeFx = 0;
	theFxScheduler.Clean( false );
}

#pragma optimize( "p", on )
bool FX_GetBoneOrientation( const SFxBoltInfo *bolt, orientation_t *out )
{
	DObj *dobj;
	const DObjSkelMat *boneMat;
	float originZ;
	float entOrigin[3];
	float entAxis[9];
	float fxDebugScale;
	float fxDebugEnd[3];

	/* the entity's origin and axis */
	VM_Call(cgvm, FX_CG_GET_DOBJ_ORIENTATION, bolt->dobjHandle, entOrigin, entAxis);
	if ( bolt->boneIndex < 0 )
	{
		/* No bone attached: copy the entity orientation straight through. */
		out->origin[0] = entOrigin[0];
		out->origin[1] = entOrigin[1];
		out->origin[2] = entOrigin[2];
		out->axis[0][0] = entAxis[0];
		out->axis[0][1] = entAxis[1];
		out->axis[0][2] = entAxis[2];
		out->axis[1][0] = entAxis[3];
		out->axis[1][1] = entAxis[4];
		out->axis[1][2] = entAxis[5];
		out->axis[2][0] = entAxis[6];
		out->axis[2][1] = entAxis[7];
		out->axis[2][2] = entAxis[8];
		return 1;
	}

	dobj = Com_GetClientDObj( bolt->dobjHandle );
	if ( !dobj )
		return 0;
	if ( bolt->boneIndex >= dobj->numBones )
		return 0;

	VM_Call(cgvm, FX_CG_DOBJ_CALC_BONE, bolt->dobjHandle, bolt->boneIndex);
	boneMat = &dobj->skel->mat[dobj->matOffset[0] + bolt->boneIndex];
	/* Rotate the bone axis/translation by the entity axis and add the origin. */
	out->axis[0][0] = entAxis[6] * boneMat->axis[0][2] + entAxis[3] * boneMat->axis[0][1] + entAxis[0] * boneMat->axis[0][0];
	out->axis[0][1] = entAxis[7] * boneMat->axis[0][2] + entAxis[4] * boneMat->axis[0][1] + entAxis[1] * boneMat->axis[0][0];
	out->axis[0][2] = entAxis[8] * boneMat->axis[0][2] + entAxis[5] * boneMat->axis[0][1] + entAxis[2] * boneMat->axis[0][0];
	out->axis[1][0] = entAxis[0] * boneMat->axis[1][0] + entAxis[6] * boneMat->axis[1][2] + entAxis[3] * boneMat->axis[1][1];
	out->axis[1][1] = entAxis[1] * boneMat->axis[1][0] + entAxis[7] * boneMat->axis[1][2] + entAxis[4] * boneMat->axis[1][1];
	out->axis[1][2] = entAxis[2] * boneMat->axis[1][0] + entAxis[8] * boneMat->axis[1][2] + entAxis[5] * boneMat->axis[1][1];
	out->axis[2][0] = entAxis[0] * boneMat->axis[2][0] + entAxis[6] * boneMat->axis[2][2] + entAxis[3] * boneMat->axis[2][1];
	out->axis[2][1] = entAxis[1] * boneMat->axis[2][0] + entAxis[7] * boneMat->axis[2][2] + entAxis[4] * boneMat->axis[2][1];
	out->axis[2][2] = entAxis[2] * boneMat->axis[2][0] + entAxis[8] * boneMat->axis[2][2] + entAxis[5] * boneMat->axis[2][1];
	out->origin[0] = entAxis[0] * boneMat->origin[0] + entAxis[6] * boneMat->origin[2] + entAxis[3] * boneMat->origin[1] + entOrigin[0];
	out->origin[1] = entAxis[1] * boneMat->origin[0] + entAxis[7] * boneMat->origin[2] + entAxis[4] * boneMat->origin[1] + entOrigin[1];
	originZ = entAxis[2] * boneMat->origin[0] + entAxis[8] * boneMat->origin[2] + entAxis[5] * boneMat->origin[1] + entOrigin[2];
	out->origin[2] = originZ;
	if ( fx_debugBolt->integer )
	{
		fxDebugScale = fx_debugBolt->integer;

		fxDebugEnd[0] = fxDebugScale * out->axis[0][0] + out->origin[0];
		fxDebugEnd[1] = fxDebugScale * out->axis[0][1] + out->origin[1];
		fxDebugEnd[2] = fxDebugScale * out->axis[0][2] + originZ;
		CL_AddDebugLine( out->origin, fxDebugEnd, colorRed, 1, 0, 0 );

		fxDebugScale = fx_debugBolt->integer;
		fxDebugEnd[0] = fxDebugScale * out->axis[1][0] + out->origin[0];
		fxDebugEnd[1] = fxDebugScale * out->axis[1][1] + out->origin[1];
		fxDebugEnd[2] = fxDebugScale * out->axis[1][2] + out->origin[2];
		CL_AddDebugLine( out->origin, fxDebugEnd, colorGreen, 1, 0, 0 );

		fxDebugScale = fx_debugBolt->integer;
		fxDebugEnd[0] = fxDebugScale * out->axis[2][0] + out->origin[0];
		fxDebugEnd[1] = fxDebugScale * out->axis[2][1] + out->origin[1];
		fxDebugEnd[2] = fxDebugScale * out->axis[2][2] + out->origin[2];
		CL_AddDebugLine( out->origin, fxDebugEnd, colorBlue, 1, 0, 0 );
	}
	return 1;
}

#pragma optimize( "p", off )

int FX_Init()
{
	int i;

	if ( !fxInitialized )
	{
		fxInitialized = 1;
		for ( i = 0; i < MAX_EFFECTS; i++ )
			effectList[i].mEffect = 0;
	}
	FX_Free( 1 );
	theFxHelper.Init();
	return 1;
}

void FX_FreeMember( SEffectList *obj )
{
	obj->mEffect->Die();
	delete obj->mEffect;
	obj->mEffect = 0;

	/* may as well mark this to be used next */
	obj->mNext = nextValidEffect;
	nextValidEffect = obj;
	activeFx--;
}

SEffectList *FX_GetValidEffect()
{
	SEffectList *ef;

	if ( !nextValidEffect )
	{
		/* out of slots: recycle the first one */
		if ( com_statmon->integer )
			StatMon_Warning( 7, 3000, "gfx/2d/warning@maxeffects.jpg" );
		FX_FreeMember( &effectList[0] );
		nextValidEffect = 0;
		return &effectList[0];
	}

	ef = nextValidEffect;
	if ( !ef->mEffect )
	{
		nextValidEffect = ef->mNext;
		return ef;
	}
	return 0;
}

int FX_ActiveFx()
{
	return ( activeFx > 0 ) || ( theFxScheduler.NumScheduledFx() > 0 );
}

/*
 * Saves the effects system into buffer: the helper's times, the scheduler,
 * then a (type, kill time, data) record for every active effect, ended by a
 * zero type.  Returns the number of bytes written.
 */
int FX_Save( unsigned char *buffer, int size )
{
	CFxArchive    ar;
	SEffectList *ef;
	int          i;

	ar.BeginWriting( buffer, size );
	theFxHelper.Archive( ar );
	theFxScheduler.Archive( ar );

	for ( i = 0, ef = effectList; i < MAX_EFFECTS; i++, ef++ )
	{
		if ( ef->mEffect )
		{
			ar.WriteByte( ef->mEffect->TypeID() );
			ar.WriteInt( ef->mKillTime );
			ef->mEffect->Archive( ar );
		}
	}
	ar.WriteByte( 0 );
	return ar.pos;
}

/* Restores what FX_Save wrote: each record creates its primitive again and
 * loads it.  Returns the number of bytes read. */
int FX_Restore( unsigned char *buffer, int size )
{
	CFxArchive     ar;
	unsigned char typeTag;    /* record type, 0 ends the list */
	SEffectList  *ef;
	int           i;
	int           type;

	CFxArchive__ctor( &ar );

	FX_Free( 0 );

	ar.BeginReading( buffer, size );

	nextValidEffect = 0;
	theFxHelper.Archive( ar );
	theFxScheduler.Archive( ar );

	for ( i = 0, ef = effectList; i < MAX_EFFECTS; i++, ef++ )
	{
		typeTag = ar.ReadByte();
		type = typeTag;
		if ( !type )
		{
			nextValidEffect = &effectList[i];
			return ar.pos;
		}
		ef->mKillTime = ar.ReadInt();
		switch ( type )
		{
			case 1:
				ef->mEffect = new CParticle;
				break;
			case 2:
				ef->mEffect = new CLine;
				break;
			case 3:
				ef->mEffect = new CTail;
				break;
			case 4:
				ef->mEffect = new CCylinder;
				break;
			case 5:
				ef->mEffect = new CEmitter;
				break;
			case 8:
				ef->mEffect = new COrientedParticle;
				break;
			case 9:
				ef->mEffect = new CElectricity;
				break;
			case 11:
				ef->mEffect = new CLight;
				break;
			case 13:
				ef->mEffect = new CFlash;
				break;
			case 14:
				ef->mEffect = new CTrail;
				break;
			case 15:
				ef->mEffect = new CPoly;
				break;
			default:
				ef->mEffect = 0;
				ef->mKillTime = 0;
				continue;
		}
		ef->mEffect->Archive( ar );
	}
	return ar.pos;
}

void FX_Add()
{
	SEffectList *ef;
	int          i;

	drawnFx = 0;
	for ( i = 0, ef = effectList; i < MAX_EFFECTS; i++, ef++ )
	{
		if ( !ef->mEffect )
			continue;
		if ( theFxHelper.mTime > ef->mKillTime )
		{
			/* clean up old effects, calling any death effects as needed */
			ef->mEffect->ClearFlags( FX_KILL_ON_IMPACT );
			FX_FreeMember( ef );
		}
		else if ( theFxHelper.mFrameTime > 0 && !ef->mEffect->Update() )
		{
			/* we've been marked for death */
			FX_FreeMember( ef );
		}
		else if ( fx_draw->integer && ( !fx_cull->integer || !ef->mEffect->Cull() ) )
		{
			drawnFx++;
			ef->mEffect->Draw();
		}
	}
	if ( fx_debug->integer )
	{
		theFxHelper.Print( "Active    FX: %i\n", activeFx );
		theFxHelper.Print( "Drawn     FX: %i\n", drawnFx );
		theFxHelper.Print( "Scheduled FX: %i\n", theFxScheduler.NumScheduledFx() );
	}
}

void FX_AddPrimitive( CEffect **pEffect, int killTime )
{
	SEffectList *item;

	item = FX_GetValidEffect();
	item->mEffect = *pEffect;
	item->mKillTime = killTime + theFxHelper.mTime;
	activeFx++;

	/* set early effect properties */
	( *pEffect )->SetTimeStart( theFxHelper.mTime );
	(*pEffect)->SetTimeEnd( killTime + theFxHelper.mTime );
}

CParticle *FX_AddParticle(
		CFxBoltFramePtr &bolt,
		vec3_t org,
		vec3_t vel,
		vec3_t accel,
		bool useSize2,
		float size1,
		float size2,
		float sizeParm,
		float size2Start,
		float size2End,
		float size2Parm,
		float alpha1,
		float alpha2,
		float alphaParm,
		vec3_t sRGB,
		vec3_t eRGB,
		float rgbParm,
		float rotation,
		float rotationDelta,
		vec3_t min,
		vec3_t max,
		float elasticity,
		int deathID,
		int impactID,
		int killTime,
		int shader,
		int flags )
{
	CParticle   *fx;
	const orientation_t *boltOrient;
	float        sizeWave;
	float        sizeRate;
	float        worldPos[3];
	float        dir0[3];
	float        dir1[3];

	if ( theFxHelper.mFrameTime < 1 )
		return 0;
	fx = new CParticle;
	if ( fx )
	{
		fx->mBoltFrame = bolt;

		if ( bolt.IsValid() )
		{
			boltOrient = bolt.Get()->GetOrientation();
			OrientationPosFromWorldPos( boltOrient, org, worldPos );
			OrientationDirFromWorldDir( boltOrient, vel, dir0 );
			OrientationDirFromWorldDir( boltOrient, accel, dir1 );
			fx->SetOrigin1( worldPos );
			fx->SetVel( dir0 );
			fx->SetAccel( dir1 );
		}
		else
		{
			fx->SetOrigin1( org );
			fx->SetVel( vel );
			fx->SetAccel( accel );
		}

		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );

		if ( ( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		else if ( flags & FX_RGB_PARM_MASK )
			fx->SetRGBParm( (float)killTime * rgbParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );
		if ( ( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		else if ( flags & FX_ALPHA_PARM_MASK )
			fx->SetAlphaParm( (float)killTime * alphaParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );
		if ( ( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			sizeWave = sizeParm * PI * 0.001f;
			fx->SetSizeParm( sizeWave );
			if ( !useSize2 )
				fx->SetSize2Parm( sizeWave );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			sizeRate = (float)killTime * sizeParm * 0.01f;
			fx->SetSizeParm( (float)theFxHelper.mTime + sizeRate );
			if ( !useSize2 )
				fx->SetSize2Parm( (float)theFxHelper.mTime + sizeRate );
		}
		if ( useSize2 )
		{
			fx->SetSize2Start( size2Start );
			fx->SetSize2End( size2End );
			if ( ( flags & FX_SIZE2_PARM_MASK ) == FX_SIZE_WAVE )
				fx->SetSize2Parm( size2Parm * PI * 0.001f );
			else if ( flags & FX_SIZE2_PARM_MASK )
				fx->SetSize2Parm( (float)killTime * size2Parm * 0.01f + (float)theFxHelper.mTime );
		}
		else
		{
			/* size2 follows size: copy the size parm-mode bits into the size2 field */
			flags &= ~0x000F0000;
			flags |= ( flags & 0xF00 ) << 8;
			fx->SetSize2Start( size1 );
			fx->SetSize2End( size2 );
		}
		fx->SetFlags( flags );
		fx->SetShader( shader );
		fx->SetRotation( rotation );
		fx->SetRotationDelta( rotationDelta );
		fx->SetElasticity( elasticity );
		fx->SetMin( min );
		fx->SetMax( max );
		fx->SetDeathFxID( deathID );
		fx->SetImpactFxID( impactID );
		FX_AddPrimitive( (CEffect **)&fx, killTime );
	}
	return fx;
}

CLine *FX_AddLine(
		CFxBoltFramePtr &bolt,
		vec3_t start,
		vec3_t end,
		float size1,
		float size2,
		float sizeParm,
		float alpha1,
		float alpha2,
		float alphaParm,
		vec3_t sRGB,
		vec3_t eRGB,
		float rgbParm,
		int killTime,
		int shader,
		int flags)
{
	CLine *fx;
	const orientation_t *boltOrient;
	float        worldPos[3];
	float        endPos[3];

	if ( theFxHelper.mFrameTime < 1 )
		return 0;
	fx = new CLine;
	if ( fx )
	{
		fx->mBoltFrame = bolt;

		if ( bolt.IsValid() )
		{
			boltOrient = bolt.Get()->GetOrientation();
			OrientationPosFromWorldPos( boltOrient, start, worldPos );
			OrientationPosFromWorldPos( boltOrient, end, endPos );
			fx->SetOrigin1( worldPos );
			fx->SetOrigin2( endPos );
		}
		else
		{
			fx->SetOrigin1( start );
			fx->SetOrigin2( end );
		}

		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );

		if ( ( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		else if ( flags & FX_RGB_PARM_MASK )
			fx->SetRGBParm( (float)killTime * rgbParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );
		if ( ( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		else if ( flags & FX_ALPHA_PARM_MASK )
			fx->SetAlphaParm( (float)killTime * alphaParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );
		if ( ( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		else if ( flags & FX_SIZE_PARM_MASK )
			fx->SetSizeParm( (float)killTime * sizeParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetShader( shader );
		fx->SetFlags( flags );
		fx->SetSTScale( 1.0f, 1.0f );
		FX_AddPrimitive( (CEffect **)&fx, killTime );
	}
	return fx;
}

CElectricity *FX_AddElectricity(
		CFxBoltFramePtr &bolt,
		vec3_t start,
		vec3_t end,
		float size1,
		float size2,
		float sizeParm,
		float alpha1,
		float alpha2,
		float alphaParm,
		vec3_t sRGB,
		vec3_t eRGB,
		float rgbParm,
		float chaos,
		int killTime,
		int shader,
		int flags)
{
	CElectricity *fx;
	const orientation_t *boltOrient;
	float        worldPos[3];
	float        endPos[3];

	if ( theFxHelper.mFrameTime < 1 )
		return 0;
	fx = new CElectricity;
	if ( fx )
	{
		fx->mBoltFrame = bolt;

		if ( bolt.IsValid() )
		{
			boltOrient = bolt.Get()->GetOrientation();
			OrientationPosFromWorldPos( boltOrient, start, worldPos );
			OrientationPosFromWorldPos( boltOrient, end, endPos );
			fx->SetOrigin1( worldPos );
			fx->SetOrigin1( endPos );
		}
		else
		{
			fx->SetOrigin1( start );
			fx->SetOrigin2( end );
		}

		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );

		if ( ( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		else if ( flags & FX_RGB_PARM_MASK )
			fx->SetRGBParm( (float)killTime * rgbParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );
		if ( ( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		else if ( flags & FX_ALPHA_PARM_MASK )
			fx->SetAlphaParm( (float)killTime * alphaParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );
		if ( ( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		else if ( flags & FX_SIZE_PARM_MASK )
			fx->SetSizeParm( (float)killTime * sizeParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetShader( shader );
		fx->SetFlags( flags );
		fx->SetChaos( chaos );
		fx->SetSTScale( 1.0f, 1.0f );
		FX_AddPrimitive( (CEffect **)&fx, killTime );
		fx->Initialize();
	}
	return fx;
}

CTail *FX_AddTail(
		CFxBoltFramePtr &bolt,
		vec3_t org,
		vec3_t vel,
		vec3_t accel,
		float size1,
		float size2,
		float sizeParm,
		float length1,
		float length2,
		float lengthParm,
		float alpha1,
		float alpha2,
		float alphaParm,
		vec3_t sRGB,
		vec3_t eRGB,
		float rgbParm,
		vec3_t min,
		vec3_t max,
		float elasticity,
		int deathID,
		int impactID,
		int killTime,
		int shader,
		int flags)
{
	CTail *fx;
	const orientation_t *boltOrient;
	float        worldPos[3];
	float        dir0[3];
	float        dir1[3];

	if ( theFxHelper.mFrameTime < 1 )
		return 0;
	fx = new CTail;
	if ( fx )
	{
		fx->mBoltFrame = bolt;

		if ( bolt.IsValid() )
		{
			boltOrient = bolt.Get()->GetOrientation();
			OrientationPosFromWorldPos( boltOrient, org, worldPos );
			OrientationDirFromWorldDir( boltOrient, vel, dir0 );
			OrientationDirFromWorldDir( boltOrient, accel, dir1 );
			fx->SetOrigin1( worldPos );
			fx->SetVel( dir0 );
			fx->SetAccel( dir1 );
		}
		else
		{
			fx->SetOrigin1( org );
			fx->SetVel( vel );
			fx->SetAccel( accel );
		}

		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );

		if ( ( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		else if ( flags & FX_RGB_PARM_MASK )
			fx->SetRGBParm( (float)killTime * rgbParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );
		if ( ( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		else if ( flags & FX_ALPHA_PARM_MASK )
			fx->SetAlphaParm( (float)killTime * alphaParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );
		if ( ( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		else if ( flags & FX_SIZE_PARM_MASK )
			fx->SetSizeParm( (float)killTime * sizeParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetLengthStart( length1 );
		fx->SetLengthEnd( length2 );
		if ( ( flags & FX_LENGTH_PARM_MASK ) == FX_LENGTH_WAVE )
			fx->SetLengthParm( lengthParm * PI * 0.001f );
		else if ( flags & FX_LENGTH_PARM_MASK )
			fx->SetLengthParm( (float)killTime * lengthParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetFlags( flags );
		fx->SetShader( shader );
		fx->SetElasticity( elasticity );
		fx->SetMin( min );
		fx->SetMax( max );
		fx->SetSTScale( 1.0f, 1.0f );
		fx->SetDeathFxID( deathID );
		fx->SetImpactFxID( impactID );
		FX_AddPrimitive( (CEffect **)&fx, killTime );
	}
	return fx;
}

CCylinder *FX_AddCylinder(
		CFxBoltFramePtr &bolt,
		vec3_t start,
		vec3_t normal,
		float size1s,
		float size1e,
		float size1Parm,
		float size2s,
		float size2e,
		float size2Parm,
		float length1,
		float length2,
		float lengthParm,
		float alpha1,
		float alpha2,
		float alphaParm,
		vec3_t rgb1,
		vec3_t rgb2,
		float rgbParm,
		int killTime,
		int shader,
		int flags)
{
	CCylinder *fx;
	const orientation_t *boltOrient;
	float        worldPos[3];
	float        axis[3];

	if ( theFxHelper.mFrameTime < 1 )
		return 0;
	fx = new CCylinder;
	if ( fx )
	{
		fx->mBoltFrame = bolt;

		if ( bolt.IsValid() )
		{
			boltOrient = bolt.Get()->GetOrientation();
			OrientationPosFromWorldPos( boltOrient, start, worldPos );
			OrientationDirFromWorldDir( boltOrient, normal, axis );
			fx->SetOrigin1( worldPos );
			fx->SetNormal( axis );
		}
		else
		{
			fx->SetOrigin1( start );
			fx->SetNormal( normal );
		}

		fx->SetRGBStart( rgb1 );
		fx->SetRGBEnd( rgb2 );

		if ( ( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		else if ( flags & FX_RGB_PARM_MASK )
			fx->SetRGBParm( (float)killTime * rgbParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetSizeStart( size1s );
		fx->SetSizeEnd( size1e );
		if ( ( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
			fx->SetSizeParm( size1Parm * PI * 0.001f );
		else if ( flags & FX_SIZE_PARM_MASK )
			fx->SetSizeParm( (float)killTime * size1Parm * 0.01f + (float)theFxHelper.mTime );

		fx->SetSize2Start( size2s );
		fx->SetSize2End( size2e );
		if ( ( flags & FX_SIZE2_PARM_MASK ) == FX_SIZE2_WAVE )
			fx->SetSize2Parm( size2Parm * PI * 0.001f );
		else if ( flags & FX_SIZE2_PARM_MASK )
			fx->SetSize2Parm( (float)killTime * size2Parm * 0.01f + (float)theFxHelper.mTime );

		fx->SetLengthStart( length1 );
		fx->SetLengthEnd( length2 );
		if ( ( flags & FX_LENGTH_PARM_MASK ) == FX_LENGTH_WAVE )
			fx->SetLengthParm( lengthParm * PI * 0.001f );
		else if ( flags & FX_LENGTH_PARM_MASK )
			fx->SetLengthParm( (float)killTime * lengthParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );
		if ( ( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		else if ( flags & FX_ALPHA_PARM_MASK )
			fx->SetAlphaParm( (float)killTime * alphaParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetShader( shader );
		fx->SetFlags( flags );
		FX_AddPrimitive( (CEffect **)&fx, killTime );
	}
	return fx;
}

CEmitter *FX_AddEmitter(
		CFxBoltFramePtr &bolt,
		vec3_t org,
		vec3_t vel,
		vec3_t accel,
		float size1,
		float size2,
		float sizeParm,
		float alpha1,
		float alpha2,
		float alphaParm,
		vec3_t rgb1,
		vec3_t rgb2,
		float rgbParm,
		vec3_t angs,
		vec3_t deltaAngs,
		vec3_t min,
		vec3_t max,
		float elasticity,
		int deathID,
		int impactID,
		int emitterID,
		float density,
		float variance,
		int killTime,
		DObj *model,
		int flags)
{
	CEmitter *fx;
	const orientation_t *boltOrient;
	float        worldPos[3];
	float        dir0[3];
	float        dir1[3];

	if ( theFxHelper.mFrameTime < 1 )
		return 0;
	fx = new CEmitter;
	if ( fx )
	{
		fx->mBoltFrame = bolt;

		if ( bolt.IsValid() )
		{
			boltOrient = bolt.Get()->GetOrientation();
			OrientationPosFromWorldPos( boltOrient, org, worldPos );
			OrientationDirFromWorldDir( boltOrient, vel, dir0 );
			OrientationDirFromWorldDir( boltOrient, accel, dir1 );
			fx->SetOrigin1( worldPos );
			fx->SetVel( dir0 );
			fx->SetAccel( dir1 );
			fx->SetLastOrg( worldPos );
			fx->SetLastVel( dir0 );
			fx->SetLastBoltOrg( boltOrient->origin );
		}
		else
		{
			fx->SetOrigin1( org );
			fx->SetVel( vel );
			fx->SetAccel( accel );
			fx->SetLastOrg( org );
			fx->SetLastVel( vel );
			fx->SetLastBoltOrg( 0 );
		}

		if ( !( flags & FX_CONTINUAL_LIGHTING ) )
		{
			fx->SetLightingOrigin( org );
		}

		fx->SetRGBStart( rgb1 );
		fx->SetRGBEnd( rgb2 );

		if ( ( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		else if ( flags & FX_RGB_PARM_MASK )
			fx->SetRGBParm( (float)killTime * rgbParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );
		if ( ( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		else if ( flags & FX_SIZE_PARM_MASK )
			fx->SetSizeParm( (float)killTime * sizeParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );
		if ( ( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		else if ( flags & FX_ALPHA_PARM_MASK )
			fx->SetAlphaParm( (float)killTime * alphaParm * 0.01f + (float)theFxHelper.mTime );

		if ( !model )
			flags &= ~FX_ATTACHED_MODEL;
		fx->SetAngles( angs );
		fx->SetAngleDelta( deltaAngs );
		fx->SetFlags( flags );
		fx->SetModel( model );
		fx->SetElasticity( elasticity );
		fx->SetMin( min );
		fx->SetMax( max );
		fx->SetDeathFxID( deathID );
		fx->SetImpactFxID( impactID );
		fx->SetEmitterFxID( emitterID );
		fx->SetDensity( density );
		fx->SetVariance( variance );
		fx->SetOldTime( theFxHelper.mTime );
		fx->RandomizeDensity();
		FX_AddPrimitive( (CEffect **)&fx, killTime );
	}
	return fx;
}

CLight *FX_AddLight(
		CFxBoltFramePtr &bolt,
		vec3_t org,
		float size1,
		float size2,
		float sizeParm,
		vec3_t rgb1,
		vec3_t rgb2,
		float rgbParm,
		int killTime,
		int flags)
{
	CLight      *fx;
	const orientation_t *boltOrient;
	float        worldPos[3];

	if ( theFxHelper.mFrameTime < 1 )
		return 0;
	fx = new CLight;
	if ( fx )
	{
		fx->mBoltFrame = bolt;

		if ( bolt.IsValid() )
		{
			boltOrient = bolt.Get()->GetOrientation();
			OrientationPosFromWorldPos( boltOrient, org, worldPos );
			fx->SetOrigin1( worldPos );
		}
		else
		{
			fx->SetOrigin1( org );
		}

		fx->SetRGBStart( rgb1 );
		fx->SetRGBEnd( rgb2 );

		if ( ( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		else if ( flags & FX_RGB_PARM_MASK )
			fx->SetRGBParm( (float)killTime * rgbParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );
		if ( ( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
			fx->SetSizeParm( sizeParm * PI * 0.001f );
		else if ( flags & FX_SIZE_PARM_MASK )
			fx->SetSizeParm( (float)killTime * sizeParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetFlags( flags );
		FX_AddPrimitive( (CEffect **)&fx, killTime );
	}
	return fx;
}

COrientedParticle *FX_AddOrientedParticle(
		CFxBoltFramePtr &bolt,
		vec3_t norm,
		vec3_t org,
		vec3_t vel,
		vec3_t accel,
		bool useSize2,
		float size1,
		float size2,
		float sizeParm,
		float size2Start,
		float size2End,
		float size2Parm,
		float alpha1,
		float alpha2,
		float alphaParm,
		vec3_t rgb1,
		vec3_t rgb2,
		float rgbParm,
		float rotation,
		float rotationDelta,
		vec3_t min,
		vec3_t max,
		float bounce,
		int deathID,
		int impactID,
		int killTime,
		int shader,
		int flags )
{
	COrientedParticle *fx;
	const orientation_t *boltOrient;
	float        sizeWave;
	float        sizeRate;
	float        worldPos[3];
	float        fwd[3];
	float        dir0[3];
	float        dir1[3];

	if ( theFxHelper.mFrameTime < 1 )
		return 0;
	fx = new COrientedParticle;
	if ( fx )
	{
		fx->mBoltFrame = bolt;

		if ( bolt.IsValid() )
		{
			boltOrient = bolt.Get()->GetOrientation();
			OrientationPosFromWorldPos( boltOrient, org, worldPos );
			OrientationDirFromWorldDir( boltOrient, norm, fwd );
			OrientationDirFromWorldDir( boltOrient, vel, dir0 );
			OrientationDirFromWorldDir( boltOrient, accel, dir1 );
			fx->SetOrigin1( worldPos );
			fx->SetNormal( fwd );
			fx->SetVel( dir0 );
			fx->SetAccel( dir1 );
		}
		else
		{
			fx->SetOrigin1( org );
			fx->SetNormal( norm );
			fx->SetVel( vel );
			fx->SetAccel( accel );
		}

		fx->SetRGBStart( rgb1 );
		fx->SetRGBEnd( rgb2 );

		if ( ( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		else if ( flags & FX_RGB_PARM_MASK )
			fx->SetRGBParm( (float)killTime * rgbParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetAlphaStart( alpha1 );
		fx->SetAlphaEnd( alpha2 );
		if ( ( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		else if ( flags & FX_ALPHA_PARM_MASK )
			fx->SetAlphaParm( (float)killTime * alphaParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetSizeStart( size1 );
		fx->SetSizeEnd( size2 );
		if ( ( flags & FX_SIZE_PARM_MASK ) == FX_SIZE_WAVE )
		{
			sizeWave = sizeParm * PI * 0.001f;
			fx->SetSizeParm( sizeWave );
			if ( !useSize2 )
				fx->SetSize2Parm( sizeWave );
		}
		else if ( flags & FX_SIZE_PARM_MASK )
		{
			sizeRate = (float)killTime * sizeParm * 0.01f;
			fx->SetSizeParm( (float)theFxHelper.mTime + sizeRate );
			if ( !useSize2 )
				fx->SetSize2Parm( (float)theFxHelper.mTime + sizeRate );
		}
		if ( useSize2 )
		{
			fx->SetSize2Start( size2Start );
			fx->SetSize2End( size2End );
			if ( ( flags & FX_SIZE2_PARM_MASK ) == FX_SIZE_WAVE )
				fx->SetSize2Parm( size2Parm * PI * 0.001f );
			else if ( flags & FX_SIZE2_PARM_MASK )
				fx->SetSize2Parm( (float)killTime * size2Parm * 0.01f + (float)theFxHelper.mTime );
		}
		else
		{
			/* size2 follows size: copy the size parm-mode bits into the size2 field */
			flags &= ~0x000F0000;
			flags |= ( flags & 0xF00 ) << 8;
			fx->SetSize2Start( size1 );
			fx->SetSize2End( size2 );
		}
		fx->SetFlags( flags );
		fx->SetShader( shader );
		fx->SetRotation( rotation );
		fx->SetRotationDelta( rotationDelta );
		fx->SetElasticity( bounce );
		fx->SetMin( min );
		fx->SetMax( max );
		fx->SetDeathFxID( deathID );
		fx->SetImpactFxID( impactID );
		FX_AddPrimitive( (CEffect **)&fx, killTime );
	}
	return fx;
}

CPoly *FX_AddPoly(
		const float (*st)[2],
		const float (*verts)[3],
		int numVerts,
		const float *vel,
		const float *accel,
		float alphaStart,
		float alphaEnd,
		float alphaParm,
		const float *rgbStart,
		const float *rgbEnd,
		float rgbParm,
		const float *rotationDelta,
		float elasticity,
		int motionDelay,
		int killTime,
		int shader,
		int flags)
{
	CPoly *fx;
	int     i;

	if ( theFxHelper.mFrameTime < 1 || !verts )
		return 0;

	fx = new CPoly;
	if ( fx )
	{
		for ( i = 0; i < numVerts; i++ )
		{
			VectorCopy( verts[i], fx->mOrg[i] );
			float *stDst = fx->mST[i];
			stDst[0] = st[i][0];
			stDst[1] = st[i][1];
		}

		fx->SetVel( vel );
		fx->SetAccel( accel );
		fx->SetRGBStart( rgbStart );
		fx->SetRGBEnd( rgbEnd );

		if ( ( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		else if ( flags & FX_RGB_PARM_MASK )
			fx->SetRGBParm( (float)killTime * rgbParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetAlphaStart( alphaStart );
		fx->SetAlphaEnd( alphaEnd );
		if ( ( flags & FX_ALPHA_PARM_MASK ) == FX_ALPHA_WAVE )
			fx->SetAlphaParm( alphaParm * PI * 0.001f );
		else if ( flags & FX_ALPHA_PARM_MASK )
			fx->SetAlphaParm( (float)killTime * alphaParm * 0.01f + (float)theFxHelper.mTime );

		fx->SetFlags( flags );
		fx->SetShader( shader );
		fx->SetRot( rotationDelta );
		fx->SetElasticity( elasticity );
		fx->SetMotionTimeStamp( motionDelay );
		fx->SetNumVerts( numVerts );
		fx->PolyInit();
		FX_AddPrimitive( (CEffect **)&fx, killTime );
	}
	return fx;
}

CFlash *FX_AddFlash(vec3_t origin, vec3_t sRGB, vec3_t eRGB, float rgbParm, int killTime, int shader, int flags)
{
	CFlash *fx;

	if ( theFxHelper.mFrameTime < 1 )
		return 0;
	fx = new CFlash;
	if ( fx )
	{
		fx->SetOrigin1( origin );
		fx->SetRGBStart( sRGB );
		fx->SetRGBEnd( eRGB );
		if ( ( flags & FX_RGB_PARM_MASK ) == FX_RGB_WAVE )
			fx->SetRGBParm( rgbParm * PI * 0.001f );
		else if ( flags & FX_RGB_PARM_MASK )
			fx->SetRGBParm( (float)killTime * rgbParm * 0.01f + (float)theFxHelper.mTime );
		fx->SetShader( shader );
		fx->SetFlags( flags );
		fx->Init();
		FX_AddPrimitive( (CEffect **)&fx, killTime );
	}
	return fx;
}
