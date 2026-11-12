/*
 * com_sndalias.h -- the sound alias system's state
 *
 * When two sound alias files have a row of the same name and sequence, the
 * names of the files decide which of the two is kept.  Two such rows in one
 * file are an error.
 *
 * The menu and the game have alias tables of their own, as have the localized
 * aliases (SND_LOCALE_*).
 *
 * The effects take their sounds from the in-game aliases.
 *
 * Include after qcommon/qcommon.h.
 */
#ifndef __COM_SNDALIAS_H__
#define __COM_SNDALIAS_H__

typedef struct snd_alias_s {
	const char          *name;              /* shared with the whole sequence group */
	const char          *file;              /* shared with every alias naming the same wav */
	const char          *subtitle;          /* NULL when the CSV cell was empty */
	struct _AILSOUNDINFO                *soundData;         /* MSS_LoadSoundFile result, loaded aliases only */
	int                 pickSequence;       /* anti-repeat counter, bumped by Com_PickSoundAlias */
	float               volMin;
	float               volMax;
	float               pitchMin;
	float               pitchMax;
	float               distMin;
	float               distMax;
	int                 channel;            /* sndAliasChannel_t */
	int                 type;               /* sndAliasType_t */
	byte                loop;
	byte                isMaster;
	byte                isSlave;
	byte                streamExists;       /* streamed aliases only */
	float               slavePercent;
	float               probability;        /* selection weight */
	struct snd_alias_s  *hashNext;
} snd_alias_t;

struct snd_alias_build_s;

#define SND_ALIAS_LOCALE_COUNT      3       /* 0 = menu/UI, 1 = in-game, 2 = localized/map */
#define SND_ALIAS_LOADED_SLOTS      SND_ALIAS_LOCALE_COUNT
#define SND_ALIAS_HASH_SIZE         256
#define SND_ALIAS_HASH_SLICE_BYTES  ( SND_ALIAS_HASH_SIZE * (int) sizeof( struct snd_alias_s * ) )

#define SND_LOCALE_MENU             0
#define SND_LOCALE_INGAME           1
#define SND_LOCALE_LOCALIZED        2

extern const char   *snd_currentFile;
extern byte          snd_aliasSetLoaded[SND_ALIAS_LOADED_SLOTS];
typedef struct snd_aliasGlobals_s {
	struct snd_alias_s *aliasHashTable[SND_ALIAS_LOCALE_COUNT][SND_ALIAS_HASH_SIZE];
	struct snd_alias_s *aliasTable[SND_ALIAS_LOCALE_COUNT];
	int                 aliasTableCount[SND_ALIAS_LOCALE_COUNT];
	struct snd_alias_build_s *tempAliases;
} snd_aliasGlobals_t;

extern snd_aliasGlobals_t g_sa;

extern char         snd_aliasLocalizedName[64];
extern int          snd_aliasTableChecksum[SND_ALIAS_LOCALE_COUNT];
extern char         snd_subtitleReference[1024];

/* snd_miles.c */
int MSS_RawSamplesTime( void );
int MSS_Save( int size, byte *base );
int MSS_FadeSelectSounds( float *targets, int msec );
int MSS_GetSoundOverlay( int which, void *buffer, int maxCount, int *cpuOut );
int MSS_PlayBlendedSoundAliases( snd_alias_t *alias, snd_alias_t *alias2, float blend, int entnum, float *origin, int startMs );
int MSS_PlayLocalSoundAlias( int source, int aliasName );
int MSS_PlaySoundAlias( snd_alias_t *alias, int entnum, float *origin, int startMs );
void MSS_EndRawSamples( void );
void MSS_Init( void );
void MSS_Restore( byte *buffer, int size );
void MSS_Shutdown( void );
void MSS_FadeAllSounds( float target, int msec );
void MSS_PlayAmbientAlias( snd_alias_t *alias, int msec );
void MSS_PlayMusicAlias( snd_alias_t *alias );
void MSS_RawSamples( int samples, int rate, int width, int channels, void *data );
void MSS_SetDirectSoundHWND( void *hwnd );
#ifdef SINGLEPLAYER
void MSS_SetListener( const float *origin, const float *axis, int entnum );
void MSS_StopBackground( int slot, int msec );
void MSS_StopMusic( int msec );
#else
void MSS_SetListener( const float *axis, const float *origin, int entnum );
void MSS_StopBackground( int slot, int msec );
#endif
void MSS_UpdateLoopingSounds( void );
void MSS_ErrorCleanup( void );
void MSS_SetEnvironmentEffects( const char *roomName, float target, int msec );
void MSS_StopSounds( int flags );
void MSS_UnloadSoundFile( void );

/* com_sndalias.c */
int Com_SoundAliasChecksum( int source );
void Com_LoadSoundAliases( const char *name, int source );
void Com_UnloadSoundAliases( int source );
void Com_WriteLocalizedSoundAliasFiles( void );
int Com_SoundAliasIndex( const snd_alias_t *alias, int source );
snd_alias_t *Com_FindSoundAlias( const char *name, int source );
const char *Com_SoundAliasString( const char *name, int source );
snd_alias_t *Com_GetSoundAlias( int source, int index );
snd_alias_t *Com_PickSoundAlias( const char *name, int source );

#endif /* __COM_SNDALIAS_H__ */
