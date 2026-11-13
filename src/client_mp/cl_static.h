/*
 * cl_static.h -- clientStatic_t, the client state that survives map
 * changes, and clientConnection_t, the connection to the server.
 *
 * Exe only: the DLLs never include it.
 */
#ifndef __CL_STATIC_H__
#define __CL_STATIC_H__

#include "../cgame/tr_types.h"


typedef struct {
	netadr_t adr;
	byte netType;
	byte clients;
	byte maxClients;
	byte dirty;
	byte allowAnonymous;
	byte bPassword;
	byte pure;
	char friendlyfire;
	char killcam;
	char consoleDisabled;
	byte hardware;
	byte mod;
	byte punkbuster;
	byte requestCount;
	short minPing;
	short maxPing;
	short ping;
	short timeoutsAllowed;
	char hostName[MAX_NAME_LENGTH];
	char mapName[MAX_NAME_LENGTH];
	char game[24];
	char gameType[16];
} serverInfo_t;

#define MAX_OTHER_SERVERS       128
#define MAX_GLOBAL_SERVERS      20000
#define MAX_SERVER_REQUESTS     3       /* unanswered info requests before a server is dropped */

typedef struct {
	byte ip[4];
	unsigned short port;
} serverAddress_t;

/* the logo screen: the material for the top two thirds and the one below it,
   faded in and out */
typedef struct {
	int             startTime;
	int             duration;
	int             fadein;
	int             fadeout;
	qhandle_t       material[2];
} clientLogo_t;

typedef struct {
	int             maxStrings;
	int             numStrings;
	trDebugString_t *strings;
	byte           *stringFromServer;
	int             maxLines;
	int             numLines;
	trDebugLine_t  *lines;
	byte           *lineFromServer;
	int            *lineDuration;
} clientDebug_t;

typedef struct {
	int             state;                      /* connstate_t */
	int             keyCatchers;
	int             cddialog;
	char            servername[256];
	int             rendererStarted;
	int             soundStarted;
	int             uiStarted;
	int             framecount;
	int             frametime;                  /* msec since last frame */
	int             realtime;
	int             realRealtime;               /* advanced by realFrametime: what the net code runs on */
	int             realFrametime;
	clientLogo_t    logo;
	int             numlocalservers;
	serverInfo_t    localServers[MAX_OTHER_SERVERS];
	qboolean        waitglobalserverresponse;
	int             numglobalservers;
	serverInfo_t    globalServers[MAX_GLOBAL_SERVERS];
	int             numfavoriteservers;
	serverInfo_t    favoriteServers[MAX_OTHER_SERVERS];
	int             pingUpdateSource;
	netadr_t        updateServer;
	char            updateChallenge[MAX_TOKEN_CHARS];
	char            updateInfoString[MAX_INFO_STRING];
	netadr_t        authorizeServer;
	char            autoupdateServerNames[5][64];
	netadr_t        autoupdateServer;
	glconfig_t      glconfig;
	int             whiteShader;
	int             consoleShader;
	clientDebug_t   debug;

	/* www downloading: kept here because a download may survive a disconnect */
	qboolean        wwwDlDisconnected;          /* keep going with the download after a disconnect */
	char            downloadName[MAX_OSPATH];
	char            downloadTempName[MAX_OSPATH];   /* an OS path for a www download, a qpath otherwise */
	char            originalDownloadName[MAX_QPATH];    /* the requested file when we were redirected */
	qboolean        downloadRestart;            /* a pak was downloaded: FS_Restart when done */
} clientStatic_t;

extern clientStatic_t cls;


/* the connection to the server, wiped by CL_Disconnect */
typedef struct {
	int             clientNum;
	int             lastPacketSentTime;
	int             lastPacketTime;
	unsigned char   serverAddress[20];          /* netadr_t */
	int             connectTime;
	int             connectPacketCount;
	char            serverMessage[256];
	int             challenge;
	int             checksumFeed;
	int             onlyVisibleClients;
	int             reliableSequence;
	int             reliableAcknowledge;
	char            reliableCommands[65536];    /* [64][1024] */
	int             serverMessageSequence;
	int             serverCommandSequence;
	int             lastExecutedServerCommand;
	char            serverCommands[65536];      /* [64][1024] */
	int             download;                   /* fileHandle_t */
	int             downloadNumber;
	int             downloadBlock;
	int             downloadCount;
	int             downloadSize;
	int             downloadFlags;              /* download behaviour flags sent by the server */
	unsigned char   downloadList[1024];
	qboolean        wwwDlInProgress;            /* a www download is going */
	qboolean        wwwDlAborting;              /* no CL_WWWDownload until the server sends a gamestate */
	char            redirectedList[1024];       /* files downloaded through a redirect since the last FS_ComparePaks */
	char            badChecksumList[1024];      /* files whose www redirect is broken (wrong checksum) */
	char            demoName[64];
	int             demorecording;
	int             demoplaying;
	int             demowaiting;
	int             firstDemoFrameSkipped;
	int             demofile;
	int             timeDemoLog;
	int             timeDemoFrames;
	int             timeDemoStart;
	int             timeDemoPrev;
	int             timeDemoBaseTime;
	netchan_t       netchan;
	netProfileInfo_t *pProf;                    /* out-of-band profile */
} clientConnection_t;

extern clientConnection_t clc;


#endif /* __CL_STATIC_H__ */
