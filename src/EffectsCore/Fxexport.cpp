#include <math.h>

#if !defined(FX_SCHEDULER_H_INC)
	#include "FxScheduler.h"
#endif

#include "Fxexport.h"


extern "C" int SL_FindLowercaseString( const char *text );

int FX_RegisterEffect( char *name )
{
	return theFxScheduler.RegisterEffect( name, false );
}

int FX_GetBoneIndex(int entnum, const char *boneName)
{
	DObj *dobj;
	short nameHandle;

	dobj = Com_GetClientDObj( entnum );
	if ( !dobj )
		return -1;

	nameHandle = (short)SL_FindLowercaseString( boneName );
	if ( nameHandle )
		return DObjGetBoneIndexInternal( dobj, nameHandle );
	return -1;
}

void FX_PlaySimpleEffect(char *name, float *origin)
{
	theFxScheduler.PlayEffect( name, origin );
}

void FX_PlayEffect( char *name, float *origin, const float *direction )
{
	theFxScheduler.PlayEffect( name, origin, direction );
}

void FX_PlayEntityEffect( char *name, float *origin, float (*axis)[3], const SFxBoltInfo *bolt )
{
	theFxScheduler.PlayEffect( name, origin, axis, bolt );
}

void FX_PlaySimpleEffectID(int effectId, float *origin)
{
	theFxScheduler.PlayEffect( effectId, origin );
}

void FX_PlayEffectID( int effectId, float *origin, const float *forward )
{
	float axis[3][3];   /* forward, right, up */

	VectorCopy( forward, axis[0] );
	MakeNormalVectors( forward, axis[1], axis[2] );
	theFxScheduler.PlayEffect( effectId, origin, axis, 0 );
}

void FX_PlayEntityEffectID( int effectId, float *origin, float (*axis)[3], const SFxBoltInfo *bolt )
{
	theFxScheduler.PlayEffect( effectId, origin, axis, bolt );
}

void FX_AddScheduledEffects()
{
	theFxScheduler.AddScheduledEffects();
}

int FX_InitSystem()
{
	return FX_Init();
}

int FX_FreeSystem()
{
	return (unsigned char)FX_Free( 1 );
}

int FX_FreeActive()
{
	return (unsigned char)FX_Free( 0 );
}

void FX_AdjustCamera( refdef_t *view, float zfar )
{
	theFxHelper.AdjustCamera( view, zfar );
}

void FX_AdjustTime( int realTime )
{
	theFxHelper.AdjustTime( realTime );
}
