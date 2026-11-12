/*
 * cl_static.h -- clientStatic_t, the client state that survives map
 * changes, and clientConnection_t, the connection to the local server.
 *
 * Exe only: the DLLs never include it.
 */
#ifndef __CL_STATIC_H__
#define __CL_STATIC_H__

#include "../cgame/tr_types.h"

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
	byte            serverToggle;               /* tags the server's strings and lines, flipped by a server flush */
} clientDebug_t;

typedef struct {
	connstate_t     state;                      /* connection status */
	int             keyCatchers;                /* bit flags */
	qboolean        cddialog;                   /* bring up the cd needed dialog next frame */
	qboolean        endgamemenu;                /* bring up the end game menu next frame */

	char            servername[MAX_OSPATH];     /* name of server from original connect */

	/* when the server clears the hunk, all of these must be restarted */
	qboolean        rendererStarted;
	qboolean        soundStarted;
	qboolean        uiStarted;

	int             framecount;
	int             frametime;                  /* msec since last frame */
	int             timeResidual;               /* the local server's msec toward its next frame */

	int             realtime;                   /* ignores pause */
	int             realFrametime;              /* ignoring pause, so console always works */

	clientLogo_t    logo;

	/* rendering info */
	glconfig_t      glconfig;
	qhandle_t       whiteShader;
	qhandle_t       consoleShader;

	clientDebug_t   debug;
} clientStatic_t;

extern clientStatic_t cls;


#define MAX_RELIABLE_COMMANDS_SP    256     /* reliable command slots, indexed by sequence & 255 */

/* the connection to the local server, cleared along with cl */
typedef struct {
	int             lastPacketTime;             /* for timeouts */

	netadr_t        serverAddress;
	byte            reserved[0x104];

	/* these are our reliable messages that go to the server */
	int             reliableSequence;
	int             reliableAcknowledge;        /* the last one the server has executed */
	char            reliableCommands[MAX_RELIABLE_COMMANDS_SP][MAX_STRING_CHARS];

	/* server message (unreliable) and command (reliable) sequence */
	/* numbers are NOT cleared at level changes, but continue to */
	/* increase as long as the connection is valid */

	/* message sequence is used by both the network layer and the */
	/* delta compression layer */
	int             serverMessageSequence;

	/* reliable messages received from server */
	int             serverCommandSequence;
	int             lastExecutedServerCommand;  /* last server command grabbed or executed with CL_GetServerCommand */
	char            serverCommands[MAX_RELIABLE_COMMANDS_SP][MAX_STRING_CHARS];

	netchan_t       netchan;
} clientConnection_t;

extern clientConnection_t clc;


#endif /* __CL_STATIC_H__ */
