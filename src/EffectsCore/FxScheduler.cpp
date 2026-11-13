#include <math.h>

#if !defined(FX_SCHEDULER_H_INC)
	#include "FxScheduler.h"
#endif

// the cgame exports the effects code calls (the two cgames number them differently)
#ifdef SINGLEPLAYER
#define FX_CG_DOBJ_CALC_BONE            10
#define FX_CG_GET_DOBJ_ORIENTATION      11
#define FX_CG_IMPACT_MARK               13
#else
#define FX_CG_DOBJ_CALC_BONE            12
#define FX_CG_GET_DOBJ_ORIENTATION      13
#define FX_CG_IMPACT_MARK               15
#endif

/* The scheduler's pools and the scheduler. */
FxMemPool<CPrimitiveTemplate> CPrimitiveTemplate::gmMemMgr;
FxMemPool<CFxScheduler::SScheduledEffect> CFxScheduler::SScheduledEffect::gmMemMgr;
CFxScheduler                 theFxScheduler;


CFxScheduler::~CFxScheduler()
{
}

void AxisTransformVector( const float axis[][3], float x, float y, float z, float *out )
{
	/* transform local (x, y, z) by the 3x3 axis into out */
	out[0] = y * axis[1][0] + z * axis[2][0] + x * axis[0][0];
	out[1] = ( x * axis[0][1] + y * axis[1][1] ) + z * axis[2][1];
	out[2] = ( x * axis[0][2] + y * axis[1][2] ) + z * axis[2][2];
}


void CMediaHandles::operator=( const CMediaHandles &that )
{
	unsigned int i;

	mMediaList.clear();
	for ( i = 0; i < that.mMediaList.size(); i++ )
		mMediaList.push_back( that.mMediaList[i] );
}


CFxScheduler::CFxScheduler()
{
	memset( mEffectTemplates, 0, sizeof( mEffectTemplates ) );
}

/* Copies every primitive: the copy owns its own templates. */
void SEffectTemplate::operator=( const SEffectTemplate &that )
{
	mCopy = true;

	strcpy( mEffectName, that.mEffectName );

	mPrimitiveCount = that.mPrimitiveCount;

	for ( int i = 0; i < mPrimitiveCount; i++ )
	{
		mPrimitives[i] = new CPrimitiveTemplate;
		*(mPrimitives[i]) = *(that.mPrimitives[i]);
		/* mark use as a copy so that we know that we should be chucked when used up */
		mPrimitives[i]->mCopy = true;
	}
	if ( 0 )
		theFxHelper.Print( 0 );
#ifdef SINGLEPLAYER
	if ( 0 )
		FX_Init();
#endif
}

void CFxScheduler::Clean( bool bRemoveTemplates, int idToPreserve )
{
	int                         i, j;
	TScheduledEffect::iterator  itr, next;

	/* ditch any scheduled effects */
	itr = mFxSchedule.begin();

	while ( itr != mFxSchedule.end() )
	{
		next = itr;
		next++;

		delete *itr;
		mFxSchedule.erase( itr );

		itr = next;
	}

	if ( bRemoveTemplates )
	{
		/* ditch any effect templates */
		for ( i = 1; i < FX_MAX_EFFECTS; i++ )
		{
			if ( i == idToPreserve )
				continue;

			if ( mEffectTemplates[i].mInUse )
			{
				/* ditch the primitives */
				for ( j = 0; j < mEffectTemplates[i].mPrimitiveCount; j++ )
					delete mEffectTemplates[i].mPrimitives[j];
			}

			mEffectTemplates[i].mInUse = false;
		}

		if ( idToPreserve == 0 )
		{
			mEffectIDs.clear();
		}
		else
		{
			/* clear the effect names, but first get the name of the effect to
			 * preserve, and restore it after clearing. */
			std::string          str;
			TEffectID::iterator  iter;

			for ( iter = mEffectIDs.begin(); iter != mEffectIDs.end(); ++iter )
			{
				if ( (*iter).second == idToPreserve )
				{
					str = (*iter).first;
					break;
				}
			}

			mEffectIDs.clear();

			mEffectIDs[str] = idToPreserve;
		}
	}
}

int CFxScheduler::RegisterEffect( const char *file, bool bHasCorrectPath )
{
	char         sfile[64];
	char         temp[64];
	char        *bufParse;
	std::map<std::string, int>::iterator itr;
	int          len;
	fileHandle_t fh;
	const char  *name;
	char         data[65536];

	/* get an extension-stripped version of the file */
	if ( bHasCorrectPath )
	{
		const char *last = file, *p = file;

		while ( *p )
		{
			if ( *p == '/' || *p == '\\' )
				last = p + 1;
			p++;
		}

		Com_StripExtension( last, sfile );
	}
	else
	{
		Com_StripExtension( file, sfile );
		strlwr( sfile );
	}

	/* see if the specified file is already registered: if so, return its id */
	itr = mEffectIDs.find( sfile );
	if ( itr != mEffectIDs.end() )
		return (*itr).second;

	CGenericParser2 parser;
	bufParse = 0;

	if ( bHasCorrectPath )
	{
		name = file;
	}
	else
	{
		sprintf( temp, "%s.efx", sfile );
		name = temp;
	}

	len = FS_FOpenFileByMode( name, &fh, FS_READ );
	if ( len <= 0 )
	{
		theFxHelper.Print( "Effect file load failed: %s: file not found\n", name );
		return 0;
	}
	if ( (unsigned int)len >= 0xFFFF )
	{
		theFxHelper.Print( "Effect file load failed: %s: file too large\n", name );
		FS_FCloseFile( fh );
		return 0;
	}

	FS_Read( data, len, fh );
	data[len] = 0;
	bufParse = data;
	parser.Parse( &bufParse, 1, 0 );
	FS_FCloseFile( fh );

	return ParseEffect( sfile, parser.GetBaseParseGroup() );
}

int CFxScheduler::ParseEffect( const char *file, CGPGroup *base )
{
	CGPGroup           *primitiveGroup;
	CPrimitiveTemplate *prim;
	const char         *grpName;
	SEffectTemplate    *effect;
	EPrimType           type;
	int                 handle;

	effect = GetNewEffectTemplate( &handle, file );

	if ( !handle || !effect )
	{
		/* failure */
		return 0;
	}

	primitiveGroup = base->GetSubGroups();

	while ( primitiveGroup )
	{
		grpName = primitiveGroup->GetName();

		/* huge stricmp lists suxor */
		if ( !stricmp( grpName, "particle" ) )
			type = Particle;
		else if ( !stricmp( grpName, "line" ) )
			type = Line;
		else if ( !stricmp( grpName, "tail" ) )
			type = Tail;
		else if ( !stricmp( grpName, "sound" ) )
			type = Sound;
		else if ( !stricmp( grpName, "cylinder" ) )
			type = Cylinder;
		else if ( !stricmp( grpName, "electricity" ) )
			type = Electricity;
		else if ( !stricmp( grpName, "emitter" ) )
			type = Emitter;
		else if ( !stricmp( grpName, "decal" ) )
			type = Decal;
		else if ( !stricmp( grpName, "orientedparticle" ) )
			type = OrientedParticle;
		else if ( !stricmp( grpName, "fxrunner" ) )
			type = FxRunner;
		else if ( !stricmp( grpName, "light" ) )
			type = Light;
		else if ( !stricmp( grpName, "cameraShake" ) )
			type = CameraShake;
		else if ( !stricmp( grpName, "flash" ) )
			type = ScreenFlash;
		else
			type = None;

		if ( type != None )
		{
			prim = new CPrimitiveTemplate;
			prim->mType = type;
			prim->ParsePrimitive( primitiveGroup );

			/* add our primitive template to the effect list */
			AddPrimitiveToEffect( effect, prim );
		}

		primitiveGroup = primitiveGroup->GetNext();
	}
	return handle;
}

void CFxScheduler::AddPrimitiveToEffect( SEffectTemplate *fx, CPrimitiveTemplate *prim )
{
	int ct = fx->mPrimitiveCount;

	if ( ct >= FX_MAX_EFFECT_COMPONENTS )
	{
		theFxHelper.Print( "FxScheduler:  Error--too many primitives in an effect\n" );
	}
	else
	{
		fx->mPrimitives[ct] = prim;
		fx->mPrimitiveCount++;
	}
}

SEffectTemplate * CFxScheduler::GetNewEffectTemplate( int *id, const char *file )
{
	SEffectTemplate *effect;

	/* wanted zero to be a bogus effect ID, so we just skip it */
	for ( int i = 1; i < FX_MAX_EFFECTS; i++ )
	{
		effect = &mEffectTemplates[i];

		if ( !effect->mInUse )
		{
			*id = i;
			memset( effect, 0, sizeof( SEffectTemplate ) );

			/* if we are a copy, we really won't have a name that we care about saving for later */
			if ( file )
			{
				mEffectIDs[file] = i;
				strcpy( effect->mEffectName, file );
			}

			effect->mInUse = true;
			return effect;
		}
	}

	theFxHelper.Print( "FxScheduler:  Error--reached max effects\n" );
	*id = 0;
	return 0;
}

SEffectTemplate * CFxScheduler::GetEffectCopy( char *file, int *newHandle )
{
	return ( GetEffectCopy( mEffectIDs[file], newHandle ) );
}

SEffectTemplate * CFxScheduler::GetEffectCopy( int fxHandle, int *newHandle )
{
	if ( fxHandle < 1 || fxHandle >= FX_MAX_EFFECTS || !mEffectTemplates[fxHandle].mInUse )
	{
		/* didn't even request a valid effect to copy */
		theFxHelper.Print( "FxScheduler: Bad effect file copy request\n" );

		*newHandle = 0;
		return 0;
	}

	/* copies shouldn't have names, otherwise they could trash our stl map used for getting ID from name */
	SEffectTemplate *copy = GetNewEffectTemplate( newHandle, NULL );

	if ( copy && *newHandle )
	{
		/* do the effect copy and mark us as what we are */
		*copy = mEffectTemplates[fxHandle];
		copy->mCopy = true;

		return copy;
	}

	/* no space left to return an effect */
	*newHandle = 0;
	return 0;
}

CPrimitiveTemplate *CFxScheduler::GetPrimitiveCopy( SEffectTemplate *effectCopy, char *componentName )
{
	if ( !effectCopy || !effectCopy->mInUse )
		return NULL;

	for ( int i = 0; i < effectCopy->mPrimitiveCount; i++ )
	{
		if ( !stricmp( effectCopy->mPrimitives[i]->mName, componentName ) )
		{
			/* we found a match, so return it */
			return effectCopy->mPrimitives[i];
		}
	}

	/* bah, no good */
	return NULL;
}

void ReportPlayEffectError( int id )
{
	theFxHelper.Print( "CFxScheduler::PlayEffect called with invalid effect ID: %i\n", id );
}

void CFxScheduler::PlayEffect( int id, const float *origin )
{
	vec3_t axis[3];

	VectorSet( axis[0], 0, 0, 1 );
	VectorSet( axis[1], 1, 0, 0 );
	VectorSet( axis[2], 0, 1, 0 );

	PlayEffect( id, origin, axis, 0 );
}

void CFxScheduler::PlayEffect( int id, const float *origin, const float *forward )
{
	vec3_t axis[3];

	/* we have a forward vector, so we can build the axis from it */
	VectorCopy( forward, axis[0] );
	MakeNormalVectors( forward, axis[1], axis[2] );

	PlayEffect( id, origin, axis, 0 );
}

void CFxScheduler::PlayEffect( const char *file, const float *origin, const float (*axis)[3], const SFxBoltInfo *bolt )
{
	char sfile[MAX_QPATH];

	/* get an extension stripped version of the file */
	Com_StripExtension( file, sfile );

	PlayEffect( mEffectIDs[sfile], origin, axis, bolt );
}

int totalPrimitives;
int totalEffects;

/* Spawns or schedules every primitive of an effect. */
void CFxScheduler::PlayEffect( int id, const float *origin, const float (*axis)[3], const SFxBoltInfo *bolt )
{
	SEffectTemplate    *fx;
	CPrimitiveTemplate *prim;
	int      i;
	int      t;
	int      count;
	int      delay;
	int      total;
	SScheduledEffect *sfx;
	float    factor;
	orientation_t orient;

	factor = 0.0f;

	if ( id < FX_EFFECT_ID_FIRST || id >= FX_MAX_EFFECTS || !mEffectTemplates[id].mInUse )
	{
		re_SetIgnorePrecacheErrors(1);
		id = theFxScheduler.RegisterEffect( "fx/error.efx", 0 );
		re_SetIgnorePrecacheErrors(0);
		if ( !id )
		{
			/* now you've done it! */
			ReportPlayEffectError( id );
			return;
		}
	}

	/* don't bother scheduling the effect if the system is frozen or off */
	if ( !fx_freeze->integer && fx_enable->integer )
	{
		if ( bolt && bolt->dobjHandle >= 0 )
		{
			if ( !FX_GetBoneOrientation( bolt, &orient ) )
				return;
		}
		else
		{
			if ( origin )
				VectorCopy( origin, orient.origin );
			else
				VectorClear( orient.origin );
			AxisCopy( (vec3_t *)axis, orient.axis );
		}

		fx    = &mEffectTemplates[id];
		total = 0;
		for ( i = 0; i < fx->mPrimitiveCount; i++ )
		{
			++totalPrimitives;
			prim = fx->mPrimitives[i];

			/* cull range is squared */
			if ( prim->mCullRange
				&& VectorDistanceSquared( origin, theFxHelper.mCamera.origin ) > (float)( prim->mCullRange * prim->mCullRange ) )
				continue;

			count = prim->mSpawnCount.GetRoundedVal();

			/* a copy keeps a reference count so the template outlives its bits */
			if ( prim->mCopy )
				prim->mRefCount = count;

			if ( prim->mSpawnFlags & FX_EVEN_DISTRIBUTION )
				factor = (float)fabs( prim->mSpawnDelay.GetMax() - prim->mSpawnDelay.GetMin() ) / (float)count;

			total += count;

			/* schedule the random number of bits */
			for ( t = 0; t < count; t++ )
			{
				++totalEffects;
				if ( prim->mSpawnFlags & FX_EVEN_DISTRIBUTION )
					delay = (int)( (float)t * factor );
				else
					delay = (int)prim->mSpawnDelay.GetVal();

				/* if the delay is so small, we may as well just create this bit right now */
				if ( delay < 1 )
				{
					CreateEffect( prim, bolt, orient.origin, orient.axis, -delay );
				}
				else
				{
					sfx = new SScheduledEffect;
					if ( sfx )
					{
						sfx->mStartTime      = theFxHelper.mTime + delay;
						sfx->mEffectID       = id;
						sfx->mPrimitiveIndex = i;

						if ( bolt )
						{
							sfx->mBolt.dobjHandle = bolt->dobjHandle;
							sfx->mBolt.boneIndex  = bolt->boneIndex;
						}
						else
						{
							sfx->mBolt.dobjHandle = -1;
							sfx->mBolt.boneIndex  = -1;
						}

						if ( bolt && bolt->dobjHandle >= 0 )
						{
							if ( bolt->boneIndex < 0 )
								AxisCopy( (vec3_t *)axis, sfx->mAxis );
						}
						else
						{
							if ( origin )
								VectorCopy( origin, sfx->mOrigin );
							else
								VectorClear( sfx->mOrigin );
							AxisCopy( (vec3_t *)axis, sfx->mAxis );
						}

						mFxSchedule.push_front( sfx );
					}
				}
			}
		}

		if ( total && fx_count->integer )
			((void (*)( float *, int, unsigned int *, int ))re.AddPlume)(
					orient.origin, total, (unsigned int *)colorYellow, 3000 );

		/* a temporary template is consumed by playing it once */
		if ( fx->mCopy )
			fx->mInUse = 0;
	}
}

void CFxScheduler::PlayEffect( const char *file, const float *origin )
{
	char sfile[MAX_QPATH];

	/* get an extension stripped version of the file */
	Com_StripExtension( file, sfile );

	PlayEffect( mEffectIDs[sfile], origin );
}

void CFxScheduler::PlayEffect( const char *file, const float *origin, const float *forward )
{
	char sfile[MAX_QPATH];

	/* get an extension stripped version of the file */
	Com_StripExtension( file, sfile );

	PlayEffect( mEffectIDs[sfile], origin, forward );
}

void CFxScheduler::AddScheduledEffects()
{
	TScheduledEffect::iterator itr, next;
	SScheduledEffect   *schedEffect;
	CPrimitiveTemplate *prim;
	orientation_t ori;

	if ( !fx_enable->integer )
		return;

	itr = mFxSchedule.begin();
	while ( itr != mFxSchedule.end() )
	{
		next = itr;
		next++;

		schedEffect = *itr;
		if ( *schedEffect <= theFxHelper.mTime )
		{
			prim = mEffectTemplates[schedEffect->mEffectID].mPrimitives[schedEffect->mPrimitiveIndex];

			if ( schedEffect->mBolt.dobjHandle >= 0 )
			{
				FX_GetBoneOrientation( &schedEffect->mBolt, &ori );
				schedEffect = *itr;
				CreateEffect( prim, &schedEffect->mBolt, ori.origin, ori.axis, theFxHelper.mTime - schedEffect->mStartTime );
			}
			else
			{
				CreateEffect( prim, &schedEffect->mBolt, schedEffect->mOrigin, schedEffect->mAxis, theFxHelper.mTime - schedEffect->mStartTime );
			}

			/* get 'em out of there */
			delete *itr;
			mFxSchedule.erase( itr );
		}
		itr = next;
	}

	/* add all active effects into the scene */
	FX_Add();
}

/*
============================
CFxScheduler::CreateEffect
============================
*/
void CFxScheduler::CreateEffect( CPrimitiveTemplate *fx, const SFxBoltInfo *bolt, const float *origin, const float (*axis)[3], int lateTime )
{
	vec3_t  org, org2, temp, vel, accel, sRGB, eRGB, ang, angDelta, ax[3];
	trace_t tr;
	CFxBoltFramePtr boltFrame;

	/* We may modify the axis, so make a work copy */
	AxisCopy( (vec3_t *)axis, ax );
	if ( fx->mSpawnFlags & FX_RAND_ROT_AROUND_FWD )
	{
		RotatePointAroundVector( ax[1], ax[0], axis[1], (float)rand() / 32768.0f * 360.0f );
		CrossProduct( ax[0], ax[1], ax[2] );
	}

	/* Origin calculations */
	if ( fx->mSpawnFlags & FX_CHEAP_ORG_CALC )
		VectorSet( org, fx->mOrigin1X.GetVal(), fx->mOrigin1Y.GetVal(), fx->mOrigin1Z.GetVal() );
	else
	{
		AxisTransformVector( ax, fx->mOrigin1X.GetVal(), fx->mOrigin1Y.GetVal(), fx->mOrigin1Z.GetVal(), org );
	}

	/* We always add our calculated offset to the passed in origin... */
	VectorAdd( org, origin, org );

	/* Now, we may need to calc a point on a sphere/ellipsoid/cylinder/disk and add that to it */
	if ( fx->mSpawnFlags & FX_ORG_ON_SPHERE )
	{
		float x, y, sinX, cosX, sinY, cosY;
		float width, height, w;

		x = ( ( (float)rand() / 32768.0f * 360.0f ) * M_PI ) / 180.0f;
		SinCos( x, &sinX, &cosX );
		y = ( ( (float)rand() / 32768.0f * 180.0f ) * M_PI ) / 180.0f;
		SinCos( y, &sinY, &cosY );

		width = fx->mRadius.GetVal();
		height = fx->mHeight.GetVal();

		/* calculate point on ellipse */
		w = width * sinY;
		VectorSet( temp, w * sinX, w * cosX, height * cosY );
		VectorAdd( temp, org, org );

		if ( fx->mSpawnFlags & FX_AXIS_FROM_SPHERE )
		{
			/* well, we will now override the axis at the users request */
			VectorNormalize2( temp, ax[0] );
			MakeNormalVectors( ax[0], ax[1], ax[2] );
		}
	}
	else if ( fx->mSpawnFlags & FX_ORG_ON_CYLINDER )
	{
		vec3_t pt;
		float  cyl[2];   /* axial offset, radius */

		/* set up our point, then rotate around the current direction to.  Make unrotated cylinder centered around 0,0,0 */
		cyl[0] = ( 2.0f * ( (float)rand() / 32768.0f ) - 1.0f ) * fx->mHeight.GetVal() * 0.5f;
		cyl[1] = fx->mRadius.GetVal();
		VectorScale( ax[1], cyl[1], pt );
		VectorMA( pt, cyl[0], ax[0], pt );
		RotatePointAroundVector( temp, ax[0], pt, (float)rand() / 32768.0f * 360.0f );

		VectorAdd( temp, org, org );

		if ( fx->mSpawnFlags & FX_AXIS_FROM_SPHERE )
		{
			vec3_t up = { 0, 0, 1 };

			/* well, we will now override the axis at the users request */
			VectorNormalize2( temp, ax[0] );

			if ( ax[0][2] == 1.0f )
			{
				/* readjust up */
				VectorSet( up, 0, 1, 0 );
			}

			CrossProduct( up, ax[0], ax[1] );
			CrossProduct( ax[0], ax[1], ax[2] );
		}
	}

	/* There are only a few types that really use velocity and acceleration, so do extra work for those types */
	if ( fx->mType == Particle || fx->mType == OrientedParticle || fx->mType == Tail || fx->mType == Emitter )
	{
		int spawnFlags = fx->mSpawnFlags;

		/* Velocity calculations */
		if ( spawnFlags & FX_VEL_IS_ABSOLUTE )
			VectorSet( vel, fx->mVelX.GetVal(), fx->mVelY.GetVal(), fx->mVelZ.GetVal() );
		else
		{
			float axisUp[3] = { ax[2][0], ax[2][1], ax[2][2] };
			float compUp, compRight, compFwd;
			compUp = fx->mVelZ.GetVal();
			compRight = fx->mVelY.GetVal();
			compFwd = fx->mVelX.GetVal();
			vel[0] = ( (float)( compRight * ax[1][0] ) + compUp * axisUp[0] ) + compFwd * ax[0][0];
			vel[1] = ( (float)( compRight * ax[1][1] ) + compUp * axisUp[1] ) + compFwd * ax[0][1];
			vel[2] = compUp    * axisUp[2] + compFwd * ax[0][2] + compRight * ax[1][2];
		}

		if ( spawnFlags & FX_AFFECTED_BY_WIND )
			Com_Printf( "FX_PORT wind TBD.\n" );

		/* Acceleration calculations */
		if ( fx->mSpawnFlags & FX_ACCEL_IS_ABSOLUTE )
			VectorSet( accel, fx->mAccelX.GetVal(), fx->mAccelY.GetVal(), fx->mAccelZ.GetVal() );
		else
		{
			float cUp, cRight, cFwd;
			cUp = fx->mAccelZ.GetVal();
			cRight = fx->mAccelY.GetVal();
			cFwd = fx->mAccelX.GetVal();
			accel[0] = ( ( (float)( cRight * ax[1][0] ) ) + cUp * ax[2][0] ) + cFwd * ax[0][0];
			accel[1] = ( ( (float)( cRight * ax[1][1] ) ) + cUp * ax[2][1] ) + cFwd * ax[0][1];
			accel[2] = cUp    * ax[2][2] + cFwd * ax[0][2] + cRight * ax[1][2];
		}

		/* Gravity is completely decoupled from acceleration since it is __always__ absolute */
		accel[2] += fx->mGravity.GetVal();

		/* There may be a lag between when the should be created and when it actually gets created.
		 * Here we attempt to compensate for this using the velocity and acceleration of the effect */
		if ( lateTime > 0 )
		{
			float ftime, time2;
			int   i;

			ftime = lateTime * 0.001f;
			time2 = ftime * ftime * 0.5f;
			VectorMA( vel, ftime, accel, vel );
			for ( i = 0; i < 3; ++i )
				org[i] += vel[i] * ( time2 + ftime );
		}
	}

	/* Line type primitives work with an origin2, so do the extra work for them */
	if ( fx->mType == Line || fx->mType == Electricity )
	{
		/* We may have to do a trace to find our endpoint */
		if ( fx->mSpawnFlags & FX_ORG2_FROM_TRACE )
		{
			VectorMA( org, 16384.0f, ax[0], temp );

			if ( fx->mSpawnFlags & FX_ORG2_IS_OFFSET )
			{
				/* add a random flair to the endpoint...note: org2 will have to be pretty large to affect this much */
				if ( fx->mSpawnFlags & FX_CHEAP_ORG2_CALC )
				{
					float dx, dy, dz;
					dx = fx->mOrigin2X.GetVal();
					dy = fx->mOrigin2Y.GetVal();
					dz = fx->mOrigin2Z.GetVal();
					temp[0] = dx + temp[0];
					temp[1] = dy + temp[1];
					temp[2] = dz + temp[2];
				}
				else
				{
					vec3_t world;
					AxisTransformVector( ax, fx->mOrigin2X.GetVal(), fx->mOrigin2Y.GetVal(), fx->mOrigin2Z.GetVal(), world );
					VectorAdd( world, temp, temp );
				}
			}

			tr.fraction = 1.0;
			CM_Trace( &tr, org, temp,
#ifdef SINGLEPLAYER
			          NULL, NULL, 0, vec3_origin, 1, 0, NULL );
#else
			          NULL, NULL, 0, 1, 0, NULL );
#endif
			tr.entityNum = ENTITYNUM_WORLD;
			if ( tr.fraction == 1.0 )
				tr.entityNum = ENTITYNUM_NONE;

			/* Now that we have the trace, we can calculate our origin2 */
			VectorCopy( tr.endpos, org2 );

			if ( fx->mSpawnFlags & FX_TRACE_IMPACT_FX )
				PlayEffect( fx->mImpactFxHandles.GetHandle(), org2, tr.normal );
		}
		else
		{
			if ( fx->mSpawnFlags & FX_CHEAP_ORG2_CALC )
				VectorSet( org2, fx->mOrigin2X.GetVal(), fx->mOrigin2Y.GetVal(), fx->mOrigin2Z.GetVal() );
			else
			{
				float ofsX, ofsY, ofsZ;
				ofsZ = fx->mOrigin2Z.GetVal();
				ofsY = fx->mOrigin2Y.GetVal();
				ofsX = fx->mOrigin2X.GetVal();
				org2[0] = ( ( (float)( ofsY * ax[1][0] ) ) + ofsZ * ax[2][0] ) + ofsX * ax[0][0];
				org2[1] = ( ( (float)( ofsY * ax[1][1] ) ) + ofsZ * ax[2][1] ) + ofsX * ax[0][1];
				org2[2] = ofsZ * ax[2][2] + ofsX * ax[0][2] + ofsY * ax[1][2];
			}

			VectorAdd( org2, origin, org2 );
		}
	}

	/* handle RGB color, but only for types that will use it */
	if ( fx->mType != Sound && fx->mType != FxRunner && fx->mType != CameraShake )
	{
		if ( fx->mSpawnFlags & FX_RGB_COMPONENT_INTERP )
		{
			float perc = ( (float)rand() / 32768.0f );

			sRGB[0] = fx->mRedStart.GetVal( perc );
			sRGB[1] = fx->mGreenStart.GetVal( perc );
			sRGB[2] = fx->mBlueStart.GetVal( perc );
			eRGB[0] = fx->mRedEnd.GetVal( perc );
			eRGB[1] = fx->mGreenEnd.GetVal( perc );
			eRGB[2] = fx->mBlueEnd.GetVal( perc );
		}
		else
		{
			VectorSet( sRGB, fx->mRedStart.GetVal(), fx->mGreenStart.GetVal(), fx->mBlueStart.GetVal() );
			VectorSet( eRGB, fx->mRedEnd.GetVal(), fx->mGreenEnd.GetVal(), fx->mBlueEnd.GetVal() );
		}
	}

	if ( ( fx->mFlags & FX_RELATIVE ) && bolt && bolt->dobjHandle >= 0 )
	{
		boltFrame = CFxBoltFrame::Acquire( bolt );
		if ( !boltFrame.IsValid() )
			return;
		if ( !boltFrame.Get()->GetOrientation() )
			return;
	}

	/* Now create the appropriate primitive type */
	switch ( fx->mType )
	{
		case Particle:
			FX_AddParticle( boltFrame, org, vel, accel,
			                fx->mNonUniformScale,
			                fx->mSizeStart.GetVal(), fx->mSizeEnd.GetVal(), fx->mSizeParm.GetVal(),
			                fx->mSize2Start.GetVal(), fx->mSize2End.GetVal(), fx->mSize2Parm.GetVal(),
			                fx->mAlphaStart.GetVal(), fx->mAlphaEnd.GetVal(), fx->mAlphaParm.GetVal(),
			                sRGB, eRGB, fx->mRGBParm.GetVal(),
			                fx->mRotation.GetVal(), fx->mRotationDelta.GetVal(),
			                fx->mMin, fx->mMax, fx->mElasticity.GetVal(),
			                fx->mDeathFxHandles.GetHandle(), fx->mImpactFxHandles.GetHandle(),
			                (int)fx->mLife.GetVal(), fx->mMediaHandles.GetHandle(), fx->mFlags );
			break;

		case Line:
			FX_AddLine( boltFrame, org, org2,
			            fx->mSizeStart.GetVal(), fx->mSizeEnd.GetVal(), fx->mSizeParm.GetVal(),
			            fx->mAlphaStart.GetVal(), fx->mAlphaEnd.GetVal(), fx->mAlphaParm.GetVal(),
			            sRGB, eRGB, fx->mRGBParm.GetVal(),
			            (int)fx->mLife.GetVal(), fx->mMediaHandles.GetHandle(), fx->mFlags );
			break;

		case Tail:
			FX_AddTail( boltFrame, org, vel, accel,
			            fx->mSizeStart.GetVal(), fx->mSizeEnd.GetVal(), fx->mSizeParm.GetVal(),
			            fx->mLengthStart.GetVal(), fx->mLengthEnd.GetVal(), fx->mLengthParm.GetVal(),
			            fx->mAlphaStart.GetVal(), fx->mAlphaEnd.GetVal(), fx->mAlphaParm.GetVal(),
			            sRGB, eRGB, fx->mRGBParm.GetVal(),
			            fx->mMin, fx->mMax, fx->mElasticity.GetVal(),
			            fx->mDeathFxHandles.GetHandle(), fx->mImpactFxHandles.GetHandle(),
			            (int)fx->mLife.GetVal(), fx->mMediaHandles.GetHandle(), fx->mFlags );
			break;

		case Electricity:
			FX_AddElectricity( boltFrame, org, org2,
			                   fx->mSizeStart.GetVal(), fx->mSizeEnd.GetVal(), fx->mSizeParm.GetVal(),
			                   fx->mAlphaStart.GetVal(), fx->mAlphaEnd.GetVal(), fx->mAlphaParm.GetVal(),
			                   sRGB, eRGB, fx->mRGBParm.GetVal(),
			                   fx->mElasticity.GetVal(),
			                   (int)fx->mLife.GetVal(), fx->mMediaHandles.GetHandle(), fx->mFlags );
			break;

		case Cylinder:
			FX_AddCylinder( boltFrame, org, ax[0],
			                fx->mSizeStart.GetVal(), fx->mSizeEnd.GetVal(), fx->mSizeParm.GetVal(),
			                fx->mSize2Start.GetVal(), fx->mSize2End.GetVal(), fx->mSize2Parm.GetVal(),
			                fx->mLengthStart.GetVal(), fx->mLengthEnd.GetVal(), fx->mLengthParm.GetVal(),
			                fx->mAlphaStart.GetVal(), fx->mAlphaEnd.GetVal(), fx->mAlphaParm.GetVal(),
			                sRGB, eRGB, fx->mRGBParm.GetVal(),
			                (int)fx->mLife.GetVal(), fx->mMediaHandles.GetHandle(), fx->mFlags );
			break;

		case Emitter:
		{
			DObj  *model;

			VectorSet( ang, fx->mAngle1.GetVal(), fx->mAngle2.GetVal(), fx->mAngle3.GetVal() );
			vectoangles( ax[0], temp );
			VectorAdd( ang, temp, ang );
			VectorSet( angDelta, fx->mAngle1Delta.GetVal(), fx->mAngle2Delta.GetVal(), fx->mAngle3Delta.GetVal() );
			model = (DObj *)fx->mMediaHandles.GetHandle();

			FX_AddEmitter( boltFrame, org, vel, accel,
			               fx->mSizeStart.GetVal(), fx->mSizeEnd.GetVal(), fx->mSizeParm.GetVal(),
			               fx->mAlphaStart.GetVal(), fx->mAlphaEnd.GetVal(), fx->mAlphaParm.GetVal(),
			               sRGB, eRGB, fx->mRGBParm.GetVal(),
			               ang, angDelta,
			               fx->mMin, fx->mMax, fx->mElasticity.GetVal(),
			               fx->mDeathFxHandles.GetHandle(), fx->mImpactFxHandles.GetHandle(),
			               fx->mEmitterFxHandles.GetHandle(),
			               fx->mDensity.GetVal(), fx->mVariance.GetVal(),
			               (int)fx->mLife.GetVal(), model, fx->mFlags );
			break;
		}

		case Decal:
		{
			float rotation, alpha, size;

			rotation = fx->mRotation.GetVal();
			alpha = fx->mAlphaStart.GetVal();
			size = fx->mSizeStart.GetVal();
			VM_Call( cgvm, FX_CG_IMPACT_MARK, fx->mMediaHandles.GetHandle(), org, ax,
			         *(int *)&rotation, *(int *)&sRGB[0], *(int *)&sRGB[1], *(int *)&sRGB[2],
			         *(int *)&alpha, 1, *(int *)&size, 0,
			         (int)fx->mLife.GetVal() );
			break;
		}

		case OrientedParticle:
			FX_AddOrientedParticle( boltFrame, ax[0], org, vel, accel,
			                        fx->mNonUniformScale,
			                        fx->mSizeStart.GetVal(), fx->mSizeEnd.GetVal(), fx->mSizeParm.GetVal(),
			                        fx->mSize2Start.GetVal(), fx->mSize2End.GetVal(), fx->mSize2Parm.GetVal(),
			                        fx->mAlphaStart.GetVal(), fx->mAlphaEnd.GetVal(), fx->mAlphaParm.GetVal(),
			                        sRGB, eRGB, fx->mRGBParm.GetVal(),
			                        fx->mRotation.GetVal(), fx->mRotationDelta.GetVal(),
			                        fx->mMin, fx->mMax, fx->mElasticity.GetVal(),
			                        fx->mDeathFxHandles.GetHandle(), fx->mImpactFxHandles.GetHandle(),
			                        (int)fx->mLife.GetVal(), fx->mMediaHandles.GetHandle(), fx->mFlags );
			break;

		case Sound:
			theFxHelper.PlaySound( org, ENTITYNUM_NONE, fx->mMediaHandles.GetHandle() );
			break;

		case FxRunner:
			PlayEffect( fx->mPlayFxHandles.GetHandle(), org, ax, boltFrame.IsValid() ? &boltFrame.Get()->mBolt : 0 );
			break;

		case Light:
			FX_AddLight( boltFrame, org,
			             fx->mSizeStart.GetVal(), fx->mSizeEnd.GetVal(), fx->mSizeParm.GetVal(),
			             sRGB, eRGB, fx->mRGBParm.GetVal(),
			             (int)fx->mLife.GetVal(), fx->mFlags );
			break;

		case CameraShake:
			theFxHelper.CameraShake( org, fx->mElasticity.GetVal(), (int)fx->mRadius.GetVal(), (int)fx->mLife.GetVal() );
			break;

		case ScreenFlash:
			FX_AddFlash( org, sRGB, eRGB, fx->mRGBParm.GetVal(),
			             (int)fx->mLife.GetVal(), fx->mMediaHandles.GetHandle(), fx->mFlags );
			break;

		default:
			break;
	}

	if ( fx->mCopy )
	{
		--fx->mRefCount;
		if ( fx->mRefCount <= 0 )
		{
			delete fx;
		}
	}
}

/*
 * Save or restore the scheduler's state: the effect names with their ids and
 * the list of scheduled effects.
 */
void CFxScheduler::Archive( CFxArchive &ar )
{
	if ( ar.reading )
	{
		short index;            /* remap-table slot */
		int     count;
		int     remaining;

		/* Rebuild the effect-id remap table from (int16 slot, name) pairs, ended
		 * by a zero slot; each name is registered again. */
		{
			char            effectName[256];
			byte nameLen;

			ar.ReadData( (byte *)&index, 2 );
			while ( (unsigned short)index )
			{
				nameLen = ar.ReadByte();
				if ( nameLen )
				{
					ar.ReadData( (byte *)effectName, nameLen );
					effectName[nameLen] = 0;
					ar.table[index] = RegisterEffect( effectName, 0 );
				}
				ar.ReadData( (byte *)&index, 2 );
			}
		}

		/* Then a 4-byte count followed by that many serialized scheduled
		 * effects. */
		count = ar.ReadInt();
		if ( count )
		{
			remaining = count;
			do
			{
				SScheduledEffect *effect;
				int               effectId;
				int               primIndex;

				effect = new SScheduledEffect;
				effect->Archive( ar );
				effectId = effect->mEffectID;

				/* Re-link the effect only if its owning effect template still exists
				 * and still declares the primitive the effect targets; else drop it. */
				if ( effectId > 0
					&& mEffectTemplates[effectId].mInUse
					&& (primIndex = effect->mPrimitiveIndex, primIndex >= 0)
					&& primIndex < mEffectTemplates[effectId].mPrimitiveCount
					&& mEffectTemplates[effectId].mPrimitives[primIndex] )
				{
					mFxSchedule.push_back( effect );
				}
				else
				{
					delete effect;
				}
				--remaining;
			}
			while ( remaining );
		}
	}
	else
	{
		std::map<std::string, int>::iterator   itr;
		std::list<SScheduledEffect *>::iterator sched;
		const char     *name;
		int             len;
		int             id;

		/* Write the effect-name -> id map in key order: each entry writes its
		 * id (int16), name length (byte) and name. */
		for ( itr = theFxScheduler.mEffectIDs.begin(); itr != theFxScheduler.mEffectIDs.end(); ++itr )
		{
			name = (*itr).first.c_str();
			id   = (*itr).second;
			len  = strlen( name );
			if ( len >= 256 )
				Com_Error(ERR_DROP, "\x15" "Found effect name > 255 characters while saving effects state\n");

			ar.WriteShort( id );
			ar.WriteByte( (char)len );
			if ( len )
				ar.WriteData( (byte *)name, len );
		}
		ar.WriteShort( 0 );   /* a zero slot terminates the list */
		ar.WriteInt( mFxSchedule.size() );

		/* Then walk the live scheduled-effect list and serialize each entry. */
		for ( sched = theFxScheduler.mFxSchedule.begin(); sched != theFxScheduler.mFxSchedule.end(); ++sched )
			( *sched )->Archive( ar );
	}
}

/*
 * Save or load one scheduled effect: the effect id (a 16-bit slot, remapped
 * through the archive's table on load), primitive index, start time, bolt,
 * origin and axis.
 */
void CFxScheduler::SScheduledEffect::Archive( CFxArchive &ar )
{
	ar.ArchiveEffectID( &mEffectID );
	FX_AR_FIELD( ar, mPrimitiveIndex );
	FX_AR_FIELD( ar, mStartTime );
	FX_AR_FIELD( ar, mBolt );
	FX_AR_FIELD( ar, mOrigin );
	FX_AR_FIELD( ar, mAxis[0] );
	FX_AR_FIELD( ar, mAxis[1] );
	FX_AR_FIELD( ar, mAxis[2] );
}
