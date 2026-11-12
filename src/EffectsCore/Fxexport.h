/*
 * Fxexport.h -- the effects system's interface to the client (Fxexport.cpp).
 */
#ifndef FX_EXPORT_H_INC
#define FX_EXPORT_H_INC

#ifdef __cplusplus
extern "C" {
#endif

struct SFxBoltInfo;


int FX_RegisterEffect( char *name );
int FX_GetBoneIndex( int entnum, const char *boneName );
void FX_PlaySimpleEffect( char *name, float *origin );
void FX_PlayEffect( char *name, float *origin, const float *direction );
void FX_PlayEntityEffect( char *name, float *origin, float (*axis)[3], const struct SFxBoltInfo *bolt );
void FX_PlaySimpleEffectID( int effectId, float *origin );
void FX_PlayEffectID( int effectId, float *origin, const float *forward );
void FX_PlayEntityEffectID( int effectId, float *origin, float (*axis)[3], const struct SFxBoltInfo *bolt );
void FX_AddScheduledEffects( void );
int FX_InitSystem( void );
int FX_FreeSystem( void );
int FX_FreeActive( void );
void FX_AdjustCamera( refdef_t *view, float zfar );
void FX_AdjustTime( int realTime );
int FX_Save( unsigned char *buffer, int size );
int FX_Restore( unsigned char *buffer, int size );

#ifdef __cplusplus
}
#endif

#endif // FX_EXPORT_H_INC
