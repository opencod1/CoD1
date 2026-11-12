#ifndef __UI_LOCAL_H__
#define __UI_LOCAL_H__

#include "../universal/q_shared.h"
#include "ui_public.h"
#include "ui_shared.h"

#define BIGCHAR_WIDTH           16
#define BIGCHAR_HEIGHT          16

// parameters to the main Cbuf_ExecuteText
#define EXEC_NOW                0       // don't return until completed
#define EXEC_INSERT             1       // insert at current position, but don't run yet
#define EXEC_APPEND             2       // add to end of the command buffer (normal case)

#define S_COLOR_RED             "^1"
#define S_COLOR_YELLOW          "^3"

extern const vec4_t colorBlack;
extern const vec4_t colorWhite;

// new ui stuff
#define MAX_HEADS               64
#define MAX_ALIASES             64
#define MAX_GAMETYPES           16
#define MAX_MAPS                128
#define MAX_MODS                64
#define MAX_DEMOS               256
#define MAX_MOVIES              256
#define MAX_SAVEGAMES           512
#define MAX_PLAYERMODELS        256
#define MAX_SPAWNPOINTS         128
#define MAX_SPAWNDESC           128
#define UI_MAX_CLIENTS          4       // client slots in single player

typedef struct {
	const char  *name;
	const char  *imageName;
	qhandle_t   headImage;
	qboolean    female;
} characterInfo;

typedef struct {
	const char  *name;
	const char  *ai;
	const char  *action;
} aliasInfo;

typedef struct {
	const char  *mapName;
	const char  *mapLoadName;
	const char  *imageName;
	const char  *opponentName;
	int         teamMembers;
	int         typeBits;       // -1 when no gametype is given
	int         cinematic;
	int         timeToBeat[MAX_GAMETYPES];
	qhandle_t   levelShot;
	qboolean    active;
} mapInfo;

typedef struct {
	const char  *modName;
	const char  *modDescr;
} modInfo_t;

typedef struct {
	const char  *savegameFile;      // save/<savegameFile>.svg
	const char  *savegameName;
	const char  *imageName;         // the savegame's screenshot
	const char  *mapName;
	const char  *savegameInfoText;
	qhandle_t   sshotImage;         // -1 until registered
	const char  *time;
	const char  *date;
	qtime_t     tm;
	qboolean    valid;              // the file parsed; only valid savegames are loaded
} savegameInfo;

typedef struct {
	displayContextDef_t uiDC;

	int         newHighScoreTime;
	int         newBestTime;
	int         showPostGameTime;
	qboolean    newHighScore;
	qboolean    demoAvailable;
	qboolean    soundHighScore;

	int         characterCount;
	int         botIndex;
	characterInfo characterList[MAX_HEADS];

	int         aliasCount;
	aliasInfo   aliasList[MAX_ALIASES];

	int         redBlue;
	int         playerCount;
	int         myTeamCount;
	int         teamIndex;
	int         playerRefresh;
	int         playerIndex;
	int         playerNumber;
	qboolean    teamLeader;
	char        playerNames[UI_MAX_CLIENTS][MAX_NAME_LENGTH];
	char        teamNames[UI_MAX_CLIENTS][MAX_NAME_LENGTH];
	int         teamClientNums[UI_MAX_CLIENTS];

	int         mapCount;
	mapInfo     mapList[MAX_MAPS];

	int         skillIndex;

	modInfo_t   modList[MAX_MODS];
	int         modCount;
	int         modIndex;

	const char  *demoList[MAX_DEMOS];
	int         demoCount;
	int         demoIndex;

	const char  *movieList[MAX_MOVIES];
	int         movieCount;
	int         movieIndex;
	int         previewMovie;

	savegameInfo savegameList[MAX_SAVEGAMES];
	int         savegameCount;
	int         savegameSortKey;
	int         savegameSortDir;
	int         savegameStatus[256];    // the display order

	int         currentCrosshair;
	int         startPostGameTime;
	sfxHandle_t newHighScoreSound;

	int         q3HeadCount;
	char        q3HeadNames[MAX_PLAYERMODELS][64];
	qhandle_t   q3HeadIcons[MAX_PLAYERMODELS];
	int         q3SelectedHead;

	int         effectsColor;

	char        spawnPoints[MAX_SPAWNPOINTS][MAX_SPAWNDESC];
	int         spawnCount;
} uiInfo_t;

extern uiInfo_t uiInfo;

extern vmCvar_t ui_spSkill;
extern vmCvar_t ui_brass;
extern vmCvar_t ui_marks;
extern vmCvar_t ui_smallFont;
extern vmCvar_t ui_bigFont;
extern vmCvar_t ui_extraBigFont;
extern vmCvar_t ui_selectedPlayer;
extern vmCvar_t ui_menuFiles;
extern vmCvar_t ui_currentMap;
extern vmCvar_t ui_currentNetMap;
extern vmCvar_t ui_initialized;
extern vmCvar_t ui_debug;
extern vmCvar_t ui_cmd;
extern vmCvar_t ui_prevTeam;
extern vmCvar_t ui_prevClass;
extern vmCvar_t ui_prevWeapon;
extern vmCvar_t ui_newScriptMenu;
extern vmCvar_t ui_newScriptMenuIndex;
extern vmCvar_t ui_scriptMenu;
extern vmCvar_t ui_scriptMenuIndex;
extern vmCvar_t ui_scriptMenuAllowResponse;
extern vmCvar_t ui_waitingScriptMenu;
extern vmCvar_t ui_waitingScriptMenuIndex;
extern vmCvar_t ui_waitingScriptMenuNoMouse;
extern vmCvar_t ui_hudAlpha;
extern vmCvar_t ui_savegameName;
extern vmCvar_t ui_campaign;
extern vmCvar_t ui_languagewarnings;
extern vmCvar_t ui_languagewarningsaserrors;
extern vmCvar_t ui_new;

//
// q_shared.c / q_parse.c
//
void        Com_DPrintf( const char *fmt, ... );
int QDECL   Com_sprintf( char *dest, int size, const char *fmt, ... );
char       *Q_CleanStr( char *string );
char       *Info_ValueForKey( const char *s, const char *key );
void        Info_SetValueForKey( char *s, const char *key, const char *value );
void        Com_BeginParseSession( const char *name );
void        Com_EndParseSession( void );
char       *Com_Parse( char **data_p );

float       Com_Clamp( float min, float max, float value );
char       *Com_SkipPath( char *pathname );
void        Com_StripFilename( char *in, char *out );
char       *Q_strupr( char *s1 );
extern const vec4_t colorRed;
extern const vec4_t colorYellow;
extern const vec4_t colorLtGrey;

//
// ui_main.c
//
int         vmMain( int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7, int arg8, int arg9, int arg10, int arg11 );
void        AssetCache( void );
void        _UI_DrawSides( float x, float y, float w, float h, float size );
void        _UI_DrawTopBottom( float x, float y, float w, float h, float size );
void        _UI_DrawRect( float x, float y, float width, float height, float size, const float *color );
fontInfo_t *UI_GetFontInfo( int font, float scale );
void        UI_ShowPostGame( qboolean newHigh );
void        UI_DrawCenteredPic( qhandle_t image, int w, int h );
void        _UI_Refresh( int realtime );
void        _UI_Shutdown( void );
char       *GetMenuBuffer( const char *filename );
qboolean    Asset_Parse( int handle, int imageTrack );
void        Font_Report( void );
void        UI_Report( void );
qboolean    UI_ParseMenu( const char *menuFile, int imageTrack );
qboolean    Load_ScriptMenu( const char *menuname, int imageTrack );
qboolean    Load_Menu( int handle, int imageTrack );
void        UI_LoadMenus( const char *menuFile, qboolean reset, int imageTrack );
void        UI_Load( void );
int         UI_SavegameIndexFromName( const char *name );
int         UI_SavegameIndexFromName2( const char *name );
void        UI_FilledBar( float x, float y, float w, float h, float *startColor, float *endColor, const float *bgColor, float frac, int flags );
void        UI_SavegameSort( int column, qboolean force );
void        UI_VerifyLanguage( void );
void        _UI_Init( void );
void        _UI_KeyEvent( int key, qboolean down );
void        _UI_MouseEvent( int dx, int dy );
uiMenuCommand_t _UI_GetActiveMenu( void );
qboolean    _UI_SetActiveMenu( uiMenuCommand_t menu );
qboolean    _UI_IsFullscreen( void );
void        Text_PaintCenter( float x, float y, int font, float scale, const vec4_t color, const char *text, float adjust );
void        UI_DrawConnectScreen( void );
void        UI_RegisterCvars( void );
void        UI_UpdateCvars( void );
const char *UI_ConfigString( int index );
const char *UI_SafeTranslateString( const char *reference );
int         UI_FloorToInt( float f );
void        UI_RunROQDoneScript( void );

//
// ui_atoms.c
//
void QDECL  Com_Error( int level, const char *error, ... );
void QDECL  Com_Printf( const char *msg, ... );
float       UI_ClampCvar( float min, float max, float value );
void        UI_StartDemoLoop( void );
char       *UI_Argv( int arg );
char       *UI_Cvar_VariableString( const char *var_name );
qboolean    UI_ConsoleCommand( int realTime );
void        UI_Shutdown( void );
void        UI_AdjustFrom640( float *x, float *y, float *w, float *h );
void        UI_DrawNamedPic( float x, float y, float width, float height, const char *picname, int imageTrack );
void        UI_DrawHandlePic( float x, float y, float w, float h, qhandle_t hShader );
void        UI_FillRect( float x, float y, float width, float height, const float *color );
void        UI_DrawSides( float x, float y, float w, float h );
void        UI_DrawTopBottom( float x, float y, float w, float h );
void        UI_DrawRect( float x, float y, float width, float height, const float *color );
void        UI_SetColor( const float *rgba );
void        UI_UpdateScreen( void );
void        UI_DrawTextBox( int x, int y, int width, int lines );
qboolean    UI_CursorInRect( int x, int y, int width, int height );

//
// ui_syscalls.c
//
void        dllEntry( int ( QDECL *syscallptr )( int arg, ... ) );
int         PASSFLOAT( float x );

void        trap_Print( const char *string );
void        trap_Error( const char *string );
const char  *trap_GetLanguagename( int language );
int         trap_VerifyLanguageSelection( int language );
int         trap_Milliseconds( void );
void        trap_Cvar_Register( vmCvar_t *cvar, const char *var_name, const char *value, int flags );
void        trap_Cvar_Update( vmCvar_t *cvar );
void        trap_Cvar_Set( const char *var_name, const char *value );
float       trap_Cvar_VariableValue( const char *var_name );
void        trap_Cvar_VariableStringBuffer( const char *var_name, char *buffer, int bufsize );
void        trap_Cvar_SetValue( const char *var_name, float value );
void        trap_Cvar_Reset( const char *name );
void        trap_Cvar_Create( const char *var_name, const char *var_value, int flags );
void        trap_Cvar_InfoStringBuffer( int bit, char *buffer, int bufsize );
int         trap_Argc( void );
void        trap_Argv( int n, char *buffer, int bufferLength );
void        trap_Cmd_ExecuteText( int exec_when, const char *text );
int         trap_FS_FOpenFile( const char *qpath, fileHandle_t *f, fsMode_t mode );
void        trap_FS_Read( void *buffer, int len, fileHandle_t f );
void        trap_FS_Seek( fileHandle_t f, int offset, int origin );
void        trap_FS_Write( const void *buffer, int len, fileHandle_t f );
void        trap_FS_FCloseFile( fileHandle_t f );
int         trap_FS_GetFileList( const char *path, const char *extension, char *listbuf, int bufsize );
int         trap_FS_Delete( const char *filename );
void        trap_FS_CopyFile( const char *from, const char *to );
qhandle_t   trap_R_RegisterModel( const char *name, int imageTrack );
void        trap_R_RegisterFont( const char *fontName, int pointSize, fontInfo_t *font, int imageTrack );
int         trap_R_Text_Width( const char *text, int font, float scale, int limit );
int         trap_R_Text_Height( int font, float scale );
void        trap_R_Text_Paint( float x, float y, int font, float scale, const vec4_t color, const char *text, float adjust, int limit, int style );
void        trap_R_Text_PaintWithCursor( float x, float y, int font, float scale, const vec4_t color, const char *text, int cursorPos, char cursor, int limit, int style );
const char  *trap_SE_TranslateReference( const char *reference );
const char  *trap_SE_LocalizeMessage( const char *msg, const char *reference );
qhandle_t   trap_R_RegisterShaderNoMip( const char *name, int imageTrack );
void        trap_R_ClearScene( void );
void        trap_R_AddRefEntityToScene( const refEntity_t *re );
void        trap_R_AddPolyToScene( qhandle_t hShader, int numVerts, const polyVert_t *verts );
void        trap_R_AddLightToScene( const vec3_t org, float intensity, float r, float g, float b );
void        trap_R_AddCoronaToScene( const vec3_t org, float r, float g, float b, float scale, int id, qboolean visible );
void        trap_R_RenderScene( const refdef_t *fd );
void        trap_R_SetColor( const float *rgba );
void        trap_R_DrawStretchPic( float x, float y, float w, float h, float s1, float t1, float s2, float t2, qhandle_t hShader );
void        trap_R_ModelBounds( qhandle_t model, vec3_t mins, vec3_t maxs );
void        trap_UpdateScreen( void );
sfxHandle_t trap_Com_SoundAliasString( const char *sample );
void        trap_MSS_PlayLocalSoundAlias( const char *aliasName );
void        trap_MSS_FadeAllSounds( float volume, int fadeTime );
void        trap_Key_KeynumToStringBuf( int keynum, char *buf, int buflen );
void        trap_Key_GetBindingBuf( int keynum, char *buf, int buflen );
void        trap_Key_SetBinding( int keynum, const char *binding );
qboolean    trap_Key_IsDown( int keynum );
qboolean    trap_Key_GetOverstrikeMode( void );
void        trap_Key_SetOverstrikeMode( qboolean state );
void        trap_Key_ClearStates( void );
int         trap_Key_GetCatcher( void );
void        trap_Key_SetCatcher( int catcher );
void        trap_GetClipboardData( char *buf, int bufsize );
void        trap_GetGlconfig( glconfig_t *glconfig );
int         trap_GetConfigString( int index, char *buff, int buffsize );
int         trap_MemoryRemaining( void );
int         trap_RealTime( qtime_t *qtime );
int         trap_CIN_PlayCinematic( const char *arg0, int xpos, int ypos, int width, int height, int bits );
e_status    trap_CIN_StopCinematic( int handle );
void        trap_CIN_DrawCinematic( int handle );
e_status    trap_CIN_RunCinematic( int handle );
void        trap_CIN_SetExtents( int handle, int x, int y, int w, int h );
void        *trap_Z_MallocInternal( int size );
void        trap_Z_FreeInternal( void *ptr );
int         trap_hunkUsed( void );
void        trap_GetRestartSaveGame( char *filename );

#endif  /* __UI_LOCAL_H__ */
