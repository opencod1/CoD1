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
	char hostName[MAX_NAME_LENGTH];
	char mapName[MAX_NAME_LENGTH];
	char game[MAX_NAME_LENGTH];
	int netType;
	char gameType[MAX_NAME_LENGTH];     /* a string in CoD, not an int */
	int clients;
	int maxClients;
	int minPing;
	int maxPing;
	int ping;
	qboolean visible;
	int allowAnonymous;
	int password;                       /* CoD addition */
	int pure;
	int friendlyfire;
	int killcam;
	int hardware;
	int mod;
} serverInfo_t;

#define MAX_OTHER_SERVERS       128
#define MAX_GLOBAL_SERVERS      20000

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
	int             realFrametime;
	clientLogo_t    logo;
	int             numlocalservers;
	serverInfo_t    localServers[MAX_OTHER_SERVERS];
	int             numglobalservers;
	serverInfo_t    globalServers[MAX_GLOBAL_SERVERS];
	int             numGlobalServerAddresses;
	serverAddress_t globalServerAddresses[MAX_GLOBAL_SERVERS];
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
	unsigned char   downloadTempName[256];
	unsigned char   downloadName[256];
	int             downloadNumber;
	int             downloadBlock;
	int             downloadCount;
	int             downloadSize;
	unsigned char   downloadList[1024];
	int             downloadRestart;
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
