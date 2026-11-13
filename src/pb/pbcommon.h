/*
 * pbcommon.h
 *
 * PunkBuster SDK interface shared by the engine and the PunkBuster glue
 * (pbcl.cpp, pbsv.cpp): the event and query codes, the calls the engine
 * makes into PunkBuster and the engine services PunkBuster calls back.
 */
#ifndef __PBCOMMON_H__
#define __PBCOMMON_H__

#define PB_Q_MAXRESULTLEN       255

/* events passed to pbcl.dll / pbsv.dll */
#define PB_EV_PACKET            13
#define PB_EV_CMD               14
#define PB_EV_CLIENTCMD         15
#define PB_EV_CONFIG            16
#define PB_EV_CMDCOMPLETION     51
#define PB_EV_ISENABLED         113
#define PB_EV_ISENABLED2        114
#define PB_EV_ENABLE            117
#define PB_EV_DISABLE           118

/* client queries (PbClGameQuery) */
#define PB_Q_CVAR               'g'
#define PB_Q_SERVERINFO         'h'
#define PB_Q_SERVERADDR         'i'
#define PB_Q_KEYBINDING         'j'
#define PB_Q_KEYBINDINGNUM      'k'
#define PB_Q_KEYNAME            'l'
#define PB_Q_CVARSEARCH         'm'
#define PB_Q_CVARFLAGS          'n'
#define PB_Q_CVARDEFAULT        'o'
#define PB_Q_EXEINSTANCE        'p'
#define PB_Q_DLLHANDLE          'q'
#define PB_Q_CVARVALIDATE       's'

/* server queries (PbSvGameQuery) */
#define PB_Q_MAXCLIENTS         'e'
#define PB_Q_CLIENT             'f'
#define PB_Q_STATS              'r'

#ifdef __cplusplus
extern "C" {
#endif

/* client: the engine's calls into PunkBuster */
void PbClientInitialize( void *exeInst );
void PbClientProcessEvents( void );
void PbClientForceProcess( void );
void PbClientConnecting( int status, char *pbuf, int *buflen );
void PbClientCompleteCommand( char *buf, int buflen );
void PbClAddEvent( int event, int datalen, char *data );
int PbTrapPreExecCmd( char *cmdtext );
void PbClientTrapConsole( char *msg, int msglen );
char *PbClientGuid( char *data, int datalen );
char *isPbClEnabled( void );
void EnablePbCl( void );
void DisablePbCl( void );

/* server: the engine's calls into PunkBuster */
void PbServerInitialize( void );
void PbServerProcessEvents( void );
void PbServerForceProcess( void );
void PbServerCompleteCommand( char *buf, int buflen );
void PbSvAddEvent( int event, int clientIndex, int datalen, char *data );
void PbPassClientCommand( int clientIndex, char *cmd, char *args );
void PbPassConnectString( char *fromAddr, char *connectString );
char *PbAuthClient( char *fromAddr, int cl_punkbuster, char *cl_guid );
char *isPbSvEnabled( void );
void EnablePbSv( void );
void DisablePbSv( void );
void PbCaptureConsoleOutput( char *msg, int msglen );

#ifdef __cplusplus
}
#endif

#endif /* __PBCOMMON_H__ */
