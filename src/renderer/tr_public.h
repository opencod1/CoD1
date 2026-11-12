/*
 * tr_public.h -- the renderer's import and export tables.
 *
 * CL_InitRef fills in the import table and passes it to GetRefAPI, which copies
 * it to ri; the renderer and the GLimp code call ri.Printf(...),
 * ri.Cvar_Get(...), etc. through it.
 */
#ifndef TR_PUBLIC_H
#define TR_PUBLIC_H

#include "../cgame/tr_types.h"

struct cvar_s;
struct cplane_t;
struct renderer_static_model_s;

/* ri.Printf levels */
#define PRINT_ALL        0
#define PRINT_DEVELOPER  1 /* only print when "developer 1" */
#define PRINT_WARNING    2
#define PRINT_ERROR      3

typedef struct {
	/* print message on the local console */
	void ( *Printf )( int printLevel, const char *fmt, ... );

	/* abort the game */
	int ( *Error )( int errorLevel, const char *fmt, ... );

	/* milliseconds should only be used for profiling, never
	 * for anything game related.  Get time from the refdef */
	int ( *Milliseconds )( void );

	/* stack based memory allocation for per-level things that
	 * won't be freed */
	void *( *Hunk_Alloc )( int size );
	void *( *Hunk_AllocateTempMemory )( int size );

	/* dynamic memory allocator for things that need to be freed */
	void *( *Malloc )( int size );
	void ( *Free )( void *buf );
	int ( *Hunk_FreeTempMemory )( void *block );

	struct cvar_s *( *Cvar_Get )( const char *name, const char *value, int flags );
	struct cvar_s *( *Cvar_FindVar )( const char *name );
	void ( *Cvar_Set )( const char *name, const char *value );

	void ( *Cmd_AddCommand )( const char *name, void ( *cmd )( void ) );
	void ( *Cmd_RemoveCommand )( const char *name );
	int ( *Cmd_Argc )( void );
	char *( *Cmd_Argv )( int i );
	void ( *Cmd_ExecuteText )( int exec_when, const char *text );

	int ( *SaveCvarsToBuffer )( const char **cvarNames, int cvarCount, char *buffer, int bufferSize );
	int ( *LoadCvarsFromBuffer )( const char **cvarNames, int cvarCount, char *text, const char *filename );

	/* a -1 return means the file does not exist
	 * NULL can be passed for buf to just determine existance */
	int ( *FS_FileIsInPAK )( const char *name, int *pCheckSum );
	int ( *FS_ReadFile )( const char *name, void **buf );
	int ( *FS_FreeFile )( void *buf );
	char **( *FS_ListFiles )( const char *name, const char *extension, int *numfilesfound );
	void ( *FS_FreeFileList )( char **filelist );
	void ( *FS_WriteFile )( const char *qpath, const void *buffer, int size );
	int ( *FS_FileExists )( const char *file );
	int ( *FS_FOpenFileByMode )( const char *qpath, int *f, int mode );
	void ( *FS_FCloseFile )( int f );
	int ( *FS_Read )( void *buffer, int len, int f );
	int ( *FS_Write )( const void *buffer, int len, int f );

	void ( *CM_SaveLump )( int lump, const void *data, int length, unsigned int *checksum );
	struct cplane_t *( *CM_GetPlaneNum )( int num );

	/* cinematic stuff */
	void ( *CIN_UploadCinematic )( int handle );
	int ( *CIN_PlayCinematic )( const char *arg0, int xpos, int ypos, int width, int height, int bits );
	int ( *CIN_RunCinematic )( int handle );

	void *( *CG_GetGameModel )( short handle );
	void ( *CG_DObjCalcPose )( struct centity_s *cent, struct DObj_s *dobj, int *partBits );
	void ( *SCR_AdjustFrom640 )( float *x, float *y, float *w, float *h );
	fontInfo_t *( *GetFontInfo )( int font, float scale );
} refimport_t;

extern refimport_t ri;

/* The renderer's export table.  GetRefAPI fills in its own copy and returns it;
 * CL_InitRef copies it into the client's re. */
typedef struct {
	/* called before the library is unloaded
	 * if the system is just reconfiguring, pass destroyWindow = qfalse,
	 * which will keep the screen from flashing to the desktop, but
	 * still release all memory and shader handles */
	void ( *Shutdown )( int destroyWindow );

	/* All data that will be used in a level should be
	 * registered before rendering any frames to prevent disk hits,
	 * but they can still be registered at a later time
	 * if necessary.
	 *
	 * BeginRegistration makes any existing media pointers invalid
	 * and returns the current gl configuration, including screen width
	 * and height, which can be used by the client to intelligently
	 * size display elements */
	void ( *BeginRegistration )( glconfig_t *glconfigOut );
	struct XModel_s *( *GetXModelByHandle )( int handle );
	qhandle_t ( *RegisterModel )( const char *name, int imageTrack );
	qhandle_t ( *RegisterShader )( const char *name, int imageTrack );
	qhandle_t ( *RegisterShaderNoMip )( const char *name, int imageTrack );
	int ( *LoadWorldMap )( const char *name, unsigned int *checksum );
	void ( *FinishLoadingModels )( void );
	int ( *SetIgnorePrecacheErrors )( int ignore );
	int ( *GetIgnorePrecacheErrors )( void );
	int ( *GetShaderFromModel )( int modelIndex, int surfaceNum );
	int ( *GetImageMemory )( void );
	char *( *GetShaderName )( qhandle_t hShader );
	float ( *GetFarPlaneDist )( void );

	/* EndRegistration will draw a tiny polygon with each texture, forcing
	 * them to be loaded into card memory */
	void ( *EndRegistration )( void );

	/* a scene is built up by calls to R_ClearScene and the various R_Add functions.
	 * Nothing is drawn until R_RenderScene is called. */
	void ( *ClearScene )( void );
	void ( *AddRefEntityToScene )( const refEntity_t *re, struct renderer_static_model_s *staticModelLighting );
	void ( *AddPolyToScene )( qhandle_t hShader, int numVerts, const polyVert_t *verts );
	void ( *AddPolysToScene )( qhandle_t hShader, int numVerts, const polyVert_t *verts, int numPolys );
	void ( *AddLightToScene )( const float *org, float intensity, float r, float g, float b );
	void ( *SetFarPlaneDist )( float dist );
	void ( *AddCoronaToScene )( const float *org, float r, float g, float b, float scale, int id, int visible );
	void ( *SetFog )( int fogvar, int var1, int var2, float r, float g, float b, float density );
	int ( *SaveFogState )( unsigned int *dst, unsigned int size );
	int ( *RestoreFogState )( unsigned int *src, unsigned int size );
	void ( *RenderScene )( const refdef_t *fd );
	void ( *ClearFlares )( void );

	void ( *SetColor )( const float *rgba );    /* NULL = 1,1,1,1 */
	void ( *StretchPic )( float x, float y, float w, float h,
	                    float s1, float t1, float s2, float t2, qhandle_t hShader );   /* 0 = white */
	void ( *StretchPicGradient )( float x, float y, float w, float h, float s1, float t1, float s2, float t2,
	                            qhandle_t hShader, const float *gradientColor, int gradientType );
	void ( *StretchPicRotate )( float x, float y, float w, float h, float s1, float t1, float s2, float t2,
	                          float angle, qhandle_t hShader );
	void ( *DrawQuadPic )( const float (*positions)[2], const float (*texCoords)[2], qhandle_t hShader );

	/* Draw images for cinematic rendering, pass as 32 bit rgba */
	void ( *StretchRaw )( int x, int y, int w, int h, int cols, int rows, const unsigned char *data, int client, int dirty );
	void ( *UploadCinematic )( int w, int h, int cols, int rows, const unsigned char *data, int client, int dirty );

	void ( *BeginFrame )( int stereoFrame );

	/* if the pointers are not NULL, timing info will be returned */
	void ( *EndFrame )( int *frontEndMsec, int *backEndMsec );

	void ( *SaveScreen )( void );
	void ( *BlendSavedScreen )( int duration );
	int ( *MarkFragments )( int numPoints, const vec3_t *points, const vec3_t projectionOrigin, const vec3_t projectionAxis[3],
	                float projectionRadius, int maxPoints, polyVert_t *pointBuffer, int maxFragments, markFragment_t *fragmentBuffer, qhandle_t hShader );
	void ( *ModelBounds )( qhandle_t model, float *mins, float *maxs );
	void ( *TrackStatistics )( trStatistics_t *statistics );
	int ( *PickShader )( float *start, float *dir, char *shaderName, char *surfaceNames, char *contentsNames, unsigned int size );
	void ( *RegisterFont )( const char *fontName, int pointSize, fontInfo_t *font, int imageTrack );
	int ( *GetEntityToken )( char *buffer, int bufferSize );
	void ( *ResetImageAllocations )( void );
	void ( *FreeImageAllocations )( void );
	void ( *CubemapShot )( const char *fileName, int size, int face, float n1, float n2 );
	void ( *CubemapWaterShot )( const char *fileName, int size, int face, const float *colorLow, const float *colorHigh );
	void ( *LocateDebugStrings )( trDebugString_t *strings, int count );
	void ( *LocateDebugLines )( trDebugLine_t *lines, int count );
	void ( *AddPlume )( const float *origin, int labelValue, const float *color, int duration );
#ifdef SINGLEPLAYER
	void ( *StartDXFFile )( const char *mapname );
	void ( *FinishDXFFile )( void );
#endif
	int ( *Text_Width )( const char *text, int font, float scale, float fixedWidth, int maxChars );
	int ( *Text_Height )( int font, float scale );
	void ( *Text_Paint )( float x, float y, int font, float scale, const float *color, const char *text, float charWidth, int limit, int style );
	int ( *Text_ConsoleWidth )( const void *text, int font, float scale, float fixedWidth, int count );
	int ( *Text_ConsolePaint )( float x, float y, int font, float scale, const float *color, const void *text, float charWidth, int limit, int style );
	void ( *Text_PaintWithCursor )( float x, float y, int font, float scale, const float *color, const char *text,
	                              int cursorPos, char cursor, float charWidth, int limit, int style );
} refexport_t;

#endif /* TR_PUBLIC_H */
