#include "../server/server.h"

/*

packet header
-------------
4	outgoing sequence
[2	qport (only for client to server)]

The single player client and server only ever talk through the loopback, so there is no
fragmentation, no address resolution and only one queued packet per direction.

*/

cvar_t      *showpackets;
cvar_t      *showdrop;

const char *netsrcString[2] = { "client", "server" };

/*
=============================================================================

LOOPBACK BUFFERS FOR LOCAL PLAYER

=============================================================================
*/

#define MAX_LOOPBACK    1

typedef struct {
	byte data[MAX_PACKETLEN];
	int datalen;
} loopmsg_t;

typedef struct {
	loopmsg_t msgs[MAX_LOOPBACK];
	int get, send;
} loopback_t;

loopback_t loopbacks[2];

/* the result of NET_AdrToString */
char net_string[64];


/*
===============
Netchan_Init

===============
*/
void Netchan_Init( void ) {
	showpackets = Cvar_Get( "showpackets", "0", CVAR_TEMP );
	showdrop = Cvar_Get( "showdrop", "0", CVAR_TEMP );
	memset( loopbacks, 0, sizeof( loopbacks ) );
}

/*
==============
Netchan_Setup

called to open a channel to a remote system
==============
*/
void Netchan_Setup( netchan_t *chan, netsrc_t sock, netadr_t adr, int qport ) {
	memset( chan, 0, sizeof( *chan ) );

	chan->sock = sock;
	chan->remoteAddress = adr;
	chan->qport = qport;
	chan->incomingSequence = 0;
	chan->outgoingSequence = 1;
}

/*
===============
Netchan_Transmit

Sends a message to a connection
================
*/
void Netchan_Transmit( netchan_t *chan, int length, const byte *data ) {
	msg_t send;
	byte send_buf[MAX_PACKETLEN];

	if ( length > MAX_MSGLEN ) {
		Com_Error( ERR_DROP, "\x15" "Netchan_Transmit: length = %i", length );
	}
	if ( length >= MAX_PACKETLEN - 100 ) {
		Com_Error( ERR_DROP, "\x15" "MAX_PACKETLEN exceeded" );
	}

	MSG_InitOOB( &send, send_buf, sizeof( send_buf ) );

	// write the packet header
	MSG_WriteLong( &send, chan->outgoingSequence );
	chan->outgoingSequence++;

	// send the qport if we are a client
	if ( chan->sock == NS_CLIENT ) {
		MSG_WriteShort( &send, 0 );
	}

	MSG_WriteData( &send, length, data );

	// send the datagram
	NET_SendPacket( chan->sock, send.cursize, send.data, chan->remoteAddress );

	if ( showpackets->integer ) {
		Com_Printf( "%s send %4i : s=%i ack=%i\n"
					, netsrcString[ chan->sock ]
					, send.cursize
					, chan->outgoingSequence - 1
					, chan->incomingSequence );
	}
}

/*
=================
Netchan_Process

Returns qfalse if the message should not be processed due to being
out of order.
=================
*/
qboolean Netchan_Process( netchan_t *chan, msg_t *msg ) {
	int sequence;

	// get sequence numbers
	MSG_BeginReadingOOB( msg );
	sequence = MSG_ReadLong( msg );

	// read the qport if we are a server
	if ( chan->sock == NS_SERVER ) {
		MSG_ReadShort( msg );
	}

	if ( showpackets->integer ) {
		Com_Printf( "%s recv %4i : s=%i\n"
					, netsrcString[ chan->sock ]
					, msg->cursize
					, sequence );
	}

	//
	// discard out of order or duplicated packets
	//
	if ( sequence <= chan->incomingSequence ) {
		if ( showdrop->integer || showpackets->integer ) {
			Com_Printf( "%s:Out of order packet %i at %i\n"
						, NET_AdrToString( chan->remoteAddress )
						,  sequence
						, chan->incomingSequence );
		}
		return qfalse;
	}

	//
	// dropped packets don't keep the message from being used
	//
	chan->dropped = sequence - ( chan->incomingSequence + 1 );
	if ( chan->dropped > 0 ) {
		if ( showdrop->integer || showpackets->integer ) {
			Com_Printf( "%s:Dropped %i packets at %i\n"
						, NET_AdrToString( chan->remoteAddress )
						, chan->dropped
						, sequence );
		}
	}

	//
	// the message can now be read from the current message pointer
	//
	chan->incomingSequence = sequence;

	return qtrue;
}


//==============================================================================

/*
===================
NET_CompareBaseAdr

Compares without the port
===================
*/
qboolean NET_CompareBaseAdr( netadr_t a, netadr_t b ) {
	if ( a.type != b.type ) {
		return qfalse;
	}

	if ( a.type == NA_LOOPBACK ) {
		return qtrue;
	}

	if ( a.type == NA_IP ) {
		if ( a.ip[0] == b.ip[0] && a.ip[1] == b.ip[1] && a.ip[2] == b.ip[2] && a.ip[3] == b.ip[3] ) {
			return qtrue;
		}
		return qfalse;
	}

	if ( a.type == NA_IPX ) {
		if ( ( memcmp( a.ipx, b.ipx, 10 ) == 0 ) ) {
			return qtrue;
		}
		return qfalse;
	}


	Com_Printf( "NET_CompareBaseAdr: bad address type\n" );
	return qfalse;
}

const char *NET_AdrToString( netadr_t a ) {
	if ( a.type == NA_LOOPBACK ) {
		Com_sprintf( net_string, sizeof( net_string ), "loopback" );
	} else if ( a.type == NA_IP ) {
		Com_sprintf( net_string, sizeof( net_string ), "%i.%i.%i.%i:%i",
					 a.ip[0], a.ip[1], a.ip[2], a.ip[3],
					 BigShort( (short)a.port ) );
	} else {
		Com_sprintf( net_string, sizeof( net_string ),
					 "%02x%02x%02x%02x.%02x%02x%02x%02x%02x%02x:%i",
					 a.ipx[0], a.ipx[1], a.ipx[2], a.ipx[3], a.ipx[4],
					 a.ipx[5], a.ipx[6], a.ipx[7], a.ipx[8], a.ipx[9],
					 BigShort( (short)a.port ) );
	}
	return net_string;
}

qboolean NET_CompareAdr( netadr_t a, netadr_t b ) {
	if ( a.type != b.type ) {
		return qfalse;
	}

	if ( a.type == NA_LOOPBACK ) {
		return qtrue;
	}
	if ( a.type == NA_IP ) {
		return (qboolean)( a.ip[0] == b.ip[0] && a.ip[1] == b.ip[1]
						   && a.ip[2] == b.ip[2] && a.ip[3] == b.ip[3]
						   && a.port == b.port );
	}
	if ( a.type == NA_IPX ) {
		return (qboolean)( memcmp( a.ipx, b.ipx, 10 ) == 0 && a.port == b.port );
	}

	Com_Printf( "NET_CompareAdr: bad address type\n" );
	return qfalse;
}

qboolean NET_IsLocalAddress( netadr_t adr ) {
	return adr.type == NA_LOOPBACK;
}

//=============================================================================

qboolean NET_GetLoopPacket( netsrc_t sock, netadr_t *net_from, msg_t *net_message ) {
	int i;
	loopback_t  *loop;

	loop = &loopbacks[sock];

	if ( loop->send - loop->get > MAX_LOOPBACK ) {
		loop->get = loop->send - MAX_LOOPBACK;
	}

	if ( loop->get >= loop->send ) {
		return qfalse;
	}

	i = loop->get & ( MAX_LOOPBACK - 1 );
	loop->get++;

	memcpy( net_message->data, loop->msgs[i].data, loop->msgs[i].datalen );
	net_message->cursize = loop->msgs[i].datalen;
	memset( net_from, 0, sizeof( *net_from ) );
	net_from->type = NA_LOOPBACK;
	return qtrue;
}


void NET_SendLoopPacket( netsrc_t sock, int length, const void *data ) {
	int i;
	loopback_t  *loop;

	loop = &loopbacks[sock ^ 1];

	i = loop->send & ( MAX_LOOPBACK - 1 );
	loop->send++;

	memcpy( loop->msgs[i].data, data, length );
	loop->msgs[i].datalen = length;
}

//=============================================================================


void NET_SendPacket( netsrc_t sock, int length, const void *data, netadr_t to ) {
	// sequenced packets are shown in netchan, so just show oob
	if ( showpackets->integer && *(int *)data == -1 ) {
		Com_Printf( "send packet %4i\n", length );
	}

	NET_SendLoopPacket( sock, length, data );
}

/*
===============
NET_OutOfBandPrint

Sends a text message in an out-of-band datagram
================
*/
void QDECL NET_OutOfBandPrint( netsrc_t sock, netadr_t adr, const char *format, ... ) {
	va_list argptr;
	char string[MAX_MSGLEN];


	// set the header
	string[0] = -1;
	string[1] = -1;
	string[2] = -1;
	string[3] = -1;

	va_start( argptr, format );
	vsprintf( string + 4, format, argptr );
	va_end( argptr );

	// send the datagram
	NET_SendPacket( sock, strlen( string ), string, adr );
}

/*
=============
NET_StringToAdr

Every address is the local server
=============
*/
qboolean NET_StringToAdr( const char *s, netadr_t *a ) {
	memset( a, 0, sizeof( *a ) );
	a->type = NA_LOOPBACK;
	return qtrue;
}
