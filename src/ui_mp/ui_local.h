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

#define MAX_ARENAS              64
#define MAX_ARENAS_TEXT         8192

// new ui stuff
#define MAX_HEADS               64
#define MAX_ALIASES             64
#define MAX_TEAMS               64
#define MAX_GAMETYPES           32
#define MAX_MAPS                128
#define TEAM_MEMBERS            5
#define MAX_PINGREQUESTS        16
#define MAX_ADDRESSLENGTH       64
#define MAX_DISPLAY_SERVERS     20000
#define MAX_SERVERSTATUS_LINES  128
#define MAX_SERVERSTATUS_TEXT   1024
#define MAX_SERVERSTATUSREQUESTS 16
#define MAX_FOUNDPLAYER_SERVERS 16
#define MAX_MODS                64
#define MAX_DEMOS               256
#define MAX_MOVIES              256

// server "hw" info values
enum {
	SERVER_HARDWARE_UNKNOWN,
	SERVER_HARDWARE_LINUX_DEDICATED,
	SERVER_HARDWARE_WIN_DEDICATED,
	SERVER_HARDWARE_MAC_DEDICATED,
	SERVER_HARDWARE_WIN_LISTEN,
	SERVER_HARDWARE_MAC_LISTEN,
	SERVER_HARDWARE_COUNT
};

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
	const char  *teamName;
	const char  *imageName;
	const char  *teamMembers[TEAM_MEMBERS];
	qhandle_t   teamIcon;
	qhandle_t   teamIcon_Metal;
	qhandle_t   teamIcon_Name;
	int         cinematic;
} teamInfo;

typedef struct {
	const char  *gameType;
	const char  *gtEnum;        // display name
} gameTypeInfo;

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
	const char *description;
	const char *basedir;
} serverFilter_t;

typedef struct {
	char    adrstr[MAX_ADDRESSLENGTH];
	int     start;
} pinglist_t;

typedef struct serverStatus_s {
	pinglist_t  pingList[MAX_PINGREQUESTS];
	int         numqueriedservers;
	int         currentping;
	int         nextpingtime;
	int         maxservers;
	int         refreshtime;
	int         numServers;
	int         sortKey;
	int         sortDir;
	int         lastCount;
	qboolean    refreshActive;
	int         currentServer;
	int         displayServers[MAX_DISPLAY_SERVERS];
	int         numDisplayServers;
	int         numDisplayServersQueried;   // server count the display list was built from
	int         numPlayersOnServers;
	int         nextDisplayRefresh;
	int         nextSortTime;
	qhandle_t   currentServerPreview;
	int         currentServerCinematic;
	int         motdLen;
	int         motdWidth;
	int         motdPaintX;
	int         motdPaintX2;
	int         motdOffset;
	int         motdTime;
	char        motd[MAX_STRING_CHARS];
} serverStatus_t;

typedef struct {
	char        adrstr[MAX_ADDRESSLENGTH];
	char        name[MAX_ADDRESSLENGTH];
	int         startTime;
	int         serverNum;
	qboolean    valid;
} pendingServer_t;

typedef struct {
	int             num;
	pendingServer_t server[MAX_SERVERSTATUSREQUESTS];
} pendingServerStatus_t;

typedef struct {
	char        address[MAX_ADDRESSLENGTH];
	char        *lines[MAX_SERVERSTATUS_LINES][4];
	char        text[MAX_SERVERSTATUS_TEXT];
	char        pings[MAX_CLIENTS * 3];
	int         numLines;
} serverStatusInfo_t;

typedef struct {
	const char  *modName;
	const char  *modDescr;
} modInfo_t;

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

	int         teamCount;
	teamInfo    teamList[MAX_TEAMS];

	int         numGameTypes;
	gameTypeInfo gameTypes[MAX_GAMETYPES];

	int         numJoinGameTypes;
	gameTypeInfo joinGameTypes[MAX_GAMETYPES];

	int         redBlue;
	int         playerCount;
	int         myTeamCount;
	int         teamIndex;
	int         playerRefresh;
	int         playerIndex;
	int         playerNumber;
	qboolean    teamLeader;
	char        playerNames[MAX_CLIENTS][MAX_NAME_LENGTH];
	char        teamNames[MAX_CLIENTS][MAX_NAME_LENGTH];
	int         teamClientNums[MAX_CLIENTS];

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

	qhandle_t   serverHardwareIconList[SERVER_HARDWARE_COUNT];
	qhandle_t   pbLogo;

	serverStatus_t serverStatus;

	// for the showing the status of a server
	char        serverStatusAddress[MAX_ADDRESSLENGTH];
	serverStatusInfo_t serverStatusInfo;
	int         nextServerStatusRefresh;

	// to retrieve the status of server to find a player
	pendingServerStatus_t pendingServerStatus;
	char        findPlayerName[MAX_STRING_CHARS];
	char        foundPlayerServerAddresses[MAX_FOUNDPLAYER_SERVERS][MAX_ADDRESSLENGTH];
	char        foundPlayerServerNames[MAX_FOUNDPLAYER_SERVERS][MAX_ADDRESSLENGTH];
	int         currentFoundPlayerServer;
	int         numFoundPlayerServers;
	int         nextFindPlayerRefresh;

	int         startPostGameTime;
	sfxHandle_t newHighScoreSound;

	int         activeFont;
} uiInfo_t;

extern uiInfo_t uiInfo;

extern vmCvar_t ui_arenasFile;
extern vmCvar_t ui_brass;
extern vmCvar_t ui_marks;
extern vmCvar_t ui_server1;
extern vmCvar_t ui_server2;
extern vmCvar_t ui_server3;
extern vmCvar_t ui_server4;
extern vmCvar_t ui_server5;
extern vmCvar_t ui_server6;
extern vmCvar_t ui_server7;
extern vmCvar_t ui_server8;
extern vmCvar_t ui_server9;
extern vmCvar_t ui_server10;
extern vmCvar_t ui_server11;
extern vmCvar_t ui_server12;
extern vmCvar_t ui_server13;
extern vmCvar_t ui_server14;
extern vmCvar_t ui_server15;
extern vmCvar_t ui_server16;
extern vmCvar_t ui_dedicated;
extern vmCvar_t ui_smallFont;
extern vmCvar_t ui_bigFont;
extern vmCvar_t ui_extraBigFont;
extern vmCvar_t ui_cdkeychecked;
extern vmCvar_t ui_selectedPlayer;
extern vmCvar_t ui_netSource;
extern vmCvar_t ui_menuFiles;
extern vmCvar_t ui_gameType;
extern vmCvar_t ui_joinGameType;
extern vmCvar_t ui_netGameType;
extern vmCvar_t ui_netGameTypeName;
extern vmCvar_t ui_newScriptMenu;
extern vmCvar_t ui_newScriptMenuIndex;
extern vmCvar_t ui_scriptMenu;
extern vmCvar_t ui_scriptMenuIndex;
extern vmCvar_t ui_scriptMenuAllowResponse;
extern vmCvar_t ui_waitingScriptMenu;
extern vmCvar_t ui_waitingScriptMenuIndex;
extern vmCvar_t ui_waitingScriptMenuNoMouse;
extern vmCvar_t ui_mapIndex;
extern vmCvar_t ui_currentMap;
extern vmCvar_t ui_currentNetMap;
extern vmCvar_t ui_browserMaster;
extern vmCvar_t ui_browserGameType;
extern vmCvar_t ui_browserSortKey;
extern vmCvar_t ui_browserShowFull;
extern vmCvar_t ui_browserShowEmpty;
extern vmCvar_t ui_browserShowPassword;
extern vmCvar_t ui_browserShowNoPassword;
extern vmCvar_t ui_browserShowPure;
extern vmCvar_t ui_browserShowDedicated;
extern vmCvar_t ui_browserMod;
extern vmCvar_t ui_browserFriendlyfire;
extern vmCvar_t ui_browserKillcam;
extern vmCvar_t ui_browserTimeoutsAllowed;
extern vmCvar_t ui_browserShowPunkBuster;
extern vmCvar_t ui_serverStatusTimeOut;
extern vmCvar_t ui_cmd;
extern vmCvar_t ui_isSpectator;
extern vmCvar_t ui_hudAlpha;
extern vmCvar_t ui_languagewarnings;
extern vmCvar_t ui_languagewarningsaserrors;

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
// ui_main_mp.c
//
int         vmMain( int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7, int arg8, int arg9, int arg10, int arg11 );
void        AssetCache( void );
void        _UI_DrawSides( float x, float y, float w, float h, float size );
void        _UI_DrawTopBottom( float x, float y, float w, float h, float size );
void        _UI_DrawRect( float x, float y, float width, float height, float size, const float *color );
fontInfo_t *UI_GetFontInfo( int font, float scale );
void        Text_SetActiveFont( int font );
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
const char *UI_GetMapDisplayName( const char *mapname );
const char *UI_GetGameTypeDisplayName( const char *gametype );
void        UI_ServersSort( int column, qboolean force );
void        WM_setItemPic( char *name, const char *shader );
void        WM_setVisibility( char *name, qboolean show );
qboolean    UI_CheckExecKey( int key );
void        UI_VerifyLanguage( void );
void        UI_GetGameTypesList( void );
void        _UI_Init( void );
void        _UI_KeyEvent( int key, qboolean down );
void        _UI_MouseEvent( int dx, int dy );
uiMenuCommand_t _UI_GetActiveMenu( void );
qboolean    _UI_SetActiveMenu( uiMenuCommand_t menu );
qboolean    _UI_IsFullscreen( void );
void        Text_PaintCenter( float x, float y, int font, float scale, const vec4_t color, const char *text, float adjust );
void        UI_DrawConnectScreen( qboolean overlay );
void        UI_RegisterCvars( void );
void        UI_UpdateCvars( void );
const char *UI_ConfigString( int index );
const char *UI_SafeTranslateString( const char *reference );
int         UI_FloorToInt( float f );

//
// ui_atoms_mp.c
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
// ui_gameinfo_mp.c
//
int         UI_ParseInfos( char *buf, int max, char *infos[] );
void        UI_LoadArenas( void );

//
// ui_syscalls_mp.c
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
void        trap_S_FadeAllSounds( float volume, int fadeTime );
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
void        trap_GetClientState( uiClientState_t *state );
void        trap_GetGlconfig( glconfig_t *glconfig );
int         trap_GetConfigString( int index, char *buff, int buffsize );
int         trap_GetClientName( int clientNum, char *buf, int buflen );
int         trap_LAN_GetLocalServerCount( void );
void        trap_LAN_GetLocalServerAddressString( int n, char *buf, int buflen );
int         trap_LAN_GetGlobalServerCount( void );
void        trap_LAN_GetGlobalServerAddressString( int n, char *buf, int buflen );
int         trap_LAN_GetPingQueueCount( void );
void        trap_LAN_ClearPing( int n );
void        trap_LAN_GetPing( int n, char *buf, int buflen, int *pingtime );
void        trap_LAN_GetPingInfo( int n, char *buf, int buflen );
qboolean    trap_LAN_UpdateDirtyPings( int source );
int         trap_LAN_GetServerCount( int source );
qboolean    trap_LAN_WaitServerResponse( int source );
int         trap_LAN_CompareServers( int source, int sortKey, int sortDir, int s1, int s2 );
void        trap_LAN_GetServerAddressString( int source, int n, char *buf, int buflen );
void        trap_LAN_GetServerInfo( int source, int n, char *buf, int buflen );
int         trap_LAN_AddServer( int source, const char *name, const char *addr );
void        trap_LAN_RemoveServer( int source, const char *addr );
int         trap_LAN_GetServerPing( int source, int n );
int         trap_LAN_GetServerPunkBuster( int source, int n );
int         trap_LAN_ServerIsDirty( int source, int n );
int         trap_LAN_ServerStatus( const char *serverAddress, char *serverStatus, int maxLen );
void        trap_LAN_SaveCachedServers( void );
void        trap_LAN_LoadCachedServers( void );
void        trap_LAN_MarkServerDirty( int source, int n, qboolean dirty );
void        trap_SetPbClStatus( int status );
void        trap_LAN_ResetPings( int n );
int         trap_MemoryRemaining( void );
void        trap_GetCDKey( char *buf, int buflen, char *checksum, int checksumlen );
void        trap_SetCDKey( const char *key, const char *checksum );
int         trap_RealTime( qtime_t *qtime );
int         trap_CIN_PlayCinematic( const char *arg0, int xpos, int ypos, int width, int height, int bits );
e_status    trap_CIN_StopCinematic( int handle );
void        trap_CIN_DrawCinematic( int handle );
e_status    trap_CIN_RunCinematic( int handle );
void        trap_CIN_SetExtents( int handle, int x, int y, int w, int h );
void        *trap_Z_MallocInternal( int size );
void        trap_Z_FreeInternal( void *ptr );
qboolean    trap_VerifyCDKey( const char *key, const char *chksum );
void        trap_GetAutoUpdate( void );
qboolean    trap_ClientIsInGame( void );

#endif  /* __UI_LOCAL_H__ */
