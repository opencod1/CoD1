#include <math.h>

#if !defined(FX_SCHEDULER_H_INC)
	#include "FxScheduler.h"
#endif


SFxHelper::SFxHelper()
{
	mTime = 0;
	mOldTime = 0;
	mFrameTime = 0;
	mTimeFrozen = 0;
}

void SFxHelper::Init()
{
	mRealTime = 0;
	mTime = 0;
	mOldTime = 0;
	mFrameTime = 0;
	mTimeFrozen = 0;
}

void SFxHelper::Print( const char *msg, ... )
{
	va_list argptr;
	char    text[1024];

	va_start( argptr, msg );
	vsprintf( text, msg, argptr );
	va_end( argptr );

	Com_Printf( text );
}

void SFxHelper::AdjustTime( int realTime )
{
	if ( fx_freeze->integer )
	{
		mFrameTime = 0;
		mRealTime = realTime;
		return;
	}

	if ( !mRealTime )
	{
		mFrameTime = 0;
	}
	else
	{
		mFrameTime = realTime - mRealTime;
		if ( mFrameTime < 0 )
			mFrameTime = 0;
		else if ( mFrameTime > 200 )
			mFrameTime = 200;
	}

	mOldTime = mTime;
	mTime = mFrameTime + mTime;
	mRealTime = realTime;
}

/* Builds the cull planes for this view: the view plane, the four sides of
 * the frustum and, when zfar is set, a far plane. */
void SFxHelper::AdjustCamera( refdef_t *refdef, float zfar )
{
	float  angle;
	float  s;
	float  c;
	int    i;

	VectorCopy( refdef->vieworg, mCamera.origin );
	VectorCopy( refdef->viewaxis[0], mCamera.planes[0].normal );
	angle = refdef->fov_x * M_PI / 360.0f;
	SinCos( angle, &s, &c );
	VectorScale( refdef->viewaxis[0], s, mCamera.planes[1].normal );
	VectorMA( mCamera.planes[1].normal, c, refdef->viewaxis[1], mCamera.planes[1].normal );
	VectorScale( refdef->viewaxis[0], s, mCamera.planes[2].normal );
	VectorMA( mCamera.planes[2].normal, -c, refdef->viewaxis[1], mCamera.planes[2].normal );
	angle = refdef->fov_y * M_PI / 360.0f;
	SinCos( angle, &s, &c );
	VectorScale( refdef->viewaxis[0], s, mCamera.planes[3].normal );
	VectorMA( mCamera.planes[3].normal, c, refdef->viewaxis[2], mCamera.planes[3].normal );
	VectorScale( refdef->viewaxis[0], s, mCamera.planes[4].normal );
	VectorMA( mCamera.planes[4].normal, -c, refdef->viewaxis[2], mCamera.planes[4].normal );
	mCamera.numPlanes = 5;
	if ( zfar > 0.0f )
	{
		VectorNegate( refdef->viewaxis[0], mCamera.planes[5].normal );
		mCamera.numPlanes = 6;
	}

	for ( i = 0; i < mCamera.numPlanes; ++i )
	{
		mCamera.planes[i].dist = mCamera.planes[i].normal[0] * mCamera.origin[0]
		                             + mCamera.planes[i].normal[2] * mCamera.origin[2]
		                             + mCamera.planes[i].normal[1] * mCamera.origin[1];
	}
	if ( zfar > 0.0f )
		mCamera.planes[5].dist = mCamera.planes[5].dist - zfar;
}

bool SFxHelper::CullSphere( const float *origin, float radius )
{
	int                 i;
	const FxCullPlane  *plane;

	plane = theFxHelper.mCamera.planes;
	for ( i = 0; i < theFxHelper.mCamera.numPlanes; ++i, ++plane )
	{
		if ( plane->normal[0] * origin[0] + plane->normal[2] * origin[2] + origin[1] * plane->normal[1]
		     + radius < plane->dist )
			return 1;
	}
	return 0;
}

bool SFxHelper::CullCylinder( const float *p1, const float *p2, float radius1, float radius2 )
{
	int                 i;
	const FxCullPlane  *plane;

	plane = theFxHelper.mCamera.planes;
	for ( i = 0; i < theFxHelper.mCamera.numPlanes; ++i, ++plane )
	{
		if ( ( p1[2] * plane->normal[2] + p1[1] * plane->normal[1] ) + p1[0] * plane->normal[0]
		     + radius1 < plane->dist )
		{
			if ( ( p2[2] * plane->normal[2] + p2[1] * plane->normal[1] ) + p2[0] * plane->normal[0]
			     + radius2 < plane->dist )
				return 1;
		}
	}
	return 0;
}

/* always opens for reading */
int SFxHelper::OpenFile( const char *path, fileHandle_t *fh, int mode )
{
	return FS_FOpenFileByMode(path,fh,FS_READ);
}

int SFxHelper::ReadFile( void *data, int len, fileHandle_t fh )
{
	FS_Read(data,len,fh);
	return 1;
}

void SFxHelper::CloseFile( fileHandle_t fh )
{
	FS_FCloseFile(fh);
}

void SFxHelper::PlaySound( float *origin, int entityNum, int aliasIndex )
{
	snd_alias_t *entry;
	snd_alias_t *alias;

	if ( aliasIndex <= 0 || aliasIndex > g_sa.aliasTableCount[1] )
		return;

	entry = &g_sa.aliasTable[1][aliasIndex - 1];
	if ( !entry )
		return;

	alias = Com_PickSoundAlias( entry->name, 1 );
	if ( !alias )
		return;

	MSS_PlaySoundAlias_Internal( alias, (float *)alias, 0.0f, entityNum, origin, 0, 0 );
}

void SFxHelper::Trace( trace_t *tr, float *start, float *min, float *max, float *end, int skipEntNum, int flags )
{
	tr->fraction = 1.0f;
#ifdef SINGLEPLAYER
	CM_Trace( tr, start, end, min, max, 0, vec3_origin, flags, 0, 0 );
#else
	CM_Trace( tr, start, end, min, max, 0, flags, 0, 0 );
#endif
	tr->entityNum = ( tr->fraction != 1.0 ) ? ENTITYNUM_WORLD : ENTITYNUM_NONE;
}

int SFxHelper::AddFxToScene( refEntity_t *ent )
{
	return re_AddRefEntityToScene( ent, 0 );
}

int SFxHelper::RegisterShader( const char *shader )
{
	return re_RegisterShader( shader, 9 );
}

int SFxHelper::RegisterSound( const char *sound )
{
	return Com_SoundAliasIndex( Com_PickSoundAlias( sound, 1 ), 1 );
}

DObj * SFxHelper::RegisterModel( const char *model )
{
	return CFxModel::Register( model );
}

void SFxHelper::SetIgnorePrecacheErrors( bool ignore )
{
	re_SetIgnorePrecacheErrors( ignore );
}

int SFxHelper::GetShaderName( int shader )
{
	return re_GetShaderName( shader );
}

/* Saves or loads the timing fields; a load clears the real time, so the
 * first frame after it has no frame time. */
void SFxHelper::Archive( CFxArchive &ar )
{
	FX_AR_FIELD( ar, mTime );
	FX_AR_FIELD( ar, mOldTime );
	FX_AR_FIELD( ar, mFrameTime );
	FX_AR_FIELD( ar, mTimeFrozen );
	if ( ar.reading )
		mRealTime = 0;
}

void SFxHelper::AddLightToScene( float *org, float radius, float red, float green, float blue )
{
	re.AddLightToScene(org, radius, red, green, blue);
}

int SFxHelper::AddPolyToScene( int shader, int count, polyVert_t *verts )
{
	return re_AddPolyToScene( shader, count, verts );
}

void SFxHelper::CameraShake( const float *origin, float intensity, int radius, int time )
{
	;
}
