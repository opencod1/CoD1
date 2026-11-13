/*
 * mss32.h -- Miles Sound System (mss32.dll) bindings.
 *
 * mss32.dll is linked through the import table.  Every entry point is
 * AILCALL (__stdcall) and decorated _name@N, N being the argument size in bytes, so
 * declaring one with the wrong argument count fails at link time (LNK2019)
 * instead of unbalancing the stack at run time.  The import library is
 * generated from mss32.def in this directory.
 *
 * Volumes, pans, distances and 3D coordinates are F32 by value.  Pass real
 * floats: an int argument converts by value, and the compiler cannot warn.
 *
 * Handles are declared S32 rather than opaque pointers; they are 4-byte
 * tokens either way, and the client keeps them in int globals.
 */
#ifndef __MSS32_H__
#define __MSS32_H__

/* the API's linkage and calling conventions, as mss.h names them */
#define DXDEC       __declspec( dllimport )
#define AILCALL     __stdcall
#define AILCALLBACK __stdcall

/* Pull in the import library.  The projects' library lists are shared with
 * every other area, so the dependency is declared here instead: the directive
 * rides in miles' object files, and the linker resolves the bare name against
 * the library search path -- src/miles (this file's own directory), added by
 * build.py's link step and premake5.lua's libdirs. */
#pragma comment(lib, "mss32.lib")

typedef signed int      S32;
typedef unsigned int    U32;
typedef float           F32;

typedef S32 HDIGDRIVER;      /* digital driver, 0 when not open  */
typedef S32 HSAMPLE;         /* 2D sample handle                 */
typedef S32 H3DSAMPLE;       /* 3D sample handle                 */
typedef S32 HSTREAM;         /* streaming sample handle          */
typedef S32 HPROVIDER;       /* 3D provider                      */

/* AIL_sample_status / AIL_3D_sample_status / AIL_stream_status.
 * The callers compare against the literal 2, which is DONE --
 * "this channel is free". */
#define SMP_FREE        1
#define SMP_DONE        2
#define SMP_PLAYING     4
#define SMP_STOPPED     8
#define SMP_PLAYINGBUT  16

/* AIL_set_file_callbacks.  The callbacks are AILCALLBACK (__stdcall) too. */
typedef U32  (AILCALLBACK *AIL_FILE_OPEN_CB )( const char *filename, U32 *file_handle );
typedef void (AILCALLBACK *AIL_FILE_CLOSE_CB)( U32 file_handle );
typedef S32  (AILCALLBACK *AIL_FILE_SEEK_CB )( U32 file_handle, S32 offset, U32 type );
typedef U32  (AILCALLBACK *AIL_FILE_READ_CB )( U32 file_handle, void *buffer, U32 bytes );

#define AIL_FILE_SEEK_BEGIN     0
#define AIL_FILE_SEEK_CURRENT   1
#define AIL_FILE_SEEK_END       2

/* AILSOUNDINFO, the 36-byte record AIL_WAV_info fills in and that
 * AIL_size_processed_digital_audio / AIL_process_digital_audio consume.
 * The AIL entry points below take void * so callers may pass their own
 * scratch record. */
typedef struct _AILSOUNDINFO {
    S32          format;
    const void  *data_ptr;
    U32          data_len;
    U32          rate;
    S32          bits;
    S32          channels;
    U32          samples;
    U32          block_size;
    const void  *initial_ptr;
} AILSOUNDINFO;

/* ADPCMDATA / AILMIXINFO, the 120-byte Miles mixer source record that
 * AIL_size_processed_digital_audio / AIL_process_digital_audio take (an
 * AILSOUNDINFO followed by the ADPCM decode state). */
typedef struct {
    U32             blocksize;
    U32             extrasamples;
    U32             blockleft;
    U32             step;
    U32             savesrc;
    U32             sample;
    U32             destend;
    U32             srcend;
    U32             samplesL;
    U32             samplesR;
    unsigned short  moresamples[16];
} ADPCMDATA;

typedef struct {
    AILSOUNDINFO    Info;
    ADPCMDATA       mss_adpcm;
    U32             src_fract;
    S32             left_val;
    S32             right_val;
} AILMIXINFO;


/* ---- startup, shutdown, preferences ---- */
DXDEC S32           AILCALL AIL_startup( void );
DXDEC void          AILCALL AIL_shutdown( void );
/* RAD's mss32.lib also carries a small static object: MSS_auto_cleanup()
 * registers AIL_shutdown with atexit, and the SDK header routes AIL_startup()
 * through it.  Our import library is rebuilt from mss32.def, so snd_miles.c
 * defines it. */
int MSS_auto_cleanup( void );
DXDEC const char *  AILCALL AIL_last_error( void );
#define AIL_startup()   ( MSS_auto_cleanup(), AIL_startup() )
DXDEC S32           AILCALL AIL_set_preference( U32 number, S32 value );
DXDEC void          AILCALL AIL_set_redist_directory( const char *dir );
DXDEC void          AILCALL AIL_set_file_callbacks( AIL_FILE_OPEN_CB opencb, AIL_FILE_CLOSE_CB closecb, AIL_FILE_SEEK_CB seekcb, AIL_FILE_READ_CB readcb );
DXDEC HDIGDRIVER    AILCALL AIL_open_digital_driver( U32 frequency, S32 bits, S32 channels, U32 flags );
DXDEC void          AILCALL AIL_set_DirectSound_HWND( HDIGDRIVER dig, void *hwnd );
/* S32, not F32.  Published Miles headers declare AIL_digital_CPU_percent
 * as returning F32, but it returns in EAX and leaves the FPU alone.  The
 * decoration is @4 either way, so the link cannot catch a mistake here. */
DXDEC S32           AILCALL AIL_digital_CPU_percent( HDIGDRIVER dig );

/* ---- 2D samples ---- */
DXDEC HSAMPLE       AILCALL AIL_allocate_sample_handle( HDIGDRIVER dig );
DXDEC void          AILCALL AIL_release_sample_handle( HSAMPLE S );
DXDEC void          AILCALL AIL_init_sample( HSAMPLE S );
DXDEC void          AILCALL AIL_set_sample_type( HSAMPLE S, S32 format, U32 flags );
DXDEC void          AILCALL AIL_set_sample_address( HSAMPLE S, const void *start, U32 len );
DXDEC void          AILCALL AIL_set_sample_adpcm_block_size( HSAMPLE S, U32 blocksize );
DXDEC void          AILCALL AIL_set_sample_playback_rate( HSAMPLE S, S32 playback_rate );
DXDEC S32           AILCALL AIL_sample_playback_rate( HSAMPLE S );
DXDEC void          AILCALL AIL_set_sample_volume_pan( HSAMPLE S, F32 volume, F32 pan );
DXDEC void          AILCALL AIL_sample_volume_pan( HSAMPLE S, F32 *volume, F32 *pan );
DXDEC void          AILCALL AIL_set_sample_loop_count( HSAMPLE S, S32 loops );
DXDEC void          AILCALL AIL_set_sample_reverb_levels( HSAMPLE S, F32 dry_level, F32 wet_level );
DXDEC void          AILCALL AIL_set_sample_ms_position( HSAMPLE S, S32 milliseconds );
DXDEC void          AILCALL AIL_sample_ms_position( HSAMPLE S, S32 *total_ms, S32 *current_ms );
DXDEC U32           AILCALL AIL_sample_position( HSAMPLE S );
DXDEC void          AILCALL AIL_start_sample( HSAMPLE S );
DXDEC void          AILCALL AIL_stop_sample( HSAMPLE S );
DXDEC void          AILCALL AIL_resume_sample( HSAMPLE S );
DXDEC void          AILCALL AIL_end_sample( HSAMPLE S );
DXDEC S32           AILCALL AIL_sample_status( HSAMPLE S );
DXDEC S32           AILCALL AIL_sample_buffer_ready( HSAMPLE S );
DXDEC void          AILCALL AIL_load_sample_buffer( HSAMPLE S, U32 buff_num, const void *buffer, U32 len );
DXDEC S32           AILCALL AIL_minimum_sample_buffer_size( HDIGDRIVER dig, S32 playback_rate, S32 format );

/* ---- format conversion ---- */
DXDEC S32           AILCALL AIL_WAV_info( const void *data, void *info );
DXDEC S32           AILCALL AIL_size_processed_digital_audio( U32 dest_rate, S32 dest_format, S32 num_srcs, void *src );
DXDEC S32           AILCALL AIL_process_digital_audio( void *dest_buffer, S32 dest_buffer_size, U32 dest_rate, S32 dest_format, S32 num_srcs, void *src );

/* ---- 3D providers and room effects ---- */
DXDEC S32           AILCALL AIL_enumerate_3D_providers( S32 *next, HPROVIDER *dest, char **name );
DXDEC S32           AILCALL AIL_open_3D_provider( HPROVIDER lib );
DXDEC void          AILCALL AIL_close_3D_provider( HPROVIDER lib );
DXDEC S32           AILCALL AIL_3D_provider_attribute( HPROVIDER lib, const char *name, void *val );
DXDEC void          AILCALL AIL_set_3D_distance_factor( HPROVIDER lib, F32 factor );
DXDEC void          AILCALL AIL_set_3D_room_type( HPROVIDER lib, S32 room_type );
DXDEC void          AILCALL AIL_set_digital_master_room_type( HDIGDRIVER dig, S32 room_type );
#ifndef SINGLEPLAYER
DXDEC void          AILCALL AIL_set_3D_provider_preference( HPROVIDER lib, const char *name, const void *val );
DXDEC void          AILCALL AIL_set_3D_sample_preference( H3DSAMPLE S, const char *name, const void *val );
#endif

/* ---- 3D samples ---- */
DXDEC H3DSAMPLE     AILCALL AIL_allocate_3D_sample_handle( HPROVIDER lib );
DXDEC S32           AILCALL AIL_set_3D_sample_info( H3DSAMPLE S, const void *info );
DXDEC void          AILCALL AIL_set_3D_position( H3DSAMPLE S, F32 X, F32 Y, F32 Z );
DXDEC void          AILCALL AIL_3D_position( H3DSAMPLE S, F32 *X, F32 *Y, F32 *Z );
DXDEC void          AILCALL AIL_set_3D_sample_volume( H3DSAMPLE S, F32 volume );
DXDEC F32           AILCALL AIL_3D_sample_volume( H3DSAMPLE S );
DXDEC void          AILCALL AIL_set_3D_sample_distances( H3DSAMPLE S, F32 max_dist, F32 min_dist );
DXDEC void          AILCALL AIL_set_3D_sample_effects_level( H3DSAMPLE S, F32 level );
DXDEC void          AILCALL AIL_set_3D_sample_playback_rate( H3DSAMPLE S, S32 playback_rate );
DXDEC S32           AILCALL AIL_3D_sample_playback_rate( H3DSAMPLE S );
DXDEC void          AILCALL AIL_set_3D_sample_loop_count( H3DSAMPLE S, U32 loops );
DXDEC void          AILCALL AIL_set_3D_sample_offset( H3DSAMPLE S, U32 offset );
DXDEC U32           AILCALL AIL_3D_sample_offset( H3DSAMPLE S );
DXDEC U32           AILCALL AIL_3D_sample_length( H3DSAMPLE S );
DXDEC S32           AILCALL AIL_3D_sample_status( H3DSAMPLE S );
DXDEC void          AILCALL AIL_start_3D_sample( H3DSAMPLE S );
DXDEC void          AILCALL AIL_stop_3D_sample( H3DSAMPLE S );
DXDEC void          AILCALL AIL_resume_3D_sample( H3DSAMPLE S );
DXDEC void          AILCALL AIL_end_3D_sample( H3DSAMPLE S );

/* ---- streams ---- */
DXDEC HSTREAM       AILCALL AIL_open_stream( HDIGDRIVER dig, const char *filename, S32 stream_mem );
DXDEC void          AILCALL AIL_close_stream( HSTREAM S );
DXDEC void          AILCALL AIL_start_stream( HSTREAM S );
DXDEC void          AILCALL AIL_pause_stream( HSTREAM S, S32 onoff );
DXDEC S32           AILCALL AIL_stream_status( HSTREAM S );
DXDEC void          AILCALL AIL_set_stream_playback_rate( HSTREAM S, S32 playback_rate );
DXDEC S32           AILCALL AIL_stream_playback_rate( HSTREAM S );
DXDEC void          AILCALL AIL_set_stream_volume_pan( HSTREAM S, F32 volume, F32 pan );
DXDEC void          AILCALL AIL_stream_volume_pan( HSTREAM S, F32 *volume, F32 *pan );
DXDEC void          AILCALL AIL_set_stream_loop_count( HSTREAM S, S32 count );
DXDEC void          AILCALL AIL_set_stream_ms_position( HSTREAM S, S32 milliseconds );
DXDEC void          AILCALL AIL_stream_ms_position( HSTREAM S, S32 *total_ms, S32 *current_ms );
DXDEC void          AILCALL AIL_set_stream_reverb_levels( HSTREAM S, F32 dry_level, F32 wet_level );

#endif /* __MSS32_H__ */
