/*
 * pbcl.cpp
 *
 * PunkBuster client glue: loads pbcl.dll from the PunkBuster home directory
 * (fs_homepath\pb\), installs a downloaded update (pbclnew.dll) first, and
 * passes events, commands and queries between the engine and the client DLL.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <direct.h>
#include <io.h>
#include <sys/stat.h>
#include "pbsdk.h"
#include "pbmd5.h"

stPbCl pbcl;
void *pbExeInst;

/*
=================
stristr

Case-insensitive strstr: the first occurrence of sub in str.
=================
*/
char *stristr( char *str, char *sub )
{
	char lc[2] = "x", uc[2] = "X";
	char *p, *found = NULL;
	int len;

	if ( str == NULL || sub == NULL || *sub == 0 ) {
		return str;
	}
	len = strlen( sub );

	lc[0] = tolower( *sub );
	p = str;
	do {
		p = strstr( p, lc );
		if ( p == NULL ) {
			break;
		}
		if ( !_strnicmp( p, sub, len ) ) {
			found = p;
		}
		p++;
	} while ( found == NULL );

	uc[0] = toupper( *sub );
	if ( lc[0] == uc[0] ) {
		return found;
	}
	p = strstr( str, uc );
	while ( p != NULL ) {
		if ( !_strnicmp( p, sub, len ) ) {
			if ( found != NULL && p >= found ) {
				return found;
			}
			return p;
		}
		p = strstr( p + 1, uc );
	}
	return found;
}

/*
=================
setRW

Makes a file writable so it can be replaced.
=================
*/
void setRW( char *fn )
{
	_chmod( fn, _S_IREAD | _S_IWRITE );
}

/*
=================
stPbCl::getHomePath
=================
*/
void stPbCl::getHomePath( void )
{
	if ( m_GameQuery == NULL ) {
		return;
	}
	m_GameQuery( PB_Q_CVAR, strcpy( m_homepath, "fs_homepath" ) );
	if ( !*m_homepath ) {
		_getcwd( m_homepath, 255 );
	}
	if ( *m_homepath && m_homepath[strlen( m_homepath ) - 1] != '\\' ) {
		strcat( m_homepath, "\\" );
	}
	strcat( m_homepath, "pb\\" );
}

/*
=================
stPbCl::makefn

The full path of a file in the PunkBuster home directory.
=================
*/
char *stPbCl::makefn( char *buf, char *fn )
{
	if ( !*m_homepath ) {
		getHomePath();
	}
	strcpy( buf, m_homepath );
	strcat( buf, fn );
	return buf;
}

/*
=================
stPbCl::unloadAgDll
=================
*/
void stPbCl::unloadAgDll( void )
{
	if ( m_hAgDll != NULL ) {
		FreeLibrary( m_hAgDll );
		m_hAgDll = NULL;
	}
}

/*
=================
stPbCl::clearGameFns
=================
*/
void stPbCl::clearGameFns( void )
{
	m_GameCommand = NULL;
	m_GameQuery = NULL;
	m_GameMsg = NULL;
	m_SendToServer = NULL;
}

/*
=================
stPbCl::setGameFns
=================
*/
void stPbCl::setGameFns( void )
{
	m_GameCommand = PbClGameCommand;
	m_GameQuery = PbClGameQuery;
	m_GameMsg = PbClGameMsg;
	m_SendToServer = PbClSendToServer;
	m_SendToAddrPort = PbClSendToAddrPort;
	m_GlQuery = PbGlQuery;
}

/*
=================
stPbCl::UnloadClientDll
=================
*/
void stPbCl::UnloadClientDll( void )
{
	m_ProcessPbEvents = NULL;
	m_AddPbEvent = NULL;
	m_ClientConnecting = NULL;
	m_TrapPreExecCmd = NULL;
	m_ClientTrapConsole = NULL;
	if ( m_hlib != NULL ) {
		FreeLibrary( m_hlib );
		m_hlib = NULL;
	}
}

/*
=================
stPbCl::LoadClientDll

Returns NULL on success, else an error message.
=================
*/
char *stPbCl::LoadClientDll( void )
{
	char fn[512], fn2[512];
	FILE *f;

	if ( m_hlib != NULL ) {
		return NULL;
	}
	UnloadClientDll();

	// install a downloaded update
	f = fopen( makefn( fn, "pbclnew.dll" ), "rb" );
	if ( f != NULL ) {
		fclose( f );
		setRW( makefn( fn, "pbclold.dll" ) );
		remove( makefn( fn, "pbclold.dll" ) );
		rename( makefn( fn, "pbcl.dll" ), makefn( fn2, "pbclold.dll" ) );
		setRW( makefn( fn, "pbcl.dll" ) );
		remove( makefn( fn, "pbcl.dll" ) );
		rename( makefn( fn, "pbclnew.dll" ), makefn( fn2, "pbcl.dll" ) );
	}

	m_hlib = LoadLibrary( makefn( fn, "pbcl.dll" ) );
	if ( m_hlib == NULL ) {
		return "PB Error: Client DLL Load Failure";
	}
	m_ProcessPbEvents = (tdPbClProcessEvents)GetProcAddress( m_hlib, "ca" );
	m_AddPbEvent = (tdPbClAddEvent)GetProcAddress( m_hlib, "cb" );
	if ( m_ProcessPbEvents == NULL || m_AddPbEvent == NULL ) {
		UnloadClientDll();
		return "PB Error: Client DLL Get Procedure Failure";
	}
	m_ReloadClient = 0;
	return NULL;
}

/*
=================
stPbCl::AddPbEvent
=================
*/
char *stPbCl::AddPbEvent( int event, int datalen, char *data, int retBufLen )
{
	char *res;

	if ( m_GameCommand == NULL ) {
		return NULL;
	}
	if ( m_ReloadClient || m_hlib == NULL ) {
		if ( m_hlib != NULL ) {
			UnloadClientDll();
			return NULL;
		}
		res = LoadClientDll();
		if ( res != NULL ) {
			if ( event == PB_EV_ISENABLED || event == PB_EV_ISENABLED2 ) {
				return NULL;
			}
			return res;
		}
	}
	return m_AddPbEvent( this, event, datalen, data, retBufLen );
}

/*
=================
stPbCl::ProcessPbEvents
=================
*/
char *stPbCl::ProcessPbEvents( int forceProcess )
{
	if ( m_GameCommand == NULL ) {
		return NULL;
	}
	if ( m_hlib == NULL ) {
		if ( m_ReloadClient && LoadClientDll() == NULL ) {
			m_AddPbEvent( this, PB_EV_CONFIG, 0, "", 0 );
		}
		return NULL;
	}
	if ( m_ReloadClient ) {
		UnloadClientDll();
		return NULL;
	}
	return m_ProcessPbEvents( this, forceProcess );
}

/*
=================
stPbCl::stPbCl
=================
*/
stPbCl::stPbCl( void )
{
	memset( this, 0, sizeof( *this ) );
	m_ExeId = 0x264b8ba4;
	strcpy( m_msgPrefix, "PunkBuster Client" );
	m_hAgDll = NULL;
	m_hlib = NULL;
	m_GameCommand = NULL;
	m_GameQuery = NULL;
	m_GameMsg = NULL;
	m_SendToServer = NULL;
	m_ClId = 0;
	m_AddPbEvent = NULL;
	m_ProcessPbEvents = NULL;
	m_SendToAddrPort = NULL;
	m_GlQuery = NULL;
	m_ClientConnecting = NULL;
	m_TrapPreExecCmd = NULL;
	m_ClientTrapConsole = NULL;
	m_ReloadClient = 1;
}

/*
=================
stPbCl::~stPbCl
=================
*/
stPbCl::~stPbCl( void )
{
	UnloadClientDll();
	unloadAgDll();
}

/*
=================
PbClGameCommand

Commands from pbcl.dll.
=================
*/
int PbClGameCommand( char *cmd, char *data )
{
	char *rest;

	rest = data;
	while ( *rest == ' ' ) {
		rest++;
	}
	while ( *rest && *rest != ' ' ) {
		rest++;
	}
	while ( *rest == ' ' ) {
		rest++;
	}

	if ( !_stricmp( cmd, "set_cl_punkbuster" ) ) {
		set_cl_punkbuster( data );
		return 0;
	}
	if ( !_stricmp( cmd, "Cvar_Set" ) ) {
		PBcvar_set( data, rest );
		return 0;
	}
	if ( !_stricmp( cmd, "get_pb_cdkey" ) ) {
		PBget_cl_cdkey( data );
	}
	return 0;
}

/*
=================
PbClGameQuery

Queries from pbcl.dll; the result goes back in qData or as the return value.
=================
*/
char *PbClGameQuery( int qType, char *qData )
{
	char *name, *string, *resetString;
	int flags;
	char *rest;
	int i;

	if ( qData == NULL ) {
		return NULL;
	}
	qData[PB_Q_MAXRESULTLEN] = 0;
	rest = qData;
	while ( *rest && *rest != ' ' ) {
		rest++;
	}
	while ( *rest == ' ' ) {
		rest++;
	}

	switch ( qType ) {
	case PB_Q_CVAR:
		strncpy( qData, Cvar_VariableString( qData ), PB_Q_MAXRESULTLEN );
		return NULL;
	case PB_Q_SERVERINFO:
		strncpy( qData, Info_ValueForKey( PB_Q_Serverinfo(), qData ), PB_Q_MAXRESULTLEN );
		return NULL;
	case PB_Q_SERVERADDR:
		strncpy( qData, PB_Q_Serveraddr(), PB_Q_MAXRESULTLEN );
		return NULL;
	case PB_Q_KEYBINDING:
		for ( i = atoi( qData ) ; i < PbMaxKeys() ; i++ ) {
			if ( stristr( Key_GetBinding( i ), rest ) != NULL ) {
				_itoa( i, qData, 10 );
				return NULL;
			}
		}
		_itoa( -1, qData, 10 );
		return NULL;
	case PB_Q_KEYBINDINGNUM:
		strncpy( qData, Key_GetBinding( atoi( qData ) ), PB_Q_MAXRESULTLEN );
		return NULL;
	case PB_Q_KEYNAME:
		strncpy( qData, Key_KeynumToString( atoi( qData ), 1 ), PB_Q_MAXRESULTLEN );
		return NULL;
	case PB_Q_CVARSEARCH:
		if ( !*qData ) {
			return NULL;
		}
		while ( PbCvarWalk( &name, &string, &flags, &resetString ) ) {
			if ( name != NULL && string != NULL && *name && *string && stristr( string, qData ) != NULL ) {
				strncpy( qData, name, PB_Q_MAXRESULTLEN );
				return NULL;
			}
		}
		break;
	case PB_Q_CVARVALIDATE:
		return PbCvarValidate( qData );
	case PB_Q_CVARFLAGS:
		if ( !PbCvarWalk( &name, &string, &flags, &resetString ) ) {
			return NULL;
		}
		if ( name == NULL ) {
			name = "";
		}
		_itoa( flags, qData, 10 );
		return name;
	case PB_Q_CVARDEFAULT:
		if ( !PbCvarWalk( &name, &string, &flags, &resetString ) ) {
			return NULL;
		}
		if ( name == NULL || string == NULL || resetString == NULL ) {
			name = string = resetString = "";
		}
		if ( !strcmp( string, resetString ) ) {
			*qData = 0;
		} else {
			strncpy( qData + 1, resetString, PB_Q_MAXRESULTLEN - 2 );
			*qData = '"';
			strcat( qData, "\"" );
		}
		return name;
	case PB_Q_EXEINSTANCE:
		return (char *)pbExeInst;
	case PB_Q_DLLHANDLE:
		return (char *)PbDllHandle( qData );
	}
	*qData = 0;
	return NULL;
}

/*
=================
PbClGameMsg

Messages from pbcl.dll: to the console when the prefix asks for no
on-screen notification, else to the screen.
=================
*/
int PbClGameMsg( char *msg, int type )
{
	if ( _strnicmp( pbcl.m_msgPrefix, "[skipnotify]", 12 ) ) {
		PbMsgToScreen( pbcl.m_msgPrefix, msg );
	} else {
		Com_Printf( "%s: %s\n", pbcl.m_msgPrefix + 12, msg );
	}
	return 0;
}

/*
=================
PbClSendToServer
=================
*/
int PbClSendToServer( int datalen, char *data )
{
	CL_SendPbPacket( datalen, data );
	return 0;
}

/*
=================
PbClSendToAddrPort
=================
*/
int PbClSendToAddrPort( char *addr, unsigned short port, int datalen, char *data )
{
	Sys_PBSendUdpPacket( addr, port, datalen, data );
	return 0;
}

/*
=================
PbClAddEvent
=================
*/
extern "C" void PbClAddEvent( int event, int datalen, char *data )
{
	pbcl.AddPbEvent( event, datalen, data, 0 );
}

/*
=================
PbTrapPreExecCmd

Lets pbcl.dll see a command before it is executed; nonzero swallows it.
=================
*/
extern "C" int PbTrapPreExecCmd( char *cmdtext )
{
	if ( pbcl.m_TrapPreExecCmd == NULL ) {
		return 0;
	}
	return pbcl.m_TrapPreExecCmd( &pbcl, cmdtext );
}

/*
=================
PbClientTrapConsole
=================
*/
extern "C" void PbClientTrapConsole( char *msg, int msglen )
{
	if ( pbcl.m_ClientTrapConsole != NULL ) {
		pbcl.m_ClientTrapConsole( &pbcl, msg, msglen );
	}
}

/*
=================
PbClientInitialize
=================
*/
extern "C" void PbClientInitialize( void *exeInst )
{
	pbExeInst = exeInst;
	pbcl.m_pbsv = &pbsv;
	pbcl.setGameFns();
	pbcl.AddPbEvent( PB_EV_CONFIG, 0, "", 0 );
	if ( pbcl.m_hlib == NULL ) {
		set_cl_punkbuster( "0" );
	}
}

/*
=================
PbClientProcessEvents
=================
*/
extern "C" void PbClientProcessEvents( void )
{
	pbcl.ProcessPbEvents( 0 );
}

/*
=================
PbClientForceProcess
=================
*/
extern "C" void PbClientForceProcess( void )
{
	pbcl.ProcessPbEvents( -1 );
}

/*
=================
PbClientConnecting
=================
*/
extern "C" void PbClientConnecting( int status, char *pbuf, int *buflen )
{
	if ( pbcl.m_ClientConnecting != NULL ) {
		pbcl.m_ClientConnecting( &pbcl, status, pbuf, buflen );
	}
}

/*
=================
PbClientCompleteCommand
=================
*/
extern "C" void PbClientCompleteCommand( char *buf, int buflen )
{
	pbcl.AddPbEvent( PB_EV_CMDCOMPLETION, buflen, buf, 0 );
}

/*
=================
PbMd5ToHex

The digest as 32 hex digits.
=================
*/
void PbMd5ToHex( MD5_CTX *mdContext, char *buf )
{
	sprintf( buf, "%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x%02x",
		mdContext->digest[0], mdContext->digest[1], mdContext->digest[2], mdContext->digest[3],
		mdContext->digest[4], mdContext->digest[5], mdContext->digest[6], mdContext->digest[7],
		mdContext->digest[8], mdContext->digest[9], mdContext->digest[10], mdContext->digest[11],
		mdContext->digest[12], mdContext->digest[13], mdContext->digest[14], mdContext->digest[15] );
}

/*
=================
PbClientGuid

The PunkBuster GUID of a key: the hex MD5 of the hex MD5 of the data, each
pass seeded differently.
=================
*/
extern "C" char *PbClientGuid( char *data, int datalen )
{
	MD5_CTX ctx;

	MD5Init( &ctx, 11961507 );
	MD5Update( &ctx, (unsigned char *)data, datalen );
	MD5Final( &ctx );
	PbMd5ToHex( &ctx, pbcl.m_guid );

	MD5Init( &ctx, 334422 );
	MD5Update( &ctx, (unsigned char *)pbcl.m_guid, strlen( pbcl.m_guid ) );
	MD5Final( &ctx );
	PbMd5ToHex( &ctx, pbcl.m_guid );
	return pbcl.m_guid;
}

/*
=================
isPbClEnabled
=================
*/
extern "C" char *isPbClEnabled( void )
{
	return pbcl.AddPbEvent( PB_EV_ISENABLED, 0, NULL, 0 );
}

/*
=================
EnablePbCl
=================
*/
extern "C" void EnablePbCl( void )
{
	pbcl.AddPbEvent( PB_EV_ENABLE, 0, NULL, 0 );
}

/*
=================
DisablePbCl
=================
*/
extern "C" void DisablePbCl( void )
{
	pbcl.AddPbEvent( PB_EV_DISABLE, 0, NULL, 0 );
}
