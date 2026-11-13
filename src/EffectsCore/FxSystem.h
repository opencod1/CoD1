/*
 * FxSystem.h -- what the effects code shares with the engine: GenericParser2, the
 * STL and the engine's C interface, the save game archive (CFxArchive) and
 * SFxHelper (theFxHelper), through which the effects reach the engine.
 */
#ifndef FX_SYSTEM_H_INC
#define FX_SYSTEM_H_INC

#include "GenericParser2.h"

/* the STL containers of the effect templates and the scheduler */
#include <vector>
#include <map>
#include <list>
#include <string>

/* the engine's C interface */
extern "C" {

#include "../qcommon/qcommon.h"
#ifdef SINGLEPLAYER
#include "cl_refapi.h"
#else
#include "../client_mp/cl_refapi.h"
#endif
}   /* extern "C" */
#include "../xanim/xanim_local.h"

extern "C" {

/* the fx cvars, registered by CL_Init */
extern cvar_t *fx_count;
extern cvar_t *fx_cull;
extern cvar_t *fx_debug;
extern cvar_t *fx_debugBolt;
extern cvar_t *fx_draw;
extern cvar_t *fx_enable;
extern cvar_t *fx_freeze;
/* universal/q_shared.c */
extern const float colorRed[4];
extern const float colorGreen[4];
extern const float colorBlue[4];
extern const float colorYellow[4];

#include "../universal/com_sndalias.h"
/* The effects code calls these refexport_t entries with its own argument and
 * return types, so here they go through an any-arguments pointer. */
#undef  re_RegisterModel
#define re_RegisterModel           ( *(int (**)(...))&re.RegisterModel )
#undef  re_RegisterShader
#define re_RegisterShader          ( *(int (**)(...))&re.RegisterShader )
#undef  re_GetShaderName
#define re_GetShaderName           ( *(int (**)(...))&re.GetShaderName )
#undef  re_SetIgnorePrecacheErrors
#define re_SetIgnorePrecacheErrors ( *(int (**)(...))&re.SetIgnorePrecacheErrors )
#undef  re_AddRefEntityToScene
#define re_AddRefEntityToScene     ( *(int (**)(...))&re.AddRefEntityToScene )
#undef  re_AddPolyToScene
#define re_AddPolyToScene          ( *(int (**)(...))&re.AddPolyToScene )

}   /* extern "C" */

extern "C" {
void AxisCopy( float in[3][3], float out[3][3] );
void CM_Trace( void *results, const float *start, const float *end,
               const float *mins, const float *maxs, int model,
#ifdef SINGLEPLAYER
               const float *origin, int brushmask, int capsule,
               const void *sphere );
#else
               int brushmask, int capsule, const void *sphere );
#endif
extern qboolean CM_TraceBox( const float *start, const float *end,
                             const float *mins, const float *maxs,
                             float fraction );
float flrand( float lo, float hi );
int MSS_PlaySoundAlias_Internal( void *alias, float *alias2, float blend,
                                         int entnum, float *origin, int *outChan,
                                         int startMs );
void MakeNormalVectors( const float *forward, float *right, float *up );
extern int R_CreateBufferARB();
void RotatePointAroundVector( float *dst, const float *dir, const float *point,
                              float degrees );
float VectorNormalize2( const float *v, float *out );
void vectoangles( const float *value1, float *angles );

}   /* extern "C" */

/*
 * The effects system's save game buffer, run-length encoded.  One struct
 * serves both directions: reading / writing select the mode, and table maps
 * the effect ids stored in a save to the ids registered this session.  The
 * rle fields are the coder's state (see ReadData and WriteData).
 */
struct CFxArchive
{
	char ReadByte();
	short ReadShort();
	void WriteByte( char value );
	void WriteShort( int value );
	int BeginReading( unsigned char *buffer, int size );
	int ReadEffectID();
	int ReadShader();
	void ReadData( void *dst, int count );
	void WriteEffectID( int effectIndex );
	void WriteShader( int shader );
	void WriteModel( DObj *model );
	void WriteData( const void *data, int count );
	void ArchiveData( void *data, int count );
	void ArchiveEffectID( int *value );
	void ArchiveShader( int *value );
	void ArchiveModel( DObj **value );
	char IsReading();
	int ReadInt();
	void WriteInt( int value );
	void Value_int( int *value );
	void Value_float( float *value );
	void Value_vec3( float *value );
	DObj * ReadModel();
	CFxArchive * MapEffectID( int index, int value );
	CFxArchive * BeginWriting( unsigned char *buffer, int size );
	unsigned char *buffer;          /* backing byte buffer */
	int            size;            /* buffer capacity in bytes */
	int            pos;             /* current byte offset in buffer */
	unsigned char  reading;         /* nonzero: read (decode) mode */
	unsigned char  writing;         /* nonzero: write (encode) mode */
	int            bytesProcessed;  /* running logical byte count */
	int            table[1800];     /* effect-id remap */
	int            rleState;        /* decode: literals left in run */
	int            rleCount;        /* decode: zeros left in run */
	int            rleMarker;       /* encode: offset of open run's tag */
};

/*
 * Archive one fixed-size field: in read mode decode it from the archive, in
 * write mode encode it.
 */
#define FX_AR_FIELD( ar, field )                                                     \
	(ar).ArchiveData( &(field), sizeof( field ) )

CFxArchive *CFxArchive__ctor( CFxArchive *ar );

/* theFxHelper's camera */
struct FxCullPlane
{
	float          normal[3];
	float          dist;
};

struct FxCamera
{
	float          origin[3];
	FxCullPlane    planes[6];
	int            numPlanes;
};

class SFxHelper
{
public:
	SFxHelper();
	void Init();
	void Print( const char *msg, ... );
	void AdjustTime( int realTime );
	void AdjustCamera( refdef_t *refdef, float zfar );
	bool CullSphere( const float *origin, float radius );
	bool CullCylinder( const float *p1, const float *p2, float radius1, float radius2 );
	int OpenFile( const char *path, fileHandle_t *fh, int mode );
	int ReadFile( void *data, int len, fileHandle_t fh );
	void CloseFile( fileHandle_t fh );
	void PlaySound( float *origin, int entityNum, int aliasIndex );
	void Trace( trace_t *tr, float *start, float *min, float *max, float *end, int skipEntNum, int flags );
	int AddFxToScene( refEntity_t *ent );
	int RegisterShader( const char *shader );
	int RegisterSound( const char *sound );
	void SetIgnorePrecacheErrors( bool ignore );
	int GetShaderName( int shader );
	void Archive( CFxArchive &ar );
	void AddLightToScene( float *org, float radius, float red, float green, float blue );
	int AddPolyToScene( int shader, int count, polyVert_t *verts );
	void CameraShake( const float *origin, float intensity, int radius, int time );
	DObj * RegisterModel( const char *model );
	int            mRealTime;
	int            mTime;
	int            mOldTime;
	int            mFrameTime;
	int            mTimeFrozen;
	FxCamera       mCamera;
};

extern "C" {
/* FxUtil.cpp */
extern SFxHelper theFxHelper;
}   /* extern "C" */

#endif // FX_SYSTEM_H_INC
