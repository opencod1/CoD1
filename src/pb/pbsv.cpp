/*
 * pbsv.cpp
 *
 * PunkBuster server glue: loads pbsv.dll from the PunkBuster home directory
 * (copying the PunkBuster DLLs there from fs_basepath\pb\ the first time),
 * installs a downloaded update (pbsvnew.dll) first, and passes events,
 * commands and queries between the engine and the server DLL.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <direct.h>
#include <io.h>
#include <sys/stat.h>
#include "pbsdk.h"

stPbSv pbsv;
char *ConCapBuf;
int ConCapBufLen;

/*
=================
pbCopyFile

Copies a file of up to maxsize bytes (0: any size); returns nonzero on success.
=================
*/
int pbCopyFile( char *src, int maxsize, char *dest )
{
	FILE *in, *out;
	int len, read, written;
	char *buf;
	int ret;

	in = fopen( src, "rb" );
	ret = 0;
	if ( in != NULL ) {
		out = fopen( dest, "wb" );
		if ( out != NULL ) {
			fseek( in, 0, SEEK_END );
			len = ftell( in );
			if ( len > 0 && ( maxsize == 0 || len < maxsize ) ) {
				buf = new char[len];
				if ( buf != NULL ) {
					fseek( in, 0, SEEK_SET );
					read = fread( buf, 1, len, in );
					written = fwrite( buf, 1, read, out );
					delete buf;
					if ( written == len ) {
						ret = 1;
					}
				}
			}
			fclose( out );
		}
		fclose( in );
	}
	return ret;
}

/*
=================
stPbSv::getBasePath
=================
*/
void stPbSv::getBasePath( char *buf )
{
	if ( m_GameQuery == NULL ) {
		return;
	}
	m_GameQuery( PB_Q_CVAR, strcpy( buf, "fs_basepath" ) );
}

/*
=================
stPbSv::copyIfNotExists

Copies a PunkBuster file from basepath to the home directory unless it is there.
=================
*/
void stPbSv::copyIfNotExists( char *basepath, char *fn )
{
	char dest[512], src[512];
	FILE *f;

	strcpy( dest, m_homepath );
	strcat( dest, fn );
	f = fopen( dest, "rb" );
	if ( f != NULL ) {
		fclose( f );
		return;
	}
	strcpy( src, basepath );
	strcat( src, fn );
	pbCopyFile( src, 0, dest );

}

/*
=================
stPbSv::getHomePath
=================
*/
void stPbSv::getHomePath( void )
{
	if ( m_GameQuery == NULL ) {
		return;
	}
	m_GameQuery( PB_Q_CVAR, strcpy( m_homepath, "fs_homepath" ) );
	if ( !*m_homepath ) {
		_getcwd( m_homepath, 251 );
	}
	if ( *m_homepath && m_homepath[strlen( m_homepath ) - 1] != '\\' ) {
		strcat( m_homepath, "\\" );
	}
	strcat( m_homepath, "pb\\" );
}

/*
=================
stPbSv::makefn

The full path of a file in the PunkBuster home directory. The first call
creates the home directory and copies the PunkBuster DLLs into it when it
is not fs_basepath\pb\.
=================
*/
char *stPbSv::makefn( char *buf, char *fn )
{
	char basepath[260];

	if ( !*m_homepath ) {
		getHomePath();
		getBasePath( basepath );
		if ( basepath[strlen( basepath ) - 1] != '\\' ) {
			strcat( basepath, "\\" );
		}
		strcat( basepath, "pb\\" );
		if ( _stricmp( basepath, m_homepath ) && *basepath && *m_homepath ) {
			_mkdir( m_homepath );
			copyIfNotExists( basepath, "pbsv.dll" );
			copyIfNotExists( basepath, "pbcl.dll" );
			copyIfNotExists( basepath, "pbag.dll" );
		}
	}
	strcpy( buf, m_homepath );
	strcat( buf, fn );
	return buf;
}

/*
=================
stPbSv::unloadAgDll
=================
*/
void stPbSv::unloadAgDll( void )
{
	if ( m_hAgDll != NULL ) {
		FreeLibrary( m_hAgDll );
	}
	m_hAgDll = NULL;
}

/*
=================
stPbSv::unloadClDll
=================
*/
void stPbSv::unloadClDll( void )
{
	m_ClDllLoaded = 0;
	if ( m_hClDll != NULL ) {
		FreeLibrary( m_hClDll );
	}
	m_hClDll = NULL;
}

/*
=================
stPbSv::clearGameFns
=================
*/
void stPbSv::clearGameFns( void )
{
	m_GameCommand = NULL;
	m_GameQuery = NULL;
	m_GameMsg = NULL;
	m_SendToClient = NULL;
}

/*
=================
stPbSv::setGameFns
=================
*/
void stPbSv::setGameFns( void )
{
	m_GameCommand = PbSvGameCommand;
	m_GameQuery = PbSvGameQuery;
	m_GameMsg = PbSvGameMsg;
	m_SendToClient = PbSvSendToClient;
	m_SendToAddrPort = PbSvSendToAddrPort;
}

/*
=================
stPbSv::UnloadServerDll
=================
*/
void stPbSv::UnloadServerDll( void )
{
	m_SvId = 0;
	m_ProcessPbEvents = NULL;
	m_AddPbEvent = NULL;
	m_PassConnectString = NULL;
	m_AuthClient = NULL;
	m_CaptureConsoleOutput = NULL;
	if ( m_hlib != NULL ) {
		FreeLibrary( m_hlib );
	}
	m_hlib = NULL;
}

/*
=================
stPbSv::LoadServerDll

Returns NULL on success, else an error message.
=================
*/
char *stPbSv::LoadServerDll( void )
{
	char fn[512], fn2[512];
	char *loadFailure = "PB Error: Server DLL Load Failure";
	FILE *f;

	if ( m_hlib != NULL ) {
		return NULL;
	}
	UnloadServerDll();

	// install a downloaded update
	f = fopen( makefn( fn, "pbsvnew.dll" ), "rb" );
	if ( f != NULL ) {
		fclose( f );
		setRW( makefn( fn, "pbsvold.dll" ) );
		remove( makefn( fn, "pbsvold.dll" ) );
		rename( makefn( fn, "pbsv.dll" ), makefn( fn2, "pbsvold.dll" ) );
		setRW( makefn( fn, "pbsv.dll" ) );
		remove( makefn( fn, "pbsv.dll" ) );
		rename( makefn( fn, "pbsvnew.dll" ), makefn( fn2, "pbsv.dll" ) );
	}

	m_hlib = LoadLibrary( makefn( fn, "pbsv.dll" ) );
	if ( m_hlib == NULL ) {
		return loadFailure;
	}
	m_ProcessPbEvents = (tdPbSvProcessEvents)GetProcAddress( m_hlib, "sa" );
	m_AddPbEvent = (tdPbSvAddEvent)GetProcAddress( m_hlib, "sb" );
	if ( m_ProcessPbEvents == NULL || m_AddPbEvent == NULL ) {
		UnloadServerDll();
		return "PB Error: Server DLL Get Procedure Failure";
	}
	m_ReloadServer = 0;
	return NULL;
}

/*
=================
stPbSv::AddPbEvent
=================
*/
char *stPbSv::AddPbEvent( int event, int clientIndex, int datalen, char *data, int retBufLen )
{
	char *res;

	if ( m_GameCommand == NULL ) {
		return NULL;
	}
	if ( m_ReloadServer || m_hlib == NULL ) {
		if ( m_hlib != NULL ) {
			UnloadServerDll();
			return NULL;
		}
		res = LoadServerDll();
		if ( res != NULL ) {
			if ( event == PB_EV_ISENABLED || event == PB_EV_ISENABLED2 ) {
				return NULL;
			}
			return res;
		}
	}
	return m_AddPbEvent( this, event, clientIndex, datalen, data, retBufLen );
}

/*
=================
stPbSv::ProcessPbEvents
=================
*/
char *stPbSv::ProcessPbEvents( int forceProcess )
{
	if ( m_GameCommand == NULL ) {
		return NULL;
	}
	if ( m_hlib == NULL ) {
		if ( m_ReloadServer && LoadServerDll() == NULL ) {
			m_AddPbEvent( this, PB_EV_CONFIG, -1, 0, "", 0 );
		}
		return NULL;
	}
	if ( m_ReloadServer ) {
		UnloadServerDll();
		return NULL;
	}
	return m_ProcessPbEvents( this, forceProcess );
}

/*
=================
stPbSv::stPbSv
=================
*/
stPbSv::stPbSv( void )
{
	m_ExeId = 0x357afe19;
	strcpy( m_msgPrefix, "PunkBuster Server" );
	m_hlib = NULL;
	m_ReloadServer = 1;
	m_GameCommand = NULL;
	m_GameQuery = NULL;
	m_GameMsg = NULL;
	m_SendToClient = NULL;
	m_SvId = 0;
	m_AddPbEvent = NULL;
	m_ProcessPbEvents = NULL;
	m_SendToAddrPort = NULL;
	m_PassConnectString = NULL;
	m_AuthClient = NULL;
	m_CaptureConsoleOutput = NULL;
}

/*
=================
stPbSv::~stPbSv
=================
*/
stPbSv::~stPbSv( void )
{
	UnloadServerDll();
	unloadAgDll();
	unloadClDll();
}

/*
=================
PbSvAddEvent
=================
*/
extern "C" void PbSvAddEvent( int event, int clientIndex, int datalen, char *data )
{
	pbsv.AddPbEvent( event, clientIndex, datalen, data, 0 );
}

/*
=================
PbPassClientCommand

A client's command and its arguments, as one line.
=================
*/
extern "C" void PbPassClientCommand( int clientIndex, char *cmd, char *args )
{
	char buf[2050];

	if ( strlen( cmd ) + strlen( args ) > 2048 ) {
		return;
	}
	strcpy( buf, cmd );
	strcat( buf, " " );
	strcat( buf, args );
	pbsv.AddPbEvent( PB_EV_CLIENTCMD, clientIndex, strlen( buf ), buf, 0 );
}

/*
=================
PbServerInitialize
=================
*/
extern "C" void PbServerInitialize( void )
{
	pbsv.setGameFns();
	pbsv.AddPbEvent( PB_EV_CONFIG, -1, 0, "", 0 );
	if ( pbsv.m_AddPbEvent == NULL ) {
		set_sv_punkbuster( "0" );
	}
}

/*
=================
PbServerProcessEvents
=================
*/
extern "C" void PbServerProcessEvents( void )
{
	pbsv.ProcessPbEvents( 0 );
}

/*
=================
PbServerForceProcess
=================
*/
extern "C" void PbServerForceProcess( void )
{
	pbsv.ProcessPbEvents( -1 );
}

/*
=================
PbServerCompleteCommand
=================
*/
extern "C" void PbServerCompleteCommand( char *buf, int buflen )
{
	pbsv.AddPbEvent( PB_EV_CMDCOMPLETION, -1, buflen, buf, 0 );
}

/*
=================
PbPassConnectString
=================
*/
extern "C" void PbPassConnectString( char *fromAddr, char *connectString )
{
	if ( pbsv.m_PassConnectString != NULL ) {
		pbsv.m_PassConnectString( &pbsv, fromAddr, connectString );
	}
}

/*
=================
PbAuthClient
=================
*/
extern "C" char *PbAuthClient( char *fromAddr, int cl_punkbuster, char *cl_guid )
{
	if ( pbsv.m_AuthClient == NULL ) {
		return NULL;
	}
	return pbsv.m_AuthClient( &pbsv, fromAddr, cl_punkbuster, cl_guid );
}

/*
=================
isPbSvEnabled
=================
*/
extern "C" char *isPbSvEnabled( void )
{
	return pbsv.AddPbEvent( PB_EV_ISENABLED, -1, 0, NULL, 0 );
}

/*
=================
EnablePbSv
=================
*/
extern "C" void EnablePbSv( void )
{
	pbsv.AddPbEvent( PB_EV_ENABLE, -1, 0, NULL, 0 );
}

/*
=================
DisablePbSv
=================
*/
extern "C" void DisablePbSv( void )
{
	pbsv.AddPbEvent( PB_EV_DISABLE, -1, 0, NULL, 0 );
}

/*
=================
PbCaptureConsoleOutput

Console output for the client and server DLLs, and for the capture buffer
pbsv.dll hands over while it runs a command.
=================
*/
extern "C" void PbCaptureConsoleOutput( char *msg, int msglen )
{
	int len;

	PbClientTrapConsole( msg, msglen );
	if ( pbsv.m_CaptureConsoleOutput != NULL ) {
		pbsv.m_CaptureConsoleOutput( &pbsv, msg, msglen );
	}
	if ( ConCapBuf == NULL ) {
		return;
	}
	len = strlen( ConCapBuf );
	if ( len + (int)strlen( msg ) < ConCapBufLen ) {
		strcpy( ConCapBuf + len, msg );
	}
}

/*
=================
PbSvGameCommand

Commands from pbsv.dll.
=================
*/
int PbSvGameCommand( char *cmd, char *data )
{
	char *rest, *end, c;
	int pbCmd;

	if ( !_stricmp( cmd, "set_sv_punkbuster" ) ) {
		set_sv_punkbuster( data );
	} else if ( !_stricmp( cmd, "ConCapBufLen" ) ) {
		ConCapBufLen = (int)data;
	} else if ( !_stricmp( cmd, "ConCapBuf" ) ) {
		ConCapBuf = data;
	} else if ( !_stricmp( cmd, "Cmd_Exec" ) ) {
		pbCmd = !_strnicmp( data, "pb_", 3 );
		Cmd_ExecuteString( data );
		if ( pbCmd ) {
			PbServerForceProcess();
		}
	} else {
		rest = data;
		while ( *rest == ' ' ) {
			rest++;
		}
		while ( *rest && *rest != ' ' ) {
			rest++;
		}
		end = rest;
		while ( *rest == ' ' ) {
			rest++;
		}

		if ( !_stricmp( cmd, "DropClient" ) ) {
			PB_DropClient( atoi( data ), rest );
		} else if ( !_stricmp( cmd, "Cvar_Set" ) ) {
			c = *end;
			*end = 0;
			PBcvar_set( data, rest );
			*end = c;
		}
	}
	return 0;
}

/*
=================
PbSvGameQuery

Queries from pbsv.dll; the result goes back in qData.
=================
*/
char *PbSvGameQuery( int qType, char *qData )
{
	qData[PB_Q_MAXRESULTLEN] = 0;
	switch ( qType ) {
	case PB_Q_MAXCLIENTS:
		_itoa( Pb_Q_maxclients(), qData, 10 );
		break;
	case PB_Q_CLIENT:
		if ( !Pb_Q_client( atoi( qData ), qData ) ) {
			return "PB Error: Query Failed";
		}
		break;
	case PB_Q_CVAR:
		strncpy( qData, Cvar_VariableString( qData ), PB_Q_MAXRESULTLEN );
		break;
	case PB_Q_STATS:
		if ( !Pb_Q_stats( atoi( qData ), qData ) ) {
			return "PB Error: Query Failed";
		}
		break;
	}
	return NULL;
}

/*
=================
PbSvGameMsg
=================
*/
int PbSvGameMsg( char *msg, int type )
{
	if ( _strnicmp( pbsv.m_msgPrefix, "[skipnotify]", 12 ) ) {
		PbMsgToScreen( pbsv.m_msgPrefix, msg );
	} else {
		Com_Printf( "%s: %s\n", pbsv.m_msgPrefix + 12, msg );
	}
	return 0;
}

/*
=================
PbSvSendToClient
=================
*/
int PbSvSendToClient( int datalen, char *data, int clientIndex )
{
	SV_SendPbPacket( datalen, data, clientIndex );
	return 0;
}

/*
=================
PbSvSendToAddrPort
=================
*/
int PbSvSendToAddrPort( char *addr, unsigned short port, int datalen, char *data )
{
	Sys_PBSendUdpPacket( addr, port, datalen, data );
	return 0;
}
