#include "../qcommon/qcommon.h"
#include "mss32.h"
#include "../universal/com_sndalias.h"
#ifndef SINGLEPLAYER
#include "../cgame_mp/cg_public.h"
#endif

cvar_t *mss_q3fs;
cvar_t *mss_roomtype;
cvar_t *mss_volume;
cvar_t *mss_wetlevel;
cvar_t *mss_3d_provider;
cvar_t *mss_bits;
cvar_t *mss_khz;
cvar_t *mss_stereo;
cvar_t *mss_errorOnMissing;


double VectorDistance( const vec3_t p1, const vec3_t p2 );

__declspec( dllimport ) unsigned long __stdcall timeGetTime( void );

/* EAX Manager (EAXMan.dll): reverb environments and obstruction / occlusion
 * from the eagle/<map>.eal data set of the current map. */
typedef struct {
	float x, y, z;
} eaxVector_t;

typedef struct {
	long  lObstruction;
	float flObstructionLFRatio;
} eaxObstructionProperties_t;

typedef struct {
	long  lOcclusion;
	float flOcclusionLFRatio;
	float flOcclusionRoomRatio;
	float flOcclusionDirectRatio;
} eaxOcclusionProperties_t;

typedef struct {
	unsigned long ulEnvironment;
	float         flEnvironmentSize;
	float         flEnvironmentDiffusion;
	long          lRoom;
	long          lRoomHF;
	long          lRoomLF;
	float         flDecayTime;
	float         flDecayHFRatio;
	float         flDecayLFRatio;
	long          lReflections;
	float         flReflectionsDelay;
	eaxVector_t   vReflectionsPan;
	long          lReverb;
	float         flReverbDelay;
	eaxVector_t   vReverbPan;
	float         flEchoTime;
	float         flEchoDepth;
	float         flModulationTime;
	float         flModulationDepth;
	float         flAirAbsorptionHF;
	float         flHFReference;
	float         flLFReference;
	float         flRoomRolloffFactor;
	unsigned long ulFlags;
} eaxListenerProperties_t;

typedef struct IEaxManager IEaxManager;

typedef struct {
	long          ( __stdcall *QueryInterface )( IEaxManager *self, const void *riid, void **ppvObj );
	unsigned long ( __stdcall *AddRef )( IEaxManager *self );
	unsigned long ( __stdcall *Release )( IEaxManager *self );
	long          ( __stdcall *GetDataSetSize )( IEaxManager *self, unsigned long *size, unsigned long flags );
	long          ( __stdcall *LoadDataSet )( IEaxManager *self, const char *data, unsigned long flags );
	long          ( __stdcall *FreeDataSet )( IEaxManager *self, unsigned long flags );
	long          ( __stdcall *GetListenerAttributes )( IEaxManager *self, void *attributes );
	long          ( __stdcall *GetSourceID )( IEaxManager *self, const char *name, long *id );
	long          ( __stdcall *GetSourceAttributes )( IEaxManager *self, long id, void *attributes );
	long          ( __stdcall *GetSourceNumInstances )( IEaxManager *self, long id, long *count );
	long          ( __stdcall *GetSourceInstancePos )( IEaxManager *self, long id, long index, eaxVector_t *pos );
	long          ( __stdcall *GetEnvironmentID )( IEaxManager *self, const char *name, long *id );
	long          ( __stdcall *GetEnvironmentAttributes )( IEaxManager *self, long id, eaxListenerProperties_t *props );
	long          ( __stdcall *GetMaterialID )( IEaxManager *self, const char *name, long *id );
	long          ( __stdcall *GetMaterialAttributes )( IEaxManager *self, long id, void *attributes );
	long          ( __stdcall *GetGeometrySetID )( IEaxManager *self, const char *name, long *id );
	long          ( __stdcall *GetListenerDynamicAttributes )( IEaxManager *self, long geometrySet,
	                    const eaxVector_t *pos, long *environment, unsigned long flags );
	long          ( __stdcall *GetSourceDynamicAttributes )( IEaxManager *self, long geometrySet,
	                    const eaxVector_t *pos, long *obstruction, float *obstructionLFRatio,
	                    long *occlusion, float *occlusionLFRatio, float *occlusionRoomRatio,
	                    eaxVector_t *listenerPos, unsigned long flags );
} IEaxManagerVtbl;

struct IEaxManager {
	const IEaxManagerVtbl *lpVtbl;
};

typedef long ( __stdcall *eaxManagerCreate_t )( IEaxManager **manager );

#define EAX_NO_ENVIRONMENT      0xffff
#define EAX_ROOM_MIN            -10000
#define EMFLAG_LOCKPOSITION     1
#define EMFLAG_LOADFROMMEMORY   2

__declspec( dllimport ) void *__stdcall LoadLibraryA( const char *name );
__declspec( dllimport ) void *__stdcall GetProcAddress( void *module, const char *name );
__declspec( dllimport ) int   __stdcall FreeLibrary( void *module );

IEaxManager     *eaxManager;
void            *eaxManagerDll;
int             eaxEnvironment;
qboolean        eaxDataSetLoaded;
qboolean        eaxEnabled;
qboolean        eaxUnderwater;
char            eaxMapName[64];
qboolean        eaxUseObstruction = qtrue;
qboolean        eaxUseOcclusion = qtrue;
qboolean        eaxUseEnvironment = qtrue;

void InitEAXManager( void );
void ReleaseEAXManager( void );
void EALFileInit( const char *mapname );
qboolean LoadEALFile( const char *filename );
void UnloadEALFile( void );
void UpdateEAXListener( const float *origin );
void UpdateEAXBuffer( int handle, const float *origin );

#define MSS_MAX_3D              32
#define MSS_MAX_STREAM          13
#define MSS_MAX_2D              32
#define MSS_FIRST_3D            0
#define MSS_FIRST_STREAM        32
#define MSS_FIRST_2D            45
#define MSS_NUM_CHANNELS        77
#define MSS_NUM_BACKGROUND      5
#define MSS_FIRST_FREE_STREAM   5
#define MSS_NUM_ALIAS_CHANNELS  10

#define MSS_MIN( a, b )     ( ( ( a ) < ( b ) ) ? ( a ) : ( b ) )
#define MSS_MAX( a, b )     ( ( ( a ) > ( b ) ) ? ( a ) : ( b ) )

#ifdef SINGLEPLAYER
#define MSS_NO_ENTITY           0x800
#define MSS_CG_ENTITY_ORIENTATION   12
#else
#define MSS_NO_ENTITY           0x400
#endif

/* rounds to nearest */
#define MSS_FTOL( f )           FastRound( (float)( f ) )

#define MSS_I2F( x )            ( (float)( x ) )

typedef struct {
	int      entnum;        /* 0..1023, or MSS_NO_ENTITY */
	int      channel;       /* alias channel enum, doubles as the replacement priority */
	int      touchTime;     /* frame stamp a looping owner refreshes */
	int      endTime;       /* when this sound runs out */
	float    volume;
	int      baseRate;      /* the sound file's own sample rate */
	float    pitch;
	snd_alias_t *alias;
	snd_alias_t *alias2;        /* the far end of a blend */
	float    blend;         /* 0 = alias, 1 = alias2 */
	vec3_t   localOrigin;   /* offset in the entity's own frame */
	int      paused;
} mssChannel_t;

typedef struct {
	int      spatialized;
	vec3_t   origin;
} mssStreamInfo_t;

typedef struct {
	float    target;
	float    rate;
} mssBackgroundFade_t;

/* the state of the sound system, wiped by MSS_Shutdown */
static struct {
	int                 digitalDriver;
	int                 provider3D;
	int                 driverRate;
	int                 driverBits;
	int                 driverChannels;
	float               timeScale;
	int                 paused;
	int                 pauseTime;
	int                 cpuPercent;
	void               *pendingRestore;
	int                 pendingRestoreSize;
	float               masterVolume;
	float               globalFade[3];                         /* cur, target, rate */
	float               channelFade[ MSS_NUM_ALIAS_CHANNELS ][3];
	mssBackgroundFade_t bgFade[ MSS_NUM_BACKGROUND ];
	int                 ambientSlot;
	int                 roomType;
	float               wetLevel;
	float               wetTarget;
	float               wetRate;
	vec3_t              listenerOrigin;
	vec3_t              listenerAxis[3];
	int                 listenerEntnum;
	int                 time;
	int                 loopFrameTime;
	int                 anyMasters;
	mssChannel_t        channels[ MSS_NUM_CHANNELS ];
	int                 handles2D[ MSS_MAX_2D ];
	int                 handles3D[ MSS_MAX_3D ];
	int                 handlesStream[ MSS_MAX_STREAM ];
	mssStreamInfo_t     streamInfo[ MSS_MAX_STREAM ];
	int                 num2DChannels;
	int                 max3DChannels;
	int                 numStreamChannels;
	int                 rawSampleHandle;
	int                 rawSampleRate;
	int                 rawSampleWidthBytes;
	int                 rawChannelCount;
	char               *rawRingBuffer;
	char                rawSegmentReady[32];
	int                 rawSegmentSize;
	int                 rawWriteSegmentOffset;
	int                 rawReadSegmentIndex;
	int                 rawWriteSegmentIndex;
	double              rawSampleTimeBaseMsec;
	double              rawSampleTimePerByteMsec;
} g_miles;


#define MSS_2D_HANDLE( c )      g_miles.handles2D[ (c) - MSS_FIRST_2D ]
#define MSS_3D_HANDLE( c )      g_miles.handles3D[ (c) ]
#define MSS_STREAM_HANDLE( c )  g_miles.handlesStream[ (c) - MSS_FIRST_STREAM ]
#define MSS_STREAM_INFO( c )    g_miles.streamInfo[ (c) - MSS_FIRST_STREAM ]

#define AL_TYPE_SAMPLE      1
#define AL_TYPE_STREAM      2

void MSS_UpdatePause( void );
void MSS_Update( void );

static void StripExtension( const char *in, char *out ) {
	while ( *in && *in != '.' ) {
		*out++ = *in++;
	}
	*out = 0;
}

void MSS_Alloc( void *size ) {
	/* the size is rounded up to a multiple of 4 */
	Hunk_AllocInternal( ( (unsigned int)size + 3 ) & 0xFFFFFFFC );
}

void MSS_Free() {
	;
}

int AILCALLBACK MSS_FileOpenCallback( char *filename, fileHandle_t *file ) {
	int len = FS_FOpenFileReadStream( filename, file, qtrue );

	return ( len == -1 ) ? 0 : len;
}

void AILCALLBACK MSS_FileCloseCallback( fileHandle_t f ) {
	FS_FCloseFile( f );
}

int AILCALLBACK MSS_FileSeekCallback( fileHandle_t f, int offset, int type ) {
	int origin;

	switch ( type ) {
	case AIL_FILE_SEEK_BEGIN:
		origin = FS_SEEK_SET;
		break;
	case AIL_FILE_SEEK_CURRENT:
		origin = FS_SEEK_CUR;
		break;
	case AIL_FILE_SEEK_END:
		origin = FS_SEEK_END;
		break;
	default:
		return 0;
	}

	FS_Seek( f, offset, origin );
	return FS_FTell( f );
}

int AILCALLBACK MSS_FileReadCallback( fileHandle_t f, void *Buffer, size_t ElementCount ) {
	return FS_Read( Buffer, ElementCount, f );
}

int MSS_Init2D( void ) {
	int             rate;           /* Hz                             */
	int             bytes;          /* bytes per sample, 1 or 2       */
	int             channels;       /* 1 mono, 2 stereo               */
	const char     *channelName;

	switch ( mss_khz->integer ) {
	case 11:
		rate = 11025;
		break;
	case 44:
		rate = 44100;
		break;
	default:
		Com_Printf( "invalid value %i for mss_khz, using 22 khz instead\n",
					mss_khz->integer );
		/* fall through */
	case 22:
		rate = 22050;
		break;
	}

	if ( mss_bits->integer != 8 ) {
		if ( mss_bits->integer != 16 ) {
			Com_Printf( "invalid value %i for mss_bits (should be 8 or 16), "
				"using 16 instead\n", mss_bits->integer );
		}
		bytes = 2;
	} else { bytes = 1; }

	channels = mss_stereo->integer ? 2 : 1;
	channelName = ( channels == 2 ) ? "stereo" : "mono";

	Com_Printf( "Attempting %i kHz %i bit %s sound\n",
				rate / 1000, 8 * bytes, channelName );

	AIL_set_preference( 1, 77 );
	g_miles.digitalDriver = AIL_open_digital_driver( rate, bytes, channels, 0 );

	if ( !g_miles.digitalDriver ) {
		Com_Printf( "couldn't initialize 2D provider: %s\n", AIL_last_error() );
		return 0;
	}

	g_miles.num2DChannels     = 32;
	g_miles.numStreamChannels = 13;
	g_miles.driverRate        = rate;
	g_miles.driverBits        = 8 * bytes;
	g_miles.driverChannels    = channels;
	g_miles.timeScale         = 1.0f;

	Com_Printf( "2D provider initialized at %i %i %i\n" );
	return 1;
}

int MSS_Init3DProvider( char *requestedName, int verbose ) {
	char *name;
	int   enumHandle;
	int   providerId;
	int   requestedId;
	int   fallbackId;      /* "Miles Fast 2D Positional Audio" */
	int   roomLF = 0;

	if ( verbose ) {
		Com_Printf( "available 3D providers:\n" );
	}

	requestedId = 0;
	fallbackId = 0;
	enumHandle = 0;
	while ( AIL_enumerate_3D_providers( &enumHandle, &providerId, &name ) ) {
		if ( verbose ) {
			Com_Printf( "  %s\n", name );
		}
		if ( !_stricmp( name, requestedName ) ) {
			requestedId = providerId;
		}
		if ( !_stricmp( name, "Miles Fast 2D Positional Audio" ) ) {
			fallbackId = providerId;
		}
	}

	g_miles.provider3D = 0;

	if ( requestedId ) {
		if ( !AIL_open_3D_provider( requestedId ) ) {
			Com_Printf( "using 3D provider '%s'\n", requestedName );
			g_miles.provider3D = requestedId;
		} else {
			Com_Printf( "couldn't open 3D provider '%s': %s\n",
						requestedName, AIL_last_error() );
		}
	}

	if ( !g_miles.provider3D ) {
		/* requested provider unavailable or failed to open -- fall back to the
		   "Miles Fast 2D Positional Audio" software provider */
		if ( !fallbackId || fallbackId == requestedId ) {
			return 0;
		}
		if ( *requestedName
			&& _stricmp( requestedName, "Miles Fast 2D Positional Audio" ) ) {
			Com_Printf( "trying to use 'Miles Fast 2D Positional Audio' instead of '%s'\n",
						requestedName );
		}
		if ( !AIL_open_3D_provider( fallbackId ) ) {
			Com_Printf( "using 3D provider '%s'\n", "Miles Fast 2D Positional Audio" );
			g_miles.provider3D = fallbackId;
			Cvar_Set( "mss_3d_provider", "Miles Fast 2D Positional Audio" );
		} else {
			Com_Printf( "couldn't open 3D provider '%s': %s\n",
						"Miles Fast 2D Positional Audio", AIL_last_error() );
		}
		if ( !g_miles.provider3D ) {
			return 0;
		}
	}

	AIL_3D_provider_attribute( g_miles.provider3D, "Maximum supported samples",
							   &g_miles.max3DChannels );
	if ( g_miles.max3DChannels > 32 ) {
		g_miles.max3DChannels = 32;
	}
	Com_Printf( "%i max 3D channels\n", g_miles.max3DChannels );
	AIL_set_3D_distance_factor( g_miles.provider3D, 0.0254f );

	/* only an EAX 3 provider knows the low frequency room level */
	AIL_3D_provider_attribute( g_miles.provider3D, "EAX3 room LF", &roomLF );
	if ( roomLF != -1 ) {
		eaxEnabled = qtrue;
	}
	if ( eaxEnabled ) {
		InitEAXManager();
	}
	return 1;
}

void MSS_SetListener( int entnum, const float *origin, const float *axis ) {
	const char *mapname;

	if ( !g_miles.digitalDriver ) {
		return;
	}
	if ( eaxEnabled ) {
		mapname = Cvar_VariableString( "mapname" );
		if ( strcmp( eaxMapName, mapname ) ) {
			EALFileInit( mapname );
			strcpy( eaxMapName, mapname );
		}
		if ( origin[0] != g_miles.listenerOrigin[0]
			|| origin[1] != g_miles.listenerOrigin[1]
			|| origin[2] != g_miles.listenerOrigin[2] ) {
			UpdateEAXListener( origin );
		}
	}
	AxisCopy( (vec3_t *)axis, g_miles.listenerAxis );
	VectorCopy( origin, g_miles.listenerOrigin );
	g_miles.listenerEntnum = entnum;
}

int MSS_InitChannels( void ) {
	int i;

	for ( i = 0 ; i < g_miles.num2DChannels ; i++ ) {
		g_miles.handles2D[i] = AIL_allocate_sample_handle( g_miles.digitalDriver );
		if ( !g_miles.handles2D[i] ) {
			Com_Error( ERR_DROP,
				"\x15MILES 2D sound sample allocation failed on channel %i\n", i + 1 );
		}
	}

	for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
		g_miles.handles3D[i] = AIL_allocate_3D_sample_handle( g_miles.provider3D );
		if ( !g_miles.handles3D[i] ) {
			Com_Error( ERR_DROP,
				"\x15MILES 3D sound sample allocation failed on channel %i\n", i + 1 );
		}
	}

	g_miles.ambientSlot = 2;
	return g_miles.max3DChannels;
}

float MSS_Attenuate( float distance, float minDist, float maxDist ) {
	float delta = distance - minDist;
	float frac;

	if ( delta <= 0.0f ) {
		return 1.0f;
	}
	frac = delta / ( maxDist - minDist );
	if ( frac >= 1.0f ) {
		return 0.0f;
	}
	return 1.0f - frac;
}

void MSS_GetCurrent3DPosition( int entnum, const float *localOffset, float *out ) {
	vec3_t origin;
	vec3_t axis[3];

#ifdef SINGLEPLAYER
	VM_Call( cgvm, MSS_CG_ENTITY_ORIENTATION, entnum, origin, axis );
#else
	VM_Call( cgvm, CG_GET_ENTITY_ORIENTATION, entnum, origin, axis );
#endif

	VectorMA( origin, localOffset[0], axis[0], origin );
	VectorMA( origin, localOffset[1], axis[1], origin );
	VectorMA( origin, localOffset[2], axis[2], origin );
	VectorCopy( origin, out );
}

void MSS_Set3DPosition( int handle, const float *origin ) {
	vec3_t d;
	vec3_t local;   /* forward, left, up */

	VectorSubtract( origin, g_miles.listenerOrigin, d );

	local[0] = DotProduct( g_miles.listenerAxis[0], d );
	local[1] = DotProduct( g_miles.listenerAxis[1], d );
	local[2] = DotProduct( g_miles.listenerAxis[2], d );

	AIL_set_3D_position( handle, -local[1], local[2], local[0] );
	UpdateEAXBuffer( handle, origin );
}

int MSS_IsAliasChannel3D( int aliasChan ) {
	return aliasChan != 1 && ( aliasChan <= 5 || aliasChan > 9 );
}

static void MSS_SetChannelInfo( int entnum, const float *origin, snd_alias_t *alias, int chan,
                                snd_alias_t *alias2, float blend, float volume, float pitch,
                                int baseRate, int lengthMs, int offsetMs ) {
	if ( entnum >= 0 && entnum < MSS_NO_ENTITY
		&& MSS_IsAliasChannel3D( alias->channel ) ) {
		vec3_t entOrigin;
		float  axis[9];
		vec3_t delta;
		vec3_t org;

#ifdef SINGLEPLAYER
		VM_Call( cgvm, MSS_CG_ENTITY_ORIENTATION, entnum, entOrigin, axis );
#else
		VM_Call( cgvm, CG_GET_ENTITY_ORIENTATION, entnum, entOrigin, axis );
#endif

		VectorCopy( origin, org );
		VectorSubtract( org, entOrigin, delta );
		g_miles.channels[chan].localOrigin[0] = DotProduct( delta, &axis[0] );
		g_miles.channels[chan].localOrigin[1] = DotProduct( delta, &axis[3] );
		g_miles.channels[chan].localOrigin[2] = DotProduct( delta, &axis[6] );
	} else {
		VectorClear( g_miles.channels[chan].localOrigin );
	}

	g_miles.channels[chan].entnum    = entnum;
	g_miles.channels[chan].channel   = alias->channel;
	g_miles.channels[chan].volume    = volume;
	g_miles.channels[chan].pitch     = pitch;
	g_miles.channels[chan].baseRate  = baseRate;
	g_miles.channels[chan].alias     = alias;
	g_miles.channels[chan].alias2    = alias2;
	g_miles.channels[chan].blend     = blend;
	g_miles.channels[chan].touchTime = g_miles.loopFrameTime;
	g_miles.channels[chan].endTime   = g_miles.time - offsetMs + lengthMs;
	g_miles.channels[chan].paused    = g_miles.paused && alias->channel != 1;
}

int MSS_CompareReplacableChannels( int a, int b, int entnum ) {
	int diff;

	if ( g_miles.channels[a].entnum != g_miles.channels[b].entnum ) {
		if ( g_miles.channels[a].entnum == entnum ) {
			return -1;
		}
		if ( g_miles.channels[b].entnum == entnum ) {
			return 1;
		}
	}
	diff = g_miles.channels[a].channel - g_miles.channels[b].channel;
	if ( diff ) {
		return diff;
	}
	diff = g_miles.channels[a].endTime - g_miles.channels[b].endTime;
	if ( diff ) {
		return diff;
	}
	return 0;
}

qboolean MSS_IsChannelReplacable( int chan, int entnum, int priority ) {
	return g_miles.channels[chan].channel <= priority;
}

static void MSS_SpatializeStream( float *volume, int slot, float *pan ) {
	vec3_t      dir;
	snd_alias_t *alias, *alias2;
	float       left, blend, minDist;
	float       dist, diff, f, atten;

	VectorSubtract( g_miles.streamInfo[slot].origin, g_miles.listenerOrigin, dir );
	dist = VectorNormalize( dir );

	left   = DotProduct( dir, g_miles.listenerAxis[1] );
	alias  = g_miles.channels[ MSS_FIRST_STREAM + slot ].alias;
	alias2 = g_miles.channels[ MSS_FIRST_STREAM + slot ].alias2;
	blend  = g_miles.channels[ MSS_FIRST_STREAM + slot ].blend;

	minDist = ( 1.0f - blend ) * alias->distMin
	        +          blend   * alias2->distMin;
	diff    = dist - minDist;

	if ( diff <= 0.0f ) {
		atten = 1.0f;
	} else {
		f = diff / ( ( 1.0f - blend ) * alias->distMax
		           +          blend   * alias2->distMax - minDist );
		atten = ( f >= 1.0f ) ? 0.0f : 1.0f - f;
	}

	*volume = atten * *volume;
	*pan    = ( 1.0f - left ) * 0.5f;
}

static int MSS_FindReplacableChannel( int entnum, int priority, int first, int count ) {
	int best;
	int chan;

	best = -1;
	for ( chan = first ; chan < first + count ; chan++ ) {
		if ( MSS_IsChannelReplacable( chan, entnum, priority )
			&& ( best < 0 || MSS_CompareReplacableChannels( chan, best, entnum ) < 0 ) ) {
			best = chan;
		}
	}
	return best;
}

void MSS_Stop2DChannel( int chan ) {
	AIL_end_sample( MSS_2D_HANDLE( chan ) );
	g_miles.channels[chan].paused = 0;
}

void MSS_Pause2DChannel( int chan ) {
	AIL_stop_sample( MSS_2D_HANDLE( chan ) );
	g_miles.channels[chan].paused = 1;
}

void MSS_Unpause2DChannel( int chan, int elapsed ) {
	AIL_resume_sample( MSS_2D_HANDLE( chan ) );
	g_miles.channels[chan].endTime += elapsed;
	g_miles.channels[chan].paused = 0;
}

qboolean MSS_Is2DChannelFree( int chan ) {
	if ( g_miles.channels[chan].paused ) {
		return qfalse;
	}
	return AIL_sample_status( MSS_2D_HANDLE( chan ) ) == SMP_DONE;
}

int MSS_FindFree2DChannel( int entnum, int priority ) {
	int i, chan;

	for ( i = 0 ; i < g_miles.num2DChannels ; i++ ) {
		if ( MSS_Is2DChannelFree( MSS_FIRST_2D + i ) ) {
			return MSS_FIRST_2D + i;
		}
	}

	chan = MSS_FindReplacableChannel( entnum, priority, MSS_FIRST_2D, g_miles.num2DChannels );
	if ( chan > 0 ) {
		AIL_end_sample( MSS_2D_HANDLE( chan ) );
		g_miles.channels[chan].paused = 0;
	}
	return chan;
}

void MSS_Stop3DChannel( int chan ) {
	AIL_end_3D_sample( MSS_3D_HANDLE( chan ) );
	g_miles.channels[chan].paused = 0;
}

void MSS_Pause3DChannel( int chan ) {
	AIL_stop_3D_sample( MSS_3D_HANDLE( chan ) );
	g_miles.channels[chan].paused = 1;
}

void MSS_Unpause3DChannel( int chan, int elapsed ) {
	AIL_resume_3D_sample( MSS_3D_HANDLE( chan ) );
	g_miles.channels[chan].endTime += elapsed;
	g_miles.channels[chan].paused = 0;
}

qboolean MSS_Is3DChannelFree( int chan ) {
	if ( g_miles.channels[chan].paused ) {
		return qfalse;
	}
	return AIL_3D_sample_status( MSS_3D_HANDLE( chan ) ) == SMP_DONE;
}

int MSS_FindFree3DChannel( int entnum, int priority ) {
	int i, chan;

	for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
		if ( MSS_Is3DChannelFree( i ) ) {
			return i;
		}
	}

	chan = MSS_FindReplacableChannel( entnum, priority, MSS_FIRST_3D, g_miles.max3DChannels );
	if ( chan > 0 ) {
		AIL_end_3D_sample( MSS_3D_HANDLE( chan ) );
		g_miles.channels[chan].paused = 0;
	}
	return chan;
}

int MSS_StopStreamChannel( int chan ) {
	AIL_close_stream( MSS_STREAM_HANDLE( chan ) );
	MSS_STREAM_HANDLE( chan ) = 0;
	g_miles.channels[chan].paused = 0;
	return 0;
}

void MSS_PauseStreamChannel( int chan ) {
	AIL_pause_stream( MSS_STREAM_HANDLE( chan ), 1 );
	g_miles.channels[chan].paused = 1;
}

void MSS_UnpauseStreamChannel( int chan, int elapsed ) {
	AIL_pause_stream( MSS_STREAM_HANDLE( chan ), 0 );
	g_miles.channels[chan].endTime += elapsed;
	g_miles.channels[chan].paused = 0;
}

int MSS_IsStreamChannelFree( int chan ) {
	if ( !MSS_STREAM_HANDLE( chan ) ) {
		return 1;
	}
	if ( !g_miles.channels[chan].paused
		&& AIL_stream_status( MSS_STREAM_HANDLE( chan ) ) == SMP_DONE ) {
		AIL_close_stream( MSS_STREAM_HANDLE( chan ) );
		MSS_STREAM_HANDLE( chan ) = 0;
		return 1;
	}
	return 0;
}

int MSS_FindFreeStreamChannel( int entnum, int priority ) {
	int i, chan;

	for ( i = MSS_FIRST_FREE_STREAM ; i < g_miles.numStreamChannels ; i++ ) {
		if ( MSS_IsStreamChannelFree( MSS_FIRST_STREAM + i ) ) {
			return MSS_FIRST_STREAM + i;
		}
	}

	chan = MSS_FindReplacableChannel( entnum, priority, MSS_FIRST_STREAM + MSS_FIRST_FREE_STREAM,
									  g_miles.numStreamChannels - MSS_FIRST_FREE_STREAM );
	if ( chan > 0 ) {
		MSS_StopStreamChannel( chan );
	}
	return chan;
}

void MSS_StopEntityChannel( int entnum, int aliasChan ) {
	int i, chan;

	for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
		if ( g_miles.channels[i].entnum == entnum && g_miles.channels[i].channel == aliasChan
			&& !MSS_Is3DChannelFree( i ) ) {
			MSS_Stop3DChannel( i );
		}
	}

	for ( chan = MSS_FIRST_STREAM ; chan < MSS_FIRST_STREAM + g_miles.numStreamChannels ; chan++ ) {
		if ( g_miles.channels[chan].entnum == entnum && g_miles.channels[chan].channel == aliasChan
			&& !MSS_IsStreamChannelFree( chan ) ) {
			MSS_StopStreamChannel( chan );
		}
	}

	for ( chan = MSS_FIRST_2D ; chan < MSS_FIRST_2D + g_miles.num2DChannels ; chan++ ) {
		if ( g_miles.channels[chan].entnum == entnum && g_miles.channels[chan].channel == aliasChan
			&& !MSS_Is2DChannelFree( chan ) ) {
			MSS_Stop2DChannel( chan );
		}
	}
}

/* the Miles DIG_F_* sample type of a sound; format 17 is ADPCM */
int MSS_SampleType( int format, int bits, int channels ) {
	if ( channels == 1 ) {
		if ( format == 17 ) {
			return 5;
		}
		return bits > 8;
	}
	if ( format == 17 ) {
		return 7;
	}
	return ( bits > 8 ) + 2;
}

int MSS_StartAlias2DSample( snd_alias_t *alias, snd_alias_t *alias2, float blend, int entnum,
                            float volume, float pitch, int startMs,
                            float startFraction, int *outChan ) {
	int    chan, h, rate, totalMs, offsetMs;
	AILSOUNDINFO *snd;

	chan = MSS_FindFree2DChannel( entnum, alias->channel );
	if ( outChan ) {
		*outChan = chan;
	}
	if ( chan < 0 ) {
		return 0;
	}

	h   = MSS_2D_HANDLE( chan );
	snd = alias->soundData;

	AIL_init_sample( h );
	AIL_set_sample_type( h, MSS_SampleType( snd->format, snd->bits,
											snd->channels ), 0 );
	AIL_set_sample_address( h, snd->data_ptr, snd->data_len );
	AIL_set_sample_adpcm_block_size( h, snd->block_size );

	rate = MSS_FTOL( MSS_I2F( snd->rate ) * g_miles.timeScale * pitch );
	AIL_set_sample_playback_rate( h, rate );

	AIL_set_sample_volume_pan( h,
		g_miles.masterVolume * g_miles.channelFade[ alias->channel ][0] * volume, 0.5f );
	AIL_set_sample_loop_count( h, alias->loop == 0 );
	AIL_set_sample_reverb_levels( h, 1.0f, g_miles.wetLevel );

	AIL_sample_ms_position( h, &totalMs, 0 );

	if ( startFraction != 0.0f ) {
		offsetMs = MSS_FTOL( (double)totalMs * startFraction );
	} else {
		offsetMs = startMs;
	}

	if ( offsetMs ) {
		AIL_set_sample_ms_position( h, offsetMs );
		if ( !g_miles.paused || alias->channel == 1 ) {
			AIL_resume_sample( h );
		}
	} else if ( !g_miles.paused || alias->channel == 1 ) {
		AIL_start_sample( h );
	}

	if ( alias->loop ) {
		totalMs = 0;
	}

	MSS_SetChannelInfo( entnum, 0, alias, chan, alias2, blend, volume, pitch,
						snd->rate, totalMs, offsetMs );
	return totalMs;
}

int MSS_StartAlias3DSample( snd_alias_t *alias, snd_alias_t *alias2, float blend, int entnum,
                            const float *origin, float volume, float pitch,
                            int startMs, float startFraction, int *outChan ) {
	int    chan, h, rate, totalMs, offsetMs;
	AILSOUNDINFO *snd;
	float  oneMinusBlend, minDist, maxDist, dist, atten, scaled;

	chan = MSS_FindFree3DChannel( entnum, alias->channel );
	if ( outChan ) {
		*outChan = chan;
	}
	if ( chan < 0 ) {
		return 0;
	}

	h   = MSS_3D_HANDLE( chan );
	snd = alias->soundData;

	oneMinusBlend = 1.0f - blend;
	minDist = oneMinusBlend * alias->distMin + blend * alias2->distMin;
	maxDist = oneMinusBlend * alias->distMax + blend * alias2->distMax;

	AIL_set_3D_sample_info( h, snd );

	dist  = VectorDistance( origin, g_miles.listenerOrigin );
	atten = dist - minDist;
	if ( atten <= 0.0f ) {
		atten = 1.0f;
	} else {
		atten = atten / ( maxDist - minDist );
		atten = ( atten >= 1.0f ) ? 0.0f : 1.0f - atten;
	}
	scaled = atten * g_miles.channelFade[ alias->channel ][0] * volume;

	AIL_set_3D_sample_volume( h, g_miles.masterVolume * scaled );
	AIL_set_3D_sample_distances( h, maxDist, maxDist );

	rate = MSS_FTOL( (float)AIL_3D_sample_playback_rate( h ) * g_miles.timeScale * pitch );
	AIL_set_3D_sample_playback_rate( h, rate );

	MSS_Set3DPosition( h, origin );
	AIL_set_3D_sample_loop_count( h, alias->loop == 0 );
	/* an EAX data set brings its own reverb */
	if ( eaxDataSetLoaded ) {
		AIL_set_3D_sample_effects_level( h, 1.0f );
	} else {
		AIL_set_3D_sample_effects_level( h, g_miles.wetLevel );
	}

	totalMs = MSS_FTOL( (float)( 1000 * snd->samples ) * g_miles.timeScale / (float)rate );

	if ( startFraction != 0.0f ) {
		offsetMs = MSS_FTOL( (float)totalMs * startFraction );
	} else {
		offsetMs = startMs;
	}

	if ( offsetMs ) {
		AIL_set_3D_sample_offset( h,
			MSS_FTOL( (float)snd->data_len * startFraction ) );
		if ( !g_miles.paused ) {
			AIL_resume_3D_sample( h );
		}
	} else if ( !g_miles.paused ) {
		AIL_start_3D_sample( h );
	}

	if ( alias->loop ) {
		totalMs = 0;
	}

	MSS_SetChannelInfo( entnum, origin, alias, chan, alias2, blend, volume, pitch,
						snd->rate, totalMs, offsetMs );
	return totalMs;
}

int MSS_StartAliasSample( snd_alias_t *alias, snd_alias_t *alias2, float blend, int entnum,
                          const float *origin, float volume, float pitch,
                          int startMs, int *outChan ) {
	if ( !alias->soundData ) {
		Com_DPrintf(
			"Tried to play sound '%s' from alias '%s', but it was not successfully loaded.\n",
			alias->file, alias->name );
		if ( outChan ) {
			*outChan = -1;
		}
		return 0;
	}

	if ( MSS_IsAliasChannel3D( alias->channel ) ) {
		return MSS_StartAlias3DSample( alias, alias2, blend, entnum, origin,
									   volume, pitch, startMs, 0.0f, outChan );
	}
	return MSS_StartAlias2DSample( alias, alias2, blend, entnum,
								   volume, pitch, startMs, 0.0f, outChan );
}

int MSS_StartAliasStreamOnChannel( snd_alias_t *alias, snd_alias_t *alias2, float blend, int entnum,
                                   const float *origin, float volume, float pitch,
                                   int startMs, float startFraction, int chan ) {
	const char *qpath;
	const char *osPath;
	int         h, rate, totalMs, offsetMs;
	float       pan;

	if ( !alias->streamExists ) {
		Com_DPrintf(
			"Tried to play streamed sound '%s' from alias '%s', but it was not found at load time.\n",
			alias->file, alias->name );
		return 0;
	}

	if ( MSS_STREAM_HANDLE( chan ) ) {
		AIL_close_stream( MSS_STREAM_HANDLE( chan ) );
		MSS_STREAM_HANDLE( chan ) = 0;
	}

	qpath = va( "sound/%s", alias->file );
	if ( mss_q3fs->integer ) {
		h = AIL_open_stream( g_miles.digitalDriver, qpath, 0 );
	} else {
		osPath = FS_ShortOSFilePath( qpath );
		h = AIL_open_stream( g_miles.digitalDriver, osPath, 0 );
	}
	if ( !h ) {
		Com_Printf( "Couldn't play stream '%s' from alias '%s' - %s\n",
					qpath, alias->name, AIL_last_error() );
		return 0;
	}
	MSS_STREAM_HANDLE( chan ) = h;

	rate = AIL_stream_playback_rate( h );
	AIL_set_stream_playback_rate( h,
		MSS_FTOL( MSS_I2F( rate ) * g_miles.timeScale * pitch ) );
	AIL_set_stream_volume_pan( h,
		g_miles.masterVolume * g_miles.channelFade[ alias->channel ][0] * volume, 0.5f );
	AIL_set_stream_loop_count( h, alias->loop == 0 );
	AIL_set_stream_reverb_levels( h, 1.0f, g_miles.wetLevel );

	AIL_stream_ms_position( h, &totalMs, 0 );

	if ( startFraction != 0.0f ) {
		offsetMs = MSS_FTOL( (double)totalMs * startFraction );
	} else {
		offsetMs = startMs;
	}

	if ( offsetMs ) {
		AIL_set_stream_ms_position( h, offsetMs );
		if ( !g_miles.paused || alias->channel == 1 ) {
			AIL_pause_stream( h, 0 );
		}
	} else if ( !g_miles.paused || alias->channel == 1 ) {
		AIL_start_stream( h );
	}

	if ( alias->loop ) {
		totalMs = 0;
	}

	MSS_STREAM_INFO( chan ).spatialized = MSS_IsAliasChannel3D( alias->channel );
	VectorCopy( origin, MSS_STREAM_INFO( chan ).origin );

	MSS_SetChannelInfo( entnum, origin, alias, chan, alias2, blend, volume, pitch,
						rate, totalMs, offsetMs );

	if ( MSS_STREAM_INFO( chan ).spatialized ) {
		MSS_SpatializeStream( &volume, chan - MSS_FIRST_STREAM, &pan );
		AIL_set_stream_volume_pan( h, g_miles.masterVolume * volume, pan );
	}
	return totalMs;
}

int MSS_StartAliasStream( snd_alias_t *alias, snd_alias_t *alias2, float blend, int entnum,
                          const float *origin, float volume, float pitch,
                          int startMs, float startFraction, int *outChan ) {
	int chan;

	chan = MSS_FindFreeStreamChannel( entnum, alias->channel );
	if ( outChan ) {
		*outChan = chan;
	}
	if ( chan < 0 ) {
		return 0;
	}
	return MSS_StartAliasStreamOnChannel( alias, alias2, blend, entnum, origin,
										  volume, pitch, startMs, startFraction, chan );
}

int MSS_ContinueLoopingSound( snd_alias_t *alias, snd_alias_t *alias2, float blend, int entnum,
                              const float *origin, int *outChan ) {
	int i, chan;

	for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
		if ( g_miles.channels[i].entnum == entnum
			&& !MSS_Is3DChannelFree( i )
			&& g_miles.channels[i].alias->loop
			&& g_miles.channels[i].alias->name  == alias->name
			&& g_miles.channels[i].alias2->name == alias2->name ) {
			g_miles.channels[i].volume = ( ( 1.0f - blend ) * alias->volMin
			                         + blend * alias2->volMin ) * 0.8f;
			AIL_set_3D_sample_playback_rate( g_miles.handles3D[i],
				MSS_FTOL( g_miles.channels[i].baseRate * g_miles.channels[i].pitch * g_miles.timeScale ) );
			MSS_Set3DPosition( g_miles.handles3D[i], origin );
			g_miles.channels[i].touchTime = g_miles.loopFrameTime;
			g_miles.channels[i].blend     = blend;
			if ( outChan ) {
				*outChan = i;
			}
			return 1;
		}
	}

	for ( chan = MSS_FIRST_2D ; chan < MSS_FIRST_2D + g_miles.num2DChannels ; chan++ ) {
		if ( g_miles.channels[chan].entnum == entnum
			&& !MSS_Is2DChannelFree( chan )
			&& g_miles.channels[chan].alias->loop
			&& g_miles.channels[chan].alias->name  == alias->name
			&& g_miles.channels[chan].alias2->name == alias2->name ) {
			g_miles.channels[chan].volume = ( ( 1.0f - blend ) * alias->volMin
			                            + blend * alias2->volMin ) * 0.8f;
			AIL_set_sample_playback_rate( MSS_2D_HANDLE( chan ),
				MSS_FTOL( g_miles.channels[chan].baseRate * g_miles.channels[chan].pitch * g_miles.timeScale ) );
			g_miles.channels[chan].touchTime = g_miles.loopFrameTime;
			g_miles.channels[chan].blend     = blend;
			if ( outChan ) {
				*outChan = chan;
			}
			return 1;
		}
	}

	for ( chan = MSS_FIRST_STREAM ; chan < MSS_FIRST_STREAM + g_miles.numStreamChannels ; chan++ ) {
		if ( g_miles.channels[chan].entnum == entnum
			&& !MSS_IsStreamChannelFree( chan )
			&& g_miles.channels[chan].alias->loop
			&& g_miles.channels[chan].alias->name  == alias->name
			&& g_miles.channels[chan].alias2->name == alias2->name ) {
			g_miles.channels[chan].volume = ( ( 1.0f - blend ) * alias->volMin
			                            + blend * alias2->volMin ) * 0.8f;
			AIL_set_stream_playback_rate( MSS_STREAM_HANDLE( chan ),
				MSS_FTOL( g_miles.channels[chan].baseRate * g_miles.channels[chan].pitch * g_miles.timeScale ) );
			VectorCopy( origin, MSS_STREAM_INFO( chan ).origin );
			g_miles.channels[chan].touchTime = g_miles.loopFrameTime;
			g_miles.channels[chan].blend     = blend;
			if ( outChan ) {
				*outChan = chan;
			}
			return 1;
		}
	}
	return 0;
}

/* Blends the two aliases' volume/pitch ranges (blend 0 = alias, 1 = alias2),
   then picks a random value inside each range. */
int MSS_ChoosePitchAndVolume( snd_alias_t *alias, snd_alias_t *alias2, float blend,
                                      float *outVolume, float *outPitch ) {
	float invBlend = (float)1.0f - blend;
	float  volMin   = invBlend * alias->volMin   + blend * alias2->volMin;
	float  volMax   = invBlend * alias->volMax   + blend * alias2->volMax;
	float  pitchMin = invBlend * alias->pitchMin + blend * alias2->pitchMin;
	float  pitchMax = invBlend * alias->pitchMax + blend * alias2->pitchMax;
	int    result;

	*outVolume = ( random() * ( volMax - volMin ) + volMin ) * 0.8f;
	result     = rand();
	*outPitch  = (float)( MSS_I2F( result ) / 32768.0f ) * ( pitchMax - pitchMin ) + pitchMin;
	return result;
}

int MSS_PlaySoundAlias_Internal( snd_alias_t *alias, snd_alias_t *alias2, float blend,
                                         int entnum, float *origin, int *outChan,
                                         int startMs ) {
	float  volume, pitch;

	if ( !g_miles.digitalDriver ) {
		return 0;
	}
	if ( outChan ) {
		*outChan = -1;
	}

	if ( MSS_IsAliasChannel3D( alias->channel ) ) {
		float maxDist;

		maxDist = ( 1.0f - blend ) * alias->distMax
				+          blend   * alias2->distMax;
		/* too far away to be heard */
		if ( VectorDistanceSquared( origin, g_miles.listenerOrigin ) > maxDist * maxDist ) {
			return 0;
		}
	}

	if ( MSS_ContinueLoopingSound( alias, alias2, blend, entnum, origin, outChan ) ) {
		return 0;
	}

	if ( alias->channel ) {
		MSS_StopEntityChannel( entnum, alias->channel );
	}

	MSS_ChoosePitchAndVolume( alias, alias2, blend, &volume, &pitch );

	switch ( alias->type ) {
	case AL_TYPE_SAMPLE:
		return MSS_StartAliasSample( alias, alias2, blend, entnum, origin,
									 volume, pitch, startMs, outChan );
	case AL_TYPE_STREAM:
		return MSS_StartAliasStream( alias, alias2, blend, entnum, origin,
									 volume, pitch, startMs, 0.0f, outChan );
	}
	return 0;
}

int MSS_PlaySoundAlias( snd_alias_t *alias, int entnum, float *origin, int startMs ) {
	if ( !alias ) {
		return 0;
	}
	return MSS_PlaySoundAlias_Internal( alias, alias, 0.0f, entnum, origin, 0, startMs );
}

/* Two aliases may only be blended if their key fields match. */
int MSS_ValidateSoundAliasBlend( snd_alias_t *alias1, snd_alias_t *alias2, int reportErrors ) {
	if ( alias1 == alias2 ) {
		return 1;
	}
	if ( alias1->file != alias2->file ) {
		if ( reportErrors ) {
			Com_Error( ERR_DROP, "\x15tried to blend between sound aliases '%s' and '%s', but they don't use the same sound file\n", alias1->name, alias2->name );
		}
		return 0;
	}
	if ( alias1->loop != alias2->loop ) {
		if ( reportErrors ) {
			Com_Error( ERR_DROP, "\x15tried to blend between sound aliases '%s' and '%s', but they do not have the same looping status\n", alias1->name, alias2->name );
		}
		return 0;
	}
	if ( alias1->type != alias2->type ) {
		if ( reportErrors ) {
			Com_Error( ERR_DROP, "\x15tried to blend between sound aliases '%s' and '%s', but they are not both loaded or both streamed\n", alias1->name, alias2->name );
		}
		return 0;
	}
	if ( alias1->channel != alias2->channel ) {
		if ( reportErrors ) {
			Com_Error( ERR_DROP, "\x15tried to blend between sound aliases '%s' and '%s', but they don't use the same channel\n", alias1->name, alias2->name );
		}
		return 0;
	}
	if ( alias1->isMaster != alias2->isMaster ) {
		if ( reportErrors ) {
			Com_Error( ERR_DROP, "\x15tried to blend between sound aliases '%s' and '%s', but only one of them is a 'master' alias\n", alias1->name, alias2->name );
		}
		return 0;
	}
	if ( alias1->isSlave != alias2->isSlave ) {
		if ( reportErrors ) {
			Com_Error( ERR_DROP, "\x15tried to blend between sound aliases '%s' and '%s', but only one of them is a 'slave' alias\n", alias1->name, alias2->name );
		}
		return 0;
	}
	if ( alias1->loop
	  && ( alias1->pitchMin != alias1->pitchMax
	    || alias2->pitchMin != alias2->pitchMax ) ) {
		if ( reportErrors ) {
			Com_Error( ERR_DROP, "\x15tried to blend between sound aliases '%s' and '%s', but they are looping and at least one of them has a random pitch\n", alias1->name, alias2->name );
		}
		return 0;
	}
	if ( alias1->loop
	  && ( alias1->volMin != alias1->volMax
	    || alias2->volMin != alias2->volMax ) ) {
		if ( reportErrors ) {
			Com_Error( ERR_DROP, "\x15tried to blend between sound aliases '%s' and '%s', but they are looping and at least one of them has a random volume\n", alias1->name, alias2->name );
		}
		return 0;
	}
	return 1;
}

int MSS_PlayBlendedSoundAliases( snd_alias_t *alias, snd_alias_t *alias2, float blend,
                                         int entnum, float *origin, int startMs ) {
	if ( !alias || !alias2 ) {
		return 0;
	}
	MSS_ValidateSoundAliasBlend( alias, alias2, 1 );
	return MSS_PlaySoundAlias_Internal( alias, alias2, blend, entnum, origin, 0, startMs );
}

int MSS_PlayLocalSoundAlias( int source, int aliasName ) {
	snd_alias_t *alias;

	if ( aliasName ) {
		alias = Com_PickSoundAlias( (const char *) aliasName, source );
		if ( alias ) {
			return MSS_PlaySoundAlias_Internal( alias, alias, 0.0f, g_miles.listenerEntnum,
												g_miles.listenerOrigin, 0, 0 );
		}
	}
	return 0;
}

static void MSS_StartBackground( snd_alias_t *alias, int slot, int msec ) {
	int   chan;
	float volume, pitch;

	MSS_UpdatePause();

	if ( MSS_IsAliasChannel3D( alias->channel ) ) {
		Com_Error( ERR_DROP,
			"\x15" "alias %s sound %s played as an ambient / music track uses a 3D channel type; should probably be channel 'local'\n",
			alias->name, alias->file );
	}
	if ( alias->type != AL_TYPE_STREAM ) {
		Com_Error( ERR_DROP,
			"\x15" "alias %s sound %s played as an ambient / music track is not streamed; type must be 'streamed'\n",
			alias->name, alias->file );
	}

	/* as in MSS_ChoosePitchAndVolume */
	volume = ( random()
			 * ( alias->volMax - alias->volMin ) + alias->volMin )
			 * 0.8f;
	pitch  = random()
			 * ( alias->pitchMax - alias->pitchMin ) + alias->pitchMin;

	chan = MSS_FIRST_STREAM + slot;
	if ( !MSS_IsStreamChannelFree( chan ) ) {
		MSS_StopStreamChannel( chan );
	}

	MSS_StartAliasStreamOnChannel( alias, alias, 0.0f, MSS_NO_ENTITY,
								   g_miles.listenerOrigin, volume, pitch, 0, 0.0f, chan );

	g_miles.bgFade[slot].target = g_miles.channels[chan].volume;
	if ( msec > 0 ) {
		g_miles.bgFade[slot].rate = g_miles.channels[chan].volume / msec;
		g_miles.channels[chan].volume = 0.0f;
	} else {
		g_miles.bgFade[slot].rate = 0.0f;
	}
}

void MSS_StopBackground( int slot, int msec ) {
	if ( MSS_IsStreamChannelFree( MSS_FIRST_STREAM + slot ) ) {
		return;
	}
	if ( !msec ) {
		MSS_StopStreamChannel( MSS_FIRST_STREAM + slot );
		return;
	}
	if ( g_miles.bgFade[slot].target > 0.0f ) {
		g_miles.bgFade[slot].rate   = -g_miles.bgFade[slot].target / msec;
		g_miles.bgFade[slot].target = 0.0f;
	}
}

void MSS_PlayMusicAlias( snd_alias_t *alias ) {
	if ( g_miles.digitalDriver && alias ) {
		if ( MSS_IsStreamChannelFree( MSS_FIRST_STREAM ) ) {
			MSS_StartBackground( alias, 0, 0 );
		}
	}
}

void MSS_StopMusic( int msec ) {
	MSS_StopBackground( 0, msec );
}

void MSS_PlayAmbientAlias( snd_alias_t *alias, int msec ) {
	int                  chan;
	snd_alias_t          *cur;
	mssBackgroundFade_t *fade;
	float                volume;

	if ( !g_miles.digitalDriver || !alias ) {
		return;
	}

	chan = MSS_FIRST_STREAM + g_miles.ambientSlot;
	fade = &g_miles.bgFade[g_miles.ambientSlot];

	if ( !MSS_IsStreamChannelFree( chan ) ) {
		cur = g_miles.channels[chan].alias;
		if ( cur->name == alias->name ) {
			return;
		}
		if ( cur->file == alias->file
			&& cur->loop == alias->loop
			&& cur->pitchMin == alias->pitchMin
			&& cur->pitchMax == alias->pitchMax
			&& cur->channel == alias->channel ) {
			g_miles.channels[chan].alias  = alias;
			g_miles.channels[chan].alias2 = alias;
			/* as in MSS_ChoosePitchAndVolume */
			volume = ( random()
					 * ( alias->volMax - alias->volMin ) + alias->volMin )
					 * 0.8f;
			if ( msec ) {
				fade->rate = ( volume - fade->target ) / msec;
			} else {
				fade->rate = 0.0f;
			}
			fade->target = volume;
			return;
		}
	}

	MSS_StopBackground( g_miles.ambientSlot, msec );
	g_miles.ambientSlot = 3 - g_miles.ambientSlot;
	MSS_StartBackground( alias, g_miles.ambientSlot, msec );
}

/* Allocates the sample and the ring buffer for the raw samples of a cinematic. */
int MSS_BeginRawSamples( int rate, int width, int channels ) {
	int sampleType;
	int bufSize;

	g_miles.rawSampleHandle = AIL_allocate_sample_handle( g_miles.digitalDriver );
	if ( !g_miles.rawSampleHandle ) {
		Com_Error( ERR_DROP, "\x15MILES 2D sound sample allocation failed on raw channel\n" );
	}
	g_miles.rawSampleRate = rate;
	g_miles.rawSampleWidthBytes = width;
	g_miles.rawChannelCount = channels;

	AIL_init_sample( g_miles.rawSampleHandle );
	if ( channels == 1 ) {
		sampleType = ( width != 1 );
	} else {
		sampleType = ( width != 1 ) + 2;
	}
	AIL_set_sample_type( g_miles.rawSampleHandle, sampleType, 0 );
	AIL_set_sample_playback_rate( g_miles.rawSampleHandle, rate );
	AIL_set_sample_volume_pan( g_miles.rawSampleHandle, g_miles.masterVolume, 0.5f );

	bufSize = AIL_minimum_sample_buffer_size( g_miles.digitalDriver, rate, sampleType );
	g_miles.rawSegmentSize = 0x2000;
	if ( bufSize > g_miles.rawSegmentSize ) {
		g_miles.rawSegmentSize = bufSize;
	}
	g_miles.rawRingBuffer = Z_MallocInternal( 32 * g_miles.rawSegmentSize );

	memset( g_miles.rawSegmentReady, 0, sizeof( g_miles.rawSegmentReady ) );
	g_miles.rawReadSegmentIndex = 0;
	g_miles.rawWriteSegmentIndex = 0;
	g_miles.rawWriteSegmentOffset = 0;
	g_miles.rawSampleTimeBaseMsec = 0.0;
	g_miles.rawSampleTimePerByteMsec = (float)1000.0f / ( g_miles.rawChannelCount * g_miles.rawSampleWidthBytes * g_miles.rawSampleRate );
	return 0;
}

void MSS_EndRawSamples( void ) {
	if ( g_miles.rawSampleHandle ) {
		AIL_end_sample( g_miles.rawSampleHandle );
		AIL_release_sample_handle( g_miles.rawSampleHandle );
		g_miles.rawSampleHandle = 0;
		Z_FreeInternal( g_miles.rawRingBuffer );
	}
}

int MSS_RawSamplesTime( void ) {
	if ( !g_miles.rawSampleHandle ) {
		return 0;
	}
	return (unsigned __int64)( (double)(unsigned int)AIL_sample_position( g_miles.rawSampleHandle )
	                           * g_miles.rawSampleTimePerByteMsec + g_miles.rawSampleTimeBaseMsec );
}

void MSS_UpdateRawSamples( void ) {
	int buf;

	if ( !g_miles.rawSampleHandle ) {
		return;
	}
	AIL_set_sample_volume_pan( g_miles.rawSampleHandle, g_miles.masterVolume, 0.5f );

	if ( !g_miles.rawSegmentReady[ g_miles.rawReadSegmentIndex ] ) {
		return;
	}
	buf = AIL_sample_buffer_ready( g_miles.rawSampleHandle );
	if ( buf == -1 ) {
		return;
	}
	g_miles.rawSampleTimeBaseMsec = (double)g_miles.rawSegmentSize * g_miles.rawSampleTimePerByteMsec + g_miles.rawSampleTimeBaseMsec;
	AIL_load_sample_buffer( g_miles.rawSampleHandle, buf,
		g_miles.rawRingBuffer + g_miles.rawReadSegmentIndex * g_miles.rawSegmentSize, g_miles.rawSegmentSize );
	g_miles.rawSegmentReady[g_miles.rawReadSegmentIndex] = 0;
	g_miles.rawReadSegmentIndex = ( g_miles.rawReadSegmentIndex + 1 ) % 32;
}

void MSS_RawSamples( int samples, int rate, int width, int channels, void *data ) {
	int remaining, n;
	int *writeIndex;

	if ( !g_miles.digitalDriver ) {
		return;
	}
	if ( !g_miles.rawSampleHandle ) {
		MSS_BeginRawSamples( rate, width, channels );
		if ( !g_miles.rawSampleHandle ) {
			return;
		}
	}

	remaining = channels * width * samples;
	writeIndex = &g_miles.rawWriteSegmentIndex;
	while ( remaining ) {
		while ( g_miles.rawSegmentReady[ *writeIndex ] ) {
			MSS_Update();
		}
		n = g_miles.rawSegmentSize - g_miles.rawWriteSegmentOffset;
		if ( n > remaining ) {
			n = remaining;
		}
		Com_Memcpy( g_miles.rawRingBuffer + g_miles.rawSegmentSize * g_miles.rawWriteSegmentIndex + g_miles.rawWriteSegmentOffset,
					data, n );
		data = (char *)data + n;
		remaining -= n;
		g_miles.rawWriteSegmentOffset += n;
		if ( g_miles.rawWriteSegmentOffset == g_miles.rawSegmentSize ) {
			g_miles.rawWriteSegmentOffset = 0;
			g_miles.rawSegmentReady[ g_miles.rawWriteSegmentIndex ] = 1;
			g_miles.rawWriteSegmentIndex = ( g_miles.rawWriteSegmentIndex + 1 ) % 32;
		}
	}
}

void MSS_FadeAllSounds( float target, int msec ) {
	g_miles.globalFade[1] = target;
	g_miles.globalFade[2] = target - g_miles.globalFade[0];
	if ( msec ) {
		g_miles.globalFade[2] /= MSS_I2F( msec );
	} else if ( target == 0.0f ) {
		MSS_StopSounds( 0 );
	}
}

int MSS_FadeSelectSounds( float *targets, int msec ) {
	{ double rate;
		g_miles.channelFade[0][1] = targets[0];
		rate = (double)targets[0] - g_miles.channelFade[0][0];
		g_miles.channelFade[0][2] = (float)rate;
		if ( msec ) g_miles.channelFade[0][2] = (float)(rate / (double)msec);
	}
	{ double rate;
		g_miles.channelFade[1][1] = targets[1];
		rate = (double)targets[1] - g_miles.channelFade[1][0];
		g_miles.channelFade[1][2] = (float)rate;
		if ( msec ) g_miles.channelFade[1][2] = (float)(rate / (double)msec);
	}
	{ double rate;
		g_miles.channelFade[2][1] = targets[2];
		rate = (double)targets[2] - g_miles.channelFade[2][0];
		g_miles.channelFade[2][2] = (float)rate;
		if ( msec ) g_miles.channelFade[2][2] = (float)(rate / (double)msec);
	}
	{ double rate;
		g_miles.channelFade[3][1] = targets[3];
		rate = (double)targets[3] - g_miles.channelFade[3][0];
		g_miles.channelFade[3][2] = (float)rate;
		if ( msec ) g_miles.channelFade[3][2] = (float)(rate / (double)msec);
	}
	{ double rate;
		g_miles.channelFade[4][1] = targets[4];
		rate = (double)targets[4] - g_miles.channelFade[4][0];
		g_miles.channelFade[4][2] = (float)rate;
		if ( msec ) g_miles.channelFade[4][2] = (float)(rate / (double)msec);
	}
	{ double rate;
		g_miles.channelFade[5][1] = targets[5];
		rate = (double)targets[5] - g_miles.channelFade[5][0];
		g_miles.channelFade[5][2] = (float)rate;
		if ( msec ) g_miles.channelFade[5][2] = (float)(rate / (double)msec);
	}
	{ double rate;
		g_miles.channelFade[6][1] = targets[6];
		rate = (double)targets[6] - g_miles.channelFade[6][0];
		g_miles.channelFade[6][2] = (float)rate;
		if ( msec ) g_miles.channelFade[6][2] = (float)(rate / (double)msec);
	}
	{ double rate;
		g_miles.channelFade[7][1] = targets[7];
		rate = (double)targets[7] - g_miles.channelFade[7][0];
		g_miles.channelFade[7][2] = (float)rate;
		if ( msec ) g_miles.channelFade[7][2] = (float)(rate / (double)msec);
	}
	{ double rate;
		g_miles.channelFade[8][1] = targets[8];
		rate = (double)targets[8] - g_miles.channelFade[8][0];
		g_miles.channelFade[8][2] = (float)rate;
		if ( msec ) g_miles.channelFade[8][2] = (float)(rate / (double)msec);
	}
	{ double rate;
		g_miles.channelFade[9][1] = targets[9];
		rate = (double)targets[9] - g_miles.channelFade[9][0];
		g_miles.channelFade[9][2] = (float)rate;
		if ( msec ) g_miles.channelFade[9][2] = (float)(rate / (double)msec);
	}
	return (int)targets;
}

void MSS_PauseSounds( void ) {
	int chan, i;

	if ( !g_miles.digitalDriver || g_miles.paused ) {
		return;
	}

	for ( chan = MSS_FIRST_2D ; chan < MSS_FIRST_2D + g_miles.num2DChannels ; chan++ ) {
		if ( !MSS_Is2DChannelFree( chan )
			&& g_miles.channels[chan].alias->channel != 1 ) {
			MSS_Pause2DChannel( chan );
		}
	}

	for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
		if ( !MSS_Is3DChannelFree( i ) ) {
			MSS_Pause3DChannel( i );
		}
	}

	for ( chan = MSS_FIRST_STREAM ; chan < MSS_FIRST_STREAM + g_miles.numStreamChannels ; chan++ ) {
		if ( !MSS_IsStreamChannelFree( chan )
			&& g_miles.channels[chan].alias->channel != 1 ) {
			MSS_PauseStreamChannel( chan );
		}
	}

	g_miles.paused    = 1;
	g_miles.pauseTime = g_miles.time;
}

void MSS_UnpauseSounds( void ) {
	int chan, i, elapsed;

	if ( !g_miles.digitalDriver || !g_miles.paused ) {
		return;
	}
	elapsed = g_miles.time - g_miles.pauseTime;

	for ( chan = MSS_FIRST_2D ; chan < MSS_FIRST_2D + g_miles.num2DChannels ; chan++ ) {
		if ( !MSS_Is2DChannelFree( chan ) && g_miles.channels[chan].paused ) {
			MSS_Unpause2DChannel( chan, elapsed );
		}
	}

	for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
		if ( !MSS_Is3DChannelFree( i ) && g_miles.channels[i].paused ) {
			MSS_Unpause3DChannel( i, elapsed );
		}
	}

	for ( chan = MSS_FIRST_STREAM ; chan < MSS_FIRST_STREAM + g_miles.numStreamChannels ; chan++ ) {
		if ( !MSS_IsStreamChannelFree( chan ) && g_miles.channels[chan].paused ) {
			MSS_UnpauseStreamChannel( chan, elapsed );
		}
	}

	g_miles.paused    = 0;
	g_miles.pauseTime = 0;
}

void MSS_UpdateLoopingSounds( void ) {
	int chan, i;

	if ( !g_miles.digitalDriver || g_miles.paused ) {
		return;
	}

	for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
		if ( !MSS_Is3DChannelFree( i )
			&& g_miles.channels[i].alias->loop
			&& g_miles.channels[i].touchTime != g_miles.loopFrameTime ) {
			MSS_Stop3DChannel( i );
		}
	}

	for ( chan = MSS_FIRST_2D ; chan < MSS_FIRST_2D + g_miles.num2DChannels ; chan++ ) {
		if ( !MSS_Is2DChannelFree( chan )
			&& g_miles.channels[chan].alias->loop
			&& g_miles.channels[chan].touchTime != g_miles.loopFrameTime ) {
			MSS_Stop2DChannel( chan );
		}
	}

	for ( chan = MSS_FIRST_STREAM ; chan < MSS_FIRST_STREAM + g_miles.numStreamChannels ; chan++ ) {
		if ( !MSS_IsStreamChannelFree( chan )
			&& g_miles.channels[chan].alias->loop
			&& g_miles.channels[chan].touchTime != g_miles.loopFrameTime ) {
			MSS_StopStreamChannel( chan );
		}
	}

	g_miles.loopFrameTime = g_miles.time;
}

static int MSS_UpdateBackgroundVolume( int slot, int msec ) {
	int   chan = MSS_FIRST_STREAM + slot;
	float v;

	v = msec * (float)g_miles.bgFade[slot].rate + g_miles.channels[chan].volume;

	if ( g_miles.bgFade[slot].rate > 0.0f ) {
		if ( v > g_miles.bgFade[slot].target ) {
			v = g_miles.bgFade[slot].target;
		}
	} else if ( v < g_miles.bgFade[slot].target ) {
		v = g_miles.bgFade[slot].target;
		if ( v == 0.0f ) {
			AIL_close_stream( MSS_STREAM_HANDLE( chan ) );
			MSS_STREAM_HANDLE( chan ) = 0;
			g_miles.channels[chan].paused = 0;
			return 0;
		}
	}

	g_miles.channels[chan].touchTime = g_miles.loopFrameTime;
	g_miles.channels[chan].volume    = v;
	return 1;
}

void MSS_UpdateVolume( float *fade, int msec ) {
	fade[0] = msec * fade[2] + fade[0];

	if ( fade[2] < 0.0f ) {
		if ( fade[0] < fade[1] ) {
			fade[0] = fade[1];
			fade[2] = 0.0f;
		}
	} else if ( fade[0] > fade[1] ) {
		fade[0] = fade[1];
		fade[2] = 0.0f;
	}
}

void MSS_UpdateMasterVolumes( int msec ) {
	int i;

	for ( i = 0 ; i < MSS_NUM_ALIAS_CHANNELS ; i++ ) {
		MSS_UpdateVolume( g_miles.channelFade[i], msec );
	}

	if ( g_miles.globalFade[2] == 0.0f ) {
		if ( !mss_volume->modified ) {
			return;
		}
	} else {
		MSS_UpdateVolume( g_miles.globalFade, msec );
		if ( g_miles.globalFade[0] == 0.0f && g_miles.globalFade[2] == 0.0f ) {
			MSS_StopSounds( 0 );
		}
	}

	mss_volume->modified = qfalse;
	g_miles.masterVolume = MSS_MAX( 0.0f, MSS_MIN( 1.0f, mss_volume->value ) ) * g_miles.globalFade[0];
}

int MSS_AnyMasters( void ) {
	int chan, i, h;

	for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
		if ( ( !MSS_Is3DChannelFree( i ) )
			&& g_miles.channels[i].alias->isMaster ) {
			return 1;
		}
	}

	for ( chan = MSS_FIRST_STREAM ; chan < MSS_FIRST_STREAM + g_miles.numStreamChannels ; chan++ ) {
		if ( !MSS_STREAM_HANDLE( chan ) ) {
			continue;
		}
		if ( g_miles.channels[chan].paused || AIL_stream_status( MSS_STREAM_HANDLE( chan ) ) != SMP_DONE ) {
			if ( g_miles.channels[chan].alias->isMaster ) {
				return 1;
			}
		} else {
			AIL_close_stream( MSS_STREAM_HANDLE( chan ) );
			MSS_STREAM_HANDLE( chan ) = 0;
		}
	}

	for ( chan = MSS_FIRST_2D ; chan < MSS_FIRST_2D + g_miles.num2DChannels ; chan++ ) {
		if ( ( !MSS_Is2DChannelFree( chan ) )
			&& g_miles.channels[chan].alias->isMaster ) {
			return 1;
		}
	}
	return 0;
}

static void MSS_Update3DChannel( int msec, int chan ) {
	snd_alias_t *alias, *alias2;
	int         h;
	vec3_t      origin;
	float       blend, volume, oneMinusBlend, minDist, maxDist, dist, ducked;

	(void)msec;

	alias  = g_miles.channels[chan].alias;
	alias2 = g_miles.channels[chan].alias2;
	blend  = g_miles.channels[chan].blend;
	volume = g_miles.channels[chan].volume;
	h      = g_miles.handles3D[chan];

	MSS_GetCurrent3DPosition( g_miles.channels[chan].entnum, g_miles.channels[chan].localOrigin, origin );
	MSS_Set3DPosition( h, origin );

	oneMinusBlend = 1.0f - blend;
	minDist = oneMinusBlend * alias->distMin + blend * alias2->distMin;
	maxDist = oneMinusBlend * alias->distMax + blend * alias2->distMax;

	dist = VectorDistance( origin, g_miles.listenerOrigin );
	dist = dist - minDist;
	if ( dist <= 0.0f ) {
		dist = 1.0f;
	} else {
		dist = dist / ( maxDist - minDist );
		if ( dist >= 1.0f ) {
			dist = 0.0f;
		} else {
			dist = 1.0f - dist;
		}
	}

	volume = dist * volume;
	if ( g_miles.anyMasters && alias->isSlave ) {
		ducked = oneMinusBlend * alias->slavePercent + blend * alias2->slavePercent;
		if ( volume > ducked ) {
			volume = ducked;
		}
	}

	volume = volume * g_miles.channelFade[ alias->channel ][0];
	AIL_set_3D_sample_volume( h, g_miles.masterVolume * volume );
}

static void MSS_Update2DChannel( int msec, int chan ) {
	snd_alias_t *alias;
	int         h;
	float       volume, blend, ducked;

	(void)msec;

	alias  = g_miles.channels[chan].alias;
	volume = g_miles.channels[chan].volume;
	blend  = g_miles.channels[chan].blend;
	h      = MSS_2D_HANDLE( chan );

	if ( g_miles.anyMasters && alias->isSlave ) {
		ducked = ( 1.0f - blend ) * alias->slavePercent
		       +          blend   * g_miles.channels[chan].alias2->slavePercent;
		if ( volume > ducked ) {
			volume = ducked;
		}
	}

	volume = volume * g_miles.channelFade[ alias->channel ][0];
	AIL_set_sample_volume_pan( h, volume * g_miles.masterVolume, 0.5f );
}

static void MSS_UpdateStreamChannel( int msec, int chan ) {
	snd_alias_t *alias, *alias2;
	int         h;
	float       volume, pan, blend, ducked;

	if ( chan < MSS_FIRST_STREAM + MSS_NUM_BACKGROUND
		&& !MSS_UpdateBackgroundVolume( chan - MSS_FIRST_STREAM, msec ) ) {
		return;
	}

	alias  = g_miles.channels[chan].alias;
	alias2 = g_miles.channels[chan].alias2;
	blend  = g_miles.channels[chan].blend;
	volume = g_miles.channels[chan].volume;
	h      = MSS_STREAM_HANDLE( chan );
	pan    = 0.5f;

	if ( MSS_STREAM_INFO( chan ).spatialized ) {
		MSS_GetCurrent3DPosition( g_miles.channels[chan].entnum, g_miles.channels[chan].localOrigin,
								  MSS_STREAM_INFO( chan ).origin );
		MSS_SpatializeStream( &volume, chan - MSS_FIRST_STREAM, &pan );
	}

	if ( g_miles.anyMasters && alias->isSlave ) {
		ducked = ( 1.0f - blend ) * alias->slavePercent
		       +          blend   * alias2->slavePercent;
		if ( volume > ducked ) {
			volume = ducked;
		}
	}

	volume *= g_miles.channelFade[ alias->channel ][0];
	AIL_set_stream_volume_pan( h, g_miles.masterVolume * volume, pan );
}

static void MSS_UpdateAllChannels( int msec ) {
	int chan;

	g_miles.anyMasters = MSS_AnyMasters();

	for ( chan = 0 ; chan < g_miles.max3DChannels ; chan++ ) {
		if ( !MSS_Is3DChannelFree( chan ) ) {
			MSS_Update3DChannel( msec, chan );
		}
	}

	for ( chan = MSS_FIRST_STREAM ; chan < MSS_FIRST_STREAM + g_miles.numStreamChannels ; chan++ ) {
		if ( !MSS_IsStreamChannelFree( chan ) ) {
			MSS_UpdateStreamChannel( msec, chan );
		}
	}

	for ( chan = MSS_FIRST_2D ; chan < MSS_FIRST_2D + g_miles.num2DChannels ; chan++ ) {
		if ( !MSS_Is2DChannelFree( chan ) ) {
			MSS_Update2DChannel( msec, chan );
		}
	}
}

unsigned int MSS_RoomTypeFromString( const char *name ) {
	unsigned int i;
	int          index;
	static const char *mss_roomTypeNames[26] = {
		"generic",      "paddedcell",   "room",        "bathroom",
		"livingroom",   "stoneroom",    "auditorium",  "concerthall",
		"cave",         "arena",        "hangar",      "carpetedhallway",
		"hallway",      "stonecorridor","alley",       "forest",
		"city",         "mountains",    "quarry",      "plain",
		"parkinglot",   "sewerpipe",    "underwater",  "drugged",
		"dizzy",        "psychotic"
	};

	if ( *name < '0' || *name > '9' ) {
		for ( i = 0 ; i < 26 ; i++ ) {
			if ( !_stricmp( name, mss_roomTypeNames[i] ) ) {
				return i;
			}
		}
	} else {
		index = Q_atoi( name );
		if ( index >= 0 && (unsigned int)index < 26 ) {
			return index;
		}
	}

	Com_Printf( "roomtype must be an integer from 0 to %i, or one of the following strings:\n", 25 );
	for ( i = 0 ; i < 26 ; i++ ) {
		Com_Printf( "  %s\n", mss_roomTypeNames[i] );
	}
	return 0;
}

void MSS_SetEnvironmentEffects( const char *roomName, float target, int msec ) {
	unsigned int roomType;
	int          i;

	if ( eaxEnabled ) {
		/* with EAX the room comes from the map's data set; only underwater
		 * still sets the room type */
		if ( !strcmp( roomName, "underwater" ) ) {
			eaxUnderwater = qtrue;
			roomType = MSS_RoomTypeFromString( roomName );
			AIL_set_digital_master_room_type( g_miles.digitalDriver, roomType );
			AIL_set_3D_room_type( g_miles.provider3D, roomType );
			g_miles.roomType = roomType;
			g_miles.wetTarget = target;
			if ( msec < 1 ) {
				msec = 1;
			}
			g_miles.wetRate = ( target - g_miles.wetLevel ) / msec;
		} else {
			if ( eaxUnderwater ) {
				eaxUnderwater = qfalse;
				for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
					if ( !MSS_Is3DChannelFree( i ) ) {
						AIL_set_3D_sample_effects_level( g_miles.handles3D[i], 1.0f );
					}
				}
			}
		}
	} else {
		if ( !g_miles.digitalDriver ) {
			return;
		}
		roomType = MSS_RoomTypeFromString( roomName );
		AIL_set_digital_master_room_type( g_miles.digitalDriver, roomType );
		AIL_set_3D_room_type( g_miles.provider3D, roomType );
		g_miles.roomType = roomType;
		g_miles.wetTarget = target;
		if ( msec < 1 ) {
			msec = 1;
		}
		g_miles.wetRate = ( target - g_miles.wetLevel ) / msec;
	}
}

void MSS_UpdateRoomEffects( int msec ) {
	int     chan, i;

	if ( mss_roomtype->modified || mss_wetlevel->modified ) {
		mss_roomtype->modified = qfalse;
		mss_wetlevel->modified = qfalse;
		MSS_SetEnvironmentEffects( mss_roomtype->string,
			MSS_MAX( 0.0f, MSS_MIN( 1.0f, mss_wetlevel->value ) ), 0 );
	}

	if ( g_miles.wetRate != 0.0f ) {
		g_miles.wetLevel = msec * g_miles.wetRate + g_miles.wetLevel;
		if ( g_miles.wetRate < 0.0f ) {
			if ( g_miles.wetLevel <= g_miles.wetTarget ) {
				g_miles.wetLevel = g_miles.wetTarget;
				g_miles.wetRate  = 0.0f;
			}
		} else if ( g_miles.wetLevel >= g_miles.wetTarget ) {
			g_miles.wetLevel = g_miles.wetTarget;
			g_miles.wetRate  = 0.0f;
		}

		for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
			if ( !MSS_Is3DChannelFree( i ) ) {
				AIL_set_3D_sample_effects_level( g_miles.handles3D[i], g_miles.wetLevel );
			}
		}

		for ( chan = MSS_FIRST_2D ; chan < MSS_FIRST_2D + g_miles.num2DChannels ; chan++ ) {
			if ( !MSS_Is2DChannelFree( chan ) ) {
				AIL_set_sample_reverb_levels( MSS_2D_HANDLE( chan ), 1.0f, g_miles.wetLevel );
			}
		}

		for ( chan = MSS_FIRST_STREAM ; chan < MSS_FIRST_STREAM + g_miles.numStreamChannels ; chan++ ) {
			if ( !MSS_IsStreamChannelFree( chan ) ) {
				AIL_set_stream_reverb_levels( MSS_STREAM_HANDLE( chan ), 1.0f, g_miles.wetLevel );
			}
		}
	}
}

void MSS_UpdateTimeScale( void ) {
	float scale = com_timescale->value;
	float ratio;
	int   chan, i, h, rate;

	if ( scale <= 0.0f ) {
		scale = 1.0f;
	}
	if ( scale == g_miles.timeScale ) {
		return;
	}

	ratio = scale / g_miles.timeScale;
	g_miles.timeScale = scale;

	for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
		if ( !MSS_Is3DChannelFree( i ) ) {
			h = g_miles.handles3D[i];
			rate = AIL_3D_sample_playback_rate( h );
			AIL_set_3D_sample_playback_rate( h, MSS_FTOL( ratio * rate ) );
		}
	}

	for ( chan = MSS_FIRST_STREAM ; chan < MSS_FIRST_STREAM + g_miles.numStreamChannels ; chan++ ) {
		if ( !MSS_IsStreamChannelFree( chan ) ) {
			h = MSS_STREAM_HANDLE( chan );
			rate = AIL_stream_playback_rate( h );
			AIL_set_stream_playback_rate( h, MSS_FTOL( ratio * rate ) );
		}
	}

	for ( chan = MSS_FIRST_2D ; chan < MSS_FIRST_2D + g_miles.num2DChannels ; chan++ ) {
		if ( !MSS_Is2DChannelFree( chan ) ) {
			h = MSS_2D_HANDLE( chan );
			rate = AIL_sample_playback_rate( h );
			AIL_set_sample_playback_rate( h, MSS_FTOL( ratio * rate ) );
		}
	}
}

void MSS_UpdatePause( void ) {
	int paused = ( cl_paused->integer != 0 );

	if ( paused == g_miles.paused ) {
		return;
	}
	if ( paused ) {
		MSS_PauseSounds();
	} else {
		MSS_UnpauseSounds();
	}
}

void MSS_Update( void ) {
	int now, msec, paused;

	if ( !g_miles.digitalDriver ) {
		return;
	}
	g_miles.cpuPercent = AIL_digital_CPU_percent( g_miles.digitalDriver );
	if ( com_statmon->integer && g_miles.cpuPercent > 2 ) {
		StatMon_Warning( 2, 3000, "gfx/2d/warning@soundcpu.jpg" );
	}

	now       = Sys_Milliseconds();
	msec      = now - g_miles.time;
	g_miles.time += msec;

	paused = ( cl_paused->integer != 0 );
	if ( paused != g_miles.paused ) {
		if ( paused ) {
			MSS_PauseSounds();
		} else {
			MSS_UnpauseSounds();
		}
	}

	MSS_UpdateMasterVolumes( msec );

	if ( !g_miles.paused ) {
		if ( g_miles.pendingRestore ) {
			MSS_Restore( g_miles.pendingRestore, g_miles.pendingRestoreSize );
			Z_FreeInternal( g_miles.pendingRestore );
			g_miles.pendingRestore     = 0;
			g_miles.pendingRestoreSize = 0;
		}
		MSS_UpdateTimeScale();
		MSS_UpdateRoomEffects( msec );
		MSS_UpdateAllChannels( msec );
	}

	MSS_UpdateRawSamples();
}

void MSS_StopSounds( int flags ) {
	int chan, i;

	if ( !g_miles.digitalDriver ) {
		return;
	}

	if ( ( flags & 8 ) == 0 ) {
		for ( chan = MSS_FIRST_2D ; chan < MSS_FIRST_2D + g_miles.num2DChannels ; chan++ ) {
			if ( !MSS_Is2DChannelFree( chan ) ) {
				MSS_Stop2DChannel( chan );
			}
		}
		for ( i = 0 ; i < g_miles.max3DChannels ; i++ ) {
			if ( !MSS_Is3DChannelFree( i ) ) {
				MSS_Stop3DChannel( i );
			}
		}
	}

	for ( chan = MSS_FIRST_STREAM ; chan < MSS_FIRST_STREAM + g_miles.numStreamChannels ; chan++ ) {
		if ( !MSS_IsStreamChannelFree( chan )
			&& ( !( flags & 2 ) || chan != 32 )
			&& ( !( flags & 4 ) || ( chan != 33 && chan != 34 ) ) ) {
			MSS_StopStreamChannel( chan );
		}
	}

	if ( ( flags & 1 ) == 0 ) {
		MSS_SetEnvironmentEffects( "generic", 0.0f, 0 );
	}
}

/* Loads sound/<name>, parses its WAV header, and returns a hunk block holding
   an AILSOUNDINFO header immediately followed by the (optionally resampled)
   audio. */
AILSOUNDINFO *MSS_LoadSoundFile( const char *name, int source ) {
	char         *path;
	void         *fileData;
	AILMIXINFO    info;
	AILSOUNDINFO *sound;

	if ( !g_miles.digitalDriver ) {
		return 0;
	}

	path = va( "sound/%s", name );
	if ( FS_ReadFile( path, &fileData ) < 0 ) {
		Com_Printf( "^1Sound file '%s' not found\n", path );
		return 0;
	}

	if ( !AIL_WAV_info( fileData, &info.Info ) ) {
		Com_Printf( "Sound file '%s' is in an invalid or corrupted format\n", path );
		FS_FreeFile( fileData );
		return 0;
	}

	if ( info.Info.rate <= (unsigned int)g_miles.driverRate
		&& ( info.Info.bits <= g_miles.driverBits || info.Info.format == 17 )
		&& (int)info.Info.channels <= g_miles.driverChannels ) {
		/* already playable by the driver -- copy the header and samples verbatim */
		sound = (AILSOUNDINFO *)Hunk_AllocInternal( ( info.Info.data_len + 39 ) & 0xFFFFFFFC );
		memcpy( sound, &info.Info, sizeof( info.Info ) );
		sound->data_ptr    = (char *)sound + sizeof( AILSOUNDINFO );
		sound->initial_ptr = (char *)sound + sizeof( AILSOUNDINFO );
		Com_Memcpy( (char *)sound + sizeof( AILSOUNDINFO ),
					info.Info.data_ptr, info.Info.data_len );
	} else {
		/* resample down to the driver's rate / bit depth / channel count */
		unsigned int destRate    = info.Info.rate;
		unsigned int destSamples = info.Info.samples;
		int          destBits, destChannels;
		int          destFormat, destSize;
		void        *destData;

		if ( info.Info.rate > (unsigned int)g_miles.driverRate ) {
			do {
				destRate    >>= 1;
				destSamples >>= 1;
			} while ( destRate > (unsigned int)g_miles.driverRate );
		}
		destBits = g_miles.driverBits < info.Info.bits ? g_miles.driverBits : info.Info.bits;
		destChannels = g_miles.driverChannels < (int)info.Info.channels ? g_miles.driverChannels : info.Info.channels;

		destFormat = MSS_SampleType( info.Info.format, destBits, destChannels );
		destSize   = AIL_size_processed_digital_audio( destRate, destFormat, 1, &info );

		sound = (AILSOUNDINFO *)Hunk_AllocInternal( ( destSize + 39 ) & 0xFFFFFFFC );

		sound->format      = info.Info.format;
		destData           = (char *)sound + sizeof( AILSOUNDINFO );
		sound->data_ptr    = destData;
		sound->data_len    = destSize;
		sound->rate        = destRate;
		sound->bits        = destBits;
		sound->channels    = destChannels;
		sound->samples     = destSamples;
		sound->block_size  = info.Info.block_size;
		sound->initial_ptr = destData;

		AIL_process_digital_audio( destData, destSize, destRate, destFormat, 1, &info );
	}

	FS_FreeFile( fileData );
	return sound;
}

void MSS_UnloadSoundFile() {
	;
}

int MSS_GetSoundFileSize( AILSOUNDINFO *sound ) {
	/* the audio and the AILSOUNDINFO header */
	return sound->data_len + 36;
}

/* RAD's mss32.lib normally supplies MSS_ShutdownAtExit and
 * MSS_auto_cleanup (mss32.h's AIL_startup() macro calls MSS_auto_cleanup).
 * Newer compilers get these copies instead of the library's. */
#if _MSC_VER > 1300
static void MSS_ShutdownAtExit( void ) {
	AIL_shutdown();
}

int MSS_auto_cleanup( void ) {
	atexit( MSS_ShutdownAtExit );
	return 0;
}
#endif

static void MSS_InitFailed( void ) {
	if ( Cvar_Get( "r_vc_compile", "0", 0 )->integer != 2 ) {
#ifdef SINGLEPLAYER
		Com_Error( ERR_FATAL, "EXE_ERR_MSS_INIT_FAILED_MP" );
#else
		Com_Printf( "Miles sound system initialization failed\n" );
#endif
	}
}

void MSS_Init( void ) {
	cvar_t      *volume;
	unsigned int now;
	int          i;

	Com_Printf( "\n------- Miles sound system initialization -------\n" );

	mss_q3fs = Cvar_Get( "mss_q3fs", "1", 32  );
	if ( mss_q3fs->integer ) {
		AIL_set_file_callbacks( (AIL_FILE_OPEN_CB) MSS_FileOpenCallback,
								(AIL_FILE_CLOSE_CB)MSS_FileCloseCallback,
								(AIL_FILE_SEEK_CB) MSS_FileSeekCallback,
								(AIL_FILE_READ_CB) MSS_FileReadCallback );
	}
	AIL_set_redist_directory( "miles" );

	if ( !AIL_startup() ) {
		MSS_InitFailed();
		return;
	}

	mss_errorOnMissing = Cvar_Get( "mss_errorOnMissing", "1", 1 );
	mss_khz            = Cvar_Get( "mss_khz",    "44", 0x21 );
	mss_bits           = Cvar_Get( "mss_bits",   "16", 0x21 );
	mss_stereo         = Cvar_Get( "mss_stereo", "1",  0x21 );
	mss_3d_provider    = Cvar_Get( "mss_3d_provider",
									"Miles Fast 2D Positional Audio", 0x21 );
	mss_volume         = Cvar_Get( "mss_volume",   "0.8", 1 );
	mss_roomtype       = Cvar_Get( "mss_roomtype", "0", 0x200 );
	mss_wetlevel       = Cvar_Get( "mss_wetlevel", "0", 0x200 );

	if ( !MSS_Init2D() ) {
		AIL_shutdown();
		memset( &g_miles, 0, sizeof( g_miles ) );
		MSS_InitFailed();
		return;
	}

	if ( !MSS_Init3DProvider( mss_3d_provider->string, 1 ) ) {
		AIL_shutdown();
		memset( &g_miles, 0, sizeof( g_miles ) );
		MSS_InitFailed();
		return;
	}

	MSS_InitChannels();

	g_miles.globalFade[0]    = 1.0f;
	g_miles.globalFade[1] = 1.0f;
	g_miles.globalFade[2]   = 0.0f;

	for ( i = 0 ; i < sizeof( g_miles.channelFade ) / sizeof( g_miles.channelFade[0] ) ; i++ ) {
		g_miles.channelFade[i][0] = 1.0f;
		g_miles.channelFade[i][1] = 1.0f;
		g_miles.channelFade[i][2] = 0.0f;
	}

	if ( !sys_timeBaseInit ) {
		sys_timeBase     = timeGetTime();
		sys_timeBaseInit = 1;
	}
	now               = timeGetTime() - sys_timeBase;
	g_miles.time          = now;
	g_miles.loopFrameTime = now;
	g_miles.anyMasters    = 0;

	volume = mss_volume;
	g_miles.masterVolume = MSS_MAX( 0.0f, MSS_MIN( 1.0f, volume->value ) );

	Com_Printf( "------- Miles successfully initialized -------\n" );
}

void MSS_Shutdown( void ) {
	if ( g_miles.pendingRestore ) {
		Z_FreeInternal( g_miles.pendingRestore );
	}
	if ( !g_miles.digitalDriver ) {
		return;
	}

	MSS_StopSounds( 0 );

	Com_UnloadSoundAliases( SND_LOCALE_INGAME );
	Com_UnloadSoundAliases( SND_LOCALE_MENU );

	AIL_close_3D_provider( g_miles.provider3D );
	g_miles.provider3D = 0;
	if ( eaxEnabled ) {
		ReleaseEAXManager();
		eaxEnabled = qfalse;
	}
	AIL_shutdown();
	memset( &g_miles, 0, sizeof( g_miles ) );
}

void MSS_ErrorCleanup() {
	if ( g_miles.pendingRestore ) {
		Z_FreeInternal( g_miles.pendingRestore );
		g_miles.pendingRestore = 0;
	}
}

void MSS_SetDirectSoundHWND( void *hwnd ) {
	if ( g_miles.digitalDriver ) {
		AIL_set_DirectSound_HWND( g_miles.digitalDriver, hwnd );
	}
}

#define MSS_ERR_SAVE_OVERFLOW \
	"\x15" "buffer overflow while saving sound state: more than %i bytes used\n"
#define MSS_ERR_RESTORE_OVERFLOW \
	"\x15" "buffer overflow while restoring sound state: probably due to an old or corrupt savegame\n"
#define MSS_ERR_STATE_TOO_BIG \
	"\x15" "sound state buffer size too big; probably due to an old or corrupt savegame\n"

int MSS_Write( byte *base, int offset, signed int size, const void *src, unsigned int count ) {
	if ( (int)( offset + count ) > size ) {
		Com_Error( ERR_DROP, MSS_ERR_SAVE_OVERFLOW, size );
	}
	memcpy( base + offset, src, count );
	return offset + count;
}

int MSS_Read( signed int size, byte *base, int offset, unsigned int count, void *dst ) {
	if ( (int)( offset + count ) > size ) {
		Com_Error( ERR_DROP, MSS_ERR_RESTORE_OVERFLOW );
	}
	memcpy( dst, base + offset, count );
	return offset + count;
}

/* Writes the part of a channel that is saved. */
static int MSS_SaveChanInfo( byte *base, int offset, int size, int chanPtr ) {
	const mssChannel_t *ch = (const mssChannel_t *)chanPtr;

	offset = MSS_Write( base, offset, size, &ch->entnum, 2 );
	offset = MSS_Write( base, offset, size, &ch->channel, 1 );
	offset = MSS_Write( base, offset, size, &ch->endTime, 4 );
	offset = MSS_Write( base, offset, size, &ch->volume, 4 );
	offset = MSS_Write( base, offset, size, &ch->blend, 4 );
	return MSS_Write( base, offset, size, ch->localOrigin, 12 );
}

/* Inverse of MSS_SaveChanInfo; the fields that are not saved are cleared. */
static int MSS_RestoreChanInfo( mssChannel_t *ch, int size, byte *base, int offset ) {
	memset( ch, 0, sizeof( *ch ) );

	offset = MSS_Read( size, base, offset, 2, &ch->entnum );
	offset = MSS_Read( size, base, offset, 1, &ch->channel );
	offset = MSS_Read( size, base, offset, 4, &ch->endTime );
	offset = MSS_Read( size, base, offset, 4, &ch->volume );
	offset = MSS_Read( size, base, offset, 4, &ch->blend );
	offset = MSS_Read( size, base, offset, 12, &ch->localOrigin );
	return offset;
}


#define MSS_ALIAS_SOURCE    1

#define MSS_TYPE_LOADED     1
#define MSS_TYPE_STREAMED   2

typedef struct {
	float   startFraction;
	float   pitch;
	float   volume;
	vec3_t  position;
} mssSave3D_t;

typedef struct {
	float   startFraction;
	float   pitch;
	float   volume;
	float   pan;
} mssSave2D_t;

typedef struct {
	float   startFraction;
	int     rate;
	float   channelVolume;
	float   volume;
	float   pan;
	vec3_t  origin;
} mssSaveStream_t;

static int MSS_Save3DChannel( int chan, byte *base, int offset, int size ) {
	int           h;
	int           aliasIndex, alias2Index;
	unsigned int  sampleOffset, sampleLength;
	int           rate;
	float         vol;
	mssSave3D_t   saved;

	if ( MSS_Is3DChannelFree( chan ) ) {
		return offset;
	}

	h = MSS_3D_HANDLE( chan );
	aliasIndex = Com_SoundAliasIndex( g_miles.channels[chan].alias, MSS_ALIAS_SOURCE );
	if ( !aliasIndex ) {
		return offset;
	}
	alias2Index = Com_SoundAliasIndex( g_miles.channels[chan].alias2, MSS_ALIAS_SOURCE );
	if ( !alias2Index ) {
		return offset;
	}

	sampleOffset = AIL_3D_sample_offset( h );
	sampleLength = AIL_3D_sample_length( h );
	rate         = AIL_3D_sample_playback_rate( h );
	if ( !sampleLength || !rate ) {
		return offset;
	}

	saved.startFraction = (float)( MSS_I2F( sampleOffset ) / MSS_I2F( sampleLength ) );
	saved.pitch         = g_miles.channels[chan].pitch;

	vol = AIL_3D_sample_volume( h );
	if ( g_miles.masterVolume != 0.0f ) {
		saved.volume = vol / g_miles.masterVolume;
	} else {
		saved.volume = g_miles.channels[chan].volume;
	}

	AIL_3D_position( h, &saved.position[0], &saved.position[1], &saved.position[2] );

	offset = MSS_Write( base, offset, size, &aliasIndex, 2 );
	offset = MSS_Write( base, offset, size, &alias2Index, 2 );
	offset = MSS_SaveChanInfo( base, offset, size, (int) &g_miles.channels[chan] );
	return MSS_Write( base, offset, size, &saved, sizeof( mssSave3D_t ) );
}

static int MSS_Restore3DChannel( byte *base, int offset, int size, int aliasIndex ) {
	mssChannel_t ch;
	mssSave3D_t  saved;
	int          alias2Index;
	snd_alias_t *alias, *alias2;
	int          chan;

	alias2Index = 0;
	offset = MSS_Read( size, base, offset, 2, &alias2Index );
	offset = MSS_RestoreChanInfo( &ch, size, base, offset );
	offset = MSS_Read( size, base, offset, sizeof( saved ), &saved );

	alias  = Com_GetSoundAlias( MSS_ALIAS_SOURCE, aliasIndex );
	alias2 = Com_GetSoundAlias( MSS_ALIAS_SOURCE, alias2Index );

	if ( alias && alias2
		&& alias->type == MSS_TYPE_LOADED
		&& alias2->type == MSS_TYPE_LOADED
		&& alias->soundData && alias2->soundData == alias->soundData
		&& MSS_ValidateSoundAliasBlend( alias, alias2, 0 ) ) {
		MSS_StartAlias3DSample( alias, alias2, ch.blend, ch.entnum, saved.position,
		                        saved.volume, saved.pitch, 0,
		                        saved.startFraction, &chan );
		if ( chan >= 0 ) {
			VectorCopy( ch.localOrigin, g_miles.channels[chan].localOrigin );
		}
	}
	return offset;
}

static int MSS_Save2DChannel( int chan, byte *base, int offset, int size ) {
	int           h;
	int           aliasIndex, alias2Index;
	int           totalMs, currentMs, rate;
	mssSave2D_t   saved;

	if ( MSS_Is2DChannelFree( chan ) ) {
		return offset;
	}

	h = MSS_2D_HANDLE( chan );
	aliasIndex = Com_SoundAliasIndex( g_miles.channels[chan].alias, MSS_ALIAS_SOURCE );
	if ( !aliasIndex ) {
		return offset;
	}
	alias2Index = Com_SoundAliasIndex( g_miles.channels[chan].alias2, MSS_ALIAS_SOURCE );
	if ( !alias2Index ) {
		return offset;
	}

	AIL_sample_ms_position( h, &totalMs, &currentMs );
	rate = AIL_sample_playback_rate( h );
	if ( !totalMs || !rate ) {
		return offset;
	}

	saved.startFraction = (float)( MSS_I2F( (unsigned int) currentMs )
	                             / MSS_I2F( (unsigned int) totalMs ) );
	saved.pitch         = g_miles.channels[chan].pitch;

	AIL_sample_volume_pan( h, &saved.volume, &saved.pan );
	if ( g_miles.masterVolume != 0.0f ) {
		saved.volume = saved.volume / g_miles.masterVolume;
	} else {
		saved.volume = g_miles.channels[chan].volume;
	}

	offset = MSS_Write( base, offset, size, &aliasIndex, 2 );
	offset = MSS_Write( base, offset, size, &alias2Index, 2 );
	offset = MSS_SaveChanInfo( base, offset, size, (int) &g_miles.channels[chan] );
	return MSS_Write( base, offset, size, &saved, sizeof( mssSave2D_t ) );
}

static int MSS_Restore2DChannel( byte *base, int offset, int size, int aliasIndex ) {
	mssChannel_t ch;
	mssSave2D_t  saved;
	snd_alias_t *alias, *alias2;
	int          chan;

	if ( offset + 2 > size ) {
		Com_Error( ERR_DROP, MSS_ERR_RESTORE_OVERFLOW );
	}

	offset = MSS_RestoreChanInfo( &ch, size, base, offset + 2 );

	if ( offset + (int) sizeof( saved ) > size ) {
		Com_Error( ERR_DROP, MSS_ERR_RESTORE_OVERFLOW );
	}
	memcpy( &saved, base + offset, sizeof( saved ) );
	offset += sizeof( saved );

	alias  = Com_GetSoundAlias( MSS_ALIAS_SOURCE, aliasIndex );
	alias2 = Com_GetSoundAlias( MSS_ALIAS_SOURCE, aliasIndex );

	if ( alias && alias2
		&& alias->type == MSS_TYPE_LOADED
		&& alias2->type == MSS_TYPE_LOADED
		&& alias->soundData && alias2->soundData == alias->soundData
		&& MSS_ValidateSoundAliasBlend( alias, alias2, 0 ) ) {
		MSS_StartAlias2DSample( alias, alias2, ch.blend, ch.entnum,
		                        saved.volume, saved.pitch, 0,
		                        saved.startFraction, &chan );
		if ( chan >= 0 ) {
			AIL_set_sample_volume_pan( MSS_2D_HANDLE( chan ),
			                           g_miles.masterVolume * saved.volume,
			                           saved.pan );
			VectorCopy( ch.localOrigin, g_miles.channels[chan].localOrigin );
		}
	}
	return offset;
}

static int MSS_SaveStreamChannel( int chan, byte *base, int offset, int size ) {
	int             h;
	mssStreamInfo_t *info;
	int             aliasIndex, alias2Index;
	int             totalMs, currentMs, rate;
	mssSaveStream_t saved;

	if ( chan >= MSS_FIRST_STREAM + MSS_NUM_BACKGROUND ) {
		if ( MSS_IsStreamChannelFree( chan ) ) {
			return offset;
		}
	} else {
		if ( chan == MSS_FIRST_STREAM + 1 || chan == MSS_FIRST_STREAM + 2 ) {
			return offset;
		}
		if ( MSS_IsStreamChannelFree( chan ) ) {
			aliasIndex = 0;
			return MSS_Write( base, offset, size, &aliasIndex, 2 );
		}
	}

	h = MSS_STREAM_HANDLE( chan );

	aliasIndex = Com_SoundAliasIndex( g_miles.channels[chan].alias, MSS_ALIAS_SOURCE );
	if ( !aliasIndex ) {
		return offset;
	}
	alias2Index = Com_SoundAliasIndex( g_miles.channels[chan].alias2, MSS_ALIAS_SOURCE );
	if ( !alias2Index ) {
		return offset;
	}

	AIL_stream_ms_position( h, &totalMs, &currentMs );
	if ( !totalMs ) {
		return offset;
	}
	info = &MSS_STREAM_INFO( chan );

	saved.startFraction = (float)( MSS_I2F( (unsigned int)currentMs )
	                             / MSS_I2F( (unsigned int)totalMs ) );

	rate       = AIL_stream_playback_rate( h );
	saved.rate = MSS_FTOL( (double) rate / g_miles.timeScale );

	saved.channelVolume = g_miles.channels[chan].volume;

	AIL_stream_volume_pan( h, &saved.volume, &saved.pan );
	if ( g_miles.masterVolume != 0.0f ) {
		saved.volume = saved.volume / g_miles.masterVolume;
	} else {
		saved.volume = g_miles.channels[chan].volume;
	}

	VectorCopy( info->origin, saved.origin );

	offset = MSS_Write( base, offset, size, &aliasIndex, 2 );
	offset = MSS_Write( base, offset, size, &alias2Index, 2 );
	offset = MSS_SaveChanInfo( base, offset, size, (int) &g_miles.channels[chan] );
	return MSS_Write( base, offset, size, &saved, sizeof( mssSaveStream_t ) );
}

static int MSS_RestoreStreamChannel( byte *base, int offset, int size,
                                     int aliasIndex, int chan ) {
	mssChannel_t    ch;
	mssSaveStream_t saved;
	snd_alias_t *alias, *alias2;
	int             duration;
	int             h;
	int             offsetMs;

	if ( offset + 2 > size ) {
		Com_Error( ERR_DROP, MSS_ERR_RESTORE_OVERFLOW );
	}

	offset = MSS_RestoreChanInfo( &ch, size, base, offset + 2 );

	if ( offset + (int) sizeof( saved ) > size ) {
		Com_Error( ERR_DROP, MSS_ERR_RESTORE_OVERFLOW );
	}
	memcpy( &saved, base + offset, sizeof( saved ) );
	offset += sizeof( saved );

	alias  = Com_GetSoundAlias( MSS_ALIAS_SOURCE, aliasIndex );
	alias2 = Com_GetSoundAlias( MSS_ALIAS_SOURCE, aliasIndex );

	if ( alias && alias2
		&& alias->type == MSS_TYPE_STREAMED
		&& alias2->type == MSS_TYPE_STREAMED
		&& MSS_ValidateSoundAliasBlend( alias, alias2, 0 ) ) {
		if ( chan < 0 ) {
			duration = MSS_StartAliasStream( alias, alias2, ch.blend, ch.entnum,
			                                 saved.origin,
			                                 saved.channelVolume, 1.0f, 0,
			                                 saved.startFraction, &chan );
		} else {
			duration = MSS_StartAliasStreamOnChannel( alias, alias2, ch.blend,
			                                          ch.entnum, saved.origin,
			                                          saved.channelVolume, 1.0f,
			                                          0, saved.startFraction,
			                                          chan );
		}

		if ( chan >= 0 ) {
			h = MSS_STREAM_HANDLE( chan );

			offsetMs = MSS_FTOL( MSS_I2F( duration ) * saved.startFraction );
			g_miles.channels[chan].endTime -= offsetMs;

			AIL_set_stream_volume_pan( h, g_miles.masterVolume * saved.volume,
			                           saved.pan );
			AIL_set_stream_playback_rate( h,
				MSS_FTOL( MSS_I2F( saved.rate ) * g_miles.channels[chan].pitch
				          * g_miles.timeScale ) );

			VectorCopy( ch.localOrigin, g_miles.channels[chan].localOrigin );
		}
	}
	return offset;
}

int MSS_Save( int size, byte *base ) {
	int   offset;
	int   i;
	int   checksum;
	short terminator = 0;


	checksum = Com_SoundAliasChecksum( MSS_ALIAS_SOURCE );

	offset = MSS_Write( base, 0, size, &checksum, sizeof( checksum ) );
	offset = MSS_Write( base, offset, size, g_miles.channelFade, sizeof( g_miles.channelFade ) );

	offset = MSS_Write( base, offset, size, &g_miles.roomType, 16 );

	offset = MSS_Write( base, offset, size, &g_miles.bgFade[0], sizeof( g_miles.bgFade[0] ) );
	offset = MSS_Write( base, offset, size, &g_miles.bgFade[3], sizeof( g_miles.bgFade[3] ) );
	offset = MSS_Write( base, offset, size, &g_miles.bgFade[4], sizeof( g_miles.bgFade[4] ) );

	if ( g_miles.digitalDriver ) {
		for ( i = 0; i < g_miles.max3DChannels; i++ ) {
			offset = MSS_Save3DChannel( i, base, offset, size );
		}
	}
	offset = MSS_Write( base, offset, size, &terminator, 2 );

	if ( g_miles.digitalDriver ) {
		for ( i = MSS_FIRST_2D; i < g_miles.num2DChannels + MSS_FIRST_2D; i++ ) {
			offset = MSS_Save2DChannel( i, base, offset, size );
		}
	}
	offset = MSS_Write( base, offset, size, &terminator, 2 );

	if ( g_miles.digitalDriver ) {
		for ( i = MSS_FIRST_STREAM; i < g_miles.numStreamChannels + MSS_FIRST_STREAM; i++ ) {
			offset = MSS_SaveStreamChannel( i, base, offset, size );
		}
	}
	return MSS_Write( base, offset, size, &terminator, 2 );
}

void MSS_Restore( byte *buffer, int size ) {
	int offset;
	int i;
	int aliasIndex;
	int checksum;

	if ( !g_miles.digitalDriver ) {
		return;
	}

	offset = MSS_Read( size, buffer, 0, sizeof( checksum ), &checksum );
	if ( checksum != Com_SoundAliasChecksum( MSS_ALIAS_SOURCE ) ) {
		Com_Printf( "^3Couldn't restore sound state: sound aliases have changed since saving.\n" );
		return;
	}

	offset = MSS_Read( size, buffer, offset, sizeof( g_miles.channelFade ), g_miles.channelFade );
	offset = MSS_Read( size, buffer, offset, 16, &g_miles.roomType );

	AIL_set_digital_master_room_type( g_miles.digitalDriver, g_miles.roomType );
	AIL_set_3D_room_type( g_miles.provider3D, g_miles.roomType );

	offset = MSS_Read( size, buffer, offset, sizeof( g_miles.bgFade[0] ), &g_miles.bgFade[0] );
	offset = MSS_Read( size, buffer, offset, sizeof( g_miles.bgFade[3] ), &g_miles.bgFade[3] );
	offset = MSS_Read( size, buffer, offset, sizeof( g_miles.bgFade[4] ), &g_miles.bgFade[4] );

	for ( ;; ) {
		aliasIndex = 0;
		offset = MSS_Read( size, buffer, offset, 2, &aliasIndex );
		if ( !aliasIndex ) {
			break;
		}
		offset = MSS_Restore3DChannel( buffer, offset, size, aliasIndex );
	}

	for ( ;; ) {
		aliasIndex = 0;
		offset = MSS_Read( size, buffer, offset, 2, &aliasIndex );
		if ( !aliasIndex ) {
			break;
		}
		offset = MSS_Restore2DChannel( buffer, offset, size, aliasIndex );
	}

	for ( i = 0; i < MSS_NUM_BACKGROUND; i++ ) {
		if ( i == 1 || i == 2 ) {
			continue;
		}
		aliasIndex = 0;
		offset = MSS_Read( size, buffer, offset, 2, &aliasIndex );
		if ( !aliasIndex ) {
			continue;
		}
		offset = MSS_RestoreStreamChannel( buffer, offset, size, aliasIndex,
		                                   MSS_FIRST_STREAM + i );
	}

	for ( ;; ) {
		aliasIndex = 0;
		offset = MSS_Read( size, buffer, offset, 2, &aliasIndex );
		if ( !aliasIndex ) {
			break;
		}
		offset = MSS_RestoreStreamChannel( buffer, offset, size, aliasIndex, -1 );
	}

	if ( offset != size ) {
		Com_Error( ERR_DROP, MSS_ERR_STATE_TOO_BIG );
	}
}

void MSS_RestoreEventually( int size, int *data ) {
	MSS_StopSounds( 6 );
	if ( g_miles.pendingRestore ) {
		free( g_miles.pendingRestore );
	}
	g_miles.pendingRestoreSize = size;
	g_miles.pendingRestore = Z_MallocInternal( size );
	Com_Memcpy( g_miles.pendingRestore, data, size );
}

static int MSS_GetSoundOverlay2D( mssOverlay_t *buffer, int maxCount ) {
	int i, h, rate, baseRate, chan;

	if ( maxCount > g_miles.num2DChannels ) {
		maxCount = g_miles.num2DChannels;
	}

	for ( i = 0 ; i < maxCount ; i++ ) {
		chan = MSS_FIRST_2D + i;
		if ( MSS_Is2DChannelFree( chan ) ) {
			buffer[i].name = 0;
			continue;
		}
		buffer[i].name = g_miles.channels[chan].alias->file;
		h = MSS_2D_HANDLE( chan );

		rate = AIL_sample_playback_rate( h );
		if ( !rate ) {
			rate = g_miles.channels[chan].baseRate;
		}
		buffer[i].vol = g_miles.channels[chan].volume * 1.25f;
		AIL_sample_volume_pan( h, &buffer[i].rvol, 0 );
		buffer[i].rvol = buffer[i].rvol * 1.25f;
		if ( g_miles.masterVolume != 0.0f ) {
			buffer[i].rvol = buffer[i].rvol / g_miles.masterVolume;
		}
		baseRate = g_miles.channels[chan].baseRate;
		buffer[i].hz  = baseRate;
		buffer[i].pit = (float)( (double)rate / (double)baseRate );
	}
	return maxCount;
}

static int MSS_GetSoundOverlay3D( mssOverlay_t *buffer, int maxCount ) {
	int    i, h, rate, baseRate;
	vec3_t pos;

	if ( maxCount > g_miles.max3DChannels ) {
		maxCount = g_miles.max3DChannels;
	}

	for ( i = 0 ; i < maxCount ; i++ ) {
		if ( MSS_Is3DChannelFree( i ) ) {
			buffer[i].name = 0;
			continue;
		}
		buffer[i].name = g_miles.channels[i].alias->file;
		h = g_miles.handles3D[i];

		AIL_3D_sample_length( h );
		rate = AIL_3D_sample_playback_rate( h );
		if ( !rate ) {
			rate = g_miles.channels[i].baseRate;
		}
		AIL_3D_position( h, &pos[0], &pos[1], &pos[2] );
		VectorDistance( pos, g_miles.listenerOrigin );

		buffer[i].vol = g_miles.channels[i].volume * 1.25f;
		buffer[i].rvol    = AIL_3D_sample_volume( h ) * 1.25f;
		if ( g_miles.masterVolume != 0.0f ) {
			buffer[i].rvol = buffer[i].rvol / g_miles.masterVolume;
		}
		baseRate = g_miles.channels[i].baseRate;
		buffer[i].hz  = baseRate;
		buffer[i].pit = (float)rate / (float)baseRate;
	}
	return maxCount;
}

static int MSS_GetSoundOverlayStream( mssOverlay_t *buffer, int maxCount ) {
	int i, h, rate, baseRate, chan;

	if ( maxCount > g_miles.numStreamChannels ) {
		maxCount = g_miles.numStreamChannels;
	}

	for ( i = 0 ; i < maxCount ; i++ ) {
		chan = MSS_FIRST_STREAM + i;
		if ( MSS_IsStreamChannelFree( chan ) ) {
			buffer[i].name = 0;
			continue;
		}
		buffer[i].name = g_miles.channels[chan].alias->file;
		h = MSS_STREAM_HANDLE( chan );

		rate = AIL_stream_playback_rate( h );
		buffer[i].vol = g_miles.channels[chan].volume * 1.25f;
		AIL_stream_volume_pan( h, &buffer[i].rvol, 0 );
		buffer[i].rvol = buffer[i].rvol * 1.25f;
		if ( g_miles.masterVolume != 0.0f ) {
			buffer[i].rvol = buffer[i].rvol / g_miles.masterVolume;
		}
		baseRate = g_miles.channels[chan].baseRate;
		buffer[i].hz  = baseRate;
		buffer[i].pit = (float)( (double)rate / (double)baseRate );
	}
	return maxCount;
}

int MSS_GetSoundOverlay( int which, void *buffer, int maxCount, int *cpuOut ) {
	if ( !g_miles.digitalDriver ) {
		return 0;
	}
	if ( cpuOut ) {
		*cpuOut = g_miles.cpuPercent;
	}
	switch ( which ) {
	case 1:
		return MSS_GetSoundOverlay3D( buffer, maxCount );
	case 2:
		return MSS_GetSoundOverlayStream( buffer, maxCount );
	case 3:
		return MSS_GetSoundOverlay2D( buffer, maxCount );
	default:
		return 0;
	}
}

void InitEAXManager( void ) {
	eaxManagerCreate_t createManager;
	const char        *mapname;

	eaxDataSetLoaded = qfalse;
	if ( eaxEnabled ) {
		eaxManagerDll = LoadLibraryA( "EAXMan.dll" );
		if ( eaxManagerDll ) {
			createManager = (eaxManagerCreate_t)GetProcAddress( eaxManagerDll, "EaxManagerCreate" );
			if ( createManager && !createManager( &eaxManager ) ) {
				mapname = Cvar_VariableString( "mapname" );
				if ( strcmp( eaxMapName, mapname ) ) {
					EALFileInit( mapname );
					strcpy( eaxMapName, mapname );
				}
				return;
			}
		}
	}

	if ( eaxManagerDll ) {
		FreeLibrary( eaxManagerDll );
		eaxManagerDll = NULL;
	}
	eaxManager = NULL;
	eaxEnabled = qfalse;
}

void ReleaseEAXManager( void ) {
	long room;

	eaxEnabled = qfalse;
	eaxMapName[0] = 0;
	eaxEnvironment = EAX_NO_ENVIRONMENT;
	UnloadEALFile();

	room = EAX_ROOM_MIN;
	AIL_set_3D_provider_preference( g_miles.provider3D, "EAX2 room", &room );

	if ( eaxManager ) {
		eaxManager->lpVtbl->Release( eaxManager );
		eaxManager = NULL;
	}
	if ( eaxManagerDll ) {
		FreeLibrary( eaxManagerDll );
		eaxManagerDll = NULL;
	}
}

void EALFileInit( const char *mapname ) {
	char basename[64];
	char filename[64];
	long room;

	UnloadEALFile();

	StripExtension( mapname, basename );
	sprintf( filename, "eagle/%s.eal", basename );
	eaxDataSetLoaded = LoadEALFile( filename );
	if ( !eaxDataSetLoaded ) {
		/* no data set for this map: no reverb */
		room = EAX_ROOM_MIN;
		AIL_set_3D_provider_preference( g_miles.provider3D, "EAX2 room", &room );
	}
}

qboolean LoadEALFile( const char *filename ) {
	void    *buffer = NULL;
	int     len;
	long    result;
	qboolean loaded;

	loaded = qfalse;
	if ( !eaxManager || !eaxEnabled ) {
		return qfalse;
	}
	if ( strstr( filename, "nomap" ) ) {
		return qfalse;
	}

	eaxEnvironment = EAX_NO_ENVIRONMENT;
	len = FS_ReadFile( filename, &buffer );
	if ( buffer && len != -1 ) {
		result = eaxManager->lpVtbl->LoadDataSet( eaxManager, buffer, EMFLAG_LOADFROMMEMORY );
		FS_FreeFile( buffer );
		if ( !result ) {
			loaded = qtrue;
		}
	} else if ( eaxManager->lpVtbl->LoadDataSet( eaxManager, filename, 0 ) >= 0 ) {
		/* not in the game's file system: let EAXMan.dll look for it */
		loaded = qtrue;
	}
	return loaded;
}

void UnloadEALFile( void ) {
	if ( eaxDataSetLoaded ) {
		eaxManager->lpVtbl->FreeDataSet( eaxManager, 0 );
		eaxDataSetLoaded = qfalse;
	}
}

void UpdateEAXListener( const float *origin ) {
	long                    environment;
	eaxVector_t             pos;
	eaxListenerProperties_t props;

	if ( !eaxDataSetLoaded || eaxUnderwater ) {
		return;
	}

	/* EAX is y up */
	pos.x = origin[0];
	pos.y = origin[2];
	pos.z = origin[1];
	if ( eaxManager->lpVtbl->GetListenerDynamicAttributes( eaxManager, 0, &pos, &environment,
			EMFLAG_LOCKPOSITION ) < 0 ) {
		return;
	}
	if ( environment == eaxEnvironment || !eaxUseEnvironment ) {
		return;
	}
	if ( eaxManager->lpVtbl->GetEnvironmentAttributes( eaxManager, environment, &props ) < 0 ) {
		return;
	}
	props.flAirAbsorptionHF = 0;
	AIL_set_3D_provider_preference( g_miles.provider3D, "EAX all parameters", &props );
	eaxEnvironment = environment;
}

void UpdateEAXBuffer( int handle, const float *origin ) {
	eaxObstructionProperties_t obstruction;
	eaxVector_t                pos;
	eaxVector_t                listenerPos;
	eaxOcclusionProperties_t   occlusion;

	if ( !eaxDataSetLoaded || eaxUnderwater ) {
		return;
	}

	occlusion.flOcclusionDirectRatio = 1.0f;
	pos.x = origin[0];
	pos.y = origin[2];
	pos.z = origin[1];
	if ( eaxManager->lpVtbl->GetSourceDynamicAttributes( eaxManager, 0, &pos,
			&obstruction.lObstruction, &obstruction.flObstructionLFRatio,
			&occlusion.lOcclusion, &occlusion.flOcclusionLFRatio, &occlusion.flOcclusionRoomRatio,
			&listenerPos, 0 ) ) {
		return;
	}
	if ( eaxUseObstruction ) {
		AIL_set_3D_sample_preference( handle, "EAX2 sample obstruction", &obstruction.lObstruction );
		AIL_set_3D_sample_preference( handle, "EAX2 sample obstruction LF ratio",
			&obstruction.flObstructionLFRatio );
	}
	if ( eaxUseOcclusion ) {
		AIL_set_3D_sample_preference( handle, "EAX2 sample occlusion", &occlusion.lOcclusion );
		AIL_set_3D_sample_preference( handle, "EAX2 sample occlusion LF ratio",
			&occlusion.flOcclusionLFRatio );
		AIL_set_3D_sample_preference( handle, "EAX2 sample occlusion room ratio",
			&occlusion.flOcclusionRoomRatio );
	}
}
