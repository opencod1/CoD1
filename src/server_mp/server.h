#ifndef __SERVER_H__
#define __SERVER_H__

#include "../qcommon/qcommon.h"
#include "../game_mp/g_public.h"
#include "../client_mp/cl_refapi.h"

#define PROTOCOL_VERSION        6

#define MAX_MASTER_SERVERS      5
#define MAX_ENT_CLUSTERS        16

/* SV_Frame's map-restart guards */
#define SV_TIME_WRAP_LIMIT              0x70000000
#define SV_SNAPSHOT_COUNTER_LIMIT       0x7FFFFFFE
#define SV_CACHED_SNAP_ENTITIES_LIMIT   0x7FFFBFFE
#define SV_CACHED_SNAP_CLIENTS_LIMIT    0x7FFFEFFE
#define SV_ARCHIVED_SNAP_FRAMES_LIMIT   0x7FFFFB4E
#define SV_ARCHIVED_SNAP_BUFFER_LIMIT   0x7DFFFFFE
#define SV_CACHED_SNAP_FRAMES_LIMIT     0x7FFFFDFE

/* sizes of the archived snapshot buffers */
#define SV_CACHED_SNAPSHOT_ENTITIES_BYTES   0x00440000
#define SV_CACHED_SNAPSHOT_CLIENTS_BYTES    0x0212C000
#define SV_ARCHIVED_SNAPSHOT_FRAMES_BYTES   0x00002580
#define SV_ARCHIVED_SNAPSHOT_BUFFER_BYTES   0x02000000
#define SV_CACHED_SNAPSHOT_FRAMES_BYTES     0x00003800

#define CS_SCRIPT_KV_BASE       140
#define CS_SCRIPT_KV_COUNT      64

#define CS_SERVERINFO           0
#define CS_SYSTEMINFO           1

typedef enum clientConnectState_e {
	CS_FREE,
	CS_ZOMBIE,
	CS_CONNECTED,
	CS_PRIMED,
	CS_ACTIVE,
} clientConnectState_t;


typedef struct svEntity_t {
	struct worldSector_t *worldSector;
	struct svEntity_t *nextEntityInWorldSector;
	entityState_t baseline;
	int baselineSvFlags;            /* from gentity->r.svFlags */
	int baselineSingleClient;       /* from gentity->r.singleClient */
	float baselineAbsmin[3];        /* from gentity->r.absmin */
	float baselineAbsmax[3];        /* from gentity->r.absmax */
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
	qboolean restarting;
	int serverId;
	int checksumFeed;
	int timeResidual;
	int nextFrameTime;
	struct cmodel_t *models[256];   /* the inline models */
	char            *configstrings[MAX_CONFIGSTRINGS];
	svEntity_t svEntities[MAX_GENTITIES];

	const char      *entityParsePoint;

	sharedEntity_t       *gentities;
	int gentitySize;
	int num_entities;
	playerState_t   *gameClients;
	int gameClientSize;

	int bpsWindow[MAX_BPS_WINDOW];
	int bpsWindowSteps;
	int bpsTotalBytes;
	int bpsMaxBytes;
	int ubpsWindow[MAX_BPS_WINDOW];
	int ubpsTotalBytes;
	int ubpsMaxBytes;
	float ucompAve;
	int ucompNum;
	char gametype[MAX_QPATH];       /* g_gametype as the map was started, lowercase */
} server_t;

typedef struct clientSnapshot_t {
	playerState_t ps;
	int num_entities;
	int num_clients;
	int first_entity;
	int first_client;
	unsigned int messageSent;
	unsigned int messageAcked;
	int messageSize;
} clientSnapshot_t;

typedef struct reliableCommands_t {
	char command[MAX_STRING_CHARS];
	int cmdTime;
	int cmdType;
} reliableCommands_t;

typedef struct client_t {
	clientConnectState_t state;
	qboolean sendAsActive;
	const char      *dropReason;
	char userinfo[MAX_INFO_STRING];

	reliableCommands_t reliableCommands[MAX_RELIABLE_COMMANDS];
	int reliableSequence;
	int reliableAcknowledge;
	int reliableSent;
	int messageAcknowledge;

	int gamestateMessageNum;
	int challenge;

	usercmd_t lastUsercmd;
	int lastClientCommand;
	char lastClientCommandString[MAX_STRING_CHARS];
	sharedEntity_t       *gentity;
	char name[MAX_NAME_LENGTH];

	char downloadName[MAX_QPATH];
	fileHandle_t download;
	int downloadSize;
	int downloadCount;
	int downloadClientBlock;
	int downloadCurrentBlock;
	int downloadXmitBlock;
	byte            *downloadBlocks[MAX_DOWNLOAD_WINDOW];
	int downloadBlockSize[MAX_DOWNLOAD_WINDOW];
	qboolean downloadEOF;
	int downloadSendTime;

	/* www downloading */
	char downloadURL[MAX_OSPATH];   /* the URL we redirected the client to */
	qboolean wwwOk;                 /* the client's cl_wwwDownload userinfo */
	qboolean downloadingWWW;        /* we have a www download going */
	qboolean clientDownloadingWWW;  /* the client is doing an http download */
	qboolean wwwFallback;           /* the last www download failed: fall back to the regular download */

	int deltaMessage;
	int nextReliableTime;
	int lastPacketTime;
	int lastConnectTime;
	int nextSnapshotTime;
	qboolean rateDelayed;
	int timeoutCount;

	clientSnapshot_t frames[PACKET_BACKUP];
	int ping;
	int rate;
	int snapshotMsec;
	int pureAuthentic;

	netchan_t netchan;

	int guid;

	unsigned short scriptId;
	int bIsTestClient;
	int serverId;
	char PBguid[33];
} client_t;

typedef struct challenge_t {
	netadr_t adr;
	int challenge;
	int time;
	int pingTime;
	int firstTime;
	int firstPing;
	qboolean connected;
	int guid;
	char clientPBguid[33];
} challenge_t;

/* a guid kicked for cheating, refused until banTime has passed */
typedef struct tempBanSlot_s {
	int guid;
	int banTime;
} tempBanSlot_t;

#define MAX_TEMPBANS            16

/* where an archived snapshot is in the archive buffer */
typedef struct archivedSnapshot_s {
	int start;                      /* not wrapped to the buffer size */
	int len;                        /* bytes written for this frame */
} archivedSnapshot_t;

/* an unpacked archived snapshot */
typedef struct cachedSnapshot_s {
	int archivedFrame;              /* number of the archived snapshot */
	int time;                       /* svs.gameTime of the snapshot */
	int num_entities;
	int first_entity;               /* into svs.cachedSnapshotEntities, not wrapped */
	int num_clients;
	int first_client;               /* into svs.cachedSnapshotClients, not wrapped */
	int usesDelta;                  /* a delta itself, so it can't be the base of another */
} cachedSnapshot_t;

typedef struct archivedEntity_s {
	entityState_t s;
	int svFlags;                    /* gentity->r.svFlags */
	int singleClient;               /* gentity->r.singleClient */
	float absmin[3];                /* gentity->r.absmin */
	float absmax[3];                /* gentity->r.absmax */
} archivedEntity_t;


typedef struct cachedClient_s {
	int havePlayerState;            /* ps is valid */
	clientState_t cs;
	playerState_t ps;
} cachedClient_t;

#define SV_NUM_ARCHIVED_SNAPSHOT_FRAMES     1200
#define SV_NUM_CACHED_SNAPSHOT_FRAMES       512
#define SV_NUM_CACHED_SNAPSHOT_ENTITIES     0x4000
#define SV_NUM_CACHED_SNAPSHOT_CLIENTS      4096

typedef struct serverStatic_t {
	qboolean initialized;
	int gameTime;                   /* the game's level time (GAME_RUN_FRAME) */
	int time;
	int snapFlagServerBit;

	client_t        *clients;
	int numSnapshotEntities;
	int numSnapshotClients;
	int nextSnapshotEntities;
	int nextSnapshotClients;

	entityState_t   *snapshotEntities;      /* [numSnapshotEntities] */
	clientState_t   *snapshotClients;       /* [numSnapshotClients] */
	qboolean archiveEnabled;                /* set by SV_EnableArchivedSnapshot */
	int nextArchivedSnapshotFrames;

	archivedSnapshot_t  *archivedSnapshotFrames;
	byte                *archivedSnapshotBuffer;
	int nextArchivedSnapshotBuffer;
	int nextCachedSnapshotEntities;
	int nextCachedSnapshotClients;
	int nextCachedSnapshotFrames;
	archivedEntity_t    *cachedSnapshotEntities;
	cachedClient_t      *cachedSnapshotClients;
	cachedSnapshot_t    *cachedSnapshotFrames;

	int nextHeartbeatTime;
	int nextStatusResponseTime;     /* next status packet to the master server */
	challenge_t challenges[MAX_CHALLENGES];
	netadr_t redirectAddress;
	netadr_t authorizeAddress;
	netProfileInfo_t *pOOBProf;
	tempBanSlot_t tempBans[MAX_TEMPBANS];
} serverStatic_t;

extern server_t sv;                     /* local to the server */
extern serverStatic_t svs;              /* persistent across maps */

extern cvar_t   *sv_mapname;
extern cvar_t   *sv_privateClients;
extern cvar_t   *sv_maxclients;
extern cvar_t   *sv_minPing;
extern cvar_t   *sv_maxPing;
extern cvar_t   *sv_floodProtect;
extern cvar_t   *sv_allowAnonymous;
extern cvar_t   *sv_showCommands;
extern cvar_t   *sv_serverid;
extern cvar_t   *sv_pure;
extern cvar_t   *sv_rconPassword;
extern cvar_t   *sv_privatePassword;
extern cvar_t   *sv_fps;
extern cvar_t   *sv_timeout;
extern cvar_t   *sv_zombietime;
extern cvar_t   *sv_allowDownload;
extern cvar_t   *sv_reconnectlimit;
extern cvar_t   *sv_showloss;
extern cvar_t   *sv_padPackets;
extern cvar_t   *sv_killserver;
extern cvar_t   *sv_onlyVisibleClients;
extern cvar_t   *sv_kickBanTime;
extern cvar_t   *sv_punkbuster;
extern cvar_t   *sv_disableClientConsole;
extern cvar_t   *sv_packet_info;
extern cvar_t   *sv_wwwDownload;
extern cvar_t   *sv_wwwBaseURL;
extern cvar_t   *sv_wwwDlDisconnected;
extern cvar_t   *sv_showAverageBPS;
extern cvar_t   *sv_mapRotation;
extern cvar_t   *sv_mapRotationCurrent;

extern int sv_rollingServerId;
extern int sv_rconLastTime;               /* time of the last rcon packet */

void Scr_SetLoading( int bLoading );

const char *SV_GetMapBaseName( const char *mapname );
qboolean SV_MapExists( const char *name );
void SV_SetConfigstring( unsigned int index, const char *val );
void SV_GetConfigstring( unsigned int index, char *buffer, int bufferSize );
const char *SV_GetConfigstringConst( int start, const char *key, int max );
void SV_SetUserinfo( int index, const char *userinfo );
void SV_GetUserinfo( int index, char *buffer, int bufferSize );
void SV_CreateBaseline( void );
void SV_BoundMaxClients( int minimum );
void SV_Startup( void );
void SV_ChangeMaxClients( void );
void SV_SetExpectedHunkUsage( const char *mapname );
void SV_ClearServer( void );
void SV_EnableArchivedSnapshot( qboolean enable );
void SV_InitArchivedSnapshot( void );
void SV_InitCvar( void );
void SV_FreeArchivedSnapshot( void );
void SV_SpawnServer( const char *server );
void SV_FinalMessage( const char *message );
void SV_FreeClient( client_t *cl );
void SV_FreeClients( void );

char *SV_ExpandNewlines( const char *string );
qboolean SV_IsFirstTokenEqual( const char *a, const char *b );
int SV_CanReplaceServerCommand( client_t *client, const char *cmd );
void SV_CullIgnorableServerCommands( client_t *client );
void SV_AddServerCommand( client_t *client, int isReliable, const char *cmd );
void QDECL SV_SendServerCommand( client_t *client, int isReliable, const char *fmt, ... );
const netadr_t *SV_MasterAddress( void );
void SV_MasterHeartbeat( const char *hbname );
void SV_MasterGameCompleteStatus( void );
void SV_MasterShutdown( void );
int SV_GetClientScore( client_t *client );
void SV_FlushRedirect( char *outputbuf );
void SV_ConnectionlessPacket( netadr_t from, msg_t *msg );
void SV_CalcPings( void );
void SV_FreeClientScriptId( client_t *client );
void SV_CheckTimeouts( void );
qboolean SV_CheckPaused( void );
void SV_RunFrame( void );
void SV_BotUserMove( client_t *client );
void SV_UpdateBots( void );

void SV_AddOperatorCommands( void );
void SV_RemoveOperatorCommands( void );
void SV_BanGuidBriefly( int guid );
void SV_BanClient( client_t *cl );
void SV_UnbanClient( const char *name );
qboolean SV_IsBannedGuid( int guid );
qboolean SV_IsTempBannedGuid( int guid );
void SV_DropClient( client_t *drop, const char *reason );
void SV_ClientThink( client_t *cl, usercmd_t *cmd );
void SV_ExecuteClientMessage( client_t *cl, msg_t *msg );
qboolean SV_ClientCommand( msg_t *msg, client_t *cl );
void SV_UserMove( qboolean delta, client_t *cl, msg_t *msg );
void SV_SendClientGameState( client_t *client );
void SV_ClientEnterWorld( client_t *cl, usercmd_t *cmd );
void SV_SendClientMessages( void );
void SV_SendClientSnapshot( client_t *client );
void SV_ArchiveSnapshot( void );
/* matchState is the GAME_GET_SAVE_PERSIST result from before the map load */
void SV_InitGameVM( qboolean restart, int matchState );
void SV_InitGameProgs( int matchState );
void SVC_Status( netadr_t from );
void SVC_GameCompleteStatus( netadr_t from );
void SVC_Info( netadr_t from );
void SVC_RemoteCommand( netadr_t from, msg_t *msg );
void SV_GetChallenge( netadr_t from );
void SV_AuthorizeRequest( netadr_t from, int challenge );
void SV_DirectConnect( netadr_t from );
void SV_AuthorizeIpPacket( netadr_t from );
void SV_Netchan_Decode( client_t *client, byte *data, int len );

int SV_GameSystemCalls( int *parms );
void NET_Sleep( int msec );
void CL_MapLoading( void );
void CIN_StopCinematic( int handle );
void Com_LoadSoundAliases( const char *name, int localized );
const char *FS_LoadedPakChecksums( void );
const char *FS_ReferencedPakChecksums( void );
void Info_SetValueForKey_Big( char *s, const char *key, const char *value );

/* cm_world.c */
void CM_LinkEntity( svEntity_t *ent, const vec3_t absmin, const vec3_t absmax );
void CM_UnlinkEntity( svEntity_t *ent );

/* sv_game_mp.c */
sharedEntity_t *SV_GEntityForSvEntity( svEntity_t *svEnt );

/* sv_world_mp.c */
void SV_ClipMoveToEntity( moveclip_t *clip, svEntity_t *entity );
qboolean SV_ClipSightToEntity( sightclip_t *clip, svEntity_t *entity );
void SV_PointTraceToEntity( pointtrace_t *clip, svEntity_t *entity );
qboolean SV_PointSightTraceToEntity( sightpointtrace_t *clip, svEntity_t *entity );

/* com_math.c */
float *MatrixTransformVector( const vec3_t in, float m[9], vec3_t out );

/* sv_client_mp.c */
int SV_AddTestClient( void );
void SV_FreeClientScriptPers( void );
void SV_WriteDownloadToClient( client_t *cl, msg_t *msg );

/* sv_game_mp.c */
sharedEntity_t *SV_GentityNum( int num );
playerState_t *SV_GameClientNum( int clientNum );
svEntity_t *SV_SvEntityForGentity( sharedEntity_t *gent );
void SV_RestartGameProgs( int matchState );

/* sv_init_mp.c */
const char *SV_GetConfigstringConstPtr( int index );

/* sv_net_chan_mp.c */
void SV_Netchan_AddOOBProfilePacket( int iSize );
void SV_Netchan_Encode( client_t *client, byte *data, int length );
void SV_Netchan_TransmitNextFragment( netchan_t *chan );
void SV_Netchan_Transmit( client_t *client, byte *data, int length );

/* sv_snapshot_mp.c */
int SV_GetClientArchiveTime( int clientNum );
void SV_SendMessageToClient( msg_t *msg, client_t *client );
void SV_UpdateServerCommandsToClient( client_t *client, msg_t *msg );

/* sv_world_mp.c */
clipHandle_t SV_ClipHandleForEntity( sharedEntity_t *gent );
int SV_PointContents( const vec3_t p, int passEntityNum, int contentmask );
int SV_SightTraceToEntity( const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int entityNum, int contentmask, qboolean capsule );
void SV_LinkEntity( sharedEntity_t *gent );
void SV_SightTrace( int *hitOut, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int passOwnerNum, int contentmask, qboolean capsule );
void SV_Trace( trace_t *results, const vec3_t start, const vec3_t mins, const vec3_t maxs, const vec3_t end, int passEntityNum, int contentmask, qboolean capsule, qboolean locational, const byte *priorityMap, qboolean staticmodels );
void SV_UnlinkEntity( sharedEntity_t *gent );

#endif
