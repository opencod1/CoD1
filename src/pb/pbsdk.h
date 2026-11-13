/*
 * pbsdk.h
 *
 * The PunkBuster client and server objects (C++): each holds the handle of
 * its PunkBuster DLL, the entry points loaded from it, the game callbacks
 * handed to it and the PunkBuster home directory.
 */
#ifndef __PBSDK_H__
#define __PBSDK_H__

#include <windows.h>
#include "pbcommon.h"

extern "C" {

/* engine services PunkBuster calls back (client) */
void CL_SendPbPacket( int len, char *data );
char *PB_Q_Serverinfo( void );
char *PB_Q_Serveraddr( void );
void PBget_cl_cdkey( char *buf );
void set_cl_punkbuster( char *value );
int PbMaxKeys( void );
void PbMsgToScreen( char *msgPrefix, char *msg );
int PbCvarWalk( char **name, char **string, int *flags, char **resetString );
char *PbCvarValidate( char *buf );
void PBcvar_set( char *name, char *value );
void *PbDllHandle( char *modName );
int PbGlQuery( int query );

/* engine services PunkBuster calls back (server) */
void SV_SendPbPacket( int len, char *data, int clientIndex );
int Pb_Q_maxclients( void );
int Pb_Q_client( int clientIndex, void *info );
int Pb_Q_stats( int clientIndex, char *buf );
void PB_DropClient( int clientIndex, char *reason );
void set_sv_punkbuster( char *value );

/* engine services both sides use */
void Sys_PBSendUdpPacket( char *addr, unsigned short port, int msgSize, char *msg );
void Com_Printf( const char *fmt, ... );
void Cmd_ExecuteString( const char *text );
char *Cvar_VariableString( const char *var_name );
char *Info_ValueForKey( const char *s, const char *key );
char *Key_GetBinding( int keynum );
char *Key_KeynumToString( int keynum, int translate );

}

struct stPbCl;
struct stPbSv;

/* game callbacks handed to the PunkBuster DLLs */
typedef int ( *tdPbGameCommand )( char *cmd, char *data );
typedef char *( *tdPbGameQuery )( int qType, char *qData );
typedef int ( *tdPbGameMsg )( char *msg, int type );
typedef int ( *tdPbSendToServer )( int datalen, char *data );
typedef int ( *tdPbSendToClient )( int datalen, char *data, int clientIndex );
typedef int ( *tdPbSendToAddrPort )( char *addr, unsigned short port, int datalen, char *data );
typedef int ( *tdPbGlQuery )( int query );

/* client DLL entry points */
typedef char *( *tdPbClAddEvent )( stPbCl *pbcl, int event, int datalen, char *data, int retBufLen );
typedef char *( *tdPbClProcessEvents )( stPbCl *pbcl, int forceProcess );
typedef void ( *tdPbClientConnecting )( stPbCl *pbcl, int status, char *pbuf, int *buflen );
typedef int ( *tdPbTrapPreExecCmd )( stPbCl *pbcl, char *cmdtext );
typedef void ( *tdPbClientTrapConsole )( stPbCl *pbcl, char *msg, int msglen );

/* server DLL entry points */
typedef char *( *tdPbSvAddEvent )( stPbSv *pbsv, int event, int clientIndex, int datalen, char *data, int retBufLen );
typedef char *( *tdPbSvProcessEvents )( stPbSv *pbsv, int forceProcess );
typedef void ( *tdPbPassConnectString )( stPbSv *pbsv, char *fromAddr, char *connectString );
typedef char *( *tdPbAuthClient )( stPbSv *pbsv, char *fromAddr, int cl_punkbuster, char *cl_guid );
typedef void ( *tdPbCaptureConsoleOutput )( stPbSv *pbsv, char *msg, int msglen );

struct stPbCl {
	int                     m_ExeId;
	int                     m_ClId;
	HINSTANCE               m_hlib;
	HINSTANCE               m_hAgDll;
	int                     m_ReloadClient;
	char                    m_guid[33];
	char                    m_msgPrefix[32];
	char                    m_homepath[260];
	int                     m_reserved[7];

	tdPbGameCommand         m_GameCommand;
	tdPbGameQuery           m_GameQuery;
	tdPbGameMsg             m_GameMsg;
	tdPbSendToServer        m_SendToServer;
	tdPbClAddEvent          m_AddPbEvent;
	tdPbClProcessEvents     m_ProcessPbEvents;
	tdPbSendToAddrPort      m_SendToAddrPort;
	tdPbGlQuery             m_GlQuery;
	tdPbClientConnecting    m_ClientConnecting;
	tdPbTrapPreExecCmd      m_TrapPreExecCmd;
	tdPbClientTrapConsole   m_ClientTrapConsole;
	stPbSv                  *m_pbsv;

	stPbCl( void );
	~stPbCl( void );
	char *makefn( char *buf, char *fn );
	void getHomePath( void );
	void unloadAgDll( void );
	void clearGameFns( void );
	void setGameFns( void );
	void UnloadClientDll( void );
	char *LoadClientDll( void );
	char *AddPbEvent( int event, int datalen, char *data, int retBufLen );
	char *ProcessPbEvents( int forceProcess );
};

struct stPbSv {
	int                     m_ExeId;
	int                     m_SvId;
	HINSTANCE               m_hlib;
	HINSTANCE               m_hAgDll;
	HINSTANCE               m_hClDll;
	char                    m_msgPrefix[32];
	char                    m_homepath[260];
	int                     m_ReloadServer;

	tdPbGameCommand         m_GameCommand;
	tdPbGameQuery           m_GameQuery;
	tdPbGameMsg             m_GameMsg;
	tdPbSendToClient        m_SendToClient;
	tdPbSvAddEvent          m_AddPbEvent;
	tdPbSvProcessEvents     m_ProcessPbEvents;
	tdPbSendToAddrPort      m_SendToAddrPort;
	tdPbPassConnectString   m_PassConnectString;
	tdPbAuthClient          m_AuthClient;
	tdPbCaptureConsoleOutput m_CaptureConsoleOutput;
	int                     m_ClDllLoaded;

	stPbSv( void );
	~stPbSv( void );
	void getBasePath( char *buf );
	void copyIfNotExists( char *basepath, char *fn );
	void getHomePath( void );
	char *makefn( char *buf, char *fn );
	void unloadAgDll( void );
	void unloadClDll( void );
	void clearGameFns( void );
	void setGameFns( void );
	void UnloadServerDll( void );
	char *LoadServerDll( void );
	char *AddPbEvent( int event, int clientIndex, int datalen, char *data, int retBufLen );
	char *ProcessPbEvents( int forceProcess );
};

extern stPbCl pbcl;
extern stPbSv pbsv;

void setRW( char *fn );

/* the client's game callbacks */
int PbClGameCommand( char *cmd, char *data );
char *PbClGameQuery( int qType, char *qData );
int PbClGameMsg( char *msg, int type );
int PbClSendToServer( int datalen, char *data );
int PbClSendToAddrPort( char *addr, unsigned short port, int datalen, char *data );

/* the server's game callbacks */
int PbSvGameCommand( char *cmd, char *data );
char *PbSvGameQuery( int qType, char *qData );
int PbSvGameMsg( char *msg, int type );
int PbSvSendToClient( int datalen, char *data, int clientIndex );
int PbSvSendToAddrPort( char *addr, unsigned short port, int datalen, char *data );

#endif /* __PBSDK_H__ */
