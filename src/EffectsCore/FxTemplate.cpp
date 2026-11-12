#include <math.h>

#if !defined(FX_SCHEDULER_H_INC)
	#include "FxScheduler.h"
#endif

CPrimitiveTemplate::CPrimitiveTemplate()
{
	mCopy = false;      /* we never start out as a copy or with a name */
	mName[0] = 0;
	mCullRange = 0;
	mFlags = mSpawnFlags = 0;
	mNonUniformScale = 0;
	mLife.SetRange( 1.0f, 1.0f );
	mSpawnCount.SetRange( 1.0f, 1.0f );
	mRadius.SetRange( 1.0f, 1.0f );
	mHeight.SetRange( 1.0f, 1.0f );
	mMaterialImpact[0] = 0;
	VectorSet( mMin, 0, 0, 0 );
	VectorSet( mMax, 0, 0, 0 );
	mRedStart.SetRange( 1.0f, 1.0f );
	mGreenStart.SetRange( 1.0f, 1.0f );
	mBlueStart.SetRange( 1.0f, 1.0f );
	mRedEnd.SetRange( 1.0f, 1.0f );
	mGreenEnd.SetRange( 1.0f, 1.0f );
	mBlueEnd.SetRange( 1.0f, 1.0f );
	mAlphaStart.SetRange( 1.0f, 1.0f );
	mAlphaEnd.SetRange( 1.0f, 1.0f );
	mSizeStart.SetRange( 1.0f, 1.0f );
	mSizeEnd.SetRange( 1.0f, 1.0f );
	mSize2Start.SetRange( 1.0f, 1.0f );
	mSize2End.SetRange( 1.0f, 1.0f );
	mLengthStart.SetRange( 1.0f, 1.0f );
	mLengthEnd.SetRange( 1.0f, 1.0f );
	mTexCoordS.SetRange( 1.0f, 1.0f );
	mTexCoordT.SetRange( 1.0f, 1.0f );
	mVariance.SetRange( 1.0f, 1.0f );
	mDensity.SetRange( 10.0f, 10.0f );
}


void CPrimitiveTemplate::operator=( const CPrimitiveTemplate &that )
{
	strcpy( mName, that.mName );

	mType = that.mType;
	mSpawnDelay = that.mSpawnDelay;
	mSpawnCount = that.mSpawnCount;
	mLife = that.mLife;
	mCullRange = that.mCullRange;

	mMediaHandles = that.mMediaHandles;
	mImpactFxHandles = that.mImpactFxHandles;
	mDeathFxHandles = that.mDeathFxHandles;
	mEmitterFxHandles = that.mEmitterFxHandles;
	mPlayFxHandles = that.mPlayFxHandles;

	strcpy( mMaterialImpact, that.mMaterialImpact );

	mFlags = that.mFlags;
	mSpawnFlags = that.mSpawnFlags;
	VectorCopy( that.mMin, mMin );
	VectorCopy( that.mMax, mMax );
	mOrigin1X = that.mOrigin1X;
	mOrigin1Y = that.mOrigin1Y;
	mOrigin1Z = that.mOrigin1Z;
	mOrigin2X = that.mOrigin2X;
	mOrigin2Y = that.mOrigin2Y;
	mOrigin2Z = that.mOrigin2Z;
	mRadius = that.mRadius;
	mRotation = that.mRotation;
	mRotationDelta = that.mRotationDelta;
	mAngle1 = that.mAngle1;
	mAngle2 = that.mAngle2;
	mAngle3 = that.mAngle3;
	mAngle1Delta = that.mAngle1Delta;
	mAngle2Delta = that.mAngle2Delta;
	mAngle3Delta = that.mAngle3Delta;
	mVelX = that.mVelX;
	mVelY = that.mVelY;
	mVelZ = that.mVelZ;
	mAccelX = that.mAccelX;
	mAccelY = that.mAccelY;
	mAccelZ = that.mAccelZ;
	mGravity = that.mGravity;
	mDensity = that.mDensity;
	mVariance = that.mVariance;
	mRedStart = that.mRedStart;
	mGreenStart = that.mGreenStart;
	mBlueStart = that.mBlueStart;
	mRedEnd = that.mRedEnd;
	mGreenEnd = that.mGreenEnd;
	mBlueEnd = that.mBlueEnd;
	mRGBParm = that.mRGBParm;
	mAlphaStart = that.mAlphaStart;
	mAlphaEnd = that.mAlphaEnd;
	mAlphaParm = that.mAlphaParm;
	mSizeStart = that.mSizeStart;
	mSizeEnd = that.mSizeEnd;
	mSizeParm = that.mSizeParm;
	mSize2Start = that.mSize2Start;
	mSize2End = that.mSize2End;
	mSize2Parm = that.mSize2Parm;
	mLengthStart = that.mLengthStart;
	mLengthEnd = that.mLengthEnd;
	mLengthParm = that.mLengthParm;
	mTexCoordS = that.mTexCoordS;
	mTexCoordT = that.mTexCoordT;
	mElasticity = that.mElasticity;
}

/* Copies this template's settings into dst. */
void CPrimitiveTemplate::Copy( CPrimitiveTemplate *dst )
{
	strcpy( dst->mName, mName );

	dst->mType = mType;
	dst->mSpawnDelay = mSpawnDelay;
	dst->mSpawnCount = mSpawnCount;
	dst->mLife = mLife;

	dst->mMediaHandles = mMediaHandles;
	dst->mImpactFxHandles = mImpactFxHandles;
	dst->mDeathFxHandles = mDeathFxHandles;
	dst->mEmitterFxHandles = mEmitterFxHandles;
	dst->mPlayFxHandles = mPlayFxHandles;

	dst->mFlags = mFlags;
	dst->mSpawnFlags = mSpawnFlags;
	VectorCopy( mMin, dst->mMin );
	VectorCopy( mMax, dst->mMax );
	dst->mOrigin1X = mOrigin1X;
	dst->mOrigin1Y = mOrigin1Y;
	dst->mOrigin1Z = mOrigin1Z;
	dst->mOrigin2X = mOrigin2X;
	dst->mOrigin2Y = mOrigin2Y;
	dst->mOrigin2Z = mOrigin2Z;
	dst->mRadius = mRadius;
	dst->mRotation = mRotation;
	dst->mRotationDelta = mRotationDelta;
	dst->mAngle1 = mAngle1;
	dst->mAngle2 = mAngle2;
	dst->mAngle3 = mAngle3;
	dst->mAngle1Delta = mAngle1Delta;
	dst->mAngle2Delta = mAngle2Delta;
	dst->mAngle3Delta = mAngle3Delta;
	dst->mVelX = mVelX;
	dst->mVelY = mVelY;
	dst->mVelZ = mVelZ;
	dst->mAccelX = mAccelX;
	dst->mAccelY = mAccelY;
	dst->mAccelZ = mAccelZ;
	dst->mGravity = mGravity;
	dst->mDensity = mDensity;
	dst->mVariance = mVariance;
	dst->mRedStart = mRedStart;
	dst->mGreenStart = mGreenStart;
	dst->mBlueStart = mBlueStart;
	dst->mRedEnd = mRedEnd;
	dst->mGreenEnd = mGreenEnd;
	dst->mBlueEnd = mBlueEnd;
	dst->mRGBParm = mRGBParm;
	dst->mAlphaStart = mAlphaStart;
	dst->mAlphaEnd = mAlphaEnd;
	dst->mAlphaParm = mAlphaParm;
	dst->mSizeStart = mSizeStart;
	dst->mSizeEnd = mSizeEnd;
	dst->mSizeParm = mSizeParm;
	dst->mSize2Start = mSize2Start;
	dst->mSize2End = mSize2End;
	dst->mSize2Parm = mSize2Parm;
	dst->mLengthStart = mLengthStart;
	dst->mLengthEnd = mLengthEnd;
	dst->mLengthParm = mLengthParm;
	dst->mTexCoordS = mTexCoordS;
	dst->mTexCoordT = mTexCoordT;
	dst->mElasticity = mElasticity;
}

/* Parses "min [max]"; when only one value is given max mirrors min. */
bool CPrimitiveTemplate::ParseFloat( const char *val, float *pMin, float *pMax )
{
	int v;

	/* we don't allow passing in a null for either of the fields */
	if ( pMin == 0 || pMax == 0 )
		return false;

	/* attempt to read out the values */
	v = sscanf( val, "%f %f", pMin, pMax );

	if ( v == 0 )
		return false;
	else if ( v == 1 )
		*pMax = *pMin;   /* only one field entered: copy pMin into pMax */

	return true;
}

/* Parses "min[3] [max[3]]"; when only the first triple is given max mirrors
 * min. */
bool CPrimitiveTemplate::ParseVector( const char *val, vec3_t min, vec3_t max )
{
	int v;

	/* we don't allow passing in a null */
	if ( min == 0 || max == 0 )
		return false;

	/* attempt to read out our values */
	v = sscanf( val, "%f %f %f   %f %f %f", &min[0], &min[1], &min[2], &max[0], &max[1], &max[2] );

	/* check for completeness */
	if ( v < 3 || v == 4 || v == 5 )
		return false;
	else if ( v == 3 )
		VectorCopy( min, max );   /* only a min was entered */

	return true;
}

/* Parses up to four interpolation keywords into a group-flags word. */
bool CPrimitiveTemplate::ParseGroupFlags( const char *val, int *flags )
{
	/* must pass in a non-null pointer */
	if ( flags == 0 )
		return false;

	char  flag[][32] = {"\0","\0","\0","0"};
	bool  ok = true;

	/* for a sub group, really you probably only have one or two flags set */
	int v = sscanf( val, "%s %s %s %s", flag[0], flag[1], flag[2], flag[3] );

	/* clear out the flags field, then convert the flag string to an actual value (generic flags) */
	*flags = 0;

	for ( int i = 0; i < 4; i++ )
	{
		if ( i + 1 > v )
			return true;

		if ( !stricmp( flag[i], "linear" ) )
			*flags |= FX_LINEAR;
		else if ( !stricmp( flag[i], "nonlinear" ) )
			*flags |= FX_NONLINEAR;
		else if ( !stricmp( flag[i], "wave" ) )
			*flags |= FX_WAVE;
		else if ( !stricmp( flag[i], "random" ) )
			*flags |= FX_RAND;
		else if ( !stricmp( flag[i], "clamp" ) )
			*flags |= FX_CLAMP;
		else
			ok = false;   /* badness, but continue in case there are any valid fields in here */
	}

	return ok;
}

bool CPrimitiveTemplate::ParseMin( const char *val )
{
	vec3_t min;

	if ( ParseVector( val, min, min ) == true )
	{
		VectorCopy( min, mMin );
		mFlags |= FX_APPLY_PHYSICS | FX_USE_BBOX;
		return true;
	}
	return false;
}

bool CPrimitiveTemplate::ParseMax( const char *val )
{
	vec3_t max;

	if ( ParseVector( val, max, max ) == true )
	{
		VectorCopy( max, mMax );
		mFlags |= FX_APPLY_PHYSICS | FX_USE_BBOX;
		return true;
	}
	return false;
}

/* The scalar field parsers below all read "min [max]" into a CFxRange. */
bool CPrimitiveTemplate::ParseLife( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mLife.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseDelay( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mSpawnDelay.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseCount( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mSpawnCount.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseElasticity( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mElasticity.SetRange( min, max );
		mFlags |= FX_APPLY_PHYSICS;
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseOrigin1( const char *val )
{
	vec3_t min, max;

	if ( ParseVector( val, min, max ) == true )
	{
		mOrigin1X.SetRange( min[0], max[0] );
		mOrigin1Y.SetRange( min[1], max[1] );
		mOrigin1Z.SetRange( min[2], max[2] );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseOrigin2( const char *val )
{
	vec3_t min, max;

	if ( ParseVector( val, min, max ) == true )
	{
		mOrigin2X.SetRange( min[0], max[0] );
		mOrigin2Y.SetRange( min[1], max[1] );
		mOrigin2Z.SetRange( min[2], max[2] );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseRadius( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mRadius.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseHeight( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mHeight.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseWindModifier( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mWindModifier.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseRotation( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == qtrue )
	{
		mRotation.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseRotationDelta( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == qtrue )
	{
		mRotationDelta.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseAngle( const char *val )
{
	vec3_t min, max;

	if ( ParseVector( val, min, max ) == true )
	{
		mAngle1.SetRange( min[0], max[0] );
		mAngle2.SetRange( min[1], max[1] );
		mAngle3.SetRange( min[2], max[2] );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseAngleDelta( const char *val )
{
	vec3_t min, max;

	if ( ParseVector( val, min, max ) == true )
	{
		mAngle1Delta.SetRange( min[0], max[0] );
		mAngle2Delta.SetRange( min[1], max[1] );
		mAngle3Delta.SetRange( min[2], max[2] );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseVelocity( const char *val )
{
	vec3_t min, max;

	if ( ParseVector( val, min, max ) == true )
	{
		mVelX.SetRange( min[0], max[0] );
		mVelY.SetRange( min[1], max[1] );
		mVelZ.SetRange( min[2], max[2] );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseFlags( const char *val )
{
	char  flag[][32] = {"\0","\0","\0","\0","\0","\0","\0"};
	bool  ok = true;

	/* for a primitive, really you probably only have two or less flags set */
	int v = sscanf( val, "%s %s %s %s %s %s %s",
	                flag[0], flag[1], flag[2], flag[3],
	                flag[4], flag[5], flag[6] );

	for ( int i = 0; i < 7; i++ )
	{
		if ( i + 1 > v )
			return true;

		if ( !stricmp( flag[i], "useModel" ) )
			mFlags |= FX_ATTACHED_MODEL;
		else if ( !stricmp( flag[i], "useBBox" ) )
			mFlags |= FX_USE_BBOX;
		else if ( !stricmp( flag[i], "usePhysics" ) )
			mFlags |= FX_APPLY_PHYSICS;
		else if ( !stricmp( flag[i], "expensivePhysics" ) )
			;
		else if ( !stricmp( flag[i], "impactKills" ) )
			mFlags |= FX_KILL_ON_IMPACT;
		else if ( !stricmp( flag[i], "impactFx" ) )
			mFlags |= FX_IMPACT_RUNS_FX;
		else if ( !stricmp( flag[i], "deathFx" ) )
			mFlags |= FX_DEATH_RUNS_FX;
		else if ( !stricmp( flag[i], "useAlpha" ) )
			mFlags |= FX_USE_ALPHA;
		else if ( !stricmp( flag[i], "emitFx" ) )
			mFlags |= FX_EMIT_FX;
		else if ( !stricmp( flag[i], "depthHack" ) )
			mFlags |= FX_DEPTH_HACK;
		else if ( !stricmp( flag[i], "relative" ) )
			mFlags |= FX_RELATIVE;
		else if ( !stricmp( flag[i], "setShaderTime" ) )
			mFlags |= FX_SET_SHADER_TIME;
		else if ( !stricmp( flag[i], "continualLighting" ) )
			mFlags |= FX_CONTINUAL_LIGHTING;
		else
			ok = false;   /* badness, but continue in case there are any valid fields in here */
	}

	return ok;
}

bool CPrimitiveTemplate::ParseSpawnFlags( const char *val )
{
	char  flag[][32] = {"\0","\0","\0","\0","\0","\0","\0"};
	bool  ok = true;

	/* for a primitive, really you probably only have two or less flags set */
	int v = sscanf( val, "%s %s %s %s %s %s %s",
	                flag[0], flag[1], flag[2], flag[3],
	                flag[4], flag[5], flag[6] );

	for ( int i = 0; i < 7; i++ )
	{
		if ( i + 1 > v )
			return true;

		if ( !stricmp( flag[i], "org2fromTrace" ) )
			mSpawnFlags |= FX_ORG2_FROM_TRACE;
		else if ( !stricmp( flag[i], "traceImpactFx" ) )
			mSpawnFlags |= FX_TRACE_IMPACT_FX;
		else if ( !stricmp( flag[i], "org2isOffset" ) )
			mSpawnFlags |= FX_ORG2_IS_OFFSET;
		else if ( !stricmp( flag[i], "cheapOrgCalc" ) )
			mSpawnFlags |= FX_CHEAP_ORG_CALC;
		else if ( !stricmp( flag[i], "cheapOrg2Calc" ) )
			mSpawnFlags |= FX_CHEAP_ORG2_CALC;
		else if ( !stricmp( flag[i], "absoluteVel" ) )
			mSpawnFlags |= FX_VEL_IS_ABSOLUTE;
		else if ( !stricmp( flag[i], "absoluteAccel" ) )
			mSpawnFlags |= FX_ACCEL_IS_ABSOLUTE;
		else if ( !stricmp( flag[i], "orgOnSphere" ) )
			mSpawnFlags |= FX_ORG_ON_SPHERE;
		else if ( !stricmp( flag[i], "orgOnCylinder" ) )
			mSpawnFlags |= FX_ORG_ON_CYLINDER;
		else if ( !stricmp( flag[i], "axisFromSphere" ) )
			mSpawnFlags |= FX_AXIS_FROM_SPHERE;
		else if ( !stricmp( flag[i], "randrotaroundfwd" ) )
			mSpawnFlags |= FX_RAND_ROT_AROUND_FWD;
		else if ( !stricmp( flag[i], "evenDistribution" ) )
			mSpawnFlags |= FX_EVEN_DISTRIBUTION;
		else if ( !stricmp( flag[i], "rgbComponentInterpolation" ) )
			mSpawnFlags |= FX_RGB_COMPONENT_INTERP;
		else if ( !stricmp( flag[i], "affectedByWind" ) )
			mSpawnFlags |= FX_AFFECTED_BY_WIND;
		else if ( !stricmp( flag[i], "lessAttenuation" ) )
			mSpawnFlags |= FX_SND_LESS_ATTENUATION;
		else
			ok = false;   /* badness, but continue in case there are any valid fields in here */
	}

	return ok;
}

bool CPrimitiveTemplate::ParseAcceleration( const char *val )
{
	vec3_t min, max;

	if ( ParseVector( val, min, max ) == true )
	{
		mAccelX.SetRange( min[0], max[0] );
		mAccelY.SetRange( min[1], max[1] );
		mAccelZ.SetRange( min[2], max[2] );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseGravity( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mGravity.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseDensity( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mDensity.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseVariance( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mVariance.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseRGBStart( const char *val )
{
	vec3_t min, max;

	if ( ParseVector( val, min, max ) == true )
	{
		mRedStart.SetRange( min[0], max[0] );
		mGreenStart.SetRange( min[1], max[1] );
		mBlueStart.SetRange( min[2], max[2] );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseRGBEnd( const char *val )
{
	vec3_t min, max;

	if ( ParseVector( val, min, max ) == true )
	{
		mRedEnd.SetRange( min[0], max[0] );
		mGreenEnd.SetRange( min[1], max[1] );
		mBlueEnd.SetRange( min[2], max[2] );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseRGBParm( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mRGBParm.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseRGBFlags( const char *val )
{
	int flags;

	if ( ParseGroupFlags( val, &flags ) == true )
	{
		/* convert our generic flag values into type specific ones */
		mFlags |= ( flags << FX_RGB_SHIFT );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseAlphaStart( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mAlphaStart.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseAlphaEnd( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mAlphaEnd.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseAlphaParm( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mAlphaParm.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseAlphaFlags( const char *val )
{
	int flags;

	if ( ParseGroupFlags( val, &flags ) == true )
	{
		/* convert our generic flag values into type specific ones */
		mFlags |= ( flags << FX_ALPHA_SHIFT );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseSizeStart( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mSizeStart.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseSizeEnd( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mSizeEnd.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseSizeParm( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mSizeParm.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseSizeFlags( const char *val )
{
	int flags;

	if ( ParseGroupFlags( val, &flags ) == true )
	{
		/* convert our generic flag values into type specific ones */
		mFlags |= ( flags << FX_SIZE_SHIFT );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseSize2Start( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mSize2Start.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseSize2End( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mSize2End.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseSize2Parm( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mSize2Parm.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseSize2Flags( const char *val )
{
	int flags;

	if ( ParseGroupFlags( val, &flags ) == true )
	{
		/* convert our generic flag values into type specific ones */
		mFlags |= ( flags << FX_SIZE2_SHIFT );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseLengthStart( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mLengthStart.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseLengthEnd( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mLengthEnd.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseLengthParm( const char *val )
{
	float min, max;

	if ( ParseFloat( val, &min, &max ) == true )
	{
		mLengthParm.SetRange( min, max );
		return true;
	}

	return false;
}

bool CPrimitiveTemplate::ParseLengthFlags( const char *val )
{
	int flags;

	if ( ParseGroupFlags( val, &flags ) == true )
	{
		/* convert our generic flag values into type specific ones */
		mFlags |= ( flags << FX_LENGTH_SHIFT );
		return true;
	}

	return false;
}

/* Registers each shader named in the value's list and adds its handle to
 * mMediaHandles. */
bool CPrimitiveTemplate::ParseShaders( CGPValue *grp )
{
	const char  *val;
	int          handle;

	if ( grp->IsList() )
	{
		CGPObject *list = grp->GetList();

		while ( list )
		{
			/* name is actually the value contained in the list */
			val    = list->GetName();
			handle = theFxHelper.RegisterShader( val );
			mMediaHandles.AddHandle( handle );
			list = list->GetNext();
		}
	}
	else
	{
		val = grp->GetTopValue();
		if ( val )
		{
			handle = theFxHelper.RegisterShader( val );
			mMediaHandles.AddHandle( handle );
		}
		else
		{
			/* empty "list" */
			theFxHelper.Print( "CPrimitiveTemplate::ParseShaders called with an empty list!\n" );
			return false;
		}
	}
	return true;
}

/* Looks up each named sound alias and adds its index to mMediaHandles. */
bool CPrimitiveTemplate::ParseSounds( CGPValue *grp )
{
	const char  *val;
	int          handle;

	if ( grp->IsList() )
	{
		CGPObject *list = grp->GetList();

		while ( list )
		{
			/* name is actually the value contained in the list */
			val    = list->GetName();
			handle = theFxHelper.RegisterSound( val );
			mMediaHandles.AddHandle( handle );
			list = list->GetNext();
		}
	}
	else
	{
		val = grp->GetTopValue();
		if ( val )
		{
			handle = theFxHelper.RegisterSound( val );
			mMediaHandles.AddHandle( handle );
		}
		else
		{
			/* empty "list" */
			theFxHelper.Print( "CPrimitiveTemplate::ParseSounds called with an empty list!\n" );
			return false;
		}
	}
	return true;
}

/* Registers each named model, adds its handle to mMediaHandles and
 * marks the primitive as having models. */
bool CPrimitiveTemplate::ParseModels( CGPValue *grp )
{
	const char  *val;
	int          handle;

	if ( grp->IsList() )
	{
		CGPObject *list = grp->GetList();

		while ( list )
		{
			/* name is actually the value contained in the list */
			val    = list->GetName();
			handle = (int)theFxHelper.RegisterModel( val );
			mMediaHandles.AddHandle( handle );
			list = list->GetNext();
		}
	}
	else
	{
		val = grp->GetTopValue();
		if ( val )
		{
			handle = (int)theFxHelper.RegisterModel( val );
			mMediaHandles.AddHandle( handle );
		}
		else
		{
			/* empty "list" */
			theFxHelper.Print( "CPrimitiveTemplate::ParseModels called with an empty list!\n" );
			return false;
		}
	}

	mFlags |= FX_ATTACHED_MODEL;
	return true;
}

/* Registers each named effect and adds its handle to mImpactFxHandles, then sets its flag. */
bool CPrimitiveTemplate::ParseImpactFxStrings( CGPValue *grp )
{
	const char  *val;
	int          handle;

	if ( grp->IsList() )
	{
		CGPObject *list = grp->GetList();

		while ( list )
		{
			/* name is actually the value contained in the list */
			val    = list->GetName();
			handle = theFxScheduler.RegisterEffect( val );
			if ( handle )
				mImpactFxHandles.AddHandle( handle );
			else
			{
				theFxHelper.Print( "FxTemplate: Impact effect file not found.\n" );
				return false;
			}
			list = list->GetNext();
		}
	}
	else
	{
		val = grp->GetTopValue();
		if ( val )
		{
			handle = theFxScheduler.RegisterEffect( val );
			if ( handle )
			{
				mImpactFxHandles.AddHandle( handle );
			}
			else
			{
				theFxHelper.Print( "FxTemplate: Impact effect file not found.\n" );
				return false;
			}
		}
		else
		{
			/* empty "list" */
			theFxHelper.Print( "CPrimitiveTemplate::ParseImpactFxStrings called with an empty list!\n" );
			return false;
		}
	}

	mFlags |= FX_IMPACT_RUNS_FX | FX_APPLY_PHYSICS;
	return true;
}

/* Registers each named effect and adds its handle to mDeathFxHandles, then sets its flag. */
bool CPrimitiveTemplate::ParseDeathFxStrings( CGPValue *grp )
{
	const char  *val;
	int          handle;

	if ( grp->IsList() )
	{
		CGPObject *list = grp->GetList();

		while ( list )
		{
			/* name is actually the value contained in the list */
			val    = list->GetName();
			handle = theFxScheduler.RegisterEffect( val );
			if ( handle )
				mDeathFxHandles.AddHandle( handle );
			else
			{
				theFxHelper.Print( "FxTemplate: Death effect file not found.\n" );
				return false;
			}
			list = list->GetNext();
		}
	}
	else
	{
		val = grp->GetTopValue();
		if ( val )
		{
			handle = theFxScheduler.RegisterEffect( val );
			if ( handle )
			{
				mDeathFxHandles.AddHandle( handle );
			}
			else
			{
				theFxHelper.Print( "FxTemplate: Death effect file not found.\n" );
				return false;
			}
		}
		else
		{
			/* empty "list" */
			theFxHelper.Print( "CPrimitiveTemplate::ParseDeathFxStrings called with an empty list!\n" );
			return false;
		}
	}

	mFlags |= FX_DEATH_RUNS_FX;
	return true;
}

/* Registers each named effect and adds its handle to mEmitterFxHandles, then sets its flag. */
bool CPrimitiveTemplate::ParseEmitterFxStrings( CGPValue *grp )
{
	const char  *val;
	int          handle;

	if ( grp->IsList() )
	{
		CGPObject *list = grp->GetList();

		while ( list )
		{
			/* name is actually the value contained in the list */
			val    = list->GetName();
			handle = theFxScheduler.RegisterEffect( val );
			if ( handle )
				mEmitterFxHandles.AddHandle( handle );
			else
			{
				theFxHelper.Print( "FxTemplate: Emitter effect file not found.\n" );
				return false;
			}
			list = list->GetNext();
		}
	}
	else
	{
		val = grp->GetTopValue();
		if ( val )
		{
			handle = theFxScheduler.RegisterEffect( val );
			if ( handle )
			{
				mEmitterFxHandles.AddHandle( handle );
			}
			else
			{
				theFxHelper.Print( "FxTemplate: Emitter effect file not found.\n" );
				return false;
			}
		}
		else
		{
			/* empty "list" */
			theFxHelper.Print( "CPrimitiveTemplate::ParseEmitterFxStrings called with an empty list!\n" );
			return false;
		}
	}

	mFlags |= FX_EMIT_FX;
	return true;
}

/* Registers each named effect and adds its handle to mPlayFxHandles. */
bool CPrimitiveTemplate::ParsePlayFxStrings( CGPValue *grp )
{
	const char  *val;
	int          handle;

	if ( grp->IsList() )
	{
		CGPObject *list = grp->GetList();

		while ( list )
		{
			/* name is actually the value contained in the list */
			val    = list->GetName();
			handle = theFxScheduler.RegisterEffect( val );
			if ( handle )
				mPlayFxHandles.AddHandle( handle );
			else
			{
				theFxHelper.Print( "FxTemplate: Effect file not found.\n" );
				return false;
			}
			list = list->GetNext();
		}
	}
	else
	{
		val = grp->GetTopValue();
		if ( val )
		{
			handle = theFxScheduler.RegisterEffect( val );
			if ( handle )
			{
				mPlayFxHandles.AddHandle( handle );
			}
			else
			{
				theFxHelper.Print( "FxTemplate: Effect file not found.\n" );
				return false;
			}
		}
		else
		{
			/* empty "list" */
			theFxHelper.Print( "CPrimitiveTemplate::ParsePlayFxStrings called with an empty list!\n" );
			return false;
		}
	}

	return true;
}

/* Takes an RGB group and chomps out any pairs contained in it. */
bool CPrimitiveTemplate::ParseRGB( CGPGroup *grp )
{
	CGPValue   *pairs;
	const char *key;
	const char *val;

	/* inside of the group, we should have a series of pairs */
	pairs = grp->GetPairs();

	while ( pairs )
	{
		key = pairs->GetName();
		val = pairs->GetTopValue();

		if ( !stricmp( key, "start" ) )
		{
			ParseRGBStart( val );
		}
		else if ( !stricmp( key, "end" ) )
		{
			ParseRGBEnd( val );
		}
		else if ( !stricmp( key, "parm" ) || !stricmp( key, "parms" ) )
		{
			ParseRGBParm( val );
		}
		else if ( !stricmp( key, "flags" ) || !stricmp( key, "flag" ) )
		{
			ParseRGBFlags( val );
		}
		else
		{
			theFxHelper.Print( "Unknown key parsing an RGB group: %s\n", key );
		}

		pairs = pairs->GetNext();
	}

	return true;
}

/* Takes an alpha group and chomps out any pairs contained in it. */
bool CPrimitiveTemplate::ParseAlpha( CGPGroup *grp )
{
	CGPValue   *pairs;
	const char *key;
	const char *val;
	/* inside of the group, we should have a series of pairs */
	pairs = grp->GetPairs();

	while ( pairs )
	{
		key = pairs->GetName();
		val = pairs->GetTopValue();

		if ( !stricmp( key, "start" ) )
		{
			ParseAlphaStart( val );
		}
		else if ( !stricmp( key, "end" ) )
		{
			ParseAlphaEnd( val );
		}
		else if ( !stricmp( key, "parm" ) || !stricmp( key, "parms" ) )
		{
			ParseAlphaParm( val );
		}
		else if ( !stricmp( key, "flags" ) || !stricmp( key, "flag" ) )
		{
			ParseAlphaFlags( val );
		}
		else
		{
			theFxHelper.Print( "Unknown key parsing an Alpha group: %s\n", key );
		}

		pairs = pairs->GetNext();
	}

	return true;
}

/* Takes a size group and chomps out any pairs contained in it. */
bool CPrimitiveTemplate::ParseSize( CGPGroup *grp )
{
	CGPValue   *pairs;
	const char *key;
	const char *val;
	/* inside of the group, we should have a series of pairs */
	pairs = grp->GetPairs();

	while ( pairs )
	{
		key = pairs->GetName();
		val = pairs->GetTopValue();

		if ( !stricmp( key, "start" ) )
		{
			ParseSizeStart( val );
		}
		else if ( !stricmp( key, "end" ) )
		{
			ParseSizeEnd( val );
		}
		else if ( !stricmp( key, "parm" ) || !stricmp( key, "parms" ) )
		{
			ParseSizeParm( val );
		}
		else if ( !stricmp( key, "flags" ) || !stricmp( key, "flag" ) )
		{
			ParseSizeFlags( val );
		}
		else
		{
			theFxHelper.Print( "Unknown key parsing a Size group: %s\n", key );
		}

		pairs = pairs->GetNext();
	}

	return true;
}

/* Takes a Size2 group and chomps out any pairs contained in it. */
bool CPrimitiveTemplate::ParseSize2( CGPGroup *grp )
{
	CGPValue   *pairs;
	const char *key;
	const char *val;
	/* inside of the group, we should have a series of pairs */
	pairs = grp->GetPairs();

	while ( pairs )
	{
		key = pairs->GetName();
		val = pairs->GetTopValue();

		if ( !stricmp( key, "start" ) )
		{
			ParseSize2Start( val );
		}
		else if ( !stricmp( key, "end" ) )
		{
			ParseSize2End( val );
		}
		else if ( !stricmp( key, "parm" ) || !stricmp( key, "parms" ) )
		{
			ParseSize2Parm( val );
		}
		else if ( !stricmp( key, "flags" ) || !stricmp( key, "flag" ) )
		{
			ParseSize2Flags( val );
		}
		else
		{
			theFxHelper.Print( "Unknown key parsing a Size2 group: %s\n", key );
		}

		pairs = pairs->GetNext();
	}

	return true;
}

/* Takes a length group and chomps out any pairs contained in it. */
bool CPrimitiveTemplate::ParseLength( CGPGroup *grp )
{
	CGPValue   *pairs;
	const char *key;
	const char *val;
	/* inside of the group, we should have a series of pairs */
	pairs = grp->GetPairs();

	while ( pairs )
	{
		key = pairs->GetName();
		val = pairs->GetTopValue();

		if ( !stricmp( key, "start" ) )
		{
			ParseLengthStart( val );
		}
		else if ( !stricmp( key, "end" ) )
		{
			ParseLengthEnd( val );
		}
		else if ( !stricmp( key, "parm" ) || !stricmp( key, "parms" ) )
		{
			ParseLengthParm( val );
		}
		else if ( !stricmp( key, "flags" ) || !stricmp( key, "flag" ) )
		{
			ParseLengthFlags( val );
		}
		else
		{
			theFxHelper.Print( "Unknown key parsing a Length group: %s\n", key );
		}

		pairs = pairs->GetNext();
	}

	return true;
}

bool CPrimitiveTemplate::ParseMaterialImpact( const char *val )
{
	strcpy( mMaterialImpact, val );
	return true;
}

bool CPrimitiveTemplate::ParsePrimitive( CGPGroup *grp )
{
	CGPValue   *pairs;
	CGPGroup   *subGrp;
	const char *key;
	const char *val;

	/* lets work with the pairs first */
	pairs = grp->GetPairs();

	while ( pairs )
	{
		key = pairs->GetName();
		val = pairs->GetTopValue();

		if ( !stricmp( key, "count" ) )
		{
			ParseCount( val );
		}
		else if ( !stricmp( key, "shaders" ) || !stricmp( key, "shader" ) )
			ParseShaders( pairs );
		else if ( !stricmp( key, "models" ) || !stricmp( key, "model" ) )
			ParseModels( pairs );
		else if ( !stricmp( key, "sounds" ) || !stricmp( key, "sound" ) )
			ParseSounds( pairs );
		else if ( !stricmp( key, "impactfx" ) )
			ParseImpactFxStrings( pairs );
		else if ( !stricmp( key, "deathfx" ) )
			ParseDeathFxStrings( pairs );
		else if ( !stricmp( key, "emitfx" ) )
			ParseEmitterFxStrings( pairs );
		else if ( !stricmp( key, "playfx" ) )
			ParsePlayFxStrings( pairs );
		else if ( !stricmp( key, "life" ) )
			ParseLife( val );
		else if ( !stricmp( key, "cullrange" ) )
			mCullRange = Q_atoi( val );
		else if ( !stricmp( key, "delay" ) )
			ParseDelay( val );
		else if ( !stricmp( key, "bounce" ) || !stricmp( key, "intensity" ) )
			ParseElasticity( val );
		else if ( !stricmp( key, "min" ) )
			ParseMin( val );
		else if ( !stricmp( key, "max" ) )
			ParseMax( val );
		else if ( !stricmp( key, "angle" ) || !stricmp( key, "angles" ) )
			ParseAngle( val );
		else if ( !stricmp( key, "angleDelta" ) )
			ParseAngleDelta( val );
		else if ( !stricmp( key, "velocity" ) || !stricmp( key, "vel" ) )
			ParseVelocity( val );
		else if ( !stricmp( key, "acceleration" ) || !stricmp( key, "accel" ) )
			ParseAcceleration( val );
		else if ( !stricmp( key, "gravity" ) )
			ParseGravity( val );
		else if ( !stricmp( key, "density" ) )
			ParseDensity( val );
		else if ( !stricmp( key, "variance" ) )
			ParseVariance( val );
		else if ( !stricmp( key, "origin" ) )
			ParseOrigin1( val );
		else if ( !stricmp( key, "origin2" ) )
			ParseOrigin2( val );
		else if ( !stricmp( key, "radius" ) )
			ParseRadius( val );
		else if ( !stricmp( key, "height" ) )
			ParseHeight( val );
		else if ( !stricmp( key, "wind" ) )
			ParseWindModifier( val );
		else if ( !stricmp( key, "rotation" ) )
			ParseRotation( val );
		else if ( !Q_stricmp( key, "rotationDelta" ) )
			ParseRotationDelta( val );
		else if ( !stricmp( key, "flags" ) || !stricmp( key, "flag" ) )
			ParseFlags( val );
		else if ( !stricmp( key, "spawnFlags" ) || !stricmp( key, "spawnFlag" ) )
			ParseSpawnFlags( val );
		else if ( !stricmp( key, "nonUniformScale" ) )
			mNonUniformScale = Q_atoi( val ) != 0;
		else if ( !stricmp( key, "name" ) )
		{
			if ( val )
			{
				strcpy(mName, val);
			}
		}
		else if ( !stricmp( key, "materialImpact" ) )
		{
			ParseMaterialImpact( val );
		}
		else
		{
			theFxHelper.Print( "Unknown key parsing an effect primitive: %s\n", key );
		}

		pairs = pairs->GetNext();
	}

	subGrp = grp->GetSubGroups();

	/* lets chomp on the groups now */
	while ( subGrp )
	{
		key = subGrp->GetName();
		if ( !stricmp( key, "rgb" ) )
			ParseRGB( subGrp );
		else if ( !stricmp( key, "alpha" ) )
			ParseAlpha( subGrp );
		else if ( !stricmp( key, "size" ) || !stricmp( key, "width" ) )
			ParseSize( subGrp );
		else if ( !stricmp( key, "size2" ) || !stricmp( key, "width2" ) )
			ParseSize2( subGrp );
		else if ( !stricmp( key, "length" ) || !stricmp( key, "height" ) )
			ParseLength( subGrp );
		else
		{
			theFxHelper.Print( "Unknown group key parsing a particle: %s\n", key );
		}

		subGrp = subGrp->GetNext();
	}

	return true;
}
