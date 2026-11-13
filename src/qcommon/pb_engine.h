/*
 * pb_engine.h -- the engine side of the PunkBuster glue.
 *
 * The PunkBuster SDK (pbcl / pbsv) loads Even Balance's pbcl.dll and pbsv.dll and
 * passes events to them. These are the SDK entry points the engine calls, and the
 * engine services the SDK calls back (cl_main, sv_main, cvar_cmds, ...).
 */

#ifndef __PB_ENGINE_H__
#define __PB_ENGINE_H__

// events the engine hands to PunkBuster
#define PB_EV_PACKET            13      // a "PB_" connectionless packet
#define PB_EV_CMD               14      // a "pb_" / "pb_sv_" console command

// connection steps PbClientConnecting sees
#define PB_CONNECT_CHALLENGE    1       // the getchallenge packet
#define PB_CONNECT_CONNECT      2       // the connect packet

// client details Pb_Q_client fills in
typedef struct {
	char name[33];
	char guid[33];
	char ip[38];
} pbClientInfo_t;

//
// the SDK's entry points
//
void    PbClientInitialize( void *hInstance );
void    PbServerInitialize( void );
void    PbClientProcessEvents( void );
void    PbServerProcessEvents( void );
void    PbServerForceProcess( void );
void    PbClAddEvent( int event, int datalen, char *data );
void    PbSvAddEvent( int event, int clientIndex, int datalen, char *data );
void    PbClientConnecting( int status, char *pkt, int *size );
char    *PbAuthClient( char *clientAddr, int cl_pb, char *cl_guid );
void    PbPassConnectString( char *fromAddr, char *connectString );
int     PbTrapPreExecCmd( char *cmdtext );
void    PbCaptureConsoleOutput( char *msg, int size );
void    PbClientCompleteCommand( char *buf, int size );
void    PbServerCompleteCommand( char *buf, int size );
void    EnablePbCl( void );
void    DisablePbCl( void );
void    EnablePbSv( void );
void    DisablePbSv( void );

//
// the engine services the SDK calls
//

// cl_console_mp.c
void    PbMsgToScreen( char *prefix, char *msg );
// cl_keys_mp.c
int     PbMaxKeys( void );
// cl_main_mp.c
void    PBget_cl_cdkey( char *buf );
void    CL_SendPbPacket( int datalen, char *data );
char    *PB_Q_Serverinfo( void );
char    *PB_Q_Serveraddr( void );
void    set_cl_punkbuster( char *value );
// cl_ui_mp.c
void    CLUI_SetPbClStatus( int status );
// cvar_cmds.c
void    PBcvar_set( char *var_name, char *value );
int     PbCvarWalk( char **name, char **string, int *flags, char **resetString );
char    *PbCvarValidate( char *buf );
// net_chan_mp.c
void    NET_OutOfBandPbPacket( netsrc_t sock, netadr_t adr, const char *data, int length );
// sv_client_mp.c
void    PB_DropClient( int clientIndex, char *reason );
// sv_init_mp.c
void    set_sv_punkbuster( char *value );
// sv_main_mp.c
int     Pb_Q_maxclients( void );
int     Pb_Q_client( int clientIndex, pbClientInfo_t *info );
int     Pb_Q_stats( int clientIndex, char *buf );
void    SV_SendPbPacket( int datalen, char *data, int clientIndex );
// vm.c
void    *PbDllHandle( char *modName );
// win_net.c
void    Sys_PBSendUdpPacket( char *addr, unsigned short port, int msgSize, char *msg );
// tr_init.c
int     PbGlQuery( int query );

#endif
