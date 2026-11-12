#ifndef __SERVER_H__
#define __SERVER_H__

#include "../qcommon/qcommon.h"
#include "../game/g_public.h"

#define MAX_ENT_CLUSTERS        16

#define FRAMETIME               50      // msec of game time per server frame

// the local client and the three slots behind it; only the first is ever connected
#define MAX_CLIENTS_SP          4

#define MAX_RELIABLE_COMMANDS_SP    256     // reliable command slots, indexed by sequence & 255
#define RELIABLE_COMMAND_BYTES      384     // buffer bytes per slot

#define MAX_SNAPSHOT_ENTITIES_SP    2048

#define CS_SERVERINFO           0
#define CS_SYSTEMINFO           1

typedef enum clientConnectState_e {
	CS_FREE,
	CS_ACTIVE,
} clientConnectState_t;


typedef struct svEntity_t {
	struct worldSector_t *worldSector;
	struct svEntity_t *nextEntityInWorldSector;
	int numClusters;
	int clusternums[MAX_ENT_CLUSTERS];
	int lastCluster;
	int areanum;
	int areanum2;
	int linkcontents;
	float linkmin[2];
	float linkmax[2];
} svEntity_t;

typedef struct server_t {
	serverState_t state;
	int serverId;
	int restartedServerId;
	int timeResidual;
	int reserved[257];
	unsigned short configstrings[MAX_CONFIGSTRINGS];    // script strings
	svEntity_t svEntities[MAX_GENTITIES];

	const char      *entityParsePoint;

	sharedEntity_t       *gentities;
	int gentitySize;
	int num_entities;
	playerState_t   *gameClients;
	int gameClientSize;

	void            *persistentData;    // the game's data kept over a map restart
	int persistentDataSize;
	int checksumFeed;

	// SV_SmoothFrame: cycle counter of the last frame, and the last ten frame and game times
	int smoothLastTime;
	int smoothFrameCount;
	int smoothGameCount;
	int smoothFrameTimes[10];
	int smoothGameTimes[10];

	int numSnapshotEntities;
	int snapshotEntities[MAX_SNAPSHOT_ENTITIES_SP];

	qboolean saveRequested;             // savegame: written by the next SV_Frame
	char saveName[MAX_STRING_CHARS];
	char saveDescription[MAX_STRING_CHARS];
	char saveScreenShotName[MAX_STRING_CHARS];
} server_t;

typedef struct client_t {
	clientConnectState_t state;

	// reliable commands: one buffer, a string pointer and a length per slot
	int reliableCommandBufferSize;
	char            *reliableCommandBuffer;
	char            **reliableCommands;
	int             *reliableCommandLengths;
	char            *reliableCommandBufferPos;

	int reliableSequence;
	int reliableAcknowledge;
	int reliableSent;
	int messageAcknowledge;
	int serverId;
	int gamestateMessageNum;

	usercmd_t lastUsercmd;
	int reserved;
	int lastClientCommand;
	char lastClientCommandString[MAX_STRING_CHARS];
	sharedEntity_t       *gentity;

	int deltaMessage;
	playerState_t ps;               // the snapshot's player state

	netchan_t netchan;
} client_t;

typedef struct serverStatic_t {
	qboolean initialized;
	int snapFlagServerBit;
	client_t        *clients;
	int numSnapshotEntities;
	int nextSnapshotEntities;
	int reserved[10];
} serverStatic_t;

extern server_t sv;                     // local to the server
extern serverStatic_t svs;              // persistent across maps

extern cvar_t   *sv_gameskill;
extern cvar_t   *sv_mapname;
extern cvar_t   *sv_showCommands;
extern cvar_t   *sv_serverid;
extern cvar_t   *sv_killserver;
extern cvar_t   *sv_reloading;
extern cvar_t   *sv_framerate_smoothing;

extern int sv_gameTime;                 // the game's level.time after the last frame
extern qboolean sv_frameStarted;        // SV_PreFrame ran; cleared when the snapshot is sent

//
// sv_ccmds.c
//
void SV_AddOperatorCommands( void );
void SV_RemoveOperatorCommands( void );
qboolean SV_CheckLoadGame( void );

//
// sv_client.c
//
void SV_DirectConnect( netadr_t from );
void SV_SendClientGameState( client_t *client );
void SV_ClientEnterWorld( client_t *client, qboolean restart, qboolean loadgame );
void SV_ExecuteClientCommand( client_t *cl, const char *s );
void SV_ClientThink( client_t *cl, usercmd_t *cmd );
void SV_RunFrame( qboolean newFrame, int smoothTime );
void SV_ExecuteClientMessage( client_t *cl, msg_t *msg );
entityState_t *GetEntityState( int num );

//
// sv_game.c
//
int SV_NumForGentity( sharedEntity_t *ent );
sharedEntity_t *SV_GentityNum( int num );
playerState_t *SV_GameClientNum( int num );
svEntity_t *SV_SvEntityForGentity( sharedEntity_t *gEnt );
sharedEntity_t *SV_GEntityForSvEntity( svEntity_t *svEnt );
int SV_InitGameVM( qboolean restart, qboolean loadgame );
int SV_RestartGameProgs( qboolean loadgame );
void SV_InitGameProgs( qboolean loadgame );
void SV_CheckLoadLevel( qboolean loadgame );
void SV_SetCheckSum( int checksum );
int SV_GameSystemCalls( int *args );

//
// sv_init.c
//
void SV_SetConfigstring( int index, const char *val );
void SV_GetConfigstring( int index, char *buffer, int bufferSize );
const char *SV_GetConfigstringConst( int index );
void SV_InitReliableCommandsForClient( client_t *cl, int commands );
void SV_FreeReliableCommandsForClient( client_t *cl );
const char *SV_GetReliableCommand( client_t *cl, int index );
void SV_AddReliableCommand( client_t *cl, int index, const char *cmd );
void SV_FreeAcknowledgedReliableCommands( client_t *cl );
void SV_Startup( void );
void SV_SetExpectedHunkUsage( const char *mapname );
void SV_ClearServer( void );
void SV_SpawnServer( const char *server, qboolean loadgame );

//
// sv_main.c
//
char *SV_ExpandNewlines( const char *string );
void SV_DumpServerCommands( client_t *client );
void SV_AddServerCommand( client_t *client, const char *cmd );
void QDECL SV_SendServerCommand( client_t *cl, const char *fmt, ... );
void SV_ConnectionlessPacket( netadr_t from, msg_t *msg );
void SV_PreFrame( void );
void SV_SmoothFrame( void );

//
// sv_net_chan.c
//
void SV_Netchan_Transmit( client_t *client, msg_t *msg );
qboolean SV_Netchan_Process( client_t *client, msg_t *msg );

//
// sv_snapshot.c
//
void SV_SendMessageToClient( msg_t *msg, client_t *client );
void SV_SendClientSnapshot( client_t *client );
void SV_SendClientMessages( void );

//
// sv_world.c
//
clipHandle_t SV_ClipHandleForEntity( sharedEntity_t *gent );
void SV_UnlinkEntity( sharedEntity_t *gent );
void SV_LinkEntity( sharedEntity_t *gent );
void SV_ClipMoveToEntity( moveclip_t *clip, svEntity_t *entity );
void SV_PointTraceToEntity( pointtrace_t *clip, svEntity_t *entity );
qboolean SV_ClipSightToEntity( sightclip_t *clip, svEntity_t *entity );
qboolean SV_PointSightTraceToEntity( sightpointtrace_t *clip, svEntity_t *entity );
void SV_Trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentmask, qboolean capsule, qboolean locational, const byte *priorityMap, qboolean staticmodels );
void SV_SightTrace( int *hitOut, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int passOwnerNum, int contentmask, qboolean capsule );
int SV_SightTraceToEntity( const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int entityNum, int contentmask, qboolean capsule );
int SV_PointContents( const vec3_t p, int passEntityNum, int contentmask );

// cm_world.c
void CM_LinkEntity( svEntity_t *ent, const vec3_t absmin, const vec3_t absmax );
void CM_UnlinkEntity( svEntity_t *ent );

#endif
