/*
 * cl_local.h -- the client's data structures and globals.
 */
#ifndef __CL_LOCAL_H__
#define __CL_LOCAL_H__

#include "../qcommon/qcommon.h"
#include "../qcommon/dl_public.h"
#include "cl_refapi.h"
#include "../cgame_mp/cg_public.h"
#include "../ui_mp/ui_public.h"

/* angle indexes */
#define PITCH                   0
#define YAW                     1
#define ROLL                    2

#define CMD_BACKUP              128
#define CMD_MASK                ( CMD_BACKUP - 1 )

#define CS_SYSTEMINFO           1

#define MAX_PARSE_ENTITIES      2048
#define MAX_PARSE_CLIENTS       2048

/* snapshots are a view of the server at a given time */
typedef struct {
	int      valid;
	int      snapFlags;
	int      serverTime;
	int      messageNum;
	int      deltaNum;
	int      ping;
	int      cmdNum;
	playerState_t ps;
	int      numEntities;
	int      numClients;
	int      parseEntitiesNum;    /* first index into cl.parseEntities */
	int      parseClientsNum;     /* first index into cl.parseClients */
	int      serverCommandNum;
} clSnapshot_t;


#define MAX_PINGREQUESTS        16

/* one outstanding ping request; a slot is free when adr.port == 0 */
typedef struct {
	netadr_t adr;
	int      start;
	int      time;
	char     info[MAX_INFO_STRING];
} ping_t;

/* an outgoing command packet */
typedef struct {
	int      p_cmdNumber;
	int      p_serverTime;
	int      p_realtime;
} outPacket_t;

/*
=============================================================================

the clientActive_t structure is wiped completely at every
new gamestate, potentially several times during an established connection

=============================================================================
*/
typedef struct {
	int            timeoutcount;
	clSnapshot_t   snap;

	int            serverTime;
	int            oldServerTime;
	int            oldFrameServerTime;
	int            serverTimeDelta;
	int            oldSnapServerTime;     /* cl.snap.serverTime before the latest snapshot */
	qboolean       extrapolatedSnapshot;
	qboolean       newSnapshots;

	gameState_t    gameState;
	char           mapname[MAX_QPATH];

	int            parseEntitiesNum;
	int            parseClientsNum;

	int            mouseDx[2], mouseDy[2];
	int            mouseIndex;
	int            joystickAxis[MAX_JOYSTICK_AXIS];

	/* cgame communicates a few values to the client system */
	int            cgameUserCmdValue;
	qboolean       cgameUserCmdInShellshock;
	float          cgameSensitivity;
	float          cgameMaxPitchSpeed;
	float          cgameMaxYawSpeed;
	vec3_t         cgameClientLerpOrigin;
	vec3_t         cgameUserAim;

	vec3_t         viewangles;
	int            serverId;

	vec4_t         color_allies;          /* g_TeamColor_Allies, color code 8 */
	vec4_t         color_axis;            /* g_TeamColor_Axis, color code 9 */

	usercmd_t      cmds[CMD_BACKUP];
	int            cmdNumber;

	outPacket_t    outPackets[PACKET_BACKUP];

	clSnapshot_t   snapshots[PACKET_BACKUP];

	entityState_t  entityBaselines[MAX_GENTITIES];

	entityState_t  parseEntities[MAX_PARSE_ENTITIES];
	clientState_t  parseClients[MAX_PARSE_CLIENTS];

	qboolean       corruptedTranslationFile;
	char           translationVersion[256];
} clientActive_t;

extern clientActive_t cl;


/* cl_main_mp.c */
extern char demoName[MAX_QPATH];
extern int autoupdateChecked;
extern int autoupdateStarted;
extern int serverStatusCount;
extern unsigned char cl_serverIPAddress[128];
extern cvar_t *cl_activeAction;
extern cvar_t *cl_allowDownload;
extern cvar_t *cl_avidemo;
extern cvar_t *cl_forceavidemo;
extern cvar_t *cl_freelook;
extern cvar_t *cl_freezeDemo;
extern cvar_t *cl_goStandJumpTime;
extern cvar_t *cl_ingame;
extern cvar_t *cl_wwwDownload;
extern cvar_t *cl_executeString;
extern cvar_t *cl_mouseAccel;
extern cvar_t *cl_noprint;
extern cvar_t *cl_sensitivity;
extern cvar_t *cl_showSend;
extern cvar_t *cl_showServerCommands;
extern cvar_t *cl_showTimeDelta;
extern cvar_t *cl_showMouseRate;
extern cvar_t *cl_shownuments;
extern cvar_t *cl_timeNudge;
extern cvar_t *cl_timeout;
extern cvar_t *cl_updateavailable;
extern cvar_t *cl_updatefiles;
extern cvar_t *cl_updateoldversion;
extern cvar_t *cl_viewPitchCompensate;
extern cvar_t *cl_viewYawCompensate;
extern cvar_t *cl_visibleClients;
extern cvar_t *m_filter;
extern cvar_t *m_forward;
extern cvar_t *m_side;
extern cvar_t *m_yaw;
extern cvar_t *rconAddress;
extern cvar_t *cl_timedemo;
extern cvar_t *cl_conXOffset;
extern cvar_t *cl_maxpackets;
extern cvar_t *cl_motdString;
extern cvar_t *cl_packetdup;
extern cvar_t *cl_serverStatusResendTime;
extern cvar_t *cl_serverloadgametype;
extern cvar_t *cl_serverloadmap;
extern cvar_t *cl_serverloadwaiting;
extern cvar_t *cl_updateversion;
extern cvar_t *cl_waitForFire;
extern cvar_t *m_pitch;
extern cvar_t *cl_languagetranslate;
extern cvar_t *cl_languagewarnings;
extern cvar_t *cl_languagewarningsaserrors;
extern cvar_t *cl_shownet;
extern cvar_t *fx_count;
extern cvar_t *fx_cull;
extern cvar_t *fx_debug;
extern cvar_t *fx_debugBolt;
extern cvar_t *fx_draw;
extern cvar_t *fx_enable;
extern cvar_t *fx_freeze;
extern cvar_t *cl_inGameVideo;

/* cl_input_mp.c */
typedef struct {
	int			down[2];
	int			downtime;
	int			msec;
	qboolean	active;
	qboolean	wasPressed;
} kbutton_t;

/* the buttons; KB_MOVEUP is the raw +moveup/+gostand press */
typedef enum {
	KB_LEFT,
	KB_RIGHT,
	KB_FORWARD,
	KB_BACK,
	KB_LOOKUP,
	KB_LOOKDOWN,
	KB_MOVELEFT,
	KB_MOVERIGHT,
	KB_STRAFE,
	KB_SPEED,
	KB_UP,
	KB_DOWN,
	KB_MOVEUP,
	KB_BUTTONS0,
	KB_BUTTONS1,
	KB_BUTTONS2,
	KB_BUTTONS3,
	KB_BUTTONS4,
	KB_BUTTONS5,
	KB_BUTTONS6,
	KB_BUTTONS7,
	KB_WBUTTONS0,
	KB_WBUTTONS1,
	KB_WBUTTONS2,
	KB_WBUTTONS3,
	KB_WBUTTONS4,
	KB_WBUTTONS5,
	KB_WBUTTONS6,
	KB_WBUTTONS7,
	KB_MLOOK,
	NUM_BUTTONS
} kbuttons_t;

extern kbutton_t kb[NUM_BUTTONS];
extern unsigned int frame_msec;
extern int old_com_frameTime;
extern int cl_lastStandTime;
extern cvar_t *cl_anglespeedkey;
extern cvar_t *cl_pitchspeed;
extern cvar_t *cl_yawspeed;
extern cvar_t *cl_debugMove;
extern cvar_t *cl_nodelta;
extern cvar_t *cl_bypassMouseInput;
extern cvar_t *cl_run;
extern cvar_t *cl_stance;
extern cvar_t *cl_stanceTemp;

/* cl_keys_mp.c */
extern field_t g_consoleField;
extern field_t chatField;
extern field_t historyEditLines[32];
extern int key_overstrikeMode;
extern int chat_team;
extern int historyLine;
extern int nextHistoryLine;
typedef struct {
	qboolean down;
	int repeats;
	char *binding;
} qkey_t;

extern qkey_t keys[256];
#define keys_ctrlDown   ( keys[159].down )   /* K_CTRL */
#define keys_shiftDown  ( keys[160].down )   /* K_SHIFT */

/* cl_console_mp.c */
typedef struct {
	int  *times;
	int  *endTimes;
	int  *lines;
	int   current_line;
	int   count;
	int   activeLines;
	int   scrolltime;
	int   fadein;
	int   fadeout;
} MessageWindow;

typedef struct {
	int initialized;
	short text[65536];
	int current;
	int display;       /* horizontal cursor */
	int displayLine;   /* visible line */
	int prevChannel;
	int linewidth;
	int totallines;
	float xadjust;
	float displayFrac;
	float finalFrac;
	int vislines;

	int notifyTimes[8];
	int notifyEndTimes[8];
	int notifyLines[8];
	MessageWindow notifyWindow;

	int boldTimes[8];
	int boldEndTimes[8];
	int boldLines[8];
	MessageWindow boldWindow;

	int subtitleTimes[8];
	int subtitleEndTimes[8];
	int subtitleLines[8];
	MessageWindow subtitleWindow;

	int miniconTimes[100];
	int miniconEndTimes[100];
	int miniconLines[100];
	MessageWindow miniconWindow;

	vec4_t color;
} console_t;
extern console_t con;
extern int chat_playerNum;
extern qboolean chat_squad;

/* cl_main_mp.c: www downloads */
void CL_ClearStaticDownload( void );
void CL_RequestAuthorization( void );
void CL_WWWDownload( void );

/* clc.downloadFlags bits */
#define DL_FLAG_DISCON          0       /* the download goes on after the server disconnects us */
#define DL_FLAG_URL             1       /* open the url in a browser and quit */

/* a server can lock its clients out of the console */
extern cvar_t *sv_disableClientConsole;

extern cvar_t *con_conspeed;
extern cvar_t *con_debug;
extern cvar_t *con_miniconlines;
extern cvar_t *con_minicontime;
extern cvar_t *con_restricted;
extern int con_fieldWidthPixels;
extern float con_fieldCharWidth;
extern float con_fieldCharHeight;

/* cl_cin_mp.c */
extern int ROQ_YY_tab[256];
extern int ROQ_UB_tab[256];
extern int ROQ_UG_tab[256];
extern int ROQ_VG_tab[256];
extern int ROQ_VR_tab[256];
extern int CL_handle;

/* cl_parse_mp.c */
extern const char *svc_strings[256];
extern int entLastVisible[64];
void CL_ParseServerMessage( msg_t *source );
void CL_SystemInfoChanged( void );

/* cl_scrn_mp.c */
extern int scr_initialized;
extern cvar_t *cl_timegraph;
extern cvar_t *cl_debuggraph;
extern cvar_t *cl_graphheight;
extern cvar_t *cl_graphscale;
extern cvar_t *cl_graphshift;
void SCR_Init( void );
void SCR_UpdateScreen( void );
void SCR_UpdateScreen_f( void );
void CL_CubeMapShot_f( void );
void SCR_AdjustFrom640( float *x, float *y, float *w, float *h );
void SCR_AdjustTo640( float *x, float *y, float *w, float *h );
void SCR_DebugGraph( float value, int color );
void SCR_DrawConsoleString( int x, int y, const void *text, const float *color, int maxChars );
void SCR_DrawPic( float x, float y, float w, float h, int hShader );
void SCR_DrawSmallChar( int ch, int x, int y );
void SCR_DrawSmallStringExt( const char *str, const float *color, int x, int y );
void SCR_FillRect( const float *color, float x, float y, float w, float h );

/* cl_cgame_mp.c */
extern char bigConfigString[8192];
int CL_RestoreCgameState( void *buffer, int size );
void CL_InitCGame( void );
void CL_UpdateLevelHunkUsage( void );
void CL_CGameRendering( int stereoFrame, qboolean draw );
void CL_LookupColor( byte c, vec4_t color );
void CL_UpdateColor( void );

/* cl_cin_mp.c */
int CIN_PlayCinematic( const char *arg, int x, int y, int w, int h, int systemBits );
int CIN_RunCinematic( int handle );
int CIN_StopCinematic( int handle );
void CIN_DrawCinematic( int handle );
void CIN_SetExtents( int handle, int x, int y, int w, int h );
void CIN_UploadCinematic( int handle );
void CL_PlayCinematic_f( void );
void SCR_DrawCinematic( void );
void SCR_RunCinematic( void );
void SCR_StopCinematic( void );

/* cl_net_chan_mp.c */
void CL_Netchan_Transmit( byte *data, int length, netchan_t *chan );
void CL_Netchan_TransmitNextFragment( netchan_t *chan );

/* cl_main_mp.c */
void CL_StopLogo( void );

/* cl_console_mp.c */
void Con_ToggleConsole_f( void );
void CL_DeathMessagePrint( const char *attacker, int channel, const float *attackerColor, const char *victim, const float *victimColor, const char *iconName, float iconWidth, float iconHeight, const float *iconColor, int duration );
void Con_Bottom( void );
void Con_ClearNotify( void );
void Con_ClearSubtitles( void );
void Con_Close( void );
void Con_DrawBoldMessages( int charset, float alpha, int orientation, int yStart );
void Con_DrawConsole( void );
void Con_DrawMiniConsole( int yStart, int charset, float alpha );
void Con_DrawNotify( int charset, float alpha, int orientation, int yStart );
void Con_DrawSay( int y );
void Con_DrawSubtitles( int charset, float alpha, int orientation, int yStart );
void Con_Init( void );
void Con_PageDown( void );
void Con_PageUp( void );
void Con_Top( void );

/* cl_input_mp.c */
void CL_ClearKeys( void );
void CL_InitInput( void );
void CL_ShutdownInput( void );
void CL_WritePacket( void );

/* cl_keys_mp.c */
char *Key_KeynumToString( int keynum, qboolean translate );
int Key_GetKey( const char *binding );
void Key_SetBinding( int keynum, const char *binding );
qboolean Key_IsDown( int keynum );
void Field_Draw( field_t *edit, int x, int y, int showCursor );

/* cl_main_mp.c */
char *CL_GetServerIPAddress( void );
qboolean CL_ServerStatus( char *serverAddress, char *serverStatusString, int maxLen );
void CL_AddReliableCommand( const char *cmd );
void CL_ClearState( void );
void CL_Disconnect_f( void );
void CL_GetAutoUpdate( void );
void CL_GetPing( int n, char *buf, int buflen, int *pingtime );
void CL_InitDownloads( void );
void CL_NextDownload( void );
void CL_StartDemoLoop( void );
void CL_DrawLogo( void );
void CL_ReadDemoMessage( void );
int CL_GetPingQueueCount( void );
int CL_ScaledMilliseconds( void );
qboolean CL_UpdateDirtyPings_f( int source );
int CL_CompareAdrSigned( const void *a, const void *b );

/* cl_net_chan_mp.c */
void CL_Netchan_Decode( byte *data, int length );
void CL_Netchan_Encode( byte *data, int length );
void CL_Netchan_SendOOBPacket( int length, const void *data, netadr_t to );

/* cl_ui_mp.c */
int Key_SetCatcher( int result );
int UI_checkKeyExec( int key );
int Key_GetCatcher( void );
qboolean UI_usesUniqueCDKey( void );
void Key_GetBindingBuf( int keynum, char *buf, int buflen );
char *Key_GetBinding( int keynum );
qboolean Key_GetOverstrikeMode( void );
void Key_SetOverstrikeMode( qboolean enabled );
void CL_ClearPing( int n );
void CL_GetPingInfo( int n, char *buf, int buflen );
void Key_KeynumToStringBuf( int keynum, char *buf, int buflen );
void CL_InitUI( void );

#endif /* __CL_LOCAL_H__ */
