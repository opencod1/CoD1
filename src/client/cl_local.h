/*
 * cl_local.h -- the client's data structures and globals.
 */
#ifndef __CL_LOCAL_H__
#define __CL_LOCAL_H__

#include "../qcommon/qcommon.h"
#include "cl_refapi.h"
#include "../cgame/cg_public.h"
#include "../ui/ui_public.h"

/* angle indexes */
#define PITCH                   0
#define YAW                     1
#define ROLL                    2

#define CMD_BACKUP              64
#define CMD_MASK                ( CMD_BACKUP - 1 )

#define CS_SERVERINFO           0
#define CS_SYSTEMINFO           1

#define MAX_PARSE_ENTITIES      2048
#define MAX_PARSE_CLIENTS       2048

/* snapshots are a view of the server at a given time */
typedef struct {
	int      valid;
	int      snapFlags;
	int      serverTime;
	int      messageNum;
	int      reserved;
	playerState_t ps;
	int      numEntities;
	int      parseEntitiesNum;    /* first index into cl.parseEntities */
	int      serverCommandNum;
} clSnapshot_t;

/* single player keeps one snapshot; the entities are numbers into the server's */
#define CL_PACKET_BACKUP        1
#define CL_PACKET_MASK          ( CL_PACKET_BACKUP - 1 )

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
	clSnapshot_t   snap;               /* latest received from server */

	int            serverTime;         /* may be paused during play */
	int            oldServerTime;      /* to prevent time from flowing bakcwards */

	unsigned short configstrings[MAX_CONFIGSTRINGS];   /* script strings */
	char           mapname[MAX_QPATH]; /* extracted from CS_SERVERINFO */

	int            parseEntitiesNum;   /* index (not anded off) into cl_parse_entities[] */

	int            mouseDx[2], mouseDy[2];  /* added to by mouse events */
	int            mouseIndex;
	int            joystickAxis[MAX_JOYSTICK_AXIS];  /* set by joystick events */

	/* cgame communicates a few values to the client system */
	int            cgameUserCmdValue;  /* current weapon to add to usercmd_t */
	int            cgameUserHoldableValue;
	qboolean       cgameUserCmdInShellshock;
	float          cgameSensitivity;
	float          cgameMaxPitchSpeed;
	float          cgameMaxYawSpeed;
	float          cgameUserCmdAimValues[5];

	/* cmds[cmdNumber] is the predicted command, [cmdNumber-1] is the last */
	/* properly generated command */
	vec3_t         viewangles;

	int            serverId;           /* included in each client message so the server */
	                                   /* can tell if it is for a prior map_restart */
	qboolean       cameraMode;         /* a scripted camera runs (CG_STARTCAMERA / CG_STOPCAMERA) */

	usercmd_t      cmds[CMD_BACKUP];   /* each mesage will send several old cmds */
	int            cmdNumber;          /* incremented each frame, because multiple */
	                                   /* frames may need to be packed into a single packet */

	/* the game's buttons and weapon, while it sets them (CL_SetUsercmdButtonsWeapons) */
	qboolean       overrideButtonsWeapons;
	int            overrideButtons;
	int            overrideWbuttons;
	int            overrideWeapon;

	outPacket_t    outPackets[CL_PACKET_BACKUP];   /* information about each packet we have sent out */

	clSnapshot_t   snapshots[CL_PACKET_BACKUP];

	int            parseEntities[MAX_PARSE_ENTITIES];  /* entity numbers */
} clientActive_t;

extern clientActive_t cl;


/* cl_main.c */
extern cvar_t *cl_activeAction;
extern cvar_t *cl_avidemo;
extern cvar_t *cl_forceavidemo;
extern cvar_t *cl_freelook;
extern cvar_t *cl_freezeDemo;
extern cvar_t *cl_goStandJumpTime;
extern cvar_t *cl_mouseAccel;
extern cvar_t *cl_noprint;
extern cvar_t *cl_sensitivity;
extern cvar_t *cl_showSend;
extern cvar_t *cl_showServerCommands;
extern cvar_t *cl_showTimeDelta;
extern cvar_t *cl_showMouseRate;
extern cvar_t *cl_timeNudge;
extern cvar_t *cl_viewPitchCompensate;
extern cvar_t *cl_viewYawCompensate;
extern cvar_t *m_filter;
extern cvar_t *m_forward;
extern cvar_t *m_side;
extern cvar_t *m_yaw;
extern cvar_t *cl_timedemo;
extern cvar_t *cl_conXOffset;
extern cvar_t *cl_maxpackets;
extern cvar_t *cl_packetdup;
extern cvar_t *cl_serverloadwaiting;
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

/* cl_input.c */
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

/* cl_keys.c */
extern field_t g_consoleField;
extern field_t historyEditLines[32];
extern int key_overstrikeMode;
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

/* cl_console.c */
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

extern cvar_t *con_conspeed;
extern cvar_t *con_debug;
extern cvar_t *con_miniconlines;
extern cvar_t *con_minicontime;
extern int con_fieldWidthPixels;
extern float con_fieldCharWidth;
extern float con_fieldCharHeight;

/* cl_cin.c */
extern int ROQ_YY_tab[256];
extern int ROQ_UB_tab[256];
extern int ROQ_UG_tab[256];
extern int ROQ_VG_tab[256];
extern int ROQ_VR_tab[256];
extern int CL_handle;

/* cl_parse.c */
extern const char *svc_strings[256];
void CL_ParseServerMessage( msg_t *source );
void CL_SystemInfoChanged( void );

/* cl_scrn.c */
extern int scr_initialized;
extern cvar_t *cl_timegraph;
extern cvar_t *cl_debuggraph;
extern cvar_t *cl_graphheight;
extern cvar_t *cl_graphscale;
extern cvar_t *cl_graphshift;
void SCR_Init( void );
void SCR_UpdateScreen( void );
void CL_CubeMapShot_f( void );
void SCR_AdjustFrom640( float *x, float *y, float *w, float *h );
void SCR_AdjustTo640( float *x, float *y, float *w, float *h );
void SCR_DebugGraph( float value, int color );
void SCR_DrawConsoleString( int x, int y, const void *text, const float *color, int maxChars );
void SCR_DrawPic( float x, float y, float w, float h, int hShader );
void SCR_DrawSmallChar( int ch, int x, int y );
void SCR_DrawSmallStringExt( const char *str, const float *color, int x, int y );
void SCR_FillRect( const float *color, float x, float y, float w, float h );

/* cl_cgame.c */
extern char bigConfigString[8192];
int CL_RestoreCgameState( void *buffer, int size );
void CL_InitCGame( void );
void CL_UpdateLevelHunkUsage( void );
void CL_CGameRendering( int stereoFrame );

/* cl_cin.c */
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

/* cl_net_chan.c */
void CL_Netchan_Transmit( netchan_t *chan, msg_t *msg );

/* cl_main.c */
void CL_StopLogo( void );
void CL_MapLoading( void );
void CL_ConnectResponse( netadr_t from );
void CL_SetFrametime( int frametime, int animFrametime );
void CL_IgnorePrecacheErrors( void );
void CL_SetCGameTime( void );
void CL_InitRef( void );
void CL_ShutdownDebugData( void );

/* qcommon/cmd.c: commands the local server's command buffer runs */
void Cmd_AddServerCommand( const char *cmd_name, xcommand_t function );

/* qcommon/common.c */
extern cvar_t *com_dumpingdxf;

/* cl_console.c */
void Con_ToggleConsole_f( void );
void Con_Bottom( void );
void Con_ClearNotify( void );
void Con_ClearSubtitles( void );
void Con_Close( void );
void Con_DrawBoldMessages( int charset, float alpha, int orientation, int yStart );
void Con_DrawConsole( void );
void Con_DrawMiniConsole( int yStart, int charset, float alpha );
void Con_DrawNotify( int charset, float alpha, int orientation, int yStart );
void Con_DrawSubtitles( int charset, float alpha, int orientation, int yStart );
void Con_Init( void );
void Con_PageDown( void );
void Con_PageUp( void );
void Con_Top( void );

/* cl_input.c */
void CL_ClearKeys( void );
void CL_InitInput( void );
void CL_ShutdownInput( void );
void CL_WritePacket( void );
extern int anykeydown;
void CL_SetUsercmdButtonsWeapons( int buttons, int wbuttons, int weapon );

/* cl_keys.c */
char *Key_KeynumToString( int keynum, qboolean translate );
int Key_GetKey( const char *binding );
void Key_SetBinding( int keynum, const char *binding );
qboolean Key_IsDown( int keynum );
void Field_Draw( field_t *edit, int x, int y, int showCursor );

/* cl_main.c */
void CL_AddReliableCommand( const char *cmd );
void CL_ClearState( void );
void CL_Disconnect_f( void );
void CL_DrawLogo( void );
int CL_ScaledMilliseconds( void );

/* cl_ui.c */
void Key_SetCatcher( int catcher );
int Key_GetCatcher( void );
void Key_GetBindingBuf( int keynum, char *buf, int buflen );
char *Key_GetBinding( int keynum );
qboolean Key_GetOverstrikeMode( void );
void Key_SetOverstrikeMode( qboolean enabled );
void Key_KeynumToStringBuf( int keynum, char *buf, int buflen );
void CL_InitUI( void );

/* cl_console.c / cl_keys.c */
extern cvar_t *monkeytoy;               /* set: the console key is dead */
int CL_GetKeyBinding( const char *command, const char **keyName, const char **binding );

#endif /* __CL_LOCAL_H__ */
