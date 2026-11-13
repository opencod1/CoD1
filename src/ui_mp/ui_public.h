#ifndef __UI_PUBLIC_H__
#define __UI_PUBLIC_H__

#include "../universal/q_shared.h"

#ifndef QDECL
#define QDECL   __cdecl
#endif

#define UI_API_VERSION  8

typedef struct {
	connstate_t connState;
	int connectPacketCount;
	int clientNum;
	char servername[MAX_STRING_CHARS];
	char updateInfoString[MAX_STRING_CHARS];
	char messageString[MAX_STRING_CHARS];
} uiClientState_t;

// cinematic states
typedef enum {
	FMV_IDLE,
	FMV_PLAY,       // play
	FMV_EOF,        // all other conditions, i.e. stop/EOF/abort
	FMV_ID_BLT,
	FMV_ID_IDLE,
	FMV_LOOPED,
	FMV_ID_WAIT
} e_status;

// server browser sort keys
#define SORT_PASSWORD       0
#define SORT_HARDWARE       1
#define SORT_HOST           2
#define SORT_MAP            3
#define SORT_CLIENTS        4
#define SORT_GAME           5
#define SORT_MOD            6
#define SORT_PING           7

typedef enum {
	UI_ERROR,
	UI_PRINT,
	UI_GETLANGUAGENAME,
	UI_VERIFYLANGUAGESELECTION,
	UI_MILLISECONDS,
	UI_CVAR_REGISTER,
	UI_CVAR_UPDATE,
	UI_CVAR_SET,
	UI_CVAR_VARIABLEVALUE,
	UI_CVAR_VARIABLESTRINGBUFFER,
	UI_CVAR_SETVALUE,
	UI_CVAR_RESET,
	UI_CVAR_CREATE,
	UI_CVAR_INFOSTRINGBUFFER,
	UI_ARGC,
	UI_ARGV,
	UI_CMD_EXECUTETEXT,
	UI_FS_FOPENFILE,
	UI_FS_READ,
	UI_FS_SEEK,
	UI_FS_WRITE,
	UI_FS_FCLOSEFILE,
	UI_FS_GETFILELIST,
	UI_FS_DELETE,
	UI_R_REGISTERMODEL,
	UI_R_REGISTERSHADERNOMIP,
	UI_R_CLEARSCENE,
	UI_R_ADDREFENTITYTOSCENE,
	UI_R_ADDPOLYTOSCENE,
	UI_R_ADDPOLYSTOSCENE,
	UI_R_ADDLIGHTTOSCENE,
	UI_R_ADDCORONATOSCENE,
	UI_R_RENDERSCENE,
	UI_R_SETCOLOR,
	UI_R_DRAWSTRETCHPIC,
	UI_R_MODELBOUNDS,
	UI_UPDATESCREEN,
	// 37 is unused
	UI_CM_LOADMODEL,
	UI_COM_SOUNDALIASSTRING,
	UI_MSS_PLAYLOCALSOUNDALIAS,
	UI_S_FADEALLSOUNDS,
	UI_KEY_KEYNUMTOSTRINGBUF,
	UI_KEY_GETBINDINGBUF,
	UI_KEY_SETBINDING,
	UI_KEY_ISDOWN,
	UI_KEY_GETOVERSTRIKEMODE,
	UI_KEY_SETOVERSTRIKEMODE,
	UI_KEY_CLEARSTATES,
	UI_KEY_GETCATCHER,
	UI_KEY_SETCATCHER,
	UI_GETCLIPBOARDDATA,
	UI_GETCLIENTSTATE,
	UI_GETGLCONFIG,
	UI_GETCONFIGSTRING,
	UI_GETCLIENTNAME,
	UI_LAN_GETLOCALSERVERCOUNT,
	UI_LAN_GETLOCALSERVERADDRESSSTRING,
	UI_LAN_GETGLOBALSERVERCOUNT,
	UI_LAN_GETGLOBALSERVERADDRESSSTRING,
	UI_LAN_GETPINGQUEUECOUNT,
	UI_LAN_CLEARPING,
	UI_LAN_GETPING,
	UI_LAN_GETPINGINFO,
	UI_MEMORY_REMAINING,
	UI_GETCDKEY,
	UI_SETCDKEY,
	UI_R_REGISTERFONT,
	UI_R_TEXT_WIDTH,
	UI_R_TEXT_HEIGHT,
	UI_R_TEXT_PAINT,
	UI_R_TEXT_PAINTWITHCURSOR,
	UI_SE_TRANSLATEREFERENCE,
	UI_SE_LOCALIZEMESSAGE,
	UI_PC_ADD_GLOBAL_DEFINE,
	UI_PC_LOADSOURCE,
	UI_PC_FREESOURCE,
	UI_PC_READTOKEN,
	UI_PC_SOURCEFILEANDLINE,
	UI_REALTIME,
	UI_LAN_GETSERVERCOUNT,
	UI_LAN_GETSERVERADDRESSSTRING,
	UI_LAN_GETSERVERINFO,
	UI_LAN_MARKSERVERDIRTY,
	UI_LAN_UPDATEDIRTYPINGS,
	UI_LAN_RESETPINGS,
	UI_LAN_LOADCACHEDSERVERS,
	UI_LAN_SAVECACHEDSERVERS,
	UI_LAN_ADDSERVER,
	UI_LAN_REMOVESERVER,
	UI_CIN_PLAYCINEMATIC,
	UI_CIN_STOPCINEMATIC,
	UI_CIN_RUNCINEMATIC,
	UI_CIN_DRAWCINEMATIC,
	UI_CIN_SETEXTENTS,
	UI_VERIFYCDKEY,
	UI_LAN_SERVERSTATUS,
	UI_LAN_GETSERVERPING,
	UI_LAN_SERVERISDIRTY,
	UI_LAN_COMPARESERVERS,
	UI_SET_PBCLSTATUS,
	UI_GETAUTOUPDATE,
	UI_CLIENTISINGAME,
	UI_MEMSET,
	UI_MEMCPY,
	UI_STRNCPY,
	UI_SIN,
	UI_COS,
	UI_ATAN2,
	UI_SQRT,
	UI_FLOOR,
	UI_CEIL,
	UI_Z_MALLOCINTERNAL,
	UI_Z_FREEINTERNAL
} uiImport_t;

typedef enum {
	UIMENU_NONE,
	UIMENU_MAIN,
	UIMENU_INGAME,
	UIMENU_NEED_CD,
	UIMENU_BAD_CD_KEY,
	UIMENU_TEAM,
	UIMENU_POSTGAME,
	UIMENU_HELP,
	UIMENU_WM_QUICKMESSAGE,
	UIMENU_WM_AUTOUPDATE,
	UIMENU_SCRIPT_POPUP,
	UIMENU_SCRIPT_POPUP_NO_MOUSE
} uiMenuCommand_t;

typedef enum {
	UI_GETAPIVERSION,       // system reserved

	UI_INIT,
//	void	UI_Init( void );

	UI_SHUTDOWN,
//	void	UI_Shutdown( void );

	UI_KEY_EVENT,
//	void	UI_KeyEvent( int key, int down );

	UI_MOUSE_EVENT,
//	void	UI_MouseEvent( int dx, int dy );

	UI_REFRESH,
//	void	UI_Refresh( int time );

	UI_IS_FULLSCREEN,
//	qboolean Menus_AnyFullScreenVisible( void );

	UI_SET_ACTIVE_MENU,
//	void	UI_SetActiveMenu( uiMenuCommand_t menu );

	UI_GET_ACTIVE_MENU,
//	uiMenuCommand_t UI_GetActiveMenu( void );

	UI_GET_MAP_DISPLAY_NAME,
//	const char *UI_GetMapDisplayName( const char *mapname );

	UI_GET_GAME_TYPE_DISPLAY_NAME,
//	const char *UI_GetGameTypeDisplayName( const char *gametype );

	UI_CONSOLE_COMMAND,
//	qboolean UI_ConsoleCommand( int realTime );

	UI_DRAW_CONNECT_SCREEN,
//	void	UI_DrawConnectScreen( qboolean overlay );
// if !overlay, the background will be drawn, otherwise it will be
// overlayed over whatever the cgame has drawn.
// a GetClientState syscall will be made to get the current strings

	UI_HASUNIQUECDKEY,
//	qboolean UI_HasUniqueCDKey( void );

	UI_CHECKEXECKEY,
//	qboolean UI_CheckExecKey( void );

	UI_LOAD_SCRIPT_MENU,
//	qboolean Load_ScriptMenu( const char *menuname );

	UI_GET_FONT_INFO
//	fontInfo_t *UI_GetFontInfo( int font, float scale );
} uiExport_t;

#endif  /* __UI_PUBLIC_H__ */
