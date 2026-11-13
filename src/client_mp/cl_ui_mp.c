#include "../qcommon/qcommon.h"
#include "cl_local.h"
#include "../qcommon/pb_engine.h"
#include "../botlib/l_script.h"
#include "cl_vm.h"
#include "../universal/com_sndalias.h"

vm_t    *uivm = NULL;

#define AS_LOCAL            0
#define AS_GLOBAL           1
#define AS_FAVORITES        2

void GetClientState( uiClientState_t *state ) {
	state->connectPacketCount = clc.connectPacketCount;
	state->connState          = cls.state;
	Q_strncpyz( state->servername, cls.servername, sizeof( state->servername ) );
	Q_strncpyz( state->updateInfoString, cls.updateInfoString, sizeof( state->updateInfoString ) );
	Q_strncpyz( state->messageString, clc.serverMessage, sizeof( state->messageString ) );
	state->clientNum = cl.snap.ps.clientNum;
}

/* servercache.dat: a version, the global and favorite counts, a byte-count guard,
 * then the global and favorite server records. */
#define SERVERCACHE_VERSION             1

static qboolean LAN_LoadCachedServersInternal( fileHandle_t f ) {
	int version;
	int size;

	if ( FS_Read( &version, 4, f ) != 4 )
		return qfalse;
	else if ( version != SERVERCACHE_VERSION )
		return qfalse;
	else if ( FS_Read( &cls.numglobalservers, 4, f ) != 4 )
		return qfalse;
	else if ( (unsigned)cls.numglobalservers >= MAX_GLOBAL_SERVERS )
		return qfalse;
	else if ( FS_Read( &cls.numfavoriteservers, 4, f ) != 4 )
		return qfalse;
	else if ( (unsigned)cls.numfavoriteservers >= MAX_OTHER_SERVERS )
		return qfalse;
	else if ( FS_Read( &size, 4, f ) != 4 )
		return qfalse;
	else if ( size != sizeof( cls.globalServers ) + sizeof( cls.favoriteServers ) )
		return qfalse;
	else if ( FS_Read( cls.globalServers, sizeof( cls.globalServers ), f ) != sizeof( cls.globalServers ) )
		return qfalse;
	else
		return FS_Read( cls.favoriteServers, sizeof( cls.favoriteServers ), f ) == sizeof( cls.favoriteServers );
}

void LAN_LoadCachedServers( void ) {
	fileHandle_t f;
	qboolean     loaded;

	if ( FS_SV_FOpenFileRead( "servercache.dat", &f ) ) {
		loaded = LAN_LoadCachedServersInternal( f );
		FS_FCloseFile( f );
		if ( loaded ) {
			qsort( cls.globalServers, cls.numglobalservers, sizeof( cls.globalServers[0] ), CL_CompareAdrSigned );
			return;
		}
	}
	cls.numglobalservers = 0;
	cls.numfavoriteservers = 0;
}

void LAN_SaveServersToCache( void ) {
	fileHandle_t f;
	int          version;
	int          size;
	int          i;

	f = FS_SV_FOpenFileWrite( "servercache.dat" );
	version = SERVERCACHE_VERSION;
	FS_Write( &version, 4, f );

	/* drop the servers that stopped answering, and duplicates */
	for ( i = cls.numglobalservers - 1; i >= 0; i-- ) {
		if ( cls.globalServers[i].requestCount >= MAX_SERVER_REQUESTS
			|| ( i && !NET_CompareAdrSigned( &cls.globalServers[i].adr, &cls.globalServers[i - 1].adr ) ) ) {
			cls.numglobalservers--;
			cls.globalServers[i] = cls.globalServers[cls.numglobalservers];
		} else if ( !i )
			break;   /* the first entry has nothing before it to compare */
	}
	qsort( cls.globalServers, cls.numglobalservers, sizeof( cls.globalServers[0] ), CL_CompareAdrSigned );

	FS_Write( &cls.numglobalservers, 4, f );
	FS_Write( &cls.numfavoriteservers, 4, f );
	size = sizeof( cls.globalServers ) + sizeof( cls.favoriteServers );
	FS_Write( &size, 4, f );
	FS_Write( cls.globalServers, sizeof( cls.globalServers ), f );
	FS_Write( cls.favoriteServers, sizeof( cls.favoriteServers ), f );
	FS_FCloseFile( f );
}

void LAN_ResetPings( int source ) {
	serverInfo_t *servers;
	int           count;
	int           i;

	switch ( source ) {
		case AS_LOCAL:
			servers = cls.localServers;
			count   = MAX_OTHER_SERVERS;
			break;
		case AS_GLOBAL:
			servers = cls.globalServers;
			count   = cls.numglobalservers;
			break;
		case AS_FAVORITES:
			servers = cls.favoriteServers;
			count   = MAX_OTHER_SERVERS;
			break;
		default:
			return;
	}

	for ( i = 0; i < count; i++ )
		servers[i].ping = -1;
}

int LAN_AddServer( int source, char *name, char *address ) {
	int           max, *count, i;
	netadr_t      adr;
	serverInfo_t *servers;

	servers = NULL;
	max     = MAX_OTHER_SERVERS;
	count   = NULL;
	switch ( source ) {
		case AS_LOCAL:
			count   = &cls.numlocalservers;
			servers = cls.localServers;
			break;
		case AS_GLOBAL:
			max     = MAX_GLOBAL_SERVERS;
			count   = &cls.numglobalservers;
			servers = cls.globalServers;
			break;
		case AS_FAVORITES:
			count   = &cls.numfavoriteservers;
			servers = cls.favoriteServers;
			break;
	}

	if ( servers && *count < max ) {
		if ( !NET_StringToAdr( address, &adr ) )
			return -2;

		for ( i = 0; i < *count; i++ ) {
			if ( NET_CompareAdr( servers[i].adr, adr ) )
				break;
		}
		if ( i >= *count ) {
			servers[*count].adr = adr;
			Q_strncpyz( servers[*count].hostName, name, sizeof( servers[*count].hostName ) );
			servers[*count].dirty = qtrue;
			( *count )++;
			if ( source == AS_GLOBAL )
				qsort( cls.globalServers, cls.numglobalservers, sizeof( cls.globalServers[0] ), CL_CompareAdrSigned );
			return 1;
		}
		return 0;   /* already in the list */
	}
	return -1;
}

void LAN_RemoveServer( int source, const char *addr ) {
	serverInfo_t *servers;
	int          *count;
	netadr_t      comp;
	int           i, j;

	switch ( source ) {
		case AS_LOCAL:
			count   = &cls.numlocalservers;
			servers = cls.localServers;
			break;
		case AS_GLOBAL:
			count   = &cls.numglobalservers;
			servers = cls.globalServers;
			break;
		case AS_FAVORITES:
			count   = &cls.numfavoriteservers;
			servers = cls.favoriteServers;
			break;
		default:
			return;
	}

	NET_StringToAdr( addr, &comp );

	for ( i = 0; i < *count; i++ ) {
		if ( NET_CompareAdr( comp, servers[i].adr ) ) {
			for ( j = i; j < *count - 1; j++ )
				Com_Memcpy( &servers[j], &servers[j + 1], sizeof( serverInfo_t ) );
			( *count )--;
			return;
		}
	}
}

static int LAN_GetServerCount( int source ) {
	switch ( source ) {
		case AS_LOCAL:
			return cls.numlocalservers;
		case AS_GLOBAL:
			return cls.numglobalservers;
		case AS_FAVORITES:
			return cls.numfavoriteservers;
	}
	return 0;
}

static int LAN_WaitServerResponse( int source ) {
	switch ( source ) {
		case AS_GLOBAL:
			return cls.waitglobalserverresponse;
	}
	return qfalse;
}

void LAN_GetServerAddressString( int source, int n, char *buf, int buflen ) {
	switch ( source ) {
		case AS_LOCAL:
			if ( n >= 0 && n < MAX_OTHER_SERVERS ) {
				Q_strncpyz( buf, NET_AdrToString( cls.localServers[n].adr ), buflen );
				return;
			}
			break;
		case AS_GLOBAL:
			if ( n >= 0 && n < cls.numglobalservers ) {
				Q_strncpyz( buf, NET_AdrToString( cls.globalServers[n].adr ), buflen );
				return;
			}
			break;
		case AS_FAVORITES:
			if ( n >= 0 && n < MAX_OTHER_SERVERS ) {
				Q_strncpyz( buf, NET_AdrToString( cls.favoriteServers[n].adr ), buflen );
				return;
			}
			break;
	}
	*buf = 0;
}

void LAN_GetServerInfo( int source, int n, char *buf, int buflen ) {
	char          info[MAX_INFO_STRING];
	serverInfo_t *server;

	info[0] = 0;
	server = NULL;
	switch ( source ) {
		case AS_LOCAL:
			if ( n >= 0 && n < MAX_OTHER_SERVERS )
				server = &cls.localServers[n];
			break;
		case AS_GLOBAL:
			if ( n >= 0 && n < cls.numglobalservers )
				server = &cls.globalServers[n];
			break;
		case AS_FAVORITES:
			if ( n >= 0 && n < MAX_OTHER_SERVERS )
				server = &cls.favoriteServers[n];
			break;
	}

	if ( server && buf ) {
		*buf = 0;
		Info_SetValueForKey( info, "hostname", server->hostName );
		Info_SetValueForKey( info, "mapname", server->mapName );
		Info_SetValueForKey( info, "clients", va( "%i", server->clients ) );
		Info_SetValueForKey( info, "sv_maxclients", va( "%i", server->maxClients ) );
		Info_SetValueForKey( info, "ping", va( "%i", server->ping ) );
		Info_SetValueForKey( info, "minping", va( "%i", server->minPing ) );
		Info_SetValueForKey( info, "maxping", va( "%i", server->maxPing ) );
		Info_SetValueForKey( info, "game", server->game );
		Info_SetValueForKey( info, "gametype", server->gameType );
		Info_SetValueForKey( info, "nettype", va( "%i", server->netType ) );
		Info_SetValueForKey( info, "addr", NET_AdrToString( server->adr ) );
		Info_SetValueForKey( info, "sv_allowAnonymous", va( "%i", server->allowAnonymous ) );
		Info_SetValueForKey( info, "con_disabled", va( "%i", server->consoleDisabled ) );
		Info_SetValueForKey( info, "pswrd", va( "%i", server->bPassword ) );
		Info_SetValueForKey( info, "pure", va( "%i", server->pure ) );
		Info_SetValueForKey( info, "ff", va( "%i", server->friendlyfire ) );
		Info_SetValueForKey( info, "kc", va( "%i", server->killcam ) );
		Info_SetValueForKey( info, "hw", va( "%i", server->hardware ) );
		Info_SetValueForKey( info, "mod", va( "%i", server->mod ) );
		Info_SetValueForKey( info, "timeoutsallowed", va( "%i", server->timeoutsAllowed ) );
		Info_SetValueForKey( info, "pb", va( "%i", server->punkbuster ) );
		Q_strncpyz( buf, info, buflen );
	} else {
		if ( buf )
			*buf = 0;
	}
}

static int LAN_GetServerPing( int source, int n ) {
	serverInfo_t *server;

	server = NULL;
	switch ( source ) {
		case AS_LOCAL:
			if ( n >= 0 && n < MAX_OTHER_SERVERS )
				server = &cls.localServers[n];
			break;
		case AS_GLOBAL:
			if ( n >= 0 && n < cls.numglobalservers )
				server = &cls.globalServers[n];
			break;
		case AS_FAVORITES:
			if ( n >= 0 && n < MAX_OTHER_SERVERS )
				server = &cls.favoriteServers[n];
			break;
	}
	if ( server )
		return server->ping;
	return -1;
}

static int LAN_GetServerPunkBuster( int source, int n ) {
	serverInfo_t *server;

	server = NULL;
	switch ( source ) {
		case AS_LOCAL:
			if ( n >= 0 && n < MAX_OTHER_SERVERS )
				server = &cls.localServers[n];
			break;
		case AS_GLOBAL:
			if ( n >= 0 && n < cls.numglobalservers )
				server = &cls.globalServers[n];
			break;
		case AS_FAVORITES:
			if ( n >= 0 && n < MAX_OTHER_SERVERS )
				server = &cls.favoriteServers[n];
			break;
	}
	if ( server )
		return server->punkbuster;
	return -1;
}

static serverInfo_t *LAN_GetServerPtr( int source, int n ) {
	switch ( source ) {
		case AS_LOCAL:
			if ( n >= 0 && n < MAX_OTHER_SERVERS )
				return &cls.localServers[n];
			break;
		case AS_GLOBAL:
			if ( n >= 0 && n < cls.numglobalservers )
				return &cls.globalServers[n];
			break;
		case AS_FAVORITES:
			if ( n >= 0 && n < MAX_OTHER_SERVERS )
				return &cls.favoriteServers[n];
			break;
	}
	return NULL;
}

/* keeps only the letters of a host name, so color codes and symbols do not sort */
static void LAN_CleanHostname( const char *hostName, char *clean ) {
	byte c;

	c = *hostName;
	while ( c ) {
		if ( isalpha( c ) )
			*clean++ = c;
		c = *++hostName;
	}
	*clean = 0;
}

static int LAN_CompareHostname( const char *hostName1, const char *hostName2 ) {
	char clean1[MAX_NAME_LENGTH];
	char clean2[MAX_NAME_LENGTH];
	int  result;

	LAN_CleanHostname( hostName1, clean1 );
	LAN_CleanHostname( hostName2, clean2 );
	result = Q_stricmp( clean1, clean2 );
	if ( result )
		return result;
	return Q_stricmp( hostName1, hostName2 );
}

int LAN_CompareServers( int source, int sortKey, int sortDir, int s1, int s2 ) {
	int           res;
	serverInfo_t *server1;
	serverInfo_t *server2;

	server1 = LAN_GetServerPtr( source, s1 );
	server2 = LAN_GetServerPtr( source, s2 );
	if ( !server1 || !server2 )
		return 0;

	res = 0;
	switch ( sortKey ) {
		case SORT_PASSWORD:
			res = server1->bPassword - server2->bPassword;
			if ( res )
				goto done;
			break;
		case SORT_HARDWARE:
			/* an unknown hardware type sorts last */
			res = server1->hardware - server2->hardware;
			if ( res ) {
				if ( res < 0 ) {
					if ( !server1->hardware )
						res = 1;
				} else if ( !server2->hardware ) {
					res = -1;
				}
			}
			if ( res )
				goto done;
			break;
		case SORT_HOST:
			res = LAN_CompareHostname( server1->hostName, server2->hostName );
			if ( res )
				goto done;
			break;
		case SORT_MAP:
			res = Q_stricmp( server1->mapName, server2->mapName );
			if ( res )
				goto done;
			break;
		case SORT_CLIENTS:
			res = server1->clients - server2->clients;
			if ( res )
				goto done;
			break;
		case SORT_GAME:
			res = Q_stricmp( server1->gameType, server2->gameType );
			if ( res )
				goto done;
			break;
		case SORT_PUNKBUSTER:
			res = server1->punkbuster - server2->punkbuster;
			if ( res )
				goto done;
			break;
		case SORT_MOD:
			res = server1->mod - server2->mod;
			if ( res )
				goto done;
			break;
		case SORT_PING:
			goto sortPing;
		default:
			goto done;
	}

	/* ties go by ping, game type and host name, always ascending */
	sortDir = 0;
sortPing:
	res = server1->ping - server2->ping;
	if ( !res ) {
		res = Q_stricmp( server1->gameType, server2->gameType );
		if ( !res )
			res = LAN_CompareHostname( server1->hostName, server2->hostName );
	}

done:
	if ( sortDir )
		return -res;
	return res;
}

int LAN_GetPingQueueCount() {
	return CL_GetPingQueueCount();
}

void LAN_ClearPing( int n ) {
	CL_ClearPing( n );
}

void LAN_GetPing( int n, char *buf, int buflen, int *pingtime ) {
	CL_GetPing( n, buf, buflen, pingtime );
}

void LAN_GetPingInfo( int n, char *buf, int buflen ) {
	CL_GetPingInfo( n, buf, buflen );
}

void LAN_MarkServerDirty( int source, int n, qboolean dirty ) {
	Com_PumpMessageLoop();

	if ( n == -1 ) {
		int           count = MAX_OTHER_SERVERS;
		serverInfo_t *server = NULL;

		switch ( source ) {
			case AS_LOCAL:
				server = &cls.localServers[0];
				break;
			case AS_GLOBAL:
				server = &cls.globalServers[0];
				count  = cls.numglobalservers;
				break;
			case AS_FAVORITES:
				server = &cls.favoriteServers[0];
				break;
		}
		if ( server ) {
			for ( n = 0; n < count; n++ )
				server[n].dirty = dirty;
		}
	} else {
		switch ( source ) {
			case AS_LOCAL:
				if ( n >= 0 && n < MAX_OTHER_SERVERS )
					cls.localServers[n].dirty = dirty;
				break;
			case AS_GLOBAL:
				if ( n >= 0 && n < cls.numglobalservers )
					cls.globalServers[n].dirty = dirty;
				break;
			case AS_FAVORITES:
				if ( n >= 0 && n < MAX_OTHER_SERVERS )
					cls.favoriteServers[n].dirty = dirty;
				break;
		}
	}
}

static int LAN_ServerIsDirty( int source, int n ) {
	switch ( source ) {
		case AS_LOCAL:
			if ( n >= 0 && n < MAX_OTHER_SERVERS )
				return cls.localServers[n].dirty;
			break;
		case AS_GLOBAL:
			if ( n >= 0 && n < cls.numglobalservers )
				return cls.globalServers[n].dirty;
			break;
		case AS_FAVORITES:
			if ( n >= 0 && n < MAX_OTHER_SERVERS )
				return cls.favoriteServers[n].dirty;
			break;
	}
	return qfalse;
}

int LAN_UpdateDirtyPings( int source ) {
	return CL_UpdateDirtyPings_f( source );
}

qboolean LAN_GetServerStatus( char *serverAddress, char *serverStatus, int maxLen ) {
	return CL_ServerStatus( serverAddress, serverStatus, maxLen );
}

void CLUI_SetPbClStatus( int status ) {
	if ( status )
		EnablePbCl();
	else
		DisablePbCl();
}

static void CL_GetGlconfig( glconfig_t *config ) {
	*config = cls.glconfig;
}

static void GetClipboardData( char *buf, int buflen ) {
	char *cbd;

	cbd = Sys_GetClipboardData();
	if ( !cbd ) {
		*buf = 0;
		return;
	}
	Q_strncpyz( buf, cbd, buflen );
	Z_FreeInternal( cbd );
}

void Key_KeynumToStringBuf( int keynum, char *buf, int buflen ) {
	char *value;

	value = Key_KeynumToString( keynum, qtrue );
	Q_strncpyz( buf, value, buflen );
}

void Key_GetBindingBuf( int keynum, char *buf, int buflen ) {
	char *value;

	if ( keynum == -1 )
		value = "";
	else
		value = Key_GetBinding( keynum );

	if ( value ) {
		Q_strncpyz( buf, value, buflen );
	} else {
		*buf = 0;
	}
}

int Key_GetCatcher( void ) {
	return cls.keyCatchers;
}

int Key_SetCatcher( int result ) {
	if ( (cls.keyCatchers & KEYCATCH_CONSOLE) != 0 )
		result |= 1;
	cls.keyCatchers = result;
	return result;
}

void CLUI_GetCDKey( char *buf, int buflen, char *checksum, int checksumlen ) {
	cvar_t *fs;

	fs = Cvar_Get( "fs_game", "", 24 );
	if ( UI_usesUniqueCDKey() && fs && fs->string[0] != 0 ) {
		memcpy( buf, &cl_cdkey[16], 16 );
		buf[16] = 0;
		memcpy( checksum, &cl_cdkeychecksum[4], 4 );
		checksum[4] = 0;
	} else {
		memcpy( buf, cl_cdkey, 16 );
		buf[16] = 0;
		memcpy( checksum, cl_cdkeychecksum, 4 );
		checksum[4] = 0;
	}
}

void CLUI_SetCDKey( const char *key, const char *checksum ) {
	memcpy( cl_cdkey, key, 16 );
	cl_cdkey[16] = 0;
	memcpy( cl_cdkeychecksum, checksum, 4 );
	cl_cdkeychecksum[4] = 0;
	Com_WriteCDKey();
}

int GetConfigString( int index, char *buf, int size ) {
	int offset;

	if ( index < 0 || index >= 2048 )
		return 0;

	offset = cl.gameState.stringOffsets[index];
	if ( !offset ) {
		if ( size )
			*buf = 0;
		return 0;
	}

	Q_strncpyz( buf, &cl.gameState.stringData[offset], size );
	return 1;
}

int GetClientname( int clientNum, char *buf, size_t count ) {
	clientState_t *parseClients;
	int            i;

	*buf = 0;
	if ( !cl.snap.valid )
		return 0;

	parseClients = cl.parseClients;

	/* find the client in the current snapshot */
	for ( i = 0; i < cl.snap.numClients; i++ ) {
		clientState_t *cs = &parseClients[ ( cl.snap.parseClientsNum + i ) & 0x7FF ];
		if ( cs->clientNum == clientNum ) {
			strncpy( buf, cs->name, count );
			return 1;
		}
	}
	return 0;
}

static int FloatAsInt( float f ) {
	int temp;

	*(float *)&temp = f;
	return temp;
}

/* reads the float straight out of args[] */
#define VMF( x )    ( (float *)args )[x]

int CL_UISystemCalls( int *args ) {
	switch ( args[0] ) {
	case UI_ERROR:
		Com_Error( ERR_DROP, "\x15%s", (const char *) args[1] );
		return 0;
	case UI_PRINT:
		Com_Printf( "%s", (const char *) args[1] );
		return 0;
	case UI_GETLANGUAGENAME:
		return (int)SEH_GetLanguageName( args[1] );
	case UI_VERIFYLANGUAGESELECTION:
		return SEH_VerifyLanguageSelection( args[1] );
	case UI_MILLISECONDS:
		return Sys_Milliseconds();

	case UI_CVAR_REGISTER:
		Cvar_Register( (vmCvar_t *) args[1], (const char *) args[2],
		               (const char *) args[3], args[4] );
		return 0;
	case UI_CVAR_UPDATE:
		Cvar_Update( (vmCvar_t *) args[1] );
		return 0;
	case UI_CVAR_SET:
		Cvar_Set( (const char *) args[1], (const char *) args[2] );
		return 0;
	case UI_CVAR_VARIABLEVALUE:
		return FloatAsInt( Cvar_VariableValue( (const char *) args[1] ) );
	case UI_CVAR_VARIABLESTRINGBUFFER:
		Cvar_VariableStringBuffer( (const char *) args[1], (char *) args[2], args[3] );
		return 0;
	case UI_CVAR_SETVALUE:
		Cvar_SetValue( (const char *) args[1], VMF( 2 ) );
		return 0;
	case UI_CVAR_RESET:
		Cvar_Reset( (const char *) args[1] );
		return 0;
	case UI_CVAR_CREATE:
		Cvar_Get( (const char *) args[1], (const char *) args[2], args[3] );
		return 0;
	case UI_CVAR_INFOSTRINGBUFFER:
		Cvar_InfoStringBuffer( args[1], (char *) args[2], args[3] );
		return 0;

	case UI_ARGC:
		return Cmd_Argc();
	case UI_ARGV:
		Cmd_ArgvBuffer( args[1], (char *) args[2], args[3] );
		return 0;
	case UI_CMD_EXECUTETEXT:
		Cbuf_ExecuteText( args[1], (const char *) args[2] );
		return 0;

	case UI_FS_FOPENFILE:
		return FS_FOpenFileByMode( (const char *) args[1], (int *) args[2], args[3] );
	case UI_FS_READ:
		FS_Read( (void *) args[1], args[2], args[3] );
		return 0;
	case UI_FS_SEEK:
		FS_Seek( args[1], args[2], args[3] );
		return 0;
	case UI_FS_WRITE:
		FS_Write( (const void *) args[1], args[2], args[3] );
		return 0;
	case UI_FS_FCLOSEFILE:
		FS_FCloseFile( args[1] );
		return 0;
	case UI_FS_DELETE:
		return FS_Delete( (const char *) args[1] );
	case UI_FS_GETFILELIST:
		return FS_GetFileList( (const char *) args[1], (const char *) args[2],
		                       (char *) args[3], args[4] );

	case UI_R_REGISTERMODEL:
		return re.RegisterModel( (const char *) args[1], args[2] );
	case UI_R_REGISTERSHADERNOMIP:
		return re.RegisterShaderNoMip( (const char *) args[1], args[2] );
	case UI_R_CLEARSCENE:
		re.ClearScene();
		return 0;
	case UI_R_ADDREFENTITYTOSCENE:
		re.AddRefEntityToScene( (const void *) args[1], 0 );
		return 0;
	case UI_R_ADDPOLYTOSCENE:
		re.AddPolyToScene( args[1], args[2], (const void *) args[3] );
		return 0;
	case UI_R_ADDPOLYSTOSCENE:
		re.AddPolysToScene( args[1], args[2], (const void *) args[3], args[4] );
		return 0;
	case UI_R_ADDLIGHTTOSCENE:
		re.AddLightToScene( (const float *) args[1], VMF( 2 ),
		                    VMF( 3 ), VMF( 4 ), VMF( 5 ) );
		return 0;
	case UI_R_ADDCORONATOSCENE:
		re.AddCoronaToScene( (const float *) args[1], VMF( 2 ),
		                     VMF( 3 ), VMF( 4 ), VMF( 5 ),
		                     args[6], 1 );
		return 0;
	case UI_R_RENDERSCENE:
		re.RenderScene( (const void *) args[1] );
		return 0;
	case UI_R_SETCOLOR:
		re.SetColor( (const float *) args[1] );
		return 0;
	case UI_R_DRAWSTRETCHPIC:
		re.StretchPic( VMF( 1 ), VMF( 2 ), VMF( 3 ),
		               VMF( 4 ), VMF( 5 ), VMF( 6 ),
		               VMF( 7 ), VMF( 8 ), args[9] );
		return 0;
	case UI_R_MODELBOUNDS:
		re.ModelBounds( args[1], (float *) args[2], (float *) args[3] );
		return 0;

	case UI_UPDATESCREEN:
		SCR_UpdateScreen();
		return 0;
	case UI_COM_SOUNDALIASSTRING:
		return (int)Com_SoundAliasString( (const char *) args[1], 0 );
	case UI_MSS_PLAYLOCALSOUNDALIAS:
		MSS_PlayLocalSoundAlias( 0, args[1] );
		return 0;
	case UI_S_FADEALLSOUNDS:
		MSS_FadeAllSounds( VMF( 1 ), args[2] );
		return 0;

	case UI_KEY_KEYNUMTOSTRINGBUF:
		Key_KeynumToStringBuf( args[1], (char *) args[2], args[3] );
		return 0;
	case UI_KEY_GETBINDINGBUF:
		Key_GetBindingBuf( args[1], (char *) args[2], args[3] );
		return 0;
	case UI_KEY_SETBINDING:
		Key_SetBinding( args[1], (const char *) args[2] );
		return 0;
	case UI_KEY_ISDOWN:
		return Key_IsDown( args[1] );
	case UI_KEY_GETOVERSTRIKEMODE:
		return Key_GetOverstrikeMode();
	case UI_KEY_SETOVERSTRIKEMODE:
		Key_SetOverstrikeMode( args[1] );
		return 0;
	case UI_KEY_CLEARSTATES:
		Key_ClearStates();
		return 0;
	case UI_KEY_GETCATCHER:
		return Key_GetCatcher();
	case UI_KEY_SETCATCHER:
		Key_SetCatcher( args[1] );
		return 0;

	case UI_GETCLIPBOARDDATA:
		GetClipboardData( (char *) args[1], args[2] );
		return 0;
	case UI_GETCLIENTSTATE:
		GetClientState( (uiClientState_t *) args[1] );
		return 0;
	case UI_GETGLCONFIG:
		CL_GetGlconfig( (glconfig_t *) args[1] );
		return 0;
	case UI_GETCONFIGSTRING:
		return GetConfigString( args[1], (char *) args[2], args[3] );
	case UI_GETCLIENTNAME:
		return GetClientname( args[1], (char *) args[2], args[3] );

	case UI_LAN_LOADCACHEDSERVERS:
		LAN_LoadCachedServers();
		return 0;
	case UI_LAN_SAVECACHEDSERVERS:
		LAN_SaveServersToCache();
		return 0;
	case UI_LAN_ADDSERVER:
		return LAN_AddServer( args[1], (char *) args[2], (char *) args[3] );
	case UI_LAN_REMOVESERVER:
		LAN_RemoveServer( args[1], (char *) args[2] );
		return 0;
	case UI_LAN_GETPINGQUEUECOUNT:
		return LAN_GetPingQueueCount();
	case UI_LAN_CLEARPING:
		LAN_ClearPing( args[1] );
		return 0;
	case UI_LAN_GETPING:
		LAN_GetPing( args[1], (char *) args[2], args[3], (int *) args[4] );
		return 0;
	case UI_LAN_GETPINGINFO:
		LAN_GetPingInfo( args[1], (char *) args[2], args[3] );
		return 0;
	case UI_LAN_GETSERVERCOUNT:
		return LAN_GetServerCount( args[1] );
	case UI_LAN_WAITSERVERRESPONSE:
		return LAN_WaitServerResponse( args[1] );
	case UI_LAN_GETSERVERADDRESSSTRING:
		LAN_GetServerAddressString( args[1], args[2], (char *) args[3], args[4] );
		return 0;
	case UI_LAN_GETSERVERINFO:
		LAN_GetServerInfo( args[1], args[2], (char *) args[3], args[4] );
		return 0;
	case UI_LAN_GETSERVERPING:
		return LAN_GetServerPing( args[1], args[2] );
	case UI_LAN_GETSERVERPUNKBUSTER:
		return LAN_GetServerPunkBuster( args[1], args[2] );
	case UI_LAN_MARKSERVERDIRTY:
		LAN_MarkServerDirty( args[1], args[2], args[3] );
		return 0;
	case UI_LAN_SERVERISDIRTY:
		return LAN_ServerIsDirty( args[1], args[2] );
	case UI_LAN_UPDATEDIRTYPINGS:
		return LAN_UpdateDirtyPings( args[1] );
	case UI_LAN_RESETPINGS:
		LAN_ResetPings( args[1] );
		return 0;
	case UI_LAN_SERVERSTATUS:
		return LAN_GetServerStatus( (char *) args[1], (char *) args[2], args[3] );
	case UI_SET_PBCLSTATUS:
		CLUI_SetPbClStatus( args[1] );
		return 0;
	case UI_LAN_COMPARESERVERS:
		return LAN_CompareServers( args[1], args[2], args[3], args[4], args[5] );

	case UI_MEMORY_REMAINING:
		return Hunk_MemoryRemaining();
	case UI_GETCDKEY:
		CLUI_GetCDKey( (char *) args[1], args[2], (char *) args[3], args[4] );
		return 0;
	case UI_SETCDKEY:
		CLUI_SetCDKey( (const char *) args[1], (const char *) args[2] );
		return 0;

	case UI_R_REGISTERFONT:
		re.RegisterFont( (const char *)args[1], args[2], (void *)args[3], args[4] );
		return 0;
	case UI_R_TEXT_WIDTH:
		return re.Text_Width( (const char *)args[1], args[2], VMF( 3 ), 0.0f, args[4] );
	case UI_R_TEXT_HEIGHT:
		return re.Text_Height( args[1], VMF( 2 ) );
	case UI_R_TEXT_PAINT:
		re.Text_Paint( VMF( 1 ), VMF( 2 ), args[3], VMF( 4 ), (const float *)args[5], (const char *)args[6], VMF( 7 ), args[8], args[9] );
		return 0;
	case UI_R_TEXT_PAINTWITHCURSOR:
		( (void (*)( int, int, int, int, int, int, int, char, int, int, int ))re.Text_PaintWithCursor )(
		                         args[1], args[2], args[3], args[4],
		                         args[5], args[6], args[7],
		                         (char) args[8], 0,
		                         args[9], args[10] );
		return 0;

	case UI_SE_TRANSLATEREFERENCE:
		return (int)SEH_StringEd_GetString( (const char *) args[1] );
	case UI_SE_LOCALIZEMESSAGE:
		return (int) SEH_LocalizeTextMessage( (char *) args[1], (const char *) args[2], 0 );

	case UI_MEMSET:
		return (int) memset( (void *) args[1], args[2], (size_t) args[3] );
	case UI_MEMCPY:
		return (int) memcpy( (void *) args[1], (const void *) args[2], (size_t) args[3] );
	case UI_STRNCPY:
		return (int) strncpy( (char *) args[1], (const char *) args[2], (size_t) args[3] );

	case UI_SIN:
		return FloatAsInt( (float) sin( VMF( 1 ) ) );
	case UI_COS:
		return FloatAsInt( (float) cos( VMF( 1 ) ) );
	case UI_ATAN2:
		return FloatAsInt( (float) atan2( VMF( 1 ), VMF( 2 ) ) );
	case UI_SQRT:
		return FloatAsInt( (float) sqrt( VMF( 1 ) ) );
	case UI_FLOOR:
		return FloatAsInt( (float) floor( VMF( 1 ) ) );
	case UI_CEIL:
		return FloatAsInt( (float) ceil( VMF( 1 ) ) );

	case UI_PC_ADD_GLOBAL_DEFINE:
		return PC_AddGlobalDefine( (const char *) args[1] );
	case UI_PC_LOADSOURCE:
		return PC_LoadSourceHandle( (const char *) args[1] );
	case UI_PC_FREESOURCE:
		return PC_FreeSourceHandle( args[1] );
	case UI_PC_READTOKEN:
		return PC_ReadTokenHandle( args[1], (pc_token_t *) args[2] );
	case UI_PC_SOURCEFILEANDLINE:
		return PC_SourceFileAndLine( args[1], (char *) args[2], (int *) args[3] );
	case UI_REALTIME:
		return Com_RealTime( (qtime_t *)args[1] );

	case UI_CIN_PLAYCINEMATIC:
		Com_DPrintf( "UI_CIN_PlayCinematic\n" );
		return CIN_PlayCinematic( (const char *) args[1], args[2], args[3],
		                          args[4], args[5], args[6] );
	case UI_CIN_STOPCINEMATIC:
		return CIN_StopCinematic( args[1] );
	case UI_CIN_RUNCINEMATIC:
		return CIN_RunCinematic( args[1] );
	case UI_CIN_DRAWCINEMATIC:
		CIN_DrawCinematic( args[1] );
		return 0;
	case UI_CIN_SETEXTENTS:
		CIN_SetExtents( args[1], args[2], args[3], args[4], args[5] );
		return 0;

	case UI_VERIFYCDKEY:
		return CL_CDKeyValidate( (const char *) args[1], (const char *) args[2] );
	case UI_GETAUTOUPDATE:
		CL_GetAutoUpdate();
		return 0;
	case UI_CLIENTISINGAME:
		return ( cls.state == CA_ACTIVE );

	case UI_Z_MALLOCINTERNAL:
		return (int) Z_MallocInternal( args[1] );
	case UI_Z_FREEINTERNAL:
		Z_FreeInternal( (void *) args[1] );
		return 0;

	default:
		Com_Error( ERR_DROP, "\x15" "Bad UI system trap: %i", args[0] );
		return 0;
	}
}

void CL_InitUI( void ) {
	int version;

	Com_LoadSoundAliases( "menu", 0 );

	uivm = VM_Create( "ui", CL_UISystemCalls );
	if ( !uivm ) {
		Com_Error( ERR_FATAL, "\x15VM_Create on UI failed" );
	}

	version = VM_Call( uivm, UI_GETAPIVERSION );
	if ( version != UI_API_VERSION ) {
		Com_Error( ERR_FATAL, "\x15User Interface is version %d, expected %d",
		           version, UI_API_VERSION );
	}

	VM_Call( uivm, UI_INIT );
}

qboolean UI_usesUniqueCDKey( void ) {
	if ( uivm )
		return VM_Call( uivm, UI_HASUNIQUECDKEY ) == qtrue;
	else
		return qfalse;
}

int UI_checkKeyExec( int key ) {
	if ( uivm )
		return VM_Call( uivm, UI_CHECKEXECKEY, key );
	else
		return 0;
}

int UI_GameCommand( void ) {
	if ( !uivm )
		return 0;
	return VM_Call( uivm, UI_CONSOLE_COMMAND, cls.realtime );
}

void CL_ShutdownUI( void ) {
	Com_UnloadSoundAliases( SND_LOCALE_MENU );

	cls.keyCatchers &= ~KEYCATCH_UI;
	cls.uiStarted = 0;

	if ( !uivm ) {
		return;
	}

	VM_Call( uivm, UI_SHUTDOWN );
	VM_Free( uivm );
	uivm = NULL;
}
